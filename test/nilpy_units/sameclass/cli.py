from .std import sameclass, other
D = sameclass.__doc__ + "!"
def main(): return D, sameclass().f(), sameclass.N, other(), sameclass.__name__
