import typing
orig: typing.Any = None
def inj():
    from .. import m as um
    from ..sub import n
    from .c import B
    global orig
    orig = um.A
    um.A = B
    n.A = B
def ext():
    from .. import m as um
    from ..sub import n
    um.A = orig
    n.A = orig
