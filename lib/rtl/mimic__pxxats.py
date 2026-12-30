# SPDX-License-Identifier: 0BSD
"""attr, of the package attrs. That one writes the methods of a class as text and
compiles it when the program runs; here the compiler does it (compiler/pyattrs.inc)
and the methods it adds call what is in this module."""
from typing import Any
from _pxxats_exceptions import FrozenInstanceError, FrozenAttributeError, NotAnAttrsClassError

__version__ = "25.4.0"
__title__ = "attrs"


class _Nothing:
    def __repr__(self) -> str:
        return "NOTHING"

    def __str__(self) -> str:
        return "_Nothing.NOTHING"

    def __bool__(self) -> bool:
        return False


NOTHING: Any = _Nothing()
NothingType: Any = _Nothing


class AttrsInstance:
    pass


class Factory:
    def __init__(self, factory: Any, takes_self: Any = False) -> None:
        self.factory: Any = factory
        self.takes_self: Any = takes_self

    def __repr__(self) -> str:
        return "Factory(factory=" + repr(self.factory) + ", takes_self=" + repr(self.takes_self) + ")"

    def __eq__(self, other: Any) -> Any:
        if not isinstance(other, Factory):
            return NotImplemented
        return self.factory == other.factory and self.takes_self == other.takes_self

    def __hash__(self) -> int:
        return hash((self.factory, self.takes_self))


class Converter:
    def __init__(self, converter: Any, *, takes_self: Any = False, takes_field: Any = False) -> None:
        self.converter: Any = converter
        self.takes_self: Any = takes_self
        self.takes_field: Any = takes_field

    def __call__(self, value: Any, inst: Any = None, field: Any = None) -> Any:
        if self.takes_self and self.takes_field:
            return self.converter(value, inst, field)
        if self.takes_self:
            return self.converter(value, inst)
        if self.takes_field:
            return self.converter(value, field)
        return self.converter(value)


class _AndValidator:
    def __init__(self, validators: Any) -> None:
        self._validators: Any = validators

    def __call__(self, inst: Any, attr: Any, value: Any) -> None:
        for v in self._validators:
            v(inst, attr, value)

    def __repr__(self) -> str:
        return "_AndValidator(_validators=" + repr(self._validators) + ")"


def and_(*validators: Any) -> Any:
    vals: Any = []
    for v in validators:
        if isinstance(v, _AndValidator):
            vals.extend(v._validators)
        else:
            vals.append(v)
    return _AndValidator(tuple(vals))


class _Pipe:
    def __init__(self, converters: Any) -> None:
        self._converters: Any = converters

    def __call__(self, val: Any, inst: Any = None, field: Any = None) -> Any:
        for c in self._converters:
            if isinstance(c, (Converter, _Pipe)):
                val = c(val, inst, field)
            else:
                val = c(val)
        return val


def pipe(*converters: Any) -> Any:
    return _Pipe(converters)


def _convert(c: Any, val: Any, inst: Any, a: Any) -> Any:
    if isinstance(c, (Converter, _Pipe)):
        return c(val, inst, a)
    return c(val)


class _CountingAttr:
    """what field(..) answers in the body of a class"""

    def __init__(self, default: Any, validator: Any, repr: Any, hash: Any, init: Any, metadata: Any, type: Any,
                 converter: Any, kw_only: Any, eq: Any, order: Any, on_setattr: Any, alias: Any) -> None:
        self._default: Any = default
        self._validator: Any = validator
        self.repr: Any = repr
        self.hash: Any = hash
        self.init: Any = init
        self.metadata: Any = metadata
        self.type: Any = type
        self.converter: Any = converter
        self.kw_only: Any = kw_only
        self.eq: Any = eq
        self.order: Any = order
        self.on_setattr: Any = on_setattr
        self.alias: Any = alias


def _counting(default: Any, validator: Any, repr: Any, hash: Any, init: Any, metadata: Any, type: Any, converter: Any,
              factory: Any, kw_only: Any, eq: Any, order: Any, on_setattr: Any, alias: Any) -> Any:
    if hash is not None and hash is not True and hash is not False:
        raise TypeError("Invalid value for hash.  Must be True, False, or None.")
    if factory is not None:
        if default is not NOTHING:
            raise ValueError("The `default` and `factory` arguments are mutually exclusive.")
        if not callable(factory):
            raise ValueError("The `factory` argument must be a callable.")
        default = Factory(factory)
    if isinstance(validator, (list, tuple)):
        validator = and_(*validator) if validator else None
    if isinstance(converter, (list, tuple)):
        converter = pipe(*converter) if converter else None
    if isinstance(on_setattr, (list, tuple)):
        on_setattr = _pipe_setters(on_setattr)
    if metadata is None:
        metadata = {}
    if eq is None:
        eq = True
    if order is None:
        order = eq
    return _CountingAttr(default, validator, repr, hash, init, metadata, type, converter, kw_only, eq, order,
                         on_setattr, alias)


def attrib(default: Any = NOTHING, validator: Any = None, repr: Any = True, cmp: Any = None, hash: Any = None,
           init: Any = True, metadata: Any = None, type: Any = None, converter: Any = None, factory: Any = None,
           kw_only: Any = None, eq: Any = None, order: Any = None, on_setattr: Any = None, alias: Any = None) -> Any:
    if cmp is not None:
        if eq is not None or order is not None:
            raise ValueError("Don't mix `cmp` with `eq' and `order`.")
        eq = cmp
        order = cmp
    return _counting(default, validator, repr, hash, init, metadata, type, converter, factory, kw_only, eq, order,
                     on_setattr, alias)


def ib(default: Any = NOTHING, validator: Any = None, repr: Any = True, cmp: Any = None, hash: Any = None,
       init: Any = True, metadata: Any = None, type: Any = None, converter: Any = None, factory: Any = None,
       kw_only: Any = None, eq: Any = None, order: Any = None, on_setattr: Any = None, alias: Any = None) -> Any:
    return attrib(default, validator, repr, cmp, hash, init, metadata, type, converter, factory, kw_only, eq, order,
                  on_setattr, alias)


def attr(default: Any = NOTHING, validator: Any = None, repr: Any = True, cmp: Any = None, hash: Any = None,
         init: Any = True, metadata: Any = None, type: Any = None, converter: Any = None, factory: Any = None,
         kw_only: Any = None, eq: Any = None, order: Any = None, on_setattr: Any = None, alias: Any = None) -> Any:
    return attrib(default, validator, repr, cmp, hash, init, metadata, type, converter, factory, kw_only, eq, order,
                  on_setattr, alias)


def field(*, default: Any = NOTHING, validator: Any = None, repr: Any = True, hash: Any = None, init: Any = True,
          metadata: Any = None, type: Any = None, converter: Any = None, factory: Any = None, kw_only: Any = None,
          eq: Any = None, order: Any = None, on_setattr: Any = None, alias: Any = None) -> Any:
    return _counting(default, validator, repr, hash, init, metadata, type, converter, factory, kw_only, eq, order,
                     on_setattr, alias)


class Attribute:
    def __init__(self, name: Any, default: Any, validator: Any, repr: Any, hash: Any, init: Any, inherited: Any,
                 metadata: Any = None, type: Any = None, converter: Any = None, kw_only: Any = False, eq: Any = None,
                 eq_key: Any = None, order: Any = None, order_key: Any = None, on_setattr: Any = None,
                 alias: Any = None) -> None:
        self.name: Any = name
        self.default: Any = default
        self.validator: Any = validator
        self.repr: Any = repr
        self.eq: Any = eq
        self.eq_key: Any = eq_key
        self.order: Any = order
        self.order_key: Any = order_key
        self.hash: Any = hash
        self.init: Any = init
        self.metadata: Any = metadata
        self.type: Any = type
        self.converter: Any = converter
        self.kw_only: Any = kw_only
        self.inherited: Any = inherited
        self.on_setattr: Any = on_setattr
        self.alias: Any = alias

    def _with(self, changes: Any) -> Any:
        r: Any = Attribute(self.name, self.default, self.validator, self.repr, self.hash, self.init, self.inherited,
                           self.metadata, self.type, self.converter, self.kw_only, self.eq, self.eq_key, self.order,
                           self.order_key, self.on_setattr, self.alias)
        for k in changes:
            setattr(r, k, changes[k])
        return r

    def evolve(self, **changes: Any) -> Any:
        return self._with(changes)

    def __repr__(self) -> str:
        return ("Attribute(name=" + repr(self.name) + ", default=" + repr(self.default) + ", validator="
                + repr(self.validator) + ", repr=" + repr(self.repr) + ", eq=" + repr(self.eq) + ", eq_key="
                + repr(self.eq_key) + ", order=" + repr(self.order) + ", order_key=" + repr(self.order_key)
                + ", hash=" + repr(self.hash) + ", init=" + repr(self.init) + ", metadata=mappingproxy("
                + repr(self.metadata) + "), type=" + repr(self.type) + ", converter=" + repr(self.converter)
                + ", kw_only=" + repr(self.kw_only) + ", inherited=" + repr(self.inherited) + ", on_setattr="
                + repr(self.on_setattr) + ", alias=" + repr(self.alias) + ")")


class _Fields:
    """what fields(C) answers: a tuple whose members have their names too"""

    def __init__(self, items: Any) -> None:
        self._items: Any = items
        self._byname: Any = {}
        for a in items:
            self._byname[a.name] = a

    def __getitem__(self, i: Any) -> Any:
        return self._items[i]

    def __len__(self) -> int:
        return len(self._items)

    def __iter__(self) -> Any:
        return iter(self._items)

    def __contains__(self, a: Any) -> bool:
        return a in self._items

    def __getattr__(self, name: str) -> Any:
        if name[:1] != "_" or name in self._byname:
            if name in self._byname:
                return self._byname[name]
        raise AttributeError("'_Fields' object has no attribute " + repr(name))

    def __repr__(self) -> str:
        return repr(self._items)


# --- what the compiler's methods call

def reg(cls: Any, kind: str, bases: Any, own: Any, notes: Any, *a: Any, **opts: Any) -> Any:
    """the fields of cls, its bases' first"""
    if opts.get("these") is not None or opts.get("field_transformer") is not None:
        raise NotImplementedError("attrs: these and field_transformer")
    names: Any = [e[0] for e in own]
    found: Any = []
    for b in reversed(bases):
        for x in _of(b):
            if x.name not in names:
                found = [y for y in found if y.name != x.name]
                found.append(x._with({"inherited": True}))
    allkw: Any = opts.get("kw_only", False)
    if allkw and kind == "s":
        found = [y._with({"kw_only": True}) for y in found]
    hook: Any = opts.get("on_setattr")
    if isinstance(hook, (list, tuple)):
        hook = _pipe_setters(hook)
    if hook is None and kind == "define":
        hook = _both
    for name, v, tp in own:
        c: Any = v
        if not isinstance(v, _CountingAttr):
            c = _counting(v, None, True, None, True, None, None, None, None, None, None, None, None, None)
        d: Any = c._default
        val: Any = c._validator
        for n2, what, f in notes:
            if n2 == name:
                if what == "default":
                    d = Factory(f, True)
                elif val is None:
                    val = f
                else:
                    val = and_(val, f)
        eq: Any = c.eq
        ekey: Any = None
        if eq is not True and eq is not False:
            ekey = eq
            eq = True
        order: Any = c.order
        okey: Any = None
        if order is not True and order is not False:
            okey = order
            order = True
        kw: Any = c.kw_only
        if kw is None:
            kw = bool(allkw)
        alias: Any = c.alias
        if alias is None:
            alias = name.lstrip("_")
        t: Any = c.type
        if t is None:
            t = tp
        on: Any = c.on_setattr
        if on is None:
            on = hook
        found.append(Attribute(name, d, val, c.repr, c.hash, c.init, False, c.metadata, t, c.converter, kw, eq, ekey,
                               order, okey, on, alias))
    return _Fields(tuple(found))


def _of(cls: Any) -> Any:
    if hasattr(cls, "__attrs_attrs__"):
        f: Any = cls.__attrs_attrs__
        if f is not None:
            return f
    return ()


def value(self: Any, a: Any, v: Any) -> Any:
    """what field a gets when the call hands over v"""
    if v is NOTHING:
        d: Any = a.default
        if d is NOTHING:
            raise TypeError(type(self).__name__ + ".__init__() missing 1 required "
                            + ("keyword-only" if a.kw_only else "positional") + " argument: " + repr(a.alias))
        if isinstance(d, Factory):
            v = d.factory(self) if d.takes_self else d.factory()
        else:
            v = d
    if a.converter is not None:
        v = _convert(a.converter, v, self, a)
    return v


def bind(self: Any, fs: Any, args: Any, kw: Any) -> None:
    """a construction of a class with a base of another module"""
    given: Any = {}
    pos: Any = [a for a in fs if a.init and not a.kw_only]
    nm: str = type(self).__name__ + ".__init__()"
    if len(args) > len(pos):
        n: int = len(pos) + 1
        m: int = 1 + len([a for a in pos if a.default is NOTHING])
        raise TypeError(nm + " takes " + ("from " + str(m) + " to " if m < n else "") + str(n) + " positional argument" + ("" if n == 1 else "s") + " but "
                        + str(len(args) + 1) + " were given")
    for a, v in zip(pos, args):
        given[a.name] = v
    known: Any = {a.alias: a for a in fs if a.init}
    for k in kw:
        if k not in known:
            raise TypeError(nm + " got an unexpected keyword argument " + repr(k))
        if known[k].name in given:
            raise TypeError(nm + " got multiple values for argument " + repr(k))
        given[known[k].name] = kw[k]
    for a in fs:
        if a.init or a.default is not NOTHING:
            object.__setattr__(self, a.name, value(self, a, given.get(a.name, NOTHING)))


_run: Any = [True]


def check(self: Any, fs: Any) -> None:
    if _run[0]:
        for a in fs:
            if a.validator is not None and (a.init or a.default is not NOTHING):
                a.validator(self, a, getattr(self, a.name))


def excargs(self: Any, fs: Any) -> Any:
    return tuple([getattr(self, a.name) for a in fs if a.init])


_repring: Any = []


def text(self: Any, fs: Any) -> str:
    if id(self) in _repring:
        return "..."
    _repring.append(id(self))
    try:
        r: Any = []
        for a in fs:
            if a.repr is not False:
                v: Any = getattr(self, a.name, NOTHING)
                r.append(a.name + "=" + (repr(v) if a.repr is True else a.repr(v)))
        return self.__class__.__qualname__.rsplit(">.", 1)[-1] + "(" + ", ".join(r) + ")"
    finally:
        _repring.pop()


def eqkey(self: Any, fs: Any) -> Any:
    r: Any = []
    for a in fs:
        if a.eq:
            v: Any = getattr(self, a.name)
            r.append(v if a.eq_key is None else a.eq_key(v))
    return tuple(r)


def orderkey(self: Any, fs: Any) -> Any:
    r: Any = []
    for a in fs:
        if a.order:
            v: Any = getattr(self, a.name)
            r.append(v if a.order_key is None else a.order_key(v))
    return tuple(r)


def hashkey(self: Any, fs: Any) -> Any:
    r: Any = []
    for a in fs:
        if a.hash is True or a.hash is None and a.eq:
            v: Any = getattr(self, a.name)
            r.append(v if a.eq_key is None else a.eq_key(v))
    return hash(tuple(r))


def store(self: Any, fs: Any, name: str, val: Any) -> Any:
    for a in fs:
        if a.name == name:
            if a.on_setattr is not None and a.on_setattr is not NO_OP:
                return a.on_setattr(self, a, val)
            break
    return val


def frozen_store(self: Any, name: str, val: Any) -> None:
    if isinstance(self, BaseException) and name in ("__cause__", "__context__", "__traceback__",
                                                     "__suppress_context__", "__notes__"):
        object.__setattr__(self, name, val)
        return
    raise FrozenInstanceError()


def frozen_del(self: Any, name: str) -> None:
    raise FrozenInstanceError()


# --- setters

NO_OP: Any = _Nothing()


def _pipe_setters(fs: Any) -> Any:
    fs = tuple(fs)

    def run(instance: Any, attrib: Any, new_value: Any) -> Any:
        rv: Any = new_value
        for f in fs:
            rv = f(instance, attrib, rv)
        return rv

    return run


def _set_convert(instance: Any, attrib: Any, new_value: Any) -> Any:
    if attrib.converter is None:
        return new_value
    return _convert(attrib.converter, new_value, instance, attrib)


def _set_validate(instance: Any, attrib: Any, new_value: Any) -> Any:
    if _run[0] and attrib.validator is not None:
        attrib.validator(instance, attrib, new_value)
    return new_value


def _both(instance: Any, attrib: Any, new_value: Any) -> Any:
    return _set_validate(instance, attrib, _set_convert(instance, attrib, new_value))


# --- the module's functions

def has(cls: Any) -> bool:
    return hasattr(cls, "__attrs_attrs__")


def fields(cls: Any) -> Any:
    if not isinstance(cls, type):
        raise TypeError("Passed object must be a class.")
    if not has(cls):
        raise NotAnAttrsClassError(repr(cls) + " is not an attrs-decorated class.")
    return cls.__attrs_attrs__


def fields_dict(cls: Any) -> Any:
    return {a.name: a for a in fields(cls)}


def validate(inst: Any) -> None:
    check(inst, fields(inst.__class__))


def evolve(inst: Any, **changes: Any) -> Any:
    cls: Any = inst.__class__
    for a in fields(cls):
        if a.init and a.alias not in changes:
            changes[a.alias] = getattr(inst, a.name)
    return cls(**changes)


def assoc(inst: Any, **changes: Any) -> Any:
    return evolve(inst, **changes)


def resolve_types(cls: Any, globalns: Any = None, localns: Any = None, attribs: Any = None,
                  include_extras: Any = True) -> Any:
    return cls


def _plain(v: Any, how: Any, inkey: bool) -> Any:
    """a value of asdict or astuple"""
    flt, make, retain, ser, astup = how
    if has(v.__class__):
        return _tuple(v, how) if astup else _dict(v, how)
    if isinstance(v, (list, tuple, set, frozenset)):
        items: Any = [_plain(i, how, inkey) for i in v]
        if isinstance(v, tuple) and (retain or inkey):
            return tuple(items)
        if isinstance(v, set) and retain:
            return set(items)
        if isinstance(v, frozenset) and retain:
            return frozenset(items)
        return items
    if isinstance(v, dict):
        d: Any = {}
        for k in v:
            d[_plain(k, how, True)] = _plain(v[k], how, inkey)
        return d if astup or make is dict else make(d.items())
    return v


def _dict(inst: Any, how: Any) -> Any:
    flt, make, retain, ser, astup = how
    rv: Any = {}
    for a in fields(inst.__class__):
        v: Any = getattr(inst, a.name)
        if flt is not None and not flt(a, v):
            continue
        if ser is not None:
            v = ser(inst, a, v)
        rv[a.name] = _plain(v, how, False)
    return rv if make is dict else make(rv.items())


def _tuple(inst: Any, how: Any) -> Any:
    flt, make, retain, ser, astup = how
    rv: Any = []
    for a in fields(inst.__class__):
        v: Any = getattr(inst, a.name)
        if flt is None or flt(a, v):
            rv.append(_plain(v, how, False))
    return rv if make is list else tuple(rv) if make is tuple else make(rv)


def _shallow(inst: Any, flt: Any, ser: Any) -> Any:
    rv: Any = []
    for a in fields(inst.__class__):
        v: Any = getattr(inst, a.name)
        if flt is None or flt(a, v):
            rv.append((a.name, v if ser is None else ser(inst, a, v)))
    return rv


def asdict(inst: Any, recurse: Any = True, filter: Any = None, dict_factory: Any = dict,
           retain_collection_types: Any = False, value_serializer: Any = None) -> Any:
    if not recurse:
        return dict_factory(_shallow(inst, filter, value_serializer))
    return _dict(inst, (filter, dict_factory, retain_collection_types, value_serializer, False))


def astuple(inst: Any, recurse: Any = True, filter: Any = None, tuple_factory: Any = tuple,
            retain_collection_types: Any = False) -> Any:
    if not recurse:
        return tuple_factory([v for n, v in _shallow(inst, filter, None)])
    return _tuple(inst, (filter, tuple_factory, retain_collection_types, None, True))


def set_run_validators(run: Any) -> None:
    if run is not True and run is not False:
        raise TypeError("'run' must be bool.")
    _run[0] = run


def get_run_validators() -> Any:
    return _run[0]


def _refused(*a: Any, **k: Any) -> Any:
    raise NotImplementedError("attrs: only as a decorator of a class statement, under its own name")


def make_class(name: Any, attrs: Any, *a: Any, **k: Any) -> Any:
    raise NotImplementedError("attrs: make_class")


def cmp_using(eq: Any = None, lt: Any = None, le: Any = None, gt: Any = None, ge: Any = None,
              require_same_type: Any = True, class_name: Any = "Comparable") -> Any:
    raise NotImplementedError("attrs: cmp_using")


s: Any = _refused
attrs: Any = _refused
attributes: Any = _refused
dataclass: Any = _refused
define: Any = _refused
mutable: Any = _refused
frozen: Any = _refused
