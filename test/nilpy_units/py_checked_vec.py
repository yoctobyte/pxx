from abc import ABCMeta
from typing import Generic, TypeVar
from py_plain_vec import PlainVec

T = TypeVar("T")


def every(bases, seen):
    for c in bases:
        if c not in seen:
            seen.append(c)
            every(c.__bases__, seen)
    return seen


class Meta(ABCMeta):
    def __new__(mcs, name, bases, dct):
        dct["over"] = [c.__name__ for c in every(bases, []) if c.__name__ != "Generic"]
        return super(Meta, mcs).__new__(mcs, name, bases, dct)


class Checked(object):
    def tag(self):
        return "checked"


class CheckedVec(Generic[T], PlainVec, Checked, metaclass=Meta):
    def evolver(self):
        return CheckedVec.Evolver(self)

    class Evolver(PlainVec.Evolver):
        def get(self):
            return super(CheckedVec.Evolver, self).get() + 100
