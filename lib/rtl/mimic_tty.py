# SPDX-License-Identifier: 0BSD
"""tty for Nil Python."""
from termios import *
import termios

IFLAG = 0
OFLAG = 1
CFLAG = 2
LFLAG = 3
ISPEED = 4
OSPEED = 5
CC = 6


def cfmakeraw(mode):
    mode[IFLAG] &= ~(termios.IGNBRK | termios.BRKINT | termios.IGNPAR | termios.PARMRK | termios.INPCK |
                     termios.ISTRIP | termios.INLCR | termios.IGNCR | termios.ICRNL | termios.IXON |
                     termios.IXANY | termios.IXOFF)
    mode[OFLAG] &= ~termios.OPOST
    mode[CFLAG] &= ~(termios.PARENB | termios.CSIZE)
    mode[CFLAG] |= termios.CS8
    mode[LFLAG] &= ~(termios.ECHO | termios.ECHOE | termios.ECHOK | termios.ECHONL | termios.ICANON |
                     termios.IEXTEN | termios.ISIG | termios.NOFLSH | termios.TOSTOP)
    mode[CC] = list(mode[CC])
    mode[CC][termios.VMIN] = 1
    mode[CC][termios.VTIME] = 0


def cfmakecbreak(mode):
    mode[LFLAG] &= ~(termios.ECHO | termios.ICANON)
    mode[CC] = list(mode[CC])
    mode[CC][termios.VMIN] = 1
    mode[CC][termios.VTIME] = 0


def setraw(fd, when=termios.TCSAFLUSH):
    old = termios.tcgetattr(fd)
    new = list(old)
    cfmakeraw(new)
    termios.tcsetattr(fd, when, new)
    return old


def setcbreak(fd, when=termios.TCSAFLUSH):
    old = termios.tcgetattr(fd)
    new = list(old)
    cfmakecbreak(new)
    termios.tcsetattr(fd, when, new)
    return old
