try:
    import __pxx__  # noqa
except ImportError:
    try:
        import ctypes  # noqa
    except ImportError:
        from . import _native as _backend
        _name = "native"
    else:
        from . import _native as _backend
        _name = "native"
else:
    from . import _native as _backend
    _name = "native"


def who():
    return _name, _backend.f()


try:
    import no_such_module_at_all  # noqa
except ImportError:
    from . import _native as _second
else:
    from . import _never as _second


def second():
    return _second.f()
