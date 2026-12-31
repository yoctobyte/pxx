# Python's re._parser (sre_parse), for what programs outside of re ask of it:
# parse(pattern).getwidth(), the least and the most characters a match can have.
# There is no tree: parse() gives an object that has the widths alone.
from re import error

MAXREPEAT = 4294967295
MAXGROUPS = 1073741823
MAXWIDTH = 1 << 64
SPECIAL_CHARS = ".\\[{()*+?^$|"
REPEAT_CHARS = "*+?{"


def _least(n):
    return n if n < MAXWIDTH else MAXWIDTH


class SubPattern:
    def __init__(self, lo, hi, groups):
        self.width = (lo, hi)
        self.groups = groups

    def getwidth(self):
        return self.width


class _Widths:
    def __init__(self, text, verbose):
        self.s = text
        self.i = 0
        self.verbose = verbose
        self.count = 0
        self.widths = {}
        self.names = {}

    def fail(self, msg, at=None):
        raise error(msg, self.s, self.i if at is None else at)

    def either(self, depth):
        lo, hi = self.sequence(depth)
        while self.i < len(self.s) and self.s[self.i] == "|":
            self.i += 1
            a, b = self.sequence(depth)
            lo = min(lo, a)
            hi = max(hi, b)
        return lo, hi

    def skip(self):
        s = self.s
        while self.verbose and self.i < len(s):
            c = s[self.i]
            if c in " \t\n\r\v\f":
                self.i += 1
            elif c == "#":
                while self.i < len(s) and s[self.i] != "\n":
                    self.i += 1
            else:
                break

    def sequence(self, depth):
        lo = 0
        hi = 0
        s = self.s
        while True:
            self.skip()
            if self.i >= len(s) or s[self.i] in "|)":
                if self.i < len(s) and s[self.i] == ")" and depth == 0:
                    self.fail("unbalanced parenthesis")
                return _least(lo), _least(hi)
            start = self.i
            a, b, plain = self.atom(depth)
            self.skip()
            a, b = self.repeat(a, b, plain, start)
            lo += a
            hi += b

    def repeat(self, a, b, plain, start):
        s = self.s
        done = False
        while self.i < len(s) and s[self.i] in "*+?{":
            c = s[self.i]
            here = self.i
            if c == "{":
                e = s.find("}", here)
                inner = s[here + 1:e] if e > 0 else ""
                parts = inner.split(",")
                if e < 0 or inner == "" or len(parts) > 2 or \
                   not all(p == "" or p.isdigit() for p in parts):
                    return a, b             # a brace that stands for itself: the next atom
                least = int(parts[0]) if parts[0] else 0
                most = least if len(parts) == 1 else (int(parts[1]) if parts[1] else MAXREPEAT)
                if most < least:
                    self.fail("min repeat greater than max repeat", here + 1)
                self.i = e + 1
            else:
                self.i += 1
                least = 1 if c == "+" else 0
                most = 1 if c == "?" else MAXREPEAT
            if not plain:
                self.fail("nothing to repeat", here)
            if done:
                self.fail("multiple repeat", here)
            done = True
            if self.i < len(s) and s[self.i] in "?+":
                self.i += 1
            a = _least(a * least)
            b = MAXWIDTH if most == MAXREPEAT and b else _least(b * most)
            self.skip()
        return a, b

    def atom(self, depth):
        s = self.s
        c = s[self.i]
        if c == "[":
            return self.charset()
        if c == "(":
            return self.group(depth)
        if c in "*+?":
            self.fail("nothing to repeat")
        self.i += 1
        if c in "^$":
            return 0, 0, False
        if c == "\\":
            return self.escape()
        return 1, 1, True

    def escape(self):
        s = self.s
        if self.i >= len(s):
            self.fail("bad escape (end of pattern)", self.i - 1)
        c = s[self.i]
        self.i += 1
        if c in "AZbB":
            return 0, 0, False
        if c in "xuU":
            self.i += 2 if c == "x" else 4 if c == "u" else 8
            return 1, 1, True
        if c == "N" and s[self.i:self.i + 1] == "{":
            self.i = s.find("}", self.i) + 1
            return 1, 1, True
        if c == "0":
            for _ in range(2):
                if self.i < len(s) and s[self.i] in "01234567":
                    self.i += 1
            return 1, 1, True
        if c.isdigit():
            j = self.i
            if j + 1 < len(s) and c in "0123" and s[j] in "01234567" and s[j + 1] in "01234567":
                self.i += 2
                return 1, 1, True
            n = c
            if j < len(s) and s[j].isdigit():
                n += s[j]
                self.i += 1
            if int(n) not in self.widths:
                self.fail("invalid group reference " + n, self.i - len(n))
            a, b = self.widths[int(n)]
            return a, b, True
        if c.isalpha() and c not in "dDsSwWaftnrv":
            self.fail("bad escape \\" + c, self.i - 2)
        return 1, 1, True

    def charset(self):
        s = self.s
        start = self.i
        self.i += 1
        if s[self.i:self.i + 1] == "^":
            self.i += 1
        first = True
        while True:
            if self.i >= len(s):
                self.fail("unterminated character set", start)
            c = s[self.i]
            if c == "]" and not first:
                break
            first = False
            self.i += 2 if c == "\\" else 1
        self.i += 1
        return 1, 1, True

    def close(self, start):
        if self.i >= len(self.s) or self.s[self.i] != ")":
            self.fail("missing ), unterminated subpattern", start)
        self.i += 1

    def word(self, end, start):
        e = self.s.find(end, self.i)
        if e < 0:
            self.fail("missing " + end + ", unterminated name")
        name = self.s[self.i:e]
        self.i = e + 1
        return name

    def group(self, depth):
        s = self.s
        start = self.i
        self.i += 1
        number = 0
        if s[self.i:self.i + 1] != "?":
            self.count += 1
            number = self.count
        else:
            self.i += 1
            c = s[self.i:self.i + 1]
            self.i += 1
            if c == "P":
                d = s[self.i:self.i + 1]
                self.i += 1
                if d == "<":
                    name = self.word(">", start)
                    self.count += 1
                    number = self.count
                    self.names[name] = number
                elif d == "=":
                    name = self.word(")", start)
                    if name not in self.names:
                        self.fail("unknown group name " + repr(name))
                    a, b = self.widths[self.names[name]]
                    return a, b, True
                else:
                    self.fail("unknown extension ?P" + d, start + 1)
            elif c == "#":
                self.word(")", start)
                return 0, 0, False
            elif c in ("=", "!") or c == "<":
                if c == "<":
                    if s[self.i:self.i + 1] not in ("=", "!"):
                        self.fail("unknown extension ?<" + s[self.i:self.i + 1], start + 1)
                    self.i += 1
                self.either(depth + 1)
                self.close(start)
                return 0, 0, True
            elif c == "(":
                name = self.word(")", start)
                a, b = self.sequence(depth + 1)
                if s[self.i:self.i + 1] == "|":
                    self.i += 1
                    x, y = self.sequence(depth + 1)
                    a = min(a, x)
                    b = max(b, y)
                else:
                    a = 0
                self.close(start)
                return a, b, True
            elif c != ":" and c != ">":
                on = True
                flags = ""
                while c != "" and c in "aiLmsux-":
                    if c == "-":
                        on = False
                    elif on:
                        flags += c
                    c = s[self.i:self.i + 1]
                    self.i += 1
                if c == ")":
                    if "x" in flags:
                        self.verbose = True
                    return 0, 0, False
                if c != ":":
                    self.fail("unknown extension ?" + s[start + 2:start + 3], start + 1)
                old = self.verbose
                if "x" in flags:
                    self.verbose = True
                a, b = self.either(depth + 1)
                self.verbose = old
                self.close(start)
                return a, b, True
        a, b = self.either(depth + 1)
        self.close(start)
        if number:
            self.widths[number] = (a, b)
        return a, b, True


def parse(str, flags=0, state=None):
    text = str if hasattr(str, "encode") else str.decode("latin-1")
    w = _Widths(text, bool(int(flags) & 64))
    lo, hi = w.either(0)
    return SubPattern(lo, hi, w.count + 1)
