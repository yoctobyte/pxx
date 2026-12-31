from py_errcycle import errors
class V:
    def __init__(self): self.h = errors.H()
    def c(self): return errors.CUSTOM
    def n(self):
        return self.e(errors.OTHER)
    def many(self):
        errors = 5
        return errors
    def e(self, x): return x.code, x.rule
    @property
    def errors(self): return 3
