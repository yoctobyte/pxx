try:
    from collections import OrderedDict
except ImportError:
    class OrderedDict:
        pass
try:
    from os import nope
except ImportError:
    def nope(): return "own"
try:
    from numpyx import array
except ImportError:
    class array: k = 1
try:
    from textwrap import TextWrapper, dedent
except ImportError:
    class TextWrapper: pass
    dedent = None
try:
    from textwrap import nowrap
except ImportError:
    class nowrap: k = 2
O = OrderedDict(b=2)
from collections import (OrderedDict, defaultdict,
    Counter, deque)
