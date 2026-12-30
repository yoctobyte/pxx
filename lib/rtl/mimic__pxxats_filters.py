# SPDX-License-Identifier: 0BSD
"""attr.filters (see mimic__pxxats.py)"""
from typing import Any
from _pxxats import Attribute


def _split(what: Any) -> Any:
    names: Any = []
    attrs: Any = []
    types: Any = []
    for w in what:
        if isinstance(w, str):
            names.append(w)
        elif isinstance(w, Attribute):
            attrs.append(w.name)
        else:
            types.append(w)
    return types, names, attrs


def include(*what: Any) -> Any:
    types, names, attrs = _split(what)

    def include_(attribute: Any, value: Any) -> Any:
        return value.__class__ in types or attribute.name in names or attribute.name in attrs

    return include_


def exclude(*what: Any) -> Any:
    types, names, attrs = _split(what)

    def exclude_(attribute: Any, value: Any) -> Any:
        return not (value.__class__ in types or attribute.name in names or attribute.name in attrs)

    return exclude_
