# SPDX-License-Identifier: 0BSD
# The names of `collections` that are plain classes: ChainMap, UserDict,
# UserList and UserString. deque, Counter, OrderedDict, defaultdict and
# namedtuple are the compiler's own; compiler/pysub.inc (PySubCollections)
# sends a program that names one of these four here.
from typing import Any
from collections.abc import MutableMapping, MutableSequence, Sequence


class ChainMap(MutableMapping):
    """Several mappings read as one; writes go to the first."""

    def __init__(self, *maps):
        self.maps = list(maps) or [{}]

    def __missing__(self, key: Any):
        raise KeyError(key)

    def __getitem__(self, key: Any):
        for m in self.maps:
            if key in m:
                return m[key]
        return self.__missing__(key)

    def _merged(self):
        out = {}
        for m in reversed(self.maps):
            for k in m:
                out[k] = None
        return out

    def __len__(self):
        return len(self._merged())

    def __iter__(self):
        return iter(self._merged())

    def __contains__(self, key: Any):
        for m in self.maps:
            if key in m:
                return True
        return False

    def __bool__(self):
        for m in self.maps:
            if m:
                return True
        return False

    def __repr__(self):
        return type(self).__name__ + "(" + ", ".join([repr(m) for m in self.maps]) + ")"

    def get(self, key: Any, default: Any = None):
        return self[key] if key in self else default

    def __setitem__(self, key: Any, value: Any):
        self.maps[0][key] = value

    def __delitem__(self, key: Any):
        if key not in self.maps[0]:
            raise KeyError("Key not found in the first mapping: %r" % (key,))
        del self.maps[0][key]

    def pop(self, key: Any, *args):
        if key in self.maps[0]:
            return self.maps[0].pop(key)
        if args:
            return args[0]
        raise KeyError("Key not found in the first mapping: %r" % (key,))

    def popitem(self):
        if not self.maps[0]:
            raise KeyError("No keys found in the first mapping.")
        return self.maps[0].popitem()

    def clear(self):
        self.maps[0].clear()

    def copy(self):
        return self.__class__(self.maps[0].copy(), *self.maps[1:])

    def new_child(self, m: Any = None, **kwargs):
        if m is None:
            m = kwargs
        elif kwargs:
            m.update(kwargs)
        return self.__class__(m, *self.maps)

    @property
    def parents(self):
        return self.__class__(*self.maps[1:])

    def __eq__(self, other: Any):
        return _plain(self) == _plain(other)

    def __or__(self, other: Any):
        r = self.copy()
        r.update(other)
        return r

    def __ior__(self, other: Any):
        self.maps[0].update(other)
        return self


def _plain(x: Any):
    if isinstance(x, MutableMapping):
        return {k: x[k] for k in x}
    return x


class UserDict(MutableMapping):
    """A dict to derive from; the contents are in .data"""

    def __init__(self, dict: Any = None, /, **kwargs):
        self.data = {}
        if dict is not None:
            self.update(dict)
        if kwargs:
            self.update(kwargs)

    def __len__(self):
        return len(self.data)

    def __getitem__(self, key: Any):
        if key in self.data:
            return self.data[key]
        return self.__missing__(key)

    def __missing__(self, key: Any):
        raise KeyError(key)

    def setdefault(self, key: Any, default: Any = None):
        try:
            return self[key]
        except KeyError:
            self[key] = default
        return default

    def __setitem__(self, key: Any, item: Any):
        self.data[key] = item

    def __delitem__(self, key: Any):
        del self.data[key]

    def __iter__(self):
        return iter(self.data)

    def __contains__(self, key: Any):
        return key in self.data

    def get(self, key: Any, default: Any = None):
        return self[key] if key in self else default

    def __repr__(self):
        return repr(self.data)

    def __eq__(self, other: Any):
        return self.data == _plain(other)

    def copy(self):
        r = self.__class__()
        r.update(self)
        return r

    def __or__(self, other: Any):
        r = self.copy()
        r.update(other)
        return r

    def __ior__(self, other: Any):
        self.update(other)
        return self


def _items(x: Any):
    if isinstance(x, UserList):
        return x.data
    return x


class UserList(MutableSequence):
    """A list to derive from; the contents are in .data"""

    def __init__(self, initlist: Any = None):
        self.data = []
        if initlist is not None:
            self.data = list(_items(initlist))

    def __repr__(self):
        return repr(self.data)

    def __lt__(self, other: Any):
        return self.data < _items(other)

    def __le__(self, other: Any):
        return self.data <= _items(other)

    def __eq__(self, other: Any):
        return self.data == _items(other)

    def __gt__(self, other: Any):
        return self.data > _items(other)

    def __ge__(self, other: Any):
        return self.data >= _items(other)

    def __contains__(self, item: Any):
        return item in self.data

    def __len__(self):
        return len(self.data)

    def __iter__(self):
        return iter(self.data)

    def __getitem__(self, i: Any):
        if isinstance(i, slice):
            return self.__class__(self.data[i])
        return self.data[i]

    def __setitem__(self, i: Any, item: Any):
        self.data[i] = item

    def __delitem__(self, i: Any):
        del self.data[i]

    def __add__(self, other: Any):
        return self.__class__(self.data + list(_items(other)))

    def __radd__(self, other: Any):
        return self.__class__(list(_items(other)) + self.data)

    def __iadd__(self, other: Any):
        self.data.extend(_items(other))
        return self

    def __mul__(self, n: int):
        return self.__class__(self.data * n)

    def append(self, item: Any):
        self.data.append(item)

    def insert(self, i: int, item: Any):
        self.data.insert(i, item)

    def pop(self, i: int = -1):
        return self.data.pop(i)

    def remove(self, item: Any):
        self.data.remove(item)

    def clear(self):
        self.data.clear()

    def copy(self):
        return self.__class__(self)

    def count(self, item: Any):
        return self.data.count(item)

    def index(self, item: Any, start: int = 0, stop: int = 9223372036854775807):
        return self.data.index(item, start, stop)

    def reverse(self):
        self.data.reverse()

    def sort(self, key: Any = None, reverse: bool = False):
        self.data = sorted(self.data, key=key, reverse=reverse)

    def extend(self, other: Any):
        self.data.extend(list(_items(other)))


def _text(x: Any):
    if isinstance(x, UserString):
        return x.data
    return x


class UserString(Sequence):
    """A str to derive from; the contents are in .data"""

    def __init__(self, seq: Any):
        self.data: str = str(seq)

    def __str__(self):
        return self.data

    def __repr__(self):
        return repr(self.data)

    def __int__(self):
        return int(self.data)

    def __float__(self):
        return float(self.data)

    def __hash__(self):
        return hash(self.data)

    def __eq__(self, other: Any):
        return self.data == _text(other)

    def __lt__(self, other: Any):
        return self.data < _text(other)

    def __le__(self, other: Any):
        return self.data <= _text(other)

    def __gt__(self, other: Any):
        return self.data > _text(other)

    def __ge__(self, other: Any):
        return self.data >= _text(other)

    def __contains__(self, char: Any):
        return str(_text(char)) in self.data

    def __len__(self):
        return len(self.data)

    def __iter__(self):
        return iter(list(self.data))

    def __getitem__(self, i: Any):
        return self.__class__(self.data[i])

    def __add__(self, other: Any):
        return self.__class__(self.data + str(other))

    def __radd__(self, other: Any):
        return self.__class__(str(other) + self.data)

    def __mul__(self, n: int):
        return self.__class__(self.data * n)

    def __mod__(self, args: Any):
        return self.__class__(self.data % args)

    def capitalize(self):
        return self.__class__(self.data.capitalize())

    def casefold(self):
        return self.__class__(self.data.casefold())

    def center(self, width: int, fill: str = " "):
        return self.__class__(self.data.center(width, fill))

    def count(self, sub: Any):
        return self.data.count(str(sub))

    def encode(self, encoding: str = "utf-8", errors: str = "strict"):
        return self.data.encode(encoding, errors)

    def endswith(self, suffix: Any):
        return self.data.endswith(suffix)

    def startswith(self, prefix: Any):
        return self.data.startswith(prefix)

    def expandtabs(self, tabsize: int = 8):
        return self.__class__(self.data.expandtabs(tabsize))

    def find(self, sub: Any):
        return self.data.find(str(sub))

    def rfind(self, sub: Any):
        return self.data.rfind(str(sub))

    def index(self, sub: Any):
        return self.data.index(str(sub))

    def rindex(self, sub: Any):
        return self.data.rindex(str(sub))

    def format(self, *args):
        fmt: Any = self.data
        return fmt.format(*args)

    def isalpha(self):
        return self.data.isalpha()

    def isalnum(self):
        return self.data.isalnum()

    def isdigit(self):
        return self.data.isdigit()

    def isdecimal(self):
        return self.data.isdecimal()

    def isnumeric(self):
        return self.data.isnumeric()

    def isidentifier(self):
        return self.data.isidentifier()

    def islower(self):
        return self.data.islower()

    def isupper(self):
        return self.data.isupper()

    def isspace(self):
        return self.data.isspace()

    def istitle(self):
        return self.data.istitle()

    def join(self, seq: Any):
        return self.data.join([str(x) for x in seq])

    def ljust(self, width: int, fill: str = " "):
        return self.__class__(self.data.ljust(width, fill))

    def rjust(self, width: int, fill: str = " "):
        return self.__class__(self.data.rjust(width, fill))

    def lower(self):
        return self.__class__(self.data.lower())

    def upper(self):
        return self.__class__(self.data.upper())

    def swapcase(self):
        return self.__class__(self.data.swapcase())

    def title(self):
        return self.__class__(self.data.title())

    def strip(self, chars: Any = None):
        return self.__class__(self.data.strip() if chars is None else self.data.strip(str(chars)))

    def lstrip(self, chars: Any = None):
        return self.__class__(self.data.lstrip() if chars is None else self.data.lstrip(str(chars)))

    def rstrip(self, chars: Any = None):
        return self.__class__(self.data.rstrip() if chars is None else self.data.rstrip(str(chars)))

    def partition(self, sep: Any):
        return self.data.partition(str(sep))

    def rpartition(self, sep: Any):
        return self.data.rpartition(str(sep))

    def removeprefix(self, prefix: Any):
        return self.__class__(self.data.removeprefix(str(prefix)))

    def removesuffix(self, suffix: Any):
        return self.__class__(self.data.removesuffix(str(suffix)))

    def replace(self, old: Any, new: Any, maxsplit: int = -1):
        return self.__class__(self.data.replace(str(old), str(new), maxsplit))

    def split(self, sep: Any = None, maxsplit: int = -1):
        return self.data.split(sep, maxsplit)

    def rsplit(self, sep: Any = None, maxsplit: int = -1):
        return self.data.rsplit(sep, maxsplit)

    def splitlines(self, keepends: bool = False):
        return self.data.splitlines(keepends)

    def translate(self, table: Any):
        return self.__class__(self.data.translate(table))

    def zfill(self, width: int):
        return self.__class__(self.data.zfill(width))
