import sys
def _import_module(name):
    __import__(name)
    return sys.modules[name]
class Moved:
    def __init__(self, mod): self.mod = mod
    def __getattr__(self, attr): return getattr(_import_module(self.mod), attr)
class moves:
    builtins = Moved("builtins")
    other = Moved("no_such_module")
exec_ = getattr(moves.builtins, "exec")
print_ = getattr(moves.builtins, "print", None)
if sys.version_info[:2] > (3,):
    exec_("""def raise_from(value, from_value):
    try:
        raise value from from_value
    finally:
        value = None
""")
else:
    def raise_from(value, from_value):
        raise value
