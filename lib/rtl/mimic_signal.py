# SPDX-License-Identifier: 0BSD
"""signal, on Linux.

A handler runs on the main thread at the next safe point: a turn of a loop, or
a call that waits (time.sleep, input, signal.pause, os.kill)."""
from enum import IntEnum
from typing import Any
import _pxxsig


class Signals(IntEnum):
    SIGHUP = 1
    SIGINT = 2
    SIGQUIT = 3
    SIGILL = 4
    SIGTRAP = 5
    SIGABRT = 6
    SIGBUS = 7
    SIGFPE = 8
    SIGKILL = 9
    SIGUSR1 = 10
    SIGSEGV = 11
    SIGUSR2 = 12
    SIGPIPE = 13
    SIGALRM = 14
    SIGTERM = 15
    SIGSTKFLT = 16
    SIGCHLD = 17
    SIGCONT = 18
    SIGSTOP = 19
    SIGTSTP = 20
    SIGTTIN = 21
    SIGTTOU = 22
    SIGURG = 23
    SIGXCPU = 24
    SIGXFSZ = 25
    SIGVTALRM = 26
    SIGPROF = 27
    SIGWINCH = 28
    SIGIO = 29
    SIGPWR = 30
    SIGSYS = 31
    SIGRTMIN = 34
    SIGRTMAX = 64


class Handlers(IntEnum):
    SIG_DFL = 0
    SIG_IGN = 1


class Sigmasks(IntEnum):
    SIG_BLOCK = 0
    SIG_UNBLOCK = 1
    SIG_SETMASK = 2


SIGHUP: Any = Signals.SIGHUP
SIGINT: Any = Signals.SIGINT
SIGQUIT: Any = Signals.SIGQUIT
SIGILL: Any = Signals.SIGILL
SIGTRAP: Any = Signals.SIGTRAP
SIGABRT: Any = Signals.SIGABRT
SIGBUS: Any = Signals.SIGBUS
SIGFPE: Any = Signals.SIGFPE
SIGKILL: Any = Signals.SIGKILL
SIGUSR1: Any = Signals.SIGUSR1
SIGSEGV: Any = Signals.SIGSEGV
SIGUSR2: Any = Signals.SIGUSR2
SIGPIPE: Any = Signals.SIGPIPE
SIGALRM: Any = Signals.SIGALRM
SIGTERM: Any = Signals.SIGTERM
SIGSTKFLT: Any = Signals.SIGSTKFLT
SIGCHLD: Any = Signals.SIGCHLD
SIGCONT: Any = Signals.SIGCONT
SIGSTOP: Any = Signals.SIGSTOP
SIGTSTP: Any = Signals.SIGTSTP
SIGTTIN: Any = Signals.SIGTTIN
SIGTTOU: Any = Signals.SIGTTOU
SIGURG: Any = Signals.SIGURG
SIGXCPU: Any = Signals.SIGXCPU
SIGXFSZ: Any = Signals.SIGXFSZ
SIGVTALRM: Any = Signals.SIGVTALRM
SIGPROF: Any = Signals.SIGPROF
SIGWINCH: Any = Signals.SIGWINCH
SIGIO: Any = Signals.SIGIO
SIGPWR: Any = Signals.SIGPWR
SIGSYS: Any = Signals.SIGSYS
SIGRTMIN: Any = Signals.SIGRTMIN
SIGRTMAX: Any = Signals.SIGRTMAX
SIGCLD: Any = Signals.SIGCHLD
SIGPOLL: Any = Signals.SIGIO
SIG_DFL: Any = Handlers.SIG_DFL
SIG_IGN: Any = Handlers.SIG_IGN
SIG_BLOCK: Any = Sigmasks.SIG_BLOCK
SIG_UNBLOCK: Any = Sigmasks.SIG_UNBLOCK
SIG_SETMASK: Any = Sigmasks.SIG_SETMASK
NSIG = 65
ITIMER_REAL = 0
ITIMER_VIRTUAL = 1
ITIMER_PROF = 2

_TEXTS = ["Hangup", "Interrupt", "Quit", "Illegal instruction", "Trace/breakpoint trap",
          "Aborted", "Bus error", "Floating point exception", "Killed", "User defined signal 1",
          "Segmentation fault", "User defined signal 2", "Broken pipe", "Alarm clock",
          "Terminated", "Stack fault", "Child exited", "Continued", "Stopped (signal)",
          "Stopped", "Stopped (tty input)", "Stopped (tty output)", "Urgent I/O condition",
          "CPU time limit exceeded", "File size limit exceeded", "Virtual timer expired",
          "Profiling timer expired", "Window changed", "I/O possible", "Power failure",
          "Bad system call"]


class ItimerError(OSError):
    pass


def default_int_handler(signalnum: Any, frame: Any) -> Any:
    raise KeyboardInterrupt


_handlers: Any = {}


def _start() -> None:
    for n in range(1, 65):
        _handlers[n] = SIG_IGN if _pxxsig.sg_kind(n) == 1 else SIG_DFL
    if _handlers[2] is SIG_DFL:
        _handlers[2] = default_int_handler
        _pxxsig.sg_set(2, 2, default_int_handler)


_start()


def _number(signalnum: Any) -> int:
    n = int(signalnum)
    if n < 1 or n > 64:
        raise ValueError("signal number out of range")
    return n


def _signal(n: int) -> Any:
    if n < 32 or n == 34 or n == 64:
        return Signals(n)
    return n


def _bits(sigset: Any) -> int:
    bits = 0
    for s in sigset:
        n = int(s)
        if n < 1 or n > 64:
            raise ValueError("signal number %d out of range [1; 64]" % n)
        bits |= 1 << (n - 1)
    return bits if bits < 1 << 63 else bits - (1 << 64)


def _set(bits: int) -> Any:
    return {_signal(n) for n in range(1, 65) if bits >> (n - 1) & 1}


def signal(signalnum: Any, handler: Any) -> Any:
    n = int(signalnum)
    kind = 2
    if isinstance(handler, int) or isinstance(handler, Handlers):
        kind = int(handler)
    if kind not in (0, 1, 2) or (kind == 2 and not callable(handler)):
        raise TypeError("signal handler must be signal.SIG_IGN, signal.SIG_DFL, or a callable object")
    n = _number(signalnum)
    old = _handlers[n]
    _pxxsig.sg_set(n, kind, handler if kind == 2 else None)
    _handlers[n] = handler if kind == 2 else Handlers(kind)
    return old


def getsignal(signalnum: Any) -> Any:
    return _handlers[_number(signalnum)]


def raise_signal(signalnum: Any) -> None:
    _pxxsig.sg_send(0, 0, int(signalnum))


def pthread_kill(thread_id: Any, signalnum: Any) -> None:
    _pxxsig.sg_send(1, thread_id, int(signalnum))


def pidfd_send_signal(pidfd: Any, sig: Any, siginfo: Any = None, flags: Any = 0) -> None:
    _pxxsig.sg_send(2, pidfd, int(sig))


def pause() -> None:
    _pxxsig.sg_pause()


def alarm(seconds: Any) -> int:
    left = _pxxsig.sg_timer(0, float(seconds), 0.0)[0]
    whole = int(left)
    if left > whole and (whole == 0 or left - whole >= 0.5):
        whole += 1
    return whole


def setitimer(which: Any, seconds: Any, interval: Any = 0.0) -> tuple:
    try:
        if seconds < 0 or interval < 0:
            raise ItimerError(22, "Invalid argument")
        old = _pxxsig.sg_timer(which, float(seconds), float(interval))
    except OSError as e:
        raise ItimerError(e.errno, e.strerror) from None
    return old[0], old[1]


def getitimer(which: Any) -> tuple:
    try:
        old = _pxxsig.sg_timer(which, -1.0, 0.0)
    except OSError as e:
        raise ItimerError(e.errno, e.strerror) from None
    return old[0], old[1]


def siginterrupt(signalnum: Any, flag: Any) -> None:
    _number(signalnum)


def set_wakeup_fd(fd: Any, *, warn_on_full_buffer: Any = True) -> int:
    return _pxxsig.sg_wakeup(fd)


def pthread_sigmask(how: Any, mask: Any) -> Any:
    return _set(_pxxsig.sg_mask(int(how), _bits(mask)))


def sigpending() -> Any:
    return _set(_pxxsig.sg_pending())


class struct_siginfo:
    def __init__(self, fields: Any):
        self.si_signo = fields[0]
        self.si_code = fields[1]
        self.si_errno = fields[2]
        self.si_pid = fields[3]
        self.si_uid = fields[4]
        self.si_status = fields[5]
        self.si_band = 0

    def __repr__(self):
        return ("signal.struct_siginfo(si_signo=%d, si_code=%d, si_errno=%d, si_pid=%d, si_uid=%d, "
                "si_status=%d, si_band=%d)" % (self.si_signo, self.si_code, self.si_errno, self.si_pid,
                                               self.si_uid, self.si_status, self.si_band))


def sigwait(sigset: Any) -> Any:
    return _signal(_pxxsig.sg_wait(_bits(sigset), -1.0)[0])


def sigwaitinfo(sigset: Any) -> Any:
    return struct_siginfo(_pxxsig.sg_wait(_bits(sigset), -1.0))


def sigtimedwait(sigset: Any, timeout: Any) -> Any:
    if timeout < 0:
        raise ValueError("timeout must be non-negative")
    fields = _pxxsig.sg_wait(_bits(sigset), float(timeout))
    return struct_siginfo(fields) if fields else None


def strsignal(signalnum: Any) -> Any:
    n = _number(signalnum)
    if n < 32:
        return _TEXTS[n - 1]
    return "Real-time signal %d" % (n - 34) if n >= 34 else None


def valid_signals() -> Any:
    return {_signal(n) for n in range(1, 65) if n not in (32, 33)}
