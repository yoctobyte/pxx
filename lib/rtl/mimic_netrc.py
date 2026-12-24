# SPDX-License-Identifier: 0BSD
"""netrc for Nil Python: read a .netrc file with logins per machine."""
import os
import stat
from typing import Any


class NetrcParseError(Exception):
    """A mistake in the file, with its name and line."""

    def __init__(self, msg, filename=None, lineno=None):
        self.filename = filename
        self.lineno = lineno
        self.msg = msg
        super().__init__(msg)

    def __str__(self):
        return "%s (%s, line %s)" % (self.msg, self.filename, self.lineno)


class _Words:
    """The words of the file; quotes and backslashes keep blanks together."""

    def __init__(self, text: str):
        self.text: str = text
        self.at = 0
        self.lineno = 1
        self.back = []

    def char(self) -> str:
        c = self.text[self.at:self.at + 1]
        self.at += 1
        if c == "\n":
            self.lineno += 1
        return c

    def line(self) -> str:
        e = self.text.find("\n", self.at)
        e = len(self.text) if e < 0 else e + 1
        r = self.text[self.at:e]
        self.at = e
        return r

    def word(self) -> str:
        if self.back:
            return self.back.pop(0)
        out = ""
        while True:
            c = self.char()
            if c == "":
                return out
            if c in "\n\t\r ":
                continue
            if c == '"':
                while True:
                    c = self.char()
                    if c == "" or c == '"':
                        return out
                    if c == "\\":
                        c = self.char()
                    out += c
            if c == "\\":
                c = self.char()
            out += c
            while True:
                c = self.char()
                if c == "" or c in "\n\t\r ":
                    return out
                if c == "\\":
                    c = self.char()
                out += c


class netrc:
    def __init__(self, file: Any = None):
        default = file is None
        if default:
            file = os.path.join(os.path.expanduser("~"), ".netrc")
        self.hosts = {}
        self.macros = {}
        with open(file, encoding="utf-8") as f:
            text: str = f.read()
            self._parse(file, text, default)

    def _parse(self, file: Any, text: str, default):
        words = _Words(text)
        while True:
            first = words.word()
            if not first:
                break
            if first[0] == "#":
                if words.text[words.at - 1:words.at] != "\n":
                    words.line()
                continue
            if first == "machine":
                name = words.word()
            elif first == "default":
                name = "default"
            elif first == "macdef":
                name = words.word()
                lines = []
                while True:
                    line = words.line()
                    if not line:
                        raise NetrcParseError("Macro definition missing null line terminator.", file, words.lineno)
                    if line == "\n":
                        break
                    lines.append(line)
                self.macros[name] = lines
                continue
            else:
                raise NetrcParseError("bad toplevel token %r" % first, file, words.lineno)
            if not name:
                raise NetrcParseError("missing %r name" % first, file, words.lineno)
            login = ""
            account = ""
            password = ""
            self.hosts[name] = ("", "", "")
            while True:
                was = words.lineno
                key = words.word()
                if key.startswith("#"):
                    if words.lineno == was:
                        words.line()
                    continue
                if key in ("", "machine", "default", "macdef"):
                    if key:
                        words.back.append(key)
                    break
                if key == "login" or key == "user":
                    login = words.word()
                elif key == "account":
                    account = words.word()
                elif key == "password":
                    password = words.word()
                else:
                    raise NetrcParseError("bad follower token %r" % key, file, words.lineno)
            self.hosts[name] = (login, account, password)
            if default and login != "anonymous" and login:
                self._check(file)

    def _check(self, file: Any):
        """The user's own file may hold a password only when no one else can read it."""
        st = os.stat(file)
        if st.st_uid != os.getuid():
            raise NetrcParseError("~/.netrc file owner (uid %d) does not match current user (uid %d)" % (st.st_uid, os.getuid()))
        if st.st_mode & (stat.S_IRWXG | stat.S_IRWXO):
            raise NetrcParseError("~/.netrc access too permissive: access permissions must restrict access to only the owner")

    def authenticators(self, host) -> Any:
        """(login, account, password) for the host or the default, else None."""
        if host in self.hosts:
            return self.hosts[host]
        if "default" in self.hosts:
            return self.hosts["default"]
        return None

    def __repr__(self):
        out = ""
        for host in self.hosts:
            login, account, password = self.hosts[host]
            out += "machine %s\n\tlogin %s\n" % (host, login)
            if account:
                out += "\taccount %s\n" % account
            out += "\tpassword %s\n" % password
        for name in self.macros:
            out += "macdef %s\n" % name
            for line in self.macros[name]:
                out += line
            out += "\n"
        return out
