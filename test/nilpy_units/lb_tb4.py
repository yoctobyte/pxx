tab = 1
def init(c):
    def y(obj=0): return [obj]
    global tab
    tab = 2
    return 1
def get(): return tab
