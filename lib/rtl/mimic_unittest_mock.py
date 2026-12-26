# SPDX-License-Identifier: 0BSD
# unittest.mock: Mock, MagicMock and the rest, patch, patch.object, patch.dict.
# patch("a.b.f") takes its target as text, and names are bound when a program is
# compiled: the compiler turns such a text into a _Target that can read and store
# it. One that is only put together at run time is refused.
import io
from typing import Any

_pxxmockown = True


class _Sentinel:
    def __init__(self, name: Any):
        self.name: Any = name

    def __repr__(self) -> str:
        return "sentinel." + self.name

    def __reduce__(self) -> Any:
        return "sentinel." + self.name


class _Sentinels:
    def __init__(self):
        self.__dict__["_made"] = {}

    def __getattr__(self, name: str) -> Any:
        if name.startswith("__"):
            raise AttributeError(name)
        made: Any = self.__dict__["_made"]
        if name not in made:
            made[name] = _Sentinel(name)
        return made[name]


sentinel = _Sentinels()
DEFAULT: Any = _Sentinel("DEFAULT")
_missing: Any = _Sentinel("MISSING")
FILTER_DIR = True


class _Any:
    def __eq__(self, other: Any) -> bool:
        return True

    def __ne__(self, other: Any) -> bool:
        return False

    def __repr__(self) -> str:
        return "<ANY>"

    def __hash__(self) -> int:
        return 1


ANY = _Any()


def _args_text(name: Any, args: Any, kwargs: Any) -> str:
    parts: Any = [repr(a) for a in args]
    for k in kwargs:
        parts.append("%s=%r" % (k, kwargs[k]))
    return "%s(%s)" % (name, ", ".join(parts))


def _as_call(x: Any) -> Any:
    """(name, args, kwargs) of a call, or of a tuple that stands for one."""
    if isinstance(x, _Call):
        c: Any = x
        return c._pxxn, c._pxxa, c._pxxk
    name: Any = ""
    args: Any = ()
    kwargs: Any = {}
    if isinstance(x, tuple):
        for part in x:
            if isinstance(part, str):
                name = part
            elif isinstance(part, tuple):
                args = part
            elif isinstance(part, dict):
                kwargs = part
    return name, args, kwargs


class _Call:
    """call(1, a=2), call.method(3): also what call_args and mock_calls hold."""

    def __init__(self, name: Any = "", args: Any = (), kwargs: Any = None, two: Any = False, parent: Any = None,
                 made: Any = False):
        d: Any = self.__dict__
        d["_pxxn"] = name
        d["_pxxa"] = args
        d["_pxxk"] = {} if kwargs is None else kwargs
        d["_pxxtwo"] = two
        d["_pxxparent"] = parent
        d["_pxxmade"] = made

    def __call__(self, *args: Any, **kwargs: Any) -> Any:
        me: Any = self
        n = me._pxxn
        if me._pxxmade:
            n = n + "()"
        return _Call(n, args, kwargs, False, self, True)

    def __getattr__(self, attr: str) -> Any:
        if attr.startswith("__"):
            raise AttributeError(attr)
        me: Any = self
        if attr == "args":
            return me._pxxa
        if attr == "kwargs":
            return me._pxxk
        n = me._pxxn
        if me._pxxmade:
            n = n + "()"
        return _Call(n + "." + attr if n else attr, (), {}, False, self, False)

    def __eq__(self, other: Any) -> bool:
        if not isinstance(other, (_Call, tuple)):
            return False
        n1, a1, k1 = _as_call(self)
        n2, a2, k2 = _as_call(other)
        return n1 == n2 and a1 == a2 and k1 == k2

    def __ne__(self, other: Any) -> bool:
        return not self.__eq__(other)

    def __hash__(self) -> int:
        return 7

    def __len__(self) -> int:
        me: Any = self
        return 2 if me._pxxtwo else 3

    def __getitem__(self, i: Any) -> Any:
        me: Any = self
        t: Any = (me._pxxa, me._pxxk) if me._pxxtwo else (me._pxxn, me._pxxa, me._pxxk)
        return t[i]

    def __iter__(self) -> Any:
        me: Any = self
        t: Any = (me._pxxa, me._pxxk) if me._pxxtwo else (me._pxxn, me._pxxa, me._pxxk)
        return iter(t)

    def __repr__(self) -> str:
        me: Any = self
        n = me._pxxn
        if not me._pxxmade and not me._pxxtwo and n and me._pxxparent is not None:
            return n
        if not n:
            n = "call"
        elif not n.startswith("()"):
            n = "call." + n
        else:
            n = "call" + n
        return _args_text(n, me._pxxa, me._pxxk)

    def call_list(self) -> Any:
        r: Any = []
        c: Any = self
        while c is not None:
            if c._pxxmade:
                r.append(c)
            c = c._pxxparent
        r.reverse()
        return _CallList(r)


call = _Call()


class _CallList(list):
    def __contains__(self, value: Any) -> bool:
        if not isinstance(value, list):
            for x in self:
                if x == value:
                    return True
            return False
        n = len(value)
        for i in range(0, len(self) - n + 1):
            same = True
            for j in range(n):
                if self[i + j] != value[j]:
                    same = False
                    break
            if same:
                return True
        return False


_asserts = ("assert_called", "assert_called_once", "assert_called_with", "assert_called_once_with", "assert_any_call",
            "assert_has_calls", "assert_not_called")
_serial = [0]


def _spec_names(spec: Any) -> Any:
    if isinstance(spec, (list, tuple)):
        return list(spec)
    names: Any = list(dir(spec))
    return names


class NonCallableMock:
    def __init__(self, spec: Any = None, side_effect: Any = None, return_value: Any = DEFAULT, wraps: Any = None,
                 name: Any = None, spec_set: Any = None, unsafe: Any = False, **kwargs: Any):
        d: Any = self.__dict__
        _serial[0] += 1
        d["_pxx_id"] = _serial[0]
        d["_pxx_name"] = name
        d["_pxx_parent"] = None
        d["_pxx_newname"] = ""
        d["_pxx_kids"] = {}
        d["_pxx_gone"] = []
        d["_pxx_ret"] = return_value
        d["_pxx_side"] = None
        d["_pxx_iter"] = None
        d["_pxx_wraps"] = wraps
        d["_pxx_unsafe"] = unsafe
        d["_pxx_sealed"] = False
        d["_pxx_magic"] = {}
        d["_pxx_set_only"] = spec_set is not None
        d["_pxx_spec"] = None
        d["_pxx_names"] = None
        d["called"] = False
        d["call_count"] = 0
        d["call_args"] = None
        d["call_args_list"] = _CallList()
        d["mock_calls"] = _CallList()
        d["method_calls"] = _CallList()
        if spec_set is not None:
            spec = spec_set
        if spec is not None:
            self.mock_add_spec(spec, spec_set is not None)
        self.side_effect = side_effect
        if kwargs:
            self.configure_mock(**kwargs)

    def mock_add_spec(self, spec: Any, spec_set: Any = False) -> None:
        d: Any = self.__dict__
        d["_pxx_names"] = _spec_names(spec)
        d["_pxx_set_only"] = spec_set
        if not isinstance(spec, (list, tuple)):
            d["_pxx_spec"] = spec

    @property
    def __class__(self) -> Any:
        s: Any = self.__dict__["_pxx_spec"]
        if s is None:
            return type(self)
        return s if isinstance(s, type) else type(s)

    def _pxx_child(self, name: Any) -> Any:
        """The mock an attribute, or a return value, is."""
        me: Any = self
        if me._pxx_sealed:
            raise AttributeError("Cannot set " + _path(self) + "." + name if name else
                                 "Cannot set " + _path(self) + "()")
        kind: Any = type(self)
        if kind is AsyncMock or kind is NonCallableMock:
            kind = Mock
        elif kind is NonCallableMagicMock or kind is PropertyMock:
            kind = MagicMock
        k: Any = me._get_child_mock(_kind=kind)
        k.__dict__["_pxx_parent"] = self
        k.__dict__["_pxx_newname"] = name if name else "()"
        return k

    def _get_child_mock(self, **kw: Any) -> Any:
        kind: Any = kw.pop("_kind", None)
        if kind is None:
            kind = type(self)
        return kind(**kw)

    def __getattr__(self, name: str) -> Any:
        d: Any = self.__dict__
        if name.startswith("_pxxdun"):
            name = name[7:]     # m.__len__.return_value: see PySubMockNames in the compiler
        if name == "return_value":
            if d["_pxx_ret"] is DEFAULT:
                w: Any = d["_pxx_wraps"]
                d["_pxx_ret"] = self._pxx_child("")
            return d["_pxx_ret"]
        if name == "side_effect":
            return d["_pxx_side"]
        if name.startswith("__") and name.endswith("__"):
            if name in d["_pxx_magic"]:
                return d["_pxx_magic"][name]
            if name in _magics and isinstance(self, _Magic):
                m: Any = self._pxx_child(name)
                dflt: Any = _magic_default(self, name)
                if dflt is not DEFAULT:
                    m.return_value = dflt
                d["_pxx_magic"][name] = m
                return m
            raise AttributeError(name)
        if name in d["_pxx_gone"]:
            raise AttributeError(name)
        kids: Any = d["_pxx_kids"]
        if name in kids:
            return kids[name]
        names: Any = d["_pxx_names"]
        if names is not None and name not in names:
            raise AttributeError("Mock object has no attribute %r" % name)
        if names is None and not d["_pxx_unsafe"]:
            if name.startswith("assert") or name.startswith("assret") or name.startswith("asert") or \
                    name.startswith("aseert") or name.startswith("assrt") or name in ("called_once", "called_with",
                                                                                      "called_once_with", "not_called"):
                raise AttributeError("%r is not a valid assertion. Use a spec for the mock if %r is meant to be an attribute."
                                     % (name, name))
        if d["_pxx_sealed"]:
            raise AttributeError(_path(self) + "." + name)
        k: Any = self._pxx_child(name)
        w2: Any = d["_pxx_wraps"]
        if w2 is not None:
            k.__dict__["_pxx_wraps"] = getattr(w2, name)
        kids[name] = k
        return k

    def __setattr__(self, name: str, value: Any) -> None:
        d: Any = self.__dict__
        if name.startswith("_pxxdun"):
            name = name[7:]
        if name == "return_value":
            d["_pxx_ret"] = value
            _adopt(self, value, "")
            return
        if name == "side_effect":
            d["_pxx_side"] = value
            d["_pxx_iter"] = None
            if value is not None and not callable(value) and not _is_exc(value):
                d["_pxx_iter"] = iter(value)
            return
        if name in d and not name.startswith("__"):
            d[name] = value
            return
        if name.startswith("__") and name.endswith("__"):
            if name not in _magics:
                raise AttributeError("Attempting to set unsupported magic method %r." % name)
            if isinstance(value, NonCallableMock):
                _adopt(self, value, name)
                d["_pxx_magic"][name] = value
            else:
                f: Any = value
                d["_pxx_magic"][name] = lambda *a: f(self, *a)
            return
        names: Any = d["_pxx_names"]
        if d["_pxx_set_only"] and names is not None and name not in names:
            raise AttributeError("Mock object has no attribute '%s'" % name)
        if d["_pxx_sealed"] and name not in d["_pxx_kids"]:
            raise AttributeError("Cannot set " + _path(self) + "." + name)
        _adopt(self, value, name)
        d["_pxx_kids"][name] = value
        if name in d["_pxx_gone"]:
            d["_pxx_gone"].remove(name)

    def __delattr__(self, name: str) -> None:
        d: Any = self.__dict__
        if name in d["_pxx_gone"]:
            raise AttributeError(name)
        d["_pxx_kids"].pop(name, None)
        d["_pxx_gone"].append(name)

    def __dir__(self) -> Any:
        d: Any = self.__dict__
        r: Any = [n for n in (d["_pxx_names"] or []) if not n.startswith("_")]
        r += list(_asserts) + ["attach_mock", "call_args", "call_args_list", "call_count", "called", "configure_mock",
                               "method_calls", "mock_add_spec", "mock_calls", "reset_mock", "return_value", "side_effect"]
        r += [k for k in d["_pxx_kids"] if k not in r]
        return sorted(r)

    def __repr__(self) -> str:
        me: Any = self
        n = _path(self)
        text = "<" + type(self).__name__
        if n != "mock" or me._pxx_name or me._pxx_parent is not None:
            text += " name=%r" % n
        s: Any = me._pxx_spec
        if s is not None:
            text += " %s=%r" % ("spec_set" if me._pxx_set_only else "spec",
                                s.__name__ if isinstance(s, type) else type(s).__name__)
        return text + " id='%d'>" % id(self)

    def configure_mock(self, **kwargs: Any) -> None:
        for key in sorted(kwargs, key=lambda k: k.count(".")):
            parts = key.split(".")
            o: Any = self
            for p in parts[:-1]:
                o = getattr(o, "_pxxdun" + p if p.startswith("__") else p)
            setattr(o, parts[-1], kwargs[key])

    def attach_mock(self, mock: Any, attribute: Any) -> None:
        m: Any = mock
        m.__dict__["_pxx_parent"] = None
        m.__dict__["_pxx_name"] = None
        m.__dict__["_pxx_newname"] = ""
        setattr(self, attribute, mock)

    def reset_mock(self, visited: Any = None, *, return_value: Any = False, side_effect: Any = False) -> None:
        if visited is None:
            visited = []
        me: Any = self
        if me._pxx_id in visited:
            return
        visited.append(me._pxx_id)
        d: Any = self.__dict__
        d["called"] = False
        d["call_count"] = 0
        d["call_args"] = None
        d["call_args_list"] = _CallList()
        d["mock_calls"] = _CallList()
        d["method_calls"] = _CallList()
        if return_value:
            d["_pxx_ret"] = DEFAULT
        if side_effect:
            d["_pxx_side"] = None
            d["_pxx_iter"] = None
        kids: Any = list(d["_pxx_kids"].values()) + list(d["_pxx_magic"].values())
        for k in kids:
            if isinstance(k, NonCallableMock):
                k.reset_mock(visited, return_value=return_value, side_effect=side_effect)
        r: Any = d["_pxx_ret"]
        if isinstance(r, NonCallableMock) and r is not self:
            r.reset_mock(visited)

    # --- what was called

    def _pxx_who(self) -> str:
        me: Any = self
        return me._pxx_name or me._pxx_newname or "mock"

    def assert_not_called(self) -> None:
        me: Any = self
        if me.call_count:
            raise AssertionError("Expected '%s' to not have been called. Called %s times.%s"
                                 % (self._pxx_who(), me.call_count, self._pxx_calls_text()))

    def _pxx_calls_text(self) -> str:
        me: Any = self
        if not me.mock_calls:
            return ""
        return "\nCalls: " + _list_text(me.mock_calls) + "."

    def assert_called(self) -> None:
        me: Any = self
        if me.call_count == 0:
            raise AssertionError("Expected '%s' to have been called." % self._pxx_who())

    def assert_called_once(self) -> None:
        me: Any = self
        if me.call_count != 1:
            raise AssertionError("Expected '%s' to have been called once. Called %s times.%s"
                                 % (self._pxx_who(), me.call_count, self._pxx_calls_text()))

    def assert_called_with(self, *args: Any, **kwargs: Any) -> None:
        me: Any = self
        who = self._pxx_who()
        if me.call_args is None:
            raise AssertionError("expected call not found.\nExpected: %s\n  Actual: not called."
                                 % _args_text(who, args, kwargs))
        if me.call_args != _Call("", args, kwargs, True):
            a: Any = me.call_args
            raise AssertionError("expected call not found.\nExpected: %s\n  Actual: %s"
                                 % (_args_text(who, args, kwargs), _args_text(who, a.args, a.kwargs)))

    def assert_called_once_with(self, *args: Any, **kwargs: Any) -> None:
        me: Any = self
        if me.call_count != 1:
            raise AssertionError("Expected '%s' to be called once. Called %s times.%s"
                                 % (self._pxx_who(), me.call_count, self._pxx_calls_text()))
        self.assert_called_with(*args, **kwargs)

    def assert_any_call(self, *args: Any, **kwargs: Any) -> None:
        me: Any = self
        want = _Call("", args, kwargs, True)
        for c in me.call_args_list:
            if c == want:
                return
        raise AssertionError("%s call not found" % _args_text(self._pxx_who(), args, kwargs))

    def assert_has_calls(self, calls: Any, any_order: Any = False) -> None:
        me: Any = self
        want: Any = list(calls)
        if not any_order:
            if want not in me.mock_calls:
                raise AssertionError("Calls not found.\nExpected: %s\n  Actual: %s"
                                     % (_list_text(want), _list_text(me.mock_calls)))
            return
        have: Any = list(me.mock_calls)
        lost: Any = []
        for c in want:
            hit = -1
            for i in range(len(have)):
                if have[i] == c:
                    hit = i
                    break
            if hit < 0:
                lost.append(c)
            else:
                del have[hit]
        if lost:
            raise AssertionError("%r does not contain all of %r in its call list, found %r instead"
                                 % (self._pxx_who(), tuple(lost), have))


def _list_text(calls: Any) -> str:
    parts: Any = [repr(c) for c in calls]
    line = "[" + ", ".join(parts) + "]"
    if len(line) <= 80:
        return line
    return "[" + ",\n ".join(parts) + "]"


def _is_exc(v: Any) -> bool:
    return isinstance(v, BaseException) or isinstance(v, type) and issubclass(v, BaseException)


def _isinst(x: Any, k: Any) -> bool:
    """isinstance, of the files of a program with mocks."""
    if isinstance(x, NonCallableMock):
        s: Any = x.__dict__["_pxx_spec"]
        if s is not None:
            if not isinstance(s, type):
                s = type(s)
            for c in k if isinstance(k, tuple) else (k,):
                if issubclass(s, c):
                    return True
    return isinstance(x, k)


def _adopt(parent: Any, value: Any, name: Any) -> None:
    """A mock that is set as an attribute reports its calls to its new parent."""
    if not isinstance(value, NonCallableMock):
        return
    v: Any = value
    if v._pxx_parent is not None or v._pxx_name or v is parent:
        return
    p: Any = parent
    while p is not None:
        if p is value:
            return
        p = p._pxx_parent
    v.__dict__["_pxx_parent"] = parent
    v.__dict__["_pxx_newname"] = name if name else "()"


def _path(m: Any) -> str:
    """mock.a.b().c"""
    parts = ""
    o: Any = m
    while o._pxx_parent is not None:
        n = o._pxx_newname
        parts = ("()" if n == "()" else "." + n) + parts
        o = o._pxx_parent
    return (o._pxx_name or "mock") + parts


def _record(m: Any, args: Any, kwargs: Any) -> None:
    d: Any = m.__dict__
    d["called"] = True
    d["call_count"] = d["call_count"] + 1
    c = _Call("", args, kwargs, True)
    d["call_args"] = c
    d["call_args_list"].append(c)
    d["mock_calls"].append(_Call("", args, kwargs, False, None, True))
    name = ""
    o: Any = m
    methods = True
    while o._pxx_parent is not None:
        n = o._pxx_newname
        if n == "()":
            methods = False
        if name and not name.startswith("()"):
            name = n + "." + name
        else:
            name = n + name
        if n.startswith("__"):
            methods = False
        o = o._pxx_parent
        shown = name
        o.__dict__["mock_calls"].append(_Call(shown, args, kwargs, False, None, True))
        if methods:
            o.__dict__["method_calls"].append(_Call(shown, args, kwargs, False, None, True))


def _run(m: Any, args: Any, kwargs: Any) -> Any:
    _record(m, args, kwargs)
    d: Any = m.__dict__
    side: Any = d["_pxx_side"]
    if side is not None:
        if _is_exc(side):
            if isinstance(side, type):
                e: Any = side()
                raise e
            raise side
        it: Any = d["_pxx_iter"]
        if it is not None:
            r: Any = next(it)
            if _is_exc(r):
                if isinstance(r, type):
                    e2: Any = r()
                    raise e2
                raise r
            if r is not DEFAULT:
                return r
        else:
            r2: Any = side(*args, **kwargs)
            if r2 is not DEFAULT:
                return r2
    if d["_pxx_ret"] is not DEFAULT:
        return d["_pxx_ret"]
    w: Any = d["_pxx_wraps"]
    if w is not None:
        return w(*args, **kwargs)
    return m.return_value


class Mock(NonCallableMock):
    def __call__(self, *args: Any, **kwargs: Any) -> Any:
        return _run(self, args, kwargs)


_magics = ("__len__", "__getitem__", "__setitem__", "__delitem__", "__iter__", "__contains__", "__enter__", "__exit__",
           "__int__", "__float__", "__bool__", "__str__", "__hash__", "__eq__", "__ne__", "__lt__", "__gt__", "__le__",
           "__ge__", "__add__", "__sub__", "__mul__", "__truediv__", "__floordiv__", "__mod__", "__pow__", "__and__",
           "__or__", "__xor__", "__lshift__", "__rshift__", "__neg__", "__pos__", "__abs__", "__invert__", "__index__",
           "__round__", "__next__", "__radd__", "__rsub__", "__rmul__", "__iadd__", "__isub__", "__call__", "__missing__",
           "__reversed__", "__complex__", "__fspath__", "__aenter__", "__aexit__", "__aiter__", "__matmul__", "__divmod__")


def _magic_default(m: Any, name: str) -> Any:
    if name == "__len__":
        return 0
    if name == "__contains__" or name == "__exit__":
        return False
    if name == "__int__" or name == "__index__" or name == "__round__":
        return 1
    if name == "__float__":
        return 1.0
    if name == "__bool__":
        return True
    if name == "__iter__":
        return iter([])
    return DEFAULT


class _Magic:
    """The operators, for the classes that have them all."""

    def _pxx_op(self, name: str, args: Any) -> Any:
        me: Any = self
        f: Any = me.__getattr__(name)
        return f(*args)

    def _pxx_has(self, name: str) -> bool:
        return name in self.__dict__["_pxx_magic"]

    def __len__(self) -> int:
        return int(self._pxx_op("__len__", ()))

    def __getitem__(self, k: Any) -> Any:
        return self._pxx_op("__getitem__", (k,))

    def __setitem__(self, k: Any, v: Any) -> None:
        self._pxx_op("__setitem__", (k, v))

    def __delitem__(self, k: Any) -> None:
        self._pxx_op("__delitem__", (k,))

    def __iter__(self) -> Any:
        if not self._pxx_has("__iter__"):
            _record(self.__getattr__("__iter__"), (), {})
            return iter([])
        r: Any = self._pxx_op("__iter__", ())
        return iter(r)

    def __contains__(self, k: Any) -> bool:
        return bool(self._pxx_op("__contains__", (k,)))

    def __enter__(self) -> Any:
        return self._pxx_op("__enter__", ())

    def __exit__(self, a: Any, b: Any, c: Any) -> Any:
        return self._pxx_op("__exit__", (a, b, c))

    def __bool__(self) -> bool:
        return bool(self._pxx_op("__bool__", ()))

    def __int__(self) -> int:
        return self._pxx_op("__int__", ())

    def __float__(self) -> float:
        return self._pxx_op("__float__", ())

    def __index__(self) -> int:
        return self._pxx_op("__index__", ())

    def __str__(self) -> str:
        if self._pxx_has("__str__"):
            return str(self._pxx_op("__str__", ()))
        return repr(self)

    def __hash__(self) -> int:
        if self._pxx_has("__hash__"):
            return self._pxx_op("__hash__", ())
        return int(self.__dict__["_pxx_id"])

    def __eq__(self, o: Any) -> bool:
        if self._pxx_has("__eq__"):
            return self._pxx_op("__eq__", (o,))
        return self is o or o is ANY

    def __ne__(self, o: Any) -> bool:
        return not self.__eq__(o)

    def __lt__(self, o: Any) -> Any:
        if self._pxx_has("__lt__"):
            return self._pxx_op("__lt__", (o,))
        return NotImplemented

    def __gt__(self, o: Any) -> Any:
        if self._pxx_has("__gt__"):
            return self._pxx_op("__gt__", (o,))
        return NotImplemented

    def __le__(self, o: Any) -> Any:
        if self._pxx_has("__le__"):
            return self._pxx_op("__le__", (o,))
        return NotImplemented

    def __ge__(self, o: Any) -> Any:
        if self._pxx_has("__ge__"):
            return self._pxx_op("__ge__", (o,))
        return NotImplemented

    def __add__(self, o: Any) -> Any:
        return self._pxx_op("__add__", (o,))

    def __sub__(self, o: Any) -> Any:
        return self._pxx_op("__sub__", (o,))

    def __mul__(self, o: Any) -> Any:
        return self._pxx_op("__mul__", (o,))

    def __truediv__(self, o: Any) -> Any:
        return self._pxx_op("__truediv__", (o,))

    def __floordiv__(self, o: Any) -> Any:
        return self._pxx_op("__floordiv__", (o,))

    def __mod__(self, o: Any) -> Any:
        return self._pxx_op("__mod__", (o,))

    def __and__(self, o: Any) -> Any:
        return self._pxx_op("__and__", (o,))

    def __or__(self, o: Any) -> Any:
        return self._pxx_op("__or__", (o,))

    def __neg__(self) -> Any:
        return self._pxx_op("__neg__", ())


class MagicMock(Mock, _Magic):
    pass


class NonCallableMagicMock(NonCallableMock, _Magic):
    pass


class AsyncMock(MagicMock):
    def __call__(self, *args: Any, **kwargs: Any) -> Any:
        raise NotImplementedError("AsyncMock: this build has no coroutines")


class PropertyMock(Mock):
    def __get__(self, obj: Any, obj_type: Any = None) -> Any:
        return self()

    def __set__(self, obj: Any, val: Any) -> None:
        self(val)


def seal(mock: Any) -> None:
    m: Any = mock
    m.__dict__["_pxx_sealed"] = True
    for k in list(m._pxx_kids.values()):
        if isinstance(k, NonCallableMock):
            c: Any = k
            if c._pxx_parent is mock and not c._pxx_sealed:
                seal(k)


def create_autospec(spec: Any, spec_set: Any = False, instance: Any = False, _parent: Any = None, _name: Any = None,
                    **kwargs: Any) -> Any:
    """A mock with the names of spec; the arguments of a call are not checked."""
    if isinstance(spec, type):
        m: Any = MagicMock(spec=spec, name=_name, **kwargs)
        if not instance:
            m.return_value = create_autospec(spec, spec_set, True, _name="()")
        return m
    if callable(spec) and not hasattr(spec, "__dict__"):
        return MagicMock(name=_name, **kwargs)
    if callable(spec):
        return MagicMock(name=_name, **kwargs)
    return NonCallableMagicMock(spec=spec, name=_name, **kwargs)


def mock_open(mock: Any = None, read_data: Any = "") -> Any:
    if mock is None:
        mock = MagicMock(name="open")
    top: Any = mock
    state: Any = [None]

    def fresh() -> Any:
        if isinstance(read_data, (bytes, bytearray)):
            return io.BytesIO(bytes(read_data))
        return io.StringIO(read_data)

    handle: Any = MagicMock(name="handle")
    handle.write.return_value = None

    def enter(*a: Any) -> Any:
        return handle

    def src() -> Any:
        if state[0] is None:
            state[0] = fresh()
        return state[0]

    handle._pxxdun__enter__.side_effect = enter
    handle.read.side_effect = lambda *a: src().read(*a)
    handle.readline.side_effect = lambda *a: src().readline(*a)
    handle.readlines.side_effect = lambda *a: src().readlines(*a)
    handle._pxxdun__iter__.side_effect = lambda *a: iter(src().readlines())

    def opened(*a: Any, **k: Any) -> Any:
        state[0] = fresh()
        return DEFAULT

    top.side_effect = opened
    top.return_value = handle
    return top


# --- patch

class _Target:
    """What the compiler makes of the text in patch("a.b.f")."""

    def __init__(self, text: Any, get: Any, put: Any):
        self.text: Any = text
        self.get: Any = get
        self.put: Any = put


class _Object:
    """...and of the thing in patch.object(thing, "f")."""

    def __init__(self, obj: Any, put: Any):
        self.obj: Any = obj
        self.put: Any = put


_active: Any = []
_wrapped: Any = []          # (the function, its patches, what it calls)


def _lookup(target: Any) -> Any:
    if isinstance(target, _Target):
        return target
    if isinstance(target, str):
        if "." not in target:
            raise TypeError("Need a valid target to patch. You supplied: %r" % target)
        raise NotImplementedError("patch(%r): this build needs the target as a text in the source" % target)
    raise TypeError("Need a valid target to patch. You supplied: %r" % (target,))


class _patch:
    def __init__(self, where: Any, obj: Any, name: Any, new: Any, spec: Any, create: Any, spec_set: Any, autospec: Any,
                 new_callable: Any, kwargs: Any):
        if new_callable is not None:
            if new is not DEFAULT:
                raise ValueError("Cannot use 'new' and 'new_callable' together")
            if autospec is not None:
                raise ValueError("Cannot use 'autospec' and 'new_callable' together")
        self.where: Any = where
        self.obj: Any = obj
        self.attribute: Any = name
        self.new: Any = new
        self.spec: Any = spec
        self.create: Any = create
        self.spec_set: Any = spec_set
        self.autospec: Any = autospec
        self.new_callable: Any = new_callable
        self.kwargs: Any = kwargs
        self.old: Any = None
        self.own: Any = True
        self.more: Any = []         # patch.multiple: the others
        self.asked: Any = None      # ...and its name for the result
        self.on: Any = False
        self.put: Any = None

    def _read(self) -> Any:
        w: Any = self.where
        if w is not None:
            g: Any = w.get
            return g()
        if self.create:
            return getattr(self.obj, self.attribute, _missing)
        return getattr(self.obj, self.attribute)

    def _enter1(self) -> Any:
        old: Any = self._read()
        self.old = old
        o: Any = self.obj
        if self.where is None:
            self.own = self.attribute in vars(o) if hasattr(o, "__dict__") else True
            if self.own and isinstance(o, type) and old is not _missing:
                self.old = vars(o)[self.attribute]
        new: Any = self.new
        if new is DEFAULT:
            kw: Any = dict(self.kwargs)
            spec: Any = self.spec
            if spec is True:
                spec = old
            if self.spec_set is True:
                kw["spec_set"] = old
            elif self.spec_set is not None:
                kw["spec_set"] = self.spec_set
            elif spec is not None:
                kw["spec"] = spec
            make: Any = self.new_callable
            if self.autospec is not None:
                new = create_autospec(old if self.autospec is True else self.autospec, _name=self.attribute, **self.kwargs)
            elif make is not None:
                if isinstance(make, type) and issubclass(make, NonCallableMock) and "name" not in kw:
                    kw["name"] = self.attribute
                new = make(**kw)
            else:
                if "name" not in kw:
                    kw["name"] = self.attribute
                new = MagicMock(**kw)
        self._store(new)
        self.on = True
        return new

    def _store(self, v: Any) -> None:
        w: Any = self.where
        if w is not None:
            p: Any = w.put
            p(v)
        elif self.put is not None:
            q: Any = self.put
            q(self.obj, v)
        else:
            setattr(self.obj, self.attribute, v)

    def __enter__(self) -> Any:
        r: Any = self._enter1()
        if self.asked is None:
            return r
        out: Any = {}
        if self.new is DEFAULT:
            out[self.asked] = r
        for p in self.more:
            v: Any = p._enter1()
            if p.new is DEFAULT:
                out[p.asked] = v
        return out

    def _exit1(self) -> None:
        if not self.on:
            return
        self.on = False
        if self.where is None and (not self.own or self.old is _missing):
            delattr(self.obj, self.attribute)
        else:
            self._store(self.old)
        self.old = None

    def __exit__(self, a: Any, b: Any, c: Any) -> Any:
        for p in self.more[::-1]:
            p._exit1()
        self._exit1()
        return None

    def start(self) -> Any:
        r: Any = self.__enter__()
        _active.append(self)
        return r

    def stop(self) -> Any:
        for i in range(len(_active)):
            if _active[i] is self:
                del _active[i]
                self.__exit__(None, None, None)
                return None
        return None

    def __call__(self, func: Any) -> Any:
        if isinstance(func, type):
            return self._on_class(func)
        for w in _wrapped:
            if w[0] is func:
                w[1].append(self)       # the outer of two decorators
                return func
        f: Any = func
        all: Any = [self]

        def patched(*args: Any, **kwargs: Any) -> Any:
            more: Any = []
            done: Any = []
            try:
                for p in all:
                    v: Any = p.__enter__()
                    done.append(p)
                    if p.asked is not None:
                        for k in v:
                            kwargs[k] = v[k]
                    elif p.new is DEFAULT:
                        more.append(v)
                return f(*args, *more, **kwargs)
            finally:
                for p in done[::-1]:
                    p.__exit__(None, None, None)

        patched.__name__ = func.__name__
        _wrapped.append((patched, all))
        return patched

    def _on_class(self, cls: Any) -> Any:
        for name in dir(cls):
            if name.startswith(patch.TEST_PREFIX):
                f: Any = getattr(cls, name)
                if callable(f):
                    setattr(cls, name, self.copy()(f))
        return cls

    def copy(self) -> Any:
        r: Any = _patch(self.where, self.obj, self.attribute, self.new, self.spec, self.create, self.spec_set,
                        self.autospec, self.new_callable, self.kwargs)
        r.put = self.put
        return r


class _patch_dict:
    def __init__(self, in_dict: Any, values: Any, clear: Any, kwargs: Any):
        if isinstance(in_dict, _Target):
            t: Any = in_dict
            g: Any = t.get
            in_dict = g()
        elif isinstance(in_dict, str):
            in_dict = _lookup(in_dict)
        self.in_dict: Any = in_dict
        self.values: Any = dict(values)
        for k in kwargs:
            self.values[k] = kwargs[k]
        self.clear: Any = clear
        self.saved: Any = None

    def __enter__(self) -> Any:
        d: Any = self.in_dict
        self.saved = {k: d[k] for k in list(d)}
        if self.clear:
            for k in list(d):
                del d[k]
        for k in self.values:
            d[k] = self.values[k]
        return d

    def __exit__(self, a: Any, b: Any, c: Any) -> Any:
        d: Any = self.in_dict
        if self.saved is None:
            return False
        for k in list(d):
            if k not in self.saved:
                del d[k]
        for k in self.saved:
            d[k] = self.saved[k]
        self.saved = None
        return False

    def start(self) -> Any:
        r: Any = self.__enter__()
        _active.append(self)
        return r

    def stop(self) -> Any:
        for i in range(len(_active)):
            if _active[i] is self:
                del _active[i]
                break
        return self.__exit__(None, None, None)

    def __call__(self, func: Any) -> Any:
        me: Any = self
        f: Any = func
        if isinstance(func, type):
            for name in dir(func):
                if name.startswith(patch.TEST_PREFIX):
                    g: Any = getattr(func, name)
                    if callable(g):
                        setattr(func, name, _patch_dict(self.in_dict, self.values, self.clear, {})(g))
            return func

        def patched(*args: Any, **kwargs: Any) -> Any:
            me.__enter__()
            try:
                return f(*args, **kwargs)
            finally:
                me.__exit__(None, None, None)

        patched.__name__ = func.__name__
        return patched


class _Patcher:
    TEST_PREFIX: Any = "test"

    def __call__(self, target: Any, new: Any = DEFAULT, spec: Any = None, create: Any = False, spec_set: Any = None,
                 autospec: Any = None, new_callable: Any = None, **kwargs: Any) -> Any:
        t: Any = _lookup(target)
        return _patch(t, None, t.text.split(".")[-1], new, spec, create, spec_set, autospec, new_callable, kwargs)

    def object(self, target: Any, attribute: Any, new: Any = DEFAULT, spec: Any = None, create: Any = False,
               spec_set: Any = None, autospec: Any = None, new_callable: Any = None, **kwargs: Any) -> Any:
        if isinstance(target, str):
            raise TypeError("%r must be the actual object to be patched, not a str" % target)
        t: Any = target if isinstance(target, _Target) else None
        if isinstance(target, _Object):
            o: Any = target
            r: Any = _patch(None, o.obj, attribute, new, spec, create, spec_set, autospec, new_callable, kwargs)
            r.put = o.put
            return r
        return _patch(t, target, attribute, new, spec, create, spec_set, autospec, new_callable, kwargs)

    def dict(self, in_dict: Any, values: Any = (), clear: Any = False, **kwargs: Any) -> Any:
        return _patch_dict(in_dict, values, clear, kwargs)

    def multiple(self, target: Any, spec: Any = None, create: Any = False, spec_set: Any = None, autospec: Any = None,
                 new_callable: Any = None, **kwargs: Any) -> Any:
        if not kwargs:
            raise ValueError("Must supply at least one keyword argument with patch.multiple")
        first: Any = None
        for name in kwargs:
            p: Any = _patch(None, target, name, kwargs[name], spec, create, spec_set, autospec, new_callable, {})
            p.asked = name
            if first is None:
                first = p
            else:
                first.more.append(p)
        return first

    def stopall(self) -> None:
        for p in _active[::-1]:
            p.stop()


patch = _Patcher()
