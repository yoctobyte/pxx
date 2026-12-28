class N:
    def __new__(cls, a, k=1):
        o = super().__new__(cls); o.a = a; o.k = k
        return o
class M(N): pass
class E(Exception):
    def __init__(self, a): super().__init__("m" + a); self.q = a
