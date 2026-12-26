class Client:
    def __init__(self, u): self.u = u
    def get(self, p): return self.u + p
def fetch(u): return "fetched " + u
