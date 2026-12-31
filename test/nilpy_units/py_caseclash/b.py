from functools import partial

from py_caseclash.itu import first
T = 5
class Iter:
    def first(self, key=T, default=None):
        return (self, First(key=key, default=default))
class First:
    def __init__(self, key=T, default=None):
        self.k = key; self.d = default; self.f = first([1], key=key)
