# SPDX-License-Identifier: 0BSD
"""dbm: a database of bytes in files.

One kind is here, dbm.dumb's; the GNU, NDBM and SQLite ones need libraries.
"""
from typing import Any
import os
import io
from dbm.dumb import open as _open_dumb

__all__ = ["open", "whichdb", "error"]

error = OSError


def whichdb(filename: Any) -> Any:
    name = os.fspath(filename)
    if os.path.isfile(name + ".dat") and os.path.isfile(name + ".dir"):
        if os.path.getsize(name + ".dir") == 0:
            return "dbm.dumb"
        with io.open(name + ".dir", "rb") as f:
            if f.read(1) in (b"'", b'"'):
                return "dbm.dumb"
    if not os.path.isfile(name):
        return None
    with io.open(name, "rb") as f:
        head = f.read(16)
    if head == b"SQLite format 3\0":
        return "dbm.sqlite3"
    if head[:4] in (b"\xce\x9a\x57\x13", b"\x13\x57\x9a\xce", b"\xcd\x9a\x57\x13", b"\xcf\x9a\x57\x13"):
        return "dbm.gnu"
    return ""


def open(file: Any, flag: Any = "r", mode: int = 0o666) -> Any:
    kind: Any = whichdb(file) if "n" not in flag else None
    if kind is None:
        if "c" in flag or "n" in flag:
            return _open_dumb(file, flag, mode)
        raise error("db file doesn't exist; use 'c' or 'n' flag to create a new db")
    if kind == "":
        raise error("db type could not be determined")
    if kind != "dbm.dumb":
        raise error("db type is %s, but the module is not available" % kind)
    return _open_dumb(file, flag, mode)
