# SPDX-License-Identifier: 0BSD
"""pprint for Nil Python, written from the documented behaviour: a value that
does not fit on a line is spread over lines, one item each."""
import sys


def _key(k):
    return (type(k).__name__, k) if not isinstance(k, (int, float)) else ("", k)


def _sorted(items, by_key):
    try:
        return sorted(items, key=lambda x: x[0]) if by_key else sorted(items)
    except TypeError:
        if by_key:
            return sorted(items, key=lambda x: (type(x[0]).__name__, str(x[0])))
        return sorted(items, key=lambda x: (type(x).__name__, str(x)))


class PrettyPrinter:
    def __init__(self, indent=1, width=80, depth=None, stream=None, *, compact=False,
                 sort_dicts=True, underscore_numbers=False):
        if indent < 0:
            raise ValueError("indent must be >= 0")
        if depth is not None and depth <= 0:
            raise ValueError("depth must be > 0")
        if not width:
            raise ValueError("width must be != 0")
        self._indent = indent
        self._width = width
        self._depth = depth
        self._stream = stream
        self._compact = compact
        self._sort = sort_dicts
        self._under = underscore_numbers

    def pprint(self, object):
        stream = self._stream
        if stream is None:
            stream = sys.stdout
        stream.write(self.pformat(object) + "\n")

    def pformat(self, object):
        out = []
        self._put(object, out, 0, 0, [], 0)
        return "".join(out)

    def isreadable(self, object):
        text = self._flat(object, [], 0)
        return "<" not in text and "..." not in text

    def isrecursive(self, object):
        return "<Recursion on" in self._flat(object, [], 0)

    def format(self, object, context, maxlevels, level):
        text = self._flat(object, [], level)
        return text, True, False

    def _flat(self, o, seen, level):
        """repr, with sorted dicts, the depth limit and recursion"""
        if isinstance(o, (dict, list, tuple, set, frozenset)):
            if len(o) and self._depth is not None and level >= self._depth:
                if isinstance(o, dict):
                    return "{...}"
                if isinstance(o, list):
                    return "[...]"
                if isinstance(o, tuple):
                    return "(...)"
                return "{...}" if isinstance(o, set) else "frozenset({...})"
            if id(o) in seen:
                return "<Recursion on %s with id=%d>" % (type(o).__name__, id(o))
            seen.append(id(o))
            if isinstance(o, dict):
                items = list(o.items())
                if self._sort:
                    items = _sorted(items, True)
                text = "{" + ", ".join([self._flat(k, seen, level + 1) + ": " +
                                        self._flat(v, seen, level + 1) for k, v in items]) + "}"
            elif isinstance(o, list):
                text = "[" + ", ".join([self._flat(x, seen, level + 1) for x in o]) + "]"
            elif isinstance(o, tuple):
                parts = [self._flat(x, seen, level + 1) for x in o]
                text = "(" + parts[0] + ",)" if len(parts) == 1 else "(" + ", ".join(parts) + ")"
            elif len(o) == 0:
                text = repr(o)
            else:
                text = "{" + ", ".join([self._flat(x, seen, level + 1) for x in _sorted(o, False)]) + "}"
                if isinstance(o, frozenset):
                    text = "frozenset(" + text + ")"
            seen.pop()
            return text
        if self._under and isinstance(o, int) and not isinstance(o, bool):
            return format(o, "_d")
        return repr(o)

    def _put(self, o, out, indent, allowance, seen, level):
        """o at column indent, with allowance columns wanted after it"""
        text = self._flat(o, seen, level)
        if len(text) <= self._width - indent - allowance or id(o) in seen or (
                self._depth is not None and level >= self._depth):
            out.append(text)
            return
        level += 1
        if isinstance(o, dict) and len(o):
            seen.append(id(o))
            out.append("{" + " " * (self._indent - 1))
            items = list(o.items())
            if self._sort:
                items = _sorted(items, True)
            inner = indent + self._indent
            last = len(items) - 1
            i = 0
            for k, v in items:
                key = self._flat(k, seen, level)
                out.append(key + ": ")
                self._put(v, out, inner + len(key) + 2, allowance + 1 if i == last else 1, seen, level)
                if i < last:
                    out.append(",\n" + " " * inner)
                i += 1
            out.append("}")
            seen.pop()
        elif isinstance(o, (list, tuple, set, frozenset)) and len(o):
            seen.append(id(o))
            close = "]"
            items = o
            if isinstance(o, list):
                out.append("[")
            elif isinstance(o, tuple):
                out.append("(")
                close = ",)" if len(o) == 1 else ")"
            else:
                items = _sorted(o, False)
                if isinstance(o, frozenset):
                    out.append("frozenset({")
                    close = "})"
                    indent += 10
                else:
                    out.append("{")
                    close = "}"
            self._items(list(items), out, indent, allowance + len(close), seen, level)
            out.append(close)
            seen.pop()
        elif isinstance(o, str) and len(o):
            self._text(o, out, indent, allowance, level)
        else:
            out.append(text)

    def _items(self, items, out, indent, allowance, seen, level):
        indent += self._indent
        if self._indent > 1:
            out.append(" " * (self._indent - 1))
        between = ",\n" + " " * indent
        lead = ""
        room = self._width - indent + 1
        left = room
        last = len(items) - 1
        for i in range(len(items)):
            x = items[i]
            if i == last:
                left -= allowance
                room -= allowance
            if self._compact:
                text = self._flat(x, seen, level)
                need = len(text) + 2
                if left < need:
                    left = room
                    if lead:
                        lead = between
                if left >= need:
                    left -= need
                    out.append(lead)
                    lead = ", "
                    out.append(text)
                    continue
            out.append(lead)
            lead = between
            self._put(x, out, indent, allowance if i == last else 1, seen, level)

    def _text(self, s, out, indent, allowance, level):
        """a long str in pieces, broken at white space"""
        lines = s.splitlines(True)
        if level == 1:
            indent += 1
            allowance += 1
        room = self._width - indent
        most = room
        chunks = []
        rep = ""
        for i in range(len(lines)):
            line = lines[i]
            rep = repr(line)
            if i == len(lines) - 1:
                most -= allowance
            if len(rep) <= most:
                chunks.append(rep)
                continue
            parts = _words(line)
            most2 = room
            current = ""
            for j in range(len(parts)):
                part = parts[j]
                if j == len(parts) - 1 and i == len(lines) - 1:
                    most2 -= allowance
                if len(repr(current + part)) > most2:
                    if current:
                        chunks.append(repr(current))
                    current = part
                else:
                    current += part
            if current:
                chunks.append(repr(current))
        if len(chunks) == 1:
            out.append(rep)
            return
        if level == 1:
            out.append("(")
        for i in range(len(chunks)):
            if i > 0:
                out.append("\n" + " " * indent)
            out.append(chunks[i])
        if level == 1:
            out.append(")")


def _words(line):
    """words, each with the white space after it"""
    out = []
    i = 0
    n = len(line)
    while i < n:
        j = i
        while j < n and not line[j].isspace():
            j += 1
        while j < n and line[j].isspace():
            j += 1
        out.append(line[i:j])
        i = j
    return out


def pformat(object, indent=1, width=80, depth=None, *, compact=False, sort_dicts=True,
            underscore_numbers=False):
    return PrettyPrinter(indent, width, depth, None, compact=compact, sort_dicts=sort_dicts,
                         underscore_numbers=underscore_numbers).pformat(object)


def pprint(object, stream=None, indent=1, width=80, depth=None, *, compact=False, sort_dicts=True,
           underscore_numbers=False):
    PrettyPrinter(indent, width, depth, stream, compact=compact, sort_dicts=sort_dicts,
                  underscore_numbers=underscore_numbers).pprint(object)


def pp(object, stream=None, indent=1, width=80, depth=None, *, compact=False, sort_dicts=False,
       underscore_numbers=False):
    PrettyPrinter(indent, width, depth, stream, compact=compact, sort_dicts=sort_dicts,
                  underscore_numbers=underscore_numbers).pprint(object)


def saferepr(object):
    return PrettyPrinter()._flat(object, [], 0)


def isreadable(object):
    return PrettyPrinter().isreadable(object)


def isrecursive(object):
    return PrettyPrinter().isrecursive(object)
