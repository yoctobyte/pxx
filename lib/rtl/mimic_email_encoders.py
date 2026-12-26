# SPDX-License-Identifier: 0BSD
# email.encoders: put a message's payload in a form that travels.
import base64
import quopri
from typing import Any

__all__ = ["encode_7or8bit", "encode_base64", "encode_noop", "encode_quopri"]


def encode_base64(msg: Any) -> None:
    raw: Any = msg.get_payload(decode=True)
    msg.set_payload(base64.encodebytes(raw).decode("ascii"))
    msg["Content-Transfer-Encoding"] = "base64"


def encode_quopri(msg: Any) -> None:
    raw: Any = msg.get_payload(decode=True)
    text: str = quopri.encodestring(raw, quotetabs=True).decode("ascii")
    msg.set_payload(text.replace(" ", "=20"))
    msg["Content-Transfer-Encoding"] = "quoted-printable"


def encode_7or8bit(msg: Any) -> None:
    raw: Any = msg.get_payload(decode=True)
    if raw is None:
        msg["Content-Transfer-Encoding"] = "7bit"
        return
    try:
        raw.decode("ascii")
    except UnicodeError:
        msg["Content-Transfer-Encoding"] = "8bit"
    else:
        msg["Content-Transfer-Encoding"] = "7bit"


def encode_noop(msg: Any) -> None:
    pass
