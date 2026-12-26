# SPDX-License-Identifier: 0BSD
"""fcntl for Nil Python, on Linux."""
from typing import Any
import os
import _pxxtty

DN_ACCESS = 1
DN_ATTRIB = 32
DN_CREATE = 4
DN_DELETE = 8
DN_MODIFY = 2
DN_MULTISHOT = 0x80000000
DN_RENAME = 16
FASYNC = 0x2000
FD_CLOEXEC = 1
FICLONE = 0x40049409
FICLONERANGE = 0x4020940d
F_ADD_SEALS = 1033
F_DUPFD = 0
F_DUPFD_CLOEXEC = 1030
F_DUPFD_QUERY = 1027
F_EXLCK = 4
F_GETFD = 1
F_GETFL = 3
F_GETLEASE = 1025
F_GETLK = 5
F_GETLK64 = 5
F_GETOWN = 9
F_GETOWN_EX = 16
F_GETPIPE_SZ = 1032
F_GETSIG = 11
F_GET_FILE_RW_HINT = 1037
F_GET_RW_HINT = 1035
F_GET_SEALS = 1034
F_NOTIFY = 1026
F_OFD_GETLK = 36
F_OFD_SETLK = 37
F_OFD_SETLKW = 38
F_OWNER_PGRP = 2
F_OWNER_PID = 1
F_OWNER_TID = 0
F_RDLCK = 0
F_SEAL_FUTURE_WRITE = 16
F_SEAL_GROW = 4
F_SEAL_SEAL = 1
F_SEAL_SHRINK = 2
F_SEAL_WRITE = 8
F_SETFD = 2
F_SETFL = 4
F_SETLEASE = 1024
F_SETLK = 6
F_SETLK64 = 6
F_SETLKW = 7
F_SETLKW64 = 7
F_SETOWN = 8
F_SETOWN_EX = 15
F_SETPIPE_SZ = 1031
F_SETSIG = 10
F_SET_FILE_RW_HINT = 1038
F_SET_RW_HINT = 1036
F_SHLCK = 8
F_UNLCK = 2
F_WRLCK = 1
LOCK_EX = 2
LOCK_MAND = 32
LOCK_NB = 4
LOCK_READ = 64
LOCK_RW = 192
LOCK_SH = 1
LOCK_UN = 8
LOCK_WRITE = 128
RWH_WRITE_LIFE_EXTREME = 5
RWH_WRITE_LIFE_LONG = 4
RWH_WRITE_LIFE_MEDIUM = 3
RWH_WRITE_LIFE_NONE = 1
RWH_WRITE_LIFE_NOT_SET = 0
RWH_WRITE_LIFE_SHORT = 2


def _fd(fd):
    if isinstance(fd, int):
        return int(fd)
    if hasattr(fd, "fileno"):
        return fd.fileno()
    raise TypeError("argument must be an int, or have a fileno() method.")


def _check(r):
    if r < 0:
        raise OSError(-r, os.strerror(-r))
    return r


# arg=None stands for 0: a parameter whose default is 0 would be an integer
def fcntl(fd: Any, cmd: Any, arg: Any = None):
    if isinstance(arg, (bytes, bytearray)):
        b = bytearray(arg)
        _check(_pxxtty.fc_buf(_fd(fd), cmd, b))
        return bytes(b)
    return _check(_pxxtty.fc_num(_fd(fd), cmd, arg or 0))


def _ioctl_buffer(fd, request, buf: bytearray):
    return _check(_pxxtty.tio_buf(fd, request, buf))


def ioctl(fd: Any, request: Any, arg: Any = None, mutate_flag: Any = True):
    if isinstance(arg, bytearray) and mutate_flag:
        return _ioctl_buffer(_fd(fd), request, arg)
    if isinstance(arg, (bytes, bytearray)):
        b = bytearray(arg)
        _ioctl_buffer(_fd(fd), request, b)
        return bytes(b)
    return _check(_pxxtty.tio_num(_fd(fd), request, arg or 0))


def flock(fd, operation):
    _check(_pxxtty.fl_lock(_fd(fd), operation))


def lockf(fd, cmd, len=0, start=0, whence=0):
    # struct flock: type and whence as shorts, then start and len
    if cmd & LOCK_UN:
        kind = F_UNLCK
    elif cmd & LOCK_SH:
        kind = F_RDLCK
    elif cmd & LOCK_EX:
        kind = F_WRLCK
    else:
        raise ValueError("unrecognized lockf argument")
    _check(_pxxtty.fc_lock(_fd(fd), F_SETLK if cmd & LOCK_NB else F_SETLKW, kind, whence, start, len))
