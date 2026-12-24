# SPDX-License-Identifier: 0BSD
"""sched: an event scheduler."""
import time
from typing import Any

__all__ = ["scheduler"]

_NONE: Any = object()


class Event:
    """One planned call, ordered by time, priority and the order it was entered."""

    def __init__(self, time: Any, priority: Any, sequence: Any, action: Any, argument: Any, kwargs: Any):
        self.time: Any = time
        self.priority: Any = priority
        self.sequence: Any = sequence
        self.action: Any = action
        self.argument: Any = argument
        self.kwargs: Any = kwargs

    def _key(self) -> tuple:
        return (self.time, self.priority, self.sequence)

    def __lt__(self, other: Any) -> bool:
        return self._key() < other._key()

    def __repr__(self):
        return ("Event(time=%r, priority=%r, sequence=%r, action=%r, argument=%r, kwargs=%r)"
                % (self.time, self.priority, self.sequence, self.action, self.argument, self.kwargs))


class scheduler:
    def __init__(self, timefunc: Any = time.monotonic, delayfunc: Any = time.sleep):
        self._events: Any = []
        self._entered = 0
        self.timefunc: Any = timefunc
        self.delayfunc: Any = delayfunc

    def enterabs(self, time: Any, priority: Any, action: Any, argument: Any = (), kwargs: Any = _NONE) -> Any:
        if kwargs is _NONE:
            kwargs = {}
        event = Event(time, priority, self._entered, action, argument, kwargs)
        self._entered += 1
        at = len(self._events)
        while at > 0 and event < self._events[at - 1]:
            at -= 1
        self._events.insert(at, event)
        return event

    def enter(self, delay: Any, priority: Any, action: Any, argument: Any = (), kwargs: Any = _NONE) -> Any:
        return self.enterabs(self.timefunc() + delay, priority, action, argument, kwargs)

    def cancel(self, event: Any) -> None:
        for i in range(len(self._events)):
            if self._events[i] is event:
                del self._events[i]
                return
        raise ValueError("list.remove(x): x not in list")

    def empty(self) -> bool:
        return not self._events

    def run(self, blocking: Any = True) -> Any:
        while self._events:
            event = self._events[0]
            now = self.timefunc()
            if event.time > now:
                if not blocking:
                    return event.time - now
                self.delayfunc(event.time - now)
                continue
            self._events.pop(0)
            action: Any = event.action
            argument: Any = event.argument
            kwargs: Any = event.kwargs
            action(*argument, **kwargs)
            self.delayfunc(0)
        return None

    @property
    def queue(self) -> list:
        return list(self._events)
