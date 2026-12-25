# SPDX-License-Identifier: 0BSD
# http.cookies: writing Set-Cookie headers and reading Cookie headers.
import re
import time
from typing import Any
from urllib.parse import quote

__all__ = ["CookieError", "BaseCookie", "SimpleCookie"]

_TOKEN = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789!#$%&'*+-.^_`|~:"
_PLAIN = _TOKEN + " ()/<=>?@[]{}"
_NAMES: dict = {"expires": "expires", "path": "Path", "comment": "Comment", "domain": "Domain",
                "max-age": "Max-Age", "secure": "Secure", "httponly": "HttpOnly",
                "version": "Version", "samesite": "SameSite", "partitioned": "Partitioned"}
_FLAGS = ("secure", "httponly", "partitioned")
_DAYS = ("Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun")
_MONTHS = ("Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec")

# name, then perhaps = and a value: quoted, a date with its comma, or a word
_PAIR: Any = re.compile(
    r"\s*([\w\d!#%&'~_`><@,:/\$\*\+\-\.\^\|\)\(\?\}\{\=]+?)"
    r"(\s*=\s*(\"(?:[^\\\"]|\\.)*\"|\w{3},\s[\w\d\s-]{9,11}\s[\d:]{8}\sGMT|"
    r"[\w\d!#%&'~_`><@,:/\$\*\+\-\.\^\|\)\(\?\}\{\=\[\]]*))?\s*(\s+|;|$)", re.ASCII)


class CookieError(Exception):
    pass


def _control(text: str) -> bool:
    for c in text:
        if c < " " or c == "\x7f":
            return True
    return False


def _quote(text: Any) -> Any:
    if text is None:
        return text
    s: str = text
    plain = s != ""
    for c in s:
        if c not in _TOKEN:
            plain = False
            break
    if plain:
        return s
    out = ""
    for c in s:
        if c == '"' or c == "\\":
            out += "\\" + c
        elif c in _PLAIN or ord(c) > 255:
            out += c
        else:
            out += "\\%03o" % ord(c)
    return '"' + out + '"'


def _unquote(text: Any) -> Any:
    if text is None or len(text) < 2:
        return text
    s: str = text
    if s[0] != '"' or s[-1] != '"':
        return s
    s = s[1:-1]
    if "\\" not in s:
        return s
    out = ""
    i = 0
    n = len(s)
    while i < n:
        c = s[i]
        if c != "\\" or i + 1 >= n:
            out += c
            i += 1
        elif i + 3 < n and s[i + 1] in "0123" and s[i + 2] in "01234567" and s[i + 3] in "01234567":
            out += chr(int(s[i + 1:i + 4], 8))
            i += 4
        else:
            out += s[i + 1]
            i += 2
    return out


def _date(later: Any) -> str:
    t: Any = time.gmtime(time.time() + later)
    return "%s, %02d %3s %4d %02d:%02d:%02d GMT" % (
        _DAYS[t[6]], t[2], _MONTHS[t[1] - 1], t[0], t[3], t[4], t[5])


class Morsel(dict):
    """One cookie: its name and value, and as a dictionary its attributes."""

    def __init__(self) -> None:
        self._key: Any = None
        self._value: Any = None
        self._coded_value: Any = None
        for k in _NAMES:
            dict.__setitem__(self, k, "")

    @property
    def key(self) -> Any:
        return self._key

    @property
    def value(self) -> Any:
        return self._value

    @property
    def coded_value(self) -> Any:
        return self._coded_value

    def __setitem__(self, K: Any, V: Any) -> None:
        k: str = K.lower()
        if k not in _NAMES:
            raise CookieError("Invalid attribute %r" % (K,))
        if isinstance(V, str) and _control(V):
            raise CookieError("Control characters are not allowed in cookies %r %r" % (k, V))
        dict.__setitem__(self, k, V)

    def setdefault(self, key: Any, val: Any = None) -> Any:
        k: str = key.lower()
        if k not in _NAMES:
            raise CookieError("Invalid attribute %r" % (key,))
        return dict.setdefault(self, k, val)

    def update(self, values: Any) -> None:
        for k, v in dict(values).items():
            self[k] = v

    def isReservedKey(self, K: Any) -> bool:
        return K.lower() in _NAMES

    def set(self, key: Any, val: Any, coded_val: Any) -> None:
        if key.lower() in _NAMES:
            raise CookieError("Attempt to set a reserved key %r" % (key,))
        good = key != ""
        for c in key:
            if c not in _TOKEN:
                good = False
        if not good:
            raise CookieError("Illegal key %r" % (key,))
        for part in (key, val, coded_val):
            if isinstance(part, str) and _control(part):
                raise CookieError("Control characters are not allowed in cookies %r %r %r"
                                  % (key, val, coded_val))
        self._key = key
        self._value = val
        self._coded_value = coded_val

    def output(self, attrs: Any = None, header: str = "Set-Cookie:") -> str:
        return "%s %s" % (header, self.OutputString(attrs))

    def __str__(self) -> str:
        return self.output()

    def __repr__(self) -> str:
        return "<%s: %s>" % (type(self).__name__, self.OutputString())

    def js_output(self, attrs: Any = None) -> str:
        return ('\n        <script type="text/javascript">\n        <!-- begin hiding\n'
                '        document.cookie = decodeURIComponent("%s");\n        // end hiding -->\n        </script>\n'
                '        ' % quote(self.OutputString(attrs), safe=""))

    def OutputString(self, attrs: Any = None) -> str:
        out: list = ["%s=%s" % (self._key, self._coded_value)]
        wanted: Any = _NAMES if attrs is None else attrs
        for k in sorted(self.keys()):
            v: Any = self[k]
            if v == "" or k not in wanted:
                continue
            name: str = _NAMES[k]
            if k == "expires" and isinstance(v, int):
                out.append("%s=%s" % (name, _date(v)))
            elif k == "max-age" and isinstance(v, int):
                out.append("%s=%d" % (name, v))
            elif k == "comment" and isinstance(v, str):
                out.append("%s=%s" % (name, _quote(v)))
            elif k in _FLAGS:
                if v:
                    out.append(name)
            else:
                out.append("%s=%s" % (name, v))
        return "; ".join(out)


class BaseCookie(dict):
    """The cookies by name."""

    def __init__(self, input: Any = None) -> None:
        if input:
            self.load(input)

    def value_decode(self, val: Any) -> Any:
        return val, val

    def value_encode(self, val: Any) -> Any:
        s = str(val)
        return s, s

    def _put(self, key: Any, real: Any, coded: Any) -> None:
        m: Any = self.get(key)
        if m is None:
            m = Morsel()
        m.set(key, real, coded)
        dict.__setitem__(self, key, m)

    def __setitem__(self, key: Any, value: Any) -> None:
        if isinstance(value, Morsel):
            dict.__setitem__(self, key, value)
        else:
            both: Any = self.value_encode(value)
            self._put(key, both[0], both[1])

    def output(self, attrs: Any = None, header: str = "Set-Cookie:", sep: str = "\r\n") -> str:
        return sep.join([self[k].output(attrs, header) for k in sorted(self.keys())])

    def __str__(self) -> str:
        return self.output()

    def __repr__(self) -> str:
        rows = ["%s=%s" % (k, repr(self[k].value)) for k in sorted(self.keys())]
        return "<%s: %s>" % (type(self).__name__, " ".join(rows))

    def js_output(self, attrs: Any = None) -> str:
        return "".join([self[k].js_output(attrs) for k in sorted(self.keys())])

    def load(self, rawdata: Any) -> None:
        if isinstance(rawdata, str):
            self._parse(rawdata)
        else:
            for k, v in rawdata.items():
                self[k] = v

    def _parse(self, text: str) -> None:
        i = 0
        n = len(text)
        found: list = []
        seen = False
        while i < n:
            m: Any = _PAIR.match(text, i)
            if not m:
                break
            i = m.end(0)
            key: str = m.group(1)
            value: Any = m.group(3) if m.group(2) else None
            if key[0] == "$":
                if seen:
                    found.append((True, key[1:], value))
            elif key.lower() in _NAMES:
                if not seen:
                    return
                if value is None:
                    if key.lower() not in _FLAGS:
                        return
                    found.append((True, key, True))
                else:
                    found.append((True, key, _unquote(value)))
            elif value is not None:
                found.append((False, key, self.value_decode(value)))
                seen = True
            else:
                return
        cookie: Any = None
        for attr, key, value in found:
            if attr:
                cookie[key] = value
            else:
                self._put(key, value[0], value[1])
                cookie = self[key]


class SimpleCookie(BaseCookie):
    """Values are text, quoted where they have to be."""

    def value_decode(self, val: Any) -> Any:
        return _unquote(val), val

    def value_encode(self, val: Any) -> Any:
        s = str(val)
        return s, _quote(s)
