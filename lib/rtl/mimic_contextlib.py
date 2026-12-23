# SPDX-License-Identifier: 0BSD
"""mimic_contextlib -- the parts of CPython's `contextlib` a program reaches.

`@contextmanager` itself is dropped by the lexer (PyLexDecoratorKind): the
cursor a generator call returns has __enter__ and __exit__ of its own (TPyIter
in pylib). The function below is for `contextmanager(f)` as a call.
"""


def contextmanager(func):
    return func
