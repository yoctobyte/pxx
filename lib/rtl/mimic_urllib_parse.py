# SPDX-License-Identifier: 0BSD
"""Taking URLs apart, putting them together, and quoting (RFC 3986)."""
from typing import Any

uses_relative = ["", "ftp", "http", "gopher", "nntp", "imap", "wais", "file", "https", "shttp", "mms",
                 "prospero", "rtsp", "rtsps", "rtspu", "sftp", "svn", "svn+ssh", "ws", "wss"]
uses_netloc = ["", "ftp", "http", "gopher", "nntp", "telnet", "imap", "wais", "file", "mms", "https",
               "shttp", "snews", "prospero", "rtsp", "rtsps", "rtspu", "rsync", "svn", "svn+ssh", "sftp",
               "nfs", "git", "git+ssh", "ws", "wss", "itms-services"]
uses_params = ["", "ftp", "hdl", "prospero", "http", "imap", "https", "shttp", "rtsp", "rtsps", "rtspu",
               "sip", "sips", "mms", "sftp", "tel"]

scheme_chars = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789+-."
_LETTERS = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ"
_SAFE = _LETTERS + "0123456789_.-~"
_HEX = "0123456789ABCDEFabcdef"
_UNWANTED = "\t\r\n"
_BLANKS = "".join([chr(i) for i in range(33)])


def _text(x: Any) -> str:
    """The text of an argument; bytes must be ASCII."""
    if x is None:
        return ""
    if isinstance(x, (bytes, bytearray)):
        return x.decode("ascii")
    return x


def _mixed(args: Any) -> bool:
    """Are the arguments bytes? An empty one or None goes with either kind."""
    raw = False
    text = False
    for a in args:
        if a is None or len(a) == 0:
            if isinstance(a, (bytes, bytearray)):
                raw = True
            continue
        if isinstance(a, (bytes, bytearray)):
            raw = True
        else:
            text = True
    if raw and text:
        raise TypeError("Cannot mix str and non-str arguments")
    return raw


class _Result:
    """The fields of a URL, as a tuple and by name."""

    _names = ()

    def _set(self, fields: Any, raw: bool):
        self._raw = raw
        self._f = [f.encode("ascii") if raw else f for f in fields]

    def __getitem__(self, i: Any) -> Any:
        return tuple(self._f)[i]

    def __len__(self):
        return len(self._f)

    def __iter__(self) -> Any:
        return iter(self._f)

    def __contains__(self, x: Any):
        return x in self._f

    def __hash__(self):
        return hash(tuple(self._f))

    def __eq__(self, other: Any):
        if isinstance(other, _Result):
            return self._f == other._f
        return tuple(self._f) == other

    def __repr__(self):
        return "%s(%s)" % (type(self).__name__,
                           ", ".join(["%s=%r" % (self._names[i], self._f[i]) for i in range(len(self._f))]))

    @property
    def _fields(self):
        return self._names

    def _asdict(self):
        return {self._names[i]: self._f[i] for i in range(len(self._f))}

    def _with(self, changes: Any) -> Any:
        out = list(self._f)
        for k in changes:
            if k not in self._names:
                raise TypeError("Got unexpected field names: %r" % ([k],))
            out[self._names.index(k)] = changes[k]
        return out


class _WithHost(_Result):
    @property
    def scheme(self) -> Any:
        return self._f[0]

    @property
    def netloc(self) -> Any:
        return self._f[1]

    @property
    def path(self) -> Any:
        return self._f[2]

    def _userinfo(self) -> Any:
        info, at, host = _text(self._f[1]).rpartition("@")
        if not at:
            return None, None
        user, colon, password = info.partition(":")
        return user, password if colon else None

    def _hostinfo(self) -> Any:
        host = _text(self._f[1]).rpartition("@")[2]
        before, bracket, inside = host.partition("[")
        if bracket:
            name, bracket, rest = inside.partition("]")
            port = rest.partition(":")[2]
        else:
            name, colon, port = host.partition(":")
        return name, port if port else None

    def _give(self, x: Any) -> Any:
        return x.encode("ascii") if self._raw and x is not None else x

    @property
    def username(self) -> Any:
        return self._give(self._userinfo()[0])

    @property
    def password(self) -> Any:
        return self._give(self._userinfo()[1])

    @property
    def hostname(self) -> Any:
        name = self._hostinfo()[0]
        if not name:
            return None
        name, percent, zone = name.partition("%")
        return self._give(name.lower() + percent + zone)

    @property
    def port(self) -> Any:
        text = self._hostinfo()[1]
        if text is None:
            return None
        if not (text.isascii() and text.isdigit()):
            raise ValueError("Port could not be cast to integer value as %r" % (text,))
        n = int(text)
        if n > 65535:
            raise ValueError("Port out of range 0-65535")
        return n


class SplitResult(_WithHost):
    _names = ("scheme", "netloc", "path", "query", "fragment")

    def __init__(self, scheme: Any, netloc: Any, path: Any, query: Any, fragment: Any):
        raw = isinstance(scheme, bytes)
        self._set([_text(scheme), _text(netloc), _text(path), _text(query), _text(fragment)], raw)

    @property
    def query(self) -> Any:
        return self._f[3]

    @property
    def fragment(self) -> Any:
        return self._f[4]

    def geturl(self) -> Any:
        return urlunsplit(self)

    def _replace(self, **changes) -> Any:
        f = self._with(changes)
        return SplitResult(f[0], f[1], f[2], f[3], f[4])


class ParseResult(_WithHost):
    _names = ("scheme", "netloc", "path", "params", "query", "fragment")

    def __init__(self, scheme: Any, netloc: Any, path: Any, params: Any, query: Any, fragment: Any):
        raw = isinstance(scheme, bytes)
        self._set([_text(scheme), _text(netloc), _text(path), _text(params), _text(query), _text(fragment)], raw)

    @property
    def params(self) -> Any:
        return self._f[3]

    @property
    def query(self) -> Any:
        return self._f[4]

    @property
    def fragment(self) -> Any:
        return self._f[5]

    def geturl(self) -> Any:
        return urlunparse(self)

    def _replace(self, **changes) -> Any:
        f = self._with(changes)
        return ParseResult(f[0], f[1], f[2], f[3], f[4], f[5])


class DefragResult(_Result):
    _names = ("url", "fragment")

    def __init__(self, url: Any, fragment: Any):
        raw = isinstance(url, bytes)
        self._set([_text(url), _text(fragment)], raw)

    @property
    def url(self) -> Any:
        return self._f[0]

    @property
    def fragment(self) -> Any:
        return self._f[1]

    def geturl(self) -> Any:
        if self._f[1]:
            return self._f[0] + (b"#" if self._raw else "#") + self._f[1]
        return self._f[0]


class SplitResultBytes(SplitResult):
    pass


class ParseResultBytes(ParseResult):
    pass


class DefragResultBytes(DefragResult):
    pass


# (the module ipaddress would do, and is ten times this one)
def _is_ip4(s: str) -> bool:
    parts = s.split(".")
    if len(parts) != 4:
        return False
    for p in parts:
        if not (p.isascii() and p.isdigit()) or len(p) > 3 or int(p) > 255 or (p[0] == "0" and p != "0"):
            return False
    return True


def _is_ip6(s: str) -> bool:
    addr, mark, zone = s.partition("%")
    if mark and (not zone or "%" in zone):
        return False
    parts = addr.split(":")
    if "." in parts[-1]:
        if not _is_ip4(parts[-1]):
            return False
        parts = parts[:-1] + ["0", "0"]
    n = len(parts)
    if n < 3 or n > 9:
        return False
    gaps = 0
    for i in range(1, n - 1):
        if not parts[i]:
            gaps += 1
    if gaps > 1:
        return False
    if not parts[0]:
        if parts[1]:
            return False
        parts = parts[1:]
    if not parts[-1]:
        if parts[-2]:
            return False
        parts = parts[:-1]
    full = 0
    for p in parts:
        if p:
            full += 1
            if len(p) > 4 or not all([c in _HEX for c in p]):
                return False
    return full == 8 and not gaps or gaps == 1 and full <= 7


def _check_host(netloc: str):
    if ("[" in netloc) != ("]" in netloc):
        raise ValueError("Invalid IPv6 URL")
    if "[" in netloc:
        host = netloc.rpartition("@")[2]
        before, bracket, rest = host.partition("[")
        inside, bracket, after = rest.partition("]")
        if before or (after and after[:1] != ":"):
            raise ValueError("Invalid IPv6 URL")
        if inside[:1] in ("v", "V"):
            head, dot, tail = inside[1:].partition(".")
            if not head or not dot or not tail or not all([c in _HEX for c in head]):
                raise ValueError("IPvFuture address is invalid")
        else:
            if _is_ip4(inside):
                raise ValueError("An IPv4 address cannot be in brackets")
            if not _is_ip6(inside):
                raise ValueError("%r does not appear to be an IPv4 or IPv6 address" % inside)


def _split(url: str, scheme: str, allow_fragments) -> Any:
    url = url.lstrip(_BLANKS)
    scheme = scheme.strip(_BLANKS)
    for c in _UNWANTED:
        if c in url:
            url = url.replace(c, "")
        if c in scheme:
            scheme = scheme.replace(c, "")
    netloc = ""
    query = ""
    fragment = ""
    i = url.find(":")
    if i > 0 and url[0] in _LETTERS and all([c in scheme_chars for c in url[:i]]):
        scheme = url[:i].lower()
        url = url[i + 1:]
    if url[:2] == "//":
        end = len(url)
        for c in "/?#":
            k = url.find(c, 2)
            if 0 <= k < end:
                end = k
        netloc = url[2:end]
        url = url[end:]
        _check_host(netloc)
    if allow_fragments:
        url, mark, fragment = url.partition("#")
    url, mark, query = url.partition("?")
    return scheme, netloc, url, query, fragment


def _cut_params(scheme: str, path: str) -> Any:
    """The parameters of the last segment, for a scheme that has them."""
    if scheme not in uses_params or ";" not in path:
        return path, ""
    i = path.find(";", path.rfind("/") if "/" in path else 0)
    if i < 0:
        return path, ""
    return path[:i], path[i + 1:]


def urlsplit(url: Any, scheme: Any = "", allow_fragments=True) -> SplitResult:
    raw = _mixed([url, scheme])
    a, b, c, d, e = _split(_text(url), _text(scheme), allow_fragments)
    r = SplitResult(a, b, c, d, e)
    if raw:
        r._set([a, b, c, d, e], True)
    return r


def urlparse(url: Any, scheme: Any = "", allow_fragments=True) -> ParseResult:
    raw = _mixed([url, scheme])
    a, b, c, d, e = _split(_text(url), _text(scheme), allow_fragments)
    c, params = _cut_params(a, c)
    r = ParseResult(a, b, c, params, d, e)
    if raw:
        r._set([a, b, c, params, d, e], True)
    return r


def _unsplit(scheme: str, netloc: str, url: str, query: str, fragment: str) -> str:
    if netloc or (scheme and scheme in uses_netloc and (not url or url[:1] == "/")):
        if url and url[:1] != "/":
            url = "/" + url
        url = "//" + netloc + url
    elif url[:2] == "//":
        url = "//" + url
    if scheme:
        url = scheme + ":" + url
    if query:
        url = url + "?" + query
    if fragment:
        url = url + "#" + fragment
    return url


def urlunsplit(components: Any) -> Any:
    parts = list(components)
    raw = _mixed(parts)
    a, b, c, d, e = [_text(p) for p in parts]
    url = _unsplit(a, b, c, d, e)
    return url.encode("ascii") if raw else url


def urlunparse(components: Any) -> Any:
    parts = list(components)
    raw = _mixed(parts)
    a, b, c, params, d, e = [_text(p) for p in parts]
    if params:
        c = c + ";" + params
    url = _unsplit(a, b, c, d, e)
    return url.encode("ascii") if raw else url


def _no_dots(path: str) -> str:
    """RFC 3986, 5.2.4: the path without its `.` and `..` segments."""
    out = []
    segments = path.split("/")
    for s in segments:
        if s == "..":
            if len(out) > 1 or (out and out[0]):
                out.pop()
        elif s != ".":
            out.append(s)
    if segments[-1] in (".", ".."):
        out.append("")
    return "/".join(out) or "/"


def urljoin(base: Any, url: Any, allow_fragments=True) -> Any:
    if not base:
        return url
    if not url:
        return base
    raw = _mixed([base, url])
    r = _join(_text(base), _text(url), allow_fragments)
    return r.encode("ascii") if raw else r


def _join(base: str, url: str, allow_fragments) -> str:
    bscheme, bnetloc, bpath, bquery, bfragment = _split(base, "", allow_fragments)
    bpath, bparams = _cut_params(bscheme, bpath)
    scheme, netloc, path, query, fragment = _split(url, bscheme, allow_fragments)
    path, params = _cut_params(scheme, path)
    if scheme != bscheme or scheme not in uses_relative:
        return url
    if scheme in uses_netloc:
        if netloc:
            return urlunparse((scheme, netloc, path, params, query, fragment))
        netloc = bnetloc
    if not path and not params:
        return urlunparse((scheme, netloc, bpath, bparams, query or bquery, fragment))
    if path[:1] == "/":
        full = path
    else:
        full = bpath[:bpath.rfind("/") + 1] + path
        if bnetloc and full[:1] != "/":
            full = "/" + full
    if path[:1] != "/":
        parts = full.split("/")
        last = len(parts) - 1
        full = "/".join([parts[i] for i in range(last + 1) if i == 0 or i == last or parts[i]])
    lead = full[:1] == "/"
    done = _no_dots(full if lead else "/" + full)
    if not lead:
        done = done[1:] or "/"
    return urlunparse((scheme, netloc, done, params, query, fragment))


def urldefrag(url: Any) -> DefragResult:
    raw = _mixed([url])
    text = _text(url)
    frag = ""
    if "#" in text:
        a, b, c, d, frag = _split(text, "", True)
        c, params = _cut_params(a, c)
        text = urlunparse((a, b, c, params, d, ""))
    r = DefragResult(text, frag)
    if raw:
        r._set([text, frag], True)
    return r


def unwrap(url: Any) -> str:
    url = str(url).strip()
    if url[:1] == "<" and url[-1:] == ">":
        url = url[1:-1].strip()
    if url[:4] == "URL:":
        url = url[4:].strip()
    return url


_quoted = {}        # safe -> what each byte becomes


def quote_from_bytes(bs: Any, safe: Any = "/") -> str:
    if not isinstance(bs, (bytes, bytearray)):
        raise TypeError("quote_from_bytes() expected bytes")
    if not isinstance(safe, str):
        safe = "".join([chr(c) for c in safe if c < 128])
    table = _quoted.get(safe)
    if table is None:
        keep = _SAFE + "".join([c for c in safe if ord(c) < 128])
        table = [chr(b) if b < 128 and chr(b) in keep else "%%%02X" % b for b in range(256)]
        _quoted[safe] = table
    return "".join([table[b] for b in bs])


def quote(string: Any, safe: Any = "/", encoding: Any = None, errors: Any = None) -> str:
    if isinstance(string, str):
        if not string:
            return string
        return quote_from_bytes(string.encode(encoding or "utf-8", errors or "strict"), safe)
    if encoding is not None:
        raise TypeError("quote() doesn't support 'encoding' for bytes")
    if errors is not None:
        raise TypeError("quote() doesn't support 'errors' for bytes")
    return quote_from_bytes(string, safe)


def quote_plus(string: Any, safe: Any = "", encoding: Any = None, errors: Any = None) -> str:
    s = quote(string, (safe if isinstance(safe, str) else safe.decode("ascii")) + " ", encoding, errors)
    return s.replace(" ", "+")


def unquote_to_bytes(string: Any) -> bytes:
    data = string.encode("utf-8") if isinstance(string, str) else bytes(string)
    if b"%" not in data:
        return data
    out = bytearray()
    i = 0
    n = len(data)
    while i < n:
        c = data[i]
        if c == 37 and i + 2 < n and chr(data[i + 1]) in _HEX and chr(data[i + 2]) in _HEX:
            out.append(int(data[i + 1:i + 3], 16))
            i += 3
        else:
            out.append(c)
            i += 1
    return bytes(out)


def unquote(string: Any, encoding: Any = "utf-8", errors: Any = "replace") -> str:
    encoding = encoding or "utf-8"
    errors = errors or "replace"
    if isinstance(string, (bytes, bytearray)):
        return unquote_to_bytes(string).decode(encoding, errors)
    if "%" not in string:
        return string
    # only the escapes are in `encoding`; the text around them is text already
    out = []
    i = 0
    n = len(string)
    while i < n:
        k = string.find("%", i)
        if k < 0:
            out.append(string[i:])
            break
        out.append(string[i:k])
        raw = bytearray()
        while k + 2 < n and string[k] == "%" and string[k + 1] in _HEX and string[k + 2] in _HEX:
            raw.append(int(string[k + 1:k + 3], 16))
            k += 3
        if raw:
            out.append(bytes(raw).decode(encoding, errors))
            i = k
        else:
            out.append("%")
            i = k + 1
    return "".join(out)


def unquote_plus(string: Any, encoding: Any = "utf-8", errors: Any = "replace") -> str:
    return unquote(string.replace("+", " "), encoding, errors)


def parse_qsl(qs: Any, keep_blank_values=False, strict_parsing=False, encoding: Any = "utf-8",
              errors: Any = "replace", max_num_fields: Any = None, separator: Any = "&") -> Any:
    if not separator or not isinstance(separator, (str, bytes)):
        raise ValueError("Separator must be of type string or bytes.")
    out = []
    if not qs:
        return out
    raw = isinstance(qs, (bytes, bytearray))
    text = qs.decode("latin-1") if raw else qs
    sep = separator.decode("ascii") if isinstance(separator, bytes) else separator
    if max_num_fields is not None and max_num_fields < 1 + text.count(sep):
        raise ValueError("Max number of fields exceeded")
    for pair in text.split(sep):
        if not pair and not strict_parsing:
            continue
        name, has, value = pair.partition("=")
        if not has and strict_parsing:
            raise ValueError("bad query field: %r" % (pair,))
        if value or keep_blank_values:
            if raw:
                out.append((unquote_to_bytes(name.replace("+", " ").encode("latin-1")),
                            unquote_to_bytes(value.replace("+", " ").encode("latin-1"))))
            else:
                out.append((unquote_plus(name, encoding, errors), unquote_plus(value, encoding, errors)))
    return out


def parse_qs(qs: Any, keep_blank_values=False, strict_parsing=False, encoding: Any = "utf-8",
             errors: Any = "replace", max_num_fields: Any = None, separator: Any = "&") -> Any:
    out = {}
    for name, value in parse_qsl(qs, keep_blank_values, strict_parsing, encoding, errors, max_num_fields,
                                 separator):
        if name in out:
            out[name].append(value)
        else:
            out[name] = [value]
    return out


def urlencode(query: Any, doseq=False, safe: Any = "", encoding: Any = None, errors: Any = None,
              quote_via: Any = quote_plus) -> str:
    if hasattr(query, "items"):
        pairs = list(query.items())
    else:
        if isinstance(query, (str, bytes, int, float)):
            raise TypeError("not a valid non-string sequence or mapping object")
        pairs = list(query)
        if pairs and not isinstance(pairs[0], (tuple, list)):
            raise TypeError("not a valid non-string sequence or mapping object")

    def q(x: Any) -> str:
        if isinstance(x, bytes):
            return quote_via(x, safe)
        return quote_via(x if isinstance(x, str) else str(x), safe, encoding, errors)

    out = []
    for pair in pairs:
        k = q(pair[0])
        v: Any = pair[1]
        if doseq and not isinstance(v, (str, bytes, int, float)) and v is not None and hasattr(v, "__iter__"):
            for x in v:
                out.append(k + "=" + q(x))
        else:
            out.append(k + "=" + q(v))
    return "&".join(out)
