# SPDX-License-Identifier: 0BSD
# Python's http.cookiejar: cookies as browsers handle them (the Netscape rules,
# and RFC 2965's Set-Cookie2 for a policy that asks for it), and the two file
# formats MozillaCookieJar and LWPCookieJar.
import calendar
import os
import re
import time
from typing import Any
from urllib.parse import quote, urlparse, urlsplit

try:
    import threading
except ImportError:
    threading = None    # a program without threads

__all__ = ["Cookie", "CookieJar", "CookiePolicy", "DefaultCookiePolicy", "FileCookieJar", "LWPCookieJar",
           "LoadError", "MozillaCookieJar"]

debug: Any = False
logger: Any = None
DEFAULT_HTTP_PORT = "80"
MISSING_FILENAME_TEXT = "a filename was not supplied (nor was the CookieJar instance initialised with one)"
EPOCH_YEAR = 1970
DAYS = ["Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"]
MONTHS = ["Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"]
MONTHS_LOWER = [m.lower() for m in MONTHS]


class _NoLock:
    def __enter__(self) -> Any:
        return self

    def __exit__(self, *exc: Any) -> None:
        pass


def _new_lock() -> Any:
    return _NoLock() if threading is None else threading.RLock()


def time2isoz(t: Any = None) -> str:
    g: Any = time.gmtime(time.time() if t is None else t)
    return "%04d-%02d-%02d %02d:%02d:%02dZ" % (g[0], g[1], g[2], g[3], g[4], g[5])


def time2netscape(t: Any = None) -> str:
    g: Any = time.gmtime(time.time() if t is None else t)
    return "%s, %02d-%s-%04d %02d:%02d:%02d GMT" % (DAYS[g[6]], g[2], MONTHS[g[1] - 1], g[0], g[3], g[4], g[5])


def _offset(tz: Any) -> Any:
    """Seconds east of Greenwich, None for a zone that is not known."""
    if tz is None or tz.upper() in ("GMT", "UTC", "UT", "Z", ""):
        return 0
    m = re.search(r"^([-+])?(\d\d?):?(\d\d)?$", tz)
    if not m:
        return None
    off = 3600 * int(m.group(2))
    if m.group(3):
        off += 60 * int(m.group(3))
    return -off if m.group(1) == "-" else off


def _seconds(day: Any, mon: Any, yr: Any, hr: Any, minute: Any, sec: Any, tz: Any) -> Any:
    year = int(yr)
    if year > 9999:
        return None
    month = 0
    if mon.lower() in MONTHS_LOWER:
        month = MONTHS_LOWER.index(mon.lower()) + 1
    elif mon.isdigit() and 1 <= int(mon) <= 12:
        month = int(mon)
    else:
        return None
    if year < 1000:
        # two digits: the year nearest to now
        now: int = time.localtime()[0]
        m = now % 100
        tmp = year
        year = year + now - m
        m = m - tmp
        if abs(m) > 50:
            if m > 0:
                year += 100
            else:
                year -= 100
    d, h, mi, s = int(day), int(hr or 0), int(minute or 0), int(sec or 0)
    if year < EPOCH_YEAR or not (1 <= d <= 31 and h <= 24 and mi <= 59 and s <= 61):
        return None
    off = _offset(tz)
    if off is None:
        return None
    return calendar.timegm((year, month, d, h, mi, s)) - off


def http2time(text: str) -> Any:
    """Seconds since 1970 of an HTTP date in any of the forms servers send, or None."""
    m = re.match(r"^[SMTWF][a-z][a-z], (\d\d) ([JFMASOND][a-z][a-z]) (\d\d\d\d) (\d\d):(\d\d):(\d\d) GMT$", text)
    if m:
        g = m.groups()
        t = _seconds(g[0], g[1], g[2], g[3], g[4], g[5], "GMT")
        return None if t is None else float(t)
    text = re.sub(r"^(?:Sun|Mon|Tue|Wed|Thu|Fri|Sat)[a-z]*,?\s*", "", text.lstrip(), count=1, flags=re.I)
    m = re.match(r"^(\d\d?)(?:\s+|[-\/])(\w+)(?:\s+|[-\/])(\d+)"
                 r"(?:(?:\s+|:)(\d\d?):(\d\d)(?::(\d\d))?)?\s*"
                 r"(?:([-+]?\d{2,4}|(?![APap][Mm]\b)[A-Za-z]+)\s*)?(?:\(\w+\)\s*)?$", text)
    if not m:
        return None
    g = m.groups()
    return _seconds(g[0], g[1], g[2], g[3], g[4], g[5], g[6])


def iso2time(text: str) -> Any:
    m = re.match(r"^(\d{4})[-\/]?(\d\d?)[-\/]?(\d\d?)"
                 r"(?:(?:\s+|[-:Tt])(\d\d?):?(\d\d)(?::?(\d\d(?:\.\d*)?))?)?\s*"
                 r"([-+]?\d\d?:?(:?\d\d)?|Z|z)?\s*$", text.lstrip())
    if not m:
        return None
    g = m.groups()
    sec: Any = g[5]
    if sec is not None:
        sec = str(int(float(sec)))
    return _seconds(g[2], g[1], g[0], g[3], g[4], sec, g[6])


def split_header_words(header_values: Any) -> list:
    if isinstance(header_values, str):
        raise AssertionError
    result: list = []
    for text in header_values:
        orig = text
        pairs: list = []
        while text:
            m = re.search(r"^\s*([^=\s;,]+)", text)
            if m:
                text = text[m.end():]
                name = m.group(1)
                value: Any = None
                q = re.search(r"^\s*=\s*\"([^\"\\]*(?:\\.[^\"\\]*)*)\"", text)
                if q:
                    text = text[q.end():]
                    value = re.sub(r"\\(.)", r"\1", q.group(1))
                else:
                    v = re.search(r"^\s*=\s*([^\s;,]*)", text)
                    if v:
                        text = text[v.end():]
                        value = v.group(1).rstrip()
                pairs.append((name, value))
            elif text.lstrip().startswith(","):
                text = text.lstrip()[1:]
                if pairs:
                    result.append(pairs)
                pairs = []
            else:
                rest = re.sub(r"^[=\s;]*", "", text)
                if len(rest) == len(text):
                    raise AssertionError("split_header_words bug: '%s', '%s', %s" % (orig, text, pairs))
                text = rest
        if pairs:
            result.append(pairs)
    return result


def join_header_words(lists: Any) -> str:
    headers: list = []
    for pairs in lists:
        attr: list = []
        for k, v in pairs:
            if v is not None:
                if not re.search(r"^\w+$", v):
                    v = '"%s"' % re.sub(r"([\"\\])", r"\\\1", v)
                k = "%s=%s" % (k, v)
            attr.append(k)
        if attr:
            headers.append("; ".join(attr))
    return ", ".join(headers)


def strip_quotes(text: str) -> str:
    if text.startswith('"'):
        text = text[1:]
    if text.endswith('"'):
        text = text[:-1]
    return text


def parse_ns_headers(ns_headers: Any) -> list:
    """The cookies of Set-Cookie headers, each a list of (name, value)."""
    known = ("expires", "domain", "path", "secure", "version", "port", "max-age")
    result: list = []
    for ns_header in ns_headers:
        pairs: list = []
        version_set = False
        ii = 0
        for param in ns_header.split(";"):
            param = param.strip()
            key, sep, val = param.partition("=")
            key = key.strip()
            value: Any = val.strip() if sep else None
            if not key:
                if ii == 0:
                    break
                ii += 1
                continue
            if ii != 0:
                lc = key.lower()
                if lc in known:
                    key = lc
                if key == "version":
                    if value is not None:
                        value = strip_quotes(value)
                    version_set = True
                elif key == "expires":
                    if value is not None:
                        value = http2time(strip_quotes(value))
            pairs.append((key, value))
            ii += 1
        if pairs:
            if not version_set:
                pairs.append(("version", "0"))
            result.append(pairs)
    return result


def _is_ip(text: str) -> bool:
    return re.search(r"\.\d+$", text) is not None


def is_HDN(text: str) -> bool:
    return not _is_ip(text) and text != "" and text[0] != "." and text[-1] != "."


def domain_match(A: str, B: str) -> bool:
    A = A.lower()
    B = B.lower()
    if A == B:
        return True
    if not is_HDN(A):
        return False
    i = A.rfind(B)
    return i > 0 and B.startswith(".") and is_HDN(B[1:])


def liberal_is_HDN(text: str) -> bool:
    return not _is_ip(text)


def user_domain_match(A: str, B: str) -> bool:
    A = A.lower()
    B = B.lower()
    if not (liberal_is_HDN(A) and liberal_is_HDN(B)):
        return A == B
    if B.startswith("."):
        return A.endswith(B)
    return A == B


def request_host(request: Any) -> str:
    host: str = urlparse(request.get_full_url())[1]
    if host == "":
        host = request.get_header("Host", "")
    return re.sub(r":\d+$", "", host, count=1).lower()


def eff_request_host(request: Any) -> Any:
    req_host = request_host(request)
    erhn = req_host
    if req_host.find(".") == -1 and not _is_ip(req_host):
        erhn = req_host + ".local"
    return req_host, erhn


def request_path(request: Any) -> str:
    path = escape_path(urlsplit(request.get_full_url()).path)
    return path if path.startswith("/") else "/" + path


def request_port(request: Any) -> Any:
    host: str = request.host
    i = host.find(":")
    if i >= 0:
        port = host[i + 1:]
        try:
            int(port)
        except ValueError:
            return None
        return port
    return DEFAULT_HTTP_PORT


def escape_path(path: str) -> str:
    path = quote(path, "%/;:@&=+$,!~*'()")
    return re.sub(r"%([0-9a-fA-F][0-9a-fA-F])", lambda m: "%" + m.group(1).upper(), path)


def reach(h: str) -> str:
    i = h.find(".")
    if i >= 0:
        b = h[i + 1:]
        if is_HDN(h) and (b.find(".") >= 0 or b == "local"):
            return "." + b
    return h


def is_third_party(request: Any) -> bool:
    return not domain_match(request_host(request), reach(request.origin_req_host))


class Cookie:
    def __init__(self, version: Any, name: Any, value: Any, port: Any, port_specified: Any, domain: str,
                 domain_specified: Any, domain_initial_dot: Any, path: Any, path_specified: Any, secure: Any,
                 expires: Any, discard: Any, comment: Any, comment_url: Any, rest: Any, rfc2109: Any = False):
        if port is None and port_specified:
            raise ValueError("if port is None, port_specified must be false")
        self.version: Any = None if version is None else int(version)
        self.name: Any = name
        self.value: Any = value
        self.port: Any = port
        self.port_specified: Any = port_specified
        self.domain: str = domain.lower()
        self.domain_specified: Any = domain_specified
        self.domain_initial_dot: Any = domain_initial_dot
        self.path: Any = path
        self.path_specified: Any = path_specified
        self.secure: Any = secure
        self.expires: Any = None if expires is None else int(float(expires))
        self.discard: Any = discard
        self.comment: Any = comment
        self.comment_url: Any = comment_url
        self.rfc2109: Any = rfc2109
        self._rest: dict = dict(rest)

    def has_nonstandard_attr(self, name: Any) -> bool:
        return name in self._rest

    def get_nonstandard_attr(self, name: Any, default: Any = None) -> Any:
        return self._rest.get(name, default)

    def set_nonstandard_attr(self, name: Any, value: Any) -> None:
        self._rest[name] = value

    def is_expired(self, now: Any = None) -> bool:
        if now is None:
            now = time.time()
        return self.expires is not None and self.expires <= now

    def __str__(self) -> str:
        p: str = "" if self.port is None else ":" + self.port
        pair: Any = self.name if self.value is None else "%s=%s" % (self.name, self.value)
        return "<Cookie %s for %s>" % (pair, self.domain + p + self.path)

    def __repr__(self) -> str:
        args: list = []
        for name, value in [("version", self.version), ("name", self.name), ("value", self.value),
                            ("port", self.port), ("port_specified", self.port_specified), ("domain", self.domain),
                            ("domain_specified", self.domain_specified),
                            ("domain_initial_dot", self.domain_initial_dot), ("path", self.path),
                            ("path_specified", self.path_specified), ("secure", self.secure),
                            ("expires", self.expires), ("discard", self.discard), ("comment", self.comment),
                            ("comment_url", self.comment_url)]:
            args.append("%s=%s" % (name, repr(value)))
        args.append("rest=%s" % repr(self._rest))
        args.append("rfc2109=%s" % repr(self.rfc2109))
        return "%s(%s)" % (self.__class__.__name__, ", ".join(args))


class CookiePolicy:
    """Which cookies are taken from a server and which are sent to it."""
    netscape: Any = True
    rfc2965: Any = False
    hide_cookie2: Any = False
    _now: Any = 0

    def set_ok(self, cookie: Any, request: Any) -> Any:
        raise NotImplementedError()

    def return_ok(self, cookie: Any, request: Any) -> Any:
        raise NotImplementedError()

    def domain_return_ok(self, domain: Any, request: Any) -> Any:
        return True

    def path_return_ok(self, path: Any, request: Any) -> Any:
        return True


class DefaultCookiePolicy(CookiePolicy):
    DomainStrictNoDots = 1
    DomainStrictNonDomain = 2
    DomainRFC2965Match = 4
    DomainLiberal = 0
    DomainStrict = 3

    def __init__(self, blocked_domains: Any = None, allowed_domains: Any = None, netscape: Any = True,
                 rfc2965: Any = False, rfc2109_as_netscape: Any = None, hide_cookie2: Any = False,
                 strict_domain: Any = False, strict_rfc2965_unverifiable: Any = True,
                 strict_ns_unverifiable: Any = False, strict_ns_domain: Any = 0,
                 strict_ns_set_initial_dollar: Any = False, strict_ns_set_path: Any = False,
                 secure_protocols: Any = ("https", "wss")):
        self.netscape = netscape
        self.rfc2965 = rfc2965
        self.hide_cookie2 = hide_cookie2
        self.rfc2109_as_netscape: Any = rfc2109_as_netscape
        self.strict_domain: Any = strict_domain
        self.strict_rfc2965_unverifiable: Any = strict_rfc2965_unverifiable
        self.strict_ns_unverifiable: Any = strict_ns_unverifiable
        self.strict_ns_domain: Any = strict_ns_domain
        self.strict_ns_set_initial_dollar: Any = strict_ns_set_initial_dollar
        self.strict_ns_set_path: Any = strict_ns_set_path
        self.secure_protocols: Any = secure_protocols
        self._blocked: Any = () if blocked_domains is None else tuple(blocked_domains)
        self._allowed: Any = None if allowed_domains is None else tuple(allowed_domains)

    def blocked_domains(self) -> Any:
        return self._blocked

    def set_blocked_domains(self, blocked_domains: Any) -> None:
        self._blocked = tuple(blocked_domains)

    def is_blocked(self, domain: str) -> bool:
        for blocked in self._blocked:
            if user_domain_match(domain, blocked):
                return True
        return False

    def allowed_domains(self) -> Any:
        return self._allowed

    def set_allowed_domains(self, allowed_domains: Any) -> None:
        self._allowed = None if allowed_domains is None else tuple(allowed_domains)

    def is_not_allowed(self, domain: str) -> bool:
        if self._allowed is None:
            return False
        for allowed in self._allowed:
            if user_domain_match(domain, allowed):
                return False
        return True

    def set_ok(self, cookie: Any, request: Any) -> Any:
        return (cookie.name is not None and self.set_ok_version(cookie, request) and
                self.set_ok_verifiability(cookie, request) and self.set_ok_name(cookie, request) and
                self.set_ok_path(cookie, request) and self.set_ok_domain(cookie, request) and
                self.set_ok_port(cookie, request))

    def set_ok_version(self, cookie: Any, request: Any) -> Any:
        if cookie.version is None:
            return False
        if cookie.version > 0:
            return bool(self.rfc2965)
        return bool(self.netscape)

    def set_ok_verifiability(self, cookie: Any, request: Any) -> Any:
        if request.unverifiable and is_third_party(request):
            if cookie.version > 0 and self.strict_rfc2965_unverifiable:
                return False
            if cookie.version == 0 and self.strict_ns_unverifiable:
                return False
        return True

    def set_ok_name(self, cookie: Any, request: Any) -> Any:
        return not (cookie.version == 0 and self.strict_ns_set_initial_dollar and cookie.name.startswith("$"))

    def set_ok_path(self, cookie: Any, request: Any) -> Any:
        if cookie.path_specified:
            if (cookie.version > 0 or (cookie.version == 0 and self.strict_ns_set_path)) and \
                    not self.path_return_ok(cookie.path, request):
                return False
        return True

    def set_ok_domain(self, cookie: Any, request: Any) -> Any:
        domain: str = cookie.domain
        if self.is_blocked(domain) or self.is_not_allowed(domain):
            return False
        if cookie.domain_specified:
            req_host, erhn = eff_request_host(request)
            if self.strict_domain and domain.count(".") >= 2:
                i = domain.rfind(".")
                j = domain.rfind(".", 0, i)
                if j == 0:
                    tld = domain[i + 1:]
                    sld = domain[j + 1:i]
                    if len(tld) == 2 and sld.lower() in ("co", "ac", "com", "edu", "org", "net", "gov", "mil", "int",
                                                         "aero", "biz", "cat", "coop", "info", "jobs", "mobi",
                                                         "museum", "name", "pro", "travel", "eu"):
                        return False
            undotted = domain[1:] if domain.startswith(".") else domain
            if undotted.find(".") < 0 and not erhn.endswith(".local"):
                return False
            if cookie.version == 0:
                if not (erhn.endswith(domain) or ("." + erhn).endswith(domain)) or \
                        not (erhn == undotted or erhn.endswith("." + undotted)):
                    return False
            if cookie.version > 0 or (self.strict_ns_domain & self.DomainRFC2965Match):
                if not domain_match(erhn, domain):
                    return False
            if cookie.version > 0 or (self.strict_ns_domain & self.DomainStrictNoDots):
                prefix = req_host[:-len(domain)]
                if prefix.find(".") >= 0 and not _is_ip(req_host):
                    return False
        return True

    def _port_ok(self, cookie: Any, request: Any) -> bool:
        req_port: Any = request_port(request)
        if req_port is None:
            req_port = "80"
        return req_port in cookie.port.split(",")

    def set_ok_port(self, cookie: Any, request: Any) -> Any:
        if cookie.port_specified:
            for p in cookie.port.split(","):
                if not p.isdigit():
                    return False
            return self._port_ok(cookie, request)
        return True

    def return_ok(self, cookie: Any, request: Any) -> Any:
        return (self.return_ok_version(cookie, request) and self.return_ok_verifiability(cookie, request) and
                self.return_ok_secure(cookie, request) and self.return_ok_expires(cookie, request) and
                self.return_ok_port(cookie, request) and self.return_ok_domain(cookie, request))

    def return_ok_version(self, cookie: Any, request: Any) -> Any:
        return bool(self.rfc2965) if cookie.version > 0 else bool(self.netscape)

    def return_ok_verifiability(self, cookie: Any, request: Any) -> Any:
        return self.set_ok_verifiability(cookie, request)

    def return_ok_secure(self, cookie: Any, request: Any) -> Any:
        return not (cookie.secure and request.type not in self.secure_protocols)

    def return_ok_expires(self, cookie: Any, request: Any) -> Any:
        return not cookie.is_expired(self._now)

    def return_ok_port(self, cookie: Any, request: Any) -> Any:
        return self._port_ok(cookie, request) if cookie.port else True

    def return_ok_domain(self, cookie: Any, request: Any) -> Any:
        req_host, erhn = eff_request_host(request)
        domain: str = cookie.domain
        dotted = domain if domain.startswith(".") else "." + domain
        if cookie.version == 0 and (self.strict_ns_domain & self.DomainStrictNonDomain) and \
                not cookie.domain_specified and domain != erhn:
            return False
        if cookie.version > 0 and not domain_match(erhn, domain):
            return False
        if cookie.version == 0 and not ("." + erhn).endswith(dotted):
            return False
        return True

    def domain_return_ok(self, domain: Any, request: Any) -> Any:
        req_host, erhn = eff_request_host(request)
        if not req_host.startswith("."):
            req_host = "." + req_host
        if not erhn.startswith("."):
            erhn = "." + erhn
        dotted: str = domain if domain == "" or domain.startswith(".") else "." + domain
        if not (req_host.endswith(dotted) or erhn.endswith(dotted)):
            return False
        return not (self.is_blocked(domain) or self.is_not_allowed(domain))

    def path_return_ok(self, path: Any, request: Any) -> Any:
        req_path = request_path(request)
        if req_path == path:
            return True
        return req_path.startswith(path) and (path.endswith("/") or req_path[len(path):len(path) + 1] == "/")


class CookieJar:
    def __init__(self, policy: Any = None):
        if policy is None:
            policy = DefaultCookiePolicy()
        self._policy: Any = policy
        self._cookies_lock: Any = _new_lock()
        self._cookies: dict = {}
        self._now: Any = int(time.time())

    def set_policy(self, policy: Any) -> None:
        self._policy = policy

    def _cookies_for_request(self, request: Any) -> list:
        cookies: list = []
        for domain, paths in self._cookies.items():
            if self._policy.domain_return_ok(domain, request):
                for path, named in paths.items():
                    if self._policy.path_return_ok(path, request):
                        for cookie in named.values():
                            if self._policy.return_ok(cookie, request):
                                cookies.append(cookie)
        return cookies

    def _cookie_attrs(self, cookies: Any) -> list:
        """The `name=value` parts of a Cookie header, longest path first."""
        cookies.sort(key=lambda a: len(a.path), reverse=True)
        version_set = False
        attrs: list = []
        for cookie in cookies:
            version: int = cookie.version
            if not version_set:
                version_set = True
                if version > 0:
                    attrs.append("$Version=%s" % version)
            value: Any = cookie.value
            if value is not None and version > 0 and re.search(r"\W", value):
                value = re.sub(r"([\"\\])", r"\\\1", value)
            if cookie.value is None:
                attrs.append(cookie.name)
            else:
                attrs.append("%s=%s" % (cookie.name, value))
            if version > 0:
                if cookie.path_specified:
                    attrs.append('$Path="%s"' % cookie.path)
                if cookie.domain.startswith("."):
                    domain = cookie.domain
                    if not cookie.domain_initial_dot and domain.startswith("."):
                        domain = domain[1:]
                    attrs.append('$Domain="%s"' % domain)
                if cookie.port is not None:
                    p = "$Port"
                    if cookie.port_specified:
                        p = p + '="%s"' % cookie.port
                    attrs.append(p)
        return attrs

    def add_cookie_header(self, request: Any) -> None:
        with self._cookies_lock:
            self._now = int(time.time())
            self._policy._now = self._now
            cookies = self._cookies_for_request(request)
            attrs = self._cookie_attrs(cookies)
            if attrs and not request.has_header("Cookie"):
                request.add_unredirected_header("Cookie", "; ".join(attrs))
            if self._policy.rfc2965 and not self._policy.hide_cookie2 and not request.has_header("Cookie2"):
                for cookie in cookies:
                    if cookie.version != 1:
                        request.add_unredirected_header("Cookie2", '$Version="1"')
                        break
        self.clear_expired_cookies()

    def _normalized_cookie_tuples(self, attrs_set: Any) -> list:
        value_attrs = ("version", "expires", "domain", "path", "port", "comment", "commenturl")
        tuples: list = []
        for cookie_attrs in attrs_set:
            name, value = cookie_attrs[0]
            max_age_set = False
            bad = False
            standard: dict = {}
            rest: dict = {}
            for k, v in cookie_attrs[1:]:
                lc = k.lower()
                if lc in value_attrs or lc in ("discard", "secure", "max-age"):
                    k = lc
                if k in ("discard", "secure") and v is None:
                    v = True
                if k in standard:
                    continue
                if k == "domain":
                    if v is None:
                        bad = True
                        break
                    v = v.lower()
                if k == "expires":
                    if max_age_set or v is None:
                        continue
                if k == "max-age":
                    max_age_set = True
                    try:
                        v = int(v)
                    except (ValueError, TypeError):
                        bad = True
                        break
                    k = "expires"
                    v = self._now + v
                if k in value_attrs or k in ("discard", "secure"):
                    if v is None and k not in ("port", "comment", "commenturl"):
                        bad = True
                        break
                    standard[k] = v
                else:
                    rest[k] = v
            if not bad:
                tuples.append((name, value, standard, rest))
        return tuples

    def _cookie_from_cookie_tuple(self, tup: Any, request: Any) -> Any:
        name, value, standard, rest = tup
        domain: Any = standard.get("domain")
        path: Any = standard.get("path")
        port: Any = standard.get("port")
        expires: Any = standard.get("expires")
        version: Any = standard.get("version")
        if version is not None:
            try:
                version = int(version)
            except ValueError:
                return None
        secure = standard.get("secure", False)
        discard = standard.get("discard", False)
        path_specified = False
        if path is not None and path != "":
            path_specified = True
            path = escape_path(path)
        else:
            path = request_path(request)
            i = path.rfind("/")
            if i != -1:
                path = path[:i] if version == 0 else path[:i + 1]
            if len(path) == 0:
                path = "/"
        domain_specified = domain is not None
        domain_initial_dot = domain_specified and domain.startswith(".")
        if not domain_specified:
            req_host, erhn = eff_request_host(request)
            domain = erhn
        elif not domain.startswith("."):
            domain = "." + domain
        port_specified = False
        if "port" in standard:
            if port is None:
                port = request_port(request)
            else:
                port_specified = True
                port = re.sub(r"\s+", "", port)
        else:
            port = None
        if expires is None:
            discard = True
        elif expires <= self._now:
            # the server takes the cookie back
            try:
                self.clear(domain, path, name)
            except KeyError:
                pass
            return None
        return Cookie(version, name, value, port, port_specified, domain, domain_specified, domain_initial_dot,
                      path, path_specified, secure, expires, discard, standard.get("comment"),
                      standard.get("commenturl"), rest)

    def _cookies_from_attrs_set(self, attrs_set: Any, request: Any) -> list:
        cookies: list = []
        for tup in self._normalized_cookie_tuples(attrs_set):
            cookie = self._cookie_from_cookie_tuple(tup, request)
            if cookie is not None:
                cookies.append(cookie)
        return cookies

    def _process_rfc2109_cookies(self, cookies: Any) -> None:
        as_ns: Any = getattr(self._policy, "rfc2109_as_netscape", None)
        if as_ns is None:
            as_ns = not self._policy.rfc2965
        for cookie in cookies:
            if cookie.version == 1:
                cookie.rfc2109 = True
                if as_ns:
                    cookie.version = 0

    def make_cookies(self, response: Any, request: Any) -> list:
        headers: Any = response.info()
        rfc2965_hdrs: list = headers.get_all("Set-Cookie2", [])
        ns_hdrs: list = headers.get_all("Set-Cookie", [])
        self._now = int(time.time())
        self._policy._now = self._now
        rfc2965 = self._policy.rfc2965
        netscape = self._policy.netscape
        cookies: list = []
        if rfc2965_hdrs and rfc2965:
            cookies = self._cookies_from_attrs_set(split_header_words(rfc2965_hdrs), request)
        if ns_hdrs and netscape:
            ns_cookies = self._cookies_from_attrs_set(parse_ns_headers(ns_hdrs), request)
            self._process_rfc2109_cookies(ns_cookies)
            have: dict = {}
            if rfc2965:
                for c in cookies:
                    have[(c.domain, c.path, c.name)] = True
            for c in ns_cookies:
                if (c.domain, c.path, c.name) not in have:
                    cookies.append(c)
        return cookies

    def set_cookie_if_ok(self, cookie: Any, request: Any) -> None:
        with self._cookies_lock:
            self._now = int(time.time())
            self._policy._now = self._now
            if self._policy.set_ok(cookie, request):
                self.set_cookie(cookie)

    def set_cookie(self, cookie: Any) -> None:
        with self._cookies_lock:
            if cookie.domain not in self._cookies:
                self._cookies[cookie.domain] = {}
            paths: dict = self._cookies[cookie.domain]
            if cookie.path not in paths:
                paths[cookie.path] = {}
            named: dict = paths[cookie.path]
            named[cookie.name] = cookie

    def extract_cookies(self, response: Any, request: Any) -> None:
        with self._cookies_lock:
            for cookie in self.make_cookies(response, request):
                if self._policy.set_ok(cookie, request):
                    self.set_cookie(cookie)

    def clear(self, domain: Any = None, path: Any = None, name: Any = None) -> None:
        if name is not None:
            if domain is None or path is None:
                raise ValueError("domain and path must be given to remove a cookie by name")
            del self._cookies[domain][path][name]
        elif path is not None:
            if domain is None:
                raise ValueError("domain must be given to remove cookies by path")
            del self._cookies[domain][path]
        elif domain is not None:
            del self._cookies[domain]
        else:
            self._cookies = {}

    def clear_session_cookies(self) -> None:
        with self._cookies_lock:
            for cookie in list(self):
                if cookie.discard:
                    self.clear(cookie.domain, cookie.path, cookie.name)

    def clear_expired_cookies(self) -> None:
        with self._cookies_lock:
            now = time.time()
            for cookie in list(self):
                if cookie.is_expired(now):
                    self.clear(cookie.domain, cookie.path, cookie.name)

    def __iter__(self) -> Any:
        all: list = []
        for paths in self._cookies.values():
            for named in paths.values():
                for cookie in named.values():
                    all.append(cookie)
        return iter(all)

    def __len__(self) -> int:
        n = 0
        for cookie in self:
            n += 1
        return n

    def __repr__(self) -> str:
        return "<%s[%s]>" % (self.__class__.__name__, ", ".join([repr(c) for c in self]))

    def __str__(self) -> str:
        return "<%s[%s]>" % (self.__class__.__name__, ", ".join([str(c) for c in self]))


class LoadError(OSError):
    pass


class FileCookieJar(CookieJar):
    def __init__(self, filename: Any = None, delayload: Any = False, policy: Any = None):
        CookieJar.__init__(self, policy)
        self.filename: Any = None if filename is None else os.fspath(filename)
        self.delayload: bool = bool(delayload)

    def _name(self, filename: Any) -> str:
        if filename is not None:
            return filename
        if self.filename is not None:
            return self.filename
        raise ValueError(MISSING_FILENAME_TEXT)

    def _really_load(self, f: Any, filename: Any, ignore_discard: Any, ignore_expires: Any) -> None:
        raise NotImplementedError()

    def save(self, filename: Any = None, ignore_discard: Any = False, ignore_expires: Any = False) -> None:
        raise NotImplementedError()

    def load(self, filename: Any = None, ignore_discard: Any = False, ignore_expires: Any = False) -> None:
        name = self._name(filename)
        with open(name) as f:
            self._really_load(f, name, ignore_discard, ignore_expires)

    def revert(self, filename: Any = None, ignore_discard: Any = False, ignore_expires: Any = False) -> None:
        name = self._name(filename)
        with self._cookies_lock:
            old = self._cookies
            self._cookies = {}
            try:
                self.load(name, ignore_discard, ignore_expires)
            except OSError:
                self._cookies = old
                raise


def lwp_cookie_str(cookie: Any) -> str:
    h: list = [(cookie.name, cookie.value), ("path", cookie.path), ("domain", cookie.domain)]
    if cookie.port is not None:
        h.append(("port", cookie.port))
    if cookie.path_specified:
        h.append(("path_spec", None))
    if cookie.port_specified:
        h.append(("port_spec", None))
    if cookie.domain_initial_dot:
        h.append(("domain_dot", None))
    if cookie.secure:
        h.append(("secure", None))
    if cookie.expires:
        h.append(("expires", time2isoz(float(cookie.expires))))
    if cookie.discard:
        h.append(("discard", None))
    if cookie.comment:
        h.append(("comment", cookie.comment))
    if cookie.comment_url:
        h.append(("commenturl", cookie.comment_url))
    for k in sorted(cookie._rest.keys()):
        v: Any = cookie._rest[k]
        h.append((k, None if v is None else str(v)))
    h.append(("version", str(cookie.version)))
    return join_header_words([h])


def _private(name: str) -> Any:
    return os.fdopen(os.open(name, os.O_CREAT | os.O_WRONLY | os.O_TRUNC, 0o600), "w")


class LWPCookieJar(FileCookieJar):
    def as_lwp_str(self, ignore_discard: Any = True, ignore_expires: Any = True) -> str:
        now = time.time()
        r: list = []
        for cookie in self:
            if not ignore_discard and cookie.discard:
                continue
            if not ignore_expires and cookie.is_expired(now):
                continue
            r.append("Set-Cookie3: %s" % lwp_cookie_str(cookie))
        return "\n".join(r + [""])

    def save(self, filename: Any = None, ignore_discard: Any = False, ignore_expires: Any = False) -> None:
        with _private(self._name(filename)) as f:
            f.write("#LWP-Cookies-2.0\n")
            f.write(self.as_lwp_str(ignore_discard, ignore_expires))

    def _really_load(self, f: Any, filename: Any, ignore_discard: Any, ignore_expires: Any) -> None:
        magic: str = f.readline()
        if not re.search(r"^#LWP-Cookies-(\d+\.\d+)", magic):
            raise LoadError("%r does not look like a Set-Cookie3 (LWP) format file" % filename)
        now = time.time()
        for line in f:
            if not line.startswith("Set-Cookie3:"):
                continue
            for data in split_header_words([line[12:].strip()]):
                name, value = data[0]
                standard: dict = {}
                rest: dict = {}
                for k, v in data[1:]:
                    lc = k.lower()
                    if lc in ("port_spec", "path_spec", "domain_dot", "secure", "discard"):
                        if lc not in standard:
                            standard[lc] = True if v is None else v
                    elif lc in ("port", "path", "domain", "expires", "comment", "commenturl", "version"):
                        if lc not in standard:
                            standard[lc] = v
                    else:
                        rest[k] = v
                expires: Any = standard.get("expires")
                discard: Any = standard.get("discard", False)
                if expires is not None:
                    expires = iso2time(expires)
                if expires is None:
                    discard = True
                domain: str = standard["domain"]
                c = Cookie(standard.get("version"), name, value, standard.get("port"),
                           standard.get("port_spec", False), domain, domain.startswith("."),
                           standard.get("domain_dot", False), standard.get("path"),
                           standard.get("path_spec", False), standard.get("secure", False), expires, discard,
                           standard.get("comment"), standard.get("commenturl"), rest)
                if not ignore_discard and c.discard:
                    continue
                if not ignore_expires and c.is_expired(now):
                    continue
                self.set_cookie(c)


class MozillaCookieJar(FileCookieJar):
    def save(self, filename: Any = None, ignore_discard: Any = False, ignore_expires: Any = False) -> None:
        with _private(self._name(filename)) as f:
            f.write("# Netscape HTTP Cookie File\n# http://curl.haxx.se/rfc/cookie_spec.html\n"
                    "# This is a generated file!  Do not edit.\n\n")
            now = time.time()
            for cookie in self:
                if not ignore_discard and cookie.discard:
                    continue
                if not ignore_expires and cookie.is_expired(now):
                    continue
                name: Any = cookie.name
                value: Any = cookie.value
                if value is None:
                    # a cookie without `=` is one with only a value in this format
                    value = name
                    name = ""
                domain: str = cookie.domain
                if "HTTPOnly" in cookie._rest:
                    domain = "#HttpOnly_" + domain
                f.write("\t".join([domain, "TRUE" if cookie.domain.startswith(".") else "FALSE", cookie.path,
                                   "TRUE" if cookie.secure else "FALSE",
                                   "" if cookie.expires is None else str(cookie.expires), name, value]) + "\n")

    def _really_load(self, f: Any, filename: Any, ignore_discard: Any, ignore_expires: Any) -> None:
        if not re.match("#( Netscape)? HTTP Cookie File", f.readline()):
            raise LoadError("%r does not look like a Netscape format cookies file" % filename)
        now = time.time()
        for line in f:
            rest: dict = {}
            if line.startswith("#HttpOnly_"):
                rest["HTTPOnly"] = ""
                line = line[10:]
            if line.endswith("\n"):
                line = line[:-1]
            if line.strip().startswith(("#", "$")) or line.strip() == "":
                continue
            domain, spec, path, sec, expires_, name_, value_ = line.split("\t")
            name: Any = name_
            value: Any = value_
            expires: Any = expires_
            if name == "":
                name = value
                value = None
            discard = False
            if expires == "":
                expires = None
                discard = True
            c = Cookie(0, name, value, None, False, domain, spec == "TRUE", domain.startswith("."), path, False,
                       sec == "TRUE", expires, discard, None, None, rest)
            if not ignore_discard and c.discard:
                continue
            if not ignore_expires and c.is_expired(now):
                continue
            self.set_cookie(c)
