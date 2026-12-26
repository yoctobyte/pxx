# SPDX-License-Identifier: 0BSD
# pkgutil: looks at directories; nothing is imported while the program runs.
import os
import sys
from collections import namedtuple
from typing import Any

__all__ = ["get_importer", "iter_importers", "walk_packages", "iter_modules", "get_data", "resolve_name", "extend_path",
           "ModuleInfo"]

ModuleInfo = namedtuple("ModuleInfo", "module_finder name ispkg")


class _Finder:
    def __init__(self, path: Any):
        self.path: Any = path

    def __repr__(self) -> str:
        return "FileFinder(%r)" % (self.path,)


def _name_of(fn: str) -> Any:
    for s in (".py", ".pyc", ".abi3.so", ".so"):
        if fn.endswith(s):
            n = fn[:-len(s)]
            return n.partition(".")[0] if s == ".so" else n
    return None


def _in_dir(d: str, prefix: str) -> Any:
    out: Any = []
    seen: Any = {}
    try:
        names: Any = sorted(os.listdir(d or "."))
    except OSError:
        return out
    f: Any = _Finder(d)
    for fn in names:
        n: Any = _name_of(fn)
        if n == "__init__" or n in seen:
            continue
        p = os.path.join(d, fn)
        pkg = False
        if n is None:
            if "." in fn or not os.path.isdir(p):
                continue
            for k in os.listdir(p):
                if _name_of(k) == "__init__":
                    pkg = True
                    break
            if not pkg:
                continue
            n = fn
        if "." in n:
            continue
        seen[n] = 1
        out.append(ModuleInfo(f, prefix + n, pkg))
    return out


def iter_modules(path: Any = None, prefix: str = "") -> Any:
    if path is None:
        path = sys.path
    elif isinstance(path, str):
        raise ValueError("path must be None or list of paths to look for modules in")
    seen: Any = {}
    for d in path:
        for m in _in_dir(os.fspath(d), prefix):
            if m.name not in seen:
                seen[m.name] = 1
                yield m


def walk_packages(path: Any = None, prefix: str = "", onerror: Any = None) -> Any:
    for m in list(iter_modules(path, prefix)):
        yield m
        if m.ispkg:
            d = os.path.join(m.module_finder.path, m.name[len(prefix):])
            for k in list(walk_packages([d], m.name + ".", onerror)):
                yield k


def extend_path(path: Any, name: str) -> Any:
    if not isinstance(path, list):
        return path
    out: Any = path[:]
    rel = name.replace(".", "/")
    for p in sys.path:
        d = os.path.join(p, rel)
        if d not in out and os.path.isfile(os.path.join(d, "__init__.py")):
            out.append(d)
    return out


def get_data(package: str, resource: str) -> Any:
    rel = package.replace(".", "/")
    for p in sys.path:
        d = os.path.join(p or ".", rel)
        if os.path.isdir(d):
            with open(os.path.join(d, *resource.split("/")), "rb") as f:
                return f.read()
    return None


def get_importer(path_item: Any) -> Any:
    p = os.fspath(path_item)
    return _Finder(p) if os.path.isdir(p) else None


def iter_importers(fullname: str = "") -> Any:
    for p in sys.path:
        f: Any = get_importer(p)
        if f is not None:
            yield f


def resolve_name(name: str) -> Any:
    base = name.partition(":")[0]
    if not base or not base.replace(".", "").replace("_", "a").isalnum():
        raise ValueError("invalid format: %r" % name)
    raise ModuleNotFoundError("No module named %r" % base.partition(".")[0])
