"""The doc of use."""
import os
from py_libforms import error
Under = error.Under
def f(): return error.mk(), isinstance(3, error.Under), os.sep
def g(n): return globals()[n]
LEVEL = 1
def level(): return LEVEL
if __name__ == "__main__":
    import doctest
    from py_libforms import nothing_like_this
    x, y = 1, 2
    no_such_name(x, y)
