# SPDX-License-Identifier: 0BSD
# logging.config: dictConfig and fileConfig. A name in text ("package.module.X")
# is one of logging and logging.handlers, or one the compiler saw as text behind
# "class" or "()" in the program and registered with _late(). Text that is only
# read at run time cannot name another class: ImportError.
import configparser
import logging
import logging.handlers
import queue
import re
import sys
from typing import Any

_pxxlogown = True

DEFAULT_LOGGING_CONFIG_PORT = 9030

_known: Any = {
    "logging.Handler": logging.Handler,
    "logging.StreamHandler": logging.StreamHandler,
    "logging.FileHandler": logging.FileHandler,
    "logging.NullHandler": logging.NullHandler,
    "logging.Formatter": logging.Formatter,
    "logging.Filter": logging.Filter,
    "logging.handlers.BaseRotatingHandler": logging.handlers.BaseRotatingHandler,
    "logging.handlers.RotatingFileHandler": logging.handlers.RotatingFileHandler,
    "logging.handlers.TimedRotatingFileHandler": logging.handlers.TimedRotatingFileHandler,
    "logging.handlers.WatchedFileHandler": logging.handlers.WatchedFileHandler,
    "logging.handlers.SocketHandler": logging.handlers.SocketHandler,
    "logging.handlers.DatagramHandler": logging.handlers.DatagramHandler,
    "logging.handlers.SysLogHandler": logging.handlers.SysLogHandler,
    "logging.handlers.SMTPHandler": logging.handlers.SMTPHandler,
    "logging.handlers.HTTPHandler": logging.handlers.HTTPHandler,
    "logging.handlers.BufferingHandler": logging.handlers.BufferingHandler,
    "logging.handlers.MemoryHandler": logging.handlers.MemoryHandler,
    "logging.handlers.QueueHandler": logging.handlers.QueueHandler,
    "logging.handlers.QueueListener": logging.handlers.QueueListener,
}


_thunks: Any = {}


def _late(name: Any, thunk: Any) -> Any:
    _thunks[name] = thunk
    return name


def _find(name: Any) -> Any:
    """The object a dotted name in a configuration stands for."""
    if name in _known:
        return _known[name]
    if name in _thunks:
        f: Any = _thunks[name]
        return f()
    if name == "sys.stdout":
        return sys.stdout
    if name == "sys.stderr":
        return sys.stderr
    if name == "sys.stdin":
        return sys.stdin
    if name.startswith("logging.") and name[8:] in ("DEBUG", "INFO", "WARNING", "ERROR", "CRITICAL", "NOTSET"):
        return getattr(logging, name[8:])
    raise ImportError("No module named %r" % name)


def valid_ident(s: Any) -> bool:
    if not re.match("^[a-z_][a-z0-9_]*$", s, re.I):
        raise ValueError("Not a valid Python identifier: %r" % s)
    return True


class BaseConfigurator:
    def __init__(self, config: Any):
        self.config: Any = config

    def resolve(self, s: Any) -> Any:
        try:
            return _find(s)
        except ImportError as e:
            raise ValueError("Cannot resolve %r: %s" % (s, e)) from e

    def ext_convert(self, value: Any) -> Any:
        return self.resolve(value)

    def cfg_convert(self, value: Any) -> Any:
        """a.b[2].c[key] in the configuration itself"""
        m = re.match(r"^\s*(\w+)\s*", value)
        if m is None:
            raise ValueError("Unable to convert %r" % value)
        d: Any = self.config[m.group(1)]
        rest = value[m.end():]
        while rest:
            m = re.match(r"^\.\s*(\w+)\s*", rest)
            if m:
                d = d[m.group(1)]
            else:
                m = re.match(r"^\[\s*([^\]]+?)\s*\]\s*", rest)
                if m is None:
                    raise ValueError("Unable to convert %r at %r" % (value, rest))
                key: Any = m.group(1)
                if isinstance(d, dict) and key in d:
                    d = d[key]
                elif key.isdigit():
                    d = d[int(key)]
                else:
                    d = d[key]
            rest = rest[m.end():]
        return d

    def convert(self, value: Any) -> Any:
        """A copy with ext:// and cfg:// replaced by what they stand for."""
        if isinstance(value, str):
            if value.startswith("ext://"):
                return self.ext_convert(value[6:])
            if value.startswith("cfg://"):
                return self.convert(self.cfg_convert(value[6:]))
            return value
        if type(value) is dict:
            r: Any = {}
            for k in value:
                r[k] = self.convert(value[k])
            return r
        if type(value) is list:
            return [self.convert(v) for v in value]
        if type(value) is tuple:
            return tuple([self.convert(v) for v in value])
        return value

    def configure_custom(self, config: Any) -> Any:
        c: Any = config.pop("()")
        if not callable(c):
            c = self.resolve(c)
        props: Any = config.pop(".", None)
        kwargs: Any = {}
        for k in config:
            if str(k).isidentifier():
                kwargs[k] = config[k]
        result: Any = c(**kwargs)
        if props:
            for name in props:
                setattr(result, name, props[name])
        return result

    def as_tuple(self, value: Any) -> Any:
        return tuple(value) if isinstance(value, list) else value


class DictConfigurator(BaseConfigurator):
    def _section(self, name: Any) -> Any:
        return self.config.get(name) or {}

    def configure(self) -> None:
        config = self.config
        if "version" not in config:
            raise ValueError("dictionary doesn't specify a version")
        if config["version"] != 1:
            raise ValueError("Unsupported version: %s" % config["version"])
        if config.get("incremental", False):
            self._adjust()
            return
        disable = config.get("disable_existing_loggers", True)
        for h in logging._handlers[:]:
            h.flush()
            h.close()
        logging._handlers.clear()
        self.formatters: Any = {}
        for name in self._section("formatters"):
            try:
                self.formatters[name] = self.configure_formatter(self._section("formatters")[name])
            except Exception as e:
                raise ValueError("Unable to configure formatter %r" % name) from e
        self.filters: Any = {}
        for name in self._section("filters"):
            try:
                self.filters[name] = self.configure_filter(self._section("filters")[name])
            except Exception as e:
                raise ValueError("Unable to configure filter %r" % name) from e
        self.handlers: Any = {}
        waiting: Any = sorted(self._section("handlers"))
        while waiting:
            later: Any = []
            for name in waiting:
                if self._needs(self._section("handlers")[name], waiting, name):
                    later.append(name)
                    continue
                try:
                    h: Any = self.configure_handler(self._section("handlers")[name])
                    h.name = name
                    self.handlers[name] = h
                except Exception as e:
                    raise ValueError("Unable to configure handler %r" % name) from e
            if len(later) == len(waiting):
                raise ValueError("Unable to configure handler %r" % later[0])
            waiting = later
        root = logging.root
        existing: Any = sorted(logging.manager.loggerDict)
        children: Any = []
        for name in self._section("loggers"):
            children += [n for n in existing if n.startswith(name + ".")]
            if name in existing:
                existing.remove(name)
            try:
                self.configure_logger(name, self._section("loggers")[name])
            except Exception as e:
                raise ValueError("Unable to configure logger %r" % name) from e
        _handle_existing_loggers(existing, children, disable)
        r = config.get("root")
        if r:
            try:
                self.configure_root(r)
            except Exception as e:
                raise ValueError("Unable to configure root logger") from e

    def _needs(self, c: Any, waiting: Any, name: Any) -> bool:
        """Is this a handler for another one that is not there yet?"""
        others: Any = []
        if isinstance(c.get("target"), str):
            others.append(c["target"])
        if isinstance(c.get("handlers"), (list, tuple)):
            others += list(c["handlers"])
        for o in others:
            if o != name and o in waiting and o not in self.handlers:
                return True
        return False

    def _adjust(self) -> None:
        for name in self._section("handlers"):
            h: Any = logging.getHandlerByName(name)
            if h is None:
                raise ValueError("No handler found with name %r" % name)
            level = self._section("handlers")[name].get("level")
            if level:
                h.setLevel(level)
        for name in self._section("loggers"):
            self.configure_logger(name, self._section("loggers")[name], True)
        r = self.config.get("root")
        if r:
            self.configure_root(r, True)

    def configure_formatter(self, config: Any) -> Any:
        config = self.convert(config)
        if "()" in config:
            if "format" in config:
                config["fmt"] = config.pop("format")
            return self.configure_custom(config)
        cname = config.get("class")
        c: Any = self.resolve(cname) if cname else logging.Formatter
        fmt = config.get("format")
        datefmt = config.get("datefmt")
        style = config.get("style", "%")
        kwargs: Any = {}
        if "validate" in config:
            kwargs["validate"] = config["validate"]
        if "defaults" in config:
            kwargs["defaults"] = config["defaults"]
        return c(fmt, datefmt, style, **kwargs)

    def configure_filter(self, config: Any) -> Any:
        config = self.convert(config)
        if "()" in config:
            return self.configure_custom(config)
        return logging.Filter(config.get("name", ""))

    def add_filters(self, filterer: Any, filters: Any) -> None:
        for f in filters:
            try:
                g: Any = f
                if not (callable(f) or hasattr(f, "filter")):
                    g = self.filters[f]
                filterer.addFilter(g)
            except Exception as e:
                raise ValueError("Unable to add filter %r" % f) from e

    def _queue_parts(self, config: Any) -> Any:
        """queue, listener and handlers of a QueueHandler"""
        q: Any = config.pop("queue", None)
        if q is None:
            q = queue.Queue()
        elif isinstance(q, dict):
            q = self.configure_custom(q)
        elif isinstance(q, str) or callable(q) and not hasattr(q, "put_nowait"):
            make: Any = self.resolve(q) if isinstance(q, str) else q
            q = make()
        names: Any = config.pop("handlers", None)
        listener: Any = config.pop("listener", None)
        respect = config.pop("respect_handler_level", False)
        hs: Any = []
        if names:
            hs = [self.handlers[n] for n in names]
        if listener is None:
            made: Any = logging.handlers.QueueListener(q, *hs, respect_handler_level=respect)
        else:
            if isinstance(listener, str):
                listener = self.resolve(listener)
            made = listener(q, *hs, respect_handler_level=respect)
        return q, made

    def configure_handler(self, config: Any) -> Any:
        config = self.convert(config)
        formatter = config.pop("formatter", None)
        if formatter:
            try:
                formatter = self.formatters[formatter]
            except KeyError as e:
                raise ValueError("Unable to set formatter %r" % formatter) from e
        level = config.pop("level", None)
        filters = config.pop("filters", None)
        result: Any = None
        if "()" in config:
            result = self.configure_custom(config)
        else:
            cname = config.pop("class")
            c: Any = self.resolve(cname) if isinstance(cname, str) else cname
            props: Any = config.pop(".", None)
            made: Any = None
            if issubclass(c, logging.handlers.MemoryHandler):
                if "flushLevel" in config:
                    config["flushLevel"] = logging._checkLevel(config["flushLevel"])
                if "target" in config:
                    try:
                        config["target"] = self.handlers[config["target"]]
                    except KeyError as e:
                        raise ValueError("Unable to set target handler %r" % config["target"]) from e
            elif issubclass(c, logging.handlers.QueueHandler):
                q, made = self._queue_parts(config)
                config["queue"] = q
            elif issubclass(c, logging.handlers.SMTPHandler) and "mailhost" in config:
                config["mailhost"] = self.as_tuple(config["mailhost"])
            elif issubclass(c, logging.handlers.SysLogHandler) and "address" in config:
                config["address"] = self.as_tuple(config["address"])
            result = c(**config)
            if made is not None:
                result.listener = made
            if props:
                for name in props:
                    setattr(result, name, props[name])
        if formatter:
            result.setFormatter(formatter)
        if level is not None:
            result.setLevel(logging._checkLevel(level))
        if filters:
            self.add_filters(result, filters)
        return result

    def add_handlers(self, logger: Any, handlers: Any) -> None:
        for h in handlers:
            try:
                logger.addHandler(self.handlers[h])
            except Exception as e:
                raise ValueError("Unable to add handler %r" % h) from e

    def common_logger_config(self, logger: Any, config: Any, incremental: Any = False) -> None:
        level = config.get("level")
        if level is not None:
            logger.setLevel(logging._checkLevel(level))
        if incremental:
            return
        for h in logger.handlers[:]:
            logger.removeHandler(h)
        if config.get("handlers"):
            self.add_handlers(logger, config["handlers"])
        if config.get("filters"):
            self.add_filters(logger, config["filters"])

    def configure_logger(self, name: Any, config: Any, incremental: Any = False) -> None:
        logger = logging.getLogger(name)
        config = self.convert(config)
        self.common_logger_config(logger, config, incremental)
        logger.disabled = False
        propagate = config.get("propagate")
        if propagate is not None:
            logger.propagate = propagate

    def configure_root(self, config: Any, incremental: Any = False) -> None:
        self.common_logger_config(logging.getLogger(), self.convert(config), incremental)


dictConfigClass = DictConfigurator


def dictConfig(config: Any) -> None:
    DictConfigurator(config).configure()


def _handle_existing_loggers(existing: Any, child_loggers: Any, disable_existing: Any) -> None:
    for name in existing:
        lg: Any = logging.manager.loggerDict[name]
        if name in child_loggers:
            lg.setLevel(logging.NOTSET)
            for h in lg.handlers[:]:
                lg.removeHandler(h)
            lg.propagate = True
        else:
            lg.disabled = disable_existing


class _Args:
    """The value of args= and kwargs= in a file: literals and names of logging."""

    def __init__(self, text: str):
        self.toks: Any = re.findall(r"""\s*('(?:[^'\\]|\\.)*'|"(?:[^"\\]|\\.)*"|[\w.+-]+|\S)""", text)
        self.at: int = 0

    def next(self) -> Any:
        self.at += 1
        return self.toks[self.at - 1] if self.at <= len(self.toks) else ""

    def peek(self) -> Any:
        return self.toks[self.at] if self.at < len(self.toks) else ""

    def many(self, end: str) -> Any:
        r: Any = []
        comma = False
        while self.peek() != end:
            if not self.peek():
                raise ValueError("args: %r expected" % end)
            r.append(self.value())
            if end == "}":
                if self.next() != ":":
                    raise ValueError("args: ':' expected")
                r.append(self.value())
            if self.peek() == ",":
                comma = True
                self.next()
        self.next()
        if end == ")" and len(r) == 1 and not comma:
            return r[0]
        if end == "}":
            d: Any = {}
            for i in range(0, len(r), 2):
                d[r[i]] = r[i + 1]
            return d
        return tuple(r) if end == ")" else r

    def value(self) -> Any:
        t: Any = self.next()
        if t == "(":
            return self.many(")")
        if t == "[":
            return self.many("]")
        if t == "{":
            return self.many("}")
        if t[:1] == "'" or t[:1] == '"':
            esc: Any = {"n": "\n", "t": "\t", "r": "\r", "0": "\0"}
            return re.sub(r"\\(.)", lambda m: esc.get(m.group(1), m.group(1)), t[1:-1])
        if t == "None":
            return None
        if t == "True" or t == "False":
            return t == "True"
        if re.match(r"[+-]?\d+$", t):
            return int(t)
        if re.match(r"[+-]?[\d.]", t):
            return float(t)
        return _name(t)


def _name(s: Any) -> Any:
    """A name as eval() in the namespace of logging finds it."""
    for full in ("logging." + s, s):
        try:
            return _find(full)
        except ImportError:
            pass
    dot = s.rfind(".")
    if dot > 0:
        c: Any = _name(s[:dot])
        if s[dot + 1:].isupper() or s[dot + 1:].startswith("LOG_"):
            table: Any = dict(logging.handlers.SysLogHandler.facility_names)
            key = s[dot + 1:].lower()[4:]
            if key in table:
                return table[key]
    raise NameError("name '%s' is not defined" % s.split(".")[0])


def _list(text: Any) -> Any:
    return [x.strip() for x in text.split(",") if x.strip()]


def fileConfig(fname: Any, defaults: Any = None, disable_existing_loggers: Any = True, encoding: Any = None) -> None:
    cp: Any = fname
    if not isinstance(fname, configparser.RawConfigParser):
        if isinstance(fname, str):
            import os
            if not os.path.exists(fname):
                raise FileNotFoundError(fname + " doesn't exist")
            if not os.path.getsize(fname):
                raise RuntimeError(fname + " is an empty file")
        cp = configparser.ConfigParser(defaults)
        if hasattr(fname, "readline"):
            cp.read_file(fname)
        else:
            cp.read(fname, encoding=encoding)
    formatters: Any = {}
    for name in _list(cp["formatters"]["keys"]):
        sec = "formatter_" + name
        fmt = cp.get(sec, "format", raw=True, fallback=None)
        datefmt = cp.get(sec, "datefmt", raw=True, fallback=None)
        style = cp.get(sec, "style", raw=True, fallback="%")
        cname = cp[sec].get("class")
        c: Any = _find(cname) if cname else logging.Formatter
        formatters[name] = c(fmt, datefmt, style)
    for h in logging._handlers[:]:
        h.flush()
        h.close()
    logging._handlers.clear()
    handlers: Any = {}
    targets: Any = []
    for name in _list(cp["handlers"]["keys"]):
        sec: Any = cp["handler_" + name]
        c = _name(sec["class"])
        args: Any = _Args(sec.get("args", "()")).value()
        kwargs: Any = _Args(sec.get("kwargs", "{}")).value()
        made: Any = c(*args, **kwargs)
        made.name = name
        if "level" in sec:
            made.setLevel(sec["level"])
        f = sec.get("formatter", "")
        if f:
            made.setFormatter(formatters[f])
        if isinstance(made, logging.handlers.MemoryHandler):
            t = sec.get("target", "")
            if t:
                targets.append((made, t))
        handlers[name] = made
    for made, t in targets:
        made.setTarget(handlers[t])
    names = _list(cp["loggers"]["keys"])
    if "root" not in names:
        raise ValueError("list.remove(x): x not in list")
    names.remove("root")
    root = logging.root
    existing: Any = sorted(logging.manager.loggerDict)
    children: Any = []
    _file_logger(root, cp["logger_root"], handlers)
    for name in names:
        part: Any = cp["logger_" + name]
        qn = part["qualname"]
        lg = logging.getLogger(qn)
        children += [n for n in existing if n.startswith(qn + ".")]
        if qn in existing:
            existing.remove(qn)
        _file_logger(lg, part, handlers)
        lg.propagate = part.getint("propagate", fallback=1)
        lg.disabled = False
    _handle_existing_loggers(existing, children, disable_existing_loggers)


def _file_logger(lg: Any, part: Any, handlers: Any) -> None:
    if "level" in part:
        lg.setLevel(part["level"])
    for h in lg.handlers[:]:
        lg.removeHandler(h)
    for name in _list(part.get("handlers", "")):
        lg.addHandler(handlers[name])


def listen(port: Any = DEFAULT_LOGGING_CONFIG_PORT, verify: Any = None) -> Any:
    raise NotImplementedError("logging.config.listen() is not supported by this build")


def stopListening() -> None:
    pass
