from functools import lru_cache
@lru_cache(maxsize=None)
def pretty(x): return f"~{round(x, 2)}"
