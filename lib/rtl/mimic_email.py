# SPDX-License-Identifier: 0BSD
# email: reading a message. The rest is in email.message, email.utils, ...
from typing import Any

__all__ = ["message_from_string", "message_from_bytes", "message_from_file",
           "message_from_binary_file"]


def message_from_string(s: str, _class: Any = None, *, policy: Any = None) -> Any:
    from email.parser import Parser
    return Parser(_class, policy=policy).parsestr(s)


def message_from_bytes(s: Any, _class: Any = None, *, policy: Any = None) -> Any:
    from email.parser import BytesParser
    return BytesParser(_class, policy=policy).parsebytes(s)


def message_from_file(fp: Any, _class: Any = None, *, policy: Any = None) -> Any:
    from email.parser import Parser
    return Parser(_class, policy=policy).parse(fp)


def message_from_binary_file(fp: Any, _class: Any = None, *, policy: Any = None) -> Any:
    from email.parser import BytesParser
    return BytesParser(_class, policy=policy).parse(fp)
