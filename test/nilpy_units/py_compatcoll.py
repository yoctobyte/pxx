try:
    from collections import OrderedDict, Counter
except ImportError:
    class OrderedDict:
        pass


def mk():
    return OrderedDict(z=3)
