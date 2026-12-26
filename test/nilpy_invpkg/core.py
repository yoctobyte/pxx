from __future__ import annotations
from typing import TYPE_CHECKING, Iterator
from .errors import LimitError
from .util.text import pad
from . import config as cfg
if TYPE_CHECKING:
    from .store import Store
class Inventory:
    def __init__(self, store: Store, *, limit: int | None = None) -> None:
        self.store = store
        self.limit = limit if limit is not None else cfg.LIMIT
    def add(self, name: str, n: int = 1) -> Inventory:
        if self.total() + n > self.limit: raise LimitError(name, n, limit=self.limit)
        self.store.put(name, self.store.get(name, 0) + n)
        return self
    def total(self) -> int: return sum(self.store.values())
    def report(self) -> Iterator[str]:
        for k in sorted(self.store): yield f"{pad(k)}|{self.store.get(k):>3}"
        yield pad("total") + f"|{self.total():>3}"
