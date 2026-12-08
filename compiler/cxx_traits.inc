{ ============================================================================
  cxx_traits.inc -- gcc's type-trait builtins on the model of cxx_ast.inc.
  C++17 workstream B. Include after cxx_overload.inc (it uses CxoIcs);
  cxx_constexpr.inc evaluates cnkTypeTrait nodes through it.

  libstdc++ 15 uses a builtin unguarded, or behind
  _GLIBCXX_USE_BUILTIN_TRAIT, which follows __has_builtin. pxx claims
  none, so the guarded ones fall back to the library's own templates. The
  unguarded ones are evaluated here:

    CxrValueTrait(name, types, var v): Boolean
      the value of __is_xxx(types...) / __has_xxx(types...); False with
      CxrWhy when name is not one handled here.
  The type-yielding builtins (__underlying_type(T), __remove_cv(T), ...)
  are CxtTypeTrait in cxx_template.inc, which CxtSubstType calls for a
  ctkTrait whose operands are not dependent.

  Class properties follow [class.prop] / [dcl.init.aggr] for C++17 (an
  aggregate may have defaulted constructors). They are worked out from
  what the parser records (cdfVirtual, cdfPure, cdfDeleted, cdfDefaulted,
  cdfCtor, cdfDtor, access, bases). Constructibility and assignability
  need overload resolution on constructors and are not here yet.
  ============================================================================ }

var
  CxrWhy: AnsiString = '';

{ the class decl of class type t (cv ignored), or -1 }
function CxrClass(t: Integer): Integer;
var u: Integer;
begin
  Result := -1;
  if t < 0 then Exit;
  u := CtUnqual(t);
  if CtTKind[u] = ctkClass then Result := CtTDecl[u];
end;

function CxrIsScalarish(t: Integer): Boolean;
var u: Integer;
begin
  u := CtUnqual(t);
  Result := (CtTKind[u] = ctkBuiltin) and (CtTB[u] <> ctbVoid) or (CtTKind[u] = ctkPtr) or
            (CtTKind[u] = ctkMemPtr) or (CtTKind[u] = ctkEnum);
end;

{ the element type of an array type, through all its dimensions }
function CxrElem(t: Integer): Integer;
begin
  Result := CtUnqual(t);
  while CtTKind[Result] = ctkArray do Result := CtUnqual(CtTSub[Result]);
end;

{ the members of class d, by kind }
function CxrFirst(d: Integer): Integer;
begin
  Result := -1;
  if CtDInner[d] >= 0 then Result := CtSFirst[CtDInner[d]];
end;

function CxrIsDataMember(m: Integer): Boolean;
begin
  Result := (CtDKind[m] = cdkField) or ((CtDKind[m] = cdkVar) and ((CtDFlags[m] and cdfStatic) = 0) and
            (CtDScope[m] >= 0) and (CtSKind[CtDScope[m]] = cskClass));
end;

function CxrIsFunc(m: Integer): Boolean;
begin
  Result := CtDKind[m] = cdkFunc;
end;

{ is member function m of class d virtual: declared so, or overriding a
  virtual function of a base (same name and type) }
function CxrBaseHasVirtual(d: Integer; const name: AnsiString; ty: Integer; dtor: Boolean): Boolean; forward;

function CxrMemberVirtual(d, m: Integer): Boolean;
begin
  Result := (CtDFlags[m] and (cdfVirtual or cdfOverride or cdfFinal or cdfPure)) <> 0;
  if not Result then
    Result := CxrBaseHasVirtual(d, CtDName[m], CtDType[m], (CtDFlags[m] and cdfDtor) <> 0);
end;

function CxrBaseHasVirtual(d: Integer; const name: AnsiString; ty: Integer; dtor: Boolean): Boolean;
var i, b, m: Integer;
begin
  Result := False;
  for i := 0 to CtListLen(CtDBases[d]) - 1 do begin
    b := CxrClass(CtBType[CtListAt(CtDBases[d], i)]);
    if b < 0 then Continue;
    m := CxrFirst(b);
    while m >= 0 do begin
      if CxrIsFunc(m) and
         ((dtor and ((CtDFlags[m] and cdfDtor) <> 0)) or
          ((not dtor) and (CtDName[m] = name) and (CtDType[m] = ty))) and CxrMemberVirtual(b, m) then begin
        Result := True; Exit;
      end;
      m := CtDNextInScope[m];
    end;
    if CxrBaseHasVirtual(b, name, ty, dtor) then begin Result := True; Exit; end;
  end;
end;

function CxrHasVirtualBase(d: Integer): Boolean;
var i, b: Integer;
begin
  Result := False;
  for i := 0 to CtListLen(CtDBases[d]) - 1 do begin
    b := CtListAt(CtDBases[d], i);
    if CtBVirtual[b] then begin Result := True; Exit; end;
    if (CxrClass(CtBType[b]) >= 0) and CxrHasVirtualBase(CxrClass(CtBType[b])) then begin Result := True; Exit; end;
  end;
end;

{ [class.virtual]: declares or inherits a virtual function }
function CxrPolymorphic(d: Integer): Boolean;
var m, i, b: Integer;
begin
  Result := False;
  m := CxrFirst(d);
  while m >= 0 do begin
    if CxrIsFunc(m) and CxrMemberVirtual(d, m) then begin Result := True; Exit; end;
    m := CtDNextInScope[m];
  end;
  for i := 0 to CtListLen(CtDBases[d]) - 1 do begin
    b := CxrClass(CtBType[CtListAt(CtDBases[d], i)]);
    if (b >= 0) and CxrPolymorphic(b) then begin Result := True; Exit; end;
  end;
end;

{ the pure virtual functions d has no final overrider for, as 'name#type|' }
function CxrPureSet(d: Integer): AnsiString;
var m, i, b, p: Integer; inherited_, k, rest: AnsiString; overridden: Boolean;
begin
  Result := '';
  m := CxrFirst(d);
  while m >= 0 do begin
    if CxrIsFunc(m) and ((CtDFlags[m] and cdfPure) <> 0) then
      Result := Result + CtDName[m] + '#' + CtIntS(CtDType[m]) + '|';
    m := CtDNextInScope[m];
  end;
  for i := 0 to CtListLen(CtDBases[d]) - 1 do begin
    b := CxrClass(CtBType[CtListAt(CtDBases[d], i)]);
    if b < 0 then Continue;
    inherited_ := CxrPureSet(b);
    while inherited_ <> '' do begin
      p := Pos('|', inherited_);
      k := Copy(inherited_, 1, p - 1); inherited_ := Copy(inherited_, p + 1, Length(inherited_));
      overridden := False;
      m := CxrFirst(d);
      while m >= 0 do begin
        if CxrIsFunc(m) and ((CtDFlags[m] and cdfPure) = 0) and
           (CtDName[m] + '#' + CtIntS(CtDType[m]) = k) then overridden := True;
        m := CtDNextInScope[m];
      end;
      rest := '|' + Result;
      if (not overridden) and (Pos('|' + k + '|', rest) = 0) then Result := Result + k + '|';
    end;
  end;
end;

function CxrIsEmpty(d: Integer): Boolean;
var m, i, b: Integer;
begin
  Result := False;
  if CtDKind[d] = cdkUnion then Exit;
  if CxrPolymorphic(d) or CxrHasVirtualBase(d) then Exit;
  m := CxrFirst(d);
  while m >= 0 do begin
    if CxrIsDataMember(m) then Exit;
    m := CtDNextInScope[m];
  end;
  for i := 0 to CtListLen(CtDBases[d]) - 1 do begin
    b := CxrClass(CtBType[CtListAt(CtDBases[d], i)]);
    if (b >= 0) and not CxrIsEmpty(b) then Exit;
  end;
  Result := True;
end;

{ a special member's kind: 1 default ctor, 2 copy ctor, 3 move ctor,
  4 copy assignment, 5 move assignment, 6 destructor, 7 another ctor, 0 none }
function CxrSpecial(d, m: Integer): Integer;
var ps, p0, u: Integer;
begin
  Result := 0;
  if not CxrIsFunc(m) then Exit;
  if (CtDFlags[m] and cdfDtor) <> 0 then begin Result := 6; Exit; end;
  ps := -1;
  if (CtDType[m] >= 0) and (CtTKind[CtDType[m]] = ctkFunc) then ps := CtTList[CtDType[m]];
  p0 := -1; u := -1;
  if CtListLen(ps) >= 1 then begin
    p0 := CtListAt(ps, 0);
    if CtIsRef(p0) then u := CtUnqual(CtNonRef(p0));
  end;
  if (CtDFlags[m] and cdfCtor) <> 0 then begin
    if CtListLen(ps) = 0 then Result := 1
    else if (CtListLen(ps) = 1) and (u >= 0) and (CxrClass(u) = d) then begin
      if CtTKind[p0] = ctkLRef then Result := 2 else Result := 3;
    end else Result := 7;
    Exit;
  end;
  if ((CtDFlags[m] and cdfOperator) <> 0) and (CtDName[m] = 'operator=') and (CtListLen(ps) = 1) and
     (u >= 0) and (CxrClass(u) = d) then begin
    if CtTKind[p0] = ctkLRef then Result := 4 else Result := 5;
  end;
end;

{ user-provided: user-declared and neither defaulted nor deleted on its first declaration }
function CxrUserProvided(m: Integer): Boolean;
begin
  Result := ((CtDFlags[m] and (cdfDefaulted or cdfDeleted or cdfImplicit)) = 0);
end;

{ [class.copy]: d's copy and move operations and destructor are all trivial
  or deleted, at least one is not deleted, and the destructor is trivial }
function CxrTrivCopyable(t: Integer): Boolean; forward;

function CxrClassTrivCopyable(d: Integer): Boolean;
var m, k, i: Integer; anyLive: Boolean; declared: array[2..6] of Boolean;
begin
  Result := False;
  if CxrPolymorphic(d) or CxrHasVirtualBase(d) then Exit;
  anyLive := False;
  for k := 2 to 6 do declared[k] := False;
  m := CxrFirst(d);
  while m >= 0 do begin
    k := CxrSpecial(d, m);
    if (k >= 2) and (k <= 6) then begin
      if (k <> 6) and ((CtDFlags[m] and cdfDeleted) = 0) then anyLive := True;
      if (k = 6) and ((CtDFlags[m] and cdfDeleted) <> 0) then Exit;
      if CxrUserProvided(m) then Exit;
      declared[k] := True;
    end;
    if CxrIsDataMember(m) and not CxrTrivCopyable(CtDType[m]) then Exit;
    m := CtDNextInScope[m];
  end;
  { the implicitly declared ones ([class.copy.ctor], [class.copy.assign]):
    a copy operation unless a move operation is user-declared, the move
    operations unless a copy operation or the destructor is; all trivial }
  if not (declared[3] or declared[5]) and not (declared[2] and declared[4]) then anyLive := True;
  if not (declared[2] or declared[3] or declared[4] or declared[5] or declared[6]) then anyLive := True;
  if not anyLive then Exit;
  for i := 0 to CtListLen(CtDBases[d]) - 1 do
    if not CxrTrivCopyable(CtBType[CtListAt(CtDBases[d], i)]) then Exit;
  Result := True;
end;

function CxrTrivCopyable(t: Integer): Boolean;
var e: Integer;
begin
  Result := False;
  if CtIsRef(t) then Exit;
  e := CxrElem(t);
  if CxrIsScalarish(e) then begin Result := True; Exit; end;
  if CxrClass(e) >= 0 then Result := CxrClassTrivCopyable(CxrClass(e));
end;

{ a trivial default constructor: none user-provided, no constructor
  user-declared that suppresses the implicit one, no virtual, no default
  member initializer, and trivial ones in the bases and members }
function CxrTrivDefault(t: Integer): Boolean; forward;

function CxrClassTrivDefault(d: Integer): Boolean;
var m, k, i: Integer; anyCtor, defaultOk: Boolean;
begin
  Result := False;
  if CxrPolymorphic(d) or CxrHasVirtualBase(d) then Exit;
  anyCtor := False; defaultOk := False;
  m := CxrFirst(d);
  while m >= 0 do begin
    k := CxrSpecial(d, m);
    if (k = 1) or (k = 2) or (k = 3) or (k = 7) then anyCtor := True;
    if k = 1 then begin
      if CxrUserProvided(m) or ((CtDFlags[m] and cdfDeleted) <> 0) then Exit;
      defaultOk := True;
    end;
    if CxrIsDataMember(m) then begin
      if CtDBody[m] >= 0 then Exit;
      if not CxrTrivDefault(CtDType[m]) then Exit;
    end;
    m := CtDNextInScope[m];
  end;
  if anyCtor and not defaultOk then Exit;
  for i := 0 to CtListLen(CtDBases[d]) - 1 do
    if not CxrTrivDefault(CtBType[CtListAt(CtDBases[d], i)]) then Exit;
  Result := True;
end;

function CxrTrivDefault(t: Integer): Boolean;
var e: Integer;
begin
  Result := False;
  if CtIsRef(t) then Exit;
  e := CxrElem(t);
  if CxrIsScalarish(e) then begin Result := True; Exit; end;
  if CxrClass(e) >= 0 then Result := CxrClassTrivDefault(CxrClass(e));
end;

function CxrTrivial(t: Integer): Boolean;
begin
  Result := CxrTrivCopyable(t) and CxrTrivDefault(t);
end;

{ [class.prop]/3 standard-layout }
function CxrStdLayout(t: Integer): Boolean; forward;

{ does d or one of its bases (excluding empty ones) declare data? the
  number of classes in d's hierarchy that do }
function CxrDataClasses(d: Integer): Integer;
var m, i, b: Integer; has: Boolean;
begin
  has := False;
  m := CxrFirst(d);
  while m >= 0 do begin
    if CxrIsDataMember(m) then has := True;
    m := CtDNextInScope[m];
  end;
  Result := Ord(has);
  for i := 0 to CtListLen(CtDBases[d]) - 1 do begin
    b := CxrClass(CtBType[CtListAt(CtDBases[d], i)]);
    if b >= 0 then Result := Result + CxrDataClasses(b);
  end;
end;

function CxrClassStdLayout(d: Integer): Boolean;
var m, i, acc: Integer;
begin
  Result := False;
  if CxrPolymorphic(d) or CxrHasVirtualBase(d) then Exit;
  acc := -1;
  m := CxrFirst(d);
  while m >= 0 do begin
    if CxrIsDataMember(m) then begin
      if (acc >= 0) and (CtDAccess[m] <> acc) then Exit;
      acc := CtDAccess[m];
      if not CxrStdLayout(CtDType[m]) then Exit;
    end;
    m := CtDNextInScope[m];
  end;
  for i := 0 to CtListLen(CtDBases[d]) - 1 do
    if not CxrStdLayout(CtBType[CtListAt(CtDBases[d], i)]) then Exit;
  if CxrDataClasses(d) > 1 then Exit;
  Result := True;
end;

function CxrStdLayout(t: Integer): Boolean;
var e: Integer;
begin
  Result := False;
  if CtIsRef(t) then Exit;
  e := CxrElem(t);
  if CxrIsScalarish(e) then begin Result := True; Exit; end;
  if CxrClass(e) >= 0 then Result := CxrClassStdLayout(CxrClass(e));
end;

{ C++17 [dcl.init.aggr]: an array, or a class with no user-provided,
  explicit or inherited constructors, no private or protected non-static
  data members, no virtual functions, and no virtual, private or protected
  bases }
function CxrAggregate(t: Integer): Boolean;
var u, d, m, i, b: Integer;
begin
  Result := False;
  u := CtUnqual(t);
  if CtTKind[u] = ctkArray then begin Result := True; Exit; end;
  d := CxrClass(u);
  if d < 0 then Exit;
  if CxrPolymorphic(d) then Exit;
  m := CxrFirst(d);
  while m >= 0 do begin
    if CxrIsFunc(m) and ((CtDFlags[m] and cdfCtor) <> 0) and
       (CxrUserProvided(m) or ((CtDFlags[m] and cdfExplicit) <> 0)) then Exit;
    if CxrIsDataMember(m) and (CtDAccess[m] <> ctaPublic) and (CtDAccess[m] <> ctaNone) then Exit;
    m := CtDNextInScope[m];
  end;
  for i := 0 to CtListLen(CtDBases[d]) - 1 do begin
    b := CtListAt(CtDBases[d], i);
    if CtBVirtual[b] then Exit;
    if (CtBAccess[b] = ctaPrivate) or (CtBAccess[b] = ctaProtected) then Exit;
    if (CtBAccess[b] = ctaNone) and ((CtDFlags[d] and cdfStruct) = 0) then Exit;
  end;
  Result := True;
end;

{ is class b a base of class d (directly or not), or d itself? }
function CxrIsBaseOf(b, d: Integer): Boolean;
var i: Integer;
begin
  Result := b = d;
  if Result then Exit;
  for i := 0 to CtListLen(CtDBases[d]) - 1 do
    if (CxrClass(CtBType[CtListAt(CtDBases[d], i)]) >= 0) and
       CxrIsBaseOf(b, CxrClass(CtBType[CtListAt(CtDBases[d], i)])) then begin Result := True; Exit; end;
end;

function CxrHasVirtualDtor(d: Integer): Boolean;
var m: Integer;
begin
  Result := False;
  m := CxrFirst(d);
  while m >= 0 do begin
    if CxrIsFunc(m) and ((CtDFlags[m] and cdfDtor) <> 0) and CxrMemberVirtual(d, m) then begin Result := True; Exit; end;
    m := CtDNextInScope[m];
  end;
  Result := CxrBaseHasVirtual(d, '', -1, True);
end;

{ [meta.rel]: is `To test() { return declval<From>(); }` well-formed? }
function CxrConvertible(f, t: Integer): Boolean;
var s: TCxoIcs; cat, fu: Integer;
begin
  Result := False;
  if (CtTKind[CtUnqual(t)] = ctkBuiltin) and (CtTB[CtUnqual(t)] = ctbVoid) then begin
    Result := (CtTKind[CtUnqual(f)] = ctkBuiltin) and (CtTB[CtUnqual(f)] = ctbVoid); Exit;
  end;
  if (CtTKind[CtUnqual(t)] = ctkFunc) or (CtTKind[CtUnqual(t)] = ctkArray) then Exit;
  if (CtTKind[CtUnqual(f)] = ctkBuiltin) and (CtTB[CtUnqual(f)] = ctbVoid) then Exit;
  { declval<From>() is an xvalue of From (an lvalue for From = U&) }
  if CtTKind[f] = ctkLRef then begin cat := ccLvalue; fu := CtNonRef(f); end
  else begin cat := ccXvalue; fu := CtNonRef(f); end;
  CxoIcs(fu, cat, -1, t, True, s);
  Result := (s.Kind <> cxcNone) and not s.Ambiguous;
end;

function CxrValueTrait(const name: AnsiString; types: Integer; var v: Int64): Boolean;
var t, u, t2, d: Integer; b: Boolean; e: AnsiString;
begin
  Result := True; v := 0;
  if CtListLen(types) < 1 then begin CxrWhy := name + ' without operands'; Result := False; Exit; end;
  t := CtListAt(types, 0);
  u := CtUnqual(t);
  t2 := -1;
  if CtListLen(types) >= 2 then t2 := CtListAt(types, 1);
  d := CxrClass(t);
  e := name;
  if e = '__is_enum' then b := CtTKind[u] = ctkEnum
  else if e = '__is_scoped_enum' then b := (CtTKind[u] = ctkEnum) and ((CtDFlags[CtTDecl[u]] and cdfScopedEnum) <> 0)
  else if e = '__is_union' then b := (d >= 0) and (CtDKind[d] = cdkUnion)
  else if e = '__is_class' then b := (d >= 0) and (CtDKind[d] <> cdkUnion)
  else if e = '__is_reference' then b := CtIsRef(t)
  else if e = '__is_pointer' then b := CtTKind[u] = ctkPtr
  else if e = '__is_array' then b := CtTKind[u] = ctkArray
  else if e = '__is_bounded_array' then b := (CtTKind[u] = ctkArray) and (CtTN[u] >= 0)
  else if e = '__is_unbounded_array' then b := (CtTKind[u] = ctkArray) and (CtTN[u] < 0)
  else if e = '__is_function' then b := CtTKind[u] = ctkFunc
  else if e = '__is_member_pointer' then b := CtTKind[u] = ctkMemPtr
  else if e = '__is_member_function_pointer' then b := (CtTKind[u] = ctkMemPtr) and (CtTKind[CtTSub[u]] = ctkFunc)
  else if e = '__is_member_object_pointer' then b := (CtTKind[u] = ctkMemPtr) and (CtTKind[CtTSub[u]] <> ctkFunc)
  else if e = '__is_object' then
    b := (not CtIsRef(t)) and (CtTKind[u] <> ctkFunc) and not ((CtTKind[u] = ctkBuiltin) and (CtTB[u] = ctbVoid))
  else if e = '__is_const' then b := (not CtIsRef(t)) and ((CtTCv[t] and CtCvConst) <> 0)
  else if e = '__is_volatile' then b := (not CtIsRef(t)) and ((CtTCv[t] and CtCvVolatile) <> 0)
  else if e = '__is_empty' then b := (d >= 0) and CxrIsEmpty(d)
  else if e = '__is_polymorphic' then b := (d >= 0) and CxrPolymorphic(d)
  else if e = '__is_abstract' then b := (d >= 0) and (CxrPureSet(d) <> '')
  else if e = '__is_final' then b := (d >= 0) and ((CtDFlags[d] and cdfFinal) <> 0)
  else if e = '__has_virtual_destructor' then b := (d >= 0) and CxrHasVirtualDtor(d)
  else if e = '__is_aggregate' then b := CxrAggregate(t)
  else if e = '__is_standard_layout' then b := CxrStdLayout(t)
  else if e = '__is_trivial' then b := CxrTrivial(t)
  else if e = '__is_trivially_copyable' then b := CxrTrivCopyable(t)
  else if e = '__is_pod' then b := CxrTrivial(t) and CxrStdLayout(t)
  else if (e = '__is_same') or (e = '__is_same_as') then b := (t2 >= 0) and (t = t2)
  else if e = '__is_base_of' then
    b := (t2 >= 0) and (d >= 0) and (CxrClass(t2) >= 0) and CxrIsBaseOf(d, CxrClass(t2))
  else if e = '__is_convertible' then b := (t2 >= 0) and CxrConvertible(t, t2)
  else if e = '__is_convertible_to' then b := (t2 >= 0) and CxrConvertible(t, t2)
  else begin
    CxrWhy := 'the trait ' + name + ' is not evaluated yet';
    Result := False; Exit;
  end;
  v := Ord(b);
end;

