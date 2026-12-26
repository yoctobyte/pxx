try:
    import nosuch as glob
except ImportError:
    glob = None
time = 5
def x(): return glob, time
