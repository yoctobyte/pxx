import re
PAT = re.compile("a")
def f(tok, pair): return tok.match(*pair)
