from functools import partial
class Mach:
    def __init__(self, model, names):
        self.log = []
        for n in names: self.add(model, n)
    def add(self, model, n):
        setattr(model, n, partial(self.fire, n))
        setattr(model, "is_" + n, lambda: n in self.log)
    def fire(self, n, *a):
        self.log.append(n); return (n, a)
