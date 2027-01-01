from ..abc._groups import Group as Same
from .. import NAMES, abc


class Group(abc.Group):
    def name(self):
        return "one of " + str(len(NAMES))

    def put(self, e):
        self._errors = [e]


def make() -> abc.Group:
    return Group()


backend = Group
same = abc.Group is Same
