# SPDX-License-Identifier: 0BSD
"""What the modules for compressed files share: text over a file of bytes, and a
file that is packed as it is written and unpacked as it is read."""
import io
import os
from typing import Any

READ_SIZE = 128 * 1024


class PackedFile(io.BufferedIOBase):
    """The file of bz2 and lzma. A subclass says how a stream is packed and
    unpacked: _packer() and _unpacker(), whose objects are used up with it."""

    def __init__(self, filename: Any, mode):
        self.closed = True
        self._fp: Any = None
        self._own = False
        self._mode = ""
        if mode in ("", "r", "rb"):
            mode = "rb"
        elif mode in ("w", "wb", "x", "xb", "a", "ab"):
            mode = mode[0] + "b"
        else:
            raise ValueError("Invalid mode: %r" % (mode,))
        self.mode = "rb" if mode == "rb" else "wb"
        if isinstance(filename, (str, bytes)) or hasattr(filename, "__fspath__"):
            self._fp = io.open(os.fspath(filename), mode)
            self._own = True
        elif hasattr(filename, "read") or hasattr(filename, "write"):
            self._fp = filename
        else:
            raise TypeError("filename must be a str, bytes, file or PathLike object")
        self.closed = False
        self._start = 0
        if mode == "rb":
            try:
                self._start = self._fp.tell()
            except (OSError, AttributeError):
                self._start = 0
        self._begin()

    def _begin(self):
        self._offset = 0
        self._buf = b""
        self._at = 0
        self._coder: Any = None
        self._raw = b""
        self._streams = 0
        self._size = -1
        if self.mode == "wb":
            self._coder = self._packer()

    def _packer(self) -> Any:
        return None

    def _unpacker(self) -> Any:
        return None

    @property
    def name(self) -> Any:
        self._live()
        return self._fp.name

    def _live(self):
        if self.closed:
            raise ValueError("I/O operation on closed file")

    def _reading(self):
        self._live()
        if self.mode != "rb":
            raise io.UnsupportedOperation("File not open for reading")

    def readable(self):
        self._live()
        return self.mode == "rb"

    def writable(self):
        self._live()
        return self.mode == "wb"

    def seekable(self):
        self._live()
        return self.mode == "rb" and (not hasattr(self._fp, "seekable") or self._fp.seekable())

    def fileno(self) -> Any:
        self._live()
        return self._fp.fileno()

    def isatty(self):
        self._live()
        return False

    def _fill(self):
        """More data in the buffer; False at the end."""
        self._buf = b""
        self._at = 0
        while True:
            if self._coder is None or self._coder.eof:
                if self._coder is not None:
                    self._raw = self._coder.unused_data
                if not self._raw:
                    self._raw = self._fp.read(READ_SIZE)
                if not self._raw:
                    self._size = self._offset
                    return False
                self._coder = self._unpacker()
                data = self._first(self._raw)
                self._raw = b""
                if data is None:
                    # what follows the last stream and is none itself is left alone
                    self._coder = None
                    self._size = self._offset
                    return False
                self._streams += 1
            elif self._coder.needs_input:
                raw = self._fp.read(READ_SIZE)
                if not raw:
                    raise EOFError("Compressed file ended before the end-of-stream marker was reached")
                data = self._coder.decompress(raw, READ_SIZE)
            else:
                data = self._coder.decompress(b"", READ_SIZE)
            if data:
                self._buf = data
                return True

    def _first(self, raw) -> Any:
        """The first data of a stream that begins with raw; None when a stream went
        before it and this is none."""
        return self._coder.decompress(raw, READ_SIZE)

    def read(self, size: Any = -1) -> bytes:
        self._reading()
        want = size
        if size is None or size < 0:
            want = 1 << 62
        parts = []
        while want > 0:
            if self._at >= len(self._buf) and not self._fill():
                break
            part = self._buf[self._at:self._at + want]
            self._at += len(part)
            self._offset += len(part)
            want -= len(part)
            parts.append(part)
        return b"".join(parts)

    def read1(self, size: Any = -1) -> bytes:
        self._reading()
        if self._at >= len(self._buf) and not self._fill():
            return b""
        n = len(self._buf) - self._at
        if size is not None and 0 <= size < n:
            n = size
        return self.read(n)

    def readinto(self, b: Any):
        data = self.read(len(b))
        b[:len(data)] = data
        return len(data)

    def readinto1(self, b: Any):
        data = self.read1(len(b))
        b[:len(data)] = data
        return len(data)

    def peek(self, n=0) -> bytes:
        self._reading()
        if self._at >= len(self._buf):
            self._fill()
        return self._buf[self._at:]

    def readline(self, size: Any = -1) -> bytes:
        self._reading()
        want = size
        if size is None or size < 0:
            want = 1 << 62
        parts = []
        while want > 0:
            if self._at >= len(self._buf) and not self._fill():
                break
            end = self._buf.find(b"\n", self._at)
            stop = end + 1 if end >= 0 else len(self._buf)
            if stop - self._at > want:
                stop = self._at + want
            part = self._buf[self._at:stop]
            self._at = stop
            self._offset += len(part)
            want -= len(part)
            parts.append(part)
            if part.endswith(b"\n"):
                break
        return b"".join(parts)

    def readlines(self, hint: Any = -1):
        lines = []
        total = 0
        while True:
            line = self.readline()
            if not line:
                return lines
            lines.append(line)
            total += len(line)
            if hint is not None and 0 < hint <= total:
                return lines

    def __iter__(self):
        self._live()
        return self

    def __next__(self) -> bytes:
        line = self.readline()
        if not line:
            raise StopIteration
        return line

    def write(self, data: Any):
        self._live()
        if self.mode != "wb":
            raise io.UnsupportedOperation("File not open for writing")
        if isinstance(data, str):
            raise TypeError("memoryview: a bytes-like object is required, not 'str'")
        data = bytes(data)
        self._fp.write(self._coder.compress(data))
        self._offset += len(data)
        return len(data)

    def writelines(self, lines: Any):
        for line in lines:
            self.write(line)

    def tell(self):
        self._live()
        return self._offset

    def seek(self, offset, whence=0):
        self._live()
        if self.mode != "rb":
            raise io.UnsupportedOperation("Seeking is only supported on files open for reading")
        if not self.seekable():
            raise io.UnsupportedOperation("The underlying file object does not support seeking")
        if whence == 1:
            offset += self._offset
        elif whence == 2:
            while self._size < 0 and self.read(READ_SIZE):
                pass
            offset += self._size
        elif whence != 0:
            raise ValueError("Invalid value for whence: " + str(whence))
        if offset < self._offset:
            size = self._size
            self._fp.seek(self._start)
            self._begin()
            self._size = size
        while self._offset < offset:
            if not self.read(min(offset - self._offset, READ_SIZE)):
                break
        return self._offset

    def flush(self):
        self._live()

    def close(self):
        if self.closed:
            return
        self.closed = True
        try:
            if self.mode == "wb":
                self._fp.write(self._coder.flush())
        finally:
            if self._own:
                self._fp.close()

    def __enter__(self):
        self._live()
        return self

    def __exit__(self, kind: Any, value: Any, trace: Any):
        self.close()


def check_text(mode, encoding: Any, errors: Any, newline: Any):
    """The mode without its "t", when mode and the text options go together."""
    if "t" in mode:
        if "b" in mode:
            raise ValueError("Invalid mode: %r" % (mode,))
    else:
        if encoding is not None:
            raise ValueError("Argument 'encoding' not supported in binary mode")
        if errors is not None:
            raise ValueError("Argument 'errors' not supported in binary mode")
        if newline is not None:
            raise ValueError("Argument 'newline' not supported in binary mode")
    return mode.replace("t", "")


class TextFile(io.TextIOBase):
    """Text over a file of bytes, for the modes with a "t"."""

    def __init__(self, raw, encoding, errors, newline):
        if newline not in (None, "", "\n", "\r", "\r\n"):
            raise ValueError("illegal newline value: %s" % (newline,))
        self.buffer = raw
        self.encoding = encoding or "UTF-8"
        self.errors = errors or "strict"
        self.newline = newline
        self.wide = self.encoding.lower().replace("_", "-").startswith(("utf-16", "utf-32", "utf16", "utf32"))
        self.first = True
        self.ahead = ""

    @property
    def name(self):
        return self.buffer.name

    def readable(self):
        return self.buffer.readable()

    def writable(self):
        return self.buffer.writable()

    def _more(self):
        """Another line, or the whole rest, behind what is ahead."""
        if self.wide:
            data = self.buffer.read()
        else:
            data = self.buffer.readline()
        if not data:
            return False
        text = data.decode(self.encoding, self.errors)
        if self.newline is None and "\r" in text:
            text = text.replace("\r\n", "\n").replace("\r", "\n")
        self.ahead += text
        return True

    def read(self, size=-1) -> str:
        if size is None or size < 0:
            while self._more():
                pass
            text = self.ahead
            self.ahead = ""
            return text
        while len(self.ahead) < size and self._more():
            pass
        text = self.ahead[:size]
        self.ahead = self.ahead[size:]
        return text

    def _end(self):
        """Where the first line that is ahead ends, or -1."""
        if self.newline == "":
            cr = self.ahead.find("\r")
            lf = self.ahead.find("\n")
            if cr >= 0 and (lf < 0 or cr < lf):
                if self.ahead[cr + 1:cr + 2] == "\n":
                    return cr + 2
                return cr + 1
            return lf + 1 or -1
        mark = self.newline or "\n"
        at = self.ahead.find(mark)
        if at < 0:
            return -1
        return at + len(mark)

    def readline(self, size=-1) -> str:
        end = self._end()
        while end < 0:
            if not self._more():
                end = len(self.ahead)
                break
            end = self._end()
        if size is not None and 0 <= size < end:
            end = size
        line = self.ahead[:end]
        self.ahead = self.ahead[end:]
        return line

    def readlines(self, hint=-1):
        lines = []
        total = 0
        while True:
            line = self.readline()
            if not line:
                return lines
            lines.append(line)
            total += len(line)
            if hint is not None and 0 < hint <= total:
                return lines

    def __iter__(self):
        return self

    def __next__(self) -> str:
        line = self.readline()
        if not line:
            raise StopIteration
        return line

    def write(self, text):
        if not isinstance(text, str):
            raise TypeError("write() argument must be str, not " + type(text).__name__)
        n = len(text)
        if self.newline in ("\r", "\r\n"):
            text = text.replace("\n", self.newline)
        data = text.encode(self.encoding, self.errors)
        if self.wide and not self.first and self.encoding.lower().replace("_", "-") in ("utf-16", "utf-32", "utf16", "utf32"):
            # the byte order mark belongs at the start only
            data = data[2 if "16" in self.encoding else 4:]
        self.first = False
        self.buffer.write(data)
        return n

    def writelines(self, lines):
        for line in lines:
            self.write(line)

    def flush(self):
        self.buffer.flush()

    def close(self):
        self.buffer.close()
        self.closed = True

    def __enter__(self):
        return self

    def __exit__(self, kind, value, trace):
        self.close()
