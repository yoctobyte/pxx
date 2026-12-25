# SPDX-License-Identifier: 0BSD
"""lzma for Nil Python: .xz and .lzma data and files. The codec is lib/rtl/xz.pas.

Not here: the filters that go before the compression (delta and those for
machine code). Asking for one, or reading a file that has one, is an LZMAError.
What is written differs from CPython's in its bytes, not in what it unpacks to."""
import _pxxxz
from _pxxzfile import READ_SIZE, PackedFile, TextFile, check_text
from typing import Any

__all__ = ["CHECK_NONE", "CHECK_CRC32", "CHECK_CRC64", "CHECK_SHA256", "CHECK_ID_MAX", "CHECK_UNKNOWN",
           "FILTER_LZMA1", "FILTER_LZMA2", "FILTER_DELTA", "FILTER_X86", "FILTER_IA64", "FILTER_ARM",
           "FILTER_ARMTHUMB", "FILTER_POWERPC", "FILTER_SPARC", "FORMAT_AUTO", "FORMAT_XZ", "FORMAT_ALONE",
           "FORMAT_RAW", "MF_HC3", "MF_HC4", "MF_BT2", "MF_BT3", "MF_BT4", "MODE_FAST", "MODE_NORMAL",
           "PRESET_DEFAULT", "PRESET_EXTREME", "LZMACompressor", "LZMADecompressor", "LZMAFile", "LZMAError",
           "open", "compress", "decompress", "is_check_supported"]

CHECK_NONE = 0
CHECK_CRC32 = 1
CHECK_CRC64 = 4
CHECK_SHA256 = 10
CHECK_ID_MAX = 15
CHECK_UNKNOWN = 16
FILTER_LZMA1 = 0x4000000000000001
FILTER_LZMA2 = 0x21
FILTER_DELTA = 3
FILTER_X86 = 4
FILTER_POWERPC = 5
FILTER_IA64 = 6
FILTER_ARM = 7
FILTER_ARMTHUMB = 8
FILTER_SPARC = 9
FORMAT_AUTO = 0
FORMAT_XZ = 1
FORMAT_ALONE = 2
FORMAT_RAW = 3
MF_HC3 = 3
MF_HC4 = 4
MF_BT2 = 18
MF_BT3 = 19
MF_BT4 = 20
MODE_FAST = 1
MODE_NORMAL = 2
PRESET_DEFAULT = 6
PRESET_EXTREME = 1 << 31

_DICTS = (18, 20, 21, 22, 22, 23, 23, 24, 25, 26)
_KNOWN = ("id", "preset", "dict_size", "lc", "lp", "pb", "mode", "nice_len", "mf", "depth")


class LZMAError(Exception):
    """The data is damaged, or asks for what is not supported."""


def _need_bytes(data: Any):
    if isinstance(data, (str, int, float)) or data is None:
        raise TypeError("a bytes-like object is required, not '" + type(data).__name__ + "'")


def _preset(preset: Any):
    """The level and whether it is the extreme one."""
    level = preset & 31
    if level > 9 or preset & ~(31 | PRESET_EXTREME):
        raise LZMAError("Invalid or unsupported options")
    return level, preset & PRESET_EXTREME != 0


def _chain(filters: Any, first: Any):
    """What a list of filters comes to: level, extreme, dictionary, properties.
    first: LZMA1 is asked for (True), LZMA2 (False), or either (None)."""
    if len(filters) == 0:
        raise LZMAError("Internal error")
    if len(filters) > 4:
        raise ValueError("Too many filters - liblzma supports a maximum of 4")
    for f in filters:
        if "id" not in f:
            raise ValueError("Filter specifier must have an \"id\" entry")
    f = filters[0]
    kind = f["id"]
    if len(filters) > 1 or kind not in (FILTER_LZMA1, FILTER_LZMA2):
        if kind not in (FILTER_LZMA1, FILTER_LZMA2) and not 3 <= kind <= 9:
            raise ValueError("Invalid filter ID: %d" % (kind,))
        raise LZMAError("Invalid or unsupported options")
    if first is not None and first != (kind == FILTER_LZMA1):
        raise LZMAError("Invalid or unsupported options")
    for name in f:
        if name not in _KNOWN:
            raise ValueError("Invalid filter specifier for LZMA filter")
    level, extreme = _preset(f.get("preset", PRESET_DEFAULT))
    size = f.get("dict_size", 1 << _DICTS[level])
    lc = f.get("lc", 3)
    lp = f.get("lp", 0)
    pb = f.get("pb", 2)
    if lc < 0 or lp < 0 or not 0 <= pb <= 4 or lc + lp > 4 or not 4096 <= size <= 1610612736:
        raise LZMAError("Invalid or unsupported options")
    return level, extreme, size, (pb * 5 + lp) * 9 + lc, kind == FILTER_LZMA1


def is_check_supported(check_id, /):
    return check_id in (CHECK_NONE, CHECK_CRC32, CHECK_CRC64, CHECK_SHA256)


class LZMACompressor:
    def __init__(self, format=FORMAT_XZ, check=-1, preset: Any = None, filters: Any = None):
        if preset is not None and filters is not None:
            raise ValueError("Cannot specify both preset and filter chain")
        if format != FORMAT_XZ and check not in (-1, CHECK_NONE):
            raise ValueError("Integrity checks are only supported by FORMAT_XZ")
        if format not in (FORMAT_XZ, FORMAT_ALONE, FORMAT_RAW):
            raise ValueError("Invalid container format: %d" % (format,))
        size = -1
        props = -1
        first = format == FORMAT_ALONE
        if filters is not None:
            level, extreme, size, props, first = _chain(filters, None if format == FORMAT_RAW else first)
        elif format == FORMAT_RAW:
            raise ValueError("Must specify filters for FORMAT_RAW")
        else:
            level, extreme = _preset(PRESET_DEFAULT if preset is None else preset)
        if format != FORMAT_XZ:
            check = CHECK_NONE
        elif check == -1:
            check = CHECK_CRC64
        elif not is_check_supported(check):
            raise LZMAError("Unsupported integrity check")
        self._p = _pxxxz.Packer(format, check, level, extreme, first, size, props)
        self._flushed = False

    def compress(self, data: Any, /) -> bytes:
        _need_bytes(data)
        if self._flushed:
            raise ValueError("Compressor has been flushed")
        return self._p.add(data)

    def flush(self) -> bytes:
        if self._flushed:
            raise ValueError("Repeated call to flush()")
        self._flushed = True
        return self._p.finish()


_ERRORS = ("", "Input format not supported by decoder", "Corrupt input data", "Invalid or unsupported options",
           "Memory usage limit exceeded")


class LZMADecompressor:
    def __init__(self, format=FORMAT_AUTO, memlimit: Any = None, filters: Any = None):
        if format == FORMAT_RAW:
            if memlimit is not None:
                raise ValueError("Cannot specify memory limit with FORMAT_RAW")
            if filters is None:
                raise ValueError("Must specify filters for FORMAT_RAW")
        elif filters is not None:
            raise ValueError("Cannot specify filters except with FORMAT_RAW")
        if format not in (FORMAT_AUTO, FORMAT_XZ, FORMAT_ALONE, FORMAT_RAW):
            raise ValueError("Invalid container format: %d" % (format,))
        size = 0
        props = -1
        if format == FORMAT_RAW:
            _, _, size, props, first = _chain(filters, None)
            if not first:
                props = -1
        limit = 0
        if memlimit is not None:
            limit = max(memlimit - 100000, 1)
        self._u = _pxxxz.Unpacker(format, props, size, limit)
        self.eof = False
        self.needs_input = True
        self.unused_data = b""
        self.check = CHECK_NONE if format == FORMAT_RAW else CHECK_UNKNOWN

    def decompress(self, data: Any, max_length=-1) -> bytes:
        _need_bytes(data)
        if self.eof:
            raise EOFError("Already at end of stream")
        out = self._u.add(data, max_length)
        kind = self._u.failed()
        if kind != 0:
            raise LZMAError(_ERRORS[kind])
        if self.check == CHECK_UNKNOWN and self._u.check() >= 0:
            self.check = self._u.check()
        self.eof = self._u.ended()
        if self.eof:
            self.needs_input = False
            self.unused_data = self._u.rest()
        else:
            self.needs_input = not self._u.more()
        return out


class LZMAFile(PackedFile):
    """An .xz or .lzma file, read or written like any binary file."""

    def __init__(self, filename: Any = None, mode="r", *, format: Any = None, check=-1, preset: Any = None,
                 filters: Any = None):
        if mode in ("r", "rb"):
            if check != -1:
                raise ValueError("Cannot specify an integrity check when opening a file for reading")
            if preset is not None:
                raise ValueError("Cannot specify a preset compression level when opening a file for reading")
            if format is None:
                format = FORMAT_AUTO
        elif format is None:
            format = FORMAT_XZ
        self._options = (format, check, preset, filters)
        PackedFile.__init__(self, filename, mode)

    def _packer(self) -> Any:
        format, check, preset, filters = self._options
        return LZMACompressor(format, check, preset, filters)

    def _unpacker(self) -> Any:
        format, check, preset, filters = self._options
        return LZMADecompressor(format, None, filters)

    def _first(self, raw) -> Any:
        try:
            return self._coder.decompress(raw, READ_SIZE)
        except LZMAError:
            if self._streams == 0:
                raise
            return None


def open(filename: Any, mode="rb", *, format: Any = None, check=-1, preset: Any = None, filters: Any = None,
         encoding: Any = None, errors: Any = None, newline: Any = None) -> Any:
    """Open an .xz or .lzma file; text with a "t" in the mode, else bytes."""
    raw = LZMAFile(filename, check_text(mode, encoding, errors, newline), format=format, check=check, preset=preset,
                   filters=filters)
    if "t" in mode:
        return TextFile(raw, encoding, errors, newline)
    return raw


def compress(data: Any, format=FORMAT_XZ, check=-1, preset: Any = None, filters: Any = None) -> bytes:
    c = LZMACompressor(format, check, preset, filters)
    return c.compress(data) + c.flush()


def decompress(data: Any, format=FORMAT_AUTO, memlimit: Any = None, filters: Any = None) -> bytes:
    """The data of every stream in data; what is none behind them is ignored."""
    parts = []
    while True:
        d = LZMADecompressor(format, memlimit, filters)
        try:
            part = d.decompress(data)
        except LZMAError:
            if parts:
                break
            raise
        if not d.eof:
            raise LZMAError("Compressed data ended before the end-of-stream marker was reached")
        parts.append(part)
        data = d.unused_data
        if not data:
            break
    return b"".join(parts)
