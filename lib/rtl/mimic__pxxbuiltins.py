# SPDX-License-Identifier: 0BSD
# `builtins.print` in a module with a print of its own (PySubBuiltinsMod): the
# builtin under a name nobody has.
import os
from typing import Any


def b_print(*a: Any, sep: Any = " ", end: Any = "\n", file: Any = None, flush: Any = False) -> None:
    print(*a, sep=" " if sep is None else sep, end="\n" if end is None else end, file=file, flush=flush)


def b_open(file: Any, mode: Any = "r", buffering: Any = -1, encoding: Any = None, errors: Any = None,
           newline: Any = None, closefd: Any = True, opener: Any = None) -> Any:
    if opener is None or isinstance(file, int):
        return open(file, mode, buffering, encoding, errors, newline, closefd)
    flags = os.O_CLOEXEC
    if "+" in mode:
        flags |= os.O_RDWR
    elif "r" not in mode:
        flags |= os.O_WRONLY
    if "w" in mode:
        flags |= os.O_CREAT | os.O_TRUNC
    elif "a" in mode:
        flags |= os.O_CREAT | os.O_APPEND
    elif "x" in mode:
        flags |= os.O_CREAT | os.O_EXCL
    fd: Any = opener(file, flags)
    if not isinstance(fd, int):
        raise TypeError("expected integer from opener")
    if fd < 0:
        raise ValueError("opener returned %d" % fd)
    f = open(fd, mode, buffering, encoding, errors, newline)
    f.name = file
    return f


def b_input(prompt: Any = "") -> str:
    return input(prompt)


def b_len(x: Any) -> int:
    return len(x)


def b_repr(x: Any) -> str:
    return repr(x)


def b_hash(x: Any) -> int:
    return hash(x)


def b_abs(x: Any) -> Any:
    return abs(x)


def b_round(x: Any, n: Any = None) -> Any:
    return round(x) if n is None else round(x, n)


def b_pow(x: Any, y: Any, m: Any = None) -> Any:
    return pow(x, y) if m is None else pow(x, y, m)


def b_divmod(x: Any, y: Any) -> Any:
    return divmod(x, y)


def b_sum(x: Any, start: Any = 0) -> Any:
    return sum(x, start)


def b_sorted(x: Any, key: Any = None, reverse: Any = False) -> list:
    return sorted(x, key=key, reverse=reverse)


def b_min(*a: Any, key: Any = None) -> Any:
    return min(*a, key=key)


def b_max(*a: Any, key: Any = None) -> Any:
    return max(*a, key=key)


def b_any(x: Any) -> bool:
    return any(x)


def b_all(x: Any) -> bool:
    return all(x)


def b_iter(x: Any) -> Any:
    return iter(x)


def b_reversed(x: Any) -> Any:
    return reversed(x)


def b_enumerate(x: Any, start: Any = 0) -> Any:
    return enumerate(x, start)


def b_zip(*a: Any) -> Any:
    return zip(*a)


def b_map(f: Any, *a: Any) -> Any:
    return map(f, *a)


def b_filter(f: Any, x: Any) -> Any:
    return filter(f, x)


def b_id(x: Any) -> int:
    return id(x)


def b_chr(x: Any) -> str:
    return chr(x)


def b_ord(x: Any) -> int:
    return ord(x)


def b_hex(x: Any) -> str:
    return hex(x)


def b_oct(x: Any) -> str:
    return oct(x)


def b_bin(x: Any) -> str:
    return bin(x)


def b_ascii(x: Any) -> str:
    return ascii(x)


def b_format(x: Any, spec: Any = "") -> str:
    return format(x, spec)


def b_callable(x: Any) -> bool:
    return callable(x)


def b_range(a: Any, b: Any = None, c: Any = 1) -> Any:
    return range(a) if b is None else range(a, b, c)


class _Unset:
    pass


unset: Any = _Unset()


def locals_of(pairs: Any) -> Any:
    """locals(): the names of the def that are bound by now"""
    r: Any = {}
    for k, v in pairs:
        if v is not unset:
            r[k] = v
    return r
