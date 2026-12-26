# SPDX-License-Identifier: 0BSD
"""wsgiref.handlers: run a WSGI application and write its answer (PEP 3333)."""
from typing import Any
import os
import sys
import time
from wsgiref_headers import Headers
from wsgiref_util import FileWrapper, guess_scheme, is_hop_by_hop

__all__ = ["BaseHandler", "SimpleHandler", "BaseCGIHandler", "CGIHandler",
           "IISCGIHandler", "read_environ", "format_date_time"]

_DAYS = ("Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun")
_MONTHS = ("", "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec")


def format_date_time(timestamp: float) -> str:
    t = time.gmtime(timestamp)
    return "%s, %02d %3s %4d %02d:%02d:%02d GMT" % (
        _DAYS[t.tm_wday], t.tm_mday, _MONTHS[t.tm_mon], t.tm_year, t.tm_hour, t.tm_min, t.tm_sec)


def read_environ() -> dict:
    """os.environ, its request variables re-read as latin-1 as PEP 3333 asks."""
    out: dict = {}
    for k, v in os.environ.items():
        if k in ("SCRIPT_NAME", "PATH_INFO", "QUERY_STRING", "REQUEST_METHOD", "AUTH_TYPE",
                 "CONTENT_TYPE", "CONTENT_LENGTH", "REMOTE_IDENT", "REMOTE_USER",
                 "PATH_TRANSLATED", "HTTPS") or k.startswith("HTTP_") or \
           k.startswith("SSL_") or k.startswith("REDIRECT_"):
            v = v.encode("utf-8", "surrogateescape").decode("iso-8859-1")
        out[k] = v
    return out


class BaseHandler:
    """Runs one application for one request. Subclasses say where the output goes."""

    wsgi_version: Any = (1, 0)
    wsgi_multithread: Any = True
    wsgi_multiprocess: Any = True
    wsgi_run_once: Any = False

    origin_server: Any = True          # answers a client itself, not through a server
    http_version: Any = "1.0"
    server_software: Any = None

    os_environ: Any = read_environ()

    wsgi_file_wrapper: Any = FileWrapper
    headers_class: Any = Headers

    traceback_limit: Any = None
    error_status: Any = "500 Internal Server Error"
    error_headers: Any = [("Content-Type", "text/plain")]
    error_body: Any = b"A server error occurred.  Please contact the administrator."

    status: Any = None
    result: Any = None
    headers_sent: Any = False
    headers: Any = None
    bytes_sent: Any = 0
    environ: Any = None

    def run(self, application: Any):
        me: Any = self
        try:
            me.setup_environ()
            start: Any = me.start_response
            self.result = application(self.environ, start)
            me.finish_response()
        except (ConnectionAbortedError, BrokenPipeError, ConnectionResetError):
            return                     # the client went away
        except:
            try:
                me.handle_error()
            except:
                me.close()             # nothing more can be sent
                raise

    def setup_environ(self):
        me: Any = self
        env: Any = dict(self.os_environ)
        self.environ = env
        me.add_cgi_vars()
        env["wsgi.input"] = me.get_stdin()
        env["wsgi.errors"] = me.get_stderr()
        env["wsgi.version"] = self.wsgi_version
        env["wsgi.run_once"] = self.wsgi_run_once
        env["wsgi.url_scheme"] = me.get_scheme()
        env["wsgi.multithread"] = self.wsgi_multithread
        env["wsgi.multiprocess"] = self.wsgi_multiprocess
        if self.wsgi_file_wrapper is not None:
            env["wsgi.file_wrapper"] = self.wsgi_file_wrapper
        if self.origin_server and self.server_software:
            env.setdefault("SERVER_SOFTWARE", self.server_software)

    def finish_response(self):
        me: Any = self
        try:
            if not me.result_is_file() or not me.sendfile():
                for data in self.result:
                    me.write(data)
                me.finish_content()
        except:
            if hasattr(self.result, "close"):
                self.result.close()
            raise
        else:
            me.close()

    def get_scheme(self) -> str:
        return guess_scheme(self.environ)

    def set_content_length(self):
        blocks: Any = None
        try:
            blocks = len(self.result)
        except (TypeError, AttributeError, NotImplementedError):
            return
        if blocks == 1:
            self.headers["Content-Length"] = str(self.bytes_sent)

    def cleanup_headers(self):
        if "Content-Length" not in self.headers:
            me: Any = self
            me.set_content_length()

    def start_response(self, status: Any, headers: Any, exc_info: Any = None) -> Any:
        if exc_info:
            try:
                if self.headers_sent:
                    raise exc_info[1]
            finally:
                exc_info = None
        elif self.headers is not None:
            raise AssertionError("Headers already set!")
        self.status = status
        made: Any = self.headers_class
        self.headers = made(headers)
        if type(status) is not str:
            raise AssertionError("Status must be of type str (got " + repr(status) + ")")
        if len(status) < 4:
            raise AssertionError("Status must be at least 4 characters")
        if not status[:3].isdigit():
            raise AssertionError("Status message must begin w/3-digit code")
        if status[3] != " ":
            raise AssertionError("Status message must have a space after code")
        for name, val in headers:
            if is_hop_by_hop(name):
                raise AssertionError("Hop-by-hop header, '" + name + ": " + val + "', not allowed")
        return self.write

    def send_preamble(self):
        me: Any = self
        if self.origin_server:
            if me.client_is_modern():
                line = "HTTP/" + str(self.http_version) + " " + str(self.status) + "\r\n"
                me._write(line.encode("iso-8859-1"))
                if "Date" not in self.headers:
                    me._write(("Date: " + format_date_time(time.time()) + "\r\n").encode("iso-8859-1"))
                if self.server_software and "Server" not in self.headers:
                    me._write(("Server: " + str(self.server_software) + "\r\n").encode("iso-8859-1"))
        else:
            me._write(("Status: " + str(self.status) + "\r\n").encode("iso-8859-1"))

    def write(self, data: Any):
        me: Any = self
        if type(data) is not bytes:
            raise AssertionError("write() argument must be a bytes instance")
        if not self.status:
            raise AssertionError("write() before start_response()")
        if not self.headers_sent:
            self.bytes_sent = len(data)        # set_content_length looks at it
            me.send_headers()
        else:
            self.bytes_sent += len(data)
        me._write(data)
        me._flush()

    def sendfile(self) -> Any:
        """A subclass may send self.result, a file wrapper, in its own way."""
        return False

    def finish_content(self):
        me: Any = self
        if not self.headers_sent:
            self.headers.setdefault("Content-Length", "0")
            me.send_headers()

    def close(self):
        try:
            if hasattr(self.result, "close"):
                self.result.close()
        finally:
            self.result = None
            self.headers = None
            self.status = None
            self.environ = None
            self.bytes_sent = 0
            self.headers_sent = False

    def send_headers(self):
        me: Any = self
        me.cleanup_headers()
        self.headers_sent = True
        if not self.origin_server or me.client_is_modern():
            me.send_preamble()
            me._write(bytes(self.headers))

    def result_is_file(self) -> bool:
        wrapper: Any = self.wsgi_file_wrapper
        return wrapper is not None and isinstance(self.result, FileWrapper)

    def client_is_modern(self) -> bool:
        return str(self.environ["SERVER_PROTOCOL"]).upper() != "HTTP/0.9"

    def log_exception(self, exc_info: Any):
        me: Any = self
        try:
            from traceback import print_exception
            err: Any = me.get_stderr()
            print_exception(exc_info[0], exc_info[1], exc_info[2], self.traceback_limit, err)
            err.flush()
        finally:
            exc_info = None

    def handle_error(self):
        me: Any = self
        me.log_exception(sys.exc_info())
        if not self.headers_sent:
            start: Any = me.start_response
            self.result = me.error_output(self.environ, start)
            me.finish_response()

    def error_output(self, environ: Any, start_response: Any) -> Any:
        start_response(self.error_status, self.error_headers[:], sys.exc_info())
        return [self.error_body]

    def _write(self, data: Any):
        raise NotImplementedError

    def _flush(self):
        raise NotImplementedError

    def get_stdin(self) -> Any:
        raise NotImplementedError

    def get_stderr(self) -> Any:
        raise NotImplementedError

    def add_cgi_vars(self):
        raise NotImplementedError


class SimpleHandler(BaseHandler):
    """A handler over given streams and a given environment."""

    def __init__(self, stdin: Any, stdout: Any, stderr: Any, environ: Any,
                 multithread: Any = True, multiprocess: Any = False):
        self.stdin: Any = stdin
        self.stdout: Any = stdout
        self.stderr: Any = stderr
        self.base_env: Any = environ
        self.wsgi_multithread = multithread
        self.wsgi_multiprocess = multiprocess

    def get_stdin(self) -> Any:
        return self.stdin

    def get_stderr(self) -> Any:
        return self.stderr

    def add_cgi_vars(self):
        self.environ.update(self.base_env)

    def _write(self, data: Any):
        out: Any = self.stdout
        sent: Any = out.write(data)
        while sent is not None and sent < len(data):       # a raw stream took a part
            data = data[sent:]
            sent = out.write(data)

    def _flush(self):
        self.stdout.flush()


class BaseCGIHandler(SimpleHandler):
    """...for a program that a web server started."""

    origin_server: Any = False


class CGIHandler(BaseCGIHandler):
    """...with the process's own streams and environment."""

    wsgi_run_once: Any = True
    os_environ: Any = {}

    def __init__(self):
        BaseCGIHandler.__init__(self, sys.stdin.buffer, sys.stdout.buffer, sys.stderr,
                                read_environ(), multithread=False, multiprocess=True)


class IISCGIHandler(BaseCGIHandler):
    """...for IIS, which puts the script's own name in PATH_INFO as well."""

    wsgi_run_once: Any = True
    os_environ: Any = {}

    def __init__(self):
        env: Any = read_environ()
        path: str = env.get("PATH_INFO", "")
        script: str = env.get("SCRIPT_NAME", "")
        if (path + "/").startswith(script + "/"):
            env["PATH_INFO"] = path[len(script):]
        BaseCGIHandler.__init__(self, sys.stdin.buffer, sys.stdout.buffer, sys.stderr,
                                env, multithread=False, multiprocess=True)
