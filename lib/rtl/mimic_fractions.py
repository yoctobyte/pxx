# SPDX-License-Identifier: 0BSD
"""fractions for Nil Python: exact rational numbers."""
import numbers
import re
from math import gcd

_HASH_P = 2305843009213693951
_TEXT = re.compile(r"\s*([-+]?)(?=\d|\.\d)(\d*|\d+(?:_\d+)*)(?:\s*/\s*(\d+(?:_\d+)*)|(?:\.(\d*|\d+(?:_\d+)*))?(?:[eE]([-+]?\d+(?:_\d+)*))?)\s*$")


def _parse(text):
    m = _TEXT.match(text)
    if m is None:
        raise ValueError("Invalid literal for Fraction: %r" % (text,))
    sign, whole, below, tail, power = m.groups()
    n = int(whole or "0")
    d = 1
    if below:
        d = int(below)
    else:
        if tail:
            tail = tail.replace("_", "")
            scale = 10 ** len(tail)
            n = n * scale + int(tail)
            d = scale
        if power:
            k = int(power)
            if k >= 0:
                n *= 10 ** k
            else:
                d *= 10 ** -k
    if sign == "-":
        n = -n
    return n, d


def _make(n, d):
    # n / d, in lowest terms already and d > 0
    return Fraction(n, d, True)


def _reduced(n, d):
    g = gcd(n, d)
    if d < 0:
        g = -g
    return _make(n // g, d // g)


def _pair(x):
    # an exact number as (numerator, denominator); None for any other
    if isinstance(x, Fraction):
        return (x._numerator, x._denominator)
    if isinstance(x, int):
        return (int(x), 1)
    return None


class Fraction(numbers.Rational):
    __slots__ = ("_numerator", "_denominator")

    def __init__(self, numerator=0, denominator=None, _lowest=False):
        if _lowest:
            self._numerator = numerator
            self._denominator = denominator
            return
        if denominator is None:
            if isinstance(numerator, int):
                n = int(numerator)
                d = 1
            elif isinstance(numerator, str):
                n, d = _parse(numerator)
            elif isinstance(numerator, Fraction):
                n = numerator._numerator
                d = numerator._denominator
            elif isinstance(numerator, float) or hasattr(numerator, "as_integer_ratio"):
                n, d = numerator.as_integer_ratio()
            else:
                raise TypeError("argument should be a string or a Rational instance or have the as_integer_ratio() method")
        else:
            a = _pair(numerator)
            b = _pair(denominator)
            if a is None or b is None:
                raise TypeError("both arguments should be Rational instances")
            n = a[0] * b[1]
            d = a[1] * b[0]
        if d == 0:
            raise ZeroDivisionError("Fraction(%s, 0)" % n)
        g = gcd(n, d)
        if d < 0:
            g = -g
        self._numerator = n // g
        self._denominator = d // g

    @classmethod
    def from_float(cls, f):
        if isinstance(f, int):
            return cls(f)
        if not isinstance(f, float):
            raise TypeError("%s.from_float() only takes floats, not %r (%s)" % (cls.__name__, f, type(f).__name__))
        n, d = f.as_integer_ratio()
        return cls(n, d)

    @classmethod
    def from_decimal(cls, dec):
        n, d = dec.as_integer_ratio()
        return cls(n, d)

    @classmethod
    def from_number(cls, number):
        if isinstance(number, str):
            raise TypeError("argument should be a Rational instance or have the as_integer_ratio() method")
        return cls(number)

    @property
    def numerator(self):
        return self._numerator

    @property
    def denominator(self):
        return self._denominator

    @property
    def real(self):
        return self

    @property
    def imag(self):
        return 0

    def conjugate(self):
        return self

    def is_integer(self):
        return self._denominator == 1

    def as_integer_ratio(self):
        return (self._numerator, self._denominator)

    def limit_denominator(self, max_denominator=1000000):
        if max_denominator < 1:
            raise ValueError("max_denominator should be at least 1")
        if self._denominator <= max_denominator:
            return Fraction(self)
        # the convergents of the continued fraction, then the best semiconvergent
        p0 = 0
        q0 = 1
        p1 = 1
        q1 = 0
        n = self._numerator
        d = self._denominator
        while True:
            a = n // d
            q2 = q0 + a * q1
            if q2 > max_denominator:
                break
            p2 = p0 + a * p1
            p0 = p1
            q0 = q1
            p1 = p2
            q1 = q2
            r = n - a * d
            n = d
            d = r
        k = (max_denominator - q0) // q1
        if 2 * d * (q0 + k * q1) <= self._denominator:
            return _make(p1, q1)
        return _reduced(p0 + k * p1, q0 + k * q1)

    def __repr__(self):
        return "%s(%s, %s)" % (type(self).__name__, self._numerator, self._denominator)

    def __str__(self):
        if self._denominator == 1:
            return str(self._numerator)
        return "%s/%s" % (self._numerator, self._denominator)

    def __format__(self, spec):
        if not spec:
            return str(self)
        return _format(self, spec)

    def __hash__(self):
        n = self._numerator
        d = self._denominator
        if d % _HASH_P == 0:
            h = 314159
        else:
            h = abs(n) * pow(d, _HASH_P - 2, _HASH_P) % _HASH_P
        if n < 0:
            h = -h
        return -2 if h == -1 else h

    def __add__(self, o):
        if isinstance(o, float):
            return float(self) + o
        b = _pair(o)
        if b is None:
            return NotImplemented
        return _reduced(self._numerator * b[1] + b[0] * self._denominator, self._denominator * b[1])

    def __radd__(self, o):
        return self.__add__(o)

    def __sub__(self, o):
        if isinstance(o, float):
            return float(self) - o
        b = _pair(o)
        if b is None:
            return NotImplemented
        return _reduced(self._numerator * b[1] - b[0] * self._denominator, self._denominator * b[1])

    def __rsub__(self, o):
        if isinstance(o, float):
            return o - float(self)
        b = _pair(o)
        if b is None:
            return NotImplemented
        return _reduced(b[0] * self._denominator - self._numerator * b[1], self._denominator * b[1])

    def __mul__(self, o):
        if isinstance(o, float):
            return float(self) * o
        b = _pair(o)
        if b is None:
            return NotImplemented
        return _reduced(self._numerator * b[0], self._denominator * b[1])

    def __rmul__(self, o):
        return self.__mul__(o)

    def __truediv__(self, o):
        if isinstance(o, float):
            return float(self) / o
        b = _pair(o)
        if b is None:
            return NotImplemented
        return _quotient(self._numerator * b[1], self._denominator * b[0])

    def __rtruediv__(self, o):
        if isinstance(o, float):
            return o / float(self)
        b = _pair(o)
        if b is None:
            return NotImplemented
        return _quotient(b[0] * self._denominator, b[1] * self._numerator)

    def __floordiv__(self, o):
        if isinstance(o, float):
            return float(self) // o
        b = _pair(o)
        if b is None:
            return NotImplemented
        return (self._numerator * b[1]) // (self._denominator * b[0])

    def __rfloordiv__(self, o):
        if isinstance(o, float):
            return o // float(self)
        b = _pair(o)
        if b is None:
            return NotImplemented
        return (b[0] * self._denominator) // (b[1] * self._numerator)

    def __mod__(self, o):
        if isinstance(o, float):
            return float(self) % o
        b = _pair(o)
        if b is None:
            return NotImplemented
        return _reduced((self._numerator * b[1]) % (b[0] * self._denominator), self._denominator * b[1])

    def __rmod__(self, o):
        if isinstance(o, float):
            return o % float(self)
        b = _pair(o)
        if b is None:
            return NotImplemented
        return _reduced((b[0] * self._denominator) % (self._numerator * b[1]), self._denominator * b[1])

    def __divmod__(self, o):
        return (self // o, self % o)

    def __rdivmod__(self, o):
        return (o // self, o % self)

    def __pow__(self, o):
        b = _pair(o)
        if b is None:
            if isinstance(o, float):
                return float(self) ** o
            return NotImplemented
        if b[1] != 1:
            return float(self) ** (b[0] / b[1])
        k = b[0]
        if k >= 0:
            return _make(self._numerator ** k, self._denominator ** k)
        if self._numerator == 0:
            raise ZeroDivisionError("Fraction(%s, 0)" % (self._denominator ** -k))
        n = self._denominator ** -k
        d = self._numerator ** -k
        if d < 0:
            n = -n
            d = -d
        return _make(n, d)

    def __rpow__(self, o):
        if self._denominator == 1 and self._numerator >= 0:
            return o ** self._numerator
        if isinstance(o, int):
            return Fraction(o) ** self
        return o ** float(self)

    def __pos__(self):
        return _make(self._numerator, self._denominator)

    def __neg__(self):
        return _make(-self._numerator, self._denominator)

    def __abs__(self):
        return _make(abs(self._numerator), self._denominator)

    def __int__(self):
        return self.__trunc__()

    def __trunc__(self):
        if self._numerator < 0:
            return -(-self._numerator // self._denominator)
        return self._numerator // self._denominator

    def __floor__(self):
        return self._numerator // self._denominator

    def __ceil__(self):
        return -(-self._numerator // self._denominator)

    def __round__(self, ndigits=None):
        if ndigits is None:
            return _half_even(self._numerator, self._denominator)
        shift = 10 ** abs(ndigits)
        if ndigits > 0:
            return Fraction(_half_even(self._numerator * shift, self._denominator), shift)
        return Fraction(_half_even(self._numerator, self._denominator * shift) * shift)

    def __float__(self):
        return self._numerator / self._denominator

    def __bool__(self):
        return self._numerator != 0

    def __eq__(self, o):
        if isinstance(o, float):
            if o != o or o in (float("inf"), float("-inf")):
                return False
            b = o.as_integer_ratio()
        else:
            b = _pair(o)
            if b is None:
                return NotImplemented
        return self._numerator == b[0] and self._denominator == b[1]

    def _compare(self, o):
        # < 0, 0 or > 0; None when there is no order
        if isinstance(o, float):
            if o != o:
                return None
            if o == float("inf"):
                return -1
            if o == float("-inf"):
                return 1
            b = o.as_integer_ratio()
        else:
            b = _pair(o)
            if b is None:
                return NotImplemented
        x = self._numerator * b[1]
        y = b[0] * self._denominator
        return -1 if x < y else (1 if x > y else 0)

    def __lt__(self, o):
        c = self._compare(o)
        return c if c is NotImplemented else c is not None and c < 0

    def __gt__(self, o):
        c = self._compare(o)
        return c if c is NotImplemented else c is not None and c > 0

    def __le__(self, o):
        c = self._compare(o)
        return c if c is NotImplemented else c is not None and c <= 0

    def __ge__(self, o):
        c = self._compare(o)
        return c if c is NotImplemented else c is not None and c >= 0

    def __copy__(self):
        return self

    def __deepcopy__(self, memo):
        return self


def _quotient(n, d):
    if d == 0:
        raise ZeroDivisionError("Fraction(%s, 0)" % n)
    return _reduced(n, d)


def _half_even(n, d):
    q, r = divmod(n, d)
    if r * 2 < d or (r * 2 == d and q % 2 == 0):
        return q
    return q + 1


_SPEC = re.compile(r"(?:(.)?([<>=^]))?([-+ ]?)(z?)(#?)(0?)(\d*)([,_]?)(?:\.(\d+))?([eEfFgG%]?)$", re.DOTALL)


def _format(f, spec):
    m = _SPEC.match(spec)
    if m is None:
        raise ValueError("Invalid format specifier %r for object of type 'Fraction'" % (spec,))
    fill, align, sign, noneg, alt, zero, width, sep, prec, kind = m.groups()
    fill = fill or " "
    align = align or ">"
    if zero and not m.group(2):
        fill = "0"
        align = "="
    n = abs(f._numerator)
    d = f._denominator
    neg = f._numerator < 0
    if not kind:
        if zero or prec or noneg:
            raise ValueError("Invalid format specifier %r for object of type 'Fraction'" % (spec,))
        body = _grouped(str(n), sep)
        if d > 1 or alt:
            body += "/" + _grouped(str(d), sep)
    else:
        p = 6 if prec is None or prec == "" else int(prec)
        if kind in "fF%":
            if kind == "%":
                n *= 100
            q = _half_even(n * 10 ** p, d)
            if noneg and q == 0:
                neg = False
            t = str(q).rjust(p + 1, "0")
            body = _grouped(t[:len(t) - p], sep)
            if p or alt:
                body += "." + t[len(t) - p:]
            if kind == "%":
                body += "%"
        else:
            if kind in "gG":
                p = max(p, 1)
                digits = p
            else:
                digits = p + 1
            x = 0
            if n:
                x = len(str(n)) - len(str(d))
                if (n * 10 ** -x < d) if x < 0 else (n < d * 10 ** x):
                    x -= 1
            q = _scaled(n, d, digits - 1 - x)
            if q >= 10 ** digits:
                x += 1
                q = _scaled(n, d, digits - 1 - x)
            if noneg and q == 0:
                neg = False
            t = str(q).rjust(digits, "0")
            if kind in "eE":
                body = t[0] + ("." + t[1:] if p or alt else "") + _power(x, kind)
            elif -4 <= x < p:
                if x < 0:
                    t = "0" * -x + t
                    cut = 1
                else:
                    cut = x + 1
                tail = t[cut:]
                if not alt:
                    tail = tail.rstrip("0")
                body = _grouped(t[:cut], sep) + ("." + tail if tail or alt else "")
            else:
                tail = t[1:]
                if not alt:
                    tail = tail.rstrip("0")
                body = t[0] + ("." + tail if tail or alt else "") + _power(x, "E" if kind == "G" else "e")
    lead = "-" if neg else ("" if sign == "-" else sign)
    room = int(width or "0") - len(lead) - len(body)
    if room <= 0:
        return lead + body
    if align == "=":
        return lead + fill * room + body
    if align == "<":
        return lead + body + fill * room
    if align == "^":
        return fill * (room // 2) + lead + body + fill * (room - room // 2)
    return fill * room + lead + body


def _scaled(n, d, k):
    if k >= 0:
        return _half_even(n * 10 ** k, d)
    return _half_even(n, d * 10 ** -k)


def _power(x, letter):
    return "%s%s%02d" % (letter, "-" if x < 0 else "+", abs(x))


def _grouped(t, sep):
    if not sep:
        return t
    out = ""
    while len(t) > 3:
        out = sep + t[-3:] + out
        t = t[:-3]
    return t + out
