{ SPDX-License-Identifier: Zlib }
unit mimic_mmap;
{$MODE PXX}
{ Python's `mmap` module.

  An mmap is a TPyBytes whose FData is the mapping, so len(), slicing,
  indexing, m[a:b] = b'..', struct.unpack_from and pack_into are the paths
  that exist for bytes and bytearray.

  A shared mapping (ACCESS_DEFAULT, ACCESS_WRITE, and one of no file) is the
  file itself: what is written reaches it and other processes. ACCESS_READ is
  a private copy-on-write mapping: a write into it, which CPython refuses with
  a TypeError, stays in this process unless one of the methods is asked to do
  it, and those refuse.

  Where the target has no mappings (esp, wasi) ACCESS_READ and ACCESS_COPY
  read the file into the heap, and the others are refused. }

interface

uses pylib, sysutils, platform, platform_types;

const
  ACCESS_DEFAULT = 0;
  ACCESS_READ    = 1;
  ACCESS_WRITE   = 2;
  ACCESS_COPY    = 3;
  MAP_SHARED     = 1;
  MAP_PRIVATE    = 2;
  MAP_ANONYMOUS  = 32;
  MAP_ANON       = 32;
  PROT_READ      = 1;
  PROT_WRITE     = 2;
  PROT_EXEC      = 4;
  PAGESIZE       = 4096;
  ALLOCATIONGRANULARITY = 4096;
  MADV_NORMAL     = 0;
  MADV_RANDOM     = 1;
  MADV_SEQUENTIAL = 2;
  MADV_WILLNEED   = 3;
  MADV_DONTNEED   = 4;

type
  mmap = class(TPyBytes)
  public
    closed: Boolean;
    FFd: Integer;                 { ours: a dup, -1 without a file }
    FAt: Int64;                   { where in the file it starts }
    FAccess, FPos: Integer;
    FShared: Boolean;
    constructor Create(fileno: Int64; length: Int64; flags: Integer = MAP_SHARED;
      prot: Integer = 3; access: Integer = ACCESS_DEFAULT; offset: Int64 = 0;
      trackfd: Boolean = True);
    procedure Check;
    procedure CheckWrite;
    procedure Load(fd: Integer; offset, len: Int64);
    procedure close;
    function read(const n: Variant): TPyBytes; overload;
    function read: TPyBytes; overload;
    function readline: TPyBytes;
    function read_byte: Integer;
    function write(b: TPyBytes): Integer;
    procedure write_byte(v: Integer);
    procedure seek(pos: Int64; whence: Integer = 0);
    function seekable: Boolean;
    function tell: Integer;
    function size: Int64;
    procedure flush(offset: Int64 = 0; size: Int64 = -1);
    procedure move(dest, src, count: Int64);
    procedure resize(newsize: Int64);
    procedure madvise(option: Integer; start: Int64 = 0; length: Int64 = -1);
    function find(sub: TPyBytes): Integer; overload;
    function find(sub: TPyBytes; const start: Variant): Integer; overload;
    function find(sub: TPyBytes; const start, stop: Variant): Integer; overload;
    function rfind(sub: TPyBytes): Integer; overload;
    function rfind(sub: TPyBytes; const start: Variant): Integer; overload;
    function rfind(sub: TPyBytes; const start, stop: Variant): Integer; overload;
    function Seek_(sub: TPyBytes; const start, stop: Variant; back: Boolean): Integer;
    function __enter__: mmap;
    procedure __exit__(const a, b, c: Variant);
    function __repr__: AnsiString;
    destructor Destroy; override;
  end;

implementation

procedure MmapUnmap(p: Pointer; len: Int64);
begin
  PalMunmap(p, len);
end;

constructor mmap.Create(fileno: Int64; length: Int64; flags: Integer; prot: Integer;
  access: Integer; offset: Int64; trackfd: Boolean);
var info: TPalFileStat;
    have: Int64;
    m: Pointer;
begin
  inherited Create(0);
  {$if declared(PyBytesSetWritable)}
  PyBytesSetWritable(Self);
  {$endif}
  closed := False;
  FFd := -1;
  if length < 0 then
    raise OverflowError.Create('memory mapped length must be positive');
  if offset < 0 then
    raise OverflowError.Create('memory mapped offset must be positive');
  if (access <> ACCESS_DEFAULT) and ((flags <> MAP_SHARED) or (prot <> 3)) then
    raise ValueError.Create('mmap can''t specify both access and flags, prot.');
  if (access < ACCESS_DEFAULT) or (access > ACCESS_COPY) then
    raise ValueError.Create('mmap invalid access parameter.');
  if access = ACCESS_DEFAULT then
  begin
    { what flags and prot say, as an access }
    if (prot and PROT_WRITE) = 0 then access := ACCESS_READ
    else if (flags and MAP_PRIVATE) <> 0 then access := ACCESS_COPY
    else access := ACCESS_WRITE;
  end;
  if (flags and MAP_ANON) <> 0 then fileno := -1;
  if fileno >= 0 then
  begin
    if PalFstat(Integer(fileno), info) <> 0 then
      pyos_raise_oserror(-9);
    have := info.Size;
    if length = 0 then
    begin
      if have = 0 then raise ValueError.Create('cannot mmap an empty file');
      if offset >= have then raise ValueError.Create('mmap offset is greater than file size');
      length := have - offset;
    end
    else if (offset > have) or (length > have - offset) then
      raise ValueError.Create('mmap length is greater than file size');
    if (offset and 4095) <> 0 then pyos_raise_oserror(-22);
  end
  else if length = 0 then
    pyos_raise_oserror(-22);
  if length > High(Integer) - 1 then
    raise OverflowError.Create('mmap: a mapping over 2 GiB does not fit a bytes object here');

  FAccess := access;
  FAt := offset;
  { one without a file is shared with the children too, whatever may be written }
  FShared := (access = ACCESS_WRITE) or ((fileno < 0) and ((flags and MAP_PRIVATE) = 0));
  m := PalMmapShared(Integer(fileno), offset, length, 3, FShared);
  if m <> nil then
  begin
    PyBytesUnmapHook := @MmapUnmap;
    FreeMem(FData);
    FData := m;
    FMapLen := length + 1;
    FLen := Integer(length);
  end
  else if FShared then
  begin
    { a file open for reading only, or no mappings here }
    pyos_raise_oserror(-13);
  end
  else
    Load(Integer(fileno), offset, length);
  if (fileno >= 0) and trackfd then FFd := PalFcntl(Integer(fileno), 1030, 0);   { F_DUPFD_CLOEXEC }
end;

{ Without a mapping: the file read into the heap. }
procedure mmap.Load(fd: Integer; offset, len: Int64);
var got, r, pos: Int64; chunk: Integer; p: PByte;
begin
  FreeMem(FData);
  GetMem(FData, len + 1);
  FLen := Integer(len);
  p := PByte(NativeInt(FData) + len);
  p^ := 0;
  pos := PalSeek(fd, 0, 1);
  if PalSeek(fd, offset, 0) < 0 then
    raise OSError.Create('mmap: cannot seek to the start of the file');
  got := 0;
  while got < len do
  begin
    if len - got > $40000000 then chunk := $40000000
    else chunk := Integer(len - got);
    r := PalRead(fd, Pointer(NativeInt(FData) + got), chunk);
    if r <= 0 then
      raise OSError.Create('mmap: the file ended or failed after '
        + IntToStr(got) + ' of ' + IntToStr(len) + ' bytes');
    got := got + r;
  end;
  if pos >= 0 then PalSeek(fd, pos, 0);
end;

procedure mmap.Check;
begin
  if closed then raise ValueError.Create('mmap closed or invalid');
end;

procedure mmap.CheckWrite;
begin
  Check;
  if FAccess = ACCESS_READ then
    raise TypeError.Create('mmap can''t modify a readonly memory map.');
end;

procedure mmap.close;
var p: PByte;
begin
  if closed then Exit;
  closed := True;
  { give the memory back now (a closed 466 MB map should not wait for the last
    reference to go), and leave a valid empty buffer for the finaliser to free }
  if FMapLen > 0 then
  begin
    PalMunmap(FData, FMapLen);
    FMapLen := 0;
  end
  else
    FreeMem(FData);
  GetMem(FData, 1);
  p := PByte(FData);
  p^ := 0;
  FLen := 0;
  if FFd >= 0 then PalClose(FFd);
  FFd := -1;
end;

destructor mmap.Destroy;
begin
  if FFd >= 0 then PalClose(FFd);
  FFd := -1;
  inherited Destroy;
end;

function mmap.read(const n: Variant): TPyBytes;
var k: Int64;
begin
  Check;
  if pyvartag(n) = 0 then k := FLen - FPos
  else
  begin
    k := pyvar_to_int(n);
    if (k < 0) or (k > FLen - FPos) then k := FLen - FPos;
  end;
  Result := pybytes_slice(Self, FPos, FPos + Integer(k));
  FPos := FPos + Integer(k);
end;

function mmap.read: TPyBytes;
begin
  Check;
  Result := pybytes_slice(Self, FPos, FLen);
  FPos := FLen;
end;

function mmap.readline: TPyBytes;
var e: Integer;
begin
  Check;
  e := FPos;
  while (e < FLen) and (PByte(NativeInt(FData) + e)^ <> 10) do Inc(e);
  if e < FLen then Inc(e);
  Result := pybytes_slice(Self, FPos, e);
  FPos := e;
end;

function mmap.read_byte: Integer;
begin
  Check;
  if FPos >= FLen then raise ValueError.Create('read byte out of range');
  Result := PByte(NativeInt(FData) + FPos)^;
  Inc(FPos);
end;

function mmap.write(b: TPyBytes): Integer;
begin
  CheckWrite;
  if b.FLen > FLen - FPos then raise ValueError.Create('data out of range');
  System.Move(b.FData^, PByte(NativeInt(FData) + FPos)^, b.FLen);
  FPos := FPos + b.FLen;
  Result := b.FLen;
end;

procedure mmap.write_byte(v: Integer);
var p: PByte;
begin
  CheckWrite;
  if FPos >= FLen then raise ValueError.Create('write byte out of range');
  p := PByte(NativeInt(FData) + FPos);
  p^ := v;
  Inc(FPos);
end;

procedure mmap.seek(pos: Int64; whence: Integer);
begin
  Check;
  if whence = 1 then pos := pos + FPos
  else if whence = 2 then pos := pos + FLen
  else if whence <> 0 then raise ValueError.Create('unknown seek type');
  if (pos < 0) or (pos > FLen) then raise ValueError.Create('seek out of range');
  FPos := Integer(pos);
end;

function mmap.seekable: Boolean;
begin
  Result := True;
end;

function mmap.tell: Integer;
begin
  Check;
  Result := FPos;
end;

function mmap.size: Int64;
var info: TPalFileStat;
begin
  Check;
  if FFd < 0 then begin Result := FLen; Exit; end;
  if PalFstat(FFd, info) <> 0 then pyos_raise_oserror(-9);
  Result := info.Size;
end;

procedure mmap.flush(offset: Int64; size: Int64);
begin
  Check;
  if size < 0 then size := FLen - offset;
  if (offset < 0) or (size < 0) or (offset + size > FLen) then
    raise ValueError.Create('flush values out of range');
  if (FAccess = ACCESS_READ) or (FAccess = ACCESS_COPY) or (FMapLen = 0) then Exit;
  if (offset and 4095) <> 0 then pyos_raise_oserror(-22);
  if PalMsync(Pointer(NativeInt(FData) + offset), size) < 0 then
    pyos_raise_oserror(-22);
end;

procedure mmap.move(dest, src, count: Int64);
begin
  CheckWrite;
  if (dest < 0) or (src < 0) or (count < 0) or (FLen - dest < count) or (FLen - src < count) then
    raise ValueError.Create('source, destination, or count out of range');
  System.Move(PByte(NativeInt(FData) + src)^, PByte(NativeInt(FData) + dest)^, count);
end;

procedure mmap.resize(newsize: Int64);
var m: Pointer; keep: Int64;
begin
  Check;
  if (FAccess = ACCESS_READ) or (FAccess = ACCESS_COPY) then
    raise TypeError.Create('mmap can''t resize a readonly or copy-on-write memory map.');
  if newsize < 0 then raise ValueError.Create('new size out of range');
  if newsize = 0 then pyos_raise_oserror(-22);
  if newsize > High(Integer) - 1 then raise ValueError.Create('new size out of range');
  if FFd >= 0 then
    if PalFtruncate(FFd, FAt + newsize) < 0 then pyos_raise_oserror(-22);
  m := PalMmapShared(FFd, FAt, newsize, 3, True);
  if m = nil then pyos_raise_oserror(-12);
  if FFd < 0 then
  begin
    keep := FLen;
    if newsize < keep then keep := newsize;
    System.Move(FData^, m^, keep);
  end;
  PalMunmap(FData, FMapLen);
  FData := m;
  FMapLen := newsize + 1;
  FLen := Integer(newsize);
  if FPos > FLen then FPos := FLen;
end;

{ Advice: there is nothing a program could see of it. }
procedure mmap.madvise(option: Integer; start: Int64; length: Int64);
begin
  Check;
  if (start < 0) or (start >= FLen) then raise ValueError.Create('madvise start out of bounds');
end;

function mmap.Seek_(sub: TPyBytes; const start, stop: Variant; back: Boolean): Integer;
var a, b, i, k: Int64; hit: Boolean;
begin
  Check;
  Result := -1;
  { from where it stands, not from the start }
  if pyvartag(start) = 0 then a := FPos else a := pyvar_to_int(start);
  if pyvartag(stop) = 0 then b := FLen else b := pyvar_to_int(stop);
  if a < 0 then a := a + FLen;
  if a < 0 then a := 0;
  if a > FLen then a := FLen;
  if b < 0 then b := b + FLen;
  if b < 0 then b := 0;
  if b > FLen then b := FLen;
  if back then i := b - sub.FLen else i := a;
  while (i >= a) and (i + sub.FLen <= b) do
  begin
    hit := True;
    k := 0;
    while hit and (k < sub.FLen) do
    begin
      hit := PByte(NativeInt(FData) + i + k)^ = PByte(NativeInt(sub.FData) + k)^;
      Inc(k);
    end;
    if hit then begin Result := Integer(i); Exit; end;
    if back then Dec(i) else Inc(i);
  end;
end;

function mmap.find(sub: TPyBytes): Integer;
begin
  Result := Seek_(sub, pynone, pynone, False);
end;

function mmap.find(sub: TPyBytes; const start: Variant): Integer;
begin
  Result := Seek_(sub, start, pynone, False);
end;

function mmap.find(sub: TPyBytes; const start, stop: Variant): Integer;
begin
  Result := Seek_(sub, start, stop, False);
end;

function mmap.rfind(sub: TPyBytes): Integer;
begin
  Result := Seek_(sub, pynone, pynone, True);
end;

function mmap.rfind(sub: TPyBytes; const start: Variant): Integer;
begin
  Result := Seek_(sub, start, pynone, True);
end;

function mmap.rfind(sub: TPyBytes; const start, stop: Variant): Integer;
begin
  Result := Seek_(sub, start, stop, True);
end;

function mmap.__enter__: mmap;
begin
  __enter__ := Self;
end;

procedure mmap.__exit__(const a, b, c: Variant);
begin
  close;
end;

function mmap.__repr__: AnsiString;
var acc: AnsiString;
begin
  if closed then begin Result := '<mmap.mmap closed=True>'; Exit; end;
  case FAccess of
    ACCESS_READ: acc := 'ACCESS_READ';
    ACCESS_COPY: acc := 'ACCESS_COPY';
  else acc := 'ACCESS_WRITE';
  end;
  Result := '<mmap.mmap closed=False, access=' + acc + ', length=' + IntToStr(FLen) +
            ', pos=' + IntToStr(FPos) + ', offset=' + IntToStr(FAt) + '>';
end;

end.
