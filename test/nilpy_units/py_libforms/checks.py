class Validator:
    error: str | None = None
    def show(self): return self.error
class Length(Validator):
    default = "x"
    def __init__(self, error: str | None = None):
        self.error: str = error or self.default
