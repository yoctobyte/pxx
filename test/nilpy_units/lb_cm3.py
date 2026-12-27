from sys import version_info
if version_info < (3,):
    map = 1
else:
    map = map
def use(x): return list(map(str, x))
