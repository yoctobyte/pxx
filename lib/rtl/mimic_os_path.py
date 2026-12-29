# SPDX-License-Identifier: 0BSD
"""The part of os.path that is not in the runtime itself (pylib), POSIX rules."""
import _pxxos

sep = "/"
altsep = None
extsep = "."
pardir = ".."
curdir = "."
pathsep = ":"
devnull = "/dev/null"
defpath = "/bin:/usr/bin"
supports_unicode_filenames = False


def _p(path):
    if isinstance(path, str):
        return path
    if isinstance(path, (bytes, bytearray)):
        return bytes(path).decode()
    return str(path)


def _type(path, kind):
    st = _pxxos.px_stat(kind, _p(path), 0, True)
    return (st[0] & 0o170000) if len(st) else 0


def islink(path):
    return _type(path, 1) == 0o120000


def lexists(path):
    return _type(path, 1) != 0


def isjunction(path):
    return False


def ismount(path):
    path = _p(path)
    a = _pxxos.px_stat(1, path, 0, True)
    if len(a) == 0 or (a[0] & 0o170000) == 0o120000:
        return False
    b = _pxxos.px_stat(1, realpath(path.rstrip("/") + "/.."), 0, True)
    return len(b) > 0 and (a[2] != b[2] or a[1] == b[1])


def getatime(path):
    return _pxxos.px_stat(0, _p(path), 0, False)[7] / 1000000000


def getctime(path):
    return _pxxos.px_stat(0, _p(path), 0, False)[9] / 1000000000


def samefile(a, b):
    x = _pxxos.px_stat(0, _p(a), 0, False)
    y = _pxxos.px_stat(0, _p(b), 0, False)
    return x[1] == y[1] and x[2] == y[2]


def sameopenfile(fp1, fp2):
    x = _pxxos.px_stat(2, "", fp1, False)
    y = _pxxos.px_stat(2, "", fp2, False)
    return x[1] == y[1] and x[2] == y[2]


def samestat(a, b):
    return a.st_ino == b.st_ino and a.st_dev == b.st_dev


def normcase(path):
    return _p(path)


def splitdrive(path):
    return ("", _p(path))


def splitroot(path):
    path = _p(path)
    if path[:1] != "/":
        return ("", "", path)
    if path[1:2] != "/" or path[2:3] == "/":
        return ("", "/", path[1:])
    return ("", "//", path[2:])


def commonprefix(names):
    if not names:
        return ""
    low = min(names)
    high = max(names)
    for i in range(len(low)):
        if low[i] != high[i]:
            return low[:i]
    return low


def commonpath(paths):
    paths = [_p(p) for p in paths]
    if not paths:
        raise ValueError("commonpath() arg is an empty sequence")
    rooted = paths[0][:1] == "/"
    parts = []
    for p in paths:
        if (p[:1] == "/") != rooted:
            raise ValueError("Can't mix absolute and relative paths")
        parts.append([x for x in p.split("/") if x and x != "."])
    low = min(parts)
    high = max(parts)
    n = 0
    while n < len(low) and n < len(high) and low[n] == high[n]:
        n += 1
    return ("/" if rooted else "") + "/".join(low[:n])


def expandvars(path):
    import os
    path = _p(path)
    out = ""
    i = 0
    n = len(path)
    while i < n:
        if path[i] != "$":
            out += path[i]
            i += 1
            continue
        if path[i + 1:i + 2] == "{":
            j = path.find("}", i)
            if j < 0:
                return out + path[i:]
            name = path[i + 2:j]
            j += 1
        else:
            j = i + 1
            while j < n and (path[j] == "_" or (path[j].isalnum() and path[j].isascii())):
                j += 1
            name = path[i + 1:j]
        value = os.environ.get(name) if name else None
        out += path[i:j] if value is None else value
        i = j
    return out


def realpath(filename, *, strict=False):
    """The path without symbolic links. A link in a circle stays as it is,
    unless strict: then it is an OSError, as a name that does not exist is."""
    import os
    filename = _p(filename)
    if filename[:1] != "/":
        filename = os.getcwd() + "/" + filename
    todo = [x for x in filename.split("/")][::-1]
    done = ""
    links = 0
    while todo:
        x = todo.pop()
        if x == "" or x == ".":
            continue
        if x == "..":
            done = done[:done.rfind("/")] if done else ""
            continue
        path = done + "/" + x
        st = _pxxos.px_stat(1, path, 0, not strict)
        if len(st) and (st[0] & 0o170000) == 0o120000:
            links += 1
            if links > 40:
                if strict:
                    _pxxos.px_stat(0, path, 0, False)
                done = path
                continue
            target = _pxxos.px_readlink(path)
            if target[:1] == "/":
                done = ""
            for y in target.split("/")[::-1]:
                todo.append(y)
            continue
        done = path
    return done if done else "/"


# The runtime's own functions, for a program that refers to one instead of
# calling it: sorted(files, key=os.path.getmtime). A call goes there directly.
def exists(path):
    import os
    return os.path.exists(_p(path))


def isfile(path):
    import os
    return os.path.isfile(_p(path))


def isdir(path):
    import os
    return os.path.isdir(_p(path))


def isabs(path):
    import os
    return os.path.isabs(_p(path))


def basename(path):
    import os
    return os.path.basename(_p(path))


def dirname(path):
    import os
    return os.path.dirname(_p(path))


def abspath(path):
    import os
    return os.path.abspath(_p(path))


def normpath(path):
    import os
    return os.path.normpath(_p(path))


def expanduser(path):
    import os
    return os.path.expanduser(_p(path))


def relpath(path, start="."):
    import os
    return os.path.relpath(_p(path), _p(start))


def split(path):
    import os
    return os.path.split(_p(path))


def splitext(path):
    import os
    return os.path.splitext(_p(path))


def getsize(path):
    import os
    return os.path.getsize(_p(path))


def getmtime(path):
    import os
    return os.path.getmtime(_p(path))


def join(path, *more):
    path = _p(path)
    for p in more:
        p = _p(p)
        if p[:1] == "/" or not path:
            path = p
        elif path[-1:] == "/":
            path += p
        else:
            path += "/" + p
    return path
