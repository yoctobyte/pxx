# SPDX-License-Identifier: 0BSD
"""The async half of CPython's contextlib. `from contextlib import
asynccontextmanager` is an import of this module (PySubMovedNames)."""
from typing import Any


class _AsyncGeneratorContextManager:
    def __init__(self, func: Any, args: Any, kwds: Any):
        self.gen: Any = func(*args, **kwds)
        self.func: Any = func
        self.args: Any = args
        self.kwds: Any = kwds

    def __call__(self, func: Any) -> Any:
        async def inner(*args: Any, **kwds: Any) -> Any:
            async with _AsyncGeneratorContextManager(self.func, self.args, self.kwds):
                return await func(*args, **kwds)
        inner.__name__ = func.__name__
        return inner

    async def __aenter__(self) -> Any:
        try:
            return await self.gen.__anext__()
        except StopAsyncIteration:
            raise RuntimeError("generator didn't yield") from None

    async def __aexit__(self, typ: Any, value: Any, traceback: Any) -> Any:
        if typ is None:
            try:
                await self.gen.__anext__()
            except StopAsyncIteration:
                return False
            try:
                raise RuntimeError("generator didn't stop")
            finally:
                await self.gen.aclose()
        if value is None:
            value = typ()
        try:
            await self.gen.athrow(value)
        except StopAsyncIteration as exc:
            return exc is not value
        except RuntimeError as exc:
            if exc is value:
                return False
            if isinstance(value, (StopIteration, StopAsyncIteration)) and exc.__cause__ is value:
                return False
            raise
        except BaseException as exc:
            if exc is not value:
                raise
            return False
        try:
            raise RuntimeError("generator didn't stop after athrow()")
        finally:
            await self.gen.aclose()


def asynccontextmanager(func: Any) -> Any:
    def helper(*args: Any, **kwds: Any) -> Any:
        return _AsyncGeneratorContextManager(func, args, kwds)
    helper.__name__ = func.__name__
    helper.__doc__ = func.__doc__
    return helper


class AbstractAsyncContextManager:
    async def __aenter__(self) -> Any:
        return self

    async def __aexit__(self, exc_type: Any, exc_value: Any, traceback: Any) -> Any:
        return None


class aclosing(AbstractAsyncContextManager):
    def __init__(self, thing: Any):
        self.thing: Any = thing

    async def __aenter__(self) -> Any:
        return self.thing

    async def __aexit__(self, *exc_info: Any) -> Any:
        await self.thing.aclose()


class AsyncExitStack:
    """Several context managers and callbacks of both kinds, left in reverse order."""

    def __init__(self) -> None:
        self._todo: Any = []

    def enter_context(self, cm: Any) -> Any:
        r: Any = cm.__enter__()
        self._todo.append((0, cm, (), {}))
        return r

    async def enter_async_context(self, cm: Any) -> Any:
        if not hasattr(cm, "__aenter__") or not hasattr(cm, "__aexit__"):
            raise TypeError("'" + type(cm).__name__ + "' object does not support the asynchronous context manager protocol")
        r: Any = await cm.__aenter__()
        self._todo.append((3, cm, (), {}))
        return r

    def push(self, exit: Any) -> Any:
        self._todo.append((0 if hasattr(exit, "__exit__") else 1, exit, (), {}))
        return exit

    def push_async_exit(self, exit: Any) -> Any:
        self._todo.append((3 if hasattr(exit, "__aexit__") else 4, exit, (), {}))
        return exit

    def callback(self, callback: Any, /, *args: Any, **kwds: Any) -> Any:
        self._todo.append((2, callback, args, kwds))
        return callback

    def push_async_callback(self, callback: Any, /, *args: Any, **kwds: Any) -> Any:
        self._todo.append((5, callback, args, kwds))
        return callback

    def pop_all(self) -> Any:
        other: Any = AsyncExitStack()
        other._todo = self._todo
        self._todo = []
        return other

    async def aclose(self) -> None:
        await self.__aexit__(None, None, None)

    async def __aenter__(self) -> Any:
        return self

    async def __aexit__(self, t: Any, exc: Any, tb: Any) -> Any:
        had = exc is not None
        raised = False
        while self._todo:
            kind, what, args, kwds = self._todo.pop()
            typ: Any = type(exc) if exc is not None else None
            ended: Any = False
            try:
                if kind == 0:
                    ended = what.__exit__(typ, exc, tb)
                elif kind == 1:
                    ended = what(typ, exc, tb)
                elif kind == 2:
                    what(*args, **kwds)
                elif kind == 3:
                    ended = await what.__aexit__(typ, exc, tb)
                elif kind == 4:
                    ended = await what(typ, exc, tb)
                else:
                    await what(*args, **kwds)
                if ended and exc is not None:
                    exc = None
                    raised = False
            except BaseException as e:
                exc = e
                raised = True
        if raised:
            raise exc
        return had and exc is None
