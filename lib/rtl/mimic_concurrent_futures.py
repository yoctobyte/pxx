# SPDX-License-Identifier: 0BSD
"""concurrent.futures: calls that run in a pool of threads. Needs --threadsafe.

Threads here run at the same time, so ProcessPoolExecutor is a pool of threads
too: its calls share the program's memory."""
from typing import Any
from collections import namedtuple
import os
import queue
import sys
import threading
import time

FIRST_COMPLETED = "FIRST_COMPLETED"
FIRST_EXCEPTION = "FIRST_EXCEPTION"
ALL_COMPLETED = "ALL_COMPLETED"

__all__ = ["FIRST_COMPLETED", "FIRST_EXCEPTION", "ALL_COMPLETED", "CancelledError", "TimeoutError",
           "InvalidStateError", "BrokenExecutor", "Future", "Executor", "wait", "as_completed",
           "ProcessPoolExecutor", "ThreadPoolExecutor"]

_PENDING = 0
_RUNNING = 1
_CANCELLED = 2
_FINISHED = 3
_NAMES = ["pending", "running", "cancelled", "finished"]


class Error(Exception):
    pass


class CancelledError(Error):
    pass


class InvalidStateError(Error):
    pass


class BrokenExecutor(RuntimeError):
    pass


class BrokenThreadPool(BrokenExecutor):
    pass


DoneAndNotDoneFutures = namedtuple("DoneAndNotDoneFutures", ["done", "not_done"])


class Future:
    def __init__(self):
        self._condition = threading.Condition()
        self._state: int = _PENDING
        self._result: Any = None
        self._exception: Any = None
        self._callbacks: list = []

    def __repr__(self):
        text = "<Future at " + hex(id(self)) + " state=" + _NAMES[self._state]
        if self._state == _FINISHED:
            if self._exception is not None:
                text = text + " raised " + type(self._exception).__name__
            else:
                text = text + " returned " + type(self._result).__name__
        return text + ">"

    def cancel(self):
        with self._condition:
            if self._state == _RUNNING or self._state == _FINISHED:
                return False
            if self._state == _CANCELLED:
                return True
            self._state = _CANCELLED
            self._condition.notify_all()
        self._call_back()
        return True

    def cancelled(self):
        return self._state == _CANCELLED

    def running(self):
        return self._state == _RUNNING

    def done(self):
        return self._state >= _CANCELLED

    def _call_back(self):
        calls: list = self._callbacks
        for fn in calls:
            self._one(fn)

    def _one(self, fn: Any):
        try:
            fn(self)
        except Exception as e:
            sys.stderr.write("exception calling callback for " + repr(self) + "\n" +
                             type(e).__name__ + ": " + str(e) + "\n")

    def add_done_callback(self, fn):
        with self._condition:
            if self._state < _CANCELLED:
                self._callbacks.append(fn)
                return
        self._one(fn)

    def _wait(self, timeout: Any):
        with self._condition:
            if self._state < _CANCELLED:
                if timeout is None:
                    while self._state < _CANCELLED:
                        self._condition.wait()
                else:
                    end = time.monotonic() + timeout
                    left: float = timeout
                    while self._state < _CANCELLED and left > 0:
                        self._condition.wait(left)
                        left = end - time.monotonic()
        if self._state == _CANCELLED:
            raise CancelledError()
        if self._state != _FINISHED:
            raise TimeoutError()

    def result(self, timeout=None):
        self._wait(timeout)
        e: Any = self._exception
        if e is not None:
            raise e
        return self._result

    def exception(self, timeout=None):
        self._wait(timeout)
        return self._exception

    def set_running_or_notify_cancel(self):
        with self._condition:
            if self._state == _CANCELLED:
                return False
            if self._state == _PENDING:
                self._state = _RUNNING
                return True
        raise RuntimeError("Future in unexpected state")

    def _finish(self, value: Any, e: Any):
        with self._condition:
            if self._state >= _CANCELLED:
                raise InvalidStateError(_NAMES[self._state].upper() + ": " + repr(self))
            self._result = value
            self._exception = e
            self._state = _FINISHED
            self._condition.notify_all()
        self._call_back()

    def set_result(self, result):
        self._finish(result, None)

    def set_exception(self, exception):
        self._finish(None, exception)


class Executor:
    def submit(self, fn, /, *args, **kwargs):
        raise NotImplementedError()

    def map(self, fn, *iterables, timeout=None, chunksize=1, buffersize=None):
        """The results in the order of the arguments; the calls start at once."""
        if buffersize is not None and buffersize < 1:
            raise ValueError("buffersize must be None or > 0")
        end: Any = None if timeout is None else time.monotonic() + timeout
        fs = [self.submit(fn, *args) for args in zip(*iterables)]
        return _results(fs, end)

    def shutdown(self, wait=True, *, cancel_futures=False):
        pass

    def __enter__(self):
        return self

    def __exit__(self, exc_type, exc_val, exc_tb):
        self.shutdown(wait=True)
        return False


def _results(fs: list, end: Any):
    try:
        for f in fs:
            yield f.result() if end is None else f.result(end - time.monotonic())
    finally:
        for f in fs:
            f.cancel()


class _Work:
    def __init__(self, future: Any, fn: Any, args: Any, kwargs: Any):
        self.future: Any = future
        self.fn: Any = fn
        self.args: Any = args
        self.kwargs: Any = kwargs

    def run(self):
        f: Future = self.future
        if not f.set_running_or_notify_cancel():
            return
        value: Any = None
        error: Any = None
        try:
            value = self.fn(*self.args, **self.kwargs)
        except BaseException as e:
            error = e
        f._finish(value, error)


class ThreadPoolExecutor(Executor):
    _counter = 0

    def __init__(self, max_workers=None, thread_name_prefix="", initializer=None, initargs=()):
        if max_workers is None:
            max_workers = min(32, (os.cpu_count() or 1) + 4)
        if max_workers <= 0:
            raise ValueError("max_workers must be greater than 0")
        if initializer is not None and not callable(initializer):
            raise TypeError("initializer must be a callable")
        ThreadPoolExecutor._counter = ThreadPoolExecutor._counter + 1
        self._max_workers: int = max_workers
        self._prefix: str = thread_name_prefix or \
            "ThreadPoolExecutor-" + str(ThreadPoolExecutor._counter - 1)
        self._initializer: Any = initializer
        self._initargs: Any = initargs
        self._queue = queue.SimpleQueue()
        self._idle = threading.Semaphore(0)
        self._lock = threading.Lock()
        self._threads: list = []
        self._closed: bool = False
        self._broken: bool = False

    def submit(self, fn, /, *args, **kwargs):
        with self._lock:
            if self._broken:
                raise BrokenThreadPool("A thread initializer failed, the thread pool is not usable"
                                       " anymore")
            if self._closed:
                raise RuntimeError("cannot schedule new futures after shutdown")
            f = Future()
            self._queue.put(_Work(f, fn, args, kwargs))
            if not self._idle.acquire(timeout=0) and len(self._threads) < self._max_workers:
                t = threading.Thread(target=self._work, daemon=True,
                                     name=self._prefix + "_" + str(len(self._threads)))
                self._threads.append(t)
                t.start()
        return f

    def _work(self):
        if self._initializer is not None:
            try:
                self._initializer(*self._initargs)
            except BaseException as e:
                sys.stderr.write("Exception in initializer:\n" + type(e).__name__ + ": " + str(e) +
                                 "\n")
                self._fail()
                return
        while True:
            item: Any = self._queue.get()
            if item is None:
                self._queue.put(None)       # for the next thread
                return
            item.run()
            item = None
            self._idle.release()

    def _fail(self):
        with self._lock:
            self._broken = True
            while not self._queue.empty():
                item: Any = self._queue.get()
                if item is not None:
                    item.future.set_exception(BrokenThreadPool("A thread initializer failed, the"
                                              " thread pool is not usable anymore"))

    def shutdown(self, wait=True, *, cancel_futures=False):
        with self._lock:
            self._closed = True
            if cancel_futures:
                while not self._queue.empty():
                    item: Any = self._queue.get()
                    if item is not None:
                        item.future.cancel()
            self._queue.put(None)
        if wait:
            for t in self._threads:
                t.join()


class ProcessPoolExecutor(ThreadPoolExecutor):
    def __init__(self, max_workers=None, mp_context=None, initializer=None, initargs=(), *,
                 max_tasks_per_child=None):
        ThreadPoolExecutor.__init__(self, max_workers or os.cpu_count() or 1, "", initializer,
                                    initargs)


class _Tell:
    """Hears of futures that are done."""

    def __init__(self):
        self.queue = queue.SimpleQueue()

    def hear(self, f):
        self.queue.put(f)


def wait(fs, timeout=None, return_when=ALL_COMPLETED):
    if return_when not in (FIRST_COMPLETED, FIRST_EXCEPTION, ALL_COMPLETED):
        raise ValueError("Invalid return condition: " + repr(return_when))
    every = set(fs)
    end: Any = None if timeout is None else time.monotonic() + timeout
    tell = _Tell()
    for f in every:
        f.add_done_callback(tell.hear)
    done: Any = set()
    while len(done) < len(every):
        # those that are done already have been heard of
        if done and tell.queue.empty() and _enough(done, return_when):
            break
        f = None
        try:
            f = tell.queue.get(True, None if end is None else max(0, end - time.monotonic()))
        except queue.Empty:
            break
        done.add(f)
    return DoneAndNotDoneFutures(done, every - done)


def _enough(done: Any, return_when: Any) -> bool:
    if return_when == FIRST_COMPLETED:
        return True
    if return_when == FIRST_EXCEPTION:
        for f in done:
            if not f.cancelled() and f.exception() is not None:
                return True
    return False


def as_completed(fs, timeout=None):
    every = set(fs)
    end: Any = None if timeout is None else time.monotonic() + timeout
    tell = _Tell()
    for f in every:
        f.add_done_callback(tell.hear)
    left = len(every)
    while left:
        f: Any = None
        try:
            f = tell.queue.get(True, None if end is None else max(0, end - time.monotonic()))
        except queue.Empty:
            raise TimeoutError(str(left) + " (of " + str(len(every)) + ") futures unfinished")
        left = left - 1
        yield f
