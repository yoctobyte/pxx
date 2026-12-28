from sys import hexversion
from py_starred.typed import size

if hexversion < 0x03000000:
    from itertools import imap as map


class S(dict):
    def __delitem__(self, key):
        dict.__delitem__(self, key)


class V:
    def __init__(self, m):
        self._mapping = m


def vd(self, k):
    m = self._mapping
    dd = dict.__delitem__
    if isinstance(k, list):
        for q in k:
            dd(m, q)
    else:
        dd(m, k)


class W(V):
    __delitem__ = vd


def twice(xs):
    return list(map(lambda x: x * 2, xs)), size(xs)
