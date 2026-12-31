class Special:
    table = {}

    def __init__(self):
        cls = self.__class__
        for name in cls.table:
            f, wrap = cls.table[name]
            cls._wrap(name, f, wrap)
        self.memo = self.memoize(self.zero)

    @classmethod
    def _wrap(cls, name, f, wrap):
        setattr(cls, name, f)


def defun_wrapped(f):
    Special.table[f.__name__] = f, True
    return f


def defun(f):
    Special.table[f.__name__] = f, False
    return f


def static(f):
    setattr(Special, f.__name__, f)
    return f


@defun_wrapped
def cot(ctx, z):
    return ctx.one / z
