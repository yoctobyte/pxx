from .base import missing
from .base import Mark as Tag

exported = ["Loop", "missing", "Tag", "shout"]


class Loop:
    def __init__(self, xs):
        self.length = len(xs)


def shout(s):
    return s.upper() + "!"
