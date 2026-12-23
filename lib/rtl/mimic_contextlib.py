# SPDX-License-Identifier: 0BSD
"""mimic_contextlib -- the parts of CPython's `contextlib` a program reaches.

`@contextmanager` itself is dropped by the lexer (PyLexDecoratorKind): the
cursor a generator call returns has __enter__ and __exit__ of its own (TPyIter
in pylib). The function below is for `contextmanager(f)` as a call.
"""


def contextmanager(func):
    return func


class suppress:
    """`with suppress(KeyError, OSError):` -- those exceptions end the block."""

    def __init__(self, *exceptions):
        self._exceptions = exceptions

    def __enter__(self):
        return None

    def __exit__(self, exctype, excinst, exctb):
        if exctype is None:
            return False
        return isinstance(excinst, self._exceptions)


class closing:
    """`with closing(thing) as t:` -- calls thing.close() at the end."""

    def __init__(self, thing):
        self.thing = thing

    def __enter__(self):
        return self.thing

    def __exit__(self, *exc_info):
        self.thing.close()


class nullcontext:
    """A context manager that does nothing; `as` binds enter_result."""

    def __init__(self, enter_result=None):
        self.enter_result = enter_result

    def __enter__(self):
        return self.enter_result

    def __exit__(self, *excinfo):
        pass
