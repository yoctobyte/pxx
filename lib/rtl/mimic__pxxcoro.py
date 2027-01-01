# SPDX-License-Identifier: 0BSD
"""What `async def` and `await` stand on: the compiler writes an `async def` as a
generator and a def that returns a coroutine over it, and `await e` as
`yield from awaitable(e)`."""
from typing import Any


class coroutine:
    def __init__(self, gen: Any, name: str = "<listcomp>", qualname: str = ""):
        self.cr_gen: Any = gen
        self.__name__ = name
        self.__qualname__ = qualname or name
        self.cr_done = False
        self.cr_running = False
        self.cr_begun = False

    def _end(self) -> None:
        if self.cr_done:
            raise RuntimeError("cannot reuse already awaited coroutine")
        if self.cr_running:
            raise ValueError("coroutine already executing")

    def send(self, value: Any) -> Any:
        self._end()
        self.cr_running = True
        self.cr_begun = True
        going = False
        try:
            r = self.cr_gen.send(value)
            going = True
            return r
        finally:
            self.cr_running = False
            if not going:
                self.cr_done = True

    def throw(self, typ: Any, val: Any = None, tb: Any = None) -> Any:
        self._end()
        self.cr_running = True
        self.cr_begun = True
        going = False
        try:
            r = self.cr_gen.throw(typ if val is None else val)
            going = True
            return r
        finally:
            self.cr_running = False
            if not going:
                self.cr_done = True

    def close(self) -> None:
        self.cr_done = True
        self.cr_gen.close()

    def __await__(self) -> Any:
        self._end()
        self.cr_done = True
        return self.cr_gen

    def __repr__(self) -> str:
        return "<coroutine object " + self.__qualname__ + " at " + hex(id(self)) + ">"


def awaitable(x: Any) -> Any:
    if isinstance(x, coroutine):
        return x.__await__()
    if not hasattr(x, "__await__"):
        raise TypeError("'" + type(x).__name__ + "' object can't be awaited")
    return x.__await__()


class Wrapped:
    """what an async generator yields, told from what its awaits pass on"""
    def __init__(self, v: Any):
        self.v: Any = v


class async_generator:
    def __init__(self, gen: Any, name: str = "<genexpr>", qualname: str = ""):
        self.ag_gen: Any = gen
        self.__name__ = name
        self.__qualname__ = qualname or name
        self.ag_done = False
        self.ag_begun = False
        self.ag_running = False

    def __aiter__(self) -> Any:
        return self

    def __anext__(self) -> Any:
        return coroutine(self._step(None, None), "__anext__")

    def asend(self, value: Any) -> Any:
        return coroutine(self._step(value, None), "asend")

    def athrow(self, typ: Any, val: Any = None, tb: Any = None) -> Any:
        e: Any = typ if val is None else val
        if isinstance(e, type):
            e = e()
        return coroutine(self._step(None, e), "athrow")

    def aclose(self) -> Any:
        return coroutine(self._close(), "aclose")

    def _step(self, value: Any, exc: Any) -> Any:
        if self.ag_running:
            raise RuntimeError("anext(): asynchronous generator is already running")
        if self.ag_done:
            raise StopAsyncIteration
        if exc is not None and not self.ag_begun:
            self.ag_done = True
            self.ag_gen.close()
            raise exc
        if value is not None and not self.ag_begun:
            raise TypeError("can't send non-None value to a just-started async generator")
        self.ag_begun = True
        self.ag_running = True
        v: Any = value
        e: Any = exc
        r: Any = None
        going = True
        try:
            while going:
                try:
                    if e is not None:
                        r = self.ag_gen.throw(e)
                    else:
                        r = self.ag_gen.send(v)
                except StopIteration:
                    self.ag_done = True
                    going = False
                except BaseException:
                    self.ag_done = True
                    raise
                if going:
                    if isinstance(r, Wrapped):
                        return r.v
                    v = None
                    e = None
                    try:
                        v = yield r
                    except BaseException as x:
                        e = x
        finally:
            self.ag_running = False
        raise StopAsyncIteration

    def _close(self) -> Any:
        if self.ag_done:
            return None
        if not self.ag_begun:
            self.ag_done = True
            self.ag_gen.close()
            return None
        try:
            yield from self._step(None, GeneratorExit())
        except (StopAsyncIteration, GeneratorExit):
            return None
        raise RuntimeError("async generator ignored GeneratorExit")

    def __repr__(self) -> str:
        return "<async_generator object " + self.__qualname__ + " at " + hex(id(self)) + ">"


def aiter_(x: Any) -> Any:
    if not hasattr(x, "__aiter__"):
        raise TypeError("'" + type(x).__name__ + "' object is not an async iterable")
    it: Any = x.__aiter__()
    if not hasattr(it, "__anext__"):
        raise TypeError("aiter() returned not an async iterator of type '" + type(it).__name__ + "'")
    return it


def _next_or(step: Any, default: Any) -> Any:
    try:
        return (yield from awaitable(step))
    except StopAsyncIteration:
        return default


def anext_(it: Any, *default: Any) -> Any:
    if not hasattr(it, "__anext__"):
        raise TypeError("'" + type(it).__name__ + "' object is not an async iterator")
    step: Any = it.__anext__()
    if not default:
        return step
    return coroutine(_next_or(step, default[0]), "anext")


class AsyncIter:
    """the loop of an `async for`"""
    def __init__(self, x: Any):
        if not hasattr(x, "__aiter__"):
            raise TypeError("'async for' requires an object with __aiter__ method, got " + type(x).__name__)
        self.it: Any = x.__aiter__()
        if not hasattr(self.it, "__anext__"):
            raise TypeError("'async for' received an object from __aiter__ that does not implement __anext__: "
                            + type(self.it).__name__)
        self.v: Any = None
        self.over = False

    def step(self) -> Any:
        try:
            self.v = yield from awaitable(self.it.__anext__())
        except StopAsyncIteration:
            self.v = None
            self.over = True
            return False
        return True


class AsyncWith:
    """what an `async with` holds"""
    def __init__(self, cm: Any):
        if not hasattr(cm, "__aenter__") or not hasattr(cm, "__aexit__"):
            raise TypeError("'" + type(cm).__name__ + "' object does not support the asynchronous context manager protocol"
                            + ("" if hasattr(cm, "__aexit__") else " (missed __aexit__ method)"))
        self.cm: Any = cm
        self.left = False

    def enter(self) -> Any:
        return (yield from awaitable(self.cm.__aenter__()))

    def leave(self, e: Any) -> Any:
        self.left = True
        r: Any = yield from awaitable(self.cm.__aexit__(type(e), e, e.__traceback__))
        return bool(r)

    def done(self) -> Any:
        if not self.left:
            self.left = True
            yield from awaitable(self.cm.__aexit__(None, None, None))


Coroutine = coroutine
AsyncGenerator = async_generator
