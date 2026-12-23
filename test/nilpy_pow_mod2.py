"""A module whose `**` must be the RTL's own, at import time too."""
from __future__ import annotations


def p(b, e):
    return b ** e


AT_IMPORT = p(10.0, 0.3)


def kw(**k):
    return dict(**k)
