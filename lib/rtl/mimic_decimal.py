# SPDX-License-Identifier: 0BSD
"""decimal for Nil Python: the General Decimal Arithmetic Specification.

A finite number is (-1)**_sign * _int * 10**_exp; _kind says whether it is one.
"""
import numbers
import math
import _pxxctx

ROUND_DOWN = "ROUND_DOWN"
ROUND_HALF_UP = "ROUND_HALF_UP"
ROUND_HALF_EVEN = "ROUND_HALF_EVEN"
ROUND_CEILING = "ROUND_CEILING"
ROUND_FLOOR = "ROUND_FLOOR"
ROUND_UP = "ROUND_UP"
ROUND_HALF_DOWN = "ROUND_HALF_DOWN"
ROUND_05UP = "ROUND_05UP"

_ROUNDINGS = (ROUND_DOWN, ROUND_HALF_UP, ROUND_HALF_EVEN, ROUND_CEILING, ROUND_FLOOR, ROUND_UP,
              ROUND_HALF_DOWN, ROUND_05UP)

HAVE_THREADS = True
HAVE_CONTEXTVAR = True
MAX_PREC = 999999999999999999
MAX_EMAX = 999999999999999999
MIN_EMIN = -999999999999999999
MIN_ETINY = -1999999999999999997

__all__ = ["Decimal", "Context", "DecimalTuple", "DefaultContext", "BasicContext", "ExtendedContext",
           "DecimalException", "Clamped", "InvalidOperation", "DivisionByZero", "Inexact", "Rounded",
           "Subnormal", "Overflow", "Underflow", "FloatOperation", "DivisionImpossible",
           "InvalidContext", "ConversionSyntax", "DivisionUndefined",
           "ROUND_DOWN", "ROUND_HALF_UP", "ROUND_HALF_EVEN", "ROUND_CEILING", "ROUND_FLOOR", "ROUND_UP",
           "ROUND_HALF_DOWN", "ROUND_05UP", "setcontext", "getcontext", "localcontext",
           "MAX_PREC", "MAX_EMAX", "MIN_EMIN", "MIN_ETINY", "HAVE_THREADS", "HAVE_CONTEXTVAR"]


class DecimalException(ArithmeticError):
    pass


class Clamped(DecimalException):
    pass


class InvalidOperation(DecimalException):
    pass


class ConversionSyntax(InvalidOperation):
    pass


class DivisionByZero(DecimalException, ZeroDivisionError):
    pass


class DivisionImpossible(InvalidOperation):
    pass


# one base each here: the classes left out share an ancestor with the one given
class DivisionUndefined(InvalidOperation):
    pass


class Inexact(DecimalException):
    pass


class InvalidContext(InvalidOperation):
    pass


class Rounded(DecimalException):
    pass


class Subnormal(DecimalException):
    pass


class Overflow(Inexact):
    pass


class Underflow(Inexact):
    pass


class FloatOperation(DecimalException):
    pass


_SIGNALS = [InvalidOperation, FloatOperation, DivisionByZero, Overflow, Underflow, Subnormal, Inexact,
            Rounded, Clamped]

# _kind
_FINITE = 0
_INF = 1
_NAN = 2
_SNAN = 3


class DecimalTuple:
    def __init__(self, sign, digits, exponent):
        self.sign = sign
        self.digits = digits
        self.exponent = exponent

    def __iter__(self):
        return iter((self.sign, self.digits, self.exponent))

    def __len__(self):
        return 3

    def __getitem__(self, i):
        return (self.sign, self.digits, self.exponent)[i]

    def __eq__(self, other):
        if isinstance(other, DecimalTuple) or isinstance(other, tuple):
            return tuple(self) == tuple(other)
        return False

    def __hash__(self):
        return hash((self.sign, self.digits, self.exponent))

    def __repr__(self):
        return "DecimalTuple(sign=%r, digits=%r, exponent=%r)" % (self.sign, self.digits, self.exponent)


def _ndigits(n):
    """How many digits n >= 0 has; 1 for 0."""
    if n < 10 ** 18:
        return len(str(n))
    k = (n.bit_length() * 30103) // 100000
    return k + 1 if n >= 10 ** k else k


def _round_div(sign, n, k, rounding):
    """n // 10**k, rounded; and whether anything was lost. k > 0."""
    unit = 10 ** k
    q, r = divmod(n, unit)
    if r == 0:
        return q, False
    up = False
    if rounding == ROUND_HALF_EVEN:
        twice = r * 2
        up = twice > unit or (twice == unit and q % 2 == 1)
    elif rounding == ROUND_HALF_UP:
        up = r * 2 >= unit
    elif rounding == ROUND_DOWN:
        up = False
    elif rounding == ROUND_UP:
        up = True
    elif rounding == ROUND_CEILING:
        up = sign == 0
    elif rounding == ROUND_FLOOR:
        up = sign == 1
    elif rounding == ROUND_HALF_DOWN:
        up = r * 2 > unit
    else:
        up = q % 5 == 0
    return (q + 1 if up else q), True


def _raw(sign, coeff, exp, kind=0):
    d = Decimal(None)
    d._sign = sign
    d._int = coeff
    d._exp = exp
    d._kind = kind
    return d


def _nan():
    return _raw(0, 0, 0, _NAN)


class Context:
    def __init__(self, prec=None, rounding=None, Emin=None, Emax=None, capitals=None, clamp=None,
                 flags=None, traps=None):
        base = _defaults[0] if _defaults else None
        self.prec = prec if prec is not None else (base.prec if base else 28)
        self.rounding = rounding if rounding is not None else (base.rounding if base else ROUND_HALF_EVEN)
        self.Emin = Emin if Emin is not None else (base.Emin if base else -999999)
        self.Emax = Emax if Emax is not None else (base.Emax if base else 999999)
        self.capitals = capitals if capitals is not None else (base.capitals if base else 1)
        self.clamp = clamp if clamp is not None else (base.clamp if base else 0)
        if traps is None:
            wanted = [s for s in _SIGNALS if base.traps[s]] if base else [DivisionByZero, Overflow, InvalidOperation]
            self.traps = _signal_dict(wanted)
        elif isinstance(traps, dict):
            self.traps = _signal_dict([s for s in traps if traps[s]])
        else:
            self.traps = _signal_dict(traps)
        if flags is None:
            self.flags = _signal_dict([])
        elif isinstance(flags, dict):
            self.flags = _signal_dict([s for s in flags if flags[s]])
        else:
            self.flags = _signal_dict(flags)
        self._check()

    def _check(self):
        if not isinstance(self.prec, int):
            raise TypeError("an integer is required")
        if self.prec < 1 or self.prec > MAX_PREC:
            raise ValueError("valid range for prec is [1, MAX_PREC]")
        if self.rounding not in _ROUNDINGS:
            raise TypeError("valid values for rounding are:\n  [ROUND_CEILING, ROUND_FLOOR, ROUND_UP, "
                            "ROUND_DOWN,\n   ROUND_HALF_UP, ROUND_HALF_DOWN, ROUND_HALF_EVEN,\n   ROUND_05UP]")

    def __repr__(self):
        return ("Context(prec=%d, rounding=%s, Emin=%d, Emax=%d, capitals=%d, clamp=%d, flags=[%s], traps=[%s])"
                % (self.prec, self.rounding, self.Emin, self.Emax, self.capitals, self.clamp,
                   ", ".join([s.__name__ for s in _SIGNALS if self.flags[s]]),
                   ", ".join([s.__name__ for s in _SIGNALS if self.traps[s]])))

    def copy(self):
        return Context(self.prec, self.rounding, self.Emin, self.Emax, self.capitals, self.clamp,
                       self.flags, self.traps)

    def __copy__(self):
        return self.copy()

    def clear_flags(self):
        for s in _SIGNALS:
            self.flags[s] = False

    def clear_traps(self):
        for s in _SIGNALS:
            self.traps[s] = False

    def Etiny(self):
        return self.Emin - self.prec + 1

    def Etop(self):
        return self.Emax - self.prec + 1

    def _signal(self, signal, why=None):
        self.flags[signal] = True
        if self.traps[signal]:
            raise signal([why if why is not None else signal])

    def _float_used(self, always):
        self.flags[FloatOperation] = True
        if always and self.traps[FloatOperation]:
            raise FloatOperation([FloatOperation])

    def _invalid(self, why=None):
        self._signal(InvalidOperation, why)
        return _nan()

    def create_decimal(self, num="0"):
        d = Decimal(num, self)
        if d._kind >= _NAN and _ndigits(d._int) > self.prec - self.clamp and d._int:
            return self._invalid(ConversionSyntax)
        return d._fix(self)

    def create_decimal_from_float(self, f):
        return Decimal.from_float(f)._fix(self)

    def abs(self, a):
        return _dec(a).__abs__(self)

    def add(self, a, b):
        return _dec(a)._add(_dec(b), self)

    def subtract(self, a, b):
        return _dec(a)._add(_dec(b), self, 1)

    def multiply(self, a, b):
        return _dec(a)._mul(_dec(b), self)

    def divide(self, a, b):
        return _dec(a)._div(_dec(b), self)

    def divide_int(self, a, b):
        return _dec(a)._divmod(_dec(b), self, "//")[0]

    def remainder(self, a, b):
        return _dec(a)._divmod(_dec(b), self, "%")[1]

    def divmod(self, a, b):
        return _dec(a)._divmod(_dec(b), self, "divmod")

    def remainder_near(self, a, b):
        return _dec(a).remainder_near(b, self)

    def minus(self, a):
        return _dec(a).__neg__(self)

    def plus(self, a):
        return _dec(a).__pos__(self)

    def power(self, a, b, modulo=None):
        return _dec(a).__pow__(b, modulo, self)

    def sqrt(self, a):
        return _dec(a).sqrt(self)

    def exp(self, a):
        return _dec(a).exp(self)

    def ln(self, a):
        return _dec(a).ln(self)

    def log10(self, a):
        return _dec(a).log10(self)

    def logb(self, a):
        return _dec(a).logb(self)

    def fma(self, a, b, c):
        return _dec(a).fma(b, c, self)

    def compare(self, a, b):
        return _dec(a).compare(b, self)

    def compare_signal(self, a, b):
        return _dec(a).compare_signal(b, self)

    def compare_total(self, a, b):
        return _dec(a).compare_total(b)

    def max(self, a, b):
        return _dec(a).max(b, self)

    def min(self, a, b):
        return _dec(a).min(b, self)

    def max_mag(self, a, b):
        return _dec(a).max_mag(b, self)

    def min_mag(self, a, b):
        return _dec(a).min_mag(b, self)

    def quantize(self, a, b):
        return _dec(a).quantize(b, None, self)

    def normalize(self, a):
        return _dec(a).normalize(self)

    def scaleb(self, a, b):
        return _dec(a).scaleb(b, self)

    def shift(self, a, b):
        return _dec(a).shift(b, self)

    def rotate(self, a, b):
        return _dec(a).rotate(b, self)

    def next_plus(self, a):
        return _dec(a).next_plus(self)

    def next_minus(self, a):
        return _dec(a).next_minus(self)

    def next_toward(self, a, b):
        return _dec(a).next_toward(b, self)

    def to_integral_exact(self, a):
        return _dec(a).to_integral_exact(None, self)

    def to_integral_value(self, a):
        return _dec(a).to_integral_value(None, self)

    def to_sci_string(self, a):
        return _dec(a)._text(False, self.capitals)

    def to_eng_string(self, a):
        return _dec(a)._text(True, self.capitals)

    def number_class(self, a):
        return _dec(a).number_class(self)

    def is_finite(self, a):
        return _dec(a).is_finite()

    def is_infinite(self, a):
        return _dec(a).is_infinite()

    def is_nan(self, a):
        return _dec(a).is_nan()

    def is_qnan(self, a):
        return _dec(a).is_qnan()

    def is_snan(self, a):
        return _dec(a).is_snan()

    def is_normal(self, a):
        return _dec(a).is_normal(self)

    def is_subnormal(self, a):
        return _dec(a).is_subnormal(self)

    def is_signed(self, a):
        return _dec(a).is_signed()

    def is_zero(self, a):
        return _dec(a).is_zero()

    def copy_abs(self, a):
        return _dec(a).copy_abs()

    def copy_negate(self, a):
        return _dec(a).copy_negate()

    def copy_sign(self, a, b):
        return _dec(a).copy_sign(b)

    def copy_decimal(self, a):
        return _dec(a)

    def same_quantum(self, a, b):
        return _dec(a).same_quantum(b)

    def radix(self):
        return Decimal(10)

    def canonical(self, a):
        return a


def _signal_dict(on):
    d = {}
    for s in _SIGNALS:
        d[s] = False
    for s in on:
        d[s] = True
    return d


_defaults = []


def _convert(x):
    """x as a Decimal for an operator, or None."""
    if isinstance(x, Decimal):
        return x
    if isinstance(x, int):
        n = int(x)
        return _raw(1 if n < 0 else 0, -n if n < 0 else n, 0)
    return None


def _dec(x):
    d = _convert(x)
    if d is None:
        raise TypeError("conversion from %s to Decimal is not supported" % type(x).__name__)
    return d


def _is_digits(s):
    if not s:
        return False
    for c in s:
        if c not in "0123456789":
            return False
    return True


def _parse(text):
    """(sign, coefficient, exponent, kind), or None."""
    s = text.strip().replace("_", "")
    if not s.isascii():
        s = "".join([str(int(c)) if c.isdecimal() else c for c in s])
    sign = 0
    if s[:1] == "-":
        sign = 1
        s = s[1:]
    elif s[:1] == "+":
        s = s[1:]
    low = s.lower()
    if low in ("inf", "infinity"):
        return sign, 0, 0, _INF
    kind = _FINITE
    if low[:3] == "nan":
        kind = _NAN
        low = low[3:]
    elif low[:4] == "snan":
        kind = _SNAN
        low = low[4:]
    if kind != _FINITE:
        if low and not _is_digits(low):
            return None
        return sign, int(low) if low else 0, 0, kind
    exp = 0
    at = low.find("e")
    if at >= 0:
        e = low[at + 1:]
        low = low[:at]
        neg = e[:1] == "-"
        if e[:1] in ("+", "-") and e:
            e = e[1:]
        if not _is_digits(e):
            return None
        exp = -int(e) if neg else int(e)
    at = low.find(".")
    if at >= 0:
        frac = low[at + 1:]
        low = low[:at] + frac
        exp -= len(frac)
    if not _is_digits(low):
        return None
    return sign, int(low), exp, _FINITE


class Decimal(numbers.Number):
    def __init__(self, value=None, context=None):
        self._sign = 0
        self._int = 0
        self._exp = 0
        self._kind = _FINITE
        if value is None:
            return
        if isinstance(value, Decimal):
            self._sign = value._sign
            self._int = value._int
            self._exp = value._exp
            self._kind = value._kind
        elif isinstance(value, int):
            n = int(value)
            if n < 0:
                self._sign = 1
                n = -n
            self._int = n
        elif isinstance(value, str):
            p = _parse(value)
            if p is None:
                (context or getcontext())._invalid(ConversionSyntax)
                self._kind = _NAN
            else:
                self._sign, self._int, self._exp, self._kind = p
        elif isinstance(value, float):
            (context or getcontext())._float_used(True)
            d = Decimal.from_float(value)
            self._sign = d._sign
            self._int = d._int
            self._exp = d._exp
            self._kind = d._kind
        elif isinstance(value, (list, tuple, DecimalTuple)):
            self._from_tuple(tuple(value))
        else:
            raise TypeError("conversion from %s to Decimal is not supported" % type(value).__name__)

    def _from_tuple(self, t):
        if len(t) != 3:
            raise ValueError("argument must be a sequence of length 3")
        sign, digits, exp = t
        if sign not in (0, 1):
            raise ValueError("sign must be an integer with the value 0 or 1")
        self._sign = int(sign)
        if exp == "F":
            self._kind = _INF
            return
        n = 0
        for d in digits:
            if not isinstance(d, int) or d < 0 or d > 9:
                raise ValueError("coefficient must be a tuple of digits")
            n = n * 10 + d
        self._int = n
        if exp == "n":
            self._kind = _NAN
        elif exp == "N":
            self._kind = _SNAN
        elif isinstance(exp, int):
            self._exp = int(exp)
        else:
            raise ValueError("string argument in the third position must be 'F', 'n' or 'N'")

    @classmethod
    def from_float(cls, f):
        if isinstance(f, int):
            return Decimal(int(f))
        if not isinstance(f, float):
            raise TypeError("argument must be int or float")
        sign = 1 if math.copysign(1.0, f) < 0 else 0
        if math.isinf(f):
            return _raw(sign, 0, 0, _INF)
        if math.isnan(f):
            return _raw(sign, 0, 0, _NAN)
        n, d = abs(f).as_integer_ratio()
        k = d.bit_length() - 1
        return _raw(sign, n * 5 ** k, -k)

    # -- text --

    def _text(self, eng, capitals):
        sign = "-" if self._sign else ""
        if self._kind == _INF:
            return sign + "Infinity"
        if self._kind != _FINITE:
            return sign + ("NaN" if self._kind == _NAN else "sNaN") + (str(self._int) if self._int else "")
        digits = str(self._int)
        n = len(digits)
        left = self._exp + n
        if self._exp <= 0 and left > -6:
            dot = left
        elif not eng:
            dot = 1
        elif self._int == 0:
            dot = (left + 1) % 3 - 1
        else:
            dot = (left - 1) % 3 + 1
        if dot <= 0:
            whole = "0"
            frac = "." + "0" * -dot + digits
        elif dot >= n:
            whole = digits + "0" * (dot - n)
            frac = ""
        else:
            whole = digits[:dot]
            frac = "." + digits[dot:]
        e = ""
        if left != dot:
            e = ("E" if capitals else "e") + "%+d" % (left - dot)
        return sign + whole + frac + e

    def __str__(self):
        return self._text(False, getcontext().capitals)

    def __repr__(self):
        return "Decimal('" + self._text(False, getcontext().capitals) + "')"

    def to_eng_string(self, context=None):
        return self._text(True, (context or getcontext()).capitals)

    def as_tuple(self):
        if self._kind == _INF:
            return DecimalTuple(self._sign, (0,), "F")
        if self._kind != _FINITE:
            digits = tuple([int(c) for c in str(self._int)]) if self._int else ()
            return DecimalTuple(self._sign, digits, "n" if self._kind == _NAN else "N")
        return DecimalTuple(self._sign, tuple([int(c) for c in str(self._int)]), self._exp)

    def as_integer_ratio(self):
        if self._kind == _INF:
            raise OverflowError("cannot convert Infinity to integer ratio")
        if self._kind != _FINITE:
            raise ValueError("cannot convert NaN to integer ratio")
        n = -self._int if self._sign else self._int
        if self._exp >= 0:
            return n * 10 ** self._exp, 1
        d = 10 ** -self._exp
        g = math.gcd(n, d)
        return n // g, d // g

    # -- what kind of number --

    def is_nan(self):
        return self._kind >= _NAN

    def is_qnan(self):
        return self._kind == _NAN

    def is_snan(self):
        return self._kind == _SNAN

    def is_infinite(self):
        return self._kind == _INF

    def is_finite(self):
        return self._kind == _FINITE

    def is_zero(self):
        return self._kind == _FINITE and self._int == 0

    def is_signed(self):
        return self._sign == 1

    def is_canonical(self):
        return True

    def is_normal(self, context=None):
        c = context or getcontext()
        return self._kind == _FINITE and self._int != 0 and self.adjusted() >= c.Emin

    def is_subnormal(self, context=None):
        c = context or getcontext()
        return self._kind == _FINITE and self._int != 0 and self.adjusted() < c.Emin

    def number_class(self, context=None):
        if self._kind == _SNAN:
            return "sNaN"
        if self._kind == _NAN:
            return "NaN"
        sign = "-" if self._sign else "+"
        if self._kind == _INF:
            return sign + "Infinity"
        if self._int == 0:
            return sign + "Zero"
        return sign + ("Subnormal" if self.is_subnormal(context) else "Normal")

    def adjusted(self):
        if self._kind != _FINITE:
            return 0
        return self._exp + _ndigits(self._int) - 1

    def canonical(self):
        return self

    def conjugate(self):
        return self

    @property
    def real(self):
        return self

    @property
    def imag(self):
        return Decimal(0)

    def radix(self):
        return Decimal(10)

    def copy_abs(self):
        return _raw(0, self._int, self._exp, self._kind)

    def copy_negate(self):
        return _raw(1 - self._sign, self._int, self._exp, self._kind)

    def copy_sign(self, other, context=None):
        return _raw(_dec(other)._sign, self._int, self._exp, self._kind)

    def __copy__(self):
        return self

    def __deepcopy__(self, memo):
        return self

    # -- rounding to the context --

    def _fix_nan(self, c):
        n = self._int
        limit = c.prec - c.clamp
        if n and _ndigits(n) > limit:
            n = n % 10 ** limit
        return _raw(self._sign, n, 0, self._kind)

    def _fix(self, c):
        if self._kind != _FINITE:
            return self._fix_nan(c) if self._kind >= _NAN else self
        etiny = c.Emin - c.prec + 1
        etop = c.Emax - c.prec + 1
        coeff = self._int
        exp = self._exp
        if coeff == 0:
            top = etop if c.clamp else c.Emax
            e = min(max(exp, etiny), top)
            if e == exp:
                return self
            c._signal(Clamped)
            return _raw(self._sign, 0, e)
        n = _ndigits(coeff)
        low = n + exp - c.prec
        if low > etop:
            return self._overflow(c)
        subnormal = low < etiny
        if subnormal:
            low = etiny
        if exp < low:
            lost = False
            if low > exp + n + 1:
                coeff, lost = _round_div(self._sign, 1, 2, c.rounding)
            else:
                coeff, lost = _round_div(self._sign, coeff, low - exp, c.rounding)
            if _ndigits(coeff) > c.prec:
                coeff //= 10
                low += 1
            if low > etop:
                return self._overflow(c)
            result = _raw(self._sign, coeff, low)
            if lost and subnormal:
                c._signal(Underflow)
            if subnormal:
                c._signal(Subnormal)
            if lost:
                c._signal(Inexact)
            c._signal(Rounded)
            if coeff == 0:
                c._signal(Clamped)
            return result
        if subnormal:
            c._signal(Subnormal)
        if c.clamp and exp > etop:
            c._signal(Clamped)
            return _raw(self._sign, coeff * 10 ** (exp - etop), etop)
        return self

    def _overflow(self, c):
        r = c.rounding
        if (r in (ROUND_HALF_UP, ROUND_HALF_EVEN, ROUND_HALF_DOWN, ROUND_UP)
                or (r == ROUND_CEILING and self._sign == 0) or (r == ROUND_FLOOR and self._sign == 1)):
            result = _raw(self._sign, 0, 0, _INF)
        else:
            result = _raw(self._sign, 10 ** c.prec - 1, c.Emax - c.prec + 1)
        c._signal(Overflow)
        c._signal(Inexact)
        c._signal(Rounded)
        return result

    def _nans(self, other, c):
        """The NaN an operation on self and other answers; None if neither is one."""
        if self._kind < _NAN and (other is None or other._kind < _NAN):
            return None
        if self._kind == _SNAN:
            d = self
        elif other is not None and other._kind == _SNAN:
            d = other
        elif self._kind == _NAN:
            return self._fix_nan(c)
        else:
            return other._fix_nan(c)
        c._signal(InvalidOperation)
        return _raw(d._sign, d._int, 0, _NAN)._fix_nan(c)

    # -- comparing --

    def _cmp(self, other):
        """-1, 0 or 1; neither is a NaN."""
        if self._kind == _INF or other._kind == _INF:
            a = (-1 if self._sign else 1) if self._kind == _INF else 0
            b = (-1 if other._sign else 1) if other._kind == _INF else 0
            return (a > b) - (a < b)
        if self._int == 0 or other._int == 0:
            a = 0 if self._int == 0 else (-1 if self._sign else 1)
            b = 0 if other._int == 0 else (-1 if other._sign else 1)
            return (a > b) - (a < b)
        if self._sign != other._sign:
            return -1 if self._sign else 1
        flip = -1 if self._sign else 1
        a = self.adjusted()
        b = other.adjusted()
        if a != b:
            return flip if a > b else -flip
        x = self._int
        y = other._int
        if self._exp > other._exp:
            x *= 10 ** (self._exp - other._exp)
        else:
            y *= 10 ** (other._exp - self._exp)
        return flip * ((x > y) - (x < y))

    def _other(self, other, equality):
        """other as a Decimal for a comparison; None if it cannot be."""
        d = _convert(other)
        if d is None and isinstance(other, float):
            getcontext()._float_used(False if equality else True)
            return Decimal.from_float(other)
        if d is None and hasattr(other, "numerator") and hasattr(other, "denominator"):
            # a Fraction: compare self * denominator with the numerator
            return other
        return d

    def _rich(self, other, equality):
        """The order of self and other, None for unordered."""
        c = getcontext()
        if not isinstance(other, Decimal):                       # a Fraction
            if self._kind != _FINITE:
                other = Decimal(0)
            else:
                left = _raw(self._sign, self._int * other.denominator, self._exp)
                return left._cmp(Decimal(other.numerator))
        if self._kind >= _NAN or other._kind >= _NAN:
            if not equality or self._kind == _SNAN or other._kind == _SNAN:
                c._signal(InvalidOperation)
            return None
        return self._cmp(other)

    def __eq__(self, other):
        d = self._other(other, True)
        if d is None:
            return NotImplemented
        r = self._rich(d, True)
        return r is not None and r == 0

    def __ne__(self, other):
        d = self._other(other, True)
        if d is None:
            return NotImplemented
        r = self._rich(d, True)
        return r is None or r != 0

    def __lt__(self, other):
        d = self._other(other, False)
        if d is None:
            return NotImplemented
        r = self._rich(d, False)
        return r is not None and r < 0

    def __le__(self, other):
        d = self._other(other, False)
        if d is None:
            return NotImplemented
        r = self._rich(d, False)
        return r is not None and r <= 0

    def __gt__(self, other):
        d = self._other(other, False)
        if d is None:
            return NotImplemented
        r = self._rich(d, False)
        return r is not None and r > 0

    def __ge__(self, other):
        d = self._other(other, False)
        if d is None:
            return NotImplemented
        r = self._rich(d, False)
        return r is not None and r >= 0

    def __hash__(self):
        if self._kind == _SNAN:
            raise TypeError("Cannot hash a signaling NaN value.")
        if self._kind == _NAN:
            return id(self)
        if self._kind == _INF:
            return -314159 if self._sign else 314159
        p = 2 ** 61 - 1
        if self._exp >= 0:
            h = self._int * pow(10, self._exp, p) % p
        else:
            h = self._int * pow(pow(10, p - 2, p), -self._exp, p) % p
        if self._sign:
            h = -h
        return -2 if h == -1 else h

    def compare(self, other, context=None):
        c = context or getcontext()
        other = _dec(other)
        n = self._nans(other, c)
        return n if n is not None else Decimal(self._cmp(other))

    def compare_signal(self, other, context=None):
        c = context or getcontext()
        other = _dec(other)
        if self._kind >= _NAN or other._kind >= _NAN:
            if self._kind != _SNAN and other._kind != _SNAN:
                c._signal(InvalidOperation)
        return self.compare(other, c)

    def compare_total(self, other, context=None):
        other = _dec(other)
        if self._sign != other._sign:
            return Decimal(-1 if self._sign else 1)
        flip = -1 if self._sign else 1
        # NaN above sNaN above every number
        a = {_FINITE: 0, _INF: 0, _SNAN: 1, _NAN: 2}[self._kind]
        b = {_FINITE: 0, _INF: 0, _SNAN: 1, _NAN: 2}[other._kind]
        if a != b:
            return Decimal(flip if a > b else -flip)
        if a:
            r = (self._int > other._int) - (self._int < other._int)
        else:
            r = flip * self._cmp(other)
            if r == 0:
                r = (self._exp > other._exp) - (self._exp < other._exp)
        return Decimal(flip * r)

    def compare_total_mag(self, other, context=None):
        return self.copy_abs().compare_total(_dec(other).copy_abs())

    def same_quantum(self, other, context=None):
        other = _dec(other)
        if self._kind != _FINITE or other._kind != _FINITE:
            return ((self._kind >= _NAN and other._kind >= _NAN)
                    or (self._kind == _INF and other._kind == _INF))
        return self._exp == other._exp

    def _pick(self, other, context, sign, mag):
        c = context or getcontext()
        other = _dec(other)
        if self._kind >= _NAN or other._kind >= _NAN:
            # a number is preferred to one quiet NaN
            if self._kind == _NAN and other._kind < _NAN:
                return other._fix(c)
            if other._kind == _NAN and self._kind < _NAN:
                return self._fix(c)
            return self._nans(other, c)
        r = self.copy_abs()._cmp(other.copy_abs()) if mag else self._cmp(other)
        if r == 0:
            r = int(self.compare_total(other))
        return (self if r * sign >= 0 else other)._fix(c)

    def max(self, other, context=None):
        return self._pick(other, context, 1, False)

    def min(self, other, context=None):
        return self._pick(other, context, -1, False)

    def max_mag(self, other, context=None):
        return self._pick(other, context, 1, True)

    def min_mag(self, other, context=None):
        return self._pick(other, context, -1, True)

    # -- arithmetic --

    def __bool__(self):
        return self._kind != _FINITE or self._int != 0

    def __neg__(self, context=None):
        c = context or getcontext()
        n = self._nans(None, c)
        if n is not None:
            return n
        if self._kind == _FINITE and self._int == 0 and c.rounding != ROUND_FLOOR:
            return self.copy_abs()._fix(c)
        return self.copy_negate()._fix(c)

    def __pos__(self, context=None):
        c = context or getcontext()
        n = self._nans(None, c)
        if n is not None:
            return n
        if self._kind == _FINITE and self._int == 0 and c.rounding != ROUND_FLOOR:
            return self.copy_abs()._fix(c)
        return self._fix(c)

    def __abs__(self, context=None):
        c = context or getcontext()
        n = self._nans(None, c)
        if n is not None:
            return n
        return self.copy_abs()._fix(c)

    def _add(self, other, c, negate=0):
        n = self._nans(other, c)
        if n is not None:
            return n
        osign = other._sign ^ negate
        if self._kind == _INF:
            if other._kind == _INF and self._sign != osign:
                return c._invalid()
            return self
        if other._kind == _INF:
            return _raw(osign, 0, 0, _INF)
        exp = min(self._exp, other._exp)
        if self._int == 0 and other._int == 0:
            sign = min(self._sign, osign)
            if self._sign != osign and c.rounding == ROUND_FLOOR:
                sign = 1
            return _raw(sign, 0, exp)._fix(c)
        if self._int == 0 or other._int == 0:
            # a zero only asks for its exponent, as far as the digits go
            d = _raw(osign, other._int, other._exp) if self._int == 0 else self
            e = max(exp, d._exp - c.prec - 1)
            if d._exp > e:
                d = _raw(d._sign, d._int * 10 ** (d._exp - e), e)
            return d._fix(c)
        a = self._int
        b = other._int
        ea = self._exp
        eb = other._exp
        if ea != eb:
            # of a number far below the last digit only the sign matters
            if ea > eb:
                big, ebig, small, esmall = a, ea, b, eb
            else:
                big, ebig, small, esmall = b, eb, a, ea
            nb = _ndigits(big)
            ns = _ndigits(small)
            floor = ebig + min(-1, nb - c.prec - 2)
            if ns + esmall - 1 < floor:
                small = 1
                esmall = floor
            big *= 10 ** (ebig - esmall)
            exp = esmall
            if ea > eb:
                a, b = big, small
            else:
                a, b = small, big
        if self._sign:
            a = -a
        if osign:
            b = -b
        t = a + b
        if t == 0:
            return _raw(1 if c.rounding == ROUND_FLOOR else 0, 0, exp)._fix(c)
        return _raw(1 if t < 0 else 0, -t if t < 0 else t, exp)._fix(c)

    def _mul(self, other, c):
        n = self._nans(other, c)
        if n is not None:
            return n
        sign = self._sign ^ other._sign
        if self._kind == _INF or other._kind == _INF:
            if self.is_zero() or other.is_zero():
                return c._invalid()
            return _raw(sign, 0, 0, _INF)
        return _raw(sign, self._int * other._int, self._exp + other._exp)._fix(c)

    def _div(self, other, c):
        n = self._nans(other, c)
        if n is not None:
            return n
        sign = self._sign ^ other._sign
        if self._kind == _INF:
            if other._kind == _INF:
                return c._invalid()
            return _raw(sign, 0, 0, _INF)
        if other._kind == _INF:
            c._signal(Clamped)
            return _raw(sign, 0, c.Etiny())
        if other._int == 0:
            if self._int == 0:
                return c._invalid(DivisionUndefined)
            c._signal(DivisionByZero)
            return _raw(sign, 0, 0, _INF)
        exp = self._exp - other._exp
        if self._int == 0:
            return _raw(sign, 0, exp)._fix(c)
        shift = _ndigits(other._int) - _ndigits(self._int) + c.prec + 1
        ideal = exp
        exp -= shift
        if shift >= 0:
            q, r = divmod(self._int * 10 ** shift, other._int)
        else:
            q, r = divmod(self._int, other._int * 10 ** -shift)
        if r:
            if q % 5 == 0:
                q += 1                      # so that rounding sees there was more
        else:
            while exp < ideal and q % 10 == 0:
                q //= 10
                exp += 1
        return _raw(sign, q, exp)._fix(c)

    def _padded(self, exp, c):
        """self with zeros down to exp, as far as the digits go."""
        e = max(exp, self.adjusted() - c.prec - 1)
        if e >= self._exp:
            return self._fix(c)
        return _raw(self._sign, self._int * 10 ** (self._exp - e), e)._fix(c)

    def _divmod(self, other, c, op):
        n = self._nans(other, c)
        if n is not None:
            return n, n
        sign = self._sign ^ other._sign
        if self._kind == _INF:
            if other._kind == _INF or op != "//":
                n = c._invalid()
                return (n, n) if other._kind == _INF or op == "%" else (_raw(sign, 0, 0, _INF), n)
            return _raw(sign, 0, 0, _INF), _nan()
        if other._kind == _FINITE and other._int == 0:
            if self._int == 0:
                n = c._invalid(DivisionUndefined)
                return n, n
            if op == "%":
                n = c._invalid()
                return n, n
            c._signal(DivisionByZero)
            q = _raw(sign, 0, 0, _INF)
            return q, (c._invalid() if op == "divmod" else _nan())
        if other._kind == _INF:
            return _raw(sign, 0, 0), (self if op == "//" else self._fix(c))
        exp = min(self._exp, other._exp)
        if self._int == 0:
            return (_raw(sign, 0, 0) if op == "%" else _raw(sign, 0, 0)._fix(c)), (self if op == "//" else _raw(self._sign, 0, exp)._fix(c))
        apart = self.adjusted() - other.adjusted()
        if apart <= -2:
            return (_raw(sign, 0, 0) if op == "%" else _raw(sign, 0, 0)._fix(c)), (self if op == "//" else self._padded(exp, c))
        if apart <= c.prec:
            a = self._int * 10 ** (self._exp - exp)
            b = other._int * 10 ** (other._exp - exp)
            q, r = divmod(a, b)
            if q < 10 ** c.prec:
                return (_raw(sign, q, 0) if op == "%" else _raw(sign, q, 0)._fix(c)), (self if op == "//" else _raw(self._sign, r, exp)._fix(c))
        n = c._invalid(DivisionImpossible)
        return n, n

    def __add__(self, other):
        d = _convert(other)
        return NotImplemented if d is None else self._add(d, getcontext())

    def __radd__(self, other):
        d = _convert(other)
        return NotImplemented if d is None else d._add(self, getcontext())

    def __sub__(self, other):
        d = _convert(other)
        return NotImplemented if d is None else self._add(d, getcontext(), 1)

    def __rsub__(self, other):
        d = _convert(other)
        return NotImplemented if d is None else d._add(self, getcontext(), 1)

    def __mul__(self, other):
        d = _convert(other)
        return NotImplemented if d is None else self._mul(d, getcontext())

    def __rmul__(self, other):
        d = _convert(other)
        return NotImplemented if d is None else d._mul(self, getcontext())

    def __truediv__(self, other):
        d = _convert(other)
        return NotImplemented if d is None else self._div(d, getcontext())

    def __rtruediv__(self, other):
        d = _convert(other)
        return NotImplemented if d is None else d._div(self, getcontext())

    def __floordiv__(self, other):
        d = _convert(other)
        return NotImplemented if d is None else self._divmod(d, getcontext(), "//")[0]

    def __rfloordiv__(self, other):
        d = _convert(other)
        return NotImplemented if d is None else d._divmod(self, getcontext(), "//")[0]

    def __mod__(self, other):
        d = _convert(other)
        return NotImplemented if d is None else self._divmod(d, getcontext(), "%")[1]

    def __rmod__(self, other):
        d = _convert(other)
        return NotImplemented if d is None else d._divmod(self, getcontext(), "%")[1]

    def __divmod__(self, other):
        d = _convert(other)
        return NotImplemented if d is None else self._divmod(d, getcontext(), "divmod")

    def __rdivmod__(self, other):
        d = _convert(other)
        return NotImplemented if d is None else d._divmod(self, getcontext(), "divmod")

    def remainder_near(self, other, context=None):
        c = context or getcontext()
        other = _dec(other)
        n = self._nans(other, c)
        if n is not None:
            return n
        if self._kind == _INF:
            return c._invalid()
        if other._kind == _INF:
            return self._fix(c)
        if other._int == 0:
            return c._invalid(DivisionUndefined if self._int == 0 else None)
        exp = min(self._exp, other._exp)
        if self._int == 0:
            return _raw(self._sign, 0, exp)._fix(c)
        apart = self.adjusted() - other.adjusted()
        if apart >= c.prec + 1:
            return c._invalid(DivisionImpossible)
        if apart <= -2:
            return self._padded(exp, c)
        a = self._int * 10 ** (self._exp - exp)
        b = other._int * 10 ** (other._exp - exp)
        q, r = divmod(a, b)
        if r * 2 + (q % 2) > b:
            r -= b
            q += 1
        if q >= 10 ** c.prec:
            return c._invalid(DivisionImpossible)
        sign = self._sign
        if r < 0:
            sign = 1 - sign
            r = -r
        return _raw(sign, r, exp)._fix(c)

    def fma(self, other, third, context=None):
        c = context or getcontext()
        other = _dec(other)
        third = _dec(third)
        if self._kind == _SNAN or other._kind == _SNAN or self._kind == _NAN or other._kind == _NAN:
            p = self._nans(other, c)
            return p
        elif self._kind == _INF or other._kind == _INF:
            if self.is_zero() or other.is_zero():
                return c._invalid()
            p = _raw(self._sign ^ other._sign, 0, 0, _INF)
        else:
            p = _raw(self._sign ^ other._sign, self._int * other._int, self._exp + other._exp)
        return p._add(third, c)

    # -- to other numbers --

    def __int__(self):
        if self._kind == _INF:
            raise OverflowError("cannot convert Infinity to integer")
        if self._kind != _FINITE:
            raise ValueError("cannot convert NaN to integer")
        n = self._int * 10 ** self._exp if self._exp >= 0 else self._int // 10 ** -self._exp
        return -n if self._sign else n

    def __trunc__(self):
        return self.__int__()

    def __float__(self):
        if self._kind == _SNAN:
            raise ValueError("cannot convert signaling NaN to float")
        if self._kind == _NAN:
            return -float("nan") if self._sign else float("nan")
        return float(self._text(False, 1))

    def _to_int(self, rounding):
        if self._kind == _INF:
            raise OverflowError("cannot convert Infinity to integer")
        if self._kind != _FINITE:
            raise ValueError("cannot convert NaN to integer")
        if self._exp >= 0:
            n = self._int * 10 ** self._exp
        else:
            n, lost = _round_div(self._sign, self._int, -self._exp, rounding)
        return -n if self._sign else n

    def __floor__(self):
        return self._to_int(ROUND_FLOOR)

    def __ceil__(self):
        return self._to_int(ROUND_CEILING)

    def __round__(self, n=None):
        if n is None:
            return self._to_int(ROUND_HALF_EVEN)
        if not isinstance(n, int):
            raise TypeError("optional arg must be an integer")
        return self.quantize(_raw(0, 1, -n))

    # -- the exponent --

    def _rescale(self, exp, rounding):
        if self._int == 0:
            return _raw(self._sign, 0, exp), False
        if self._exp >= exp:
            return _raw(self._sign, self._int * 10 ** (self._exp - exp), exp), False
        if _ndigits(self._int) + self._exp < exp:
            n, lost = _round_div(self._sign, 1, 2, rounding)
        else:
            n, lost = _round_div(self._sign, self._int, exp - self._exp, rounding)
        return _raw(self._sign, n, exp), lost

    def quantize(self, exp, rounding=None, context=None):
        c = context or getcontext()
        exp = _dec(exp)
        if rounding is None:
            rounding = c.rounding
        elif rounding not in _ROUNDINGS:
            raise TypeError("valid values for rounding are:\n  [ROUND_CEILING, ROUND_FLOOR, ROUND_UP, "
                            "ROUND_DOWN,\n   ROUND_HALF_UP, ROUND_HALF_DOWN, ROUND_HALF_EVEN,\n   ROUND_05UP]")
        n = self._nans(exp, c)
        if n is not None:
            return n
        if self._kind == _INF or exp._kind == _INF:
            if self._kind == exp._kind:
                return self
            return c._invalid()
        e = exp._exp
        if e < c.Etiny() or e > c.Emax:
            return c._invalid()
        if self._int == 0:
            return _raw(self._sign, 0, e)._fix(c)
        if self.adjusted() > c.Emax or self.adjusted() - e + 1 > c.prec:
            return c._invalid()
        r, lost = self._rescale(e, rounding)
        if r.adjusted() > c.Emax or _ndigits(r._int) > c.prec:
            return c._invalid()
        if r._int and r.adjusted() < c.Emin:
            c._signal(Subnormal)
        if r._exp > self._exp:
            if lost:
                c._signal(Inexact)
            c._signal(Rounded)
        return r._fix(c)

    def normalize(self, context=None):
        c = context or getcontext()
        n = self._nans(None, c)
        if n is not None:
            return n
        d = self._fix(c)
        if d._kind != _FINITE:
            return d
        if d._int == 0:
            return _raw(d._sign, 0, 0)
        top = c.Etop() if c.clamp else c.Emax
        coeff = d._int
        exp = d._exp
        while coeff % 10 == 0 and exp < top:
            coeff //= 10
            exp += 1
        return _raw(d._sign, coeff, exp)

    def to_integral_value(self, rounding=None, context=None):
        c = context or getcontext()
        n = self._nans(None, c)
        if n is not None:
            return n
        if self._kind == _INF or self._exp >= 0:
            return self
        return self._rescale(0, rounding or c.rounding)[0]

    def to_integral(self, rounding=None, context=None):
        return self.to_integral_value(rounding, context)

    def to_integral_exact(self, rounding=None, context=None):
        c = context or getcontext()
        n = self._nans(None, c)
        if n is not None:
            return n
        if self._kind == _INF or self._exp >= 0:
            return self
        if self._int == 0:
            return _raw(self._sign, 0, 0)
        r, lost = self._rescale(0, rounding or c.rounding)
        if lost:
            c._signal(Inexact)
        c._signal(Rounded)
        return r

    def scaleb(self, other, context=None):
        c = context or getcontext()
        other = _dec(other)
        n = self._nans(other, c)
        if n is not None:
            return n
        if other._kind != _FINITE or other._exp != 0 or other._int > 2 * (c.Emax + c.prec):
            return c._invalid()
        if self._kind == _INF:
            return self
        return _raw(self._sign, self._int, self._exp + int(other))._fix(c)

    def logb(self, context=None):
        c = context or getcontext()
        n = self._nans(None, c)
        if n is not None:
            return n
        if self._kind == _INF:
            return _raw(0, 0, 0, _INF)
        if self._int == 0:
            c._signal(DivisionByZero)
            return _raw(1, 0, 0, _INF)
        return Decimal(self.adjusted())._fix(c)

    def _move(self, other, context, rotate):
        c = context or getcontext()
        other = _dec(other)
        n = self._nans(other, c)
        if n is not None:
            return n
        if other._kind != _FINITE or other._exp != 0 or other._int > c.prec:
            return c._invalid()
        if self._kind == _INF:
            return self
        k = int(other)
        full = 10 ** c.prec
        n = self._int % full
        if not rotate:
            n = n * 10 ** k % full if k >= 0 else n // 10 ** -k
        else:
            k %= c.prec
            high, low = divmod(n, 10 ** (c.prec - k))
            n = low * 10 ** k + high
        return _raw(self._sign, n, self._exp)

    def shift(self, other, context=None):
        return self._move(other, context, False)

    def rotate(self, other, context=None):
        return self._move(other, context, True)

    def next_minus(self, context=None):
        c = context or getcontext()
        n = self._nans(None, c)
        if n is not None:
            return n
        return self._next(c, ROUND_FLOOR)

    def next_plus(self, context=None):
        c = context or getcontext()
        n = self._nans(None, c)
        if n is not None:
            return n
        return self._next(c, ROUND_CEILING)

    def _next(self, c, rounding):
        down = rounding == ROUND_FLOOR
        if self._kind == _INF:
            if (self._sign == 1) == down:
                return self
            return _raw(self._sign, 10 ** c.prec - 1, c.Etop())
        q = c.copy()
        q.clear_traps()
        q.rounding = rounding
        r = self._fix(q)
        if r._kind != _FINITE or r._cmp(self) != 0:
            return r
        return self._add(_raw(1 if down else 0, 1, c.Etiny() - 1), q)

    def next_toward(self, other, context=None):
        c = context or getcontext()
        other = _dec(other)
        n = self._nans(other, c)
        if n is not None:
            return n
        order = self._cmp(other)
        if order == 0:
            return self.copy_sign(other)
        r = self._next(c, ROUND_CEILING if order < 0 else ROUND_FLOOR)
        if r._kind == _INF:
            c._signal(Overflow)
            c._signal(Inexact)
            c._signal(Rounded)
        elif r.adjusted() < c.Emin:
            c._signal(Underflow)
            c._signal(Subnormal)
            c._signal(Inexact)
            c._signal(Rounded)
            if r._int == 0:
                c._signal(Clamped)
        return r

    # -- roots, powers, logarithms --

    def sqrt(self, context=None):
        c = context or getcontext()
        n = self._nans(None, c)
        if n is not None:
            return n
        if self._kind == _INF and self._sign == 0:
            return self
        if self._kind == _FINITE and self._int == 0:
            return _raw(self._sign, 0, self._exp // 2)._fix(c)
        if self._sign:
            return c._invalid()
        prec = c.prec + 1
        ideal = self._exp // 2
        coeff = self._int
        e = self._exp
        if e % 2:
            coeff *= 10
            e -= 1
        size = (_ndigits(coeff) + 1) // 2
        shift = prec - size
        exact = True
        if shift >= 0:
            coeff *= 100 ** shift
        else:
            coeff, r = divmod(coeff, 100 ** -shift)
            exact = r == 0
        exp = e // 2 - shift
        root = math.isqrt(coeff)
        exact = exact and root * root == coeff
        if exact:
            while exp < ideal and root % 10 == 0:
                root //= 10
                exp += 1
            if exp > ideal and shift < 0:
                root *= 10 ** (exp - ideal)
                exp = ideal
        elif root % 5 == 0:
            root += 1
        return _raw(0, root, exp)._half_even(c)

    def _half_even(self, c):
        """_fix with ROUND_HALF_EVEN, which the functions use whatever the context says."""
        keep = c.rounding
        c.rounding = ROUND_HALF_EVEN
        try:
            return self._fix(c)
        finally:
            c.rounding = keep

    def _inexact(self, coeff, exp, sign, c, own=False):
        """A result known to be inexact, with digits enough: rounded, and seen as such."""
        if _ndigits(coeff) <= c.prec:
            k = c.prec + 1 - _ndigits(coeff)
            coeff *= 10 ** k
            exp -= k
        if coeff % 5 == 0:
            coeff += 1
        return _raw(sign, coeff, exp)._fix(c) if own else _raw(sign, coeff, exp)._half_even(c)

    def exp(self, context=None):
        c = context or getcontext()
        n = self._nans(None, c)
        if n is not None:
            return n
        if self._kind == _INF:
            return Decimal(0) if self._sign else self
        if self._int == 0:
            return Decimal(1)
        p = c.prec
        adj = self.adjusted()
        if adj > len(str((1 - c.Etiny() if self._sign else c.Emax + 1) * 3)) + 1:
            return (_raw(0, 1, c.Emax + 1) if self._sign == 0 else _raw(0, 1, c.Etiny() - 1))._half_even(c)
        if adj < -p - 1:
            # 1 and a little, or 1 less a little
            if self._sign:
                return _raw(0, 10 ** (p + 1) - 1, -p - 1)._half_even(c)
            return _raw(0, 10 ** (p + 1) + 1, -p - 1)._half_even(c)
        more = 6
        while True:
            coeff, exp = _exp(self, p + more)
            if _settled(coeff, p):
                return self._inexact(coeff, exp, 0, c)
            more += p // 2 + 6

    def ln(self, context=None):
        return self._log(context, False)

    def log10(self, context=None):
        return self._log(context, True)

    def _log(self, context, ten):
        c = context or getcontext()
        n = self._nans(None, c)
        if n is not None:
            return n
        if self._kind == _FINITE and self._int == 0:
            return _raw(1, 0, 0, _INF)
        if self._sign:
            return c._invalid()
        if self._kind == _INF:
            return self
        if ten:
            digits = str(self._int)
            if digits.rstrip("0") == "1":
                return Decimal(self._exp + len(digits) - 1)._half_even(c)
        elif self._cmp(Decimal(1)) == 0:
            return Decimal(0)
        p = c.prec
        more = 8
        while True:
            # as many digits again as the logarithm of a number near 1 loses
            work = p + more
            v = _ln(self._int, self._exp, work)
            if ten:
                v = v * 10 ** work // _ln(10, 0, work)
            sign = 1 if v < 0 else 0
            v = abs(v)
            if v >= 10 ** (p + 4) and _settled(v, p):
                return self._inexact(v, -work, sign, c)
            more += p // 2 + 8

    def __pow__(self, other, modulo=None, context=None):
        c = context or getcontext()
        o = _convert(other)
        if o is None:
            if context is not None:
                raise TypeError("conversion from %s to Decimal is not supported" % type(other).__name__)
            return NotImplemented
        if modulo is not None:
            return self._powmod(o, _dec(modulo), c)
        n = self._nans(o, c)
        if n is not None:
            return n
        if o._kind == _FINITE and o._int == 0:
            if self._kind == _FINITE and self._int == 0:
                return c._invalid()
            return Decimal(1)
        whole = o._kind == _FINITE and (o._exp >= 0 or o._int % 10 ** min(-o._exp, _ndigits(o._int) + 1) == 0)
        odd = False
        if whole:
            if o._exp == 0:
                odd = o._int % 2 == 1
            elif o._exp < 0:
                odd = (o._int // 10 ** -o._exp) % 2 == 1
        sign = 0
        base = self
        if self._sign:
            if whole:
                sign = 1 if odd else 0
            elif self._kind == _INF or self._int != 0:
                return c._invalid()
            base = self.copy_abs()
        if base._kind == _FINITE and base._int == 0:
            if o._sign == 0:
                return _raw(sign, 0, 0)
            return _raw(sign, 0, 0, _INF)
        if base._kind == _INF:
            if o._sign == 0:
                return _raw(sign, 0, 0, _INF)
            return _raw(sign, 0, 0)
        one = base._cmp(Decimal(1))
        if o._kind == _INF:
            if one == 0:
                c._signal(Inexact)
                c._signal(Rounded)
                return _raw(0, 10 ** (c.prec - 1), 1 - c.prec)
            if (one > 0) == (o._sign == 0):
                return _raw(0, 0, 0, _INF)
            return Decimal(0)
        if one == 0:
            if whole:
                e = 0
                if o._sign == 0 and base._exp < 0:
                    e = max(base._exp * min(int(o), c.prec), 1 - c.prec)
                    if base._exp * int(o) < 1 - c.prec:
                        c._signal(Rounded)
                elif o._sign == 1:
                    e = 0
                return _raw(sign, 10 ** -e, e)
            c._signal(Inexact)
            c._signal(Rounded)
            return _raw(sign, 10 ** (c.prec - 1), 1 - c.prec)
        r = base._power_exact(o, whole, c)
        if r is not None:
            r._sign = sign
            if whole:
                return r._fix(c)
            if _ndigits(r._int) <= c.prec:
                k = c.prec - _ndigits(r._int)
                r = _raw(0, r._int * 10 ** k, r._exp - k)
                c._signal(Inexact)
                c._signal(Rounded)
            return r._half_even(c)
        return base._power(o, sign, c)

    def _power_exact(self, o, whole, c):
        """self ** o when it has no more than prec digits; None if not."""
        coeff = self._int
        exp = self._exp
        while coeff % 10 == 0:
            coeff //= 10
            exp += 1
        if whole and o._exp <= 60:
            y = abs(int(o))
            if coeff == 1:
                e = exp * int(o)
                r = _raw(0, 1, e)
            elif o._sign == 0:
                if y > c.prec * 4 + 4:
                    return None
                r = _raw(0, coeff ** y, exp * y)
                if y <= c.prec and self._exp < exp:
                    full = _raw(0, self._int ** y, self._exp * y)
                    if _ndigits(full._int) <= c.prec:
                        return full
            else:
                # 1/coeff**y ends only when coeff has no other factors than 2 and 5
                rest = coeff
                twos = 0
                fives = 0
                while rest % 2 == 0:
                    rest //= 2
                    twos += 1
                while rest % 5 == 0:
                    rest //= 5
                    fives += 1
                if rest != 1 or y > c.prec * 4 + 4:
                    return None
                k = max(twos, fives) * y
                n = 10 ** k // coeff ** y
                r = _raw(0, n, -exp * y - k)
            if o._sign == 0 and self._exp * y < r._exp:
                # the ideal exponent, as far as there is room
                room = min(r._exp - self._exp * y, max(0, c.prec - _ndigits(r._int)))
                if room < r._exp - self._exp * y:
                    c._signal(Rounded)
                r = _raw(0, r._int * 10 ** room, r._exp - room)
            return r
        if whole:
            return None
        # y = n/d: exact when self is a perfect d-th power
        num, den = o.copy_abs().as_integer_ratio()
        if den > c.prec * 4 or num > c.prec * 4:
            return None
        if o._sign:
            return None if den > 64 else self._negative_root(num, den, c)
        while exp % den:
            exp -= 1
            coeff *= 10
        root = _iroot(coeff, den)
        if root ** den != coeff:
            return None
        n = root ** num
        return _raw(0, n, exp // den * num)

    def _negative_root(self, num, den, c):
        p, q = self.as_integer_ratio()
        a = _iroot(p, den)
        b = _iroot(q, den)
        if a ** den != p or b ** den != q:
            return None
        a = a ** num
        b = b ** num                          # the result is b / a
        rest = a
        k = 0
        while rest % 10 == 0:
            rest //= 10
            k += 1
        j = 0
        while rest % 2 == 0:
            rest //= 2
            b *= 5
            j += 1
        while rest % 5 == 0:
            rest //= 5
            b *= 2
            j += 1
        if rest != 1:
            return None
        e = -k - j
        while b % 10 == 0:
            b //= 10
            e += 1
        return _raw(0, b, e)

    def _power(self, o, sign, c):
        """The inexact rest: exp(o * ln(self))."""
        p = c.prec
        # far out of range: the logarithm says so in a few digits
        l10 = self.adjusted() + 1 if self.adjusted() >= 0 else -self.adjusted()
        rough = _ndigits(l10) + o.adjusted()
        if rough > len(str(c.Emax)) + 3 and self.adjusted() != 0 and self.adjusted() != -1:
            up = (self.adjusted() > 0) == (o._sign == 0)
            return (_raw(sign, 1, c.Emax + 1) if up else _raw(sign, 1, c.Etiny() - 1))._half_even(c)
        more = 8 + max(0, o.adjusted() + 1)
        while True:
            work = p + more + 6
            y = -o._int if o._sign else o._int
            v = _ln(self._int, self._exp, work) * y
            x = _raw(1 if v < 0 else 0, abs(v), o._exp - work)
            if x._int and x.adjusted() > len(str(c.Emax)) + 1:
                return (_raw(sign, 1, c.Emax + 1) if x._sign == 0
                        else _raw(sign, 1, c.Etiny() - 1))._half_even(c)
            if x._int == 0 or x.adjusted() < -p - 2:
                if more < 3 * p + 40:
                    more += p + 10
                    continue
                n = 10 ** (p + 1)
                return self._inexact(n - 1 if x._sign else n + 1, -p - 1, sign, c, True)
            coeff, exp = _exp(x, p + more)
            if _settled(coeff, p):
                return self._inexact(coeff, exp, sign, c, True)
            more += p // 2 + 6

    def _powmod(self, o, m, c):
        for d in (self, o, m):
            if d._kind >= _NAN:
                a = self._nans(o, c)
                return a if a is not None else m._nans(None, c)
        for d in (self, o, m):
            if d._kind == _INF or (d._exp < 0 and d._int % 10 ** -d._exp):
                return c._invalid()
        if o._sign or m._int == 0 or m.adjusted() >= c.prec or (self._int == 0 and o._int == 0):
            return c._invalid()
        r = pow(abs(int(self)), int(o), abs(int(m)))
        return _raw(self._sign if int(o) % 2 else 0, r, 0)

    def __rpow__(self, other, context=None):
        d = _convert(other)
        return NotImplemented if d is None else d.__pow__(self)

    # -- the digits as bits --

    def _bits(self, c):
        if self._kind != _FINITE or self._sign or self._exp:
            return None
        s = str(self._int)
        for ch in s:
            if ch not in "01":
                return None
        return s.rjust(c.prec, "0")[-c.prec:]

    def _logic(self, other, context, op):
        c = context or getcontext()
        a = self._bits(c)
        b = _dec(other)._bits(c)
        if a is None or b is None:
            return c._invalid()
        out = ""
        for i in range(len(a)):
            x = a[i] == "1"
            y = b[i] == "1"
            r = (x and y) if op == "and" else ((x or y) if op == "or" else x != y)
            out += "1" if r else "0"
        return _raw(0, int(out), 0)

    def logical_and(self, other, context=None):
        return self._logic(other, context, "and")

    def logical_or(self, other, context=None):
        return self._logic(other, context, "or")

    def logical_xor(self, other, context=None):
        return self._logic(other, context, "xor")

    def logical_invert(self, context=None):
        c = context or getcontext()
        return self._logic(_raw(0, int("1" * c.prec), 0), c, "xor")

    # -- format() --

    def __format__(self, spec):
        c = getcontext()
        f = _parse_spec(spec)
        if f is None:
            raise ValueError("invalid format string")
        fill, align, signs, no_neg_zero, alt, width, sep, prec, kind = f
        percent = kind == "%"
        if self._kind != _FINITE:
            body = self.copy_abs()._text(False, 1)
            if percent:
                body += "%"
            if fill == "0" and align == "=":
                fill = " "
                align = ">"
            return _pad("-" if self._sign else ("" if signs == "-" else signs), body, fill, align or ">", width)
        if kind == "":
            kind = "g" if prec is not None else ("G" if c.capitals else "g")
            plain = True
        else:
            plain = False
        d = self
        if percent:
            d = _raw(d._sign, d._int, d._exp + 2)
        rounding = c.rounding
        if prec is not None:
            if kind in "eE":
                if d._int:
                    d = d._to_digits(prec + 1, rounding)
            elif kind in "fF%":
                d = d._rescale(-prec, rounding)[0]
            elif _ndigits(d._int) > max(prec, 1):
                d = d._to_digits(max(prec, 1), rounding)
        if d._int == 0 and d._exp > 0 and kind in "fF%":
            d = _raw(d._sign, 0, 0)
        if no_neg_zero and d._int == 0:
            d = d.copy_abs()
        digits = str(d._int)
        n = len(digits)
        left = d._exp + n
        if kind in "eE":
            dot = 1 - prec if d._int == 0 and prec is not None else 1
        elif kind in "fF%":
            dot = left
        else:
            dot = left if d._exp <= 0 and left > -6 else 1
        if dot < 0:
            whole = "0"
            frac = "0" * -dot + digits
        elif dot > n:
            whole = digits + "0" * (dot - n)
            frac = ""
        else:
            whole = digits[:dot] or "0"
            frac = digits[dot:]
        e = left - dot
        tail = ""
        if e != 0 or kind in "eE":
            upper = kind in "EG" and not (plain and not c.capitals)
            tail = ("E" if upper else "e") + "%+d" % e
        if percent:
            tail += "%"
        if frac or alt:
            tail = "." + frac + tail
        head = "-" if d._sign else ("" if signs == "-" else signs)
        if fill == "0" and align == "=":
            room = width - len(head) - len(tail)
            whole = _group(whole, sep, room)
            return head + whole + tail
        return _pad(head, _group(whole, sep, 0) + tail, fill, align or ">", width)

    def _to_digits(self, places, rounding):
        d, lost = self._rescale(self.adjusted() + 1 - places, rounding)
        if _ndigits(d._int) > places:
            d = _raw(d._sign, d._int // 10, d._exp + 1)
        return d


def _group(whole, sep, room):
    """whole with a separator per three digits, and zeros in front up to room."""
    if not sep:
        return whole.rjust(room, "0") if room > 0 else whole
    out = ""
    while len(whole) > 3:
        out = sep + whole[-3:] + out
        whole = whole[:-3]
    while True:
        if len(whole) + len(out) >= room:
            return whole + out
        if len(whole) == 3:
            out = sep + whole + out
            whole = "0"
        else:
            whole = "0" + whole


def _pad(head, body, fill, align, width):
    space = width - len(head) - len(body)
    if space <= 0:
        return head + body
    if align == "<":
        return head + body + fill * space
    if align == "=":
        return head + fill * space + body
    if align == "^":
        half = space // 2
        return fill * half + head + body + fill * (space - half)
    return fill * space + head + body


def _parse_spec(spec):
    fill = " "
    align = ""
    i = 0
    n = len(spec)
    if n > 1 and spec[1] in "<>=^":
        fill = spec[0]
        align = spec[1]
        i = 2
    elif n and spec[0] in "<>=^":
        align = spec[0]
        i = 1
    signs = "-"
    if i < n and spec[i] in "+- ":
        signs = spec[i]
        i += 1
    no_neg_zero = False
    if i < n and spec[i] == "z":
        no_neg_zero = True
        i += 1
    alt = False
    if i < n and spec[i] == "#":
        alt = True
        i += 1
    if i < n and spec[i] == "0":
        if not align:
            fill = "0"
            align = "="
        i += 1
    width = 0
    while i < n and spec[i].isdigit():
        width = width * 10 + int(spec[i])
        i += 1
    sep = ""
    if i < n and spec[i] in ",_":
        sep = spec[i]
        i += 1
    prec = None
    if i < n and spec[i] == ".":
        i += 1
        at = i
        while i < n and spec[i].isdigit():
            i += 1
        if i == at:
            return None
        prec = int(spec[at:i])
    kind = ""
    if i < n and spec[i] in "eEfFgG%":
        kind = spec[i]
        i += 1
    if i != n:
        return None
    return fill, align, signs, no_neg_zero, alt, width, sep, prec, kind


# -- the functions, on integers scaled by a power of ten --

def _iroot(n, k):
    """The k-th root of n, rounded down."""
    if n < 2 or k == 1:
        return n
    if k == 2:
        return math.isqrt(n)
    x = 1 << (n.bit_length() // k + 1)
    while True:
        y = ((k - 1) * x + n // x ** (k - 1)) // k
        if y >= x:
            return x
        x = y


def _settled(coeff, prec):
    """Do the digits after the first prec decide the rounding, a few units aside?"""
    k = _ndigits(coeff) - prec
    if k < 3:
        return False
    half = 5 * 10 ** (k - 1)
    r = coeff % 10 ** k
    slack = 50
    return abs(r - half) > slack and r > slack and 10 ** k - r > slack


_ln2 = {}


def _atanh_inv(n, unit):
    """unit * atanh(1/n)"""
    t = unit // n
    s = t
    k = 1
    nn = n * n
    while t:
        t //= nn
        k += 2
        s += t // k
    return s


def _ln2_ln5(bits):
    """ln 2 and ln 5, times 2**bits."""
    if bits not in _ln2:
        unit = 1 << (bits + 16)
        a = _atanh_inv(31, unit)
        b = _atanh_inv(49, unit)
        c = _atanh_inv(161, unit)
        two = 14 * a + 10 * b + 6 * c
        five = 32 * a + 24 * b + 14 * c
        _ln2[bits] = (two >> 16, five >> 16)
    return _ln2[bits]


def _ln(coeff, exp, places):
    """10**places * ln(coeff * 10**exp), a few units off."""
    size = abs(exp) + _ndigits(coeff)
    bits = (places + _ndigits(size) + 6) * 3322 // 1000 + 24
    two, five = _ln2_ln5(bits)
    # coeff = m * 2**k, m about 1
    k = coeff.bit_length()
    m = (coeff << bits) >> k
    if m < (3 << bits) >> 2:
        m <<= 1
        k -= 1
        m = (coeff << bits) >> k if k >= 0 else (coeff << bits) << -k
    # nearer to 1 with square roots: ln m = 2**r * ln(m ** (1 / 2**r))
    r = 0
    guard = 0
    if m != 1 << bits:
        r = min(24, bits // 24 + 2)
        guard = r + 8
        m <<= guard
        w = bits + guard
        for i in range(r):
            m = math.isqrt(m << w)
    else:
        w = bits
    one = 1 << w
    z = ((m - one) << w) // (m + one)
    zz = (z * z) >> w
    t = z
    s = z
    j = 1
    while t:
        t = (t * zz) >> w
        j += 2
        s += t // j if t >= 0 else -(-t // j)
        if t == -1:
            break
    v = (s << (r + 1)) >> guard
    v += k * two + exp * (two + five)
    return (v * 10 ** places) >> bits


def _exp(x, prec):
    """exp of the Decimal x: (coefficient, exponent) with prec digits or more."""
    places = prec + max(0, x.adjusted() + 1) + 4
    bits = places * 3322 // 1000 + 24
    two, five = _ln2_ln5(bits)
    ten = two + five
    if x._exp >= 0:
        v = (x._int * 10 ** x._exp) << bits
    else:
        v = (x._int << bits) // 10 ** -x._exp
    if x._sign:
        v = -v
    q = v // ten
    v -= q * ten                              # 0 <= v < ln 10
    r = int(math.sqrt(bits)) + 3
    w = bits + r + 8
    v = (v << 8)                              # v / 2**r, on w bits
    one = 1 << w
    t = one
    s = one
    i = 0
    while t:
        i += 1
        t = ((t * v) >> w) // i
        s += t
    for i in range(r):
        s = (s * s) >> w
    return (s * 10 ** (prec + 1)) >> w, q - prec - 1


# -- contexts --

_defaults.append(Context(28, ROUND_HALF_EVEN, -999999, 999999, 1, 0, [], [DivisionByZero, Overflow, InvalidOperation]))
DefaultContext = _defaults[0]
BasicContext = Context(9, ROUND_HALF_UP, None, None, None, None, [],
                       [DivisionByZero, Overflow, InvalidOperation, Clamped, Underflow])
ExtendedContext = Context(9, ROUND_HALF_EVEN, None, None, None, None, [], [])


def getcontext() -> Context:
    c = _pxxctx.px_ctx_get()
    if c is None:
        c = DefaultContext.copy()
        c.clear_flags()
        _pxxctx.px_ctx_set(c)
    return c


def setcontext(context):
    if context is DefaultContext or context is BasicContext or context is ExtendedContext:
        context = context.copy()
        context.clear_flags()
    _pxxctx.px_ctx_set(context)


class _Manager:
    def __init__(self, new):
        self.new = new
        self.saved = None

    def __enter__(self):
        self.saved = getcontext()
        setcontext(self.new)
        return self.new

    def __exit__(self, t, v, tb):
        setcontext(self.saved)


def localcontext(ctx=None, **kwargs):
    c = (ctx if ctx is not None else getcontext()).copy()
    for name, value in kwargs.items():
        if name not in ("prec", "rounding", "Emin", "Emax", "capitals", "clamp", "flags", "traps"):
            raise TypeError("'%s' is an invalid keyword argument for this function" % name)
        if name in ("flags", "traps") and not isinstance(value, dict):
            value = _signal_dict(value)
        setattr(c, name, value)
    c._check()
    return _Manager(c)
