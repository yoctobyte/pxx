from dataclasses import dataclass, field
from typing import NamedTuple, Optional
@dataclass
class V:
    x: float
    n: int = 0
    s: str = ""
    b: bool = False
    def tot(self): return self.x, self.n, self.s, self.b
class P:
    n = 1
    s = "a"
    f = 0.5
    def __init__(self, v: int = 0, w="q"): self.v = v; self.w = w
    def show(self): return self.v, self.w, self.n, self.s, self.f
class T(NamedTuple):
    a: int
    b: str = "b"
