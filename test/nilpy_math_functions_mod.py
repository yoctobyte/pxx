from math import gcd, floor as down, trunc, sqrt


def low(a, b):
    g = gcd(a, b)
    if b < 0:
        g = -g
    return (a // g, b // g)


def cut(x):
    return (down(x), trunc(x), sqrt(16))
