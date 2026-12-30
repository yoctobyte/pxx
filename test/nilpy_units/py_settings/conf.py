def show(): return TIMEOUT, RETRIES, NAME, RATE, VERBOSE, HOOK, ITEMS, COUNT, TOTAL, SAME, OPT
TIMEOUT = 5
RETRIES: int = 3
NAME = "conf"
RATE = 1.5
VERBOSE = True
HOOK = None
ITEMS = [1, 2]
COUNT = 0
TOTAL = 1
SAME = 7
OPT: "str" = "x"
NEG = 0.0
def twice(): return TIMEOUT * 2, -NEG, COUNT + 1
def own():
    global COUNT, TIMEOUT
    COUNT += 1
    TIMEOUT = 8
    return COUNT, TIMEOUT
