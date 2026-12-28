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
  resolve overloads on constructors and operator=, with the implicitly
  declared special members modelled (CxrImplicit).
  ============================================================================ }

var
  CxrWhy: AnsiString = '';
  { set while a base subobject's special member is checked for the
    derived class's implicit one: the base's protected members are
    accessible there ([class.protected]; googletest's MatcherBase declares
    its copy and move protected, and Matcher's implicit assignments use them) }
  CxrAnyAccess: Boolean = False;   { CxrSubobjectsOk asks whether a member that exists may throw }
  CxrForBase: Boolean = False;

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

{ the innermost element type of an array, with its cv; t otherwise }
function CxrElemCv(t: Integer): Integer;
begin
  Result := t;
  while CtTKind[Result] = ctkArray do Result := CtTSub[Result];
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

{ is m a constructor template: a template whose function is a constructor
  (in a class template instance a clone whose pattern is the member
  template, whose pattern is the function, as CxsTmplFunc walks) }
function CxrIsCtorTemplate(m: Integer): Boolean;
var d: Integer;
begin
  Result := False;
  if (CtDKind[m] <> cdkTemplate) or (CtDPattern[m] < 0) then Exit;
  d := CtDPattern[m];
  if (CtDKind[d] = cdkTemplate) and (CtDPattern[d] >= 0) then d := CtDPattern[d];
  Result := (CtDKind[d] = cdkFunc) and ((CtDFlags[d] and cdfCtor) <> 0);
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
    { an empty [[no_unique_address]] member takes no room (libstdc++'s
      _Hashtable_ebo_helper<E> is empty, as an empty base would be) }
    if CxrIsDataMember(m) and not (((CtDFlags[m] and cdfNoUnique) <> 0) and (CxrClass(CtDType[m]) >= 0) and
                                   not CtIsRef(CtDType[m]) and CxrIsEmpty(CxrClass(CtDType[m]))) then Exit;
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
  { operator=(X) by value is a copy assignment too ([class.copy.assign]/1) }
  if (u < 0) and (p0 >= 0) and not CtIsRef(p0) then u := CtUnqual(p0);
  if ((CtDFlags[m] and cdfOperator) <> 0) and (CtDName[m] = 'operator=') and (CtListLen(ps) = 1) and
     (u >= 0) and (CxrClass(u) = d) then begin
    if CtTKind[p0] = ctkRRef then Result := 5 else Result := 4;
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
    { `using B::B;`: inherited constructors (a struct deriving from
      std::vector<int> with them took `{ 4, 5 }` as aggregate
      initialization of its base, vector (4) beside a stray 5) }
    if (CtDKind[m] = cdkUsing) and ((CtDFlags[m] and cdfCtor) <> 0) then Exit;
    { ...also as CxsInheritedCtors finds them: a using named after a base
      (`using std::vector<T>::vector;` in a partial specialization, not
      flagged by the parser) }
    if CtDKind[m] = cdkUsing then
      for i := 0 to CtListLen(CtDBases[d]) - 1 do begin
        b := CxrClass(CtBType[CtListAt(CtDBases[d], i)]);
        if (b >= 0) and (CtDName[b] = CtDName[m]) then Exit;
      end;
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
var i, c: Integer;
begin
  Result := b = d;
  if Result then Exit;
  for i := 0 to CtListLen(CtDBases[d]) - 1 do
  begin
    { a base written as a template-id names its instance, made if need be
      (as CxrTrivDtor resolves an element): `struct F : FormatAdapter<int>`
      had no class for a base not instantiated yet, and
      is_base_of<format_adapter, F> was false. llvm formatv then took
      missing_format_adapter for F (FormatVariadicTest.FormatAdapter) }
    c := CxrClass(CxsResolveT(CtBType[CtListAt(CtDBases[d], i)]));
    if (c >= 0) and CxrIsBaseOf(b, c) then begin Result := True; Exit; end;
  end;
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

{ [class.dtor]/8: a trivial destructor is not user-provided, not virtual,
  and every base's and data member's is trivial; a scalar's (and a
  reference's) is trivial }
function CxrTrivDtor(t: Integer): Boolean;
var e, d, m, i: Integer;
begin
  Result := True;
  if CtIsRef(t) then Exit;
  { a template-id names its instance (std::pair<edge, edge>: gcc vec's
    pop_ret_type was void, so `edge_pair e = edges.pop ()` failed) }
  e := CxsResolveT(CxrElem(t));
  if CxrIsScalarish(e) then Exit;
  d := CxrClass(e);
  if d < 0 then begin Result := False; Exit; end;
  Result := False;
  if CxrHasVirtualDtor(d) then Exit;
  m := CxrFirst(d);
  while m >= 0 do begin
    if (CxrSpecial(d, m) = 6) and (CxrUserProvided(m) or ((CtDFlags[m] and cdfDeleted) <> 0)) then Exit;
    if CxrIsDataMember(m) and not CxrTrivDtor(CtDType[m]) then Exit;
    m := CtDNextInScope[m];
  end;
  for i := 0 to CtListLen(CtDBases[d]) - 1 do
    if not CxrTrivDtor(CtBType[CtListAt(CtDBases[d], i)]) then Exit;
  Result := True;
end;

{ [meta.rel]: is `To test() { return declval<From>(); }` well-formed? }
function CxrConvertible(f, t: Integer): Boolean;
var s: TCxoIcs; cat, fu: Integer;
begin
  Result := False;
  { a template-id names its instance (default_delete<TW>), whose
    constructors are then the ones looked at }
  f := CxsResolveT(f); t := CxsResolveT(t);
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

{ ---- constructibility and assignability ----

  [meta.unary.prop]: __is_constructible(T, Args...) is whether
  `T t(declval<Args>()...);` is well-formed, and __is_assignable(T, U)
  whether `declval<T>() = declval<U>()` is. For a class this is overload
  resolution over its constructors or operator= functions. The implicitly
  declared special members the parser leaves out ([class.default.ctor],
  [class.copy.ctor], [class.copy.assign]) are made here on demand. Each
  goes into a side scope owned by the class, out of name lookup's reach,
  with cdfImplicit (cdfDeleted when defined as deleted). A chosen function
  that is deleted or not public makes the expression ill-formed. The
  trivially_ forms also need the chosen function trivial, and the nothrow_
  forms need it noexcept; an implicit one is noexcept when the members' and
  bases' corresponding operations are. }

var
  CxrSideCls, CxrSideScope: array of Integer;
  CxrSideN: Integer = 0;
  CxrImpKey: array of Integer;   { class * 8 + kind }
  CxrImpDecl: array of Integer;  { the implicit member, or -1 when not declared }
  CxrImpN: Integer = 0;

function CxrSideScopeOf(d: Integer): Integer;
var i: Integer;
begin
  for i := 0 to CxrSideN - 1 do
    if CxrSideCls[i] = d then begin Result := CxrSideScope[i]; Exit; end;
  if CxrSideN >= Length(CxrSideCls) then begin
    SetLength(CxrSideCls, CxrSideN * 2 + 8); SetLength(CxrSideScope, CxrSideN * 2 + 8);
  end;
  Result := CtScope(cskClass, -1, d);
  CxrSideCls[CxrSideN] := d; CxrSideScope[CxrSideN] := Result;
  CxrSideN := CxrSideN + 1;
end;

{ the types of d's bases and non-static data members, as a list }
function CxrSubobjectTypes(d: Integer): Integer;
var m, i, n: Integer; ts: array of Integer;
begin
  SetLength(ts, 0); n := 0;
  for i := 0 to CtListLen(CtDBases[d]) - 1 do begin
    SetLength(ts, n + 1); ts[n] := CtBType[CtListAt(CtDBases[d], i)]; n := n + 1;
  end;
  m := CxrFirst(d);
  while m >= 0 do begin
    if CxrIsDataMember(m) then begin SetLength(ts, n + 1); ts[n] := CtDType[m]; n := n + 1; end;
    m := CtDNextInScope[m];
  end;
  Result := CtListFrom(ts, n);
end;

function CxrConstructible(t, args, mode: Integer): Boolean; forward;
{ cxx_sema.inc: a conversion function of a class, explicit or not, to class cls }
function CxsConvFnTo(c, cls, depth: Integer): Integer; forward;
function CxrAssignable(t, u, mode: Integer): Boolean; forward;
{ cxx_sema.inc: is function f declared noexcept, and its condition true }
function CxsDeclaredNoexcept(f: Integer): Boolean; forward;

{ which special members d's user declares: declared[k] for CxrSpecial's kinds }
procedure CxrDeclared(d: Integer; var declared: array of Boolean);
var m, k: Integer;
begin
  for k := 0 to 7 do declared[k] := False;
  m := CxrFirst(d);
  while m >= 0 do begin
    k := CxrSpecial(d, m);
    if k > 0 then declared[k] := True;
    m := CtDNextInScope[m];
  end;
end;

{ does class b befriend class d (`friend class D;`, or `template <unsigned
  N> friend class D;` for an instance of D): clang UnresolvedSetImpl's
  private constructors, which UnresolvedSet<N> reaches; its implicit
  default constructor was deleted (SemaOpenMP's `UnresolvedSet<8> ()`) }
function CxrBefriends(b, d: Integer): Boolean;
var i, p: Integer;
begin
  Result := False;
  if (b < 0) or (d < 0) then Exit;
  p := CtDPattern[b];
  for i := 0 to CpFriendN - 1 do
    if ((CpFriendCls[i] = b) or ((p >= 0) and (CpFriendCls[i] = p))) and (CpFriendName[i] = CtDName[d]) then
    begin
      Result := True;
      Exit;
    end;
end;

{ is every subobject (base or member) of d OK for special member kind k
  with mode (0 well-formed, 1 trivial, 2 nothrow)? }
function CxrSubobjectsOk(d, k, mode: Integer): Boolean;
var l, i, t, m, nb: Integer; sv, svAny, ok: Boolean;
begin
  Result := False;
  { members that make the implicit default constructor or copy assignment deleted }
  m := CxrFirst(d);
  while m >= 0 do begin
    if CxrIsDataMember(m) then begin
      t := CtDType[m];
      if (k = 1) and (CtDBody[m] < 0) and
         (CtIsRef(t) or (((CtTCv[CtUnqual(t)] and CtCvConst) <> 0) or ((CtTCv[t] and CtCvConst) <> 0)) and (CxrClass(t) < 0)) then Exit;
      if ((k = 4) or (k = 5)) and (CtIsRef(t) or ((CtTCv[t] and CtCvConst) <> 0)) then Exit;
    end;
    m := CtDNextInScope[m];
  end;
  l := CxrSubobjectTypes(d);
  nb := CtListLen(CtDBases[d]);
  m := CxrFirst(d);
  for i := 0 to CtListLen(l) - 1 do begin
    t := CtListAt(l, i);
    { the data member this is, in CxrSubobjectTypes' order }
    if i >= nb then begin
      while (m >= 0) and not CxrIsDataMember(m) do m := CtDNextInScope[m];
      { one with a default member initializer is built by it, not by its
        default constructor ([class.default.ctor]/2.5): llvm's
        `Error Err = Error::success ();`, Error () protected
        (DWARFDebugArangeSetTest's WarningHandler) }
      if (k = 1) and (m >= 0) and (CtDBody[m] >= 0) then begin m := CtDNextInScope[m]; Continue; end;
      if m >= 0 then m := CtDNextInScope[m];
    end;
    if CtIsRef(t) then Continue;
    t := CxrElem(t);
    sv := CxrForBase;
    CxrForBase := i < nb;
    { std::pair's private base __pair_base, whose friend it is: the
      defaulted member is there, so it can reach its subobjects' }
    svAny := CxrAnyAccess;
    CxrAnyAccess := (mode = 2) or ((i < nb) and CxrBefriends(CxrClass(t), d));
    ok := True;
    case k of
      1: if (CxrClass(t) >= 0) and not CxrConstructible(t, CtList(0), mode) then ok := False;
      2: if not CxrConstructible(t, CtListFrom([CtTyLRef(CtTyCv(t, CtCvConst))], 1), mode) then ok := False;
      3: if not CxrConstructible(t, CtListFrom([CtTyRRef(t)], 1), mode) then ok := False;
      4: if not CxrAssignable(CtTyLRef(t), CtTyLRef(CtTyCv(t, CtCvConst)), mode) then ok := False;
      5: if not CxrAssignable(CtTyLRef(t), CtTyRRef(t), mode) then ok := False;
    end;
    CxrForBase := sv;
    CxrAnyAccess := svAny;
    if not ok then Exit;
  end;
  Result := True;
end;

{ the implicitly declared special member of kind k (1 default ctor, 2 copy
  ctor, 3 move ctor, 4 copy assignment, 5 move assignment) of class d, or
  -1 when it is not implicitly declared }
function CxrImplicit(d, k: Integer): Integer;
var i, sc, cls, f, ps: Integer; declared: array[0..7] of Boolean; deleted, make, open: Boolean;
begin
  { asked while d is only declared or still being defined, the answer
    holds for what is declared so far and is not remembered: llvm's
    json::Value, asked about through its forward declaration, kept an
    implicit move assignment that later competed with its declared
    operator= (Value &&) (`Out = nullptr` was ambiguous, JSON.cpp:424) }
  open := CpClassIsOpen(d) or
          (((CtDFlags[d] and cdfDefined) = 0) and ((CtDFlags[d] and cdfInstantiated) = 0));
  { ... or an instance whose members are still being cloned: nlohmann's
    basic_json<>, asked about before its operator= (basic_json) was
    cloned, kept an implicit copy assignment, and `j["n"] = nullptr` was
    ambiguous }
  for i := 0 to CxtCloningN - 1 do
    if CxtCloningCls[i] = d then open := True;
  if not open then
    for i := 0 to CxrImpN - 1 do
      if CxrImpKey[i] = d * 8 + k then begin Result := CxrImpDecl[i]; Exit; end;
  CxrDeclared(d, declared);
  deleted := False;
  case k of
    1: begin
      make := not (declared[1] or declared[2] or declared[3] or declared[7]);
      if make then deleted := not CxrSubobjectsOk(d, 1, 0);
    end;
    2: begin
      make := not declared[2];
      if make then deleted := declared[3] or declared[5] or not CxrSubobjectsOk(d, 2, 0);
    end;
    3: begin
      make := not (declared[2] or declared[3] or declared[4] or declared[5] or declared[6]);
      { a defaulted move constructor defined as deleted is ignored by overload resolution }
      if make and not CxrSubobjectsOk(d, 3, 0) then make := False;
    end;
    4: begin
      make := not declared[4];
      if make then deleted := declared[3] or declared[5] or not CxrSubobjectsOk(d, 4, 0);
    end;
    5: begin
      make := not (declared[2] or declared[3] or declared[4] or declared[5] or declared[6]);
      if make and not CxrSubobjectsOk(d, 5, 0) then make := False;
    end;
  else
    make := False;
  end;
  f := -1;
  if make then begin
    sc := CxrSideScopeOf(d);
    cls := CtTyClass(d);
    case k of
      1: ps := CtList(0);
      2, 4: ps := CtListFrom([CtTyLRef(CtTyCv(cls, CtCvConst))], 1);
    else
      ps := CtListFrom([CtTyRRef(cls)], 1);
    end;
    if k <= 3 then begin
      f := CtDecl(cdkFunc, sc, CtDName[d], 0);
      CtDType[f] := CtTyFunc(CtTBuiltin[ctbVoid], ps, 0, 0, 0);
      CtDFlags[f] := cdfCtor or cdfImplicit;
    end else begin
      f := CtDecl(cdkFunc, sc, 'operator=', 0);
      CtDType[f] := CtTyFunc(CtTyLRef(cls), ps, 0, 0, 0);
      CtDFlags[f] := cdfOperator or cdfImplicit;
    end;
    CtDAccess[f] := ctaPublic;
    if deleted then CtDFlags[f] := CtDFlags[f] or cdfDeleted;
  end;
  Result := f;
  if open then Exit;
  if CxrImpN >= Length(CxrImpKey) then begin
    SetLength(CxrImpKey, CxrImpN * 2 + 16); SetLength(CxrImpDecl, CxrImpN * 2 + 16);
  end;
  CxrImpKey[CxrImpN] := d * 8 + k; CxrImpDecl[CxrImpN] := f;
  CxrImpN := CxrImpN + 1;
end;

{ declval<A>(): an lvalue for an lvalue reference, else an xvalue }
function CxrDeclval(a: Integer): Integer;
begin
  Result := CtNode(cnkName, 0);
  CtNType[Result] := CtNonRef(a);
  if CtTKind[a] = ctkLRef then CtNCat[Result] := ccLvalue else CtNCat[Result] := ccXvalue;
end;

{ the category of CxrDeclval (t): read after the call, which may grow the
  node arrays (FPC took CtNCat's address first in CtNCat[CxrDeclval (u)]:
  llvm-gsymutil crashed in CxrAssignable) }
function CxrDeclvalCat(t: Integer): Integer;
var n: Integer;
begin
  n := CxrDeclval(t);
  Result := CtNCat[n];
end;

{ may the chosen special member r be used: not deleted, and public }
function CxrUsable(d, r: Integer): Boolean;
var acc, p, guard: Integer;
begin
  Result := (r >= 0) and ((CtDFlags[r] and cdfDeleted) = 0);
  if not Result then Exit;
  acc := CtDAccess[r];
  { a constructor template's specialization has the access of its
    template (__shared_ptr's public `explicit __shared_ptr(_Yp*)`) }
  p := CtDPattern[r]; guard := 0;
  while (acc = ctaNone) and (p >= 0) and (guard < 8) do begin
    acc := CtDAccess[p]; p := CtDPattern[p]; guard := guard + 1;
  end;
  if acc = ctaNone then begin
    if (CtDFlags[d] and cdfStruct) <> 0 then acc := ctaPublic else acc := ctaPrivate;
  end;
  Result := (acc = ctaPublic) or CxrAnyAccess or (CxrForBase and (acc = ctaProtected));
end;

{ the special member kind r is for class d (its own, or implicit), for mode checks }
function CxrKindOf(d, r: Integer): Integer;
var i: Integer;
begin
  Result := CxrSpecial(d, r);
  if Result <> 0 then Exit;
  for i := 0 to CxrImpN - 1 do
    if CxrImpDecl[i] = r then begin Result := CxrImpKey[i] mod 8; Exit; end;
end;

{ trivial or noexcept (mode 1, 2) as the chosen member r of class d is }
function CxrChosenOk(d, r, mode: Integer): Boolean;
var k: Integer; implicit_: Boolean;
begin
  Result := True;
  if mode = 0 then Exit;
  k := CxrKindOf(d, r);
  implicit_ := (CtDFlags[r] and (cdfImplicit or cdfDefaulted)) <> 0;
  if mode = 1 then begin
    if not implicit_ then begin Result := False; Exit; end;
    { [class.copy.ctor]/11, [class.copy.assign]/9: an implicit copy or
      move operation is trivial when the class has no virtual functions or
      bases and the one chosen for each subobject is trivial }
    case k of
      1: Result := CxrTrivDefault(CtTyClass(d));
      2, 3, 4, 5: Result := not CxrPolymorphic(d) and not CxrHasVirtualBase(d) and CxrSubobjectsOk(d, k, 1);
    else
      Result := False;
    end;
  end else begin
    { (it tested a flag nothing set: is_nothrow_copy_constructible and
      the like were false for every member a program declares) }
    if CxsDeclaredNoexcept(r) then Exit;
    if not implicit_ then begin Result := False; Exit; end;
    if (k >= 1) and (k <= 5) then Result := CxrSubobjectsOk(d, k, 2) else Result := False;
  end;
end;

{ a trait operand written as a template-id (pi<WR>, not instantiated yet):
  the class it names, which the trait needs complete; references and cv
  kept }
function CxrResolveOperand(t: Integer): Integer;
var u, r: Integer;
begin
  Result := t;
  if t < 0 then Exit;
  u := CtUnqual(CtNonRef(t));
  if CtTKind[u] <> ctkSpecial then Exit;
  r := CxsResolveT(u);
  if (r < 0) or (r = u) or (CtTKind[CtUnqual(r)] <> ctkClass) then Exit;
  r := CtTyCv(r, CtTCv[CtNonRef(t)]);
  if CtTKind[t] = ctkLRef then r := CtTyLRef(r)
  else if CtTKind[t] = ctkRRef then r := CtTyRRef(r);
  Result := r;
end;

function CxrResolveOperands(l: Integer): Integer;
var i: Integer;
begin
  Result := CtList(CtListLen(l));
  for i := 0 to CtListLen(l) - 1 do CtListSet(Result, i, CxrResolveOperand(CtListAt(l, i)));
end;

function CxrConstructible(t, args, mode: Integer): Boolean;
var u, d, n, m, i, r, nodes: Integer; cands: array of Integer; nc: Integer; s: TCxoIcs; any: Boolean;
begin
  Result := False;
  any := CxrAnyAccess;
  CxrAnyAccess := False;
  { pair<mode, poly_int<1, wide_int_ref>> from a poly_int<1, wide_int>
    (gcc emit-rtl compare_type): the operands may be template-ids still }
  t := CxrResolveOperand(t);
  args := CxrResolveOperands(args);
  n := CtListLen(args);
  u := CtUnqual(t);
  if (CtTKind[u] = ctkBuiltin) and (CtTB[u] = ctbVoid) then Exit;
  if CtTKind[u] = ctkFunc then Exit;
  if CtIsRef(t) then begin
    if n <> 1 then Exit;
    CxoIcs(CtNonRef(CtListAt(args, 0)), CxrDeclvalCat(CtListAt(args, 0)), -1, t, True, s);
    Result := (s.Kind <> cxcNone) and not s.Ambiguous;
    Exit;
  end;
  if CtTKind[u] = ctkArray then begin
    if (CtTN[u] < 0) or (n <> 0) then Exit;
    CxrAnyAccess := any;
    Result := CxrConstructible(CtTSub[u], args, mode);
    Exit;
  end;
  d := CxrClass(u);
  if d < 0 then begin
    { a scalar: value-initialized, or initialized from one expression }
    if n = 0 then begin Result := True; Exit; end;
    if n > 1 then Exit;
    CxoIcs(CtNonRef(CtListAt(args, 0)), CxrDeclvalCat(CtListAt(args, 0)), -1, u, True, s);
    Result := (s.Kind <> cxcNone) and not s.Ambiguous;
    Exit;
  end;
  { an abstract class is never a complete object, but is a base subobject:
    a class derived from one is copy- and move-constructible (LLVM's
    formatv adapters on format_adapter, which std::make_tuple then refused:
    "no viable function for a call to tuple") }
  if (CxrPureSet(d) <> '') and not CxrForBase then Exit;
  { the candidates: the declared constructors and the implicit ones }
  SetLength(cands, 0); nc := 0;
  m := CxrFirst(d);
  while m >= 0 do begin
    { a constructor template takes part too: pair<mode, poly_int<1,
      wide_int_ref>> from a poly_int<1, wide_int> (gcc emit-rtl's
      compare_type) needs is_constructible through it }
    if (CxrIsFunc(m) and ((CtDFlags[m] and cdfCtor) <> 0)) or CxrIsCtorTemplate(m) then begin
      SetLength(cands, nc + 1); cands[nc] := m; nc := nc + 1;
    end;
    m := CtDNextInScope[m];
  end;
  for i := 1 to 3 do begin
    m := CxrImplicit(d, i);
    if m >= 0 then begin SetLength(cands, nc + 1); cands[nc] := m; nc := nc + 1; end;
  end;
  { and the ones `using Base::Base;` inherits (llvm's DomTreeUpdater over
    GenericDomTreeUpdater: optional<DomTreeUpdater>::emplace (DT, Lazy)
    is constrained on is_constructible and was not viable) }
  m := CxsInheritedCtors(d);
  for i := 0 to CtListLen(m) - 1 do begin
    SetLength(cands, nc + 1); cands[nc] := CtListAt(m, i); nc := nc + 1;
  end;
  if nc = 0 then Exit;
  nodes := CtList(n);
  for i := 0 to n - 1 do CtListSet(nodes, i, CxrDeclval(CtListAt(args, i)));
  r := CxoResolve(CtListFrom(cands, nc), nodes, -1, -1, CtGlobal);
  CxrAnyAccess := any;
  Result := CxrUsable(d, r) and CxrChosenOk(d, r, mode);
  { direct-initialization from one class object also takes its explicit
    conversion functions to the class ([over.match.copy]/1.2): a key
    class with `explicit operator std::string () const` makes a
    std::string (nlohmann's to_json for a CompatibleString, the
    unit-custom-key-type-explicit test's BasicJsonType (key)) }
  if not Result and (n = 1) and (mode = 0) and (CxrClass(CtUnqual(CtNonRef(CtListAt(args, 0)))) >= 0) then
    Result := CxsConvFnTo(CxrClass(CtUnqual(CtNonRef(CtListAt(args, 0)))), d, 0) >= 0;
end;

function CxrAssignable(t, u, mode: Integer): Boolean;
var lt, d, m, r, obj: Integer; cands: array of Integer; nc, i: Integer; s: TCxoIcs; any: Boolean;
begin
  Result := False;
  any := CxrAnyAccess;
  CxrAnyAccess := False;
  t := CxrResolveOperand(t);
  u := CxrResolveOperand(u);
  { an operand with no type (one that did not resolve): not assignable;
    CtTKind[t] read past the array (llvm LTOCodeGenerator, a subobject of
    cl::opt_storage<std::optional<...>> asked about) }
  if (t < 0) or (u < 0) then Exit;
  lt := CtNonRef(t);
  d := CxrClass(lt);
  if d < 0 then begin
    { built-in assignment: a modifiable lvalue, and an implicit conversion }
    if CtTKind[t] <> ctkLRef then Exit;
    if (CtTCv[lt] and CtCvConst) <> 0 then Exit;
    if (CtTKind[CtUnqual(lt)] = ctkArray) or (CtTKind[CtUnqual(lt)] = ctkFunc) then Exit;
    CxoIcs(CtNonRef(u), CxrDeclvalCat(u), -1, CtUnqual(lt), True, s);
    Result := (s.Kind <> cxcNone) and not s.Ambiguous;
    Exit;
  end;
  SetLength(cands, 0); nc := 0;
  m := CxrFirst(d);
  while m >= 0 do begin
    { member templates too: basic_string's `template <class T>
      _If_sv<T, basic_string &> operator= (const T &)` made
      is_assignable<std::string &, std::string_view &> false, and
      std::optional<std::string> = string_view had no operator=
      (cmake's cmArgumentParser.h:338) }
    if (CxrIsFunc(m) or (CtDKind[m] = cdkTemplate)) and (CtDName[m] = 'operator=') then begin
      SetLength(cands, nc + 1); cands[nc] := m; nc := nc + 1;
    end;
    m := CtDNextInScope[m];
  end;
  for i := 4 to 5 do begin
    m := CxrImplicit(d, i);
    if m >= 0 then begin SetLength(cands, nc + 1); cands[nc] := m; nc := nc + 1; end;
  end;
  if nc = 0 then Exit;
  obj := CxrDeclval(t);
  r := CxoResolve(CtListFrom(cands, nc), CtListFrom([CxrDeclval(u)], 1), obj, -1, CtGlobal);
  CxrAnyAccess := any;
  Result := CxrUsable(d, r) and CxrChosenOk(d, r, mode);
end;

{ the operand list without its first type }
function CxrRest(types: Integer): Integer;
var i: Integer;
begin
  Result := CtList(CtListLen(types) - 1);
  for i := 1 to CtListLen(types) - 1 do CtListSet(Result, i - 1, CtListAt(types, i));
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
  { an array's cv sits on its element type }
  else if e = '__is_const' then b := (not CtIsRef(t)) and ((CtTCv[CxrElemCv(t)] and CtCvConst) <> 0)
  else if e = '__is_volatile' then b := (not CtIsRef(t)) and ((CtTCv[CxrElemCv(t)] and CtCvVolatile) <> 0)
  else if e = '__is_empty' then b := (d >= 0) and CxrIsEmpty(d)
  else if e = '__is_polymorphic' then b := (d >= 0) and CxrPolymorphic(d)
  else if e = '__is_abstract' then b := (d >= 0) and (CxrPureSet(d) <> '')
  else if e = '__is_final' then b := (d >= 0) and ((CtDFlags[d] and cdfFinal) <> 0)
  else if e = '__has_virtual_destructor' then b := (d >= 0) and CxrHasVirtualDtor(d)
  else if e = '__is_aggregate' then b := CxrAggregate(t)
  else if e = '__is_standard_layout' then b := CxrStdLayout(t)
  else if e = '__is_trivial' then b := CxrTrivial(t)
  else if e = '__is_trivially_copyable' then b := CxrTrivCopyable(t)
  else if e = '__has_trivial_destructor' then b := CxrTrivDtor(t)
  { gcc's older spellings (libstdc++'s stl_tempbuf.h:
    __uninitialized_construct_buf_dispatch<__has_trivial_constructor(_Tp)>,
    reached by std::stable_sort): unfolded, the argument was mangled `?` }
  else if e = '__has_trivial_constructor' then b := CxrConstructible(t, CtList(0), 1)
  else if e = '__has_nothrow_constructor' then b := CxrConstructible(t, CtList(0), 2)
  else if (e = '__has_trivial_copy') or (e = '__has_nothrow_copy') then begin
    t2 := CtList(1); CtListSet(t2, 0, CtTyLRef(CtTyCv(u, CtCvConst)));
    if e = '__has_trivial_copy' then b := CxrConstructible(t, t2, 1) else b := CxrConstructible(t, t2, 2);
  end
  else if e = '__has_trivial_assign' then b := CxrAssignable(CtTyLRef(u), CtTyLRef(CtTyCv(u, CtCvConst)), 1)
  else if e = '__has_nothrow_assign' then b := CxrAssignable(CtTyLRef(u), CtTyLRef(CtTyCv(u, CtCvConst)), 2)
  else if e = '__is_pod' then b := CxrTrivial(t) and CxrStdLayout(t)
  { by structure: two handles can name one specialization (an alias
    template's expansion beside the written template-id); and a
    template-id whose value argument is still an expression is its
    instance: `typedef Arr<int, K> AA` in a class, K its static constexpr
    member, against Arr<int, 3> was false in libstdc++'s is_same, whose
    base evaluates the trait (llvm MicrosoftDemangle's
    std::optional<std::array<uint64_t, NumArgs>>: every converting
    constructor stayed viable, "ambiguous for a call to optional") }
  else if (e = '__is_same') or (e = '__is_same_as') then
    b := (t2 >= 0) and ((t = t2) or (CxtTypeKeyS(t) = CxtTypeKeyS(t2)) or CxtSameTypeLoose(t, t2, 0) or
         { an alias template's specialization not expanded yet
           (remove_cv_t<remove_reference_t<A &>>): what it names }
         (Assigned(CxtResolveHook) and CxtSameTypeLoose(CxtResolveHook(t), CxtResolveHook(t2), 0)))
  else if e = '__is_base_of' then
    b := (t2 >= 0) and (d >= 0) and (CxrClass(t2) >= 0) and CxrIsBaseOf(d, CxrClass(t2))
  else if e = '__is_convertible' then b := (t2 >= 0) and CxrConvertible(t, t2)
  { does T, a reference, bind to a temporary made from a U: from a prvalue
    U, or from a U that is not reference-compatible (a conversion makes
    the object). libstdc++ 15's __is_invocable_impl::_S_test has a
    default bool _Dangle = __reference_converts_from_temporary(_Tp, _Res_t):
    unevaluated, every _S_test (int) failed, std::is_invocable_r was false
    and no std::function was constructible from a callable }
  else if (e = '__reference_binds_to_temporary') or (e = '__reference_constructs_from_temporary') or
          (e = '__reference_converts_from_temporary') then begin
    b := False;
    if (t2 >= 0) and CtIsRef(t) then begin
      if not CtIsRef(t2) then b := CxrConvertible(t2, t)
      else if (CxtTypeKeyS(CtUnqual(CtNonRef(t))) <> CxtTypeKeyS(CtUnqual(CtNonRef(t2)))) and
              not ((CxrClass(CtNonRef(t)) >= 0) and (CxrClass(CtNonRef(t2)) >= 0) and
                   CxrIsBaseOf(CxrClass(CtNonRef(t)), CxrClass(CtNonRef(t2)))) then
        b := CxrConvertible(t2, t);
    end;
  end
  else if e = '__is_constructible' then b := CxrConstructible(t, CxrRest(types), 0)
  else if e = '__is_trivially_constructible' then b := CxrConstructible(t, CxrRest(types), 1)
  else if e = '__is_nothrow_constructible' then b := CxrConstructible(t, CxrRest(types), 2)
  else if e = '__is_assignable' then b := (t2 >= 0) and CxrAssignable(t, t2, 0)
  else if e = '__is_trivially_assignable' then b := (t2 >= 0) and CxrAssignable(t, t2, 1)
  else if e = '__is_nothrow_assignable' then b := (t2 >= 0) and CxrAssignable(t, t2, 2)
  else begin
    CxrWhy := 'the trait ' + name + ' is not evaluated yet';
    Result := False; Exit;
  end;
  v := Ord(b);
end;

