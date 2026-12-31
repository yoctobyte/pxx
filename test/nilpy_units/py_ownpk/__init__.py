try:
    from . import _fast
    how = _fast.go()
except ImportError as e:
    how = "slow"
from . import real


def sp():
    try:
        from . import _speedups
        return _speedups.enc, 1
    except ImportError:
        return None, 2
