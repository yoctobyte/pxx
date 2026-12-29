# SPDX-License-Identifier: 0BSD
"""sys.modules of a compiled program: the modules that the files asking for it
import. A module in it has its name and no more."""
from types import ModuleType
from typing import Any

modules: dict[str, Any] = {}


def note(names: str, me: str) -> None:
    for n in ["sys", "builtins", "__main__", me] + names.split():
        if n not in modules:
            modules[n] = ModuleType(n)
