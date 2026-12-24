# SPDX-License-Identifier: 0BSD
"""getpass for Nil Python."""
import os
import sys


class GetPassWarning(UserWarning):
    pass


def getuser():
    for name in ("LOGNAME", "USER", "LNAME", "USERNAME"):
        user = os.environ.get(name)
        if user:
            return user
    uid = os.getuid()
    try:
        with open("/etc/passwd") as f:
            for line in f:
                parts = line.split(":")
                if len(parts) > 2 and parts[2] == str(uid):
                    return parts[0]
    except OSError:
        pass
    raise OSError("No username set in the environment")


def getpass(prompt="Password: ", stream=None, *, echo_char=None):
    # the terminal itself, so that it works with stdin redirected
    import termios
    out = stream
    try:
        fd = os.open("/dev/tty", os.O_RDWR | os.O_NOCTTY)
    except OSError:
        fd = -1
    if fd < 0:
        sys.stderr.write("Warning: Password input may be echoed.\n")
        sys.stderr.write(prompt)
        sys.stderr.flush()
        line = sys.stdin.readline()
        if not line:
            raise EOFError
        return line.rstrip("\n")
    try:
        old = termios.tcgetattr(fd)
        new = termios.tcgetattr(fd)
        new[3] = new[3] & ~termios.ECHO
        try:
            termios.tcsetattr(fd, termios.TCSAFLUSH, new)
            if out is None:
                os.write(fd, prompt.encode())
            else:
                out.write(prompt)
                out.flush()
            data = b""
            while True:
                c = os.read(fd, 1)
                if not c:
                    if not data:
                        raise EOFError
                    break
                if c == b"\n":
                    break
                data += c
            return data.decode()
        finally:
            termios.tcsetattr(fd, termios.TCSAFLUSH, old)
            os.write(fd, b"\n")
    finally:
        os.close(fd)
