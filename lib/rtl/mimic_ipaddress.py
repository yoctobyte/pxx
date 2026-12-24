# SPDX-License-Identifier: 0BSD
"""IPv4 and IPv6 addresses, networks and interfaces."""
from typing import Any

IPV4LENGTH = 32
IPV6LENGTH = 128


class AddressValueError(ValueError):
    pass


class NetmaskValueError(ValueError):
    pass


def _digits(s):
    return bool(s) and s.isascii() and s.isdigit()


def _v4_int(text):
    if "/" in text:
        raise AddressValueError("Unexpected '/' in %r" % (text,))
    parts = text.split(".")
    if not text:
        raise AddressValueError("Address cannot be empty")
    if len(parts) != 4:
        raise AddressValueError("Expected 4 octets in %r" % (text,))
    n = 0
    for p in parts:
        why = ""
        if not p:
            why = "Empty octet not permitted"
        elif not _digits(p):
            why = "Only decimal digits permitted in %r" % (p,)
        elif len(p) > 3:
            why = "At most 3 characters permitted in %r" % (p,)
        elif p != "0" and p[0] == "0":
            why = "Leading zeros are not permitted in %r" % (p,)
        elif int(p) > 255:
            why = "Octet %d (> 255) not permitted" % int(p)
        if why:
            raise AddressValueError("%s in %r" % (why, text))
        n = n * 256 + int(p)
    return n


def _v4_text(n):
    return "%d.%d.%d.%d" % (n >> 24 & 255, n >> 16 & 255, n >> 8 & 255, n & 255)


def _v6_int(text):
    if not text:
        raise AddressValueError("Address cannot be empty")
    if "/" in text:
        raise AddressValueError("Unexpected '/' in %r" % (text,))
    parts = text.split(":")
    if len(parts) < 3:
        raise AddressValueError("At least 3 parts expected in %r" % (text,))
    if "." in parts[-1]:
        try:
            low = _v4_int(parts[-1])
        except AddressValueError as e:
            raise AddressValueError("%s in %r" % (e, text))
        parts = parts[:-1] + ["%x" % (low >> 16), "%x" % (low & 0xFFFF)]
    if len(parts) > 9:
        raise AddressValueError("At most 8 colons permitted in %r" % (text,))
    gap = -1
    for i in range(1, len(parts) - 1):
        if not parts[i]:
            if gap >= 0:
                raise AddressValueError("At most one '::' permitted in %r" % (text,))
            gap = i
    if gap >= 0:
        head = parts[:gap]
        tail = parts[gap + 1:]
        if not head[0]:
            head = head[1:]
            if head:
                raise AddressValueError("Leading ':' only permitted as part of '::' in %r" % (text,))
        if not tail[-1]:
            tail = tail[:-1]
            if tail:
                raise AddressValueError("Trailing ':' only permitted as part of '::' in %r" % (text,))
        fill = 8 - len(head) - len(tail)
        if fill < 1:
            raise AddressValueError("Expected at most 7 other parts with '::' in %r" % (text,))
        parts = head + ["0"] * fill + tail
    else:
        if len(parts) != 8:
            raise AddressValueError("Exactly 8 parts expected without '::' in %r" % (text,))
        if not parts[0]:
            raise AddressValueError("Leading ':' only permitted as part of '::' in %r" % (text,))
        if not parts[-1]:
            raise AddressValueError("Trailing ':' only permitted as part of '::' in %r" % (text,))
    n = 0
    for p in parts:
        for c in p:
            if c not in "0123456789abcdefABCDEF":
                raise AddressValueError("Only hex digits permitted in %r in %r" % (p, text))
        if len(p) > 4:
            raise AddressValueError("At most 4 characters permitted in %r in %r" % (p, text))
        n = (n << 16) | int(p, 16)
    return n


def _v6_groups(n):
    return [int(n >> (16 * (7 - i))) & 0xFFFF for i in range(8)]


def _v6_text(n):
    g = _v6_groups(n)
    best = -1
    size = 1
    i = 0
    while i < 8:
        j = i
        while j < 8 and g[j] == 0:
            j += 1
        if j - i > size:
            best = i
            size = j - i
        i = j + 1
    if best < 0:
        return ":".join(["%x" % x for x in g])
    return ":".join(["%x" % x for x in g[:best]]) + "::" + ":".join(["%x" % x for x in g[best + size:]])


def _in_any(n, table):
    for lo, hi in table:
        if lo <= n <= hi:
            return True
    return False


def _span(text, bits, conv):
    a, p = text.split("/")
    lo = conv(a)
    return (lo, lo + (1 << (bits - int(p))) - 1)


_V4_PRIVATE = [_span(t, 32, _v4_int) for t in (
    "0.0.0.0/8", "10.0.0.0/8", "127.0.0.0/8", "169.254.0.0/16", "172.16.0.0/12", "192.0.0.0/24",
    "192.0.0.170/31", "192.0.2.0/24", "192.168.0.0/16", "198.18.0.0/15", "198.51.100.0/24",
    "203.0.113.0/24", "240.0.0.0/4", "255.255.255.255/32")]
_V4_NOT_PRIVATE = [_span(t, 32, _v4_int) for t in ("192.0.0.9/32", "192.0.0.10/32")]
_V6_PRIVATE = [_span(t, 128, _v6_int) for t in (
    "::1/128", "::/128", "::ffff:0:0/96", "64:ff9b:1::/48", "100::/64", "2001::/23", "2001:db8::/32",
    "2002::/16", "3fff::/20", "fc00::/7", "fe80::/10")]
_V6_NOT_PRIVATE = [_span(t, 128, _v6_int) for t in (
    "2001:1::1/128", "2001:1::2/128", "2001:3::/32", "2001:4:112::/48", "2001:20::/28", "2001:30::/28")]
_V6_RESERVED = [_span(t, 128, _v6_int) for t in (
    "::/8", "100::/8", "200::/7", "400::/6", "800::/5", "1000::/4", "4000::/3", "6000::/3", "8000::/3",
    "A000::/3", "C000::/3", "E000::/4", "F000::/5", "F800::/6", "FE00::/9")]


class _Address:
    """What IPv4Address and IPv6Address share."""

    version = 0
    max_prefixlen = 0

    def __init__(self):
        self._ip: Any = 0

    def __int__(self):
        return self._ip

    def __index__(self):
        return self._ip

    def __hash__(self):
        return hash(self._ip)

    def __eq__(self, other: Any):
        if not isinstance(other, _Address):
            return NotImplemented
        return self.version == other.version and self._ip == other._ip and \
            self._rank() == other._rank() and self._extra() == other._extra()

    def _extra(self) -> Any:
        return None

    def _order(self, other: Any):
        if self.version != other.version:
            raise TypeError("%s and %s are not of the same version" % (self, other))
        a = (self._ip, self._rank())
        b = (other._ip, other._rank())
        return -1 if a < b else (1 if a > b else 0)

    def _rank(self):
        return -1

    def __lt__(self, other: Any):
        if not isinstance(other, _Address):
            return NotImplemented
        return self._order(other) < 0

    def __le__(self, other: Any):
        if not isinstance(other, _Address):
            return NotImplemented
        return self._order(other) <= 0

    def __gt__(self, other: Any):
        if not isinstance(other, _Address):
            return NotImplemented
        return self._order(other) > 0

    def __ge__(self, other: Any):
        if not isinstance(other, _Address):
            return NotImplemented
        return self._order(other) >= 0

    def __add__(self, n: Any) -> Any:
        if not isinstance(n, int):
            return NotImplemented
        return _address(self._ip + n, self.version)

    def __sub__(self, n: Any) -> Any:
        if not isinstance(n, int):
            return NotImplemented
        return _address(self._ip - n, self.version)

    def __str__(self):
        return self._text()

    def _text(self):
        return _v4_text(self._ip) if self.version == 4 else _v6_text(self._ip)

    def __repr__(self):
        return "%s(%r)" % (type(self).__name__, str(self))

    @property
    def compressed(self):
        return str(self)

    @property
    def exploded(self):
        if self.version == 4:
            return str(self)
        g = ["%04x" % x for x in _v6_groups(self._ip)]
        if self._ip >> 32 == 0xFFFF:
            return ":".join(g[:6]) + ":" + _v4_text(self._ip & 0xFFFFFFFF)
        return ":".join(g)

    @property
    def packed(self) -> bytes:
        return self._ip.to_bytes(self.max_prefixlen // 8, "big")

    @property
    def reverse_pointer(self):
        if self.version == 4:
            return ".".join(self._text().split(".")[::-1]) + ".in-addr.arpa"
        return ".".join("".join(["%04x" % g for g in _v6_groups(self._ip)])[::-1]) + ".ip6.arpa"

    def __format__(self, spec):
        if not spec or spec[-1] == "s":
            return format(str(self), spec)
        kind = spec[-1]
        if kind == "n":
            kind = "b" if self.version == 4 else "x"
        body = spec[:-1]
        width = self.max_prefixlen if kind == "b" else self.max_prefixlen // 4
        if "#" in body:
            width += 2
        if "_" in body:
            digits = self.max_prefixlen if kind == "b" else self.max_prefixlen // 4
            width += digits // 4 - 1
        return format(self._ip, body.replace("_", "") + "0%d" % width + ("_" if "_" in body else "") + kind)


def _start(address: Any, version):
    bits = 32 if version == 4 else 128
    if isinstance(address, int):
        if address < 0:
            raise AddressValueError("%d (< 0) is not permitted as an IPv%d address" % (address, version))
        if address >= 1 << bits:
            raise AddressValueError("%d (>= 2**%d) is not permitted as an IPv%d address"
                                    % (address, bits, version))
        return address
    if isinstance(address, bytes):
        if len(address) != bits // 8:
            raise AddressValueError("%r (len %d != %d) is not permitted as an IPv%d address"
                                    % (address, len(address), bits // 8, version))
        return int.from_bytes(address, "big")
    if version == 4:
        return _v4_int(str(address))
    return _v6_int(str(address))


class IPv4Address(_Address):
    version = 4
    max_prefixlen = 32

    def __init__(self, address: Any):
        self._ip: Any = _start(address, 4)

    @property
    def is_multicast(self):
        return self._ip >> 28 == 14

    @property
    def is_private(self):
        return _in_any(self._ip, _V4_PRIVATE) and not _in_any(self._ip, _V4_NOT_PRIVATE)

    @property
    def is_global(self):
        return not self.is_private and not self._ip >> 22 == 0x191

    @property
    def is_loopback(self):
        return self._ip >> 24 == 127

    @property
    def is_link_local(self):
        return self._ip >> 16 == 0xA9FE

    @property
    def is_reserved(self):
        return self._ip >> 28 == 15

    @property
    def is_unspecified(self):
        return self._ip == 0

    @property
    def ipv6_mapped(self) -> Any:
        return IPv6Address((0xFFFF << 32) | self._ip)


class IPv6Address(_Address):
    version = 6
    max_prefixlen = 128

    def __init__(self, address: Any):
        self._zone: Any = None
        if isinstance(address, str) and "%" in address:
            address, zone = address.split("%", 1)
            if not zone or "%" in zone:
                raise AddressValueError("Invalid IPv6 address: %r" % (address + "%" + zone,))
            self._zone = zone
        self._ip: Any = _start(address, 6)

    @property
    def scope_id(self) -> Any:
        return self._zone

    def _extra(self) -> Any:
        return self._zone

    def _text(self):
        s = _v6_text(self._ip)
        if self._ip >> 32 == 0xFFFF:
            s = "::ffff:" + _v4_text(self._ip & 0xFFFFFFFF)
        return s if self._zone is None else s + "%" + self._zone

    @property
    def ipv4_mapped(self) -> Any:
        return IPv4Address(self._ip & 0xFFFFFFFF) if self._ip >> 32 == 0xFFFF else None

    @property
    def sixtofour(self) -> Any:
        return IPv4Address(self._ip >> 80 & 0xFFFFFFFF) if self._ip >> 112 == 0x2002 else None

    @property
    def teredo(self) -> Any:
        if self._ip >> 96 != 0x20010000:
            return None
        return (IPv4Address(self._ip >> 64 & 0xFFFFFFFF), IPv4Address(~self._ip & 0xFFFFFFFF))

    @property
    def is_multicast(self):
        m = self.ipv4_mapped
        return m.is_multicast if m is not None else self._ip >> 120 == 0xFF

    @property
    def is_private(self):
        m = self.ipv4_mapped
        if m is not None:
            return m.is_private
        return _in_any(self._ip, _V6_PRIVATE) and not _in_any(self._ip, _V6_NOT_PRIVATE)

    @property
    def is_global(self):
        m = self.ipv4_mapped
        return m.is_global if m is not None else not self.is_private

    @property
    def is_loopback(self):
        m = self.ipv4_mapped
        return m.is_loopback if m is not None else self._ip == 1

    @property
    def is_link_local(self):
        m = self.ipv4_mapped
        return m.is_link_local if m is not None else self._ip >> 118 == 0x3FA

    @property
    def is_site_local(self):
        return self._ip >> 118 == 0x3FB

    @property
    def is_reserved(self):
        m = self.ipv4_mapped
        return m.is_reserved if m is not None else _in_any(self._ip, _V6_RESERVED)

    @property
    def is_unspecified(self):
        m = self.ipv4_mapped
        return m.is_unspecified if m is not None else self._ip == 0


def _address(n: Any, version) -> Any:
    return IPv4Address(n) if version == 4 else IPv6Address(n)


def _prefix(mask: Any, version):
    """A prefix length from a number, "24", "255.255.255.0" or "0.0.0.255"."""
    bits = 32 if version == 4 else 128
    text = str(mask)
    if _digits(text):
        n = int(text)
        if n > bits:
            raise NetmaskValueError("%r is not a valid netmask" % (text,))
        return n
    if version == 4:
        try:
            v = _v4_int(text)
        except AddressValueError:
            raise NetmaskValueError("%r is not a valid netmask" % (text,))
        for flip in (0, 0xFFFFFFFF):
            w = v ^ flip
            rest = 0xFFFFFFFF ^ w
            if rest & (rest + 1) == 0:
                return 32 - rest.bit_length()
    raise NetmaskValueError("%r is not a valid netmask" % (text,))


def _split(address: Any, version):
    bits = 32 if version == 4 else 128
    if isinstance(address, (tuple, list)):
        return address[0], _prefix(address[1], version) if len(address) > 1 else bits
    if isinstance(address, (int, bytes)):
        return address, bits
    parts = str(address).split("/")
    if len(parts) > 2:
        raise AddressValueError("Only one '/' permitted in %r" % (address,))
    return parts[0], _prefix(parts[1], version) if len(parts) > 1 else bits


class _Interface:
    """Marks an address that carries its network."""

    def _mark(self):
        pass


class _Network:
    version = 0
    max_prefixlen = 0

    def __init__(self, address: Any, strict=True):
        a, n = _split(address, self.version)
        ip = _address(a, self.version)
        host = (1 << (self.max_prefixlen - n)) - 1
        base: Any = int(ip)
        if base & host:
            if strict:
                raise ValueError("%s has host bits set" % (str(ip) + "/%d" % n,))
            base = base & ~host
        self._base: Any = base
        self._host: Any = host
        self.prefixlen = n

    @property
    def network_address(self) -> Any:
        return _address(self._base, self.version)

    @property
    def broadcast_address(self) -> Any:
        return _address(self._base + self._host, self.version)

    @property
    def netmask(self) -> Any:
        return _address(((1 << self.max_prefixlen) - 1) ^ self._host, self.version)

    @property
    def hostmask(self) -> Any:
        return _address(self._host, self.version)

    @property
    def num_addresses(self):
        return self._host + 1

    @property
    def with_prefixlen(self):
        return "%s/%d" % (self.network_address, self.prefixlen)

    @property
    def with_netmask(self):
        return "%s/%s" % (self.network_address, self.netmask)

    @property
    def with_hostmask(self):
        return "%s/%s" % (self.network_address, self.hostmask)

    @property
    def compressed(self):
        return str(self)

    @property
    def exploded(self):
        return "%s/%d" % (self.network_address.exploded, self.prefixlen)

    @property
    def reverse_pointer(self):
        return self.network_address.reverse_pointer

    def __str__(self):
        return self.with_prefixlen

    def __repr__(self):
        return "%s(%r)" % (type(self).__name__, str(self))

    def __hash__(self):
        return hash((self._base, self.prefixlen))

    def __eq__(self, other: Any):
        if not isinstance(other, _Network):
            return NotImplemented
        return self.version == other.version and self._base == other._base and \
            self.prefixlen == other.prefixlen

    def _order(self, other: Any):
        if self.version != other.version:
            raise TypeError("%s and %s are not of the same version" % (self, other))
        a = (self._base, self.prefixlen)
        b = (other._base, other.prefixlen)
        return -1 if a < b else (1 if a > b else 0)

    def __lt__(self, other: Any):
        if not isinstance(other, _Network):
            return NotImplemented
        return self._order(other) < 0

    def __le__(self, other: Any):
        if not isinstance(other, _Network):
            return NotImplemented
        return self._order(other) <= 0

    def __gt__(self, other: Any):
        if not isinstance(other, _Network):
            return NotImplemented
        return self._order(other) > 0

    def __ge__(self, other: Any):
        if not isinstance(other, _Network):
            return NotImplemented
        return self._order(other) >= 0

    def compare_networks(self, other: Any):
        return self._order(other)

    def __contains__(self, other: Any):
        if not isinstance(other, _Address) or other.version != self.version:
            return False
        return self._base <= int(other) <= self._base + self._host

    def __iter__(self) -> Any:
        for i in range(self._host + 1):
            yield _address(self._base + i, self.version)

    def __getitem__(self, n) -> Any:
        if n >= 0:
            if n > self._host:
                raise IndexError("address out of range")
            return _address(self._base + n, self.version)
        if n + 1 + self._host < 0:
            raise IndexError("address out of range")
        return _address(self._base + self._host + 1 + n, self.version)

    def hosts(self) -> Any:
        """The usable addresses: a list for the two smallest sizes, else an iterator."""
        if self.prefixlen >= self.max_prefixlen - 1:
            return [_address(self._base + i, self.version) for i in range(self._host + 1)]
        last = self._host if self.version == 4 else self._host + 1
        return self._run(1, last)

    def _run(self, first, last) -> Any:
        for i in range(first, last):
            yield _address(self._base + i, self.version)

    def _of(self, base: Any, prefix) -> Any:
        return IPv4Network((base, prefix)) if self.version == 4 else IPv6Network((base, prefix))

    def overlaps(self, other: Any):
        return self._base <= other._base + other._host and other._base <= self._base + self._host

    def subnet_of(self, other: Any):
        if self.version != other.version:
            raise TypeError("%s and %s are not of the same version" % (self, other))
        return other._base <= self._base and self._base + self._host <= other._base + other._host

    def supernet_of(self, other: Any):
        return other.subnet_of(self)

    def subnets(self, prefixlen_diff=1, new_prefix: Any = None) -> Any:
        if self.prefixlen == self.max_prefixlen:
            yield self
            return
        if new_prefix is not None:
            if new_prefix < self.prefixlen:
                raise ValueError("new prefix must be longer")
            if prefixlen_diff != 1:
                raise ValueError("cannot set prefixlen_diff and new_prefix")
            prefixlen_diff = new_prefix - self.prefixlen
        if prefixlen_diff < 0:
            raise ValueError("prefix length diff must be > 0")
        n = self.prefixlen + prefixlen_diff
        if n > self.max_prefixlen:
            raise ValueError("prefix length diff %d is invalid for netblock %s" % (n, self))
        step: Any = 1 << (self.max_prefixlen - n)
        for i in range(1 << prefixlen_diff):
            yield self._of(self._base + step * i, n)

    def supernet(self, prefixlen_diff=1, new_prefix: Any = None) -> Any:
        if self.prefixlen == 0:
            return self
        if new_prefix is not None:
            if new_prefix > self.prefixlen:
                raise ValueError("new prefix must be shorter")
            if prefixlen_diff != 1:
                raise ValueError("cannot set prefixlen_diff and new_prefix")
            prefixlen_diff = self.prefixlen - new_prefix
        n = self.prefixlen - prefixlen_diff
        if n < 0:
            raise ValueError("current prefixlen is %d, cannot have a prefixlen_diff of %d"
                             % (self.prefixlen, prefixlen_diff))
        size: Any = 1 << (self.max_prefixlen - n)
        return self._of(self._base // size * size, n)

    def address_exclude(self, other: Any) -> Any:
        if self.version != other.version:
            raise TypeError("%s and %s are not of the same version" % (self, other))
        if not other.subnet_of(self):
            raise ValueError("%s not contained in %s" % (other, self))
        here: Any = self
        while here.prefixlen < other.prefixlen:
            a, b = list(here.subnets())
            if other.subnet_of(a):
                yield b
                here = a
            else:
                yield a
                here = b

    def _both(self, what):
        a = self.network_address
        b = self.broadcast_address
        return getattr(a, what) and getattr(b, what)

    @property
    def is_multicast(self):
        return self._both("is_multicast")

    @property
    def is_private(self):
        return self._both("is_private")

    @property
    def is_global(self):
        return self._both("is_global")

    @property
    def is_loopback(self):
        return self._both("is_loopback")

    @property
    def is_link_local(self):
        return self._both("is_link_local")

    @property
    def is_reserved(self):
        return self._both("is_reserved")

    @property
    def is_unspecified(self):
        return self._both("is_unspecified")


class IPv4Network(_Network):
    version = 4
    max_prefixlen = 32


class IPv6Network(_Network):
    version = 6
    max_prefixlen = 128


class IPv4Interface(IPv4Address, _Interface):
    def __init__(self, address: Any):
        a, n = _split(address, 4)
        self._ip: Any = _start(a, 4)
        self._len = n

    @property
    def network(self) -> Any:
        return IPv4Network((self._ip, self._len), False)

    @property
    def netmask(self) -> Any:
        return self.network.netmask

    @property
    def hostmask(self) -> Any:
        return self.network.hostmask

    @property
    def ip(self) -> Any:
        return IPv4Address(self._ip)

    def _extra(self) -> Any:
        return self._len

    def _rank(self):
        return self._len

    def __hash__(self):
        return hash((self._ip, self._len))

    def __str__(self):
        return "%s/%d" % (self._text(), self._len)

    @property
    def with_prefixlen(self):
        return str(self)

    @property
    def with_netmask(self):
        return "%s/%s" % (self._text(), self.netmask)

    @property
    def with_hostmask(self):
        return "%s/%s" % (self._text(), self.hostmask)


class IPv6Interface(IPv6Address, _Interface):
    def __init__(self, address: Any):
        a, n = _split(address, 6)
        self._zone: Any = None
        self._ip: Any = _start(a, 6)
        self._len = n

    @property
    def network(self) -> Any:
        return IPv6Network((self._ip, self._len), False)

    @property
    def netmask(self) -> Any:
        return self.network.netmask

    @property
    def hostmask(self) -> Any:
        return self.network.hostmask

    @property
    def ip(self) -> Any:
        return IPv6Address(self._ip)

    def _extra(self) -> Any:
        return self._len

    def _rank(self):
        return self._len

    def __hash__(self):
        return hash((self._ip, self._len))

    def __str__(self):
        return "%s/%d" % (self._text(), self._len)

    @property
    def with_prefixlen(self):
        return str(self)

    @property
    def with_netmask(self):
        return "%s/%s" % (self._text(), self.netmask)

    @property
    def with_hostmask(self):
        return "%s/%s" % (self._text(), self.hostmask)


def ip_address(address: Any) -> Any:
    try:
        return IPv4Address(address)
    except (AddressValueError, NetmaskValueError):
        pass
    try:
        return IPv6Address(address)
    except (AddressValueError, NetmaskValueError):
        pass
    raise ValueError("%r does not appear to be an IPv4 or IPv6 address" % (address,))


def ip_network(address: Any, strict=True) -> Any:
    try:
        return IPv4Network(address, strict)
    except (AddressValueError, NetmaskValueError):
        pass
    try:
        return IPv6Network(address, strict)
    except (AddressValueError, NetmaskValueError):
        pass
    raise ValueError("%r does not appear to be an IPv4 or IPv6 network" % (address,))


def ip_interface(address: Any) -> Any:
    try:
        return IPv4Interface(address)
    except (AddressValueError, NetmaskValueError):
        pass
    try:
        return IPv6Interface(address)
    except (AddressValueError, NetmaskValueError):
        pass
    raise ValueError("%r does not appear to be an IPv4 or IPv6 interface" % (address,))


def v4_int_to_packed(address) -> bytes:
    return address.to_bytes(4, "big")


def v6_int_to_packed(address) -> bytes:
    return address.to_bytes(16, "big")


def summarize_address_range(first: Any, last: Any) -> Any:
    if not isinstance(first, _Address) or not isinstance(last, _Address):
        raise TypeError("first and last must be IP addresses, not networks")
    if first.version != last.version:
        raise TypeError("%s and %s are not of the same version" % (first, last))
    if first > last:
        raise ValueError("last IP address must be greater than first")
    bits = first.max_prefixlen
    a: Any = int(first)
    b: Any = int(last)
    while a <= b:
        k = bits
        if a:
            k = 0
            while not (a >> k) & 1:
                k += 1
        while a + (1 << k) - 1 > b:
            k -= 1
        yield IPv4Network((a, bits - k)) if bits == 32 else IPv6Network((a, bits - k))
        a += 1 << k


def collapse_addresses(addresses: Any) -> Any:
    spans = []
    version = 0
    for x in addresses:
        if version and x.version != version:
            raise TypeError("%s and %s are not of the same version" % (x, "the others"))
        version = x.version
        if isinstance(x, _Network):
            spans.append((x._base, x._base + x._host))
        else:
            spans.append((int(x), int(x)))
    spans.sort()
    joined = []
    for lo, hi in spans:
        if joined and lo <= joined[-1][1] + 1:
            joined[-1] = (joined[-1][0], max(joined[-1][1], hi))
        else:
            joined.append((lo, hi))
    out = []
    for lo, hi in joined:
        out.extend(summarize_address_range(_address(lo, version), _address(hi, version)))
    return iter(out)


def get_mixed_type_key(obj: Any) -> Any:
    if isinstance(obj, _Network):
        return (obj.version, obj.network_address, obj.netmask)
    if isinstance(obj, _Address):
        return (obj.version, obj)
    return NotImplemented
