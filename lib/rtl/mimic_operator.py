# SPDX-License-Identifier: 0BSD
"""mimic_operator -- CPython's `operator`: the operators as functions, and
itemgetter, attrgetter, methodcaller.

Reached as `import operator`, which the NilPy import resolver maps to this
file. test/test_nilpy_operator.npy compares it with CPython. The names that are
Python keywords carry an underscore, as they do there: and_, or_, not_, is_.
"""


def lt(a, b):
    return a < b


def le(a, b):
    return a <= b


def eq(a, b):
    return a == b


def ne(a, b):
    return a != b


def ge(a, b):
    return a >= b


def gt(a, b):
    return a > b


def not_(a):
    return not a


def truth(a):
    return bool(a)


def is_(a, b):
    return a is b


def is_not(a, b):
    return a is not b


def is_none(a):
    return a is None


def is_not_none(a):
    return a is not None


def add(a, b):
    return a + b


def sub(a, b):
    return a - b


def mul(a, b):
    return a * b


def truediv(a, b):
    return a / b


def floordiv(a, b):
    return a // b


def mod(a, b):
    return a % b


def pow(a, b):
    return a ** b


def neg(a):
    return -a


def pos(a):
    return +a


def abs(a):
    return a if a >= 0 else -a


def invert(a):
    return ~a


def inv(a):
    return ~a


def and_(a, b):
    return a & b


def or_(a, b):
    return a | b


def xor(a, b):
    return a ^ b


def lshift(a, b):
    return a << b


def rshift(a, b):
    return a >> b


def index(a):
    if not isinstance(a, int):
        raise TypeError(f"'{type(a).__name__}' object cannot be interpreted as an integer")
    return int(a)


def concat(a, b):
    if a is None or isinstance(a, (int, float, dict, set)):
        raise TypeError(f"'{type(a).__name__}' object can't be concatenated")
    return a + b


def contains(a, b):
    return b in a


def countOf(a, b):
    n = 0
    for x in a:
        if x is b or x == b:
            n += 1
    return n


def indexOf(a, b):
    i = 0
    for x in a:
        if x is b or x == b:
            return i
        i += 1
    raise ValueError("sequence.index(x): x not in sequence")


def getitem(a, k):
    return a[k]


def setitem(a, k, v):
    a[k] = v


def delitem(a, k):
    del a[k]


def length_hint(a, default=0):
    try:
        return len(a)
    except TypeError:
        return default


def iadd(a, b):
    a += b
    return a


def isub(a, b):
    a -= b
    return a


def imul(a, b):
    a *= b
    return a


def itemgetter(item, *items):
    """A callable that fetches one item, or a tuple of several."""
    if not items:
        return lambda x: x[item]
    keys = (item,) + tuple(items)
    return lambda x: tuple([x[k] for k in keys])


def _walk(x, names):
    for n in names:
        x = getattr(x, n)
    return x


def attrgetter(attr, *attrs):
    """A callable that fetches one attribute, dotted names followed, or a tuple."""
    if not isinstance(attr, str):
        raise TypeError("attribute name must be a string")
    if not attrs:
        names = attr.split(".")
        return lambda x: _walk(x, names)
    paths = [a.split(".") for a in (attr,) + tuple(attrs)]
    return lambda x: tuple([_walk(x, p) for p in paths])


def methodcaller(name, *args, **kwargs):
    """A callable that calls the named method with these arguments."""
    if kwargs:
        return lambda x: getattr(x, name)(*args, **kwargs)
    return lambda x: getattr(x, name)(*args)


def matmul(a, b):
    return a @ b


def call(obj, /, *args, **kwargs):
    if kwargs:
        return obj(*args, **kwargs)
    return obj(*args)


def iand(a, b):
    a &= b
    return a


def iconcat(a, b):
    a += b
    return a


def ifloordiv(a, b):
    a //= b
    return a


def ilshift(a, b):
    a <<= b
    return a


def imatmul(a, b):
    a @= b
    return a


def imod(a, b):
    a %= b
    return a


def ior(a, b):
    a |= b
    return a


def ipow(a, b):
    a **= b
    return a


def irshift(a, b):
    a >>= b
    return a


def itruediv(a, b):
    a /= b
    return a


def ixor(a, b):
    a ^= b
    return a
