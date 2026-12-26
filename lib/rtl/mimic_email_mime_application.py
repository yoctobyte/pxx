# SPDX-License-Identifier: 0BSD
# email.mime.application
from typing import Any

import email_encoders as encoders
from email_mime_nonmultipart import MIMENonMultipart

__all__ = ["MIMEApplication"]


class MIMEApplication(MIMENonMultipart):
    def __init__(self, _data: Any, _subtype: Any = "octet-stream", _encoder: Any = encoders.encode_base64, *,
                 policy: Any = None, **_params: Any):
        if _subtype is None:
            raise TypeError("Invalid application MIME subtype")
        super().__init__("application", _subtype, policy=policy, **_params)
        self.set_payload(_data)
        _encoder(self)
