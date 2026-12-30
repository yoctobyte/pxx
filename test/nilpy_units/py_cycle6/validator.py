from py_cycle6 import errors
class V:
    def __init__(self):
        self._e = errors.EL()
        self.r = errors.R()
    def add(self, *a):
        self._e.extend(a[0])
        self._e.sort()
        return self._e, len(self._e), 3 in self._e, self.r.z(4)
    def loc(self):
        e = errors.EL()
        e.append(4)
        n = 0
        for x in e: n += x
        q = errors.R()
        q.w = 5
        return len(e), e[0], n, bool(e), q.z(1), q.w, isinstance(q, errors.Q), e == [4], len(self._e), self._e[-1]
