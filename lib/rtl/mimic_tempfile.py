# SPDX-License-Identifier: 0BSD
"""Temporary files and directories."""
import atexit
import errno
import io
import os
from typing import Any

template = "tmp"
tempdir: Any = None
TMP_MAX = 10000

_LETTERS = "abcdefghijklmnopqrstuvwxyz0123456789_"

# What to remove when the program ends: a file or directory that nobody closed.
_left = {}


def _clean_up():
    for path in list(_left):
        if _left[path]:
            _remove_tree(path)
        else:
            _unlink(path)
    _left.clear()


def _unlink(path):
    try:
        os.unlink(path)
    except OSError:
        pass


def _remove_tree(path):
    try:
        _remove(path, True)
    except OSError:
        pass


def _remove(path, ignore):
    """Remove a directory and what it holds; links in it are not followed."""
    try:
        os.chmod(path, 0o700)
        for e in list(os.scandir(path)):
            if e.is_dir(follow_symlinks=False):
                _remove(e.path, ignore)
            else:
                os.unlink(e.path)
        os.rmdir(path)
    except OSError:
        if not ignore:
            raise


def _keep_track(path, is_dir):
    if not _left:
        atexit.register(_clean_up)
    _left[path] = is_dir


def _random_name():
    return "".join([_LETTERS[b % 37] for b in os.urandom(8)])


def _usable(path):
    return bool(path) and os.path.isdir(path) and os.access(path, 3)


def gettempprefix():
    return template


def gettempdir():
    global tempdir
    if tempdir is None:
        for path in (os.getenv("TMPDIR"), os.getenv("TEMP"), os.getenv("TMP"), "/tmp", "/var/tmp",
                     "/usr/tmp", os.getcwd()):
            if _usable(path):
                tempdir = os.path.abspath(path)
                break
        else:
            raise FileNotFoundError(errno.ENOENT, "No usable temporary directory found in "
                                    "['/tmp', '/var/tmp', '/usr/tmp', %r]" % os.getcwd())
    return os.fspath(tempdir)


def gettempdirb():
    return os.fsencode(gettempdir())


def gettempprefixb():
    return os.fsencode(gettempprefix())


def _parts(suffix: Any, prefix: Any, dir: Any):
    return ("" if suffix is None else os.fsdecode(suffix), template if prefix is None else os.fsdecode(prefix),
            gettempdir() if dir is None else os.fsdecode(dir))


def _create(suffix: Any, prefix: Any, dir: Any):
    """A new file, open for reading and writing: its descriptor and its path."""
    suffix, prefix, folder = _parts(suffix, prefix, dir)
    for i in range(TMP_MAX):
        path = os.path.join(folder, prefix + _random_name() + suffix)
        try:
            fd = os.open(path, os.O_RDWR | os.O_CREAT | os.O_EXCL | os.O_NOFOLLOW | os.O_CLOEXEC, 0o600)
        except FileExistsError:
            continue
        return fd, os.path.abspath(path)
    raise FileExistsError(errno.EEXIST, "No usable temporary file name found")


def mkstemp(suffix=None, prefix=None, dir=None, text=False):
    return _create(suffix, prefix, dir)


def mkdtemp(suffix=None, prefix=None, dir=None) -> str:
    suffix, prefix, folder = _parts(suffix, prefix, dir)
    for i in range(TMP_MAX):
        path = os.path.join(folder, prefix + _random_name() + suffix)
        try:
            os.mkdir(path, 0o700)
        except FileExistsError:
            continue
        return os.path.abspath(path)
    raise FileExistsError(errno.EEXIST, "No usable temporary directory name found")


def mktemp(suffix="", prefix=template, dir=None) -> str:
    folder = gettempdir() if dir is None else os.fsdecode(dir)
    for i in range(TMP_MAX):
        path = os.path.join(folder, prefix + _random_name() + suffix)
        if not os.path.lexists(path):
            return os.path.abspath(path)
    raise FileExistsError(errno.EEXIST, "No usable temporary filename found")


class _TemporaryFileWrapper:
    """An open file with a name, removed when it is closed."""

    def __init__(self, file: Any, name, delete=True, delete_on_close=True):
        self.file = file
        self.name = name
        self.delete = delete
        self._on_close = delete_on_close
        self._gone = False
        if delete:
            _keep_track(name, False)

    @property
    def closed(self):
        return self.file.closed

    def read(self, size=-1) -> Any:
        return self.file.read() if size is None or size < 0 else self.file.read(size)

    def readline(self) -> Any:
        return self.file.readline()

    def readlines(self) -> Any:
        return self.file.readlines()

    def write(self, data: Any):
        return self.file.write(data)

    def writelines(self, lines: Any):
        for line in lines:
            self.file.write(line)

    def seek(self, pos, whence=0):
        return self.file.seek(pos, whence)

    def tell(self):
        return self.file.tell()

    def truncate(self, size=None):
        return self.file.truncate() if size is None else self.file.truncate(size)

    def flush(self):
        self.file.flush()

    def fileno(self):
        return self.file.fileno()

    def isatty(self):
        return False

    def readable(self):
        return True

    def writable(self):
        return True

    def seekable(self):
        return True

    def __iter__(self) -> Any:
        while True:
            line = self.file.readline()
            if not line:
                return
            yield line

    def _remove(self):
        if self.delete and not self._gone:
            self._gone = True
            _left.pop(self.name, None)
            os.unlink(self.name)

    def close(self):
        if not self.file.closed:
            self.file.close()
            if self._on_close:
                self._remove()

    def __enter__(self) -> Any:
        return self

    def __exit__(self, a: Any, b: Any, c: Any):
        self.close()
        self._remove()
        return False


def _open(mode, encoding: Any, errors: Any, newline: Any, suffix: Any, prefix: Any, dir: Any):
    fd, path = _create(suffix, prefix, dir)
    try:
        return os.fdopen(fd, mode, -1, encoding, errors, newline), path
    except BaseException:
        os.close(fd)
        _unlink(path)
        raise


def NamedTemporaryFile(mode="w+b", buffering=-1, encoding: Any = None, newline: Any = None, suffix=None,
                       prefix=None, dir=None, delete=True, *, errors: Any = None,
                       delete_on_close=True) -> _TemporaryFileWrapper:
    f, path = _open(mode, encoding, errors, newline, suffix, prefix, dir)
    return _TemporaryFileWrapper(f, path, delete, delete_on_close)


def TemporaryFile(mode="w+b", buffering=-1, encoding: Any = None, newline: Any = None, suffix=None, prefix=None,
                  dir=None, *, errors: Any = None) -> Any:
    f, path = _open(mode, encoding, errors, newline, suffix, prefix, dir)
    os.unlink(path)
    return f


class SpooledTemporaryFile:
    """Kept in memory until it grows past max_size or its descriptor is asked for."""

    def __init__(self, max_size=0, mode="w+b", buffering=-1, encoding: Any = None, newline: Any = None,
                 suffix=None, prefix=None, dir=None, *, errors: Any = None):
        self._max_size = max_size
        self.mode = mode
        self._rolled = False
        self._where = (suffix, prefix, dir)
        self._file: Any = io.BytesIO() if "b" in mode else io.StringIO()

    def rollover(self):
        if self._rolled:
            return
        old = self._file
        suffix, prefix, folder = self._where
        new = TemporaryFile(self.mode, suffix=suffix, prefix=prefix, dir=folder)
        pos = old.tell()
        new.write(old.getvalue())
        new.seek(pos)
        self._file = new
        self._rolled = True

    def _check(self):
        if self._max_size and not self._rolled and self._file.tell() > self._max_size:
            self.rollover()

    @property
    def closed(self):
        return self._file.closed

    @property
    def name(self):
        return None

    def write(self, data: Any):
        n = self._file.write(data)
        self._check()
        return n

    def writelines(self, lines: Any):
        for line in lines:
            self._file.write(line)
        self._check()

    def read(self, size=-1) -> Any:
        return self._file.read() if size is None or size < 0 else self._file.read(size)

    def readline(self) -> Any:
        return self._file.readline()

    def readlines(self) -> Any:
        return self._file.readlines()

    def __iter__(self) -> Any:
        return iter(self._file.readlines())

    def seek(self, pos, whence=0):
        return self._file.seek(pos, whence)

    def tell(self):
        return self._file.tell()

    def truncate(self, size=None):
        return self._file.truncate() if size is None else self._file.truncate(size)

    def flush(self):
        self._file.flush()

    def fileno(self):
        self.rollover()
        return self._file.fileno()

    def close(self):
        self._file.close()

    def __enter__(self) -> Any:
        return self

    def __exit__(self, a: Any, b: Any, c: Any):
        self.close()
        return False


class TemporaryDirectory:
    """A directory that goes, with all in it, at the end of the with block."""

    def __init__(self, suffix=None, prefix=None, dir=None, ignore_cleanup_errors=False, *,
                 delete=True):
        self.name = mkdtemp(suffix, prefix, dir)
        self._delete = delete
        self._ignore = ignore_cleanup_errors
        if delete:
            _keep_track(self.name, True)

    def __repr__(self):
        return "<TemporaryDirectory %r>" % (self.name,)

    def __enter__(self) -> str:
        return self.name

    def __exit__(self, a: Any, b: Any, c: Any):
        if self._delete:
            self.cleanup()
        return False

    def cleanup(self):
        _left.pop(self.name, None)
        if os.path.lexists(self.name):
            _remove(self.name, self._ignore)
