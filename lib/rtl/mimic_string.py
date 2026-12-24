# SPDX-License-Identifier: 0BSD
"""mimic_string -- Python's `string`: the constants, capwords, Template, Formatter.

Differs, knowingly: a Template subclass's own `pattern` and `flags` are not
used; `delimiter`, `idpattern` and `braceidpattern` are, but Template itself
has no such attributes to read.
"""

import re
from typing import Any

import _pxxattr

whitespace = " \t\n\r\v\f"
ascii_lowercase = "abcdefghijklmnopqrstuvwxyz"
ascii_uppercase = "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
ascii_letters = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ"
digits = "0123456789"
hexdigits = "0123456789abcdefABCDEF"
octdigits = "01234567"
punctuation = "!\"#$%&'()*+,-./:;<=>?@[\\]^_`{|}~"
printable = "0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ" \
    "!\"#$%&'()*+,-./:;<=>?@[\\]^_`{|}~ \t\n\r\v\f"


def capwords(s, sep=None):
    # with a separator, runs of it stay and nothing is stripped
    if sep is None:
        return " ".join([w.capitalize() for w in s.split()])
    return sep.join([w.capitalize() for w in s.split(sep)])


class Template:
    # a subclass sets delimiter, idpattern or braceidpattern; class attributes
    # here would keep the class, and `re`, in every program that imports string
    def __init__(self, template):
        self.template = template

    def _scan(self):
        # (literal text, kind, name, position) per placeholder; kind "" at the end
        # (an invalid one is reported behind its delimiter)
        me: Any = self
        delim = str(_pxxattr.attr_or(me, "delimiter", "$"))
        text = self.template
        name = re.compile(str(_pxxattr.attr_or(me, "idpattern", "[_a-z][_a-z0-9]*")), re.IGNORECASE)
        braced: Any = name
        inner = _pxxattr.attr_or(me, "braceidpattern", None)
        if inner is not None:
            braced = re.compile(str(inner), re.IGNORECASE)
        out = []
        start = 0
        while True:
            at = text.find(delim, start)
            if at < 0:
                out.append((text[start:], "", "", at))
                return out
            rest = at + len(delim)
            if text.startswith(delim, rest):
                out.append((text[start:at] + delim, "escaped", "", at))
                start = rest + len(delim)
                continue
            m = name.match(text, rest)
            if m and m.end() > rest:
                out.append((text[start:at], "named", m.group(0), at))
                start = m.end()
                continue
            if text.startswith("{", rest):
                m = braced.match(text, rest + 1)
                if m and text.startswith("}", m.end()):
                    out.append((text[start:at], "braced", m.group(0), at))
                    start = m.end() + 1
                    continue
            out.append((text[start:at], "invalid", "", rest))
            start = rest

    def _invalid(self, at):
        lines = self.template[:at].splitlines(keepends=True)
        if not lines:
            col = 1
            line = 1
        else:
            col = at - len("".join(lines[:-1]))
            line = len(lines)
        raise ValueError("Invalid placeholder in string: line " + str(line) + ", col " + str(col))

    def substitute(self, mapping: Any = None, /, **kws):
        out = []
        for literal, kind, name, at in self._scan():
            out.append(literal)
            if kind == "named" or kind == "braced":
                if name in kws or mapping is None:
                    out.append(str(kws[name]))
                else:
                    out.append(str(mapping[name]))
            elif kind == "invalid":
                self._invalid(at)
        return "".join(out)

    def safe_substitute(self, mapping: Any = None, /, **kws):
        delim = str(_pxxattr.attr_or(self, "delimiter", "$"))
        out = []
        for literal, kind, name, at in self._scan():
            out.append(literal)
            if kind == "named" or kind == "braced":
                try:
                    if name in kws or mapping is None:
                        out.append(str(kws[name]))
                    else:
                        out.append(str(mapping[name]))
                except KeyError:
                    if kind == "braced":
                        out.append(delim + "{" + name + "}")
                    else:
                        out.append(delim + name)
            elif kind == "invalid":
                out.append(delim)
        return "".join(out)

    def is_valid(self):
        for literal, kind, name, at in self._scan():
            if kind == "invalid":
                return False
        return True

    def get_identifiers(self):
        ids = []
        for literal, kind, name, at in self._scan():
            if name and name not in ids:
                ids.append(name)
        return ids


def _split_field(text, i):
    # a replacement field's name, conversion and spec; i is behind its '{'
    n = len(text)
    start = i
    bracket = False
    while i < n:
        c = text[i]
        if c == "[":
            bracket = True
        elif c == "]":
            bracket = False
        elif bracket:
            pass
        elif c == "{":
            raise ValueError("unexpected '{' in field name")
        elif c == "}" or c == ":" or c == "!":
            break
        i = i + 1
    if i >= n:
        if start == n:
            raise ValueError("Single '{' encountered in format string")
        raise ValueError("expected '}' before end of string")
    name = text[start:i]
    conversion = None
    if text[i] == "!":
        if i + 1 >= n:
            raise ValueError("end of string while looking for conversion specifier")
        conversion = text[i + 1]
        i = i + 2
        if i >= n:
            raise ValueError("unmatched '{' in format spec")
        if text[i] == "}":
            return name, "", conversion, i + 1
        if text[i] != ":":
            raise ValueError("expected ':' after conversion specifier")
    if text[i] == "}":
        return name, "", conversion, i + 1
    i = i + 1
    start = i
    depth = 1
    while i < n:
        if text[i] == "{":
            depth = depth + 1
        elif text[i] == "}":
            depth = depth - 1
            if depth == 0:
                return name, text[start:i], conversion, i + 1
        i = i + 1
    raise ValueError("unmatched '{' in format spec")


def _index_of(text):
    if text.isdecimal() and text.isascii():
        return int(text)
    return text


def _split_name(field_name):
    # "a.b[0]" -> "a", [(True, "b"), (False, 0)]
    n = len(field_name)
    i = 0
    while i < n and field_name[i] != "." and field_name[i] != "[":
        i = i + 1
    first: Any = _index_of(field_name[:i])
    rest = []
    while i < n:
        if field_name[i] == ".":
            start = i + 1
            i = start
            while i < n and field_name[i] != "." and field_name[i] != "[":
                i = i + 1
            if i == start:
                raise ValueError("Empty attribute in format string")
            rest.append((True, field_name[start:i]))
        elif field_name[i] == "[":
            start = i + 1
            i = field_name.find("]", start)
            if i < 0:
                raise ValueError("Missing ']' in format string")
            if i == start:
                raise ValueError("Empty attribute in format string")
            rest.append((False, _index_of(field_name[start:i])))
            i = i + 1
        else:
            raise ValueError("Only '.' or '[' may follow ']' in format field specifier")
    return first, rest


class Formatter:
    def format(self, format_string, /, *args, **kwargs):
        return self.vformat(format_string, args, kwargs)

    def vformat(self, format_string: Any, args: Any, kwargs: Any):
        used = set()
        result, auto = self._vformat(format_string, args, kwargs, used, 2, 0)
        self.check_unused_args(used, args, kwargs)
        return result

    def _vformat(self, format_string: Any, args: Any, kwargs: Any, used: Any, depth, auto: Any):
        # auto: the next automatic number, or None once a number was given
        if depth < 0:
            raise ValueError("Max string recursion exceeded")
        out = []
        for literal, field_name, spec, conversion in self.parse(format_string):
            if literal:
                out.append(literal)
            if field_name is None:
                continue
            first, rest = _split_name(field_name)
            if first == "":
                if auto is None:
                    raise ValueError("cannot switch from manual field specification to"
                                     " automatic field numbering")
                field_name = str(auto) + field_name
                auto = auto + 1
            elif isinstance(first, int):
                if auto:
                    raise ValueError("cannot switch from automatic field numbering to"
                                     " manual field specification")
                auto = None
            obj: Any = None
            obj, key = self.get_field(field_name, args, kwargs)
            used.add(key)
            obj = self.convert_field(obj, conversion)
            spec, auto = self._vformat(spec, args, kwargs, used, depth - 1, auto)
            out.append(self.format_field(obj, spec))
        return "".join(out), auto

    def get_value(self, key: Any, args: Any, kwargs: Any) -> Any:
        if isinstance(key, int):
            return args[key]
        return kwargs[key]

    def check_unused_args(self, used_args: Any, args: Any, kwargs: Any):
        pass

    def format_field(self, value: Any, format_spec: Any) -> Any:
        return format(value, format_spec)

    def convert_field(self, value: Any, conversion: Any) -> Any:
        if conversion is None:
            return value
        if conversion == "s":
            return str(value)
        if conversion == "r":
            return repr(value)
        if conversion == "a":
            return ascii(value)
        raise ValueError("Unknown conversion specifier " + str(conversion))

    def parse(self, format_string: Any) -> Any:
        text = str(format_string)
        n = len(text)
        i = 0
        start = 0
        while i < n:
            c = text[i]
            if c != "{" and c != "}":
                i = i + 1
                continue
            if i + 1 < n and text[i + 1] == c:
                yield text[start:i + 1], None, None, None
                i = i + 2
                start = i
                continue
            if c == "}":
                raise ValueError("Single '}' encountered in format string")
            literal = text[start:i]
            name, spec, conversion, i = _split_field(text, i + 1)
            start = i
            yield literal, name, spec, conversion
        if start < n:
            yield text[start:], None, None, None

    def get_field(self, field_name: Any, args: Any, kwargs: Any) -> Any:
        first, rest = _split_name(field_name)
        obj: Any = self.get_value(first, args, kwargs)
        for is_attr, key in rest:
            if is_attr:
                obj = _pxxattr.attr(obj, key)
            else:
                obj = obj[key]
        return obj, first
