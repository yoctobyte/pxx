# SPDX-License-Identifier: 0BSD
"""tokenize: Python source as tokens, comments and line ends included."""
from typing import Any
from collections import namedtuple
import codecs
import io
from token import *
from token import EXACT_TOKEN_TYPES, tok_name

_Token = namedtuple("TokenInfo", ["type", "string", "start", "end", "line"])


class TokenInfo(_Token):
    def __repr__(self):
        return ("TokenInfo(type=" + str(self.type) + " (" + tok_name[self.type] + "), string=" +
                repr(self.string) + ", start=" + repr(self.start) + ", end=" + repr(self.end) +
                ", line=" + repr(self.line) + ")")

    @property
    def exact_type(self):
        if self.type == OP and self.string in EXACT_TOKEN_TYPES:
            return EXACT_TOKEN_TYPES[self.string]
        return self.type


class TokenError(Exception):
    pass


_PREFIXES = {"r", "b", "u", "br", "rb"}
_FPREFIXES = {"f", "fr", "rf", "t", "tr", "rt"}


class _Open:
    """An f-string being read."""

    def __init__(self, quote: str, raw: bool, tee: bool, line: int):
        self.quote: str = quote
        self.raw: bool = raw
        self.tee: bool = tee
        self.line: int = line
        self.depths: list = []      # bracket depth of each open replacement field
        self.specs: list = []       # whether that field is in its format spec


class _Reader:
    def __init__(self, readline: Any):
        self.readline: Any = readline
        self.src: str = ""          # what is read so far of the present statement
        self.line: str = ""
        self.at: int = 0
        self.row: int = 0
        self.out: list = []
        self.depth: int = 0
        self.indents: list = [0]
        self.open: list = []
        self.fresh: bool = True     # at the start of a statement's line
        self.ended: bool = False

    def next_line(self) -> bool:
        text: Any = ""
        try:
            text = self.readline()
        except StopIteration:
            text = ""
        if isinstance(text, (bytes, bytearray)):
            text = text.decode("utf-8")
        s: str = text
        self.line = s
        self.at = 0
        self.row = self.row + 1
        return s != ""

    def put(self, kind: int, text: str, start: Any, end: Any, line: str):
        self.out.append(TokenInfo(kind, text, start, end, line))

    def add(self, kind: int, start: int, end: int):
        self.put(kind, self.line[start:end], (self.row, start), (self.row, end), self.line)
        self.at = end

    def bad(self, text: str, col: int) -> Any:
        return TokenError(text, (self.row, col))

    def run(self) -> bool:
        """The tokens of one more line; False after the last."""
        if not self.next_line():
            if self.open or self.depth:
                raise TokenError("unexpected EOF in multi-line statement", (self.row - 1, 0))
            if not self.fresh:
                pass
            while len(self.indents) > 1:
                self.indents.pop()
                self.put(DEDENT, "", (self.row, 0), (self.row, 0), "")
            self.put(ENDMARKER, "", (self.row, 0), (self.row, 0), "")
            return False
        if self.fresh and not self.indent():
            return True
        self.rest()
        return True

    def indent(self) -> bool:
        s: str = self.line
        i = 0
        width = 0
        while i < len(s):
            c = s[i]
            if c == " ":
                width = width + 1
            elif c == "\t":
                width = (width // 8 + 1) * 8
            elif c == "\f":
                width = 0
            else:
                break
            i = i + 1
        rest = s[i:i + 1]
        if rest == "#" or rest == "\n" or rest == "\r" or rest == "":
            self.at = i
            if rest == "#":
                self.comment()
            self.newline(NL)
            return False
        self.at = i
        if rest == "\\" and s[i + 1:].rstrip("\r\n") == "":
            return True
        if width > self.indents[-1]:
            self.indents.append(width)
            self.add(INDENT, 0, i)
        elif width < self.indents[-1]:
            while width < self.indents[-1]:
                self.indents.pop()
                self.put(DEDENT, "", (self.row, i), (self.row, i), s)
            if width != self.indents[-1]:
                raise IndentationError("unindent does not match any outer indentation level",
                                       ("<string>", self.row, len(s.rstrip("\r\n")) + 1,
                                        s.rstrip("\r\n"), None, None))
        self.fresh = False
        return True

    def comment(self):
        e = len(self.line.rstrip("\r\n"))
        self.add(COMMENT, self.at, e)

    def newline(self, kind: int):
        s: str = self.line
        if self.at < len(s):
            self.add(kind, self.at, len(s))
        elif s:
            self.put(kind, "", (self.row, self.at), (self.row, self.at + 1), s)

    def rest(self):
        while True:
            if self.open:
                f: _Open = self.open[-1]
                if not f.depths or f.specs[-1]:
                    if not self.middle(f):
                        return
                    continue
            s: str = self.line
            i = self.at
            while i < len(s) and s[i] in " \t\f":
                i = i + 1
            self.at = i
            c = s[i:i + 1]
            if c == "" or c == "\n" or c == "\r":
                if self.depth or self.open:
                    if c == "":
                        self.at = i
                        if self.open and self.next_blank():
                            raise self.bad("unexpected EOF in multi-line statement", i + 1)
                        if not self.open:
                            raise TokenError("unexpected EOF in multi-line statement",
                                             (self.row, 0))
                        return
                    self.newline(NL)
                    return
                self.newline(NEWLINE)
                self.fresh = True
                return
            if c == "#":
                self.comment()
                continue
            if c == "\\":
                if s[i + 1:].rstrip("\r\n") != "":
                    raise self.bad("unexpected character after line continuation character", i + 3)
                if not self.next_line():
                    raise TokenError("unexpected EOF in multi-line statement", (self.row - 1, 0))
                continue
            if c.isdigit() or c == "." and s[i + 1:i + 2].isdigit():
                self.number(i)
                continue
            if c == "_" or c.isidentifier() or c == "\ufeff":
                j = i + 1
                while j < len(s) and (s[j] == "_" or s[j].isalnum() or ("a" + s[j]).isidentifier()):
                    j = j + 1
                q = s[j:j + 1]
                if q == "'" or q == '"':
                    pre = s[i:j].lower()
                    if pre in _PREFIXES:
                        self.string(i, j)
                        continue
                    if pre in _FPREFIXES:
                        self.fstring(i, j, pre)
                        continue
                self.add(NAME, i, j)
                continue
            if c == "'" or c == '"':
                self.string(i, i)
                continue
            self.operator(i)

    def next_blank(self) -> bool:
        return self.line[-1:] != "\n"

    def operator(self, i: int):
        s: str = self.line
        c = s[i]
        if self.open:
            f: _Open = self.open[-1]
            if self.depth == f.depths[-1]:
                if c == "}":
                    f.depths.pop()
                    f.specs.pop()
                    self.depth = self.depth - 1
                    self.add(OP, i, i + 1)
                    return
                if c == ":":
                    f.specs[-1] = True
                    self.add(OP, i, i + 1)
                    return
        n = 3
        while n > 1 and (i + n > len(s) or s[i:i + n] not in EXACT_TOKEN_TYPES):
            n = n - 1
        if c in "([{":
            self.depth = self.depth + 1
        elif c in ")]}" and self.depth:
            self.depth = self.depth - 1
        self.add(OP, i, i + n)

    def digits(self, i: int, ok: str) -> int:
        s: str = self.line
        while i < len(s):
            if s[i] in ok:
                i = i + 1
            elif s[i] == "_" and s[i + 1:i + 2] != "" and s[i + 1] in ok:
                i = i + 2
            else:
                break
        return i

    def number(self, i: int):
        s: str = self.line
        two = s[i:i + 2].lower()
        kinds = {"0x": ("0123456789abcdefABCDEF", "hexadecimal"), "0o": ("01234567", "octal"),
                 "0b": ("01", "binary")}
        if two in kinds:
            ok, what = kinds[two]
            j = i + 2
            if s[j:j + 1] == "_":
                j = j + 1
            k = self.digits(j, ok)
            if k == j or s[k:k + 1] == "_":
                raise self.bad("invalid " + what + " literal", max(k, i + 2))
            self.add(NUMBER, i, k)
            return
        d = "0123456789"
        j = self.digits(i, d)
        if s[j:j + 1] == "_":
            raise self.bad("invalid decimal literal", j + 1)
        if s[j:j + 1] == ".":
            j = self.digits(j + 1, d)
        if s[j:j + 1] in ("e", "E"):
            k = j + 1
            if s[k:k + 1] in ("+", "-"):
                k = k + 1
            if s[k:k + 1].isdigit():
                j = self.digits(k, d)
        if s[j:j + 1] in ("j", "J"):
            j = j + 1
        self.add(NUMBER, i, j)

    def string(self, i: int, q: int):
        """A string from i, its quote at q."""
        s: str = self.line
        quote = s[q]
        if s[q:q + 3] == quote * 3:
            quote = quote * 3
        start = (self.row, i)
        text = ""
        lines = s
        k = q + len(quote)
        first = i
        while True:
            s = self.line
            while k < len(s):
                if s[k] == "\\":
                    k = k + (3 if s[k + 1:k + 3] == "\r\n" else 2)
                    continue
                if s[k:k + len(quote)] == quote:
                    k = k + len(quote)
                    self.put(STRING, text + s[first:k], start, (self.row, k), lines)
                    self.at = k
                    return
                if len(quote) == 1 and s[k] in "\r\n":
                    raise self.unclosed(start[0], q)
                k = k + 1
            text = text + s[first:]
            first = 0
            k = 0
            if len(quote) == 1 and s[-1:] != "\n":
                raise self.unclosed(start[0], q)
            if not self.next_line():
                raise TokenError("EOF in multi-line string", (start[0], i + 1))
            lines = lines + self.line

    def unclosed(self, row: int, q: int) -> Any:
        if self.open:
            f: _Open = self.open[-1]
            if f.quote == self.line[q:q + 1]:
                return TokenError("f-string: expecting '}'", (row, q + 1))
        return TokenError("unterminated string literal (detected at line " + str(self.row) + ")",
                          (row, q + 1))

    def fstring(self, i: int, q: int, pre: str):
        s: str = self.line
        quote = s[q]
        if s[q:q + 3] == quote * 3:
            quote = quote * 3
        f = _Open(quote, "r" in pre, "t" in pre, self.row)
        self.open.append(f)
        self.add(TSTRING_START if f.tee else FSTRING_START, i, q + len(quote))

    def middle(self, f: _Open) -> bool:
        """The text up to a field or the end; False when the line is out."""
        kind = TSTRING_MIDDLE if f.tee else FSTRING_MIDDLE
        spec = len(f.depths) > 0
        start = (self.row, self.at)
        text = ""
        lines = self.line
        i = self.at
        while True:
            s: str = self.line
            if i >= len(s):
                text = text + s[self.at:]
                if len(f.quote) == 1:
                    raise TokenError("unterminated " + ("t" if f.tee else "f") +
                                     "-string literal (detected at line " + str(self.row) + ")",
                                     (f.line, 1))
                if not self.next_line():
                    raise TokenError("unterminated triple-quoted " + ("t" if f.tee else "f") +
                                     "-string literal (detected at line " + str(self.row - 1) +
                                     ")", (f.line, 1))
                lines = lines + self.line
                i = 0
                continue
            c = s[i]
            if c == "\\" and not f.raw or c == "\\" and s[i + 1:i + 2] not in ("{", "}"):
                if s[i + 1:i + 2] == "N" and s[i + 2:i + 3] == "{" and not f.raw:
                    j = s.find("}", i)
                    if j > 0:
                        i = j + 1
                        continue
                i = i + (1 if s[i + 1:i + 2] in ("{", "}") else 2)
                continue
            if s[i:i + len(f.quote)] == f.quote:
                if spec:
                    raise self.bad("f-string: expecting '}'", i + 1)
                if text or i > self.at:
                    self.put(kind, text + s[self.at:i], start, (self.row, i), lines)
                self.at = i
                self.open.pop()
                self.add(TSTRING_END if f.tee else FSTRING_END, i, i + len(f.quote))
                return True
            if len(f.quote) == 1 and c in "\r\n":
                raise TokenError("unterminated " + ("t" if f.tee else "f") +
                                 "-string literal (detected at line " + str(self.row) + ")",
                                 (f.line, 1))
            if c == "{" and s[i + 1:i + 2] == "{" and not spec or \
                    c == "}" and s[i + 1:i + 2] == "}" and not spec:
                self.put(kind, text + s[self.at:i + 1], start, (self.row, i + 1), lines)
                self.at = i + 2
                return True
            if c == "{" or c == "}" and spec:
                if text or i > self.at or spec and (c == "}" or s[i + 1:i + 2] == "{"):
                    self.put(kind, text + s[self.at:i], start, (self.row, i), lines)
                self.at = i
                if c == "{":
                    self.depth = self.depth + 1
                    f.depths.append(self.depth)
                    f.specs.append(False)
                else:
                    self.depth = self.depth - 1
                    f.depths.pop()
                    f.specs.pop()
                self.add(OP, i, i + 1)
                return True
            i = i + 1


def generate_tokens(readline):
    """The tokens of a source read as text, line by line."""
    r = _Reader(readline)
    more = True
    while more:
        r.out = []
        error: Any = None
        try:
            more = r.run()
        except (TokenError, IndentationError) as e:
            error = e
        for t in r.out:
            yield t
        if error is not None:
            raise error


class _Lines:
    def __init__(self, first: list, readline: Any, encoding: str):
        self.first: list = first
        self.readline: Any = readline
        self.encoding = encoding

    def __call__(self):
        b: Any = b""
        if self.first:
            b = self.first.pop(0)
        else:
            try:
                b = self.readline()
            except StopIteration:
                b = b""
        return b.decode(self.encoding)


def tokenize(readline):
    """The tokens of a source read as bytes; the first names the encoding."""
    encoding, first = detect_encoding(readline)
    yield TokenInfo(ENCODING, encoding, (0, 0), (0, 0), "")
    lines = _Lines(first, readline, "utf-8" if encoding == "utf-8-sig" else encoding)
    for t in generate_tokens(lines):
        yield t


def _declared(line: Any) -> Any:
    """The encoding a comment line names, or None."""
    try:
        s = line.decode("utf-8")
    except UnicodeDecodeError:
        raise SyntaxError("invalid or missing encoding declaration")
    if s.lstrip(" \t\f")[:1] != "#":
        return None
    i = s.find("coding")
    while i >= 0:
        j = i + 6
        if s[j:j + 1] in (":", "="):
            j = j + 1
            while s[j:j + 1] in (" ", "\t"):
                j = j + 1
            k = j
            while k < len(s) and (s[k].isalnum() or s[k] in "-_."):
                k = k + 1
            if k > j:
                name = s[j:k]
                low = name[:12].lower().replace("_", "-")
                if low == "utf-8" or low.startswith("utf-8-"):
                    return "utf-8"
                if low in ("latin-1", "iso-8859-1", "iso-latin-1") or \
                        low.startswith(("latin-1-", "iso-8859-1-", "iso-latin-1-")):
                    return "iso-8859-1"
                try:
                    codecs.lookup(name)
                except LookupError:
                    raise SyntaxError("unknown encoding: " + name)
                return name
        i = s.find("coding", i + 1)
    return None


def detect_encoding(readline):
    """(encoding, the lines read to find it)"""
    bom = False
    default = "utf-8"
    read: list = []
    for turn in range(2):
        line: Any = b""
        try:
            line = readline()
        except StopIteration:
            line = b""
        if turn == 0 and line[:3] == b"\xef\xbb\xbf":
            bom = True
            line = line[3:]
            default = "utf-8-sig"
        if not line:
            break
        read.append(line)
        name = _declared(line)
        if name is not None:
            if bom:
                if name != "utf-8":
                    raise SyntaxError("encoding problem: utf-8")
                name = "utf-8-sig"
            return (name, read)
        if line.strip(b" \t\f\r\n") and line.lstrip(b" \t\f")[:1] != b"#":
            break
    return (default, read)


def open(filename):
    """The file as text, in the encoding it declares."""
    with io.open(filename, "rb") as f:
        encoding = detect_encoding(f.readline)[0]
    return io.open(filename, "r", encoding=encoding)


def untokenize(iterable):
    """Source that has these tokens again."""
    items = [tuple(t) for t in iterable]
    encoding = None
    if items and items[0][0] == ENCODING:
        encoding = items[0][1]
        items = items[1:]
    full = len(items) > 0 and len(items[0]) > 2
    text = _placed(items) if full else _spaced(items)
    return text if encoding is None else text.encode(encoding)


def _placed(items: list) -> str:
    out: list = []
    row = 1
    col = 0
    for t in items:
        kind = t[0]
        s: str = t[1]
        if kind == ENDMARKER:
            break
        if kind == DEDENT:
            continue
        r, c = t[2]
        if r < row or r == row and c < col:
            raise ValueError("start (" + str(r) + "," + str(c) + ") precedes previous end (" +
                             str(row) + "," + str(col) + ")")
        if r > row:
            out.append("\\\n" * (r - row))
            col = 0
        if c > col:
            out.append(" " * (c - col))
        row, col = t[3]
        if kind == FSTRING_MIDDLE or kind == TSTRING_MIDDLE:
            if "{" in s or "}" in s:
                s = s.replace("{", "{{").replace("}", "}}")
                col = col + 1
        out.append(s)
        if kind == NEWLINE or kind == NL:
            row = row + 1
            col = 0
    return "".join(out)


def _spaced(items: list) -> str:
    out: list = []
    indents: list = []
    start = False
    was_string = False
    inside = 0
    last = 0
    for t in items:
        kind = t[0]
        s: str = t[1]
        if kind == ENDMARKER:
            break
        if kind == INDENT:
            indents.append(s)
            continue
        if kind == DEDENT:
            indents.pop()
            continue
        if kind == NEWLINE or kind == NL:
            start = True
        elif start and indents:
            out.append(indents[-1])
            start = False
        if kind == NAME or kind == NUMBER:
            s = s + " "
        if kind == STRING:
            if last in (FSTRING_END, TSTRING_END):
                s = " " + s
            if was_string:
                s = "  " + s
            was_string = True
        else:
            was_string = False
        if kind == FSTRING_START or kind == TSTRING_START:
            if inside == 0 and last in (STRING, FSTRING_END, TSTRING_END):
                s = " " + s
            inside = inside + 1
        elif kind == FSTRING_END or kind == TSTRING_END:
            inside = inside - 1
        elif kind == FSTRING_MIDDLE or kind == TSTRING_MIDDLE:
            s = s.replace("{", "{{").replace("}", "}}")
        last = kind
        out.append(s)
    return "".join(out)
