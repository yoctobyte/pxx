# SPDX-License-Identifier: 0BSD
"""The lines of several files, one after the other."""
import os
import sys

_state = None


class FileInput:
    def __init__(self, files=None, inplace=False, backup="", *, mode="r", openhook=None,
                 encoding=None, errors=None):
        if isinstance(files, (str, bytes)):
            files = (files,)
        elif files is None:
            files = sys.argv[1:]
            if not files:
                files = ("-",)
        if mode not in ("r", "rb"):
            raise ValueError("FileInput opening mode must be 'r' or 'rb'")
        if inplace and openhook:
            raise ValueError("FileInput cannot use an opening hook in inplace mode")
        self._files = [f for f in files]
        self._inplace = inplace
        self._backup = backup
        self._mode = mode
        self._openhook = openhook
        self._name = None
        self._file = None
        self._stdin = False
        self._lineno = 0
        self._filelineno = 0
        self._out = None
        self._old = None
        self._saved = None

    def __enter__(self):
        return self

    def __exit__(self, a, b, c):
        self.close()
        return False

    def __iter__(self):
        return self

    def __next__(self):
        line = self.readline()
        if not line:
            raise StopIteration
        return line

    def close(self):
        self.nextfile()
        self._files = []

    def nextfile(self):
        if self._old is not None:
            sys.stdout = self._old
            self._old = None
            self._out.close()
            self._out = None
        if self._file is not None and not self._stdin:
            self._file.close()
        self._file = None
        self._stdin = False
        if self._saved is not None:
            if not self._backup:
                os.unlink(self._saved)
            self._saved = None

    def _open(self):
        self._name = self._files.pop(0)
        self._filelineno = 0
        if self._name == "-":
            self._name = "<stdin>"
            self._stdin = True
            self._file = sys.stdin
        elif self._inplace:
            self._saved = os.fspath(self._name) + (self._backup or ".bak")
            if os.path.exists(self._saved):
                os.unlink(self._saved)
            os.rename(self._name, self._saved)
            self._file = open(self._saved, self._mode)
            self._out = open(self._name, "w")
            self._old = sys.stdout
            sys.stdout = self._out
        elif self._openhook is not None:
            self._file = self._openhook(self._name, self._mode)
        else:
            self._file = open(self._name, self._mode)

    def readline(self):
        while True:
            if self._file is None:
                if not self._files:
                    return b"" if "b" in self._mode else ""
                self._open()
            line = self._file.readline()
            if line:
                self._lineno += 1
                self._filelineno += 1
                return line
            self.nextfile()

    def filename(self):
        return self._name

    def lineno(self):
        return self._lineno

    def filelineno(self):
        return self._filelineno

    def fileno(self):
        return self._file.fileno() if self._file is not None else -1

    def isfirstline(self):
        return self._filelineno == 1

    def isstdin(self):
        return self._stdin


def input(files=None, inplace=False, backup="", *, mode="r", openhook=None, encoding=None,
          errors=None):
    global _state
    if _state is not None and _state._file is not None:
        raise RuntimeError("input() already active")
    _state = FileInput(files, inplace, backup, mode=mode, openhook=openhook)
    return _state


def _active():
    if _state is None:
        raise RuntimeError("no active input()")
    return _state


def close():
    global _state
    if _state is not None:
        _state.close()
        _state = None


def nextfile():
    _active().nextfile()


def filename():
    return _active().filename()


def lineno():
    return _active().lineno()


def filelineno():
    return _active().filelineno()


def fileno():
    return _active().fileno()


def isfirstline():
    return _active().isfirstline()


def isstdin():
    return _active().isstdin()


def hook_compressed(filename, mode, *, encoding=None, errors=None):
    if os.path.splitext(filename)[1] == ".gz":
        import gzip
        return gzip.open(filename, mode if "b" in mode else mode + "t")
    return open(filename, mode)
