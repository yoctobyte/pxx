# SPDX-License-Identifier: 0BSD
"""codeop: whether what was typed at a prompt is a whole statement."""
from typing import Any
import _pxxexec

__all__ = ["compile_command", "Compile", "CommandCompiler"]


def _whole(source: str, filename: str, symbol: str) -> Any:
    if symbol == "eval":
        text = source.strip()
        return _pxxexec.run_compile(text, filename, "eval") if text else None
    if symbol == "exec":
        return _pxxexec.run_compile(source, filename, "exec")
    if symbol != "single":
        raise ValueError("compile() mode must be 'exec', 'eval' or 'single'")
    return _pxxexec.run_command(source, filename, True)


def compile_command(source, filename="<input>", symbol="single", flags=0):
    """A code object, None when more has to be typed, or a SyntaxError."""
    return _whole(source, filename, symbol)


class Compile:
    def __init__(self):
        self.flags = 0

    def __call__(self, source, filename, symbol, flags=0, **kwargs):
        return _pxxexec.run_compile(source, filename, symbol)


class CommandCompiler:
    def __init__(self):
        self.compiler = Compile()

    def __call__(self, source, filename="<input>", symbol="single"):
        return _whole(source, filename, symbol)
