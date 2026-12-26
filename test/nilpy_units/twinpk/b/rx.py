R = "b"
class K:
    v = "b"
    def __init__(self, n=1): self.n = n; self.b = "b%d" % n
    def m(self): return self.b
    @staticmethod
    def s(q): return "b" + q
class Err(Exception):
    code = "b"
def mk(): return K(5)
def fail(): raise Err("b")
