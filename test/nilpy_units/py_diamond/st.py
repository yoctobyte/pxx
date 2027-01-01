from typing import Generic, TypeVar
from abc import abstractmethod
from .ta import Prov
from .res import AsyncResource
T = TypeVar("T")
class UR(AsyncResource, Prov, Generic[T]):
    def __iter__(self): return self
    @abstractmethod
    def receive(self): ...
class US(AsyncResource, Prov, Generic[T]):
    @abstractmethod
    def send(self, x): ...
    async def later(self, x): self.send(x)
class UO(UR[T], US[T]):
    "both"
class OR(UR[T]):
    "r"
class OS(US[T]):
    "s"
class OB(OR[T], OS[T], UO[T]):
    @abstractmethod
    def eof(self): ...
