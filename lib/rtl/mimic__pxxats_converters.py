# SPDX-License-Identifier: 0BSD
"""attr.converters (see mimic__pxxats.py)"""
from typing import Any
from _pxxats import NOTHING, Factory, pipe


def optional(converter: Any) -> Any:
    def optional_converter(val: Any) -> Any:
        if val is None:
            return None
        return converter(val)

    return optional_converter


def default_if_none(default: Any = NOTHING, factory: Any = None) -> Any:
    if default is NOTHING and factory is None:
        raise TypeError("Must pass either `default` or `factory`.")
    if default is not NOTHING and factory is not None:
        raise TypeError("Must pass either `default` or `factory` but not both.")
    if factory is not None:
        default = Factory(factory)
    if isinstance(default, Factory) and default.takes_self:
        raise ValueError("`takes_self` is not supported by default_if_none.")

    def default_if_none_converter(val: Any) -> Any:
        if val is not None:
            return val
        if isinstance(default, Factory):
            return default.factory()
        return default

    return default_if_none_converter


def to_bool(val: Any) -> Any:
    if isinstance(val, str):
        val = val.lower()
    if val in (True, "true", "t", "yes", "y", "on", "1", 1):
        return True
    if val in (False, "false", "f", "no", "n", "off", "0", 0):
        return False
    raise ValueError("Cannot convert value to bool: " + repr(val))
