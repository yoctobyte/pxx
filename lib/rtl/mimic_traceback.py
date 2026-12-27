# SPDX-License-Identifier: 0BSD
"""traceback for Nil Python, written from the documented behaviour.

A program has no frames to look at, so what is printed is what CPython prints
for an exception without a traceback: the exception itself, its notes, and the
exceptions it came from, but no "Traceback" heading and no "File" lines.
extract_tb and the like give an empty list.
"""
import sys

_CAUSE = "\nThe above exception was the direct cause of the following exception:\n\n"
_CONTEXT = "\nDuring handling of the above exception, another exception occurred:\n\n"


def _own_lines(e):
    if e is None:
        return ["NoneType: None\n"]
    name = type(e).__name__
    text = str(e)
    out = [name + ": " + text + "\n" if text else name + "\n"]
    for note in getattr(e, "__notes__", None) or []:
        for line in str(note).split("\n"):
            out.append(line + "\n")
    return out


def _lines(e, chain, seen):
    out = []
    if chain and e is not None:
        seen.append(id(e))
        cause = e.__cause__
        context = e.__context__
        if cause is not None:
            if id(cause) not in seen:
                out = _lines(cause, chain, seen) + [_CAUSE]
        elif context is not None and not e.__suppress_context__:
            if id(context) not in seen:
                out = _lines(context, chain, seen) + [_CONTEXT]
    return out + _own_lines(e)


def _pick(exc, value):
    """format_exception(e) and format_exception(type, e, tb) are both allowed"""
    return exc if isinstance(exc, BaseException) or value is None else value


def format_exception_only(exc, value=None, *, show_group=False):
    return _own_lines(_pick(exc, value))


def format_exception(exc, value=None, tb=None, limit=None, chain=True):
    return _lines(_pick(exc, value), chain, [])


def format_exc(limit=None, chain=True):
    return "".join(_lines(sys.exc_info()[1], chain, []))


def print_exception(exc, value=None, tb=None, limit=None, file=None, chain=True):
    text = "".join(_lines(_pick(exc, value), chain, []))
    if file is None:
        file = sys.stderr
    file.write(text)


def print_exc(limit=None, file=None, chain=True):
    print_exception(sys.exc_info()[1], None, None, limit, file, chain)


def print_last(limit=None, file=None, chain=True):
    raise ValueError("no last exception")


def extract_tb(tb, limit=None):
    return []


def extract_stack(f=None, limit=None):
    return []


def walk_tb(tb):
    return iter([])


def walk_stack(f):
    return iter([])


def format_tb(tb, limit=None):
    return []


def format_stack(f=None, limit=None):
    return []


def format_list(extracted_list):
    return []


def print_tb(tb, limit=None, file=None):
    pass


def print_stack(f=None, limit=None, file=None):
    pass
