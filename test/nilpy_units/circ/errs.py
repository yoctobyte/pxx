from .util import op, shout
import circ.util as util
LIMIT = 10
names = ["n1"]
class ClickErr(Exception):
    code = 3
    def __init__(self, message): self.message = message
class FileErr(ClickErr):
    def __init__(self, filename: str, hint: "str | None" = None, z=5) -> None:
        super().__init__(hint or "unknown")
        self.f = filename
        self.z = z
def fmt(a, *rest, sep="-", **kw): return sep.join([a, *rest]) + str(sorted(kw))
def add(a, b=2): return a + b
def gen(n):
    for i in range(n): yield i
class Node:
    def __init__(self, v=0): self.v = v
    def up(self): return shout(str(self.v))
