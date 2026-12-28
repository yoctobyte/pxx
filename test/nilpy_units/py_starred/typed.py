from typing import TYPE_CHECKING

if TYPE_CHECKING:
    from .dels import W

LIMIT = 20


def size(w: "W"):
    return LIMIT if w else 0
