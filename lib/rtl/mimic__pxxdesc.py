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
    """isinstance(v, property): no value is one"""
