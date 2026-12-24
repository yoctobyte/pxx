# SPDX-License-Identifier: 0BSD
"""hmac for Nil Python (RFC 2104) over hashlib."""
import hashlib


def _start(name):
    return hashlib.new(name) if isinstance(name, str) else name()


class HMAC:
    def __init__(self, key, msg=None, digestmod=None):
        if not isinstance(key, (bytes, bytearray)):
            raise TypeError("key: expected bytes or bytearray, but got %r" % type(key).__name__)
        if not digestmod:
            raise TypeError("Missing required argument 'digestmod'.")
        self._mod = digestmod
        self._inner = _start(digestmod)
        self.digest_size = self._inner.digest_size
        self.block_size = self._inner.block_size
        self.name = "hmac-" + self._inner.name
        key = bytes(key)
        if len(key) > self.block_size:
            h = _start(digestmod)
            h.update(key)
            key = h.digest()
        key = key + bytes(self.block_size - len(key))
        self._outer_key = bytes([b ^ 0x5C for b in key])
        self._inner.update(bytes([b ^ 0x36 for b in key]))
        if msg is not None:
            self.update(msg)

    def update(self, msg):
        self._inner.update(msg)

    def copy(self):
        other = HMAC(b"", None, self._mod)
        other._outer_key = self._outer_key
        other._inner = self._inner.copy()
        return other

    def digest(self):
        h = _start(self._mod)
        h.update(self._outer_key)
        h.update(self._inner.digest())
        return h.digest()

    def hexdigest(self):
        return self.digest().hex()


def new(key, msg=None, digestmod=None):
    return HMAC(key, msg, digestmod)


def digest(key, msg, digest):
    return HMAC(key, msg, digest).digest()


def compare_digest(a, b):
    """Equal? In a time that depends on the length only."""
    if isinstance(a, str):
        a = a.encode()
    if isinstance(b, str):
        b = b.encode()
    if len(a) != len(b):
        return False
    r = 0
    for i in range(len(a)):
        r |= a[i] ^ b[i]
    return r == 0
