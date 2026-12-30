# SPDX-License-Identifier: 0BSD
"""urequests' TLS on the ESP32, as MicroPython does it: SNI is sent, the certificate is not checked."""
import ssl
from typing import Any


def wrap(s: Any, host: str) -> Any:
    return ssl.wrap_socket(s, server_hostname=host)
