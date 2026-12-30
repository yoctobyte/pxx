try:
    from nomodule_here import RLock
except Exception:
    class RLock:
        def __enter__(self): return "own"
        def __exit__(self, *a): pass
try:
    from nomodule_here import Two
except (ImportError, AttributeError) as e:
    class Two:
        name = "own two"
try:
    from nomodule_here import Three
except:
    class Three:
        pass
