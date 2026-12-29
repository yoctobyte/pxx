# SPDX-License-Identifier: 0BSD
from typing import Any
class P:
    def __init__(self, *seg):
        self._s = "/".join(seg)
    def __str__(self): return self._s
