from typing import Any
class Marker:
    delim = "$"
    other = "o"
    def __init__(self, t): self.t = t
    def plain(self): return self.delim + self.other
    def through_any(self):
        me: Any = self
        return me.delim + me.other
