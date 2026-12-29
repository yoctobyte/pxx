# SPDX-License-Identifier: 0BSD
"""`_thread` by its public names, over threading. The compiler takes what a
program asks of `_thread` from here (PySubModSplit)."""
import threading
from threading import Lock as allocate_lock, Lock as LockType, RLock
from typing import Any

TIMEOUT_MAX = 9223372036.0
error = RuntimeError


def get_native_id() -> int:
    return threading.get_native_id()


def start_new_thread(function: Any, args: Any, kwargs: Any = None) -> int:
    if not callable(function):
        raise TypeError("first arg must be callable")
    if not isinstance(args, tuple):
        raise TypeError("2nd arg must be a tuple")
    t = threading.Thread(target=function, args=args, kwargs=kwargs or {}, daemon=True)
    t.start()
    return t.ident


def exit() -> None:
    raise SystemExit
