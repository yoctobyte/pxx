from typing import Protocol, runtime_checkable, Any


@runtime_checkable
class Sub(Protocol):
    def __contains__(self, k) -> bool: ...
    def __getitem__(self, k) -> Any: ...


@runtime_checkable
class Closes(Protocol):
    def close(self): ...
