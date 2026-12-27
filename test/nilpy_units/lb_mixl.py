class LogMixin:
    def save(self, n):
        print("log", n)
        return super().save(n)
class Base0:
    def save(self, n): return ("base0", n)
class TimeMixin(Base0):
    def save(self, n):
        return ("time",) + super().save(n)
