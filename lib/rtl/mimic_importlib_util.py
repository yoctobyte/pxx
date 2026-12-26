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
