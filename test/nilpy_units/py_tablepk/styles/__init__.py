from py_tablepk.styles._map import TABLE

BY = {v[1]: (v[0], k) for k, v in TABLE.items()}


def get(name):
    if name in BY:
        mod, cls = BY[name]
    else:
        mod = 'py_tablepk.styles.' + name
        cls = name.title()
    try:
        mod = __import__(mod, None, None, [cls])
    except ImportError:
        raise KeyError("no module " + repr(mod))
    return getattr(mod, cls)
