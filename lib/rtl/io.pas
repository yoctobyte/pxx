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

    io.TextIOWrapper(b), BufferedReader(raw), ...
                           -> the same file object over an object b that has
                              read() or write(), instead of over a descriptor.
                              What is written goes there at once.
    io.RawIOBase           -> read(), readline() and iteration for a class that
                              says readinto(); of the other bases only the names

  isinstance() of one of these classes goes by what a file does, not by its
  Pascal class (the method __pxxabc__ marks them; PyFileIsA in pylib).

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
  UnsupportedOperation = pylib.UnsupportedOperation;

  { What the two buffers share: the contents and where in them we are, in bytes }
  IOBase = class
  public
    function __pxxabc__: Integer;  { first: see above }
    FBuf: AnsiString;              { may have room to spare after FLen }
    FLen: Integer;
    FPos: Integer;                 { 0-based }
    closed: Boolean;
    function _pxx_closed: Boolean;   { closed, for a subclass that has a property of the name }
    procedure Check;
    procedure Put(const s: AnsiString);
    function Take(n: Integer): AnsiString;
    function LineEnd(limit: Integer): Integer; virtual;
    { virtual: gzip and others override them }
    procedure __exit__(const a, b, c: Variant);
    procedure close; virtual;
    procedure flush; virtual;
    function readable: Boolean; virtual;
    function writable: Boolean; virtual;
    function seekable: Boolean; virtual;
    function isatty: Boolean; virtual;
    function fileno: Integer; virtual;
  end;
  RawIOBase = class(IOBase)
  public
    function __pxxabc__: Integer;
    function read(const size: Variant = -1): Variant;
    function readall: Variant;
    function readline(const size: Variant = -1): Variant;
    function readlines(const hint: Variant = -1): TPyList;
    procedure writelines(const lines: Variant);
    function tell: Variant;
    function __iter__: Variant;
    function __next__: Variant;
    function __enter__: Variant;
  end;
  BufferedIOBase = class(IOBase)
  public
    function __pxxabc__: Integer;
  end;
  TextIOBase = class(IOBase)
  public
    function __pxxabc__: Integer;
  end;

  TextIOWrapper = class(TPyFile)
  public
    function __pxxabc__: Integer;
    constructor Create(const buffer: Variant; const encoding: Variant = nil; const errors: Variant = nil;
      const newline: Variant = nil; const line_buffering: Variant = False; const write_through: Variant = False);
  end;
  BufferedReader = class(TPyFile)
  public
    function __pxxabc__: Integer;
    constructor Create(const raw: Variant; const buffer_size: Variant = 131072);
  end;
  BufferedWriter = class(TPyFile)
  public
    function __pxxabc__: Integer;
    constructor Create(const raw: Variant; const buffer_size: Variant = 131072);
  end;
  BufferedRandom = class(TPyFile)
  public
    function __pxxabc__: Integer;
    constructor Create(const raw: Variant; const buffer_size: Variant = 131072);
  end;
  FileIO = class(TPyFile)
  public
    function __pxxabc__: Integer;
    constructor Create(const file_: Variant; const mode: Variant = nil; const closefd: Variant = True);
    function __prop_get_closefd: Boolean;
  end;

  BytesIO = class(BufferedIOBase)
  public
    constructor Create(const initial_bytes: Variant = 0);
    function write(const b: Variant): Integer;
    procedure writelines(const lines: Variant);
    { The whole buffer regardless of position. }
    function getvalue: TPyBytes;
    { a copy: a store into it does not reach the stream }
    function getbuffer: TPyBytes;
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
    function readable: Boolean; override;
    function writable: Boolean; override;
    function seekable: Boolean; override;
  end;

  StringIO = class(TextIOBase)
  public
    FNl: Integer;                  { the newline argument, one of nl... below }
    FAscii: Boolean;               { a character is a byte so far }
    function LineEnd(limit: Integer): Integer; override;
    function Chars(b: Integer): Integer;
    function Bytes(from, c: Integer): Integer;
    { 10 for a line feed: a default the class as a value can fill in too }
    constructor Create(const initial_value: Variant = nil; const newline: Variant = 10);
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
    function readable: Boolean; override;
    function writable: Boolean; override;
    function seekable: Boolean; override;
  end;

{ `io.open` — THE SAME OBJECT the bare `open` builtin already yields, reached
  through the module name. A module that defines its own `open` (lekkerzeilen's
  world.py does, for scenes) must write `io.open` to get the file one, and that
  spelling had no member at all: `import io` binds THIS unit, so the lookup
  found a unit without an `open` and said "no member open came of the qualifier
  io" — a diagnostic whose own hint ("an import that bound nothing") points at
  the wrong cause, because the import bound fine.

  `None`, or left out, is the default of each argument. }
function open_code(const path: AnsiString): TPyFile;
function text_encoding(const encoding: Variant; stacklevel: Integer = 2): Variant;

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

function IOBase._pxx_closed: Boolean;
begin
  Result := closed;
end;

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
  Result := False;
end;

function IOBase.writable: Boolean;
begin
  Check;
  Result := False;
end;

function IOBase.seekable: Boolean;
begin
  Check;
  Result := False;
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

procedure IOBase.__exit__(const a, b, c: Variant);
begin
  close;
end;

function IOBase.__pxxabc__: Integer; begin Result := 0; end;
function RawIOBase.__pxxabc__: Integer; begin Result := 0; end;
function BufferedIOBase.__pxxabc__: Integer; begin Result := 0; end;
function TextIOBase.__pxxabc__: Integer; begin Result := 0; end;
function TextIOWrapper.__pxxabc__: Integer; begin Result := 0; end;
function BufferedReader.__pxxabc__: Integer; begin Result := 0; end;
function BufferedWriter.__pxxabc__: Integer; begin Result := 0; end;
function BufferedRandom.__pxxabc__: Integer; begin Result := 0; end;
function FileIO.__pxxabc__: Integer; begin Result := 0; end;

{ ---- objects that are files ---------------------------------------------- }

{ v.name(...) with no, one or two arguments }
function Ask(const v: Variant; const name: AnsiString; n: Integer; const a, b: Variant): Variant;
var args: TPyList;
begin
  if pyvartag(v) <> 7 then
    raise AttributeError.Create('''' + pytype_name_v(v) + ''' object has no attribute ''' + name + '''');
  args := TPyList.Create;
  if n > 0 then args.append(a);
  if n > 1 then args.append(b);
  try
    Result := PyMethCallHook(pyvarobj(v), name, Pointer(args));
  finally
    PXXObjRelease(Pointer(args));
  end;
end;

function Has(const v: Variant; const name: AnsiString): Boolean;
begin
  Result := pyseq_hasattr_v(v, name, (pyvartag(v) = 7) and PyUserObjHasDunder(TObject(pyvarobj(v)), name));
end;

function BytesOf(const v: Variant): AnsiString; forward;

{ PyFileSysHook: what a file over an object does with it }
function OnObject(f: TPyFile; op: Integer; p: Pointer; n, w: Int64): Int64;
var r: Variant; s: AnsiString; b: TPyBytes;
begin
  Result := 0;
  case op of
    PYFS_READ:
      begin
        if Has(f.FSrc, 'read1') then r := Ask(f.FSrc, 'read1', 1, n, 0)
        else r := Ask(f.FSrc, 'read', 1, n, 0);
        if pyvartag(r) = 0 then Exit;               { nothing there now }
        if pyvartag(r) in [5, 6] then
          raise TypeError.Create('underlying read1() should have returned a bytes-like object, not ''str''');
        s := BytesOf(r);
        Result := Length(s);
        if Result > n then Result := n;
        if Result > 0 then Move(s[1], PByte(p)^, Result);
      end;
    PYFS_WRITE:
      begin
        b := TPyBytes.Create(n);
        if n > 0 then Move(PByte(p)^, PByte(b.FData)^, n);
        r := b;
        PXXObjRelease(Pointer(b));
        Ask(f.FSrc, 'write', 1, r, 0);
        Result := n;
      end;
    PYFS_SEEK:
      if (n = 0) and (w = 1) then
      begin
        if Has(f.FSrc, 'seekable') and not pyvar_to_bool(Ask(f.FSrc, 'seekable', 0, 0, 0)) then Result := -29
        else Result := pyint_v(Ask(f.FSrc, 'tell', 0, 0, 0));
      end
      else Result := pyint_v(Ask(f.FSrc, 'seek', 2, n, w));
    PYFS_TTY: if Has(f.FSrc, 'isatty') then Result := Ord(pyvar_to_bool(Ask(f.FSrc, 'isatty', 0, 0, 0)));
    PYFS_TRUNC: Result := pyint_v(Ask(f.FSrc, 'truncate', 1, n, 0));
    PYFS_FLUSH: if Has(f.FSrc, 'flush') then Ask(f.FSrc, 'flush', 0, 0, 0);
    PYFS_CLOSE: if Has(f.FSrc, 'close') then Ask(f.FSrc, 'close', 0, 0, 0);
    PYFS_FD: Result := pyint_v(Ask(f.FSrc, 'fileno', 0, 0, 0));
  end;
end;

procedure PutOver(f: TPyFile; const src: Variant);
begin
  if pyvartag(src) <> 7 then
    raise AttributeError.Create('''' + pytype_name_v(src) + ''' object has no attribute ''readable''');
  f.FFd := -1;
  f.FFromStart := True;
  f.FSrc := src;
  f.FHasSrc := True;
  f.name := pynone;
  f.encoding := pynone;
  f.errors := pynone;
  if Has(src, 'name') then f.name := pydynattr_look(src, 'name');
  if Has(src, 'readable') then f.FNoRead := not pyvar_to_bool(Ask(src, 'readable', 0, 0, 0));
  if Has(src, 'writable') then f.FNoWrite := not pyvar_to_bool(Ask(src, 'writable', 0, 0, 0));
  PyFileSysHook := @OnObject;
end;

constructor TextIOWrapper.Create(const buffer: Variant; const encoding: Variant; const errors: Variant;
  const newline: Variant; const line_buffering: Variant; const write_through: Variant);
var e: Variant;
begin
  PutOver(Self, buffer);
  e := encoding;
  if pyvar_is_strtag(e) and (AnsiString(e) = 'locale') then e := 'utf-8';
  pyfile_textmode(Self, e, errors, newline);
  Self.line_buffering := pyvar_to_bool(line_buffering);
  Self.write_through := pyvar_to_bool(write_through);
end;

constructor BufferedReader.Create(const raw: Variant; const buffer_size: Variant);
begin
  if pyint_v(buffer_size) <= 0 then raise ValueError.Create('buffer size must be strictly positive');
  PutOver(Self, raw);
  if FNoRead then raise UnsupportedOperation.Create('File or stream is not readable.');
  FBinary := True;
  FNoWrite := True;
  mode := 'rb';
end;

constructor BufferedWriter.Create(const raw: Variant; const buffer_size: Variant);
begin
  if pyint_v(buffer_size) <= 0 then raise ValueError.Create('buffer size must be strictly positive');
  PutOver(Self, raw);
  if FNoWrite then raise UnsupportedOperation.Create('File or stream is not writable.');
  FBinary := True;
  FNoRead := True;
  mode := 'wb';
end;

constructor BufferedRandom.Create(const raw: Variant; const buffer_size: Variant);
begin
  if pyint_v(buffer_size) <= 0 then raise ValueError.Create('buffer size must be strictly positive');
  PutOver(Self, raw);
  FNoRead := False;
  FNoWrite := False;
  FBinary := True;
  mode := 'rb+';
end;

function FileIO.__prop_get_closefd: Boolean;
begin
  Result := not FKeepFd;
end;

constructor FileIO.Create(const file_: Variant; const mode: Variant; const closefd: Variant);
var f: TPyFile; m: AnsiString;
begin
  FFromStart := True;
  encoding := pynone;
  errors := pynone;
  FSrc := pynone;
  FBinary := True;
  FRaw := True;
  name := file_;
  if pyvartag(mode) = 0 then m := 'r' else m := pystr_of(mode);
  FKeepFd := not pyvar_to_bool(closefd);
  if Pos('b', m) = 0 then m := m + 'b';
  if pyvartag(file_) in [1, 2] then
  begin
    FFd := pyint_v(file_);
    FNoRead := (Pos('r', m) = 0) and (Pos('+', m) = 0);
    FNoWrite := (Pos('r', m) > 0) and (Pos('+', m) = 0);
  end
  else
  begin
    if FKeepFd then raise ValueError.Create('Cannot use closefd=False with file name');
    f := pyfile_open(pyfspath_arg(file_), m);
    FFd := f.FFd;
    FNoRead := f.FNoRead;
    FNoWrite := f.FNoWrite;
    f.FFd := -1;
    PXXObjRelease(Pointer(f));
  end;
  if FNoRead then Self.mode := 'wb' else if FNoWrite then Self.mode := 'rb' else Self.mode := 'rb+';
end;

{ ---- RawIOBase: everything from readinto() --------------------------------- }

function Me(o: TObject): Variant;
begin
  Result := o;
end;

function RawIOBase.read(const size: Variant): Variant;
var n, got: Int64; b: TPyBytes; v, r: Variant;
begin
  if pyvartag(size) = 0 then n := -1 else n := pyint_v(size);
  if n < 0 then begin Result := Ask(Me(Self), 'readall', 0, 0, 0); Exit; end;
  b := bytearray(n);
  v := b;
  PXXObjRelease(Pointer(b));
  if not Has(Me(Self), 'readinto') then
    raise AttributeError.Create('''' + pytype_name_v(Me(Self)) + ''' object has no attribute ''readinto''');
  r := Ask(Me(Self), 'readinto', 1, v, 0);
  if pyvartag(r) = 0 then begin Result := pynone; Exit; end;
  got := pyint_v(r);
  Result := bytes(Copy(BytesOf(v), 1, Integer(got)));
end;

function RawIOBase.readall: Variant;
var all, s: AnsiString; r: Variant;
begin
  all := '';
  while True do
  begin
    r := Ask(Me(Self), 'read', 1, Int64(DEFAULT_BUFFER_SIZE), 0);
    if pyvartag(r) = 0 then
    begin
      if all = '' then begin Result := pynone; Exit; end;
      Break;
    end;
    s := BytesOf(r);
    if s = '' then Break;
    all := all + s;
  end;
  Result := bytes(all);
end;

function RawIOBase.readline(const size: Variant): Variant;
var line, c: AnsiString; n: Integer; r: Variant;
begin
  n := Limit(size);
  line := '';
  while (n < 0) or (Length(line) < n) do
  begin
    r := Ask(Me(Self), 'read', 1, Int64(1), 0);
    if pyvartag(r) = 0 then Break;
    c := BytesOf(r);
    if c = '' then Break;
    line := line + c;
    if c = #10 then Break;
  end;
  Result := bytes(line);
end;

function RawIOBase.readlines(const hint: Variant): TPyList;
var h, got: Integer; r: Variant; n: Integer;
begin
  h := Limit(hint);
  got := 0;
  Result := TPyList.Create;
  while True do
  begin
    r := Ask(Me(Self), 'readline', 0, 0, 0);
    n := pylen_v(r);
    if n = 0 then Break;
    Result.append(r);
    got := got + n;
    if (h > 0) and (got >= h) then Break;
  end;
end;

procedure RawIOBase.writelines(const lines: Variant);
var it: TPyIter;
begin
  Check;
  it := pyiter_own_v(lines);
  while pyiter_has(it) do Ask(Me(Self), 'write', 1, pyiter_take(it), 0);
  PXXObjRelease(Pointer(it));
end;

function RawIOBase.tell: Variant;
begin
  if not Has(Me(Self), 'seek') then raise UnsupportedOperation.Create('seek');
  Result := Ask(Me(Self), 'seek', 2, Int64(0), Int64(1));
end;

function RawIOBase.__iter__: Variant;
begin
  Check;
  Result := Self;
end;

function RawIOBase.__next__: Variant;
begin
  Result := Ask(Me(Self), 'readline', 0, 0, 0);
  if pylen_v(Result) = 0 then raise StopIteration.Create('');
end;

function RawIOBase.__enter__: Variant;
begin
  Check;
  Result := Self;
end;

function open_code(const path: AnsiString): TPyFile;
begin
  Result := pyfile_open(path, 'rb');
end;

function text_encoding(const encoding: Variant; stacklevel: Integer): Variant;
begin
  if pyvartag(encoding) = 0 then Result := 'locale' else Result := encoding;
end;

{ ---- BytesIO ------------------------------------------------------------- }

{ The bytes in v; name says what was given when it holds none }
function BytesOf(const v: Variant): AnsiString;
var o: TObject; b: TPyBytes; r: Variant;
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
    { an array.array }
    if (o <> nil) and PyUserObjNoArgDunder(o, 'tobytes', r) then
    begin
      Result := BytesOf(r);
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
     not ((pyvartag(initial_bytes) in [1, 2]) and (Int64(initial_bytes) = 0)) then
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

function BytesIO.getbuffer: TPyBytes;
begin
  Result := memoryview(getvalue);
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

function BytesIO.readable: Boolean;
begin
  Check;
  Result := True;
end;

function BytesIO.writable: Boolean;
begin
  Check;
  Result := True;
end;

function BytesIO.seekable: Boolean;
begin
  Check;
  Result := True;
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
  else if (pyvartag(newline) in [1, 2]) and (pyint_v(newline) = 10) then FNl := nlLF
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

function StringIO.readable: Boolean;
begin
  Check;
  Result := True;
end;

function StringIO.writable: Boolean;
begin
  Check;
  Result := True;
end;

function StringIO.seekable: Boolean;
begin
  Check;
  Result := True;
end;

function open(const path: AnsiString; const mode: AnsiString;
              const buffering: Variant;
              const encoding: Variant;
              const errors: Variant;
              const newline: Variant): TPyFile;
begin
  Result := pyfile_open_text(path, mode, buffering, encoding, errors, newline);
end;

initialization
{$if declared(PySetFileClasses)}
  PySetFileClasses(Pointer(TextIOWrapper), Pointer(BufferedReader), Pointer(BufferedWriter),
                   Pointer(BufferedRandom), Pointer(FileIO));
{$endif}
end.
