# SPDX-License-Identifier: 0BSD
# Python's `curses`: windows on the terminal, over the system's ncurses, which
# mimic__pxxcurses.pas calls.
import os
import sys
from typing import Any

import _pxxcurses as _c

version = b"2.2"
__version__ = b"2.2"
A_ALTCHARSET = 4194304
A_ATTRIBUTES = 4294967040
A_BLINK = 524288
A_BOLD = 2097152
A_CHARTEXT = 255
A_COLOR = 65280
A_DIM = 1048576
A_HORIZONTAL = 33554432
A_INVIS = 8388608
A_ITALIC = 2147483648
A_LEFT = 67108864
A_LOW = 134217728
A_NORMAL = 0
A_PROTECT = 16777216
A_REVERSE = 262144
A_RIGHT = 268435456
A_STANDOUT = 65536
A_TOP = 536870912
A_UNDERLINE = 131072
A_VERTICAL = 1073741824
BUTTON1_CLICKED = 4
BUTTON1_DOUBLE_CLICKED = 8
BUTTON1_PRESSED = 2
BUTTON1_RELEASED = 1
BUTTON1_TRIPLE_CLICKED = 16
BUTTON2_CLICKED = 128
BUTTON2_DOUBLE_CLICKED = 256
BUTTON2_PRESSED = 64
BUTTON2_RELEASED = 32
BUTTON2_TRIPLE_CLICKED = 512
BUTTON3_CLICKED = 4096
BUTTON3_DOUBLE_CLICKED = 8192
BUTTON3_PRESSED = 2048
BUTTON3_RELEASED = 1024
BUTTON3_TRIPLE_CLICKED = 16384
BUTTON4_CLICKED = 131072
BUTTON4_DOUBLE_CLICKED = 262144
BUTTON4_PRESSED = 65536
BUTTON4_RELEASED = 32768
BUTTON4_TRIPLE_CLICKED = 524288
BUTTON5_CLICKED = 4194304
BUTTON5_DOUBLE_CLICKED = 8388608
BUTTON5_PRESSED = 2097152
BUTTON5_RELEASED = 1048576
BUTTON5_TRIPLE_CLICKED = 16777216
BUTTON_ALT = 134217728
BUTTON_CTRL = 33554432
BUTTON_SHIFT = 67108864
COLOR_BLACK = 0
COLOR_BLUE = 4
COLOR_CYAN = 6
COLOR_GREEN = 2
COLOR_MAGENTA = 5
COLOR_RED = 1
COLOR_WHITE = 7
COLOR_YELLOW = 3
KEY_A1 = 348
KEY_A3 = 349
KEY_B2 = 350
KEY_BACKSPACE = 263
KEY_BEG = 354
KEY_BREAK = 257
KEY_BTAB = 353
KEY_C1 = 351
KEY_C3 = 352
KEY_CANCEL = 355
KEY_CATAB = 342
KEY_CLEAR = 333
KEY_CLOSE = 356
KEY_COMMAND = 357
KEY_COPY = 358
KEY_CREATE = 359
KEY_CTAB = 341
KEY_DC = 330
KEY_DL = 328
KEY_DOWN = 258
KEY_EIC = 332
KEY_END = 360
KEY_ENTER = 343
KEY_EOL = 335
KEY_EOS = 334
KEY_EXIT = 361
KEY_F0 = 264
KEY_F1 = 265
KEY_F10 = 274
KEY_F11 = 275
KEY_F12 = 276
KEY_F13 = 277
KEY_F14 = 278
KEY_F15 = 279
KEY_F16 = 280
KEY_F17 = 281
KEY_F18 = 282
KEY_F19 = 283
KEY_F2 = 266
KEY_F20 = 284
KEY_F21 = 285
KEY_F22 = 286
KEY_F23 = 287
KEY_F24 = 288
KEY_F25 = 289
KEY_F26 = 290
KEY_F27 = 291
KEY_F28 = 292
KEY_F29 = 293
KEY_F3 = 267
KEY_F30 = 294
KEY_F31 = 295
KEY_F32 = 296
KEY_F33 = 297
KEY_F34 = 298
KEY_F35 = 299
KEY_F36 = 300
KEY_F37 = 301
KEY_F38 = 302
KEY_F39 = 303
KEY_F4 = 268
KEY_F40 = 304
KEY_F41 = 305
KEY_F42 = 306
KEY_F43 = 307
KEY_F44 = 308
KEY_F45 = 309
KEY_F46 = 310
KEY_F47 = 311
KEY_F48 = 312
KEY_F49 = 313
KEY_F5 = 269
KEY_F50 = 314
KEY_F51 = 315
KEY_F52 = 316
KEY_F53 = 317
KEY_F54 = 318
KEY_F55 = 319
KEY_F56 = 320
KEY_F57 = 321
KEY_F58 = 322
KEY_F59 = 323
KEY_F6 = 270
KEY_F60 = 324
KEY_F61 = 325
KEY_F62 = 326
KEY_F63 = 327
KEY_F7 = 271
KEY_F8 = 272
KEY_F9 = 273
KEY_FIND = 362
KEY_HELP = 363
KEY_HOME = 262
KEY_IC = 331
KEY_IL = 329
KEY_LEFT = 260
KEY_LL = 347
KEY_MARK = 364
KEY_MAX = 511
KEY_MESSAGE = 365
KEY_MIN = 257
KEY_MOUSE = 409
KEY_MOVE = 366
KEY_NEXT = 367
KEY_NPAGE = 338
KEY_OPEN = 368
KEY_OPTIONS = 369
KEY_PPAGE = 339
KEY_PREVIOUS = 370
KEY_PRINT = 346
KEY_REDO = 371
KEY_REFERENCE = 372
KEY_REFRESH = 373
KEY_REPLACE = 374
KEY_RESET = 345
KEY_RESIZE = 410
KEY_RESTART = 375
KEY_RESUME = 376
KEY_RIGHT = 261
KEY_SAVE = 377
KEY_SBEG = 378
KEY_SCANCEL = 379
KEY_SCOMMAND = 380
KEY_SCOPY = 381
KEY_SCREATE = 382
KEY_SDC = 383
KEY_SDL = 384
KEY_SELECT = 385
KEY_SEND = 386
KEY_SEOL = 387
KEY_SEXIT = 388
KEY_SF = 336
KEY_SFIND = 389
KEY_SHELP = 390
KEY_SHOME = 391
KEY_SIC = 392
KEY_SLEFT = 393
KEY_SMESSAGE = 394
KEY_SMOVE = 395
KEY_SNEXT = 396
KEY_SOPTIONS = 397
KEY_SPREVIOUS = 398
KEY_SPRINT = 399
KEY_SR = 337
KEY_SREDO = 400
KEY_SREPLACE = 401
KEY_SRESET = 344
KEY_SRIGHT = 402
KEY_SRSUME = 403
KEY_SSAVE = 404
KEY_SSUSPEND = 405
KEY_STAB = 340
KEY_SUNDO = 406
KEY_SUSPEND = 407
KEY_UNDO = 408
KEY_UP = 259
ALL_MOUSE_EVENTS = 268435455
REPORT_MOUSE_POSITION = 268435456
ERR = -1
OK = 0

# line drawing characters and sizes: initscr and start_color set them
ACS_BBSS: int = 0
ACS_BLOCK: int = 0
ACS_BOARD: int = 0
ACS_BSBS: int = 0
ACS_BSSB: int = 0
ACS_BSSS: int = 0
ACS_BTEE: int = 0
ACS_BULLET: int = 0
ACS_CKBOARD: int = 0
ACS_DARROW: int = 0
ACS_DEGREE: int = 0
ACS_DIAMOND: int = 0
ACS_GEQUAL: int = 0
ACS_HLINE: int = 0
ACS_LANTERN: int = 0
ACS_LARROW: int = 0
ACS_LEQUAL: int = 0
ACS_LLCORNER: int = 0
ACS_LRCORNER: int = 0
ACS_LTEE: int = 0
ACS_NEQUAL: int = 0
ACS_PI: int = 0
ACS_PLMINUS: int = 0
ACS_PLUS: int = 0
ACS_RARROW: int = 0
ACS_RTEE: int = 0
ACS_S1: int = 0
ACS_S3: int = 0
ACS_S7: int = 0
ACS_S9: int = 0
ACS_SBBS: int = 0
ACS_SBSB: int = 0
ACS_SBSS: int = 0
ACS_SSBB: int = 0
ACS_SSBS: int = 0
ACS_SSSB: int = 0
ACS_SSSS: int = 0
ACS_STERLING: int = 0
ACS_TTEE: int = 0
ACS_UARROW: int = 0
ACS_ULCORNER: int = 0
ACS_URCORNER: int = 0
ACS_VLINE: int = 0
LINES: int = 0
COLS: int = 0
COLORS: int = 0
COLOR_PAIRS: int = 0


class error(Exception):
    pass


class _State:
    screen: Any = None
    term: bool = False
    colors: bool = False
    half: bool = False         # in halfdelay's mode


def _need(what: int) -> None:
    if what == 0:
        if not _State.term:
            raise error("must call setupterm() first")
    elif _State.screen is None:
        raise error("must call initscr() first")
    elif what == 2 and not _State.colors:
        raise error("must call start_color() first")


def _ok(rc: int, name: str) -> None:
    if rc < 0:
        raise error(name + "() returned ERR")


def _char(ch: Any) -> int:
    """A character's number; a str beyond ASCII answers it negative, minus one."""
    if isinstance(ch, int):
        return ch
    if isinstance(ch, (str, bytes)):
        if len(ch) != 1:
            raise TypeError("expect int or bytes or str of length 1, got a %s of length %d" % (type(ch).__name__,
                                                                                              len(ch)))
        if isinstance(ch, bytes):
            return ch[0]
        n = ord(ch)
        return n if n < 128 else -1 - n
    raise TypeError("expect int or bytes or str of length 1, got " + type(ch).__name__)


def _text(s: Any) -> str:
    if isinstance(s, str):
        if "\0" in s:
            raise ValueError("embedded null character")
        return s
    if isinstance(s, bytes):
        return s.decode()
    raise TypeError("expect bytes or str, got " + type(s).__name__)


def _count(name: str, args: Any, low: int, high: int) -> None:
    if len(args) < low or len(args) > high:
        raise TypeError("_curses.window.%s requires %d to %d arguments" % (name, low, high))


class window:
    encoding: str = "UTF-8"

    def __init__(self, handle: int, parent: Any, own: bool):
        self._w: int = handle
        self._parent: Any = parent           # which must outlive it
        self._own: Any = _c.cu_own(handle) if own else None
        self._delay: int = -1                # what getch waits, in ms; -1 for ever

    def _at(self, args: Any, extra: int) -> Any:
        """args without a leading y, x, where the cursor then goes."""
        if len(args) >= extra + 2:
            _ok(_c.wmove(self._w, args[0], args[1]), "wmove")
            return args[2:]
        return args

    # ---- characters and text

    def _put(self, what: int, name: str, args: Any) -> None:
        code = _char(args[0])
        attr: int = args[1] if len(args) > 1 else 0
        if code < 0:
            _ok(_c.cu_put(what, self._w, -1 - code, attr, 0), ("add_wch", "echo_wchar", "ins_wch")[what])
        elif what == 0:
            _ok(_c.waddch(self._w, code | attr), "add_wch" if isinstance(args[0], str) else "waddch")
        elif what == 1:
            _ok(_c.wechochar(self._w, code | attr), name)
        else:
            _ok(_c.winsch(self._w, code | attr), name)

    def addch(self, *args: Any) -> None:
        _count("addch", args, 1, 4)
        if len(args) > 2:
            if _c.wmove(self._w, args[0], args[1]) < 0:
                _char(args[2])
                raise error(("add_wch" if isinstance(args[2], str) else "addch") + "() returned ERR")
            args = args[2:]
        self._put(0, "addch", args)

    def echochar(self, *args: Any) -> None:
        _count("echochar", args, 1, 2)
        self._put(1, "echochar", args)

    def insch(self, *args: Any) -> None:
        _count("insch", args, 1, 4)
        if len(args) > 2:
            if _c.wmove(self._w, args[0], args[1]) < 0:
                raise error("insch() returned ERR")
            args = args[2:]
        self._put(2, "insch", args)

    def _string(self, name: str, args: Any, counted: bool, insert: bool) -> None:
        plain = 2 if counted else 1
        _count(name, args, plain, plain + 3)
        rest: list = list(args)
        cname = ("ins" if insert else "add") + ("n" if counted else "") + "wstr"
        if len(rest) > plain + 1:
            _text(rest[2])
            if _c.wmove(self._w, rest[0], rest[1]) < 0:
                raise error(cname + "() returned ERR")
            rest = rest[2:]
        s = _text(rest[0])
        n: int = rest[1] if counted else -1
        styled = len(rest) > plain
        old = 0
        if styled:
            old = _c.getattrs(self._w)
            _c.wattrset(self._w, rest[plain])
        rc = _c.cu_insstr(self._w, s, n) if insert else _c.cu_addstr(self._w, s, n)
        if styled:
            _c.wattrset(self._w, old)
        _ok(rc, cname)

    def addstr(self, *args: Any) -> None:
        self._string("addstr", args, False, False)

    def addnstr(self, *args: Any) -> None:
        self._string("addnstr", args, True, False)

    def insstr(self, *args: Any) -> None:
        self._string("insstr", args, False, True)

    def insnstr(self, *args: Any) -> None:
        self._string("insnstr", args, True, True)

    def _line(self, name: str, args: Any, down: bool) -> None:
        _count(name, args, 2, 5)
        rest: Any = args
        if len(rest) > 3:
            rest = self._at(rest, 2)
        code = _char(rest[0])
        attr: int = rest[2] if len(rest) > 2 else 0
        if code < 0:
            _ok(_c.cu_put(6 if down else 5, self._w, -1 - code, attr, rest[1]), name)
        elif down:
            _ok(_c.wvline(self._w, code | attr, rest[1]), name)
        else:
            _ok(_c.whline(self._w, code | attr, rest[1]), name)

    def hline(self, *args: Any) -> None:
        self._line("hline", args, False)

    def vline(self, *args: Any) -> None:
        self._line("vline", args, True)

    def border(self, *args: Any) -> None:
        if len(args) > 8:
            raise TypeError("border expected at most 8 arguments, got %d" % len(args))
        codes: list = [_char(x) for x in args]
        while len(codes) < 8:
            codes.append(0)
        if min(codes) < 0:
            _ok(_c.cu_border(self._w, [-1 - x if x < 0 else x for x in codes]), "wborder_set")
        else:
            _ok(_c.wborder(self._w, codes[0], codes[1], codes[2], codes[3], codes[4], codes[5], codes[6], codes[7]),
                "border")

    def box(self, *args: Any) -> None:
        if len(args) == 1 or len(args) > 2:
            raise TypeError("_curses.window.box requires 0 to 2 arguments")
        if args:
            self.border(args[0], args[0], args[1], args[1])
        else:
            self.border()

    def _back(self, ch: Any, attr: int, setting: bool) -> None:
        code = _char(ch)
        if code < 0:
            _ok(_c.cu_put(4 if setting else 3, self._w, -1 - code, attr, 0), "bkgrnd")
        elif setting:
            _c.wbkgdset(self._w, code | attr)
        else:
            _ok(_c.wbkgd(self._w, code | attr), "bkgd")

    def bkgd(self, ch: Any, attr: int = 0, /) -> None:
        self._back(ch, attr, False)

    def bkgdset(self, ch: Any, attr: int = 0, /) -> None:
        self._back(ch, attr, True)

    def getbkgd(self) -> int:
        return _c.getbkgd(self._w)

    def inch(self, *args: Any) -> int:
        if args and _c.wmove(self._w, args[0], args[1]) < 0:
            return 4294967295
        return _c.winch(self._w)

    def instr(self, *args: Any) -> bytes:
        rest: Any = args
        if len(rest) > 1:
            if _c.wmove(self._w, rest[0], rest[1]) < 0:
                return b""
            rest = rest[2:]
        n: int = rest[0] if rest else 2047
        if n < 0:
            raise ValueError("'n' must be nonnegative")
        return _c.cu_instr(self._w, min(n, 2047))

    def delch(self, *args: Any) -> None:
        if args and _c.wmove(self._w, args[0], args[1]) < 0:
            raise error("mvwdelch() returned ERR")
        _ok(_c.wdelch(self._w), "wdelch")

    def chgat(self, *args: Any) -> None:
        # ([y, x,] [num,] attr)
        if len(args) < 1 or len(args) > 4:
            raise TypeError("_curses.window.chgat requires 1 to 4 arguments")
        rest: Any = args
        if len(rest) > 2:
            if _c.wmove(self._w, rest[0], rest[1]) < 0:
                raise error("chgat() returned ERR")
            rest = rest[2:]
        n: int = rest[0] if len(rest) == 2 else -1
        attr: int = rest[-1]
        y = _c.getcury(self._w)
        rc = _c.wchgat(self._w, n, attr & A_ATTRIBUTES, (attr >> 8) & 255, 0)
        _c.wtouchln(self._w, y, 1, 1)
        _ok(rc, "chgat")

    # ---- how text looks

    def attron(self, attr: int, /) -> None:
        _ok(_c.wattr_on(self._w, attr, 0), "attron")

    def attroff(self, attr: int, /) -> None:
        _ok(_c.wattr_off(self._w, attr, 0), "attroff")

    def attrset(self, attr: int, /) -> None:
        _ok(_c.wattrset(self._w, attr), "attrset")

    def standout(self) -> None:
        _ok(_c.wattrset(self._w, A_STANDOUT), "standout")

    def standend(self) -> None:
        _ok(_c.wattrset(self._w, A_NORMAL), "standend")

    # ---- input

    def _wait(self, ask: Any) -> Any:
        """What ask answers once there is input. The waiting is done here and not
        in ncurses, so that a signal's handler, Ctrl-C's too, gets its turn."""
        got: Any = None
        if _State.half:
            got = ask()                      # halfdelay goes before a window's own
            _c.cu_wait(0)
            return got
        left = self._delay
        _c.wtimeout(self._w, 0)
        got = ask()
        while got is None and left != 0:
            step = 200 if left < 0 or left > 200 else left
            quiet = _c.cu_wait(step)
            if left > 0:
                left -= step
            got = ask()
            if not quiet:
                break                        # a signal: ERR, unless it made a key
        _c.wtimeout(self._w, self._delay)
        return got

    def _key(self) -> Any:
        c = _c.wgetch(self._w)
        return None if c < 0 else c

    def _wide(self) -> Any:
        got: list = _c.cu_get_wch(self._w)
        if got[0] < 0:
            return None
        return got[1] if got[0] == 1 else chr(got[1])

    def getch(self, *args: Any) -> int:
        if args and _c.wmove(self._w, args[0], args[1]) < 0:
            return -1
        got: Any = self._wait(self._key)
        return -1 if got is None else got

    def getkey(self, *args: Any) -> str:
        c = self.getch(*args)
        if c < 0:
            raise error("no input")
        if c <= 255:
            return chr(c)
        name: Any = _c.cu_keyname(c)
        return "" if name is None else name.decode()

    def get_wch(self, *args: Any) -> Any:
        got: Any = None
        if not args or _c.wmove(self._w, args[0], args[1]) >= 0:
            got = self._wait(self._wide)
        if got is None:
            raise error("no input")
        return got

    def getstr(self, *args: Any) -> bytes:
        rest: Any = args
        if len(rest) > 1:
            if _c.wmove(self._w, rest[0], rest[1]) < 0:
                return b""
            rest = rest[2:]
        n: int = rest[0] if rest else 2047
        if n < 0:
            raise ValueError("'n' must be nonnegative")
        got: Any = _c.cu_getstr(self._w, min(n, 2047))
        return b"" if got is None else got

    def keypad(self, flag: Any, /) -> None:
        _ok(_c.keypad(self._w, bool(flag)), "keypad")

    def nodelay(self, flag: Any, /) -> None:
        self._delay = 0 if flag else -1
        _ok(_c.nodelay(self._w, bool(flag)), "nodelay")

    def notimeout(self, flag: Any, /) -> None:
        _ok(_c.notimeout(self._w, bool(flag)), "notimeout")

    def timeout(self, delay: int, /) -> None:
        self._delay = delay if delay >= 0 else -1
        _c.wtimeout(self._w, delay)

    # ---- the cursor, places and sizes

    def move(self, new_y: int, new_x: int, /) -> None:
        _ok(_c.wmove(self._w, new_y, new_x), "wmove")

    def getyx(self) -> Any:
        return _c.getcury(self._w), _c.getcurx(self._w)

    def getmaxyx(self) -> Any:
        return _c.getmaxy(self._w), _c.getmaxx(self._w)

    def getbegyx(self) -> Any:
        return _c.getbegy(self._w), _c.getbegx(self._w)

    def getparyx(self) -> Any:
        return _c.getpary(self._w), _c.getparx(self._w)

    def enclose(self, y: int, x: int, /) -> bool:
        return _c.wenclose(self._w, y, x)

    def mvwin(self, new_y: int, new_x: int, /) -> None:
        _ok(_c.mvwin(self._w, new_y, new_x), "mvwin")

    def mvderwin(self, par_y: int, par_x: int, /) -> None:
        _ok(_c.mvderwin(self._w, par_y, par_x), "mvderwin")

    def resize(self, nlines: int, ncols: int, /) -> None:
        _ok(_c.wresize(self._w, nlines, ncols), "wresize")

    # ---- clearing and scrolling

    def clear(self) -> None:
        _ok(_c.wclear(self._w), "wclear")

    def erase(self) -> None:
        _ok(_c.werase(self._w), "werase")

    def clrtobot(self) -> None:
        _ok(_c.wclrtobot(self._w), "wclrtobot")

    def clrtoeol(self) -> None:
        _ok(_c.wclrtoeol(self._w), "wclrtoeol")

    def deleteln(self) -> None:
        _ok(_c.winsdelln(self._w, -1), "wdeleteln")

    def insertln(self) -> None:
        _ok(_c.winsdelln(self._w, 1), "winsertln")

    def insdelln(self, nlines: int, /) -> None:
        _ok(_c.winsdelln(self._w, nlines), "winsdelln")

    def scroll(self, lines: int = 1, /) -> None:
        _ok(_c.wscrl(self._w, lines), "scroll")

    def setscrreg(self, top: int, bottom: int, /) -> None:
        _ok(_c.wsetscrreg(self._w, top, bottom), "wsetscrreg")

    # ---- options

    def scrollok(self, flag: Any, /) -> None:
        _ok(_c.scrollok(self._w, bool(flag)), "scrollok")

    def clearok(self, flag: Any, /) -> None:
        _ok(_c.clearok(self._w, bool(flag)), "clearok")

    def leaveok(self, flag: Any, /) -> None:
        _ok(_c.leaveok(self._w, bool(flag)), "leaveok")

    def idlok(self, flag: Any, /) -> None:
        _ok(_c.idlok(self._w, bool(flag)), "idlok")

    def idcok(self, flag: Any, /) -> None:
        _c.idcok(self._w, bool(flag))

    def immedok(self, flag: Any, /) -> None:
        _c.immedok(self._w, bool(flag))

    def syncok(self, flag: Any, /) -> None:
        _ok(_c.syncok(self._w, bool(flag)), "syncok")

    # ---- to the screen

    def _show(self, name: str, args: Any, later: bool) -> None:
        if _c.is_pad(self._w):
            if len(args) != 6:
                raise error(name + "() for a pad requires 6 arguments")
            if later:
                _ok(_c.pnoutrefresh(self._w, args[0], args[1], args[2], args[3], args[4], args[5]), "pnoutrefresh")
            else:
                _ok(_c.prefresh(self._w, args[0], args[1], args[2], args[3], args[4], args[5]), "prefresh")
            return
        if args:
            raise TypeError("%s() takes no arguments (%d given)" % (name, len(args)))
        if later:
            _ok(_c.wnoutrefresh(self._w), "wnoutrefresh")
        else:
            _ok(_c.wrefresh(self._w), "wrefresh")

    def refresh(self, *args: Any) -> None:
        self._show("refresh", args, False)

    def noutrefresh(self, *args: Any) -> None:
        self._show("noutrefresh", args, True)

    def redrawln(self, beg: int, num: int, /) -> None:
        _ok(_c.wredrawln(self._w, beg, num), "redrawln")

    def redrawwin(self) -> None:
        _ok(_c.redrawwin(self._w), "redrawwin")

    def touchwin(self) -> None:
        _ok(_c.touchwin(self._w), "touchwin")

    def untouchwin(self) -> None:
        _ok(_c.untouchwin(self._w), "untouchwin")

    def touchline(self, start: int, count: int, changed: Any = True, /) -> None:
        _ok(_c.wtouchln(self._w, start, count, 1 if changed else 0), "touchline")

    def is_linetouched(self, line: int, /) -> bool:
        if line < 0 or line >= _c.getmaxy(self._w):
            raise TypeError("is_linetouched: line number outside of boundaries")
        return _c.is_linetouched(self._w, line)

    def is_wintouched(self) -> bool:
        return _c.is_wintouched(self._w)

    def syncup(self) -> None:
        _c.wsyncup(self._w)

    def syncdown(self) -> None:
        _c.wsyncdown(self._w)

    def cursyncup(self) -> None:
        _c.wcursyncup(self._w)

    # ---- more windows

    def _inner(self, name: str, args: Any) -> Any:
        rows = 0
        cols = 0
        rest: Any = args
        if len(rest) == 4:
            rows = rest[0]
            cols = rest[1]
            rest = rest[2:]
        elif len(rest) != 2:
            raise TypeError("_curses.window.%s requires 2 to 4 arguments" % name)
        if _c.is_pad(self._w):
            return _made(_c.subpad(self._w, rows, cols, rest[0], rest[1]), self)
        if name == "subwin":
            return _made(_c.subwin(self._w, rows, cols, rest[0], rest[1]), self)
        return _made(_c.derwin(self._w, rows, cols, rest[0], rest[1]), self)

    def subwin(self, *args: Any) -> Any:
        return self._inner("subwin", args)

    def derwin(self, *args: Any) -> Any:
        return self._inner("derwin", args)

    def subpad(self, *args: Any) -> Any:
        if not _c.is_pad(self._w):
            raise error("curses function returned NULL")
        return self._inner("subpad", args)

    def _onto(self, name: str, other: Any, args: Any) -> None:
        if len(args) == 6:
            _ok(_c.copywin(self._w, other._w, args[0], args[1], args[2], args[3], args[4], args[5],
                           1 if name == "overlay" else 0), "copywin")
        elif args:
            raise TypeError("_curses.window.%s requires 1 to 7 arguments" % name)
        elif name == "overlay":
            _ok(_c.overlay(self._w, other._w), "overlay")
        else:
            _ok(_c.overwrite(self._w, other._w), "overwrite")

    def overlay(self, destwin: Any, *args: Any) -> None:
        self._onto("overlay", destwin, args)

    def overwrite(self, destwin: Any, *args: Any) -> None:
        self._onto("overwrite", destwin, args)

    def putwin(self, file: Any, /) -> None:
        data: Any = _c.cu_putwin(self._w)
        if data is None:
            raise error("putwin() returned ERR")
        file.write(data)


def _made(handle: int, parent: Any) -> Any:
    if handle == 0:
        raise error("curses function returned NULL")
    return window(handle, parent, True)


def _sizes() -> None:
    global LINES, COLS
    LINES = _c.cu_number("LINES")
    COLS = _c.cu_number("COLS")


def _environment() -> None:
    """C has an environment of its own, which os.environ's changes do not reach."""
    for name in ("TERM", "TERMINFO", "TERMINFO_DIRS", "HOME", "LINES", "COLUMNS", "ESCDELAY",
                 "LC_ALL", "LC_CTYPE", "LANG"):
        _c.cu_setenv(name, os.environ.get(name))


def setupterm(term: Any = None, fd: int = -1) -> None:
    if _State.term:
        return
    _environment()
    if fd == -1:
        fd = sys.stdout.fileno()
    rc = _c.cu_setupterm(term, fd)
    if rc == 2:
        raise error("setupterm: could not find terminal")
    if rc == 3:
        raise error("setupterm: could not find terminfo database")
    if rc != 0:
        raise error("setupterm: unknown error")
    _State.term = True


def initscr() -> Any:
    global ACS_BBSS, ACS_BLOCK, ACS_BOARD, ACS_BSBS, ACS_BSSB, ACS_BSSS, ACS_BTEE, ACS_BULLET, ACS_CKBOARD
    global ACS_DARROW, ACS_DEGREE, ACS_DIAMOND, ACS_GEQUAL, ACS_HLINE, ACS_LANTERN, ACS_LARROW, ACS_LEQUAL
    global ACS_LLCORNER, ACS_LRCORNER, ACS_LTEE, ACS_NEQUAL, ACS_PI, ACS_PLMINUS, ACS_PLUS, ACS_RARROW
    global ACS_RTEE, ACS_S1, ACS_S3, ACS_S7, ACS_S9, ACS_SBBS, ACS_SBSB, ACS_SBSS, ACS_SSBB, ACS_SSBS
    global ACS_SSSB, ACS_SSSS, ACS_STERLING, ACS_TTEE, ACS_UARROW, ACS_ULCORNER, ACS_URCORNER, ACS_VLINE
    if _State.screen is not None:
        _ok(_c.wrefresh(_State.screen._w), "wrefresh")
        return _State.screen
    sys.stdout.flush()
    _environment()
    _c.cu_locale()
    setupterm(os.environ.get("TERM", "unknown"), 1)
    handle = _c.initscr()
    if handle == 0:
        raise error("curses function returned NULL")
    _State.screen = window(handle, None, False)
    ACS_BBSS = _c.cu_acs(107)
    ACS_BLOCK = _c.cu_acs(48)
    ACS_BOARD = _c.cu_acs(104)
    ACS_BSBS = _c.cu_acs(113)
    ACS_BSSB = _c.cu_acs(108)
    ACS_BSSS = _c.cu_acs(119)
    ACS_BTEE = _c.cu_acs(118)
    ACS_BULLET = _c.cu_acs(126)
    ACS_CKBOARD = _c.cu_acs(97)
    ACS_DARROW = _c.cu_acs(46)
    ACS_DEGREE = _c.cu_acs(102)
    ACS_DIAMOND = _c.cu_acs(96)
    ACS_GEQUAL = _c.cu_acs(122)
    ACS_HLINE = _c.cu_acs(113)
    ACS_LANTERN = _c.cu_acs(105)
    ACS_LARROW = _c.cu_acs(44)
    ACS_LEQUAL = _c.cu_acs(121)
    ACS_LLCORNER = _c.cu_acs(109)
    ACS_LRCORNER = _c.cu_acs(106)
    ACS_LTEE = _c.cu_acs(116)
    ACS_NEQUAL = _c.cu_acs(124)
    ACS_PI = _c.cu_acs(123)
    ACS_PLMINUS = _c.cu_acs(103)
    ACS_PLUS = _c.cu_acs(110)
    ACS_RARROW = _c.cu_acs(43)
    ACS_RTEE = _c.cu_acs(117)
    ACS_S1 = _c.cu_acs(111)
    ACS_S3 = _c.cu_acs(112)
    ACS_S7 = _c.cu_acs(114)
    ACS_S9 = _c.cu_acs(115)
    ACS_SBBS = _c.cu_acs(106)
    ACS_SBSB = _c.cu_acs(120)
    ACS_SBSS = _c.cu_acs(117)
    ACS_SSBB = _c.cu_acs(109)
    ACS_SSBS = _c.cu_acs(118)
    ACS_SSSB = _c.cu_acs(116)
    ACS_SSSS = _c.cu_acs(110)
    ACS_STERLING = _c.cu_acs(125)
    ACS_TTEE = _c.cu_acs(119)
    ACS_UARROW = _c.cu_acs(45)
    ACS_ULCORNER = _c.cu_acs(108)
    ACS_URCORNER = _c.cu_acs(107)
    ACS_VLINE = _c.cu_acs(120)
    _sizes()
    return _State.screen


def start_color() -> None:
    global COLORS, COLOR_PAIRS
    _need(1)
    _ok(_c.start_color(), "start_color")
    _State.colors = True
    COLORS = _c.cu_number("COLORS")
    COLOR_PAIRS = _c.cu_number("COLOR_PAIRS")


def wrapper(func: Any, /, *args: Any, **kwds: Any) -> Any:
    """func(the screen, ...) with keys at once and unechoed; the terminal is
    put back whatever happens."""
    stdscr = initscr()
    try:
        noecho()
        cbreak()
        stdscr.keypad(True)
        try:
            start_color()
        except error:
            pass
        return func(stdscr, *args, **kwds)
    finally:
        stdscr.keypad(False)
        echo()
        nocbreak()
        endwin()


def newwin(*args: Any) -> Any:
    # (nlines, ncols[, begin_y, begin_x])
    if len(args) != 2 and len(args) != 4:
        raise TypeError("_curses.newwin requires 2 to 4 arguments")
    _need(1)
    if len(args) == 2:
        return _made(_c.newwin(args[0], args[1], 0, 0), None)
    return _made(_c.newwin(args[0], args[1], args[2], args[3]), None)


def newpad(nlines: int, ncols: int, /) -> Any:
    _need(1)
    return _made(_c.newpad(nlines, ncols), None)


def getwin(file: Any, /) -> Any:
    _need(1)
    return _made(_c.cu_getwin(file.read()), None)


# ---- the terminal's modes


def beep() -> None:
    _need(1)
    _ok(_c.beep(), "beep")


def flash() -> None:
    _need(1)
    _ok(_c.flash(), "flash")


def flushinp() -> None:
    _need(1)
    _c.flushinp()


def doupdate() -> None:
    _need(1)
    _ok(_c.doupdate(), "doupdate")


def resetty() -> None:
    _need(1)
    _ok(_c.resetty(), "resetty")


def savetty() -> None:
    _need(1)
    _ok(_c.savetty(), "savetty")


def noecho() -> None:
    _need(1)
    _ok(_c.noecho(), "noecho")


def nonl() -> None:
    _need(1)
    _ok(_c.nonl(), "nonl")


def def_prog_mode() -> None:
    _need(1)
    _ok(_c.def_prog_mode(), "def_prog_mode")


def def_shell_mode() -> None:
    _need(1)
    _ok(_c.def_shell_mode(), "def_shell_mode")


def reset_prog_mode() -> None:
    _need(1)
    _ok(_c.reset_prog_mode(), "reset_prog_mode")


def reset_shell_mode() -> None:
    _need(1)
    _ok(_c.reset_shell_mode(), "reset_shell_mode")


def endwin() -> None:
    _need(1)
    _ok(_c.endwin(), "endwin")


def isendwin() -> bool:
    _need(1)
    return _c.isendwin()


def nocbreak() -> None:
    _need(1)
    _State.half = False
    _ok(_c.nocbreak(), "nocbreak")


def noraw() -> None:
    _need(1)
    _ok(_c.noraw(), "noraw")


def cbreak(flag: Any = True, /) -> None:
    _need(1)
    _State.half = False
    _ok(_c.cbreak() if flag else _c.nocbreak(), "cbreak" if flag else "nocbreak")


def raw(flag: Any = True, /) -> None:
    _need(1)
    _State.half = False
    _ok(_c.raw() if flag else _c.noraw(), "raw" if flag else "noraw")


def echo(flag: Any = True, /) -> None:
    _need(1)
    _ok(_c.echo() if flag else _c.noecho(), "echo" if flag else "noecho")


def nl(flag: Any = True, /) -> None:
    _need(1)
    _ok(_c.nl() if flag else _c.nonl(), "nl" if flag else "nonl")


def halfdelay(tenths: int, /) -> None:
    _need(1)
    _ok(_c.halfdelay(tenths), "halfdelay")
    _State.half = True


def intrflush(flag: Any, /) -> None:
    _need(1)
    _ok(_c.intrflush(0, bool(flag)), "intrflush")


def meta(yes: Any, /) -> None:
    _need(1)
    _ok(_c.meta(_State.screen._w, bool(yes)), "meta")


def qiflush(flag: Any = True, /) -> None:
    _need(1)
    if flag:
        _c.qiflush()
    else:
        _c.noqiflush()


def noqiflush() -> None:
    qiflush(False)


def typeahead(fd: int, /) -> None:
    _need(1)
    _ok(_c.typeahead(fd), "typeahead")


def filter() -> None:
    _c.filter()


def use_env(flag: Any, /) -> None:
    _c.use_env(bool(flag))


def curs_set(visibility: int, /) -> int:
    _need(1)
    was = _c.curs_set(visibility)
    _ok(was, "curs_set")
    return was


def napms(ms: int, /) -> int:
    _need(1)
    return _c.napms(ms)


def delay_output(ms: int, /) -> None:
    _need(1)
    _ok(_c.delay_output(ms), "delay_output")


def get_escdelay() -> int:
    return _c.get_escdelay()


def set_escdelay(ms: int, /) -> None:
    if ms <= 0:
        raise ValueError("ms must be > 0")
    _ok(_c.set_escdelay(ms), "set_escdelay")


def get_tabsize() -> int:
    return _c.cu_number("TABSIZE")


def getsyx() -> Any:
    _need(1)
    return tuple(_c.cu_getsyx())


def setsyx(y: int, x: int, /) -> None:
    _need(1)
    _c.cu_setsyx(y, x)


def is_term_resized(nlines: int, ncols: int, /) -> bool:
    _need(1)
    return _c.is_term_resized(nlines, ncols)


def resizeterm(nlines: int, ncols: int, /) -> None:
    _need(1)
    _ok(_c.resizeterm(nlines, ncols), "resizeterm")
    _sizes()


def resize_term(nlines: int, ncols: int, /) -> None:
    _need(1)
    _ok(_c.resize_term(nlines, ncols), "resize_term")
    _sizes()


def update_lines_cols() -> None:
    _need(1)
    _sizes()


# ---- colours


def has_colors() -> bool:
    _need(1)
    return _c.has_colors()


def can_change_color() -> bool:
    _need(1)
    return _c.can_change_color()


def has_extended_color_support() -> bool:
    return True


def _color(n: int) -> None:
    if n < 0:
        raise ValueError("Color number is less than 0.")
    if n >= COLORS:
        raise ValueError("Color number is greater than COLORS-1 (%d)." % (COLORS - 1))


def _pair(n: int) -> None:
    if n < 0:
        raise ValueError("Color pair is less than 0.")
    if n >= COLOR_PAIRS:
        raise ValueError("Color pair is greater than COLOR_PAIRS-1 (%d)." % (COLOR_PAIRS - 1))


def init_pair(pair_number: int, fg: int, bg: int, /) -> None:
    _need(1)
    if fg != -1:
        _color(fg)
    if bg != -1:
        _color(bg)
    _need(2)
    _pair(pair_number)
    _ok(_c.init_extended_pair(pair_number, fg, bg), "init_extended_pair")


def init_color(color_number: int, r: int, g: int, b: int, /) -> None:
    _need(1)
    _need(2)
    _color(color_number)
    for part in (r, g, b):
        if part < 0:
            raise ValueError("Color component is less than 0")
        if part > 1000:
            raise ValueError("Color component is greater than 1000")
    _ok(_c.init_extended_color(color_number, r, g, b), "init_extended_color")


def color_pair(pair_number: int, /) -> int:
    _need(1)
    _need(2)
    return (pair_number << 8) & A_COLOR


def pair_number(attr: int, /) -> int:
    _need(1)
    _need(2)
    return (attr & A_COLOR) >> 8


def color_content(color_number: int, /) -> Any:
    _need(1)
    _need(2)
    _color(color_number)
    got: Any = _c.cu_color(color_number)
    if got is None:
        raise error("extended_color_content() returned ERR")
    return tuple(got)


def pair_content(pair_number: int, /) -> Any:
    _need(1)
    _need(2)
    _pair(pair_number)
    got: Any = _c.cu_pair(pair_number)
    if got is None:
        raise error("extended_pair_content() returned ERR")
    return tuple(got)


def use_default_colors() -> None:
    _need(1)
    _need(2)
    _ok(_c.use_default_colors(), "use_default_colors")


def assume_default_colors(fg: int, bg: int, /) -> None:
    _need(1)
    _need(2)
    _ok(_c.assume_default_colors(fg, bg), "assume_default_colors")


# ---- keys and the mouse


def ungetch(ch: Any, /) -> None:
    _need(1)
    n = _char(ch)
    if n < 0:
        raise OverflowError("byte doesn't fit in chtype")
    _ok(_c.ungetch(n), "ungetch")


def unget_wch(ch: Any, /) -> None:
    _need(1)
    n: int = ord(ch) if isinstance(ch, str) else ch
    _ok(_c.unget_wch(n), "unget_wch")


def has_key(key: int, /) -> bool:
    _need(1)
    return _c.has_key(key) != 0


def keyname(key: int, /) -> bytes:
    _need(1)
    if key < 0:
        raise ValueError("invalid key number")
    name: Any = _c.cu_keyname(key)
    return b"" if name is None else name


def unctrl(ch: Any, /) -> bytes:
    _need(1)
    return _c.cu_unctrl(_char(ch))


def getmouse() -> Any:
    _need(1)
    got: Any = _c.cu_getmouse()
    if got is None:
        raise error("getmouse() returned ERR")
    return tuple(got)


def ungetmouse(id: int, x: int, y: int, z: int, bstate: int, /) -> None:
    _need(1)
    _ok(_c.cu_ungetmouse(id, x, y, z, bstate), "ungetmouse")


def mousemask(newmask: int, /) -> Any:
    _need(1)
    return tuple(_c.cu_mousemask(newmask))


def mouseinterval(interval: int, /) -> int:
    _need(1)
    was = _c.mouseinterval(interval)
    _ok(was, "mouseinterval")
    return was


# ---- what the terminal can do


def baudrate() -> int:
    _need(1)
    return _c.baudrate()


def erasechar() -> bytes:
    _need(1)
    return bytes([_c.erasechar() & 255])


def killchar() -> bytes:
    _need(1)
    return bytes([_c.killchar() & 255])


def has_ic() -> bool:
    _need(1)
    return _c.has_ic()


def has_il() -> bool:
    _need(1)
    return _c.has_il()


def longname() -> bytes:
    _need(1)
    return _c.cu_longname()


def termname() -> bytes:
    _need(1)
    return _c.cu_termname()


def termattrs() -> int:
    _need(1)
    return _c.termattrs()


def tigetflag(capname: str, /) -> int:
    _need(0)
    return _c.cu_tigetflag(capname)


def tigetnum(capname: str, /) -> int:
    _need(0)
    return _c.cu_tigetnum(capname)


def tigetstr(capname: str, /) -> Any:
    _need(0)
    return _c.cu_tigetstr(capname)


def tparm(str: bytes, /, *args: int) -> bytes:
    _need(0)
    got: Any = _c.cu_tparm(str, list(args))
    if got is None:
        raise error("tparm() returned NULL")
    return got


def putp(string: bytes, /) -> None:
    sys.stdout.flush()
    _ok(_c.cu_putp(string), "putp")
