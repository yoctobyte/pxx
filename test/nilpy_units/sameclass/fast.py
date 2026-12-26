__all__ = ["Loader"]
from sameclass._fast import CParser
from .std import *
class Loader(CParser):
    def __init__(self, s): CParser.__init__(self, s)
