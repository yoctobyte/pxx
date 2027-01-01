"""`sentinel` of typing_extensions, a builtin of Python 3.15 (PySubMovedNames)."""

from typing import Any


class sentinel:
    def __init__(self, name: Any, *, repr: Any = None) -> None:
        self.__name__: Any = name
        self._repr: Any = repr
        if repr is None:
            self._repr = name

    def __repr__(self) -> str:
        return str(self._repr)

    def __copy__(self) -> Any:
        return self

    def __deepcopy__(self, memo: Any) -> Any:
        return self
