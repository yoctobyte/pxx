# SPDX-License-Identifier: 0BSD
"""types for Nil Python: the names of the interpreter's own types.

Code objects, frames and descriptors do not exist in a compiled program: their
types are here so that `isinstance(x, types.CodeType)` answers False.
"""
from typing import Any

from _pxxcoro import async_generator as AsyncGeneratorType, coroutine as CoroutineType


def _function():
    pass


def _generator():
    yield None


class _C:
    def m(self):
        pass


FunctionType = type(_function)
LambdaType = FunctionType
MethodType = type(_C().m)
BuiltinFunctionType = type([].append)
BuiltinMethodType = BuiltinFunctionType
GeneratorType = type(_generator())
NoneType = type(None)
EllipsisType = type(...)
NotImplementedType = type(NotImplemented)


class CodeType:
    pass


class FrameType:
    pass


class TracebackType:
    pass


class CellType:
    def __init__(self, contents: Any = None):
        self.cell_contents = contents


class GetSetDescriptorType:
    pass


class MemberDescriptorType:
    pass


class WrapperDescriptorType:
    pass


class MethodWrapperType:
    pass


class MethodDescriptorType:
    pass


class ClassMethodDescriptorType:
    pass


class CapsuleType:
    pass


class ModuleType:
    """A module made by the program: a name to hang attributes on."""

    def __init__(self, name, doc=None):
        self.__name__ = name
        self.__doc__ = doc

    def __repr__(self):
        return "<module " + repr(self.__name__) + ">"


class SimpleNamespace:
    def __init__(self, mapping=None, /, **kwargs):
        if mapping is not None:
            for k in mapping:
                setattr(self, k, mapping[k])
        for k in kwargs:
            setattr(self, k, kwargs[k])

    def __repr__(self):
        d = self.__dict__
        return "namespace(" + ", ".join([k + "=" + repr(d[k]) for k in d]) + ")"

    def __eq__(self, other):
        if isinstance(other, SimpleNamespace):
            return self.__dict__ == other.__dict__
        return NotImplemented


class mappingproxy:
    """A read-only view of a mapping: it sees the mapping's later changes."""

    def __init__(self, mapping: Any):
        if isinstance(mapping, (list, tuple, str, int, float)) or mapping is None:
            raise TypeError("mappingproxy() argument must be a mapping, not "
                            + type(mapping).__name__)
        self._m = mapping

    def __getitem__(self, key: Any):
        return self._m[key]

    def __setitem__(self, key: Any, value: Any):
        raise TypeError("'mappingproxy' object does not support item assignment")

    def __delitem__(self, key: Any):
        raise TypeError("'mappingproxy' object does not support item deletion")

    def __contains__(self, key: Any):
        return key in self._m

    def __len__(self):
        return len(self._m)

    def __iter__(self):
        return iter(self._m)

    def __reversed__(self):
        return reversed(list(self._m))

    def __eq__(self, other: Any):
        if isinstance(other, mappingproxy):
            return self._m == other._m
        return self._m == other

    def __or__(self, other: Any):
        if isinstance(other, mappingproxy):
            return dict(self._m) | dict(other._m)
        return dict(self._m) | other

    def __repr__(self):
        return "mappingproxy(" + repr(self._m) + ")"

    def __str__(self):
        return str(self._m)

    def get(self, key: Any, default: Any = None):
        return self._m.get(key, default)

    def keys(self):
        return self._m.keys()

    def values(self):
        return self._m.values()

    def items(self):
        return self._m.items()

    def copy(self):
        return self._m.copy()


MappingProxyType = mappingproxy


class DynamicClassAttribute:
    """A property an instance has, read through its getter."""

    def __init__(self, fget: Any = None, fset: Any = None, fdel: Any = None,
                 doc: Any = None):
        self.fget = fget
        self.fset = fset
        self.fdel = fdel

    def __get__(self, obj: Any, owner: Any = None):
        if obj is None:
            raise AttributeError()
        if self.fget is None:
            raise AttributeError("unreadable attribute")
        return self.fget(obj)

    def __set__(self, obj: Any, value: Any):
        if self.fset is None:
            raise AttributeError("can't set attribute")
        self.fset(obj, value)


def coroutine(func: Any):
    return func


def resolve_bases(bases: Any):
    return bases
