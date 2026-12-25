# SPDX-License-Identifier: 0BSD
"""code: a prompt inside a program. A traceback names the error but not the
lines it passed: a compiled program does not keep them."""
from typing import Any
import sys
import _pxxexec
from codeop import CommandCompiler, compile_command

__all__ = ["InteractiveInterpreter", "InteractiveConsole", "interact", "compile_command"]


class InteractiveInterpreter:
    def __init__(self, locals=None):
        if locals is None:
            locals = {"__name__": "__console__", "__doc__": None}
        self.locals: Any = locals
        self.compile = CommandCompiler()

    def runsource(self, source, filename="<input>", symbol="single"):
        """Run source; True when it is the start of a statement and more is needed."""
        code: Any = None
        try:
            code = self.compile(source, filename, symbol)
        except (OverflowError, SyntaxError, ValueError):
            self.showsyntaxerror(filename, source=source)
            return False
        if code is None:
            return True
        self.runcode(code)
        return False

    def runcode(self, code):
        try:
            _pxxexec.run_exec(code, self.locals)
        except SystemExit:
            raise
        except BaseException as e:
            self._last(e)
            self.showtraceback()

    def _last(self, e: Any):
        self._error: Any = e

    def showsyntaxerror(self, filename=None, **kwargs):
        e: Any = sys.exc_info()[1]
        text = ""
        if isinstance(e, SyntaxError):
            if filename is not None:
                text = '  File "' + str(filename) + '", line ' + str(e.lineno) + "\n"
            source: Any = kwargs.get("source", "")
            lines = source.split("\n")
            if e.lineno is not None and 0 < e.lineno <= len(lines):
                text = text + "    " + lines[e.lineno - 1].strip() + "\n"
            text = text + type(e).__name__ + ": " + str(e.msg) + "\n"
        else:
            text = type(e).__name__ + ": " + str(e) + "\n"
        self.write(text)

    def showtraceback(self):
        e: Any = self._error
        text = str(e)
        self.write("Traceback (most recent call last):\n" + type(e).__name__ +
                   (": " + text if text else "") + "\n")

    def write(self, data):
        sys.stderr.write(data)


class InteractiveConsole(InteractiveInterpreter):
    def __init__(self, locals=None, filename="<console>", *, local_exit=False):
        InteractiveInterpreter.__init__(self, locals)
        self.filename = filename
        self.local_exit = local_exit
        self.buffer: list = []

    def _name(self):
        return type(self).__name__

    def resetbuffer(self):
        self.buffer = []

    def interact(self, banner=None, exitmsg=None):
        if banner is None:
            self.write("Python " + sys.version + " on " + sys.platform + "\n(" +
                       self._name() + ")\n")
        elif banner:
            self.write(str(banner) + "\n")
        more = False
        while True:
            try:
                try:
                    line = self.raw_input("... " if more else ">>> ")
                except EOFError:
                    self.write("\n")
                    break
                more = self.push(line)
            except KeyboardInterrupt:
                self.write("\nKeyboardInterrupt\n")
                self.resetbuffer()
                more = False
            except SystemExit as e:
                if not self.local_exit:
                    raise
                self.write("\n")
                break
        if exitmsg is None:
            self.write("now exiting " + self._name() + "...\n")
        elif exitmsg != "":
            self.write(str(exitmsg) + "\n")

    def push(self, line, filename=None, _symbol="single"):
        self.buffer.append(line)
        more = self.runsource("\n".join(self.buffer), self.filename if filename is None else filename,
                              _symbol)
        if not more:
            self.resetbuffer()
        return more

    def raw_input(self, prompt=""):
        return input(prompt)


class _Reading(InteractiveConsole):
    def __init__(self, locals: Any, local_exit: Any, read: Any):
        InteractiveConsole.__init__(self, locals, "<console>", local_exit=local_exit)
        self._read: Any = read

    def _name(self):
        return "InteractiveConsole"

    def raw_input(self, prompt=""):
        return self._read(prompt)


def interact(banner=None, readfunc=None, local=None, exitmsg=None, local_exit=False):
    """A prompt that ends at the end of the input."""
    if readfunc is None:
        InteractiveConsole(local, local_exit=local_exit).interact(banner, exitmsg)
    else:
        _Reading(local, local_exit, readfunc).interact(banner, exitmsg)
