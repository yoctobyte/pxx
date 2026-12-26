# SPDX-License-Identifier: 0BSD
# urllib.request with openers, for a program that names one of them. The compiler
# sends every name of urllib.request here then (PySubModSplit); a program that
# only calls urlopen has the small mimic_urllib_request.pas.
import base64
import bisect
from email import message_from_string
from email.utils import formatdate
import hashlib
import http.client
import io
import os
import re
import socket
import sys
import tempfile
import time
from typing import Any
from urllib.error import URLError, HTTPError, ContentTooShortError
from urllib.parse import quote, unquote, unquote_to_bytes, urljoin, urlparse, urlsplit

import _pxxattr
import _pxxhttps

__version__ = "3.9"
_opener: Any = None
_url_tempfiles: list = []


def request_host(request: Any) -> str:
    host: str = urlparse(request.full_url)[1]
    if host == "":
        host = request.get_header("Host", "")
    return re.sub(r":\d+$", "", host, count=1).lower()


class Request:
    def __init__(self, url: str, data: Any = None, headers: Any = {}, origin_req_host: Any = None,
                 unverifiable: Any = False, method: Any = None):
        self._url: str = ""
        self.fragment: Any = None
        self.type: str = ""
        self.host: Any = None
        self.selector: str = ""
        self._data: Any = None
        self.headers: dict = {}
        self.unredirected_hdrs: dict = {}
        self._tunnel_host: Any = None
        self.timeout: Any = None
        self.redirect_dict: Any = None
        self.auth_header_seen: int = 0
        self.wsgi: Any = None
        self.full_url = url
        self.data = data
        for key, value in headers.items():
            self.add_header(key, value)
        if origin_req_host is None:
            origin_req_host = request_host(self)
        self.origin_req_host: Any = origin_req_host
        self.unverifiable: Any = unverifiable
        self.method: Any = method

    @property
    def full_url(self) -> str:
        if self.fragment:
            return self._url + "#" + self.fragment
        return self._url

    @full_url.setter
    def full_url(self, url: str) -> None:
        url = url.strip()
        if url[:1] == "<" and url[-1:] == ">":
            url = url[1:-1].strip()
        if url[:4].lower() == "url:":
            url = url[4:].strip()
        self.fragment = None
        i = url.rfind("#")
        if i >= 0:
            self.fragment = url[i + 1:]
            url = url[:i]
        self._url = url
        m = re.match(r"([^/:]+):(.*)$", url, re.S)
        if not m:
            raise ValueError("unknown url type: %r" % self.full_url)
        self.type = m.group(1).lower()
        rest: str = m.group(2)
        if rest.startswith("//"):
            rest = rest[2:]
            n = len(rest)
            for c in "/?":
                j = rest.find(c)
                if 0 <= j < n:
                    n = j
            self.host = unquote(rest[:n])
            rest = rest[n:]
            if rest and rest[0] != "/":
                rest = "/" + rest
        else:
            self.host = None
        self.selector = rest

    @property
    def data(self) -> Any:
        return self._data

    @data.setter
    def data(self, data: Any) -> None:
        if data is not self._data:
            self._data = data
            if self.has_header("Content-length"):
                self.remove_header("Content-length")

    def get_method(self) -> str:
        if self.method:
            return self.method
        return "GET" if self._data is None else "POST"

    def get_full_url(self) -> str:
        return self.full_url

    def set_proxy(self, host: str, type: Any) -> None:
        if self.type == "https" and not self._tunnel_host:
            self._tunnel_host = self.host
        else:
            self.type = type
            self.selector = self.full_url
        self.host = host

    def has_proxy(self) -> bool:
        return self.selector == self.full_url

    def add_header(self, key: str, val: Any) -> None:
        self.headers[key.capitalize()] = val

    def add_unredirected_header(self, key: str, val: Any) -> None:
        self.unredirected_hdrs[key.capitalize()] = val

    def has_header(self, header_name: str) -> bool:
        return header_name in self.headers or header_name in self.unredirected_hdrs

    def get_header(self, header_name: str, default: Any = None) -> Any:
        if header_name in self.headers:
            return self.headers[header_name]
        return self.unredirected_hdrs.get(header_name, default)

    def remove_header(self, header_name: str) -> None:
        self.headers.pop(header_name, None)
        self.unredirected_hdrs.pop(header_name, None)

    def header_items(self) -> list:
        all: dict = dict(self.unredirected_hdrs)
        all.update(self.headers)
        return list(all.items())


class addinfourl:
    """A binary file with the headers, the URL and the status of a response."""

    def __init__(self, fp: Any, headers: Any, url: Any, code: Any = None):
        self.fp: Any = fp
        self.headers: Any = headers
        self.url: Any = url
        self.code: Any = code
        self.status: Any = code
        self.msg: Any = None

    def read(self, n: Any = -1) -> Any:
        f: Any = self.fp
        return f.read() if n is None or n < 0 else f.read(n)

    def readline(self, n: Any = -1) -> Any:
        f: Any = self.fp
        return f.readline() if n is None or n < 0 else f.readline(n)

    def readlines(self) -> list:
        return list(self)

    def __iter__(self) -> Any:
        return self

    def __next__(self) -> Any:
        line = self.readline()
        if not line:
            raise StopIteration
        return line

    def info(self) -> Any:
        return self.headers

    def geturl(self) -> Any:
        return self.url

    def getcode(self) -> Any:
        return self.code

    def fileno(self) -> int:
        f: Any = self.fp
        return f.fileno()

    def close(self) -> None:
        f: Any = self.fp
        f.close()

    @property
    def closed(self) -> bool:
        f: Any = self.fp
        return f.closed

    def __enter__(self) -> Any:
        return self

    def __exit__(self, *exc: Any) -> None:
        self.close()


class BaseHandler:
    handler_order = 500
    parent: Any = None

    def add_parent(self, parent: Any) -> None:
        self.parent = parent

    def close(self) -> None:
        pass

    def __lt__(self, other: Any) -> bool:
        if not hasattr(other, "handler_order"):
            return True
        return self.handler_order < other.handler_order


def _call(handler: Any, name: str, args: list) -> Any:
    f: Any = getattr(handler, name)
    return f(*args)


class OpenerDirector:
    def __init__(self):
        self.addheaders: list = [("User-agent", "Python-urllib/" + __version__)]
        self.handlers: list = []
        self.handle_open: dict = {}
        self.handle_error: dict = {}
        self.process_response: dict = {}
        self.process_request: dict = {}

    def add_handler(self, handler: Any) -> None:
        if not hasattr(handler, "add_parent"):
            raise TypeError("expected BaseHandler instance, got %r" % type(handler))
        if isinstance(handler, ProxyHandler) and not handler.proxies:
            return
        added = False
        for meth in dir(handler):
            if meth in ("redirect_request", "do_open", "proxy_open"):
                continue
            i = meth.find("_")
            if i < 0:
                continue
            protocol: Any = meth[:i]
            condition = meth[i + 1:]
            lookup: Any
            kind: Any
            if condition.startswith("error"):
                j = condition.find("_") + i + 1
                kind = meth[j + 1:]
                try:
                    kind = int(kind)
                except ValueError:
                    pass
                lookup = self.handle_error.setdefault(protocol, {})
            elif condition == "open":
                kind = protocol
                lookup = self.handle_open
            elif condition == "response":
                kind = protocol
                lookup = self.process_response
            elif condition == "request":
                kind = protocol
                lookup = self.process_request
            else:
                continue
            have: list = lookup.setdefault(kind, [])
            bisect.insort(have, handler)
            added = True
        if added:
            bisect.insort(self.handlers, handler)
            handler.add_parent(self)

    def close(self) -> None:
        pass

    def _call_chain(self, chain: Any, kind: Any, meth_name: str, args: list) -> Any:
        for handler in chain.get(kind, []):
            result = _call(handler, meth_name, args)
            if result is not None:
                return result
        return None

    def open(self, fullurl: Any, data: Any = None, timeout: Any = -1) -> Any:
        req: Any
        if isinstance(fullurl, str):
            req = Request(fullurl, data)
        else:
            req = fullurl
            if data is not None:
                req.data = data
        req.timeout = timeout
        protocol: str = req.type
        for processor in self.process_request.get(protocol, []):
            req = _call(processor, protocol + "_request", [req])
        response = self._open(req, data)
        for processor in self.process_response.get(protocol, []):
            response = _call(processor, protocol + "_response", [req, response])
        return response

    def _open(self, req: Any, data: Any = None) -> Any:
        result = self._call_chain(self.handle_open, "default", "default_open", [req])
        if result:
            return result
        protocol: str = req.type
        result = self._call_chain(self.handle_open, protocol, protocol + "_open", [req])
        if result:
            return result
        return self._call_chain(self.handle_open, "unknown", "unknown_open", [req])

    def error(self, proto: str, *args: Any) -> Any:
        rest: list = list(args)
        table: Any
        kind: Any
        meth_name: str
        web = proto in ("http", "https")
        if web:
            table = self.handle_error.get("http", {})
            kind = rest[2]
            meth_name = "http_error_%s" % kind
        else:
            table = self.handle_error
            kind = proto
            meth_name = proto + "_error"
        result = self._call_chain(table, kind, meth_name, rest)
        if result:
            return result
        if web:
            return self._call_chain(table, "default", "http_error_default", rest)
        return None


class HTTPErrorProcessor(BaseHandler):
    handler_order = 1000

    def http_response(self, request: Any, response: Any) -> Any:
        code, msg, hdrs = response.code, response.msg, response.info()
        if not (200 <= code < 300):
            response = self.parent.error("http", request, response, code, msg, hdrs)
        return response

    def https_response(self, request: Any, response: Any) -> Any:
        return self.http_response(request, response)


class HTTPDefaultErrorHandler(BaseHandler):
    def http_error_default(self, req: Any, fp: Any, code: Any, msg: Any, hdrs: Any) -> Any:
        raise HTTPError(req.full_url, code, msg, hdrs, fp)


class HTTPRedirectHandler(BaseHandler):
    max_repeats = 4
    max_redirections = 10
    inf_msg = "The HTTP server returned a redirect error that would lead to an infinite loop.\n" \
              "The last 30x error message was:\n"

    def redirect_request(self, req: Any, fp: Any, code: Any, msg: Any, headers: Any, newurl: str) -> Any:
        m: str = req.get_method()
        if not (code in (301, 302, 303, 307, 308) and m in ("GET", "HEAD") or
                code in (301, 302, 303) and m == "POST"):
            raise HTTPError(req.full_url, code, msg, headers, fp)
        newurl = newurl.replace(" ", "%20")
        kept: dict = {}
        for k, v in req.headers.items():
            if k.lower() not in ("content-length", "content-type"):
                kept[k] = v
        return Request(newurl, method="HEAD" if m == "HEAD" else "GET", headers=kept,
                       origin_req_host=req.origin_req_host, unverifiable=True)

    def http_error_302(self, req: Any, fp: Any, code: Any, msg: Any, headers: Any) -> Any:
        newurl: Any = headers.get("location")
        if newurl is None:
            newurl = headers.get("uri")
        if newurl is None:
            return None
        parts = urlparse(newurl)
        if parts.scheme not in ("http", "https", "ftp", ""):
            raise HTTPError(newurl, code, "%s - Redirection to url '%s' is not allowed" % (msg, newurl), headers, fp)
        if not parts.path and parts.netloc:
            newurl = parts._replace(path="/").geturl()
        newurl = quote(newurl, encoding="iso-8859-1", safe="!\"#$%&'()*+,-./:;<=>?@[\\]^_`{|}~")
        newurl = urljoin(req.full_url, newurl)
        new: Any = self.redirect_request(req, fp, code, msg, headers, newurl)
        if new is None:
            return None
        visited: Any = req.redirect_dict
        if visited is not None:
            new.redirect_dict = visited
            if visited.get(newurl, 0) >= self.max_repeats or len(visited) >= self.max_redirections:
                raise HTTPError(req.full_url, code, self.inf_msg + msg, headers, fp)
        else:
            visited = {}
            req.redirect_dict = visited
            new.redirect_dict = visited
        visited[newurl] = visited.get(newurl, 0) + 1
        fp.read()
        fp.close()
        return self.parent.open(new, timeout=req.timeout)

    def http_error_301(self, req: Any, fp: Any, code: Any, msg: Any, headers: Any) -> Any:
        return self.http_error_302(req, fp, code, msg, headers)

    def http_error_303(self, req: Any, fp: Any, code: Any, msg: Any, headers: Any) -> Any:
        return self.http_error_302(req, fp, code, msg, headers)

    def http_error_307(self, req: Any, fp: Any, code: Any, msg: Any, headers: Any) -> Any:
        return self.http_error_302(req, fp, code, msg, headers)

    def http_error_308(self, req: Any, fp: Any, code: Any, msg: Any, headers: Any) -> Any:
        return self.http_error_302(req, fp, code, msg, headers)


def _parse_proxy(proxy: str) -> Any:
    """(scheme, user, password, host:port)"""
    m = re.match(r"([^/:]+):(.*)$", proxy, re.S)
    scheme: Any = None
    rest: str = proxy
    if m and m.group(2).startswith("/"):
        scheme = m.group(1).lower()
        rest = m.group(2)
        if not rest.startswith("//"):
            raise ValueError("proxy URL with no authority: %r" % proxy)
        rest = rest[2:]
        k = rest.find("/")
        if k >= 0:
            rest = rest[:k]
    user: Any = None
    password: Any = None
    j = rest.rfind("@")
    if j >= 0:
        info = rest[:j]
        rest = rest[j + 1:]
        c = info.find(":")
        user = info
        if c >= 0:
            user = info[:c]
            password = info[c + 1:]
    return scheme, user, password, rest


class ProxyHandler(BaseHandler):
    handler_order = 100

    def __init__(self, proxies: Any = None):
        if proxies is None:
            proxies = getproxies()
        self.proxies: dict = {}
        for k, v in proxies.items():
            self.proxies[k.lower()] = v

    def default_open(self, req: Any) -> Any:
        kind: str = req.type
        if kind not in self.proxies:
            return None
        return self.proxy_open(req, self.proxies[kind], kind)

    def proxy_open(self, req: Any, proxy: str, type: str) -> Any:
        scheme, user, password, hostport = _parse_proxy(proxy)
        if scheme is None:
            scheme = type
        if req.host and proxy_bypass(req.host):
            return None
        if user and password:
            creds = "%s:%s" % (unquote(user), unquote(password))
            req.add_header("Proxy-authorization", "Basic " + base64.b64encode(creds.encode()).decode("ascii"))
        req.set_proxy(unquote(hostport), scheme)
        if type == scheme or type == "https":
            return None
        return self.parent.open(req, timeout=req.timeout)


class HTTPPasswordMgr:
    def __init__(self):
        self.passwd: dict = {}

    def add_password(self, realm: Any, uri: Any, user: Any, passwd: Any) -> None:
        uris: list = [uri] if isinstance(uri, str) else list(uri)
        if realm not in self.passwd:
            self.passwd[realm] = {}
        for default_port in (True, False):
            key = tuple([self.reduce_uri(u, default_port) for u in uris])
            self.passwd[realm][key] = (user, passwd)

    def find_user_password(self, realm: Any, authuri: Any) -> Any:
        domains: Any = self.passwd.get(realm, {})
        for default_port in (True, False):
            reduced = self.reduce_uri(authuri, default_port)
            for uris, authinfo in domains.items():
                for uri in uris:
                    if self.is_suburi(uri, reduced):
                        return authinfo
        return None, None

    def reduce_uri(self, uri: str, default_port: Any = True) -> Any:
        parts = urlsplit(uri)
        authority: str
        path: str
        if parts[1]:
            authority = parts[1]
            path = parts[2] or "/"
            if default_port and not re.search(r":\d+$", authority):
                if parts[0] == "http":
                    authority += ":80"
                elif parts[0] == "https":
                    authority += ":443"
        else:
            authority = uri
            path = "/"
        return authority, path

    def is_suburi(self, base: Any, test: Any) -> bool:
        if base == test:
            return True
        if base[0] != test[0]:
            return False
        prefix: str = base[1]
        if prefix[-1:] != "/":
            prefix += "/"
        return test[1].startswith(prefix)


class HTTPPasswordMgrWithDefaultRealm(HTTPPasswordMgr):
    def find_user_password(self, realm: Any, authuri: Any) -> Any:
        user, password = HTTPPasswordMgr.find_user_password(self, realm, authuri)
        if user is not None:
            return user, password
        return HTTPPasswordMgr.find_user_password(self, None, authuri)


class HTTPPasswordMgrWithPriorAuth(HTTPPasswordMgrWithDefaultRealm):
    def __init__(self):
        HTTPPasswordMgr.__init__(self)
        self.authenticated: dict = {}

    def add_password(self, realm: Any, uri: Any, user: Any, passwd: Any, is_authenticated: Any = False) -> None:
        self.update_authenticated(uri, is_authenticated)
        if realm is not None:
            HTTPPasswordMgr.add_password(self, None, uri, user, passwd)
        HTTPPasswordMgr.add_password(self, realm, uri, user, passwd)

    def update_authenticated(self, uri: Any, is_authenticated: Any = False) -> None:
        uris: list = [uri] if isinstance(uri, str) else list(uri)
        for default_port in (True, False):
            for u in uris:
                self.authenticated[self.reduce_uri(u, default_port)] = is_authenticated

    def is_authenticated(self, authuri: Any) -> Any:
        for default_port in (True, False):
            reduced = self.reduce_uri(authuri, default_port)
            for uri in self.authenticated:
                if self.is_suburi(uri, reduced):
                    return self.authenticated[uri]
        return None


class AbstractBasicAuthHandler(BaseHandler):
    auth_header: str = "Authorization"

    def __init__(self, password_mgr: Any = None):
        if password_mgr is None:
            password_mgr = HTTPPasswordMgr()
        self.passwd: Any = password_mgr

    def add_password(self, realm: Any, uri: Any, user: Any, passwd: Any) -> None:
        self.passwd.add_password(realm, uri, user, passwd)

    def http_error_auth_reqed(self, authreq: str, host: Any, req: Any, headers: Any) -> Any:
        offered: Any = headers.get_all(authreq)
        if not offered:
            return None
        unsupported: Any = None
        for header in offered:
            found = False
            for m in re.finditer(r'(?:^|,)[ \t]*([^ \t,]+)[ \t]+realm=(["\']?)([^"\']*)\2', header, re.I):
                found = True
                if m.group(1).lower() == "basic":
                    return self.retry_http_basic_auth(host, req, m.group(3))
                unsupported = m.group(1)
            if not found and header.split():
                unsupported = header.split()[0]
        if unsupported is not None:
            raise ValueError("AbstractBasicAuthHandler does not support the following scheme: %r" % unsupported)
        return None

    def retry_http_basic_auth(self, host: Any, req: Any, realm: Any) -> Any:
        user, pw = self.passwd.find_user_password(realm, host)
        if pw is None:
            return None
        auth = "Basic " + base64.b64encode(("%s:%s" % (user, pw)).encode()).decode("ascii")
        if req.get_header(self.auth_header, None) == auth:
            return None
        req.add_unredirected_header(self.auth_header, auth)
        return self.parent.open(req, timeout=req.timeout)

    def http_request(self, req: Any) -> Any:
        if not hasattr(self.passwd, "is_authenticated") or not self.passwd.is_authenticated(req.full_url):
            return req
        if not req.has_header("Authorization"):
            user, passwd = self.passwd.find_user_password(None, req.full_url)
            creds = base64.b64encode(("%s:%s" % (user, passwd)).encode()).decode()
            req.add_unredirected_header("Authorization", "Basic " + creds)
        return req

    def http_response(self, req: Any, response: Any) -> Any:
        if hasattr(self.passwd, "is_authenticated"):
            self.passwd.update_authenticated(req.full_url, 200 <= response.code < 300)
        return response

    def https_request(self, req: Any) -> Any:
        return self.http_request(req)

    def https_response(self, req: Any, response: Any) -> Any:
        return self.http_response(req, response)


class HTTPBasicAuthHandler(AbstractBasicAuthHandler):
    auth_header: str = "Authorization"

    def http_error_401(self, req: Any, fp: Any, code: Any, msg: Any, headers: Any) -> Any:
        return self.http_error_auth_reqed("www-authenticate", req.full_url, req, headers)


class ProxyBasicAuthHandler(AbstractBasicAuthHandler):
    auth_header: str = "Proxy-authorization"

    def http_error_407(self, req: Any, fp: Any, code: Any, msg: Any, headers: Any) -> Any:
        return self.http_error_auth_reqed("proxy-authenticate", req.host, req, headers)


def parse_http_list(s: str) -> list:
    """The parts between the commas that are not inside quotes."""
    res: list = []
    part = ""
    escape = False
    quoted = False
    for cur in s:
        if escape:
            part += cur
            escape = False
        elif quoted:
            if cur == "\\":
                escape = True
                continue
            if cur == '"':
                quoted = False
            part += cur
        elif cur == ",":
            res.append(part)
            part = ""
        else:
            if cur == '"':
                quoted = True
            part += cur
    if part:
        res.append(part)
    return [p.strip() for p in res]


def parse_keqv_list(l: Any) -> dict:
    parsed: dict = {}
    for elt in l:
        k, v = elt.split("=", 1)
        if v[:1] == '"' and v[-1:] == '"':
            v = v[1:-1]
        parsed[k] = v
    return parsed


class AbstractDigestAuthHandler:
    auth_header: str = "Authorization"
    parent: Any = None

    def __init__(self, passwd: Any = None):
        if passwd is None:
            passwd = HTTPPasswordMgr()
        self.passwd: Any = passwd
        self.retried: int = 0
        self.nonce_count: int = 0
        self.last_nonce: Any = None

    def add_password(self, realm: Any, uri: Any, user: Any, passwd: Any) -> None:
        self.passwd.add_password(realm, uri, user, passwd)

    def reset_retry_count(self) -> None:
        self.retried = 0

    def http_error_auth_reqed(self, auth_header: str, host: Any, req: Any, headers: Any) -> Any:
        authreq: Any = headers.get(auth_header, None)
        if self.retried > 5:
            raise HTTPError(req.full_url, 401, "digest auth failed", headers, None)
        self.retried += 1
        if authreq:
            scheme = authreq.split()[0]
            if scheme.lower() == "digest":
                return self.retry_http_digest_auth(req, authreq)
            if scheme.lower() != "basic":
                raise ValueError("AbstractDigestAuthHandler does not support the following scheme: '%s'" % scheme)
        return None

    def retry_http_digest_auth(self, req: Any, auth: str) -> Any:
        token, challenge = auth.split(" ", 1)
        chal = parse_keqv_list([x for x in parse_http_list(challenge) if x])
        auth_val = self.get_authorization(req, chal)
        if auth_val:
            auth_val = "Digest %s" % auth_val
            if req.headers.get(self.auth_header, None) == auth_val:
                return None
            req.add_unredirected_header(self.auth_header, auth_val)
            return self.parent.open(req, timeout=req.timeout)
        return None

    def get_cnonce(self, nonce: str) -> str:
        s = ("%s:%s:%s:" % (self.nonce_count, nonce, time.ctime())).encode("ascii") + os.urandom(8)
        return hashlib.sha1(s).hexdigest()[:16]

    def _hash(self, algorithm: str, text: str) -> str:
        if algorithm == "MD5":
            return hashlib.md5(text.encode("ascii")).hexdigest()
        if algorithm == "SHA":
            return hashlib.sha1(text.encode("ascii")).hexdigest()
        if algorithm == "SHA-256":
            return hashlib.sha256(text.encode("ascii")).hexdigest()
        raise ValueError("Unsupported digest authentication algorithm %r" % algorithm)

    def get_authorization(self, req: Any, chal: dict) -> Any:
        if "realm" not in chal or "nonce" not in chal:
            return None
        realm: str = chal["realm"]
        nonce: str = chal["nonce"]
        qop: Any = chal.get("qop")
        algorithm: str = chal.get("algorithm", "MD5")
        opaque: Any = chal.get("opaque", None)
        user, pw = self.passwd.find_user_password(realm, req.full_url)
        if user is None:
            return None
        ha1 = self._hash(algorithm, "%s:%s:%s" % (user, realm, pw))
        ha2 = self._hash(algorithm, "%s:%s" % (req.get_method(), req.selector))
        ncvalue = ""
        cnonce = ""
        respdig: str
        if qop is None:
            respdig = self._hash(algorithm, "%s:%s:%s" % (ha1, nonce, ha2))
        elif "auth" in qop.split(","):
            if nonce == self.last_nonce:
                self.nonce_count += 1
            else:
                self.nonce_count = 1
                self.last_nonce = nonce
            ncvalue = "%08x" % self.nonce_count
            cnonce = self.get_cnonce(nonce)
            respdig = self._hash(algorithm, "%s:%s:%s:%s:%s:%s" % (ha1, nonce, ncvalue, cnonce, "auth", ha2))
        else:
            raise URLError("qop '%s' is not supported." % qop)
        base = 'username="%s", realm="%s", nonce="%s", uri="%s", response="%s"' % (
            user, realm, nonce, req.selector, respdig)
        if opaque:
            base += ', opaque="%s"' % opaque
        base += ', algorithm="%s"' % algorithm
        if qop:
            base += ', qop=auth, nc=%s, cnonce="%s"' % (ncvalue, cnonce)
        return base


class HTTPDigestAuthHandler(BaseHandler, AbstractDigestAuthHandler):
    auth_header: str = "Authorization"
    handler_order = 490

    def __init__(self, passwd: Any = None):
        AbstractDigestAuthHandler.__init__(self, passwd)

    def http_error_401(self, req: Any, fp: Any, code: Any, msg: Any, headers: Any) -> Any:
        host = urlparse(req.full_url)[1]
        retry = self.http_error_auth_reqed("www-authenticate", host, req, headers)
        self.reset_retry_count()
        return retry


class ProxyDigestAuthHandler(BaseHandler, AbstractDigestAuthHandler):
    auth_header: str = "Proxy-Authorization"
    handler_order = 490

    def __init__(self, passwd: Any = None):
        AbstractDigestAuthHandler.__init__(self, passwd)

    def http_error_407(self, req: Any, fp: Any, code: Any, msg: Any, headers: Any) -> Any:
        retry = self.http_error_auth_reqed("proxy-authenticate", req.host, req, headers)
        self.reset_retry_count()
        return retry


class AbstractHTTPHandler(BaseHandler):
    def __init__(self, debuglevel: Any = None):
        self._debuglevel: Any = 0 if debuglevel is None else debuglevel

    def set_http_debuglevel(self, level: Any) -> None:
        self._debuglevel = level

    def do_request_(self, request: Any) -> Any:
        host: Any = request.host
        if not host:
            raise URLError("no host given")
        data: Any = request.data
        if data is not None:
            if isinstance(data, str):
                raise TypeError("POST data should be bytes, an iterable of bytes, or a file object. "
                                "It cannot be of type str.")
            if not request.has_header("Content-type"):
                request.add_unredirected_header("Content-type", "application/x-www-form-urlencoded")
            if not request.has_header("Content-length") and not request.has_header("Transfer-encoding"):
                if isinstance(data, (bytes, bytearray)):
                    request.add_unredirected_header("Content-length", str(len(data)))
                else:
                    request.add_unredirected_header("Transfer-encoding", "chunked")
        sel_host: Any = host
        if request.has_proxy():
            sel_host = urlsplit(request.selector).netloc
        if not request.has_header("Host"):
            request.add_unredirected_header("Host", sel_host)
        for name, value in self.parent.addheaders:
            name = name.capitalize()
            if not request.has_header(name):
                request.add_unredirected_header(name, value)
        return request

    def do_open(self, http_class: Any, req: Any, **http_conn_args: Any) -> Any:
        host: Any = req.host
        if not host:
            raise URLError("no host given")
        h: Any = http_class(host, timeout=req.timeout, **http_conn_args)
        h.set_debuglevel(self._debuglevel)
        headers: dict = dict(req.unredirected_hdrs)
        for k, v in req.headers.items():
            if k not in headers:
                headers[k] = v
        headers["Connection"] = "close"
        out: dict = {}
        for k, v in headers.items():
            out[k.title()] = v
        if req._tunnel_host:
            tunnel_headers: dict = {}
            if "Proxy-Authorization" in out:
                tunnel_headers["Proxy-Authorization"] = out.pop("Proxy-Authorization")
            h.set_tunnel(req._tunnel_host, headers=tunnel_headers)
        r: Any
        try:
            try:
                h.request(req.get_method(), req.selector, req.data, out,
                          encode_chunked=req.has_header("Transfer-encoding"))
            except OSError as err:
                raise URLError(err)
            r = h.getresponse()
        except:
            h.close()
            raise
        if h.sock:
            h.sock.close()
            h.sock = None
        r.url = req.get_full_url()
        r.msg = r.reason
        return r


class HTTPHandler(AbstractHTTPHandler):
    def http_open(self, req: Any) -> Any:
        return self.do_open(http.client.HTTPConnection, req)

    def http_request(self, request: Any) -> Any:
        return self.do_request_(request)


class HTTPSHandler(AbstractHTTPHandler):
    def __init__(self, debuglevel: Any = None, context: Any = None, check_hostname: Any = None):
        self._debuglevel: Any = 0 if debuglevel is None else debuglevel
        self._context: Any = context

    def https_open(self, req: Any) -> Any:
        return self.do_open(_pxxhttps.HTTPSConnection, req, context=self._context)

    def https_request(self, request: Any) -> Any:
        return self.do_request_(request)


class HTTPCookieProcessor(BaseHandler):
    def __init__(self, cookiejar: Any = None):
        if cookiejar is None:
            import http.cookiejar
            cookiejar = http.cookiejar.CookieJar()
        self.cookiejar: Any = cookiejar

    def http_request(self, request: Any) -> Any:
        self.cookiejar.add_cookie_header(request)
        return request

    def http_response(self, request: Any, response: Any) -> Any:
        self.cookiejar.extract_cookies(response, request)
        return response

    def https_request(self, request: Any) -> Any:
        return self.http_request(request)

    def https_response(self, request: Any, response: Any) -> Any:
        return self.http_response(request, response)


class UnknownHandler(BaseHandler):
    def unknown_open(self, req: Any) -> Any:
        raise URLError("unknown url type: %s" % req.type)


class FileHandler(BaseHandler):
    names: Any = None

    def file_open(self, req: Any) -> Any:
        return self.open_local_file(req)

    def get_names(self) -> Any:
        if FileHandler.names is None:
            FileHandler.names = tuple(sorted({socket.gethostbyname("localhost"), "127.0.0.1"}))
        return FileHandler.names

    def open_local_file(self, req: Any) -> Any:
        import mimetypes
        host: Any = req.host
        try:
            name = unquote(req.selector)
            if host and host.lower() != "localhost" and host != socket.gethostname():
                raise URLError("file:// scheme is supported only on localhost")
            st = os.stat(name)
            kind = mimetypes.guess_type(name)[0]
            text = "Content-type: %s\nContent-length: %d\nLast-modified: %s\n" % (
                kind or "text/plain", st.st_size, formatdate(st.st_mtime, usegmt=True))
            f: Any = open(name, "rb")
            origurl = "file://" + pathname2url(name)[2:] if name.startswith("/") else "file:" + pathname2url(name)
            return addinfourl(f, message_from_string(text), origurl)
        except OSError as exp:
            if isinstance(exp, URLError):
                raise
            raise URLError(exp)


class DataHandler(BaseHandler):
    def data_open(self, req: Any) -> Any:
        scheme, data = req.full_url.split(":", 1)
        mediatype, data = data.split(",", 1)
        raw: bytes = unquote_to_bytes(data)
        if mediatype.endswith(";base64"):
            raw = base64.decodebytes(raw)
            mediatype = mediatype[:-7]
        if not mediatype:
            mediatype = "text/plain;charset=US-ASCII"
        headers: Any = message_from_string("Content-type: %s\nContent-length: %d\n" % (mediatype, len(raw)))
        return addinfourl(io.BytesIO(raw), headers, req.full_url)


_DEFAULTS: list = ["ProxyHandler", "UnknownHandler", "HTTPHandler", "HTTPDefaultErrorHandler",
                   "HTTPRedirectHandler", "FileHandler", "HTTPErrorProcessor", "DataHandler", "HTTPSHandler"]


def build_opener(*handlers: Any) -> Any:
    opener = OpenerDirector()
    given: list = []
    skip: set = set()
    for h in handlers:
        made: Any = h() if isinstance(h, type) else h
        given.append(made)
        for one in [(ProxyHandler, "ProxyHandler"), (UnknownHandler, "UnknownHandler"), (HTTPHandler, "HTTPHandler"),
                    (HTTPDefaultErrorHandler, "HTTPDefaultErrorHandler"),
                    (HTTPRedirectHandler, "HTTPRedirectHandler"), (FileHandler, "FileHandler"),
                    (HTTPErrorProcessor, "HTTPErrorProcessor"), (DataHandler, "DataHandler"),
                    (HTTPSHandler, "HTTPSHandler")]:
            if isinstance(made, one[0]):
                skip.add(one[1])
    all: list = []
    for name in _DEFAULTS:
        if name in skip:
            continue
        if name == "ProxyHandler":
            all.append(ProxyHandler())
        elif name == "UnknownHandler":
            all.append(UnknownHandler())
        elif name == "HTTPHandler":
            all.append(HTTPHandler())
        elif name == "HTTPDefaultErrorHandler":
            all.append(HTTPDefaultErrorHandler())
        elif name == "HTTPRedirectHandler":
            all.append(HTTPRedirectHandler())
        elif name == "FileHandler":
            all.append(FileHandler())
        elif name == "HTTPErrorProcessor":
            all.append(HTTPErrorProcessor())
        elif name == "DataHandler":
            all.append(DataHandler())
        else:
            all.append(HTTPSHandler())
    for x in all + given:
        opener.add_handler(x)
    return opener


def install_opener(opener: Any) -> None:
    global _opener
    _opener = opener


def urlopen(url: Any, data: Any = None, timeout: Any = -1, *, context: Any = None) -> Any:
    global _opener
    opener: Any
    if context is not None:
        opener = build_opener(HTTPSHandler(context=context))
    elif _opener is None:
        _opener = build_opener()
        opener = _opener
    else:
        opener = _opener
    return opener.open(url, data, timeout)


def urlretrieve(url: str, filename: Any = None, reporthook: Any = None, data: Any = None) -> Any:
    fp: Any = urlopen(url, data)
    headers: Any
    result: Any
    try:
        headers = fp.info()
        if url[:5].lower() == "file:" and not filename:
            return url2pathname(url[5:]), headers
        out: Any
        if filename:
            out = open(filename, "wb")
        else:
            out = tempfile.NamedTemporaryFile(delete=False)
            filename = out.name
            _url_tempfiles.append(filename)
        with out:
            result = filename, headers
            bs = 1024 * 8
            size = -1
            read = 0
            blocknum = 0
            if "content-length" in headers:
                size = int(headers["Content-Length"])
            if reporthook:
                reporthook(blocknum, bs, size)
            while True:
                block = fp.read(bs)
                if not block:
                    break
                read += len(block)
                out.write(block)
                blocknum += 1
                if reporthook:
                    reporthook(blocknum, bs, size)
    finally:
        fp.close()
    if size >= 0 and read < size:
        raise ContentTooShortError("retrieval incomplete: got only %i out of %i bytes" % (read, size), result)
    return result


def urlcleanup() -> None:
    global _opener
    for t in _url_tempfiles:
        try:
            os.unlink(t)
        except OSError:
            pass
    _url_tempfiles.clear()
    _opener = None


def pathname2url(pathname: str, *, add_scheme: Any = False) -> str:
    text: str = quote(os.fspath(pathname))
    if text[:1] == "/":
        text = "//" + text
    return "file:" + text if add_scheme else text


def url2pathname(url: str, *, require_scheme: Any = False, resolve_host: Any = False) -> str:
    if require_scheme:
        if url[:5].lower() != "file:":
            raise URLError("URL is missing a 'file:' scheme")
        url = url[5:]
    if url[:2] == "//":
        rest = url[2:]
        i = rest.find("/")
        host = rest if i < 0 else rest[:i]
        if host and host != "localhost":
            raise URLError("file:// scheme is supported only on localhost")
        url = "" if i < 0 else rest[i:]
    return unquote(url)


def getproxies_environment() -> dict:
    proxies: dict = {}
    for name, value in os.environ.items():
        if name[-6:].lower() == "_proxy" and value and name[-6:] != "_proxy":
            proxies[name[:-6].lower()] = value
    if "REQUEST_METHOD" in os.environ:
        proxies.pop("http", None)
    for name, value in os.environ.items():
        if name[-6:] == "_proxy":
            key = name.lower()[:-6]
            if value:
                proxies[key] = value
            else:
                proxies.pop(key, None)
    return proxies


def getproxies() -> dict:
    return getproxies_environment()


def proxy_bypass_environment(host: str, proxies: Any = None) -> bool:
    if proxies is None:
        proxies = getproxies_environment()
    no: Any = proxies.get("no")
    if not no:
        return False
    if no == "*":
        return True
    host = host.lower()
    bare = re.sub(r":\d+$", "", host)
    for name in no.split(","):
        name = name.strip()
        if name:
            name = name.lstrip(".").lower()
            if bare == name or host == name or bare.endswith("." + name) or host.endswith("." + name):
                return True
    return False


def proxy_bypass(host: str, proxies: Any = None) -> bool:
    return proxy_bypass_environment(host, proxies)
