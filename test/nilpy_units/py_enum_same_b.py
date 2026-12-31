from enum import IntEnum


class State(IntEnum):
    IDLE = 5
    BUSY = 6


def names():
    return [s.name for s in State], State(5), State["BUSY"], len(State)


class Fixed:
    def __init__(self, v):
        self.v = v


class Angle(Fixed):
    f = 2

    def turn(self):
        return self.v * self.f


class Biased(Angle):
    f = 3
