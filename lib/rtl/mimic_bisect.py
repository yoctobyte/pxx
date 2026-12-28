# SPDX-License-Identifier: 0BSD
"""mimic_bisect -- CPython's `bisect` module: binary search on a sorted list.

Reached as `import bisect`, which the NilPy import resolver maps to this file
and announces (`note: bisect -> mimic_bisect (shim, subset)`). Not named
`bisect.py`: no file in this tree carries an upstream package name, so the tree
always says what a thing is, and `--no-shims` can refuse the whole category by
the `mimic_` mapping rather than by a list of names.

WHY THIS ONE IS SAFE TO WRITE COMPLETE. `bisect` is an algorithm, not a
platform surface: the six public functions are fully specified by CPython's
docs, they touch nothing outside the list handed to them, and the reference
implementation is the pure-Python `Lib/bisect.py` this mirrors. There is no
version drift to track and no backend to be wrong about -- so unlike a shim
over an OS or XML facility, "complete" here is achievable and verifiable by
comparing return VALUES against CPython, which test/lib_mimic_bisect.npy does.
(That path said `test/test_nilpy_mimic_bisect.npy` until 2026-09-11 and no such
file has ever existed -- the test is real and only its NAME was wrong here, which
is the worse of the two failures: a reader who checks finds nothing and cannot
tell an unnamed test from an untested shim.)

SCOPE. The corpus uses exactly one name: `html5lib/_trie/py.py` does
`from bisect import bisect_left`. The other five are here anyway because they
are the same eight lines twice and a caller reaches for `insort` reflexively --
this is the rare case where guessing beyond the measured scope costs nothing,
because the spec is closed and the implementation is exact.
"""
from typing import Any


def bisect_left(a, x, lo=0, hi=-1, *, key: Any = None):
    """Leftmost index where x can be inserted keeping a sorted.

    hi=-1 means "the end of the list", and that is not an invention: CPython's
    `bisect` is the C `_bisect` module, whose argument clinic gives `hi` the
    default `-1` and then does exactly `if (hi == -1) hi = len(list)`. The
    pure-Python `Lib/bisect.py` spells the same default `None`; -1 is used here
    because it keeps the parameter a plain int, and it agrees with the C module
    a caller actually gets.

    `hi == -1`, NOT `hi < 0`. That distinction is measured, not stylistic: this
    read `if hi < 0` until 2026-08-30, which made every negative hi mean "the
    end", where CPython treats -1 as the sentinel and any other negative as a
    literal bound that leaves `lo < hi` false. `bisect_left([1,2,2,2,3], 2, 0,
    -2)` was 4 here and 0 in CPython. Meaningless input, agreed — but agreeing
    with CPython on it costs one character, and "negative" and "-1" are not the
    same set.
    """
    if hi == -1:
        hi = len(a)
    if key is not None:
        while lo < hi:
            mid = (lo + hi) // 2
            k: Any = key(a[mid])
            if k < x:
                lo = mid + 1
            else:
                hi = mid
        return lo
    while lo < hi:
        mid = (lo + hi) // 2
        if a[mid] < x:
            lo = mid + 1
        else:
            hi = mid
    return lo


def bisect_right(a, x, lo=0, hi=-1, *, key: Any = None):
    """Rightmost index where x can be inserted keeping a sorted.

    `hi == -1` is the sentinel, not `hi < 0` — see bisect_left's note.
    """
    if hi == -1:
        hi = len(a)
    if key is not None:
        while lo < hi:
            mid = (lo + hi) // 2
            k: Any = key(a[mid])
            if x < k:
                hi = mid
            else:
                lo = mid + 1
        return lo
    while lo < hi:
        mid = (lo + hi) // 2
        if x < a[mid]:
            hi = mid
        else:
            lo = mid + 1
    return lo


def insort_left(a, x, lo=0, hi=-1, *, key: Any = None):
    """Insert x into sorted a, before any equal entries."""
    if key is not None:
        a.insert(bisect_left(a, key(x), lo, hi, key=key), x)
        return
    a.insert(bisect_left(a, x, lo, hi), x)


def insort_right(a, x, lo=0, hi=-1, *, key: Any = None):
    """Insert x into sorted a, after any equal entries."""
    if key is not None:
        a.insert(bisect_right(a, key(x), lo, hi, key=key), x)
        return
    a.insert(bisect_right(a, x, lo, hi), x)


# CPython's unqualified spellings: both mean the _right variant.
bisect = bisect_right
insort = insort_right
