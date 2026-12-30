# SPDX-License-Identifier: 0BSD
"""typing's names as values: `HashType = typing.Any`, `[List, Dict]`. One object
for each name, which prints as CPython's does and is good for nothing else."""


class _Name:
    def __init__(self, name: str) -> None:
        self._name: str = name

    @property
    def __name__(self) -> str:
        return self._name

    def __repr__(self) -> str:
        return "typing." + self._name


_made: dict[str, _Name] = {}


def name(n: str) -> _Name:
    if n not in _made:
        _made[n] = _Name(n)
    return _made[n]
