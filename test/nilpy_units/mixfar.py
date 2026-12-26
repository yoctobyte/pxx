import json
import json as J
from json import dumps as dd
try:
    import string
except ImportError:
    string = None
X = 3
def h(): return "h"
class T:
    def d(self): return 1
    def e(self): return 1.5
    def g(self): return "s"
    def w(self): return "w"
class Mix:
    def a(self): return json.dumps([1]), J.dumps([2]), dd([3]), X, h()
    def d(self): return self is not None
    def e(self): return 7
    def g(self): return None
    def p(self):
        if string is None: return "none"
        return string.digits
