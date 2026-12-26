# SPDX-License-Identifier: 0BSD
# json.encoder: the names other code takes from it.
import json
from json import JSONEncoder
from typing import Any

INFINITY = float("inf")


def encode_basestring(s: str) -> str:
    return json.dumps(s, ensure_ascii=False)


def encode_basestring_ascii(s: str) -> str:
    return json.dumps(s)


py_encode_basestring = encode_basestring
py_encode_basestring_ascii = encode_basestring_ascii
