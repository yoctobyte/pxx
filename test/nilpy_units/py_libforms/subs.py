from py_libforms import base
class Set_(base.Con):
    parts = [1, 2]
    def __init__(self, **kw):
        base.Con.__init__(self, **kw)
        self.n = len(self.parts)
class Of(base.Con):
    """
class NotOne:
    parts = 5
    """
    parts = None
class Named(base.Plain):
    kind = "named"
class Deeper(Named):
    pass
