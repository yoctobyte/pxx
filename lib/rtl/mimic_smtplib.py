# SPDX-License-Identifier: 0BSD
# smtplib: hand a message to a mail server. SMTP_SSL and starttls are in
# mimic__pxxsmtps.py, which a file that names one of them gets instead.
import base64
import copy
import datetime
import hmac
import re
import socket
import sys
from typing import Any

import email_utils as mailutils

__all__ = ["SMTPException", "SMTPNotSupportedError", "SMTPServerDisconnected", "SMTPResponseException",
           "SMTPSenderRefused", "SMTPRecipientsRefused", "SMTPDataError", "SMTPConnectError", "SMTPHeloError",
           "SMTPAuthenticationError", "quoteaddr", "quotedata", "SMTP"]

SMTP_PORT = 25
SMTP_SSL_PORT = 465
LMTP_PORT = 2003
CRLF = "\r\n"
bCRLF = b"\r\n"

_MAXLINE = 8192
_MAXCHALLENGE = 5
_UNSET: Any = object()


class SMTPException(OSError):
    pass


class SMTPNotSupportedError(SMTPException):
    pass


class SMTPServerDisconnected(SMTPException):
    pass


class SMTPResponseException(SMTPException):
    def __init__(self, code: Any, msg: Any):
        self.args = (code, msg)
        self.smtp_code: Any = code
        self.smtp_error: Any = msg


class SMTPSenderRefused(SMTPResponseException):
    def __init__(self, code: Any, msg: Any, sender: Any):
        self.args = (code, msg, sender)
        self.smtp_code = code
        self.smtp_error = msg
        self.sender: Any = sender


class SMTPRecipientsRefused(SMTPException):
    def __init__(self, recipients: Any):
        self.args = (recipients,)
        self.recipients: Any = recipients


class SMTPDataError(SMTPResponseException):
    pass


class SMTPConnectError(SMTPResponseException):
    pass


class SMTPHeloError(SMTPResponseException):
    pass


class SMTPAuthenticationError(SMTPResponseException):
    pass


def quoteaddr(addrstring: str) -> str:
    """The address in angle brackets, without the name it may have."""
    name, addr = mailutils.parseaddr(addrstring)
    if not name and not addr:
        if addrstring.strip().startswith("<"):
            return addrstring
        return "<%s>" % addrstring
    return "<%s>" % addr


def _addr_only(addrstring: str) -> str:
    name, addr = mailutils.parseaddr(addrstring)
    if not name and not addr:
        return addrstring
    return addr


def quotedata(data: str) -> str:
    """Lines ended by CRLF, and a dot in front of one that starts with a dot."""
    return re.sub(r"(?m)^\.", "..", re.sub(r"(?:\r\n|\n|\r(?!\n))", CRLF, data))


def _quote_periods(bindata: Any) -> Any:
    return re.sub(br"(?m)^\.", b"..", bindata)


def _fix_eols(data: str) -> str:
    return re.sub(r"(?:\r\n|\n|\r(?!\n))", CRLF, data)


_have_ssl = False


class SMTP:
    """A conversation with a server."""
    debuglevel: Any = 0
    sock: Any = None
    file: Any = None
    helo_resp: Any = None
    ehlo_msg: Any = "ehlo"
    ehlo_resp: Any = None
    does_esmtp: Any = False
    default_port: Any = SMTP_PORT

    def __init__(self, host: Any = "", port: Any = 0, local_hostname: Any = None, timeout: Any = _UNSET,
                 source_address: Any = None):
        self._host: Any = host
        self.timeout: Any = timeout
        self.esmtp_features: Any = {}
        self.command_encoding: str = "ascii"
        self.source_address: Any = source_address
        self._auth_challenge_count: int = 0
        self.user: Any = None
        self.password: Any = None
        if host:
            code, msg = self.connect(host, port)
            if code != 220:
                self.close()
                raise SMTPConnectError(code, msg)
        if local_hostname is not None:
            self.local_hostname: Any = local_hostname
        else:
            fqdn: str = socket.getfqdn()
            if "." in fqdn:
                self.local_hostname = fqdn
            else:
                addr = "127.0.0.1"
                try:
                    addr = socket.gethostbyname(socket.gethostname())
                except OSError:
                    pass
                self.local_hostname = "[%s]" % addr

    def __enter__(self) -> Any:
        return self

    def __exit__(self, *args: Any) -> None:
        try:
            code, message = self.docmd("QUIT")
            if code != 221:
                raise SMTPResponseException(code, message)
        except SMTPServerDisconnected:
            pass
        finally:
            self.close()

    def set_debuglevel(self, debuglevel: Any) -> None:
        self.debuglevel = debuglevel

    def _print_debug(self, *args: Any) -> None:
        if self.debuglevel > 1:
            print(datetime.datetime.now().time(), *args, file=sys.stderr)
        else:
            print(*args, file=sys.stderr)

    def _get_socket(self, host: Any, port: Any, timeout: Any) -> Any:
        if timeout is not None and timeout is not _UNSET and not timeout:
            raise ValueError("Non-blocking socket (timeout=0) is not supported")
        if self.debuglevel > 0:
            self._print_debug("connect: to", (host, port), self.source_address)
        if timeout is _UNSET:
            return socket.create_connection((host, port), source_address=self.source_address)
        return socket.create_connection((host, port), timeout, self.source_address)

    def connect(self, host: Any = "localhost", port: Any = 0, source_address: Any = None) -> Any:
        if source_address:
            self.source_address = source_address
        if not port and host.find(":") == host.rfind(":"):
            i = host.rfind(":")
            if i >= 0:
                host, port = host[:i], host[i + 1:]
                try:
                    port = int(port)
                except ValueError:
                    raise OSError("nonnumeric port")
        if not port:
            port = self.default_port
        self.sock = self._get_socket(host, port, self.timeout)
        self.file = None
        code, msg = self.getreply()
        if self.debuglevel > 0:
            self._print_debug("connect:", repr(msg))
        return code, msg

    def send(self, s: Any) -> None:
        if self.debuglevel > 0:
            self._print_debug("send:", repr(s))
        if self.sock is None:
            raise SMTPServerDisconnected("please run connect() first")
        data: Any = s
        if isinstance(data, str):
            data = data.encode(self.command_encoding)
        try:
            self.sock.sendall(data)
        except OSError:
            self.close()
            raise SMTPServerDisconnected("Server not connected")

    def putcmd(self, cmd: Any, args: Any = "") -> None:
        s: str = cmd if args == "" else "%s %s" % (cmd, args)
        if "\r" in s or "\n" in s:
            s = s.replace("\n", "\\n").replace("\r", "\\r")
            raise ValueError("command and arguments contain prohibited newline characters: " + s)
        self.send(s + CRLF)

    def getreply(self) -> Any:
        """(code, text) of the answer, whose lines but the last have a `-`."""
        if self.file is None:
            self.file = self.sock.makefile("rb")
        resp: list = []
        code = -1
        while True:
            line: Any = b""
            try:
                line = self.file.readline(_MAXLINE + 1)
            except OSError as e:
                self.close()
                raise SMTPServerDisconnected("Connection unexpectedly closed: " + str(e))
            if not line:
                self.close()
                raise SMTPServerDisconnected("Connection unexpectedly closed")
            if self.debuglevel > 0:
                self._print_debug("reply:", repr(line))
            if len(line) > _MAXLINE:
                self.close()
                raise SMTPResponseException(500, "Line too long.")
            resp.append(line[4:].strip(b" \t\r\n"))
            try:
                code = int(line[:3])
            except ValueError:
                code = -1
                break
            if line[3:4] != b"-":
                break
        msg: Any = b"\n".join(resp)
        if self.debuglevel > 0:
            self._print_debug("reply: retcode (%s); Msg: %a" % (code, msg))
        return code, msg

    def docmd(self, cmd: Any, args: Any = "") -> Any:
        self.putcmd(cmd, args)
        return self.getreply()

    def helo(self, name: Any = "") -> Any:
        self.putcmd("helo", name or self.local_hostname)
        code, msg = self.getreply()
        self.helo_resp = msg
        return code, msg

    def ehlo(self, name: Any = "") -> Any:
        """EHLO; the extensions the server names go to esmtp_features."""
        self.esmtp_features = {}
        self.putcmd(self.ehlo_msg, name or self.local_hostname)
        code, msg = self.getreply()
        if code == -1 and len(msg) == 0:
            self.close()
            raise SMTPServerDisconnected("Server not connected")
        self.ehlo_resp = msg
        if code != 250:
            return code, msg
        self.does_esmtp = True
        for each in msg.decode("latin-1").split("\n")[1:]:
            # an old way to say AUTH
            old: Any = re.match(r"(?i)auth=(.*)", each)
            if old:
                self.esmtp_features["auth"] = self.esmtp_features.get("auth", "") + " " + old.group(1)
                continue
            m: Any = re.match(r"([A-Za-z0-9][A-Za-z0-9\-]*) ?", each)
            if m:
                feature: str = m.group(1).lower()
                params: str = each[m.end(1):].strip()
                if feature == "auth":
                    self.esmtp_features[feature] = self.esmtp_features.get(feature, "") + " " + params
                else:
                    self.esmtp_features[feature] = params
        return code, msg

    def has_extn(self, opt: str) -> bool:
        return opt.lower() in self.esmtp_features

    def help(self, args: Any = "") -> Any:
        self.putcmd("help", args)
        return self.getreply()[1]

    def rset(self) -> Any:
        self.command_encoding = "ascii"
        return self.docmd("rset")

    def _rset(self) -> None:
        try:
            self.rset()
        except SMTPServerDisconnected:
            pass

    def noop(self) -> Any:
        return self.docmd("noop")

    def mail(self, sender: Any, options: Any = ()) -> Any:
        optionlist = ""
        if options and self.does_esmtp:
            if any([x.lower() == "smtputf8" for x in options]):
                if self.has_extn("smtputf8"):
                    self.command_encoding = "utf-8"
                else:
                    raise SMTPNotSupportedError("SMTPUTF8 not supported by server")
            optionlist = " " + " ".join(options)
        self.putcmd("mail", "from:%s%s" % (quoteaddr(sender), optionlist))
        return self.getreply()

    def rcpt(self, recip: Any, options: Any = ()) -> Any:
        optionlist = ""
        if options and self.does_esmtp:
            optionlist = " " + " ".join(options)
        self.putcmd("rcpt", "to:%s%s" % (quoteaddr(recip), optionlist))
        return self.getreply()

    def data(self, msg: Any) -> Any:
        self.putcmd("data")
        code, repl = self.getreply()
        if self.debuglevel > 0:
            self._print_debug("data:", (code, repl))
        if code != 354:
            raise SMTPDataError(code, repl)
        raw: Any = msg
        if isinstance(raw, str):
            raw = _fix_eols(raw).encode("ascii")
        q: Any = _quote_periods(raw)
        if q[-2:] != bCRLF:
            q = q + bCRLF
        self.send(q + b"." + bCRLF)
        code, repl = self.getreply()
        if self.debuglevel > 0:
            self._print_debug("data:", (code, repl))
        return code, repl

    def verify(self, address: Any) -> Any:
        self.putcmd("vrfy", _addr_only(address))
        return self.getreply()

    def vrfy(self, address: Any) -> Any:
        return self.verify(address)

    def expn(self, address: Any) -> Any:
        self.putcmd("expn", _addr_only(address))
        return self.getreply()

    def ehlo_or_helo_if_needed(self) -> None:
        if self.helo_resp is None and self.ehlo_resp is None:
            if not (200 <= self.ehlo()[0] <= 299):
                code, resp = self.helo()
                if not (200 <= code <= 299):
                    raise SMTPHeloError(code, resp)

    def auth(self, mechanism: str, authobject: Any, *, initial_response_ok: Any = True) -> Any:
        """AUTH by one way; authobject answers the server's challenges."""
        mechanism = mechanism.upper()
        first: Any = authobject() if initial_response_ok else None
        code = 0
        resp: Any = b""
        if first is not None:
            response = base64.b64encode(first.encode("ascii")).decode("ascii")
            code, resp = self.docmd("AUTH", mechanism + " " + response)
            self._auth_challenge_count = 1
        else:
            code, resp = self.docmd("AUTH", mechanism)
            self._auth_challenge_count = 0
        while code == 334:
            self._auth_challenge_count += 1
            challenge: Any = base64.decodebytes(resp)
            answer: Any = authobject(challenge)
            response = base64.b64encode(answer.encode("ascii")).decode("ascii")
            code, resp = self.docmd(response)
            if self._auth_challenge_count > _MAXCHALLENGE:
                raise SMTPException("Server AUTH mechanism infinite loop. Last response: " + repr((code, resp)))
        if code in (235, 503):
            return code, resp
        raise SMTPAuthenticationError(code, resp)

    def auth_cram_md5(self, challenge: Any = None) -> Any:
        if challenge is None:
            return None
        return self.user + " " + hmac.HMAC(self.password.encode("ascii"), challenge, "md5").hexdigest()

    def auth_plain(self, challenge: Any = None) -> Any:
        return "\0%s\0%s" % (self.user, self.password)

    def auth_login(self, challenge: Any = None) -> Any:
        if challenge is None or self._auth_challenge_count < 2:
            return self.user
        return self.password

    def login(self, user: Any, password: Any, *, initial_response_ok: Any = True) -> Any:
        self.ehlo_or_helo_if_needed()
        if not self.has_extn("auth"):
            raise SMTPNotSupportedError("SMTP AUTH extension not supported by server.")
        offered: list = self.esmtp_features["auth"].split()
        ways: list = [w for w in ("CRAM-MD5", "PLAIN", "LOGIN") if w in offered]
        if not ways:
            raise SMTPException("No suitable authentication method found.")
        self.user = user
        self.password = password
        last: Any = None
        for w in ways:
            act: Any = self.auth_plain
            if w == "CRAM-MD5":
                act = self.auth_cram_md5
            elif w == "LOGIN":
                act = self.auth_login
            try:
                code, resp = self.auth(w, act, initial_response_ok=initial_response_ok)
                # 503: we are in already
                if code in (235, 503):
                    return code, resp
            except SMTPAuthenticationError as e:
                last = e
        raise last

    def starttls(self, *, context: Any = None) -> Any:
        self.ehlo_or_helo_if_needed()
        if not self.has_extn("starttls"):
            raise SMTPNotSupportedError("STARTTLS extension not supported by server.")
        raise RuntimeError("No SSL support included in this Python")

    def sendmail(self, from_addr: Any, to_addrs: Any, msg: Any, mail_options: Any = (), rcpt_options: Any = ()) -> Any:
        """Send one message; what comes back are the recipients that were refused."""
        self.ehlo_or_helo_if_needed()
        esmtp_opts: list = []
        raw: Any = msg
        if isinstance(raw, str):
            raw = _fix_eols(raw).encode("ascii")
        if self.does_esmtp:
            if self.has_extn("size"):
                esmtp_opts.append("size=%d" % len(raw))
            for option in mail_options:
                esmtp_opts.append(option)
        code, resp = self.mail(from_addr, esmtp_opts)
        if code != 250:
            if code == 421:
                self.close()
            else:
                self._rset()
            raise SMTPSenderRefused(code, resp, from_addr)
        senderrs: Any = {}
        to: Any = [to_addrs] if isinstance(to_addrs, str) else to_addrs
        n = 0
        for each in to:
            n += 1
            code, resp = self.rcpt(each, rcpt_options)
            if code != 250 and code != 251:
                senderrs[each] = (code, resp)
            if code == 421:
                self.close()
                raise SMTPRecipientsRefused(senderrs)
        if len(senderrs) == n:
            self._rset()
            raise SMTPRecipientsRefused(senderrs)
        code, resp = self.data(raw)
        if code != 250:
            if code == 421:
                self.close()
            else:
                self._rset()
            raise SMTPDataError(code, resp)
        return senderrs

    def send_message(self, msg: Any, from_addr: Any = None, to_addrs: Any = None, mail_options: Any = (),
                     rcpt_options: Any = ()) -> Any:
        """Send an email.message.Message; the addresses are its own unless given."""
        resent: Any = msg.get_all("Resent-Date")
        prefix = ""
        if resent is not None:
            if len(resent) != 1:
                raise ValueError("message has more than one 'Resent-' header block")
            prefix = "Resent-"
        if from_addr is None:
            f: Any = msg[prefix + "Sender"] if (prefix + "Sender") in msg else msg[prefix + "From"]
            from_addr = mailutils.getaddresses([f])[0][1]
        if to_addrs is None:
            fields: list = [f for f in (msg[prefix + "To"], msg[prefix + "Bcc"], msg[prefix + "Cc"]) if f is not None]
            to_addrs = [a[1] for a in mailutils.getaddresses(fields)]
        twin: Any = copy.copy(msg)
        del twin["Bcc"]
        del twin["Resent-Bcc"]
        international = False
        every: list = [from_addr]
        every.extend(to_addrs)
        for a in every:
            if not a.isascii():
                international = True
        if international:
            if not self.has_extn("smtputf8"):
                raise SMTPNotSupportedError("One or more source or delivery addresses require internationalized "
                                            "email support, but the server does not advertise the required SMTPUTF8 "
                                            "capability")
            mail_options = list(mail_options) + ["SMTPUTF8", "BODY=8BITMIME"]
        import io
        from email.generator import BytesGenerator
        out: Any = io.BytesIO()
        pol: Any = None
        if international:
            pol = msg.policy.clone(utf8=True)
        BytesGenerator(out, policy=pol).flatten(twin, linesep="\r\n")
        return self.sendmail(from_addr, to_addrs, out.getvalue(), mail_options, rcpt_options)

    def close(self) -> None:
        f: Any = self.file
        self.file = None
        if f:
            f.close()
        s: Any = self.sock
        self.sock = None
        if s:
            s.close()

    def quit(self) -> Any:
        res: Any = self.docmd("quit")
        self.ehlo_resp = None
        self.helo_resp = None
        self.esmtp_features = {}
        self.does_esmtp = False
        self.close()
        return res


class LMTP(SMTP):
    """The same over LMTP; a host with a slash is a Unix socket."""
    ehlo_msg = "lhlo"

    def __init__(self, host: Any = "", port: Any = LMTP_PORT, local_hostname: Any = None,
                 source_address: Any = None, timeout: Any = _UNSET):
        super().__init__(host, port, local_hostname=local_hostname, source_address=source_address, timeout=timeout)

    def connect(self, host: Any = "localhost", port: Any = 0, source_address: Any = None) -> Any:
        if host[0] != "/":
            return super().connect(host, port, source_address=source_address)
        if self.timeout is not None and self.timeout is not _UNSET and not self.timeout:
            raise ValueError("Non-blocking socket (timeout=0) is not supported")
        s: Any = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
        try:
            if self.timeout is not _UNSET:
                s.settimeout(self.timeout)
            s.connect(host)
        except OSError:
            s.close()
            raise
        self.sock = s
        self.file = None
        return self.getreply()
