# SPDX-License-Identifier: 0BSD
"""locale: number and money formats of the C locale and of en_US.

Another locale named in the environment can be selected with setlocale(c, '');
its numbers are written as the C locale writes them."""
import os
from typing import Any

__all__ = ["getlocale", "getdefaultlocale", "getpreferredencoding", "Error", "setlocale",
           "localeconv", "strcoll", "strxfrm", "str", "atof", "atoi", "format_string", "currency",
           "normalize", "LC_CTYPE", "LC_COLLATE", "LC_TIME", "LC_MONETARY", "LC_NUMERIC", "LC_ALL",
           "CHAR_MAX", "getencoding", "LC_MESSAGES"]

LC_CTYPE = 0
LC_NUMERIC = 1
LC_TIME = 2
LC_COLLATE = 3
LC_MONETARY = 4
LC_MESSAGES = 5
LC_ALL = 6
CHAR_MAX = 127
CODESET = 14

_CATEGORIES = ["LC_CTYPE", "LC_NUMERIC", "LC_TIME", "LC_COLLATE", "LC_MONETARY", "LC_MESSAGES",
               "", "LC_PAPER", "LC_NAME", "LC_ADDRESS", "LC_TELEPHONE", "LC_MEASUREMENT", "LC_IDENTIFICATION"]
_EACH = [0, 1, 2, 3, 4, 5, 7, 8, 9, 10, 11, 12]


class Error(Exception):
    pass


def _from_environment(category: int) -> Any:
    for name in ("LC_ALL", _CATEGORIES[category], "LANG"):
        value = os.environ.get(name)
        if value:
            return value
    return "C"


# CPython sets LC_CTYPE from the environment when it starts
_now: Any = [_from_environment(0)] + ["C"] * 12


def _known(name: Any) -> bool:
    if name in ("C", "POSIX"):
        return True
    base, dot, charset = name.partition(".")
    return base in ("C", "en_US") and charset.lower().replace("-", "") in ("utf8", "")


def _shown() -> Any:
    if all([_now[i] == _now[0] for i in _EACH]):
        return _now[0]
    return ";".join([_CATEGORIES[i] + "=" + _now[i] for i in _EACH])


def setlocale(category: Any, locale: Any = None) -> Any:
    if not isinstance(category, int) or category < 0 or category > 12:
        raise Error("unsupported locale setting")
    if locale is not None:
        if isinstance(locale, tuple):
            language, encoding = locale
            locale = (language or "C") + ("." + encoding if encoding else "")
        which = _EACH if category == LC_ALL else [category]
        if "=" in locale:
            for part in locale.split(";"):
                name, eq, value = part.partition("=")
                if name in _CATEGORIES and _CATEGORIES.index(name) in which:
                    _now[_CATEGORIES.index(name)] = value
        else:
            if locale != "" and not _known(locale) and locale not in [_from_environment(c) for c in _EACH]:
                raise Error("unsupported locale setting")
            for c in which:
                value = locale if locale != "" else _from_environment(c)
                _now[c] = "C" if value == "POSIX" else value
    if category == LC_ALL:
        return _shown()
    return _now[category]


def _split(name: Any) -> tuple:
    if name in ("C", "POSIX"):
        return None, None
    base, dot, charset = name.partition(".")
    if not dot:
        return base, "ISO8859-1"
    if charset.lower().replace("-", "") == "utf8":
        charset = "UTF-8"
    return base, charset


def getlocale(category: Any = LC_CTYPE) -> tuple:
    if category == LC_ALL and ";" in _shown():
        raise TypeError("category LC_ALL is not supported")
    return _split(_now[0 if category == LC_ALL else category])


def getdefaultlocale(envvars: Any = ("LC_ALL", "LC_CTYPE", "LANG", "LANGUAGE")) -> tuple:
    for name in envvars:
        value = os.environ.get(name)
        if value:
            return _split(value.split(":")[0] if name == "LANGUAGE" else value)
    return None, None


def getencoding() -> Any:
    return "UTF-8"


def getpreferredencoding(do_setlocale: Any = True) -> Any:
    return "UTF-8"


def normalize(localename: Any) -> Any:
    base, dot, charset = localename.partition(".")
    if base in ("C", "POSIX"):
        return "C.UTF-8" if charset.lower().replace("-", "") == "utf8" else "C"
    language, bar, country = base.partition("_")
    if bar:
        base = language.lower() + "_" + country.upper()
    if not dot:
        return base + ".ISO8859-1" if bar else localename
    if charset.lower().replace("-", "") == "utf8":
        charset = "UTF-8"
    return base + "." + charset


def nl_langinfo(key: Any) -> Any:
    if key == CODESET:
        return "UTF-8"
    raise ValueError("unsupported langinfo constant")


def _us(category: int) -> bool:
    return _now[category].startswith("en_US")


def localeconv() -> dict:
    money = _us(LC_MONETARY)
    number = _us(LC_NUMERIC)
    d: Any = {"int_curr_symbol": "USD " if money else "",
              "currency_symbol": "$" if money else "",
              "mon_decimal_point": "." if money else "",
              "mon_thousands_sep": "," if money else "",
              "mon_grouping": [3, 0] if money else [],
              "positive_sign": "",
              "negative_sign": "-" if money else ""}
    for name, value in (("int_frac_digits", 2), ("frac_digits", 2), ("p_cs_precedes", 1),
                        ("p_sep_by_space", 0), ("n_cs_precedes", 1), ("n_sep_by_space", 0),
                        ("p_sign_posn", 1), ("n_sign_posn", 1)):
        d[name] = value if money else CHAR_MAX
    d["decimal_point"] = "."
    d["thousands_sep"] = "," if number else ""
    d["grouping"] = [3, 0] if number else []
    return d


def _group(digits: Any, sep: Any) -> Any:
    out = ""
    while len(digits) > 3:
        out = sep + digits[-3:] + out
        digits = digits[:-3]
    return digits + out


def _localize(text: Any, grouping: Any, monetary: Any) -> Any:
    """a formatted number with the thousands separated, its width kept"""
    sep = "," if _us(LC_MONETARY if monetary else LC_NUMERIC) else ""
    if not grouping or sep == "":
        return text
    start = 0
    while start < len(text) and not text[start].isdigit():
        start += 1
    end = start
    while end < len(text) and text[end].isdigit():
        end += 1
    grouped = _group(text[start:end], sep)
    more = len(grouped) - (end - start)
    head = text[:start]
    tail = text[end:]
    while more > 0 and head.startswith(" "):
        head = head[1:]
        more -= 1
    while more > 0 and tail.endswith(" "):
        tail = tail[:-1]
        more -= 1
    return head + grouped + tail


def format_string(f: Any, val: Any, grouping: Any = False, monetary: Any = False) -> Any:
    values: Any = val
    named = hasattr(val, "keys")
    if not named and not isinstance(val, tuple):
        values = (val,)
    out = []
    at = 0
    used = 0
    n = len(f)
    while at < n:
        p = f.find("%", at)
        if p < 0:
            break
        out.append(f[at:p])
        e = p + 1
        if e < n and f[e] == "(":
            e = f.find(")", e) + 1
        stars = 0
        while e < n and f[e] in "#0- +*.0123456789hlL":
            if f[e] == "*":
                stars += 1
            e += 1
        spec = f[p:e + 1]
        kind = f[e:e + 1]
        if kind == "%":
            out.append("%")
        else:
            if named:
                piece = spec % val
            else:
                piece = spec % tuple(values[used:used + stars + 1])
                used += stars + 1
            if kind and kind in "eEfFgGdiu":
                piece = _localize(piece, grouping, monetary)
            out.append(piece)
        at = e + 1
    out.append(f[at:])
    return "".join(out)


def currency(val: Any, symbol: Any = True, grouping: Any = False, international: Any = False) -> Any:
    if not _us(LC_MONETARY):
        raise ValueError("Currency formatting is not possible using the 'C' locale.")
    s = _localize("%.2f" % abs(val), grouping, True)
    if symbol:
        s = ("USD " if international else "$") + s
    return ("-" if val < 0 else "") + s


def delocalize(string: Any) -> Any:
    return string.replace(",", "") if _us(LC_NUMERIC) else string


def localize(string: Any, grouping: Any = False, monetary: Any = False) -> Any:
    return _localize(string, grouping, monetary)


def atof(string: Any, func: Any = float) -> Any:
    return func(delocalize(string))


def atoi(string: Any) -> int:
    return int(delocalize(string))


def strcoll(a: Any, b: Any) -> int:
    return (a > b) - (a < b)


def strxfrm(string: Any) -> Any:
    return string


def str(val: Any) -> Any:
    return "%.12g" % val
