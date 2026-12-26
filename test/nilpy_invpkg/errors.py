class InvError(Exception): pass
class LimitError(InvError):
    def __init__(self, name, n, *, limit):
        super().__init__(name, n)
        self.limit = limit
    def __str__(self): return f"{self.args[0]}+{self.args[1]} > {self.limit}"
