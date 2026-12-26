# SPDX-License-Identifier: 0BSD
# What email.message is made of without the header objects: Message, the compat32
# policy, and writing one out. http.client, email.parser and email.mime use it;
# _pxxemail has the rest.
import binascii
import random
import re
from typing import Any

import base64
import quopri

import email_errors as _err
import email_utils as utils
from email_charset import Charset


def _raw8(s: Any) -> bool:
    """Does the text hold bytes that were no ASCII when it was read?"""
    if s.isascii():
        return False
    for c in s:
        if "\udc80" <= c <= "\udcff":
            return True
    return False


class Policy:
    """How a message is read, kept and written."""
    _given: Any
    raise_on_defect: Any
    linesep: Any
    cte_type: Any
    max_line_length: Any
    mangle_from_: Any
    message_factory: Any
    verify_generated_headers: Any
    _defaults: Any = {"raise_on_defect": False, "linesep": "\n", "cte_type": "8bit", "max_line_length": 78,
                      "mangle_from_": False, "message_factory": None, "verify_generated_headers": True}

    def __init__(self, **kw: Any):
        self._settle(kw)

    def _settle(self, kw: Any) -> None:
        known: Any = self._defaults
        for k in kw:
            if k not in known:
                raise TypeError("%r is an invalid keyword argument for %s" % (k, type(self).__name__))
        object.__setattr__(self, "_given", dict(kw))
        for k, v in known.items():
            object.__setattr__(self, k, kw.get(k, v))

    def __repr__(self) -> str:
        return "%s(%s)" % (type(self).__name__, ", ".join(["%s=%r" % (k, v) for k, v in self._given.items()]))

    def clone(self, **kw: Any) -> Any:
        given: Any = dict(self._given)
        given.update(kw)
        return type(self)(**given)

    def __setattr__(self, name: str, value: Any) -> None:
        if hasattr(self, name):
            raise AttributeError("%r object attribute %r is read-only" % (type(self).__name__, name))
        raise AttributeError("%r object has no attribute %r" % (type(self).__name__, name))

    def __add__(self, other: Any) -> Any:
        return self.clone(**other._given)

    def handle_defect(self, obj: Any, defect: Any) -> None:
        if self.raise_on_defect:
            raise defect
        self.register_defect(obj, defect)

    def register_defect(self, obj: Any, defect: Any) -> None:
        obj.defects.append(defect)

    def header_max_count(self, name: str) -> Any:
        return None

    def header_source_parse(self, sourcelines: Any) -> Any:
        text: str = "".join(sourcelines)
        i = text.index(":")
        return text[:i], text[i + 1:].lstrip(" \t\r\n").rstrip("\r\n")


class Compat32(Policy):
    """The way of Python 3.2: headers are plain text, or a Header."""
    _defaults: Any = {"raise_on_defect": False, "linesep": "\n", "cte_type": "8bit", "max_line_length": 78,
                      "mangle_from_": True, "message_factory": None, "verify_generated_headers": True}
    utf8 = False

    def header_store_parse(self, name: str, value: Any) -> Any:
        return name, value

    def header_fetch_parse(self, name: str, value: Any) -> Any:
        if isinstance(value, str) and _raw8(value):
            from email.header import Header
            return Header(value, charset="unknown-8bit", header_name=name)
        return value

    def fold(self, name: str, value: Any) -> str:
        return _header_text(name, value, self.max_line_length or 0, self.linesep, False)

    def fold_binary(self, name: str, value: Any) -> bytes:
        text = _header_text(name, value, self.max_line_length or 0, self.linesep, self.cte_type != "7bit")
        return text.encode("ascii", "surrogateescape")


compat32: Any = Compat32()


# ---- the message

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
        self.policy: Any = compat32 if policy is None else policy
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
        return _Writer(self.policy if policy is None else policy, maxheaderlen, False, None, False).message(self, unixfrom)

    def __bytes__(self) -> bytes:
        return self.as_bytes()

    def as_bytes(self, unixfrom: Any = False, policy: Any = None) -> bytes:
        p: Any = self.policy if policy is None else policy
        text = _Writer(p, None, False, None, True).message(self, unixfrom)
        return text.encode("utf-8", "surrogateescape")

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
            self.defects.append(_err.InvalidBase64CharactersDefect())
        while good.endswith("="):
            good = good[:-1]
        if len(good) % 4 == 1:
            self.defects.append(_err.InvalidBase64LengthDefect())
            return data
        want = "=" * (-len(good) % 4)
        if want and not text.endswith(want):
            self.defects.append(_err.InvalidBase64PaddingDefect())
        try:
            return binascii.a2b_base64(good + want)
        except binascii.Error:
            return data

    def set_payload(self, payload: Any, charset: Any = None) -> None:
        if isinstance(payload, str):
            if charset is not None:
                cs: Any = charset if isinstance(charset, Charset) else Charset(charset)
                payload = payload.encode(cs.output_charset, "surrogateescape").decode("ascii", "surrogateescape")
            self._payload = payload
        elif isinstance(payload, (bytes, bytearray)):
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
        cs: Any = charset if isinstance(charset, Charset) else Charset(charset)
        self._charset = cs
        if "MIME-Version" not in self:
            self.add_header("MIME-Version", "1.0")
        if "Content-Type" not in self:
            self.add_header("Content-Type", "text/plain", charset=cs.get_output_charset())
        else:
            self.set_param("charset", cs.get_output_charset())
        if cs.input_charset != cs.get_output_charset():
            self._payload = self._coded(cs)
        if "Content-Transfer-Encoding" not in self:
            how: Any = cs.get_body_encoding()
            if isinstance(how, str):
                self._payload = self._coded(cs)
                self.add_header("Content-Transfer-Encoding", how)
            else:
                how(self)

    def _coded(self, cs: Any) -> Any:
        text: Any = self._payload
        if isinstance(text, str) and text:
            return cs.body_encode(text.encode("ascii", "surrogateescape"))
        return text

    def get_charset(self) -> Any:
        return self._charset

    # ---- the headers, a mapping that keeps order and doubles

    def __len__(self) -> int:
        return len(self._headers)

    def __getitem__(self, name: str) -> Any:
        return self.get(name)

    def __setitem__(self, name: str, val: Any) -> None:
        most: Any = self.policy.header_max_count(name)
        if most:
            low = name.lower()
            n = 0
            for h in self._headers:
                if h[0].lower() == low:
                    n += 1
            if n >= most:
                raise ValueError("There may be at most %s %s headers in a message" % (most, name))
        self._headers.append(self.policy.header_store_parse(name, val))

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
        return [self.policy.header_fetch_parse(h[0], h[1]) for h in self._headers]

    def items(self) -> list:
        return [(h[0], self.policy.header_fetch_parse(h[0], h[1])) for h in self._headers]

    def get(self, name: str, failobj: Any = None) -> Any:
        low = name.lower()
        for h in self._headers:
            if h[0].lower() == low:
                return self.policy.header_fetch_parse(h[0], h[1])
        return failobj

    def get_all(self, name: str, failobj: Any = None) -> Any:
        low = name.lower()
        found = [self.policy.header_fetch_parse(h[0], h[1]) for h in self._headers if h[0].lower() == low]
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
                self._headers[i] = self.policy.header_store_parse(k, _value)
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
        if hasattr(v, "params"):
            # read already
            out = [(str(v).partition(";")[0].strip(), "")]
            for k, t in v.params.items():
                out.append((k, '"' + utils.quote(t) + '"'))
            return out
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
            raise _err.HeaderParseError("No Content-Type header found")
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
                self._headers[i] = self.policy.header_store_parse(self._headers[i][0], text)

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

_FROM: Any = re.compile(r"(?m)^From ")


def new_boundary(text: str = "") -> str:
    while True:
        b = "===============%019d==" % random.randrange(9223372036854775807)
        if "--" + b not in text:
            return b


def _header_text(name: str, value: Any, most: int, linesep: str, raw_ok: bool) -> str:
    from email.header import Header
    h: Any
    if isinstance(value, Header):
        h = value
    else:
        v: str = str(value)
        if raw_ok and _raw8(v):
            return "%s: %s%s" % (name, v, linesep)
        if "\n" not in v and "\r" not in v and v.isascii() and (most == 0 or len(name) + 2 + len(v) <= most):
            return "%s: %s%s" % (name, v, linesep)
        h = Header(v, charset="unknown-8bit" if _raw8(v) else None, header_name=name)
    return "%s: %s%s" % (name, h.encode(maxlinelen=most, linesep=linesep), linesep)


class _Writer:
    """Makes the text of a message. `binary`: it becomes bytes, 8-bit text may stay."""

    def __init__(self, policy: Any, most: Any, mangle: Any, linesep: Any, binary: bool):
        self.policy: Any = policy
        self.most: Any = most
        self.mangle: Any = mangle
        self.linesep: Any = linesep
        self.binary: bool = binary
        self.other: Any = None      # what DecodedGenerator writes for a part

    def _of(self, msg: Any) -> Any:
        p: Any = msg.policy if self.policy is None else self.policy
        changes: Any = {}
        if self.most is not None and p.max_line_length != self.most:
            changes["max_line_length"] = self.most
        if self.linesep is not None and p.linesep != self.linesep:
            changes["linesep"] = self.linesep
        return p.clone(**changes) if changes else p

    def message(self, msg: Any, unixfrom: Any) -> str:
        p: Any = self._of(msg)
        eol: str = p.linesep
        out = ""
        if unixfrom:
            first: Any = msg.get_unixfrom()
            if not first:
                import time
                first = "From nobody " + time.ctime(time.time())
            out = first + eol
        return out + self.part(msg, p)

    def part(self, msg: Any, p: Any) -> str:
        # the body first: it may give a multipart its boundary, or change how it travels
        recoded: list = []
        body = self.body(msg, p, recoded)
        rows: Any = recoded if recoded else msg.raw_items()
        out: list = []
        for name, value in rows:
            line: str
            if self.binary:
                line = p.fold_binary(name, value).decode("utf-8", "surrogateescape")
            else:
                line = p.fold(name, value)
            if p.verify_generated_headers:
                if not line.endswith(p.linesep):
                    raise _err.HeaderWriteError("folded header does not end with %r: %r" % (p.linesep, line))
                if re.search(r"\r\n[^ \t]|\r[^ \t\n]|\n[^ \t]", line):
                    raise _err.HeaderWriteError("folded header contains newline: %r" % line)
            out.append(line)
        return "".join(out) + p.linesep + body

    def _mangled(self, text: str, p: Any) -> str:
        yes: Any = p.mangle_from_ if self.mangle is None else self.mangle
        if yes and "From " in text:
            return _FROM.sub(">From ", text)
        return text

    def body(self, msg: Any, p: Any, recoded: list) -> str:
        if self.other is not None:
            return self.other(msg)
        payload: Any = msg._payload
        main: str = msg.get_content_maintype()
        eol: str = p.linesep
        if main == "message" and isinstance(payload, list):
            if msg.get_content_type() == "message/delivery-status":
                blocks: list = []
                for part in payload:
                    text = self.part(part, p)
                    if text.endswith(eol):
                        text = text[:len(text) - len(eol)]
                    blocks.append(text)
                return eol.join(blocks)
            return self.part(payload[0], p)
        if main == "multipart":
            return self._multi(msg, payload, p)
        if payload is None:
            return ""
        if not isinstance(payload, str):
            raise TypeError("string payload expected: %s" % type(payload))
        if _raw8(payload) and not (self.binary and p.cte_type != "7bit"):
            cs: Any = msg.get_param("charset")
            if cs is not None:
                # it cannot stay 8-bit: written as if made for this charset
                twin: Any = Message()
                for name, value in msg.raw_items():
                    if name.lower() != "content-transfer-encoding":
                        twin.set_raw(name, str(value))
                twin.set_payload(payload, cs if isinstance(cs, str) else cs[2])
                payload = twin._payload
                cte: str = str(twin["Content-Transfer-Encoding"])
                found = False
                for name, value in msg.raw_items():
                    low: str = name.lower()
                    if low == "content-transfer-encoding":
                        found = True
                        value = cte
                    elif low == "content-type":
                        value = str(twin["Content-Type"])
                    recoded.append((name, value))
                if not found:
                    recoded.append(("Content-Transfer-Encoding", cte))
        return _lines(self._mangled(payload, p), eol)

    def _multi(self, msg: Any, payload: Any, p: Any) -> str:
        if isinstance(payload, str):
            return payload
        eol: str = p.linesep
        parts: list = []
        if payload is not None:
            if not isinstance(payload, list):
                payload = [payload]
            for part in payload:
                parts.append(self.part(part, p))
        boundary: Any = msg.get_boundary()
        if not boundary:
            boundary = new_boundary(eol.join(parts))
            msg.set_boundary(boundary)
        out = ""
        if msg.preamble is not None:
            out = _lines(self._mangled(msg.preamble, p), eol) + eol
        out += "--" + boundary + eol
        out += (eol + "--" + boundary + eol).join(parts)
        out += eol + "--" + boundary + "--" + eol
        if msg.epilogue is not None:
            out += _lines(self._mangled(msg.epilogue, p), eol)
        return out


def _lines(text: str, linesep: str) -> str:
    if linesep == "\n" and "\r" not in text:
        return text
    return linesep.join(text.replace("\r\n", "\n").replace("\r", "\n").split("\n"))
