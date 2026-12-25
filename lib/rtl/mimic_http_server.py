# SPDX-License-Identifier: 0BSD
# http.server: an HTTP server for tests and small jobs. ThreadingHTTPServer
# needs a program built with --threadsafe; there is no HTTPSServer.
import html
import io
import mimetypes
import os
import socket
import socketserver
import sys
import time
from typing import Any
import urllib.parse

import email_utils
import http_client
from http import HTTPStatus

__version__ = "0.6"

__all__ = ["HTTPServer", "ThreadingHTTPServer", "BaseHTTPRequestHandler", "SimpleHTTPRequestHandler"]

DEFAULT_ERROR_MESSAGE = """<!DOCTYPE html>
<html lang="en">
<head><meta charset="utf-8"><title>Error %(code)d</title></head>
<body>
<h1>%(message)s</h1>
<p>Error code: %(code)d</p>
<p>%(explain)s.</p>
</body>
</html>
"""

DEFAULT_ERROR_CONTENT_TYPE = "text/html;charset=utf-8"

_LONGEST = 65536


class HTTPServer(socketserver.TCPServer):
    allow_reuse_address: Any = True

    def server_bind(self) -> None:
        socketserver.TCPServer.server_bind(self)
        host: Any = self.server_address[0]
        self.server_name: Any = socket.getfqdn(host)
        self.server_port: Any = self.server_address[1]


class ThreadingHTTPServer(socketserver.ThreadingMixIn, HTTPServer):
    daemon_threads = True


class BaseHTTPRequestHandler(socketserver.StreamRequestHandler):
    sys_version: Any = "Python/" + sys.version.split()[0]
    server_version: Any = "BaseHTTP/" + __version__
    error_message_format: Any = DEFAULT_ERROR_MESSAGE
    error_content_type: Any = DEFAULT_ERROR_CONTENT_TYPE
    default_request_version: Any = "HTTP/0.9"
    protocol_version: Any = "HTTP/1.0"
    MessageClass: Any = http_client.HTTPMessage
    weekdayname: Any = ["Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun"]
    monthname: Any = [None, "Jan", "Feb", "Mar", "Apr", "May", "Jun",
                      "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"]
    responses: Any = {v: (v.phrase, v.description) for v in HTTPStatus}

    def setup(self) -> None:
        self.raw_requestline: Any = b""
        self.requestline: Any = ""
        self.command: Any = None
        self.path: Any = ""
        self.request_version: Any = self.default_request_version
        self.headers: Any = {}
        self.close_connection: Any = True
        self._headers_buffer: Any = []
        super().setup()

    # ---- reading a request

    def parse_request(self) -> bool:
        """The request line and the headers; False when an error went out already."""
        self.command = None
        self.request_version = self.default_request_version
        self.close_connection = True
        line: str = self.raw_requestline.decode("iso-8859-1").rstrip("\r\n")
        self.requestline = line
        words: list = line.split()
        if len(words) == 0:
            return False
        if len(words) >= 3:
            version: str = words[-1]
            number = self._version(version)
            if number is None:
                self.send_error(HTTPStatus.BAD_REQUEST, "Bad request version (%r)" % version)
                return False
            if number >= (1, 1) and self.protocol_version >= "HTTP/1.1":
                self.close_connection = False
            if number >= (2, 0):
                self.send_error(HTTPStatus.HTTP_VERSION_NOT_SUPPORTED,
                                "Invalid HTTP version (%s)" % version[5:])
                return False
            self.request_version = version
        if not 2 <= len(words) <= 3:
            self.send_error(HTTPStatus.BAD_REQUEST, "Bad request syntax (%r)" % line)
            return False
        self.command = words[0]
        self.path = words[1]
        if len(words) == 2:
            self.close_connection = True
            if self.command != "GET":
                self.send_error(HTTPStatus.BAD_REQUEST, "Bad HTTP/0.9 request type (%r)" % self.command)
                return False
        if self.path.startswith("//"):
            # one slash: //host would be another server in a Location header
            self.path = "/" + self.path.lstrip("/")
        if len(words) == 2:
            return True
        try:
            self.headers = http_client.parse_headers(self.rfile, _class=self.MessageClass)
        except http_client.LineTooLong as err:
            self.send_error(HTTPStatus.REQUEST_HEADER_FIELDS_TOO_LARGE, "Line too long", str(err))
            return False
        except http_client.HTTPException as err:
            self.send_error(HTTPStatus.REQUEST_HEADER_FIELDS_TOO_LARGE, "Too many headers", str(err))
            return False
        conn: str = self.headers.get("Connection", "")
        if conn.lower() == "close":
            self.close_connection = True
        elif conn.lower() == "keep-alive" and self.protocol_version >= "HTTP/1.1":
            self.close_connection = False
        expect: str = self.headers.get("Expect", "")
        if (expect.lower() == "100-continue" and self.protocol_version >= "HTTP/1.1"
                and self.request_version >= "HTTP/1.1"):
            if not self.handle_expect_100():
                return False
        return True

    def _version(self, text: str) -> Any:
        if not text.startswith("HTTP/"):
            return None
        parts: list = text[5:].split(".")
        if len(parts) != 2:
            return None
        for p in parts:
            if not p.isdigit() or len(p) > 10:
                return None
        return (int(parts[0]), int(parts[1]))

    def handle_expect_100(self) -> bool:
        self.send_response_only(HTTPStatus.CONTINUE)
        self.end_headers()
        return True

    def handle_one_request(self) -> None:
        me: Any = self
        try:
            self.raw_requestline = self.rfile.readline(_LONGEST + 1)
            if len(self.raw_requestline) > _LONGEST:
                self.requestline = ""
                self.request_version = ""
                self.command = ""
                self.send_error(HTTPStatus.REQUEST_URI_TOO_LONG)
                return
            if not self.raw_requestline:
                self.close_connection = True
                return
            if not self.parse_request():
                return
            name = "do_" + self.command
            if not hasattr(me, name):
                self.send_error(HTTPStatus.NOT_IMPLEMENTED, "Unsupported method (%r)" % self.command)
                return
            method: Any = getattr(me, name)
            method()
            self.wfile.flush()
        except TimeoutError as e:
            self.log_error("Request timed out: %r", e)
            self.close_connection = True

    def handle(self) -> None:
        self.close_connection = True
        self.handle_one_request()
        while not self.close_connection:
            self.handle_one_request()

    # ---- answering it

    def send_error(self, code: Any, message: Any = None, explain: Any = None) -> None:
        short: Any = "???"
        long: Any = "???"
        if code in self.responses:
            pair: Any = self.responses[code]
            short = pair[0]
            long = pair[1]
        if message is None:
            message = short
        if explain is None:
            explain = long
        self.log_error("code %d, message %s", code, message)
        self.send_response(code, message)
        self.send_header("Connection", "close")
        body: Any = None
        if code >= 200 and code not in (204, 205, 304):
            text: str = self.error_message_format % {
                "code": code, "message": html.escape(message, quote=False),
                "explain": html.escape(explain, quote=False)}
            body = text.encode("UTF-8", "replace")
            self.send_header("Content-Type", self.error_content_type)
            self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        if self.command != "HEAD" and body:
            self.wfile.write(body)

    def send_response(self, code: Any, message: Any = None) -> None:
        self.log_request(code)
        self.send_response_only(code, message)
        self.send_header("Server", self.version_string())
        self.send_header("Date", self.date_time_string())

    def send_response_only(self, code: Any, message: Any = None) -> None:
        if self.request_version == "HTTP/0.9":
            return
        if message is None:
            message = self.responses[code][0] if code in self.responses else ""
        self._headers_buffer.append(
            ("%s %d %s\r\n" % (self.protocol_version, code, message)).encode("latin-1", "strict"))

    def send_header(self, keyword: str, value: Any) -> None:
        if self.request_version != "HTTP/0.9":
            self._headers_buffer.append(("%s: %s\r\n" % (keyword, value)).encode("latin-1", "strict"))
        if keyword.lower() == "connection":
            how: str = str(value).lower()
            if how == "close":
                self.close_connection = True
            elif how == "keep-alive":
                self.close_connection = False

    def end_headers(self) -> None:
        if self.request_version != "HTTP/0.9":
            self._headers_buffer.append(b"\r\n")
            self.flush_headers()

    def flush_headers(self) -> None:
        if self._headers_buffer:
            self.wfile.write(b"".join(self._headers_buffer))
            self._headers_buffer = []

    # ---- the log

    def log_request(self, code: Any = "-", size: Any = "-") -> None:
        if isinstance(code, HTTPStatus):
            code = code.value
        self.log_message('"%s" %s %s', self.requestline, str(code), str(size))

    def log_error(self, format: str, *args: Any) -> None:
        self.log_message(format, *args)

    def log_message(self, format: str, *args: Any) -> None:
        text: str = format % args
        shown = ""
        for c in text:
            if c == "\\":
                shown += "\\\\"
            elif c < " " or "\x7f" <= c < "\xa0":
                shown += "\\x%02x" % ord(c)
            else:
                shown += c
        sys.stderr.write("%s - - [%s] %s\n" % (self.address_string(), self.log_date_time_string(), shown))

    def version_string(self) -> str:
        return self.server_version + " " + self.sys_version

    def date_time_string(self, timestamp: Any = None) -> str:
        if timestamp is None:
            timestamp = time.time()
        return email_utils.formatdate(timestamp, usegmt=True)

    def log_date_time_string(self) -> str:
        t: Any = time.localtime(time.time())
        return "%02d/%3s/%04d %02d:%02d:%02d" % (t[2], self.monthname[t[1]], t[0], t[3], t[4], t[5])

    def address_string(self) -> str:
        return self.client_address[0]


class SimpleHTTPRequestHandler(BaseHTTPRequestHandler):
    """GET and HEAD for the files below a directory."""
    server_version: Any = "SimpleHTTP/" + __version__
    index_pages: Any = ("index.html", "index.htm")
    extensions_map: Any = {".gz": "application/gzip", ".Z": "application/octet-stream",
                           ".bz2": "application/x-bzip2", ".xz": "application/x-xz"}

    def __init__(self, request: Any, client_address: Any, server: Any, *, directory: Any = None):
        self.directory: Any = os.getcwd() if directory is None else os.fspath(directory)
        super().__init__(request, client_address, server)

    def do_GET(self) -> None:
        f: Any = self.send_head()
        if f:
            try:
                self.copyfile(f, self.wfile)
            finally:
                f.close()

    def do_HEAD(self) -> None:
        f: Any = self.send_head()
        if f:
            f.close()

    def send_head(self) -> Any:
        path: str = self.translate_path(self.path)
        if os.path.isdir(path):
            parts: Any = urllib.parse.urlsplit(self.path)
            if not parts.path.endswith("/"):
                self.send_response(HTTPStatus.MOVED_PERMANENTLY)
                self.send_header("Location", urllib.parse.urlunsplit(
                    (parts[0], parts[1], parts[2] + "/", parts[3], parts[4])))
                self.send_header("Content-Length", "0")
                self.end_headers()
                return None
            found = ""
            for name in self.index_pages:
                if os.path.isfile(os.path.join(path, name)):
                    found = os.path.join(path, name)
                    break
            if not found:
                return self.list_directory(path)
            path = found
        ctype: Any = self.guess_type(path)
        f: Any = None
        if not path.endswith("/"):
            try:
                f = open(path, "rb")
            except OSError:
                f = None
        if f is None:
            self.send_error(HTTPStatus.NOT_FOUND, "File not found")
            return None
        try:
            st: Any = os.fstat(f.fileno())
            if "If-Modified-Since" in self.headers and "If-None-Match" not in self.headers:
                if self._unchanged(self.headers["If-Modified-Since"], st.st_mtime):
                    self.send_response(HTTPStatus.NOT_MODIFIED)
                    self.end_headers()
                    f.close()
                    return None
            self.send_response(HTTPStatus.OK)
            self.send_header("Content-type", ctype)
            self.send_header("Content-Length", str(st.st_size))
            self.send_header("Last-Modified", self.date_time_string(st.st_mtime))
            self.end_headers()
            return f
        except:
            f.close()
            raise

    def _unchanged(self, since: str, mtime: float) -> bool:
        t: Any = email_utils.parsedate_tz(since)
        if t is None:
            return False
        try:
            return int(mtime) <= email_utils.mktime_tz(t)
        except (ValueError, OverflowError):
            return False

    def list_directory(self, path: str) -> Any:
        try:
            names: list = os.listdir(path)
        except OSError:
            self.send_error(HTTPStatus.NOT_FOUND, "No permission to list directory")
            return None
        names.sort(key=str.lower)
        shown: str = self.path.split("#", 1)[0].split("?", 1)[0]
        title = "Directory listing for " + html.escape(
            urllib.parse.unquote(shown, errors="surrogatepass"), quote=False)
        rows: list = ["<!DOCTYPE html>", '<html lang="en">',
                      '<head><meta charset="utf-8"><title>%s</title></head>' % title,
                      "<body>", "<h1>%s</h1>" % title, "<ul>"]
        for name in names:
            full: str = os.path.join(path, name)
            label: str = name
            link: str = name
            if os.path.isdir(full):
                label = name + "/"
                link = name + "/"
            if os.path.islink(full):
                label = name + "@"
            rows.append('<li><a href="%s">%s</a></li>' % (
                urllib.parse.quote(link, errors="surrogatepass"), html.escape(label, quote=False)))
        rows += ["</ul>", "</body>", "</html>", ""]
        page = "\n".join(rows).encode("utf-8", "surrogateescape")
        self.send_response(HTTPStatus.OK)
        self.send_header("Content-type", "text/html; charset=utf-8")
        self.send_header("Content-Length", str(len(page)))
        self.end_headers()
        return io.BytesIO(page)

    def translate_path(self, path: str) -> str:
        """The file a URL path stands for, never outside the directory."""
        plain: str = path.split("#", 1)[0].split("?", 1)[0]
        slash = plain.rstrip().endswith("/")
        plain = urllib.parse.unquote(plain, errors="surrogatepass")
        out: str = self.directory
        kept: list = []
        for word in plain.split("/"):
            if word == "" or word == ".":
                continue
            if word == "..":
                if kept:
                    kept.pop()
                continue
            kept.append(word)
        for word in kept:
            out = os.path.join(out, word)
        if slash:
            out += "/"
        return out

    def copyfile(self, source: Any, outputfile: Any) -> None:
        while True:
            block = source.read(65536)
            if not block:
                return
            outputfile.write(block)

    def guess_type(self, path: Any) -> Any:
        ext: str = os.path.splitext(path)[1]
        if ext in self.extensions_map:
            return self.extensions_map[ext]
        if ext.lower() in self.extensions_map:
            return self.extensions_map[ext.lower()]
        guess: Any = mimetypes.guess_type(path)[0]
        return guess if guess else "application/octet-stream"
