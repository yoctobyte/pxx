from .compat import JSONDecodeError as CompatError


class Bad(OSError, CompatError):
    pass
