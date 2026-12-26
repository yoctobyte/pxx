class N:
    def __init__(self, v): self.v = v
def first(it, d=5):
    for x in it: return x
    return d
def sec(s): return s.upper()
def th(n: int): return n + 1
def fo(d): return d["a"]
def nv(n: N): return n.v
def st(it, *a, k=2):
    for x in it: return x, a, k
    return a, k
def kw(it, **k):
    for x in it: return x, k
    return k
def tot(xs, n=0.5):
    s = 0
    for x in xs: s += x
    return s * n
def ks(d):
    for k, v in d.items(): return k, v
