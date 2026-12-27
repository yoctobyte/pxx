from abc import ABC, abstractmethod
class ABCDirs(ABC):
    def __init__(self, n): self.n = n
    @property
    @abstractmethod
    def cache(self) -> str:
        """Doc."""
    @property
    def both(self) -> str: return self.cache + "!"
