import json
import os.path
from collections import OrderedDict
from typing import Optional, Dict
from dataclasses import dataclass
LIMIT = 3
COUNT = 0
_cache = {}
def fmt(d): return "<%s>" % json.dumps(d)
class Err(ValueError): pass
class JsonMixin:
    """mix"""
    kind = "json"
    def __init__(self, *args, level: int = 1, **kw) -> None:
        super().__init__(*args, **kw)
        self.level = level
        _cache[type(self).__name__] = level
    def dump(self) -> Dict[str, int]:
        d = super().dump()
        d["json"] = LIMIT
        return OrderedDict(sorted(d.items()))
    def text(self, fmt2: Optional[str] = None):
        if LIMIT < 2: raise Err("x")
        return fmt(dict(self.dump())) + os.path.join("a", "b")
    @property
    def size(self): return super().size + 1
    @classmethod
    def make(cls, *a): return cls(*a)
    def fail(self): raise Err("bad")
class NameMixin:
    def dump(self):
        d = super().dump(); d["name"] = 1
        return d
