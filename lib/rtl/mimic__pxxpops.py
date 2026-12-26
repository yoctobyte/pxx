# SPDX-License-Identifier: 0BSD
# poplib with TLS, for a file that names POP3_SSL or stls. A call without a
# context checks the server's certificate, which CPython does only when given one.
import poplib
import ssl
from poplib import *
from typing import Any

POP3_PORT = poplib.POP3_PORT
POP3_SSL_PORT = poplib.POP3_SSL_PORT


class POP3(poplib.POP3):
    def stls(self, context: Any = None) -> Any:
        if self._tls_established:
            raise poplib.error_proto("-ERR TLS session already established")
        if "STLS" not in self.capa():
            raise poplib.error_proto("-ERR STLS not supported by server")
        if context is None:
            context = ssl.create_default_context()
        resp = self._shortcmd("STLS")
        self.sock = context.wrap_socket(self.sock, server_hostname=self.host)
        self.file = self.sock.makefile("rb")
        self._tls_established = True
        return resp


class POP3_SSL(POP3):
    def __init__(self, host: Any, port: Any = POP3_SSL_PORT, *, timeout: Any = poplib._UNSET, context: Any = None):
        if context is None:
            context = ssl.create_default_context()
        self.context: Any = context
        POP3.__init__(self, host, port, timeout)

    def _create_socket(self, timeout: Any) -> Any:
        plain: Any = super()._create_socket(timeout)
        return self.context.wrap_socket(plain, server_hostname=self.host)

    def stls(self, context: Any = None) -> Any:
        raise poplib.error_proto("-ERR TLS session already established")
