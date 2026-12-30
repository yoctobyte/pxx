"""Bases whose class attributes a module read later assigns again."""
class Item:
    def __init__(self, **kw):
        for k, v in kw.items(): setattr(self, k, v)
class Con(Item):
    parts = None
    def __init__(self, **kw):
        ro = {"parts": self.parts}
        ro.update(kw)
        Item.__init__(self, **ro)
class Plain:
    kind = None
    def show(self): return self.kind
class Seq:
    kind = 1
    def n(self): return type(self).__name__, self.kind
