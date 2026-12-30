import importlib
from importlib import import_module
_t = {"a": "pl.sub.one.hello", "b": "pl.sub.two.Thing", "c": "pl.nope.x"}
def load(n):
    m, f = _t[n].rsplit(".", 1)
    return getattr(import_module(m), f)
def load2(n):
    m, f = _t[n].rsplit(".", 1)
    return getattr(__import__(m, None, None, [f]), f)
def load3(n): return importlib.import_module("." + n, "pl.sub")
