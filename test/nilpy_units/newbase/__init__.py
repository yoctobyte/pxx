from .ut import (Comparable,
    Newer)
class T(Comparable):
    def __new__(cls, *_, **__):
        i = object.__new__(cls); i.t = cls.__name__; return i
    def __init__(self, a=1): self.a = a
class N(Newer):
    def __new__(cls, *a):
        i = super().__new__(cls, *a); i.t = len(a); return i
    def __init__(self, a=1): self.a = a
