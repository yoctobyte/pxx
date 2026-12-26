# SPDX-License-Identifier: 0BSD
# ftplib with TLS, for a file that names FTP_TLS. Without a context the server's
# certificate is checked, which CPython does only when given one.
import ftplib
import ssl
from ftplib import *
from typing import Any

FTP_PORT = ftplib.FTP_PORT
MAXLINE = ftplib.MAXLINE
CRLF = "\r\n"
B_CRLF = b"\r\n"
Error = ftplib.Error
parse150 = ftplib.parse150
parse227 = ftplib.parse227
parse229 = ftplib.parse229
parse257 = ftplib.parse257
ftpcp = ftplib.ftpcp


class FTP_TLS(ftplib.FTP):
    def __init__(self, host: Any = "", user: Any = "", passwd: Any = "", acct: Any = "", *, context: Any = None,
                 timeout: Any = ftplib._UNSET, source_address: Any = None, encoding: str = "utf-8"):
        if context is None:
            context = ssl.create_default_context()
        self.context: Any = context
        self._prot_p: bool = False
        super().__init__(host, user, passwd, acct, timeout, source_address, encoding=encoding)

    def login(self, user: Any = "", passwd: Any = "", acct: Any = "", secure: Any = True) -> str:
        if secure and not isinstance(self.sock, ssl.SSLSocket):
            self.auth()
        return super().login(user, passwd, acct)

    def auth(self) -> str:
        if isinstance(self.sock, ssl.SSLSocket):
            raise ValueError("Already using TLS")
        resp = self.voidcmd("AUTH TLS")
        self.sock = self.context.wrap_socket(self.sock, server_hostname=self.host)
        self.file = self.sock.makefile(mode="r", encoding=self.encoding)
        return resp

    def ccc(self) -> str:
        raise NotImplementedError("ftplib: back from TLS to a plain connection")

    def prot_p(self) -> str:
        self.voidcmd("PBSZ 0")
        resp = self.voidcmd("PROT P")
        self._prot_p = True
        return resp

    def prot_c(self) -> str:
        resp = self.voidcmd("PROT C")
        self._prot_p = False
        return resp

    def ntransfercmd(self, cmd: str, rest: Any = None) -> Any:
        conn, size = super().ntransfercmd(cmd, rest)
        if self._prot_p:
            conn = self.context.wrap_socket(conn, server_hostname=self.host)
        return conn, size

    def _data_done(self, conn: Any) -> None:
        if isinstance(conn, ssl.SSLSocket):
            conn.unwrap()
