# SPDX-License-Identifier: 0BSD
# email.mime.image
from typing import Any

import email_encoders as encoders
from email_mime_nonmultipart import MIMENonMultipart

__all__ = ["MIMEImage"]


def _what(h: Any) -> Any:
    if h[6:10] in (b"JFIF", b"Exif") or h[:4] == b"\xff\xd8\xff\xdb":
        return "jpeg"
    for start, kind in ((b"\x89PNG\r\n\x1a\n", "png"), (b"GIF87a", "gif"), (b"GIF89a", "gif"), (b"MM", "tiff"),
                        (b"II", "tiff"), (b"\x01\xda", "rgb"), (b"\x59\xa6\x6a\x95", "rast"),
                        (b"#define ", "xbm"), (b"BM", "bmp"), (b"\x76\x2f\x31\x01", "exr")):
        if h.startswith(start):
            return kind
    if h.startswith(b"RIFF") and h[8:12] == b"WEBP":
        return "webp"
    if len(h) >= 3 and h[:1] == b"P" and h[2:3] in (b" ", b"\t", b"\n", b"\r"):
        if h[1:2] in (b"1", b"4"):
            return "pbm"
        if h[1:2] in (b"2", b"5"):
            return "pgm"
        if h[1:2] in (b"3", b"6"):
            return "ppm"
    return None


class MIMEImage(MIMENonMultipart):
    def __init__(self, _imagedata: Any, _subtype: Any = None, _encoder: Any = encoders.encode_base64, *,
                 policy: Any = None, **_params: Any):
        if _subtype is None:
            _subtype = _what(_imagedata)
        if _subtype is None:
            raise TypeError("Could not guess image MIME subtype")
        super().__init__("image", _subtype, policy=policy, **_params)
        self.set_payload(_imagedata)
        _encoder(self)
