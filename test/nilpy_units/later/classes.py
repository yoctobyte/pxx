class C:
    @staticmethod
    def zork(o, **kw): return "C", o, kw
    @classmethod
    def cm(cls, a): return cls.__name__, a
    def col(self, p, z=0): return "C", p, z
    def st(self, n): return "C.st", n
class D:
    @staticmethod
    def st(n): return "D.st", n
    def zork(self, b, k): return "D", b, k
