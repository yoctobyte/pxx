# SPDX-License-Identifier: 0BSD
"""zoneinfo: time zones from the system's TZif files."""
from typing import Any
import os
import struct
import bisect
from datetime import tzinfo, timedelta, datetime

__all__ = ["ZoneInfo", "available_timezones", "ZoneInfoNotFoundError", "InvalidTZPathWarning", "TZPATH", "reset_tzpath"]

_DEFAULT = ("/usr/share/zoneinfo", "/usr/lib/zoneinfo", "/usr/share/lib/zoneinfo", "/etc/zoneinfo")


class ZoneInfoNotFoundError(KeyError):
    pass


class InvalidTZPathWarning(RuntimeWarning):
    pass


def _env_path() -> Any:
    v: Any = os.environ.get("PYTHONTZPATH")
    if v is None:
        return _DEFAULT
    return tuple([p for p in v.split(":") if os.path.isabs(p)])


TZPATH: Any = _env_path()
_cache: Any = {}


def reset_tzpath(to: Any = None) -> None:
    global TZPATH
    if to is None:
        TZPATH = _env_path()
        return
    if isinstance(to, (str, bytes)):
        raise TypeError("tzpath must be a list or tuple, not %s: %r" % (type(to), to))
    for p in to:
        if not os.path.isabs(p):
            raise ValueError("Paths should be absolute but found the following relative paths:\n    " + str(p))
    TZPATH = tuple(to)


def _check_key(key: Any) -> None:
    if os.path.isabs(key):
        raise ValueError("ZoneInfo keys may not be absolute paths, got: " + key)
    if os.path.normpath(key) == key and (key.startswith("..") or key == "."):
        raise ValueError("ZoneInfo keys must refer to subdirectories of TZPATH, got: " + key)
    if os.path.normpath(key) != key:
        raise ValueError("ZoneInfo keys must be normalized relative paths, got: " + key)


def available_timezones() -> Any:
    found: Any = set()
    for root in TZPATH:
        for folder, dirs, files in os.walk(root):
            if folder == root:
                for skip in ("right", "posix"):
                    if skip in dirs:
                        dirs.remove(skip)
            for name in files:
                full = os.path.join(folder, name)
                key = os.path.relpath(full, root)
                if key in found or key == "posixrules":
                    continue
                try:
                    with open(full, "rb") as f:
                        if f.read(4) == b"TZif":
                            found.add(key)
                except OSError:
                    pass
    return found


def _days_before_year(y: int) -> int:
    y = y - 1
    return y * 365 + y // 4 - y // 100 + y // 400


def _leap(y: int) -> bool:
    return y % 4 == 0 and (y % 100 != 0 or y % 400 == 0)


_MONTH = [0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334, 365]
_EPOCH_DAYS = 719162


def _month_start(y: int, m: int) -> int:
    n = _MONTH[m - 1]
    if m > 2 and _leap(y):
        n = n + 1
    return n


class _Rule:
    """One transition day of a POSIX TZ string, as local seconds since 1970."""

    def __init__(self, text: str):
        parts = text.split("/")
        day = parts[0]
        self.time = 7200
        if len(parts) > 1:
            self.time = _hms(parts[1])
        self.kind = 0
        self.m = 0
        self.w = 0
        self.d = 0
        if day.startswith("M"):
            nums = day[1:].split(".")
            self.kind = 2
            self.m = int(nums[0])
            self.w = int(nums[1])
            self.d = int(nums[2])
        elif day.startswith("J"):
            self.kind = 1
            self.d = int(day[1:])
        else:
            self.d = int(day)

    def at(self, year: int) -> int:
        base = _days_before_year(year) - _EPOCH_DAYS
        if self.kind == 0:
            n = base + self.d
        elif self.kind == 1:
            n = base + self.d - 1
            if _leap(year) and self.d >= 60:
                n = n + 1
        else:
            first = base + _month_start(year, self.m)
            # 1970-01-01 was a Thursday (4 with Sunday 0)
            wd = (first + 4) % 7
            n = first + (self.d - wd) % 7 + (self.w - 1) * 7
            if self.m == 12:
                end = _days_before_year(year + 1) - _EPOCH_DAYS
            else:
                end = base + _month_start(year, self.m + 1)
            if n >= end:
                n = n - 7
        return n * 86400 + self.time


def _hms(text: str) -> int:
    sign = 1
    if text[:1] in ("+", "-"):
        if text[0] == "-":
            sign = -1
        text = text[1:]
    total = 0
    unit = 3600
    for p in text.split(":"):
        total = total + int(p) * unit
        unit = unit // 60
    return sign * total


def _abbr(text: str, i: int) -> Any:
    if text[i] == "<":
        j = text.index(">", i)
        return text[i + 1:j], j + 1
    j = i
    while j < len(text) and text[j].isalpha():
        j = j + 1
    if j == i:
        raise ValueError("Malformed TZ string: " + text)
    return text[i:j], j


def _offset(text: str, i: int) -> Any:
    j = i
    while j < len(text) and (text[j].isdigit() or text[j] in "+-:"):
        j = j + 1
    return -_hms(text[i:j]), j


class ZoneInfo(tzinfo):
    def __new__(cls, key: Any):
        z: Any = _cache.get(key)
        if z is None:
            z = object.__new__(cls)
            z._setup(key)
            _cache[key] = z
        return z

    def _setup(self, key: Any) -> None:
        self.key: Any = key
        self._utc: Any = []        # transitions, UTC seconds
        self._idx: Any = []        # the type after each
        self._types: Any = []      # (utcoffset, dst, abbreviation)
        self._first: Any = None    # the type before the first transition
        self._local0: Any = []     # the transitions in local time, fold 0 and 1
        self._local1: Any = []
        self._std: Any = None      # the rule after the last transition
        self._dst: Any = None
        self._start: Any = None
        self._end: Any = None
        self._name: Any = key
        if key is not None:
            _check_key(key)
            data: Any = None
            for root in TZPATH:
                p = os.path.join(root, key)
                if os.path.isfile(p):
                    with open(p, "rb") as f:
                        data = f.read()
                    break
            if data is None:
                raise ZoneInfoNotFoundError("No time zone found with key " + str(key))
            self._load(data)

    @classmethod
    def no_cache(cls, key: Any) -> Any:
        z: Any = object.__new__(cls)
        z._setup(key)
        return z

    @classmethod
    def from_file(cls, fobj: Any, key: Any = None) -> Any:
        z: Any = object.__new__(cls)
        z._setup(None)
        z.key = key
        z._name = repr(fobj)
        z._load(fobj.read())
        return z

    @classmethod
    def clear_cache(cls, *, only_keys: Any = None) -> None:
        if only_keys is None:
            _cache.clear()
            return
        for k in only_keys:
            _cache.pop(k, None)

    def _load(self, data: Any) -> None:
        if data[:4] != b"TZif":
            raise ValueError("Invalid TZif file: magic not found")
        at = 0
        wide = 4
        head: Any = struct.unpack(">6l", data[20:44])
        if data[4:5] >= b"2":
            isut, isstd, leap, ntime, ntype, nchar = head
            at = 44 + ntime * 5 + ntype * 6 + nchar + leap * 8 + isstd + isut
            head = struct.unpack(">6l", data[at + 20:at + 44])
            wide = 8
        isut, isstd, leap, ntime, ntype, nchar = head
        p = at + 44
        self._utc = list(struct.unpack(">%d%s" % (ntime, "q" if wide == 8 else "l"), data[p:p + ntime * wide]))
        p += ntime * wide
        self._idx = list(data[p:p + ntime])
        p += ntime
        raw: Any = []
        for i in range(ntype):
            raw.append(struct.unpack(">lbb", data[p + i * 6:p + i * 6 + 6]))
        p += ntype * 6
        chars: Any = data[p:p + nchar]
        p += nchar + leap * (wide + 4) + isstd + isut
        offs: Any = [r[0] for r in raw]
        isdst: Any = [r[1] for r in raw]
        dsts: Any = self._saving(offs, isdst)
        self._types = []
        for i in range(ntype):
            a = raw[i][2]
            z = chars.index(b"\0", a)
            self._types.append((timedelta(seconds=offs[i]), timedelta(seconds=dsts[i]), chars[a:z].decode()))
        # before the first transition: the first standard type
        first = 0
        for i in range(ntype):
            if not isdst[i]:
                first = i
                break
        if ntype:
            self._first = self._types[first]
        prev = offs[first] if ntype else 0
        for i in range(ntime):
            now = offs[self._idx[i]]
            t = self._utc[i]
            # a wall time is after the change once it is past both readings
            # (fold 0), or past the earlier one (fold 1)
            self._local0.append(t + max(prev, now))
            self._local1.append(t + min(prev, now))
            prev = now
        if wide == 8:
            tail: Any = data[p:].split(b"\n")
            if len(tail) > 1 and tail[1]:
                self._posix(tail[1].decode())

    def _saving(self, offs: Any, isdst: Any) -> Any:
        """The dst() of each type: its distance from the standard time beside it."""
        out: Any = [0] * len(offs)
        idx: Any = self._idx
        n = len(idx)
        for i in range(1, n):
            k = idx[i]
            if isdst[k] and not out[k]:
                c = idx[i - 1]
                if not isdst[c]:
                    out[k] = offs[k] - offs[c]
                if not out[k] and i + 1 < n:
                    c = idx[i + 1]
                    if not isdst[c]:
                        out[k] = offs[k] - offs[c]
        for k in range(len(offs)):
            if isdst[k] and not out[k]:
                out[k] = 3600
        return out

    def _posix(self, text: str) -> None:
        comma = text.split(",")
        zone = comma[0]
        name, i = _abbr(zone, 0)
        off, i = _offset(zone, i)
        self._std = (timedelta(seconds=off), timedelta(0), name)
        if i >= len(zone):
            return
        dname, i = _abbr(zone, i)
        doff = off + 3600
        if i < len(zone):
            doff, i = _offset(zone, i)
        self._dst = (timedelta(seconds=doff), timedelta(seconds=doff - off), dname)
        self._start = _Rule(comma[1])
        self._end = _Rule(comma[2])

    def _after(self, year: int, wall: Any, fold: Any) -> Any:
        """The rule's answer for a wall time past the last transition."""
        if self._dst is None:
            return self._std
        start = self._start.at(year)
        end = self._end.at(year)
        diff = int(self._dst[1].total_seconds())
        # the gap after start belongs to the earlier reading with fold 0
        if diff >= 0:
            s = start if fold else start + diff
            e = end - diff if fold else end
        else:
            s = start + diff if fold else start
            e = end if fold else end - diff
        if s < e:
            on = s <= wall < e
        else:
            on = not (e <= wall < s)
        return self._dst if on else self._std

    def _find(self, dt: Any) -> Any:
        if dt is None:
            if self._dst is None and not self._utc:
                return self._std if self._std is not None else self._first
            if self._dst is None and self._std is not None and len(self._types) == 1:
                return self._std
            return (None, None, None)
        days = dt.toordinal() - 719163
        wall = days * 86400 + dt.hour * 3600 + dt.minute * 60 + dt.second
        fold = dt.fold
        table: Any = self._local1 if fold else self._local0
        i = bisect.bisect_right(table, wall)
        if i >= len(table) and self._std is not None:
            return self._after(dt.year, wall, fold)
        if i == 0:
            return self._first
        return self._types[self._idx[i - 1]]

    def utcoffset(self, dt: Any) -> Any:
        return self._find(dt)[0]

    def dst(self, dt: Any) -> Any:
        return self._find(dt)[1]

    def tzname(self, dt: Any) -> Any:
        return self._find(dt)[2]

    def fromutc(self, dt: Any) -> Any:
        if dt.tzinfo is not self:
            raise ValueError("fromutc: dt.tzinfo is not self")
        utc = (dt.toordinal() - 719163) * 86400 + dt.hour * 3600 + dt.minute * 60 + dt.second
        n = len(self._utc)
        i = bisect.bisect_right(self._utc, utc)
        fold = 0
        now: Any = None
        if i >= n and self._std is not None:
            now = self._std
            if self._dst is not None:
                so = int(self._std[0].total_seconds())
                do = int(self._dst[0].total_seconds())
                year = (dt + self._std[0]).year
                start = self._start.at(year) - so
                end = self._end.at(year) - do
                if start < end:
                    on = start <= utc < end
                else:
                    on = not (end <= utc < start)
                if on:
                    now = self._dst
                # the hour after the clock went back is the second one
                back = end if do > so else start
                if back <= utc < back + abs(do - so):
                    fold = 1
            elif n:
                before = self._types[self._idx[n - 2]] if n > 1 else self._first
                gone = before[0].total_seconds() - now[0].total_seconds()
                if utc - self._utc[n - 1] < gone:
                    fold = 1
        elif i == 0:
            now = self._first
        else:
            now = self._types[self._idx[i - 1]]
            before = self._types[self._idx[i - 2]] if i > 1 else self._first
            gone = before[0].total_seconds() - now[0].total_seconds()
            if utc - self._utc[i - 1] < gone:
                fold = 1
        return (dt + now[0]).replace(fold=fold)

    def __str__(self) -> str:
        return str(self.key) if self.key is not None else self.__repr__()

    def __repr__(self) -> str:
        if self.key is not None:
            return "zoneinfo.ZoneInfo(key=%r)" % (self.key,)
        return "zoneinfo.ZoneInfo.from_file(%s)" % (self._name,)
