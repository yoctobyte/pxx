import math as _m
from os.path import basename
SCALE = 10
class Pt:
    def __init__(self, x): self.x = x
def helper(v): return v + 1
class World:
    """doc"""
    CELL = 4
    def __init__(self): self.origin = (1, 2); self.z = 5; self._l = {1: "a"}
    def at(self, x, y):
        """doc of at"""
        ox, oy = self.origin
        return x - ox, oy - y, SCALE, helper(x)
    def near(self, x, k=3):
        best = None
        for i in range(k):
            best = Pt(_m.floor(x + i))
        return best.x, self._l.get(1), self.CELL, basename("a/b")
    def _hid(self, *a, **kw): return a, sorted(kw), self._l
