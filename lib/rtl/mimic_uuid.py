# SPDX-License-Identifier: 0BSD
"""uuid: identifiers of 128 bits (RFC 9562), versions 1, 3, 4 and 5."""
from typing import Any
import os
import time
import hashlib

__all__ = ["UUID", "uuid1", "uuid3", "uuid4", "uuid5", "getnode", "SafeUUID",
           "NAMESPACE_DNS", "NAMESPACE_URL", "NAMESPACE_OID", "NAMESPACE_X500",
           "RESERVED_NCS", "RFC_4122", "RESERVED_MICROSOFT", "RESERVED_FUTURE"]

RESERVED_NCS = "reserved for NCS compatibility"
RFC_4122 = "specified in RFC 4122"
RESERVED_MICROSOFT = "reserved for Microsoft compatibility"
RESERVED_FUTURE = "reserved for future definition"


class SafeUUID:
    safe: Any = 0
    unsafe: Any = -1
    unknown: Any = None


def _from_hex(text: str) -> Any:
    digits = text.replace("urn:", "").replace("uuid:", "").strip("{}").replace("-", "")
    if len(digits) != 32:
        raise ValueError("badly formed hexadecimal UUID string")
    return int(digits, 16)


def _from_le(b: Any) -> Any:
    if len(b) != 16:
        raise ValueError("bytes_le is not a 16-char string")
    return int.from_bytes(b[3::-1] + b[5:3:-1] + b[7:5:-1] + b[8:], "big")


def _from_bytes(b: Any) -> Any:
    if len(b) != 16:
        raise ValueError("bytes is not a 16-char string")
    return int.from_bytes(b, "big")


_FIELD_BITS = (32, 16, 16, 8, 8, 48)


def _from_fields(fields: Any) -> Any:
    if len(fields) != 6:
        raise ValueError("fields is not a 6-tuple")
    n: Any = 0
    for i in range(6):
        v: Any = fields[i]
        if not 0 <= v < (1 << _FIELD_BITS[i]):
            raise ValueError("field %d out of range (need a%s %d-bit value)" %
                             (i + 1, "n" if _FIELD_BITS[i] == 8 else "", _FIELD_BITS[i]))
        n = (n << _FIELD_BITS[i]) | v
    return n


class UUID:
    def __init__(self, hex: Any = None, bytes: Any = None, bytes_le: Any = None,
                 fields: Any = None, int: Any = None, version: Any = None, *,
                 is_safe: Any = None):
        if [hex, bytes, bytes_le, fields, int].count(None) != 4:
            raise TypeError("one of the hex, bytes, bytes_le, fields, "
                            "or int arguments must be given")
        n: Any = int
        if hex is not None:
            n = _from_hex(hex)
        elif bytes_le is not None:
            n = _from_le(bytes_le)
        elif bytes is not None:
            n = _from_bytes(bytes)
        elif fields is not None:
            n = _from_fields(fields)
        if not 0 <= n < (1 << 128):
            raise ValueError("int is out of range (need a 128-bit value)")
        if version is not None:
            if not 1 <= version <= 8:
                raise ValueError("illegal version number")
            n = n & ~(0xF000 << 64) & ~(0xC000 << 48) | (0x8000 << 48) | (version << 76)
        object.__setattr__(self, "_n", n)
        object.__setattr__(self, "is_safe", is_safe)

    def __setattr__(self, name: str, value: Any) -> None:
        raise TypeError("UUID objects are immutable")

    def __getstate__(self) -> Any:
        return {"int": self._n}

    def __setstate__(self, state: Any) -> None:
        object.__setattr__(self, "_n", state["int"])
        object.__setattr__(self, "is_safe", None)

    def __eq__(self, other: Any) -> Any:
        if isinstance(other, UUID):
            return self._n == other._n
        return NotImplemented

    def __lt__(self, other: Any) -> Any:
        if isinstance(other, UUID):
            return self._n < other._n
        return NotImplemented

    def __gt__(self, other: Any) -> Any:
        if isinstance(other, UUID):
            return self._n > other._n
        return NotImplemented

    def __le__(self, other: Any) -> Any:
        if isinstance(other, UUID):
            return self._n <= other._n
        return NotImplemented

    def __ge__(self, other: Any) -> Any:
        if isinstance(other, UUID):
            return self._n >= other._n
        return NotImplemented

    def __hash__(self) -> Any:
        return hash(self._n)

    def __int__(self) -> Any:
        return self._n

    def __repr__(self) -> str:
        return "UUID('" + str(self) + "')"

    def __str__(self) -> str:
        h = "%032x" % self._n
        return h[:8] + "-" + h[8:12] + "-" + h[12:16] + "-" + h[16:20] + "-" + h[20:]

    @property
    def int(self) -> Any:
        return self._n

    @property
    def hex(self) -> str:
        return "%032x" % self._n

    @property
    def bytes(self) -> Any:
        return self._n.to_bytes(16, "big")

    @property
    def bytes_le(self) -> Any:
        b: Any = self._n.to_bytes(16, "big")
        return b[3::-1] + b[5:3:-1] + b[7:5:-1] + b[8:]

    @property
    def fields(self) -> Any:
        return (self.time_low, self.time_mid, self.time_hi_version,
                self.clock_seq_hi_variant, self.clock_seq_low, self.node)

    @property
    def time_low(self) -> Any:
        return self._n >> 96

    @property
    def time_mid(self) -> Any:
        return (self._n >> 80) & 0xFFFF

    @property
    def time_hi_version(self) -> Any:
        return (self._n >> 64) & 0xFFFF

    @property
    def clock_seq_hi_variant(self) -> Any:
        return (self._n >> 56) & 0xFF

    @property
    def clock_seq_low(self) -> Any:
        return (self._n >> 48) & 0xFF

    @property
    def time(self) -> Any:
        return (((self.time_hi_version & 0x0FFF) << 48) |
                (self.time_mid << 32) | self.time_low)

    @property
    def clock_seq(self) -> Any:
        return ((self.clock_seq_hi_variant & 0x3F) << 8) | self.clock_seq_low

    @property
    def node(self) -> Any:
        return self._n & 0xFFFFFFFFFFFF

    @property
    def urn(self) -> str:
        return "urn:uuid:" + str(self)

    @property
    def variant(self) -> str:
        top: Any = (self._n >> 61) & 7
        if top < 4:
            return RESERVED_NCS
        if top < 6:
            return RFC_4122
        if top == 6:
            return RESERVED_MICROSOFT
        return RESERVED_FUTURE

    @property
    def version(self) -> Any:
        if self.variant == RFC_4122:
            return (self._n >> 76) & 15
        return None


_node: Any = None
_last: Any = 0


def getnode() -> Any:
    """The number of a network card, or a random one with the multicast bit."""
    global _node
    if _node is None:
        try:
            for name in sorted(os.listdir("/sys/class/net")):
                with open("/sys/class/net/" + name + "/address") as f:
                    n: Any = int(f.read().strip().replace(":", ""), 16)
                if n and not n & (1 << 41):
                    _node = n
                    break
        except (OSError, ValueError):
            pass
        if _node is None:
            _node = int.from_bytes(os.urandom(6), "big") | (1 << 40)
    return _node


def uuid1(node: Any = None, clock_seq: Any = None) -> Any:
    global _last
    t: Any = time.time_ns() // 100 + 0x01B21DD213814000
    if t <= _last:
        t = _last + 1
    _last = t
    if clock_seq is None:
        clock_seq = int.from_bytes(os.urandom(2), "big") & 0x3FFF
    if node is None:
        node = getnode()
    return UUID(fields=(t & 0xFFFFFFFF, (t >> 32) & 0xFFFF, (t >> 48) & 0x0FFF,
                        (clock_seq >> 8) & 0x3F, clock_seq & 0xFF, node), version=1)


def _named(digest: Any, version: int) -> Any:
    return UUID(bytes=digest[:16], version=version)


def _name_bytes(namespace: Any, name: Any) -> Any:
    if isinstance(name, str):
        name = name.encode("utf-8")
    return namespace.bytes + name


def uuid3(namespace: Any, name: Any) -> Any:
    return _named(hashlib.md5(_name_bytes(namespace, name)).digest(), 3)


def uuid4() -> Any:
    return UUID(bytes=os.urandom(16), version=4)


def uuid5(namespace: Any, name: Any) -> Any:
    return _named(hashlib.sha1(_name_bytes(namespace, name)).digest(), 5)


NAMESPACE_DNS = UUID("6ba7b810-9dad-11d1-80b4-00c04fd430c8")
NAMESPACE_URL = UUID("6ba7b811-9dad-11d1-80b4-00c04fd430c8")
NAMESPACE_OID = UUID("6ba7b812-9dad-11d1-80b4-00c04fd430c8")
NAMESPACE_X500 = UUID("6ba7b814-9dad-11d1-80b4-00c04fd430c8")
