import sys
import ctypes
if sys.platform == "win32":
    windll = 1
else:
    raise ImportError(f"{__name__} can only be imported on Windows")
from ctypes import wintypes
C = wintypes._COORD
class Term:
    def f(self) -> C: return 1
