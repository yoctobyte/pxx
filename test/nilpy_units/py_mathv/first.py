try:
    from math import sumprod as _s
except ImportError:
    def _s(p, q): return sum(a * b for a, b in zip(p, q))
from math import atan2 as at, copysign
def g(f, *a): return f(*a)
line = (_s([1, 2], [3, 4]), g(_s, [2], [5]), g(at, 0, 1), g(copysign, 1, -3))
