"""The codes.

    more"""

import json

_c = {1: ("one", "uno"), 2: ("two",)}


def _init():
    def doc(k):
        return "* %d: %s" % (k, ", ".join(f"``{n}``" for n in _c[k]))

    global __doc__
    __doc__ = (
        __doc__ + "\n" + "\n".join(doc(k) for k in sorted(_c))
        if __doc__ is not None
        else None
    )


_init()


def told():
    return __doc__
