# SPDX-License-Identifier: 0BSD
"""pathlib for Nil Python: paths as objects, on a POSIX system.

PurePosixPath and PosixPath are PurePath and Path. PureWindowsPath is there, the
WindowsPath of a system that has it is not.
"""
import errno
import fnmatch
import io
import os
import stat as _stat
from typing import Any


class UnsupportedOperation(NotImplementedError):
    pass


def _joined(segments):
    text = ""
    for s in segments:
        if isinstance(s, PureWindowsPath):
            s = s.as_posix()
        if not isinstance(s, str):
            kind = type(s).__name__
            if hasattr(s, "__fspath__"):
                s = os.fspath(s)
                kind = type(s).__name__
            if not isinstance(s, str):
                raise TypeError("argument should be a str or an os.PathLike object where __fspath__ "
                                "returns a str, not %r" % (kind,))
        if s[:1] == "/" or not text:
            text = s
        elif s:
            text = text + s if text[-1:] == "/" else text + "/" + s
    return text


def _normal(text: str):
    if not text:
        return "."
    if "//" not in text and "/." not in text and text[:1] != "." and (text[-1:] != "/" or text == "/"):
        return text
    root = ""
    if text[:1] == "/":
        root = "//" if text[:2] == "//" and text[2:3] != "/" else "/"
    return (root + "/".join([p for p in text.split("/") if p and p != "."])) or "."


_URI_SAFE = "/ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_.-~"


def _is_hex(b):
    return len(b) == 2 and all([c in b"0123456789abcdefABCDEF" for c in b])


class PurePath:
    """A path that is only text."""

    def __init__(self, *segments):
        self._str = _normal(_joined(segments))

    def with_segments(self, *segments) -> Any:
        return type(self)(*segments)

    def _new(self, text) -> Any:
        return self.with_segments(text)

    def __str__(self):
        return self._str

    def __fspath__(self):
        return self._str

    def __repr__(self):
        return "%s(%r)" % (self._kind(), self._str)

    def _kind(self):
        n = type(self).__name__
        return {"PurePath": "PurePosixPath", "Path": "PosixPath"}.get(n, n)

    def as_posix(self):
        return self._str

    def __bytes__(self):
        return os.fsencode(self._str)

    def __hash__(self):
        return hash(self._str)

    def __eq__(self, other: Any):
        if not isinstance(other, PurePath) or isinstance(other, PureWindowsPath):
            return NotImplemented
        return self._str == str(other)

    def __lt__(self, other: Any):
        if not isinstance(other, PurePath):
            return NotImplemented
        return self._str.split("/") < str(other).split("/")

    def __le__(self, other: Any):
        if not isinstance(other, PurePath):
            return NotImplemented
        return self._str.split("/") <= str(other).split("/")

    def __gt__(self, other: Any):
        if not isinstance(other, PurePath):
            return NotImplemented
        return self._str.split("/") > str(other).split("/")

    def __ge__(self, other: Any):
        if not isinstance(other, PurePath):
            return NotImplemented
        return self._str.split("/") >= str(other).split("/")

    def __truediv__(self, key: Any) -> Any:
        if not isinstance(key, (str, PurePath)) and not hasattr(key, "__fspath__"):
            return NotImplemented
        return self.with_segments(self._str, key)

    def __rtruediv__(self, key: Any) -> Any:
        return self.with_segments(key, self._str)

    def joinpath(self, *segments) -> Any:
        return self.with_segments(self._str, *segments)

    @property
    def drive(self):
        return ""

    @property
    def root(self):
        s = self._str
        if s[:1] != "/":
            return ""
        return "//" if s[:2] == "//" else "/"

    @property
    def anchor(self):
        return self.root

    def _tail(self):
        s = self._str
        if s == ".":
            return []
        s = s.lstrip("/") if s[:1] == "/" else s
        return s.split("/") if s else []

    @property
    def parts(self):
        root = self.root
        return tuple(([root] if root else []) + self._tail())

    @property
    def name(self):
        s = self._str
        if s == ".":
            return ""
        return s[s.rfind("/") + 1:]

    @property
    def suffix(self):
        n = self.name.lstrip(".")
        i = n.rfind(".")
        return n[i:] if i >= 0 else ""

    @property
    def suffixes(self):
        return ["." + e for e in self.name.lstrip(".").split(".")[1:]]

    @property
    def stem(self):
        n = self.name
        s = self.suffix
        return n[:len(n) - len(s)] if s else n

    @property
    def parent(self) -> Any:
        s = self._str
        i = s.rfind("/")
        if i < 0:
            return self._new("")
        root = self.root
        if i < len(root):
            return self if s == root else self._new(root)
        return self._new(s[:i])

    @property
    def parents(self):
        out = []
        p = self
        while True:
            q = p.parent
            if str(q) == str(p):
                return tuple(out)
            out.append(q)
            p = q

    def is_absolute(self):
        return self._str[:1] == "/"

    def with_name(self, name) -> Any:
        if not name or "/" in name or name == ".":
            raise ValueError("Invalid name %r" % (name,))
        old = self.name
        if not old:
            raise ValueError("%r has an empty name" % (self,))
        return self._new(self._str[:len(self._str) - len(old)] + name)

    def with_stem(self, stem) -> Any:
        suffix = self.suffix
        if not suffix:
            return self.with_name(stem)
        if not stem:
            raise ValueError("%r has a non-empty suffix" % (self,))
        return self.with_name(stem + suffix)

    def with_suffix(self, suffix) -> Any:
        stem = self.stem
        if not stem:
            raise ValueError("%r has an empty name" % (self,))
        if suffix and suffix[:1] != ".":
            raise ValueError("Invalid suffix %r" % (suffix,))
        return self.with_name(stem + suffix)

    def relative_to(self, other: Any, *, walk_up=False) -> Any:
        if not isinstance(other, PurePath):
            other = self.with_segments(other)
        a = list(self.parts)
        b = list(other.parts)
        up = 0
        while a[:len(b)] != b:
            if not walk_up:
                raise ValueError("%r is not in the subpath of %r" % (self._str, str(other)))
            if not b or (len(b) == 1 and b[0][:1] == "/"):
                raise ValueError("%r and %r have different anchors" % (self._str, str(other)))
            if b[-1] == "..":
                raise ValueError("'..' segment in %r cannot be walked" % (str(other),))
            b.pop()
            up += 1
        return self._new("/".join([".."] * up + a[len(b):]))

    def is_relative_to(self, other: Any):
        if not isinstance(other, PurePath):
            other = self.with_segments(other)
        b = list(other.parts)
        return list(self.parts)[:len(b)] == b

    def as_uri(self):
        if not self.is_absolute():
            raise ValueError("relative paths can't be expressed as file URIs")
        return "file://" + "".join([chr(b) if chr(b) in _URI_SAFE else "%%%02X" % b
                                    for b in os.fsencode(self._str)])

    def match(self, path_pattern: Any, *, case_sensitive: Any = None):
        pattern = path_pattern if isinstance(path_pattern, PurePath) else self.with_segments(path_pattern)
        want = pattern._tail()
        if not want and not pattern.root:
            raise ValueError("empty pattern")
        have = self._tail()
        if pattern.root:
            if pattern.root != self.root or len(want) != len(have):
                return False
        elif len(want) > len(have):
            return False
        have = have[len(have) - len(want):]
        for i in range(len(want)):
            if not _fits(have[i], "*" if want[i] == "**" else want[i], case_sensitive):
                return False
        return True

    def full_match(self, pattern: Any, *, case_sensitive: Any = None):
        if not isinstance(pattern, PurePath):
            pattern = self.with_segments(pattern)
        if pattern.root != self.root:
            return False
        return _full(self._tail(), pattern._tail(), case_sensitive)


def _fits(name, pattern, case_sensitive: Any):
    if case_sensitive is False:
        return fnmatch.fnmatchcase(name.lower(), pattern.lower())
    return fnmatch.fnmatchcase(name, pattern)


def _full(have, want, case_sensitive: Any):
    if not want:
        return not have
    if want[0] == "**":
        for i in range(len(have) + 1):
            if _full(have[i:], want[1:], case_sensitive):
                return True
        return False
    return len(have) > 0 and _fits(have[0], want[0], case_sensitive) and \
        _full(have[1:], want[1:], case_sensitive)


_GONE = (errno.ENOENT, errno.ENOTDIR, errno.EBADF, errno.ELOOP)


class Path(PurePath):
    """A path on the disk."""

    @classmethod
    def cwd(cls) -> Any:
        return cls(os.getcwd())

    @classmethod
    def home(cls) -> Any:
        h = os.path.expanduser("~")
        if h == "~":
            raise RuntimeError("Could not determine home directory.")
        return cls(h)

    @classmethod
    def from_uri(cls, uri) -> Any:
        if uri[:5] != "file:":
            raise ValueError("URI does not start with 'file:': %r" % (uri,))
        path = uri[5:]
        if path[:12] == "//localhost/":
            path = path[11:]
        elif path[:3] == "///":
            path = path[2:]
        if path[:1] != "/":
            raise ValueError("URI is not absolute: %r" % (uri,))
        out = bytearray()
        raw = os.fsencode(path)
        i = 0
        while i < len(raw):
            if raw[i] == 37 and _is_hex(raw[i + 1:i + 3]):
                out.append(int(raw[i + 1:i + 3], 16))
                i += 3
            else:
                out.append(raw[i])
                i += 1
        return cls(os.fsdecode(bytes(out)))

    def stat(self, *, follow_symlinks=True) -> Any:
        return os.stat(self._str) if follow_symlinks else os.lstat(self._str)

    def lstat(self) -> Any:
        return os.lstat(self._str)

    def _mode(self, follow):
        try:
            return self.stat(follow_symlinks=follow).st_mode
        except OSError as e:
            if e.errno in _GONE:
                return 0
            raise
        except ValueError:
            return 0

    def exists(self, *, follow_symlinks=True):
        return self._mode(follow_symlinks) != 0

    def is_dir(self, *, follow_symlinks=True):
        return _stat.S_ISDIR(self._mode(follow_symlinks))

    def is_file(self, *, follow_symlinks=True):
        return _stat.S_ISREG(self._mode(follow_symlinks))

    def is_symlink(self):
        return _stat.S_ISLNK(self._mode(False))

    def is_block_device(self):
        return _stat.S_ISBLK(self._mode(True))

    def is_char_device(self):
        return _stat.S_ISCHR(self._mode(True))

    def is_fifo(self):
        return _stat.S_ISFIFO(self._mode(True))

    def is_socket(self):
        return _stat.S_ISSOCK(self._mode(True))

    def is_junction(self):
        return False

    def is_mount(self):
        return os.path.ismount(self._str)

    def samefile(self, other_path: Any):
        a = self.stat()
        b = os.stat(other_path)
        return a.st_ino == b.st_ino and a.st_dev == b.st_dev

    def open(self, mode="r", buffering=-1, encoding=None, errors: Any = None, newline=None) -> Any:
        if errors == "replace":
            return io.open(self._str, mode, errors="replace")
        return io.open(self._str, mode)

    def read_text(self, encoding=None, errors: Any = None, newline=None) -> str:
        with io.open(self._str, "rb") as f:
            data = f.read()
        return data.decode(encoding or "utf-8", errors or "strict").replace("\r\n", "\n").replace("\r", "\n")

    def read_bytes(self) -> bytes:
        with io.open(self._str, "rb") as f:
            return f.read()

    def write_text(self, data, encoding=None, errors: Any = None, newline=None):
        if not isinstance(data, str):
            raise TypeError("data must be str, not %s" % type(data).__name__)
        out = data.encode(encoding or "utf-8", errors or "strict")
        with io.open(self._str, "wb") as f:
            f.write(out)
        return len(data)

    def write_bytes(self, data):
        with io.open(self._str, "wb") as f:
            return f.write(data)

    def iterdir(self) -> Any:
        base = "" if self._str == "." else self._str
        names = os.listdir(self._str)
        return iter([self.with_segments(base, n) for n in names])

    def _glob(self, pattern: Any, case_sensitive: Any, follow):
        text = os.fspath(pattern)
        if text[:1] == "/":
            raise NotImplementedError("Non-relative patterns are unsupported")
        parts = [p for p in text.split("/") if p and p != "."]
        if not parts:
            raise ValueError("Unacceptable pattern: %r" % (text,))
        only_dirs = text[-1:] == "/"
        out = []
        seen = {}
        base = "" if self._str == "." else self._str
        _walk_glob(base, parts, 0, case_sensitive, follow, only_dirs, out, seen)
        return iter([self._new(s) for s in out])

    def glob(self, pattern: Any, *, case_sensitive: Any = None, recurse_symlinks=False) -> Any:
        return self._glob(pattern, case_sensitive, recurse_symlinks)

    def rglob(self, pattern: Any, *, case_sensitive: Any = None, recurse_symlinks=False) -> Any:
        text = os.fspath(pattern)
        return self._glob("**/" + text, case_sensitive, recurse_symlinks)

    def walk(self, top_down=True, on_error: Any = None, follow_symlinks=False) -> Any:
        for root, dirs, files in os.walk(self._str, top_down, on_error, follow_symlinks):
            yield self._new(root), dirs, files

    def absolute(self) -> Any:
        if self.is_absolute():
            return self
        return self.with_segments(os.getcwd(), self._str)

    def resolve(self, strict=False) -> Any:
        s = os.path.realpath(self._str)
        if strict:
            os.stat(s)
        return self._new(s)

    def expanduser(self) -> Any:
        if self._str[:1] != "~":
            return self
        s = os.path.expanduser(self._str)
        if s[:1] == "~":
            raise RuntimeError("Could not determine home directory.")
        return self._new(s)

    def readlink(self) -> Any:
        return self._new(os.readlink(self._str))

    def owner(self, *, follow_symlinks=True):
        import pwd
        return pwd.getpwuid(self.stat(follow_symlinks=follow_symlinks).st_uid).pw_name

    def group(self, *, follow_symlinks=True):
        import grp
        return grp.getgrgid(self.stat(follow_symlinks=follow_symlinks).st_gid).gr_name

    def touch(self, mode=0o666, exist_ok=True):
        if exist_ok and self.exists():
            os.utime(self._str, None)
            return
        flags = os.O_CREAT | os.O_WRONLY
        if not exist_ok:
            flags |= os.O_EXCL
        os.close(os.open(self._str, flags, mode))

    def mkdir(self, mode=0o777, parents=False, exist_ok=False):
        try:
            os.mkdir(self._str, mode)
        except FileNotFoundError:
            if not parents or str(self.parent) == self._str:
                raise
            self.parent.mkdir(parents=True, exist_ok=True)
            self.mkdir(mode, False, exist_ok)
        except OSError:
            if not exist_ok or not self.is_dir():
                raise

    def chmod(self, mode, *, follow_symlinks=True):
        os.chmod(self._str, mode)

    def unlink(self, missing_ok=False):
        try:
            os.unlink(self._str)
        except FileNotFoundError:
            if not missing_ok:
                raise

    def rmdir(self):
        os.rmdir(self._str)

    def rename(self, target: Any) -> Any:
        os.rename(self._str, os.fspath(target))
        return self.with_segments(target)

    def replace(self, target: Any) -> Any:
        os.replace(self._str, os.fspath(target))
        return self.with_segments(target)

    def symlink_to(self, target: Any, target_is_directory=False):
        os.symlink(os.fspath(target), self._str)

    def hardlink_to(self, target: Any):
        os.link(os.fspath(target), self._str)

    def copy(self, target: Any, *, follow_symlinks=True, preserve_metadata=False) -> Any:
        dst = os.fspath(target)
        if os.path.exists(dst) and self.samefile(dst):
            raise OSError(errno.EINVAL, "Source and target are the same file", self._str)
        if self.is_dir() and os.path.realpath(dst).startswith(os.path.realpath(self._str) + "/"):
            raise OSError(errno.EINVAL, "Source and target are the same path", self._str)
        _copy(self._str, dst, follow_symlinks, preserve_metadata)
        return self.with_segments(target)

    def copy_into(self, target_dir: Any, *, follow_symlinks=True, preserve_metadata=False) -> Any:
        if not self.name:
            raise ValueError("%r has an empty name" % (self,))
        return self.copy(self.with_segments(target_dir, self.name), follow_symlinks=follow_symlinks,
                         preserve_metadata=preserve_metadata)

    def move(self, target: Any) -> Any:
        dst = os.fspath(target)
        try:
            os.replace(self._str, dst)
        except OSError as e:
            if e.errno != errno.EXDEV:
                raise
            _copy(self._str, dst, False, True)
            _remove(self._str)
        return self.with_segments(target)

    def move_into(self, target_dir: Any) -> Any:
        if not self.name:
            raise ValueError("%r has an empty name" % (self,))
        return self.move(self.with_segments(target_dir, self.name))


def _info(path, follow) -> Any:
    if follow:
        return os.stat(path)
    return os.lstat(path)


def _copy(src, dst, follow, keep):
    st = _info(src, follow)
    if _stat.S_ISLNK(st.st_mode):
        os.symlink(os.readlink(src), dst)
        return
    if _stat.S_ISDIR(st.st_mode):
        os.mkdir(dst)
        for name in os.listdir(src):
            _copy(src + "/" + name, dst + "/" + name, follow, keep)
    else:
        with io.open(src, "rb") as a, io.open(dst, "wb") as b:
            while True:
                data = a.read(1 << 20)
                if not data:
                    break
                b.write(data)
    if keep:
        os.utime(dst, ns=(st.st_atime_ns, st.st_mtime_ns))
        os.chmod(dst, _stat.S_IMODE(st.st_mode))


def _remove(path):
    if os.path.isdir(path) and not os.path.islink(path):
        for name in os.listdir(path):
            _remove(path + "/" + name)
        os.rmdir(path)
    else:
        os.unlink(path)


def _add(path, only_dirs, out, seen):
    if path not in seen and (not only_dirs or os.path.isdir(path or ".")):
        seen[path] = True
        out.append(path)


def _entries(folder):
    try:
        return [e for e in os.scandir(folder or ".")]
    except OSError:
        return []


def _walk_glob(folder, parts, at, case_sensitive: Any, follow, only_dirs, out, seen):
    if at == len(parts):
        _add(folder, only_dirs, out, seen)
        return
    part = parts[at]
    lead = folder if folder[-1:] == "/" or not folder else folder + "/"
    if part == "**":
        last = at + 1 == len(parts)
        _walk_glob(folder, parts, at + 1, case_sensitive, follow, only_dirs, out, seen)
        for e in _entries(folder):
            if e.is_dir(follow_symlinks=follow):
                _walk_glob(lead + e.name, parts, at, case_sensitive, follow, only_dirs, out, seen)
            elif last:
                _add(lead + e.name, only_dirs, out, seen)
        return
    if part == ".." or (case_sensitive is None and "*" not in part and "?" not in part and "[" not in part):
        if os.path.lexists(lead + part):
            _walk_glob(lead + part, parts, at + 1, case_sensitive, follow, only_dirs, out, seen)
        return
    for e in _entries(folder):
        if _fits(e.name, part, case_sensitive):
            if at + 1 == len(parts):
                _add(lead + e.name, only_dirs, out, seen)
            elif e.is_dir():
                _walk_glob(lead + e.name, parts, at + 1, case_sensitive, follow, only_dirs, out, seen)



def _winroot(p: str) -> Any:
    """(drive, root, the rest) of a Windows path with backslashes."""
    if p[:1] == "\\":
        if p[1:2] != "\\":
            return "", "\\", p[1:]
        start = 8 if p[:8].upper() == "\\\\?\\UNC\\" else 2
        i = p.find("\\", start)
        if i < 0:
            return p, "", ""
        j = p.find("\\", i + 1)
        if j < 0:
            return p, "", ""
        return p[:j], "\\", p[j + 1:]
    if p[1:2] == ":":
        if p[2:3] == "\\":
            return p[:2], "\\", p[3:]
        return p[:2], "", p[2:]
    return "", "", p


class PureWindowsPath(PurePath):
    """A Windows path that is only text; every system can work with it."""

    def __init__(self, *segments):
        drive = ""
        root = ""
        rest = ""
        for s in segments:
            if isinstance(s, PurePath) and not isinstance(s, PureWindowsPath):
                s = s.as_posix()
            t: str = _joined([s]).replace("/", "\\")
            d, r, more = _winroot(t)
            if r:
                if d or not drive:
                    drive = d
                root = r
                rest = more
            elif d and d.lower() != drive.lower():
                drive = d
                root = r
                rest = more
            else:
                if d:
                    drive = d
                rest = rest + "\\" + more if rest and rest[-1:] != "\\" else rest + more
        if not root and drive[:1] == "\\" and drive[2:3] not in ("?", "."):
            root = "\\"
        self._drv = drive
        self._rt = root
        self._list = [p for p in rest.split("\\") if p and p != "."]
        self._str = (drive + root + "\\".join(self._list)) or "."

    def _kind(self):
        return type(self).__name__

    def __repr__(self):
        return "%s(%r)" % (type(self).__name__, self.as_posix())

    def as_posix(self):
        return self._str.replace("\\", "/")

    def __hash__(self):
        return hash(self._str.lower())

    def _key(self):
        return self._str.lower().split("\\")

    def __eq__(self, other: Any):
        if not isinstance(other, PureWindowsPath):
            return NotImplemented
        return self._str.lower() == str(other).lower()

    def __lt__(self, other: Any):
        if not isinstance(other, PureWindowsPath):
            return NotImplemented
        return self._key() < other._key()

    def __le__(self, other: Any):
        if not isinstance(other, PureWindowsPath):
            return NotImplemented
        return self._key() <= other._key()

    def __gt__(self, other: Any):
        if not isinstance(other, PureWindowsPath):
            return NotImplemented
        return self._key() > other._key()

    def __ge__(self, other: Any):
        if not isinstance(other, PureWindowsPath):
            return NotImplemented
        return self._key() >= other._key()

    @property
    def drive(self):
        return self._drv

    @property
    def root(self):
        return self._rt

    @property
    def anchor(self):
        return self._drv + self._rt

    def _tail(self):
        return list(self._list)

    @property
    def parts(self):
        a = self._drv + self._rt
        return tuple(([a] if a else []) + self._list)

    @property
    def name(self):
        return self._list[-1] if self._list else ""

    @property
    def parent(self) -> Any:
        if not self._list:
            return self
        return self._new(self._drv + self._rt + "\\".join(self._list[:-1]))

    def is_absolute(self):
        return self._rt != "" and self._drv != ""

    def with_name(self, name) -> Any:
        if not name or "/" in name or "\\" in name or name == ".":
            raise ValueError("Invalid name %r" % (name,))
        if not self._list:
            raise ValueError("%r has an empty name" % (self,))
        return self._new(self._drv + self._rt + "\\".join(self._list[:-1] + [name]))

    def relative_to(self, other: Any, *, walk_up=False) -> Any:
        if not isinstance(other, PurePath):
            other = self.with_segments(other)
        a = [p.lower() for p in self.parts]
        b = [p.lower() for p in other.parts]
        up = 0
        while a[:len(b)] != b:
            if not walk_up:
                raise ValueError("%r is not in the subpath of %r" % (self._str, str(other)))
            if not b or (len(b) == 1 and other.anchor):
                raise ValueError("%r and %r have different anchors" % (self._str, str(other)))
            if b[-1] == "..":
                raise ValueError("'..' segment in %r cannot be walked" % (str(other),))
            b.pop()
            up += 1
        return self._new("\\".join([".."] * up + list(self.parts)[len(b):]))

    def is_relative_to(self, other: Any):
        if not isinstance(other, PurePath):
            other = self.with_segments(other)
        b = [p.lower() for p in other.parts]
        return [p.lower() for p in self.parts][:len(b)] == b

    def as_uri(self):
        if not self.is_absolute():
            raise ValueError("relative paths can't be expressed as file URIs")
        d = self._drv
        s = self.as_posix()
        if d[1:2] == ":":
            start = "file:///" + d
            s = s[2:]
        else:
            start = "file:"
        return start + "".join([chr(b) if chr(b) in _URI_SAFE else "%%%02X" % b for b in os.fsencode(s)])

    def match(self, path_pattern: Any, *, case_sensitive: Any = None):
        pattern = path_pattern if isinstance(path_pattern, PurePath) else self.with_segments(path_pattern)
        want = pattern._tail()
        if not want and not pattern.anchor:
            raise ValueError("empty pattern")
        have = self._tail()
        if pattern.anchor:
            if pattern.anchor.lower() != self.anchor.lower() or len(want) != len(have):
                return False
        elif len(want) > len(have):
            return False
        have = have[len(have) - len(want):]
        for i in range(len(want)):
            if not _fits(have[i], "*" if want[i] == "**" else want[i], bool(case_sensitive)):
                return False
        return True

    def full_match(self, pattern: Any, *, case_sensitive: Any = None):
        if not isinstance(pattern, PurePath):
            pattern = self.with_segments(pattern)
        if pattern.anchor.lower() != self.anchor.lower():
            return False
        return _full(self._tail(), pattern._tail(), bool(case_sensitive))


class WindowsPath(PureWindowsPath):
    def __init__(self, *segments):
        raise UnsupportedOperation("cannot instantiate 'WindowsPath' on your system")


PurePosixPath = PurePath
PosixPath = Path
