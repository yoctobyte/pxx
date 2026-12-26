# SPDX-License-Identifier: 0BSD
"""codecs: encodings by name, a piece at a time, and over streams.

The text encodings are the ones str.encode() has here; UTF-7 and the Asian
multi-byte sets are not among them, nor are the zlib, bz2, quopri and uu
codecs, whose modules a program would then carry unasked."""
from typing import Any
import binascii as _binascii
import io as _io
import _pxxcodec
import _pxxattr

BOM_UTF8 = b"\xef\xbb\xbf"
BOM_LE = BOM_UTF16_LE = b"\xff\xfe"
BOM_BE = BOM_UTF16_BE = b"\xfe\xff"
BOM_UTF32_LE = b"\xff\xfe\x00\x00"
BOM_UTF32_BE = b"\x00\x00\xfe\xff"
BOM = BOM_UTF16 = BOM_UTF16_LE
BOM_UTF32 = BOM_UTF32_LE
BOM32_LE = BOM_UTF16_LE
BOM32_BE = BOM_UTF16_BE
BOM64_LE = BOM_UTF32_LE
BOM64_BE = BOM_UTF32_BE

_HANDLERS: dict = {}
_CODECS: dict = {}
_SEARCH: list = []


# -- error handlers --------------------------------------------------------


def _not_error(e: Any) -> Any:
    return TypeError("don't know how to handle " + type(e).__name__ + " in error callback")


def strict_errors(e):
    if isinstance(e, BaseException):
        raise e
    raise TypeError("codec must pass exception instance")


def ignore_errors(e):
    if not isinstance(e, UnicodeError):
        raise _not_error(e)
    return ("", e.end)


def replace_errors(e):
    if isinstance(e, UnicodeEncodeError):
        return ("?" * (e.end - e.start), e.end)
    if isinstance(e, UnicodeDecodeError):
        return ("\ufffd", e.end)
    raise _not_error(e)


def _escaped(n: int) -> str:
    if n < 256:
        return "\\x" + format(n, "02x")
    if n < 65536:
        return "\\u" + format(n, "04x")
    return "\\U" + format(n, "08x")


def backslashreplace_errors(e):
    if isinstance(e, UnicodeDecodeError):
        return ("".join(["\\x" + format(b, "02x") for b in e.object[e.start:e.end]]), e.end)
    if isinstance(e, UnicodeEncodeError):
        return ("".join([_escaped(ord(c)) for c in e.object[e.start:e.end]]), e.end)
    raise _not_error(e)


def xmlcharrefreplace_errors(e):
    if isinstance(e, UnicodeEncodeError):
        return ("".join(["&#" + str(ord(c)) + ";" for c in e.object[e.start:e.end]]), e.end)
    raise _not_error(e)


def _surrogateescape(e):
    if isinstance(e, UnicodeEncodeError):
        out = bytearray()
        for c in e.object[e.start:e.end]:
            if not 0xdc80 <= ord(c) <= 0xdcff:
                raise e
            out.append(ord(c) - 0xdc00)
        return (bytes(out), e.end)
    if isinstance(e, UnicodeDecodeError):
        return (e.object[e.start:e.end].decode("ascii", "surrogateescape"), e.end)
    raise _not_error(e)


_OWN: dict = {"strict": strict_errors, "ignore": ignore_errors, "replace": replace_errors,
              "backslashreplace": backslashreplace_errors,
              "xmlcharrefreplace": xmlcharrefreplace_errors, "surrogateescape": _surrogateescape}


def register_error(errors, handler):
    """handler(exception) answers (what to put there, where to go on)."""
    if not callable(handler):
        raise TypeError("handler must be callable")
    _HANDLERS[errors] = handler


def lookup_error(errors):
    if errors in _HANDLERS:
        return _HANDLERS[errors]
    if errors in _OWN:
        return _OWN[errors]
    raise LookupError("unknown error handler name '" + str(errors) + "'")


def _place(answer: Any, size: int, what: str) -> int:
    if type(answer) is not tuple or len(answer) != 2:
        raise TypeError(what + " error handler must return (str, int) tuple")
    at: int = answer[1]
    if at < 0:
        at = at + size
    if at < 0 or at > size:
        raise IndexError("position " + str(answer[1]) + " from error handler out of bounds")
    return at


def _asked(encoding: Any, way: str) -> Any:
    """The codec when str.encode() does not have it itself, else None."""
    c: Any = lookup(encoding)
    if not c._is_text_encoding:
        raise LookupError("%r is not a text encoding; use codecs.%s() to handle arbitrary codecs" % (encoding, way))
    return None if encoding.lower().replace(" ", "_").replace("-", "_").replace("_", "-") in _ALIAS else c


def _encode_with(text: Any, encoding: Any, errors: Any) -> Any:
    """str.encode() with a registered handler, or a codec of this module."""
    c: Any = _asked(encoding, "encode")
    if c is not None:
        enc: Any = c.encode
        got: Any = enc(text, errors)
        if type(got) is not tuple or len(got) != 2:
            raise TypeError("encoder must return a tuple (object, integer)")
        if not isinstance(got[0], bytes):
            raise TypeError("%r encoder returned %r instead of 'bytes'; use codecs.encode() to encode to arbitrary types"
                            % (encoding, type(got[0]).__name__))
        return got[0]
    handler: Any = lookup_error(errors)
    s: str = text
    out: Any = b""
    at = 0
    while True:
        try:
            # as one, so that a byte order mark comes once
            if at == 0:
                return s.encode(encoding)
            return out + s[at:].encode(encoding)
        except UnicodeEncodeError as e:
            whole = UnicodeEncodeError(e.encoding, s, at + e.start, at + e.end, e.reason)
            answer: Any = handler(whole)
            to = _place(answer, len(s), "encoding")
            out = out + s[at:at + e.start].encode(encoding)
            put: Any = answer[0]
            out = out + (put if isinstance(put, bytes) else put.encode(encoding))
            at = to
            if at >= len(s):
                return out


def _decode_with(data: Any, encoding: Any, errors: Any) -> Any:
    """bytes.decode() with a registered handler, or a codec of this module."""
    c: Any = _asked(encoding, "decode")
    if c is not None:
        dec: Any = c.decode
        got: Any = dec(bytes(data), errors)
        if type(got) is not tuple or len(got) != 2:
            raise TypeError("decoder must return a tuple (object,integer)")
        if not isinstance(got[0], str):
            raise TypeError("%r decoder returned %r instead of 'str'; use codecs.decode() to decode to arbitrary types"
                            % (encoding, type(got[0]).__name__))
        return got[0]
    handler: Any = lookup_error(errors)
    b = bytes(data)
    out = ""
    at = 0
    while True:
        try:
            return out + b[at:].decode(encoding)
        except UnicodeDecodeError as e:
            whole = UnicodeDecodeError(e.encoding, b, at + e.start, at + e.end, e.reason)
            answer: Any = handler(whole)
            to = _place(answer, len(b), "decoding")
            out = out + b[at:at + e.start].decode(encoding) + answer[0]
            at = to
            if at >= len(b):
                return out


# -- what a codec is -------------------------------------------------------


class CodecInfo:
    """What lookup() answers: encode, decode, streamreader and streamwriter,
    in that order as a sequence, and by name."""

    def __init__(self, encode=None, decode=None, streamreader=None, streamwriter=None,
                 incrementalencoder=None, incrementaldecoder=None, name=None, *,
                 _is_text_encoding=None):
        self.name: Any = name
        self.encode: Any = encode
        self.decode: Any = decode
        self.incrementalencoder: Any = incrementalencoder
        self.incrementaldecoder: Any = incrementaldecoder
        self.streamwriter: Any = streamwriter
        self.streamreader: Any = streamreader
        self._is_text_encoding = _is_text_encoding is not False

    def _four(self) -> Any:
        return (self.encode, self.decode, self.streamreader, self.streamwriter)

    def __iter__(self):
        return iter(self._four())

    def __getitem__(self, i):
        return self._four()[i]

    def __len__(self):
        return 4

    def __repr__(self):
        return "<codecs.CodecInfo object for encoding " + str(self.name) + " at " + \
            hex(id(self)) + ">"


class Codec:
    """The base of stateless codecs."""

    def encode(self, input, errors="strict"):
        raise NotImplementedError

    def decode(self, input, errors="strict"):
        raise NotImplementedError


class IncrementalEncoder:
    def __init__(self, errors="strict"):
        self.errors: Any = errors
        self.buffer: Any = ""

    def encode(self, input, final=False):
        raise NotImplementedError

    def reset(self):
        pass

    def getstate(self):
        return 0

    def setstate(self, state):
        pass


class BufferedIncrementalEncoder(IncrementalEncoder):
    def __init__(self, errors="strict"):
        IncrementalEncoder.__init__(self, errors)
        self.buffer = ""

    def _buffer_encode(self, input, errors, final):
        raise NotImplementedError

    def encode(self, input, final=False):
        data = self.buffer + input
        result, consumed = self._buffer_encode(data, self.errors, final)
        self.buffer = data[consumed:]
        return result

    def reset(self):
        self.buffer = ""

    def getstate(self):
        return self.buffer or 0

    def setstate(self, state):
        self.buffer = state or ""


class IncrementalDecoder:
    def __init__(self, errors="strict"):
        self.errors: Any = errors

    def decode(self, input, final=False):
        raise NotImplementedError

    def reset(self):
        pass

    def getstate(self):
        return (b"", 0)

    def setstate(self, state):
        pass


class BufferedIncrementalDecoder(IncrementalDecoder):
    def __init__(self, errors="strict"):
        IncrementalDecoder.__init__(self, errors)
        self.buffer: Any = b""

    def _buffer_decode(self, input, errors, final):
        raise NotImplementedError

    def decode(self, input, final=False):
        data: Any = self.buffer + input
        result, consumed = self._buffer_decode(data, self.errors, final)
        self.buffer = data[consumed:]
        return result

    def reset(self):
        self.buffer = b""

    def getstate(self):
        return (self.buffer, 0)

    def setstate(self, state):
        self.buffer = state[0]


class StreamWriter(Codec):
    def __init__(self, stream, errors="strict"):
        self.stream: Any = stream
        self.errors: Any = errors

    def write(self, object):
        data, consumed = self.encode(object, self.errors)
        self.stream.write(data)

    def writelines(self, list):
        self.write("".join(list))

    def reset(self):
        pass

    def seek(self, offset, whence=0):
        self.stream.seek(offset, whence)
        if whence == 0 and offset == 0:
            self.reset()

    def __getattr__(self, name):
        return _pxxattr.attr(self.stream, name)

    def __enter__(self):
        return self

    def __exit__(self, type, value, tb):
        self.stream.close()


class StreamReader(Codec):
    def __init__(self, stream, errors="strict"):
        self.stream: Any = stream
        self.errors: Any = errors
        self.bytebuffer: Any = b""
        self.charbuffer: Any = ""

    def _fill(self, size: int) -> bool:
        """Reads and decodes some more; False at the end of the stream."""
        new: Any = self.stream.read() if size < 0 else self.stream.read(size)
        data: Any = self.bytebuffer + new
        if not data:
            return False
        text, consumed = self.decode(data, self.errors)
        self.bytebuffer = data[consumed:]
        self.charbuffer = self.charbuffer + text
        return len(new) > 0

    def read(self, size=-1, chars=-1, firstline=False):
        while True:
            if chars >= 0 and len(self.charbuffer) >= chars:
                break
            if chars < 0 and size >= 0 and len(self.charbuffer) > 0:
                break
            if not self._fill(size if size > 0 or chars < 0 else 72) or size < 0 and chars < 0:
                break
        text: Any = self.charbuffer
        if chars >= 0:
            self.charbuffer = text[chars:]
            return text[:chars]
        self.charbuffer = text[:0]
        return text

    def readline(self, size=None, keepends=True):
        more = True
        while True:
            lines: Any = self.charbuffer.splitlines(True)
            if len(lines) > 1 or lines and lines[0][-1:] in ("\n", "\x85", "\u2028", "\u2029") \
                    or not more:
                break
            more = self._fill(72 if size is None else size)
        if not lines:
            return self.charbuffer
        line = lines[0]
        self.charbuffer = self.charbuffer[len(line):]
        return line if keepends else line.splitlines(False)[0]

    def readlines(self, sizehint=None, keepends=True):
        return self.read().splitlines(keepends)

    def reset(self):
        self.bytebuffer = b""
        self.charbuffer = ""

    def seek(self, offset, whence=0):
        self.stream.seek(offset, whence)
        self.reset()

    def __next__(self):
        line = self.readline()
        if line:
            return line
        raise StopIteration

    def __iter__(self):
        return self

    def __getattr__(self, name):
        return _pxxattr.attr(self.stream, name)

    def __enter__(self):
        return self

    def __exit__(self, type, value, tb):
        self.stream.close()


class StreamReaderWriter:
    encoding = "unknown"

    def __init__(self, stream, Reader, Writer, errors="strict"):
        self.stream: Any = stream
        self.reader: Any = Reader(stream, errors)
        self.writer: Any = Writer(stream, errors)
        self.errors: Any = errors

    def read(self, size=-1):
        return self.reader.read(size)

    def readline(self, size=None, keepends=True):
        return self.reader.readline(size, keepends)

    def readlines(self, sizehint=None):
        return self.reader.readlines(sizehint)

    def __next__(self):
        return next(self.reader)

    def __iter__(self):
        return self

    def write(self, data):
        return self.writer.write(data)

    def writelines(self, list):
        return self.writer.writelines(list)

    def reset(self):
        self.reader.reset()
        self.writer.reset()

    def seek(self, offset, whence=0):
        self.stream.seek(offset, whence)
        self.reader.reset()
        if whence == 0 and offset == 0:
            self.writer.reset()

    def __getattr__(self, name):
        return _pxxattr.attr(self.stream, name)

    def __enter__(self):
        return self

    def __exit__(self, type, value, tb):
        self.stream.close()


class StreamRecoder:
    """A byte stream in one encoding over a byte stream in another."""
    data_encoding = "unknown"
    file_encoding = "unknown"

    def __init__(self, stream, encode, decode, Reader, Writer, errors="strict"):
        self.stream: Any = stream
        self.encode: Any = encode
        self.decode: Any = decode
        self.reader: Any = Reader(stream, errors)
        self.writer: Any = Writer(stream, errors)
        self.errors: Any = errors

    def read(self, size=-1):
        return self.encode(self.reader.read(size), self.errors)[0]

    def readline(self, size=None):
        return self.encode(self.reader.readline() if size is None else self.reader.readline(size),
                           self.errors)[0]

    def readlines(self, sizehint=None):
        return self.encode(self.reader.read(), self.errors)[0].splitlines(True)

    def __next__(self):
        return self.encode(next(self.reader), self.errors)[0]

    def __iter__(self):
        return self

    def write(self, data):
        return self.writer.write(self.decode(data, self.errors)[0])

    def writelines(self, list):
        return self.writer.write(self.decode(b"".join(list), self.errors)[0])

    def reset(self):
        self.reader.reset()
        self.writer.reset()

    def seek(self, offset, whence=0):
        self.reader.seek(offset, whence)
        self.writer.seek(offset, whence)

    def __getattr__(self, name):
        return _pxxattr.attr(self.stream, name)

    def __enter__(self):
        return self

    def __exit__(self, type, value, tb):
        self.stream.close()


# -- the text encodings ----------------------------------------------------

_NAMES: dict = {
    "utf-8": "utf-8 utf8 u8 utf utf8-ucs2 utf8-ucs4 cp65001", "utf-8-sig": "utf-8-sig utf8-sig",
    "ascii": "ascii us-ascii 646 ansi-x3.4-1968 cp367 ibm367 iso646-us us",
    "iso8859-1": "iso8859-1 latin-1 latin1 iso-8859-1 8859 cp819 latin l1 ibm819",
    "utf-16": "utf-16 utf16 u16", "utf-16-le": "utf-16-le utf-16le utf16le unicodelittleunmarked",
    "utf-16-be": "utf-16-be utf-16be utf16be unicodebigunmarked",
    "utf-32": "utf-32 utf32 u32", "utf-32-le": "utf-32-le utf-32le utf32le",
    "utf-32-be": "utf-32-be utf-32be utf32be",
    "unicode-escape": "unicode-escape unicodeescape",
    "raw-unicode-escape": "raw-unicode-escape rawunicodeescape",
    "cp437": "cp437 437 ibm437", "cp850": "cp850 850 ibm850", "cp852": "cp852 852 ibm852",
    "cp866": "cp866 866 ibm866", "cp1250": "cp1250 1250 windows-1250",
    "cp1251": "cp1251 1251 windows-1251", "cp1252": "cp1252 1252 windows-1252",
    "cp1253": "cp1253 1253 windows-1253", "cp1254": "cp1254 1254 windows-1254",
    "iso8859-2": "iso8859-2 iso-8859-2 latin2 l2", "iso8859-5": "iso8859-5 iso-8859-5 cyrillic",
    "iso8859-7": "iso8859-7 iso-8859-7 greek greek8",
    "iso8859-9": "iso8859-9 iso-8859-9 latin5 l5",
    "iso8859-15": "iso8859-15 iso-8859-15 latin9 l9", "koi8-r": "koi8-r cskoi8r",
    "mac-roman": "mac-roman macroman macintosh",
}
_ALIAS: dict = {}


def _whole(name: str, b: Any) -> int:
    """How many of these bytes are whole characters."""
    n = len(b)
    if name == "utf-8":
        k = 1
        while k <= 3 and k <= n:
            c = b[n - k]
            if c >= 0xc0:
                need = 2 if c < 0xe0 else 3 if c < 0xf0 else 4
                if need > k and c < 0xf5 and c > 0xc1 and _begins(b[n - k:]):
                    return n - k
                return n
            if c < 0x80:
                return n
            k = k + 1
        return n
    if name.startswith("utf-16"):
        n = n - n % 2
        if n >= 2:
            hi = b[n - 2] if name == "utf-16-be" else b[n - 1]
            if 0xd8 <= hi < 0xdc:
                n = n - 2
        return n
    if name.startswith("utf-32"):
        return n - n % 4
    return n


def _begins(b: Any) -> bool:
    """Whether a character of UTF-8 can begin like this."""
    if len(b) < 2:
        return True
    c = b[0]
    d = b[1]
    return not (c == 0xe0 and d < 0xa0 or c == 0xed and d > 0x9f or c == 0xf0 and d < 0x90 or
                c == 0xf4 and d > 0x8f)


class _Text:
    """One text encoding, stateless."""

    def __init__(self, name: str):
        self.name: str = name

    def encode(self, input, errors="strict"):
        if not isinstance(input, str):
            raise TypeError("encode() argument 1 must be str, not " + type(input).__name__)
        s: str = input
        return (s.encode(self.name, errors), len(s))

    def decode(self, input, errors="strict"):
        b = bytes(input)
        return (b.decode(self.name, errors), len(b))


class _TextEncoder(IncrementalEncoder):
    def __init__(self, name: str, errors: Any):
        IncrementalEncoder.__init__(self, errors)
        self.codec: str = name
        self.begun: bool = False

    def encode(self, input, final=False):
        name = self.codec
        if self.begun:
            if name == "utf-16" or name == "utf-32":
                name = name + "-le"
            elif name == "utf-8-sig":
                name = "utf-8"
        s: str = input
        if s != "" or name == "utf-16" or name == "utf-32":
            self.begun = True
        return s.encode(name, self.errors)

    def reset(self):
        self.begun = False

    def getstate(self):
        if self.codec in ("utf-16", "utf-32"):
            return 0 if self.begun else 2
        return 0 if self.begun or self.codec != "utf-8-sig" else 1

    def setstate(self, state):
        self.begun = state == 0


class _TextDecoder(BufferedIncrementalDecoder):
    def __init__(self, name: str, errors: Any):
        BufferedIncrementalDecoder.__init__(self, errors)
        self.codec: str = name
        self.now: str = name        # the byte order once it is known

    def _buffer_decode(self, input, errors, final):
        b: Any = input
        skip = 0
        if self.now in ("utf-16", "utf-32", "utf-8-sig"):
            marks = {"utf-16": ((BOM_UTF16_LE, "utf-16-le"), (BOM_UTF16_BE, "utf-16-be")),
                     "utf-32": ((BOM_UTF32_LE, "utf-32-le"), (BOM_UTF32_BE, "utf-32-be")),
                     "utf-8-sig": ((BOM_UTF8, "utf-8"),)}[self.now]
            size = len(marks[0][0])
            if len(b) < size and not final and \
                    (self.now != "utf-8-sig" or BOM_UTF8.startswith(b)):
                return ("", 0)
            to = {"utf-16": "utf-16-le", "utf-32": "utf-32-le", "utf-8-sig": "utf-8"}[self.now]
            for mark, name in marks:
                if b.startswith(mark):
                    skip = size
                    to = name
            if len(b):
                self.now = to
            b = b[skip:]
        n = len(b) if final else _whole(self.now, b)
        return (b[:n].decode(self.now, errors), skip + n)

    def reset(self):
        self.buffer = b""
        self.now = self.codec


class _TextWriter(StreamWriter):
    def __init__(self, name: str, stream: Any, errors: Any):
        StreamWriter.__init__(self, stream, errors)
        self.part = _TextEncoder(name, errors)

    def encode(self, input, errors="strict"):
        self.part.errors = errors
        return (self.part.encode(input), len(input))

    def reset(self):
        self.part.reset()


class _TextReader(StreamReader):
    def __init__(self, name: str, stream: Any, errors: Any):
        StreamReader.__init__(self, stream, errors)
        self.part = _TextDecoder(name, errors)

    def decode(self, input, errors="strict"):
        return self.part._buffer_decode(input, errors, False)

    def reset(self):
        StreamReader.reset(self)
        self.part.reset()


class _Makes:
    """The incremental and stream classes of one text encoding."""

    def __init__(self, name: str, what: int):
        self.name: str = name
        self.what: int = what

    def __call__(self, *args, errors="strict"):
        a: list = list(args)
        if self.what < 2:
            if a:
                errors = a[0]
            return _TextEncoder(self.name, errors) if self.what == 0 else \
                _TextDecoder(self.name, errors)
        if len(a) > 1:
            errors = a[1]
        return _TextReader(self.name, a[0], errors) if self.what == 2 else \
            _TextWriter(self.name, a[0], errors)


# -- the others ------------------------------------------------------------


class _Hex(Codec):
    def encode(self, input, errors="strict"):
        return (_binascii.hexlify(input), len(input))

    def decode(self, input, errors="strict"):
        return (_binascii.unhexlify(input), len(input))


class _Base64(Codec):
    def encode(self, input, errors="strict"):
        b = bytes(input)
        parts = [_binascii.b2a_base64(b[i:i + 57]) for i in range(0, len(b), 57)]
        return (b"".join(parts), len(b))

    def decode(self, input, errors="strict"):
        return (_binascii.a2b_base64(input), len(input))


def _rot(s: Any) -> str:
    out: list = []
    for c in s:
        n = ord(c)
        if 65 <= n <= 90:
            c = chr((n - 65 + 13) % 26 + 65)
        elif 97 <= n <= 122:
            c = chr((n - 97 + 13) % 26 + 97)
        out.append(c)
    return "".join(out)


class _RotPart(IncrementalEncoder):
    def encode(self, input, final=False):
        return _rot(input)

    def decode(self, input, final=False):
        return _rot(input)


class _Rot13(Codec):
    def encode(self, input, errors="strict"):
        return (_rot(input), len(input))

    def decode(self, input, errors="strict"):
        return (_rot(input), len(input))


def _adapt(delta: int, count: int, first: bool) -> int:
    delta = delta // 700 if first else delta // 2
    delta = delta + delta // count
    k = 0
    while delta > 455:
        delta = delta // 35
        k = k + 36
    return k + 36 * delta // (delta + 38)


def _puny(s: str) -> str:
    """RFC 3492"""
    codes = [ord(c) for c in s]
    out = "".join([c for c in s if ord(c) < 128])
    done = basic = len(out)
    if basic:
        out = out + "-"
    n = 128
    delta = 0
    bias = 72
    while done < len(codes):
        m = min([c for c in codes if c >= n])
        delta = delta + (m - n) * (done + 1)
        n = m
        for c in codes:
            if c < n:
                delta = delta + 1
            elif c == n:
                q = delta
                k = 36
                while True:
                    t = 1 if k <= bias else 26 if k >= bias + 26 else k - bias
                    if q < t:
                        break
                    d = t + (q - t) % (36 - t)
                    out = out + "abcdefghijklmnopqrstuvwxyz0123456789"[d]
                    q = (q - t) // (36 - t)
                    k = k + 36
                out = out + "abcdefghijklmnopqrstuvwxyz0123456789"[q]
                bias = _adapt(delta, done + 1, done == basic)
                delta = 0
                done = done + 1
        delta = delta + 1
        n = n + 1
    return out


def _unpuny(s: str) -> str:
    cut = s.rfind("-")
    out = [c for c in s[:cut]] if cut > 0 else []
    i = 0
    n = 128
    bias = 72
    at = cut + 1 if cut >= 0 else 0
    while at < len(s):
        old = i
        w = 1
        k = 36
        while True:
            if at >= len(s):
                raise UnicodeError("incomplete punicode string")
            d = "abcdefghijklmnopqrstuvwxyz0123456789".find(s[at].lower())
            if d < 0:
                raise UnicodeError("Invalid extended code point '" + s[at] + "'")
            at = at + 1
            i = i + d * w
            t = 1 if k <= bias else 26 if k >= bias + 26 else k - bias
            if d < t:
                break
            w = w * (36 - t)
            k = k + 36
        size = len(out) + 1
        bias = _adapt(i - old, size, old == 0)
        n = n + i // size
        i = i % size
        if n > 0x10ffff:
            raise UnicodeError("Invalid character U+" + format(n, "x"))
        out.insert(i, chr(n))
        i = i + 1
    return "".join(out)


class _Punycode(Codec):
    def encode(self, input, errors="strict"):
        return (_puny(input).encode("ascii"), len(input))

    def decode(self, input, errors="strict"):
        return (_unpuny(bytes(input).decode("ascii")), len(input))


class _Idna(Codec):
    """Host names; upper case folds, other preparation is not done."""

    def encode(self, input, errors="strict"):
        s: str = input
        if not s:
            return (b"", 0)
        for dot in "\u3002\uff0e\uff61":
            s = s.replace(dot, ".")
        out: list = []
        labels = s.split(".")
        for i, label in enumerate(labels):
            if not label:
                if i == len(labels) - 1:
                    out.append(b"")
                    continue
                raise UnicodeEncodeError("idna", s, 0, 1, "label empty")
            b: Any = label.encode("ascii") if label.isascii() else \
                b"xn--" + _puny(label.casefold()).encode("ascii")
            if len(b) > 63:
                raise UnicodeEncodeError("idna", s, 0, len(s), "label too long")
            out.append(b)
        return (b".".join(out), len(s))

    def decode(self, input, errors="strict"):
        s = bytes(input).decode("ascii")
        out: list = []
        for label in s.split("."):
            if label[:4].lower() == "xn--":
                out.append(_unpuny(label[4:]))
            else:
                out.append(label)
        return (".".join(out), len(s))


_B64 = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/"
_DIRECT = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789'(),-./:? \t\n\r!\"#$%&*;<=>@[]^_`{|}"


class _Utf7:
    def encode(self, input, errors="strict"):
        s: str = input
        out: list = []
        i = 0
        while i < len(s):
            c = s[i]
            if c in _DIRECT:
                out.append(c)
                i += 1
            elif c == "+":
                out.append("+-")
                i += 1
            else:
                j = i
                while j < len(s) and s[j] not in _DIRECT and (s[j] != "+" or j > i):
                    j += 1
                raw = s[i:j].encode("utf-16-be", "surrogatepass")
                n = 0
                bits = 0
                out.append("+")
                for b in raw:
                    n = (n << 8) | b
                    bits += 8
                    while bits >= 6:
                        bits -= 6
                        out.append(_B64[(n >> bits) & 63])
                    n = n & 63
                if bits:
                    out.append(_B64[(n << (6 - bits)) & 63])
                if j >= len(s) or s[j] in _B64 or s[j] == "-":
                    out.append("-")
                i = j
        return ("".join(out).encode("ascii"), len(s))

    def decode(self, input, errors="strict"):
        b = bytes(input)
        out: list = []
        i = 0
        while i < len(b):
            if b[i] != 43:
                if b[i] > 127:
                    if errors == "strict":
                        raise UnicodeDecodeError("utf7", b, i, i + 1, "unexpected special character")
                    if errors == "replace":
                        out.append("\ufffd")
                else:
                    out.append(chr(b[i]))
                i += 1
                continue
            j = i + 1
            if j < len(b) and b[j] == 45:
                out.append("+")
                i = j + 1
                continue
            raw = bytearray()
            n = 0
            bits = 0
            while j < len(b):
                k = _B64.find(chr(b[j]))
                if k < 0:
                    break
                n = (n << 6) | k
                bits += 6
                if bits >= 8:
                    bits -= 8
                    raw.append((n >> bits) & 255)
                    n = n & ((1 << bits) - 1)
                j += 1
            out.append(bytes(raw[:len(raw) // 2 * 2]).decode("utf-16-be", "replace" if errors != "strict" else errors))
            if j < len(b) and b[j] == 45:
                j += 1
            elif j >= len(b) and errors == "strict":
                raise UnicodeDecodeError("utf7", b, i, len(b), "unterminated shift sequence")
            i = j
        return ("".join(out), len(b))


# -- the registry ----------------------------------------------------------


def register(search_function):
    if not callable(search_function):
        raise TypeError("argument must be callable")
    _SEARCH.append(search_function)


def unregister(search_function):
    if search_function in _SEARCH:
        _SEARCH.remove(search_function)
        _CODECS.clear()


def _own(norm: str) -> Any:
    key = norm.replace("_", "-")
    if not _ALIAS:
        for name, all in _NAMES.items():
            for a in all.split(" "):
                _ALIAS[a] = name
    if key in _ALIAS:
        name = _ALIAS[key]
        t = _Text(name)
        return CodecInfo(t.encode, t.decode, _Makes(name, 2), _Makes(name, 3), _Makes(name, 0),
                         _Makes(name, 1), name)
    c: Any = None
    if key in ("rot13", "rot-13"):
        c = _Rot13()
        return CodecInfo(c.encode, c.decode, None, None, _RotPart, _RotPart, "rot-13", _is_text_encoding=False)
    if key == "punycode":
        c = _Punycode()
        return CodecInfo(c.encode, c.decode, name="punycode")
    if key in ("utf-7", "utf7", "u7", "unicode-1-1-utf-7"):
        c = _Utf7()
        return CodecInfo(c.encode, c.decode, name="utf-7")
    if key == "idna":
        c = _Idna()
        return CodecInfo(c.encode, c.decode, name="idna")
    if key in ("hex", "hex-codec"):
        c = _Hex()
        return CodecInfo(c.encode, c.decode, name="hex", _is_text_encoding=False)
    if key in ("base64", "base-64", "base64-codec"):
        c = _Base64()
        return CodecInfo(c.encode, c.decode, name="base64", _is_text_encoding=False)
    return None


def lookup(encoding):
    norm: str = encoding.lower().replace(" ", "_").replace("-", "_")
    if norm in _CODECS:
        return _CODECS[norm]
    found: Any = _own(norm)
    if found is None:
        for f in _SEARCH:
            found = f(norm)
            if found is not None:
                break
    if found is None:
        raise LookupError("unknown encoding: " + encoding)
    _CODECS[norm] = found
    return found


def getencoder(encoding):
    return lookup(encoding).encode


def getdecoder(encoding):
    return lookup(encoding).decode


def getincrementalencoder(encoding):
    e: Any = lookup(encoding).incrementalencoder
    if e is None:
        raise LookupError(encoding)
    return e


def getincrementaldecoder(encoding):
    d: Any = lookup(encoding).incrementaldecoder
    if d is None:
        raise LookupError(encoding)
    return d


def getreader(encoding):
    return lookup(encoding).streamreader


def getwriter(encoding):
    return lookup(encoding).streamwriter


def encode(obj, encoding="utf-8", errors="strict"):
    return lookup(encoding).encode(obj, errors)[0]


def decode(obj, encoding="utf-8", errors="strict"):
    return lookup(encoding).decode(obj, errors)[0]


def iterencode(iterator, encoding, errors="strict", **kwargs):
    e: Any = getincrementalencoder(encoding)(errors)
    for part in iterator:
        out = e.encode(part)
        if out:
            yield out
    out = e.encode("", True)
    if out:
        yield out


def iterdecode(iterator, encoding, errors="strict", **kwargs):
    d: Any = getincrementaldecoder(encoding)(errors)
    for part in iterator:
        out = d.decode(part)
        if out:
            yield out
    out = d.decode(b"", True)
    if out:
        yield out


def open(filename, mode="r", encoding=None, errors="strict", buffering=-1):
    """A text file whose line ends are left alone."""
    if encoding is None:
        return _io.open(filename, mode, buffering)
    if "b" not in mode:
        mode = mode + "b"
    f: Any = _io.open(filename, mode, buffering)
    ci: Any = lookup(encoding)
    s = StreamReaderWriter(f, ci.streamreader, ci.streamwriter, errors)
    s.encoding = encoding
    return s


def EncodedFile(file, data_encoding, file_encoding=None, errors="strict"):
    if file_encoding is None:
        file_encoding = data_encoding
    d: Any = lookup(data_encoding)
    f: Any = lookup(file_encoding)
    s = StreamRecoder(file, d.encode, d.decode, f.streamreader, f.streamwriter, errors)
    s.data_encoding = data_encoding
    s.file_encoding = file_encoding
    return s


# -- one function per encoding ---------------------------------------------


def _part(name: str, data: Any, errors: Any, final: Any) -> Any:
    b = bytes(data)
    n = len(b) if final else _whole(name, b)
    return (b[:n].decode(name, errors or "strict"), n)


def _enc(name: str, s: Any, errors: Any) -> Any:
    return (s.encode(name, errors or "strict"), len(s))


def utf_8_encode(s, errors=None):
    return _enc("utf-8", s, errors)


def utf_8_decode(data, errors=None, final=False):
    return _part("utf-8", data, errors, final)


def ascii_encode(s, errors=None):
    return _enc("ascii", s, errors)


def ascii_decode(data, errors=None):
    return _part("ascii", data, errors, True)


def latin_1_encode(s, errors=None):
    return _enc("latin-1", s, errors)


def latin_1_decode(data, errors=None):
    return _part("latin-1", data, errors, True)


def utf_16_encode(s, errors=None, byteorder=0):
    return _enc(["utf-16", "utf-16-be", "utf-16-le"][byteorder and (2 if byteorder < 0 else 1)], s,
                errors)


def utf_16_le_encode(s, errors=None):
    return _enc("utf-16-le", s, errors)


def utf_16_be_encode(s, errors=None):
    return _enc("utf-16-be", s, errors)


def utf_16_decode(data, errors=None, final=False):
    return _TextDecoder("utf-16", errors)._buffer_decode(bytes(data), errors or "strict", final)


def utf_16_le_decode(data, errors=None, final=False):
    return _part("utf-16-le", data, errors, final)


def utf_16_be_decode(data, errors=None, final=False):
    return _part("utf-16-be", data, errors, final)


def utf_32_encode(s, errors=None, byteorder=0):
    return _enc(["utf-32", "utf-32-be", "utf-32-le"][byteorder and (2 if byteorder < 0 else 1)], s,
                errors)


def utf_32_le_encode(s, errors=None):
    return _enc("utf-32-le", s, errors)


def utf_32_be_encode(s, errors=None):
    return _enc("utf-32-be", s, errors)


def utf_32_decode(data, errors=None, final=False):
    return _TextDecoder("utf-32", errors)._buffer_decode(bytes(data), errors or "strict", final)


def utf_32_le_decode(data, errors=None, final=False):
    return _part("utf-32-le", data, errors, final)


def utf_32_be_decode(data, errors=None, final=False):
    return _part("utf-32-be", data, errors, final)


def unicode_escape_encode(s, errors=None):
    return _enc("unicode_escape", s, errors)


def unicode_escape_decode(data, errors=None, final=True):
    return _part("unicode_escape", data.encode() if isinstance(data, str) else data, errors, True)


def raw_unicode_escape_encode(s, errors=None):
    return _enc("raw_unicode_escape", s, errors)


def raw_unicode_escape_decode(data, errors=None, final=True):
    return _part("raw_unicode_escape", data.encode() if isinstance(data, str) else data, errors,
                 True)


def readbuffer_encode(data, errors=None):
    b: Any = data.encode() if isinstance(data, str) else bytes(data)
    return (b, len(b))


def escape_encode(data, errors=None):
    """The inside of the bytes literal."""
    out = ""
    for c in data:
        if c == 92 or c == 39:
            out = out + "\\" + chr(c)
        elif c == 9 or c == 10 or c == 13:
            out = out + {9: "\\t", 10: "\\n", 13: "\\r"}[c]
        elif c < 32 or c > 126:
            out = out + "\\x" + format(c, "02x")
        else:
            out = out + chr(c)
    return (out.encode("ascii"), len(data))


def escape_decode(data, errors=None):
    b: Any = data.encode() if isinstance(data, str) else bytes(data)
    out = bytearray()
    simple = {110: 10, 116: 9, 114: 13, 92: 92, 39: 39, 34: 34, 97: 7, 98: 8, 102: 12, 118: 11}
    i = 0
    n = len(b)
    while i < n:
        c = b[i]
        i = i + 1
        if c != 92:
            out.append(c)
            continue
        if i >= n:
            raise ValueError("Trailing \\ in string")
        c = b[i]
        i = i + 1
        if c == 10:
            continue
        if c in simple:
            out.append(simple[c])
        elif 48 <= c <= 55:
            v = c - 48
            k = 1
            while k < 3 and i < n and 48 <= b[i] <= 55:
                v = v * 8 + b[i] - 48
                i = i + 1
                k = k + 1
            out.append(v & 255)
        elif c == 120:
            two = b[i:i + 2].decode("latin-1")
            good = len(two) == 2
            for h in two:
                if h not in "0123456789abcdefABCDEF":
                    good = False
            if good:
                out.append(int(two, 16))
                i = i + 2
            elif not errors or errors == "strict":
                raise ValueError("invalid \\x escape at position " + str(i - 2))
            else:
                if errors == "replace":
                    out.append(63)
                elif errors != "ignore":
                    raise ValueError("decoding error; unknown error handling code: " + errors)
                if two[:1] in "0123456789abcdefABCDEF":
                    i = i + len(two[:1])
        else:
            out.append(92)
            out.append(c)
    return (bytes(out), n)


# -- tables of 256 ---------------------------------------------------------


def make_identity_dict(rng):
    return {i: i for i in rng}


def make_encoding_map(decoding_map):
    m: dict = {}
    for k, v in decoding_map.items():
        m[v] = k if v not in m else None
    return m


def charmap_build(map):
    """The way back of a decoding table: character number to byte."""
    m: dict = {}
    s: str = map
    i = 0
    for c in s:
        if c != "\ufffe":
            m[ord(c)] = i
        i = i + 1
    return m


def charmap_encode(input, errors=None, mapping=None):
    s: str = input
    how = errors or "strict"
    if mapping is None:
        return (s.encode("latin-1", how), len(s))
    m: Any = mapping
    out = bytearray()
    i = 0
    while i < len(s):
        v: Any = _mapped(m, ord(s[i]))
        if v is None:
            j = i + 1
            while j < len(s) and _mapped(m, ord(s[j])) is None:
                j = j + 1
            e = UnicodeEncodeError("charmap", s, i, j, "character maps to <undefined>")
            answer: Any = lookup_error(how)(e)
            to = _place(answer, len(s), "encoding")
            put: Any = answer[0]
            if isinstance(put, bytes):
                out.extend(put)
            else:
                for c in put:
                    w: Any = _mapped(m, ord(c))
                    if w is None:
                        raise e
                    _put(out, w)
            i = to
            continue
        _put(out, v)
        i = i + 1
    return (bytes(out), len(s))


def _put(out: Any, v: Any):
    if isinstance(v, int):
        if not 0 <= v < 256:
            raise TypeError("character mapping must be in range(256)")
        out.append(v)
    else:
        out.extend(v)


def _mapped(m: Any, n: int) -> Any:
    try:
        return m[n]
    except LookupError:
        return None


def charmap_decode(input, errors=None, mapping=None):
    b = bytes(input)
    how = errors or "strict"
    if mapping is None:
        return (b.decode("latin-1", how), len(b))
    m: Any = mapping
    out: list = []
    i = 0
    while i < len(b):
        v: Any = _mapped(m, b[i])
        if v is None or v == "\ufffe" or v == 0xfffe:
            e = UnicodeDecodeError("charmap", b, i, i + 1, "character maps to <undefined>")
            answer: Any = lookup_error(how)(e)
            i = _place(answer, len(b), "decoding")
            out.append(answer[0])
            continue
        out.append(chr(v) if isinstance(v, int) else v)
        i = i + 1
    return ("".join(out), len(b))


_pxxcodec.set_hooks(_encode_with, _decode_with)
