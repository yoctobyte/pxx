{ SPDX-License-Identifier: Zlib }
unit io;
{$MODE PXX}   { our dialect; the FPC-parity strict-* flags do not judge this file }
{ Python's `io` for the Nil-Python frontend — the in-memory buffers.

  Named `io` so `from io import BytesIO` needs no frontend change (NilPy maps
  `import X` onto the unit resolver; see devdocs/dev/python-compat-tiers.md).

  Here: StringIO and BytesIO with CPython's behaviour, and

    io.open(path[, mode], encoding=..., errors=..., newline=...)
                           -> the file object the bare `open` builtin yields,
                              for a module that has rebound the bare name

  NOT here: TextIOWrapper, BufferedReader and the encoding machinery; and what
  open() yields is no IOBase.

  A buffer is held as an AnsiString, which in this dialect is a length-carrying
  byte string, so a NUL is data like any other byte. StringIO counts characters
  for its positions, as CPython does. }

interface

uses pylib;

const
  SEEK_SET = 0;
  SEEK_CUR = 1;
  SEEK_END = 2;
  DEFAULT_BUFFER_SIZE = 131072;

type
  UnsupportedOperation = class(OSError);

  { What the two buffers share: the contents and where in them we are, in bytes }
  IOBase = class
  public
    FBuf: AnsiString;              { may have room to spare after FLen }
    FLen: Integer;
    FPos: Integer;                 { 0-based }
    closed: Boolean;
    procedure Check;
    procedure Put(const s: AnsiString);
    function Take(n: Integer): AnsiString;
    function LineEnd(limit: Integer): Integer; virtual;
    { virtual: gzip and others override them }
    procedure close; virtual;
    procedure flush; virtual;
    function readable: Boolean; virtual;
    function writable: Boolean; virtual;
    function seekable: Boolean; virtual;
    function isatty: Boolean; virtual;
    function fileno: Integer; virtual;
  end;
  RawIOBase = class(IOBase);
  BufferedIOBase = class(IOBase);
  TextIOBase = class(IOBase);

  BytesIO = class(BufferedIOBase)
  public
    constructor Create(const initial_bytes: Variant = 0);
    function write(const b: Variant): Integer;
    procedure writelines(const lines: Variant);
    { The whole buffer regardless of position. }
    function getvalue: TPyBytes;
    { `read()` = the rest; `read(n)` = at most n. }
    function read(const size: Variant = -1): TPyBytes;
    function read1(const size: Variant = -1): TPyBytes;
    function readinto(b: TPyBytes): Integer;
    function readline(const size: Variant = -1): TPyBytes;
    function readlines(const hint: Variant = -1): TPyList;
    function seek(pos: Integer; whence: Integer = 0): Integer;
    function tell: Integer;
    function truncate(const size: Variant = 0.5): Integer;
    function __iter__: Variant;     { itself }
    function __next__: TPyBytes;
    function __enter__: BytesIO;
    procedure __exit__(const a, b, c: Variant);
  end;

  StringIO = class(TextIOBase)
  public
    FNl: Integer;                  { the newline argument, one of nl... below }
    FAscii: Boolean;               { a character is a byte so far }
    function LineEnd(limit: Integer): Integer; override;
    function Chars(b: Integer): Integer;
    function Bytes(from, c: Integer): Integer;
    constructor Create(const initial_value: Variant = ''; const newline: Variant = #10);
    function write(const s: Variant): Integer;
    procedure writelines(const lines: Variant);
    function getvalue: AnsiString;
    function read(const size: Variant = -1): AnsiString;
    function readline(const size: Variant = -1): AnsiString;
    function readlines(const hint: Variant = -1): TPyList;
    function seek(pos: Integer; whence: Integer = 0): Integer;
    function tell: Integer;
    function truncate(const size: Variant = 0.5): Integer;
    function __iter__: Variant;     { itself }
    function __next__: AnsiString;
    function __enter__: StringIO;
    procedure __exit__(const a, b, c: Variant);
  end;

{ `io.open` — THE SAME OBJECT the bare `open` builtin already yields, reached
  through the module name. A module that defines its own `open` (lekkerzeilen's
  world.py does, for scenes) must write `io.open` to get the file one, and that
  spelling had no member at all: `import io` binds THIS unit, so the lookup
  found a unit without an `open` and said "no member open came of the qualifier
  io" — a diagnostic whose own hint ("an import that bound nothing") points at
  the wrong cause, because the import bound fine.

  Because it returns the builtin's own TPyFile, EVERY divergence from CPython
  that bare `open` has, this has — including no newline translation, which is
  the one a text-mode reader can actually hit. Nothing here claims more than
  `open` does.

  The keywords are DECLARED rather than skipped. The bare builtin's lowering
  discards trailing arguments, so `open(p, encoding="utf-8")` dies on
  `undefined variable (encoding)` — the second argument is parsed as the MODE
  and the skip loop only starts at the third. A Pascal parameter of that name
  binds it instead (PyKwArgIndex), and the default `= 0` is VT_EMPTY, which is
  also what `None` is (pynone), so one `pyvartag = 0` test means "absent or
  None" and there is no third state to get wrong.

  An encoding, `errors` or `newline` we would have to IGNORE is REFUSED, not
  accepted: our strings are byte strings, so utf-8 and latin-1 are the identity
  and anything else would hand the caller a plausible wrong string. Extend the
  accepted list when a program actually wants one. }
function open(const path: AnsiString; const mode: AnsiString = 'r';
              const buffering: Variant = 0;
              const encoding: Variant = 0;
              const errors: Variant = 0;
              const newline: Variant = 0): TPyFile;

implementation

const
  { how StringIO treats line ends: kept, and a line ends at #10; all three kept
    and each ends a line (newline=''); all made #10 (None); #10 written as #13
    or as #13#10, which is then what ends a line }
  nlLF = 0;
  nlAny = 1;
  nlUniversal = 2;
  nlCR = 3;
  nlCRLF = 4;

{ An optional size: None and a negative number are both "no limit" }
function Limit(const v: Variant): Integer;
begin
  if pyvartag(v) = 0 then Result := -1 else Result := pyint_v(v);
  if Result < 0 then Result := -1;
end;

{ ---- IOBase -------------------------------------------------------------- }

procedure IOBase.Check;
begin
  if closed then raise ValueError.Create('I/O operation on closed file');
end;

{ Write s at the position: over what is there, extending the end, and with
  zeros up to it when the position was past the end. }
procedure IOBase.Put(const s: AnsiString);
var n, k: Integer;
begin
  n := Length(s);
  if n = 0 then Exit;
  if FPos + n > Length(FBuf) then SetLength(FBuf, (FPos + n) * 2 + 32);
  for k := FLen + 1 to FPos do FBuf[k] := #0;
  Move(s[1], FBuf[FPos + 1], n);
  FPos := FPos + n;
  if FPos > FLen then FLen := FPos;
end;

{ the next n bytes at most; n = -1 for all }
function IOBase.Take(n: Integer): AnsiString;
var k: Integer;
begin
  k := FLen - FPos;
  if (n >= 0) and (n < k) then k := n;
  if k <= 0 then begin Result := ''; Exit; end;
  Result := Copy(FBuf, FPos + 1, k);
  FPos := FPos + k;
end;

{ how many bytes the line at the position has, at most limit when that is >= 0 }
function IOBase.LineEnd(limit: Integer): Integer;
var k, last: Integer;
begin
  last := FLen;
  if (limit >= 0) and (limit < last - FPos) then last := FPos + limit;
  k := FPos;
  while k < last do
  begin
    Inc(k);
    if FBuf[k] = #10 then Break;
  end;
  Result := k - FPos;
end;

procedure IOBase.close;
begin
  closed := True;
  FBuf := '';
  FLen := 0;
end;

procedure IOBase.flush;
begin
  Check;
end;

function IOBase.readable: Boolean;
begin
  Check;
  Result := True;
end;

function IOBase.writable: Boolean;
begin
  Check;
  Result := True;
end;

function IOBase.seekable: Boolean;
begin
  Check;
  Result := True;
end;

function IOBase.isatty: Boolean;
begin
  Check;
  Result := False;
end;

function IOBase.fileno: Integer;
begin
  raise UnsupportedOperation.Create('fileno');
end;

{ ---- BytesIO ------------------------------------------------------------- }

{ The bytes in v; name says what was given when it holds none }
function BytesOf(const v: Variant): AnsiString;
var o: TObject; b: TPyBytes;
begin
  if pyvar_is_objtag(v) then
  begin
    o := TObject(pyvarobj(v));
    if o is TPyBytes then
    begin
      b := TPyBytes(o);
      SetLength(Result, b.FLen);
      if b.FLen > 0 then Move(PByte(b.FData)^, Result[1], b.FLen);
      Exit;
    end;
  end;
  raise TypeError.Create('a bytes-like object is required, not ''' +
                         pytype_name_v(v) + '''');
end;

constructor BytesIO.Create(const initial_bytes: Variant);
begin
  FBuf := '';
  { left out, or None }
  if (pyvartag(initial_bytes) <> 0) and
     (pyvar_is_objtag(initial_bytes) or (pyvartag(initial_bytes) = 6)) then
    FBuf := BytesOf(initial_bytes);
  FLen := Length(FBuf);
  FPos := 0;
  closed := False;
end;

function BytesIO.write(const b: Variant): Integer;
var s: AnsiString;
begin
  Check;
  s := BytesOf(b);
  Put(s);
  Result := Length(s);
end;

procedure BytesIO.writelines(const lines: Variant);
var it: TPyIter;
begin
  Check;
  it := pyiter_own_v(lines);
  while pyiter_has(it) do write(pyiter_take(it));
  PXXObjRelease(Pointer(it));
end;

function BytesIO.getvalue: TPyBytes;
begin
  Check;
  Result := bytes(Copy(FBuf, 1, FLen));
end;

function BytesIO.read(const size: Variant): TPyBytes;
begin
  Check;
  Result := bytes(Take(Limit(size)));
end;

function BytesIO.read1(const size: Variant): TPyBytes;
begin
  Check;
  Result := bytes(Take(Limit(size)));
end;

function BytesIO.readinto(b: TPyBytes): Integer;
var s: AnsiString;
begin
  Check;
  s := Take(b.FLen);
  Result := Length(s);
  if Result > 0 then Move(s[1], PByte(b.FData)^, Result);
end;

function BytesIO.readline(const size: Variant): TPyBytes;
begin
  Check;
  Result := bytes(Take(LineEnd(Limit(size))));
end;

function BytesIO.readlines(const hint: Variant): TPyList;
var h, got, n: Integer;
begin
  Check;
  h := Limit(hint);
  got := 0;
  Result := TPyList.Create;
  while FPos < FLen do
  begin
    n := LineEnd(-1);
    Result.append(bytes(Take(n)));
    got := got + n;
    if (h > 0) and (got >= h) then Break;
  end;
end;

function BytesIO.seek(pos: Integer; whence: Integer): Integer;
var u: AnsiString;
begin
  Check;
  Str(pos, u);
  case whence of
    0:
      begin
        if pos < 0 then raise ValueError.Create('negative seek value ' + u);
        FPos := pos;
      end;
    1: FPos := FPos + pos;
    2: FPos := FLen + pos;
  else
    Str(whence, u);
    raise ValueError.Create('invalid whence (' + u + ', should be 0, 1 or 2)');
  end;
  if FPos < 0 then FPos := 0;
  Result := FPos;
end;

function BytesIO.tell: Integer;
begin
  Check;
  Result := FPos;
end;

{ left out: to the position. The 0.5 stands for that, as no caller has it. }
function BytesIO.truncate(const size: Variant): Integer;
var u: AnsiString;
begin
  Check;
  if (pyvartag(size) = 0) or (pyvartag(size) = 3) then Result := FPos
  else Result := pyint_v(size);
  if Result < 0 then
  begin
    Str(Result, u);
    raise ValueError.Create('negative size value ' + u);
  end;
  if Result < FLen then FLen := Result;
end;

function BytesIO.__iter__: Variant;
begin
  Check;
  Result := Self;
end;

function BytesIO.__next__: TPyBytes;
begin
  Check;
  if FPos >= FLen then raise StopIteration.Create('');
  Result := bytes(Take(LineEnd(-1)));
end;

function BytesIO.__enter__: BytesIO;
begin
  Check;
  Result := Self;
end;

procedure BytesIO.__exit__(const a, b, c: Variant);
begin
  close;
end;

{ ---- StringIO ------------------------------------------------------------ }

function StringIO.LineEnd(limit: Integer): Integer;
var k, last: Integer;
begin
  last := FLen;
  if (limit >= 0) and (limit < last - FPos) then last := FPos + limit;
  k := FPos;
  while k < last do
  begin
    Inc(k);
    case FBuf[k] of
      #10:
        if (FNl <= nlUniversal) or ((FNl = nlCRLF) and (k > FPos + 1) and (FBuf[k - 1] = #13)) then Break;
      #13:
        if FNl = nlCR then Break
        else if FNl = nlAny then
        begin
          if (k < last) and (FBuf[k + 1] = #10) then Inc(k);
          Break;
        end;
    end;
  end;
  Result := k - FPos;
end;

{ characters in the first b bytes }
function StringIO.Chars(b: Integer): Integer;
var k, n: Integer;
begin
  Result := b;
  if FAscii then Exit;
  n := b;
  if n > FLen then n := FLen;
  for k := 1 to n do
    if (Ord(FBuf[k]) and $C0) = $80 then Dec(Result);
end;

{ bytes in c characters from byte `from` on; what is past the end counts as one
  each. c = -1 stays that. }
function StringIO.Bytes(from, c: Integer): Integer;
var k: Integer;
begin
  Result := c;
  if FAscii or (c < 0) then Exit;
  k := from;
  while (c > 0) and (k < FLen) do
  begin
    Inc(k);
    while (k < FLen) and ((Ord(FBuf[k + 1]) and $C0) = $80) do Inc(k);
    Dec(c);
  end;
  Result := k - from + c;
end;

constructor StringIO.Create(const initial_value: Variant; const newline: Variant);
var nl: AnsiString;
begin
  FBuf := '';
  FLen := 0;
  FPos := 0;
  FAscii := True;
  closed := False;
  FNl := nlLF;
  if pyvartag(newline) = 0 then FNl := nlUniversal
  else
  begin
    if (pyvartag(newline) <> 6) and (pyvartag(newline) <> 5) then
      raise TypeError.Create('newline must be str or None, not ' + pytype_name_v(newline));
    nl := AnsiString(newline);
    if nl = '' then FNl := nlAny
    else if nl = #13 then FNl := nlCR
    else if nl = #13#10 then FNl := nlCRLF
    else if nl <> #10 then
      raise ValueError.Create('illegal newline value: ' + pyrepr_of(nl));
  end;
  if pyvartag(initial_value) = 0 then Exit;
  if (pyvartag(initial_value) <> 6) and (pyvartag(initial_value) <> 5) then
    raise TypeError.Create('initial_value must be str or None, not ' +
                           pytype_name_v(initial_value));
  write(initial_value);
  FPos := 0;
end;

function StringIO.write(const s: Variant): Integer;
var t, rest: AnsiString; room, k: Integer;
begin
  if (pyvartag(s) <> 6) and (pyvartag(s) <> 5) then
    raise TypeError.Create('string argument expected, got ''' + pytype_name_v(s) + '''');
  Check;
  t := AnsiString(s);
  Result := pystr_len(t);
  if Result <> Length(t) then FAscii := False;
  case FNl of
    nlUniversal:
      if Pos(#13, t) > 0 then t := pystr_replace(pystr_replace(t, #13#10, #10), #13, #10);
    nlCR: t := pystr_replace(t, #10, #13);
    nlCRLF: t := pystr_replace(t, #10, #13#10);
  end;
  { written over other characters: as many of them go as come }
  if (not FAscii) and (FPos < FLen) then
  begin
    room := Bytes(FPos, pystr_len(t));
    if FPos + room > FLen then room := FLen - FPos;
    if room <> Length(t) then
    begin
      rest := Copy(FBuf, FPos + room + 1, FLen - FPos - room);
      FLen := FPos;
      Put(t);
      k := FPos;
      Put(rest);
      FPos := k;
      Exit;
    end;
  end;
  Put(t);
end;

procedure StringIO.writelines(const lines: Variant);
var it: TPyIter;
begin
  Check;
  it := pyiter_own_v(lines);
  while pyiter_has(it) do write(pyiter_take(it));
  PXXObjRelease(Pointer(it));
end;

function StringIO.getvalue: AnsiString;
begin
  Check;
  Result := Copy(FBuf, 1, FLen);
end;

function StringIO.read(const size: Variant): AnsiString;
begin
  Check;
  Result := Take(Bytes(FPos, Limit(size)));
end;

function StringIO.readline(const size: Variant): AnsiString;
begin
  Check;
  Result := Take(LineEnd(Bytes(FPos, Limit(size))));
end;

function StringIO.readlines(const hint: Variant): TPyList;
var h, got: Integer; l: AnsiString;
begin
  Check;
  h := Limit(hint);
  got := 0;
  Result := TPyList.Create;
  while FPos < FLen do
  begin
    l := Take(LineEnd(-1));
    Result.append(l);
    got := got + pystr_len(l);
    if (h > 0) and (got >= h) then Break;
  end;
end;

function StringIO.seek(pos: Integer; whence: Integer): Integer;
var u: AnsiString;
begin
  Check;
  if (whence < 0) or (whence > 2) then
  begin
    Str(whence, u);
    raise ValueError.Create('Invalid whence (' + u + ', should be 0, 1 or 2)');
  end;
  if (whence > 0) and (pos <> 0) then
    raise OSError.Create('Can''t do nonzero cur-relative seeks');
  if pos < 0 then
  begin
    Str(pos, u);
    raise ValueError.Create('Negative seek position ' + u);
  end;
  if whence = 0 then FPos := Bytes(0, pos)
  else if whence = 2 then FPos := FLen;
  Result := Chars(FPos);
end;

function StringIO.tell: Integer;
begin
  Check;
  Result := Chars(FPos);
end;

function StringIO.truncate(const size: Variant): Integer;
var u: AnsiString; b: Integer;
begin
  Check;
  if (pyvartag(size) = 0) or (pyvartag(size) = 3) then
  begin
    b := FPos;
    Result := Chars(b);
  end
  else
  begin
    Result := pyint_v(size);
    if Result < 0 then
    begin
      Str(Result, u);
      raise ValueError.Create('Negative size value ' + u);
    end;
    b := Bytes(0, Result);
  end;
  if b < FLen then FLen := b;
end;

function StringIO.__iter__: Variant;
begin
  Check;
  Result := Self;
end;

function StringIO.__next__: AnsiString;
begin
  Check;
  if FPos >= FLen then raise StopIteration.Create('');
  Result := Take(LineEnd(-1));
end;

function StringIO.__enter__: StringIO;
begin
  Check;
  Result := Self;
end;

procedure StringIO.__exit__(const a, b, c: Variant);
begin
  close;
end;

{ Fold an encoding name the way Python's codec lookup does — case and the
  `-`/`_` spelling are not significant, so `UTF_8` and `utf-8` are one name. }
function IoFoldEnc(const s: AnsiString): AnsiString;
var i: Integer; c: Char;
begin
  Result := '';
  for i := 1 to Length(s) do
  begin
    c := s[i];
    if (c >= 'A') and (c <= 'Z') then c := Chr(Ord(c) + 32);
    if c = '_' then c := '-';
    Result := Result + c;
  end;
end;

function open(const path: AnsiString; const mode: AnsiString;
              const buffering: Variant;
              const encoding: Variant;
              const errors: Variant;
              const newline: Variant): TPyFile;
var enc, err, nl: AnsiString;
begin
  { buffering is a performance hint with no observable consequence here, so it
    is accepted and dropped. Note that `buffering=0` is indistinguishable from
    absent — both are VT_EMPTY — which costs nothing only BECAUSE it is
    dropped; a future semantic use of it would need a different sentinel. }
  if pyvartag(encoding) <> 0 then
  begin
    enc := IoFoldEnc(pystr_of(encoding));
    { The byte-identical set for a byte-string model: utf-8 and the 8-bit
      single-byte families. utf-16/32 and the codepages are a real decode and
      would return a wrong string rather than fail. }
    if (enc <> 'utf-8') and (enc <> 'utf8') and
       (enc <> 'ascii') and (enc <> 'us-ascii') and
       (enc <> 'latin-1') and (enc <> 'latin1') and (enc <> 'iso-8859-1') then
      raise ValueError.Create('io.open: encoding ' + enc +
        ' would need a real decode — this unit reads bytes, so it would ' +
        'return a wrong string rather than fail (utf-8, ascii and latin-1 ' +
        'are the identity here and are accepted)');
  end;
  if pyvartag(errors) <> 0 then
  begin
    err := IoFoldEnc(pystr_of(errors));
    { We never decode, so we never produce a decode error to handle. `strict`
      asks for the behaviour we have; `replace`/`ignore` ask us to alter bytes
      we would otherwise keep, and silently not doing it is the wrong value. }
    if err <> 'strict' then
      raise ValueError.Create('io.open: errors=' + err +
        ' asks for bytes to be altered on a decode this unit does not do ' +
        '(only strict is accepted)');
  end;
  if pyvartag(newline) <> 0 then
  begin
    { Escaped, not raw: the value IS a line ending, so interpolating it splits
      the diagnostic across lines and the second half reads as a stray message. }
    nl := pystr_of(newline);
    nl := pystr_replace(nl, #13, '\r');
    nl := pystr_replace(nl, #10, '\n');
    { '' means "recognise every line ending, translate none", which is what we
      do. An explicit '\n' / '\r' / '\r\n' asks for translation we do not do. }
    if nl <> '' then
      raise ValueError.Create('io.open: newline=' + nl +
        ' asks for line-ending translation this unit does not do (absent, ' +
        'None and '''' are accepted; all three read the bytes through)');
  end;
  Result := pyfile_open(path, mode);
end;

end.
