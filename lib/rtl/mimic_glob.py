# SPDX-License-Identifier: 0BSD
"""mimic_glob -- CPython's `glob` module: pathnames matching a shell pattern.

Reached as `import glob` (`note: glob -> mimic_glob (shim, subset)`). Plain
Python over os.listdir, which compiles to native code like any program does.

SCOPE. glob(pathname, recursive=False), iglob (a list here, not an iterator;
every caller that loops over it or sorts it gets the same thing), escape(),
has_magic(). The pattern language is fnmatch's: `*`, `?`, `[seq]`, `[!seq]`
with `a-z` ranges, and `**` when recursive=True. As in CPython, a name that
starts with `.` matches only a pattern segment that starts with `.`, results
come in directory order (CPython does not sort either), and a pattern with no
magic characters returns itself if the path exists.

DELIBERATELY ABSENT: root_dir=, dir_fd=, include_hidden= (3.10+/3.11+), and
case folding (fnmatch folds case only on Windows). Asked for by sysdash
(`/sys/devices/system/cpu/cpu[0-9]*/cpufreq/scaling_cur_freq`, `hwmon*`,
`temp*_label`), which is what test/lib_mimic_glob.npy checks against CPython.
"""
import os
from typing import Any
from fnmatch import fnmatchcase, translate as _fntranslate
import re as _re


def has_magic(s):
    for ch in s:
        if ch == "*" or ch == "?" or ch == "[":
            return True
    return False


def escape(pathname):
    out = ""
    for ch in pathname:
        if ch == "*" or ch == "?" or ch == "[":
            out = out + "[" + ch + "]"
        else:
            out = out + ch
    return out


def _under(path, root):
    """path as the system is asked for it"""
    if not root or path[:1] == "/":
        return path
    return root + path if root[-1:] == "/" else root + "/" + path


def _exists(path, root):
    path = _under(path, root)
    return os.path.exists(path) or os.path.isdir(path)


def _list(dirname, root):
    try:
        return os.listdir(_under(dirname if dirname else ".", root))
    except OSError:
        return []


def _match_in(dirname, pattern, root, hidden):
    """Names in dirname matching one pattern segment, hidden names excluded
    unless the pattern itself starts with a dot."""
    out = []
    for name in _list(dirname, root):
        if name[:1] == "." and pattern[:1] != "." and not hidden:
            continue
        if fnmatchcase(name, pattern):
            out.append(name)
    return out


def _walk(dirname, dirs_only, root, hidden):
    """What `**` matches under dirname, relative to it: dirname itself first
    (as ''), then each entry depth first, hidden ones skipped. A `**` in the
    middle of a pattern walks directories only; a final `**` also yields files,
    as CPython's does."""
    out = [""]
    for name in _list(dirname, root):
        if name[:1] == "." and not hidden:
            continue
        full = os.path.join(dirname, name) if dirname else name
        if os.path.isdir(_under(full, root)):
            for sub in _walk(full, dirs_only, root, hidden):
                out.append(os.path.join(name, sub) if sub else name)
        elif not dirs_only:
            out.append(name)
    return out


def _glob(pathname, root, recursive, hidden):
    dirname, basename = os.path.split(pathname)
    if not has_magic(pathname):
        if basename:
            if _exists(pathname, root):
                return [pathname]
        elif os.path.isdir(_under(dirname, root)):
            return [pathname]
        return []
    if not dirname:
        if recursive and basename == "**":
            return _walk("", False, root, hidden)
        return _match_in("", basename, root, hidden)
    if dirname != pathname and has_magic(dirname):
        dirs = [d for d in _glob(dirname, root, recursive, hidden)
                if not d or os.path.isdir(_under(d, root))]
    else:
        dirs = [dirname]
    out = []
    for d in dirs:
        if not basename:
            if os.path.isdir(_under(d, root)):
                out.append(os.path.join(d, ""))
        elif recursive and basename == "**":
            for sub in _walk(d, False, root, hidden):
                out.append(os.path.join(d, sub))
        elif has_magic(basename):
            for name in _match_in(d, basename, root, hidden):
                out.append(os.path.join(d, name))
        else:
            full = os.path.join(d, basename)
            if _exists(full, root):
                out.append(full)
    return out


def glob(pathname, *, root_dir: Any = None, dir_fd: Any = None, recursive=False, include_hidden=False):
    root = "" if root_dir is None else os.fspath(root_dir)
    if dir_fd is not None and root[:1] != "/":
        root = "/proc/self/fd/" + str(int(dir_fd)) + "/" + root
    # `**` matches the directory it starts from, too: '' here
    return [p for p in _glob(pathname, root, recursive, include_hidden) if p]


def iglob(pathname, *, root_dir: Any = None, dir_fd: Any = None, recursive=False, include_hidden=False):
    return iter(glob(pathname, root_dir=root_dir, dir_fd=dir_fd, recursive=recursive,
                     include_hidden=include_hidden))


def _segment(part: str, other: str) -> str:
    """One name of a pattern as a regular expression."""
    out = ""
    i = 0
    n = len(part)
    while i < n:
        c = part[i]
        i += 1
        if c == "*":
            while i < n and part[i] == "*":
                i += 1
            out = out + other + "*"
        elif c == "?":
            out = out + other
        elif c == "[":
            j = i
            if j < n and part[j] == "!":
                j += 1
            if j < n and part[j] == "]":
                j += 1
            while j < n and part[j] != "]":
                j += 1
            if j >= n:
                out = out + "\\["
            else:
                out = out + _fntranslate(part[i - 1:j + 1])[4:-3]
                i = j + 1
        else:
            out = out + _re.escape(c)
    return out


def translate(pat: str, *, recursive: Any = False, include_hidden: Any = False, seps: Any = None) -> str:
    """The pattern as a regular expression over whole path names."""
    if not seps:
        seps = "/"
    esc = "".join([_re.escape(c) for c in seps])
    sep = "[" + esc + "]" if len(seps) > 1 else esc
    other = "[^" + esc + "]"
    if include_hidden:
        last = other + "+"
        one = last + sep
        some = "(?:.+" + sep + ")?"
        rest = ".*"
    else:
        last = "[^" + esc + ".]" + other + "*"
        one = last + sep
        some = "(?:" + one + ")*"
        rest = some + "(?:" + last + ")?"
    parts = [""]
    for c in pat:
        if c in seps:
            parts.append("")
        else:
            parts[-1] = parts[-1] + c
    out = ""
    end = len(parts) - 1
    for i in range(len(parts)):
        p = parts[i]
        if p == "*":
            out = out + (one if i < end else last)
        elif p == "**" and recursive:
            if i == end:
                out = out + rest
            elif parts[i + 1] != "**":
                out = out + some
        else:
            if p != "":
                if not include_hidden and p[0] in "*?":
                    out = out + "(?!\\.)"
                out = out + _segment(p, other)
            if i < end:
                out = out + sep
    return "(?s:" + out + ")\\z"
