def check(x):
    from . import NAMES, FLAG
    for d in NAMES:
        if d == x: return d, FLAG
    return "none", FLAG
def deep():
    from . import (O as obj, fn,
                   K)
    from . import side
    from . import N as n, side as s2
    return obj.x, fn(n), K.x, side.VALUE, s2.VALUE
def optional():
    try:
        from . import _speedups
        return _speedups.fast
    except ImportError:
        return None
def optional_too():
    try: from . import N, _speedups as sp
    except ImportError as e: return "none of it"
    return N, sp
AT_THE_TOP = optional(), optional_too()
