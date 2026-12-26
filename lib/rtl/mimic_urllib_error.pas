{ SPDX-License-Identifier: Zlib }
unit mimic_urllib_error;
{$MODE PXX}   { our dialect; the FPC-parity strict-* flags do not judge this file }
{ Python's `urllib.error` — the exceptions `urllib.request` raises.

  `import urllib.error` / `from urllib.error import HTTPError` RESOLVES here
  through the NilPy import resolver's `mimic_` fallback, so no file in the tree
  carries the stdlib's name and `--no-shims` can turn the substitution into an
  error. See devdocs/dev/python-compat-tiers.md.

  WHY A SEPARATE UNIT, and why the classes live HERE rather than in
  mimic_urllib_request: CPython declares them in `urllib.error` and RE-EXPORTS
  them from `urllib.request`, and a caller writes either spelling. Declaring
  them twice would make `except HTTPError` miss an error raised through the
  other name — same class identity is the whole point, so there is one
  declaration and mimic_urllib_request aliases it.

  THE SUBSET: `URLError`, `HTTPError`, `ContentTooShortError` — CPython's whole
  `urllib.error` surface, so this one is complete rather than a subset.

  `__str__` is spelled out on both classes because CPython's wording is part of
  the interface: code that logs `str(e)` prints `HTTP Error 404: Not Found`,
  not a repr.

  TWO HAZARDS AROUND THAT, both measured, because they look identical from the
  NilPy side and the obvious diagnosis is the wrong one:

  1. URLError descends from `OSError` and NOT from a bare `Exception`. That is
     load-bearing beyond matching CPython's ancestry. `uses pylib, sysutils`
     makes a bare `Exception` resolve to SYSUTILS' Exception — pylib's is a
     deliberate sibling, not the same class (see pylib.pas's header) — so
     `class(Exception)` here would land in the wrong tree and NilPy would not
     stringify it as a Python exception at all. `OSError` is declared only by
     pylib, so naming it cannot pick the wrong tree.
  2. `str(e)` dispatches `__str__` by the STATIC type of the except clause
     rather than the object's runtime type — see
     bug-n-str-of-a-pascal-declared-exception-ignores-str-when-caught-as-a-base.
     **This note used to end "they are what makes the common arm right today",
     and that claim is false**; it was measured on 2026-08-30 while writing
     test/lib_mimic_urllib_error.npy and is wrong in both directions that
     matter:

       * `except URLError as e` catching an **HTTPError** prints
         `<urlopen error Not Found>` instead of `HTTP Error 404: Not Found`.
         The status code — the single most useful thing in the message — is
         gone, and `except URLError` is the commonest idiom in the wild.
       * `except OSError as e`, which this unit's own ancestry note says code
         in the wild writes around urlopen, prints the bare reason with no
         `<urlopen error ...>` wrapper at all.

     So the intermediate class is not a special case that happens to work: the
     dispatch is genuinely static, and only an `except` clause naming the
     object's exact class sees these methods. They are still here for CPython
     parity, which is reason enough — but do not read them as covering the
     common arm, because they do not. }

interface

uses pylib, sysutils;

type
  { `urllib.error.URLError(reason)` — a transport-level failure: the name did
    not resolve, the connection was refused, the scheme is not one we speak.
    CPython descends it from OSError, and code in the wild writes
    `except OSError` around urlopen, so the ancestry is load-bearing. }
  URLError = class(OSError)
  public
    reason: Variant;      { the text, or the exception that says why }
    { CPython sets .filename only when the opener knows one and leaves it
      **None** otherwise. This field used to be an AnsiString initialised to
      '', which is a filename that IS the empty string rather than no filename
      at all -- a difference `if e.filename:` cannot see and `e.filename is
      None` can.

      It is a Variant rather than an AnsiString-holding-`pystr_none` because of
      what the str-typed None can and cannot do, measured rather than assumed:
      `pystr_none` DOES survive the field read (`e.filename is None` answers
      True), but only `is` sees it -- `== None` answers False, `== ''` answers
      True, and `str()`/`repr()`/interpolation/containment all render it as ''.
      Those are the known residuals of the decided-but-partly-unbuilt NilPy
      string model (decide-nilpy-none-str-representation); a Variant holding
      `pynone` sidesteps every one of them and is the honest type for a field
      CPython documents as None-or-str. }
    filename: Variant;
    constructor Create(const reason: Variant);
    function __str__: AnsiString;
  end;

  { `urllib.error.HTTPError(url, code, msg, hdrs, fp)` — a response that ARRIVED
    and carried a status the opener treats as an error (CPython: anything
    outside 2xx once redirects are followed).

    It is BOTH an exception and a response, which is not a quirk to tidy away:
    a caller reads `e.code` and then `e.read()` for the error body, and an
    HTTPError that dropped the body would silently lose the half of the answer
    that says what went wrong. So the body is carried. }
  HTTPError = class(URLError)
  public
    code: Integer;
    { CPython 3.9+ spells the same number `.status` too, and new code uses it. }
    status: Integer;
    msg: AnsiString;
    url: AnsiString;
    { the response headers, as the same HTTPMessage-shaped object a successful
      urlopen answers with — a Variant because that class lives in
      mimic_urllib_request, which uses THIS unit and so cannot be used by it. }
    headers: Variant;
    hdrs: Variant;
    { the body: text still to be read, or the file it is read from }
    fp: Variant;
    constructor Create(const url: AnsiString; code: Integer;
                       const msg: AnsiString; const hdrs: Variant = 0;
                       const fp: Variant = nil);
    function __str__: AnsiString;
    { the response face: CPython's HTTPError answers these because it IS one }
    function read(n: Integer = -1): TPyBytes;
    function readline(n: Integer = -1): TPyBytes;
    function take(const how: AnsiString; n: Integer): TPyBytes;
    function geturl: AnsiString;
    function getcode: Integer;
    function info: Variant;
    procedure close;
    function __enter__: HTTPError;
    procedure __exit__(const a: Variant = 0; const b: Variant = 0;
                       const c: Variant = 0);
  end;

  { `urllib.error.ContentTooShortError(message, content)` — urlretrieve got
    fewer bytes than the Content-Length promised. }
  ContentTooShortError = class(URLError)
  public
    content: Variant;      { what did arrive: urlretrieve's (filename, headers) }
    constructor Create(const message: AnsiString; const content: Variant);
    { NO __str__ override: CPython inherits URLError's, so
      `str(ContentTooShortError('short read'))` is `<urlopen error short read>`.
      Checked against CPython rather than guessed — the first draft here gave it
      the plain message, which is what it looks like it should do and is wrong. }
  end;

implementation

constructor URLError.Create(const reason: Variant);
begin
  { the base carries `msg`, which is what a bare `except Exception as e` reads }
  inherited Create(pystr_of(reason));
  Self.reason := reason;
  Self.filename := pynone;   { CPython: no filename unless the opener knows one }
end;

function URLError.__str__: AnsiString;
begin
  { CPython: '<urlopen error %s>' % self.reason — the angle brackets are part
    of it and appear in real logs, so they are not decoration to drop. }
  __str__ := '<urlopen error ' + pystr_of(reason) + '>';
end;

constructor HTTPError.Create(const url: AnsiString; code: Integer;
                             const msg: AnsiString; const hdrs: Variant;
                             const fp: Variant);
begin
  { CPython's HTTPError sets .reason to msg, not to a transport reason. }
  inherited Create(msg);
  Self.url := url;
  Self.filename := url;
  Self.code := code;
  Self.status := code;
  Self.msg := msg;
  Self.reason := msg;    { `inherited` takes the ancestor that has a string }
  Self.headers := hdrs;
  Self.hdrs := hdrs;
  if pyvartag(fp) = 0 then Self.fp := '' else Self.fp := fp;
end;

function HTTPError.__str__: AnsiString;
begin
  { CPython: 'HTTP Error %s: %s' % (self.code, self.msg) }
  __str__ := 'HTTP Error ' + IntToStr(code) + ': ' + msg;
end;

function HTTPError.take(const how: AnsiString; n: Integer): TPyBytes;
var i, last: Integer; body: AnsiString; args: TPyList; v: Variant; none: TPyBytes;
begin
  if pyvartag(fp) = 7 then
  begin
    args := TPyList.Create;
    if n >= 0 then args.append(n);
    v := PyMethCallHook(pyvarobj(fp), how, Pointer(args));
    PXXObjRelease(Pointer(args));
    none := TPyBytes(pyvarobj(v));
    PXXObjRetain(Pointer(none));
    take := none;
    Exit;
  end;
  body := '';
  if pyvartag(fp) in [5, 6] then body := fp;
  last := Length(body);
  if how = 'readline' then
  begin
    i := Pos(#10, body);
    if i > 0 then last := i;
  end;
  if (n >= 0) and (n < last) then last := n;
  none := TPyBytes.Create(last);
  for i := 1 to last do none.put(i - 1, Ord(body[i]));
  if last > 0 then fp := Copy(body, last + 1, Length(body));
  take := none;
end;

function HTTPError.read(n: Integer): TPyBytes;
begin
  read := take('read', n);
end;

function HTTPError.readline(n: Integer): TPyBytes;
begin
  readline := take('readline', n);
end;

function HTTPError.geturl: AnsiString;
begin
  geturl := url;
end;

function HTTPError.getcode: Integer;
begin
  getcode := code;
end;

function HTTPError.info: Variant;
begin
  info := headers;
end;

procedure HTTPError.close;
var none: TPyList;
begin
  if (pyvartag(fp) = 7) then
  begin
    none := TPyList.Create;
    PyMethCallHook(pyvarobj(fp), 'close', Pointer(none));
    PXXObjRelease(Pointer(none));
  end;
end;

function HTTPError.__enter__: HTTPError;
begin
  __enter__ := Self;
end;

procedure HTTPError.__exit__(const a, b, c: Variant);
begin
end;

constructor ContentTooShortError.Create(const message: AnsiString;
                                        const content: Variant);
begin
  inherited Create(message);
  Self.reason := message;    { `inherited` takes the ancestor that has a string }
  Self.filename := pynone;
  Self.content := content;
end;

end.
