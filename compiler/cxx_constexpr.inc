{ ============================================================================
  cxx_constexpr.inc -- C++17 constant evaluation of integral expressions on
  the model of cxx_ast.inc. Workstream B.

  Entry point:
    CxeEval(n, var v: Int64): Boolean
      the value of expression node n (typed by sema: CtNType), wrapped to
      its type's width and signedness; False with CxeWhy when n is not a
      constant expression this unit can evaluate.

  Covered: integer, character and boolean literals, nullptr; unary
  + - ~ ! ; binary arithmetic, shifts, comparisons, bitwise, && || (short
  circuit), the conditional and comma operators; casts to integral and enum
  types; sizeof and alignof of a type or an expression (LP64; a class from
  CtDIVal / CtDAlign as layout fills them); names of enumerators,
  constexpr and const-integral variables with a constant initializer, and
  template value parameters bound by cxx_template.inc's context; gcc's
  trait builtins (__is_class(T) ...) through cxx_traits.inc, which must be
  included first; calls of constexpr functions, interpreted ([dcl.constexpr]): a body of local
  variable declarations, assignments, ++/--, compound assignment, if,
  while, for, return, blocks.

  Undefined behaviour is not a constant ([expr.const]): signed overflow,
  division by zero, an out-of-range shift. Floating point and class
  (literal type) values are not evaluated yet.
  ============================================================================ }


var
  CxeArgNest: Integer = 0;   { CxeName evaluating an unfolded value argument }
  { the interpreter's frames: (decl, value) bindings }
  CxeEnvN: Integer = 0;
  CxeEnvDecl: array of Integer;
  CxeEnvVal: array of Int64;
  { a reference parameter bound to an object whose value is not a
    constant (std::size (Signals), Signals a static const array): bound,
    but reading through it fails }
  CxeEnvOpaque: array of Boolean;
  { a reference: the binding it refers to (-1: none, a value of its own)
    and the field path inside it (CxePathUp/CxePathFld, 0 = all of it) }
  CxeEnvRef, CxeEnvPath: array of Integer;
  CxeEnvNoStore: array of Boolean; { a reference to something not known: no store through it }
  CxeEnvMut: array of Boolean;     { assigned to since it was bound: its initializer is not its value }
  CxeEnvSer: array of Integer;     { which binding this is: a slot is used again }
  CxeEnvSerial: Integer = 0;
  CxePathN: Integer = 1;
  CxePathUp, CxePathFld: array of Integer;
  CxeThisSlot: Integer = -1;       { the binding `this` points into, and where }
  CxeThisPath: Integer = 0;
  CxeSteps: Integer = 0;          { a bound on interpreted statements (no runaway loops) }
  CxeDepth: Integer = 0;          { call depth }
  { the variables whose initializers are being evaluated, innermost last.
    doctest registers each test with `static const int v =
    consume (&v, ...)`: folding v's initializer evaluated the call's
    arguments, &v evaluated v's initializer again, and the compiler's stack
    overflowed (nlohmann's unit tests). A variable is not usable in a
    constant expression inside its own initializer; a call's arguments are
    evaluated before CxeDepth counts the call, so the depth is limited here
    too }
  CxeInitStack: array of Integer = nil;
  CxeInitInst: array of Integer = nil;   { the bound instance of each, -1 none }
  CxeInitN: Integer = 0;

const
  CxeMaxSteps = 1000000;
  CxeMaxDepth = 512;

{ does a pattern expression name template arguments that depend on a
  parameter (a call's explicit `<T>`, a cast or trait type)? }
function CxeNodeNamesParams(n, depth: Integer): Boolean;
var k: Integer;
begin
  Result := False;
  if (n < 0) or (depth > 64) then Exit;
  if ((CtNTArgs[n] >= 0) and CxtArgsDependent(CtNTArgs[n])) or
     ((CtNType2[n] >= 0) and CtIsDependent(CtNType2[n])) then begin Result := True; Exit; end;
  { a cast's target is its CtNType: `T ()` in fmt's has_isfinite<T,
    enable_if_t<sizeof (std::isfinite (T ())) != 0>> named T only there,
    the sizeof was not substituted, and the partial specialization never
    matched (a zero duration printed as "inf") }
  if (CtNKind[n] = cnkCast) and (CtNType[n] >= 0) and CtIsDependent(CtNType[n]) then begin Result := True; Exit; end;
  if CxeNodeNamesParams(CtNA[n], depth + 1) or CxeNodeNamesParams(CtNB[n], depth + 1) or
     CxeNodeNamesParams(CtNC[n], depth + 1) then begin Result := True; Exit; end;
  k := CtNKid[n];
  while k >= 0 do begin
    if CxeNodeNamesParams(k, depth + 1) then begin Result := True; Exit; end;
    k := CtNNext[k];
  end;
end;

function CxeEval(n: Integer; var v: Int64): Boolean; forward;
procedure CxsAnalyseVarSpec(v: Integer); forward;   { cxx_sema.inc }
function CxsVarInitDoneOf(v: Integer): Boolean; forward;   { cxx_sema.inc }
function CxeCtxArgsKnown: Boolean; forward;

{ a pointer into a string literal, as an interpreter value: a tag in the
  top 16 bits, the literal's node, the offset in the low 16 bits (so
  pointer + n is plain addition). libcody's constexpr S2C (u8"\t"), which
  returns s[0], in a case label: the call was left for the C stage, where
  a case label cannot call a function }
const CxeStrTag = $7E5A;
{ > 0 while a call's argument or a subscript's base is evaluated: only
  there may a string literal become such a value, and a call may not hand
  one back to a caller outside the interpreter, so none reaches the
  emitter as a number }
var CxeStrOk: Integer = 0;

function CxeStrOf(v: Int64; var node, off: Integer): Boolean;
begin
  Result := (QWord(v) shr 48) = CxeStrTag;
  if not Result then Exit;
  node := Integer((QWord(v) shr 16) and $FFFFFFFF);
  off := Integer(QWord(v) and $FFFF);
end;

{ a class object the evaluator made (a constexpr call's result, an argument,
  a local), as an interpreter value: a tag and the object's number. Its
  fields, the bases' included, are (decl, value) pairs; a field whose
  initializer did not evaluate is known to be unknown, and only reading it
  fails. fmt's FMT_COMPILE ends its parse recursion on
  `if constexpr (POS != basic_string_view<Char> (fmt).size ())`: unfolded,
  both branches stayed and the recursion never ended.
  bug-cxx17-if-constexpr-on-a-class-valued-constexpr-call-recurses-without-end }
const CxeObjTag = $7E5B;
type
  TCxeInts = array of Integer;
  TCxeVals = array of Int64;
  TCxeBools = array of Boolean;
var
  { > 0 while an object is wanted (a call's argument, the object a member
    is read from): only there does a class expression have a value, so no
    tag reaches the emitter as a number }
  CxeObjOk: Integer = 0;
  CxeThisObj: Integer = -1;   { the object `this` points at, when CxeThisInit names no initializer }
  CxeObjN: Integer = 0;
  CxeObjFirst, CxeObjCount: array of Integer;
  CxeFldN: Integer = 0;
  CxeFldDecl: array of Integer;
  CxeFldVal: array of Int64;
  CxeFldKnown: array of Boolean;

function CxeObjOf(v: Int64; var id: Integer): Boolean;
begin
  Result := (QWord(v) shr 48) = CxeObjTag;
  if Result then id := Integer(QWord(v) and $FFFFFFFF);
end;

function CxeObjTagged(id: Integer): Int64;
begin
  Result := Int64((QWord(CxeObjTag) shl 48) or QWord(id));
end;

{ the member of union cls that braced list n names with a designator, or
  -1 (the first member) }
function CxsUnionPick(n, cls: Integer): Integer;
begin
  Result := -1;
  if (cls < 0) or (CtNKind[n] <> cnkInitList) or (CtDKind[cls] <> cdkUnion) then Exit;
  Result := CtNDecl[n];
  if (Result >= 0) and ((CtDKind[Result] <> cdkField) or (CtDScope[Result] <> CtDInner[cls])) then Result := -1;
end;

{ a reference field's value: what it refers to, a binding (by serial
  number, so one that is gone is known) and a path in it }
{ a floating value held by a binding, a field or an element: an index
  into CxeFltVal under this tag. An untagged one is an integer's (a zero) }
const CxeFltTag = $7E5E;
var
  CxeFltVal: array of Double;
  CxeFltN: Integer = 0;
  CxeFltOk: Integer = 0;   { > 0: the caller takes one outside a call, too }

function CxeMakeFlt(d: Double): Int64;
begin
  if CxeFltN >= Length(CxeFltVal) then SetLength(CxeFltVal, CxeFltN * 2 + 64);
  CxeFltVal[CxeFltN] := d;
  Result := Int64((QWord(CxeFltTag) shl 48) or QWord(CxeFltN));
  Inc(CxeFltN);
end;

function CxeIsFlt(v: Int64): Boolean;
begin
  Result := (QWord(v) shr 48) = CxeFltTag;
end;

{ v's value as a condition }
function CxeTruth(v: Int64): Boolean;
begin
  if CxeIsFlt(v) then Result := CxeFltVal[Integer(QWord(v) and $FFFFFFFF)] <> 0
  else Result := v <> 0;
end;

const CxeRefTag = $7E5C;
  { a pointer to such a place: the same table under another tag. An array is
    an object whose "fields" are its elements, element i under -2 - i; a
    pointer moves by changing that last step of its path }
  CxePtrTag = $7E5D;
  CxeArrMax = 4096;   { elements of an array the evaluator models }
var
  CxeFRefN: Integer = 0;
  CxeFRefSlot, CxeFRefPath, CxeFRefSer: array of Integer;

function CxeLvLoad(slot, path: Integer; var v: Int64): Boolean; forward;

function CxeMakeRef(slot, path: Integer): Int64;
var i: Integer;
begin
  { one number per place: two pointers to it are equal }
  for i := CxeFRefN - 1 downto 0 do
    if (CxeFRefPath[i] = path) and (CxeFRefSlot[i] = slot) and (CxeFRefSer[i] = CxeEnvSer[slot]) then begin
      Result := Int64((QWord(CxeRefTag) shl 48) or QWord(i));
      Exit;
    end;
  if CxeFRefN >= Length(CxeFRefSlot) then begin
    SetLength(CxeFRefSlot, CxeFRefN * 2 + 16); SetLength(CxeFRefPath, CxeFRefN * 2 + 16);
    SetLength(CxeFRefSer, CxeFRefN * 2 + 16);
  end;
  CxeFRefSlot[CxeFRefN] := slot; CxeFRefPath[CxeFRefN] := path; CxeFRefSer[CxeFRefN] := CxeEnvSer[slot];
  Result := Int64((QWord(CxeRefTag) shl 48) or QWord(CxeFRefN));
  Inc(CxeFRefN);
end;

function CxeIsRefVal(v: Int64): Boolean;
begin
  Result := (QWord(v) shr 48) = CxeRefTag;
end;

{ where reference value v refers to, if that still exists }
function CxeRefOf(v: Int64; var slot, path: Integer): Boolean;
var i: Integer;
begin
  Result := False;
  if not CxeIsRefVal(v) then Exit;
  i := Integer(QWord(v) and $FFFFFFFF);
  if i >= CxeFRefN then Exit;
  slot := CxeFRefSlot[i]; path := CxeFRefPath[i];
  Result := (slot < CxeEnvN) and (CxeEnvSer[slot] = CxeFRefSer[i]);
end;

function CxeMakePtr(slot, path: Integer): Int64;
begin
  Result := Int64((QWord(CxePtrTag) shl 48) or (QWord(CxeMakeRef(slot, path)) and $FFFFFFFF));
end;

function CxeIsPtr(v: Int64): Boolean;
begin
  Result := (QWord(v) shr 48) = CxePtrTag;
end;

function CxePtrAt(v: Int64; var slot, path: Integer): Boolean;
begin
  Result := CxeIsPtr(v) and CxeRefOf(Int64((QWord(CxeRefTag) shl 48) or (QWord(v) and $FFFFFFFF)), slot, path);
end;

{ a pointer no constant outside the evaluation can hold }
function CxeAnyPtr(v: Int64): Boolean;
begin
  Result := ((QWord(v) shr 48) = CxeStrTag) or CxeIsPtr(v);
end;

{ field m of object id as stored: a reference field gives the reference }
function CxeObjRaw(id, m: Integer; var v: Int64): Boolean;
var i: Integer;
begin
  Result := False;
  for i := CxeObjFirst[id] to CxeObjFirst[id] + CxeObjCount[id] - 1 do
    if CxeFldDecl[i] = m then begin
      Result := CxeFldKnown[i];
      if Result then v := CxeFldVal[i];
      Exit;
    end;
end;

function CxeObjField(id, m: Integer; const name: AnsiString; var v: Int64): Boolean;
var i, slot, path: Integer;
begin
  Result := False;
  for i := CxeObjFirst[id] to CxeObjFirst[id] + CxeObjCount[id] - 1 do
    if (CxeFldDecl[i] = m) or ((m < 0) and (CtDName[CxeFldDecl[i]] = name)) then begin
      Result := CxeFldKnown[i];
      if Result then v := CxeFldVal[i];
      if Result and CxeIsRefVal(v) then Result := CxeRefOf(v, slot, path) and CxeLvLoad(slot, path, v);
      Exit;
    end;
end;

function CxeObjValue(e: Integer; ptr: Boolean; var id: Integer): Boolean; forward;
function CxeArrayValue(t, init: Integer; var v: Int64): Boolean; forward;

{ the construction a delegating constructor's one mem-initializer makes, or -1 }
function CxeDelegate(f: Integer): Integer;
var mi, t: Integer;
begin
  Result := -1;
  if (f < 0) or (CtDBody[f] < 0) or (CtDScope[f] < 0) then Exit;
  if CtNList[CtDBody[f]] < 0 then Exit;
  mi := CtNKid[CtNList[CtDBody[f]]];
  if (mi < 0) or (CtNKind[mi] <> cnkMemInit) or (CtNType2[mi] < 0) or (CtNA[mi] < 0) then Exit;
  t := CtUnqual(CtNType2[mi]);
  if (CtTKind[t] = ctkClass) and (CtTDecl[t] = CtSOwner[CtDScope[f]]) then Result := CtNA[mi];
end;

{ does constructor f do more than its mem-initializers say: statements in
  its body, or another constructor it delegates to? }
function CxeCtorRuns(f: Integer): Boolean;
begin
  Result := False;
  if f < 0 then Exit;
  if (CtDBody[f] < 0) and (CtDPattern[f] >= 0) then CxtInstantiateFunc(f);
  if CtDBody[f] < 0 then Exit;
  if (CtNKind[CtDBody[f]] = cnkCompound) and (CtNKid[CtDBody[f]] >= 0) then begin Result := True; Exit; end;
  Result := CxeDelegate(f) >= 0;
end;

{ does initializer node init give an object's fields directly: a braced
  list, or a call of a constructor someone wrote? Not the implicit copy
  of another object (`sv (f)`, through f's conversion function) }
function CxeInitDirect(init: Integer): Boolean;
var f: Integer;
begin
  Result := False;
  if init < 0 then Exit;
  if CtNKind[init] = cnkInitList then begin
    { not with a default member initializer in it: that may read the object }
    f := CtNKid[init];
    while f >= 0 do begin
      if (CtNKind[f] = cnkComma) and (CtNStr[f] = 'dmi') then Exit;
      f := CtNNext[f];
    end;
    Result := True; Exit;
  end;
  if CtNKind[init] <> cnkConstruct then Exit;
  f := CtNDecl[init];
  if CxeCtorRuns(f) then Exit;
  if CtNKid[init] < 0 then begin Result := True; Exit; end;
  Result := (f >= 0) and ((CtDBody[f] >= 0) or (CtDPattern[f] >= 0));
end;

{ is type t a class with something in it? }
function CxeObjType(t: Integer): Boolean;
begin
  Result := False;
  if t < 0 then Exit;
  t := CtUnqual(CtNonRef(CxtSubstType(t)));
  Result := (t >= 0) and (CtTKind[t] = ctkClass) and (CtTDecl[t] >= 0) and
            (CtDName[CtTDecl[t]] <> 'initializer_list');
end;

{ the character at offset off of string literal node (its terminating 0 at the end) }
function CxeStrChar(node, off: Integer; var v: Int64): Boolean;
var k, i: Integer;
begin
  Result := False;
  { a braced list (an initializer_list's backing array, a constexpr
    array's initializer): its element, evaluated }
  if (node >= 0) and (node < Length(CtNKind)) and (CtNKind[node] = cnkInitList) then
  begin
    k := CtNKid[node]; i := 0;
    while (k >= 0) and (i < off) do begin k := CtNNext[k]; Inc(i); end;
    if (off < 0) or (k < 0) then Exit;
    Result := CxeEval(k, v);
    Exit;
  end;
  if (node < 0) or (node >= Length(CtNKind)) or (CtNKind[node] <> cnkStrLit) then Exit;
  { a wide literal (L, u, U: CtNIVal its width) keeps 4 bytes a unit,
    little-endian (CpStrLit): read as bytes, L"abc"[1] was 0, not 'b'
    (row wide_literals' static_assert) }
  if CtNIVal[node] > 1 then begin
    k := Length(CtNStr[node]) div 4;
    if (off < 0) or (off > k) then Exit;
    if off = k then v := 0
    else v := Ord(CtNStr[node][off * 4 + 1]) or (Ord(CtNStr[node][off * 4 + 2]) shl 8) or
              (Ord(CtNStr[node][off * 4 + 3]) shl 16) or (Int64(Ord(CtNStr[node][off * 4 + 4])) shl 24);
    Result := True;
    Exit;
  end;
  if (off < 0) or (off > Length(CtNStr[node])) then Exit;
  if off = Length(CtNStr[node]) then v := 0 else v := Ord(CtNStr[node][off + 1]);
  Result := True;
end;

{ ---- integer types ---- }

{ the width in bits and signedness of an integral (or enum, bool, pointer) type }
function CxeIntInfo(t: Integer; var bits: Integer; var signed: Boolean): Boolean;
var u, d: Integer;
begin
  Result := True; bits := 64; signed := True;
  u := CtUnqual(t);
  if u < 0 then begin Result := False; Exit; end;
  case CtTKind[u] of
    ctkEnum: begin
      d := CtTDecl[u];
      if (CtDType[d] >= 0) and (CtTKind[CtDType[d]] = ctkBuiltin) then Result := CxeIntInfo(CtDType[d], bits, signed)
      else begin bits := 32; signed := True; end;
      Exit;
    end;
    ctkPtr: begin bits := 64; signed := False; Exit; end;
    ctkBuiltin: ;
  else
    begin Result := False; Exit; end;
  end;
  case CtTB[u] of
    ctbBool: begin bits := 1; signed := False; end;
    ctbChar, ctbSChar: begin bits := 8; signed := True; end;
    ctbUChar, ctbChar8: begin bits := 8; signed := False; end;
    ctbShort: begin bits := 16; signed := True; end;
    ctbUShort, ctbChar16: begin bits := 16; signed := False; end;
    ctbInt, ctbWChar: begin bits := 32; signed := True; end;
    ctbUInt, ctbChar32: begin bits := 32; signed := False; end;
    ctbLong, ctbLLong: begin bits := 64; signed := True; end;
    ctbULong, ctbULLong, ctbNullptr: begin bits := 64; signed := False; end;
  else
    Result := False;   { floating, int128, void }
  end;
end;

{ v converted to type t (the modular conversion of [conv.integral]; bool: != 0) }
function CxeWrap(v: Int64; t: Integer): Int64;
var bits: Integer; signed: Boolean; m: QWord;
begin
  Result := v;
  if not CxeIntInfo(t, bits, signed) then Exit;
  if bits = 1 then begin
    if v <> 0 then Result := 1 else Result := 0;
    Exit;
  end;
  if bits >= 64 then Exit;
  m := (QWord(1) shl bits) - 1;
  Result := Int64(QWord(v) and m);
  if signed and ((QWord(Result) shr (bits - 1)) and 1 = 1) then Result := Int64(QWord(Result) or not m);
end;

{ is v representable in type t? (a signed result outside it is overflow) }
function CxeFits(v: Int64; t: Integer): Boolean;
begin
  Result := CxeWrap(v, t) = v;
end;

function CxeIsUnsigned(t: Integer): Boolean;
var bits: Integer; signed: Boolean;
begin
  Result := CxeIntInfo(t, bits, signed) and not signed;
end;

{ sizeof and alignof of a type (LP64) }
type TCxeLayout = function(cls: Integer): Boolean;
var CxeLayoutHook: TCxeLayout = nil;   { cxx_abi_bridge's CxbLayout }
type TCxeNoexcept = function(n, scope: Integer): Boolean;
var CxeNoexceptHook: TCxeNoexcept = nil;   { cxx_sema's CxsNoexceptIn: analyses a noexcept node }
type TCxeAnalyse = procedure(f: Integer);
type TCxeCapture = function(cls, k: Integer; var fld, init: Integer; var byRef: Boolean): Boolean;
var CxeCaptureHook: TCxeCapture = nil;   { cxx_lambda's CxlCaptureK: closure cls's capture k }
var CxeAnalyseHook: TCxeAnalyse = nil;   { cxx_sema's CxsAnalyseConstexpr: a body's overloads resolved before it runs }
type TCxeDefault = function(d: Integer): Integer;
var CxeDefaultHook: TCxeDefault = nil;   { cxx_sema's CxsDefaultOf: what `C d;` runs, a constructor template resolved }
type TCxePrep = procedure(cls: Integer);
var CxePrepHook: TCxePrep = nil;   { cxx_sema's CxsPrepClass: a class's base and member types resolved }

function CxeSizeAlign(t: Integer; var size, align: Int64): Boolean;
var u, d: Integer; es, ea: Int64;
begin
  Result := True;
  u := CtUnqual(t);
  if CtIsRef(u) then u := CtUnqual(CtNonRef(u));
  { no type (one that did not resolve): no size; CtTKind[-1] read past
    the array }
  if u < 0 then begin Result := False; Exit; end;
  case CtTKind[u] of
    ctkBuiltin: case CtTB[u] of
      ctbBool, ctbChar, ctbSChar, ctbUChar, ctbChar8: begin size := 1; align := 1; end;
      ctbShort, ctbUShort, ctbChar16: begin size := 2; align := 2; end;
      ctbInt, ctbUInt, ctbWChar, ctbChar32, ctbFloat: begin size := 4; align := 4; end;
      ctbLong, ctbULong, ctbLLong, ctbULLong, ctbDouble, ctbNullptr: begin size := 8; align := 8; end;
      ctbLDouble, ctbInt128, ctbUInt128, ctbFloat128: begin size := 16; align := 16; end;
    else
      Result := False;
    end;
    ctkTrait:
      if CtVecBytes(u) > 0 then begin size := CtVecBytes(u); align := size; end
      else if (CtTName[u] = '_Complex') and CxeSizeAlign(CtListAt(CtTList[u], 0), size, align) then size := size * 2
      else Result := False;
    ctkPtr, ctkMemPtr: begin
      size := 8; align := 8;
      if (CtTKind[u] = ctkMemPtr) and (CtTKind[CtTSub[u]] = ctkFunc) then size := 16;
    end;
    ctkEnum: begin
      { the parser keeps the underlying type in CtDTarget }
      Result := CxeSizeAlign(CxtEnumUnderlying(CtTDecl[u]), size, align);
    end;
    ctkArray: begin
      Result := (CtTN[u] >= 0) and CxeSizeAlign(CtTSub[u], es, ea);
      size := es * CtTN[u]; align := ea;
    end;
    ctkSpecial: begin
      { a template-id not instantiated yet: sizeof(T) * N with T =
        poly_int<1, long> (gcc's auto_vec<poly_int64, 32>) }
      Result := False;
      if (CtTList[u] >= 0) and (CxtAliasOf(CtTDecl[u]) < 0) and not CxtArgsDependent(CtTList[u]) then
      begin
        d := CxtInstantiateClass(CtTDecl[u], CtTList[u]);
        if (d >= 0) and (CtDKind[d] = cdkClass) then
          Result := CxeSizeAlign(CtTyClass(d), size, align);
      end;
    end;
    ctkClass: begin
      d := CtTDecl[u];
      { a class not laid out yet (sizeof(F) <= max_size folded while
        parsing): its layout now, if it can be had. Its member types
        resolved first (CxsPrepClass): an instance made here (the
        ctkSpecial arm) still has `B b;` naming the template-id
        M<int, int>, not an instance, and the layout cannot size that.
        `__aligned_membuf<pair<const int, map<int, int>>>`, whose
        `_M_storage[sizeof(_Tp)]` became `[]`: a map of maps divided by a
        zero node size at run time. }
      { Not a class still being parsed: one such (`struct rec {
        std::list<rec>::iterator place; }`, gcc pair-fusion.cc, where
        _List_node<rec>'s __aligned_membuf asks sizeof(rec)) would be
        prepped and laid out without its later members, for good, and
        `place` was missing from the emitted struct }
      if (CtDIVal[d] <= 0) and Assigned(CxeLayoutHook) and not CpClassIsOpen(d) then
      begin
        if Assigned(CxePrepHook) then CxePrepHook(d);
        CxeLayoutHook(d);
      end;
      Result := CtDIVal[d] > 0;
      size := CtDIVal[d]; align := CtDAlign[d];
      if align <= 0 then align := 1;
    end;
  else
    Result := False;
  end;
end;

{ ---- the interpreter's environment ---- }

function CxeEnvFind(d: Integer): Integer;
var i: Integer;
begin
  Result := -1;
  for i := CxeEnvN - 1 downto 0 do
    if CxeEnvDecl[i] = d then begin Result := i; Exit; end;
end;

var
  CxeFrameBase: Integer = 0;   { the running call's first binding (its parameters) }

{ a parameter or local of the running call named name, its decl, or -1:
  the names of a body sema never analysed carry no decl, and a block's
  local (`long r = m % n;` in a loop) is not in the parameters' scope }
function CxeEnvNamed(const name: AnsiString): Integer;
var i: Integer;
begin
  Result := -1;
  for i := CxeEnvN - 1 downto CxeFrameBase do
    if (CxeEnvDecl[i] >= 0) and (CtDName[CxeEnvDecl[i]] = name) then begin Result := CxeEnvDecl[i]; Exit; end;
end;

procedure CxeEnvPush(d: Integer; v: Int64);
begin
  if CxeEnvN >= Length(CxeEnvDecl) then begin
    SetLength(CxeEnvDecl, CxeEnvN * 2 + 32); SetLength(CxeEnvVal, CxeEnvN * 2 + 32);
    SetLength(CxeEnvOpaque, CxeEnvN * 2 + 32);
    SetLength(CxeEnvRef, CxeEnvN * 2 + 32); SetLength(CxeEnvPath, CxeEnvN * 2 + 32);
    SetLength(CxeEnvSer, CxeEnvN * 2 + 32);
    SetLength(CxeEnvNoStore, CxeEnvN * 2 + 32); SetLength(CxeEnvMut, CxeEnvN * 2 + 32);
  end;
  CxeEnvDecl[CxeEnvN] := d; CxeEnvVal[CxeEnvN] := v; CxeEnvOpaque[CxeEnvN] := False;
  Inc(CxeEnvSerial); CxeEnvSer[CxeEnvN] := CxeEnvSerial;
  CxeEnvRef[CxeEnvN] := -1; CxeEnvPath[CxeEnvN] := 0; CxeEnvNoStore[CxeEnvN] := False; CxeEnvMut[CxeEnvN] := False;
  CxeEnvN := CxeEnvN + 1;
end;

{ an arithmetic shift right (C++20 defines it; g++ has always done it) }
function CxeSar(v: Int64; n: Int64): Int64;
begin
  if v >= 0 then Result := v shr n
  else Result := not (Int64(QWord(not v) shr n));
end;

function CxeFail(const why: AnsiString): Boolean;
begin
  if PxxDbgEnabled('cxe.fail') then WriteLn(StdErr, '[cxe.fail] depth ', CxeDepth, ': ', why);
  if CxeWhy = '' then CxeWhy := why;
  Result := False;
end;

{ ---- names ---- }

{ a name sema has not resolved, in a template argument or a pattern
  evaluated under the template context: a non-type template parameter
  (unqualified), or a member of the class its qualifier names (Q::value,
  Q dependent and substituted, or a scope); -1 }
var
  CxeScope: Integer = -1;   { where an unbound name in a pattern's initializer is looked up }

{ name looked up from scope outwards, a class scope's bases searched too }
function CxeLookupWithBases(scope: Integer; const name: AnsiString): Integer;
var s: Integer;
begin
  Result := -1;
  s := scope;
  while s >= 0 do
  begin
    Result := CtLookupHere(s, name);
    if Result >= 0 then Exit;
    if (CtSKind[s] = cskClass) and (CtSOwner[s] >= 0) then
    begin
      Result := CxtMemberDecl(CtSOwner[s], name);
      if Result >= 0 then Exit;
    end;
    s := CtSParent[s];
  end;
end;

{ a template-id with an alignof argument that should have folded and did
  not (its type incomplete). Its class
  would be made as if the value were 0. llvm's PointerLikeTypeTraits<T *>
  has NumLowBitsAvailable = ConstantLog2<alignof (T)>::value; over a class
  not complete yet (Evaluator::MutableAggregate, behind a PointerUnion)
  alignof fails, ConstantLog2<0> was made, and as its base names itself
  (integral_constant<size_t, ConstantLog2<0 / 2>::value + 1>) the
  compiler recursed until its stack overflowed, checking a static_assert
  (WholeProgramDevirt.cpp and every unit including Evaluator.h).
  bug-cxx17-llvm-wholeprogramdevirt-compiler-recurses-without-end }
var CxeAssertCheckN: Integer = 0;   { CxsCheckTopAsserts running: only there is this refused }

function CxeUnfoldedValueArg(t: Integer): Boolean;
var u, i, a: Integer;
begin
  Result := False;
  { while instances are made the argument has folded to 0 all along and
    nothing loops (SmallVector's default N, through sizeof (MutableValue),
    needs that instance; refusing it failed SmallVector.h); only the
    static_assert check, at the end, recursed without end }
  if CxeAssertCheckN = 0 then Exit;
  u := CtUnqual(t);
  if (u < 0) or (CtTKind[u] <> ctkSpecial) or (CtTList[u] < 0) then Exit;
  for i := 0 to CtListLen(CtTList[u]) - 1 do
  begin
    a := CtListAt(CtTList[u], i);
    { an alignof only: other arguments fold later (a sizeof in
      SmallVector's default N did, so refusing it failed SmallVector.h);
      an alignof of a type the context has bound does not, as its type is
      incomplete (alignof (T), T known) }
    if (CtAKind[a] = 2) and (CtADecl[a] < 0) and (CtANode[a] >= 0) and
       (CtNKind[CtANode[a]] = cnkAlignof) and
       (not CxeNodeNamesParams(CtANode[a], 0) or CxeCtxArgsKnown) then
    begin
      Result := True;
      Exit;
    end;
  end;
end;

{ the parser's lookup from scope sc, which follows using-directives }
function CxeLookupDirectives(sc: Integer; const name: AnsiString): Integer;
var save: Boolean;
begin
  Result := -1;
  if sc < 0 then Exit;
  save := CpWantTypeOrNs;
  CpWantTypeOrNs := False;
  Result := CpLookupFrom(sc, name);
  CpWantTypeOrNs := save;
end;

function CxeTemplateName(n: Integer): Integer;
var p, c: Integer;
begin
  Result := -1;
  if CtNQual[n] = -1 then begin
    p := CxtValueParamNamed(CtNStr[n]);
    if p >= 0 then Result := p
    else if CxeScope >= 0 then Result := CtLookup(CxeScope, CtNStr[n])
    { a body being instantiated: a constexpr local of the pattern, its
      initializer evaluated under the arguments (impl<c>::go with
      constexpr bool c = sizeof(T) > 2) }
    else if (CxiInBody > 0) and (CxiCurScope >= 0) then Result := CtLookup(CxiCurScope, CtNStr[n]);
    if (Result < 0) and (CxtFoldScope >= 0) then Result := CtLookup(CxtFoldScope, CtNStr[n]);
    { a class template's own static member as a template argument
      (_Base_manager's integral_constant<bool, __stored_locally>) }
    if (Result < 0) and (CxtCtxScope >= 0) then Result := CtLookup(CxtCtxScope, CtNStr[n]);
    { a template argument in a function declarator, folded while the
      declarator is parsed, before sema binds the name: the scope the
      parser saw it in. `std::array<uint32_t, HASH_LENGTH / 4>` (an
      enumerator of the class) failed to fold there, the parameter took an
      array instance whose _Nm was 0, and llvm SHA1::final's
      HashResult[i] asserted (SupportTests HashBuilderTest/3../8, 72
      tests) }
    if (Result < 0) and (CtNScope[n] >= 0) then Result := CtLookup(CtNScope[n], CtNStr[n]);
    if (Result < 0) and (CxtArgNodeScope >= 0) then Result := CtLookup(CxtArgNodeScope, CtNStr[n]);
    { a member of a base class of an enclosing class: llvm
      PointerSumTypeTest's TEST_F bodies (classes derived from the fixture)
      name the fixture's enumerators, `a.is<Int1> ()`. Not found, every
      is<N> folded N to 0 and was is<Float> }
    if (Result < 0) and (CtNScope[n] >= 0) then Result := CxeLookupWithBases(CtNScope[n], CtNStr[n]);
    if (Result < 0) and (CxtArgNodeScope >= 0) then Result := CxeLookupWithBases(CxtArgNodeScope, CtNStr[n]);
    { a name a using-directive brings in: `using namespace std; template
      <class T, enable_if_t<is_arithmetic_v<T>, int> = 0>`. Not found, the
      argument folded to 0, or the constraint held for every T
      bug-cxx17-a-template-argument-does-not-see-through-a-using-directive }
    if Result < 0 then Result := CxeLookupDirectives(CtNScope[n], CtNStr[n]);
    if Result < 0 then Result := CxeLookupDirectives(CxtArgNodeScope, CtNStr[n]);
    if Result < 0 then Result := CxeLookupDirectives(CxtCtxScope, CtNStr[n]);
    if Result < 0 then Result := CxeLookupDirectives(CxeScope, CtNStr[n]);
    if (Result < 0) and (CxiInBody > 0) then Result := CxeLookupDirectives(CxiCurScope, CtNStr[n]);
    Exit;
  end;
  c := -1;
  { a dependent qualifier that turns out an enumeration (`En::Last`, En
    an enum: llvm EnumeratedArray's `Enumeration LargestEnum =
    Enumeration::Last`): the enumerator, found in the enum's scope }
  if (CtNType2[n] >= 0) and ((CtNQual[n] = -2) or CxtDependent(CtNType2[n])) then begin
    p := CtUnqual(CxtSubstType(CtNType2[n]));
    if (p >= 0) and (CtTKind[p] = ctkEnum) and (CtTDecl[p] >= 0) then begin
      if CtDInner[CtTDecl[p]] >= 0 then Result := CtLookupHere(CtDInner[CtTDecl[p]], CtNStr[n]);
      Exit;
    end;
  end;
  if (CtNType2[n] >= 0) and CxeUnfoldedValueArg(CxtSubstType(CtNType2[n])) then
  begin
    CxeFail('a template argument that does not fold');
    Result := -1;
    Exit;
  end;
  if CtNQual[n] = -2 then c := CxtClassOf(CxtSubstType(CtNType2[n]))
  { qualified by a specialization (bc<true>::value, as the parser leaves it
    in a default argument): the instance's member, not the primary's }
  else if (CtNType2[n] >= 0) and (CxtClassOf(CxtSubstType(CtNType2[n])) >= 0) then
    c := CxtClassOf(CxtSubstType(CtNType2[n]))
  else if (CtSKind[CtNQual[n]] = cskClass) and (CtSOwner[CtNQual[n]] >= 0) then c := CtSOwner[CtNQual[n]]
  else begin Result := CtLookupHere(CtNQual[n], CtNStr[n]); Exit; end;
  if c >= 0 then Result := CxtMemberDecl(c, CtNStr[n]);
end;

{ enumerator values, computed on demand: the initializer's value (for a
  class template instance's enumerator: the pattern's, under the
  instance's arguments), else one more than the previous enumerator of the
  same enum, else 0. Sema's numbering (CtDIVal) may not have run yet when
  a template argument folds, and an instance's enumerators have no body. }
var
  CxeEnumMemo: array of Int64;
  CxeEnumHas: array of Boolean;

{ an enumerator of a template's pattern (not an instance's): its value is
  the one under the arguments in context, so it is not remembered.
  basic_string's `enum { _S_local_capacity = 15 / sizeof(_CharT) }`,
  folded first under wchar_t, kept 3, and every std::string after
  <unordered_map> had a 4-byte _M_local_buf: 24 bytes, g++'s 32 }
function CxeEnumInPattern(d: Integer): Boolean;
var s, k: Integer;
begin
  Result := False;
  if (CtDFlags[d] and cdfInstantiated) <> 0 then Exit;
  s := CtDScope[d]; k := 0;
  while (s >= 0) and (k < 64) do begin
    if CtSKind[s] = cskTemplate then begin Result := True; Exit; end;
    s := CtSParent[s]; Inc(k);
  end;
end;

function CxeEnumerator(d: Integer; var v: Int64): Boolean;
var p, e, prev, pushed, i, old, sc, sInBody, sBase: Integer;
begin
  if d < Length(CxeEnumHas) then
    if CxeEnumHas[d] then begin v := CxeEnumMemo[d]; Result := True; Exit; end;
  p := d;
  pushed := 0;
  if ((CtDFlags[d] and cdfInstantiated) <> 0) and (CtDPattern[d] >= 0) and (CtDKind[CtDPattern[d]] = cdkEnumerator) then begin
    p := CtDPattern[d];
    if CtDBody[p] >= 0 then pushed := CxtPushEnclosing(CtDScope[d]);
  end;
  if CtDBody[p] >= 0 then begin
    sc := CxeScope;
    CxeScope := CtDScope[p];
    { a class instance's enumerator is no part of the body being
      instantiated, as for a static member's initializer (CxeVar): `enum
      { Value = sizeof (check<R> (0)) == 1 }` typed in the function body
      that named the class found no check (llvm PassManagerInternal.h:176,
      ResultHasInvalidateMethod as AnalysisResultModel's default argument
      inside a function template) }
    sInBody := CxiInBody; sBase := CxiBaseScope;
    if pushed > 0 then begin
      if sInBody > 0 then Inc(CxiInBodyHeld);
      CxiInBody := 0; CxiBaseScope := -1;
    end;
    Result := CxeEval(CtDBody[p], v);
    if pushed > 0 then begin
      CxiInBody := sInBody; CxiBaseScope := sBase;
      if sInBody > 0 then Dec(CxiInBodyHeld);
    end;
    CxeScope := sc;
    while pushed > 0 do begin CxtPopCtx; pushed := pushed - 1; end;
  end else if CtDTarget[d] < 0 then begin
    { not tied to an enum (made by hand): the value sema gave it }
    v := CtDIVal[d]; Result := True;
  end else begin
    prev := -1;
    e := -1;
    if CtDScope[d] >= 0 then e := CtSFirst[CtDScope[d]];
    while (e >= 0) and (e <> d) do begin
      if (CtDKind[e] = cdkEnumerator) and (CtDTarget[e] = CtDTarget[d]) then prev := e;
      e := CtDNextInScope[e];
    end;
    if prev < 0 then begin v := 0; Result := True; end
    else begin
      Result := CxeEnumerator(prev, v);
      if Result then v := v + 1;
    end;
  end;
  if Result and not CxeEnumInPattern(d) then begin
    if d >= Length(CxeEnumHas) then begin
      old := Length(CxeEnumHas);
      SetLength(CxeEnumHas, d + d div 2 + 1024); SetLength(CxeEnumMemo, d + d div 2 + 1024);
      for i := old to Length(CxeEnumHas) - 1 do CxeEnumHas[i] := False;
    end;
    CxeEnumHas[d] := True; CxeEnumMemo[d] := v;
  end;
end;

{ variable template d's arguments l with a trailing parameter pack's
  arguments gathered into one pack argument, as the specialization binds
  them (std::__and_v<_Bn...>) }
function CxeVarTmplArgs(d, l: Integer): Integer;
var params, i, k, np: Integer; pk: Integer;
begin
  Result := l;
  params := CxtParams(d);
  np := CtListLen(params);
  if (np = 0) or ((CtDFlags[CtListAt(params, np - 1)] and cdfPack) = 0) then Exit;
  if (CtListLen(l) = np) and (CtAKind[CtListAt(l, np - 1)] = 4) then Exit;
  if CtListLen(l) < np - 1 then Exit;
  pk := CtList(CtListLen(l) - (np - 1));
  for k := np - 1 to CtListLen(l) - 1 do CtListSet(pk, k - (np - 1), CtListAt(l, k));
  Result := CtList(np);
  for i := 0 to np - 2 do CtListSet(Result, i, CtListAt(l, i));
  CtListSet(Result, np - 1, CtArg(4, pk, -1, -1, 0));
end;

{ CxtArgEntity: the function, or the variable whose address, a non-type
  template argument names }
function CxsTmplFunc(d: Integer): Integer; forward;   { cxx_sema.inc }
function CxsResolveArgTypes(l: Integer): Integer; forward;   { cxx_sema.inc }

function CxeArgEntity(e: Integer): Integer;
var n, d, t, targs: Integer; addr, sf: Boolean;
begin
  Result := -1;
  n := e; addr := False;
  if (n >= 0) and (CtNKind[n] = cnkUnary) and (CtNOp[n] = '&') then begin n := CtNA[n]; addr := True; end;
  if (n < 0) or (CtNKind[n] <> cnkName) then Exit;
  d := CtNDecl[n];
  if d < 0 then d := CxeTemplateName(n);
  if (d < 0) and (CtNQual[n] = -1) then d := CpLookup(CtNStr[n]);
  while (d >= 0) and (CtDKind[d] = cdkUsing) and (CtDTarget[d] >= 0) do d := CtDTarget[d];
  { a function template's specialization named with its arguments
    (`VariadicFunction<R, A, sumT<char, int>>`, clang's
    makeDynCastAllOfComposite<T, U> in VariadicDynCastAllOfMatcher): that
    instance. Unresolved it was keyed by its node, every spelling an
    instance of its own (no viable f for a VariadicFunction<...> &), and
    Func stayed unbound in the body }
  if (d >= 0) and (CtDKind[d] = cdkTemplate) and (CtNTArgs[n] >= 0) and not CxtIsVarTemplate(d) then
  begin
    t := CxsTmplFunc(d);
    { not a non-static member (whose address is a pointer to member) }
    if (t >= 0) and not ((CtDScope[t] >= 0) and (CtSKind[CtDScope[t]] = cskClass) and
                         ((CtDFlags[t] and cdfStatic) = 0)) and
       (CtListLen(CtNTArgs[n]) = CtListLen(CxtParams(d))) then
    begin
      { under bindings (sumT<T, U> in a base of Dyn<T, U>) its arguments
        substituted first }
      sf := CxtSubstFailed;
      CxtSubstFailed := False;
      if CxtCtxN > 0 then targs := CxtSubstArgs(CtNTArgs[n])
      else if CxsNodeDependent(n, 0) then targs := -1
      else targs := CtNTArgs[n];
      if (targs >= 0) and not CxtSubstFailed and not CxtArgsDependent(targs) then
      begin
        t := CxtSpecialize(d, CxsResolveArgTypes(targs));
        if (t >= 0) and (CtDKind[t] = cdkFunc) then d := t;
      end;
      CxtSubstFailed := sf;
    end;
  end;
  if d < 0 then Exit;
  { a constexpr pointer to a function or a member function named bare:
    the function its initializer names (llvm SandboxIR's `constexpr
    BasicBlock *(PHINode::*GetIncomingBlockFn) (unsigned) const =
    &PHINode::getIncomingBlock;` as GenericSetterWithIdx's argument, the
    `&` of an overloaded name, which the evaluator refused) }
  if not addr and (CtDKind[d] = cdkVar) and ((CtDFlags[d] and cdfConstexpr) <> 0) and
     (CtDType[d] >= 0) and (CtDBody[d] >= 0) and (CtDBody[d] <> e) and
     ((CtTKind[CtUnqual(CtDType[d])] = ctkMemPtr) or
      ((CtTKind[CtUnqual(CtDType[d])] = ctkPtr) and (CtTSub[CtUnqual(CtDType[d])] >= 0) and
       (CtTKind[CtTSub[CtUnqual(CtDType[d])]] = ctkFunc))) then
  begin
    Result := CxeArgEntity(CtDBody[d]);
    if (Result >= 0) and (CtDKind[Result] = cdkFunc) then Exit;
    Result := -1;
  end;
  if (CtDKind[d] = cdkFunc) or (((CtDKind[d] = cdkVar) or (CtDKind[d] = cdkField)) and addr) then Result := d
  { a variable named bare that cannot be a value (a class object, which a
    C++17 non-type parameter of class type does not take, or a variable
    that is not const): only a reference parameter takes it (llvm
    APFloat.cpp's `template <const fltSemantics &S>` given semIEEEdouble).
    Before, it was an IntLit 0 and S.minExponent read member 0 of 0 }
  else if (CtDKind[d] = cdkVar) and (CtDType[d] >= 0) and
          ((CtTKind[CtUnqual(CtNonRef(CtDType[d]))] in [ctkClass, ctkSpecial]) or
           (((CtDFlags[d] and cdfConstexpr) = 0) and ((CtTCv[CtDType[d]] and CtCvConst) = 0) and
            (CtTKind[CtDType[d]] <> ctkArray))) then Result := d;
end;

{ does expression n contain a fold expression (a few levels deep) }
function CxeHasFold(n, depth: Integer): Boolean;
var k: Integer;
begin
  Result := False;
  if (n < 0) or (depth > 6) then Exit;
  if CtNKind[n] = cnkFold then begin Result := True; Exit; end;
  if CxeHasFold(CtNA[n], depth + 1) or CxeHasFold(CtNB[n], depth + 1) then begin Result := True; Exit; end;
  k := CtNKid[n];
  while k >= 0 do begin
    if CxeHasFold(k, depth + 1) then begin Result := True; Exit; end;
    k := CtNNext[k];
  end;
end;

{ does class c declare a conversion function (`operator value_type`),
  itself or in a base? A trait deriving from std::true_type has its
  conversion in integral_constant (fmt's is_back_insert_iterator<It> ()) }
function CxeHasConversion0(c, depth: Integer): Boolean;
var m, bl, q: Integer;
begin
  Result := False;
  if (c < 0) or (depth > 16) or (CtDInner[c] < 0) then Exit;
  m := CtSFirst[CtDInner[c]];
  while m >= 0 do begin
    if ((CtDKind[m] = cdkFunc) and ((CtDFlags[m] and cdfConv) <> 0)) or
       ((CtDKind[m] = cdkTemplate) and (CtDPattern[m] >= 0) and ((CtDFlags[CtDPattern[m]] and cdfConv) <> 0)) then begin
      Result := True; Exit;
    end;
    m := CtDNextInScope[m];
  end;
  bl := CtDBases[c];
  for q := 0 to CtListLen(bl) - 1 do
    if CxeHasConversion0(CxtClassOf(CtUnqual(CtBType[CtListAt(bl, q)])), depth + 1) then begin
      Result := True; Exit;
    end;
end;

function CxeHasConversion(c: Integer): Boolean;
begin
  Result := CxeHasConversion0(c, 0);
end;

{ v's initializer is about to be evaluated: false (and failed) when v's
  own initializer is already being evaluated, or they nest too deep }
{ does expression n name only resolved declarations that are not template
  parameters? An unfolded template argument evaluated by CxeName must be
  closed: one naming a parameter (resolved or not: SmallVectorStorage<T, N>
  written in SmallVector's pattern, N not yet bound to a declaration) is
  still dependent, and folding it in the instance's context gave the
  argument another parameter's value (llvm unittests/Support/Path.cpp:
  "`N` was not declared" at SmallVector.h:1112) }
function CxeArgClosed(n, depth: Integer): Boolean;
var k, d: Integer;
begin
  Result := True;
  if (n < 0) or (depth > 64) then Exit;
  if CtNKind[n] = cnkName then begin
    d := CtNDecl[n];
    if (d < 0) or (CtDKind[d] = cdkTValueParm) or (CtDKind[d] = cdkTTypeParm) or (CtDKind[d] = cdkTTmplParm) then begin
      Result := False; Exit;
    end;
  end;
  if not CxeArgClosed(CtNA[n], depth + 1) then begin Result := False; Exit; end;
  if not CxeArgClosed(CtNB[n], depth + 1) then begin Result := False; Exit; end;
  if not CxeArgClosed(CtNC[n], depth + 1) then begin Result := False; Exit; end;
  k := CtNKid[n];
  while k >= 0 do begin
    if not CxeArgClosed(k, depth + 1) then begin Result := False; Exit; end;
    k := CtNNext[k];
  end;
end;

function CxeInitEnter(v: Integer; cycles: Boolean = True): Boolean;
var i, inst, c: Integer;
begin
  Result := False;
  { a static member of a class template's pattern is evaluated under the
    bound arguments: the same declaration for another instance is not
    its own initializer (llvm CalculateSmallVectorDefaultInlinedElements<T>
    ::NumElementsThatFit needs sizeof (T), T holding a SmallVector<U>, whose
    default N is NumElementsThatFit for U; refused, N stayed unbound) }
  inst := -1;
  if (CtDScope[v] >= 0) and (CtSKind[CtDScope[v]] = cskClass) then begin
    c := CtSOwner[CtDScope[v]];
    if (c >= 0) and ((CtDFlags[c] and cdfInstantiated) = 0) then inst := CxtBoundInstance(c);
  end;
  { only a plain variable evaluated outside any template binding is
    refused when met again (doctest's `static const int v = consume (&v,
    ...)`). A variable template's initializer is evaluated with its
    arguments bound (CxtCtxN > 0) and is only depth-limited:
    is_trivially_copy_constructible_v<T> met again while T's class is being
    instantiated for the first evaluation ends on its own, and refused,
    std::optional's _M_construct had no viable overload (cmake
    cmCMakePresetsGraphReadJSONTestPresets) }
  if cycles and (CxtCtxN = 0) and (CtDPattern[v] < 0) and not CxtIsVarTemplate(v) then
    for i := 0 to CxeInitN - 1 do
      if (CxeInitStack[i] = v) and (CxeInitInst[i] = inst) then begin CxeFail(CtDName[v] + ' is used in its own initializer'); Exit; end;
  if CxeInitN >= CxeMaxDepth then begin CxeFail('constexpr initializers nested too deep: ' + CtDName[v]); Exit; end;
  if CxeInitN >= Length(CxeInitStack) then begin
    SetLength(CxeInitStack, CxeInitN * 2 + 16); SetLength(CxeInitInst, CxeInitN * 2 + 16);
  end;
  CxeInitStack[CxeInitN] := v;
  CxeInitInst[CxeInitN] := inst;
  Inc(CxeInitN);
  Result := True;
end;

{ ---- lvalues: a binding and a field path in it ---- }

function CxePathAdd(path, fld: Integer): Integer;
var i: Integer;
begin
  for i := 1 to CxePathN - 1 do
    if (CxePathUp[i] = path) and (CxePathFld[i] = fld) then begin Result := i; Exit; end;
  if CxePathN >= Length(CxePathUp) then begin
    SetLength(CxePathUp, CxePathN * 2 + 32); SetLength(CxePathFld, CxePathN * 2 + 32);
  end;
  Result := CxePathN; Inc(CxePathN);
  CxePathUp[Result] := path; CxePathFld[Result] := fld;
end;

{ v: the value at path in binding slot }
function CxeLvLoad(slot, path: Integer; var v: Int64): Boolean;
var o: Int64; id: Integer;
begin
  Result := False;
  if (slot < 0) or (slot >= CxeEnvN) or CxeEnvOpaque[slot] then Exit;
  if path = 0 then begin v := CxeEnvVal[slot]; Result := True; Exit; end;
  if not CxeLvLoad(slot, CxePathUp[path], o) or not CxeObjOf(o, id) then Exit;
  if CxePathFld[path] <= -2 then begin
    id := CxeObjFirst[id] - 2 - CxePathFld[path];
    if CxeObjOf(o, slot) and (id >= CxeObjFirst[slot]) and (id < CxeObjFirst[slot] + CxeObjCount[slot]) then begin
      Result := CxeFldKnown[id];
      if Result then v := CxeFldVal[id];
    end;
    Exit;
  end;
  Result := CxeObjField(id, CxePathFld[path], '', v);
end;

{ the declared type at path in binding slot }
function CxeLvType(slot, path: Integer): Integer;
begin
  Result := -1;
  if (path > 0) and (CxePathFld[path] <= -2) then begin
    Result := CxeLvType(slot, CxePathUp[path]);
    if (Result >= 0) and (CtTKind[Result] = ctkArray) then Result := CtUnqual(CtTSub[Result]) else Result := -1;
    Exit;
  end;
  if path > 0 then slot := CxePathFld[path] else slot := CxeEnvDecl[slot];
  if slot >= 0 then Result := CtDType[slot];
  if Result >= 0 then Result := CtUnqual(CtNonRef(CxtSubstType(Result)));
end;

{ the lvalue n denotes (n points to it when ptr), when that is a binding of
  the running evaluation or part of one. Evaluates nothing }
{ does evaluating n change something? (a call may) }
function CxeEffects(n: Integer): Boolean;
var k: Integer;
begin
  Result := False;
  if n < 0 then Exit;
  Result := (CtNKind[n] = cnkAssign) or (CtNKind[n] = cnkCall) or
            ((CtNKind[n] = cnkUnary) and ((CtNOp[n] = '++') or (CtNOp[n] = '--')));
  if Result or (CtNKind[n] = cnkLambda) then Exit;
  Result := CxeEffects(CtNA[n]) or CxeEffects(CtNB[n]) or CxeEffects(CtNC[n]);
  k := CtNKid[n];
  while (k >= 0) and not Result do begin Result := CxeEffects(k); k := CtNNext[k]; end;
end;

{ the place pointer expression n points at, n evaluated }
function CxeEvalPtr(n: Integer; var slot, path: Integer): Boolean;
var v: Int64;
begin
  Inc(CxeStrOk);
  Result := CxeEval(n, v);
  Dec(CxeStrOk);
  if not Result then Exit;
  Result := CxePtrAt(v, slot, path);
  { into a constant array or literal: the element, not to be stored to }
  if (not Result) and CxeStrOf(v, slot, path) and CxeStrChar(slot, path, v) then begin
    CxeEnvPush(-1, v);
    slot := CxeEnvN - 1; path := 0;
    CxeEnvNoStore[slot] := True;
    Result := True;
  end;
end;

{ the place k elements further, in the array or one past it }
function CxePtrMove(slot, path: Integer; k: Int64; var np: Integer): Boolean;
var i: Int64; o: Int64; id: Integer;
begin
  Result := False;
  if k = 0 then begin np := path; Result := True; Exit; end;
  if (path = 0) or (CxePathFld[path] > -2) then Exit;
  i := Int64(-2 - CxePathFld[path]) + k;
  if not CxeLvLoad(slot, CxePathUp[path], o) or not CxeObjOf(o, id) or (i < 0) or (i > CxeObjCount[id]) then Exit;
  np := CxePathAdd(CxePathUp[path], Integer(-2 - i));
  Result := True;
end;

{ p + k, k + p, p - k, p - q and the orderings of two pointers into one array }
function CxePtrBinary(const op: AnsiString; a, b: Int64; var v: Int64): Boolean;
var s1, p1, s2, p2, np: Integer; i, j: Int64;
begin
  Result := False;
  if CxePtrAt(a, s1, p1) and CxePtrAt(b, s2, p2) then begin
    if s1 <> s2 then Exit;
    if p1 = p2 then begin i := 0; j := 0; end
    else begin
      if (p1 = 0) or (p2 = 0) or (CxePathUp[p1] <> CxePathUp[p2]) or (CxePathFld[p1] > -2) or (CxePathFld[p2] > -2) then Exit;
      i := -2 - CxePathFld[p1]; j := -2 - CxePathFld[p2];
    end;
    Result := True;
    if op = '-' then v := i - j
    else if op = '<' then v := Ord(i < j)
    else if op = '>' then v := Ord(i > j)
    else if op = '<=' then v := Ord(i <= j)
    else if op = '>=' then v := Ord(i >= j)
    else Result := False;
    Exit;
  end;
  if (op = '+') and CxePtrAt(b, s1, p1) then b := a
  else if not ((op = '+') or (op = '-')) or CxeIsPtr(b) or not CxePtrAt(a, s1, p1) then Exit;
  if op = '-' then b := -b;
  if not CxePtrMove(s1, p1, b, np) then Exit;
  v := CxeMakePtr(s1, np);
  Result := True;
end;

{ the caller evaluates the lvalue once and for all, so it may have effects
  (`*p++ = x`); elsewhere the same node is evaluated again }
var CxeLvOnce: Boolean = False;
    { the lowest binding stored to: did a failed attempt change anything it
      did not make itself? An object's constructor assigning to its fields
      does not count (`*o` of a constexpr std::optional) }
    CxeWriteLow: Integer = MaxInt;
    CxeWantRef: Boolean = False;   { the caller of CxeCall takes the reference a call returns }
    CxeRetRef: Boolean = False;    { the function being run returns a reference }

function CxeLvOf(n: Integer; ptr: Boolean; var slot, path: Integer): Boolean; forward;
function CxeCall(n: Integer; var v: Int64): Boolean; forward;
function CxeGivePlace(e: Integer; ptr: Boolean; var slot: Integer): Boolean; forward;
function CxeAddrPlace(e: Integer; var slot, path: Integer): Boolean; forward;

{ where n is, n evaluated once: 1 = there, 0 = no place, nothing happened,
  -1 = no place but something was stored (evaluating n again is wrong) }
function CxePlace(n: Integer; ptr: Boolean; var slot, path: Integer): Integer;
var w, e: Integer;
begin
  w := CxeWriteLow; e := CxeEnvN;
  CxeWriteLow := MaxInt;
  CxeLvOnce := True;
  if CxeLvOf(n, ptr, slot, path) then Result := 1
  else if CxeWriteLow < e then begin Result := -1; CxeFail('an lvalue with effects that is no known place'); end
  else Result := 0;
  CxeLvOnce := False;
  if w < CxeWriteLow then CxeWriteLow := w;
end;

{ argument a, evaluated once where that matters: 1 = its place and value are
  known, 0 = the value is still to evaluate (slot -1: no place), -1 = error }
function CxeArgPlace(a: Integer; var slot, path: Integer; var v: Int64): Integer;
begin
  Result := 0;
  if not CxeEffects(a) then begin
    if not CxeLvOf(a, False, slot, path) then slot := -1
    else if CxeLvLoad(slot, path, v) then Result := 1;
    Exit;
  end;
  if CtNCat[a] in [ccLvalue, ccXvalue] then begin
    Result := CxePlace(a, False, slot, path);
    if (Result < 0) or ((Result = 1) and CxeLvLoad(slot, path, v)) then Exit;
    Result := 0;
  end;
  slot := -1;
end;

{ does field m have a default member initializer? A class template
  instance's is made from the pattern's when first asked for }
function CxeHasInit(m: Integer): Boolean;
begin
  if (CtDBody[m] < 0) and (CtDKind[m] = cdkField) and (CtDPattern[m] >= 0) and (CtDBody[CtDPattern[m]] >= 0) then
    CxtInstantiateFunc(m);
  Result := CtDBody[m] >= 0;
end;

{ v as bit-field m holds it }
function CxeBitWrap(v: Int64; m: Integer): Int64;
var w: Int64; bits: Integer; sg: Boolean;
begin
  Result := v;
  if (m < 0) or (CtDKind[m] <> cdkField) or (CtDTarget[m] < 0) or (CtDType[m] < 0) then Exit;
  if not CxeIntInfo(CtUnqual(CxtSubstType(CtDType[m])), bits, sg) or not CxeEval(CtDTarget[m], w) then Exit;
  if (w <= 0) or (w >= bits) or (bits = 1) then Exit;
  Result := Int64(QWord(v) and ((QWord(1) shl w) - 1));
  if sg and ((QWord(Result) shr (w - 1)) and 1 = 1) then Result := Int64(QWord(Result) or not ((QWord(1) shl w) - 1));
end;

function CxeIsArrayT(t: Integer): Boolean;
begin
  Result := t >= 0;
  if Result then begin t := CtUnqual(CtNonRef(CxtSubstType(t))); Result := (t >= 0) and (CtTKind[t] = ctkArray); end;
end;

function CxeLvOf(n: Integer; ptr: Boolean; var slot, path: Integer): Boolean;
var d, a, b, id, i: Integer; v: Int64; once: Boolean;
begin
  Result := False;
  once := CxeLvOnce;
  CxeLvOnce := False;
  if n < 0 then Exit;
  if ptr and (CtNKind[n] in [cnkName, cnkBinary, cnkCall, cnkMember, cnkUnary, cnkCond, cnkIndex, cnkAssign]) and
     not ((CtNKind[n] = cnkUnary) and (CtNOp[n] = '&')) then begin
    if once or not CxeEffects(n) then Result := CxeEvalPtr(n, slot, path);
    Exit;
  end;
  if (CtNKind[n] = cnkIndex) and not ptr then begin
    if (CtNDecl[n] >= 0) or (not once and CxeEffects(n)) then Exit;
    b := CtNA[n];
    while (b >= 0) and (CtNKind[b] = cnkCast) and (CtNA[b] >= 0) do b := CtNA[b];
    if (b >= 0) and CxeIsArrayT(CtNType[b]) then begin
      if not CxeLvOf(b, False, slot, path) or not CxeLvLoad(slot, path, v) or not CxeObjOf(v, id) then Exit;
      if not CxeEval(CtNB[n], v) or (v < 0) or (v >= CxeObjCount[id]) then Exit;
      path := CxePathAdd(path, Integer(-2 - v));
      Result := True;
      Exit;
    end;
    if not CxeEvalPtr(CtNA[n], slot, path) or not CxeEval(CtNB[n], v) then Exit;
    Result := CxePtrMove(slot, path, v, path);
    Exit;
  end;
  { an array where a pointer is wanted: its first element }
  if ptr and (CtNKind[n] = cnkCast) and (CtNA[n] >= 0) and CxeIsArrayT(CtNType[CtNA[n]]) then begin
    CxeLvOnce := once;
    Result := CxeLvOf(CtNA[n], False, slot, path) and CxeLvLoad(slot, path, v) and CxeObjOf(v, id);
    if Result then path := CxePathAdd(path, -2);
    Exit;
  end;
  if (CtNKind[n] = cnkCall) and not ptr then begin
    if not once or not (CtNCat[n] in [ccLvalue, ccXvalue]) then Exit;
    CxeWantRef := True;
    Inc(CxeObjOk); Inc(CxeStrOk); Inc(CxeFltOk);
    Result := CxeCall(n, v) and CxeRefOf(v, slot, path);
    Dec(CxeObjOk); Dec(CxeStrOk); Dec(CxeFltOk);
    CxeWantRef := False;
    Exit;
  end;
  if (CtNKind[n] = cnkCond) and not ptr then begin
    if not (CtNCat[n] in [ccLvalue, ccXvalue]) or (not once and CxeEffects(n)) or not CxeEval(CtNA[n], v) then Exit;
    CxeLvOnce := once;
    if CxeTruth(v) then Result := CxeLvOf(CtNB[n], False, slot, path) else Result := CxeLvOf(CtNC[n], False, slot, path);
    CxeLvOnce := False;
    Exit;
  end;
  CxeLvOnce := once;
  case CtNKind[n] of
    cnkThis:
      if ptr and (CxeThisSlot >= 0) then begin slot := CxeThisSlot; path := CxeThisPath; Result := True; end;
    cnkUnary:
      if CtNDecl[n] < 0 then begin
        if ptr and (CtNOp[n] = '&') then Result := CxeLvOf(CtNA[n], False, slot, path)
        else if (not ptr) and (CtNOp[n] = '*') then Result := CxeLvOf(CtNA[n], True, slot, path);
      end;
    cnkCast:
      { the same type, or a class and its base (whose fields keep their
        decls); any other cast makes a new value }
      if (CtNA[n] >= 0) and (CtNType[n] >= 0) and (CtNType[CtNA[n]] >= 0) then begin
        a := CtUnqual(CtNonRef(CtNType[n])); b := CtUnqual(CtNonRef(CtNType[CtNA[n]]));
        if ptr then begin
          if (CtTKind[a] <> ctkPtr) or (CtTKind[b] <> ctkPtr) then Exit;
          a := CtUnqual(CtTSub[a]); b := CtUnqual(CtTSub[b]);
        end;
        if (a = b) or ((CtTKind[a] = ctkClass) and (CtTKind[b] = ctkClass)) or
           ((CtTKind[a] = ctkArray) and (CtTKind[b] = ctkArray)) then
          Result := CxeLvOf(CtNA[n], ptr, slot, path);
      end;
    cnkMember: begin
      d := CtNDecl[n];
      if not CxeLvOf(CtNA[n], CtNIVal[n] = 1, slot, path) then begin
        { a reference member of an object that is no binding (`C (t).add (6)`
          with `r += k` in it): what it refers to is }
        if (not ptr) and (d >= 0) and (CtDKind[d] = cdkField) and (CtDType[d] >= 0) and CtIsRef(CtDType[d]) then
          Result := CxeObjValue(CtNA[n], CtNIVal[n] = 1, id) and CxeObjRaw(id, d, v) and CxeRefOf(v, slot, path);
        Exit;
      end;
      if ptr then Exit;
      if d < 0 then begin
        { a body sema never analysed: the field of that name }
        if not CxeLvLoad(slot, path, v) or not CxeObjOf(v, id) then Exit;
        for i := CxeObjFirst[id] to CxeObjFirst[id] + CxeObjCount[id] - 1 do
          if CtDName[CxeFldDecl[i]] = CtNStr[n] then d := CxeFldDecl[i];
        if d < 0 then Exit;
      end;
      if (CtDKind[d] <> cdkField) or ((CtDFlags[d] and cdfStatic) <> 0) or (CtDType[d] < 0) then Exit;
      if CtIsRef(CtDType[d]) then begin
        Result := CxeLvLoad(slot, path, v) and CxeObjOf(v, id) and CxeObjRaw(id, d, v) and CxeRefOf(v, slot, path);
        Exit;
      end;
      path := CxePathAdd(path, d);
      Result := True;
    end;
    cnkName:
      if not ptr then begin
        d := CtNDecl[n];
        if (d < 0) and (CtNQual[n] = -1) and (CxeDepth > 0) then d := CxeEnvNamed(CtNStr[n]);
        if d < 0 then Exit;
        while (CtDKind[d] = cdkUsing) and (CtDTarget[d] >= 0) do d := CtDTarget[d];
        if CtDKind[d] = cdkField then begin
          if ((CtDFlags[d] and cdfStatic) <> 0) or (CtDType[d] < 0) then Exit;
          if CtIsRef(CtDType[d]) then begin
            { also of an object that is no binding: what it refers to is }
            if CxeThisSlot >= 0 then Result := CxeLvLoad(CxeThisSlot, CxeThisPath, v) and CxeObjOf(v, id)
            else begin id := CxeThisObj; Result := id >= 0; end;
            Result := Result and CxeObjRaw(id, d, v) and CxeRefOf(v, slot, path);
            Exit;
          end;
          if CxeThisSlot < 0 then Exit;
          slot := CxeThisSlot; path := CxePathAdd(CxeThisPath, d);
          Result := True;
          Exit;
        end;
        i := CxeEnvFind(d);
        if i < 0 then Exit;
        if CxeEnvRef[i] >= 0 then begin slot := CxeEnvRef[i]; path := CxeEnvPath[i]; end
        else begin slot := i; path := 0; end;
        Result := True;
      end;
  end;
  CxeLvOnce := False;
end;

{ store v at path in binding slot. Objects are never changed in place (a
  copy shares them): each one on the path is made anew }
function CxeLvStore(slot, path: Integer; v: Int64): Boolean;
var o: Int64; id, i, nw, f: Integer; un, found: Boolean;
begin
  Result := False;
  if CxeEnvNoStore[slot] or CxeEnvOpaque[slot] then begin Result := CxeFail('a store through an unknown reference'); Exit; end;
  if CxeObjOf(v, id) or CxeIsRefVal(v) or CxeAnyPtr(v) then
  else if CxeLvType(slot, path) >= 0 then v := CxeWrap(v, CxeLvType(slot, path));
  if slot < CxeWriteLow then CxeWriteLow := slot;
  if path > 0 then v := CxeBitWrap(v, CxePathFld[path]);
  CxeEnvMut[slot] := True;
  if path = 0 then begin CxeEnvVal[slot] := v; Result := True; Exit; end;
  if not CxeLvLoad(slot, CxePathUp[path], o) or not CxeObjOf(o, id) then begin Result := CxeFail('an assignment to a field of an unknown object'); Exit; end;
  f := CxePathFld[path];
  un := (f >= 0) and (CtDScope[f] >= 0) and (CtSOwner[CtDScope[f]] >= 0) and (CtDKind[CtSOwner[CtDScope[f]]] = cdkUnion);
  { each store makes a new object: a large table filled many times over }
  if CxeFldN > 20000000 then begin Result := CxeFail('a constant evaluation that writes too much'); Exit; end;
  if CxeFldN + CxeObjCount[id] > Length(CxeFldDecl) then begin
    SetLength(CxeFldDecl, (CxeFldN + CxeObjCount[id]) * 2); SetLength(CxeFldVal, (CxeFldN + CxeObjCount[id]) * 2);
    SetLength(CxeFldKnown, (CxeFldN + CxeObjCount[id]) * 2);
  end;
  if CxeObjN >= Length(CxeObjFirst) then begin
    SetLength(CxeObjFirst, CxeObjN * 2 + 32); SetLength(CxeObjCount, CxeObjN * 2 + 32);
  end;
  nw := CxeObjN; Inc(CxeObjN);
  CxeObjFirst[nw] := CxeFldN; CxeObjCount[nw] := CxeObjCount[id];
  found := False;
  for i := CxeObjFirst[id] to CxeObjFirst[id] + CxeObjCount[id] - 1 do begin
    CxeFldDecl[CxeFldN] := CxeFldDecl[i]; CxeFldVal[CxeFldN] := CxeFldVal[i];
    { a union's other members are no longer the active one }
    CxeFldKnown[CxeFldN] := CxeFldKnown[i] and not (un and (CtDScope[CxeFldDecl[i]] = CtDScope[f]));
    if CxeFldDecl[i] = f then begin CxeFldVal[CxeFldN] := v; CxeFldKnown[CxeFldN] := True; found := True; end;
    Inc(CxeFldN);
  end;
  if not found then begin Result := CxeFail('an assignment to a field the object does not have'); Exit; end;
  Result := CxeLvStore(slot, CxePathUp[path], CxeObjTagged(nw));
end;

{ bind reference slot k to the lvalue initializer n denotes. A reference
  that needs a conversion has a temporary of its own; one to something
  that is not a binding (what a call returned, an element) keeps the value
  read now, and can't be stored through }
procedure CxeBindRef(k, slot, path, t: Integer; known: Boolean; n: Integer);
var lt: Integer;
begin
  if (t < 0) or not (CtTKind[CtUnqual(t)] in [ctkLRef, ctkRRef]) then Exit;
  if known then begin
    lt := CxeLvType(slot, path);
    t := CtUnqual(CtNonRef(t));
    if (lt >= 0) and ((lt = t) or ((CtTKind[lt] = ctkClass) and (CtTKind[t] = ctkClass)) or
       ((CtTKind[lt] = ctkArray) and (CtTKind[t] = ctkArray))) then begin
      CxeEnvRef[k] := slot; CxeEnvPath[k] := path;
    end;
  end
  else if (n < 0) or not (CtNKind[n] in [cnkIntLit, cnkCharLit, cnkBoolLit, cnkConstruct, cnkInitList, cnkBinary]) then
    CxeEnvNoStore[k] := True;
end;

{ the object `this` points at now }
function CxeThisNow(var id: Integer): Boolean;
var v: Int64;
begin
  if CxeThisSlot >= 0 then begin
    Result := CxeLvLoad(CxeThisSlot, CxeThisPath, v) and CxeObjOf(v, id);
    if Result or CxeEnvMut[CxeThisSlot] then Exit;
  end;
  id := CxeThisObj;
  Result := id >= 0;
end;

function CxeName(n: Integer; var v: Int64): Boolean;
var d, k, a, bits, pushed, sInBody, sBase, pc, ic: Integer; sg: Boolean; ws: AnsiString;
begin
  Result := False;
  d := CtNDecl[n];
  if (d < 0) and (CtNQual[n] = -1) and (CxeDepth > 0) then d := CxeEnvNamed(CtNStr[n]);
  if d < 0 then d := CxeTemplateName(n);
  { an unqualified name bound to a function or template (fmt's namespace
    function template num_bits<T>()) where the class being worked in has a
    member of that name (float_traits's static num_bits): the member, class
    scope coming before the namespace ([basic.lookup.unqual]) }
  if (d >= 0) and (CtNQual[n] = -1) and ((CtDKind[d] = cdkTemplate) or (CtDKind[d] = cdkFunc)) and
     (CxtCtxScope >= 0) then begin
    k := CtLookupHere(CxtCtxScope, CtNStr[n]);
    if (k >= 0) and ((CtDKind[k] = cdkVar) or (CtDKind[k] = cdkEnumerator)) then d := k;
  end;
  { bound to the member of a class template itself, the qualifier naming an
    instance (`__limits::__max` in a body no one analysed yet, __limits a
    local alias of __int_traits<int>): the instance's }
  if (d >= 0) and (CtDKind[d] = cdkVar) and (CtNType2[n] >= 0) and (CtNQual[n] >= 0) and (CtDScope[d] >= 0) and
     (CtSKind[CtDScope[d]] = cskClass) and (CtSOwner[CtDScope[d]] >= 0) and
     ((CtDFlags[CtSOwner[CtDScope[d]]] and cdfInstantiated) = 0) then begin
    k := CxeTemplateName(n);
    if k >= 0 then d := k;
  end;
  if d < 0 then begin Result := CxeFail('an unresolved name: ' + CtNStr[n]); Exit; end;
  { a using-declaration names its target; using Base<T>::name, still
    dependent, the member of the base under the current arguments }
  while (d >= 0) and (CtDKind[d] = cdkUsing) do begin
    if CtDTarget[d] >= 0 then d := CtDTarget[d]
    else if (CtDType[d] >= 0) and (CtTKind[CtDType[d]] = ctkDependent) then begin
      a := CxtClassOf(CxtSubstType(CtTSub[CtDType[d]]));
      if a < 0 then begin Result := CxeFail('a dependent using-declaration: ' + CtDName[d]); Exit; end;
      d := CxtMemberDecl(a, CtDName[d]);
    end else begin Result := CxeFail('an unresolved using-declaration: ' + CtDName[d]); Exit; end;
  end;
  if d < 0 then begin Result := CxeFail('an unresolved name: ' + CtNStr[n]); Exit; end;
  if (CtDKind[d] = cdkField) and CxeThisNow(k) and CxeObjField(k, d, '', v) then begin Result := True; Exit; end;
  if (CtDKind[d] = cdkField) and ((CtDFlags[d] and cdfStatic) = 0) and (CxeThisSlot >= 0) and CxeEnvMut[CxeThisSlot] then begin
    Result := CxeFail('a member whose value is not a constant: ' + CtNStr[n]); Exit;
  end;
  { a variable template-id (isi<U>, std::__and_v<_Cond...> in a template
    argument under substitution): the specialization's initializer }
  { a name already bound to a variable template's specialization (the
    instantiation of a body rebinds `can<V, T>` to can<nm, nm> before its
    initializer is instantiated: libstdc++'s std::find, if constexpr
    (__can_use_memchr_for_find<_ValT, _Tp>)): the template's path below,
    with the specialization's arguments }
  k := -1;
  if (CtDKind[d] = cdkVar) and (CtDBody[d] < 0) and (CtDPattern[d] >= 0) and (CtDKind[CtDPattern[d]] = cdkTemplate) and
     (CtDPattern[CtDPattern[d]] >= 0) and (CtDKind[CtDPattern[CtDPattern[d]]] = cdkVar) and (CtDTArgs[d] >= 0) then begin
    k := d;
    d := CtDPattern[d];
    a := CtDTArgs[k];
  end;
  if CxtIsVarTemplate(d) then begin
    if k < 0 then begin
    if CtNTArgs[n] < 0 then begin Result := CxeFail('a variable template without arguments: ' + CtDName[d]); Exit; end;
    a := CxtSubstArgs(CtNTArgs[n]);
    if CxtArgsDependent(a) then begin Result := CxeFail('dependent arguments of ' + CtDName[d]); Exit; end;
    { defaults filled in, a trailing pack's arguments gathered (q::all<B...>) }
    a := CxeVarTmplArgs(d, CxtCompleteArgs(d, a));
    { the specialization's initializer (instantiating it expands a fold
      over the pack, (B::value && ...)), evaluated with the arguments
      bound too }
    CxtSubstFailed := False;
    k := CxtSpecialize(d, a);
    if CxtSubstFailed or (k < 0) then begin CxtSubstFailed := False; Result := CxeFail('cannot specialize ' + CtDName[d]); Exit; end;
    end;
    if (CtDBody[k] < 0) and not CxtInstantiateFunc(k) then begin Result := CxeFail('cannot instantiate ' + CtDName[d]); Exit; end;
    if CtDBody[k] < 0 then begin Result := CxeFail(CtDName[d] + ' has no initializer'); Exit; end;
    pushed := CxtPushEnclosing(CtDScope[d]);
    CxtPushCtx(CxtParams(d), a);
    bits := CxeScope;
    CxeScope := CtDScope[CtDPattern[d]];
    { a variable template's specialization is only depth-limited, not
      refused when met again: is_trivially_copy_constructible_v<T> met again
      while T's class is being instantiated for the first evaluation is not a
      value cycle, and the second pass ends (refused, std::optional's
      _M_construct had no viable overload: cmake
      cmCMakePresetsGraphReadJSONTestPresets). doctest's `v = consume (&v)`
      is a plain variable }
    if CxeInitEnter(k, False) then
    begin
      Result := CxeEval(CtDBody[k], v);
      { not yet analysed: sema resolves its calls, then once more }
      if not Result and (CtDPattern[k] >= 0) and (CtDBody[k] >= 0) and not CxsVarInitDoneOf(k) then
      begin
        CxsAnalyseVarSpec(k);
        if CxsVarInitDoneOf(k) and (CtDBody[k] >= 0) then Result := CxeEval(CtDBody[k], v);
      end;
      Dec(CxeInitN);
    end
    else Result := False;
    CxeScope := bits;
    CxtPopCtx;
    while pushed > 0 do begin CxtPopCtx; pushed := pushed - 1; end;
    if Result then v := CxeWrap(v, CtDType[k]);
    Exit;
  end;
  k := CxeEnvFind(d);
  if (k >= 0) and CxeEnvOpaque[k] then begin
    Result := CxeFail('the object ' + CtDName[d] + ' refers to is not usable in a constant expression');
    Exit;
  end;
  if (k >= 0) and (CxeEnvRef[k] >= 0) then begin
    Result := CxeLvLoad(CxeEnvRef[k], CxeEnvPath[k], v) or CxeFail('what ' + CtDName[d] + ' refers to is not a constant');
    Exit;
  end;
  if k >= 0 then begin v := CxeEnvVal[k]; Result := True; Exit; end;
  case CtDKind[d] of
    cdkEnumerator: Result := CxeEnumerator(d, v);
    cdkTValueParm: begin
      a := CxtBound(d);
      if (a >= 0) and (CtAKind[a] = 4) and (CxtPackIdx >= 0) and (CxtPackIdx < CtListLen(CtAType[a])) then
        a := CtListAt(CtAType[a], CxtPackIdx);
      { a value argument whose node is still an expression, not a literal
        (`W<std::max ({2, 11})>`: the binding could not fold it, and its
        CtAVal is 0, which was read as the value). Tried here, closed and
        non-dependent only (the expression may name a pattern's parameter,
        or the parameter again); when it does not fold, CtAVal as before:
        some arguments carry their folded value beside the expression
        (llvm unittests/Support/Path.cpp's `cast + X::value`, which does
        not fold in this context, broke SmallVector's N) }
      if (a >= 0) and (CtAKind[a] = 2) and (CtADecl[a] < 0) and (CtANode[a] >= 0) and
         not CxtLiteralNode(CtANode[a]) and (CxeArgNest < 16) and
         not CxsNodeDependent(CtANode[a], 0) and CxeArgClosed(CtANode[a], 0) then begin
        Inc(CxeArgNest);
        ws := CxeWhy;
        Result := CxeEval(CtANode[a], v);
        Dec(CxeArgNest);
        if not Result then begin CxeWhy := ws; v := CtAVal[a]; Result := True; end;
      end
      else if (a >= 0) and (CtAKind[a] = 2) then begin v := CtAVal[a]; Result := True; end
      else Result := CxeFail('an unbound template parameter ' + CtDName[d]);
    end;
    cdkVar, cdkField: begin
      { a class template pattern's static member whose initializer folds
        over the class's pack, named while the class's parameters are bound
        (`std::conditional_t<ReturnsByValue, ...>` in a member type,
        substituted as the instance is made): the instance's member, whose
        cloned initializer expands the pack. The pattern's cannot be
        evaluated, the argument stayed dependent, and llvm concat_iterator's
        handle_type was no type at all ("indirection through a
        non-pointer", STLExtras.h:1109) }
      if (CtDPattern[d] < 0) and (CtDBody[d] >= 0) and (CtDScope[d] >= 0) and
         (CtSKind[CtDScope[d]] = cskClass) and (CtSOwner[CtDScope[d]] >= 0) and CxeHasFold(CtDBody[d], 0) then
      begin
        pc := CtSOwner[CtDScope[d]];
        if (CtDFlags[pc] and cdfInstantiated) = 0 then
        begin
          ic := CxtBoundInstance(pc);
          if (ic >= 0) and (ic <> pc) and (CtDInner[ic] >= 0) then
          begin
            k := CtLookupHere(CtDInner[ic], CtDName[d]);
            if (k >= 0) and (k <> d) and (CtDKind[k] = CtDKind[d]) and (CtDPattern[k] = d) then d := k;
          end;
        end;
      end;
      { a static member of a class template instance: its initializer is the
        pattern's, evaluated under the instance's arguments }
      { instantiated first, its initializer cloned under the instance's
        arguments: a fold over the class's pack expands there
        (variant's _Traits<_Types...>::_S_trivial_dtor, a base argument),
        which the pattern's initializer cannot be evaluated through }
      if (CtDBody[d] < 0) and (CtDPattern[d] >= 0) and ((CtDFlags[d] and cdfInstantiated) <> 0) and
         (CtDBody[CtDPattern[d]] >= 0) and CxeHasFold(CtDBody[CtDPattern[d]], 0) then
        CxtInstantiateFunc(d);
      if (CtDBody[d] < 0) and (CtDPattern[d] >= 0) and ((CtDFlags[d] and cdfInstantiated) <> 0) and
         (CtDBody[CtDPattern[d]] >= 0) then begin
        { the guard before the push: choosing the enclosing instance's
          partial specialization folds its arguments, which can name this
          member again (llvm DIETest overflowed the stack there) }
        if not CxeInitEnter(d) then begin Result := False; Exit; end;
        pushed := CxtPushEnclosing(CtDScope[d]);
        a := CxeScope;
        CxeScope := CtDScope[CtDPattern[d]];
        { the initializer is the class template's, not part of a body being
          instantiated nor of a base clause being substituted: an
          operand that names the class's parameters is typed in the
          class's scope. Inside IO::mapOptionalWithContext's instance,
          has_SequenceMethodTraits<T>::value's `sizeof (test<...>
          (nullptr))` was typed in that body, and `test` was not declared
          (llvm YAMLTraits.h:489) }
        { a constexpr function it calls is instantiated while that body's
          maps are live: held, so CxtInstantiateFunc saves them (a local
          `using c = integral_constant<bool, can<I>::value>` with value =
          sup<I> () lost the body's parameters, and nlohmann's parse_impl
          had no viable std::forward for its own parameter) }
        sInBody := CxiInBody; sBase := CxiBaseScope;
        if sInBody > 0 then Inc(CxiInBodyHeld);
        CxiInBody := 0; CxiBaseScope := -1;
        Result := CxeEval(CtDBody[CtDPattern[d]], v);
        Dec(CxeInitN);
        CxiInBody := sInBody; CxiBaseScope := sBase;
        if sInBody > 0 then Dec(CxiInBodyHeld);
        CxeScope := a;
        while pushed > 0 do begin CxtPopCtx; pushed := pushed - 1; end;
        if Result then v := CxeWrap(v, CtDType[d]);
        Exit;
      end;
      { a pattern's member named in another's initializer (__min's `-__max -
        1`, `static const _Value`): its type under the class's arguments }
      ic := CtDType[d];
      if (ic >= 0) and CxtDependent(ic) then ic := CxtSubstType(ic);
      if (CtDBody[d] >= 0) and (((CtDFlags[d] and cdfConstexpr) <> 0) or
         (((CtTCv[CtDType[d]] and CtCvConst) <> 0) and CxeIntInfo(ic, bits, sg))) then begin
        { its initializer's names are its own scope's (a static member
          `= FLEXIBLE_PRECISION`, folded before sema analysed it) }
        a := CxeScope;
        if CtDScope[d] >= 0 then CxeScope := CtDScope[d];
        if CxeInitEnter(d) then
        begin
          Result := CxeEval(CtDBody[d], v);
          Dec(CxeInitN);
        end
        else Result := False;
        CxeScope := a;
        if Result then v := CxeWrap(v, ic);
      end else
        Result := CxeFail(CtDName[d] + ' is not a constant');
    end;
    cdkParam: begin
      { a parameter of an integral_constant-like class (a static `value`
        and a conversion function) converted to its integer: the value,
        whatever the object holds. variant's copy-assignment visitor,
        `[this](auto&& __rhs_mem, auto __rhs_index) { constexpr size_t __j
        = __rhs_index; using _Tj = typename _Nth_type<__j, ...>::type; }`,
        folds __j while its body is cloned, before sema has turned
        __rhs_index into the operator call: _Tj came out the primary's }
      Result := False;
      a := -1;
      { the parameter's type under the current arguments: a pattern's
        `I idx` or a generic lambda's `auto __rhs_index` is a template
        parameter until substituted, and its class has no `value` (only
        `integral_constant<size_t, N> idx` worked, already a class) }
      if CtDType[d] >= 0 then a := CxtClassOf(CtUnqual(CtNonRef(CxtSubstType(CtDType[d]))));
      if a >= 0 then begin
        k := CxtMemberDecl(a, 'value');
        if (k >= 0) and (CtDKind[k] = cdkVar) and ((CtDFlags[k] and cdfStatic) <> 0) and CxeHasConversion(a) then begin
          bits := CtNode(cnkName, CtNTok[n]);
          CtNStr[bits] := 'value';
          CtNDecl[bits] := k;
          Result := CxeName(bits, v);
        end;
      end;
      if not Result then Result := CxeFail(CtDName[d] + ' is not a constant');
    end;
  else
    Result := CxeFail(CtDName[d] + ' is not a constant');
  end;
end;

{ ---- calls of constexpr functions ---- }

const
  cxeNormal = 0; cxeReturn = 1; cxeBreak = 2; cxeContinue = 3; cxeError = 4;

function CxeExec(s: Integer; var ret: Int64): Integer; forward;

{ store into the local named by lvalue node n }
function CxeStore(n: Integer; v: Int64): Boolean;
var k, d, path: Integer;
begin
  Result := False;
  d := CxePlace(n, False, k, path);
  if d < 0 then Exit;
  if d = 1 then begin Result := CxeLvStore(k, path, v); Exit; end;
  if CtNKind[n] <> cnkName then begin Result := CxeFail('an assignment to a non-local'); Exit; end;
  d := CtNDecl[n];
  { a body sema never analysed (a class template's static constexpr
    member called from a default template argument, std::chrono's
    duration::_S_gcd in __divide's `__gcd1 = _S_gcd (_R1::num, _R2::num)`):
    its names are looked up as CxeName reads them. `m = n` failed, the
    default folded to 0, ratio<0, D> was ratio<0, 1>, and __is_harmonic
    was wrong }
  if (d < 0) and (CxeDepth > 0) then d := CxeEnvNamed(CtNStr[n]);
  if d < 0 then d := CxeTemplateName(n);
  if d < 0 then begin Result := CxeFail('an assignment to a non-local'); Exit; end;
  k := CxeEnvFind(d);
  if k < 0 then begin Result := CxeFail('an assignment to ' + CtNStr[n] + ', which is not local'); Exit; end;
  if CxeEnvRef[k] >= 0 then Result := CxeLvStore(CxeEnvRef[k], CxeEnvPath[k], v)
  else Result := CxeLvStore(k, 0, v);
end;

{ the function an unanalysed call names, under the template context: a
  template argument's `_PCCP::template _ConstructiblePair<U1, U2>()` is
  folded before sema ever sees it. Its explicit template arguments are
  substituted, the specialization instantiated. -1 when it can't be. }
{ can template d take n explicit arguments: no more than its parameters
  (unless it ends in a pack), no fewer than those without defaults }
function CxeTakesTArgs(d, n: Integer): Boolean;
var ps, i, p, req: Integer; pack: Boolean;
begin
  ps := CxtParams(d);
  req := 0;
  pack := False;
  for i := 0 to CtListLen(ps) - 1 do
  begin
    p := CtListAt(ps, i);
    if (CtDFlags[p] and cdfPack) <> 0 then pack := True
    else if not ((CtDBody[p] >= 0) or (CxtTypeDefault(p) >= 0)) then req := i + 1;
  end;
  Result := (n >= req) and (pack or (n <= CtListLen(ps)));
end;

{ explicit arguments for template d with the ones its parameter pack
  takes grouped into one pack argument, as sema's deduction gives them:
  `md<C, T...> ()` under an enclosing pack came here as single arguments,
  CxtCompleteArgs took them for md's later parameters, and md's
  defaulted `size_t NUM_ARGS = sizeof... (T)` was never bound, "NUM_ARGS
  was not declared" (fmt's make_descriptor<Context, T...> () in
  make_format_args' default DESC) }
function CxeGroupPack(d, targs: Integer): Integer;
var ps, i, j, k, a, n, pk: Integer;
begin
  Result := targs;
  ps := CxtParams(d);
  targs := CxtFlatArgs(targs);
  for i := 0 to CtListLen(ps) - 1 do
    if (CtDFlags[CtListAt(ps, i)] and cdfPack) <> 0 then begin
      if i > CtListLen(targs) then Exit;
      n := CtListLen(targs) - i;
      pk := CtList(n);
      for j := 0 to n - 1 do begin
        a := CtListAt(targs, i + j);
        if (CtDKind[CtListAt(ps, i)] = cdkTValueParm) and (CtAKind[a] = 2) then a := CxtPackValueArg(CtListAt(ps, i), CxtFoldArg(a));
        CtListSet(pk, j, a);
      end;
      Result := CtList(i + 1);
      for k := 0 to i - 1 do CtListSet(Result, k, CtListAt(targs, k));
      CtListSet(Result, i, CtArg(4, pk, -1, -1, 0));
      Exit;
    end;
end;

function CxeTypeOf(n: Integer): Integer; forward;

{ a function template called without template arguments in a template
  argument the parser folds (`Sel<lg (a)>` in a class template, a a value
  parameter; random.h's _Select_uint_least_t<std::__lg (__a) + ...>):
  deduced from the arguments' types, the first overload, newest first,
  that deduces and instantiates. -1 when none does }
function CxeDeducedCallee(n, d: Integer): Integer;
var k, t, nodes, cnt, targs, s, e: Integer;
begin
  Result := -1;
  cnt := 0;
  k := CtNKid[n];
  while k >= 0 do begin Inc(cnt); k := CtNNext[k]; end;
  nodes := CtList(cnt);
  k := CtNKid[n]; cnt := 0;
  while k >= 0 do begin
    t := CtNType[k];
    if t < 0 then t := CxeTypeOf(k) else t := CtNonRef(t);
    if (t < 0) or CxtDependent(t) then Exit;
    e := CtNode(cnkName, CtNTok[k]);
    CtNType[e] := CtUnqual(t);
    if CtNCat[k] = ccLvalue then CtNCat[e] := ccLvalue else CtNCat[e] := ccPrvalue;
    CtListSet(nodes, cnt, e); Inc(cnt);
    k := CtNNext[k];
  end;
  s := -1;
  while (d >= 0) and (s < 0) do
  begin
    if CtDKind[d] = cdkTemplate then
    begin
      CxtSubstFailed := False;
      targs := CxtDeduce(d, -1, nodes);
      if targs >= 0 then s := CxtSpecialize(d, targs);
      if CxtSubstFailed then s := -1;
      CxtSubstFailed := False;
      if (s >= 0) and not CxtInstantiateFunc(s) then s := -1;
    end;
    if s < 0 then d := CtDShadow[d];
  end;
  Result := s;
end;

{ a member of a class template's pattern named in an instance's member
  signature while that instance is cloned (CxtCloningCls): the instance's
  own member of the name. std::tuple<A, B, C>'s operator= (__conditional_t<
  __assignable<const _Elements &...> (), ...>) folded through the
  pattern's __assignable, whose body knows no _Elements: "a dependent
  name outside a template instantiation" in its __and_<...>::value
  (nlohmann unit-constructor1, any 3-element tuple of references copied).
  A member of another instance of the template maps the same way }
function CxeCloningMember(d: Integer): Integer;
var own, k, inst, r, pat: Integer;
begin
  Result := d;
  if (d < 0) or (CtDScope[d] < 0) or (CtSKind[CtDScope[d]] <> cskClass) then Exit;
  own := CtSOwner[CtDScope[d]];
  if own < 0 then Exit;
  { a member of another instance of the same template (one-element
    tuple<const double &> cloned while the three-element one's fold
    named its own __assignable): its pattern class }
  if (CtDFlags[own] and cdfInstantiated) <> 0 then begin
    if CtDPattern[own] < 0 then Exit;
    own := CtDPattern[own];
    if CtDKind[own] = cdkTemplate then own := CtDPattern[own];
    if own < 0 then Exit;
  end;
  for k := CxtCloningN - 1 downto 0 do begin
    inst := CxtCloningCls[k];
    if inst < 0 then Continue;
    pat := CtDPattern[inst];
    if (pat >= 0) and (CtDKind[pat] = cdkTemplate) then pat := CtDPattern[pat];
    if (pat = own) and (CtDInner[inst] >= 0) then begin
      if CtDScope[d] <> CtDInner[inst] then begin
        r := CtLookupHere(CtDInner[inst], CtDName[d]);
        if (r >= 0) and (CtDKind[r] = CtDKind[d]) then Result := r;
      end;
      Exit;
    end;
  end;
end;

{ do call n's arguments, where their types are known, convert to
  specialization f's parameters? Overloads that take the same explicit
  template arguments differ by these: nlohmann's
  input_adapter_supports_seek<A> (std::true_type) and (std::false_type),
  called with is_detected<...>{}. The newest was taken whatever the
  argument, the lexer's lazy_token_string folded to false inside its
  members, and collect_token_chars (out, integral_constant<bool, false>)
  matched neither overload (unit-user_defined_input) }
function CxeArgsFit(n, f: Integer): Boolean;
var k, i, t, p, ps: Integer; tmp: TCxoIcs; sf: Boolean; sw: AnsiString;
begin
  Result := True;
  if (f < 0) or (CtDType[f] < 0) or (CtTKind[CtDType[f]] <> ctkFunc) then Exit;
  ps := CtTList[CtDType[f]];
  k := CtNKid[n]; i := 0;
  while (k >= 0) and (i < CtListLen(ps)) do
  begin
    t := CtNType[k];
    if t < 0 then t := CxeTypeOf(k);
    { a pattern's initializer evaluated with the instance's arguments
      bound: its operand types are the pattern's, substituted here }
    sf := CxtSubstFailed; sw := CxtWhy;
    if (t >= 0) and CxtDependent(t) then t := CxtSubstType(t);
    if CxtSubstFailed then t := -1;
    CxtSubstFailed := sf; CxtWhy := sw;
    if (t >= 0) and Assigned(CxtSpecArgResolve) and not CxtDependent(t) then t := CxtSpecArgResolve(t);
    p := CtListAt(ps, i);
    if (p >= 0) and Assigned(CxtSpecArgResolve) and not CxtDependent(p) then p := CxtSpecArgResolve(p);
    CxtSubstFailed := sf; CxtWhy := sw;
    if (t >= 0) and (p >= 0) and not CxtDependent(t) and not CxtDependent(p) and
       (CtNKind[k] <> cnkInitList) then
    begin
      CxoIcs(CtNonRef(t), CtNCat[k], k, p, True, tmp);
      if tmp.Kind = cxcNone then begin Result := False; Exit; end;
    end;
    k := CtNNext[k]; Inc(i);
  end;
end;

{ a member of a class template's pattern named from inside an instance's
  member (the evaluation scope's chain reaches an instance of that
  pattern): the instance's own member of the name. A member function
  template's instance body names `may_overflow<N> ()` as the pattern's
  template, whose specialization knows no class arguments: nlohmann's
  binary_reader<...>::parse_ubjson_typed_run<N> folded nothing from
  may_overflow_number_float<N> () (numeric_limits<number_float_t>) }
function CxeScopeInstanceMember(d: Integer): Integer;
var own, s, inst, pat, r, k: Integer;
begin
  Result := d;
  if (d < 0) or (CtDScope[d] < 0) or (CtSKind[CtDScope[d]] <> cskClass) then Exit;
  own := CtSOwner[CtDScope[d]];
  if (own < 0) or ((CtDFlags[own] and cdfInstantiated) <> 0) then Exit;
  { the class's parameters bound (an instance's member template body being
    instantiated): the instance they name }
  if CxtCtxN > 0 then
  begin
    inst := CxtBoundInstance(own);
    if (inst >= 0) and (inst <> own) and (CtDInner[inst] >= 0) and (CtDInner[inst] <> CtDScope[d]) then
    begin
      r := CtLookupHere(CtDInner[inst], CtDName[d]);
      if (r >= 0) and (CtDKind[r] = CtDKind[d]) then Result := r;
    end;
    Exit;
  end;
  s := CxeScope; k := 0;
  while (s >= 0) and (k < 64) do
  begin
    if (CtSKind[s] = cskClass) and (CtSOwner[s] >= 0) then
    begin
      inst := CtSOwner[s];
      if ((CtDFlags[inst] and cdfInstantiated) <> 0) and (CtDPattern[inst] >= 0) then
      begin
        pat := CtDPattern[inst];
        if CtDKind[pat] = cdkTemplate then pat := CtDPattern[pat];
        if (pat = own) and (CtDInner[inst] >= 0) and (CtDInner[inst] <> CtDScope[d]) then
        begin
          r := CtLookupHere(CtDInner[inst], CtDName[d]);
          if (r >= 0) and (CtDKind[r] = CtDKind[d]) then Result := r;
          Exit;
        end;
      end;
    end;
    s := CtSParent[s]; Inc(k);
  end;
end;

function CxeCallee(n: Integer): Integer;
var c, d, targs, s: Integer;
begin
  Result := -1;
  c := CtNA[n];
  if (c < 0) or (CtNKind[c] <> cnkName) then Exit;
  d := CtNDecl[c];
  if d < 0 then d := CxeTemplateName(c);
  { a call in a template argument the parser folds before sema
    (`bc<f<int> ()>`): the function, as the parser's scope sees it.
    Otherwise the argument stayed an expression and the instance's value
    was 0 (libstdc++'s __call_is_nothrow, so __is_nothrow_invocable, so
    unordered_map's operator[]) }
  if (d < 0) and (CtNQual[c] = -1) and (CpScope >= 0) then
  begin
    d := CtLookup(CpScope, CtNStr[c]);
    if (d >= 0) and (CtDKind[d] <> cdkTemplate) and (CtDKind[d] <> cdkFunc) then d := -1;
  end;
  if d < 0 then Exit;
  d := CxeCloningMember(d);
  if CtDKind[d] = cdkTemplate then d := CxeScopeInstanceMember(d);
  if CtDKind[d] = cdkTemplate then begin
    if CtNTArgs[c] < 0 then begin
      d := CxeDeducedCallee(n, d);
      if (d >= 0) and (CtDKind[d] = cdkFunc) then Result := d;
      Exit;
    end;
    targs := CxtSubstArgs(CtNTArgs[c]);
    if CxtArgsDependent(targs) then Exit;
    { a type argument with no type (a pack deduced from a braced list,
      which deduces nothing): no specialization. tuple<pair<string, int>>
      {{"a", 1}} tried __valid_args<?> (), and the instance's member
      template, unlike the pattern's, specialized and analysed its body
      with _Up unbound: "a dependent name outside a template
      instantiation" (nlohmann unit-brace-init-copy-semantics) }
    for s := 0 to CtListLen(targs) - 1 do
      if (CtListAt(targs, s) >= 0) and (CtAKind[CtListAt(targs, s)] = 1) and (CtAType[CtListAt(targs, s)] < 0) then Exit;
    { overloaded templates (tuple's two __valid_args: <_Up> and <_, _,
      _Tail...>): the first, newest first, that takes these arguments }
    s := -1;
    while (d >= 0) and (s < 0) do
    begin
      if (CtDKind[d] = cdkTemplate) and CxeTakesTArgs(d, CtListLen(targs)) then
      begin
        CxtSubstFailed := False;
        s := CxtSpecialize(d, CxeGroupPack(d, targs));
        if CxtSubstFailed then s := -1;
        CxtSubstFailed := False;
        if (s >= 0) and not CxeArgsFit(n, s) then s := -1;
        if (s >= 0) and not CxtInstantiateFunc(s) then s := -1;
      end;
      if s < 0 then d := CtDShadow[d];
    end;
    if s < 0 then Exit;
    d := s;
  end;
  if CtDKind[d] <> cdkFunc then Exit;
  Result := d;
end;

{ is type t a class with no data: no fields, no virtuals, only such bases }
function CxeEmptyClass(t, depth: Integer): Boolean;
var cls, d, bl, i: Integer;
begin
  Result := False;
  if (t < 0) or (depth > 16) or (CtTKind[t] <> ctkClass) then Exit;
  cls := CtTDecl[t];
  if (cls < 0) or (CtDInner[cls] < 0) then Exit;
  d := CtSFirst[CtDInner[cls]];
  while d >= 0 do
  begin
    if CtDKind[d] = cdkField then Exit;
    if (CtDKind[d] = cdkFunc) and ((CtDFlags[d] and cdfVirtual) <> 0) then Exit;
    d := CtDNextInScope[d];
  end;
  bl := CtDBases[cls];
  for i := 0 to CtListLen(bl) - 1 do
  begin
    if CtBVirtual[CtListAt(bl, i)] then Exit;
    if not CxeEmptyClass(CtUnqual(CtBType[CtListAt(bl, i)]), depth + 1) then Exit;
  end;
  Result := True;
end;

{ does n name a variable (an argument a reference parameter can bind
  without its value)? Resolved as CxeArgEntity does when sema has not
  reached it yet (an array bound's initializer folded early) }
function CxeNamesVar(n: Integer): Boolean;
var d: Integer;
begin
  Result := False;
  { through the implicit conversions sema wrapped the argument in (the
    array bound to `const T (&)[N]`) }
  while (n >= 0) and (CtNKind[n] = cnkCast) and (CtNIVal[n] = 6) and (CtNA[n] >= 0) do n := CtNA[n];
  if (n < 0) or (CtNKind[n] <> cnkName) then Exit;
  d := CtNDecl[n];
  if (d < 0) and (CtNQual[n] = -1) then d := CpLookup(CtNStr[n]);
  while (d >= 0) and (CtDKind[d] = cdkUsing) and (CtDTarget[d] >= 0) do d := CtDTarget[d];
  Result := (d >= 0) and (CtDKind[d] = cdkVar);
end;

{ n names a constexpr array whose initializer is braced: v the pointer to
  its first element }
function CxeArrayVarPtr(n: Integer; var v: Int64): Boolean;
var d, t: Integer;
begin
  Result := False;
  d := CtNDecl[n];
  while (d >= 0) and (CtDKind[d] = cdkUsing) and (CtDTarget[d] >= 0) do d := CtDTarget[d];
  if (d < 0) or (CtDKind[d] <> cdkVar) or ((CtDFlags[d] and cdfConstexpr) = 0) or (CtDBody[d] < 0) or
     (CtNKind[CtDBody[d]] <> cnkInitList) or (CtDType[d] < 0) then Exit;
  t := CtUnqual(CtDType[d]);
  if CtTKind[t] <> ctkArray then Exit;
  v := Int64((QWord(CxeStrTag) shl 48) or (QWord(CtDBody[d]) shl 16));
  Result := True;
end;

{ obj.begin (), end (), size () of a std::initializer_list the evaluator
  holds as a pointer to a braced list's first element }
function CxeILMember(n, f: Integer; var v: Int64; var handled: Boolean): Boolean;
var c, obj, node, off, cnt, k: Integer; a: Int64;
begin
  Result := False;
  handled := False;
  if (CtNA[n] < 0) or (CtNKind[CtNA[n]] <> cnkMember) or (CtDScope[f] < 0) then Exit;
  c := CtSOwner[CtDScope[f]];
  if (c < 0) or (CtDName[c] <> 'initializer_list') then Exit;
  if not ((CtDName[f] = 'begin') or (CtDName[f] = 'end') or (CtDName[f] = 'size')) then Exit;
  handled := True;
  obj := CtNA[CtNA[n]];
  Inc(CxeStrOk);
  k := Ord(CxeEval(obj, a));
  Dec(CxeStrOk);
  if k = 0 then Exit;
  if not CxeStrOf(a, node, off) or (CtNKind[node] <> cnkInitList) then begin Result := CxeFail('an initializer_list not from a braced list'); Exit; end;
  cnt := CtKidCount(node);
  if CtDName[f] = 'size' then v := cnt - off
  else if CtDName[f] = 'begin' then v := a
  else v := a + cnt - off;
  Result := True;
end;

var
  { the initializer of the constexpr object a member function being
    evaluated runs on (`C.size ()`, C a constexpr object, or an element
    of a constexpr array, `StringRefs[0].size ()`): `this` and its
    implicit member reads name it. -1 outside such a call }
  CxeThisInit: Integer = -1;

function CxeObjectInit(e: Integer; ptr: Boolean): Integer; forward;

{ the length of the bound pack a pack expansion's pattern e names (the
  first name in it that is one), or -1 }
function CxePackLenIn(e, depth: Integer): Integer;
var k: Integer;
begin
  Result := -1;
  if (e < 0) or (depth > 64) then Exit;
  if CtNKind[e] = cnkName then begin
    Result := CxtPackLenNamed(CtNStr[e]);
    if Result >= 0 then Exit;
  end;
  Result := CxePackLenIn(CtNA[e], depth + 1);
  if Result >= 0 then Exit;
  Result := CxePackLenIn(CtNB[e], depth + 1);
  if Result >= 0 then Exit;
  k := CtNKid[e];
  while k >= 0 do begin
    Result := CxePackLenIn(k, depth + 1);
    if Result >= 0 then Exit;
    k := CtNNext[k];
  end;
end;

function CxeIsClosureCall(f: Integer): Boolean;
var c: Integer;
begin
  Result := False;
  if (CtDScope[f] < 0) or (CtSKind[CtDScope[f]] <> cskClass) then Exit;
  c := CtSOwner[CtDScope[f]];
  Result := (c >= 0) and ((CtDFlags[c] and cdfClosure) <> 0);
end;

{ the closure object lambda expression e makes }
function CxeLambdaObj(e: Integer; var id: Integer): Boolean;
var k, cnt, fld, init, slot, path: Integer; byRef, ok: Boolean; v: Int64; fd: TCxeInts; fv: TCxeVals;
begin
  Result := False;
  if not Assigned(CxeCaptureHook) or (CtNDecl[e] < 0) then Exit;
  cnt := 0; k := 0;
  while CxeCaptureHook(CtNDecl[e], k, fld, init, byRef) do begin
    Inc(k);
    if byRef then begin
      ok := CxeLvOf(init, False, slot, path);
      if ok then v := CxeMakeRef(slot, path);
    end
    else begin
      Inc(CxeStrOk); Inc(CxeObjOk);
      ok := CxeEval(init, v);
      Dec(CxeStrOk); Dec(CxeObjOk);
    end;
    if not ok then begin Result := CxeFail('a capture that is not a constant'); Exit; end;
    if cnt >= Length(fd) then begin SetLength(fd, cnt * 2 + 8); SetLength(fv, cnt * 2 + 8); end;
    fd[cnt] := fld; fv[cnt] := v;
    Inc(cnt);
  end;
  if CxeFldN + cnt > Length(CxeFldDecl) then begin
    SetLength(CxeFldDecl, (CxeFldN + cnt) * 2); SetLength(CxeFldVal, (CxeFldN + cnt) * 2);
    SetLength(CxeFldKnown, (CxeFldN + cnt) * 2);
  end;
  if CxeObjN >= Length(CxeObjFirst) then begin
    SetLength(CxeObjFirst, CxeObjN * 2 + 32); SetLength(CxeObjCount, CxeObjN * 2 + 32);
  end;
  id := CxeObjN; Inc(CxeObjN);
  CxeObjFirst[id] := CxeFldN; CxeObjCount[id] := cnt;
  for k := 0 to cnt - 1 do begin
    CxeFldDecl[CxeFldN] := fd[k]; CxeFldVal[CxeFldN] := fv[k]; CxeFldKnown[CxeFldN] := True;
    Inc(CxeFldN);
  end;
  Result := True;
end;

{ class object e (a pointer to one when ptr) that no binding holds: a
  constexpr variable or a temporary, given one. A variable has one place,
  whatever asks for it }
function CxeGivePlace(e: Integer; ptr: Boolean; var slot: Integer): Boolean;
var d, id, i: Integer;
begin
  Result := False;
  d := -1;
  if (not ptr) and (CtNKind[e] = cnkName) then begin
    d := CtNDecl[e];
    while (d >= 0) and (CtDKind[d] = cdkUsing) and (CtDTarget[d] >= 0) do d := CtDTarget[d];
  end;
  if (d >= 0) and (CtDKind[d] = cdkVar) and ((CtDFlags[d] and cdfConstexpr) <> 0) then
    for i := 0 to CxeEnvN - 1 do
      if (CxeEnvDecl[i] = d) and CxeEnvNoStore[i] then begin slot := i; Result := True; Exit; end;
  if not CxeObjValue(e, ptr, id) then Exit;
  CxeEnvPush(d, CxeObjTagged(id));
  slot := CxeEnvN - 1;
  if d >= 0 then CxeEnvNoStore[slot] := True;
  Result := True;
end;

{ the place whose address `&e` is: e's, or one in a constexpr variable given
  a place (`&tab.x`). False with slot -2 when finding out changed something }
function CxeAddrPlace(e: Integer; var slot, path: Integer): Boolean;
var k: Integer;
begin
  k := CxePlace(e, False, slot, path);
  Result := k = 1;
  if Result then Exit;
  slot := -1; path := 0;
  if k < 0 then begin slot := -2; Exit; end;
  if CtNKind[e] = cnkName then Result := CxeGivePlace(e, False, slot)
  else if (CtNKind[e] = cnkMember) and (CtNIVal[e] <> 1) and (CtNDecl[e] >= 0) and (CtDKind[CtNDecl[e]] = cdkField) and
          (CtDType[CtNDecl[e]] >= 0) and not CtIsRef(CtDType[CtNDecl[e]]) then begin
    Result := CxeAddrPlace(CtNA[e], slot, path);
    if Result then path := CxePathAdd(path, CtNDecl[e]);
  end;
  if not Result and (slot <> -2) then slot := -1;
end;

{ a value a call returns, whose frame started at binding base (gone now).
  A pointer or reference into a binding of that frame, the place `this` was
  given for a constexpr variable or a temporary, moves with that object to
  the caller's frame: the slot is used again by the next call. An object
  holding such a pointer is refused }
function CxeRehome(var v: Int64; base, depth: Integer): Boolean;
var k, j, i, id: Integer; isRef: Boolean; f: Int64;
begin
  Result := True;
  isRef := CxeIsRefVal(v);
  if (isRef and CxeRefOf(v, k, j)) or (not isRef and CxePtrAt(v, k, j)) then begin
    if k < base then Exit;
    if depth > 0 then begin Result := CxeFail('an object that points to a local of a call'); Exit; end;
    CxeEnvPush(CxeEnvDecl[k], CxeEnvVal[k]);
    CxeEnvNoStore[CxeEnvN - 1] := CxeEnvNoStore[k];
    if isRef then v := CxeMakeRef(CxeEnvN - 1, j) else v := CxeMakePtr(CxeEnvN - 1, j);
    Exit;
  end;
  if (depth < 8) and CxeObjOf(v, id) then
    for i := CxeObjFirst[id] to CxeObjFirst[id] + CxeObjCount[id] - 1 do
      if CxeFldKnown[i] then begin
        f := CxeFldVal[i];
        if CxeIsRefVal(f) or CxeIsPtr(f) or CxeObjOf(f, k) then
          if not CxeRehome(f, base, depth + 1) then begin Result := False; Exit; end;
      end;
end;

function CxeCall(n: Integer; var v: Int64): Boolean;
var f, base, m, a, k, r, sc, sThis, newThis, sObj, newObj, cnt, j, savedIdx, ts, tp, sts, stp: Integer; args: array of Int64; ret: Int64; opaque: array of Boolean; opaque0, wantRef, sRet: Boolean;
    aNode, aSlot, aPath: array of Integer;
begin
  Result := False;
  wantRef := CxeWantRef;
  CxeWantRef := False;
  f := CtNDecl[n];
  { the assignment operator nobody wrote: the object's value }
  if (f >= 0) and (CtDName[f] = 'operator=') and (CtDBody[f] < 0) and (CtDPattern[f] < 0) and (CtNA[n] >= 0) and
     (CtNKind[CtNA[n]] = cnkMember) and (CtNKid[n] >= 0) and (CtNNext[CtNKid[n]] < 0) and
     CxeLvOf(CtNA[CtNA[n]], CtNIVal[CtNA[n]] = 1, ts, tp) then begin
    if not CxeObjValue(CtNKid[n], False, k) then begin Result := CxeFail('an assigned object that is not a constant'); Exit; end;
    v := CxeObjTagged(k);
    Result := CxeLvStore(ts, tp, v);
    if Result and (CxeObjOk = 0) then Result := CxeFail('a class value');
    Exit;
  end;
  sc := CxeScope;
  if f < 0 then begin
    f := CxeCallee(n);
    { its body was never analysed: names are looked up from its parameters }
    if f >= 0 then sc := CtDInner[f];
  end;
  if f < 0 then begin Result := CxeFail('an unresolved call'); Exit; end;
  begin
    k := 0;
    if CxeILMember(n, f, v, opaque0) then begin Result := True; Exit; end;
    if opaque0 then Exit;
  end;
  { a member of a class template instance not instantiated yet
    (`if constexpr (_S_use_relocate())` in vector): its body now, its
    names looked up from its parameters }
  if (CtDBody[f] < 0) and (CtDPattern[f] >= 0) and (CtDKind[f] = cdkFunc) then
    if CxtInstantiateFunc(f) and (CtDInner[f] >= 0) then sc := CtDInner[f];
  { a closure's operator () is constexpr without saying so ([expr.prim.lambda.closure]/4) }
  if ((CtDFlags[f] and cdfConstexpr) = 0) and not CxeIsClosureCall(f) then begin Result := CxeFail(CtDName[f] + ' is not constexpr'); Exit; end;
  if CtDBody[f] < 0 then begin Result := CxeFail(CtDName[f] + ' has no body'); Exit; end;
  { during sema, its body analysed first: a call in it not resolved would
    take the first overload of its name (vector's _S_nothrow_relocate
    (false_type), so `if constexpr (_S_use_relocate())` dropped the
    branch the emitted call then took) }
  if Assigned(CxeAnalyseHook) then CxeAnalyseHook(f);
  { in a SFINAE probe the hook leaves the body alone (its errors would be
    swallowed): its names, still unresolved, are looked up from its own
    scope, not the caller's. integral_constant<size_t, npos>'s
    `operator value_type () { return value; }` met first in a probe
    (std::variant's copy assignment, the visitor's
    `constexpr size_t __j = __rhs_index;`) gave "an unresolved name:
    value", `if constexpr (__j == variant_npos)` kept both branches, and
    the valueless one assigned a __variant_cookie: no viable __invoke }
  if (CxtProbe > 0) and (CtDInner[f] >= 0) then sc := CtDInner[f];
  if CxeDepth >= CxeMaxDepth then begin Result := CxeFail('constexpr recursion too deep'); Exit; end;
  { where the object is, its expression evaluated once }
  ts := -1; tp := 0; newObj := -1; newThis := -1;
  if (CtNA[n] >= 0) and (CtNKind[CtNA[n]] = cnkMember) and ((CtDFlags[f] and cdfStatic) = 0) then begin
    k := CxePlace(CtNA[CtNA[n]], CtNIVal[CtNA[n]] = 1, ts, tp);
    if k < 0 then Exit;
    if (k = 0) and CxeGivePlace(CtNA[CtNA[n]], CtNIVal[CtNA[n]] = 1, ts) then begin k := 1; tp := 0; end;
    if k = 0 then ts := -1
    else if not CxeLvLoad(ts, tp, ret) or not CxeObjOf(ret, newObj) then newObj := -1;
  end;
  { a non-static member function called on a constexpr object: the body
    reads that object's members }
  if (newObj < 0) and (CtNA[n] >= 0) and (CtNKind[CtNA[n]] = cnkMember) and ((CtDFlags[f] and cdfStatic) = 0) then
    newThis := CxeObjectInit(CtNA[CtNA[n]], CtNIVal[CtNA[n]] = 1);
  { ...or on an object the evaluation made }
  if (newObj < 0) and (CtNA[n] >= 0) and (CtNKind[CtNA[n]] = cnkMember) and ((CtDFlags[f] and cdfStatic) = 0) and
     (not CxeInitDirect(newThis)) then
    if not CxeObjValue(CtNA[CtNA[n]], CtNIVal[CtNA[n]] = 1, newObj) then newObj := -1;
  { evaluate the arguments in the caller's frame }
  k := CtKidCount(n);
  SetLength(args, k + 1);
  SetLength(opaque, k + 1);
  SetLength(aNode, k + 1); SetLength(aSlot, k + 1); SetLength(aPath, k + 1);
  a := CtNKid[n]; k := 0;
  while a >= 0 do begin
    { an argument pack expansion (`total<Us...> (Counts...)` in a class
      template instance's enumerator, evaluated from the pattern under
      the instance's arguments): one argument per element of the pack.
      llvm TrailingObjects' FixedSizeStorage<...>::with_counts<N...>::Size
      folded no value, and `char buffer[Size]` had no constant bound
      (TrailingObjectsTest) }
    if (CtNKind[a] = cnkPackExpand) and (CtNA[a] >= 0) then begin
      cnt := CxePackLenIn(CtNA[a], 0);
      if cnt < 0 then begin Result := CxeFail('a pack expansion of no bound pack'); Exit; end;
      SetLength(args, Length(args) + cnt);
      SetLength(opaque, Length(opaque) + cnt);
      SetLength(aNode, Length(aNode) + cnt); SetLength(aSlot, Length(aSlot) + cnt); SetLength(aPath, Length(aPath) + cnt);
      savedIdx := CxtPackIdx;
      for j := 0 to cnt - 1 do begin
        CxtPackIdx := j;
        opaque[k] := False;
        aNode[k] := -1; aSlot[k] := -1;
        Inc(CxeStrOk);
        r := Ord(CxeEval(CtNA[a], args[k]));
        Dec(CxeStrOk);
        if r = 0 then begin CxtPackIdx := savedIdx; Exit; end;
        k := k + 1;
      end;
      CxtPackIdx := savedIdx;
      a := CtNNext[a];
      Continue;
    end;
    opaque[k] := False;
    aNode[k] := a;
    cnt := CxeArgPlace(a, aSlot[k], aPath[k], args[k]);
    if cnt < 0 then Exit;
    if cnt = 1 then begin k := k + 1; a := CtNNext[a]; Continue; end;
    { an empty class argument (a tag: __call_is_nt's __invoke_other{})
      has no value to compute; only its type chose the overload }
    if (CtNType[a] >= 0) and CxeEmptyClass(CtUnqual(CtNonRef(CxtSubstType(CtNType[a]))), 0) then args[k] := 0
    else begin
      Inc(CxeStrOk); Inc(CxeObjOk);
      r := Ord(CxeEval(a, args[k]));
      Dec(CxeStrOk); Dec(CxeObjOk);
      { an lvalue naming an object (an array, a variable): a reference
        parameter can bind it without its value (llvm CrashRecoveryContext's
        `static const unsigned NumSignals = std::size(Signals);`, which
        stayed a runtime initializer and left PrevActions[NumSignals]
        sizeless and unemitted). Whether the parameter is a reference is
        known at binding }
      if r = 0 then begin
        if CxeNamesVar(a) then begin
          args[k] := 0;
          opaque[k] := True;
        end else Exit;
      end;
    end;
    k := k + 1; a := CtNNext[a];
  end;
  base := CxeEnvN;
  { bind the parameters in order; a missing argument takes its default }
  m := -1;
  if CtDInner[f] >= 0 then m := CtSFirst[CtDInner[f]];
  r := 0;
  while m >= 0 do begin
    if CtDKind[m] = cdkParam then begin
      if (r < k) and opaque[r] then begin
        if (CtDType[m] < 0) or not (CtTKind[CtUnqual(CxtSubstType(CtDType[m]))] in [ctkLRef, ctkRRef]) then begin
          CxeEnvN := base;
          Result := CxeFail('the value of ' + CtDName[m] + '''s argument is not a constant');
          Exit;
        end;
        CxeEnvPush(m, 0);
        CxeEnvOpaque[CxeEnvN - 1] := True;
      end
      else if r < k then begin
        CxeEnvPush(m, CxeWrap(args[r], CtDType[m]));
        if CtDType[m] >= 0 then CxeBindRef(CxeEnvN - 1, aSlot[r], aPath[r], CxtSubstType(CtDType[m]), aSlot[r] >= 0, aNode[r]);
      end
      else if CtDBody[m] >= 0 then begin
        if not CxeEval(CtDBody[m], ret) then begin CxeEnvN := base; Exit; end;
        CxeEnvPush(m, CxeWrap(ret, CtDType[m]));
      end else begin CxeEnvN := base; Result := CxeFail('too few arguments'); Exit; end;
      r := r + 1;
    end;
    m := CtDNextInScope[m];
  end;
  CxeDepth := CxeDepth + 1;
  ret := 0;
  a := CxeScope;
  CxeScope := sc;
  m := CxeFrameBase;
  CxeFrameBase := base;
  sThis := CxeThisInit;
  CxeThisInit := newThis;
  sObj := CxeThisObj;
  CxeThisObj := newObj;
  sts := CxeThisSlot; stp := CxeThisPath;
  CxeThisSlot := ts; CxeThisPath := tp;
  sRet := CxeRetRef;
  CxeRetRef := (CtDType[f] >= 0) and (CtTKind[CtDType[f]] = ctkFunc) and (CtTSub[CtDType[f]] >= 0) and
               CtIsRef(CxtSubstType(CtTSub[CtDType[f]]));
  r := CxeExec(CtDBody[f], ret);
  CxeRetRef := sRet;
  CxeThisSlot := sts; CxeThisPath := stp;
  CxeThisInit := sThis;
  CxeThisObj := sObj;
  CxeFrameBase := m;
  CxeScope := a;
  CxeDepth := CxeDepth - 1;
  CxeEnvN := base;
  if r = cxeError then Exit;
  if (r = cxeNormal) and (CtDType[f] >= 0) and (CtTSub[CtDType[f]] = CtTBuiltin[ctbVoid]) then begin v := 0; Result := True; Exit; end;
  if r <> cxeReturn then begin Result := CxeFail(CtDName[f] + ' did not return a value'); Exit; end;
  if not CxeRehome(ret, base, 0) then Exit;
  if CxeIsRefVal(ret) then begin
    if wantRef then begin v := ret; Result := True; Exit; end;
    if not CxeRefOf(ret, k, j) or not CxeLvLoad(k, j, ret) then begin Result := CxeFail('a returned reference that has no value'); Exit; end;
  end;
  v := CxeWrap(ret, CtTSub[CtDType[f]]);
  { (unless the caller takes such a pointer: an argument, a subscript's base,
    a dereference's operand, `*std::max_element (arr, arr + 3)`) }
  if (CxeDepth = 0) and (CxeStrOk = 0) and CxeAnyPtr(v) then begin Result := CxeFail('a pointer into a constant array or string literal'); Exit; end;
  if (CxeObjOk = 0) and CxeObjOf(v, a) then begin Result := CxeFail('a class value'); Exit; end;
  Result := True;
end;

{ add class cls's fields (bases first), none with a value yet, to the
  object last made }
procedure CxeObjBlank(cls, depth: Integer);
var i, m: Integer;
begin
  if (cls < 0) or (depth > 16) or (CtDInner[cls] < 0) then Exit;
  for i := 0 to CtListLen(CtDBases[cls]) - 1 do begin
    m := CtUnqual(CxtSubstType(CtBType[CtListAt(CtDBases[cls], i)]));
    if (m >= 0) and (CtTKind[m] = ctkClass) then CxeObjBlank(CtTDecl[m], depth + 1);
  end;
  m := CtSFirst[CtDInner[cls]];
  while m >= 0 do begin
    if (CtDKind[m] = cdkField) and ((CtDFlags[m] and cdfStatic) = 0) then begin
      if CxeFldN >= Length(CxeFldDecl) then begin
        SetLength(CxeFldDecl, CxeFldN * 2 + 32); SetLength(CxeFldVal, CxeFldN * 2 + 32);
        SetLength(CxeFldKnown, CxeFldN * 2 + 32);
      end;
      CxeFldDecl[CxeFldN] := m; CxeFldVal[CxeFldN] := 0; CxeFldKnown[CxeFldN] := False;
      Inc(CxeFldN);
      Inc(CxeObjCount[CxeObjN - 1]);
    end;
    m := CtDNextInScope[m];
  end;
end;

{ did someone write a constructor for class cls? }
function CxeWroteCtor(cls: Integer): Boolean;
var m, f: Integer;
begin
  Result := False;
  if (cls < 0) or (CtDInner[cls] < 0) then Exit;
  m := CtSFirst[CtDInner[cls]];
  while m >= 0 do begin
    f := m;
    if (CtDKind[f] = cdkTemplate) and (CtDPattern[f] >= 0) then f := CtDPattern[f];
    if (CtDKind[f] = cdkFunc) and ((CtDFlags[f] and cdfCtor) <> 0) and ((CtDFlags[f] and cdfImplicit) = 0) then begin Result := True; Exit; end;
    m := CtDNextInScope[m];
  end;
end;

{ id: a class t object made by its written constructor called without
  arguments, when it has one that takes that }
function CxeObjMembers(cls, depth: Integer; var id: Integer): Boolean; forward;
function CxeObjDefault(cls, depth: Integer; var id: Integer): Boolean; forward;

{ constructor f was defaulted, or nobody wrote it }
function CxeNoBody(f: Integer): Boolean;
begin
  Result := (CtDBody[f] < 0) and ((CtDFlags[f] and cdfDeleted) = 0) and
            (((CtDFlags[f] and (cdfDefaulted or cdfImplicit)) <> 0) or
             ((CtDPattern[f] >= 0) and ((CtDFlags[CtDPattern[f]] and cdfDefaulted) <> 0)));
end;

function CxeWrittenDefault(t: Integer; var id: Integer): Boolean;
var c, m, p, n: Integer; ok: Boolean;
begin
  Result := False;
  c := CtTDecl[t];
  if (c < 0) or (CtDInner[c] < 0) then Exit;
  m := CtSFirst[CtDInner[c]];
  while m >= 0 do begin
    if (CtDKind[m] = cdkFunc) and ((CtDFlags[m] and cdfCtor) <> 0) and ((CtDFlags[m] and cdfImplicit) = 0) then begin
      { (a defaulted one has no parameter scope, nor has a member of a class
        template not instantiated yet: `constexpr std::variant<int, char> v;`) }
      ok := (CtDInner[m] >= 0) or ((CtDType[m] >= 0) and (CtListLen(CtTList[CtDType[m]]) = 0));
      p := -1;
      if CtDInner[m] >= 0 then p := CtSFirst[CtDInner[m]];
      while p >= 0 do begin
        if (CtDKind[p] = cdkParam) and (CtDBody[p] < 0) then ok := False;
        p := CtDNextInScope[p];
      end;
      if ok then begin
        { `C () = default;`: each base and member by default }
        if CxeNoBody(m) then begin Result := CxeObjMembers(c, 0, id); Exit; end;
        n := CtNode(cnkConstruct, CpP);
        CtNDecl[n] := m;
        CtNType[n] := t;
        Result := CxeObjValue(n, False, id);
        Exit;
      end;
    end;
    m := CtDNextInScope[m];
  end;
end;

{ id: an object of class cls as the implicit default constructor makes it:
  the default member initializers, other scalars 0 (reading one before it
  is assigned is an error g++ reports), classes with a written default
  constructor through that }
function CxeObjMembers(cls, depth: Integer; var id: Integer): Boolean;
var i, j, m, ow, sub, sSlot, sPath, sc: Integer; v: Int64; ok: Boolean;
begin
  Result := False;
  if (depth > 16) or (cls < 0) or (CtDInner[cls] < 0) then Exit;
  if CxeObjN >= Length(CxeObjFirst) then begin
    SetLength(CxeObjFirst, CxeObjN * 2 + 32); SetLength(CxeObjCount, CxeObjN * 2 + 32);
  end;
  id := CxeObjN; Inc(CxeObjN);
  CxeObjFirst[id] := CxeFldN; CxeObjCount[id] := 0;
  CxeObjBlank(cls, 0);
  sSlot := CxeThisSlot; sPath := CxeThisPath; sc := CxeScope;
  CxeEnvPush(-1, CxeObjTagged(id));
  CxeThisSlot := CxeEnvN - 1; CxeThisPath := 0;
  for j := 0 to CtListLen(CtDBases[cls]) - 1 do begin
    m := CtUnqual(CxtSubstType(CtBType[CtListAt(CtDBases[cls], j)]));
    if (CtTKind[m] <> ctkClass) or not CxeObjDefault(CtTDecl[m], depth + 1, sub) then Continue;
    for i := CxeObjFirst[sub] to CxeObjFirst[sub] + CxeObjCount[sub] - 1 do
      if CxeFldKnown[i] then CxeLvStore(CxeThisSlot, CxePathAdd(0, CxeFldDecl[i]), CxeFldVal[i]);
  end;
  for i := 0 to CxeObjCount[id] - 1 do begin
    m := CxeFldDecl[CxeObjFirst[id] + i];
    ow := -1;
    if CtDScope[m] >= 0 then ow := CtSOwner[CtDScope[m]];
    if ow <> cls then Continue;
    v := 0;
    if CxeIsArrayT(CtDType[m]) and not CtIsRef(CtDType[m]) then begin
      { `T d[N] {}` zeros, `T d[N]` uninitialized }
      CxeScope := CtDScope[m];
      if CxeHasInit(m) then ok := CxeArrayValue(CtDType[m], CtDBody[m], v) else ok := CxeArrayValue(CtDType[m], -1, v);
    end
    else if CxeHasInit(m) then begin
      CxeScope := CtDScope[m];
      Inc(CxeStrOk); Inc(CxeObjOk);
      ok := CxeEval(CtDBody[m], v);
      Dec(CxeStrOk); Dec(CxeObjOk);
    end
    else if CxeObjType(CtDType[m]) then begin
      sub := CtUnqual(CxtSubstType(CtDType[m]));
      if CxeWroteCtor(CtTDecl[sub]) then ok := CxeWrittenDefault(sub, sub)
      else ok := CxeObjDefault(CtTDecl[sub], depth + 1, sub);
      if ok then v := CxeObjTagged(sub);
    end
    else ok := ((ow < 0) or (CtDKind[ow] <> cdkUnion));
    if ok then CxeLvStore(CxeThisSlot, CxePathAdd(0, m), v);
  end;
  Result := CxeLvLoad(CxeThisSlot, 0, v) and CxeObjOf(v, id);
  CxeThisSlot := sSlot; CxeThisPath := sPath; CxeScope := sc;
  CxeEnvN := CxeEnvN - 1;
end;

function CxeObjDefault(cls, depth: Integer; var id: Integer): Boolean;
begin
  Result := False;
  if (depth > 16) or (cls < 0) or (CtDInner[cls] < 0) then Exit;
  if CxeWroteCtor(cls) then Result := CxeWrittenDefault(CtTyClass(cls), id)
  else Result := CxeObjMembers(cls, depth, id);
end;

{ evaluate n for its effects only: its value may be of any kind, a class
  too (`++i;` of a class whose operator returns *this) }
function CxeDiscard(n: Integer): Boolean;
var v: Int64;
begin
  Inc(CxeObjOk); Inc(CxeStrOk); Inc(CxeFltOk);
  Result := CxeEval(n, v);
  Dec(CxeObjOk); Dec(CxeStrOk); Dec(CxeFltOk);
end;

{ an if's or a loop's condition: an expression, or a declaration, which
  tests what it declares (B: a class object converted to bool) }
function CxeCondition(n: Integer; var c: Int64): Boolean;
var r: Int64;
begin
  Result := False;
  if CtNKind[n] <> cnkDeclStmt then begin Result := CxeEval(n, c); Exit; end;
  if CxeExec(n, r) <> cxeNormal then Exit;
  Inc(CxeStrOk);
  if CtNB[n] >= 0 then Result := CxeEval(CtNB[n], c)
  else Result := CxeLvLoad(CxeEnvN - 1, 0, c);
  Dec(CxeStrOk);
end;

{ is there a case label inside statement n that is not a direct one of the
  switch (Duff's device)? }
function CxeDeepCase(n, depth: Integer): Boolean;
var k: Integer;
begin
  Result := False;
  if n < 0 then Exit;
  if depth > 200 then begin Result := True; Exit; end;
  case CtNKind[n] of
    cnkCase, cnkDefault, cnkLabeled: Result := True;
    cnkCompound: begin
      k := CtNKid[n];
      while (k >= 0) and not Result do begin Result := CxeDeepCase(k, depth + 1); k := CtNNext[k]; end;
    end;
    cnkIf: Result := CxeDeepCase(CtNB[n], depth + 1) or CxeDeepCase(CtNC[n], depth + 1);
    cnkWhile, cnkDo, cnkFor, cnkRangeFor, cnkTry: Result := CxeDeepCase(CtNB[n], depth + 1);
  end;
end;

{ run a switch whose condition is c }
function CxeSwitch(body: Integer; c: Int64; var ret: Int64): Integer;
var k, n, start, dflt, base: Integer; a, b: Int64;
begin
  Result := cxeError;
  if (body < 0) or (CtNKind[body] <> cnkCompound) then begin CxeFail('a switch without a block'); Exit; end;
  start := -1; dflt := -1;
  k := CtNKid[body];
  while k >= 0 do begin
    n := k;
    while (n >= 0) and (CtNKind[n] in [cnkCase, cnkDefault]) do begin
      if CtNKind[n] = cnkDefault then dflt := k
      else begin
        if not CxeEval(CtNA[n], a) then Exit;
        b := a;
        if (CtNC[n] >= 0) and not CxeEval(CtNC[n], b) then Exit;
        if (start < 0) and (c >= a) and (c <= b) then start := k;
      end;
      n := CtNB[n];
    end;
    if CxeDeepCase(n, 0) then begin CxeFail('a case label inside another statement'); Exit; end;
    k := CtNNext[k];
  end;
  if start < 0 then start := dflt;
  Result := cxeNormal;
  base := CxeEnvN;
  while (start >= 0) and (Result = cxeNormal) do begin
    n := start;
    while (n >= 0) and (CtNKind[n] in [cnkCase, cnkDefault]) do n := CtNB[n];
    Result := CxeExec(n, ret);
    start := CtNNext[start];
  end;
  CxeEnvN := base;
  if Result = cxeBreak then Result := cxeNormal;
end;

function CxeExec(s: Integer; var ret: Int64): Integer;
var k, base, r: Integer; c, v: Int64;
begin
  Result := cxeError;
  CxeSteps := CxeSteps + 1;
  if CxeSteps > CxeMaxSteps then begin CxeFail('constexpr evaluation took too many steps'); Exit; end;
  if s < 0 then begin Result := cxeNormal; Exit; end;
  case CtNKind[s] of
    cnkCompound: begin
      base := CxeEnvN;
      k := CtNKid[s];
      Result := cxeNormal;
      while (k >= 0) and (Result = cxeNormal) do begin
        Result := CxeExec(k, ret);
        k := CtNNext[k];
      end;
      CxeEnvN := base;
    end;
    cnkExprStmt:
      if (CtNA[s] < 0) or CxeDiscard(CtNA[s]) then Result := cxeNormal;
    cnkDeclStmt: begin
      k := CtNKid[s];
      Result := cxeNormal;
      while k >= 0 do begin
        v := 0;
        if (CtNDecl[k] >= 0) and (CtDType[CtNDecl[k]] >= 0) and (CtTKind[CtUnqual(CtDType[CtNDecl[k]])] = ctkArray) and
           ((CtDFlags[CtNDecl[k]] and cdfStatic) = 0) and CxeArrayValue(CtDType[CtNDecl[k]], CtNA[k], v) then begin
          CxeEnvPush(CtNDecl[k], v);
          k := CtNNext[k];
          Continue;
        end;
        { a local array with a braced or string initializer: its elements
          are read through the subscript (CxeIndex), the declaration binds
          no scalar (libstdc++'s __find_uniq_type_in_pack:
          `constexpr bool __found[__sz] = { __is_same(_Tp, _Types)... };`) }
        if (CtNA[k] >= 0) and (CtNDecl[k] >= 0) and (CtDType[CtNDecl[k]] >= 0) and
           (CtTKind[CtUnqual(CtDType[CtNDecl[k]])] = ctkArray) and
           ((CtNKind[CtNA[k]] = cnkInitList) or (CtNKind[CtNA[k]] = cnkStrLit)) then begin
          if CtDBody[CtNDecl[k]] < 0 then CtDBody[CtNDecl[k]] := CtNA[k];
          CxeEnvPush(CtNDecl[k], 0);
          k := CtNNext[k];
          Continue;
        end;
        { a braced list as a std::initializer_list: a pointer to its first
          element, as an argument of that type is }
        if (CtNA[k] >= 0) and (CtNDecl[k] >= 0) and CxeObjType(CtDType[CtNDecl[k]]) and
           (CtDName[CtTDecl[CtUnqual(CtNonRef(CxtSubstType(CtDType[CtNDecl[k]])))]] = 'initializer_list') then begin
          Inc(CxeStrOk);
          r := Ord(CxeEval(CtNA[k], v));
          Dec(CxeStrOk);
          if r = 0 then begin Result := cxeError; Exit; end;
          CxeEnvPush(CtNDecl[k], v);
          k := CtNNext[k];
          Continue;
        end;
        if (CtNA[k] >= 0) and (CtNDecl[k] >= 0) and (CtDType[CtNDecl[k]] >= 0) and CtIsRef(CxtSubstType(CtDType[CtNDecl[k]])) and
           (CtNCat[CtNA[k]] in [ccLvalue, ccXvalue]) then begin
          c := CxePlace(CtNA[k], False, r, base);
          if c < 0 then begin Result := cxeError; Exit; end;
          if (c = 1) and CxeLvLoad(r, base, v) then begin
            CxeEnvPush(CtNDecl[k], v);
            CxeEnvRef[CxeEnvN - 1] := r; CxeEnvPath[CxeEnvN - 1] := base;
            k := CtNNext[k];
            Continue;
          end;
          v := 0;
        end;
        if (CtNA[k] >= 0) and (CtNDecl[k] >= 0) and CxeObjType(CtDType[CtNDecl[k]]) then begin
          Inc(CxeObjOk);
          r := Ord(CxeEval(CtNA[k], v));
          Dec(CxeObjOk);
          if r = 0 then begin Result := cxeError; Exit; end;
        end
        else if (CtNA[k] < 0) and (CtNDecl[k] >= 0) and (CtDType[CtNDecl[k]] >= 0) and CxeObjType(CtDType[CtNDecl[k]]) then begin
          if CxeObjDefault(CtTDecl[CtUnqual(CtNonRef(CxtSubstType(CtDType[CtNDecl[k]])))], 0, r) then v := CxeObjTagged(r);
        end
        else if (CtNA[k] >= 0) and (CtNDecl[k] >= 0) and (CtDType[CtNDecl[k]] >= 0) and CtIsRef(CtDType[CtNDecl[k]]) and
                CxeIsArrayT(CtDType[CtNDecl[k]]) and CxeLvOf(CtNA[k], False, r, base) and CxeLvLoad(r, base, v) then
        begin
          CxeEnvPush(CtNDecl[k], v);
          CxeEnvRef[CxeEnvN - 1] := r; CxeEnvPath[CxeEnvN - 1] := base;
          k := CtNNext[k];
          Continue;
        end
        else if CtNA[k] >= 0 then begin
          Inc(CxeStrOk);
          r := Ord(CxeEval(CtNA[k], v));
          Dec(CxeStrOk);
          if r = 0 then begin Result := cxeError; Exit; end;
        end;
        CxeEnvPush(CtNDecl[k], CxeWrap(v, CtDType[CtNDecl[k]]));
        if (CtNA[k] >= 0) and (CtNDecl[k] >= 0) and (CtDType[CtNDecl[k]] >= 0) then begin
          c := Ord(CxeLvOf(CtNA[k], False, r, base));
          CxeBindRef(CxeEnvN - 1, r, base, CxtSubstType(CtDType[CtNDecl[k]]), c <> 0, CtNA[k]);
        end;
        k := CtNNext[k];
      end;
    end;
    cnkReturn: if CtNA[s] < 0 then Result := cxeReturn
               else begin
                 { a function returning a reference: the place, if it
                   outlives the call }
                 k := 0;
                 if CxeRetRef then k := CxePlace(CtNA[s], False, r, base);
                 if k < 0 then Exit;
                 if (k = 1) and (r < CxeFrameBase) and not CxeEnvOpaque[r] then begin
                   ret := CxeMakeRef(r, base);
                   Result := cxeReturn;
                 end
                 else if k = 1 then begin
                   if CxeLvLoad(r, base, ret) then Result := cxeReturn else CxeFail('a returned reference that has no value');
                 end
                 else begin
                   c := Ord((CtNType[CtNA[s]] >= 0) and CxeObjType(CtNType[CtNA[s]]));
                   if c = 1 then Inc(CxeObjOk);
                   if CxeEval(CtNA[s], ret) then Result := cxeReturn;
                   if c = 1 then Dec(CxeObjOk);
                 end;
               end;
    cnkIf: begin
      base := CxeEnvN;
      if CtNKid[s] >= 0 then begin r := CxeExec(CtNKid[s], ret); if r <> cxeNormal then Exit; end;
      if not CxeCondition(CtNA[s], c) then begin CxeEnvN := base; Exit; end;
      if CxeTruth(c) then Result := CxeExec(CtNB[s], ret)
      else if CtNC[s] >= 0 then Result := CxeExec(CtNC[s], ret)
      else Result := cxeNormal;
      CxeEnvN := base;
    end;
    cnkWhile: begin
      Result := cxeNormal;
      base := CxeEnvN;
      while True do begin
        CxeEnvN := base;
        if not CxeCondition(CtNA[s], c) then begin Result := cxeError; Exit; end;
        if not CxeTruth(c) then Break;
        r := CxeExec(CtNB[s], ret);
        if (r = cxeReturn) or (r = cxeError) then begin Result := r; Exit; end;
        if r = cxeBreak then Break;
      end;
    end;
    cnkDo: begin
      Result := cxeNormal;
      repeat
        r := CxeExec(CtNB[s], ret);
        if (r = cxeReturn) or (r = cxeError) then begin Result := r; Exit; end;
        if r = cxeBreak then Break;
        if not CxeEval(CtNA[s], c) then begin Result := cxeError; Exit; end;
      until not CxeTruth(c);
    end;
    cnkFor: begin
      base := CxeEnvN;
      Result := cxeNormal;
      if CtNKid[s] >= 0 then begin r := CxeExec(CtNKid[s], ret); if r <> cxeNormal then begin Result := r; CxeEnvN := base; Exit; end; end;
      while True do begin
        c := 1;
        if (CtNA[s] >= 0) and not CxeCondition(CtNA[s], c) then begin Result := cxeError; Break; end;
        if not CxeTruth(c) then Break;
        r := CxeExec(CtNB[s], ret);
        if (r = cxeReturn) or (r = cxeError) then begin Result := r; Break; end;
        if r = cxeBreak then Break;
        if (CtNC[s] >= 0) and not CxeDiscard(CtNC[s]) then begin Result := cxeError; Break; end;
      end;
      CxeEnvN := base;
    end;
    cnkSwitch: begin
      base := CxeEnvN;
      if CtNKid[s] >= 0 then begin r := CxeExec(CtNKid[s], ret); if r <> cxeNormal then Exit; end;
      if CxeEval(CtNA[s], c) then Result := CxeSwitch(CtNB[s], c, ret);
      CxeEnvN := base;
    end;
    cnkBreak: Result := cxeBreak;
    cnkContinue: Result := cxeContinue;
    cnkStaticAssert: Result := cxeNormal;
  else
    CxeFail('a statement constexpr evaluation does not handle yet (kind ' + CtIntS(CtNKind[s]) + ')');
  end;
end;

{ ---- expressions ---- }

{ the type of n for evaluation: sema's, substituted under the current
  context; a pattern's initializer is not analysed, so an untyped node's
  type follows C's rules (comparisons bool, sizeof unsigned long, the
  usual arithmetic conversions; int when nothing is known) }
function CxeTypeOf(n: Integer): Integer;
var a, b, ba, bb: Integer; sa, sb, sf: Boolean; op: AnsiString;
begin
  Result := CtTBuiltin[ctbInt];
  if n < 0 then Exit;
  if CtNType[n] >= 0 then begin Result := CxtSubstType(CtNType[n]); Exit; end;
  case CtNKind[n] of
    cnkBoolLit: Result := CtTBuiltin[ctbBool];
    cnkSizeof, cnkAlignof: Result := CtTBuiltin[ctbULong];
    cnkName: begin
      { a name sema left unresolved (R::den of a dependent R, folded in a
        template argument under substitution): the entity it names now.
        Taken as int, ratio_multiply's R1::den * 60 (nano by minutes)
        overflowed and ratio<1, 0> divided by zero (to_time_t in cmake's
        cmXMLWriter) }
      a := CtNDecl[n];
      if a < 0 then a := CxeTemplateName(n);
      if (a >= 0) and (CtDType[a] >= 0) then Result := CxtSubstType(CtDType[a]);
    end;
    cnkCall: begin
      { a call sema left untyped (a default template argument, `bool
        Enabled = (Num <= max_value<long long> () / 10)` in fmt's
        count_fractional_digits): the callee's return type. Taken as int,
        LLONG_MAX / 10 overflowed, the default did not fold, the instance
        kept two of its four arguments, and its initializer's N was not
        declared (fmt chrono.h; libstdc++'s __static_gcd became its own
        base, and pxx overflowed its stack) }
      sf := CxtSubstFailed;
      a := CxeCallee(n);
      CxtSubstFailed := sf;
      if (a >= 0) and (CtDType[a] >= 0) and (CtTKind[CtUnqual(CtDType[a])] = ctkFunc) and
         (CtTSub[CtUnqual(CtDType[a])] >= 0) and not CtIsDependent(CtTSub[CtUnqual(CtDType[a])]) then
        Result := CtNonRef(CtTSub[CtUnqual(CtDType[a])]);
    end;
    cnkUnary: if CtNOp[n] = '!' then Result := CtTBuiltin[ctbBool] else Result := CxeTypeOf(CtNA[n]);
    cnkCond: Result := CxeTypeOf(CtNB[n]);
    cnkComma: Result := CxeTypeOf(CtNB[n]);
    cnkBinary: begin
      op := CtNOp[n];
      if (op = '<') or (op = '>') or (op = '<=') or (op = '>=') or (op = '==') or (op = '!=') or
         (op = '&&') or (op = '||') then begin Result := CtTBuiltin[ctbBool]; Exit; end;
      a := CxeTypeOf(CtNA[n]);
      if (op = '<<') or (op = '>>') then b := a else b := CxeTypeOf(CtNB[n]);
      if not CxeIntInfo(a, ba, sa) then Exit;
      if not CxeIntInfo(b, bb, sb) then Exit;
      if ba < 32 then begin ba := 32; sa := True; end;
      if bb < 32 then begin bb := 32; sb := True; end;
      if bb > ba then begin ba := bb; sa := sb; end
      else if (bb = ba) and not sb then sa := False;
      if ba > 32 then begin
        if sa then Result := CtTBuiltin[ctbLong] else Result := CtTBuiltin[ctbULong];
      end else if not sa then Result := CtTBuiltin[ctbUInt];
    end;
  end;
end;


{ does the skipped operand n of && or || substitute? Only an unresolved
  name counts against it: one that is merely not a constant (a call of a
  non-constexpr function) is fine where it is never evaluated }
function CxeSkippedSubstOk(n: Integer): Boolean;
var b: Int64; why: AnsiString;
begin
  why := CxeWhy;
  CxeWhy := '';
  Result := True;
  if not CxeEval(n, b) and (Copy(CxeWhy, 1, 19) = 'an unresolved name:') then Result := False;
  if Result then CxeWhy := why;
end;

{ a floating operand's value: literals, casts and the arithmetic of
  them, and an integral constant converted. Enough for libstdc++'s
  __is_signed_helper<_Tp, true> : __bool_constant<_Tp(-1) < _Tp(0)>:
  is_signed<double> was is_signed<false> and, under nlohmann's
  is_compatible_number_integer_type, the substitution ran away
  (template instantiation depth exceeds 600 in 8 unit tests) }
function CxeIsFloatNode(n: Integer): Boolean;
var t: Integer;
begin
  Result := False;
  if n < 0 then Exit;
  if CtNKind[n] = cnkFloatLit then begin Result := True; Exit; end;
  { (e) before sema: a comma node with no A }
  if (CtNType[n] < 0) and (CtNKind[n] = cnkComma) and (CtNB[n] >= 0) then begin Result := CxeIsFloatNode(CtNB[n]); Exit; end;
  { arithmetic with a floating operand, where sema left no type }
  if (CtNType[n] < 0) and (CtNKind[n] = cnkUnary) and (CtNDecl[n] < 0) and ((CtNOp[n] = '-') or (CtNOp[n] = '+')) then
  begin Result := CxeIsFloatNode(CtNA[n]); Exit; end;
  if (CtNType[n] < 0) and (CtNKind[n] = cnkBinary) and (CtNDecl[n] < 0) and
     ((CtNOp[n] = '+') or (CtNOp[n] = '-') or (CtNOp[n] = '*') or (CtNOp[n] = '/')) then
  begin Result := CxeIsFloatNode(CtNA[n]) or CxeIsFloatNode(CtNB[n]); Exit; end;
  t := CxeTypeOf(n);
  if t >= 0 then t := CtUnqual(CtNonRef(t));
  Result := CtIsFloating(t);
end;

{ is a node float (not double) or integral: an operand that keeps the
  usual arithmetic conversions at float }
function CxeIsFloatOnly(n: Integer): Boolean;
var t: Integer;
begin
  Result := False;
  if n < 0 then Exit;
  if CtNKind[n] = cnkFloatLit then
  begin
    Result := (CtNStr[n] <> '') and (CtNStr[n][Length(CtNStr[n])] in ['f', 'F']); Exit;
  end;
  if (CtNType[n] < 0) and (CtNKind[n] = cnkComma) and (CtNB[n] >= 0) then begin Result := CxeIsFloatOnly(CtNB[n]); Exit; end;
  if (CtNType[n] < 0) and (CtNKind[n] = cnkUnary) and (CtNDecl[n] < 0) then begin Result := CxeIsFloatOnly(CtNA[n]); Exit; end;
  if (CtNType[n] < 0) and (CtNKind[n] = cnkBinary) and (CtNDecl[n] < 0) then
  begin Result := CxeIsFloatOnly(CtNA[n]) and CxeIsFloatOnly(CtNB[n]); Exit; end;
  t := CxeTypeOf(n);
  if t >= 0 then t := CtUnqual(CtNonRef(t));
  Result := (t >= 0) and (CtTKind[t] = ctkBuiltin) and ((CtTB[t] = ctbFloat) or not CtIsFloating(t));
end;

function CxeEvalF(n: Integer; var d: Double): Boolean; forward;

{ a floating value returned by a call: a constexpr function of no
  arguments whose body is one return statement (numeric_limits<float>::
  max (), `return __FLT_MAX__;`). nlohmann's binary_reader
  may_overflow_number_float<NumberType> () compares two such maxima as
  long double; it folded to nothing, and set_chars_read
  (pos, integral_constant<bool, may_overflow_number_float<N> ()>{}) had
  no viable overload (unit-allocator). -1 when not that shape }
function CxeEvalFCall(n: Integer; var d: Double): Integer;
var f, b, r, sc, c: Integer;
begin
  Result := -1;
  if CtNKid[n] >= 0 then Exit;
  f := CtNDecl[n];
  if f < 0 then begin
    { a parenthesized callee, `(std::numeric_limits<T>::max) ()` (the
      Windows max macro guard): the name inside }
    c := CtNA[n];
    while (c >= 0) and (CtNKind[c] = cnkComma) and (CtNA[c] < 0) and (CtNB[c] >= 0) do c := CtNB[c];
    if (c >= 0) and (CtNKind[c] = cnkName) and (CtNDecl[c] >= 0) and (CtDKind[CtNDecl[c]] = cdkFunc) then f := CtNDecl[c]
    else if (c >= 0) and (c <> CtNA[n]) then begin
      r := CtNA[n];
      CtNA[n] := c;
      f := CxeCallee(n);
      CtNA[n] := r;
    end else f := CxeCallee(n);
  end;
  if (f < 0) or (CtDKind[f] <> cdkFunc) then Exit;
  if (CtDBody[f] < 0) and (CtDPattern[f] >= 0) then CxtInstantiateFunc(f);
  if ((CtDFlags[f] and cdfConstexpr) = 0) or (CtDBody[f] < 0) then Exit;
  if (CtDType[f] < 0) or (CtTKind[CtDType[f]] <> ctkFunc) or not CtIsFloating(CtUnqual(CtNonRef(CtTSub[CtDType[f]]))) then Exit;
  b := CtDBody[f];
  if (CtNKind[b] <> cnkCompound) or (CtNKid[b] < 0) or (CtNNext[CtNKid[b]] >= 0) then Exit;
  r := CtNKid[b];
  if (CtNKind[r] <> cnkReturn) or (CtNA[r] < 0) then Exit;
  if Assigned(CxeAnalyseHook) then CxeAnalyseHook(f);
  if CxeDepth >= CxeMaxDepth then Exit;
  sc := CxeScope;
  if CtDInner[f] >= 0 then CxeScope := CtDInner[f];
  Inc(CxeDepth);
  if CxeEvalF(CtNA[r], d) then Result := 1 else Result := 0;
  Dec(CxeDepth);
  CxeScope := sc;
  if (Result = 1) and (CtTB[CtUnqual(CtNonRef(CtTSub[CtDType[f]]))] = ctbFloat) then d := Single(d);
end;

function CxeEvalF(n: Integer; var d: Double): Boolean;
var a: Int64; t, k: Integer; d2: Double; op, fs: AnsiString;
begin
  Result := False;
  if n < 0 then begin Result := CxeFail('no expression'); Exit; end;
  case CtNKind[n] of
    cnkCall:
      begin
        k := CxeEvalFCall(n, d);
        if k >= 0 then begin Result := k = 1; Exit; end;
      end;
    cnkFloatLit:
      begin
        { from the spelling (CtNFVal is not filled in): digit separators
          and the f/l suffix dropped; a hex float is not evaluated }
        fs := '';
        for k := 1 to Length(CtNStr[n]) do
          if not (CtNStr[n][k] in ['''', 'f', 'F', 'l', 'L']) then fs := fs + CtNStr[n][k];
        if (Length(fs) > 1) and (fs[1] = '0') and (fs[2] in ['x', 'X']) then begin Result := CxeFail('a hex floating literal'); Exit; end;
        Val(fs, d, k);
        if k <> 0 then begin Result := CxeFail('a floating literal'); Exit; end;
        if (CtNStr[n] <> '') and (CtNStr[n][Length(CtNStr[n])] in ['f', 'F']) then d := Single(d);
        Result := True; Exit;
      end;
    cnkUnary:
      if (CtNDecl[n] < 0) and ((CtNOp[n] = '-') or (CtNOp[n] = '+')) then
      begin
        if not CxeEvalF(CtNA[n], d) then Exit;
        if CtNOp[n] = '-' then d := -d;
        Result := True; Exit;
      end;
    cnkBinary:
      begin
        op := CtNOp[n];
        if (CtNDecl[n] < 0) and ((op = '+') or (op = '-') or (op = '*') or (op = '/')) and
           (CxeIsFloatNode(CtNA[n]) or CxeIsFloatNode(CtNB[n])) then
        begin
          if not CxeEvalF(CtNA[n], d) then Exit;
          if not CxeEvalF(CtNB[n], d2) then Exit;
          if op = '+' then d := d + d2
          else if op = '-' then d := d - d2
          else if op = '*' then d := d * d2
          else begin
            if d2 = 0 then begin Result := CxeFail('a floating division by zero'); Exit; end;
            d := d / d2;
          end;
          { float op float (or an integer) is float: rounded to it }
          if CxeIsFloatOnly(CtNA[n]) and CxeIsFloatOnly(CtNB[n]) then d := Single(d);
          Result := True; Exit;
        end;
      end;
    cnkComma:
      begin
        { a parenthesized operand, (2.5), is a comma node with no A }
        if CtNA[n] >= 0 then
          if CxeIsFloatNode(CtNA[n]) then begin if not CxeEvalF(CtNA[n], d) then Exit; end
          else if not CxeEval(CtNA[n], a) then Exit;
        Result := CxeEvalF(CtNB[n], d); Exit;
      end;
    cnkCast:
      begin
        t := CxtSubstType(CtNType[n]);
        if t >= 0 then t := CtUnqual(CtNonRef(t));
        k := CtNA[n];
        if k < 0 then k := CtNKid[n];
        if CtIsFloating(t) and (k >= 0) and (CtNNext[k] < 0) then
        begin
          if not CxeEvalF(k, d) then Exit;
          if CtTB[t] = ctbFloat then d := Single(d);
          Result := True; Exit;
        end;
      end;
  end;
  if CxeIsFloatNode(n) then begin
    if not (CtNKind[n] in [cnkName, cnkMember, cnkIndex, cnkAssign, cnkCond, cnkCall, cnkUnary]) then begin
      Result := CxeFail('a floating value'); Exit;
    end;
    { a stored one }
    Inc(CxeFltOk);
    Result := CxeEval(n, a);
    Dec(CxeFltOk);
    if Result then
      if CxeIsFlt(a) then d := CxeFltVal[Integer(QWord(a) and $FFFFFFFF)] else d := a;
    Exit;
  end;
  if not CxeEval(n, a) then Exit;
  t := CxeTypeOf(n);
  if (t >= 0) and CxeIsUnsigned(CtUnqual(CtNonRef(t))) then d := QWord(a) else d := a;
  Result := True;
end;

function CxeBinary(n: Integer; var v: Int64): Boolean;
var op: AnsiString; a, b: Int64; t, lt, bits, k: Integer; uns, signed, ptrs: Boolean; ua, ub: QWord; fa, fb: Double;
begin
  Result := False;
  op := CtNOp[n];
  if CtNDecl[n] >= 0 then begin Result := CxeFail('an overloaded operator ' + op); Exit; end;
  { a comparison of floating operands (CxeEvalF) }
  if ((op = '<') or (op = '>') or (op = '<=') or (op = '>=') or (op = '==') or (op = '!=')) and
     (CxeIsFloatNode(CtNA[n]) or CxeIsFloatNode(CtNB[n])) then
  begin
    if not CxeEvalF(CtNA[n], fa) then Exit;
    if not CxeEvalF(CtNB[n], fb) then Exit;
    if op = '<' then v := Ord(fa < fb)
    else if op = '>' then v := Ord(fa > fb)
    else if op = '<=' then v := Ord(fa <= fb)
    else if op = '>=' then v := Ord(fa >= fb)
    else if op = '==' then v := Ord(fa = fb)
    else v := Ord(fa <> fb);
    Result := True; Exit;
  end;
  { && and || take only their operands' truth: a string literal is a
    non-null pointer there (assert's `(Align != 0u && "Align can't be 0.")`
    in a constexpr function: llvm TrailingObjects' FixedSizeStorage
    `enum { Size = totalSizeToAlloc<Tys...> (Counts...) }` through
    alignTo/divideCeil did not fold) }
  { and a comparison or a difference takes pointers }
  ptrs := (op = '==') or (op = '!=') or (op = '<') or (op = '>') or (op = '<=') or (op = '>=') or (op = '-') or (op = '+');
  if (op = '&&') or (op = '||') or ptrs then
  begin
    Inc(CxeStrOk);
    k := Ord(CxeEval(CtNA[n], a));
    Dec(CxeStrOk);
    if k = 0 then Exit;
  end
  else if not CxeEval(CtNA[n], a) then Exit;
  { short circuit. Under a template's arguments the skipped operand is
    still substituted ([temp.deduct]/7: the whole expression, whatever
    its value): a name in it that no longer resolves makes the whole
    fail, as it would unskipped. llvm's function_ref (Callable &&,
    enable_if_t<is_void<Ret>::value || is_convertible<decltype
    (declval<Callable> () (declval<Params> ()...)), Ret>::value> *) took
    a string literal, and OStream::rawValue (const char *) was ambiguous
    with rawValue (StringRef) (JSON.cpp:264) }
  if ((op = '&&') and (a = 0)) or ((op = '||') and (a <> 0)) then
    if (CxtCtxN > 0) and CxeCtxArgsKnown and not CxeSkippedSubstOk(CtNB[n]) then Exit;
  if op = '&&' then begin
    if a = 0 then begin v := 0; Result := True; Exit; end;
    Inc(CxeStrOk); k := Ord(CxeEval(CtNB[n], b)); Dec(CxeStrOk);
    if k = 0 then Exit;
    v := Ord(b <> 0); Result := True; Exit;
  end;
  if op = '||' then begin
    if a <> 0 then begin v := 1; Result := True; Exit; end;
    Inc(CxeStrOk); k := Ord(CxeEval(CtNB[n], b)); Dec(CxeStrOk);
    if k = 0 then Exit;
    v := Ord(b <> 0); Result := True; Exit;
  end;
  if ptrs then Inc(CxeStrOk);
  k := Ord(CxeEval(CtNB[n], b));
  if ptrs then Dec(CxeStrOk);
  if k = 0 then Exit;
  if (CxeIsPtr(a) or CxeIsPtr(b)) and (op <> '==') and (op <> '!=') then begin
    Result := CxePtrBinary(op, a, b, v);
    if not Result then Result := CxeFail('a pointer ' + op + ' outside one array');
    if Result and (CxeDepth = 0) and (CxeStrOk = 0) and CxeAnyPtr(v) then Result := CxeFail('a pointer into a constant array or string literal');
    Exit;
  end;
  t := CxeTypeOf(n);                      { the result type (comparisons: bool) }
  lt := CxeTypeOf(CtNA[n]);               { after the usual conversions sema applied, the operand type }
  if (op = '<') or (op = '>') or (op = '<=') or (op = '>=') or (op = '==') or (op = '!=') then begin
    uns := CxeIsUnsigned(lt) or CxeIsUnsigned(CxeTypeOf(CtNB[n]));
    ua := QWord(a); ub := QWord(b);
    if op = '==' then v := Ord(a = b)
    else if op = '!=' then v := Ord(a <> b)
    else if uns then begin
      if op = '<' then v := Ord(ua < ub) else if op = '>' then v := Ord(ua > ub)
      else if op = '<=' then v := Ord(ua <= ub) else v := Ord(ua >= ub);
    end else begin
      if op = '<' then v := Ord(a < b) else if op = '>' then v := Ord(a > b)
      else if op = '<=' then v := Ord(a <= b) else v := Ord(a >= b);
    end;
    Result := True; Exit;
  end;
  uns := CxeIsUnsigned(t);
  if not CxeIntInfo(t, bits, signed) then begin Result := CxeFail('a non-integral ' + op); Exit; end;
  if op = '+' then v := Int64(QWord(a) + QWord(b))
  else if op = '-' then v := Int64(QWord(a) - QWord(b))
  else if op = '*' then v := Int64(QWord(a) * QWord(b))
  else if (op = '/') or (op = '%') then begin
    if b = 0 then begin Result := CxeFail('division by zero'); Exit; end;
    if uns then begin
      if op = '/' then v := Int64(QWord(CxeWrap(a, t)) div QWord(CxeWrap(b, t)))
      else v := Int64(QWord(CxeWrap(a, t)) mod QWord(CxeWrap(b, t)));
    end else begin
      if (b = -1) and (a = Low(Int64)) then begin Result := CxeFail('signed overflow'); Exit; end;
      if op = '/' then v := a div b else v := a mod b;
    end;
  end
  else if (op = '<<') or (op = '>>') then begin
    if (b < 0) or (b >= bits) then begin Result := CxeFail('a shift out of range'); Exit; end;
    { 1 << 31: a non-negative value whose result fits the unsigned type is
      that, converted (C++11 to C++17, [expr.shift]/2): gcc system.h's
      INTTYPE_MINIMUM (int) }
    if (op = '<<') and (not uns) and (a >= 0) and (bits <= 64) and ((QWord(a) shr (bits - b - 1)) <= 1) then begin
      v := CxeWrap(Int64(QWord(a) shl b), t);
      Result := True; Exit;
    end;
    if op = '<<' then v := Int64(QWord(a) shl b)
    else if uns then v := Int64(QWord(CxeWrap(a, t)) shr b)
    else v := CxeSar(a, b);
    t := CtNType[n];
  end
  else if op = '&' then v := a and b
  else if op = '|' then v := a or b
  else if op = '^' then v := a xor b
  else begin Result := CxeFail('operator ' + op); Exit; end;
  { signed overflow is not a constant; unsigned wraps }
  if (not uns) and (op <> '&') and (op <> '|') and (op <> '^') and (op <> '>>') then begin
    if (op = '+') and (((a >= 0) and (b > 0) and (v < a)) or ((a < 0) and (b < 0) and (v >= a))) then begin
      Result := CxeFail('signed overflow'); Exit;
    end;
    if not CxeFits(v, t) then begin Result := CxeFail('signed overflow'); Exit; end;
  end;
  v := CxeWrap(v, t);
  if ptrs and (CxeDepth = 0) and (CxeStrOk = 0) and CxeAnyPtr(v) then begin Result := CxeFail('a pointer into a constant array or string literal'); Exit; end;
  Result := True;
end;

{ v: an array of type t made from init, a braced list or a string literal;
  init -1 leaves it uninitialized, -2 makes it zeros. False when it is not
  one the evaluator models (a pack expansion among the elements) }
function CxeArrayValue(t, init: Integer; var v: Int64): Boolean;
var et, k, i, cnt, id: Integer; vals: TCxeVals; known: TCxeBools; ok: Boolean;
begin
  Result := False;
  t := CtUnqual(CtNonRef(CxtSubstType(t)));
  if (t < 0) or (CtTKind[t] <> ctkArray) or (CtTSub[t] < 0) then Exit;
  while (init >= 0) and (((CtNKind[init] = cnkCast) and (CtNA[init] >= 0)) or
        ((CtNKind[init] = cnkComma) and (CtNA[init] < 0) and (CtNB[init] >= 0))) do
    if CtNKind[init] = cnkCast then init := CtNA[init] else init := CtNB[init];
  if (init >= 0) and not (CtNKind[init] in [cnkInitList, cnkStrLit]) then Exit;
  et := CtUnqual(CtTSub[t]);
  cnt := CtTN[t];
  if (init >= 0) and (CtNKind[init] = cnkInitList) and (CtNKid[init] >= 0) and (CtNNext[CtNKid[init]] < 0) and
     (CtNKind[CtNKid[init]] = cnkStrLit) and not (CtTKind[et] in [ctkPtr, ctkClass, ctkArray]) then init := CtNKid[init];
  if (init >= 0) and (CtNKind[init] = cnkStrLit) and (CtNIVal[init] > 1) then Exit;
  if cnt < 0 then begin
    if init < 0 then Exit;
    if CtNKind[init] = cnkStrLit then cnt := Length(CtNStr[init]) + 1 else cnt := CtKidCount(init);
  end;
  if (cnt > CxeArrMax) or (CxeFldN > 20000000) then Exit;
  SetLength(vals, cnt + 1); SetLength(known, cnt + 1);
  k := -1;
  if (init >= 0) and (CtNKind[init] = cnkInitList) then k := CtNKid[init];
  for i := 0 to cnt - 1 do begin
    vals[i] := 0; known[i] := True;
    if (init >= 0) and (CtNKind[init] = cnkStrLit) then begin
      if i < Length(CtNStr[init]) then vals[i] := CxeWrap(Ord(CtNStr[init][i + 1]), et);
      Continue;
    end;
    if k >= 0 then begin
      if CtNKind[k] = cnkPackExpand then Exit;
      if CtTKind[et] = ctkArray then ok := CxeArrayValue(et, k, vals[i])
      else begin
        Inc(CxeStrOk); Inc(CxeObjOk);
        ok := CxeEval(k, vals[i]);
        Dec(CxeStrOk); Dec(CxeObjOk);
        if ok and not CxeObjOf(vals[i], id) and not CxeAnyPtr(vals[i]) then vals[i] := CxeWrap(vals[i], et);
      end;
      if not ok then Exit;
      k := CtNNext[k];
    end
    else if CtTKind[et] = ctkArray then begin
      if init >= 0 then known[i] := CxeArrayValue(et, -2, vals[i]) else known[i] := CxeArrayValue(et, init, vals[i]);
    end
    else if CtTKind[et] = ctkClass then begin
      known[i] := CxeObjDefault(CtTDecl[et], 1, id);
      if known[i] then vals[i] := CxeObjTagged(id);
    end
    else known[i] := init <> -1;
  end;
  if CxeFldN + cnt > Length(CxeFldDecl) then begin
    SetLength(CxeFldDecl, (CxeFldN + cnt) * 2); SetLength(CxeFldVal, (CxeFldN + cnt) * 2);
    SetLength(CxeFldKnown, (CxeFldN + cnt) * 2);
  end;
  if CxeObjN >= Length(CxeObjFirst) then begin
    SetLength(CxeObjFirst, CxeObjN * 2 + 32); SetLength(CxeObjCount, CxeObjN * 2 + 32);
  end;
  id := CxeObjN; Inc(CxeObjN);
  CxeObjFirst[id] := CxeFldN; CxeObjCount[id] := cnt;
  for i := 0 to cnt - 1 do begin
    CxeFldDecl[CxeFldN] := -2 - i; CxeFldVal[CxeFldN] := vals[i]; CxeFldKnown[CxeFldN] := known[i];
    Inc(CxeFldN);
  end;
  v := CxeObjTagged(id);
  Result := True;
end;

{ a[i] of a constexpr array with a braced or string
  initializer: the element (gcc attribs.cc `case mode_chars[access_none]:`,
  a static constexpr member array; the C case label could not hold the
  access) }
function CxeIndex(n: Integer; var v: Int64): Boolean;
var b, d, t, i, k, sn, so: Integer; ix, pv: Int64;
begin
  Result := False;
  b := CxePlace(n, False, k, i);
  if b < 0 then Exit;
  if b = 1 then begin
    Result := CxeLvLoad(k, i, v);
    if not Result then Result := CxeFail('an element that has no value');
    if Result and (CxeObjOk = 0) and CxeObjOf(v, k) then Result := CxeFail('a class value');
    Exit;
  end;
  b := CtNA[n];
  { through sema's array-to-pointer decay (an implicit cast) }
  while (b >= 0) and (CtNKind[b] = cnkCast) do b := CtNA[b];
  { an array member of an object that has no place (`tab.t[5]`, tab a
    constexpr variable): the object's value, then the element }
  if (b >= 0) and (CtNKind[b] = cnkMember) and CxeIsArrayT(CtNType[b]) and CxeObjValue(CtNA[b], CtNIVal[b] = 1, k) and
     CxeObjRaw(k, CtNDecl[b], pv) and CxeObjOf(pv, k) then
  begin
    if not CxeEval(CtNB[n], ix) then Exit;
    if (ix < 0) or (ix >= CxeObjCount[k]) then begin Result := CxeFail('a subscript out of range'); Exit; end;
    i := CxeObjFirst[k] + Integer(ix);
    if not CxeFldKnown[i] then begin Result := CxeFail('an element that has no value'); Exit; end;
    v := CxeFldVal[i];
    Result := (CxeObjOk > 0) or not CxeObjOf(v, k);
    if not Result then CxeFail('a class value');
    Exit;
  end;
  { a string literal, or a parameter or local bound to a pointer into one }
  if (b >= 0) and ((CtNKind[b] in [cnkStrLit, cnkMember, cnkCall]) or
     ((CtNKind[b] = cnkName) and (CtNDecl[b] >= 0) and (CxeEnvFind(CtNDecl[b]) >= 0))) then
  begin
    Inc(CxeStrOk);
    k := Ord(CxeEval(b, pv));
    Dec(CxeStrOk);
    if k = 0 then Exit;
    if CxeStrOf(pv, sn, so) then
    begin
      if not CxeEval(CtNB[n], ix) then Exit;
      if not CxeStrChar(sn, so + Integer(ix), v) then begin Result := CxeFail('a subscript out of range'); Exit; end;
      v := CxeWrap(v, CxeTypeOf(n));
      Result := True;
      Exit;
    end;
  end;
  if (b < 0) or (CtNKind[b] <> cnkName) or (CtNDecl[b] < 0) then begin Result := CxeFail('a subscript of a non-variable'); Exit; end;
  d := CtNDecl[b];
  while (d >= 0) and (CtDKind[d] = cdkUsing) and (CtDTarget[d] >= 0) do d := CtDTarget[d];
  if (d < 0) or not ((CtDKind[d] = cdkVar) or (CtDKind[d] = cdkField)) or (CtDBody[d] < 0) then
  begin Result := CxeFail('a subscript of a variable without an initializer'); Exit; end;
  t := CtDType[d];
  if t >= 0 then t := CtUnqual(t);
  if (t < 0) or (CtTKind[t] <> ctkArray) or (CtTSub[t] < 0) then begin Result := CxeFail('a subscript of a non-array'); Exit; end;
  { constexpr only: a const array is not usable in a constant expression
    (g++: "was not declared constexpr"), unlike a const integral scalar }
  if (CtDFlags[d] and cdfConstexpr) = 0 then
  begin Result := CxeFail('a subscript of a non-constexpr array'); Exit; end;
  if not CxeEval(CtNB[n], ix) then Exit;
  i := CtDBody[d];
  if CtNKind[i] = cnkStrLit then
  begin
    if (ix < 0) or (ix > Length(CtNStr[i])) then begin Result := CxeFail('a subscript out of range'); Exit; end;
    if ix = Length(CtNStr[i]) then v := 0 else v := Ord(CtNStr[i][ix + 1]);
    v := CxeWrap(v, CtTSub[t]);
    Result := True;
    Exit;
  end;
  if CtNKind[i] <> cnkInitList then begin Result := CxeFail('a subscript of a non-list initializer'); Exit; end;
  k := CtNKid[i];
  while (k >= 0) and (ix > 0) do begin k := CtNNext[k]; ix := ix - 1; end;
  if ix < 0 then begin Result := CxeFail('a negative subscript'); Exit; end;
  if k < 0 then begin v := 0; Result := True; Exit; end;   { past the list: value-initialized }
  Result := CxeEval(k, v);
  if Result then v := CxeWrap(v, CtTSub[t]);
end;

{ every argument of the innermost template context that is set is known
  (mid-deduction the slot being defaulted is still unset, which
  CxtArgsDependent counts as dependent) }
function CxeCtxArgsKnown: Boolean;
var l, i, a: Integer;
begin
  Result := False;
  if CxtCtxN <= 0 then Exit;
  l := CxtCtxArgs[CxtCtxN - 1];
  if l < 0 then Exit;
  for i := 0 to CtListLen(l) - 1 do begin
    a := CtListAt(l, i);
    if a < 0 then Continue;
    if ((CtAKind[a] = 1) and CtIsDependent(CtAType[a])) or ((CtAKind[a] = 4) and CxtArgsDependent(CtAType[a])) then Exit;
  end;
  Result := True;
end;

{ __builtin_clz/ctz/popcount/ffs/parity/clrsb and their l/ll forms on a
  constant: the operand is 32 bits wide, or 64 for l and ll (LP64) }
{ the byte i after pointer p }
function CxeCharAt(p: Int64; i: Integer; var c: Int64): Boolean;
var sn, so: Integer;
begin
  if CxePtrAt(p, sn, so) then Result := CxePtrMove(sn, so, i, so) and CxeLvLoad(sn, so, c)
  else Result := CxeStrOf(p, sn, so) and CxeStrChar(sn, so + i, c);
end;

function CxeBitBuiltin(n: Integer; var v: Int64): Boolean;
var s, base: AnsiString; a, u2: Int64; u: QWord; bits, i: Integer;
    sl: Integer; cn, c1, c2: Int64;
begin
  Result := False;
  s := CtNStr[n];
  { std::addressof: the place, or one made for a constexpr variable or a
    temporary (std::get_if (&v), optional's operator->) }
  if (s = '__builtin_launder') and (CtNKid[n] >= 0) then begin
    Result := CxeEval(CtNKid[n], v);
    Exit;
  end;
  if (s = '__builtin_addressof') and (CtNKid[n] >= 0) and (CtNNext[CtNKid[n]] < 0) then begin
    if CxeAddrPlace(CtNKid[n], i, bits) or ((i = -1) and CxeGivePlace(CtNKid[n], False, i)) then begin v := CxeMakePtr(i, bits); Result := True; end
    else Result := CxeFail('the address of an object that has no place');
    Exit;
  end;
  { __builtin_strlen of a pointer into a string literal or constant
    array: the characters before its 0. llvm StringRef (const char *Str)
    : Length (Str ? strLen (Str) : 0), so `constexpr StringRef
    StringRefs[] = {"Foo", "Bar"}` and StringRefs[0].size () folded no
    value (StringRefTest.StringLiteral), and an
    integral_constant<size_t, f ("abc")> argument stayed an expression
    the emitter spelled into a name }
  if s = '__builtin_strlen' then begin
    if (CtNKid[n] < 0) or (CtNNext[CtNKid[n]] >= 0) then begin Result := CxeFail('the builtin ' + s); Exit; end;
    Inc(CxeStrOk);
    i := Ord(CxeEval(CtNKid[n], a));
    Dec(CxeStrOk);
    if i = 0 then Exit;
    if CxePtrAt(a, i, bits) then begin
      { the characters of an array this evaluation made }
      sl := 0;
      while True do begin
        if not CxeLvLoad(i, bits, a) then begin Result := CxeFail('__builtin_strlen past the array'); Exit; end;
        if a = 0 then Break;
        Inc(sl);
        if not CxePtrMove(i, bits, 1, bits) then begin Result := CxeFail('__builtin_strlen past the array'); Exit; end;
      end;
      v := sl; Result := True;
      Exit;
    end;
    if not CxeStrOf(a, bits, i) then begin Result := CxeFail('__builtin_strlen of a pointer not into a constant string'); Exit; end;
    v := 0;
    while CxeStrChar(bits, i + Integer(v), u2) and (u2 <> 0) do v := v + 1;
    Result := CxeStrChar(bits, i + Integer(v), u2);
    if not Result then CxeFail('__builtin_strlen past a constant string');
    Exit;
  end;
  if (s = '__builtin_memchr') or (s = '__builtin_memcmp') then begin
    i := CtNKid[n];
    if (i < 0) or (CtNNext[i] < 0) or (CtNNext[CtNNext[i]] < 0) then begin Result := CxeFail('the builtin ' + s); Exit; end;
    Inc(CxeStrOk);
    bits := Ord(CxeEval(i, a) and CxeEval(CtNNext[i], u2) and CxeEval(CtNNext[CtNNext[i]], cn));
    Dec(CxeStrOk);
    if bits = 0 then Exit;
    v := 0; Result := True;
    for i := 0 to Integer(cn) - 1 do begin
      if not CxeCharAt(a, i, c1) then begin Result := CxeFail(s + ' past the array'); Exit; end;
      if s = '__builtin_memchr' then begin
        if (c1 and 255) = (u2 and 255) then begin
          if CxeIsPtr(a) then Result := CxePtrBinary('+', a, i, v) else v := a + i;
          Exit;
        end;
      end
      else begin
        if not CxeCharAt(u2, i, c2) then begin Result := CxeFail(s + ' past the array'); Exit; end;
        if (c1 and 255) <> (c2 and 255) then begin
          if (c1 and 255) < (c2 and 255) then v := -1 else v := 1;
          Exit;
        end;
      end;
    end;
    Exit;
  end;
  { evaluated here, so in a constant evaluation: true }
  if s = '__builtin_is_constant_evaluated' then begin v := 1; Result := True; Exit; end;
  { a hint: its first argument }
  if (s = '__builtin_expect') or (s = '__builtin_expect_with_probability') then begin
    if CtNKid[n] < 0 then begin Result := CxeFail('the builtin ' + s); Exit; end;
    Result := CxeEval(CtNKid[n], v);
    Exit;
  end;
  if Copy(s, Length(s) - 1, 2) = 'll' then begin base := Copy(s, 1, Length(s) - 2); bits := 64; end
  else if Copy(s, Length(s), 1) = 'l' then begin base := Copy(s, 1, Length(s) - 1); bits := 64; end
  else begin base := s; bits := 32; end;
  if (base <> '__builtin_clz') and (base <> '__builtin_ctz') and (base <> '__builtin_popcount') and
     (base <> '__builtin_ffs') and (base <> '__builtin_parity') and (base <> '__builtin_clrsb') then begin
    Result := CxeFail('the builtin ' + s); Exit;
  end;
  if (CtNKid[n] < 0) or (CtNNext[CtNKid[n]] >= 0) then begin Result := CxeFail('the builtin ' + s); Exit; end;
  if not CxeEval(CtNKid[n], a) then Exit;
  u := QWord(a);
  if bits = 32 then u := u and $FFFFFFFF;
  if base = '__builtin_clz' then begin
    if u = 0 then begin Result := CxeFail(s + ' of zero'); Exit; end;
    v := 0;
    for i := bits - 1 downto 0 do if ((u shr i) and 1) = 0 then Inc(v) else Break;
  end else if base = '__builtin_ctz' then begin
    if u = 0 then begin Result := CxeFail(s + ' of zero'); Exit; end;
    v := 0;
    while ((u shr v) and 1) = 0 do Inc(v);
  end else if base = '__builtin_ffs' then begin
    v := 0;
    if u <> 0 then begin v := 1; while ((u shr (v - 1)) and 1) = 0 do Inc(v); end;
  end else if base = '__builtin_clrsb' then begin
    { the redundant sign bits: leading bits equal to the sign, less one }
    v := 0;
    for i := bits - 2 downto 0 do
      if ((u shr i) and 1) = ((u shr (bits - 1)) and 1) then Inc(v) else Break;
  end else begin
    v := 0;
    for i := 0 to bits - 1 do if ((u shr i) and 1) <> 0 then Inc(v);
    if base = '__builtin_parity' then v := v and 1;
  end;
  Result := True;
end;

{ the length of the template parameter pack expression n names under
  the context (`is_same_v<T, U>` over U...), -1 when none }
function CxeNodePackLen(n, depth: Integer): Integer;
var k, a, i: Integer;
begin
  Result := -1;
  if (n < 0) or (depth > 12) then Exit;
  if (CtNKind[n] = cnkName) and (CtNQual[n] = -1) then Result := CxtPackLenNamed(CtNStr[n]);
  if (Result < 0) and (CtNKind[n] = cnkName) and (CtNTArgs[n] >= 0) then
    for i := 0 to CtListLen(CtNTArgs[n]) - 1 do begin
      a := CtListAt(CtNTArgs[n], i);
      if (Result < 0) and (CtAKind[a] = 1) then Result := CxtTypePackLen(CtAType[a]);
      if (Result < 0) and (CtAKind[a] = 2) then Result := CxeNodePackLen(CtANode[a], depth + 1);
    end;
  { a qualifier, sizeof's type operand }
  if (Result < 0) and (CtNType2[n] >= 0) then Result := CxtTypePackLen(CtNType2[n]);
  if (Result < 0) and (CtNKind[n] = cnkCast) and (CtNType[n] >= 0) then Result := CxtTypePackLen(CtNType[n]);
  if CtNKind[n] = cnkFold then Exit;   { a nested fold expands its own pack }
  if Result < 0 then Result := CxeNodePackLen(CtNA[n], depth + 1);
  if Result < 0 then Result := CxeNodePackLen(CtNB[n], depth + 1);
  if Result < 0 then Result := CxeNodePackLen(CtNC[n], depth + 1);
  k := CtNKid[n];
  while (Result < 0) and (k >= 0) do begin Result := CxeNodePackLen(k, depth + 1); k := CtNNext[k]; end;
end;

{ x op y for a fold expression's operator }
function CxeFoldOp(const op: AnsiString; x, y: Int64; var v: Int64): Boolean;
begin
  Result := True;
  if op = '&&' then v := Ord((x <> 0) and (y <> 0))
  else if op = '||' then v := Ord((x <> 0) or (y <> 0))
  else if op = '+' then v := x + y else if op = '-' then v := x - y else if op = '*' then v := x * y
  else if op = '&' then v := x and y else if op = '|' then v := x or y else if op = '^' then v := x xor y
  else if op = ',' then v := y
  else if op = '<<' then v := x shl y else if op = '>>' then v := CxeSar(x, y)
  else if (op = '/') and (y <> 0) then v := x div y else if (op = '%') and (y <> 0) then v := x mod y
  else Result := CxeFail('a fold over operator ' + op);
end;

{ ( E op ... ), ( ... op E ), ( E op ... op I ), ( I op ... op E ) under
  the context's packs: a template argument (`array<enable_if_t<(is_same_v<
  T, U> && ...), T>, ...>`, std::array's deduction guide) folded to 0
  before, as any unevaluated expression }
function CxeFold(n: Integer; var v: Int64): Boolean;
var pk, ini, cnt, j, saved: Integer; x, acc: Int64; have: Boolean;
begin
  Result := False;
  pk := CtNA[n]; ini := CtNB[n];
  { the parser keeps the source order: ( I op ... op E ) has the pack in B }
  if (CtNIVal[n] <> 1) and (ini >= 0) and (CxeNodePackLen(pk, 0) < 0) then begin pk := CtNB[n]; ini := CtNA[n]; end;
  cnt := CxeNodePackLen(pk, 0);
  if cnt < 0 then begin Result := CxeFail('a fold over an unbound pack'); Exit; end;
  have := False; acc := 0;
  saved := CxtPackIdx;
  if CtNIVal[n] = 1 then begin
    if ini >= 0 then begin if not CxeEval(ini, acc) then Exit; have := True; end;
    for j := 0 to cnt - 1 do begin
      CxtPackIdx := j;
      if not CxeEval(pk, x) then begin CxtPackIdx := saved; Exit; end;
      CxtPackIdx := saved;
      if have then begin if not CxeFoldOp(CtNOp[n], acc, x, acc) then Exit; end
      else begin acc := x; have := True; end;
      { short circuit, as the chain of && / || would }
      if ((CtNOp[n] = '&&') and (acc = 0)) or ((CtNOp[n] = '||') and (acc <> 0)) then Break;
    end;
  end else begin
    if ini >= 0 then begin if not CxeEval(ini, acc) then Exit; have := True; end;
    for j := cnt - 1 downto 0 do begin
      CxtPackIdx := j;
      if not CxeEval(pk, x) then begin CxtPackIdx := saved; Exit; end;
      CxtPackIdx := saved;
      if have then begin if not CxeFoldOp(CtNOp[n], x, acc, acc) then Exit; end
      else begin acc := x; have := True; end;
    end;
  end;
  CxtPackIdx := saved;
  if not have then begin
    if CtNOp[n] = '&&' then acc := 1
    else if CtNOp[n] = '||' then acc := 0
    else begin Result := CxeFail('an empty fold over ' + CtNOp[n]); Exit; end;
  end;
  v := acc;
  Result := True;
end;

{ the variable an object expression denotes, for a member read: a
  variable named, or one a reference or pointer template parameter is
  bound to (`template <const fltSemantics &S>` given semIEEEsingle), or
  `&x` / `*p` of those; -1 }
function CxeObjectVar(e: Integer; ptr: Boolean): Integer;
var d, a: Integer;
begin
  Result := -1;
  if e < 0 then Exit;
  while (CtNKind[e] = cnkComma) and (CtNA[e] < 0) and (CtNB[e] >= 0) do e := CtNB[e];
  if (CtNKind[e] = cnkCast) and (CtNA[e] >= 0) then begin Result := CxeObjectVar(CtNA[e], ptr); Exit; end;
  if ptr and (CtNKind[e] = cnkUnary) and (CtNOp[e] = '&') then begin Result := CxeObjectVar(CtNA[e], False); Exit; end;
  if (not ptr) and (CtNKind[e] = cnkUnary) and (CtNOp[e] = '*') then begin Result := CxeObjectVar(CtNA[e], True); Exit; end;
  if CtNKind[e] <> cnkName then Exit;
  d := CtNDecl[e];
  if d < 0 then d := CxeTemplateName(e);
  while (d >= 0) and (CtDKind[d] = cdkUsing) and (CtDTarget[d] >= 0) do d := CtDTarget[d];
  if d < 0 then Exit;
  if CtDKind[d] = cdkTValueParm then
  begin
    a := CxtBound(d);
    if a < 0 then Exit;
    if CtADecl[a] >= 0 then d := CtADecl[a]
    else if (CtANode[a] >= 0) and ptr then begin Result := CxeObjectVar(CtANode[a], True); Exit; end
    else Exit;
    if CtDKind[d] <> cdkVar then Exit;
    Result := d;
    Exit;
  end;
  { a reference variable bound to a constant object: that object }
  if (CtDKind[d] = cdkVar) and not ptr and (CtDType[d] >= 0) and CtIsRef(CtDType[d]) and (CtDBody[d] >= 0) then
  begin
    Result := CxeObjectVar(CtDBody[d], False);
    Exit;
  end;
  if (CtDKind[d] = cdkVar) and not ptr then Result := d;
end;

{ the initializer node of the constant object e names (e is a pointer
  to it when ptr): a const or constexpr variable's, an element of a
  constexpr array's (`arr[k]`), or `this` in a member function running on
  such an object. -1 when e names none }
function CxeObjectInit(e: Integer; ptr: Boolean): Integer;
var d, k, b: Integer; i: Int64;
begin
  Result := -1;
  if e < 0 then Exit;
  while (CtNKind[e] = cnkComma) and (CtNA[e] < 0) and (CtNB[e] >= 0) do e := CtNB[e];
  if (CtNKind[e] = cnkCast) and (CtNA[e] >= 0) then begin Result := CxeObjectInit(CtNA[e], ptr); Exit; end;
  if ptr and (CtNKind[e] = cnkUnary) and (CtNOp[e] = '&') then begin Result := CxeObjectInit(CtNA[e], False); Exit; end;
  if (not ptr) and (CtNKind[e] = cnkUnary) and (CtNOp[e] = '*') then begin Result := CxeObjectInit(CtNA[e], True); Exit; end;
  if CtNKind[e] = cnkThis then begin if ptr then Result := CxeThisInit; Exit; end;
  if (not ptr) and (CtNKind[e] = cnkIndex) and (CtNA[e] >= 0) and (CtNB[e] >= 0) then begin
    b := CxeObjectInit(CtNA[e], False);
    if (b < 0) or (CtNKind[b] <> cnkInitList) or not CxeEval(CtNB[e], i) or (i < 0) then Exit;
    k := CtNKid[b];
    while (k >= 0) and (i > 0) do begin k := CtNNext[k]; i := i - 1; end;
    Result := k;
  end else begin
    d := CxeObjectVar(e, ptr);
    if (d < 0) or (CtDBody[d] < 0) or (CtDType[d] < 0) then Exit;
    if Assigned(CxeAnalyseHook) and (CtDKind[d] = cdkVar) then CxeAnalyseHook(d);
    if ((CtDFlags[d] and cdfConstexpr) = 0) and ((CtTCv[CtUnqual(CtNonRef(CtDType[d]))] and CtCvConst) = 0) and
       ((CtTCv[CtDType[d]] and CtCvConst) = 0) then Exit;
    Result := CtDBody[d];
  end;
  while (Result >= 0) and (CtNKind[Result] = cnkCast) and (CtNA[Result] < 0) and (CtNKid[Result] >= 0) and
        (CtNNext[CtNKid[Result]] < 0) and (CtNKind[CtNKid[Result]] = cnkInitList) do Result := CtNKid[Result];
  { an element converted to its class (a string literal to StringRef):
    the conversion's construction }
  while (Result >= 0) and (CtNKind[Result] = cnkCast) and (CtNA[Result] >= 0) and (CtNKind[CtNA[Result]] = cnkConstruct) do
    Result := CtNA[Result];
end;

{ class o is c or one of c's bases, at any depth }
function CxeHasAncestor(c, o: Integer): Boolean;
var i, b: Integer;
begin
  Result := c = o;
  if Result or (c < 0) then Exit;
  for i := 0 to CtListLen(CtDBases[c]) - 1 do begin
    b := CtUnqual(CtBType[CtListAt(CtDBases[c], i)]);
    if (b >= 0) and (CtTKind[b] = ctkClass) and CxeHasAncestor(CtTDecl[b], o) then begin Result := True; Exit; end;
  end;
end;

var
  { the construction whose arguments are bound now, from CxeCtorBase on:
    each is evaluated once, not once per field }
  CxeCtorInit: Integer = -1;
  CxeCtorBase: Integer = 0;
  CxeCtorSlot: Integer = -1;   { the binding of the object it is making: the fields set so far }
  { a base's mem-initializer already evaluated for it, and its object }
  CxeCtorSub: Integer = -1;
  CxeCtorSubObj: Integer = -1;

{ evaluate construction init's arguments and bind constructor f's
  parameters to them, from binding base on }
function CxeCtorBind(init, f: Integer; var base: Integer): Boolean;
var a, k, r, cnt: Integer; args: array of Int64; ret: Int64; aNode, aSlot, aPath: array of Integer;
begin
  Result := False;
  k := CtKidCount(init);
  SetLength(args, k + 1);
  SetLength(aNode, k + 1); SetLength(aSlot, k + 1); SetLength(aPath, k + 1);
  a := CtNKid[init]; k := 0;
  while a >= 0 do begin
    aNode[k] := a;
    cnt := CxeArgPlace(a, aSlot[k], aPath[k], args[k]);
    if cnt < 0 then Exit;
    if cnt = 1 then begin k := k + 1; a := CtNNext[a]; Continue; end;
    Inc(CxeStrOk); Inc(CxeObjOk);
    r := Ord(CxeEval(a, args[k]));
    Dec(CxeStrOk); Dec(CxeObjOk);
    if r = 0 then Exit;
    k := k + 1; a := CtNNext[a];
  end;
  base := CxeEnvN;
  a := -1;
  if CtDInner[f] >= 0 then a := CtSFirst[CtDInner[f]];
  r := 0;
  while a >= 0 do begin
    if CtDKind[a] = cdkParam then begin
      if r < k then begin
        CxeEnvPush(a, CxeWrap(args[r], CtDType[a]));
        if CtDType[a] >= 0 then CxeBindRef(CxeEnvN - 1, aSlot[r], aPath[r], CxtSubstType(CtDType[a]), aSlot[r] >= 0, aNode[r]);
      end
      else if CtDBody[a] >= 0 then begin
        if not CxeEval(CtDBody[a], ret) then begin CxeEnvN := base; Exit; end;
        CxeEnvPush(a, CxeWrap(ret, CtDType[a]));
      end else begin CxeEnvN := base; Result := CxeFail('too few arguments'); Exit; end;
      r := r + 1;
    end;
    a := CtDNextInScope[a];
  end;
  Result := True;
end;

{ field m of the object construction node init makes: the constructor's
  mem-initializer for m, its arguments bound to the constructor's
  parameters, else m's default member initializer }
function CxeCtorField(init, m: Integer; var v: Int64): Boolean;
var sc2, sSlot, sPath, ns, entry, sInit, f, base, sc, sThis, sObj, sFrame, mi, kid, id: Integer; own: Boolean;
begin
  Result := False;
  f := CtNDecl[init];
  if (CtDBody[f] < 0) and (CtDPattern[f] >= 0) then CxtInstantiateFunc(f);
  { defaulted: the object each base and member makes }
  if CxeNoBody(f) and (CtNKid[init] < 0) and (CtDScope[f] >= 0) and (CtSOwner[CtDScope[f]] >= 0) then begin
    Result := CxeObjMembers(CtSOwner[CtDScope[f]], 0, id) and CxeObjRaw(id, m, v);
    if not Result then CxeFail('a field its defaulted constructor leaves uninitialized');
    Exit;
  end;
  { a defaulted copy or move: the field of the source object }
  if CxeNoBody(f) and (CtNKid[init] >= 0) and (CtNNext[CtNKid[init]] < 0) then begin
    Result := CxeObjValue(CtNKid[init], False, id) and CxeObjRaw(id, m, v);
    if not Result then CxeFail('a field of a copied object that is not a constant');
    Exit;
  end;
  if (CtDFlags[f] and cdfConstexpr) = 0 then begin Result := CxeFail(CtDName[f] + ' is not a constexpr constructor'); Exit; end;
  if CtDBody[f] < 0 then begin Result := CxeFail(CtDName[f] + ' has no body'); Exit; end;
  if Assigned(CxeAnalyseHook) then CxeAnalyseHook(f);
  if CxeDepth >= CxeMaxDepth then begin Result := CxeFail('constexpr recursion too deep'); Exit; end;
  entry := CxeEnvN;
  ns := -1;
  if init = CxeCtorInit then begin base := CxeCtorBase; ns := CxeCtorSlot; end
  else begin
    if CxeCtorRuns(f) then begin Result := CxeFail(CtDName[f] + ' has a body to run'); Exit; end;
    if not CxeCtorBind(init, f, base) then Exit;
  end;
  sInit := CxeCtorInit; CxeCtorInit := -1;
  { m of a base (llvm StringLiteral's Length, set by its
    `: StringRef (Str, N - 1)`): the mem-initializer constructing the
    base that holds it, evaluated in this constructor's frame }
  own := (CtDScope[m] >= 0) and (CtDScope[f] >= 0) and (CtSOwner[CtDScope[m]] = CtSOwner[CtDScope[f]]);
  mi := -1;
  if CtNList[CtDBody[f]] >= 0 then mi := CtNKid[CtNList[CtDBody[f]]];
  if own then
    while (mi >= 0) and not ((CtNKind[mi] = cnkMemInit) and (CtNType2[mi] < 0) and (CtNStr[mi] = CtDName[m])) do mi := CtNNext[mi]
  else
    while (mi >= 0) and not ((CtNKind[mi] = cnkMemInit) and (CtNType2[mi] >= 0) and (CtNA[mi] >= 0) and
          (CtDScope[m] >= 0) and
          (CtTKind[CtUnqual(CtNType2[mi])] = ctkClass) and
          CxeHasAncestor(CtTDecl[CtUnqual(CtNType2[mi])], CtSOwner[CtDScope[m]])) do mi := CtNNext[mi];
  sc := CxeScope; sThis := CxeThisInit; sFrame := CxeFrameBase;
  if CtDInner[f] >= 0 then CxeScope := CtDInner[f];
  CxeThisInit := -1;
  sObj := CxeThisObj;
  CxeThisObj := -1;
  sSlot := CxeThisSlot; CxeThisSlot := ns;   { `j (i + 1)` reads the i set before it }
  sPath := CxeThisPath; CxeThisPath := 0;
  CxeFrameBase := base;
  CxeDepth := CxeDepth + 1;
  if not own then begin
    if mi >= 0 then begin
      if (sInit >= 0) and (CxeCtorSub = mi) then id := CxeCtorSubObj
      else if not CxeObjValue(CtNA[mi], False, id) then id := -1;
      if sInit >= 0 then begin CxeCtorSub := mi; CxeCtorSubObj := id; end;
      if id >= 0 then Result := CxeObjRaw(id, m, v);
      if not Result then CxeFail('a base field whose value is not a constant');
    end
    else begin
      { a base the constructor does not name: its default construction }
      f := CtSOwner[CtDScope[f]];
      for sc2 := 0 to CtListLen(CtDBases[f]) - 1 do begin
        kid := CtUnqual(CxtSubstType(CtBType[CtListAt(CtDBases[f], sc2)]));
        if (CtTKind[kid] = ctkClass) and CxeHasAncestor(CtTDecl[kid], CtSOwner[CtDScope[m]]) then
          if CxeObjDefault(CtTDecl[kid], 1, id) then Result := CxeObjRaw(id, m, v);
      end;
      if not Result then CxeFail('a base field no mem-initializer sets');
    end;
  end
  else if mi >= 0 then begin
    kid := CtNKid[mi];
    if CtNA[mi] >= 0 then kid := CtNA[mi];
    if CxeIsArrayT(CtDType[m]) and not CtIsRef(CtDType[m]) and ((kid < 0) or (CtNNext[kid] < 0)) then begin
      if kid < 0 then kid := -2;
      Result := CxeArrayValue(CtDType[m], kid, v);
      if not Result then CxeFail('an array member whose elements are not constants');
      kid := -1;
    end
    else if kid < 0 then begin v := 0; Result := True; end
    else if CtNNext[kid] >= 0 then Result := CxeFail('a mem-initializer of several values')
    else Result := CxeEval(kid, v);
    { the binding a reference field is made to refer to }
    if (sInit >= 0) and (kid >= 0) and (CtDType[m] >= 0) and CtIsRef(CtDType[m]) and CxeLvOf(kid, False, f, sc2) then begin
      v := CxeMakeRef(f, sc2);
      Result := True;
    end;
  end
  else if CxeHasInit(m) then begin
    if CxeIsArrayT(CtDType[m]) and not CtIsRef(CtDType[m]) then begin
      Result := CxeArrayValue(CtDType[m], CtDBody[m], v);
      if not Result then CxeFail('an array member whose elements are not constants');
    end
    else Result := CxeEval(CtDBody[m], v);
  end
  { a class member the constructor does not name: its default construction }
  else if (CtDType[m] >= 0) and not CtIsRef(CtDType[m]) and (CtTKind[CtUnqual(CxtSubstType(CtDType[m]))] = ctkClass) and
          CxeObjDefault(CtTDecl[CtUnqual(CxtSubstType(CtDType[m]))], 1, id) then begin
    v := CxeObjTagged(id);
    Result := True;
  end
  else Result := CxeFail('a field its constructor leaves uninitialized');
  CxeDepth := CxeDepth - 1;
  CxeThisObj := sObj; CxeThisSlot := sSlot; CxeThisPath := sPath;
  CxeFrameBase := sFrame; CxeThisInit := sThis; CxeScope := sc;
  CxeCtorInit := sInit;
  CxeEnvN := entry;
end;

{ run constructor f's body on object id, its parameters bound from base on }
function CxeCtorBody(f, base: Integer; var id: Integer): Boolean;
var sSlot, sPath, sInit, sThis, sObj, sFrame, sc, r: Integer; v: Int64;
begin
  Result := False;
  CxeEnvPush(-1, CxeObjTagged(id));
  sSlot := CxeThisSlot; sPath := CxeThisPath; sInit := CxeCtorInit; sThis := CxeThisInit; sObj := CxeThisObj;
  sFrame := CxeFrameBase; sc := CxeScope;
  CxeThisSlot := CxeEnvN - 1; CxeThisPath := 0; CxeCtorInit := -1; CxeThisInit := -1; CxeThisObj := -1;
  CxeFrameBase := base;
  if CtDInner[f] >= 0 then CxeScope := CtDInner[f];
  CxeDepth := CxeDepth + 1;
  r := CxeExec(CtDBody[f], v);
  if (r = cxeNormal) or (r = cxeReturn) then Result := CxeLvLoad(CxeThisSlot, 0, v) and CxeObjOf(v, id);
  CxeDepth := CxeDepth - 1;
  CxeThisSlot := sSlot; CxeThisPath := sPath; CxeCtorInit := sInit; CxeThisInit := sThis; CxeThisObj := sObj;
  CxeFrameBase := sFrame; CxeScope := sc;
end;

{ obj.m (or p->m) of a constexpr aggregate without bases: the initializer
  of that field, or 0 for a field the braces leave out. APFloat's
  `constexpr unsigned tb = S.precision - 1;` and `W<semS.precision>` were
  0 (member access was not evaluated at all), so
  std::array<integerPart, stored_significand_parts> had no element and
  initFromIEEEAPInt asserted (115 ADTTests APFloat tests) }
function CxeMember(n: Integer; var v: Int64): Boolean;
var d, t, cls, m, idx, fi, init, k, j, bits: Integer; sg: Boolean;
begin
  Result := False;
  { made by a user constructor: that field's mem-initializer under the
    constructor's arguments, not the argument in the field's position.
    llvm's `constexpr StringLiteral Content = "0123456789";` (one
    argument; Length a field of the base StringRef) read Length as 0 and
    Content.size () did not fold, so SmallString<DefaultReadChunkSize +
    Content.size ()> was SmallString<0>
    (FileSystemTest.readNativeFileToEOF) }
  if CxeLvOf(n, False, k, j) then begin
    if CxeLvLoad(k, j, v) then begin
      if (CxeObjOk = 0) and CxeObjOf(v, k) then begin Result := CxeFail('a class value'); Exit; end;
      if (CxeDepth = 0) and (CxeStrOk = 0) and CxeAnyPtr(v) then begin Result := CxeFail('a pointer into a constant array or string literal'); Exit; end;
      Result := True;
      Exit;
    end;
    { assigned to since: its initializer says nothing any more }
    if CxeEnvMut[k] then begin Result := CxeFail('a member whose value is not a constant: ' + CtNStr[n]); Exit; end;
  end;
  init := CxeObjectInit(CtNA[n], CtNIVal[n] = 1);
  m := CtNDecl[n];
  if (init >= 0) and (CtNKind[init] = cnkConstruct) and (CtNDecl[init] >= 0) and (CtDKind[CtNDecl[init]] = cdkFunc) and
     (not CxeCtorRuns(CtNDecl[init])) and (m >= 0) and (CtDKind[m] = cdkField) and ((CtDFlags[m] and cdfStatic) = 0) and
     CxeIntInfo(CtUnqual(CtDType[m]), bits, sg) then
  begin
    Result := CxeCtorField(init, m, v);
    if Result then v := CxeWrap(v, CtDType[m]);
    Exit;
  end;
  if not CxeInitDirect(init) or ((m >= 0) and (CtDKind[m] = cdkField) and not CxeIntInfo(CtUnqual(CtDType[m]), bits, sg)) then
    if CxeObjValue(CtNA[n], CtNIVal[n] = 1, k) then
    begin
      if not CxeObjField(k, m, CtNStr[n], v) then begin Result := CxeFail('a member whose value is not a constant: ' + CtNStr[n]); Exit; end;
      if (CxeObjOk = 0) and CxeObjOf(v, k) then begin Result := CxeFail('a class value'); Exit; end;
      if (CxeDepth = 0) and (CxeStrOk = 0) and CxeAnyPtr(v) then begin Result := CxeFail('a pointer into a constant array or string literal'); Exit; end;
      Result := True;
      Exit;
    end;
  if (init >= 0) and (CtNKind[init] = cnkConstruct) and CxeCtorRuns(CtNDecl[init]) then begin
    Result := CxeFail('a member of an object its constructor does not make a constant'); Exit;
  end;
  d := CxeObjectVar(CtNA[n], CtNIVal[n] = 1);
  if (d < 0) or (CtDBody[d] < 0) or (CtDType[d] < 0) then begin Result := CxeFail('a member of an object that is not a constant'); Exit; end;
  if ((CtDFlags[d] and cdfConstexpr) = 0) and ((CtTCv[CtUnqual(CtNonRef(CtDType[d]))] and CtCvConst) = 0) and
     ((CtTCv[CtDType[d]] and CtCvConst) = 0) then begin Result := CxeFail('a member of a non-const object'); Exit; end;
  t := CtUnqual(CtNonRef(CxtSubstType(CtDType[d])));
  if CtTKind[t] <> ctkClass then begin Result := CxeFail('a member of a non-class object'); Exit; end;
  cls := CtTDecl[t];
  if (cls < 0) or (CtDInner[cls] < 0) or (CtListLen(CtDBases[cls]) > 0) then begin Result := CxeFail('a member of a class with bases'); Exit; end;
  idx := 0; fi := -1;
  m := CtSFirst[CtDInner[cls]];
  while m >= 0 do
  begin
    if (CtDKind[m] = cdkField) and ((CtDFlags[m] and cdfStatic) = 0) then
    begin
      if (m = CtNDecl[n]) or ((CtNDecl[n] < 0) and (CtDName[m] = CtNStr[n])) then begin fi := idx; Break; end;
      Inc(idx);
    end;
    m := CtDNextInScope[m];
  end;
  if (fi < 0) or not CxeIntInfo(CtUnqual(CtDType[m]), bits, sg) then begin Result := CxeFail('a member constexpr evaluation does not read'); Exit; end;
  init := CtDBody[d];
  while (init >= 0) and (CtNKind[init] = cnkCast) and (CtNA[init] < 0) and (CtNKid[init] >= 0) and (CtNNext[CtNKid[init]] < 0) and
        (CtNKind[CtNKid[init]] = cnkInitList) do init := CtNKid[init];
  if (CtNKind[init] <> cnkInitList) and (CtNKind[init] <> cnkConstruct) then begin Result := CxeFail('a member of an object not initialized by braces'); Exit; end;
  if CxsUnionPick(init, cls) >= 0 then begin
    if CxsUnionPick(init, cls) <> m then begin Result := CxeFail('a union member that is not the active one'); Exit; end;
    fi := 0;
  end;
  k := CtNKid[init]; j := 0;
  while (k >= 0) and (j < fi) do begin k := CtNNext[k]; Inc(j); end;
  if k < 0 then begin v := 0; Result := True; Exit; end;
  if not CxeEval(k, v) then Exit;
  v := CxeWrap(v, CtDType[m]);
  Result := True;
end;

{ collect the fields of class cls (bases first) of the object being made,
  each from init: a constructor call, a braced list (from kid k on), or
  nothing (k < 0: value-initialized) }
var
  CxeAggSlot: Integer = -1;   { the aggregate list CxeAggInit makes, as far as made }
  CxeAggInit: Integer = -1;

procedure CxeObjFields(cls, init: Integer; var k: Integer; depth: Integer;
  var fd: TCxeInts; var fv: TCxeVals; var fk: TCxeBools; var cnt: Integer);
var i, m, sub, rs, rp, sSlot, sPath: Integer; v: Int64; ok: Boolean;
begin
  if (cls < 0) or (depth > 16) or (CtDInner[cls] < 0) then Exit;
  for i := 0 to CtListLen(CtDBases[cls]) - 1 do begin
    m := CtUnqual(CxtSubstType(CtBType[CtListAt(CtDBases[cls], i)]));
    if (m >= 0) and (CtTKind[m] = ctkClass) then CxeObjFields(CtTDecl[m], init, k, depth + 1, fd, fv, fk, cnt);
  end;
  m := CtSFirst[CtDInner[cls]];
  while m >= 0 do begin
    if (CtDKind[m] = cdkField) and ((CtDFlags[m] and cdfStatic) = 0) then begin
      v := 0;
      Inc(CxeStrOk); Inc(CxeObjOk);
      { a default member initializer of an aggregate: `this` is the object
        being made }
      sSlot := CxeThisSlot; sPath := CxeThisPath;
      if (CxeAggSlot >= 0) and (init = CxeAggInit) and
         ((k < 0) or ((CtNKind[k] = cnkComma) and (CtNStr[k] = 'dmi'))) then begin
        CxeThisSlot := CxeAggSlot; CxeThisPath := 0;
      end;
      if CxeIsArrayT(CtDType[m]) and not CtIsRef(CtDType[m]) and ((CtNKind[init] <> cnkConstruct) or (CtNDecl[init] < 0)) then begin
        if k >= 0 then begin ok := CxeArrayValue(CtDType[m], k, v); k := CtNNext[k]; end
        else if CxeHasInit(m) then ok := CxeArrayValue(CtDType[m], CtDBody[m], v)
        else ok := CxeArrayValue(CtDType[m], -2, v);
      end
      else if (CtNKind[init] = cnkConstruct) and (CtNDecl[init] >= 0) then begin
        ok := CxeCtorField(init, m, v);
        { an array its constructor leaves alone, for the body to fill }
        if (not ok) and CxeIsArrayT(CtDType[m]) and not CtIsRef(CtDType[m]) then ok := CxeArrayValue(CtDType[m], -1, v);
      end
      else if (CxsUnionPick(init, cls) >= 0) and (CxsUnionPick(init, cls) <> m) then ok := False
      else if k >= 0 then begin
        if (CtDType[m] >= 0) and CtIsRef(CtDType[m]) and CxeLvOf(k, False, rs, rp) then begin v := CxeMakeRef(rs, rp); ok := True; end
        else ok := CxeEval(k, v);
        k := CtNNext[k];
      end
      else if CxeHasInit(m) then ok := CxeEval(CtDBody[m], v)
      else ok := not CxeObjType(CtDType[m]) and (CtTKind[CtUnqual(CtDType[m])] <> ctkArray);
      Dec(CxeStrOk); Dec(CxeObjOk);
      CxeThisSlot := sSlot; CxeThisPath := sPath;
      if ok and not CxeObjOf(v, sub) and not CxeIsRefVal(v) and not CxeAnyPtr(v) then v := CxeBitWrap(CxeWrap(v, CtDType[m]), m);
      if cnt >= Length(fd) then begin
        SetLength(fd, cnt * 2 + 8); SetLength(fv, cnt * 2 + 8); SetLength(fk, cnt * 2 + 8);
      end;
      fd[cnt] := m; fv[cnt] := v; fk[cnt] := ok;
      if ok and (CxeCtorSlot >= 0) and (init = CxeCtorInit) then CxeLvStore(CxeCtorSlot, CxePathAdd(0, m), v);
      if ok and (CxeAggSlot >= 0) and (init = CxeAggInit) then CxeLvStore(CxeAggSlot, CxePathAdd(0, m), v);
      Inc(cnt);
    end;
    m := CtDNextInScope[m];
  end;
end;

{ id: the class object expression e denotes (e points to it when ptr) }
function CxeObjValue(e: Integer; ptr: Boolean; var id: Integer): Boolean;
var d, k, t, f, i, cnt, sThis, sObj, sSlot, entry, sInit, sBase, sSub, sSubObj, bs, sFrame, sc, sCSlot, sAgg, sAggI: Integer; v: Int64; runs: Boolean;
    fd: TCxeInts; fv: TCxeVals; fk: TCxeBools;
begin
  Result := False;
  if (e < 0) or (CxeDepth >= CxeMaxDepth) then Exit;
  if CxeLvOf(e, ptr, k, t) then begin
    Result := CxeLvLoad(k, t, v) and CxeObjOf(v, id);
    if Result or CxeEnvMut[k] then Exit;
  end;
  case CtNKind[e] of
    cnkComma: if CtNA[e] < 0 then Result := CxeObjValue(CtNB[e], ptr, id);
    cnkLambda: if not ptr then Result := CxeLambdaObj(e, id);
    cnkThis:
      if ptr and (CxeThisObj >= 0) then begin id := CxeThisObj; Result := True; end
      else if ptr and (CxeThisSlot < 0) and (CxeThisInit >= 0) then begin
        { `this` of a call on a constexpr variable: the object its
          initializer makes, evaluated outside this call's frame }
        sThis := CxeThisInit; sFrame := CxeFrameBase;
        CxeThisInit := -1; CxeFrameBase := CxeEnvN;
        Result := CxeObjValue(sThis, False, id);
        CxeThisInit := sThis; CxeFrameBase := sFrame;
      end;
    cnkUnary:
      if CtNDecl[e] < 0 then begin
        if ptr and (CtNOp[e] = '&') then Result := CxeObjValue(CtNA[e], False, id)
        else if (not ptr) and (CtNOp[e] = '*') then Result := CxeObjValue(CtNA[e], True, id);
      end;
    cnkCond:
      if CxeEval(CtNA[e], v) then
        if v <> 0 then Result := CxeObjValue(CtNB[e], ptr, id) else Result := CxeObjValue(CtNC[e], ptr, id);
    cnkCast:
      if CtNA[e] >= 0 then Result := CxeObjValue(CtNA[e], ptr, id)
      else if (CtNKid[e] >= 0) and (CtNNext[CtNKid[e]] < 0) and not ptr then Result := CxeObjValue(CtNKid[e], False, id);
    cnkCall:
      if (not ptr) and ((CtNType[e] < 0) or CxeObjType(CtNType[e])) then begin
        Inc(CxeObjOk);
        Result := CxeCall(e, v) and CxeObjOf(v, id);
        Dec(CxeObjOk);
      end;
    cnkMember:
      if (not ptr) and ((CtNDecl[e] < 0) or ((CtDKind[CtNDecl[e]] = cdkField) and CxeObjType(CtDType[CtNDecl[e]]))) then begin
        Inc(CxeObjOk);
        Result := CxeMember(e, v) and CxeObjOf(v, id);
        Dec(CxeObjOk);
      end;
    cnkName:
      if not ptr then begin
        d := CtNDecl[e];
        if (d < 0) and (CtNQual[e] = -1) and (CxeDepth > 0) then d := CxeEnvNamed(CtNStr[e]);
        if d < 0 then d := CxeTemplateName(e);
        while (d >= 0) and (CtDKind[d] = cdkUsing) and (CtDTarget[d] >= 0) do d := CtDTarget[d];
        if d < 0 then Exit;
        k := CxeEnvFind(d);
        if k >= 0 then begin Result := (not CxeEnvOpaque[k]) and CxeObjOf(CxeEnvVal[k], id); Exit; end;
        if (CtDKind[d] <> cdkVar) or ((CtDFlags[d] and cdfConstexpr) = 0) or not CxeObjType(CtDType[d]) then Exit;
        { `constexpr Tab tab;`: its default constructor }
        if CtDBody[d] < 0 then begin
          if not CtIsRef(CtDType[d]) and ((CtDFlags[d] and cdfExtern) = 0) then begin
            Result := CxeObjDefault(CtTDecl[CtUnqual(CxtSubstType(CtDType[d]))], 0, id);
            { std::variant's default constructor is a member template }
            if not Result and Assigned(CxeDefaultHook) then begin
              k := CxeDefaultHook(d);
              if k >= 0 then Result := CxeObjValue(k, False, id);
            end;
          end;
          Exit;
        end;
        if Assigned(CxeAnalyseHook) then CxeAnalyseHook(d);
        if not CxeInitEnter(d) then Exit;
        sThis := CxeThisInit; sObj := CxeThisObj;
        CxeThisInit := -1; CxeThisObj := -1;
        sSlot := CxeThisSlot; CxeThisSlot := -1;
        Result := CxeObjValue(CtDBody[d], False, id);
        CxeThisInit := sThis; CxeThisObj := sObj; CxeThisSlot := sSlot;
        Dec(CxeInitN);
      end;
    cnkConstruct, cnkInitList: begin
      if ptr or (CtNType[e] < 0) or not CxeObjType(CtNType[e]) then Exit;
      t := CtUnqual(CtNonRef(CxtSubstType(CtNType[e])));
      k := CtNKid[e];
      if CtNKind[e] = cnkConstruct then begin
        f := CtNDecl[e];
        { no constructor chosen: the implicit default one, or the implicit
          copy or move of the one argument, which `sv (cs)` through cs's
          conversion function is }
        if (f < 0) and (k >= 0) then begin
          if CtNNext[k] < 0 then Result := CxeObjValue(k, False, id);
          Exit;
        end;
        if (f >= 0) and (CtDKind[f] <> cdkFunc) then Exit;
        if ((f < 0) or ((CtDBody[f] < 0) and (CtDPattern[f] < 0)) or CxeNoBody(f)) and (k < 0) then begin
          if (f >= 0) and ((CtDFlags[f] and cdfDeleted) = 0) then Result := CxeObjMembers(CtTDecl[t], 0, id)
          else Result := CxeObjDefault(CtTDecl[t], 0, id);
          Exit;
        end;
        { a copy or a move the class did not write: the source object }
        if (f >= 0) and (((CtDBody[f] < 0) and (CtDPattern[f] < 0)) or CxeNoBody(f)) and (k >= 0) and (CtNNext[k] < 0) then begin
          Result := CxeObjValue(k, False, id);
          Exit;
        end;
      end;
      cnt := 0;
      entry := CxeEnvN;
      sInit := CxeCtorInit; sBase := CxeCtorBase; sSub := CxeCtorSub; sSubObj := CxeCtorSubObj;
      sCSlot := CxeCtorSlot;
      CxeCtorInit := -1; CxeCtorSub := -1; CxeCtorSlot := -1;
      runs := False;
      if (CtNKind[e] = cnkConstruct) and (CtNDecl[e] >= 0) then begin
        f := CtNDecl[e];
        if (CtDBody[f] < 0) and (CtDPattern[f] >= 0) then CxtInstantiateFunc(f);
        if (CtDBody[f] >= 0) and ((CtDFlags[f] and cdfConstexpr) <> 0) then begin
          if Assigned(CxeAnalyseHook) then CxeAnalyseHook(f);
          runs := CxeCtorRuns(f);
          if not CxeCtorBind(e, f, bs) then begin
            CxeCtorInit := sInit; CxeCtorSub := sSub; CxeCtorSlot := sCSlot;
            Exit;
          end;
          CxeCtorInit := e; CxeCtorBase := bs;
          if CxeObjN >= Length(CxeObjFirst) then begin
            SetLength(CxeObjFirst, CxeObjN * 2 + 32); SetLength(CxeObjCount, CxeObjN * 2 + 32);
          end;
          CxeObjFirst[CxeObjN] := CxeFldN; CxeObjCount[CxeObjN] := 0;
          Inc(CxeObjN);
          CxeObjBlank(CtTDecl[t], 0);
          CxeEnvPush(-1, CxeObjTagged(CxeObjN - 1));
          CxeCtorSlot := CxeEnvN - 1;
        end;
      end;
      if runs and (CxeDelegate(f) >= 0) then begin
        { another constructor makes the object, this one's body goes on }
        sFrame := CxeFrameBase; sc := CxeScope; sThis := CxeThisInit; sObj := CxeThisObj; sSlot := CxeThisSlot;
        CxeCtorInit := -1; CxeCtorSlot := -1; CxeFrameBase := bs; CxeThisInit := -1; CxeThisObj := -1; CxeThisSlot := -1;
        if CtDInner[f] >= 0 then CxeScope := CtDInner[f];
        CxeDepth := CxeDepth + 1;
        Result := CxeObjValue(CxeDelegate(f), False, id);
        CxeDepth := CxeDepth - 1;
        CxeFrameBase := sFrame; CxeScope := sc; CxeThisInit := sThis; CxeThisObj := sObj; CxeThisSlot := sSlot;
        if Result then Result := CxeCtorBody(f, bs, id);
        CxeCtorInit := sInit; CxeCtorBase := sBase; CxeCtorSub := sSub; CxeCtorSubObj := sSubObj; CxeCtorSlot := sCSlot;
        CxeEnvN := entry;
        Exit;
      end;
      sAgg := CxeAggSlot; sAggI := CxeAggInit;
      CxeAggSlot := -1;
      if (CxeCtorInit <> e) and (CtTKind[t] = ctkClass) then begin
        if CxeObjN >= Length(CxeObjFirst) then begin
          SetLength(CxeObjFirst, CxeObjN * 2 + 32); SetLength(CxeObjCount, CxeObjN * 2 + 32);
        end;
        CxeObjFirst[CxeObjN] := CxeFldN; CxeObjCount[CxeObjN] := 0;
        Inc(CxeObjN);
        CxeObjBlank(CtTDecl[t], 0);
        CxeEnvPush(-1, CxeObjTagged(CxeObjN - 1));
        CxeAggSlot := CxeEnvN - 1; CxeAggInit := e;
      end;
      CxeObjFields(CtTDecl[t], e, k, 0, fd, fv, fk, cnt);
      CxeAggSlot := sAgg; CxeAggInit := sAggI;
      if CxeFldN + cnt > Length(CxeFldDecl) then begin
        SetLength(CxeFldDecl, (CxeFldN + cnt) * 2); SetLength(CxeFldVal, (CxeFldN + cnt) * 2);
        SetLength(CxeFldKnown, (CxeFldN + cnt) * 2);
      end;
      if CxeObjN >= Length(CxeObjFirst) then begin
        SetLength(CxeObjFirst, CxeObjN * 2 + 32); SetLength(CxeObjCount, CxeObjN * 2 + 32);
      end;
      id := CxeObjN; Inc(CxeObjN);
      CxeObjFirst[id] := CxeFldN; CxeObjCount[id] := cnt;
      for i := 0 to cnt - 1 do begin
        CxeFldDecl[CxeFldN] := fd[i]; CxeFldVal[CxeFldN] := fv[i]; CxeFldKnown[CxeFldN] := fk[i];
        Inc(CxeFldN);
      end;
      Result := True;
      if runs then Result := CxeCtorBody(f, bs, id);
      CxeCtorInit := sInit; CxeCtorBase := sBase; CxeCtorSub := sSub; CxeCtorSubObj := sSubObj; CxeCtorSlot := sCSlot;
      CxeEnvN := entry;
    end;
  end;
end;

function CxeEval0(n: Integer; var v: Int64): Boolean;
var op: AnsiString; a, sz, al: Int64; t, bits, k, tl, j, c, sv, r, ps, sib: Integer; sg: Boolean; tys: array of Integer; fd, fb: Double;
begin
  Result := False;
  if n < 0 then begin Result := CxeFail('no expression'); Exit; end;
  if (CxeObjOk > 0) and (CtNKind[n] in [cnkConstruct, cnkInitList, cnkCast, cnkName, cnkUnary, cnkCond, cnkComma, cnkLambda]) and
     CxeObjType(CtNType[n]) then
    if CxeObjValue(n, False, k) then begin v := CxeObjTagged(k); Result := True; Exit; end;
  case CtNKind[n] of
    cnkIntLit, cnkCharLit, cnkBoolLit: begin v := CtNIVal[n]; Result := True; end;
    cnkNullptr: begin v := 0; Result := True; end;
    cnkStrLit: begin
      if CxeStrOk = 0 then begin Result := CxeFail('a string literal'); Exit; end;
      v := Int64((QWord(CxeStrTag) shl 48) or (QWord(n) shl 16)); Result := True;
    end;
    cnkIndex: Result := CxeIndex(n, v);
    { an initializer_list copied: the same list }
    cnkConstruct: begin
      t := CtNType[n];
      if t >= 0 then t := CtUnqual(CtNonRef(CxtSubstType(t)));
      k := CtNKid[n];
      if (t >= 0) and (CtTKind[t] = ctkClass) and (CtTDecl[t] >= 0) and (CtDName[CtTDecl[t]] = 'initializer_list') and
         (k >= 0) then begin
        if CtNNext[k] < 0 then Result := CxeEval(k, v)
        else begin
          { {backing array, length} }
          while (CtNKind[k] = cnkCast) and (CtNA[k] >= 0) do k := CtNA[k];
          if (CxeStrOk > 0) and (CtNKind[k] = cnkInitList) then begin
            v := Int64((QWord(CxeStrTag) shl 48) or (QWord(k) shl 16));
            Result := True;
          end
          else Result := CxeFail('an initializer_list not from a braced list');
        end;
      end
      else Result := CxeFail('an object where a value is wanted');
    end;
    cnkThis:
      if CxeThisSlot >= 0 then begin v := CxeMakePtr(CxeThisSlot, CxeThisPath); Result := True; end
      { a temporary, or a constexpr variable: given a place until the block ends }
      else if (CxeThisObj >= 0) or ((CxeThisInit >= 0) and CxeObjValue(CxeThisInit, False, k)) then
      begin
        if CxeThisObj >= 0 then k := CxeThisObj;
        CxeEnvPush(-1, CxeObjTagged(k));
        v := CxeMakePtr(CxeEnvN - 1, 0);
        Result := True;
      end
      else Result := CxeFail('`this` of an object that has no place');
    { a braced list converted to std::initializer_list, as an argument: a
      pointer to its first element (CxeStrOf), which begin/end/size and
      element reads take (CxeILMember, CxeStrChar). std::max ({sizeof (T),
      sizeof (Ts)...}) in llvm AlignedCharArrayUnion's array bound }
    cnkInitList: begin
      t := CxeTypeOf(n);
      if t >= 0 then t := CtUnqual(CtNonRef(t));
      { sema has lowered it to {backing array, length}: the pointer is to
        the backing array's first element }
      k := CtNKid[n];
      while (k >= 0) and (CtNKind[k] = cnkCast) and (CtNA[k] >= 0) do k := CtNA[k];
      if (CxeStrOk > 0) and (t >= 0) and (CtTKind[t] = ctkClass) and (CtTDecl[t] >= 0) and
         (CtDName[CtTDecl[t]] = 'initializer_list') and (k >= 0) and (CtNKind[k] = cnkInitList) then
      begin
        v := Int64((QWord(CxeStrTag) shl 48) or (QWord(k) shl 16));
        Result := True;
      end
      else Result := CxeFail('a braced list');
    end;
    cnkName: begin
      { a constexpr array with a braced initializer, decaying to a pointer
        where one is taken (an argument, a subscript's base) }
      if (CxeStrOk > 0) and CxeArrayVarPtr(n, v) then begin Result := True; Exit; end;
      Result := CxeName(n, v);
    end;
    cnkMember: Result := CxeMember(n, v);
    cnkCall: Result := CxeCall(n, v);
    cnkUnary: begin
      op := CtNOp[n];
      if CtNDecl[n] >= 0 then begin Result := CxeFail('an overloaded operator ' + op); Exit; end;
      if (op = '++') or (op = '--') then begin
        r := -1;
        if CxeEffects(CtNA[n]) then begin
          if (CxePlace(CtNA[n], False, r, ps) <> 1) or not CxeLvLoad(r, ps, a) then begin
            Result := CxeFail(op + ' of an operand with effects'); Exit;
          end;
        end
        else if not CxeEval(CtNA[n], a) then Exit;
        if op = '++' then c := 1 else c := -1;
        if CxeIsFloatNode(CtNA[n]) then begin
          if CxeIsFlt(a) then fd := CxeFltVal[Integer(QWord(a) and $FFFFFFFF)] else fd := a;
          v := CxeMakeFlt(fd + c);
        end
        else if CxeIsPtr(a) then begin
          if not CxePtrBinary('+', a, c, v) then begin Result := CxeFail('a pointer moved out of its array'); Exit; end;
        end
        else v := a + c;
        if r >= 0 then begin if not CxeLvStore(r, ps, v) then Exit; end
        else if not CxeStore(CtNA[n], v) then Exit;
        if CtNIVal[n] = 1 then v := a;   { postfix: the old value }
        Result := True; Exit;
      end;
      if (op = '&') and CxeLvOf(CtNA[n], False, k, j) then begin v := CxeMakePtr(k, j); Result := True; Exit; end;
      if (op = '&') and CxeAddrPlace(CtNA[n], k, j) then begin v := CxeMakePtr(k, j); Result := True; Exit; end;
      if (op = '*') or (op = '!') then Inc(CxeStrOk);
      k := Ord(CxeEval(CtNA[n], a));
      if (op = '*') or (op = '!') then Dec(CxeStrOk);
      if k = 0 then Exit;
      t := CxeTypeOf(n);
      if (op = '*') and CxeIsPtr(a) then begin
        Result := CxePtrAt(a, k, j) and CxeLvLoad(k, j, v);
        if not Result then Result := CxeFail('a dereference of a place that has no value')
        else if (CxeObjOk = 0) and CxeObjOf(v, k) then Result := CxeFail('a class value');
        Exit;
      end;
      if (op = '*') and CxeStrOf(a, k, j) then begin
        if not CxeStrChar(k, j, v) then begin Result := CxeFail('a dereference out of range'); Exit; end;
        v := CxeWrap(v, t);
        Result := True; Exit;
      end;
      if op = '-' then begin
        if (not CxeIsUnsigned(t)) and not CxeFits(-a, t) then begin Result := CxeFail('signed overflow'); Exit; end;
        v := CxeWrap(Int64(QWord(0) - QWord(a)), t);
      end
      else if op = '+' then v := CxeWrap(a, t)
      else if op = '~' then v := CxeWrap(not a, t)
      else if op = '!' then v := Ord(not CxeTruth(a))
      else begin Result := CxeFail('operator ' + op); Exit; end;
      Result := True;
    end;
    cnkBinary: Result := CxeBinary(n, v);
    cnkFold: Result := CxeFold(n, v);
    { GCC's bit builtins (std::__lg is __builtin_clzl: random.h's _Mod
      picks _Select_uint_least_t<std::__lg (__a) + std::__lg (__m) + 2>,
      and an unfolded one left its ::type dependent, so std::mt19937 had
      "invalid operands to `*`") }
    cnkBuiltinCall: Result := CxeBitBuiltin(n, v);
    { sizeof...(P) under the arguments P is bound to (a deduced signature's
      SFINAE condition: tuple's deleted __get_helper, i >= sizeof...(_Types)) }
    cnkSizeofPack: begin
      k := CxtPackLenNamed(CtNStr[n]);
      if k < 0 then begin Result := CxeFail('sizeof... of an unbound pack'); Exit; end;
      v := k; Result := True;
    end;
    cnkAssign: begin
      op := CtNOp[n];
      if (op = '=') and CxeLvOf(CtNA[n], False, k, j) and (CxeLvType(k, j) >= 0) and (CtTKind[CxeLvType(k, j)] = ctkClass) then begin
        if (CtNDecl[n] >= 0) and (CtDBody[CtNDecl[n]] >= 0) then begin Result := CxeFail('an overloaded operator ='); Exit; end;
        if not CxeObjValue(CtNB[n], False, c) then begin Result := CxeFail('an assigned object that is not a constant'); Exit; end;
        v := CxeObjTagged(c);
        Result := CxeLvStore(k, j, v);
        if Result and (CxeObjOk = 0) then Result := CxeFail('a class value');
        Exit;
      end;
      r := -1;
      if CxeIsFloatNode(CtNA[n]) then begin
        if not CxeEvalF(CtNB[n], fb) then Exit;
        if op <> '=' then begin
          if CxeEffects(CtNA[n]) then begin
            if (CxePlace(CtNA[n], False, r, ps) <> 1) or not CxeLvLoad(r, ps, a) then begin
              Result := CxeFail(op + ' of an operand with effects'); Exit;
            end;
            if CxeIsFlt(a) then fd := CxeFltVal[Integer(QWord(a) and $FFFFFFFF)] else fd := a;
          end
          else if not CxeEvalF(CtNA[n], fd) then Exit;
          if op = '+=' then fb := fd + fb else if op = '-=' then fb := fd - fb else if op = '*=' then fb := fd * fb
          else if (op = '/=') and (fb <> 0) then fb := fd / fb
          else begin Result := CxeFail('a floating ' + op); Exit; end;
        end;
        if CxeIsFloatOnly(CtNA[n]) then fb := Single(fb);
        v := CxeMakeFlt(fb);
        if r >= 0 then Result := CxeLvStore(r, ps, v) else Result := CxeStore(CtNA[n], v);
        Exit;
      end;
      if not CxeEval(CtNB[n], a) then Exit;
      if op <> '=' then begin
        if CxeEffects(CtNA[n]) then begin
          if (CxePlace(CtNA[n], False, r, ps) <> 1) or not CxeLvLoad(r, ps, v) then begin
            Result := CxeFail(op + ' of an operand with effects'); Exit;
          end;
        end
        else if not CxeEval(CtNA[n], v) then Exit;
        op := Copy(op, 1, Length(op) - 1);
        if CxeIsPtr(v) then begin
          if not CxePtrBinary(op, v, a, a) then begin Result := CxeFail('a pointer moved out of its array'); Exit; end;
        end
        else if op = '+' then a := v + a else if op = '-' then a := v - a else if op = '*' then a := v * a
        else if op = '/' then begin if a = 0 then begin Result := CxeFail('division by zero'); Exit; end; a := v div a; end
        else if op = '%' then begin if a = 0 then begin Result := CxeFail('division by zero'); Exit; end; a := v mod a; end
        else if op = '<<' then a := v shl a else if op = '>>' then a := CxeSar(v, a)
        else if op = '&' then a := v and a else if op = '|' then a := v or a else if op = '^' then a := v xor a
        else begin Result := CxeFail('operator ' + CtNOp[n]); Exit; end;
      end;
      if r >= 0 then begin if not CxeLvStore(r, ps, a) then Exit; end
      else if not CxeStore(CtNA[n], a) then Exit;
      v := CxeWrap(a, CtNType[CtNA[n]]);
      Result := True;
    end;
    cnkCond: begin
      if not CxeEval(CtNA[n], a) then Exit;
      if CxeTruth(a) then Result := CxeEval(CtNB[n], v) else Result := CxeEval(CtNC[n], v);
    end;
    { a comma, or the parser's parentheses marker (no left operand) }
    cnkComma: Result := ((CtNA[n] < 0) or CxeEval(CtNA[n], a)) and CxeEval(CtNB[n], v);
    cnkCast: begin
      { in a pattern's initializer the type is the parameter's: (_Tp)(-1) }
      t := CxtSubstType(CtNType[n]);
      if (t >= 0) and (CtTKind[CtUnqual(t)] = ctkPtr) and (CtNA[n] >= 0) then
      begin
        { an array's first element; a pointer kept as it is }
        if CxeIsArrayT(CtNType[CtNA[n]]) and CxeLvOf(n, True, k, j) then begin v := CxeMakePtr(k, j); Result := True; Exit; end;
        if (CxeDepth > 0) and (CtNType[CtNA[n]] >= 0) and (CtTKind[CtUnqual(CtNonRef(CxtSubstType(CtNType[CtNA[n]])))] = ctkPtr) then
        begin
          Inc(CxeStrOk);
          Result := CxeEval(CtNA[n], v);
          Dec(CxeStrOk);
          Exit;
        end;
      end;
      { a string literal bound to a reference to its array, or decayed to a
        pointer: the tagged value as it is (S2C (char const (&s)[I])) }
      if (CxeStrOk > 0) and (t >= 0) and (CtTKind[CtUnqual(t)] in [ctkPtr, ctkLRef, ctkRRef, ctkArray]) then
      begin
        k := CtNA[n];
        if k < 0 then k := CtNKid[n];
        if CxeEval(k, a) and CxeStrOf(a, j, c) then begin v := a; Result := True; Exit; end;
      end;
      { T () or T {} of an integral_constant-like class (a static `value`
        and a conversion function) used as an integer: the value, as a
        parameter of one is (CxeName). fmt's
        FMT_ENABLE_IF(is_back_insert_iterator<OutputIt>() && ...) folded
        to 0 either way, so no copy<T> overload failed and the three were
        ambiguous; W<(std::true_type ())> was W<false> }
      if (t >= 0) and not CxeIntInfo(t, bits, sg) and (CtNA[n] < 0) and
         ((CtNKid[n] < 0) or ((CtNKind[CtNKid[n]] = cnkInitList) and (CtNKid[CtNKid[n]] < 0) and (CtNNext[CtNKid[n]] < 0))) then begin
        c := CxtClassOf(CtUnqual(t));
        if c >= 0 then begin
          k := CxtMemberDecl(c, 'value');
          if (k >= 0) and (CtDKind[k] = cdkVar) and ((CtDFlags[k] and cdfStatic) <> 0) and CxeHasConversion(c) then begin
            j := CtNode(cnkName, CtNTok[n]);
            CtNStr[j] := 'value';
            CtNDecl[j] := k;
            Result := CxeName(j, v);
            Exit;
          end;
        end;
      end;
      { an integral value bound to a reference to its type (`2` passed to
        `const int &`, std::max (2, 12)): the reference stands for the value.
        "A cast to a non-integral type" failed every constexpr call taking
        const T &, and an array bound that called one was 0: llvm
        AlignedCharArrayUnion's `char buffer[std::max ({sizeof (T)...})]`
        made SmallDenseMap 8 bytes, not 40 (ADTTests' SmallDenseMap tests
        crashed) }
      if (t >= 0) and (CtTKind[CtUnqual(t)] in [ctkLRef, ctkRRef]) and (CtTSub[CtUnqual(t)] >= 0) and
         CxeIntInfo(CtUnqual(CtTSub[CtUnqual(t)]), bits, sg) then
      begin
        k := CtNA[n];
        if k < 0 then k := CtNKid[n];
        if (k >= 0) and (CtNNext[k] < 0) then
        begin
          if not CxeEval(k, a) then Exit;
          v := CxeWrap(a, CtUnqual(CtTSub[CtUnqual(t)]));
          Result := True;
          Exit;
        end;
      end;
      { a cast to void: the operand evaluated, its value discarded (assert's
        `static_cast<void> (0)` arm in a constexpr function) }
      if (t >= 0) and (CtTKind[CtUnqual(t)] = ctkBuiltin) and (CtTB[CtUnqual(t)] = ctbVoid) then
      begin
        k := CtNA[n];
        if k < 0 then k := CtNKid[n];
        if (k >= 0) and not CxeEval(k, a) then Exit;
        v := 0; Result := True;
        Exit;
      end;
      if not CxeIntInfo(t, bits, sg) then begin Result := CxeFail('a cast to a non-integral type'); Exit; end;
      { T(x): the operand is a kid }
      k := CtNA[n];
      if k < 0 then k := CtNKid[n];
      { T {x} before sema saw it: the braced list's one element, T {} 0
        (llvm BitmaskEnum.h's BitWidth, `uint64_t {to_underlying (E::
        LLVM_BITMASK_LARGEST_ENUMERATOR)}`, met first as a bit-field width
        in clang Type.h, which dropped the member) }
      if (k >= 0) and (CtNKind[k] = cnkInitList) then
      begin
        if CtNKid[k] < 0 then begin v := 0; Result := True; Exit; end;
        if CtNNext[CtNKid[k]] >= 0 then begin Result := CxeFail('a braced list of more than one value'); Exit; end;
        k := CtNKid[k];
      end;
      { a floating operand converted to an integer: truncated (CxeEvalF) }
      if CxeIsFloatNode(k) then
      begin
        if not CxeEvalF(k, fd) then Exit;
        if bits = 1 then begin v := Ord(fd <> 0); Result := True; Exit; end;
        if (fd >= 9.2e18) or (fd <= -9.2e18) or (fd <> fd) then begin Result := CxeFail('a floating value out of range'); Exit; end;
        v := CxeWrap(Trunc(fd), t); Result := True; Exit;
      end;
      if not CxeEval(k, a) then Exit;
      v := CxeWrap(a, t); Result := True;
    end;
    cnkNoexcept:
      begin
        { sema keeps the answer (CxsExpr): 2 can throw, 3 cannot. In a body
          evaluated before sema reached it (a call in a template argument),
          analysed now, its names from the evaluation's scope }
        { under template arguments (a template argument being substituted):
          a copy with them in, as n is every instance's. The first one's
          answer stayed on n, and its operand's types were the parameters:
          `__bool_constant<noexcept (swap (declval<_Tp &> (), ...))>` }
        c := n;
        if (CtNIVal[n] < 2) and (CtNA[n] >= 0) and (CxtCtxN > CxtCtxBase) then
        begin
          c := CtNode(cnkNoexcept, CtNTok[n]);
          CtNScope[c] := CtNScope[n];
          CtNA[c] := CxiOperandIsolated(CtNA[n]);
          if CtNA[c] < 0 then c := n;
        end;
        { the copy's names are not the outer template's parameters any more }
        sv := CxtCtxBase;
        if c <> n then CxtCtxBase := CxtCtxN;
        { and its calls deduce in the slots of any deduction in progress }
        CxtDedPush;
        if (CtNIVal[c] < 2) and Assigned(CxeNoexceptHook) then CxeNoexceptHook(c, CxeScope);
        CxtDedPop;
        CxtCtxBase := sv;
        if CtNIVal[c] >= 2 then begin v := CtNIVal[c] - 2; Result := True; end
        else Result := CxeFail('a noexcept operand not analysed');
      end;
    cnkTypeTrait: begin
      { gcc's trait builtins: their operands are types (cnkTypeExpr) }
      { an operand A... expands to its elements (__is_constructible(_Tp, _Args...)) }
      SetLength(tys, 0); a := 0;
      k := CtNKid[n];
      while k >= 0 do begin
        if CtNKind[k] = cnkTypeExpr then t := CtNType2[k] else t := CtNType[k];
        if (CtNKind[k] = cnkTypeExpr) and (t >= 0) and (CtTKind[t] = ctkPack) and
           (CxtTypePackLen(CtTSub[t]) >= 0) then begin
          c := CxtTypePackLen(CtTSub[t]);
          sv := CxtPackIdx;
          for j := 0 to c - 1 do begin
            CxtPackIdx := j;
            SetLength(tys, a + 1); tys[a] := CxtSubstType(CtTSub[t]); a := a + 1;
          end;
          CxtPackIdx := sv;
        end else begin
          if CtNKind[k] = cnkTypeExpr then t := CxtSubstType(t);
          SetLength(tys, a + 1); tys[a] := t; a := a + 1;
        end;
        k := CtNNext[k];
      end;
      { a specialization is its instance: __is_empty(std::equal_to<int>)
        saw an uninstantiated template-id, not a class, and said 0, so
        libstdc++'s _Hashtable kept its empty hash and equality as members
        and every unordered_map was 64 bytes, g++'s 56 (ninja's BuildLog
        read its entries' size from the load factor) }
      if Assigned(CxtResolveHook) then
        for j := 0 to a - 1 do
          if (tys[j] >= 0) and (CtTKind[CtUnqual(tys[j])] = ctkSpecial) and not CxtDependent(tys[j]) then
            tys[j] := CxtResolveHook(tys[j]);
      tl := CtList(a);
      for j := 0 to a - 1 do CtListSet(tl, j, tys[j]);
      CxrWhy := '';
      Result := CxrValueTrait(CtNStr[n], tl, v);
      if not Result then CxeFail(CxrWhy);
    end;
    cnkSizeof, cnkAlignof: begin
      if CtNA[n] >= 0 then t := CtNType[CtNA[n]] else t := CtNType2[n];
      { an operand expression naming the parameters, in a body being
        instantiated: its type under the arguments, not the one sema gave
        the pattern. googletest's sizeof(IsContainerTest<T>(0)) picks an
        overload by SFINAE, and the pattern's pick held for every T }
      if (CtNA[n] >= 0) and (CxiInBody > 0) and (CxtCtxN > 0) and CxeNodeNamesParams(CtNA[n], 0) and
         Assigned(CxtDecltypeOf) then begin
        r := CxtDecltypeOf(CxiNode(CtNA[n]), CxiCurMapped);
        if r >= 0 then t := CtNonRef(r);
      end
      { outside a body (a default template argument, `enable_if<(sizeof
        (F::_p) != 0), int>`): the operand's type as decltype (e) would
        substitute it, so a member F lacks fails the substitution. sema
        typed the pattern's F::_p as something, and the overload stayed
        viable (fmt's get_file: ambiguous between the glibc and the
        apple FILE overloads) }
      else if (CtNA[n] >= 0) and (CxiInBody = 0) and (CxtCtxN > 0) and CxeNodeNamesParams(CtNA[n], 0) then begin
        r := CtNA[n];
        { `sizeof (F::m)` arrives as a comma with no left operand }
        while (r >= 0) and (CtNKind[r] = cnkComma) and (CtNA[r] < 0) and (CtNB[r] >= 0) do r := CtNB[r];
        if (CtNKind[r] = cnkName) and (CtNQual[r] = -2) and (CtNType2[r] >= 0) and (CtNTArgs[r] < 0) then begin
          { F::m, F a parameter: m looked up in the class F is (a
            non-static member named so is fine in sizeof) }
          c := CxtClassOf(CxtSubstType(CtNType2[r]));
          sv := -1;
          if c >= 0 then sv := CxtMemberDecl(c, CtNStr[r])
          else begin
            { an enumeration's enumerator (llvm BitmaskEnum.h's
              `sizeof (E::LLVM_BITMASK_LARGEST_ENUMERATOR) >= 0`): an
              enum without it is the ill-formed case }
            c := CtUnqual(CxtSubstType(CtNType2[r]));
            if (c >= 0) and (CtTKind[c] = ctkEnum) and (CtTDecl[c] >= 0) then begin
              c := CtTDecl[c];
              if CtDInner[c] >= 0 then sv := CtLookupHere(CtDInner[c], CtNStr[r]);
              while (sv >= 0) and (CtDKind[sv] = cdkUsing) and (CtDTarget[sv] >= 0) do sv := CtDTarget[sv];
            end else c := -1;
          end;
          if (sv < 0) or (CtDType[sv] < 0) then begin
            { F neither a class nor an enumeration has no members at all:
              fmt's locale_ref (const Locale &) with FMT_ENABLE_IF (sizeof
              (Locale::collate) != 0) stayed a converting constructor from
              const char[2] and int (format-test: isalpha "was not
              declared" in its body) }
            if (c < 0) and (CxtSubstType(CtNType2[r]) >= 0) and not CxtDependent(CxtSubstType(CtNType2[r])) then c := 0;
            if (c >= 0) and CxeCtxArgsKnown then CxtSizeofIllFormed := True;
            Result := CxeFail('sizeof of an ill-formed expression'); Exit;
          end;
          t := CtNonRef(CtDType[sv]);
        end else begin
          { looked up from the template's own scope: the made-up decltype
            has no scope of its own recorded (CpDecltypeScopeOf) }
          ps := CxiBaseScope;
          if CxiBaseScope < 0 then CxiBaseScope := CxtCtxScope;
          r := CxtSubstType(CtTyDecltype(CtNA[n]));
          CxiBaseScope := ps;
          if CxtSubstFailed or (r < 0) or CxtDependent(r) then begin
            if CxtSubstFailed then CxtSizeofIllFormed := True;
            Result := CxeFail('sizeof of an ill-formed expression'); Exit;
          end;
          t := CtNonRef(r);
        end;
      end;
      { an operand sema never typed (a class template member's
        initializer naming no parameter, `sizeof (f (0))` with f a
        non-template static member): typed now as decltype would be, from
        the template's scope. A default `Has = HI<R>::Value` named inside
        a function template did not fold, and Has had no value }
      if (t < 0) and (CtNA[n] >= 0) and (CxtCtxN > 0) then begin
        ps := CxiBaseScope;
        if CxiBaseScope < 0 then CxiBaseScope := CxtCtxScope;
        sib := CxiInBody;
        if sib > 0 then Inc(CxiInBodyHeld);
        CxiInBody := 0;
        r := CxtSubstType(CtTyDecltype(CtNA[n]));
        CxiInBody := sib;
        if sib > 0 then Dec(CxiInBodyHeld);
        CxiBaseScope := ps;
        if not CxtSubstFailed and (r >= 0) and not CxtDependent(r) then t := CtNonRef(r);
      end;
      { a narrow string literal the parser folds before sema typed it, in a
        template argument (clang ItaniumMangle.cpp's SmallString<sizeof
        ("_GUID_12345678_1234_1234_1234_1234567890ab")>): its bytes and the 0 }
      r := CtNA[n];
      while (r >= 0) and (CtNKind[r] = cnkComma) and (CtNA[r] < 0) and (CtNB[r] >= 0) do r := CtNB[r];   { (e) }
      if (r >= 0) and (CtNKind[r] = cnkStrLit) and (CtNIVal[r] <= 1) and
         ((t < 0) or (CtTKind[CtUnqual(t)] <> ctkArray) or (CtTN[CtUnqual(t)] < 0)) then begin
        if CtNKind[n] = cnkSizeof then v := Length(CtNStr[r]) + 1 else v := 1;
        Result := True;
        Exit;
      end;
      t := CxtSubstType(t);   { sizeof(_Tp) in a pattern's initializer }
      if not CxeSizeAlign(t, sz, al) then begin Result := CxeFail('the size of an incomplete or unsized type'); Exit; end;
      if CtNKind[n] = cnkSizeof then v := sz else v := al;
      Result := True;
    end;
  else
    Result := CxeFail('an expression constexpr evaluation does not handle yet (kind ' + CtIntS(CtNKind[n]) + ')');
  end;
end;

function CxeEval(n: Integer; var v: Int64): Boolean;
var d: Double;
begin
  if (n >= 0) and ((CtNKind[n] = cnkFloatLit) or
     ((CtNKind[n] in [cnkBinary, cnkUnary, cnkCast]) and (CtNOp[n] <> '++') and (CtNOp[n] <> '--') and (CtNOp[n] <> '*') and
      ((CxeDepth > 0) or (CxeFltOk > 0)) and CxeIsFloatNode(n)) or
     ((CtNKind[n] = cnkBinary) and (CtNOp[n] = '*') and ((CxeDepth > 0) or (CxeFltOk > 0)) and CxeIsFloatNode(n))) then
  begin
    Result := False;
    if (CxeDepth = 0) and (CxeFltOk = 0) then begin CxeFail('a floating value'); Exit; end;
    if CxeEvalF(n, d) then begin v := CxeMakeFlt(d); Result := True; end;
    Exit;
  end;
  Result := CxeEval0(n, v);
  if Result and CxeIsFlt(v) and (CxeDepth = 0) and (CxeFltOk = 0) then Result := CxeFail('a floating value');
end;

{ hands the template unit this evaluator for non-type template arguments
  (CxtArgEval); the frontend calls it once before it starts }
procedure CxeInstallHooks;
begin
  CxtArgEval := @CxeEval;
  CxtArgEntity := @CxeArgEntity;
end;
