# SPDX-License-Identifier: 0BSD
"""mimic_enum -- the base classes behind `from enum import Enum`.

The compiler rewrites a class derived from one of these (PyEnumLower): each
`NAME = value` of its body becomes an instance, made right after the class, and
the class gets the `_enum_*_` routines that need its own name. What is the same
for every enumeration is here.

Not here: the functional API (`Enum("Color", "RED GREEN")`, refused at compile
time), `__new__` in an enumeration (refused too).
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

    @staticmethod
    def _enum_bad_(name, v, top):
        """STRICT, and a bit no member has."""
        name = name[name.rfind(".") + 1:]
        n = max(v.bit_length(), top.bit_length())
        if v >= 0:
            given = "0b0 " + bin(v)[2:].rjust(n, "0")
        else:
            given = "0b1 " + bin((1 << v.bit_length()) + v)[2:].rjust(v.bit_length(), "0").rjust(n, "1")
        raise ValueError("<flag %r> invalid value %r\n    given %s\n  allowed %s" % (
            name, v, given, "0b0 " + bin(top)[2:].rjust(n, "0")))

    @staticmethod
    def _enum_check_(names, name, what):
        """@verify(CONTINUOUS) and @verify(NAMED_FLAGS)"""
        name = name[name.rfind(".") + 1:]
        flag = False
        if what == "UNIQUE":
            same = [k + " -> " + names[k]._name_ for k in names if names[k]._name_ != k]
            if same:
                raise ValueError("aliases found in <enum %r>: %s" % (name, ", ".join(same)))
            return
        values = []
        for k in names:
            m = names[k]
            flag = flag or isinstance(m, Flag)
            values.append(int(m._value_))
        kind = "flag" if flag else "enum"
        if what == "CONTINUOUS":
            if len(values) < 2:
                return
            missing = []
            i = min(values) + 1
            if flag:
                i = 1
                while i <= min(values):
                    i = i * 2
            while i < max(values):
                if i not in values:
                    missing.append(str(i))
                i = i * 2 if flag else i + 1
            if missing:
                raise ValueError("invalid %s %r: missing values %s" % (kind, name, ", ".join(missing)))
            return
        single = 0
        for v in values:
            if v > 0 and v & (v - 1) == 0:
                single = single | v
        bad = []
        lost = 0
        for k in names:
            v = int(names[k]._value_)
            if v > 0 and v & (v - 1) and v & ~single:
                bad.append(k)
                lost = lost | (v & ~single)
        if bad:
            if len(bad) == 1:
                who = "alias %s is missing" % bad[0]
            else:
                who = "aliases %s and %s are missing" % (", ".join(bad[:-1]), bad[-1])
            raise ValueError("invalid Flag %r: %s combined values of 0x%x "
                             "[use enum.show_flag_values(value) for details]" % (name, who, lost))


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

    def __pos__(self):
        return +self._value_

    def __round__(self, n=None):
        return round(self._value_, n)

    def __trunc__(self):
        return int(self._value_)

    def __floor__(self):
        return self._value_ // 1

    def __ceil__(self):
        return -(-self._value_ // 1)

    def __divmod__(self, o):
        return divmod(self._value_, _raw(o))

    def __rdivmod__(self, o):
        return divmod(o, self._value_)

    @property
    def real(self):
        return self._value_

    @property
    def imag(self):
        return 0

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

    def conjugate(self):
        return self._value_

    def to_bytes(self, length=1, byteorder="big", signed=False):
        return int(self._value_).to_bytes(length, byteorder, signed=signed)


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

    def strip(self, chars=None):
        return self._value_.strip(chars)

    def lstrip(self, chars=None):
        return self._value_.lstrip(chars)

    def rstrip(self, chars=None):
        return self._value_.rstrip(chars)

    def swapcase(self):
        return self._value_.swapcase()

    def casefold(self):
        return self._value_.casefold()

    def isdigit(self):
        return self._value_.isdigit()

    def isalpha(self):
        return self._value_.isalpha()

    def isidentifier(self):
        return self._value_.isidentifier()

    def isupper(self):
        return self._value_.isupper()

    def islower(self):
        return self._value_.islower()

    def removeprefix(self, p):
        return self._value_.removeprefix(p)

    def removesuffix(self, p):
        return self._value_.removesuffix(p)

    def partition(self, sep):
        return self._value_.partition(sep)

    def rpartition(self, sep):
        return self._value_.rpartition(sep)

    def center(self, w, fill=" "):
        return self._value_.center(w, fill)

    def ljust(self, w, fill=" "):
        return self._value_.ljust(w, fill)

    def rjust(self, w, fill=" "):
        return self._value_.rjust(w, fill)

    def zfill(self, w):
        return self._value_.zfill(w)

    def encode(self, encoding="utf-8", errors="strict"):
        return self._value_.encode(encoding, errors)

    def __iter__(self):
        return iter(self._value_)

    def __mul__(self, n):
        return self._value_ * n

    def __rmul__(self, n):
        return self._value_ * n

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

    def __invert__(self):
        return self._enum_make_(~self._value_)

    def __neg__(self):
        return -self._value_

    def __abs__(self):
        return abs(self._value_)

    def __mul__(self, o):
        return self._value_ * _raw(o)

    def __rmul__(self, o):
        return o * self._value_

    def __floordiv__(self, o):
        return self._value_ // _raw(o)

    def __mod__(self, o):
        return self._value_ % _raw(o)

    def __pos__(self):
        return +self._value_

    def __round__(self, n=None):
        return round(self._value_, n)

    def __trunc__(self):
        return int(self._value_)

    def __floor__(self):
        return self._value_ // 1

    def __ceil__(self):
        return -(-self._value_ // 1)

    def __divmod__(self, o):
        return divmod(self._value_, _raw(o))

    def __rdivmod__(self, o):
        return divmod(o, self._value_)

    @property
    def real(self):
        return self._value_

    @property
    def imag(self):
        return 0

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

    def conjugate(self):
        return self._value_

    def to_bytes(self, length=1, byteorder="big", signed=False):
        return int(self._value_).to_bytes(length, byteorder, signed=signed)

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


class FlagBoundary(str):
    """What a flag does with bits no member has; the compiler reads the name."""


STRICT = FlagBoundary("strict")
CONFORM = FlagBoundary("conform")
EJECT = FlagBoundary("eject")
KEEP = FlagBoundary("keep")
CONTINUOUS = "no skipped integer values"
NAMED_FLAGS = "multi-flag aliases may not contain unnamed flags"
UNIQUE = "one name per value"


def _is_enum_type(x):
    """isinstance(x, EnumType)"""
    return isinstance(x, type) and issubclass(x, Enum)
