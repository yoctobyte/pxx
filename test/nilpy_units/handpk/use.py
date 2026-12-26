from typing import Callable
from . import ri
from .ri import cc, Box
from .cat import Cc as Z, Cf
import handpk.ri as whole
try:
    import json
except ImportError:
    json = None
class SB: pass
Rule = Callable[[SB, int], bool]
rules: list[tuple[str, Rule]] = [("a", ri.aa.tok), ("b", ri.bb.tok), ("c", ri.cc), ("q", ri.qq), ("cc", cc)]
class Host:
    def __init__(self) -> None:
        self.box = Box[Rule](7)
        self.ri = whole
        self.text = json.dumps([1]) if json else None
        self.cats = (Z.REGEX, Cf.REGEX)
def go(): return [f() for n, f in rules]
import string
import typing as t
def opt(a: t.Any = None): return a, string.digits
