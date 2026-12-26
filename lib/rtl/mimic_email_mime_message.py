# SPDX-License-Identifier: 0BSD
# email.mime.message
from typing import Any

from _pxxemail import Message
from email_mime_nonmultipart import MIMENonMultipart

__all__ = ["MIMEMessage"]


class MIMEMessage(MIMENonMultipart):
    def __init__(self, _msg: Any, _subtype: str = "rfc822", *, policy: Any = None):
        super().__init__("message", _subtype, policy=policy)
        if not isinstance(_msg, Message):
            raise TypeError("Argument is not an instance of Message")
        self._payload = [_msg]
        self.set_default_type("message/rfc822")
