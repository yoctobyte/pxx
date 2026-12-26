# SPDX-License-Identifier: 0BSD
"""What `dataclasses.fields` tells about a field beside its name. The compiler
(PySubDcInfo in compiler/pysub.inc) calls `note` behind a dataclass in a program
that asks, and makes a field from `field(..)` in a def here."""
from typing import Any


class _MISSING_TYPE:
    pass


class _KW_ONLY_TYPE:
    pass


MISSING: Any = _MISSING_TYPE()


class Field:
    def __init__(self, default: Any, default_factory: Any, init: Any, repr: Any, hash: Any, compare: Any, metadata: Any, kw_only: Any):
        self.name: Any = None
        self.type: Any = None
        self.default: Any = default
        self.default_factory: Any = default_factory
        self.init: Any = init
        self.repr: Any = repr
        self.hash: Any = hash
        self.compare: Any = compare
        self.metadata: Any = metadata
        self.kw_only: Any = kw_only

    def __repr__(self) -> str:
        return ("Field(name=" + repr(self.name) + ",type=" + repr(self.type) + ",default=" + repr(self.default)
                + ",default_factory=" + repr(self.default_factory) + ",init=" + repr(self.init) + ",repr=" + repr(self.repr)
                + ",hash=" + repr(self.hash) + ",compare=" + repr(self.compare) + ",metadata=mappingproxy(" + repr(self.metadata)
                + "),kw_only=" + repr(self.kw_only) + ",_field_type=_FIELD)")


def field(*, default: Any = MISSING, default_factory: Any = MISSING, init: Any = True, repr: Any = True,
          hash: Any = None, compare: Any = True, metadata: Any = None, kw_only: Any = MISSING) -> Any:
    if default is not MISSING and default_factory is not MISSING:
        raise ValueError("cannot specify both default and default_factory")
    m: Any = metadata
    if m is None:
        m = {}
    return Field(default, default_factory, init, repr, hash, compare, m, kw_only)


def value(f: Any, cls: str) -> Any:
    """the value of a field that a call of the class leaves out"""
    if not isinstance(f, Field):
        return f
    if f.default is not MISSING:
        return f.default
    if f.default_factory is not MISSING:
        return f.default_factory()
    raise TypeError(cls + ".__init__() missing 1 required positional argument: " + repr(f.name))


_seen: dict = {}


def note(cls: Any, name: str, ann: Any, f: Any) -> None:
    g: Any = f
    if not isinstance(f, Field):
        g = field(default=f)
    g.name = name
    g.type = ann
    if g.kw_only is MISSING:
        g.kw_only = False
    if cls not in _seen:
        _seen[cls] = {}
    _seen[cls][name] = g


def fields(o: Any) -> Any:
    out: Any = []
    c: Any = o
    if not isinstance(o, type):
        c = type(o)
    for d in pydc_fields(o):
        g: Any = d
        for k in c.__mro__:
            if k in _seen and d.name in _seen[k]:
                g = _seen[k][d.name]
                break
        out.append(g)
    return tuple(out)


def fieldmap(o: Any) -> Any:
    out: Any = {}
    for f in fields(o):
        out[f.name] = f
    return out
