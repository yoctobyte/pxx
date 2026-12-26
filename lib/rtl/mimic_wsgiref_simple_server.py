# SPDX-License-Identifier: 0BSD
"""wsgiref.simple_server: an HTTP server for one WSGI application."""
from typing import Any
import sys
import urllib.parse
from http_server import BaseHTTPRequestHandler, HTTPServer
from wsgiref_handlers import SimpleHandler

__version__ = "0.2"
__all__ = ["WSGIServer", "WSGIRequestHandler", "demo_app", "make_server"]

server_version = "WSGIServer/" + __version__
sys_version = "CPython/" + sys.version.split()[0]
software_version = server_version + " " + sys_version


class ServerHandler(SimpleHandler):
    """Tells the request handler what was sent, for the log."""

    server_software: Any = software_version
    request_handler: Any = None

    def close(self):
        try:
            if self.request_handler is not None:
                self.request_handler.log_request(str(self.status).split(" ", 1)[0], self.bytes_sent)
        finally:
            SimpleHandler.close(self)


class WSGIServer(HTTPServer):
    """HTTPServer with an application."""

    application: Any = None
    base_environ: Any = None

    def server_bind(self):
        HTTPServer.server_bind(self)
        self.setup_environ()

    def setup_environ(self):
        me: Any = self
        env: dict = {}
        env["SERVER_NAME"] = me.server_name
        env["GATEWAY_INTERFACE"] = "CGI/1.1"
        env["SERVER_PORT"] = str(me.server_port)
        env["REMOTE_HOST"] = ""
        env["CONTENT_LENGTH"] = ""
        env["SCRIPT_NAME"] = ""
        self.base_environ = env

    def get_app(self) -> Any:
        return self.application

    def set_app(self, application: Any):
        self.application = application


class WSGIRequestHandler(BaseHTTPRequestHandler):
    """Turns one HTTP request into a call of the application."""

    server_version: Any = "WSGIServer/" + __version__

    def get_environ(self) -> dict:
        me: Any = self
        env: dict = dict(me.server.base_environ)
        env["SERVER_PROTOCOL"] = me.request_version
        env["SERVER_SOFTWARE"] = me.server_version
        env["REQUEST_METHOD"] = me.command
        path: str = me.path
        query = ""
        if "?" in path:
            path, query = path.split("?", 1)
        env["PATH_INFO"] = urllib.parse.unquote(path, "iso-8859-1")
        env["QUERY_STRING"] = query
        host: Any = me.address_string()
        if host != me.client_address[0]:
            env["REMOTE_HOST"] = host
        env["REMOTE_ADDR"] = me.client_address[0]
        kind: Any = me.headers.get("content-type")
        env["CONTENT_TYPE"] = kind if kind is not None else me.headers.get_content_type()
        length: Any = me.headers.get("content-length")
        if length:
            env["CONTENT_LENGTH"] = length
        for k, v in me.headers.items():
            k = k.replace("-", "_").upper()
            v = v.strip()
            if k in env:
                continue                      # already set, as CONTENT_LENGTH
            if "HTTP_" + k in env:
                env["HTTP_" + k] += "," + v   # said more than once
            else:
                env["HTTP_" + k] = v
        return env

    def get_stderr(self) -> Any:
        return sys.stderr

    def handle(self):
        me: Any = self
        me.raw_requestline = me.rfile.readline(65537)
        if len(me.raw_requestline) > 65536:
            me.requestline = ""
            me.request_version = ""
            me.command = ""
            me.send_error(414)
            return
        if not me.parse_request():
            return
        handler: Any = ServerHandler(me.rfile, me.wfile, me.get_stderr(), me.get_environ(),
                                     multithread=False)
        handler.request_handler = self
        handler.run(me.server.get_app())


def demo_app(environ: Any, start_response: Any) -> Any:
    """Says hello and lists its environment."""
    lines = ["Hello world!", ""]
    for k, v in sorted(environ.items()):
        lines.append(k + " = " + repr(v))
    lines.append("")
    start_response("200 OK", [("Content-Type", "text/plain; charset=utf-8")])
    return ["\n".join(lines).encode("utf-8")]


def make_server(host: Any, port: Any, app: Any, server_class: Any = WSGIServer,
                handler_class: Any = WSGIRequestHandler) -> Any:
    """A server for `app` on host:port; port 0 takes a free one."""
    server: Any = server_class((host, port), handler_class)
    server.set_app(app)
    return server
