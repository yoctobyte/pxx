"""Reads the fields of dataclasses that other files make."""

from dataclasses import fields, is_dataclass


def shown(o):
    return [f.name for f in fields(o) if f.repr and hasattr(o, f.name)]


def told(o):
    return [(f.name, f.init, f.repr, f.compare, f.hash, f.kw_only, dict(f.metadata)) for f in fields(o)]
