# SPDX-License-Identifier: 0BSD
"""The part of os that few programs name: the compiler takes these names from
here (PySubSplitName). On Linux, over the system calls of _pxxsysc.

setuid and its kin act on the calling thread, which is the whole program unless
it has started others."""
from typing import Any
import os
import _pxxsysc

_L: int = _pxxsysc.sc_long()
_arm = os.uname().machine[:3] in ("arm", "aar")

CLD_CONTINUED = 6
CLD_DUMPED = 3
CLD_EXITED = 1
CLD_KILLED = 2
CLD_STOPPED = 5
CLD_TRAPPED = 4
CLONE_FILES = 1024
CLONE_FS = 512
CLONE_NEWCGROUP = 33554432
CLONE_NEWIPC = 134217728
CLONE_NEWNET = 1073741824
CLONE_NEWNS = 131072
CLONE_NEWPID = 536870912
CLONE_NEWTIME = 128
CLONE_NEWUSER = 268435456
CLONE_NEWUTS = 67108864
CLONE_SIGHAND = 2048
CLONE_SYSVSEM = 262144
CLONE_THREAD = 65536
CLONE_VM = 256
EFD_CLOEXEC = 524288
EFD_NONBLOCK = 2048
EFD_SEMAPHORE = 1
EX_CANTCREAT = 73
EX_NOHOST = 68
EX_NOUSER = 67
EX_OSFILE = 72
EX_PROTOCOL = 76
F_LOCK = 1
F_TEST = 3
F_TLOCK = 2
F_ULOCK = 0
MFD_ALLOW_SEALING = 2
MFD_CLOEXEC = 1
MFD_HUGETLB = 4
MFD_HUGE_16GB = 2281701376
MFD_HUGE_16MB = 1610612736
MFD_HUGE_1GB = 2013265920
MFD_HUGE_1MB = 1342177280
MFD_HUGE_256MB = 1879048192
MFD_HUGE_2GB = 2080374784
MFD_HUGE_2MB = 1409286144
MFD_HUGE_32MB = 1677721600
MFD_HUGE_512KB = 1275068416
MFD_HUGE_512MB = 1946157056
MFD_HUGE_64KB = 1073741824
MFD_HUGE_8MB = 1543503872
MFD_HUGE_MASK = 63
MFD_HUGE_SHIFT = 26
O_ASYNC = 8192
O_DIRECT = 0o200000 if _arm else 0o40000
O_FSYNC = 1052672
O_LARGEFILE = 0 if _L == 8 else (0o400000 if _arm else 0o100000)
O_NOATIME = 262144
O_RSYNC = 1052672
O_TMPFILE = 0o20000000 | (0o40000 if _arm else 0o200000)
PIDFD_NONBLOCK = 2048
POSIX_FADV_DONTNEED = 4
POSIX_FADV_NOREUSE = 5
POSIX_FADV_NORMAL = 0
POSIX_FADV_RANDOM = 1
POSIX_FADV_SEQUENTIAL = 2
POSIX_FADV_WILLNEED = 3
POSIX_SPAWN_CLOSE = 1
POSIX_SPAWN_CLOSEFROM = 3
POSIX_SPAWN_DUP2 = 2
POSIX_SPAWN_OPEN = 0
P_ALL = 0
P_NOWAIT = 1
P_NOWAITO = 1
P_PGID = 2
P_PID = 1
P_PIDFD = 3
P_WAIT = 0
RTLD_DEEPBIND = 8
RTLD_GLOBAL = 256
RTLD_LAZY = 1
RTLD_LOCAL = 0
RTLD_NODELETE = 4096
RTLD_NOLOAD = 4
RTLD_NOW = 2
RWF_APPEND = 16
RWF_DSYNC = 2
RWF_HIPRI = 1
RWF_NOWAIT = 8
RWF_SYNC = 4
SCHED_BATCH = 3
SCHED_DEADLINE = 6
SCHED_FIFO = 1
SCHED_IDLE = 5
SCHED_NORMAL = 0
SCHED_OTHER = 0
SCHED_RESET_ON_FORK = 1073741824
SCHED_RR = 2
SEEK_DATA = 3
SEEK_HOLE = 4
SPLICE_F_MORE = 4
SPLICE_F_MOVE = 1
SPLICE_F_NONBLOCK = 2
ST_APPEND = 256
ST_MANDLOCK = 64
ST_NOATIME = 1024
ST_NODEV = 4
ST_NODIRATIME = 2048
ST_NOEXEC = 8
ST_RELATIME = 4096
ST_SYNCHRONOUS = 16
ST_WRITE = 128
TFD_CLOEXEC = 524288
TFD_NONBLOCK = 2048
TFD_TIMER_ABSTIME = 1
TFD_TIMER_CANCEL_ON_SET = 2
TMP_MAX = 238328
WCONTINUED = 8
WEXITED = 4
WNOWAIT = 16777216
WSTOPPED = 2
XATTR_CREATE = 1
XATTR_REPLACE = 2
XATTR_SIZE_MAX = 65536

supports_bytes_environ = True
# no call here takes a dir_fd or effective ids
supports_dir_fd: Any = set()
supports_effective_ids: Any = set()
supports_fd: Any = set()
supports_follow_symlinks: Any = set()
confstr_names = {'CS_GNU_LIBC_VERSION': 2, 'CS_GNU_LIBPTHREAD_VERSION': 3, 'CS_LFS64_CFLAGS': 1004, 'CS_LFS64_LDFLAGS': 1005, 'CS_LFS64_LIBS': 1006, 'CS_LFS64_LINTFLAGS': 1007, 'CS_LFS_CFLAGS': 1000, 'CS_LFS_LDFLAGS': 1001, 'CS_LFS_LIBS': 1002, 'CS_LFS_LINTFLAGS': 1003, 'CS_PATH': 0, 'CS_XBS5_ILP32_OFF32_CFLAGS': 1100, 'CS_XBS5_ILP32_OFF32_LDFLAGS': 1101, 'CS_XBS5_ILP32_OFF32_LIBS': 1102, 'CS_XBS5_ILP32_OFF32_LINTFLAGS': 1103, 'CS_XBS5_ILP32_OFFBIG_CFLAGS': 1104, 'CS_XBS5_ILP32_OFFBIG_LDFLAGS': 1105, 'CS_XBS5_ILP32_OFFBIG_LIBS': 1106, 'CS_XBS5_ILP32_OFFBIG_LINTFLAGS': 1107, 'CS_XBS5_LP64_OFF64_CFLAGS': 1108, 'CS_XBS5_LP64_OFF64_LDFLAGS': 1109, 'CS_XBS5_LP64_OFF64_LIBS': 1110, 'CS_XBS5_LP64_OFF64_LINTFLAGS': 1111, 'CS_XBS5_LPBIG_OFFBIG_CFLAGS': 1112, 'CS_XBS5_LPBIG_OFFBIG_LDFLAGS': 1113, 'CS_XBS5_LPBIG_OFFBIG_LIBS': 1114, 'CS_XBS5_LPBIG_OFFBIG_LINTFLAGS': 1115}
pathconf_names = {'PC_ASYNC_IO': 10, 'PC_CHOWN_RESTRICTED': 6, 'PC_FILESIZEBITS': 13, 'PC_LINK_MAX': 0, 'PC_MAX_CANON': 1, 'PC_MAX_INPUT': 2, 'PC_NAME_MAX': 3, 'PC_NO_TRUNC': 7, 'PC_PATH_MAX': 4, 'PC_PIPE_BUF': 5, 'PC_PRIO_IO': 11, 'PC_SOCK_MAXBUF': 12, 'PC_SYNC_IO': 9, 'PC_VDISABLE': 8, 'PC_ALLOC_SIZE_MIN': 18, 'PC_REC_INCR_XFER_SIZE': 14, 'PC_REC_MAX_XFER_SIZE': 15, 'PC_REC_MIN_XFER_SIZE': 16, 'PC_REC_XFER_ALIGN': 17, 'PC_SYMLINK_MAX': 19}


def _call(k: int, *args: Any) -> int:
    return _pxxsysc.sc_call(k, list(args), "")


def _path(k: int, path: str, *args: Any) -> int:
    return _pxxsysc.sc_call(k, [path] + list(args), path)


def _text(path: Any) -> str:
    path = os.fspath(path)
    return path if isinstance(path, str) else os.fsdecode(path)


def _whole(n: Any) -> int:
    if not isinstance(n, int):
        raise TypeError("'%s' object cannot be interpreted as an integer" % type(n).__name__)
    return n


def _halves(n: int) -> list:
    return [n & 0xffffffff, n >> 32]


# --- what a child ended with


def WCOREDUMP(status: Any, /) -> bool:
    return bool(status & 128)


def WIFCONTINUED(status: Any, /) -> bool:
    return status == 0xffff


def WIFSTOPPED(status: Any, /) -> bool:
    return (status & 255) == 127


def WSTOPSIG(status: Any, /) -> int:
    return (status >> 8) & 255


def _wait_by_id(pid: int, status: Any, options: int, use: Any) -> int:
    info = bytearray(128)
    if pid > 0:
        kind = 1
    elif pid == -1:
        kind = 0
        pid = 0
    else:
        kind = 2
        pid = -pid
    _call(1, kind, pid, info, options | 4, use)
    code = _pxxsysc.sc_word(info, 8, 4)
    value = _pxxsysc.sc_word(info, 20, 4)
    if code == 1:
        value = (value & 255) << 8
    elif code == 3:
        value |= 128
    elif code in (4, 5):
        value = (value << 8) | 127
    elif code == 6:
        value = 0xffff
    status[:4] = value.to_bytes(4, "little")
    return _pxxsysc.sc_word(info, 12, 4)


def wait4(pid: Any, options: Any) -> tuple:
    import resource
    status = bytearray(4)
    use = bytearray(18 * 8)
    try:
        r = _call(0, _whole(pid), status, _whole(options), use)
    except OSError as e:
        if e.errno != 38:
            raise
        r = _wait_by_id(pid, status, options, use)       # riscv32 has no wait4
    u = [_pxxsysc.sc_word(use, i * _L, _L) for i in range(18)]
    return r, _pxxsysc.sc_word(status, 0, 4), resource.struct_rusage(
        u[0] + u[1] / 1e6, u[2] + u[3] / 1e6, *u[4:])


def wait3(options: Any) -> tuple:
    return wait4(-1, options)


class waitid_result:
    def __init__(self, pid: int, uid: int, signo: int, status: int, code: int):
        self.si_pid = pid
        self.si_uid = uid
        self.si_signo = signo
        self.si_status = status
        self.si_code = code

    def _all(self) -> tuple:
        return self.si_pid, self.si_uid, self.si_signo, self.si_status, self.si_code

    def __getitem__(self, i: Any) -> Any:
        return self._all()[i]

    def __len__(self) -> int:
        return 5

    def __iter__(self) -> Any:
        return iter(self._all())

    def __eq__(self, other: Any) -> Any:
        return self._all() == tuple(other)

    def __repr__(self) -> str:
        return "waitid_result(si_pid=%d, si_uid=%d, si_signo=%d, si_status=%d, si_code=%d)" % self._all()


def waitid(idtype: Any, id: Any, options: Any, /) -> Any:
    info = bytearray(128)
    _call(1, _whole(idtype), _whole(id), info, _whole(options))
    at = 16 if _L == 8 else 12
    pid = _pxxsysc.sc_word(info, at, 4)
    if pid == 0:
        return None
    return waitid_result(pid, _pxxsysc.sc_word(info, at + 4, 4), _pxxsysc.sc_word(info, 0, 4),
                         _pxxsysc.sc_word(info, at + 8, 4), _pxxsysc.sc_word(info, 8, 4))


# --- who runs this


def setuid(uid: Any, /) -> None:
    _call(3, _whole(uid))


def setgid(gid: Any, /) -> None:
    _call(4, _whole(gid))


def setreuid(ruid: Any, euid: Any, /) -> None:
    _call(5, _whole(ruid), _whole(euid))


def setregid(rgid: Any, egid: Any, /) -> None:
    _call(6, _whole(rgid), _whole(egid))


def setresuid(ruid: Any, euid: Any, suid: Any, /) -> None:
    _call(7, _whole(ruid), _whole(euid), _whole(suid))


def setresgid(rgid: Any, egid: Any, sgid: Any, /) -> None:
    _call(8, _whole(rgid), _whole(egid), _whole(sgid))


def seteuid(euid: Any, /) -> None:
    setresuid(-1, euid, -1)


def setegid(egid: Any, /) -> None:
    setresgid(-1, egid, -1)


def _three(k: int) -> tuple:
    a = bytearray(4)
    b = bytearray(4)
    c = bytearray(4)
    _call(k, a, b, c)
    return tuple([_pxxsysc.sc_word(x, 0, 4) & 0xffffffff for x in (a, b, c)])


def getresuid() -> tuple:
    return _three(9)


def getresgid() -> tuple:
    return _three(10)


def setgroups(groups: Any, /) -> None:
    ids = bytearray()
    n = 0
    for g in groups:
        ids += (g & 0xffffffff).to_bytes(4, "little")
        n += 1
    _call(11, n, ids)


def getgrouplist(user: Any, group: Any, /) -> list:
    import grp
    found = [group]
    for g in grp.getgrall():
        if user in g.gr_mem and g.gr_gid not in found:
            found.append(g.gr_gid)
    return found


def initgroups(username: Any, gid: Any, /) -> None:
    setgroups(getgrouplist(username, gid))


# --- extended attributes


def _x(k: int, path: Any, follow: Any, *rest: Any) -> int:
    if isinstance(path, int):
        return _call(k + 8, path, *rest)
    return _path(k if follow else k + 4, _text(path), *rest)


def setxattr(path: Any, attribute: Any, value: Any, flags: Any = 0, *, follow_symlinks: Any = True) -> None:
    value = bytes(value)
    _x(12, path, follow_symlinks, _text(attribute), value, len(value), flags)


def getxattr(path: Any, attribute: Any, *, follow_symlinks: Any = True) -> bytes:
    value = bytearray(65536)
    n = _x(13, path, follow_symlinks, _text(attribute), value, 65536)
    return bytes(value[:n])


def listxattr(path: Any = None, *, follow_symlinks: Any = True) -> list:
    names = bytearray(65536)
    n = _x(14, "." if path is None else path, follow_symlinks, names, 65536)
    return [os.fsdecode(x) for x in bytes(names[:n]).split(b"\0") if x]


def removexattr(path: Any, attribute: Any, *, follow_symlinks: Any = True) -> None:
    _x(15, path, follow_symlinks, _text(attribute))


# --- files


def pipe2(flags: Any, /) -> tuple:
    two = bytearray(8)
    _call(2, two, _whole(flags))
    return _pxxsysc.sc_word(two, 0, 4), _pxxsysc.sc_word(two, 4, 4)


def fchdir(fd: Any) -> None:
    _call(24, fd if isinstance(fd, int) else fd.fileno())


def chroot(path: Any) -> None:
    _path(25, _text(path))


def makedev(major: Any, minor: Any, /) -> int:
    return (minor & 0xff) | ((major & 0xfff) << 8) | ((minor & ~0xff) << 12) | ((major & ~0xfff) << 32)


def major(device: Any, /) -> int:
    return ((device >> 8) & 0xfff) | ((device >> 32) & ~0xfff)


def minor(device: Any, /) -> int:
    return (device & 0xff) | ((device >> 12) & 0xffffff00)


def mknod(path: Any, mode: Any = 0o600, device: Any = 0, *, dir_fd: Any = None) -> None:
    path = _text(path)
    _pxxsysc.sc_call(26, [-100 if dir_fd is None else dir_fd, path, mode, device], path)


def readinto(fd: Any, buffer: Any, /) -> int:
    return readv(fd, [buffer])


def closerange(fd_low: Any, fd_high: Any, /) -> None:
    for fd in range(max(fd_low, 0), min(fd_high, os.sysconf("SC_OPEN_MAX"))):
        try:
            os.close(fd)
        except OSError:
            pass


def _views(buffers: Any) -> list:
    return [bytearray(len(b)) for b in buffers]


def _spread(got: int, parts: list, buffers: Any) -> int:
    left = got
    i = 0
    for b in buffers:
        n = min(left, len(parts[i]))
        if n > 0:
            b[:n] = parts[i][:n]
        left -= n
        i += 1
    return got


def readv(fd: Any, buffers: Any, /) -> int:
    parts = _views(buffers)
    return _spread(_call(27, fd, parts, len(parts)), parts, buffers)


def writev(fd: Any, buffers: Any, /) -> int:
    parts = [bytes(b) for b in buffers]
    return _call(28, fd, parts, len(parts))


def _at(offset: Any) -> list:
    return [offset, 0] if _L == 8 else _halves(offset)


def preadv(fd: Any, buffers: Any, offset: Any, flags: Any = 0, /) -> int:
    parts = _views(buffers)
    if flags:
        got = _call(31, fd, parts, len(parts), *_at(offset), flags)
    else:
        got = _call(29, fd, parts, len(parts), *_at(offset))
    return _spread(got, parts, buffers)


def pwritev(fd: Any, buffers: Any, offset: Any, flags: Any = 0, /) -> int:
    parts = [bytes(b) for b in buffers]
    if flags:
        return _call(32, fd, parts, len(parts), *_at(offset), flags)
    return _call(30, fd, parts, len(parts), *_at(offset))


def posix_fadvise(fd: Any, offset: Any, length: Any, advice: Any, /) -> None:
    if _L == 8:
        _call(33, fd, offset, length, advice)
    elif os.uname().machine[0] == "i":
        _call(33, fd, *_halves(offset), *_halves(length), advice)
    else:
        _call(33, fd, advice, *_halves(offset), *_halves(length))


def posix_fallocate(fd: Any, offset: Any, length: Any, /) -> None:
    if offset < 0 or length <= 0:
        raise OSError(22, os.strerror(22))
    if _L == 8:
        _call(34, fd, 0, offset, length)
    else:
        _call(34, fd, 0, *_halves(offset), *_halves(length))


def _place(offset: Any) -> Any:
    return 0 if offset is None else bytearray(offset.to_bytes(8, "little"))


def copy_file_range(src: Any, dst: Any, count: Any, offset_src: Any = None, offset_dst: Any = None) -> int:
    if count < 0:
        raise ValueError("negative value for 'count' not allowed")
    return _call(35, src, _place(offset_src), dst, _place(offset_dst), count, 0)


def splice(src: Any, dst: Any, count: Any, offset_src: Any = None, offset_dst: Any = None, flags: Any = 0) -> int:
    if count < 0:
        raise ValueError("negative value for 'count' not allowed")
    return _call(36, src, _place(offset_src), dst, _place(offset_dst), count, flags)


def lockf(fd: Any, command: Any, length: Any, /) -> None:
    """A lock on the part of the file from its position on."""
    import fcntl
    import struct
    start = 0
    size = length
    if size < 0:
        start = size
        size = -size
    kind = 2 if command == 0 else 1
    if command == 3:
        got = fcntl.fcntl(fd, fcntl.F_GETLK, struct.pack("hhqqi4x", 1, 1, start, size, 0))
        t = struct.unpack("hhqqi4x", got)
        if t[0] != 2 and t[4] != os.getpid():
            raise OSError(13, os.strerror(13))
        return
    try:
        fcntl.lockf(fd, (8 if kind == 2 else 2) | (4 if command == 2 else 0), size, start, 1)
    except BlockingIOError:
        raise


def fwalk(top: Any = ".", topdown: Any = True, onerror: Any = None, *, follow_symlinks: Any = False,
          dir_fd: Any = None) -> Any:
    for place, dirs, files in os.walk(top, topdown, onerror, follow_symlinks):
        try:
            fd = os.open(place, os.O_RDONLY | os.O_DIRECTORY)
        except OSError as e:
            if onerror is not None:
                onerror(e)
            continue
        try:
            yield place, dirs, files, fd
        finally:
            os.close(fd)


def fpathconf(fd: Any, name: Any, /) -> int:
    return pathconf("/proc/self/fd/" + str(fd), name)


def pathconf(path: Any, name: Any) -> int:
    if isinstance(name, str):
        if name not in pathconf_names:
            raise ValueError("unrecognized configuration name")
        name = pathconf_names[name]
    if isinstance(path, int):
        path = "/proc/self/fd/" + str(path)
    path = _text(path)
    v = os.statvfs(path)
    few = {0: 127, 1: 255, 2: 255, 3: v.f_namemax, 4: 4096, 5: 4096, 6: 1, 7: 1, 8: 0, 13: 64,
           15: v.f_bsize, 16: v.f_frsize, 17: v.f_frsize, 18: v.f_frsize, 20: 1}
    return few.get(name, -1)


def confstr(name: Any, /) -> Any:
    if isinstance(name, str):
        if name not in confstr_names:
            raise ValueError("unrecognized configuration name")
        name = confstr_names[name]
    return "/bin:/usr/bin" if name == 0 else None


# --- memory, events, timers


def memfd_create(name: Any, flags: Any = 1) -> int:
    return _call(38, _text(name), flags)


def eventfd(initval: Any, flags: Any = 0o2000000) -> int:
    return _call(37, initval, flags)


def eventfd_read(fd: Any) -> int:
    return int.from_bytes(os.read(fd, 8), "little")


def eventfd_write(fd: Any, value: Any) -> None:
    os.write(fd, value.to_bytes(8, "little"))


def pidfd_open(pid: Any, flags: Any = 0) -> int:
    return _call(47, pid, flags)


def setns(fd: Any, nstype: Any = 0) -> None:
    _call(48, fd if isinstance(fd, int) else fd.fileno(), nstype)


def unshare(flags: Any) -> None:
    _call(49, flags)


def timerfd_create(clockid: Any, /, *, flags: Any = 0o2000000) -> int:
    return _call(50, clockid, flags)


def _spec(ns: int) -> bytes:
    return (ns // 1000000000).to_bytes(8, "little") + (ns % 1000000000).to_bytes(8, "little")


def _unspec(b: Any) -> tuple:
    w = [_pxxsysc.sc_word(b, i * 8, 8) for i in range(4)]
    return w[2] * 1000000000 + w[3], w[0] * 1000000000 + w[1]


def timerfd_settime_ns(fd: Any, /, *, flags: Any = 0, initial: Any = 0, interval: Any = 0) -> tuple:
    old = bytearray(32)
    _call(51, fd, flags, _spec(interval) + _spec(initial), old)
    return _unspec(old)


def timerfd_gettime_ns(fd: Any, /) -> tuple:
    now = bytearray(32)
    _call(52, fd, now)
    return _unspec(now)


def timerfd_settime(fd: Any, /, *, flags: Any = 0, initial: Any = 0.0, interval: Any = 0.0) -> tuple:
    a, b = timerfd_settime_ns(fd, flags=flags, initial=int(initial * 1e9), interval=int(interval * 1e9))
    return a / 1e9, b / 1e9


def timerfd_gettime(fd: Any, /) -> tuple:
    a, b = timerfd_gettime_ns(fd)
    return a / 1e9, b / 1e9


# --- the scheduler


class sched_param:
    def __init__(self, sched_priority: Any):
        self.sched_priority = sched_priority

    def __getitem__(self, i: Any) -> Any:
        return (self.sched_priority,)[i]

    def __len__(self) -> int:
        return 1

    def __iter__(self) -> Any:
        return iter((self.sched_priority,))

    def __eq__(self, other: Any) -> Any:
        return (self.sched_priority,) == tuple(other)

    def __repr__(self) -> str:
        return "posix.sched_param(sched_priority=%r)" % (self.sched_priority,)


def sched_get_priority_max(policy: Any) -> int:
    return _call(39, policy)


def sched_get_priority_min(policy: Any) -> int:
    return _call(40, policy)


def sched_getscheduler(pid: Any, /) -> int:
    return _call(41, pid)


def _prio(param: Any) -> bytes:
    if not isinstance(param, sched_param):
        raise TypeError("must have a sched_param object")
    return param.sched_priority.to_bytes(4, "little")


def sched_setscheduler(pid: Any, policy: Any, param: Any, /) -> None:
    _call(42, pid, policy, _prio(param))


def sched_getparam(pid: Any, /) -> Any:
    b = bytearray(4)
    _call(43, pid, b)
    return sched_param(_pxxsysc.sc_word(b, 0, 4))


def sched_setparam(pid: Any, param: Any, /) -> None:
    _call(44, pid, _prio(param))


def sched_setaffinity(pid: Any, mask: Any, /) -> None:
    bits = 0
    for cpu in mask:
        if cpu < 0:
            raise ValueError("negative CPU number")
        bits |= 1 << cpu
    _call(45, pid, 128, bytes(bits.to_bytes(128, "little")))


def sched_rr_get_interval(pid: Any, /) -> float:
    b = bytearray(16)
    _call(46, pid, b)
    return _pxxsysc.sc_word(b, 0, 8) + _pxxsysc.sc_word(b, 8, 8) / 1e9


# --- new programs


def _run(mode: int, file: Any, args: Any, env: Any, search: bool) -> int:
    import sys
    if not args:
        raise ValueError("spawnv() arg 2 cannot be empty")
    sys.stdout.flush()
    pid = os.fork()
    if pid == 0:
        try:
            if search:
                if env is None:
                    os.execvp(file, args)
                else:
                    os.execvpe(file, args, env)
            elif env is None:
                os.execv(file, args)
            else:
                os.execve(file, args, env)
        except BaseException:
            pass
        os._exit(127)
    if mode == 1:
        return pid
    return os.waitstatus_to_exitcode(os.waitpid(pid, 0)[1])


def spawnv(mode: Any, file: Any, args: Any) -> int:
    return _run(mode, file, list(args), None, False)


def spawnve(mode: Any, file: Any, args: Any, env: Any) -> int:
    return _run(mode, file, list(args), env, False)


def spawnvp(mode: Any, file: Any, args: Any) -> int:
    return _run(mode, file, list(args), None, True)


def spawnvpe(mode: Any, file: Any, args: Any, env: Any) -> int:
    return _run(mode, file, list(args), env, True)


def spawnl(mode: Any, file: Any, *args: Any) -> int:
    return _run(mode, file, list(args), None, False)


def spawnle(mode: Any, file: Any, *args: Any) -> int:
    return _run(mode, file, list(args[:-1]), args[-1], False)


def spawnlp(mode: Any, file: Any, *args: Any) -> int:
    return _run(mode, file, list(args), None, True)


def spawnlpe(mode: Any, file: Any, *args: Any) -> int:
    return _run(mode, file, list(args[:-1]), args[-1], True)


def execle(file: Any, *args: Any) -> None:
    os.execve(file, list(args[:-1]), args[-1])


def execlpe(file: Any, *args: Any) -> None:
    os.execvpe(file, list(args[:-1]), args[-1])


def _spawn(path: Any, argv: Any, env: Any, search: bool, actions: Any, setpgroup: Any, resetids: Any,
           setsid: Any, setsigmask: Any, setsigdef: Any, scheduler: Any) -> int:
    import sys
    path = _text(path)
    argv = list(argv)
    if not argv:
        raise ValueError("posix_spawn: argv must not be empty")
    sys.stdout.flush()
    r, w = pipe2(0o2000000)
    pid = os.fork()
    if pid == 0:
        code = 127
        try:
            if setsid:
                os.setsid()
            if setpgroup is not None:
                os.setpgid(0, setpgroup)
            if resetids:
                setegid(os.getgid())
                seteuid(os.getuid())
            if scheduler is not None:
                if scheduler[0] is None:
                    sched_setparam(0, scheduler[1])
                else:
                    sched_setscheduler(0, scheduler[0], scheduler[1])
            if setsigmask or setsigdef:
                import signal
                for s in setsigdef:
                    signal.signal(s, signal.SIG_DFL)
                signal.pthread_sigmask(signal.SIG_SETMASK, setsigmask)
            for a in actions or ():
                if a[0] == 0:
                    fd = os.open(a[2], a[3], a[4])
                    if fd != a[1]:
                        os.dup2(fd, a[1])
                        os.close(fd)
                elif a[0] == 1:
                    try:
                        os.close(a[1])
                    except OSError:
                        pass
                elif a[0] == 2:
                    os.dup2(a[1], a[2])
                else:
                    closerange(a[1], w)
                    closerange(w + 1, 65536)
            if search:
                os.execvpe(path, argv, env)
            else:
                os.execve(path, argv, env)
        except OSError as e:
            code = e.errno
        except BaseException:
            pass
        os.write(w, code.to_bytes(4, "little"))
        os._exit(127)
    os.close(w)
    told = os.read(r, 4)
    os.close(r)
    if told:
        os.waitpid(pid, 0)
        code = int.from_bytes(told, "little")
        raise OSError(code, os.strerror(code), path)
    return pid


def posix_spawn(path: Any, argv: Any, env: Any, /, *, file_actions: Any = (), setpgroup: Any = None,
                resetids: Any = False, setsid: Any = False, setsigmask: Any = (), setsigdef: Any = (),
                scheduler: Any = None) -> int:
    return _spawn(path, argv, env, False, file_actions, setpgroup, resetids, setsid, setsigmask, setsigdef,
                  scheduler)


def posix_spawnp(path: Any, argv: Any, env: Any, /, *, file_actions: Any = (), setpgroup: Any = None,
                 resetids: Any = False, setsid: Any = False, setsigmask: Any = (), setsigdef: Any = (),
                 scheduler: Any = None) -> int:
    return _spawn(path, argv, env, True, file_actions, setpgroup, resetids, setsid, setsigmask, setsigdef,
                  scheduler)


# --- terminals


def posix_openpt(oflag: Any, /) -> int:
    return os.open("/dev/ptmx", oflag)


def grantpt(fd: Any, /) -> None:
    ptsname(fd)


def unlockpt(fd: Any, /) -> None:
    _call(53, fd, 0x40045431, bytes(4))


def ptsname(fd: Any, /) -> str:
    n = bytearray(4)
    _call(53, fd, 0x80045430, n)
    return "/dev/pts/" + str(_pxxsysc.sc_word(n, 0, 4))


def login_tty(fd: Any, /) -> None:
    os.setsid()
    _call(53, fd, 0x540e, 0)
    for i in range(3):
        os.dup2(fd, i)
    if fd > 2:
        os.close(fd)


def forkpty() -> tuple:
    import sys
    master, slave = os.openpty()
    sys.stdout.flush()
    pid = os.fork()
    if pid == 0:
        os.close(master)
        login_tty(slave)
        return 0, -1
    os.close(slave)
    return pid, master


def device_encoding(fd: Any) -> Any:
    return "UTF-8" if os.isatty(fd) else None


# --- names as bytes


def getcwdb() -> bytes:
    return os.fsencode(os.getcwd())


class _EnvironB:
    """os.environ with bytes on both sides."""

    def _key(self, k: Any) -> str:
        if not isinstance(k, bytes):
            raise TypeError("bytes expected, not " + type(k).__name__)
        return os.fsdecode(k)

    def __getitem__(self, k: Any) -> bytes:
        name = self._key(k)
        if name not in os.environ:
            raise KeyError(k)
        return os.fsencode(os.environ[name])

    def __setitem__(self, k: Any, v: Any) -> None:
        os.environ[self._key(k)] = self._key(v)

    def __delitem__(self, k: Any) -> None:
        name = self._key(k)
        if name not in os.environ:
            raise KeyError(k)
        del os.environ[name]

    def __contains__(self, k: Any) -> bool:
        return self._key(k) in os.environ

    def __iter__(self) -> Any:
        return iter([os.fsencode(k) for k in os.environ])

    def __len__(self) -> int:
        return len(os.environ)

    def get(self, k: Any, default: Any = None) -> Any:
        return self[k] if k in self else default

    def keys(self) -> list:
        return list(self)

    def values(self) -> list:
        return [self[k] for k in self]

    def items(self) -> list:
        return [(k, self[k]) for k in self]


environb = _EnvironB()


def getenvb(key: Any, default: Any = None) -> Any:
    return environb.get(key, default)


# --- the calls of os that name dir_fd=, follow_symlinks= or effective_ids= ---
# The compiler sends `os.stat(p, follow_symlinks=False)` here (PySubOsKw).

def _beside(path: Any, dir_fd: Any) -> Any:
    if dir_fd is None or isinstance(path, int):
        return path
    p: Any = os.fspath(path)
    if isinstance(p, bytes):
        p = os.fsdecode(p)
    if p[:1] == "/":
        return p
    try:
        os.fstat(dir_fd)
    except OSError as e:
        raise OSError(e.errno, e.strerror, path)
    return "/proc/self/fd/" + str(int(dir_fd)) + "/" + p


def _kw_do(op: str, path: Any, dir_fd: Any, a: Any, b: Any) -> Any:
    p: Any = _beside(path, dir_fd)
    try:
        if op == "stat":
            return os.stat(p)
        if op == "lstat":
            return os.lstat(p)
        if op == "access":
            return os.access(p, a)
        if op == "chmod":
            os.chmod(p, a)
        elif op == "chown":
            os.chown(p, a, b)
        elif op == "lchown":
            os.lchown(p, a, b)
        elif op == "mkdir":
            os.mkdir(p, a)
        elif op == "mkfifo":
            os.mkfifo(p, a)
        elif op == "open":
            return os.open(p, a, b)
        elif op == "readlink":
            return os.readlink(p)
        elif op == "unlink":
            os.unlink(p)
        elif op == "rmdir":
            os.rmdir(p)
        elif op == "utime":
            if b is not None:
                os.utime(p, ns=b)
            else:
                os.utime(p, a)
    except OSError as e:
        if dir_fd is None:
            raise
        raise OSError(e.errno, e.strerror, path)
    return None


def _is_link(path: Any, dir_fd: Any) -> bool:
    try:
        return (_kw_do("lstat", path, dir_fd, None, None).st_mode & 0o170000) == 0o120000
    except OSError:
        return False


def kw_stat(path: Any, *, dir_fd: Any = None, follow_symlinks: Any = True) -> Any:
    return _kw_do("stat" if follow_symlinks else "lstat", path, dir_fd, None, None)


def kw_lstat(path: Any, *, dir_fd: Any = None) -> Any:
    return _kw_do("lstat", path, dir_fd, None, None)


def kw_access(path: Any, mode: Any, *, dir_fd: Any = None, effective_ids: Any = False,
              follow_symlinks: Any = True) -> Any:
    if effective_ids and (os.geteuid() != os.getuid() or os.getegid() != os.getgid()):
        raise NotImplementedError("access: effective_ids unavailable on this platform")
    if not follow_symlinks and _is_link(path, dir_fd):
        return True
    return _kw_do("access", path, dir_fd, mode, None)


def kw_chmod(path: Any, mode: Any, *, dir_fd: Any = None, follow_symlinks: Any = True) -> Any:
    if not follow_symlinks and _is_link(path, dir_fd):
        raise NotImplementedError("chmod: follow_symlinks unavailable on this platform")
    return _kw_do("chmod", path, dir_fd, mode, None)


def kw_chown(path: Any, uid: Any, gid: Any, *, dir_fd: Any = None, follow_symlinks: Any = True) -> Any:
    return _kw_do("chown" if follow_symlinks else "lchown", path, dir_fd, uid, gid)


def kw_mkdir(path: Any, mode: Any = 0o777, *, dir_fd: Any = None) -> Any:
    return _kw_do("mkdir", path, dir_fd, mode, None)


def kw_mkfifo(path: Any, mode: Any = 0o666, *, dir_fd: Any = None) -> Any:
    return _kw_do("mkfifo", path, dir_fd, mode, None)


def kw_open(path: Any, flags: Any, mode: Any = 0o777, *, dir_fd: Any = None) -> Any:
    return _kw_do("open", path, dir_fd, flags, mode)


def kw_readlink(path: Any, *, dir_fd: Any = None) -> Any:
    return _kw_do("readlink", path, dir_fd, None, None)


def kw_unlink(path: Any, *, dir_fd: Any = None) -> Any:
    return _kw_do("unlink", path, dir_fd, None, None)


def kw_remove(path: Any, *, dir_fd: Any = None) -> Any:
    return _kw_do("unlink", path, dir_fd, None, None)


def kw_rmdir(path: Any, *, dir_fd: Any = None) -> Any:
    return _kw_do("rmdir", path, dir_fd, None, None)


def kw_utime(path: Any, times: Any = None, *, ns: Any = None, dir_fd: Any = None,
             follow_symlinks: Any = True) -> Any:
    if times is not None and ns is not None:
        raise ValueError("utime: you may specify either 'times' or 'ns' but not both")
    if not follow_symlinks and _is_link(path, dir_fd):
        raise NotImplementedError("utime: follow_symlinks unavailable on this platform")
    return _kw_do("utime", path, dir_fd, times, ns)


def _kw_two(op: str, src: Any, dst: Any, sfd: Any, dfd: Any) -> Any:
    a: Any = _beside(src, sfd)
    b: Any = _beside(dst, dfd)
    try:
        if op == "rename":
            os.rename(a, b)
        elif op == "replace":
            os.replace(a, b)
        elif op == "link":
            os.link(a, b)
        else:
            os.symlink(a, b)
    except OSError as e:
        if sfd is None and dfd is None:
            raise
        raise OSError(e.errno, e.strerror, src, None, dst)
    return None


def kw_rename(src: Any, dst: Any, *, src_dir_fd: Any = None, dst_dir_fd: Any = None) -> Any:
    return _kw_two("rename", src, dst, src_dir_fd, dst_dir_fd)


def kw_replace(src: Any, dst: Any, *, src_dir_fd: Any = None, dst_dir_fd: Any = None) -> Any:
    return _kw_two("replace", src, dst, src_dir_fd, dst_dir_fd)


def kw_link(src: Any, dst: Any, *, src_dir_fd: Any = None, dst_dir_fd: Any = None,
            follow_symlinks: Any = True) -> Any:
    return _kw_two("link", src, dst, src_dir_fd, dst_dir_fd)


def kw_symlink(src: Any, dst: Any, target_is_directory: Any = False, *, dir_fd: Any = None) -> Any:
    return _kw_two("symlink", src, dst, None, dir_fd)
