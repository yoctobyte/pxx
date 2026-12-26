# SPDX-License-Identifier: 0BSD
# What time keeps in variables about the local zone, and tzset, which sets them
# again. The compiler takes these names of time from here.
import os
import time

timezone: int = 0
altzone: int = 0
daylight: int = 0
tzname: tuple = ("UTC", "UTC")


def _look() -> None:
    """Winter and summer of this year, told apart by which is ahead of UTC."""
    global timezone, altzone, daylight, tzname
    year = time.gmtime().tm_year
    days = (year - 1970) * 365 + (year - 1969) // 4 - (year - 1901) // 100 + (year - 1601) // 400
    first = time.localtime(days * 86400)
    second = time.localtime((days + 182) * 86400)
    a: int = -first.tm_gmtoff
    b: int = -second.tm_gmtoff
    n1 = str(first.tm_zone)
    n2 = str(second.tm_zone)
    if a < b:                      # summer in January
        timezone = b
        altzone = a
        tzname = (n2, n1)
    else:
        timezone = a
        altzone = b
        tzname = (n1, n2)
    daylight = 1 if a != b else 0


def tzset() -> None:
    """Reads TZ again."""
    time._tz_set(os.environ.get("TZ"))
    _look()


_look()
