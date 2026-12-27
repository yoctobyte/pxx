try:
    import ctypes
    windll = ctypes.WinDLL("x")
except (AttributeError, ImportError):
    windll = None
    a = lambda *_: 1
else:
    def info(h): return windll.info(h)
    X = 5
