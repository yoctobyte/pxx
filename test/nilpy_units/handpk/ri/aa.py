"""
class Box

is no declaration here.
"""
from typing import Generic, TypeVar
T = TypeVar("T")
def q(): return "aq"
def tok(): return "at"
class Box(Generic[T]):
    def __init__(self, v=1): self.v = v
