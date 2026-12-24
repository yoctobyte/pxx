# SPDX-License-Identifier: 0BSD
"""linecache: the lines of source files, kept in memory. Written from the
documented behaviour. A compiled program has no sys.path and no module loaders,
so a file is looked for under the name it is given and nowhere else."""
import io
import os

cache = {}


def clearcache():
    """Forget every file."""
    cache.clear()


def getline(filename, lineno: int, module_globals=None) -> str:
    """Line `lineno` with its newline, "" when there is no such line."""
    lines = getlines(filename, module_globals)
    if 1 <= lineno <= len(lines):
        return lines[lineno - 1]
    return ""


def getlines(filename, module_globals=None) -> list:
    if filename in cache:
        return cache[filename][2]
    return updatecache(filename, module_globals)


def checkcache(filename=None):
    """Forget the files that changed on disk (or just this one)."""
    names = list(cache) if filename is None else [filename]
    for name in names:
        if name not in cache:
            continue
        size, mtime, lines, full = cache[name]
        try:
            st = os.stat(full)
            if st.st_size == size and st.st_mtime == mtime:
                continue
        except (OSError, ValueError):
            pass
        del cache[name]


def lazycache(filename, module_globals) -> bool:
    return False


def updatecache(filename, module_globals=None) -> list:
    if filename in cache:
        del cache[filename]
    if not filename or (filename.startswith("<") and filename.endswith(">")):
        return []
    try:
        st = os.stat(filename)
        with io.open(filename, "rb") as f:
            data = f.read()
        text = data.decode("utf-8")
    except (OSError, UnicodeError, ValueError):
        return []
    if text.startswith("\ufeff"):
        text = text[1:]
    text = text.replace("\r\n", "\n").replace("\r", "\n")
    lines = [part + "\n" for part in text.split("\n")]
    if text.endswith("\n") or text == "":
        lines.pop()
    if text == "":
        lines = ["\n"]
    cache[filename] = (st.st_size, st.st_mtime, lines, filename)
    return lines
