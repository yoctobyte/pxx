# SPDX-License-Identifier: 0BSD
"""attr.setters (see mimic__pxxats.py)"""
from typing import Any
from _pxxats import NO_OP, _pipe_setters, _set_convert, _set_validate, FrozenAttributeError


def pipe(*setters: Any) -> Any:
    return _pipe_setters(setters)


def frozen(instance: Any, attribute: Any, new_value: Any) -> Any:
    raise FrozenAttributeError()


def validate(instance: Any, attrib: Any, new_value: Any) -> Any:
    return _set_validate(instance, attrib, new_value)


def convert(instance: Any, attrib: Any, new_value: Any) -> Any:
    return _set_convert(instance, attrib, new_value)
