class Reader:
    def __init__(self): self.buf = []
    def line(self, m=1):
        while not self.buf: yield
        return self.buf.pop(0)
def through(rl):
    x = yield from rl(5)
    return x
class K:
    def __init__(self, n):
        self.reader = Reader(); self.events = []
        self.parser = self.parse()
        next(self.parser)
        self.after = None
    def parse(self):
        try:
            while True:
                x = yield from self.reader.line()
                self.events.append(("base", x))
        except ValueError: pass
