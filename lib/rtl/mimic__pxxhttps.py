# SPDX-License-Identifier: 0BSD
# http.client.HTTPSConnection, apart because it brings the TLS client along.
import http.client
import ssl
from typing import Any
from http.client import *


class HTTPSConnection(http.client.HTTPConnection):
    default_port = http.client.HTTPS_PORT

    def __init__(self, host: Any, port: Any = None, *, timeout: Any = -1, source_address: Any = None,
                 context: Any = None, blocksize: Any = 8192):
        super().__init__(host, port, timeout, source_address, blocksize)
        if context is None:
            context = ssl._create_default_https_context()
        self._context: Any = context

    def connect(self) -> None:
        super().connect()
        name: Any = self._tunnel_host if self._tunnel_host else self.host
        self.sock = self._context.wrap_socket(self.sock, server_hostname=name)
