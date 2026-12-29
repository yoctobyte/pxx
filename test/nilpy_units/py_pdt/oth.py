def go(d):
    dict.__delitem__(d, 1)
    return dict.get(d, 2), dict.fromkeys([1], 0), dict(a=1)
