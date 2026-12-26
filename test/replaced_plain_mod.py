import os
LIMIT = 5
def fetch(u): return "real " + u
def use(u): return fetch(u) + str(LIMIT)
class K:
    def go(self, x): return x + 1
    def twice(self, x): return self.go(self.go(x))
def cwd(): return os.getcwd()
