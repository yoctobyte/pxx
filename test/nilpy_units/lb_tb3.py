tab = 1
def init(c):
    if c <= 8: x = 3
    else:
        def x(obj=0): return [obj]
    global tab
    tab = 2
    return 1
def get(): return tab
