# SPDX-License-Identifier: 0BSD
"""urequests' TLS on a desktop: the certificate is checked, as ssl does by default."""
import ssl
from typing import Any


def wrap(s: Any, host: str) -> Any:
    return ssl.create_default_context().wrap_socket(s, server_hostname=host)
