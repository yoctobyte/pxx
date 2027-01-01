# SPDX-License-Identifier: 0BSD
"""inspect for Nil Python: signatures, members, documentation and the is.. tests.

There is no source text and no frame at run time: getsource and its like raise
OSError, currentframe answers None."""
from enum import IntEnum
from typing import Any

import _pxxattr

CO_VARARGS = 4
CO_VARKEYWORDS = 8
CO_GENERATOR = 32
CO_COROUTINE = 128
CO_ASYNC_GENERATOR = 512

CORO_CREATED = "CORO_CREATED"
CORO_RUNNING = "CORO_RUNNING"
CORO_SUSPENDED = "CORO_SUSPENDED"
CORO_CLOSED = "CORO_CLOSED"


def getcoroutinestate(coroutine: Any) -> str:
    if coroutine.cr_running:
        return CORO_RUNNING
    if coroutine.cr_done:
        return CORO_CLOSED
    return CORO_SUSPENDED if coroutine.cr_begun else CORO_CREATED


class _empty:
    pass


class _ParameterKind(IntEnum):
    POSITIONAL_ONLY = 0
    POSITIONAL_OR_KEYWORD = 1
    VAR_POSITIONAL = 2
    KEYWORD_ONLY = 3
    VAR_KEYWORD = 4

    def __str__(self) -> str:
        return self.name

    @property
    def description(self):
        return ("positional-only", "positional or keyword", "variadic positional", "keyword-only",
                "variadic keyword")[int(self)]


def _tname(o: Any) -> str:
    return type(o).__name__


def isclass(object: Any) -> bool:
    return isinstance(object, type)


def ismodule(object: Any) -> bool:
    return _tname(object) == "module"


def _is_static(m: Any) -> bool:
    # a method value of a class that is not given its first parameter
    if hasattr(m, "__self__"):
        return False
    try:
        return tuple(m.__code__.co_varnames)[:1] not in (("cls",), ("klass",))
    except AttributeError:
        return False


def isfunction(object: Any) -> bool:
    kind = _tname(object)
    if kind == "method":
        return _is_static(object)
    return kind == "function" and not isbuiltin(object)


def ismethod(object: Any) -> bool:
    return _tname(object) == "method" and not _is_static(object)


def isbuiltin(object: Any) -> bool:
    kind = _tname(object)
    return kind == "builtin_function_or_method" or (kind == "function" and repr(object)[:9] == "<built-in")


def isroutine(object: Any) -> bool:
    return _tname(object) in ("function", "method", "builtin_function_or_method", "method_descriptor")


def ismethoddescriptor(object: Any) -> bool:
    return _tname(object) == "method_descriptor"


def isdatadescriptor(object: Any) -> bool:
    if isclass(object) or isroutine(object):
        return False
    return hasattr(type(object), "__set__") or hasattr(type(object), "__delete__")


def isgenerator(object: Any) -> bool:
    return _tname(object) == "generator"


def iscoroutine(object: Any) -> bool:
    return _tname(object) == "coroutine"


def isawaitable(object: Any) -> bool:
    return hasattr(object, "__await__")


def _unwrap(obj: Any) -> Any:
    # the function a method or a functools.partial is of
    while True:
        if ismethod(obj):
            obj = obj.__func__
        elif _tname(obj) == "partial":
            obj = obj.func
        else:
            return obj


class _Mark:
    pass


_is_coroutine_mark = _Mark()


def markcoroutinefunction(func: Any) -> Any:
    if hasattr(func, "__func__"):
        func.__func__._is_coroutine_marker = _is_coroutine_mark
        return func.__func__
    func._is_coroutine_marker = _is_coroutine_mark
    return func


def _codeflag(obj: Any, flag: int) -> bool:
    obj = _unwrap(obj)
    if not (isfunction(obj) or ismethod(obj)):
        return False
    return bool(obj.__code__.co_flags & flag)


def iscoroutinefunction(obj: Any) -> bool:
    if _codeflag(obj, CO_COROUTINE):
        return True
    return getattr(_unwrap(obj), "_is_coroutine_marker", None) is _is_coroutine_mark


def isasyncgenfunction(obj: Any) -> bool:
    return _codeflag(obj, CO_ASYNC_GENERATOR)


def isasyncgen(object: Any) -> bool:
    return _tname(object) == "async_generator"


def istraceback(object: Any) -> bool:
    return _tname(object) == "traceback"


def isframe(object: Any) -> bool:
    return False


def iscode(object: Any) -> bool:
    return _tname(object) == "code"


def isgeneratorfunction(obj: Any) -> bool:
    return _codeflag(obj, CO_GENERATOR)


def isabstract(object: Any) -> bool:
    if not isclass(object):
        return False
    return bool(getattr(object, "__abstractmethods__", None))


def getmembers(object: Any, predicate: Any = None) -> list:
    out = []
    for name in sorted(dir(object)):
        try:
            value: Any = _pxxattr.attr(object, name)
        except AttributeError:
            continue
        if predicate is None or predicate(value):
            out.append((name, value))
    return out


class _Unset:
    pass


_unset: Any = _Unset()


def getattr_static(obj: Any, attr: str, default: Any = _unset) -> Any:
    """The attribute without asking __getattr__. A property is read, where
    CPython answers the property object."""
    own: Any = getattr(obj, "__dict__", None)
    if own is not None and not isclass(obj) and attr in own:
        return own[attr]
    if attr in dir(obj):
        return _pxxattr.attr(obj, attr)
    if default is not _unset:
        return default
    raise AttributeError(attr)


def getmro(cls: Any):
    return cls.__mro__


def cleandoc(doc: str) -> str:
    lines = doc.expandtabs().split("\n")
    margin = -1
    for line in lines[1:]:
        text = line.lstrip(" ")
        if text and (margin < 0 or len(line) - len(text) < margin):
            margin = len(line) - len(text)
    lines[0] = lines[0].lstrip(" ")
    if margin > 0:
        for i in range(1, len(lines)):
            lines[i] = lines[i][margin:]
    while lines and not lines[-1]:
        lines.pop()
    while lines and not lines[0]:
        lines.pop(0)
    return "\n".join(lines)


def getdoc(object: Any):
    doc = object.__doc__
    if doc is None and isclass(object):
        for base in object.__mro__:
            if base.__name__ != "object" and base.__doc__ is not None:
                doc = base.__doc__
                break
    if not isinstance(doc, str):
        return None
    return cleandoc(doc)


def unwrap(func: Any, *, stop: Any = None) -> Any:
    seen = 0
    while hasattr(func, "__wrapped__"):
        if stop is not None and stop(func):
            break
        func = func.__wrapped__
        seen += 1
        if seen > 1000:
            raise ValueError("wrapper loop when unwrapping %r" % (func,))
    return func


def get_annotations(obj: Any, *, globals: Any = None, locals: Any = None, eval_str: bool = False) -> dict:
    return dict(obj.__annotations__)


def getfile(object: Any) -> str:
    raise OSError("source code not available")


def getsourcefile(object: Any):
    raise OSError("source code not available")


def getsourcelines(object: Any):
    raise OSError("could not get source code")


def getsource(object: Any) -> str:
    raise OSError("could not get source code")


def getmodulename(path: str):
    name = path.replace("\\", "/").split("/")[-1]
    for suffix in (".py", ".pyc", ".npy"):
        if name.endswith(suffix):
            return name[:-len(suffix)]
    return None


def currentframe():
    return None


def stack(context: int = 1) -> list:
    return []


def formatannotation(annotation: Any, base_module: Any = None) -> str:
    if isinstance(annotation, type):
        if annotation.__module__ == "builtins":
            return annotation.__qualname__
        return annotation.__module__ + "." + annotation.__qualname__
    return repr(annotation)


class Parameter:
    POSITIONAL_ONLY = _ParameterKind.POSITIONAL_ONLY
    POSITIONAL_OR_KEYWORD = _ParameterKind.POSITIONAL_OR_KEYWORD
    VAR_POSITIONAL = _ParameterKind.VAR_POSITIONAL
    KEYWORD_ONLY = _ParameterKind.KEYWORD_ONLY
    VAR_KEYWORD = _ParameterKind.VAR_KEYWORD
    empty = _empty

    def __init__(self, name: str, kind: Any, *, default: Any = _empty, annotation: Any = _empty):
        if not name.isidentifier():
            raise ValueError("%r is not a valid parameter name" % name)
        self.name = name
        self.kind: Any = _ParameterKind(int(kind))
        if default is not _empty and int(kind) in (2, 4):
            raise ValueError("%s parameters cannot have default values" % self.kind.description)
        self.default: Any = default
        self.annotation: Any = annotation
        self._shown = ""                # the annotation as written

    def replace(self, *, name: Any = _empty, kind: Any = _empty, annotation: Any = _empty, default: Any = _empty):
        p = Parameter(self.name if name is _empty else name, self.kind if kind is _empty else kind,
                      default=self.default if default is _empty else default,
                      annotation=self.annotation if annotation is _empty else annotation)
        if annotation is _empty:
            p._shown = self._shown
        return p

    def __str__(self) -> str:
        out = self.name
        if self.annotation is not _empty:
            out += ": " + (self._shown or formatannotation(self.annotation))
        if self.default is not _empty:
            out += (" = " if self.annotation is not _empty else "=") + repr(self.default)
        if int(self.kind) == 2:
            out = "*" + out
        elif int(self.kind) == 4:
            out = "**" + out
        return out

    def __repr__(self) -> str:
        return '<Parameter "' + str(self) + '">'

    def __eq__(self, other: Any) -> bool:
        if not isinstance(other, Parameter):
            return NotImplemented
        return (self.name == other.name and int(self.kind) == int(other.kind) and
                self.default == other.default and self.annotation == other.annotation)

    def __hash__(self):
        return hash((self.name, int(self.kind)))


class BoundArguments:
    def __init__(self, signature: Any, arguments: dict):
        self.signature: Any = signature
        self.arguments: dict = arguments

    @property
    def args(self) -> tuple:
        out = []
        for name, p in self.signature.parameters.items():
            if int(p.kind) >= 3 or name not in self.arguments:
                break
            if int(p.kind) == 2:
                out.extend(self.arguments[name])
            else:
                out.append(self.arguments[name])
        return tuple(out)

    @property
    def kwargs(self) -> dict:
        out = {}
        named = False
        for name, p in self.signature.parameters.items():
            if not named:
                if int(p.kind) >= 3:
                    named = True
                elif name not in self.arguments:
                    named = True
                    continue
            if not named or name not in self.arguments:
                continue
            if int(p.kind) == 4:
                out.update(self.arguments[name])
            else:
                out[name] = self.arguments[name]
        return out

    def apply_defaults(self) -> None:
        full = {}
        for name, p in self.signature.parameters.items():
            if name in self.arguments:
                full[name] = self.arguments[name]
            elif p.default is not _empty:
                full[name] = p.default
            elif int(p.kind) == 2:
                full[name] = ()
            elif int(p.kind) == 4:
                full[name] = {}
        self.arguments = full

    def __eq__(self, other: Any) -> bool:
        if not isinstance(other, BoundArguments):
            return NotImplemented
        return self.signature == other.signature and self.arguments == other.arguments

    def __repr__(self) -> str:
        return "<BoundArguments (" + ", ".join([k + "=" + repr(v) for k, v in self.arguments.items()]) + ")>"


class Signature:
    empty = _empty

    def __init__(self, parameters: Any = None, *, return_annotation: Any = _empty):
        d = {}
        top = 0
        dflt = False
        for p in parameters or ():
            k = int(p.kind)
            if k < top:
                raise ValueError("wrong parameter order: %s parameter before %s parameter" % (
                    _ParameterKind(top).description, p.kind.description))
            top = k
            if k < 2:
                if p.default is not _empty:
                    dflt = True
                elif dflt:
                    raise ValueError("non-default argument follows default argument")
            if p.name in d:
                raise ValueError("duplicate parameter name: %r" % p.name)
            d[p.name] = p
        self.parameters: dict = d
        self.return_annotation: Any = return_annotation
        self._shown = ""

    @classmethod
    def from_callable(cls, obj: Any, **kw):
        return signature(obj)

    def replace(self, *, parameters: Any = _empty, return_annotation: Any = _empty):
        s = Signature(self.parameters.values() if parameters is _empty else parameters,
                      return_annotation=self.return_annotation if return_annotation is _empty else return_annotation)
        if return_annotation is _empty:
            s._shown = self._shown
        return s

    def _fill(self, args: tuple, kwargs: dict, partial: bool) -> BoundArguments:
        found = {}
        rest = list(args)
        named = dict(kwargs)
        takes_kw = ""
        for name, p in self.parameters.items():
            k = int(p.kind)
            if k == 2:
                if rest:
                    found[name] = tuple(rest)
                    rest = []
            elif k == 4:
                takes_kw = name
            elif k < 2 and rest:
                if k == 1 and name in named:
                    raise TypeError("multiple values for argument %r" % name)
                found[name] = rest.pop(0)
            elif k != 0 and name in named:
                found[name] = named.pop(name)
            elif p.default is _empty and not partial:
                if k == 0 and name in named:
                    raise TypeError("%r parameter is positional only, but was passed as a keyword" % name)
                raise TypeError("missing a required %sargument: %r" % ("keyword-only " if k == 3 else "", name))
        if rest:
            raise TypeError("too many positional arguments")
        if named:
            if not takes_kw:
                raise TypeError("got an unexpected keyword argument %r" % list(named)[0])
            found[takes_kw] = named
        return BoundArguments(self, found)

    def bind(self, *args, **kwargs):
        return self._fill(args, kwargs, False)

    def bind_partial(self, *args, **kwargs):
        return self._fill(args, kwargs, True)

    def __eq__(self, other: Any) -> bool:
        if not isinstance(other, Signature):
            return NotImplemented
        return (list(self.parameters.values()) == list(other.parameters.values()) and
                self.return_annotation == other.return_annotation)

    def format(self, *, max_width: Any = None, quote_annotation_strings: bool = True) -> str:
        out = []
        slash = False
        star = True
        for p in self.parameters.values():
            k = int(p.kind)
            if k == 0:
                slash = True
            elif slash:
                out.append("/")
                slash = False
            if k == 2:
                star = False
            elif k == 3 and star:
                out.append("*")
                star = False
            out.append(str(p))
        if slash:
            out.append("/")
        text = "(" + ", ".join(out) + ")"
        if max_width is not None and len(text) > max_width:
            text = "(\n    " + ",\n    ".join(out) + "\n)"
        if self.return_annotation is not _empty:
            text += " -> " + (self._shown or formatannotation(self.return_annotation))
        return text

    def __str__(self) -> str:
        return self.format()

    def __repr__(self) -> str:
        return "<Signature " + str(self) + ">"


_KINDS = {"p": 0, "a": 1, "s": 2, "k": 3, "w": 4}


def _shown(text: str, value: Any) -> str:
    """An annotation no type stands for, as it was written."""
    if text[:1] == "'" or isinstance(value, type) or value is None:
        return ""
    return text


def _of_function(f: Any, skip: int) -> Signature:
    try:
        rows: Any = f.__pxxsig__
        notes: Any = f.__annotations__
    except AttributeError:
        raise ValueError("no signature found for builtin %r" % (f,)) from None
    params = []
    ret: Any = _empty
    ret_text = ""
    for kind, name, text, has, default in rows:
        if kind == "g":
            continue
        if kind == "r":
            ret = notes["return"]
            ret_text = _shown(text, ret)
            continue
        if skip > 0:
            skip -= 1
            continue
        p = Parameter(name, _KINDS[kind], default=default if has else _empty,
                      annotation=notes[name] if text else _empty)
        if text:
            p._shown = _shown(text, p.annotation)
        params.append(p)
    s = Signature(params, return_annotation=ret)
    s._shown = ret_text
    return s


def signature(obj: Any, *, follow_wrapped: bool = True, globals: Any = None, locals: Any = None,
              eval_str: bool = False) -> Signature:
    if follow_wrapped:
        obj = unwrap(obj)
    if not callable(obj):
        raise TypeError("%r is not a callable object" % (obj,))
    if _tname(obj) == "partial":
        return _of_partial(obj)
    if isclass(obj):
        init: Any = getattr(obj, "__init__", None)
        if init is None:
            return Signature()
        s = _of_function(init, 1)
        return Signature(s.parameters.values())
    if isfunction(obj) or ismethod(obj) or isbuiltin(obj):
        return _of_function(obj, 0)
    return _of_function(getattr(obj, "__call__"), 0)


def _of_partial(obj: Any) -> Signature:
    s = signature(obj.func)
    n = len(obj.args)
    out = []
    late = False
    for name, p in s.parameters.items():
        k = int(p.kind)
        if n > 0 and k < 2:
            n -= 1
            continue
        if name in obj.keywords and k in (1, 3):
            p = p.replace(default=obj.keywords[name], kind=3)
            late = True
        elif late and k == 1:
            p = p.replace(kind=3)
        elif late and k == 2:
            continue
        out.append(p)
    r = Signature(out, return_annotation=s.return_annotation)
    r._shown = s._shown
    return r


class FullArgSpec:
    def __init__(self, args: Any, varargs: Any, varkw: Any, defaults: Any, kwonlyargs: Any, kwonlydefaults: Any,
                 annotations: Any):
        self.args: Any = args
        self.varargs: Any = varargs
        self.varkw: Any = varkw
        self.defaults: Any = defaults
        self.kwonlyargs: Any = kwonlyargs
        self.kwonlydefaults: Any = kwonlydefaults
        self.annotations: Any = annotations

    def _all(self) -> tuple:
        return (self.args, self.varargs, self.varkw, self.defaults, self.kwonlyargs, self.kwonlydefaults,
                self.annotations)

    def __iter__(self):
        return iter(self._all())

    def __getitem__(self, i: int) -> Any:
        return self._all()[i]

    def __len__(self) -> int:
        return 7

    def __repr__(self) -> str:
        return ("FullArgSpec(args=%r, varargs=%r, varkw=%r, defaults=%r, kwonlyargs=%r, kwonlydefaults=%r, "
                "annotations=%r)" % self._all())


def getfullargspec(func: Any) -> FullArgSpec:
    if ismethod(func):
        func = func.__func__
    f: Any = func.__init__ if isclass(func) else func
    try:
        s = _of_function(f, 0)
    except ValueError as e:
        raise TypeError("unsupported callable") from e
    args = []
    only = []
    varargs: Any = None
    varkw: Any = None
    defaults = []
    kwd = {}
    notes = {}
    if s.return_annotation is not _empty:
        notes["return"] = s.return_annotation
    for name, p in s.parameters.items():
        k = int(p.kind)
        if k < 2:
            args.append(name)
            if p.default is not _empty:
                defaults.append(p.default)
        elif k == 2:
            varargs = name
        elif k == 3:
            only.append(name)
            if p.default is not _empty:
                kwd[name] = p.default
        else:
            varkw = name
        if p.annotation is not _empty:
            notes[name] = p.annotation
    return FullArgSpec(args, varargs, varkw, tuple(defaults) if defaults else None, only, kwd if kwd else None, notes)
