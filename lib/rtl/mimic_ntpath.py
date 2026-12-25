# SPDX-License-Identifier: 0BSD
"""ntpath: Windows paths as text, on any system. What asks the file system
answers for this one."""
import os
from os.path import (commonprefix, exists, getatime, getctime, getmtime, getsize, isdir, isfile,
                     islink, lexists, samefile, sameopenfile, samestat)

curdir = "."
pardir = ".."
extsep = "."
sep = "\\"
pathsep = ";"
altsep = "/"
defpath = ".;C:\\bin"
devnull = "nul"
supports_unicode_filenames = False

_DEVICES = {"CON", "PRN", "AUX", "NUL", "CONIN$", "CONOUT$",
            "COM1", "COM2", "COM3", "COM4", "COM5", "COM6", "COM7", "COM8", "COM9",
            "COM\xb9", "COM\xb2", "COM\xb3",
            "LPT1", "LPT2", "LPT3", "LPT4", "LPT5", "LPT6", "LPT7", "LPT8", "LPT9",
            "LPT\xb9", "LPT\xb2", "LPT\xb3"}


def _p(path) -> str:
    return os.fsdecode(path)


def normcase(s):
    return _p(s).replace("/", "\\").lower()


def splitroot(p):
    s: str = _p(p)
    n: str = s.replace("/", "\\")
    if n[:1] == "\\":
        if n[1:2] != "\\":
            return ("", s[:1], s[1:])
        # \\server\share, \\?\UNC\server\share or \\.\device
        start = 8 if n[:8].upper() == "\\\\?\\UNC\\" else 2
        i = n.find("\\", start)
        if i < 0:
            return (s, "", "")
        j = n.find("\\", i + 1)
        if j < 0:
            return (s, "", "")
        return (s[:j], s[j:j + 1], s[j + 1:])
    if n[1:2] == ":":
        if n[2:3] == "\\":
            return (s[:2], s[2:3], s[3:])
        return (s[:2], "", s[2:])
    return ("", "", s)


def splitdrive(p):
    drive, root, tail = splitroot(p)
    return (drive, root + tail)


def isabs(s):
    n: str = _p(s)[:3].replace("/", "\\")
    return n[1:3] == ":\\" or n[:2] == "\\\\"


def join(path, *paths):
    drive, root, rest = splitroot(path)
    for p in paths:
        d, r, t = splitroot(p)
        if r:
            if d or not drive:
                drive = d
            root = r
            rest = t
            continue
        if d and d != drive:
            if d.lower() != drive.lower():
                drive = d
                root = r
                rest = t
                continue
            drive = d
        if rest and rest[-1] not in "\\/":
            rest = rest + "\\"
        rest = rest + t
    if rest and not root and drive and drive[-1] not in ":\\/":
        return drive + "\\" + rest
    return drive + root + rest


def split(p):
    drive, root, rest = splitroot(p)
    i = len(rest)
    while i and rest[i - 1] not in "\\/":
        i = i - 1
    head = rest[:i]
    return (drive + root + head.rstrip("\\/"), rest[i:])


def splitext(p):
    s: str = _p(p)
    i = max(s.rfind("\\"), s.rfind("/"))
    dot = s.rfind(".")
    k = i + 1
    while k < dot:
        if s[k] != ".":
            return (s[:dot], s[dot:])
        k = k + 1
    return (s, "")


def basename(p):
    return split(p)[1]


def dirname(p):
    return split(p)[0]


def normpath(path):
    s: str = _p(path).replace("/", "\\")
    drive, root, rest = splitroot(s)
    out = []
    for part in rest.split("\\"):
        if part == "" or part == ".":
            continue
        if part == "..":
            if out and out[-1] != "..":
                out.pop()
                continue
            if root:
                continue
        out.append(part)
    if not drive and not root and not out:
        return "."
    return drive + root + "\\".join(out)


def abspath(path):
    s: str = _p(path)
    if not isabs(s):
        s = join(os.getcwd(), s)
    return normpath(s)


def realpath(path, *, strict=False):
    return abspath(path)


def relpath(path, start=None):
    if not path:
        raise ValueError("no path specified")
    a = abspath(normpath("." if start is None else start))
    b = abspath(normpath(path))
    da, ra, ta = splitroot(a)
    db, rb, tb = splitroot(b)
    if normcase(da) != normcase(db):
        raise ValueError("path is on mount " + repr(db) + ", start on mount " + repr(da))
    x = [p for p in ta.split("\\") if p]
    y = [p for p in tb.split("\\") if p]
    i = 0
    while i < len(x) and i < len(y) and x[i].lower() == y[i].lower():
        i = i + 1
    parts = [".."] * (len(x) - i) + y[i:]
    return "\\".join(parts) if parts else "."


def commonpath(paths):
    names = [_p(p) for p in paths]
    if not names:
        raise ValueError("commonpath() arg is an empty iterable")
    first = None
    common: list = []
    shown: list = []
    head = ""
    for name in names:
        n = name.replace("/", "\\")
        d, r, t = splitroot(n.lower())
        parts = [c for c in t.split("\\") if c and c != "."]
        if first is None:
            first = (d, r)
            common = parts
            d2, r2, t2 = splitroot(n)
            head = d2 + r2
            shown = [c for c in t2.split("\\") if c and c != "."]
            continue
        if d != first[0]:
            raise ValueError("Paths don't have the same drive")
        if r != first[1]:
            if d:
                raise ValueError("Can't mix absolute and relative paths")
            raise ValueError("Can't mix rooted and not-rooted paths")
        i = 0
        while i < len(common) and i < len(parts) and common[i] == parts[i]:
            i = i + 1
        common = common[:i]
    return head + "\\".join(shown[:len(common)])


def isreserved(path):
    rest = splitroot(path)[2].replace("/", "\\")
    for name in rest.split("\\"):
        if name in ("", ".", ".."):
            continue
        if name[-1:] in (".", " "):
            return True
        for c in name:
            if c in "\"*:<>?|/\\" or ord(c) < 32:
                return True
        if name.split(".")[0].rstrip(" ").upper() in _DEVICES:
            return True
    return False


def ismount(path):
    drive, root, rest = splitroot(abspath(path))
    if drive[:1] in ("\\", "/"):
        return not rest
    return bool(root) and not rest


def isjunction(path):
    return False


def isdevdrive(path):
    return False


def expanduser(path):
    s: str = _p(path)
    if s[:1] != "~":
        return s
    i = 1
    while i < len(s) and s[i] not in "\\/":
        i = i + 1
    home = os.environ.get("USERPROFILE")
    if home is None:
        tail = os.environ.get("HOMEPATH")
        if tail is None:
            return s
        home = join(os.environ.get("HOMEDRIVE", ""), tail)
    if i > 1:
        user = s[1:i]
        me = os.environ.get("USERNAME")
        if user != me:
            if me != basename(home):
                return s
            home = join(dirname(home), user)
    return home + s[i:]


def expandvars(path):
    """$NAME, ${NAME} and %NAME%; quoted by ' or doubled they stand."""
    s: str = _p(path)
    out = ""
    i = 0
    n = len(s)
    while i < n:
        c = s[i]
        if c == "'":
            j = s.find("'", i + 1)
            if j < 0:
                return out + s[i:]
            out = out + s[i:j + 1]
            i = j + 1
        elif c == "%":
            if s[i + 1:i + 2] == "%":
                out = out + "%"
                i = i + 2
                continue
            j = s.find("%", i + 1)
            if j < 0:
                return out + s[i:]
            out = out + os.environ.get(s[i + 1:j], s[i:j + 1])
            i = j + 1
        elif c == "$":
            if s[i + 1:i + 2] == "$":
                out = out + "$"
                i = i + 2
            elif s[i + 1:i + 2] == "{":
                j = s.find("}", i + 2)
                if j < 0:
                    return out + s[i:]
                out = out + os.environ.get(s[i + 2:j], s[i:j + 1])
                i = j + 1
            else:
                j = i + 1
                while j < n and (s[j].isalnum() and s[j] < "\x7f" or s[j] in "_-"):
                    j = j + 1
                out = out + (os.environ.get(s[i + 1:j], s[i:j]) if j > i + 1 else "$")
                i = j
        else:
            out = out + c
            i = i + 1
    return out
