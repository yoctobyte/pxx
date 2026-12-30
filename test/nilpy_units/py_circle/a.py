import typing as t


class _Missing:
    def __repr__(self): return "missing"


missing: t.Any = _Missing()
count = 5


def g(v):
    from .b import U
    return U().f(v)
