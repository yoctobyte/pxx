# SPDX-License-Identifier: 0BSD
"""timeit for Nil Python. The statement is a callable: there is no compiler in a
compiled program to give a string to."""
import time

default_number = 1000000
default_repeat = 5
default_timer = time.perf_counter


class Timer:
    def __init__(self, stmt=None, setup=None, timer=None, globals=None):
        if isinstance(stmt, str) or isinstance(setup, str):
            raise ValueError("timeit in Nil Python takes a callable, not source text")
        self.stmt = stmt
        self.setup = setup
        self.timer = timer

    def timeit(self, number=default_number):
        stmt = self.stmt
        if self.setup is not None:
            self.setup()
        clock = self.timer
        if clock is None:
            t0 = time.perf_counter()
        else:
            t0 = clock()
        if stmt is not None:
            for _ in range(number):
                stmt()
        if clock is None:
            return time.perf_counter() - t0
        return clock() - t0

    def repeat(self, repeat=default_repeat, number=default_number):
        return [self.timeit(number) for _ in range(repeat)]

    def autorange(self, callback=None):
        i = 1
        while True:
            for j in (1, 2, 5):
                number = i * j
                taken = self.timeit(number)
                if callback:
                    callback(number, taken)
                if taken >= 0.2:
                    return number, taken
            i *= 10


def timeit(stmt=None, setup=None, timer=None, number=default_number, globals=None):
    return Timer(stmt, setup, timer).timeit(number)


def repeat(stmt=None, setup=None, timer=None, repeat=default_repeat, number=default_number, globals=None):
    return Timer(stmt, setup, timer).repeat(repeat, number)
