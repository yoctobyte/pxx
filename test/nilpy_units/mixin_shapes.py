class A:
    def __init__(self, a): self.a = a
    def __enter__(self): return self
    def __exit__(self, *a): print("exit")
class B(A):
    def __init__(self, a): A.__init__(self, a)
class M:
    def g(self): return 2
class X(M, B): pass
