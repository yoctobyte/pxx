# SPDX-License-Identifier: 0BSD
# importlib.resources. The files of a package are not in the program: they are
# looked for in the package's directory under sys.path, which starts with the
# directory of the program.
import os
import pathlib
import sys
from typing import Any

__all__ = ["files", "as_file", "path", "open_binary", "open_text", "read_binary", "read_text", "contents", "is_resource"]


def _dir(package: Any) -> str:
    name: Any = package
    if not isinstance(package, str):
        name = getattr(package, "__name__", None)
        if name is None:
            raise TypeError("%r is not a package" % (package,))
    rel = name.replace(".", "/")
    for p in sys.path:
        d = os.path.join(p or ".", rel)
        if os.path.isdir(d):
            return d
    raise ModuleNotFoundError("No module named %r" % name)


def files(anchor: Any) -> Any:
    return pathlib.Path(_dir(anchor))


class _AsFile:
    def __init__(self, p: Any):
        self.p: Any = p

    def __enter__(self) -> Any:
        return self.p

    def __exit__(self, a: Any, b: Any, c: Any) -> Any:
        return None


def as_file(path: Any) -> Any:
    return _AsFile(path)


def path(anchor: Any, *names: Any) -> Any:
    return _AsFile(_at(anchor, names))


def _at(anchor: Any, names: Any) -> Any:
    p: Any = files(anchor)
    for n in names:
        p = p / n
    return p


def open_binary(anchor: Any, *names: Any) -> Any:
    return open(str(_at(anchor, names)), "rb")


def open_text(anchor: Any, *names: Any, encoding: Any = "utf-8", errors: Any = "strict") -> Any:
    return open(str(_at(anchor, names)), "r", encoding=encoding, errors=errors)


def read_binary(anchor: Any, *names: Any) -> Any:
    with open_binary(anchor, *names) as f:
        return f.read()


def read_text(anchor: Any, *names: Any, encoding: Any = "utf-8", errors: Any = "strict") -> Any:
    return read_binary(anchor, *names).decode(encoding, errors).replace("\r\n", "\n")


def contents(anchor: Any, *names: Any) -> Any:
    return iter(sorted(os.listdir(str(_at(anchor, names)))))


def is_resource(anchor: Any, *names: Any) -> bool:
    return os.path.isfile(str(_at(anchor, names)))
