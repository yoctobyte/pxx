from .std import sameclass, other
from .cli import main
try:
    from .fast import *
    FAST = True
except ImportError:
    FAST = False
