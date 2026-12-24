# SPDX-License-Identifier: 0BSD
"""Quoted-printable encoding (RFC 1521)."""
from typing import Any

ESCAPE = b"="
MAXLINESIZE = 76
HEX = b"0123456789ABCDEF"
EMPTYSTRING = b""


def needsquoting(c: Any, quotetabs, header):
    n = c[0]
    if n == 32 or n == 9:
        return bool(quotetabs)
    if n == 95:
        return bool(header)
    return n == 61 or not 32 <= n <= 126


def quote(c: Any) -> bytes:
    return ("=%02X" % c[0]).encode()


def encodestring(s: bytes, quotetabs=False, header=False) -> bytes:
    out = bytearray()
    lines = s.split(b"\n")
    for k in range(len(lines)):
        line = lines[k]
        last = k == len(lines) - 1
        if last and not line:
            break
        width = 0
        for i in range(len(line)):
            n = line[i]
            if n == 32 and header and not quotetabs:
                piece = b"_"
            elif needsquoting(bytes([n]), quotetabs, header) or (n in (32, 9) and i == len(line) - 1) or \
                    (n == 46 and len(line) == 1):
                piece = quote(bytes([n]))
            else:
                piece = bytes([n])
            room = MAXLINESIZE if i == len(line) - 1 else MAXLINESIZE - 1
            if width + len(piece) > room:
                out += b"=\n"
                width = 0
            out += piece
            width += len(piece)
        if not last:
            out += b"\n"
    return bytes(out)


def ishex(c: Any):
    return c in (b"0", b"1", b"2", b"3", b"4", b"5", b"6", b"7", b"8", b"9", b"a", b"b", b"c", b"d", b"e",
                 b"f", b"A", b"B", b"C", b"D", b"E", b"F")


def unhex(s: Any):
    return int(s, 16)


def decodestring(s: bytes, header=False) -> bytes:
    out = bytearray()
    i = 0
    n = len(s)
    while i < n:
        c = s[i]
        if c == 61:
            j = i + 1
            if j >= n:
                break
            if s[j] in (10, 13):
                while j < n and s[j] != 10:
                    j += 1
                i = j + 1
                continue
            if s[i + 1:i + 2] == b"=":
                out.append(61)
                i += 2
                continue
            if ishex(s[i + 1:i + 2]) and ishex(s[i + 2:i + 3]):
                out.append(int(s[i + 1:i + 3], 16))
                i += 3
                continue
            out.append(61)
        elif c == 95 and header:
            out.append(32)
        else:
            out.append(c)
        i += 1
    return bytes(out)


def encode(input: Any, output: Any, quotetabs, header=False):
    output.write(encodestring(input.read(), quotetabs, header))


def decode(input: Any, output: Any, header=False):
    output.write(decodestring(input.read(), header))
