def pick(a):
    return ("two", a)


def other(a):
    return ("other two", a)


def use():
    return pick(2), other(3)
