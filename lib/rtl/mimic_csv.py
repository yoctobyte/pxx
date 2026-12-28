# SPDX-License-Identifier: 0BSD
"""mimic_csv -- CPython's `csv`: reader, writer, DictReader, DictWriter,
dialects and the quoting rules.

Reached as `import csv`, which the NilPy import resolver maps to this file.
Written from the documented behaviour; test/test_nilpy_csv.npy compares it with
CPython.

A reader takes any iterable of lines (an open file, a list, a StringIO) and
asks for the next line only when a row needs it. NOT HERE:
`field_size_limit` is remembered but not enforced.
"""
from typing import Any

QUOTE_MINIMAL = 0
QUOTE_ALL = 1
QUOTE_NONNUMERIC = 2
QUOTE_NONE = 3
QUOTE_STRINGS = 4
QUOTE_NOTNULL = 5


class Error(Exception):
    pass


class Dialect:
    delimiter = ","
    quotechar = '"'
    escapechar = None
    doublequote = True
    skipinitialspace = False
    lineterminator = "\r\n"
    quoting = QUOTE_MINIMAL
    strict = False


class excel(Dialect):
    delimiter = ","


class excel_tab(Dialect):
    delimiter = "\t"


class unix_dialect(Dialect):
    quoting = QUOTE_ALL
    lineterminator = "\n"


class _Format:
    """One dialect with the caller's keywords laid over it."""

    def __init__(self, dialect, options):
        if isinstance(dialect, str):
            dialect = get_dialect(dialect)
        if dialect is None:
            dialect = excel
        self.delimiter = dialect.delimiter
        self.quotechar = dialect.quotechar
        self.escapechar = dialect.escapechar
        self.doublequote = dialect.doublequote
        self.skipinitialspace = dialect.skipinitialspace
        self.lineterminator = dialect.lineterminator
        self.quoting = dialect.quoting
        self.strict = dialect.strict
        for name in options:
            value = options[name]
            if name == "delimiter":
                self.delimiter = value
            elif name == "quotechar":
                self.quotechar = value
                if value is None and "quoting" not in options:
                    self.quoting = QUOTE_NONE
            elif name == "escapechar":
                self.escapechar = value
            elif name == "doublequote":
                self.doublequote = value
            elif name == "skipinitialspace":
                self.skipinitialspace = value
            elif name == "lineterminator":
                self.lineterminator = value
            elif name == "quoting":
                self.quoting = value
            elif name == "strict":
                self.strict = value
            else:
                raise TypeError(f"this function got an unexpected keyword argument '{name}'")
        if not isinstance(self.delimiter, str):
            raise TypeError(f'"delimiter" must be a unicode character, not {type(self.delimiter).__name__}')
        if len(self.delimiter) != 1:
            raise TypeError('"delimiter" must be a unicode character, not a string of length '
                            + str(len(self.delimiter)))
        if self.quotechar is not None and len(self.quotechar) != 1:
            raise TypeError('"quotechar" must be a unicode character or None, not a string of length '
                            + str(len(self.quotechar)))
        if self.quoting != QUOTE_NONE and self.quotechar is None:
            raise TypeError("quotechar must be set if quoting enabled")
        # what a field with none of is written as it is
        self.special = self.delimiter + (self.quotechar or "") + (self.escapechar or "") + "\n\r" + (self.lineterminator or "")


_dialects = {"excel": excel, "excel-tab": excel_tab, "unix": unix_dialect}
_limit = [131072]


def register_dialect(name, dialect=None, **options):
    _dialects[name] = _Format(dialect, options)


def unregister_dialect(name):
    if name not in _dialects:
        raise Error("unknown dialect")
    del _dialects[name]


def get_dialect(name):
    if name not in _dialects:
        raise Error("unknown dialect")
    return _dialects[name]


def list_dialects():
    return list(_dialects)


def field_size_limit(new_limit=None):
    old = _limit[0]
    if new_limit is not None:
        _limit[0] = new_limit
    return old


class _Reader:
    def __init__(self, lines, form):
        self._lines = iter(lines)
        self.dialect = form
        self.line_num = 0

    def __iter__(self):
        return self

    def __next__(self):
        form = self.dialect
        delim = form.delimiter
        quote = form.quotechar if form.quoting != QUOTE_NONE else None
        escape = form.escapechar
        convert = form.quoting == QUOTE_NONNUMERIC
        row = []
        field = []
        start = True             # at the first character of a field
        inside = False           # between quotes
        quoted = False           # this field had quotes
        closed = False           # just after the closing quote
        while True:
            try:
                line = next(self._lines)
            except StopIteration:
                if inside or field or row:
                    if inside and form.strict:
                        raise Error("unexpected end of data")
                    self._add(row, field, quoted, convert)
                    return row
                raise
            if not isinstance(line, str):
                raise Error("iterator should return strings, not " + type(line).__name__
                            + " (the file should be opened in text mode)")
            self.line_num += 1
            i = 0
            n = len(line)
            if not inside and "\\" not in line and escape is None and (quote is None or quote not in line):
                # nothing to undo: split it
                text = line.rstrip("\r\n")
                if text == "" and start and not row:
                    return row
                if "\n" in text or "\r" in text:
                    raise Error("new-line character seen in unquoted field - do you need to open"
                                " the file with newline=''?")
                for part in text.split(delim):
                    if form.skipinitialspace:
                        part = part.lstrip(" ")
                    row.append(float(part) if convert else part)
                return row
            while i < n:
                c = line[i]
                i += 1
                if inside:
                    if escape is not None and c == escape:
                        if i < n:
                            field.append(line[i])
                            i += 1
                    elif c == quote:
                        if form.doublequote and i < n and line[i] == quote:
                            field.append(c)
                            i += 1
                        else:
                            inside = False
                            closed = True
                    else:
                        field.append(c)
                elif c == "\n" or c == "\r":
                    if line[i:].strip("\r\n") != "":
                        raise Error("new-line character seen in unquoted field - do you need to open"
                                    " the file with newline=''?")
                    break
                elif c == delim:
                    self._add(row, field, quoted, convert)
                    field = []
                    start = True
                    quoted = False
                    closed = False
                elif escape is not None and c == escape:
                    start = False
                    if i < n:
                        field.append(line[i])
                        i += 1
                elif start and c == quote and quote is not None:
                    inside = True
                    quoted = True
                    start = False
                elif start and c == " " and form.skipinitialspace:
                    pass
                else:
                    if closed and form.strict:
                        raise Error(f"'{delim}' expected after '{quote}'")
                    start = False
                    field.append(c)
            if not inside:
                if start and not row and not quoted and line.strip("\r\n") == "":
                    return row
                self._add(row, field, quoted, convert)
                return row

    def _add(self, row, field, quoted, convert):
        text = "".join(field)
        if convert and not quoted:
            row.append(float(text))
        else:
            row.append(text)


def reader(csvfile, dialect="excel", **options):
    return _Reader(csvfile, _Format(dialect, options))


def _plain(text: str, special: str) -> bool:
    for c in special:
        if c in text:
            return False
    return True


class _Writer:
    def __init__(self, out, form):
        self._out = out
        self.dialect = form

    def writerow(self, row):
        form = self.dialect
        quoting = form.quoting
        parts = []
        for value in row:
            text = "" if value is None else str(value)
            if quoting == QUOTE_ALL:
                quoted = True
            elif quoting == QUOTE_NONNUMERIC:
                quoted = not isinstance(value, (int, float))
            elif quoting == QUOTE_STRINGS:
                quoted = isinstance(value, str)
            elif quoting == QUOTE_NOTNULL:
                quoted = value is not None
            else:
                quoted = False
            parts.append(self._field(text, quoted, form))
        if len(parts) == 1 and parts[0] == "":
            # a lone empty field would read back as an empty row
            if quoting == QUOTE_NONE or quoting == QUOTE_STRINGS or quoting == QUOTE_NOTNULL:
                raise Error("single empty field record must be quoted")
            parts[0] = form.quotechar + form.quotechar
        return self._out.write(form.delimiter.join(parts) + form.lineterminator)

    def _field(self, value, quoted, form):
        quote = form.quotechar
        escape = form.escapechar
        text: str = value
        if _plain(text, form.special):
            return quote + text + quote if quoted else text
        if escape is None and form.doublequote and form.quoting != QUOTE_NONE:
            return quote + text.replace(quote, quote + quote) + quote
        out = []
        for c in text:
            if (c == form.delimiter or c == quote or c == escape or c == "\n" or c == "\r"
                    or c in form.lineterminator):
                if form.quoting != QUOTE_NONE and c == quote and form.doublequote:
                    out.append(quote)
                    quoted = True
                elif form.quoting == QUOTE_NONE or c == quote or c == escape:
                    if escape is None:
                        raise Error("need to escape, but no escapechar set")
                    out.append(escape)
                else:
                    quoted = True
            out.append(c)
        body = "".join(out)
        if quoted:
            return quote + body + quote
        return body

    def writerows(self, rows):
        for row in rows:
            self.writerow(row)


def writer(csvfile, dialect="excel", **options):
    return _Writer(csvfile, _Format(dialect, options))


class DictReader:
    def __init__(self, f, fieldnames=None, restkey=None, restval=None, dialect="excel", **options):
        self._names = None if fieldnames is None else list(fieldnames)
        self.restkey = restkey
        self.restval = restval
        self.reader = _Reader(f, _Format(dialect, options))
        self.line_num = 0

    def __iter__(self):
        return self

    @property
    def fieldnames(self):
        if self._names is None:
            try:
                self._names = next(self.reader)
            except StopIteration:
                pass
            self.line_num = self.reader.line_num
        return self._names

    @fieldnames.setter
    def fieldnames(self, value):
        self._names = value

    def __next__(self):
        names = self.fieldnames
        row = next(self.reader)
        while len(row) == 0:             # blank lines are no rows
            row = next(self.reader)
        self.line_num = self.reader.line_num
        out = {}
        n = len(row)
        for i in range(len(names)):
            out[names[i]] = row[i] if i < n else self.restval
        if n > len(names):
            out[self.restkey] = row[len(names):]
        return out


class DictWriter:
    def __init__(self, f, fieldnames, restval="", extrasaction="raise", dialect="excel", **options):
        self.fieldnames = list(fieldnames)
        self.restval = restval
        action = extrasaction.lower()
        if action not in ("raise", "ignore"):
            raise ValueError(f"extrasaction ({extrasaction}) must be 'raise' or 'ignore'")
        self.extrasaction = action
        self.writer = _Writer(f, _Format(dialect, options))

    def writeheader(self):
        return self.writer.writerow(self.fieldnames)

    def writerow(self, rowdict):
        if self.extrasaction == "raise":
            wrong = [repr(k) for k in rowdict if k not in self.fieldnames]
            if wrong:
                raise ValueError("dict contains fields not in fieldnames: " + ", ".join(wrong))
        return self.writer.writerow([rowdict.get(k, self.restval) for k in self.fieldnames])

    def writerows(self, rowdicts):
        for r in rowdicts:
            self.writerow(r)


class Sniffer:
    """Guesses the format of a text: which delimiter, which quote."""

    def __init__(self):
        # when several would do
        self.preferred = [",", "\t", ";", " ", ":"]

    def sniff(self, sample, delimiters: Any = None) -> Any:
        found: Any = self._by_quotes(sample, delimiters)
        if found is None:
            found = self._by_counts(sample, delimiters)
        delim, skip, quote, doubled = found
        if not delim:
            raise Error("Could not determine delimiter")
        d = Dialect()
        d.delimiter = delim
        d.skipinitialspace = skip
        d.quotechar = quote if quote else '"'
        d.doublequote = doubled
        d.lineterminator = "\r\n"
        d.quoting = QUOTE_MINIMAL
        return d

    def _by_quotes(self, sample, delimiters: Any) -> Any:
        """Quoted fields show it: the character next to them is the delimiter."""
        quotes = {}
        delims = {}
        spaces = 0
        doubled = False
        n = len(sample)
        i = 0
        while i < n:
            q = sample[i]
            if q != '"' and q != "'":
                i += 1
                continue
            # a field begins here: at the start of a line or behind a delimiter
            j = i
            space = False
            if j > 0 and sample[j - 1] == " " and j > 1 and not _wordish(sample[j - 2]) and sample[j - 2] not in "\"'":
                space = True
                j -= 1
            before = "\n" if j == 0 else sample[j - 1]
            if before != "\n" and (_wordish(before) or before in "\"'"):
                i += 1
                continue
            # its end: a quote with a delimiter or the end of the line behind it
            k = i + 1
            two = False
            end = -1
            while k < n:
                if sample[k] == q:
                    if k + 1 < n and sample[k + 1] == q:
                        two = True
                        k += 2
                        continue
                    after = "\n" if k + 1 >= n else sample[k + 1]
                    if after in "\r\n" or not _wordish(after):
                        end = k
                    break
                k += 1
            if end < 0:
                i += 1
                continue
            after = "\n" if end + 1 >= n else sample[end + 1]
            if after == "\r":
                after = "\n"
            if before != "\n" and after != "\n" and before != after:
                i = end + 1
                continue
            quotes[q] = quotes.get(q, 0) + 1
            doubled = doubled or two
            c = before if before != "\n" else after
            if c != "\n" and (delimiters is None or c in delimiters):
                delims[c] = delims.get(c, 0) + 1
                if before == "\n":
                    space = end + 2 < n and sample[end + 2] == " "
                if space:
                    spaces += 1
            i = end + 1
        if not quotes:
            return None
        quote = max(quotes, key=quotes.get)
        if not delims:
            return ("", False, quote, doubled)
        delim = max(delims, key=delims.get)
        return (delim, delims[delim] == spaces, quote, doubled)

    def _by_counts(self, sample, delimiters: Any) -> Any:
        """The character that stands equally often on (nearly) every line."""
        lines = [x for x in sample.split("\n") if x]
        if not lines:
            return ("", False, "", False)
        counts = {}               # character -> how often on each line so far
        seen = 0
        cands: Any = {}
        at = 0
        while at < len(lines):
            for line in lines[at:at + 10]:
                here = {}
                for c in line:
                    if ord(c) < 127:
                        here[c] = here.get(c, 0) + 1
                for c in here:
                    if c not in counts:
                        counts[c] = {}
                for c in counts:
                    k = here.get(c, 0)
                    counts[c][k] = counts[c].get(k, 0) + 1
                seen += 1
            at += 10
            # a character first met on a later line was on none before it
            modes = {}
            for c in counts:
                per: Any = dict(counts[c])
                met = sum(per.values())
                if met < seen:
                    per[0] = per.get(0, 0) + seen - met
                best = max(per, key=per.get)
                modes[c] = (best, per[best] - (seen - per[best]))
            cands = {}
            level = 100
            while level >= 90 and not cands:
                for c in modes:
                    often, sure = modes[c]
                    if (often > 0 and sure > 0 and sure * 100 >= level * seen
                            and (delimiters is None or c in delimiters)):
                        cands[c] = (often, sure)
                level -= 1
            if len(cands) == 1:
                for c in cands:
                    return (c, self._spaced(lines[0], c), "", False)
        if not cands:
            return ("", False, "", False)
        for c in self.preferred:
            if c in cands:
                return (c, self._spaced(lines[0], c), "", False)
        top: Any = max([(cands[c], c) for c in cands])
        return (top[1], self._spaced(lines[0], top[1]), "", False)

    def _spaced(self, line, delim):
        return line.count(delim) == line.count(delim + " ")

    def has_header(self, sample):
        """Does the first row differ from the kind of the columns below it?"""
        rows = reader(sample.splitlines(True), self.sniff(sample))
        header: Any = next(rows)
        kinds = {}                # column -> "number" or a length
        gone = {}
        checked = 0
        for row in rows:
            if checked > 20:
                break
            checked += 1
            if len(row) != len(header):
                continue
            for i in range(len(header)):
                if i in gone:
                    continue
                kind: Any = "number" if _is_number(row[i]) else len(row[i])
                if i not in kinds:
                    kinds[i] = kind
                elif kinds[i] != kind:
                    del kinds[i]
                    gone[i] = True
        votes = 0
        for i in range(len(header)):
            if i in gone:
                continue
            if i not in kinds:        # no row to compare with
                votes += 1
                continue
            if kinds[i] == "number":
                votes += -1 if _is_number(header[i]) else 1
            else:
                votes += 1 if len(header[i]) != kinds[i] else -1
        return votes > 0


def _wordish(c):
    return c.isalnum() or c == "_"


def _is_number(s):
    try:
        complex(s)
        return True
    except ValueError:
        return False
