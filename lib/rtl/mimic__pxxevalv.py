# SPDX-License-Identifier: 0BSD
"""eval, exec, compile, globals and locals as values (PySubEvalValues)."""
import os
from typing import Any


def system(command: str) -> int:
    return os.system(command)


def b_eval(source: Any, globals: Any = None, locals: Any = None) -> Any:
    g: Any = {} if globals is None else globals
    return eval(source, g, g if locals is None else locals)


def b_exec(source: Any, globals: Any = None, locals: Any = None) -> None:
    g: Any = {} if globals is None else globals
    exec(source, g, g if locals is None else locals)


def b_compile(source: Any, filename: Any, mode: Any, flags: Any = 0, dont_inherit: Any = False) -> Any:
    return compile(source, filename, mode)


def b_globals() -> Any:
    raise RuntimeError("globals() called through a value")


def b_locals() -> Any:
    raise RuntimeError("locals() called through a value")


def b_help(*what: Any) -> None:
    raise RuntimeError("help() is not in this library")
