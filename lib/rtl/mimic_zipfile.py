# SPDX-License-Identifier: 0BSD
# zipfile: reading and writing ZIP archives.
# Written from the documented behaviour of Python's zipfile and from the ZIP
# format's description (APPNOTE). Stored, deflated, bzip2 and LZMA members,
# ZIP64, and reading members with the old password scheme.
# Not here: zipfile.Path, PyZipFile and Zstandard members.
import bz2
import io
import lzma
import os
import shutil
import stat
import struct
import sys
import time
import zlib

ZIP_STORED = 0
ZIP_DEFLATED = 8
ZIP_BZIP2 = 12
ZIP_LZMA = 14
ZIP64_LIMIT = (1 << 31) - 1
ZIP_FILECOUNT_LIMIT = (1 << 16) - 1
ZIP_MAX_COMMENT = (1 << 16) - 1

_CHUNK = 65536
_MAX32 = 0xFFFFFFFF
_NAMES = {0: "store", 1: "shrink", 2: "reduce", 3: "reduce", 4: "reduce", 5: "reduce", 6: "implode",
          7: "tokenize", 8: "deflate", 9: "deflate64", 10: "implode", 12: "bzip2", 14: "lzma",
          18: "terse", 19: "lz77", 93: "zstd", 97: "wavpack", 98: "ppmd"}


class BadZipFile(Exception):
    """The file is not a valid ZIP archive."""


class LargeZipFile(Exception):
    """ZIP64 is needed and was not allowed."""


error = BadZipFile
BadZipfile = BadZipFile


def _check_compression(kind):
    if kind in (ZIP_STORED, ZIP_DEFLATED, ZIP_BZIP2, ZIP_LZMA):
        return
    raise NotImplementedError("That compression method is not supported")


class _LzmaPacker:
    """LZMA as in a member: how it was packed goes before the data."""

    def __init__(self):
        self.coder = lzma.LZMACompressor(lzma.FORMAT_RAW, filters=[{"id": lzma.FILTER_LZMA1}])
        self.head = struct.pack("<BBHBL", 9, 4, 5, 93, 1 << 23)

    def compress(self, data) -> bytes:
        out = self.head + self.coder.compress(data)
        self.head = b""
        return out

    def flush(self) -> bytes:
        return self.head + self.coder.flush()


class _Unpacker:
    """A bzip2 or LZMA member, asked the way zlib's object is."""

    def __init__(self, kind):
        self.coder: Any = None
        self.head = b""
        if kind == ZIP_BZIP2:
            self.coder = bz2.BZ2Decompressor()
        self.eof = False
        self.unconsumed_tail = b""

    def decompress(self, data, limit) -> bytes:
        if self.coder is None:
            data = self.head + data
            n = 4
            if len(data) >= 4:
                n += struct.unpack("<H", data[2:4])[0]
            if len(data) < max(n, 9):
                self.head = data
                return b""
            mode = data[4]
            size = max(struct.unpack("<L", data[5:9])[0], 4096)
            self.coder = lzma.LZMADecompressor(lzma.FORMAT_RAW, filters=[
                {"id": lzma.FILTER_LZMA1, "dict_size": size, "lc": mode % 9, "lp": mode // 9 % 5, "pb": mode // 45}])
            data = data[n:]
        out = self.coder.decompress(data, limit)
        self.eof = self.coder.eof
        return out


class ZipInfo:
    """What an archive says about one member."""

    def __init__(self, filename="NoName", date_time=(1980, 1, 1, 0, 0, 0)):
        self.orig_filename = filename
        cut = filename.find("\0")
        if cut >= 0:
            filename = filename[:cut]
        self.filename = filename
        self.date_time = tuple(date_time)
        if self.date_time[0] < 1980:
            raise ValueError("ZIP does not support timestamps before 1980")
        self.compress_type = ZIP_STORED
        self.compress_level = None
        self.comment = b""
        self.extra = b""
        self.create_system = 3
        self.create_version = 20
        self.extract_version = 20
        self.reserved = 0
        self.flag_bits = 0
        self.volume = 0
        self.internal_attr = 0
        self.external_attr = 0
        self.header_offset = 0
        self.CRC = 0
        self.compress_size = 0
        self.file_size = 0
        self._raw_time = 0

    def __repr__(self):
        text = "<ZipInfo filename=%r" % (self.filename,)
        if self.compress_type != ZIP_STORED:
            text += " compress_type=%s" % _NAMES.get(self.compress_type, self.compress_type)
        high = self.external_attr >> 16
        low = self.external_attr & 0xFFFF
        if high:
            text += " filemode=%r" % stat.filemode(high)
        if low:
            text += " external_attr=%#x" % low
        isdir = self.is_dir()
        if not isdir or self.file_size:
            text += " file_size=%r" % self.file_size
        if (not isdir or self.compress_size) and (self.compress_type != ZIP_STORED or self.file_size != self.compress_size):
            text += " compress_size=%r" % self.compress_size
        return text + ">"

    def is_dir(self):
        return self.filename.endswith("/")

    def _when(self):
        d = self.date_time
        return (d[3] << 11 | d[4] << 5 | d[5] // 2, (d[0] - 1980) << 9 | d[1] << 5 | d[2])

    def _name(self):
        """The name's bytes and the flags with it."""
        try:
            return self.filename.encode("ascii"), self.flag_bits & ~0x800
        except UnicodeEncodeError:
            return self.filename.encode("utf-8"), self.flag_bits | 0x800

    def FileHeader(self, zip64=None) -> bytes:
        """The header in front of the member's data."""
        clock, day = self._when()
        crc, packed, size = self.CRC, self.compress_size, self.file_size
        if self.flag_bits & 8:
            crc = packed = size = 0
        if zip64 is None:
            zip64 = size > ZIP64_LIMIT or packed > ZIP64_LIMIT
        extra = self.extra
        if zip64:
            extra += struct.pack("<HHQQ", 1, 16, size, packed)
            size = _MAX32
            packed = _MAX32
            self.extract_version = max(45, self.extract_version)
            self.create_version = max(45, self.create_version)
        least = {ZIP_BZIP2: 46, ZIP_LZMA: 63}.get(self.compress_type, 0)
        self.extract_version = max(least, self.extract_version)
        self.create_version = max(least, self.create_version)
        name, flags = self._name()
        head = struct.pack("<4sBBHHHHLLLHH", b"PK\3\4", self.extract_version, self.reserved, flags,
                           self.compress_type, clock, day, crc, packed, size, len(name), len(extra))
        return head + name + extra

    def _sizes_from_extra(self, extra):
        """Take the sizes a ZIP64 archive keeps in the extra field."""
        at = 0
        while at + 4 <= len(extra):
            kind, n = struct.unpack("<HH", extra[at:at + 4])
            if at + 4 + n > len(extra):
                raise BadZipFile("Corrupt extra field %04x (size=%d)" % (kind, n))
            data = extra[at + 4:at + 4 + n]
            if kind == 1:
                k = 0
                if self.file_size in (_MAX32, 0xFFFFFFFFFFFFFFFF):
                    if len(data) < k + 8:
                        raise BadZipFile("Corrupt zip64 extra field. File size not found.")
                    self.file_size = struct.unpack("<Q", data[k:k + 8])[0]
                    k += 8
                if self.compress_size == _MAX32:
                    if len(data) < k + 8:
                        raise BadZipFile("Corrupt zip64 extra field. Compress size not found.")
                    self.compress_size = struct.unpack("<Q", data[k:k + 8])[0]
                    k += 8
                if self.header_offset == _MAX32:
                    if len(data) < k + 8:
                        raise BadZipFile("Corrupt zip64 extra field. Header offset not found.")
                    self.header_offset = struct.unpack("<Q", data[k:k + 8])[0]
            at += 4 + n

    @classmethod
    def from_file(cls, filename, arcname=None, *, strict_timestamps=True):
        """A ZipInfo for a file on disk."""
        filename = os.fspath(filename)
        st = os.stat(filename)
        isdir = stat.S_ISDIR(st.st_mode)
        when = time.localtime(st.st_mtime)
        date_time = (when[0], when[1], when[2], when[3], when[4], when[5])
        if not strict_timestamps and date_time[0] < 1980:
            date_time = (1980, 1, 1, 0, 0, 0)
        elif not strict_timestamps and date_time[0] > 2107:
            date_time = (2107, 12, 31, 23, 59, 59)
        if arcname is None:
            arcname = filename
        arcname = os.path.normpath(os.fspath(arcname))
        while arcname.startswith("/"):
            arcname = arcname[1:]
        if isdir:
            arcname += "/"
        info = ZipInfo(arcname, date_time)
        info.external_attr = (st.st_mode & 0xFFFF) << 16
        if isdir:
            info.file_size = 0
            info.external_attr |= 0x10
        else:
            info.file_size = st.st_size
        return info


def _crc_table():
    table = []
    for i in range(256):
        c = i
        for _ in range(8):
            if c & 1:
                c = (c >> 1) ^ 0xEDB88320
            else:
                c >>= 1
        table.append(c)
    return table


class _Decrypter:
    """The original ZIP password scheme."""

    def __init__(self, pwd):
        self.table = _crc_table()
        self.k0 = 0x12345678
        self.k1 = 0x23456789
        self.k2 = 0x34567890
        for c in pwd:
            self.update(c)

    def update(self, c):
        self.k0 = (self.k0 >> 8) ^ self.table[(self.k0 ^ c) & 0xFF]
        self.k1 = (self.k1 + (self.k0 & 0xFF)) & _MAX32
        self.k1 = (self.k1 * 134775813 + 1) & _MAX32
        self.k2 = (self.k2 >> 8) ^ self.table[(self.k2 ^ (self.k1 >> 24)) & 0xFF]

    def decrypt(self, data) -> bytes:
        out = bytearray()
        for c in data:
            k = self.k2 | 2
            c ^= ((k * (k ^ 1)) >> 8) & 0xFF
            self.update(c)
            out.append(c)
        return bytes(out)


class ZipExtFile(io.BufferedIOBase):
    """A member that is open for reading."""

    def __init__(self, owner, info, start, pwd):
        self.owner = owner
        self.fp = owner.fp
        self.info = info
        self.name = info.filename
        self.mode = "rb"
        self.closed = False
        self.newlines = None
        self.start = start
        self.pwd = pwd
        self.restart()

    def restart(self):
        self.where = self.start
        self.left = self.info.compress_size
        self.todo = self.info.file_size
        self.crc = 0
        self.buffer = b""
        self.at = 0
        self.offset = 0
        self.ended = False
        self.packer = None
        self.tail = b""
        self.lock = None
        if self.info.compress_type == ZIP_DEFLATED:
            self.packer = zlib.decompressobj(-15)
        elif self.info.compress_type in (ZIP_BZIP2, ZIP_LZMA):
            self.packer = _Unpacker(self.info.compress_type)
        if self.pwd is not None:
            self.lock = _Decrypter(self.pwd)
            head = self.lock.decrypt(self.raw(12))
            if self.info.flag_bits & 8:
                want = (self.info._raw_time >> 8) & 0xFF
            else:
                want = (self.info.CRC >> 24) & 0xFF
            if len(head) < 12 or head[11] != want:
                raise RuntimeError("Bad password for file %r" % self.info.orig_filename)

    def __repr__(self):
        text = "<zipfile.ZipExtFile"
        if self.closed:
            return text + " [closed]>"
        text += " name=%r" % self.name
        if self.info.compress_type != ZIP_STORED:
            text += " compress_type=%s" % _NAMES.get(self.info.compress_type, self.info.compress_type)
        return text + ">"

    def raw(self, n) -> bytes:
        """Compressed bytes from the archive, as they are there."""
        n = min(n, self.left)
        if n <= 0:
            return b""
        self.fp.seek(self.where)
        data = self.fp.read(n)
        if not data:
            raise EOFError
        self.where += len(data)
        self.left -= len(data)
        return data

    def _fill(self):
        """More data in the buffer; False at the end."""
        self.buffer = b""
        self.at = 0
        while not self.ended and not self.buffer:
            data = self.tail
            if not data:
                data = self.raw(_CHUNK)
                if self.lock is not None:
                    data = self.lock.decrypt(data)
            if self.packer is None:
                out = data
                self.tail = b""
                if self.left <= 0:
                    self.ended = True
            else:
                out = self.packer.decompress(data, 4 * _CHUNK)
                self.tail = self.packer.unconsumed_tail
                if self.packer.eof or (not data and not out):
                    self.ended = True
            out = out[:self.todo]
            self.todo -= len(out)
            if self.todo <= 0:
                self.ended = True
            if out:
                self.crc = zlib.crc32(out, self.crc)
            if self.ended and self.crc != self.info.CRC:
                raise BadZipFile("Bad CRC-32 for file %r" % self.name)
            self.buffer = out
        return len(self.buffer) > 0

    def _check(self):
        if self.closed:
            raise ValueError("read from closed file.")

    def readable(self):
        self._check()
        return True

    def seekable(self):
        if self.closed:
            raise ValueError("I/O operation on closed file.")
        return True

    def read(self, n=-1) -> bytes:
        self._check()
        want = 1 << 62
        if n is not None and n >= 0:
            want = n
        parts = []
        while want > 0:
            if self.at >= len(self.buffer) and not self._fill():
                break
            part = self.buffer[self.at:self.at + want]
            self.at += len(part)
            self.offset += len(part)
            want -= len(part)
            parts.append(part)
        return b"".join(parts)

    def read1(self, n=-1) -> bytes:
        self._check()
        if self.at >= len(self.buffer):
            self._fill()
        have = len(self.buffer) - self.at
        if n is not None and 0 <= n < have:
            have = n
        return self.read(have)

    def readinto(self, b):
        data = self.read(len(b))
        b[:len(data)] = data
        return len(data)

    def peek(self, n=1) -> bytes:
        self._check()
        if self.at >= len(self.buffer):
            self._fill()
        return self.buffer[self.at:]

    def readline(self, limit=-1) -> bytes:
        self._check()
        want = 1 << 62
        if limit is not None and limit >= 0:
            want = limit
        parts = []
        while want > 0:
            if self.at >= len(self.buffer) and not self._fill():
                break
            end = self.buffer.find(b"\n", self.at)
            stop = len(self.buffer)
            if end >= 0:
                stop = end + 1
            part = self.buffer[self.at:min(stop, self.at + want)]
            self.at += len(part)
            self.offset += len(part)
            want -= len(part)
            parts.append(part)
            if part.endswith(b"\n"):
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
            raise ValueError("tell on closed file.")
        return self.offset

    def seek(self, offset, whence=0):
        if self.closed:
            raise ValueError("seek on closed file.")
        if whence == 1:
            offset += self.offset
        elif whence == 2:
            offset += self.info.file_size
        elif whence != 0:
            raise ValueError("whence must be os.SEEK_SET (0), os.SEEK_CUR (1), or os.SEEK_END (2)")
        offset = max(0, min(offset, self.info.file_size))
        if offset < self.offset:
            self.restart()
        while self.offset < offset:
            if not self.read(min(offset - self.offset, _CHUNK)):
                break
        return self.offset

    def close(self):
        if not self.closed:
            self.closed = True
            self.buffer = b""
            self.owner._release()

    def __enter__(self):
        return self

    def __exit__(self, kind, value, trace):
        self.close()


class _Writer(io.BufferedIOBase):
    """A member that is open for writing."""

    def __init__(self, owner, info, zip64):
        self.owner = owner
        self.info = info
        self.zip64 = zip64
        self.closed = False
        self.crc = 0
        self.size = 0
        self.packed = 0
        self.packer = None
        if info.compress_type == ZIP_DEFLATED:
            level = -1
            if info.compress_level is not None:
                level = info.compress_level
            self.packer = zlib.compressobj(level, zlib.DEFLATED, -15)
        elif info.compress_type == ZIP_BZIP2:
            self.packer = bz2.BZ2Compressor(9 if info.compress_level is None else info.compress_level)
        elif info.compress_type == ZIP_LZMA:
            self.packer = _LzmaPacker()

    def writable(self):
        return True

    def write(self, data):
        if self.closed:
            raise ValueError("I/O operation on closed file.")
        if isinstance(data, str):
            raise TypeError("a bytes-like object is required, not 'str'")
        data = bytes(data)
        n = len(data)
        self.size += n
        self.crc = zlib.crc32(data, self.crc)
        if self.packer is not None:
            data = self.packer.compress(data)
            self.packed += len(data)
        self.owner._put(data)
        return n

    def writelines(self, lines):
        for line in lines:
            self.write(line)

    def close(self):
        if self.closed:
            return
        self.closed = True
        owner = self.owner
        info = self.info
        if self.packer is not None:
            data = self.packer.flush()
            self.packed += len(data)
            owner._put(data)
            info.compress_size = self.packed
        else:
            info.compress_size = self.size
        info.CRC = self.crc
        info.file_size = self.size
        owner._writing = False
        if not self.zip64:
            if self.size > ZIP64_LIMIT:
                raise RuntimeError("File size too large, try using force_zip64")
            if info.compress_size > ZIP64_LIMIT:
                raise RuntimeError("Compressed size too large, try using force_zip64")
        if info.flag_bits & 8:
            form = "<LLLL"
            if self.zip64:
                form = "<LLQQ"
            owner._put(struct.pack(form, 0x08074B50, info.CRC, info.compress_size, info.file_size))
            owner.start_dir = owner._where()
        else:
            owner.start_dir = owner._where()
            owner.fp.seek(info.header_offset)
            owner.fp.write(info.FileHeader(self.zip64))
            owner.fp.seek(owner.start_dir)
        owner.filelist.append(info)
        owner.NameToInfo[info.filename] = info

    def __enter__(self):
        return self

    def __exit__(self, kind, value, trace):
        self.close()


def _find_end(fp):
    """Where the end record starts, its fields and the comment, or None."""
    fp.seek(0, 2)
    size = fp.tell()
    if size < 22:
        return None
    n = min(size, 22 + ZIP_MAX_COMMENT)
    fp.seek(size - n)
    data = fp.read(n)
    at = data.rfind(b"PK\5\6")
    if at < 0 or at + 22 > len(data):
        return None
    fields = list(struct.unpack("<4s4H2LH", data[at:at + 22]))
    comment = data[at + 22:at + 22 + fields[7]]
    where = size - n + at
    if where >= 20:
        fp.seek(where - 20)
        locator = fp.read(20)
        if locator[:4] == b"PK\6\7":
            disk, _, disks = struct.unpack("<LQL", locator[4:])
            if disk != 0 or disks > 1:
                raise BadZipFile("zipfiles that span multiple disks are not supported")
            if where >= 76:
                fp.seek(where - 76)
                end64 = fp.read(56)
                if end64[:4] == b"PK\6\6":
                    f = struct.unpack("<QHHLLQQQQ", end64[4:])
                    fields[3] = f[5]
                    fields[4] = f[6]
                    fields[5] = f[7]
                    fields[6] = f[8]
                    where -= 76
    return where, fields[4], fields[5], fields[6], comment


def is_zipfile(filename: Any):
    """Does the file end as a ZIP archive does?"""
    try:
        if hasattr(filename, "read"):
            at = filename.tell()
            found = _find_end(filename) is not None
            filename.seek(at)
            return found
        with io.open(filename, "rb") as fp:
            return _find_end(fp) is not None
    except (OSError, BadZipFile):
        return False


class ZipFile:
    """A ZIP archive, open for reading or writing."""

    def __init__(self, file: Any, mode="r", compression=ZIP_STORED, allowZip64=True, compresslevel=None, *,
                 strict_timestamps=True, metadata_encoding=None):
        if mode not in ("r", "w", "x", "a"):
            raise ValueError("ZipFile requires mode 'r', 'w', 'x', or 'a'")
        _check_compression(compression)
        if metadata_encoding and mode != "r":
            raise ValueError("metadata_encoding is only supported for reading files")
        self.fp = None
        self.mode = mode
        self.compression = compression
        self.compresslevel = compresslevel
        self.debug = 0
        self.NameToInfo = {}
        self.filelist = []
        self.pwd = None
        self.start_dir = 0
        self.metadata_encoding = metadata_encoding
        self._comment = b""
        self._allow = allowZip64
        self._strict = strict_timestamps
        self._changed = False
        self._writing = False
        self._seekable = True
        self._readers = 0
        self._count = 0
        self._own = False
        self.filename = None
        opened = file
        if isinstance(file, str) or hasattr(file, "__fspath__"):
            self.filename = os.fspath(file)
            self._own = True
            if mode == "r":
                opened = io.open(self.filename, "rb")
            elif mode == "a" and os.path.exists(self.filename):
                opened = io.open(self.filename, "r+b")
            elif mode == "x":
                opened = io.open(self.filename, "x+b")
            else:
                opened = io.open(self.filename, "w+b")
        else:
            self.filename = getattr(file, "name", None)
        self.fp = opened
        try:
            if mode == "r":
                self._read_directory()
            elif mode == "a":
                try:
                    self._read_directory()
                    self.fp.seek(self.start_dir)
                except BadZipFile:
                    self.fp.seek(0, 2)
                    self._changed = True
                    self.start_dir = self.fp.tell()
            else:
                self._changed = True
                try:
                    self.start_dir = self.fp.tell()
                    self.fp.seek(self.start_dir)
                except (AttributeError, OSError):
                    self._seekable = False
        except:
            self._drop()
            raise

    def _drop(self):
        fp = self.fp
        self.fp = None
        if self._own and fp is not None:
            fp.close()

    def _release(self):
        self._readers -= 1
        if self._readers == 0 and self._closing:
            self._drop()

    _closing = False

    def __enter__(self):
        return self

    def __exit__(self, kind, value, trace):
        self.close()

    def __repr__(self):
        text = "<zipfile.ZipFile"
        if self.fp is None:
            return text + " [closed]>"
        if self._own:
            text += " filename=%r" % self.filename
        else:
            text += " file=%r" % self.fp
        return text + " mode=%r>" % self.mode

    def _put(self, data):
        self.fp.write(data)
        self._count += len(data)

    def _where(self):
        if self._seekable:
            return self.fp.tell()
        return self._count

    def _read_directory(self):
        fp = self.fp
        try:
            found = _find_end(fp)
        except OSError:
            raise BadZipFile("File is not a zip file") from None
        if found is None:
            raise BadZipFile("File is not a zip file")
        where, count, size, offset, comment = found
        self._comment = comment
        # bytes in front of the archive move every offset in it
        shift = where - size - offset
        self.start_dir = offset + shift
        if self.start_dir < 0:
            raise BadZipFile("Bad offset for central directory")
        fp.seek(self.start_dir)
        data = fp.read(size)
        at = 0
        while at < size:
            head = data[at:at + 46]
            if len(head) != 46:
                raise BadZipFile("Truncated central directory")
            f = struct.unpack("<4s4B4HL2L5H2L", head)
            if f[0] != b"PK\1\2":
                raise BadZipFile("Bad magic number for central directory")
            flags = f[5]
            at += 46
            raw = data[at:at + f[12]]
            at += f[12]
            if flags & 0x800:
                name = raw.decode("utf-8")
            else:
                name = raw.decode(self.metadata_encoding or "cp437")
            extra = data[at:at + f[13]]
            at += f[13]
            note = data[at:at + f[14]]
            at += f[14]
            t = f[7]
            d = f[8]
            info = ZipInfo(name)
            info.extra = extra
            info.comment = note
            info.create_version = f[1]
            info.create_system = f[2]
            info.extract_version = f[3]
            info.reserved = f[4]
            info.flag_bits = flags
            info.compress_type = f[6]
            info._raw_time = t
            info.CRC = f[9]
            info.compress_size = f[10]
            info.file_size = f[11]
            info.volume = f[15]
            info.internal_attr = f[16]
            info.external_attr = f[17]
            info.header_offset = f[18]
            if info.extract_version > 63:
                raise NotImplementedError("zip file version %.1f" % (info.extract_version / 10))
            info.date_time = ((d >> 9) + 1980, (d >> 5) & 15, d & 31, t >> 11, (t >> 5) & 63, (t & 31) * 2)
            info._sizes_from_extra(extra)
            info.header_offset += shift
            self.filelist.append(info)
            self.NameToInfo[info.filename] = info

    def namelist(self):
        return [info.filename for info in self.filelist]

    def infolist(self):
        return self.filelist

    def printdir(self, file=None):
        out = file
        if out is None:
            out = sys.stdout
        out.write("%-46s %19s %12s\n" % ("File Name", "Modified    ", "Size"))
        for info in self.filelist:
            date = "%d-%02d-%02d %02d:%02d:%02d" % info.date_time[:6]
            out.write("%-46s %s %12d\n" % (info.filename, date, info.file_size))

    def testzip(self):
        """The name of the first bad member, or None."""
        for info in self.filelist:
            try:
                with self.open(info.filename, "r") as f:
                    while f.read(1 << 20):
                        pass
            except BadZipFile:
                return info.filename
        return None

    def getinfo(self, name):
        info = self.NameToInfo.get(name)
        if info is None:
            raise KeyError("There is no item named %r in the archive" % name)
        return info

    def setpassword(self, pwd):
        if pwd and not isinstance(pwd, bytes):
            raise TypeError("pwd: expected bytes, got %s" % type(pwd).__name__)
        self.pwd = pwd or None

    @property
    def comment(self):
        return self._comment

    @comment.setter
    def comment(self, text):
        if not isinstance(text, bytes):
            raise TypeError("comment: expected bytes, got %s" % type(text).__name__)
        self._comment = text[:ZIP_MAX_COMMENT]
        self._changed = True

    def read(self, name, pwd=None) -> bytes:
        with self.open(name, "r", pwd) as f:
            return f.read()

    def open(self, name: Any, mode="r", pwd=None, *, force_zip64=False):
        """A member as a file, for reading or (with "w") for writing."""
        if mode not in ("r", "w"):
            raise ValueError('open() requires mode "r" or "w"')
        if pwd and mode == "w":
            raise ValueError("pwd is only supported for reading files")
        if self.fp is None:
            raise ValueError("Attempt to use ZIP archive that was already closed")
        if isinstance(name, ZipInfo):
            info = name
        elif mode == "w":
            info = ZipInfo(name)
            info.compress_type = self.compression
            info.compress_level = self.compresslevel
        else:
            info = self.getinfo(name)
        if mode == "w":
            return self._open_to_write(info, force_zip64)
        if self._writing:
            raise ValueError("Can't read from the ZIP file while there is an open writing handle on it. "
                             "Close the writing handle before trying to read.")
        fp = self.fp
        fp.seek(info.header_offset)
        head = fp.read(30)
        if len(head) != 30:
            raise BadZipFile("Truncated file header")
        if head[:4] != b"PK\3\4":
            raise BadZipFile("Bad magic number for file header")
        flags, kind = struct.unpack("<HH", head[6:10])
        nlen, xlen = struct.unpack("<HH", head[26:30])
        raw = fp.read(nlen)
        if flags & 0x20:
            raise NotImplementedError("compressed patched data (flag bit 5)")
        if flags & 0x40:
            raise NotImplementedError("strong encryption (flag bit 6)")
        if flags & 0x800:
            there = raw.decode("utf-8")
        else:
            there = raw.decode(self.metadata_encoding or "cp437")
        if there != info.orig_filename:
            raise BadZipFile("File name in directory %r and header %r differ." % (info.orig_filename, raw))
        key = None
        if info.flag_bits & 1:
            key = pwd or self.pwd
            if key and not isinstance(key, bytes):
                raise TypeError("pwd: expected bytes, got %s" % type(key).__name__)
            if not key:
                raise RuntimeError("File %r is encrypted, password required for extraction" % info.orig_filename)
        if info.compress_type not in (ZIP_STORED, ZIP_DEFLATED, ZIP_BZIP2, ZIP_LZMA):
            raise NotImplementedError("compression type %d (%s)" % (info.compress_type, _NAMES.get(info.compress_type, "unknown")))
        f = ZipExtFile(self, info, info.header_offset + 30 + nlen + xlen, key)
        self._readers += 1
        return f

    def _open_to_write(self, info, force):
        if force and not self._allow:
            raise ValueError("force_zip64 is True, but allowZip64 was False when opening the ZIP file.")
        if self._writing:
            raise ValueError("Can't write to the ZIP file while there is another write handle open on it. "
                             "Close the first handle before opening another.")
        info.compress_size = 0
        info.CRC = 0
        info.flag_bits = 0
        if info.compress_type == ZIP_LZMA:
            info.flag_bits = 2          # its end is marked in the data
        if not self._seekable:
            info.flag_bits |= 8
        if not info.external_attr:
            info.external_attr = 0o600 << 16
        zip64 = force or info.file_size * 1.05 > ZIP64_LIMIT
        if not self._allow and zip64:
            raise LargeZipFile("Filesize would require ZIP64 extensions")
        if self._seekable:
            self.fp.seek(self.start_dir)
        info.header_offset = self._where()
        self._check_new(info)
        self._changed = True
        self._put(info.FileHeader(zip64))
        self._writing = True
        return _Writer(self, info, zip64)

    def _check_new(self, info):
        if info.filename in self.NameToInfo:
            import warnings
            warnings.warn("Duplicate name: %r" % info.filename, stacklevel=3)
        if self.mode not in ("w", "x", "a"):
            raise ValueError("write() requires mode 'w', 'x', or 'a'")
        if self.fp is None:
            raise ValueError("Attempt to write ZIP archive that was already closed")
        _check_compression(info.compress_type)
        if not self._allow:
            if len(self.filelist) >= ZIP_FILECOUNT_LIMIT:
                raise LargeZipFile("Files count would require ZIP64 extensions")
            if info.file_size > ZIP64_LIMIT:
                raise LargeZipFile("Filesize would require ZIP64 extensions")
            if info.header_offset > ZIP64_LIMIT:
                raise LargeZipFile("Zipfile size would require ZIP64 extensions")

    def extract(self, member, path=None, pwd=None):
        """Write a member to disk below path; the answer is its file's name."""
        if path is None:
            path = os.getcwd()
        else:
            path = os.fspath(path)
        return self._extract(member, path, pwd)

    def extractall(self, path=None, members=None, pwd=None):
        if members is None:
            members = self.namelist()
        if path is None:
            path = os.getcwd()
        else:
            path = os.fspath(path)
        for member in members:
            self._extract(member, path, pwd)

    def _extract(self, member: Any, target, pwd):
        if isinstance(member, ZipInfo):
            info = member
        else:
            info = self.getinfo(member)
        # nothing may land outside the target
        parts = [p for p in info.filename.split("/") if p not in ("", ".", "..")]
        if not parts:
            if info.is_dir():
                return target
            raise ValueError("Empty filename.")
        target = os.path.normpath(os.path.join(target, "/".join(parts)))
        above = os.path.dirname(target)
        if above and not os.path.exists(above):
            os.makedirs(above, exist_ok=True)
        if info.is_dir():
            if not os.path.isdir(target):
                try:
                    os.mkdir(target)
                except FileExistsError:
                    if not os.path.isdir(target):
                        raise
            return target
        with self.open(info, "r", pwd) as source:
            with io.open(target, "wb") as out:
                shutil.copyfileobj(source, out)
        return target

    def write(self, filename, arcname=None, compress_type=None, compresslevel=None):
        """Add a file from disk."""
        if self.fp is None:
            raise ValueError("Attempt to write to ZIP archive that was already closed")
        if self._writing:
            raise ValueError("Can't write to ZIP archive while an open writing handle exists")
        info = ZipInfo.from_file(filename, arcname, strict_timestamps=self._strict)
        if info.is_dir():
            self._add_directory(info)
            return
        info.compress_type = self.compression
        if compress_type is not None:
            info.compress_type = compress_type
        info.compress_level = self.compresslevel
        if compresslevel is not None:
            info.compress_level = compresslevel
        with io.open(filename, "rb") as source:
            with self.open(info, "w") as out:
                shutil.copyfileobj(source, out, 1024 * 8)

    def writestr(self, zinfo_or_arcname: Any, data: Any, compress_type=None, compresslevel=None):
        """Add a member from bytes, or from text as UTF-8."""
        if isinstance(data, str):
            data = data.encode("utf-8")
        if isinstance(zinfo_or_arcname, ZipInfo):
            info = zinfo_or_arcname
        else:
            now = time.localtime(time.time())
            info = ZipInfo(zinfo_or_arcname, (now[0], now[1], now[2], now[3], now[4], now[5]))
            info.compress_type = self.compression
            info.compress_level = self.compresslevel
            if info.filename.endswith("/"):
                info.external_attr = 0o40775 << 16
                info.external_attr |= 0x10
            else:
                info.external_attr = 0o600 << 16
        if self.fp is None:
            raise ValueError("Attempt to write to ZIP archive that was already closed")
        if self._writing:
            raise ValueError("Can't write to ZIP archive while an open writing handle exists.")
        if compress_type is not None:
            info.compress_type = compress_type
        if compresslevel is not None:
            info.compress_level = compresslevel
        info.file_size = len(data)
        with self.open(info, "w") as out:
            out.write(data)

    def mkdir(self, zinfo_or_directory_name: Any, mode=511):
        """Add a directory."""
        if isinstance(zinfo_or_directory_name, ZipInfo):
            info = zinfo_or_directory_name
            if not info.is_dir():
                raise ValueError("The given ZipInfo does not describe a directory")
        elif isinstance(zinfo_or_directory_name, str):
            name = zinfo_or_directory_name
            if not name.endswith("/"):
                name += "/"
            info = ZipInfo(name)
            info.external_attr = ((0o40000 | mode) & 0xFFFF) << 16
            info.external_attr |= 0x10
        else:
            raise TypeError("Expected type str or ZipInfo")
        self._add_directory(info)

    def _add_directory(self, info):
        info.compress_size = 0
        info.CRC = 0
        info.file_size = 0
        if self._seekable:
            self.fp.seek(self.start_dir)
        info.header_offset = self._where()
        self._check_new(info)
        self._changed = True
        self.filelist.append(info)
        self.NameToInfo[info.filename] = info
        self._put(info.FileHeader(False))
        self.start_dir = self._where()

    def close(self):
        """Write the directory, if there is something to write, and let go."""
        if self.fp is None:
            return
        if self._writing:
            raise ValueError("Can't close the ZIP file while there is an open writing handle on it. "
                             "Close the writing handle before closing the zip.")
        try:
            if self.mode in ("w", "x", "a") and self._changed:
                if self._seekable:
                    self.fp.seek(self.start_dir)
                self._write_directory()
        finally:
            self._closing = True
            if self._readers <= 0:
                self._drop()

    def _write_directory(self):
        for info in self.filelist:
            clock, day = info._when()
            wide = []
            size = info.file_size
            packed = info.compress_size
            if size > ZIP64_LIMIT or packed > ZIP64_LIMIT:
                wide += [size, packed]
                size = _MAX32
                packed = _MAX32
            offset = info.header_offset
            if offset > ZIP64_LIMIT:
                wide.append(offset)
                offset = _MAX32
            extra = info.extra
            least = 0
            if wide:
                extra = struct.pack("<HH", 1, 8 * len(wide))
                for value in wide:
                    extra += struct.pack("<Q", value)
                extra += _without_zip64(info.extra)
                least = 45
            made = max(least, info.create_version)
            needs = max(least, info.extract_version)
            name, flags = info._name()
            self._put(struct.pack("<4s4B4HL2L5H2L", b"PK\1\2", made, info.create_system, needs, info.reserved,
                                  flags, info.compress_type, clock, day, info.CRC, packed, size,
                                  len(name), len(extra), len(info.comment), 0, info.internal_attr,
                                  info.external_attr, offset))
            self._put(name)
            self._put(extra)
            self._put(info.comment)
        end = self._where()
        count = len(self.filelist)
        size = end - self.start_dir
        offset = self.start_dir
        if count > ZIP_FILECOUNT_LIMIT or offset > ZIP64_LIMIT or size > ZIP64_LIMIT:
            if not self._allow:
                raise LargeZipFile("Central directory would require ZIP64 extensions")
            self._put(struct.pack("<4sQ2H2L4Q", b"PK\6\6", 44, 45, 45, 0, 0, count, count, size, offset))
            self._put(struct.pack("<4sLQL", b"PK\6\7", 0, end, 1))
            count = min(count, 0xFFFF)
            size = min(size, _MAX32)
            offset = min(offset, _MAX32)
        self._put(struct.pack("<4s4H2LH", b"PK\5\6", 0, 0, count, count, size, offset, len(self._comment)))
        self._put(self._comment)
        if self.mode == "a" and self._seekable:
            self.fp.truncate()
        self.fp.flush()


def _without_zip64(extra) -> bytes:
    """An extra field without its ZIP64 part."""
    out = b""
    at = 0
    while at + 4 <= len(extra):
        kind, n = struct.unpack("<HH", extra[at:at + 4])
        if kind != 1:
            out += extra[at:at + 4 + n]
        at += 4 + n
    return out + extra[at:]
