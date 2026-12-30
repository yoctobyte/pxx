# SPDX-License-Identifier: 0BSD
"""Gives sys.exc_info()[2] and e.__traceback__ a traceback, for Nil Python.

compiler/pysub.inc (PySubTraceback) imports it into a file that reads tb_next,
tb_frame, tb_lineno or __traceback__; elsewhere those are None.
"""
from typing import Any

from _pxxframe import code, frame, traceback


def _maker(on: Any) -> Any:
    # a closure: what pylib calls it with is installed where one is made
    def make(e: Any) -> Any:
        if not on:
            return None
        return traceback(None, frame(code("(unknown file)", "(unknown function)", 0)), -1, 0)
    return make


pytb_set(_maker(True))
