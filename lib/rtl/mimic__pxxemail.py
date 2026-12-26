# SPDX-License-Identifier: 0BSD
# What email.message, email.policy, email.headerregistry and email.contentmanager
# are made of: they need each other. Message itself is further down.
import binascii
import datetime
import random
import re
from typing import Any
from urllib.parse import quote as _percent, unquote_to_bytes as _unpercent

import base64
import quopri

import email_charset as charsets
import email_errors as _err
import email_utils as utils
from email_charset import Charset, quoted_printable

NOLIMIT = 1 << 30


def _raw8(s: Any) -> bool:
    """Does the text hold bytes that were no ASCII when it was read?"""
    if s.isascii():
        return False
    for c in s:
        if "\udc80" <= c <= "\udcff":
            return True
    return False


# ---- encoded words, as the policies write them (email.header has its own way)

_WORD: Any = re.compile(r"(=\?[^?\s]+\?[bBqQ]\?[^?\s]*\?=)")
_SAFE = "-!*+/ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789"


def _ew(text: str, charset: str) -> str:
    raw: Any
    if charset == "unknown-8bit":
        raw = text.encode("ascii", "surrogateescape")
    else:
        raw = text.encode(charset, "surrogateescape")
    q = ""
    for b in raw:
        if b == 32:
            q += "_"
        elif chr(b) in _SAFE:
            q += chr(b)
        else:
            q += "=%02X" % b
    if len(q) - (len(raw) + 2) // 3 * 4 < 5:
        return "=?%s?q?%s?=" % (charset, q)
    return "=?%s?b?%s?=" % (charset, binascii.b2a_base64(raw, newline=False).decode("ascii"))


def _un_ew(word: str) -> str:
    bits: list = word.split("?")
    cs: str = bits[1].partition("*")[0]
    text: str = bits[3]
    raw: Any
    if bits[2] in "qQ":
        out = bytearray()
        i = 0
        while i < len(text):
            c = text[i]
            if c == "_":
                out.append(32)
            elif c == "=" and re.match("[0-9a-fA-F]{2}", text[i + 1:i + 3]):
                out.append(int(text[i + 1:i + 3], 16))
                i += 2
            else:
                out += c.encode("ascii", "surrogateescape")
            i += 1
        raw = bytes(out)
    else:
        try:
            raw = binascii.a2b_base64(text + "==="[:-len(text) % 4])
        except binascii.Error:
            return word
    try:
        return raw.decode(cs)
    except UnicodeDecodeError:
        return raw.decode(cs, "surrogateescape")
    except LookupError:
        return raw.decode("ascii", "surrogateescape")


def _decoded(text: str) -> str:
    """The text with its encoded words read; the space between two of them is not text."""
    if "=?" not in text:
        return text
    parts: list = _WORD.split(text)
    out = ""
    for i in range(len(parts)):
        p: str = parts[i]
        if i % 2:
            out += _un_ew(p)
        elif 0 < i < len(parts) - 1 and p.isspace():
            pass
        else:
            out += p
    return out


# ---- putting a header on lines

def _steal(lines: list) -> str:
    """The space at the end of the last line, taken off it."""
    last: str = lines[-1]
    if last and last[-1] in " \t":
        lines[-1] = last[:-1]
        return last[-1]
    return ""


def _put_ew(lines: list, text: str, most: int, last: int, charset: str) -> int:
    """Encoded word(s) at the end; `last`: where on this line one stands already, or -1."""
    if last >= 0:
        text = _decoded(lines[-1][last:] + text)
        lines[-1] = lines[-1][:last]
    at = len(lines[-1]) if last < 0 else last
    tail = ""
    if text[-1:] in (" ", "\t"):
        tail = text[-1]
        text = text[:-1]
    chrome = len(charset) + 7
    if chrome + 1 >= most:
        raise _err.HeaderParseError("max_line_length is too small to fit an encoded word")
    while text:
        room = most - len(lines[-1])
        n = room - chrome
        if n <= 0:
            _steal(lines)
            lines.append(" ")
            at = 1
            continue
        if n > len(text):
            n = len(text)
        w = _ew(text[:n], charset)
        while len(w) > room:
            over = len(w) - room
            n -= max(1, over // 12)
            w = _ew(text[:n], charset)
        # the steps above may have taken too much
        while n < len(text):
            more = _ew(text[:n + 1], charset)
            if len(more) > room:
                break
            n += 1
            w = more
        lines[-1] += w
        text = text[n:]
        if text:
            lines.append(" ")
            at = 1
    lines[-1] += tail
    return at


def _put_text(lines: list, text: str, most: int, utf8: bool, last: int = -1, name: bool = False) -> int:
    """Text that may be cut at its spaces and encoded where that is needed. The
    words of a `name` have the space behind them with them."""
    toks: list = re.findall(r"[^ \t]+[ \t]*|[ \t]+", text) if name else re.split(r"([ \t]+)", text)
    for tok in toks:
        if not tok:
            continue
        if not utf8 and not tok.isascii():
            last = _put_ew(lines, tok, most, last, "unknown-8bit" if _raw8(tok) else "utf-8")
        elif len(tok) <= most - len(lines[-1]):
            lines[-1] += tok
        else:
            if len(tok) + 1 <= most:
                sp = _steal(lines)
                if sp or tok[0] in " \t":
                    lines.append(sp + tok)
                    last = -1
                    continue
            last = _put_ew(lines, tok, most, last, "utf-8")
    return last


def _put_whole(lines: list, text: str, most: int) -> None:
    """Text that stays in one piece."""
    if len(text) > most - len(lines[-1]):
        sp = _steal(lines)
        if sp or text[0] in " \t":
            lines.append(sp + text)
            return
    lines[-1] += text


def _put_params(lines: list, params: Any, most: int, utf8: bool) -> None:
    for name, value in params:
        if not lines[-1].rstrip().endswith(";"):
            lines[-1] += ";"
        if value is None:
            _put_whole(lines, " " + name, most)
            continue
        cs = "us-ascii"
        plain = value.isascii()
        if not plain:
            cs = "unknown-8bit" if _raw8(value) else "utf-8"
        if plain or (utf8 and cs == "utf-8"):
            one = "%s=%s" % (name, _quoted(value))
        else:
            one = "%s*=%s''%s" % (name, cs, _pc(value))
        if len(lines[-1]) + len(one) + 1 <= most:
            lines[-1] += " " + one
            continue
        if len(one) + 2 <= most:
            lines.append(" " + one)
            continue
        # RFC 2231: in numbered pieces
        k = 0
        extra = cs + "''"
        while value:
            chrome = len(name) + len(str(k)) + 3 + len(extra)
            if most <= chrome + 3:
                most = 78
            room = most - chrome - 2
            n = room
            enc = _pc(value[:n])
            while len(enc) > room:
                n -= 1
                enc = _pc(value[:n])
            lines.append(" %s*%s*=%s%s" % (name, k, extra, enc))
            extra = ""
            k += 1
            value = value[n:]
            if value:
                lines[-1] += ";"


def _pc(value: str) -> str:
    return _percent(value.encode("utf-8", "surrogateescape"), safe="")


def _quoted(s: str) -> str:
    return '"' + s.replace("\\", "\\\\").replace('"', '\\"') + '"'


# ---- addresses

_SPECIALS = '()<>@,:;.\\"[]'


def _pieces_of(s: str) -> list:
    """[kind, text, text as written]: kind is " for a quoted string, ( for a
    comment, space, a special character, or a for an atom."""
    out: list = []
    i = 0
    n = len(s)
    while i < n:
        c = s[i]
        if c in " \t\r\n":
            j = i
            while j < n and s[j] in " \t\r\n":
                j += 1
            out.append((" ", " ", s[i:j]))
        elif c == '"':
            j = i + 1
            t = ""
            while j < n and s[j] != '"':
                if s[j] == "\\" and j + 1 < n:
                    j += 1
                t += s[j]
                j += 1
            j += 1
            out.append(('"', t, s[i:j]))
        elif c == "(":
            deep = 0
            j = i
            while j < n:
                if s[j] == "\\":
                    j += 1
                elif s[j] == "(":
                    deep += 1
                elif s[j] == ")":
                    deep -= 1
                    if deep == 0:
                        break
                j += 1
            j += 1
            out.append(("(", s[i + 1:j - 1], s[i:j]))
        elif c == "[":
            j = s.find("]", i)
            j = n if j < 0 else j + 1
            out.append(("a", s[i:j], s[i:j]))
        elif c in "<>@,:;":
            j = i + 1
            out.append((c, c, c))
        else:
            j = i
            while j < n and s[j] not in ' \t\r\n"(<>@,:;[':
                j += 1
            out.append(("a", s[i:j], s[i:j]))
        i = j
    return out


def _phrase(toks: list) -> str:
    """A display name, its encoded words read, its comments gone."""
    out = ""
    gap = False
    for kind, text, raw in toks:
        if kind == "(" or kind == " ":
            gap = True
            continue
        if gap and out:
            out += " "
        gap = False
        out += text
    return _decoded(out)


class _Mailbox:
    def __init__(self) -> None:
        self.name: Any = None
        self.user = ""
        self.domain = ""
        self.source = ""
        self.head = ""          # the display name as it was written
        self.spec = ""          # and what follows it


class _Team:
    def __init__(self) -> None:
        self.name: Any = None
        self.boxes: list = []
        self.source = ""


def _spec_of(toks: list, box: Any, faults: list) -> None:
    """local part @ domain"""
    toks = [t for t in toks if t[0] not in " ("]
    user = ""
    domain = ""
    seen = False
    for kind, text, raw in toks:
        if kind == "@" and not seen:
            seen = True
        elif seen:
            domain += text
        else:
            user += text
    if not seen:
        faults.append(_err.InvalidHeaderDefect("addr-spec local part with no domain"))
    odd = False
    for i in range(len(toks)):
        kind = toks[i][0]
        if kind == "@":
            break
        # two words with nothing between them
        if i and kind in 'a"' and toks[i - 1][0] in 'a"' and kind != toks[i - 1][0] or \
                i and kind == "a" and toks[i - 1][0] == "a" and not (
                    toks[i][1].startswith(".") or toks[i - 1][1].endswith(".")):
            odd = True
    if odd:
        faults.append(_err.InvalidHeaderDefect("local-part is not dot-atom, quoted-string, or obs-local-part"))
    if not user.isascii():
        faults.append(_err.NonASCIILocalPartDefect("local-part contains non-ASCII characters)"))
    box.user = user
    box.domain = domain


def _mailbox(toks: list, faults: list) -> Any:
    box = _Mailbox()
    box.source = "".join([t[2] for t in toks]).strip()
    at = -1
    for i in range(len(toks)):
        if toks[i][0] == "<":
            at = i
            break
    if at < 0:
        _spec_of(toks, box, faults)
        box.spec = box.source
        return box
    box.name = _phrase(toks[:at])
    head = "".join([t[2] for t in toks[:at]])
    box.head = head.lstrip()
    end = len(toks)
    for i in range(at + 1, len(toks)):
        if toks[i][0] == ">":
            end = i
            break
    if end == len(toks):
        faults.append(_err.InvalidHeaderDefect("missing trailing '>' on angle-addr"))
    inner: list = toks[at + 1:end]
    # a route, `<@a,@b:c@d>`, is not used any more
    for i in range(len(inner)):
        if inner[i][0] == ":":
            inner = inner[i + 1:]
            break
    _spec_of(inner, box, faults)
    box.spec = "<" + "".join([t[2] for t in inner]).strip() + ">"
    return box


def _address_list(s: str, faults: list) -> list:
    """The addresses and groups in the text."""
    out: list = []
    cur: list = []
    team: Any = None
    deep = False
    toks: list = _pieces_of(s)
    toks.append((",", ",", ""))
    for t in toks:
        kind = t[0]
        if kind == "<":
            deep = True
        elif kind == ">":
            deep = False
        if t[2] == "":
            deep = False
        if kind == ":" and not deep and team is None:
            team = _Team()
            team.name = _phrase(cur)
            cur = []
            continue
        if (kind == "," or kind == ";") and not deep:
            if [x for x in cur if x[0] not in " ("]:
                box: Any = _mailbox(cur, faults)
                if team is None:
                    out.append(box)
                else:
                    team.boxes.append(box)
            elif cur and t[2] and team is None:
                if out or kind == ",":
                    pass
            cur = []
            if (kind == ";" or t[2] == "") and team is not None:
                if kind != ";":
                    faults.append(_err.InvalidHeaderDefect("end of header in group"))
                out.append(team)
                team = None
            continue
        cur.append(t)
    return out


class Address:
    def __init__(self, display_name: str = "", username: str = "", domain: str = "", addr_spec: Any = None):
        """A name and an address, the last in two parts or as addr_spec."""
        if "\r" in display_name + username + domain + (addr_spec or "") or \
                "\n" in display_name + username + domain + (addr_spec or ""):
            raise ValueError("invalid arguments; address parts cannot contain CR or LF")
        if addr_spec is not None:
            if username or domain:
                raise TypeError("addrspec specified when username and/or domain also specified")
            faults: list = []
            toks: list = _pieces_of(addr_spec)
            used: list = []
            for t in toks:
                if t[0] in "<,;:(":
                    break
                if t[0] == " " and [x for x in used if x[0] == "@"]:
                    used.append(t)
                    break
                used.append(t)
            box = _Mailbox()
            _spec_of(used, box, faults)
            if len(used) < len(toks):
                raise ValueError("Invalid addr_spec; only %r could be parsed from %r"
                                 % ("".join([t[2] for t in used]), addr_spec))
            if faults:
                raise faults[0]
            username = box.user
            domain = box.domain
        self._display_name: str = display_name
        self._username: str = username
        self._domain: str = domain

    @property
    def display_name(self) -> str:
        return self._display_name

    @property
    def username(self) -> str:
        return self._username

    @property
    def domain(self) -> str:
        return self._domain

    @property
    def addr_spec(self) -> str:
        user: str = self._username
        odd = user.startswith(".") or user.endswith(".") or ".." in user
        for c in user:
            if c in '()<>@,:;\\"[] \t':
                odd = True
        if odd:
            user = _quoted(user)
        if self._domain:
            return user + "@" + self._domain
        if not user:
            return "<>"
        return user

    def __repr__(self) -> str:
        return "Address(display_name=%r, username=%r, domain=%r)" % (
            self._display_name, self._username, self._domain)

    def __str__(self) -> str:
        name: str = self._display_name
        for c in name:
            if c in _SPECIALS:
                name = _quoted(name)
                break
        spec: str = self.addr_spec
        if name:
            return "%s <%s>" % (name, "" if spec == "<>" else spec)
        return spec

    def __eq__(self, other: Any) -> Any:
        if not isinstance(other, Address):
            return NotImplemented
        return (self._display_name == other.display_name and self._username == other.username
                and self._domain == other.domain)



class Group:
    def __init__(self, display_name: Any = None, addresses: Any = None):
        """A named list of addresses; with the name None one address by itself."""
        self._display_name: Any = display_name
        self._addresses: Any = tuple(addresses) if addresses else ()

    @property
    def display_name(self) -> Any:
        return self._display_name

    @property
    def addresses(self) -> Any:
        return self._addresses

    def __repr__(self) -> str:
        # (CPython leaves the last parenthesis out as well)
        return "Group(display_name=%r, addresses=%r" % (self._display_name, self._addresses)

    def __str__(self) -> str:
        if self._display_name is None and len(self._addresses) == 1:
            return str(self._addresses[0])
        name: Any = self._display_name
        if name is not None:
            for c in name:
                if c in _SPECIALS:
                    name = _quoted(name)
                    break
        text = ", ".join([str(a) for a in self._addresses])
        if text:
            text = " " + text
        return "%s:%s;" % (name, text)

    def __eq__(self, other: Any) -> Any:
        if not isinstance(other, Group):
            return NotImplemented
        return self._display_name == other.display_name and self._addresses == other.addresses



# ---- the header objects: text, with what was read out of it

class BaseHeader(str):
    kind = "text"
    max_count: Any = None

    def __new__(cls, name: str, value: Any) -> Any:
        info: Any = _read(cls.kind, value)
        me: Any = str.__new__(cls, info["text"])
        me._name = name
        me._info = info
        return me

    @property
    def name(self) -> str:
        return self._name

    @property
    def defects(self) -> Any:
        return tuple(self._info["defects"])

    def fold(self, *, policy: Any) -> str:
        most: int = policy.max_line_length or NOLIMIT
        utf8: bool = bool(policy.utf8)
        lines: list = [self._name + ":"]
        _FOLD[self.kind](lines, self._info, most, utf8)
        return policy.linesep.join(lines) + policy.linesep


class UnstructuredHeader(BaseHeader):
    kind = "text"


class UniqueUnstructuredHeader(UnstructuredHeader):
    max_count = 1


class DateHeader(BaseHeader):
    """`datetime`: the moment, or None where the text is no date."""
    kind = "date"

    @property
    def datetime(self) -> Any:
        return self._info["datetime"]


class UniqueDateHeader(DateHeader):
    max_count = 1


class AddressHeader(BaseHeader):
    kind = "address"

    @property
    def groups(self) -> Any:
        return self._info["groups"]

    @property
    def addresses(self) -> Any:
        out: list = []
        for g in self._info["groups"]:
            out.extend(g.addresses)
        return tuple(out)


class UniqueAddressHeader(AddressHeader):
    max_count = 1


class SingleAddressHeader(AddressHeader):
    @property
    def address(self) -> Any:
        found: Any = self.addresses
        if len(found) != 1:
            raise ValueError("value of single address header %s is not a single address" % self._name)
        return found[0]


class UniqueSingleAddressHeader(SingleAddressHeader):
    max_count = 1


class MIMEVersionHeader(BaseHeader):
    kind = "version"
    max_count = 1

    @property
    def major(self) -> Any:
        return self._info["major"]

    @property
    def minor(self) -> Any:
        return self._info["minor"]

    @property
    def version(self) -> Any:
        return self._info["version"]


class ParameterizedMIMEHeader(BaseHeader):
    max_count = 1

    @property
    def params(self) -> Any:
        return self._info["params"]


class ContentTypeHeader(ParameterizedMIMEHeader):
    kind = "type"

    @property
    def maintype(self) -> str:
        return self._info["main"]

    @property
    def subtype(self) -> str:
        return self._info["sub"]

    @property
    def content_type(self) -> str:
        return self._info["main"] + "/" + self._info["sub"]


class ContentDispositionHeader(ParameterizedMIMEHeader):
    kind = "disposition"

    @property
    def content_disposition(self) -> Any:
        return self._info["main"]


class ContentTransferEncodingHeader(BaseHeader):
    kind = "cte"
    max_count = 1

    @property
    def cte(self) -> str:
        return self._info["cte"]


class MessageIDHeader(BaseHeader):
    kind = "id"
    max_count = 1


def _read(kind: str, value: Any) -> Any:
    info: Any = {"text": "", "defects": []}
    faults: list = info["defects"]
    if kind == "date":
        when: Any = None
        if isinstance(value, datetime.datetime):
            when = value
        elif not value:
            faults.append(_err.HeaderMissingRequiredValue())
        else:
            try:
                when = utils.parsedate_to_datetime(value)
            except ValueError:
                faults.append(_err.InvalidDateDefect("Invalid date value or format"))
        info["datetime"] = when
        info["text"] = value or "" if when is None else utils.format_datetime(when)
        return info
    if kind == "address":
        if not isinstance(value, str):
            if not hasattr(value, "__iter__"):
                value = [value]
            value = ", ".join([str(x) for x in value])
        found: list = _address_list(value, faults)
        groups: list = []
        for one in found:
            if isinstance(one, _Team):
                groups.append(Group(one.name, [Address(b.name or "", b.user, b.domain) for b in one.boxes]))
            else:
                groups.append(Group(None, [Address(one.name or "", one.user, one.domain)]))
        info["groups"] = tuple(groups)
        info["found"] = found
        info["text"] = ", ".join([str(g) for g in groups])
        return info
    if not isinstance(value, str):
        value = str(value) if hasattr(value, "encode") else value[:]
    info["text"] = value
    if kind == "text":
        info["text"] = _decoded(value)
        info["fold"] = info["text"]
        if _raw8(info["text"]):
            info["text"] = info["text"].encode("utf-8", "surrogateescape").decode("utf-8", "replace")
        return info
    bare: str = _phrase(_pieces_of(value)) if kind != "id" else value.strip()
    if kind == "version":
        got: Any = re.fullmatch(r"([0-9]+)\s*\.\s*([0-9]+)", bare)
        info["major"] = int(got.group(1)) if got else None
        info["minor"] = int(got.group(2)) if got else None
        info["version"] = "%d.%d" % (info["major"], info["minor"]) if got else None
        if not bare:
            faults.append(_err.HeaderMissingRequiredValue("Missing MIME version number (eg: 1.0)"))
        elif not got:
            faults.append(_err.InvalidHeaderDefect("Expected MIME version number but found '%s'" % value))
        return info
    if kind == "cte":
        info["cte"] = bare.lower() or "7bit"
        if not bare:
            faults.append(_err.HeaderMissingRequiredValue("Missing content transfer encoding"))
        return info
    if kind == "id":
        if not re.fullmatch(r"<[^<>\s]+>", bare):
            faults.append(_err.InvalidHeaderDefect(
                "Invalid msg-id: HeaderParseError(\"expected msg-id but found '%s'\")" % value))
        return info
    # a type or a disposition, and parameters
    parts: list = _pieces(value)
    first: str = parts[0] if parts else ""
    clean: str = _phrase(_pieces_of(first)).strip()
    info["main"] = "text"
    info["sub"] = "plain"
    ok = True
    if kind == "type":
        if not value.strip():
            faults.append(_err.HeaderMissingRequiredValue("Missing content type specification"))
            ok = False
        elif not re.fullmatch(r"[^\s/;=]+/[^\s/;=]+", clean):
            faults.append(_err.InvalidHeaderDefect("Invalid content type"))
            ok = False
        else:
            info["main"], info["sub"] = clean.lower().split("/")
    else:
        info["main"] = clean.lower() if clean else None
        if not clean:
            faults.append(_err.HeaderMissingRequiredValue("Missing content disposition"))
    info["head"] = first if ok else value
    pairs: list = []
    for p in parts[1:]:
        if "=" in p:
            i = p.index("=")
            if p[:i].strip():
                pairs.append((p[:i].strip(), p[i + 1:].strip()))
        elif p.strip():
            pairs.append((p.strip(), None))
    named: Any = {}
    show: list = []
    if ok:
        for k, t in _joined(pairs):
            if k.lower() not in named:
                named[k.lower()] = t
                show.append((k, t))
        for k, v in pairs:
            if v is None:
                show.append((k, None))
    info["params"] = _frozen(named)
    info["show"] = show
    text: str = info["head"]
    for k, v in show:
        text += "; " + k if v is None else "; %s=%s" % (k, _quoted(v))
    if ok and not show and value.rstrip().endswith(";"):
        text += ";"
        info["head"] = text
    info["text"] = text
    return info


def _joined(pairs: list) -> list:
    """The parameters with values, those of RFC 2231 decoded and put together."""
    order: list = []
    found: Any = {}
    for k, v in pairs:
        if v is None:
            continue
        got: Any = re.fullmatch(r"([^*]+)(?:\*([0-9]+))?(\*)?", k)
        name: str = k
        n = 0
        coded = False
        if got:
            name = got.group(1)
            n = int(got.group(2) or 0)
            coded = got.group(3) is not None
        if name.lower() not in found:
            found[name.lower()] = []
            order.append(name)
        found[name.lower()].append((n, coded, utils.unquote(v)))
    out: list = []
    for name in order:
        bits: list = found[name.lower()]
        if len(bits) == 1 and not bits[0][1]:
            out.append((name, bits[0][2]))
            continue
        bits.sort(key=lambda b: b[0])
        cs = "us-ascii"
        text = ""
        first = True
        for n, coded, t in bits:
            if coded:
                if first and t.count("'") >= 2:
                    cs, _lang, t = t.split("'", 2)
                raw: Any = _unpercent(t)
                try:
                    t = raw.decode(cs or "us-ascii", "surrogateescape")
                except LookupError:
                    t = raw.decode("us-ascii", "surrogateescape")
            first = False
            text += t
        out.append((name, text))
    return out


def _frozen(d: Any) -> Any:
    from types import MappingProxyType
    return MappingProxyType(d)


def _fold_text(lines: list, info: Any, most: int, utf8: bool) -> None:
    text: str = info["fold"]
    if text:
        _put_text(lines, " " + text, most, utf8)


def _fold_plain(lines: list, info: Any, most: int, utf8: bool) -> None:
    if info["text"]:
        lines[-1] += " " + info["text"]


def _fold_params(lines: list, info: Any, most: int, utf8: bool) -> None:
    if info["text"]:
        lines[-1] += " " + info["head"]
    _put_params(lines, info["show"], most, utf8)


def _put_box(lines: list, box: Any, most: int, utf8: bool, lead: str) -> None:
    source: str = box.source
    if utf8 or source.isascii():
        text = lead + source
        if len(text) <= most - len(lines[-1]):
            lines[-1] += text
            return
        if len(text) + 1 <= most or not box.head:
            _put_whole(lines, text, most)
            return
    else:
        alone: list = [""]
        _put_parts(alone, box, most, utf8, lead)
        if len(alone) == 1:
            if len(alone[0]) > most - len(lines[-1]):
                lines.append(_steal(lines))
            lines[-1] += alone[0]
            return
    _put_parts(lines, box, most, utf8, lead)


def _put_parts(lines: list, box: Any, most: int, utf8: bool, lead: str) -> None:
    head: str = lead + box.head
    if head.isascii() or utf8:
        _put_text(lines, head, most, utf8, -1, True)
    else:
        last = -1
        text = ""
        for kind, t, raw in _pieces_of(head):
            text += t if kind in '"(' and not raw.isascii() else raw
        _put_text(lines, text, most, utf8, last, True)
    if box.head and head[-1] not in " \t":
        lines[-1] += " "
    _put_whole(lines, box.spec, most)


def _fold_addresses(lines: list, info: Any, most: int, utf8: bool) -> None:
    n = 0
    for one in info["found"]:
        if n:
            lines[-1] += ","
        n += 1
        if isinstance(one, _Team):
            _put_text(lines, " " + one.name, most, utf8)
            lines[-1] += ":"
            k = 0
            for box in one.boxes:
                if k:
                    lines[-1] += ","
                k += 1
                _put_box(lines, box, most, utf8, " ")
            lines[-1] += ";"
        else:
            _put_box(lines, one, most, utf8, " ")


_FOLD: Any = {"text": _fold_text, "date": _fold_plain, "address": _fold_addresses, "version": _fold_plain,
              "cte": _fold_plain, "id": _fold_plain, "type": _fold_params, "disposition": _fold_params}

_default_header_map: Any = {
    "subject": UniqueUnstructuredHeader, "date": UniqueDateHeader, "resent-date": DateHeader,
    "orig-date": UniqueDateHeader, "sender": UniqueSingleAddressHeader, "resent-sender": SingleAddressHeader,
    "to": UniqueAddressHeader, "resent-to": AddressHeader, "cc": UniqueAddressHeader,
    "resent-cc": AddressHeader, "bcc": UniqueAddressHeader, "resent-bcc": AddressHeader,
    "from": UniqueAddressHeader, "resent-from": AddressHeader, "reply-to": UniqueAddressHeader,
    "mime-version": MIMEVersionHeader, "content-type": ContentTypeHeader,
    "content-disposition": ContentDispositionHeader,
    "content-transfer-encoding": ContentTransferEncodingHeader, "message-id": MessageIDHeader,
}


class HeaderRegistry:
    def __init__(self, base_class: Any = BaseHeader, default_class: Any = UnstructuredHeader,
                 use_default_map: Any = True):
        self.registry: Any = {}
        self.base_class: Any = base_class
        self.default_class: Any = default_class
        if use_default_map:
            self.registry.update(_default_header_map)

    def map_to_type(self, name: str, cls: Any) -> None:
        self.registry[name.lower()] = cls

    def __getitem__(self, name: str) -> Any:
        return self.registry.get(name.lower(), self.default_class)

    def __call__(self, name: str, value: Any) -> Any:
        made: Any = self[name]
        return made(name, value)


# ---- the policies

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


class EmailPolicy(Policy):
    """Headers are objects that know what they say."""
    utf8: Any
    refold_source: Any
    header_factory: Any
    content_manager: Any
    _defaults: Any = {"raise_on_defect": False, "linesep": "\n", "cte_type": "8bit", "max_line_length": 78,
                      "mangle_from_": False, "message_factory": None, "verify_generated_headers": True,
                      "utf8": False, "refold_source": "long", "header_factory": HeaderRegistry(),
                      "content_manager": None}

    def header_max_count(self, name: str) -> Any:
        f: Any = self.header_factory
        return f[name].max_count

    def header_store_parse(self, name: str, value: Any) -> Any:
        if hasattr(value, "name") and value.name.lower() == name.lower():
            return name, value
        if isinstance(value, str) and len(value.splitlines()) > 1:
            raise ValueError("Header values may not contain linefeed or carriage return characters")
        f: Any = self.header_factory
        return name, f(name, value)

    def header_fetch_parse(self, name: str, value: Any) -> Any:
        if hasattr(value, "name"):
            return value
        text = re.sub("\r\n|\r|\n", "", value)
        f: Any = self.header_factory
        return f(name, text)

    def _fold(self, name: str, value: Any, raw_ok: bool) -> str:
        if hasattr(value, "name"):
            return value.fold(policy=self)
        most: int = self.max_line_length or NOLIMIT
        rows: list = value.splitlines()
        again = self.refold_source == "all"
        if self.refold_source == "long" and rows:
            again = len(rows[0]) + len(name) + 2 > most
            for r in rows[1:]:
                if len(r) > most:
                    again = True
        if not again and not value.isascii():
            again = not self.utf8 or _raw8(value)
        if again:
            f: Any = self.header_factory
            return f(name, "".join(rows)).fold(policy=self)
        return name + ": " + self.linesep.join(rows) + self.linesep

    def fold(self, name: str, value: Any) -> str:
        return self._fold(name, value, False)

    def fold_binary(self, name: str, value: Any) -> bytes:
        return self._fold(name, value, True).encode("utf-8" if self.utf8 else "ascii", "surrogateescape")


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


# ---- content: what set_content and get_content do for each type

class ContentManager:
    def __init__(self) -> None:
        self.get_handlers: Any = {}
        self.set_handlers: Any = {}

    def add_get_handler(self, key: str, handler: Any) -> None:
        self.get_handlers[key] = handler

    def add_set_handler(self, typekey: Any, handler: Any) -> None:
        self.set_handlers[typekey] = handler

    def get_content(self, msg: Any, *args: Any, **kw: Any) -> Any:
        kind: str = msg.get_content_type()
        for key in (kind, msg.get_content_maintype(), ""):
            if key in self.get_handlers:
                return self.get_handlers[key](msg, *args, **kw)
        raise KeyError(kind)

    def set_content(self, msg: Any, obj: Any, *args: Any, **kw: Any) -> None:
        if msg.get_content_maintype() == "multipart":
            raise TypeError("set_content not valid on multipart")
        handler: Any = None
        for t in type(obj).__mro__:
            for key in (t, t.__name__):
                if handler is None and key in self.set_handlers:
                    handler = self.set_handlers[key]
        if handler is None and None in self.set_handlers:
            handler = self.set_handlers[None]
        if handler is None:
            name: str = type(obj).__name__
            raise KeyError("builtins." + name if type(obj).__module__ == "builtins" else name)
        msg.clear_content()
        handler(msg, obj, *args, **kw)


raw_data_manager: Any = ContentManager()


def get_text_content(msg: Any, errors: str = "replace") -> str:
    raw: Any = msg.get_payload(decode=True)
    return raw.decode(msg.get_param("charset", "ASCII"), errors=errors)


def get_non_text_content(msg: Any) -> Any:
    return msg.get_payload(decode=True)


def get_message_content(msg: Any) -> Any:
    return msg.get_payload(0)


def get_and_fixup_unknown_message_content(msg: Any) -> bytes:
    return bytes(msg.get_payload(0))


raw_data_manager.add_get_handler("text", get_text_content)
for _k in ("audio", "image", "video", "application"):
    raw_data_manager.add_get_handler(_k, get_non_text_content)
for _k in ("rfc822", "external-body"):
    raw_data_manager.add_get_handler("message/" + _k, get_message_content)
raw_data_manager.add_get_handler("message", get_and_fixup_unknown_message_content)


def _start_content(msg: Any, main: str, sub: str, headers: Any) -> None:
    msg["Content-Type"] = main + "/" + sub
    if headers:
        made: list = []
        for h in headers:
            if not hasattr(h, "name"):
                k, v = msg.policy.header_source_parse([h])
                f: Any = msg.policy.header_factory
                h = f(k, v)
            made.append(h)
        for h in made:
            if h.defects:
                raise ValueError("Invalid header: " + h.fold(policy=msg.policy)) from h.defects[0]
            msg[h.name] = h


def _end_content(msg: Any, disposition: Any, filename: Any, cid: Any, params: Any) -> None:
    if disposition is None and filename is not None:
        disposition = "attachment"
    if disposition is not None:
        msg["Content-Disposition"] = disposition
    if filename is not None:
        msg.set_param("filename", filename, header="Content-Disposition", replace=True)
    if cid is not None:
        msg["Content-ID"] = cid
    if params is not None:
        for k, v in params.items():
            msg.set_param(k, v)


def _b64_lines(data: Any, most: int) -> str:
    size = most // 4 * 3
    out: list = []
    for i in range(0, len(data), size):
        out.append(binascii.b2a_base64(data[i:i + size]).decode("ascii"))
    return "".join(out)


def _text_out(text: str, charset: str, cte: Any, policy: Any) -> Any:
    rows: list = text.encode(charset).splitlines()
    eol: bytes = policy.linesep.encode("ascii")
    plain = b"\n".join(rows) + b"\n"
    sent = eol.join(rows) + eol
    most: int = policy.max_line_length or NOLIMIT
    if cte is None:
        long = max([len(r) for r in rows]) if rows else 0
        if long <= most:
            if plain.isascii():
                return "7bit", plain.decode("ascii")
            if policy.cte_type == "8bit":
                return "8bit", plain.decode("ascii", "surrogateescape")
        some = eol.join(rows[:10]) + eol
        if len(quoted_printable(some, most, "\n")) > len(binascii.b2a_base64(some)):
            cte = "base64"
        else:
            cte = "quoted-printable"
    if cte == "7bit":
        return cte, plain.decode("ascii")
    if cte == "8bit":
        return cte, plain.decode("ascii", "surrogateescape")
    if cte == "quoted-printable":
        return cte, quoted_printable(plain, most, "\n")
    if cte == "base64":
        return cte, _b64_lines(sent, most)
    raise ValueError("Unknown content transfer encoding " + str(cte))


def set_text_content(msg: Any, string: Any, subtype: str = "plain", charset: str = "utf-8", cte: Any = None,
                     disposition: Any = None, filename: Any = None, cid: Any = None, params: Any = None,
                     headers: Any = None) -> None:
    _start_content(msg, "text", subtype, headers)
    cte, text = _text_out(str(string), charset, cte, msg.policy)
    msg.set_payload(text)
    msg.set_param("charset", charsets.ALIASES.get(charset, charset), replace=True)
    msg["Content-Transfer-Encoding"] = cte
    _end_content(msg, disposition, filename, cid, params)


def set_message_content(msg: Any, message: Any, subtype: str = "rfc822", cte: Any = None,
                        disposition: Any = None, filename: Any = None, cid: Any = None, params: Any = None,
                        headers: Any = None) -> None:
    if subtype == "partial":
        raise ValueError("message/partial is not supported for Message objects")
    if subtype == "rfc822":
        if cte not in (None, "7bit", "8bit", "binary"):
            raise ValueError("message/rfc822 parts do not support cte=" + str(cte))
        cte = "8bit" if cte is None else cte
    elif subtype == "external-body":
        if cte not in (None, "7bit"):
            raise ValueError("message/external-body parts do not support cte=" + str(cte))
        cte = "7bit"
    elif cte is None:
        cte = "7bit"
    _start_content(msg, "message", subtype, headers)
    msg.set_payload([message])
    msg["Content-Transfer-Encoding"] = cte
    _end_content(msg, disposition, filename, cid, params)


def set_bytes_content(msg: Any, data: Any, maintype: str, subtype: str, cte: str = "base64",
                      disposition: Any = None, filename: Any = None, cid: Any = None, params: Any = None,
                      headers: Any = None) -> None:
    _start_content(msg, maintype, subtype, headers)
    raw = bytes(data)
    text = ""
    if cte == "base64":
        text = _b64_lines(raw, msg.policy.max_line_length or 76)
    elif cte == "quoted-printable":
        text = binascii.b2a_qp(raw, istext=False, header=False, quotetabs=True).decode("ascii")
    elif cte == "7bit":
        text = raw.decode("ascii")
    elif cte in ("8bit", "binary"):
        text = raw.decode("ascii", "surrogateescape")
    msg.set_payload(text)
    msg["Content-Transfer-Encoding"] = cte
    _end_content(msg, disposition, filename, cid, params)


raw_data_manager.add_set_handler("str", set_text_content)
raw_data_manager.add_set_handler("Message", set_message_content)
for _k in ("bytes", "bytearray", "memoryview"):
    raw_data_manager.add_set_handler(_k, set_bytes_content)


# ---- the message of the policies

class MIMEPart(Message):
    def __init__(self, policy: Any = None):
        super().__init__(default if policy is None else policy)

    def as_string(self, unixfrom: Any = False, maxheaderlen: Any = None, policy: Any = None) -> str:
        p: Any = self.policy if policy is None else policy
        if maxheaderlen is None:
            maxheaderlen = p.max_line_length
        return super().as_string(unixfrom, maxheaderlen, policy)

    def __str__(self) -> str:
        return self.as_string(policy=self.policy.clone(utf8=True))

    def is_attachment(self) -> bool:
        d: Any = self.get("content-disposition")
        if d is None:
            return False
        return d.content_disposition == "attachment"

    def _bodies(self, wanted: list, out: list) -> None:
        if self.is_attachment():
            return
        main, sub = self.get_content_type().split("/")
        if main == "text":
            if sub in wanted:
                out.append((wanted.index(sub), self))
            return
        if main != "multipart" or not self.is_multipart():
            return
        if sub != "related":
            for part in self.iter_parts():
                part._bodies(wanted, out)
            return
        if "related" in wanted:
            out.append((wanted.index("related"), self))
        root: Any = self._root()
        if root is not None:
            root._bodies(wanted, out)

    def _root(self) -> Any:
        """The part of a multipart/related that the others belong to."""
        start: Any = self.get_param("start")
        parts: Any = self.get_payload()
        if start:
            for part in parts:
                if part["content-id"] == start:
                    return part
        return parts[0] if parts else None

    def get_body(self, preferencelist: Any = ("related", "html", "plain")) -> Any:
        wanted = list(preferencelist)
        found: list = []
        self._bodies(wanted, found)
        best: Any = None
        rank = len(wanted)
        for r, part in found:
            if r < rank:
                rank = r
                best = part
        return best

    def iter_attachments(self) -> Any:
        main, sub = self.get_content_type().split("/")
        if main != "multipart" or sub == "alternative" or not self.is_multipart():
            return
        if sub == "related":
            root: Any = self._root()
            for part in list(self._payload):
                if part is not root:
                    yield part
            return
        seen: list = []
        for part in list(self._payload):
            kind: str = part.get_content_type()
            if (kind in ("text/plain", "text/html", "multipart/related", "multipart/alternative")
                    and not part.is_attachment() and kind not in seen):
                seen.append(kind)
                continue
            yield part

    def iter_parts(self) -> Any:
        if self.is_multipart():
            for part in self.get_payload():
                yield part

    def get_content(self, *args: Any, content_manager: Any = None, **kw: Any) -> Any:
        m: Any = self.policy.content_manager if content_manager is None else content_manager
        return m.get_content(self, *args, **kw)

    def set_content(self, *args: Any, content_manager: Any = None, **kw: Any) -> None:
        m: Any = self.policy.content_manager if content_manager is None else content_manager
        m.set_content(self, *args, **kw)

    def _make_multipart(self, subtype: str, never: Any, boundary: Any) -> None:
        if self.get_content_maintype() == "multipart":
            now: str = self.get_content_subtype()
            if now in never or now == subtype:
                raise ValueError("Cannot convert %s to %s" % (now, subtype))
        stay: list = []
        move: list = []
        for h in self._headers:
            if h[0].lower().startswith("content-"):
                move.append(h)
            else:
                stay.append(h)
        if move:
            part: Any = type(self)(policy=self.policy)
            part._headers = move
            part._payload = self._payload
            self._payload = [part]
        else:
            self._payload = []
        self._headers = stay
        self["Content-Type"] = "multipart/" + subtype
        if boundary is not None:
            self.set_param("boundary", boundary)

    def make_related(self, boundary: Any = None) -> None:
        self._make_multipart("related", ("alternative", "mixed"), boundary)

    def make_alternative(self, boundary: Any = None) -> None:
        self._make_multipart("alternative", ("mixed",), boundary)

    def make_mixed(self, boundary: Any = None) -> None:
        self._make_multipart("mixed", (), boundary)

    def _add_multipart(self, subtype: str, disposition: Any, args: Any, kw: Any) -> None:
        if self.get_content_type() != "multipart/" + subtype:
            if subtype == "related":
                self.make_related()
            elif subtype == "alternative":
                self.make_alternative()
            else:
                self.make_mixed()
        part: Any = type(self)(policy=self.policy)
        part.set_content(*args, **kw)
        if disposition and "content-disposition" not in part:
            part["Content-Disposition"] = disposition
        self.attach(part)

    def add_related(self, *args: Any, **kw: Any) -> None:
        self._add_multipart("related", "inline", args, kw)

    def add_alternative(self, *args: Any, **kw: Any) -> None:
        self._add_multipart("alternative", None, args, kw)

    def add_attachment(self, *args: Any, **kw: Any) -> None:
        self._add_multipart("mixed", "attachment", args, kw)

    def clear(self) -> None:
        self._headers = []
        self._payload = None

    def clear_content(self) -> None:
        self._headers = [h for h in self._headers if not h[0].lower().startswith("content-")]
        self._payload = None


class EmailMessage(MIMEPart):
    def set_content(self, *args: Any, **kw: Any) -> None:
        super().set_content(*args, **kw)
        if "MIME-Version" not in self:
            self["MIME-Version"] = "1.0"


default: Any = EmailPolicy(message_factory=EmailMessage, content_manager=raw_data_manager)
default._given.clear()
EmailPolicy._defaults["message_factory"] = EmailMessage
EmailPolicy._defaults["content_manager"] = raw_data_manager
strict: Any = default.clone(raise_on_defect=True)
SMTP: Any = default.clone(linesep="\r\n")
HTTP: Any = default.clone(linesep="\r\n", max_line_length=None)
SMTPUTF8: Any = SMTP.clone(utf8=True)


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
