# SPDX-License-Identifier: 0BSD
"""wsgiref.headers: a mapping over a list of (name, value) pairs."""
from typing import Any
import re

_SPECIAL = re.compile(r'[ \(\)<>@,;:\\"/\[\]\?=]')
_BAD_NAME = re.compile(r"[\x00-\x1f\x7f]")
_BAD_VALUE = re.compile(r"[\x00-\x08\x0a-\x1f\x7f]")


def _parameter(name: str, value: Any, quoted: bool) -> str:
    if value is None or len(value) == 0:
        return name
    if quoted or _SPECIAL.search(value):
        text: str = value.replace("\\", "\\\\").replace('"', '\\"')
        return name + '="' + text + '"'
    return name + "=" + str(value)


def _checked(value: Any, name: bool = False) -> str:
    if type(value) is not str:
        raise AssertionError("Header names/values must be of type str (got " + repr(value) + ")")
    text: str = value
    if (_BAD_NAME if name else _BAD_VALUE).search(text):
        raise ValueError("Control characters not allowed in headers")
    return text


class Headers:
    """The headers of a response; names compare without regard to case."""

    def __init__(self, headers: Any = None):
        self._headers: Any = headers if headers is not None else []
        if type(self._headers) is not list:
            raise TypeError("Headers must be a list of name/value tuples")
        for k, v in self._headers:
            _checked(k, True)
            _checked(v)

    def __len__(self) -> int:
        return len(self._headers)

    def __setitem__(self, name: Any, val: Any):
        del self[name]
        self._headers.append((_checked(name, True), _checked(val)))

    def __delitem__(self, name: Any):
        low = _checked(name, True).lower()
        self._headers[:] = [kv for kv in self._headers if kv[0].lower() != low]

    def __getitem__(self, name: Any) -> Any:
        return self.get(name)

    def __contains__(self, name: Any) -> bool:
        return self.get(name) is not None

    def get_all(self, name: Any) -> list:
        low = _checked(name, True).lower()
        return [kv[1] for kv in self._headers if kv[0].lower() == low]

    def get(self, name: Any, default: Any = None) -> Any:
        low = _checked(name, True).lower()
        for k, v in self._headers:
            if k.lower() == low:
                return v
        return default

    def keys(self) -> list:
        return [k for k, v in self._headers]

    def values(self) -> list:
        return [v for k, v in self._headers]

    def items(self) -> list:
        return self._headers[:]

    def __repr__(self) -> str:
        return "Headers(" + repr(self._headers) + ")"

    def __str__(self) -> str:
        lines = [k + ": " + v for k, v in self._headers]
        return "\r\n".join(lines + ["", ""])

    def __bytes__(self) -> bytes:
        return str(self).encode("iso-8859-1")

    def setdefault(self, name: Any, value: Any) -> Any:
        found: Any = self.get(name)
        if found is None:
            self._headers.append((_checked(name, True), _checked(value)))
            return value
        return found

    def add_header(self, _name: Any, _value: Any, **_params):
        """Adds a header; keywords become its parameters, `_` read as `-`."""
        parts: list = []
        if _value is not None:
            parts.append(_checked(_value))
        for k, v in _params.items():
            k = _checked(k, True).replace("_", "-")
            if v is None:
                parts.append(k)
            else:
                parts.append(_parameter(k, _checked(v), True))
        self._headers.append((_checked(_name, True), "; ".join(parts)))
