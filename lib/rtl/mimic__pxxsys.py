# SPDX-License-Identifier: 0BSD
"""The part of sys that is not in the runtime itself. `sys.intern` and the like
are taken from here (PySubSysNames in the compiler)."""
import sys
from collections import namedtuple
from typing import Any


def _shown(name: str, t: Any) -> str:
    out = []
    # not getattr(t, f): a computed name makes every method of the program boxed
    vals = list(t)
    i = 0
    for f in t._fields:
        out.append(f + "=" + repr(vals[i]))
        i += 1
    return name + "(" + ", ".join(out) + ")"


class _float_info(namedtuple("float_info", "max max_exp max_10_exp min min_exp min_10_exp dig mant_dig epsilon radix rounds")):
    def __repr__(self):
        return _shown("sys.float_info", self)



class _int_info(namedtuple("int_info", "bits_per_digit sizeof_digit default_max_str_digits str_digits_check_threshold")):
    def __repr__(self):
        return _shown("sys.int_info", self)



class _hash_info(namedtuple("hash_info", "width modulus inf nan imag algorithm hash_bits seed_bits cutoff")):
    def __repr__(self):
        return _shown("sys.hash_info", self)



class _thread_info(namedtuple("thread_info", "name lock version")):
    def __repr__(self):
        return _shown("sys.thread_info", self)



class _flags(namedtuple("flags", "debug inspect interactive optimize dont_write_bytecode no_user_site no_site ignore_environment verbose bytes_warning quiet hash_randomization isolated dev_mode utf8_mode warn_default_encoding safe_path int_max_str_digits")):
    def __repr__(self):
        return _shown("sys.flags", self)


float_info = _float_info(1.7976931348623157e+308, 1024, 308, 2.2250738585072014e-308, -1021, -307, 15, 53,
                         2.220446049250313e-16, 2, 1)
int_info = _int_info(30, 4, 4300, 640)
hash_info = _hash_info(64, 2305843009213693951, 314159, 0, 1000003, "siphash13", 64, 128, 0)
thread_info = _thread_info("pthread", "semaphore", None)
flags = _flags(0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, False, 0, 0, False, 4300)

maxunicode = 0x10ffff
prefix = "/usr"
exec_prefix = "/usr"
base_prefix = "/usr"
base_exec_prefix = "/usr"
platlibdir = "lib"
abiflags = ""
api_version = 1013
float_repr_style = "short"
dont_write_bytecode = False
pycache_prefix: Any = None
warnoptions: Any = []
meta_path: Any = []
path_hooks: Any = []
path_importer_cache: Any = {}
copyright = "Copyright (c) the authors of this program"
path: Any = [sys.argv[0].rpartition("/")[0] or "."] if sys.argv else ["."]
orig_argv: Any = list(sys.argv)
stdlib_module_names = frozenset((
    "abc annotationlib antigravity argparse array ast asyncio atexit base64 bdb binascii bisect builtins "
    "bz2 cProfile calendar cmath cmd code codecs codeop collections colorsys compileall compression "
    "concurrent configparser contextlib contextvars copy copyreg csv ctypes curses dataclasses datetime "
    "dbm decimal difflib dis doctest email encodings ensurepip enum errno faulthandler fcntl filecmp "
    "fileinput fnmatch fractions ftplib functools gc genericpath getopt getpass gettext glob graphlib grp "
    "gzip hashlib heapq hmac html http idlelib imaplib importlib inspect io ipaddress itertools json "
    "keyword linecache locale logging lzma mailbox marshal math mimetypes mmap modulefinder msvcrt "
    "multiprocessing netrc nt ntpath nturl2path numbers opcode operator optparse os pathlib pdb pickle "
    "pickletools pkgutil platform plistlib poplib posix posixpath pprint profile pstats pty pwd "
    "py_compile pyclbr pydoc pydoc_data pyexpat queue quopri random re readline reprlib resource "
    "rlcompleter runpy sched secrets select selectors shelve shlex shutil signal site smtplib socket "
    "socketserver sqlite3 sre_compile sre_constants sre_parse ssl stat statistics string stringprep "
    "struct subprocess symtable sys sysconfig syslog tabnanny tarfile tempfile termios textwrap this "
    "threading time timeit tkinter token tokenize tomllib trace traceback tracemalloc tty turtle "
    "turtledemo types typing unicodedata unittest urllib uuid venv warnings wave weakref webbrowser "
    "winreg winsound wsgiref xml xmlrpc zipapp zipfile zipimport zlib zoneinfo "
).split())
builtin_module_names = tuple(
    "_io builtins errno gc itertools marshal posix pwd sys time".split())

_state: Any = {"limit": 1000, "digits": 4300, "switch": 0.005, "hooks": []}
_interned: Any = {}


def intern(string: Any) -> Any:
    if type(string) is not str:
        raise TypeError("intern() argument must be str, not " + type(string).__name__
                        if not isinstance(string, str) else "can't intern " + type(string).__name__)
    return _interned.setdefault(string, string)


def getrecursionlimit() -> int:
    return _state["limit"]


def setrecursionlimit(limit: Any) -> None:
    if not isinstance(limit, int):
        raise TypeError("'" + type(limit).__name__ + "' object cannot be interpreted as an integer")
    if limit < 1:
        raise ValueError("recursion limit must be greater or equal than 1")
    _state["limit"] = limit


def getswitchinterval() -> float:
    return _state["switch"]


def setswitchinterval(interval: Any) -> None:
    if interval <= 0:
        raise ValueError("switch interval must be strictly positive")
    _state["switch"] = float(interval)


def get_int_max_str_digits() -> int:
    return _state["digits"]


def set_int_max_str_digits(maxdigits: Any) -> None:
    if maxdigits != 0 and maxdigits < 640:
        raise ValueError("maxdigits must be >= 640 or 0 for unlimited")
    _state["digits"] = maxdigits


def getdefaultencoding() -> str:
    return "utf-8"


def getfilesystemencoding() -> str:
    return "utf-8"


def getfilesystemencodeerrors() -> str:
    return "surrogateescape"


def getrefcount(object: Any) -> int:
    return 2


def getallocatedblocks() -> int:
    return 0


def getunicodeinternedsize() -> int:
    return len(_interned) + 1


def is_finalizing() -> bool:
    return False


def _wide(s: Any) -> int:
    if s.isascii():
        return 40 + len(s) + 1
    top = max([ord(c) for c in s])
    if top < 256:
        return 56 + len(s) + 1
    if top < 65536:
        return 56 + (len(s) + 1) * 2
    return 56 + (len(s) + 1) * 4


def getsizeof(object: Any, default: Any = None) -> int:
    """What CPython on 64 bits says of the common types; an estimate of others."""
    o: Any = object
    if o is None:
        return 16
    if isinstance(o, int):
        return 24 + 4 * max(1, (int(o).bit_length() + 29) // 30)
    if isinstance(o, float):
        return 24
    if isinstance(o, str):
        return _wide(o)
    if isinstance(o, bytes):
        return 33 + len(o)
    if isinstance(o, bytearray):
        return 57 + len(o)
    if isinstance(o, tuple):
        return 48 + 8 * len(o)
    if isinstance(o, list):
        return 56 + 8 * len(o)
    if isinstance(o, dict):
        if not o:
            return 64
        slots = 8
        while slots * 2 // 3 < len(o):
            slots *= 2
        entry = 16
        for k in o:
            if type(k) is not str:
                entry = 24
        return 96 + slots * (1 if slots < 256 else 2) + entry * (slots * 2 // 3)
    if isinstance(o, (set, frozenset)):
        slots = 8
        while slots * 3 <= len(o) * 5:
            slots *= 2
        return 216 + (16 * slots if slots > 8 else 0)
    if hasattr(o, "__sizeof__"):
        return o.__sizeof__() + 16
    return 48


def displayhook(value: Any) -> None:
    if value is not None:
        print(repr(value))


__displayhook__ = displayhook


def _report(kind: Any, value: Any, traceback: Any) -> None:
    text = str(value)
    print("Unhandled exception: " + kind.__name__ + (": " + text if text else ""), file=sys.stderr)


excepthook: Any = _report
__excepthook__: Any = excepthook


def _pxx_uncaught() -> None:
    """What the main body did not catch (PyWrapSystemExit)."""
    kind, value, tb = sys.exc_info()
    if isinstance(value, SystemExit):
        return
    hook: Any = excepthook
    try:
        hook(kind, value, tb)
    except SystemExit:
        raise
    except BaseException as e:
        print("Error in sys.excepthook:", file=sys.stderr)
        _report(type(e), e, None)
        print("\nOriginal exception was:", file=sys.stderr)
        _report(kind, value, tb)


def _no_trace(what: str, function: Any) -> None:
    if function is not None:
        raise NotImplementedError("sys." + what + " needs an interpreter")


def settrace(function: Any) -> None:
    _no_trace("settrace", function)


def setprofile(function: Any) -> None:
    _no_trace("setprofile", function)


def gettrace() -> Any:
    return None


def getprofile() -> Any:
    return None


def addaudithook(hook: Any) -> None:
    audit("sys.addaudithook")
    _state["hooks"].append(hook)


def audit(event: str, *args) -> None:
    for h in list(_state["hooks"]):
        h(event, args)


def exception() -> Any:
    return sys.exc_info()[1]
