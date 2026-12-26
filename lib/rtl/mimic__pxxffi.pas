{ SPDX-License-Identifier: 0BSD }
unit mimic__pxxffi;
{$MODE PXX}
{ What lib/rtl/mimic_ctypes.py needs below Python: raw memory, the dynamic
  loader, a call of any C function with a list of arguments, and C function
  pointers that call back into Python. Calls and callbacks follow the System V
  ABI of x86-64; on other targets they raise and the rest works. }

interface

uses pylib;

const
  FFI_CALLS = {$ifdef CPUX86_64} 1 {$else} 0 {$endif};

type
  { a block of C memory, zeroed, freed with its object }
  TFfiMem = class
  public
    P: Int64;
    N: Int64;
    constructor Create(size: Int64);
    destructor Destroy; override;
  end;
  { a callback's slot, given back with its object }
  TFfiCode = class
  public
    P: Int64;
    Slot: Integer;
    destructor Destroy; override;
  end;

function ffi_new(size: Int64): TFfiMem;
function ffi_get(at: Int64; code: Integer): Variant;
procedure ffi_put(at: Int64; code: Integer; const v: Variant);
function ffi_put_plain(at: Int64; code: Integer; const v: Variant): Boolean;
function ffi_quick(fn: Int64; args: TPyList; const codes: Variant; rcode: Integer; useerrno: Boolean;
                   const miss: Variant): Variant;
procedure ffi_move(dst, src, n: Int64);
procedure ffi_fill(dst: Int64; c: Integer; n: Int64);
function ffi_strlen(at: Int64): Int64;
function ffi_wcslen(at: Int64): Int64;
function ffi_bytes(at, n: Int64): TPyBytes;
function ffi_data(const b: Variant): Int64;
function ffi_calls: Integer;
function ffi_single(d: Double): Double;
function ffi_open(const name: AnsiString; mode: Integer): Int64;
function ffi_self(mode: Integer): Int64;
function ffi_sym(h: Int64; const name: AnsiString): Int64;
function ffi_close(h: Int64): Integer;
function ffi_error: AnsiString;
function ffi_errno: Integer;
procedure ffi_set_errno(e: Integer);
procedure ffi_call(fn: Int64; args: TPyList; ret: Int64; useerrno: Boolean);
function ffi_callback(const f: Variant): TFfiCode;
procedure ffi_class_times(const f, g: Variant);

implementation

type
  PB = ^Byte;
  PI1 = ^ShortInt;
  PI2 = ^SmallInt;
  PW2 = ^Word;
  PI4 = ^LongInt;
  PW4 = ^LongWord;
  PI8 = ^Int64;
  PF4 = ^Single;
  PF8 = ^Double;

function At_(a: Int64): Pointer;
begin
  Result := Pointer(NativeInt(a));
end;

constructor TFfiMem.Create(size: Int64);
var q: Pointer;
begin
  N := size;
  GetMem(q, size + 8);
  FillChar(q^, size + 8, 0);
  P := Int64(NativeUInt(q));
end;

destructor TFfiMem.Destroy;
begin
  if P <> 0 then FreeMem(At_(P));
  P := 0;
end;

function ffi_new(size: Int64): TFfiMem;
begin
  Result := TFfiMem.Create(size);
end;

{ codes: 1 2 4 8 signed, 11 12 14 18 unsigned, 24 float, 28 double, 31 bool }
function ffi_get(at: Int64; code: Integer): Variant;
begin
  case code of
    1: Result := Int64(PI1(At_(at))^);
    2: Result := Int64(PI2(At_(at))^);
    4: Result := Int64(PI4(At_(at))^);
    8: Result := PI8(At_(at))^;
    11: Result := Int64(PB(At_(at))^);
    12: Result := Int64(PW2(At_(at))^);
    14: Result := Int64(PW4(At_(at))^);
    18: Result := PI8(At_(at))^;      { the Python side adds 2**64 }
    24: Result := Double(PF4(At_(at))^);
    28: Result := PF8(At_(at))^;
    31: Result := PB(At_(at))^ <> 0;
  else
    raise ValueError.Create('ctypes: no such code');
  end;
end;

procedure ffi_put(at: Int64; code: Integer; const v: Variant);
var n: Int64; d: Double;
begin
  if (code = 24) or (code = 28) then
  begin
    d := pyvar_to_float(v);
    if code = 24 then PF4(At_(at))^ := d else PF8(At_(at))^ := d;
    Exit;
  end;
  n := pyvar_to_int(v);
  case code of
    1, 11, 31: PB(At_(at))^ := Byte(n and 255);
    2, 12: PW2(At_(at))^ := Word(n and 65535);
    4, 14: PW4(At_(at))^ := LongWord(n and Int64($FFFFFFFF));
    8, 18: PI8(At_(at))^ := n;
  end;
end;

{ v at a member of a plain number type, when it is a plain number; False: the
  long way round. code 0 is any other type. }
function ffi_put_plain(at: Int64; code: Integer; const v: Variant): Boolean;
var q: PPyVarRec; d: Double;
begin
  q := PPyVarRec(@v);
  Result := False;
  if (q^.VType < 1) or (q^.VType > 4) then Exit;
  if (code = 24) or (code = 28) then
  begin
    if q^.VType = 3 then d := PF8(@q^.Payload)^ else d := q^.Payload;
    if code = 24 then PF4(At_(at))^ := d else PF8(At_(at))^ := d;
  end
  else if q^.VType = 3 then Exit
  else
    case code of
      1, 11: PB(At_(at))^ := Byte(q^.Payload and 255);
      2, 12: PW2(At_(at))^ := Word(q^.Payload and 65535);
      4, 14: PI4(At_(at))^ := LongInt(q^.Payload and Int64($FFFFFFFF));
      8, 18: PI8(At_(at))^ := q^.Payload;
    else
      Exit;
    end;
  Result := True;
end;

procedure ffi_move(dst, src, n: Int64);
begin
  if n > 0 then Move(At_(src)^, At_(dst)^, n);
end;

procedure ffi_fill(dst: Int64; c: Integer; n: Int64);
begin
  if n > 0 then FillChar(At_(dst)^, n, c and 255);
end;

function ffi_strlen(at: Int64): Int64;
var p: PChar;
begin
  p := PChar(At_(at));
  Result := 0;
  while p[Result] <> #0 do Inc(Result);
end;

function ffi_wcslen(at: Int64): Int64;
begin
  Result := 0;
  while PW4(At_(at + Result * 4))^ <> 0 do Inc(Result);
end;

function ffi_bytes(at, n: Int64): TPyBytes;
begin
  Result := TPyBytes.Create(Integer(n));
  if n > 0 then Move(At_(at)^, Result.FData^, n);
end;

{ where a bytes object's bytes are }
function ffi_data(const b: Variant): Int64;
var o: TObject;
begin
  o := TObject(pyvarobj(b));
  Result := 0;
  if (o <> nil) and (o is TPyBytes) then Result := Int64(NativeUInt(TPyBytes(o).FData));
end;

function ffi_calls: Integer;
begin
  Result := FFI_CALLS;
end;

{ a double register that holds d as a C float }
function ffi_single(d: Double): Double;
var w: array[0..1] of Single;
begin
  w[0] := d;
  w[1] := 0;
  Result := PF8(@w)^;
end;

var FTimes, FField: Variant;

function FieldHook(const c: Variant; const n: Variant): Variant;
begin
  Result := pyvar_callv2(FField, c, n);
end;

function TimesHook(const c: Variant; const n: Variant): Variant;
begin
  Result := pyvar_callv2(FTimes, c, n);
end;

procedure ffi_class_times(const f, g: Variant);
begin
  FField := g;
  PyClassField := @FieldHook;
  FTimes := f;
  PyClassTimes := @TimesHook;
end;

{$ifdef CPUX86_64}

function c_dlopen(n: PChar; f: Integer): Pointer; cdecl; external 'libc.so.6' name 'dlopen';
function c_dlsym(h: Pointer; n: PChar): Pointer; cdecl; external 'libc.so.6' name 'dlsym';
function c_dlclose(h: Pointer): Integer; cdecl; external 'libc.so.6' name 'dlclose';
function c_dlerror: PChar; cdecl; external 'libc.so.6' name 'dlerror';
function c_errno: PI4; cdecl; external 'libc.so.6' name '__errno_location';
function c_mmap(a: Pointer; n: NativeInt; prot, flags, fd: Integer; off: Int64): Pointer; cdecl; external 'libc.so.6' name 'mmap';
function c_mprotect(a: Pointer; n: NativeInt; prot: Integer): Integer; cdecl; external 'libc.so.6' name 'mprotect';

function ffi_open(const name: AnsiString; mode: Integer): Int64;
begin
  Result := Int64(NativeUInt(c_dlopen(PChar(name), mode)));
end;

function ffi_self(mode: Integer): Int64;
begin
  Result := Int64(NativeUInt(c_dlopen(nil, mode)));
end;

function ffi_sym(h: Int64; const name: AnsiString): Int64;
begin
  Result := Int64(NativeUInt(c_dlsym(At_(h), PChar(name))));
end;

function ffi_close(h: Int64): Integer;
begin
  Result := c_dlclose(At_(h));
end;

function ffi_error: AnsiString;
var p: PChar;
begin
  p := c_dlerror();
  Result := '';
  if p <> nil then Result := AnsiString(p);
end;

type
  PCall = ^TCall;
  TCall = record
    I: array[0..5] of Int64;       { rdi rsi rdx rcx r8 r9 }
    F: array[0..7] of Double;      { xmm0..xmm7 }
    N: Int64;                      { words on the stack }
    W: Pointer;
    RI, RJ: Int64;                 { rax rdx, back }
    RF, RG: Double;                { xmm0 xmm1, back }
  end;

{ The call itself. The compiler gives a routine with an asm body a frame, so
  the end only has to put the stack back where it was. }
procedure RawCall(fn: Pointer; b: PCall); assembler;
asm
  push rbx
  push r12
  mov r12, rsp
  mov rbx, rsi
  mov r11, rdi
  mov rcx, [rbx+112]
  mov rdx, [rbx+120]
  and rsp, -16
  mov rax, rcx
  and rax, 1
  shl rax, 3
  sub rsp, rax
ffi_push:
  test rcx, rcx
  jz ffi_pushed
  sub rcx, 1
  mov rax, [rdx+rcx*8]
  push rax
  jmp ffi_push
ffi_pushed:
  mov rdi, [rbx]
  mov rsi, [rbx+8]
  mov rdx, [rbx+16]
  mov rcx, [rbx+24]
  mov r8, [rbx+32]
  mov r9, [rbx+40]
  movsd xmm0, [rbx+48]
  movsd xmm1, [rbx+56]
  movsd xmm2, [rbx+64]
  movsd xmm3, [rbx+72]
  movsd xmm4, [rbx+80]
  movsd xmm5, [rbx+88]
  movsd xmm6, [rbx+96]
  movsd xmm7, [rbx+104]
  mov eax, 8
  db $41, $FF, $D3
  mov [rbx+128], rax
  mov [rbx+136], rdx
  movsd [rbx+144], xmm0
  movsd [rbx+152], xmm1
  mov rsp, r12
  pop r12
  pop rbx
end;

var FErrno: Integer = 0;

function ffi_errno: Integer;
begin
  Result := FErrno;
end;

procedure ffi_set_errno(e: Integer);
begin
  FErrno := e;
end;

{ args holds an int or a float for each argument, and for a struct by value a
  tuple of its words (in registers when all fit) or bytes (always on the
  stack). ret takes rax, rdx, xmm0, xmm1. }
procedure ffi_call(fn: Int64; args: TPyList; ret: Int64; useerrno: Boolean);
var c: TCall; w: array of Int64; k, m, ni, nf, nw, a, b, e: Integer;
    q, r: PPyVarRec; l: TPyList; y: TPyBytes;

  procedure Word_(x: Int64);
  begin
    if nw >= Length(w) then SetLength(w, nw * 2 + 16);
    w[nw] := x;
    Inc(nw);
  end;

begin
  FillChar(c, SizeOf(c), 0);
  ni := 0;
  nf := 0;
  nw := 0;
  SetLength(w, 16);
  for k := 0 to Integer(args.FLen) - 1 do
  begin
    q := PPyVarRec(NativeInt(args.FItems) + k * 16);
    if q^.VType = 3 then
    begin
      if nf < 8 then begin c.F[nf] := PF8(@q^.Payload)^; Inc(nf); end
      else Word_(q^.Payload);
    end
    else if q^.VType <> 7 then
    begin
      if ni < 6 then begin c.I[ni] := q^.Payload; Inc(ni); end
      else Word_(q^.Payload);
    end
    else if TObject(At_(q^.Payload)) is TPyBytes then
    begin
      y := TPyBytes(At_(q^.Payload));
      for m := 0 to (y.FLen + 7) div 8 - 1 do Word_(PI8(NativeInt(y.FData) + m * 8)^);
    end
    else
    begin
      l := TPyList(At_(q^.Payload));
      a := 0;
      b := 0;
      for m := 0 to Integer(l.FLen) - 1 do
        if PPyVarRec(NativeInt(l.FItems) + m * 16)^.VType = 3 then Inc(b) else Inc(a);
      for m := 0 to Integer(l.FLen) - 1 do
      begin
        r := PPyVarRec(NativeInt(l.FItems) + m * 16);
        if (ni + a > 6) or (nf + b > 8) then Word_(r^.Payload)
        else if r^.VType = 3 then begin c.F[nf] := PF8(@r^.Payload)^; Inc(nf); Dec(b); end
        else begin c.I[ni] := r^.Payload; Inc(ni); Dec(a); end;
      end;
    end;
  end;
  c.N := nw;
  c.W := @w[0];
  if useerrno then
  begin
    e := c_errno()^;
    c_errno()^ := FErrno;
  end;
  RawCall(At_(fn), @c);
  if useerrno then
  begin
    FErrno := c_errno()^;
    c_errno()^ := e;
  end;
  if ret <> 0 then
  begin
    PI8(At_(ret))^ := c.RI;
    PI8(At_(ret + 8))^ := c.RJ;
    PF8(At_(ret + 16))^ := c.RF;
    PF8(At_(ret + 24))^ := c.RG;
  end;
end;

{ A call with plain numbers, bytes and None only: codes says what each argument
  is declared as (None: nothing is), rcode what comes back (0 for None). miss
  is the answer when something else is asked, and nothing was done then. }
function ffi_quick(fn: Int64; args: TPyList; const codes: Variant; rcode: Integer; useerrno: Boolean;
                   const miss: Variant): Variant;
var c: TCall; k, ni, nf, nc, code, e: Integer; q: PPyVarRec; l: TPyList; u: Int64;
begin
  Result := miss;
  l := nil;
  nc := 0;
  if PPyVarRec(@codes)^.VType = 7 then
  begin
    l := TPyList(pyvarobj(codes));
    nc := Integer(l.FLen);
  end;
  if (fn = 0) or (args.FLen > 6) or (args.FLen < nc) then Exit;
  ni := 0;
  nf := 0;
  c.N := 0;
  c.W := nil;
  for k := 0 to Integer(args.FLen) - 1 do
  begin
    q := PPyVarRec(NativeInt(args.FItems) + k * 16);
    code := 0;
    if k < nc then code := Integer(PPyVarRec(NativeInt(l.FItems) + k * 16)^.Payload);
    if code < 0 then Exit;
    if (code = 24) or (code = 28) then
    begin
      if (q^.VType < 1) or (q^.VType > 4) then Exit;
      if q^.VType = 3 then c.F[nf] := PF8(@q^.Payload)^ else c.F[nf] := q^.Payload;
      if code = 24 then c.F[nf] := ffi_single(c.F[nf]);
      Inc(nf);
      Continue;
    end;
    u := q^.Payload;
    case q^.VType of
      0: if (code = 0) or (code > 50) then u := 0 else Exit;
      1, 2, 4:
        case code of
          0, 4: u := Int64(LongInt(u and Int64($FFFFFFFF)));
          14: u := u and Int64($FFFFFFFF);
          8, 18, 58: ;
        else
          Exit;
        end;
      7:
        if ((code = 0) or (code = 51) or (code = 58)) and (TObject(At_(u)) is TPyBytes) and
           not TPyBytes(At_(u)).FIsByteArray and (TPyBytes(At_(u)).FViewOf = nil) then
          u := Int64(NativeUInt(TPyBytes(At_(u)).FData))
        else
          Exit;
    else
      Exit;
    end;
    c.I[ni] := u;
    Inc(ni);
  end;
  for k := nf to 7 do c.F[k] := 0;
  for k := ni to 5 do c.I[k] := 0;
  if useerrno then
  begin
    e := c_errno()^;
    c_errno()^ := FErrno;
  end;
  RawCall(At_(fn), @c);
  if useerrno then
  begin
    FErrno := c_errno()^;
    c_errno()^ := e;
  end;
  if rcode = 0 then Result := pynone
  else if (rcode = 24) or (rcode = 28) then Result := ffi_get(Int64(NativeUInt(@c.RF)), rcode)
  else Result := ffi_get(Int64(NativeUInt(@c.RI)), rcode);
end;

{ ---- C function pointers: a page of stubs, each of which loads its number and
  goes to Enter, which saves the argument registers and calls Python }

const
  STUB = 40;
  PER = 100;

var
  FFuncs: array of Variant;
  FFree: array of Integer;
  FNFree: Integer = 0;
  FPages: array of Int64;

{ b: rdi rsi rdx rcx r8 r9, xmm0..7, the address of the stack's arguments, and
  the answer: rax, rdx, xmm0, xmm1 }
procedure CbRun(slot: Int64; b: Int64); cdecl;
var f, r, a: Variant;
begin
  f := FFuncs[slot];
  a := b;
  r := pyvar_callv1(f, a);
end;

procedure Enter; assembler;
asm
  push rbx
  push r12
  push r13
  push r14
  push r15
  mov r12, rsp
  sub rsp, 208
  and rsp, -16
  mov [rsp], rdi
  mov [rsp+8], rsi
  mov [rsp+16], rdx
  mov [rsp+24], rcx
  mov [rsp+32], r8
  mov [rsp+40], r9
  movsd [rsp+48], xmm0
  movsd [rsp+56], xmm1
  movsd [rsp+64], xmm2
  movsd [rsp+72], xmm3
  movsd [rsp+80], xmm4
  movsd [rsp+88], xmm5
  movsd [rsp+96], xmm6
  movsd [rsp+104], xmm7
  lea rcx, [rbp+16]
  mov [rsp+112], rcx
  mov rdi, r10
  mov rsi, rsp
  mov rbx, rsp
  db $FF, $D0
  mov rax, [rbx+120]
  mov rdx, [rbx+128]
  movsd xmm0, [rbx+136]
  movsd xmm1, [rbx+144]
  mov rsp, r12
  pop r15
  pop r14
  pop r13
  pop r12
  pop rbx
end;

procedure MorePages;
var p: Pointer; q: Int64; k, base: Integer;
begin
  p := c_mmap(nil, 4096, 3, $22, -1, 0);
  if NativeInt(p) = -1 then raise MemoryError.Create('ctypes: no memory for callbacks');
  base := Length(FPages) * PER;
  SetLength(FPages, Length(FPages) + 1);
  FPages[Length(FPages) - 1] := Int64(NativeUInt(p));
  SetLength(FFuncs, base + PER);
  SetLength(FFree, base + PER);
  for k := PER - 1 downto 0 do
  begin
    q := Int64(NativeUInt(p)) + k * STUB;
    { mov r10, slot; mov rax, CbRun; mov r11, Enter; jmp r11 }
    PW2(At_(q))^ := $BA49;
    PI8(At_(q + 2))^ := base + k;
    PW2(At_(q + 10))^ := $B848;
    PI8(At_(q + 12))^ := Int64(NativeUInt(@CbRun));
    PW2(At_(q + 20))^ := $BB49;
    PI8(At_(q + 22))^ := Int64(NativeUInt(@Enter));
    PB(At_(q + 30))^ := $41;
    PW2(At_(q + 31))^ := $E3FF;
    FFree[FNFree] := base + k;
    Inc(FNFree);
  end;
  if c_mprotect(p, 4096, 5) <> 0 then raise MemoryError.Create('ctypes: callbacks are not allowed here');
end;

function ffi_callback(const f: Variant): TFfiCode;
begin
  if FNFree = 0 then MorePages;
  Dec(FNFree);
  Result := TFfiCode.Create;
  Result.Slot := FFree[FNFree];
  FFuncs[Result.Slot] := f;
  Result.P := FPages[Result.Slot div PER] + (Result.Slot mod PER) * STUB;
end;

destructor TFfiCode.Destroy;
begin
  if P <> 0 then
  begin
    FFuncs[Slot] := pynone;
    FFree[FNFree] := Slot;
    Inc(FNFree);
  end;
end;

{$else}

procedure NoCalls;
begin
  raise OSError.Create('ctypes: C functions can only be called on x86-64 in this build');
end;

function ffi_open(const name: AnsiString; mode: Integer): Int64;
begin
  NoCalls;
  Result := 0;
end;

function ffi_self(mode: Integer): Int64;
begin
  Result := 0;
end;

function ffi_sym(h: Int64; const name: AnsiString): Int64;
begin
  Result := 0;
end;

function ffi_close(h: Int64): Integer;
begin
  Result := 0;
end;

function ffi_error: AnsiString;
begin
  Result := '';
end;

function ffi_errno: Integer;
begin
  Result := 0;
end;

procedure ffi_set_errno(e: Integer);
begin
end;

procedure ffi_call(fn: Int64; args: TPyList; ret: Int64; useerrno: Boolean);
begin
  NoCalls;
end;

function ffi_quick(fn: Int64; args: TPyList; const codes: Variant; rcode: Integer; useerrno: Boolean;
                   const miss: Variant): Variant;
begin
  Result := miss;
end;

function ffi_callback(const f: Variant): TFfiCode;
begin
  NoCalls;
  Result := nil;
end;

destructor TFfiCode.Destroy;
begin
end;

{$endif}

end.
