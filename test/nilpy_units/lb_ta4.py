try:
    _ba = bytearray
except NameError:
    def _ba(obj=0): return [obj]
tab = _ba(1)
def init(c):
    global tab
    tab = _ba(2)
    return [tab]
def get(): return len(tab)
