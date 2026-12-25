# SPDX-License-Identifier: 0BSD
"""weakref for Nil Python.

An object is freed when its last reference goes, and pylib then empties the
cells that point at it (PyWeakGone). `ref` owns such a cell. As in CPython a
list, dict, tuple, str or number has no weak references; a function or a class
lives as long as the program, so a reference to one never empties.

`proxy(obj)` returns obj itself: every operation answers alike while the object
lives, but the reference is a strong one. Objects in a reference cycle are not
freed, so a weak reference to one stays full.
"""

import atexit


class ref:
    def __init__(self, obj, callback=None):
        self._cb = callback
        self._hash = None
        self._cell = pyweak_new(obj, self, callback is not None)

    def __call__(self):
        return pyweak_get(self._cell)

    @property
    def __callback__(self):
        return self._cb

    def _pxxdead(self):
        cb = self._cb
        self._cb = None
        if cb is not None:
            cb(self)

    def __eq__(self, other):
        if not isinstance(other, ref):
            return NotImplemented
        a = pyweak_get(self._cell)
        b = pyweak_get(other._cell)
        if a is None or b is None:
            return self is other
        return a == b

    def __hash__(self):
        if self._hash is None:
            o = pyweak_get(self._cell)
            if o is None:
                raise TypeError("weak object has gone away")
            self._hash = hash(o)
        return self._hash

    def __repr__(self):
        o = pyweak_get(self._cell)
        if o is None:
            return "<weakref at " + hex(id(self)) + "; dead>"
        return "<weakref at " + hex(id(self)) + "; to '" + type(o).__name__ + "' at " + hex(id(o)) + ">"


ReferenceType = ref


def proxy(obj, callback=None):
    return obj


def getweakrefcount(obj):
    return pyweak_count(obj)


class WeakMethod:
    def __init__(self, meth, callback=None):
        self._name = meth.__name__
        self._obj = ref(meth.__self__, callback)

    def __call__(self):
        o = self._obj()
        if o is None:
            return None
        return getattr(o, self._name)

    def __eq__(self, other):
        return isinstance(other, WeakMethod) and self._name == other._name and self._obj == other._obj

    def __hash__(self):
        return hash(self._obj)


class _Entry:
    """An entry of a weak container: tells it when its object goes."""

    def __init__(self, obj, key, home):
        self.key = key
        self.home = home
        self.cell = pyweak_new(obj, self, True)

    def get(self):
        return pyweak_get(self.cell)

    def _pxxdead(self):
        d = self.home()
        if d is not None:
            d._gone(self)


class WeakValueDictionary:
    def __init__(self, other=None, /, **kw):
        self._data = {}
        self._me = ref(self)
        if other is not None:
            self.update(other)
        for k, v in kw.items():
            self[k] = v

    def _gone(self, e):
        if self._data.get(e.key) is e:
            del self._data[e.key]

    def __setitem__(self, key, value):
        self._data[key] = _Entry(value, key, self._me)

    def __getitem__(self, key):
        o = self._data[key].get()
        if o is None:
            raise KeyError(key)
        return o

    def __delitem__(self, key):
        del self._data[key]

    def __contains__(self, key):
        return key in self._data

    def __len__(self):
        return len(self._data)

    def __iter__(self):
        return iter(list(self._data))

    def get(self, key, default=None):
        e = self._data.get(key)
        if e is None:
            return default
        o = e.get()
        return default if o is None else o

    def keys(self):
        return list(self._data)

    def values(self):
        return [e.get() for e in list(self._data.values())]

    def items(self):
        return [(k, e.get()) for k, e in list(self._data.items())]

    def setdefault(self, key, default=None):
        o = self.get(key)
        if o is None:
            self[key] = default
            return default
        return o

    def pop(self, key, *args):
        o = self.get(key)
        if o is None:
            if args:
                return args[0]
            raise KeyError(key)
        del self._data[key]
        return o

    def update(self, other=None, /, **kw):
        if other is not None:
            for k in other.keys():
                self[k] = other[k]
        for k, v in kw.items():
            self[k] = v

    def clear(self):
        self._data.clear()

    def copy(self):
        d = WeakValueDictionary()
        d.update(self)
        return d

    def __repr__(self):
        return "<WeakValueDictionary at " + hex(id(self)) + ">"


class WeakKeyDictionary:
    def __init__(self, other=None):
        self._data = {}
        self._me = ref(self)
        if other is not None:
            self.update(other)

    def _find(self, obj):
        for e in self._data.get(hash(obj), ()):
            o = e[0].get()
            if o is obj or o == obj:
                return e
        return None

    def _gone(self, w):
        row = self._data.get(w.key)
        if row is None:
            return
        for i in range(len(row)):
            if row[i][0] is w:
                del row[i]
                break
        if not row:
            del self._data[w.key]

    def __setitem__(self, key, value):
        e = self._find(key)
        if e is not None:
            e[1] = value
            return
        h = hash(key)
        self._data.setdefault(h, []).append([_Entry(key, h, self._me), value])

    def __getitem__(self, key):
        e = self._find(key)
        if e is None:
            raise KeyError(key)
        return e[1]

    def __delitem__(self, key):
        e = self._find(key)
        if e is None:
            raise KeyError(key)
        self._gone(e[0])

    def __contains__(self, key):
        return self._find(key) is not None

    def __len__(self):
        return sum(len(row) for row in self._data.values())

    def __iter__(self):
        return iter(self.keys())

    def get(self, key, default=None):
        e = self._find(key)
        return default if e is None else e[1]

    def keys(self):
        return [e[0].get() for row in list(self._data.values()) for e in row]

    def values(self):
        return [e[1] for row in list(self._data.values()) for e in row]

    def items(self):
        return [(e[0].get(), e[1]) for row in list(self._data.values()) for e in row]

    def setdefault(self, key, default=None):
        e = self._find(key)
        if e is None:
            self[key] = default
            return default
        return e[1]

    def pop(self, key, *args):
        e = self._find(key)
        if e is None:
            if args:
                return args[0]
            raise KeyError(key)
        self._gone(e[0])
        return e[1]

    def update(self, other):
        for k in other.keys():
            self[k] = other[k]

    def clear(self):
        self._data.clear()

    def __repr__(self):
        return "<WeakKeyDictionary at " + hex(id(self)) + ">"


class WeakSet:
    def __init__(self, data=None):
        self._d = WeakKeyDictionary()
        if data is not None:
            self.update(data)

    def add(self, item):
        self._d[item] = True

    def discard(self, item):
        self._d.pop(item, None)

    def remove(self, item):
        del self._d[item]

    def update(self, other):
        for x in other:
            self.add(x)

    def clear(self):
        self._d.clear()

    def pop(self):
        for x in self._d.keys():
            self.discard(x)
            return x
        raise KeyError("pop from empty WeakSet")

    def copy(self):
        return WeakSet(self)

    def __contains__(self, item):
        return item in self._d

    def __len__(self):
        return len(self._d)

    def __iter__(self):
        return iter(self._d.keys())


_live = {}


class finalize:
    def __init__(self, obj, func, /, *args, **kwargs):
        self.atexit = True
        self._call = (func, args, kwargs)
        self._cell = pyweak_new(obj, self, True)
        if not _live:
            atexit.register(_at_exit)
        _live[id(self)] = self

    def _pxxdead(self):
        self()

    def __call__(self, _=None):
        if _live.pop(id(self), None) is None:
            return None
        func, args, kwargs = self._call
        self._call = None
        return func(*args, **kwargs)

    def detach(self):
        o = pyweak_get(self._cell)
        if o is None or _live.pop(id(self), None) is None:
            return None
        func, args, kwargs = self._call
        self._call = None
        return (o, func, args, kwargs)

    def peek(self):
        o = pyweak_get(self._cell)
        if o is None or self._call is None:
            return None
        func, args, kwargs = self._call
        return (o, func, args, kwargs)

    @property
    def alive(self):
        return id(self) in _live


def _at_exit():
    for f in reversed(list(_live.values())):
        if f.atexit:
            f()
