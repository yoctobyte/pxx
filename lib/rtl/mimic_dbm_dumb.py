# SPDX-License-Identifier: 0BSD
"""dbm.dumb: a small database in three plain files (.dir, .dat, .bak)."""
from typing import Any
import os
import io
import ast
import collections.abc

__all__ = ["error", "open"]

error = OSError
_BLOCK = 512


def _bytes(v: Any) -> Any:
    if isinstance(v, str):
        return v.encode("utf-8")
    return v


class _Database(collections.abc.MutableMapping):
    def __init__(self, name: Any, mode: int, flag: str):
        name = os.fspath(name)
        self._dir = name + ".dir"
        self._dat = name + ".dat"
        self._bak = name + ".bak"
        self._mode = mode
        self._readonly = flag == "r"
        self._modified = False
        self._index: Any = {}
        self._open = True
        if flag == "n":
            for p in (self._dir, self._dat, self._bak):
                if os.path.exists(p):
                    os.remove(p)
        if not os.path.exists(self._dat):
            if flag not in ("c", "n"):
                raise FileNotFoundError(2, "No such file or directory", self._dat)
            self._touch(self._dat)
        if os.path.exists(self._dir):
            with io.open(self._dir, "r", encoding="Latin-1") as f:
                for line in f:
                    line = line.rstrip()
                    if line:
                        k, place = ast.literal_eval(line)
                        self._index[k.encode("Latin-1")] = place
        elif flag not in ("c", "n"):
            raise FileNotFoundError(2, "No such file or directory", self._dir)
        else:
            self._modified = True

    def _touch(self, path: str) -> None:
        with io.open(path, "wb"):
            pass
        os.chmod(path, self._mode & ~_umask())

    def _verify_open(self) -> None:
        if not self._open:
            raise error("DBM object has already been closed")

    def sync(self) -> None:
        if not self._open or not self._modified:
            return
        if os.path.exists(self._bak):
            os.remove(self._bak)
        if os.path.exists(self._dir):
            os.rename(self._dir, self._bak)
        with io.open(self._dir, "w", encoding="Latin-1") as f:
            for k in self._index:
                f.write("%r, %r\n" % (k.decode("Latin-1"), self._index[k]))
        os.chmod(self._dir, self._mode & ~_umask())
        self._modified = False

    def __getitem__(self, key: Any) -> Any:
        self._verify_open()
        pos, size = self._index[_bytes(key)]
        with io.open(self._dat, "rb") as f:
            f.seek(pos)
            return f.read(size)

    def __setitem__(self, key: Any, val: Any) -> None:
        if self._readonly:
            raise error("The database is opened for reading only")
        key = _bytes(key)
        if not isinstance(key, (bytes, bytearray)):
            raise TypeError("keys must be bytes or strings")
        val = _bytes(val)
        if not isinstance(val, (bytes, bytearray)):
            raise TypeError("values must be bytes or strings")
        self._verify_open()
        self._modified = True
        place: Any = self._index.get(key)
        if place is not None and (len(val) + _BLOCK - 1) // _BLOCK <= (place[1] + _BLOCK - 1) // _BLOCK:
            pos = place[0]
            with io.open(self._dat, "rb+") as f:
                f.seek(pos)
                f.write(val)
            self._index[key] = (pos, len(val))
            return
        with io.open(self._dat, "rb+") as f:
            f.seek(0, 2)
            end = f.tell()
            pos = (end + _BLOCK - 1) // _BLOCK * _BLOCK
            f.write(b"\0" * (pos - end))
            f.write(val)
        self._index[key] = (pos, len(val))
        if place is None:
            with io.open(self._dir, "a", encoding="Latin-1") as d:
                d.write("%r, %r\n" % (key.decode("Latin-1"), (pos, len(val))))

    def __delitem__(self, key: Any) -> None:
        if self._readonly:
            raise error("The database is opened for reading only")
        self._verify_open()
        self._modified = True
        del self._index[_bytes(key)]
        self.sync()

    def keys(self) -> Any:
        self._verify_open()
        return list(self._index)

    def items(self) -> Any:
        self._verify_open()
        return [(k, self[k]) for k in self._index]

    def __contains__(self, key: Any) -> bool:
        self._verify_open()
        return _bytes(key) in self._index

    def __iter__(self) -> Any:
        self._verify_open()
        return iter(list(self._index))

    def __len__(self) -> int:
        self._verify_open()
        return len(self._index)

    def reorganize(self) -> None:
        if self._readonly:
            raise error("The database is opened for reading only")
        self._verify_open()
        old: Any = [(k, self[k]) for k in sorted(self._index, key=lambda k: self._index[k][0])]
        with io.open(self._dat, "wb"):
            pass
        for k, v in old:
            del self._index[k]
            self[k] = v
        self._modified = True
        self.sync()

    def close(self) -> None:
        if self._open:
            self.sync()
        self._open = False

    def __enter__(self) -> Any:
        return self

    def __exit__(self, *args: Any) -> None:
        self.close()

    def __del__(self) -> None:
        self.close()


def _umask() -> int:
    um = os.umask(0)
    os.umask(um)
    return um


def open(file: Any, flag: Any = "c", mode: int = 0o666) -> Any:
    if flag not in ("r", "w", "c", "n"):
        raise ValueError("Flag must be one of 'r', 'w', 'c', or 'n'")
    return _Database(file, mode, flag)
