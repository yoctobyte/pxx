# SPDX-License-Identifier: 0BSD
# genericpath: the part of os.path that is the same on every system.
import os
from typing import Any

__all__ = ["commonprefix", "exists", "getatime", "getctime", "getmtime", "getsize", "isdir", "isfile", "islink", "samefile",
           "samestat"]


def exists(path: Any) -> bool:
    return os.path.exists(path)


def isfile(path: Any) -> bool:
    return os.path.isfile(path)


def isdir(s: Any) -> bool:
    return os.path.isdir(s)


def islink(path: Any) -> bool:
    return os.path.islink(path)


def getsize(filename: Any) -> int:
    return os.stat(filename).st_size


def getmtime(filename: Any) -> float:
    return os.stat(filename).st_mtime


def getatime(filename: Any) -> float:
    return os.stat(filename).st_atime


def getctime(filename: Any) -> float:
    return os.stat(filename).st_ctime


def commonprefix(m: Any) -> Any:
    if not m:
        return ""
    lo: Any = min(m)
    hi: Any = max(m)
    n = 0
    while n < len(lo) and n < len(hi) and lo[n] == hi[n]:
        n += 1
    return lo[:n]


def samestat(s1: Any, s2: Any) -> bool:
    return s1.st_ino == s2.st_ino and s1.st_dev == s2.st_dev


def samefile(f1: Any, f2: Any) -> bool:
    return samestat(os.stat(f1), os.stat(f2))
