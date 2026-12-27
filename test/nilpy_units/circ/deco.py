from .core import Opt
class HelpOpt(Opt):
    kind = "help"
    def __init__(self, name): super().__init__(name, multiple=True); self.extra = 7
    def full(self): return super().full() + f"/{self.multiple}/{self.extra}"
