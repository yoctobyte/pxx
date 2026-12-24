# SPDX-License-Identifier: 0BSD
"""copyreg: how pickle and copy take a class apart."""
from typing import Any

__all__ = ["pickle", "constructor", "add_extension", "remove_extension", "clear_extension_cache"]

dispatch_table: Any = {}
_extensions: Any = {}


def pickle(ob_type: Any, pickle_function: Any, constructor_ob: Any = None) -> None:
    if not callable(pickle_function):
        raise TypeError("reduction functions must be callable")
    dispatch_table[ob_type] = pickle_function
    if constructor_ob is not None:
        constructor(constructor_ob)


def constructor(object: Any) -> None:
    if not callable(object):
        raise TypeError("constructors must be callable")


def add_extension(module: Any, name: Any, code: Any) -> None:
    code = int(code)
    if not 1 <= code <= 0x7fffffff:
        raise ValueError("code out of range")
    key = (module, name)
    if _extensions.get(key) == code:
        return
    if key in _extensions:
        raise ValueError("key %s is already registered with code %s" % (key, _extensions[key]))
    if code in _extensions.values():
        raise ValueError("code %s is already in use" % code)
    _extensions[key] = code


def remove_extension(module: Any, name: Any, code: Any) -> None:
    key = (module, name)
    if _extensions.get(key) != code:
        raise ValueError("key %s is not registered with code %s" % (key, code))
    del _extensions[key]


def clear_extension_cache() -> None:
    pass
