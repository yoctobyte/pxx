{ SPDX-License-Identifier: Zlib }
unit variants;
{$MODE PXX}   { our dialect; the FPC-parity strict-* flags do not judge this file }
{ The FPC `Variants` surface, over pxx's own Variant.

  A pxx Variant is a 16-byte tagged value: an 8-byte TAG (the VT_* constants in
  defs.inc) followed by an 8-byte payload interpreted per tag. That is our model, not
  FPC's TVarData, and it is deliberately a closed scalar set -- so this unit exposes the
  parts of Variants that are meaningful over it, and does not pretend to the rest.

  Internal tag values (VT_*, from the compiler) -- PRIVATE to this unit:
    0 empty   1 int   2 int64   3 double   4 boolean   5 char   6 string

  THE PUBLIC NUMBERING IS FPC'S, NOT OURS. VarType translates on the way out and the
  varXxx constants below are FPC's own, measured from fpc 3.2.2 rather than transcribed.
  This is the facade seam: the RTL facade speaks FPC's public numbering while the
  compiler's internal tags stay ours and stay private, the same standing policy as
  decide-rtti-kind-numbering and decide-classinfo-returns-our-blob-or-nothing. Nothing
  inside this unit may compare VarType's RESULT against a VT_ constant -- use RawTag.

  Note 0 = EMPTY, matching FPC's varEmpty. FPC additionally distinguishes varNull (1)
  from varEmpty; pxx has no separate NULL tag, so VarIsNull and VarIsEmpty are the same
  question here and both answer "is it unassigned", and VarType reports varEmpty for it
  (decide-should-a-null-variant-raise-like-fpc). Code that needs a real three-way
  empty/null/value distinction wants a ticket, not a silent approximation.

  Exists because fcl-json's fpjson.pp does `uses variants`. }

interface

{ sysutils, for Exception (EVariantError's parent) and the string<->number
  conversions VarCompareValue needs when one side is text and the other a
  number. No cycle: sysutils does not use this unit. }
uses sysutils;

type
  TVarType = Word;

  { FPC's variant ordering result (Variants.TVariantRelationship).

    vrNotEqual is NOT a spelling of "different" -- it is the answer when an
    ORDERING is meaningless, which over pxx's tag set means exactly one side
    holds no value. Two values that are merely unequal answer vrLessThan or
    vrGreaterThan. }
  TVariantRelationship = (vrEqual, vrLessThan, vrGreaterThan, vrNotEqual);

  { Raised when the two variants cannot be brought to a common comparable type
    -- text that is not a number, against a number.

    FPC raises the same class from VarCompareValue and callers DEPEND on it:
    rtl-generics' TCompare.Variant wraps the call in try/except and falls back
    to comparing the two as strings, then to a raw memory compare. Answering
    vrNotEqual instead would silently take that fallback away and return an
    ordering derived from emptiness, which neither side is. }
  { RE-EXPORTED, not declared: the class itself moved to sysutils on
    2026-08-21 so the builtin units' PXXVariantErrorHook has something to raise
    in every program, `uses variants` being optional in pxx. Same class object,
    so `on E: EVariantError` written against either unit catches both. }
  EVariantError = sysutils.EVariantError;

{ FPC's Null / Unassigned variant values.

  READ THE UNIT HEADER: pxx has ONE "no value" tag (VT_EMPTY), where FPC distinguishes
  varEmpty (never assigned) from varNull (assigned, but null). So these two return the SAME
  thing here, and `VarIsNull(Unassigned)` is True where FPC says False.

  That is a real approximation and it is stated rather than hidden. It is the right one for
  the callers that exist -- fpjson uses Null purely as "the JSON null value", never to
  distinguish it from unassigned -- but code that genuinely needs the three-way
  empty/null/value distinction wants a compiler change (a VT_NULL tag), not a library
  workaround. Say so rather than quietly returning the wrong answer.

  These are VARIABLES, not functions, because a function cannot return a Variant in this
  compiler yet (bug-variant-function-return -- a Variant result segfaults). FPC declares them
  as functions; as read-only values the difference is invisible to callers, which is the
  whole surface anyone uses. They are initialised empty and nothing writes them. }
var
  Null: Variant;
  Unassigned: Variant;

{ FPC's variant type codes. MEASURED from fpc 3.2.2 by printing each constant,
  not transcribed from documentation -- the set is irregular (varBoolean jumps to
  11, the sized integers start at 16, and the string codes are up at 256) and a
  guessed number here would be worse than a missing one. }
const
  varEmpty     = 0;
  varNull      = 1;
  varSmallint  = 2;
  varInteger   = 3;
  varSingle    = 4;
  varDouble    = 5;
  varCurrency  = 6;
  varDate      = 7;
  varOleStr    = 8;
  varDispatch  = 9;
  varError     = 10;
  varBoolean   = 11;
  varVariant   = 12;
  varUnknown   = 13;
  varShortInt  = 16;
  varByte      = 17;
  varWord      = 18;
  varLongWord  = 19;
  varInt64     = 20;
  varQWord     = 21;
  varString    = 256;
  varUString   = 258;
  varTypeMask  = 4095;
  varArray     = 8192;
  varByRef     = 16384;

{ V's type, as one of the varXxx codes above -- FPC's numbering, not our tag.

  Two places this deliberately differs from fpc 3.2.2, both measured:

    * `v := 1` reports varInteger where FPC reports varShortInt (16). FPC narrows
      an integer LITERAL to the smallest type that holds it; pxx does not narrow,
      so it has one integer tag and reports it as varInteger. The case real code
      writes -- `v := someInteger` -- agrees with FPC exactly (both varInteger).
    * a Char and a one-character string both report varString, because FPC has no
      char variant at all: `v := c` with `c: Char` reports 256 there too. Ours
      matches for the wrong-looking reason (we have a VT_CHAR tag and fold it)
      and the right observable one. }
function VarType(const V: Variant): TVarType;

{ True when V holds no value. pxx has one "no value" tag, so these agree -- see the note
  above. }
function VarIsEmpty(const V: Variant): Boolean;
function VarIsNull(const V: Variant): Boolean;

{ True when V holds a number (integer kinds, a double or a boolean). }
function VarIsNumeric(const V: Variant): Boolean;

{ True when V holds a string. }
function VarIsStr(const V: Variant): Boolean;

{ Order A against B the way FPC's Variants.VarCompareValue does.

  The rules, in the order they are tried -- each one is an FPC behaviour checked
  against the 3.2.2 oracle, not a guess:

    - no value on either side: vrEqual when BOTH are empty, else vrNotEqual.
      (FPC distinguishes Unassigned from Null here and answers vrNotEqual for
      that pair; pxx has one empty tag, so it answers vrEqual. Same
      approximation the unit header states for VarIsNull -- see it.)
    - two booleans: False < True.
    - two texts (string or char): CompareStr, so a char compares equal to the
      one-character string, as in FPC.
    - text against a boolean: compared as TEXT, with the boolean rendered
      'True'/'False'. Looks arbitrary and is: FPC answers gt for (True, '1'),
      which is 'True' > '1' textually and lt numerically.
    - anything else is compared as a NUMBER. A boolean numifies to -1/0 (FPC's
      value, and pxx's own Variant->Int64 conversion agrees), text numifies by
      parsing, and the comparison is done in Int64 unless a Double is involved.
    - text that will not parse, against a number: EVariantError. That raise is
      part of the contract -- see EVariantError. }
function VarCompareValue(const A, B: Variant): TVariantRelationship;

{ Reset V to the no-value state, releasing whatever it held.

  FPC's `Variants.VarClear`. The primitive has always existed on the compiler
  side -- PXXVarClear, which every overwritten Variant slot already goes
  through -- but there was no user-callable name in front of it, so the natural
  way to empty a Variant was `error: undefined variable (VarClear)`.
  bug-a-varclear-is-undefined }
procedure VarClear(var V: Variant);

{ True when V holds no value -- FPC's VarIsClear, which is varEmpty OR varNull.
  pxx spells both with one tag, so this is the same question as VarIsEmpty and
  VarIsNull; see the unit header for why that approximation is stated rather
  than hidden. }
function VarIsClear(const V: Variant): Boolean;

{ V rendered as text, with FPC's one documented special case: a Null/empty V
  yields the EMPTY STRING rather than raising, which is the entire reason
  callers reach for VarToStr instead of the plain `s := v` cast (fpc 3.2.2
  raises EVariantTypeCastError for that cast on a Null).
  bug-b-vartostr-is-missing-from-variants }
function VarToStr(const V: Variant): AnsiString;

{ VarToStr, except that a Null/empty V yields ADefault. Measured against fpc
  3.2.2: `VarToStrDef(Null, 'D')` is 'D', and a value variant ignores the
  default entirely. }
function VarToStrDef(const V: Variant; const ADefault: AnsiString): AnsiString;

{ ---- the rest of fpc's Variants, for the kinds a pxx Variant can hold ----
  Not here: custom variant types, by-reference variants and the
  COM kinds. The questions about them answer False. }
function VarTypeDeRef(const V: Variant): TVarType;
function VarIsType(const V: Variant; aVarType: TVarType): Boolean; overload;
function VarIsType(const V: Variant; const AVarTypes: array of TVarType): Boolean; overload;
{ V converted to that type; EVariantTypeCastError for a kind pxx has none of }
function VarAsType(const V: Variant; aVarType: TVarType): Variant;
function VarIsByRef(const V: Variant): Boolean;
function VarIsCustom(const V: Variant): Boolean;
function VarIsArray(const V: Variant): Boolean;
function VarIsError(const V: Variant): Boolean;
function VarIsEmptyParam(const V: Variant): Boolean;
function VarIsOrdinal(const V: Variant): Boolean;   { integers and booleans }
function VarIsFloat(const V: Variant): Boolean;
function VarIsBool(const V: Variant): Boolean;
procedure VarCheckEmpty(const V: Variant);
function VarToWideStr(const V: Variant): WideString;
function VarToWideStrDef(const V: Variant; const ADefault: WideString): WideString;
function VarToUnicodeStr(const V: Variant): UnicodeString;
function VarToUnicodeStrDef(const V: Variant; const ADefault: UnicodeString): UnicodeString;
{ a pxx Variant has no date kind: a date is its number }
function VarToDateTime(const V: Variant): TDateTime;
function VarFromDateTime(const DateTime: TDateTime): Variant;
function VarInRange(const AValue, AMin, AMax: Variant): Boolean;
function VarEnsureRange(const AValue, AMin, AMax: Variant): Variant;
function VarSameValue(const A, B: Variant): Boolean;
function VarTypeAsText(const AType: TVarType): string;

{ ---- variant arrays. The array is an object the variant holds a reference
  to; assignment shares it, the first store through a shared one copies it, so
  every variant has its own array, as in fpc. `v[i]`, `v[i, j]` is a language
  form over __VarArrayElem; there is no VarArrayLock, the elements are Variants.
  feature-p-variant-arrays ---- }
type
  EVariantArrayCreateError = class(EVariantError) end;
  EVariantNotAnArrayError = class(EVariantError) end;
  EVariantBadIndexError = class(EVariantError) end;

{ Bounds: a low and a high bound for each dimension }
function VarArrayCreate(const Bounds: array of SizeInt; aVarType: TVarType): Variant;
function VarArrayOf(const Values: array of Variant): Variant;
function VarArrayDimCount(const A: Variant): LongInt;
function VarArrayLowBound(const A: Variant; Dim: LongInt): LongInt;
function VarArrayHighBound(const A: Variant; Dim: LongInt): LongInt;
procedure VarArrayRedim(var A: Variant; HighBound: SizeInt);
function VarArrayGet(const A: Variant; const Indices: array of LongInt): Variant;
procedure VarArrayPut(var A: Variant; const Value: Variant; const Indices: array of LongInt);

{ the compiler's: where element (I, J, K, L) of the array in V is, N indexes
  counting; the second for a store }
function __VarArrayElem(const V: Variant; N, I, J, K, L: LongInt): Pointer;
function __VarArrayElemW(V: Pointer; N, I, J, K, L: LongInt): Pointer;

implementation

const
  { the VT_* tags again, named, so the comparator below reads as intent }
  VT_EMPTY  = 0;
  VT_INT    = 1;
  VT_INT64  = 2;
  VT_DOUBLE = 3;
  VT_BOOL   = 4;
  VT_CHAR   = 5;
  VT_STRING = 6;
  VT_QWORD  = 15;   { compiler/defs.inc: a QWord source, payload unsigned }
  VT_NULL   = 16;   { compiler/defs.inc: assigned, but null }

type
  PTagWord = ^Int64;

{ The raw internal tag (VT_*). PRIVATE, and the only thing inside this unit that
  may be compared against a VT_ constant -- VarType's result is FPC's numbering
  now, so `VarType(V) = VT_STRING` would be comparing 256 against 6. Every
  internal predicate below reads this instead. }
function RawTag(const V: Variant): TVarType;
begin
  { the tag is the first machine word of the slot }
  Result := TVarType(PTagWord(@V)^);
end;

type
  TVariantArray = class(TInterfacedObject)
    FType: TVarType;
    FLow, FSpan: array of LongInt;
    FData: array of Variant;    { the first dimension runs fastest }
  end;
  PRawSlot = ^TRawSlot;
  TRawSlot = record Tag: Int64; Ptr: Pointer; end;
  PVariantSlot = ^Variant;

const
  VT_INTF = 14;    { builtinheap: VT_INTF_TAG }

{ the array V holds, or nil }
function ArrayIn(const V: Variant): TVariantArray;
var p: PRawSlot; o: TObject;
begin
  Result := nil;
  p := PRawSlot(@V);
  if PTagWord(p)^ <> VT_INTF then Exit;
  if p^.Ptr = nil then Exit;
  o := TObject(p^.Ptr);
  if o is TVariantArray then Result := TVariantArray(o);
end;

function VarType(const V: Variant): TVarType;
begin
  { The facade seam: internal tag in, FPC code out. Both text tags fold onto
    varString, which is what makes `VarType(v) = varString` true for a
    one-character string -- FPC has no char variant, so folding is parity rather
    than a compromise, and it removes the class of bug where a caller has to know
    that 'x' and 'xy' are tagged differently. }
  case RawTag(V) of
    VT_EMPTY:  Result := varEmpty;
    VT_NULL:   Result := varNull;
    VT_INT:    Result := varInteger;
    VT_INT64:  Result := varInt64;
    VT_QWORD:  Result := varQWord;
    VT_DOUBLE: Result := varDouble;
    VT_BOOL:   Result := varBoolean;
    VT_CHAR:   Result := varString;
    VT_STRING: Result := varString;
  else
    if ArrayIn(V) <> nil then
    begin
      Result := varArray or ArrayIn(V).FType;
      Exit;
    end;
    { A tag this unit does not know. Reporting varEmpty would be a lie that reads
      as "no value"; varError is FPC's own "something is wrong here". }
    Result := varError;
  end;
end;

function VarIsEmpty(const V: Variant): Boolean;
begin
  Result := RawTag(V) = VT_EMPTY;
end;

function VarIsNull(const V: Variant): Boolean;
begin
  Result := RawTag(V) = VT_NULL;
end;

procedure VarClear(var V: Variant);
begin
  { An ASSIGNMENT, not a hand-built release: assigning a Variant already
    releases the destination's old payload before storing (IR_VAR_STORE owns
    the ARC-correct 16-byte copy), and `Unassigned` is a VT_EMPTY slot that
    nothing ever writes to. So this is Finalize's definition down to both
    load-bearing properties -- it drops a REFERENCE rather than the object, and
    a second VarClear releases an empty and decrements nothing.

    `Finalize(V)` would say the same thing and is now legal on a bare Variant,
    but only on a compiler newer than the current pin, and this unit builds
    with $(PXX_STABLE). The assignment needs nothing new. }
  V := Unassigned;
end;

function VarIsClear(const V: Variant): Boolean;
begin
  { FPC 3.2.2 measured: True for Unassigned, FALSE for Null -- a Null is a
    value that was assigned. feature-a-a-variant-has-no-null-tag }
  Result := RawTag(V) = VT_EMPTY;
end;

function VarIsNumeric(const V: Variant): Boolean;
var t: TVarType;
begin
  t := RawTag(V);
  { a boolean counts, as in fpc }
  Result := (t = VT_INT) or (t = VT_INT64) or (t = VT_QWORD) or (t = VT_DOUBLE) or (t = VT_BOOL);
end;

function VarIsStr(const V: Variant): Boolean;
begin
  { VT_CHAR counts, and this used to say only `= 6`. IsTextTag right below —
    "a char and a string are one kind here" — already said so for comparison,
    so the unit contained both answers and gave them to different callers.
    FPC has no char variant at all (`v := c` with c: Char gives VarType 256,
    varString), so True is also its answer.
    bug-a-a-char-variant-converts-to-its-ordinal-not-its-text }
  Result := IsTextTag(RawTag(V));
end;

{ text tag: a char and a string are one kind here -- this RTL's Variant holds
  bytes either way, and FPC compares them as text too. }
function IsTextTag(t: TVarType): Boolean;
begin
  Result := (t = VT_STRING) or (t = VT_CHAR);
end;

function CmpInt(a, b: Int64): TVariantRelationship;
begin
  if a < b then Result := vrLessThan
  else if a > b then Result := vrGreaterThan
  else Result := vrEqual;
end;

function CmpDbl(a, b: Double): TVariantRelationship;
begin
  if a < b then Result := vrLessThan
  else if a > b then Result := vrGreaterThan
  else Result := vrEqual;
end;

function CmpStr(const a, b: AnsiString): TVariantRelationship;
var c: Integer;
begin
  c := CompareStr(a, b);
  if c < 0 then Result := vrLessThan
  else if c > 0 then Result := vrGreaterThan
  else Result := vrEqual;
end;

{ V as text, for the text arms: a boolean renders 'True'/'False' (FPC's
  spelling), everything else goes through the compiler's own conversion. }
function AsText(const V: Variant; t: TVarType): AnsiString;
var b: Boolean;
begin
  if t = VT_BOOL then
  begin
    b := V;
    if b then Result := 'True' else Result := 'False';
  end
  else
    Result := V;
end;

function VarToStr(const V: Variant): AnsiString;
begin
  { The empty arm is the whole point of the routine -- see the interface note.
    Everything else is the rendering AsText already did for the comparator,
    which is why this is an export rather than an implementation. }
  if (RawTag(V) = VT_EMPTY) or (RawTag(V) = VT_NULL) then Result := ''
  else Result := AsText(V, RawTag(V));
end;

function VarToStrDef(const V: Variant; const ADefault: AnsiString): AnsiString;
begin
  { FPC returns the default for NULL only; Unassigned converts, to ''. }
  if RawTag(V) = VT_NULL then Result := ADefault
  else if RawTag(V) = VT_EMPTY then Result := ''
  else Result := AsText(V, RawTag(V));
end;

{ V as a number: i when isFloat is False, d when it is True. False means V is
  not numifiable -- text that does not parse -- which is the EVariantError case. }
function AsNumber(const V: Variant; t: TVarType; var i: Int64; var d: Double;
                  var isFloat: Boolean): Boolean;
var s: AnsiString; b: Boolean;
begin
  Result := True;
  isFloat := False;
  i := 0;
  d := 0;
  if (t = VT_INT) or (t = VT_INT64) or (t = VT_QWORD) then
    i := V
  else if t = VT_BOOL then
  begin
    b := V;
    { -1, not 1: that is the value FPC's variant boolean carries into a numeric
      compare, and pxx's own Variant->Int64 conversion already agrees. }
    if b then i := -1 else i := 0;
  end
  else if t = VT_DOUBLE then
  begin
    d := V;
    isFloat := True;
  end
  else if IsTextTag(t) then
  begin
    s := V;
    if not TryStrToInt64(s, i) then
    begin
      if TryStrToFloat(s, d) then isFloat := True else Result := False;
    end;
  end
  else
    Result := False;
end;

function VarCompareValue(const A, B: Variant): TVariantRelationship;
var
  ta, tb: TVarType;
  la, lb: Int64;
  da, db: Double;
  fa, fb, oka, okb: Boolean;
begin
  ta := RawTag(A);
  tb := RawTag(B);

  if (ta = VT_EMPTY) or (tb = VT_EMPTY) or (ta = VT_NULL) or (tb = VT_NULL) then
  begin
    if ta = tb then Result := vrEqual else Result := vrNotEqual;
    Exit;
  end;

  if (ta = VT_BOOL) and (tb = VT_BOOL) then
  begin
    { as booleans, False < True -- NOT as their -1/0 numeric values, which would
      order True below False. FPC answers gt for (True, False). }
    la := 0; if AsText(A, ta) = 'True' then la := 1;
    lb := 0; if AsText(B, tb) = 'True' then lb := 1;
    Result := CmpInt(la, lb);
    Exit;
  end;

  if IsTextTag(ta) and IsTextTag(tb) then
  begin
    Result := CmpStr(AsText(A, ta), AsText(B, tb));
    Exit;
  end;

  if (IsTextTag(ta) and (tb = VT_BOOL)) or ((ta = VT_BOOL) and IsTextTag(tb)) then
  begin
    Result := CmpStr(AsText(A, ta), AsText(B, tb));
    Exit;
  end;

  oka := AsNumber(A, ta, la, da, fa);
  okb := AsNumber(B, tb, lb, db, fb);
  if not (oka and okb) then
    raise EVariantError.Create('VarCompareValue: variants are not comparable');

  if fa or fb then
  begin
    if not fa then da := la;
    if not fb then db := lb;
    Result := CmpDbl(da, db);
  end
  else
    Result := CmpInt(la, lb);
end;

{ the element a new array of that type is full of; False: Unassigned }
function ArrayZero(t: TVarType; var z: Variant): Boolean;
var d: Double; b: Boolean;
begin
  Result := True;
  case t of
    varSmallint, varInteger, varShortInt, varByte, varWord, varLongWord, varInt64, varQWord: z := 0;
    varSingle, varDouble, varCurrency, varDate: begin d := 0; z := d; end;
    varBoolean: begin b := False; z := b; end;
    varString, varUString, varOleStr: z := '';
  else
    Result := False;
  end;
end;

function VarTypeDeRef(const V: Variant): TVarType;
begin
  Result := VarType(V);
end;

function VarIsType(const V: Variant; aVarType: TVarType): Boolean;
begin
  Result := VarType(V) = aVarType;
end;

function VarIsType(const V: Variant; const AVarTypes: array of TVarType): Boolean;
var i: Integer;
begin
  Result := True;
  for i := 0 to High(AVarTypes) do
    if VarType(V) = AVarTypes[i] then Exit;
  Result := False;
end;

function VarAsType(const V: Variant; aVarType: TVarType): Variant;
var i: Integer; q: Int64; u: QWord; d: Double; f: Single; b: Boolean;
begin
  if VarType(V) = aVarType then
  begin
    Result := V;
    Exit;
  end;
  case aVarType of
    varEmpty: Result := Unassigned;
    varNull: Result := Null;
    varSmallint, varInteger, varShortInt, varByte, varWord:
      begin i := V; Result := i; end;
    varLongWord, varInt64:
      begin q := V; Result := q; end;
    varQWord:
      begin u := V; Result := u; end;
    varSingle:
      begin d := V; f := d; Result := f; end;
    varDouble, varCurrency, varDate:
      begin d := V; Result := d; end;
    varBoolean:
      begin b := V; Result := b; end;
    varString, varUString, varOleStr:
      Result := VarToStr(V);
  else
    raise EVariantError.Create('Cannot convert a variant of type (' + VarTypeAsText(VarType(V)) +
                               ') into type (' + VarTypeAsText(aVarType) + ')');
  end;
end;

function VarIsByRef(const V: Variant): Boolean;
begin
  Result := False;
end;

function VarIsCustom(const V: Variant): Boolean;
begin
  Result := False;
end;

function VarIsArray(const V: Variant): Boolean;
begin
  Result := ArrayIn(V) <> nil;
end;

function NeedArray(const V: Variant): TVariantArray;
begin
  Result := ArrayIn(V);
  if Result = nil then raise EVariantInvalidArgError.Create('Invalid argument');
end;

function VarArrayCreate(const Bounds: array of SizeInt; aVarType: TVarType): Variant;
var a: TVariantArray; i, n, total: Integer; hold: IInterface; z: Variant;
begin
  n := Length(Bounds) div 2;
  if (n = 0) or Odd(Length(Bounds)) then
    raise EVariantArrayCreateError.Create('Variant array creation error');
  a := TVariantArray.Create;
  hold := a;
  a.FType := aVarType;
  SetLength(a.FLow, n);
  SetLength(a.FSpan, n);
  total := 1;
  for i := 0 to n - 1 do
  begin
    a.FLow[i] := Bounds[2 * i];
    a.FSpan[i] := Bounds[2 * i + 1] - Bounds[2 * i] + 1;
    if a.FSpan[i] < 0 then raise EVariantArrayCreateError.Create('Variant array creation error');
    total := total * a.FSpan[i];
  end;
  SetLength(a.FData, total);
  if ArrayZero(aVarType, z) then
    for i := 0 to total - 1 do a.FData[i] := z;
  Result := hold;
end;

function VarArrayOf(const Values: array of Variant): Variant;
var a: TVariantArray; i: Integer; hold: IInterface;
begin
  a := TVariantArray.Create;
  hold := a;
  a.FType := varVariant;
  SetLength(a.FLow, 1);
  SetLength(a.FSpan, 1);
  a.FSpan[0] := Length(Values);
  SetLength(a.FData, Length(Values));
  for i := 0 to High(Values) do a.FData[i] := Values[i];
  Result := hold;
end;

function VarArrayDimCount(const A: Variant): LongInt;
begin
  Result := 0;
  if ArrayIn(A) <> nil then Result := Length(ArrayIn(A).FSpan);
end;

function VarArrayLowBound(const A: Variant; Dim: LongInt): LongInt;
var o: TVariantArray;
begin
  o := NeedArray(A);
  if (Dim < 1) or (Dim > Length(o.FLow)) then
    raise EVariantBadIndexError.Create('Variant array index out of bounds');
  Result := o.FLow[Dim - 1];
end;

function VarArrayHighBound(const A: Variant; Dim: LongInt): LongInt;
begin
  Result := VarArrayLowBound(A, Dim) + ArrayIn(A).FSpan[Dim - 1] - 1;
end;

{ the array V holds, for a store: its own copy when others hold it too }
function OwnArray(V: Pointer): TVariantArray;
var old: TVariantArray; i: Integer; hold: IInterface;
begin
  old := NeedArray(PVariantSlot(V)^);
  Result := old;
  hold := old;
  i := hold._AddRef - 2;   { without hold and this one }
  hold._Release;
  if i <= 1 then Exit;
  Result := TVariantArray.Create;
  hold := Result;
  Result.FType := old.FType;
  SetLength(Result.FLow, Length(old.FLow));
  SetLength(Result.FSpan, Length(old.FSpan));
  for i := 0 to High(old.FLow) do
  begin
    Result.FLow[i] := old.FLow[i];
    Result.FSpan[i] := old.FSpan[i];
  end;
  SetLength(Result.FData, Length(old.FData));
  for i := 0 to High(old.FData) do Result.FData[i] := old.FData[i];
  PVariantSlot(V)^ := hold;
end;

procedure VarArrayRedim(var A: Variant; HighBound: SizeInt);
var o: TVariantArray; d, i, was: Integer; z: Variant;
begin
  o := OwnArray(@A);
  d := High(o.FSpan);
  if HighBound - o.FLow[d] + 1 < 0 then
    raise EVariantArrayCreateError.Create('Variant array creation error');
  o.FSpan[d] := HighBound - o.FLow[d] + 1;
  was := 1;
  for i := 0 to d do was := was * o.FSpan[i];
  i := Length(o.FData);
  SetLength(o.FData, was);
  if ArrayZero(o.FType, z) then
    while i < was do
    begin
      o.FData[i] := z;
      Inc(i);
    end;
end;

function ElemAt(o: TVariantArray; const ix: array of LongInt; n: Integer): Integer;
var i, k, step: Integer;
begin
  if n <> Length(o.FSpan) then
    raise EVariantInvalidArgError.Create('Invalid argument');
  Result := 0;
  step := 1;
  for i := 0 to n - 1 do
  begin
    k := ix[i] - o.FLow[i];
    if (k < 0) or (k >= o.FSpan[i]) then
      raise EVariantBadIndexError.Create('Variant array index out of bounds');
    Result := Result + k * step;
    step := step * o.FSpan[i];
  end;
end;

{ an element holds what was stored; the array's type is applied when it is read }
function TypedElem(o: TVariantArray; i: Integer): Pointer;
begin
  if (o.FType <> varVariant) and (VarType(o.FData[i]) <> o.FType) then
    o.FData[i] := VarAsType(o.FData[i], o.FType);
  Result := @o.FData[i];
end;

function VarArrayGet(const A: Variant; const Indices: array of LongInt): Variant;
var o: TVariantArray;
begin
  o := NeedArray(A);
  Result := PVariantSlot(TypedElem(o, ElemAt(o, Indices, Length(Indices))))^;
end;

procedure VarArrayPut(var A: Variant; const Value: Variant; const Indices: array of LongInt);
var o: TVariantArray; i: Integer; hold: Variant;
begin
  hold := Value;
  o := OwnArray(@A);
  i := ElemAt(o, Indices, Length(Indices));
  o.FData[i] := hold;
end;

function __VarArrayElem(const V: Variant; N, I, J, K, L: LongInt): Pointer;
var o: TVariantArray; ix: array[0..3] of LongInt;
begin
  o := NeedArray(V);
  ix[0] := I; ix[1] := J; ix[2] := K; ix[3] := L;
  Result := TypedElem(o, ElemAt(o, ix, N));
end;

function __VarArrayElemW(V: Pointer; N, I, J, K, L: LongInt): Pointer;
var o: TVariantArray; ix: array[0..3] of LongInt;
begin
  o := OwnArray(V);
  ix[0] := I; ix[1] := J; ix[2] := K; ix[3] := L;
  Result := @o.FData[ElemAt(o, ix, N)];
end;

function VarIsError(const V: Variant): Boolean;
begin
  Result := False;
end;

function VarIsEmptyParam(const V: Variant): Boolean;
begin
  Result := False;
end;

function VarIsOrdinal(const V: Variant): Boolean;
var t: TVarType;
begin
  t := RawTag(V);
  Result := (t = VT_INT) or (t = VT_INT64) or (t = VT_QWORD) or (t = VT_BOOL);
end;

function VarIsFloat(const V: Variant): Boolean;
begin
  Result := RawTag(V) = VT_DOUBLE;
end;

function VarIsBool(const V: Variant): Boolean;
begin
  Result := RawTag(V) = VT_BOOL;
end;

procedure VarCheckEmpty(const V: Variant);
begin
  if VarIsEmpty(V) then raise EVariantError.Create('Variant is empty');
end;

function VarToWideStr(const V: Variant): WideString;
begin
  Result := WideString(VarToStr(V));
end;

function VarToWideStrDef(const V: Variant; const ADefault: WideString): WideString;
begin
  if VarIsNull(V) then Result := ADefault else Result := WideString(VarToStr(V));
end;

function VarToUnicodeStr(const V: Variant): UnicodeString;
begin
  Result := UnicodeString(VarToStr(V));
end;

function VarToUnicodeStrDef(const V: Variant; const ADefault: UnicodeString): UnicodeString;
begin
  if VarIsNull(V) then Result := ADefault else Result := UnicodeString(VarToStr(V));
end;

function VarToDateTime(const V: Variant): TDateTime;
begin
  if VarIsStr(V) then Result := StrToDateTime(VarToStr(V)) else Result := V;
end;

function VarFromDateTime(const DateTime: TDateTime): Variant;
var d: Double;
begin
  d := DateTime;
  Result := d;
end;

function VarInRange(const AValue, AMin, AMax: Variant): Boolean;
begin
  Result := (VarCompareValue(AValue, AMin) in [vrEqual, vrGreaterThan]) and
            (VarCompareValue(AValue, AMax) in [vrEqual, vrLessThan]);
end;

function VarEnsureRange(const AValue, AMin, AMax: Variant): Variant;
begin
  if VarCompareValue(AValue, AMin) = vrLessThan then Result := AMin
  else if VarCompareValue(AValue, AMax) = vrGreaterThan then Result := AMax
  else Result := AValue;
end;

function VarSameValue(const A, B: Variant): Boolean;
begin
  Result := VarCompareValue(A, B) = vrEqual;
end;

function VarTypeAsText(const AType: TVarType): string;
begin
  case AType and varTypeMask of
    varEmpty: Result := 'Empty';
    varNull: Result := 'Null';
    varSmallint: Result := 'Smallint';
    varInteger: Result := 'Integer';
    varSingle: Result := 'Single';
    varDouble: Result := 'Double';
    varCurrency: Result := 'Currency';
    varDate: Result := 'Date';
    varOleStr: Result := 'OleStr';
    varDispatch: Result := 'Dispatch';
    varError: Result := 'Error';
    varBoolean: Result := 'Boolean';
    varVariant: Result := 'Variant';
    varUnknown: Result := 'Unknown';
    14: Result := 'Decimal';
    15: Result := '???';
    varShortInt: Result := 'ShortInt';
    varByte: Result := 'Byte';
    varWord: Result := 'Word';
    varLongWord: Result := 'DWord';
    varInt64: Result := 'Int64';
    varQWord: Result := 'QWord';
    varString: Result := 'String';
  else
    Result := '$' + IntToHex(AType and varTypeMask, 4);
  end;
  if (AType and varArray) <> 0 then Result := 'Array of ' + Result;
  if (AType and varByRef) <> 0 then Result := 'Ref to ' + Result;
end;

initialization
  { Null is ASSIGNED-but-null: its slot carries VT_NULL. Unassigned stays the
    zeroed VT_EMPTY slot it always was. feature-a-a-variant-has-no-null-tag }
  PTagWord(@Null)^ := VT_NULL;
end.
