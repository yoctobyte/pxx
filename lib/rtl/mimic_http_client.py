# SPDX-License-Identifier: 0BSD
# http.client: HTTP/1.1 from the asking side. No HTTPSConnection: there is no ssl
# module on a desktop here (urllib.request does https).
import io
import re
import socket
from typing import Any

import email_message
import email_parser
from http import HTTPStatus
from urllib.parse import urlsplit

__all__ = ["HTTPResponse", "HTTPConnection", "HTTPException", "NotConnected", "UnknownProtocol",
           "UnknownTransferEncoding", "UnimplementedFileMode", "IncompleteRead", "InvalidURL",
           "ImproperConnectionState", "CannotSendRequest", "CannotSendHeader", "ResponseNotReady",
           "BadStatusLine", "LineTooLong", "RemoteDisconnected", "error", "responses"]

HTTP_PORT = 80
HTTPS_PORT = 443

CONTINUE = HTTPStatus.CONTINUE
SWITCHING_PROTOCOLS = HTTPStatus.SWITCHING_PROTOCOLS
PROCESSING = HTTPStatus.PROCESSING
EARLY_HINTS = HTTPStatus.EARLY_HINTS
OK = HTTPStatus.OK
CREATED = HTTPStatus.CREATED
ACCEPTED = HTTPStatus.ACCEPTED
NON_AUTHORITATIVE_INFORMATION = HTTPStatus.NON_AUTHORITATIVE_INFORMATION
NO_CONTENT = HTTPStatus.NO_CONTENT
RESET_CONTENT = HTTPStatus.RESET_CONTENT
PARTIAL_CONTENT = HTTPStatus.PARTIAL_CONTENT
MULTI_STATUS = HTTPStatus.MULTI_STATUS
ALREADY_REPORTED = HTTPStatus.ALREADY_REPORTED
IM_USED = HTTPStatus.IM_USED
MULTIPLE_CHOICES = HTTPStatus.MULTIPLE_CHOICES
MOVED_PERMANENTLY = HTTPStatus.MOVED_PERMANENTLY
FOUND = HTTPStatus.FOUND
SEE_OTHER = HTTPStatus.SEE_OTHER
NOT_MODIFIED = HTTPStatus.NOT_MODIFIED
USE_PROXY = HTTPStatus.USE_PROXY
TEMPORARY_REDIRECT = HTTPStatus.TEMPORARY_REDIRECT
PERMANENT_REDIRECT = HTTPStatus.PERMANENT_REDIRECT
BAD_REQUEST = HTTPStatus.BAD_REQUEST
UNAUTHORIZED = HTTPStatus.UNAUTHORIZED
PAYMENT_REQUIRED = HTTPStatus.PAYMENT_REQUIRED
FORBIDDEN = HTTPStatus.FORBIDDEN
NOT_FOUND = HTTPStatus.NOT_FOUND
METHOD_NOT_ALLOWED = HTTPStatus.METHOD_NOT_ALLOWED
NOT_ACCEPTABLE = HTTPStatus.NOT_ACCEPTABLE
PROXY_AUTHENTICATION_REQUIRED = HTTPStatus.PROXY_AUTHENTICATION_REQUIRED
REQUEST_TIMEOUT = HTTPStatus.REQUEST_TIMEOUT
CONFLICT = HTTPStatus.CONFLICT
GONE = HTTPStatus.GONE
LENGTH_REQUIRED = HTTPStatus.LENGTH_REQUIRED
PRECONDITION_FAILED = HTTPStatus.PRECONDITION_FAILED
CONTENT_TOO_LARGE = HTTPStatus.CONTENT_TOO_LARGE
REQUEST_ENTITY_TOO_LARGE = HTTPStatus.REQUEST_ENTITY_TOO_LARGE
URI_TOO_LONG = HTTPStatus.URI_TOO_LONG
REQUEST_URI_TOO_LONG = HTTPStatus.REQUEST_URI_TOO_LONG
UNSUPPORTED_MEDIA_TYPE = HTTPStatus.UNSUPPORTED_MEDIA_TYPE
RANGE_NOT_SATISFIABLE = HTTPStatus.RANGE_NOT_SATISFIABLE
REQUESTED_RANGE_NOT_SATISFIABLE = HTTPStatus.REQUESTED_RANGE_NOT_SATISFIABLE
EXPECTATION_FAILED = HTTPStatus.EXPECTATION_FAILED
IM_A_TEAPOT = HTTPStatus.IM_A_TEAPOT
MISDIRECTED_REQUEST = HTTPStatus.MISDIRECTED_REQUEST
UNPROCESSABLE_CONTENT = HTTPStatus.UNPROCESSABLE_CONTENT
UNPROCESSABLE_ENTITY = HTTPStatus.UNPROCESSABLE_ENTITY
LOCKED = HTTPStatus.LOCKED
FAILED_DEPENDENCY = HTTPStatus.FAILED_DEPENDENCY
TOO_EARLY = HTTPStatus.TOO_EARLY
UPGRADE_REQUIRED = HTTPStatus.UPGRADE_REQUIRED
PRECONDITION_REQUIRED = HTTPStatus.PRECONDITION_REQUIRED
TOO_MANY_REQUESTS = HTTPStatus.TOO_MANY_REQUESTS
REQUEST_HEADER_FIELDS_TOO_LARGE = HTTPStatus.REQUEST_HEADER_FIELDS_TOO_LARGE
UNAVAILABLE_FOR_LEGAL_REASONS = HTTPStatus.UNAVAILABLE_FOR_LEGAL_REASONS
INTERNAL_SERVER_ERROR = HTTPStatus.INTERNAL_SERVER_ERROR
NOT_IMPLEMENTED = HTTPStatus.NOT_IMPLEMENTED
BAD_GATEWAY = HTTPStatus.BAD_GATEWAY
SERVICE_UNAVAILABLE = HTTPStatus.SERVICE_UNAVAILABLE
GATEWAY_TIMEOUT = HTTPStatus.GATEWAY_TIMEOUT
HTTP_VERSION_NOT_SUPPORTED = HTTPStatus.HTTP_VERSION_NOT_SUPPORTED
VARIANT_ALSO_NEGOTIATES = HTTPStatus.VARIANT_ALSO_NEGOTIATES
INSUFFICIENT_STORAGE = HTTPStatus.INSUFFICIENT_STORAGE
LOOP_DETECTED = HTTPStatus.LOOP_DETECTED
NOT_EXTENDED = HTTPStatus.NOT_EXTENDED
NETWORK_AUTHENTICATION_REQUIRED = HTTPStatus.NETWORK_AUTHENTICATION_REQUIRED

responses: dict = {s: s.phrase for s in HTTPStatus}

_MAXLINE = 65536
_MAXHEADERS = 100

_TOKEN: Any = re.compile(r"[^:\s][^:\r\n]*")
_BADVALUE: Any = re.compile(r"\n(?![ \t])|\r(?![ \t\n])")
_CONTROL: Any = re.compile("[\x00-\x20\x7f]")
_BADMETHOD: Any = re.compile("[\x00-\x1f]")


class HTTPException(Exception):
    pass


class NotConnected(HTTPException):
    pass


class InvalidURL(HTTPException):
    pass


class UnknownProtocol(HTTPException):
    def __init__(self, version):
        super().__init__(version)
        self.version = version


class UnknownTransferEncoding(HTTPException):
    pass


class UnimplementedFileMode(HTTPException):
    pass


class IncompleteRead(HTTPException):
    def __init__(self, partial, expected=None):
        super().__init__(partial, expected)
        self.partial = partial
        self.expected = expected

    def __repr__(self):
        e = "" if self.expected is None else ", %i more expected" % self.expected
        return "IncompleteRead(%i bytes read%s)" % (len(self.partial), e)

    def __str__(self):
        return self.__repr__()


class ImproperConnectionState(HTTPException):
    pass


class CannotSendRequest(ImproperConnectionState):
    pass


class CannotSendHeader(ImproperConnectionState):
    pass


class ResponseNotReady(ImproperConnectionState):
    pass


class BadStatusLine(HTTPException):
    def __init__(self, line):
        if not line:
            line = repr(line)
        super().__init__(line)
        self.line = line


class LineTooLong(HTTPException):
    def __init__(self, line_type):
        super().__init__("got more than %d bytes when reading %s" % (_MAXLINE, line_type))


class RemoteDisconnected(BadStatusLine):
    """The other side closed the connection without an answer."""

    def __init__(self, line=""):
        super().__init__("")
        self.args = (line,)

    def __str__(self):
        return str(self.args[0])


error = HTTPException


class HTTPMessage(email_message.Message):
    def getallmatchingheaders(self, name: str) -> list:
        """The lines of every header of that name."""
        out: list = []
        for k, v in self.items():
            if k.lower() == name.lower():
                out.append("%s: %s" % (k, v))
        return out


def _header_lines(fp: Any) -> list:
    out: list = []
    while True:
        line = fp.readline(_MAXLINE + 1)
        if len(line) > _MAXLINE:
            raise LineTooLong("header line")
        out.append(line)
        if len(out) > _MAXHEADERS:
            raise HTTPException("got more than %d headers" % _MAXHEADERS)
        if line in (b"\r\n", b"\n", b""):
            return out


def parse_headers(fp: Any, _class: Any = HTTPMessage) -> Any:
    text = b"".join(_header_lines(fp)).decode("iso-8859-1")
    return email_parser.Parser(_class=_class).parsestr(text)


class HTTPResponse:
    """What came back. It reads like a binary file."""

    def __init__(self, sock: Any, debuglevel: Any = 0, method: Any = None, url: Any = None):
        self.fp: Any = sock.makefile("rb")
        self.debuglevel: Any = debuglevel
        self._method: Any = method
        self._url: Any = url
        self.headers: Any = None
        self.msg: Any = None
        self.version: Any = "UNKNOWN"
        self.status: Any = "UNKNOWN"
        self.reason: Any = "UNKNOWN"
        self.chunked: Any = "UNKNOWN"
        self.chunk_left: Any = "UNKNOWN"
        self.length: Any = "UNKNOWN"
        self.will_close: Any = "UNKNOWN"
        self._done: bool = False

    def _status_line(self) -> Any:
        raw = self.fp.readline(_MAXLINE + 1)
        if len(raw) > _MAXLINE:
            raise LineTooLong("status line")
        line: str = raw.decode("iso-8859-1")
        if self.debuglevel > 0:
            print("reply:", repr(line))
        if not line:
            raise RemoteDisconnected("Remote end closed connection without response")
        parts: list = line.split(None, 2)
        version: str = parts[0] if parts else ""
        code: str = parts[1] if len(parts) > 1 else ""
        reason: str = parts[2].strip() if len(parts) > 2 else ""
        if not version.startswith("HTTP/"):
            self._close_conn()
            raise BadStatusLine(line)
        try:
            status = int(code)
        except ValueError:
            raise BadStatusLine(line) from None
        if status < 100 or status > 999:
            raise BadStatusLine(line)
        return version, status, reason

    def begin(self) -> None:
        if self.headers is not None:
            return
        while True:
            version, status, reason = self._status_line()
            if status != 100:
                break
            skipped = _header_lines(self.fp)
            if self.debuglevel > 0:
                print("headers:", skipped)
        self.code = self.status = status
        self.reason = reason
        if version in ("HTTP/1.0", "HTTP/0.9"):
            self.version = 10
        elif version.startswith("HTTP/1."):
            self.version = 11
        else:
            raise UnknownProtocol(version)
        self.headers = self.msg = parse_headers(self.fp)
        if self.debuglevel > 0:
            for hdr, val in self.headers.items():
                print("header:", hdr + ":", val)
        coding: Any = self.headers.get("transfer-encoding")
        if coding and coding.lower() == "chunked":
            self.chunked = True
            self.chunk_left = None
        else:
            self.chunked = False
        self.will_close = self._check_close()
        self.length = None
        size: Any = self.headers.get("content-length")
        if size and not self.chunked:
            try:
                self.length = int(size)
                if self.length < 0:
                    self.length = None
            except ValueError:
                self.length = None
        if status == 204 or status == 304 or 100 <= status < 200 or self._method == "HEAD":
            self.length = 0
        if not self.will_close and not self.chunked and self.length is None:
            self.will_close = True

    def _check_close(self) -> bool:
        conn: Any = self.headers.get("connection")
        if self.version == 11:
            return bool(conn) and "close" in conn.lower()
        if self.headers.get("keep-alive"):
            return False
        if conn and "keep-alive" in conn.lower():
            return False
        proxy: Any = self.headers.get("proxy-connection")
        if proxy and "keep-alive" in proxy.lower():
            return False
        return True

    def _close_conn(self) -> None:
        fp: Any = self.fp
        self.fp = None
        fp.close()

    def close(self) -> None:
        self._done = True
        if self.fp is not None:
            self._close_conn()

    @property
    def closed(self) -> bool:
        return self._done

    def isclosed(self) -> bool:
        """Has everything been read?"""
        return self.fp is None

    def flush(self) -> None:
        pass

    def readable(self) -> bool:
        return True

    def writable(self) -> bool:
        return False

    def seekable(self) -> bool:
        return False

    def fileno(self) -> int:
        return self.fp.fileno()

    def _open(self) -> None:
        if self._done:
            raise ValueError("I/O operation on closed file.")

    # ---- the body

    def _chunk(self) -> Any:
        """Bytes left in this chunk, of the next one when it is used up; None at the end."""
        left: Any = self.chunk_left
        if not left:
            if left is not None:
                self._exact(2)
            line = self.fp.readline(_MAXLINE + 1)
            if len(line) > _MAXLINE:
                raise LineTooLong("chunk size")
            text: str = line.decode("latin-1")
            i = text.find(";")
            if i >= 0:
                text = text[:i]
            try:
                left = int(text, 16)
            except ValueError:
                self._close_conn()
                raise IncompleteRead(b"") from None
            if left == 0:
                self._trailer()
                self._close_conn()
                left = None
            self.chunk_left = left
        return left

    def _trailer(self) -> None:
        while True:
            line = self.fp.readline(_MAXLINE + 1)
            if len(line) > _MAXLINE:
                raise LineTooLong("trailer line")
            if not line or line in (b"\r\n", b"\n"):
                return

    def _exact(self, amt: int) -> bytes:
        data = self.fp.read(amt)
        if len(data) < amt:
            raise IncompleteRead(data, amt - len(data))
        return data

    def _read_chunked(self, amt: Any = None) -> bytes:
        got: list = []
        try:
            while True:
                left: Any = self._chunk()
                if left is None:
                    break
                if amt is not None and amt <= left:
                    got.append(self._exact(amt))
                    self.chunk_left = left - amt
                    break
                got.append(self._exact(left))
                if amt is not None:
                    amt -= left
                self.chunk_left = 0
        except IncompleteRead as e:
            raise IncompleteRead(b"".join(got)) from None
        return b"".join(got)

    def read(self, amt: Any = None) -> bytes:
        self._open()
        if self.fp is None:
            return b""
        if self._method == "HEAD":
            self._close_conn()
            return b""
        if amt is not None and amt < 0:
            amt = None
        if self.chunked:
            return self._read_chunked(amt)
        if amt is not None:
            if self.length is not None and amt > self.length:
                amt = self.length
            s = self.fp.read(amt)
            if not s and amt:
                self._close_conn()
            elif self.length is not None:
                self.length -= len(s)
                if not self.length:
                    self._close_conn()
            return s
        if self.length is None:
            s = self.fp.read()
        else:
            try:
                s = self._exact(self.length)
            except IncompleteRead:
                self._close_conn()
                raise
            self.length = 0
        self._close_conn()
        return s

    def readinto(self, b: Any) -> int:
        data = self.read(len(b))
        b[:len(data)] = data
        return len(data)

    def read1(self, n: Any = -1) -> bytes:
        self._open()
        if self.fp is None or self._method == "HEAD":
            return b""
        if self.chunked:
            left: Any = self._chunk()
            if left is None or n == 0:
                return b""
            if n < 0 or n > left:
                n = left
            got = self.fp.read1(n)
            self.chunk_left = left - len(got)
            if not got:
                raise IncompleteRead(b"")
            return got
        if self.length is not None and (n < 0 or n > self.length):
            n = self.length
        got = self.fp.read1(n)
        if not got and n:
            self._close_conn()
        elif self.length is not None:
            self.length -= len(got)
            if not self.length:
                self._close_conn()
        return got

    def peek(self, n: Any = -1) -> bytes:
        if self.fp is None or self._method == "HEAD":
            return b""
        if self.chunked:
            left: Any = self._chunk()
            if left is None:
                return b""
            return self.fp.peek(left)[:left]
        return self.fp.peek(n)

    def readline(self, limit: Any = -1) -> bytes:
        self._open()
        if self.fp is None or self._method == "HEAD":
            return b""
        if self.chunked:
            out = b""
            while limit < 0 or len(out) < limit:
                left: Any = self._chunk()
                if left is None:
                    break
                n: int = left
                if limit >= 0 and n > limit - len(out):
                    n = limit - len(out)
                got = self.fp.readline(n)
                if not got:
                    break
                self.chunk_left = left - len(got)
                out += got
                if out.endswith(b"\n"):
                    break
            return out
        if self.length is not None and (limit < 0 or limit > self.length):
            limit = self.length
        got = self.fp.readline(limit)
        if not got and limit:
            self._close_conn()
        elif self.length is not None:
            self.length -= len(got)
            if not self.length:
                self._close_conn()
        return got

    def readlines(self, hint: Any = -1) -> list:
        out: list = []
        while True:
            line = self.readline()
            if not line:
                return out
            out.append(line)

    def __iter__(self) -> Any:
        return self

    def __next__(self) -> bytes:
        line = self.readline()
        if not line:
            raise StopIteration
        return line

    def __enter__(self) -> Any:
        return self

    def __exit__(self, *exc: Any) -> None:
        self.close()

    # ---- the headers

    def getheader(self, name: str, default: Any = None) -> Any:
        if self.headers is None:
            raise ResponseNotReady()
        got: Any = self.headers.get_all(name)
        if got is None:
            if isinstance(default, str) or not hasattr(default, "__iter__"):
                return default
            return ", ".join(default)
        return ", ".join(got)

    def getheaders(self) -> list:
        if self.headers is None:
            raise ResponseNotReady()
        return self.headers.items()

    def info(self) -> Any:
        return self.headers

    def geturl(self) -> Any:
        return self._url

    def getcode(self) -> Any:
        return self.status


_IDLE = "Idle"
_STARTED = "Request-started"
_SENT = "Request-sent"


def _as_bytes(data: Any, name: str = "data") -> bytes:
    if isinstance(data, str):
        try:
            return data.encode("latin-1")
        except UnicodeEncodeError as err:
            raise UnicodeEncodeError(
                err.encoding, err.object, err.start, err.end,
                "%s (%.20r) is not valid Latin-1. Use %s.encode('utf-8') if you want to send "
                "it encoded in UTF-8." % (name.title(), data[err.start:err.end], name)) from None
    return bytes(data)


class HTTPConnection:
    _http_vsn = 11
    _http_vsn_str = "HTTP/1.1"
    response_class: Any = HTTPResponse
    default_port = HTTP_PORT
    auto_open = 1
    debuglevel = 0

    def __init__(self, host: Any, port: Any = None, timeout: Any = -1, source_address: Any = None,
                 blocksize: Any = 8192):
        if timeout == -1:
            timeout = socket.getdefaulttimeout()
        self.timeout: Any = timeout
        self.source_address: Any = source_address
        self.blocksize: Any = blocksize
        self.sock: Any = None
        self._buffer: list = []
        self._response: Any = None
        self._state: str = _IDLE
        self._method: Any = None
        self._tunnel_host: Any = None
        self._tunnel_port: Any = None
        self._tunnel_headers: dict = {}
        self._length_known: bool = False
        self.host: Any = None
        self.port: Any = None
        self.host, self.port = self._hostport(host, port)
        self._check_host(self.host)

    def _hostport(self, host: Any, port: Any) -> Any:
        if port is None:
            i = host.rfind(":")
            j = host.rfind("]")
            if i > j:
                try:
                    port = int(host[i + 1:])
                except ValueError:
                    if host[i + 1:] == "":
                        port = self.default_port
                    else:
                        raise InvalidURL("nonnumeric port: '%s'" % host[i + 1:]) from None
                host = host[:i]
            else:
                port = self.default_port
        if host and host[0] == "[" and host[-1] == "]":
            host = host[1:-1]
        return (host, port)

    def _check_host(self, host: Any) -> None:
        m = _CONTROL.search(host)
        if m:
            raise InvalidURL("URL can't contain control characters. %r (found at least %r)"
                             % (host, m.group()))

    def set_debuglevel(self, level: Any) -> None:
        self.debuglevel = level

    def set_tunnel(self, host: Any, port: Any = None, headers: Any = None) -> None:
        if self.sock is not None:
            raise RuntimeError("Can't set up tunnel for established connection")
        self._tunnel_host, self._tunnel_port = self._hostport(host, port)
        self._tunnel_headers = dict(headers) if headers else {}
        if not any([h.lower() == "host" for h in self._tunnel_headers]):
            self._tunnel_headers["Host"] = "%s:%d" % (self._tunnel_host, self._tunnel_port)

    def _tunnel(self) -> None:
        text = "CONNECT %s:%d %s\r\n" % (self._tunnel_host, self._tunnel_port, self._http_vsn_str)
        for k, v in self._tunnel_headers.items():
            text += "%s: %s\r\n" % (k, v)
        self.sock.sendall((text + "\r\n").encode("latin-1"))
        r: Any = self.response_class(self.sock, method="CONNECT")
        version, code, reason = r._status_line()
        parse_headers(r.fp)
        r.close()
        if code != 200:
            self.close()
            raise OSError("Tunnel connection failed: %d %s" % (code, reason))

    def connect(self) -> None:
        self.sock = socket.create_connection((self.host, self.port), self.timeout, self.source_address)
        self.sock.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
        if self._tunnel_host:
            self._tunnel()

    def close(self) -> None:
        self._state = _IDLE
        sock: Any = self.sock
        if sock is not None:
            self.sock = None
            sock.close()
        r: Any = self._response
        if r is not None:
            self._response = None
            r.close()

    def send(self, data: Any) -> None:
        if self.sock is None:
            if not self.auto_open:
                raise NotConnected()
            self.connect()
        if self.debuglevel > 0:
            print("send:", repr(data))
        if isinstance(data, (bytes, bytearray, memoryview)):
            self.sock.sendall(data)
            return
        if hasattr(data, "read"):
            while True:
                block = data.read(self.blocksize)
                if not block:
                    return
                if isinstance(block, str):
                    block = block.encode("iso-8859-1")
                self.sock.sendall(block)
        if isinstance(data, str) or not hasattr(data, "__iter__"):
            raise TypeError("data should be a bytes-like object or an iterable, got %r" % type(data))
        for d in data:
            self.sock.sendall(d)

    def putrequest(self, method: str, url: Any, skip_host: Any = False,
                   skip_accept_encoding: Any = False) -> None:
        if self._response is not None and self._response.isclosed():
            self._response = None
        if self._state != _IDLE:
            raise CannotSendRequest(self._state)
        self._state = _STARTED
        self._method = method
        m = _BADMETHOD.search(method)
        if m:
            raise ValueError("method can't contain control characters. %r (found at least %r)"
                             % (method, m.group()))
        url = url or "/"
        m = _CONTROL.search(url)
        if m:
            raise InvalidURL("URL can't contain control characters. %r (found at least %r)"
                             % (url, m.group()))
        self._buffer.append(("%s %s %s" % (method, url, self._http_vsn_str)).encode("ascii"))
        if self._http_vsn == 11:
            if not skip_host:
                netloc = ""
                if url.startswith("http"):
                    netloc = urlsplit(url).netloc
                if netloc:
                    self.putheader("Host", netloc)
                else:
                    host: str = self.host
                    port: Any = self.port
                    if self._tunnel_host:
                        host = self._tunnel_host
                        port = self._tunnel_port
                    if ":" in host:
                        host = "[" + host + "]"
                    if port == self.default_port:
                        self.putheader("Host", host)
                    else:
                        self.putheader("Host", "%s:%s" % (host, port))
            if not skip_accept_encoding:
                self.putheader("Accept-Encoding", "identity")

    def putheader(self, header: Any, *values: Any) -> None:
        if self._state != _STARTED:
            raise CannotSendHeader()
        name: str = header.decode("latin-1") if isinstance(header, bytes) else header
        if not _TOKEN.fullmatch(name):
            raise ValueError("Invalid header name %r" % name.encode("latin-1"))
        rows: list = []
        for v in values:
            if isinstance(v, bytes):
                row = v
            else:
                row = str(v).encode("latin-1")
            if _BADVALUE.search(row.decode("latin-1")):
                raise ValueError("Invalid header value %r" % row)
            rows.append(row)
        self._buffer.append(name.encode("ascii") + b": " + b"\r\n\t".join(rows))

    def endheaders(self, message_body: Any = None, *, encode_chunked: Any = False) -> None:
        if self._state != _STARTED:
            raise CannotSendHeader()
        self._state = _SENT
        self._buffer.append(b"")
        self._buffer.append(b"")
        self.send(b"\r\n".join(self._buffer))
        self._buffer = []
        if message_body is None:
            return
        pieces: Any
        if hasattr(message_body, "read"):
            pieces = self._blocks(message_body)
        elif isinstance(message_body, (bytes, bytearray, memoryview)):
            pieces = (message_body,)
        elif hasattr(message_body, "__iter__") and not isinstance(message_body, str):
            pieces = message_body
        else:
            raise TypeError("message_body should be a bytes-like object or an iterable, got %r"
                            % type(message_body))
        for piece in pieces:
            if not piece:
                continue
            if encode_chunked and self._http_vsn == 11:
                piece = ("%X\r\n" % len(piece)).encode("ascii") + piece + b"\r\n"
            self.send(piece)
        if encode_chunked and self._http_vsn == 11:
            self.send(b"0\r\n\r\n")

    def _blocks(self, f: Any) -> Any:
        while True:
            block = f.read(self.blocksize)
            if not block:
                return
            if isinstance(block, str):
                block = block.encode("iso-8859-1")
            yield block

    def request(self, method: str, url: Any, body: Any = None, headers: Any = {}, *,
                encode_chunked: Any = False) -> None:
        given: list = [k.lower() for k in headers]
        self.putrequest(method, url, "host" in given, "accept-encoding" in given)
        if "content-length" not in given:
            if "transfer-encoding" not in given:
                encode_chunked = False
                size: Any = self._size(body, method)
                if size is None:
                    if body is not None:
                        encode_chunked = True
                        self.putheader("Transfer-Encoding", "chunked")
                else:
                    self.putheader("Content-Length", str(size))
        else:
            encode_chunked = False
        for k, v in headers.items():
            self.putheader(k, v)
        if isinstance(body, str):
            body = _as_bytes(body, "body")
        self.endheaders(body, encode_chunked=encode_chunked)

    def _size(self, body: Any, method: str) -> Any:
        if body is None:
            return 0 if method.upper() in ("PATCH", "POST", "PUT") else None
        if hasattr(body, "read"):
            return None
        if isinstance(body, (bytes, bytearray, memoryview, str)):
            return len(body)
        return None

    def getresponse(self) -> Any:
        if self._response is not None and self._response.isclosed():
            self._response = None
        if self._state != _SENT or self._response is not None:
            raise ResponseNotReady(self._state)
        r: Any
        if self.debuglevel > 0:
            r = self.response_class(self.sock, self.debuglevel, method=self._method)
        else:
            r = self.response_class(self.sock, method=self._method)
        try:
            try:
                r.begin()
            except ConnectionError:
                self.close()
                raise
            self._state = _IDLE
            if r.will_close:
                self.close()
            else:
                self._response = r
            return r
        except:
            r.close()
            raise
