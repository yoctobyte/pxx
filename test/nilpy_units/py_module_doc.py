"""The doc
    of dm1.
    """
import os
def d(): return __doc__
D = (__doc__ or "").split("\n")
class K:
    """k"""
    def f(self): return __doc__
if __name__ == "__main__": print(__doc__)
