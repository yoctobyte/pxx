from importlib import import_module

from .abc import Group

NAMES = "one", "two", "three"
loaded: dict[str, type[Group]] = {}


def get(name):
    try:
        return loaded[name]
    except KeyError:
        module = import_module(f"py_byname._back._{name}")
        loaded[name] = module.backend
        return module.backend
