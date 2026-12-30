# SPDX-License-Identifier: 0BSD
"""attrs, the newer face of attr (see mimic__pxxats.py)"""
from typing import Any
from _pxxats import (NOTHING, NothingType, Attribute, AttrsInstance, Converter, Factory, assoc, cmp_using, define, evolve,
                      field, fields, fields_dict, frozen, has, make_class, mutable, resolve_types, validate,
                      asdict as _asdict, astuple as _astuple)

__version__ = "25.4.0"
__title__ = "attrs"


def asdict(inst: Any, *, recurse: Any = True, filter: Any = None, dict_factory: Any = dict,
           retain_collection_types: Any = True, value_serializer: Any = None) -> Any:
    return _asdict(inst, recurse, filter, dict_factory, retain_collection_types, value_serializer)


def astuple(inst: Any, *, recurse: Any = True, filter: Any = None, tuple_factory: Any = tuple,
            retain_collection_types: Any = True) -> Any:
    return _astuple(inst, recurse, filter, tuple_factory, retain_collection_types)
