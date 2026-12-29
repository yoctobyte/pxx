# SPDX-License-Identifier: 0BSD
"""logging for Nil Python, written from the documented behaviour.

Loggers in a tree, StreamHandler, FileHandler and NullHandler, formatters in the
three styles, filters, LoggerAdapter, basicConfig and the module-level
functions.

Differences from CPython:
  * A program has no frames to look at. %(filename)s, %(funcName)s and
    %(lineno)d are what CPython writes when it cannot find the caller:
    "(unknown file)", "(unknown function)" and 0; and exc_info, so also
    logger.exception(), writes the exception's own line and not the calls that
    led to it.
  * Handlers take no lock: threads that log at once need one of their own.
  * logging.config, logging.handlers and the warnings redirection are not here.
"""
import sys
import time
from typing import Any
import os

CRITICAL = 50
FATAL = 50
ERROR = 40
WARNING = 30
WARN = 30
INFO = 20
DEBUG = 10
NOTSET = 0

BASIC_FORMAT = "%(levelname)s:%(name)s:%(message)s"
raiseExceptions = True

_names = {50: "CRITICAL", 40: "ERROR", 30: "WARNING", 20: "INFO", 10: "DEBUG", 0: "NOTSET"}
_levels = {"CRITICAL": 50, "FATAL": 50, "ERROR": 40, "WARN": 30, "WARNING": 30,
           "INFO": 20, "DEBUG": 10, "NOTSET": 0}
_started = time.time()


class _Lock:
    """The lock of the module, which libraries take around basicConfig()."""
    def __init__(self):
        self.lock: Any = None

    def acquire(self) -> bool:
        if self.lock is None:
            t = pythreading()
            if t is None:
                return True
            self.lock = t.RLock()
        return self.lock.acquire()

    def release(self) -> None:
        if self.lock is not None:
            self.lock.release()

    def __enter__(self) -> bool:
        return self.acquire()

    def __exit__(self, *exc) -> None:
        self.release()


_lock = _Lock()


def _acquireLock() -> None:
    _lock.acquire()


def _releaseLock() -> None:
    _lock.release()


def getLevelName(level):
    if level in _names:
        return _names[level]
    if level in _levels:
        return _levels[level]
    return "Level %s" % level


def getLevelNamesMapping():
    return dict(_levels)


def addLevelName(level, levelName):
    _names[level] = levelName
    _levels[levelName] = level


def _checkLevel(level):
    if isinstance(level, int):
        return level
    if isinstance(level, str):
        if level not in _levels:
            raise ValueError("Unknown level: %r" % level)
        return _levels[level]
    raise TypeError("Level not an integer or a valid string: %r" % (level,))


class LogRecord:
    def __init__(self, name, level, pathname, lineno, msg, args, exc_info, func=None, sinfo=None):
        now = time.time()
        self.name = name
        self.msg = msg
        if args and len(args) == 1 and isinstance(args[0], dict) and args[0]:
            args = args[0]
        self.args = args
        self.levelname = getLevelName(level)
        self.levelno = level
        self.pathname = pathname
        self.filename = os.path.basename(pathname)
        self.module = os.path.splitext(self.filename)[0]
        self.exc_info = exc_info
        self.exc_text = None
        self.stack_info = sinfo
        self.lineno = lineno
        self.funcName = func
        self.created = now
        self.msecs = int((now - int(now)) * 1000) + 0.0
        self.relativeCreated = (now - _started) * 1000
        t = pythreading()
        self.thread = os.getpid() if t is None else t.ident()
        self.threadName = "MainThread" if t is None else t.name()
        self.processName = "MainProcess"
        self.process = os.getpid()
        self.taskName = None

    def __repr__(self):
        return '<LogRecord: %s, %s, %s, %s, "%s">' % (self.name, self.levelno, self.pathname,
                                                     self.lineno, self.msg)

    def getMessage(self):
        msg = str(self.msg)
        if self.args:
            msg = msg % self.args
        return msg


_factory = None


def setLogRecordFactory(factory):
    global _factory
    _factory = factory


def getLogRecordFactory():
    return LogRecord if _factory is None else _factory


# where the call being made stands: per thread, in a program with threads
_place = None
_places = {}


def _at(path: str, line: int, func: str, level: int, target: Any) -> Any:
    """target, after noting the place of the call that follows."""
    global _place
    if target is None:
        target = root
        if not root.handlers:
            basicConfig()
    if isinstance(target, Logger):
        lg: Logger = target
        if level and lg._plain:
            if lg._seen != _state:
                lg._find_lowest()
            if level < lg._lowest:
                return _off
        elif level and not lg.isEnabledFor(level):
            return target
    elif not isinstance(target, LoggerAdapter) or level and not target.isEnabledFor(level):
        return target
    t = pythreading()
    if t is None:
        _place = (path, line, func)
    else:
        _places[t.ident()] = (path, line, func)
    return target


def _taken():
    global _place
    t = pythreading()
    if t is None:
        p = _place
        _place = None
    else:
        p = _places.pop(t.ident(), None)
    if p is None:
        return "(unknown file)", 0, "(unknown function)"
    return p


def makeLogRecord(dict):
    d: Any = dict
    r = LogRecord(None, NOTSET, "", 0, "", (), None, None, None)
    for k in d:
        setattr(r, k, d[k])
    return r


def _exc_line(e):
    text = str(e)
    name = type(e).__name__
    if text:
        return name + ": " + text
    return name


class Formatter:
    default_time_format = "%Y-%m-%d %H:%M:%S"
    default_msec_format = "%s,%03d"
    converter = None

    def __init__(self, fmt=None, datefmt=None, style="%", validate=True, *, defaults=None):
        if style not in ("%", "{", "$"):
            raise ValueError("Style must be one of: %,{,$")
        self._style = style
        self._defaults = defaults
        if fmt is None:
            fmt = {"%": "%(message)s", "{": "{message}", "$": "${message}"}[style]
        elif validate:
            if (style == "%" and "%(" not in fmt) or (style == "{" and "{" not in fmt) or (
                    style == "$" and "$" not in fmt):
                raise ValueError("Invalid format '%s' for '%s' style" % (fmt, style))
        self._fmt = fmt
        self.datefmt = datefmt

    def usesTime(self):
        if self._style == "%":
            return "%(asctime)" in self._fmt
        if self._style == "{":
            return "{asctime" in self._fmt
        return "$asctime" in self._fmt or "${asctime}" in self._fmt

    def formatTime(self, record, datefmt=None):
        if self.converter is None:
            t = time.localtime(record.created)
        else:
            t = self.converter(record.created)
        if datefmt:
            return time.strftime(datefmt, t)
        s = time.strftime(self.default_time_format, t)
        if self.default_msec_format:
            s = self.default_msec_format % (s, record.msecs)
        return s

    def formatException(self, ei):
        return _exc_line(ei[1])

    def formatStack(self, stack_info):
        return stack_info

    def formatMessage(self, record):
        d = {}
        if self._defaults:
            d.update(self._defaults)
        d.update(record.__dict__)
        try:
            if self._style == "%":
                return self._fmt % d
            if self._style == "{":
                return self._fmt.format(**d)
            return _dollar(self._fmt, d)
        except KeyError as e:
            raise ValueError("Formatting field not found in record: %s" % e)

    def format(self, record):
        record.message = record.getMessage()
        if self.usesTime():
            record.asctime = self.formatTime(record, self.datefmt)
        s = self.formatMessage(record)
        if record.exc_info and not record.exc_text:
            record.exc_text = self.formatException(record.exc_info)
        if record.exc_text:
            if s[-1:] != "\n":
                s = s + "\n"
            s = s + record.exc_text
        if record.stack_info:
            if s[-1:] != "\n":
                s = s + "\n"
            s = s + self.formatStack(record.stack_info)
        return s


def _dollar(fmt, d):
    """string.Template's substitute"""
    out = ""
    i = 0
    n = len(fmt)
    while i < n:
        c = fmt[i]
        if c != "$":
            out += c
            i += 1
            continue
        if fmt[i + 1:i + 2] == "$":
            out += "$"
            i += 2
            continue
        braced = fmt[i + 1:i + 2] == "{"
        j = i + 2 if braced else i + 1
        k = j
        while k < n and (fmt[k].isalnum() or fmt[k] == "_"):
            k += 1
        if k == j or (braced and fmt[k:k + 1] != "}"):
            raise ValueError("invalid format: bad $ placeholder")
        out += str(d[fmt[j:k]])
        i = k + 1 if braced else k
    return out


class Filter:
    def __init__(self, name=""):
        self.name = name
        self.nlen = len(name)

    def filter(self, record):
        if self.nlen == 0 or self.name == record.name:
            return True
        return record.name.startswith(self.name + ".")


class Filterer:
    def __init__(self):
        self.filters = []

    def addFilter(self, filter):
        if filter not in self.filters:
            self.filters.append(filter)

    def removeFilter(self, filter):
        if filter in self.filters:
            self.filters.remove(filter)

    def filter(self, record):
        """The record, another that a filter put in its place, or False."""
        for f in self.filters:
            if hasattr(f, "filter"):
                r = f.filter(record)
            else:
                r = f(record)
            if not r:
                return False
            if isinstance(r, LogRecord):
                record = r
        return record


_defaultFormatter = Formatter()


class Handler(Filterer):
    def __init__(self, level=NOTSET):
        super().__init__()
        self._name = None
        self.level = _checkLevel(level)
        self.formatter = None
        self.lock = None
        self.createLock()
        _handlers.append(self)

    def get_name(self):
        return self._name

    def set_name(self, name):
        self._name = name

    @property
    def name(self):
        return self._name

    @name.setter
    def name(self, value):
        self._name = value

    def createLock(self):
        t = pythreading()
        if t is not None:
            self.lock = t.lock()

    def acquire(self):
        if self.lock is None:
            self.createLock()
        if self.lock is not None:
            self.lock.acquire()

    def release(self):
        if self.lock is not None:
            self.lock.release()

    def setLevel(self, level):
        self.level = _checkLevel(level)

    def setFormatter(self, fmt):
        self.formatter = fmt

    def format(self, record):
        if self.formatter:
            return self.formatter.format(record)
        return _defaultFormatter.format(record)

    def emit(self, record):
        raise NotImplementedError("emit must be implemented by Handler subclasses")

    def handle(self, record):
        r = self.filter(record)
        if isinstance(r, LogRecord):
            record = r
        if r:
            self.acquire()
            try:
                self.emit(record)
            finally:
                self.release()
        return r

    def flush(self):
        pass

    def close(self):
        if self in _handlers:
            _handlers.remove(self)

    def handleError(self, record):
        if raiseExceptions and sys.stderr:
            e = sys.exc_info()[1]
            sys.stderr.write("--- Logging error ---\n")
            sys.stderr.write(_exc_line(e) + "\n")
            sys.stderr.write("Message: %r\nArguments: %s\n" % (record.msg, record.args))

    def __repr__(self):
        return "<%s (%s)>" % (type(self).__name__, getLevelName(self.level))


class StreamHandler(Handler):
    terminator = "\n"

    def __init__(self, stream=None):
        super().__init__()
        if stream is None:
            stream = sys.stderr
        self.stream = stream

    def flush(self):
        if self.stream and hasattr(self.stream, "flush"):
            self.stream.flush()

    def emit(self, record):
        try:
            self.stream.write(self.format(record) + self.terminator)
            self.flush()
        except Exception:
            self.handleError(record)

    def setStream(self, stream):
        if stream is self.stream:
            return None
        old = self.stream
        self.flush()
        self.stream = stream
        return old


class FileHandler(StreamHandler):
    def __init__(self, filename, mode="a", encoding=None, delay=False, errors=None):
        Handler.__init__(self)
        self.baseFilename = os.path.abspath(filename)
        self.mode = mode
        self.encoding = encoding
        self.errors = errors
        self.delay = delay
        self._closed = False
        self.stream = None
        if not delay:
            self.stream = self._open()

    def _open(self):
        return open(self.baseFilename, self.mode, encoding=self.encoding, errors=self.errors)

    def emit(self, record):
        if self.stream is None and not self._closed:
            self.stream = self._open()
        if self.stream:
            StreamHandler.emit(self, record)

    def close(self):
        if self.stream:
            self.flush()
            self.stream.close()
            self.stream = None
        self._closed = True
        Handler.close(self)

    def __repr__(self):
        return "<%s %s (%s)>" % (type(self).__name__, self.baseFilename, getLevelName(self.level))


class NullHandler(Handler):
    def handle(self, record):
        pass

    def emit(self, record):
        pass


_state: int = 0


def _changed() -> None:
    """A level somewhere is another one now."""
    global _state
    _state += 1


class _Off:
    """Takes the calls of a level that is off."""

    def debug(self, *args, **kwargs):
        pass

    def info(self, *args, **kwargs):
        pass

    def warning(self, *args, **kwargs):
        pass

    def error(self, *args, **kwargs):
        pass

    def exception(self, *args, **kwargs):
        pass

    def critical(self, *args, **kwargs):
        pass

    def fatal(self, *args, **kwargs):
        pass


_off = _Off()


class Logger(Filterer):
    def __init__(self, name, level=NOTSET):
        super().__init__()
        self.name = name
        self.level = _checkLevel(level)
        self.parent = None
        self.propagate = True
        self.handlers = []
        self.disabled = False
        self.manager = None
        self._lowest: int = 0       # what gets through, as found in state _seen
        self._seen: int = -1
        # its debug() and so on are the ones below
        self._plain: bool = type(self) is Logger or type(self) is RootLogger

    def setLevel(self, level):
        self.level = _checkLevel(level)
        _changed()

    def _find_lowest(self) -> None:
        n: int = self.getEffectiveLevel()
        off: int = manager.disable
        self._lowest = off + 1 if off >= n else n
        self._seen = _state

    def getEffectiveLevel(self):
        c = self
        while c is not None:
            if c.level:
                return c.level
            c = c.parent
        return NOTSET

    def isEnabledFor(self, level):
        if self.disabled or level <= manager.disable:
            return False
        return level >= self.getEffectiveLevel()

    def getChild(self, suffix):
        if self is not root:
            suffix = self.name + "." + suffix
        return getLogger(suffix)

    def getChildren(self):
        return {x for x in manager.loggerDict.values() if x.parent is self}

    def addHandler(self, hdlr):
        if hdlr not in self.handlers:
            self.handlers.append(hdlr)

    def removeHandler(self, hdlr):
        if hdlr in self.handlers:
            self.handlers.remove(hdlr)

    def hasHandlers(self):
        c = self
        while c is not None:
            if c.handlers:
                return True
            if not c.propagate:
                break
            c = c.parent
        return False

    def callHandlers(self, record):
        found = 0
        c = self
        while c is not None:
            for h in c.handlers:
                found += 1
                if record.levelno >= h.level:
                    h.handle(record)
            if not c.propagate:
                break
            c = c.parent
        if found == 0:
            if lastResort and record.levelno >= lastResort.level:
                lastResort.handle(record)

    def handle(self, record):
        if self.disabled:
            return
        r = self.filter(record)
        if r:
            self.callHandlers(r)

    def makeRecord(self, name, level, fn, lno, msg, args, exc_info, func=None, extra=None, sinfo=None):
        make: Any = getLogRecordFactory()
        r = make(name, level, fn, lno, msg, args, exc_info, func, sinfo)
        if extra is not None:
            for k in extra:
                if k in ("message", "asctime") or k in r.__dict__:
                    raise KeyError("Attempt to overwrite %r in LogRecord" % k)
                setattr(r, k, extra[k])
        return r

    def _log(self, level, msg, args, exc_info=None, extra=None, stack_info=False, stacklevel=1):
        if exc_info:
            if isinstance(exc_info, BaseException):
                exc_info = (type(exc_info), exc_info, None)
            elif not isinstance(exc_info, tuple):
                exc_info = sys.exc_info()
            if exc_info[1] is None:
                exc_info = None
        fn, line, func = _taken()
        self.handle(self.makeRecord(self.name, level, fn, line, msg, args, exc_info, func, extra, None))

    def debug(self, msg, *args, exc_info=None, extra=None, stack_info=False, stacklevel=1):
        if self.isEnabledFor(DEBUG):
            self._log(DEBUG, msg, args, exc_info, extra)

    def info(self, msg, *args, exc_info=None, extra=None, stack_info=False, stacklevel=1):
        if self.isEnabledFor(INFO):
            self._log(INFO, msg, args, exc_info, extra)

    def warning(self, msg, *args, exc_info=None, extra=None, stack_info=False, stacklevel=1):
        if self.isEnabledFor(WARNING):
            self._log(WARNING, msg, args, exc_info, extra)

    def error(self, msg, *args, exc_info=None, extra=None, stack_info=False, stacklevel=1):
        if self.isEnabledFor(ERROR):
            self._log(ERROR, msg, args, exc_info, extra)

    def exception(self, msg, *args, exc_info=True, extra=None, stack_info=False, stacklevel=1):
        if self.isEnabledFor(ERROR):
            self._log(ERROR, msg, args, exc_info, extra)

    def critical(self, msg, *args, exc_info=None, extra=None, stack_info=False, stacklevel=1):
        if self.isEnabledFor(CRITICAL):
            self._log(CRITICAL, msg, args, exc_info, extra)

    def fatal(self, msg, *args, exc_info=None, extra=None, stack_info=False, stacklevel=1):
        if self.isEnabledFor(CRITICAL):
            self._log(CRITICAL, msg, args, exc_info, extra)

    def log(self, level, msg, *args, exc_info=None, extra=None, stack_info=False, stacklevel=1):
        if not isinstance(level, int):
            raise TypeError("level must be an integer")
        if self.isEnabledFor(level):
            self._log(level, msg, args, exc_info, extra)

    def __repr__(self):
        return "<%s %s (%s)>" % (type(self).__name__, self.name, getLevelName(self.getEffectiveLevel()))


class RootLogger(Logger):
    def __init__(self, level):
        Logger.__init__(self, "root", level)


class Manager:
    def __init__(self):
        self.disable = 0
        self.loggerDict = {}


class LoggerAdapter:
    def __init__(self, logger, extra=None, merge_extra=False):
        self.logger = logger
        self.extra = extra
        self.merge_extra = merge_extra

    def process(self, msg, kwargs):
        if self.merge_extra and kwargs.get("extra"):
            d = dict(self.extra)
            d.update(kwargs["extra"])
            kwargs["extra"] = d
        else:
            kwargs["extra"] = self.extra
        return msg, kwargs

    def log(self, level, msg, *args, **kwargs):
        if self.logger.isEnabledFor(level):
            msg, kwargs = self.process(msg, kwargs)
            self.logger._log(level, msg, args, kwargs.get("exc_info"), kwargs.get("extra"))

    def debug(self, msg, *args, **kwargs):
        self.log(DEBUG, msg, *args, **kwargs)

    def info(self, msg, *args, **kwargs):
        self.log(INFO, msg, *args, **kwargs)

    def warning(self, msg, *args, **kwargs):
        self.log(WARNING, msg, *args, **kwargs)

    def error(self, msg, *args, **kwargs):
        self.log(ERROR, msg, *args, **kwargs)

    def exception(self, msg, *args, **kwargs):
        if "exc_info" not in kwargs:
            kwargs["exc_info"] = True
        self.log(ERROR, msg, *args, **kwargs)

    def critical(self, msg, *args, **kwargs):
        self.log(CRITICAL, msg, *args, **kwargs)

    def isEnabledFor(self, level):
        return self.logger.isEnabledFor(level)

    def setLevel(self, level):
        self.logger.setLevel(level)

    def getEffectiveLevel(self):
        return self.logger.getEffectiveLevel()

    def hasHandlers(self):
        return self.logger.hasHandlers()

    @property
    def name(self):
        return self.logger.name


_handlers = []
root = RootLogger(WARNING)
manager = Manager()
root.manager = manager
lastResort = StreamHandler(None)
lastResort.setLevel(WARNING)
_handlers.remove(lastResort)


def getLogger(name=None):
    if not name or (isinstance(name, str) and name == root.name):
        return root
    if not isinstance(name, str):
        raise TypeError("A logger name must be a string")
    known = manager.loggerDict
    if name in known:
        return known[name]
    lg = Logger(name) if _logger_class is None else _logger_class(name)
    lg.manager = manager
    known[name] = lg
    # the nearest one above it that exists; and it goes between the ones below
    # it and theirs
    above = root
    i = name.rfind(".")
    while i > 0:
        if name[:i] in known:
            above = known[name[:i]]
            break
        i = name.rfind(".", 0, i)
    lg.parent = above
    _changed()
    for other in known.values():
        if other.parent is above and other is not lg and other.name.startswith(name + "."):
            other.parent = lg
    return lg


_logger_class = None


def setLoggerClass(klass):
    global _logger_class
    if klass is not Logger and not issubclass(klass, Logger):
        raise TypeError("logger not derived from logging.Logger: " + klass.__name__)
    _logger_class = klass


def getLoggerClass():
    return Logger if _logger_class is None else _logger_class


def getHandlerNames():
    return frozenset([h.name for h in _handlers if h.name])


def getHandlerByName(name):
    for h in _handlers:
        if h.name == name:
            return h
    return None


def basicConfig(*, filename=None, filemode="a", format=None, datefmt=None, style="%", level=None,
                stream=None, handlers=None, force=False, encoding=None, errors=None):
    if force:
        for h in root.handlers[:]:
            root.removeHandler(h)
            h.close()
    if root.handlers:
        return
    if handlers is None:
        if stream is not None and filename is not None:
            raise ValueError("'stream' and 'filename' should not be specified together")
        if filename is not None:
            handlers = [FileHandler(filename, filemode, encoding=encoding, errors=errors)]
        else:
            handlers = [StreamHandler(stream)]
    elif stream is not None or filename is not None:
        raise ValueError("'stream' or 'filename' should not be specified together with 'handlers'")
    if style not in ("%", "{", "$"):
        raise ValueError("Style must be one of: %,{,$")
    if format is None:
        format = {"%": BASIC_FORMAT, "{": "{levelname}:{name}:{message}",
                  "$": "${levelname}:${name}:${message}"}[style]
    fmt = Formatter(format, datefmt, style)
    for h in handlers:
        if h.formatter is None:
            h.setFormatter(fmt)
        root.addHandler(h)
    if level is not None:
        root.setLevel(level)


def disable(level=CRITICAL):
    manager.disable = _checkLevel(level)
    _changed()


def shutdown():
    for h in _handlers[::-1]:
        h.flush()
        h.close()


def captureWarnings(capture):
    pass


def debug(msg, *args, exc_info=None, extra=None, stack_info=False, stacklevel=1):
    if not root.handlers:
        basicConfig()
    root.debug(msg, *args, exc_info=exc_info, extra=extra)


def info(msg, *args, exc_info=None, extra=None, stack_info=False, stacklevel=1):
    if not root.handlers:
        basicConfig()
    root.info(msg, *args, exc_info=exc_info, extra=extra)


def warning(msg, *args, exc_info=None, extra=None, stack_info=False, stacklevel=1):
    if not root.handlers:
        basicConfig()
    root.warning(msg, *args, exc_info=exc_info, extra=extra)


def error(msg, *args, exc_info=None, extra=None, stack_info=False, stacklevel=1):
    if not root.handlers:
        basicConfig()
    root.error(msg, *args, exc_info=exc_info, extra=extra)


def exception(msg, *args, exc_info=True, extra=None, stack_info=False, stacklevel=1):
    if not root.handlers:
        basicConfig()
    root.error(msg, *args, exc_info=exc_info, extra=extra)


def critical(msg, *args, exc_info=None, extra=None, stack_info=False, stacklevel=1):
    if not root.handlers:
        basicConfig()
    root.critical(msg, *args, exc_info=exc_info, extra=extra)


def fatal(msg, *args, exc_info=None, extra=None, stack_info=False, stacklevel=1):
    critical(msg, *args, exc_info=exc_info, extra=extra)


def log(level, msg, *args, exc_info=None, extra=None, stack_info=False, stacklevel=1):
    if not root.handlers:
        basicConfig()
    root.log(level, msg, *args, exc_info=exc_info, extra=extra)


class BufferingFormatter:
    """Formats several records at once."""

    def __init__(self, linefmt=None):
        self.linefmt = linefmt if linefmt else Formatter()

    def formatHeader(self, records):
        return ""

    def formatFooter(self, records):
        return ""

    def format(self, records):
        if not records:
            return ""
        return self.formatHeader(records) + "".join([self.linefmt.format(r) for r in records]) + self.formatFooter(records)
