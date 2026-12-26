# SPDX-License-Identifier: 0BSD
# imaplib with TLS, and over a pipe, for a file that names IMAP4_SSL, starttls or
# IMAP4_stream. A call without a context checks the server's certificate, which
# CPython does only when given one.
import imaplib
import ssl
import subprocess
from imaplib import *
from typing import Any

IMAP4_PORT = imaplib.IMAP4_PORT
IMAP4_SSL_PORT = imaplib.IMAP4_SSL_PORT


class IMAP4(imaplib.IMAP4):
    def starttls(self, ssl_context: Any = None) -> Any:
        if self._tls_established:
            raise imaplib.IMAP4.abort("TLS session already established")
        if "STARTTLS" not in self.capabilities:
            raise imaplib.IMAP4.abort("TLS not supported by server")
        if ssl_context is None:
            ssl_context = ssl.create_default_context()
        typ, dat = self._simple_command("STARTTLS")
        if typ != "OK":
            raise imaplib.IMAP4.error("Couldn't establish TLS session")
        self.sock = ssl_context.wrap_socket(self.sock, server_hostname=self.host)
        self.file = self.sock.makefile("rb")
        self._tls_established = True
        self._get_capabilities()           # what was said in the clear does not count
        return self._untagged_response(typ, dat, "STARTTLS")


class IMAP4_SSL(IMAP4):
    def __init__(self, host: Any = "", port: Any = IMAP4_SSL_PORT, *, ssl_context: Any = None, timeout: Any = imaplib._UNSET):
        if ssl_context is None:
            ssl_context = ssl.create_default_context()
        self.ssl_context: Any = ssl_context
        IMAP4.__init__(self, host, port, timeout)

    def _create_socket(self, timeout: Any) -> Any:
        plain: Any = super()._create_socket(timeout)
        return self.ssl_context.wrap_socket(plain, server_hostname=self.host)


class IMAP4_stream(IMAP4):
    """A server started as a command, `ssh host imapd`, spoken to over its
    standard input and output."""

    def __init__(self, command: Any):
        self.command: Any = command
        self.process: Any = None
        self.writefile: Any = None
        self.readfile: Any = None
        IMAP4.__init__(self)

    def open(self, host: Any = None, port: Any = None, timeout: Any = None):
        self.host = None
        self.port = None
        self.sock = None
        self.process = subprocess.Popen(self.command, bufsize=-1, stdin=subprocess.PIPE,
                                        stdout=subprocess.PIPE, shell=True)
        self.writefile = self.process.stdin
        self.readfile = self.process.stdout
        self.file = self.readfile

    def read(self, size: int) -> bytes:
        return self.readfile.read(size)

    def readline(self) -> bytes:
        return self.readfile.readline()

    def send(self, data: Any):
        self.writefile.write(data)
        self.writefile.flush()

    def shutdown(self):
        self.readfile.close()
        self.writefile.close()
        self.process.wait()
