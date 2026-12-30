from py_cycle6 import utils
class EL(list):
    def __contains__(self, d): return any(x == d for x in list(self))
class Q:
    def z(self, a): return a + 1
class R(Q): pass
