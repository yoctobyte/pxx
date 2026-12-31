# SPDX-License-Identifier: 0BSD
"""The part of os that is not in the runtime itself (pylib), on Linux."""
from typing import Any
import io
import _pxxos

name = "posix"
devnull = "/dev/null"
defpath = "/bin:/usr/bin"
error = OSError

O_RDONLY = 0
O_WRONLY = 1
O_RDWR = 2
O_CREAT = 0o100
O_EXCL = 0o200
O_NOCTTY = 0o400
O_TRUNC = 0o1000
O_APPEND = 0o2000
O_NONBLOCK = 0o4000
O_SYNC = 0o4010000
O_CLOEXEC = 0o2000000
O_DSYNC = 0o10000
O_NDELAY = O_NONBLOCK
O_ACCMODE = 3
O_PATH = 0o10000000
_arm = _pxxos.px_uname()[4][:3] in ("arm", "aar")
O_DIRECTORY = 0o40000 if _arm else 0o200000
O_NOFOLLOW = 0o100000 if _arm else 0o400000

F_OK = 0
X_OK = 1
W_OK = 2
R_OK = 4
SEEK_SET = 0
SEEK_CUR = 1
SEEK_END = 2
PRIO_PROCESS = 0
PRIO_PGRP = 1
PRIO_USER = 2
GRND_NONBLOCK = 1
GRND_RANDOM = 2
ST_RDONLY = 1
ST_NOSUID = 2

WNOHANG = 1
WUNTRACED = 2
EX_OK = 0
EX_USAGE = 64
EX_DATAERR = 65
EX_NOINPUT = 66
EX_UNAVAILABLE = 69
EX_SOFTWARE = 70
EX_OSERR = 71
EX_IOERR = 74
EX_TEMPFAIL = 75
EX_NOPERM = 77
EX_CONFIG = 78


class PathLike:
    """isinstance(x, os.PathLike): x has __fspath__ (pylib's PyAbcMember)."""

    def __pxxabc__(self):
        pass

    def __fspath__(self):
        raise NotImplementedError


def fspath(path: Any):
    if isinstance(path, (str, bytes)):
        return path
    if hasattr(path, "__fspath__"):
        return path.__fspath__()
    raise TypeError("expected str, bytes or os.PathLike object, not " + type(path).__name__)


def _p(path: Any):
    if isinstance(path, str):
        return path
    path = fspath(path)
    return path.decode() if isinstance(path, bytes) else path


def fsencode(filename: Any):
    filename = fspath(filename)
    return filename.encode() if isinstance(filename, str) else filename


def fsdecode(filename: Any):
    filename = fspath(filename)
    return filename.decode() if isinstance(filename, bytes) else filename


class stat_result:
    def __init__(self, v):
        self.st_mode, self.st_ino, self.st_dev, self.st_nlink, self.st_uid, self.st_gid, \
            self.st_size, self.st_atime_ns, self.st_mtime_ns, self.st_ctime_ns = v
        self.st_atime = self.st_atime_ns // 1000000000 + 1e-9 * (self.st_atime_ns % 1000000000)
        self.st_mtime = self.st_mtime_ns // 1000000000 + 1e-9 * (self.st_mtime_ns % 1000000000)
        self.st_ctime = self.st_ctime_ns // 1000000000 + 1e-9 * (self.st_ctime_ns % 1000000000)

    def _ten(self):
        return (self.st_mode, self.st_ino, self.st_dev, self.st_nlink, self.st_uid, self.st_gid,
                self.st_size, self.st_atime_ns // 1000000000, self.st_mtime_ns // 1000000000,
                self.st_ctime_ns // 1000000000)

    def __getitem__(self, i):
        return self._ten()[i]

    def __len__(self):
        return 10

    def __iter__(self):
        return iter(self._ten())

    def __repr__(self):
        names = ("st_mode", "st_ino", "st_dev", "st_nlink", "st_uid", "st_gid", "st_size",
                 "st_atime", "st_mtime", "st_ctime")
        t = self._ten()
        return "os.stat_result(" + ", ".join([names[i] + "=" + str(t[i]) for i in range(10)]) + ")"


def lstat(path: Any):
    return stat_result(_pxxos.px_stat(1, _p(path), 0, False))


def fstat(fd):
    return stat_result(_pxxos.px_stat(2, "", fd, False))


class DirEntry:
    def __init__(self, folder, name, kind):
        self.name = name
        self.path = folder + name if folder[-1:] == "/" else folder + "/" + name
        self._kind = kind

    def _of(self, follow, d_type, mode):
        if self._kind == 10 and not follow:
            return d_type == 10
        if self._kind not in (0, 10):
            return self._kind == d_type
        st = _pxxos.px_stat(0 if follow else 1, self.path, 0, True)
        return len(st) > 0 and (st[0] & 0o170000) == mode

    def is_dir(self, *, follow_symlinks=True):
        return self._of(follow_symlinks, 4, 0o040000)

    def is_file(self, *, follow_symlinks=True):
        return self._of(follow_symlinks, 8, 0o100000)

    def is_symlink(self):
        return self._of(False, 10, 0o120000)

    def is_junction(self):
        return False

    def inode(self):
        return _pxxos.px_stat(1, self.path, 0, False)[1]

    def stat(self, *, follow_symlinks=True):
        return stat_result(_pxxos.px_stat(0 if follow_symlinks else 1, self.path, 0, False))

    def __fspath__(self):
        return self.path

    def __repr__(self):
        return "<DirEntry " + repr(self.name) + ">"


class _Scan:
    def __init__(self, entries):
        self._entries = entries
        self._at = 0

    def __iter__(self):
        return self

    def __next__(self):
        if self._at >= len(self._entries):
            raise StopIteration
        e = self._entries[self._at]
        self._at += 1
        return e

    def __enter__(self):
        return self

    def __exit__(self, a, b, c):
        self.close()
        return False

    def close(self):
        self._entries = []


def _entries(folder):
    raw = _pxxos.px_entries(folder)
    return [DirEntry(folder, raw[i], raw[i + 1]) for i in range(0, len(raw), 2)]


def scandir(path: Any = "."):
    return _Scan(_entries(_p(path)))


def walk(top: Any, topdown=True, onerror=None, followlinks=False):
    top = _p(top)
    try:
        entries = _entries(top)
    except OSError as e:
        if onerror is not None:
            onerror(e)
        return
    dirs = []
    files = []
    into = []
    for e in entries:
        if e.is_dir():
            dirs.append(e.name)
            if not topdown and (followlinks or not e.is_symlink()):
                into.append(e.path)
        else:
            files.append(e.name)
    if topdown:
        yield top, dirs, files
        for d in dirs:
            path = top + d if top[-1:] == "/" else top + "/" + d
            st = _pxxos.px_stat(1, path, 0, True)
            if followlinks or not (len(st) and (st[0] & 0o170000) == 0o120000):
                for x in walk(path, topdown, onerror, followlinks):
                    yield x
    else:
        for path in into:
            for x in walk(path, topdown, onerror, followlinks):
                yield x
        yield top, dirs, files


def unlink(path: Any):
    _pxxos.px_path1(0, _p(path), 0, 0)


def chmod(path: Any, mode):
    if isinstance(path, int):
        _pxxos.px_num(13, int(path), mode, 0)
    else:
        _pxxos.px_path1(1, _p(path), mode, 0)


def fchmod(fd, mode):
    _pxxos.px_num(13, fd, mode, 0)


def chdir(path: Any):
    _pxxos.px_path1(2, _p(path), 0, 0)


def truncate(path: Any, length):
    if isinstance(path, int):
        _pxxos.px_num(11, int(path), length, 0)
    else:
        _pxxos.px_path1(3, _p(path), length, 0)


def ftruncate(fd, length):
    _pxxos.px_num(11, fd, length, 0)


def chown(path: Any, uid, gid):
    _pxxos.px_path1(4, _p(path), uid, gid)


def lchown(path: Any, uid, gid):
    _pxxos.px_path1(5, _p(path), uid, gid)


def fchown(fd, uid, gid):
    _pxxos.px_num(18, fd, uid, gid)


def open(path: Any, flags, mode=0o777):
    return _pxxos.px_path1(6, _p(path), flags | O_CLOEXEC, mode)


def mkfifo(path: Any, mode=0o666):
    _pxxos.px_path1(7, _p(path), mode | 0o010000, 0)


def symlink(src: Any, dst: Any, target_is_directory=False):
    _pxxos.px_path2(0, _p(src), _p(dst))


def link(src: Any, dst: Any):
    _pxxos.px_path2(1, _p(src), _p(dst))


def readlink(path: Any) -> Any:
    r = _pxxos.px_readlink(_p(path))
    return r.encode() if isinstance(path, bytes) else r


def utime(path: Any, times=None, *, ns=None):
    if times is not None and ns is not None:
        raise ValueError("utime: you may specify either 'times' or 'ns' but not both")
    if ns is not None:
        a, m = ns
    elif times is not None:
        a, m = [int(t) * 1000000000 + int((t - int(t)) * 1000000000) for t in times]
    else:
        _pxxos.px_utime(_p(path), 0, 0x3FFFFFFF, 0, 0x3FFFFFFF)
        return
    _pxxos.px_utime(_p(path), a // 1000000000, a % 1000000000, m // 1000000000, m % 1000000000)


def removedirs(name: Any):
    import os
    name = _p(name)
    os.rmdir(name)
    name = name.rstrip("/")
    while "/" in name:
        name = name[:name.rfind("/")]
        if not name:
            break
        try:
            os.rmdir(name)
        except OSError:
            break


def renames(old: Any, new: Any):
    import os
    head = os.path.dirname(new)
    if head and not os.path.exists(head):
        os.makedirs(head)
    os.rename(old, new)
    head = os.path.dirname(old)
    if head:
        try:
            removedirs(head)
        except OSError:
            pass


def urandom(size):
    return _pxxos.px_urandom(size)


def getppid():
    return _pxxos.px_num(0, 0, 0, 0)


def getegid():
    return _pxxos.px_num(7, 0, 0, 0)


def getpgid(pid):
    return _pxxos.px_num(8, pid, 0, 0)


def getpgrp():
    return _pxxos.px_num(8, 0, 0, 0)


def getsid(pid):
    return _pxxos.px_num(19, pid, 0, 0)


def setsid():
    _pxxos.px_num(9, 0, 0, 0)


def setpgid(pid, pgrp):
    _pxxos.px_num(12, pid, pgrp, 0)


def kill(pid, sig):
    _pxxos.px_num(1, pid, int(sig), 0)


def killpg(pgid, sig):
    _pxxos.px_num(1, -pgid, int(sig), 0)


def nice(increment):
    now = _pxxos.px_num(16, 0, 0, 0)
    if increment:
        _pxxos.px_num(17, now + increment, 0, 0)
        now = _pxxos.px_num(16, 0, 0, 0)
    return now


def umask(mask):
    return _pxxos.px_num(3, mask, 0, 0)


def fork():
    return _pxxos.px_num(4, 0, 0, 0)


def fsync(fd):
    _pxxos.px_num(2, fd, 0, 0)


def fdatasync(fd):
    _pxxos.px_num(14, fd, 0, 0)


def sync():
    _pxxos.px_num(15, 0, 0, 0)


def lseek(fd, position, whence):
    return _pxxos.px_num(5, fd, position, whence)


def dup(fd):
    return _pxxos.px_num(10, fd, 0, 0)


def dup2(fd, fd2, inheritable=True):
    return _pxxos.px_num(6, fd, fd2, 0)


def get_inheritable(fd):
    return _pxxos.px_num(21, fd, 0, 0) & 1 == 0


def set_inheritable(fd, inheritable):
    _pxxos.px_num(22, fd, 0 if inheritable else 1, 0)


def isatty(fd):
    try:
        _pxxos.px_winsize(fd)
        return True
    except OSError:
        return False


def openpty():
    return tuple(_pxxos.px_openpty())


def ttyname(fd):
    if not isatty(fd):
        raise OSError(25, strerror(25))
    return readlink("/proc/self/fd/" + str(fd))


def ctermid():
    return "/dev/tty"


def tcgetpgrp(fd):
    return _pxxos.px_pgrp(fd, -1)


def tcsetpgrp(fd, pg):
    _pxxos.px_pgrp(fd, pg)


class terminal_size:
    def __init__(self, size):
        self.columns, self.lines = size

    def __getitem__(self, i):
        return (self.columns, self.lines)[i]

    def __len__(self):
        return 2

    def __iter__(self):
        return iter((self.columns, self.lines))

    def __eq__(self, other):
        return (self.columns, self.lines) == tuple(other)

    def __repr__(self):
        return "os.terminal_size(columns=%d, lines=%d)" % (self.columns, self.lines)


def get_terminal_size(fd=1):
    return terminal_size(_pxxos.px_winsize(fd))


def strerror(code):
    return _pxxos.px_strerror(code)


def _exit(status):
    """Ends the process at once: nothing is flushed, no atexit function runs."""
    _pxxos.px_num(20, status, 0, 0)


def cpu_count():
    """How many processors the system has on line, or None."""
    import os
    try:
        fd = open("/sys/devices/system/cpu/online", O_RDONLY)
    except OSError:
        return None
    text = os.read(fd, 4096).decode()
    os.close(fd)
    n = 0
    for part in text.strip().split(","):
        a, dash, b = part.partition("-")
        n += int(b) - int(a) + 1 if dash else 1
    return n


# putenv's variables: the value (None: unset) and what os.environ had then, so
# that a later os.environ[name] = value wins.
_putenv = {}


def putenv(name: Any, value: Any):
    name = fsdecode(name)
    _putenv[name] = (fsdecode(value), os.environ.get(name))


def unsetenv(name: Any):
    name = fsdecode(name)
    _putenv[name] = (None, os.environ.get(name))


def _own_env():
    env = {str(k): str(os.environ[k]) for k in os.environ}
    for k in _putenv:
        value, had = _putenv[k]
        if env.get(k) == had:
            if value is not None:
                env[k] = value
            elif k in env:
                del env[k]
    return env


class _Environ(dict):
    """The class of os.environ, for who names it; here that is a dict."""


def _environ_list(env):
    return [str(k) + "=" + str(env[k]) for k in env]


def execve(path: Any, argv, env):
    argv = [_p(a) for a in argv]
    if not argv:
        raise ValueError("execve: argv must not be empty")
    r = _pxxos.px_exec(_p(path), argv, _environ_list(env))
    _pxxos.px_failed(r, "")


def execv(path: Any, argv):
    import os
    execve(path, argv, _own_env())


def get_exec_path(env=None):
    import os
    if env is None:
        env = os.environ
    return env.get("PATH", defpath).split(":")


def _execvpe(file: Any, argv, env):
    import os
    file = _p(file)
    if "/" in file:
        execve(file, argv, env)
    failed = 0
    for folder in get_exec_path(env):
        path = folder + "/" + file if folder else file
        r = _pxxos.px_exec(path, [_p(a) for a in argv], _environ_list(env))
        if r not in (-2, -20) or failed == 0:
            failed = r
    _pxxos.px_failed(failed, "")


def execvp(file: Any, argv):
    import os
    _execvpe(file, argv, _own_env())


def execvpe(file: Any, argv, env):
    _execvpe(file, argv, env)


def execl(path: Any, *argv):
    execv(path, list(argv))


def execlp(file: Any, *argv):
    execvp(file, list(argv))


class _Popen:
    """What popen gives: the text a command writes, or a place to write its input."""

    def __init__(self, command, mode):
        import os
        if mode not in ("r", "w"):
            raise ValueError("invalid mode " + repr(mode))
        self._mode = mode
        self._rest = None
        r, w = os.pipe()
        pid = fork()
        if pid == 0:
            if mode == "r":
                dup2(w, 1)
            else:
                dup2(r, 0)
            os.close(r)
            os.close(w)
            _pxxos.px_exec("/bin/sh", ["sh", "-c", command], _environ_list(_own_env()))
            _exit(127)
        os.close(w if mode == "r" else r)
        self._fd = r if mode == "r" else w
        self._pid = pid

    def _fill(self):
        import os
        if self._rest is None:
            parts = []
            while True:
                b = os.read(self._fd, 65536)
                if not b:
                    break
                parts.append(b)
            self._rest = b"".join(parts).decode()
        return self._rest

    def read(self, size=-1):
        text = self._fill()
        if size is None or size < 0:
            size = len(text)
        self._rest = text[size:]
        return text[:size]

    def readline(self):
        text = self._fill()
        n = text.find("\n") + 1
        return self.read(n if n else -1)

    def readlines(self):
        return self.read().splitlines(True)

    def __iter__(self):
        return iter(self.readlines())

    def write(self, text: str):
        import os
        b = text.encode()
        done = 0
        while done < len(b):
            done += os.write(self._fd, b[done:])
        return len(text)

    def close(self):
        """None if the command ended well, else its wait status."""
        import os
        if self._pid == 0:
            return None
        os.close(self._fd)
        status = waitpid(self._pid, 0)[1]
        self._pid = 0
        return status if status else None

    def __enter__(self):
        return self

    def __exit__(self, a, b, c):
        self.close()
        return False


def popen(cmd, mode="r", buffering=-1):
    import sys
    sys.stdout.flush()
    return _Popen(cmd, mode)


def waitpid(pid, options):
    r = _pxxos.px_wait(pid, options)
    return r[0], r[1]


def wait():
    return waitpid(-1, 0)


def WIFEXITED(status):
    return (status & 127) == 0


def WEXITSTATUS(status):
    return (status >> 8) & 255


def WIFSIGNALED(status):
    return (status & 127) not in (0, 127)


def WTERMSIG(status):
    return status & 127


def waitstatus_to_exitcode(status):
    if WIFEXITED(status):
        return WEXITSTATUS(status)
    if WIFSIGNALED(status):
        return -WTERMSIG(status)
    raise ValueError("invalid wait status: " + str(status))


class uname_result:
    def __init__(self, v):
        self.sysname, self.nodename, self.release, self.version, self.machine = v

    def __getitem__(self, i):
        return (self.sysname, self.nodename, self.release, self.version, self.machine)[i]

    def __len__(self):
        return 5

    def __iter__(self):
        return iter((self.sysname, self.nodename, self.release, self.version, self.machine))

    def __repr__(self):
        return "posix.uname_result(sysname=%r, nodename=%r, release=%r, version=%r, machine=%r)" % (
            self.sysname, self.nodename, self.release, self.version, self.machine)


def uname():
    return uname_result(_pxxos.px_uname())


# The runtime's own functions, to refer to; see mimic_os_path.
def getcwd():
    import os
    return os.getcwd()


def getpid():
    import os
    return os.getpid()


def getenv(key, default=None):
    import os
    return os.getenv(key, default)


def listdir(path: Any = "."):
    import os
    return os.listdir(_p(path))


def remove(path: Any):
    unlink(path)


def rmdir(path: Any):
    import os
    os.rmdir(_p(path))


def mkdir(path: Any, mode=0o777):
    import os
    os.mkdir(_p(path), mode)


def makedirs(name: Any, mode=0o777, exist_ok=False):
    import os
    os.makedirs(_p(name), mode, exist_ok)


def rename(src: Any, dst: Any):
    import os
    os.rename(_p(src), _p(dst))


def replace(src: Any, dst: Any):
    import os
    os.replace(_p(src), _p(dst))


def close(fd):
    import os
    os.close(fd)


def stat(path: Any):
    return stat_result(_pxxos.px_stat(0, _p(path), 0, False))


class _Named:
    """A tuple with names: what the C library's structures become."""
    _title = ""
    _names = ()

    def __init__(self, v):
        self._v = tuple(v)

    def __getitem__(self, i):
        return self._v[i]

    def __len__(self):
        return len(self._v)

    def __iter__(self):
        return iter(self._v)

    def __eq__(self, other):
        return self._v == tuple(other)

    def __repr__(self):
        return self._title + "(" + ", ".join(
            [self._names[i] + "=" + repr(self._v[i]) for i in range(len(self._v))]) + ")"


class statvfs_result(_Named):
    _title = "os.statvfs_result"
    _names = ("f_bsize", "f_frsize", "f_blocks", "f_bfree", "f_bavail", "f_files", "f_ffree",
              "f_favail", "f_flag", "f_namemax")

    def __init__(self, v):
        self.f_bsize, self.f_frsize, self.f_blocks, self.f_bfree, self.f_bavail, self.f_files, \
            self.f_ffree, self.f_flag, self.f_namemax, self.f_fsid = v
        self.f_favail = self.f_ffree
        self._v = (self.f_bsize, self.f_frsize, self.f_blocks, self.f_bfree, self.f_bavail,
                   self.f_files, self.f_ffree, self.f_favail, self.f_flag, self.f_namemax)


def statvfs(path: Any):
    if isinstance(path, int):
        return statvfs_result(_pxxos.px_statvfs("", int(path)))
    return statvfs_result(_pxxos.px_statvfs(_p(path), -1))


def fstatvfs(fd):
    return statvfs_result(_pxxos.px_statvfs("", fd))


class times_result(_Named):
    _title = "posix.times_result"
    _names = ("user", "system", "children_user", "children_system", "elapsed")

    def __init__(self, v):
        self.user, self.system, self.children_user, self.children_system, self.elapsed = v
        self._v = tuple(v)


def times():
    return times_result([t / 100 for t in _pxxos.px_times()])


def fdopen(fd, mode="r", buffering=-1, encoding: Any = None, errors: Any = None, newline: Any = None, closefd=True):
    if not closefd:
        fd = dup(fd)
    if not isinstance(fd, int):
        raise TypeError("invalid fd type (%s, expected integer)" % type(fd).__name__)
    return _pxxos.px_fdopen(fd, mode, encoding, errors, newline)


def pread(fd, n, offset):
    return _pxxos.px_pread(fd, n, offset)


def pwrite(fd, data, offset):
    return _pxxos.px_pwrite(fd, bytes(data), offset)


def sendfile(out_fd, in_fd, offset, count):
    return _pxxos.px_sendfile(out_fd, in_fd, -1 if offset is None else offset, count)


def getrandom(size, flags=0):
    return _pxxos.px_urandom(size)


def getgroups():
    return _pxxos.px_groups()


def getlogin():
    import pwd
    with io.open("/proc/self/loginuid") as f:
        uid = int(f.read())
    if uid == 4294967295:
        raise OSError(6, "No such device or address")
    return pwd.getpwuid(uid).pw_name


def getloadavg():
    with io.open("/proc/loadavg") as f:
        a = f.read().split()
    return float(a[0]), float(a[1]), float(a[2])


def getpriority(which, who):
    return _pxxos.px_priority(which, who)


def setpriority(which, who, priority):
    _pxxos.px_setpriority(which, who, priority)


def sched_yield():
    _pxxos.px_yield()


def sched_getaffinity(pid):
    return set(_pxxos.px_affinity(pid))


def process_cpu_count():
    return len(_pxxos.px_affinity(0))


sysconf_names = {
    "SC_ARG_MAX": 0, "SC_CHILD_MAX": 1, "SC_CLK_TCK": 2, "SC_NGROUPS_MAX": 3, "SC_OPEN_MAX": 4,
    "SC_PAGESIZE": 30, "SC_PAGE_SIZE": 30, "SC_NPROCESSORS_CONF": 83, "SC_NPROCESSORS_ONLN": 84,
    "SC_PHYS_PAGES": 85, "SC_AVPHYS_PAGES": 86,
}


def _limit(text):
    with io.open("/proc/self/limits") as f:
        for line in f.read().split("\n"):
            if line.startswith(text):
                soft = line[len(text):].split()[0]
                return -1 if soft == "unlimited" else int(soft)
    return -1


def _meminfo(key):
    with io.open("/proc/meminfo") as f:
        for line in f.read().split("\n"):
            if line.startswith(key):
                return int(line.split()[1]) * 1024 // 4096
    return -1


def sysconf(name: Any):
    if isinstance(name, str):
        if name not in sysconf_names:
            raise ValueError("unrecognized configuration name")
        name = sysconf_names[name]
    if name == 0:
        stack = _limit("Max stack size")
        return max(stack // 4, 131072) if stack > 0 else 4611686018427387903
    if name == 1:
        return _limit("Max processes")
    if name == 2:
        return 100
    if name == 3:
        return 65536
    if name == 4:
        return _limit("Max open files")
    if name == 30:
        return 4096
    if name == 83 or name == 84:
        return cpu_count()
    if name == 85:
        return _meminfo("MemTotal:")
    if name == 86:
        return _meminfo("MemFree:")
    raise OSError(22, "Invalid argument")
