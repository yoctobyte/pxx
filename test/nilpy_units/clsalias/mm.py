class f:
    def __init__(self, d): self.d = d
    def __repr__(self): return "f(%r)" % (self.d,)
M = f
if len("a") == 1: Q = f
else: Q = None
def G(d): return f(d)
