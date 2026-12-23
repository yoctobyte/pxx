import enum
class Kind(enum.Enum):
    DOT = 0
    LINE = 1
    @classmethod
    def parse(cls, s):
        return cls[s.upper()]
class Named(enum.Enum):
    def label(self):
        return self.name.title()
class Shape:
    def __init__(self, kind=Kind.DOT):
        self.kind = kind
def all_kinds():
    return [k.name for k in Kind]
