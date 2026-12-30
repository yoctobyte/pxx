# SPDX-License-Identifier: 0BSD
"""mimic_warnings -- the `warnings` module surface the NilPy corpora use.

Reached as `import warnings`, which the NilPy import resolver maps here and
announces (`note: warnings -> mimic_warnings (shim, subset)`). Not named
`warnings.py`: no file in this tree carries an upstream name, so the tree says
what a thing is and `--no-shims` can refuse the whole category by the `mimic_`
mapping rather than by a list of names.

THE CATEGORIES ARE NOT HERE, AND CANNOT BE. `Warning`, `UserWarning`,
`DeprecationWarning` and the rest are BUILTINS in CPython, not members of this
module -- calling code names them bare, and overwhelmingly SUBCLASSES them
(`class DataLossWarning(UserWarning)`). They live in compiler/builtin/pylib.pas
(bug-n-the-builtin-warning-exception-hierarchy-is-missing). This module only
provides the reporting surface.

Filters, `catch_warnings(record=True)`, "error" and "once" work as in CPython.
What differs: there is no frame to ask for a file and a line, so a report is
`<Category>: <message>`, a filter on a module or a line does not match by it,
and a warning repeated is reported once per text rather than once per place.
CPython's own default filters (DeprecationWarning only from __main__) need the
calling module too, so every category reports.
"""

import re
import sys

_ACTIONS = ("error", "ignore", "always", "all", "default", "module", "once")

# (action, message regex or None, category, module, lineno)
filters = [("ignore", None, PendingDeprecationWarning, None, 0),
           ("ignore", None, ImportWarning, None, 0),
           ("ignore", None, ResourceWarning, None, 0)]
defaultaction = "default"
onceregistry = {}
_seen = {}          # what "default", "module" and "once" have reported
_state = [None]     # the list a recording catch_warnings collects in


class WarningMessage:
    """What `catch_warnings(record=True)` hands out."""

    def __init__(self, message, category, filename, lineno, file=None,
                 line=None, source=None):
        self.message = message
        self.category = category
        self.filename = filename
        self.lineno = lineno
        self.file = file
        self.line = line
        self.source = source
        self._category_name = category.__name__ if category else None

    def __str__(self):
        return ("{message : %r, category : %r, filename : %r, lineno : %s, "
                "line : %r}" % (self.message, self._category_name,
                                self.filename, self.lineno, self.line))


def formatwarning(message, category, filename, lineno, line=None):
    text = "%s:%s: %s: %s\n" % (filename, lineno, category.__name__, message)
    if line:
        text += "  %s\n" % line.strip()
    return text


def showwarning(message, category, filename, lineno, file=None, line=None):
    out = sys.stderr if file is None else file
    out.write(formatwarning(message, category, filename, lineno, line))


def _action_for(text, category):
    for item in filters:
        if (item[1] is None or item[1].match(text)) and issubclass(category, item[2]):
            return item[0]
    return defaultaction


def _report(message, category, filename, lineno, source):
    text = str(message)
    action = _action_for(text, category)
    if action == "ignore":
        return
    if action == "error":
        raise message
    if action != "always" and action != "all":
        key = category.__name__ + ":" + text
        if key in _seen:
            return
        _seen[key] = True
    if _state[0] is not None:
        _state[0].append(WarningMessage(message, category, filename, lineno,
                                        None, None, source))
    elif lineno:
        showwarning(message, category, filename, lineno)
    else:
        print(category.__name__ + ": " + text, file=sys.stderr)


def warn(message, category=None, stacklevel=1, source=None):
    if isinstance(message, Warning):
        category = type(message)
    else:
        if category is None:
            category = UserWarning
        if not (isinstance(category, type) and issubclass(category, Warning)):
            raise TypeError("category must be a Warning subclass, not '%s'"
                            % type(category).__name__)
        message = category(message)
    _report(message, category, "<unknown>", 0, source)


def warn_explicit(message, category, filename, lineno, module=None,
                  registry=None, module_globals=None, source=None):
    if isinstance(message, Warning):
        category = type(message)
    else:
        message = category(message)
    _report(message, category, filename, lineno, source)


def _add(item, append):
    if append:
        if item not in filters:
            filters.append(item)
    else:
        if item in filters:
            filters.remove(item)
        filters.insert(0, item)
    _seen.clear()


def simplefilter(action, category=Warning, lineno=0, append=False):
    if action not in _ACTIONS:
        raise ValueError("invalid action: %r" % (action,))
    _add((action, None, category, None, lineno), append)


def filterwarnings(action, message="", category=Warning, module="", lineno=0,
                   append=False):
    if action not in _ACTIONS:
        raise ValueError("invalid action: %r" % (action,))
    rx = re.compile(message, re.I) if message else None
    _add((action, rx, category, None, lineno), append)


def resetwarnings():
    filters.clear()
    _seen.clear()


class catch_warnings:
    """`with catch_warnings(record=True) as w:` -- the filters and what was
    reported come back at the end; w is the list of WarningMessage."""

    def __init__(self, record=False, module=None, action=None, category=Warning,
                 lineno=0, append=False):
        self._record = record
        self._action = action
        self._category = category
        self._append = append
        self._entered = False

    def __enter__(self):
        if self._entered:
            raise RuntimeError("Cannot enter %r twice" % self)
        self._entered = True
        self._filters = list(filters)
        self._saved = dict(_seen)
        self._sink = _state[0]
        log = None
        if self._record:
            log = []
            _state[0] = log
        _seen.clear()
        if self._action is not None:
            simplefilter(self._action, self._category, 0, self._append)
        return log

    def __exit__(self, exc_type, exc_value, tb):
        if not self._entered:
            raise RuntimeError("Cannot exit %r without entering first" % self)
        filters[:] = self._filters
        _state[0] = self._sink
        _seen.clear()
        for k in self._saved:
            _seen[k] = True


def _deprecated_use(message, category=DeprecationWarning, stacklevel=1):
    """What a def or a class under @deprecated(..) runs first (compiler/pysub.inc)."""
    if category is not None:
        warn(message, category, stacklevel + 1)


class deprecated:
    """The decorator as a value; `@deprecated(..)` itself never gets here."""

    def __init__(self, message, /, *, category=DeprecationWarning, stacklevel=1):
        if not isinstance(message, str):
            raise TypeError("Expected an object of type str for 'message', not " + repr(type(message).__name__))
        self.message = message
        self.category = category
        self.stacklevel = stacklevel

    def __call__(self, arg, /):
        me = self

        def call(*args, **kwargs):
            _deprecated_use(me.message, me.category, me.stacklevel)
            return arg(*args, **kwargs)
        return call
