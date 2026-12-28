{ SPDX-License-Identifier: Zlib }
unit mimic_array;
{$MODE PXX}   { our dialect; the FPC-parity strict-* flags do not judge this file }
{ Python's `array` module — a flat, typed, fixed-width numeric buffer.

  `import array` RESOLVES here through the NilPy import resolver's `mimic_`
  fallback, so no file in the tree carries the stdlib's name and `--no-shims`
  can turn the substitution into an error. See devdocs/dev/python-compat-tiers.md.

  THE CLASS IS SPELLED `array_`, NOT `array`. CPython's module exports one
  public name and it is the module's own: `array.array`. `array` is a Pascal
  reserved word, so no unit can declare a class of that name; the trailing
  underscore is the convention the qualified-member mapper already applies
  (`tk.END` -> END_, PyMapReservedMember). A NilPy program writes
  `array.array("h")` and never sees this spelling. Until this shim was written
  that mapping reached the value and call paths but NOT the constructor path,
  where `array.array("h")` silently evaluated to 104 — ord('h') — and then
  segfaulted; fixed in the same commit.

  WHY THIS IS A PASCAL SHIM AND NOT A `.py` ONE. The resolver does not care
  which language a `mimic_` unit is written in — mimic_codecs, mimic_string and
  mimic_urllib_request are Pascal, mimic_bisect and mimic_copy are Python — so
  the choice is free and is decided by the work. This module's entire job is
  reinterpreting one byte buffer as int16/float32/…, which Pascal does with a
  pointer cast and which pure Python can only do by hand-rolling IEEE-754. A
  `.py` shim would also have needed `struct`, which does not exist here yet.

  `buffer_info`'s address is the storage's.

  ENDIANNESS. The buffer is always the HOST's byte order, exactly as CPython's
  is; `byteswap` reverses each element in place and is the only thing that
  changes it. That is what makes the `struct.pack("<h",1) != struct.pack("=h",1)`
  idiom real programs use behave the same way here. }

interface

uses sysutils, pylib, pyeval;     { Exception is pylib's }

type
  { Typed pointers for the reinterpretation. Declared locally rather than
    assumed from the RTL so this unit states its own requirements. }
  PA_I8  = ^ShortInt;   PA_U8  = ^Byte;
  PA_I16 = ^SmallInt;   PA_U16 = ^Word;
  PA_I32 = ^LongInt;    PA_U32 = ^LongWord;
  PA_I64 = ^Int64;      PA_U64 = ^QWord;
  PA_F32 = ^Single;     PA_F64 = ^Double;

  { `array.array(typecode[, initializer])`. }
  array_ = class
  public
    { CPython exposes both of these as read-only attributes and real programs
      READ them — world.py refuses a file whose `itemsize != 2` rather than
      decoding it wrong — so they are plain public fields. }
    typecode: AnsiString;
    itemsize: Integer;
    FLen: Integer;       { element COUNT, not byte count }
    FCap: Integer;       { BYTES allocated at FData }
    FData: Pointer;
    FIsFloat: Boolean;
    FSigned: Boolean;
    FShared: Boolean;

    { `array("h", b"..")` takes raw bytes, `array("h", [1, 2])` values: which
      it is depends on the value, so one constructor takes any. }
    constructor Create(const tc: AnsiString); overload;
    constructor Create(const tc: AnsiString; const init: Variant); overload;
    destructor Destroy; override;

    { Not part of the Python surface — the storage primitives the methods below
      share. Public only because this dialect's classes have no private section
      (neither pylib nor any existing mimic_ unit uses one). }
    procedure SetTc(const tc: AnsiString);
    procedure SetCount(n: Integer);
    function ByteAt(i: Integer): NativeInt;

    procedure frombytes(b: TPyBytes);
    function tobytes: TPyBytes;
    function __bytes__: TPyBytes;   { bytes(a): its memory, as the buffer protocol has it }
    { the storage itself, for memoryview (mimic__pxxview). An array that grows
      after this leaves the old block to the views }
    function pxx_storage: TPyBytes;
    procedure byteswap;
    procedure append(const v: Variant);
    procedure extend(const v: Variant);
    procedure fromlist(const v: Variant);
    procedure insert(i: Integer; const v: Variant);
    function pop(i: Integer = -1): Variant;
    procedure remove(const v: Variant);
    procedure reverse;
    procedure clear;
    function index(const v: Variant; start: Integer = 0; stop: Integer = $7FFFFFFF): Integer;
    function count(const v: Variant): Integer;
    function tolist: TPyList;
    function tounicode: AnsiString;
    procedure fromunicode(const t: AnsiString);
    procedure tofile(const f: Variant);
    procedure fromfile(const f: Variant; n: Integer);
    function buffer_info: TPyList;
    function __copy__: Variant;
    function __deepcopy__(const memo: Variant): Variant;
    function __iter__: TPyIter;
    function __contains__(const v: Variant): Boolean;
    function __repr__: AnsiString;
    function __eq__(const o: Variant): Boolean;
    function __ne__(const o: Variant): Boolean;
    function __lt__(const o: Variant): Boolean;
    function __le__(const o: Variant): Boolean;
    function __gt__(const o: Variant): Boolean;
    function __ge__(const o: Variant): Boolean;
    function __add__(const o: Variant): Variant;
    function __iadd__(const o: Variant): Variant;
    function __mul__(const n: Variant): Variant;
    function __rmul__(const n: Variant): Variant;
    function __imul__(const n: Variant): Variant;
    function __delitem__(const k: Variant): Integer;
    function Same: array_;                { a new one of this typecode }
    procedure CheckIndex(var i: Integer; const what: AnsiString);
    procedure RemoveAt(i: Integer);
    function Compare(const o: Variant; const op: AnsiString): Integer;
    { `len(a)`. A class that is not one of pylib's own containers is measured by
      `__len__` and by nothing else — without it the overload matcher silently
      picks the TPyList overload and reads a length off whatever bytes sit at
      that offset (bug-nilpy-dunder-protocols-ignored-fall-back-to-handle-
      arithmetic). The name is the Python one because that is what the frontend
      looks up. }
    function __len__: Integer;

    function at(i: Integer): Variant;
    procedure put(i: Integer; const v: Variant);
    { `a[i]` WHEN THE RECEIVER ARRIVES AS A VARIANT rather than as a
      statically-typed local -- an attribute (`self.values[row]`), an element
      of a container, an unannotated parameter.  The default property below is
      resolved by the FRONTEND against a known class and cannot fire there;
      pyvar_getitem has only the handle, and it looks for `__getitem__` in the
      class RTTI (PyUserArithCall1 / PyUserSetitemCall) -- the same route
      `__len__` above already takes, and the reason that one is spelled with
      the Python name too.

      Without these, `array.array` was subscriptable only where the compiler
      knew the type: world.py's Grid.at reads `self.values[row]` four times per
      bilinear sample and every one of them raised
      `TypeError: object is not subscriptable`, which lekkerzeilen's tile
      loader caught and reported per tile as
      `tile (86, 220): object is not subscriptable`.

      The signatures are dictated by the dispatchers and are not free: arity 2
      and 3, every non-self parameter a Variant, and a RetKind they recognise
      -- so __setitem__ is a FUNCTION returning an Integer nobody reads, since
      a procedure has no return ABI to dispatch on. }
    function __getitem__(const k: Variant): Variant;
    function __setitem__(const k, v: Variant): Integer;
    { `a[i]` read and write. Variant rather than two typed properties because
      one buffer answers in Int64 for ten typecodes and in Double for two, and
      which it is is a RUNTIME property of the instance. }
    property Items[i: Integer]: Variant read at write put; default;
  end;

{ EXPORTED so mimic_struct can read the same twelve rows rather than carry its
  own copy. See the implementation for why one table serves both modules: our
  fixed widths ARE struct's standard sizes. }
function PyTypecode(c: Char; var size: Integer; var isFloat: Boolean;
                    var signed: Boolean): Boolean;

const
  typecodes: AnsiString = 'bBuwhHiIlLqQfd';

implementation

function PyTypecode(c: Char; var size: Integer; var isFloat: Boolean;
                    var signed: Boolean): Boolean;
{ The typecode table, in ONE place, and it is now shared with mimic_struct.

  It was a `case` inside array_.SetTc until 2026-09-10, when the struct shim
  needed the same twelve rows. Copying them would have been the obvious move
  and would have put the DIVERGENCE NOTE below into two files that must agree
  and have no way to notice when they stop.

  CPython's sizes are the C ones, so `l`/`L` are 8 bytes on LP64 and 4 on
  Windows; ours are fixed at 4. That is deliberate — a program that writes a
  file with `l` and reads it back on another machine wants the width it wrote
  — and `itemsize` reports what we actually use, so the `itemsize != 2` guard
  real code writes still tells the truth about this buffer. It also happens to
  be exactly what `struct` means by a STANDARD size, which is why one table
  serves both: struct's standard `l` IS 4 bytes.

  Returns False for a code it does not know, leaving the outputs untouched, so
  each caller can raise the error ITS module's users expect — ValueError from
  array, struct.error from struct. }
begin
  PyTypecode := True;
  isFloat := False;
  signed := True;
  case c of
    'b': size := 1;
    'B': begin size := 1; signed := False; end;
    'u': begin size := 4; signed := False; end;   { Py_UCS4 — array only }
    'w': begin size := 4; signed := False; end;   { the same, array only }
    'h': size := 2;
    'H': begin size := 2; signed := False; end;
    'i': size := 4;
    'I': begin size := 4; signed := False; end;
    'l': size := 4;
    'L': begin size := 4; signed := False; end;
    'q': size := 8;
    'Q': begin size := 8; signed := False; end;
    'f': begin size := 4; isFloat := True; end;
    'd': begin size := 8; isFloat := True; end;
  else
    PyTypecode := False;
  end;
end;

procedure array_.SetTc(const tc: AnsiString);
begin
  typecode := tc;
  itemsize := 0;
  FIsFloat := False;
  FSigned := True;
  FLen := 0;
  FCap := 0;
  FData := nil;
  if Length(tc) = 1 then
    if not PyTypecode(tc[1], itemsize, FIsFloat, FSigned) then itemsize := 0
    { C's long, where struct's standard one has 4 bytes }
    else if (tc = 'l') or (tc = 'L') then itemsize := SizeOf(Pointer);
  { CPython raises ValueError here, and so must we: an unknown typecode that
    quietly produced a zero-width buffer would turn a typo into an empty array
    and every later read into a bounds error far from the cause. }
  if itemsize = 0 then
  begin
    if Length(tc) <> 1 then
      raise TypeError.Create('array() argument 1 must be a unicode character, not a string of length ' +
                             IntToStr(Length(tc)));
    raise ValueError.Create('bad typecode (must be b, B, u, w, h, H, i, I, l, L, q, Q, f or d)');
  end;
end;

procedure array_.SetCount(n: Integer);
var need: Integer; nd: Pointer;
begin
  if n < 0 then n := 0;
  need := n * itemsize;
  if need > FCap then
  begin
    { Grow geometrically: audio.py fills a buffer one element at a time through
      the list constructor, and a realloc per element made that quadratic. }
    if FCap = 0 then FCap := need else
      while FCap < need do FCap := FCap * 2;
    GetMem(nd, FCap);
    if FData <> nil then
    begin
      Move(FData^, nd^, FLen * itemsize);
      if not FShared then FreeMem(FData);
      FShared := False;
    end;
    FData := nd;
  end;
  { New elements are ZERO, as CPython's are when a buffer is sized from bytes
    -- one block fill (a byte loop here was most of loading a terrain grid,
    whose bytes frombytes then copies straight over) }
  if n > FLen then
    FillChar(PA_U8(NativeInt(FData) + FLen * itemsize)^, (n - FLen) * itemsize, 0);
  FLen := n;
end;

function array_.ByteAt(i: Integer): NativeInt;
begin
  { One bounds check for every element access, rather than one per typecode
    arm. CPython raises IndexError; so do we, and the message names the index
    because an off-by-one in a decode loop is otherwise indistinguishable from
    a corrupt file. }
  if (i < 0) or (i >= FLen) then
    raise IndexError.Create('array index out of range');
  Result := NativeInt(FData) + i * itemsize;
end;

constructor array_.Create(const tc: AnsiString);
begin
  SetTc(tc);
end;

constructor array_.Create(const tc: AnsiString; const init: Variant);
var o: TObject;
begin
  SetTc(tc);
  if pyvartag(init) = 0 then Exit;
  if pyvartag(init) in [5, 6] then
  begin
    if (tc <> 'u') and (tc <> 'w') then
      raise TypeError.Create('cannot use a str to initialize an array with typecode ''' + tc + '''');
    fromunicode(pystr_of(init));
    Exit;
  end;
  if pyvartag(init) = 7 then
  begin
    o := TObject(pyvarobj(init));
    if o is TPyBytes then begin frombytes(TPyBytes(o)); Exit; end;
  end;
  fromlist(init);
end;

destructor array_.Destroy;
begin
  if FData <> nil then FreeMem(FData);
  FData := nil;
  inherited Destroy;
end;

function array_.__len__: Integer;
begin
  Result := FLen;
end;

procedure array_.frombytes(b: TPyBytes);
var addN, oldLen: Integer;
begin
  if b = nil then Exit;
  { CPython: "bytes length not a multiple of item size" is a ValueError. Silent
    truncation here would decode a whole terrain file off by a partial element. }
  if (b.FLen mod itemsize) <> 0 then
    raise ValueError.Create('bytes length not a multiple of item size');
  addN := b.FLen div itemsize;
  if addN = 0 then Exit;
  oldLen := FLen;
  SetCount(oldLen + addN);
  Move(b.FData^, PA_U8(NativeInt(FData) + oldLen * itemsize)^, b.FLen);
end;

function array_.pxx_storage: TPyBytes;
begin
  FShared := True;
  Result := pymemview_on(Self, FData, FLen * itemsize);
end;

function array_.__bytes__: TPyBytes;
begin
  Result := tobytes;
end;

function array_.tobytes: TPyBytes;
begin
  Result := TPyBytes.Create(FLen * itemsize);
  if FLen > 0 then Move(FData^, Result.FData^, FLen * itemsize);
end;

procedure array_.byteswap;
var e, k, lo, hi: Integer; a, b: PA_U8; t: Byte; base: NativeInt;
begin
  if itemsize = 1 then Exit;
  for e := 0 to FLen - 1 do
  begin
    base := NativeInt(FData) + e * itemsize;
    lo := 0;
    hi := itemsize - 1;
    while lo < hi do
    begin
      a := PA_U8(base + lo);
      b := PA_U8(base + hi);
      t := a^; a^ := b^; b^ := t;
      Inc(lo);
      Dec(hi);
    end;
  end;
  k := 0;   { silence the unused-variable warning without changing the loop }
end;

function array_.at(i: Integer): Variant;
var p: NativeInt;
begin
  { Python's negative-index rule belongs at the Python SURFACE and not in
    ByteAt, which is the storage primitive and must keep refusing an index it
    was handed literally.  CPython answers a[-1]; ours raised
    `array index out of range: -1`. }
  if i < 0 then i := i + FLen;
  p := ByteAt(i);
  if FIsFloat then
  begin
    if itemsize = 4 then Result := PA_F32(p)^ else Result := PA_F64(p)^;
    Exit;
  end;
  if (typecode = 'u') or (typecode = 'w') then
  begin
    Result := pychr_s(PA_U32(p)^);
    Exit;
  end;
  if FSigned then
    case itemsize of
      1: Result := PA_I8(p)^;
      2: Result := PA_I16(p)^;
      4: Result := PA_I32(p)^;
    else Result := PA_I64(p)^;
    end
  else
    case itemsize of
      1: Result := PA_U8(p)^;
      2: Result := PA_U16(p)^;
      4: Result := PA_U32(p)^;
    else
      if PA_I64(p)^ >= 0 then Result := PA_I64(p)^
      else Result := pyadd_v(pyint_parse_v('18446744073709551616', 10), pyvar_of_int(PA_I64(p)^));
    end;
end;

function IsArr(const v: Variant): Boolean;
begin
  IsArr := (pyvartag(v) = 7) and (pyvarobj(v) <> nil) and (TObject(pyvarobj(v)) is array_);
end;

function AsArr(const v: Variant): array_;
begin
  AsArr := array_(pyvarobj(v));
end;

{ The slice k names, as (start, stop, step), or False for a plain index. }
function SliceOf(const k: Variant; n: Integer; var lo, hi, st: Integer): Boolean;
var l: TPyList; cnt: Variant;
begin
  Result := False;
  if pyvartag(k) <> 7 then Exit;
  if not (TObject(pyvarobj(k)) is slice) then Exit;
  cnt := n;
  l := slice(pyvarobj(k)).indices(cnt);
  lo := pyvar_to_int(l.at(0));
  hi := pyvar_to_int(l.at(1));
  st := pyvar_to_int(l.at(2));
  PXXObjRelease(Pointer(l));
  Result := True;
end;

function SliceLen(lo, hi, st: Integer): Integer;
begin
  Result := 0;
  if (st > 0) and (hi > lo) then Result := (hi - lo + st - 1) div st
  else if (st < 0) and (hi < lo) then Result := (lo - hi - st - 1) div (-st);
end;

function IndexOf(const k: Variant): Integer;
begin
  if not (pyvartag(k) in [1, 2, 4]) then
    if pyvartag(k) <> 7 then raise TypeError.Create('array indices must be integers');
  Result := pyvar_to_int(k);
end;

function Boxed(a: array_): Variant;
var o: TObject;
begin
  o := a;
  Result := o;
  PXXObjRelease(Pointer(a));
end;

function array_.Same: array_;
begin
  Result := array_.Create(typecode);
end;

procedure array_.CheckIndex(var i: Integer; const what: AnsiString);
begin
  if i < 0 then i := i + FLen;
  if (i < 0) or (i >= FLen) then raise IndexError.Create(what);
end;

function array_.__getitem__(const k: Variant): Variant;
var lo, hi, st, n, i: Integer; r: array_;
begin
  if SliceOf(k, FLen, lo, hi, st) then
  begin
    r := Same;
    n := SliceLen(lo, hi, st);
    r.SetCount(n);
    if n > 0 then
      if st = 1 then Move(PA_U8(ByteAt(lo))^, r.FData^, n * itemsize)
      else
        for i := 0 to n - 1 do
          Move(PA_U8(ByteAt(lo + i * st))^, PA_U8(r.ByteAt(i))^, itemsize);
    Result := Boxed(r);
    Exit;
  end;
  Result := at(IndexOf(k));
end;

procedure array_.RemoveAt(i: Integer);
begin
  if i < FLen - 1 then
    Move(PA_U8(ByteAt(i + 1))^, PA_U8(ByteAt(i))^, (FLen - 1 - i) * itemsize);
  FLen := FLen - 1;
end;

function array_.__delitem__(const k: Variant): Integer;
var lo, hi, st, n, i: Integer;
begin
  Result := 0;
  if SliceOf(k, FLen, lo, hi, st) then
  begin
    n := SliceLen(lo, hi, st);
    if n = 0 then Exit;
    if st < 0 then begin lo := lo + (n - 1) * st; st := -st; end;
    if st = 1 then
    begin
      if lo + n < FLen then
        Move(PA_U8(ByteAt(lo + n))^, PA_U8(ByteAt(lo))^, (FLen - lo - n) * itemsize);
      FLen := FLen - n;
    end
    else
      for i := n - 1 downto 0 do RemoveAt(lo + i * st);
    Exit;
  end;
  i := IndexOf(k);
  CheckIndex(i, 'array assignment index out of range');
  RemoveAt(i);
end;

function array_.__setitem__(const k, v: Variant): Integer;
var lo, hi, st, n, i, old: Integer; src: array_;
begin
  Result := 0;
  if SliceOf(k, FLen, lo, hi, st) then
  begin
    if not IsArr(v) then
      raise TypeError.Create('can only assign array (not "' + pytype_name_v(v) + '") to array slice');
    if AsArr(v).typecode <> typecode then
      raise TypeError.Create('bad argument type for built-in operation');
    { a copy: `a[1:] = a` reads what it writes }
    src := Same;
    src.frombytes(AsArr(v).tobytes);
    if st = 1 then
    begin
      if hi < lo then hi := lo;
      old := FLen;
      n := src.FLen - (hi - lo);
      if n > 0 then SetCount(old + n);
      if (n <> 0) and (hi < old) then
        Move(PA_U8(NativeInt(FData) + hi * itemsize)^,
             PA_U8(NativeInt(FData) + (hi + n) * itemsize)^, (old - hi) * itemsize);
      FLen := old + n;
      if src.FLen > 0 then Move(src.FData^, PA_U8(ByteAt(lo))^, src.FLen * itemsize);
    end
    else
    begin
      n := SliceLen(lo, hi, st);
      if n <> src.FLen then
      begin
        i := src.FLen;
        PXXObjRelease(Pointer(src));
        raise ValueError.Create('attempt to assign array of size ' + IntToStr(i) +
                                ' to extended slice of size ' + IntToStr(n));
      end;
      for i := 0 to n - 1 do
        Move(PA_U8(src.ByteAt(i))^, PA_U8(ByteAt(lo + i * st))^, itemsize);
    end;
    PXXObjRelease(Pointer(src));
    Exit;
  end;
  i := IndexOf(k);
  CheckIndex(i, 'array assignment index out of range');
  put(i, v);
end;

procedure RangeError(const tc: AnsiString; low, neg: Boolean);
var nm: AnsiString;
begin
  case tc[1] of
    'b': nm := 'signed char';
    'B': nm := 'unsigned byte integer';
    'h': nm := 'signed short integer';
    'H': nm := 'unsigned short';
    'i': nm := 'signed integer';
    'I': nm := 'unsigned int';
    'l': raise OverflowError.Create('Python int too large to convert to C long');
    'L': begin
           if neg then raise OverflowError.Create('can''t convert negative value to unsigned int');
           raise OverflowError.Create('Python int too large to convert to C unsigned long');
         end;
  else
    if neg and (tc = 'Q') then
      raise OverflowError.Create('can''t convert negative int to unsigned');
    raise OverflowError.Create('int too big to convert');
  end;
  if neg and (tc = 'I') then
    raise OverflowError.Create('can''t convert negative value to unsigned int');
  if low then raise OverflowError.Create(nm + ' is less than minimum');
  raise OverflowError.Create(nm + ' is greater than maximum');
end;

procedure array_.put(i: Integer; const v: Variant);
var p: NativeInt; iv, lim: Int64; x: Double; t: Variant; n: Integer;
begin
  if i < 0 then i := i + FLen;             { the write half of at()'s rule }
  p := ByteAt(i);
  if FIsFloat then
  begin
    if not (pyvartag(v) in [1, 2, 3, 4]) and (pyvartag(v) <> 8193) and (pyvartag(v) <> 7) then
      raise TypeError.Create('must be real number, not ' + pytype_name_v(v));
    x := pyvar_to_float(v);
    if itemsize = 4 then PA_F32(p)^ := x else PA_F64(p)^ := x;
    Exit;
  end;
  if (typecode = 'u') or (typecode = 'w') then
  begin
    if not (pyvartag(v) in [5, 6]) then
      raise TypeError.Create('array item must be a unicode character, not ' + pytype_name_v(v));
    PA_U32(p)^ := LongWord(pyord_v(v));
    Exit;
  end;
  if pyvartag(v) = 8193 then
  begin
    if (itemsize = 8) and not FSigned and pygt_v(v, pyvar_of_int(0)) and
       pygt_v(pyint_parse_v('18446744073709551616', 10), v) then
    begin
      t := pysub_v(v, pyint_parse_v('18446744073709551616', 10));
      PA_I64(p)^ := pyvar_to_int(t);
      Exit;
    end;
    RangeError(typecode, not pygt_v(v, pyvar_of_int(0)),
               not pygt_v(v, pyvar_of_int(0)) and not FSigned);
  end;
  if not (pyvartag(v) in [1, 2, 4, 7]) then
    raise TypeError.Create('''' + pytype_name_v(v) + ''' object cannot be interpreted as an integer');
  iv := pyvar_to_int(v);
  if itemsize < 8 then
  begin
    n := itemsize * 8;
    if FSigned then
    begin
      lim := Int64(1) shl (n - 1);
      if iv < -lim then RangeError(typecode, True, False);
      if iv >= lim then RangeError(typecode, False, False);
    end
    else
    begin
      if iv < 0 then RangeError(typecode, True, True);
      if iv >= Int64(1) shl n then RangeError(typecode, False, False);
    end;
  end
  else if (iv < 0) and not FSigned then RangeError(typecode, True, True);
  case itemsize of
    1: PA_U8(p)^ := Byte(iv and $FF);
    2: PA_U16(p)^ := Word(iv and $FFFF);
    4: PA_U32(p)^ := LongWord(iv and $FFFFFFFF);
  else PA_I64(p)^ := iv;
  end;
end;

procedure array_.append(const v: Variant);
var n: Integer;
begin
  n := FLen;
  SetCount(n + 1);
  try
    put(n, v);
  except
    FLen := n;
    raise;
  end;
end;

procedure array_.fromlist(const v: Variant);
var l: TPyList; i, n: Integer;
begin
  if IsArr(v) then l := AsArr(v).tolist
  else l := pylist_v(v);
  n := FLen;
  try
    try
      SetCount(n + l.count);
      for i := 0 to l.count - 1 do put(n + i, l.at(i));
    except
      FLen := n;
      raise;
    end;
  finally
    PXXObjRelease(Pointer(l));
  end;
end;

procedure array_.extend(const v: Variant);
begin
  if IsArr(v) then
  begin
    if AsArr(v).typecode <> typecode then
      raise TypeError.Create('can only extend with array of same kind');
    frombytes(AsArr(v).tobytes);
  end
  else fromlist(v);
end;

procedure array_.insert(i: Integer; const v: Variant);
var n: Integer; t: array_;
begin
  n := FLen;
  if i < 0 then i := i + n;
  if i < 0 then i := 0;
  if i > n then i := n;
  t := Same;
  try
    t.append(v);
    SetCount(n + 1);
    if i < n then Move(PA_U8(ByteAt(i))^, PA_U8(ByteAt(i + 1))^, (n - i) * itemsize);
    Move(t.FData^, PA_U8(ByteAt(i))^, itemsize);
  finally
    PXXObjRelease(Pointer(t));
  end;
end;

function array_.pop(i: Integer): Variant;
var v: Variant;
begin
  if FLen = 0 then raise IndexError.Create('pop from empty array');
  CheckIndex(i, 'pop index out of range');
  v := at(i);
  RemoveAt(i);
  Result := v;
end;

function array_.index(const v: Variant; start: Integer; stop: Integer): Integer;
var i: Integer;
begin
  if start < 0 then start := start + FLen;
  if start < 0 then start := 0;
  if stop < 0 then stop := stop + FLen;
  if stop > FLen then stop := FLen;
  for i := start to stop - 1 do
    if pyeq_v(at(i), v) then begin Result := i; Exit; end;
  raise ValueError.Create('array.index(x): x not in array');
end;

function array_.count(const v: Variant): Integer;
var i: Integer;
begin
  Result := 0;
  for i := 0 to FLen - 1 do
    if pyeq_v(at(i), v) then Inc(Result);
end;

function array_.__contains__(const v: Variant): Boolean;
begin
  Result := count(v) > 0;
end;

procedure array_.remove(const v: Variant);
var i: Integer;
begin
  for i := 0 to FLen - 1 do
    if pyeq_v(at(i), v) then begin RemoveAt(i); Exit; end;
  raise ValueError.Create('array.remove(x): x not in array');
end;

procedure array_.reverse;
var i, j, k: Integer; a, b: PA_U8; t: Byte;
begin
  i := 0; j := FLen - 1;
  while i < j do
  begin
    for k := 0 to itemsize - 1 do
    begin
      a := PA_U8(ByteAt(i) + k);
      b := PA_U8(ByteAt(j) + k);
      t := a^; a^ := b^; b^ := t;
    end;
    Inc(i); Dec(j);
  end;
end;

procedure array_.clear;
begin
  FLen := 0;
end;

function array_.tolist: TPyList;
var i: Integer;
begin
  Result := TPyList.Create;
  for i := 0 to FLen - 1 do Result.append(at(i));
end;

function array_.tounicode: AnsiString;
var i: Integer;
begin
  if (typecode <> 'u') and (typecode <> 'w') then
    raise ValueError.Create('tounicode() may only be called on unicode type arrays (''u'' or ''w'')');
  Result := '';
  for i := 0 to FLen - 1 do Result := Result + pychr_s(PA_U32(ByteAt(i))^);
end;

procedure array_.fromunicode(const t: AnsiString);
var v: Variant;
begin
  if (typecode <> 'u') and (typecode <> 'w') then
    raise ValueError.Create('fromunicode() may only be called on unicode type arrays (''u'' or ''w'')');
  v := t;
  fromlist(v);
end;

procedure array_.tofile(const f: Variant);
var m, b: Variant;
begin
  m := pydynattr_get_v(f, 'write');
  b := TObject(tobytes);
  pyvar_callv1(m, b);
end;

procedure array_.fromfile(const f: Variant; n: Integer);
var m, b: Variant; got: TPyBytes; cut: Integer;
begin
  if n < 0 then raise ValueError.Create('negative count');
  m := pydynattr_get_v(f, 'read');
  b := pyvar_callv1(m, pyvar_of_int(Int64(n) * itemsize));
  got := TPyBytes(pyvarobj(b));
  cut := got.FLen;
  got.FLen := cut - cut mod itemsize;
  frombytes(got);
  if cut < n * itemsize then
    raise EOFError.Create('read() didn''t return enough bytes');
end;

function array_.buffer_info: TPyList;
begin
  Result := TPyList.Create;
  Result.append(pyvar_of_int(NativeInt(FData)));
  Result.append(pyvar_of_int(FLen));
  Result := pylist_mark_tuple(Result);
end;

function array_.__copy__: Variant;
var r: array_;
begin
  r := Same;
  r.frombytes(tobytes);
  Result := Boxed(r);
end;

function array_.__deepcopy__(const memo: Variant): Variant;
begin
  Result := __copy__;
end;

function array_.__iter__: TPyIter;
var l: TPyList;
begin
  l := tolist;
  Result := pyiter_of_list(l);
  PXXObjRelease(Pointer(l));
end;

function array_.__repr__: AnsiString;
var l: TPyList; v: Variant;
begin
  Result := 'array(''' + typecode + '''';
  if FLen > 0 then
    if (typecode = 'u') or (typecode = 'w') then
    begin
      v := tounicode;
      Result := Result + ', ' + pyrepr_of(v);
    end
    else
    begin
      l := tolist;
      v := TObject(l);
      Result := Result + ', ' + pyrepr_of(v);
      PXXObjRelease(Pointer(l));
    end;
  Result := Result + ')';
end;

{ -1, 0 or 1; 2 for something that is no array }
function array_.Compare(const o: Variant; const op: AnsiString): Integer;
var a, b, v, w: Variant; i, n: Integer; r: array_;
begin
  Result := 2;
  if not IsArr(o) then
  begin
    if op = '' then Exit;
    raise TypeError.Create('''' + op + ''' not supported between instances of ''array.array'' and ''' +
                           pytype_name_v(o) + '''');
  end;
  r := AsArr(o);
  n := FLen;
  if r.FLen < n then n := r.FLen;
  for i := 0 to n - 1 do
  begin
    v := at(i);
    w := r.at(i);
    if pyeq_v(v, w) then Continue;
    if pygt_v(v, w) then Result := 1 else Result := -1;
    Exit;
  end;
  if FLen > r.FLen then Result := 1
  else if FLen < r.FLen then Result := -1
  else Result := 0;
end;

function array_.__eq__(const o: Variant): Boolean;
begin
  Result := Compare(o, '') = 0;
end;

function array_.__ne__(const o: Variant): Boolean;
begin
  Result := Compare(o, '') <> 0;
end;

function array_.__lt__(const o: Variant): Boolean;
begin
  Result := Compare(o, '<') < 0;
end;

function array_.__le__(const o: Variant): Boolean;
begin
  Result := Compare(o, '<=') <= 0;
end;

function array_.__gt__(const o: Variant): Boolean;
begin
  Result := Compare(o, '>') > 0;
end;

function array_.__ge__(const o: Variant): Boolean;
begin
  Result := Compare(o, '>=') >= 0;
end;

function array_.__add__(const o: Variant): Variant;
var r: array_;
begin
  if not IsArr(o) then
    raise TypeError.Create('can only append array (not "' + pytype_name_v(o) + '") to array');
  if AsArr(o).typecode <> typecode then
    raise TypeError.Create('bad argument type for built-in operation');
  r := Same;
  r.frombytes(tobytes);
  r.frombytes(AsArr(o).tobytes);
  Result := Boxed(r);
end;

function array_.__iadd__(const o: Variant): Variant;
var me: TObject;
begin
  if not IsArr(o) then
    raise TypeError.Create('can only extend with array (not "' + pytype_name_v(o) + '")');
  extend(o);
  me := Self;
  Result := me;
end;

function array_.__mul__(const n: Variant): Variant;
var r: array_; k: Integer; b: TPyBytes;
begin
  if not (pyvartag(n) in [1, 2, 4]) then
    raise TypeError.Create('can''t multiply sequence by non-int of type ''' + pytype_name_v(n) + '''');
  r := Same;
  b := tobytes;
  for k := 1 to pyvar_to_int(n) do r.frombytes(b);
  PXXObjRelease(Pointer(b));
  Result := Boxed(r);
end;

function array_.__rmul__(const n: Variant): Variant;
begin
  Result := __mul__(n);
end;

function array_.__imul__(const n: Variant): Variant;
var k: Integer; b: TPyBytes; me: TObject;
begin
  b := tobytes;
  FLen := 0;
  for k := 1 to pyvar_to_int(n) do frombytes(b);
  PXXObjRelease(Pointer(b));
  me := Self;
  Result := me;
end;

end.
