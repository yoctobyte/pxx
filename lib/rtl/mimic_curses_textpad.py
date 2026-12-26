# SPDX-License-Identifier: 0BSD
# curses.textpad: a box to edit text in, with Emacs' keys, and a frame.
import curses
import curses.ascii as asc
from typing import Any


def rectangle(win: Any, uly: int, ulx: int, lry: int, lrx: int) -> None:
    """A frame whose corners are at the two places."""
    win.vline(uly + 1, ulx, curses.ACS_VLINE, lry - uly - 1)
    win.hline(uly, ulx + 1, curses.ACS_HLINE, lrx - ulx - 1)
    win.hline(lry, ulx + 1, curses.ACS_HLINE, lrx - ulx - 1)
    win.vline(uly + 1, lrx, curses.ACS_VLINE, lry - uly - 1)
    win.addch(uly, ulx, curses.ACS_ULCORNER)
    win.addch(uly, lrx, curses.ACS_URCORNER)
    win.addch(lry, lrx, curses.ACS_LRCORNER)
    win.addch(lry, ulx, curses.ACS_LLCORNER)


class Textbox:
    """Ctrl-A line's start (twice: the line above), B left, D delete, E line's
    end, F right, G done, H delete backwards, J done on one line or down,
    K delete to the line's end, L redraw, N down, O a new line, P up."""

    def __init__(self, win: Any, insert_mode: bool = False):
        self.win: Any = win
        self.insert_mode: bool = insert_mode
        self.stripspaces: Any = 1
        self.lastcmd: Any = None
        self.maxy: int = 0
        self.maxx: int = 0
        self._update_max_yx()
        win.keypad(1)

    def _update_max_yx(self) -> None:
        maxy, maxx = self.win.getmaxyx()
        self.maxy = maxy - 1
        self.maxx = maxx - 1

    def _end_of_line(self, y: int) -> int:
        """Where the blanks at the end of line y begin."""
        self._update_max_yx()
        last = self.maxx
        while True:
            if asc.ascii(self.win.inch(y, last)) != asc.SP:
                last = min(self.maxx, last + 1)
                break
            if last == 0:
                break
            last -= 1
        return last

    def _insert_printable_char(self, ch: Any) -> None:
        self._update_max_yx()
        y, x = self.win.getyx()
        backyx: Any = None
        while y < self.maxy or x < self.maxx:
            oldch = 0
            if self.insert_mode:
                oldch = self.win.inch()
            # the last place of the window is written, though the cursor cannot go on
            try:
                self.win.addch(ch)
            except curses.error:
                pass
            if not self.insert_mode or not asc.isprint(oldch):
                break
            ch = oldch
            y, x = self.win.getyx()
            if backyx is None:
                backyx = (y, x)
        if backyx is not None:
            self.win.move(*backyx)

    def do_command(self, ch: Any) -> Any:
        """One key; 0 when it ends the editing."""
        self._update_max_yx()
        y, x = self.win.getyx()
        self.lastcmd = ch
        if asc.isprint(ch):
            if y < self.maxy or x < self.maxx:
                self._insert_printable_char(ch)
        elif ch == asc.SOH:
            self.win.move(y, 0)
        elif ch in (asc.STX, curses.KEY_LEFT, asc.BS, curses.KEY_BACKSPACE, asc.DEL):
            if x > 0:
                self.win.move(y, x - 1)
            elif y == 0:
                pass
            elif self.stripspaces:
                self.win.move(y - 1, self._end_of_line(y - 1))
            else:
                self.win.move(y - 1, self.maxx)
            if ch in (asc.BS, curses.KEY_BACKSPACE, asc.DEL):
                self.win.delch()
        elif ch == asc.EOT:
            self.win.delch()
        elif ch == asc.ENQ:
            if self.stripspaces:
                self.win.move(y, self._end_of_line(y))
            else:
                self.win.move(y, self.maxx)
        elif ch in (asc.ACK, curses.KEY_RIGHT):
            if x < self.maxx:
                self.win.move(y, x + 1)
            elif y != self.maxy:
                self.win.move(y + 1, 0)
        elif ch == asc.BEL:
            return 0
        elif ch == asc.NL:
            if self.maxy == 0:
                return 0
            if y < self.maxy:
                self.win.move(y + 1, 0)
        elif ch == asc.VT:
            if x == 0 and self._end_of_line(y) == 0:
                self.win.deleteln()
            else:
                self.win.move(y, x)
                self.win.clrtoeol()
        elif ch == asc.FF:
            self.win.refresh()
        elif ch in (asc.SO, curses.KEY_DOWN):
            if y < self.maxy:
                self.win.move(y + 1, x)
                if x > self._end_of_line(y + 1):
                    self.win.move(y + 1, self._end_of_line(y + 1))
        elif ch == asc.SI:
            self.win.insertln()
        elif ch in (asc.DLE, curses.KEY_UP):
            if y > 0:
                self.win.move(y - 1, x)
                if x > self._end_of_line(y - 1):
                    self.win.move(y - 1, self._end_of_line(y - 1))
        return 1

    def gather(self) -> str:
        """The text in the window."""
        result = ""
        self._update_max_yx()
        for y in range(self.maxy + 1):
            self.win.move(y, 0)
            stop = self._end_of_line(y)
            if stop == 0 and self.stripspaces:
                continue
            for x in range(self.maxx + 1):
                if self.stripspaces and x > stop:
                    break
                result = result + chr(asc.ascii(self.win.inch(y, x)))
            if self.maxy > 0:
                result = result + "\n"
        return result

    def edit(self, validate: Any = None) -> str:
        """Edit until a key that ends it. validate sees each key first."""
        while True:
            ch = self.win.getch()
            if validate:
                ch = validate(ch)
            if not ch:
                continue
            if not self.do_command(ch):
                break
            self.win.refresh()
        return self.gather()
