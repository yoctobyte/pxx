# SPDX-License-Identifier: 0BSD
"""The module `builtins` as a value (PySubBuiltinsMod, PySubImportBuiltins):
`b = builtins`, `getattr(builtins, name)`, `__import__("builtins")`. No exec and
no eval in it: a program would carry the interpreter for `builtins.len`."""
from types import ModuleType
from typing import Any

import _pxxbuiltins as _b
import _pxxsysmod


def _next(x: Any, *d: Any) -> Any:
    return next(x, d[0]) if d else next(x)


def _isinstance(x: Any, t: Any) -> bool:
    return isinstance(x, t)


def _getattr(x: Any, name: str, *d: Any) -> Any:
    return getattr(x, name, d[0]) if d else getattr(x, name)


def _hasattr(x: Any, name: str) -> bool:
    return hasattr(x, name)


def _setattr(x: Any, name: str, v: Any) -> None:
    setattr(x, name, v)


def _exec(*a: Any) -> None:
    raise NotImplementedError("exec found in the module builtins: call exec itself")


def _eval(*a: Any) -> None:
    raise NotImplementedError("eval found in the module builtins: call eval itself")


NAMES: dict = {
    "next": _next, "isinstance": _isinstance, "getattr": _getattr, "hasattr": _hasattr,
    "setattr": _setattr, "exec": _exec, "eval": _eval,
    "print": _b.b_print, "open": _b.b_open, "input": _b.b_input, "len": _b.b_len, "repr": _b.b_repr,
    "hash": _b.b_hash, "abs": _b.b_abs, "round": _b.b_round, "pow": _b.b_pow, "divmod": _b.b_divmod,
    "sum": _b.b_sum, "sorted": _b.b_sorted, "min": _b.b_min, "max": _b.b_max, "any": _b.b_any,
    "all": _b.b_all, "iter": _b.b_iter, "reversed": _b.b_reversed, "enumerate": _b.b_enumerate,
    "zip": _b.b_zip, "map": _b.b_map, "filter": _b.b_filter, "id": _b.b_id, "chr": _b.b_chr,
    "ord": _b.b_ord, "hex": _b.b_hex, "oct": _b.b_oct, "bin": _b.b_bin, "ascii": _b.b_ascii,
    "format": _b.b_format, "callable": _b.b_callable, "range": _b.b_range,
    "bool": bool, "bytearray": bytearray, "bytes": bytes, "complex": complex, "dict": dict,
    "float": float, "frozenset": frozenset, "int": int, "list": list, "object": object, "set": set,
    "str": str, "tuple": tuple, "memoryview": memoryview, "NotImplemented": NotImplemented,
    "Ellipsis": ..., "IOError": OSError,
    "ArithmeticError": ArithmeticError, "AssertionError": AssertionError,
    "AttributeError": AttributeError, "BaseException": BaseException, "BlockingIOError": BlockingIOError,
    "BrokenPipeError": BrokenPipeError, "BufferError": BufferError,
    "ChildProcessError": ChildProcessError, "ConnectionError": ConnectionError, "EOFError": EOFError,
    "Exception": Exception, "FileExistsError": FileExistsError, "FileNotFoundError": FileNotFoundError,
    "FloatingPointError": FloatingPointError, "GeneratorExit": GeneratorExit, "ImportError": ImportError,
    "IndentationError": IndentationError, "IndexError": IndexError, "InterruptedError": InterruptedError,
    "IsADirectoryError": IsADirectoryError, "KeyError": KeyError, "KeyboardInterrupt": KeyboardInterrupt,
    "LookupError": LookupError, "MemoryError": MemoryError, "ModuleNotFoundError": ModuleNotFoundError,
    "NameError": NameError, "NotADirectoryError": NotADirectoryError,
    "NotImplementedError": NotImplementedError, "OSError": OSError, "OverflowError": OverflowError,
    "PermissionError": PermissionError, "RecursionError": RecursionError,
    "ReferenceError": ReferenceError, "RuntimeError": RuntimeError, "StopIteration": StopIteration,
    "SyntaxError": SyntaxError, "SystemError": SystemError, "SystemExit": SystemExit,
    "TimeoutError": TimeoutError, "TypeError": TypeError, "UnboundLocalError": UnboundLocalError,
    "UnicodeDecodeError": UnicodeDecodeError, "UnicodeEncodeError": UnicodeEncodeError,
    "UnicodeError": UnicodeError, "UserWarning": UserWarning, "ValueError": ValueError,
    "Warning": Warning, "ZeroDivisionError": ZeroDivisionError,
}


class _Builtins(ModuleType):
    def __getattr__(self, name: str) -> Any:
        if name in NAMES:
            return NAMES[name]
        raise AttributeError("module 'builtins' has no attribute '" + name + "'")


module: Any = _Builtins("builtins")
_pxxsysmod.modules["builtins"] = module


def import_(name: Any, g: Any = None, l: Any = None, names: Any = (), level: Any = 0) -> Any:
    """__import__ of a computed name, in a file that names no module of its own"""
    if name == "builtins":
        return module
    raise ModuleNotFoundError("No module named %r" % name)
