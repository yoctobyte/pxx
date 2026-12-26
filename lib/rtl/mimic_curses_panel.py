# SPDX-License-Identifier: 0BSD
# curses.panel: windows that lie over each other.
import curses
import weakref
from typing import Any

import _pxxpanel as _p

version = "2.1"
__version__ = "2.1"
_panels: dict = {}              # by handle, weakly: a dropped panel leaves the screen


class error(Exception):
    pass


def _ok(rc: int, name: str) -> None:
    if rc < 0:
        raise error(name + "() returned ERR")


class _Panel:
    def __init__(self, handle: int, win: Any):
        self._h: int = handle
        self._win: Any = win
        self._user: Any = None

    def __del__(self) -> None:
        _panels.pop(self._h, None)
        _p.del_panel(self._h)

    def window(self) -> Any:
        return self._win

    def top(self) -> None:
        _ok(_p.top_panel(self._h), "top_panel")

    def bottom(self) -> None:
        _ok(_p.bottom_panel(self._h), "bottom_panel")

    def hide(self) -> None:
        _ok(_p.hide_panel(self._h), "hide_panel")

    def show(self) -> None:
        _ok(_p.show_panel(self._h), "show_panel")

    def hidden(self) -> bool:
        n = _p.panel_hidden(self._h)
        _ok(n, "panel_hidden")
        return n != 0

    def move(self, y: int, x: int, /) -> None:
        _ok(_p.move_panel(self._h, y, x), "move_panel")

    def replace(self, win: Any, /) -> None:
        _ok(_p.replace_panel(self._h, win._w), "replace_panel")
        self._win = win

    def above(self) -> Any:
        h = _p.panel_above(self._h)
        return _of(h)

    def below(self) -> Any:
        h = _p.panel_below(self._h)
        return _of(h)

    def set_userptr(self, obj: Any, /) -> None:
        self._user = obj

    def userptr(self) -> Any:
        return self._user


def _of(h: int) -> Any:
    if h == 0:
        return None
    r: Any = _panels[h]
    return r()


def new_panel(win: Any, /) -> Any:
    h = _p.new_panel(win._w)
    if h == 0:
        raise error("new_panel() returned NULL")
    p = _Panel(h, win)
    _panels[h] = weakref.ref(p)
    return p


def top_panel() -> Any:
    h = _p.panel_below(0)
    return _of(h)


def bottom_panel() -> Any:
    h = _p.panel_above(0)
    return _of(h)


def update_panels() -> None:
    _p.update_panels()
