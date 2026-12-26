# SPDX-License-Identifier: 0BSD
# curses.ascii: names and classes of ASCII characters. A character is an int or
# a str of one; a function that answers with a character answers with that kind.
from typing import Any

NUL = 0x00
SOH = 0x01
STX = 0x02
ETX = 0x03
EOT = 0x04
ENQ = 0x05
ACK = 0x06
BEL = 0x07
BS = 0x08
TAB = 0x09
HT = 0x09
LF = 0x0a
NL = 0x0a
VT = 0x0b
FF = 0x0c
CR = 0x0d
SO = 0x0e
SI = 0x0f
DLE = 0x10
DC1 = 0x11
DC2 = 0x12
DC3 = 0x13
DC4 = 0x14
NAK = 0x15
SYN = 0x16
ETB = 0x17
CAN = 0x18
EM = 0x19
SUB = 0x1a
ESC = 0x1b
FS = 0x1c
GS = 0x1d
RS = 0x1e
US = 0x1f
SP = 0x20
DEL = 0x7f

controlnames = ["NUL", "SOH", "STX", "ETX", "EOT", "ENQ", "ACK", "BEL", "BS", "HT", "LF", "VT", "FF", "CR", "SO", "SI",
                "DLE", "DC1", "DC2", "DC3", "DC4", "NAK", "SYN", "ETB", "CAN", "EM", "SUB", "ESC", "FS", "GS", "RS",
                "US", "SP"]


def _n(c: Any) -> int:
    return ord(c) if isinstance(c, str) else c


def isalnum(c: Any) -> bool:
    return isalpha(c) or isdigit(c)


def isalpha(c: Any) -> bool:
    return isupper(c) or islower(c)


def isascii(c: Any) -> bool:
    return 0 <= _n(c) <= 127


def isblank(c: Any) -> bool:
    return _n(c) in (9, 32)


def iscntrl(c: Any) -> bool:
    n = _n(c)
    return 0 <= n <= 31 or n == 127


def isdigit(c: Any) -> bool:
    return 48 <= _n(c) <= 57


def isgraph(c: Any) -> bool:
    return 33 <= _n(c) <= 126


def islower(c: Any) -> bool:
    return 97 <= _n(c) <= 122


def isprint(c: Any) -> bool:
    return 32 <= _n(c) <= 126


def ispunct(c: Any) -> bool:
    return isgraph(c) and not isalnum(c)


def isspace(c: Any) -> bool:
    return _n(c) in (9, 10, 11, 12, 13, 32)


def isupper(c: Any) -> bool:
    return 65 <= _n(c) <= 90


def isxdigit(c: Any) -> bool:
    n = _n(c)
    return isdigit(n) or 65 <= n <= 70 or 97 <= n <= 102


def isctrl(c: Any) -> bool:
    return 0 <= _n(c) < 32


def ismeta(c: Any) -> bool:
    return _n(c) > 127


def _like(c: Any, n: int) -> Any:
    return chr(n) if isinstance(c, str) else n


def ascii(c: Any) -> Any:
    return _like(c, _n(c) & 0x7f)


def ctrl(c: Any) -> Any:
    return _like(c, _n(c) & 0x1f)


def alt(c: Any) -> Any:
    return _like(c, _n(c) | 0x80)


def unctrl(c: Any) -> str:
    bits = _n(c)
    if bits == 0x7f:
        rep = "^?"
    elif isprint(bits & 0x7f):
        rep = chr(bits & 0x7f)
    else:
        rep = "^" + chr(((bits & 0x7f) | 0x20) + 0x20)
    return "!" + rep if bits & 0x80 else rep
