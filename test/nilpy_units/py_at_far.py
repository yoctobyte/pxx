from attr import attrs, attrib, define, field, frozen
from attr.validators import instance_of


@define
class Shape:
    name: str
    size: int = field(default=1, converter=int)

    def grow(self):
        self.size += 1
        return self


@frozen
class Cold:
    t: int


@attrs
class Oldie:
    q = attrib(validator=instance_of(int))

    def __attrs_post_init__(self):
        self.r = self.q + 1
