_ba = bytearray
tab = _ba(1)
def init(c):
    global tab
    tab = _ba(2)
    return tab
def get(): return len(tab)
