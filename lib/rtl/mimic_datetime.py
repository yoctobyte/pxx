# SPDX-License-Identifier: 0BSD
"""mimic_datetime -- CPython's `datetime`: date, time, datetime, timedelta,
timezone and tzinfo.

Reached as `import datetime` / `from datetime import datetime`, which the NilPy
import resolver maps to this file. Written from the documented behaviour; no
text of CPython's own module is in it. test/test_nilpy_datetime.npy compares
its values with CPython's.

The calendar is the proleptic Gregorian one and day 1 is 1 January of year 1.
A timedelta is kept as CPython keeps it, days / seconds / microseconds with the
last two never negative, so no single number grows past a machine word.

NOT HERE: pickling, `zoneinfo` (a tzinfo subclass of the program's own works),
and the locale: %a %b %c %x %X %p give the C locale's text. strftime and
strptime are the `time` module's, one table for both.
"""
import time as _time
from collections import namedtuple

MINYEAR = 1
MAXYEAR = 9999

_BEFORE = (0, 0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334)
_LENGTH = (0, 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31)


class IsoCalendarDate(namedtuple("IsoCalendarDate", "year week weekday")):
    def __repr__(self):
        return f"datetime.IsoCalendarDate(year={self[0]}, week={self[1]}, weekday={self[2]})"



def _leap(y):
    return y % 4 == 0 and (y % 100 != 0 or y % 400 == 0)


def _month_days(y, m):
    if m == 2 and _leap(y):
        return 29
    return _LENGTH[m]


def _day_of_year(y, m, d):
    n = _BEFORE[m] + d
    if m > 2 and _leap(y):
        n += 1
    return n


def _to_ordinal(y, m, d):
    p = y - 1
    return p * 365 + p // 4 - p // 100 + p // 400 + _day_of_year(y, m, d)


def _from_ordinal(n):
    """The (year, month, day) of day n."""
    n -= 1
    y = n // 146097 * 400 + 1
    n = n % 146097
    c = min(n // 36524, 3)          # the 400th year's last day is not a 5th century
    y += c * 100
    n -= c * 36524
    y += n // 1461 * 4
    n = n % 1461
    q = min(n // 365, 3)
    y += q
    n -= q * 365
    m = 1
    while n >= _month_days(y, m):
        n -= _month_days(y, m)
        m += 1
    return y, m, n + 1


def _check_date(y, m, d):
    if y < MINYEAR or y > MAXYEAR:
        raise ValueError(f"year must be in {MINYEAR}..{MAXYEAR}, not {y}")
    if m < 1 or m > 12:
        raise ValueError(f"month must be in 1..12, not {m}")
    n = _month_days(y, m)
    if d < 1 or d > n:
        raise ValueError(f"day {d} must be in range 1..{n} for month {m} in year {y}")


def _check_time(h, m, s, us, fold):
    if h < 0 or h > 23:
        raise ValueError(f"hour must be in 0..23, not {h}")
    if m < 0 or m > 59:
        raise ValueError(f"minute must be in 0..59, not {m}")
    if s < 0 or s > 59:
        raise ValueError(f"second must be in 0..59, not {s}")
    if us < 0 or us > 999999:
        raise ValueError(f"microsecond must be in 0..999999, not {us}")
    if fold != 0 and fold != 1:
        raise ValueError(f"fold must be either 0 or 1, not {fold}")


def _round_half_even(a, b):
    """a / b to the nearest integer, a tie to the even one; b > 0."""
    q = a // b
    r = 2 * (a - q * b)
    if r > b or (r == b and q % 2 == 1):
        q += 1
    return q


def _kind(x):
    if isinstance(x, datetime):
        return "datetime.datetime"
    if isinstance(x, (date, time, timedelta, timezone)):
        return "datetime." + type(x).__name__
    return type(x).__name__


def _plain(x):
    """Has x no operator of its own for a type of this module? Then the error
    can be raised here, with the names CPython gives; else x is asked."""
    return x is None or isinstance(x, (int, float, str, bytes, list, tuple, dict, set,
                                       date, time, timedelta, timezone))


def _no_operator(op, a, b):
    return TypeError(f"unsupported operand type(s) for {op}: '{_kind(a)}' and '{_kind(b)}'")


def _no_order(op, a, b):
    return TypeError(f"'{op}' not supported between instances of '{_kind(a)}' and '{_kind(b)}'")


class timedelta:
    min = None
    max = None
    resolution = None

    @staticmethod
    def _pxx_new(cls, *a, **k):      # `timedelta.__new__(cls, ..)` in a class over this one
        o = object.__new__(cls)
        timedelta.__init__(o, *a, **k)
        return o

    def __init__(self, days=0, seconds=0, microseconds=0, milliseconds=0,
                 minutes=0, hours=0, weeks=0):
        d = 0
        s = 0
        us = 0
        part = 0.0                   # what is left below a microsecond
        for value, dd, ss, uu in ((weeks, 7, 0, 0), (days, 1, 0, 0), (hours, 0, 3600, 0),
                                  (minutes, 0, 60, 0), (seconds, 0, 1, 0),
                                  (milliseconds, 0, 0, 1000), (microseconds, 0, 0, 1)):
            if isinstance(value, float):
                whole = int(value)
                frac = value - whole
                if frac != 0.0:
                    f = frac * (dd * 86400 + ss)
                    w = int(f)
                    s += w
                    f = (f - w) * 1000000.0 + frac * uu
                    w = int(f)
                    us += w
                    part += f - w
                value = whole
            elif not isinstance(value, int):
                raise TypeError("unsupported type for timedelta component: " + type(value).__name__)
            d += value * dd
            s += value * ss
            us += value * uu
        if part != 0.0:
            us = us + round(part) if us % 2 == 0 else us + 1 + round(part - 1.0)
        s += us // 1000000
        self._us = us % 1000000
        d += s // 86400
        self._s = s % 86400
        self._d = d
        if d < -999999999 or d > 999999999:
            raise OverflowError(f"days={d}; must have magnitude <= 999999999")

    @property
    def days(self):
        return self._d

    @property
    def seconds(self):
        return self._s

    @property
    def microseconds(self):
        return self._us

    def total_seconds(self):
        return ((self._d * 86400 + self._s) * 1000000 + self._us) / 1000000

    def _total(self):
        return (self._d * 86400 + self._s) * 1000000 + self._us

    def __repr__(self):
        args = []
        if self._d:
            args.append(f"days={self._d}")
        if self._s:
            args.append(f"seconds={self._s}")
        if self._us:
            args.append(f"microseconds={self._us}")
        if not args:
            args.append("0")
        return "datetime.timedelta(" + ", ".join(args) + ")"

    def __str__(self):
        text = f"{self._s // 3600}:{self._s // 60 % 60:02d}:{self._s % 60:02d}"
        if self._d:
            plural = "" if abs(self._d) == 1 else "s"
            text = f"{self._d} day{plural}, " + text
        if self._us:
            text += f".{self._us:06d}"
        return text

    def __add__(self, other):
        if isinstance(other, timedelta):
            return timedelta(self._d + other._d, self._s + other._s, self._us + other._us)
        if isinstance(other, date):
            return other._shift(self, 1)
        if _plain(other):
            raise _no_operator('+', self, other)
        return NotImplemented

    def __radd__(self, other):
        if isinstance(other, timedelta):
            return timedelta(self._d + other._d, self._s + other._s, self._us + other._us)
        if _plain(other):
            raise _no_operator('+', other, self)
        return NotImplemented

    def __sub__(self, other):
        if isinstance(other, timedelta):
            return timedelta(self._d - other._d, self._s - other._s, self._us - other._us)
        if _plain(other):
            raise _no_operator('-', self, other)
        return NotImplemented

    def __neg__(self):
        return timedelta(-self._d, -self._s, -self._us)

    def __pos__(self):
        return self

    def __abs__(self):
        if self._d < 0:
            return timedelta(-self._d, -self._s, -self._us)
        return self

    def __mul__(self, other):
        if isinstance(other, int):
            return timedelta(self._d * other, self._s * other, self._us * other)
        if isinstance(other, float):
            a, b = other.as_integer_ratio()
            return timedelta(0, 0, _round_half_even(self._total() * a, b))
        if _plain(other):
            raise _no_operator('*', self, other)
        return NotImplemented

    def __rmul__(self, other):
        return self.__mul__(other)

    def __truediv__(self, other):
        if isinstance(other, timedelta):
            if other._total() == 0:
                raise ZeroDivisionError("division by zero")
            return self._total() / other._total()
        if isinstance(other, (int, float)):
            if other == 0:
                raise ZeroDivisionError("division by zero")
            n = self._total()
            if isinstance(other, float):
                a, b = other.as_integer_ratio()
                n = n * b
            else:
                a = other
            if a < 0:
                return timedelta(0, 0, _round_half_even(-n, -a))
            return timedelta(0, 0, _round_half_even(n, a))
        if _plain(other):
            raise _no_operator('/', self, other)
        return NotImplemented

    def __floordiv__(self, other):
        if isinstance(other, timedelta):
            if other._total() == 0:
                raise ZeroDivisionError("division by zero")
            return self._total() // other._total()
        if isinstance(other, int):
            if other == 0:
                raise ZeroDivisionError("division by zero")
            return timedelta(0, 0, self._total() // other)
        if _plain(other):
            raise _no_operator('//', self, other)
        return NotImplemented

    def __mod__(self, other):
        if isinstance(other, timedelta):
            if other._total() == 0:
                raise ZeroDivisionError("integer modulo by zero")
            return timedelta(0, 0, self._total() % other._total())
        if _plain(other):
            raise _no_operator('%', self, other)
        return NotImplemented

    def __divmod__(self, other):
        return self // other, self % other

    def __bool__(self):
        return self._d != 0 or self._s != 0 or self._us != 0

    def __hash__(self):
        return hash((self._d, self._s, self._us))

    def __eq__(self, other):
        if isinstance(other, timedelta):
            return self._d == other._d and self._s == other._s and self._us == other._us
        return False

    def _cmp(self, other):
        a = (self._d, self._s, self._us)
        b = (other._d, other._s, other._us)
        return -1 if a < b else (1 if a > b else 0)

    def __lt__(self, other):
        if isinstance(other, timedelta):
            return self._cmp(other) < 0
        if _plain(other):
            raise _no_order('<', self, other)
        return NotImplemented

    def __le__(self, other):
        if isinstance(other, timedelta):
            return self._cmp(other) <= 0
        if _plain(other):
            raise _no_order('<=', self, other)
        return NotImplemented

    def __gt__(self, other):
        if isinstance(other, timedelta):
            return self._cmp(other) > 0
        if _plain(other):
            raise _no_order('>', self, other)
        return NotImplemented

    def __ge__(self, other):
        if isinstance(other, timedelta):
            return self._cmp(other) >= 0
        if _plain(other):
            raise _no_order('>=', self, other)
        return NotImplemented


class tzinfo:
    """What a time zone answers; a zone of the program's own derives from it."""

    def tzname(self, dt):
        raise NotImplementedError("tzinfo subclass must override tzname()")

    def utcoffset(self, dt):
        raise NotImplementedError("tzinfo subclass must override utcoffset()")

    def dst(self, dt):
        raise NotImplementedError("tzinfo subclass must override dst()")

    def fromutc(self, dt):
        off = dt.utcoffset()
        dst = dt.dst()
        if off is None or dst is None:
            raise ValueError("fromutc() requires a non-None utcoffset() and dst() result")
        moved = dt + (off - dst)
        dst = moved.dst()
        if dst is None:
            raise ValueError("fromutc(): dt.dst gave inconsistent results; cannot convert")
        return moved + dst


def _offset_text(off, sep):
    """+HH:MM, with seconds and microseconds only when there are any."""
    if off is None:
        return ""
    sign = "+"
    if off._d < 0:
        sign = "-"
        off = -off
    s = off._d * 86400 + off._s
    text = f"{sign}{s // 3600:02d}{sep}{s // 60 % 60:02d}"
    if s % 60 or off._us:
        text += f"{sep}{s % 60:02d}"
        if off._us:
            text += f".{off._us:06d}"
    return text


class timezone(tzinfo):
    utc = None
    min = None
    max = None

    def __init__(self, offset, name=None):
        if not isinstance(offset, timedelta):
            raise TypeError("timezone() argument 1 must be datetime.timedelta, not " + type(offset).__name__)
        n = offset._total()
        if n <= -86400000000 or n >= 86400000000:
            raise ValueError("offset must be a timedelta strictly between -timedelta(hours=24)"
                             " and timedelta(hours=24), not " + repr(offset))
        self._offset = offset
        self._name = name

    def utcoffset(self, dt):
        return self._offset

    def tzname(self, dt):
        if self._name is not None:
            return self._name
        if not self._offset:
            return "UTC"
        return "UTC" + _offset_text(self._offset, ":")

    def dst(self, dt):
        return None

    def fromutc(self, dt):
        return dt + self._offset

    def __eq__(self, other):
        if isinstance(other, timezone):
            return self._offset == other._offset
        return False

    def __hash__(self):
        return hash(self._offset)

    def __str__(self):
        return self.tzname(None)

    def __repr__(self):
        if self._name is None:
            if not self._offset:
                return "datetime.timezone.utc"
            return f"datetime.timezone({self._offset!r})"
        return f"datetime.timezone({self._offset!r}, {self._name!r})"


def _format(fmt, y, m, d, h, mi, s, us, off, name):
    return _time._format(fmt, y, m, d, h, mi, s, us, (_to_ordinal(y, m, d) + 6) % 7,
                         _day_of_year(y, m, d), _offset_text(off, ""), _offset_text(off, ":"), name)


def _iso(y, m, d):
    """ISO year, week and weekday: week 1 holds the year's first Thursday."""
    n = _to_ordinal(y, m, d)
    wd = (n + 6) % 7
    thursday = n - wd + 3
    ty = y
    if thursday < _to_ordinal(y, 1, 1):
        ty = y - 1
    elif y < MAXYEAR + 1 and thursday > _to_ordinal(y, 12, 31):
        ty = y + 1
    first = _to_ordinal(ty, 1, 1)
    return ty, (thursday - first) // 7 + 1, wd + 1


def _local_offset(seconds):
    """What the local zone adds to UTC at that many seconds since the epoch."""
    return _time._utc_offset(seconds)


def _local_seconds(y, m, d, h, mi, s, fold=0):
    """Seconds since the epoch of a local wall-clock time."""
    wall = (_to_ordinal(y, m, d) - 719163) * 86400 + h * 3600 + mi * 60 + s
    before = _local_offset(wall - 86400)
    after = _local_offset(wall + 86400)
    a = wall - before
    b = wall - after
    first = a + _local_offset(a) == wall
    second = b + _local_offset(b) == wall
    if first and second:
        return max(a, b) if fold else min(a, b)
    if first:
        return a
    if second:
        return b
    return min(a, b) if fold else max(a, b)


def _digits(s, i, n):
    """The number in exactly n digits of s at i, -1 if they are not there."""
    t = s[i:i + n]
    if len(t) == n and t.isdigit() and t.isascii():
        return int(t)
    return -1


def _parse_iso_date(s):
    """(year, month, day) of YYYY-MM-DD, YYYYMMDD or a YYYY-Www[-D] form."""
    y = _digits(s, 0, 4)
    if y < 0 or len(s) < 7:
        raise ValueError("bad date")
    dash = 1 if s[4] == "-" else 0
    i = 4 + dash
    if s[i] == "W":
        w = _digits(s, i + 1, 2)
        i += 3
        wd = 1
        if i < len(s):
            if dash:
                if s[i] != "-":
                    raise ValueError("bad date")
                i += 1
            wd = _digits(s, i, 1)
            i += 1
        if w < 0 or wd < 0 or i != len(s):
            raise ValueError("bad date")
        n = _iso_ordinal(y, w, wd)
        return _from_ordinal(n)
    m = _digits(s, i, 2)
    i += 2
    if dash:
        if i >= len(s) or s[i] != "-":
            raise ValueError("bad date")
        i += 1
    d = _digits(s, i, 2)
    if m < 0 or d < 0 or i + 2 != len(s):
        raise ValueError("bad date")
    return y, m, d


def _iso_ordinal(y, w, wd):
    if y < MINYEAR or y > MAXYEAR:
        raise ValueError(f"year must be in {MINYEAR}..{MAXYEAR}, not {y}")
    jan4 = _to_ordinal(y, 1, 4)
    monday = jan4 - (jan4 + 6) % 7
    if w < 1 or w > 53 or (w == 53 and _iso(y, 12, 28)[1] != 53):
        raise ValueError(f"Invalid week: {w}")
    if wd < 1 or wd > 7:
        raise ValueError(f"Invalid weekday: {wd} (range is [1, 7])")
    return monday + (w - 1) * 7 + wd - 1


def _parse_iso_clock(s):
    """[hour, minute, second, microsecond] of HH[:MM[:SS[.ffffff]]] or HHMM..."""
    out = [0, 0, 0, 0]
    colon = len(s) > 2 and s[2] == ":"
    i = 0
    k = 0
    while True:
        v = _digits(s, i, 2)
        if v < 0:
            raise ValueError("bad time")
        out[k] = v
        k += 1
        i += 2
        if i == len(s):
            return out
        if k == 3 or s[i] in ".,":
            break
        if colon:
            if s[i] != ":":
                raise ValueError("bad time")
            i += 1
    if k != 3 or s[i] not in ".,":
        raise ValueError("bad time")
    f = s[i + 1:]
    if not f or not f.isdigit() or not f.isascii():
        raise ValueError("bad time")
    out[3] = int((f + "00000")[:6])
    return out


def _parse_iso_time(s):
    """([h, m, s, us], tzinfo or None)"""
    if s[:1] == "T":
        s = s[1:]
    zone = None
    cut = -1
    for i in range(len(s)):
        if s[i] in "+-Z":
            cut = i
            break
    if cut >= 0:
        rest = s[cut + 1:]
        if s[cut] == "Z":
            if rest:
                raise ValueError("bad time")
            zone = timezone.utc
        else:
            z = _parse_iso_clock(rest)
            off = timedelta(0, z[0] * 3600 + z[1] * 60 + z[2], z[3])
            if s[cut] == "-":
                off = -off
            zone = timezone(off) if off else timezone.utc
        s = s[:cut]
    return _parse_iso_clock(s), zone


class date:
    min = None
    max = None
    resolution = None

    @staticmethod
    def _pxx_new(cls, *a, **k):      # `date.__new__(cls, ..)` in a class over this one
        o = object.__new__(cls)
        date.__init__(o, *a, **k)
        return o

    def __init__(self, year, month, day):
        _check_date(year, month, day)
        self._y = year
        self._m = month
        self._dd = day

    @classmethod
    def today(cls):
        t = _time.localtime(_time.time_ns() // 1000000000)
        return cls(t.tm_year, t.tm_mon, t.tm_mday)

    @classmethod
    def fromtimestamp(cls, t):
        x = _time.localtime(t)
        return cls(x.tm_year, x.tm_mon, x.tm_mday)

    @classmethod
    def fromordinal(cls, n):
        if n < 1:
            raise ValueError("ordinal must be >= 1")
        y, m, d = _from_ordinal(n)
        return cls(y, m, d)

    @classmethod
    def fromisoformat(cls, s):
        if not isinstance(s, str):
            raise TypeError("fromisoformat: argument must be str")
        try:
            y, m, d = _parse_iso_date(s)
        except ValueError:
            raise ValueError(f"Invalid isoformat string: {s!r}")
        return cls(y, m, d)

    @classmethod
    def fromisocalendar(cls, year, week, day):
        y, m, d = _from_ordinal(_iso_ordinal(year, week, day))
        return cls(y, m, d)

    @property
    def year(self):
        return self._y

    @property
    def month(self):
        return self._m

    @property
    def day(self):
        return self._dd

    def toordinal(self):
        return _to_ordinal(self._y, self._m, self._dd)

    def weekday(self):
        return (self.toordinal() + 6) % 7

    def isoweekday(self):
        return self.weekday() + 1

    def isocalendar(self):
        y, w, d = _iso(self._y, self._m, self._dd)
        return IsoCalendarDate(y, w, d)

    def isoformat(self):
        return f"{self._y:04d}-{self._m:02d}-{self._dd:02d}"

    def ctime(self):
        return self.strftime("%a %b %e 00:00:00 ") + f"{self._y:04d}"

    def strftime(self, format):
        return _format(format, self._y, self._m, self._dd, 0, 0, 0, 0, None, "")

    def __format__(self, spec):
        if spec:
            return self.strftime(spec)
        return str(self)

    def timetuple(self):
        return _time.struct_time((self._y, self._m, self._dd, 0, 0, 0, self.weekday(),
                                  _day_of_year(self._y, self._m, self._dd), -1))

    def replace(self, year=None, month=None, day=None):
        return date(self._y if year is None else year,
                    self._m if month is None else month,
                    self._dd if day is None else day)

    def __str__(self):
        return self.isoformat()

    def __repr__(self):
        return f"datetime.date({self._y}, {self._m}, {self._dd})"

    def _shift(self, delta, sign):
        n = self.toordinal() + sign * delta._d
        if n < 1 or n > 3652059:
            raise OverflowError("date value out of range")
        y, m, d = _from_ordinal(n)
        return date(y, m, d)

    def __add__(self, other):
        if isinstance(other, timedelta):
            return self._shift(other, 1)
        if _plain(other):
            raise _no_operator('+', self, other)
        return NotImplemented

    def __radd__(self, other):
        if isinstance(other, timedelta):
            return self._shift(other, 1)
        if _plain(other):
            raise _no_operator('+', other, self)
        return NotImplemented

    def __sub__(self, other):
        if isinstance(other, timedelta):
            return self._shift(other, -1)
        if isinstance(other, date) and not isinstance(other, datetime):
            return timedelta(self.toordinal() - other.toordinal())
        if _plain(other):
            raise _no_operator('-', self, other)
        return NotImplemented

    def __hash__(self):
        return hash((self._y, self._m, self._dd))

    def __eq__(self, other):
        if isinstance(other, date) and not isinstance(other, datetime):
            return self.toordinal() == other.toordinal()
        return False

    def __lt__(self, other):
        if isinstance(other, date) and not isinstance(other, datetime):
            return self.toordinal() < other.toordinal()
        if _plain(other):
            raise _no_order('<', self, other)
        return NotImplemented

    def __le__(self, other):
        if isinstance(other, date) and not isinstance(other, datetime):
            return self.toordinal() <= other.toordinal()
        if _plain(other):
            raise _no_order('<=', self, other)
        return NotImplemented

    def __gt__(self, other):
        if isinstance(other, date) and not isinstance(other, datetime):
            return self.toordinal() > other.toordinal()
        if _plain(other):
            raise _no_order('>', self, other)
        return NotImplemented

    def __ge__(self, other):
        if isinstance(other, date) and not isinstance(other, datetime):
            return self.toordinal() >= other.toordinal()
        if _plain(other):
            raise _no_order('>=', self, other)
        return NotImplemented


def _clock_text(h, m, s, us, timespec):
    if timespec == "auto":
        timespec = "microseconds" if us else "seconds"
    if timespec == "hours":
        return f"{h:02d}"
    if timespec == "minutes":
        return f"{h:02d}:{m:02d}"
    if timespec == "seconds":
        return f"{h:02d}:{m:02d}:{s:02d}"
    if timespec == "milliseconds":
        return f"{h:02d}:{m:02d}:{s:02d}.{us // 1000:03d}"
    if timespec == "microseconds":
        return f"{h:02d}:{m:02d}:{s:02d}.{us:06d}"
    raise ValueError("Unknown timespec value")


def _check_zone(zone):
    if zone is not None and not isinstance(zone, tzinfo):
        raise TypeError("tzinfo argument must be None or of a tzinfo subclass, not type "
                        + repr(type(zone).__name__))


class time:
    min = None
    max = None
    resolution = None

    @staticmethod
    def _pxx_new(cls, *a, **k):      # `time.__new__(cls, ..)` in a class over this one
        o = object.__new__(cls)
        time.__init__(o, *a, **k)
        return o

    def __init__(self, hour=0, minute=0, second=0, microsecond=0, tzinfo=None, *, fold=0):
        _check_time(hour, minute, second, microsecond, fold)
        _check_zone(tzinfo)
        self._h = hour
        self._mi = minute
        self._s = second
        self._us = microsecond
        self._tz = tzinfo
        self._fold = fold

    @classmethod
    def fromisoformat(cls, s):
        if not isinstance(s, str):
            raise TypeError("fromisoformat: argument must be str")
        try:
            c, zone = _parse_iso_time(s)
        except ValueError:
            raise ValueError(f"Invalid isoformat string: {s!r}")
        return cls(c[0], c[1], c[2], c[3], zone)

    @property
    def hour(self):
        return self._h

    @property
    def minute(self):
        return self._mi

    @property
    def second(self):
        return self._s

    @property
    def microsecond(self):
        return self._us

    @property
    def tzinfo(self):
        return self._tz

    @property
    def fold(self):
        return self._fold

    def utcoffset(self):
        return None if self._tz is None else self._tz.utcoffset(None)

    def tzname(self):
        return None if self._tz is None else self._tz.tzname(None)

    def dst(self):
        return None if self._tz is None else self._tz.dst(None)

    def isoformat(self, timespec="auto"):
        return (_clock_text(self._h, self._mi, self._s, self._us, timespec)
                + _offset_text(self.utcoffset(), ":"))

    def strftime(self, format):
        name = self.tzname()
        return _format(format, 1900, 1, 1, self._h, self._mi, self._s, self._us,
                       self.utcoffset(), "" if name is None else name)

    def __format__(self, spec):
        if spec:
            return self.strftime(spec)
        return str(self)

    def replace(self, hour=None, minute=None, second=None, microsecond=None, tzinfo=True, *, fold=None):
        return time(self._h if hour is None else hour,
                    self._mi if minute is None else minute,
                    self._s if second is None else second,
                    self._us if microsecond is None else microsecond,
                    self._tz if tzinfo is True else tzinfo,
                    fold=self._fold if fold is None else fold)

    def __str__(self):
        return self.isoformat()

    def __repr__(self):
        text = f"datetime.time({self._h}, {self._mi}"
        if self._us:
            text += f", {self._s}, {self._us}"
        elif self._s:
            text += f", {self._s}"
        if self._tz is not None:
            text += f", tzinfo={self._tz!r}"
        if self._fold:
            text += ", fold=1"
        return text + ")"

    def _count(self):
        """Microseconds since midnight, in UTC when the zone is known."""
        n = ((self._h * 60 + self._mi) * 60 + self._s) * 1000000 + self._us
        off = self.utcoffset()
        if off is not None:
            n -= off._total()
        return n

    def _both(self, other):
        if (self.utcoffset() is None) != (other.utcoffset() is None):
            raise TypeError("can't compare offset-naive and offset-aware times")

    def __hash__(self):
        return hash(self._count())

    def __eq__(self, other):
        if isinstance(other, time):
            if (self.utcoffset() is None) != (other.utcoffset() is None):
                return False
            return self._count() == other._count()
        return False

    def __lt__(self, other):
        if isinstance(other, time):
            self._both(other)
            return self._count() < other._count()
        if _plain(other):
            raise _no_order('<', self, other)
        return NotImplemented

    def __le__(self, other):
        if isinstance(other, time):
            self._both(other)
            return self._count() <= other._count()
        if _plain(other):
            raise _no_order('<=', self, other)
        return NotImplemented

    def __gt__(self, other):
        if isinstance(other, time):
            self._both(other)
            return self._count() > other._count()
        if _plain(other):
            raise _no_order('>', self, other)
        return NotImplemented

    def __ge__(self, other):
        if isinstance(other, time):
            self._both(other)
            return self._count() >= other._count()
        if _plain(other):
            raise _no_order('>=', self, other)
        return NotImplemented


class datetime(date):
    min = None
    max = None
    resolution = None

    @staticmethod
    def _pxx_new(cls, *a, **k):      # `datetime.__new__(cls, ..)` in a class over this one
        o = object.__new__(cls)
        datetime.__init__(o, *a, **k)
        return o

    def __init__(self, year, month, day, hour=0, minute=0, second=0, microsecond=0, tzinfo=None, *, fold=0):
        _check_date(year, month, day)
        _check_time(hour, minute, second, microsecond, fold)
        _check_zone(tzinfo)
        self._y = year
        self._m = month
        self._dd = day
        self._h = hour
        self._mi = minute
        self._s = second
        self._us = microsecond
        self._tz = tzinfo
        self._fold = fold

    @classmethod
    def now(cls, tz=None):
        ns = _time.time_ns()
        return _from_micro(cls, ns // 1000, tz)

    @classmethod
    def today(cls):
        return _from_micro(cls, _time.time_ns() // 1000, None)

    @classmethod
    def utcnow(cls):
        return _from_count(cls, _time.time_ns() // 1000, None)

    @classmethod
    def fromtimestamp(cls, timestamp, tz=None):
        return _from_micro(cls, _micro(timestamp), tz)

    @classmethod
    def utcfromtimestamp(cls, t):
        return _from_count(cls, _micro(t), None)

    @classmethod
    def combine(cls, date, time, tzinfo=True):
        return cls(date._y, date._m, date._dd, time._h, time._mi, time._s, time._us,
                   time._tz if tzinfo is True else tzinfo, fold=time._fold)

    @classmethod
    def fromisoformat(cls, s):
        if not isinstance(s, str):
            raise TypeError("fromisoformat: argument must be str")
        c = [0, 0, 0, 0]
        zone = None
        try:
            # the date ends where it cannot go on: 10 characters with dashes,
            # 8 without, and a week form with or without its day
            n = 10 if s[4:5] == "-" else 8
            if s[4:5] == "W" or s[5:6] == "W":
                n = 0
                while n < len(s) and (s[n].isdigit() or s[n] in "-W"):
                    n += 1
            y, m, d = _parse_iso_date(s[:n])
            if len(s) > n:
                if len(s) == n + 1:
                    raise ValueError("bad time")
                c, zone = _parse_iso_time(s[n + 1:])
        except ValueError:
            raise ValueError(f"Invalid isoformat string: {s!r}")
        return cls(y, m, d, c[0], c[1], c[2], c[3], zone)

    @classmethod
    def strptime(cls, date_string, format):
        c = _time._parse(date_string, format)
        zone = None
        if c[7] is not None:
            off = timedelta(0, c[7], c[8])
            zone = timezone(off) if c[9] is None else timezone(off, c[9])
            if not off and c[9] is None:
                zone = timezone.utc
        return cls(c[0], c[1], c[2], c[3], c[4], c[5], c[6], zone)

    @property
    def hour(self):
        return self._h

    @property
    def minute(self):
        return self._mi

    @property
    def second(self):
        return self._s

    @property
    def microsecond(self):
        return self._us

    @property
    def tzinfo(self):
        return self._tz

    @property
    def fold(self):
        return self._fold

    def utcoffset(self):
        return None if self._tz is None else self._tz.utcoffset(self)

    def tzname(self):
        return None if self._tz is None else self._tz.tzname(self)

    def dst(self):
        return None if self._tz is None else self._tz.dst(self)

    def date(self):
        return _plain_date(self._y, self._m, self._dd)

    def time(self):
        return _plain_time(self._h, self._mi, self._s, self._us, None, self._fold)

    def timetz(self):
        return _plain_time(self._h, self._mi, self._s, self._us, self._tz, self._fold)

    def _count(self):
        """Microseconds since the epoch, as if the wall clock were UTC."""
        n = (_to_ordinal(self._y, self._m, self._dd) - 719163) * 86400
        return (n + (self._h * 60 + self._mi) * 60 + self._s) * 1000000 + self._us

    def _utc_count(self):
        off = self.utcoffset()
        if off is None:
            return self._count()
        return self._count() - off._total()

    def timestamp(self):
        if self.utcoffset() is None:
            s = _local_seconds(self._y, self._m, self._dd, self._h, self._mi, self._s, self._fold)
            return s + self._us / 1000000
        return self._utc_count() / 1000000

    def astimezone(self, tz=None):
        if self.utcoffset() is None:
            n = _local_seconds(self._y, self._m, self._dd, self._h, self._mi, self._s,
                               self._fold) * 1000000 + self._us
        else:
            n = self._utc_count()
        if tz is None:
            tz = _local_zone(n // 1000000)
        return _from_count(datetime, n, tz) if self._tz is tz else tz.fromutc(_from_count(datetime, n, tz))

    def timetuple(self):
        dst = self.dst()
        flag = -1 if dst is None else (1 if dst else 0)
        return _time.struct_time((self._y, self._m, self._dd, self._h, self._mi, self._s, self.weekday(),
                                  _day_of_year(self._y, self._m, self._dd), flag))

    def utctimetuple(self):
        x = _from_count(datetime, self._utc_count(), None)
        return _time.struct_time((x._y, x._m, x._dd, x._h, x._mi, x._s, x.weekday(),
                                  _day_of_year(x._y, x._m, x._dd), 0))

    def isoformat(self, sep="T", timespec="auto"):
        return (f"{self._y:04d}-{self._m:02d}-{self._dd:02d}{sep}"
                + _clock_text(self._h, self._mi, self._s, self._us, timespec)
                + _offset_text(self.utcoffset(), ":"))

    def ctime(self):
        return self.strftime("%a %b %e %H:%M:%S ") + f"{self._y:04d}"

    def strftime(self, format):
        name = self.tzname()
        return _format(format, self._y, self._m, self._dd, self._h, self._mi, self._s, self._us,
                       self.utcoffset(), "" if name is None else name)

    def __format__(self, spec):
        if spec:
            return self.strftime(spec)
        return str(self)

    def replace(self, year=None, month=None, day=None, hour=None, minute=None, second=None,
                microsecond=None, tzinfo=True, *, fold=None):
        return datetime(self._y if year is None else year,
                        self._m if month is None else month,
                        self._dd if day is None else day,
                        self._h if hour is None else hour,
                        self._mi if minute is None else minute,
                        self._s if second is None else second,
                        self._us if microsecond is None else microsecond,
                        self._tz if tzinfo is True else tzinfo,
                        fold=self._fold if fold is None else fold)

    def __str__(self):
        return self.isoformat(" ")

    def __repr__(self):
        text = f"datetime.datetime({self._y}, {self._m}, {self._dd}, {self._h}, {self._mi}"
        if self._us:
            text += f", {self._s}, {self._us}"
        elif self._s:
            text += f", {self._s}"
        if self._tz is not None:
            text += f", tzinfo={self._tz!r}"
        if self._fold:
            text += ", fold=1"
        return text + ")"

    def _shift(self, delta, sign):
        s = self._h * 3600 + self._mi * 60 + self._s + sign * delta._s
        us = self._us + sign * delta._us
        s += us // 1000000
        us = us % 1000000
        n = _to_ordinal(self._y, self._m, self._dd) + sign * delta._d + s // 86400
        s = s % 86400
        if n < 1 or n > 3652059:
            raise OverflowError("date value out of range")
        y, m, d = _from_ordinal(n)
        return datetime(y, m, d, s // 3600, s // 60 % 60, s % 60, us, self._tz)

    def __sub__(self, other):
        if isinstance(other, timedelta):
            return self._shift(other, -1)
        if isinstance(other, datetime):
            if (self.utcoffset() is None) != (other.utcoffset() is None):
                raise TypeError("can't subtract offset-naive and offset-aware datetimes")
            if self._tz is other._tz:
                return timedelta(0, 0, self._count() - other._count())
            return timedelta(0, 0, self._utc_count() - other._utc_count())
        if _plain(other):
            raise _no_operator('-', self, other)
        return NotImplemented

    def _both(self, other):
        if (self.utcoffset() is None) != (other.utcoffset() is None):
            raise TypeError("can't compare offset-naive and offset-aware datetimes")

    def __hash__(self):
        return hash(self._utc_count())

    def __eq__(self, other):
        if isinstance(other, datetime):
            if (self.utcoffset() is None) != (other.utcoffset() is None):
                return False
            return self._utc_count() == other._utc_count()
        return False

    def __lt__(self, other):
        if isinstance(other, datetime):
            self._both(other)
            return self._utc_count() < other._utc_count()
        if _plain(other):
            raise _no_order('<', self, other)
        return NotImplemented

    def __le__(self, other):
        if isinstance(other, datetime):
            self._both(other)
            return self._utc_count() <= other._utc_count()
        if _plain(other):
            raise _no_order('<=', self, other)
        return NotImplemented

    def __gt__(self, other):
        if isinstance(other, datetime):
            self._both(other)
            return self._utc_count() > other._utc_count()
        if _plain(other):
            raise _no_order('>', self, other)
        return NotImplemented

    def __ge__(self, other):
        if isinstance(other, datetime):
            self._both(other)
            return self._utc_count() >= other._utc_count()
        if _plain(other):
            raise _no_order('>=', self, other)
        return NotImplemented


def _plain_date(y, m, d):
    return date(y, m, d)


def _plain_time(h, m, s, us, zone, fold):
    return time(h, m, s, us, zone, fold=fold)


def _micro(t):
    """Seconds since the epoch as whole microseconds, a tie to the even one."""
    if isinstance(t, float):
        a, b = t.as_integer_ratio()
        return _round_half_even(a * 1000000, b)
    return t * 1000000


def _from_count(cls, n, zone):
    """The wall clock n microseconds after 1970-01-01 00:00."""
    s = n // 1000000
    y, m, d = _from_ordinal(s // 86400 + 719163)
    r = s % 86400
    return cls(y, m, d, r // 3600, r // 60 % 60, r % 60, n % 1000000, zone)


def _from_micro(cls, n, zone):
    if zone is None:
        s = n // 1000000
        off = _local_offset(s)
        x = _from_count(cls, n + off * 1000000, None)
        back = _local_offset(s - 86400) - off
        if back > 0 and _local_offset(s - back) == off + back:
            x._fold = 1              # the second pass through a repeated hour
        return x
    return zone.fromutc(_from_count(cls, n, zone))


def _local_zone(seconds):
    t = _time.localtime(seconds)
    return timezone(timedelta(0, t.tm_gmtoff), t.tm_zone)


timedelta.min = timedelta(-999999999)
timedelta.max = timedelta(999999999, 86399, 999999)
timedelta.resolution = timedelta(0, 0, 1)
timezone.utc = timezone(timedelta(0))
timezone.min = timezone(timedelta(0, -86340))
timezone.max = timezone(timedelta(0, 86340))
date.min = date(1, 1, 1)
date.max = date(9999, 12, 31)
date.resolution = timedelta(1)
time.min = time(0, 0)
time.max = time(23, 59, 59, 999999)
time.resolution = timedelta(0, 0, 1)
datetime.min = datetime(1, 1, 1)
datetime.max = datetime(9999, 12, 31, 23, 59, 59, 999999)
datetime.resolution = timedelta(0, 0, 1)
UTC = timezone.utc
