# SPDX-License-Identifier: 0BSD
# email.generator: writes a message to a file.
from typing import Any

from _pxxemail import _Writer

__all__ = ["Generator", "DecodedGenerator", "BytesGenerator"]


class Generator:
    _binary = False

    def __init__(self, outfp: Any, mangle_from_: Any = None, maxheaderlen: Any = None, *, policy: Any = None):
        self._fp: Any = outfp
        self._mangle_from_: Any = (True if policy is None else policy.mangle_from_) if mangle_from_ is None else mangle_from_
        self.maxheaderlen: Any = maxheaderlen
        self.policy: Any = policy

    def write(self, s: Any) -> None:
        self._fp.write(s)

    def _put(self, text: str) -> None:
        self._fp.write(text)

    def flatten(self, msg: Any, unixfrom: Any = False, linesep: Any = None) -> None:
        w: Any = _Writer(self.policy, self.maxheaderlen, self._mangle_from_, linesep, self._binary)
        self._put(w.message(msg, unixfrom))

    def clone(self, fp: Any) -> Any:
        return type(self)(fp, self._mangle_from_, None, policy=self.policy)


class BytesGenerator(Generator):
    _binary = True

    def write(self, s: Any) -> None:
        self._fp.write(s.encode("ascii", "surrogateescape"))

    def _put(self, text: str) -> None:
        self._fp.write(text.encode("utf-8", "surrogateescape"))


_FMT = "[Non-text (%(type)s) part of message omitted, filename %(filename)s]"


class DecodedGenerator(Generator):
    """The text parts as they are, a line for each of the others."""

    def __init__(self, outfp: Any, mangle_from_: Any = None, maxheaderlen: Any = None, fmt: Any = None, *,
                 policy: Any = None):
        super().__init__(outfp, mangle_from_, maxheaderlen, policy=policy)
        self._fmt: str = _FMT if fmt is None else fmt

    def flatten(self, msg: Any, unixfrom: Any = False, linesep: Any = None) -> None:
        w: Any = _Writer(self.policy, self.maxheaderlen, self._mangle_from_, linesep, False)
        w.other = self._parts
        self._put(w.message(msg, unixfrom))

    def _parts(self, msg: Any) -> str:
        out = ""
        for part in msg.walk():
            main: str = part.get_content_maintype()
            if main == "text":
                out += str(part.get_payload(decode=False)) + "\n"
            elif main != "multipart":
                out += self._fmt % {
                    "type": part.get_content_type(), "maintype": main,
                    "subtype": part.get_content_subtype(), "filename": part.get_filename("[no filename]"),
                    "description": part.get("Content-Description", "[no description]"),
                    "encoding": part.get("Content-Transfer-Encoding", "[no encoding]")} + "\n"
        return out
