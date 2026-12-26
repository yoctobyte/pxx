__all__ = ["pad", "shout"]
WIDTH = 8
def pad(s, w=WIDTH, *, ch=" "): return s.ljust(w, ch)
def shout(s): return s.upper() + "!"
def _private(): return 0
