# SPDX-License-Identifier: 0BSD
# email.mime.base
from typing import Any

from _pxxemail import Message

__all__ = ["MIMEBase"]


class MIMEBase(Message):
    def __init__(self, _maintype: str, _subtype: str, *, policy: Any = None, **_params: Any):
        super().__init__(policy=policy)
        self.add_header("Content-Type", _maintype + "/" + _subtype, **_params)
        self["MIME-Version"] = "1.0"
