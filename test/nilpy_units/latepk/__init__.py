def f():
    from .late import boo
    return boo()
def g(): return 1
def first(x):
    from .one import _wrap
    def d(f): return _wrap(f(x))
    return d
def second(x):
    from .two import _wrap
    return _wrap(x)
def third(x):
    from .two import _wrap as w
    def d(): return w(x)
    return d()
