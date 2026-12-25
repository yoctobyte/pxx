# SPDX-License-Identifier: 0BSD
# email.message: a message, its headers and what is in it.
import base64
import binascii
import quopri
import random
import re
from typing import Any

import email_errors as errors
import email_utils as utils

__all__ = ["Message", "EmailMessage"]

_SPECIAL: Any = re.compile(r"[ \(\)<>@,;:\\\"/\[\]\?=]")


def _param(name: str, value: Any = None, quoted: bool = True) -> str:
    if value is None or (isinstance(value, str) and not value):
        return name
    if isinstance(value, tuple):
        # (charset, language, text)
        return "%s*=%s" % (name, utils.encode_rfc2231(value[2], value[0], value[1]))
    text: str = str(value)
    try:
        text.encode("ascii")
    except UnicodeEncodeError:
        return "%s*=%s" % (name, utils.encode_rfc2231(text, "utf-8", ""))
    if quoted or _SPECIAL.search(text):
        return '%s="%s"' % (name, utils.quote(text))
    return "%s=%s" % (name, text)


def _pieces(text: str) -> list:
    """What stands between the semicolons, those in quotes not counted; name in lower case."""
    out: list = []
    cur = ""
    quoted = False
    i = 0
    n = len(text)
    while i <= n:
        c = text[i] if i < n else ";"
        if i < n and quoted and c == "\\" and i + 1 < n:
            cur += c + text[i + 1]
            i += 2
            continue
        if i < n and c == '"':
            quoted = not quoted
        if c == ";" and (not quoted or i == n):
            if "=" in cur:
                a = cur.index("=")
                cur = cur[:a].strip().lower() + "=" + cur[a + 1:].strip()
            out.append(cur.strip())
            cur = ""
        else:
            cur += c
        i += 1
    return out


def _bare(v: Any) -> Any:
    if isinstance(v, tuple):
        return (v[0], v[1], utils.unquote(v[2]))
    return utils.unquote(v)


class Message:
    def __init__(self, policy: Any = None):
        self.policy: Any = policy
        self._headers: list = []
        self._unixfrom: Any = None
        self._payload: Any = None
        self._charset: Any = None
        self.preamble: Any = None
        self.epilogue: Any = None
        self.defects: list = []
        self._default_type: str = "text/plain"

    # ---- as text

    def __str__(self) -> str:
        return self.as_string()

    def as_string(self, unixfrom: Any = False, maxheaderlen: Any = 0, policy: Any = None) -> str:
        return flatten(self, bool(unixfrom), maxheaderlen, "\n", False)

    def __bytes__(self) -> bytes:
        return self.as_bytes()

    def as_bytes(self, unixfrom: Any = False, policy: Any = None) -> bytes:
        text = flatten(self, bool(unixfrom), 78, "\n", False)
        return text.encode("ascii", "surrogateescape")

    def set_unixfrom(self, unixfrom: Any) -> None:
        self._unixfrom = unixfrom

    def get_unixfrom(self) -> Any:
        return self._unixfrom

    # ---- the payload

    def is_multipart(self) -> bool:
        return isinstance(self._payload, list)

    def attach(self, payload: Any) -> None:
        if self._payload is None:
            self._payload = [payload]
        elif isinstance(self._payload, list):
            self._payload.append(payload)
        else:
            raise TypeError("Attach is not valid on a message with a non-multipart payload")

    def get_payload(self, i: Any = None, decode: Any = False) -> Any:
        if isinstance(self._payload, list):
            if decode:
                return None
            if i is None:
                return self._payload
            return self._payload[i]
        if i is not None:
            raise TypeError("Expected list, got %s" % type(self._payload))
        body: Any = self._payload
        if not isinstance(body, str):
            return body
        how: str = str(self.get("content-transfer-encoding", "")).lower().strip()
        if not decode:
            try:
                body.encode("ascii")
            except UnicodeEncodeError:
                try:
                    raw = body.encode("ascii", "surrogateescape")
                except UnicodeEncodeError:
                    return body
                try:
                    return raw.decode(self.get_content_charset("ascii"), "replace")
                except LookupError:
                    return raw.decode("ascii", "replace")
            return body
        try:
            data = body.encode("ascii", "surrogateescape")
        except UnicodeEncodeError:
            data = body.encode("raw-unicode-escape")
        if how == "quoted-printable":
            return quopri.decodestring(data)
        if how == "base64":
            return self._base64(data)
        return data

    def _base64(self, data: bytes) -> bytes:
        text: str = "".join(data.decode("latin-1").split())
        good: str = re.sub(r"[^A-Za-z0-9+/=]", "", text)
        if len(good) != len(text):
            self.defects.append(errors.InvalidBase64CharactersDefect())
        while good.endswith("="):
            good = good[:-1]
        if len(good) % 4 == 1:
            self.defects.append(errors.InvalidBase64LengthDefect())
            return data
        want = "=" * (-len(good) % 4)
        if want and not text.endswith(want):
            self.defects.append(errors.InvalidBase64PaddingDefect())
        try:
            return binascii.a2b_base64(good + want)
        except binascii.Error:
            return data

    def set_payload(self, payload: Any, charset: Any = None) -> None:
        if charset is not None and isinstance(payload, str):
            self._payload = payload.encode(str(charset), "surrogateescape").decode("ascii", "surrogateescape")
        elif isinstance(payload, bytes):
            self._payload = payload.decode("ascii", "surrogateescape")
        else:
            self._payload = payload
        if charset is not None:
            self.set_charset(charset)

    def set_charset(self, charset: Any) -> None:
        if charset is None:
            self.del_param("charset")
            self._charset = None
            return
        cs: str = str(charset).lower()
        if cs == "utf8":
            cs = "utf-8"
        self._charset = cs
        if "MIME-Version" not in self:
            self.add_header("MIME-Version", "1.0")
        if "Content-Type" not in self:
            self.add_header("Content-Type", "text/plain", charset=cs)
        else:
            self.set_param("charset", cs)
        if "Content-Transfer-Encoding" not in self:
            if cs == "us-ascii":
                self.add_header("Content-Transfer-Encoding", "7bit")
            elif cs.startswith("iso-8859-") and cs not in ("iso-8859-6", "iso-8859-8"):
                if isinstance(self._payload, str):
                    raw = self._payload.encode("ascii", "surrogateescape")
                    self._payload = quoted_printable(raw)
                self.add_header("Content-Transfer-Encoding", "quoted-printable")
            else:
                if isinstance(self._payload, str):
                    raw = self._payload.encode("ascii", "surrogateescape")
                    self._payload = base64.encodebytes(raw).decode("ascii")
                self.add_header("Content-Transfer-Encoding", "base64")

    def get_charset(self) -> Any:
        return self._charset

    # ---- the headers, a mapping that keeps order and doubles

    def __len__(self) -> int:
        return len(self._headers)

    def __getitem__(self, name: str) -> Any:
        return self.get(name)

    def __setitem__(self, name: str, val: Any) -> None:
        self._headers.append((name, val))

    def set_raw(self, name: str, value: Any) -> None:
        """A header as the parser found it."""
        self._headers.append((name, value))

    def raw_items(self) -> Any:
        return iter(list(self._headers))

    def __delitem__(self, name: str) -> None:
        low = name.lower()
        self._headers = [h for h in self._headers if h[0].lower() != low]

    def __contains__(self, name: str) -> bool:
        low = name.lower()
        for h in self._headers:
            if h[0].lower() == low:
                return True
        return False

    def __iter__(self) -> Any:
        return iter([h[0] for h in self._headers])

    def keys(self) -> list:
        return [h[0] for h in self._headers]

    def values(self) -> list:
        return [h[1] for h in self._headers]

    def items(self) -> list:
        return list(self._headers)

    def get(self, name: str, failobj: Any = None) -> Any:
        low = name.lower()
        for h in self._headers:
            if h[0].lower() == low:
                return h[1]
        return failobj

    def get_all(self, name: str, failobj: Any = None) -> Any:
        low = name.lower()
        found = [h[1] for h in self._headers if h[0].lower() == low]
        return found if found else failobj

    def add_header(self, _name: str, _value: Any, **_params: Any) -> None:
        parts: list = []
        for k, v in _params.items():
            k = k.replace("_", "-")
            if v is None:
                parts.append(k)
            else:
                parts.append(_param(k, v))
        if _value is not None:
            parts.insert(0, _value)
        self[_name] = "; ".join(parts)

    def replace_header(self, _name: str, _value: Any) -> None:
        low = _name.lower()
        for i in range(len(self._headers)):
            k: str = self._headers[i][0]
            if k.lower() == low:
                self._headers[i] = (k, _value)
                return
        raise KeyError(_name)

    # ---- Content-Type and its parameters

    def get_content_type(self) -> str:
        v: Any = self.get("content-type")
        if v is None:
            return self._default_type
        kind: str = str(v).split(";", 1)[0].strip().lower()
        if kind.count("/") != 1:
            return "text/plain"
        return kind

    def get_content_maintype(self) -> str:
        return self.get_content_type().split("/")[0]

    def get_content_subtype(self) -> str:
        return self.get_content_type().split("/")[1]

    def get_default_type(self) -> str:
        return self._default_type

    def set_default_type(self, ctype: str) -> None:
        self._default_type = ctype

    def _params(self, header: str) -> Any:
        v: Any = self.get(header)
        if v is None:
            return None
        out: list = []
        for p in _pieces(str(v)):
            if "=" in p:
                i = p.index("=")
                out.append((p[:i].strip(), p[i + 1:].strip()))
            else:
                out.append((p.strip(), ""))
        return utils.decode_params(out)

    def get_params(self, failobj: Any = None, header: str = "content-type", unquote: Any = True) -> Any:
        got: Any = self._params(header)
        if got is None:
            return failobj
        if unquote:
            return [(k, _bare(v)) for k, v in got]
        return got

    def get_param(self, param: str, failobj: Any = None, header: str = "content-type",
                  unquote: Any = True) -> Any:
        got: Any = self._params(header)
        if got is None:
            return failobj
        for k, v in got:
            if k.lower() == param.lower():
                return _bare(v) if unquote else v
        return failobj

    def set_param(self, param: str, value: Any, header: str = "Content-Type", requote: Any = True,
                  charset: Any = None, language: str = "", replace: Any = False) -> None:
        if charset and not isinstance(value, tuple):
            value = (charset, language, value)
        old: str
        if header not in self and header.lower() == "content-type":
            old = "text/plain"
        else:
            old = str(self.get(header))
        if self.get_param(param, header=header) is None:
            new = _param(param, value, bool(requote))
            if old:
                new = old + "; " + new
        else:
            new = ""
            for k, v in self.get_params(header=header, unquote=requote):
                if k.lower() == param.lower():
                    one = _param(param, value, bool(requote))
                else:
                    one = _param(k, v, bool(requote))
                new = new + "; " + one if new else one
        if new != self.get(header):
            if replace:
                self.replace_header(header, new)
            else:
                del self[header]
                self[header] = new

    def del_param(self, param: str, header: str = "content-type", requote: Any = True) -> None:
        if header not in self:
            return
        new = ""
        for k, v in self.get_params(header=header, unquote=requote):
            if k.lower() != param.lower():
                one = _param(k, v, bool(requote))
                new = new + "; " + one if new else one
        if new != self.get(header):
            del self[header]
            self[header] = new

    def set_type(self, type: str, header: str = "Content-Type", requote: Any = True) -> None:
        if type.count("/") != 1:
            raise ValueError
        if header.lower() == "content-type":
            del self["mime-version"]
            self["MIME-Version"] = "1.0"
        if header not in self:
            self[header] = type
            return
        params: list = self.get_params(header=header, unquote=requote)
        del self[header]
        self[header] = type
        for k, v in params[1:]:
            self.set_param(k, v, header, requote)

    def get_filename(self, failobj: Any = None) -> Any:
        v: Any = self.get_param("filename", None, "content-disposition")
        if v is None:
            v = self.get_param("name", None, "content-type")
        if v is None:
            return failobj
        return utils.collapse_rfc2231_value(v).strip()

    def get_boundary(self, failobj: Any = None) -> Any:
        v: Any = self.get_param("boundary")
        if v is None:
            return failobj
        return utils.collapse_rfc2231_value(v).rstrip()

    def set_boundary(self, boundary: str) -> None:
        params: Any = self._params("content-type")
        if params is None:
            raise errors.HeaderParseError("No Content-Type header found")
        out: list = []
        found = False
        for k, v in params:
            if k.lower() == "boundary":
                out.append(("boundary", '"%s"' % boundary))
                found = True
            else:
                out.append((k, v))
        if not found:
            out.append(("boundary", '"%s"' % boundary))
        text = "; ".join([k if v == "" else "%s=%s" % (k, v) for k, v in out])
        for i in range(len(self._headers)):
            if self._headers[i][0].lower() == "content-type":
                self._headers[i] = (self._headers[i][0], text)

    def get_content_charset(self, failobj: Any = None) -> Any:
        v: Any = self.get_param("charset")
        if v is None:
            return failobj
        cs: str
        if isinstance(v, tuple):
            try:
                cs = v[2].encode("latin-1").decode(v[0] or "us-ascii")
            except (LookupError, UnicodeError):
                cs = v[2]
        else:
            cs = v
        try:
            cs.encode("us-ascii")
        except UnicodeError:
            return failobj
        return cs.lower()

    def get_charsets(self, failobj: Any = None) -> list:
        return [part.get_content_charset(failobj) for part in self.walk()]

    def get_content_disposition(self) -> Any:
        v: Any = self.get("content-disposition")
        if v is None:
            return None
        return _pieces(str(v))[0].lower()

    def walk(self) -> Any:
        yield self
        if isinstance(self._payload, list):
            for part in self._payload:
                if isinstance(part, Message):
                    for x in part.walk():
                        yield x


# ---- writing one out


def quoted_printable(raw: bytes) -> str:
    """The body as quoted-printable, lines of 76 at most."""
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
            if len(row) + len(c) > (76 if i == n - 1 else 75):
                done += row + "=\n"
                row = ""
            row += c
        out.append(done + row + ("\r" if cr else ""))
    return "\n".join(out)


def new_boundary(text: str = "") -> str:
    while True:
        b = "===============%019d==" % random.randrange(9223372036854775807)
        if "--" + b not in text:
            return b


def _header_text(name: str, value: Any, most: int, linesep: str) -> str:
    from email_header import Header
    h: Any
    if isinstance(value, Header):
        h = value
    else:
        v: str = str(value)
        if "\n" not in v and "\r" not in v and v.isascii() and (most == 0 or len(name) + 2 + len(v) <= most):
            return "%s: %s%s" % (name, v, linesep)
        h = Header(v, header_name=name)
    return "%s: %s%s" % (name, h.encode(maxlinelen=most, linesep=linesep), linesep)


def flatten(msg: Any, unixfrom: bool, most: Any, linesep: str, mangle: bool) -> str:
    """The whole message as text."""
    out = ""
    if unixfrom:
        first: Any = msg.get_unixfrom()
        if not first:
            import time
            first = "From nobody " + time.ctime(time.time())
        out = first + linesep
    # the body first: it may give a multipart its boundary
    body = _body(msg, most, linesep, mangle)
    for name, value in msg.raw_items():
        out += _header_text(name, value, most or 0, linesep)
    return out + linesep + body


def _lines(text: str, linesep: str) -> str:
    if linesep == "\n" and "\r" not in text:
        return text
    return linesep.join(text.replace("\r\n", "\n").replace("\r", "\n").split("\n"))


def _body(msg: Any, most: Any, linesep: str, mangle: bool) -> str:
    payload: Any = msg._payload
    main: str = msg.get_content_maintype()
    if main == "message" and isinstance(payload, list):
        if msg.get_content_type() == "message/delivery-status":
            blocks: list = []
            for part in payload:
                text = flatten(part, False, most, linesep, mangle)
                if text.endswith(linesep):
                    text = text[:len(text) - len(linesep)]
                blocks.append(text)
            return linesep.join(blocks)
        return flatten(payload[0], False, most, linesep, mangle)
    if main == "multipart":
        parts: list = []
        if isinstance(payload, str):
            return payload
        if payload is not None:
            if not isinstance(payload, list):
                payload = [payload]
            for part in payload:
                parts.append(flatten(part, False, most, linesep, mangle))
        boundary: Any = msg.get_boundary()
        if not boundary:
            boundary = new_boundary(linesep.join(parts))
            msg.set_boundary(boundary)
        out = ""
        if msg.preamble is not None:
            text = msg.preamble
            if mangle:
                text = re.sub(r"(?m)^From ", ">From ", text)
            out = _lines(text, linesep) + linesep
        out += "--" + boundary + linesep
        out += (linesep + "--" + boundary + linesep).join(parts)
        out += linesep + "--" + boundary + "--" + linesep
        if msg.epilogue is not None:
            text = msg.epilogue
            if mangle:
                text = re.sub(r"(?m)^From ", ">From ", text)
            out += _lines(text, linesep)
        return out
    if payload is None:
        return ""
    if not isinstance(payload, str):
        raise TypeError("string payload expected: %s" % type(payload))
    if mangle:
        payload = re.sub(r"(?m)^From ", ">From ", payload)
    return _lines(payload, linesep)
