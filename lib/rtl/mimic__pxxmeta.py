# What compiler/pymeta.inc calls for a class with a metaclass.

from typing import Any


def type_call(cls: Any, *a, **k):
    """type.__call__(cls, *a, **k)"""
    if hasattr(cls, '_pxx_new'):
        o = cls._pxx_new(cls, *a, **k)
    else:
        o = pynew_raw(cls)
    if pynew_init(o, cls):
        o.__init__(*a, **k)
    return o


def type_new(cls: Any, d: Any):
    """type.__new__(mcs, name, bases, d): the class is there; what d says else"""
    old = cls.__dict__
    for k in list(d):
        if k not in old or old[k] is not d[k]:
            setattr(cls, k, d[k])
    return cls


def meta_args(cls: Any):
    """the name and a copy of the attributes, as the metaclass gets them"""
    return cls.__name__, dict(cls.__dict__)


def _ask(c: Any, op: str, a: Any):
    """len(c), iter(c), .. of a class c whose metaclass says what that is

    pylib's PyMetaAsk has looked already whether c says anything about op."""
    if op == 'repr':
        if hasattr(c, '_pxxm_repr'): return (c._pxxm_repr(),)
        if hasattr(c, '_pxxm_str'): return (c._pxxm_str(),)
    elif op == 'hook':
        # M(name, bases, d): a is the bases
        if hasattr(c, '_pxxm_hook'): c._pxxm_hook(a)
    elif op == 'len':
        if hasattr(c, '_pxxm_len'): return (c._pxxm_len(),)
    elif op == 'iter':
        if hasattr(c, '_pxxm_iter'): return (list(c._pxxm_iter()),)
    elif op == 'getitem':
        if hasattr(c, '_pxxm_getitem'): return (c._pxxm_getitem(a),)
    elif op == 'contains':
        if hasattr(c, '_pxxm_contains'): return (c._pxxm_contains(a),)
    elif op == 'instancecheck':
        if hasattr(c, '_pxxm_instancecheck'): return (c._pxxm_instancecheck(a),)
        if hasattr(c, '__subclasshook__'): return (c.__subclasshook__(type(a)),)
    elif op == 'subclasscheck':
        if hasattr(c, '_pxxm_subclasscheck'): return (c._pxxm_subclasscheck(a),)
        if hasattr(c, '__subclasshook__'): return (c.__subclasshook__(a),)
    return None


def _asker(on):
    # a closure: what pylib calls it with is installed where one is made
    def ask(c: Any, op: Any, a: Any):
        return _ask(c, op, a) if on else None
    return ask


pymeta_set(_asker(True))
