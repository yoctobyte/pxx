# SPDX-License-Identifier: 0BSD
"""mimic_statistics -- CPython's `statistics`: averages, spread, quantiles,
correlation and NormalDist.

Reached as `import statistics`, which the NilPy import resolver maps to this
file. Written from the documented behaviour and the textbook formulas;
test/test_nilpy_statistics.npy compares it with CPython.

Means, variances and deviations are worked out in whole numbers over a power of
two and rounded once, so they are the exact answer's nearest float, as in
CPython. Decimal and Fraction data are not known.
"""

import math as _math
import random as _random
import bisect as _bisect
from typing import Any


class StatisticsError(ValueError):
    pass


def _data(data):
    return data if isinstance(data, list) else list(data)


def _exact(xs):
    """The numbers of xs as (whole numbers, d): xs[i] is whole[i] / d.
    A list of ints is its own answer; nan and infinity have none: (None, 0)."""
    whole = True
    for x in xs:
        if isinstance(x, float):
            whole = False
            if not _math.isfinite(x):
                return None, 0
        elif not isinstance(x, int):
            raise TypeError(f"can't convert type '{type(x).__name__}' to numerator/denominator")
    if whole:
        return xs, 1
    pairs = [x.as_integer_ratio() if isinstance(x, float) else (x, 1) for x in xs]
    d = max([p[1] for p in pairs])        # powers of two: the largest holds all
    return [p[0] * (d // p[1]) for p in pairs], d


def _over(a, n, whole):
    """a / n, an int when the data were ints and it comes out even."""
    if whole and a % n == 0:
        return a // n
    return a / n


def _ints(xs):
    for x in xs:
        if not isinstance(x, int):
            return False
    return True


def mean(data):
    xs = _data(data)
    if not xs:
        raise StatisticsError("mean requires at least one data point")
    ns, d = _exact(xs)
    if d == 0:
        return sum(xs) / len(xs)
    return _over(sum(ns), len(xs) * d, _ints(xs))


def fmean(data, weights=None):
    xs = _data(data)
    if weights is None:
        if not xs:
            raise StatisticsError("fmean requires at least one data point")
        return _math.fsum(xs) / len(xs)
    ws = _data(weights)
    if len(ws) != len(xs):
        raise StatisticsError("data and weights must be the same length")
    den = _math.fsum(ws)
    if den == 0:
        raise StatisticsError("sum of weights must be non-zero")
    return _math.fsum([xs[i] * ws[i] for i in range(len(xs))]) / den


def geometric_mean(data):
    xs = _data(data)
    if not xs:
        raise StatisticsError("Must have a non-empty dataset")
    zero = False
    for x in xs:
        if x < 0:
            raise StatisticsError("No negative inputs allowed")
        if x == 0:
            zero = True
    if zero:
        return 0.0
    return _math.exp(_math.fsum([_math.log(x) for x in xs]) / len(xs))


def harmonic_mean(data, weights=None):
    xs = _data(data)
    n = len(xs)
    if n < 1:
        raise StatisticsError("harmonic_mean requires at least one data point")
    if n == 1 and weights is None:
        if xs[0] < 0:
            raise StatisticsError("harmonic mean does not support negative values")
        return xs[0]
    ws = [1] * n if weights is None else _data(weights)
    if len(ws) != n:
        raise StatisticsError("Number of weights does not match data size")
    for x in xs:
        if x < 0:
            raise StatisticsError("harmonic mean does not support negative values")
    if 0 in xs:
        return 0
    ns, d = _exact([ws[i] / xs[i] for i in range(n)])
    top, dt = _exact(ws)
    return sum(top) * d / (sum(ns) * dt)


def median(data):
    xs = sorted(data)
    n = len(xs)
    if n == 0:
        raise StatisticsError("no median for empty data")
    if n % 2 == 1:
        return xs[n // 2]
    return (xs[n // 2 - 1] + xs[n // 2]) / 2


def median_low(data):
    xs = sorted(data)
    if not xs:
        raise StatisticsError("no median for empty data")
    return xs[(len(xs) - 1) // 2]


def median_high(data):
    xs = sorted(data)
    if not xs:
        raise StatisticsError("no median for empty data")
    return xs[len(xs) // 2]


def median_grouped(data, interval=1.0):
    xs = sorted(data)
    n = len(xs)
    if n == 0:
        raise StatisticsError("no median for empty data")
    x = xs[n // 2]
    below = 0
    same = 0
    for v in xs:
        if v < x:
            below += 1
        elif v == x:
            same += 1
    low = float(x) - float(interval) / 2.0
    return low + interval * (n / 2 - below) / same


def _counts(data):
    seen = {}
    for x in data:
        seen[x] = seen.get(x, 0) + 1
    return seen


def mode(data):
    seen = _counts(data)
    if not seen:
        raise StatisticsError("no mode for empty data")
    best = None
    top = 0
    for x in seen:
        if seen[x] > top:
            top = seen[x]
            best = x
    return best


def multimode(data):
    seen = _counts(data)
    if not seen:
        return []
    top = max(seen.values())
    return [x for x in seen if seen[x] == top]


def _spread(xs, c, over):
    """The sum of squared distances from c, or from the mean, over `over`,
    as a fraction: (numerator, denominator)."""
    n = len(xs)
    if c is not None:
        ns, d = _exact(xs + [c])
        if d == 0:
            return _math.nan, 1
        m = ns[n]
        return sum([(ns[i] - m) * (ns[i] - m) for i in range(n)]), d * d * over
    ns, d = _exact(xs)
    if d == 0:
        return _math.nan, 1
    t = sum(ns)
    return n * sum([x * x for x in ns]) - t * t, d * d * n * over


def _root(a, b):
    """The square root of a / b, rounded once."""
    if a == 0 or isinstance(a, float):
        return float(a)
    # q with a/b * 4**q about 2**110: 55 bits of root, the last one sticky
    q = (110 - a.bit_length() + b.bit_length()) // 2
    if q >= 0:
        a <<= 2 * q
    else:
        b <<= -2 * q
    r = _math.isqrt(a // b)
    if r * r * b != a:
        r |= 1
    return r / (1 << q) if q >= 0 else float(r << -q)


def variance(data, xbar=None):
    xs = _data(data)
    if len(xs) < 2:
        raise StatisticsError("variance requires at least two data points")
    a, b = _spread(xs, xbar, len(xs) - 1)
    return _over(a, b, _ints(xs) and not isinstance(xbar, float))


def pvariance(data, mu=None):
    xs = _data(data)
    if len(xs) < 1:
        raise StatisticsError("pvariance requires at least one data point")
    a, b = _spread(xs, mu, len(xs))
    return _over(a, b, _ints(xs) and not isinstance(mu, float))


def stdev(data, xbar=None):
    xs = _data(data)
    if len(xs) < 2:
        raise StatisticsError("stdev requires at least two data points")
    a, b = _spread(xs, xbar, len(xs) - 1)
    return _root(a, b)


def pstdev(data, mu=None):
    xs = _data(data)
    if len(xs) < 1:
        raise StatisticsError("pstdev requires at least one data point")
    a, b = _spread(xs, mu, len(xs))
    return _root(a, b)


def quantiles(data, *, n=4, method="exclusive"):
    if n < 1:
        raise StatisticsError("n must be at least 1")
    xs = sorted(data)
    ld = len(xs)
    if ld < 2:
        if ld == 1:
            return xs * (n - 1)
        raise StatisticsError("must have at least one data point")
    out = []
    if method == "inclusive":
        m = ld - 1
        for i in range(1, n):
            j = i * m // n
            d = i * m - j * n
            out.append((xs[j] * (n - d) + xs[j + 1] * d) / n)
        return out
    if method == "exclusive":
        m = ld + 1
        for i in range(1, n):
            j = i * m // n
            if j < 1:
                j = 1
            elif j > ld - 1:
                j = ld - 1
            d = i * m - j * n
            out.append((xs[j - 1] * (n - d) + xs[j] * d) / n)
        return out
    raise ValueError(f"Unknown method: {method!r}")


def _pair(x, y, what):
    xs = _data(x)
    ys = _data(y)
    if len(xs) != len(ys):
        raise StatisticsError(f"{what} requires that both inputs have same number of data points")
    if len(xs) < 2:
        raise StatisticsError(f"{what} requires at least two data points")
    mx = _math.fsum(xs) / len(xs)
    my = _math.fsum(ys) / len(ys)
    return [v - mx for v in xs], [v - my for v in ys], mx, my


def _dot(a, b):
    """The sum of the products, as a fraction: (numerator, denominator)."""
    na, da = _exact(a)
    nb, db = _exact(b)
    if da == 0 or db == 0:
        return _math.nan, 1
    return sum([na[i] * nb[i] for i in range(len(a))]), da * db


def covariance(x, y):
    dx, dy, mx, my = _pair(x, y, "covariance")
    a, b = _dot(dx, dy)
    return a / b / (len(dx) - 1)


def _ranks(data):
    order = sorted([(data[i], i) for i in range(len(data))])
    out = [0.0] * len(data)
    i = 0
    n = len(order)
    while i < n:
        j = i
        while j + 1 < n and order[j + 1][0] == order[i][0]:
            j += 1
        for k in range(i, j + 1):
            out[order[k][1]] = (i + j) / 2 + 1
        i = j + 1
    return out


def correlation(x, y, *, method="linear"):
    if method not in ("linear", "ranked"):
        raise ValueError(f"Unknown method: {method!r}")
    xs = _data(x)
    ys = _data(y)
    if method == "ranked" and len(xs) == len(ys):
        xs = _ranks(xs)
        ys = _ranks(ys)
    dx, dy, mx, my = _pair(xs, ys, "correlation")
    a, b = _dot(dx, dy)
    c, d = _dot(dx, dx)
    e, f = _dot(dy, dy)
    if c == 0 or e == 0:
        raise StatisticsError("at least one of the inputs is constant")
    xx = c / d
    yy = e / f
    c, d = _dot([xx], [yy])
    return a / b / _root(c, d)


class LinearRegression:
    def __init__(self, slope, intercept):
        self.slope = slope
        self.intercept = intercept

    def __iter__(self):
        return iter((self.slope, self.intercept))

    def __getitem__(self, i):
        return (self.slope, self.intercept)[i]

    def __len__(self):
        return 2

    def __repr__(self):
        return f"LinearRegression(slope={self.slope!r}, intercept={self.intercept!r})"


def linear_regression(x, y, *, proportional=False):
    xs = _data(x)
    ys = _data(y)
    dx, dy, mx, my = _pair(xs, ys, "linear regression")
    if proportional:
        dx = xs
        dy = ys
    c, d = _dot(dx, dx)
    if c == 0:
        raise StatisticsError("x is constant")
    a, b = _dot(dx, dy)
    slope = (a / b) / (c / d)
    return LinearRegression(slope, 0.0 if proportional else my - slope * mx)


def _tail(q):
    """The standard normal's inverse, by Newton steps from a rough start."""
    low = q if q < 0.5 else 1.0 - q
    t = _math.sqrt(-2.0 * _math.log(low))
    # Abramowitz & Stegun 26.2.23
    z = t - ((0.010328 * t + 0.802853) * t + 2.515517) / (((0.001308 * t + 0.189269) * t + 1.432788) * t + 1.0)
    z = -z
    for _ in range(4):
        p = 0.5 * _math.erfc(-z / _math.sqrt(2.0))
        d = _math.exp(-z * z / 2.0) / _math.sqrt(2.0 * _math.pi)
        step = (p - low) / d
        z -= step / (1.0 + z * step / 2.0)
    return z if q < 0.5 else -z


class NormalDist:
    """A normal distribution with a mean and a standard deviation."""

    def __init__(self, mu=0.0, sigma=1.0):
        if sigma < 0.0:
            raise StatisticsError("sigma must be non-negative")
        self._mu = float(mu)
        self._sigma = float(sigma)

    @classmethod
    def from_samples(cls, data):
        xs = _data(data)
        return cls(fmean(xs), stdev(xs))

    @property
    def mean(self):
        return self._mu

    @property
    def median(self):
        return self._mu

    @property
    def mode(self):
        return self._mu

    @property
    def stdev(self):
        return self._sigma

    @property
    def variance(self):
        return self._sigma * self._sigma

    def samples(self, n, *, seed=None):
        r = _random.Random(seed)
        return [self.inv_cdf(r.random()) for _ in range(n)]

    def _need_sigma(self, what):
        if self._sigma == 0.0:
            raise StatisticsError(f"{what} not defined when sigma is zero")

    def pdf(self, x):
        self._need_sigma("pdf()")
        d = x - self._mu
        v = self._sigma * self._sigma
        return _math.exp(d * d / (-2.0 * v)) / _math.sqrt(2.0 * _math.pi * v)

    def cdf(self, x):
        self._need_sigma("cdf()")
        return 0.5 * _math.erfc((self._mu - x) / (self._sigma * _math.sqrt(2.0)))

    def inv_cdf(self, p):
        if p <= 0.0 or p >= 1.0:
            raise StatisticsError("p must be in the range 0.0 < p < 1.0")
        if p == 0.5:
            return self._mu
        return self._mu + _tail(p) * self._sigma

    def quantiles(self, n=4):
        return [self.inv_cdf(i / n) for i in range(1, n)]

    def zscore(self, x):
        self._need_sigma("zscore()")
        return (x - self._mu) / self._sigma

    def overlap(self, other):
        a = self
        b = other
        if (b._sigma, b._mu) < (a._sigma, a._mu):
            a, b = b, a
        if a._sigma == 0.0 or b._sigma == 0.0:
            raise StatisticsError("overlap() not defined when sigma is zero")
        va = a.variance
        vb = b.variance
        dv = vb - va
        dm = _math.fabs(b._mu - a._mu)
        if dv == 0.0:
            return _math.erfc(dm / (2.0 * a._sigma * _math.sqrt(2.0)))
        m = a._mu * vb - b._mu * va
        s = a._sigma * b._sigma * _math.sqrt(dm * dm + dv * _math.log(vb / va))
        x1 = (m + s) / dv
        x2 = (m - s) / dv
        return 1.0 - (_math.fabs(b.cdf(x1) - a.cdf(x1)) + _math.fabs(b.cdf(x2) - a.cdf(x2)))

    def __add__(self, other):
        if isinstance(other, NormalDist):
            return NormalDist(self._mu + other._mu, _math.hypot(self._sigma, other._sigma))
        return NormalDist(self._mu + other, self._sigma)

    def __radd__(self, other):
        return NormalDist(self._mu + other, self._sigma)

    def __sub__(self, other):
        if isinstance(other, NormalDist):
            return NormalDist(self._mu - other._mu, _math.hypot(self._sigma, other._sigma))
        return NormalDist(self._mu - other, self._sigma)

    def __rsub__(self, other):
        return NormalDist(other - self._mu, self._sigma)

    def __mul__(self, other):
        return NormalDist(self._mu * other, self._sigma * _math.fabs(other))

    def __rmul__(self, other):
        return NormalDist(self._mu * other, self._sigma * _math.fabs(other))

    def __truediv__(self, other):
        return NormalDist(self._mu / other, self._sigma / _math.fabs(other))

    def __neg__(self):
        return NormalDist(-self._mu, self._sigma)

    def __eq__(self, other):
        return isinstance(other, NormalDist) and self._mu == other._mu and self._sigma == other._sigma

    def __hash__(self):
        return hash((self._mu, self._sigma))

    def __repr__(self):
        return f"NormalDist(mu={self._mu!r}, sigma={self._sigma!r})"


# ---- estimates of a density from a sample, by kernels ----------------------

def _k_normal(t: float) -> float:
    return _math.exp(-1.0 / 2.0 * t * t) / _math.sqrt(2.0 * _math.pi)


def _c_normal(t: float) -> float:
    return 1.0 / 2.0 * _math.erfc(-t / _math.sqrt(2.0))


def _i_normal(p: float) -> float:
    return NormalDist().inv_cdf(p)


def _k_logistic(t: float) -> float:
    return 1.0 / 2.0 / (1.0 + _math.cosh(t))


def _c_logistic(t: float) -> float:
    return 1.0 - 1.0 / (_math.exp(t) + 1.0)


def _i_logistic(p: float) -> float:
    return _math.log(p / (1.0 - p))


def _k_sigmoid(t: float) -> float:
    return 1.0 / _math.pi / _math.cosh(t)


def _c_sigmoid(t: float) -> float:
    return 2.0 / _math.pi * _math.atan(_math.exp(t))


def _i_sigmoid(p: float) -> float:
    return _math.log(_math.tan(p * (_math.pi / 2.0)))


def _k_rectangular(t: float) -> float:
    return 0.5


def _c_rectangular(t: float) -> float:
    return 0.5 * t + 0.5


def _i_rectangular(p: float) -> float:
    return 2.0 * p - 1.0


def _k_triangular(t: float) -> float:
    return 1.0 - _math.fabs(t)


def _c_triangular(t: float) -> float:
    return t * t * (0.5 if t < 0.0 else -0.5) + t + 0.5


def _i_triangular(p: float) -> float:
    return _math.sqrt(2.0 * p) - 1.0 if p < 0.5 else 1.0 - _math.sqrt(2.0 - 2.0 * p)


def _k_parabolic(t: float) -> float:
    return 3.0 / 4.0 * (1.0 - t * t)


def _c_parabolic(t: float) -> float:
    return _math.sumprod((-1.0 / 4.0, 3.0 / 4.0, 1.0 / 2.0), (t ** 3, t, 1.0))


def _i_parabolic(p: float) -> float:
    return 2.0 * _math.cos((_math.acos(2.0 * p - 1.0) + _math.pi) / 3.0)


def _k_quartic(t: float) -> float:
    return 15.0 / 16.0 * (1.0 - t * t) ** 2


def _c_quartic(t: float) -> float:
    return _math.sumprod((3.0 / 16.0, -5.0 / 8.0, 15.0 / 16.0, 1.0 / 2.0), (t ** 5, t ** 3, t, 1.0))


def _k_triweight(t: float) -> float:
    return 35.0 / 32.0 * (1.0 - t * t) ** 3


def _c_triweight(t: float) -> float:
    return _math.sumprod((-5.0 / 32.0, 21.0 / 32.0, -35.0 / 32.0, 35.0 / 32.0, 1.0 / 2.0), (t ** 7, t ** 5, t ** 3, t, 1.0))


def _solve(cdf: Any, pdf: Any, p: float) -> float:
    """The t in -1..1 with cdf(t) = p, for a symmetric kernel."""
    if p > 0.5:
        return -_solve(cdf, pdf, 1.0 - p)
    lo = -1.0
    hi = 0.0
    t = -0.5
    for k in range(200):
        d: float = cdf(t) - p
        if d > 0.0:
            hi = t
        else:
            lo = t
        f: float = pdf(t)
        nt = t - d / f if f > 0.0 else lo - 1.0
        if not lo < nt < hi:
            nt = (lo + hi) / 2.0
        if _math.fabs(nt - t) < 1e-17:
            return nt
        t = nt
    return t


def _i_quartic(p: float) -> float:
    return _solve(_c_quartic, _k_quartic, p)


def _i_triweight(p: float) -> float:
    return _solve(_c_triweight, _k_triweight, p)


def _k_cosine(t: float) -> float:
    return _math.pi / 4.0 * _math.cos(_math.pi / 2.0 * t)


def _c_cosine(t: float) -> float:
    return 0.5 * _math.sin(_math.pi / 2.0 * t) + 0.5


def _i_cosine(p: float) -> float:
    return 2.0 * _math.asin(2.0 * p - 1.0) / _math.pi


# density, its integral, the inverse of that, and whether it is 0 outside -1..1
_KERNELS = {
    "normal": (_k_normal, _c_normal, _i_normal, False),
    "logistic": (_k_logistic, _c_logistic, _i_logistic, False),
    "sigmoid": (_k_sigmoid, _c_sigmoid, _i_sigmoid, False),
    "rectangular": (_k_rectangular, _c_rectangular, _i_rectangular, True),
    "triangular": (_k_triangular, _c_triangular, _i_triangular, True),
    "parabolic": (_k_parabolic, _c_parabolic, _i_parabolic, True),
    "quartic": (_k_quartic, _c_quartic, _i_quartic, True),
    "triweight": (_k_triweight, _c_triweight, _i_triweight, True),
    "cosine": (_k_cosine, _c_cosine, _i_cosine, True)}
_KERNELS["gauss"] = _KERNELS["normal"]
_KERNELS["uniform"] = _KERNELS["rectangular"]
_KERNELS["epanechnikov"] = _KERNELS["parabolic"]
_KERNELS["biweight"] = _KERNELS["quartic"]


def _kernel(data: Any, h: Any, kernel: Any) -> Any:
    if not data:
        raise StatisticsError("Empty data sequence")
    if not isinstance(data[0], (int, float)):
        raise TypeError("Data sequence must contain ints or floats")
    if h <= 0.0:
        raise StatisticsError("Bandwidth h must be positive, not h=" + repr(h))
    k = _KERNELS.get(kernel)
    if k is None:
        raise StatisticsError("Unknown kernel name: " + repr(kernel))
    return k


class _Estimate:
    def __init__(self, data: Any, h: Any, f: Any, bounded: bool, cumulative: Any, name: str):
        self.data: Any = data
        self.sample: Any = sorted(data) if bounded else data
        self.h: Any = h
        self.f: Any = f
        self.bounded: bool = bounded
        self.cumulative: Any = cumulative
        self.__doc__ = ("CDF" if cumulative else "PDF") + " estimate with h=" + repr(h) + " and kernel=" + repr(name)

    def __call__(self, x: Any) -> Any:
        f: Any = self.f
        h: Any = self.h
        n = len(self.data)
        if not self.bounded:
            s = sum([f((x - y) / h) for y in self.data])
            return s / n if self.cumulative else s / (n * h)
        if len(self.sample) != n:
            self.sample = sorted(self.data)
        a = _bisect.bisect_left(self.sample, x - h)
        b = _bisect.bisect_right(self.sample, x + h)
        s = sum([f((x - y) / h) for y in self.sample[a:b]])
        return sum([s, a]) / n if self.cumulative else s / (n * h)


def kde(data: Any, h: Any, kernel: Any = "normal", *, cumulative: Any = False) -> Any:
    """A function that estimates the density the sample was drawn from."""
    k = _kernel(data, h, kernel)
    return _Estimate(data, h, k[1] if cumulative else k[0], k[3], cumulative, kernel)


class _Draw:
    def __init__(self, data: Any, h: Any, f: Any, rnd: Any, name: str):
        self.data: Any = data
        self.h: Any = h
        self.f: Any = f
        self.rnd: Any = rnd
        self.__doc__ = "Random KDE selection with h=" + repr(h) + " and kernel=" + repr(name)

    def __call__(self) -> Any:
        f: Any = self.f
        x = self.rnd.choice(self.data)
        return x + self.h * f(self.rnd.random())


def kde_random(data: Any, h: Any, kernel: Any = "normal", *, seed: Any = None) -> Any:
    """A function that draws from the density kde() estimates."""
    k = _kernel(data, h, kernel)
    return _Draw(data, h, k[2], _random.Random(seed), kernel)
