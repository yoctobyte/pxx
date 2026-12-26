# SPDX-License-Identifier: 0BSD
# runpy: a Python file run by the interpreter of exec().
import os
import sys
from importlib.util import ModuleSpec, decode_source
from typing import Any

__all__ = ["run_module", "run_path"]


def _run(path: str, init_globals: Any, run_name: str, spec: Any, package: Any) -> Any:
    with open(path, "rb") as f:
        text = decode_source(f.read())
    space: Any = {}
    if init_globals is not None:
        for k in init_globals:
            space[k] = init_globals[k]
    space["__name__"] = run_name
    space["__file__"] = path
    space["__spec__"] = spec
    space["__package__"] = package
    space["__loader__"] = None
    space["__cached__"] = None
    space["__doc__"] = None
    exec(text, space)
    return space


def run_path(path_name: Any, init_globals: Any = None, run_name: Any = None) -> Any:
    p: Any = os.fspath(path_name)
    if os.path.isdir(p):
        q = os.path.join(p, "__main__.py")
        if not os.path.isfile(q):
            raise ImportError("can't find '__main__' module in %r" % p)
        sys.path.insert(0, p)
        try:
            return _run(q, init_globals, run_name or "__main__", None, "")
        finally:
            sys.path.remove(p)
    old: Any = sys.argv[0] if sys.argv else ""
    sys.argv[0] = p
    try:
        return _run(p, init_globals, run_name or "<run_path>", None, "")
    finally:
        sys.argv[0] = old


def run_module(mod_name: str, init_globals: Any = None, run_name: Any = None, alter_sys: Any = False) -> Any:
    rel = mod_name.replace(".", "/")
    for d in sys.path:
        b = os.path.join(d or ".", rel)
        for q in (b + ".py", os.path.join(b, "__main__.py")):
            if os.path.isfile(q):
                n = mod_name if q == b + ".py" else mod_name + ".__main__"
                return _run(q, init_globals, run_name or n, ModuleSpec(n, None, q), n.rpartition(".")[0])
    raise ImportError("No module named " + mod_name)
