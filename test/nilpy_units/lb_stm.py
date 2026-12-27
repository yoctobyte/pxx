from __future__ import annotations
import string
class K:
    def ok(self, k): return any(c not in string.ascii_letters + string.digits + "-" for c in k)
class String(str):
    @classmethod
    def raw(cls, v): return cls(v)
