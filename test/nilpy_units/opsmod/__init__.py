import functools
def auto_repr(cls):
    def __repr__(self): return "%s(%s)" % (type(self).__name__, ", ".join("%s=%r" % kv for kv in sorted(vars(self).items())))
    cls.__repr__ = __repr__
    return cls
def auto_eq(*names):
    def deco(cls):
        cls.__eq__ = lambda a, b: all(getattr(a, n) == getattr(b, n) for n in names)
        cls.__hash__ = lambda a: hash(tuple(getattr(a, n) for n in names))
        return cls
    return deco
def count_init(cls):
    orig = cls.__init__
    @functools.wraps(orig)
    def __init__(self, *args, **kwargs):
        cls.count = getattr(cls, "count", 0) + 1
        orig(self, *args, **kwargs)
    cls.__init__ = __init__
    return cls
def add_ops(cls, **ops):
    for name, f in ops.items():
        setattr(cls, "__%s__" % name, f)
    return cls
