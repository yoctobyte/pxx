# SPDX-License-Identifier: 0BSD
# email.mime.audio
from typing import Any

import email_encoders as encoders
from email_mime_nonmultipart import MIMENonMultipart

__all__ = ["MIMEAudio"]


def _what(h: Any) -> Any:
    if h.startswith(b".snd"):
        return "basic"
    if h.startswith(b"RIFF") and h[8:12] == b"WAVE" and h[12:16] == b"fmt ":
        return "x-wav"
    if h.startswith(b"FORM") and h[8:12] in (b"AIFC", b"AIFF"):
        return "x-aiff"
    return None


class MIMEAudio(MIMENonMultipart):
    def __init__(self, _audiodata: Any, _subtype: Any = None, _encoder: Any = encoders.encode_base64, *,
                 policy: Any = None, **_params: Any):
        if _subtype is None:
            _subtype = _what(_audiodata)
        if _subtype is None:
            raise TypeError("Could not find audio MIME subtype")
        super().__init__("audio", _subtype, policy=policy, **_params)
        self.set_payload(_audiodata)
        _encoder(self)
