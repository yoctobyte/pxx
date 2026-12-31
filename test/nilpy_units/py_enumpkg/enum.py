import enum
from typing import Any
class IntEnum(enum.IntEnum):
    @classmethod
    def _missing_(cls, value):
        val = int.__new__(cls, value)
        val._name_ = f"{cls.pre()}{value}"
        val._value_ = value
        return val
    @classmethod
    def pre(cls): return ""
