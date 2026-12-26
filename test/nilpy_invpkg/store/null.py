from ..store.base import Store
class NullStore(Store):
    def put(self, k, v): pass
    def get(self, k, d=None): return d
    def __iter__(self): return iter(())
