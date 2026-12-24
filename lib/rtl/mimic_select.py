# SPDX-License-Identifier: 0BSD
"""select: waiting for descriptors, with select, poll and epoll."""
from typing import Any
import _pxxsel

error = OSError

POLLIN = 1
POLLPRI = 2
POLLOUT = 4
POLLERR = 8
POLLHUP = 16
POLLNVAL = 32
POLLRDNORM = 64
POLLRDBAND = 128
POLLWRNORM = 256
POLLWRBAND = 512
POLLMSG = 1024
POLLRDHUP = 8192

EPOLLIN = 1
EPOLLPRI = 2
EPOLLOUT = 4
EPOLLERR = 8
EPOLLHUP = 16
EPOLLRDNORM = 64
EPOLLRDBAND = 128
EPOLLWRNORM = 256
EPOLLWRBAND = 512
EPOLLMSG = 1024
EPOLLRDHUP = 8192
EPOLLEXCLUSIVE = 1 << 28
EPOLLWAKEUP = 1 << 29
EPOLLONESHOT = 1 << 30
EPOLLET = 1 << 31
EPOLL_CLOEXEC = 524288
PIPE_BUF = 4096


def _fd(fd: Any) -> int:
    n = pyfd_of(fd)
    if n < 0:
        raise ValueError("file descriptor cannot be a negative integer (%d)" % n)
    return n


def _ms(value: Any, scale: Any) -> int:
    """whole milliseconds, never less than was asked"""
    if value is None:
        return -1
    if not isinstance(value, (int, float)):
        raise TypeError("timeout must be an integer or None")
    if value < 0:
        return -1
    ms = int(value * scale)
    return ms + 1 if ms < value * scale else ms


def select(rlist: Any, wlist: Any, xlist: Any, timeout: Any = None, /) -> Any:
    return pyselect_select(rlist, wlist, xlist, timeout)


class _poll:
    def __init__(self):
        self._events: Any = {}

    def register(self, fd: Any, eventmask: Any = 7) -> None:
        self._events[_fd(fd)] = eventmask

    def modify(self, fd: Any, eventmask: Any) -> None:
        n = _fd(fd)
        if n not in self._events:
            raise FileNotFoundError(2, "No such file or directory")
        self._events[n] = eventmask

    def unregister(self, fd: Any) -> None:
        n = _fd(fd)
        if n not in self._events:
            raise KeyError(n)
        del self._events[n]

    def poll(self, timeout: Any = None) -> list:
        entries: Any = []
        for fd in self._events:
            entries.append(fd)
            entries.append(self._events[fd])
        got = _pxxsel.sl_poll(entries, _ms(timeout, 1))
        return [(got[i], got[i + 1]) for i in range(0, len(got), 2)]


def poll() -> _poll:
    return _poll()


class epoll:
    def __init__(self, sizehint: Any = -1, flags: Any = 0):
        if sizehint != -1 and sizehint <= 0:
            raise ValueError("negative sizehint")
        self._fd = _pxxsel.sl_epoll(0)
        self.closed = False

    def _open(self) -> int:
        if self.closed:
            raise ValueError("I/O operation on closed epoll object")
        return self._fd

    def fileno(self) -> int:
        return self._open()

    def close(self) -> None:
        if not self.closed:
            self.closed = True
            _pxxsel.sl_close(self._fd)

    def register(self, fd: Any, eventmask: Any = 7) -> None:
        _pxxsel.sl_ctl(self._open(), 1, _fd(fd), eventmask)

    def unregister(self, fd: Any) -> None:
        _pxxsel.sl_ctl(self._open(), 2, _fd(fd), 0)

    def modify(self, fd: Any, eventmask: Any) -> None:
        _pxxsel.sl_ctl(self._open(), 3, _fd(fd), eventmask)

    def poll(self, timeout: Any = None, maxevents: Any = -1) -> list:
        if maxevents == -1:
            maxevents = 1023
        elif maxevents <= 0:
            raise ValueError("maxevents must be greater than 0, got %d" % maxevents)
        got = _pxxsel.sl_wait(self._open(), _ms(timeout, 1000), maxevents)
        return [(got[i], got[i + 1]) for i in range(0, len(got), 2)]

    def __enter__(self):
        self._open()
        return self

    def __exit__(self, kind, value, tb):
        self.close()

    def __del__(self):
        self.close()
