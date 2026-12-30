class weekday:
    def __init__(self, weekday, n=None): self.weekday = weekday; self.n = n
    def __call__(self, n): return self.__class__(self.weekday, n)
