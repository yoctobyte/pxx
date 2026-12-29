import py_cycle5
from py_cycle5 import version, title as tt
class Vend:
    vendor = "Mutagen " + py_cycle5.title
    both = (version, tt)
    def full(self): return self.vendor + "!" + py_cycle5.describe()
