# SPDX-License-Identifier: 0BSD
# syslog: datagrams to /dev/log, as the C library sends them.
import os
import socket
import sys
import time
from typing import Any

LOG_EMERG = 0
LOG_ALERT = 1
LOG_CRIT = 2
LOG_ERR = 3
LOG_WARNING = 4
LOG_NOTICE = 5
LOG_INFO = 6
LOG_DEBUG = 7

LOG_KERN = 0
LOG_USER = 8
LOG_MAIL = 16
LOG_DAEMON = 24
LOG_AUTH = 32
LOG_SYSLOG = 40
LOG_LPR = 48
LOG_NEWS = 56
LOG_UUCP = 64
LOG_CRON = 72
LOG_AUTHPRIV = 80
LOG_FTP = 88
LOG_LOCAL0 = 128
LOG_LOCAL1 = 136
LOG_LOCAL2 = 144
LOG_LOCAL3 = 152
LOG_LOCAL4 = 160
LOG_LOCAL5 = 168
LOG_LOCAL6 = 176
LOG_LOCAL7 = 184

LOG_PID = 1
LOG_CONS = 2
LOG_ODELAY = 4
LOG_NDELAY = 8
LOG_NOWAIT = 16
LOG_PERROR = 32

_PATH = "/dev/log"
_MONTHS = ("Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec")

_ident: Any = None
_option = 0
_facility = LOG_USER
_mask = 255
_sock: Any = None


def LOG_MASK(pri: int) -> int:
    return 1 << pri


def LOG_UPTO(pri: int) -> int:
    return (1 << (pri + 1)) - 1


def openlog(ident: Any = None, logoption: int = 0, facility: int = LOG_USER) -> None:
    global _ident, _option, _facility
    if ident is None:
        ident = os.path.basename(sys.argv[0]) if sys.argv and sys.argv[0] else None
    _ident = ident
    _option = logoption
    _facility = facility
    if logoption & LOG_NDELAY:
        _connect()


def _connect() -> bool:
    global _sock
    if _sock is None:
        s: Any = socket.socket(socket.AF_UNIX, socket.SOCK_DGRAM)
        try:
            s.connect(_PATH)
        except OSError:
            s.close()
            return False
        _sock = s
    return True


def _syslog(priority: int, message: str) -> None:
    global _sock
    if _ident is None:
        openlog()
    if not (1 << (priority & 7)) & _mask:
        return
    if not priority & ~7:
        priority |= _facility
    head = _ident or ""
    if _option & LOG_PID:
        head += "[%d]" % os.getpid()
    if head:
        head += ": "
    if _option & LOG_PERROR:
        sys.stderr.write(head + message + ("" if message.endswith("\n") else "\n"))
        sys.stderr.flush()
    t = time.localtime()
    stamp = "%s %2d %02d:%02d:%02d " % (_MONTHS[t.tm_mon - 1], t.tm_mday, t.tm_hour, t.tm_min, t.tm_sec)
    data = ("<%d>" % priority + stamp + head + message).encode("utf-8", "surrogateescape")
    for attempt in (0, 1):
        if not _connect():
            return
        s: Any = _sock
        try:
            s.send(data)
            return
        except OSError:
            s.close()
            _sock = None


def syslog(*args: Any) -> None:
    if len(args) == 1:
        if not isinstance(args[0], str):
            raise TypeError("syslog.syslog requires 1 to 2 arguments")
        _syslog(LOG_INFO, args[0])
    elif len(args) == 2:
        _syslog(args[0], args[1])
    else:
        raise TypeError("syslog.syslog requires 1 to 2 arguments")


def setlogmask(maskpri: int) -> int:
    global _mask
    was = _mask
    if maskpri:
        _mask = maskpri
    return was


def closelog() -> None:
    global _sock, _ident, _option, _facility
    s: Any = _sock
    if s is not None:
        s.close()
    _sock = None
    _ident = None
    _option = 0
    _facility = LOG_USER
