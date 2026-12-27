import sys
if sys.platform.startswith("win"):
    import msvcrt
    def key(): return msvcrt.getwche()
else:
    def key(): return "posix"


def own_name():
    # absolute: a module `plat` at the top, not this file
    try:
        import plat
    except ImportError:
        return "no plat"
    return plat.key()
