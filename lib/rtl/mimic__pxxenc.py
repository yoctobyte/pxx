"""`importlib.import_module("encodings." + name).IncrementalDecoder`: the module of
a codec by a name that is known at run time (PySubImportComputed)."""

import codecs
from typing import Any


def decoder(path: Any) -> Any:
    name = str(path)[10:]
    try:
        return codecs.getincrementaldecoder(name)
    except LookupError:
        raise ModuleNotFoundError("No module named '" + str(path) + "'") from None


def encoder(path: Any) -> Any:
    name = str(path)[10:]
    try:
        return codecs.getincrementalencoder(name)
    except LookupError:
        raise ModuleNotFoundError("No module named '" + str(path) + "'") from None
