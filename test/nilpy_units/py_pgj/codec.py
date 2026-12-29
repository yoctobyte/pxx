import py_pgj
import py_pgj.fact
def dump(o): return "D" + o.k + py_pgj.fact.G.mk(o)
class Enc:
    def d(self, o): return py_pgj.fact.G.mk(o)
