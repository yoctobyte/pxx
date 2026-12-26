# SPDX-License-Identifier: 0BSD
# loader.exec_module(module): the file's source runs in the interpreter of
# exec(). Imported by the compiler into a file that names exec_module.
import importlib.util
from typing import Any


def _execute(source: str, module: Any, path: str) -> None:
    space: Any = {}
    d: Any = module.__dict__
    for k in d:
        space[k] = d[k]
    exec(source, space)
    for k in space:
        if k != "__builtins__":
            d[k] = space[k]


importlib.util._run[0] = _execute
