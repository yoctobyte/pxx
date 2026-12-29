import py_pgj
class G(dict):
    k = "g"
    def __repr__(self): return py_pgj.dump(self)
    @classmethod
    def mk(cls, o): return "mk" + o.k
