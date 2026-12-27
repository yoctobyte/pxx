_ba = bytearray
tab = _ba(1)
def init(c):
    global _ba
    if c <= 8: _ba = bytearray
    else:
        def _ba(obj=0): return [obj]
    global tab
    tab = _ba(2)
    return 1
def get(): return tab
