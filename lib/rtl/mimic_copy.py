# SPDX-License-Identifier: 0BSD
"""mimic_copy -- CPython's `copy.copy` and `copy.deepcopy`, for the container cases.

Reached as `import copy`, which the NilPy import resolver maps to this file and
announces (`note: copy -> mimic_copy (shim, subset)`). Not named `copy.py`: no
file in this tree carries an upstream package name.

OBJECTS. An instance of a class is copied as CPython's default copies it: a new
instance of the same class, made without running __init__, holding the same
attributes (`copy`) or copies of them (`deepcopy`). A class's own `__copy__` /
`__deepcopy__` is called instead when it has one. `__reduce_ex__` and
`__getstate__` are not consulted. A value the runtime cannot copy (an open
file, a generator) raises; returning the argument unchanged would silently
share the state the caller asked to have copied.

SCOPE. `html5lib/treebuilders/etree.py` does `from copy import copy` and
applies it to an element's attribute dict. Lists, sets and the immutables are
here because they are the same dispatch and cost a line each.

`deepcopy`, FOR THE SAME SUBSET. It recurses through dicts, lists, sets and
tuples and keeps the immutables, with CPython's memo, so a container reached
twice is copied once and shared in the copy as it was in the original, and a
cycle terminates. That is also what a JSON-shaped document needs -- TSP's blueprint editor deep-copies its doc
for every undo step. A "deepcopy" that stopped one level down would be a
shallow copy under a name that promises otherwise, which is why it recurses
fully or refuses.
"""
import dataclasses



class Error(Exception):
    """CPython names this `copy.Error`; callers occasionally catch it."""


def copy(x):
    """A shallow copy of a builtin container; anything else raises.

    The immutables (str, bytes, int, float, bool, tuple, None) are returned as
    themselves -- which is not a special case but the correct answer, and is
    exactly what CPython does: copying a value nobody can mutate is identity.
    """
    if type(x) is dict:
        return dict(x)
    # a defaultdict, Counter, OrderedDict or deque stays one
    kind = type(x).__name__
    if kind in ("defaultdict", "Counter", "OrderedDict", "deque"):
        g = getattr(x, "copy")
        return g()
    if isinstance(x, (dict, list, set)) and kind not in ("list", "set") and hasattr(x, "__copy__"):
        # a subclass with its own
        f = getattr(x, "__copy__")
        return f()
    if isinstance(x, dict):
        return dict(x)
    if isinstance(x, list):
        return list(x)
    if isinstance(x, set):
        return set(x)
    if isinstance(x, frozenset):
        return frozenset(x)
    if isinstance(x, (str, bytes, int, float, bool, tuple)):
        return x
    if x is None:
        return x
    if callable(x):
        return x
    if pyobj_copyable(x):
        if hasattr(x, "__copy__"):
            f = getattr(x, "__copy__")
            return f()
        return pyobj_clone(x)
    raise Error("un(deep)copyable object of type " + type(x).__name__)


def deepcopy(x, memo=None):
    """A deep copy of builtin containers, recursively; anything else raises."""
    if memo is None:
        memo = {}
    if x is None or isinstance(x, (str, bytes, int, float, bool)):
        return x
    k = id(x)
    if k in memo:
        return memo[k]
    if isinstance(x, dict):
        # empty, but still a defaultdict, Counter or OrderedDict if x is one
        d = x.__copy__()
        d.clear()
        memo[k] = d
        for key in x:
            d[key] = deepcopy(x[key], memo)
        return d
    if type(x).__name__ == "deque":
        q = x.__copy__()
        q.clear()
        memo[k] = q
        for e in x:
            q.append(deepcopy(e, memo))
        return q
    if isinstance(x, list):
        out = []
        memo[k] = out
        for e in x:
            out.append(deepcopy(e, memo))
        return out
    if isinstance(x, tuple):
        t = tuple([deepcopy(e, memo) for e in x])
        memo[k] = t
        return t
    if isinstance(x, set):
        st = set(x)      # elements are hashable, so immutable here
        memo[k] = st
        return st
    if isinstance(x, frozenset):
        return x
    if callable(x):
        return x
    if pyobj_copyable(x):
        if hasattr(x, "__deepcopy__"):
            f = getattr(x, "__deepcopy__")
            o = f(memo)
            memo[k] = o
            return o
        o = pyobj_clone(x)
        memo[k] = o
        for i in range(pyobj_slot_count(x)):
            pyobj_slot_set(o, i, deepcopy(pyobj_slot_get(x, i), memo))
        for name in pyobj_dyn_names(x):
            setattr(o, name, deepcopy(getattr(x, name), memo))
        return o
    raise Error("un(deep)copyable object of type " + type(x).__name__)


def replace(obj, /, **changes):
    """A copy of obj with some fields changed."""
    if hasattr(obj, "__replace__"):
        return obj.__replace__(**changes)
    if hasattr(obj, "_replace"):
        return obj._replace(**changes)
    if dataclasses.is_dataclass(obj) and not isinstance(obj, type):
        for f in dataclasses.fields(obj):
            if f.name not in changes:
                changes[f.name] = getattr(obj, f.name)
        return type(obj)(**changes)
    raise TypeError("replace() does not support %s objects" % type(obj).__name__)
