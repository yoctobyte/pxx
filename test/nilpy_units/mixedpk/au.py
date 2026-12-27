from urllib.parse import urlencode
import json as js
from .base import Base
LIM = 7
class Err(Exception): pass
def loc(x=2): return "l%d" % x
class AU(Base):
    lims = [LIM]
    def au(self, p=LIM, e: Err = None): 
        def inner(q): return loc(q) + urlencode({"i": p})
        f = lambda z: loc(z)
        try: raise Err("e")
        except Err as e: s = str(e)
        return loc() + str(LIM) + js.dumps([1]) + urlencode({"a": 1}) + inner(4) + f(5) + s + str(self.lims)
    @staticmethod
    def st(): return loc(8)
    @property
    def pr(self): return [loc(i) for i in range(2)]
