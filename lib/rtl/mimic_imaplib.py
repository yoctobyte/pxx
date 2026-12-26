# SPDX-License-Identifier: 0BSD
# imaplib: a client for IMAP4rev1 mail servers. IMAP4_SSL, starttls and
# IMAP4_stream are in mimic__pxximaps.py, which a file that names one of them
# gets instead.
import binascii
import calendar
import random
import re
import socket
import time
from datetime import datetime, timedelta, timezone
from typing import Any

__all__ = ["IMAP4", "Internaldate2tuple", "Int2AP", "ParseFlags", "Time2Internaldate"]

CRLF = b"\r\n"
Debug = 0
IMAP4_PORT = 143
IMAP4_SSL_PORT = 993
AllowedVersions = ("IMAP4REV1", "IMAP4")
_MAXLINE = 1000000
_UNSET: Any = object()

_ALL = ("NONAUTH", "AUTH", "SELECTED", "LOGOUT")
_IN = ("AUTH", "SELECTED")
_BOX = ("SELECTED",)

Commands: dict = {
    "APPEND": _IN, "AUTHENTICATE": ("NONAUTH",), "CAPABILITY": _ALL, "CHECK": _BOX, "CLOSE": _BOX,
    "COPY": _BOX, "CREATE": _IN, "DELETE": _IN, "DELETEACL": _IN, "ENABLE": ("AUTH",),
    "EXAMINE": _IN, "EXPUNGE": _BOX, "FETCH": _BOX, "GETACL": _IN, "GETANNOTATION": _IN,
    "GETQUOTA": _IN, "GETQUOTAROOT": _IN, "IDLE": _IN, "MYRIGHTS": _IN, "LIST": _IN,
    "LOGIN": ("NONAUTH",), "LOGOUT": _ALL, "LSUB": _IN, "MOVE": _BOX, "NAMESPACE": _IN,
    "NOOP": _ALL, "PARTIAL": _BOX, "PROXYAUTH": ("AUTH",), "RENAME": _IN, "SEARCH": _BOX,
    "SELECT": _IN, "SETACL": _IN, "SETANNOTATION": _IN, "SETQUOTA": _IN, "SORT": _BOX,
    "STARTTLS": ("NONAUTH",), "STATUS": _IN, "STORE": _BOX, "SUBSCRIBE": _IN, "THREAD": _BOX,
    "UID": _BOX, "UNSUBSCRIBE": _IN, "UNSELECT": _BOX,
}

Months = " Jan Feb Mar Apr May Jun Jul Aug Sep Oct Nov Dec".split(" ")

_STATUS = re.compile(rb"\* (\d+) ([A-Z-]+)(?: (.*))?$", re.DOTALL)
_REPLY = re.compile(rb"\* ([A-Z-]+)(?: (.*))?$", re.DOTALL)
_MORE = re.compile(rb"\+(?: (.*))?$", re.DOTALL)
_CODE = re.compile(rb"\[([A-Z-]+)(?: ([^\]]*))?\]")
_LITERAL = re.compile(rb"\{(\d+)\}$")
_FLAGS = re.compile(rb"FLAGS \(([^\)]*)\)")
_DATE = re.compile(rb'INTERNALDATE "([ 0123][0-9])-([A-Z][a-z][a-z])-([0-9]{4}) '
                   rb'([0-9][0-9]):([0-9][0-9]):([0-9][0-9]) ([-+])([0-9][0-9])([0-9][0-9])"')


class IMAP4:
    """A connection to a server. A command answers (type, [data, ...]); data is
    bytes, or a pair (header, literal)."""

    class error(Exception):
        """The server or the caller is wrong."""

    class abort(error):
        """The connection is of no more use; a new one may be."""

    class readonly(abort):
        """The mailbox became read-only."""

    def __init__(self, host: Any = "", port: Any = IMAP4_PORT, timeout: Any = _UNSET):
        self.debug: int = Debug
        self.state: str = "LOGOUT"
        self.literal: Any = None             # what to send after the next command
        self.tagged_commands: dict = {}      # tag: its answer, None while there is none
        self.untagged_responses: dict = {}   # type: [data, ...]
        self.continuation_response: Any = b""
        self.is_readonly: Any = False
        self.tagnum: int = 0
        self.host: Any = host
        self.port: Any = port
        self.sock: Any = None
        self.file: Any = None
        self.capabilities: Any = ()
        self.PROTOCOL_VERSION: Any = None
        self.welcome: Any = None
        self.tagpre: bytes = b""
        self._encoding: str = "ascii"
        self._tls_established: bool = False
        self._idling: bool = False
        self._timeout: Any = timeout
        me: Any = self
        me.open(host, port, timeout)
        try:
            self._connect()
        except BaseException:
            try:
                me.shutdown()
            except OSError:
                pass
            raise

    def _connect(self):
        self.tagpre = Int2AP(random.randint(4096, 65535))
        self.welcome = self._get_response()
        if "PREAUTH" in self.untagged_responses:
            self.state = "AUTH"
        elif "OK" in self.untagged_responses:
            self.state = "NONAUTH"
        else:
            raise IMAP4.error(self.welcome)
        self._get_capabilities()
        for version in AllowedVersions:
            if version in self.capabilities:
                self.PROTOCOL_VERSION = version
                return
        raise IMAP4.error("server not IMAP4 compliant")

    def __enter__(self):
        return self

    def __exit__(self, *args):
        if self.state == "LOGOUT":
            return
        try:
            self.logout()
        except OSError:
            pass

    # -- the connection; a subclass may replace these

    def _create_socket(self, timeout: Any) -> Any:
        if timeout is not None and timeout is not _UNSET and not timeout:
            raise ValueError("Non-blocking socket (timeout=0) is not supported")
        host: Any = self.host if self.host else None
        if timeout is _UNSET or timeout is None:
            return socket.create_connection((host, self.port))
        return socket.create_connection((host, self.port), timeout)

    def open(self, host: Any = "", port: Any = IMAP4_PORT, timeout: Any = _UNSET):
        me: Any = self
        self.host = host
        self.port = port
        self.sock = me._create_socket(timeout)
        self.file = self.sock.makefile("rb")

    def read(self, size: int) -> bytes:
        """`size` bytes from the server."""
        return self.file.read(size)

    def readline(self) -> bytes:
        line: bytes = self.file.readline(_MAXLINE + 1)
        if len(line) > _MAXLINE:
            raise IMAP4.error("got more than %d bytes" % _MAXLINE)
        return line

    def send(self, data: Any):
        self.sock.sendall(data)

    def shutdown(self):
        """Closes the connection, whatever the server thinks of it."""
        if self.file is not None:
            self.file.close()
        try:
            self.sock.shutdown(socket.SHUT_RDWR)
        except OSError:
            pass                       # the other side was first
        finally:
            self.sock.close()

    def socket(self) -> Any:
        return self.sock

    # -- commands

    def recent(self) -> Any:
        """What came in unasked since the last time: (type, ["n"])."""
        typ, dat = self._untagged_response("OK", [None], "RECENT")
        if dat[-1]:
            return typ, dat
        self.noop()
        return self._untagged_response("OK", [None], "RECENT")

    def response(self, code: str) -> Any:
        """The data of an untagged answer of this kind, which is then forgotten."""
        typ, dat = self._untagged_response(code, [None], code.upper())
        return typ, dat

    def append(self, mailbox: Any, flags: Any, date_time: Any, message: Any) -> Any:
        if not mailbox:
            mailbox = "INBOX"
        if flags:
            if not (flags[0] == "(" and flags[-1] == ")"):
                flags = "(" + flags + ")"
        else:
            flags = None
        if date_time:
            date_time = Time2Internaldate(date_time)
        else:
            date_time = None
        self.literal = re.sub(rb"\r\n|\r|\n", CRLF, message)
        return self._simple_command("APPEND", mailbox, flags, date_time)

    def authenticate(self, mechanism: str, authobject: Any) -> Any:
        """authobject(challenge) gives the answer to each challenge of the server."""

        def answer(challenge: Any) -> Any:
            if challenge:
                challenge = binascii.a2b_base64(challenge)
            else:
                challenge = b""
            reply: Any = authobject(challenge)
            if reply is None:
                return b"*"            # give up
            if isinstance(reply, str):
                reply = reply.encode("ascii")
            return binascii.b2a_base64(reply, newline=False)

        self.literal = answer
        typ, dat = self._simple_command("AUTHENTICATE", mechanism.upper())
        if typ != "OK":
            raise IMAP4.error(dat[-1].decode("utf-8", "replace"))
        self.state = "AUTH"
        return typ, dat

    def capability(self) -> Any:
        typ, dat = self._simple_command("CAPABILITY")
        return self._untagged_response(typ, dat, "CAPABILITY")

    def check(self) -> Any:
        return self._simple_command("CHECK")

    def close(self) -> Any:
        """Closes the mailbox; what was marked deleted goes."""
        try:
            typ, dat = self._simple_command("CLOSE")
        finally:
            self.state = "AUTH"
        return typ, dat

    def unselect(self) -> Any:
        """...and nothing goes."""
        try:
            typ, dat = self._simple_command("UNSELECT")
        finally:
            self.state = "AUTH"
        return typ, dat

    def copy(self, message_set: Any, new_mailbox: Any) -> Any:
        return self._simple_command("COPY", message_set, new_mailbox)

    def create(self, mailbox: Any) -> Any:
        return self._simple_command("CREATE", mailbox)

    def delete(self, mailbox: Any) -> Any:
        return self._simple_command("DELETE", mailbox)

    def deleteacl(self, mailbox: Any, who: Any) -> Any:
        return self._simple_command("DELETEACL", mailbox, who)

    def enable(self, capability: Any) -> Any:
        if "ENABLE" not in self.capabilities:
            raise IMAP4.error("Server does not support ENABLE")
        typ, dat = self._simple_command("ENABLE", capability)
        if typ == "OK" and "UTF8=ACCEPT" in capability.upper():
            self._encoding = "utf-8"
        return typ, dat

    def expunge(self) -> Any:
        typ, dat = self._simple_command("EXPUNGE")
        return self._untagged_response(typ, dat, "EXPUNGE")

    def fetch(self, message_set: Any, message_parts: Any) -> Any:
        typ, dat = self._simple_command("FETCH", message_set, message_parts)
        return self._untagged_response(typ, dat, "FETCH")

    def getacl(self, mailbox: Any) -> Any:
        typ, dat = self._simple_command("GETACL", mailbox)
        return self._untagged_response(typ, dat, "ACL")

    def getannotation(self, mailbox: Any, entry: Any, attribute: Any) -> Any:
        typ, dat = self._simple_command("GETANNOTATION", mailbox, entry, attribute)
        return self._untagged_response(typ, dat, "ANNOTATION")

    def getquota(self, root: Any) -> Any:
        typ, dat = self._simple_command("GETQUOTA", root)
        return self._untagged_response(typ, dat, "QUOTA")

    def getquotaroot(self, mailbox: Any) -> Any:
        typ, dat = self._simple_command("GETQUOTAROOT", mailbox)
        typ, quota = self._untagged_response(typ, dat, "QUOTA")
        typ, root = self._untagged_response(typ, dat, "QUOTAROOT")
        return typ, [root, quota]

    def idle(self, duration: Any = None) -> Any:
        """`with M.idle(29 * 60) as idler: for typ, data in idler: ...`"""
        return Idler(self, duration)

    def list(self, directory: Any = '""', pattern: Any = "*") -> Any:
        typ, dat = self._simple_command("LIST", directory, pattern)
        return self._untagged_response(typ, dat, "LIST")

    def login(self, user: Any, password: Any) -> Any:
        typ, dat = self._simple_command("LOGIN", user, self._quote(password))
        if typ != "OK":
            raise IMAP4.error(dat[-1])
        self.state = "AUTH"
        return typ, dat

    def login_cram_md5(self, user: Any, password: Any) -> Any:
        """...without the password going over the wire."""

        def answer(challenge: Any) -> Any:
            import hmac
            key: Any = password.encode("utf-8") if isinstance(password, str) else password
            return user + " " + hmac.HMAC(key, challenge, "md5").hexdigest()

        return self.authenticate("CRAM-MD5", answer)

    def logout(self) -> Any:
        me: Any = self
        self.state = "LOGOUT"
        typ, dat = self._simple_command("LOGOUT")
        me.shutdown()
        return typ, dat

    def lsub(self, directory: Any = '""', pattern: Any = "*") -> Any:
        typ, dat = self._simple_command("LSUB", directory, pattern)
        return self._untagged_response(typ, dat, "LSUB")

    def myrights(self, mailbox: Any) -> Any:
        typ, dat = self._simple_command("MYRIGHTS", mailbox)
        return self._untagged_response(typ, dat, "MYRIGHTS")

    def namespace(self) -> Any:
        typ, dat = self._simple_command("NAMESPACE")
        return self._untagged_response(typ, dat, "NAMESPACE")

    def noop(self) -> Any:
        return self._simple_command("NOOP")

    def partial(self, message_num: Any, message_part: Any, start: Any, length: Any) -> Any:
        typ, dat = self._simple_command("PARTIAL", message_num, message_part, start, length)
        return self._untagged_response(typ, dat, "FETCH")

    def proxyauth(self, user: Any) -> Any:
        return self._simple_command("PROXYAUTH", user)

    def rename(self, oldmailbox: Any, newmailbox: Any) -> Any:
        return self._simple_command("RENAME", oldmailbox, newmailbox)

    def search(self, charset: Any, *criteria) -> Any:
        if charset:
            if self._encoding == "utf-8":
                raise IMAP4.error("Non-None charset not valid in UTF8 mode")
            typ, dat = self._simple_command("SEARCH", "CHARSET", charset, *criteria)
        else:
            typ, dat = self._simple_command("SEARCH", *criteria)
        return self._untagged_response(typ, dat, "SEARCH")

    def select(self, mailbox: Any = "INBOX", readonly: Any = False) -> Any:
        """Opens a mailbox; the data is the number of messages in it."""
        self.untagged_responses = {}
        self.is_readonly = readonly
        typ, dat = self._simple_command("EXAMINE" if readonly else "SELECT", mailbox)
        if typ != "OK":
            self.state = "AUTH"
            return typ, dat
        self.state = "SELECTED"
        if "READ-ONLY" in self.untagged_responses and not readonly:
            raise IMAP4.readonly(str(mailbox) + " is not writable")
        return typ, self.untagged_responses.get("EXISTS", [None])

    def setacl(self, mailbox: Any, who: Any, what: Any) -> Any:
        return self._simple_command("SETACL", mailbox, who, what)

    def setannotation(self, *args) -> Any:
        typ, dat = self._simple_command("SETANNOTATION", *args)
        return self._untagged_response(typ, dat, "ANNOTATION")

    def setquota(self, root: Any, limits: Any) -> Any:
        typ, dat = self._simple_command("SETQUOTA", root, limits)
        return self._untagged_response(typ, dat, "QUOTA")

    def sort(self, sort_criteria: Any, charset: Any, *search_criteria) -> Any:
        if not (sort_criteria[0] == "(" and sort_criteria[-1] == ")"):
            sort_criteria = "(" + sort_criteria + ")"
        typ, dat = self._simple_command("SORT", sort_criteria, charset, *search_criteria)
        return self._untagged_response(typ, dat, "SORT")

    def status(self, mailbox: Any, names: Any) -> Any:
        typ, dat = self._simple_command("STATUS", mailbox, names)
        return self._untagged_response(typ, dat, "STATUS")

    def store(self, message_set: Any, command: Any, flags: Any) -> Any:
        if not (flags[0] == "(" and flags[-1] == ")"):
            flags = "(" + flags + ")"
        typ, dat = self._simple_command("STORE", message_set, command, flags)
        return self._untagged_response(typ, dat, "FETCH")

    def subscribe(self, mailbox: Any) -> Any:
        return self._simple_command("SUBSCRIBE", mailbox)

    def thread(self, threading_algorithm: Any, charset: Any, *search_criteria) -> Any:
        typ, dat = self._simple_command("THREAD", threading_algorithm, charset, *search_criteria)
        return self._untagged_response(typ, dat, "THREAD")

    def uid(self, command: str, *args) -> Any:
        """A command whose message numbers are UIDs."""
        command = command.upper()
        if command not in Commands:
            raise IMAP4.error("Unknown IMAP4 UID command: " + command)
        if self.state not in Commands[command]:
            raise IMAP4.error(_illegal(command, self.state))
        typ, dat = self._simple_command("UID", command, *args)
        name = command if command in ("SEARCH", "SORT", "THREAD") else "FETCH"
        return self._untagged_response(typ, dat, name)

    def unsubscribe(self, mailbox: Any) -> Any:
        return self._simple_command("UNSUBSCRIBE", mailbox)

    def xatom(self, name: str, *args) -> Any:
        """A command this module does not know, in the state it is used in."""
        name = name.upper()
        if name not in Commands:
            Commands[name] = (self.state,)
        return self._simple_command(name, *args)

    # -- how commands and answers go

    def _simple_command(self, name: str, *args) -> Any:
        return self._command_complete(name, self._command(name, *args))

    def _command(self, name: str, *args) -> bytes:
        me: Any = self
        if self.state not in Commands[name]:
            self.literal = None
            raise IMAP4.error(_illegal(name, self.state))
        for typ in ("OK", "NO", "BAD"):
            if typ in self.untagged_responses:
                del self.untagged_responses[typ]
        if "READ-ONLY" in self.untagged_responses and not self.is_readonly:
            raise IMAP4.readonly("mailbox status changed to READ-ONLY")
        tag = self._new_tag()
        data: bytes = tag + b" " + name.encode(self._encoding)
        for arg in args:
            if arg is None:
                continue
            if isinstance(arg, str):
                arg = arg.encode(self._encoding)
            data = data + b" " + arg
        literal: Any = self.literal
        asked: Any = None
        if literal is not None:
            self.literal = None
            if callable(literal):
                asked = literal            # it answers the server's challenges
            else:
                data = data + b" {" + str(len(literal)).encode() + b"}"
        if self.debug >= 4:
            self._mesg("> " + repr(data))
        try:
            me.send(data + CRLF)
        except OSError as val:
            raise IMAP4.abort("socket error: " + str(val))
        if literal is None:
            return tag
        while True:
            while self._get_response():
                if self.tagged_commands[tag]:
                    return tag             # no, before it had the literal
            if asked is not None:
                literal = asked(self.continuation_response)
            try:
                me.send(literal)
                me.send(CRLF)
            except OSError as val:
                raise IMAP4.abort("socket error: " + str(val))
            if asked is None:
                return tag

    def _command_complete(self, name: str, tag: bytes) -> Any:
        leaving = name == "LOGOUT"
        if not leaving:
            self._check_bye()
        try:
            typ, data = self._get_tagged_response(tag, leaving)
        except IMAP4.abort as val:
            raise IMAP4.abort("command: " + name + " => " + str(val))
        except IMAP4.error as val:
            raise IMAP4.error("command: " + name + " => " + str(val))
        if not leaving:
            self._check_bye()
        if typ == "BAD":
            raise IMAP4.error(name + " command error: " + typ + " " + repr(data))
        return typ, data

    def _get_capabilities(self):
        typ, dat = self.capability()
        if dat == [None]:
            raise IMAP4.error("no CAPABILITY response from server")
        self.capabilities = tuple(str(dat[-1], self._encoding).upper().split())

    def _append_untagged(self, typ: str, dat: Any):
        if dat is None:
            dat = b""
        if typ in self.untagged_responses:
            self.untagged_responses[typ].append(dat)
        else:
            self.untagged_responses[typ] = [dat]

    def _check_bye(self):
        bye: Any = self.untagged_responses.get("BYE")
        if bye:
            raise IMAP4.abort(bye[-1].decode(self._encoding, "replace"))

    def _get_response(self) -> Any:
        """Reads one answer and files it; None for a request to go on."""
        me: Any = self
        resp: bytes = self._get_line()
        if resp.startswith(self.tagpre):
            m: Any = re.match(rb"([A-P]+\d+) ([A-Z]+) (.*)", resp, re.DOTALL)
            if m:
                tag = m.group(1)
                if tag not in self.tagged_commands:
                    raise IMAP4.abort("unexpected tagged response: " + repr(resp))
                self.tagged_commands[tag] = (str(m.group(2), self._encoding), [m.group(3)])
                return resp
        typ: Any = None
        dat: Any = None
        m = _REPLY.match(resp)
        if m:
            typ = m.group(1)
            dat = m.group(2)
        else:
            m = _STATUS.match(resp)
            if m is None:
                m = _MORE.match(resp)
                if m:
                    self.continuation_response = m.group(1)
                    return None
                raise IMAP4.abort("unexpected response: " + repr(resp))
            typ = m.group(2)
            dat = m.group(1)
            if m.group(3):
                dat = dat + b" " + m.group(3)
        kind = str(typ, self._encoding)
        if dat is None:
            dat = b""
        while True:
            m = _LITERAL.search(dat)
            if m is None:
                break
            self._append_untagged(kind, (dat, me.read(int(m.group(1)))))
            dat = self._get_line()         # the rest of the answer
        self._append_untagged(kind, dat)
        if kind in ("OK", "NO", "BAD"):
            m = _CODE.match(dat)
            if m:
                self._append_untagged(str(m.group(1), self._encoding), m.group(2))
        return resp

    def _get_tagged_response(self, tag: bytes, expect_bye: bool = False) -> Any:
        while True:
            result: Any = self.tagged_commands[tag]
            if result is not None:
                del self.tagged_commands[tag]
                return result
            if expect_bye and "BYE" in self.untagged_responses:
                return "BYE", self.untagged_responses.pop("BYE")
            self._check_bye()
            self._get_response()

    def _get_line(self) -> bytes:
        me: Any = self
        line: bytes = me.readline()
        if not line:
            raise IMAP4.abort("socket error: EOF")
        if not line.endswith(CRLF):
            raise IMAP4.abort("socket error: unterminated line: " + repr(line))
        line = line[:-2]
        if self.debug >= 4:
            self._mesg("< " + repr(line))
        return line

    def _new_tag(self) -> bytes:
        tag: bytes = self.tagpre + str(self.tagnum).encode()
        self.tagnum = self.tagnum + 1
        self.tagged_commands[tag] = None
        return tag

    def _quote(self, arg: str) -> str:
        return '"' + arg.replace("\\", "\\\\").replace('"', '\\"') + '"'

    def _untagged_response(self, typ: str, dat: Any, name: str) -> Any:
        if typ == "NO":
            return typ, dat
        if name not in self.untagged_responses:
            return typ, [None]
        return typ, self.untagged_responses.pop(name)

    def _mesg(self, text: str):
        import sys
        sys.stderr.write("  " + time.strftime("%M:%S") + " " + text + "\n")


def _illegal(name: str, state: str) -> str:
    return ("command " + name + " illegal in state " + state + ", only allowed in states " +
            ", ".join(Commands[name]))


class Idler:
    """The answers a server sends of its own accord while it idles (RFC 2177)."""

    def __init__(self, imap: Any, duration: Any = None):
        if "IDLE" not in imap.capabilities:
            raise IMAP4.error("Server does not support IMAP4 IDLE")
        if duration is not None and not imap.sock:
            raise IMAP4.error("duration requires a socket connection")
        self._duration: Any = duration
        self._deadline: Any = None
        self._imap: Any = imap
        self._tag: Any = None
        self._saved: Any = None
        self._had: Any = None
        self._before: str = ""

    def __enter__(self) -> Any:
        imap: Any = self._imap
        if imap._idling or self._tag:
            raise IMAP4.error("Already idling")
        self._had = imap.untagged_responses      # what came before is not ours
        imap.untagged_responses = {}
        self._tag = imap._command("IDLE")
        try:
            while imap._get_response():
                if imap.tagged_commands[self._tag]:
                    typ, data = imap._command_complete("IDLE", self._tag)
                    raise IMAP4.error("IDLE command error: " + typ + " " + repr(data))
        except BaseException:
            self._restore()
            raise
        imap._idling = True
        self._before = imap.state
        imap.state = "IDLING"
        self._saved = imap.sock.gettimeout()
        if self._duration is not None:
            self._deadline = time.monotonic() + self._duration
        return self

    def _restore(self):
        imap: Any = self._imap
        fresh: Any = imap.untagged_responses
        imap.untagged_responses = self._had
        for typ, dat in fresh.items():
            for d in dat:
                imap._append_untagged(typ, d)
        self._tag = None

    def __iter__(self):
        return self

    def _pop(self, timeout: Any, default: Any = ("", None)) -> Any:
        """The next answer, waiting for it `timeout` seconds, for ever with None."""
        imap: Any = self._imap
        if imap.state != "IDLING":
            raise IMAP4.error("_pop() only works during IDLE")
        while not imap.untagged_responses:
            if timeout is not None and timeout <= 0:
                timeout = 0.0
            imap.sock.settimeout(None if timeout is None else max(timeout, 0.001))
            try:
                imap._get_response()
            except TimeoutError:
                # the file object refuses to go on after a timeout
                imap.file = imap.sock.makefile("rb")
                return default
            finally:
                imap.sock.settimeout(self._saved)
        for typ in imap.untagged_responses:
            data: Any = imap.untagged_responses[typ]
            first: Any = data.pop(0)
            if not data:
                del imap.untagged_responses[typ]
            return typ, [first]
        return default

    def __next__(self) -> Any:
        left: Any = None
        if self._deadline is not None:
            left = self._deadline - time.monotonic()
        typ, data = self._pop(left)
        if not typ:
            raise StopIteration
        return typ, data

    def burst(self, interval: Any = 0.1) -> Any:
        """The next answer, and those that follow within `interval` of the one before."""
        try:
            got: Any = self.__next__()
        except StopIteration:
            return
        while got[0]:
            yield got
            got = self._pop(interval)

    def __exit__(self, exc_type: Any, exc_val: Any, exc_tb: Any) -> Any:
        imap: Any = self._imap
        tag: Any = self._tag
        imap._idling = False
        imap.state = self._before
        self._restore()
        try:
            imap.send(b"DONE" + CRLF)
            typ, data = imap._command_complete("IDLE", tag)
        except OSError:
            if exc_type is None:
                raise
        return False


def Internaldate2tuple(resp: Any) -> Any:
    """The local time of an INTERNALDATE in a FETCH answer, None without one."""
    m: Any = _DATE.search(resp)
    if m is None:
        return None
    month = Months.index(m.group(2).decode("ascii"))
    zone = (int(m.group(8)) * 60 + int(m.group(9))) * 60
    if m.group(7) == b"-":
        zone = -zone
    utc = calendar.timegm((int(m.group(3)), month, int(m.group(1)), int(m.group(4)),
                           int(m.group(5)), int(m.group(6)), -1, -1, -1)) - zone
    return time.localtime(utc)


def Int2AP(num: Any) -> bytes:
    """A number in base 16 with the digits A to P."""
    val = b""
    n: int = int(abs(num))
    while n:
        val = b"ABCDEFGHIJKLMNOP"[n % 16:n % 16 + 1] + val
        n = n // 16
    return val


def ParseFlags(resp: Any) -> Any:
    """The flags in a FLAGS answer."""
    m: Any = _FLAGS.search(resp)
    if m is None:
        return ()
    return tuple(m.group(1).split())


def Time2Internaldate(date_time: Any) -> str:
    """A time (seconds, a time tuple, a datetime with a zone) as IMAP writes it."""
    when: Any = None
    if isinstance(date_time, (int, float)):
        when = datetime.fromtimestamp(date_time, timezone.utc).astimezone()
    elif isinstance(date_time, (tuple, time.struct_time)):
        gmtoff: Any = getattr(date_time, "tm_gmtoff", None)
        t: Any = date_time
        if gmtoff is None:
            dst: Any = t[8]
            if dst < 0:
                dst = time.localtime(time.mktime(date_time))[8]
            gmtoff = -(time.altzone if dst else time.timezone)
        when = datetime(t[0], t[1], t[2], t[3], t[4], t[5], 0, timezone(timedelta(seconds=gmtoff)))
    elif isinstance(date_time, datetime):
        if date_time.tzinfo is None:
            raise ValueError("date_time must be aware")
        when = date_time
    elif isinstance(date_time, str) and date_time[:1] == '"' and date_time[-1:] == '"':
        return date_time                   # as it should be already
    else:
        raise ValueError("date_time not of a known type")
    return when.strftime('"%d-') + Months[when.month] + when.strftime('-%Y %H:%M:%S %z"')
