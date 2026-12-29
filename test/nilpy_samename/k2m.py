# SPDX-License-Identifier: 0BSD
from typing import Any
class I:
    class error(Exception): pass
    def __init__(self, host: Any = "", port: Any = 143):
        self.host: Any = host
        me: Any = self
        me.open(host, port)
    def open(self, host: Any = "", port: Any = 143):
        self.h = host
