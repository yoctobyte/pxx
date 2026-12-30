import typing
__all__ = ("one", "Kind")
one = 1
if typing.TYPE_CHECKING:
    Kind = int
else:
    Kind = typing.Any
def takes(x: "Kind") -> int: return 1
