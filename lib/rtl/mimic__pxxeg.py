# SPDX-License-Identifier: 0BSD
# ExceptionGroup, BaseExceptionGroup and what `except*` is made of
# (PySubExceptStar in compiler/pysub.inc).

from typing import Any


def _fits(cond: Any, e: Any) -> bool:
    if isinstance(cond, (type, tuple)):
        return isinstance(e, cond)
    return bool(cond(e))


def _checked(cond: Any) -> Any:
    if isinstance(cond, tuple) or isinstance(cond, type) or callable(cond):
        return cond
    raise TypeError("expected an exception type, a tuple of exception types, or a callable (other than a class)")


class BaseExceptionGroup(BaseException):
    def __init__(self, message: Any, exceptions: Any):
        super().__init__(message, exceptions)
        if not isinstance(message, str):
            raise TypeError("BaseExceptionGroup.__new__() argument 1 must be str, not " + type(message).__name__)
        if not isinstance(exceptions, (list, tuple)):
            raise TypeError("second argument (exceptions) must be a sequence")
        if len(exceptions) == 0:
            raise ValueError("second argument (exceptions) must be a non-empty sequence")
        i = 0
        for x in exceptions:
            if not isinstance(x, BaseException):
                raise ValueError(f"Item {i} of second argument (exceptions) is not an exception")
            if isinstance(self, Exception) and not isinstance(x, Exception):
                raise TypeError("Cannot nest BaseExceptions in an ExceptionGroup")
            i += 1
        self.message: Any = message
        self.exceptions: Any = tuple(exceptions)
        self._given: Any = exceptions

    def __str__(self) -> str:
        n = len(self.exceptions)
        return f"{self.message} ({n} sub-exception{'' if n == 1 else 's'})"

    def __repr__(self) -> str:
        return f"{type(self).__name__}({self.message!r}, {self._given!r})"

    def derive(self, excs: Any) -> Any:
        return group(self.message, excs)

    def _like(self, excs: Any) -> Any:
        g: Any = self.derive(excs)
        g.__cause__ = self.__cause__
        g.__context__ = self.__context__
        g.__traceback__ = self.__traceback__
        for n in getattr(self, "__notes__", ()):
            g.add_note(n)
        return g

    def split(self, condition: Any) -> Any:
        c: Any = _checked(condition)
        if _fits(c, self):
            return (self, None)
        yes: Any = []
        no: Any = []
        for x in self.exceptions:
            if isinstance(x, BaseExceptionGroup):
                a, b = x.split(c)
                if a is not None:
                    yes.append(a)
                if b is not None:
                    no.append(b)
            elif _fits(c, x):
                yes.append(x)
            else:
                no.append(x)
        if not yes:
            return (None, self)
        if not no:
            return (self._like(yes), None)
        return (self._like(yes), self._like(no))

    def subgroup(self, condition: Any) -> Any:
        return self.split(condition)[0]


class ExceptionGroup(BaseExceptionGroup, Exception):
    pass


def group(message: Any, excs: Any) -> Any:
    # BaseExceptionGroup(..) of nothing but Exceptions is an ExceptionGroup
    if isinstance(excs, (list, tuple)) and len(excs) > 0:
        for x in excs:
            if not isinstance(x, Exception):
                return BaseExceptionGroup(message, excs)
        return ExceptionGroup(message, excs)
    return BaseExceptionGroup(message, excs)


def _leaves(e: Any, out: Any) -> Any:
    if isinstance(e, BaseExceptionGroup):
        for x in e.exceptions:
            _leaves(x, out)
    else:
        out.append(id(e))
    return out


class Star:
    # the state of one try statement with `except*` arms
    def __init__(self, e: Any):
        self.orig: Any = e
        self.rest: Any = e
        self.part: Any = None
        self.raised: Any = []
        self.again: Any = []

    def take(self, types: Any) -> bool:
        for t in types if isinstance(types, tuple) else (types,):
            if issubclass(t, BaseExceptionGroup):
                raise TypeError("catching ExceptionGroup with except* is not allowed. Use except instead.")
        self.part = None
        r: Any = self.rest
        if r is None:
            return False
        if isinstance(r, BaseExceptionGroup):
            self.part, self.rest = r.split(types)
        elif isinstance(r, types):
            self.part = group("", (r,))
            self.rest = None
        return self.part is not None

    def threw(self, e: Any) -> None:
        if e is self.part:
            self.again.append(e)
        else:
            self.raised.append(e)

    def end(self) -> None:
        o: Any = self.orig
        if not isinstance(o, BaseExceptionGroup):
            if self.raised:
                raise self.raised[0]
            if self.again:
                raise self.again[0]
            if self.rest is not None:
                raise o
            return
        back: Any = None
        if self.rest is not None or self.again:
            ids: Any = [] if self.rest is None else _leaves(self.rest, [])
            for g in self.again:
                _leaves(g, ids)
            back = o.subgroup(lambda x: not isinstance(x, BaseExceptionGroup) and id(x) in ids)
            if len(ids) == len(_leaves(o, [])):
                back = o
        if not self.raised:
            if back is not None:
                raise back
            return
        if back is not None:
            self.raised.append(back)
        raise group("", self.raised)
