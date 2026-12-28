# SPDX-License-Identifier: 0BSD
"""Tar archives: ustar, GNU long names and pax headers; plain, gzip, bzip2 or xz."""
import io
import os
import shutil
import stat
import time
from typing import Any

NUL = b"\0"
BLOCKSIZE = 512
RECORDSIZE = BLOCKSIZE * 20
GNU_MAGIC = b"ustar  \0"
POSIX_MAGIC = b"ustar\x0000"

REGTYPE = b"0"
AREGTYPE = b"\0"
LNKTYPE = b"1"
SYMTYPE = b"2"
CHRTYPE = b"3"
BLKTYPE = b"4"
DIRTYPE = b"5"
FIFOTYPE = b"6"
CONTTYPE = b"7"
GNUTYPE_LONGNAME = b"L"
GNUTYPE_LONGLINK = b"K"
GNUTYPE_SPARSE = b"S"
XHDTYPE = b"x"
XGLTYPE = b"g"

USTAR_FORMAT = 0
GNU_FORMAT = 1
PAX_FORMAT = 2
DEFAULT_FORMAT = PAX_FORMAT
ENCODING = "utf-8"


class TarError(Exception):
    pass


class ReadError(TarError):
    pass


class CompressionError(TarError):
    pass


class StreamError(TarError):
    pass


class ExtractError(TarError):
    pass


class HeaderError(TarError):
    pass


class FilterError(TarError):
    pass


class AbsolutePathError(FilterError):
    pass


class OutsideDestinationError(FilterError):
    pass


class SpecialFileError(FilterError):
    pass


class AbsoluteLinkError(FilterError):
    pass


class LinkOutsideDestinationError(FilterError):
    pass


def _text(field: bytes):
    n = field.find(NUL)
    return (field if n < 0 else field[:n]).decode("utf-8", "surrogateescape")


def _number(field: bytes):
    if field[0] in (0o200, 0o377):
        n = 0
        for b in field[1:]:
            n = n * 256 + b
        return n - 256 ** (len(field) - 1) if field[0] == 0o377 else n
    s = _text(field).strip()
    try:
        return int(s, 8) if s else 0
    except ValueError:
        raise HeaderError("invalid header")


def _put_text(s: str, n):
    b = s.encode("utf-8", "surrogateescape")
    return b[:n] + NUL * (n - len(b))


def _put_number(v, n, fmt):
    v = int(v)
    if 0 <= v < 8 ** (n - 1):
        return ("%0*o" % (n - 1, v)).encode() + NUL
    if fmt != GNU_FORMAT or not -256 ** (n - 1) <= v < 256 ** (n - 1):
        raise ValueError("overflow in number field")
    head = 0o200 if v >= 0 else 0o377
    if v < 0:
        v += 256 ** (n - 1)
    out = []
    for i in range(n - 1):
        out.append(v & 255)
        v >>= 8
    out.append(head)
    out.reverse()
    return bytes(out)


def _checksum(block: bytes):
    return 256 + sum(block[:148]) + sum(block[156:512])


def _padding(n):
    return NUL * (-n % BLOCKSIZE)


class TarInfo:
    """One member: its header, without the data."""

    def __init__(self, name=""):
        self.name = name
        self.mode = 0o644
        self.uid = 0
        self.gid = 0
        self.size = 0
        self.mtime = 0
        self.chksum = 0
        self.type = REGTYPE
        self.linkname = ""
        self.uname = ""
        self.gname = ""
        self.devmajor = 0
        self.devminor = 0
        self.offset = 0
        self.offset_data = 0
        self.pax_headers = {}

    @property
    def path(self):
        return self.name

    @property
    def linkpath(self):
        return self.linkname

    def __repr__(self):
        return "<TarInfo %r at %#x>" % (self.name, id(self))

    def isfile(self):
        return self.isreg()

    def isreg(self):
        return self.type in (REGTYPE, AREGTYPE, CONTTYPE, GNUTYPE_SPARSE)

    def isdir(self):
        return self.type == DIRTYPE

    def issym(self):
        return self.type == SYMTYPE

    def islnk(self):
        return self.type == LNKTYPE

    def ischr(self):
        return self.type == CHRTYPE

    def isblk(self):
        return self.type == BLKTYPE

    def isfifo(self):
        return self.type == FIFOTYPE

    def issparse(self):
        return self.type == GNUTYPE_SPARSE

    def isdev(self):
        return self.type in (CHRTYPE, BLKTYPE, FIFOTYPE)

    def replace(self, **changes):
        return self._changed(changes)

    def _changed(self, changes):
        out = TarInfo(self.name)
        for k in ("mode", "uid", "gid", "size", "mtime", "chksum", "type", "linkname", "uname",
                  "gname", "devmajor", "devminor", "offset", "offset_data"):
            setattr(out, k, getattr(self, k))
        out.pax_headers = dict(self.pax_headers)
        for k in changes:
            if k != "deep":
                setattr(out, k, changes[k])
        return out

    def _header(self, name, linkname, prefix, kind, size, mtime, fmt):
        magic = GNU_MAGIC if fmt == GNU_FORMAT else POSIX_MAGIC
        special = kind in (CHRTYPE, BLKTYPE)
        block = (_put_text(name, 100) + _put_number(self.mode & 0o7777, 8, fmt) +
                 _put_number(self.uid, 8, fmt) + _put_number(self.gid, 8, fmt) +
                 _put_number(size, 12, fmt) + _put_number(mtime, 12, fmt) + b"        " +
                 kind + _put_text(linkname, 100) + magic + _put_text(self.uname, 32) +
                 _put_text(self.gname, 32) +
                 (_put_number(self.devmajor, 8, fmt) + _put_number(self.devminor, 8, fmt)
                  if special else NUL * 16) +
                 _put_text(prefix, 155))
        block += NUL * (BLOCKSIZE - len(block))
        return block[:148] + ("%06o" % _checksum(block)).encode() + b"\0 " + block[156:]

    def tobuf(self, format=DEFAULT_FORMAT, encoding=ENCODING, errors="surrogateescape"):
        name = self.name
        if self.isdir() and name[-1:] != "/":
            name += "/"
        size = self.size
        if format == GNU_FORMAT:
            out = b""
            for text, kind in ((self.linkname, GNUTYPE_LONGLINK), (name, GNUTYPE_LONGNAME)):
                raw = text.encode("utf-8", "surrogateescape")
                if len(raw) > 100:
                    raw += NUL
                    t = TarInfo("././@LongLink")
                    t.mode = 0
                    out += t._header(t.name, "", "", kind, len(raw), 0, format) + raw + _padding(len(raw))
            return out + self._header(name, self.linkname, "", self.type, size, int(self.mtime), format)
        prefix = ""
        short = name
        raw = name.encode("utf-8", "surrogateescape")
        if format == USTAR_FORMAT:
            if len(self.linkname.encode("utf-8", "surrogateescape")) > 100:
                raise ValueError("linkname is too long")
            if len(raw) > 100:
                parts = name.split("/")
                for i in range(1, len(parts)):
                    prefix = "/".join(parts[:i])
                    short = "/".join(parts[i:])
                    if len(prefix.encode()) <= 155 and len(short.encode()) <= 100:
                        break
                else:
                    raise ValueError("name is too long")
            return self._header(short, self.linkname, prefix, self.type, size, int(self.mtime), format)
        pax = dict(self.pax_headers)
        if "path" not in pax and (len(raw) > 100 or not name.isascii()):
            pax["path"] = name
        link = self.linkname.encode("utf-8", "surrogateescape")
        if "linkpath" not in pax and (len(link) > 100 or not self.linkname.isascii()):
            pax["linkpath"] = self.linkname
        for key, text in (("uname", self.uname), ("gname", self.gname)):
            if key not in pax and (len(text) > 32 or not text.isascii()):
                pax[key] = text
        copy = self
        for key, digits in (("uid", 8), ("gid", 8), ("size", 12)):
            v = getattr(self, key)
            if not 0 <= v < 8 ** (digits - 1):
                pax[key] = str(v)
                if copy is self:
                    copy = self._changed({})
                setattr(copy, key, 0)
        size = copy.size
        mtime = self.mtime
        if isinstance(mtime, float):
            if "mtime" not in pax:
                pax["mtime"] = str(mtime)
            mtime = int(round(mtime))
        if not 0 <= mtime < 8 ** 11:
            pax["mtime"] = str(self.mtime)
            mtime = 0
        head = b""
        if pax:
            head = _pax_block(pax, XHDTYPE)
        safe = name.encode("ascii", "replace").decode()
        return head + copy._header(safe[:100], self.linkname.encode("ascii", "replace").decode()[:100],
                                   "", self.type, size, mtime, format)


def _pax_block(pax: Any, kind):
    records = b""
    for key in pax:
        body = b" " + key.encode() + b"=" + str(pax[key]).encode("utf-8", "surrogateescape") + b"\n"
        n = len(body)
        total = n + len(str(n))
        if n + len(str(total)) != total:
            total = n + len(str(total))
        records += str(total).encode() + body
    t = TarInfo("././@PaxHeader")
    t.mode = 0
    return t._header(t.name, "", "", kind, len(records), 0, USTAR_FORMAT) + records + _padding(len(records))


class ExFileObject:
    """A member's data, read out of the archive."""

    def __init__(self, tar: Any, member: Any):
        self._file = tar.fileobj
        self._start = member.offset_data
        self.size = member.size
        self.name = member.name
        self.mode = "r"
        self._pos = 0
        self.closed = False

    def readable(self):
        return True

    def seekable(self):
        return True

    def writable(self):
        return False

    def read(self, size=-1):
        if self.closed:
            raise ValueError("I/O operation on closed file")
        left = max(self.size - self._pos, 0)
        n = left if size is None or size < 0 or size > left else size
        if n == 0:
            return b""
        self._file.seek(self._start + self._pos)
        data = self._file.read(n)
        if len(data) != n:
            raise ReadError("unexpected end of data")
        self._pos += n
        return data

    def readline(self, limit=-1):
        parts = []
        while True:
            chunk = self.read(512)
            if not chunk:
                break
            cut = chunk.find(b"\n")
            if cut >= 0:
                self._pos -= len(chunk) - cut - 1
                parts.append(chunk[:cut + 1])
                break
            parts.append(chunk)
        return b"".join(parts)

    def readlines(self):
        out = []
        while True:
            line = self.readline()
            if not line:
                return out
            out.append(line)

    def __iter__(self):
        return iter(self.readlines())

    def seek(self, pos, whence=0):
        if whence == 1:
            pos += self._pos
        elif whence == 2:
            pos += self.size
        self._pos = max(pos, 0)
        return self._pos

    def tell(self):
        return self._pos

    def close(self):
        self.closed = True

    def __enter__(self):
        return self

    def __exit__(self, a, b, c):
        self.close()
        return False


def _checked(member: Any, dest, for_data):
    name = member.name
    changes = {}
    if name[:1] == "/":
        name = name.lstrip("/")
        changes["name"] = name
    if os.path.isabs(name):
        raise AbsolutePathError("member %r has an absolute path" % (member.name,))
    root = os.path.realpath(dest)
    target = os.path.realpath(os.path.join(root, name))
    if target != root and not target.startswith(root.rstrip("/") + "/"):
        raise OutsideDestinationError("%r would be extracted to %r, which is outside the destination" % (
            member.name, target))
    mode = member.mode & 0o755
    if for_data:
        if member.isreg() or member.islnk():
            if not mode & 0o100:
                mode &= ~0o111
            mode |= 0o600
        elif member.isdir() or member.issym():
            mode = None
        else:
            raise SpecialFileError("%r is a special file" % (member.name,))
        changes["uid"] = None
        changes["gid"] = None
        changes["uname"] = None
        changes["gname"] = None
        if member.issym() or member.islnk():
            link = member.linkname
            if os.path.isabs(link):
                raise AbsoluteLinkError("%r is a link to an absolute path" % (member.name,))
            base = os.path.join(root, os.path.dirname(name)) if member.issym() else root
            target = os.path.realpath(os.path.join(base, link))
            if target != root and not target.startswith(root.rstrip("/") + "/"):
                raise LinkOutsideDestinationError(
                    "%r would link to %r, which is outside the destination" % (member.name, target))
    changes["mode"] = mode
    return member._changed(changes)


def fully_trusted_filter(member: Any, dest_path):
    return member


def tar_filter(member: Any, dest_path):
    return _checked(member, dest_path, False)


def data_filter(member: Any, dest_path):
    return _checked(member, dest_path, True)


class TarFile:
    def __init__(self, name: Any = None, mode="r", fileobj: Any = None, format=None,
                 tarinfo=None, dereference=False, ignore_zeros=False, encoding=None,
                 errors="surrogateescape", pax_headers=None, debug=0, errorlevel=1):
        self.debug = debug
        self.errorlevel = errorlevel
        if mode not in ("r", "a", "w", "x"):
            raise ValueError("mode must be 'r', 'a', 'w' or 'x'")
        self.mode = mode
        self._own = False
        self._outer = None
        if fileobj is None:
            fileobj = io.open(name, {"r": "rb", "a": "r+b", "w": "wb", "x": "xb"}[mode])
            self._own = True
        self.name = os.path.abspath(name) if name else None
        self.fileobj = fileobj
        self.format = DEFAULT_FORMAT if format is None else format
        self.dereference = dereference
        self.ignore_zeros = ignore_zeros
        self.pax_headers = dict(pax_headers) if pax_headers else {}
        self.members = []
        self.closed = False
        self.offset = fileobj.tell() if mode != "w" else 0
        self._loaded = False
        self._links = {}
        self.extraction_filter = None
        if mode == "r":
            self._first()
        elif mode == "a":
            while self.next() is not None:
                pass
            fileobj.seek(self.offset)
        else:
            self._loaded = True
            if self.pax_headers:
                self._write(_pax_block(self.pax_headers, XGLTYPE))

    def _first(self):
        """The first header is read at once, so that what is no archive fails here."""
        start = self.offset
        info = self.next()
        self._at = 0
        if info is None and start == self.offset:
            self.fileobj.seek(start)
            if not self.fileobj.read(1):
                raise ReadError("empty file")

    # Reading

    def _block(self):
        self.fileobj.seek(self.offset)
        return self.fileobj.read(BLOCKSIZE)

    def _data(self, size):
        data = self.fileobj.read(size)
        self.offset += size + (-size % BLOCKSIZE)
        return data

    def _header(self):
        """The next member, or None; long names and pax headers before it are used."""
        longname = None
        longlink = None
        pax = {}
        start = self.offset
        while True:
            buf = self._block()
            if len(buf) == 0:
                return None
            if len(buf) != BLOCKSIZE:
                raise ReadError("unexpected end of data" if self.members else "truncated header")
            if buf.count(NUL) == BLOCKSIZE:
                if self.ignore_zeros:
                    self.offset += BLOCKSIZE
                    start = self.offset
                    continue
                return None
            try:
                chksum = _number(buf[148:156])
                if chksum != _checksum(buf):
                    raise HeaderError("bad checksum")
            except HeaderError as e:
                if self.ignore_zeros:
                    self.offset += BLOCKSIZE
                    continue
                if self.members:
                    return None
                raise ReadError(str(e))
            kind = buf[156:157]
            size = _number(buf[124:136])
            self.offset += BLOCKSIZE
            if kind == GNUTYPE_LONGNAME:
                longname = _text(self._data(size))
                continue
            if kind == GNUTYPE_LONGLINK:
                longlink = _text(self._data(size))
                continue
            if kind in (XHDTYPE, XGLTYPE):
                records = self._data(size)
                found = {}
                at = 0
                while at < len(records) and records[at] != 0:
                    space = records.index(b" ", at)
                    n = int(records[at:space])
                    key, value = records[space + 1:at + n - 1].split(b"=", 1)
                    found[key.decode()] = value.decode("utf-8", "surrogateescape")
                    at += n
                if kind == XGLTYPE:
                    self.pax_headers.update(found)
                else:
                    pax = found
                continue
            break
        t = TarInfo(_text(buf[0:100]))
        t.offset = start
        t.offset_data = self.offset
        t.mode = _number(buf[100:108])
        t.uid = _number(buf[108:116])
        t.gid = _number(buf[116:124])
        t.size = size
        t.mtime = _number(buf[136:148])
        t.chksum = chksum
        t.type = kind
        t.linkname = _text(buf[157:257])
        t.uname = _text(buf[265:297])
        t.gname = _text(buf[297:329])
        t.devmajor = _number(buf[329:337])
        t.devminor = _number(buf[337:345])
        prefix = _text(buf[345:500])
        if kind == AREGTYPE and t.name[-1:] == "/":
            t.type = DIRTYPE
        if prefix and buf[257:265] != GNU_MAGIC:
            t.name = prefix + "/" + t.name
        if longname is not None:
            t.name = longname
        if longlink is not None:
            t.linkname = longlink
        if self.pax_headers or pax:
            merged = dict(self.pax_headers)
            merged.update(pax)
            t.pax_headers = merged
            if "path" in merged:
                t.name = merged["path"]
            if "linkpath" in merged:
                t.linkname = merged["linkpath"]
            if "uname" in merged:
                t.uname = merged["uname"]
            if "gname" in merged:
                t.gname = merged["gname"]
            if "uid" in merged:
                t.uid = int(merged["uid"])
            if "gid" in merged:
                t.gid = int(merged["gid"])
            if "size" in merged:
                t.size = int(merged["size"])
            if "mtime" in merged:
                t.mtime = float(merged["mtime"])
        if t.isdir() or t.name[-1:] == "/":
            t.name = t.name.rstrip("/")
        if t.isreg() or t.type not in (LNKTYPE, SYMTYPE, CHRTYPE, BLKTYPE, DIRTYPE, FIFOTYPE):
            self.offset += t.size + (-t.size % BLOCKSIZE)
        return t

    def next(self):
        self._check()
        if self._loaded:
            return None
        t = self._header()
        if t is None:
            self._loaded = True
            return None
        self.members.append(t)
        return t

    def _check(self, mode=None):
        if self.closed:
            raise OSError("TarFile is closed")
        if mode is not None and self.mode not in mode:
            raise OSError("bad operation for mode %r" % (self.mode,))

    def getmembers(self):
        self._check()
        while self.next() is not None:
            pass
        return self.members

    def getnames(self):
        return [t.name for t in self.getmembers()]

    def getmember(self, name):
        found = None
        for t in self.getmembers():
            if t.name == name.rstrip("/"):
                found = t
        if found is None:
            raise KeyError("filename %r not found" % (name,))
        return found

    def __iter__(self):
        i = 0
        while True:
            if i >= len(self.members) and self.next() is None:
                return
            yield self.members[i]
            i += 1

    def _member(self, member: Any):
        return self.getmember(member) if isinstance(member, str) else member

    def extractfile(self, member: Any):
        self._check("r")
        t = self._member(member)
        if t.isreg() or t.type not in (LNKTYPE, SYMTYPE, CHRTYPE, BLKTYPE, DIRTYPE, FIFOTYPE):
            return ExFileObject(self, t)
        if t.islnk() or t.issym():
            return self.extractfile(self._target(t))
        return None

    def _target(self, t: Any):
        name = t.linkname
        if t.issym():
            name = os.path.normpath("/".join([p for p in (os.path.dirname(t.name), name) if p]))
        found = None
        for m in self.getmembers():
            if m is t and t.islnk():
                break
            if m.name == name:
                found = m
        if found is None:
            raise KeyError("linkname %r not found" % (name,))
        return found

    def _filter(self, filter: Any):
        if filter is None:
            filter = self.extraction_filter
            if filter is None:
                return data_filter
        if isinstance(filter, str):
            if filter == "data":
                return data_filter
            if filter == "tar":
                return tar_filter
            if filter == "fully_trusted":
                return fully_trusted_filter
            raise ValueError("filter %r not found" % (filter,))
        return filter

    def extractall(self, path=".", members: Any = None, *, numeric_owner=False, filter: Any = None):
        f = self._filter(filter)
        folders = []
        for m in (self.getmembers() if members is None else members):
            t = f(self._member(m), path)
            if t is None:
                continue
            if t.isdir():
                folders.append(t)
            self._extract(t, path, not t.isdir(), numeric_owner)
        folders.sort(key=lambda t: t.name, reverse=True)
        for t in folders:
            self._attributes(t, os.path.join(path, t.name), numeric_owner)

    def extract(self, member: Any, path="", set_attrs=True, *, numeric_owner=False,
                filter: Any = None):
        t = self._filter(filter)(self._member(member), path)
        if t is not None:
            self._extract(t, path, set_attrs, numeric_owner)

    def _extract(self, t: Any, path, set_attrs, numeric_owner):
        self._check("r")
        target = os.path.join(path, t.name).rstrip("/")
        above = os.path.dirname(target)
        if above and not os.path.exists(above):
            os.makedirs(above, exist_ok=True)
        if t.isdir():
            if not os.path.isdir(target):
                os.mkdir(target, 0o700 if t.mode is not None else 0o777)
        elif t.isfifo():
            os.mkfifo(target)
        elif t.ischr() or t.isblk():
            raise ExtractError("special devices not supported by system")
        elif t.issym():
            if os.path.lexists(target):
                os.unlink(target)
            os.symlink(t.linkname, target)
            return
        elif t.islnk() and os.path.exists(os.path.join(path, t.linkname)):
            if os.path.lexists(target):
                os.unlink(target)
            os.link(os.path.join(path, t.linkname), target)
        else:
            source = self._target(t) if t.islnk() else t
            if os.path.islink(target):
                os.unlink(target)
            self.fileobj.seek(source.offset_data)
            left = source.size
            with io.open(target, "wb") as out:
                while left > 0:
                    data = self.fileobj.read(min(left, 65536))
                    if not data:
                        raise ReadError("unexpected end of data")
                    out.write(data)
                    left -= len(data)
        if set_attrs:
            self._attributes(t, target, numeric_owner)

    def _attributes(self, t: Any, target, numeric_owner):
        if t.uid is not None and os.geteuid() == 0:
            os.lchown(target, t.uid, t.gid)
        if t.mode is not None:
            os.chmod(target, t.mode)
        if t.mtime is not None:
            os.utime(target, (t.mtime, t.mtime))

    def list(self, verbose=True, *, members=None):
        for t in (self.getmembers() if members is None else members):
            line = ""
            if verbose:
                kinds = {SYMTYPE: 0o120000, DIRTYPE: 0o040000, CHRTYPE: 0o020000,
                         BLKTYPE: 0o060000, FIFOTYPE: 0o010000}
                line = stat.filemode(kinds.get(t.type, 0o100000) | t.mode) + " "
                line += "%s/%s " % (t.uname or t.uid, t.gname or t.gid)
                line += "%10s " % (("%d,%d" % (t.devmajor, t.devminor)) if t.ischr() or t.isblk() else str(t.size))
                line += time.strftime("%Y-%m-%d %H:%M:%S ", time.localtime(t.mtime))
            line += t.name + ("/" if t.isdir() else "")
            if verbose:
                if t.issym():
                    line += " -> " + t.linkname
                elif t.islnk():
                    line += " link to " + t.linkname
            print(line + " ")

    # Writing

    def _write(self, data):
        self.fileobj.write(data)
        self.offset += len(data)

    def gettarinfo(self, name: Any = None, arcname=None, fileobj: Any = None):
        self._check("awx")
        if fileobj is not None:
            name = fileobj.name
        if arcname is None:
            arcname = name
        arcname = os.fspath(arcname).lstrip("/")
        if fileobj is not None:
            st = os.fstat(fileobj.fileno())
        elif self.dereference:
            st = os.stat(name)
        else:
            st = os.lstat(name)
        t = TarInfo(arcname)
        mode = st.st_mode
        if stat.S_ISREG(mode):
            key = (st.st_dev, st.st_ino)
            if not self.dereference and st.st_nlink > 1 and key in self._links and \
                    self._links[key] != arcname:
                t.type = LNKTYPE
                t.linkname = self._links[key]
            elif key not in self._links:
                self._links[key] = arcname
        elif stat.S_ISDIR(mode):
            t.type = DIRTYPE
        elif stat.S_ISFIFO(mode):
            t.type = FIFOTYPE
        elif stat.S_ISLNK(mode):
            t.type = SYMTYPE
            t.linkname = os.readlink(name)
        elif stat.S_ISCHR(mode):
            t.type = CHRTYPE
        elif stat.S_ISBLK(mode):
            t.type = BLKTYPE
        else:
            return None
        t.mode = mode
        t.uid = st.st_uid
        t.gid = st.st_gid
        t.size = st.st_size if t.isreg() else 0
        t.mtime = st.st_mtime
        import grp
        import pwd
        try:
            t.uname = pwd.getpwuid(t.uid).pw_name
        except KeyError:
            pass
        try:
            t.gname = grp.getgrgid(t.gid).gr_name
        except KeyError:
            pass
        return t

    def add(self, name: Any, arcname=None, recursive=True, *, filter: Any = None):
        self._check("awx")
        name = os.fspath(name)
        if arcname is None:
            arcname = name
        if self.name is not None and os.path.abspath(name) == self.name:
            return
        t = self.gettarinfo(name, arcname)
        if t is None:
            return
        if filter is not None:
            t = filter(t)
            if t is None:
                return
        if t.isreg():
            with io.open(name, "rb") as f:
                self.addfile(t, f)
        else:
            self.addfile(t)
            if t.isdir() and recursive:
                for entry in sorted(os.listdir(name)):
                    self.add(os.path.join(name, entry), os.path.join(arcname, entry), recursive,
                             filter=filter)

    def addfile(self, tarinfo: Any, fileobj: Any = None):
        self._check("awx")
        if fileobj is None and tarinfo.isreg() and tarinfo.size != 0:
            raise ValueError("fileobj not provided for non zero-size regular file")
        t = tarinfo._changed({})
        t.offset = self.offset
        self._write(t.tobuf(self.format))
        t.offset_data = self.offset
        if fileobj is not None:
            left = t.size
            while left > 0:
                data = fileobj.read(min(left, 65536))
                if not data:
                    raise OSError("unexpected end of data")
                self._write(data)
                left -= len(data)
            self._write(_padding(t.size))
        self.members.append(t)

    def close(self):
        if self.closed:
            return
        self.closed = True
        if self.mode != "r":
            self._write(NUL * (BLOCKSIZE * 2))
            if self.offset % RECORDSIZE:
                self._write(NUL * (RECORDSIZE - self.offset % RECORDSIZE))
        if self._own:
            self.fileobj.close()
        if self._outer is not None:
            self._outer.close()

    def __enter__(self):
        self._check()
        return self

    def __exit__(self, a: Any, b: Any, c: Any):
        if a is None or self.mode == "r":
            self.close()
        else:
            self.closed = True
            if self._own:
                self.fileobj.close()
        return False


def _open_packed(kind, name: Any, mode, fileobj: Any, level: Any, preset: Any, options: Any):
    import bz2
    import gzip
    import lzma
    f: Any = None
    try:
        if kind == "gz":
            f = gzip.GzipFile(name, mode + "b", level, fileobj)
        elif kind == "bz2":
            f = bz2.BZ2File(fileobj or name, mode, compresslevel=level)
        else:
            f = lzma.LZMAFile(fileobj or name, mode, preset=preset)
        t = TarFile(name, mode, f, **options)
    except (OSError, EOFError, lzma.LZMAError) as e:
        if mode == "r" and not isinstance(e, FileNotFoundError):
            raise ReadError({"gz": "not a gzip file", "bz2": "not a bzip2 file", "xz": "not an lzma file"}[kind])
        raise
    t._own = True
    return t


def open(name: Any = None, mode="r", fileobj: Any = None, bufsize=10240, **kwargs):
    if not name and not fileobj:
        raise ValueError("nothing to open")
    level = kwargs.pop("compresslevel", 9)
    preset = kwargs.pop("preset", None)
    kwargs.pop("tarinfo", None)
    mode = mode.replace("|", ":")
    kind = "tar" if ":" in mode else "*"
    if ":" in mode:
        mode, kind = mode.split(":", 1)
        mode = mode or "r"
        kind = kind or "tar"
    if mode in ("a", "w", "x") and kind == "*":
        kind = "tar"
    if kind == "zst":
        raise CompressionError("compression.zstd module is not available")
    if kind not in ("tar", "gz", "bz2", "xz", "*"):
        raise CompressionError("unknown compression type %r" % (kind,))
    if kind == "*":
        if fileobj is None:
            with io.open(name, "rb") as f:
                head = f.read(6)
        else:
            at = fileobj.tell()
            head = fileobj.read(6)
            fileobj.seek(at)
        kind = "tar"
        if head[:2] == b"\x1f\x8b":
            kind = "gz"
        elif head[:3] == b"BZh":
            kind = "bz2"
        elif head == b"\xfd7zXZ\0" or head[:4] == b"\x5d\0\0\x80":
            kind = "xz"
        if kind == "tar":
            try:
                return TarFile(name, mode, fileobj, **kwargs)
            except ReadError as e:
                raise ReadError("file could not be opened successfully:\n- method tar: " + str(e))
    if kind != "tar":
        return _open_packed(kind, name, mode, fileobj, level, preset, kwargs)
    return TarFile(name, mode, fileobj, **kwargs)


def is_tarfile(name: Any):
    try:
        if hasattr(name, "read"):
            at = name.tell()
            t = open(fileobj=name)
            name.seek(at)
        else:
            t = open(name)
        t.close()
        return True
    except TarError:
        return False
