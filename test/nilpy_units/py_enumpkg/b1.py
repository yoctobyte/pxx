import enum
class IE(enum.IntEnum):
    @classmethod
    def two(cls): return cls["A"]
