import typing as t
_T = t.TypeVar("_T")
class dap(t.Generic[_T]):
    def __init__(self, name: str, default: "_T | None" = None): self.name = name; self.default = default
    def __get__(self, obj, owner=None):
        if obj is None: return self
        return obj.d.get(self.name, self.default)
class environ_property(dap[_T]):
    ro = 1
