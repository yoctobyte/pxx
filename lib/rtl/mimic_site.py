# SPDX-License-Identifier: 0BSD
# site: where an installed Python would look; a compiled program loads nothing from there.
import os
import sys
from typing import Any

PREFIXES = [sys.prefix]
ENABLE_USER_SITE: Any = True
USER_BASE: Any = None
USER_SITE: Any = None


def _ver() -> str:
    return "%d.%d" % (sys.version_info[0], sys.version_info[1])


def getuserbase() -> str:
    global USER_BASE
    if USER_BASE is None:
        USER_BASE = os.environ.get("PYTHONUSERBASE") or os.path.join(os.path.expanduser("~"), ".local")
    return USER_BASE


def getusersitepackages() -> str:
    global USER_SITE
    if USER_SITE is None:
        USER_SITE = os.path.join(getuserbase(), "lib", "python" + _ver(), "site-packages")
    return USER_SITE


def getsitepackages(prefixes: Any = None) -> list:
    out = []
    for p in PREFIXES if prefixes is None else prefixes:
        if p:
            out.append(os.path.join(p, "lib", "python" + _ver(), "site-packages"))
    return out


def addsitedir(sitedir: str, known_paths: Any = None) -> Any:
    if sitedir not in sys.path:
        sys.path.append(sitedir)
    return known_paths
