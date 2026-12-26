# SPDX-License-Identifier: 0BSD
# email.mime.multipart
from typing import Any

from email_mime_base import MIMEBase

__all__ = ["MIMEMultipart"]


class MIMEMultipart(MIMEBase):
    def __init__(self, _subtype: str = "mixed", boundary: Any = None, _subparts: Any = None, *,
                 policy: Any = None, **_params: Any):
        super().__init__("multipart", _subtype, policy=policy, **_params)
        self._payload = []
        if _subparts:
            for p in _subparts:
                self.attach(p)
        if boundary:
            self.set_boundary(boundary)
