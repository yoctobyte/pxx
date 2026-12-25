from . import _words
SeamError = _words.SeamError
Other = _words._Raw

def boom(n):
    raise (SeamError if n else Other)("no " + str(n))
