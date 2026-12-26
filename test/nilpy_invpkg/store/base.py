from abc import ABC, abstractmethod
class Store(ABC):
    @abstractmethod
    def put(self, k, v): ...
    @abstractmethod
    def get(self, k, d=None): ...
    @abstractmethod
    def __iter__(self): ...
    def values(self): return [self.get(k) for k in self]
    def __contains__(self, k): return any(k == j for j in self)
