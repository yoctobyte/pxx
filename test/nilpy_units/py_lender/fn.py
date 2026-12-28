from typing import NamedTuple
def g(v: int = 0, s: str = "a", f: float = 1.0): return v, s, f
class P:
    def __init__(self, v: int = 0): self.v = v
    def m(self, k: int): return k, self.v
class T(NamedTuple):
    a: int
    b: str = "b"
