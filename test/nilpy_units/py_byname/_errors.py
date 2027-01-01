import functools
import sys


class Missed(Exception):
    pass


small = sys.maxsize < 3
del functools, sys
