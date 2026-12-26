# SPDX-License-Identifier: 0BSD
# pstats: writes what cProfile has, the time of the whole.
import sys
from typing import Any

__all__ = ["Stats", "SortKey"]


class SortKey:
    CALLS = "calls"
    CUMULATIVE = "cumulative"
    FILENAME = "filename"
    LINE = "line"
    NAME = "name"
    NFL = "nfl"
    PCALLS = "pcalls"
    STDNAME = "stdname"
    TIME = "time"


class Stats:
    def __init__(self, *args: Any, stream: Any = None):
        self.stream: Any = stream if stream is not None else sys.stdout
        self.total_tt: Any = 0.0
        self.total_calls: Any = 0
        self.stats: Any = {}
        for a in args:
            self.add(a)

    def add(self, *arg_list: Any) -> Any:
        for a in arg_list:
            if not isinstance(a, str):
                p: Any = a
                p.create_stats()
                self.total_tt += p._pxxtotal
        return self

    def sort_stats(self, *field: Any) -> Any:
        return self

    def strip_dirs(self) -> Any:
        return self

    def reverse_order(self) -> Any:
        return self

    def dump_stats(self, filename: Any) -> None:
        with open(filename, "wb") as f:
            f.write(b"")

    def print_stats(self, *amount: Any) -> Any:
        self.stream.write("         %d function calls in %.3f seconds (this build does not count calls)\n\n"
                          % (self.total_calls, self.total_tt))
        return self

    def print_callers(self, *amount: Any) -> Any:
        return self

    def print_callees(self, *amount: Any) -> Any:
        return self
