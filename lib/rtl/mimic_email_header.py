# SPDX-License-Identifier: 0BSD
# email.header: header text outside ASCII, RFC 2047's =?charset?b?...?=
import binascii
import re
from typing import Any

from email_errors import HeaderParseError

__all__ = ["Header", "decode_header", "make_header"]

_WORD: Any = re.compile(r"=\?([^?]*?)\?([qQbB])\?(.*?)\?=", re.MULTILINE)
_SAFE: str = "-!*+/ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789"


def _q(raw: bytes) -> str:
    out = ""
    for b in raw:
        if b == 32:
            out += "_"
        elif chr(b) in _SAFE:
            out += chr(b)
        else:
            out += "=%02X" % b
    return out


def encode_word(text: str, charset: str, errors: str = "strict") -> str:
    """=?charset?q?...?= or, where that is shorter, ?b?"""
    raw = text.encode("ascii", "surrogateescape") if charset == "unknown-8bit" else text.encode(charset, errors)
    q = _q(raw)
    b = binascii.b2a_base64(raw, newline=False).decode("ascii")
    if len(b) < len(q):
        return "=?%s?b?%s?=" % (charset, b)
    return "=?%s?q?%s?=" % (charset, q)


def decode_header(header: Any) -> list:
    """[(text or bytes, charset or None)]: text only where nothing is encoded."""
    if isinstance(header, Header):
        return [(x[0].encode(x[1] or "ascii", "surrogateescape"), x[1]) for x in header._chunks]
    s: str = str(header)
    if not _WORD.search(s):
        return [(s, None)]
    # [bytes, how, charset]; how None is plain text
    words: list = []
    for line in s.splitlines():
        parts: list = _WORD.split(line)
        first = True
        i = 0
        while i < len(parts):
            t: str = parts[i]
            if first:
                t = t.lstrip()
                first = False
            if t:
                words.append([t, None, None])
            if i + 3 < len(parts):
                words.append([parts[i + 3], parts[i + 2].lower(), parts[i + 1].lower()])
            i += 4
    # space between two encoded words is not text
    keep: list = []
    for i in range(len(words)):
        w: list = words[i]
        if (0 < i < len(words) - 1 and w[1] is None and words[i - 1][1] is not None
                and words[i + 1][1] is not None and w[0].isspace()):
            continue
        keep.append(w)
    done: list = []
    for t, how, cs in keep:
        if how is None:
            raw = t.encode("raw-unicode-escape")
        elif how == "q":
            raw = _unq(t)
        else:
            pad = len(t) % 4
            if pad:
                t += "==="[:4 - pad]
            try:
                raw = binascii.a2b_base64(t)
            except binascii.Error:
                raise HeaderParseError("Base64 decoding error")
        done.append((raw, cs))
    out: list = []
    for raw, cs in done:
        if out and out[-1][1] == cs:
            if cs is None:
                out[-1] = (out[-1][0] + b" " + raw, cs)
            else:
                out[-1] = (out[-1][0] + raw, cs)
        else:
            out.append((raw, cs))
    return out


def _unq(t: str) -> bytes:
    out = bytearray()
    i = 0
    while i < len(t):
        c = t[i]
        if c == "_":
            out.append(32)
        elif c == "=" and re.match(r"[0-9a-fA-F]{2}", t[i + 1:i + 3]):
            out.append(int(t[i + 1:i + 3], 16))
            i += 2
        else:
            out += c.encode("latin-1", "replace")
        i += 1
    return bytes(out)


def make_header(decoded_seq: Any, maxlinelen: Any = None, header_name: Any = None,
                continuation_ws: str = " ") -> Any:
    h = Header(maxlinelen=maxlinelen, header_name=header_name, continuation_ws=continuation_ws)
    for s, charset in decoded_seq:
        h.append(s, charset)
    return h


class Header:
    def __init__(self, s: Any = None, charset: Any = None, maxlinelen: Any = None,
                 header_name: Any = None, continuation_ws: str = " ", errors: str = "strict"):
        self._charset: Any = None if charset is None else str(charset).lower()
        self._ws: str = continuation_ws
        self._chunks: list = []
        self._max: Any = 78 if maxlinelen is None else maxlinelen
        self._head: int = 0 if header_name is None else len(header_name) + 2
        if s is not None:
            self.append(s, charset, errors)

    def append(self, s: Any, charset: Any = None, errors: str = "strict") -> None:
        cs: Any = self._charset if charset is None else str(charset).lower()
        if cs == "utf8":
            cs = "utf-8"
        text: str
        if isinstance(s, str):
            text = s
        else:
            text = s.decode(cs or "us-ascii", errors)
        if cs == "unknown-8bit":
            pass
        elif cs is None or cs == "us-ascii" or cs == "ascii":
            try:
                text.encode("ascii", "surrogateescape" if cs is None else errors)
                cs = None if cs is None else "us-ascii"
            except UnicodeEncodeError:
                cs = "utf-8"
        else:
            text.encode(cs, errors)
        self._chunks.append((text, cs))

    def __str__(self) -> str:
        out = ""
        last: Any = None
        for text, cs in self._chunks:
            if cs == "unknown-8bit":
                text = text.encode("ascii", "surrogateescape").decode("ascii", "replace")
            if out:
                # a space between plain text and an encoded word
                if last is None or last == "us-ascii":
                    if cs is not None and cs != "us-ascii" and out[-1] not in " \t":
                        out += " "
                elif (cs is None or cs == "us-ascii") and text[:1] not in (" ", "\t"):
                    out += " "
            out += text
            last = cs
        return out

    def __eq__(self, other: Any) -> bool:
        return other == str(self)

    def encode(self, splitchars: str = ";, \t", maxlinelen: Any = None, linesep: str = "\n") -> str:
        most: int = self._max if maxlinelen is None else maxlinelen
        if most == 0:
            most = 1000000
        lines: list = []
        cur: list = []          # [space, word] of the line in work
        room = most - self._head
        last: Any = None
        for text, cs in self._chunks:
            plain = cs is None or cs == "us-ascii"
            space = ""
            if last is not None and (not last or not plain):
                space = " "
            if plain:
                rows: list = text.splitlines()
                for r in range(len(rows)):
                    row: str = rows[r]
                    if r > 0:
                        lines.append(_join(cur))
                        cur = []
                        room = most
                    ps: list = re.split(r"([ \t]+)", row)
                    # word, space, word ...
                    k = 0
                    while k < len(ps):
                        sp = ps[k - 1] if k > 0 else ""
                        if k == 0 and space and ps[0]:
                            sp = space
                        if ps[k] or sp:
                            cur.append([sp, ps[k]])
                            if ps[k] and _width(cur) > room:
                                rest: Any = self._break(cur, splitchars)
                                if rest is not None:
                                    lines.append(_join(cur))
                                    cur = rest
                                    room = most
                        k += 2
            else:
                left: str = text
                first = True
                while left or first:
                    sp = space if first else ""
                    n = len(left)
                    free = room - _width(cur) - len(sp)
                    w: str = encode_word(left, cs)
                    if len(w) > free:
                        # the longest piece that fits
                        lo = 0
                        hi = n
                        while lo < hi:
                            mid = (lo + hi + 1) // 2
                            if len(encode_word(left[:mid], cs)) <= free:
                                lo = mid
                            else:
                                hi = mid - 1
                        n = lo
                        if n == 0:
                            if not cur:
                                n = 1
                            else:
                                lines.append(_join(cur))
                                cur = []
                                room = most - len(self._ws)
                                space = ""
                                lines_ws = True
                                cur.append([self._ws, ""])
                                room = most
                                continue
                        w = encode_word(left[:n], cs)
                    cur.append([sp, w])
                    left = left[n:]
                    first = False
                    space = ""
                    if left:
                        lines.append(_join(cur))
                        cur = [[self._ws, ""]]
                        room = most
            last = plain
        lines.append(_join(cur))
        out = linesep.join(lines)
        if re.search(r"\n[^ \t]+:", out):
            raise HeaderParseError("header value appears to contain an embedded header: %r" % out)
        return out

    def _break(self, cur: list, splitchars: str) -> Any:
        """Take off the end of cur what goes on the next line."""
        for ch in splitchars:
            i = len(cur) - 1
            while i > 0:
                sp: str = cur[i][0]
                if (ch in " \t" and sp[:1] == ch) or (ch not in " \t" and sp and cur[i - 1][1][-1:] == ch):
                    rest = cur[i:]
                    del cur[i:]
                    return rest
                i -= 1
        return None


def _join(cur: list) -> str:
    return "".join([x[0] + x[1] for x in cur])


def _width(cur: list) -> int:
    return sum([len(x[0]) + len(x[1]) for x in cur])
