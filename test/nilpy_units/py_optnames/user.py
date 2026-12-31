import py_optnames

try:
    from nowhere_at_all import __version__ as other_version
except ImportError:
    other_version = None

try:
    from nowhere_at_all import LIMIT, Encoder
except ImportError:
    LIMIT = None
    Encoder = None

try:
    from nowhere_at_all import dumps as fast
except ImportError:
    fast = None


def told(v: str | None):
    return repr(v), bool(v), v is None


def all():
    return told(other_version), LIMIT, Encoder, fast, py_optnames.__version__
