import sys, types
from pk.sub import other
class _auto(types.ModuleType):
    def __getattr__(self, name):
        if name == "late": return "late!"
        raise AttributeError(name)
def g(): return "g"
def look(): return newmod.g(), newmod.late, hasattr(newmod, "sys")
oldmod = sys.modules[__name__]
newmod = _auto(__name__)
newmod.__dict__.update(oldmod.__dict__)
sys.modules[__name__] = newmod
del newmod.newmod, newmod.oldmod, newmod.sys, newmod.types
def again(): return sys.modules[__name__].late
newmod.again = again
