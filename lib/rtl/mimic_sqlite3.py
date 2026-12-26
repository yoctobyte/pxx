# SPDX-License-Identifier: 0BSD
# Python's `sqlite3`: the DB-API over the system's libsqlite3, which
# mimic__pxxsqlite.pas calls. A connection may be used from another thread, as
# with check_same_thread=False: which thread made it is not checked. A file that
# names detect_types, Date or the like gets _pxxsqltypes, this and the dates.
from typing import Any

import _pxxsqlite as _c
from _pxxsqlite import TSqBackup, TSqBlob, TSqDb, TSqStmt

apilevel = "2.0"
paramstyle = "qmark"
threadsafety = 3
sqlite_version = _c.sq_version()
sqlite_version_info = tuple([int(x) for x in sqlite_version.split(".")])

SQLITE_ABORT = 4
SQLITE_ABORT_ROLLBACK = 516
SQLITE_ALTER_TABLE = 26
SQLITE_ANALYZE = 28
SQLITE_ATTACH = 24
SQLITE_AUTH = 23
SQLITE_AUTH_USER = 279
SQLITE_BUSY = 5
SQLITE_BUSY_RECOVERY = 261
SQLITE_BUSY_SNAPSHOT = 517
SQLITE_BUSY_TIMEOUT = 773
SQLITE_CANTOPEN = 14
SQLITE_CANTOPEN_CONVPATH = 1038
SQLITE_CANTOPEN_DIRTYWAL = 1294
SQLITE_CANTOPEN_FULLPATH = 782
SQLITE_CANTOPEN_ISDIR = 526
SQLITE_CANTOPEN_NOTEMPDIR = 270
SQLITE_CANTOPEN_SYMLINK = 1550
SQLITE_CONSTRAINT = 19
SQLITE_CONSTRAINT_CHECK = 275
SQLITE_CONSTRAINT_COMMITHOOK = 531
SQLITE_CONSTRAINT_FOREIGNKEY = 787
SQLITE_CONSTRAINT_FUNCTION = 1043
SQLITE_CONSTRAINT_NOTNULL = 1299
SQLITE_CONSTRAINT_PINNED = 2835
SQLITE_CONSTRAINT_PRIMARYKEY = 1555
SQLITE_CONSTRAINT_ROWID = 2579
SQLITE_CONSTRAINT_TRIGGER = 1811
SQLITE_CONSTRAINT_UNIQUE = 2067
SQLITE_CONSTRAINT_VTAB = 2323
SQLITE_CORRUPT = 11
SQLITE_CORRUPT_INDEX = 779
SQLITE_CORRUPT_SEQUENCE = 523
SQLITE_CORRUPT_VTAB = 267
SQLITE_CREATE_INDEX = 1
SQLITE_CREATE_TABLE = 2
SQLITE_CREATE_TEMP_INDEX = 3
SQLITE_CREATE_TEMP_TABLE = 4
SQLITE_CREATE_TEMP_TRIGGER = 5
SQLITE_CREATE_TEMP_VIEW = 6
SQLITE_CREATE_TRIGGER = 7
SQLITE_CREATE_VIEW = 8
SQLITE_CREATE_VTABLE = 29
SQLITE_DBCONFIG_DEFENSIVE = 1010
SQLITE_DBCONFIG_DQS_DDL = 1014
SQLITE_DBCONFIG_DQS_DML = 1013
SQLITE_DBCONFIG_ENABLE_FKEY = 1002
SQLITE_DBCONFIG_ENABLE_FTS3_TOKENIZER = 1004
SQLITE_DBCONFIG_ENABLE_LOAD_EXTENSION = 1005
SQLITE_DBCONFIG_ENABLE_QPSG = 1007
SQLITE_DBCONFIG_ENABLE_TRIGGER = 1003
SQLITE_DBCONFIG_ENABLE_VIEW = 1015
SQLITE_DBCONFIG_LEGACY_ALTER_TABLE = 1012
SQLITE_DBCONFIG_LEGACY_FILE_FORMAT = 1016
SQLITE_DBCONFIG_NO_CKPT_ON_CLOSE = 1006
SQLITE_DBCONFIG_RESET_DATABASE = 1009
SQLITE_DBCONFIG_TRIGGER_EQP = 1008
SQLITE_DBCONFIG_TRUSTED_SCHEMA = 1017
SQLITE_DBCONFIG_WRITABLE_SCHEMA = 1011
SQLITE_DELETE = 9
SQLITE_DENY = 1
SQLITE_DETACH = 25
SQLITE_DONE = 101
SQLITE_DROP_INDEX = 10
SQLITE_DROP_TABLE = 11
SQLITE_DROP_TEMP_INDEX = 12
SQLITE_DROP_TEMP_TABLE = 13
SQLITE_DROP_TEMP_TRIGGER = 14
SQLITE_DROP_TEMP_VIEW = 15
SQLITE_DROP_TRIGGER = 16
SQLITE_DROP_VIEW = 17
SQLITE_DROP_VTABLE = 30
SQLITE_EMPTY = 16
SQLITE_ERROR = 1
SQLITE_ERROR_MISSING_COLLSEQ = 257
SQLITE_ERROR_RETRY = 513
SQLITE_ERROR_SNAPSHOT = 769
SQLITE_FORMAT = 24
SQLITE_FULL = 13
SQLITE_FUNCTION = 31
SQLITE_IGNORE = 2
SQLITE_INSERT = 18
SQLITE_INTERNAL = 2
SQLITE_INTERRUPT = 9
SQLITE_IOERR = 10
SQLITE_IOERR_ACCESS = 3338
SQLITE_IOERR_AUTH = 7178
SQLITE_IOERR_BEGIN_ATOMIC = 7434
SQLITE_IOERR_BLOCKED = 2826
SQLITE_IOERR_CHECKRESERVEDLOCK = 3594
SQLITE_IOERR_CLOSE = 4106
SQLITE_IOERR_COMMIT_ATOMIC = 7690
SQLITE_IOERR_CONVPATH = 6666
SQLITE_IOERR_CORRUPTFS = 8458
SQLITE_IOERR_DATA = 8202
SQLITE_IOERR_DELETE = 2570
SQLITE_IOERR_DELETE_NOENT = 5898
SQLITE_IOERR_DIR_CLOSE = 4362
SQLITE_IOERR_DIR_FSYNC = 1290
SQLITE_IOERR_FSTAT = 1802
SQLITE_IOERR_FSYNC = 1034
SQLITE_IOERR_GETTEMPPATH = 6410
SQLITE_IOERR_LOCK = 3850
SQLITE_IOERR_MMAP = 6154
SQLITE_IOERR_NOMEM = 3082
SQLITE_IOERR_RDLOCK = 2314
SQLITE_IOERR_READ = 266
SQLITE_IOERR_ROLLBACK_ATOMIC = 7946
SQLITE_IOERR_SEEK = 5642
SQLITE_IOERR_SHMLOCK = 5130
SQLITE_IOERR_SHMMAP = 5386
SQLITE_IOERR_SHMOPEN = 4618
SQLITE_IOERR_SHMSIZE = 4874
SQLITE_IOERR_SHORT_READ = 522
SQLITE_IOERR_TRUNCATE = 1546
SQLITE_IOERR_UNLOCK = 2058
SQLITE_IOERR_VNODE = 6922
SQLITE_IOERR_WRITE = 778
SQLITE_LIMIT_ATTACHED = 7
SQLITE_LIMIT_COLUMN = 2
SQLITE_LIMIT_COMPOUND_SELECT = 4
SQLITE_LIMIT_EXPR_DEPTH = 3
SQLITE_LIMIT_FUNCTION_ARG = 6
SQLITE_LIMIT_LENGTH = 0
SQLITE_LIMIT_LIKE_PATTERN_LENGTH = 8
SQLITE_LIMIT_SQL_LENGTH = 1
SQLITE_LIMIT_TRIGGER_DEPTH = 10
SQLITE_LIMIT_VARIABLE_NUMBER = 9
SQLITE_LIMIT_VDBE_OP = 5
SQLITE_LIMIT_WORKER_THREADS = 11
SQLITE_LOCKED = 6
SQLITE_LOCKED_SHAREDCACHE = 262
SQLITE_LOCKED_VTAB = 518
SQLITE_MISMATCH = 20
SQLITE_MISUSE = 21
SQLITE_NOLFS = 22
SQLITE_NOMEM = 7
SQLITE_NOTADB = 26
SQLITE_NOTFOUND = 12
SQLITE_NOTICE = 27
SQLITE_NOTICE_RECOVER_ROLLBACK = 539
SQLITE_NOTICE_RECOVER_WAL = 283
SQLITE_OK = 0
SQLITE_OK_LOAD_PERMANENTLY = 256
SQLITE_OK_SYMLINK = 512
SQLITE_PERM = 3
SQLITE_PRAGMA = 19
SQLITE_PROTOCOL = 15
SQLITE_RANGE = 25
SQLITE_READ = 20
SQLITE_READONLY = 8
SQLITE_READONLY_CANTINIT = 1288
SQLITE_READONLY_CANTLOCK = 520
SQLITE_READONLY_DBMOVED = 1032
SQLITE_READONLY_DIRECTORY = 1544
SQLITE_READONLY_RECOVERY = 264
SQLITE_READONLY_ROLLBACK = 776
SQLITE_RECURSIVE = 33
SQLITE_REINDEX = 27
SQLITE_ROW = 100
SQLITE_SAVEPOINT = 32
SQLITE_SCHEMA = 17
SQLITE_SELECT = 21
SQLITE_TOOBIG = 18
SQLITE_TRANSACTION = 22
SQLITE_UPDATE = 23
SQLITE_WARNING = 28
SQLITE_WARNING_AUTOINDEX = 284
SQLITE_OPEN_READWRITE = 2
SQLITE_OPEN_CREATE = 4
SQLITE_OPEN_URI = 64
SQLITE_DETERMINISTIC = 2048

PARSE_DECLTYPES = 1
PARSE_COLNAMES = 2
LEGACY_TRANSACTION_CONTROL = -1

Binary = memoryview


class Warning(Exception):
    pass


class Error(Exception):
    pass


class InterfaceError(Error):
    pass


class DatabaseError(Error):
    pass


class InternalError(DatabaseError):
    pass


class OperationalError(DatabaseError):
    pass


class ProgrammingError(DatabaseError):
    pass


class IntegrityError(DatabaseError):
    pass


class DataError(DatabaseError):
    pass


class NotSupportedError(DatabaseError):
    pass


class PrepareProtocol:
    pass


# the names of the errors, each between a blank and its number
_ERROR_NAMES = (" ERROR=1 INTERNAL=2 PERM=3 ABORT=4 BUSY=5 LOCKED=6 NOMEM=7 READONLY=8 INTERRUPT=9 IOERR=10 CORRUPT=11 "
                "NOTFOUND=12 FULL=13 CANTOPEN=14 PROTOCOL=15 EMPTY=16 SCHEMA=17 TOOBIG=18 CONSTRAINT=19 MISMATCH=20 "
                "MISUSE=21 NOLFS=22 AUTH=23 FORMAT=24 RANGE=25 NOTADB=26 NOTICE=27 WARNING=28 OK_LOAD_PERMANENTLY=256 "
                "ERROR_MISSING_COLLSEQ=257 BUSY_RECOVERY=261 LOCKED_SHAREDCACHE=262 READONLY_RECOVERY=264 IOERR_READ=266 "
                "CORRUPT_VTAB=267 CANTOPEN_NOTEMPDIR=270 CONSTRAINT_CHECK=275 AUTH_USER=279 NOTICE_RECOVER_WAL=283 "
                "WARNING_AUTOINDEX=284 OK_SYMLINK=512 ERROR_RETRY=513 ABORT_ROLLBACK=516 BUSY_SNAPSHOT=517 "
                "LOCKED_VTAB=518 READONLY_CANTLOCK=520 IOERR_SHORT_READ=522 CORRUPT_SEQUENCE=523 CANTOPEN_ISDIR=526 "
                "CONSTRAINT_COMMITHOOK=531 NOTICE_RECOVER_ROLLBACK=539 ERROR_SNAPSHOT=769 BUSY_TIMEOUT=773 "
                "READONLY_ROLLBACK=776 IOERR_WRITE=778 CORRUPT_INDEX=779 CANTOPEN_FULLPATH=782 CONSTRAINT_FOREIGNKEY=787 "
                "READONLY_DBMOVED=1032 IOERR_FSYNC=1034 CANTOPEN_CONVPATH=1038 CONSTRAINT_FUNCTION=1043 "
                "READONLY_CANTINIT=1288 IOERR_DIR_FSYNC=1290 CANTOPEN_DIRTYWAL=1294 CONSTRAINT_NOTNULL=1299 "
                "READONLY_DIRECTORY=1544 IOERR_TRUNCATE=1546 CANTOPEN_SYMLINK=1550 CONSTRAINT_PRIMARYKEY=1555 "
                "IOERR_FSTAT=1802 CONSTRAINT_TRIGGER=1811 IOERR_UNLOCK=2058 CONSTRAINT_UNIQUE=2067 IOERR_RDLOCK=2314 "
                "CONSTRAINT_VTAB=2323 IOERR_DELETE=2570 CONSTRAINT_ROWID=2579 IOERR_BLOCKED=2826 CONSTRAINT_PINNED=2835 "
                "IOERR_NOMEM=3082 IOERR_ACCESS=3338 IOERR_CHECKRESERVEDLOCK=3594 IOERR_LOCK=3850 IOERR_CLOSE=4106 "
                "IOERR_DIR_CLOSE=4362 IOERR_SHMOPEN=4618 IOERR_SHMSIZE=4874 IOERR_SHMLOCK=5130 IOERR_SHMMAP=5386 "
                "IOERR_SEEK=5642 IOERR_DELETE_NOENT=5898 IOERR_MMAP=6154 IOERR_GETTEMPPATH=6410 IOERR_CONVPATH=6666 "
                "IOERR_VNODE=6922 IOERR_AUTH=7178 IOERR_BEGIN_ATOMIC=7434 IOERR_COMMIT_ATOMIC=7690 "
                "IOERR_ROLLBACK_ATOMIC=7946 IOERR_DATA=8202 IOERR_CORRUPTFS=8458 ")


def _error(code: int, message: str) -> Any:
    """The exception for one of sqlite's own errors."""
    kind = code & 255
    e: Any
    if kind in (2, 12):
        e = InternalError(message)
    elif kind in (1, 3, 4, 5, 6, 8, 9, 10, 13, 14, 15, 16, 17):
        e = OperationalError(message)
    elif kind == 18:
        e = DataError(message)
    elif kind in (19, 20):
        e = IntegrityError(message)
    elif kind in (21, 25):
        e = InterfaceError(message)
    else:
        e = DatabaseError(message)
    e.sqlite_errorcode = code
    at = _ERROR_NAMES.find("=%d " % code)
    if at < 0:
        at = _ERROR_NAMES.find("=%d " % kind)
    e.sqlite_errorname = "SQLITE_" + _ERROR_NAMES[_ERROR_NAMES.rfind(" ", 0, at) + 1:at]
    return e


# ---- values

_adapters: dict = {}
converters: dict = {}


def register_adapter(type: Any, adapter: Any, /) -> None:
    _adapters[type] = adapter


def register_converter(typename: str, converter: Any, /) -> None:
    converters[typename.upper()] = converter


def _adapt(value: Any) -> Any:
    """[what value is to sqlite], or None when nothing says."""
    f: Any = _adapters.get(type(value))
    if f is not None:
        return [f(value)]
    for kind in type(value).__mro__:
        if kind.__module__ == "datetime":
            if kind.__name__ == "datetime":
                return [value.isoformat(" ")]
            if kind.__name__ == "date":
                return [value.isoformat()]
    if hasattr(value, "__conform__"):
        v = value.__conform__(PrepareProtocol)
        if v is not None:
            return [v]
    return None


def adapt(value: Any, proto: Any = PrepareProtocol, alt: Any = None, /) -> Any:
    found: Any = _adapt(value)
    if found is not None:
        return found[0]
    if alt is not None:
        return alt
    raise ProgrammingError("can't adapt")


def complete_statement(statement: str) -> bool:
    return _c.sq_complete(statement)


def enable_callback_tracebacks(enable: bool, /) -> None:
    global _tracebacks
    _tracebacks = bool(enable)


_tracebacks: bool = False


def _tell(e: Any) -> None:
    if _tracebacks:
        import sys
        print(type(e).__name__ + ": " + str(e), file=sys.stderr)


def _skip(sql: str) -> int:
    """Where the statement starts: behind blanks and comments."""
    i = 0
    n = len(sql)
    while i < n:
        c = sql[i]
        if c in " \t\f\n\r":
            i += 1
        elif sql.startswith("--", i):
            i = sql.find("\n", i)
            if i < 0:
                return n
        elif sql.startswith("/*", i):
            i = sql.find("*/", i + 2)
            if i < 0:
                return n
            i += 2
        else:
            break
    return i


class Row:
    """A row that also knows its columns' names, whatever their case."""

    def __init__(self, cursor: Any, data: Any, /):
        if not isinstance(cursor, Cursor):
            raise TypeError("Row() argument 1 must be sqlite3.Cursor, not " + type(cursor).__name__)
        if not isinstance(data, tuple):
            raise TypeError("Row() argument 2 must be tuple, not " + type(data).__name__)
        self._data: Any = data
        self._names: Any = cursor._names

    def keys(self) -> list:
        return list(self._names)

    def __len__(self) -> int:
        return len(self._data)

    def __iter__(self) -> Any:
        return iter(self._data)

    def __getitem__(self, key: Any) -> Any:
        if isinstance(key, (int, slice)):
            return self._data[key]
        if isinstance(key, str):
            names: list = self._names
            for i in range(len(names)):
                if names[i] == key:
                    return self._data[i]
            low = key.lower()
            for i in range(len(names)):
                if names[i].lower() == low:
                    return self._data[i]
            raise IndexError("No item with that key")
        raise IndexError("Index must be int or string")

    def __eq__(self, other: Any) -> Any:
        if isinstance(other, Row):
            return self._data == other._data and self._names == other._names
        return NotImplemented

    def __hash__(self) -> int:
        return hash(tuple(self._names)) ^ hash(self._data)


class Cursor:
    def __init__(self, connection: Any, /):
        self.connection: Connection = connection
        self.arraysize: int = 1
        self.description: Any = None
        self.lastrowid: Any = None
        self.rowcount: int = -1
        self.row_factory: Any = None
        self._names: Any = []
        self._st: TSqStmt = None
        self._sql: Any = None
        self._more: bool = False
        self._dml: bool = False
        self._plain: bool = True
        self._convert: Any = None
        self._closed: bool = False

    def _check(self) -> None:
        if self._closed:
            raise ProgrammingError("Cannot operate on a closed cursor.")
        self.connection._check()

    def _drop(self) -> None:
        st: TSqStmt = self._st
        if st is not None:
            self._st = None
            self._more = False
            self.connection._keep(self._sql, st)

    def _bind(self, st: TSqStmt, params: Any) -> None:
        n: int = _c.sq_params(st)
        if isinstance(params, (tuple, list)) or not isinstance(params, dict) and hasattr(params, "__len__") and not hasattr(params, "keys"):
            if len(params) != n:
                raise ProgrammingError("Incorrect number of bindings supplied. The current statement uses %d, "
                                       "and there are %d supplied." % (n, len(params)))
            for i in range(n):
                v = params[i]
                rc: int = _c.sq_bind(st, i + 1, v)
                if rc != 0:
                    self._bind_other(st, i + 1, str(i + 1), v, rc)
                name: str = _c.sq_param_name(st, i + 1)
                if name and name[0] != "?":
                    raise ProgrammingError("Binding %d ('%s') is a named parameter, but you supplied a sequence "
                                           "which requires nameless (qmark) placeholders." % (i + 1, name))
        elif isinstance(params, dict) or hasattr(params, "keys"):
            for i in range(n):
                name = _c.sq_param_name(st, i + 1)
                if not name:
                    raise ProgrammingError("Binding %d has no name, but you supplied a dictionary "
                                           "(which has only names)." % (i + 1))
                try:
                    v = params[name[1:]]
                except KeyError:
                    raise ProgrammingError("You did not supply a value for binding parameter :%s." % name[1:])
                rc = _c.sq_bind(st, i + 1, v)
                if rc != 0:
                    self._bind_other(st, i + 1, ":" + name[1:], v, rc)
        else:
            raise ProgrammingError("parameters are of unsupported type")

    def _bind_other(self, st: TSqStmt, i: int, where: str, value: Any, rc: int) -> None:
        v: Any = value
        if rc == -1:
            found: Any = _adapt(v)
            if found is not None:
                v = found[0]
            elif isinstance(v, memoryview):
                v = bytes(v)
            elif isinstance(v, str):
                v = "" + v
            elif isinstance(v, int):
                v = int(v)
            elif isinstance(v, float):
                v = float(v)
            rc = _c.sq_bind(st, i, v)
        if rc == -1:
            raise ProgrammingError("Error binding parameter %s: type '%s' is not supported" % (where, type(v).__name__))
        if rc == -2:
            raise OverflowError("Python int too large to convert to SQLite INTEGER")
        if rc != 0:
            raise self.connection._failure()

    def _columns(self, st: TSqStmt) -> None:
        """What the statement's columns are called, and what turns their values."""
        con: Connection = self.connection
        if st.ncols == 0:
            self._plain = True
            return
        if st.names is not None:
            self._names = st.names
            self._convert = st.turn
            self._plain = st.turn is None
            self.description = st.descr
            return
        names: list = _c.sq_names(st)
        turn: Any = None
        if con._detect:
            decl: list = _c.sq_decltypes(st)
            turn = []
            for i in range(len(names)):
                f: Any = None
                if con._detect & PARSE_COLNAMES:
                    a = names[i].find("[")
                    b = names[i].find("]", a + 1)
                    if a >= 0 and b > a:
                        f = converters.get(names[i][a + 1:b].upper())
                if f is None and con._detect & PARSE_DECLTYPES:
                    word: str = decl[i]
                    for stop in " (":
                        cut = word.find(stop)
                        if cut >= 0:
                            word = word[:cut]
                    f = converters.get(word.upper())
                turn.append(f)
            if con._detect & PARSE_COLNAMES:
                for i in range(len(names)):
                    a = names[i].find("[")
                    if a > 0 and names[i][a - 1] == " ":
                        names[i] = names[i][:a - 1]
        self._names = names
        self._convert = turn
        self._plain = turn is None
        self.description = tuple([(x, None, None, None, None, None, None) for x in names])
        st.names = names
        st.descr = self.description
        if not con._detect:
            st.turn = turn
        else:
            st.names = None       # a converter may be registered later

    def _run(self, many: bool, sql: Any, rows: Any) -> Any:
        self._check()
        con: Connection = self.connection
        db: TSqDb = con._db
        self._drop()
        self.rowcount = -1
        self.description = None
        self._names = []
        st: TSqStmt = con._prepare(sql)
        if st is None:
            if not many:
                self.lastrowid = _c.sq_rowid(db)
            return self
        self._sql = sql
        self._dml = st.dml
        if many and not self._dml:
            raise ProgrammingError("executemany() can only execute DML statements.")
        if self._dml and con._level is not None and con._auto == -1 and not _c.sq_in_transaction(db):
            con._do("BEGIN " + con._level)
        total = 0
        if self._dml:
            self.rowcount = 0
        rc = SQLITE_DONE
        for row in rows:
            self._bind(st, row)
            rc = _c.sq_step(st)
            if rc != SQLITE_ROW and rc != SQLITE_DONE:
                e: Any = con._failure()
                _c.sq_finalize(st)
                self.rowcount = -1
                raise e
            if many:
                if rc == SQLITE_ROW:
                    _c.sq_finalize(st)
                    raise ProgrammingError("executemany() can only execute DML statements.")
                total += _c.sq_changes(db)
                _c.sq_reset(st)
        if many:
            self.rowcount = total
            con._keep(sql, st)
            return self
        self._columns(st)
        self.lastrowid = _c.sq_rowid(db)
        if rc == SQLITE_ROW:
            self._st = st
            self._more = True
        else:
            if self._dml:
                self.rowcount = _c.sq_changes(db)
            con._keep(sql, st)
        return self

    def execute(self, sql: Any, parameters: Any = (), /) -> Any:
        if not isinstance(sql, str):
            raise TypeError("execute() argument 1 must be str, not " + type(sql).__name__)
        return self._run(False, sql, [parameters])

    def executemany(self, sql: Any, seq_of_parameters: Any, /) -> Any:
        if not isinstance(sql, str):
            raise TypeError("executemany() argument 1 must be str, not " + type(sql).__name__)
        return self._run(True, sql, seq_of_parameters)

    def executescript(self, sql_script: Any, /) -> Any:
        if not isinstance(sql_script, str):
            raise TypeError("executescript() argument must be str, not " + type(sql_script).__name__)
        self._check()
        con: Connection = self.connection
        db: TSqDb = con._db
        if con._auto == -1 and _c.sq_in_transaction(db):
            con._do("COMMIT")
        rest = sql_script.encode()
        while rest:
            st: TSqStmt = _c.sq_prepare(db, rest.decode())
            if db.rc != 0:
                raise con._failure()
            rest = rest[db.tail:]
            if st is None:
                continue
            rc = _c.sq_step(st)
            while rc == SQLITE_ROW:
                rc = _c.sq_step(st)
            if rc != SQLITE_DONE:
                raise con._failure()
            _c.sq_finalize(st)
        return self

    def _next(self) -> Any:
        """[row], or None at the end."""
        self._check()
        if not self._more:
            return None
        st: TSqStmt = self._st
        con: Connection = self.connection
        row: Any
        if con._mode == 0:
            row = _c.sq_row(st, 0, None)
        else:
            row = _c.sq_row(st, con._mode, con.text_factory)
        if row is None:
            text: bytes = _c.sq_raw(st, st.bad)
            message = "Could not decode to UTF-8 column '%s' with text '%s'" % (self._names[st.bad],
                                                                               text.decode("utf-8", "replace"))
            raise OperationalError(message)
        if not self._plain:
            cells = list(row)
            for i in range(len(cells)):
                f: Any = self._convert[i]
                if f is not None and cells[i] is not None:
                    cells[i] = f(_c.sq_raw(st, i))
            row = tuple(cells)
        if self.row_factory is not None:
            make: Any = self.row_factory
            row = make(self, row)
        rc = _c.sq_step(st)
        if rc != SQLITE_ROW:
            e: Any = None
            if rc != SQLITE_DONE:
                e = con._failure()
            elif self._dml:
                self.rowcount = _c.sq_changes(con._db)
            self._drop()
            if e is not None:
                raise e
        return [row]

    def __iter__(self) -> Any:
        return self

    def __next__(self) -> Any:
        got: Any = self._next()
        if got is None:
            raise StopIteration
        return got[0]

    def fetchone(self) -> Any:
        got: Any = self._next()
        return None if got is None else got[0]

    def fetchmany(self, size: Any = None) -> list:
        n: int = self.arraysize if size is None else size
        rows: list = []
        got: Any = self._next()
        while got is not None:
            rows.append(got[0])
            n -= 1
            if n == 0:
                break
            got = self._next()
        return rows

    def fetchall(self) -> list:
        rows: list = []
        got: Any = self._next()
        while got is not None:
            rows.append(got[0])
            got = self._next()
        return rows

    def close(self) -> None:
        self.connection._check()
        self._drop()
        self._closed = True

    def setinputsizes(self, sizes: Any, /) -> None:
        pass

    def setoutputsize(self, size: Any, column: Any = None, /) -> None:
        pass


class Blob:
    """A value in the database, read and written in place."""

    def __init__(self, connection: Connection, blob: TSqBlob):
        self._con: Connection = connection
        self._b: TSqBlob = blob
        self._at: int = 0

    def _check(self) -> int:
        self._con._check()
        if self._b is None:
            raise ProgrammingError("Cannot operate on a closed blob.")
        return self._b.size

    def _get(self, at: int, n: int) -> Any:
        got: Any = _c.sq_blob_read(self._b, at, n)
        if isinstance(got, int):
            raise self._con._failure()
        return got

    def _put(self, at: int, data: Any) -> None:
        if _c.sq_blob_write(self._b, at, bytes(data)) != 0:
            raise self._con._failure()

    def __len__(self) -> int:
        return self._check()

    def read(self, length: int = -1, /) -> bytes:
        room = self._check() - self._at
        n = room if length < 0 or length > room else length
        got = self._get(self._at, n)
        self._at += n
        return got

    def write(self, data: Any, /) -> None:
        if len(data) > self._check() - self._at:
            raise ValueError("data longer than blob length")
        self._put(self._at, data)
        self._at += len(data)

    def tell(self) -> int:
        self._check()
        return self._at

    def seek(self, offset: int, origin: int = 0, /) -> None:
        size = self._check()
        if origin == 0:
            at = offset
        elif origin == 1:
            at = self._at + offset
        elif origin == 2:
            at = size + offset
        else:
            raise ValueError("'origin' should be os.SEEK_SET, os.SEEK_CUR, or os.SEEK_END")
        if at < 0 or at > size:
            raise ValueError("offset out of blob range")
        self._at = at

    def close(self) -> None:
        self._con._check()
        if self._b is not None:
            _c.sq_blob_close(self._b)
            self._b = None

    def __enter__(self) -> Any:
        self._check()
        return self

    def __exit__(self, type: Any, val: Any, tb: Any) -> None:
        self.close()

    def _index(self, key: int) -> int:
        size = self._check()
        if key < 0:
            key += size
        if key < 0 or key >= size:
            raise IndexError("Blob index out of range")
        return key

    def __getitem__(self, key: Any) -> Any:
        if isinstance(key, slice):
            start, stop, step = key.indices(self._check())
            if step == 1:
                return self._get(start, max(stop - start, 0))
            return self._get(0, len(self))[key]
        if isinstance(key, int):
            return self._get(self._index(key), 1)[0]
        raise TypeError("Blob indices must be integers")

    def __setitem__(self, key: Any, value: Any) -> None:
        if isinstance(key, slice):
            spots = range(*key.indices(self._check()))
            data = bytes(value)
            if len(data) != len(spots):
                raise IndexError("Blob slice assignment is wrong size")
            if key.step is None or key.step == 1:
                self._put(spots.start, data)
            else:
                for i in range(len(data)):
                    self._put(spots[i], data[i:i + 1])
        elif isinstance(key, int):
            at = self._index(key)
            if not isinstance(value, int):
                raise TypeError("'%s' object cannot be interpreted as an integer" % type(value).__name__)
            if value < 0 or value > 255:
                raise ValueError("byte must be in range(0, 256)")
            self._put(at, bytes([value]))
        else:
            raise TypeError("Blob indices must be integers")


class Connection:
    def __init__(self, database: Any, timeout: float = 5.0, detect_types: int = 0, isolation_level: Any = "",
                 check_same_thread: bool = True, factory: Any = None, cached_statements: int = 128, uri: bool = False,
                 *, autocommit: Any = LEGACY_TRANSACTION_CONTROL):
        self._db: TSqDb = None
        self._detect: int = detect_types
        self._level: Any = None
        self._auto: Any = autocommit
        self._mode: int = 0
        self.row_factory: Any = None
        self._text: Any = str
        self._cache: dict = {}
        self._last: TSqStmt = None      # the one that ran last, not in _cache
        self._last_sql: str = ""
        self._room: int = cached_statements
        path = database
        if isinstance(path, bytes):
            path = path.decode()
        elif not isinstance(path, str):
            if not hasattr(path, "__fspath__"):
                raise TypeError("expected str, bytes or os.PathLike object, not " + type(path).__name__)
            path = path.__fspath__()
        self._set_level(isolation_level)
        flags = SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE
        if uri:
            flags |= SQLITE_OPEN_URI
        self._db = _c.sq_open(path, flags, int(timeout * 1000))
        if _c.sq_errcode(self._db) != 0:
            e: Any = self._failure()
            self._db = None
            raise e
        if self._auto == False:
            self._do("BEGIN")

    # an Error class is an attribute of the connection too
    Warning = Warning
    Error = Error
    InterfaceError = InterfaceError
    DatabaseError = DatabaseError
    InternalError = InternalError
    OperationalError = OperationalError
    ProgrammingError = ProgrammingError
    IntegrityError = IntegrityError
    DataError = DataError
    NotSupportedError = NotSupportedError

    def _check(self) -> None:
        if self._db is None:
            raise ProgrammingError("Cannot operate on a closed database.")

    def _failure(self) -> Any:
        return _error(_c.sq_errcode(self._db), _c.sq_errmsg(self._db))

    def _prepare(self, sql: str) -> TSqStmt:
        db: TSqDb = self._db
        st: TSqStmt = self._last
        if st is not None and self._last_sql == sql:
            self._last = None
            return st
        st = self._cache.pop(sql, None)
        if st is not None:
            return st
        if "\0" in sql:
            raise ProgrammingError("the query contains a null character")
        st = _c.sq_prepare(db, sql)
        if db.rc != 0:
            raise self._failure()
        left = len(sql.encode()) - db.tail
        if left > 0:
            rest = sql[len(sql) - left:] if len(sql) == db.tail + left else sql.encode()[db.tail:].decode()
            if _skip(rest) < len(rest):
                raise ProgrammingError("You can only execute one statement at a time.")
        if st is not None:
            start = _skip(sql)
            st.dml = sql[start:start + 7].upper().startswith(("INSERT", "UPDATE", "DELETE", "REPLACE"))
        return st

    def _keep(self, sql: str, st: TSqStmt) -> None:
        """A statement that ran: for when the same text comes again."""
        if self._db is None or self._room <= 0:
            _c.sq_finalize(st)
            return
        _c.sq_reset(st)
        old_st: TSqStmt = self._last
        old_sql: str = self._last_sql
        self._last = st
        self._last_sql = sql
        if old_st is None:
            return
        st = old_st
        sql = old_sql
        if len(self._cache) >= self._room:
            for old in self._cache:
                self._cache.pop(old)
                break
        self._cache[sql] = st

    def _do(self, sql: str) -> None:
        st: TSqStmt = self._prepare(sql)
        if _c.sq_step(st) != SQLITE_DONE:
            raise self._failure()
        self._keep(sql, st)

    def _set_level(self, level: Any) -> None:
        if level is not None:
            if not isinstance(level, str):
                raise TypeError("isolation_level must be str or None")
            if level.upper() not in ("", "DEFERRED", "IMMEDIATE", "EXCLUSIVE"):
                raise ValueError("isolation_level string must be '', 'DEFERRED', 'IMMEDIATE', or 'EXCLUSIVE'")
            level = level.upper()
        self._level = level

    @property
    def isolation_level(self) -> Any:
        self._check()
        return self._level

    @isolation_level.setter
    def isolation_level(self, level: Any) -> None:
        if level is None:
            self._level = None
            self._check()
            if _c.sq_in_transaction(self._db):
                self._do("COMMIT")
        else:
            self._set_level(level)

    @property
    def autocommit(self) -> Any:
        self._check()
        return self._auto

    @autocommit.setter
    def autocommit(self, value: Any) -> None:
        self._check()
        if value is not True and value is not False and value != LEGACY_TRANSACTION_CONTROL:
            raise ValueError("autocommit must be True, False, or sqlite3.LEGACY_TRANSACTION_CONTROL")
        if value is True and _c.sq_in_transaction(self._db):
            self._do("COMMIT")
        if value is False and not _c.sq_in_transaction(self._db):
            self._do("BEGIN")
        self._auto = value

    @property
    def text_factory(self) -> Any:
        return self._text

    @text_factory.setter
    def text_factory(self, factory: Any) -> None:
        self._text = factory
        self._mode = 0 if factory is str else 1 if factory is bytes else 2

    @property
    def in_transaction(self) -> bool:
        self._check()
        return _c.sq_in_transaction(self._db)

    @property
    def total_changes(self) -> int:
        self._check()
        return _c.sq_total_changes(self._db)

    def cursor(self, factory: Any = None) -> Any:
        self._check()
        k: Any
        if factory is None:
            k = Cursor(self)
        else:
            k = factory(self)
            if not isinstance(k, Cursor):
                raise TypeError("factory must return a cursor, not " + type(k).__name__)
        if self.row_factory is not None:
            k.row_factory = self.row_factory
        return k

    def execute(self, sql: Any, parameters: Any = (), /) -> Any:
        return self.cursor().execute(sql, parameters)

    def executemany(self, sql: Any, parameters: Any, /) -> Any:
        return self.cursor().executemany(sql, parameters)

    def executescript(self, sql_script: Any, /) -> Any:
        return self.cursor().executescript(sql_script)

    def commit(self) -> None:
        self._check()
        if self._auto == -1:
            if _c.sq_in_transaction(self._db):
                self._do("COMMIT")
        elif self._auto is False:
            self._do("COMMIT")
            self._do("BEGIN")

    def rollback(self) -> None:
        self._check()
        if self._auto == -1:
            if _c.sq_in_transaction(self._db):
                self._do("ROLLBACK")
        elif self._auto is False:
            self._do("ROLLBACK")
            self._do("BEGIN")

    def close(self) -> None:
        db: TSqDb = self._db
        if db is None:
            return
        if self._auto is False and _c.sq_in_transaction(db):
            self._do("ROLLBACK")
        self._db = None
        for st in self._cache.values():
            _c.sq_finalize(st)
        self._cache.clear()
        if self._last is not None:
            _c.sq_finalize(self._last)
            self._last = None
        _c.sq_close(db)

    def __enter__(self) -> Any:
        self._check()
        return self

    def __exit__(self, type: Any, value: Any, traceback: Any) -> None:
        if type is None:
            try:
                self.commit()
            except Error:
                self.rollback()
                raise
        else:
            self.rollback()

    def interrupt(self) -> None:
        self._check()
        _c.sq_interrupt(self._db)

    # ---- functions the database calls

    def create_function(self, name: str, narg: int, func: Any, /, *, deterministic: bool = False) -> None:
        self._check()

        def call(args: Any) -> Any:
            try:
                return True, func(*args)
            except BaseException as e:
                _tell(e)
                return False, "user-defined function raised exception"

        if _c.sq_function(self._db, name, narg, SQLITE_DETERMINISTIC if deterministic else 0,
                          None if func is None else call) != 0:
            raise OperationalError("Error creating function")

    def _aggregate(self, name: str, narg: int, cls: Any, window: bool) -> int:
        def call(message: Any) -> Any:
            what, state, args = message
            method = "__init__"
            try:
                if state is None:
                    state = cls()
                if what == 0:
                    method = "step"
                    state.step(*args)
                    return True, state
                if what == 1:
                    method = "finalize"
                    return True, state.finalize()
                if what == 2:
                    method = "value"
                    return True, state.value()
                method = "inverse"
                state.inverse(*args)
                return True, state
            except AttributeError as e:
                _tell(e)
                if state is not None and method != "__init__" and not hasattr(state, "finalize") and method == "finalize":
                    return False, "user-defined aggregate's 'finalize' method not defined"
                return False, "user-defined aggregate's '" + method + "' method raised error"
            except BaseException as e:
                _tell(e)
                return False, "user-defined aggregate's '" + method + "' method raised error"

        return _c.sq_aggregate(self._db, name, narg, None if cls is None else call, window)

    def create_aggregate(self, name: str, n_arg: int, aggregate_class: Any, /) -> None:
        self._check()
        if self._aggregate(name, n_arg, aggregate_class, False) != 0:
            raise OperationalError("Error creating aggregate")

    def create_window_function(self, name: str, num_params: int, aggregate_class: Any, /) -> None:
        self._check()
        if self._aggregate(name, num_params, aggregate_class, True) != 0:
            raise self._failure()

    def create_collation(self, name: str, callback: Any, /) -> None:
        self._check()

        def call(args: Any) -> Any:
            try:
                n = callback(args[0], args[1])
                return -1 if n < 0 else 1 if n > 0 else 0
            except BaseException as e:
                _tell(e)
                return 0

        if callback is not None and not callable(callback):
            raise TypeError("parameter must be callable")
        if _c.sq_collation(self._db, name, None if callback is None else call) != 0:
            raise self._failure()

    def set_progress_handler(self, progress_handler: Any, /, n: int) -> None:
        self._check()

        def call(args: Any) -> Any:
            try:
                return 1 if progress_handler() else 0
            except BaseException as e:
                _tell(e)
                return 1

        _c.sq_progress(self._db, None if progress_handler is None else call, n)

    def set_trace_callback(self, trace_callback: Any, /) -> None:
        self._check()

        def call(args: Any) -> Any:
            try:
                trace_callback(args[0])
            except BaseException as e:
                _tell(e)
            return 0

        _c.sq_trace(self._db, None if trace_callback is None else call)

    def set_authorizer(self, authorizer_callback: Any, /) -> None:
        self._check()

        def call(args: Any) -> Any:
            try:
                answer = authorizer_callback(*args)
                return answer if isinstance(answer, int) else SQLITE_DENY
            except BaseException as e:
                _tell(e)
                return SQLITE_DENY

        if _c.sq_authorizer(self._db, None if authorizer_callback is None else call) != 0:
            raise OperationalError("Error setting authorizer callback")

    # ---- the rest

    def blobopen(self, table: str, column: str, row: int, /, *, readonly: bool = False, name: str = "main") -> Any:
        self._check()
        b: TSqBlob = _c.sq_blob_open(self._db, name, table, column, row, readonly)
        if b is None:
            raise self._failure()
        return Blob(self, b)

    def backup(self, target: Any, *, pages: int = -1, progress: Any = None, name: str = "main",
               sleep: float = 0.250) -> None:
        self._check()
        if not isinstance(target, Connection):
            raise TypeError("backup() argument 1 must be sqlite3.Connection, not " + type(target).__name__)
        if target is self:
            raise ValueError("target cannot be the same connection instance")
        target._check()
        if progress is not None and not callable(progress):
            raise TypeError("progress argument must be a callable")
        if pages == 0:
            pages = -1
        b: TSqBackup = _c.sq_backup(target._db, self._db, name)
        if b is None:
            raise target._failure()
        rc = 0
        while rc == 0 or rc == SQLITE_BUSY or rc == SQLITE_LOCKED:
            rc = _c.sq_backup_step(b, pages)
            if progress is not None:
                progress(rc, _c.sq_backup_left(b), _c.sq_backup_total(b))
            if rc == SQLITE_BUSY or rc == SQLITE_LOCKED:
                _c.sq_sleep(int(sleep * 1000))
        rc = _c.sq_backup_finish(b)
        if rc != 0:
            raise target._failure()

    def serialize(self, *, name: str = "main") -> bytes:
        self._check()
        got: Any = _c.sq_serialize(self._db, name)
        if got is None:
            raise OperationalError("unable to serialize '%s'" % name)
        return got

    def deserialize(self, data: Any, /, *, name: str = "main") -> None:
        self._check()
        if _c.sq_deserialize(self._db, name, bytes(data)) != 0:
            raise self._failure()

    def getlimit(self, category: int, /) -> int:
        return self.setlimit(category, -1)

    def setlimit(self, category: int, limit: int, /) -> int:
        self._check()
        was = _c.sq_limit(self._db, category, limit)
        if was < 0:
            raise ProgrammingError("'category' is out of bounds")
        return was

    def getconfig(self, op: int, /) -> bool:
        self._check()
        now = _c.sq_config(self._db, op, -1)
        if now < 0:
            raise ValueError("unknown config 'op': %d" % op)
        return now != 0

    def setconfig(self, op: int, enable: bool = True, /) -> None:
        self._check()
        now = _c.sq_config(self._db, op, 1 if enable else 0)
        if now < 0:
            raise ValueError("unknown config 'op': %d" % op)
        if (now != 0) != bool(enable):
            raise OperationalError("Unable to set config")

    def enable_load_extension(self, enable: bool, /) -> None:
        self._check()
        if _c.sq_enable_extensions(self._db, bool(enable)) != 0:
            raise OperationalError("Error enabling load extension")

    def load_extension(self, name: str, /, *, entrypoint: Any = None) -> None:
        self._check()
        why = _c.sq_load_extension(self._db, name, entrypoint)
        if why:
            raise OperationalError(why)

    def iterdump(self, *, filter: Any = None) -> Any:
        """The SQL that makes this database again."""
        self._check()
        k: Any = Cursor(self)
        out: list = []
        only = ""
        args: list = []
        if filter:
            only = " AND name LIKE ?"
            args = [filter]
        out.append("BEGIN TRANSACTION;")
        tables = k.execute("SELECT name, type, sql FROM sqlite_master WHERE sql NOT NULL AND type == 'table'" + only +
                           " ORDER BY name", args).fetchall()
        counted = False
        for name, kind, sql in tables:
            if name == "sqlite_sequence":
                counted = True
                continue
            if name == "sqlite_stat1":
                out.append('ANALYZE "sqlite_master";')
            elif name.startswith("sqlite_"):
                continue
            else:
                out.append(sql + ";")
            table = name.replace('"', '""')
            columns = [str(c[1]) for c in k.execute('PRAGMA table_info("%s")' % table).fetchall()]
            parts = ",".join(["'||quote(\"" + c.replace('"', '""') + "\")||'" for c in columns])
            query = "SELECT 'INSERT INTO \"%s\" VALUES(%s)' FROM \"%s\";" % (table.replace("'", "''"), parts, table)
            for row in k.execute(query).fetchall():
                out.append(row[0] + ";")
        if counted:
            out.append('DELETE FROM "sqlite_sequence";')
            for row in k.execute("SELECT 'INSERT INTO \"sqlite_sequence\" VALUES('||quote(name)||','||quote(seq)||')' "
                                 "FROM \"sqlite_sequence\"").fetchall():
                out.append(row[0] + ";")
        for name, kind, sql in k.execute("SELECT name, type, sql FROM sqlite_master WHERE sql NOT NULL AND "
                                         "type IN ('index', 'trigger', 'view')" + only, args).fetchall():
            out.append(sql + ";")
        out.append("COMMIT;")
        return iter(out)


def connect(database: Any, timeout: float = 5.0, detect_types: int = 0, isolation_level: Any = "",
            check_same_thread: bool = True, factory: Any = None, cached_statements: int = 128, uri: bool = False,
            *, autocommit: Any = LEGACY_TRANSACTION_CONTROL) -> Any:
    if factory is None:
        return Connection(database, timeout, detect_types, isolation_level, check_same_thread, None,
                          cached_statements, uri, autocommit=autocommit)
    return factory(database, timeout, detect_types, isolation_level, check_same_thread, factory,
                   cached_statements, uri, autocommit=autocommit)
