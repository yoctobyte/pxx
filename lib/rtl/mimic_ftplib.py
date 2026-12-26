# SPDX-License-Identifier: 0BSD
# ftplib: files to and from an FTP server. FTP_TLS is in mimic__pxxftps.py,
# which a file that names it gets instead.
import re
import socket
import sys
from typing import Any

__all__ = ["FTP", "error_reply", "error_temp", "error_perm", "error_proto", "all_errors"]

MSG_OOB = 0x1
FTP_PORT = 21
MAXLINE = 8192
CRLF = "\r\n"
B_CRLF = b"\r\n"
_UNSET: Any = object()


class Error(Exception):
    pass


class error_reply(Error):
    pass


class error_temp(Error):
    pass


class error_perm(Error):
    pass


class error_proto(Error):
    pass


all_errors = (Error, OSError, EOFError)


class FTP:
    """A session with a server."""
    debugging: int = 0
    host: Any = ""
    port: Any = FTP_PORT
    maxline: int = MAXLINE
    sock: Any = None
    file: Any = None
    welcome: Any = None
    passiveserver: Any = True
    trust_server_pasv_ipv4_address: bool = False

    def __init__(self, host: Any = "", user: Any = "", passwd: Any = "", acct: Any = "", timeout: Any = _UNSET,
                 source_address: Any = None, *, encoding: str = "utf-8"):
        self.encoding: str = encoding
        self.source_address: Any = source_address
        self.timeout: Any = timeout
        self.af: Any = socket.AF_INET
        self.lastresp: str = ""
        if host:
            self.connect(host)
            if user:
                self.login(user, passwd, acct)

    def __enter__(self) -> Any:
        return self

    def __exit__(self, *args: Any) -> None:
        if self.sock is not None:
            try:
                self.quit()
            except (OSError, EOFError):
                pass
            finally:
                if self.sock is not None:
                    self.close()

    def _dial(self, address: Any) -> Any:
        if self.timeout is _UNSET:
            return socket.create_connection(address, source_address=self.source_address)
        return socket.create_connection(address, self.timeout, self.source_address)

    def connect(self, host: Any = "", port: Any = 0, timeout: Any = -999, source_address: Any = None) -> Any:
        if host != "":
            self.host = host
        if port > 0:
            self.port = port
        if timeout != -999:
            self.timeout = timeout
        if self.timeout is not None and self.timeout is not _UNSET and not self.timeout:
            raise ValueError("Non-blocking socket (timeout=0) is not supported")
        if source_address is not None:
            self.source_address = source_address
        self.sock = self._dial((self.host, self.port))
        self.af = self.sock.family
        self.file = self.sock.makefile("r", encoding=self.encoding)
        self.welcome = self.getresp()
        return self.welcome

    def getwelcome(self) -> Any:
        if self.debugging:
            print("*welcome*", self.sanitize(self.welcome))
        return self.welcome

    def set_debuglevel(self, level: int) -> None:
        self.debugging = level

    def debug(self, level: int) -> None:
        self.debugging = level

    def set_pasv(self, val: Any) -> None:
        self.passiveserver = val

    def sanitize(self, s: str) -> str:
        if s[:5] in ("pass ", "PASS "):
            i = len(s.rstrip("\r\n"))
            s = s[:5] + "*" * (i - 5) + s[i:]
        return repr(s)

    def putline(self, line: str) -> None:
        if "\r" in line or "\n" in line:
            raise ValueError("an illegal newline character should not be contained")
        line = line + CRLF
        if self.debugging > 1:
            print("*put*", self.sanitize(line))
        self.sock.sendall(line.encode(self.encoding))

    def putcmd(self, line: str) -> None:
        if self.debugging:
            print("*cmd*", self.sanitize(line))
        self.putline(line)

    def getline(self) -> str:
        line: str = self.file.readline(self.maxline + 1)
        if len(line) > self.maxline:
            raise Error("got more than %d bytes" % self.maxline)
        if self.debugging > 1:
            print("*get*", self.sanitize(line))
        if not line:
            raise EOFError
        if line[-2:] == CRLF:
            line = line[:-2]
        elif line[-1:] in CRLF:
            line = line[:-1]
        return line

    def getmultiline(self) -> str:
        line = self.getline()
        if line[3:4] == "-":
            code = line[:3]
            while True:
                nextline = self.getline()
                line = line + "\n" + nextline
                if nextline[:3] == code and nextline[3:4] != "-":
                    break
        return line

    def getresp(self) -> str:
        resp = self.getmultiline()
        if self.debugging:
            print("*resp*", self.sanitize(resp))
        self.lastresp = resp[:3]
        c = resp[:1]
        if c in ("1", "2", "3"):
            return resp
        if c == "4":
            raise error_temp(resp)
        if c == "5":
            raise error_perm(resp)
        raise error_proto(resp)

    def voidresp(self) -> str:
        """The reply, which must be one that says it is done."""
        resp = self.getresp()
        if resp[:1] != "2":
            raise error_reply(resp)
        return resp

    def abort(self) -> str:
        line = b"ABOR" + B_CRLF
        if self.debugging > 1:
            print("*put urgent*", self.sanitize(line.decode()))
        self.sock.sendall(line, MSG_OOB)
        resp = self.getmultiline()
        if resp[:3] not in ("426", "225", "226"):
            raise error_proto(resp)
        return resp

    def sendcmd(self, cmd: str) -> str:
        self.putcmd(cmd)
        return self.getresp()

    def voidcmd(self, cmd: str) -> str:
        self.putcmd(cmd)
        return self.voidresp()

    def sendport(self, host: str, port: int) -> str:
        return self.voidcmd("PORT " + ",".join(host.split(".") + [repr(port // 256), repr(port % 256)]))

    def sendeprt(self, host: str, port: int) -> str:
        af = 0
        if self.af == socket.AF_INET:
            af = 1
        if self.af == socket.AF_INET6:
            af = 2
        if af == 0:
            raise error_proto("unsupported address family")
        return self.voidcmd("EPRT " + "|".join(["", repr(af), host, repr(port), ""]))

    def makeport(self) -> Any:
        """A listening socket the server is told to connect to."""
        sock: Any = socket.create_server(("", 0), family=self.af, backlog=1)
        port = sock.getsockname()[1]
        host = self.sock.getsockname()[0]
        if self.af == socket.AF_INET:
            self.sendport(host, port)
        else:
            self.sendeprt(host, port)
        if self.timeout is not _UNSET:
            sock.settimeout(self.timeout)
        return sock

    def makepasv(self) -> Any:
        host: Any
        port: Any
        if self.af == socket.AF_INET:
            untrusted, port = parse227(self.sendcmd("PASV"))
            if self.trust_server_pasv_ipv4_address:
                host = untrusted
            else:
                host = self.sock.getpeername()[0]
        else:
            host, port = parse229(self.sendcmd("EPSV"), self.sock.getpeername())
        return host, port

    def ntransfercmd(self, cmd: str, rest: Any = None) -> Any:
        """(data connection, size or None)"""
        size: Any = None
        conn: Any
        if self.passiveserver:
            host, port = self.makepasv()
            conn = self._dial((host, port))
            try:
                if rest is not None:
                    self.sendcmd("REST %s" % rest)
                resp = self.sendcmd(cmd)
                # some servers say 2xx to STOR when the transfer is over already
                if resp[0] == "2":
                    resp = self.getresp()
                if resp[0] != "1":
                    raise error_reply(resp)
            except:
                conn.close()
                raise
        else:
            with self.makeport() as sock:
                if rest is not None:
                    self.sendcmd("REST %s" % rest)
                resp = self.sendcmd(cmd)
                if resp[0] == "2":
                    resp = self.getresp()
                if resp[0] != "1":
                    raise error_reply(resp)
                conn, sockaddr = sock.accept()
                if self.timeout is not _UNSET:
                    conn.settimeout(self.timeout)
        if resp[:3] == "150":
            size = parse150(resp)
        return conn, size

    def transfercmd(self, cmd: str, rest: Any = None) -> Any:
        return self.ntransfercmd(cmd, rest)[0]

    def login(self, user: Any = "", passwd: Any = "", acct: Any = "") -> str:
        if not user:
            user = "anonymous"
        if not passwd:
            passwd = ""
        if not acct:
            acct = ""
        if user == "anonymous" and passwd in ("", "-"):
            passwd = passwd + "anonymous@"
        resp = self.sendcmd("USER " + user)
        if resp[0] == "3":
            resp = self.sendcmd("PASS " + passwd)
        if resp[0] == "3":
            resp = self.sendcmd("ACCT " + acct)
        if resp[0] != "2":
            raise error_reply(resp)
        return resp

    def _data_done(self, conn: Any) -> None:
        pass

    def retrbinary(self, cmd: str, callback: Any, blocksize: int = 8192, rest: Any = None) -> str:
        self.voidcmd("TYPE I")
        with self.transfercmd(cmd, rest) as conn:
            while True:
                data = conn.recv(blocksize)
                if not data:
                    break
                callback(data)
            self._data_done(conn)
        return self.voidresp()

    def retrlines(self, cmd: str, callback: Any = None) -> str:
        if callback is None:
            callback = print_line
        resp = self.sendcmd("TYPE A")
        with self.transfercmd(cmd) as conn:
            with conn.makefile("r", encoding=self.encoding) as fp:
                while True:
                    line: str = fp.readline(self.maxline + 1)
                    if len(line) > self.maxline:
                        raise Error("got more than %d bytes" % self.maxline)
                    if self.debugging > 2:
                        print("*retr*", repr(line))
                    if not line:
                        break
                    if line[-2:] == CRLF:
                        line = line[:-2]
                    elif line[-1:] == "\n":
                        line = line[:-1]
                    callback(line)
                self._data_done(conn)
        return self.voidresp()

    def storbinary(self, cmd: str, fp: Any, blocksize: int = 8192, callback: Any = None, rest: Any = None) -> str:
        self.voidcmd("TYPE I")
        with self.transfercmd(cmd, rest) as conn:
            while True:
                buf = fp.read(blocksize)
                if not buf:
                    break
                conn.sendall(buf)
                if callback:
                    callback(buf)
            self._data_done(conn)
        return self.voidresp()

    def storlines(self, cmd: str, fp: Any, callback: Any = None) -> str:
        self.voidcmd("TYPE A")
        with self.transfercmd(cmd) as conn:
            while True:
                buf: bytes = fp.readline(self.maxline + 1)
                if len(buf) > self.maxline:
                    raise Error("got more than %d bytes" % self.maxline)
                if not buf:
                    break
                if buf[-2:] != B_CRLF:
                    if buf[-1:] in B_CRLF:
                        buf = buf[:-1]
                    buf = buf + B_CRLF
                conn.sendall(buf)
                if callback:
                    callback(buf)
            self._data_done(conn)
        return self.voidresp()

    def acct(self, password: str) -> str:
        return self.voidcmd("ACCT " + password)

    def nlst(self, *args: Any) -> list:
        cmd = "NLST"
        for arg in args:
            cmd = cmd + (" " + arg)
        files: list = []
        self.retrlines(cmd, files.append)
        return files

    def dir(self, *args: Any) -> None:
        cmd = "LIST"
        rest: list = list(args)
        func: Any = None
        if rest and not isinstance(rest[-1], str):
            func = rest.pop()
        for arg in rest:
            if arg:
                cmd = cmd + (" " + arg)
        self.retrlines(cmd, func)

    def mlsd(self, path: str = "", facts: Any = []) -> Any:
        if facts:
            self.sendcmd("OPTS MLST " + ";".join(facts) + ";")
        lines: list = []
        self.retrlines("MLSD %s" % path if path else "MLSD", lines.append)
        for line in lines:
            found, sep, name = line.rstrip(CRLF).partition(" ")
            entry: dict = {}
            for fact in found[:-1].split(";"):
                key, sep2, value = fact.partition("=")
                entry[key.lower()] = value
            yield name, entry

    def rename(self, fromname: str, toname: str) -> str:
        resp = self.sendcmd("RNFR " + fromname)
        if resp[0] != "3":
            raise error_reply(resp)
        return self.voidcmd("RNTO " + toname)

    def delete(self, filename: str) -> str:
        resp = self.sendcmd("DELE " + filename)
        if resp[:3] in ("250", "200"):
            return resp
        raise error_reply(resp)

    def cwd(self, dirname: str) -> str:
        if dirname == "..":
            try:
                return self.voidcmd("CDUP")
            except error_perm as msg:
                if msg.args[0][:3] != "500":
                    raise
        elif dirname == "":
            dirname = "."
        return self.voidcmd("CWD " + dirname)

    def size(self, filename: str) -> Any:
        resp = self.sendcmd("SIZE " + filename)
        if resp[:3] == "213":
            return int(resp[3:].strip())
        return None

    def mkd(self, dirname: str) -> str:
        resp = self.voidcmd("MKD " + dirname)
        if not resp.startswith("257"):
            return ""
        return parse257(resp)

    def rmd(self, dirname: str) -> str:
        return self.voidcmd("RMD " + dirname)

    def pwd(self) -> str:
        resp = self.voidcmd("PWD")
        if not resp.startswith("257"):
            return ""
        return parse257(resp)

    def quit(self) -> str:
        resp = self.voidcmd("QUIT")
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


def parse150(resp: str) -> Any:
    """The size a 150 reply tells, or None."""
    if resp[:3] != "150":
        raise error_reply(resp)
    m = re.match(r"150 .* \((\d+) bytes\)", resp, re.IGNORECASE | re.ASCII)
    return int(m.group(1)) if m else None


def parse227(resp: str) -> Any:
    if resp[:3] != "227":
        raise error_reply(resp)
    m = re.search(r"(\d+),(\d+),(\d+),(\d+),(\d+),(\d+)", resp, re.ASCII)
    if not m:
        raise error_proto(resp)
    n = m.groups()
    return ".".join(n[:4]), (int(n[4]) << 8) + int(n[5])


def parse229(resp: str, peer: Any) -> Any:
    if resp[:3] != "229":
        raise error_reply(resp)
    left = resp.find("(")
    if left < 0:
        raise error_proto(resp)
    right = resp.find(")", left + 1)
    if right < 0:
        raise error_proto(resp)
    if resp[left + 1] != resp[right - 1]:
        raise error_proto(resp)
    parts = resp[left + 1:right].split(resp[left + 1])
    if len(parts) != 5:
        raise error_proto(resp)
    return peer[0], int(parts[3])


def parse257(resp: str) -> str:
    """The directory between the quotes of a 257 reply, where "" is one quote."""
    if resp[:3] != "257":
        raise error_reply(resp)
    if resp[3:5] != ' "':
        return ""
    dirname = ""
    i = 5
    while i < len(resp):
        c = resp[i]
        i += 1
        if c == '"':
            if i >= len(resp) or resp[i] != '"':
                break
            i += 1
        dirname += c
    return dirname


def print_line(line: Any) -> None:
    print(line)


def ftpcp(source: Any, sourcename: str, target: Any, targetname: str = "", type: str = "I") -> None:
    """A file from one server to another."""
    if not targetname:
        targetname = sourcename
    how = "TYPE " + type
    source.voidcmd(how)
    target.voidcmd(how)
    sourcehost, sourceport = parse227(source.sendcmd("PASV"))
    target.sendport(sourcehost, sourceport)
    treply = target.sendcmd("STOR " + targetname)
    if treply[:3] not in ("125", "150"):
        raise error_proto
    sreply = source.sendcmd("RETR " + sourcename)
    if sreply[:3] not in ("125", "150"):
        raise error_proto
    source.voidresp()
    target.voidresp()
