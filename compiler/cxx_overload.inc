{ ============================================================================
  cxx_overload.inc -- C++17 overload resolution ([over.match], [over.best.ics],
  [over.ics.rank]) on the model of cxx_ast.inc. Workstream B.

  Entry point:
    CxoResolve(cands, args, objNode, explicitTArgs, scope): Integer
      cands: a CtL list of candidate decls (functions; a cdkTemplate one is
             deduced (CxtDeduce) and competes as its specialization's
             declaration (CxtSpecialize); include cxx_template.inc first)
      args:  a CtL list of argument NODES, typed by sema (CtNType, CtNCat)
      objNode: the implied object argument of a member call, or -1. When it
             is -1 and a candidate is a non-static member function (operator
             syntax, a @ b), the FIRST argument is its implied object.
    Returns the chosen decl, or -1 with CxoWhy saying why (no viable
    function / ambiguous). For the winner, CxoConvKind[i] / CxoConvDecl[i]
    say how argument i converts: cxcIdentity, cxcStandard, cxcUser (the
    constructor or conversion function in CxoConvDecl), cxcEllipsis.

  Expressions never have reference type here: a node's CtNType is the
  referred type and CtNCat says lvalue / xvalue / prvalue.

  Not yet: list-initialization sequences (a braced argument), templates
  access control, the -> / () surrogate call
  functions, and C++20 rewritten candidates (not C++17).
  ============================================================================ }

const
  cxcNone = 0; cxcIdentity = 1; cxcStandard = 2; cxcUser = 3; cxcEllipsis = 4;
  { standard-conversion ranks }
  cxrExact = 1; cxrPromotion = 2; cxrConversion = 3;

type
  TCxoIcs = record
    Kind: Integer;        { cxcNone (not viable) .. cxcEllipsis; cxcIdentity counts as standard }
    Rank: Integer;        { a standard sequence's rank (for user: its second standard sequence's) }
    PtrToBool: Boolean;   { a pointer or member pointer converted to bool }
    Ambiguous: Boolean;   { a user-defined conversion with more than one best way }
    UserDecl: Integer;    { the constructor or conversion function }
    BaseFrom, BaseTo: Integer;  { a derived-to-base conversion (class decls), else -1 }
    BaseIsPtr: Boolean;   { ... of pointers (C* -> B*), not of class values/references }
    RefBind: Boolean;     { the parameter is a reference }
    RefRvalue: Boolean;   { an rvalue reference bound to an rvalue }
    RefLvalueFn: Boolean; { an lvalue reference bound to a function lvalue }
    RefCv: Integer;       { the cv of the referred-to parameter type }
    QualTo: Integer;      { a pointer's final type after a qualification conversion (for the
                            subset rule), -1 if none }
    QualFrom: Integer;
    BaseCv: Integer;      { a pointer conversion's target pointee cv (D* -> const B*) }
    IntoInitList: Boolean; { a braced list converted to std::initializer_list<E> }
  end;

type
  { [over.over]: picks the function an overload set (a cnkName with
    CtNList and no type) stands for, given a target function type; -1 for
    none. Installed by sema (CxsAddrOfOverload), which owns the rules. }
  TCxoAddrOf = function(n, target: Integer): Integer;

var
  CxoAddrOfHook: TCxoAddrOf = nil;
  CxoWhy: AnsiString = '';
  CxoConvKind, CxoConvDecl: array of Integer;

procedure CxoIcsClear(var s: TCxoIcs);
begin
  s.Kind := cxcNone; s.Rank := 0; s.PtrToBool := False; s.Ambiguous := False;
  s.UserDecl := -1; s.BaseFrom := -1; s.BaseTo := -1; s.BaseIsPtr := False; s.BaseCv := 0;
  s.RefBind := False; s.RefRvalue := False; s.RefLvalueFn := False; s.RefCv := 0;
  s.QualTo := -1; s.QualFrom := -1; s.IntoInitList := False;
end;

{ ---- type helpers ---- }

function CxoIsClass(t: Integer): Boolean;
begin
  Result := (t >= 0) and (CtTKind[CtUnqual(t)] = ctkClass);
end;

function CxoClassOf(t: Integer): Integer;
begin
  if CxoIsClass(t) then Result := CtTDecl[CtUnqual(t)] else Result := -1;
end;

function CxoIsEnum(t: Integer): Boolean;
begin
  Result := (t >= 0) and (CtTKind[CtUnqual(t)] = ctkEnum);
end;

function CxoIsScopedEnum(t: Integer): Boolean;
begin
  Result := CxoIsEnum(t) and ((CtDFlags[CtTDecl[CtUnqual(t)]] and cdfScopedEnum) <> 0);
end;

function CxoIsPtr(t: Integer): Boolean;
begin
  Result := (t >= 0) and (CtTKind[CtUnqual(t)] = ctkPtr);
end;

function CxoIsMemPtr(t: Integer): Boolean;
begin
  Result := (t >= 0) and (CtTKind[CtUnqual(t)] = ctkMemPtr);
end;

function CxoIsBuiltin(t, b: Integer): Boolean;
var u: Integer;
begin
  u := CtUnqual(t);
  Result := (CtTKind[u] = ctkBuiltin) and (CtTB[u] = b);
end;

function CxoIsNullptrT(t: Integer): Boolean;
begin
  Result := CxoIsBuiltin(t, ctbNullptr);
end;

{ the underlying type of an enum: its fixed type, else int }
function CxoEnumBase(t: Integer): Integer;
var d: Integer;
begin
  d := CtTDecl[CtUnqual(t)];
  { a fixed underlying type (`enum : unsigned`) is kept in CtDTarget: an
    enumerator then promotes to unsigned ([conv.prom]/4), better than the
    bool conversion. Read as int, GEPNoWrapFlags (NUSWFlag) was ambiguous
    between GEPNoWrapFlags (unsigned) and (bool) (llvm IR) }
  if (d >= 0) and (CtDTarget[d] >= 0) and (CtTKind[CtUnqual(CtDTarget[d])] = ctkBuiltin) then
    Result := CtUnqual(CtDTarget[d])
  else if (CtDType[d] >= 0) and (CtTKind[CtDType[d]] = ctkBuiltin) then Result := CtDType[d]
  else Result := CtTBuiltin[ctbInt];
end;

{ is decl b a base class of decl c (proper, any depth)? }
function CxoIsBaseOf(b, c: Integer): Boolean;
var l, i, bt: Integer;
begin
  Result := False;
  if c < 0 then Exit;
  l := CtDBases[c];
  { a base still a template-id (an instance's `BaseType` that was not a
    class yet when the instance was made: llvm IRAttribute<Alignment,
    StateWrapper<...>, AAAlign>) resolved here, as member lookup does
    (CxtBaseClassOf): AAAlignFloating's `indicatePessimisticFixpoint ()`
    found the member of IntegerStateBase, and *this did not convert to it }
  for i := 0 to CtListLen(l) - 1 do begin
    bt := CxtBaseClassOf(CtListAt(l, i));
    if (bt = b) or CxoIsBaseOf(b, bt) then begin Result := True; Exit; end;
  end;
end;

{ the target of an integral promotion of t, or -1 }
function CxoPromoted(t: Integer): Integer;
var u: Integer;
begin
  Result := -1;
  u := CtUnqual(t);
  if CtTKind[u] = ctkEnum then begin
    if CxoIsScopedEnum(u) then Exit;
    Result := CxoPromoted(CxoEnumBase(u));
    if Result < 0 then Result := CtUnqual(CxoEnumBase(u));
    Exit;
  end;
  if CtTKind[u] <> ctkBuiltin then Exit;
  case CtTB[u] of
    ctbBool, ctbChar, ctbSChar, ctbUChar, ctbShort, ctbUShort, ctbChar8, ctbChar16, ctbWChar:
      Result := CtTBuiltin[ctbInt];
    ctbChar32: Result := CtTBuiltin[ctbUInt];
    ctbFloat: Result := CtTBuiltin[ctbDouble];
  end;
end;

function CxoIsArith(t: Integer): Boolean;
begin
  Result := CtIsArithmetic(CtUnqual(t));
end;

{ a null pointer constant: an integer literal 0, or an expression of type nullptr_t }
function CxoIsNullConst(n: Integer): Boolean;
begin
  Result := False;
  if n < 0 then Exit;
  if CxoIsNullptrT(CtNType[n]) then begin Result := True; Exit; end;
  Result := (CtNKind[n] = cnkIntLit) and (CtNIVal[n] = 0);
end;

{ can pointee pf (of a pointer) convert to pointee pt by a qualification
  conversion? Every level adds cv only, and where cv is added below the
  top, every level above is const ([conv.qual], the simple rule). }
function CxoQualConv(pf, pt: Integer; top: Boolean; var allConst: Boolean): Boolean;
var cf, ct, af, at: Integer;
begin
  { arrays of one bound: a cv-qualified array is an array of cv-qualified
    elements ([basic.type.qualifier]/3), and the array is no level of its
    own. llvm's ArrayRef<OperandType[MaxOperands]> (&OpTypes[0], n) had
    no viable constructor: `const T *` held its const on the array }
  af := CtUnqual(pf); at := CtUnqual(pt);
  if (CtTKind[af] = ctkArray) and (CtTKind[at] = ctkArray) and (CtTN[af] = CtTN[at]) and
     (CtTSub[af] >= 0) and (CtTSub[at] >= 0) then
  begin
    Result := CxoQualConv(CtTyCv(CtTSub[af], CtTCv[CtTSub[af]] or CtTCv[pf]),
                          CtTyCv(CtTSub[at], CtTCv[CtTSub[at]] or CtTCv[pt]), top, allConst);
    Exit;
  end;
  cf := CtTCv[pf]; ct := CtTCv[pt];
  Result := False;
  if (cf and not ct) <> 0 then Exit;                       { dropping a qualifier }
  if (not top) and (cf <> ct) and not allConst then Exit;  { adding below a non-const level }
  allConst := allConst and ((ct and CtCvConst) <> 0);
  if (CtTKind[CtUnqual(pf)] = ctkPtr) and (CtTKind[CtUnqual(pt)] = ctkPtr) then
    Result := CxoQualConv(CtTSub[CtUnqual(pf)], CtTSub[CtUnqual(pt)], False, allConst)
  else
    Result := CtUnqual(pf) = CtUnqual(pt);
end;

{ ---- standard conversion sequences ([conv], [over.ics.scs]) ---- }

{ from (type f, expression n for the null-pointer-constant check) to type t;
  f has had no lvalue transformation yet }
procedure CxoStandard(f, n, t: Integer; var s: TCxoIcs);
var uf, ut, pf, pt: Integer; allConst: Boolean;
begin
  CxoIcsClear(s);
  uf := CtUnqual(f); ut := CtUnqual(t);
  { lvalue transformations: array-to-pointer, function-to-pointer (exact) }
  if CtTKind[uf] = ctkArray then uf := CtTyPtr(CtTSub[uf])
  else if CtTKind[uf] = ctkFunc then uf := CtTyPtr(uf);
  if uf = ut then begin
    s.Kind := cxcStandard; s.Rank := cxrExact; Exit;
  end;
  { a pointer to function whose type names a class template specialization
    as written (hash_set<tree> *) against one built after that class was
    instantiated (the instance class): one type. gcc's cp_walk_subtrees
    passed as walk_tree_1's walk_tree_lh had no viable call in 18 files
    of the C++ front end }
  if (CtTKind[uf] = ctkPtr) and (CtTKind[ut] = ctkPtr) and (CtTSub[uf] >= 0) and (CtTSub[ut] >= 0) and
     (CtTKind[CtUnqual(CtTSub[uf])] = ctkFunc) and (CtTKind[CtUnqual(CtTSub[ut])] = ctkFunc) and
     CxtSameTypeLoose(CtTSub[uf], CtTSub[ut], 0) then begin
    s.Kind := cxcStandard; s.Rank := cxrExact; Exit;
  end;
  { so for a pointer to member whose member type names one: cmake's
    cmArgumentParser<Result>::BindParsedKeywords (std::vector<cm::string_view>
    Result::*) against &Arguments::ParsedKeywords had no viable call }
  if (CtTKind[uf] = ctkMemPtr) and (CtTKind[ut] = ctkMemPtr) and CxtSameTypeLoose(uf, ut, 0) then begin
    s.Kind := cxcStandard; s.Rank := cxrExact; Exit;
  end;
  { a function pointer conversion ([conv.fctptr], exact rank): a noexcept
    function, or a pointer to one, to a pointer to the same function type
    without noexcept. fmt's do_report_error (format_system_error, ...),
    format_system_error being noexcept, had no viable function }
  if (CtTKind[uf] = ctkPtr) and (CtTKind[ut] = ctkPtr) and (CtTSub[uf] >= 0) and (CtTSub[ut] >= 0) then begin
    pf := CtUnqual(CtTSub[uf]); pt := CtUnqual(CtTSub[ut]);
    if (CtTKind[pf] = ctkFunc) and (CtTKind[pt] = ctkFunc) and ((CtTFlags[pf] and ctfNoexcept) <> 0) and
       ((CtTFlags[pt] and ctfNoexcept) = 0) and
       CxtSameTypeLoose(CtTyFunc(CtTSub[pf], CtTList[pf], CtTFlags[pf] and not (ctfNoexcept or ctfNoexceptExpr), CtTCv[pf], CtTRefQ[pf]), pt, 0) then begin
      s.Kind := cxcStandard; s.Rank := cxrExact; Exit;
    end;
  end;
  { pointers }
  if CtTKind[ut] = ctkPtr then begin
    { any std::nullptr_t value converts ([conv.ptr]/1; with no expression
      too: __is_constructible(T *, nullptr_t &&), std::pair<A *, B *>
      from make_pair (nullptr, nullptr)); an integer only as a literal 0 }
    if CxoIsNullptrT(uf) or ((n >= 0) and CxoIsNullConst(n) and CtIsIntegral(uf)) then begin
      s.Kind := cxcStandard; s.Rank := cxrConversion; Exit;
    end;
    if CtTKind[uf] <> ctkPtr then Exit;
    pf := CtTSub[uf]; pt := CtTSub[ut];
    allConst := True;
    if CxoQualConv(pf, pt, True, allConst) then begin
      { a qualification adjustment: exact rank }
      s.Kind := cxcStandard; s.Rank := cxrExact; s.QualFrom := uf; s.QualTo := ut; Exit;
    end;
    if (CtTCv[pf] and not CtTCv[pt]) <> 0 then Exit;
    if CxoIsBuiltin(pt, ctbVoid) and (CtTKind[CtUnqual(pf)] <> ctkFunc) then begin
      s.Kind := cxcStandard; s.Rank := cxrConversion;
      { X* -> void*: ranks below any base conversion from the same X }
      if CxoIsClass(pf) then s.BaseFrom := CxoClassOf(pf) else s.BaseFrom := -2;
      s.BaseTo := -2;
      s.BaseIsPtr := True; s.BaseCv := CtTCv[pt]; Exit;
    end;
    if CxoIsClass(pf) and CxoIsClass(pt) and CxoIsBaseOf(CxoClassOf(pt), CxoClassOf(pf)) then begin
      s.Kind := cxcStandard; s.Rank := cxrConversion;
      s.BaseFrom := CxoClassOf(pf); s.BaseTo := CxoClassOf(pt); s.BaseIsPtr := True; s.BaseCv := CtTCv[pt]; Exit;
    end;
    Exit;
  end;
  if CtTKind[ut] = ctkMemPtr then begin
    { any std::nullptr_t value converts ([conv.ptr]/1; with no expression
      too: __is_constructible(T *, nullptr_t &&), std::pair<A *, B *>
      from make_pair (nullptr, nullptr)); an integer only as a literal 0 }
    if CxoIsNullptrT(uf) or ((n >= 0) and CxoIsNullConst(n) and CtIsIntegral(uf)) then begin
      s.Kind := cxcStandard; s.Rank := cxrConversion; Exit;
    end;
    { a pointer to a member of a base, to one of the derived class
      ([conv.mem]/2): cmake's cmCMakePkgConfigCommand binds
      &ExtractArguments::SetEnvMode, declared in its base CommonArguments,
      to a Continue (ExtractArguments::*)(cm::string_view) parameter }
    if (CtTKind[uf] = ctkMemPtr) and (CtTSub[uf] >= 0) and (CtTSub[ut] >= 0) and
       CxtSameTypeLoose(CtTSub[uf], CtTSub[ut], 0) and
       CxoIsClass(CtTSub2[uf]) and CxoIsClass(CtTSub2[ut]) and
       CxoIsBaseOf(CxoClassOf(CtTSub2[uf]), CxoClassOf(CtTSub2[ut])) then begin
      s.Kind := cxcStandard; s.Rank := cxrConversion; Exit;
    end;
    Exit;
  end;
  { bool: from arithmetic, unscoped enum, pointer, member pointer }
  if CxoIsBuiltin(ut, ctbBool) then begin
    if CxoIsArith(uf) or (CxoIsEnum(uf) and not CxoIsScopedEnum(uf)) then begin
      s.Kind := cxcStandard; s.Rank := cxrConversion; Exit;
    end;
    if (CtTKind[uf] = ctkPtr) or (CtTKind[uf] = ctkMemPtr) then begin
      s.Kind := cxcStandard; s.Rank := cxrConversion; s.PtrToBool := True; Exit;
    end;
    Exit;
  end;
  { arithmetic }
  if CxoIsArith(ut) then begin
    if CxoIsEnum(uf) and CxoIsScopedEnum(uf) then Exit;
    if not (CxoIsArith(uf) or CxoIsEnum(uf)) then Exit;
    if CxoPromoted(uf) = ut then begin s.Kind := cxcStandard; s.Rank := cxrPromotion; Exit; end;
    s.Kind := cxcStandard; s.Rank := cxrConversion; Exit;
  end;
  { nullptr_t from a null pointer constant of type nullptr_t is identity
    (above); from an integer literal 0 (or GNU __null, NULL) it is a null
    pointer conversion ([conv.ptr]/1): gcc's name_hint compares its
    std::unique_ptr with `m_deferred != NULL` }
  if CxoIsNullptrT(ut) and (n >= 0) and CxoIsNullConst(n) and CtIsIntegral(uf) then begin
    s.Kind := cxcStandard; s.Rank := cxrConversion; Exit;
  end;
end;

{ ---- user-defined conversions ([over.ics.user], [over.match.copy]) ---- }

procedure CxoIcs(f, cat, n, t: Integer; allowUser: Boolean; var s: TCxoIcs); forward;
function CxoBetterIcs(const a, b: TCxoIcs): Integer; forward;
var CxoNamingCls: Integer = -1;   { the class a qualified call's name was found in, or -1 }

procedure CxoObjIcs(objType, objCat, d: Integer; var s: TCxoIcs); forward;

{ the parameter types of a function decl's type }
function CxoParams(d: Integer): Integer;
begin
  Result := CtTList[CtDType[d]];
end;

{ the first member of class c's scope, or -1 }
function CxoMembers(c: Integer): Integer;
begin
  if (c < 0) or (CtDInner[c] < 0) then Result := -1 else Result := CtSFirst[CtDInner[c]];
end;

{ an explicit specialization of a function template declares no default
  arguments ([temp.expl.spec]/21): it has the primary template's. Taken
  from the pattern into its parameters (once: only missing ones), so
  `get<P> (tgt, p)` reaches `template <> bool get<bool> (..., Interp *)`
  with `Interp * = nullptr` from the primary (cmake's getTypedProperty;
  it was "no viable function") }
procedure CxoSpecDefaults(d: Integer);
var p: Integer;
begin
  if (d < 0) or (CtDKind[d] <> cdkFunc) or ((CtDFlags[d] and cdfInstantiated) <> 0) or
     (CtDPattern[d] < 0) or (CtDKind[CtDPattern[d]] <> cdkTemplate) or (CtDInner[d] < 0) then Exit;
  p := CtDPattern[CtDPattern[d]];
  if (p >= 0) and (CtDKind[p] = cdkFunc) and (CtDInner[p] >= 0) and (CtDInner[p] <> CtDInner[d]) then
    CpCarryDefaults(CtDInner[p], CtDInner[d]);
end;

{ the number of parameters of d without a default argument }
function CxoRequired(d: Integer): Integer;
var m, n: Integer;
begin
  CxoSpecDefaults(d);
  n := CtListLen(CxoParams(d));
  Result := n;
  if CtDInner[d] < 0 then Exit;
  Result := 0;
  m := CtSFirst[CtDInner[d]];
  while m >= 0 do begin
    if (CtDKind[m] = cdkParam) and (CtDBody[m] < 0) then Result := Result + 1;
    if (CtDKind[m] = cdkParam) and (CtDBody[m] >= 0) then Break;
    m := CtDNextInScope[m];
  end;
  if Result > n then Result := n;
end;

{ from a source (type f, category cat) to class or non-class t through one
  constructor of t's class or one conversion function of f's class. Picking
  the function is itself overload resolution ([over.match.copy]): compare
  the first conversions (the argument to the constructor's parameter, or
  the source object to the conversion function's implied object), and only
  between conversion functions that tie, the second standard conversion
  (the function's result to t). }
{ is template m a constructor template that converts (not explicit) }
procedure CxsPrepClass(cls: Integer); forward;   { cxx_sema.inc }
function CxsResolveT(t: Integer): Integer; forward;   { cxx_sema.inc }
function CxsHasUserCtor(cls: Integer): Boolean; forward;   { cxx_sema.inc }
function CxsIsAggMember(f: Integer): Boolean; forward;   { cxx_sema.inc }
function CxsInheritedCtors(cls: Integer): Integer; forward;   { cxx_sema.inc }

function CxoIsConvCtorTemplate(m: Integer): Boolean;
var p, k: Integer;
begin
  p := CtDPattern[m];
  k := 0;
  while (p >= 0) and (CtDKind[p] = cdkTemplate) and (k < 4) do begin p := CtDPattern[p]; Inc(k); end;
  Result := (p >= 0) and (CtDKind[p] = cdkFunc) and ((CtDFlags[p] and cdfCtor) <> 0) and
            ((CtDFlags[p] and cdfExplicit) = 0);
end;

{ constructor template m's specialization for one argument of type f,
  category cat; -1 when deduction fails }
{ is m a conversion function template (not explicit) }
function CxoIsConvFnTemplate(m: Integer): Boolean;
var p, k: Integer;
begin
  p := CtDPattern[m];
  k := 0;
  while (p >= 0) and (CtDKind[p] = cdkTemplate) and (k < 4) do begin p := CtDPattern[p]; Inc(k); end;
  Result := (p >= 0) and (CtDKind[p] = cdkFunc) and ((CtDFlags[p] and cdfConv) <> 0) and
            ((CtDFlags[p] and cdfExplicit) = 0);
end;

{ conversion function template m's specialization converting to t; -1
  when deduction fails }
function CxoConvFnSpec(m, t: Integer): Integer;
var j: Integer; failed: Boolean; why: AnsiString;
begin
  Result := -1;
  failed := CxtSubstFailed; why := CxtWhy;
  j := CxtDeduceConv(m, t);
  if j >= 0 then Result := CxtSpecialize(m, j);
  if (Result >= 0) and (CtDKind[Result] = cdkFunc) then CtDType[Result] := CxsResolveT(CtDType[Result]);
  CxtSubstFailed := failed; CxtWhy := why;
end;

{ one specialization per (template, source type, category): the
  deduction does not depend on the target, and two targets of one call
  (std::map's operator[] (const key_type &) and (key_type &&)) must see the
  same constructor to be ranked by their reference binding
  ([over.ics.rank]/3.3; auto-profile.cc:677) }
var
  CxoCcsKey: array of AnsiString;
  CxoCcsVal: array of Integer;
  CxoCcsN: Integer = 0;

function CxoConvCtorSpec0(m, f, cat: Integer): Integer; forward;

function CxoConvCtorSpec(m, f, cat: Integer): Integer;
var key: AnsiString; i: Integer;
begin
  key := CtIntS(m) + ':' + CxtTypeKeyS(f) + ':' + CtIntS(cat);
  for i := CxoCcsN - 1 downto 0 do
    if CxoCcsKey[i] = key then begin Result := CxoCcsVal[i]; Exit; end;
  Result := CxoConvCtorSpec0(m, f, cat);
  if CxoCcsN >= Length(CxoCcsKey) then begin
    SetLength(CxoCcsKey, CxoCcsN * 2 + 64); SetLength(CxoCcsVal, CxoCcsN * 2 + 64);
  end;
  CxoCcsKey[CxoCcsN] := key; CxoCcsVal[CxoCcsN] := Result; Inc(CxoCcsN);
end;

function CxoConvCtorSpec0(m, f, cat: Integer): Integer;
var a, j: Integer; failed: Boolean; why: AnsiString;
begin
  Result := -1;
  failed := CxtSubstFailed; why := CxtWhy;
  a := CtNode(cnkName, -1);
  CtNType[a] := f; CtNCat[a] := cat;
  j := CxtDeduce(m, -1, CtListFrom([a], 1));
  if j >= 0 then Result := CxtSpecialize(m, j);
  { its parameter types name instances (unique_ptr<_Up, _Ep> &&, matched
    by reference binding against the source class) }
  if (Result >= 0) and (CtDKind[Result] = cdkFunc) then CtDType[Result] := CxsResolveT(CtDType[Result]);
  CxtSubstFailed := failed; CxtWhy := why;
end;

{ d is a function template's specialization (not a plain function, nor a
  member of a class template instance) }
function CxoIsTmplSpec(d: Integer): Boolean;
begin
  Result := (d >= 0) and (CtDPattern[d] >= 0) and (CtDKind[CtDPattern[d]] = cdkTemplate);
end;

procedure CxoUser(f, cat, n, t: Integer; var s: TCxoIcs);
var m, c, rt, nb, cmp, sp, il, q: Integer; first, second, bestFirst, bestSecond: TCxoIcs; bestDecl: Integer;

  procedure Offer(d: Integer; const fi, se: TCxoIcs);
  begin
    if bestDecl < 0 then begin
      bestDecl := d; bestFirst := fi; bestSecond := se; nb := 1; Exit;
    end;
    cmp := CxoBetterIcs(fi, bestFirst);
    if cmp = 0 then begin
      { both conversion functions: their second conversions decide }
      if ((CtDFlags[d] and cdfConv) <> 0) and ((CtDFlags[bestDecl] and cdfConv) <> 0) then
        cmp := CxoBetterIcs(se, bestSecond);
    end;
    { [over.match.best]/2.4: otherwise a non-template beats a template
      specialization (gcc real.h format_helper(const real_format *) over
      its `template<typename T> format_helper(const T &)`, dfp.cc:352) }
    if cmp = 0 then begin
      if CxoIsTmplSpec(bestDecl) and not CxoIsTmplSpec(d) then cmp := 1
      else if CxoIsTmplSpec(d) and not CxoIsTmplSpec(bestDecl) then cmp := -1
      { /2.5: both specializations: the more specialized template (poly_int's
        `poly_int(const poly_int<N, Ca> &)` over `poly_int(const Cs &...)`
        for a poly_uint16 to poly_uint64, subreg_regno_offset's SUBREG_BYTE) }
      else if CxoIsTmplSpec(d) and CxoIsTmplSpec(bestDecl) then begin
        if CxtMoreSpecialized(CtDPattern[d], CtDPattern[bestDecl], 1) then cmp := 1
        else if CxtMoreSpecialized(CtDPattern[bestDecl], CtDPattern[d], 1) then cmp := -1;
      end;
    end;
    if cmp > 0 then begin bestDecl := d; bestFirst := fi; bestSecond := se; nb := 1; end
    else if cmp = 0 then nb := nb + 1;
  end;

  procedure ConvOf(c, depth: Integer);
  var m, rt, sp, bl, q: Integer; first, second: TCxoIcs;
  begin
    if (c < 0) or (depth > 16) then Exit;
    if depth > 0 then CxsPrepClass(c);
    m := CxoMembers(c);
    while m >= 0 do begin
    if (CtDKind[m] = cdkFunc) and ((CtDFlags[m] and cdfConv) <> 0) and ((CtDFlags[m] and cdfExplicit) = 0)
       and (CtDType[m] >= 0) then begin
      CxoObjIcs(f, cat, m, first);
      if first.Kind <> cxcNone then begin
        rt := CtTSub[CtDType[m]];
        if CtIsRef(rt) then CxoIcs(CtNonRef(rt), ccLvalue, -1, t, False, second)
        else CxoIcs(rt, ccPrvalue, -1, t, False, second);
        if second.Kind <> cxcNone then Offer(m, first, second);
      end;
    end
    else if (CtDKind[m] = cdkTemplate) and CxoIsConvFnTemplate(m) then begin
      { a conversion function template, deduced from the target type }
      sp := CxoConvFnSpec(m, t);
      if (sp >= 0) and (CtDKind[sp] = cdkFunc) and (CtDType[sp] >= 0) then begin
        CxoObjIcs(f, cat, sp, first);
        if first.Kind <> cxcNone then begin
          rt := CtTSub[CtDType[sp]];
          if CtIsRef(rt) then CxoIcs(CtNonRef(rt), ccLvalue, -1, t, False, second)
          else CxoIcs(rt, ccPrvalue, -1, t, False, second);
          if second.Kind <> cxcNone then Offer(sp, first, second);
        end;
      end;
    end;
    m := CtDNextInScope[m];
    end;
    bl := CtDBases[c];
    { a base still a template-id resolved (CxtBaseClassOf): llvm
      AADepGraphNode's operator AbstractAttribute *, under
      IRAttribute<K, StateWrapper<...>, D>, was not offered for
      AANoFPClassFloating's `*this` to a const AbstractAttribute * }
    for q := 0 to CtListLen(bl) - 1 do
      ConvOf(CxtBaseClassOf(CtListAt(bl, q)), depth + 1);
  end;

begin
  CxoIcsClear(s);
  bestDecl := -1; nb := 0;
  CxoIcsClear(bestFirst); CxoIcsClear(bestSecond);
  { both classes' member types resolved: a trait (__is_convertible
    (default_delete<TW>, default_delete<W>), unique_ptr's converting
    constructor's constraint) can ask before anything else has }
  CxsPrepClass(CxoClassOf(t));
  CxsPrepClass(CxoClassOf(f));
  { converting constructors of t }
  c := CxoClassOf(t);
  m := CxoMembers(c);
  while m >= 0 do begin
    if (CtDKind[m] = cdkFunc) and ((CtDFlags[m] and cdfCtor) <> 0) and ((CtDFlags[m] and cdfExplicit) = 0)
       and (CtDType[m] >= 0) and (CtListLen(CxoParams(m)) >= 1) and (CxoRequired(m) <= 1) then begin
      CxoIcs(f, cat, n, CtListAt(CxoParams(m), 0), False, first);
      if first.Kind <> cxcNone then begin
        CxoIcsClear(second); second.Kind := cxcStandard; second.Rank := cxrExact;
        Offer(m, first, second);
      end;
    end
    else if (CtDKind[m] = cdkFunc) and ((CtDFlags[m] and cdfCtor) <> 0) and ((CtDFlags[m] and cdfExplicit) = 0)
       and (CtDType[m] >= 0) and (CtListLen(CxoParams(m)) = 0) and
       ((CtTFlags[CtDType[m]] and ctfVariadic) <> 0) then begin
      { `C (...)` converts anything, through an ellipsis: googletest's
        ElemFromList picks the Nth type with Apply (Ignore<0 * I>...,
        R (*) (), ...), Ignore's constructor being `Ignore (...)`, so
        FlatTuple::Get<1> had no type }
      CxoIcsClear(first); first.Kind := cxcEllipsis;
      CxoIcsClear(second); second.Kind := cxcStandard; second.Rank := cxrExact;
      Offer(m, first, second);
    end
    else if (CtDKind[m] = cdkTemplate) and CxoIsConvCtorTemplate(m) then begin
      { a converting constructor template (gcc's poly_int
        `template<typename ...Cs> poly_int (const Cs &...)`, 0 to
        poly_int64): deduced from the source, then as its specialization }
      sp := CxoConvCtorSpec(m, f, cat);
      if (sp >= 0) and (CtDKind[sp] = cdkFunc) and (CtDType[sp] >= 0) and
         (CtListLen(CxoParams(sp)) >= 1) and (CxoRequired(sp) <= 1) then begin
        CxoIcs(f, cat, n, CtListAt(CxoParams(sp), 0), False, first);
        if first.Kind <> cxcNone then begin
          CxoIcsClear(second); second.Kind := cxcStandard; second.Rank := cxrExact;
          Offer(sp, first, second);
        end;
      end;
    end;
    m := CtDNextInScope[m];
  end;
  { inherited constructors convert too (`using parent::parent;`: gcc
    list_iterator from a use_info *, an iterator_range<use_iterator>
    returned as the braced pair m_first_use, nullptr) }
  if c >= 0 then begin
    il := CxsInheritedCtors(c);
    for q := 0 to CtListLen(il) - 1 do begin
      m := CtListAt(il, q);
      if (CtDKind[m] = cdkFunc) and ((CtDFlags[m] and cdfExplicit) = 0) and (CtDType[m] >= 0) and
         (CtListLen(CxoParams(m)) >= 1) and (CxoRequired(m) <= 1) then begin
        CxoIcs(f, cat, n, CtListAt(CxoParams(m), 0), False, first);
        if first.Kind <> cxcNone then begin
          CxoIcsClear(second); second.Kind := cxcStandard; second.Rank := cxrExact;
          Offer(m, first, second);
        end;
      end
      else if (CtDKind[m] = cdkTemplate) and CxoIsConvCtorTemplate(m) and (CxoClassOf(f) < 0) then begin
        { an inherited constructor template (wrapper_iterator's
          template<typename... Ts> wrapper_iterator (Ts...)), from a
          non-class source only: a class source is a copy, which the
          copy constructor makes ([over.match.funcs]/8) }
        sp := CxoConvCtorSpec(m, f, cat);
        if (sp >= 0) and (CtDKind[sp] = cdkFunc) and (CtDType[sp] >= 0) and
           (CtListLen(CxoParams(sp)) >= 1) and (CxoRequired(sp) <= 1) then begin
          CxoIcs(f, cat, n, CtListAt(CxoParams(sp), 0), False, first);
          if first.Kind <> cxcNone then begin
            CxoIcsClear(second); second.Kind := cxcStandard; second.Rank := cxrExact;
            Offer(sp, first, second);
          end;
        end;
      end;
    end;
  end;
  { conversion functions of f's class and its bases ([class.conv.fct]:
    inherited like any member; gcc bitmap_view<T> converts to const_bitmap
    through base_bitmap_view's operator, loop-iv IOR_REG_SET_HRS) }
  ConvOf(CxoClassOf(f), 0);
  if bestDecl < 0 then Exit;
  { a deleted function still wins and makes the call ill-formed later }
  s := bestSecond;
  s.Kind := cxcUser; s.UserDecl := bestDecl;
  s.Ambiguous := nb > 1;
end;

{ ---- implicit conversion sequences ([over.best.ics]) ---- }

{ cv of a type; an array's is its element's ([basic.type.qualifier]) }
function CxoCv(t: Integer): Integer;
begin
  if CtTKind[t] = ctkArray then Result := CxoCv(CtTSub[t]) else Result := CtTCv[t];
end;

{ t without cv, an array's element too }
function CxoNoCv(t: Integer): Integer;
begin
  if CtTKind[t] = ctkArray then Result := CtTyArray(CxoNoCv(CtTSub[t]), CtTN[t]) else Result := CtUnqual(t);
end;

{ reference-related: same type or a base class, ignoring cv }
function CxoRefRelated(t1, t2: Integer): Boolean;
var u1, u2: Integer;
begin
  u1 := CxoNoCv(t1); u2 := CxoNoCv(t2);
  Result := (u1 = u2) or (CxoIsClass(u1) and CxoIsClass(u2) and CxoIsBaseOf(CxoClassOf(u1), CxoClassOf(u2)));
  { one function type spelled two ways, a parameter's class template
    specialization as its instance on one side and as a template-id on
    the other (as CxoStandard has it for pointers to functions): cmake's
    cmSubcommandTable `{ "JSON"_s, HandleJSONCommand }` inside
    cmStringCommand, declared before with the same type, found no
    std::forward<F &> for the function lvalue (stl_pair.h:902) }
  if not Result and (u1 >= 0) and (u2 >= 0) and (CtTKind[u1] = ctkFunc) and (CtTKind[u2] = ctkFunc) then
    Result := CxtSameTypeLoose(u1, u2, 0);
end;

{ reference-compatible: related and cv1 >= cv2 }
function CxoRefCompatible(t1, t2: Integer): Boolean;
begin
  Result := CxoRefRelated(t1, t2) and ((CxoCv(t2) and not CxoCv(t1)) = 0);
end;

function CxoExistingTarget(t: Integer): Integer;
var u, d, r: Integer;
begin
  Result := t;
  u := CtUnqual(CtNonRef(t));
  if (CtTKind[u] <> ctkSpecial) or (CtTList[u] < 0) then Exit;
  { an alias template's specialization: the type it names (gcc rtl-ssa
    insn_call_clobbers_tree, default_splay_tree<N> through
    splay_tree_without_parent to rooted_splay_tree) }
  if (CxtAliasOf(CtTDecl[u]) >= 0) and not CxtDependent(u) then
  begin
    r := CtUnqual(CxsResolveT(u));
    if (r < 0) or (CtTKind[r] <> ctkClass) then Exit;
    d := CtTDecl[r];
  end
  else
    d := CxtFindInstance(CtTDecl[u], CtTList[u]);
  { a class template's specialization not yet instantiated: a conversion
    to it needs it complete ([temp.inst]/2), so it is instantiated now.
    `template <class R> h (ArrayRef<Seg>, R &)` when nothing else had
    named ArrayRef<Seg> found no converting constructor from a vector
    (llvm JSON.cpp:360's PrintValue (R, ErrorPath, PrintValue)) }
  if (d < 0) and (CxtAliasOf(CtTDecl[u]) < 0) and not CxtDependent(u) then begin
    r := CtUnqual(CxsResolveT(u));
    if (r >= 0) and (CtTKind[r] = ctkClass) then d := CtTDecl[r];
  end;
  if d < 0 then Exit;
  r := CtTyCv(CtTyClass(d), CtTCv[CtNonRef(t)]);
  if CtTKind[t] = ctkLRef then r := CtTyLRef(r)
  else if CtTKind[t] = ctkRRef then r := CtTyRRef(r);
  Result := r;
end;

{ the cv-qualifiers of t, an array's being its elements' ([basic.type.qualifier]/3):
  an rvalue `const int[3]` binds to `const int (&)[3]`, and
  std::begin (std::declval<const R> ()) with R an array found its
  T (&)[N] (cmake's cm::is_input_range, cm::contains on a C array) }
function CxoRefTopCv(t: Integer): Integer;
var u: Integer;
begin
  Result := CtTCv[t];
  u := CtUnqual(t);
  while (u >= 0) and (CtTKind[u] = ctkArray) and (CtTSub[u] >= 0) do begin
    Result := Result or CtTCv[CtTSub[u]];
    u := CtUnqual(CtTSub[u]);
  end;
end;

procedure CxoIcs(f, cat, n, t: Integer; allowUser: Boolean; var s: TCxoIcs);
var target: Integer; isRval: Boolean;
begin
  CxoIcsClear(s);
  { a template-id as written (Arg = vec<const T *> * given explicitly) is
    its instance when one exists }
  t := CxtExistingInstances(t);
  f := CxtExistingInstances(f);
  { a closed template-id target (const T2 & of std::pair<int,
    wide_int_ref>, T2 as the typedef wrote it; poly_uint64 from an unsigned):
    its existing instance, so a converting constructor can be found (gcc
    emit-rtl compare_type, tree-vect-slp). Looked up only, never
    instantiated, and the target only: mapping the source as well made
    pair<pair<..>, ..> loop }
  t := CxoExistingTarget(t);
  if CtIsRef(t) then begin
    target := CtNonRef(t);
    isRval := CtTKind[t] = ctkRRef;
    { binds directly: an lvalue (to T&, const T&) or an rvalue (to const T&, T&&) that is reference-compatible }
    if CxoRefCompatible(target, f) and
       ( ((cat = ccLvalue) and ((not isRval) or (CtTKind[CtUnqual(f)] = ctkFunc)))
         or ((cat <> ccLvalue) and (isRval or ((CxoRefTopCv(target) and CtCvConst) <> 0) and ((CxoRefTopCv(target) and CtCvVolatile) = 0))) ) then begin
      s.Kind := cxcStandard; s.Rank := cxrExact;
      if (CxoNoCv(target) <> CxoNoCv(f)) and (CtTKind[CtUnqual(f)] <> ctkFunc) then begin
        s.Rank := cxrConversion; s.BaseFrom := CxoClassOf(f); s.BaseTo := CxoClassOf(target);
      end;
      s.RefBind := True; s.RefCv := CxoCv(target);
      s.RefRvalue := isRval and (cat <> ccLvalue);
      s.RefLvalueFn := (not isRval) and (CtTKind[CtUnqual(f)] = ctkFunc);
      Exit;
    end;
    { a class operand not reference-related: an lvalue through a
      conversion function returning a compatible lvalue reference binds
      directly ([dcl.init.ref]/5.1.2: gcc's value_range to vrange &) }
    if allowUser and CxoIsClass(f) and not CxoRefRelated(target, f) and not isRval then begin
      CxoUser(f, cat, n, t, s);
      if (s.Kind = cxcUser) and (s.UserDecl >= 0) and ((CtDFlags[s.UserDecl] and cdfConv) <> 0) and
         (CtTKind[CtTSub[CtDType[s.UserDecl]]] = ctkLRef) then begin
        s.RefBind := True; s.RefCv := CxoCv(target);
        Exit;
      end;
      CxoIcsClear(s);
    end;
    { otherwise a temporary: only const non-volatile lvalue references and
      rvalue references, and not from a reference-related lvalue to T&& }
    if not (isRval or (((CxoRefTopCv(target) and CtCvConst) <> 0) and ((CxoRefTopCv(target) and CtCvVolatile) = 0))) then Exit;
    if isRval and CxoRefRelated(target, f) and (cat = ccLvalue) then Exit;
    if CxoRefRelated(target, f) and ((CtTCv[f] and not CtTCv[target]) <> 0) then Exit;
    CxoIcs(f, cat, n, CtUnqual(target), allowUser, s);
    if s.Kind = cxcNone then Exit;
    { through a conversion function returning a reference, that result
      binds the reference directly, user conversions not considered
      ([dcl.init.ref]/5.4.1): an lvalue does not bind T&&, nor a const
      one T&. Viable, basic_string (basic_string &&) took cmake's cmValue
      (operator const std::string & () const) and emptied the string it
      refers to (cmCPackGenerator.cxx `std::string tempInstallDirectory =
      this->GetOption (...)`: "Problem creating temporary directory: /") }
    if (s.Kind = cxcUser) and (s.UserDecl >= 0) and ((CtDFlags[s.UserDecl] and cdfConv) <> 0) and
       (CtDType[s.UserDecl] >= 0) and CtIsRef(CtTSub[CtDType[s.UserDecl]]) and
       ((isRval and (CtTKind[CtTSub[CtDType[s.UserDecl]]] = ctkLRef)) or
        ((CxoCv(CtNonRef(CtTSub[CtDType[s.UserDecl]])) and not CxoCv(target)) <> 0)) then
    begin
      CxoIcsClear(s);
      Exit;
    end;
    s.RefBind := True; s.RefCv := CtTCv[target];
    s.RefRvalue := isRval;
    Exit;
  end;
  { a class target: copy from the same class, derived-to-base, else user-defined }
  if CxoIsClass(t) then begin
    if CxoIsClass(f) and (CxoClassOf(f) = CxoClassOf(t)) then begin
      s.Kind := cxcStandard; s.Rank := cxrExact; Exit;
    end;
    if CxoIsClass(f) and CxoIsBaseOf(CxoClassOf(t), CxoClassOf(f)) then begin
      s.Kind := cxcStandard; s.Rank := cxrConversion;
      s.BaseFrom := CxoClassOf(f); s.BaseTo := CxoClassOf(t); Exit;
    end;
    if allowUser then CxoUser(f, cat, n, t, s);
    Exit;
  end;
  { a non-class target from a class source: a conversion function }
  if CxoIsClass(f) then begin
    if allowUser then CxoUser(f, cat, n, t, s);
    Exit;
  end;
  CxoStandard(f, n, t, s);
end;

{ ---- ranking ([over.ics.rank]) ---- }

{ is cv a a proper subset of cv b? }
function CxoCvLess(a, b: Integer): Boolean;
begin
  Result := (a <> b) and ((a and not b) = 0);
end;

{ [over.ics.rank]/3.3's "the same conversion function or constructor":
  one decl, or two specializations of one template with one set of
  arguments (a converting constructor template is deduced once per target:
  pair's pair(pair<U1, U2> &&) for both const K & and K && of std::map's
  operator[], auto-profile.cc:677) }
function CxoSameUserDecl(a, b: Integer): Boolean;
begin
  Result := a = b;
  if Result or (a < 0) or (b < 0) then Exit;
  Result := ((CtDFlags[a] and cdfInstantiated) <> 0) and ((CtDFlags[b] and cdfInstantiated) <> 0) and
            (CtDPattern[a] >= 0) and (CtDPattern[a] = CtDPattern[b]) and
            (CtDTArgs[a] >= 0) and (CtDTArgs[b] >= 0) and
            (CxtArgsKeyS(CtDTArgs[a]) = CxtArgsKeyS(CtDTArgs[b]));
end;

{ +1: a is better than b, -1: worse, 0: indistinguishable }
function CxoBetterIcs(const a, b: TCxoIcs): Integer;
var ka, kb: Integer;
begin
  Result := 0;
  ka := a.Kind; kb := b.Kind;
  if ka = cxcIdentity then ka := cxcStandard;
  if kb = cxcIdentity then kb := cxcStandard;
  if ka <> kb then begin
    if ka < kb then Result := 1 else Result := -1;
    Exit;
  end;
  { a list to std::initializer_list<E> is better than any other list
    conversion of the same form ([over.ics.rank]/3.1): llvm Mustache.cpp's
    `AccessorValue ({})` takes SmallVector's initializer_list constructor,
    not its explicit SmallVector (size_t) }
  if a.IntoInitList <> b.IntoInitList then begin
    if a.IntoInitList then Result := 1 else Result := -1;
    Exit;
  end;
  if ka = cxcUser then begin
    { only comparable through the same conversion function or constructor }
    if not CxoSameUserDecl(a.UserDecl, b.UserDecl) or a.Ambiguous or b.Ambiguous then Exit;
  end;
  if ka = cxcEllipsis then Exit;
  { rank }
  if a.Rank <> b.Rank then begin
    if a.Rank < b.Rank then Result := 1 else Result := -1;
    Exit;
  end;
  { a conversion that does not convert a pointer to bool is better than one that does }
  if a.PtrToBool <> b.PtrToBool then begin
    if b.PtrToBool then Result := 1 else Result := -1;
    Exit;
  end;
  { derived-to-base: to the nearer base is better; X* -> void* is worst }
  if (a.BaseFrom <> -1) and (b.BaseFrom <> -1) and (a.BaseFrom = b.BaseFrom) and (a.BaseTo <> b.BaseTo) then begin
    if b.BaseTo = -2 then begin Result := 1; Exit; end;
    if a.BaseTo = -2 then begin Result := -1; Exit; end;
    if CxoIsBaseOf(b.BaseTo, a.BaseTo) then begin Result := 1; Exit; end;
    if CxoIsBaseOf(a.BaseTo, b.BaseTo) then begin Result := -1; Exit; end;
  end;
  { the same pointer conversion to differently qualified targets (D* to B*
    and to const B*): the less qualified is better ([over.ics.rank]/3.2.6) }
  if a.BaseIsPtr and b.BaseIsPtr and (a.BaseFrom = b.BaseFrom) and (a.BaseTo = b.BaseTo) and
     (a.BaseCv <> b.BaseCv) then begin
    if CxoCvLess(a.BaseCv, b.BaseCv) then begin Result := 1; Exit; end;
    if CxoCvLess(b.BaseCv, a.BaseCv) then begin Result := -1; Exit; end;
  end;
  { qualification: a's target is less cv-qualified (same underlying type) }
  if (a.QualTo >= 0) and (b.QualTo >= 0) and (a.QualFrom = b.QualFrom) and (a.QualTo <> b.QualTo) then begin
    if CxoCvLess(CtTCv[CtTSub[a.QualTo]], CtTCv[CtTSub[b.QualTo]]) then begin Result := 1; Exit; end;
    if CxoCvLess(CtTCv[CtTSub[b.QualTo]], CtTCv[CtTSub[a.QualTo]]) then begin Result := -1; Exit; end;
  end;
  { identity is better than a qualification adjustment }
  if (a.QualTo >= 0) <> (b.QualTo >= 0) then begin
    if a.QualTo < 0 then Result := 1 else Result := -1;
    Exit;
  end;
  { reference bindings }
  if a.RefBind and b.RefBind then begin
    if a.RefRvalue <> b.RefRvalue then begin
      if a.RefRvalue then Result := 1 else Result := -1;
      Exit;
    end;
    if a.RefLvalueFn <> b.RefLvalueFn then begin
      if a.RefLvalueFn then Result := 1 else Result := -1;
      Exit;
    end;
    if CxoCvLess(a.RefCv, b.RefCv) then begin Result := 1; Exit; end;
    if CxoCvLess(b.RefCv, a.RefCv) then begin Result := -1; Exit; end;
  end;
end;

{ ---- candidates ---- }

{ a non-static member function (it has an implied object parameter) }
function CxoIsMemberFn(d: Integer): Boolean;
var s: Integer;
begin
  s := CtDScope[d];
  while (s >= 0) and (CtSKind[s] = cskTemplate) do s := CtSParent[s];
  Result := (s >= 0) and (CtSKind[s] = cskClass) and ((CtDFlags[d] and cdfStatic) = 0)
    and ((CtDFlags[d] and cdfCtor) = 0);
end;

{ the implied object parameter's ICS ([over.match.funcs]): obj of class
  type, cv-qualified, to `cv C&` (or && with a && ref-qualifier); without
  a ref-qualifier an rvalue binds too }
{ do function types a and b take the same parameters, with the same cv
  and ref-qualifiers (a member hiding a base member: [namespace.udecl]/15) }
function CxoSameSignature(a, b: Integer): Boolean;
var i: Integer;
begin
  Result := False;
  if (a < 0) or (b < 0) or (CtTKind[a] <> ctkFunc) or (CtTKind[b] <> ctkFunc) then Exit;
  if (CtTCv[a] <> CtTCv[b]) or (CtTRefQ[a] <> CtTRefQ[b]) then Exit;
  if ((CtTFlags[a] xor CtTFlags[b]) and ctfVariadic) <> 0 then Exit;
  if CtListLen(CtTList[a]) <> CtListLen(CtTList[b]) then Exit;
  for i := 0 to CtListLen(CtTList[a]) - 1 do
    if CtListAt(CtTList[a], i) <> CtListAt(CtTList[b], i) then Exit;
  Result := True;
end;

{ the most derived class from oc up to (not including) owner, oc itself
  first, with a using-declaration named name among its members, or -1.
  A base's member brought in by `using BaseT::operator-;` in an
  intermediate base (llvm iterator_adaptor_base under pointee_iterator)
  belongs to that base for overload resolution, as it does in oc itself }
function CxoUsingClassFor(oc, owner: Integer; const name: AnsiString; depth: Integer): Integer;
var u, i, b: Integer;
begin
  Result := -1;
  if (oc < 0) or (oc = owner) or (depth > 16) or (CtDInner[oc] < 0) then Exit;
  u := CtSFirst[CtDInner[oc]];
  while u >= 0 do
  begin
    if (CtDKind[u] = cdkUsing) and (CtDName[u] = name) then begin Result := oc; Exit; end;
    u := CtDNextInScope[u];
  end;
  if CtDBases[oc] < 0 then Exit;
  for i := 0 to CtListLen(CtDBases[oc]) - 1 do
  begin
    b := CxoClassOf(CtUnqual(CtBType[CtListAt(CtDBases[oc], i)]));
    if (b < 0) or (b = owner) or not CxoIsBaseOf(owner, b) then Continue;
    Result := CxoUsingClassFor(b, owner, name, depth + 1);
    if Result >= 0 then Exit;
  end;
end;

procedure CxoObjIcs(objType, objCat, d: Integer; var s: TCxoIcs);
var ft, cls, pt, oc, u, uc: Integer;
begin
  CxoIcsClear(s);
  ft := CtDType[d];
  cls := CtTyClass(CtSOwner[CtDScope[d]]);
  { a base's member that the object's class brings in with a
    using-declaration: the implied object parameter is the derived class's
    ([over.match.funcs]/4). As a derived-to-base binding the cv tiebreak
    between `operator= (T)` and `operator= (T) volatile` never ran:
    std::atomic<int>'s `i = -1` (using __atomic_base<int>::operator=) was
    ambiguous (llvm Statistic.cpp, raw_socket_stream.cpp). Only then: an
    inherited member found without one keeps its base class, or a member
    `ostream::operator<<` taken as a stringstream's own outranked nothing
    and tied the non-member operator<< (ambiguous `ss << "x"`) }
  if objType >= 0 then
  begin
    oc := CxoClassOf(CtUnqual(CtNonRef(objType)));
    { a qualified call: from the class its name was looked up in
      (CxoNamingCls). `using base_t::erase;` beside `void erase (iterator)`
      in a std::map-derived class made map's erase (const_iterator) the
      derived class's member, its erase (iterator) the base's, and the
      body's `base_t::erase (pos)` was ambiguous (nlohmann's
      unit-custom-object-type void_erase_map) }
    if (CxoNamingCls >= 0) and (oc >= 0) and CxoIsBaseOf(CxoNamingCls, oc) then oc := CxoNamingCls;
    if (oc >= 0) and (oc <> CtSOwner[CtDScope[d]]) and (CtDInner[oc] >= 0) and
       CxoIsBaseOf(CtSOwner[CtDScope[d]], oc) then
    begin
      { any using-declaration of the name among oc's members (the class's
        own overloads may come after it and be what lookup returns), or
        among those of a base of oc between it and d's class }
      uc := CxoUsingClassFor(oc, CtSOwner[CtDScope[d]], CtDName[d], 0);
      if uc >= 0 then cls := CtTyClass(uc);
      { ...unless that class declares the same signature itself: that one
        hides the base's ([namespace.udecl]/15), whose worse object binding
        is what lets the override win (`using allocator::grow;` beside an
        overriding grow, gcc cp/module.cc; libstdc++ list's _M_base) }
      if uc >= 0 then
      begin
        u := CtSFirst[CtDInner[uc]];
        while u >= 0 do
        begin
          if (CtDKind[u] = cdkFunc) and (CtDName[u] = CtDName[d]) and (u <> d) and
             CxoSameSignature(CtDType[u], ft) then
          begin
            cls := CtTyClass(CtSOwner[CtDScope[d]]);
            Break;
          end;
          u := CtDNextInScope[u];
        end;
      end;
    end;
  end;
  pt := CtTyCv(cls, CtTCv[ft]);
  { a destructor runs on a const or volatile object too ([class.dtor]/5):
    llvm Use::zap's `(--Stop)->~Use ()` with `const Use *Stop`. A
    destructor has no overloads, so binding as `const volatile C&` ranks
    nothing }
  if (CtDFlags[d] and cdfDtor) <> 0 then pt := CtTyCv(cls, CtCvConst or CtCvVolatile);
  if CtTRefQ[ft] = 2 then CxoIcs(objType, objCat, -1, CtTyRRef(pt), False, s)
  else if CtTRefQ[ft] = 1 then CxoIcs(objType, objCat, -1, CtTyLRef(pt), False, s)
  else begin
    { no ref-qualifier: as `cv C&`, but an rvalue may bind }
    if objCat = ccLvalue then CxoIcs(objType, objCat, -1, CtTyLRef(pt), False, s)
    else CxoIcs(objType, ccLvalue, -1, CtTyLRef(pt), False, s);
    if s.Kind <> cxcNone then s.RefRvalue := False;
  end;
end;

var
  CxoCandIcs: array of TCxoIcs;    { candidates x (1 + args): slot 0 the implied object }
  CxoCandN, CxoCandW: Integer;

{ fill row r for decl d; False when not viable }
{ the function type a parameter of type pt takes an overloaded name as:
  pointer to function, reference to function, or a function type; -1 }
function CxoFuncTarget(pt: Integer): Integer;
begin
  Result := -1;
  if pt < 0 then Exit;
  pt := CtUnqual(CtNonRef(pt));
  { a pointer to member function: the member-pointer type itself
    (CxsAddrOfOverload picks among non-static members for it) }
  if (CtTKind[pt] = ctkMemPtr) and (CtTSub[pt] >= 0) and (CtTKind[CtUnqual(CtTSub[pt])] = ctkFunc) then
  begin
    Result := pt;
    Exit;
  end;
  if CtTKind[pt] = ctkPtr then pt := CtUnqual(CtTSub[pt]);
  if CtTKind[pt] = ctkFunc then Result := pt;
end;

{ the conversion of a braced list argument n to parameter type pt
  ([over.ics.list]): to std::initializer_list<E> when every element converts
  to E; to another class a user-defined conversion (its constructors or
  aggregate initialization, checked when the argument is converted); to a
  scalar the conversion of its one element. False when not viable. }
function CxoListIcs0(n, pt: Integer; var s: TCxoIcs): Boolean; forward;

{ a braced list for a parameter of type pt. To a reference, the list makes
  a temporary that the reference binds ([over.ics.list]): T&& is the better
  binding of the two, so `tok = {}` takes the move assignment over the copy
  (gcc c-parser.cc, late-combine.cc `move_range = { a, b }`) }
function CxoListIcs(n, pt: Integer; var s: TCxoIcs): Boolean;
begin
  Result := CxoListIcs0(n, pt, s);
  if Result and (pt >= 0) and CtIsRef(pt) then
  begin
    s.RefBind := True;
    s.RefRvalue := CtTKind[pt] = ctkRRef;
    s.RefCv := CtTCv[CtNonRef(pt)];
  end;
end;

{ is using-declaration u in class c an inheriting-constructor declaration }
function CxoUsingIsInheritedCtor(c, u: Integer): Boolean;
var i, b: Integer;
begin
  Result := True;
  if (CtDFlags[u] and cdfCtor) <> 0 then Exit;
  if CtDBases[c] >= 0 then
    for i := 0 to CtListLen(CtDBases[c]) - 1 do begin
      b := CxoClassOf(CtBType[CtListAt(CtDBases[c], i)]);
      if (b >= 0) and (CtDName[b] = CtDName[u]) then Exit;
      { a base that is still a template-id: its template's name }
      if (b < 0) and (CtBType[CtListAt(CtDBases[c], i)] >= 0) and (CtTKind[CtUnqual(CtBType[CtListAt(CtDBases[c], i)])] = ctkSpecial) and
         (CtTDecl[CtUnqual(CtBType[CtListAt(CtDBases[c], i)])] >= 0) and
         (CtDName[CtTDecl[CtUnqual(CtBType[CtListAt(CtDBases[c], i)])]] = CtDName[u]) then Exit;
    end;
  Result := False;
end;

{ can braced list n initialize class c through one of its constructors?
  Only a list no constructor can take is refused: c's own constructors
  (not templates, not taking an initializer_list, none inherited) are
  all looked at, and an element that is itself a list is taken to fit.
  A class without them (an aggregate, an instance not made yet) fits.
  std::set<std::pair<int, int>>::insert({1, 2}) was ambiguous with
  insert(node_type&&): node_type's (pointer, allocator) constructor was
  taken to fit {1, 2}. }
{ the type of a braced list's element for its conversion: the elements of
  a nested list are not analysed yet, and carry the type as written, a
  closed class-template specialization not instantiated (std::string's
  basic_string<char>), which neither binds a reference to the class nor
  is the class. Resolved, not merely looked up: nlohmann json's
  {{"a", std::string (3, 'x')}} took basic_json (basic_json &&) of the
  inner list, json_ref (Args &&...) from the string not viable, and built
  the array ["a","xxx"], not the object {"a":"xxx"} }
function CxoElemType(k: Integer): Integer;
var t: Integer;
begin
  Result := CtNType[k];
  if Result < 0 then Exit;
  t := CtUnqual(Result);
  if (CtTKind[t] = ctkSpecial) and not CxtDependent(t) then Result := CxsResolveT(Result);
end;

{ can braced list n (cnt elements) initialize class c, which declares no
  constructor, as an aggregate? Elements go to the data members in order;
  each one to a scalar member, or to a member of a class with
  constructors, must convert. From the first array or aggregate member on
  nothing is checked (brace elision may spread an element over it), and
  neither is a class with bases. More elements than members, all checked,
  do not fit. llvm Debuginfod's setResponse ({404u, "text/plain", "..."})
  was ambiguous between HTTPResponse {unsigned, const char *, StringRef}
  and StreamingHTTPResponse {unsigned, const char *, size_t, ...} }
function CxoListFitsCtor(n, c: Integer): Boolean; forward;

{ can braced list e initialize a parameter of type pt when pt is a scalar
  (not a class, nor a reference to one): only with at most one element,
  not itself braced, that converts ([dcl.init.list]/3.9). True for any
  other pt, which the callers check their own way }
function CxoListToScalarOk(e, pt: Integer): Boolean;
var u, k, cnt: Integer; tmp: TCxoIcs;
begin
  Result := True;
  if (e < 0) or (pt < 0) or (CtNKind[e] <> cnkInitList) then Exit;
  u := CtUnqual(CtNonRef(pt));
  if (u < 0) or not (CtTKind[u] in [ctkBuiltin, ctkPtr, ctkEnum, ctkMemPtr]) then Exit;
  cnt := 0;
  k := CtNKid[e];
  while k >= 0 do begin Inc(cnt); k := CtNNext[k]; end;
  if cnt > 1 then begin Result := False; Exit; end;
  if cnt = 0 then Exit;
  k := CtNKid[e];
  if CtNKind[k] = cnkInitList then begin Result := False; Exit; end;
  if CtNType[k] < 0 then Exit;
  CxoIcs(CxoElemType(k), CtNCat[k], k, pt, True, tmp);
  if tmp.Kind = cxcNone then Result := False;
end;

{ does type t hold a class template (or alias) specialization not yet
  resolved, under pointers and references? }
function CxoHasSpecial(t: Integer): Boolean;
var k: Integer;
begin
  Result := False;
  k := 0;
  while (t >= 0) and (k < 8) do begin
    t := CtUnqual(t);
    if CtTKind[t] = ctkSpecial then begin Result := True; Exit; end;
    if not (CtTKind[t] in [ctkPtr, ctkLRef, ctkRRef]) then Exit;
    t := CtTSub[t]; Inc(k);
  end;
end;

{ t with a specialization of a member alias template of the pattern of
  member d's class (`W<B>::M<int>`, B unbound) taken as the instance's
  member of that name (W<false>::M<int>), under pointers and references }
function CxoInstanceAlias(t, d: Integer): Integer;
var u, tm, own, im: Integer;
begin
  Result := t;
  if (t < 0) or (d < 0) or (CtDScope[d] < 0) or (CtSKind[CtDScope[d]] <> cskClass) then Exit;
  own := CtSOwner[CtDScope[d]];
  if (own < 0) or (CtDPattern[own] < 0) then Exit;
  u := CtUnqual(t);
  if CtTKind[u] in [ctkPtr, ctkLRef, ctkRRef] then begin
    im := CxoInstanceAlias(CtTSub[u], d);
    if im = CtTSub[u] then Exit;
    case CtTKind[u] of
      ctkPtr: Result := CtTyPtr(im);
      ctkLRef: Result := CtTyLRef(im);
    else Result := CtTyRRef(im);
    end;
    Result := CtTyCv(Result, CtTCv[t]);
    Exit;
  end;
  if CtTKind[u] <> ctkSpecial then Exit;
  tm := CtTDecl[u];
  if (tm < 0) or (CtDScope[tm] < 0) or (CtSKind[CtDScope[tm]] <> cskClass) or (CtSOwner[CtDScope[tm]] = own) then Exit;
  im := CxtMemberDecl(own, CtDName[tm]);
  if (im < 0) or (im = tm) or (CtDKind[im] <> cdkTemplate) then Exit;
  Result := CtTyCv(CtTySpecial(im, CtTList[u]), CtTCv[t]);
end;

function CxoListFitsAggregate(n, c, cnt: Integer): Boolean;
var f, e, ft, fc, et, j: Integer; tmp: TCxoIcs;
begin
  Result := True;
  if (c < 0) or (CtDInner[c] < 0) or (CtDKind[c] = cdkUnion) then Exit;
  if (CtDBases[c] >= 0) and (CtListLen(CtDBases[c]) > 0) then Exit;
  f := CtSFirst[CtDInner[c]];
  e := CtNKid[n];
  while e >= 0 do
  begin
    while (f >= 0) and not CxsIsAggMember(f) do f := CtDNextInScope[f];
    if f < 0 then begin Result := False; Exit; end;
    ft := CtDType[f];
    if ft < 0 then Exit;
    if (CtTKind[CtUnqual(ft)] = ctkSpecial) and not CxtDependent(CtUnqual(ft)) then ft := CxsResolveT(ft);
    ft := CtUnqual(ft);
    { an array member of scalars: a braced element must fit the array,
      and plain elements fill it by brace elision ([dcl.init.aggr]/16),
      each converting to the element type. std::array<unsigned, 4> was
      viable from {Arch} with Arch a StringRef, and clang CodeGenFunction's
      EmitX86CpuSupports ({Arch}) was ambiguous with the ArrayRef<StringRef>
      overload. Arrays of classes or of arrays keep the old answer }
    if CtTKind[ft] = ctkArray then
    begin
      et := CtTSub[ft];
      if (et >= 0) and (CtTKind[CtUnqual(et)] = ctkSpecial) and not CxtDependent(CtUnqual(et)) then
        et := CxsResolveT(et);
      if (et < 0) or not (CtTKind[CtUnqual(et)] in [ctkBuiltin, ctkPtr, ctkEnum]) then Exit;
      if CtNKind[e] = cnkInitList then
      begin
        if not CxoListIcs0(e, ft, tmp) then begin Result := False; Exit; end;
        e := CtNNext[e];
      end
      else
      begin
        j := 0;
        while (e >= 0) and (CtNKind[e] <> cnkInitList) and ((CtTN[ft] < 0) or (j < CtTN[ft])) do
        begin
          if CtNType[e] < 0 then Exit;
          CxoIcs(CxoElemType(e), CtNCat[e], e, et, True, tmp);
          if tmp.Kind = cxcNone then begin Result := False; Exit; end;
          Inc(j);
          e := CtNNext[e];
        end;
      end;
      f := CtDNextInScope[f];
      Continue;
    end;
    fc := CxoClassOf(ft);
    if (fc >= 0) and not CxsHasUserCtor(fc) then Exit;
    if (fc < 0) and (CtTKind[ft] = ctkClass) then Exit;
    if (CtNKind[e] <> cnkInitList) and (CtNType[e] >= 0) then
    begin
      CxoIcs(CxoElemType(e), CtNCat[e], e, CtDType[f], True, tmp);
      if tmp.Kind = cxcNone then begin Result := False; Exit; end;
    end;
    { a braced element for a member of a class with constructors: one of
      them must take it. `A {{"x", v}}` with A { vector<PE> v; } was
      viable from {"x", v}, which no vector constructor takes, and a call
      to m (A &&) or m (vector<PE> &&) was ambiguous }
    if (CtNKind[e] = cnkInitList) and (fc >= 0) and not CxoListFitsCtor(e, fc) then
    begin Result := False; Exit; end;
    f := CtDNextInScope[f];
    e := CtNNext[e];
  end;
end;

function CxoListFitsCtor(n, c: Integer): Boolean;
var d, k, cnt, np, i, pt, any, c0, e, l, j, sp: Integer; ok, pf, hasPack, cvar: Boolean; tmp: TCxoIcs; sWhy: AnsiString;
begin
  Result := True;
  if (c < 0) or (CtDInner[c] < 0) then Exit;
  cnt := 0;
  k := CtNKid[n];
  while k >= 0 do begin Inc(cnt); k := CtNNext[k]; end;
  { one element of the class itself, or of a class derived from it,
    initializes by copy or move ([dcl.init.list]/3.2), whatever the
    declared constructors take: std::vector<T> v (n, { T (x) }) had no
    viable vector (size_type, const T &), the implicit copy constructor
    not being among the declared ones (cmake's cmInstallCommand.cxx:493) }
  if cnt = 1 then
  begin
    k := CtNKid[n];
    if (CtNKind[k] <> cnkInitList) and (CtNType[k] >= 0) and CxoIsClass(CtNonRef(CtNType[k])) and
       ((CxoClassOf(CtNonRef(CtNType[k])) = c) or CxoIsBaseOf(c, CxoClassOf(CtNonRef(CtNType[k])))) then Exit;
  end;
  { a closure type has only its copy and move constructors (no default
    one in C++17, and it is no aggregate): one element of that type.
    std::set<T, std::function<...>> d{ { ... }, lambda } tied with the
    iterator-range constructor template, InputIt = the closure type
    "constructed" from the braced list (cmake's cmListCommand,
    cmGeneratorExpressionNode) }
  if (CtDFlags[c] and cdfClosure) <> 0 then
  begin
    k := CtNKid[n];
    Result := (cnt = 1) and (CtNKind[k] <> cnkInitList) and (CtNType[k] >= 0) and
              CxoIsClass(CtNType[k]) and (CxoClassOf(CtNType[k]) = c);
    Exit;
  end;
  any := 0;
  d := CtSFirst[CtDInner[c]];
  while d >= 0 do
  begin
    { inherited constructors (`using B::B;`, flagged, or named after a
      base as CxsInheritedCtors finds them): not checked here. Another
      using-declaration is no constructor: std::optional's
      `using _Base::_M_get;` made any braced list construct an optional,
      so `opt = { "PATH", dir }` chose operator= (optional &&) and then had
      no optional to build (cmake.cxx:1562) }
    { ...except that the base's own constructors, which they are, must
      take the list: llvm DenseMapPair (a std::pair with `using std::pair<
      K, V>::pair;`) took a list of 16 pairs as one element, and clang
      TypePrinter.cpp's DenseMap<int, const char *> X = {{ {E, "x"}, ...
      }} never reached the initializer_list constructor with the inner
      list ([over.match.list] phase 2) }
    if (CtDKind[d] = cdkUsing) and CxoUsingIsInheritedCtor(c, d) then begin
      if CtDBases[c] >= 0 then
        for i := 0 to CtListLen(CtDBases[c]) - 1 do begin
          c0 := CxoClassOf(CtBType[CtListAt(CtDBases[c], i)]);
          if (c0 >= 0) and (c0 <> c) and (CtDName[c0] = CtDName[d]) then begin
            Result := CxoListFitsCtor(n, c0);
            Exit;
          end;
        end;
      Exit;
    end;
    if (CtDKind[d] = cdkTemplate) and (CtDPattern[d] >= 0) then
    begin
      { a constructor template, through an instance's member template too
        (std::pair<int, int>'s pair(const _T1&, const _T2&) with its
        enable_if default): not checked here }
      k := CtDPattern[d];
      if (CtDKind[k] = cdkTemplate) and (CtDPattern[k] >= 0) then k := CtDPattern[k];
      if (CtDKind[k] = cdkFunc) and ((CtDFlags[k] and cdfCtor) <> 0) then
      begin
        { ...except by its arity: a template taking fewer (or needing
          more) arguments than the list has, without a pack, cannot take
          it (llvm ArrayRef's `template <C> ArrayRef(const C &)` made
          xxHash64({p, n}) ambiguous with the StringRef overload) }
        if CtDType[k] < 0 then Exit;
        { a C-style `...` takes the extra elements, but the named
          parameters still deduce and convert: pair's deprecated
          `template <U1, enable_if_t<is_pointer<T2> ...>> pair (U1 &&,
          __zero_as_null_pointer_constant, ...)` took any {a, b}, so a
          pair<unsigned, Attribute> was made from {Index, AttributeSet}, and
          llvm's AttributeList::get (C, {{Index, AttributeSet::get (C, B)}})
          was ambiguous between its ArrayRef<pair<unsigned, Attribute>> and
          ArrayRef<pair<unsigned, AttributeSet>> overloads (Attributes.cpp) }
        cvar := (CtTFlags[CtDType[k]] and ctfVariadic) <> 0;
        np := CtListLen(CxoParams(k));
        { a parameter pack takes any count, but the elements must still
          deduce and convert: std::optional's
          optional (in_place_t, _Args &&...) took { "PATH", dir }, so
          `opt = { "PATH", dir }` chose operator= (optional &&) over
          operator= (_Up &&), _Up = T, and then had no optional to build
          (cmake.cxx:1562) }
        hasPack := False;
        for i := 0 to np - 1 do
          if CtTKind[CtUnqual(CtNonRef(CtListAt(CxoParams(k), i)))] = ctkPack then hasPack := True;
        if hasPack or (((cnt <= np) or cvar) and (cnt >= CxoRequired(k))) then begin
          { the arity fits: so must deduction from the elements, the
            template's defaults included (std::string's
            basic_string (_InputIterator, _InputIterator) with its
            _RequireInputIter took { s1, s2 } of two strings, and
            cmake's RunSingleCommand ({ a, b, "x" }, ...) was ambiguous
            with the std::vector<std::string> overload) }
          { an element not analysed yet (a name in a braced list nested in
            another, `std::vector<A> v{{1, k}}`) has no type or value
            category to deduce from: it cannot rule the template out. F &&
            from it deduced nothing, A's `template <F> A (int, F &&)` did
            not take {1, k}, so neither did vector's initializer_list
            constructor (cmake's cmcmd.cxx, a vector of
            cmCommandLineArgument built from { "-t", One, setToValue (x) }).
            Not for a template with a pack, which takes any count: there
            the elements that are analysed still decide (std::optional's
            (in_place_t, _Args &&...) must not take {1, 2, nullopt}) }
          e := CtNKid[n];
          while (e >= 0) and not hasPack do begin
            if (CtNKind[e] <> cnkInitList) and (CtNType[e] < 0) then Exit;
            e := CtNNext[e];
          end;
          l := CtList(cnt);
          e := CtNKid[n]; i := 0;
          while e >= 0 do begin CtListSet(l, i, e); Inc(i); e := CtNNext[e]; end;
          sWhy := CxtWhy;
          { ...and the elements convert to the specialization's parameters
            (basic_string (const _CharT *, const _Alloc &), its only
            template parameter a default, deduces from anything) }
          { tried as a probe: a substitution error means "does not
            take it", never a diagnostic }
          e := CtNKid[n];
          pf := CxtProbeFailed; CxtProbeFailed := False;
          Inc(CxtProbe);
          j := CxtDeduce(d, -1, l);
          sp := -1;
          if (j >= 0) and not CxtProbeFailed then sp := CxtSpecialize(d, j);
          Dec(CxtProbe);
          if CxtProbeFailed then j := -1;
          CxtProbeFailed := pf;
          if j >= 0 then begin
            ok := sp >= 0;
            if ok and (CtDType[sp] >= 0) then begin
              e := CtNKid[n]; i := 0;
              while ok and (e >= 0) do begin
                if (CtNKind[e] <> cnkInitList) and (CtNType[e] >= 0) and (i < CtListLen(CxoParams(sp))) then begin
                  CxoIcs(CxoElemType(e), CtNCat[e], e, CtListAt(CxoParams(sp), i), True, tmp);
                  if tmp.Kind = cxcNone then ok := False;
                end;
                { a braced element to a parameter of a class with
                  constructors: one of them takes it. optional's
                  `template <U = T> optional (U &&)` took {{"cgscc", v}},
                  U = vector<PipelineElement> from {"cgscc", v}, so
                  `Pipeline = {{"cgscc", std::move (*Pipeline)}}` chose
                  operator= (optional &&) and had no optional to build
                  (llvm PassBuilder.cpp) }
                if (CtNKind[e] = cnkInitList) and (i < CtListLen(CxoParams(sp))) then begin
                  c0 := CxoClassOf(CtUnqual(CtNonRef(CtListAt(CxoParams(sp), i))));
                  if (c0 >= 0) and CxsHasUserCtor(c0) and not CxoListFitsCtor(e, c0) then ok := False;
                  { ...and to a scalar one, as a scalar takes a list:
                    vector's (InputIt, InputIt), InputIt = const char *
                    from "function", took {{"loop", v}} for its second
                    (PassBuilder.cpp:2394) }
                  if not CxoListToScalarOk(e, CtListAt(CxoParams(sp), i)) then ok := False;
                end;
                Inc(i); e := CtNNext[e];
              end;
            end;
            CxtWhy := sWhy;
            if ok then Exit;
          end;
          CxtWhy := sWhy;
        end;
        Inc(any);
      end;
    end;
    if (CtDKind[d] = cdkFunc) and ((CtDFlags[d] and cdfCtor) <> 0) and (CtDType[d] >= 0) then
    begin
      Inc(any);
      np := CtListLen(CxoParams(d));
      for i := 0 to np - 1 do
      begin
        pt := CtUnqual(CtNonRef(CtListAt(CxoParams(d), i)));
        if (pt >= 0) and (CtTKind[pt] = ctkClass) and (CtDName[CtTDecl[pt]] = 'initializer_list') then
        begin
          { an initializer_list<E> constructor takes the list when every
            element converts to E ([over.match.list]); when one does not,
            the other constructors are tried (ArrayRef<uint8_t>'s
            initializer_list<uint8_t> does not take {const char *, size_t}) }
          c0 := CtTDecl[pt];
          { (its other parameters defaulted: basic_string
            (initializer_list<_CharT>, const _Alloc & = _Alloc ()) took
            any { s1, s2 } untested, and cmake's RunSingleCommand ({ a,
            b, "x" }, ...) was ambiguous with the vector overload) }
          if (i <> 0) or (CxoRequired(d) > 1) or (CtDTArgs[c0] < 0) or (CtListLen(CtDTArgs[c0]) <> 1) then Exit;
          e := CtAType[CtListAt(CtDTArgs[c0], 0)];
          ok := e >= 0;
          if ok and (CtTKind[CtUnqual(e)] = ctkSpecial) and not CxtDependent(CtUnqual(e)) then
            e := CxsResolveT(e);
          k := CtNKid[n];
          while ok and (k >= 0) do
          begin
            if (CtNKind[k] <> cnkInitList) and (CtNType[k] >= 0) then
            begin
              CxoIcs(CxoElemType(k), CtNCat[k], k, e, True, tmp);
              if tmp.Kind = cxcNone then ok := False;
            end
            { a nested braced element to a class E must fit E too, as
              CxoListIcs0 checks it for an initializer_list parameter:
              ArrayRef<pair<unsigned, Attribute>> took {{Index, set}} }
            else if (CtNKind[k] = cnkInitList) and (CtTKind[CtUnqual(e)] = ctkClass) and
                    (CtDName[CtTDecl[CtUnqual(e)]] <> 'initializer_list') and
                    not CxoListIcs0(k, e, tmp) then ok := False;
            k := CtNNext[k];
          end;
          if ok or (e < 0) then Exit;
          { ...itself among them, with the list's one element, itself a
            braced list, as its argument ([over.match.list]/1.2): ArrayRef
            (initializer_list<ExecutorAddr>) from {{a, b}} (llvm
            EPCGenericMemoryAccessTest's readUInt8s ({{A, B}})) }
          if (cnt = 1) and (CtNKid[n] >= 0) and (CtNKind[CtNKid[n]] = cnkInitList) then
          begin
            ok := True;
            k := CtNKid[CtNKid[n]];
            while ok and (k >= 0) do
            begin
              if (CtNKind[k] <> cnkInitList) and (CtNType[k] >= 0) then
              begin
                CxoIcs(CxoElemType(k), CtNCat[k], k, e, True, tmp);
                if tmp.Kind = cxcNone then ok := False;
              end
              else ok := False;
              k := CtNNext[k];
            end;
            if ok then Exit;
          end;
          np := -1;
          Break;
        end;
      end;
      if np < 0 then begin d := CtDNextInScope[d]; Continue; end;
      ok := (cnt <= np) and (cnt >= CxoRequired(d));
      k := CtNKid[n];
      i := 0;
      while ok and (k >= 0) do
      begin
        if (CtNKind[k] <> cnkInitList) and (CtNType[k] >= 0) then
        begin
          CxoIcs(CxoElemType(k), CtNCat[k], k, CtListAt(CxoParams(d), i), True, tmp);
          if tmp.Kind = cxcNone then ok := False;
        end
        { a nested braced element to a class parameter must fit it:
          ArrayRef (const T &OneElt) with T = pair<unsigned, Attribute>
          took {{Index, set}} }
        else if CtNKind[k] = cnkInitList then
        begin
          pt := CtUnqual(CtNonRef(CtListAt(CxoParams(d), i)));
          if (pt >= 0) and (CtTKind[pt] = ctkSpecial) and not CxtDependent(pt) then pt := CxsResolveT(pt);
          if (pt >= 0) and (CtTKind[pt] = ctkClass) and (CtDName[CtTDecl[pt]] <> 'initializer_list') and
             not CxoListIcs0(k, pt, tmp) then ok := False;
          { ...and a scalar or pointer parameter takes a list of at most one
            element that converts: ArrayRef (const T *data, size_t length)
            took {{9, a}, {FunctionIndex, b}} (llvm Intrinsics.cpp's
            AttributeList::get (C, {{9, ...}, {...}}) was ambiguous) }
          if (pt >= 0) and (CtTKind[pt] in [ctkPtr, ctkBuiltin, ctkEnum]) and (CtNKid[k] >= 0) then
          begin
            e := CtNKid[k];
            if CtNNext[e] >= 0 then ok := False
            else if (CtNKind[e] <> cnkInitList) and (CtNType[e] >= 0) and not CxoListIcs0(k, pt, tmp) then
              ok := False;
          end;
        end;
        Inc(i);
        k := CtNNext[k];
      end;
      if ok then Exit;
    end;
    d := CtDNextInScope[d];
  end;
  Result := any = 0;
  if Result then Result := CxoListFitsAggregate(n, c, cnt);
end;

function CxoListIcs0(n, pt: Integer; var s: TCxoIcs): Boolean;
var t, c, e, k, cnt: Integer; tmp: TCxoIcs;
begin
  Result := False;
  CxoIcsClear(s);
  t := CtUnqual(CtNonRef(pt));
  if t < 0 then Exit;
  if CtTKind[t] = ctkClass then
  begin
    c := CtTDecl[t];
    if (CtDName[c] = 'initializer_list') and (CtDTArgs[c] >= 0) and (CtListLen(CtDTArgs[c]) = 1) then
    begin
      e := CtAType[CtListAt(CtDTArgs[c], 0)];
      { E as a class: a template-id kept as written (std::optional<int>
        in vector<optional<int>>'s initializer_list) was no ctkClass, and
        a nested braced element went unchecked: {{1, 2, nullopt}} took
        the initializer-list constructor (nlohmann unit-conversions2) }
      if (e >= 0) and (CtTKind[CtUnqual(e)] = ctkSpecial) and not CxtDependent(CtUnqual(e)) then
        e := CxsResolveT(e);
      k := CtNKid[n];
      while k >= 0 do
      begin
        if (CtNKind[k] <> cnkInitList) and (CtNType[k] >= 0) then
        begin
          CxoIcs(CxoElemType(k), CtNCat[k], k, e, True, tmp);
          if tmp.Kind = cxcNone then Exit;
        end
        { a nested braced element to a class E: it must fit one of E's
          constructors too, or the initializer-list constructor is not
          viable and the elements are the arguments ([over.match.list]):
          llvm StringMapTest's std::vector<StringRef> Expected{{"A", "B",
          "C", "D"}} took vector (initializer_list<StringRef>) of one
          StringRef {"A", "B", "C", "D"} ("no viable function for a call
          to StringRef"). A scalar E keeps the old answer: its elements
          are not analysed yet }
        else if (CtNKind[k] = cnkInitList) and (e >= 0) and (CtTKind[CtUnqual(e)] = ctkClass) and
                (CtDName[CtTDecl[CtUnqual(e)]] <> 'initializer_list') and
                not CxoListIcs0(k, e, tmp) then Exit
        { ... and a scalar E takes at most one value ([dcl.init.list]/3.11):
          a nested list of several makes the initializer-list constructor
          not viable, and the inner braces are the argument of the next
          phase. std::vector<int> v {{1, 2, 3}} built a list of ONE int
          from three values, (int [1]){{1, 2, 3}}, which C rejects
          (nlohmann unit-byte_container_with_subtype) }
        else if (CtNKind[k] = cnkInitList) and (e >= 0) and
                (CtTKind[CtUnqual(e)] in [ctkBuiltin, ctkPtr, ctkEnum]) and
                (CtNKid[k] >= 0) and (CtNNext[CtNKid[k]] >= 0) then Exit;
        k := CtNNext[k];
      end;
      s.Kind := cxcStandard;
      s.Rank := cxrExact;
      s.IntoInitList := True;
    end
    else
    begin
      if not CxoListFitsCtor(n, c) then Exit;
      s.Kind := cxcUser;
    end;
    Result := True;
    Exit;
  end;
  cnt := 0;
  k := CtNKid[n];
  while k >= 0 do begin Inc(cnt); k := CtNNext[k]; end;
  { an array (or a reference to one): each element converts to the element
    type, at most the bound of them ([dcl.init.aggr]). A constructor's
    `const OptSpecifier (&Ids)[N]` given {a, b} had no viable candidate
    (llvm Option's arg_iterator) }
  if CtTKind[t] = ctkArray then
  begin
    if (CtTN[t] >= 0) and (cnt > CtTN[t]) then Exit;
    e := CtTSub[t];
    k := CtNKid[n];
    while k >= 0 do
    begin
      if CtNKind[k] = cnkInitList then
      begin
        if not CxoListIcs0(k, e, tmp) then Exit;
      end
      else if CtNType[k] >= 0 then
      begin
        CxoIcs(CxoElemType(k), CtNCat[k], k, e, True, tmp);
        if tmp.Kind = cxcNone then Exit;
      end;
      k := CtNNext[k];
    end;
    s.Kind := cxcStandard;
    s.Rank := cxrExact;
    Result := True;
    Exit;
  end;
  if cnt = 0 then begin s.Kind := cxcStandard; s.Rank := cxrExact; Result := True; Exit; end;
  k := CtNKid[n];
  if (cnt > 1) or (CtNKind[k] = cnkInitList) or (CtNType[k] < 0) then Exit;
  CxoIcs(CxoElemType(k), CtNCat[k], k, t, True, s);
  Result := s.Kind <> cxcNone;
end;

{ each conversion is computed into a local and then stored: computing it
  can resolve overloads again (a constructor template's constraint,
  unique_ptr's _Require<is_convertible<...>>), and that resolution
  saves and restores CxoCandIcs, reallocating it, which would leave a var
  parameter into the array pointing at freed memory }
function CxoRow(r, d, args, objNode: Integer): Boolean;
var np, na, i, k, first, n, pt: Integer; variadic, member, objFromArgs, ok: Boolean; tmp: TCxoIcs;
begin
  Result := False;
  for i := 0 to CxoCandW - 1 do CxoIcsClear(CxoCandIcs[r * CxoCandW + i]);
  np := CtListLen(CxoParams(d));
  na := CtListLen(args);
  variadic := (CtTFlags[CtDType[d]] and ctfVariadic) <> 0;
  member := CxoIsMemberFn(d);
  objFromArgs := member and (objNode < 0);
  first := 0;
  if objFromArgs then begin
    { operator syntax: the object is the first operand, so its conversion
      sits in the first argument's slot, where a non-member candidate's
      first parameter is compared against it ([over.match.oper]) }
    if na < 1 then Exit;
    n := CtListAt(args, 0);
    CxoObjIcs(CtNType[n], CtNCat[n], d, tmp); CxoCandIcs[r * CxoCandW + 1] := tmp;
    if CxoCandIcs[r * CxoCandW + 1].Kind = cxcNone then Exit;
    first := 1;
  end else if member and (objNode >= 0) then begin
    CxoObjIcs(CtNType[objNode], CtNCat[objNode], d, tmp); CxoCandIcs[r * CxoCandW] := tmp;
    { the object's class chain made while a class it needs was not
      complete: its bases substituted again, and the conversion tried once
      more (CxtBasesUnresolved) }
    if CxoCandIcs[r * CxoCandW].Kind = cxcNone then begin
      pt := CxtClassOf(CtNType[objNode]);
      ok := False;
      for i := 1 to 8 do begin
        if (pt < 0) or (CtDBases[pt] < 0) or (CtListLen(CtDBases[pt]) = 0) then Break;
        if CxtBasesUnresolved(pt) and CxtRedoBases(pt) then ok := True;
        pt := CxtClassOf(CtBType[CtListAt(CtDBases[pt], 0)]);
      end;
      if ok then begin
        CxoObjIcs(CtNType[objNode], CtNCat[objNode], d, tmp); CxoCandIcs[r * CxoCandW] := tmp;
      end;
    end;
    if CxoCandIcs[r * CxoCandW].Kind = cxcNone then Exit;
  end;
  if na - first > np then begin if not variadic then Exit; end;
  if na - first < CxoRequired(d) then Exit;
  for i := first to na - 1 do begin
    n := CtListAt(args, i);
    k := r * CxoCandW + 1 + i;
    if i - first < np then begin
      pt := CtListAt(CxoParams(d), i - first);
      { a member alias template's specialization left in an instance's
        signature (clang DynamicRecursiveASTVisitor.h's TraverseStmt
        (MaybeConst<Stmt> *), MaybeConst = conditional_t<IsConst, const T,
        T>): resolved, or no pointer converts to it }
      if (pt >= 0) and CxoHasSpecial(pt) and not CxtDependent(pt) then begin
        pt := CxsResolveT(pt);
        if CxoHasSpecial(pt) then pt := CxsResolveT(CxoInstanceAlias(pt, d));
      end;
      if (CtNType[n] < 0) and (CtNList[n] >= 0) and
         ((CtNKind[n] = cnkName) or ((CtNKind[n] = cnkUnary) and (CtNOp[n] = '&'))) then begin
        { an overload set: viable, as an exact match, when it has a member
          of the function type the parameter points or refers to }
        CxoIcsClear(CxoCandIcs[k]);
        if not Assigned(CxoAddrOfHook) or (CxoFuncTarget(pt) < 0) or (CxoAddrOfHook(n, CxoFuncTarget(pt)) < 0) then Exit;
        CxoCandIcs[k].Kind := cxcStandard; CxoCandIcs[k].Rank := cxrExact;
        Continue;
      end;
      { f({1, 2}); also a list sema gave a type already when the parameter
        is an array or a reference to one (S(1, {Id(3), Id(4)})) }
      if (CtNKind[n] = cnkInitList) and ((CtNType[n] < 0) or
         (CtTKind[CtUnqual(CtNonRef(pt))] = ctkArray)) then begin
        ok := CxoListIcs(n, CxoExistingTarget(pt), tmp); CxoCandIcs[k] := tmp;
        if not ok then Exit;
        Continue;
      end;
      CxoIcs(CtNType[n], CtNCat[n], n, pt, True, tmp);
      CxoCandIcs[k] := tmp;
      if CxoCandIcs[k].Kind = cxcNone then Exit;
    end else begin
      CxoIcsClear(CxoCandIcs[k]);
      CxoCandIcs[k].Kind := cxcEllipsis;
    end;
  end;
  Result := True;
end;

{ is constructor d one its class inherits (`using B::B;`, CxsInheritedCtors' copies)? }
function CxoIsInheritedCtor(d: Integer): Boolean;
var l, i: Integer;
begin
  Result := False;
  l := CxsInheritedCtors(CtSOwner[CtDScope[d]]);
  for i := 0 to CtListLen(l) - 1 do
    if CtListAt(l, i) = d then begin Result := True; Exit; end;
end;

{ do functions da and db take the same types for their first n parameters? }
function CxoSameParams(da, db, n: Integer): Boolean;
var fa, fb, i: Integer;
begin
  Result := False;
  fa := CtDType[da]; fb := CtDType[db];
  if (fa < 0) or (fb < 0) or (CtTKind[fa] <> ctkFunc) or (CtTKind[fb] <> ctkFunc) then Exit;
  if (CtListLen(CtTList[fa]) < n) or (CtListLen(CtTList[fb]) < n) then Exit;
  for i := 0 to n - 1 do
    if CtListAt(CtTList[fa], i) <> CtListAt(CtTList[fb], i) then Exit;
  Result := True;
end;

{ +1 if candidate row a is better than row b ([over.match.best]) }
function CxoBetterRow(a, da, b, db, na: Integer): Boolean;
var i, c, better: Integer; ta, tb: Boolean;
begin
  Result := False;
  better := 0;
  for i := 0 to na do begin
    { a static member's implied object parameter (no conversion recorded)
      is neither better nor worse than another's ([over.match.best]/1) }
    if (i = 0) and ((CxoCandIcs[a * CxoCandW].Kind = cxcNone) or
       (CxoCandIcs[b * CxoCandW].Kind = cxcNone)) then Continue;
    c := CxoBetterIcs(CxoCandIcs[a * CxoCandW + i], CxoCandIcs[b * CxoCandW + i]);
    if c < 0 then Exit;
    if c > 0 then better := 1;
  end;
  if better > 0 then begin Result := True; Exit; end;
  { a non-template is better than a function template specialization; a
    member function of a class template instance is not one (its pattern
    is a function, not a template) }
  ta := ((CtDFlags[da] and cdfInstantiated) <> 0) and (CtDPattern[da] >= 0) and (CtDKind[CtDPattern[da]] = cdkTemplate);
  tb := ((CtDFlags[db] and cdfInstantiated) <> 0) and (CtDPattern[db] >= 0) and (CtDKind[CtDPattern[db]] = cdkTemplate);
  if (not ta) and tb then begin Result := True; Exit; end;
  { two function template specializations: the more specialized template }
  if ta and tb and (CtDPattern[da] >= 0) and (CtDPattern[db] >= 0)
     and (CtDKind[CtDPattern[da]] = cdkTemplate) and (CtDKind[CtDPattern[db]] = cdkTemplate) then
    Result := CxtMoreSpecialized(CtDPattern[da], CtDPattern[db], na);
  if Result then Exit;
  { [over.match.best]/1.7 (C++17): a constructor of class D beats one D
    inherits from a base when every argument's parameter has the same
    type in both: llvm DenseSet<StringRef> () (`using BaseT::BaseT;`,
    the base's `explicit DenseSetImpl (unsigned InitialReserve = 0)`) was
    ambiguous against DenseSet's implicit default constructor }
  if ((CtDFlags[da] and cdfCtor) <> 0) and ((CtDFlags[db] and cdfCtor) <> 0) and
     (CtDScope[da] >= 0) and (CtDScope[db] >= 0) and
     (CtSOwner[CtDScope[da]] = CtSOwner[CtDScope[db]]) and
     CxoIsInheritedCtor(db) and not CxoIsInheritedCtor(da) and
     CxoSameParams(da, db, na) then
    Result := True;
end;

{ ---- redeclared function templates ----
  `template<class R> void f(R);` then `template<class R> void f(R a) {}`
  (libstdc++'s bits/algorithmfwd.h, then the definition) are one template.
  The parser makes two decls; lookup finds both. They are the same when the
  name, scope and template parameter kinds match and the signatures match
  position by position (the parameter names may differ). }

function CxoNodeEqPos(a, b, sa, sb: Integer): Boolean; forward;
function CxoTypeEqPos(t, u, sa, sb: Integer): Boolean; forward;

{ template argument lists la (in template sa) and lb (in sb) equal,
  position by position }
function CxoArgsEqPos(la, lb, sa, sb: Integer): Boolean;
var i, x, y: Integer;
begin
  Result := la = lb;
  if Result then Exit;
  if (la < 0) or (lb < 0) or (CtListLen(la) <> CtListLen(lb)) then Exit;
  for i := 0 to CtListLen(la) - 1 do begin
    x := CtListAt(la, i); y := CtListAt(lb, i);
    if CtAKind[x] <> CtAKind[y] then Exit;
    case CtAKind[x] of
      1: if not CxoTypeEqPos(CtAType[x], CtAType[y], sa, sb) then Exit;
      2: if (CtAVal[x] <> CtAVal[y]) or not CxoNodeEqPos(CtANode[x], CtANode[y], sa, sb) then Exit;
      3: if CtADecl[x] <> CtADecl[y] then Exit;
      4: if not CxoArgsEqPos(CtAType[x], CtAType[y], sa, sb) then Exit;
    end;
  end;
  Result := True;
end;

{ types t (in template ta) and u (in tb) equal, a template parameter
  compared by its depth and position }
function CxoTypeEqPos(t, u, sa, sb: Integer): Boolean;
var i, x, y: Integer;
begin
  Result := t = u;
  if Result or (t < 0) or (u < 0) then Exit;
  Result := False;
  if CtTCv[t] <> CtTCv[u] then Exit;
  { a concrete template-id and the class instance it names, one type
    written two ways: fmt's friend output_file (cstring_view, T...) in
    ostream, cstring_view = basic_cstring_view<char>, came out the
    instance there and the template-id in the namespace's definition,
    and output_file (s) was ambiguous between the two (fmt's os-test) }
  if (CtTKind[t] = ctkSpecial) and (CtTKind[u] = ctkClass) and not CxtDependent(t) then
  begin Result := CxtClassOf(t) = CtTDecl[u]; Exit; end;
  if (CtTKind[t] = ctkClass) and (CtTKind[u] = ctkSpecial) and not CxtDependent(u) then
  begin Result := CxtClassOf(u) = CtTDecl[t]; Exit; end;
  if CtTKind[t] <> CtTKind[u] then Exit;
  case CtTKind[t] of
    ctkTParam: Result := (CtDIndex[CtTDecl[t]] = CtDIndex[CtTDecl[u]]) and (CtDDepth[CtTDecl[t]] = CtDDepth[CtTDecl[u]]) and
                         (CtDKind[CtTDecl[t]] = CtDKind[CtTDecl[u]]);
    ctkPtr, ctkLRef, ctkRRef, ctkPack: Result := CxoTypeEqPos(CtTSub[t], CtTSub[u], sa, sb);
    { a bound written as an expression (T (&)[N]) compares by position }
    ctkArray: Result := ((CtTN[t] = CtTN[u]) or ((CtTN[t] <= -2) and (CtTN[u] <= -2) and
                         CxoNodeEqPos(-2 - CtTN[t], -2 - CtTN[u], sa, sb))) and
                        CxoTypeEqPos(CtTSub[t], CtTSub[u], sa, sb);
    ctkMemPtr: Result := CxoTypeEqPos(CtTSub[t], CtTSub[u], sa, sb) and CxoTypeEqPos(CtTSub2[t], CtTSub2[u], sa, sb);
    ctkFunc: begin
      if (CtTRefQ[t] <> CtTRefQ[u]) or (CtTFlags[t] <> CtTFlags[u]) or
         (CtListLen(CtTList[t]) <> CtListLen(CtTList[u])) or not CxoTypeEqPos(CtTSub[t], CtTSub[u], sa, sb) then Exit;
      for i := 0 to CtListLen(CtTList[t]) - 1 do
        if not CxoTypeEqPos(CtListAt(CtTList[t], i), CtListAt(CtTList[u], i), sa, sb) then Exit;
      Result := True;
    end;
    ctkSpecial, ctkDependent, ctkTrait: begin
      if (CtTDecl[t] <> CtTDecl[u]) or (CtTName[t] <> CtTName[u]) then Exit;
      if (CtTKind[t] = ctkDependent) and not CxoTypeEqPos(CtTSub[t], CtTSub[u], sa, sb) then Exit;
      if CtTKind[t] = ctkTrait then begin
        if CtListLen(CtTList[t]) <> CtListLen(CtTList[u]) then Exit;
        for i := 0 to CtListLen(CtTList[t]) - 1 do
          if not CxoTypeEqPos(CtListAt(CtTList[t], i), CtListAt(CtTList[u], i), sa, sb) then Exit;
        Result := True;
      end else
        Result := CxoArgsEqPos(CtTList[t], CtTList[u], sa, sb);
    end;
    ctkDecltype: Result := CxoNodeEqPos(CtTN[t], CtTN[u], sa, sb);
  end;
end;

{ the decl a name in a signature stands for, looked up from scope s }
function CxoSigName(n, s: Integer): Integer;
begin
  Result := CtNDecl[n];
  if (Result < 0) and (CtNQual[n] = -1) and (s >= 0) then Result := CtLookup(s, CtNStr[n]);
end;

{ expressions a (names looked up in sa) and b (in sb) equal: the same shape,
  a parameter or template parameter compared by its position }
function CxoNodeEqPos(a, b, sa, sb: Integer): Boolean;
var da, db, ka, kb: Integer;
begin
  Result := a = b;
  if Result or (a < 0) or (b < 0) then Exit;
  Result := False;
  if (CtNKind[a] <> CtNKind[b]) or (CtNOp[a] <> CtNOp[b]) or (CtNIVal[a] <> CtNIVal[b]) or
     (CtNQual[a] <> CtNQual[b]) then Exit;
  if CtNKind[a] = cnkName then begin
    da := CxoSigName(a, sa); db := CxoSigName(b, sb);
    if (da >= 0) and (db >= 0) and (CtDKind[da] = CtDKind[db]) and
       ((CtDKind[da] = cdkParam) or (CtDKind[da] = cdkTTypeParm) or (CtDKind[da] = cdkTValueParm)) then begin
      if CtDKind[da] = cdkParam then begin
        { the position among the function's parameters }
        ka := 0; kb := CtSFirst[CtDScope[da]];
        while (kb >= 0) and (kb <> da) do begin if CtDKind[kb] = cdkParam then ka := ka + 1; kb := CtDNextInScope[kb]; end;
        kb := CtSFirst[CtDScope[db]]; da := 0;
        while (kb >= 0) and (kb <> db) do begin if CtDKind[kb] = cdkParam then da := da + 1; kb := CtDNextInScope[kb]; end;
        if ka <> da then Exit;
      end else if (CtDIndex[da] <> CtDIndex[db]) or (CtDDepth[da] <> CtDDepth[db]) then Exit;
    end else if CtNStr[a] <> CtNStr[b] then Exit;
  end else if CtNStr[a] <> CtNStr[b] then Exit;
  { a template-id's arguments: `all<is_integral<U>>` and
    `all<is_floating_point<U>>` (a variable template over a pack in an
    enable_if_t condition) made two SFINAE overloads one template declared
    twice, and only the later one competed }
  if not CxoArgsEqPos(CtNTArgs[a], CtNTArgs[b], sa, sb) then Exit;
  if not (CxoTypeEqPos(CtNType2[a], CtNType2[b], sa, sb) and
          CxoNodeEqPos(CtNA[a], CtNA[b], sa, sb) and CxoNodeEqPos(CtNB[a], CtNB[b], sa, sb) and
          CxoNodeEqPos(CtNC[a], CtNC[b], sa, sb)) then Exit;
  if CtNKind[a] = cnkCast then
    if not CxoTypeEqPos(CtNType[a], CtNType[b], sa, sb) then Exit;
  ka := CtNKid[a]; kb := CtNKid[b];
  while (ka >= 0) and (kb >= 0) do begin
    if not CxoNodeEqPos(ka, kb, sa, sb) then Exit;
    ka := CtNNext[ka]; kb := CtNNext[kb];
  end;
  Result := (ka < 0) and (kb < 0);
end;

{ keep and other declare the same function template: keep (the one that
  competes) takes the default template arguments only other gives
  ([temp.param]/12, defaults merge across declarations). llvm bit.h
  forward-declares `template <typename T, typename =
  enable_if_t<is_unsigned_v<T>>> T rotr (T, int);` and defines it as
  `template <typename T, typename> T rotr (T V, int R)`: the definition
  competed without the default, its second parameter could not be
  deduced, and llvm::rotr<uint64_t> (x, 49) had no viable function
  (Hashing.h:263, APInt.cpp, FoldingSet.cpp). A default names the
  parameters before it by depth and index, which the two share. }
procedure CxoMergeTDefaults(keep, other: Integer);
var pk, po, i, x, y: Integer;
begin
  pk := CxtParams(keep); po := CxtParams(other);
  if (pk < 0) or (po < 0) or (CtListLen(pk) <> CtListLen(po)) then Exit;
  for i := 0 to CtListLen(pk) - 1 do
  begin
    x := CtListAt(pk, i); y := CtListAt(po, i);
    if CtDKind[x] <> CtDKind[y] then Continue;
    if CtDKind[x] = cdkTTypeParm then
    begin
      if (CxtTypeDefault(x) < 0) and (CxtTypeDefault(y) >= 0) then
      begin
        CtDType[x] := CtDType[y];
        CtDBody[x] := CtDBody[y];
      end;
    end
    else if CtDKind[x] = cdkTValueParm then
    begin
      if (CtDBody[x] < 0) and (CtDBody[y] >= 0) then CtDBody[x] := CtDBody[y];
    end;
  end;
end;

{ are function templates a and b declarations of the same template? }
function CxoSameTemplate(a, b: Integer): Boolean;
var pa, pb, i, x, y: Integer;
begin
  Result := False;
  if (CtDKind[a] <> cdkTemplate) or (CtDKind[b] <> cdkTemplate) or (CtDName[a] <> CtDName[b]) or
     (CtDScope[a] <> CtDScope[b]) then Exit;
  pa := CtDPattern[a]; pb := CtDPattern[b];
  if (pa < 0) or (pb < 0) or (CtDKind[pa] <> cdkFunc) or (CtDKind[pb] <> cdkFunc) then Exit;
  if CtListLen(CxtParams(a)) <> CtListLen(CxtParams(b)) then Exit;
  for i := 0 to CtListLen(CxtParams(a)) - 1 do begin
    x := CtListAt(CxtParams(a), i); y := CtListAt(CxtParams(b), i);
    if (CtDKind[x] <> CtDKind[y]) or ((CtDFlags[x] and cdfPack) <> (CtDFlags[y] and cdfPack)) then Exit;
    if (CtDKind[x] = cdkTValueParm) and not CxoTypeEqPos(CtDType[x], CtDType[y], CtDInner[pa], CtDInner[pb]) then Exit;
  end;
  Result := CxoTypeEqPos(CtDType[pa], CtDType[pb], CtDInner[pa], CtDInner[pb]);
  { a declaration and the definition may spell the return type
    differently (libstdc++'s swap: _Require<...> declared in
    <type_traits>, typename enable_if<...>::type defined in
    <bits/move.h>): with only one of them defined, the parameters decide.
    A pair of SFINAE overloads that differ in return type only are both
    defined. }
  if not Result and ((CtDBody[pa] >= 0) <> (CtDBody[pb] >= 0)) and (CtDType[pa] >= 0) and (CtDType[pb] >= 0) and
     (CtTKind[CtDType[pa]] = ctkFunc) and (CtTKind[CtDType[pb]] = ctkFunc) and
     (CtTFlags[CtDType[pa]] = CtTFlags[CtDType[pb]]) and (CtTRefQ[CtDType[pa]] = CtTRefQ[CtDType[pb]]) and
     (CtTCv[CtDType[pa]] = CtTCv[CtDType[pb]]) and
     (CtListLen(CtTList[CtDType[pa]]) = CtListLen(CtTList[CtDType[pb]])) then
  begin
    Result := True;
    for i := 0 to CtListLen(CtTList[CtDType[pa]]) - 1 do
      if not CxoTypeEqPos(CtListAt(CtTList[CtDType[pa]], i), CtListAt(CtTList[CtDType[pb]], i), CtDInner[pa], CtDInner[pb]) then
      begin
        Result := False;
        Break;
      end;
  end;
end;

function CxoResolve0(cands, args, objNode, explicitTArgs, scope: Integer): Integer; forward;

{ CxoResolve0 reentrant: deducing or specializing a candidate can
  instantiate a body whose analysis resolves another call; that inner
  resolution must not resize or overwrite this one's table (std::string's
  _M_construct crashed the compiler, a range check in CxoRow) }
var
  { counts overload resolutions: a caller that keeps the conversions of
    its own (CxoConvKind, CxoConvDecl) can tell another ran since }
  CxoResolveSerial: Integer = 0;

function CxoResolve(cands, args, objNode, explicitTArgs, scope: Integer): Integer;
var sIcs: array of TCxoIcs; sN, sW, i, n: Integer;
begin
  Inc(CxoResolveSerial);
  n := Length(CxoCandIcs);
  SetLength(sIcs, n);
  for i := 0 to n - 1 do sIcs[i] := CxoCandIcs[i];
  sN := CxoCandN; sW := CxoCandW;
  Result := CxoResolve0(cands, args, objNode, explicitTArgs, scope);
  SetLength(CxoCandIcs, n);
  for i := 0 to n - 1 do CxoCandIcs[i] := sIcs[i];
  CxoCandN := sN; CxoCandW := sW;
end;

function CxoResolve0(cands, args, objNode, explicitTArgs, scope: Integer): Integer;
var nc, na, i, j, best, d, rest, k, a1: Integer; viable, dup: array of Boolean; decls: array of Integer;
begin
  Result := -1;
  CxoWhy := '';
  nc := CtListLen(cands);
  na := CtListLen(args);
  CxoCandW := na + 1;
  CxoCandN := nc;
  SetLength(CxoCandIcs, nc * CxoCandW + 1);
  SetLength(viable, nc); SetLength(decls, nc); SetLength(dup, nc);
  { a template declared twice competes once, as the declaration with the
    definition (so its body can be instantiated) }
  for i := 0 to nc - 1 do dup[i] := False;
  for i := 0 to nc - 1 do
    if not dup[i] and (CtDKind[CtListAt(cands, i)] = cdkTemplate) then
      for j := i + 1 to nc - 1 do
        if not dup[j] and CxoSameTemplate(CtListAt(cands, i), CtListAt(cands, j)) then begin
          if (CtDBody[CtDPattern[CtListAt(cands, j)]] >= 0) and (CtDBody[CtDPattern[CtListAt(cands, i)]] < 0) then begin
            CxoMergeTDefaults(CtListAt(cands, j), CtListAt(cands, i));
            dup[i] := True; Break;
          end else begin
            CxoMergeTDefaults(CtListAt(cands, i), CtListAt(cands, j));
            dup[j] := True;
          end;
        end;
  for i := 0 to nc - 1 do begin
    d := CtListAt(cands, i);
    decls[i] := d;
    viable[i] := False;
    if dup[i] then Continue;
    if CtDKind[d] = cdkTemplate then begin
      { deduce, then compete as the specialization's declaration }
      { the templated function (a member template of a class template
        instance: its pattern's pattern), whose flags say constructor }
      j := CtDPattern[d];
      if (CtDKind[j] = cdkTemplate) and (CtDPattern[j] >= 0) then j := CtDPattern[j];
      if CxoIsMemberFn(j) and (objNode < 0) then begin
        { operator syntax (`m_min = wi::one (p)` with generic_wide_int's
          template<T> operator=(const T &)): the first argument is the
          object, the rest deduce }
        if na < 1 then Continue;
        rest := CtList(na - 1);
        for k := 1 to na - 1 do begin
          a1 := CtListAt(args, k);
          CtListSet(rest, k - 1, a1);
        end;
        j := CxtDeduce(d, explicitTArgs, rest);
      end else
        j := CxtDeduce(d, explicitTArgs, args);
      if j < 0 then Continue;
      d := CxtSpecialize(d, j);
      { its type resolved, as CxsPrepCands does for the plain candidates: a
        member template of a class template over EA<int> kept the
        unresolved EA<int> in `const T (&)[N]`, which no argument of the
        resolved EA<int>[2] matched (llvm ArrayRef(RootFlagNames),
        DXContainer.cpp) }
      if (CtDKind[d] = cdkFunc) and (CtDType[d] >= 0) and Assigned(CxtResolveHook) then
        CtDType[d] := CxtResolveHook(CtDType[d]);
      { a return `typename Q::name` with Q concrete that still does not
        resolve names no member: a substitution failure, not a viable
        candidate. gcc 15's deleted `__enable_if_t<(__i >= sizeof...
        (_Elements))> get (const tuple<_Elements...> &)`, made earlier
        for the same arguments where its condition did not fold, tied
        with the real get<0> in unique_ptr's _M_ptr (llvm
        TargetPassConfig.cpp, WholeProgramDevirt.cpp: "ambiguous for a
        call to get") }
      if (CtDKind[d] = cdkFunc) and (CtDType[d] >= 0) and (CtTKind[CtDType[d]] = ctkFunc) and
         (CtTSub[CtDType[d]] >= 0) and (CtTKind[CtUnqual(CtTSub[CtDType[d]])] = ctkDependent) and
         (CtTSub[CtUnqual(CtTSub[CtDType[d]])] >= 0) and
         not CxtDependent(CtTSub[CtUnqual(CtTSub[CtDType[d]])]) then Continue;
      decls[i] := d;
    end else if explicitTArgs >= 0 then Continue   { f<int>(x) names templates only }
    { an explicit specialization (template<> int S::g(int)) is reached
      through its template, not as a function of its own }
    else if (CtDKind[d] = cdkFunc) and (CtDPattern[d] >= 0) and (CtDKind[CtDPattern[d]] = cdkTemplate) and
            ((CtDFlags[d] and cdfInstantiated) = 0) then Continue;
    if (CtDKind[d] <> cdkFunc) or (CtDType[d] < 0) then Continue;
    viable[i] := CxoRow(i, d, args, objNode);
  end;
  best := -1;
  for i := 0 to nc - 1 do
    if viable[i] then begin
      if best < 0 then best := i
      else if CxoBetterRow(i, decls[i], best, decls[best], na) then best := i;
    end;
  if best < 0 then begin CxoWhy := 'no viable function'; Exit; end;
  for j := 0 to nc - 1 do
    if viable[j] and (j <> best) and not CxoBetterRow(best, decls[best], j, decls[j], na) then begin
      CxoWhy := 'ambiguous'; Exit;
    end;
  for i := 1 to na do
    if CxoCandIcs[best * CxoCandW + i].Ambiguous then begin
      CxoWhy := 'ambiguous conversion of argument ' + CtIntS(i); Exit;
    end;
  SetLength(CxoConvKind, na); SetLength(CxoConvDecl, na);
  for i := 0 to na - 1 do begin
    CxoConvKind[i] := CxoCandIcs[best * CxoCandW + 1 + i].Kind;
    if (CxoConvKind[i] = cxcStandard) and (CxoCandIcs[best * CxoCandW + 1 + i].Rank = cxrExact)
       and not CxoCandIcs[best * CxoCandW + 1 + i].RefBind then CxoConvKind[i] := cxcIdentity;
    CxoConvDecl[i] := CxoCandIcs[best * CxoCandW + 1 + i].UserDecl;
  end;
  Result := decls[best];
end;
