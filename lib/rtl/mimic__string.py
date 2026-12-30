# SPDX-License-Identifier: 0BSD
"""What string.Formatter and logging ask of the format strings themselves."""
from typing import Any


def formatter_field_name_split(name: str) -> Any:
    """`a.b[0]`: ("a", iterator of (True, "b"), (False, 0))"""
    i = 0
    n = len(name)
    while i < n and name[i] not in ".[":
        i += 1
    first: Any = name[:i]
    if first.isdigit():
        first = int(first)
    rest: list = []
    while i < n:
        c = name[i]
        i += 1
        j = i
        if c == ".":
            while j < n and name[j] not in ".[":
                j += 1
            if j == i:
                raise ValueError("Empty attribute in format string")
            rest.append((True, name[i:j]))
            i = j
        elif c == "[":
            while j < n and name[j] != "]":
                j += 1
            if j >= n:
                raise ValueError("Missing ']' in format string")
            if j == i:
                raise ValueError("Empty attribute in format string")
            w: Any = name[i:j]
            rest.append((False, int(w) if w.isdigit() else w))
            i = j + 1
        else:
            raise ValueError("Only '.' or '[' may follow ']' in format field specifier")
    return first, iter(rest)


def formatter_parser(text: str) -> Any:
    """the pieces of a format string: (literal, field, spec, conversion)"""
    import string
    return iter(list(string.Formatter().parse(text)))
