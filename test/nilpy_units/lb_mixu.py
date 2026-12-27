from lb_mixb import Top
from lb_mixx import Mix
class U(Top):
    @property
    def c(self) -> str: return "u"
    def m(self) -> str: return "um"
class X(Mix, U):
    """d"""
