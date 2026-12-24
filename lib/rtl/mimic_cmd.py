# SPDX-License-Identifier: 0BSD
"""A base class for line-oriented command interpreters."""
import sys
from typing import Any

PROMPT = "(Cmd) "
IDENTCHARS = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_"


class Cmd:
    prompt = PROMPT
    identchars = IDENTCHARS
    ruler = "="
    lastcmd = ""
    intro: Any = None
    doc_leader = ""
    doc_header = "Documented commands (type help <topic>):"
    misc_header = "Miscellaneous help topics:"
    undoc_header = "Undocumented commands:"
    nohelp = "*** No help on %s"
    use_rawinput = 1

    def __init__(self, completekey="tab", stdin: Any = None, stdout: Any = None):
        self.stdin: Any = stdin
        self.stdout: Any = stdout
        self.cmdqueue = []
        self.completekey = completekey

    def _say(self, text):
        if self.stdout is None:
            sys.stdout.write(text)
        else:
            self.stdout.write(text)

    def cmdloop(self, intro: Any = None):
        self.preloop()
        if intro is not None:
            self.intro = intro
        if self.intro:
            self._say(str(self.intro) + "\n")
        stop: Any = None
        while not stop:
            if self.cmdqueue:
                line = self.cmdqueue.pop(0)
            elif self.use_rawinput and self.stdin is None:
                try:
                    line = input(self.prompt)
                except EOFError:
                    line = "EOF"
            else:
                self._say(self.prompt)
                if self.stdout is None:
                    sys.stdout.flush()
                else:
                    self.stdout.flush()
                line = sys.stdin.readline() if self.stdin is None else self.stdin.readline()
                line = line.rstrip("\r\n") if line else "EOF"
            line = self.precmd(line)
            stop = self.onecmd(line)
            stop = self.postcmd(stop, line)
        self.postloop()

    def precmd(self, line) -> Any:
        return line

    def postcmd(self, stop: Any, line) -> Any:
        return stop

    def preloop(self):
        pass

    def postloop(self):
        pass

    def parseline(self, line) -> Any:
        line = line.strip()
        if not line:
            return None, None, line
        if line[0] == "?":
            line = "help " + line[1:]
        elif line[0] == "!":
            if not hasattr(self, "do_shell"):
                return None, None, line
            line = "shell " + line[1:]
        i = 0
        while i < len(line) and line[i] in self.identchars:
            i += 1
        return line[:i], line[i:].strip(), line

    def onecmd(self, line) -> Any:
        cmd, arg, line = self.parseline(line)
        if not line:
            return self.emptyline()
        if cmd is None:
            return self.default(line)
        self.lastcmd = line
        if line == "EOF":
            self.lastcmd = ""
        if cmd == "":
            return self.default(line)
        func = getattr(self, "do_" + cmd, None)
        if func is None:
            return self.default(line)
        return func(arg)

    def emptyline(self) -> Any:
        if self.lastcmd:
            return self.onecmd(self.lastcmd)
        return None

    def default(self, line) -> Any:
        self._say("*** Unknown syntax: %s\n" % line)
        return None

    def completedefault(self, *ignored) -> Any:
        return []

    def completenames(self, text, *ignored) -> Any:
        want = "do_" + text
        return [n[3:] for n in self.get_names() if n.startswith(want)]

    def get_names(self) -> Any:
        return dir(self)

    def complete_help(self, *args) -> Any:
        text = args[0]
        found = set(self.completenames(text))
        for n in self.get_names():
            if n.startswith("help_" + text):
                found.add(n[5:])
        return list(found)

    def do_help(self, arg) -> Any:
        'List available commands with "help" or detailed help with "help cmd".'
        if arg:
            func = getattr(self, "help_" + arg, None)
            if func is not None:
                func()
                return None
            command = getattr(self, "do_" + arg, None)
            doc = _doc(arg, command)
            if doc:
                self._say("%s\n" % _clean(str(doc)))
            else:
                self._say("%s\n" % (self.nohelp % arg))
            return None
        names = sorted(set(self.get_names()))
        topics = [n[5:] for n in names if n.startswith("help_")]
        documented = []
        undocumented = []
        for n in names:
            if n.startswith("do_"):
                c = n[3:]
                if c in topics:
                    documented.append(c)
                    topics.remove(c)
                elif _doc(c, getattr(self, n)):
                    documented.append(c)
                else:
                    undocumented.append(c)
        self._say("%s\n" % self.doc_leader)
        self.print_topics(self.doc_header, documented, 15, 80)
        self.print_topics(self.misc_header, topics, 15, 80)
        self.print_topics(self.undoc_header, undocumented, 15, 80)
        return None

    def print_topics(self, header, cmds: Any, cmdlen, maxcol):
        if cmds:
            self._say("%s\n" % header)
            if self.ruler:
                self._say("%s\n" % (self.ruler * len(header)))
            self.columnize(cmds, maxcol - 1)
            self._say("\n")

    def columnize(self, list: Any, displaywidth=80):
        words = [w for w in list]
        n = len(words)
        if not n:
            self._say("<empty>\n")
            return
        rows = 1
        widths = []
        while True:
            cols = (n + rows - 1) // rows
            widths = [max([len(w) for w in words[c * rows:(c + 1) * rows]]) for c in range(cols)]
            if rows == n or sum(widths) + 2 * (cols - 1) <= displaywidth:
                break
            rows += 1
        for r in range(rows):
            line = []
            c = 0
            while c * rows + r < n:
                line.append(words[c * rows + r].ljust(widths[c]))
                c += 1
            self._say("%s\n" % "  ".join(line).rstrip() if rows == n else "%s\n" % "  ".join(line))


_HELP = 'List available commands with "help" or detailed help with "help cmd".'


def _doc(name, command: Any) -> Any:
    """The docstring of a do_ method, where the compiler keeps one."""
    doc: Any = getattr(command, "__doc__", None) if command is not None else None
    if not doc and name == "help":
        return _HELP
    return doc


def _clean(doc):
    lines = doc.expandtabs().split("\n")
    margin = -1
    for ln in lines[1:]:
        t = ln.lstrip()
        if t and (margin < 0 or len(ln) - len(t) < margin):
            margin = len(ln) - len(t)
    out = [lines[0].lstrip()] + [ln[max(margin, 0):].rstrip() for ln in lines[1:]]
    while out and not out[-1]:
        out.pop()
    while out and not out[0]:
        out.pop(0)
    return "\n".join(out)
