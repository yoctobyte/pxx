# SPDX-License-Identifier: 0BSD
# Memoryviews in another format than bytes: `memoryview(b).cast("H")`, and of an
# array.array. PySubViews imports this where a module has use for it; views of
# plain bytes are the runtime's own.
import struct
from typing import Any

import _pxxviewhook

_SIZES: Any = {"B": 1, "b": 1, "c": 1, "h": 2, "H": 2, "i": 4, "I": 4, "l": 8, "L": 8, "q": 8, "Q": 8, "n": 8, "N": 8,
               "f": 4, "d": 8, "?": 1, "e": 2}
if struct.calcsize("P") == 4:
    for _c in "lLnN":
        _SIZES[_c] = 4


class memoryview_:
    ndim = 1
    contiguous = True
    c_contiguous = True
    f_contiguous = True
    suboffsets = ()

    def __init__(self, base: Any, fmt: str, obj: Any):
        self._base: Any = base
        self.format: str = fmt
        self.itemsize: int = _SIZES[fmt]
        self._n: int = len(base) // self.itemsize
        self.obj: Any = obj

    @property
    def nbytes(self) -> int:
        return self._n * self.itemsize

    @property
    def readonly(self) -> bool:
        return self._base.readonly

    @property
    def shape(self) -> tuple:
        return (self._n,)

    @property
    def strides(self) -> tuple:
        return (self.itemsize,)

    def _live(self) -> None:
        if self._base is None:
            raise ValueError("operation forbidden on released memoryview object")

    def __len__(self) -> int:
        self._live()
        return self._n

    def _at(self, i: int) -> int:
        self._live()
        if i < 0:
            i += self._n
        if i < 0 or i >= self._n:
            raise IndexError("index out of bounds on dimension 1")
        return i * self.itemsize

    def __getitem__(self, k: Any) -> Any:
        if isinstance(k, slice):
            self._live()
            lo, hi, step = k.indices(self._n)
            z = self.itemsize
            if step == 1:
                return memoryview_(self._base[lo * z:max(lo, hi) * z], self.format, self.obj)
            some = bytearray()
            for i in range(lo, hi, step):
                some += self._base[i * z:i * z + z].tobytes()
            return memoryview_(memoryview(some), self.format, self.obj)
        return struct.unpack_from(self.format, self._base, self._at(k))[0]

    def __setitem__(self, k: Any, v: Any) -> None:
        if self._base.readonly:
            raise TypeError("cannot modify read-only memory")
        z = self.itemsize
        if isinstance(k, slice):
            lo, hi, step = k.indices(self._n)
            at = range(lo, hi, step)
            if not isinstance(v, memoryview_):
                v = memoryview(v)
            if v.format != self.format or len(v) != len(at):
                raise ValueError("memoryview assignment: lvalue and rvalue have different structures")
            raw: Any = v.tobytes()
            n = 0
            for i in at:
                self._base[i * z:i * z + z] = raw[n:n + z]
                n += z
            return
        p = self._at(k)
        try:
            raw = struct.pack(self.format, v)
        except struct.error:
            if isinstance(v, (int, float)):
                raise ValueError("memoryview: invalid value for format '" + self.format + "'")
            raise TypeError("memoryview: invalid type for format '" + self.format + "'")
        self._base[p:p + z] = raw

    def tobytes(self) -> bytes:
        self._live()
        return self._base.tobytes()

    def tolist(self) -> list:
        self._live()
        return list(struct.unpack("%d%s" % (self._n, self.format), self._base.tobytes()))

    def __iter__(self) -> Any:
        return iter(self.tolist())

    def __contains__(self, v: Any) -> bool:
        return v in self.tolist()

    def __bytes__(self) -> bytes:
        return self.tobytes()

    def __eq__(self, other: Any) -> bool:
        if isinstance(other, memoryview_):
            return self.tolist() == other.tolist()
        try:
            return self.tolist() == memoryview(other).tolist()
        except TypeError:
            return False

    def __hash__(self) -> int:
        if not self.readonly:
            raise ValueError("cannot hash writable memoryview object")
        return hash(self.tobytes())

    def hex(self, *sep: Any) -> str:
        return self.tobytes().hex(*sep)

    def toreadonly(self) -> Any:
        self._live()
        return memoryview_(self._base.toreadonly(), self.format, self.obj)

    def release(self) -> None:
        self._base = None

    def __enter__(self) -> Any:
        self._live()
        return self

    def __exit__(self, *exc: Any) -> None:
        self.release()

    def cast(self, format: str, shape: Any = None) -> Any:
        self._live()
        if self.format not in ("B", "b", "c") and format not in ("B", "b", "c", "@B"):
            raise TypeError("memoryview: cannot cast between two non-byte formats")
        return _make(self._base, format)

    def __repr__(self) -> str:
        return "<memory at 0x%x>" % id(self)


def _make(v: Any, fmt: str) -> Any:
    if not fmt:
        if not hasattr(v, "pxx_storage"):
            return None
        kind: str = v.typecode
        base: Any = v.pxx_storage()
        return base if kind == "B" else memoryview_(base, kind, v)
    if fmt.startswith("@"):
        fmt = fmt[1:]
    if fmt not in _SIZES:
        raise ValueError("memoryview: destination format must be a native single character format prefixed with an "
                         "optional '@'")
    if fmt == "B":
        return memoryview(v)
    if len(v) % _SIZES[fmt]:
        raise TypeError("memoryview: length is not a multiple of itemsize")
    return memoryview_(v, fmt, v.obj)


_pxxviewhook.vw_hook(_make)
