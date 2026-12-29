import py_cycle5
from ._attrs import Uni

class V(py_cycle5.Meta, list):
    t = Uni.TYPE
    def names(self): return py_cycle5.version, self.n, len(self)
