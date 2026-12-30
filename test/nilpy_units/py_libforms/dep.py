from .depw import other
def dep(al):
    def rd(f):
        def w(*a, **k): return al, other(), f(*a, **k)
        return w
    return rd
