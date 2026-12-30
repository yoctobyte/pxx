import sys
class Reg:
    def __init__(self, name): self.mod = sys.modules[name]
def register(name): return Reg(name)
