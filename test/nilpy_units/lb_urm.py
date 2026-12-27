class URIMixin(object):
    def full(self): return ".".join(str(x) for x in self)
class InitMixin:
    def __init__(self, *a): self.seen = a
