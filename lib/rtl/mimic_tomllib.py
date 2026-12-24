# SPDX-License-Identifier: 0BSD
"""tomllib for Nil Python: a TOML 1.0 reader, written from the TOML
specification and the documented interface of Python's tomllib."""
import datetime

__all__ = ["loads", "load", "TOMLDecodeError"]


class TOMLDecodeError(ValueError):
    pass


_BARE = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_"
_ESC = {"b": "\b", "t": "\t", "n": "\n", "f": "\f", "r": "\r", '"': '"', "\\": "\\"}


def _isdigits(s):
    if not s:
        return False
    for c in s:
        if c not in "0123456789":
            return False
    return True


class _Parser:
    def __init__(self, text, parse_float):
        self.s = text
        self.n = len(text)
        self.i = 0
        self.num = parse_float
        self.root = {}
        # paths that a later [header] or dotted key may not reopen
        self.closed = {}        # defined by a [header], or by dotted keys above the last one
        self.pending = []       # made by dotted keys since the last [header]
        self.frozen = {}        # inline tables and arrays: nothing may be added

    def err(self, msg, at=None):
        i = self.i if at is None else at
        if i >= self.n:
            where = "at end of document"
        else:
            line = self.s.count("\n", 0, i) + 1
            if line == 1:
                col = i + 1
            else:
                col = i - self.s.rindex("\n", 0, i)
            where = "at line %d, column %d" % (line, col)
        return TOMLDecodeError("%s (%s)" % (msg, where))

    def peek(self):
        if self.i < self.n:
            return self.s[self.i]
        return ""

    def ws(self):
        while self.i < self.n and (self.s[self.i] == " " or self.s[self.i] == "\t"):
            self.i += 1

    def comment(self):
        if self.peek() != "#":
            return
        self.i += 1
        while self.i < self.n and self.s[self.i] != "\n":
            c = self.s[self.i]
            if (c < " " and c != "\t") or c == "\x7f":
                raise self.err("Found invalid character %r" % c)
            self.i += 1

    def blank(self):
        """Space, newlines and comments, inside an array."""
        while True:
            start = self.i
            while self.i < self.n and self.s[self.i] in " \t\n":
                self.i += 1
            self.comment()
            if self.i == start:
                return

    def document(self):
        table = self.root
        prefix = ()
        while True:
            self.ws()
            c = self.peek()
            if c == "":
                break
            if c == "\n":
                self.i += 1
                continue
            if c == "[":
                for path in self.pending:
                    self.closed[path] = True
                self.pending = []
                if self.s.startswith("[[", self.i):
                    table, prefix = self.array_header()
                else:
                    table, prefix = self.table_header()
            elif c != "#":
                if c not in _BARE and c != '"' and c != "'":
                    raise self.err("Invalid statement")
                self.pair(table, prefix)
            self.ws()
            self.comment()
            c = self.peek()
            if c == "":
                break
            if c != "\n":
                raise self.err("Expected newline or end of document after a statement")
            self.i += 1
        return self.root

    def key(self):
        parts = [self.key_part()]
        self.ws()
        while self.peek() == ".":
            self.i += 1
            self.ws()
            parts.append(self.key_part())
            self.ws()
        return parts

    def key_part(self):
        c = self.peek()
        if c == '"':
            self.i += 1
            return self.basic()
        if c == "'":
            self.i += 1
            return self.literal()
        start = self.i
        while self.i < self.n and self.s[self.i] in _BARE:
            self.i += 1
        if self.i == start:
            raise self.err("Invalid initial character for a key part")
        return self.s[start:self.i]

    def descend(self, table, prefix, parts, dotted):
        """The table at parts below table, made where it is missing."""
        path = prefix
        for k in parts:
            path = path + (k,)
            if path in self.frozen:
                raise self.err("Cannot mutate immutable namespace %r" % (path,))
            if k not in table:
                fresh = {}
                table[k] = fresh
                table = fresh
                continue
            v = table[k]
            if isinstance(v, list) and not dotted:
                path = path + (len(v) - 1,)
                v = v[-1]
            if not isinstance(v, dict):
                raise self.err("Cannot overwrite a value")
            table = v
        return table, path

    def table_header(self):
        self.i += 1
        self.ws()
        parts = self.key()
        if self.peek() != "]":
            raise self.err("Expected ']' at the end of a table declaration")
        up, path = self.descend(self.root, (), parts[:-1], False)
        last = parts[-1]
        path = path + (last,)
        if path in self.closed or path in self.frozen or isinstance(up.get(last), list):
            raise self.err("Cannot declare %r twice" % (tuple(parts),))
        if last in up and not isinstance(up[last], dict):
            raise self.err("Cannot overwrite a value")
        if last not in up:
            up[last] = {}
        self.closed[path] = True
        self.i += 1
        return up[last], path

    def array_header(self):
        self.i += 2
        self.ws()
        parts = self.key()
        if not self.s.startswith("]]", self.i):
            raise self.err("Expected ']]' at the end of an array declaration")
        up, path = self.descend(self.root, (), parts[:-1], False)
        last = parts[-1]
        path = path + (last,)
        if path in self.frozen:
            raise self.err("Cannot mutate immutable namespace %r" % (tuple(parts),))
        if last not in up:
            if path in self.closed:
                raise self.err("Cannot overwrite a value")
            up[last] = []
        items = up[last]
        if not isinstance(items, list):
            raise self.err("Cannot overwrite a value")
        entry = {}
        items.append(entry)
        self.i += 2
        return entry, path + (len(items) - 1,)

    def pair(self, table, prefix):
        parts = self.key()
        if self.peek() != "=":
            raise self.err("Expected '=' after a key in a key/value pair")
        self.i += 1
        self.ws()
        value = self.value()
        path = prefix
        for k in parts[:-1]:
            path = path + (k,)
            if path in self.closed:
                raise self.err("Cannot redefine namespace %r" % (path,))
            self.pending.append(path)
        up, path = self.descend(table, prefix, parts[:-1], True)
        last = parts[-1]
        if last in up:
            raise self.err("Cannot overwrite a value")
        up[last] = value
        if isinstance(value, (dict, list)):
            self.frozen[path + (last,)] = True

    def value(self):
        c = self.peek()
        if c == '"':
            if self.s.startswith('"""', self.i):
                self.i += 3
                return self.long_basic()
            self.i += 1
            return self.basic()
        if c == "'":
            if self.s.startswith("'''", self.i):
                self.i += 3
                return self.long_literal()
            self.i += 1
            return self.literal()
        if c == "[":
            return self.array()
        if c == "{":
            return self.inline()
        start = self.i
        while self.i < self.n and (self.s[self.i] in _BARE or self.s[self.i] in "+.:"):
            self.i += 1
        word = self.s[start:self.i]
        if word == "true":
            return True
        if word == "false":
            return False
        # a date and a time may stand apart by one space
        if len(word) == 10 and word[4:5] == "-" and self.s[self.i:self.i + 1] == " " and \
           _isdigits(self.s[self.i + 1:self.i + 3]) and self.s[self.i + 3:self.i + 4] == ":":
            self.i += 1
            more = self.i
            while self.i < self.n and (self.s[self.i] in _BARE or self.s[self.i] in "+.:"):
                self.i += 1
            word = word + "T" + self.s[more:self.i]
        if word:
            # the longest start of it that is a value; the rest is then an error
            n = len(word)
            while n > 0:
                v = self.scalar(word[:n], start)
                if v is not None:
                    self.i -= len(word) - n
                    return v
                n -= 1
        raise self.err("Invalid value", start)

    def scalar(self, w, start):
        if len(w) >= 8 and w[0] in "0123456789":
            if w[2] == ":":
                return self.clock(w)
            if w[4] == "-" and len(w) >= 10:
                return self.moment(w, start)
        body = w
        sign = ""
        if w[0] in "+-":
            sign = w[0]
            body = w[1:]
        if body == "inf" or body == "nan":
            return self.num(w)
        if not sign and body[:2] in ("0x", "0o", "0b"):
            base = {"x": 16, "o": 8, "b": 2}[body[1]]
            digits = self.plain(body[2:], "0123456789abcdef"[:base])
            return None if digits is None else int(digits, base)
        mant = body
        exp = ""
        for k in range(len(body)):
            if body[k] in "eE":
                mant = body[:k]
                exp = body[k + 1:]
                if exp[:1] in ("+", "-"):
                    exp = exp[1:]
                if self.plain(exp, "0123456789") is None:
                    return None
                break
        frac = None
        if "." in mant:
            at = mant.index(".")
            frac = mant[at + 1:]
            mant = mant[:at]
            if self.plain(frac, "0123456789") is None:
                return None
        whole = self.plain(mant, "0123456789")
        if whole is None or (len(whole) > 1 and whole[0] == "0"):
            return None
        if frac is None and not exp:
            return int(sign + whole)
        return self.num(w.replace("_", ""))

    def plain(self, text, digits):
        """text without its underscores, None when it is no such number."""
        if not text or text[0] == "_" or text[-1] == "_" or "__" in text:
            return None
        out = text.replace("_", "")
        for c in out.lower():
            if c not in digits:
                return None
        return out

    def moment(self, w, start):
        try:
            year = w[0:4]
            month = self.two(w[5:7], 12)
            mday = self.two(w[8:10], 31)
            if w[7] != "-" or not _isdigits(year) or month < 1 or mday < 1:
                return None
            day = datetime.date(int(year), month, mday)
            if len(w) == 10:
                return day
            if w[10] not in "Tt":
                return None
            rest = w[11:]
            tz = None
            if rest[-1] in "Zz":
                tz = datetime.timezone.utc
                rest = rest[:-1]
            elif len(rest) > 6 and rest[-6] in "+-" and rest[-3] == ":":
                h = self.two(rest[-5:-3], 23)
                m = self.two(rest[-2:], 59)
                if h < 0 or m < 0:
                    return None
                if h == 0 and m == 0:
                    tz = datetime.timezone.utc
                else:
                    off = h * 60 + m
                    if rest[-6] == "-":
                        off = -off
                    tz = datetime.timezone(datetime.timedelta(minutes=off))
                rest = rest[:-6]
            t = self.clock(rest)
            if t is None:
                return None
            return datetime.datetime(day.year, day.month, day.day, t.hour, t.minute,
                                     t.second, t.microsecond, tzinfo=tz)
        except ValueError:
            raise self.err("Invalid date or datetime", start)

    def two(self, text, top):
        """A two-digit number up to top, else -1."""
        if len(text) != 2 or not _isdigits(text) or int(text) > top:
            return -1
        return int(text)

    def clock(self, w):
        if len(w) < 8 or w[2] != ":" or w[5] != ":":
            return None
        micro = 0
        if len(w) > 8:
            if w[8] != "." or not _isdigits(w[9:]):
                return None
            micro = int((w[9:] + "00000")[:6])
        h = self.two(w[0:2], 23)
        m = self.two(w[3:5], 59)
        s = self.two(w[6:8], 59)
        if h < 0 or m < 0 or s < 0:
            return None
        return datetime.time(h, m, s, micro)

    def array(self):
        self.i += 1
        out = []
        while True:
            self.blank()
            if self.peek() == "]":
                self.i += 1
                return out
            out.append(self.value())
            self.blank()
            c = self.peek()
            if c == ",":
                self.i += 1
            elif c == "]":
                self.i += 1
                return out
            else:
                raise self.err("Unclosed array")

    def inline(self):
        self.i += 1
        out = {}
        shut = []               # tables that a value made: no key may enter them
        self.ws()
        if self.peek() == "}":
            self.i += 1
            return out
        while True:
            parts = self.key()
            if self.peek() != "=":
                raise self.err("Expected '=' after a key in a key/value pair")
            self.i += 1
            self.ws()
            value = self.value()
            t = out
            path = ()
            for k in parts[:-1]:
                path = path + (k,)
                if path in shut:
                    raise self.err("Cannot mutate immutable namespace %r" % (tuple(parts),))
                if k not in t:
                    t[k] = {}
                t = t[k]
                if not isinstance(t, dict):
                    raise self.err("Cannot overwrite a value")
            if parts[-1] in t:
                raise self.err("Duplicate inline table key %r" % (parts[-1],))
            t[parts[-1]] = value
            shut.append(path + (parts[-1],))
            self.ws()
            c = self.peek()
            self.i += 1
            if c == "}":
                return out
            if c != ",":
                self.i -= 1
                raise self.err("Unclosed inline table")
            self.ws()

    def literal(self):
        start = self.i
        while self.i < self.n:
            c = self.s[self.i]
            if c == "'":
                self.i += 1
                return self.s[start:self.i - 1]
            if (c < " " and c != "\t") or c == "\x7f":
                raise self.err("Found invalid character %r" % c)
            self.i += 1
        raise self.err("Expected \"'\"")

    def long_literal(self):
        if self.peek() == "\n":
            self.i += 1
        end = self.s.find("'''", self.i)
        if end < 0:
            self.i = self.n
            raise self.err("Expected \"'''\"")
        extra = 0
        while extra < 2 and self.s[end + 3:end + 4] == "'":
            end += 1
            extra += 1
        out = self.s[self.i:end]
        self.clean(out)
        self.i = end + 3
        return out

    def clean(self, text):
        for k in range(len(text)):
            c = text[k]
            if (c < " " and c != "\t" and c != "\n") or c == "\x7f":
                raise self.err("Found invalid character %r" % c, self.i + k)

    def escape(self, long):
        """self.i is behind a backslash."""
        c = self.peek()
        if c in _ESC and c != "":
            self.i += 1
            return _ESC[c]
        if c == "u" or c == "U":
            size = 4 if c == "u" else 8
            digits = self.s[self.i + 1:self.i + 1 + size]
            if len(digits) != size:
                raise self.err("Invalid hex value")
            for d in digits:
                if d not in "0123456789abcdefABCDEF":
                    raise self.err("Invalid hex value")
            code = int(digits, 16)
            self.i += 1 + size
            if code > 0x10FFFF or 0xD800 <= code <= 0xDFFF:
                raise self.err("Escaped character is not a Unicode scalar value")
            return chr(code)
        if long and c in " \t\n" and c != "":
            self.ws()
            if self.peek() != "\n":
                raise self.err("Unescaped '\\' in a string")
            while self.i < self.n and self.s[self.i] in " \t\n":
                self.i += 1
            return ""
        raise self.err("Unescaped '\\' in a string", self.i + 1)

    def basic(self):
        out = []
        start = self.i
        while self.i < self.n:
            c = self.s[self.i]
            if c == '"':
                out.append(self.s[start:self.i])
                self.i += 1
                return "".join(out)
            if c == "\\":
                out.append(self.s[start:self.i])
                self.i += 1
                out.append(self.escape(False))
                start = self.i
                continue
            if (c < " " and c != "\t") or c == "\x7f":
                raise self.err("Illegal character %r" % c)
            self.i += 1
        raise self.err("Unterminated string")

    def long_basic(self):
        if self.peek() == "\n":
            self.i += 1
        out = []
        start = self.i
        while self.i < self.n:
            c = self.s[self.i]
            if c == '"' and self.s.startswith('"""', self.i):
                extra = 0
                while extra < 2 and self.s[self.i + 3 + extra:self.i + 4 + extra] == '"':
                    extra += 1
                out.append(self.s[start:self.i + extra])
                self.i += 3 + extra
                return "".join(out)
            if c == "\\":
                out.append(self.s[start:self.i])
                self.i += 1
                out.append(self.escape(True))
                start = self.i
                continue
            if (c < " " and c != "\t" and c != "\n") or c == "\x7f":
                raise self.err("Illegal character %r" % c)
            self.i += 1
        raise self.err("Unterminated string")


def loads(s, *, parse_float=float):
    if not isinstance(s, str):
        raise TypeError("Expected str object, not %r" % type(s).__name__)
    return _Parser(s.replace("\r\n", "\n"), parse_float).document()


def load(fp, *, parse_float=float):
    data = fp.read()
    if isinstance(data, str):
        raise TypeError("File must be opened in binary mode, e.g. use `open('foo.toml', 'rb')`")
    return loads(data.decode(), parse_float=parse_float)
