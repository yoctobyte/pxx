# SPDX-License-Identifier: 0BSD
# encodings.idna: one label of a host name.
import unicodedata
from typing import Any

ace_prefix = b"xn--"
sace_prefix = "xn--"


def nameprep(label: Any) -> str:
    s: str = label if isinstance(label, str) else bytes(label).decode("ascii")
    for c in "\u00ad\u200b\u200c\u200d\u2060\ufeff":
        s = s.replace(c, "")
    return unicodedata.normalize("NFKC", s.casefold())


def ToASCII(label: str) -> bytes:
    if not label.isascii():
        label = nameprep(label)
    out: Any = label.encode("ascii") if label.isascii() else ace_prefix + label.encode("punycode")
    if not out:
        raise UnicodeEncodeError("idna", label, 0, 1, "label empty")
    if len(out) > 63:
        raise UnicodeEncodeError("idna", label, 0, len(label), "label too long")
    return out


def ToUnicode(label: Any) -> str:
    b: Any = label.encode("ascii") if isinstance(label, str) else bytes(label)
    if b[:4].lower() != ace_prefix:
        return b.decode("ascii")
    return b[4:].decode("punycode")
