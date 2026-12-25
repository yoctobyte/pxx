# SPDX-License-Identifier: 0BSD
# email.utils: addresses, dates, and the RFC 2231 way of writing parameters.
import datetime
import os
import random
import re
import socket
import time
from typing import Any

import urllib.parse

__all__ = ["collapse_rfc2231_value", "decode_params", "decode_rfc2231", "encode_rfc2231",
           "formataddr", "formatdate", "format_datetime", "getaddresses", "make_msgid",
           "mktime_tz", "parseaddr", "parsedate", "parsedate_tz", "parsedate_to_datetime",
           "unquote", "localtime"]

_DAYS: list = ["Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"]
_MONTHS: list = ["Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"]
_LONG: list = ["january", "february", "march", "april", "may", "june", "july", "august",
               "september", "october", "november", "december"]
_ZONES: dict = {"UT": 0, "UTC": 0, "GMT": 0, "Z": 0, "AST": -400, "ADT": -300, "EST": -500,
                "EDT": -400, "CST": -600, "CDT": -500, "MST": -700, "MDT": -600, "PST": -800,
                "PDT": -700}


def quote(s: str) -> str:
    return s.replace("\\", "\\\\").replace('"', '\\"')


def unquote(s: str) -> str:
    if len(s) > 1:
        if s[0] == '"' and s[-1] == '"':
            return s[1:-1].replace("\\\\", "\\").replace('\\"', '"')
        if s[0] == "<" and s[-1] == ">":
            return s[1:-1]
    return s


# ---- dates


def _stamp(y: int, mon: int, d: int, h: int, mi: int, s: int, wd: int, zone: str) -> str:
    return "%s, %02d %s %04d %02d:%02d:%02d %s" % (_DAYS[wd], d, _MONTHS[mon - 1], y, h, mi, s, zone)


def _zone(seconds: int) -> str:
    sign = "+"
    if seconds < 0:
        sign = "-"
        seconds = -seconds
    return "%s%02d%02d" % (sign, seconds // 3600, seconds // 60 % 60)


def format_datetime(dt: Any, usegmt: Any = False) -> str:
    off = dt.utcoffset()
    if usegmt:
        if off is None or dt.tzinfo is not datetime.timezone.utc:
            raise ValueError("usegmt option requires a UTC datetime")
        zone = "GMT"
    elif off is None:
        zone = "-0000"
    else:
        zone = _zone(int(off.total_seconds()))
    return _stamp(dt.year, dt.month, dt.day, dt.hour, dt.minute, dt.second, dt.weekday(), zone)


def formatdate(timeval: Any = None, localtime: Any = False, usegmt: Any = False) -> str:
    if timeval is None:
        timeval = time.time()
    if localtime:
        t: Any = time.localtime(timeval)
        zone = _zone(t.tm_gmtoff)
    else:
        t = time.gmtime(timeval)
        zone = "GMT" if usegmt else "-0000"
    return _stamp(t.tm_year, t.tm_mon, t.tm_mday, t.tm_hour, t.tm_min, t.tm_sec, t.tm_wday, zone)


def localtime(dt: Any = None) -> Any:
    if dt is None:
        dt = datetime.datetime.now(datetime.timezone.utc)
    return dt.astimezone()


def _month(w: str) -> int:
    w = w.lower()
    for i in range(12):
        if w == _LONG[i] or w == _LONG[i][:3]:
            return i + 1
    return 0


def _parts(data: Any) -> Any:
    """[y, mon, d, h, mi, s, 0, 1, -1, zone], the zone None when none is given."""
    if not data:
        return None
    words: list = str(data).split()
    if not words:
        return None
    if words[0][-1] == "," or words[0].lower()[:3] in ("mon", "tue", "wed", "thu", "fri", "sat", "sun"):
        first: str = words[0]
        i = first.rfind(",")
        words = words[1:]
        if i >= 0 and i + 1 < len(first):
            words.insert(0, first[i + 1:])
    else:
        i = words[0].rfind(",")
        if i >= 0:
            words[0] = words[0][i + 1:]
    if len(words) == 3:
        three: list = words[0].split("-")
        if len(three) == 3:
            words = three + words[1:]
    if len(words) == 4:
        i = words[3].find("+")
        if i < 0:
            i = words[3].find("-")
        if i > 0:
            words[3:] = [words[3][:i], words[3][i:]]
        else:
            words.append("")
    if len(words) < 5:
        return None
    day: str = words[0]
    mon: str = words[1]
    year: str = words[2]
    clock: str = words[3]
    zone: str = words[4]
    if not (day and mon and year):
        return None
    m = _month(mon)
    if not m:
        day, mon = mon, day
        m = _month(mon)
        if not m:
            return None
    if day[-1] == ",":
        day = day[:-1]
    if ":" in year:
        year, clock = clock, year
    if year[-1:] == ",":
        year = year[:-1]
        if not year:
            return None
    if not year[:1].isdigit():
        year, zone = zone, year
    if clock[-1:] == ",":
        clock = clock[:-1]
    hms: list = clock.split(":")
    if len(hms) == 1 and "." in clock:
        hms = clock.split(".")
    if len(hms) == 2:
        hms.append("0")
    if len(hms) != 3:
        return None
    try:
        y = int(year)
        d = int(day)
        h = int(hms[0])
        mi = int(hms[1])
        s = int(hms[2])
    except ValueError:
        return None
    if y < 100:
        y += 1900 if y > 68 else 2000
    off: Any = None
    zone = zone.upper()
    if zone in _ZONES:
        off = _ZONES[zone]
    else:
        try:
            off = int(zone)
        except ValueError:
            pass
        if off == 0 and zone.startswith("-"):
            off = None
    if off is not None and off != 0:
        n: int = off
        sign = 1
        if n < 0:
            sign = -1
            n = -n
        off = sign * (n // 100 * 3600 + n % 100 * 60)
    return [y, m, d, h, mi, s, 0, 1, -1, off]


def parsedate_tz(data: Any) -> Any:
    p: Any = _parts(data)
    if p is None:
        return None
    if p[9] is None:
        p[9] = 0
    return tuple(p)


def parsedate(data: Any) -> Any:
    p: Any = _parts(data)
    if p is None:
        return None
    return tuple(p[:9])


def mktime_tz(data: Any) -> Any:
    if data[9] is None:
        return time.mktime(tuple(data[:8]) + (-1,))
    days = datetime.date(data[0], data[1], 1).toordinal() - 719163 + data[2] - 1
    return days * 86400 + data[3] * 3600 + data[4] * 60 + data[5] - data[9]


def parsedate_to_datetime(data: Any) -> Any:
    p: Any = _parts(data)
    if p is None:
        raise ValueError('Invalid date value or format "%s"' % str(data))
    if p[9] is None:
        return datetime.datetime(p[0], p[1], p[2], p[3], p[4], p[5])
    return datetime.datetime(p[0], p[1], p[2], p[3], p[4], p[5],
                             tzinfo=datetime.timezone(datetime.timedelta(seconds=p[9])))


# ---- addresses


def _tokens(s: str) -> list:
    """[kind, text]: 'q' a quoted string, 'c' a comment, 'd' a [domain], 'a' a run
    of other characters, ' ' space, and each of <>,:;@. on its own."""
    out: list = []
    i = 0
    n = len(s)
    while i < n:
        c = s[i]
        if c in " \t\r\n":
            while i < n and s[i] in " \t\r\n":
                i += 1
            out.append([" ", " "])
        elif c == '"' or c == "[":
            end = '"' if c == '"' else "]"
            t = ""
            i += 1
            while i < n and s[i] != end:
                if s[i] == "\\" and i + 1 < n:
                    i += 1
                t += s[i]
                i += 1
            i += 1
            if c == '"':
                out.append(["q", t])
            else:
                out.append(["d", "[" + t + "]"])
        elif c == "(":
            depth = 1
            t = ""
            i += 1
            while i < n:
                if s[i] == "\\" and i + 1 < n:
                    i += 1
                elif s[i] == "(":
                    depth += 1
                elif s[i] == ")":
                    depth -= 1
                    if depth == 0:
                        break
                t += s[i]
                i += 1
            i += 1
            out.append(["c", t])
        elif c in "<>,:;@.":
            out.append([c, c])
            i += 1
        else:
            b = i
            while i < n and s[i] not in ' \t\r\n"[(<>,:;@.':
                i += 1
            if i == b:
                i += 1
            out.append(["a", s[b:i]])
    return out


def _spec(toks: list) -> str:
    """local@domain out of the tokens of one: space goes, a quoted part keeps its quotes."""
    out = ""
    at = False
    for k, t in toks:
        if k == "q":
            out += '"' + quote(t) + '"'
        elif k == "@":
            at = True
            out += "@"
        elif k in "ad.":
            out += t
    return out


def _one(toks: list) -> Any:
    """(name, address) of the tokens between two commas."""
    lt = -1
    for i in range(len(toks)):
        if toks[i][0] == "<":
            lt = i
            break
    notes: list = [t for k, t in (toks if lt < 0 else toks[:lt]) if k == "c"]
    if lt >= 0:
        inner: list = []
        for x in toks[lt + 1:]:
            if x[0] == ">":
                break
            if x[0] == "<":
                return ("", "")
            inner.append(x)
        # <@route,@route:local@domain>
        for i in range(len(inner)):
            if inner[i][0] == ":":
                inner = inner[i + 1:]
                break
        words: list = []
        glue = False
        for k, t in toks[:lt]:
            if k == " " or k == "c":
                glue = False
            else:
                if k == "." and words:
                    words[-1] += t
                    glue = True
                    continue
                if glue:
                    words[-1] += t
                else:
                    words.append(t)
                glue = False
        name = " ".join(words)
        if notes:
            name = (name + " (" + " ".join(notes) + ")") if name else " ".join(notes)
        return (name, _spec(inner))
    if not any([k in "aqd" for k, t in toks]):
        return None
    return (" ".join(notes), _spec(toks))


def _all(s: str) -> list:
    out: list = []
    cur: list = []
    angle = False
    closed = False              # behind the ; of a group
    toks: list = _tokens(s)
    toks.append([",", ""])
    for x in toks:
        k: str = x[0]
        if k == "<":
            angle = True
        elif k == ">":
            angle = False
        elif not x[1]:
            angle = False           # the end
        if (k == "," or k == ";") and not angle:
            one: Any = _one(cur)
            if one is not None:
                out.append(one)
            elif k == "," and x[1] and not closed:
                out.append(("", ""))
            closed = k == ";"
            cur = []
        elif k == ":" and not angle:
            cur = []                    # the name of a group
        else:
            cur.append(x)
    return out


def _fits(s: str) -> bool:
    """Is it one address or a list of them as written: nothing between them left out?"""
    depth = 0
    quoted = False
    i = 0
    while i < len(s):
        c = s[i]
        if c == "\\":
            i += 1
        elif c == '"' and depth == 0:
            quoted = not quoted
        elif not quoted:
            if c == "(":
                depth += 1
            elif c == ")":
                depth -= 1
                if depth < 0:
                    return False
        i += 1
    return depth == 0 and not quoted


def getaddresses(fieldvalues: Any, *, strict: bool = True) -> list:
    out: list = []
    for v in fieldvalues:
        s: str = str(v)
        got: list = _all(s)
        if strict:
            if not _fits(s):
                got = [("", "")]
            else:
                got = [("", "") if "[" in x[1] else x for x in got]
                bare = re.sub(r'"(?:[^"\\]|\\.)*"', "", s)
                if len(got) != 1 + bare.count(",") or any([x[1].count("@") > 1 for x in got]):
                    got = [("", "")]
        if not got:
            got = [("", "")]
        out += got
    return out


def parseaddr(addr: Any, *, strict: bool = True) -> tuple:
    if isinstance(addr, list):
        addr = addr[0]
    if not isinstance(addr, str):
        return ("", "")
    got: list = getaddresses([addr], strict=strict)
    if not got or (strict and len(got) > 1):
        return ("", "")
    return got[0]


def formataddr(pair: Any, charset: Any = "utf-8") -> str:
    name, address = pair
    address.encode("ascii")
    if not name:
        return address
    try:
        name.encode("ascii")
    except UnicodeEncodeError:
        import email_header
        return "%s <%s>" % (email_header.encode_word(name, str(charset)), address)
    q = '"' if re.search(r'[][\\()<>@,:;".]', name) else ""
    return "%s%s%s <%s>" % (q, re.sub(r'([\\"])', r"\\\1", name), q, address)


def make_msgid(idstring: Any = None, domain: Any = None) -> str:
    if domain is None:
        domain = socket.getfqdn()
    tail = "" if idstring is None else "." + idstring
    return "<%d.%d.%d%s@%s>" % (int(time.time() * 100), os.getpid(), random.getrandbits(64), tail, domain)


# ---- RFC 2231


def decode_rfc2231(s: str) -> Any:
    """charset'language'text -> its three parts, (None, None, s) for another."""
    three: list = s.split("'", 2)
    if len(three) <= 2:
        return (None, None, s)
    return three


def encode_rfc2231(s: str, charset: Any = None, language: Any = None) -> str:
    s = urllib.parse.quote(s, safe="", encoding=charset or "ascii")
    if charset is None and language is None:
        return s
    return "%s'%s'%s" % (charset, language or "", s)


def decode_params(params: list) -> list:
    """Join the pieces of `name*0*=..; name*1=..` and undo their %XX: a value written
    that way becomes (charset, language, text)."""
    out: list = [params[0]]
    pieces: dict = {}
    for name, value in params[1:]:
        coded = name.endswith("*")
        value = unquote(value)
        plain: str = name[:-1] if coded else name
        at = 0
        num: Any = None
        m = re.match(r"^(\w+)\*([0-9]+)$", plain)
        if m:
            plain = m.group(1)
            num = int(m.group(2))
        elif not coded or not re.match(r"^\w+$", plain):
            out.append((name, '"%s"' % quote(value)))
            continue
        pieces.setdefault(plain, []).append((num, value, coded))
    for name, got in pieces.items():
        got.sort(key=lambda x: -1 if x[0] is None else x[0])
        coded = False
        text = ""
        for num, value, c in got:
            if c:
                value = urllib.parse.unquote(value, encoding="latin-1")
                coded = True
            text += value
        if coded:
            cs, lang, rest = decode_rfc2231(text)
            out.append((name, (cs, lang, '"%s"' % quote(rest))))
        else:
            out.append((name, '"%s"' % quote(text)))
    return out


def collapse_rfc2231_value(value: Any, errors: str = "replace", fallback_charset: str = "us-ascii") -> str:
    if not isinstance(value, tuple) or len(value) != 3:
        return unquote(value)
    cs, lang, text = value
    if cs is None:
        cs = fallback_charset
    raw = text.encode("latin-1", "replace")
    try:
        return raw.decode(cs, errors)
    except LookupError:
        return unquote(text)
