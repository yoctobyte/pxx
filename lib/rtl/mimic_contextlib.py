# SPDX-License-Identifier: 0BSD
"""mimic_contextlib -- the parts of CPython's `contextlib` a program reaches.

`@contextmanager` itself is dropped by the lexer (PyLexDecoratorKind): the
cursor a generator call returns has __enter__ and __exit__ of its own (TPyIter
in pylib). The function below is for `contextmanager(f)` as a call.
"""
from typing import Any



def contextmanager(func):
    return func


class ContextDecorator:
    """A base for context managers that may decorate a function too."""

    def _recreate_cm(self) -> Any:
        return self

    def __call__(self, func: Any) -> Any:
        def inner(*args: Any, **kwds: Any) -> Any:
            cm: Any = self._recreate_cm()
            with cm:
                return func(*args, **kwds)
        inner.__name__ = func.__name__
        return inner



class _GeneratorContextManager(ContextDecorator):
    """What a library derives from to make a context manager of a generator."""

    def __init__(self, func: Any, args: Any, kwds: Any):
        self.gen: Any = func(*args, **kwds)
        self.func: Any = func
        self.args: Any = args
        self.kwds: Any = kwds

    def _recreate_cm(self) -> Any:
        return self.__class__(self.func, self.args, self.kwds)

    def __enter__(self) -> Any:
        try:
            return next(self.gen)
        except StopIteration:
            raise RuntimeError("generator didn't yield")

    def __exit__(self, typ: Any, value: Any, traceback: Any) -> Any:
        if typ is None:
            try:
                next(self.gen)
            except StopIteration:
                return False
            raise RuntimeError("generator didn't stop")
        try:
            self.gen.throw(value)
        except StopIteration as exc:
            return exc is not value
        except BaseException as exc:
            if exc is not value:
                raise
            return False
        raise RuntimeError("generator didn't stop after throw()")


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


class aclosing:
    """`async with aclosing(agen) as a:` -- awaits agen.aclose() at the end."""

    def __init__(self, thing):
        self.thing = thing

    async def __aenter__(self):
        return self.thing

    async def __aexit__(self, *exc_info):
        await self.thing.aclose()


class nullcontext:
    """A context manager that does nothing; `as` binds enter_result."""

    def __init__(self, enter_result=None):
        self.enter_result = enter_result

    def __enter__(self):
        return self.enter_result

    def __exit__(self, *excinfo):
        pass


class redirect_stdout:
    """`with redirect_stdout(f):` -- print() and sys.stdout.write go to f."""

    def __init__(self, new_target):
        self._new_target = new_target
        self._old_targets = []

    def __enter__(self):
        self._old_targets.append(pysys_current(1))
        pysys_assign(1, self._new_target)
        return self._new_target

    def __exit__(self, exctype, excinst, exctb):
        pysys_assign(1, self._old_targets.pop())


class redirect_stderr:
    """The same for sys.stderr."""

    def __init__(self, new_target):
        self._new_target = new_target
        self._old_targets = []

    def __enter__(self):
        self._old_targets.append(pysys_current(2))
        pysys_assign(2, self._new_target)
        return self._new_target

    def __exit__(self, exctype, excinst, exctb):
        pysys_assign(2, self._old_targets.pop())


class chdir:
    """`with chdir(path):` -- another working directory inside the block."""

    def __init__(self, path):
        self.path = path
        self._old = []

    def __enter__(self):
        import os
        self._old.append(os.getcwd())
        os.chdir(self.path)

    def __exit__(self, *excinfo):
        import os
        os.chdir(self._old.pop())


class AbstractContextManager:
    """A base class: __enter__ gives the object itself."""

    def __enter__(self):
        return self

    def __exit__(self, exc_type, exc_value, traceback):
        return None


class ExitStack:
    """Several context managers and callbacks, left in reverse order."""

    def __init__(self):
        self._todo = []

    def enter_context(self, cm: Any) -> Any:
        r = cm.__enter__()
        self._todo.append((0, cm, (), {}))
        return r

    def push(self, exit: Any) -> Any:
        self._todo.append((0 if hasattr(exit, "__exit__") else 1, exit, (), {}))
        return exit

    def callback(self, callback: Any, /, *args, **kwds) -> Any:
        self._todo.append((2, callback, args, kwds))
        return callback

    def pop_all(self) -> Any:
        other = ExitStack()
        other._todo = self._todo
        self._todo = []
        return other

    def close(self):
        self.__exit__(None, None, None)

    def __enter__(self) -> Any:
        return self

    def __exit__(self, t: Any, exc: Any, tb: Any) -> Any:
        had = exc is not None
        raised = False
        while self._todo:
            kind, what, args, kwds = self._todo.pop()
            try:
                if kind == 0:
                    ended = what.__exit__(type(exc) if exc is not None else None, exc, tb)
                elif kind == 1:
                    ended = what(type(exc) if exc is not None else None, exc, tb)
                else:
                    ended = False
                    if kwds:
                        what(*args, **kwds)
                    else:
                        what(*args)
                if ended and exc is not None:
                    exc = None
                    raised = False
            except Exception as e:
                exc = e
                raised = True
        if raised:
            raise exc
        return had and exc is None
