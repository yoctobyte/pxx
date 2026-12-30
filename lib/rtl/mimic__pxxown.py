# SPDX-License-Identifier: 0BSD
"""The modules of the program that exec'd code may import. A file that has
`from pkg.mod import ..` in a string, and imports pkg.mod itself, notes here what
that module has; see PySubExecImports in the compiler."""
from typing import Any

modules: dict[str, Any] = {}


def note(name: str, names: Any) -> None:
    if name in modules:
        modules[name].append(names)      # two files, each with the names it needs
    else:
        modules[name] = [names]


class OwnModule:
    def __init__(self, name: str):
        self.__name__ = name
        self._pxx_names: dict[str, Any] = {}
        for f in modules.get(name, ()):
            self._pxx_names.update(f())

    def _pxx_has(self, name: str) -> bool:
        return name in self._pxx_names

    def __getattr__(self, name: str) -> Any:
        if name in self._pxx_names:
            return self._pxx_names[name]
        whole = self.__name__ + "." + name
        if find(whole):
            return OwnModule(whole)
        raise AttributeError("module '" + self.__name__ + "' has no attribute '" + name + "'")

    def __repr__(self) -> str:
        return "<module '" + self.__name__ + "'>"


def find(name: str) -> bool:
    """Is name one of them, or a package around one?"""
    if name in modules:
        return True
    for n in modules:
        if n.startswith(name + "."):
            return True
    return False
