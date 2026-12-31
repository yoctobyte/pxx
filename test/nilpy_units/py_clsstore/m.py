import sys
try:
    import sslx
    Base = sslx.Err
except (ImportError, AttributeError):
    sslx = None
    class Base(BaseException):
        pass
class D: x = 0
class A(D):
    x = 1
    def f(self): return super().x
if not sslx:
    A = D
V = A
def make(): return A().x
