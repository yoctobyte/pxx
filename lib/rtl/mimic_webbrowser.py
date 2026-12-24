# SPDX-License-Identifier: 0BSD
"""webbrowser: show a page in the user's browser.

$BROWSER names the commands to try, separated by ':', with %s for the address.
Without it: xdg-open and its like on a desktop, then the known browsers."""
from typing import Any
import os
import shlex
import shutil
import subprocess

__all__ = ["Error", "open", "open_new", "open_new_tab", "get", "register"]


class Error(Exception):
    pass


class BaseBrowser:
    def __init__(self, name: Any = ""):
        self.name = name
        self.basename = name

    def open(self, url: Any, new: Any = 0, autoraise: Any = True) -> bool:
        return False

    def open_new(self, url: Any) -> bool:
        return self.open(url, 1)

    def open_new_tab(self, url: Any) -> bool:
        return self.open(url, 2)


def _check(url: Any) -> None:
    # an address that starts like an option would be read as one
    if url.lstrip().startswith("-"):
        raise ValueError("Invalid URL (leading dash disallowed): " + repr(url))


class GenericBrowser(BaseBrowser):
    """a command that is done when the page was shown"""

    def __init__(self, name: Any):
        super().__init__(name)
        words = [name] if isinstance(name, str) else list(name)
        self.name = words[0]
        self.basename = os.path.basename(words[0])
        self.args: Any = words[1:] if len(words) > 1 else ["%s"]

    def _command(self, url: Any) -> list:
        return [self.name] + [a.replace("%s", url) for a in self.args]

    def open(self, url: Any, new: Any = 0, autoraise: Any = True) -> bool:
        _check(url)
        try:
            return subprocess.call(self._command(url)) == 0
        except OSError:
            return False


class BackgroundBrowser(GenericBrowser):
    """a command that stays"""

    def open(self, url: Any, new: Any = 0, autoraise: Any = True) -> bool:
        _check(url)
        try:
            p = subprocess.Popen(self._command(url), stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        except OSError:
            return False
        return p.poll() is None or p.returncode == 0


_DESKTOP = ["xdg-open", "gio", "x-www-browser"]
_GRAPHIC = ["firefox", "chromium", "chromium-browser", "google-chrome", "epiphany", "konqueror", "opera",
            "microsoft-edge"]
_TEXT = ["www-browser", "links", "elinks", "lynx", "w3m"]

_known: Any = {}
_order: Any = []
_ready: Any = [False]


def register(name: Any, constructor: Any, instance: Any = None, *, preferred: Any = False) -> None:
    _setup()
    _known[name.lower()] = [constructor, instance]
    if preferred:
        _order.insert(0, name)
    else:
        _order.append(name)


def _setup() -> None:
    if _ready[0]:
        return
    _ready[0] = True
    if os.environ.get("DISPLAY") or os.environ.get("WAYLAND_DISPLAY"):
        for name in _DESKTOP:
            if shutil.which(name):
                b: Any = BackgroundBrowser([name, "open", "%s"] if name == "gio" else name)
                register(name, None, b)
        for name in _GRAPHIC:
            if shutil.which(name):
                b = BackgroundBrowser(name)
                register(name, None, b)
    for name in _TEXT:
        if shutil.which(name):
            b = GenericBrowser(name)
            register(name, None, b)
    chosen = os.environ.get("BROWSER", "")
    parts = [p for p in chosen.split(":") if p]
    parts.reverse()
    for part in parts:
        if part.lower() in _known:
            _order.insert(0, part)
        else:
            b = _from_command(part)
            if b is not None:
                register(part, None, b, preferred=True)


def _from_command(text: Any) -> Any:
    words = shlex.split(text)
    if not words or not shutil.which(words[0]):
        return None
    if words[-1] == "&":
        return BackgroundBrowser(words[:-1])
    return GenericBrowser(words)


def get(using: Any = None) -> Any:
    _setup()
    for name in ([using] if using is not None else _order):
        if "%s" in name:
            b = _from_command(name)
            if b is not None:
                return b
            continue
        entry = _known.get(name.lower())
        if entry is None and using is not None and shutil.which(name):
            return GenericBrowser(name)
        if entry is not None:
            if entry[1] is not None:
                return entry[1]
            if entry[0] is not None:
                make: Any = entry[0]
                return make()
    raise Error("could not locate runnable browser")


def open(url: Any, new: Any = 0, autoraise: Any = True) -> bool:
    _setup()
    for name in list(_order):
        if get(name).open(url, new, autoraise):
            return True
    return False


def open_new(url: Any) -> bool:
    return open(url, 1)


def open_new_tab(url: Any) -> bool:
    return open(url, 2)
