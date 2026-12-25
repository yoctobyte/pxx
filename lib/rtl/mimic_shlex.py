# SPDX-License-Identifier: 0BSD
"""mimic_shlex -- CPython's `shlex`: split, join, quote and the tokenizer.

Reached as `import shlex`, which the NilPy import resolver maps to this file.
test/test_nilpy_shlex.npy compares it with CPython.
"""
import io
import os
import sys
from typing import Any

_SAFE = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789@%+=:,./-_"


def quote(s):
    """s as one word of a shell command."""
    if not s:
        return "''"
    for c in s:
        if c not in _SAFE:
            return "'" + s.replace("'", "'\"'\"'") + "'"
    return s


def join(split_command):
    return " ".join([quote(a) for a in split_command])


def split(s, comments=False, posix=True):
    """The words of s, by the shell's quoting rules."""
    if s is None:
        raise ValueError("s argument must not be None")
    if not posix:
        lex = shlex(s, posix=False)
        lex.whitespace_split = True
        if not comments:
            lex.commenters = ""
        return list(lex)
    out = []
    word = []
    have = False                 # a word has begun, perhaps an empty one
    i = 0
    n = len(s)
    while i < n:
        c = s[i]
        i += 1
        if c in " \t\r\n":
            if have:
                out.append("".join(word))
                word = []
                have = False
        elif c == "#" and comments:
            if have:
                out.append("".join(word))
                word = []
                have = False
            while i < n and s[i] != "\n":
                i += 1
        elif c == "\\":
            if i >= n:
                raise ValueError("No escaped character")
            word.append(s[i])
            i += 1
            have = True
        elif c == "'" or c == '"':
            have = True
            while True:
                if i >= n:
                    raise ValueError("No closing quotation")
                x = s[i]
                i += 1
                if x == c:
                    break
                if x == "\\" and c == '"':
                    if i >= n:
                        raise ValueError("No escaped character")
                    # within double quotes it only escapes itself and the quote
                    if s[i] != '"' and s[i] != "\\":
                        word.append("\\")
                    word.append(s[i])
                    i += 1
                else:
                    word.append(x)
        else:
            word.append(c)
            have = True
    if have:
        out.append("".join(word))
    return out


_LETTERS = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_"

# where the reader stands
_BETWEEN = 0
_WORD = 1
_QUOTE = 2                   # self._mark is the quote it began with
_ESCAPED = 3                 # self._mark is the escape character
_PUNCT = 4
_END = 5


class shlex:
    """Reads words, quoted strings and punctuation off a text or a stream."""

    def __init__(self, instream: Any = None, infile: Any = None, posix=False,
                 punctuation_chars: Any = False):
        if isinstance(instream, str):
            instream = io.StringIO(instream)
        if instream is not None:
            self.instream: Any = instream
            self.infile: Any = infile
        else:
            self.instream = sys.stdin
            self.infile = None
        self.posix = posix
        self.eof: Any = None if posix else ""
        self.commenters = "#"
        self.wordchars = _LETTERS
        if posix:
            for i in range(0xDF, 0x100):
                if i != 0xF7:
                    self.wordchars += chr(i)
            for i in range(0xC0, 0xDF):
                if i != 0xD7:
                    self.wordchars += chr(i)
        self.whitespace = " \t\r\n"
        self.whitespace_split = False
        self.quotes = "'\""
        self.escape = "\\"
        self.escapedquotes = "\""
        self.pushback: Any = []       # tokens, the next one last
        self.lineno = 1
        self.debug = 0
        self.token: Any = ""
        self.filestack: Any = []
        self.source: Any = None
        if not punctuation_chars:
            self._punctuation_chars = ""
        elif punctuation_chars is True:
            self._punctuation_chars = "();<>|&"
        else:
            self._punctuation_chars = str(punctuation_chars)
        self._chars: Any = []         # characters given back, the next one last
        if self._punctuation_chars:
            for c in "~-./*?=":
                if c not in self.wordchars:
                    self.wordchars += c
            for c in self._punctuation_chars:
                self.wordchars = self.wordchars.replace(c, "")
        self._at = _BETWEEN
        self._mark = ""

    @property
    def punctuation_chars(self):
        return self._punctuation_chars

    @property
    def state(self) -> Any:
        if self._at == _END:
            return None
        if self._at == _BETWEEN:
            return " "
        if self._at == _WORD:
            return "a"
        if self._at == _PUNCT:
            return "c"
        return self._mark

    def push_token(self, tok: Any):
        self.pushback.append(tok)

    def push_source(self, newstream: Any, newfile: Any = None):
        if isinstance(newstream, str):
            newstream = io.StringIO(newstream)
        self.filestack.append((self.infile, self.instream, self.lineno))
        self.infile = newfile
        self.instream = newstream
        self.lineno = 1

    def pop_source(self):
        self.instream.close()
        self.infile, self.instream, self.lineno = self.filestack.pop()
        self._at = _BETWEEN

    def get_token(self) -> Any:
        if self.pushback:
            return self.pushback.pop()
        raw: Any = self.read_token()
        if self.source is not None:
            while raw == self.source:
                spec: Any = self.sourcehook(self.read_token())
                if spec:
                    self.push_source(spec[1], spec[0])
                raw = self.get_token()
        while raw == self.eof:
            if not self.filestack:
                return self.eof
            self.pop_source()
            raw = self.get_token()
        return raw

    def _skip_comment(self):
        self.instream.readline()
        self.lineno += 1

    def read_token(self) -> Any:
        word = ""
        quoted = False
        back = _BETWEEN               # where an escape returns to
        quote = ""
        punct = self._punctuation_chars
        while True:
            if self._chars:
                c = self._chars.pop()
            else:
                c = self.instream.read(1)
            if c == "\n":
                self.lineno += 1
            at = self._at
            if at == _END:
                word = ""
                break
            if at == _QUOTE:
                quoted = True
                if c == "":
                    raise ValueError("No closing quotation")
                if c == self._mark:
                    if not self.posix:
                        word += c
                        self._at = _BETWEEN
                        break
                    self._at = _WORD
                elif self.posix and c in self.escape and self._mark in self.escapedquotes:
                    back = _QUOTE
                    quote = self._mark
                    self._at = _ESCAPED
                    self._mark = c
                else:
                    word += c
                continue
            if at == _ESCAPED:
                if c == "":
                    raise ValueError("No escaped character")
                # in quotes it only escapes itself and the quote
                if back == _QUOTE and c != self._mark and c != quote:
                    word += self._mark
                word += c
                self._at = back
                self._mark = quote
                continue
            # between words, in a word, or in a run of punctuation
            if c == "":
                self._at = _END
                break
            if c in self.whitespace:
                self._at = _BETWEEN
                if word or (self.posix and quoted):
                    break
                continue
            if c in self.commenters:
                self._skip_comment()
                if at != _BETWEEN and self.posix:
                    self._at = _BETWEEN
                    if word or quoted:
                        break
                continue
            if at == _PUNCT:
                if c in punct:
                    word += c
                    continue
                self._chars.append(c)
                self._at = _BETWEEN
                break
            if self.posix and c in self.escape:
                back = _WORD
                quote = ""
                self._at = _ESCAPED
                self._mark = c
            elif at == _BETWEEN:
                if c in self.wordchars:
                    word = c
                    self._at = _WORD
                elif c in punct:
                    word = c
                    self._at = _PUNCT
                elif c in self.quotes:
                    if not self.posix:
                        word = c
                    self._at = _QUOTE
                    self._mark = c
                elif self.whitespace_split:
                    word = c
                    self._at = _WORD
                else:
                    word = c
                    break
            elif self.posix and c in self.quotes:
                self._at = _QUOTE
                self._mark = c
            elif (c in self.wordchars or c in self.quotes
                  or (self.whitespace_split and c not in punct)):
                word += c
            else:
                # it ends the word, and is a token of its own
                if punct:
                    self._chars.append(c)
                else:
                    self.pushback.insert(0, c)
                self._at = _BETWEEN
                if word or (self.posix and quoted):
                    break
        if self.posix and not quoted and word == "":
            return None
        return word

    def sourcehook(self, newfile: Any) -> Any:
        """The name and the open stream of a file that is to be included."""
        if newfile[0] == '"':
            newfile = newfile[1:-1]
        if isinstance(self.infile, str) and not os.path.isabs(newfile):
            newfile = os.path.join(os.path.dirname(self.infile), newfile)
        return (newfile, open(newfile, "r"))

    def error_leader(self, infile: Any = None, lineno: Any = None):
        if infile is None:
            infile = self.infile
        if lineno is None:
            lineno = self.lineno
        return '"' + str(infile) + '", line ' + str(lineno) + ": "

    def __iter__(self):
        return self

    def __next__(self) -> Any:
        token: Any = self.get_token()
        if token == self.eof:
            raise StopIteration
        return token
