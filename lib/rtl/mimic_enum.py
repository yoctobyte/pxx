# SPDX-License-Identifier: 0BSD
"""mimic_enum -- the base classes behind `from enum import Enum`.

The compiler rewrites a class derived from one of these (PyEnumLower): each
`NAME = value` of its body becomes an instance, made right after the class, and
the class gets the `_enum_*_` routines that need its own name. What is the same
for every enumeration is here.

Not here: the functional API (`Enum("Color", "RED GREEN")`, refused at compile
time), `__new__` in an enumeration (refused too), EnumMeta, boundaries other
than the default ones.
"""


class Enum:
    def __init__(self, name, value):
        self.name = name
        self.value = value
        self._name_ = name
        self._value_ = value

    def _enum_cls_(self):
        return type(self).__name__

    def __copy__(self):
        return self

    def __deepcopy__(self, memo):
        return self

    def __repr__(self):
        return "<" + self._enum_cls_() + "." + str(self._name_) + ": " + repr(self._value_) + ">"

    def __str__(self):
        return self._enum_cls_() + "." + str(self._name_)

    def __format__(self, spec):
        return format(str(self), spec)

    def __hash__(self):
        return hash(self._name_)

    @staticmethod
    def _enum_next_(seen, name):
        top = 0
        for m in seen:
            if m._value_ > top:
                top = m._value_
        return [top + 1][0]      # untyped: StrEnum answers a str

    @staticmethod
    def _enum_in_list_(value):
        return True


def _raw(x):
    if isinstance(x, Enum):
        return x._value_
    return x


class _IntMix(Enum):
    """`class C(int, Enum)`: a member is its number, spelled C.NAME."""

    def __pxx_is_int__(self):
        pass

    def __hash__(self):
        return hash(self._value_)

    def __int__(self):
        return self._value_

    def __index__(self):
        return self._value_

    def __float__(self):
        return float(self._value_)

    def __bool__(self):
        return self._value_ != 0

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

    def __floordiv__(self, o):
        return self._value_ // _raw(o)

    def __rfloordiv__(self, o):
        return o // self._value_

    def __truediv__(self, o):
        return self._value_ / _raw(o)

    def __rtruediv__(self, o):
        return o / self._value_

    def __mod__(self, o):
        return self._value_ % _raw(o)

    def __rmod__(self, o):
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

    def __neg__(self):
        return -self._value_

    def __abs__(self):
        return abs(self._value_)

    def __invert__(self):
        return ~self._value_


class _FloatMix(_IntMix):
    def __pxx_is_float__(self):
        pass


class IntEnum(_IntMix):
    def __str__(self):
        return str(self._value_)

    def __format__(self, spec):
        return format(self._value_, spec)


class _StrMix(Enum):
    """`class C(str, Enum)`: a member is its text, spelled C.NAME by str()."""

    def __pxx_is_str__(self):
        pass

    def __hash__(self):
        return hash(self._value_)

    def __bool__(self):
        return self._value_ != ""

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

    def __add__(self, o):
        return self._value_ + _raw(o)

    def __radd__(self, o):
        return o + self._value_

    def __len__(self):
        return len(self._value_)

    def __contains__(self, o):
        return _raw(o) in self._value_

    def __getitem__(self, i):
        return self._value_[i]

    def upper(self):
        return self._value_.upper()

    def lower(self):
        return self._value_.lower()

    def title(self):
        return self._value_.title()

    def capitalize(self):
        return self._value_.capitalize()

    def strip(self):
        return self._value_.strip()

    def startswith(self, s):
        return self._value_.startswith(s)

    def endswith(self, s):
        return self._value_.endswith(s)

    def replace(self, a, b):
        return self._value_.replace(a, b)

    def split(self, sep=None):
        return self._value_.split(sep)


class StrEnum(_StrMix):
    def __str__(self):
        return self._value_

    def __format__(self, spec):
        return format(self._value_, spec)

    @staticmethod
    def _enum_next_(seen, name):
        return [name.lower()][0]


def _next_bit(seen):
    top = 0
    for m in seen:
        if m._value_ > top:
            top = m._value_
    bit = 1
    while bit <= top:
        bit = bit * 2
    return bit


class Flag(Enum):
    def _enum_make_(self, v):
        return [v][0]

    def _enum_mask_(self):
        return 0

    def _enum_other_(self, o):
        if isinstance(o, Enum):
            return o._value_
        raise TypeError("unsupported operand type for a Flag: " + repr(o))

    def __repr__(self):
        if self._name_ is None:
            return "<" + self._enum_cls_() + ": " + repr(self._value_) + ">"
        return "<" + self._enum_cls_() + "." + self._name_ + ": " + repr(self._value_) + ">"

    def __str__(self):
        if self._name_ is None:
            return self._enum_cls_() + "(" + repr(self._value_) + ")"
        return self._enum_cls_() + "." + self._name_

    def __hash__(self):
        return hash(self._value_)

    def __bool__(self):
        return self._value_ != 0

    def __or__(self, o):
        return self._enum_make_(self._value_ | self._enum_other_(o))

    def __and__(self, o):
        return self._enum_make_(self._value_ & self._enum_other_(o))

    def __xor__(self, o):
        return self._enum_make_(self._value_ ^ self._enum_other_(o))

    def __invert__(self):
        return self._enum_make_(self._enum_mask_() & ~self._value_)

    def __contains__(self, o):
        w = self._enum_other_(o)
        return (self._value_ & w) == w

    def __len__(self):
        return bin(self._value_).count("1")

    def __iter__(self):
        return iter(self._enum_bits_())

    def _enum_bits_(self):
        r = []
        bit = 1
        while bit <= self._value_:
            if self._value_ & bit:
                r.append(self._enum_make_(bit))
            bit = bit * 2
        return r

    @staticmethod
    def _enum_next_(seen, name):
        return [_next_bit(seen)][0]

    @staticmethod
    def _enum_in_list_(value):
        return value > 0 and (value & (value - 1)) == 0


class IntFlag(Flag):
    def __pxx_is_int__(self):
        pass

    def _enum_other_(self, o):
        return _raw(o)

    def __str__(self):
        return str(self._value_)

    def __format__(self, spec):
        return format(self._value_, spec)

    def __int__(self):
        return self._value_

    def __index__(self):
        return self._value_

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

    def __ror__(self, o):
        return self._enum_make_(self._value_ | o)

    def __rand__(self, o):
        return self._enum_make_(self._value_ & o)

    def __rxor__(self, o):
        return self._enum_make_(self._value_ ^ o)

    def __add__(self, o):
        return self._value_ + _raw(o)

    def __radd__(self, o):
        return o + self._value_

    def __sub__(self, o):
        return self._value_ - _raw(o)

    def __lshift__(self, o):
        return self._value_ << _raw(o)

    def __rshift__(self, o):
        return self._value_ >> _raw(o)


def auto():
    """Only ever reached outside an enumeration's body."""
    raise TypeError("auto() outside an enumeration")


def unique(cls):
    """The compiler takes `@unique` off the class and checks it itself."""
    return cls
