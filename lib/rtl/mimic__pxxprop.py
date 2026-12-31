# SPDX-License-Identifier: 0BSD
"""The base of `class X(property)` (PySubPropBases)."""
from typing import Any


class Property:
    def __init__(self, fget: Any = None, fset: Any = None, fdel: Any = None, doc: Any = None) -> None:
        self.fget: Any = fget
        self.fset: Any = fset
        self.fdel: Any = fdel
        if doc is None and fget is not None:
            doc = getattr(fget, "__doc__", None)
        self.__doc__ = doc

    def __get__(self, obj: Any, owner: Any = None) -> Any:
        if obj is None:
            return self
        if self.fget is None:
            raise AttributeError("property has no getter")
        return self.fget(obj)

    def __set__(self, obj: Any, value: Any) -> None:
        if self.fset is None:
            raise AttributeError("property has no setter")
        self.fset(obj, value)

    def __delete__(self, obj: Any) -> None:
        if self.fdel is None:
            raise AttributeError("property has no deleter")
        self.fdel(obj)

    def getter(self, f: Any) -> Any:
        return type(self)(f, self.fset, self.fdel, self.__doc__)

    def setter(self, f: Any) -> Any:
        return type(self)(self.fget, f, self.fdel, self.__doc__)

    def deleter(self, f: Any) -> Any:
        return type(self)(self.fget, self.fset, f, self.__doc__)
