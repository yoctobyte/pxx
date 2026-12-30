# SPDX-License-Identifier: 0BSD
"""getattr(operator, "__add__"): the function has the plain name there."""


def of(n):
    if n[:2] == "__" and n[-2:] == "__" and n not in ("__name__", "__doc__", "__file__", "__dict__"):
        m = n[2:-2]
        if m in ("and", "or", "not"):
            return m + "_"
        return m
    return n
