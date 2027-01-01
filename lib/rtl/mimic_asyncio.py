# SPDX-License-Identifier: 0BSD
"""asyncio for Nil Python, written from the documented behaviour.

The event loop, tasks and futures, gather/wait/wait_for/timeout/TaskGroup, the
synchronisation classes, the queues and calls handed to threads. Transports and
protocols, streams and subprocesses are in _pxxaionet: the compiler takes their
names from there. A coroutine is driven with send(None); what it yields is None
(one round of the loop) or the Future it waits for.

Clients can use TLS (_pxxaiotls). Not here: TLS servers, the policies, eager
tasks.
"""
import contextvars
import heapq
import inspect
import os
import select
import threading
import time
from collections import deque
from typing import Any

from _pxxcoro import Coroutine

FIRST_COMPLETED = "FIRST_COMPLETED"
FIRST_EXCEPTION = "FIRST_EXCEPTION"
ALL_COMPLETED = "ALL_COMPLETED"

_PENDING = 0
_CANCELLED = 1
_FINISHED = 2


class CancelledError(BaseException):
    """The Future or Task was cancelled."""


class InvalidStateError(Exception):
    """The operation is not allowed in this state."""


from builtins import TimeoutError


class BrokenBarrierError(RuntimeError):
    """The barrier was broken."""


class QueueEmpty(Exception):
    """get_nowait() on a queue with nothing in it."""


class QueueFull(Exception):
    """put_nowait() on a queue that is full."""


class QueueShutDown(Exception):
    """put() or get() on a queue that was shut down."""


# ---- what runs now ---------------------------------------------------------

class _Now(threading.local):
    loop: Any = None


_now = _Now()


def _get_running_loop() -> Any:
    return _now.loop


def get_running_loop() -> Any:
    if _now.loop is None:
        raise RuntimeError("no running event loop")
    return _now.loop


_set_loops: Any = {}


def get_event_loop() -> Any:
    if _now.loop is not None:
        return _now.loop
    loop = _set_loops.get(threading.get_ident())
    if loop is None:
        raise RuntimeError("There is no current event loop in thread %r." % threading.current_thread().name)
    return loop


def set_event_loop(loop: Any) -> None:
    _set_loops[threading.get_ident()] = loop


def current_task(loop: Any = None) -> Any:
    if loop is None:
        loop = get_running_loop()
    return loop._task


def all_tasks(loop: Any = None) -> Any:
    if loop is None:
        loop = get_running_loop()
    return {t for t in loop._tasks.values() if not t.done()}


# ---- handles ---------------------------------------------------------------

def _run_in(context: Any, f: Any, args: Any) -> None:
    """context.run(f, *args), which the loop does for every step."""
    context._run_with(f, args)


class Handle:
    def __init__(self, callback: Any, args: Any, loop: Any, context: Any = None) -> None:
        self._callback: Any = callback
        self._args: Any = args
        self._loop: Any = loop
        self._context: Any = context if context is not None else contextvars.copy_context()
        self._cancelled = False

    def cancel(self) -> None:
        self._cancelled = True
        self._callback = None
        self._args = None

    def cancelled(self) -> bool:
        return self._cancelled

    def _run(self) -> None:
        f: Any = self._callback
        a: Any = self._args
        try:
            _run_in(self._context, f, a)
        except (SystemExit, KeyboardInterrupt):
            raise
        except BaseException as e:
            self._loop.call_exception_handler({"message": "Exception in callback %r" % (f,), "exception": e,
                                               "handle": self})


class TimerHandle(Handle):
    def __init__(self, when: float, seq: int, callback: Any, args: Any, loop: Any, context: Any = None) -> None:
        Handle.__init__(self, callback, args, loop, context)
        self._when: Any = when
        self._seq = seq

    def when(self) -> float:
        return self._when

    def cancel(self) -> None:
        if not self._cancelled:
            self._loop._dead_timers += 1
        Handle.cancel(self)

    def __lt__(self, other: Any) -> bool:
        if self._when != other._when:
            return self._when < other._when
        return self._seq < other._seq


# ---- futures ---------------------------------------------------------------

class Future:
    _asyncio_future_blocking = False

    def __init__(self, *, loop: Any = None) -> None:
        self._loop: Any = loop if loop is not None else get_event_loop()
        self._state = _PENDING
        self._result: Any = None
        self._exception: Any = None
        self._callbacks: Any = []
        self._cancel_message: Any = None
        self._log = False

    def get_loop(self) -> Any:
        return self._loop

    def done(self) -> bool:
        return self._state != _PENDING

    def cancelled(self) -> bool:
        return self._state == _CANCELLED

    def _cancelled_error(self) -> Any:
        if self._cancel_message is None:
            return CancelledError()
        return CancelledError(self._cancel_message)

    def result(self) -> Any:
        if self._state == _CANCELLED:
            raise self._cancelled_error()
        if self._state != _FINISHED:
            raise InvalidStateError("Result is not set.")
        self._log = False
        if self._exception is not None:
            raise self._exception
        return self._result

    def exception(self) -> Any:
        if self._state == _CANCELLED:
            raise self._cancelled_error()
        if self._state != _FINISHED:
            raise InvalidStateError("Exception is not set.")
        self._log = False
        return self._exception

    def set_result(self, result: Any) -> None:
        if self._state != _PENDING:
            raise InvalidStateError("invalid state")
        self._result = result
        self._state = _FINISHED
        self._schedule()

    def set_exception(self, exception: Any) -> None:
        if self._state != _PENDING:
            raise InvalidStateError("invalid state")
        if isinstance(exception, type):
            exception = exception()
        if isinstance(exception, StopIteration):
            cause: Any = exception
            exception = RuntimeError("StopIteration interacts badly with generators and cannot be raised into a Future")
            exception.__cause__ = cause
        self._exception = exception
        self._state = _FINISHED
        self._log = True
        self._schedule()

    def cancel(self, msg: Any = None) -> bool:
        return self._cancel_now(msg)

    def _cancel_now(self, msg: Any) -> bool:
        self._log = False
        if self._state != _PENDING:
            return False
        self._state = _CANCELLED
        self._cancel_message = msg
        self._schedule()
        return True

    def _schedule(self) -> None:
        todo: Any = self._callbacks
        self._callbacks = []
        for f, ctx in todo:
            self._loop.call_soon(f, self, context=ctx)

    def add_done_callback(self, fn: Any, *, context: Any = None) -> None:
        if context is None:
            context = contextvars.copy_context()
        if self._state != _PENDING:
            self._loop.call_soon(fn, self, context=context)
        else:
            self._callbacks.append((fn, context))

    def remove_done_callback(self, fn: Any) -> int:
        left: Any = [c for c in self._callbacks if c[0] != fn]
        n = len(self._callbacks) - len(left)
        self._callbacks = left
        return n

    def __await__(self) -> Any:
        if not self.done():
            yield self
        if not self.done():
            raise RuntimeError("await wasn't used with future")
        return self.result()

    __iter__ = __await__

    def _state_name(self) -> str:
        return ("pending", "cancelled", "finished")[self._state]

    def _info(self) -> str:
        s = self._state_name()
        if self._state == _FINISHED:
            if self._exception is not None:
                s += " exception=%r" % (self._exception,)
            else:
                s += " result=%r" % (self._result,)
        return s

    def __repr__(self) -> str:
        return "<Future %s>" % self._info()


def isfuture(obj: Any) -> bool:
    return isinstance(obj, Future)


def iscoroutine(obj: Any) -> bool:
    return isinstance(obj, Coroutine)


def iscoroutinefunction(func: Any) -> bool:
    return inspect.iscoroutinefunction(func)


# ---- tasks -----------------------------------------------------------------

_task_no = 0


def _next_name() -> str:
    global _task_no
    _task_no += 1
    return "Task-%d" % _task_no


class Task(Future):
    def __init__(self, coro: Any, *, loop: Any = None, name: Any = None, context: Any = None) -> None:
        Future.__init__(self, loop=loop)
        if not iscoroutine(coro):
            raise TypeError("a coroutine was expected, got %r" % (coro,))
        self._coro: Any = coro
        self._name: Any = _next_name() if name is None else str(name)
        self._context: Any = context if context is not None else contextvars.copy_context()
        self._must_cancel = False
        self._fut_waiter: Any = None
        self._cancels = 0
        self._loop._tasks[id(self)] = self
        self._loop.call_soon(self._step, context=self._context)

    def get_name(self) -> str:
        return self._name

    def set_name(self, value: Any) -> None:
        self._name = str(value)

    def get_coro(self) -> Any:
        return self._coro

    def get_context(self) -> Any:
        return self._context

    def set_result(self, result: Any) -> None:
        raise RuntimeError("Task does not support set_result operation")

    def set_exception(self, exception: Any) -> None:
        raise RuntimeError("Task does not support set_exception operation")

    def cancel(self, msg: Any = None) -> bool:
        self._log = False
        if self.done():
            return False
        self._cancels += 1
        if self._fut_waiter is not None:
            if self._fut_waiter.cancel(msg):
                return True
        self._must_cancel = True
        self._cancel_message = msg
        return True

    def cancelling(self) -> int:
        return self._cancels

    def uncancel(self) -> int:
        if self._cancels > 0:
            self._cancels -= 1
            if self._cancels == 0:
                self._must_cancel = False
        return self._cancels

    def _ends(self) -> None:
        self._loop._tasks.pop(id(self), None)

    def _step(self, exc: Any = None) -> None:
        if self.done():
            raise InvalidStateError("_step(): already done")
        if self._must_cancel:
            if not isinstance(exc, CancelledError):
                exc = self._cancelled_error()
            self._must_cancel = False
        self._fut_waiter = None
        loop: Any = self._loop
        before: Any = loop._task
        loop._task = self
        got: Any = None
        try:
            if exc is None:
                got = self._coro.send(None)
            else:
                got = self._coro.throw(exc)
        except StopIteration as e:
            self._ends()
            if self._must_cancel:
                Future.cancel(self, self._cancel_message)
            else:
                Future.set_result(self, e.value)
            return
        except CancelledError as e:
            self._ends()
            m: Any = None
            given: Any = e.args
            if len(given) > 0:
                m = given[0]
            Future.cancel(self, m)
            return
        except (KeyboardInterrupt, SystemExit) as e:
            self._ends()
            Future.set_exception(self, e)
            raise
        except BaseException as e:
            self._ends()
            Future.set_exception(self, e)
            return
        finally:
            loop._task = before
        if got is None:
            loop._ready.append(Handle(self._step, (), loop, self._context))
        elif isinstance(got, Future):
            if got is self:
                self._loop.call_soon(self._step, RuntimeError("Task cannot await on itself: %r" % (self,)),
                                     context=self._context)
            elif got._loop is not self._loop:
                self._loop.call_soon(self._step, RuntimeError("Task %r got Future %r attached to a different loop"
                                                              % (self, got)), context=self._context)
            else:
                self._fut_waiter = got
                got.add_done_callback(self._wake, context=self._context)
                if self._must_cancel:
                    if got.cancel(self._cancel_message):
                        self._must_cancel = False
        else:
            self._loop.call_soon(self._step, RuntimeError("Task got bad yield: %r" % (got,)), context=self._context)

    def _wake(self, fut: Any) -> None:
        try:
            fut.result()
        except BaseException as e:
            self._step(e)
        else:
            self._step()

    def __repr__(self) -> str:
        s = self._info()
        if self._state == _PENDING and self._must_cancel:
            s = "cancelling"
        return "<Task %s name=%r>" % (s, self._name)


async def _await(awaitable: Any) -> Any:
    return await awaitable


def ensure_future(coro_or_future: Any, *, loop: Any = None) -> Any:
    if isinstance(coro_or_future, Future):
        if loop is not None and loop is not coro_or_future._loop:
            raise ValueError("The future belongs to a different loop than the one specified as the loop argument")
        return coro_or_future
    if not iscoroutine(coro_or_future):
        if not hasattr(coro_or_future, "__await__"):
            raise TypeError("An asyncio.Future, a coroutine or an awaitable is required")
        coro_or_future = _await(coro_or_future)
    if loop is None:
        loop = get_event_loop()
    return loop.create_task(coro_or_future)


def create_task(coro: Any, *, name: Any = None, context: Any = None) -> Any:
    return get_running_loop().create_task(coro, name=name, context=context)


# ---- the loop --------------------------------------------------------------

class AbstractEventLoop:
    """The base of the loops."""


def _run_until_complete_cb(fut: Any) -> None:
    """What run_until_complete() hangs on its future; anyio knows the root task by it."""
    if not fut.cancelled() and isinstance(fut.exception(), (SystemExit, KeyboardInterrupt)):
        # it has left run_forever() by itself; a stop now would hit the next run
        return
    fut._loop.stop()


class BaseEventLoop(AbstractEventLoop):
    def __init__(self) -> None:
        self._ready: Any = deque()
        self._timers: Any = []
        self._dead_timers = 0       # cancelled, and still in _timers
        self._seq = 0
        self._tasks: Any = {}           # id: a task that is not done
        self._task: Any = None          # the one that runs
        self._stopping = False
        self._closed = False
        self._running = False
        self._thread = 0
        self._debug = False
        self._handler: Any = None
        self._factory: Any = None
        self._executor: Any = None
        self._lock: Any = threading.Lock()
        self._from_threads: Any = deque()
        self._readers: Any = {}
        self._writers: Any = {}
        self._agens: Any = []
        self._signals: Any = {}
        r, w = os.pipe()
        os.set_blocking(r, False)
        os.set_blocking(w, False)
        self._wake_r = r
        self._wake_w = w

    def __repr__(self) -> str:
        return "<%s running=%s closed=%s debug=%s>" % (type(self).__name__, self._running, self._closed, self._debug)

    def time(self) -> float:
        return time.monotonic()

    def get_debug(self) -> bool:
        return self._debug

    def set_debug(self, enabled: Any) -> None:
        self._debug = bool(enabled)

    def is_running(self) -> bool:
        return self._running

    def is_closed(self) -> bool:
        return self._closed

    def _check_closed(self) -> None:
        if self._closed:
            raise RuntimeError("Event loop is closed")

    def stop(self) -> None:
        self._stopping = True

    def close(self) -> None:
        if self._running:
            raise RuntimeError("Cannot close a running event loop")
        if self._closed:
            return
        self._closed = True
        self._ready.clear()
        self._timers = []
        ex: Any = self._executor
        self._executor = None
        if ex is not None:
            ex.shutdown(wait=False)
        os.close(self._wake_r)
        os.close(self._wake_w)

    # -- calls

    def call_soon(self, callback: Any, *args: Any, context: Any = None) -> Any:
        self._check_closed()
        h = Handle(callback, args, self, context)
        self._ready.append(h)
        return h

    def call_soon_threadsafe(self, callback: Any, *args: Any, context: Any = None) -> Any:
        self._check_closed()
        h = Handle(callback, args, self, context)
        with self._lock:
            self._from_threads.append(h)
        try:
            os.write(self._wake_w, b"\0")
        except BlockingIOError:
            pass
        return h

    def call_later(self, delay: Any, callback: Any, *args: Any, context: Any = None) -> Any:
        if delay is None:
            raise TypeError("delay must not be None")
        return self.call_at(self.time() + delay, callback, *args, context=context)

    def call_at(self, when: Any, callback: Any, *args: Any, context: Any = None) -> Any:
        if when is None:
            raise TypeError("when cannot be None")
        self._check_closed()
        self._seq += 1
        h = TimerHandle(when, self._seq, callback, args, self, context)
        heapq.heappush(self._timers, h)
        return h

    # -- futures and tasks

    def create_future(self) -> Any:
        return Future(loop=self)

    def create_task(self, coro: Any, *, name: Any = None, context: Any = None) -> Any:
        self._check_closed()
        f: Any = self._factory
        if f is None:
            return Task(coro, loop=self, name=name, context=context)
        t: Any = f(self, coro)
        if name is not None:
            t.set_name(name)
        return t

    def set_task_factory(self, factory: Any) -> None:
        if factory is not None and not callable(factory):
            raise TypeError("task factory must be a callable or None")
        self._factory = factory

    def get_task_factory(self) -> Any:
        return self._factory

    # -- threads

    def set_default_executor(self, executor: Any) -> None:
        self._executor = executor

    def run_in_executor(self, executor: Any, func: Any, *args: Any) -> Any:
        self._check_closed()
        if executor is None:
            executor = self._executor
            if executor is None:
                import concurrent.futures
                executor = concurrent.futures.ThreadPoolExecutor(thread_name_prefix="asyncio")
                self._executor = executor
        return wrap_future(executor.submit(func, *args), loop=self)

    async def shutdown_default_executor(self, timeout: Any = None) -> None:
        ex: Any = self._executor
        self._executor = None
        if ex is not None:
            ex.shutdown(wait=True)

    async def shutdown_asyncgens(self) -> None:
        pass

    # -- files

    def add_reader(self, fd: Any, callback: Any, *args: Any) -> None:
        self._check_closed()
        self._readers[_fileno(fd)] = Handle(callback, args, self)

    def remove_reader(self, fd: Any) -> bool:
        return self._readers.pop(_fileno(fd), None) is not None

    def add_writer(self, fd: Any, callback: Any, *args: Any) -> None:
        self._check_closed()
        self._writers[_fileno(fd)] = Handle(callback, args, self)

    def remove_writer(self, fd: Any) -> bool:
        return self._writers.pop(_fileno(fd), None) is not None

    # -- errors

    def set_exception_handler(self, handler: Any) -> None:
        if handler is not None and not callable(handler):
            raise TypeError("A callable object or None is expected, got %r" % (handler,))
        self._handler = handler

    def get_exception_handler(self) -> Any:
        return self._handler

    def default_exception_handler(self, context: Any) -> None:
        import logging
        msg = context.get("message") or "Unhandled exception in event loop"
        lines = [msg]
        for k in sorted(context):
            if k not in ("message", "exception"):
                lines.append("%s: %r" % (k, context[k]))
        logging.getLogger("asyncio").error("\n".join(lines), exc_info=context.get("exception"))

    def call_exception_handler(self, context: Any) -> None:
        f: Any = self._handler
        if f is None:
            self.default_exception_handler(context)
        else:
            f(self, context)

    # -- running

    def _select(self, wait: Any) -> None:
        r, w, x = select.select([self._wake_r] + list(self._readers), list(self._writers), [], wait)
        for fd in r:
            if fd == self._wake_r:
                try:
                    while os.read(self._wake_r, 4096):
                        pass
                except BlockingIOError:
                    pass
            elif fd in self._readers:
                self._ready.append(self._readers[fd])
        for fd in w:
            if fd in self._writers:
                self._ready.append(self._writers[fd])

    def _once(self) -> None:
        timers: Any = self._timers
        if self._dead_timers > 50 and self._dead_timers * 2 > len(timers):
            # most of them were called off: they go now, not at their time
            timers = [t for t in timers if not t._cancelled]
            heapq.heapify(timers)
            self._timers = timers
            self._dead_timers = 0
        while timers and timers[0]._cancelled:
            heapq.heappop(timers)
            self._dead_timers -= 1
        wait: Any = None
        if self._ready or self._stopping:
            wait = 0
        elif timers:
            wait = timers[0]._when - self.time()
            if wait < 0:
                wait = 0
        if wait != 0 or self._readers or self._writers:
            self._select(wait)
        if self._from_threads:
            with self._lock:
                while self._from_threads:
                    self._ready.append(self._from_threads.popleft())
        if timers:
            end = self.time() + 1e-9
            while timers and timers[0]._when < end:
                self._ready.append(heapq.heappop(timers))
        for i in range(len(self._ready)):
            h: Any = self._ready.popleft()
            if not h._cancelled:
                h._run()

    def run_forever(self) -> None:
        self._check_closed()
        if self._running:
            raise RuntimeError("This event loop is already running")
        if _now.loop is not None:
            raise RuntimeError("Cannot run the event loop while another loop is running")
        self._running = True
        self._thread = threading.get_ident()
        _now.loop = self
        try:
            while True:
                self._once()
                if self._stopping:
                    break
        finally:
            self._stopping = False
            self._running = False
            _now.loop = None

    def run_until_complete(self, future: Any) -> Any:
        self._check_closed()
        if self._running:
            raise RuntimeError("This event loop is already running")
        if _now.loop is not None:
            raise RuntimeError("Cannot run the event loop while another loop is running")
        fut: Any = ensure_future(future, loop=self)
        fut.add_done_callback(_run_until_complete_cb)
        try:
            self.run_forever()
        finally:
            fut.remove_done_callback(_run_until_complete_cb)
        if not fut.done():
            raise RuntimeError("Event loop stopped before Future completed.")
        return fut.result()


class _UnixSelectorEventLoop(BaseEventLoop):
    pass


SelectorEventLoop = _UnixSelectorEventLoop
EventLoop = _UnixSelectorEventLoop


def _fileno(fd: Any) -> int:
    if isinstance(fd, int):
        return fd
    return fd.fileno()


class _Maker:
    make: Any = None        # _pxxaionet's loop, where the program has it


_maker = _Maker()


def new_event_loop() -> Any:
    if _maker.make is not None:
        return _maker.make()
    return _UnixSelectorEventLoop()


class Runner:
    def __init__(self, *, debug: Any = None, loop_factory: Any = None) -> None:
        self._debug: Any = debug
        self._make: Any = loop_factory
        self._loop: Any = None
        self._context: Any = None
        self._over = False

    def __enter__(self) -> Any:
        self._start()
        return self

    def __exit__(self, *exc: Any) -> None:
        self.close()

    def _start(self) -> None:
        if self._over:
            raise RuntimeError("Runner is closed")
        if self._loop is not None:
            return
        f: Any = self._make
        if f is None:
            self._loop = new_event_loop()
            set_event_loop(self._loop)
        else:
            self._loop = f()
        if self._debug is not None:
            self._loop.set_debug(self._debug)
        self._context = contextvars.copy_context()

    def get_loop(self) -> Any:
        self._start()
        return self._loop

    def run(self, coro: Any, *, context: Any = None) -> Any:
        if _now.loop is not None:
            raise RuntimeError("Runner.run() cannot be called from a running event loop")
        if not iscoroutine(coro):
            if not hasattr(coro, "__await__"):
                raise TypeError("An asyncio.Future, a coroutine or an awaitable is required")
            coro = _await(coro)
        self._start()
        task: Any = self._loop.create_task(coro, context=self._context if context is None else context)
        return self._loop.run_until_complete(task)

    def close(self) -> None:
        if self._loop is None or self._over:
            return
        loop: Any = self._loop
        try:
            _cancel_all(loop)
            loop.run_until_complete(loop.shutdown_asyncgens())
            loop.run_until_complete(loop.shutdown_default_executor())
        finally:
            if self._make is None:
                set_event_loop(None)
            loop.close()
            self._loop = None
            self._over = True


def _cancel_all(loop: Any) -> None:
    left: Any = [t for t in loop._tasks.values() if not t.done()]
    if not left:
        return
    for t in left:
        t.cancel()
    loop.run_until_complete(gather(*left, return_exceptions=True))
    for t in left:
        if not t.cancelled() and t.exception() is not None:
            loop.call_exception_handler({"message": "unhandled exception during asyncio.run() shutdown",
                                         "exception": t.exception(), "task": t})


def run(main: Any, *, debug: Any = None, loop_factory: Any = None) -> Any:
    if _now.loop is not None:
        raise RuntimeError("asyncio.run() cannot be called from a running event loop")
    with Runner(debug=debug, loop_factory=loop_factory) as r:
        return r.run(main)


# ---- waiting ---------------------------------------------------------------

class _Round:
    """One round of the loop."""

    def __await__(self) -> Any:
        yield None


def _set_unless_done(fut: Any, value: Any) -> None:
    if not fut.done():
        fut.set_result(value)


_round = _Round()


async def sleep(delay: Any, result: Any = None) -> Any:
    if delay != delay:
        raise ValueError("Invalid delay: NaN (not a number)")
    if delay <= 0:
        await _round
        return result
    loop = get_running_loop()
    fut = loop.create_future()
    h = loop.call_later(delay, _set_unless_done, fut, result)
    try:
        return await fut
    finally:
        h.cancel()


class _Gathering(Future):
    """What gather() gives: cancelling it cancels what it waits for."""

    def __init__(self, children: Any, *, loop: Any) -> None:
        Future.__init__(self, loop=loop)
        self._children: Any = children
        self._asked = False

    def cancel(self, msg: Any = None) -> bool:
        if self.done():
            return False
        hit = False
        for c in self._children:
            if c.cancel(msg):
                hit = True
        if hit:
            self._asked = True
        return hit


def gather(*coros_or_futures: Any, return_exceptions: bool = False) -> Any:
    if not coros_or_futures:
        fut: Any = get_event_loop().create_future()
        fut.set_result([])
        return fut
    loop: Any = None
    seen: Any = {}
    futs: Any = []
    children: Any = []
    for c in coros_or_futures:
        f: Any = seen.get(id(c))
        if f is None:
            f = ensure_future(c, loop=loop)
            if loop is None:
                loop = f._loop
            seen[id(c)] = f
            futs.append(f)
        children.append(f)
    outer: Any = _Gathering(futs, loop=loop)
    left = len(futs)

    def one(fut: Any) -> None:
        nonlocal left
        left -= 1
        if outer.done():
            if not fut.cancelled():
                fut.exception()
            return
        if not return_exceptions:
            if fut.cancelled():
                outer.set_exception(fut._cancelled_error())
                return
            if fut.exception() is not None:
                outer.set_exception(fut.exception())
                return
        if left == 0:
            res: Any = []
            for c in children:
                if c.cancelled():
                    res.append(CancelledError("" if c._cancel_message is None else c._cancel_message))
                elif c.exception() is not None:
                    res.append(c.exception())
                else:
                    res.append(c.result())
            if outer._asked:
                outer.set_exception(fut._cancelled_error() if fut.cancelled() else CancelledError())
            else:
                outer.set_result(res)

    for f in futs:
        f.add_done_callback(one)
    return outer


async def wait(fs: Any, *, timeout: Any = None, return_when: str = ALL_COMPLETED) -> Any:
    if isinstance(fs, Future) or iscoroutine(fs):
        raise TypeError("expect a list of futures, not %s" % type(fs).__name__)
    if not fs:
        raise ValueError("Set of Tasks/Futures is empty.")
    if return_when not in (FIRST_COMPLETED, FIRST_EXCEPTION, ALL_COMPLETED):
        raise ValueError("Invalid return_when value: %s" % return_when)
    todo: Any = set(fs)
    for f in todo:
        if iscoroutine(f):
            raise TypeError("Passing coroutines is forbidden, use tasks explicitly.")
    loop = get_running_loop()
    return await _wait(todo, timeout, return_when, loop)


async def _wait(fs: Any, timeout: Any, return_when: str, loop: Any) -> Any:
    waiter: Any = loop.create_future()
    h: Any = None
    if timeout is not None:
        h = loop.call_later(timeout, _set_unless_done, waiter, None)
    left = len(fs)

    def one(f: Any) -> None:
        nonlocal left
        left -= 1
        if (left <= 0 or return_when == FIRST_COMPLETED or
                return_when == FIRST_EXCEPTION and not f.cancelled() and f.exception() is not None):
            if h is not None:
                h.cancel()
            _set_unless_done(waiter, None)

    for f in fs:
        f.add_done_callback(one)
    try:
        await waiter
    finally:
        if h is not None:
            h.cancel()
        for f in fs:
            f.remove_done_callback(one)
    done: Any = set()
    pending: Any = set()
    for f in fs:
        if f.done():
            done.add(f)
        else:
            pending.add(f)
    return done, pending


class Timeout:
    """What timeout() gives: `async with` it."""

    def __init__(self, when: Any) -> None:
        self._when: Any = when
        self._state = "created"
        self._task: Any = None
        self._handle: Any = None
        self._before = 0

    def when(self) -> Any:
        return self._when

    def expired(self) -> bool:
        return self._state == "expiring" or self._state == "expired"

    def reschedule(self, when: Any) -> None:
        if self._state != "active":
            if self._state == "created":
                raise RuntimeError("Timeout has not been entered")
            raise RuntimeError("Cannot change state of %s Timeout" % self._state)
        self._when = when
        if self._handle is not None:
            self._handle.cancel()
        self._handle = None
        if when is not None:
            loop = get_running_loop()
            if when <= loop.time():
                self._handle = loop.call_soon(self._fire)
            else:
                self._handle = loop.call_at(when, self._fire)

    def _fire(self) -> None:
        self._task.cancel()
        self._state = "expiring"
        self._handle = None

    def __repr__(self) -> str:
        s = "<Timeout [%s]" % self._state
        if self._state == "active":
            s += " when=%s" % (round(self._when, 3) if self._when is not None else None)
        return s + ">"

    async def __aenter__(self) -> Any:
        if self._state != "created":
            raise RuntimeError("Timeout has already been entered")
        task = current_task()
        if task is None:
            raise RuntimeError("Timeout should be used inside a task")
        self._state = "active"
        self._task = task
        self._before = task.cancelling()
        self.reschedule(self._when)
        return self

    async def __aexit__(self, kind: Any, exc: Any, tb: Any) -> Any:
        if self._handle is not None:
            self._handle.cancel()
            self._handle = None
        if self._state == "expiring":
            self._state = "expired"
            if self._task.uncancel() <= self._before and kind is not None:
                if issubclass(kind, CancelledError):
                    raise TimeoutError from exc
        elif self._state == "active":
            self._state = "exited"
        return None


def timeout(delay: Any) -> Any:
    return Timeout(None if delay is None else get_running_loop().time() + delay)


def timeout_at(when: Any) -> Any:
    return Timeout(when)


async def wait_for(fut: Any, timeout: Any) -> Any:
    if timeout is not None and timeout <= 0:
        fut = ensure_future(fut)
        if fut.done():
            return fut.result()
        fut.cancel()
        try:
            await _until_done(fut)
            return fut.result()
        except CancelledError as e:
            raise TimeoutError from e
    async with Timeout(None if timeout is None else get_running_loop().time() + timeout):
        return await fut


async def _until_done(fut: Any) -> None:
    loop = get_running_loop()
    waiter = loop.create_future()

    def one(f: Any) -> None:
        _set_unless_done(waiter, None)

    fut.add_done_callback(one)
    try:
        await waiter
    finally:
        fut.remove_done_callback(one)


def shield(arg: Any) -> Any:
    inner: Any = ensure_future(arg)
    if inner.done():
        return inner
    outer: Any = inner._loop.create_future()

    def inner_done(f: Any) -> None:
        if outer.cancelled():
            if not f.cancelled():
                f.exception()
            return
        if f.cancelled():
            outer.cancel()
        elif f.exception() is not None:
            outer.set_exception(f.exception())
        else:
            outer.set_result(f.result())

    def outer_done(f: Any) -> None:
        if not inner.done():
            inner.remove_done_callback(inner_done)

    inner.add_done_callback(inner_done)
    outer.add_done_callback(outer_done)
    return outer


class _AsCompleted:
    def __init__(self, fs: Any, timeout: Any) -> None:
        self._done: Any = Queue()
        loop: Any = get_event_loop()
        self._todo: Any = {ensure_future(f, loop=loop) for f in set(fs)}
        self._left = len(self._todo)
        self._timer: Any = None
        if self._todo and timeout is not None:
            self._timer = loop.call_later(timeout, self._late)
        for f in self._todo:
            f.add_done_callback(self._one)

    def _late(self) -> None:
        for f in self._todo:
            f.remove_done_callback(self._one)
            self._done.put_nowait(None)
        self._todo = set()

    def _one(self, f: Any) -> None:
        if not self._todo:
            return
        self._todo.discard(f)
        self._done.put_nowait(f)
        if not self._todo and self._timer is not None:
            self._timer.cancel()

    async def _next(self, plain: bool) -> Any:
        f = await self._done.get()
        if f is None:
            raise TimeoutError
        if plain:
            return f.result()
        return f

    def __iter__(self) -> Any:
        return self

    def __next__(self) -> Any:
        if self._left == 0:
            raise StopIteration
        self._left -= 1
        return self._next(True)

    def __aiter__(self) -> Any:
        return self

    async def __anext__(self) -> Any:
        if self._left == 0:
            raise StopAsyncIteration
        self._left -= 1
        return await self._next(False)


def as_completed(fs: Any, *, timeout: Any = None) -> Any:
    if isinstance(fs, Future) or iscoroutine(fs):
        raise TypeError("expect an iterable of futures, not %s" % type(fs).__name__)
    return _AsCompleted(fs, timeout)


class TaskGroup:
    def __init__(self) -> None:
        self._entered = False
        self._leaving = False
        self._aborting = False
        self._loop: Any = None
        self._parent: Any = None
        self._asked = False
        self._tasks: Any = []
        self._errors: Any = []
        self._base: Any = None
        self._wait: Any = None

    def __repr__(self) -> str:
        s = ""
        if self._tasks:
            s += " tasks=%d" % len(self._tasks)
        if self._errors:
            s += " errors=%d" % len(self._errors)
        if self._aborting:
            s += " cancelling"
        elif self._entered:
            s += " entered"
        return "<TaskGroup%s>" % s

    async def __aenter__(self) -> Any:
        if self._entered:
            raise RuntimeError("TaskGroup %r has been already entered" % (self,))
        self._entered = True
        self._loop = get_running_loop()
        self._parent = current_task()
        if self._parent is None:
            raise RuntimeError("TaskGroup %r cannot determine the parent task" % (self,))
        return self

    async def __aexit__(self, kind: Any, exc: Any, tb: Any) -> Any:
        self._leaving = True
        if exc is not None and isinstance(exc, (SystemExit, KeyboardInterrupt)) and self._base is None:
            self._base = exc
        cancelled: Any = None
        if kind is not None and issubclass(kind, CancelledError):
            cancelled = exc
        taken_back = self._asked
        if taken_back:
            if self._parent.uncancel() == 0:
                cancelled = None
        if kind is not None and not self._aborting:
            self._abort()
        while self._tasks:
            if self._wait is None:
                self._wait = self._loop.create_future()
            try:
                await self._wait
            except CancelledError as e:
                if not self._aborting:
                    cancelled = e
                    self._abort()
            self._wait = None
        # a child that failed while this waited asked for the cancel only then
        if self._asked and not taken_back:
            self._parent.uncancel()
        if self._base is not None:
            raise self._base
        if cancelled is not None and not self._errors:
            raise cancelled
        if kind is not None and not issubclass(kind, CancelledError):
            self._errors.append(exc)
        if self._errors:
            if self._parent.cancelling():
                self._parent.uncancel()
                self._parent.cancel()
            errors: Any = self._errors
            self._errors = []
            raise BaseExceptionGroup("unhandled errors in a TaskGroup", errors) from None
        return None

    def create_task(self, coro: Any, *, name: Any = None, context: Any = None) -> Any:
        if not self._entered:
            coro.close()
            raise RuntimeError("TaskGroup %r has not been entered" % (self,))
        if self._leaving and not self._tasks:
            coro.close()
            raise RuntimeError("TaskGroup %r is finished" % (self,))
        if self._aborting:
            coro.close()
            raise RuntimeError("TaskGroup %r is shutting down" % (self,))
        t: Any = self._loop.create_task(coro, name=name, context=context)
        self._tasks.append(t)
        t.add_done_callback(self._one)
        return t

    def _abort(self) -> None:
        self._aborting = True
        for t in list(self._tasks):
            if not t.done():
                t.cancel()

    def _one(self, task: Any) -> None:
        self._tasks.remove(task)
        if self._wait is not None and not self._tasks:
            _set_unless_done(self._wait, True)
        if task.cancelled():
            return
        e: Any = task.exception()
        if e is None:
            return
        self._errors.append(e)
        if isinstance(e, (SystemExit, KeyboardInterrupt)) and self._base is None:
            self._base = e
        if self._parent.done():
            self._loop.call_exception_handler({"message": "Task %r has errored out but its parent task %r is already completed"
                                               % (task, self._parent), "exception": e, "task": task})
            return
        if not self._aborting and not self._asked:
            self._abort()
            self._asked = True
            self._parent.cancel()


# ---- threads ---------------------------------------------------------------

class _Bridge:
    """Carries the end of a concurrent.futures.Future over to a future of the
    loop. The first one keeps its callbacks, so this lets go of both when it is
    done: they would keep each other otherwise."""

    def __init__(self, loop: Any, mine: Any, theirs: Any) -> None:
        self._loop: Any = loop
        self._mine: Any = mine
        self._theirs: Any = theirs

    def copy(self) -> None:
        mine: Any = self._mine
        theirs: Any = self._theirs
        self._mine = None
        self._theirs = None
        if mine is None or mine.done():
            return
        if theirs.cancelled():
            mine.cancel()
            return
        e: Any = theirs.exception()
        if e is not None:
            mine.set_exception(e)
        else:
            mine.set_result(theirs.result())

    def theirs_done(self, f: Any) -> None:
        loop: Any = self._loop
        self._loop = None
        if loop.is_closed():
            self._mine = None
            self._theirs = None
        else:
            loop.call_soon_threadsafe(self.copy)

    def mine_done(self, f: Any) -> None:
        theirs: Any = self._theirs
        if theirs is not None and f.cancelled():
            theirs.cancel()


def wrap_future(future: Any, *, loop: Any = None) -> Any:
    if isinstance(future, Future):
        return future
    if loop is None:
        loop = get_event_loop()
    mine: Any = loop.create_future()

    b = _Bridge(loop, mine, future)
    mine.add_done_callback(b.mine_done)
    future.add_done_callback(b.theirs_done)
    return mine


async def to_thread(func: Any, /, *args: Any, **kwargs: Any) -> Any:
    loop = get_running_loop()
    ctx = contextvars.copy_context()

    def call() -> Any:
        return ctx.run(func, *args, **kwargs)

    return await loop.run_in_executor(None, call)


def run_coroutine_threadsafe(coro: Any, loop: Any) -> Any:
    import concurrent.futures
    if not iscoroutine(coro):
        raise TypeError("A coroutine object is required")
    theirs: Any = concurrent.futures.Future()

    def done(t: Any) -> None:
        if t.cancelled():
            theirs.cancel()
        elif t.exception() is not None:
            theirs.set_exception(t.exception())
        else:
            theirs.set_result(t.result())

    def start() -> None:
        try:
            ensure_future(coro, loop=loop).add_done_callback(done)
        except BaseException as e:
            theirs.set_exception(e)
            raise

    loop.call_soon_threadsafe(start)
    return theirs


# ---- synchronisation -------------------------------------------------------

class Lock:
    def __init__(self) -> None:
        self._locked = False
        self._waiters: Any = deque()

    def __repr__(self) -> str:
        s = "locked" if self._locked else "unlocked"
        if self._waiters:
            s += ", waiters:%d" % len(self._waiters)
        return "<asyncio.locks.Lock object at 0x%x [%s]>" % (id(self), s)

    def locked(self) -> bool:
        return self._locked

    async def acquire(self) -> bool:
        if not self._locked and all([w.cancelled() for w in self._waiters]):
            self._locked = True
            return True
        fut = get_running_loop().create_future()
        self._waiters.append(fut)
        try:
            try:
                await fut
            finally:
                self._waiters.remove(fut)
        except CancelledError:
            if not self._locked:
                self._wake()
            raise
        self._locked = True
        return True

    def release(self) -> None:
        if not self._locked:
            raise RuntimeError("Lock is not acquired.")
        self._locked = False
        self._wake()

    def _wake(self) -> None:
        if self._waiters:
            _set_unless_done(self._waiters[0], True)

    async def __aenter__(self) -> None:
        await self.acquire()

    async def __aexit__(self, *exc: Any) -> None:
        self.release()


class Event:
    def __init__(self) -> None:
        self._waiters: Any = deque()
        self._value = False

    def __repr__(self) -> str:
        s = "set" if self._value else "unset"
        if self._waiters:
            s += ", waiters:%d" % len(self._waiters)
        return "<asyncio.locks.Event object at 0x%x [%s]>" % (id(self), s)

    def is_set(self) -> bool:
        return self._value

    def set(self) -> None:
        if not self._value:
            self._value = True
            for f in self._waiters:
                _set_unless_done(f, True)

    def clear(self) -> None:
        self._value = False

    async def wait(self) -> bool:
        if self._value:
            return True
        fut = get_running_loop().create_future()
        self._waiters.append(fut)
        try:
            await fut
            return True
        finally:
            self._waiters.remove(fut)


class Condition:
    def __init__(self, lock: Any = None) -> None:
        self._lock: Any = Lock() if lock is None else lock
        self._waiters: Any = deque()

    def locked(self) -> bool:
        return self._lock.locked()

    async def acquire(self) -> bool:
        return await self._lock.acquire()

    def release(self) -> None:
        self._lock.release()

    async def __aenter__(self) -> None:
        await self._lock.acquire()

    async def __aexit__(self, *exc: Any) -> None:
        self._lock.release()

    async def wait(self) -> bool:
        if not self._lock.locked():
            raise RuntimeError("cannot wait on un-acquired lock")
        fut = get_running_loop().create_future()
        self._lock.release()
        try:
            try:
                self._waiters.append(fut)
                try:
                    await fut
                    return True
                finally:
                    self._waiters.remove(fut)
            finally:
                err: Any = None
                while True:
                    try:
                        await self._lock.acquire()
                        break
                    except CancelledError as e:
                        err = e
                if err is not None:
                    raise err
        except BaseException:
            self._notify(1)
            raise

    async def wait_for(self, predicate: Any) -> Any:
        r: Any = predicate()
        while not r:
            await self.wait()
            r = predicate()
        return r

    def notify(self, n: int = 1) -> None:
        if not self._lock.locked():
            raise RuntimeError("cannot notify on un-acquired lock")
        self._notify(n)

    def _notify(self, n: int) -> None:
        k = 0
        for f in self._waiters:
            if k >= n:
                break
            if not f.done():
                k += 1
                f.set_result(False)

    def notify_all(self) -> None:
        self.notify(len(self._waiters))


class Semaphore:
    def __init__(self, value: int = 1) -> None:
        if value < 0:
            raise ValueError("Semaphore initial value must be >= 0")
        self._waiters: Any = deque()
        self._value = value

    def __repr__(self) -> str:
        s = "locked" if self.locked() else "unlocked, value:%d" % self._value
        if self._waiters:
            s += ", waiters:%d" % len(self._waiters)
        return "<asyncio.locks.%s object at 0x%x [%s]>" % (type(self).__name__, id(self), s)

    def locked(self) -> bool:
        return self._value == 0 or any([not w.cancelled() for w in self._waiters])

    async def acquire(self) -> bool:
        if not self.locked():
            self._value -= 1
            return True
        fut = get_running_loop().create_future()
        self._waiters.append(fut)
        try:
            try:
                await fut
            finally:
                self._waiters.remove(fut)
        except CancelledError:
            if fut.done() and not fut.cancelled():
                self._value += 1
            raise
        finally:
            while self._value > 0:
                if not self._wake():
                    break
        return True

    def release(self) -> None:
        self._value += 1
        self._wake()

    def _wake(self) -> bool:
        for f in self._waiters:
            if not f.done():
                self._value -= 1
                f.set_result(True)
                return True
        return False

    async def __aenter__(self) -> None:
        await self.acquire()

    async def __aexit__(self, *exc: Any) -> None:
        self.release()


class BoundedSemaphore(Semaphore):
    def __init__(self, value: int = 1) -> None:
        self._bound = value
        Semaphore.__init__(self, value)

    def release(self) -> None:
        if self._value >= self._bound:
            raise ValueError("BoundedSemaphore released too many times")
        Semaphore.release(self)


class Barrier:
    def __init__(self, parties: int) -> None:
        if parties < 1:
            raise ValueError("parties must be >= 1")
        self._cond: Any = Condition()
        self._parties = parties
        self._state = "filling"
        self._count = 0

    @property
    def parties(self) -> int:
        return self._parties

    @property
    def n_waiting(self) -> int:
        return self._count if self._state == "filling" else 0

    @property
    def broken(self) -> bool:
        return self._state == "broken"

    async def __aenter__(self) -> int:
        return await self.wait()

    async def __aexit__(self, *exc: Any) -> None:
        pass

    async def wait(self) -> int:
        async with self._cond:
            while self._state == "draining" or self._state == "resetting":
                await self._cond.wait()
            if self._state == "broken":
                raise BrokenBarrierError("Barrier aborted")
            index = self._count
            self._count += 1
            try:
                if index + 1 == self._parties:
                    self._state = "draining"
                    self._cond.notify_all()
                else:
                    while self._state == "filling":
                        await self._cond.wait()
                    if self._state == "broken" or self._state == "resetting":
                        raise BrokenBarrierError("Abort or reset of barrier")
                return index
            finally:
                self._count -= 1
                if self._count == 0 and (self._state == "draining" or self._state == "resetting"):
                    self._state = "filling"
                    self._cond.notify_all()

    async def reset(self) -> None:
        async with self._cond:
            if self._count > 0:
                self._state = "resetting"
            else:
                self._state = "filling"
            self._cond.notify_all()

    async def abort(self) -> None:
        async with self._cond:
            self._state = "broken"
            self._cond.notify_all()


# ---- queues ----------------------------------------------------------------

class Queue:
    def __init__(self, maxsize: int = 0) -> None:
        self._maxsize = maxsize
        self._getters: Any = deque()
        self._putters: Any = deque()
        self._unfinished = 0
        self._finished: Any = Event()
        self._finished.set()
        self._shut = False
        self._queue: Any = deque()
        self._init(maxsize)

    def _init(self, maxsize: int) -> None:
        self._queue = deque()

    def _get(self) -> Any:
        return self._queue.popleft()

    def _put(self, item: Any) -> None:
        self._queue.append(item)

    def _wakeup_next(self, waiters: Any) -> None:
        while waiters:
            w: Any = waiters.popleft()
            if not w.done():
                w.set_result(None)
                break

    @property
    def maxsize(self) -> int:
        return self._maxsize

    def qsize(self) -> int:
        return len(self._queue)

    def empty(self) -> bool:
        return not self._queue

    def full(self) -> bool:
        return self._maxsize > 0 and self.qsize() >= self._maxsize

    async def put(self, item: Any) -> None:
        while self.full():
            if self._shut:
                raise QueueShutDown
            w = get_running_loop().create_future()
            self._putters.append(w)
            try:
                await w
            except BaseException:
                w.cancel()
                if w in self._putters:
                    self._putters.remove(w)
                if not self.full() and not w.cancelled():
                    self._wakeup_next(self._putters)
                raise
        self.put_nowait(item)

    def put_nowait(self, item: Any) -> None:
        if self._shut:
            raise QueueShutDown
        if self.full():
            raise QueueFull
        self._put(item)
        self._unfinished += 1
        self._finished.clear()
        self._wakeup_next(self._getters)

    async def get(self) -> Any:
        while self.empty():
            if self._shut:
                raise QueueShutDown
            w = get_running_loop().create_future()
            self._getters.append(w)
            try:
                await w
            except BaseException:
                w.cancel()
                if w in self._getters:
                    self._getters.remove(w)
                if not self.empty() and not w.cancelled():
                    self._wakeup_next(self._getters)
                raise
        return self.get_nowait()

    def get_nowait(self) -> Any:
        if self.empty():
            if self._shut:
                raise QueueShutDown
            raise QueueEmpty
        item: Any = self._get()
        self._wakeup_next(self._putters)
        return item

    def task_done(self) -> None:
        if self._unfinished <= 0:
            raise ValueError("task_done() called too many times")
        self._unfinished -= 1
        if self._unfinished == 0:
            self._finished.set()

    async def join(self) -> None:
        if self._unfinished > 0:
            await self._finished.wait()

    def shutdown(self, immediate: bool = False) -> None:
        self._shut = True
        if immediate:
            while not self.empty():
                self._get()
                if self._unfinished > 0:
                    self._unfinished -= 1
            if self._unfinished == 0:
                self._finished.set()
        while self._getters:
            _set_unless_done(self._getters.popleft(), None)
        while self._putters:
            _set_unless_done(self._putters.popleft(), None)


class PriorityQueue(Queue):
    def _init(self, maxsize: int) -> None:
        self._queue = []

    def _put(self, item: Any) -> None:
        heapq.heappush(self._queue, item)

    def _get(self) -> Any:
        return heapq.heappop(self._queue)


class LifoQueue(Queue):
    def _init(self, maxsize: int) -> None:
        self._queue = []

    def _put(self, item: Any) -> None:
        self._queue.append(item)

    def _get(self) -> Any:
        return self._queue.pop()
