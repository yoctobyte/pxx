# SPDX-License-Identifier: 0BSD
import os
import select
import tty
from typing import Any

__all__ = ["openpty", "fork", "spawn"]

STDIN_FILENO = 0
STDOUT_FILENO = 1
STDERR_FILENO = 2
CHILD = 0


def openpty() -> Any:
    return os.openpty()


def fork() -> Any:
    """(pid, fd of the master side); in the child (0, -1), the terminal its own."""
    import fcntl
    import termios
    master, slave = os.openpty()
    pid = os.fork()
    if pid:
        os.close(slave)
        return pid, master
    os.close(master)
    os.setsid()
    fcntl.ioctl(slave, termios.TIOCSCTTY, 0)
    for fd in (0, 1, 2):
        os.dup2(slave, fd)
    if slave > 2:
        os.close(slave)
    return 0, -1


def _read(fd: int) -> bytes:
    return os.read(fd, 1024)


def _copy(master: int, master_read: Any, stdin_read: Any) -> None:
    fds = [master, STDIN_FILENO]
    to_child = b""
    while True:
        r, w, x = select.select(fds, [master] if to_child else [], [])
        if master in w:
            n = os.write(master, to_child)
            to_child = to_child[n:]
        if master in r:
            data: Any = b""
            try:
                data = master_read(master)
            except OSError:
                data = b""
            if not data:
                return
            while data:
                n = os.write(STDOUT_FILENO, data)
                data = data[n:]
        if STDIN_FILENO in r:
            more: Any = stdin_read(STDIN_FILENO)
            if more:
                to_child += more
            else:
                fds.remove(STDIN_FILENO)


def spawn(argv: Any, master_read: Any = _read, stdin_read: Any = _read) -> int:
    if isinstance(argv, str):
        argv = (argv,)
    pid, master = fork()
    if pid == CHILD:
        try:
            os.execlp(argv[0], *argv)
        except OSError:
            os._exit(1)
    mode: Any = None
    try:
        mode = tty.tcgetattr(STDIN_FILENO)
        tty.setraw(STDIN_FILENO)
    except tty.error:
        mode = None
    try:
        _copy(master, master_read, stdin_read)
    finally:
        if mode is not None:
            tty.tcsetattr(STDIN_FILENO, tty.TCSAFLUSH, mode)
    os.close(master)
    return os.waitpid(pid, 0)[1]
