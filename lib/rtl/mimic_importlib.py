# SPDX-License-Identifier: 0BSD
# importlib. What a program imports is settled when it is compiled:
# `m = importlib.import_module("json")` is an import (PySubImportlib); a name
# that is known only at run time names nothing.
from typing import Any

__all__ = ["import_module", "invalidate_caches", "reload"]


def import_module(name: str, package: Any = None) -> Any:
    if name.startswith("."):
        if not package:
            raise TypeError("the 'package' argument is required to perform a relative import for %r" % name)
    raise ModuleNotFoundError("No module named %r" % name)


def invalidate_caches() -> None:
    pass


def reload(module: Any) -> Any:
    return module
