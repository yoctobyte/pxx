try:
    bytearray
    _ba = bytearray
except NameError:
    def _ba(obj=0): return [obj]
tab = _ba([1] * 8)
fc = int(2**3 - 1)
def mul(x, y, prim=0): return x * y + prim
def init(c=8, prim=1):
    global _ba
    if c <= 8: _ba = bytearray
    else:
        def _ba(obj=0): return [obj]
    global tab, fc
    fc = int(2**c - 1)
    tab = _ba(fc * 2)
    x = 1
    for i in range(6):
        tab[i] = x
        x = mul(x, 2, prim)
    return [tab, fc]
def get(i): return tab[i]
