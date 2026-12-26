# SPDX-License-Identifier: 0BSD
# sqlite3 with its dates: the types, and the two converters it starts with.
import datetime
import sqlite3
from sqlite3 import *
from typing import Any

Date = datetime.date
Time = datetime.time
Timestamp = datetime.datetime


def DateFromTicks(ticks: Any) -> Any:
    return datetime.date.fromtimestamp(ticks)


def TimeFromTicks(ticks: Any) -> Any:
    return datetime.datetime.fromtimestamp(ticks).time()


def TimestampFromTicks(ticks: Any) -> Any:
    return datetime.datetime.fromtimestamp(ticks)


def _to_date(raw: bytes) -> Any:
    y, m, d = raw.split(b"-")
    return datetime.date(int(y), int(m), int(d))


def _to_timestamp(raw: bytes) -> Any:
    day, sep, clock = raw.partition(b" ")
    y, mo, d = day.split(b"-")
    whole, dot, part = clock.partition(b".")
    h, mi, s = whole.split(b":")
    micro = int((part.decode() + "000000")[:6]) if part else 0
    return datetime.datetime(int(y), int(mo), int(d), int(h), int(mi), int(s), micro)


register_converter("date", _to_date)
register_converter("timestamp", _to_timestamp)
