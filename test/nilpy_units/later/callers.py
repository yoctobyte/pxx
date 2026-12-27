def go(s): return s.zork({})
def g2(s): return s.zork(1, k=2)
def g3(s): return s.cm(4)
def g4(s): return s.col(1, z=3), s.col(1)
def g5(s): return s.st(7)
def g6(s): return s.st(n=8)
class Q:
    def zork(self, a, k=None): return "Q", a, k
    def col(self, *a, **kw): return "Q", a, kw
class Q2:
    def cm(self, a): return "Q2", a
    @staticmethod
    def st(n): return "Q2.st", n
class Ser:
    default = None
    def __init__(self, s=None):
        if s is None: s = self.default
        self.s = s
    def dumps(self, o): return "<" + self.s.dumps(o) + ">"
    def load(self, x): return "load " + x
class Timed(Ser):
    def load(self, x): return "timed " + super().load(x)
    def dumps(self, o): return "t" + super().dumps(o)
