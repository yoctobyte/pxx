class Base:
    n = 0
    name = "base"
    @classmethod
    def bump(cls):
        cls.n += 1
        return cls.n
    def show(self):
        return (self.n, self.name)
def reset():
    Base.n = 0
class Plain:
    label = "plain"
    def tell(self):
        return self.label
