from abc import ABCMeta, abstractmethod
class AsyncResource(metaclass=ABCMeta):
    def enter(self): return self
    @abstractmethod
    def close(self): ...
    async def __aenter__(self): return self
    async def __aexit__(self, *a): self.close()
