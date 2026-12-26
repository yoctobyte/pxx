# SPDX-License-Identifier: 0BSD
# The connection HTTPHandler of logging.handlers uses; imported by a file that names it.
import http.client
import logging.handlers
from typing import Any


def _connect(host: Any) -> Any:
    return http.client.HTTPConnection(host)


logging.handlers._set_connector(_connect)
