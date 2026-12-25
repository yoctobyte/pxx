# SPDX-License-Identifier: 0BSD
"""bz2 for Nil Python: bzip2 data and files. The codec is lib/rtl/bzip2.pas."""
import _pxxbz2
from _pxxzfile import READ_SIZE, PackedFile, TextFile, check_text
from typing import Any

__all__ = ["BZ2File", "BZ2Compressor", "BZ2Decompressor", "open", "compress", "decompress"]


def _need_bytes(data: Any):
    if isinstance(data, (str, int, float)) or data is None:
        raise TypeError("a bytes-like object is required, not '" + type(data).__name__ + "'")


class BZ2Compressor:
    def __init__(self, compresslevel=9, /):
        if not 1 <= compresslevel <= 9:
            raise ValueError("compresslevel must be between 1 and 9")
        self._p = _pxxbz2.Packer(compresslevel)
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


class BZ2Decompressor:
    def __init__(self):
        self._u = _pxxbz2.Unpacker()
        self.eof = False
        self.needs_input = True
        self.unused_data = b""

    def decompress(self, data: Any, max_length=-1) -> bytes:
        _need_bytes(data)
        if self.eof:
            raise EOFError("End of stream already reached")
        out = self._u.add(data, max_length)
        if self._u.failed():
            raise OSError("Invalid data stream")
        self.eof = self._u.ended()
        if self.eof:
            self.needs_input = False
            self.unused_data = self._u.rest()
        else:
            self.needs_input = not self._u.more()
        return out


class BZ2File(PackedFile):
    """A bzip2 file, read or written like any binary file."""

    def __init__(self, filename: Any, mode="r", *, compresslevel=9):
        if not 1 <= compresslevel <= 9:
            raise ValueError("compresslevel must be between 1 and 9")
        self._level = compresslevel
        PackedFile.__init__(self, filename, mode)

    def _packer(self) -> Any:
        return BZ2Compressor(self._level)

    def _unpacker(self) -> Any:
        return BZ2Decompressor()

    def _first(self, raw) -> Any:
        try:
            return self._coder.decompress(raw, READ_SIZE)
        except OSError:
            if self._streams == 0:
                raise
            return None


def open(filename: Any, mode="rb", compresslevel=9, encoding: Any = None, errors: Any = None,
         newline: Any = None) -> Any:
    """Open a bzip2 file; text with a "t" in the mode, else bytes."""
    raw = BZ2File(filename, check_text(mode, encoding, errors, newline), compresslevel=compresslevel)
    if "t" in mode:
        return TextFile(raw, encoding, errors, newline)
    return raw


def compress(data: Any, compresslevel=9) -> bytes:
    c = BZ2Compressor(compresslevel)
    return c.compress(data) + c.flush()


def decompress(data: Any) -> bytes:
    """The data of every stream in data; what is none behind them is ignored."""
    parts = []
    while data:
        d = BZ2Decompressor()
        try:
            part = d.decompress(data)
        except OSError:
            if parts:
                break
            raise
        if not d.eof:
            raise ValueError("Compressed data ended before the end-of-stream marker was reached")
        parts.append(part)
        data = d.unused_data
    return b"".join(parts)
