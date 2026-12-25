class Quiet:
    def run(self, *a, **k): return ("quiet", a, k)
def use(o): return o.run(3)
def use2(o): return o.run(3, b=4)
def use3(o, a): return o.run(*a)
