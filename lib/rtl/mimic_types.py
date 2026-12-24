# SPDX-License-Identifier: 0BSD
"""types for Nil Python: SimpleNamespace and MappingProxyType."""


class SimpleNamespace:
    def __init__(self, mapping=None, /, **kwargs):
        if mapping is not None:
            for k in mapping:
                setattr(self, k, mapping[k])
        for k in kwargs:
            setattr(self, k, kwargs[k])

    def __repr__(self):
        d = self.__dict__
        return "namespace(" + ", ".join([k + "=" + repr(d[k]) for k in d]) + ")"

    def __eq__(self, other):
        if isinstance(other, SimpleNamespace):
            return self.__dict__ == other.__dict__
        return NotImplemented
