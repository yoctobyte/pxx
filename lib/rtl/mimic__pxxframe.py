# SPDX-License-Identifier: 0BSD
"""The types of a traceback, its frame and its code, for Nil Python.

A compiled program keeps no frames. What is caught has one traceback entry that
says so: "(unknown file)", "(unknown function)" and line 0, as logging has it.
"""
from typing import Any


class code:
    def __init__(self, filename: str, name: str, line: int):
        self.co_filename: Any = filename
        self.co_name: Any = name
        self.co_qualname: Any = name
        self.co_firstlineno: Any = line
        self.co_flags = 0
        self.co_argcount = 0
        self.co_varnames = ()

    def replace(self, **kw: Any) -> Any:
        c = code(self.co_filename, self.co_name, self.co_firstlineno)
        for k in kw:
            setattr(c, k, kw[k])
        return c

    def co_lines(self) -> Any:
        return iter([])


class frame:
    def __init__(self, c: Any):
        self.f_code: Any = c
        self.f_globals: Any = {}
        self.f_locals: Any = {}
        self.f_builtins: Any = {}
        self.f_lineno: Any = 0
        self.f_lasti = -1
        self.f_back: Any = None

    def clear(self) -> None:
        self.f_locals = {}


class traceback:
    def __init__(self, tb_next: Any, tb_frame: Any, tb_lasti: Any, tb_lineno: Any):
        self.tb_next: Any = tb_next
        self.tb_frame: Any = tb_frame
        self.tb_lasti: Any = tb_lasti
        self.tb_lineno: Any = tb_lineno
