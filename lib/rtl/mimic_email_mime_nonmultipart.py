# SPDX-License-Identifier: 0BSD
# email.mime.nonmultipart
from typing import Any

import email_errors as errors
from email_mime_base import MIMEBase

__all__ = ["MIMENonMultipart"]


class MIMENonMultipart(MIMEBase):
    def attach(self, payload: Any) -> None:
        raise errors.MultipartConversionError("Cannot attach additional subparts to non-multipart/*")
