# SPDX-License-Identifier: 0BSD
"""x.__get__(obj, cls) of a value that may be a function (PySubGetOf)."""
import types
from typing import Any


def get(f: Any, obj: Any = None, cls: Any = None) -> Any:
    if isinstance(f, types.MethodType):
        return f
    if isinstance(f, (types.FunctionType, types.BuiltinFunctionType)):
        return f if obj is None else types.MethodType(f, obj)
    d: Any = f      # no parameter, so the call stays what it is
    return d.__get__(obj, cls)
