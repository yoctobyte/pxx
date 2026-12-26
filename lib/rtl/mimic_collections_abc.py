# SPDX-License-Identifier: 0BSD
"""The abstract base classes of collections.abc.

isinstance(x, Iterable) of a builtin value, or of an object that only has the
methods, is answered by pylib's PyAbcMember: a class whose first method is
__pxxabc__ is looked up there by its name. An object of a class that derives
from one of these is an instance in the ordinary way.

A subclass writes the few methods its base cannot know and inherits the rest,
which are written with those alone. keys(), items() and values() of a Mapping
are lists, not views.
"""


class Hashable:
    def __pxxabc__(self):
        pass

    def __hash__(self):
        raise NotImplementedError


class Iterable:
    def __pxxabc__(self):
        pass

    def __iter__(self):
        raise NotImplementedError


class Iterator:
    def __pxxabc__(self):
        pass

    def __next__(self):
        raise StopIteration

    def __iter__(self):
        return self


class Reversible:
    def __pxxabc__(self):
        pass

    def __reversed__(self):
        raise NotImplementedError

    def __iter__(self):
        raise NotImplementedError


class Generator:
    def __pxxabc__(self):
        pass


class Sized:
    def __pxxabc__(self):
        pass

    def __len__(self):
        raise NotImplementedError


class Container:
    def __pxxabc__(self):
        pass

    def __contains__(self, x):
        raise NotImplementedError


class Collection:
    def __pxxabc__(self):
        pass

    def __len__(self):
        raise NotImplementedError

    def __iter__(self):
        raise NotImplementedError

    def __contains__(self, x):
        raise NotImplementedError


class Callable:
    def __pxxabc__(self):
        pass


class Buffer:
    def __pxxabc__(self):
        pass


class Awaitable:
    def __pxxabc__(self):
        pass


class Coroutine:
    def __pxxabc__(self):
        pass


class AsyncIterable:
    def __pxxabc__(self):
        pass


class AsyncIterator:
    def __pxxabc__(self):
        pass


class AsyncGenerator:
    def __pxxabc__(self):
        pass


class MappingView:
    def __pxxabc__(self):
        pass


class Sequence:
    """Supply `__getitem__` and `__len__`."""

    def __pxxabc__(self):
        pass

    def __getitem__(self, index):
        raise IndexError

    def __len__(self):
        raise NotImplementedError

    def __iter__(self):
        i = 0
        while True:
            try:
                v = self[i]
            except IndexError:
                return
            yield v
            i += 1

    def __contains__(self, value):
        for v in self:
            if v is value or v == value:
                return True
        return False

    def __reversed__(self):
        for i in range(len(self) - 1, -1, -1):
            yield self[i]

    def index(self, value, start=0, stop=None):
        n = len(self)
        if start < 0:
            start = max(n + start, 0)
        if stop is None:
            stop = n
        elif stop < 0:
            stop += n
        i = start
        while i < stop and i < n:
            v = self[i]
            if v is value or v == value:
                return i
            i += 1
        raise ValueError

    def count(self, value):
        n = 0
        for v in self:
            if v is value or v == value:
                n += 1
        return n


class MutableSequence(Sequence):
    """Supply `__setitem__`, `__delitem__` and `insert` as well."""

    def __pxxabc__(self):
        pass

    def __setitem__(self, index, value):
        raise IndexError

    def __delitem__(self, index):
        raise IndexError

    def insert(self, index, value):
        raise IndexError

    def append(self, value):
        self.insert(len(self), value)

    def clear(self):
        while len(self) > 0:
            self.pop()

    def reverse(self):
        n = len(self)
        for i in range(n // 2):
            a = self[i]
            self[i] = self[n - i - 1]
            self[n - i - 1] = a

    def extend(self, values):
        if values is self:
            values = list(values)
        for v in values:
            self.append(v)

    def pop(self, index=-1):
        v = self[index]
        self.__delitem__(index)
        return v

    def remove(self, value):
        self.__delitem__(self.index(value))

    def __iadd__(self, values):
        self.extend(values)
        return self


class Set:
    """Supply `__contains__`, `__iter__` and `__len__`; the operators make their
    result with `_from_iterable`, which calls the class."""

    def __pxxabc__(self):
        pass

    def __contains__(self, x):
        raise NotImplementedError

    def __iter__(self):
        raise NotImplementedError

    def __len__(self):
        raise NotImplementedError

    @classmethod
    def _from_iterable(cls, it):
        return cls(it)

    def _all_in(self, other):
        for v in self:
            if v not in other:
                return False
        return True

    def __le__(self, other):
        return len(self) <= len(other) and self._all_in(other)

    def __lt__(self, other):
        return len(self) < len(other) and self._all_in(other)

    def __ge__(self, other):
        if len(self) < len(other):
            return False
        for v in other:
            if v not in self:
                return False
        return True

    def __gt__(self, other):
        return len(self) > len(other) and self >= other

    def __eq__(self, other):
        if not (isinstance(other, Set)):
            return NotImplemented
        return len(self) == len(other) and self._all_in(other)

    def __and__(self, other):
        return self._from_iterable([v for v in other if v in self])

    def __rand__(self, other):
        return self._from_iterable([v for v in other if v in self])

    def __or__(self, other):
        out = [v for v in self]
        out.extend([v for v in other])
        return self._from_iterable(out)

    def __ror__(self, other):
        return self.__or__(other)

    def __sub__(self, other):
        return self._from_iterable([v for v in self if v not in other])

    def __rsub__(self, other):
        return self._from_iterable([v for v in other if v not in self])

    def __xor__(self, other):
        out = [v for v in self if v not in other]
        out.extend([v for v in other if v not in self])
        return self._from_iterable(out)

    def isdisjoint(self, other):
        for v in other:
            if v in self:
                return False
        return True


class KeysView(Set):
    """The live keys of a Mapping; with a set operator, a plain set."""

    def __init__(self, mapping: Any):
        self._mapping = mapping

    @classmethod
    def _from_iterable(cls, it):
        return set(it)

    def __contains__(self, key):
        return key in self._mapping

    def __iter__(self):
        return iter(self._mapping)

    def __len__(self):
        return len(self._mapping)

    def __repr__(self):
        return "KeysView(" + repr(self._mapping) + ")"


class ItemsView(Set):
    def __init__(self, mapping: Any):
        self._mapping = mapping

    @classmethod
    def _from_iterable(cls, it):
        return set(it)

    def __contains__(self, item):
        try:
            v = self._mapping[item[0]]
        except KeyError:
            return False
        return v == item[1]

    def __iter__(self):
        for k in self._mapping:
            yield (k, self._mapping[k])

    def __len__(self):
        return len(self._mapping)

    def __repr__(self):
        return "ItemsView(" + repr(self._mapping) + ")"


class ValuesView(MappingView):
    def __init__(self, mapping: Any):
        self._mapping = mapping

    def __contains__(self, value):
        for k in self._mapping:
            if self._mapping[k] == value:
                return True
        return False

    def __iter__(self):
        for k in self._mapping:
            yield self._mapping[k]

    def __len__(self):
        return len(self._mapping)

    def __repr__(self):
        return "ValuesView(" + repr(self._mapping) + ")"


class MutableSet(Set):
    """Supply `add` and `discard` as well."""

    def __pxxabc__(self):
        pass

    def add(self, value):
        raise NotImplementedError

    def discard(self, value):
        raise NotImplementedError

    def remove(self, value):
        if value not in self:
            raise KeyError(value)
        self.discard(value)

    def pop(self):
        for v in self:
            self.discard(v)
            return v
        raise KeyError

    def clear(self):
        for v in [x for x in self]:
            self.discard(v)

    def __ior__(self, other):
        for v in other:
            self.add(v)
        return self

    def __iand__(self, other):
        for v in [x for x in self if x not in other]:
            self.discard(v)
        return self

    def __isub__(self, other):
        for v in [x for x in other]:
            self.discard(v)
        return self


class Mapping:
    """The read-only mapping ABC: supply `__getitem__`, `__len__` and
    `__iter__`, inherit `get`, `__contains__`, `keys`, `items` and `values`."""

    def __pxxabc__(self):
        pass

    def __iter__(self):
        # Declared-and-raising rather than absent, exactly as CPython declares it
        # abstract -- a mixin that iterates `self` needs it in scope.
        raise NotImplementedError('Mapping.__iter__ is abstract')

    def __getitem__(self, key):
        raise KeyError(key)

    def __len__(self):
        raise NotImplementedError('Mapping.__len__ is abstract')

    def get(self, key, default=None):
        """The value for `key`, or `default` -- never a KeyError. This is the
        method that makes a Mapping usable without a try/except, and it is the
        one html5lib's BoundMethodDispatcher overrides."""
        try:
            return self[key]
        except KeyError:
            return default

    def __contains__(self, key):
        # `self[key]`, not a scan of the keys: a mapping whose __getitem__
        # folds the case, or makes up a value, answers for keys it never lists.
        try:
            self[key]
        except KeyError:
            return False
        return True

    def keys(self):
        return KeysView(self)

    def items(self):
        return ItemsView(self)

    def values(self):
        return ValuesView(self)

    def __eq__(self, other):
        if not (isinstance(other, dict) or isinstance(other, Mapping)):
            return NotImplemented
        if len(other) != len(self):
            return False
        for k in self:
            if k not in other or not (self[k] == other[k]):
                return False
        return True


class MutableMapping(Mapping):
    """Adds the write half: supply `__setitem__` and `__delitem__` as well, and
    inherit `pop`, `popitem`, `clear`, `update` and `setdefault` on top of
    everything Mapping gives."""

    def __pxxabc__(self):
        pass

    def __setitem__(self, key, value):
        raise NotImplementedError('MutableMapping.__setitem__ is abstract')

    def __delitem__(self, key):
        raise NotImplementedError('MutableMapping.__delitem__ is abstract')

    def pop(self, key, *args):
        """Remove and return `key`'s value; with a second argument, return that
        instead of raising when the key is absent. Upstream distinguishes "no
        default given" from "default is None" -- `pop(k)` on a missing key
        raises, `pop(k, None)` returns None -- so the two cannot be collapsed
        into `default=None`."""
        try:
            value = self[key]
        except KeyError:
            if len(args) > 0:
                return args[0]
            raise
        self.__delitem__(key)
        return value

    def popitem(self):
        """Remove and return SOME (key, value) pair. Upstream makes no ordering
        promise for the ABC, and neither does this."""
        for k in self:
            value = self[k]
            self.__delitem__(k)
            return (k, value)
        raise KeyError('popitem(): mapping is empty')

    def clear(self):
        # Not `for k in self: del self[k]` -- mutating while iterating is
        # undefined here exactly as it is upstream, which is why CPython spells
        # this as a popitem loop too.
        while True:
            try:
                self.popitem()
            except KeyError:
                return

    def update(self, other=None, **kwargs):
        """Accepts a mapping, an iterable of pairs, or keyword arguments, in
        that order of preference -- the same three shapes `dict.update` takes,
        discriminated the way CPython discriminates them: `isinstance(other,
        Mapping)` first, then `hasattr(other, "keys")`, then pairs."""
        if other is not None:
            if isinstance(other, dict) or isinstance(other, Mapping):
                for k in other:
                    self[k] = other[k]
            else:
                for pair in other:
                    self[pair[0]] = pair[1]
        for k in kwargs:
            self[k] = kwargs[k]

    def setdefault(self, key, default=None):
        try:
            return self[key]
        except KeyError:
            self[key] = default
        return default
