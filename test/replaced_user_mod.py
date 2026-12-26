from replaced_base_mod import fetch, cwd
from replaced_base_mod import (use as us,
                    fetch as gf)
import replaced_plain_mod
class Box:
    def get(self): return fetch("box")
def deco(f): return f
@deco
def dd(): return "dd"
def top(): return fetch("t"), us("u"), gf("g"), cwd is not None, dd(), replaced_plain_mod.fetch("m")
def fetch2(a, *b, k=1, **c): return a, b, k, c
