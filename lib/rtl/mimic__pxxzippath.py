# SPDX-License-Identifier: 0BSD
# zipfile.Path. PySubModSplit takes the name from here, so that `import zipfile`
# for an archive does not bring pathlib, glob and the regular expressions in.
import glob
import io
import os
import pathlib
import re
import zipfile
from typing import Any


class Path:
    """A file or directory inside an archive, with the methods of pathlib.Path."""

    def __init__(self, root: Any, at: Any = ""):
        self.root: Any = root if isinstance(root, zipfile.ZipFile) else zipfile.ZipFile(root)
        self.at: str = at

    def _names(self) -> Any:
        """The names in the archive, then the directories only implied by them."""
        out = self.root.namelist()
        seen = set(out)
        for n in list(out):
            parts = n.rstrip("/").split("/")[:-1]
            for i in range(len(parts), 0, -1):
                d = "/".join(parts[:i]) + "/"
                if d not in seen:
                    seen.add(d)
                    out.append(d)
        return out

    def _next(self, at: str) -> Any:
        return type(self)(self.root, at)

    def __eq__(self, other: Any) -> Any:
        if not isinstance(other, Path):
            return NotImplemented
        return self.root is other.root and self.at == other.at

    def __hash__(self):
        return hash((id(self.root), self.at))

    def _file(self) -> str:
        n: Any = self.root.filename
        return "" if n is None else os.fspath(n)

    def __str__(self):
        n: Any = self.root.filename
        if n is None:
            raise TypeError("expected str, bytes or os.PathLike object, not NoneType")
        return os.path.join(self._file(), self.at)

    def __repr__(self):
        return "%s(%r, %r)" % (type(self).__name__, self.root.filename, self.at)

    @property
    def filename(self) -> Any:
        return pathlib.Path(self._file()).joinpath(self.at)

    def _base(self) -> Any:
        return pathlib.PurePosixPath(self.at if self.at else self._file())

    @property
    def name(self):
        return self._base().name

    @property
    def suffix(self):
        return self._base().suffix

    @property
    def suffixes(self):
        return self._base().suffixes

    @property
    def stem(self):
        return self._base().stem

    @property
    def parent(self) -> Any:
        if not self.at:
            return self.filename.parent
        up = os.path.dirname(self.at.rstrip("/"))
        return self._next(up + "/" if up else "")

    def open(self, mode="r", encoding: Any = None, errors: Any = None, newline: Any = None, *, pwd: Any = None) -> Any:
        if self.is_dir():
            raise IsADirectoryError(str(self))
        kind = mode[0]
        if kind == "r" and not self.exists():
            raise FileNotFoundError(str(self))
        stream = self.root.open(self.at, kind, pwd=pwd)
        if "b" in mode:
            if encoding is not None or errors is not None or newline is not None:
                raise ValueError("encoding args invalid for binary operation")
            return stream
        return io.TextIOWrapper(stream, encoding=encoding, errors=errors, newline=newline)

    def read_text(self, encoding: Any = None, errors: Any = None, newline: Any = None) -> str:
        with self.open("r", encoding, errors, newline) as f:
            return f.read()

    def read_bytes(self) -> bytes:
        with self.open("rb") as f:
            return f.read()

    def is_dir(self):
        return not self.at or self.at.endswith("/")

    def is_file(self):
        return self.exists() and not self.is_dir()

    def exists(self):
        return self.at in self._names()

    def is_symlink(self):
        if self.at not in self.root.namelist():
            return False
        return (self.root.getinfo(self.at).external_attr >> 16) & 0o170000 == 0o120000

    def iterdir(self) -> Any:
        if not self.is_dir():
            raise ValueError("Can't listdir a file")
        here = self.at.rstrip("/")
        return iter([self._next(n) for n in self._names() if os.path.dirname(n.rstrip("/")) == here])

    def joinpath(self, *other) -> Any:
        at = self.at
        for o in other:
            at = os.path.join(at, os.fspath(o))
        names = self._names()
        if at not in names and at + "/" in names:
            at = at + "/"
        return self._next(at)

    def __truediv__(self, other: Any) -> Any:
        return self.joinpath(other)

    def match(self, path_pattern: Any):
        return pathlib.PurePosixPath(self.at).match(path_pattern)

    def glob(self, pattern: Any) -> Any:
        if not pattern:
            raise ValueError("Unacceptable pattern: " + repr(pattern))
        for part in pattern.split("/"):
            if "**" in part and part != "**":
                raise ValueError("** must appear alone in a path segment")
        # `**` is at least one directory here, as it is in CPython
        parts = [".*" if p == "**" else glob.translate(p, include_hidden=True)[4:-3] for p in pattern.split("/")]
        want = re.compile("(?s:" + re.escape(self.at) + "/".join(parts) + ")/?")
        return iter([self._next(n) for n in self._names() if want.fullmatch(n)])

    def rglob(self, pattern: Any) -> Any:
        return self.glob("**/" + pattern)

    def relative_to(self, other: Any, *extra) -> Any:
        return os.path.relpath(str(self), str(other.joinpath(*extra)))
