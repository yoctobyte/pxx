class BC:
    cons = {}
    @classmethod
    def addc(cls, k):
        if not 'cons' in cls.__dict__: cls.cons = cls.cons.copy()
        cls.cons[k] = 1
class SC(BC):
    def m(self): return "m"
SC.addc("c")
