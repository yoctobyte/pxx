# SPDX-License-Identifier: 0BSD
# email.parser: a message out of its text.
import re
from typing import Any

import email_errors as errors
from _pxxemail import Message

__all__ = ["Parser", "HeaderParser", "BytesParser", "BytesHeaderParser",
           "FeedParser", "BytesFeedParser"]

_LINES: Any = re.compile(r"[^\r\n]*(?:\r\n|\r|\n)|[^\r\n]+")
_HEADER: Any = re.compile(r"^(?:From |[\x21-\x39\x3b-\x7e]*:|[\t ])")


def _cut(line: str) -> str:
    """Without its end of line."""
    if line.endswith("\r\n"):
        return line[:-2]
    if line.endswith("\n") or line.endswith("\r"):
        return line[:-1]
    return line


class _Reader:
    """Builds the messages. `factory` makes an empty one."""

    def __init__(self, factory: Any, headersonly: bool):
        self._make: Any = factory
        self._short: bool = headersonly

    def build(self, lines: list) -> Any:
        msg: Any = self._make()
        self._fill(msg, lines)
        return msg

    def _sub(self, lines: list, kind: str) -> Any:
        msg: Any = self._make()
        if kind:
            msg.set_default_type(kind)
        self._fill(msg, lines)
        return msg

    def _headers(self, msg: Any, lines: list) -> int:
        """Reads the headers; the index of the first line of the body."""
        n = len(lines)
        i = 0
        cur: list = []
        while i < n:
            line: str = lines[i]
            if not _HEADER.match(line):
                if _cut(line):
                    msg.defects.append(errors.MissingHeaderBodySeparatorDefect())
                else:
                    i += 1
                break
            if line[0] in " \t":
                if cur:
                    cur.append(line)
                else:
                    msg.defects.append(errors.FirstHeaderLineIsContinuationDefect(line))
                i += 1
                continue
            if cur:
                self._store(msg, cur)
                cur = []
            if line.startswith("From "):
                if i == 0:
                    msg.set_unixfrom(_cut(line))
                elif i == n - 1:
                    return i
                else:
                    msg.defects.append(errors.MisplacedEnvelopeHeaderDefect(line))
            elif line[0] == ":":
                msg.defects.append(errors.InvalidHeaderDefect("Missing header name."))
            else:
                cur = [line]
            i += 1
        if cur:
            self._store(msg, cur)
        return i

    def _store(self, msg: Any, rows: list) -> None:
        text: str = "".join(rows)
        at = text.index(":")
        msg.set_raw(text[:at], text[at + 1:].lstrip(" \t\r\n").rstrip("\r\n"))

    def _fill(self, msg: Any, lines: list) -> None:
        i = self._headers(msg, lines)
        body: list = lines[i:]
        if self._short:
            msg.set_payload("".join(body))
            return
        kind: str = msg.get_content_type()
        if kind == "message/delivery-status":
            # blocks of headers with an empty line between them
            block: list = []
            for line in body + [""]:
                if not _cut(line):
                    if line:
                        block.append(line)
                    if block or line:
                        msg.attach(self._sub(block, "text/plain"))
                    block = []
                else:
                    block.append(line)
            return
        if msg.get_content_maintype() == "message":
            msg.attach(self._sub(body, ""))
            return
        if msg.get_content_maintype() == "multipart":
            self._parts(msg, body)
            if not msg.is_multipart():
                msg.defects.append(errors.MultipartInvariantViolationDefect())
            return
        msg.set_payload("".join(body))

    def _parts(self, msg: Any, body: list) -> None:
        boundary: Any = msg.get_boundary()
        if boundary is None:
            msg.defects.append(errors.NoBoundaryInMultipartDefect())
            msg.set_payload("".join(body))
            return
        if str(msg.get("content-transfer-encoding", "8bit")).lower() not in ("7bit", "8bit", "binary"):
            msg.defects.append(errors.InvalidMultipartContentTransferEncodingDefect())
        mark: str = "--" + boundary
        kind = "message/rfc822" if msg.get_content_type() == "multipart/digest" else ""
        before: list = []
        part: list = []
        inside = False
        ended = False
        i = 0
        n = len(body)
        while i < n:
            line: str = body[i]
            i += 1
            if line.startswith(mark):
                rest = line[len(mark):]
                last = rest.startswith("--")
                if last:
                    rest = rest[2:]
                if not rest.strip(" \t\r\n"):
                    if inside:
                        msg.attach(self._sub(self._trim(part), kind))
                        part = []
                    elif before:
                        before[-1] = _cut(before[-1])
                        msg.preamble = "".join(before)
                    if last and inside:
                        ended = True
                        break
                    inside = True
                    continue
            if inside:
                part.append(line)
            else:
                before.append(line)
        if not inside:
            msg.defects.append(errors.StartBoundaryNotFoundDefect())
            msg.set_payload("".join(before))
            msg.epilogue = ""
            return
        if not ended:
            msg.defects.append(errors.CloseBoundaryNotFoundDefect())
            msg.attach(self._sub(self._trim(part), kind))
            return
        msg.epilogue = "".join(body[i:])

    def _trim(self, part: list) -> list:
        """The end of line in front of a boundary belongs to the boundary."""
        if part:
            part[-1] = _cut(part[-1])
            if not part[-1]:
                part.pop()
        return part


class Parser:
    def __init__(self, _class: Any = None, *, policy: Any = None):
        self._class: Any = _class
        self.policy: Any = policy

    def _new(self) -> Any:
        make: Any = self._class
        if self.policy is None:
            return Message() if make is None else make()
        if make is None:
            make = self.policy.message_factory
        if make is None:
            return Message(self.policy)
        return make(policy=self.policy)

    def parsestr(self, text: str, headersonly: Any = False) -> Any:
        return _Reader(self._new, bool(headersonly)).build(_LINES.findall(text))

    def parse(self, fp: Any, headersonly: Any = False) -> Any:
        return self.parsestr(fp.read(), headersonly)


class HeaderParser(Parser):
    def parsestr(self, text: str, headersonly: Any = True) -> Any:
        return _Reader(self._new, True).build(_LINES.findall(text))


class BytesParser:
    def __init__(self, _class: Any = None, *, policy: Any = None):
        self.parser: Any = Parser(_class, policy=policy)

    def parsebytes(self, text: Any, headersonly: Any = False) -> Any:
        return self.parser.parsestr(text.decode("ascii", "surrogateescape"), headersonly)

    def parse(self, fp: Any, headersonly: Any = False) -> Any:
        return self.parsebytes(fp.read(), headersonly)


class BytesHeaderParser(BytesParser):
    def parsebytes(self, text: Any, headersonly: Any = True) -> Any:
        return self.parser.parsestr(text.decode("ascii", "surrogateescape"), True)


class FeedParser:
    """Takes the text in pieces; close() answers with the message."""

    def __init__(self, _factory: Any = None, *, policy: Any = None):
        self._parser: Any = Parser(_factory, policy=policy)
        self._got: list = []

    def feed(self, data: Any) -> None:
        self._got.append(data)

    def close(self) -> Any:
        return self._parser.parsestr("".join(self._got))


class BytesFeedParser(FeedParser):
    def feed(self, data: Any) -> None:
        self._got.append(data.decode("ascii", "surrogateescape"))
