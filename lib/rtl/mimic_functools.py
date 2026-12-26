# SPDX-License-Identifier: 0BSD
"""mimic_functools -- the parts of CPython's `functools` a program reaches.

Reached as `import functools` / `from functools import ...`, which the NilPy
import resolver maps to this file (`mimic_` naming, see mimic_bisect.py).
Plain Python on purpose: every piece is a small object or a closure, and the
compiled form of that is native code.

PROVIDED
  reduce(f, iterable[, initial])   CPython's TypeError on an empty iterable
  partial(func, *args, **kw)       a callable object; call-time keywords win
  wraps / update_wrapper           name, docstring and attributes, __wrapped__
  lru_cache(maxsize=128) / cache   `@lru_cache`, `@lru_cache()`,
                                   `@lru_cache(maxsize=N|None)`; cache_info()
                                   and cache_clear(); LRU order is the dict's
                                   insertion order (a hit is moved to the end)
  cmp_to_key(cmp)                  a key object with the six comparisons

DELIBERATELY ABSENT
  total_ordering -- a CLASS decorator, which the compiler does itself, as it
  gives a bare `@f.register` the type of the annotation (PySubDispatch).

WHAT IT RESTS ON (2026-10-03): `obj(...)` taking the method argument list
(`__call__(self, *args)`), a callable instance in a key= slot, `*args` and
`**kw` together through a callable value, and a `*args` `__call__` reached
through a variant. Each of those was a crash or a compile error before; the
tests named in that commit pin them, and test/lib_mimic_functools.npy pins
this file against CPython.
"""
from typing import Any


def reduce(function, iterable, *initial):
    it = iter(iterable)
    if len(initial) > 0:
        value = initial[0]
    else:
        try:
            value = next(it)
        except StopIteration:
            raise TypeError("reduce() of empty iterable with no initial value")
    for element in it:
        value = function(value, element)
    return value


class _PlaceholderType:
    """Stands for a positional argument that a partial leaves open."""

    def __repr__(self):
        return "Placeholder"


Placeholder = _PlaceholderType()


class partial:
    def __init__(self, func: Any, /, *args, **keywords):
        if not callable(func):
            raise TypeError("the first argument must be callable")
        if len(args) > 0 and args[-1] is Placeholder:
            raise TypeError("trailing Placeholders are not allowed")
        if isinstance(func, partial):
            merged = dict(func.keywords)
            merged.update(keywords)
            args = func._place(args)
            keywords = merged
            func = func.func
        self.func = func
        self.args: tuple = args
        self.keywords: dict = keywords
        self._open = 0
        for a in args:
            if a is Placeholder:
                self._open += 1

    def _place(self, more):
        """self.args with the open places taken by more, and the rest behind."""
        if self._open == 0:
            return self.args + more
        out = list(self.args)
        k = 0
        for i in range(len(out)):
            if out[i] is Placeholder and k < len(more):
                out[i] = more[k]
                k += 1
        return tuple(out) + more[k:]

    def __call__(self, /, *args, **keywords):
        if self._open > 0:
            if len(args) < self._open:
                raise TypeError("missing positional arguments in 'partial' call; "
                                "expected at least " + str(self._open)
                                + ", got " + str(len(args)))
            args = self._place(args)
        else:
            args = self.args + args
        if len(self.keywords) == 0:
            if len(keywords) == 0:
                return self.func(*args)
            return self.func(*args, **keywords)
        kw = dict(self.keywords)
        kw.update(keywords)
        return self.func(*args, **kw)

    def __repr__(self):
        parts = [repr(self.func)]
        for a in self.args:
            parts.append(repr(a))
        for k in self.keywords:
            parts.append(k + "=" + repr(self.keywords[k]))
        return "functools.partial(" + ", ".join(parts) + ")"


def update_wrapper(wrapper, wrapped, *rest, **kw):
    return pyfn_wraps(wrapper, wrapped)


def wraps(wrapped, *rest, **kw):
    def deco(wrapper):
        return pyfn_wraps(wrapper, wrapped)
    return deco


class _CacheInfo:
    def __init__(self, hits, misses, maxsize, currsize):
        self.hits = hits
        self.misses = misses
        self.maxsize = maxsize
        self.currsize = currsize

    def __repr__(self):
        return ("CacheInfo(hits=" + str(self.hits) + ", misses=" + str(self.misses)
                + ", maxsize=" + str(self.maxsize) + ", currsize="
                + str(self.currsize) + ")")

    def __iter__(self):
        return iter((self.hits, self.misses, self.maxsize, self.currsize))

    def __getitem__(self, i: Any):
        return (self.hits, self.misses, self.maxsize, self.currsize)[i]

    def __len__(self):
        return 4

    def __eq__(self, other: Any):
        return tuple(self) == tuple(other)

    def _asdict(self):
        return {"hits": self.hits, "misses": self.misses,
                "maxsize": self.maxsize, "currsize": self.currsize}


_GONE = object()             # not in the cache
_KW = object()               # between the positional part of a key and the keywords


class _LruCache:
    def __init__(self, func: Any, maxsize: Any, typed=False):
        self.func = func
        self.__wrapped__ = func
        self.maxsize = maxsize
        self.typed = typed
        self.cache = {}
        self.hits = 0
        self.misses = 0

    def __call__(self, /, *args, **kw):
        key: Any = args
        if len(kw) > 0 or self.typed:
            key = self._key(args, kw)
        # one dict operation a step: another thread may be in here too
        if self.maxsize is None:
            value: Any = self.cache.get(key, _GONE)
        else:
            value = self.cache.pop(key, _GONE)
        if value is not _GONE:
            self.hits += 1
            if self.maxsize is not None:
                self.cache[key] = value
                # taken out above, and another thread may have used the room
                while len(self.cache) > self.maxsize:
                    self.cache.popitem(False)
            return value
        self.misses += 1
        if len(kw) > 0:
            value = self.func(*args, **kw)
        else:
            value = self.func(*args)
        if self.maxsize is not None and self.maxsize <= 0:
            return value
        self.cache[key] = value
        while self.maxsize is not None and len(self.cache) > self.maxsize:
            self.cache.popitem(False)
        return value

    def _key(self, args, kw):
        key = list(args)
        if len(kw) > 0:
            key.append(_KW)
            for k in kw:
                key.append(k)
                key.append(kw[k])
        if self.typed:
            for a in args:
                key.append(type(a))
            for k in kw:
                key.append(type(kw[k]))
        return tuple(key)

    def cache_info(self):
        return _CacheInfo(self.hits, self.misses, self.maxsize, len(self.cache))

    def cache_parameters(self):
        return {"maxsize": self.maxsize, "typed": self.typed}

    def cache_clear(self):
        self.cache = {}
        self.hits = 0
        self.misses = 0


def cache(func):
    return pyfn_wraps(_LruCache(func, None), func)


# a decorated method never gets here: the token pass makes a property of it
def cached_property(func):
    return func


def lru_cache(maxsize: object = 128, typed=False):
    if callable(maxsize):
        return pyfn_wraps(_LruCache(maxsize, 128, typed), maxsize)

    def deco(func):
        size: Any = maxsize
        if size is not None and size < 0:
            size = 0
        return pyfn_wraps(_LruCache(func, size, typed), func)
    return deco


class _CmpKey:
    def __init__(self, cmp, obj):
        self.cmp = cmp
        self.obj = obj

    def __lt__(self, other):
        return self.cmp(self.obj, other.obj) < 0

    def __gt__(self, other):
        return self.cmp(self.obj, other.obj) > 0

    def __eq__(self, other):
        return self.cmp(self.obj, other.obj) == 0

    def __le__(self, other):
        return self.cmp(self.obj, other.obj) <= 0

    def __ge__(self, other):
        return self.cmp(self.obj, other.obj) >= 0


class _CmpToKey:
    def __init__(self, cmp):
        self.cmp = cmp

    def __call__(self, obj):
        return _CmpKey(self.cmp, obj)


def cmp_to_key(mycmp):
    return _CmpToKey(mycmp)


WRAPPER_ASSIGNMENTS = ("__module__", "__name__", "__qualname__", "__doc__", "__annotate__", "__type_params__")
WRAPPER_UPDATES = ("__dict__",)


class partialmethod:
    """A partial for use as a method: call it as f(self, ...)."""

    def __init__(self, func, /, *args, **keywords):
        self.func = func
        self.args = args
        self.keywords = keywords

    def __call__(self, obj, /, *args, **keywords):
        kw = dict(self.keywords)
        kw.update(keywords)
        return self.func(obj, *self.args, *args, **kw)


class _Dispatch:
    """A function that picks its body by the type of the first argument."""

    def __init__(self, func: Any):
        self._default: Any = func
        self._types = []
        self._funcs = []

    @property
    def registry(self) -> Any:
        d = {object: self._default}
        for i in range(len(self._types)):
            d[self._types[i]] = self._funcs[i]
        return d

    def register(self, cls: Any, func: Any = None) -> Any:
        if func is None:
            def take(f):
                self.register(cls, f)
                return f
            return take
        for i in range(len(self._types)):
            if self._types[i] == cls:
                self._funcs[i] = func
                return func
        self._types.append(cls)
        self._funcs.append(func)
        return func

    def dispatch(self, cls: Any) -> Any:
        best = -1
        for i in range(len(self._types)):
            t = self._types[i]
            if t == cls:
                return self._funcs[i]
            if issubclass(cls, t) and (best < 0 or issubclass(t, self._types[best])):
                best = i
        return self._default if best < 0 else self._funcs[best]

    def __call__(self, *args, **kw):
        if not args:
            raise TypeError("singledispatch function requires at least 1 positional argument")
        f = self.dispatch(type(args[0]))
        if kw:
            return f(*args, **kw)
        return f(*args)


def singledispatch(func: Any) -> Any:
    return _Dispatch(func)


class singledispatchmethod:
    """A method that picks its body by the type of its first argument."""

    def __init__(self, func: Any):
        self.dispatcher = _Dispatch(func)
        self.func = func

    def register(self, cls: Any, method: Any = None) -> Any:
        return self.dispatcher.register(cls, method)

    def __call__(self, obj: Any, /, *args, **kw):
        if not args:
            raise TypeError("singledispatchmethod requires at least 1 positional argument")
        f = self.dispatcher.dispatch(type(args[0]))
        if kw:
            return f(obj, *args, **kw)
        return f(obj, *args)
