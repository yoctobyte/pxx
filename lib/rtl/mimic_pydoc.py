# SPDX-License-Identifier: 0BSD
"""mimic_pydoc -- the text helpers of pydoc: getdoc, splitdoc, plain, stripid."""
import inspect as _inspect
import re as _re
from typing import Any


def getdoc(object: Any) -> str:
    """The doc string of an object, or ''."""
    got: Any = _inspect.getdoc(object)
    if got is None:
        return ""
    return _re.sub("^ *\\n", "", got.rstrip())


def splitdoc(doc: str):
    """Split a doc string into a synopsis line (if any) and the rest."""
    lines = doc.strip().split("\n")
    if len(lines) == 1:
        return lines[0], ""
    if len(lines) >= 2 and not lines[1].rstrip():
        return lines[0], "\n".join(lines[2:])
    return "", "\n".join(lines)


def plain(text: str) -> str:
    """Remove boldface formatting from text."""
    return _re.sub(".\b", "", text)


def stripid(text: str) -> str:
    """Remove the hexadecimal id from a Python object representation."""
    return _re.sub(" at 0x[0-9a-f]{6,16}(>+)$", "\\1", text)
