# SPDX-License-Identifier: 0BSD
# email.charset: how text in a character set travels in headers and bodies.
import base64
import binascii
from typing import Any

import email_errors as errors

__all__ = ["Charset", "add_alias", "add_charset", "add_codec"]

QP = 1
BASE64 = 2
SHORTEST = 3
DEFAULT_CHARSET = "us-ascii"

# name: (in a header, in a body, what it is sent as)
CHARSETS: Any = {
    "us-ascii": (None, None, None),
    "big5": (BASE64, BASE64, None),
    "gb2312": (BASE64, BASE64, None),
    "euc-jp": (BASE64, None, "iso-2022-jp"),
    "shift_jis": (BASE64, None, "iso-2022-jp"),
    "iso-2022-jp": (BASE64, None, None),
    "koi8-r": (BASE64, BASE64, None),
    "utf-8": (SHORTEST, BASE64, "utf-8"),
}
for _n in ("iso-8859-1", "iso-8859-2", "iso-8859-3", "iso-8859-4", "iso-8859-9", "iso-8859-10",
           "iso-8859-13", "iso-8859-14", "iso-8859-15", "iso-8859-16", "windows-1252", "viscii"):
    CHARSETS[_n] = (QP, QP, None)

ALIASES: Any = {
    "latin_1": "iso-8859-1", "latin-1": "iso-8859-1", "latin_2": "iso-8859-2", "latin-2": "iso-8859-2",
    "latin_3": "iso-8859-3", "latin-3": "iso-8859-3", "latin_4": "iso-8859-4", "latin-4": "iso-8859-4",
    "latin_5": "iso-8859-9", "latin-5": "iso-8859-9", "latin_6": "iso-8859-10", "latin-6": "iso-8859-10",
    "latin_7": "iso-8859-13", "latin-7": "iso-8859-13", "latin_8": "iso-8859-14", "latin-8": "iso-8859-14",
    "latin_9": "iso-8859-15", "latin-9": "iso-8859-15", "latin_10": "iso-8859-16", "latin-10": "iso-8859-16",
    "cp949": "ks_c_5601-1987", "euc_jp": "euc-jp", "euc_kr": "euc-kr", "ascii": "us-ascii",
}

CODEC_MAP: Any = {"gb2312": "eucgb2312_cn", "big5": "big5_tw", "us-ascii": None}


def add_charset(charset: str, header_enc: Any = None, body_enc: Any = None, output_charset: Any = None) -> None:
    if body_enc == SHORTEST:
        raise ValueError("SHORTEST not allowed for body_enc")
    CHARSETS[charset] = (header_enc, body_enc, output_charset)


def add_alias(alias: str, canonical: str) -> None:
    ALIASES[alias] = canonical


def add_codec(charset: str, codecname: str) -> None:
    CODEC_MAP[charset] = codecname


def quoted_printable(raw: bytes, most: int = 76, eol: str = "\n") -> str:
    """The body as quoted-printable, lines of `most` at most."""
    out: list = []
    for line in raw.decode("latin-1").split("\n"):
        cr = line.endswith("\r")
        if cr:
            line = line[:-1]
        row = ""
        done = ""
        n = len(line)
        for i in range(n):
            c = line[i]
            if c == "=" or c > "~" or (c < " " and c != "\t") or (c in " \t" and i == n - 1):
                c = "=%02X" % ord(c)
            if len(row) + len(c) > (most if i == n - 1 else most - 1):
                done += row + "=" + eol
                row = ""
            row += c
        out.append(done + row + ("\r" if cr else ""))
    return "\n".join(out)


class Charset:
    def __init__(self, input_charset: Any = DEFAULT_CHARSET):
        name: Any = input_charset
        if isinstance(name, bytes):
            name = name.decode("ascii")
        try:
            name.encode("ascii")
        except UnicodeError:
            raise errors.CharsetError(name)
        name = name.lower()
        self.input_charset: Any = ALIASES.get(name, name)
        henc, benc, conv = CHARSETS.get(self.input_charset, (SHORTEST, BASE64, None))
        if not conv:
            conv = self.input_charset
        self.header_encoding: Any = henc
        self.body_encoding: Any = benc
        self.output_charset: Any = ALIASES.get(conv, conv)
        self.input_codec: Any = CODEC_MAP.get(self.input_charset, self.input_charset)
        self.output_codec: Any = CODEC_MAP.get(self.output_charset, self.output_charset)

    def __repr__(self) -> str:
        return self.input_charset.lower()

    def __str__(self) -> str:
        return self.input_charset.lower()

    def __eq__(self, other: Any) -> bool:
        return str(self) == str(other).lower()


    def get_output_charset(self) -> Any:
        return self.output_charset or self.input_charset

    def get_body_encoding(self) -> Any:
        """The name for Content-Transfer-Encoding, or a function that is given the message."""
        if self.body_encoding == QP:
            return "quoted-printable"
        if self.body_encoding == BASE64:
            return "base64"
        from email.encoders import encode_7or8bit
        return encode_7or8bit

    def header_encode(self, string: str) -> Any:
        from email.header import encode_word
        if self.header_encoding is None:
            return string
        return encode_word(string, self.output_codec or "us-ascii")

    def body_encode(self, string: Any) -> Any:
        if not string:
            return string
        raw: Any = string
        if self.body_encoding == BASE64:
            if isinstance(raw, str):
                raw = raw.encode(self.output_charset)
            return base64.encodebytes(raw).decode("ascii")
        if self.body_encoding == QP:
            if isinstance(raw, str):
                raw = raw.encode(self.output_charset)
            return quoted_printable(raw)
        if isinstance(raw, str):
            raw = raw.encode(self.output_charset).decode("ascii")
        return raw
