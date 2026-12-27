from __future__ import annotations
import os
from .api import ABCDirs
class XM(ABCDirs):
    @property
    def cache(self) -> str:
        """Doc."""
        if path := os.environ.get("NO_SUCH_X", "").strip():
            return path
        return f"{super().cache}" + f"{self.n!r:>4}"
