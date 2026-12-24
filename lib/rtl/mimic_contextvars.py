# SPDX-License-Identifier: 0BSD
"""Context variables. There is one current context; every thread shares it."""
from typing import Any


class _Missing:
    def __repr__(self):
        return "<Token.MISSING>"


_NONE = _Missing()


class Token:
    MISSING = _NONE

    def __init__(self, context: Any, var: Any, old_value: Any):
        self._context = context
        self.var = var
        self.old_value = old_value
        self._used = False

    def __enter__(self) -> Any:
        return self

    def __exit__(self, a: Any, b: Any, c: Any):
        self.var.reset(self)
        return False


_current: Any = None


class Context:
    def __init__(self):
        self._values = {}
        self._entered = False

    def run(self, callable: Any, *args, **kwargs) -> Any:
        global _current
        if self._entered:
            raise RuntimeError("cannot enter context: %r is already entered" % (self,))
        before = _current
        self._entered = True
        _current = self
        try:
            return callable(*args, **kwargs)
        finally:
            _current = before
            self._entered = False

    def copy(self) -> Any:
        c = Context()
        c._values = dict(self._values)
        return c

    def __getitem__(self, var: Any) -> Any:
        return self._values[var]

    def __contains__(self, var: Any):
        return var in self._values

    def __iter__(self) -> Any:
        return iter(list(self._values))

    def __len__(self):
        return len(self._values)

    def get(self, var: Any, default: Any = None) -> Any:
        return self._values.get(var, default)

    def keys(self) -> Any:
        return self._values.keys()

    def values(self) -> Any:
        return self._values.values()

    def items(self) -> Any:
        return self._values.items()


_current = Context()


def copy_context() -> Any:
    return _current.copy()


class ContextVar:
    def __init__(self, name, *, default: Any = _NONE):
        self.name = name
        self._default = default

    def get(self, default: Any = _NONE) -> Any:
        values = _current._values
        if self in values:
            return values[self]
        if default is not _NONE:
            return default
        if self._default is not _NONE:
            return self._default
        raise LookupError(self)

    def set(self, value: Any) -> Any:
        values = _current._values
        t = Token(_current, self, values[self] if self in values else _NONE)
        values[self] = value
        return t

    def reset(self, token: Any):
        if token._used:
            raise RuntimeError("Token has already been used once")
        if token.var is not self:
            raise ValueError("Token was created by a different ContextVar")
        if token._context is not _current:
            raise ValueError("Token was created in a different Context")
        token._used = True
        if token.old_value is _NONE:
            del _current._values[self]
        else:
            _current._values[self] = token.old_value
