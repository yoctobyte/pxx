# SPDX-License-Identifier: 0BSD
"""mimic__pxxdesc -- staticmethod and classmethod where a program has them as values.

`isinstance(v, (staticmethod, classmethod))`, `@classmethod` on a def in a def.
compiler/pysub.inc (PySubDescValues) puts these in their place. A class of the
program has its methods as they are, so what `C.__dict__` holds is none of them.
"""
from typing import Any


class _pxxdc_staticmethod:
    def __init__(self, f: Any):
        self.__func__ = f
        self.__wrapped__ = f

    def __get__(self, obj: Any, cls: Any = None) -> Any:
        return self.__func__

    def __call__(self, *a, **k) -> Any:
        f: Any = self.__func__
        return f(*a, **k)

    def __repr__(self):
        return "<staticmethod(" + repr(self.__func__) + ")>"


class _pxxdc_classmethod:
    def __init__(self, f: Any):
        self.__func__ = f
        self.__wrapped__ = f

    def __get__(self, obj: Any, cls: Any = None) -> Any:
        f: Any = self.__func__
        c: Any = type(obj) if cls is None else cls

        def bound(*a, **k):
            return f(c, *a, **k)

        return bound

    def __repr__(self):
        return "<classmethod(" + repr(self.__func__) + ")>"


class _pxxdc_property:
    """What `return property(fget, fset, fdel, doc)` gives. The properties a
    class body makes are not made of it."""

    def __init__(self, fget: Any = None, fset: Any = None, fdel: Any = None, doc: Any = None):
        self.fget = fget
        self.fset = fset
        self.fdel = fdel
        self.__doc__ = doc

    def __get__(self, obj: Any, cls: Any = None) -> Any:
        if obj is None:
            return self
        f: Any = self.fget
        if f is None:
            raise AttributeError("property of " + repr(type(obj).__name__) + " object has no getter")
        return f(obj)

    def __set__(self, obj: Any, value: Any):
        f: Any = self.fset
        if f is None:
            raise AttributeError("property of " + repr(type(obj).__name__) + " object has no setter")
        f(obj, value)

    def getter(self, f: Any):
        return _pxxdc_property(f, self.fset, self.fdel, self.__doc__)

    def setter(self, f: Any):
        return _pxxdc_property(self.fget, f, self.fdel, self.__doc__)

    def deleter(self, f: Any):
        return _pxxdc_property(self.fget, self.fset, f, self.__doc__)


_pxxdc_staticmethod.__name__ = "staticmethod"
_pxxdc_classmethod.__name__ = "classmethod"
_pxxdc_property.__name__ = "property"
