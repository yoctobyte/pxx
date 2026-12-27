# classes over int for test_nilpy_a_parent_behind_a_plain_base

from typing import TYPE_CHECKING
if TYPE_CHECKING:
    class _CustomInt(int): pass
else:
    from numbers import Integral
    class _CustomInt(Integral, int):
        """x"""
class CI(int):
    def two(self): return self * 2
