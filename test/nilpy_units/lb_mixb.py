from abc import ABC, abstractmethod
class Top(ABC):
    def __init__(self, a=None): self.a = a
    @property
    @abstractmethod
    def c(self) -> str:
        """doc"""
    @abstractmethod
    def m(self) -> str: ...
