# SPDX-License-Identifier: 0BSD
"""sys.modules of a compiled program: the modules that the files asking for it
import. A module in it has its name and no more, but for those that the
compiler registers with live() (PySubLiveModule)."""
from types import ModuleType
from typing import Any

modules: dict[str, Any] = {}


class _Live(ModuleType):
    def __init__(self, name: str, names: Any) -> None:
        ModuleType.__init__(self, name)
        self._pxx_names: Any = names

    def __getattr__(self, name: str) -> Any:
        d: Any = self._pxx_names()
        if name in d:
            return d[name]
        raise AttributeError("module '" + self.__name__ + "' has no attribute '" + name + "'")


def live(name: str, names: Any) -> None:
    modules[name] = _Live(name, names)


def note(names: str, me: str) -> None:
    for n in ["sys", "builtins", "__main__", me] + names.split():
        if n not in modules:
            modules[n] = ModuleType(n)
