from __future__ import annotations
from .api import ABCDirs
from .xdg import XM
class _Def(ABCDirs):
    @property
    def cache(self) -> str:
        """Doc."""
        return "/c/" + self.n
class Unix(XM, _Def):
    """Doc."""
    @property
    def cache(self) -> str:
        """Doc."""
        return super().cache + "/u"
