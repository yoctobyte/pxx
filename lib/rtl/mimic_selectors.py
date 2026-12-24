# SPDX-License-Identifier: 0BSD
"""selectors: which of many descriptors are ready, over select, poll or epoll."""
from collections import namedtuple
from typing import Any
import select

EVENT_READ = 1
EVENT_WRITE = 2

SelectorKey = namedtuple("SelectorKey", ["fileobj", "fd", "events", "data"])


def _number(fileobj: Any) -> int:
    if isinstance(fileobj, int):
        fd = fileobj
    else:
        try:
            fd = int(fileobj.fileno())
        except (AttributeError, TypeError, ValueError):
            raise ValueError("Invalid file object: " + repr(fileobj)) from None
    if fd < 0:
        raise ValueError("Invalid file descriptor: %d" % fd)
    return fd


class _Map:
    """what is registered, by file object"""

    def __init__(self, selector: Any):
        self._selector = selector

    def __len__(self) -> int:
        return len(self._selector._keys)

    def __getitem__(self, fileobj: Any) -> Any:
        key = self._selector._find(fileobj)
        if key is None:
            raise KeyError(repr(fileobj) + " is not registered")
        return key

    def get(self, fileobj: Any, default: Any = None) -> Any:
        key = self._selector._find(fileobj)
        return default if key is None else key

    def __contains__(self, fileobj: Any) -> bool:
        return self._selector._find(fileobj) is not None

    def __iter__(self):
        return iter([k.fileobj for k in self._selector._keys.values()])

    def keys(self) -> list:
        return [k.fileobj for k in self._selector._keys.values()]

    def values(self) -> list:
        return list(self._selector._keys.values())

    def items(self) -> list:
        return [(k.fileobj, k) for k in self._selector._keys.values()]


class BaseSelector:
    def __init__(self):
        self._keys: Any = {}
        self._map: Any = _Map(self)

    def _find(self, fileobj: Any) -> Any:
        if self._map is None:
            raise RuntimeError("Selector is closed")
        try:
            return self._keys.get(_number(fileobj))
        except ValueError:
            # closed by now: look for the object itself
            for key in self._keys.values():
                if key.fileobj is fileobj:
                    return key
            raise

    def _add(self, fd: int, events: int) -> None:
        pass

    def _change(self, fd: int, events: int) -> None:
        self._drop(fd)
        self._add(fd, events)

    def _drop(self, fd: int) -> None:
        pass

    def _ready(self, timeout: Any) -> list:
        return []

    def register(self, fileobj: Any, events: Any, data: Any = None) -> Any:
        if not events or events & ~3:
            raise ValueError("Invalid events: " + repr(events))
        key = SelectorKey(fileobj, _number(fileobj), events, data)
        if key.fd in self._keys:
            raise KeyError("%r (FD %d) is already registered" % (fileobj, key.fd))
        self._add(key.fd, events)
        self._keys[key.fd] = key
        return key

    def unregister(self, fileobj: Any) -> Any:
        key = self._find(fileobj)
        if key is None:
            raise KeyError(repr(fileobj) + " is not registered")
        del self._keys[key.fd]
        try:
            self._drop(key.fd)
        except (OSError, KeyError):
            pass    # closed before it was unregistered
        return key

    def modify(self, fileobj: Any, events: Any, data: Any = None) -> Any:
        old = self._find(fileobj)
        if old is None:
            raise KeyError(repr(fileobj) + " is not registered")
        if events != old.events:
            if not events or events & ~3:
                raise ValueError("Invalid events: " + repr(events))
            self._change(old.fd, events)
        key = SelectorKey(old.fileobj, old.fd, events, data)
        self._keys[old.fd] = key
        return key

    def select(self, timeout: Any = None) -> list:
        out = []
        for fd, events in self._ready(timeout):
            key = self._keys.get(fd)
            if key is not None and events & key.events:
                out.append((key, events & key.events))
        return out

    def close(self) -> None:
        self._keys.clear()
        self._map = None

    def get_key(self, fileobj: Any) -> Any:
        if self._map is None:
            raise RuntimeError("Selector is closed")
        return self._map[fileobj]

    def get_map(self) -> Any:
        return self._map

    def __enter__(self):
        return self

    def __exit__(self, kind, value, tb):
        self.close()


class SelectSelector(BaseSelector):
    def _ready(self, timeout: Any) -> list:
        r: Any = [fd for fd in self._keys if self._keys[fd].events & EVENT_READ]
        w: Any = [fd for fd in self._keys if self._keys[fd].events & EVENT_WRITE]
        if timeout is not None and timeout < 0:
            timeout = 0
        got = select.select(r, w, [], timeout)
        found: Any = {}
        for fd in got[0]:
            found[fd] = EVENT_READ
        for fd in got[1]:
            found[fd] = found.get(fd, 0) | EVENT_WRITE
        return list(found.items())


def _mask(events: int) -> int:
    return (1 if events & EVENT_READ else 0) | (4 if events & EVENT_WRITE else 0)


def _events(got: list) -> list:
    # an error or a hangup counts as ready for both: the call then tells
    return [(fd, (EVENT_READ if mask & ~4 else 0) | (EVENT_WRITE if mask & ~1 else 0)) for fd, mask in got]


class PollSelector(BaseSelector):
    def __init__(self):
        super().__init__()
        self._poll: Any = select.poll()

    def _add(self, fd: int, events: int) -> None:
        self._poll.register(fd, _mask(events))

    def _drop(self, fd: int) -> None:
        self._poll.unregister(fd)

    def _ready(self, timeout: Any) -> list:
        if timeout is not None:
            timeout = 0 if timeout <= 0 else timeout * 1000
        return _events(self._poll.poll(timeout))


class EpollSelector(BaseSelector):
    def __init__(self):
        super().__init__()
        self._poll: Any = select.epoll()

    def _add(self, fd: int, events: int) -> None:
        self._poll.register(fd, _mask(events))

    def _change(self, fd: int, events: int) -> None:
        self._poll.modify(fd, _mask(events))

    def _drop(self, fd: int) -> None:
        self._poll.unregister(fd)

    def _ready(self, timeout: Any) -> list:
        if timeout is not None and timeout < 0:
            timeout = 0
        return _events(self._poll.poll(timeout, max(len(self._keys), 1)))

    def fileno(self) -> int:
        return self._poll.fileno()

    def close(self) -> None:
        self._poll.close()
        super().close()


DefaultSelector = EpollSelector
