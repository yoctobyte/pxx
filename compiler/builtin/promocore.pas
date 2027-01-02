{ SPDX-License-Identifier: Zlib }
{ NAMED promocore, NOT promoint — deliberately.

  `PromoInt` is a compiler-INTRINSIC TYPE NAME (pasparser_*.inc maps `promoint` /
  `promoint32` / `promoint64` to tyPromoInt*), and Pascal identifiers are
  case-insensitive, so a unit called `promoint` is the SAME identifier as the
  type it implements. That resolves correctly today — measured: `uses promoint`
  beside a `PromoInt` variable compiles and runs — but it is one resolver change
  away from biting, it makes `grep promoint` return the type, the unit and the
  routines all at once, and it obscures which of the three any given line means.

  `promocore` greps uniquely: the TYPE is `PromoInt`, the runtime entry points
  are `PXXPromo*`, and this name is neither. }
unit promocore;

{$MODE PXX}   { our dialect; the FPC-parity strict-* flags do not judge this file }
{ Promotable-int runtime (feature-a-promotable-int stage 3).

  A promotable int is one semantic type — arbitrary precision — stored in a slot
  of two NATIVE machine words:

      [0] tag      PROMO_TAG_INLINE (0) or PROMO_TAG_HEAP (1)
      [1] payload  the machine integer when INLINE,
                   a managed AnsiString ref when HEAP

  The HEAP payload is an AnsiString holding the bignum's BINARY serialization
  (sign byte, then base-1e9 limbs as 8-byte little-endian words). Using a
  managed string rather than a bare heap block is deliberate: it is what makes
  lifetime free. The AnsiString refcount path already exists, is already
  --threadsafe-aware, and already releases at scope exit, so a promotable int
  that spills to the heap needs no new reclamation machinery — which matters
  because it is CREATION that is rare here, not lifetime: a factorial or crypto
  loop churns bignums and would leak without it.

  Serialization (rather than pointing at a live TBig) costs a pack/unpack per
  operation. That is the stage-3 correctness tier; stage 4's check elision and
  range analysis are what restore native speed for values that never leave the
  inline tier.

  Every routine takes slot ADDRESSES: once a value may be a bignum, an rvalue
  cannot be a machine int, so the compiler passes slots (decide-promoint-rvalue-
  representation, Option A — the tyVariant model). }

interface

const
  PROMO_TAG_INLINE = 0;
  PROMO_TAG_HEAP   = 1;

  { Variant tags. Mirrors defs.inc's VT_* (not visible from a builtin unit);
    the promo block is deliberately contiguous so VarClear can range-test it. }
  VT_EMPTY_TAG       = 0;
  VT_INT_TAG         = 1;
  VT_INT64_TAG       = 2;
  VT_BOOL_TAG        = 4;
  VT_STRING_TAG      = 6;
  VT_PROMO_INT64_TAG = 8193;

type
  PPromoWord = ^NativeInt;
  PPromoStr  = ^AnsiString;
  { A VARIANT slot is 8-byte tag + 8-byte payload on EVERY target, including
    32-bit ones — unlike a promo slot, which is two NATIVE words. Reading a
    variant through PPromoWord worked on x86-64 by coincidence and read the
    wrong halves on i386. }
  PVarWord = ^Int64;
  PVarDbl = ^Double;

procedure PXXPromoFromInt(dst: Pointer; v: Int64);
procedure PXXPromoFromStr(dst: Pointer; const s: AnsiString);
procedure PXXPromoCopy(dst, src: Pointer);
procedure PXXPromoClear(dst: Pointer);
procedure PXXPromoInit(dst: Pointer);
procedure PXXPromoAdd(dst, a, b: Pointer);

procedure PXXPromoSub(dst, a, b: Pointer);
procedure PXXPromoMul(dst, a, b: Pointer);
procedure PXXPromoAddInt(dst, a: Pointer; b: Int64);
procedure PXXPromoSubInt(dst, a: Pointer; b: Int64);
procedure PXXPromoMulInt(dst, a: Pointer; b: Int64);
procedure PXXPromoDiv(dst, a, b: Pointer);
procedure PXXPromoMod(dst, a, b: Pointer);
{ Python's `//` and `%`: quotient floored toward -infinity, remainder taking the
  sign of the DIVISOR. Separate entry points rather than a mode flag, because
  Pascal's own `div`/`mod` on a PromoInt must stay TRUNCATING — the two
  languages genuinely disagree and one shared routine would have to guess. }
procedure PXXPromoFloorDiv(dst, a, b: Pointer);
procedure PXXPromoFloorMod(dst, a, b: Pointer);
procedure PXXPromoAnd(dst, a, b: Pointer);
procedure PXXPromoOr(dst, a, b: Pointer);
procedure PXXPromoXor(dst, a, b: Pointer);
procedure PXXPromoShl(dst, a, b: Pointer);
procedure PXXPromoShr(dst, a, b: Pointer);
function  PXXPromoCmp(a, b: Pointer): Integer;
function  PXXPromoToStr(a: Pointer): AnsiString;
{ base 2, 8 or 16, spelled as Python spells it (prefix + leading minus). The
  frontend lowers hex/bin/oct of an arbitrary-precision int here. }
function  PXXPromoToBase(a: Pointer; base: Integer): AnsiString;
procedure PXXPromoToVariant(dstVar, src: Pointer);
procedure PXXPromoFromVariant(dst, srcVar: Pointer);
function  PXXPromoVarArithTry(dst, a, b: Pointer; op: Integer): Integer;
function  PXXPromoVarCmpTry(a, b: Pointer; op: Integer): Integer;
procedure PXXPromoVarGcd(dst, a, b: Pointer);
{ dst := the big int that the canonical decimal text s spells, one no machine word holds }
procedure PXXPromoVarFromDecimal(dst: Pointer; const s: AnsiString);
{ dst, a variant, := the n bytes at p, the lowest first, each xor turn }
procedure PXXPromoVarFromBytes(dst, p: Pointer; n, turn: Integer);
function  PXXPromoFitsInt64(a: Pointer): Boolean;
function  PXXPromoToInt64(a: Pointer): Int64;
function  PXXPromoToInt64Wrap(a: Pointer): Int64;
{ ..for a count or a loop bound: what does not fit 64 bits SIGNED is refused }
function  PXXPromoToIndex(a: Pointer): Int64;
function  PXXPromoToDouble(a: Pointer): Double;

procedure PXXPromoFromDouble(dst: Pointer; d: Double);

type
  TPXXNoneArith = procedure(a, b: Pointer; op: Integer);
var
  { NilPy's: arithmetic with None raises. Without it an empty Variant counts
    as 0, as in Pascal. }
  PXXNoneArithHook: TPXXNoneArith;
  { NilPy's: a value outside -2^63 .. 2^64 - 1 is to go into a 64-bit slot. }
  PXXPromoTooWideHook: procedure;
  { NilPy's: a zero divisor raises. Without it the division traps. }
  PXXZeroDivHook: procedure;

implementation

{$ifdef PXX_NATIVE_INT}
{ --native-int: every int of the program is a 64-bit machine integer, and what
  does not fit raises. For small targets: none of the big-int code below is in
  the program. The frontend makes no promotable slots then; the runtime's own
  hold the number itself, as one Int64, which two native words are room for
  everywhere. }

procedure TooWide;
begin
  if PXXPromoTooWideHook <> nil then PXXPromoTooWideHook();
  RunError(215);
end;

function NI(p: Pointer): Int64;
begin
  NI := PVarWord(p)^;
end;

function VarTag(v: Pointer): Int64;
begin
  VarTag := PVarWord(v)^;
end;

function VarPayloadAddr(v: Pointer): Pointer;
begin
  VarPayloadAddr := Pointer(NativeInt(v) + 8);
end;

function VarIsInlineInt(v: Pointer): Boolean;
var t: Int64;
begin
  t := VarTag(v);
  VarIsInlineInt := (t = VT_INT_TAG) or (t = VT_INT64_TAG) or (t = VT_BOOL_TAG);
end;

procedure VarPutInt(dst: Pointer; v: Int64);
var sp: PPromoStr;
begin
  if (VarTag(dst) = VT_STRING_TAG) or (VarTag(dst) = VT_PROMO_INT64_TAG) then
  begin
    sp := PPromoStr(VarPayloadAddr(dst));
    sp^ := '';                       { managed release }
  end;
  PVarWord(dst)^ := VT_INT64_TAG;
  PVarWord(VarPayloadAddr(dst))^ := v;
end;

function NAdd(a, b: Int64): Int64;
var r: Int64;
begin
  r := a + b;
  if ((a xor r) and (b xor r)) < 0 then TooWide;
  NAdd := r;
end;

function NSub(a, b: Int64): Int64;
var r: Int64;
begin
  r := a - b;
  if ((a xor b) and (a xor r)) < 0 then TooWide;
  NSub := r;
end;

function NMul(a, b: Int64): Int64;
var r: Int64;
begin
  if (a = -1) or (b = -1) then
  begin
    if a = -1 then NMul := NSub(0, b) else NMul := NSub(0, a);
    Exit;
  end;
  r := a * b;
  if b <> 0 then
    if r div b <> a then TooWide;
  NMul := r;
end;

function NShr(a, k: Int64): Int64;
begin
  if k > 63 then k := 63;
  if k <= 0 then NShr := a
  else if a >= 0 then NShr := a shr k
  else NShr := not ((not a) shr k);
end;

function NShl(a, k: Int64): Int64;
var r: Int64;
begin
  if (a = 0) or (k <= 0) then begin NShl := a; Exit; end;
  if k > 62 then
    if (k <> 63) or (a <> -1) then TooWide;
  r := a shl k;
  if NShr(r, k) <> a then TooWide;
  NShl := r;
end;

function NDiv(a, b: Int64; op: Integer): Int64;
var q, r: Int64;
begin
  if (b = 0) and (PXXZeroDivHook <> nil) then PXXZeroDivHook();
  if b = -1 then
  begin
    if (op = 4) or (op = 11) then NDiv := NSub(0, a) else NDiv := 0;
    Exit;
  end;
  q := a div b;
  r := a - q * b;
  { Python's floor }
  if (op >= 11) and (r <> 0) and ((a < 0) <> (b < 0)) then
  begin
    q := q - 1;
    r := r + b;
  end;
  if (op = 4) or (op = 11) then NDiv := q else NDiv := r;
end;

function NOp(a, b: Int64; op: Integer): Int64;
var r: Int64;
begin
  r := 0;
  case op of
    1: r := NAdd(a, b);
    2: r := NSub(a, b);
    3: r := NMul(a, b);
    4, 5, 11, 12: r := NDiv(a, b, op);
    6: r := a and b;
    7: r := a or b;
    8: r := a xor b;
    9: r := NShl(a, b);
    10: r := NShr(a, b);
  end;
  NOp := r;
end;

procedure PXXPromoFromInt(dst: Pointer; v: Int64);
begin
  PVarWord(dst)^ := v;
end;

{ decimal digits, a minus in front or not }
procedure PXXPromoFromStr(dst: Pointer; const s: AnsiString);
var i, n: Integer; r: Int64; neg: Boolean;
begin
  n := Length(s);
  neg := False;
  r := 0;
  i := 1;
  if n > 0 then
    if (s[1] = '-') or (s[1] = '+') then begin neg := s[1] = '-'; i := 2; end;
  { from the negative side, which has Low(Int64) }
  while i <= n do
  begin
    if (s[i] < '0') or (s[i] > '9') then RunError(219);
    r := NSub(NMul(r, 10), Ord(s[i]) - 48);
    Inc(i);
  end;
  if not neg then r := NSub(0, r);
  PVarWord(dst)^ := r;
end;

procedure PXXPromoCopy(dst, src: Pointer);
begin
  PVarWord(dst)^ := PVarWord(src)^;
end;

procedure PXXPromoClear(dst: Pointer);
begin
  PVarWord(dst)^ := 0;
end;

procedure PXXPromoInit(dst: Pointer);
begin
  PVarWord(dst)^ := 0;
end;

procedure PXXPromoAdd(dst, a, b: Pointer);
begin
  PVarWord(dst)^ := NAdd(NI(a), NI(b));
end;

procedure PXXPromoSub(dst, a, b: Pointer);
begin
  PVarWord(dst)^ := NSub(NI(a), NI(b));
end;

procedure PXXPromoMul(dst, a, b: Pointer);
begin
  PVarWord(dst)^ := NMul(NI(a), NI(b));
end;

procedure PXXPromoAddInt(dst, a: Pointer; b: Int64);
begin
  PVarWord(dst)^ := NAdd(NI(a), b);
end;

procedure PXXPromoSubInt(dst, a: Pointer; b: Int64);
begin
  PVarWord(dst)^ := NSub(NI(a), b);
end;

procedure PXXPromoMulInt(dst, a: Pointer; b: Int64);
begin
  PVarWord(dst)^ := NMul(NI(a), b);
end;

procedure PXXPromoDiv(dst, a, b: Pointer);
begin
  PVarWord(dst)^ := NDiv(NI(a), NI(b), 4);
end;

procedure PXXPromoMod(dst, a, b: Pointer);
begin
  PVarWord(dst)^ := NDiv(NI(a), NI(b), 5);
end;

procedure PXXPromoFloorDiv(dst, a, b: Pointer);
begin
  PVarWord(dst)^ := NDiv(NI(a), NI(b), 11);
end;

procedure PXXPromoFloorMod(dst, a, b: Pointer);
begin
  PVarWord(dst)^ := NDiv(NI(a), NI(b), 12);
end;

procedure PXXPromoAnd(dst, a, b: Pointer);
begin
  PVarWord(dst)^ := NI(a) and NI(b);
end;

procedure PXXPromoOr(dst, a, b: Pointer);
begin
  PVarWord(dst)^ := NI(a) or NI(b);
end;

procedure PXXPromoXor(dst, a, b: Pointer);
begin
  PVarWord(dst)^ := NI(a) xor NI(b);
end;

procedure PXXPromoShl(dst, a, b: Pointer);
begin
  PVarWord(dst)^ := NShl(NI(a), NI(b));
end;

procedure PXXPromoShr(dst, a, b: Pointer);
begin
  PVarWord(dst)^ := NShr(NI(a), NI(b));
end;

function PXXPromoCmp(a, b: Pointer): Integer;
begin
  if NI(a) < NI(b) then PXXPromoCmp := -1
  else if NI(a) > NI(b) then PXXPromoCmp := 1
  else PXXPromoCmp := 0;
end;

{ |v| in the base }
function NText(v: Int64; base: Integer): AnsiString;
var u: QWord; d: Integer; s: AnsiString;
begin
  if v < 0 then u := QWord(not v) + 1 else u := QWord(v);
  s := '';
  repeat
    d := Integer(u mod QWord(base));
    u := u div QWord(base);
    if d < 10 then s := Chr(48 + d) + s else s := Chr(87 + d) + s;
  until u = 0;
  NText := s;
end;

function PXXPromoToStr(a: Pointer): AnsiString;
begin
  PXXPromoToStr := NText(NI(a), 10);
  if NI(a) < 0 then PXXPromoToStr := '-' + NText(NI(a), 10);
end;

function PXXPromoToBase(a: Pointer; base: Integer): AnsiString;
var s: AnsiString;
begin
  s := NText(NI(a), base);
  if base = 2 then s := '0b' + s
  else if base = 8 then s := '0o' + s
  else s := '0x' + s;
  if NI(a) < 0 then s := '-' + s;
  PXXPromoToBase := s;
end;

procedure PXXPromoToVariant(dstVar, src: Pointer);
begin
  VarPutInt(dstVar, NI(src));
end;

procedure PXXPromoFromVariant(dst, srcVar: Pointer);
var t: Int64;
begin
  t := VarTag(srcVar);
  if VarIsInlineInt(srcVar) then PVarWord(dst)^ := PVarWord(VarPayloadAddr(srcVar))^
  else if (t = VT_STRING_TAG) or (t = VT_PROMO_INT64_TAG) then
    PXXPromoFromStr(dst, PPromoStr(VarPayloadAddr(srcVar))^)
  else if t = VT_EMPTY_TAG then PVarWord(dst)^ := 0
  else RunError(219);   { EVariantError: not convertible to an integer }
end;

function PXXPromoVarArithTry(dst, a, b: Pointer; op: Integer): Integer;
var y: Int64;
begin
  PXXPromoVarArithTry := 0;
  if ((VarTag(a) = VT_EMPTY_TAG) or (VarTag(b) = VT_EMPTY_TAG)) and (PXXNoneArithHook <> nil) then
    PXXNoneArithHook(a, b, op);
  { as in the full version: only the shifts are always done here }
  if (op <> 9) and (op <> 10) then Exit;
  if not VarIsInlineInt(a) or not VarIsInlineInt(b) then Exit;
  y := PVarWord(VarPayloadAddr(b))^;
  { a negative shift count: the hook raises }
  if (y < 0) and (PXXNoneArithHook <> nil) then PXXNoneArithHook(a, b, op + 100);
  VarPutInt(dst, NOp(PVarWord(VarPayloadAddr(a))^, y, op));
  PXXPromoVarArithTry := 1;
end;

{ an integer against a float, exactly; 2 for a NaN }
function NCmpDbl(v: Int64; d: Double): Integer;
var t: Int64;
begin
  if d <> d then NCmpDbl := 2
  else if d >= 9223372036854775808.0 then NCmpDbl := -1
  else if d < -9223372036854775808.0 then NCmpDbl := 1
  else
  begin
    t := Trunc(d);
    if v < t then NCmpDbl := -1
    else if v > t then NCmpDbl := 1
    else if d > t then NCmpDbl := -1
    else if d < t then NCmpDbl := 1
    else NCmpDbl := 0;
  end;
end;

function PXXPromoVarCmpTry(a, b: Pointer; op: Integer): Integer;
var x, y: Double; c: Integer; res: Boolean;
begin
  PXXPromoVarCmpTry := 0;
  if (op < 1) or (op > 6) then Exit;
  if (VarTag(a) = 3) and VarIsInlineInt(b) then
  begin
    c := NCmpDbl(PVarWord(VarPayloadAddr(b))^, PVarDbl(VarPayloadAddr(a))^);
    if c <> 2 then c := -c;
  end
  else if (VarTag(b) = 3) and VarIsInlineInt(a) then
    c := NCmpDbl(PVarWord(VarPayloadAddr(a))^, PVarDbl(VarPayloadAddr(b))^)
  else if (VarTag(a) = 3) and (VarTag(b) = 3) then
  begin
    x := PVarDbl(VarPayloadAddr(a))^;
    y := PVarDbl(VarPayloadAddr(b))^;
    if (x = x) and (y = y) then Exit;
    c := 2;
  end
  else Exit;
  if c = 2 then res := op = 2
  else if op = 1 then res := c = 0
  else if op = 2 then res := c <> 0
  else if op = 3 then res := c < 0
  else if op = 4 then res := c <= 0
  else if op = 5 then res := c > 0
  else res := c >= 0;
  if res then PXXPromoVarCmpTry := 2 else PXXPromoVarCmpTry := 1;
end;

procedure PXXPromoVarGcd(dst, a, b: Pointer);
var x, y, t: Int64;
begin
  PXXPromoFromVariant(@x, a);
  PXXPromoFromVariant(@y, b);
  while y <> 0 do
  begin
    if y = -1 then t := 0 else t := x mod y;
    x := y;
    y := t;
  end;
  if x < 0 then x := NSub(0, x);
  VarPutInt(dst, x);
end;

procedure PXXPromoVarFromDecimal(dst: Pointer; const s: AnsiString);
var v: Int64;
begin
  PXXPromoFromStr(@v, s);
  VarPutInt(dst, v);
end;

procedure PXXPromoVarFromBytes(dst, p: Pointer; n, turn: Integer);
var i: Integer; v: Int64;
begin
  v := 0;
  for i := n - 1 downto 0 do
  begin
    if (v shr 55) <> 0 then TooWide;
    v := (v shl 8) or (PByte(NativeInt(p) + i)^ xor turn);
  end;
  VarPutInt(dst, v);
end;

function PXXPromoFitsInt64(a: Pointer): Boolean;
begin
  PXXPromoFitsInt64 := True;
end;

function PXXPromoToInt64(a: Pointer): Int64;
begin
  PXXPromoToInt64 := NI(a);
end;

function PXXPromoToInt64Wrap(a: Pointer): Int64;
begin
  PXXPromoToInt64Wrap := NI(a);
end;

function PXXPromoToIndex(a: Pointer): Int64;
begin
  PXXPromoToIndex := NI(a);
end;

function PXXPromoToDouble(a: Pointer): Double;
begin
  PXXPromoToDouble := NI(a);
end;

procedure PXXPromoFromDouble(dst: Pointer; d: Double);
begin
  if (d >= 9223372036854775808.0) or (d < -9223372036854775808.0) then TooWide;
  PVarWord(dst)^ := Trunc(d);
end;
{$else}

{ ---- internal bignum core ----------------------------------------------

  Self-contained on purpose. lib/rtl/bignum.pas exists and is good, but it
  `uses sysutils`, and a builtin unit that drags sysutils in would defeat the
  feature's own "a program that never names the type shows no size growth"
  gate — and invert the layering, since builtin units sit below the Track B
  libraries. Only the operations the promotable int actually needs are here;
  keeping the set small is what lets DCE drop all of it.

  Magnitude is base-1e9, little-endian, no trailing zero limbs. }

const
  BIG_BASE = 1000000000;
  { The largest power-of-two chunk a shift may take in one step. BOUNDED BY
    BMulSmall/BDivSmall'S INNER TERM, NOT BY THE BASE: both compute something
    of the form <limb-sized> * m (or rem * BIG_BASE) in an Int64, a limb is
    < 1e9, and 2^33 = 8.59e9, so the product stays under 8.6e18 < 2^63. 2^34
    overflows SILENTLY and yields a wrong answer, not a range error -- verified
    by setting it to 34, which breaks 61 of 792 differential rows against
    CPython with visibly corrupted limbs.

    AND LIMBS CANNOT BE SHIFTED HERE. The magnitude is base-1e9 -- DECIMAL --
    so a binary shift is a genuine multiply or divide and there is no
    limb-movement trick. Anyone porting this from a base-2^k bignum will reach
    for one; it does not exist in this representation. }
  BIG_SHIFT_CHUNK = 33;

type
  TBig = record
    neg:   Boolean;
    limbs: array of Int64;
  end;
  TByteDynArray = array of Byte;

procedure BNorm(var a: TBig);
var n: Integer;
begin
  n := Length(a.limbs);
  while (n > 0) and (a.limbs[n - 1] = 0) do Dec(n);
  if n <> Length(a.limbs) then SetLength(a.limbs, n);
  if n = 0 then a.neg := False;
end;

function BIsZero(const a: TBig): Boolean;
begin
  BIsZero := Length(a.limbs) = 0;
end;

function BFromInt(v: Int64): TBig;
var r: TBig;
    n: Integer;
    u: Int64;
    tmp: array[0..3] of Int64;
begin
  r.neg := v < 0;
  { Low(Int64) has no positive counterpart — peel one unit off before negating
    so the magnitude loop never overflows. }
  if v = Low(Int64) then
  begin
    u := High(Int64);
    Inc(u);            { wraps to |Low(Int64)| conceptually; handled below }
    u := High(Int64);
    n := 0;
    { |Low(Int64)| = High(Int64) + 1; build it as such }
    tmp[0] := (u mod BIG_BASE) + 1;
    tmp[1] := (u div BIG_BASE) mod BIG_BASE;
    tmp[2] := (u div BIG_BASE) div BIG_BASE;
    if tmp[0] >= BIG_BASE then
    begin
      tmp[0] := tmp[0] - BIG_BASE;
      tmp[1] := tmp[1] + 1;
    end;
    n := 3;
    SetLength(r.limbs, n);
    r.limbs[0] := tmp[0]; r.limbs[1] := tmp[1]; r.limbs[2] := tmp[2];
    BNorm(r);
    BFromInt := r;
    Exit;
  end;
  if v < 0 then u := -v else u := v;
  n := 0;
  while u > 0 do
  begin
    tmp[n] := u mod BIG_BASE;
    u := u div BIG_BASE;
    Inc(n);
  end;
  SetLength(r.limbs, n);
  while n > 0 do
  begin
    Dec(n);
    r.limbs[n] := tmp[n];
  end;
  BNorm(r);
  BFromInt := r;
end;

function BCmpMag(const a, b: TBig): Integer;
var i: Integer;
begin
  if Length(a.limbs) <> Length(b.limbs) then
  begin
    if Length(a.limbs) < Length(b.limbs) then BCmpMag := -1 else BCmpMag := 1;
    Exit;
  end;
  i := Length(a.limbs) - 1;
  while i >= 0 do
  begin
    if a.limbs[i] <> b.limbs[i] then
    begin
      if a.limbs[i] < b.limbs[i] then BCmpMag := -1 else BCmpMag := 1;
      Exit;
    end;
    Dec(i);
  end;
  BCmpMag := 0;
end;

function BCmp(const a, b: TBig): Integer;
var m: Integer;
begin
  if a.neg <> b.neg then
  begin
    if a.neg then BCmp := -1 else BCmp := 1;
    Exit;
  end;
  m := BCmpMag(a, b);
  if a.neg then BCmp := -m else BCmp := m;
end;

{ |a| + |b| }
function BAddMag(const a, b: TBig): TBig;
var r: TBig;
    i, na, nb: Integer;
    carry, sv: Int64;
    pa, pb, pr: PVarWord;
begin
  if Length(a.limbs) < Length(b.limbs) then begin BAddMag := BAddMag(b, a); Exit; end;
  na := Length(a.limbs);
  nb := Length(b.limbs);
  r.neg := False;
  if na = 0 then begin SetLength(r.limbs, 0); BAddMag := r; Exit; end;
  SetLength(r.limbs, na + 1);
  pa := @a.limbs[0];
  if nb > 0 then pb := @b.limbs[0] else pb := nil;
  pr := @r.limbs[0];
  carry := 0;
  for i := 0 to na - 1 do
  begin
    sv := pa^ + carry;
    pa := PVarWord(NativeInt(pa) + 8);
    if i < nb then
    begin
      sv := sv + pb^;
      pb := PVarWord(NativeInt(pb) + 8);
    end;
    carry := 0;
    if sv >= BIG_BASE then
    begin
      sv := sv - BIG_BASE;
      carry := 1;
    end;
    pr^ := sv;
    pr := PVarWord(NativeInt(pr) + 8);
  end;
  pr^ := carry;
  if carry = 0 then BNorm(r);
  BAddMag := r;
end;

{ |a| - |b|, requires |a| >= |b| }
function BSubMag(const a, b: TBig): TBig;
var r: TBig;
    i, na, nb: Integer;
    borrow, sv: Int64;
    pa, pb, pr: PVarWord;
begin
  na := Length(a.limbs);
  nb := Length(b.limbs);
  r.neg := False;
  SetLength(r.limbs, na);
  if na = 0 then begin BSubMag := r; Exit; end;
  pa := @a.limbs[0];
  if nb > 0 then pb := @b.limbs[0] else pb := nil;
  pr := @r.limbs[0];
  borrow := 0;
  for i := 0 to na - 1 do
  begin
    sv := pa^ - borrow;
    pa := PVarWord(NativeInt(pa) + 8);
    if i < nb then
    begin
      sv := sv - pb^;
      pb := PVarWord(NativeInt(pb) + 8);
    end;
    borrow := 0;
    if sv < 0 then
    begin
      sv := sv + BIG_BASE;
      borrow := 1;
    end;
    pr^ := sv;
    pr := PVarWord(NativeInt(pr) + 8);
  end;
  BNorm(r);
  BSubMag := r;
end;

function BAddSigned(const a, b: TBig): TBig;
var r: TBig;
    c: Integer;
begin
  if a.neg = b.neg then
  begin
    r := BAddMag(a, b);
    r.neg := a.neg;
    BNorm(r);
    BAddSigned := r;
    Exit;
  end;
  c := BCmpMag(a, b);
  if c = 0 then
  begin
    SetLength(r.limbs, 0);
    r.neg := False;
    BAddSigned := r;
    Exit;
  end;
  if c > 0 then
  begin
    r := BSubMag(a, b);
    r.neg := a.neg;
  end
  else
  begin
    r := BSubMag(b, a);
    r.neg := b.neg;
  end;
  BNorm(r);
  BAddSigned := r;
end;

function BNeg(const a: TBig): TBig;
var r: TBig;
begin
  r := a;
  if not BIsZero(r) then r.neg := not r.neg;
  BNeg := r;
end;

function BSubSigned(const a, b: TBig): TBig;
begin
  BSubSigned := BAddSigned(a, BNeg(b));
end;

{ r[0..na+nb-1] := a * b, column by column. A limb product is below 1e18, so
  a column is summed in an Int64 that hands on 8e18 whenever it gets there:
  one division per column in place of two per product. }
procedure BMulSchool(r, a, b: PVarWord; na, nb: Integer);
const LIM = Int64(8000000000000000000);        { 8 * BIG_BASE * BIG_BASE }
var k, i, n: Integer;
    acc, c1, c2, q, hi: Int64;
    pa, pb: PVarWord;
begin
  c1 := 0;                      { what goes to this column }
  c2 := 0;                      { and to the one after it }
  for k := 0 to na + nb - 2 do
  begin
    acc := c1;
    hi := 0;
    i := k - nb + 1;
    if i < 0 then i := 0;
    n := k;
    if n > na - 1 then n := na - 1;
    pa := PVarWord(NativeInt(a) + i * 8);
    pb := PVarWord(NativeInt(b) + (k - i) * 8);
    for i := i to n do
    begin
      acc := acc + pa^ * pb^;
      if acc >= LIM then
      begin
        acc := acc - LIM;
        hi := hi + 8;
      end;
      pa := PVarWord(NativeInt(pa) + 8);
      pb := PVarWord(NativeInt(pb) - 8);
    end;
    q := acc div BIG_BASE;
    PVarWord(NativeInt(r) + k * 8)^ := acc - q * BIG_BASE;
    c1 := c2 + q;
    c2 := hi;
  end;
  PVarWord(NativeInt(r) + (na + nb - 1) * 8)^ := c1;
end;

{ limbs from..from+n-1 of |a| }
function BPart(const a: TBig; from, n: Integer): TBig;
var r: TBig; i: Integer;
begin
  if from + n > Length(a.limbs) then n := Length(a.limbs) - from;
  if n < 0 then n := 0;
  SetLength(r.limbs, n);
  for i := 0 to n - 1 do r.limbs[i] := a.limbs[from + i];
  r.neg := False;
  BNorm(r);
  BPart := r;
end;

{ a := a + |x| * BIG_BASE^at; the sum fits a's limbs }
procedure BAddAt(var a: TBig; const x: TBig; at: Integer);
var i, n: Integer; carry, sv: Int64;
begin
  n := Length(x.limbs);
  carry := 0;
  i := 0;
  while (i < n) or (carry <> 0) do
  begin
    sv := a.limbs[at + i] + carry;
    if i < n then sv := sv + x.limbs[i];
    carry := 0;
    if sv >= BIG_BASE then begin sv := sv - BIG_BASE; carry := 1; end;
    a.limbs[at + i] := sv;
    Inc(i);
  end;
end;

const BIG_KARATSUBA = 40;       { limbs; below it the plain product is faster }

function BMul(const a, b: TBig): TBig;
var r, a0, a1, b0, b1, z0, z1, z2: TBig;
    i, m, na, nb: Integer;
begin
  na := Length(a.limbs);
  nb := Length(b.limbs);
  if (na = 0) or (nb = 0) then
  begin
    SetLength(r.limbs, 0);
    r.neg := False;
    BMul := r;
    Exit;
  end;
  SetLength(r.limbs, na + nb);
  if (na < BIG_KARATSUBA) or (nb < BIG_KARATSUBA) then
    BMulSchool(@r.limbs[0], @a.limbs[0], @b.limbs[0], na, nb)
  else
  begin
    for i := 0 to na + nb - 1 do r.limbs[i] := 0;
    if (na >= 2 * nb) or (nb >= 2 * na) then
    begin
      { very unequal: the long one in pieces as long as the short one }
      i := 0;
      if na > nb then
        while i < na do
        begin
          z0 := BMul(BPart(a, i, nb), b);
          BAddAt(r, z0, i);
          i := i + nb;
        end
      else
        while i < nb do
        begin
          z0 := BMul(BPart(b, i, na), a);
          BAddAt(r, z0, i);
          i := i + na;
        end;
    end
    else
    begin
      { Karatsuba: three half-size products for four }
      m := na;
      if nb > m then m := nb;
      m := (m + 1) div 2;
      a0 := BPart(a, 0, m); a1 := BPart(a, m, na);
      b0 := BPart(b, 0, m); b1 := BPart(b, m, nb);
      z0 := BMul(a0, b0);
      z2 := BMul(a1, b1);
      z1 := BMul(BAddMag(a0, a1), BAddMag(b0, b1));
      z1 := BSubMag(BSubMag(z1, z0), z2);
      BAddAt(r, z0, 0);
      BAddAt(r, z2, 2 * m);
      BAddAt(r, z1, m);
    end;
  end;
  r.neg := a.neg <> b.neg;
  BNorm(r);
  BMul := r;
end;

{ |a| * m, m a small non-negative Int64 below BIG_BASE }
function BMulSmall(const a: TBig; m: Int64): TBig;
var r: TBig;
    i, na: Integer;
    carry, cur, q: Int64;
    pa, pr: PVarWord;
begin
  na := Length(a.limbs);
  r.neg := False;
  if (m = 0) or (na = 0) then
  begin
    SetLength(r.limbs, 0);
    BMulSmall := r;
    Exit;
  end;
  SetLength(r.limbs, na + 2);
  pa := @a.limbs[0];
  pr := @r.limbs[0];
  carry := 0;
  for i := 0 to na - 1 do
  begin
    cur := pa^ * m + carry;
    q := cur div BIG_BASE;
    pr^ := cur - q * BIG_BASE;
    carry := q;
    pa := PVarWord(NativeInt(pa) + 8);
    pr := PVarWord(NativeInt(pr) + 8);
  end;
  r.limbs[na] := carry mod BIG_BASE;
  r.limbs[na + 1] := carry div BIG_BASE;
  BNorm(r);
  BMulSmall := r;
end;

{ |a| div d in one pass, d at most 2^33 (rem * BIG_BASE + limb stays in an
  Int64); remOut gets the remainder }
function BDivSmall(const a: TBig; d: Int64; var remOut: Int64): TBig;
var r: TBig; i: Integer; cur, rem, q: Int64;
begin
  SetLength(r.limbs, Length(a.limbs));
  rem := 0;
  for i := Length(a.limbs) - 1 downto 0 do
  begin
    cur := rem * BIG_BASE + a.limbs[i];
    q := cur div d;
    r.limbs[i] := q;
    rem := cur - q * d;
  end;
  r.neg := False;
  BNorm(r);
  remOut := rem;
  BDivSmall := r;
end;

{ u[0..n] := u - v * qh over n limbs of v; True when it went below zero }
function BSubMul(u, v: PVarWord; n: Integer; qh: Int64): Boolean;
var i: Integer; carry, cur, q, sv: Int64;
begin
  carry := 0;
  for i := 0 to n - 1 do
  begin
    cur := qh * v^ + carry;
    q := cur div BIG_BASE;
    sv := u^ - (cur - q * BIG_BASE);
    if sv < 0 then begin sv := sv + BIG_BASE; q := q + 1; end;
    u^ := sv;
    carry := q;
    u := PVarWord(NativeInt(u) + 8);
    v := PVarWord(NativeInt(v) + 8);
  end;
  u^ := u^ - carry;
  BSubMul := u^ < 0;
end;

{ q[0..na-n] := u div v and u[0..n-1] := u mod v, for u of na + 1 limbs and v of
  n >= 2, both scaled as BDivMod says }
procedure BDivLimbs(q, u, v: PVarWord; na, n: Integer);
var i, j: Integer;
    qh, rh, num, vt, vs, carry: Int64;
    uj, p, pv: PVarWord;
begin
  vt := PVarWord(NativeInt(v) + (n - 1) * 8)^;
  vs := PVarWord(NativeInt(v) + (n - 2) * 8)^;
  for j := na - n downto 0 do
  begin
    uj := PVarWord(NativeInt(u) + j * 8);
    p := PVarWord(NativeInt(uj) + n * 8);
    num := p^ * BIG_BASE + PVarWord(NativeInt(p) - 8)^;
    qh := num div vt;
    if qh >= BIG_BASE then qh := BIG_BASE - 1;
    rh := num - qh * vt;
    while (rh < BIG_BASE) and (qh * vs > rh * BIG_BASE + PVarWord(NativeInt(p) - 16)^) do
    begin
      qh := qh - 1;
      rh := rh + vt;
    end;
    if qh > 0 then
      if BSubMul(uj, v, n, qh) then
      begin
        { one too high: add the divisor back }
        qh := qh - 1;
        carry := 0;
        p := uj;
        pv := v;
        for i := 0 to n - 1 do
        begin
          num := p^ + pv^ + carry;
          carry := 0;
          if num >= BIG_BASE then begin num := num - BIG_BASE; carry := 1; end;
          p^ := num;
          p := PVarWord(NativeInt(p) + 8);
          pv := PVarWord(NativeInt(pv) + 8);
        end;
        p^ := p^ + carry;
      end;
    PVarWord(NativeInt(q) + j * 8)^ := qh;
  end;
end;

{ Long division in base 1e9, Knuth's algorithm D: with the divisor scaled so
  that its top limb is at least BIG_BASE div 2, the two top limbs of the rest
  give a quotient limb that is at most one too high after the test against the
  divisor's second limb.
  Truncates toward zero, sign(r) = sign(a), matching Pascal div/mod. }
procedure BDivMod(const a, b: TBig; var q, r: TBig);
var u, v: TBig;
    i, n: Integer;
    f, num, carry, small: Int64;
begin
  SetLength(q.limbs, 0); q.neg := False;
  SetLength(r.limbs, 0); r.neg := False;
  { ESP: q and r are already zero, and a device keeps running on a math
    error (owner, 2026-09-24) -- the same answer Pascal div/mod give there.
    feature-a-esp-math-errors-keep-the-device-running }
  {$ifdef PXX_PLATFORM_ESP}
  if BIsZero(b) then Exit;
  {$else}
  if BIsZero(b) then RunError(200);          { division by zero }
  {$endif}
  if BCmpMag(a, b) < 0 then
  begin
    r := a;
    BNorm(r);
    Exit;
  end;
  n := Length(b.limbs);
  if n = 1 then
  begin
    q := BDivSmall(a, b.limbs[0], small);
    r := BFromInt(small);
  end
  else
  begin
    f := BIG_BASE div (b.limbs[n - 1] + 1);
    v := BMulSmall(b, f);
    { the scaled dividend, with one limb more }
    SetLength(u.limbs, Length(a.limbs) + 1);
    u.neg := False;
    carry := 0;
    for i := 0 to Length(a.limbs) - 1 do
    begin
      num := a.limbs[i] * f + carry;
      carry := num div BIG_BASE;
      u.limbs[i] := num - carry * BIG_BASE;
    end;
    u.limbs[Length(a.limbs)] := carry;
    SetLength(q.limbs, Length(a.limbs) - n + 1);
    BDivLimbs(@q.limbs[0], @u.limbs[0], @v.limbs[0], Length(a.limbs), n);
    BNorm(u);
    r := BDivSmall(u, f, small);
  end;
  q.neg := a.neg <> b.neg;
  BNorm(q);
  r.neg := a.neg;
  BNorm(r);
end;

{ v, below 1e9, as nine digits at p }
procedure PutLimb(p: NativeInt; v: Int64);
{$if defined(CPUX86_64) or defined(CPUAARCH64)}
var q, x: Int64;
begin
  { eight at once: fours, then pairs, then single digits, a byte each }
  q := v div 100000000;
  PByte(p)^ := Byte(48 + q);
  v := v - q * 100000000;
  q := v div 10000;
  x := ((v - q * 10000) shl 32) or q;
  q := ((x * 10486) shr 20) and $7F0000007F;
  x := ((x - q * 100) shl 16) or q;
  q := ((x * 103) shr 10) and $F000F000F000F;
  PVarWord(p + 1)^ := (((x - q * 10) shl 8) or q) + $3030303030303030;
end;
{$else}
var q: Int64; k: Integer;
begin
  for k := 8 downto 0 do
  begin
    q := v div 10;
    PByte(p + k)^ := Byte(48 + Integer(v - q * 10));
    v := q;
  end;
end;
{$endif}

{ the n digits at p }
function GetDigits(p: NativeInt; n: Integer): Int64;
var v: Int64;
begin
  v := 0;
  {$if defined(CPUX86_64) or defined(CPUAARCH64)}
  if n >= 8 then
  begin
    { eight at once: neighbours are joined to pairs, then fours, then all }
    v := PVarWord(p)^ - $3030303030303030;
    v := (v * 10 + (v shr 8)) and $00FF00FF00FF00FF;
    v := (v * 100 + (v shr 16)) and $0000FFFF0000FFFF;
    v := (v * 10000 + (v shr 32)) and $FFFFFFFF;
    p := p + 8;
    n := n - 8;
  end;
  {$endif}
  while n > 0 do
  begin
    v := v * 10 + (PByte(p)^ - 48);
    Inc(p);
    Dec(n);
  end;
  GetDigits := v;
end;

function BToStr(const a: TBig): AnsiString;
var s, part: AnsiString;
    p: NativeInt;
    i, n, at: Integer;
begin
  n := Length(a.limbs);
  if n = 0 then
  begin
    BToStr := '0';
    Exit;
  end;
  { top limb without padding, the rest zero-padded to 9 digits }
  Str(a.limbs[n - 1], part);
  if a.neg then part := '-' + part;
  at := Length(part);
  SetLength(s, at + 9 * (n - 1));
  for i := 1 to at do s[i] := part[i];
  p := NativeInt(Pointer(s)) + at - 1;         { p + 1 is the next character }
  for i := n - 2 downto 0 do
  begin
    PutLimb(p + 1, a.limbs[i]);
    p := p + 9;
  end;
  BToStr := s;
end;

{ the integer written in decimal at the start of s }
function BFromStr(const s: AnsiString): TBig;
var r: TBig; i, first, last, k, n: Integer; p: NativeInt; w: PVarWord;
begin
  r.neg := False;
  first := 1;
  if (Length(s) >= 1) and ((s[1] = '-') or (s[1] = '+')) then
  begin
    r.neg := s[1] = '-';
    first := 2;
  end;
  { explicit range rather than `in ['0'..'9']`: set membership is a standard
    builtin the riscv32 bare-metal path cannot lower, and this unit has to
    build on every target }
  last := first;
  n := Length(s);
  p := NativeInt(Pointer(s)) - 1;               { p + i is s[i] }
  while (last <= n) and (PByte(p + last)^ >= 48) and (PByte(p + last)^ <= 57) do Inc(last);
  Dec(last);
  n := (last - first + 9) div 9;
  SetLength(r.limbs, n);
  if n > 0 then w := @r.limbs[0];
  for i := 0 to n - 1 do
  begin
    k := last - 8;
    if k < first then k := first;
    w^ := GetDigits(p + k, last - k + 1);
    w := PVarWord(NativeInt(w) + 8);
    last := last - 9;
  end;
  BNorm(r);
  BFromStr := r;
end;

{ ---- bitwise (Python two's-complement semantics) -----------------------

  Bignums here are sign-magnitude base-1e9, which has no bit view, so a bitwise
  op converts BOTH operands to two's-complement 32-bit words, applies the op a
  word at a time, and reads the result back as a signed value. Python's ints are
  infinite-width two's complement; one word more than the larger operand's
  magnitude reproduces the sign extension exactly (that word carries the sign,
  so `-1 & big` keeps big's high bits). }

type TBitWords = array of Int64;       { each below 2^32, least significant first }

{ The magnitude of a in base 2^32, in w; the number of words. Dividing by 2^32
  is a shift and a mask per limb. }
procedure BMagToWords(const a: TBig; var w: TBitWords; var count: Integer);
var cur: TBig; p: PVarWord; rem, v: Int64; n, i, m: Integer;
begin
  n := Length(a.limbs);
  { a limb is just under 30 bits }
  SetLength(w, n + 1);
  cur.neg := False;
  SetLength(cur.limbs, n);
  for i := 0 to n - 1 do cur.limbs[i] := a.limbs[i];
  m := 0;
  while n > 0 do
  begin
    rem := 0;
    p := @cur.limbs[n - 1];
    for i := n - 1 downto 0 do
    begin
      v := rem * BIG_BASE + p^;
      p^ := v shr 32;
      rem := v and $FFFFFFFF;
      p := PVarWord(NativeInt(p) - 8);
    end;
    w[m] := rem;
    Inc(m);
    while (n > 0) and (cur.limbs[n - 1] = 0) do Dec(n);
  end;
  count := m;
end;

{ the number with the n words of w as its magnitude }
function BFromWords(const w: TBitWords; n: Integer): TBig;
var r: TBig; p: PVarWord; k, i, m: Integer; carry, v: Int64;
begin
  r.neg := False;
  SetLength(r.limbs, n + n div 14 + 2);        { 32 bits are 9.64 digits }
  m := 0;
  for k := n - 1 downto 0 do
  begin
    carry := w[k];
    p := @r.limbs[0];
    for i := 0 to m - 1 do
    begin
      v := (p^ shl 32) + carry;
      carry := v div BIG_BASE;
      p^ := v - carry * BIG_BASE;
      p := PVarWord(NativeInt(p) + 8);
    end;
    while carry > 0 do
    begin
      r.limbs[m] := carry mod BIG_BASE;
      carry := carry div BIG_BASE;
      Inc(m);
    end;
  end;
  SetLength(r.limbs, m);
  BNorm(r);
  BFromWords := r;
end;

function BPow2(k: Int64): TBig; forward;

const BIG_WORDS_HALVE = 64;     { words; below it BFromWords alone is faster }

{ the words from..from+n-1 of w; pw[k] is 2^(32 * BIG_WORDS_HALVE * 2^k), made
  when it is needed }
function BFromWordsPart(const w: TBitWords; from, n: Integer; var pw: array of TBig; var np: Integer): TBig;
var t: TBitWords; r: TBig; i, k, m: Integer;
begin
  if n <= BIG_WORDS_HALVE then
  begin
    SetLength(t, n);
    for i := 0 to n - 1 do t[i] := w[from + i];
    BFromWordsPart := BFromWords(t, n);
    Exit;
  end;
  k := 0;
  m := BIG_WORDS_HALVE;
  while m * 2 < n do begin m := m * 2; Inc(k); end;
  while np <= k do
  begin
    if np = 0 then pw[0] := BPow2(32 * BIG_WORDS_HALVE) else pw[np] := BMul(pw[np - 1], pw[np - 1]);
    Inc(np);
  end;
  r := BFromWordsPart(w, from + m, n - m, pw, np);
  r := BMul(r, pw[k]);
  BFromWordsPart := BAddMag(r, BFromWordsPart(w, from, m, pw, np));
end;

function BFromWordsLong(const w: TBitWords; n: Integer): TBig;
var pw: array[0..25] of TBig; np: Integer;
begin
  np := 0;
  BFromWordsLong := BFromWordsPart(w, 0, n, pw, np);
end;

function BFromWordsFast(const w: TBitWords; n: Integer): TBig;
begin
  while (n > 0) and (w[n - 1] = 0) do Dec(n);
  { nearly all: without the powers, and the array for them }
  if n <= BIG_WORDS_HALVE then BFromWordsFast := BFromWords(w, n)
  else BFromWordsFast := BFromWordsLong(w, n);
end;

{ The MAGNITUDE of `a` in base 2, 8 or 16, digits only — no sign, no prefix.
  Those are all powers of two, so the digits are read out of the words, by bit
  index: an octal digit can straddle two words. `bpd` is bits per digit: 1, 3
  or 4. Zero renders as '0'. }
function BMagToBase(const a: TBig; bpd: Integer): AnsiString;
const BDIG = '0123456789abcdef';
var w: TBitWords; n, nd, i, bit, at: Integer; v, top: Int64; s: AnsiString;
begin
  BMagToWords(a, w, n);
  if n = 0 then begin BMagToBase := '0'; Exit; end;
  bit := (n - 1) * 32;
  top := w[n - 1];
  while top > 0 do begin Inc(bit); top := top shr 1; end;
  nd := (bit + bpd - 1) div bpd;
  SetLength(s, nd);
  for i := 0 to nd - 1 do
  begin
    bit := i * bpd;
    at := bit shr 5;
    v := w[at];
    if at + 1 < n then v := v or ((w[at + 1] and 7) shl 32);
    v := (v shr (bit and 31)) and ((1 shl bpd) - 1);
    { digit i counts from the LEAST significant end, so it lands at the END }
    s[nd - i] := BDIG[Integer(v) + 1];
  end;
  BMagToBase := s;
end;

{ x := -x over n words }
procedure BNegWords(var w: TBitWords; n: Integer);
var i: Integer; v, carry: Int64;
begin
  carry := 1;
  for i := 0 to n - 1 do
  begin
    v := (w[i] xor $FFFFFFFF) + carry;
    w[i] := v and $FFFFFFFF;
    carry := v shr 32;
  end;
end;

{ a op s for a machine word s, without going through words: only the low 64
  bits of a matter, and a limb-wise sum gives those, wrapping. op as below. }
function BBitwise64(const a: TBig; s: Int64; op: Integer): TBig;
var lw, t: Int64; i: Integer; r: TBig;
begin
  lw := 0;
  for i := Length(a.limbs) - 1 downto 0 do lw := lw * BIG_BASE + a.limbs[i];
  if a.neg then lw := -lw;
  t := not s;
  if s >= 0 then
    case op of
      0: r := BFromInt(lw and s);
      1: r := BAddSigned(a, BFromInt(s and not lw));
      else r := BAddSigned(a, BFromInt((s and not lw) - (s and lw)));
    end
  else
    { s = -t - 1, t >= 0 }
    case op of
      0: r := BSubSigned(a, BFromInt(lw and t));
      1: r := BFromInt(lw or s);
      else
        begin
          r := BAddSigned(a, BFromInt((t and not lw) - (t and lw)));
          r := BNeg(BAddSigned(r, BFromInt(1)));
        end;
    end;
  BBitwise64 := r;
end;

{ op: 0=AND 1=OR 2=XOR (Python two's-complement) }
function BBitwise(const a, b: TBig; op: Integer): TBig;
var wa, wb, w, i: Integer; ta, tb: TBitWords; r: TBig; neg: Boolean;
begin
  BMagToWords(a, ta, wa); BMagToWords(b, tb, wb);
  w := wa; if wb > w then w := wb; Inc(w);   { +1 for the sign }
  SetLength(ta, w); SetLength(tb, w);
  for i := wa to w - 1 do ta[i] := 0;
  for i := wb to w - 1 do tb[i] := 0;
  if a.neg then BNegWords(ta, w);
  if b.neg then BNegWords(tb, w);
  for i := 0 to w - 1 do
    case op of
      0: ta[i] := ta[i] and tb[i];
      1: ta[i] := ta[i] or tb[i];
      else ta[i] := ta[i] xor tb[i];
    end;
  neg := ta[w - 1] >= $80000000;
  if neg then BNegWords(ta, w);
  while (w > 0) and (ta[w - 1] = 0) do Dec(w);
  r := BFromWordsFast(ta, w);
  r.neg := neg and not BIsZero(r);
  BBitwise := r;
end;

{ 2^k. Squaring for a large k: its cost is that of the last product. }
function BPow2(k: Int64): TBig;
var r: TBig;
begin
  if k < 1024 then
  begin
    r := BFromInt(1);
    while k >= BIG_SHIFT_CHUNK do
    begin
      r := BMulSmall(r, Int64(1) shl BIG_SHIFT_CHUNK);
      k := k - BIG_SHIFT_CHUNK;
    end;
    if k > 0 then r := BMulSmall(r, Int64(1) shl k);
  end
  else
  begin
    r := BPow2(k shr 1);
    r := BMul(r, r);
    if (k and 1) = 1 then r := BMulSmall(r, 2);
  end;
  BPow2 := r;
end;

{ a * 2^k (magnitude doubling preserves the sign, matching Python `<<`) }
function BShl(const a: TBig; k: Int64): TBig;
var r: TBig; wasNeg: Boolean;
begin
  if (k <= 0) or BIsZero(a) then begin BShl := a; Exit; end;
  wasNeg := a.neg;
  if k >= 1024 then r := BMul(a, BPow2(k))
  else
  begin
    r := a;
    while k >= BIG_SHIFT_CHUNK do
    begin
      r := BMulSmall(r, Int64(1) shl BIG_SHIFT_CHUNK);
      k := k - BIG_SHIFT_CHUNK;
    end;
    if k > 0 then r := BMulSmall(r, Int64(1) shl k);
  end;
  r.neg := wasNeg;
  BShl := r;
end;

{ floor(a / 2^k) — Python arithmetic shift right. In place, in steps of
  BIG_SHIFT_CHUNK bits, each of them a shift and a mask per limb. }
function BShr(const a: TBig; k: Int64): TBig;
var q: TBig; p: PVarWord; rem, v, mask: Int64; anyRem: Boolean; i, n, step: Integer;
begin
  if k <= 0 then begin BShr := a; Exit; end;
  n := Length(a.limbs);
  SetLength(q.limbs, n);
  for i := 0 to n - 1 do q.limbs[i] := a.limbs[i];
  anyRem := False;
  while (k > 0) and (n > 0) do
  begin
    step := BIG_SHIFT_CHUNK;
    if k < step then step := k;
    k := k - step;
    mask := (Int64(1) shl step) - 1;
    rem := 0;
    p := @q.limbs[n - 1];
    for i := n - 1 downto 0 do
    begin
      v := rem * BIG_BASE + p^;
      p^ := v shr step;
      rem := v and mask;
      p := PVarWord(NativeInt(p) - 8);
    end;
    if rem <> 0 then anyRem := True;
    while (n > 0) and (q.limbs[n - 1] = 0) do Dec(n);
  end;
  q.neg := False;
  BNorm(q);
  { Python `>>` FLOORS and this truncates toward zero, so a negative dividend
    with ANY nonzero remainder -- in any step -- is one more in magnitude. }
  if a.neg and anyRem then q := BAddMag(q, BFromInt(1));
  q.neg := a.neg and not BIsZero(q);
  BShr := q;
end;

{ ---- slot accessors ---------------------------------------------------- }

function SlotTag(p: Pointer): NativeInt;
var w: PPromoWord;
begin
  w := PPromoWord(p);
  SlotTag := w^;
end;

function SlotPayloadAddr(p: Pointer): Pointer;
begin
  SlotPayloadAddr := Pointer(NativeInt(p) + SizeOf(NativeInt));
end;

function SlotInt(p: Pointer): Int64;
var w: PPromoWord;
begin
  w := PPromoWord(SlotPayloadAddr(p));
  SlotInt := Int64(w^);
end;

{ ---- bignum <-> managed-string serialization --------------------------- }

{ Pack a TBig into an AnsiString: one sign byte, then each base-1e9 limb as
  8 little-endian bytes. Binary rather than decimal so no base conversion
  happens on the round trip. }
function PackBig(const a: TBig): AnsiString;
var s: AnsiString;
    i, k: Integer;
    v: Int64;
begin
  { sized once: appending a byte at a time reallocated the string 8 times a
    limb, and PackBig runs on every heap-tier result }
  SetLength(s, 1 + 8 * Length(a.limbs));
  if a.neg then s[1] := #1 else s[1] := #0;
  for i := 0 to Length(a.limbs) - 1 do
  begin
    v := a.limbs[i];
    for k := 0 to 7 do
    begin
      s[2 + i * 8 + k] := Chr(Byte(v and 255));
      v := v shr 8;
    end;
  end;
  PackBig := s;
end;

function UnpackBig(const s: AnsiString): TBig;
var r: TBig;
    n, i, k: Integer;
    v: Int64;
begin
  n := (Length(s) - 1) div 8;
  r.neg := (Length(s) >= 1) and (Ord(s[1]) = 1);
  SetLength(r.limbs, n);
  for i := 0 to n - 1 do
  begin
    v := 0;
    for k := 7 downto 0 do
      v := (v shl 8) or Int64(Ord(s[1 + i * 8 + k + 1]));
    r.limbs[i] := v;
  end;
  UnpackBig := r;
end;

{ A packed payload as an Int64, when it fits one. Only 32-bit targets call
  this, so it does no 64-bit division (a software loop there): at most 3
  limbs, and a 3-limb value fits exactly when its limbs are at most
  9|223372036|854775807 -- or ...808 when negative, so Low(Int64) is accepted.
  A negative value accumulates in the negative domain for the same reason. }
function PackedToInt64(const s: AnsiString; var v: Int64): Boolean;
var n, i, k: Integer;
    limb: LongInt;
    acc: Int64;
    ls: array[0..2] of Int64;
    neg: Boolean;
    base: NativeInt;
begin
  PackedToInt64 := False;
  if Length(s) < 1 then Exit;
  n := (Length(s) - 1) shr 3;               { not div: a software loop on i386 }
  if n > 3 then Exit;                       { >= 1e27 }
  neg := Ord(s[1]) = 1;
  { Through a byte pointer (s[i] is a checked, uniquing access per byte), and
    only the low 4 bytes of each 8-byte word: a limb is below 1e9 < 2^30, so
    the high 4 are zero and a 32-bit accumulator is exact. }
  base := NativeInt(Pointer(s)) + 1;
  for i := 0 to n - 1 do
  begin
    limb := 0;
    for k := 3 downto 0 do
      limb := (limb shl 8) or LongInt(PByte(base + i * 8 + k)^);
    ls[i] := limb;
  end;
  if n = 3 then
  begin
    if ls[2] > 9 then Exit;
    if ls[2] = 9 then
    begin
      if ls[1] > 223372036 then Exit;
      if (ls[1] = 223372036) and (ls[0] > 854775807 + Ord(neg)) then Exit;
    end;
  end;
  acc := 0;
  for i := n - 1 downto 0 do
    if neg then acc := acc * BIG_BASE - ls[i]
    else acc := acc * BIG_BASE + ls[i];
  v := acc;
  PackedToInt64 := True;
end;

{ Read a slot as a bignum, whichever tier it is in. }
function SlotBig(p: Pointer): TBig;
var sp: PPromoStr;
begin
  if SlotTag(p) = PROMO_TAG_HEAP then
  begin
    sp := PPromoStr(SlotPayloadAddr(p));
    SlotBig := UnpackBig(sp^);
  end
  else
    SlotBig := BFromInt(SlotInt(p));
end;

{ ---- stores ------------------------------------------------------------ }

procedure StoreBig(dst: Pointer; const r: TBig); forward;

{ Does this Int64 fit the target's native inline word? Always on a 64-bit
  target; on a 32-bit one it gates the mixed fast forms below. }
function NativeFits(v: Int64): Boolean;
begin
  if SizeOf(NativeInt) >= 8 then NativeFits := True
  else NativeFits := (v <= 2147483647) and (v >= -2147483648);
end;

procedure PXXPromoClear(dst: Pointer);
var sp: PPromoStr;
    w: PPromoWord;
begin
  if PPromoWord(dst)^ = PROMO_TAG_HEAP then
  begin
    sp := PPromoStr(Pointer(NativeInt(dst) + SizeOf(NativeInt)));
    sp^ := '';                       { managed release }
  end;
  w := PPromoWord(dst);
  w^ := PROMO_TAG_INLINE;
  w := PPromoWord(Pointer(NativeInt(dst) + SizeOf(NativeInt)));
  w^ := 0;
end;

{ Blind initialisation of a FRESH slot: writes tag and payload without reading
  either. PXXPromoClear cannot be used on uninitialised memory because it tests
  the old tag and would release a garbage payload. Used for compiler temps,
  which is also why promo needs no IR_ZERO_SYM — an op several backends do not
  implement. }
procedure PXXPromoInit(dst: Pointer);
var w: PPromoWord;
begin
  w := PPromoWord(dst);
  w^ := PROMO_TAG_INLINE;
  w := PPromoWord(SlotPayloadAddr(dst));
  w^ := 0;
end;

{ The spill half of PXXPromoFromInt, kept in its own routine — HISTORICALLY on
  purpose, and as of 2026-08-30 no longer necessary.

  THE RULE THIS COMMENT USED TO STATE IS RETIRED. It said: a function that so
  much as mentions a TBig pays managed prologue/epilogue on EVERY call, because
  the record holds a dynamic array, so its temps were zero-inited and finalized
  whether or not the branch using them ran — measured at ~344 ns for one
  PXXPromoAddInt with the slow path inline versus a handful of instructions
  split out. It ended "Keep every hot routine free of TBig."

  That was a correct diagnosis of a CODEGEN defect and a workaround for it, and
  the defect is fixed: d27b4a28a
  (bug-a-managed-temps-for-an-untaken-branch-are-still-init-and-finalized).
  The real cause turned out to be neither the zeroing nor the branch — AN_SEQ
  called IRFlushPostCallIntf once per statement, so a temp created inside an
  `if` had its finalize emitted into the MERGE block and ran on every call.

  Re-measured after the fix by un-splitting PXXPromoCmp (inlining CmpSlow back
  into it) and diffing the emitted program: **the unsplit form adds 2 rep-stosb
  and 282 instructions to the whole binary**, against a prologue that used to
  zero 21 managed temps and finalize them in 30 calls within its first 400
  instructions. The isolated repro closed from 47x to ~1.8x on the same box.
  A static instruction diff rather than a timing, deliberately: the box was at
  load 13.9 and could not resolve the difference, while the instruction count
  cannot be contended.

  So: **do NOT hand-split a new routine to keep it free of TBig.** The splits
  below (FromIntSpill, and the AddSlowVV/SubSlowVV/MulSlowVV/DivSlow/CmpSlow
  set added in 0c3ad8a10) are kept because they are harmless and working, not
  because they are load-bearing — deleting eight correct routines to recover 2
  instructions is churn. If you are editing this file anyway, folding one back
  in is safe. Mod/And/Or/Xor/Shl/Shr/ToStr/ToVariant were never split and now
  never need to be. }
procedure FromIntSpill(dst: Pointer; v: Int64);
begin
  StoreBig(dst, BFromInt(v));
end;

procedure PXXPromoFromInt(dst: Pointer; v: Int64);
var w: PPromoWord;
begin
  { The inline tier is ONE NATIVE WORD. On a 32-bit target that is narrower than
    the Int64 this routine accepts, so a value that does not fit must spill to
    the heap rather than truncate — which is also what makes the 32-bit inline
    tier correct for free, since every arithmetic fast path funnels its result
    through here. }
  if (SizeOf(NativeInt) < 8) and ((v > 2147483647) or (v < -2147483648)) then
  begin
    FromIntSpill(dst, v);
    Exit;
  end;
  if PPromoWord(dst)^ <> PROMO_TAG_INLINE then PXXPromoClear(dst);
  w := PPromoWord(dst);
  w^ := PROMO_TAG_INLINE;
  w := PPromoWord(Pointer(NativeInt(dst) + SizeOf(NativeInt)));
  w^ := NativeInt(v);
end;

{ Store a bignum result, demoting back to the inline tier whenever it fits.
  Demotion is not an optimization detail — without it a value that grew and then
  shrank would stay boxed forever, and every later op would pay the unpack. }
{ Can this bignum live in the INLINE tier — i.e. does it fit one NATIVE word?
  Not "does it fit an Int64": on a 32-bit target the inline payload is 32 bits,
  and demoting an Int64-sized value there sent StoreBig back into
  PXXPromoFromInt, which had called StoreBig precisely because the value did not
  fit — infinite recursion, stack overflow, segfault. It could not happen on
  x86-64, where NativeInt is already 8 bytes, which is why it only ever showed
  up on i386. }
function BToI64(const r: TBig; var v: Int64): Boolean; forward;

function BToNative(const r: TBig; var v: Int64): Boolean;
var acc: Int64;
begin
  BToNative := False;
  if not BToI64(r, acc) then Exit;
  if SizeOf(NativeInt) < 8 then
    if (acc > 2147483647) or (acc < -2147483648) then Exit;
  v := acc;
  BToNative := True;
end;

function BToI64(const r: TBig; var v: Int64): Boolean;
var i: Integer;
    acc: Int64;
begin
  BToI64 := False;
  if Length(r.limbs) > 3 then Exit;         { >= 1e27, far past any native word }
  acc := 0;
  if r.neg then
    { Accumulate in the NEGATIVE domain: two's complement is asymmetric, so
      Low(Int64) — whose magnitude has no positive counterpart — must demote
      too. The positive-magnitude loop rejected exactly that value, leaving a
      -2^63 cell stranded on the heap tier (where a container slot loses its
      managed payload). Guard is exact: trunc-div of a negative is the ceiling
      of the real quotient, and `acc >= ceil((Low+limb)/BASE)` is precisely
      `acc*BASE - limb >= Low` for integer acc. }
    for i := Length(r.limbs) - 1 downto 0 do
    begin
      if acc < (Low(Int64) + r.limbs[i]) div BIG_BASE then Exit;
      acc := acc * BIG_BASE - r.limbs[i];
    end
  else
    for i := Length(r.limbs) - 1 downto 0 do
    begin
      if acc > (High(Int64) - r.limbs[i]) div BIG_BASE then Exit;
      acc := acc * BIG_BASE + r.limbs[i];
    end;
  v := acc;
  BToI64 := True;
end;

procedure StoreBig(dst: Pointer; const r: TBig);
var sp: PPromoStr;
    w: PPromoWord;
    small: Int64;
begin
  { Demote whenever the value fits the inline tier. Writing the payload DIRECTLY
    rather than calling PXXPromoFromInt keeps this free of the recursion above
    by construction, and skips a decimal round trip that used to cost a
    BToStr + Val on every stored result. }
  if BToNative(r, small) then
  begin
    PXXPromoClear(dst);
    w := PPromoWord(SlotPayloadAddr(dst));
    w^ := NativeInt(small);
    Exit;
  end;
  PXXPromoClear(dst);
  w := PPromoWord(dst);
  w^ := PROMO_TAG_HEAP;
  sp := PPromoStr(SlotPayloadAddr(dst));
  sp^ := PackBig(r);
end;

{ Exact decimal -> promotable int. The inverse of PXXPromoToStr, and what lets
  a literal wider than Int64 be written down at all: the lexer folds every
  literal to 64 bits, so a wide one has to arrive here as TEXT. }
type
  TFromStrCacheEntry = record
    Key: AnsiString;                 { the mask/2^63/2^64 constants recur on
                                       every loop iteration }
    Tag: NativeInt;
    InlineVal: NativeInt;
    Payload: AnsiString;
  end;
var
  FromStrCache: array[0..3] of TFromStrCacheEntry;
  {$ifdef PXX_THREADSAFE}
  FromStrBusy: Integer;
  {$endif}

function PromoFromStrSlot(const s: AnsiString): Integer;
begin
  if s = '' then begin PromoFromStrSlot := 0; Exit; end;
  PromoFromStrSlot := (Length(s) + Ord(s[1]) + Ord(s[Length(s)])) mod 4;
end;

{ TBig-free cache probe/write, split out so the hot repeat path never pays the
  managed-record prologue (the 344ns landmine). }
function PromoFromStrCached(dst: Pointer; const s: AnsiString): Boolean;
var w: PPromoWord; sp: PPromoStr; c: Integer;
begin
  PromoFromStrCached := False;
  if Length(s) > 40 then Exit;
  c := PromoFromStrSlot(s);
  {$ifdef PXX_THREADSAFE}
  { another thread is in it: not found }
  if Integer(__pxxatomic_xchg(@FromStrBusy, 1)) <> 0 then Exit;
  {$endif}
  if (FromStrCache[c].Key = '') or (s <> FromStrCache[c].Key) then
  begin
    {$ifdef PXX_THREADSAFE} if Integer(__pxxatomic_xchg(@FromStrBusy, 0)) = 0 then ; {$endif}
    Exit;
  end;
  if FromStrCache[c].Tag = PROMO_TAG_INLINE then
    PXXPromoFromInt(dst, FromStrCache[c].InlineVal)
  else
  begin
    PXXPromoClear(dst);
    w := PPromoWord(dst);
    w^ := PROMO_TAG_HEAP;
    sp := PPromoStr(SlotPayloadAddr(dst));
    sp^ := FromStrCache[c].Payload;
  end;
  {$ifdef PXX_THREADSAFE} if Integer(__pxxatomic_xchg(@FromStrBusy, 0)) = 0 then ; {$endif}
  PromoFromStrCached := True;
end;

procedure PromoFromStrRemember(dst: Pointer; const s: AnsiString);
var sp: PPromoStr; c: Integer;
begin
  c := PromoFromStrSlot(s);
  {$ifdef PXX_THREADSAFE}
  if Integer(__pxxatomic_xchg(@FromStrBusy, 1)) <> 0 then Exit;
  {$endif}
  FromStrCache[c].Key := s;
  FromStrCache[c].Tag := SlotTag(dst);
  if FromStrCache[c].Tag = PROMO_TAG_INLINE then
    FromStrCache[c].InlineVal := PPromoWord(SlotPayloadAddr(dst))^
  else
  begin
    sp := PPromoStr(SlotPayloadAddr(dst));
    FromStrCache[c].Payload := sp^;
  end;
  {$ifdef PXX_THREADSAFE} if Integer(__pxxatomic_xchg(@FromStrBusy, 0)) = 0 then ; {$endif}
end;

procedure PXXPromoFromStr(dst: Pointer; const s: AnsiString);
begin
  if PromoFromStrCached(dst, s) then Exit;
  StoreBig(dst, BFromStr(s));
  { only a constant that comes back: a long one is a result }
  if Length(s) <= 40 then PromoFromStrRemember(dst, s);
end;

procedure PXXPromoCopy(dst, src: Pointer);
var sp, dp: PPromoStr;
    w: PPromoWord;
begin
  if dst = src then Exit;
  if PPromoWord(src)^ = PROMO_TAG_HEAP then
  begin
    PXXPromoClear(dst);
    w := PPromoWord(dst);
    w^ := PROMO_TAG_HEAP;
    sp := PPromoStr(Pointer(NativeInt(src) + SizeOf(NativeInt)));
    dp := PPromoStr(Pointer(NativeInt(dst) + SizeOf(NativeInt)));
    dp^ := sp^;                      { managed retain }
  end
  else
    PXXPromoFromInt(dst, Int64(PPromoWord(NativeInt(src) + SizeOf(NativeInt))^));
end;

{ ---- the Int64 tier of a 32-bit target -----------------------------------

  On a 32-bit target the inline word is 32 bits, so every value from 2^31 to
  2^63 -- a tick counter, a millisecond timestamp, ordinary numbers on an ESP32
  -- lives on the HEAP tier, and each add went UnpackBig -> BAddSigned ->
  PackBig: ~57k instructions (frankb-12, i386), so a loop that takes 0.55 s on
  x86-64 could not finish in 600 s on C3 silicon. These two read and write the
  packed form straight to and from an Int64, so an add or subtract whose
  operands and result all fit Int64 never builds a TBig; only an Int64 overflow
  takes the bignum tier. On a 64-bit target such values are already inline and
  never get here: every caller tests SizeOf(NativeInt) < 8 first. }

{ The slot's value as an Int64, when it has one. The heap form is canonical
  (StoreBig demotes), but a heap value may still fit Int64 without fitting the
  32-bit inline word -- which is the whole point. }
function SlotToInt64(p: Pointer; var v: Int64): Boolean;
var sp: PPromoStr;
begin
  if SlotTag(p) <> PROMO_TAG_HEAP then
  begin
    v := SlotInt(p);
    SlotToInt64 := True;
    Exit;
  end;
  sp := PPromoStr(SlotPayloadAddr(p));
  SlotToInt64 := PackedToInt64(sp^, v);
end;

{ m := m div 1e9, rem := m mod 1e9, with no division at all. On i386 every
  integer div -- a LongInt one included -- is a 64-step software loop, and two
  per limb cost more than the whole add. Only shifts and multiplies (inline
  there) are used: m shr 30 never exceeds m div 1e9, because 2^30 > 1e9, so
  subtracting that many 1e9s keeps q*1e9 + m invariant and shrinks m to under
  2^30 in about ten rounds from 2^63; one more 1e9 may remain. }
procedure DivBigBase(var m: QWord; var rem: Int64);
var q, t: QWord;
begin
  q := 0;
  while m >= 1073741824 do
  begin
    t := m shr 30;
    q := q + t;
    m := m - t * BIG_BASE;
  end;
  if m >= BIG_BASE then
  begin
    q := q + 1;
    m := m - BIG_BASE;
  end;
  rem := Int64(m);
  m := q;
end;

{ dst := v, choosing the tier; the heap form is exactly PackBig(BFromInt(v)) }
procedure SlotStoreInt64(dst: Pointer; v: Int64);
var s: AnsiString;
    w: PPromoWord;
    sp: PPromoStr;
    m: QWord;
    ls: array[0..2] of Int64;
    limb: LongInt;
    nl, i, k: Integer;
    base: NativeInt;
begin
  if NativeFits(v) then
  begin
    PXXPromoFromInt(dst, v);
    Exit;
  end;
  { magnitude without negating Low(Int64), which has no positive Int64 }
  if v < 0 then m := QWord(-(v + 1)) + 1 else m := QWord(v);
  nl := 0;
  while m > 0 do
  begin
    DivBigBase(m, ls[nl]);
    Inc(nl);
  end;
  { a fresh SetLength string is unique, so writing through its pointer is
    safe, and skips the per-byte uniquing check of s[i] := }
  SetLength(s, 1 + 8 * nl);
  base := NativeInt(Pointer(s));
  if v < 0 then PByte(base)^ := 1 else PByte(base)^ := 0;
  for i := 0 to nl - 1 do
  begin
    limb := LongInt(ls[i]);                 { < 1e9: the high 4 bytes are 0 }
    for k := 0 to 3 do
    begin
      PByte(base + 1 + i * 8 + k)^ := Byte(limb and 255);
      PByte(base + 5 + i * 8 + k)^ := 0;
      limb := limb shr 8;
    end;
  end;
  PXXPromoClear(dst);
  w := PPromoWord(dst);
  w^ := PROMO_TAG_HEAP;
  sp := PPromoStr(SlotPayloadAddr(dst));
  sp^ := s;
end;

{ ---- arithmetic -------------------------------------------------------- }

{ The inline fast path is tried first and only falls back to the bignum tier on
  overflow, so a value that never leaves int64 never touches the heap. }

procedure AddSlowVV(dst, a, b: Pointer);
begin
  StoreBig(dst, BAddSigned(SlotBig(a), SlotBig(b)));
end;

procedure AddOvf(dst: Pointer; x, y: Int64);
begin
  StoreBig(dst, BAddSigned(BFromInt(x), BFromInt(y)));
end;

procedure PXXPromoAdd(dst, a, b: Pointer);
var x, y, r: Int64;
begin
  if (PPromoWord(a)^ = PROMO_TAG_INLINE) and (PPromoWord(b)^ = PROMO_TAG_INLINE) then
  begin
    x := Int64(PPromoWord(NativeInt(a) + SizeOf(NativeInt))^); y := Int64(PPromoWord(NativeInt(b) + SizeOf(NativeInt))^);
    r := x + y;
    { signed overflow: the result's sign disagrees with both operands' }
    if ((x >= 0) = (y >= 0)) and ((r >= 0) <> (x >= 0)) then
      AddOvf(dst, x, y)
    else
      begin if (SizeOf(NativeInt) >= 8) and (PPromoWord(dst)^ = PROMO_TAG_INLINE) then PPromoWord(NativeInt(dst) + SizeOf(NativeInt))^ := NativeInt(r) else PXXPromoFromInt(dst, r); end;
    Exit;
  end;
  if (SizeOf(NativeInt) < 8) and SlotToInt64(a, x) and SlotToInt64(b, y) then
  begin
    r := x + y;
    if not (((x >= 0) = (y >= 0)) and ((r >= 0) <> (x >= 0))) then
    begin
      SlotStoreInt64(dst, r);
      Exit;
    end;
  end;
  AddSlowVV(dst, a, b);
end;

{ ---- packed-form fast paths for the unsigned-mask idiom -----------------
  The SLOT heap payload is the PackBig binary (sign byte + base-1e9 limbs as
  8-byte LE words). The DO/LOOP boundary check (`(i-lim) & 0xFF..F`, unsigned
  compare, `-= 2^64`) runs these per iteration; the general path's
  unpack/repack profiled as the interpreter's dominant cost. }

{ the packed form of an unsigned 64-bit value (0 or 3 limbs) }
function SlotPackU64(u: QWord): AnsiString;
var s: AnsiString; i, k, nl: Integer; limb: Int64;
    ls: array[0..2] of Int64;
begin
  nl := 0;
  while u > 0 do
  begin
    ls[nl] := Int64(u mod 1000000000);
    u := u div 1000000000;
    Inc(nl);
  end;
  s := #0;
  for i := 0 to nl - 1 do
  begin
    limb := ls[i];
    for k := 0 to 7 do
    begin
      s := s + Chr(Byte(limb and 255));
      limb := limb shr 8;
    end;
  end;
  SlotPackU64 := s;
end;

{ packed positive payload -> QWord, when it is below 2^64; False otherwise.
  Three limbs reach 10^27, so the third needs a look: 2^64-1 is 18, then
  446744073709551615. `v & 0xFFFFFFFFFFFFFFFF` answered v itself for every v
  from 2^64 up to 10^27. }
function SlotPackedToU64(const s: AnsiString; var u: QWord): Boolean;
var n, i, k: Integer; limb: Int64; m: QWord;
begin
  SlotPackedToU64 := False;
  if (Length(s) < 1) or (Ord(s[1]) <> 0) then Exit;
  n := (Length(s) - 1) div 8;
  if n > 3 then Exit;
  u := 0;
  m := 1;
  for i := 0 to n - 1 do
  begin
    limb := 0;
    for k := 7 downto 0 do
      limb := (limb shl 8) or Ord(s[1 + i * 8 + k + 1]);
    if (i = 2) and ((limb > 18) or ((limb = 18) and (u > QWord(446744073709551615)))) then Exit;
    u := u + QWord(limb) * m;
    m := m * 1000000000;
  end;
  SlotPackedToU64 := True;
end;

var
  SlotMask64Packed: AnsiString;      { PackBig(2^64-1), lazily built }
  SlotPow64Packed: AnsiString;       { PackBig(2^64) }

{ 2^64 exceeds a QWord literal; its base-1e9 limbs are spelled out }
function SlotPackPow64: AnsiString;
var s: AnsiString; limb: Int64; k, i: Integer; ls: array[0..2] of Int64;
begin
  ls[0] := 709551616; ls[1] := 446744073; ls[2] := 18;
  s := #0;
  for i := 0 to 2 do
  begin
    limb := ls[i];
    for k := 0 to 7 do
    begin
      s := s + Chr(Byte(limb and 255));
      limb := limb shr 8;
    end;
  end;
  SlotPackPow64 := s;
end;

procedure SlotWriteHeap(dst: Pointer; const payload: AnsiString);
var w: PPromoWord; sp: PPromoStr;
begin
  PXXPromoClear(dst);
  w := PPromoWord(dst);
  w^ := PROMO_TAG_HEAP;
  sp := PPromoStr(SlotPayloadAddr(dst));
  sp^ := payload;
end;

{ dst := the unsigned 64-bit reading of inline v }
procedure SlotStoreUnsigned64(dst: Pointer; v: Int64);
begin
  if v >= 0 then PXXPromoFromInt(dst, v)
  else SlotWriteHeap(dst, SlotPackU64(QWord(v)));
end;

procedure SubOvf(dst: Pointer; x, y: Int64);
begin
  StoreBig(dst, BSubSigned(BFromInt(x), BFromInt(y)));
end;

procedure SubSlowVV(dst, a, b: Pointer);
var su: QWord;
begin
  { fast path: [2^63..2^64) - 2^64 = the two's-complement int64 reading — the
    sign-convert half of the masked-cell idiom, no bignum traffic }
  if (SlotTag(a) = PROMO_TAG_HEAP) and (SlotTag(b) = PROMO_TAG_HEAP) then
  begin
    if SlotPow64Packed = '' then SlotPow64Packed := SlotPackPow64;
    if PPromoStr(SlotPayloadAddr(b))^ = SlotPow64Packed then
      if SlotPackedToU64(PPromoStr(SlotPayloadAddr(a))^, su) then
        if su >= QWord(9223372036854775807) + 1 then
        begin
          PXXPromoFromInt(dst, Int64(su));   { wraps to su - 2^64 exactly }
          Exit;
        end;
  end;
  StoreBig(dst, BSubSigned(SlotBig(a), SlotBig(b)));
end;

procedure PXXPromoSub(dst, a, b: Pointer);
var x, y, r: Int64;
begin
  if (PPromoWord(a)^ = PROMO_TAG_INLINE) and (PPromoWord(b)^ = PROMO_TAG_INLINE) then
  begin
    x := Int64(PPromoWord(NativeInt(a) + SizeOf(NativeInt))^); y := Int64(PPromoWord(NativeInt(b) + SizeOf(NativeInt))^);
    r := x - y;
    if ((x >= 0) <> (y >= 0)) and ((r >= 0) <> (x >= 0)) then
      SubOvf(dst, x, y)
    else
      begin if (SizeOf(NativeInt) >= 8) and (PPromoWord(dst)^ = PROMO_TAG_INLINE) then PPromoWord(NativeInt(dst) + SizeOf(NativeInt))^ := NativeInt(r) else PXXPromoFromInt(dst, r); end;
    Exit;
  end;
  if (SizeOf(NativeInt) < 8) and SlotToInt64(a, x) and SlotToInt64(b, y) then
  begin
    r := x - y;
    if not (((x >= 0) <> (y >= 0)) and ((r >= 0) <> (x >= 0))) then
    begin
      SlotStoreInt64(dst, r);
      Exit;
    end;
  end;
  SubSlowVV(dst, a, b);
end;

procedure MulSlowVV(dst, a, b: Pointer);
begin
  StoreBig(dst, BMul(SlotBig(a), SlotBig(b)));
end;

procedure MulOvf(dst: Pointer; x, y: Int64);
begin
  StoreBig(dst, BMul(BFromInt(x), BFromInt(y)));
end;

procedure PXXPromoMul(dst, a, b: Pointer);
var x, y, r: Int64;
begin
  if (PPromoWord(a)^ = PROMO_TAG_INLINE) and (PPromoWord(b)^ = PROMO_TAG_INLINE) then
  begin
    x := Int64(PPromoWord(NativeInt(a) + SizeOf(NativeInt))^); y := Int64(PPromoWord(NativeInt(b) + SizeOf(NativeInt))^);
    if (x = 0) or (y = 0) then
    begin
      begin if (SizeOf(NativeInt) >= 8) and (PPromoWord(dst)^ = PROMO_TAG_INLINE) then PPromoWord(NativeInt(dst) + SizeOf(NativeInt))^ := NativeInt(0) else PXXPromoFromInt(dst, 0); end;
      Exit;
    end;
    r := x * y;
    { division is the portable overflow oracle: no {$Q+} dependency, and it is
      correct on every target including the 32-bit cores.

      The Low(Int64)/-1 pair is excluded FIRST, not alongside: `r div y` is the
      very division the hardware traps on (SIGFPE — the quotient 2^63 does not
      fit), so testing it in the same expression evaluated the trap before the
      guard could veto it. The guard was already here and already correct in
      intent; it just sat on the wrong side of the operator. Falling through
      leaves the bignum path to produce 2^63 exactly. }
    if ((x = -1) and (y = Low(Int64))) or ((y = -1) and (x = Low(Int64))) then
      { the true product is 2^63, which does not fit — and probing it with the
        oracle below would be the very division that traps }
      MulOvf(dst, x, y)
    else if r div y = x then
      begin if (SizeOf(NativeInt) >= 8) and (PPromoWord(dst)^ = PROMO_TAG_INLINE) then PPromoWord(NativeInt(dst) + SizeOf(NativeInt))^ := NativeInt(r) else PXXPromoFromInt(dst, r); end
    else
      MulOvf(dst, x, y);
    Exit;
  end;
  MulSlowVV(dst, a, b);
end;

{ ---- mixed promo-with-machine-int fast forms ----------------------------

  `p + n` where n is an ordinary integer used to cost FIVE runtime calls: init a
  temp, box n into it, init a result temp, add, copy back. These collapse it to
  one by taking the machine int directly — the common shape in real code (loop
  accumulators, counters, small constants).

  Aliasing dst = a is safe and intended (`p := p + n` writes straight into p):
  every operand is read into a local before anything is stored. }

procedure AddIntSlow(dst, a: Pointer; b: Int64);
begin
  StoreBig(dst, BAddSigned(SlotBig(a), BFromInt(b)));
end;

procedure PXXPromoAddInt(dst, a: Pointer; b: Int64);
var x, r: Int64;
begin
  if (PPromoWord(a)^ = PROMO_TAG_INLINE) and ((SizeOf(NativeInt) >= 8) or NativeFits(b)) then
  begin
    x := Int64(PPromoWord(NativeInt(a) + SizeOf(NativeInt))^);
    r := x + b;
    if ((x >= 0) = (b >= 0)) and ((r >= 0) <> (x >= 0)) then
      AddIntSlow(dst, a, b)
    else
      begin if (SizeOf(NativeInt) >= 8) and (PPromoWord(dst)^ = PROMO_TAG_INLINE) then PPromoWord(NativeInt(dst) + SizeOf(NativeInt))^ := NativeInt(r) else PXXPromoFromInt(dst, r); end;
    Exit;
  end;
  if (SizeOf(NativeInt) < 8) and SlotToInt64(a, x) then
  begin
    r := x + b;
    if not (((x >= 0) = (b >= 0)) and ((r >= 0) <> (x >= 0))) then
    begin
      SlotStoreInt64(dst, r);
      Exit;
    end;
  end;
  AddIntSlow(dst, a, b);
end;

procedure SubIntSlow(dst, a: Pointer; b: Int64);
begin
  StoreBig(dst, BSubSigned(SlotBig(a), BFromInt(b)));
end;

procedure PXXPromoSubInt(dst, a: Pointer; b: Int64);
var x, r: Int64;
begin
  if (PPromoWord(a)^ = PROMO_TAG_INLINE) and ((SizeOf(NativeInt) >= 8) or NativeFits(b)) then
  begin
    x := Int64(PPromoWord(NativeInt(a) + SizeOf(NativeInt))^);
    r := x - b;
    if ((x >= 0) <> (b >= 0)) and ((r >= 0) <> (x >= 0)) then
      SubIntSlow(dst, a, b)
    else
      begin if (SizeOf(NativeInt) >= 8) and (PPromoWord(dst)^ = PROMO_TAG_INLINE) then PPromoWord(NativeInt(dst) + SizeOf(NativeInt))^ := NativeInt(r) else PXXPromoFromInt(dst, r); end;
    Exit;
  end;
  if (SizeOf(NativeInt) < 8) and SlotToInt64(a, x) then
  begin
    r := x - b;
    if not (((x >= 0) <> (b >= 0)) and ((r >= 0) <> (x >= 0))) then
    begin
      SlotStoreInt64(dst, r);
      Exit;
    end;
  end;
  SubIntSlow(dst, a, b);
end;

procedure MulIntSlow(dst, a: Pointer; b: Int64);
begin
  StoreBig(dst, BMul(SlotBig(a), BFromInt(b)));
end;

procedure PXXPromoMulInt(dst, a: Pointer; b: Int64);
var x, r: Int64;
begin
  if (PPromoWord(a)^ = PROMO_TAG_INLINE) and ((SizeOf(NativeInt) >= 8) or NativeFits(b)) then
  begin
    x := Int64(PPromoWord(NativeInt(a) + SizeOf(NativeInt))^);
    if (x = 0) or (b = 0) then
    begin
      begin if (SizeOf(NativeInt) >= 8) and (PPromoWord(dst)^ = PROMO_TAG_INLINE) then PPromoWord(NativeInt(dst) + SizeOf(NativeInt))^ := NativeInt(0) else PXXPromoFromInt(dst, 0); end;
      Exit;
    end;
    r := x * b;
    { The Low(Int64)/-1 guards go FIRST, as in PXXPromoMul: written after
      `r div b = x` they were evaluated after the very division the hardware
      traps on, so `-2**63 * -1` through this mixed form died with SIGFPE. }
    if not ((x = -1) and (b = Low(Int64))) and not ((b = -1) and (x = Low(Int64)))
       and (r div b = x) then
      begin if (SizeOf(NativeInt) >= 8) and (PPromoWord(dst)^ = PROMO_TAG_INLINE) then PPromoWord(NativeInt(dst) + SizeOf(NativeInt))^ := NativeInt(r) else PXXPromoFromInt(dst, r); end
    else
      MulIntSlow(dst, a, b);
    Exit;
  end;
  MulIntSlow(dst, a, b);
end;

procedure DivSlow(dst, a, b: Pointer);
var q, r: TBig;
begin
  BDivMod(SlotBig(a), SlotBig(b), q, r);
  StoreBig(dst, q);
end;

procedure PXXPromoDiv(dst, a, b: Pointer);
begin
  if (SlotTag(b) = PROMO_TAG_INLINE) and (SlotInt(b) = 0) and (PXXZeroDivHook <> nil) then
    PXXZeroDivHook;
  { Low(Int64) div -1 is the one inline pair the HARDWARE refuses: the true
    quotient is 2^63, which does not fit the register, and x86 raises SIGFPE
    rather than wrapping. Sent to the bignum path, which represents it exactly.
    Found by a full operand sweep against a Python oracle — it is the single
    input pair in 4770 that a hand-written test would never think to try. }
  if (SlotTag(a) = PROMO_TAG_INLINE) and (SlotTag(b) = PROMO_TAG_INLINE) and
     not ((SlotInt(a) = Low(Int64)) and (SlotInt(b) = -1)) then
  begin
    PXXPromoFromInt(dst, SlotInt(a) div SlotInt(b));
    Exit;
  end;
  DivSlow(dst, a, b);
end;

procedure PXXPromoMod(dst, a, b: Pointer);
var q, r: TBig;
begin
  if (SlotTag(b) = PROMO_TAG_INLINE) and (SlotInt(b) = 0) and (PXXZeroDivHook <> nil) then
    PXXZeroDivHook;
  { same trap as PXXPromoDiv — `mod` is the same hardware instruction, so
    Low(Int64) mod -1 raises SIGFPE even though the answer (0) fits fine }
  if (SlotTag(a) = PROMO_TAG_INLINE) and (SlotTag(b) = PROMO_TAG_INLINE) and
     not ((SlotInt(a) = Low(Int64)) and (SlotInt(b) = -1)) then
  begin
    PXXPromoFromInt(dst, SlotInt(a) mod SlotInt(b));
    Exit;
  end;
  BDivMod(SlotBig(a), SlotBig(b), q, r);
  StoreBig(dst, r);
end;

function CmpSlow(a, b: Pointer): Integer;
begin
  CmpSlow := BCmp(SlotBig(a), SlotBig(b));
end;

function PXXPromoCmp(a, b: Pointer): Integer;
var x, y: Int64;
begin
  if (PPromoWord(a)^ = PROMO_TAG_INLINE) and (PPromoWord(b)^ = PROMO_TAG_INLINE) then
  begin
    x := Int64(PPromoWord(NativeInt(a) + SizeOf(NativeInt))^); y := Int64(PPromoWord(NativeInt(b) + SizeOf(NativeInt))^);
    if x < y then PXXPromoCmp := -1
    else if x > y then PXXPromoCmp := 1
    else PXXPromoCmp := 0;
    Exit;
  end;
  PXXPromoCmp := CmpSlow(a, b);
end;

{ A shift count as an Int64. Always small in practice; an inline slot is the
  common case, a heap slot is read from its low limbs. }
function PromoShiftCount(b: Pointer): Int64;
var bg: TBig; r: Int64; i: Integer;
begin
  if SlotTag(b) = PROMO_TAG_INLINE then begin PromoShiftCount := SlotInt(b); Exit; end;
  bg := SlotBig(b);
  r := 0;
  for i := Length(bg.limbs) - 1 downto 0 do r := r * BIG_BASE + bg.limbs[i];
  if bg.neg then r := -r;
  PromoShiftCount := r;
end;

{ -1, 0 or 1 }
function PXXPromoSign(a: Pointer): Integer;
var v: Int64;
begin
  if SlotTag(a) = PROMO_TAG_INLINE then
  begin
    v := SlotInt(a);
    if v < 0 then PXXPromoSign := -1 else if v > 0 then PXXPromoSign := 1 else PXXPromoSign := 0;
  end
  else if SlotBig(a).neg then PXXPromoSign := -1
  else PXXPromoSign := 1;
end;

{ A shift count Python refuses: a negative one and, to the left, one that no
  memory holds the result of. The hook is NilPy's and raises. }
procedure PromoShiftRefuse(b: Pointer; left: Boolean);
begin
  if PXXNoneArithHook = nil then Exit;
  if PXXPromoSign(b) < 0 then PXXNoneArithHook(nil, nil, 109);
  if not left then Exit;
  if SlotTag(b) <> PROMO_TAG_INLINE then PXXNoneArithHook(nil, nil, 209)
  else if SlotInt(b) > 34359738368 then PXXNoneArithHook(nil, nil, 309);
end;

{ ---- bitwise: Python two's-complement semantics ---- }
procedure PXXPromoAnd(dst, a, b: Pointer);
var sp: PPromoStr; u: QWord;
begin
  if (SlotTag(a) = PROMO_TAG_INLINE) and (SlotTag(b) = PROMO_TAG_INLINE) then
  begin
    PXXPromoFromInt(dst, SlotInt(a) and SlotInt(b));   { Int64 AND is two's complement }
    Exit;
  end;
  { fast mask path: v & 0xFFFFFFFFFFFFFFFF }
  if SlotMask64Packed = '' then
    SlotMask64Packed := SlotPackU64(QWord(18446744073709551615));
  if SlotTag(b) = PROMO_TAG_HEAP then
  begin
    sp := PPromoStr(SlotPayloadAddr(b));
    if sp^ = SlotMask64Packed then
    begin
      if SlotTag(a) = PROMO_TAG_INLINE then
      begin
        SlotStoreUnsigned64(dst, SlotInt(a));
        Exit;
      end;
      sp := PPromoStr(SlotPayloadAddr(a));
      if SlotPackedToU64(sp^, u) then
      begin
        { already in the u64 range: identity (copy handles dst=a aliasing) }
        PXXPromoCopy(dst, a);
        Exit;
      end;
    end;
  end;
  StoreBig(dst, BBitwise(SlotBig(a), SlotBig(b), 0));
end;

procedure PXXPromoOr(dst, a, b: Pointer);
begin
  if (SlotTag(a) = PROMO_TAG_INLINE) and (SlotTag(b) = PROMO_TAG_INLINE) then
    PXXPromoFromInt(dst, SlotInt(a) or SlotInt(b))
  else
    StoreBig(dst, BBitwise(SlotBig(a), SlotBig(b), 1));
end;

procedure PXXPromoXor(dst, a, b: Pointer);
begin
  if (SlotTag(a) = PROMO_TAG_INLINE) and (SlotTag(b) = PROMO_TAG_INLINE) then
    PXXPromoFromInt(dst, SlotInt(a) xor SlotInt(b))
  else
    StoreBig(dst, BBitwise(SlotBig(a), SlotBig(b), 2));
end;

procedure PXXPromoShl(dst, a, b: Pointer);
var av, k, lim: Int64;
begin
  { EVERY OTHER OPERATOR IN THIS FILE HAS AN INLINE ARM AND THE TWO SHIFTS DID
    NOT -- compare PXXPromoXor/And/Or directly above. The old comment said
    a<<k "always risks Int64 overflow so it goes through the bignum path
    unconditionally": true about the RISK and false as a reason, because the
    risk is CHECKABLE and the check is three comparisons. What it cost is not
    the bignum arithmetic, it is SlotBig -- on an inline slot that calls
    BFromInt, which allocates a limb array for a value that was already a
    machine word, and StoreBig allocates again on the way out.

    Measured as the audio RNG in lekkerzeilen (audio.py:81), a 32-bit xorshift
    whose values never leave a machine word and which paid a bignum allocation
    on all three of its shifts, once per audio sample at 22050 Hz.
    bug-a-python-shift-is-o-k-bignum-multiplies-one-per-bit-shifted }
  if (SlotTag(a) = PROMO_TAG_INLINE) and (SlotTag(b) = PROMO_TAG_INLINE) then
  begin
    av := SlotInt(a);
    k := SlotInt(b);
    { 62 rather than 63 leaves the sign bit alone: lim = 2^(62-k), so the
      result is strictly inside Int64 with a bit to spare. k = 62 collapses
      lim to 1 and admits only av = 0, which is correct rather than a special
      case. A NEGATIVE k falls through to PromoShiftRefuse. }
    if (k >= 0) and (k <= 62) then
    begin
      lim := Int64(1) shl (62 - k);
      if (av < lim) and (av > -lim) then
      begin
        PXXPromoFromInt(dst, av shl k);
        Exit;
      end;
    end;
  end;
  if PXXPromoSign(a) = 0 then
  begin
    PromoShiftRefuse(b, False);
    PXXPromoFromInt(dst, 0);
    Exit;
  end;
  PromoShiftRefuse(b, True);
  StoreBig(dst, BShl(SlotBig(a), PromoShiftCount(b)));
end;

procedure PXXPromoShr(dst, a, b: Pointer);
var av, k: Int64;
begin
  { A right shift of a NON-NEGATIVE machine word cannot overflow and cannot
    need the floor correction BShr carries, so this arm is unconditional in k.

    NEGATIVE av FALLS THROUGH DELIBERATELY AND THAT IS THE WHOLE CARE HERE:
    Pascal `shr` is LOGICAL, so -8 shr 1 is 9223372036854775804, not Python's
    -4. Admitting negatives to save an allocation would trade a slow answer
    for a silently wrong one, on the arm a test is least likely to cover. }
  if (SlotTag(a) = PROMO_TAG_INLINE) and (SlotTag(b) = PROMO_TAG_INLINE) then
  begin
    av := SlotInt(a);
    k := SlotInt(b);
    if (av >= 0) and (k >= 0) then
    begin
      { k >= 63 would be a shift count Pascal leaves undefined (it reduces mod
        the width); av is non-negative so every such shift is 0. }
      if k >= 63 then PXXPromoFromInt(dst, 0)
      else PXXPromoFromInt(dst, av shr k);
      Exit;
    end;
  end;
  PromoShiftRefuse(b, False);
  { no number has that many bits }
  if SlotTag(b) <> PROMO_TAG_INLINE then
  begin
    if SlotTag(a) = PROMO_TAG_INLINE then av := SlotInt(a)
    else if SlotBig(a).neg then av := -1
    else av := 0;
    if av < 0 then PXXPromoFromInt(dst, -1) else PXXPromoFromInt(dst, 0);
    Exit;
  end;
  StoreBig(dst, BShr(SlotBig(a), PromoShiftCount(b)));
end;

{ A promotable int in base 2, 8 or 16, spelled as Python spells it — including
  the `0b`/`0o`/`0x` prefix and a LEADING MINUS for a negative value.

  Python's hex(-255) is '-0xff', NOT a two's-complement form, so the sign is
  carried separately and only the magnitude is converted. Zero is '0x0', which
  is what pylib's Int64 hex already produces — the two spellings must agree,
  since which one a program reaches depends only on whether its value happens to
  have grown past a machine word.

  The frontend is the only caller and passes a literal base
  (feature-nilpy-hex-bin-oct-over-a-big-int). promocore is exception-free by
  design, so an out-of-range base cannot raise; it returns a marker that cannot
  be mistaken for a number rather than a plausible-looking wrong rendering. }
function PXXPromoToBase(a: Pointer; base: Integer): AnsiString;
var big: TBig; bpd: Integer; pfx, digits: AnsiString;
begin
  bpd := 0;
  pfx := '';
  if base = 2 then begin bpd := 1; pfx := '0b'; end
  else if base = 8 then begin bpd := 3; pfx := '0o'; end
  else if base = 16 then begin bpd := 4; pfx := '0x'; end;
  if bpd = 0 then
  begin
    PXXPromoToBase := '<promocore: unsupported base>';
    Exit;
  end;
  if SlotTag(a) = PROMO_TAG_INLINE then big := BFromInt(SlotInt(a))
  else big := SlotBig(a);
  digits := BMagToBase(big, bpd);
  if big.neg then PXXPromoToBase := '-' + pfx + digits
  else PXXPromoToBase := pfx + digits;
end;

function PXXPromoToStr(a: Pointer): AnsiString;
var s: AnsiString;
begin
  if SlotTag(a) = PROMO_TAG_INLINE then
  begin
    Str(SlotInt(a), s);
    PXXPromoToStr := s;
    Exit;
  end;
  PXXPromoToStr := BToStr(SlotBig(a));
end;

{ ---- Variant interop ---------------------------------------------------

  A promotable int inside a Variant is stored in whichever tier keeps the
  variant machinery unchanged:

    INLINE value -> an ordinary VT_INT64 variant. The common case therefore
                    needs NO new handling anywhere downstream.
    HEAP value   -> VT_PROMO_INT64, payload = a managed AnsiString holding the
                    exact decimal.

  Making the heap payload a managed string (rather than, say, a raw block) is
  what keeps VarClear/VarCopy a RANGE TEST over the reserved tag block instead
  of a growing switch in six hand-written emitters. }

{ Release whatever the destination variant currently holds, leaving the payload
  word ZERO. Writing a managed string straight over the old payload would treat
  whatever was there — an integer, say — as an AnsiString ref and release
  garbage, which is exactly how the first version segfaulted.

  KNOWN GAP, deliberately left: an OBJECT payload (a tag in defs.inc's
  VT_OBJ_FIRST..VT_OBJ_LAST range) is dropped here without a release, unlike
  every other variant-clear path in the tree. It looks wrong by inspection and
  is not a confirmed bug: a fix was written during
  bug-nilpy-bound-fn-closure-objects-are-never-freed, measured, found to change
  nothing on that repro because this routine is not on that path, and REVERTED
  rather than shipped — an unmeasured change to a shared runtime clear path is
  how that ticket accumulated two "fixed, verified" commits that fixed nothing.

  What it needs before anything changes here: a repro that actually REACHES
  this routine with a promo-tagged slot that has held an object. Note promocore
  is a leaf unit and cannot see builtinheap, so a release would have to arrive
  as a hook, the way PXXObjFinalizeHook already does — i.e. the fix is not one
  line even once it is justified.

  A BOXED INTERFACE (VT_INTF_TAG, 14) joins that gap on exactly the same terms,
  2026-09-09: dropped here without a _Release, for want of a hook this leaf unit
  could call, and with no repro that reaches this routine holding one. Recording
  it so the omission reads as the known gap it is rather than as the arm someone
  forgot when the tag was added.
  refactor-a-variant-object-tag-list-lives-in-four-places
  bug-p-a-variant-cannot-hold-an-interface }
procedure ClearVariantSlot(dstVar: Pointer);
var tagW, payW: PVarWord;
    sp: PPromoStr;
begin
  tagW := PVarWord(dstVar);
  if (tagW^ = VT_STRING_TAG) or (tagW^ = VT_PROMO_INT64_TAG) then
  begin
    sp := PPromoStr(VarPayloadAddr(dstVar));
    sp^ := '';                       { managed release }
  end;
  payW := PVarWord(VarPayloadAddr(dstVar));
  payW^ := 0;
  tagW^ := VT_EMPTY_TAG;
end;

procedure PXXPromoToVariant(dstVar, src: Pointer);
var tagW, payW: PVarWord;
    sp: PPromoStr;
    txt: AnsiString;
    inlineVal: Int64;
    wasInline: Boolean;
begin
  { render/read BEFORE clearing: src and dstVar may be the same slot }
  wasInline := SlotTag(src) = PROMO_TAG_INLINE;
  inlineVal := 0;
  txt := '';
  if wasInline then inlineVal := SlotInt(src) else txt := BToStr(SlotBig(src));
  ClearVariantSlot(dstVar);
  tagW := PVarWord(dstVar);
  if wasInline then
  begin
    payW := PVarWord(VarPayloadAddr(dstVar));
    tagW^ := VT_INT64_TAG;
    payW^ := inlineVal;
    Exit;
  end;
  tagW^ := VT_PROMO_INT64_TAG;
  sp := PPromoStr(VarPayloadAddr(dstVar));
  sp^ := txt;
end;

procedure PXXPromoFromVariant(dst, srcVar: Pointer);
var tag: Int64;
    sp: PPromoStr;
    w: PVarWord;
begin
  tag := VarTag(srcVar);
  if tag = VT_PROMO_INT64_TAG then
  begin
    sp := PPromoStr(VarPayloadAddr(srcVar));
    PXXPromoFromStr(dst, sp^);
    Exit;
  end;
  if (tag = VT_INT_TAG) or (tag = VT_INT64_TAG) or (tag = VT_BOOL_TAG) then
  begin
    w := PVarWord(VarPayloadAddr(srcVar));
    PXXPromoFromInt(dst, w^);
    Exit;
  end;
  if tag = VT_STRING_TAG then
  begin
    sp := PPromoStr(VarPayloadAddr(srcVar));
    PXXPromoFromStr(dst, sp^);
    Exit;
  end;
  if tag = VT_EMPTY_TAG then
  begin
    PXXPromoFromInt(dst, 0);
    Exit;
  end;
  RunError(219);   { EVariantError: not convertible to an integer }
end;

{ ---- Variant ARITHMETIC ------------------------------------------------

  A variant holding a HEAP promo has an AnsiString payload; the ordinary variant
  binop treats a payload as an integer, so `v + w` returned the string POINTER
  arithmetic — a silent wrong answer, which is the one failure mode this type
  exists to remove.

  These are "try" helpers: they return 0 when neither operand is promo-tagged,
  and the compiler then falls through to the existing variant binop. That keeps
  ordinary variant semantics exactly where they already live (hand-written
  per-backend codegen) instead of reimplementing them here and risking drift.

  `op` is a small normalised code, not a token ordinal — TTokenKind is a
  compiler type and is not visible from a builtin unit. }

function VarTag(v: Pointer): Int64;
var w: PVarWord;
begin
  w := PVarWord(v);
  VarTag := w^;
end;

function VarPayloadAddr(v: Pointer): Pointer;
begin
  VarPayloadAddr := Pointer(NativeInt(v) + 8);
end;

function EitherPromoTagged(a, b: Pointer): Boolean;
begin
  EitherPromoTagged := (VarTag(a) = VT_PROMO_INT64_TAG) or
                       (VarTag(b) = VT_PROMO_INT64_TAG);
end;

{ ---- fast path for the unsigned-mask idiom -----------------------------
  `v & 0xFFFFFFFFFFFFFFFF` runs on EVERY DO/LOOP boundary check (uforth's
  _loop_crossed) and every stack push; the general path unpacks the mask
  bignum, allocates three promo slots and repacks — profiled as the dominant
  interpreter cost. Here: recognise the full-mask payload by CONTENT (packed
  form built lazily), then write the result variant directly — a non-negative
  int64 stays inline, a negative one becomes 2^64+v packed straight from
  unsigned arithmetic. No TBig, no slot machinery. }
{ A VARIANT heap-promo payload is the exact DECIMAL text (see
  PXXPromoToVariant). Unsigned 64-bit decimal, built without TBig. }
function DecU64(u: QWord): AnsiString;
var rev, s: AnsiString; i: Integer;
begin
  if u = 0 then begin DecU64 := '0'; Exit; end;
  rev := '';
  while u > 0 do
  begin
    rev := rev + Chr(48 + Integer(u mod 10));
    u := u div 10;
  end;
  s := '';
  for i := Length(rev) downto 1 do s := s + rev[i];
  DecU64 := s;
end;

function IsMaskPayload(v: Pointer): Boolean;
var sp: PPromoStr;
begin
  IsMaskPayload := False;
  if VarTag(v) <> VT_PROMO_INT64_TAG then Exit;
  sp := PPromoStr(VarPayloadAddr(v));
  IsMaskPayload := sp^ = '18446744073709551615';
end;

{ dst := the unsigned 64-bit reading of inline int64 v — inline when it fits,
  a decimal heap payload when v was negative. }
procedure StoreUnsigned64(dst: Pointer; v: Int64);
var tagW: PVarWord; sp: PPromoStr;
begin
  ClearVariantSlot(dst);
  tagW := PVarWord(dst);
  if v >= 0 then
  begin
    tagW^ := VT_INT64_TAG;
    PVarWord(VarPayloadAddr(dst))^ := v;
  end
  else
  begin
    tagW^ := VT_PROMO_INT64_TAG;
    sp := PPromoStr(VarPayloadAddr(dst));
    sp^ := DecU64(QWord(v));
  end;
end;

{ payload is a canonical POSITIVE decimal (heap promo of a value > Int64) }
function VarPromoIsPosDec(v: Pointer): Boolean;
var sp: PPromoStr;
begin
  VarPromoIsPosDec := False;
  if VarTag(v) <> VT_PROMO_INT64_TAG then Exit;
  sp := PPromoStr(VarPayloadAddr(v));
  VarPromoIsPosDec := (Length(sp^) > 0) and (sp^[1] in ['0'..'9']);
end;

{ compare two canonical positive decimals: length, then lexicographic }
function DecCmpPos(const x, y: AnsiString): Integer;
var i: Integer; p, q: NativeInt;
begin
  if Length(x) <> Length(y) then
  begin
    if Length(x) < Length(y) then DecCmpPos := -1 else DecCmpPos := 1;
    Exit;
  end;
  p := NativeInt(Pointer(x));
  q := NativeInt(Pointer(y));
  i := Length(x);
  if p = q then i := 0;
  while (i >= 8) and (PVarWord(p)^ = PVarWord(q)^) do
  begin
    p := p + 8;
    q := q + 8;
    i := i - 8;
  end;
  while i > 0 do
  begin
    if PByte(p)^ <> PByte(q)^ then
    begin
      if PByte(p)^ < PByte(q)^ then DecCmpPos := -1 else DecCmpPos := 1;
      Exit;
    end;
    Inc(p);
    Inc(q);
    Dec(i);
  end;
  DecCmpPos := 0;
end;

function VarIsInlineInt(v: Pointer): Boolean;
begin
  VarIsInlineInt := (VarTag(v) = VT_INT_TAG) or (VarTag(v) = VT_INT64_TAG) or
                    (VarTag(v) = VT_BOOL_TAG);
end;

{ decimal digits -> Int64, wrapping mod 2^64 (the two's-complement reading) }
function DecToI64Wrap(const s: AnsiString): Int64;
var r: Int64; i: Integer;
begin
  r := 0;
  for i := 1 to Length(s) do
    if s[i] in ['0'..'9'] then
      r := r * 10 + (Ord(s[i]) - 48);
  DecToI64Wrap := r;
end;

{ ---- a bignum MIXED WITH A FLOAT ------------------------------------------
  CPython's two rules, and they differ on purpose:
  - ARITHMETIC converts the int to float (`2**64 + 0.5` is a float, with the
    int's precision lost past 2^53 as CPython loses it);
  - COMPARISON is EXACT: `2**53 + 1 == 2.0**53` is False, although the int
    converted to float would compare equal.
  Both used to reach PXXPromoFromVariant, which has no float arm and halted
  with Runtime error 219: `0.0 == 2**64` died on every target (frankh-95's
  value matrix). }
const VT_DOUBLE_TAG = 3;

function VarIsDbl(v: Pointer): Boolean;
begin
  VarIsDbl := VarTag(v) = VT_DOUBLE_TAG;
end;

function VarDblOf(v: Pointer): Double;
begin
  VarDblOf := PVarDbl(VarPayloadAddr(v))^;
end;

{ a promo or inline-int variant as a double }
function VarIntAsDbl(v: Pointer): Double;
var p: array[0..1] of NativeInt;
begin
  PXXPromoInit(@p);
  PXXPromoFromVariant(@p, v);
  VarIntAsDbl := PXXPromoToDouble(@p);
  PXXPromoClear(@p);
end;

{ the integer part of a finite double, exactly. A double >= 2^62 is an even
  integer, so halving it is exact, and the halvings come back as doublings of
  the promo. dst is an initialised slot. The locals are prefixed on purpose,
  see PromoCmpDbl. }
procedure PXXPromoFromDouble(dst: Pointer; d: Double);
var fdQ: Double; fdK, fdI: Integer;
    fdTmp, fdZero: array[0..1] of NativeInt;
begin
  if d < 0 then fdQ := -d else fdQ := d;
  fdK := 0;
  while fdQ >= 4611686018427387904.0 do begin fdQ := fdQ / 2; Inc(fdK); end;
  PXXPromoFromInt(dst, Trunc(fdQ));
  PXXPromoInit(@fdTmp);
  for fdI := 1 to fdK do begin PXXPromoMulInt(@fdTmp, dst, 2); PXXPromoCopy(dst, @fdTmp); end;
  if d < 0 then
  begin
    PXXPromoInit(@fdZero); PXXPromoFromInt(@fdZero, 0);
    PXXPromoSub(@fdTmp, @fdZero, dst); PXXPromoCopy(dst, @fdTmp);
    PXXPromoClear(@fdZero);
  end;
  PXXPromoClear(@fdTmp);
end;

{ compare the integer in promo slot p with the double d EXACTLY: -1, 0, 1, or
  2 when d is NaN (every ordering is False then). }
{ THE LOCALS ARE PREFIXED ON PURPOSE. This routine first shipped (cafc739cbf)
  with a promo slot named `pi`, and that local changed UNRELATED NilPy programs:
  `max(1.5, 2)` printed 2.0 for 2, `min(-0.0, 0.0)` printed 0.0, and `e =
  getattr(r, "key_at", None); e(1, 1)` stopped compiling ("no overload of e
  ... candidates: e()"). Renaming only that local fixed all three, measured one
  name at a time. A routine-local name in a builtin unit should not be visible
  to a user program at all; until that compiler defect is fixed, keep builtin
  locals away from Python builtin and math names (pi, e, ...). }
function PromoCmpDbl(p: Pointer; d: Double): Integer;
var cdInt: array[0..1] of NativeInt;
    cdC: Integer;
begin
  if d <> d then begin PromoCmpDbl := 2; Exit; end;
  if (d - d) <> 0 then
  begin
    if d > 0 then PromoCmpDbl := -1 else PromoCmpDbl := 1;
    Exit;
  end;
  PXXPromoInit(@cdInt);
  PXXPromoFromDouble(@cdInt, d);
  cdC := PXXPromoCmp(p, @cdInt);
  if (cdC = 0) and (Abs(d) < 4611686018427387904.0) and (Trunc(d) <> d) then
  begin
    { equal integer parts: the fraction decides }
    if d < 0 then cdC := 1 else cdC := -1;
  end;
  PXXPromoClear(@cdInt);
  PromoCmpDbl := cdC;
end;

{ Something a big int does not combine with or compare to: an object, a class,
  a function. PXXPromoFromVariant ends the program on those. }
function VarIsNoNumber(v: Pointer): Boolean;
var t: Int64;
begin
  t := VarTag(v);
  VarIsNoNumber := (t >= 7) and (t <> VT_PROMO_INT64_TAG);
end;

{ the integer in an int-tagged or big-int-tagged variant }
function VarBig(v: Pointer): TBig;
begin
  if VarTag(v) = VT_PROMO_INT64_TAG then
    VarBig := BFromStr(PPromoStr(VarPayloadAddr(v))^)
  else
    VarBig := BFromInt(PVarWord(VarPayloadAddr(v))^);
end;

procedure VarStoreBig(dst: Pointer; const r: TBig);
var v: Int64; txt: AnsiString;
begin
  if BToI64(r, v) then
  begin
    ClearVariantSlot(dst);
    PVarWord(dst)^ := VT_INT64_TAG;
    PVarWord(VarPayloadAddr(dst))^ := v;
    Exit;
  end;
  txt := BToStr(r);
  ClearVariantSlot(dst);
  PVarWord(dst)^ := VT_PROMO_INT64_TAG;
  PPromoStr(VarPayloadAddr(dst))^ := txt;
end;

{ ---- numbers of up to 90 digits, on the stack }
const
  SMALL_LIMBS = 10;
type
  TSmallBig = record
    n: Integer;                                 { limbs; 0 = zero }
    neg: Boolean;
    d: array[0..2 * SMALL_LIMBS + 1] of Int64;
  end;
  PSmallBig = ^TSmallBig;

{ x := the integer in v, unless it is too long }
function SmallFrom(v: Pointer; x: PSmallBig): Boolean;
var t, q: Int64; p, base: NativeInt; len, k: Integer;
begin
  SmallFrom := True;
  x^.n := 0;
  if VarTag(v) = VT_PROMO_INT64_TAG then
  begin
    p := NativeInt(PVarWord(VarPayloadAddr(v))^);
    len := Length(PPromoStr(VarPayloadAddr(v))^);
    base := p;
    x^.neg := PByte(p)^ = 45;
    if x^.neg then begin Inc(base); Dec(len); end;
    if len > 9 * SMALL_LIMBS then begin SmallFrom := False; Exit; end;
    while len > 0 do
    begin
      k := 9;
      if len < 9 then k := len;
      len := len - k;
      x^.d[x^.n] := GetDigits(base + len, k);
      x^.n := x^.n + 1;
    end;
    Exit;
  end;
  { from the negative side, which has Low(Int64) }
  t := PVarWord(VarPayloadAddr(v))^;
  x^.neg := t < 0;
  if t > 0 then t := -t;
  while t <> 0 do
  begin
    q := t div BIG_BASE;
    x^.d[x^.n] := q * BIG_BASE - t;
    x^.n := x^.n + 1;
    t := q;
  end;
end;

procedure SmallTrim(x: PSmallBig);
var n: Integer;
begin
  n := x^.n;
  while (n > 0) and (x^.d[n - 1] = 0) do Dec(n);
  x^.n := n;
  if n = 0 then x^.neg := False;
end;

{ the text of a number that no machine word holds }
function SmallText(x: PSmallBig): AnsiString;
var s: AnsiString; t: Int64; lead, i: Integer; p: NativeInt;
begin
  t := x^.d[x^.n - 1];
  lead := 0;
  while t > 0 do begin Inc(lead); t := t div 10; end;
  if x^.neg then Inc(lead);
  SetLength(s, lead + 9 * (x^.n - 1));
  p := NativeInt(Pointer(s));
  t := x^.d[x^.n - 1];
  for i := lead - 1 downto 0 do
    if t > 0 then
    begin
      PByte(p + i)^ := Byte(48 + t mod 10);
      t := t div 10;
    end
    else
      PByte(p + i)^ := 45;
  p := p + lead;
  for i := x^.n - 2 downto 0 do
  begin
    PutLimb(p, x^.d[i]);
    p := p + 9;
  end;
  SmallText := s;
end;

procedure SmallStoreText(dst: Pointer; x: PSmallBig);
var txt: AnsiString;
begin
  txt := SmallText(x);
  ClearVariantSlot(dst);
  PVarWord(dst)^ := VT_PROMO_INT64_TAG;
  PPromoStr(VarPayloadAddr(dst))^ := txt;
end;

procedure SmallStore(dst: Pointer; x: PSmallBig);
var acc: Int64; fits: Boolean;
begin
  SmallTrim(x);
  { below zero, as BToI64 }
  fits := x^.n <= 3;
  acc := 0;
  if x^.n = 3 then
    fits := (x^.d[2] < 9) or ((x^.d[2] = 9) and
            ((x^.d[1] < 223372036) or ((x^.d[1] = 223372036) and
             (x^.d[0] <= 854775807 + Ord(x^.neg)))));
  if not fits then
  begin
    SmallStoreText(dst, x);
    Exit;
  end;
  if x^.n > 2 then acc := -x^.d[2];
  if x^.n > 1 then acc := acc * BIG_BASE - x^.d[1];
  if x^.n > 0 then acc := acc * BIG_BASE - x^.d[0];
  if not x^.neg then acc := -acc;
  ClearVariantSlot(dst);
  PVarWord(dst)^ := VT_INT64_TAG;
  PVarWord(VarPayloadAddr(dst))^ := acc;
end;

{ |x| against |y| }
function SmallCmpMag(x, y: PSmallBig): Integer;
var i: Integer;
begin
  SmallCmpMag := 0;
  if x^.n <> y^.n then
  begin
    if x^.n < y^.n then SmallCmpMag := -1 else SmallCmpMag := 1;
    Exit;
  end;
  for i := x^.n - 1 downto 0 do
    if x^.d[i] <> y^.d[i] then
    begin
      if x^.d[i] < y^.d[i] then SmallCmpMag := -1 else SmallCmpMag := 1;
      Exit;
    end;
end;

{ r := x + y, y with the sign yneg; r may be x or y }
procedure SmallAdd(r, x, y: PSmallBig; yneg: Boolean);
var i, n: Integer; carry, v: Int64; t: PSmallBig; neg: Boolean;
begin
  neg := x^.neg;
  if x^.neg = yneg then
  begin
    n := x^.n;
    if y^.n > n then n := y^.n;
    carry := 0;
    for i := 0 to n - 1 do
    begin
      v := carry;
      if i < x^.n then v := v + x^.d[i];
      if i < y^.n then v := v + y^.d[i];
      carry := 0;
      if v >= BIG_BASE then begin v := v - BIG_BASE; carry := 1; end;
      r^.d[i] := v;
    end;
    r^.d[n] := carry;
    r^.n := n + 1;
  end
  else
  begin
    if SmallCmpMag(x, y) < 0 then
    begin
      t := x; x := y; y := t;
      neg := yneg;
    end;
    n := x^.n;
    carry := 0;
    for i := 0 to n - 1 do
    begin
      v := x^.d[i] - carry;
      if i < y^.n then v := v - y^.d[i];
      carry := 0;
      if v < 0 then begin v := v + BIG_BASE; carry := 1; end;
      r^.d[i] := v;
    end;
    r^.n := n;
  end;
  r^.neg := neg;
  SmallTrim(r);
end;

{ q := x div y and x := x mod y, towards zero; y <> 0 is changed }
procedure SmallDivMod(q, x, y: PSmallBig);
var i, n, na: Integer; f, v, t, carry: Int64;

  function DivBy(z: PSmallBig; by: Int64): Int64;
  var k: Integer; rem, c, w: Int64;
  begin
    rem := 0;
    for k := z^.n - 1 downto 0 do
    begin
      c := rem * BIG_BASE + z^.d[k];
      w := c div by;
      z^.d[k] := w;
      rem := c - w * by;
    end;
    DivBy := rem;
  end;

begin
  q^.n := 0;
  q^.neg := x^.neg <> y^.neg;
  if SmallCmpMag(x, y) < 0 then Exit;
  n := y^.n;
  na := x^.n;
  if n = 1 then
  begin
    for i := 0 to na - 1 do q^.d[i] := x^.d[i];
    q^.n := na;
    x^.d[0] := DivBy(q, y^.d[0]);
    x^.n := 1;
  end
  else
  begin
    f := BIG_BASE div (y^.d[n - 1] + 1);
    carry := 0;
    for i := 0 to n - 1 do
    begin
      v := y^.d[i] * f + carry;
      carry := v div BIG_BASE;
      y^.d[i] := v - carry * BIG_BASE;
    end;
    carry := 0;
    for i := 0 to na - 1 do
    begin
      v := x^.d[i] * f + carry;
      carry := v div BIG_BASE;
      x^.d[i] := v - carry * BIG_BASE;
    end;
    x^.d[na] := carry;
    BDivLimbs(@q^.d[0], @x^.d[0], @y^.d[0], na, n);
    q^.n := na - n + 1;
    x^.n := n;
    t := DivBy(x, f);
    { and the divisor back, for a floor }
    t := DivBy(y, f);
  end;
  SmallTrim(q);
  SmallTrim(x);
end;

{ VarBigOp for + - * and the divisions on numbers of up to 90 digits }
function VarSmallOp(dst, a, b: Pointer; op: Integer): Boolean;
var x, y, r: TSmallBig; one: Boolean;
begin
  VarSmallOp := False;
  if not SmallFrom(a, @x) then Exit;
  if not SmallFrom(b, @y) then Exit;
  case op of
    1: SmallAdd(@r, @x, @y, y.neg);
    2: SmallAdd(@r, @x, @y, not y.neg);
    3:
      begin
        r.n := 0;
        r.neg := x.neg <> y.neg;
        if (x.n > 0) and (y.n > 0) then
        begin
          BMulSchool(@r.d[0], @x.d[0], @y.d[0], x.n, y.n);
          r.n := x.n + y.n;
        end;
      end;
  else
    begin
      if y.n = 0 then Exit;
      SmallDivMod(@r, @x, @y);
      { Python's floor }
      one := (op >= 11) and (x.n > 0) and (x.neg <> y.neg);
      if (op = 4) or (op = 11) then
      begin
        if one then
        begin
          y.n := 1; y.d[0] := 1;
          r.neg := True;
          SmallAdd(@r, @r, @y, True);
        end;
      end
      else
      begin
        if one then SmallAdd(@r, @x, @y, y.neg)
        else r := x;
      end;
    end;
  end;
  SmallStore(dst, @r);
  VarSmallOp := True;
end;

{ an integer from -2**63 up to 2**64: its low 64 bits in lo, and what stands
  above them in hi, 0 or -1. A bitboard, a mask, a hash. }
function VarWide(v: Pointer; var lo, hi: Int64): Boolean;
var p: NativeInt; n: Integer; top: Int64;
begin
  VarWide := False;
  if VarTag(v) <> VT_PROMO_INT64_TAG then
  begin
    lo := PVarWord(VarPayloadAddr(v))^;
    hi := 0;
    if lo < 0 then hi := -1;
    VarWide := True;
    Exit;
  end;
  n := Length(PPromoStr(VarPayloadAddr(v))^);
  if (n < 10) or (n > 20) then Exit;
  p := NativeInt(Pointer(PPromoStr(VarPayloadAddr(v))^));
  if PByte(p)^ = 45 then Exit;
  hi := 0;
  if n < 19 then
  begin
    lo := GetDigits(p, n - 9) * BIG_BASE + GetDigits(p + n - 9, 9);
    VarWide := True;
    Exit;
  end;
  { the two halves, which wrap together; 2**64 is 18 446744073 709551616 }
  top := GetDigits(p, n - 18);
  if top > 18 then Exit;
  lo := GetDigits(p + n - 18, 9);
  if (top = 18) and (lo > 446744073) then Exit;
  if (top = 18) and (lo = 446744073) and (GetDigits(p + n - 9, 9) > 709551615) then Exit;
  lo := (top * BIG_BASE + lo) * BIG_BASE + GetDigits(p + n - 9, 9);
  VarWide := True;
end;

{ the number that VarWide took apart; False for one below -2**63 }
function VarStoreWide(dst: Pointer; lo, hi: Int64): Boolean;
var r: TSmallBig; u, q: QWord; i: Integer;
begin
  VarStoreWide := False;
  if (hi < 0) and (lo >= 0) then Exit;
  VarStoreWide := True;
  if (hi < 0) or (lo >= 0) then
  begin
    ClearVariantSlot(dst);
    PVarWord(dst)^ := VT_INT64_TAG;
    PVarWord(VarPayloadAddr(dst))^ := lo;
    Exit;
  end;
  u := QWord(lo);
  for i := 0 to 2 do
  begin
    q := u div QWord(BIG_BASE);
    r.d[i] := Int64(u - q * QWord(BIG_BASE));
    u := q;
  end;
  r.n := 3;
  r.neg := False;
  SmallStoreText(dst, @r);
end;

{ & | ^ << >> where both numbers and the result are that small; the shift count
  is not negative }
function VarWideOp(dst, a, b: Pointer; op: Integer): Boolean;
var x, y, xh, yh: Int64;
begin
  VarWideOp := False;
  if not VarWide(a, x, xh) then Exit;
  if not VarWide(b, y, yh) then Exit;
  case op of
    6: VarWideOp := VarStoreWide(dst, x and y, xh and yh);
    7: VarWideOp := VarStoreWide(dst, x or y, xh or yh);
    8: VarWideOp := VarStoreWide(dst, x xor y, xh xor yh);
    9:
      begin
        if (xh < 0) or (y < 0) or (yh < 0) or (y > 63) then Exit;
        if y > 0 then
          if (x shr (64 - y)) <> 0 then Exit;
        VarWideOp := VarStoreWide(dst, x shl y, 0);
      end;
    10:
      begin
        if (y < 0) or (yh < 0) then Exit;
        if y > 63 then x := xh
        else if y > 0 then
        begin
          x := x shr y;
          if xh < 0 then x := x or (Int64(-1) shl (64 - y));
        end;
        VarWideOp := VarStoreWide(dst, x, xh);
      end;
  end;
end;

{ dst := a op b on the numbers themselves, for two integers of which one is
  big; False for an operator that is not here }
function VarBigOp(dst, a, b: Pointer; op: Integer): Boolean;
var x, y, q, r: TBig;
begin
  VarBigOp := False;
  if (op < 1) or (op > 12) then Exit;
  if (op = 9) or (op = 10) then
  begin
    if VarTag(b) = VT_PROMO_INT64_TAG then Exit;
    if op = 9 then VarStoreBig(dst, BShl(VarBig(a), PVarWord(VarPayloadAddr(b))^))
    else VarStoreBig(dst, BShr(VarBig(a), PVarWord(VarPayloadAddr(b))^));
    VarBigOp := True;
    Exit;
  end;
  x := VarBig(a);
  if (op >= 6) and (op <= 8) and VarIsInlineInt(b) then
  begin
    VarStoreBig(dst, BBitwise64(x, PVarWord(VarPayloadAddr(b))^, op - 6));
    VarBigOp := True;
    Exit;
  end;
  y := VarBig(b);
  if (op >= 6) and (op <= 8) and VarIsInlineInt(a) then
  begin
    VarStoreBig(dst, BBitwise64(y, PVarWord(VarPayloadAddr(a))^, op - 6));
    VarBigOp := True;
    Exit;
  end;
  case op of
    1: r := BAddSigned(x, y);
    2: r := BSubSigned(x, y);
    3: r := BMul(x, y);
    6, 7, 8: r := BBitwise(x, y, op - 6);
  else
    begin
      BDivMod(x, y, q, r);
      if (op >= 11) and not BIsZero(r) and (x.neg <> y.neg) then
        { Python's floor }
        if op = 11 then q := BSubSigned(q, BFromInt(1))
        else r := BAddSigned(r, y);
      if (op = 4) or (op = 11) then r := q;
    end;
  end;
  VarStoreBig(dst, r);
  VarBigOp := True;
end;

{ ca * |x| + cb * |y|, which is known not to be negative }
function BLinear(const x, y: TBig; ca, cb: Int64): TBig;
var r: TBig; i, n: Integer; carry, v, q: Int64;
begin
  n := Length(x.limbs);
  if Length(y.limbs) > n then n := Length(y.limbs);
  SetLength(r.limbs, n);
  r.neg := False;
  carry := 0;
  for i := 0 to n - 1 do
  begin
    v := carry;
    if i < Length(x.limbs) then v := v + ca * x.limbs[i];
    if i < Length(y.limbs) then v := v + cb * y.limbs[i];
    q := v div BIG_BASE;
    v := v - q * BIG_BASE;
    if v < 0 then begin v := v + BIG_BASE; q := q - 1; end;
    r.limbs[i] := v;
    carry := q;
  end;
  BNorm(r);
  BLinear := r;
end;

{ The greatest common divisor, by Lehmer's method: the quotients of Euclid's
  algorithm are found on the two top limbs for as long as those settle them,
  and the numbers themselves take all those steps in one pass. }
function BGcd(const a, b: TBig): TBig;
var x, y, q, t: TBig;
    n: Integer;
    xt, yt, ca, cb, cc, cd, qt, w, w2: Int64;
begin
  x := a; x.neg := False;
  y := b; y.neg := False;
  if BCmpMag(x, y) < 0 then begin t := x; x := y; y := t; end;
  while Length(y.limbs) > 2 do
  begin
    n := Length(x.limbs);
    ca := 1; cb := 0; cc := 0; cd := 1;
    if Length(y.limbs) = n then
    begin
      xt := x.limbs[n - 1] * BIG_BASE + x.limbs[n - 2];
      yt := y.limbs[n - 1] * BIG_BASE + y.limbs[n - 2];
    end
    else if Length(y.limbs) = n - 1 then
    begin
      xt := x.limbs[n - 1] * BIG_BASE + x.limbs[n - 2];
      yt := y.limbs[n - 2];
    end
    else
    begin
      xt := 0;
      yt := 0;
    end;
    while (yt + cc > 0) and (yt + cd > 0) do
    begin
      qt := (xt + ca) div (yt + cc);
      if qt <> (xt + cb) div (yt + cd) then Break;
      if qt >= BIG_BASE then Break;
      w := ca - qt * cc;
      w2 := cb - qt * cd;
      if (w >= BIG_BASE) or (w <= -BIG_BASE) or (w2 >= BIG_BASE) or (w2 <= -BIG_BASE) then Break;
      ca := cc; cc := w;
      cb := cd; cd := w2;
      w := xt - qt * yt;
      xt := yt;
      yt := w;
    end;
    if cb = 0 then
    begin
      BDivMod(x, y, q, t);
      x := y;
      y := t;
    end
    else
    begin
      t := BLinear(x, y, ca, cb);
      y := BLinear(x, y, cc, cd);
      x := t;
    end;
  end;
  if not BIsZero(y) then
  begin
    if Length(x.limbs) > 2 then
    begin
      BDivMod(x, y, q, t);
      x := y;
      y := t;
    end;
    { both below 1e18 }
    xt := x.limbs[0];
    if Length(x.limbs) > 1 then xt := xt + x.limbs[1] * BIG_BASE;
    yt := 0;
    if Length(y.limbs) > 0 then yt := y.limbs[0];
    if Length(y.limbs) > 1 then yt := yt + y.limbs[1] * BIG_BASE;
    while yt <> 0 do begin w := xt mod yt; xt := yt; yt := w; end;
    x := BFromInt(xt);
  end;
  BGcd := x;
end;

procedure PXXPromoVarFromBytes(dst, p: Pointer; n, turn: Integer);
var w: TBitWords; i, k, m: Integer; v: Int64;
begin
  m := (n + 3) div 4;
  SetLength(w, m);
  for i := 0 to m - 1 do
  begin
    v := 0;
    for k := 3 downto 0 do
      if i * 4 + k < n then v := (v shl 8) or (PByte(NativeInt(p) + i * 4 + k)^ xor turn);
    w[i] := v;
  end;
  VarStoreBig(dst, BFromWordsFast(w, m));
end;

procedure PXXPromoVarFromDecimal(dst: Pointer; const s: AnsiString);
begin
  ClearVariantSlot(dst);
  PVarWord(dst)^ := VT_PROMO_INT64_TAG;
  PPromoStr(VarPayloadAddr(dst))^ := s;
end;

procedure PXXPromoVarGcd(dst, a, b: Pointer);
begin
  VarStoreBig(dst, BGcd(VarBig(a), VarBig(b)));
end;

function PXXPromoVarArithTry(dst, a, b: Pointer; op: Integer): Integer;
var pa, pb, pr: array[0..1] of NativeInt;   { three promo slots }
    sp: PPromoStr; dsp: PPromoStr; tagW: PVarWord; t: AnsiString;
    x, y: Double;
begin
  PXXPromoVarArithTry := 0;
  { FAST PATH: `v & 0xFFFFFFFFFFFFFFFF` — the DO/LOOP boundary/push idiom —
    without any TBig unpack/repack or promo-slot traffic. }
  if op = 6 then
  begin
    if IsMaskPayload(b) then
    begin
      if VarIsInlineInt(a) then
      begin
        StoreUnsigned64(dst, PVarWord(VarPayloadAddr(a))^);
        PXXPromoVarArithTry := 1;
        Exit;
      end;
      if VarPromoIsPosDec(a) then
      begin
        sp := PPromoStr(VarPayloadAddr(a));
        if DecCmpPos(sp^, '18446744073709551615') <= 0 then
        begin
          { already the unsigned 64-bit reading: identity }
          t := sp^;                      { copy BEFORE clearing: dst may alias a }
          ClearVariantSlot(dst);
          tagW := PVarWord(dst);
          tagW^ := VT_PROMO_INT64_TAG;
          dsp := PPromoStr(VarPayloadAddr(dst));
          dsp^ := t;
          PXXPromoVarArithTry := 1;
          Exit;
        end;
      end;
    end
    else if IsMaskPayload(a) and VarIsInlineInt(b) then
    begin
      StoreUnsigned64(dst, PVarWord(VarPayloadAddr(b))^);
      PXXPromoVarArithTry := 1;
      Exit;
    end;
  end;
  { FAST PATH: `v -= 0x10000000000000000` — the sign-convert half of the
    masked-cell idiom. v is a canonical u64-range decimal; the result is its
    two's-complement int64 reading, computed by wrapping decimal->QWord. }
  if (op = 2) and VarPromoIsPosDec(a) and (VarTag(b) = VT_PROMO_INT64_TAG) then
  begin
    sp := PPromoStr(VarPayloadAddr(b));
    if sp^ = '18446744073709551616' then
    begin
      sp := PPromoStr(VarPayloadAddr(a));
      if DecCmpPos(sp^, '18446744073709551615') <= 0 then
      begin
        t := sp^;
        ClearVariantSlot(dst);
        tagW := PVarWord(dst);
        tagW^ := VT_INT64_TAG;
        PVarWord(VarPayloadAddr(dst))^ := DecToI64Wrap(t);
        PXXPromoVarArithTry := 1;
        Exit;
      end;
    end;
  end;
  { shl/shr (9/10) are handled UNCONDITIONALLY: an int64 shl can overflow into
    the bignum range (Python `1 << 64` = 2^64) and the native variant shr is a
    LOGICAL shift while Python's >> is arithmetic floor division — so even two
    plain VT_INT64 operands must route through the promo runtime here. The
    other operators keep the promo-tag gate so ordinary variant semantics stay
    in the per-backend codegen. }
  if ((VarTag(a) = VT_EMPTY_TAG) or (VarTag(b) = VT_EMPTY_TAG)) and
     (PXXNoneArithHook <> nil) then
    PXXNoneArithHook(a, b, op);
  { a negative shift count: the hook raises }
  if (op >= 9) and (op <= 10) and (PXXNoneArithHook <> nil) then
    if VarIsInlineInt(b) then
      if PVarWord(VarPayloadAddr(b))^ < 0 then PXXNoneArithHook(a, b, op + 100);
  if (op < 9) and not EitherPromoTagged(a, b) then Exit;
  if VarIsNoNumber(a) or VarIsNoNumber(b) then Exit;
  if EitherPromoTagged(a, b) and
     ((VarTag(a) = VT_EMPTY_TAG) or (VarTag(b) = VT_EMPTY_TAG)) then Exit;
  if EitherPromoTagged(a, b) and (VarIsDbl(a) or VarIsDbl(b)) then
  begin
    { + - * as CPython does them: the int side becomes a float. Every other
      operator is left to the ordinary variant path, as before. }
    if (op < 1) or (op > 3) then Exit;
    if VarIsDbl(a) then x := VarDblOf(a) else x := VarIntAsDbl(a);
    if VarIsDbl(b) then y := VarDblOf(b) else y := VarIntAsDbl(b);
    if op = 1 then x := x + y
    else if op = 2 then x := x - y
    else x := x * y;
    ClearVariantSlot(dst);
    tagW := PVarWord(dst);
    tagW^ := VT_DOUBLE_TAG;
    PVarDbl(VarPayloadAddr(dst))^ := x;
    PXXPromoVarArithTry := 1;
    Exit;
  end;
  if (op >= 6) and (op <= 10) and
     (VarIsInlineInt(a) or (VarTag(a) = VT_PROMO_INT64_TAG)) and
     (VarIsInlineInt(b) or (VarTag(b) = VT_PROMO_INT64_TAG)) then
    if VarWideOp(dst, a, b, op) then
    begin
      PXXPromoVarArithTry := 1;
      Exit;
    end;
  if EitherPromoTagged(a, b) and
     (VarIsInlineInt(a) or (VarTag(a) = VT_PROMO_INT64_TAG)) and
     (VarIsInlineInt(b) or (VarTag(b) = VT_PROMO_INT64_TAG)) then
    if ((op <= 5) or (op = 11) or (op = 12)) and VarSmallOp(dst, a, b, op) or
       VarBigOp(dst, a, b, op) then
    begin
      PXXPromoVarArithTry := 1;
      Exit;
    end;
  if ((op = 4) or (op = 5) or (op = 11) or (op = 12)) and (PXXZeroDivHook <> nil) and
     VarIsInlineInt(b) then
    if PVarWord(VarPayloadAddr(b))^ = 0 then PXXZeroDivHook;
  PXXPromoInit(@pa); PXXPromoInit(@pb); PXXPromoInit(@pr);
  PXXPromoFromVariant(@pa, a);
  PXXPromoFromVariant(@pb, b);
  if op = 1 then PXXPromoAdd(@pr, @pa, @pb)
  else if op = 2 then PXXPromoSub(@pr, @pa, @pb)
  else if op = 3 then PXXPromoMul(@pr, @pa, @pb)
  else if op = 4 then PXXPromoDiv(@pr, @pa, @pb)
  else if op = 5 then PXXPromoMod(@pr, @pa, @pb)
  else if op = 6 then PXXPromoAnd(@pr, @pa, @pb)
  else if op = 7 then PXXPromoOr(@pr, @pa, @pb)
  else if op = 8 then PXXPromoXor(@pr, @pa, @pb)
  else if op = 9 then PXXPromoShl(@pr, @pa, @pb)
  else if op = 10 then PXXPromoShr(@pr, @pa, @pb)
  { 11/12 are Python's FLOOR div/mod, distinct from 4/5 (Pascal's truncating
    div/mod) — the two languages genuinely disagree on negative operands, which
    is why promocore exports both pairs rather than one routine with a mode
    flag. pyfloordiv_v / pyfloormod_v ask for these; a Pascal `div` on a variant
    still asks for 4/5. Reusing 4/5 for `//` would have traded a loud wrong
    answer for a quiet one (-7 // 3 is -3 in Python, -2 truncating). }
  else if op = 11 then PXXPromoFloorDiv(@pr, @pa, @pb)
  else if op = 12 then PXXPromoFloorMod(@pr, @pa, @pb)
  else
  begin
    { an operator with no promotable-int meaning (e.g. `/`): leave it to the
      ordinary variant path rather than inventing semantics }
    PXXPromoClear(@pa); PXXPromoClear(@pb); PXXPromoClear(@pr);
    Exit;
  end;
  PXXPromoToVariant(dst, @pr);
  { these slots are raw arrays, not compiler-managed locals, so their heap
    payloads must be released by hand }
  PXXPromoClear(@pa); PXXPromoClear(@pb); PXXPromoClear(@pr);
  PXXPromoVarArithTry := 1;
end;

{ 0 = not handled, 1 = False, 2 = True. Encoded in one return value so the
  caller needs a single call and one branch. }
function PXXPromoVarCmpTry(a, b: Pointer; op: Integer): Integer;
var pa, pb: array[0..1] of NativeInt;
    c: Integer;
    res: Boolean;
    va, vb: Int64;
    dv, ov: Pointer;
begin
  PXXPromoVarCmpTry := 0;
  if VarIsDbl(a) or VarIsDbl(b) then
  begin
    { A FLOAT AGAINST A NUMBER, where the ordinary variant compare is wrong:
      - a NaN on either side: only != holds. The fallback answered True for
        `x <= nan` and `x >= nan` on every x (a list element, not a typed
        float, which was right);
      - an int beyond 2^53, or any bignum: CPython compares EXACTLY, and the
        fallback converts the int to double, so `2**53 + 1 == 2.0**53` was
        True. Below 2^53 that conversion is exact and the fallback is kept.
      A float against a string (or anything else) is not ours: 0 = not
      handled. }
    if VarIsDbl(a) then begin dv := a; ov := b; end else begin dv := b; ov := a; end;
    if not (VarIsDbl(ov) or VarIsInlineInt(ov) or
            (VarTag(ov) = VT_PROMO_INT64_TAG)) then Exit;
    if (op < 1) or (op > 6) then Exit;
    if (VarDblOf(dv) <> VarDblOf(dv)) or
       (VarIsDbl(ov) and (VarDblOf(ov) <> VarDblOf(ov))) then
      c := 2
    else
    begin
      if VarIsDbl(ov) then Exit;
      if VarIsInlineInt(ov) then
      begin
        va := PVarWord(VarPayloadAddr(ov))^;
        if (va <= 9007199254740992) and (va >= -9007199254740992) then Exit;
      end;
      PXXPromoInit(@pa);
      PXXPromoFromVariant(@pa, ov);
      c := PromoCmpDbl(@pa, VarDblOf(dv));
      PXXPromoClear(@pa);
      if dv = a then c := -c;          { PromoCmpDbl answered int-vs-float }
    end;
    if c = 2 then res := op = 2
    else if op = 1 then res := c = 0
    else if op = 2 then res := c <> 0
    else if op = 3 then res := c < 0
    else if op = 4 then res := c <= 0
    else if op = 5 then res := c > 0
    else res := c >= 0;
    if res then PXXPromoVarCmpTry := 2 else PXXPromoVarCmpTry := 1;
    Exit;
  end;
  if not EitherPromoTagged(a, b) then Exit;
  if VarIsNoNumber(a) or VarIsNoNumber(b) then
  begin
    { an object may have an __eq__, and an order is the caller's to refuse }
    if (VarTag(a) <> 7) and (VarTag(b) <> 7) then
      if op = 1 then PXXPromoVarCmpTry := 1
      else if op = 2 then PXXPromoVarCmpTry := 2;
    Exit;
  end;
  { FAST PATH: heap promos in variants are canonical positive decimals, so the
    DO/LOOP `u_old > u_new` compares run without unpacking a bignum. A heap
    promo (value > Int64 max by construction) beats any inline int. }
  if VarPromoIsPosDec(a) and VarPromoIsPosDec(b) then
    c := DecCmpPos(PPromoStr(VarPayloadAddr(a))^, PPromoStr(VarPayloadAddr(b))^)
  { ...where a slot holds 64 bits: on a 32-bit target 2**40 is a heap promo too }
  else if (SizeOf(NativeInt) = 8) and VarPromoIsPosDec(a) and VarIsInlineInt(b) then
    c := 1
  else if (SizeOf(NativeInt) = 8) and VarIsInlineInt(a) and VarPromoIsPosDec(b) then
    c := -1
  else if VarIsInlineInt(a) and VarIsInlineInt(b) then
  begin
    va := PVarWord(VarPayloadAddr(a))^;
    vb := PVarWord(VarPayloadAddr(b))^;
    if va < vb then c := -1 else if va > vb then c := 1 else c := 0;
  end
  else
  begin
    PXXPromoInit(@pa); PXXPromoInit(@pb);
    PXXPromoFromVariant(@pa, a);
    PXXPromoFromVariant(@pb, b);
    c := PXXPromoCmp(@pa, @pb);
    PXXPromoClear(@pa); PXXPromoClear(@pb);
  end;
  res := False;
  if op = 1 then res := c = 0
  else if op = 2 then res := c <> 0
  else if op = 3 then res := c < 0
  else if op = 4 then res := c <= 0
  else if op = 5 then res := c > 0
  else if op = 6 then res := c >= 0
  else
  begin
    PXXPromoVarCmpTry := 0;
    Exit;
  end;
  if res then PXXPromoVarCmpTry := 2 else PXXPromoVarCmpTry := 1;
end;

function PXXPromoFitsInt64(a: Pointer): Boolean;
begin
  PXXPromoFitsInt64 := SlotTag(a) = PROMO_TAG_INLINE;
end;

{ Narrowing to a machine int is a CHECKED conversion: a value that spilled to
  the heap cannot be delivered as an Int64, and silently truncating it is the
  defect this whole type exists to remove. }
function PXXPromoToInt64(a: Pointer): Int64;
begin
  if PPromoWord(a)^ <> PROMO_TAG_INLINE then
    RunError(215);
  PXXPromoToInt64 := Int64(PPromoWord(NativeInt(a) + SizeOf(NativeInt))^);
end;

{ Is hi * 10^18 + lo past what 64 bits hold, signed or unsigned? }
function PromoTopWide(hi, lo: Int64; neg: Boolean): Boolean;
begin
  if neg then PromoTopWide := (hi > 9) or ((hi = 9) and (lo > 223372036854775808))
  else PromoTopWide := (hi > 18) or ((hi = 18) and (lo > 446744073709551615));
end;

{ Slow path split out so the fast one never names TBig (a routine that mentions
  a dynarray record pays managed prologue on every call). }
function PromoWrapHeap(a: Pointer): Int64;
var bg: TBig; r: Int64; i: Integer;
begin
  bg := SlotBig(a);
  r := 0;
  if PXXPromoTooWideHook <> nil then
    if Length(bg.limbs) >= 3 then
      if (Length(bg.limbs) > 3) or PromoTopWide(bg.limbs[2], Int64(bg.limbs[1]) * BIG_BASE + bg.limbs[0], bg.neg) then
        PXXPromoTooWideHook();
  for i := Length(bg.limbs) - 1 downto 0 do
    r := r * BIG_BASE + bg.limbs[i];   { wrapping is the point: value mod 2^64 }
  if bg.neg then r := -r;
  PromoWrapHeap := r;
end;

{ Narrowing WITH two's-complement wrap (value mod 2^64), the C/machine reading.
  Used where a promo value lands in a concrete int slot (a NilPy `int`-annotated
  variable): NilPy's documented narrowing of Python's arbitrary precision is
  64-bit congruence, and the masked-cell idiom (`n & 0xFFF... ; if n >= 2^63:
  n -= 2^64`) is only an identity under exactly this rule — the checked
  PXXPromoToInt64 would trap on the intermediate. }
function PXXPromoToInt64Wrap(a: Pointer): Int64;
begin
  if PPromoWord(a)^ = PROMO_TAG_INLINE then
    PXXPromoToInt64Wrap := Int64(PPromoWord(NativeInt(a) + SizeOf(NativeInt))^)
  else
    PXXPromoToInt64Wrap := PromoWrapHeap(a);
end;

function PromoHeapIndex(a: Pointer): Int64;
var bg: TBig; r: Int64;
begin
  r := PromoWrapHeap(a);
  bg := SlotBig(a);
  if (r < 0) <> bg.neg then
    if PXXPromoTooWideHook <> nil then PXXPromoTooWideHook();
  PromoHeapIndex := r;
end;

function PXXPromoToIndex(a: Pointer): Int64;
begin
  if PPromoWord(a)^ = PROMO_TAG_INLINE then
    PXXPromoToIndex := Int64(PPromoWord(NativeInt(a) + SizeOf(NativeInt))^)
  else
    PXXPromoToIndex := PromoHeapIndex(a);
end;

{ Slow path, split out for the same reason PromoWrapHeap is: naming TBig costs
  a managed prologue on every call. Horner over the limbs in DOUBLE, which is
  what makes the result an approximation of the true value rather than of its
  low 64 bits — the wrapping narrowing above would turn 2**70 into a small
  number and then into a small float, silently. Overflows to +/-Inf beyond
  ~1.8e308, where CPython raises OverflowError; that difference is noted in
  bug-nilpy-promo-to-float-overflows-to-inf-instead-of-raising rather than
  guessed at here. }
function PromoHeapToDouble(a: Pointer): Double;
var bg: TBig; r: Double; i: Integer;
begin
  bg := SlotBig(a);
  r := 0.0;
  for i := Length(bg.limbs) - 1 downto 0 do
    r := r * BIG_BASE + bg.limbs[i];
  if bg.neg then r := -r;
  PromoHeapToDouble := r;
end;

{ `a // b` with Python's flooring. Built on the truncating pair plus a
  correction rather than a second BDivMod: the correction is exact (when the
  remainder is non-zero and the operand signs differ, the truncated quotient is
  one too high) and it keeps ONE division algorithm in the unit.

  dst may alias a or b, so both are fully read before anything is written. }
procedure PXXPromoFloorDiv(dst, a, b: Pointer);
var q, r, zs: array[0..1] of NativeInt;
    ai, bi, qi: Int64;
    negA, negB: Boolean;
begin
  if (SlotTag(b) = PROMO_TAG_INLINE) and (SlotInt(b) = 0) and (PXXZeroDivHook <> nil) then
    PXXZeroDivHook;
  { Low(Int64) div -1 traps in hardware — see PXXPromoDiv. The general path
    below routes through PXXPromoDiv/PXXPromoMod, which handle it. }
  if (SlotTag(a) = PROMO_TAG_INLINE) and (SlotTag(b) = PROMO_TAG_INLINE) and
     not ((SlotInt(a) = Low(Int64)) and (SlotInt(b) = -1)) then
  begin
    ai := SlotInt(a); bi := SlotInt(b);
    qi := ai div bi;
    if ((ai mod bi) <> 0) and ((ai < 0) <> (bi < 0)) then qi := qi - 1;
    PXXPromoFromInt(dst, qi);
    Exit;
  end;
  PXXPromoInit(@q); PXXPromoInit(@r); PXXPromoInit(@zs);
  PXXPromoFromInt(@zs, 0);
  PXXPromoDiv(@q, a, b);
  PXXPromoMod(@r, a, b);
  negA := PXXPromoCmp(a, @zs) < 0;
  negB := PXXPromoCmp(b, @zs) < 0;
  if (PXXPromoCmp(@r, @zs) <> 0) and (negA <> negB) then
    PXXPromoSubInt(@q, @q, 1);
  PXXPromoCopy(dst, @q);
  PXXPromoClear(@q); PXXPromoClear(@r); PXXPromoClear(@zs);
end;

{ `a % b` with Python's sign rule: the remainder takes the sign of the DIVISOR,
  so `-7 % 3` is 2, not -1. Same correction shape as PXXPromoFloorDiv. }
procedure PXXPromoFloorMod(dst, a, b: Pointer);
var r, zs: array[0..1] of NativeInt;
    ai, bi, ri: Int64;
    negR, negB: Boolean;
begin
  if (SlotTag(b) = PROMO_TAG_INLINE) and (SlotInt(b) = 0) and (PXXZeroDivHook <> nil) then
    PXXZeroDivHook;
  { same hardware trap as PXXPromoFloorDiv }
  if (SlotTag(a) = PROMO_TAG_INLINE) and (SlotTag(b) = PROMO_TAG_INLINE) and
     not ((SlotInt(a) = Low(Int64)) and (SlotInt(b) = -1)) then
  begin
    ai := SlotInt(a); bi := SlotInt(b);
    ri := ai mod bi;
    if (ri <> 0) and ((ri < 0) <> (bi < 0)) then ri := ri + bi;
    PXXPromoFromInt(dst, ri);
    Exit;
  end;
  PXXPromoInit(@r); PXXPromoInit(@zs);
  PXXPromoFromInt(@zs, 0);
  PXXPromoMod(@r, a, b);
  negR := PXXPromoCmp(@r, @zs) < 0;
  negB := PXXPromoCmp(b, @zs) < 0;
  if (PXXPromoCmp(@r, @zs) <> 0) and (negR <> negB) then
    PXXPromoAdd(@r, @r, b);
  PXXPromoCopy(dst, @r);
  PXXPromoClear(@r); PXXPromoClear(@zs);
end;

{ Widening to a float, for `promo + 2.5` and `promo / 2`. Python converts an
  int operand to float for these, so this is the conversion that mixed
  arithmetic needs; without it the promo's SLOT ADDRESS was converted instead
  and `(i + 1) + 2.5` printed 5553978.5. }
function PXXPromoToDouble(a: Pointer): Double;
begin
  if SlotTag(a) = PROMO_TAG_INLINE then
    PXXPromoToDouble := SlotInt(a)
  else
    PXXPromoToDouble := PromoHeapToDouble(a);
end;

{$endif}

end.
