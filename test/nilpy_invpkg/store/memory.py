from .base import Store
COUNT = 0
LAST = []
class MemoryStore(Store):
    def __init__(self):
        global COUNT
        COUNT += 1
        LAST.append(self)
        self._d = {}
    def put(self, k, v): self._d[k] = v
    def get(self, k, d=None): return self._d.get(k, d)
    def __iter__(self): return iter(self._d)
