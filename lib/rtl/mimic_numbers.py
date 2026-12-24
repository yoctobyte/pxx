# SPDX-License-Identifier: 0BSD
"""The numeric tower's names, for isinstance and as base classes."""


class Number:
    def __pxxabc__(self):
        pass


class Complex(Number):
    def __pxxabc__(self):
        pass


class Real(Complex):
    def __pxxabc__(self):
        pass


class Rational(Real):
    def __pxxabc__(self):
        pass


class Integral(Rational):
    def __pxxabc__(self):
        pass
