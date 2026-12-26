# SPDX-License-Identifier: 0BSD
# logging.handlers: files that rotate, sockets, syslog, mail, HTTP, buffers and
# queues. NTEventLogHandler is Windows only and only says so.
import copy
import io
import logging
import os
import pickle
import re
import socket
import struct
import time
from typing import Any

_pxxlogown = True

DEFAULT_TCP_LOGGING_PORT = 9020
DEFAULT_UDP_LOGGING_PORT = 9021
DEFAULT_HTTP_LOGGING_PORT = 9022
DEFAULT_SOAP_LOGGING_PORT = 9023
SYSLOG_UDP_PORT = 514
SYSLOG_TCP_PORT = 514

# set by _pxxlogmail and _pxxloghttp, which only a program that names the
# handler brings along
_mailer: Any = None
_connector: Any = None


def _set_mailer(f: Any) -> None:
    global _mailer
    _mailer = f


def _set_connector(f: Any) -> None:
    global _connector
    _connector = f


class BaseRotatingHandler(logging.FileHandler):
    namer: Any = None
    rotator: Any = None

    def __init__(self, filename: Any, mode: Any, encoding: Any = None, delay: Any = False, errors: Any = None):
        logging.FileHandler.__init__(self, filename, mode, encoding, delay, errors)

    def shouldRollover(self, record: Any) -> Any:
        return False

    def doRollover(self) -> None:
        pass

    def emit(self, record: Any) -> None:
        try:
            if self.shouldRollover(record):
                self.doRollover()
            logging.FileHandler.emit(self, record)
        except Exception:
            self.handleError(record)

    def rotation_filename(self, default_name: Any) -> Any:
        f: Any = self.namer
        if callable(f):
            return f(default_name)
        return default_name

    def rotate(self, source: Any, dest: Any) -> None:
        f: Any = self.rotator
        if callable(f):
            f(source, dest)
        elif os.path.exists(source):
            os.rename(source, dest)


class RotatingFileHandler(BaseRotatingHandler):
    def __init__(self, filename: Any, mode: Any = "a", maxBytes: Any = 0, backupCount: Any = 0,
                 encoding: Any = None, delay: Any = False, errors: Any = None):
        if maxBytes > 0:
            mode = "a"          # a file opened with "w" would lose what the last run wrote
        BaseRotatingHandler.__init__(self, filename, mode, encoding, delay, errors)
        self.maxBytes: Any = maxBytes
        self.backupCount: Any = backupCount

    def doRollover(self) -> None:
        if self.stream:
            self.stream.close()
            self.stream = None
        if self.backupCount > 0:
            i = int(self.backupCount) - 1
            while i > 0:
                src = self.rotation_filename("%s.%d" % (self.baseFilename, i))
                dst = self.rotation_filename("%s.%d" % (self.baseFilename, i + 1))
                if os.path.exists(src):
                    if os.path.exists(dst):
                        os.remove(dst)
                    os.rename(src, dst)
                i -= 1
            dst = self.rotation_filename(self.baseFilename + ".1")
            if os.path.exists(dst):
                os.remove(dst)
            self.rotate(self.baseFilename, dst)
        if not self.delay:
            self.stream = self._open()

    def shouldRollover(self, record: Any) -> Any:
        if self.stream is None:
            self.stream = self._open()
        if self.maxBytes <= 0:
            return False
        pos = self.stream.tell()
        if not pos:
            return False        # one record longer than the limit still goes somewhere
        if pos + len(self.format(record) + "\n") < self.maxBytes:
            return False
        return not os.path.exists(self.baseFilename) or os.path.isfile(self.baseFilename)


class TimedRotatingFileHandler(BaseRotatingHandler):
    def __init__(self, filename: Any, when: Any = "h", interval: Any = 1, backupCount: Any = 0,
                 encoding: Any = None, delay: Any = False, utc: Any = False, atTime: Any = None,
                 errors: Any = None):
        BaseRotatingHandler.__init__(self, filename, "a", encoding, delay, errors)
        self.when: Any = when.upper()
        self.backupCount: Any = backupCount
        self.utc: Any = utc
        self.atTime: Any = atTime
        self.dayOfWeek: Any = None
        w = self.when
        day = r"(?<!\d)\d{4}-\d{2}-\d{2}"
        if w == "S":
            unit, suffix, match = 1, "%Y-%m-%d_%H-%M-%S", day + r"_\d{2}-\d{2}-\d{2}(?!\d)"
        elif w == "M":
            unit, suffix, match = 60, "%Y-%m-%d_%H-%M", day + r"_\d{2}-\d{2}(?!\d)"
        elif w == "H":
            unit, suffix, match = 3600, "%Y-%m-%d_%H", day + r"_\d{2}(?!\d)"
        elif w == "D" or w == "MIDNIGHT":
            unit, suffix, match = 86400, "%Y-%m-%d", day + r"(?!\d)"
        elif w.startswith("W"):
            if len(w) != 2:
                raise ValueError("You must specify a day for weekly rollover from 0 to 6 (0 is Monday): %s" % w)
            if w[1] < "0" or w[1] > "6":
                raise ValueError("Invalid day specified for weekly rollover: %s" % w)
            self.dayOfWeek = int(w[1])
            unit, suffix, match = 7 * 86400, "%Y-%m-%d", day + r"(?!\d)"
        else:
            raise ValueError("Invalid rollover interval specified: %s" % w)
        self.suffix: Any = suffix
        self.extMatch: Any = re.compile(match)
        self.interval: Any = unit * interval
        # an existing file counts from when it was last written
        if os.path.exists(self.baseFilename):
            t = int(os.stat(self.baseFilename).st_mtime)
        else:
            t = int(time.time())
        self.rolloverAt: Any = self.computeRollover(t)

    def _tm(self, t: Any) -> Any:
        return time.gmtime(t) if self.utc else time.localtime(t)

    def computeRollover(self, currentTime: Any) -> Any:
        result: Any = currentTime + self.interval
        weekly = self.when.startswith("W")
        if self.when != "MIDNIGHT" and not weekly:
            return result
        t = self._tm(currentTime)
        now = (t[3] * 60 + t[4]) * 60 + t[5]
        at = 86400
        if self.atTime is not None:
            at = (self.atTime.hour * 60 + self.atTime.minute) * 60 + self.atTime.second
        wait = at - now
        weekday = t[6]
        if wait <= 0:
            wait += 86400
            weekday = (weekday + 1) % 7
        result = currentTime + wait
        if weekly:
            if weekday != self.dayOfWeek:
                result += ((self.dayOfWeek - weekday) % 7) * 86400
            result += self.interval - 7 * 86400
        else:
            result += self.interval - 86400
        if not self.utc:
            result += self._shift(currentTime, result)
        return result

    def _shift(self, a: Any, b: Any) -> int:
        """What to add when summer time starts or ends between a and b."""
        was = time.localtime(a)[8]
        will = time.localtime(b)[8]
        if was == will:
            return 0
        if was:
            return 3600
        return -3600 if time.localtime(b - 3600)[8] else 0

    def shouldRollover(self, record: Any) -> Any:
        t = int(time.time())
        if t < self.rolloverAt:
            return False
        if os.path.exists(self.baseFilename) and not os.path.isfile(self.baseFilename):
            self.rolloverAt = self.computeRollover(t)
            return False
        return True

    def getFilesToDelete(self) -> Any:
        folder, base = os.path.split(self.baseFilename)
        found: Any = []
        custom = self.namer is not None
        for name in os.listdir(folder):
            if not custom:
                if name.startswith(base + ".") and self.extMatch.fullmatch(name[len(base) + 1:]):
                    found.append(os.path.join(folder, name))
                continue
            m = self.extMatch.search(name)
            while m:
                stamp = m[0]
                if os.path.basename(self.rotation_filename(self.baseFilename + "." + stamp)) == name:
                    found.append(os.path.join(folder, name))
                    break
                m = self.extMatch.search(name, m.start() + 1)
        if len(found) < self.backupCount:
            return []
        if custom:
            found.sort(key=os.path.getmtime)
        else:
            found.sort()
        return found[:len(found) - self.backupCount]

    def doRollover(self) -> None:
        now = int(time.time())
        t = self.rolloverAt - self.interval
        tm = self._tm(t)
        if not self.utc:
            is_dst = time.localtime(now)[8]
            if is_dst != tm[8]:
                tm = time.localtime(t + (3600 if is_dst else -3600))
        dest = self.rotation_filename(self.baseFilename + "." + time.strftime(self.suffix, tm))
        if os.path.exists(dest):
            return              # this period was rolled over already
        if self.stream:
            self.stream.close()
            self.stream = None
        self.rotate(self.baseFilename, dest)
        if self.backupCount > 0:
            for name in self.getFilesToDelete():
                os.remove(name)
        if not self.delay:
            self.stream = self._open()
        nxt = self.computeRollover(now)
        while nxt <= now:
            nxt += self.interval
        self.rolloverAt = nxt


class WatchedFileHandler(logging.FileHandler):
    def __init__(self, filename: Any, mode: Any = "a", encoding: Any = None, delay: Any = False, errors: Any = None):
        logging.FileHandler.__init__(self, filename, mode, encoding, delay, errors)
        self.dev: Any = -1
        self.ino: Any = -1
        self._note()

    def _note(self) -> None:
        if self.stream:
            st = os.fstat(self.stream.fileno())
            self.dev = st.st_dev
            self.ino = st.st_ino

    def reopenIfNeeded(self) -> None:
        if self.stream is None:
            return
        same = False
        try:
            st = os.stat(self.baseFilename)
            same = st.st_dev == self.dev and st.st_ino == self.ino
        except FileNotFoundError:
            pass
        if not same:
            self.stream.flush()
            self.stream.close()
            self.stream = None
            self.stream = self._open()
            self._note()

    def emit(self, record: Any) -> None:
        self.reopenIfNeeded()
        logging.FileHandler.emit(self, record)


class SocketHandler(logging.Handler):
    def __init__(self, host: Any, port: Any):
        logging.Handler.__init__(self)
        self.host: Any = host
        self.port: Any = port
        self.address: Any = host if port is None else (host, port)
        self.sock: Any = None
        self.closeOnError: Any = False
        self.retryTime: Any = None
        self.retryStart: Any = 1.0
        self.retryMax: Any = 30.0
        self.retryFactor: Any = 2.0
        self.retryPeriod: Any = 1.0

    def makeSocket(self, timeout: Any = 1) -> Any:
        if self.port is not None:
            return socket.create_connection(self.address, timeout=timeout)
        s = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
        s.settimeout(timeout)
        try:
            s.connect(self.address)
        except OSError:
            s.close()
            raise
        return s

    def createSocket(self) -> None:
        now = time.time()
        if self.retryTime is not None and now < self.retryTime:
            return
        try:
            self.sock = self.makeSocket()
            self.retryTime = None
        except OSError:
            if self.retryTime is None:
                self.retryPeriod = self.retryStart
            else:
                self.retryPeriod = min(self.retryPeriod * self.retryFactor, self.retryMax)
            self.retryTime = now + self.retryPeriod

    def send(self, s: Any) -> None:
        if self.sock is None:
            self.createSocket()
        if self.sock:
            try:
                self.sock.sendall(s)
            except OSError:
                self.sock.close()
                self.sock = None

    def makePickle(self, record: Any) -> Any:
        if record.exc_info:
            self.format(record)     # leaves the traceback's text in exc_text
        d = dict(record.__dict__)
        d["msg"] = record.getMessage()
        d["args"] = None
        d["exc_info"] = None
        d.pop("message", None)
        s = pickle.dumps(d, 1)
        return struct.pack(">L", len(s)) + s

    def handleError(self, record: Any) -> None:
        if self.closeOnError and self.sock:
            self.sock.close()
            self.sock = None
        else:
            logging.Handler.handleError(self, record)

    def emit(self, record: Any) -> None:
        try:
            self.send(self.makePickle(record))
        except Exception:
            self.handleError(record)

    def close(self) -> None:
        self.acquire()
        try:
            s = self.sock
            if s:
                self.sock = None
                s.close()
            logging.Handler.close(self)
        finally:
            self.release()


class DatagramHandler(SocketHandler):
    def __init__(self, host: Any, port: Any):
        SocketHandler.__init__(self, host, port)
        self.closeOnError = False

    def makeSocket(self, timeout: Any = 1) -> Any:
        family = socket.AF_UNIX if self.port is None else socket.AF_INET
        return socket.socket(family, socket.SOCK_DGRAM)

    def send(self, s: Any) -> None:
        if self.sock is None:
            self.createSocket()
        self.sock.sendto(s, self.address)


class SysLogHandler(logging.Handler):
    LOG_EMERG = 0
    LOG_ALERT = 1
    LOG_CRIT = 2
    LOG_ERR = 3
    LOG_WARNING = 4
    LOG_NOTICE = 5
    LOG_INFO = 6
    LOG_DEBUG = 7
    LOG_KERN = 0
    LOG_USER = 1
    LOG_MAIL = 2
    LOG_DAEMON = 3
    LOG_AUTH = 4
    LOG_SYSLOG = 5
    LOG_LPR = 6
    LOG_NEWS = 7
    LOG_UUCP = 8
    LOG_CRON = 9
    LOG_AUTHPRIV = 10
    LOG_FTP = 11
    LOG_NTP = 12
    LOG_SECURITY = 13
    LOG_CONSOLE = 14
    LOG_SOLCRON = 15
    LOG_LOCAL0 = 16
    LOG_LOCAL1 = 17
    LOG_LOCAL2 = 18
    LOG_LOCAL3 = 19
    LOG_LOCAL4 = 20
    LOG_LOCAL5 = 21
    LOG_LOCAL6 = 22
    LOG_LOCAL7 = 23
    priority_names = {"alert": 1, "crit": 2, "critical": 2, "debug": 7, "emerg": 0, "err": 3, "error": 3,
                      "info": 6, "notice": 5, "panic": 0, "warn": 4, "warning": 4}
    facility_names = {"auth": 4, "authpriv": 10, "console": 14, "cron": 9, "daemon": 3, "ftp": 11, "kern": 0,
                      "lpr": 6, "mail": 2, "news": 7, "ntp": 12, "security": 13, "solaris-cron": 15,
                      "syslog": 5, "user": 1, "uucp": 8, "local0": 16, "local1": 17, "local2": 18,
                      "local3": 19, "local4": 20, "local5": 21, "local6": 22, "local7": 23}
    priority_map = {"DEBUG": "debug", "INFO": "info", "WARNING": "warning", "ERROR": "error",
                    "CRITICAL": "critical"}
    ident = ""
    append_nul = True

    def __init__(self, address: Any = ("localhost", SYSLOG_UDP_PORT), facility: Any = 1, socktype: Any = None,
                 timeout: Any = None):
        logging.Handler.__init__(self)
        self.address: Any = address
        self.facility: Any = facility
        self.socktype: Any = socktype
        self.timeout: Any = timeout
        self.socket: Any = None
        self.unixsocket: Any = isinstance(address, str)
        self.createSocket()

    def _connect_unixsocket(self, address: Any) -> None:
        kinds = [socket.SOCK_DGRAM, socket.SOCK_STREAM] if self.socktype is None else [self.socktype]
        for n, kind in enumerate(kinds):
            s = socket.socket(socket.AF_UNIX, kind)
            try:
                s.connect(address)
                self.socket = s
                self.socktype = kind
                return
            except OSError:
                s.close()
                if n == len(kinds) - 1:
                    raise

    def createSocket(self) -> None:
        if self.unixsocket:
            try:
                self._connect_unixsocket(self.address)
            except OSError:
                pass            # a syslog that is not there yet; emit tries again
            return
        if self.socktype is None:
            self.socktype = socket.SOCK_DGRAM
        host, port = self.address
        err: Any = None
        for family, kind, proto, _name, where in socket.getaddrinfo(host, port, 0, self.socktype):
            s = socket.socket(family, kind, proto)
            try:
                if self.timeout:
                    s.settimeout(self.timeout)
                if kind == socket.SOCK_STREAM:
                    s.connect(where)
                self.socket = s
                self.socktype = kind
                return
            except OSError as e:
                err = e
                s.close()
        if err is None:
            raise OSError("getaddrinfo returns an empty list")
        raise err

    def encodePriority(self, facility: Any, priority: Any) -> Any:
        if isinstance(facility, str):
            facility = self.facility_names[facility]
        if isinstance(priority, str):
            priority = self.priority_names[priority]
        return (facility << 3) | priority

    def mapPriority(self, levelName: Any) -> Any:
        return self.priority_map.get(levelName, "warning")

    def emit(self, record: Any) -> None:
        try:
            text = self.format(record)
            if self.ident:
                text = self.ident + text
            if self.append_nul:
                text += "\000"
            data = ("<%d>" % self.encodePriority(self.facility, self.mapPriority(record.levelname)) + text).encode("utf-8")
            if not self.socket:
                self.createSocket()
            if self.unixsocket:
                try:
                    self.socket.send(data)
                except OSError:
                    self.socket.close()
                    self._connect_unixsocket(self.address)
                    self.socket.send(data)
            elif self.socktype == socket.SOCK_DGRAM:
                self.socket.sendto(data, self.address)
            else:
                self.socket.sendall(data)
        except Exception:
            self.handleError(record)

    def close(self) -> None:
        self.acquire()
        try:
            s = self.socket
            if s:
                self.socket = None
                s.close()
            logging.Handler.close(self)
        finally:
            self.release()


class SMTPHandler(logging.Handler):
    def __init__(self, mailhost: Any, fromaddr: Any, toaddrs: Any, subject: Any, credentials: Any = None,
                 secure: Any = None, timeout: Any = 5.0):
        logging.Handler.__init__(self)
        self.mailhost: Any = mailhost
        self.mailport: Any = None
        if isinstance(mailhost, (list, tuple)):
            self.mailhost = mailhost[0]
            self.mailport = mailhost[1]
        self.username: Any = None
        self.password: Any = None
        if isinstance(credentials, (list, tuple)):
            self.username = credentials[0]
            self.password = credentials[1]
        self.fromaddr: Any = fromaddr
        self.toaddrs: Any = [toaddrs] if isinstance(toaddrs, str) else toaddrs
        self.subject: Any = subject
        self.secure: Any = secure
        self.timeout: Any = timeout

    def getSubject(self, record: Any) -> Any:
        return self.subject

    def emit(self, record: Any) -> None:
        try:
            f: Any = _mailer
            f(self, record)
        except Exception:
            self.handleError(record)


class NTEventLogHandler(logging.Handler):
    def __init__(self, appname: Any, dllname: Any = None, logtype: Any = "Application"):
        logging.Handler.__init__(self)
        print("The Python Win32 extensions for NT (service, event logging) appear not to be available.")

    def emit(self, record: Any) -> None:
        pass


class HTTPHandler(logging.Handler):
    def __init__(self, host: Any, url: Any, method: Any = "GET", secure: Any = False, credentials: Any = None,
                 context: Any = None):
        logging.Handler.__init__(self)
        method = method.upper()
        if method not in ("GET", "POST"):
            raise ValueError("method must be GET or POST")
        if not secure and context is not None:
            raise ValueError("context parameter only makes sense with secure=True")
        if secure:
            raise NotImplementedError("HTTPHandler: secure=True is not supported by this build")
        self.host: Any = host
        self.url: Any = url
        self.method: Any = method
        self.secure: Any = secure
        self.credentials: Any = credentials
        self.context: Any = context

    def mapLogRecord(self, record: Any) -> Any:
        return record.__dict__

    def getConnection(self, host: Any, secure: Any) -> Any:
        f: Any = _connector
        return f(host)

    def emit(self, record: Any) -> None:
        try:
            import urllib.parse
            h: Any = self.getConnection(self.host, self.secure)
            url = self.url
            data = urllib.parse.urlencode(self.mapLogRecord(record))
            if self.method == "GET":
                url += ("&" if "?" in url else "?") + data
            h.putrequest(self.method, url)
            if self.method == "POST":
                h.putheader("Content-type", "application/x-www-form-urlencoded")
                h.putheader("Content-length", str(len(data)))
            if self.credentials:
                import base64
                pair = "%s:%s" % (self.credentials[0], self.credentials[1])
                h.putheader("Authorization", "Basic " + base64.b64encode(pair.encode("utf-8")).strip().decode("ascii"))
            h.endheaders()
            if self.method == "POST":
                h.send(data.encode("utf-8"))
            h.getresponse()
        except Exception:
            self.handleError(record)


class BufferingHandler(logging.Handler):
    def __init__(self, capacity: Any):
        logging.Handler.__init__(self)
        self.capacity: Any = capacity
        self.buffer: Any = []

    def shouldFlush(self, record: Any) -> Any:
        return len(self.buffer) >= self.capacity

    def emit(self, record: Any) -> None:
        self.buffer.append(record)
        if self.shouldFlush(record):
            self.flush()

    def flush(self) -> None:
        self.acquire()
        try:
            self.buffer.clear()
        finally:
            self.release()

    def close(self) -> None:
        try:
            self.flush()
        finally:
            logging.Handler.close(self)


class MemoryHandler(BufferingHandler):
    def __init__(self, capacity: Any, flushLevel: Any = logging.ERROR, target: Any = None, flushOnClose: Any = True):
        BufferingHandler.__init__(self, capacity)
        self.flushLevel: Any = flushLevel
        self.target: Any = target
        self.flushOnClose: Any = flushOnClose

    def shouldFlush(self, record: Any) -> Any:
        return len(self.buffer) >= self.capacity or record.levelno >= self.flushLevel

    def setTarget(self, target: Any) -> None:
        self.target = target

    def flush(self) -> None:
        self.acquire()
        try:
            t: Any = self.target
            if t:
                for record in self.buffer:
                    t.handle(record)
                self.buffer.clear()
        finally:
            self.release()

    def close(self) -> None:
        try:
            if self.flushOnClose:
                self.flush()
        finally:
            self.target = None
            BufferingHandler.close(self)


class QueueHandler(logging.Handler):
    def __init__(self, queue: Any):
        logging.Handler.__init__(self)
        self.queue: Any = queue
        self.listener: Any = None

    def enqueue(self, record: Any) -> None:
        self.queue.put_nowait(record)

    def prepare(self, record: Any) -> Any:
        # formatted here, so that nothing in it needs this thread or process
        text = self.format(record)
        r = copy.copy(record)
        r.message = text
        r.msg = text
        r.args = None
        r.exc_info = None
        r.exc_text = None
        r.stack_info = None
        return r

    def emit(self, record: Any) -> None:
        try:
            self.enqueue(self.prepare(record))
        except Exception:
            self.handleError(record)


class QueueListener:
    _sentinel: Any = None

    def __init__(self, queue: Any, *handlers: Any, respect_handler_level: Any = False):
        self.queue: Any = queue
        self.handlers: Any = handlers
        self.respect_handler_level: Any = respect_handler_level
        self._thread: Any = None

    def __enter__(self) -> Any:
        self.start()
        return self

    def __exit__(self, a: Any, b: Any, c: Any) -> None:
        self.stop()

    def dequeue(self, block: Any) -> Any:
        return self.queue.get(block)

    def start(self) -> None:
        if self._thread is not None:
            raise RuntimeError("Listener already started")
        t: Any = pythreading()
        self._thread = t.start(self._monitor)

    def prepare(self, record: Any) -> Any:
        return record

    def handle(self, record: Any) -> None:
        record = self.prepare(record)
        for h in self.handlers:
            if not self.respect_handler_level or record.levelno >= h.level:
                h.handle(record)

    def _monitor(self) -> None:
        q: Any = self.queue
        counts = hasattr(q, "task_done")
        while True:
            record: Any = self.dequeue(True)
            if record is None:
                if counts:
                    q.task_done()
                break
            self.handle(record)
            if counts:
                q.task_done()

    def enqueue_sentinel(self) -> None:
        self.queue.put_nowait(self._sentinel)

    def stop(self) -> None:
        if self._thread:
            self.enqueue_sentinel()
            self._thread.join()
            self._thread = None
