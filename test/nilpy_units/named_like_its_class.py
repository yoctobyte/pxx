class Named_Like_Its_Class:
    sides = 4
    def __init__(self, n=0): self.n = n
    def getn(self): return self._n
    def setn(self, n): self._n = n
    n = property(getn, setn)
    def area(self, k): return self._n * k
    def deln(self): self._n = -1
    gone = property(getn, None, deln, "doc")
class Sub(Named_Like_Its_Class):
    def getn(self): return "sub"
s = Named_Like_Its_Class(3)
sides = 9
def getn(): return s.getn()
def setn(n): s.setn(n)
def area(x): return "m" + str(x)
def two():
    f = Named_Like_Its_Class.area
    return Named_Like_Its_Class.area(s, 2), f(s, 3), [g(s) for g in (Named_Like_Its_Class.getn,)], Named_Like_Its_Class.sides, sides, hasattr(Named_Like_Its_Class, "two"), getattr(Named_Like_Its_Class, "area")(s, 1)
def d(f=Named_Like_Its_Class.area): return f(s, 5)
