# SPDX-License-Identifier: 0BSD
# gzip: reading and writing gzip files.
# Written from the documented behaviour of Python's gzip and from RFC 1952.
import io
import os
import struct
import time
import zlib

FTEXT, FHCRC, FEXTRA, FNAME, FCOMMENT = 1, 2, 4, 8, 16
READ = "rb"
WRITE = "wb"
READ_BUFFER_SIZE = 128 * 1024

_COMPRESS_LEVEL_FAST = 1
_COMPRESS_LEVEL_TRADEOFF = 6
_COMPRESS_LEVEL_BEST = 9


class BadGzipFile(OSError):
    """The data is not a valid gzip file."""


def _header(name, level, mtime):
    flags = 0
    if name:
        flags = FNAME
    if mtime is None:
        mtime = time.time()
    extra = 0
    if level == _COMPRESS_LEVEL_BEST:
        extra = 2
    elif level == _COMPRESS_LEVEL_FAST:
        extra = 4
    head = b"\x1f\x8b\x08" + bytes([flags]) + struct.pack("<L", int(mtime)) + bytes([extra, 255])
    if name:
        head += name + b"\0"
    return head


class _Members:
    """The data of one gzip member after another, from a file object."""

    def __init__(self, fp, first=b"", brief=False):
        self.fp = fp
        self.brief = brief
        self.first = first
        self.left = first
        self.start = 0
        self.mtime = None
        self.rewind(False)

    def rewind(self, seek=True):
        if seek:
            self.fp.seek(self.start)
        self.left = self.first
        self.ended = False
        self.members = 0
        self.d = None
        self.crc = 0
        self.size = 0

    def more(self):
        """Another piece of the file behind what is left; False at its end."""
        data = self.fp.read(READ_BUFFER_SIZE)
        if not data:
            return False
        self.left = self.left + data
        return True

    def need(self, n):
        while len(self.left) < n:
            if not self.more():
                raise EOFError("Compressed file ended before the end-of-stream marker was reached")
        part = self.left[:n]
        self.left = self.left[n:]
        return part

    def text(self):
        """A field that ends with a zero byte."""
        out = b""
        while True:
            c = self.need(1)
            out += c
            if c == b"\0":
                return out

    def header(self):
        """Read a member's header; False at the end of the file."""
        if self.members:
            # zeros may follow a member
            while True:
                self.left = self.left.lstrip(b"\0")
                if self.left or not self.more():
                    break
        while len(self.left) < 2:
            if not self.more():
                break
        if not self.left:
            return False
        magic = self.need(2) if len(self.left) >= 2 else self.left
        if magic != b"\x1f\x8b":
            raise BadGzipFile("Not a gzipped file (%r)" % magic)
        fixed = self.need(8)
        method, flags, mtime = struct.unpack("<BBL", fixed[:6])
        if method != 8:
            raise BadGzipFile("Unknown compression method")
        self.mtime = mtime
        if flags & FEXTRA:
            n = struct.unpack("<H", self.need(2))[0]
            self.need(n)
        if flags & FNAME:
            self.text()
        if flags & FCOMMENT:
            self.text()
        if flags & FHCRC:
            self.need(2)
        self.members += 1
        self.d = zlib.decompressobj(-zlib.MAX_WBITS)
        self.crc = 0
        self.size = 0
        return True

    def next(self, limit) -> bytes:
        """Up to limit bytes of data, b"" at the end."""
        while not self.ended:
            if self.d is None:
                if not self.header():
                    self.ended = True
                    break
            if not self.left:
                self.more()
            short = not self.left
            out = self.d.decompress(self.left, limit)
            self.left = self.d.unconsumed_tail
            if self.d.eof:
                self.left = self.d.unused_data
            if out:
                self.crc = zlib.crc32(out, self.crc)
                self.size += len(out)
            if self.d.eof:
                crc, size = struct.unpack("<LL", self.need(8))
                if crc != self.crc and self.brief:
                    raise BadGzipFile("CRC check failed")
                if crc != self.crc:
                    raise BadGzipFile("CRC check failed %s != %s" % (hex(crc), hex(self.crc)))
                if size != self.size & 0xFFFFFFFF:
                    raise BadGzipFile("Incorrect length of data produced")
                self.d = None
            elif short and not out:
                raise EOFError("Compressed file ended before the end-of-stream marker was reached")
            if out:
                return out
        return b""


class GzipFile(io.BufferedIOBase):
    """A gzip file, read or written like any binary file."""

    def __init__(self, filename=None, mode=None, compresslevel=9, fileobj=None, mtime=None):
        if mode and ("t" in mode or "U" in mode):
            raise ValueError("Invalid mode: %r" % (mode,))
        if mode and "b" not in mode:
            mode += "b"
        self.myfileobj = None
        if fileobj is None:
            fileobj = io.open(filename, mode or "rb")
            self.myfileobj = fileobj
        if filename is None:
            filename = getattr(fileobj, "name", "")
            if not isinstance(filename, (str, bytes)):
                filename = ""
        else:
            filename = os.fspath(filename)
        if mode is None:
            mode = getattr(fileobj, "mode", "rb")
        self.name = filename
        self.fileobj = fileobj
        self.closed = False
        self.buffer = b""
        self.at = 0
        self.offset = 0
        self.members = None
        self.packer = None
        self.crc = 0
        self.size = 0
        self.stamp = mtime
        first = str(mode)[:1]
        if first == "r":
            self.mode = READ
            self.members = _Members(fileobj)
            try:
                self.members.start = fileobj.tell()
            except (OSError, AttributeError):
                self.members.start = 0
        elif first in ("w", "a", "x") and first:
            self.mode = WRITE
            self.packer = zlib.compressobj(compresslevel, zlib.DEFLATED, -zlib.MAX_WBITS, zlib.DEF_MEM_LEVEL, 0)
            base = filename
            if isinstance(base, bytes):
                base = base.decode("latin-1")
            base = os.path.basename(base)
            if base.endswith(".gz"):
                base = base[:-3]
            try:
                raw = base.encode("latin-1")
            except UnicodeEncodeError:
                raw = b""
            fileobj.write(_header(raw, compresslevel, mtime))
        else:
            raise ValueError("Invalid mode: %r" % (mode,))

    @property
    def mtime(self):
        """The time in the last header that was read."""
        if self.members is not None:
            return self.members.mtime
        return self.stamp

    def __repr__(self):
        return "<gzip " + repr(self.fileobj)[1:-1] + " " + hex(id(self)) + ">"

    def _check(self, mode):
        if self.closed:
            raise ValueError("I/O operation on closed file")
        if self.mode != mode:
            if mode == READ:
                raise OSError(9, "read() on write-only GzipFile object")
            raise OSError(9, "write() on read-only GzipFile object")

    def readable(self):
        return self.mode == READ

    def writable(self):
        return self.mode == WRITE

    def seekable(self):
        return True

    def isatty(self):
        return False

    def fileno(self):
        return self.fileobj.fileno()

    def write(self, data):
        self._check(WRITE)
        if isinstance(data, str):
            raise TypeError("a bytes-like object is required, not 'str'")
        data = bytes(data)
        if data:
            self.fileobj.write(self.packer.compress(data))
            self.size += len(data)
            self.crc = zlib.crc32(data, self.crc)
            self.offset += len(data)
        return len(data)

    def writelines(self, lines):
        for line in lines:
            self.write(line)

    def _fill(self):
        """More data in the buffer; False at the end."""
        self.buffer = self.members.next(READ_BUFFER_SIZE)
        self.at = 0
        return len(self.buffer) > 0

    def read(self, size=-1) -> bytes:
        self._check(READ)
        parts = []
        want = size
        if size is None or size < 0:
            want = 1 << 62
        while want > 0:
            if self.at >= len(self.buffer):
                if not self._fill():
                    break
            part = self.buffer[self.at:self.at + want]
            self.at += len(part)
            self.offset += len(part)
            want -= len(part)
            parts.append(part)
        return b"".join(parts)

    def read1(self, size=-1) -> bytes:
        self._check(READ)
        if self.at >= len(self.buffer):
            self._fill()
        n = len(self.buffer) - self.at
        if size is not None and 0 <= size < n:
            n = size
        return self.read(n)

    def readinto(self, b):
        data = self.read(len(b))
        b[:len(data)] = data
        return len(data)

    def readinto1(self, b):
        data = self.read1(len(b))
        b[:len(data)] = data
        return len(data)

    def peek(self, n=0) -> bytes:
        self._check(READ)
        if self.at >= len(self.buffer):
            self._fill()
        return self.buffer[self.at:]

    def readline(self, size=-1) -> bytes:
        self._check(READ)
        parts = []
        want = size
        if size is None or size < 0:
            want = 1 << 62
        while want > 0:
            if self.at >= len(self.buffer):
                if not self._fill():
                    break
            end = self.buffer.find(b"\n", self.at)
            stop = len(self.buffer)
            if end >= 0:
                stop = end + 1
            if stop - self.at > want:
                stop = self.at + want
                end = -1
            part = self.buffer[self.at:stop]
            self.at = stop
            self.offset += len(part)
            want -= len(part)
            parts.append(part)
            if end >= 0:
                break
        return b"".join(parts)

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

    def __next__(self) -> bytes:
        line = self.readline()
        if not line:
            raise StopIteration
        return line

    def tell(self):
        if self.closed:
            raise ValueError("I/O operation on closed file")
        return self.offset

    def rewind(self):
        """Go back to the start of the data."""
        self._check(READ)
        self.members.rewind()
        self.buffer = b""
        self.at = 0
        self.offset = 0

    def seek(self, offset, whence=0):
        if self.closed:
            raise ValueError("I/O operation on closed file")
        if self.mode == WRITE:
            if whence == 1:
                offset += self.offset
            elif whence != 0:
                raise ValueError("Seek from end not supported")
            if offset < self.offset:
                raise OSError("Negative seek in write mode")
            while self.offset < offset:
                self.write(bytes(min(offset - self.offset, READ_BUFFER_SIZE)))
            return self.offset
        if whence == 1:
            offset += self.offset
        elif whence == 2:
            while self.read(READ_BUFFER_SIZE):
                pass
            offset += self.offset
        if offset < self.offset:
            self.rewind()
        while self.offset < offset:
            if not self.read(min(offset - self.offset, READ_BUFFER_SIZE)):
                break
        return self.offset

    def flush(self, zlib_mode=zlib.Z_SYNC_FLUSH):
        if self.closed:
            raise ValueError("I/O operation on closed file")
        if self.mode == WRITE:
            self.fileobj.write(self.packer.flush(zlib_mode))
            self.fileobj.flush()

    def close(self):
        if self.closed:
            return
        self.closed = True
        try:
            if self.mode == WRITE:
                self.fileobj.write(self.packer.flush())
                self.fileobj.write(struct.pack("<LL", self.crc, self.size & 0xFFFFFFFF))
        finally:
            if self.myfileobj is not None:
                self.myfileobj.close()
                self.myfileobj = None

    def __enter__(self):
        if self.closed:
            raise ValueError("I/O operation on closed file")
        return self

    def __exit__(self, kind, value, trace):
        self.close()


class _TextFile(io.TextIOBase):
    """Text over a GzipFile, for the modes with a "t"."""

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


def open(filename, mode="rb", compresslevel=9, encoding=None, errors=None, newline=None):
    """Open a gzip file; text with a "t" in the mode, else bytes."""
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
    plain = mode.replace("t", "")
    if isinstance(filename, (str, bytes)) or hasattr(filename, "__fspath__"):
        raw = GzipFile(filename, plain, compresslevel)
    elif hasattr(filename, "read") or hasattr(filename, "write"):
        raw = GzipFile(None, plain, compresslevel, filename)
    else:
        raise TypeError("filename must be a str or bytes object, or a file")
    if "t" in mode:
        return _TextFile(raw, encoding, errors, newline)
    return raw


def compress(data, compresslevel=9, *, mtime=0) -> bytes:
    """data as one gzip member."""
    packed = zlib.compress(data, compresslevel, 31)
    if mtime is None:
        mtime = time.time()
    return packed[:4] + struct.pack("<L", int(mtime)) + packed[8:9] + b"\xff" + packed[10:]


def decompress(data) -> bytes:
    """The data of every member in data."""
    members = _Members(io.BytesIO(data), b"", True)
    parts = []
    while True:
        part = members.next(1 << 30)
        if not part:
            return b"".join(parts)
        parts.append(part)
