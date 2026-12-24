class Conf:
    def __init__(self): self.d = {}
    def optionxform(self, s): return s.lower()
    def put(self, k, v): self.d[self.optionxform(k)] = v
