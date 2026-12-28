from collections import namedtuple
from . import uri


class Iri(
    namedtuple("Iri", ("a", "b")), uri.Joins
):
    slots = ()

    def __new__(cls, a, b, encoding="u"):
        ref = super(Iri, cls).__new__(cls, a or None, b)
        ref.encoding = encoding
        return ref
