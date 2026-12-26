# SPDX-License-Identifier: 0BSD
# readline: line editing, history and completion for input(), with the usual
# Emacs keys. On a terminal only, as in CPython: anything else is read plainly.
import os
import re
import sys
import termios
from typing import Any

import _pxxinput

backend = "readline"

_history: list = []
_limit = -1
_auto = True
_completer: Any = None
_delims = " \t\n`~!@#$%^&*()-=+[{]}\\|;:'\",<>/?"
_startup: Any = None
_pre_input: Any = None
_show: Any = None
_tab_completes = False
_begidx = 0
_endidx = 0
_kind = 0
_killed = ""
_killing = False              # the key before this one cut too


class _Line:
    def __init__(self) -> None:
        self.text: str = ""
        self.pos: int = 0
        self.prompt: str = ""
        self.width: int = 0        # of the prompt's last line
        self.row: int = 0          # the cursor's, below the prompt's last line
        self.pending: bytes = b""
        self.live: bool = False


_line = _Line()


# ---- history

def add_history(string: str) -> None:
    _history.append(string)


def clear_history() -> None:
    del _history[:]


def get_current_history_length() -> int:
    return len(_history)


def get_history_item(index: int) -> Any:
    return _history[index - 1] if 1 <= index <= len(_history) else None


def _checked(pos: int) -> None:
    if pos < 0:
        raise ValueError("History index cannot be negative")
    if pos >= len(_history):
        raise ValueError("No history item at position %d" % pos)


def remove_history_item(pos: int) -> None:
    _checked(pos)
    del _history[pos]


def replace_history_item(pos: int, line: str) -> None:
    _checked(pos)
    _history[pos] = line


def set_auto_history(enabled: Any) -> None:
    global _auto
    _auto = bool(enabled)


def get_history_length() -> int:
    return _limit


def set_history_length(length: int) -> None:
    global _limit
    _limit = length


def _file(filename: Any) -> Any:
    return os.path.expanduser("~/.history") if filename is None else filename


def read_history_file(filename: Any = None) -> None:
    with open(_file(filename), encoding="utf-8", errors="surrogateescape", newline="\n") as f:
        for line in f.read().split("\n"):
            if line:
                _history.append(line)


def _shorten(filename: Any) -> None:
    if _limit < 0:
        return
    with open(filename, encoding="utf-8", errors="surrogateescape", newline="\n") as f:
        lines = f.read().splitlines(True)
    if len(lines) > _limit:
        with open(filename, "w", encoding="utf-8", errors="surrogateescape", newline="\n") as f:
            f.write("".join(lines[len(lines) - _limit:]))


def _save(filename: Any, lines: list, flags: int) -> None:
    fd = os.open(filename, flags, 0o600)
    try:
        os.write(fd, "".join([s + "\n" for s in lines]).encode("utf-8", "surrogateescape"))
    finally:
        os.close(fd)
    _shorten(filename)


def write_history_file(filename: Any = None) -> None:
    _save(_file(filename), _history, os.O_WRONLY | os.O_CREAT | os.O_TRUNC)


def append_history_file(nelements: int, filename: Any = None) -> None:
    if nelements < 0:
        raise ValueError("nelements must be positive")
    n = min(nelements, len(_history))
    _save(_file(filename), _history[len(_history) - n:], os.O_WRONLY | os.O_APPEND)


# ---- settings

def set_completer(function: Any = None) -> None:
    global _completer
    _completer = function


def get_completer() -> Any:
    return _completer


def set_completer_delims(string: str) -> None:
    global _delims
    _delims = string


def get_completer_delims() -> str:
    return _delims


def set_completion_display_matches_hook(function: Any = None) -> None:
    global _show
    _show = function


def set_startup_hook(function: Any = None) -> None:
    global _startup
    _startup = function


def set_pre_input_hook(function: Any = None) -> None:
    global _pre_input
    _pre_input = function


def get_begidx() -> int:
    return _begidx


def get_endidx() -> int:
    return _endidx


def get_completion_type() -> int:
    return _kind


def parse_and_bind(string: str) -> None:
    global _tab_completes
    key, colon, what = string.partition(":")
    name = key.strip().lower().strip('"')
    if colon and name in ("tab", "\\t", "control-i", "c-i", "\\c-i"):
        _tab_completes = "complete" in what


def read_init_file(filename: Any = None) -> None:
    if filename is None:
        filename = os.path.expanduser("~/.inputrc")
    with open(filename) as f:
        for line in f:
            line = line.strip()
            if line and line[0] not in "#$":
                parse_and_bind(line)


# ---- the line being edited

def get_line_buffer() -> str:
    return _line.text


def insert_text(string: str) -> None:
    e = _line
    e.text = e.text[:e.pos] + string + e.text[e.pos:]
    e.pos += len(string)


def redisplay() -> None:
    if _line.live:
        _draw()


def _out(s: str) -> None:
    sys.stdout.write(s)
    sys.stdout.flush()


def _columns() -> int:
    try:
        n = os.get_terminal_size(1).columns
    except OSError:
        n = 0
    return n if n > 0 else 80


def _cells(s: str) -> str:
    """What is shown of s: a control character takes two places."""
    out = []
    for c in s:
        out.append("^" + chr(ord(c) ^ 64) if c < " " or c == "\x7f" else c)
    return "".join(out)


def _draw() -> None:
    e = _line
    cols = _columns()
    shown = _cells(e.text)
    at = e.width + len(_cells(e.text[:e.pos]))
    end = e.width + len(shown)
    s = "\r"
    if e.row:
        s += "\x1b[%dA" % e.row
    s += e.prompt + shown + "\x1b[K"
    if end % cols == 0 and end > 0:
        s += "\r\n"
    s += "\x1b[J"
    up = end // cols - at // cols
    if up:
        s += "\x1b[%dA" % up
    s += "\r"
    if at % cols:
        s += "\x1b[%dC" % (at % cols)
    e.row = at // cols
    _out(s)


def _byte() -> int:
    e = _line
    if not e.pending:
        e.pending = os.read(0, 1024)
        if not e.pending:
            return -1
    b = e.pending[0]
    e.pending = e.pending[1:]
    return b


def _key() -> str:
    """A character, or the name of a key; '' at the end of the input."""
    b = _byte()
    if b < 0:
        return ""
    if b == 27:
        b = _byte()
        if b in (91, 79):              # ESC [ or ESC O
            seq = ""
            while True:
                b = _byte()
                if b < 0:
                    return ""
                seq += chr(b)
                if 64 <= b <= 126:
                    break
            return "esc[" + seq
        return "" if b < 0 else "esc" + chr(b)
    if b < 128:
        return chr(b)
    n = 1 if b < 0xE0 else 2 if b < 0xF0 else 3
    raw = bytes([b])
    for i in range(n):
        b = _byte()
        if b < 0:
            break
        raw += bytes([b])
    return raw.decode("utf-8", "surrogateescape")


def _back(blank: bool) -> int:
    """Where the word before the cursor starts."""
    e = _line
    i = e.pos
    while i > 0 and (e.text[i - 1] == " " if blank else not e.text[i - 1].isalnum()):
        i -= 1
    while i > 0 and (e.text[i - 1] != " " if blank else e.text[i - 1].isalnum()):
        i -= 1
    return i


def _ahead() -> int:
    e = _line
    i = e.pos
    while i < len(e.text) and not e.text[i].isalnum():
        i += 1
    while i < len(e.text) and e.text[i].isalnum():
        i += 1
    return i


def _cut(a: int, b: int, keep: bool) -> None:
    global _killed
    e = _line
    if keep:
        # one after another add up
        cut = e.text[a:b]
        if not _killing:
            _killed = cut
        elif b == e.pos and a < b:
            _killed = cut + _killed
        else:
            _killed += cut
    e.text = e.text[:a] + e.text[b:]
    e.pos = a


def _complete(again: bool) -> None:
    global _begidx, _endidx, _kind
    e = _line
    f: Any = _completer
    if f is None:
        return
    start = e.pos
    while start > 0 and e.text[start - 1] not in _delims:
        start -= 1
    _begidx = start
    _endidx = e.pos
    _kind = 63 if again else 9
    word = e.text[start:e.pos]
    found: list = []
    while True:
        try:
            m: Any = f(word, len(found))
        except Exception:
            m = None
        if m is None:
            break
        found.append(str(m))
    if not found:
        _out("\x07")
        return
    found = sorted(set(found))
    common: str = found[0]
    for m in found:
        while not m.startswith(common):
            common = common[:-1]
    if common and (len(found) == 1 or len(common) >= len(word)):
        e.text = e.text[:start] + common + e.text[e.pos:]
        e.pos = start + len(common)
    if len(found) == 1:
        return
    if not again:
        _out("\x07")
        return
    most = 0
    for m in found:
        most = max(most, len(m))
    show: Any = _show
    if show is not None:
        show(common, found, most)
        return
    cols = max(1, _columns() // (most + 2))
    rows = (len(found) + cols - 1) // cols
    s = "\r\n"
    for r in range(rows):
        s += "".join([found[i].ljust(most + 2) for i in range(r, len(found), rows)]).rstrip() + "\r\n"
    e.row = 0
    _out(s)


def _search() -> str:
    """Ctrl-R. The key that ended it, for the caller to act on."""
    e = _line
    what = ""
    at = len(_history)
    kept = e.text
    while True:
        _out("\r\x1b[J(reverse-i-search)`" + what + "': " + e.text)
        k = _key()
        if k in ("\x7f", "\x08"):
            what = what[:-1]
            at = len(_history)
        elif k == "\x12":
            at -= 1
        elif k == "\x07":
            e.text = kept
            e.pos = len(kept)
            return "none"
        elif len(k) == 1 and k >= " ":
            what += k
            at = min(at, len(_history) - 1)
        else:
            e.row = 0
            _out("\r\x1b[J")
            return k
        i = min(at, len(_history) - 1)
        while i >= 0 and what not in _history[i]:
            i -= 1
        if i >= 0 and what:
            at = i
            e.text = _history[i]
            e.pos = e.text.index(what)
        else:
            at = max(at, 0)
            _out("\x07")


def _edit() -> bool:
    """False: the end of the input."""
    global _killing
    _killing = False
    e = _line
    lines = _history + [e.text]
    at = len(lines) - 1
    tabs = 0
    while True:
        k = _key()
        if k == "\x12":
            k = _search()
            if k == "none":
                _draw()
                continue
        if k == "\t" and _tab_completes:
            tabs += 1
            _complete(tabs > 1)
            _draw()
            continue
        tabs = 0
        n = len(e.text)
        if k == "" or k == "\x04" and not n:
            return False
        if k in ("\r", "\n"):
            e.pos = n
            _draw()
            return True
        if k in ("\x01", "esc[H", "esc[1~", "esc[7~"):
            e.pos = 0
        elif k in ("\x05", "esc[F", "esc[4~", "esc[8~"):
            e.pos = n
        elif k in ("\x02", "esc[D"):
            e.pos = max(0, e.pos - 1)
        elif k in ("\x06", "esc[C"):
            e.pos = min(n, e.pos + 1)
        elif k in ("escb", "esc[1;5D", "esc[1;3D"):
            e.pos = _back(False)
        elif k in ("escf", "esc[1;5C", "esc[1;3C"):
            e.pos = _ahead()
        elif k in ("\x7f", "\x08"):
            if e.pos:
                _cut(e.pos - 1, e.pos, False)
        elif k in ("\x04", "esc[3~"):
            if e.pos < n:
                _cut(e.pos, e.pos + 1, False)
        elif k == "\x0b":
            _cut(e.pos, n, True)
        elif k == "\x15":
            _cut(0, e.pos, True)
        elif k == "\x17":
            _cut(_back(True), e.pos, True)
        elif k in ("esc\x7f", "esc\x08"):
            _cut(_back(False), e.pos, True)
        elif k == "escd":
            _cut(e.pos, _ahead(), True)
        elif k == "\x19":
            insert_text(_killed)
        elif k == "\x14":
            if e.pos and n > 1:
                if e.pos == n:
                    e.pos -= 1
                p = e.pos
                e.text = e.text[:p - 1] + e.text[p] + e.text[p - 1] + e.text[p + 1:]
                e.pos += 1
        elif k == "\x0c":
            e.row = 0
            _out("\x1b[H\x1b[2J")
        elif k in ("\x10", "esc[A", "\x0e", "esc[B", "esc<", "esc>"):
            to = at
            if k in ("\x10", "esc[A"):
                to -= 1
            elif k == "esc<":
                to = 0
            elif k == "esc>":
                to = len(lines) - 1
            else:
                to += 1
            if 0 <= to < len(lines):
                lines[at] = e.text
                at = to
                e.text = lines[at]
                e.pos = len(e.text)
            else:
                _out("\x07")
        elif k[0] >= " " and len(k) == 1 or k == "\t":
            insert_text(k)
        _killing = k in ("\x0b", "\x15", "\x17", "esc\x7f", "esc\x08", "escd")
        _draw()


def _input(prompt: str) -> str:
    out: Any = sys.stdout
    if not (os.isatty(0) and os.isatty(1) and sys.stdin is sys.__stdin__ and out is sys.__stdout__):
        _out(prompt)
        s = sys.stdin.readline()
        if not s:
            raise EOFError("EOF when reading a line")
        return s[:-1] if s.endswith("\n") else s
    e = _line
    e.text = ""
    e.pos = 0
    e.row = 0
    # \001 and \002 enclose what takes no room
    head, nl, last = prompt.rpartition("\n")
    e.prompt = last.replace("\x01", "").replace("\x02", "")
    e.width = len(re.sub("\x1b\\[[0-9;?]*[ -/]*[@-~]", "", re.sub("\x01[^\x02]*\x02", "", last)))
    hook: Any = _startup
    if hook is not None:
        hook()
    old: Any = termios.tcgetattr(0)
    raw: Any = termios.tcgetattr(0)
    raw[0] = raw[0] & ~(termios.ICRNL | termios.INLCR | termios.IXON)
    raw[3] = raw[3] & ~(termios.ICANON | termios.ECHO | termios.IEXTEN)
    raw[6][termios.VMIN] = 1
    raw[6][termios.VTIME] = 0
    termios.tcsetattr(0, termios.TCSADRAIN, raw)
    done = False
    try:
        e.live = True
        _out((head + nl).replace("\x01", "").replace("\x02", ""))
        _draw()
        hook = _pre_input
        if hook is not None:
            hook()
            _draw()
        done = _edit()
        if done:
            _out("\r\n")
    finally:
        e.live = False
        termios.tcsetattr(0, termios.TCSADRAIN, old)
    if not done:
        raise EOFError("EOF when reading a line")
    if _auto and e.text and (not _history or _history[len(_history) - 1] != e.text):
        _history.append(e.text)
    return e.text


_pxxinput.in_hook(_input)
