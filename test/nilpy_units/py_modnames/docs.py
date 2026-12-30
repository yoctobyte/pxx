"""mod doc"""
class A:
    """A doc"""
class B(A):
    __doc__ = A.__doc__
class C(A):
    """C doc"""
    y = 3
def look(n): return globals()[n]
def md(): return __doc__
