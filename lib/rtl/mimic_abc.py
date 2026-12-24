"""abc: abstract base classes.

The compiler reads @abstractmethod and metaclass=ABCMeta itself (PySubDecos,
compiler/pysub.inc) and refuses to construct a class with an abstract method
left. ABC.register and __abstractmethods__ are not here.
"""


class ABC:
    pass


class ABCMeta:
    pass


def abstractmethod(funcobj):
    return funcobj
