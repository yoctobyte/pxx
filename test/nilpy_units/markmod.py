class Mark:
    def __init__(self, n): self.n = n
    def __call__(self, function=None, first=False):
        def so(func):
            setattr(func, self.n, first)
            return func
        if function is not None: return so(function)
        else: return so
def look(c, name):
    m = getattr(c, name)
    return m, getattr(m, "p_" + "spec", None)
