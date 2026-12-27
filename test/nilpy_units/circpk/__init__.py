from circpk.exc import Bad
from circpk.sub import helper, Tz
from circpk import sub
LIMIT = 3
def _p(a, b=1): return ("p", a, b)
class Late:
    def __init__(self, x): self.x = x
late = Late(9)
