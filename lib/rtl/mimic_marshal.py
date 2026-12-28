# SPDX-License-Identifier: 0BSD
# marshal: the values of Python's basic types as bytes. No code objects.
import struct
from typing import Any

version = 4


def _dump(v: Any, out: Any, depth: int) -> None:
    if depth > 2000:
        raise ValueError("object too deeply nested to marshal")
    if v is None:
        out.append(b"N")
    elif v is True:
        out.append(b"T")
    elif v is False:
        out.append(b"F")
    elif v is Ellipsis:
        out.append(b".")
    elif isinstance(v, int):
        if -2147483648 <= v <= 2147483647:
            out.append(b"i" + struct.pack("<i", v))
            return
        digits: Any = []
        n: Any = abs(v)
        while n:
            digits.append(struct.pack("<H", n & 32767))
            n >>= 15
        out.append(b"l" + struct.pack("<i", -len(digits) if v < 0 else len(digits)) + b"".join(digits))
    elif isinstance(v, float):
        out.append(b"g" + struct.pack("<d", v))
    elif isinstance(v, complex):
        out.append(b"y" + struct.pack("<dd", v.real, v.imag))
    elif isinstance(v, str):
        b: Any = v.encode("utf-8", "surrogatepass")
        if len(b) == len(v):
            out.append(b"z" + bytes([len(b)]) if len(b) < 256 else b"a" + struct.pack("<i", len(b)))
        else:
            out.append(b"u" + struct.pack("<i", len(b)))
        out.append(b)
    elif isinstance(v, (bytes, bytearray)):
        out.append(b"s" + struct.pack("<i", len(v)) + bytes(v))
    elif isinstance(v, tuple):
        out.append(b")" + bytes([len(v)]) if len(v) < 256 else b"(" + struct.pack("<i", len(v)))
        for x in v:
            _dump(x, out, depth + 1)
    elif isinstance(v, list):
        out.append(b"[" + struct.pack("<i", len(v)))
        for x in v:
            _dump(x, out, depth + 1)
    elif isinstance(v, dict):
        out.append(b"{")
        for k in v:
            _dump(k, out, depth + 1)
            _dump(v[k], out, depth + 1)
        out.append(b"0")
    elif isinstance(v, frozenset):
        out.append(b">" + struct.pack("<i", len(v)))
        for x in v:
            _dump(x, out, depth + 1)
    elif isinstance(v, set):
        out.append(b"<" + struct.pack("<i", len(v)))
        for x in v:
            _dump(x, out, depth + 1)
    else:
        raise ValueError("unmarshallable object")


def dumps(value: Any, version: int = 4, *, allow_code: Any = True) -> bytes:
    out: Any = []
    _dump(value, out, 0)
    return b"".join(out)


def dump(value: Any, file: Any, version: int = 4, *, allow_code: Any = True) -> Any:
    return file.write(dumps(value, version))


_END: Any = object()


class _Reader:
    def __init__(self, data: Any):
        self.data: Any = data
        self.pos: int = 0
        self.refs: Any = []

    def take(self, n: int) -> Any:
        p = self.pos
        if n < 0 or p + n > len(self.data):
            raise EOFError("marshal data too short")
        self.pos = p + n
        return self.data[p:p + n]

    def size(self) -> int:
        n: Any = struct.unpack("<i", self.take(4))[0]
        return n

    def value(self) -> Any:
        if self.pos >= len(self.data):
            raise EOFError("EOF read where object expected")
        c: Any = self.data[self.pos]
        self.pos += 1
        flag = c >= 128
        t = chr(c & 127)
        slot = -1
        if flag and t in "([{<>)":
            slot = len(self.refs)
            self.refs.append(None)
        r: Any = self.body(t, slot)
        if flag:
            if slot >= 0:
                self.refs[slot] = r
            else:
                self.refs.append(r)
        return r

    def items(self, n: int) -> Any:
        r: Any = []
        for i in range(n):
            x: Any = self.value()
            if x is _END:
                raise TypeError("NULL object in marshal data")
            r.append(x)
        return r

    def body(self, t: str, slot: int) -> Any:
        if t == "N":
            return None
        if t == "T":
            return True
        if t == "F":
            return False
        if t == ".":
            return Ellipsis
        if t == "0":
            return _END
        if t == "i":
            return self.size()
        if t == "l":
            n = self.size()
            v: Any = 0
            for i in range(abs(n)):
                d: Any = struct.unpack("<H", self.take(2))[0]
                v += d << (15 * i)
            return -v if n < 0 else v
        if t == "g":
            return struct.unpack("<d", self.take(8))[0]
        if t == "y":
            a: Any = struct.unpack("<dd", self.take(16))
            return complex(a[0], a[1])
        if t == "f":
            return float(self.take(self.take(1)[0]).decode("ascii"))
        if t == "s":
            return bytes(self.take(self.size()))
        if t in "zZ":
            return bytes(self.take(self.take(1)[0])).decode("latin-1")
        if t in "aA":
            return bytes(self.take(self.size())).decode("latin-1")
        if t in "ut":
            return bytes(self.take(self.size())).decode("utf-8", "surrogatepass")
        if t == "r":
            k = self.size()
            if k < 0 or k >= len(self.refs):
                raise ValueError("bad marshal data (invalid reference)")
            return self.refs[k]
        if t == ")":
            return tuple(self.items(self.take(1)[0]))
        if t == "(":
            return tuple(self.items(self.size()))
        if t == "[":
            return self.items(self.size())
        if t == "<":
            return set(self.items(self.size()))
        if t == ">":
            return frozenset(self.items(self.size()))
        if t == "{":
            m: Any = {}
            while True:
                k2: Any = self.value()
                if k2 is _END:
                    return m
                m[k2] = self.value()
        raise ValueError("bad marshal data (unknown type code)")


def loads(data: Any, *, allow_code: Any = True) -> Any:
    r: Any = _Reader(data).value()
    if r is _END:
        raise TypeError("NULL object in marshal data for object")
    return r


def load(file: Any, *, allow_code: Any = True) -> Any:
    """One value; the file stands behind it afterwards."""
    b: Any = file.read()
    rd: Any = _Reader(b)
    r: Any = rd.value()
    if rd.pos < len(b):
        file.seek(rd.pos - len(b), 1)
    return r
