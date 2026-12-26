# SPDX-License-Identifier: 0BSD
# Python's `doctest`: runs the examples in docstrings through exec.
# compiler/pysub.inc's PySubDoctest hands testmod the docstrings of the file it
# stands in, and the names the examples use.
import io
import re
import sys
import traceback
from collections import namedtuple
from types import SimpleNamespace
from typing import Any

DONT_ACCEPT_TRUE_FOR_1 = 1
DONT_ACCEPT_BLANKLINE = 2
NORMALIZE_WHITESPACE = 4
ELLIPSIS = 8
SKIP = 16
IGNORE_EXCEPTION_DETAIL = 32
COMPARISON_FLAGS = 63
REPORT_UDIFF = 64
REPORT_CDIFF = 128
REPORT_NDIFF = 256
REPORT_ONLY_FIRST_FAILURE = 512
FAIL_FAST = 1024
REPORTING_FLAGS = 1984

OPTIONFLAGS_BY_NAME: dict = {
    "DONT_ACCEPT_TRUE_FOR_1": 1, "DONT_ACCEPT_BLANKLINE": 2, "NORMALIZE_WHITESPACE": 4, "ELLIPSIS": 8, "SKIP": 16,
    "IGNORE_EXCEPTION_DETAIL": 32, "REPORT_UDIFF": 64, "REPORT_CDIFF": 128, "REPORT_NDIFF": 256,
    "REPORT_ONLY_FIRST_FAILURE": 512, "FAIL_FAST": 1024}

BLANKLINE_MARKER = "<BLANKLINE>"
ELLIPSIS_MARKER = "..."
_DIVIDER = "*" * 70
master: Any = None


def register_optionflag(name: str) -> int:
    if name not in OPTIONFLAGS_BY_NAME:
        OPTIONFLAGS_BY_NAME[name] = 1 << len(OPTIONFLAGS_BY_NAME)
    return OPTIONFLAGS_BY_NAME[name]


class TestResults(namedtuple("TestResults", "failed attempted")):
    skipped = 0

    def __repr__(self) -> str:
        more = ", skipped=%d" % self.skipped if self.skipped else ""
        return "TestResults(failed=%d, attempted=%d%s)" % (self.failed, self.attempted, more)


def _results(failed: int, attempted: int, skipped: int) -> Any:
    r = TestResults(failed, attempted)
    r.skipped = skipped
    return r


class Example:
    def __init__(self, source: str, want: str, exc_msg: Any = None, lineno: int = 0, indent: int = 0,
                 options: Any = None):
        self.source: str = source if source.endswith("\n") else source + "\n"
        self.want: str = want if not want or want.endswith("\n") else want + "\n"
        if exc_msg is not None and not exc_msg.endswith("\n"):
            exc_msg = exc_msg + "\n"
        self.exc_msg: Any = exc_msg
        self.lineno: int = lineno
        self.indent: int = indent
        self.options: dict = {} if options is None else options


class DocTest:
    def __init__(self, examples: Any, globs: Any, name: str, filename: Any, lineno: Any, docstring: Any):
        self.examples: list = examples
        self.docstring: Any = docstring
        self.globs: dict = dict(globs)
        self.globs["_pxx_doctest"] = True      # an example's `from this_file import f` is fulfilled
        self.name: str = name
        self.filename: Any = filename
        self.lineno: Any = lineno

    def __repr__(self) -> str:
        n = len(self.examples)
        text = "no examples" if n == 0 else "1 example" if n == 1 else "%d examples" % n
        return "<DocTest %s from %s:%s (%s)>" % (self.name, self.filename, self.lineno, text)

    def __lt__(self, other: Any) -> bool:
        return self.name < other.name


class DocTestFailure(Exception):
    def __init__(self, test: Any, example: Any, got: str):
        self.test: Any = test
        self.example: Any = example
        self.got: str = got

    def __str__(self) -> str:
        return str(self.test)


class UnexpectedException(Exception):
    def __init__(self, test: Any, example: Any, exc_info: Any):
        self.test: Any = test
        self.example: Any = example
        self.exc_info: Any = exc_info

    def __str__(self) -> str:
        return str(self.test)


def _indent(s: str, by: int = 4) -> str:
    pad = " " * by
    return "\n".join([pad + x if x else x for x in s.split("\n")])


class DocTestParser:
    def parse(self, string: str, name: str = "<string>") -> list:
        """The text between the examples and the examples, in turn."""
        out: list = []
        lines = string.expandtabs().split("\n")
        shared = min([len(x) - len(x.lstrip(" ")) for x in lines if x.strip()], default=0)
        if shared:
            lines = [x[shared:] for x in lines]
        text: list = []
        i = 0
        n = len(lines)
        while i < n:
            line = lines[i]
            bare = line.lstrip(" ")
            if not (bare == ">>>" or bare.startswith(">>>")):
                text.append(line)
                i += 1
                continue
            indent = len(line) - len(bare)
            pad = " " * indent
            start = i
            src: list = []
            while i < n and (i == start or lines[i][indent:indent + 3] == "..." and lines[i][:indent] == pad):
                row = lines[i][indent:]
                if len(row) > 3 and row[3] != " ":
                    raise ValueError("line %d of the docstring for %s lacks blank after %s: %r" % (i + 1, name, row[:3],
                                                                                                 lines[i]))
                src.append(row[4:])
                i += 1
            want: list = []
            while i < n and lines[i].strip() and not lines[i].lstrip(" ").startswith(">>>"):
                if lines[i][:indent] != pad:
                    raise ValueError("line %d of the docstring for %s has inconsistent leading whitespace: %r" % (
                        i + 1, name, lines[i]))
                want.append(lines[i][indent:])
                i += 1
            source = "\n".join(src)
            wanted = "\n".join(want)
            options = self._find_options(source, name, start + 1)
            out.append("\n".join(text) + ("\n" if text else ""))
            text = []
            if not self._is_comment(source):
                out.append(Example(source, wanted, self._exception(want), start, indent, options))
        out.append("\n".join(text))
        return out

    def get_examples(self, string: str, name: str = "<string>") -> list:
        return [x for x in self.parse(string, name) if isinstance(x, Example)]

    def get_doctest(self, string: str, globs: Any, name: str, filename: Any, lineno: Any) -> Any:
        return DocTest(self.get_examples(string, name), globs, name, filename, lineno, string)

    def _is_comment(self, source: str) -> bool:
        for line in source.split("\n"):
            s = line.strip()
            if s and not s.startswith("#"):
                return False
        return True

    def _exception(self, want: list) -> Any:
        """What an expected traceback says at its end."""
        if not want or want[0].rstrip() not in ("Traceback (most recent call last):", "Traceback (innermost last):"):
            return None
        for i in range(1, len(want)):
            line: str = want[i]
            if line and line[0] != " " and (line[0].isalnum() or line[0] == "_"):
                return "\n".join(want[i:])
        return None

    def _find_options(self, source: str, name: str, lineno: int) -> dict:
        options: dict = {}
        for line in source.split("\n"):
            m = re.search("#\\s*doctest:\\s*([^\\n'\"]*)$", line)
            if m is None:
                continue
            for word in m.group(1).replace(",", " ").split():
                if word[0] not in "+-" or word[1:] not in OPTIONFLAGS_BY_NAME:
                    raise ValueError("line %d of the doctest for %s has an invalid option: %r" % (lineno, name, word))
                options[OPTIONFLAGS_BY_NAME[word[1:]]] = word[0] == "+"
        if options and self._is_comment(source):
            raise ValueError("line %d of the doctest for %s has an option directive on a line with no example: %r" % (
                lineno, name, source))
        return options


def _ellipsis_match(want: str, got: str) -> bool:
    if ELLIPSIS_MARKER not in want:
        return want == got
    parts = want.split(ELLIPSIS_MARKER)
    start = 0
    end = len(got)
    first: str = parts[0]
    last: str = parts[-1]
    if first:
        if not got.startswith(first):
            return False
        start = len(first)
    if last:
        if not got.endswith(last):
            return False
        end -= len(last)
    if start > end:
        return False
    for part in parts[1:-1]:
        at = got.find(part, start, end)
        if at < 0:
            return False
        start = at + len(part)
    return True


class OutputChecker:
    def check_output(self, want: str, got: str, optionflags: int) -> bool:
        if got == want:
            return True
        if not optionflags & DONT_ACCEPT_TRUE_FOR_1:
            if (got == "True\n" and want == "1\n") or (got == "False\n" and want == "0\n"):
                return True
        if not optionflags & DONT_ACCEPT_BLANKLINE:
            want = "\n".join(["" if x.rstrip() == BLANKLINE_MARKER else x for x in want.split("\n")])
            got = "\n".join(["" if x.isspace() else x for x in got.split("\n")])
            if got == want:
                return True
        if optionflags & NORMALIZE_WHITESPACE:
            got = " ".join(got.split())
            want = " ".join(want.split())
            if got == want:
                return True
        if optionflags & ELLIPSIS:
            return _ellipsis_match(want, got)
        return False

    def output_difference(self, example: Any, got: str, optionflags: int) -> str:
        want: str = example.want
        if not optionflags & DONT_ACCEPT_BLANKLINE:
            got = "\n".join([BLANKLINE_MARKER if x == "" or x.isspace() else x for x in got.split("\n")[:-1]] +
                            [got.split("\n")[-1]])
        if optionflags & (REPORT_UDIFF | REPORT_CDIFF | REPORT_NDIFF) and (
                optionflags & REPORT_NDIFF or want.count("\n") > 2 and got.count("\n") > 2):
            return _diff(want, got, optionflags)
        if want and got:
            return "Expected:\n%sGot:\n%s" % (_indent(want), _indent(got))
        if want:
            return "Expected:\n%sGot nothing\n" % _indent(want)
        if got:
            return "Expected nothing\nGot:\n%s" % _indent(got)
        return "Expected nothing\nGot nothing\n"


def _diff(want: str, got: str, flags: int) -> str:
    import difflib
    a = want.splitlines(True)
    b = got.splitlines(True)
    if flags & REPORT_UDIFF:
        rows = list(difflib.unified_diff(a, b, n=2))[2:]
        kind = "unified diff with -expected +actual"
    elif flags & REPORT_CDIFF:
        rows = list(difflib.context_diff(a, b, n=2))[2:]
        kind = "context diff with expected followed by actual"
    else:
        rows = list(difflib.ndiff(a, b))
        kind = "ndiff with -expected +actual"
    return "Differences (%s):\n" % kind + _indent("".join(rows))


def _exc_name(text: str) -> str:
    """The exception's name alone, without module and message."""
    text = text.split("\n")[0].split(":")[0]
    return text.split(".")[-1].rstrip()


class DocTestRunner:
    DIVIDER = _DIVIDER

    def __init__(self, checker: Any = None, verbose: Any = None, optionflags: int = 0):
        self._checker: Any = OutputChecker() if checker is None else checker
        self._verbose: bool = "-v" in sys.argv if verbose is None else bool(verbose)
        self.optionflags: int = optionflags
        self.original_optionflags: int = optionflags
        self.tries: int = 0
        self.failures: int = 0
        self.skips: int = 0
        self._stats: dict = {}                 # name -> (failures, tries, skips)
        self.test: Any = None

    # ---- what is said about each example

    def report_start(self, out: Any, test: Any, example: Any) -> None:
        if self._verbose:
            if example.want:
                out("Trying:\n" + _indent(example.source) + "Expecting:\n" + _indent(example.want))
            else:
                out("Trying:\n" + _indent(example.source) + "Expecting nothing\n")

    def report_success(self, out: Any, test: Any, example: Any, got: str) -> None:
        if self._verbose:
            out("ok\n")

    def report_failure(self, out: Any, test: Any, example: Any, got: str) -> None:
        checker: Any = self._checker
        out(self._failure_header(test, example) + checker.output_difference(example, got, self.optionflags))

    def report_unexpected_exception(self, out: Any, test: Any, example: Any, exc_info: Any) -> None:
        out(self._failure_header(test, example) + "Exception raised:\n" + _indent(self._traceback(test, example,
                                                                                                 exc_info[1])))

    def _traceback(self, test: Any, example: Any, exc: Any) -> str:
        source: str = example.source.rstrip("\n")
        shown = "".join(["    " + x + "\n" for x in source.split("\n")[:1]])
        return "Traceback (most recent call last):\n  File \"<doctest %s[%d]>\", line 1, in <module>\n%s%s" % (
            test.name, test.examples.index(example), shown, "".join(traceback.format_exception_only(type(exc), exc)))

    def _failure_header(self, test: Any, example: Any) -> str:
        head = self.DIVIDER + "\n"
        if test.filename:
            where = "line %d" % (test.lineno + example.lineno + 1) if test.lineno is not None else "line ?"
            head += 'File "%s", %s, in %s\n' % (test.filename, where, test.name)
        else:
            head += "Line %d, in %s\n" % (example.lineno + 1, test.name)
        return head + "Failed example:\n" + _indent(example.source)

    # ---- running

    def run(self, test: Any, compileflags: Any = None, out: Any = None, clear_globs: bool = True) -> Any:
        self.test = test
        real = sys.stdout
        if out is None:
            out = real.write
        caught = io.StringIO()
        sys.stdout = caught
        try:
            return self._run(test, out, caught)
        finally:
            sys.stdout = real
            if clear_globs:
                test.globs.clear()

    def _run(self, test: Any, out: Any, caught: Any) -> Any:
        failures = 0
        tries = 0
        skips = 0
        original = self.original_optionflags
        checker: Any = self._checker
        globs: dict = test.globs
        for number, example in enumerate(test.examples):
            quiet = bool(self.optionflags & REPORT_ONLY_FIRST_FAILURE) and failures > 0
            flags = original
            for flag, on in example.options.items():
                flags = flags | flag if on else flags & ~flag
            self.optionflags = flags
            tries += 1
            if flags & SKIP:
                skips += 1
                continue
            if not quiet:
                self.report_start(out, test, example)
            exc: Any = None
            try:
                exec(compile(example.source, "<doctest %s[%d]>" % (test.name, number), "single"), globs)
            except BaseException as e:
                if isinstance(e, KeyboardInterrupt):
                    raise
                exc = e
            got: str = caught.getvalue()
            if got and not got.endswith("\n"):
                got += "\n"
            caught.seek(0)
            caught.truncate()
            good = False
            unexpected = False
            if exc is None:
                good = checker.check_output(example.want, got, flags)
            else:
                said = "".join(traceback.format_exception_only(type(exc), exc))
                got += self._traceback(test, example, exc)
                if example.exc_msg is None:
                    unexpected = True
                elif checker.check_output(example.exc_msg, said, flags):
                    good = True
                elif flags & IGNORE_EXCEPTION_DETAIL:
                    good = checker.check_output(_exc_name(example.exc_msg), _exc_name(said), flags)
            if good:
                if not quiet:
                    self.report_success(out, test, example, got)
            else:
                if not quiet:
                    if unexpected:
                        self.report_unexpected_exception(out, test, example, (type(exc), exc, None))
                    else:
                        self.report_failure(out, test, example, got)
                failures += 1
                if self.optionflags & FAIL_FAST:
                    break
        self.optionflags = original
        old = self._stats.get(test.name, (0, 0, 0))
        self._stats[test.name] = (old[0] + failures, old[1] + tries, old[2] + skips)
        self.failures += failures
        self.tries += tries
        self.skips += skips
        return _results(failures, tries, skips)

    def summarize(self, verbose: Any = None) -> Any:
        if verbose is None:
            verbose = self._verbose
        none: list = []
        passed: list = []
        failed: list = []
        for name in sorted(self._stats):
            f, t, s = self._stats[name]
            if t == 0:
                none.append(name)
            elif f == 0:
                passed.append((name, t))
            else:
                failed.append((name, f, t))
        if verbose:
            if none:
                print("%s had no tests:" % _items(len(none)))
                for name in none:
                    print("    " + name)
            if passed:
                print("%s passed all tests:" % _items(len(passed)))
                for name, t in passed:
                    print(" %3d test%s in %s" % (t, "" if t == 1 else "s", name))
        if failed:
            print(self.DIVIDER)
            print("%s had failures:" % _items(len(failed)))
            for name, f, t in failed:
                print(" %3d of %3d in %s" % (f, t, name))
        if verbose:
            print("%d test%s in %s." % (self.tries, "" if self.tries == 1 else "s", _items(len(self._stats))))
            print("%d passed" % (self.tries - self.failures) + (
                " and %d failed." % self.failures if self.failures else "."))
        skipped = " and %d skipped test%s" % (self.skips, "" if self.skips == 1 else "s") if self.skips else ""
        if self.failures:
            print("***Test Failed*** %d failure%s%s." % (self.failures, "" if self.failures == 1 else "s", skipped))
        elif verbose:
            print("Test passed%s." % skipped)
        return _results(self.failures, self.tries, self.skips)


def _items(n: int) -> str:
    return "1 item" if n == 1 else "%d items" % n


class DebugRunner(DocTestRunner):
    """Raises at the first failure."""

    def report_failure(self, out: Any, test: Any, example: Any, got: str) -> None:
        raise DocTestFailure(test, example, got)

    def report_unexpected_exception(self, out: Any, test: Any, example: Any, exc_info: Any) -> None:
        raise UnexpectedException(test, example, exc_info)


def _pxx_mod(names: dict) -> Any:
    """A module as the examples see it: the names of it that they use."""
    m = SimpleNamespace()
    for k, v in names.items():
        m.__dict__[k] = v
    return m


def testmod(m: Any = None, name: Any = None, globs: Any = None, verbose: Any = None, report: Any = True,
            optionflags: int = 0, extraglobs: Any = None, raise_on_error: Any = False, exclude_empty: Any = False,
            _pxx_docs: Any = None, _pxx_names: Any = None, _pxx_file: Any = None) -> Any:
    global master
    if _pxx_docs is None or m is not None:
        raise NotImplementedError("doctest.testmod() tests the file that it is called in, and no other module")
    if name is None:
        name = "__main__"
    names: dict = dict(_pxx_names if globs is None else globs)
    if extraglobs is not None:
        names.update(extraglobs)
    if "__name__" not in names:
        names["__name__"] = "__main__"
    runner: Any = DebugRunner(verbose=verbose, optionflags=optionflags) if raise_on_error else DocTestRunner(
        verbose=verbose, optionflags=optionflags)
    parser = DocTestParser()
    tests: list = []
    for part, doc, line in _pxx_docs:
        full = name + part
        if doc is None:
            if not exclude_empty:
                tests.append(DocTest([], names, full, _pxx_file, line, ""))
            continue
        test: Any = parser.get_doctest(doc, names, full, _pxx_file, line)
        if test.examples or not exclude_empty:
            tests.append(test)
    tests.sort(key=lambda t: t.name)
    for test in tests:
        runner.run(test)
    if report:
        runner.summarize()
    master = runner
    return _results(runner.failures, runner.tries, runner.skips)


def testfile(filename: str, module_relative: Any = True, name: Any = None, package: Any = None, globs: Any = None,
             verbose: Any = None, report: Any = True, optionflags: int = 0, extraglobs: Any = None,
             raise_on_error: Any = False, parser: Any = None, encoding: Any = None) -> Any:
    global master
    import os
    path = filename
    if module_relative and not os.path.isabs(path) and sys.argv:
        path = os.path.join(os.path.dirname(sys.argv[0]), path)
    with open(path, encoding="utf-8" if encoding is None else encoding) as f:
        text = f.read()
    names: dict = {} if globs is None else dict(globs)
    if extraglobs is not None:
        names.update(extraglobs)
    if "__name__" not in names:
        names["__name__"] = "__main__"
    runner: Any = DebugRunner(verbose=verbose, optionflags=optionflags) if raise_on_error else DocTestRunner(
        verbose=verbose, optionflags=optionflags)
    if parser is None:
        parser = DocTestParser()
    runner.run(parser.get_doctest(text, names, os.path.basename(filename) if name is None else name, path, 0))
    if report:
        runner.summarize()
    master = runner
    return _results(runner.failures, runner.tries, runner.skips)


def run_docstring_examples(f: Any, globs: Any = None, verbose: Any = False, name: str = "NoName",
                           compileflags: Any = None, optionflags: int = 0, _pxx_docs: Any = None,
                           _pxx_names: Any = None, _pxx_file: Any = None) -> None:
    doc: Any = f if isinstance(f, str) else f.__doc__
    if doc is None:
        return
    line: Any = 0
    if isinstance(f, str):
        _pxx_file = None
    elif _pxx_docs is not None:
        line = None
        for part, text, at in _pxx_docs:
            if text == doc:
                line = at
    names: dict = dict(_pxx_names if globs is None else globs)
    test: Any = DocTestParser().get_doctest(doc, names, name, _pxx_file, line)
    if verbose:
        print("Finding tests in " + name)
    if test.examples:
        DocTestRunner(verbose=verbose, optionflags=optionflags).run(test)


def script_from_examples(s: str) -> str:
    out: list = []
    for piece in DocTestParser().parse(s):
        if isinstance(piece, Example):
            out.append(piece.source[:-1])
            if piece.want:
                out.append("# Expected:")
                out += ["## " + x for x in piece.want.split("\n")[:-1]]
        else:
            out += [("# " + x).rstrip() if x.strip() else "#" for x in piece.split("\n")[:-1]]
    while out and out[-1] == "#":
        out.pop()
    while out and out[0] == "#":
        out.pop(0)
    return "\n".join(out) + "\n"
