from . import RT, AU
LIM = "web"
def loc(x): return "WEB"
def urlencode(x): return "WEBU"
class Web(RT, AU):
    def __init__(self, v, n=LIM):
        RT.__init__(self, v)
        self.n = n
    def w(self): return loc(1) + LIM + urlencode(1) + self.n
    def au2(self): return super().au(LIM)
