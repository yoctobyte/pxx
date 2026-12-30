from .ringa import f
def late(x):
    "late doc"
    return f(x, 1)
class Q:
    def m(self): return [f(i, 2) for i in (1, 2)]
