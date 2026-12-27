from lb_mixb import Top
class Mix(Top):
    @property
    def c(self) -> str:
        if self.a == "on": return "mix"
        return super().c
    def m(self) -> str:
        return "mix+" + super().m()
