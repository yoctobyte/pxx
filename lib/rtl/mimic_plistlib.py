# SPDX-License-Identifier: 0BSD
"""plistlib for Nil Python: Apple property lists, as XML and as binary."""
import base64
import datetime
import struct
from typing import Any

FMT_XML = "FMT_XML"
FMT_BINARY = "FMT_BINARY"

_HEAD = b"""<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
"""


class UID:
    """A reference number, as keyed archives use them."""

    def __init__(self, data):
        if not isinstance(data, int):
            raise TypeError("data must be an int")
        if data >= 1 << 64:
            raise ValueError("UIDs cannot be >= 2**64")
        if data < 0:
            raise ValueError("UIDs must be positive")
        self.data = data

    def __index__(self):
        return self.data

    def __repr__(self):
        return "UID(" + repr(self.data) + ")"

    def __eq__(self, other):
        if isinstance(other, UID):
            return self.data == other.data
        return NotImplemented

    def __hash__(self):
        return hash(self.data)


class InvalidFileException(ValueError):
    def __init__(self, message="Invalid file"):
        ValueError.__init__(self, message)


def _escape(text: str) -> str:
    for c in text:
        if c < " " and c not in "\t\n\r":
            raise ValueError("strings can't contain control characters; use bytes instead")
    return (text.replace("\r\n", "\n").replace("\r", "\n").replace("&", "&amp;")
            .replace("<", "&lt;").replace(">", "&gt;"))


class _XmlWriter:
    def __init__(self, sort_keys, skipkeys, aware):
        self.sort_keys = sort_keys
        self.skipkeys = skipkeys
        self.aware = aware
        self.out = []

    def line(self, depth, text: str):
        self.out.append("\t" * depth + text + "\n")

    def value(self, x: Any, depth):
        if isinstance(x, str):
            self.line(depth, "<string>" + _escape(x) + "</string>")
        elif x is True:
            self.line(depth, "<true/>")
        elif x is False:
            self.line(depth, "<false/>")
        elif isinstance(x, int):
            if not -(1 << 63) <= x < 1 << 64:
                raise OverflowError(x)
            self.line(depth, "<integer>%d</integer>" % x)
        elif isinstance(x, float):
            self.line(depth, "<real>" + repr(x) + "</real>")
        elif isinstance(x, dict):
            self.table(x, depth)
        elif isinstance(x, (bytes, bytearray)):
            self.line(depth, "<data>")
            code = base64.b64encode(bytes(x)).decode("ascii")
            width = max(16, 76 - 8 * depth) // 4 * 4
            for i in range(0, len(code), width):
                self.line(depth, code[i:i + width])
            self.line(depth, "</data>")
        elif isinstance(x, datetime.datetime):
            if self.aware:
                x = x.astimezone(datetime.timezone.utc)
            self.line(depth, "<date>%04d-%02d-%02dT%02d:%02d:%02dZ</date>" % (
                x.year, x.month, x.day, x.hour, x.minute, x.second))
        elif isinstance(x, (tuple, list)):
            if not x:
                self.line(depth, "<array/>")
                return
            self.line(depth, "<array>")
            for y in x:
                self.value(y, depth + 1)
            self.line(depth, "</array>")
        else:
            raise TypeError("unsupported type: %s" % type(x))

    def table(self, d: Any, depth):
        if not d:
            self.line(depth, "<dict/>")
            return
        self.line(depth, "<dict>")
        for k in sorted(d) if self.sort_keys else list(d):
            if not isinstance(k, str):
                if self.skipkeys:
                    continue
                raise TypeError("keys must be strings")
            self.line(depth + 1, "<key>" + _escape(k) + "</key>")
            self.value(d[k], depth + 1)
        self.line(depth, "</dict>")


class _XmlReader:
    """Reads the elements a property list may have."""

    def __init__(self, text: str, dict_type: Any, aware):
        self.s: str = text
        self.at = 0
        self.dict_type: Any = dict_type
        self.aware = aware

    def bad(self, what="Invalid file"):
        raise InvalidFileException(what)

    def tag(self) -> str:
        """The next tag without its brackets; comments and the header are skipped."""
        s = self.s
        while True:
            while self.at < len(s) and s[self.at] in " \t\r\n":
                self.at += 1
            if s[self.at:self.at + 1] != "<":
                self.bad()
            if s.startswith("<!--", self.at):
                e = s.find("-->", self.at)
                n = 3
            elif s.startswith("<?", self.at):
                e = s.find("?>", self.at)
                n = 2
            elif s.startswith("<!DOCTYPE", self.at):
                e = s.find(">", self.at)
                n = 1
                b = s.find("[", self.at)
                if 0 <= b < e:
                    if "<!ENTITY" in s[b:]:
                        raise InvalidFileException("XML entity declarations are not supported in plist files")
                    e = s.find("]", b)
                    e = s.find(">", e)
            else:
                e = s.find(">", self.at)
                if e < 0:
                    self.bad()
                t = s[self.at + 1:e].strip()
                self.at = e + 1
                return t
            if e < 0:
                self.bad()
            self.at = e + n

    def text(self, name: str) -> str:
        """The text up to </name>."""
        s = self.s
        out = []
        while True:
            e = s.find("<", self.at)
            if e < 0:
                self.bad()
            out.append(self.plain(s[self.at:e]))
            self.at = e
            if s.startswith("<![CDATA[", e):
                e2 = s.find("]]>", e)
                if e2 < 0:
                    self.bad()
                out.append(s[e + 9:e2])
                self.at = e2 + 3
            elif s.startswith("<!--", e):
                e2 = s.find("-->", e)
                if e2 < 0:
                    self.bad()
                self.at = e2 + 3
            else:
                if self.tag() != "/" + name:
                    self.bad()
                return "".join(out)

    def plain(self, t: str) -> str:
        if "&" not in t:
            return t
        parts = t.split("&")
        out = [parts[0]]
        for p in parts[1:]:
            name, semi, rest = p.partition(";")
            if not semi:
                self.bad()
            if name[:2] == "#x":
                c = chr(int(name[2:], 16))
            elif name[:1] == "#":
                c = chr(int(name[1:]))
            else:
                c = {"lt": "<", "gt": ">", "amp": "&", "quot": '"', "apos": "'"}.get(name, "")
                if not c:
                    self.bad()
            out.append(c + rest)
        return "".join(out)

    def document(self) -> Any:
        t = self.tag()
        if t.split(" ")[0] != "plist":
            self.bad()
        if t.endswith("/"):
            return None
        v = self.value(self.tag())
        if self.tag() != "/plist":
            self.bad()
        return v

    def value(self, t: str) -> Any:
        if t.endswith("/"):
            name = t[:-1].strip()
            if name == "true":
                return True
            if name == "false":
                return False
            if name == "dict":
                return self.dict_type()
            if name == "array":
                return []
            if name == "string":
                return ""
            if name == "data":
                return b""
            self.bad()
        if t == "dict":
            d: Any = self.dict_type()
            while True:
                k = self.tag()
                if k == "/dict":
                    return d
                if k == "key":
                    key = self.text("key")
                elif k == "key/":
                    key = ""
                else:
                    raise ValueError("unexpected element at line %d" % self.lineno())
                k = self.tag()
                if k == "/dict":
                    raise ValueError("missing value for key '%s' at line %d" % (key, self.lineno()))
                d[key] = self.value(k)
        if t == "array":
            a = []
            while True:
                k = self.tag()
                if k == "/array":
                    return a
                a.append(self.value(k))
        if t == "true" or t == "false":
            self.text(t)
            return t == "true"
        if t == "string":
            return self.text(t)
        if t == "integer":
            n = self.text(t).strip()
            if n[:2] in ("0x", "0X"):
                return int(n, 16)
            return int(n)
        if t == "real":
            return float(self.text(t))
        if t == "data":
            return base64.b64decode(self.text(t).encode("ascii"))
        if t == "date":
            return self.date(self.text(t))
        self.bad()

    def lineno(self) -> int:
        return self.s.count("\n", 0, self.at) + 1

    def date(self, t: str) -> Any:
        # yyyy[-mm[-dd[Thh[:mm[:ss]]]]]Z; the missing parts are the lowest ones
        day, mark, clock = t.rstrip("Z").partition("T")
        n = [int(x) for x in day.split("-")]
        while len(n) < 3:
            n.append(1)
        if clock:
            n = n + [int(x) for x in clock.split(":")]
        while len(n) < 6:
            n.append(0)
        if self.aware:
            return datetime.datetime(n[0], n[1], n[2], n[3], n[4], n[5], tzinfo=datetime.timezone.utc)
        return datetime.datetime(n[0], n[1], n[2], n[3], n[4], n[5])


_EPOCH = datetime.datetime(2001, 1, 1)


class _BinaryReader:
    def __init__(self, data: bytes, dict_type: Any, aware):
        self.data: bytes = data
        self.dict_type: Any = dict_type
        self.aware = aware
        self.offsets = []
        self.ref_size = 1
        self.seen = {}

    def document(self) -> Any:
        d = self.data
        n = len(d)
        if n < 40:
            raise InvalidFileException()
        tail = d[n - 32:]
        size = tail[6]
        self.ref_size = tail[7]
        count = int.from_bytes(tail[8:16], "big")
        top = int.from_bytes(tail[16:24], "big")
        table = int.from_bytes(tail[24:32], "big")
        if size == 0 or table + count * size > n or top >= count:
            raise InvalidFileException()
        for i in range(count):
            self.offsets.append(int.from_bytes(d[table + i * size:table + (i + 1) * size], "big"))
        return self.item(top)

    def part(self, at, n) -> bytes:
        r = self.data[at:at + n]
        if len(r) != n:
            raise InvalidFileException()
        return r

    def refs(self, at, n) -> list:
        z = self.ref_size
        b = self.part(at, n * z)
        return [int.from_bytes(b[i * z:(i + 1) * z], "big") for i in range(n)]

    def item(self, ref) -> Any:
        if ref in self.seen:
            return self.seen[ref]
        if ref >= len(self.offsets):
            raise InvalidFileException()
        at = self.offsets[ref]
        token = self.part(at, 1)[0]
        at += 1
        kind = token >> 4
        low = token & 15
        v: Any = None
        if token == 0:
            v = None
        elif token == 8:
            v = False
        elif token == 9:
            v = True
        elif token == 15:
            v = b""
        elif kind == 1:
            v = int.from_bytes(self.part(at, 1 << low), "big", signed=low >= 3)
        elif token == 0x22:
            v = struct.unpack(">f", self.part(at, 4))[0]
        elif token == 0x23:
            v = struct.unpack(">d", self.part(at, 8))[0]
        elif token == 0x33:
            secs = struct.unpack(">d", self.part(at, 8))[0]
            v = _EPOCH + datetime.timedelta(seconds=secs)
            if self.aware:
                v = v.replace(tzinfo=datetime.timezone.utc)
        elif kind == 8:
            v = UID(int.from_bytes(self.part(at, 1 + low), "big"))
        elif kind in (4, 5, 6, 10, 13):
            n = low
            if n == 15:
                z = 1 << (self.part(at, 1)[0] & 3)
                n = int.from_bytes(self.part(at + 1, z), "big")
                at += 1 + z
            if kind == 4:
                v = self.part(at, n)
            elif kind == 5:
                v = self.part(at, n).decode("ascii")
            elif kind == 6:
                v = self.part(at, n * 2).decode("utf-16-be")
            elif kind == 10:
                items = []
                self.seen[ref] = items
                for r in self.refs(at, n):
                    items.append(self.item(r))
                return items
            else:
                keys = self.refs(at, n)
                vals = self.refs(at + n * self.ref_size, n)
                d: Any = self.dict_type()
                self.seen[ref] = d
                for i in range(n):
                    k = self.item(keys[i])
                    if isinstance(k, (list, dict)):
                        raise InvalidFileException()
                    d[k] = self.item(vals[i])
                return d
        else:
            raise InvalidFileException()
        self.seen[ref] = v
        return v


def _width(n) -> int:
    return 1 if n < 1 << 8 else 2 if n < 1 << 16 else 4 if n < 1 << 32 else 8


class _BinaryWriter:
    def __init__(self, sort_keys, skipkeys, aware):
        self.sort_keys = sort_keys
        self.skipkeys = skipkeys
        self.aware = aware
        self.items = []
        self.places = {}
        self.lists = {}

    def keys(self, d: Any) -> list:
        ks = sorted(d) if self.sort_keys else list(d)
        out = []
        for k in ks:
            if isinstance(k, str):
                out.append(k)
            elif not self.skipkeys:
                raise TypeError("keys must be strings")
        return out

    def add(self, x: Any):
        """Give x a number, and everything in it."""
        if self.number(x) >= 0:
            return
        self.items.append(x)
        at = len(self.items) - 1
        if isinstance(x, (dict, list, tuple, UID)):
            self.lists[id(x)] = at
        else:
            self.places[(type(x).__name__, x)] = at
        if isinstance(x, dict):
            ks = self.keys(x)
            for k in ks:
                self.add(k)
            for k in ks:
                self.add(x[k])
        elif isinstance(x, (list, tuple)):
            for y in x:
                self.add(y)

    def number(self, x: Any) -> int:
        if isinstance(x, (dict, list, tuple, UID)):
            return self.lists.get(id(x), -1)
        return self.places.get((type(x).__name__, x), -1)

    def size(self, kind, n) -> bytes:
        if n < 15:
            return bytes([kind << 4 | n])
        w = _width(n)
        return bytes([kind << 4 | 15, 0x10 | (0 if w == 1 else 1 if w == 2 else 2 if w == 4 else 3)]) + n.to_bytes(w, "big")

    def one(self, x: Any, z) -> bytes:
        if x is None:
            return b"\x00"
        if x is False:
            return b"\x08"
        if x is True:
            return b"\x09"
        if isinstance(x, int):
            if x < 0:
                if x < -(1 << 63):
                    raise OverflowError(x)
                return b"\x13" + x.to_bytes(8, "big", signed=True)
            if x < 1 << 8:
                return b"\x10" + x.to_bytes(1, "big")
            if x < 1 << 16:
                return b"\x11" + x.to_bytes(2, "big")
            if x < 1 << 32:
                return b"\x12" + x.to_bytes(4, "big")
            if x < 1 << 63:
                return b"\x13" + x.to_bytes(8, "big")
            if x < 1 << 64:
                return b"\x14" + x.to_bytes(16, "big")
            raise OverflowError(x)
        if isinstance(x, float):
            return b"\x23" + struct.pack(">d", x)
        if isinstance(x, datetime.datetime):
            if self.aware:
                x = x.astimezone(datetime.timezone.utc).replace(tzinfo=None)
            return b"\x33" + struct.pack(">d", (x - _EPOCH).total_seconds())
        if isinstance(x, (bytes, bytearray)):
            return self.size(4, len(x)) + bytes(x)
        if isinstance(x, str):
            if x.isascii():
                return self.size(5, len(x)) + x.encode("ascii")
            t = x.encode("utf-16-be")
            return self.size(6, len(t) // 2) + t
        if isinstance(x, UID):
            n: int = x.data
            w = _width(n)
            return bytes([0x80 | w - 1]) + n.to_bytes(w, "big")
        if isinstance(x, (list, tuple)):
            return self.size(10, len(x)) + b"".join([self.number(y).to_bytes(z, "big") for y in x])
        if isinstance(x, dict):
            ks = self.keys(x)
            return (self.size(13, len(ks)) + b"".join([self.number(k).to_bytes(z, "big") for k in ks])
                    + b"".join([self.number(x[k]).to_bytes(z, "big") for k in ks]))
        raise TypeError(x)

    def document(self, x: Any) -> bytes:
        self.add(x)
        z = _width(len(self.items))
        out = [b"bplist00"]
        at = 8
        offsets = []
        for item in self.items:
            offsets.append(at)
            b = self.one(item, z)
            out.append(b)
            at += len(b)
        w = _width(at)
        for o in offsets:
            out.append(o.to_bytes(w, "big"))
        out.append(bytes(6) + bytes([w, z]) + len(offsets).to_bytes(8, "big") + bytes(8) + at.to_bytes(8, "big"))
        return b"".join(out)


def loads(data: Any, *, fmt: Any = None, dict_type: Any = dict, aware_datetime=False) -> Any:
    if isinstance(data, str):
        if fmt == FMT_BINARY:
            raise TypeError("value must be bytes-like object when fmt is FMT_BINARY")
        data = data.encode("utf-8")
    raw: bytes = bytes(data)
    if fmt is None:
        if raw[:8] == b"bplist00":
            fmt = FMT_BINARY
        elif raw[:5] in (b"<?xml", b"<plis") or raw[:3] == b"\xef\xbb\xbf" or raw[:2] in (b"\xff\xfe", b"\xfe\xff"):
            fmt = FMT_XML
        else:
            raise InvalidFileException()
    if fmt == FMT_BINARY:
        return _BinaryReader(raw, dict_type, aware_datetime).document()
    if raw[:2] in (b"\xff\xfe", b"\xfe\xff"):
        text = raw.decode("utf-16")
    else:
        text = raw.decode("utf-8-sig")
    return _XmlReader(text, dict_type, aware_datetime).document()


def load(fp: Any, *, fmt: Any = None, dict_type: Any = dict, aware_datetime=False) -> Any:
    return loads(fp.read(), fmt=fmt, dict_type=dict_type, aware_datetime=aware_datetime)


def dumps(value: Any, *, fmt: Any = FMT_XML, skipkeys=False, sort_keys=True, aware_datetime=False) -> bytes:
    if fmt == FMT_BINARY:
        return _BinaryWriter(sort_keys, skipkeys, aware_datetime).document(value)
    if fmt != FMT_XML:
        raise ValueError("Unsupported format: %r" % (fmt,))
    w = _XmlWriter(sort_keys, skipkeys, aware_datetime)
    w.value(value, 0)
    return _HEAD + b'<plist version="1.0">\n' + "".join(w.out).encode("utf-8") + b"</plist>\n"


def dump(value: Any, fp: Any, *, fmt: Any = FMT_XML, skipkeys=False, sort_keys=True, aware_datetime=False):
    fp.write(dumps(value, fmt=fmt, skipkeys=skipkeys, sort_keys=sort_keys, aware_datetime=aware_datetime))
