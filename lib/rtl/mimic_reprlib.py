# SPDX-License-Identifier: 0BSD
"""reprlib: a repr() that stays short. Written from the documented behaviour."""


class Repr:
    def __init__(self, *, maxlevel=6, maxtuple=6, maxlist=6, maxarray=5, maxdict=4, maxset=6,
                 maxfrozenset=6, maxdeque=6, maxstring=30, maxlong=40, maxother=30,
                 fillvalue="...", indent=None):
        self.maxlevel = maxlevel
        self.maxtuple = maxtuple
        self.maxlist = maxlist
        self.maxarray = maxarray
        self.maxdict = maxdict
        self.maxset = maxset
        self.maxfrozenset = maxfrozenset
        self.maxdeque = maxdeque
        self.maxstring = maxstring
        self.maxlong = maxlong
        self.maxother = maxother
        self.fillvalue = fillvalue
        self.indent = indent

    def repr(self, x: Any) -> str:
        return self.repr1(x, self.maxlevel)

    def repr1(self, x: Any, level: int) -> str:
        """One object at this depth: a method repr_<type> decides, if there is one."""
        name = "_".join(type(x).__name__.split())
        f = getattr(self, "repr_" + name, None)
        if f is not None:
            return f(x, level)
        return self.repr_instance(x, level)

    def _join(self, pieces: list, level: int) -> str:
        if self.indent is None:
            return ", ".join(pieces)
        if not pieces:
            return ""
        indent = self.indent
        if isinstance(indent, int):
            if indent < 0:
                raise ValueError("Repr.indent cannot be negative int (was %r)" % indent)
            indent = " " * indent
        elif not isinstance(indent, str):
            raise TypeError("Repr.indent must be a str, int or None, not " + type(indent).__name__)
        end = "\n" + (self.maxlevel - level) * indent
        return end + indent + ("," + end + indent).join(pieces) + "," + end

    def _items(self, x: Any, level: int, left: str, right: str, limit: int, trail="") -> str:
        n = len(x)
        if level <= 0 and n:
            s = self.fillvalue
        else:
            pieces = []
            for v in x:
                if len(pieces) >= limit:
                    break
                pieces.append(self.repr1(v, level - 1))
            if n > limit:
                pieces.append(self.fillvalue)
            s = self._join(pieces, level)
            if n == 1 and trail and self.indent is None:
                right = trail + right
        return left + s + right

    def repr_tuple(self, x: Any, level: int) -> str:
        return self._items(x, level, "(", ")", self.maxtuple, ",")

    def repr_list(self, x: Any, level: int) -> str:
        return self._items(x, level, "[", "]", self.maxlist)

    def repr_array(self, x: Any, level: int) -> str:
        if not x:
            return "array('%s')" % x.typecode
        return self._items(x, level, "array('%s', [" % x.typecode, "])", self.maxarray)

    def repr_set(self, x: Any, level: int) -> str:
        if not x:
            return "set()"
        return self._items(_ordered(x), level, "{", "}", self.maxset)

    def repr_frozenset(self, x: Any, level: int) -> str:
        if not x:
            return "frozenset()"
        return self._items(_ordered(x), level, "frozenset({", "})", self.maxfrozenset)

    def repr_deque(self, x: Any, level: int) -> str:
        return self._items(x, level, "deque([", "])", self.maxdeque)

    def repr_dict(self, x: Any, level: int) -> str:
        n = len(x)
        if n == 0:
            return "{}"
        if level <= 0:
            return "{" + self.fillvalue + "}"
        pieces = []
        for k in _ordered(x):
            if len(pieces) >= self.maxdict:
                break
            pieces.append(self.repr1(k, level - 1) + ": " + self.repr1(x[k], level - 1))
        if n > self.maxdict:
            pieces.append(self.fillvalue)
        return "{" + self._join(pieces, level) + "}"

    def _short(self, s: str, limit: int) -> str:
        if len(s) <= limit:
            return s
        i = max(0, (limit - 3) // 2)
        j = max(0, limit - 3 - i)
        return s[:i] + self.fillvalue + s[len(s) - j:]

    def repr_str(self, x: Any, level: int) -> str:
        s = _plain(x[:self.maxstring])
        if len(s) <= self.maxstring:
            return s
        i = max(0, (self.maxstring - 3) // 2)
        j = max(0, self.maxstring - 3 - i)
        s = _plain(x[:i] + x[len(x) - j:])
        return s[:i] + self.fillvalue + s[len(s) - j:]

    def repr_int(self, x: Any, level: int) -> str:
        return self._short(_plain(x), self.maxlong)

    def repr_instance(self, x: Any, level: int) -> str:
        try:
            s = _plain(x)
        except Exception:
            return "<%s instance at %#x>" % (type(x).__name__, id(x))
        return self._short(s, self.maxother)


def _plain(x: Any) -> str:
    return "%r" % (x,)       # the module's own repr hides the built-in one


def _ordered(x) -> list:
    """Sorted when it can be, for a stable text."""
    try:
        return sorted(x)
    except Exception:
        return list(x)


def recursive_repr(fillvalue="..."):
    """A decorator: a __repr__ that meets its own object again answers fillvalue."""
    def decorate(user_function):
        running = []

        def wrapper(self):
            key = id(self)
            if key in running:
                return fillvalue
            running.append(key)
            try:
                return user_function(self)
            finally:
                running.remove(key)
        return wrapper
    return decorate


aRepr = Repr()


def repr(x: Any) -> str:
    return aRepr.repr(x)
