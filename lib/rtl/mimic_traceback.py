# SPDX-License-Identifier: 0BSD
"""traceback for Nil Python, written from the documented behaviour.

A program has no frames to look at, so what is printed is what CPython prints
for an exception without a traceback: the exception itself, its notes, and the
exceptions it came from, but no "Traceback" heading and no "File" lines.
extract_tb and the like give an empty list, and a TracebackException has an
empty stack.
"""
import linecache
import sys
from typing import Any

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
    return StackSummary()


def extract_stack(f=None, limit=None):
    return StackSummary()


def walk_tb(tb):
    return iter([])


def walk_stack(f):
    return iter([])


def format_tb(tb, limit=None):
    return []


def format_stack(f=None, limit=None):
    return []


def format_list(extracted_list):
    return StackSummary.from_list(extracted_list).format()


def print_tb(tb, limit=None, file=None):
    pass


def print_stack(f=None, limit=None, file=None):
    pass


class FrameSummary:
    """One entry of a stack: file, line number, function and source line."""

    def __init__(self, filename: Any, lineno: Any, name: Any, *, lookup_line: Any = True,
                 locals: Any = None, line: Any = None, end_lineno: Any = None,
                 colno: Any = None, end_colno: Any = None):
        self.filename = filename
        self.lineno = lineno
        self.name = name
        self.locals = None if locals is None else {k: repr(v) for k, v in locals.items()}
        self.end_lineno = lineno if end_lineno is None else end_lineno
        self.colno = colno
        self.end_colno = end_colno
        self._line = line
        if lookup_line and line is None:
            self._find()

    def _find(self) -> Any:
        if self._line is None and self.lineno is not None:
            self._line = linecache.getline(self.filename, self.lineno)
        return self._line

    @property
    def line(self) -> Any:
        text = self._find()
        return None if text is None else text.strip()

    def __eq__(self, other: Any) -> bool:
        if isinstance(other, FrameSummary):
            return (self.filename == other.filename and self.lineno == other.lineno
                    and self.name == other.name and self.locals == other.locals)
        if isinstance(other, tuple):
            return (self.filename, self.lineno, self.name, self.line) == other
        return False

    def __getitem__(self, i: Any) -> Any:
        return (self.filename, self.lineno, self.name, self.line)[i]

    def __iter__(self) -> Any:
        return iter([self.filename, self.lineno, self.name, self.line])

    def __len__(self) -> int:
        return 4

    def __repr__(self) -> str:
        return f"<FrameSummary file {self.filename}, line {self.lineno} in {self.name}>"


class StackSummary(list):
    """A list of FrameSummary."""

    @classmethod
    def extract(cls, frame_gen: Any, *, limit: Any = None, lookup_lines: Any = True,
                capture_locals: Any = False) -> Any:
        out = StackSummary()
        for f, lineno in frame_gen:
            code = f.f_code
            out.append(FrameSummary(code.co_filename, lineno, code.co_name, lookup_line=lookup_lines,
                                    locals=f.f_locals if capture_locals else None))
        if limit is not None:
            if limit >= 0:
                del out[limit:]
            else:
                del out[:limit]
        return out

    @classmethod
    def from_list(cls, a_list: Any) -> Any:
        out = StackSummary()
        for entry in a_list:
            if isinstance(entry, FrameSummary):
                out.append(entry)
            else:
                filename, lineno, name, line = entry
                out.append(FrameSummary(filename, lineno, name, line=line))
        return out

    def format_frame_summary(self, frame_summary: Any) -> str:
        text = f'  File "{frame_summary.filename}", line {frame_summary.lineno}, in {frame_summary.name}\n'
        if frame_summary.line:
            text += "    " + frame_summary.line + "\n"
        if frame_summary.locals:
            for name, value in sorted(frame_summary.locals.items()):
                text += f"    {name} = {value}\n"
        return text

    def format(self) -> Any:
        out = []
        last = None
        count = 0
        for f in self:
            key = (f.filename, f.lineno, f.name)
            if key == last:
                count += 1
            else:
                if count > 3:
                    out.append(_repeated(count - 3))
                last = key
                count = 1
            if count <= 3:
                out.append(self.format_frame_summary(f))
        if count > 3:
            out.append(_repeated(count - 3))
        return out


def _repeated(n: int) -> str:
    return f"  [Previous line repeated {n} more time{'s' if n > 1 else ''}]\n"


class TracebackException:
    """An exception kept as text, ready to be printed later."""

    def __init__(self, exc_type: Any, exc_value: Any, exc_traceback: Any = None, *, limit: Any = None,
                 lookup_lines: Any = True, capture_locals: Any = False, compact: Any = False,
                 _seen: Any = None):
        seen = [] if _seen is None else _seen
        seen.append(id(exc_value))
        self.exc_type = exc_type
        self.stack = StackSummary()
        self.__notes__ = getattr(exc_value, "__notes__", None)
        self._str = str(exc_value)
        self._own = _own_lines(exc_value)
        self.__suppress_context__ = exc_value.__suppress_context__ if exc_value is not None else False
        self.__cause__ = None
        self.__context__ = None
        if exc_value is not None:
            cause = exc_value.__cause__
            context = exc_value.__context__
            if cause is not None and id(cause) not in seen:
                self.__cause__ = TracebackException(type(cause), cause, None, _seen=seen)
            if context is not None and id(context) not in seen and not (compact and cause is not None):
                self.__context__ = TracebackException(type(context), context, None, _seen=seen)

    @classmethod
    def from_exception(cls, exc: Any, *args: Any, **kwargs: Any) -> Any:
        return TracebackException(type(exc), exc, None, *args, **kwargs)

    @property
    def exc_type_str(self) -> str:
        return self.exc_type.__name__

    def __str__(self) -> str:
        return self._str

    def format_exception_only(self, *, show_group: Any = False) -> Any:
        return iter(self._own)

    def format(self, *, chain: Any = True) -> Any:
        out = []
        if chain:
            if self.__cause__ is not None:
                out = list(self.__cause__.format()) + [_CAUSE]
            elif self.__context__ is not None and not self.__suppress_context__:
                out = list(self.__context__.format()) + [_CONTEXT]
        if len(self.stack) > 0:
            out.append("Traceback (most recent call last):\n")
            out = out + self.stack.format()
        return iter(out + self._own)

    def print(self, *, file: Any = None, chain: Any = True) -> None:
        if file is None:
            file = sys.stderr
        for line in self.format(chain=chain):
            file.write(line)
