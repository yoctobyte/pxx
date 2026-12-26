# SPDX-License-Identifier: 0BSD
# email.iterators
import io
import sys
from typing import Any

__all__ = ["body_line_iterator", "typed_subpart_iterator", "walk"]


def walk(self: Any) -> Any:
    yield self
    if self.is_multipart():
        for part in self.get_payload():
            for x in walk(part):
                yield x


def body_line_iterator(msg: Any, decode: Any = False) -> Any:
    for part in msg.walk():
        payload: Any = part.get_payload(decode=decode)
        if isinstance(payload, str):
            for line in io.StringIO(payload):
                yield line


def typed_subpart_iterator(msg: Any, maintype: str = "text", subtype: Any = None) -> Any:
    for part in msg.walk():
        if part.get_content_maintype() == maintype:
            if subtype is None or part.get_content_subtype() == subtype:
                yield part


def _structure(msg: Any, fp: Any = None, level: int = 0, include_default: Any = False) -> None:
    """The types of the parts, one on a line, those inside others to the right."""
    out: Any = sys.stdout if fp is None else fp
    line = " " * (level * 4) + msg.get_content_type()
    if include_default:
        line += " [%s]" % msg.get_default_type()
    print(line, file=out)
    if msg.is_multipart():
        for part in msg.get_payload():
            _structure(part, out, level + 1, include_default)
