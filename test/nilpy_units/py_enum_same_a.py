from enum import Enum


class State(Enum):
    ON = 1
    OFF = 2


class Angle(Enum):
    X = "x"


def names():
    return [s.name for s in State]
