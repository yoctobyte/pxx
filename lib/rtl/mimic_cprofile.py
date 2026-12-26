# SPDX-License-Identifier: 0BSD
# cProfile: a compiled program does not report its calls. What is here takes the
# time of the whole, so that a program with a --profile option builds and runs.
import time
from typing import Any

import pstats

__all__ = ["run", "runctx", "Profile"]


class Profile:
    def __init__(self, timer: Any = None, timeunit: Any = 0.0, subcalls: Any = True, builtins: Any = True):
        self._pxxtotal: Any = 0.0
        self._pxxfrom: Any = None
        self.stats: Any = {}

    def enable(self, subcalls: Any = True, builtins: Any = True) -> None:
        if self._pxxfrom is None:
            self._pxxfrom = time.perf_counter()

    def disable(self) -> None:
        if self._pxxfrom is not None:
            self._pxxtotal += time.perf_counter() - self._pxxfrom
            self._pxxfrom = None

    def clear(self) -> None:
        self._pxxtotal = 0.0

    def create_stats(self) -> None:
        self.disable()

    def getstats(self) -> Any:
        return []

    def print_stats(self, sort: Any = -1) -> None:
        pstats.Stats(self).sort_stats(sort).print_stats()

    def dump_stats(self, file: Any) -> None:
        self.create_stats()
        with open(file, "wb") as f:
            f.write(b"")

    def runcall(self, func: Any, /, *args: Any, **kw: Any) -> Any:
        self.enable()
        try:
            return func(*args, **kw)
        finally:
            self.disable()

    def run(self, cmd: str) -> Any:
        raise NotImplementedError("Profile.run: this build profiles runcall() and with-blocks only")

    def runctx(self, cmd: str, globals: Any, locals: Any) -> Any:
        return self.run(cmd)

    def __enter__(self) -> Any:
        self.enable()
        return self

    def __exit__(self, a: Any, b: Any, c: Any) -> Any:
        self.disable()
        return None


def run(statement: str, filename: Any = None, sort: Any = -1) -> None:
    Profile().run(statement)


def runctx(statement: str, globals: Any, locals: Any, filename: Any = None, sort: Any = -1) -> None:
    Profile().run(statement)
