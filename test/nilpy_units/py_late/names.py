from math import (acos, acosh, asin, asinh, atan, atan2, atanh, cbrt, ceil, comb, copysign, cos, cosh, degrees, dist, e, erf, erfc, exp, exp2, expm1, fabs, factorial, floor, fmod, frexp, fsum, gamma, gcd, hypot, inf, isclose, isfinite, isinf, isnan, isqrt, lcm, ldexp, lgamma, log, log10, log1p, log2, modf, nan, nextafter, perm, pi, pow, prod, radians, remainder, sin, sinh, sqrt, tan, tanh, tau, trunc, ulp)
from time import time, sleep, perf_counter, monotonic, strftime, gmtime
from os.path import join, exists, basename
from os import getcwd, environ, path
from sys import argv, maxsize, version_info, stdout
from itertools import count, chain, islice, groupby
from functools import partial, reduce, wraps, lru_cache
from collections import OrderedDict, deque, namedtuple, defaultdict, Counter
from operator import itemgetter, attrgetter, add
from re import compile, match, sub
from json import dumps, loads
from string import ascii_letters
from datetime import datetime, timedelta
from random import random, choice, seed
print("loaded", copysign(1, -2), gcd(4, 6), join("a", "b"))
