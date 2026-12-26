# SPDX-License-Identifier: 0BSD
# email.mime.text
from typing import Any

from email_mime_nonmultipart import MIMENonMultipart

__all__ = ["MIMEText"]


class MIMEText(MIMENonMultipart):
    def __init__(self, _text: str, _subtype: str = "plain", _charset: Any = None, *, policy: Any = None):
        if _charset is None:
            _charset = "us-ascii" if _text.isascii() else "utf-8"
        super().__init__("text", _subtype, policy=policy, charset=str(_charset))
        self.set_payload(_text, _charset)
