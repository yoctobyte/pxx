# SPDX-License-Identifier: 0BSD
"""Mathematical functions for complex numbers."""
import math
from typing import Any

pi = 3.141592653589793
e = 2.718281828459045
tau = 6.283185307179586
inf = float("inf")
nan = float("nan")
infj = complex(0.0, float("inf"))
nanj = complex(0.0, float("nan"))

_BIG = 1.0e153


def _c(z: Any) -> complex:
    if isinstance(z, str):
        raise TypeError("must be real number, not str")
    return complex(z)


def phase(z: Any) -> float:
    w = _c(z)
    return math.atan2(w.imag, w.real)


def polar(z: Any) -> Any:
    w = _c(z)
    return (math.hypot(w.real, w.imag), math.atan2(w.imag, w.real))


def rect(r: Any, phi: Any) -> complex:
    radius = float(r)
    angle = float(phi)
    if math.isinf(angle):
        raise ValueError("math domain error")
    if angle == 0.0:
        return complex(radius, radius * angle)
    return complex(radius * math.cos(angle), radius * math.sin(angle))


def isfinite(z: Any):
    w = _c(z)
    return math.isfinite(w.real) and math.isfinite(w.imag)


def isinf(z: Any):
    w = _c(z)
    return math.isinf(w.real) or math.isinf(w.imag)


def isnan(z: Any):
    w = _c(z)
    return math.isnan(w.real) or math.isnan(w.imag)


def isclose(a: Any, b: Any, *, rel_tol=1e-09, abs_tol=0.0):
    if rel_tol < 0.0 or abs_tol < 0.0:
        raise ValueError("tolerances must be non-negative")
    x = _c(a)
    y = _c(b)
    if x == y:
        return True
    if isinf(x) or isinf(y):
        return False
    d = abs(x - y)
    return d <= rel_tol * abs(y) or d <= rel_tol * abs(x) or d <= abs_tol


def exp(z: Any) -> complex:
    w = _c(z)
    if w.real > 708.0:
        r = math.exp(w.real - 1.0)
        re = r * math.cos(w.imag) * e
        im = r * math.sin(w.imag) * e
    else:
        r = math.exp(w.real)
        re = r * math.cos(w.imag)
        im = r * math.sin(w.imag) if w.imag else w.imag
    if (math.isinf(re) or math.isinf(im)) and isfinite(w):
        raise OverflowError("math range error")
    return complex(re, im)


def _log(w: complex) -> complex:
    ax = abs(w.real)
    ay = abs(w.imag)
    if ax == 0.0 and ay == 0.0:
        raise ValueError("math domain error")
    if ax > _BIG or ay > _BIG:
        r = math.log(math.hypot(ax / 2.0, ay / 2.0)) + math.log(2.0)
    elif ax < 1e-150 and ay < 1e-150:
        r = math.log(math.hypot(ax * 2.0 ** 60, ay * 2.0 ** 60)) - 60.0 * math.log(2.0)
    else:
        h = math.hypot(ax, ay)
        if 0.71 <= h <= 1.73:
            big = max(ax, ay)
            small = min(ax, ay)
            r = math.log1p((big - 1.0) * (big + 1.0) + small * small) / 2.0
        else:
            r = math.log(h)
    return complex(r, math.atan2(w.imag, w.real))


def log(z: Any, base: Any = None) -> complex:
    r = _log(_c(z))
    if base is None:
        return r
    b = _log(_c(base))
    if b == 0:
        raise ZeroDivisionError("division by zero")
    return r / b


def log10(z: Any) -> complex:
    r = _log(_c(z))
    k = math.log(10.0)
    return complex(r.real / k, r.imag / k)


def sqrt(z: Any) -> complex:
    w = _c(z)
    if w.real == 0.0 and w.imag == 0.0:
        return complex(0.0, w.imag)
    if math.isinf(w.imag):
        return complex(inf, w.imag)
    ax = abs(w.real)
    ay = abs(w.imag)
    if ax < 2.3e-308 and ay < 2.3e-308 and (ax > 0.0 or ay > 0.0):
        ax = ax * 2.0 ** 54
        s = math.sqrt(ax + math.hypot(ax, ay * 2.0 ** 54)) * 2.0 ** -27 / math.sqrt(2.0)
    else:
        ax = ax / 8.0
        s = 2.0 * math.sqrt(ax + math.hypot(ax, ay / 8.0))
    d = ay / (2.0 * s)
    if w.real >= 0.0:
        return complex(s, math.copysign(d, w.imag))
    return complex(d, math.copysign(s, w.imag))


def cosh(z: Any) -> complex:
    w = _c(z)
    if abs(w.real) > 708.0 and isfinite(w):
        x = w.real - math.copysign(1.0, w.real)
        re = math.cos(w.imag) * math.cosh(x) * e
        im = math.sin(w.imag) * math.sinh(x) * e
        if math.isinf(re) or math.isinf(im):
            raise OverflowError("math range error")
        return complex(re, im)
    return complex(math.cos(w.imag) * math.cosh(w.real), math.sin(w.imag) * math.sinh(w.real))


def sinh(z: Any) -> complex:
    w = _c(z)
    if abs(w.real) > 708.0 and isfinite(w):
        x = w.real - math.copysign(1.0, w.real)
        re = math.cos(w.imag) * math.sinh(x) * e
        im = math.sin(w.imag) * math.cosh(x) * e
        if math.isinf(re) or math.isinf(im):
            raise OverflowError("math range error")
        return complex(re, im)
    return complex(math.cos(w.imag) * math.sinh(w.real), math.sin(w.imag) * math.cosh(w.real))


def tanh(z: Any) -> complex:
    w = _c(z)
    if abs(w.real) > 354.0:
        return complex(math.copysign(1.0, w.real),
                       4.0 * math.sin(w.imag) * math.cos(w.imag) * math.exp(-2.0 * abs(w.real)))
    tx = math.tanh(w.real)
    ty = math.tan(w.imag)
    cx = 1.0 / math.cosh(w.real)
    txty = tx * ty
    d = 1.0 + txty * txty
    return complex(tx * (1.0 + ty * ty) / d, ((ty / d) * cx) * cx)


def cos(z: Any) -> complex:
    w = _c(z)
    return cosh(complex(-w.imag, w.real))


def sin(z: Any) -> complex:
    w = _c(z)
    r = sinh(complex(-w.imag, w.real))
    return complex(r.imag, -r.real)


def tan(z: Any) -> complex:
    w = _c(z)
    r = tanh(complex(-w.imag, w.real))
    return complex(r.imag, -r.real)


def acos(z: Any) -> complex:
    w = _c(z)
    if abs(w.real) > _BIG or abs(w.imag) > _BIG:
        re = math.atan2(abs(w.imag), w.real)
        h = math.log(math.hypot(w.real / 2.0, w.imag / 2.0)) + 2.0 * math.log(2.0)
        return complex(re, -math.copysign(h, w.imag))
    a = sqrt(complex(1.0 - w.real, -w.imag))
    b = sqrt(complex(1.0 + w.real, w.imag))
    return complex(2.0 * math.atan2(a.real, b.real), math.asinh(b.real * a.imag - b.imag * a.real))


def acosh(z: Any) -> complex:
    w = _c(z)
    if abs(w.real) > _BIG or abs(w.imag) > _BIG:
        return complex(math.log(math.hypot(w.real / 2.0, w.imag / 2.0)) + 2.0 * math.log(2.0),
                       math.atan2(w.imag, w.real))
    a = sqrt(complex(w.real - 1.0, w.imag))
    b = sqrt(complex(w.real + 1.0, w.imag))
    return complex(math.asinh(a.real * b.real + a.imag * b.imag), 2.0 * math.atan2(a.imag, b.real))


def asinh(z: Any) -> complex:
    w = _c(z)
    if abs(w.real) > _BIG or abs(w.imag) > _BIG:
        h = math.log(math.hypot(w.real / 2.0, w.imag / 2.0)) + 2.0 * math.log(2.0)
        return complex(math.copysign(h, w.real), math.atan2(w.imag, abs(w.real)))
    a = sqrt(complex(1.0 + w.imag, -w.real))
    b = sqrt(complex(1.0 - w.imag, w.real))
    return complex(math.asinh(a.real * b.imag - b.real * a.imag),
                   math.atan2(w.imag, a.real * b.real - a.imag * b.imag))


def asin(z: Any) -> complex:
    w = _c(z)
    r = asinh(complex(-w.imag, w.real))
    return complex(r.imag, -r.real)


def atanh(z: Any) -> complex:
    w = _c(z)
    if w.real < 0.0 or (w.real == 0.0 and math.copysign(1.0, w.real) < 0.0):
        r = atanh(complex(-w.real, -w.imag))
        return complex(-r.real, -r.imag)
    ay = abs(w.imag)
    if w.real > _BIG or ay > _BIG:
        h = math.hypot(w.real / 2.0, w.imag / 2.0)
        return complex(w.real / 4.0 / h / h, -math.copysign(pi / 2.0, -w.imag))
    if w.real == 1.0 and ay < 1.5e-154:
        if ay == 0.0:
            raise ValueError("math domain error")
        return complex(-math.log(math.sqrt(ay) / math.sqrt(math.hypot(ay, 2.0))),
                       math.copysign(math.atan2(2.0, -ay) / 2.0, w.imag))
    k = 1.0 - w.real
    return complex(math.log1p(4.0 * w.real / (k * k + ay * ay)) / 4.0,
                   -math.atan2(-2.0 * w.imag, k * (1.0 + w.real) - ay * ay) / 2.0)


def atan(z: Any) -> complex:
    w = _c(z)
    r = atanh(complex(-w.imag, w.real))
    return complex(r.imag, -r.real)
