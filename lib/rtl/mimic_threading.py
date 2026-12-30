# SPDX-License-Identifier: 0BSD
"""threading, on the threads and locks of mimic__pxxthread. Needs --threadsafe."""
from typing import Any
import sys
import time
import _pxxthread
from _pxxthread import Lock, RLock, Event, Semaphore, BoundedSemaphore

__all__ = ["get_ident", "active_count", "Condition", "current_thread", "enumerate", "main_thread",
           "TIMEOUT_MAX", "Event", "Lock", "RLock", "Semaphore", "BoundedSemaphore", "Thread",
           "Barrier", "BrokenBarrierError", "Timer", "ThreadError", "setprofile", "settrace",
           "local", "stack_size", "excepthook", "ExceptHookArgs", "get_native_id"]

TIMEOUT_MAX = 9223372036.0
ThreadError = RuntimeError


def get_ident() -> int:
    return _pxxthread.get_ident()


def get_native_id() -> int:
    return _pxxthread.get_ident()


class _State:
    """What all threads share, behind one lock."""

    def __init__(self):
        self.lock = _pxxthread.Lock()
        self.count: int = 0             # names given out
        self.active: dict = {}          # ident: Thread
        self.starting: list = []        # start() was called, not running yet
        self.values: dict = {}          # ident: {number of the local: its attributes}
        self.kept: dict = {}            # number of the local: the arguments of its __init__


_state = _State()


class ExceptHookArgs:
    def __init__(self, args: Any):
        self.exc_type: Any = args[0]
        self.exc_value: Any = args[1]
        self.exc_traceback: Any = args[2]
        self.thread: Any = args[3]


def _report(args):
    e: Any = args.exc_value
    if isinstance(e, SystemExit):
        return
    name = args.thread.name if args.thread is not None else str(get_ident())
    text = type(e).__name__
    if str(e):
        text = text + ": " + str(e)
    sys.stderr.write("Exception in thread " + name + ":\n" + text + "\n")


excepthook: Any = _report


class Thread(_pxxthread.NativeThread):
    def __init__(self, group=None, target=None, name=None, args=(), kwargs=None, *, daemon=None,
                 context=None):
        if group is not None:
            raise AssertionError("group argument must be None for now")
        if name is None or name == "":
            with _state.lock:
                _state.count = _state.count + 1
                n = _state.count
            name = "Thread-" + str(n)
            if target is not None:
                called: Any = getattr(target, "__name__", None)
                if called:
                    name = name + " (" + str(called) + ")"
        self._name: str = str(name)
        self._target: Any = target
        self._args: Any = args
        self._kwargs: Any = kwargs if kwargs is not None else {}
        self._ident: Any = None
        self._started: bool = False
        self._stopped: bool = False
        self._running = _pxxthread.Event()
        self._daemonic: bool = bool(daemon) if daemon is not None else current_thread().daemon

    def __repr__(self):
        state = "initial"
        if self._stopped:
            state = "stopped"
        elif self._started:
            state = "started"
        if self._daemonic:
            state = state + " daemon"
        if self._ident is not None:
            state = state + " " + str(self._ident)
        return "<" + type(self).__name__ + "(" + self._name + ", " + state + ")>"

    @property
    def name(self):
        return self._name

    @name.setter
    def name(self, value):
        self._name = str(value)

    @property
    def daemon(self) -> bool:
        return self._daemonic

    @daemon.setter
    def daemon(self, value):
        if self._started:
            raise RuntimeError("cannot set daemon status of active thread")
        self._daemonic = bool(value)

    @property
    def ident(self) -> Any:
        return self._ident

    @property
    def native_id(self) -> Any:
        return self._ident

    def __del__(self):
        self._native_drop()

    def isDaemon(self):
        return self._daemonic

    def setDaemon(self, daemonic):
        self.daemon = daemonic

    def getName(self):
        return self._name

    def setName(self, name):
        self.name = name

    def start(self):
        with _state.lock:
            if self._started:
                raise RuntimeError("threads can only be started once")
            self._started = True
            _state.starting.append(self)
        try:
            self._native_start(self._daemonic)
        except RuntimeError:
            with _state.lock:
                _state.starting.remove(self)
                self._started = False
            raise
        self._running.wait()

    def run(self):
        try:
            if self._target is not None:
                self._target(*self._args, **self._kwargs)
        finally:
            self._target = None
            self._args = ()
            self._kwargs = {}

    def is_alive(self):
        return self._started and not self._stopped

    def join(self, timeout=None):
        if not self._started:
            raise RuntimeError("cannot join thread before it is started")
        if self._ident == get_ident():
            raise RuntimeError("cannot join current thread")
        if timeout is None:
            self._native_join(-1.0)
        else:
            self._native_join(float(max(timeout, 0)))


def _boot(t: Any):
    """Runs on the new thread."""
    me = get_ident()
    t._ident = me
    with _state.lock:
        _state.starting.remove(t)
        _state.active[me] = t
    t._running.set()
    try:
        t.run()
    except BaseException as e:
        excepthook(ExceptHookArgs((type(e), e, e.__traceback__, t)))
    finally:
        with _state.lock:
            t._stopped = True
            del _state.active[me]
            _state.values.pop(me, None)


_pxxthread.set_boot(_boot)


class _MainThread(Thread):
    def __init__(self):
        Thread.__init__(self, None, None, "MainThread", daemon=False)
        self._ident = get_ident()
        self._started = True

    def join(self, timeout=None):
        if get_ident() == self._ident:
            raise RuntimeError("cannot join current thread")
        while timeout is None:
            time.sleep(1)
        time.sleep(max(timeout, 0))


class _DummyThread(Thread):
    """A thread that something else started."""

    def __init__(self):
        with _state.lock:
            _state.count = _state.count + 1
            n = _state.count
        Thread.__init__(self, None, None, "Dummy-" + str(n), daemon=True)
        self._ident = get_ident()
        self._started = True


_main: Any = _MainThread()
_state.active[get_ident()] = _main


def current_thread() -> Any:
    me = get_ident()
    with _state.lock:
        t: Any = _state.active.get(me)
    if t is None:
        t = _DummyThread()
        with _state.lock:
            _state.active[me] = t
    return t


def currentThread():
    return current_thread()


def main_thread():
    return _main


def enumerate():
    with _state.lock:
        return list(_state.active.values()) + list(_state.starting)


def active_count():
    with _state.lock:
        return len(_state.active) + len(_state.starting)


def activeCount():
    return active_count()


def stack_size(size=0):
    return 0


def settrace(func):
    pass


def setprofile(func):
    pass


class Condition:
    def __init__(self, lock=None):
        self._lock: Any = lock if lock is not None else _pxxthread.RLock()
        self._waiters: list = []

    def acquire(self, *args):
        return self._lock.acquire(*args)

    def release(self):
        self._lock.release()

    def __enter__(self):
        return self._lock.__enter__()

    def __exit__(self, *args):
        self._lock.release()

    def __repr__(self):
        return "<Condition(" + repr(self._lock) + ", " + str(len(self._waiters)) + ")>"

    def _is_owned(self):
        lock: Any = self._lock
        if isinstance(lock, _pxxthread.RLock):
            return lock._is_owned()
        if lock.acquire(False):
            lock.release()
            return False
        return True

    def wait(self, timeout=None):
        if not self._is_owned():
            raise RuntimeError("cannot wait on un-acquired lock")
        waiter = _pxxthread.Lock()
        waiter.acquire()
        self._waiters.append(waiter)
        lock: Any = self._lock
        nested = isinstance(lock, _pxxthread.RLock)
        depth: int = 0
        if nested:
            depth = lock._release_save()
        else:
            lock.release()
        got = False
        try:
            if timeout is None:
                got = waiter.acquire()
            elif timeout > 0:
                got = waiter.acquire(True, float(timeout))
            else:
                got = waiter.acquire(False)
        finally:
            if nested:
                lock._acquire_restore(depth)
            else:
                lock.acquire()
            if not got and waiter in self._waiters:
                self._waiters.remove(waiter)
        return got

    def wait_for(self, predicate, timeout=None):
        end: Any = None if timeout is None else time.monotonic() + timeout
        value: Any = predicate()
        while not value:
            if end is None:
                self.wait()
            else:
                left = end - time.monotonic()
                if left <= 0:
                    break
                self.wait(left)
            value = predicate()
        return value

    def notify(self, n=1):
        if not self._is_owned():
            raise RuntimeError("cannot notify on un-acquired lock")
        while n > 0 and self._waiters:
            waiter: Any = self._waiters.pop(0)
            waiter.release()
            n = n - 1

    def notify_all(self):
        self.notify(len(self._waiters))

    def notifyAll(self):
        self.notify_all()


class BrokenBarrierError(RuntimeError):
    pass


class Barrier:
    """Holds `parties` threads until all of them wait."""

    def __init__(self, parties, action=None, timeout=None):
        if parties < 1:
            raise ValueError("parties must be >= 1")
        self._cond = Condition(_pxxthread.Lock())
        self._parties: int = parties
        self._action: Any = action
        self._timeout: Any = timeout
        self._count: int = 0
        self._state: int = 0        # 0 filling, 1 letting go, -1 resetting, -2 broken

    def __repr__(self):
        head = "<threading.Barrier at " + hex(id(self)) + ": "
        if self.broken:
            return head + "broken>"
        return head + "waiters=" + str(self.n_waiting) + "/" + str(self._parties) + ">"

    def wait(self, timeout=None):
        if timeout is None:
            timeout = self._timeout
        with self._cond:
            while self._state == 1 or self._state == -1:
                self._cond.wait()
            if self._state == -2:
                raise BrokenBarrierError()
            index = self._count
            self._count = self._count + 1
            try:
                if index + 1 == self._parties:
                    try:
                        if self._action is not None:
                            self._action()
                    except BaseException:
                        self._break()
                        raise
                    self._state = 1
                    self._cond.notify_all()
                else:
                    self._cond.wait_for(self._moved, timeout)
                    if self._state == 0:
                        self._break()
                    if self._state != 1:
                        raise BrokenBarrierError()
                return index
            finally:
                self._count = self._count - 1
                if self._count == 0 and (self._state == 1 or self._state == -1):
                    self._state = 0
                    self._cond.notify_all()

    def _moved(self):
        return self._state != 0

    def _break(self):
        self._state = -2
        self._cond.notify_all()

    def reset(self):
        with self._cond:
            if self._count > 0:
                if self._state == 0 or self._state == -2:
                    self._state = -1
            else:
                self._state = 0
            self._cond.notify_all()

    def abort(self):
        with self._cond:
            self._break()

    @property
    def parties(self):
        return self._parties

    @property
    def n_waiting(self):
        return self._count if self._state == 0 else 0

    @property
    def broken(self):
        return self._state == -2


class Timer(Thread):
    def __init__(self, interval, function, args=None, kwargs=None):
        Thread.__init__(self)
        self.interval: Any = interval
        self.function: Any = function
        self.args: Any = args if args is not None else []
        self.kwargs: Any = kwargs if kwargs is not None else {}
        self.finished = _pxxthread.Event()

    def cancel(self):
        self.finished.set()

    def run(self):
        self.finished.wait(self.interval)
        if not self.finished.is_set():
            self.function(*self.args, **self.kwargs)
        self.finished.set()


class local(_pxxthread.LocalBase):
    """An object whose attributes every thread has for itself."""

    def _mine(self) -> dict:
        with _state.lock:
            number = self._local_number()
            me = get_ident()
            if me not in _state.values:
                _state.values[me] = {}
            mine: dict = _state.values[me]
            known = number in mine
            if not known:
                mine[number] = {}
            args: Any = None
            if not known and number in _state.kept:
                args = _state.kept[number]
        if args is not None:
            self._local_again(args)     # this thread's first use of it
        return mine[number]

    # What the compiler writes into a class over this one (PySubThreadLocal)
    def _local_keep(self, args: Any) -> None:
        self._mine()
        with _state.lock:
            number = self._local_number()
            if number not in _state.kept:
                _state.kept[number] = args

    def _local_again(self, args: Any) -> None:
        pass

    def _local_get(self, name: str, default: Any) -> Any:
        values: dict = self._mine()
        if name in values:
            return values[name]
        if len(default) == 1:
            return default[0]
        raise AttributeError("'" + type(self).__name__ + "' object has no attribute '" + name + "'")

    def _local_set(self, name: str, value: Any) -> None:
        values: dict = self._mine()
        values[name] = value

    def __getattr__(self, name: str) -> Any:
        values: dict = self._mine()
        if name in values:
            return values[name]
        raise AttributeError("'" + type(self).__name__ + "' object has no attribute '" + name + "'")

    def __setattr__(self, name: str, value: Any) -> None:
        values: dict = self._mine()
        values[name] = value

    def __delattr__(self, name: str) -> None:
        values: dict = self._mine()
        if name not in values:
            raise AttributeError("'" + type(self).__name__ + "' object has no attribute '" + name +
                                 "'")
        del values[name]


class _ForLogging:
    def name(self) -> str:
        return str(current_thread().name)

    def ident(self) -> int:
        return get_ident()

    def lock(self) -> Any:
        return _pxxthread.RLock()

    def start(self, work: Any) -> Any:
        t = Thread(target=work, daemon=True)
        t.start()
        return t


pythreading_set(_ForLogging())
