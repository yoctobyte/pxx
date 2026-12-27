class Base0:
    def z(self): return "z"
class Comparable(Base0):
    def __lt__(self, o): return 1
class Newer:
    def __new__(cls, *a):
        i = object.__new__(cls); i.tag = "newer"; return i
