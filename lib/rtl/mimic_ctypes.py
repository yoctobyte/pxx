# SPDX-License-Identifier: 0BSD
# ctypes: C data types and calls of C functions. A type is a class (the simple
# types, Structure, Union) or an object that describes one (arrays, pointers,
# function types); both have _kind_, _sz_ and _al_ and are called to make a
# value. A value lives in C memory at _b_, which _m_ owns; _k_ keeps alive what
# that memory points at. The calls themselves: mimic__pxxffi.pas.
import sys
import struct as _struct
from typing import Any
import _pxxffi as _f

_SIMPLE = 1
_STRUCT = 2
_UNION = 3
_ARRAY = 4
_POINTER = 5
_FUNC = 6

_PS = _struct.calcsize("P")
_M64 = (1 << 64) - 1

RTLD_LOCAL = 0
RTLD_GLOBAL = 256
DEFAULT_MODE = RTLD_LOCAL


class ArgumentError(Exception):
    pass


class _CData:
    _kind_ = 0
    _sz_ = 0
    _al_ = 1
    _code_ = 0
    _b_: Any
    _m_: Any
    _k_: Any

    @classmethod
    def from_address(cls, address) -> Any:
        return _at(cls, address, None)

    @classmethod
    def from_buffer(cls, source, offset=0) -> Any:
        return _from_buffer(cls, source, offset)

    @classmethod
    def from_buffer_copy(cls, source, offset=0) -> Any:
        return _from_buffer_copy(cls, source, offset)

    @classmethod
    def from_param(cls, value) -> Any:
        return _param(cls, value)

    def __bytes__(self) -> bytes:
        return _f.ffi_bytes(self._b_, sizeof(self))

    @classmethod
    def in_dll(cls, library, name) -> Any:
        return _in_dll(cls, library, name)


def _in_dll(t: Any, library: Any, name) -> Any:
    a = _f.ffi_sym(library._handle, name)
    if a == 0:
        raise ValueError(_f.ffi_error())
    return _at(t, a, None)


def _from_buffer(t: Any, source: Any, offset) -> Any:
    n = _tsize(t)
    if isinstance(source, bytes):
        raise TypeError("underlying buffer is not writable")
    if offset < 0:
        raise ValueError("offset cannot be negative")
    if len(source) - offset < n:
        raise ValueError("Buffer size too small (%d instead of at least %d bytes)" % (len(source), n + offset))
    a = _f.ffi_data(source)
    if a == 0:
        raise TypeError("a writable buffer is required, not " + type(source).__name__)
    return _at(t, a + offset, source)


def _from_buffer_copy(t: Any, source: Any, offset) -> Any:
    n = _tsize(t)
    b = bytes(source)
    if offset < 0:
        raise ValueError("offset cannot be negative")
    if len(b) - offset < n:
        raise ValueError("Buffer size too small (%d instead of at least %d bytes)" % (len(b), n + offset))
    m = _f.ffi_new(n)
    _f.ffi_move(m.P, _f.ffi_data(b) + offset, n)
    return _at(t, m.P, m)


# ---- the simple types

class _SimpleCData(_CData):
    _kind_ = _SIMPLE
    _type_ = ""

    def __init__(self, value: Any = None):
        m = _f.ffi_new(8)
        self._m_ = m
        self._b_ = m.P
        self._k_ = None
        if value is not None:
            self._k_ = _store(type(self), m.P, value)

    @property
    def value(self) -> Any:
        return _load(type(self), self._b_)

    @value.setter
    def value(self, v: Any):
        self._k_ = _store(type(self), self._b_, v)

    def __repr__(self):
        c: Any = type(self)
        if c.__module__ != "ctypes":
            return "<" + c.__name__ + " object at " + hex(id(self)) + ">"
        if c._code_ > 50:
            return c.__name__ + "(" + repr(_ptr_get(self._b_) or None) + ")"
        return c.__name__ + "(" + repr(self.value) + ")"

    def __bool__(self):
        v: Any = self.value
        if v is None:
            return False
        if isinstance(v, (bytes, str)):
            return v != b"\0" and v != "\0"
        return bool(v)


class c_bool(_SimpleCData):
    _type_ = "?"
    _code_ = 31
    _sz_ = 1
    _al_ = 1


class c_char(_SimpleCData):
    _type_ = "c"
    _code_ = 41
    _sz_ = 1
    _al_ = 1


class c_wchar(_SimpleCData):
    _type_ = "u"
    _code_ = 44
    _sz_ = 4
    _al_ = 4


class c_byte(_SimpleCData):
    _type_ = "b"
    _code_ = 1
    _sz_ = 1
    _al_ = 1


class c_ubyte(_SimpleCData):
    _type_ = "B"
    _code_ = 11
    _sz_ = 1
    _al_ = 1


class c_short(_SimpleCData):
    _type_ = "h"
    _code_ = 2
    _sz_ = 2
    _al_ = 2


class c_ushort(_SimpleCData):
    _type_ = "H"
    _code_ = 12
    _sz_ = 2
    _al_ = 2


class c_int(_SimpleCData):
    _type_ = "i"
    _code_ = 4
    _sz_ = 4
    _al_ = 4


class c_uint(_SimpleCData):
    _type_ = "I"
    _code_ = 14
    _sz_ = 4
    _al_ = 4


_LS = _struct.calcsize("l")
_QA = _struct.calcsize("bq") - 8


class c_long(_SimpleCData):
    _type_ = "l"
    _code_ = _LS
    _sz_ = _LS
    _al_ = _LS


class c_ulong(_SimpleCData):
    _type_ = "L"
    _code_ = 10 + _LS
    _sz_ = _LS
    _al_ = _LS


class _c_longlong(_SimpleCData):
    _type_ = "q"
    _code_ = 8
    _sz_ = 8
    _al_ = _QA


class _c_ulonglong(_SimpleCData):
    _type_ = "Q"
    _code_ = 18
    _sz_ = 8
    _al_ = _QA


class c_float(_SimpleCData):
    _type_ = "f"
    _code_ = 24
    _sz_ = 4
    _al_ = 4


class c_double(_SimpleCData):
    _type_ = "d"
    _code_ = 28
    _sz_ = 8
    _al_ = _QA


class c_char_p(_SimpleCData):
    _type_ = "z"
    _code_ = 51
    _sz_ = _PS
    _al_ = _PS


class c_wchar_p(_SimpleCData):
    _type_ = "Z"
    _code_ = 54
    _sz_ = _PS
    _al_ = _PS


class c_void_p(_SimpleCData):
    _type_ = "P"
    _code_ = 58
    _sz_ = _PS
    _al_ = _PS


_c_longlong.__name__ = "c_longlong"
_c_ulonglong.__name__ = "c_ulonglong"
c_longlong = c_long if _LS == 8 else _c_longlong
c_ulonglong = c_ulong if _LS == 8 else _c_ulonglong
c_size_t = c_ulong if _LS == _PS else c_uint
c_ssize_t = c_long if _LS == _PS else c_int
c_voidp = c_void_p
c_int8 = c_byte
c_uint8 = c_ubyte
c_int16 = c_short
c_uint16 = c_ushort
c_int32 = c_int
c_uint32 = c_uint
c_int64 = c_longlong
c_uint64 = c_ulonglong
c_time_t = c_long


def _ptr_get(a: int) -> int:
    n: int = _f.ffi_get(a, 10 + _PS)
    return n


def _load(t: Any, a: int) -> Any:
    # the Python value of a simple type at a
    c: int = t._code_
    if c < 40:
        v: Any = _f.ffi_get(a, c)
        if c == 18 and v < 0:
            return v + (1 << 64)
        return v
    if c == 41:
        return _f.ffi_bytes(a, 1)
    if c == 44:
        return chr(_f.ffi_get(a, 14))
    p = _ptr_get(a)
    if p == 0:
        return None
    if c == 51:
        return _f.ffi_bytes(p, _f.ffi_strlen(p))
    if c == 54:
        return _f.ffi_bytes(p, _f.ffi_wcslen(p) * 4).decode("utf-32-le")
    if p < 0:
        return p + (1 << 64)
    return p


def _index(v: Any) -> Any:
    if isinstance(v, (int, bool)):
        return int(v)
    if hasattr(v, "__index__"):
        return v.__index__()
    raise TypeError("'" + _tname(v) + "' object cannot be interpreted as an integer")


def _cbytes(b: bytes) -> Any:
    # a copy of b with a zero behind it
    m = _f.ffi_new(len(b) + 1)
    _f.ffi_move(m.P, _f.ffi_data(b), len(b))
    return m


def _cwide(s: str) -> Any:
    b = s.encode("utf-32-le")
    m = _f.ffi_new(len(b) + 4)
    _f.ffi_move(m.P, _f.ffi_data(b), len(b))
    return m


def _store(t: Any, a: int, v: Any) -> Any:
    # v into a simple type at a; answers what has to stay alive for it
    c: int = t._code_
    if isinstance(v, _SimpleCData) and type(v) is t:
        _f.ffi_move(a, v._b_, t._sz_)
        return v
    if c == 24 or c == 28:
        if not isinstance(v, (int, float)) and not hasattr(v, "__float__"):
            raise TypeError("must be real number, not " + _tname(v))
        _f.ffi_put(a, c, float(v))
        return None
    if c == 31:
        _f.ffi_put(a, 1, 1 if v else 0)
        return None
    if c < 40:
        if isinstance(v, (float, bytes, str)) or v is None:
            raise TypeError("'" + _tname(v) + "' object cannot be interpreted as an integer")
        _f.ffi_put(a, c, _index(v))
        return None
    if c == 41:
        if isinstance(v, (bytes, bytearray)) and len(v) == 1:
            _f.ffi_put(a, 1, v[0])
            return None
        if isinstance(v, int) and 0 <= v < 256:
            _f.ffi_put(a, 1, v)
            return None
        raise TypeError("one character bytes, bytearray, or an integer in range(256) expected, not "
                        + (_fname(v) if not isinstance(v, (bytes, bytearray))
                           else type(v).__name__ + " of length " + str(len(v))))
    if c == 44:
        if not isinstance(v, str):
            raise TypeError("a unicode character expected, not instance of " + _fname(v))
        if len(v) != 1:
            raise TypeError("a unicode character expected, not a string of length " + str(len(v)))
        _f.ffi_put(a, 14, ord(v))
        return None
    if v is None:
        _f.ffi_put(a, _PS, 0)
        return None
    if isinstance(v, int):
        _f.ffi_put(a, _PS, v)
        return None
    if c == 51 and isinstance(v, bytes):
        m: Any = _cbytes(v)
        _f.ffi_put(a, _PS, m.P)
        return m
    if c == 54 and isinstance(v, str):
        w: Any = _cwide(v)
        _f.ffi_put(a, _PS, w.P)
        return w
    if c == 51:
        raise TypeError("bytes or integer address expected instead of " + type(v).__name__ + " instance")
    if c == 54:
        raise TypeError("unicode string or integer address expected instead of " + type(v).__name__ + " instance")
    raise TypeError("cannot be converted to pointer")


# ---- any type: its size, a value in place, reading and writing a member

def _tsize(t: Any) -> int:
    k: int = t._kind_
    if k == _STRUCT or k == _UNION:
        return _layout(t).size
    return t._sz_


def _talign(t: Any) -> int:
    k: int = t._kind_
    if k == _STRUCT or k == _UNION:
        return _layout(t).align
    return t._al_


def _at(t: Any, a: int, owner: Any) -> Any:
    k: int = t._kind_
    if k == _STRUCT or k == _UNION:
        o: Any = t.__new__(t)
        object.__setattr__(o, "_y_", _layout(t))
        object.__setattr__(o, "_b_", a)
        object.__setattr__(o, "_m_", owner)
        object.__setattr__(o, "_k_", None)
        return o
    if k == _SIMPLE:
        s: Any = t.__new__(t)
        s._b_ = a
        s._m_ = owner
        s._k_ = None
        return s
    if k == _ARRAY:
        return Array(t, a, owner)
    if k == _POINTER:
        return _Pointer(t, a, owner)
    return _CFuncPtr(t, a, owner)


def _native(t: Any) -> bool:
    # a simple type itself, not a class derived from one, is read as a value
    return t._kind_ == _SIMPLE and t.__bases__[0] is _SimpleCData


def _plain(t: Any) -> int:
    # the code of a type whose values are plain numbers, or 0
    if _native(t) and t._code_ < 30 and t._code_ != 18:
        return t._code_
    return 0


def _get(t: Any, a: int, owner: Any) -> Any:
    if _native(t):
        return _load(t, a)
    return _at(t, a, owner)


def _put(t: Any, a: int, v: Any) -> Any:
    k: int = t._kind_
    if k == _SIMPLE:
        return _store(t, a, v)
    if k == _STRUCT or k == _UNION:
        if isinstance(v, tuple):
            n: Any = t(*v)
            _f.ffi_move(a, n._b_, _tsize(t))
            return n
        if not isinstance(v, t):
            raise TypeError("expected " + t.__name__ + " instance, got " + _tname(v))
        _f.ffi_move(a, v._b_, _tsize(t))
        return v
    if k == _ARRAY:
        if isinstance(v, Array):
            if v._t_ is not t:
                raise TypeError("incompatible types, " + _tname(v) + " instance instead of " + t.__name__ + " instance")
            _f.ffi_move(a, v._b_, t._sz_)
            return v
        if t._type_ is c_char and isinstance(v, bytes):
            if len(v) > t._length_:
                raise ValueError("bytes too long (%d, maximum length %d)" % (len(v), t._length_))
            _f.ffi_move(a, _f.ffi_data(v), len(v))
            if len(v) < t._length_:
                _f.ffi_put(a + len(v), 1, 0)
            return None
        if t._type_ is c_wchar and isinstance(v, str):
            if len(v) > t._length_:
                raise ValueError("string too long")
            e = v.encode("utf-32-le")
            _f.ffi_move(a, _f.ffi_data(e), len(e))
            if len(v) < t._length_:
                _f.ffi_put(a + len(e), 4, 0)
            return None
        if isinstance(v, tuple):
            q: Any = t(*v)
            _f.ffi_move(a, q._b_, t._sz_)
            return q
        raise TypeError("expected " + t.__name__ + " instance, got " + _tname(v))
    if k == _POINTER:
        if v is None:
            _f.ffi_put(a, _PS, 0)
            return None
        if isinstance(v, _Pointer) and v._t_ is t:
            _f.ffi_move(a, v._b_, _PS)
            return v
        if isinstance(v, Array) and v._t_._type_ is t._type_:
            _f.ffi_put(a, _PS, v._b_)
            return v
        if isinstance(v, _CData) and type(v) is t._type_:
            raise TypeError("expected " + t.__name__ + " instance, got " + _tname(v))
        raise TypeError("incompatible types, " + _tname(v) + " instance instead of " + t.__name__ + " instance")
    if v is None:
        _f.ffi_put(a, _PS, 0)
        return None
    if isinstance(v, _CFuncPtr):
        _f.ffi_move(a, v._b_, _PS)
        return v
    raise TypeError("incompatible types, " + _tname(v) + " instance instead of " + t.__name__ + " instance")


def _tname(v: Any) -> str:
    if isinstance(v, (Array, _Pointer, _CFuncPtr)):
        return v._t_.__name__
    if isinstance(v, _Ref):
        return "_ctypes.CArgObject"
    return type(v).__name__


def _fname(v: Any) -> str:
    # the same with its module in front, as some messages have it
    if isinstance(v, _Pointer) and _native(v._type_):
        return "ctypes." + v._t_.__name__
    if isinstance(v, _SimpleCData) and _native(type(v)):
        return "ctypes." + type(v).__name__
    return _tname(v)


# ---- structures and unions

class _Field:
    def __init__(self, name: str, t: Any, offset: int, bits: int, shift: int):
        self.name = name
        self.t = t
        self.offset = offset
        self.bits = bits
        self.shift = shift
        self.size = _tsize(t)
        self.plain = 0


class _Layout:
    names: dict

    def __init__(self):
        self.fields: list = []
        self.names = {}
        self.size = 0
        self.align = 1
        self.big = False


_layouts: dict = {}


def _own_fields(t: Any) -> Any:
    f: Any = getattr(t, "_fields_", None)
    if f is None:
        return []
    b: Any = t.__bases__[0]
    g: Any = getattr(b, "_fields_", None)
    if g is f:
        return []                     # inherited, and laid out with the base
    return f


def _layout(t: Any) -> Any:
    y: Any = _layouts.get(t)
    if y is None:
        y = _lay_out(t)
    return y


def _lay_out(t: Any) -> Any:
    y: Any = _Layout()
    union = t._kind_ == _UNION
    b: Any = t.__bases__[0]
    if b is not _CData and getattr(b, "_fields_", None):
        z: Any = _layout(b)
        for f in z.fields:
            y.fields.append(f)
            y.names[f.name] = f
        y.size = z.size
        y.align = z.align
    y.big = t._big_
    pack: int = getattr(t, "_pack_", 0) or 0
    al: int = getattr(t, "_align_", 0) or 0
    if al > y.align:
        y.align = al
    pos: int = y.size * 8
    top: int = pos
    for d in _own_fields(t):
        ft: Any = d[1]
        s = _tsize(ft)
        a = _talign(ft)
        if pack and a > pack:
            a = pack
        if a > y.align:
            y.align = a
        if union:
            pos = 0
        if len(d) == 3:
            w: int = d[2]
            u = s * 8
            if ft._kind_ != _SIMPLE or ft._code_ in (24, 28, 51, 54, 58):
                raise TypeError("bit fields not allowed for type " + ft.__name__)
            if w <= 0 or w > u:
                raise ValueError("invalid size of bit field '" + d[0] + "'" if w > 0 else "invalid bit width for bit field")
            if pos // u != (pos + w - 1) // u:
                pos = (pos + u - 1) // u * u
            e = _Field(d[0], ft, pos // u * s, w, pos % u)
            if y.big:
                e.shift = u - w - e.shift
            pos += w
        else:
            o = (pos + 7) // 8
            o = (o + a - 1) // a * a
            e = _Field(d[0], ft, o, 0, 0)
            pos = (o + s) * 8
        if not y.big and e.bits == 0:
            e.plain = _plain(ft)
        y.fields.append(e)
        y.names[d[0]] = e
        if pos > top:
            top = pos
    n = (top + 7) // 8
    y.size = (n + y.align - 1) // y.align * y.align
    for name in getattr(t, "_anonymous_", None) or ():
        h: Any = y.names.get(name)
        if h is None:
            raise AttributeError(name)
        for g in _layout(h.t).names.values():
            if g.name not in y.names:
                q = _Field(g.name, g.t, h.offset + g.offset, g.bits, g.shift)
                q.plain = g.plain
                y.names[g.name] = q
    _layouts[t] = y
    return y


def _swap(a: int, n: int) -> Any:
    m = _f.ffi_new(8)
    for i in range(n):
        _f.ffi_move(m.P + i, a + n - 1 - i, 1)
    return m


def _field_get(o: Any, y: Any, f: Any) -> Any:
    a: int = o._b_ + f.offset
    t: Any = f.t
    if y.big and t._kind_ == _SIMPLE and t._sz_ > 1:
        m = _swap(a, t._sz_)
        if f.bits:
            return _bits_get(t, m.P, f)
        return _load(t, m.P)
    if f.bits:
        return _bits_get(t, a, f)
    if t._kind_ == _ARRAY and (t._type_ is c_char or t._type_ is c_wchar):
        return _at(t, a, o).value
    return _get(t, a, o)


def _bits_get(t: Any, a: int, f: Any) -> Any:
    v: Any = _load(t, a)
    if isinstance(v, bool):
        v = _f.ffi_get(a, 11)
    n = (int(v) >> f.shift) & ((1 << f.bits) - 1)
    if t._code_ < 10 and n >> (f.bits - 1):
        n -= 1 << f.bits
    if t._code_ == 31:
        return n != 0
    return n


def _field_put(o: Any, y: Any, f: Any, v: Any):
    a: int = o._b_ + f.offset
    t: Any = f.t
    if y.big and t._kind_ == _SIMPLE and t._sz_ > 1:
        m = _swap(a, t._sz_)
        if f.bits:
            _bits_put(t, m.P, f, v)
        else:
            _store(t, m.P, v)
        r = _swap(m.P, t._sz_)
        _f.ffi_move(a, r.P, t._sz_)
        return
    if f.bits:
        _bits_put(t, a, f, v)
        return
    k: Any = _put(t, a, v)
    if k is not None:
        if o._k_ is None:
            object.__setattr__(o, "_k_", {})
        o._k_[f.name] = k


def _bits_put(t: Any, a: int, f: Any, v: Any):
    u: Any = _f.ffi_get(a, t._code_ if t._code_ != 31 else 11)
    mask = ((1 << f.bits) - 1) << f.shift
    n: Any = (int(u) & ~mask) | ((_index(v) << f.shift) & mask)
    n &= _M64
    _f.ffi_put(a, t._code_ if t._code_ != 31 else 11, n)


class _Aggregate(_CData):
    _big_ = False
    _y_: _Layout

    def __init__(self, *args: Any, **kw: Any):
        t: Any = type(self)
        y: Any = _layout(t)
        m = _f.ffi_new(y.size)
        object.__setattr__(self, "_y_", y)
        object.__setattr__(self, "_b_", m.P)
        object.__setattr__(self, "_m_", m)
        object.__setattr__(self, "_k_", None)
        if len(args) > len(y.fields):
            raise TypeError("too many initializers")
        i = 0
        for v in args:
            f: _Field = y.fields[i]
            i += 1
            if kw and f.name in kw:
                raise TypeError("duplicate values for field '" + f.name + "'")
            if not _f.ffi_put_plain(m.P + f.offset, f.plain, v):
                _field_put(self, y, f, v)
        for k in kw:
            setattr(self, k, kw[k])

    def __getattr__(self, name) -> Any:
        y: _Layout = self._y_
        f: _Field = y.names.get(name)
        if f is None:
            raise AttributeError("'" + type(self).__name__ + "' object has no attribute '" + name + "'")
        if f.plain:
            return _f.ffi_get(self._b_ + f.offset, f.plain)
        return _field_get(self, y, f)

    def __setattr__(self, name, value: Any):
        y: _Layout = self._y_
        f: _Field = y.names.get(name)
        if f is None:
            object.__setattr__(self, name, value)
        elif not _f.ffi_put_plain(self._b_ + f.offset, f.plain, value):
            _field_put(self, y, f, value)


class Structure(_Aggregate):
    _kind_ = _STRUCT


class Union(_Aggregate):
    _kind_ = _UNION


class BigEndianStructure(Structure):
    _big_ = sys.byteorder == "little"


class BigEndianUnion(Union):
    _big_ = sys.byteorder == "little"


LittleEndianStructure = Structure
LittleEndianUnion = Union


# ---- arrays, pointers and function types

class _Type:
    # a type that is made while the program runs
    _kind_ = 0
    _code_ = 0
    _type_: Any
    __name__: str

    def __mul__(self, n) -> Any:
        return _array_type(self, n)

    def __rmul__(self, n) -> Any:
        return _array_type(self, n)

    def __repr__(self):
        return "<class '" + self.__name__ + "'>"

    def from_address(self, address) -> Any:
        return _at(self, address, None)

    def from_buffer(self, source, offset=0) -> Any:
        return _from_buffer(self, source, offset)

    def from_buffer_copy(self, source, offset=0) -> Any:
        return _from_buffer_copy(self, source, offset)

    def from_param(self, value) -> Any:
        return _param(self, value)

    def in_dll(self, library, name) -> Any:
        return _in_dll(self, library, name)


class _ArrayType(_Type):
    def __init__(self, t: Any, n: int):
        self._kind_ = _ARRAY
        self._type_ = t
        self._length_ = n
        self._sz_ = _tsize(t) * n
        self._al_ = _talign(t)
        self._es_ = _tsize(t)
        self._plain_ = _plain(t)
        self.__name__ = t.__name__ + "_Array_" + str(n)

    def __call__(self, *args: Any) -> Any:
        m = _f.ffi_new(self._sz_)
        a: Any = Array(self, m.P, m)
        if len(args) > self._length_:
            raise IndexError("invalid index")
        i = 0
        for v in args:
            a[i] = v
            i += 1
        return a


class _PointerType(_Type):
    def __init__(self, t: Any):
        self._kind_ = _POINTER
        self._type_ = t
        self._sz_ = _PS
        self._al_ = _PS
        self._plain_ = _plain(t)
        self.__name__ = "LP_" + t.__name__

    def __call__(self, target: Any = None) -> Any:
        m = _f.ffi_new(_PS)
        p: Any = _Pointer(self, m.P, m)
        if target is not None:
            p.contents = target
        return p


class _FuncType(_Type):
    def __init__(self, res: Any, args: Any, errno: bool):
        self._kind_ = _FUNC
        self._type_ = None
        self._sz_ = _PS
        self._al_ = _PS
        self._restype_ = res
        self._argtypes_ = args
        self._errno_ = errno
        self.__name__ = "CFunctionType"

    def __call__(self, target: Any = None, flags: Any = None) -> Any:
        m = _f.ffi_new(_PS)
        p: Any = _CFuncPtr(self, m.P, m)
        if target is None:
            return p
        if isinstance(target, int):
            _f.ffi_put(m.P, _PS, target)
        elif isinstance(target, tuple):
            lib: Any = target[1]
            a = _f.ffi_sym(lib._handle, target[0])
            if a == 0:
                raise AttributeError(_f.ffi_error())
            _f.ffi_put(m.P, _PS, a)
            p.__name__ = target[0]
        elif callable(target):
            if self._restype_ is not None and not (hasattr(self._restype_, "_kind_") and _native(self._restype_)):
                raise TypeError("invalid result type for callback function")
            c: Any = _f.ffi_callback(_callback(self, target))
            _f.ffi_put(m.P, _PS, c.P)
            p._k_ = c
        else:
            raise TypeError("argument must be callable or integer function address")
        return p


_arrays: dict = {}
_pointers: dict = {}


def _array_type(t: Any, n: Any) -> Any:
    if not isinstance(n, int):
        raise TypeError("can't multiply sequence by non-int of type '" + type(n).__name__ + "'")
    if n < 0:
        raise ValueError("Array length must be >= 0, not " + str(n))
    if not hasattr(t, "_kind_"):
        raise TypeError("unsupported operand type(s) for *: 'type' and 'int'")
    r: Any = _arrays.get((t, n))
    if r is None:
        r = _ArrayType(t, n)
        _arrays[(t, n)] = r
    return r



class CField:
    """Structure/Union member"""

    def __init__(self, f: Any):
        self.name = f.name
        self.type: Any = f.t
        self.offset: int = f.offset
        self.byte_offset: int = f.offset
        self.byte_size: int = f.size
        self.is_bitfield: bool = f.bits > 0
        self.bit_size: int = f.bits if f.bits else f.size * 8
        self.bit_offset: int = f.shift
        self.size: int = f.bits << 16 | f.shift if f.bits else f.size

    def __repr__(self):
        t = "<ctypes.CField '" + self.name + "' type=" + self.type.__name__ + ", ofs=" + str(self.offset)
        if self.is_bitfield:
            return t + ", bit_size=" + str(self.bit_size) + ", bit_offset=" + str(self.bit_offset) + ">"
        return t + ", size=" + str(self.size) + ">"


def _class_field(t: Any, name) -> Any:
    if name in ("_fields_", "_anonymous_", "_pack_", "_align_", "_layout_") or not issubclass(t, _Aggregate):
        return None
    f: Any = _layout(t).names.get(name)
    return None if f is None else CField(f)


_f.ffi_class_times(_array_type, _class_field)


def ARRAY(typ, len) -> Any:
    return _array_type(typ, len)


def POINTER(cls: Any) -> Any:
    if cls is None:
        return c_void_p
    r: Any = _pointers.get(cls)
    if r is None:
        r = _PointerType(cls)
        _pointers[cls] = r
    return r


def _type_of(v: Any) -> Any:
    if isinstance(v, (Array, _Pointer, _CFuncPtr)):
        return v._t_
    return type(v)


def pointer(inst: Any) -> Any:
    if not isinstance(inst, _CData):
        raise TypeError("_type_ must have storage info")
    t: Any = POINTER(_type_of(inst))
    return t(inst)


class Array(_CData):
    _kind_ = _ARRAY

    def __init__(self, t: Any, a: int, owner: Any):
        self._t_ = t
        self._b_ = a
        self._m_ = owner
        self._k_ = None
        self._length_: int = t._length_
        self._type_ = t._type_
        self._plain_: int = t._plain_
        self._es_: int = t._es_

    def __len__(self) -> int:
        return self._length_

    def _place(self, i: Any) -> int:
        n: int = self._length_
        k: int = i if isinstance(i, int) else _index(i)
        if k < 0:
            k += n
        if k < 0 or k >= n:
            raise IndexError("invalid index")
        return k

    def __getitem__(self, i: Any) -> Any:
        if self._plain_ and isinstance(i, int):
            return _f.ffi_get(self._b_ + self._place(i) * self._es_, self._plain_)
        t: Any = self._type_
        if isinstance(i, slice):
            r = range(*i.indices(self._length_))
            l = [_get(t, self._b_ + k * _tsize(t), self) for k in r]
            if t is c_char:
                return b"".join(l)
            if t is c_wchar:
                return "".join(l)
            return l
        return _get(t, self._b_ + self._place(i) * _tsize(t), self)

    def __setitem__(self, i: Any, v: Any):
        if self._plain_ and isinstance(i, int) and _f.ffi_put_plain(
                self._b_ + self._place(i) * self._es_, self._plain_, v):
            return
        t: Any = self._type_
        if isinstance(i, slice):
            r = range(*i.indices(self._length_))
            if len(v) != len(r):
                raise ValueError("Can only assign sequence of same size")
            j = 0
            for k in r:
                self[k] = v[j]
                j += 1
            return
        n = self._place(i)
        k: Any = _put(t, self._b_ + n * _tsize(t), v)
        if k is not None:
            if self._k_ is None:
                self._k_ = {}
            self._k_[n] = k

    def __iter__(self):
        for i in range(self._length_):
            yield self[i]

    def __mul__(self, n):
        raise TypeError("unsupported operand type(s) for *: '" + self._t_.__name__ + "' and '" + type(n).__name__ + "'")

    def __repr__(self):
        return "<" + self._t_.__name__ + " object at " + hex(id(self)) + ">"

    @property
    def raw(self) -> Any:
        if self._type_ is not c_char:
            raise AttributeError("'" + self._t_.__name__ + "' object has no attribute 'raw'")
        return _f.ffi_bytes(self._b_, self._length_)

    @raw.setter
    def raw(self, v: Any):
        b = bytes(v)
        if len(b) > self._length_:
            raise ValueError("byte string too long")
        _f.ffi_move(self._b_, _f.ffi_data(b), len(b))

    @property
    def value(self) -> Any:
        if self._type_ is c_char:
            b = _f.ffi_bytes(self._b_, self._length_)
            n = b.find(b"\0")
            return b if n < 0 else b[:n]
        if self._type_ is c_wchar:
            s = _f.ffi_bytes(self._b_, self._length_ * 4).decode("utf-32-le")
            n = s.find("\0")
            return s if n < 0 else s[:n]
        raise AttributeError("'" + self._t_.__name__ + "' object has no attribute 'value'")

    @value.setter
    def value(self, v: Any):
        if self._type_ is c_char:
            if not isinstance(v, bytes):
                raise TypeError("bytes expected instead of " + type(v).__name__ + " instance")
            if len(v) > self._length_:
                raise ValueError("byte string too long")
        elif self._type_ is c_wchar:
            if not isinstance(v, str):
                raise TypeError("unicode string expected instead of " + type(v).__name__ + " instance")
            if len(v) > self._length_:
                raise ValueError("string too long")
        else:
            raise AttributeError("'" + self._t_.__name__ + "' object has no attribute 'value'")
        _put(self._t_, self._b_, v)


class _Pointer(_CData):
    _kind_ = _POINTER

    def __init__(self, t: Any, a: int, owner: Any):
        self._t_ = t
        self._b_ = a
        self._m_ = owner
        self._k_ = None
        self._type_ = t._type_
        self._plain_: int = t._plain_
        self._es_: int = 0

    def _to(self) -> int:
        p = _ptr_get(self._b_)
        if p == 0:
            raise ValueError("NULL pointer access")
        return p

    @property
    def contents(self) -> Any:
        return _at(self._type_, self._to(), self)

    @contents.setter
    def contents(self, v: Any):
        if not isinstance(v, _CData) or _type_of(v) is not self._type_ and not (
                isinstance(self._type_, type) and isinstance(v, self._type_)):
            raise TypeError("expected " + self._type_.__name__ + " instead of " + _tname(v) + " instance")
        _f.ffi_put(self._b_, _PS, v._b_)
        self._k_ = v

    def __getitem__(self, i: Any) -> Any:
        t: Any = self._type_
        if self._plain_ and isinstance(i, int):
            if self._es_ == 0:
                self._es_ = _tsize(t)
            return _f.ffi_get(self._to() + i * self._es_, self._plain_)
        if isinstance(i, slice):
            if i.stop is None:
                raise ValueError("slice stop is required")
            step: int = 1 if i.step is None else i.step
            if i.start is None and step < 0:
                raise ValueError("slice start is required for step < 0")
            r = range(0 if i.start is None else i.start, i.stop, step)
            l = [self[k] for k in r]
            if t is c_char:
                return b"".join(l)
            if t is c_wchar:
                return "".join(l)
            return l
        return _get(t, self._to() + _index(i) * _tsize(t), self)

    def __setitem__(self, i: Any, v: Any):
        t: Any = self._type_
        k: Any = _put(t, self._to() + _index(i) * _tsize(t), v)
        if k is not None:
            self._k_ = (self._k_, k)

    def __bool__(self) -> bool:
        return _ptr_get(self._b_) != 0

    def __repr__(self):
        return "<" + self._t_.__name__ + " object at " + hex(id(self)) + ">"


class _Ref:
    # what byref answers
    def __init__(self, obj: Any, offset: int):
        self._obj = obj
        self._a_ = obj._b_ + offset

    def __repr__(self):
        return "<cparam 'P' (" + hex(self._a_) + ")>"


def byref(obj: Any, offset: int = 0) -> Any:
    if not isinstance(obj, _CData):
        raise TypeError("byref() argument 1 must be _ctypes._CData, not " + type(obj).__name__)
    return _Ref(obj, offset)


def sizeof(t: Any) -> int:
    if isinstance(t, (Array, _Pointer, _CFuncPtr)):
        return t._t_._sz_
    if isinstance(t, _CData):
        return _tsize(type(t))
    if not hasattr(t, "_kind_"):
        raise TypeError("this type has no size")
    return _tsize(t)


def alignment(t: Any) -> int:
    if isinstance(t, (Array, _Pointer, _CFuncPtr)):
        return t._t_._al_
    if isinstance(t, _CData):
        return _talign(type(t))
    if not hasattr(t, "_kind_"):
        raise TypeError("no alignment info")
    return _talign(t)


def addressof(obj: Any) -> int:
    if not isinstance(obj, _CData):
        raise TypeError("invalid type")
    return obj._b_


def _address(v: Any) -> int:
    # an address given as a number, an array, a pointer, bytes or None
    if v is None:
        return 0
    if isinstance(v, int):
        return v
    if isinstance(v, (bytes, bytearray)):
        return _f.ffi_data(v)
    if isinstance(v, _Ref):
        return v._a_
    if isinstance(v, Array):
        return v._b_
    if isinstance(v, (_Pointer, _CFuncPtr)):
        return _ptr_get(v._b_)
    if isinstance(v, _SimpleCData) and type(v)._code_ > 50:
        return _ptr_get(v._b_)
    raise ArgumentError("argument 1: TypeError: wrong type")


def cast(obj: Any, typ: Any) -> Any:
    k: Any = obj
    if isinstance(obj, str):
        k = _cwide(obj)
        a: int = k.P
    elif isinstance(obj, bytes):
        k = _cbytes(obj)
        a = k.P
    else:
        a = _address(obj)
    if typ._kind_ != _POINTER and typ._kind_ != _FUNC and not (typ._kind_ == _SIMPLE and typ._code_ > 50):
        raise TypeError("cast() argument 2 must be a pointer, not " + typ.__name__)
    r: Any = typ()
    _f.ffi_put(r._b_, _PS, a)
    r._k_ = k
    return r


def memmove(dst: Any, src: Any, count) -> int:
    a = _address(dst)
    _f.ffi_move(a, _address(src), count)
    return a


def memset(dst: Any, c, count) -> int:
    a = _address(dst)
    _f.ffi_fill(a, c, count)
    return a


def string_at(ptr: Any, size=-1) -> bytes:
    a = _address(ptr)
    return _f.ffi_bytes(a, _f.ffi_strlen(a) if size < 0 else size)


def wstring_at(ptr: Any, size=-1) -> str:
    k: Any = _cwide(ptr) if isinstance(ptr, str) else None
    a: int = _address(ptr) if k is None else k.P
    return _f.ffi_bytes(a, (_f.ffi_wcslen(a) if size < 0 else size) * 4).decode("utf-32-le")


def create_string_buffer(init: Any, size: Any = None) -> Any:
    if isinstance(init, bytes):
        n: int = len(init) + 1 if size is None else size
        b: Any = _array_type(c_char, n)()
        b.value = init
        return b
    if isinstance(init, int):
        return _array_type(c_char, init)()
    raise TypeError(init)


c_buffer = create_string_buffer


def create_unicode_buffer(init: Any, size: Any = None) -> Any:
    if isinstance(init, str):
        n: int = len(init) + 1 if size is None else size
        b: Any = _array_type(c_wchar, n)()
        b.value = init
        return b
    if isinstance(init, int):
        return _array_type(c_wchar, init)()
    raise TypeError(init)


def get_errno() -> int:
    return _f.ffi_errno()


def set_errno(value) -> int:
    old = _f.ffi_errno()
    _f.ffi_set_errno(value)
    return old


# ---- calls

def _leaves(t: Any, at: int, out: list):
    k: int = t._kind_
    if k == _STRUCT or k == _UNION:
        for f in _layout(t).fields:
            _leaves(f.t, at + f.offset, out)
    elif k == _ARRAY:
        for i in range(t._length_):
            _leaves(t._type_, at + i * _tsize(t._type_), out)
    else:
        out.append((at, k == _SIMPLE and t._code_ in (24, 28), _tsize(t)))


_classes: dict = {}


def _classify(t: Any) -> str:
    # one letter for each eight bytes of a struct by value: i an integer
    # register, f a floating point one; "" when it goes through memory
    r: Any = _classes.get(t)
    if r is None:
        n = _tsize(t)
        r = ""
        if n <= 16:
            l: list = []
            _leaves(t, 0, l)
            w = ["f"] * ((n + 7) // 8)
            ok = True
            for a, fl, s in l:
                if a % s:
                    ok = False
                if not fl:
                    w[a // 8] = "i"
            r = "".join(w) if ok else ""
        _classes[t] = r
    return r


def _by_value(t: Any, a: int) -> Any:
    n = _tsize(t)
    w = _classify(t)
    if w == "":
        return _f.ffi_bytes(a, n)
    m = _f.ffi_new(16)
    _f.ffi_move(m.P, a, n)
    return tuple([_f.ffi_get(m.P + 8 * i, 28 if w[i] == "f" else 8) for i in range(len(w))])


def _convert(v: Any, keep: list) -> Any:
    # an argument without a declared type, or what from_param made of one
    if v is None:
        return 0
    if isinstance(v, int):
        n: int = v & 0xffffffff
        return n - (1 << 32) if n >> 31 else n
    if isinstance(v, bytes):
        m: Any = _cbytes(v)
        keep.append(m)
        return m.P
    if isinstance(v, str):
        w: Any = _cwide(v)
        keep.append(w)
        return w.P
    keep.append(v)
    if isinstance(v, _Ref):
        return v._a_
    if isinstance(v, _SimpleCData):
        c: int = type(v)._code_
        if c == 24:
            return _f.ffi_single(_f.ffi_get(v._b_, 24))
        if c == 41 or c == 44:
            return _f.ffi_get(v._b_, 11 if c == 41 else 14)
        if c > 50:
            return _ptr_get(v._b_)
        return _f.ffi_get(v._b_, 11 if c == 31 else c)
    if isinstance(v, Array):
        return v._b_
    if isinstance(v, (_Pointer, _CFuncPtr)):
        return _ptr_get(v._b_)
    if isinstance(v, _Aggregate):
        return _by_value(type(v), v._b_)
    if hasattr(v, "_as_parameter_"):
        return _convert(v._as_parameter_, keep)
    raise TypeError("Don't know how to convert parameter")


def _param(t: Any, v: Any) -> Any:
    # v for a parameter declared as t: a C value or a reference
    k: int = t._kind_
    if k == _SIMPLE:
        if isinstance(v, t):
            return v
        c: int = t._code_
        if c > 50 and not isinstance(v, int):
            if v is None:
                return None
            if c == 58:
                if isinstance(v, (bytes, str, _Ref, Array, _Pointer, _CFuncPtr)):
                    return v
                if isinstance(v, _SimpleCData) and type(v)._code_ > 50:
                    return v
            elif isinstance(v, (Array, _Pointer)) and v._type_ is (c_char if c == 51 else c_wchar):
                return v
            elif isinstance(v, _Ref) and _type_of(v._obj) is (c_char if c == 51 else c_wchar):
                return v
            elif c == 51 and isinstance(v, bytes) or c == 54 and isinstance(v, str):
                return v
            if hasattr(v, "_as_parameter_"):
                return _param(t, v._as_parameter_)
            raise TypeError("'" + _tname(v) + "' object cannot be interpreted as ctypes." + t.__name__)
        if c == 58 and isinstance(v, int):
            return t(v)
        if hasattr(v, "_as_parameter_"):
            return _param(t, v._as_parameter_)
        if c > 50:
            raise TypeError("'" + _tname(v) + "' object cannot be interpreted as ctypes." + t.__name__)
        r: Any = t()
        r._k_ = _store(t, r._b_, v)
        return r
    if k == _POINTER:
        if v is None:
            return None
        e: Any = t._type_
        if isinstance(v, _Pointer) and v._t_ is t:
            return v
        if isinstance(v, Array) and v._type_ is e:
            return v
        if isinstance(v, _Ref) and _is(v._obj, e):
            return v
        if isinstance(v, _CData) and _is(v, e):
            return _Ref(v, 0)
        if hasattr(v, "_as_parameter_"):
            return _param(t, v._as_parameter_)
        raise TypeError("expected " + t.__name__ + " instance instead of " + _refname(v))
    if k == _ARRAY:
        if isinstance(v, Array) and v._t_ is t:
            return v
        raise TypeError("expected " + t.__name__ + " instance instead of " + _refname(v))
    if k == _FUNC:
        if v is None or isinstance(v, _CFuncPtr):
            return v
        raise TypeError("expected CFunctionType instance instead of " + _refname(v))
    if isinstance(v, t):
        return v
    if hasattr(v, "_as_parameter_"):
        return _param(t, v._as_parameter_)
    raise TypeError("expected " + t.__name__ + " instance instead of " + _refname(v))


def _is(v: Any, t: Any) -> bool:
    if isinstance(t, type):
        return isinstance(v, t)
    return _type_of(v) is t


def _refname(v: Any) -> str:
    if isinstance(v, _Ref):
        return "pointer to " + _tname(v._obj)
    return _tname(v)


class _Miss:
    pass


_MISS: Any = _Miss()


def _callcode(t: Any) -> int:
    if hasattr(t, "_kind_") and _native(t):
        return t._code_
    return -1


class _CFuncPtr(_CData):
    _kind_ = _FUNC

    def __init__(self, t: Any, a: int, owner: Any):
        self._t_ = t
        self._b_ = a
        self._m_ = owner
        self._k_ = None
        self.argtypes: Any = t._argtypes_
        self.restype: Any = t._restype_
        self.errcheck: Any = None
        self.__name__: Any = "CFunctionType"
        self._ts_: Any = _MISS          # the argtypes and restype the codes are for
        self._tc_: Any = None
        self._rs_: Any = _MISS
        self._rc_: int = -1

    def _codes(self, types: Any, res: Any):
        self._ts_ = types
        self._tc_ = None if types is None else [_callcode(t) for t in types]
        self._rs_ = res
        self._rc_ = 0 if res is None else _plain(res) if hasattr(res, "_kind_") else -1
        if res is not None and self._rc_ == 0:
            self._rc_ = -1

    def __bool__(self) -> bool:
        return _ptr_get(self._b_) != 0

    def __repr__(self):
        return "<" + self._t_.__name__ + " object at " + hex(id(self)) + ">"

    def __call__(self, *args: Any) -> Any:
        types: Any = self.argtypes
        res: Any = self.restype
        if types is not self._ts_ or res is not self._rs_:
            self._codes(types, res)
        if self._rc_ >= 0 and self.errcheck is None:
            q: Any = _f.ffi_quick(_ptr_get(self._b_), args, self._tc_, self._rc_, self._t_._errno_, _MISS)
            if q is not _MISS:
                return q
        words: list = []
        keep: list = []
        n = 0 if types is None else len(types)
        if len(args) < n:
            raise TypeError("this function takes at least %d argument%s (%d given)" % (n, "" if n == 1 else "s", len(args)))
        i = 0
        out: Any = None
        big = False
        if res is not None and hasattr(res, "_kind_") and res._kind_ in (_STRUCT, _UNION):
            out = _f.ffi_new(_tsize(res) + 16)
            big = _classify(res) == ""
            if big:
                words.append(out.P)
        for v in args:
            try:
                if i < n:
                    t: Any = types[i]
                    p: Any = t.from_param(v)
                    words.append(_convert(p, keep))
                else:
                    words.append(_convert(v, keep))
            except (TypeError, ValueError, OverflowError) as e:
                m = str(e)
                if m == "Don't know how to convert parameter":
                    m += " " + str(i + 1)
                raise ArgumentError("argument " + str(i + 1) + ": " + type(e).__name__ + ": " + m) from None
            i += 1
        fn = _ptr_get(self._b_)
        if fn == 0:
            raise ValueError("NULL function pointer called")
        r = _f.ffi_new(32)
        _f.ffi_call(fn, words, r.P, self._t_._errno_)
        x: Any
        if res is None:
            x = None
        elif out is not None:
            if not big:
                w = _classify(res)
                gi = 0
                fi = 16
                for j in range(len(w)):
                    if w[j] == "f":
                        _f.ffi_move(out.P + 8 * j, r.P + fi, 8)
                        fi += 8
                    else:
                        _f.ffi_move(out.P + 8 * j, r.P + gi, 8)
                        gi += 8
            x = _at(res, out.P, out)
        elif hasattr(res, "_kind_"):
            at = r.P + 16 if res._kind_ == _SIMPLE and res._code_ in (24, 28) else r.P
            x = _get(res, at, r)
        else:
            x = res(_f.ffi_get(r.P, 4))
        f: Any = self.errcheck
        if f is not None:
            return f(x, self, args)
        return x


def _callback(t: Any, f: Any) -> Any:
    types: Any = t._argtypes_ or ()
    res: Any = t._restype_
    kept: list = [None]

    def run(at: int):
        # at: six integer registers, eight floating point ones, the stack's
        # arguments, and room for the answer
        gi = 0
        fi = 0
        st: int = _f.ffi_get(at + 112, 8)
        try:
            args: list = []
            for a in types:
                k: int = a._kind_
                if k == _STRUCT or k == _UNION:
                    n = _tsize(a)
                    m = _f.ffi_new(n + 8)
                    w = _classify(a)
                    if w == "" or gi + w.count("i") > 6 or fi + w.count("f") > 8:
                        _f.ffi_move(m.P, st, n)
                        st += (n + 7) // 8 * 8
                    else:
                        for j in range(len(w)):
                            if w[j] == "f":
                                _f.ffi_move(m.P + 8 * j, at + 48 + 8 * fi, 8)
                                fi += 1
                            else:
                                _f.ffi_move(m.P + 8 * j, at + 8 * gi, 8)
                                gi += 1
                    args.append(_at(a, m.P, m))
                    continue
                m = _f.ffi_new(8)
                if k == _SIMPLE and a._code_ in (24, 28):
                    if fi < 8:
                        _f.ffi_move(m.P, at + 48 + 8 * fi, 8)
                        fi += 1
                    else:
                        _f.ffi_move(m.P, st, 8)
                        st += 8
                elif gi < 6:
                    _f.ffi_move(m.P, at + 8 * gi, 8)
                    gi += 1
                else:
                    _f.ffi_move(m.P, st, 8)
                    st += 8
                args.append(_get(a, m.P, m))
            _f.ffi_fill(at + 120, 0, 32)
            v: Any = f(*args)
            if res is not None:
                if res._kind_ == _SIMPLE and res._code_ in (24, 28):
                    _store(res, at + 136, v)
                elif res._kind_ == _SIMPLE and res._code_ < 10:
                    m = _f.ffi_new(8)
                    _store(res, m.P, v)
                    _f.ffi_put(at + 120, 8, _f.ffi_get(m.P, res._code_))
                else:
                    kept[0] = _put(res, at + 120, v)
        except BaseException as e:
            import traceback
            sys.stdout.flush()
            sys.stderr.write("Exception ignored while calling ctypes callback function " + repr(f) + ":\n")
            traceback.print_exception(e)
    return run


_functypes: dict = {}


def CFUNCTYPE(restype, *argtypes, use_errno=False, use_last_error=False) -> Any:
    k = (restype, argtypes, use_errno)
    r: Any = _functypes.get(k)
    if r is None:
        r = _FuncType(restype, argtypes, use_errno)
        _functypes[k] = r
    return r


def PYFUNCTYPE(restype, *argtypes) -> Any:
    return CFUNCTYPE(restype, *argtypes)


# ---- libraries

class CDLL:
    def __init__(self, name: Any, mode=DEFAULT_MODE, handle: Any = None, use_errno=False,
                 use_last_error=False, winmode: Any = None):
        self._cache_: dict = {}
        self._type_ = _FuncType(c_int, None, use_errno)
        if name is not None:
            name = str(name)
        self._name = name
        if handle is not None:
            self._handle = handle
        elif name is None:
            self._handle = _f.ffi_self(mode | 2)
        else:
            self._handle = _f.ffi_open(name, mode | 2)
        if self._handle == 0:
            raise OSError(_f.ffi_error())

    def _function(self, name: Any) -> Any:
        if isinstance(name, int):
            raise AttributeError("functions are found by name")
        a = _f.ffi_sym(self._handle, name)
        if a == 0:
            raise AttributeError(_f.ffi_error())
        p: Any = self._type_(a)
        p.__name__ = name
        return p

    def __getattr__(self, name) -> Any:
        if name[:2] == "__" and name[-2:] == "__":
            raise AttributeError(name)
        c: dict = self._cache_
        if name not in c:
            c[name] = self._function(name)
        return c[name]

    def __getitem__(self, name) -> Any:
        return self._function(name)

    def __repr__(self):
        return "<" + type(self).__name__ + " '" + str(self._name) + "', handle " + hex(self._handle)[2:] + " at " + hex(id(self)) + ">"


class PyDLL(CDLL):
    pass


class LibraryLoader:
    def __init__(self, dlltype: Any):
        self._dlltype: Any = dlltype
        self._libs: dict = {}

    def __getattr__(self, name) -> Any:
        if name[:1] == "_":
            raise AttributeError(name)
        if name not in self._libs:
            self._libs[name] = self.LoadLibrary(name)
        return self._libs[name]

    def __getitem__(self, name) -> Any:
        return getattr(self, name)

    def LoadLibrary(self, name) -> Any:
        t: Any = self._dlltype
        return t(name)


cdll = LibraryLoader(CDLL)
pydll = LibraryLoader(PyDLL)
