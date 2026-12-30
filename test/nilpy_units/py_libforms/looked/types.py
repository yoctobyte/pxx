from collections.abc import Iterator
__all__ = ("isa", "is_cont")
def isa(*types):
    return lambda x: isinstance(x, types)
is_list = isa(list)
is_cont = isa(list, tuple, Iterator, range)
