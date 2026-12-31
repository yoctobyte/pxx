"""doc"""
from typing import Optional
_c: Optional[int] = None
def get_c() -> "C":
    global _c
    if _c is None:
        from .con import C
        _c = C()
    return _c
def pr(x):
    from .con import C
    return get_c().show(x)
