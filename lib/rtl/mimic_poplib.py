# SPDX-License-Identifier: 0BSD
# poplib: fetch mail from a POP3 server. POP3_SSL and stls are in
# mimic__pxxpops.py, which a file that names one of them gets instead.
import re
import socket
from typing import Any

__all__ = ["POP3", "error_proto"]

POP3_PORT = 110
POP3_SSL_PORT = 995
CR = b"\r"
LF = b"\n"
CRLF = b"\r\n"
_MAXLINE = 2048
_UNSET: Any = object()


class error_proto(Exception):
    pass


class POP3:
    """A mailbox on a server. A reply is bytes; a listing is (reply, [lines], octets)."""
    encoding: str = "UTF-8"

    def __init__(self, host: Any, port: Any = POP3_PORT, timeout: Any = _UNSET):
        self.host: Any = host
        self.port: Any = port
        self._tls_established: bool = False
        self._debugging: int = 0
        self.sock: Any = self._create_socket(timeout)
        self.file: Any = self.sock.makefile("rb")
        self.welcome: Any = self._getresp()

    def _create_socket(self, timeout: Any) -> Any:
        if timeout is not None and timeout is not _UNSET and not timeout:
            raise ValueError("Non-blocking socket (timeout=0) is not supported")
        if timeout is _UNSET:
            return socket.create_connection((self.host, self.port))
        return socket.create_connection((self.host, self.port), timeout)

    def _putline(self, line: bytes) -> None:
        if self._debugging > 1:
            print("*put*", repr(line))
        self.sock.sendall(line + CRLF)

    def _putcmd(self, line: str) -> None:
        if self._debugging:
            print("*cmd*", repr(line))
        raw = bytes(line, self.encoding)
        if re.search(rb"[\x00-\x1F\x7F]", raw):
            raise ValueError("Control characters not allowed in commands")
        self._putline(raw)

    def _getline(self) -> Any:
        """(line without its end, octets as read)"""
        line: bytes = self.file.readline(_MAXLINE + 1)
        if len(line) > _MAXLINE:
            raise error_proto("line too long")
        if self._debugging > 1:
            print("*get*", repr(line))
        if not line:
            raise error_proto("-ERR EOF")
        octets = len(line)
        if line[-2:] == CRLF:
            return line[:-2], octets
        if line[:1] == CR:
            return line[1:-1], octets
        return line[:-1], octets

    def _getresp(self) -> Any:
        resp, o = self._getline()
        if self._debugging > 1:
            print("*resp*", repr(resp))
        if not resp.startswith(b"+"):
            raise error_proto(resp)
        return resp

    def _getlongresp(self) -> Any:
        resp = self._getresp()
        lines: list = []
        octets = 0
        line, o = self._getline()
        while line != b".":
            if line.startswith(b".."):
                o -= 1
                line = line[1:]
            octets += o
            lines.append(line)
            line, o = self._getline()
        return resp, lines, octets

    def _shortcmd(self, line: str) -> Any:
        self._putcmd(line)
        return self._getresp()

    def _longcmd(self, line: str) -> Any:
        self._putcmd(line)
        return self._getlongresp()

    def getwelcome(self) -> Any:
        return self.welcome

    def set_debuglevel(self, level: int) -> None:
        self._debugging = level

    def user(self, user: str) -> Any:
        return self._shortcmd("USER %s" % user)

    def pass_(self, pswd: str) -> Any:
        return self._shortcmd("PASS %s" % pswd)

    def stat(self) -> Any:
        parts = self._shortcmd("STAT").split()
        return int(parts[1]), int(parts[2])

    def list(self, which: Any = None) -> Any:
        if which is not None:
            return self._shortcmd("LIST %s" % which)
        return self._longcmd("LIST")

    def retr(self, which: Any) -> Any:
        return self._longcmd("RETR %s" % which)

    def dele(self, which: Any) -> Any:
        return self._shortcmd("DELE %s" % which)

    def noop(self) -> Any:
        return self._shortcmd("NOOP")

    def rset(self) -> Any:
        return self._shortcmd("RSET")

    def quit(self) -> Any:
        resp = self._shortcmd("QUIT")
        self.close()
        return resp

    def close(self) -> None:
        f: Any = self.file
        s: Any = self.sock
        self.file = None
        self.sock = None
        if f is not None:
            f.close()
        if s is not None:
            s.close()

    def rpop(self, user: str) -> Any:
        return self._shortcmd("RPOP %s" % user)

    timestamp: Any = re.compile(rb"\+OK.[^<]*(<.*>)")

    def apop(self, user: str, password: str) -> Any:
        import hashlib
        m = self.timestamp.match(self.welcome)
        if not m:
            raise error_proto("-ERR APOP not supported by server")
        digest = hashlib.md5(m.group(1) + bytes(password, self.encoding)).hexdigest()
        return self._shortcmd("APOP %s %s" % (user, digest))

    def top(self, which: Any, howmuch: Any) -> Any:
        return self._longcmd("TOP %s %s" % (which, howmuch))

    def uidl(self, which: Any = None) -> Any:
        if which is not None:
            return self._shortcmd("UIDL %s" % which)
        return self._longcmd("UIDL")

    def utf8(self) -> Any:
        return self._shortcmd("UTF8")

    def capa(self) -> dict:
        caps: dict = {}
        try:
            resp = self._longcmd("CAPA")
            for line in resp[1]:
                words = line.decode("ascii").split()
                caps[words[0]] = words[1:]
        except error_proto:
            raise error_proto("-ERR CAPA not supported by server")
        return caps
