from clsalias.mm import M, Q, G, f, f as Z
from types import MappingProxyType
class P(object):
    def up(self): return self.a, self.z, self.q, self.i
    a = M({"r": 1})
    b = Q(2)
    c = G(3)
    z = Z(5)
    q = f(6)
    m = MappingProxyType({"k": 7})
    i = 8
    def __init__(self, p): self.p = p; self.w = "w"
    def get(self): return self.a, self.b, self.c, self.z, self.q, dict(self.m), self.i, self.p, self.w
class R(P):
    a = M(9)
    def __init__(self, p):
        super().__init__(p)
        self.more = [p]
