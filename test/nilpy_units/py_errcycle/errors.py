from collections import namedtuple
from py_errcycle.u import cmp
ED = namedtuple("ED", "code, rule")
CUSTOM = ED(0, None)
OTHER = ED(1, "x")
class H: pass
