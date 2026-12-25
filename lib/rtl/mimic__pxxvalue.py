# SPDX-License-Identifier: 0BSD
"""mimic__pxxvalue -- what `class C(str)`, `class C(int)` and `class C(float)` derive from.

The compiler puts these in place of the built-in type (PySubBuiltins). An
instance holds the plain value in `_value_`; the `__pxx_is_*__` marks make the
runtime take it wherever it takes one. As in CPython, what a method or an
operator answers is a plain value again.
"""
from typing import Any

pyvalue_on()


class _pxxvalue:
    _value_: Any

    def __init__(self, *a, **k):
        pass

    def __hash__(self):
        return hash(self._value_)

    def __eq__(self, o):
        return self._value_ == _raw(o)

    def __ne__(self, o):
        return self._value_ != _raw(o)

    def __lt__(self, o):
        return self._value_ < _raw(o)

    def __le__(self, o):
        return self._value_ <= _raw(o)

    def __gt__(self, o):
        return self._value_ > _raw(o)

    def __ge__(self, o):
        return self._value_ >= _raw(o)

    def __repr__(self):
        return repr(self._value_)

    def __str__(self):
        return str(self._value_)

    def __format__(self, spec):
        me: Any = self
        if spec == "":
            return str(me)
        return format(self._value_, spec)


def _raw(x: Any) -> Any:
    if isinstance(x, _pxxvalue):
        return x._value_
    return x


class _pxxstr(_pxxvalue):
    def __new__(cls, object: Any = "", encoding: Any = None, errors="strict"):
        me: Any = super().__new__(cls)
        me._value_ = str(object) if encoding is None else object.decode(encoding, errors)
        return me

    def __pxx_is_str__(self):
        pass

    def __bool__(self):
        return self._value_ != ""

    def __len__(self):
        return len(self._value_)

    def __iter__(self):
        return iter(self._value_)

    def __contains__(self, o):
        return _raw(o) in self._value_

    def __getitem__(self, i):
        return self._value_[i]

    def __add__(self, o):
        return self._value_ + _raw(o)

    def __radd__(self, o):
        return o + self._value_

    def __mul__(self, n):
        return self._value_ * n

    def __rmul__(self, n):
        return self._value_ * n

    def __mod__(self, o):
        return self._value_ % o

    def __getnewargs__(self):
        return (self._value_,)

    def upper(self):
        return self._value_.upper()

    def lower(self):
        return self._value_.lower()

    def title(self):
        return self._value_.title()

    def capitalize(self):
        return self._value_.capitalize()

    def swapcase(self):
        return self._value_.swapcase()

    def casefold(self):
        return self._value_.casefold()

    def isdigit(self):
        return self._value_.isdigit()

    def isalpha(self):
        return self._value_.isalpha()

    def isalnum(self):
        return self._value_.isalnum()

    def isdecimal(self):
        return self._value_.isdecimal()

    def isnumeric(self):
        return self._value_.isnumeric()

    def isspace(self):
        return self._value_.isspace()

    def istitle(self):
        return self._value_.istitle()

    def isascii(self):
        return self._value_.isascii()

    def isprintable(self):
        return self._value_.isprintable()

    def isidentifier(self):
        return self._value_.isidentifier()

    def isupper(self):
        return self._value_.isupper()

    def islower(self):
        return self._value_.islower()

    def strip(self, chars=None):
        return self._value_.strip(_raw(chars))

    def lstrip(self, chars=None):
        return self._value_.lstrip(_raw(chars))

    def rstrip(self, chars=None):
        return self._value_.rstrip(_raw(chars))

    def removeprefix(self, p):
        return self._value_.removeprefix(_raw(p))

    def removesuffix(self, p):
        return self._value_.removesuffix(_raw(p))

    def partition(self, p):
        return self._value_.partition(_raw(p))

    def rpartition(self, p):
        return self._value_.rpartition(_raw(p))

    def center(self, w, fill: Any = " "):
        return self._value_.center(w, fill)

    def ljust(self, w, fill: Any = " "):
        return self._value_.ljust(w, fill)

    def rjust(self, w, fill: Any = " "):
        return self._value_.rjust(w, fill)

    def zfill(self, w):
        return self._value_.zfill(w)

    def encode(self, encoding="utf-8", errors="strict"):
        return self._value_.encode(encoding, errors)

    def expandtabs(self, tabsize=8):
        return self._value_.expandtabs(tabsize)

    def splitlines(self, keepends=False):
        return self._value_.splitlines(keepends)

    def split(self, sep=None, maxsplit=-1):
        return self._value_.split(_raw(sep), maxsplit)

    def rsplit(self, sep=None, maxsplit=-1):
        return self._value_.rsplit(_raw(sep), maxsplit)

    def join(self, items):
        return self._value_.join(items)

    def replace(self, old, new, count=-1):
        return self._value_.replace(_raw(old), _raw(new), count)

    def translate(self, table):
        return self._value_.translate(table)

    def format(self, *a, **k):
        return self._value_.format(*a, **k)

    def format_map(self, d):
        return self._value_.format_map(d)

    def startswith(self, p, start: Any = 0, end: Any = None):
        if start == 0 and end is None:
            return self._value_.startswith(_raw(p))
        return self._value_[start:end].startswith(_raw(p))

    def endswith(self, p, start: Any = 0, end: Any = None):
        if start == 0 and end is None:
            return self._value_.endswith(_raw(p))
        return self._value_[start:end].endswith(_raw(p))

    def find(self, p, start: Any = 0, end: Any = None):
        if end is None:
            return self._value_.find(_raw(p), start)
        return self._value_.find(_raw(p), start, end)

    def rfind(self, p, start: Any = 0, end: Any = None):
        if end is None:
            return self._value_.rfind(_raw(p), start)
        return self._value_.rfind(_raw(p), start, end)

    def index(self, p, start: Any = 0, end: Any = None):
        if end is None:
            return self._value_.index(_raw(p), start)
        return self._value_.index(_raw(p), start, end)

    def rindex(self, p, start: Any = 0, end: Any = None):
        if end is None:
            return self._value_.rindex(_raw(p), start)
        return self._value_.rindex(_raw(p), start, end)

    def count(self, p, start: Any = 0, end: Any = None):
        if end is None:
            return self._value_.count(_raw(p), start)
        return self._value_.count(_raw(p), start, end)


class _pxxint(_pxxvalue):
    def __new__(cls, x: Any = 0, base: Any = None):
        me: Any = super().__new__(cls)
        me._value_ = int(x) if base is None else int(x, base)
        return me

    def __pxx_is_int__(self):
        pass

    def __bool__(self):
        return self._value_ != 0

    def __int__(self):
        return int(self._value_)

    def __float__(self):
        return float(self._value_)

    def __trunc__(self):
        return int(self._value_)

    def __index__(self):
        return self._value_

    def __add__(self, o):
        return self._value_ + _raw(o)

    def __radd__(self, o):
        return o + self._value_

    def __sub__(self, o):
        return self._value_ - _raw(o)

    def __rsub__(self, o):
        return o - self._value_

    def __mul__(self, o):
        return self._value_ * _raw(o)

    def __rmul__(self, o):
        return o * self._value_

    def __truediv__(self, o):
        return self._value_ / _raw(o)

    def __rtruediv__(self, o):
        return o / self._value_

    def __floordiv__(self, o):
        return self._value_ // _raw(o)

    def __rfloordiv__(self, o):
        return o // self._value_

    def __mod__(self, o):
        return self._value_ % _raw(o)

    def __rmod__(self, o):
        me: Any = self
        if isinstance(o, str):
            return o % (me,)
        return o % self._value_

    def __pow__(self, o):
        return self._value_ ** _raw(o)

    def __rpow__(self, o):
        return o ** self._value_

    def __and__(self, o):
        return self._value_ & _raw(o)

    def __rand__(self, o):
        return o & self._value_

    def __or__(self, o):
        return self._value_ | _raw(o)

    def __ror__(self, o):
        return o | self._value_

    def __xor__(self, o):
        return self._value_ ^ _raw(o)

    def __rxor__(self, o):
        return o ^ self._value_

    def __lshift__(self, o):
        return self._value_ << _raw(o)

    def __rlshift__(self, o):
        return o << self._value_

    def __rshift__(self, o):
        return self._value_ >> _raw(o)

    def __rrshift__(self, o):
        return o >> self._value_

    def __divmod__(self, o):
        return divmod(self._value_, _raw(o))

    def __rdivmod__(self, o):
        return divmod(o, self._value_)

    def __neg__(self):
        return -self._value_

    def __pos__(self):
        return +self._value_

    def __abs__(self):
        return abs(self._value_)

    def __invert__(self):
        return ~self._value_

    def __round__(self, n=None):
        return round(self._value_, n)

    def __floor__(self):
        return self._value_ // 1

    def __ceil__(self):
        return -(-self._value_ // 1)

    def conjugate(self):
        return self._value_

    def __getnewargs__(self):
        return (self._value_,)

    @property
    def real(self):
        return self._value_

    @property
    def imag(self):
        return 0

    def __str__(self):
        me: Any = self
        return me.__repr__()

    @property
    def numerator(self):
        return self._value_

    @property
    def denominator(self):
        return 1

    def bit_length(self):
        return int(self._value_).bit_length()

    def bit_count(self):
        return int(self._value_).bit_count()

    def to_bytes(self, length=1, byteorder="big", *, signed=False):
        return int(self._value_).to_bytes(length, byteorder, signed=signed)

    def as_integer_ratio(self):
        return (self._value_, 1)

    def is_integer(self):
        return True


class _pxxfloat(_pxxvalue):
    def __new__(cls, x: Any = 0.0):
        me: Any = super().__new__(cls)
        me._value_ = float(x)
        return me

    def __pxx_is_float__(self):
        pass

    def __bool__(self):
        return self._value_ != 0

    def __int__(self):
        return int(self._value_)

    def __float__(self):
        return float(self._value_)

    def __trunc__(self):
        return int(self._value_)

    def __add__(self, o):
        return self._value_ + _raw(o)

    def __radd__(self, o):
        return o + self._value_

    def __sub__(self, o):
        return self._value_ - _raw(o)

    def __rsub__(self, o):
        return o - self._value_

    def __mul__(self, o):
        return self._value_ * _raw(o)

    def __rmul__(self, o):
        return o * self._value_

    def __truediv__(self, o):
        return self._value_ / _raw(o)

    def __rtruediv__(self, o):
        return o / self._value_

    def __floordiv__(self, o):
        return self._value_ // _raw(o)

    def __rfloordiv__(self, o):
        return o // self._value_

    def __mod__(self, o):
        return self._value_ % _raw(o)

    def __rmod__(self, o):
        me: Any = self
        if isinstance(o, str):
            return o % (me,)
        return o % self._value_

    def __pow__(self, o):
        return self._value_ ** _raw(o)

    def __rpow__(self, o):
        return o ** self._value_

    def __divmod__(self, o):
        return divmod(self._value_, _raw(o))

    def __rdivmod__(self, o):
        return divmod(o, self._value_)

    def __neg__(self):
        return -self._value_

    def __pos__(self):
        return +self._value_

    def __abs__(self):
        return abs(self._value_)

    def __round__(self, n=None):
        return round(self._value_, n)

    def __floor__(self):
        return int(self._value_ // 1)

    def __ceil__(self):
        return int(-(-self._value_ // 1))

    def conjugate(self):
        return self._value_

    def __getnewargs__(self):
        return (self._value_,)

    @property
    def real(self):
        return self._value_

    @property
    def imag(self):
        return 0.0

    def __str__(self):
        me: Any = self
        return me.__repr__()

    def is_integer(self):
        return float(self._value_).is_integer()

    def hex(self):
        return float(self._value_).hex()

    def as_integer_ratio(self):
        return float(self._value_).as_integer_ratio()
