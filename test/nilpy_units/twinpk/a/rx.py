R = "a"
class K:
    v = "a"
    def __init__(self, n=1): self.n = n; self.a = "a%d" % n
    def m(self): return self.a
    @staticmethod
    def s(q): return "a" + q
class Err(Exception):
    code = "a"
def mk(): return K(5)
def fail(): raise Err("a")
