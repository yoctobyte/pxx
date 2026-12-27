import lb_re9
class U:
    _set: lb_re9.Set
    def __init__(self, s):
        self._set = s
    def go(self, x: str): return self._set.Match(x)
