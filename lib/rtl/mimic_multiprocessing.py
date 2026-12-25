# SPDX-License-Identifier: 0BSD
"""Python's `multiprocessing`: processes that share queues, locks and values.

A process is started with fork(), whichever start method is asked for: the
child is a copy of the running program, so what the parent had made is there.
A pickle can name a function only when the process reading it is a copy of one
that has pickled that function; a Pool looks after that by itself.

A Queue is a file without a name, with its lock: put() never waits for a
reader, and nothing is lost when the process that wrote ends.
"""
from typing import Any
import atexit
import collections
import fcntl
import mmap
import os
import pickle
import select
import signal
import struct
import sys
import tempfile
import time
import traceback
from queue import Empty, Full


class ProcessError(Exception):
    pass


class BufferTooShort(ProcessError):
    pass


class TimeoutError(ProcessError):
    pass


class AuthenticationError(ProcessError):
    pass


def _left(end: Any) -> Any:
    if end is None:
        return None
    return max(0.0, end - time.monotonic())


def _end(timeout: Any) -> Any:
    if timeout is None:
        return None
    return time.monotonic() + max(0.0, timeout)


def _readable(fd: int, timeout: Any) -> bool:
    p: Any = select.poll()
    p.register(fd, select.POLLIN)
    if timeout is None:
        return len(p.poll()) > 0
    return len(p.poll(int(timeout * 1000 + 0.999))) > 0


# What processes share is inherited: it is known by a number, and a process
# that was forked before it was made does not have it.

_shared: Any = {}
_count: Any = [0]


def _share(obj: Any) -> int:
    _count[0] += 1
    _shared[_count[0]] = obj
    return _count[0]


def _shared_object(n: Any) -> Any:
    if n not in _shared:
        raise RuntimeError("the object was made after this process had started")
    return _shared[n]


pickle._functions["_shared_object"] = _shared_object


class _Tokens:
    """a pipe with a byte in it for everything that may be taken"""

    def __init__(self, n: int = 0):
        self.r, self.w = os.pipe()
        os.set_blocking(self.r, False)
        self.give(n)

    def give(self, n: int = 1) -> None:
        while n > 0:
            n -= os.write(self.w, b"." * min(n, 4096))

    def take(self, timeout: Any = None) -> bool:
        end = _end(timeout)
        while True:
            try:
                if len(os.read(self.r, 1)) == 1:
                    return True
            except BlockingIOError:
                pass
            left = _left(end)
            if left is not None and left <= 0:
                return False
            _readable(self.r, left)

    def any(self) -> bool:
        return _readable(self.r, 0)

    def __del__(self) -> None:
        try:
            os.close(self.r)
            os.close(self.w)
        except OSError:
            pass


class _Numbers:
    """a few integers that every process sees"""

    def __init__(self, n: int):
        self.m: Any = mmap.mmap(-1, 8 * n)

    def get(self, i: int) -> int:
        return struct.unpack_from("<q", self.m, 8 * i)[0]

    def set(self, i: int, v: int) -> None:
        struct.pack_into("<q", self.m, 8 * i, v)


class _Inherited:
    """what may be handed to a Process, and not sent through a Queue
    (unless a Manager made it)"""

    _number = 0

    def __reduce__(self) -> Any:
        if self._number > 0:
            return _shared_object, (self._number,)
        raise RuntimeError("%s objects should only be shared between processes through inheritance"
                           % type(self).__name__)


class Semaphore(_Inherited):
    _kind = "Semaphore"

    def __init__(self, value: int = 1):
        if value < 0:
            raise ValueError("semaphore initial value must be non-negative")
        self._tokens = _Tokens(value)
        self._value = _Numbers(1)
        self._value.set(0, value)
        self._most = 0

    def acquire(self, block: Any = True, timeout: Any = None) -> bool:
        if not self._tokens.take(timeout if block else 0):
            return False
        return True

    def release(self) -> None:
        self._tokens.give()

    def __enter__(self) -> Any:
        return self.acquire()

    def __exit__(self, a: Any, b: Any, c: Any) -> None:
        self.release()


class BoundedSemaphore(Semaphore):
    def __init__(self, value: int = 1):
        super().__init__(value)
        self._given = _Tokens(0)

    def acquire(self, block: Any = True, timeout: Any = None) -> bool:
        if not self._tokens.take(timeout if block else 0):
            return False
        self._given.give()
        return True

    def release(self) -> None:
        if not self._given.take(0):
            raise ValueError("semaphore or lock released too many times")
        self._tokens.give()


class Lock(BoundedSemaphore):
    def __init__(self) -> None:
        super().__init__(1)

    def locked(self) -> bool:
        return not self._tokens.any()

    def __repr__(self) -> str:
        return "<Lock(owner=%s)>" % ("SomeOtherProcess" if self.locked() else "None")


class RLock(_Inherited):
    def __init__(self) -> None:
        self._tokens = _Tokens(1)
        self._state = _Numbers(2)      # the owner, and how many times

    def acquire(self, block: Any = True, timeout: Any = None) -> bool:
        if self._state.get(0) != os.getpid():
            if not self._tokens.take(timeout if block else 0):
                return False
            self._state.set(0, os.getpid())
        self._state.set(1, self._state.get(1) + 1)
        return True

    def release(self) -> None:
        if self._state.get(0) != os.getpid():
            raise AssertionError("attempt to release recursive lock not owned by thread")
        n = self._state.get(1) - 1
        self._state.set(1, n)
        if n == 0:
            self._state.set(0, 0)
            self._tokens.give()

    def locked(self) -> bool:
        return self._state.get(0) != 0

    def __enter__(self) -> Any:
        return self.acquire()

    def __exit__(self, a: Any, b: Any, c: Any) -> None:
        self.release()


class Condition(_Inherited):
    def __init__(self, lock: Any = None):
        self._lock: Any = lock if lock is not None else RLock()
        self._wake = _Tokens(0)
        self._waiting = _Numbers(1)

    def acquire(self, block: Any = True, timeout: Any = None) -> bool:
        return self._lock.acquire(block, timeout)

    def release(self) -> None:
        self._lock.release()

    def __enter__(self) -> Any:
        return self._lock.acquire()

    def __exit__(self, a: Any, b: Any, c: Any) -> None:
        self._lock.release()

    def wait(self, timeout: Any = None) -> bool:
        self._waiting.set(0, self._waiting.get(0) + 1)
        depth = 1
        if isinstance(self._lock, RLock):
            depth = self._lock._state.get(1)
        for i in range(depth):
            self._lock.release()
        woken = self._wake.take(timeout)
        for i in range(depth):
            self._lock.acquire()
        if not woken:
            # a token given since then was for this one
            woken = self._wake.take(0)
            if not woken:
                self._waiting.set(0, self._waiting.get(0) - 1)
        return woken

    def wait_for(self, predicate: Any, timeout: Any = None) -> Any:
        end = _end(timeout)
        result = predicate()
        while not result:
            left = _left(end)
            if left is not None and left <= 0:
                break
            self.wait(left)
            result = predicate()
        return result

    def notify(self, n: int = 1) -> None:
        k = min(n, self._waiting.get(0))
        self._waiting.set(0, self._waiting.get(0) - k)
        self._wake.give(k)

    def notify_all(self) -> None:
        self.notify(self._waiting.get(0))


class Event(_Inherited):
    def __init__(self) -> None:
        self._lock = Lock()
        self._flag = _Tokens(0)

    def is_set(self) -> bool:
        return self._flag.any()

    def set(self) -> None:
        with self._lock:
            if not self._flag.any():
                self._flag.give()

    def clear(self) -> None:
        with self._lock:
            self._flag.take(0)

    def wait(self, timeout: Any = None) -> bool:
        return _readable(self._flag.r, timeout)

    def __repr__(self) -> str:
        return "<Event at %#x %s>" % (id(self), "set" if self.is_set() else "unset")


class BrokenBarrierError(RuntimeError):
    pass


class Barrier(_Inherited):
    def __init__(self, parties: int, action: Any = None, timeout: Any = None):
        if parties < 1:
            raise ValueError("parties must be >= 1")
        self.parties = parties
        self._action: Any = action
        self._timeout: Any = timeout
        self._cond = Condition()
        self._state = _Numbers(2)       # 0 filling, 1 draining, -2 broken; how many

    @property
    def n_waiting(self) -> int:
        return self._state.get(1) if self._state.get(0) == 0 else 0

    @property
    def broken(self) -> bool:
        return self._state.get(0) == -2

    def _break(self) -> None:
        self._state.set(0, -2)
        self._cond.notify_all()

    def wait(self, timeout: Any = None) -> int:
        if timeout is None:
            timeout = self._timeout
        s = self._state
        with self._cond:
            self._cond.wait_for(lambda: s.get(0) != 1)
            if s.get(0) < 0:
                raise BrokenBarrierError
            index = s.get(1)
            s.set(1, index + 1)
            try:
                if index + 1 == self.parties:
                    if self._action is not None:
                        try:
                            self._action()
                        except BaseException:
                            self._break()
                            raise
                    s.set(0, 1)
                    self._cond.notify_all()
                else:
                    if not self._cond.wait_for(lambda: s.get(0) != 0, timeout):
                        self._break()
                        raise BrokenBarrierError
                    if s.get(0) < 0:
                        raise BrokenBarrierError
                return index
            finally:
                s.set(1, s.get(1) - 1)
                if s.get(1) == 0 and s.get(0) == 1:
                    s.set(0, 0)
                    self._cond.notify_all()

    def reset(self) -> None:
        with self._cond:
            if self._state.get(1) > 0:
                self._break()
                self._cond.wait_for(lambda: self._state.get(1) == 0)
            self._state.set(0, 0)

    def abort(self) -> None:
        with self._cond:
            self._break()


# Queues

_HEAD = 48      # read from, write to, how many, how many not done, closed


class Queue(_Inherited):
    def __init__(self, maxsize: int = 0):
        self._maxsize = maxsize
        self._file: Any = tempfile.TemporaryFile()
        self._fd = self._file.fileno()
        self._some = _Tokens(0)         # a token while there is an item
        self._room = _Tokens(1)         # and one while there is room
        self._idle = _Tokens(1)         # and one while all tasks are done
        self._closed = False
        self._write_head(_HEAD, _HEAD, 0, 0)

    def _write_head(self, a: int, b: int, n: int, undone: int) -> None:
        os.pwrite(self._fd, struct.pack("<4q", a, b, n, undone), 0)

    def _head(self) -> Any:
        return struct.unpack("<4q", os.pread(self._fd, 32, 0))

    def _lock(self) -> None:
        fcntl.lockf(self._fd, fcntl.LOCK_EX)

    def _unlock(self) -> None:
        fcntl.lockf(self._fd, fcntl.LOCK_UN)

    def put(self, obj: Any, block: Any = True, timeout: Any = None) -> None:
        self._put(pickle.dumps(obj), block, timeout)

    def _put(self, data: Any, block: Any = True, timeout: Any = None) -> None:
        if self._closed:
            raise ValueError("Queue %r is closed" % self)
        end = _end(timeout if block else 0)
        while True:
            self._lock()
            try:
                a, b, n, undone = self._head()
                if self._maxsize <= 0 or n < self._maxsize:
                    data = struct.pack("<q", len(data)) + data
                    at = 0
                    while at < len(data):
                        at += os.pwrite(self._fd, data[at:at + 1048576], b + at)
                    self._write_head(a, b + len(data), n + 1, undone + 1)
                    if n == 0:
                        self._some.give()
                    if n + 1 == self._maxsize:
                        self._room.take(0)
                    if undone == 0:
                        self._idle.take(0)
                    return
            finally:
                self._unlock()
            left = _left(end)
            if left is not None and left <= 0:
                raise Full
            _readable(self._room.r, left)

    def _read(self, n: int, at: int) -> Any:
        out: Any = bytearray()
        while len(out) < n:
            part = os.pread(self._fd, min(n - len(out), 1048576), at + len(out))
            if not part:
                raise EOFError
            out += part
        return bytes(out)

    def get(self, block: Any = True, timeout: Any = None) -> Any:
        return pickle.loads(self._get(block, timeout))

    def _get(self, block: Any = True, timeout: Any = None) -> Any:
        if self._closed:
            raise ValueError("Queue %r is closed" % self)
        end = _end(timeout if block else 0)
        while True:
            self._lock()
            try:
                a, b, n, undone = self._head()
                if n > 0:
                    size = struct.unpack("<q", self._read(8, a))[0]
                    data = self._read(size, a + 8)
                    a += 8 + size
                    if n == 1:
                        self._some.take(0)
                        if b > 1048576:
                            os.ftruncate(self._fd, _HEAD)
                        a = b = _HEAD
                    elif a > 67108864 and b - a < a - _HEAD:
                        a, b = self._forward(a, b)
                    self._write_head(a, b, n - 1, undone)
                    if n == self._maxsize:
                        self._room.give()
                    return data
            finally:
                self._unlock()
            left = _left(end)
            if left is not None and left <= 0:
                raise Empty
            _readable(self._some.r, left)

    def _forward(self, a: int, b: int) -> Any:
        """what is left goes to the front of the file"""
        to = _HEAD
        while a < b:
            part = os.pread(self._fd, min(b - a, 1048576), a)
            os.pwrite(self._fd, part, to)
            a += len(part)
            to += len(part)
        os.ftruncate(self._fd, to)
        return _HEAD, to

    def get_nowait(self) -> Any:
        return self.get(False)

    def put_nowait(self, obj: Any) -> None:
        self.put(obj, False)

    def qsize(self) -> int:
        return self._head()[2]

    def empty(self) -> bool:
        return self.qsize() == 0

    def full(self) -> bool:
        return self._maxsize > 0 and self.qsize() >= self._maxsize

    def fileno(self) -> int:
        return self._some.r

    def close(self) -> None:
        self._closed = True

    def join_thread(self) -> None:
        pass

    def cancel_join_thread(self) -> None:
        pass


class JoinableQueue(Queue):
    def task_done(self) -> None:
        self._lock()
        try:
            a, b, n, undone = self._head()
            if undone <= 0:
                raise ValueError("task_done() called too many times")
            self._write_head(a, b, n, undone - 1)
            if undone == 1:
                self._idle.give()
        finally:
            self._unlock()

    def join(self) -> None:
        _readable(self._idle.r, None)


class SimpleQueue(Queue):
    def __init__(self) -> None:
        super().__init__(0)


# Pipes

class Connection(_Inherited):
    def __init__(self, r: int, w: int):
        self._r = r
        self._w = w

    @property
    def closed(self) -> bool:
        return self._r < 0 and self._w < 0

    @property
    def readable(self) -> bool:
        return self._r >= 0

    @property
    def writable(self) -> bool:
        return self._w >= 0

    def fileno(self) -> int:
        self._open()
        return self._r if self._r >= 0 else self._w

    def close(self) -> None:
        if self._r >= 0:
            os.close(self._r)
        if self._w >= 0:
            os.close(self._w)
        self._r = -1
        self._w = -1

    def _open(self) -> None:
        if self.closed:
            raise OSError("handle is closed")

    def _may(self, fd: int, what: str) -> None:
        self._open()
        if fd < 0:
            raise OSError("connection is " + what)

    def send(self, obj: Any) -> None:
        self._may(self._w, "read-only")
        self.send_bytes(pickle.dumps(obj))

    def recv(self) -> Any:
        self._may(self._r, "write-only")
        return pickle.loads(self.recv_bytes())

    def send_bytes(self, buf: Any, offset: int = 0, size: Any = None) -> None:
        self._may(self._w, "read-only")
        if offset < 0:
            raise ValueError("offset is negative")
        if offset > len(buf):
            raise ValueError("buffer length < offset")
        if size is None:
            size = len(buf) - offset
        elif size < 0:
            raise ValueError("size is negative")
        elif offset + size > len(buf):
            raise ValueError("buffer length < offset + size")
        data = struct.pack("!i", size) + bytes(buf[offset:offset + size])
        at = 0
        while at < len(data):
            at += os.write(self._w, data[at:at + 65536])

    def _exactly(self, n: int) -> Any:
        out: Any = bytearray()
        while len(out) < n:
            part = os.read(self._r, min(n - len(out), 65536))
            if not part:
                if len(out) == 0:
                    raise EOFError
                raise OSError("got end of file during message")
            out += part
        return bytes(out)

    def recv_bytes(self, maxlength: Any = None) -> Any:
        self._may(self._r, "write-only")
        if maxlength is not None and maxlength < 0:
            raise ValueError("negative maxlength")
        n = struct.unpack("!i", self._exactly(4))[0]
        if maxlength is not None and n > maxlength:
            self.close()
            raise OSError("bad message length")
        return self._exactly(n) if n > 0 else b""

    def recv_bytes_into(self, buf: Any, offset: int = 0) -> int:
        if offset < 0:
            raise ValueError("negative offset")
        if offset > len(buf):
            raise ValueError("offset too large")
        data = self.recv_bytes()
        if len(buf) < offset + len(data):
            raise BufferTooShort(data)
        buf[offset:offset + len(data)] = data
        return len(data)

    def poll(self, timeout: Any = 0.0) -> bool:
        self._may(self._r, "write-only")
        p: Any = select.poll()
        p.register(self._r, select.POLLIN)
        return len(p.poll(None if timeout is None else int(max(0.0, timeout) * 1000 + 0.999))) > 0

    def __enter__(self) -> Any:
        return self

    def __exit__(self, a: Any, b: Any, c: Any) -> None:
        self.close()


def Pipe(duplex: Any = True) -> Any:
    r1, w1 = os.pipe()
    if not duplex:
        return Connection(r1, -1), Connection(-1, w1)
    r2, w2 = os.pipe()
    return Connection(r1, w2), Connection(r2, w1)


def _wait(object_list: Any, timeout: Any = None) -> Any:
    """those that can be read, or processes that have ended"""
    p: Any = select.poll()
    by: Any = {}
    for o in object_list:
        fd = o if isinstance(o, int) else o.fileno()
        by[fd] = o
        p.register(fd, select.POLLIN)
    if timeout is None:
        got = p.poll()
    else:
        got = p.poll(int(max(0.0, timeout) * 1000 + 0.999))
    ready = [fd for fd, ev in got]
    return [by[fd] for fd in by if fd in ready]


# Processes

class _MainProcess:
    def __init__(self) -> None:
        self.name = "MainProcess"
        self.daemon = False
        self.authkey = os.urandom(32)
        self._identity: Any = ()

    @property
    def pid(self) -> int:
        return os.getpid()

    @property
    def ident(self) -> int:
        return os.getpid()

    @property
    def exitcode(self) -> Any:
        return None

    def is_alive(self) -> bool:
        return True

    def __repr__(self) -> str:
        return "<_MainProcess name='MainProcess' parent=None started>"


_now: Any = [_MainProcess(), None]      # this process, and the one it came from
_children: Any = []
_numbers: Any = [0]


class Process:
    def __init__(self, group: Any = None, target: Any = None, name: Any = None, args: Any = (),
                 kwargs: Any = None, *, daemon: Any = None):
        if group is not None:
            raise AssertionError("group argument must be None for now")
        _numbers[0] += 1
        self._identity: Any = _now[0]._identity + (_numbers[0],)
        self._target: Any = target
        self._args: Any = tuple(args)
        self._kwargs: Any = dict(kwargs) if kwargs is not None else {}
        self._name: Any = name if name else type(self).__name__ + "-" + ":".join([str(i) for i in self._identity])
        self._daemon = bool(_now[0].daemon) if daemon is None else bool(daemon)
        self._pid: Any = None
        self._code: Any = None
        self._ends = -1
        self._closed = False
        self._parent = os.getpid()
        self.authkey: Any = _now[0].authkey

    def run(self) -> None:
        if self._target is not None:
            self._target(*self._args, **self._kwargs)

    def _open(self) -> None:
        if self._closed:
            raise ValueError("process object is closed")

    @property
    def name(self) -> Any:
        return self._name

    @name.setter
    def name(self, v: Any) -> None:
        self._name = v

    @property
    def daemon(self) -> Any:
        return self._daemon

    @daemon.setter
    def daemon(self, v: Any) -> None:
        if self._pid is not None:
            raise AssertionError("process has already started")
        self._daemon = bool(v)

    @property
    def pid(self) -> Any:
        self._open()
        return self._pid if self._pid is None or self._pid > 0 else os.getpid()

    @property
    def ident(self) -> Any:
        return self.pid

    @property
    def sentinel(self) -> int:
        self._open()
        if self._ends < 0:
            raise ValueError("process not started")
        return self._ends

    def start(self) -> None:
        self._open()
        if self._pid is not None:
            raise AssertionError("cannot start a process twice")
        if self._parent != os.getpid():
            raise AssertionError("can only start a process object created by current process")
        if _now[0].daemon:
            raise AssertionError("daemonic processes are not allowed to have children")
        _reap()
        sys.stdout.flush()
        sys.stderr.flush()
        r, w = os.pipe()
        pid = os.fork()
        if pid == 0:
            os.close(r)
            self._child()
        os.close(w)
        self._pid = pid
        self._ends = r
        _children.append(self)

    def _child(self) -> None:
        code = 0
        self._pid = 0
        _now[1] = _now[0]
        _now[0] = self
        _children.clear()
        _numbers[0] = 0
        try:
            self.run()
            code = _finish()
        except SystemExit as e:
            if e.code is None:
                code = 0
            elif isinstance(e.code, int):
                code = e.code & 255
            else:
                sys.stderr.write(str(e.code) + "\n")
                code = 1
        except BaseException:
            code = 1
            sys.stderr.write("Process %s:\n" % self._name)
            traceback.print_exc()
        try:
            sys.stdout.flush()
            sys.stderr.flush()
        except Exception:
            pass
        os._exit(code)

    def _poll(self, flag: int) -> Any:
        if self._code is None and self._pid is not None:
            if self._parent != os.getpid():
                raise AssertionError("can only test a child process")
            try:
                pid, st = os.waitpid(self._pid, flag)
            except ChildProcessError:
                return None
            if pid == self._pid:
                self._code = os.waitstatus_to_exitcode(st)
                if self in _children:
                    _children.remove(self)
        return self._code

    @property
    def exitcode(self) -> Any:
        self._open()
        if self._pid is None or self._pid == 0:
            return None
        return self._poll(os.WNOHANG)

    def is_alive(self) -> bool:
        self._open()
        if self is _now[0]:
            return True
        if self._pid is None:
            return False
        return self._poll(os.WNOHANG) is None

    def join(self, timeout: Any = None) -> None:
        self._open()
        if self._parent != os.getpid():
            raise AssertionError("can only join a child process")
        if self._pid is None:
            raise AssertionError("can only join a started process")
        if self._code is not None:
            return
        if timeout is None or _readable(self._ends, max(0.0, timeout)):
            self._poll(0)

    def _signal(self, n: int) -> None:
        self._open()
        if self._pid is None:
            raise AttributeError("'NoneType' object has no attribute 'terminate'")
        if self._poll(os.WNOHANG) is None:
            try:
                os.kill(self._pid, n)
            except ProcessLookupError:
                pass

    def terminate(self) -> None:
        self._signal(signal.SIGTERM)

    def kill(self) -> None:
        self._signal(signal.SIGKILL)

    def interrupt(self) -> None:
        self._signal(signal.SIGINT)

    def close(self) -> None:
        if self._pid is not None and not self._closed:
            if self._poll(os.WNOHANG) is None:
                raise ValueError("Cannot close a process while it is still running. "
                                 "You should first call join() or terminate().")
            os.close(self._ends)
            self._ends = -1
        self._closed = True

    def __repr__(self) -> str:
        if self is _now[0]:
            how = "started"
        elif self._closed:
            how = "closed"
        elif self._pid is None:
            how = "initial"
        else:
            code = self.exitcode
            how = "started"
            if code is not None:
                how = "stopped"
        s = "<%s name='%s'" % (type(self).__name__, self._name)
        if self._pid is not None and self._pid > 0:
            s += " pid=%d" % self._pid
        s += " parent=%d %s" % (self._parent, how)
        if self._code is not None:
            c = self._code
            if c < 0:
                s += " exitcode=-" + signal.Signals(-c).name
            else:
                s += " exitcode=%d" % c
        if self._daemon:
            s += " daemon"
        return s + ">"


def _reap() -> None:
    for p in list(_children):
        p._poll(os.WNOHANG)


def _finish() -> int:
    """at the end of a process: daemons are stopped, the others waited for"""
    for p in list(_children):
        if p._daemon:
            p.terminate()
    for p in list(_children):
        p.join()
    return 0


def _at_exit() -> None:
    if isinstance(_now[0], _MainProcess):
        _finish()


atexit.register(_at_exit)


def current_process() -> Any:
    return _now[0]


def parent_process() -> Any:
    return _now[1]


def active_children() -> Any:
    _reap()
    return list(_children)


def cpu_count() -> int:
    n = os.cpu_count()
    if n is None:
        raise NotImplementedError("cannot determine number of cpus")
    return n


def freeze_support() -> None:
    pass


# Values in shared memory

_CODES = "cbBhHiIlLqQfdu"


class _RawArray(_Inherited):
    def __init__(self, typecode: Any, init: Any):
        if not isinstance(typecode, str) or len(typecode) != 1 or typecode not in _CODES:
            raise TypeError("this type has no storage")
        self._code: Any = typecode
        self._size = struct.calcsize(typecode if typecode != "u" else "i")
        values: Any = None
        if isinstance(init, int):
            self._n = init
        else:
            values = [init[i:i + 1] for i in range(len(init))] if isinstance(init, bytes) else list(init)
            self._n = len(values)
        self._m: Any = mmap.mmap(-1, max(1, self._n * self._size))
        if values is not None:
            for i in range(self._n):
                self._set(i, values[i])

    def _get(self, i: int) -> Any:
        if self._code == "u":
            return chr(struct.unpack_from("i", self._m, i * self._size)[0])
        return struct.unpack_from(self._code, self._m, i * self._size)[0]

    def _set(self, i: int, v: Any) -> None:
        if self._code == "u":
            struct.pack_into("i", self._m, i * self._size, ord(v))
        elif self._code in "fdc":
            struct.pack_into(self._code, self._m, i * self._size, v)
        else:
            if not isinstance(v, int):
                raise TypeError("'%s' object cannot be interpreted as an integer" % type(v).__name__)
            # as in C, what does not fit is cut off
            bits = 8 * self._size
            v = v & ((1 << bits) - 1)
            if self._code in "bhilq" and v >> (bits - 1):
                v -= 1 << bits
            struct.pack_into(self._code, self._m, i * self._size, v)

    def __len__(self) -> int:
        return self._n

    def _at(self, i: int) -> int:
        if i < 0:
            i += self._n
        if i < 0 or i >= self._n:
            raise IndexError("invalid index")
        return i

    def __getitem__(self, i: Any) -> Any:
        if isinstance(i, slice):
            got = [self._get(k) for k in range(*i.indices(self._n))]
            if self._code == "c":
                return b"".join(got)
            if self._code == "u":
                return "".join(got)
            return got
        return self._get(self._at(i))

    def __setitem__(self, i: Any, v: Any) -> None:
        if isinstance(i, slice):
            at = list(range(*i.indices(self._n)))
            new: Any = [v[k:k + 1] for k in range(len(v))] if isinstance(v, bytes) else list(v)
            if len(at) != len(new):
                raise ValueError("Can only assign sequence of same size")
            for k in range(len(at)):
                self._set(at[k], new[k])
        else:
            self._set(self._at(i), v)

    def __iter__(self) -> Any:
        return iter([self._get(k) for k in range(self._n)])

    @property
    def raw(self) -> Any:
        return bytes(self._m[:self._n * self._size])

    @raw.setter
    def raw(self, v: Any) -> None:
        self._m[0:len(v)] = v

    @property
    def value(self) -> Any:
        if self._code != "c":
            raise AttributeError("value")
        return self.raw.split(b"\0")[0]

    @value.setter
    def value(self, v: Any) -> None:
        v = v[:self._n]
        self._m[0:len(v)] = v
        if len(v) < self._n:
            self._m[len(v)] = 0


class _RawValue(_Inherited):
    def __init__(self, typecode: Any, *args: Any):
        self._a = _RawArray(typecode, 1)
        if len(args) > 0:
            self._a._set(0, args[0])

    @property
    def value(self) -> Any:
        return self._a._get(0)

    @value.setter
    def value(self, v: Any) -> None:
        self._a._set(0, v)


class _Locked:
    """the lock of a Value or an Array"""

    def _own_lock(self, lock: Any) -> None:
        self._lock: Any = RLock() if lock is None or lock is True else lock

    def get_lock(self) -> Any:
        return self._lock

    def acquire(self, block: Any = True, timeout: Any = None) -> bool:
        return self._lock.acquire(block, timeout)

    def release(self) -> None:
        self._lock.release()

    def __enter__(self) -> Any:
        return self._lock.acquire()

    def __exit__(self, a: Any, b: Any, c: Any) -> None:
        self._lock.release()


class _Value(_Locked):
    def __init__(self, raw: Any, lock: Any):
        self._own_lock(lock)
        self._raw: Any = raw

    def get_obj(self) -> Any:
        return self._raw

    @property
    def value(self) -> Any:
        self._lock.acquire()
        try:
            return self._raw.value
        finally:
            self._lock.release()

    @value.setter
    def value(self, v: Any) -> None:
        self._lock.acquire()
        try:
            self._raw.value = v
        finally:
            self._lock.release()

    def __reduce__(self) -> Any:
        raise RuntimeError("Synchronized objects should only be shared between processes through inheritance")


class _Array(_Value):
    def __len__(self) -> int:
        return len(self._raw)

    def __getitem__(self, i: Any) -> Any:
        self._lock.acquire()
        try:
            return self._raw[i]
        finally:
            self._lock.release()

    def __setitem__(self, i: Any, v: Any) -> None:
        self._lock.acquire()
        try:
            self._raw[i] = v
        finally:
            self._lock.release()

    def __iter__(self) -> Any:
        self._lock.acquire()
        try:
            return iter(self._raw[:]) if self._raw._code not in "cu" else iter(self._raw)
        finally:
            self._lock.release()

    @property
    def raw(self) -> Any:
        self._lock.acquire()
        try:
            return self._raw.raw
        finally:
            self._lock.release()

    @raw.setter
    def raw(self, v: Any) -> None:
        self._lock.acquire()
        try:
            self._raw.raw = v
        finally:
            self._lock.release()


def RawValue(typecode_or_type: Any, *args: Any) -> Any:
    return _RawValue(typecode_or_type, *args)


def RawArray(typecode_or_type: Any, size_or_initializer: Any) -> Any:
    return _RawArray(typecode_or_type, size_or_initializer)


def Value(typecode_or_type: Any, *args: Any, lock: Any = True) -> Any:
    raw = _RawValue(typecode_or_type, *args)
    return raw if lock is False else _Value(raw, lock)


def Array(typecode_or_type: Any, size_or_initializer: Any, *, lock: Any = True) -> Any:
    raw = _RawArray(typecode_or_type, size_or_initializer)
    return raw if lock is False else _Array(raw, lock)


# Pools

class RemoteTraceback(Exception):
    def __init__(self, tb: Any):
        super().__init__(tb)
        self.tb: Any = tb

    def __str__(self) -> str:
        return self.tb


def _answer(f: Any, args: Any, kw: Any) -> Any:
    """what goes back: whether it worked, the result, the traceback"""
    try:
        return pickle.dumps((True, f(*args, **kw), ""))
    except Exception as e:
        text = '\n"""\n' + traceback.format_exc() + '"""'
        try:
            return pickle.dumps((False, e, text))
        except Exception:
            return pickle.dumps((False, RuntimeError(repr(e)), text))


def _pool_worker(tasks: Any, results: Any, initializer: Any, initargs: Any, most: Any) -> None:
    signal.signal(signal.SIGINT, signal.SIG_IGN)
    if initializer is not None:
        initializer(*initargs)
    done = 0
    while most is None or done < most:
        data = tasks._get()
        n, body = struct.unpack("<q", data[:8])[0], data[8:]
        if n < 0:
            break
        try:
            many, f, args, kw = pickle.loads(body)
            if isinstance(f, int):
                f = _shared_object(f)
        except Exception as e:
            out = pickle.dumps((False, e, ""))
        else:
            out = _answer(_each, (f, args, many), {}) if many else _answer(f, args, kw)
        results._put(struct.pack("<q", n) + out)
        done += 1


def _callee(f: Any) -> Any:
    """the function as a pickle can hold it: one without a name (a lambda, one
    of the library's) goes by a number that the forked workers know"""
    try:
        pickle.dumps(f)
        return f
    except pickle.PicklingError:
        for n in _shared:
            if _shared[n] is f or _shared[n] == f:
                return n
        return _share(f)


def _each(f: Any, items: Any, many: int) -> Any:
    if many == 2:
        return [f(*a) for a in items]
    return [f(a) for a in items]


class AsyncResult:
    def __init__(self, pool: Any, chunks: int, whole: bool, callback: Any, error_callback: Any):
        self._pool: Any = pool
        self._parts: Any = [None] * chunks
        self._open = chunks
        self._whole = whole           # a map: a list of lists
        self._error: Any = None
        self._callback: Any = callback
        self._error_callback: Any = error_callback
        self._value: Any = [] if whole else None

    def _part(self, i: int, ok: Any, value: Any) -> None:
        if ok:
            self._parts[i] = value
        elif self._error is None:
            self._error = value
        self._open -= 1
        if self._open == 0:
            if self._error is not None:
                if self._error_callback is not None:
                    self._error_callback(self._error)
                return
            if self._whole:
                out: Any = []
                for p in self._parts:
                    out.extend(p)
                self._value = out
            else:
                self._value = self._parts[0]
            if self._callback is not None:
                self._callback(self._value)

    def ready(self) -> bool:
        self._pool._pump(0)
        return self._open == 0

    def successful(self) -> bool:
        if not self.ready():
            raise ValueError("%r not ready" % self)
        return self._error is None

    def wait(self, timeout: Any = None) -> None:
        end = _end(timeout)
        while self._open > 0:
            left = _left(end)
            self._pool._pump(left)
            if left is not None and left <= 0:
                return

    def get(self, timeout: Any = None) -> Any:
        self.wait(timeout)
        if self._open > 0:
            raise TimeoutError
        if self._error is not None:
            raise self._error
        return self._value


class _Results:
    """what imap answers"""

    def __init__(self, pool: Any, n: int, ordered: bool):
        self._pool: Any = pool
        self._n = n                   # chunks still to come
        self._ordered = ordered
        self._next = 0
        self._held: Any = {}
        self._items: Any = collections.deque()

    def _part(self, i: int, ok: Any, value: Any) -> None:
        if self._ordered:
            self._held[i] = (ok, value)
            while self._next in self._held:
                a, v = self._held.pop(self._next)
                self._next += 1
                self._add(a, v)
        else:
            self._add(ok, value)

    def _add(self, ok: Any, value: Any) -> None:
        self._n -= 1
        if ok:
            for v in value:
                self._items.append((True, v))
        else:
            self._items.append((False, value))

    def __iter__(self) -> Any:
        return self

    def __next__(self) -> Any:
        return self.next()

    def next(self, timeout: Any = None) -> Any:
        end = _end(timeout)
        while len(self._items) == 0:
            if self._n == 0:
                raise StopIteration
            left = _left(end)
            self._pool._pump(left)
            if len(self._items) == 0 and left is not None and left <= 0:
                raise TimeoutError
        ok, v = self._items.popleft()
        if not ok:
            raise v
        return v


class Pool:
    def __init__(self, processes: Any = None, initializer: Any = None, initargs: Any = (),
                 maxtasksperchild: Any = None, context: Any = None):
        if processes is None:
            processes = os.cpu_count() or 1
        if processes < 1:
            raise ValueError("Number of processes must be at least 1")
        if maxtasksperchild is not None:
            if not isinstance(maxtasksperchild, int) or maxtasksperchild <= 0:
                raise ValueError("maxtasksperchild must be a positive int or None")
        if initializer is not None and not callable(initializer):
            raise TypeError("initializer must be a callable")
        self._size = processes
        self._initializer: Any = initializer
        self._initargs: Any = initargs
        self._most: Any = maxtasksperchild
        self._workers: Any = []
        self._old: Any = []                # they finish what they were given
        self._waiting: Any = {}            # task number: (result, part)
        self._number = 0
        self._state = "RUN"
        self._tasks = Queue()
        self._results = Queue()
        self._knows: Any = (0, 0)
        self._fill()

    def _fill(self) -> None:
        self._knows = (pickle._news[0], _count[0])
        while len(self._workers) < self._size:
            p = Process(target=_pool_worker, daemon=True,
                        args=(self._tasks, self._results, self._initializer, self._initargs, self._most))
            p._name = p._name.replace("Process-", "ForkPoolWorker-")
            p.start()
            self._workers.append(p)

    def _renew(self) -> None:
        """the workers were forked before something that the next task names"""
        for p in self._workers:
            self._tasks._put(struct.pack("<q", -1))
        self._old.extend(self._workers)
        self._workers = []
        self._tasks = Queue()
        self._fill()

    def _running(self) -> None:
        if self._state != "RUN":
            raise ValueError("Pool not running")

    def _submit(self, result: Any, bodies: Any) -> None:
        if (pickle._news[0], _count[0]) != self._knows:
            self._renew()
        for i in range(len(bodies)):
            self._number += 1
            self._waiting[self._number] = (result, i)
            self._tasks._put(struct.pack("<q", self._number) + bodies[i])

    def _pump(self, timeout: Any) -> None:
        """take in what is ready; wait `timeout` for the first of it"""
        end = _end(timeout)
        while True:
            some = False
            while True:
                try:
                    data = self._results._get(False)
                except Empty:
                    break
                some = True
                n = struct.unpack("<q", data[:8])[0]
                ok, value, text = pickle.loads(data[8:])
                if not ok and text:
                    value.__cause__ = RemoteTraceback(text)
                if n in self._waiting:
                    result, i = self._waiting.pop(n)
                    result._part(i, ok, value)
            if some or self._state == "TERMINATE":
                return
            left = _left(end)
            if left is not None and left <= 0:
                return
            self._replace()
            watch: Any = [self._results._some.r]
            for p in self._workers:
                watch.append(p.sentinel)
            _wait(watch, left)

    def _replace(self) -> None:
        """a worker that ended (maxtasksperchild, a crash) gets a successor"""
        gone = [p for p in self._workers if not p.is_alive()]
        if gone:
            self._workers = [p for p in self._workers if p not in gone]
            if self._state == "RUN" or len(self._waiting) > 0:
                self._fill()

    def _chunks(self, func: Any, iterable: Any, chunksize: Any, many: int) -> Any:
        items = list(iterable)
        func = _callee(func)
        if chunksize is None:
            chunksize, extra = divmod(len(items), self._size * 4)
            if extra:
                chunksize += 1
        if len(items) == 0:
            return []
        out: Any = []
        for i in range(0, len(items), chunksize):
            out.append(pickle.dumps((many, func, items[i:i + chunksize], None)))
        return out

    def _map(self, func: Any, iterable: Any, chunksize: Any, many: int, callback: Any, error_callback: Any) -> Any:
        self._running()
        try:
            bodies = self._chunks(func, iterable, chunksize, many)
        except (pickle.PicklingError, AttributeError, TypeError) as e:
            r = AsyncResult(self, 1, True, callback, error_callback)
            r._part(0, False, e)
            return r
        r = AsyncResult(self, len(bodies), True, callback, error_callback)
        if len(bodies) == 0 and callback is not None:
            callback([])
        self._submit(r, bodies)
        return r

    def map(self, func: Any, iterable: Any, chunksize: Any = None) -> Any:
        return self._map(func, iterable, chunksize, 1, None, None).get()

    def map_async(self, func: Any, iterable: Any, chunksize: Any = None, callback: Any = None,
                  error_callback: Any = None) -> Any:
        return self._map(func, iterable, chunksize, 1, callback, error_callback)

    def starmap(self, func: Any, iterable: Any, chunksize: Any = None) -> Any:
        return self._map(func, iterable, chunksize, 2, None, None).get()

    def starmap_async(self, func: Any, iterable: Any, chunksize: Any = None, callback: Any = None,
                      error_callback: Any = None) -> Any:
        return self._map(func, iterable, chunksize, 2, callback, error_callback)

    def apply(self, func: Any, args: Any = (), kwds: Any = {}) -> Any:
        return self.apply_async(func, args, kwds).get()

    def apply_async(self, func: Any, args: Any = (), kwds: Any = {}, callback: Any = None,
                    error_callback: Any = None) -> Any:
        self._running()
        r = AsyncResult(self, 1, False, callback, error_callback)
        try:
            body = pickle.dumps((0, _callee(func), tuple(args), dict(kwds)))
        except (pickle.PicklingError, AttributeError, TypeError) as e:
            r._part(0, False, e)
            return r
        self._submit(r, [body])
        return r

    def _imap(self, func: Any, iterable: Any, chunksize: int, ordered: bool) -> Any:
        self._running()
        if chunksize < 1:
            raise ValueError("Chunksize must be 1+, not %d" % chunksize)
        bodies = self._chunks(func, iterable, chunksize, 1)
        r = _Results(self, len(bodies), ordered)
        self._submit(r, bodies)
        return r

    def imap(self, func: Any, iterable: Any, chunksize: int = 1) -> Any:
        return self._imap(func, iterable, chunksize, True)

    def imap_unordered(self, func: Any, iterable: Any, chunksize: int = 1) -> Any:
        return self._imap(func, iterable, chunksize, False)

    def close(self) -> None:
        if self._state == "RUN":
            self._state = "CLOSE"

    def terminate(self) -> None:
        self._state = "TERMINATE"
        for p in self._workers + self._old:
            if p.is_alive():
                p.terminate()
        for p in self._workers + self._old:
            p.join()
        self._workers = []
        self._old = []

    def join(self) -> None:
        if self._state == "RUN":
            raise ValueError("Pool is still running")
        while len(self._waiting) > 0 and self._state != "TERMINATE":
            self._pump(None)
        for p in self._workers:
            self._tasks._put(struct.pack("<q", -1))
        for p in self._workers + self._old:
            p.join()
        self._workers = []
        self._old = []

    def __enter__(self) -> Any:
        self._running()
        return self

    def __exit__(self, a: Any, b: Any, c: Any) -> None:
        self.terminate()


# Managers: a process that keeps dicts and lists for the others

def _serve(ask: Any, answer: Any) -> None:
    signal.signal(signal.SIGINT, signal.SIG_IGN)
    things: Any = {}
    n = 0
    while True:
        try:
            i, op, args = ask.recv()
        except EOFError:
            return
        try:
            if op == "new":
                n += 1
                things[n] = args[0]
                out: Any = n
            else:
                out = _apply(things, i, op, args)
            data = pickle.dumps((True, out))
        except Exception as e:
            data = pickle.dumps((False, e))
        answer.send_bytes(data)


def _apply(things: Any, i: int, op: str, args: Any) -> Any:
    o: Any = things[i]
    if op == "value":
        return o
    if op == "store":
        things[i] = args[0]
        return None
    if op == "repr":
        return repr(o)
    if op == "len":
        return len(o)
    if op == "get[]":
        return o[args[0]]
    if op == "set[]":
        o[args[0]] = args[1]
        return None
    if op == "del[]":
        del o[args[0]]
        return None
    if op == "in":
        return args[0] in o
    if op == "clear":
        o.clear()
        return None
    if op == "copy":
        return o.copy()
    if op == "pop":
        return o.pop(*args)
    if isinstance(o, dict):
        if op == "get":
            return o.get(args[0], args[1])
        if op == "keys":
            return list(o.keys())
        if op == "values":
            return list(o.values())
        if op == "items":
            return list(o.items())
        if op == "popitem":
            return o.popitem()
        if op == "setdefault":
            return o.setdefault(args[0], args[1])
        if op == "update":
            o.update(args[0])
            return None
    if isinstance(o, list):
        if op == "append":
            o.append(args[0])
            return None
        if op == "extend":
            o.extend(args[0])
            return None
        if op == "insert":
            o.insert(args[0], args[1])
            return None
        if op == "remove":
            o.remove(args[0])
            return None
        if op == "index":
            return o.index(*args)
        if op == "count":
            return o.count(args[0])
        if op == "reverse":
            o.reverse()
            return None
        if op == "sort":
            o.sort(key=args[0], reverse=args[1])
            return None
        if op == "times":
            things[i] = o * args[0]
            return None
    raise AttributeError(op)


def _proxy(kind: str, manager: int, i: int) -> Any:
    m = _shared_object(manager)
    if kind == "dict":
        return DictProxy(m, i)
    if kind == "list":
        return ListProxy(m, i)
    if kind == "Array":
        return ArrayProxy(m, i)
    if kind == "Value":
        return ValueProxy(m, i)
    return NamespaceProxy(m, i)


pickle._functions["_proxy"] = _proxy


class BaseProxy:
    _typeid = ""

    def __init__(self, manager: Any, i: int):
        self._manager: Any = manager
        self._i = i

    def _call(self, op: str, *args: Any) -> Any:
        return self._manager._ask(self._i, op, args)

    def _getvalue(self) -> Any:
        return self._call("value")

    def __reduce__(self) -> Any:
        return _proxy, (self._typeid, self._manager._number, self._i)

    def __str__(self) -> str:
        return self._call("repr")

    def __repr__(self) -> str:
        return "<%s object, typeid '%s' at %#x>" % (type(self).__name__, self._typeid, id(self))


class _Sized(BaseProxy):
    def __len__(self) -> int:
        return self._call("len")

    def __getitem__(self, k: Any) -> Any:
        return self._call("get[]", k)

    def __setitem__(self, k: Any, v: Any) -> None:
        self._call("set[]", k, v)

    def __delitem__(self, k: Any) -> None:
        self._call("del[]", k)

    def __contains__(self, k: Any) -> bool:
        return self._call("in", k)

    def clear(self) -> None:
        self._call("clear")

    def copy(self) -> Any:
        return self._call("copy")

    def pop(self, *args: Any) -> Any:
        return self._call("pop", *args)


class DictProxy(_Sized):
    _typeid = "dict"

    def __iter__(self) -> Any:
        return iter(self._call("keys"))

    def get(self, k: Any, default: Any = None) -> Any:
        return self._call("get", k, default)

    def keys(self) -> Any:
        return self._call("keys")

    def values(self) -> Any:
        return self._call("values")

    def items(self) -> Any:
        return self._call("items")

    def popitem(self) -> Any:
        return self._call("popitem")

    def setdefault(self, k: Any, default: Any = None) -> Any:
        return self._call("setdefault", k, default)

    def update(self, *args: Any, **kw: Any) -> None:
        new: Any = {}
        for a in args:
            new.update(a)
        for k in kw:
            new[k] = kw[k]
        self._call("update", new)


class ListProxy(_Sized):
    _typeid = "list"

    def __iter__(self) -> Any:
        return iter(self._call("value"))

    def append(self, v: Any) -> None:
        self._call("append", v)

    def extend(self, items: Any) -> None:
        self._call("extend", list(items))

    def insert(self, i: int, v: Any) -> None:
        self._call("insert", i, v)

    def remove(self, v: Any) -> None:
        self._call("remove", v)

    def index(self, *args: Any) -> int:
        return self._call("index", *args)

    def count(self, v: Any) -> int:
        return self._call("count", v)

    def reverse(self) -> None:
        self._call("reverse")

    def sort(self, *, key: Any = None, reverse: Any = False) -> None:
        self._call("sort", key, reverse)

    def __iadd__(self, items: Any) -> Any:
        self._call("extend", list(items))
        return self

    def __imul__(self, n: int) -> Any:
        self._call("times", n)
        return self

    def __add__(self, items: Any) -> Any:
        return self._call("value") + items

    def __mul__(self, n: int) -> Any:
        return self._call("value") * n


class ArrayProxy(_Sized):
    _typeid = "Array"

    def __iter__(self) -> Any:
        return iter(self._call("value"))


class ValueProxy(BaseProxy):
    _typeid = "Value"

    def get(self) -> Any:
        return self._call("value")

    def set(self, v: Any) -> None:
        self._call("store", v)

    @property
    def value(self) -> Any:
        return self._call("value")

    @value.setter
    def value(self, v: Any) -> None:
        self._call("store", v)

    def __str__(self) -> str:
        return "Value(%r)" % (self._call("value"),)


class NamespaceProxy(BaseProxy):
    _typeid = "Namespace"

    def __getattr__(self, name: str) -> Any:
        if name[:1] == "_":
            raise AttributeError(name)
        if not self._call("in", name):
            raise AttributeError("'Namespace' object has no attribute '%s'" % name)
        return self._call("get[]", name)

    def __setattr__(self, name: str, v: Any) -> None:
        if name[:1] == "_":
            object.__setattr__(self, name, v)
        else:
            self._call("set[]", name, v)

    def __delattr__(self, name: str) -> None:
        if not self._call("in", name):
            raise AttributeError("'Namespace' object has no attribute '%s'" % name)
        self._call("del[]", name)

    def __str__(self) -> str:
        d = self._call("value")
        return "Namespace(" + ", ".join(["%s=%r" % (k, d[k]) for k in sorted(d)]) + ")"


class SyncManager:
    """what Manager() answers. Its locks and queues are the plain ones, which
    a Pool's workers may be sent"""

    def __init__(self) -> None:
        self._number = _share(self)
        self._lock = Lock()
        r1, w1 = Pipe(False)
        r2, w2 = Pipe(False)
        self._to: Any = w1
        self._from: Any = r2
        self._process: Any = Process(target=_serve, args=(r1, w2), daemon=True)
        self._process._name = self._process._name.replace("Process-", "SyncManager-")
        self._process.start()
        r1.close()
        w2.close()

    def _ask(self, i: int, op: str, args: Any) -> Any:
        data = pickle.dumps((i, op, args))
        lock: Lock = self._lock
        with lock:
            try:
                self._to.send_bytes(data)
                ok, value = self._from.recv()
            except (EOFError, BrokenPipeError):
                raise ConnectionRefusedError(111, "Connection refused")
        if not ok:
            raise value
        return value

    def start(self) -> None:
        pass

    def shutdown(self) -> None:
        if self._process.is_alive():
            self._process.terminate()
            self._process.join()

    def __enter__(self) -> Any:
        return self

    def __exit__(self, a: Any, b: Any, c: Any) -> None:
        self.shutdown()

    def dict(self, *args: Any, **kw: Any) -> Any:
        d: Any = {}
        for a in args:
            d.update(a)
        for k in kw:
            d[k] = kw[k]
        return DictProxy(self, self._ask(0, "new", (d,)))

    def list(self, items: Any = ()) -> Any:
        values: Any = [v for v in items]
        return ListProxy(self, self._ask(0, "new", (values,)))

    def Namespace(self, **kw: Any) -> Any:
        d: Any = {}
        for k in kw:
            d[k] = kw[k]
        return NamespaceProxy(self, self._ask(0, "new", (d,)))

    def Value(self, typecode: Any, value: Any, lock: Any = True) -> Any:
        return ValueProxy(self, self._ask(0, "new", (value,)))

    def Array(self, typecode: Any, sequence: Any, lock: Any = True) -> Any:
        values: Any = [v for v in sequence]
        return ArrayProxy(self, self._ask(0, "new", (values,)))

    def _known(self, o: Any) -> Any:
        o._number = _share(o)
        return o

    def Lock(self) -> Any:
        return self._known(Lock())

    def RLock(self) -> Any:
        return self._known(RLock())

    def Event(self) -> Any:
        return self._known(Event())

    def Condition(self, lock: Any = None) -> Any:
        return self._known(Condition(lock))

    def Semaphore(self, value: int = 1) -> Any:
        return self._known(Semaphore(value))

    def BoundedSemaphore(self, value: int = 1) -> Any:
        return self._known(BoundedSemaphore(value))

    def Barrier(self, parties: int, action: Any = None, timeout: Any = None) -> Any:
        return self._known(Barrier(parties, action, timeout))

    def Queue(self, maxsize: int = 0) -> Any:
        return self._known(Queue(maxsize))

    def JoinableQueue(self, maxsize: int = 0) -> Any:
        return self._known(JoinableQueue(maxsize))

    def Pool(self, processes: Any = None, initializer: Any = None, initargs: Any = (),
             maxtasksperchild: Any = None) -> Any:
        return Pool(processes, initializer, initargs, maxtasksperchild)


def Manager() -> Any:
    return SyncManager()


# Contexts: every one of them forks

_method: Any = [None]


def _check_method(method: Any) -> None:
    if method not in ("fork", "spawn", "forkserver"):
        raise ValueError("cannot find context for %r" % method)


def get_all_start_methods() -> Any:
    return ["fork", "spawn", "forkserver"]


def get_start_method(allow_none: Any = False) -> Any:
    if _method[0] is None:
        if allow_none:
            return None
        _method[0] = "fork"
    return _method[0]


def set_start_method(method: Any, force: Any = False) -> None:
    if _method[0] is not None and not force:
        raise RuntimeError("context has already been set")
    if method is not None:
        _check_method(method)
    _method[0] = method


class _Context:
    def __init__(self, method: Any):
        self._method: Any = method
        self.Process = Process
        self.Queue = Queue
        self.JoinableQueue = JoinableQueue
        self.SimpleQueue = SimpleQueue
        self.Lock = Lock
        self.RLock = RLock
        self.Event = Event
        self.Condition = Condition
        self.Semaphore = Semaphore
        self.BoundedSemaphore = BoundedSemaphore
        self.Barrier = Barrier
        self.TimeoutError = TimeoutError
        self.ProcessError = ProcessError

    def Pool(self, processes: Any = None, initializer: Any = None, initargs: Any = (),
             maxtasksperchild: Any = None) -> Any:
        return Pool(processes, initializer, initargs, maxtasksperchild)

    def Pipe(self, duplex: Any = True) -> Any:
        return Pipe(duplex)

    def Manager(self) -> Any:
        return SyncManager()

    def Value(self, typecode_or_type: Any, *args: Any, lock: Any = True) -> Any:
        return Value(typecode_or_type, *args, lock=lock)

    def Array(self, typecode_or_type: Any, size_or_initializer: Any, *, lock: Any = True) -> Any:
        return Array(typecode_or_type, size_or_initializer, lock=lock)

    def RawValue(self, typecode_or_type: Any, *args: Any) -> Any:
        return RawValue(typecode_or_type, *args)

    def RawArray(self, typecode_or_type: Any, size_or_initializer: Any) -> Any:
        return RawArray(typecode_or_type, size_or_initializer)

    def cpu_count(self) -> int:
        return cpu_count()

    def current_process(self) -> Any:
        return current_process()

    def parent_process(self) -> Any:
        return parent_process()

    def active_children(self) -> Any:
        return active_children()

    def freeze_support(self) -> None:
        pass

    def get_start_method(self, allow_none: Any = False) -> Any:
        return self._method

    def get_context(self, method: Any = None) -> Any:
        return get_context(method)


def get_context(method: Any = None) -> Any:
    if method is None:
        method = get_start_method()
    _check_method(method)
    return _Context(method)
