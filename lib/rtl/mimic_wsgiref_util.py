# SPDX-License-Identifier: 0BSD
"""wsgiref.util: helpers for WSGI environments (PEP 3333)."""
from typing import Any
import posixpath
from urllib.parse import quote

__all__ = ["FileWrapper", "guess_scheme", "application_uri", "request_uri",
           "shift_path_info", "setup_testing_defaults", "is_hop_by_hop"]


class FileWrapper:
    """Iterates over a file-like object in blocks."""

    def __init__(self, filelike: Any, blksize: Any = 8192):
        self.filelike: Any = filelike
        self.blksize: int = blksize
        if hasattr(filelike, "close"):
            self.close: Any = filelike.close

    def __iter__(self):
        return self

    def __next__(self) -> Any:
        data: Any = self.filelike.read(self.blksize)
        if data:
            return data
        raise StopIteration


def guess_scheme(environ: Any) -> str:
    return "https" if environ.get("HTTPS") in ("yes", "on", "1") else "http"


def application_uri(environ: Any) -> str:
    """The URL of the application: scheme, host and SCRIPT_NAME."""
    scheme: str = environ["wsgi.url_scheme"]
    url = scheme + "://"
    host: Any = environ.get("HTTP_HOST")
    if host:
        url += str(host)
    else:
        url += str(environ["SERVER_NAME"])
        port = str(environ["SERVER_PORT"])
        if port != ("443" if scheme == "https" else "80"):
            url += ":" + port
    return url + quote(environ.get("SCRIPT_NAME") or "/", encoding="latin1")


def request_uri(environ: Any, include_query: Any = True) -> str:
    """The whole URL of the request."""
    url = application_uri(environ)
    path = quote(environ.get("PATH_INFO", ""), safe="/;=,", encoding="latin1")
    if not environ.get("SCRIPT_NAME"):
        path = path[1:]
    url += path
    if include_query and environ.get("QUERY_STRING"):
        url += "?" + str(environ["QUERY_STRING"])
    return url


def shift_path_info(environ: Any) -> Any:
    """Moves one name from PATH_INFO to SCRIPT_NAME and answers it."""
    path: str = environ.get("PATH_INFO", "")
    if not path:
        return None
    parts = path.split("/")
    parts = parts[:1] + [p for p in parts[1:-1] if p and p != "."] + parts[-1:]
    name = parts[1] if len(parts) > 1 else ""
    if len(parts) > 1:
        del parts[1]
    script: str = posixpath.normpath(environ.get("SCRIPT_NAME", "") + "/" + name)
    if script.endswith("/"):
        script = script[:-1]
    if not name:
        script += "/"
    environ["SCRIPT_NAME"] = script
    environ["PATH_INFO"] = "/".join(parts)
    # `/.` asks for the directory itself: there is no name to give
    if name == ".":
        return None
    return name


def setup_testing_defaults(environ: Any):
    """Fills in what a WSGI application may expect, for a test."""
    environ.setdefault("SERVER_NAME", "127.0.0.1")
    environ.setdefault("SERVER_PROTOCOL", "HTTP/1.0")
    environ.setdefault("HTTP_HOST", environ["SERVER_NAME"])
    environ.setdefault("REQUEST_METHOD", "GET")
    if "SCRIPT_NAME" not in environ and "PATH_INFO" not in environ:
        environ.setdefault("SCRIPT_NAME", "")
        environ.setdefault("PATH_INFO", "/")
    environ.setdefault("wsgi.version", (1, 0))
    environ.setdefault("wsgi.run_once", 0)
    environ.setdefault("wsgi.multithread", 0)
    environ.setdefault("wsgi.multiprocess", 0)
    from io import StringIO, BytesIO
    environ.setdefault("wsgi.input", BytesIO())
    environ.setdefault("wsgi.errors", StringIO())
    environ.setdefault("wsgi.url_scheme", guess_scheme(environ))
    if environ["wsgi.url_scheme"] == "http":
        environ.setdefault("SERVER_PORT", "80")
    elif environ["wsgi.url_scheme"] == "https":
        environ.setdefault("SERVER_PORT", "443")


_HOP = {"connection", "keep-alive", "proxy-authenticate", "proxy-authorization",
        "te", "trailers", "transfer-encoding", "upgrade"}


def is_hop_by_hop(header_name: str) -> bool:
    """Is it a header between two neighbours, not for an application to set?"""
    return header_name.lower() in _HOP
