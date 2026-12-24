# SPDX-License-Identifier: 0BSD
# shutil: copying, moving and removing files and trees.
# Written from the documented behaviour of Python's shutil.
# Not here: make_archive, unpack_archive and the formats' registry.
import fnmatch
import os
import stat

COPY_BUFSIZE = 256 * 1024


class Error(OSError):
    """What went wrong in a tree, as a list of (source, target, reason)."""


class SameFileError(Error):
    """Source and target are one file."""


class SpecialFileError(OSError):
    """The file is of a kind that is not copied, such as a named pipe."""


class ReadError(OSError):
    """An archive cannot be read."""


def copyfileobj(fsrc: Any, fdst: Any, length=0):
    """Copy what is left of fsrc to fdst."""
    if not length:
        length = COPY_BUFSIZE
    while True:
        data = fsrc.read(length)
        if not data:
            break
        fdst.write(data)


def _same(src, dst):
    try:
        return os.path.samefile(src, dst)
    except OSError:
        return False


def copyfile(src: Any, dst: Any, *, follow_symlinks=True):
    """Copy the contents of a file; the answer is dst."""
    source = os.fspath(src)
    target = os.fspath(dst)
    if _same(source, target):
        raise SameFileError("%r and %r are the same file" % (src, dst))
    for name in (source, target):
        try:
            mode = os.stat(name).st_mode
        except OSError:
            continue
        if stat.S_ISFIFO(mode):
            raise SpecialFileError("`%s` is a named pipe" % name)
    if not follow_symlinks and os.path.islink(source):
        os.symlink(os.readlink(source), target)
        return dst
    with open(source, "rb") as fsrc:
        try:
            fdst = open(target, "wb")
        except IsADirectoryError as e:
            if not os.path.exists(target):
                raise FileNotFoundError("Directory does not exist: %s" % target) from e
            raise
        with fdst:
            copyfileobj(fsrc, fdst)
    return dst


def copymode(src: Any, dst: Any, *, follow_symlinks=True):
    """Copy the permission bits."""
    source = os.fspath(src)
    target = os.fspath(dst)
    if not follow_symlinks and os.path.islink(source) and os.path.islink(target):
        return
    os.chmod(target, stat.S_IMODE(os.stat(source).st_mode))


def copystat(src: Any, dst: Any, *, follow_symlinks=True):
    """Copy the permission bits and the times."""
    source = os.fspath(src)
    target = os.fspath(dst)
    if not follow_symlinks and os.path.islink(source) and os.path.islink(target):
        # a link's own times and mode stay as they are
        return
    st = os.stat(source)
    os.utime(target, ns=(st.st_atime_ns, st.st_mtime_ns))
    os.chmod(target, stat.S_IMODE(st.st_mode))


def _into(src, dst):
    """dst, or the file named like src in it when it is a directory."""
    target = os.fspath(dst)
    if os.path.isdir(target):
        return os.path.join(target, os.path.basename(os.fspath(src)))
    return dst


def copy(src: Any, dst: Any, *, follow_symlinks=True):
    """Copy a file and its mode; dst may be a directory."""
    dst = _into(src, dst)
    copyfile(src, dst, follow_symlinks=follow_symlinks)
    copymode(src, dst, follow_symlinks=follow_symlinks)
    return dst


def copy2(src: Any, dst: Any, *, follow_symlinks=True):
    """Copy a file, its mode and its times; dst may be a directory."""
    dst = _into(src, dst)
    copyfile(src, dst, follow_symlinks=follow_symlinks)
    copystat(src, dst, follow_symlinks=follow_symlinks)
    return dst


def ignore_patterns(*patterns):
    """An ignore function for copytree, from shell patterns."""
    def ignore(path, names):
        out = set()
        for pattern in patterns:
            for name in fnmatch.filter(names, pattern):
                out.add(name)
        return out
    return ignore


def copytree(src: Any, dst: Any, symlinks=False, ignore: Any = None, copy_function: Any = None,
             ignore_dangling_symlinks=False, dirs_exist_ok=False):
    """Copy a tree of files; the answer is dst."""
    top = os.fspath(src)
    target = os.fspath(dst)
    names = os.listdir(top)
    skip = set()
    if ignore is not None:
        skip = set(ignore(top, list(names)))
    os.makedirs(target, exist_ok=dirs_exist_ok)
    errors = []
    for name in names:
        if name in skip:
            continue
        one = os.path.join(top, name)
        two = os.path.join(target, name)
        try:
            if os.path.islink(one):
                goes = os.readlink(one)
                if symlinks:
                    os.symlink(goes, two)
                    copystat(one, two, follow_symlinks=False)
                    continue
                if not os.path.exists(one) and ignore_dangling_symlinks:
                    continue
            if os.path.isdir(one):
                copytree(one, two, symlinks, ignore, copy_function, ignore_dangling_symlinks, dirs_exist_ok)
            elif copy_function is None:
                copy2(one, two)
            else:
                copy_function(one, two)
        except Error as e:
            errors.extend(e.args[0])
        except OSError as e:
            errors.append((one, two, str(e)))
    try:
        copystat(top, target)
    except OSError as e:
        errors.append((top, target, str(e)))
    if errors:
        raise Error(errors)
    return dst


def _failed(what, path, e, onerror: Any, onexc: Any, quiet):
    """Tell the caller of rmtree, or raise."""
    if onexc is not None:
        onexc(what, path, e)
    elif onerror is not None:
        onerror(what, path, (type(e), e, None))
    elif not quiet:
        raise e


def _remove_tree(path, onerror: Any, onexc: Any, quiet):
    names = []
    try:
        names = os.listdir(path)
    except OSError as e:
        _failed(os.listdir, path, e, onerror, onexc, quiet)
    for name in names:
        one = os.path.join(path, name)
        # a link to a directory is a link: what it points at stays
        isdir = False
        try:
            isdir = stat.S_ISDIR(os.lstat(one).st_mode)
        except OSError:
            isdir = False
        if isdir:
            _remove_tree(one, onerror, onexc, quiet)
            continue
        try:
            os.unlink(one)
        except FileNotFoundError:
            continue
        except OSError as e:
            _failed(os.unlink, one, e, onerror, onexc, quiet)
    try:
        os.rmdir(path)
    except OSError as e:
        _failed(os.rmdir, path, e, onerror, onexc, quiet)


def rmtree(path: Any, ignore_errors=False, onerror: Any = None, *, onexc: Any = None):
    """Remove a directory and everything in it."""
    top = os.fspath(path)
    quiet = ignore_errors
    if ignore_errors:
        onerror = None
        onexc = None
    try:
        st = os.lstat(top)
    except OSError as e:
        _failed(os.lstat, top, e, onerror, onexc, quiet)
        return
    if stat.S_ISLNK(st.st_mode):
        _failed(os.path.islink, top, OSError("Cannot call rmtree on a symbolic link"), onerror, onexc, quiet)
        return
    if not stat.S_ISDIR(st.st_mode):
        _failed(os.scandir, top, NotADirectoryError(20, "Not a directory", top), onerror, onexc, quiet)
        return
    _remove_tree(top, onerror, onexc, quiet)


def _inside(src, dst):
    """Is dst below src?"""
    src = os.path.abspath(src)
    dst = os.path.abspath(dst)
    if not src.endswith("/"):
        src += "/"
    if not dst.endswith("/"):
        dst += "/"
    return dst.startswith(src)


def move(src: Any, dst: Any, copy_function: Any = None):
    """Move a file or a tree, also to another file system; the answer is where it went."""
    source = os.fspath(src)
    target = os.fspath(dst)
    real = target
    if os.path.isdir(target):
        if _same(source, target) and not os.path.islink(source):
            # only the letter case of the name changes
            os.rename(source, target)
            return target
        real = os.path.join(target, os.path.basename(source.rstrip("/")))
        if os.path.exists(real):
            raise Error("Destination path '%s' already exists" % real)
    try:
        os.rename(source, real)
        return real
    except OSError:
        pass
    if os.path.islink(source):
        os.symlink(os.readlink(source), real)
        os.unlink(source)
    elif os.path.isdir(source):
        if _inside(source, target):
            raise Error("Cannot move a directory '%s' into itself '%s'." % (source, target))
        copytree(source, real, True, None, copy_function)
        rmtree(source)
    else:
        if copy_function is None:
            copy2(source, real)
        else:
            copy_function(source, real)
        os.unlink(source)
    return real


def _account(name, path):
    """The number behind a user's or a group's name."""
    with open(path) as f:
        for line in f:
            parts = line.split(":")
            if len(parts) > 2 and parts[0] == name:
                return int(parts[2])
    return None


def chown(path: Any, user: Any = None, group: Any = None):
    """Change a file's owner, by name or number."""
    if user is None and group is None:
        raise ValueError("user and/or group must be set")
    uid = -1
    gid = -1
    if isinstance(user, str):
        uid = _account(user, "/etc/passwd")
        if uid is None:
            raise LookupError("no such user: %r" % (user,))
    elif user is not None:
        uid = user
    if isinstance(group, str):
        gid = _account(group, "/etc/group")
        if gid is None:
            raise LookupError("no such group: %r" % (group,))
    elif group is not None:
        gid = group
    os.chown(path, uid, gid)


def _runs(path, mode):
    return os.path.exists(path) and os.access(path, mode) and not os.path.isdir(path)


def which(cmd: Any, mode=1, path: Any = None):
    """The program cmd names, found along the PATH, or None."""
    name = os.fspath(cmd)
    if os.path.dirname(name):
        if _runs(name, mode):
            return name
        return None
    if path is None:
        path = os.environ.get("PATH", None)
        if path is None:
            path = "/bin:/usr/bin"
    if not path:
        return None
    seen = set()
    for folder in os.fspath(path).split(":"):
        if folder in seen:
            continue
        seen.add(folder)
        full = os.path.join(folder, name)
        if _runs(full, mode):
            return full
    return None


def _env_size(name):
    try:
        return int(os.environ.get(name, "0"))
    except ValueError:
        return 0


def get_terminal_size(fallback=(80, 24)):
    """The terminal's columns and lines: COLUMNS and LINES, the terminal, fallback."""
    columns = _env_size("COLUMNS")
    lines = _env_size("LINES")
    if columns <= 0 or lines <= 0:
        try:
            size = os.get_terminal_size(1)
            wide = size.columns
            high = size.lines
        except (OSError, ValueError):
            wide = 0
            high = 0
        if columns <= 0:
            columns = wide or fallback[0]
        if lines <= 0:
            lines = high or fallback[1]
    return os.terminal_size((columns, lines))


class _Usage:
    def __init__(self, total, used, free):
        self.total = total
        self.used = used
        self.free = free

    def __getitem__(self, i):
        return (self.total, self.used, self.free)[i]

    def __len__(self):
        return 3

    def __iter__(self):
        return iter((self.total, self.used, self.free))

    def __repr__(self):
        return "usage(total=%d, used=%d, free=%d)" % (self.total, self.used, self.free)


def disk_usage(path: Any):
    st = os.statvfs(path)
    return _Usage(st.f_blocks * st.f_frsize, (st.f_blocks - st.f_bfree) * st.f_frsize,
                  st.f_bavail * st.f_frsize)
