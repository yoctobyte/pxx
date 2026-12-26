# SPDX-License-Identifier: 0BSD
# tracemalloc: how much memory is in use, from the heap's counters. Who asked
# for it is not kept, so a snapshot has no rows.
from typing import Any

import _pxxheap

_state: Any = [False, 0, 0]         # tracing, what was in use at start(), the peak then


def start(nframe: int = 1) -> None:
    if not _state[0]:
        _state[0] = True
        _state[1] = _pxxheap.heap_now()
        _state[2] = _pxxheap.heap_peak()


def stop() -> None:
    _state[0] = False


def is_tracing() -> bool:
    return _state[0]


def get_traced_memory() -> Any:
    if not _state[0]:
        return (0, 0)
    now: Any = max(_pxxheap.heap_now() - _state[1], 0)
    top: Any = _pxxheap.heap_peak()
    return (now, max(top - _state[1], now) if top > _state[2] else now)


def reset_peak() -> None:
    _state[2] = _pxxheap.heap_peak()


def clear_traces() -> None:
    if _state[0]:
        _state[0] = False
        start()


def get_tracemalloc_memory() -> int:
    return 0


def get_traceback_limit() -> int:
    return 1


def get_object_traceback(obj: Any) -> Any:
    return None


class Filter:
    def __init__(self, inclusive: Any, filename_pattern: Any, lineno: Any = None, all_frames: Any = False, domain: Any = None):
        self.inclusive: Any = inclusive
        self.filename_pattern: Any = filename_pattern
        self.lineno: Any = lineno
        self.all_frames: Any = all_frames
        self.domain: Any = domain


class Snapshot:
    def __init__(self):
        self.traces: Any = ()
        self.traceback_limit: Any = 1

    def filter_traces(self, filters: Any) -> Any:
        return self

    def statistics(self, key_type: Any, cumulative: Any = False) -> Any:
        if key_type not in ("traceback", "filename", "lineno"):
            raise ValueError("unknown key_type: %r" % (key_type,))
        return []

    def compare_to(self, old_snapshot: Any, key_type: Any, cumulative: Any = False) -> Any:
        return []


def take_snapshot() -> Any:
    if not _state[0]:
        raise RuntimeError("the tracemalloc module must be tracing memory allocations to take a snapshot")
    return Snapshot()
