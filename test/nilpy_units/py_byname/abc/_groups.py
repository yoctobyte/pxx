from abc import ABCMeta, abstractmethod

from .._errors import Missed


class Group(metaclass=ABCMeta):
    _errors = None

    def first(self):
        try:
            return self._errors.pop()
        except AttributeError:
            raise Missed("nothing")

    @abstractmethod
    def name(self): ...
