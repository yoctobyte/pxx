# SPDX-License-Identifier: 0BSD
"""termios for Nil Python, on Linux."""
import os
import _pxxtty

B0 = 0
B1000000 = 0xf4240
B110 = 110
B115200 = 0x1c200
B1152000 = 0x119400
B1200 = 0x4b0
B134 = 134
B14400 = 0x3840
B150 = 150
B1500000 = 0x16e360
B1800 = 0x708
B19200 = 0x4b00
B200 = 200
B2000000 = 0x1e8480
B230400 = 0x38400
B2400 = 0x960
B2500000 = 0x2625a0
B28800 = 0x7080
B300 = 0x12c
B3000000 = 0x2dc6c0
B3500000 = 0x3567e0
B38400 = 0x9600
B4000000 = 0x3d0900
B460800 = 0x70800
B4800 = 0x12c0
B50 = 50
B500000 = 0x7a120
B57600 = 0xe100
B576000 = 0x8ca00
B600 = 0x258
B7200 = 0x1c20
B75 = 75
B76800 = 0x12c00
B921600 = 0xe1000
B9600 = 0x2580
BRKINT = 2
BS0 = 0
BS1 = 0x2000
BSDLY = 0x2000
CBAUD = 0x100f
CBAUDEX = 0x1000
CDSUSP = 25
CEOF = 4
CEOL = 0
CEOT = 4
CERASE = 127
CFLUSH = 15
CIBAUD = 0x100f0000
CINTR = 3
CKILL = 21
CLNEXT = 22
CLOCAL = 0x800
CQUIT = 28
CR0 = 0
CR1 = 0x200
CR2 = 0x400
CR3 = 0x600
CRDLY = 0x600
CREAD = 128
CRPRNT = 18
CRTSCTS = 0x80000000
CS5 = 0
CS6 = 16
CS7 = 32
CS8 = 48
CSIZE = 48
CSTART = 17
CSTOP = 19
CSTOPB = 64
CSUSP = 26
CWERASE = 23
ECHO = 8
ECHOCTL = 0x200
ECHOE = 16
ECHOK = 32
ECHOKE = 0x800
ECHONL = 64
ECHOPRT = 0x400
EXTA = 0x4b00
EXTB = 0x9600
EXTPROC = 0x10000
FF0 = 0
FF1 = 0x8000
FFDLY = 0x8000
FIOASYNC = 0x5452
FIOCLEX = 0x5451
FIONBIO = 0x5421
FIONCLEX = 0x5450
FIONREAD = 0x541b
FLUSHO = 0x1000
HUPCL = 0x400
IBSHIFT = 16
ICANON = 2
ICRNL = 0x100
IEXTEN = 0x8000
IGNBRK = 1
IGNCR = 128
IGNPAR = 4
IMAXBEL = 0x2000
INLCR = 64
INPCK = 16
IOCSIZE_MASK = 0x3fff0000
IOCSIZE_SHIFT = 16
ISIG = 1
ISTRIP = 32
IUCLC = 0x200
IUTF8 = 0x4000
IXANY = 0x800
IXOFF = 0x1000
IXON = 0x400
NCCS = 32
NL0 = 0
NL1 = 0x100
NLDLY = 0x100
NOFLSH = 128
N_MOUSE = 2
N_PPP = 3
N_SLIP = 1
N_STRIP = 4
N_TTY = 0
OCRNL = 8
OFDEL = 128
OFILL = 64
OLCUC = 2
ONLCR = 4
ONLRET = 32
ONOCR = 16
OPOST = 1
PARENB = 0x100
PARMRK = 8
PARODD = 0x200
PENDIN = 0x4000
TAB0 = 0
TAB1 = 0x800
TAB2 = 0x1000
TAB3 = 0x1800
TABDLY = 0x1800
TCFLSH = 0x540b
TCGETS = 0x5401
TCIFLUSH = 0
TCIOFF = 2
TCIOFLUSH = 2
TCION = 3
TCOFLUSH = 1
TCOOFF = 0
TCOON = 1
TCSADRAIN = 1
TCSAFLUSH = 2
TCSANOW = 0
TCSBRK = 0x5409
TCSBRKP = 0x5425
TCSETS = 0x5402
TCSETSF = 0x5404
TCSETSW = 0x5403
TCXONC = 0x540a
TIOCCONS = 0x541d
TIOCEXCL = 0x540c
TIOCGETD = 0x5424
TIOCGICOUNT = 0x545d
TIOCGLCKTRMIOS = 0x5456
TIOCGPGRP = 0x540f
TIOCGSERIAL = 0x541e
TIOCGSOFTCAR = 0x5419
TIOCGWINSZ = 0x5413
TIOCINQ = 0x541b
TIOCLINUX = 0x541c
TIOCMBIC = 0x5417
TIOCMBIS = 0x5416
TIOCMGET = 0x5415
TIOCMIWAIT = 0x545c
TIOCMSET = 0x5418
TIOCM_CAR = 64
TIOCM_CD = 64
TIOCM_CTS = 32
TIOCM_DSR = 0x100
TIOCM_DTR = 2
TIOCM_LE = 1
TIOCM_RI = 128
TIOCM_RNG = 128
TIOCM_RTS = 4
TIOCM_SR = 16
TIOCM_ST = 8
TIOCNOTTY = 0x5422
TIOCNXCL = 0x540d
TIOCOUTQ = 0x5411
TIOCPKT = 0x5420
TIOCPKT_DATA = 0
TIOCPKT_DOSTOP = 32
TIOCPKT_FLUSHREAD = 1
TIOCPKT_FLUSHWRITE = 2
TIOCPKT_NOSTOP = 16
TIOCPKT_START = 8
TIOCPKT_STOP = 4
TIOCSCTTY = 0x540e
TIOCSERCONFIG = 0x5453
TIOCSERGETLSR = 0x5459
TIOCSERGETMULTI = 0x545a
TIOCSERGSTRUCT = 0x5458
TIOCSERGWILD = 0x5454
TIOCSERSETMULTI = 0x545b
TIOCSERSWILD = 0x5455
TIOCSER_TEMT = 1
TIOCSETD = 0x5423
TIOCSLCKTRMIOS = 0x5457
TIOCSPGRP = 0x5410
TIOCSSERIAL = 0x541f
TIOCSSOFTCAR = 0x541a
TIOCSTI = 0x5412
TIOCSWINSZ = 0x5414
TOSTOP = 0x100
VDISCARD = 13
VEOF = 4
VEOL = 11
VEOL2 = 16
VERASE = 2
VINTR = 0
VKILL = 3
VLNEXT = 15
VMIN = 6
VQUIT = 1
VREPRINT = 12
VSTART = 8
VSTOP = 9
VSUSP = 10
VSWTC = 7
VSWTCH = 7
VT0 = 0
VT1 = 0x4000
VTDLY = 0x4000
VTIME = 5
VWERASE = 14
XCASE = 4
XTABS = 0x1800
_POSIX_VDISABLE = 0


# the B constants are the speeds themselves; the kernel has a code for each
_SPEEDS = {0: 0, 50: 1, 75: 2, 110: 3, 134: 4, 150: 5, 200: 6, 300: 7, 600: 8, 1200: 9, 1800: 10,
           2400: 11, 4800: 12, 9600: 13, 19200: 14, 38400: 15, 57600: 0x1001, 115200: 0x1002,
           230400: 0x1003, 460800: 0x1004, 500000: 0x1005, 576000: 0x1006, 921600: 0x1007,
           1000000: 0x1008, 1152000: 0x1009, 1500000: 0x100a, 2000000: 0x100b, 2500000: 0x100c,
           3000000: 0x100d, 3500000: 0x100e, 4000000: 0x100f}


def _speed_of(code):
    for speed, c in _SPEEDS.items():
        if c == code:
            return speed
    return 38400


class error(Exception):
    pass


def _fd(fd):
    if isinstance(fd, int):
        return int(fd)
    if hasattr(fd, "fileno"):
        return fd.fileno()
    raise TypeError("argument must be an int, or have a fileno() method.")


def _check(r):
    if r < 0:
        raise error(-r, os.strerror(-r))
    return r


def tcgetattr(fd):
    t = _pxxtty.tio_get(_fd(fd))
    _check(t[0])
    speed = _speed_of(t[3] & CBAUD)
    cc = [bytes([b]) for b in t[6]] + [b"\0"] * 13
    if not t[4] & ICANON:
        cc[VMIN] = t[6][VMIN]
        cc[VTIME] = t[6][VTIME]
    return [t[1], t[2], t[3], t[4], speed, speed, cc]


def tcsetattr(fd, when, attributes):
    if not isinstance(attributes, list) or len(attributes) != 7:
        raise TypeError("tcsetattr, arg 3: must be 7 element list")
    iflag, oflag, cflag, lflag, ispeed, ospeed, cc = attributes
    if not isinstance(cc, list) or len(cc) != 32:
        raise TypeError("tcsetattr: attributes[6] must be 32 element list")
    raw = bytearray(19)
    for i in range(19):
        x = cc[i]
        if isinstance(x, int):
            raw[i] = int(x)
        elif isinstance(x, bytes) and len(x) == 1:
            raw[i] = x[0]
        else:
            raise TypeError("tcsetattr: elements of attributes must be characters or integers")
    if ospeed not in _SPEEDS:
        raise error(22, "Invalid argument")
    if when not in (TCSANOW, TCSADRAIN, TCSAFLUSH):
        raise error(22, "Invalid argument")
    cflag = (cflag & ~CBAUD) | _SPEEDS[ospeed]
    _check(_pxxtty.tio_set(_fd(fd), TCSETS + when, iflag, oflag, cflag, lflag, 0, bytes(raw)))


def tcsendbreak(fd, duration):
    _check(_pxxtty.tio_num(_fd(fd), TCSBRK if duration == 0 else TCSBRKP, duration))


def tcdrain(fd):
    _check(_pxxtty.tio_num(_fd(fd), TCSBRK, 1))


def tcflush(fd, queue):
    _check(_pxxtty.tio_num(_fd(fd), TCFLSH, queue))


def tcflow(fd, action):
    _check(_pxxtty.tio_num(_fd(fd), TCXONC, action))


def tcgetwinsize(fd):
    b = bytearray(8)
    _check(_pxxtty.tio_buf(_fd(fd), TIOCGWINSZ, b))
    return (b[0] | b[1] << 8, b[2] | b[3] << 8)


def tcsetwinsize(fd, winsize):
    rows, cols = winsize
    b = bytearray([rows & 255, rows >> 8, cols & 255, cols >> 8, 0, 0, 0, 0])
    _check(_pxxtty.tio_buf(_fd(fd), TIOCSWINSZ, b))
