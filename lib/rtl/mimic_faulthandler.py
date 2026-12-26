# SPDX-License-Identifier: 0BSD
# faulthandler: a compiled program reports a crash itself and has no Python
# frames to list. What asks for a listing gets its head line.
import os
import select
import signal
import sys
from typing import Any

_TEXT = "Thread 0x%016x (most recent call first):\n  <no Python frame>\n"
_on = False
_later: Any = None
_handlers: Any = {}


def _fd(file: Any) -> int:
    if file is None:
        file = sys.stderr
    if isinstance(file, int):
        return file
    file.flush()
    return file.fileno()


def _write(fd: int, text: str) -> None:
    os.write(fd, text.encode("ascii"))


def enable(file: Any = None, all_threads: Any = True, c_stack: Any = True) -> None:
    global _on
    _fd(file)
    _on = True


def disable() -> bool:
    global _on
    was = _on
    _on = False
    return was


def is_enabled() -> bool:
    return _on


def dump_traceback(file: Any = None, all_threads: Any = True) -> None:
    _write(_fd(file), "Current thread 0x%016x (most recent call first):\n  <no Python frame>\n" % os.getpid())


def dump_c_stack(file: Any = None) -> None:
    _write(_fd(file), "Current thread's C stack trace (most recent call first):\n  <not available>\n")


def dump_traceback_later(timeout: Any, repeat: Any = False, file: Any = None, exit: Any = False) -> None:
    """A second process waits, so that a program without threads can ask too. It
    ends when the pipe closes: at the cancel, or with the program."""
    global _later
    if timeout <= 0:
        raise ValueError("timeout must be greater than 0")
    cancel_dump_traceback_later()
    fd = _fd(file)
    here = os.getpid()
    r, w = os.pipe()
    pid = os.fork()
    if pid:
        os.close(r)
        os.waitpid(pid, 0)
        _later = w
        return
    os.close(w)
    if os.fork():
        os._exit(0)
    s = int(timeout)
    us = int(round((timeout - s) * 1000000))
    while not select.select([r], [], [], timeout)[0]:
        _write(fd, "Timeout (%d:%02d:%02d%s)!\n" % (s // 3600, s // 60 % 60, s % 60, ".%06d" % us if us else ""))
        _write(fd, _TEXT % here)
        if exit:
            os.kill(here, signal.SIGKILL)
        if exit or not repeat:
            break
    os._exit(0)


def cancel_dump_traceback_later() -> None:
    global _later
    w: Any = _later
    _later = None
    if w is not None:
        os.close(w)


def register(signum: int, file: Any = None, all_threads: Any = True, chain: Any = False) -> None:
    if signum in (signal.SIGSEGV, signal.SIGFPE, signal.SIGABRT, signal.SIGBUS, signal.SIGILL):
        raise RuntimeError("signal %d cannot be registered, use enable() instead" % signum)
    fd = _fd(file)
    before: Any = signal.getsignal(signum)

    def handler(num: Any, frame: Any) -> None:
        dump_traceback(fd)
        if chain and callable(before):
            before(num, frame)

    signal.signal(signum, handler)
    if signum not in _handlers:
        _handlers[signum] = before


def unregister(signum: int) -> bool:
    if signum not in _handlers:
        return False
    signal.signal(signum, _handlers.pop(signum))
    return True
