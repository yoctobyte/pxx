# SPDX-License-Identifier: 0BSD
"""pickle: protocols 0 to 5, written and read.

An instance is found again by its class's name, so the reading program has to
have a class of that name, as with CPython. A function is written by name and
cannot be read back: names of functions are not kept at run time."""
from typing import Any
import io
import struct
import collections
import copyreg
import _pxxpickle

__all__ = ["PickleError", "PicklingError", "UnpicklingError", "Pickler", "Unpickler",
           "dump", "dumps", "load", "loads", "HIGHEST_PROTOCOL", "DEFAULT_PROTOCOL"]

HIGHEST_PROTOCOL = 5
DEFAULT_PROTOCOL = 5
format_version = "5.0"
compatible_formats = ["1.0", "1.1", "1.2", "1.3", "2.0", "3.0", "4.0", "5.0"]

_FRAME = 64 * 1024
_BATCH = 1000


class PickleError(Exception):
    pass


class PicklingError(PickleError):
    pass


class UnpicklingError(PickleError):
    pass


# Python 2's names for what protocols 0 to 2 are read by
_OLD_MODULE = {"builtins": "__builtin__", "copyreg": "copy_reg"}
_OLD_NAME = {"int": "long", "str": "unicode", "chr": "unichr", "range": "xrange"}
_BUILTINS = {"int": int, "float": float, "str": str, "bytes": bytes, "bytearray": bytearray, "bool": bool,
             "list": list, "dict": dict, "set": set, "frozenset": frozenset, "tuple": tuple,
             "complex": complex, "object": object}
_ERRORS = {"BaseException": BaseException, "Exception": Exception, "ArithmeticError": ArithmeticError,
           "AssertionError": AssertionError, "AttributeError": AttributeError, "EOFError": EOFError,
           "ImportError": ImportError, "IndexError": IndexError, "KeyError": KeyError,
           "KeyboardInterrupt": KeyboardInterrupt, "LookupError": LookupError, "MemoryError": MemoryError,
           "NameError": NameError, "NotImplementedError": NotImplementedError, "OSError": OSError,
           "OverflowError": OverflowError, "RecursionError": RecursionError, "RuntimeError": RuntimeError,
           "StopIteration": StopIteration, "SyntaxError": SyntaxError, "SystemError": SystemError,
           "SystemExit": SystemExit, "TimeoutError": TimeoutError, "TypeError": TypeError,
           "UnicodeDecodeError": UnicodeDecodeError, "UnicodeEncodeError": UnicodeEncodeError,
           "ValueError": ValueError, "ZeroDivisionError": ZeroDivisionError,
           "FileNotFoundError": FileNotFoundError, "FileExistsError": FileExistsError,
           "PermissionError": PermissionError, "ConnectionError": ConnectionError}
_SCALARS = ("int", "float", "str", "bytes", "bytearray", "bool", "list", "dict", "set", "frozenset",
            "tuple", "NoneType", "complex")


# where the classes of the library's own modules live
_HOME = {"date": "datetime", "datetime": "datetime", "time": "datetime", "timedelta": "datetime",
         "timezone": "datetime", "Decimal": "decimal", "Fraction": "fractions", "PurePath": "pathlib",
         "PurePosixPath": "pathlib", "PosixPath": "pathlib", "Path": "pathlib"}


def _make_deque(items: Any = (), maxlen: Any = None) -> Any:
    return collections.deque(items, maxlen)


def _make_defaultdict(factory: Any = None) -> Any:
    return collections.defaultdict(factory)


def _make_counter(d: Any = None) -> Any:
    return collections.Counter({} if d is None else d)


def _make_ordered(items: Any = ()) -> Any:
    out = collections.OrderedDict()
    out.update(items)
    return out


def _make_range(a: Any, b: Any, step: Any = 1) -> Any:
    return range(a, b, step)


def _make_slice(a: Any, b: Any = None, step: Any = None) -> Any:
    return slice(a, b, step)


def _make_type(x: Any) -> Any:
    return type(x)


_MAKERS: Any = {"collections.deque": _make_deque, "collections.defaultdict": _make_defaultdict,
                "collections.Counter": _make_counter, "collections.OrderedDict": _make_ordered,
                "builtins.range": _make_range, "builtins.slice": _make_slice, "builtins.type": _make_type}


def encode_long(x: Any) -> bytes:
    if x == 0:
        return b""
    n = (x.bit_length() >> 3) + 1
    data = x.to_bytes(n, "little", signed=True)
    if x < 0 and n > 1 and data[-1] == 255 and data[-2] & 128:
        data = data[:-1]
    return data


def decode_long(data: Any) -> Any:
    return int.from_bytes(data, "little", signed=True)


class _Global:
    """a name that is written as a reference to a module's member"""

    def __init__(self, module: Any, name: Any):
        self.module = module
        self.name = name


_newobj = _Global("copyreg", "__newobj__")
_reconstructor = _Global("copyreg", "_reconstructor")
_encode = _Global("_codecs", "encode")
_object = _Global("builtins", "object")
_globals: Any = {}
# The functions this process has pickled, by name: a compiled program keeps no
# table of its functions, so these (and a forked child's copy of them) are the
# ones a pickle can name.
_functions: Any = {}
_news: Any = [0]          # how often that changed: a process forked before knows less


def _named(module: Any, name: Any) -> Any:
    key = module + "." + name
    if key not in _globals:
        _globals[key] = _Global(module, name)
    return _globals[key]


class Pickler:
    def __init__(self, file: Any, protocol: Any = None, *, fix_imports: Any = True, buffer_callback: Any = None):
        if protocol is None:
            protocol = DEFAULT_PROTOCOL
        if protocol < 0:
            protocol = HIGHEST_PROTOCOL
        elif protocol > HIGHEST_PROTOCOL:
            raise ValueError("pickle protocol must be <= %d" % HIGHEST_PROTOCOL)
        if file is not None and not hasattr(file, "write"):
            raise TypeError("file must have a 'write' attribute")
        self._file: Any = file
        self.proto = int(protocol)
        self.bin = self.proto >= 1
        self.fast = 0
        self.dispatch_table: Any = None
        self._memo: Any = {}
        self._keep: Any = []
        self._names: Any = {}
        self._modules: Any = {}
        self._frame: Any = bytearray()
        self._size = 0
        self._framing = False
        self._done: Any = bytearray()

    def clear_memo(self) -> None:
        self._memo.clear()
        self._keep.clear()
        self._names.clear()
        self._modules.clear()

    def persistent_id(self, obj: Any) -> Any:
        return None

    def reducer_override(self, obj: Any) -> Any:
        return NotImplemented

    # output: whole opcodes, gathered in frames from protocol 4 on

    def _put(self, data: Any) -> None:
        self._frame += data

    def _commit(self, force: bool) -> None:
        n = len(self._frame)
        if self._framing and (force or n >= _FRAME):
            if n >= 4:
                self._done += b"\x95" + struct.pack("<Q", n)
            self._done += self._frame
            self._frame = bytearray()

    def _large(self, head: Any, data: Any) -> None:
        """a long str or bytes is written past the frames"""
        if self._framing:
            self._commit(True)
            self._done += head
            self._done += data
        else:
            self._put(head)
            self._put(data)

    def dump(self, obj: Any) -> None:
        self._file.write(self._dumps(obj))

    def _dumps(self, obj: Any) -> bytes:
        if self.proto >= 2:
            self._done += b"\x80" + bytes([self.proto])
        self._framing = self.proto >= 4
        self._save(obj)
        self._put(b".")
        if self._framing:
            self._commit(True)
        else:
            self._done += self._frame
            self._frame = bytearray()
        self._framing = False
        out = bytes(self._done)
        self._done = bytearray()
        return out

    def _memoize(self, obj: Any) -> None:
        if self.fast:
            return
        i = len(self._memo)
        self._memo[id(obj)] = i
        self._keep.append(obj)
        if self.proto >= 4:
            self._put(b"\x94")
        elif not self.bin:
            self._put(b"p%d\n" % i)
        elif i < 256:
            self._put(b"q" + bytes([i]))
        else:
            self._put(b"r" + struct.pack("<I", i))

    def _get(self, i: int) -> None:
        if not self.bin:
            self._put(b"g%d\n" % i)
        elif i < 256:
            self._put(b"h" + bytes([i]))
        else:
            self._put(b"j" + struct.pack("<I", i))

    def _save(self, obj: Any) -> None:
        if self._framing:
            self._commit(False)
        pid = self.persistent_id(obj)
        if pid is not None:
            if self.bin:
                self._save_plain(pid)
                self._put(b"Q")
            else:
                self._put(b"P" + str(pid).encode("ascii") + b"\n")
            return
        self._save_plain(obj)

    def _save_plain(self, obj: Any) -> None:
        if obj is None:
            self._put(b"N")
            return
        kind = type(obj).__name__
        if kind == "bool" and isinstance(obj, bool):
            if self.proto >= 2:
                self._put(b"\x88" if obj else b"\x89")
            else:
                self._put(b"I01\n" if obj else b"I00\n")
            return
        if kind == "int" and isinstance(obj, int):
            self._save_int(obj)
            return
        if kind == "float" and isinstance(obj, float):
            if self.bin:
                self._put(b"G" + struct.pack(">d", obj))
            else:
                self._put(b"F" + repr(obj).encode("ascii") + b"\n")
            return
        at = self._memo.get(id(obj))
        if at is not None:
            self._get(at)
            return
        if kind == "str" and isinstance(obj, str):
            self._save_str(obj)
        elif kind == "bytes" and isinstance(obj, bytes):
            self._save_bytes(obj)
        elif kind == "bytearray" and isinstance(obj, bytearray):
            self._save_bytearray(obj)
        elif kind == "tuple" and isinstance(obj, tuple):
            self._save_tuple(obj)
        elif kind == "list" and isinstance(obj, list):
            self._save_list(obj)
        elif kind == "dict" and isinstance(obj, dict):
            self._save_dict(obj)
        elif kind == "set" and isinstance(obj, set):
            self._save_set(obj)
        elif kind == "frozenset" and isinstance(obj, frozenset):
            self._save_frozenset(obj)
        else:
            self._save_other(obj, kind)

    def _save_int(self, obj: Any) -> None:
        if self.bin:
            if -2147483648 <= obj <= 2147483647:
                if 0 <= obj <= 255:
                    self._put(b"K" + bytes([obj]))
                elif 0 <= obj <= 65535:
                    self._put(b"M" + struct.pack("<H", obj))
                else:
                    self._put(b"J" + struct.pack("<i", obj))
                return
            if self.proto >= 2:
                data = encode_long(obj)
                if len(data) < 256:
                    self._put(b"\x8a" + bytes([len(data)]) + data)
                else:
                    self._put(b"\x8b" + struct.pack("<i", len(data)) + data)
                return
        elif -2147483648 <= obj <= 2147483647:
            self._put(b"I%d\n" % obj)
            return
        self._put(b"L" + str(obj).encode("ascii") + b"L\n")

    def _save_str(self, obj: Any) -> None:
        if self.bin:
            data = obj.encode("utf-8", "surrogatepass")
            n = len(data)
            if n < 256 and self.proto >= 4:
                self._put(b"\x8c" + bytes([n]) + data)
            elif n > 0xffffffff and self.proto >= 4:
                self._large(b"\x8d" + struct.pack("<Q", n), data)
            elif n >= _FRAME:
                self._large(b"X" + struct.pack("<I", n), data)
            else:
                self._put(b"X" + struct.pack("<I", n) + data)
        else:
            text = obj.replace("\\", "\\u005c").replace("\0", "\\u0000").replace("\n", "\\u000a")
            text = text.replace("\r", "\\u000d").replace("\x1a", "\\u001a")
            self._put(b"V" + text.encode("raw-unicode-escape") + b"\n")
        self._memoize(obj)

    def _save_bytes(self, obj: Any) -> None:
        if self.proto < 3:
            if not obj:
                self._save_call(_named("builtins", "bytes"), (), obj)
            else:
                self._save_call(_encode, (obj.decode("latin1"), "latin1"), obj)
            return
        n = len(obj)
        if n < 256:
            self._put(b"C" + bytes([n]) + obj)
        elif n > 0xffffffff and self.proto >= 4:
            self._large(b"\x8e" + struct.pack("<Q", n), obj)
        elif n >= _FRAME:
            self._large(b"B" + struct.pack("<I", n), obj)
        else:
            self._put(b"B" + struct.pack("<I", n) + obj)
        self._memoize(obj)

    def _save_bytearray(self, obj: Any) -> None:
        if self.proto < 5:
            if not obj:
                self._save_call(_named("builtins", "bytearray"), (), obj)
            else:
                self._save_call(_named("builtins", "bytearray"), (bytes(obj),), obj)
            return
        head = b"\x96" + struct.pack("<Q", len(obj))
        if len(obj) >= _FRAME:
            self._large(head, bytes(obj))
        else:
            self._put(head + bytes(obj))
        self._memoize(obj)

    def _save_tuple(self, obj: Any) -> None:
        n = len(obj)
        if n == 0:
            self._put(b")" if self.bin else b"(t")
            return
        small = n <= 3 and self.proto >= 2
        if not small:
            self._put(b"(")
        for x in obj:
            self._save(x)
        at = self._memo.get(id(obj))
        if at is not None:
            # it holds itself: its parts wrote it already
            if small:
                self._put(b"0" * n)
            elif self.bin:
                self._put(b"1")
            else:
                self._put(b"0" * (n + 1))
            self._get(at)
            return
        self._put(bytes([0x84 + n]) if small else b"t")
        self._memoize(obj)

    def _save_list(self, obj: Any) -> None:
        self._put(b"]" if self.bin else b"(l")
        self._memoize(obj)
        self._appends(obj)

    def _appends(self, items: Any) -> None:
        if not self.bin:
            for x in items:
                self._save(x)
                self._put(b"a")
            return
        items = list(items)
        n = len(items)
        at = 0
        while at < n:
            end = min(at + _BATCH, n)
            if n == 1 or (end - at == 1 and self._single):
                self._save(items[at])
                self._put(b"a")
            else:
                self._put(b"(")
                for i in range(at, end):
                    self._save(items[i])
                self._put(b"e")
            at = end

    # a last batch of one: written alone, except in a list or dict of its own type
    _single = False

    def _save_dict(self, obj: Any) -> None:
        self._put(b"}" if self.bin else b"(d")
        self._memoize(obj)
        self._setitems(obj.items())

    def _setitems(self, items: Any) -> None:
        if not self.bin:
            for k, v in items:
                self._save(k)
                self._save(v)
                self._put(b"s")
            return
        items = list(items)
        n = len(items)
        at = 0
        while at < n:
            end = min(at + _BATCH, n)
            if n == 1 or (end - at == 1 and self._single):
                self._save(items[at][0])
                self._save(items[at][1])
                self._put(b"s")
            else:
                self._put(b"(")
                for i in range(at, end):
                    self._save(items[i][0])
                    self._save(items[i][1])
                self._put(b"u")
            at = end

    def _save_set(self, obj: Any) -> None:
        if self.proto < 4:
            self._save_call(_named("builtins", "set"), (list(obj),), obj)
            return
        self._put(b"\x8f")
        self._memoize(obj)
        items = list(obj)
        n = len(items)
        at = 0
        while at < n:
            end = min(at + _BATCH, n)
            self._put(b"(")
            for i in range(at, end):
                self._save(items[i])
            self._put(b"\x90")
            at = end

    def _save_frozenset(self, obj: Any) -> None:
        if self.proto < 4:
            self._save_call(_named("builtins", "frozenset"), (list(obj),), obj)
            return
        self._put(b"(")
        for x in obj:
            self._save(x)
        at = self._memo.get(id(obj))
        if at is not None:
            self._put(b"1")
            self._get(at)
            return
        self._put(b"\x91")
        self._memoize(obj)

    def _text(self, s: Any) -> None:
        """a name, the same string each time it is written"""
        if s not in self._names:
            self._names[s] = s
        self._save_plain(self._names[s])

    def _save_global(self, g: Any) -> None:
        at = self._memo.get(id(g))
        if at is not None:
            self._get(at)
            return
        module = g.module
        if self.proto >= 4:
            # equal strings, but not one string: `datetime.datetime`
            if module not in self._modules:
                self._modules[module] = "".join(list(module))
            self._save_plain(self._modules[module])
            self._text(g.name)
            self._put(b"\x93")
        else:
            name = g.name
            if self.proto < 3:
                if module == "builtins":
                    if name in _ERRORS:
                        module = "exceptions"
                    name = _OLD_NAME.get(name, name)
                module = _OLD_MODULE.get(module, module)
            self._put(b"c" + module.encode("utf-8") + b"\n" + name.encode("utf-8") + b"\n")
        self._memoize(g)

    def _save_call(self, f: Any, args: Any, obj: Any) -> None:
        self._save_func(f)
        self._save(args)
        self._put(b"R")
        if obj is not None:
            self._memoize(obj)

    def _save_func(self, f: Any) -> None:
        if isinstance(f, _Global):
            self._save_global(f)
        else:
            self._save(f)

    def _save_state(self, obj: Any, state: Any) -> None:
        if state is not None:
            if type(state).__name__ == "dict":
                # attribute names are one string each
                named: Any = {}
                for k in state:
                    if k not in self._names:
                        self._names[k] = k
                    named[self._names[k]] = state[k]
                self._save(named)
            else:
                self._save(state)
            self._put(b"b")

    def _class(self, cls: Any) -> Any:
        name = cls.__qualname__
        if name in _BUILTINS or name in _ERRORS:
            return _named("builtins", name)
        return _named(_HOME.get(name, cls.__module__), name)

    def _save_other(self, obj: Any, kind: str) -> None:
        r = self.reducer_override(obj)
        if r is not NotImplemented:
            self._save_reduce(obj, r)
            return
        table: Any = self.dispatch_table if self.dispatch_table is not None else copyreg.dispatch_table
        if table and type(obj) in table:
            f: Any = table[type(obj)]
            self._save_reduce(obj, f(obj))
            return
        if obj is Ellipsis or obj is NotImplemented:
            self._save_global(_named("builtins", "Ellipsis" if obj is Ellipsis else "NotImplemented"))
            return
        if obj is type(None):
            self._save_call(_named("builtins", "type"), (None,), obj)
            return
        if isinstance(obj, type):
            self._save_global(self._class(obj))
            return
        if isinstance(obj, complex):
            self._save_call(_named("builtins", "complex"), (obj.real, obj.imag), obj)
            return
        if kind in ("builtin_function_or_method", "function"):
            name = getattr(obj, "__name__", "<lambda>")
            if "<" in name:
                raise PicklingError("Can't pickle " + repr(obj) + ": it's not found as __main__." + name)
            if kind == "function" and (name not in _functions or _functions[name] != obj):
                _functions[name] = obj
                _news[0] += 1
            self._save_global(_named("builtins" if kind != "function" else "__main__", name))
            return
        if kind == "method" and getattr(obj, "__self__", None) is not None:
            self._save_call(_named("builtins", "getattr"), (obj.__self__, obj.__name__), obj)
            return
        if kind in ("generator", "module", "method", "TextIOWrapper", "BufferedReader", "BufferedWriter"):
            raise TypeError("cannot pickle '%s' object" % kind)
        if hasattr(obj, "__reduce_ex__") and _own(obj, "__reduce_ex__"):
            self._save_reduce(obj, obj.__reduce_ex__(self.proto))
            return
        if _own(obj, "__reduce__"):
            self._save_reduce(obj, obj.__reduce__())
            return
        r = _library_reduce(obj, kind)
        if r is not None:
            self._save_reduce(obj, r)
            return
        if isinstance(obj, BaseException):
            state = {}
            for k, v in vars(obj).items():
                state[k] = v
            self._save_global(self._class(type(obj)))
            self._save(obj.args)
            self._put(b"R")
            self._memoize(obj)
            self._save_state(obj, state if state else None)
            return
        if hasattr(obj, "_member_map_") or hasattr(obj, "_value_") and hasattr(obj, "_name_"):
            self._save_call(self._class(type(obj)), (obj.value,), obj)
            return
        self._save_object(obj)

    def _save_object(self, obj: Any) -> None:
        args: Any = ()
        if _own(obj, "__getnewargs__"):
            args = obj.__getnewargs__()
        elif hasattr(obj, "_fields") and isinstance(obj, tuple):
            args = tuple(obj)
        slots = _slots(obj)
        if _own(obj, "__getstate__"):
            state = obj.__getstate__()
        elif slots is not None:
            if self.proto < 2:
                raise TypeError("a class that defines __slots__ without defining __getstate__ "
                                "cannot be pickled")
            state = (None, slots)
        else:
            state = dict(vars(obj)) if not (isinstance(obj, tuple) and hasattr(obj, "_fields")) else {}
            if not state:
                state = None
        cls = self._class(type(obj))
        if self.proto >= 2:
            self._save_global(cls)
            self._save(args)
            self._put(b"\x81")
        else:
            base = _object
            value: Any = None
            if isinstance(obj, tuple):
                base = _named("builtins", "tuple")
                value = tuple(obj)
            elif isinstance(obj, dict):
                base = _named("builtins", "dict")
                value = dict(obj)
            elif isinstance(obj, list):
                base = _named("builtins", "list")
                value = list(obj)
            self._save_global(_reconstructor)
            if not (self.proto >= 2):
                self._put(b"(")
            self._save_global(cls)
            self._save_global(base)
            self._save(value)
            self._put(b"t")
            self._memoize([obj])
            self._put(b"R")
        self._memoize(obj)
        if self.proto >= 2:
            self._single = True
            if isinstance(obj, dict):
                self._setitems(dict(obj).items())
            elif isinstance(obj, list):
                self._appends(list(obj))
            self._single = False
        self._save_state(obj, state)

    def _save_reduce(self, obj: Any, r: Any) -> None:
        if isinstance(r, str):
            self._save_global(_named("__main__", r))
            return
        if not isinstance(r, tuple):
            raise PicklingError("__reduce__ must return a string or tuple, not " + type(r).__name__)
        n = len(r)
        if n < 2 or n > 6:
            raise PicklingError("tuple returned by __reduce__ must contain 2 through 6 elements")
        if not isinstance(r[1], tuple):
            raise PicklingError("second item of the tuple returned by __reduce__ must be a tuple, not "
                                + type(r[1]).__name__)
        self._save_func(r[0])
        self._save(r[1])
        self._put(b"R")
        self._memoize(obj)
        if n > 3 and r[3] is not None:
            self._appends(r[3])
        if n > 4 and r[4] is not None:
            self._setitems(r[4])
        if n > 2:
            self._save_state(obj, r[2])


def _own(obj: Any, name: str) -> bool:
    """does the program's class define it, and not only object"""
    return _pxxpickle.pk_defines(obj, name)


def _slots(obj: Any) -> Any:
    cls: Any = type(obj)
    if not hasattr(cls, "__slots__"):
        return None
    names: Any = cls.__slots__
    if isinstance(names, str):
        names = (names,)
    out: Any = {}
    for k in names:
        if k not in ("__dict__", "__weakref__") and hasattr(obj, k):
            out[k] = getattr(obj, k)
    return out


def _clock(o: Any) -> bytes:
    us = o.microsecond
    return bytes([o.hour, o.minute, o.second, us >> 16, (us >> 8) & 255, us & 255])


def _library_reduce(obj: Any, kind: str) -> Any:
    if kind == "OrderedDict":
        return (_named("collections", kind), (), None, None, iter(list(obj.items())))
    if kind == "defaultdict":
        f = obj.default_factory
        return (_named("collections", kind), (f,) if f is not None else (), None, None, iter(list(obj.items())))
    if kind == "Counter":
        return (_named("collections", kind), (dict(obj),))
    if kind == "deque":
        return (_named("collections", kind), ((), obj.maxlen) if obj.maxlen is not None else (), None, iter(list(obj)))
    if kind == "range" or kind == "slice":
        return (_named("builtins", kind), (obj.start, obj.stop, obj.step))
    if kind not in _HOME:
        return None
    at = _named(_HOME[kind], kind)
    if kind == "timedelta":
        return (at, (obj.days, obj.seconds, obj.microseconds))
    if kind == "timezone":
        return (at, (obj.utcoffset(None),) if obj.tzname(None)[:3] == "UTC" else (obj.utcoffset(None), obj.tzname(None)))
    if kind == "date":
        return (at, (bytes([obj.year >> 8, obj.year & 255, obj.month, obj.day]),))
    if kind == "datetime" or kind == "time":
        data = _clock(obj)
        if kind == "datetime":
            data = bytes([obj.year >> 8, obj.year & 255, obj.month, obj.day]) + data
        return (at, (data,) if obj.tzinfo is None else (data, obj.tzinfo))
    if kind == "Fraction":
        return (at, (obj.numerator, obj.denominator))
    if kind in ("Path", "PurePath"):
        at = _named("pathlib", "PosixPath" if kind == "Path" else "PurePosixPath")
    return (at, (str(obj),))


def _from_library(cls: Any, name: str, args: Any) -> Any:
    """datetime's objects are written as their bytes"""
    d = args[0]
    if isinstance(d, str):
        d = d.encode("latin1")
    n = len(d)
    at = 0
    parts: Any = []
    if name != "time":
        parts = [d[0] * 256 + d[1], d[2] & 127, d[3]]
        at = 4
    if name != "date":
        parts += [d[at] & 127, d[at + 1], d[at + 2], (d[at + 3] << 16) + (d[at + 4] << 8) + d[at + 5]]
    if len(args) > 1:
        parts.append(args[1])
    return cls(*parts)


class _Mark:
    pass


_mark = _Mark()


class Unpickler:
    def __init__(self, file: Any, *, fix_imports: Any = True, encoding: Any = "ASCII", errors: Any = "strict",
                 buffers: Any = None):
        self._file: Any = file
        self._data: Any = b""
        self._at = 0
        self._encoding: Any = encoding
        self._errors: Any = errors
        self._memo: Any = {}
        self._stack: Any = []

    def persistent_load(self, pid: Any) -> Any:
        raise UnpicklingError("A load persistent id instruction was encountered, but no persistent_load "
                              "function was specified.")

    def find_class(self, module: Any, name: Any) -> Any:
        if module in ("builtins", "__builtin__", "exceptions"):
            for k in _OLD_NAME:
                if _OLD_NAME[k] == name:
                    name = k
            if name in _BUILTINS:
                return _BUILTINS[name]
            if name in _ERRORS:
                return _ERRORS[name]
            if name == "Ellipsis":
                return Ellipsis
            if name == "NotImplemented":
                return NotImplemented
            module = "builtins"
        elif module in ("copyreg", "copy_reg", "_codecs"):
            if name in ("__newobj__", "__newobj_ex__", "_reconstructor", "encode"):
                return _named("", name)
        if module + "." + name in _MAKERS:
            return _MAKERS[module + "." + name]
        if module == "builtins" and name == "getattr":
            return _named("", name)
        if module == "__main__" and name in _functions:
            return _functions[name]
        cls = _pxxpickle.pk_class(name)
        if cls is None and name in ("PosixPath", "PurePosixPath"):
            cls = _pxxpickle.pk_class(name.replace("Posix", ""))
        if cls is None:
            if module not in ("__main__", "builtins", "__builtin__"):
                raise ModuleNotFoundError("No module named '%s'" % module)
            raise AttributeError("module '%s' has no attribute '%s'" % (module, name))
        return cls

    # The file is read as the opcodes ask: what follows a pickle stays there.

    def _take(self, n: int) -> bytes:
        if self._file is None:
            data = self._data[self._at:self._at + n]
            self._at += n
        else:
            data = self._file.read(n)
        if len(data) < n:
            raise UnpicklingError("pickle data was truncated")
        return data

    def _opcode(self) -> int:
        if self._file is None:
            if self._at >= len(self._data):
                raise EOFError("Ran out of input")
            self._at += 1
            return self._data[self._at - 1]
        data = self._file.read(1)
        if not data:
            raise EOFError("Ran out of input")
        return data[0]

    def _line(self) -> bytes:
        if self._file is None:
            end = self._data.find(b"\n", self._at)
            if end < 0:
                raise UnpicklingError("pickle data was truncated")
            data = self._data[self._at:end]
            self._at = end + 1
            return data
        data = self._file.readline()
        if not data.endswith(b"\n"):
            raise UnpicklingError("pickle data was truncated")
        return data[:-1]

    def _number(self, fmt: str, n: int) -> Any:
        return struct.unpack(fmt, self._take(n))[0]

    def _pop(self) -> Any:
        if not self._stack:
            raise UnpicklingError("unpickling stack underflow")
        return self._stack.pop()

    def _popmark(self) -> list:
        out = []
        while True:
            x = self._pop()
            if x is _mark:
                break
            out.append(x)
        out.reverse()
        return out

    def _decode(self, data: Any) -> Any:
        if self._encoding == "bytes":
            return data
        return data.decode(self._encoding, self._errors)

    def _recall(self, i: int) -> Any:
        if i not in self._memo:
            raise UnpicklingError("Memo value not found at index %d" % i)
        return self._memo[i]

    def load(self) -> Any:
        self._stack = []
        push = self._stack.append
        while True:
            op = self._opcode()
            if op == 0x8c:      # SHORT_BINUNICODE
                push(self._take(self._take(1)[0]).decode("utf-8", "surrogatepass"))
            elif op == 0x94:    # MEMOIZE
                self._memo[len(self._memo)] = self._stack[-1]
            elif op == 0x4b:    # BININT1
                push(self._take(1)[0])
            elif op == 0x68:    # BINGET
                push(self._recall(self._take(1)[0]))
            elif op == 0x28:    # MARK
                push(_mark)
            elif op == 0x71:    # BINPUT
                self._memo[self._take(1)[0]] = self._stack[-1]
            elif op == 0x4d:
                push(self._number("<H", 2))
            elif op == 0x4a:
                push(self._number("<i", 4))
            elif op == 0x47:
                push(self._number(">d", 8))
            elif op == 0x58:
                push(self._take(self._number("<I", 4)).decode("utf-8", "surrogatepass"))
            elif op == 0x65:    # APPENDS
                items = self._popmark()
                self._extend(self._stack[-1], items)
            elif op == 0x75:    # SETITEMS
                items = self._popmark()
                self._setitems(self._stack[-1], items)
            elif op == 0x61:    # APPEND
                x = self._pop()
                self._extend(self._stack[-1], [x])
            elif op == 0x73:    # SETITEM
                x = self._pop()
                k = self._pop()
                self._setitems(self._stack[-1], [k, x])
            elif op == 0x5d:
                push([])
            elif op == 0x7d:
                push({})
            elif op == 0x29:
                push(())
            elif op == 0x85:
                x = self._pop()
                push((x,))
            elif op == 0x86:
                y = self._pop()
                x = self._pop()
                push((x, y))
            elif op == 0x87:
                z = self._pop()
                y = self._pop()
                x = self._pop()
                push((x, y, z))
            elif op == 0x74:
                push(tuple(self._popmark()))
            elif op == 0x4e:
                push(None)
            elif op == 0x88:
                push(True)
            elif op == 0x89:
                push(False)
            elif op == 0x2e:    # STOP
                return self._pop()
            elif op == 0x95:    # FRAME: how far to read ahead
                self._take(8)
            elif op == 0x80:    # PROTO
                n = self._take(1)[0]
                if n > HIGHEST_PROTOCOL:
                    raise ValueError("unsupported pickle protocol: %d" % n)
            else:
                self._rarer(op)

    def _rarer(self, op: int) -> None:
        push = self._stack.append
        if op == 0x93:          # STACK_GLOBAL
            name = self._pop()
            module = self._pop()
            if type(name) is not str or type(module) is not str:
                raise UnpicklingError("STACK_GLOBAL requires str")
            push(self.find_class(module, name))
        elif op == 0x63:        # GLOBAL
            module = self._line().decode("utf-8")
            name = self._line().decode("utf-8")
            push(self.find_class(module, name))
        elif op == 0x81:        # NEWOBJ
            args = self._pop()
            cls = self._pop()
            push(_make(cls, args, {}))
        elif op == 0x92:        # NEWOBJ_EX
            kw = self._pop()
            args = self._pop()
            cls = self._pop()
            push(_make(cls, args, kw))
        elif op == 0x52:        # REDUCE
            args = self._pop()
            f = self._pop()
            push(_call(f, args))
        elif op == 0x62:        # BUILD
            state = self._pop()
            _build(self._stack[-1], state)
        elif op == 0x43:
            push(self._take(self._take(1)[0]))
        elif op == 0x42:
            push(self._take(self._number("<I", 4)))
        elif op == 0x8e:
            push(self._take(self._number("<Q", 8)))
        elif op == 0x8d:
            push(self._take(self._number("<Q", 8)).decode("utf-8", "surrogatepass"))
        elif op == 0x96:
            push(bytearray(self._take(self._number("<Q", 8))))
        elif op == 0x8a:
            push(decode_long(self._take(self._take(1)[0])))
        elif op == 0x8b:
            n = self._number("<i", 4)
            if n < 0:
                raise UnpicklingError("LONG pickle has negative byte count")
            push(decode_long(self._take(n)))
        elif op == 0x8f:
            push(set())
        elif op == 0x90:        # ADDITEMS
            items = self._popmark()
            top = self._stack[-1]
            for x in items:
                top.add(x)
        elif op == 0x91:
            push(frozenset(self._popmark()))
        elif op == 0x72:
            self._memo[self._number("<I", 4)] = self._stack[-1]
        elif op == 0x6a:
            push(self._recall(self._number("<I", 4)))
        elif op == 0x70:
            self._memo[int(self._line())] = self._stack[-1]
        elif op == 0x67:
            push(self._recall(int(self._line())))
        elif op == 0x49:        # INT
            line = self._line()
            push(line == b"01" if line in (b"00", b"01") else int(line))
        elif op == 0x4c:        # LONG
            line = self._line()
            push(int(line[:-1] if line.endswith(b"L") else line))
        elif op == 0x46:
            push(float(self._line()))
        elif op == 0x56:        # UNICODE
            push(self._line().decode("raw-unicode-escape"))
        elif op == 0x53:        # STRING
            line = self._line()
            if len(line) < 2 or line[:1] != line[-1:] or line[:1] not in (b"'", b'"'):
                raise UnpicklingError("the STRING opcode argument must be quoted")
            push(self._decode(line[1:-1].decode("unicode-escape").encode("latin1")))
        elif op == 0x54:
            push(self._decode(self._take(self._number("<i", 4))))
        elif op == 0x55:
            push(self._decode(self._take(self._take(1)[0])))
        elif op == 0x6c:
            push(self._popmark())
        elif op == 0x64:
            items = self._popmark()
            d: Any = {}
            self._setitems(d, items)
            push(d)
        elif op == 0x30:        # POP
            self._pop()
        elif op == 0x31:        # POP_MARK
            self._popmark()
        elif op == 0x32:
            push(self._stack[-1])
        elif op == 0x50:
            push(self.persistent_load(self._line().decode("ascii")))
        elif op == 0x51:
            pid = self._pop()
            push(self.persistent_load(pid))
        elif op == 0x69:        # INST
            module = self._line().decode("ascii")
            name = self._line().decode("ascii")
            args = tuple(self._popmark())
            push(_instance(self.find_class(module, name), args))
        elif op == 0x6f:        # OBJ
            parts = self._popmark()
            push(_instance(parts[0], tuple(parts[1:])))
        else:
            raise UnpicklingError("invalid load key, '%s'." % _shown(op))

    def _extend(self, target: Any, items: Any) -> None:
        if isinstance(target, list):
            target.extend(items)
            return
        for x in items:
            target.append(x)

    def _setitems(self, target: Any, items: Any) -> None:
        for i in range(0, len(items), 2):
            target[items[i]] = items[i + 1]


def _shown(op: int) -> str:
    if 32 <= op < 127 and op not in (39, 92):
        return chr(op)
    return "\\x%02x" % op


def _make(cls: Any, args: Any, kw: Any) -> Any:
    if isinstance(cls, _Global) or not isinstance(cls, type):
        raise UnpicklingError("NEWOBJ class argument must be a type, not " + type(cls).__name__)
    if args or kw:
        # an immutable value takes them in __new__, which is its __init__ here
        return cls(*args, **kw)
    if cls in (list, dict, set, tuple, str, bytes, int, float, object):
        return cls()
    return _pxxpickle.pk_new(cls)


def _instance(cls: Any, args: Any) -> Any:
    if args or not isinstance(cls, type) or hasattr(cls, "__getinitargs__"):
        return _call(cls, args)
    return _make(cls, (), {})


def _call(f: Any, args: Any) -> Any:
    if isinstance(f, _Global):
        if f.name == "encode":
            return args[0].encode(args[1])
        if f.name == "getattr":
            return getattr(args[0], args[1])
        if f.name == "_reconstructor":
            if args[1] is tuple:
                return args[0](*args[2])
            obj = _make(args[0], (), {})
            if isinstance(obj, dict):
                obj.update(args[2])
            elif isinstance(obj, list):
                obj.extend(args[2])
            return obj
        if f.name == "__newobj__":
            return _make(args[0], args[1:], {})
        return _make(args[0], args[1], args[2])
    if len(args) > 0 and isinstance(f, type):
        name = f.__name__
        if name in ("date", "datetime", "time") and (isinstance(args[0], bytes) or isinstance(args[0], str)):
            return _from_library(f, name, args)
    return f(*args)


def _build(obj: Any, state: Any) -> None:
    if _own(obj, "__setstate__"):
        obj.__setstate__(state)
        return
    slots: Any = None
    if isinstance(state, tuple) and len(state) == 2:
        state, slots = state
    if state:
        for k in state:
            _pxxpickle.pk_store(obj, k, state[k])
    if slots:
        for k in slots:
            setattr(obj, k, slots[k])


def dump(obj: Any, file: Any, protocol: Any = None, *, fix_imports: Any = True, buffer_callback: Any = None) -> None:
    Pickler(file, protocol).dump(obj)


def dumps(obj: Any, protocol: Any = None, *, fix_imports: Any = True, buffer_callback: Any = None) -> bytes:
    return Pickler(None, protocol)._dumps(obj)


def load(file: Any, *, fix_imports: Any = True, encoding: Any = "ASCII", errors: Any = "strict",
         buffers: Any = None) -> Any:
    return Unpickler(file, encoding=encoding, errors=errors).load()


def loads(data: Any, /, *, fix_imports: Any = True, encoding: Any = "ASCII", errors: Any = "strict",
          buffers: Any = None) -> Any:
    if isinstance(data, str):
        raise TypeError("a bytes-like object is required, not 'str'")
    u = Unpickler(None, encoding=encoding, errors=errors)
    u._data = bytes(data)
    return u.load()
