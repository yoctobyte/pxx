# SPDX-License-Identifier: 0BSD
"""Context variables. Every thread has a current context, empty at first."""
from typing import Any

import _pxxctx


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


def _current() -> Any:
    c: Any = _pxxctx.px_cvars_get()
    if c is None:
        c = Context()
        _pxxctx.px_cvars_set(c)
    return c


class Context:
    def __init__(self):
        self._values = {}
        self._entered = False

    def run(self, callable: Any, *args, **kwargs) -> Any:
        if self._entered:
            raise RuntimeError("cannot enter context: %r is already entered" % (self,))
        before: Any = _current()
        self._entered = True
        _pxxctx.px_cvars_set(self)
        try:
            return callable(*args, **kwargs)
        finally:
            _pxxctx.px_cvars_set(before)
            self._entered = False

    def _run_with(self, f: Any, args: Any) -> None:
        # run(f, *args), as asyncio's loop does it for every step
        if self._entered:
            raise RuntimeError("cannot enter context: %r is already entered" % (self,))
        before: Any = _current()
        self._entered = True
        _pxxctx.px_cvars_set(self)
        try:
            f(*args)
        finally:
            _pxxctx.px_cvars_set(before)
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


def copy_context() -> Any:
    return _current().copy()


class ContextVar:
    def __init__(self, name, *, default: Any = _NONE):
        self.name = name
        self._default = default

    def get(self, default: Any = _NONE) -> Any:
        values = _current()._values
        if self in values:
            return values[self]
        if default is not _NONE:
            return default
        if self._default is not _NONE:
            return self._default
        raise LookupError(self)

    def set(self, value: Any) -> Any:
        now: Any = _current()
        values = now._values
        t = Token(now, self, values[self] if self in values else _NONE)
        values[self] = value
        return t

    def reset(self, token: Any):
        if token._used:
            raise RuntimeError("Token has already been used once")
        if token.var is not self:
            raise ValueError("Token was created by a different ContextVar")
        now: Any = _current()
        if token._context is not now:
            raise ValueError("Token was created in a different Context")
        token._used = True
        if token.old_value is _NONE:
            del now._values[self]
        else:
            now._values[self] = token.old_value
