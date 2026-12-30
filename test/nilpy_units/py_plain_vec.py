import os
from abc import ABCMeta, abstractmethod


class PlainVec(object):
    def __init__(self, n):
        self.n = n

    class Evolver(object):
        def __init__(self, v):
            self.v = v

        def get(self):
            return self.v.n

    def evolver(self):
        return PlainVec.Evolver(self)

    def made(self):
        return pvec(self.n + 1)


class PVec(metaclass=ABCMeta):
    @abstractmethod
    def evolver(self):
        pass

    @abstractmethod
    def other(self):
        pass


PVec.register(PlainVec)


def python_pvec(n=0):
    return PlainVec(n)


# PVec and pvec are two names, also where the import misses
try:
    if os.environ.get("PY_PLAIN_VEC_NO_C"):
        pvec = python_pvec
    else:
        from nothing_like_a_pvec_in_c import pvec
        PVec.register(type(pvec()))
except ImportError:
    pvec = python_pvec


_types = {}


def typed(kind):
    found = _types.get(kind)
    if found is not None:
        return found

    class Typed(kind):
        item = kind

    _types[kind] = Typed
    return Typed
