def helper(x): return x
class tags():
    N = 4
    @staticmethod
    def check(t): return helper(t) > 1
    @classmethod
    def mk(cls): return cls()
    def me(self): return "me"
