def area(w, h=2):
    return w * h
def use(n):
    return area(n)
first = use(3)
def dbl(fn):
    def inner(*a):
        return fn(*a) * 2
    return inner
area = dbl(area)
second = use(3)
