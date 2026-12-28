# SPDX-License-Identifier: 0BSD
# unittest: test cases, suites, the text runner and main().
# Written from the documented behaviour of Python's unittest. 0BSD.
# Not here: unittest.mock, discovery of test files, IsolatedAsyncioTestCase.
import sys
import time
import re as _re
import difflib
import pprint
import traceback

__all__ = ["TestCase", "TestSuite", "TestLoader", "TestResult", "TextTestResult",
           "TextTestRunner", "FunctionTestCase", "SkipTest", "skip", "skipIf",
           "skipUnless", "expectedFailure", "main", "TestProgram",
           "defaultTestLoader", "addModuleCleanup"]

_classes = []           # every TestCase class of the program, in order
_module_cleanups = []


class SkipTest(Exception):
    pass


class _ShouldFail(Exception):
    """Out of an @expectedFailure test: it failed."""


class _DidNotFail(Exception):
    """Out of an @expectedFailure test: it passed."""


class _SubTestFailed(Exception):
    pass


def skip(reason):
    def deco(item):
        if isinstance(item, type):
            item.__unittest_skip__ = True
            item.__unittest_skip_why__ = why
            return item

        def skipped(*args, **kwargs):
            raise SkipTest(why)
        return skipped
    if callable(reason) and not isinstance(reason, str):
        why = ""
        return deco(reason)
    why = reason
    return deco


def _same(item):
    return item


def skipIf(condition, reason):
    if condition:
        return skip(reason)
    return _same


def skipUnless(condition, reason):
    if not condition:
        return skip(reason)
    return _same


def expectedFailure(f):
    def run(*args, **kwargs):
        try:
            f(*args, **kwargs)
        except SkipTest:
            raise
        except Exception as e:
            raise _ShouldFail(str(e))
        raise _DidNotFail()
    return run


def addModuleCleanup(f, *args, **kwargs):
    _module_cleanups.append((f, args, kwargs))


def _short(v):
    return repr(v)


def _cut(s, head, tail):
    """s with its middle replaced by a count when that makes it shorter."""
    gone = len(s) - head - tail
    if gone <= 12:
        return s
    return "%s[%d chars]%s" % (s[:head], gone, s[len(s) - tail:])


def _pair(a, b):
    """Two values for a message of at most about 80 characters each: what they
    have in common goes first, where they start to differ stays in sight."""
    s = repr(a)
    t = repr(b)
    longest = max(len(s), len(t))
    if longest <= 80:
        return s, t
    n = 0
    top = min(len(s), len(t))
    while n < top and s[n] == t[n]:
        n += 1
    room = 80 - (longest - n + 5 + 12)
    if room > 5:
        head = _cut(s[:n], 5, room)
        return head + s[n:], head + t[n:]
    head = _cut(s[:n], 5, 5)
    return head + _cut(s[n:], 41, 5), head + _cut(t[n:], 41, 5)


def _exc_names(exc):
    if isinstance(exc, tuple):
        return "(" + ", ".join([e.__name__ for e in exc]) + ")"
    return exc.__name__


class _RaisesContext:
    def __init__(self, case, expected, regex, msg):
        self._case = case
        self.expected = expected
        self._regex = regex
        self._msg = msg
        self.exception = None
        self._what = ""

    def __enter__(self):
        return self

    def __exit__(self, etype, value, tb):
        if etype is None:
            text = _exc_names(self.expected) + " not raised"
            if self._what:
                text = text + " by " + self._what
            raise self._case.failureException(self._case._formatMessage(self._msg, text))
        if not isinstance(value, self.expected):
            return False
        self.exception = value
        if self._regex is not None:
            pat = _re.compile(self._regex)
            if not pat.search(str(value)):
                raise self._case.failureException(self._case._formatMessage(
                    self._msg, '"%s" does not match "%s"' % (pat.pattern, str(value))))
        return True


class _SubTest:
    def __init__(self, case, label):
        self._case = case
        self._label = label

    def __enter__(self):
        return None

    def __exit__(self, etype, value, tb):
        if etype is None:
            return False
        if not isinstance(value, Exception):
            return False
        case = self._case
        res = case._result
        if res is None:
            return False
        case._sub_failed = True
        name = str(case) + " " + self._label
        if isinstance(value, SkipTest):
            res.addSkip(case, str(value))
            return True
        text = _trace(value)
        if isinstance(value, case.failureException):
            res._sub_line(name)
            res._note_failure(name, text)
        else:
            res._sub_line(name)
            res._note_error(name, text)
        return not res.failfast


def _trace(e):
    return "".join(traceback.format_exception(type(e), e, e.__traceback__))


class TestCase:
    failureException = AssertionError
    longMessage = True
    maxDiff = 640
    __unittest_skip__ = False
    __unittest_skip_why__ = ""

    def __init_subclass__(cls, **kwargs):
        _classes.append(cls)

    def __init__(self, methodName="runTest"):
        self._testMethodName = methodName
        self._cleanups = []
        self._result = None
        self._sub_failed = False

    def setUp(self):
        pass

    def tearDown(self):
        pass

    @classmethod
    def setUpClass(cls):
        pass

    @classmethod
    def tearDownClass(cls):
        pass

    def countTestCases(self):
        return 1

    def defaultTestResult(self):
        return TestResult()

    def shortDescription(self):
        return None

    def id(self):
        return "__main__.%s.%s" % (type(self).__name__, self._testMethodName)

    def __str__(self):
        return "%s (%s)" % (self._testMethodName, self.id())

    def __repr__(self):
        return "<__main__.%s testMethod=%s>" % (type(self).__name__, self._testMethodName)

    def addCleanup(self, f, *args, **kwargs):
        self._cleanups.append((f, args, kwargs))

    def enterContext(self, cm):
        value = cm.__enter__()
        self._cleanups.append((_leave, (cm,), {}))
        return value

    def doCleanups(self):
        ok = True
        while self._cleanups:
            f, args, kwargs = self._cleanups.pop()
            if not self._step(f, args, kwargs):
                ok = False
        return ok

    def _step(self, f, args, kwargs):
        """Runs one part of a test; what went wrong goes to the result."""
        res = self._result
        try:
            f(*args, **kwargs)
            return True
        except SkipTest as e:
            res.addSkip(self, str(e))
        except _ShouldFail as e:
            res.addExpectedFailure(self, str(e))
        except _DidNotFail:
            res.addUnexpectedSuccess(self)
        except KeyboardInterrupt:
            raise
        except BaseException as e:
            if isinstance(e, self.failureException):
                res._note_failure(str(self), _trace(e))
            else:
                res._note_error(str(self), _trace(e))
        return False

    def run(self, result=None):
        if result is None:
            result = self.defaultTestResult()
        self._result = result
        self._sub_failed = False
        result.startTest(self)
        if getattr(type(self), "__unittest_skip__", False):
            result.addSkip(self, getattr(type(self), "__unittest_skip_why__", ""))
            result.stopTest(self)
            return result
        ok = self._step(self.setUp, (), {})
        if ok:
            ok = self._step(getattr(self, self._testMethodName), (), {})
            if not self._step(self.tearDown, (), {}):
                ok = False
        if not self.doCleanups():
            ok = False
        if ok and not self._sub_failed:
            result.addSuccess(self)
        result.stopTest(self)
        return result

    def __call__(self, result=None):
        return self.run(result)

    def debug(self):
        self.setUp()
        getattr(self, self._testMethodName)()
        self.tearDown()
        while self._cleanups:
            f, args, kwargs = self._cleanups.pop()
            f(*args, **kwargs)

    def subTest(self, msg=None, **params):
        parts = []
        if msg is not None:
            parts.append("[%s]" % (msg,))
        if params:
            parts.append("(" + ", ".join(["%s=%r" % (k, params[k]) for k in params]) + ")")
        if not parts:
            parts.append("(<subtest>)")
        return _SubTest(self, " ".join(parts))

    def skipTest(self, reason):
        raise SkipTest(reason)

    def fail(self, msg=None):
        raise self.failureException("None" if msg is None else msg)

    def _formatMessage(self, msg, standard):
        if msg is None:
            return standard
        if not self.longMessage:
            return str(msg)
        return "%s : %s" % (standard, msg)

    def _fail(self, msg, standard):
        raise self.failureException(self._formatMessage(msg, standard))

    def assertTrue(self, expr, msg=None):
        if not expr:
            self._fail(msg, "%s is not true" % _short(expr))

    def assertFalse(self, expr, msg=None):
        if expr:
            self._fail(msg, "%s is not false" % _short(expr))

    def assertEqual(self, first, second, msg=None):
        if first == second:
            return
        if type(first) == type(second):
            if isinstance(first, str):
                self.assertMultiLineEqual(first, second, msg)
            elif isinstance(first, list):
                self.assertSequenceEqual(first, second, msg, list)
            elif isinstance(first, tuple):
                self.assertSequenceEqual(first, second, msg, tuple)
            elif isinstance(first, dict):
                self.assertDictEqual(first, second, msg)
            elif isinstance(first, (set, frozenset)):
                self.assertSetEqual(first, second, msg)
        self._fail(msg, "%s != %s" % _pair(first, second))

    def assertNotEqual(self, first, second, msg=None):
        if not first != second:
            self._fail(msg, "%s == %s" % (_short(first), _short(second)))

    def _diff(self, text, lines):
        diff = "\n" + "\n".join(lines)
        if self.maxDiff is None or len(diff) <= self.maxDiff:
            return text + diff
        return text + ("\nDiff is %d characters long. Set self.maxDiff to None to see it." % len(diff))

    def assertMultiLineEqual(self, first, second, msg=None):
        self.assertIsInstance(first, str, "First argument is not a string")
        self.assertIsInstance(second, str, "Second argument is not a string")
        if first == second:
            return
        a = first
        b = second
        if len(a) > 65536 or len(b) > 65536:
            self._fail(msg, "%s != %s" % _pair(first, second))
        if a and b and a[-1] != "\n" and b[-1] != "\n":
            a = a + "\n"
            b = b + "\n"
        lines = difflib.ndiff(a.splitlines(True), b.splitlines(True))
        text = "%s != %s" % _pair(first, second)
        self._fail(msg, self._diff(text, ["".join(lines)]))

    def assertSequenceEqual(self, first, second, msg=None, seq_type=None):
        name = "sequence"
        if seq_type is not None:
            name = seq_type.__name__
            if not isinstance(first, seq_type):
                self._fail(msg, "First sequence is not a %s: %s" % (name, _short(first)))
            if not isinstance(second, seq_type):
                self._fail(msg, "Second sequence is not a %s: %s" % (name, _short(second)))
        if first == second:
            return
        x, y = _pair(first, second)
        text = "%ss differ: %s != %s\n" % (name.capitalize(), x, y)
        n1 = len(first)
        n2 = len(second)
        for i in range(min(n1, n2)):
            if first[i] != second[i]:
                x, y = _pair(first[i], second[i])
                text += "\nFirst differing element %d:\n%s\n%s\n" % (i, x, y)
                break
        if n1 > n2:
            text += "\nFirst %s contains %d additional elements.\nFirst extra element %d:\n%s\n" % (
                name, n1 - n2, n2, _short(first[n2]))
        elif n2 > n1:
            text += "\nSecond %s contains %d additional elements.\nFirst extra element %d:\n%s\n" % (
                name, n2 - n1, n1, _short(second[n1]))
        self._fail(msg, self._diff(text, list(difflib.ndiff(
            pprint.pformat(first).splitlines(), pprint.pformat(second).splitlines()))))

    def assertListEqual(self, a, b, msg=None):
        self.assertSequenceEqual(a, b, msg, list)

    def assertTupleEqual(self, a, b, msg=None):
        self.assertSequenceEqual(a, b, msg, tuple)

    def assertSetEqual(self, a, b, msg=None):
        lines = []
        more = a.difference(b)
        less = b.difference(a)
        if not more and not less:
            return
        if more:
            lines.append("Items in the first set but not the second:")
            for v in more:
                lines.append(repr(v))
        if less:
            lines.append("Items in the second set but not the first:")
            for v in less:
                lines.append(repr(v))
        self._fail(msg, "\n".join(lines))

    def assertDictEqual(self, a, b, msg=None):
        self.assertIsInstance(a, dict, "First argument is not a dictionary")
        self.assertIsInstance(b, dict, "Second argument is not a dictionary")
        if a != b:
            text = "%s != %s" % _pair(a, b)
            self._fail(msg, self._diff(text, list(difflib.ndiff(
                pprint.pformat(a).splitlines(), pprint.pformat(b).splitlines()))))

    def assertCountEqual(self, first, second, msg=None):
        a = list(first)
        b = list(second)
        lines = []
        seen = []
        for v in a + b:
            if v in seen:
                continue
            seen.append(v)
            n1 = a.count(v)
            n2 = b.count(v)
            if n1 != n2:
                lines.append("First has %d, Second has %d:  %r" % (n1, n2, v))
        if lines:
            self._fail(msg, "Element counts were not equal:\n" + "\n".join(lines))

    def assertIs(self, a, b, msg=None):
        if a is not b:
            self._fail(msg, "%s is not %s" % (_short(a), _short(b)))

    def assertIsNot(self, a, b, msg=None):
        if a is b:
            self._fail(msg, "unexpectedly identical: %s" % _short(a))

    def assertIsNone(self, v, msg=None):
        if v is not None:
            self._fail(msg, "%s is not None" % _short(v))

    def assertIsNotNone(self, v, msg=None):
        if v is None:
            self._fail(msg, "unexpectedly None")

    def assertIn(self, member, container, msg=None):
        if member not in container:
            self._fail(msg, "%s not found in %s" % (_short(member), _short(container)))

    def assertNotIn(self, member, container, msg=None):
        if member in container:
            self._fail(msg, "%s unexpectedly found in %s" % (_short(member), _short(container)))

    def assertIsInstance(self, v, cls, msg=None):
        if not isinstance(v, cls):
            self._fail(msg, "%s is not an instance of %r" % (_short(v), cls))

    def assertNotIsInstance(self, v, cls, msg=None):
        if isinstance(v, cls):
            self._fail(msg, "%s is an instance of %r" % (_short(v), cls))

    def assertLess(self, a, b, msg=None):
        if not a < b:
            self._fail(msg, "%s not less than %s" % (_short(a), _short(b)))

    def assertLessEqual(self, a, b, msg=None):
        if not a <= b:
            self._fail(msg, "%s not less than or equal to %s" % (_short(a), _short(b)))

    def assertGreater(self, a, b, msg=None):
        if not a > b:
            self._fail(msg, "%s not greater than %s" % (_short(a), _short(b)))

    def assertGreaterEqual(self, a, b, msg=None):
        if not a >= b:
            self._fail(msg, "%s not greater than or equal to %s" % (_short(a), _short(b)))

    def assertAlmostEqual(self, first, second, places=None, msg=None, delta=None):
        if first == second:
            return
        if delta is not None and places is not None:
            raise TypeError("specify delta or places not both")
        diff = abs(first - second)
        if delta is not None:
            if diff <= delta:
                return
            self._fail(msg, "%s != %s within %s delta (%s difference)" % (
                _short(first), _short(second), _short(delta), _short(diff)))
        if places is None:
            places = 7
        if round(diff, places) == 0:
            return
        self._fail(msg, "%s != %s within %r places (%s difference)" % (
            _short(first), _short(second), places, _short(diff)))

    def assertNotAlmostEqual(self, first, second, places=None, msg=None, delta=None):
        if delta is not None and places is not None:
            raise TypeError("specify delta or places not both")
        diff = abs(first - second)
        if delta is not None:
            if not (first == second) and diff > delta:
                return
            self._fail(msg, "%s == %s within %s delta (%s difference)" % (
                _short(first), _short(second), _short(delta), _short(diff)))
        if places is None:
            places = 7
        if not (first == second) and round(diff, places) != 0:
            return
        self._fail(msg, "%s == %s within %r places" % (_short(first), _short(second), places))

    def assertRegex(self, text, expected, msg=None):
        pat = _re.compile(expected)
        if not pat.search(text):
            self._fail(msg, "Regex didn't match: %r not found in %r" % (pat.pattern, text))

    def assertNotRegex(self, text, unexpected, msg=None):
        pat = _re.compile(unexpected)
        m = pat.search(text)
        if m:
            self._fail(msg, "Regex matched: %r matches %r in %r" % (
                text[m.start():m.end()], pat.pattern, text))

    def assertStartsWith(self, s, prefix, msg=None):
        if not s.startswith(prefix):
            self._fail(msg, "%s doesn't start with %s" % (_short(s), _short(prefix)))

    def assertEndsWith(self, s, suffix, msg=None):
        if not s.endswith(suffix):
            self._fail(msg, "%s doesn't end with %s" % (_short(s), _short(suffix)))

    def assertHasAttr(self, obj, name, msg=None):
        if not hasattr(obj, name):
            self._fail(msg, "%r object has no attribute %r" % (type(obj).__name__, name))

    def assertRaises(self, expected_exception, *args, **kwargs):
        msg = None
        if not args:
            msg = kwargs.pop("msg", None)
        ctx = _RaisesContext(self, expected_exception, None, msg)
        if not args:
            return ctx
        f = args[0]
        ctx._what = _name_of(f)
        with ctx:
            f(*args[1:], **kwargs)
        return None

    def assertRaisesRegex(self, expected_exception, expected_regex, *args, **kwargs):
        msg = None
        if not args:
            msg = kwargs.pop("msg", None)
        ctx = _RaisesContext(self, expected_exception, expected_regex, msg)
        if not args:
            return ctx
        f = args[0]
        ctx._what = _name_of(f)
        with ctx:
            f(*args[1:], **kwargs)
        return None


def _name_of(f):
    if isinstance(f, type):
        return f.__name__
    return getattr(f, "__name__", "") or str(f)


def _leave(cm):
    cm.__exit__(None, None, None)


class FunctionTestCase(TestCase):
    def __init__(self, testFunc, setUp=None, tearDown=None, description=None):
        super().__init__("runTest")
        self._func = testFunc
        self._up = setUp
        self._down = tearDown

    def setUp(self):
        if self._up is not None:
            self._up()

    def tearDown(self):
        if self._down is not None:
            self._down()

    def runTest(self):
        self._func()


_classes.clear()


class TestResult:
    def __init__(self, stream=None, descriptions=None, verbosity=None):
        self.failfast = False
        self.shouldStop = False
        self.testsRun = 0
        self.errors = []
        self.failures = []
        self.skipped = []
        self.expectedFailures = []
        self.unexpectedSuccesses = []

    def startTestRun(self):
        pass

    def stopTestRun(self):
        pass

    def startTest(self, test):
        self.testsRun += 1

    def stopTest(self, test):
        pass

    def stop(self):
        self.shouldStop = True

    def _mark(self, letter, word):
        pass

    def _sub_line(self, name):
        pass

    def _bad(self):
        if self.failfast:
            self.stop()

    def _note_failure(self, name, text):
        self.failures.append((name, text))
        self._mark("F", "FAIL")
        self._bad()

    def _note_error(self, name, text):
        self.errors.append((name, text))
        self._mark("E", "ERROR")
        self._bad()

    def addSuccess(self, test):
        self._mark(".", "ok")

    def addSkip(self, test, reason):
        self.skipped.append((test, reason))
        self._mark("s", "skipped %r" % (reason,))

    def addExpectedFailure(self, test, err):
        self.expectedFailures.append((test, err))
        self._mark("x", "expected failure")

    def addUnexpectedSuccess(self, test):
        self.unexpectedSuccesses.append(test)
        self._mark("u", "unexpected success")
        self._bad()

    def wasSuccessful(self):
        return not self.failures and not self.errors and not self.unexpectedSuccesses

    def __repr__(self):
        where = "runner" if isinstance(self, TextTestResult) else "result"
        return "<unittest.%s.%s run=%i errors=%i failures=%i>" % (
            where, type(self).__name__, self.testsRun, len(self.errors), len(self.failures))


class TextTestResult(TestResult):
    separator1 = "=" * 70
    separator2 = "-" * 70

    def __init__(self, stream, descriptions=True, verbosity=1):
        super().__init__(stream, descriptions, verbosity)
        self.stream = stream
        self.showAll = verbosity > 1
        self.dots = verbosity == 1

    def startTest(self, test):
        self.testsRun += 1
        if self.showAll:
            self.stream.write(str(test) + " ... ")
            self.stream.flush()

    def _mark(self, letter, word):
        if self.showAll:
            self.stream.write(word + "\n")
        elif self.dots:
            self.stream.write(letter)
        self.stream.flush()

    def _sub_line(self, name):
        if self.showAll:
            self.stream.write("\n  " + name + " ... ")

    def printErrors(self):
        if self.dots or self.showAll:
            self.stream.write("\n")
        self._list("ERROR", self.errors)
        self._list("FAIL", self.failures)
        if self.unexpectedSuccesses:
            self.stream.write(self.separator1 + "\n")
            for t in self.unexpectedSuccesses:
                self.stream.write("UNEXPECTED SUCCESS: %s\n" % (t,))

    def _list(self, kind, items):
        for name, text in items:
            self.stream.write(self.separator1 + "\n")
            self.stream.write("%s: %s\n" % (kind, name))
            self.stream.write(self.separator2 + "\n")
            self.stream.write("%s\n" % text)


class TestSuite:
    def __init__(self, tests=()):
        self._tests = []
        self.addTests(tests)

    def addTest(self, test):
        self._tests.append(test)

    def addTests(self, tests):
        for t in tests:
            self.addTest(t)

    def countTestCases(self):
        n = 0
        for t in self._tests:
            n += t.countTestCases()
        return n

    def __iter__(self):
        return iter(self._tests)

    def _flat(self, out):
        for t in self._tests:
            if isinstance(t, TestSuite):
                t._flat(out)
            else:
                out.append(t)

    def run(self, result):
        tests = []
        self._flat(tests)
        current = None
        good = True
        for t in tests:
            if result.shouldStop:
                break
            cls = type(t)
            if current is not cls:
                if current is not None and good:
                    _class_step(result, current, "tearDownClass")
                current = cls
                good = True
                if not getattr(cls, "__unittest_skip__", False):
                    good = _class_step(result, cls, "setUpClass")
            if good:
                t.run(result)
        if current is not None and good:
            _class_step(result, current, "tearDownClass")
        return result

    def __call__(self, result):
        return self.run(result)


def _class_step(result, cls, name):
    try:
        getattr(cls, name)()
        return True
    except SkipTest as e:
        result.addSkip("%s (__main__.%s)" % (name, cls.__name__), str(e))
    except Exception as e:
        result._note_error("%s (__main__.%s)" % (name, cls.__name__), _trace(e))
    return False


class TestLoader:
    testMethodPrefix = "test"

    def getTestCaseNames(self, cls):
        return [n for n in dir(cls) if n.startswith(self.testMethodPrefix)]

    def loadTestsFromTestCase(self, cls):
        names = self.getTestCaseNames(cls)
        if not names and "runTest" in dir(cls):
            names = ["runTest"]
        return TestSuite([cls(n) for n in names])

    def loadTestsFromModule(self, module=None, pattern=None):
        # a compiled program has one namespace of test classes
        order = sorted(_classes, key=lambda c: c.__name__)
        return TestSuite([self.loadTestsFromTestCase(c) for c in order])

    def loadTestsFromName(self, name, module=None):
        parts = name.split(".")
        if parts[0] == "__main__":
            parts = parts[1:]
        for c in _classes:
            if c.__name__ == parts[0]:
                if len(parts) == 1:
                    return self.loadTestsFromTestCase(c)
                if parts[1] in dir(c):
                    return TestSuite([c(parts[1])])
                raise AttributeError("type object %r has no attribute %r" % (parts[0], parts[1]))
        raise AttributeError("module '__main__' has no attribute %r" % (parts[0],))

    def loadTestsFromNames(self, names, module=None):
        return TestSuite([self.loadTestsFromName(n, module) for n in names])


defaultTestLoader = TestLoader()


class TextTestRunner:
    def __init__(self, stream=None, descriptions=True, verbosity=1, failfast=False,
                 buffer=False, resultclass=None, warnings=None, tb_locals=False,
                 durations=None):
        if stream is None:
            stream = sys.stderr
        self.stream = stream
        self.verbosity = verbosity
        self.failfast = failfast

    def run(self, test):
        result = TextTestResult(self.stream, True, self.verbosity)
        result.failfast = self.failfast
        t0 = time.perf_counter()
        result.startTestRun()
        test.run(result)
        while _module_cleanups:
            f, args, kwargs = _module_cleanups.pop()
            f(*args, **kwargs)
        result.stopTestRun()
        spent = time.perf_counter() - t0
        result.printErrors()
        w = self.stream
        w.write(result.separator2 + "\n")
        n = result.testsRun
        w.write("Ran %d test%s in %.3fs\n\n" % (n, "" if n == 1 else "s", spent))
        notes = []
        if not result.wasSuccessful():
            if result.failures:
                notes.append("failures=%d" % len(result.failures))
            if result.errors:
                notes.append("errors=%d" % len(result.errors))
            word = "FAILED"
        elif n == 0 and not result.skipped:
            word = "NO TESTS RAN"
        else:
            word = "OK"
        if result.skipped:
            notes.append("skipped=%d" % len(result.skipped))
        if result.expectedFailures:
            notes.append("expected failures=%d" % len(result.expectedFailures))
        if result.unexpectedSuccesses:
            notes.append("unexpected successes=%d" % len(result.unexpectedSuccesses))
        if notes:
            word = "%s (%s)" % (word, ", ".join(notes))
        w.write(word + "\n")
        w.flush()
        return result


class TestProgram:
    def __init__(self, module="__main__", defaultTest=None, argv=None, testRunner=None,
                 testLoader=None, exit=True, verbosity=1, failfast=None, catchbreak=None,
                 buffer=None, warnings=None):
        args = list(sys.argv if argv is None else argv)[1:]
        names = []
        patterns = []
        fast = bool(failfast)
        i = 0
        while i < len(args):
            a = args[i]
            if a in ("-v", "--verbose"):
                verbosity = 2
            elif a in ("-q", "--quiet"):
                verbosity = 0
            elif a in ("-f", "--failfast"):
                fast = True
            elif a in ("-b", "--buffer", "-c", "--catch", "--locals"):
                pass
            elif a == "-k" and i + 1 < len(args):
                i += 1
                patterns.append(args[i])
            elif a.startswith("-"):
                sys.stderr.write("usage: [-h] [-v] [-q] [-f] [-k PATTERN] [tests ...]\n")
                sys.exit(0 if a in ("-h", "--help") else 2)
            else:
                names.append(a)
            i += 1
        if not names and defaultTest is not None:
            names = [defaultTest] if isinstance(defaultTest, str) else list(defaultTest)
        if names:
            suite = defaultTestLoader.loadTestsFromNames(names)
        else:
            suite = defaultTestLoader.loadTestsFromModule()
        if patterns:
            flat = []
            suite._flat(flat)
            suite = TestSuite([t for t in flat if _matches(t.id(), patterns)])
        runner = testRunner
        if runner is None:
            runner = TextTestRunner(verbosity=verbosity, failfast=fast)
        self.result = runner.run(suite)
        if exit:
            if self.result.testsRun == 0 and not self.result.skipped:
                sys.exit(5)
            sys.exit(0 if self.result.wasSuccessful() else 1)


def _matches(name, patterns):
    for p in patterns:
        if "*" in p:
            import fnmatch
            if fnmatch.fnmatchcase(name, p):
                return True
        elif p in name:
            return True
    return False


main = TestProgram
