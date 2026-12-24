# SPDX-License-Identifier: 0BSD
"""resource: what the program used, and the limits it runs under."""
from collections import namedtuple
from typing import Any
import _pxxres

error = OSError

RLIMIT_AS = 9
RLIMIT_CORE = 4
RLIMIT_CPU = 0
RLIMIT_DATA = 2
RLIMIT_FSIZE = 1
RLIMIT_MEMLOCK = 8
RLIMIT_MSGQUEUE = 12
RLIMIT_NICE = 13
RLIMIT_NOFILE = 7
RLIMIT_NPROC = 6
RLIMIT_OFILE = 7
RLIMIT_RSS = 5
RLIMIT_RTPRIO = 14
RLIMIT_RTTIME = 15
RLIMIT_SIGPENDING = 11
RLIMIT_STACK = 3
RLIM_INFINITY = -1
RUSAGE_CHILDREN = -1
RUSAGE_SELF = 0
RUSAGE_THREAD = 1

struct_rusage = namedtuple("struct_rusage", [
    "ru_utime", "ru_stime", "ru_maxrss", "ru_ixrss", "ru_idrss", "ru_isrss", "ru_minflt", "ru_majflt",
    "ru_nswap", "ru_inblock", "ru_oublock", "ru_msgsnd", "ru_msgrcv", "ru_nsignals", "ru_nvcsw", "ru_nivcsw"])


def getrusage(who: Any) -> Any:
    try:
        u = _pxxres.rs_usage(who)
    except OSError as e:
        if e.errno == 22:
            raise ValueError("invalid who parameter") from None
        raise
    return struct_rusage(u[0] / 1e6, u[1] / 1e6, u[2], u[3], u[4], u[5], u[6], u[7], u[8], u[9], u[10],
                         u[11], u[12], u[13], u[14], u[15])


def _which(resource: Any) -> int:
    if resource < 0 or resource > 15:
        raise ValueError("invalid resource specified")
    return resource


def _pair(limits: Any) -> Any:
    if len(limits) != 2:
        raise ValueError("expected a tuple of 2 integers")
    return limits


def getrlimit(resource: Any) -> tuple:
    old = _pxxres.rs_limit(0, _which(resource), 0, 0, 0)
    return old[0], old[1]


def setrlimit(resource: Any, limits: Any) -> None:
    prlimit(0, resource, limits)


def prlimit(pid: Any, resource: Any, limits: Any = None) -> tuple:
    which = _which(resource)
    try:
        if limits is None:
            old = _pxxres.rs_limit(pid, which, 0, 0, 0)
        else:
            pair = _pair(limits)
            old = _pxxres.rs_limit(pid, which, 1, pair[0], pair[1])
    except PermissionError:
        raise ValueError("not allowed to raise maximum limit") from None
    except OSError as e:
        if e.errno == 22:
            raise ValueError("current limit exceeds maximum limit") from None
        raise
    return old[0], old[1]


def getpagesize() -> int:
    return 4096
