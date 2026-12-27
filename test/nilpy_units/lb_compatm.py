from sys import version_info
if version_info < (3,):
    from itertools import imap, izip
    map = imap
    zip = izip
    text_type = unicode
else:
    map = map
    zip = zip
    text_type = str
def use(x): return list(map(str, x))
