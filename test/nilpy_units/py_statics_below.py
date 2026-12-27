class R:
    kind = "R"
    def __init__(self, p): self.v = self.make(p); self.w = type(self).make(p); self.s = self.stat(p)
    @classmethod
    def make(cls, p): return ("R", p)
    @staticmethod
    def stat(x): return ("s", x)
    @classmethod
    def build(cls, p): return cls.make(p), cls.stat(p), cls(p).v
    def again(self): return self.make(1), self.stat(2)
class Mid(R):
    pass
