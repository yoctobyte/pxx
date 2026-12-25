from typing import Any
class Base:
    def go(self):
        self.log("%s %s", "a", str(3)); self.kw(1, b=2); self.few(1, 2); self.dflt(1); self.dflt(1, 2); print(self.ret(1))
    def log(self, format: str, *args: Any) -> None: print("base", format % args)
    def kw(self, a, b=1, **k): print("bkw", a, b, k)
    def few(self, a, b): print("few", a, b)
    def dflt(self, a, b=1): print("dflt", a, b)
    def ret(self, a) -> None: pass
