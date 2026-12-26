# SPDX-License-Identifier: 0BSD
# importlib.util: `find_spec("json")` is answered at compile time (PySubImportlib).
from typing import Any


class ModuleSpec:
    def __init__(self, name: str, loader: Any = None, origin: Any = None):
        self.name: str = name
        self.loader: Any = loader
        self.origin: Any = origin
        self.submodule_search_locations: Any = None
        self.has_location: bool = origin is not None

    @property
    def parent(self) -> str:
        return self.name.rpartition(".")[0]

    def __repr__(self) -> str:
        return "ModuleSpec(name=%r, loader=%r)" % (self.name, self.loader)


def _pxx_found(name: str) -> Any:
    return ModuleSpec(name)


def find_spec(name: str, package: Any = None) -> Any:
    return None


def resolve_name(name: str, package: Any) -> str:
    if not name.startswith("."):
        return name
    if not package:
        raise ImportError("no package specified for %r (required for relative module names)" % name)
    level = 0
    while name[level:level + 1] == ".":
        level += 1
    base: str = package
    for i in range(level - 1):
        if "." not in base:
            raise ImportError("attempted relative import beyond top-level package")
        base = base.rpartition(".")[0]
    rest = name[level:]
    return base + "." + rest if rest else base


MAGIC_NUMBER = b"\x2b\x0e\r\n"
_run: Any = [None]          # _pxximpexec's, when the program names exec_module


def decode_source(source_bytes: bytes) -> str:
    """The text of a source file: utf-8 unless a comment in line 1 or 2 names another."""
    enc = "utf-8"
    b: Any = source_bytes
    if b[:3] == b"\xef\xbb\xbf":
        b = b[3:]
    else:
        for line in b.split(b"\n", 2)[:2]:
            t = line.decode("latin-1").strip()
            if not t.startswith("#"):
                if t:
                    break
                continue
            p = t.find("coding")
            if p >= 0 and t[p + 6:p + 7] in (":", "="):
                w = t[p + 7:].strip()
                n = 0
                while n < len(w) and (w[n].isalnum() or w[n] in "-_."):
                    n += 1
                if n:
                    enc = w[:n]
                    break
    text = b.decode(enc)
    return text.replace("\r\n", "\n").replace("\r", "\n")


def source_hash(source_bytes: Any) -> Any:
    raise NotImplementedError("importlib.util.source_hash")


def cache_from_source(path: Any, debug_override: Any = None, *, optimization: Any = None) -> str:
    """dir/x.py -> dir/__pycache__/x.cpython-39.pyc"""
    import os
    import sys
    p = os.fspath(path)
    head, tail = os.path.split(p)
    base, dot, rest = tail.rpartition(".")
    if not base:
        base = rest
    name = "%s.cpython-%d%d" % (base, sys.version_info[0], sys.version_info[1])
    if optimization is not None and str(optimization) != "":
        if not str(optimization).isalnum():
            raise ValueError("%r is not alphanumeric" % (str(optimization),))
        name += ".opt-" + str(optimization)
    return os.path.join(head, "__pycache__", name + ".pyc")


def source_from_cache(path: Any) -> str:
    import os
    p = os.fspath(path)
    head, name = os.path.split(p)
    head, cache = os.path.split(head)
    if cache != "__pycache__":
        raise ValueError("__pycache__ not bottom-level directory in %r" % p)
    if name.count(".") not in (2, 3):
        raise ValueError("expected only 2 or 3 dots in %r" % name)
    return os.path.join(head, name.partition(".")[0] + ".py")


class _FileLoader:
    def __init__(self, fullname: Any, path: Any):
        self.name: Any = fullname
        self.path: Any = path

    def get_filename(self, fullname: Any = None) -> Any:
        return self.path

    def get_data(self, path: Any) -> Any:
        with open(path, "rb") as f:
            return f.read()

    def get_source(self, fullname: Any = None) -> Any:
        return decode_source(self.get_data(self.path))

    def is_package(self, fullname: Any = None) -> bool:
        return str(self.path).rpartition("/")[2].partition(".")[0] == "__init__"

    def create_module(self, spec: Any) -> Any:
        return None

    def exec_module(self, module: Any) -> None:
        f: Any = _run[0]
        if f is None:
            raise ImportError("this build cannot execute %r" % (self.path,))
        f(self.get_source(), module, str(self.path))

    def __repr__(self) -> str:
        return "<importlib.machinery.SourceFileLoader %r %r>" % (self.name, self.path)


class _Module:
    """A module that is made while the program runs."""

    def __init__(self, name: str):
        self.__name__ = name

    def __repr__(self) -> str:
        d: Any = self.__dict__
        f: Any = d.get("__file__")
        return "<module %r%s>" % (d["__name__"], " from %r" % (f,) if f else "")


def spec_from_loader(name: str, loader: Any, *, origin: Any = None, is_package: Any = None) -> Any:
    s: Any = ModuleSpec(name, loader, origin)
    if is_package:
        s.submodule_search_locations = []
    return s


def spec_from_file_location(name: str, location: Any = None, *, loader: Any = None,
                            submodule_search_locations: Any = None) -> Any:
    import os
    where: Any = None if location is None else os.path.abspath(os.fspath(location))
    if loader is None:
        if where is None or not where.endswith(".py"):
            return None
        loader = _FileLoader(name, where)
    s: Any = ModuleSpec(name, loader, where)
    s.has_location = True
    if submodule_search_locations is not None:
        s.submodule_search_locations = submodule_search_locations
    elif loader.is_package(name):
        s.submodule_search_locations = [os.path.dirname(where)]
    return s


def module_from_spec(spec: Any) -> Any:
    m: Any = None
    if spec.loader is not None and hasattr(spec.loader, "create_module"):
        m = spec.loader.create_module(spec)
    if m is None:
        m = _Module(spec.name)
        d: Any = m.__dict__
        d["__spec__"] = spec
        d["__loader__"] = spec.loader
        d["__package__"] = spec.name if spec.submodule_search_locations is not None else spec.parent
        if spec.has_location:
            d["__file__"] = spec.origin
        if spec.submodule_search_locations is not None:
            d["__path__"] = spec.submodule_search_locations
    return m


class LazyLoader:
    def __init__(self, loader: Any):
        self.loader: Any = loader

    @classmethod
    def factory(cls, loader: Any) -> Any:
        return lambda *a, **k: LazyLoader(loader(*a, **k))

    def create_module(self, spec: Any) -> Any:
        return self.loader.create_module(spec)

    def exec_module(self, module: Any) -> None:
        self.loader.exec_module(module)
