{ ============================================================================
  cxx_parse_decl.inc -- the C++17 parser, part 3: declarations, classes,
  enums, namespaces, templates; the translation unit; the --cxx17-ast dump.
  See cxx_parse.inc.
  ============================================================================ }

var
  CpExternC: Integer;       { > 0 inside extern "C" }
  CpLastDecl: Integer;      { the entity the latest declarator declared or redeclared }
  CpLastSpecOf: Integer;    { a class head named a template-id: the primary template, else -1 }
  CpLastSpecArgs: Integer;
  CpTopAsserts: Integer;    { static_asserts outside functions: a cnkCompound collecting them }
  CpTopAssertLast: Integer;

function CpParseDeclaration: Integer; forward;
function CpStartsTypeAfterColon: Boolean; forward;
function CpLookupTag(const name: AnsiString): Integer; forward;

{ ---------------------------------------------------------------- initializers }

{ after a declarator: `= e`, `= {..}`, `(args)`, `{args}`; -1 none }
function CpParseInitializer(d: Integer; var style: Int64): Integer;
var n: Integer;
begin
  Result := -1;
  style := 0;
  if CpIs('=') then
  begin
    CpNext;
    style := 1;
    if CpIs('{') then Result := CpParseBraced else Result := CpParseAssignExpr;
  end
  else if CpIs('(') then
  begin
    style := 2;
    n := CtNode(cnkInitList, CpP);
    CpNext;
    CpParseArgs(n, ')');
    Result := n;
  end
  else if CpIs('{') then
  begin
    style := 3;
    Result := CpParseBraced;
  end;
end;

{ ---------------------------------------------------------------- declaring }

function CpFuncFlagsFrom(const sp: TCpSpec): Int64;
begin
  Result := 0;
  if (sp.Store and cpsStatic) <> 0 then Result := Result or cdfStatic;
  if (sp.Store and cpsExtern) <> 0 then Result := Result or cdfExtern or cdfWasExtern;
  if (sp.Store and cpsInline) <> 0 then Result := Result or cdfInline;
  if (sp.Store and cpsConstexpr) <> 0 then Result := Result or cdfConstexpr or cdfInline;
  if (sp.Store and cpsVirtual) <> 0 then Result := Result or cdfVirtual;
  if (sp.Store and cpsExplicit) <> 0 then Result := Result or cdfExplicit;
  if (sp.Store and cpsFriend) <> 0 then Result := Result or cdfFriend;
  if (sp.Store and cpsMutable) <> 0 then Result := Result or cdfMutable;
  if (sp.Store and cpsNoUnique) <> 0 then Result := Result or cdfNoUnique;
  if (sp.Store and cpsThreadLocal) <> 0 then Result := Result or cdfThreadLocal;
  if CpExternC > 0 then Result := Result or cdfExternC;
end;

{ the class a scope belongs to, -1 }
function CpClassOfScope(sc: Integer): Integer;
begin
  Result := -1;
  if (sc >= 0) and (CtSKind[sc] = cskClass) then Result := CtSOwner[sc];
end;

{ declare (or find the earlier declaration of) what a declarator names }
function CpSameRedeclType(a, b: Integer): Boolean; forward;
function CpSameRedeclArg(a, b: Integer): Boolean; forward;
function CpSameRedeclParams(a, b: Integer): Boolean; forward;

{ function type t without its noexcept: no two functions differ in that
  alone. gcc's tsystem.h says `extern void *malloc (size_t);` after glibc's
  `... __THROW`, and every call was ambiguous }
function CpLessNoexcept(t: Integer): Integer;
begin
  Result := t;
  if (t >= 0) and (CtTKind[t] = ctkFunc) and ((CtTFlags[t] and ctfNoexcept) <> 0) and (CtTN[t] = 0) then
    Result := CtTyFunc(CtTSub[t], CtTList[t], CtTFlags[t] and not ctfNoexcept, CtTCv[t], CtTRefQ[t]);
end;

{ parameter defaults of scope old carried to the same positions of scope
  nw, where nw gives none }
procedure CpCarryDefaults(old, nw: Integer);
var m, k: Integer;
begin
  m := CtSFirst[old];
  k := CtSFirst[nw];
  while (m >= 0) and (k >= 0) do
  begin
    while (m >= 0) and (CtDKind[m] <> cdkParam) do m := CtDNextInScope[m];
    while (k >= 0) and (CtDKind[k] <> cdkParam) do k := CtDNextInScope[k];
    if (m < 0) or (k < 0) then Exit;
    if (CtDBody[k] < 0) and (CtDBody[m] >= 0) then CtDBody[k] := CtDBody[m];
    m := CtDNextInScope[m];
    k := CtDNextInScope[k];
  end;
end;

function CpDeclare(const sp: TCpSpec; const nm: TCpName; ty: Integer): Integer;
var sc, kind, d, cls, ts: Integer; flags: Int64; ownTmpl: Boolean;
begin
  if nm.Scope >= 0 then sc := nm.Scope else sc := CpScope;
  flags := CpFuncFlagsFrom(sp);
  if (sp.Store and cpsTypedef) <> 0 then kind := cdkTypedef
  else if CtTKind[ty] = ctkFunc then kind := cdkFunc
  else if (CtSKind[sc] = cskClass) and ((sp.Store and cpsStatic) = 0) then kind := cdkField
  else kind := cdkVar;
  { `int C::n = 0;` defines the static member declared in the class }
  if (nm.Scope >= 0) and (kind = cdkField) then kind := cdkVar;
  { friends: a friend function is a member of the enclosing namespace }
  if ((flags and cdfFriend) <> 0) and (kind = cdkFunc) and (nm.Scope < 0) then
  begin
    sc := CpScope;
    while (sc >= 0) and (CtSKind[sc] <> cskNamespace) do sc := CtSParent[sc];
  end;
  cls := CpClassOfScope(sc);
  if kind = cdkFunc then
  begin
    if (cls >= 0) and (nm.Ident = CtDName[cls]) then flags := flags or cdfCtor;
    { a constructor template: `template<class U> C(U)` lives in the
      template's scope inside the class }
    if (cls < 0) and (CpEnclosingClass(sc) >= 0) and (nm.Ident = CtDName[CpEnclosingClass(sc)]) then
      flags := flags or cdfCtor;
    if nm.IsDtor then flags := flags or cdfDtor;
    if nm.IsConv then flags := flags or cdfConv;
    if nm.IsOp then flags := flags or cdfOperator;
    { a class's allocation and deallocation functions are static members
      even when not declared so ([class.free]/1, /3): called with `this`
      the pointer argument was garbage (llvm's TrieRawHashMap) }
    if nm.IsOp and (cls >= 0) and ((nm.Ident = 'operator new') or (nm.Ident = 'operator delete') or
       (nm.Ident = 'operator new[]') or (nm.Ident = 'operator delete[]')) then
      flags := flags or cdfStatic;
  end;
  { a specialization: unnamed for lookup (the primary stays visible),
    chained to its template }
  if nm.SpecOf >= 0 then
  begin
    d := CtDecl(kind, sc, '', nm.Tok);
    CtDName[d] := nm.Ident;
    CtDType[d] := ty;
    CtDFlags[d] := flags or cdfNoLookup;
    CtDPattern[d] := nm.SpecOf;
    CtDTArgs[d] := nm.SpecArgs;
    CpChainSpec(nm.SpecOf, d);
    if cls >= 0 then CtDAccess[d] := CpAccess;
    CpLastDecl := d;
    Result := d;
    Exit;
  end;
  { a redeclaration: same scope, same name, same type (for functions) }
  { a template header before a member of a class that is no template:
    it is the member's own, a member template's definition (below) }
  ownTmpl := False;
  if (CtSKind[CpScope] = cskTemplate) and (CpClassOfScope(sc) >= 0) then
  begin
    ownTmpl := True;
    ts := CtSParent[sc];
    while ts >= 0 do
    begin
      if CtSKind[ts] = cskTemplate then begin ownTmpl := False; Break; end;
      ts := CtSParent[ts];
    end;
  end;
  d := CtLookupHere(sc, nm.Ident);
  while d >= 0 do
  begin
    { a friend function template and a friend function are never one
      entity, whatever their parameter types compare as: basic_json_view's
      `friend operator== (const view &, const view &)` and
      `template <view_mode M> friend operator== (const view &, const
      basic_json_view<BJ, M> &)` were merged into one, and neither
      `v == v` nor a mixed-mode comparison found a viable operator==
      (nlohmann json_view, 6 unit tests) }
    if (kind = cdkFunc) and ((flags and cdfFriend) <> 0) and (CtDKind[d] = cdkFunc) and
       ((CtDFlags[d] and cdfFriend) <> 0) and
       ((CtSKind[CpScope] = cskTemplate) <> (CtDTParams[d] >= 0)) then
    begin
      d := CtDShadow[d];
      Continue;
    end;
    { nor are two friends defined in different class templates, typed by
      each one's own parameters: `friend bool operator== (const D &, const
      D &)` in llvm's StringMapIterBase<D, V> and `(const RefType &, const
      RefType &)` in BinaryStreamRefBase<RefType, S> compare as one type
      (a parameter is its position), and the second took the first's
      place: StringMap's `it == m.end ()` found no operator== in every unit
      that also included BinaryStreamArray.h }
    if (kind = cdkFunc) and ((flags and cdfFriend) <> 0) and (CtDKind[d] = cdkFunc) and
       ((CtDFlags[d] and cdfFriend) <> 0) and CtIsDependent(ty) and (CtDInner[d] >= 0) and
       (CtSParent[CtDInner[d]] >= 0) and (CtSKind[CtSParent[CtDInner[d]]] = cskClass) and
       (CtSParent[CtDInner[d]] <> CpScope) then
    begin
      d := CtDShadow[d];
      Continue;
    end;
    if (CtDKind[d] = kind) and ((kind <> cdkFunc) or CpSameRedeclType(CpLessNoexcept(CtDType[d]), CpLessNoexcept(ty))) then Break;
    { a member function that is not a template cannot be overloaded on its
      return type alone: `typename vec<T, A, vl_embed>::pop_ret_type
      vec<T, A, vl_embed>::pop(void)` defines the class's
      `pop_ret_type pop(void)` however differently the two spell it (gcc's vec.h) }
    { except that explicit specializations of one member template differ in
      their return type alone: `template <> int J::get () const` and
      `template <> double J::get () const` were one function, the second
      body defined the first and get<double> was never emitted }
    { ...and a non-template member never takes a member template's out-of-
      line definition, its parameters the same: clang CallEvent's
      `CallEventRef<> cloneWithState (ProgramStateRef) const` took the body of
      `template <typename T> CallEventRef<T> CallEvent::cloneWithState
      (ProgramStateRef) const`, its T unbound (StaticAnalyzer checkers) }
    if (kind = cdkFunc) and (CtDKind[d] = cdkFunc) and (CpClassOfScope(sc) >= 0) and
       not (ownTmpl and (CtDPattern[d] < 0)) and
       { nor are conversion functions, which differ in that alone: clang
         SemaDiagnosticBuilder's operator ExprResult, StmtResult, TypeResult,
         DeclResult and MemInitResult (all ActionResult<...>) were one, and
         `return Diag (...)` made an ExprResult of a MemInitResult (Sema) }
       ((CtDFlags[d] and cdfConv) = 0) and
       CpSameRedeclParams(CtDType[d], ty) and
       not ((CtDPattern[d] >= 0) and (CtDKind[CtDPattern[d]] = cdkTemplate) and
            (CtSKind[CpScope] = cskTemplate)) then Break;
    if (CtDKind[d] = cdkVar) and (kind = cdkVar) then Break;
    { `template<class C> template<class V> Os<C> &Os<C>::ins(V) {...}`
      defines the member template declared in the class: the body goes to
      its pattern, not to a new non-template `ins` beside it }
    if (kind = cdkFunc) and (nm.Scope >= 0) and (CtSKind[CpScope] = cskTemplate) and
       (CtDKind[d] = cdkTemplate) and (CtDPattern[d] >= 0) and (CtDKind[CtDPattern[d]] = cdkFunc) and
       CpSameRedeclType(CtDType[CtDPattern[d]], ty) then
    begin
      d := CtDPattern[d];
      Break;
    end;
    d := CtDShadow[d];
  end;
  if (d >= 0) and (nm.Ident <> '') and (kind <> cdkField) then
  begin
    { `friend const L *R::get () const;` names R's member: it grants L's
      access to it and leaves it a member. Marked a friend, R::get lost
      its `this` and its class's names (llvm TableGen RecTy::getListTy's
      ListTy "not declared", befriended by ListRecTy) }
    if ((flags and cdfFriend) <> 0) and (nm.Scope >= 0) and (CpClassOfScope(sc) >= 0) then
      flags := flags and not cdfFriend;
    CtDFlags[d] := CtDFlags[d] or (flags and not (cdfExtern));
    if (CtDKind[d] = cdkVar) and (CtTKind[CtDType[d]] = ctkArray) and (CtTN[CtDType[d]] < 0) then
      CtDType[d] := ty;   { int a[]; then int a[3]; }
    CpLastDecl := d;
    Result := d;
    Exit;
  end;
  d := CtDecl(kind, sc, nm.Ident, nm.Tok);
  CtDType[d] := ty;
  CtDFlags[d] := flags;
  if cls >= 0 then CtDAccess[d] := CpAccess;
  CpLastDecl := d;
  Result := d;
end;

{ a redeclaration's type against the first one's. Equal types are one
  interned type, except that inside a class template `O` (the injected
  name, an argument list of -1) is what out of line is written `O<C>`:
  `O &put(C);` and `template<class C> O<C> &O<C>::put(C)` are one member. }
function CpOwnMemberType1(t: Integer): Integer; forward;

{ `typename C<T>::name` written out of line, where name is a typedef of
  the class template C itself: the typedef's type, as the in-class
  declaration spelled it (char_traits<_CharT>::copy's return type) }
function CpOwnMemberType(t: Integer): Integer;
var c, m, guard: Integer;
begin
  { through typedefs naming typedefs (basic_string's size_type is
    _Alloc_traits::size_type), on both sides alike }
  Result := t;
  guard := 0;
  repeat
    t := Result;
    Result := CpOwnMemberType1(t);
    Inc(guard);
  until (Result = t) or (guard > 16);
end;

{ Q::name with Q a specialization of non-dependent arguments: the member
  type sema resolves (looked up through Q's bases, substituted); t itself
  otherwise }
function CpConcreteMemberType(t: Integer): Integer;
var q, r: Integer;
begin
  Result := t;
  if (t < 0) or (CtTKind[t] <> ctkDependent) or (CtTList[t] >= 0) then Exit;
  q := CtTSub[t];
  if (q < 0) or (CtTKind[q] <> ctkSpecial) or (CtTList[q] < 0) or CxtArgsDependent(CtTList[q]) then Exit;
  r := CxsResolveTQuiet(t);
  if (r >= 0) and (CtTKind[r] <> ctkDependent) then Result := r;
end;

function CpOwnMemberType1(t: Integer): Integer;
var c, m: Integer;
begin
  Result := t;
  if (t < 0) or (CtTKind[t] <> ctkDependent) or (CtTList[t] >= 0) or (CtTSub[t] < 0) then Exit;
  if not (CtTKind[CtTSub[t]] in [ctkSpecial, ctkClass]) then Exit;
  c := CtTDecl[CtTSub[t]];
  if (c >= 0) and (CtDKind[c] = cdkTemplate) then c := CtDPattern[c];
  if (c < 0) or (CtDInner[c] < 0) then Exit;
  m := CtLookupHere(CtDInner[c], CtTName[t]);
  if (m >= 0) and (CtDKind[m] = cdkTypedef) and (CtDType[m] >= 0) then
    Result := CtTyCv(CtDType[m], CtTCv[t]);
end;

{ is l the argument list X<P1, P2, ...> of template tm's own parameters
  (each argument names the parameter at its position) }
function CpIsOwnArgs(tm, l: Integer): Boolean;
var i, a, p, ps, m, k: Integer;
begin
  Result := True;
  if (tm < 0) or (CtDKind[tm] <> cdkTemplate) then Exit;
  ps := CtDTParams[tm];
  { inside the class body the list is not set yet: the parameter scope's }
  if (ps < 0) and (CtDInner[tm] >= 0) then
  begin
    k := 0;
    m := CtSFirst[CtDInner[tm]];
    while m >= 0 do
    begin
      if (CtDKind[m] = cdkTTypeParm) or (CtDKind[m] = cdkTValueParm) or (CtDKind[m] = cdkTTmplParm) then Inc(k);
      m := CtDNextInScope[m];
    end;
    ps := CtList(k);
    k := 0;
    m := CtSFirst[CtDInner[tm]];
    while m >= 0 do
    begin
      if (CtDKind[m] = cdkTTypeParm) or (CtDKind[m] = cdkTValueParm) or (CtDKind[m] = cdkTTmplParm) then
      begin
        CtListSet(ps, k, m);
        Inc(k);
      end;
      m := CtDNextInScope[m];
    end;
  end;
  if ps < 0 then Exit;
  if CtListLen(ps) <> CtListLen(l) then begin Result := False; Exit; end;
  for i := 0 to CtListLen(l) - 1 do
  begin
    a := CtListAt(l, i);
    p := CtListAt(ps, i);
    if CtAKind[a] <> 1 then Continue;   { a value or template argument: not told apart here }
    if (CtAType[a] < 0) or (CtTKind[CtAType[a]] <> ctkTParam) or (CtTCv[CtAType[a]] <> 0) or
       (CtDDepth[CtTDecl[CtAType[a]]] <> CtDDepth[p]) or (CtDIndex[CtTDecl[CtAType[a]]] <> CtDIndex[p]) then
    begin
      Result := False;
      Exit;
    end;
  end;
end;

{ two expressions spelled alike (a value template argument in two
  declarations): the same node kinds, names, operators and literals, the
  same types and template arguments, all the way down. Template
  parameters are compared by name, so a redeclaration that renames them
  is not recognised here (it stays a declaration of its own). }
function CpSameExpr(a, b, depth: Integer): Boolean;
var x, y: Integer;
begin
  Result := a = b;
  if Result then Exit;
  if (a < 0) or (b < 0) or (depth > 64) then Exit;
  if (CtNKind[a] <> CtNKind[b]) or (CtNStr[a] <> CtNStr[b]) or (CtNOp[a] <> CtNOp[b]) or
     (CtNIVal[a] <> CtNIVal[b]) or (CtNQual[a] <> CtNQual[b]) then Exit;
  if not CpSameRedeclType(CtNType[a], CtNType[b]) or not CpSameRedeclType(CtNType2[a], CtNType2[b]) then Exit;
  if not CpSameExpr(CtNA[a], CtNA[b], depth + 1) or not CpSameExpr(CtNB[a], CtNB[b], depth + 1) or
     not CpSameExpr(CtNC[a], CtNC[b], depth + 1) then Exit;
  x := CtNKid[a]; y := CtNKid[b];
  while (x >= 0) and (y >= 0) do begin
    if not CpSameExpr(x, y, depth + 1) then Exit;
    x := CtNNext[x]; y := CtNNext[y];
  end;
  if (x >= 0) or (y >= 0) then Exit;
  if (CtNTArgs[a] >= 0) <> (CtNTArgs[b] >= 0) then Exit;
  if CtNTArgs[a] >= 0 then begin
    if CtListLen(CtNTArgs[a]) <> CtListLen(CtNTArgs[b]) then Exit;
    for x := 0 to CtListLen(CtNTArgs[a]) - 1 do
      if not CpSameRedeclArg(CtListAt(CtNTArgs[a], x), CtListAt(CtNTArgs[b], x)) then Exit;
  end;
  Result := True;
end;

{ two template arguments alike: types as redeclarations compare them,
  values by their literal value or else by their spelling }
function CpSameRedeclArg(a, b: Integer): Boolean;
begin
  Result := False;
  if CtAKind[a] <> CtAKind[b] then Exit;
  case CtAKind[a] of
    1: Result := CpSameRedeclType(CtAType[a], CtAType[b]);
    2: if (CtANode[a] < 0) or (CtANode[b] < 0) then Result := CtAVal[a] = CtAVal[b]
       else Result := CpSameExpr(CtANode[a], CtANode[b], 0);
  else
    Result := True;   { a template or a pack: not told apart here }
  end;
end;

{ a template-id sp written against a class instance cl of the same
  template: its written arguments are the instance's first ones (the rest
  are defaults). gcc's auto-profile.cc: the class declared
  find_icall_target_map (gcall *, icall_target_map *) with the typedef's
  std::map<unsigned, gcov_type> already an instance, the out-of-line
  definition still the template-id }
function CpSpecialIsInstance(sp, cl: Integer): Boolean;
var c, i, la, lb: Integer;
begin
  Result := False;
  if (CtTKind[sp] <> ctkSpecial) or (CtTKind[cl] <> ctkClass) then Exit;
  c := CtTDecl[cl];
  { an explicit specialization (`template<> struct char_traits<char>`,
    jsoncpp's String spelled out against the class's resolved one): the
    class whose scope sema gives the template-id }
  if (c >= 0) and ((CtDFlags[c] and cdfInstantiated) = 0) and (CtDInner[c] >= 0) and
     (CtDName[c] = CtDName[CtTDecl[sp]]) and Assigned(CpSpecScopeHook) and (CtTList[sp] >= 0) and not CpArgsDependent(CtTList[sp]) then
  begin
    Result := CpSpecScopeHook(CtTDecl[sp], CtTList[sp]) = CtDInner[c];
    Exit;
  end;
  if (c < 0) or ((CtDFlags[c] and cdfInstantiated) = 0) or (CtDPattern[c] <> CtTDecl[sp]) then Exit;
  la := CtTList[sp]; lb := CtDTArgs[c];
  if (la < 0) or (lb < 0) or (CtListLen(la) > CtListLen(lb)) then Exit;
  for i := 0 to CtListLen(la) - 1 do
    if not CpSameRedeclArg(CtListAt(la, i), CtListAt(lb, i)) then
      Exit;
  Result := True;
end;

{ two expressions written alike ([temp.over.link]/5, equivalent): the
  same tree of operators, names and literals, types compared as
  redeclaration types }
function CpSameExprShape(x, y, depth: Integer): Boolean;
var kx, ky: Integer;
begin
  Result := x = y;
  if Result then Exit;
  if (x < 0) or (y < 0) or (depth > 200) then Exit;
  if (CtNKind[x] <> CtNKind[y]) or (CtNOp[x] <> CtNOp[y]) or (CtNStr[x] <> CtNStr[y]) or
     (CtNIVal[x] <> CtNIVal[y]) then Exit;
  if ((CtNType2[x] >= 0) or (CtNType2[y] >= 0)) and not CpSameRedeclType(CtNType2[x], CtNType2[y]) then Exit;
  if (CtNKind[x] = cnkCast) and not CpSameRedeclType(CtNType[x], CtNType[y]) then Exit;
  if not (CpSameExprShape(CtNA[x], CtNA[y], depth + 1) and CpSameExprShape(CtNB[x], CtNB[y], depth + 1) and
          CpSameExprShape(CtNC[x], CtNC[y], depth + 1)) then Exit;
  kx := CtNKid[x]; ky := CtNKid[y];
  while (kx >= 0) and (ky >= 0) do
  begin
    if not CpSameExprShape(kx, ky, depth + 1) then Exit;
    kx := CtNNext[kx]; ky := CtNNext[ky];
  end;
  Result := (kx < 0) and (ky < 0);
end;

{ template tm's argument lists: short (the shorter, as written) and
  long, the same once the short one takes the parameters' defaults that
  name no parameter }
function CpSameWithDefaults(tm, short, long: Integer): Boolean;
var i, ps, p, a, d: Integer;
begin
  Result := False;
  if (tm < 0) or (CtDKind[tm] <> cdkTemplate) then Exit;
  ps := CtDTParams[tm];
  if (ps < 0) or (CtListLen(short) >= CtListLen(long)) or (CtListLen(long) > CtListLen(ps)) then Exit;
  for i := 0 to CtListLen(short) - 1 do
    if not CpSameRedeclArg(CtListAt(short, i), CtListAt(long, i)) then Exit;
  for i := CtListLen(short) to CtListLen(long) - 1 do begin
    p := CtListAt(ps, i);
    a := CtListAt(long, i);
    if (p < 0) or (CtDKind[p] <> cdkTTypeParm) or ((CtDFlags[p] and cdfPack) <> 0) then Exit;
    if (a < 0) or (CtAKind[a] <> 1) then Exit;
    if CtDType[p] >= 0 then d := CtDType[p] else d := CtDBody[p];
    if (d < 0) or CtIsDependent(d) then Exit;
    if not CpSameRedeclType(CtAType[a], d) then Exit;
  end;
  Result := True;
end;

function CpSameRedeclType0(a, b: Integer): Boolean;
var i, la, lb: Integer;
begin
  Result := a = b;
  if Result or (a < 0) or (b < 0) then Exit;
  if (CtTCv[a] = CtTCv[b]) and (CpSpecialIsInstance(a, b) or CpSpecialIsInstance(b, a)) then begin
    Result := True; Exit;
  end;
  if (CtTKind[a] <> CtTKind[b]) or (CtTKind[a] = ctkDependent) then
  begin
    a := CpOwnMemberType(a); b := CpOwnMemberType(b);
    Result := a = b;
    if Result then Exit;
    { `typename B<X>::value_type` with B<X> concrete, the typedef in a base
      of B's pattern (gcc's nofree_ptr_hash<T> : pointer_hash<T>), against
      the spelled-out type of an out-of-line definition: genrecog's
      `static hashval_t hash (const value_type &)` and its
      `test_pattern_hasher::hash (merge_state_info *const &)` }
    if (CtTKind[a] = ctkDependent) <> (CtTKind[b] = ctkDependent) then
    begin
      if CtTKind[a] = ctkDependent then a := CpConcreteMemberType(a) else b := CpConcreteMemberType(b);
      Result := a = b;
      if Result then Exit;
    end;
  end;
  if (CtTKind[a] <> CtTKind[b]) or (CtTCv[a] <> CtTCv[b]) then Exit;
  case CtTKind[a] of
    { `A &&...a` in vector::emplace_back's declaration and its
      out-of-line definition in vector.tcc }
    ctkPtr, ctkLRef, ctkRRef, ctkPack: Result := CpSameRedeclType(CtTSub[a], CtTSub[b]);
    ctkArray: Result := (CtTN[a] = CtTN[b]) and CpSameRedeclType(CtTSub[a], CtTSub[b]);
    { `bool (R::*P) (MemInst *, const SCEV *)` with MemInst a member
      template's parameter, in the class and out of line: unmatched, the
      definition was a function of its own, analysed with MemInst unbound
      (llvm LoopIdiomRecognize::processLoopMemIntrinsic, "a dependent name
      outside a template instantiation" in dyn_cast) }
    ctkMemPtr: Result := CpSameRedeclType(CtTSub[a], CtTSub[b]) and CpSameRedeclType(CtTSub2[a], CtTSub2[b]);
    ctkSpecial:
      begin
        if CtTDecl[a] <> CtTDecl[b] then Exit;
        la := CtTList[a]; lb := CtTList[b];
        if la = lb then begin Result := True; Exit; end;
        { the injected class name is X<its own parameters> only: not the
          deque iterator's _Deque_iterator<T, R2, P2> of a friend template }
        if la < 0 then begin Result := CpIsOwnArgs(CtTDecl[a], lb); Exit; end;
        if lb < 0 then begin Result := CpIsOwnArgs(CtTDecl[b], la); Exit; end;
        if CtListLen(la) <> CtListLen(lb) then begin
          { `T<>` against `T<D>`, D the parameter's default as written:
            llvm Interpreter.h's typedef of generic_gep_type_iterator<
            User::const_op_iterator> (the template only declared) and
            GetElementPtrTypeIterator.h's generic_gep_type_iterator<>.
            Unmatched, executeGEPOperation's definition was a second
            overload and the call was ambiguous }
          Result := CpSameWithDefaults(CtTDecl[a], la, lb) or CpSameWithDefaults(CtTDecl[a], lb, la);
          Exit;
        end;
        for i := 0 to CtListLen(la) - 1 do
          if not CpSameRedeclArg(CtListAt(la, i), CtListAt(lb, i)) then Exit;
        Result := True;
      end;
    ctkDependent:
      { `typename if_lossless<T, C, bool>::type` in the class and out of
        line (poly_int::is_constant (T *)): the same name in the same
        qualifier, member template parameters told apart by position }
      Result := (CtTName[a] = CtTName[b]) and (CtTList[a] < 0) and (CtTList[b] < 0) and
                CpSameRedeclType(CtTSub[a], CtTSub[b]);
    ctkDecltype:
      { `auto lookup (C compare) -> decltype (compare (m_root))` in the
        class and out of line (gcc splay-tree-utils) }
      Result := CpSameExprShape(CtTN[a], CtTN[b], 0);
    ctkTParam:
      { the class's own parameter and the out-of-line definition's }
      Result := (CtDDepth[CtTDecl[a]] = CtDDepth[CtTDecl[b]]) and
                (CtDIndex[CtTDecl[a]] = CtDIndex[CtTDecl[b]]);
    ctkFunc:
      begin
        if (CtTFlags[a] <> CtTFlags[b]) or (CtTRefQ[a] <> CtTRefQ[b]) then Exit;
        if not CpSameRedeclType(CtTSub[a], CtTSub[b]) then Exit;
        if CtListLen(CtTList[a]) <> CtListLen(CtTList[b]) then Exit;
        for i := 0 to CtListLen(CtTList[a]) - 1 do
          if not CpSameRedeclType(CtListAt(CtTList[a], i), CtListAt(CtTList[b], i)) then Exit;
        Result := True;
      end;
  end;
end;

{ an alias template's specialization with concrete arguments is the type
  it denotes: jsoncpp's `const String &` (basic_string<char, traits,
  Allocator<char>>, Allocator an alias of conditional<...>::type) in an
  out-of-line definition, against the class's declaration whose type
  sema had made the basic_string instance. Not matched, the definition
  was a second operator[] and every call was ambiguous.
  Only when the types as written differ, and only against a class (the
  instance sema made): substituting is instantiating, and at parse time that
  can be too early. gcc's splay-tree-utils `default_splay_tree<N>` (an alias
  of rooted_splay_tree<default_splay_tree_accessors<N>>), resolved for every
  redeclaration compared, was instantiated before its accessors' decltype
  could be, and the cached instance had int members: rtl-ssa's insn_info
  came out with int pointer_mux fields and a pxx-built cc1plus crashed in
  fwprop1 at -O1. }
function CpSameRedeclType(a, b: Integer): Boolean;
var x, y: Integer;
begin
  Result := CpSameRedeclType0(a, b);
  if Result or (a < 0) or (b < 0) or not Assigned(CpAliasTypeHook) then Exit;
  { an alias template-id against the class instance it names, compared by
    the target's arguments (no instantiation): llvm's Status (const Twine &,
    UniqueID, llvm::sys::TimePoint<>, ...) declared in the class, whose
    parameter sema had made the time_point instance, and defined as
    Status::Status (..., sys::TimePoint<> MTime, ...): not matched, it was a
    second constructor and `Status (...)` was ambiguous
    (VirtualFileSystem.cpp:75) }
  if Assigned(CpAliasIsInstanceHook) and (CtTCv[a] = CtTCv[b]) then
  begin
    if (CtTKind[CtUnqual(b)] = ctkClass) and (CtTKind[CtUnqual(a)] = ctkSpecial) and CpAliasIsInstanceHook(a, b) then
    begin Result := True; Exit; end;
    if (CtTKind[CtUnqual(a)] = ctkClass) and (CtTKind[CtUnqual(b)] = ctkSpecial) and CpAliasIsInstanceHook(b, a) then
    begin Result := True; Exit; end;
  end;
  { a member alias inherited from a base template instance against the
    template-id it aliases: llvm CommandLine.h's parser<unsigned>
    printOptionDiff (..., OptVal Default, ...), OptVal basic_parser<DataType>'s
    `using OptVal = OptionValue<DataType>`, defined in CommandLine.cpp with
    OptionValue<T> D. Not matched, the definition was a second
    printOptionDiff and OptionDiffPrinter's call was ambiguous }
  if Assigned(CpMemberAliasHook) and (CtTCv[a] = CtTCv[b]) then
  begin
    x := CpMemberAliasHook(a);
    y := CpMemberAliasHook(b);
    if (x >= 0) or (y >= 0) then
    begin
      if x < 0 then x := CtUnqual(a);
      if y < 0 then y := CtUnqual(b);
      if CpSameRedeclType0(x, y) then begin Result := True; Exit; end;
    end;
  end;
  { two template-ids, one written through an alias template of the other
    (`DomTreeBase<BlockT>` for DominatorTreeBase<BlockT, false>): llvm
    GenericLoopInfoImpl.h's out-of-class LoopInfoBase::analyze, declared
    with the class template's name. Not matched, it was a second analyze
    and `LI.analyze (DT)` was ambiguous (LoopInfoTest.cpp) }
  if Assigned(CpAliasIdHook) and (CtTKind[CtUnqual(a)] = ctkSpecial) and (CtTKind[CtUnqual(b)] = ctkSpecial) then
  begin
    x := CpAliasIdHook(a);
    y := CpAliasIdHook(b);
    if (x >= 0) or (y >= 0) then
    begin
      if x < 0 then x := a;
      if y < 0 then y := b;
      if CpSameRedeclType0(x, y) then begin Result := True; Exit; end;
    end;
  end;
  x := -1; y := -1;
  if CtTKind[CtUnqual(b)] = ctkClass then x := CpAliasTypeHook(a);
  if CtTKind[CtUnqual(a)] = ctkClass then y := CpAliasTypeHook(b);
  if (x < 0) and (y < 0) then Exit;
  if x < 0 then x := a;
  if y < 0 then y := b;
  Result := CpSameRedeclType0(x, y);
end;

{ two function types alike but for their return types }
function CpSameRedeclParams(a, b: Integer): Boolean;
var i: Integer;
begin
  Result := False;
  if (a < 0) or (b < 0) or (CtTKind[a] <> ctkFunc) or (CtTKind[b] <> ctkFunc) then Exit;
  if ((CtTFlags[a] or ctfNoexcept) <> (CtTFlags[b] or ctfNoexcept)) or (CtTRefQ[a] <> CtTRefQ[b]) or (CtTCv[a] <> CtTCv[b]) then Exit;
  if CtListLen(CtTList[a]) <> CtListLen(CtTList[b]) then Exit;
  for i := 0 to CtListLen(CtTList[a]) - 1 do
    if not CpSameRedeclType(CtListAt(CtTList[a], i), CtListAt(CtTList[b], i)) then Exit;
  Result := True;
end;

{ skip a member function body (and a ctor's mem-initializers) to parse it
  once the class is complete }
procedure CpDeferBody(d: Integer);
var depth: Integer; prev: AnsiString;
begin
  if CpDeferN >= Length(CpDeferTok) then
  begin
    SetLength(CpDeferTok, CpDeferN * 2 + 32);
    SetLength(CpDeferDecl, CpDeferN * 2 + 32);
    SetLength(CpDeferScope, CpDeferN * 2 + 32);
    SetLength(CpDeferTDepth, CpDeferN * 2 + 32);
  end;
  CpDeferTok[CpDeferN] := CpP;
  CpDeferDecl[CpDeferN] := d;
  CpDeferScope[CpDeferN] := CpScope;
  CpDeferTDepth[CpDeferN] := CpTDepth;
  Inc(CpDeferN);
  CpAccept('try');
  if CpIs(':') then
  begin
    { mem-initializers: a `{` right after `)` or `}` at depth 0 is the body }
    CpNext;
    depth := 0;
    prev := ':';
    while True do
    begin
      if CpKind = CXK_EOF then CpError('unterminated constructor');
      if (depth = 0) and CpIs('{') and ((prev = ')') or (prev = '}')) then Break;
      if CpIs('(') or CpIs('{') or CpIs('[') then
      begin
        { the group's closer (the raw token before the cursor may be a mark) }
        if CpIs('(') then prev := ')' else if CpIs('{') then prev := '}' else prev := ']';
        CpSkipGroup;
        if CpKind = CXK_EOF then Break;
        Continue;
      end;
      { a pack expansion `B<Ts>(ts)...` before the body keeps the closer }
      if not (CpIs('...') and ((prev = ')') or (prev = '}'))) then prev := CpTok;
      CpNext;
    end;
  end;
  CpSkipGroup;
  while CpIs('catch') do
  begin
    CpNext;
    CpSkipGroup;
    CpSkipGroup;
  end;
end;

{ the base of class c named nm (a class, or a template's instance), when
  c's own name differs: -1 otherwise }
function CpMemInitBase(c: Integer; const nm: AnsiString): Integer;
var i, t: Integer;
begin
  Result := -1;
  if (c < 0) or ((CtDKind[c] <> cdkClass) and (CtDKind[c] <> cdkUnion)) or (CtDName[c] = nm) then Exit;
  for i := 0 to CtListLen(CtDBases[c]) - 1 do
  begin
    t := CtUnqual(CtBType[CtListAt(CtDBases[c], i)]);
    if t < 0 then Continue;
    if (CtTKind[t] = ctkClass) and (CtTDecl[t] >= 0) and (CtDName[CtTDecl[t]] = nm) then
    begin
      Result := t;
      Exit;
    end;
  end;
end;

procedure CpParseFuncBody(d: Integer);
var saveLast,
    saveScope, body, inits, lastI, mi, last, tryN, h, ms: Integer; s: AnsiString;
begin
  saveScope := CpScope;
  saveLast := CpLastDecl;
  if CtDInner[d] >= 0 then CpScope := CtDInner[d];
  tryN := -1;
  if CpIs('try') then
  begin
    CpNext;
    tryN := CtNode(cnkTry, CpP);
    CtNIVal[tryN] := 1;   { a function try block }
  end;
  inits := -1;
  if CpIs(':') then
  begin
    CpNext;
    inits := CtNode(cnkCompound, CpP);
    lastI := -1;
    repeat
      mi := CtNode(cnkMemInit, CpP);
      { a name only a using-declaration declares here is the base itself
        (using B::B; D(...) : B(...)): a base's member cannot be
        mem-initialized }
      h := -1;
      if CpIsIdent and ((CpPeek(1) = '(') or (CpPeek(1) = '{')) then h := CpLookup(CpTok);
      { `FlatTuple::FlatTupleBase (...)`: a base's injected class name
        through the class's own (googletest's FlatTuple) }
      { (a constructor template's scope is its template's: the class is
        the one above, googletest 1.15's `template <typename... Args>
        explicit FlatTuple(FlatTupleConstructTag, Args&&...)`) }
      ms := CtDScope[d];
      if (ms >= 0) and (CtSKind[ms] = cskTemplate) then ms := CtSParent[ms];
      if (h < 0) and CpIsIdent and (CpPeek(1) = '::') and (CpPeekKind(2) = CpPeekKind(0)) and
         ((CpPeek(3) = '(') or (CpPeek(3) = '{')) and (ms >= 0) and (CtSKind[ms] = cskClass) and (CtSOwner[ms] >= 0) then
      begin
        { (the name may look up as the base instance's injected class name,
          `G::base (p)` in a class derived from base<G, int *>: its
          template all the same. llvm IteratorTest's local
          `InputIterator (int *It) : InputIterator::iterator_adaptor_base (It)`
          was "a mem-initializer names a non-class") }
        h := CpLookup(CpPeek(2));
        if (h >= 0) and (CpTemplateOf(h) >= 0) then h := CpBaseOfTemplate(CtSOwner[ms], CpTemplateOf(h))
        else h := -1;
        if h >= 0 then
        begin
          CtNType2[mi] := h;
          CpNext; CpNext; CpNext;
          h := -2;
        end;
      end;
      { `D (...) : B (...)` with B a base specialization's template: the
        injected class name of that base (llvm's
        `template <> class parser<bool> : public basic_parser<bool>` with
        `parser (Option &O) : basic_parser (O) {}`, and
        `BinaryStreamRef::BinaryStreamRef (...) : BinaryStreamRefBase (Stream)`) }
      if (h >= 0) and (CpTemplateOf(h) >= 0) and (ms >= 0) and (CtSKind[ms] = cskClass) and
         (CtSOwner[ms] >= 0) and (CpBaseOfTemplate(CtSOwner[ms], CpTemplateOf(h)) >= 0) then
      begin
        CtNType2[mi] := CpBaseOfTemplate(CtSOwner[ms], CpTemplateOf(h));
        CpNext;
        h := -2;
      end;
      if h = -2 then
      { (not `using std::string_view;` naming a type: that base is the type,
        cmake's cm::static_string_view : string_view(v)) }
      else if (h >= 0) and (CtDKind[h] = cdkUsing) and (CtDTarget[h] >= 0) and (CtDScope[CtDTarget[h]] >= 0) and
         (CtSOwner[CtDScope[CtDTarget[h]]] >= 0) and (CtSKind[CtDScope[CtDTarget[h]]] = cskClass) then
      begin
        CtNType2[mi] := CtTyClass(CtSOwner[CtDScope[CtDTarget[h]]]);
        CpNext;
      end
      else if (h >= 0) and (CpMemInitBase(h, CpTok) >= 0) then
      begin
        { with using B::B in scope, B looks up as the inheriting class
          itself: the base of that name }
        CtNType2[mi] := CpMemInitBase(h, CpTok);
        CpNext;
      end
      else if (h >= 0) and (CtDKind[h] = cdkUsing) and (CtDType[h] >= 0) and (CtTKind[CtDType[h]] = ctkDependent) and
              (CtTSub[CtDType[h]] >= 0) then
      begin
        CtNType2[mi] := CtTSub[CtDType[h]];
        CpNext;
      end
      else if CpIsIdent and ((CpPeek(1) = '(') or (CpPeek(1) = '{')) and not CpDeclIsType(CpLookup(CpTok)) then
      begin
        CtNStr[mi] := CpTok;
        CpNext;
      end
      else
        CtNType2[mi] := CpParseTypeName;
      if CtNType2[mi] < 0 then
      begin
        if CtNStr[mi] = '' then CpError('expected a member or base to initialize');
      end;
      if CpIs('{') then
      begin
        CtNIVal[mi] := 1;
        CpNext;
        CpParseArgs(mi, '}');
      end
      else
      begin
        CpExpect('(');
        CpParseArgs(mi, ')');
      end;
      { `B<Is> (x)...`: one mem-initializer per pack element, expanded
        where the instance's body is cloned (as a list's `e...`) }
      if CpIs('...') then
      begin
        h := CtNode(cnkPackExpand, CpP);
        CtNA[h] := mi;
        mi := h;
        CpNext;
      end;
      CtAddKid(inits, mi, lastI);
    until not CpAccept(',');
  end;
  body := CpParseCompound(False);
  CtNList[body] := inits;
  if tryN >= 0 then
  begin
    CtNB[tryN] := body;
    last := -1;
    while CpIs('catch') do
    begin
      h := CtNode(cnkHandler, CpP);
      CpNext;
      CpExpect('(');
      if CpIs('...') then CpNext
      else
      begin
        mi := CpParseSimpleDecl(False);
        CtNDecl[h] := CtNDecl[CtNKid[mi]];
      end;
      CpExpect(')');
      CtNB[h] := CpParseCompound(True);
      CtAddKid(tryN, h, last);
    end;
    body := CtNode(cnkCompound, CtNTok[tryN]);
    last := -1;
    CtAddKid(body, tryN, last);
    CtNList[body] := inits;
  end;
  s := '';
  CtDBody[d] := body;
  CtDFlags[d] := CtDFlags[d] or cdfDefined;
  CpScope := saveScope;
  CpLastDecl := saveLast;
end;

{ asm("name") after a declarator: the symbol it binds to }
function CpParseAsmLabel: AnsiString;
begin
  Result := '';
  if CpIs('asm') or CpIs('__asm__') or CpIs('__asm') then
  begin
    CpNext;
    CpExpect('(');
    while CpKind = CXK_STR do
    begin
      Result := Result + Copy(CpTok, 2, Length(CpTok) - 2);
      CpNext;
    end;
    CpExpect(')');
  end;
end;

{ a simple declaration: specifiers, then declarators with initializers or a
  function body. asStmt: inside a function (returns a cnkDeclStmt); else
  returns -1 or a cnkDeclStmt the caller may ignore. }
{ a structured binding `auto&& [a, b] = init;`: the whole is a variable
  named `[a,b]` (CpDeclarator); each name becomes `auto&& a = [a,b].#sb0`,
  the i-th data member of it (CxsMember). Unimplemented before: libstdc++'s
  map::emplace, `auto&& [__a, __v] = pair<_Args&...>(__args...)`, said
  `__a` was not declared (gcc cc1plus). }
procedure CpDeclareBindings(var sp: TCpSpec; const whole: TCpName; base: Integer; st: Int64;
                            stmt: Integer; var last: Integer);
var s, part: AnsiString; i, k, bd, id, m, vn: Integer; nm: TCpName;
begin
  s := Copy(whole.Ident, 2, Length(whole.Ident) - 2);
  k := 0;
  part := '';
  for i := 1 to Length(s) + 1 do
    if (i > Length(s)) or (s[i] = ',') then
    begin
      nm := whole;
      nm.Ident := part;
      bd := CpDeclare(sp, nm, CtTyRRef(CtUnqual(base)));
      id := CtNode(cnkName, whole.Tok);
      CtNStr[id] := whole.Ident;
      m := CtNode(cnkMember, whole.Tok);
      CtNA[m] := id;
      CtNStr[m] := '#sb' + CtIntS(k);
      vn := CtNode(cnkVarDecl, whole.Tok);
      CtNDecl[vn] := bd;
      CtNA[vn] := m;
      CtNIVal[vn] := st;
      CtDBody[bd] := m;
      CtAddKid(stmt, vn, last);
      Inc(k);
      part := '';
    end
    else part := part + s[i];
end;

function CpParseSimpleDecl(asStmt: Boolean): Integer;
var sl: Integer;
     sp: TCpSpec; nm: TCpName; base, ty, d, vn, last, ps, w, saveScope, saveAlt: Integer; st: Int64; lbl, tags: AnsiString;
    inClass: Boolean;
begin
  Result := CtNode(cnkDeclStmt, CpP);
  last := -1;
  if CpIs('static_assert') or CpIs('_Static_assert') then
  begin
    vn := CtNode(cnkStaticAssert, CpP);
    CpNext;
    CpExpect('(');
    CtNA[vn] := CpParseAssignExpr;
    if CpAccept(',') then
    begin
      { CpStrLit makes a node and may grow CtNStr: never index the target
        array in the same assignment as a call that can grow it }
      if CpKind = CXK_STR then
      begin
        sl := CpStrLit;
        CtNStr[vn] := CtNStr[sl];
      end;
    end;
    CpExpect(')');
    CpExpect(';');
    CtAddKid(Result, vn, last);
    Exit;
  end;
  if CpIs('using') or CpIs('namespace') or CpIs('template') then
  begin
    CpParseDeclaration;
    Exit;
  end;
  CpParseDeclSpecs(sp);
  { a member, or a member template (its template scope sits in the class) }
  inClass := (CtSKind[CpScope] = cskClass) or (CpEnclosingClass(CpScope) >= 0);
  if (sp.Ty < 0) and not sp.Any and not (CpIs('~') or CpIs('operator') or CpIsIdent or CpIs('::')) then
    CpError('expected a declaration');
  if sp.Ty < 0 then base := CtTBuiltin[ctbVoid]   { constructor, destructor, conversion }
  else base := CtTyCv(sp.Ty, sp.Cv);
  { `struct S { ... };` with no declarator }
  if CpIs(';') then
  begin
    { an anonymous union (or struct) member: an unnamed field holds it, and
      lookup in the class finds its members (CpAnonMemberField) }
    if (sp.Defined >= 0) and (CtSKind[CpScope] = cskClass) and
       ((CtDKind[sp.Defined] = cdkUnion) or (CtDKind[sp.Defined] = cdkClass)) and
       ((CtDFlags[sp.Defined] and cdfAnonymous) <> 0) then
    begin
      d := CtDecl(cdkField, CpScope, '__anon_' + CtIntS(sp.Defined), CpP);
      CtDType[d] := CtTyClass(sp.Defined);
      CtDAccess[d] := CpAccess;
    end
    { an anonymous union at block scope (llvm SHA1::final's
      `union { std::array<uint32_t, 5> HashResult; std::array<uint8_t, 20>
      ReturnResult; };`): an unnamed variable holds it, and each member
      name is a reference to that member, so sizeof and & see the member }
    else if (sp.Defined >= 0) and ((CtSKind[CpScope] = cskBlock) or (CtSKind[CpScope] = cskFunc)) and
            ((CtDKind[sp.Defined] = cdkUnion) or (CtDKind[sp.Defined] = cdkClass)) and
            ((CtDFlags[sp.Defined] and cdfAnonymous) <> 0) and (CtDInner[sp.Defined] >= 0) then
    begin
      nm.Ident := '__anon_' + CtIntS(sp.Defined);
      nm.Scope := -1; nm.Tok := CpP;
      nm.IsOp := False; nm.IsDtor := False; nm.IsConv := False;
      nm.ConvTy := -1; nm.SpecOf := -1; nm.SpecArgs := -1;
      d := CpDeclare(sp, nm, CtTyClass(sp.Defined));
      vn := CtNode(cnkVarDecl, CpP);
      CtNDecl[vn] := d;
      CtAddKid(Result, vn, last);
      w := CtSFirst[CtDInner[sp.Defined]];
      while w >= 0 do
      begin
        if (CtDKind[w] = cdkField) and (CtDName[w] <> '') and (Copy(CtDName[w], 1, 7) <> '__anon_') then
        begin
          nm.Ident := CtDName[w];
          d := CpDeclare(sp, nm, CtTyLRef(CtDType[w]));
          ps := CtNode(cnkName, CpP);
          CtNStr[ps] := '__anon_' + CtIntS(sp.Defined);
          vn := CtNode(cnkMember, CpP);
          CtNA[vn] := ps;
          CtNStr[vn] := CtDName[w];
          ps := vn;
          vn := CtNode(cnkVarDecl, CpP);
          CtNDecl[vn] := d;
          CtNA[vn] := ps;
          CtNIVal[vn] := 1;
          CtAddKid(Result, vn, last);
        end;
        w := CtDNextInScope[w];
      end;
    end;
    CpNext;
    Exit;
  end;
  while True do
  begin
    CpLastParams := -1;
    CpLastAlias := '';
    CpLastAlign := -1;
    CpLastWeak := False;
    CpLastMode := sp.Mode;
    if sp.Mode <> '' then begin base := CpApplyMode(base); sp.Mode := ''; end;
    CpDeclarator(base, nm, ty, False);
    if nm.IsConv and (CtTKind[ty] = ctkFunc) then
      ty := CtTyFunc(nm.ConvTy, CtTList[ty], CtTFlags[ty], CtTCv[ty], CtTRefQ[ty]);
    { `auto f() -> T`: the trailing type already replaced the return }
    lbl := CpParseAsmLabel;
    tags := CpSkipAttributes;
    ty := CpApplyMode(ty);
    ty := CpApplyVec(ty);
    { a constexpr object is const ([dcl.constexpr]/9): `static constexpr
      char c` is a const char to decltype and to overloading, and
      `constexpr auto v = 'b'` deduces const char (CxsInit keeps the
      declared cv). CtTyCv leaves a function or reference as it is }
    if ((sp.Store and cpsConstexpr) <> 0) and ((sp.Store and cpsTypedef) = 0) and (ty >= 0) and
       (CtTKind[ty] <> ctkFunc) then
      ty := CtTyCv(ty, CtCvConst);
    d := CpDeclare(sp, nm, ty);
    if lbl <> '' then CtDLinkName[d] := lbl;
    { alignas in the specifiers appertains to every declarator; a trailing
      aligned (N) to its own }
    if (CtDKind[d] = cdkField) or (CtDKind[d] = cdkVar) then
    begin
      if CpLastAlign >= 0 then CtDAlignReq[d] := CpLastAlign
      else if sp.Align >= 0 then CtDAlignReq[d] := sp.Align;
    end;
    CpLastAlign := -1;
    { a variable defined here, initializer or not (`FILE *asm_out_file;` in
      gcc toplev.cc after the header's `extern FILE *asm_out_file;`): not
      extern any more, and a root even when this file never uses it }
    if (CtDKind[d] = cdkVar) and ((sp.Store and (cpsExtern or cpsTypedef)) = 0) and
       ((nm.Scope >= 0) or ((CtDScope[d] >= 0) and (CtSKind[CtDScope[d]] = cskNamespace))) then
      CtDFlags[d] := (CtDFlags[d] or cdfDefined) and not cdfExtern;
    if (CpLastAlias <> '') and (CtDKind[d] = cdkVar) then CtDAliasOf[d] := CpLastAlias;
    if (CtDKind[d] = cdkVar) and (((sp.Store and cpsWeak) <> 0) or CpLastWeak) then CtDWeak[d] := True;
    CpLastWeak := False;
    if (CpLastAlias <> '') and (CtDKind[d] = cdkFunc) then
    begin
      { every declaration of it: a call may name an earlier one (gcc's
        ggc.h declares ggc_internal_alloc, ggc-page.cc aliases it) }
      w := d;
      while (w >= 0) and (CtDKind[w] = cdkFunc) do
      begin
        CtDAliasOf[w] := CpLastAlias;
        w := CtDPrev[w];
      end;
    end;
    if tags <> '' then CtDAbiTags[d] := tags;
    if (CtDKind[d] = cdkFunc) and (CpLastParams >= 0) then
    begin
      { the parameter scope: its parent is the scope the function belongs to,
        so a body defined out of class sees the class's members }
      ps := CpLastParams;
      CtSOwner[ps] := d;
      if (CtDFlags[d] and cdfFriend) <> 0 then
        CtSParent[ps] := CpScope    { a friend defined in class sees the class }
      else
      begin
        CtSParent[ps] := CtDScope[d];
        { `template<class G> R C<T>::f(G)`: the class first, then where the
          definition is written (its template parameters) }
        if (nm.Scope >= 0) and (CtDScope[d] <> CpScope) then CpSetAlt(ps, CpScope);
      end;
      if (CtDInner[d] < 0) or CpIs('{') or CpIs(':') or CpIs('try') then
      begin
        { an out-of-line definition: default arguments given in the class
          carry over (basic_string::copy's __pos = 0) }
        if (CtDInner[d] >= 0) and (CtDInner[d] <> ps) then CpCarryDefaults(CtDInner[d], ps);
        CtDInner[d] := ps;
      end
      else if CtDInner[d] <> ps then
        { a redeclaration may add default arguments ([dcl.fct.default]/4):
          gcc's `extern void pp_output_formatted_text (pretty_printer *,
          const urlifier * = nullptr);` after the friend declaration
          that gives none }
        CpCarryDefaults(ps, CtDInner[d]);
      if (CpLastNxTok >= 0) and (CtDNxTok[d] < 0) and (CtDType[d] >= 0) and
         ((CtTFlags[CtDType[d]] and ctfNoexceptExpr) <> 0) then
      begin
        CtDNxTok[d] := CpLastNxTok; CtDNxScope[d] := ps; CtDNxDepth[d] := CpTDepth;
      end;
    end;
    { bit-field width }
    if inClass and CpIs(':') and (CtDKind[d] <> cdkFunc) then
    begin
      CpNext;
      w := CpParseConstExpr;
      CtDTarget[d] := w;
      if Copy(CtDName[d], 1, 5) = 'cxpad' then CtDFlags[d] := CtDFlags[d] or cdfAnonymous;
      if CtNKind[w] = cnkIntLit then CtDIVal[d] := CtNIVal[w];
    end;
    if CtDKind[d] = cdkFunc then
    begin
      if CpIs('=') then
      begin
        CpNext;
        if CpIs('0') then CtDFlags[d] := CtDFlags[d] or cdfPure
        else if CpIs('default') and not inClass and
                (((CtDFlags[d] and cdfDtor) <> 0) or
                 (((CtDFlags[d] and cdfCtor) <> 0) and (CtDType[d] >= 0) and (CtListLen(CtTList[CtDType[d]]) = 0))) then
        begin
          { `Env::Env () = default;` / `File::~File () = default;` outside the
            class: user-provided ([dcl.fct.def.default]/5), so this file's
            external definition, and a virtual destructor so defaulted is the
            class's key function. For a destructor or default constructor
            that is an empty body: bases and members are still built and
            destroyed. Taken as defaulted on the first declaration it was
            emitted nowhere: leveldb's env.cc left Env::Env, the
            ~SequentialFile family and their vtables and typeinfo undefined }
          CtDBody[d] := CtNode(cnkCompound, CpP);
          CtDFlags[d] := CtDFlags[d] or cdfDefined;
          { written out of line, like a body in braces here
            (CxgDefinedInClass: else emitted static and dropped) }
          if CtDInner[d] >= 0 then CpSetAlt(CtDInner[d], CpScope);
        end
        else if CpIs('default') then
        begin
          CtDFlags[d] := CtDFlags[d] or cdfDefaulted or cdfDefined;
          { a copy or move constructor or assignment defaulted out of line
            (`C::C (C &&) noexcept = default;`): user-provided, this
            file's external definition (CxgDefaultedOutOfLine). Marked
            as written out of line, like a body in braces here }
          if not inClass and (CtDInner[d] >= 0) then CpSetAlt(CtDInner[d], CpScope);
        end
        else if CpIs('delete') then CtDFlags[d] := CtDFlags[d] or cdfDeleted or cdfDefined
        else CpError('expected 0, default or delete');
        CpNext;
      end;
      { override / final after the declarator (they are contextual keywords) }
      while CpIs('override') or CpIs('final') do
      begin
        if CpIs('override') then CtDFlags[d] := CtDFlags[d] or cdfOverride
        else CtDFlags[d] := CtDFlags[d] or cdfFinal;
        CpNext;
        { a GNU attribute after it (clang Decl.h: `getSourceRange ()
          const override LLVM_READONLY` and then the body) }
        CpSkipAttributes;
        if CpIs('=') then
        begin
          CpNext;
          if CpIs('0') then CtDFlags[d] := CtDFlags[d] or cdfPure
          else if CpIs('default') then CtDFlags[d] := CtDFlags[d] or cdfDefaulted or cdfDefined
          else if CpIs('delete') then CtDFlags[d] := CtDFlags[d] or cdfDeleted or cdfDefined;
          CpNext;
        end;
      end;
      if CpIs('{') or CpIs(':') or CpIs('try') then
      begin
        if inClass then
          CpDeferBody(d)
        else
          CpParseFuncBody(d);
        Exit;   { a function definition ends the declaration }
      end;
    end
    else
    begin
      vn := CtNode(cnkVarDecl, nm.Tok);
      CtNDecl[vn] := d;
      { a static data member defined out of class: its initializer is in
        the class's scope ([basic.scope.class]), then where the definition
        is written (`const P::Info P::Ops[] = { {"aN", Info::Binary} }`,
        llvm ItaniumDemangle.h's operator table). The class's names were
        not found: "`Info` is not a namespace or class" }
      if (nm.Scope >= 0) and (CtSKind[nm.Scope] = cskClass) and
         (CpIs('=') or CpIs('{') or CpIs('(')) then
      begin
        saveScope := CpScope;
        saveAlt := CpAltScope;
        CpAltScope := saveScope;
        CpScope := CtScope(cskBlock, nm.Scope, -1);
        CpSetAlt(CpScope, saveScope);
        CtNA[vn] := CpParseInitializer(d, st);
        CpScope := saveScope;
        CpAltScope := saveAlt;
      end
      else
      CtNA[vn] := CpParseInitializer(d, st);
      CtNIVal[vn] := st;
      if CtNA[vn] >= 0 then CtDBody[d] := CtNA[vn];
      CtAddKid(Result, vn, last);
      if (Length(nm.Ident) > 2) and (nm.Ident[1] = '[') then
        CpDeclareBindings(sp, nm, base, st, Result, last);
    end;
    if not CpAccept(',') then Break;
  end;
  { a statement or a namespace/class member ends with `;`; a condition, a
    for-init or a catch parameter leaves the terminator to its caller }
  if asStmt then CpExpect(';');
end;

{ the condition of function declaration d's noexcept (expr), parsed when it
  is first asked for: it is a complete-class context ([class.mem]/6:
  allocator_traits' `noexcept (_S_nothrow_destroy<_Tp> ())` names a member
  template declared later), and most are never asked }
function CpNoexceptCond(d: Integer): Integer;
var sP, sScope, sDepth, sLast, sParams, sAccess, sNx, sNxT: Integer;
begin
  Result := CtDNxNode[d];
  if (Result >= 0) or (CtDNxTok[d] < 0) then Exit;
  sP := CpP; sScope := CpScope; sDepth := CpTDepth; sLast := CpLastDecl; sParams := CpLastParams;
  sAccess := CpAccess; sNx := CpLastNxNode; sNxT := CpLastNxTok;
  CpP := CtDNxTok[d];
  CpScope := CtDNxScope[d];
  CpTDepth := CtDNxDepth[d];
  CpNext;
  Result := CpParseAssignExpr;
  CtDNxNode[d] := Result;
  CpP := sP; CpScope := sScope; CpTDepth := sDepth; CpLastDecl := sLast; CpLastParams := sParams;
  CpAccess := sAccess; CpLastNxNode := sNx; CpLastNxTok := sNxT;
end;

{ ---------------------------------------------------------------- classes }

procedure CpParseBases(cls: Integer);
var items: array of Integer; n, acc, t, hd, tg: Integer; virt: Boolean;
begin
  n := 0;
  SetLength(items, 4);
  repeat
    CpSkipAttributes;
    acc := ctaNone; virt := False;
    while True do
    begin
      if CpIs('virtual') then begin virt := True; CpNext; end
      else if CpIs('public') then begin acc := ctaPublic; CpNext; end
      else if CpIs('protected') then begin acc := ctaProtected; CpNext; end
      else if CpIs('private') then begin acc := ctaPrivate; CpNext; end
      else Break;
    end;
    if acc = ctaNone then
    begin
      if (CtDFlags[cls] and cdfStruct) <> 0 then acc := ctaPublic else acc := ctaPrivate;
    end;
    { only types are looked up for a base ([class.derived]/2): a data
      member hiding the name is skipped (clang DeclCXX.h, `struct
      DefinitionData *DefinitionData;` then `: public DefinitionData`) }
    t := -1;
    if CpIsIdent and (CpPeek(1) <> '::') and (CpPeek(1) <> '<') then
    begin
      hd := CpLookup(CpTok);
      if (hd >= 0) and ((CtDKind[hd] = cdkField) or (CtDKind[hd] = cdkVar) or (CtDKind[hd] = cdkFunc)) then
      begin
        tg := CpLookupTag(CpTok);
        if (tg >= 0) and (CpTypeOfDecl(tg) >= 0) then begin t := CpTypeOfDecl(tg); CpNext; end;
      end;
    end;
    if t < 0 then t := CpParseTypeName;
    if t < 0 then
    begin
      if CpIs('decltype') then t := CpParseDecltype
      else CpError('expected a base class');
    end;
    if CpAccept('...') then t := CtTyPack(t);
    if n >= Length(items) then SetLength(items, n * 2);
    items[n] := CtBase(t, acc, virt);
    Inc(n);
  until not CpAccept(',');
  CtDBases[cls] := CtListFrom(items, n);
end;

{ is scope s the scope outer or inside it }
function CpScopeWithin(s, outer: Integer): Boolean;
begin
  Result := False;
  while s >= 0 do
  begin
    if s = outer then begin Result := True; Exit; end;
    s := CtSParent[s];
  end;
end;

procedure CpParseClassBody(cls: Integer);
var saveScope, saveAccess, deferStart, i, saveP, saveTD: Integer;
begin
  if CpOpenN >= Length(CpOpenCls) then SetLength(CpOpenCls, CpOpenN * 2 + 8);
  CpOpenCls[CpOpenN] := cls;
  Inc(CpOpenN);
  saveScope := CpScope;
  saveAccess := CpAccess;
  CpScope := CtDInner[cls];
  if (CtDFlags[cls] and cdfStruct) <> 0 then CpAccess := ctaPublic else CpAccess := ctaPrivate;
  deferStart := CpDeferN;
  CpExpect('{');
  while not CpIs('}') do
  begin
    if CpKind = CXK_EOF then CpError('unterminated class');
    if (CpIs('public') or CpIs('protected') or CpIs('private')) and (CpPeek(1) = ':') then
    begin
      if CpIs('public') then CpAccess := ctaPublic
      else if CpIs('protected') then CpAccess := ctaProtected
      else CpAccess := ctaPrivate;
      CpNext; CpNext;
      Continue;
    end;
    if CpIs(';') then begin CpNext; Continue; end;
    CpParseDeclaration;
  end;
  CpNext;
  CtDFlags[cls] := CtDFlags[cls] or cdfDefined;
  if (CpOpenN > 0) and (CpOpenCls[CpOpenN - 1] = cls) then Dec(CpOpenN);
  { a class nested in a class still being defined: its member bodies are a
    complete-class context of the enclosing class too ([class.mem]/7), so
    they wait for the outermost one (llvm APFloat's union Storage, whose
    constructor template calls APFloat::usesLayout<IEEEFloat>, declared
    after it: `<` was a comparison, node kind 76) }
  if (CpOpenN > 0) and CpScopeWithin(CtDScope[cls], CtDInner[CpOpenCls[CpOpenN - 1]]) then
  begin
    CpScope := saveScope;
    CpAccess := saveAccess;
    Exit;
  end;
  { the class is complete: its member function bodies now }
  saveP := CpP;
  i := deferStart;
  while i < CpDeferN do
  begin
    CpP := CpDeferTok[i];
    CpScope := CpDeferScope[i];
    saveTD := CpTDepth;
    CpTDepth := CpDeferTDepth[i];
    CpParseFuncBody(CpDeferDecl[i]);
    CpTDepth := saveTD;
    Inc(i);
  end;
  CpDeferN := deferStart;
  CpP := saveP;
  CpScope := saveScope;
  CpAccess := saveAccess;
end;

{ a partial specialization defined after it was only declared (libstdc++
  15's bits/atomic_base.h `template<typename _Tp> struct atomic<_Tp*>;`,
  defined in <atomic>): the declaration leaves the chain, so matching
  finds the definition. It found the empty declaration first, and every
  std::atomic<T*> was an unresolved type (`int`, member access on a
  non-class). Same written arguments, parameter names included. }
procedure CpUnchainDeclaredSpec(tm, args: Integer);
var c, prev, sa, i: Integer; ok: Boolean;
begin
  if (tm < 0) or (args < 0) then Exit;
  prev := -1;
  c := CtDSpecFirst[tm];
  while c >= 0 do
  begin
    sa := CtDTArgs[c];
    ok := ((CtDKind[c] = cdkClass) or (CtDKind[c] = cdkUnion)) and ((CtDFlags[c] and cdfDefined) = 0) and
          (sa >= 0) and (CtListLen(sa) = CtListLen(args)) and (CtDTParams[c] >= 0) and (CtListLen(CtDTParams[c]) > 0);
    i := 0;
    while ok and (i < CtListLen(args)) do
    begin
      if (CtAKind[CtListAt(sa, i)] <> 1) or (CtAKind[CtListAt(args, i)] <> 1) or
         (CtTypeStr(CtAType[CtListAt(sa, i)]) <> CtTypeStr(CtAType[CtListAt(args, i)])) then ok := False;
      Inc(i);
    end;
    if ok then
    begin
      if prev < 0 then CtDSpecFirst[tm] := CtDSpecNext[c] else CtDSpecNext[prev] := CtDSpecNext[c];
      Exit;
    end;
    prev := c;
    c := CtDSpecNext[c];
  end;
end;

function CpParseClassSpec(var sp: TCpSpec): Integer;
var isFinal, saveQ: Boolean; tm, save, saveBS, al: Integer;
    key, name, tags: AnsiString; sc, dep, d, k, tok, args, prim, kind: Integer; isDef: Boolean; flags: Int64;
begin
  key := CpTok;
  CpNext;
  CpLastAlign := -1;
  tags := CpSkipAttributes;
  al := CpLastAlign;
  CpLastAlign := -1;
  if key = 'union' then kind := cdkUnion else kind := cdkClass;
  flags := 0;
  if key = 'struct' then flags := cdfStruct;
  if key = 'union' then flags := cdfStruct;   { union members default public }
  sc := -1;
  name := '';
  tok := CpP;
  args := -1;
  prim := -1;
  if CpIsIdent or CpIs('::') then
  begin
    if CpIs('::') or (CpPeek(1) = '::') then
    begin
      sc := CpParseQualifier(dep);
      if sc = -2 then CpError('a class name may not be dependent here');
    end
    else if CpPeek(1) = '<' then
    begin
      { `class X<T>::Inner { ... }`: a member class of a class template }
      save := CpP;
      saveQ := CpDeclQual;
      CpDeclQual := True;
      sc := CpParseQualifier(dep);
      CpDeclQual := saveQ;
      if (sc < 0) or not CpIsIdent then begin CpRestore(save); sc := -1; end;
    end;
    tok := CpP;
    name := CpTok;
    CpNext;
    if CpIs('<') then
    begin
      { a specialization head: class X<int> / class X<T*> }
      if sc >= 0 then prim := CpLookupIn(sc, name) else prim := CpLookup(name);
      if not CpDeclIsTemplate(prim) then CpError('`' + name + '` is not a template');
      prim := CpTemplateOf(prim);
      CpNext;
      args := CpParseTemplateArgs;
    end;
  end;
  CpSkipAttributes;
  isFinal := False;
  if CpIs('final') and ((CpPeek(1) = '{') or (CpPeek(1) = ':')) then begin CpNext; isFinal := True; end;
  isDef := CpIs('{') or (CpIs(':') and (CtSKind[CpScope] <> cskClass) or (CpIs(':') and (CpPeek(1) <> ':') and
           ((CpPeek(1) = 'public') or (CpPeek(1) = 'private') or (CpPeek(1) = 'protected') or
            (CpPeek(1) = 'virtual') or CpStartsTypeAfterColon)));
  if (prim >= 0) and not isDef and (CtSKind[CpScope] <> cskTemplate) then
  begin
    { an elaborated type specifier outside any template header only names
      the specialization (gcc's generated gt-ipa-modref.h: `struct
      fast_function_summary<modref_summary*,va_gc> * x`). Declared as a new
      empty specialization it replaced the instance, and the class lost its
      constructors. }
    Result := CtTySpecial(prim, args);
    Exit;
  end;
  if (prim >= 0) and not isDef and ((sp.Store and cpsFriend) <> 0) then
  begin
    { `friend class X<T>;` only names a specialization }
    Result := CtTySpecial(prim, args);
    Exit;
  end;
  if (prim >= 0) and not isDef and CpIs(';') then
  begin
    { `template<> struct char_traits<char>;` again after its definition
      (<string_view> includes <iosfwd> after <bits/char_traits.h>): the
      declaration names the defined specialization. A new empty one hid its
      members (`char_traits<char>::length` "was not declared"). }
    d := CpMatchSpec(prim, args);
    if (d >= 0) and ((CtDFlags[d] and cdfDefined) <> 0) and (CtDTArgs[d] >= 0) then
    begin
      Result := CtTyClass(d);
      Exit;
    end;
  end;
  if prim >= 0 then
  begin
    { declared in the current (template) scope, linked to the primary }
    d := CtDeclScoped(kind, CpScope, name, tok, cskClass);
    CtDFlags[d] := CtDFlags[d] or flags;
    CtDPattern[d] := prim;
    CtDTArgs[d] := args;
    if isDef then CpUnchainDeclaredSpec(prim, args);
    CpChainSpec(prim, d);
    { `struct Outer::Inner<int> { ... }`: members of Outer are visible,
      then the template header }
    if (sc >= 0) and (CtDInner[d] >= 0) then
    begin
      CtSParent[CtDInner[d]] := sc;
      CpSetAlt(CtDInner[d], CpScope);
    end;
    CpLastSpecOf := prim;
    CpLastSpecArgs := args;
  end
  else
  begin
    d := -1;
    if name <> '' then
    begin
      { qualified: through inline namespaces and using-declarations too
        (`friend class std::list` is std::__cxx11::list) }
      if sc >= 0 then d := CpLookupIn(sc, name)
      { `friend class X;` names an existing X found by ordinary lookup }
      else if ((sp.Store and cpsFriend) <> 0) and not isDef then
      begin
        tm := CpScope;
        while (tm >= 0) and (CtSKind[tm] = cskTemplate) do tm := CtSParent[tm];
        if (tm >= 0) and (CpClassOfScope(tm) >= 0) and (name <> '') then
        begin
          if CpFriendN >= Length(CpFriendCls) then
          begin
            SetLength(CpFriendCls, CpFriendN * 2 + 16);
            SetLength(CpFriendName, CpFriendN * 2 + 16);
          end;
          CpFriendCls[CpFriendN] := CpClassOfScope(tm);
          CpFriendName[CpFriendN] := name;
          Inc(CpFriendN);
        end;
        d := CpLookup(name);
        { an elaborated name skips non-type names ([basic.lookup.elab]):
          llvm json::Value's `friend class Array;` beside its enumerator
          Value::Array named a new class Array, which hid json::Array
          from every later `Array::insert` definition }
        if (d >= 0) and (CtDKind[d] = cdkEnumerator) then d := CpLookupTag(name);
      end
      else if isDef or (CpIs(';') and (CpInAliasType = 0)) then d := CtLookupHere(CpScope, name)
      else d := CpLookupTag(name);
      { the tag hidden by a variable or function of the same name
        ([basic.lookup.elab]): `struct stat` beside stat(), `class loop`
        beside a parameter loop (CpLookupTag) }
      { `typedef struct X X;` then `struct X {...}`: the typedef names
        the class, which this defines (gcc cpplib.h cpp_hashnode was
        defined as a second, distinct class) }
      if (d >= 0) and (CtDKind[d] = cdkTypedef) and (CtDType[d] >= 0) and
         (CtTKind[CtUnqual(CtDType[d])] = ctkClass) and (CtDName[CtTDecl[CtUnqual(CtDType[d])]] = name) then
        d := CtTDecl[CtUnqual(CtDType[d])];
      { a class declared, then a variable of the same name, then the class
        defined (gcc genautomata.cc `struct description;`, `static struct
        description *description;`, then the definition): the definition
        completes the hidden class; a second class left the variable'''s type
        incomplete. Qualified too: leveldb's `struct ::stat file_stat;` found
        the function ::stat and declared a second, empty struct stat. A data
        member too: clang ASTImporter's `struct CXXRecordDecl::DefinitionData
        &ToData`, beside the member `struct DefinitionData *DefinitionData` }
      if (d >= 0) and ((CtDKind[d] = cdkVar) or (CtDKind[d] = cdkFunc) or (CtDKind[d] = cdkField)) then
      begin
        k := CtDShadow[d];
        while (k >= 0) and not ((CtDKind[k] = cdkClass) or (CtDKind[k] = cdkUnion)) do k := CtDShadow[k];
        if k >= 0 then d := k;
      end;
      { through a template: the pattern }
      if (d >= 0) and (CtDKind[d] = cdkTemplate) then d := CtDPattern[d];
      { a class template declared again (a forward declaration, then the
        definition): the new template-parameter scope's entity is the old one }
      if (d < 0) and (sc < 0) and (CtSKind[CpScope] = cskTemplate) and (CtSParent[CpScope] >= 0) then
      begin
        tm := CtLookupHere(CtSParent[CpScope], name);
        while (tm >= 0) and not ((CtDKind[tm] = cdkTemplate) and (CtDPattern[tm] >= 0) and
              ((CtDKind[CtDPattern[tm]] = cdkClass) or (CtDKind[CtDPattern[tm]] = cdkUnion))) do
          tm := CtDShadow[tm];
        if tm >= 0 then
        begin
          d := CtDPattern[tm];
          CtSOwner[CpScope] := tm;
          { the class body sees THIS declaration's parameter names
            (`template<typename> struct X;` named none) }
          if isDef then CtSParent[CtDInner[d]] := CpScope;
        end;
      end;
      if (d >= 0) and not ((CtDKind[d] = cdkClass) or (CtDKind[d] = cdkUnion)) then
      begin
        if CpDeclIsType(d) and not isDef then
        begin
          Result := CpTypeOfDecl(d);
          Exit;
        end;
        d := -1;
      end;
    end;
    if d < 0 then
    begin
      if sc >= 0 then d := CtDeclScoped(kind, sc, name, tok, cskClass)
      { `friend class X;` with no X yet declares X in the innermost
        enclosing namespace, not the class ([namespace.memdef]/3): the
        class defined there later is the same one (gcc gimple-array-bounds
        friend class check_array_bounds_dom_walker) }
      else if (isDef or CpIs(';') or (name = '')) and
              (isDef or ((sp.Store and cpsFriend) = 0)) then d := CtDeclScoped(kind, CpScope, name, tok, cskClass)
      else
      begin
        { an elaborated type specifier naming a new class: declared in the
          innermost enclosing namespace (or block); a parameter clause's
          and a template head's scopes are passed too ([dcl.type.elab]:
          `f(int u, class T1 *n)` declares T1 for what follows) }
        sc := CpScope;
        while (sc >= 0) and ((CtSKind[sc] = cskClass) or (CtSKind[sc] = cskFunc) or
                             (CtSKind[sc] = cskTemplate)) do sc := CtSParent[sc];
        d := CtDeclScoped(kind, sc, name, tok, cskClass);
      end;
      CtDFlags[d] := CtDFlags[d] or flags;
      if CpClassOfScope(CtDScope[d]) >= 0 then CtDAccess[d] := CpAccess;
      if name = '' then CtDFlags[d] := CtDFlags[d] or cdfAnonymous;
      { a class template: its template exists from here on, so the class's
        own name followed by <...> inside its body names the template }
      if (CtDScope[d] = CpScope) and (CtSKind[CpScope] = cskTemplate) and (CtSOwner[CpScope] < 0) and
         (CtSParent[CpScope] >= 0) and (name <> '') then
      begin
        tm := CtDecl(cdkTemplate, CtSParent[CpScope], name, tok);
        CtDPattern[tm] := d;
        CtDInner[tm] := CpScope;
        CtSOwner[CpScope] := tm;
        if CpClassOfScope(CtSParent[CpScope]) >= 0 then CtDAccess[tm] := CpAccess;
      end;
    end;
  end;
  if tags <> '' then CtDAbiTags[d] := tags;
  if isFinal then CtDFlags[d] := CtDFlags[d] or cdfFinal;
  CpLastDecl := d;
  if isDef then
  begin
    { `template <> class Proxy<A, B>::Result`, defined: an explicit
      specialization of a member class of an instance replaces the member
      the instance cloned from the pattern ([temp.expl.spec]/1). It was a
      "redefinition" (llvm LoopAnalysisManager.h:90, CGSCCPassManager.h:174,
      `template <> class LoopAnalysisManagerFunctionProxy::Result`) }
    if ((CtDFlags[d] and cdfDefined) <> 0) and (prim < 0) and ((CtDFlags[d] and cdfInstantiated) <> 0) and
       (CtDPattern[d] >= 0) and (CtSKind[CpScope] = cskTemplate) and (CtSFirst[CpScope] < 0) and
       (CtDScope[d] >= 0) and (CtSOwner[CtDScope[d]] >= 0) and
       ((CtDFlags[CtSOwner[CtDScope[d]]] and cdfInstantiated) <> 0) then
    begin
      CtDInner[d] := CtScope(cskClass, CtDScope[d], d);
      CtDFlags[d] := CtDFlags[d] and not (cdfDefined or cdfInstantiated);
      CtDPattern[d] := -1;
      CtDBases[d] := -1;
    end;
    if ((CtDFlags[d] and cdfDefined) <> 0) and (prim < 0) then CpError('redefinition of `' + name + '`');
    { `template<class P> struct Outer::Inner { P f(); }`: the body sees
      Outer's members first, then the template's parameters }
    if (sc >= 0) and (CtDInner[d] >= 0) and (CtSParent[CtDInner[d]] <> CpScope) then
      CpSetAlt(CtDInner[d], CpScope);
    { the bases of a qualified definition are looked up as its body is:
      `template <...> class IntervalMap<...>::iterator : public
      const_iterator` names IntervalMap's member (llvm IntervalMap.h:1573,
      "expected a base class") }
    if CpIs(':') and (sc >= 0) and (CtDInner[d] >= 0) and (CtSParent[CtDInner[d]] <> CpScope) then
    begin
      CpNext;
      saveBS := CpScope;
      CpScope := CtDInner[d];
      CpParseBases(d);
      CpScope := saveBS;
    end
    else if CpAccept(':') then CpParseBases(d);
    if al >= 0 then CtDAlignReq[d] := al;
    CpParseClassBody(d);
    { `struct S { ... } __attribute__ ((aligned (16)))`: the type's }
    if CpIs('__attribute__') or CpIs('__attribute') then
    begin
      CpLastAlign := -1;
      CpSkipAttributes;
      if CpLastAlign >= 0 then CtDAlignReq[d] := CpLastAlign;
      CpLastAlign := -1;
    end;
    { a class nested in a class template, defined after an instance of the
      template was made (`template<C> class IS<C>::sentry {...}` after
      <istream>'s `template<> basic_istream<char>& basic_istream<char>::
      getline (...)` instantiated basic_istream<char>): the instance's
      copy, cloned from the bare declaration, gets the members now }
    if (sc >= 0) and Assigned(CpNestedDefHook) then CpNestedDefHook(d);
    CpLastDecl := d;   { the members declared inside are not what a template prefix names }
  end;
  sp.Defined := d;
  Result := CtTyClass(d);
end;

function CpStartsTypeAfterColon: Boolean;
var save, d: Integer;
begin
  save := CpP;
  CpNext;
  { a name followed by `<` or `::`: what the name is decides it. Parsing
    the whole template-id first parsed its arguments, which may name the
    class being declared, not yet entered: `struct value_op_iterator :
    iterator_adaptor_base<value_op_iterator, ..., value_op_iterator *>`
    inside SDNode, "expected an expression" (llvm SelectionDAGNodes.h:1049,
    about 90 CodeGen units) }
  if CpIsIdent and ((CpPeek(1) = '<') or (CpPeek(1) = '::')) then
  begin
    d := CpLookup(CpTok);
    Result := (CpPeek(1) = '::') or CpDeclIsType(d) or CpDeclIsTemplate(d);
  end
  else
    Result := CpStartsType;
  CpRestore(save);
end;

{ [basic.lookup.elab]: the name after class/struct/union/enum, looked up
  ignoring the variables, parameters and functions that hide it, scope by
  scope outward. `copy_loop_info (class loop *loop, class loop *target)`:
  the second `class loop` sees the parameter loop first (gcc's
  cfgloopmanip.h); stopping there declared a second class loop. -1 when
  no tag is visible }
function CpLookupTag(const name: AnsiString): Integer;
var sc, d: Integer;
begin
  Result := -1;
  d := CpLookup(name);
  while (d >= 0) and not ((CtDKind[d] = cdkClass) or (CtDKind[d] = cdkUnion) or (CtDKind[d] = cdkEnum) or
                          (CtDKind[d] = cdkTemplate) or CpDeclIsType(d)) do
    d := CtDShadow[d];
  if d >= 0 then begin Result := d; Exit; end;
  sc := CpScope;
  while sc >= 0 do
  begin
    d := CtLookupHere(sc, name);
    { a namespace's using-directives too: llvm DarwinAsmParser's `class
      Error E = ...` under `using namespace llvm`, beside the base's
      member function Error, declared a new class Error, and toString
      (std::move (E)) had no constructor of llvm::Error }
    if (d < 0) and (CtSKind[sc] = cskNamespace) then d := CpLookupUsing(sc, name, 0);
    while (d >= 0) and not ((CtDKind[d] = cdkClass) or (CtDKind[d] = cdkUnion) or (CtDKind[d] = cdkEnum) or
                            (CtDKind[d] = cdkTemplate) or CpDeclIsType(d)) do
      d := CtDShadow[d];
    if d >= 0 then begin Result := d; Exit; end;
    sc := CtSParent[sc];
  end;
end;

function CpParseEnumSpec(var sp: TCpSpec): Integer;
var name: AnsiString; d, scoped, under, e, sc, dep, tok, encl: Integer; flags: Int64;
begin
  CpNext;
  scoped := 0;
  if CpIs('class') or CpIs('struct') then begin CpNext; scoped := 1; end;
  CpSkipAttributes;
  name := '';
  tok := CpP;
  sc := -1;
  if CpIsIdent or CpIs('::') then
  begin
    if CpIs('::') or (CpPeek(1) = '::') then sc := CpParseQualifier(dep);
    tok := CpP;
    name := CpTok;
    CpNext;
  end;
  under := -1;
  if CpIs(':') then
  begin
    CpNext;
    under := CpParseTypeId;
  end;
  d := -1;
  if name <> '' then
  begin
    { qualified (`enum CU::Stage s`): the enum, not a data member of the
      name declared after it, which redeclared CU::Stage as a new empty
      enum (llvm DWARFLinker CompileUnit's `std::atomic<Stage> Stage;`) }
    if sc >= 0 then d := CpPreferType(CtLookupHere(sc, name))
    else if CpIs('{') or CpIs(';') then d := CtLookupHere(CpScope, name)
    else d := CpLookupTag(name);
    { an elaborated name ignores the variables and functions that hide the
      tag ([basic.lookup.elab]): `enum mode_class` beside a variable
      mode_class (gcc's machmode.h) is the enum, not a new one }
    if (d >= 0) and (CtDKind[d] <> cdkEnum) then
    begin
      if CpDeclIsType(d) and not CpIs('{') then begin Result := CpTypeOfDecl(d); Exit; end;
      d := -1;
    end;
  end;
  if d < 0 then
  begin
    if sc < 0 then sc := CpScope;
    d := CtDeclScoped(cdkEnum, sc, name, tok, cskEnum);
    flags := 0;
    if scoped = 1 then flags := cdfScopedEnum;
    CtDFlags[d] := flags;
    if CpClassOfScope(sc) >= 0 then CtDAccess[d] := CpAccess;
  end;
  if under >= 0 then CtDTarget[d] := under;   { the underlying type (a type handle) }
  CpLastDecl := d;
  if CpIs('{') then
  begin
    CpNext;
    { unscoped enumerators are also members of the enclosing scope }
    if scoped = 1 then encl := CtDInner[d] else encl := CtDScope[d];
    while not CpIs('}') do
    begin
      tok := CpP;
      name := CpTok;
      CpNext;
      CpSkipAttributes;
      e := CtDecl(cdkEnumerator, encl, name, tok);
      CtDType[e] := CtTyEnum(d);
      CtDTarget[e] := d;
      if CpClassOfScope(encl) >= 0 then CtDAccess[e] := CpAccess;
      if (scoped = 0) then
      begin
        { findable as Enum::name too }
        dep := CtDecl(cdkUsing, CtDInner[d], name, tok);
        CtDTarget[dep] := e;
        CtDFlags[dep] := cdfImplicit;
      end;
      if CpAccept('=') then
      begin
        { a scoped enum's initializer sees its enumerators, which hide the
          enclosing scope's names (llvm InstrProf.h's `enum class HashT {
          MD5, Last = MD5 }` beside the class llvm::MD5) }
        sc := CpScope;
        if scoped = 1 then CpScope := encl;
        CtDBody[e] := CpParseConstExpr;
        CpScope := sc;
      end;
      if not CpAccept(',') then Break;
    end;
    CpExpect('}');
    CtDFlags[d] := CtDFlags[d] or cdfDefined;
  end;
  sp.Defined := d;
  Result := CtTyEnum(d);
end;

{ ---------------------------------------------------------------- templates }

function CpParseTemplateParams: Integer; forward;

function CpParseTemplateParams0: Integer;
var items: array of Integer; n, d, kind, ts, sub, saveScope: Integer; name: AnsiString; isPack: Boolean;
    sp: TCpSpec; nm: TCpName; ty: Integer;
begin
  n := 0;
  SetLength(items, 4);
  while not CpIs('>') do
  begin
    isPack := False;
    if (CpIs('typename') or CpIs('class')) and
       ((CpPeekKind(1) = CXK_IDENT) and ((CpPeek(2) = ',') or (CpPeek(2) = '>') or (CpPeek(2) = '=')) or
        (CpPeek(1) = ',') or (CpPeek(1) = '>') or (CpPeek(1) = '=') or (CpPeek(1) = '...')) then
    begin
      CpNext;
      if CpAccept('...') then isPack := True;
      name := '';
      if CpIsIdent then begin name := CpTok; CpNext; end;
      d := CtDecl(cdkTTypeParm, CpScope, name, CpP);
      if CpAccept('=') then CtDBody[d] := CpParseTypeId;   { default: a TYPE handle }
    end
    else if CpIs('template') then
    begin
      CpNext;
      CpExpect('<');
      saveScope := CpScope;
      ts := CtScope(cskTemplate, CpScope, -1);
      CpScope := ts;
      Inc(CpTDepth);
      sub := CpParseTemplateParams();
      Dec(CpTDepth);
      CpScope := saveScope;
      CpExpectGt;
      if not (CpAccept('class') or CpAccept('typename')) then CpError('expected class');
      if CpAccept('...') then isPack := True;
      name := '';
      if CpIsIdent then begin name := CpTok; CpNext; end;
      d := CtDecl(cdkTTmplParm, CpScope, name, CpP);
      CtDTParams[d] := sub;
      if CpAccept('=') then
      begin
        CtDBody[d] := CpParseIdExpr;
      end;
    end
    else
    begin
      { a non-type parameter: int N, auto V, T... Vs }
      CpParseDeclSpecs(sp);
      if sp.Ty < 0 then CpError('expected a template parameter');
      ty := CtTyCv(sp.Ty, sp.Cv);
      CpDeclarator(ty, nm, ty, True);
      if CtTKind[ty] = ctkPack then begin isPack := True; ty := CtTSub[ty]; end;
      d := CtDecl(cdkTValueParm, CpScope, nm.Ident, nm.Tok);
      CtDType[d] := ty;
      Inc(CpNoGt);
      if CpAccept('=') then CtDBody[d] := CpParseConstExpr;
      Dec(CpNoGt);
    end;
    CtDDepth[d] := CpTDepth;
    CtDIndex[d] := n;
    if isPack then CtDFlags[d] := CtDFlags[d] or cdfPack;
    if n >= Length(items) then SetLength(items, n * 2);
    items[n] := d;
    Inc(n);
    if not CpAccept(',') then Break;
  end;
  Result := CtListFrom(items, n);
end;

{ CpInTParams counts the template parameter lists being parsed: a
  default there may name a parameter before CpTDepth counts the template }
function CpParseTemplateParams: Integer;
begin
  Inc(CpInTParams);
  Result := CpParseTemplateParams0;
  Dec(CpInTParams);
end;

{ a template parameter redeclared: the default the earlier one (old) gave,
  when the later one (nw) gives none }
procedure CpCarryTParamDefault(old, nw: Integer);
begin
  if CtDKind[nw] = cdkTTypeParm then
  begin
    if (CtDType[nw] < 0) and (CtDBody[nw] < 0) then
    begin
      CtDType[nw] := CtDType[old];
      CtDBody[nw] := CtDBody[old];
    end;
  end
  else if CtDBody[nw] < 0 then CtDBody[nw] := CtDBody[old];
end;

{ is there a function template named name declared in scope sc? (a friend
  that redeclares one makes no second template) }
{ do types a and b have one shape, template parameters compared by
  position? (a redeclaration names its own parameters) }
function CpSameShape(a, b, depth: Integer): Boolean;
var i: Integer;
begin
  Result := a = b;
  if Result or (a < 0) or (b < 0) or (depth > 12) then Exit;
  if (CtTKind[a] <> CtTKind[b]) or (CtTCv[a] <> CtTCv[b]) then Exit;
  case CtTKind[a] of
    ctkBuiltin: Result := CtTB[a] = CtTB[b];
    ctkClass, ctkEnum: Result := CtTDecl[a] = CtTDecl[b];
    ctkTParam: Result := (CtDIndex[CtTDecl[a]] = CtDIndex[CtTDecl[b]]) and (CtDKind[CtTDecl[a]] = CtDKind[CtTDecl[b]]);
    ctkAuto: Result := CtTN[a] = CtTN[b];
    ctkPtr, ctkLRef, ctkRRef, ctkPack: Result := CpSameShape(CtTSub[a], CtTSub[b], depth + 1);
    ctkFunc:
      begin
        if not CpSameShape(CtTSub[a], CtTSub[b], depth + 1) then Exit;
        if CtListLen(CtTList[a]) <> CtListLen(CtTList[b]) then Exit;
        for i := 0 to CtListLen(CtTList[a]) - 1 do
          if not CpSameShape(CtListAt(CtTList[a], i), CtListAt(CtTList[b], i), depth + 1) then Exit;
        Result := True;
      end;
  else
    Result := True;   { the rest (template-ids, dependent names, decltype) taken as alike }
  end;
end;

{ is d defined: its body parsed, or waiting at the end of its class }
function CpIsDefinition(d: Integer): Boolean;
var i: Integer;
begin
  Result := CtDBody[d] >= 0;
  if Result then Exit;
  for i := CpDeferN - 1 downto 0 do
    if CpDeferDecl[i] = d then begin Result := True; Exit; end;
end;

function CpHasFuncTemplate(sc: Integer; const name: AnsiString; ent, params: Integer): Boolean;
var k: Integer;
begin
  Result := False;
  k := CtLookupHere(sc, name);
  while k >= 0 do
  begin
    { the same template only when its shape is the same: two hidden friend
      templates get<I> of LLVM's enumerator_result, returning std::size_t
      and decltype(auto) with different SFINAE defaults, are two (only the
      first was made, and get<1> of an enumerate binding had no viable
      function) }
    if (CtDKind[k] = cdkTemplate) and (CtDPattern[k] >= 0) and (CtDKind[CtDPattern[k]] = cdkFunc) and
       (CtListLen(CtDTParams[k]) = CtListLen(params)) and
       CpSameShape(CtDType[CtDPattern[k]], CtDType[ent], 0) and
       { two definitions are two templates (one defined twice is
         ill-formed): hidden friends `friend enable_if_t<!is_signed_v<U>,
         int> neg (const Q &)` and the same with is_signed_v were one,
         template-ids comparing alike, and only the first was a candidate }
       not (CpIsDefinition(CtDPattern[k]) and CpIsDefinition(ent)) then
    begin
      Result := True;
      Exit;
    end;
    k := CtDShadow[k];
  end;
end;

{ a deduction guide: `[explicit] X ( params ) -> X<...> ;` where X is a
  class template and we are not inside X }
function CpGuideAhead: Boolean;
var k, d: Integer;
begin
  Result := False;
  k := 0;
  if CpIs('explicit') then k := 1;
  if (CpPeekKind(k) <> CXK_IDENT) or (CpPeek(k + 1) <> '(') then Exit;
  d := CpTemplateOf(CpLookup(CpPeek(k)));
  if (d < 0) or (CtDKind[d] <> cdkTemplate) or (CtDPattern[d] < 0) or
     not ((CtDKind[CtDPattern[d]] = cdkClass) or (CtDKind[CtDPattern[d]] = cdkUnion)) then Exit;
  if CpEnclosingClass(CpScope) >= 0 then Exit;   { in a class: a constructor }
  Result := True;
end;

procedure CpParseGuide;
var d, tm, params, ret, tok, fl: Integer; variadic: Boolean; name: AnsiString;
begin
  CpAccept('explicit');
  tok := CpP;
  name := CpTok;
  tm := CpTemplateOf(CpLookup(name));
  CpNext;
  CpExpect('(');
  params := CpParseParams(variadic);
  CpExpect('->');
  ret := CpParseTypeId;
  CpExpect(';');
  d := CtDecl(cdkFunc, CpScope, '', tok);
  CtDName[d] := name;
  if variadic then fl := ctfVariadic else fl := 0;
  CtDType[d] := CtTyFunc(ret, params, fl, 0, 0);
  CtDInner[d] := CpLastParams;
  CtDPattern[d] := tm;
  CtDFlags[d] := cdfGuide or cdfNoLookup;
  CpLastDecl := d;
end;

{ an explicit specialization of a member template (template<> int S::g(int))
  is static when the member template's function is: `static` is not
  repeated out of line (a member template of an instance: its pattern's) }
procedure CpInheritStatic(ent, tm: Integer);
var f, k: Integer;
begin
  f := CtDPattern[tm];
  k := 0;
  while (f >= 0) and (CtDKind[f] = cdkTemplate) and (k < 4) do begin f := CtDPattern[f]; Inc(k); end;
  if (f >= 0) and (CtDKind[f] = cdkFunc) then
    CtDFlags[ent] := CtDFlags[ent] or (CtDFlags[f] and cdfStatic);
end;

var
  { `extern template class X<args>;`: the template-ids (ctkSpecial) whose
    instances another unit provides (CxtInstantiateClass marks them) }
  CpExternTpl: Boolean = False;
  CpExternInst: array of Integer;
  CpExternInstN: Integer = 0;
  { `template class X<args>;` (an explicit instantiation definition): this
    unit has the instance, whatever an extern template said (libstdc++'s
    own sources, a user TU writing both) }
  CpDefInst: array of Integer;
  CpDefInstN: Integer = 0;
  { `template void dump_dec (const dump_metadata_t &, const poly_int64 &);`:
    an explicit instantiation definition of a function template, the scope
    and name looked up and the declared type to deduce from; sema makes and
    emits the specialization (CxsExplicitInstances) }
  CpFnInst: array of record Scope: Integer; Name: AnsiString; Ty, Tok, Args: Integer; end;
  CpFnInstN: Integer = 0;

{ an explicit instantiation definition named class instance c already }
function CpDefinedHere(c: Integer): Boolean;
var i: Integer;
begin
  Result := False;
  for i := 0 to CpDefInstN - 1 do
    if (CtTKind[CpDefInst[i]] = ctkClass) and (CtTDecl[CpDefInst[i]] = c) then begin Result := True; Exit; end;
end;

procedure CpParseTemplateDecl;
var k: Integer;
    ts, params, saveScope, ent, t, prim, outer: Integer;
    fsp: TCpSpec; fnm: TCpName; fty: Integer;
begin
  CpNext;   { template }
  if not CpIs('<') then
  begin
    { an explicit instantiation: template class X<int>; -- parsed, recorded later by sema }
    { an explicit instantiation of a class (`extern template class
      basic_ostream<char>;`) declared an EMPTY explicit specialization,
      which then hid every member of the instance. Skipped like the rest:
      instances are made on use. }
    { an explicit instantiation of a function or variable
      (`extern template ostream& endl(ostream&);`, `template double
      twice(double);`). Parsed as a declaration it was an extra
      non-template overload without a body, chosen and mangled as a plain
      function. Skipped: the template is instantiated here on use. A library
      TU that must EXPORT the instantiation (libstdc++'s own sources) needs
      the real thing: find the template, deduce from the declared type
      (CxtDeduceFromType), instantiate with external linkage. }
    { `extern template class basic_ostringstream<char>;`: the instance's
      members (and vtable) are another unit's, libstdc++.so's here; g++
      calls them rather than instantiating its own }
    if CpIs('class') or CpIs('struct') then
    begin
      CpNext;
      t := CpParseTypeName;
      if CpExternTpl then
      begin
        if (t >= 0) and (CtTKind[CtUnqual(t)] = ctkSpecial) then
        begin
          if CpExternInstN >= Length(CpExternInst) then SetLength(CpExternInst, CpExternInstN * 2 + 16);
          CpExternInst[CpExternInstN] := CtUnqual(t);
          Inc(CpExternInstN);
        end
        else if (t >= 0) and (CtTKind[CtUnqual(t)] = ctkClass) and
                ((CtDFlags[CtTDecl[CtUnqual(t)]] and cdfInstantiated) <> 0) and
                not CpDefinedHere(CtTDecl[CtUnqual(t)]) then
          CtDFlags[CtTDecl[CtUnqual(t)]] := CtDFlags[CtTDecl[CtUnqual(t)]] or cdfExternInst;
      end
      else
      begin
        if (t >= 0) and (CtTKind[CtUnqual(t)] = ctkSpecial) then
        begin
          if CpDefInstN >= Length(CpDefInst) then SetLength(CpDefInst, CpDefInstN * 2 + 16);
          CpDefInst[CpDefInstN] := CtUnqual(t);
          Inc(CpDefInstN);
        end
        else if (t >= 0) and (CtTKind[CtUnqual(t)] = ctkClass) then
        begin
          k := CtTDecl[CtUnqual(t)];
          CtDFlags[k] := CtDFlags[k] and not cdfExternInst;
          if CpDefInstN >= Length(CpDefInst) then SetLength(CpDefInst, CpDefInstN * 2 + 16);
          CpDefInst[CpDefInstN] := CtUnqual(t);
          Inc(CpDefInstN);
        end;
      end;
    end;
    if not CpExternTpl and not (CpIs(';') or CpIs('class') or CpIs('struct')) and (CtSKind[CpScope] <> cskClass) then
    begin
      { a function's: its name and declared type, nothing declared }
      k := CpP;
      CpParseDeclSpecs(fsp);
      if fsp.Ty >= 0 then
      begin
        CpLastParams := -1;
        CpDeclarator(CtTyCv(fsp.Ty, fsp.Cv), fnm, fty, False);
        if (fnm.Ident <> '') and (fty >= 0) and (CtTKind[fty] = ctkFunc) then
        begin
          if CpFnInstN >= Length(CpFnInst) then SetLength(CpFnInst, CpFnInstN * 2 + 16);
          if fnm.Scope >= 0 then CpFnInst[CpFnInstN].Scope := fnm.Scope else CpFnInst[CpFnInstN].Scope := CpScope;
          CpFnInst[CpFnInstN].Name := fnm.Ident;
          CpFnInst[CpFnInstN].Ty := fty;
          CpFnInst[CpFnInstN].Tok := k;
          CpFnInst[CpFnInstN].Args := fnm.SpecArgs;
          Inc(CpFnInstN);
        end;
      end;
    end;
    CpExternTpl := False;
    k := 0;
    while not ((k = 0) and CpIs(';')) and (CpKind <> CXK_EOF) do
    begin
      if CpIs('(') or CpIs('{') or CpIs('[') then Inc(k)
      else if CpIs(')') or CpIs('}') or CpIs(']') then Dec(k);
      CpNext;
    end;
    CpAccept(';');
    Exit;
  end;
  CpNext;
  saveScope := CpScope;
  ts := CtScope(cskTemplate, CpScope, -1);
  CpScope := ts;
  params := CpParseTemplateParams;
  CpExpectGt;
  CpLastDecl := -1;
  CpLastSpecOf := -1;
  { `template <>` (an explicit specialization) opens no level: nothing
    in it depends on anything, and a member template declared inside
    (wi::int_traits <wide_int_storage>'s template <typename T1, typename
    T2> get_binary_precision) has its parameters at the depth its
    out-of-line definition, written without `template <>`, gives them }
  if CtListLen(params) > 0 then Inc(CpTDepth);
  CpParseDeclaration;
  if CtListLen(params) > 0 then Dec(CpTDepth);
  CpScope := saveScope;
  ent := CpLastDecl;
  if ent < 0 then Exit;
  if (CtDFlags[ent] and cdfGuide) <> 0 then
  begin
    CtDTParams[ent] := params;
    Exit;
  end;
  { `template <> bool format_facet<std::locale>::do_put (...) const {..}`:
    an explicit specialization of a member of a class template instance
    is an ordinary function, defined once and exported as g++ does (T).
    Local like an instantiated member, fmt's format.cc kept it to itself
    and format-test did not link. An INLINE one stays local: it is in a
    header, and gcc's is_a_helper <rtx_insn *>::test was defined by every
    object that included rtl.h }
  if (CtListLen(params) = 0) and (CtDKind[ent] = cdkFunc) and ((CtDFlags[ent] and cdfInline) = 0) and (CtDScope[ent] >= 0) and
     (CtSKind[CtDScope[ent]] = cskClass) and (CtSOwner[CtDScope[ent]] >= 0) and
     ((CtDFlags[CtSOwner[CtDScope[ent]]] and cdfInstantiated) <> 0) and (CtDBody[ent] >= 0) then
    CtDFlags[ent] := CtDFlags[ent] or cdfExplicitInst;
  { declared only (`template <> uint64_t CallStack<MDNode,
    MDNode::op_iterator>::back () const;`, defined in another unit): the
    instance's member is that specialization, not the primary's member
    instantiated. Its pattern kept, a use instantiated the generic body
    (`N->StackIdIndices`, which MDNode has not: llvm MemoryProfileInfo.h) }
  if (CtListLen(params) = 0) and (CtDKind[ent] = cdkFunc) and (CtDScope[ent] >= 0) and
     (CtSKind[CtDScope[ent]] = cskClass) and (CtSOwner[CtDScope[ent]] >= 0) and
     ((CtDFlags[CtSOwner[CtDScope[ent]]] and cdfInstantiated) <> 0) and (CtDBody[ent] < 0) and
     (CtDPattern[ent] >= 0) and (CpLastSpecOf < 0) then
    CtDPattern[ent] := -1;
  if (CpLastSpecOf < 0) and (CtDPattern[ent] >= 0) and (CtDKind[ent] <> cdkTemplate) then
  begin
    { a function or variable template specialization (declarator `f<int>`) }
    CtDTParams[ent] := params;
    Exit;
  end;
  if CpLastSpecOf >= 0 then
  begin
    { a class template specialization: already chained to its primary }
    CtDTParams[ent] := params;
    CpLastSpecOf := -1;
    Exit;
  end;
  if (CtDScope[ent] <> ts) and (CtDKind[ent] = cdkFunc) and ((CtDFlags[ent] and cdfFriend) <> 0) and
     (CtDTParams[ent] < 0) and (CtSKind[CtDScope[ent]] = cskNamespace) and
     not CpHasFuncTemplate(CtDScope[ent], CtDName[ent], ent, params) then
  begin
    { `template<class F> friend F* f(...)`: the friend is a function
      template of the enclosing namespace }
    t := CtDecl(cdkTemplate, CtDScope[ent], CtDName[ent], CtDTok[ent]);
    CtDPattern[t] := ent;
    CtDTParams[t] := params;
    CtDTParams[ent] := params;
    CtDInner[t] := ts;
    CtSOwner[ts] := t;
    CpLastDecl := t;
    Exit;
  end;
  { an explicit specialization of a member template, declared by a
    qualified name (`template<> int S::g(int)`, gcc's `template<>
    template<> bool is_a_helper <cgraph_node *>::test (symtab_node *)`):
    chained to the member template of the class it names }
  if (CtListLen(params) = 0) and (CtDKind[ent] = cdkFunc) and (CtDScope[ent] >= 0) and
     (CtDScope[ent] <> ts) and (CtDScope[ent] <> saveScope) and (CtDPattern[ent] < 0) then
  begin
    prim := CtLookupHere(CtDScope[ent], CtDName[ent]);
    while (prim >= 0) and (CtDKind[prim] <> cdkTemplate) do prim := CtDShadow[prim];
    if prim >= 0 then
    begin
      CtDPattern[ent] := prim;
      CpChainSpec(prim, ent);
      { `static` is not repeated out of line }
      CpInheritStatic(ent, prim);
      Exit;
    end;
  end;
  if (CtDScope[ent] <> ts) and not ((CtSOwner[ts] >= 0) and (CtDKind[CtSOwner[ts]] = cdkTemplate) and
                                     (CtDPattern[CtSOwner[ts]] = ent)) then
  begin
    { an out-of-line member of a class template, or a redeclaration: the
      entity belongs elsewhere; keep the parameters it was defined with }
    if CtDTParams[ent] < 0 then CtDTParams[ent] := params;
    Exit;
  end;
  { a function template specialization `template<> void f<int>(int)`:
    params empty and a primary of the same name outside }
  if CtListLen(params) = 0 then
  begin
    prim := -1;
    outer := saveScope;
    if outer >= 0 then prim := CtLookupHere(outer, CtDName[ent]);
    while (prim >= 0) and (CtDKind[prim] <> cdkTemplate) do prim := CtDShadow[prim];
    if prim >= 0 then
    begin
      CtDPattern[ent] := prim;
      CpChainSpec(prim, ent);
      { `static` is not repeated out of line }
      CpInheritStatic(ent, prim);
      Exit;
    end;
  end;
  { the template itself, visible in the enclosing scope (a class template's
    was made when its head was parsed) }
  if (CtSOwner[ts] >= 0) and (CtDKind[CtSOwner[ts]] = cdkTemplate) then
  begin
    t := CtSOwner[ts];
    if (CtDTParams[t] >= 0) and (CtDTParams[t] <> params) and
       (CtListLen(CtDTParams[t]) = CtListLen(params)) then
    begin
      { a later declaration: defaults given earlier carry over (and a
        class template redeclared whose definition came first keeps the
        defaults the later one adds, gcc's vec.h the other way round) }
      for k := 0 to CtListLen(params) - 1 do
        CpCarryTParamDefault(CtListAt(CtDTParams[t], k), CtListAt(params, k));
      if (CtDKind[ent] = cdkClass) or (CtDKind[ent] = cdkUnion) then
        if not ((CtDFlags[ent] and cdfDefined) <> 0) or (CtSParent[CtDInner[ent]] <> ts) then
          for k := 0 to CtListLen(params) - 1 do
            CpCarryTParamDefault(CtListAt(params, k), CtListAt(CtDTParams[t], k));
    end;
    if ((CtDFlags[ent] and cdfDefined) <> 0) and
       not (((CtDKind[ent] = cdkClass) or (CtDKind[ent] = cdkUnion)) and (CtDInner[ent] >= 0) and
            (CtSParent[CtDInner[ent]] <> ts)) then
    begin
      CtDTParams[t] := params;   { the definition's names are the ones that count }
      CtDInner[t] := ts;
    end
    else if CtDTParams[t] < 0 then CtDTParams[t] := params;
    CpLastDecl := t;
    Exit;
  end;
  { a function template declared again (clang Tooling.h's
    `newFrontendActionFactory (FactoryT *, SourceFileCallbacks * = nullptr);`,
    then its definition naming no default): the default arguments given by
    either declaration are both's ([dcl.fct.default]/4). The later one alone
    was a candidate, and `newFrontendActionFactory (&Finder)` had none. }
  if (CtDKind[ent] = cdkFunc) and (CtDInner[ent] >= 0) and (saveScope >= 0) then
  begin
    prim := CtLookupHere(saveScope, CtDName[ent]);
    while prim >= 0 do
    begin
      if (CtDKind[prim] = cdkTemplate) and (CtDPattern[prim] >= 0) and (CtDKind[CtDPattern[prim]] = cdkFunc) and
         (CtDInner[CtDPattern[prim]] >= 0) and (CtListLen(CtDTParams[prim]) = CtListLen(params)) and
         CpSameRedeclParams(CtDType[CtDPattern[prim]], CtDType[ent]) and
         { two definitions are two templates, never one declared again: they
           differ in what the parameters do not show, an enable_if in the
           template head. fmt's bool `write (OutputIt, T, const
           format_specs & = {}, locale_ref = {})` gave its defaults to the
           integral `write (OutputIt, T, const format_specs &, locale_ref)`,
           which then tied with `write (OutputIt, T)` for write<Char> (out,
           value): fmt's format.cc did not compile }
         not (((CtDFlags[ent] and cdfDefined) <> 0) and ((CtDFlags[CtDPattern[prim]] and cdfDefined) <> 0)) then
      begin
        CpCarryDefaults(CtDInner[CtDPattern[prim]], CtDInner[ent]);
        CpCarryDefaults(CtDInner[ent], CtDInner[CtDPattern[prim]]);
      end;
      prim := CtDShadow[prim];
    end;
  end;
  t := CtDecl(cdkTemplate, saveScope, CtDName[ent], CtDTok[ent]);
  CtDPattern[t] := ent;
  CtDTParams[t] := params;
  CtDInner[t] := ts;
  CtSOwner[ts] := t;
  CtDAccess[t] := CtDAccess[ent];
  if CpClassOfScope(saveScope) >= 0 then CtDAccess[t] := CpAccess;
  CpLastDecl := t;
end;

{ ---------------------------------------------------------------- namespaces, using }

procedure CpAddUsingDirective(scope, ns: Integer);
var u: Integer;
begin
  u := CtDecl(cdkUsing, -1, '', CpP);
  CtDFlags[u] := cdfImplicit;
  CtDTarget[u] := ns;
  CtDPrev[u] := CtSUsing[scope];
  CtSUsing[scope] := u;
end;

procedure CpParseNamespace(isInline: Boolean);
var name, tags: AnsiString; d, saveScope, depth, i, dep, sc: Integer; target: Integer;
begin
  CpNext;
  { namespace alias }
  if CpIsIdent and (CpPeek(1) = '=') then
  begin
    name := CpTok;
    CpNext; CpNext;
    sc := CpParseQualifier(dep);
    if sc >= 0 then target := CpLookupIn(sc, CpTok) else target := CpLookup(CpTok);
    CpNext;
    CpExpect(';');
    d := CtDecl(cdkNsAlias, CpScope, name, CpP);
    CtDTarget[d] := target;
    Exit;
  end;
  saveScope := CpScope;
  depth := 0;
  repeat
    if CpAccept('inline') then isInline := True;
    name := '';
    if CpIsIdent then begin name := CpTok; CpNext; end;
    d := -1;
    if name <> '' then
    begin
      d := CtLookupHere(CpScope, name);
      if (d >= 0) and (CtDKind[d] <> cdkNamespace) then d := -1;
    end
    else
    begin
      { every unnamed namespace block of a scope reopens its one unnamed namespace
        ([namespace.unnamed]): a class declared in one block and defined
        in the next was two classes, so llvm Timer.cpp's
        `static Name2PairMap &namedGroupedTimers();` and its definition
        were two overloads and the call ambiguous }
      d := CtSFirst[CpScope];
      while (d >= 0) and not ((CtDKind[d] = cdkNamespace) and ((CtDFlags[d] and cdfAnonymous) <> 0) and
            (CtDInner[d] >= 0)) do
        d := CtDNextInScope[d];
    end;
    if d < 0 then
    begin
      d := CtDeclScoped(cdkNamespace, CpScope, name, CpP, cskNamespace);
      if (name = '') or isInline then CpAddUsingDirective(CpScope, d);
      if name = '' then CtDFlags[d] := CtDFlags[d] or cdfAnonymous;
      if isInline then CtDFlags[d] := CtDFlags[d] or cdfInline;
    end;
    CpScope := CtDInner[d];
    Inc(depth);
    isInline := False;
  until not CpAccept('::');
  tags := CpSkipAttributes;
  if tags <> '' then CtDAbiTags[d] := tags;
  CpExpect('{');
  while not CpIs('}') do
  begin
    if CpKind = CXK_EOF then CpError('unterminated namespace');
    CpParseDeclaration;
  end;
  CpNext;
  i := depth;
  CpScope := saveScope;
end;

{ is the token before `::` that precedes position tok the identifier name }
function CpQualLastIs(tok: Integer; const name: AnsiString): Boolean;
var k, depth: Integer;
begin
  Result := False;
  k := tok - 1;
  while (k >= 0) and (CxTokKind[k] = CXK_MARK) do Dec(k);
  if (k < 0) or (CxTokS[k] <> '::') then Exit;
  Dec(k);
  while (k >= 0) and (CxTokKind[k] = CXK_MARK) do Dec(k);
  { a template-id (`using R<A<T>, T *, T>::R;`, llvm IndexedAccessorTest):
    its template's name, before the argument list }
  if (k >= 0) and ((CxTokS[k] = '>') or (CxTokS[k] = '>>')) then
  begin
    depth := 0;
    while k >= 0 do
    begin
      if CxTokS[k] = '>' then Inc(depth)
      else if CxTokS[k] = '>>' then Inc(depth, 2)
      else if CxTokS[k] = '<' then
      begin
        Dec(depth);
        if depth = 0 then Break;
      end;
      Dec(k);
    end;
    if k < 0 then Exit;
    Dec(k);
    while (k >= 0) and (CxTokKind[k] = CXK_MARK) do Dec(k);
  end;
  Result := (k >= 0) and (CxTokS[k] = name);
end;

procedure CpParseUsing;
var sc, dep, d, t, u, tok: Integer; name: AnsiString; isType, isPack: Boolean;
begin
  CpNext;
  if CpIs('namespace') then
  begin
    CpNext;
    sc := CpParseQualifier(dep);
    { only namespace names count ([namespace.udir]/1): glibc's function
      index () at the global scope hid clang::index under `using namespace
      clang; using namespace index;` (clang lib/Index: IndexingContext
      "is not a namespace or class") }
    isType := CpWantTypeOrNs;
    CpWantTypeOrNs := True;
    if sc >= 0 then d := CpLookupIn(sc, CpTok) else d := CpLookup(CpTok);
    CpWantTypeOrNs := isType;
    if (d < 0) then CpError('unknown namespace `' + CpTok + '`');
    if CtDKind[d] = cdkNsAlias then d := CtDTarget[d];
    CpNext;
    CpSkipAttributes;
    CpExpect(';');
    CpAddUsingDirective(CpScope, d);
    Exit;
  end;
  { alias declaration: using X = type; }
  if CpIsIdent and ((CpPeek(1) = '=') or (CpPeek(1) = '__attribute__') or ((CpPeek(1) = '[') and (CpPeek(2) = '['))) then
  begin
    tok := CpP;
    name := CpTok;
    CpNext;
    CpSkipAttributes;
    dep := CpLastVec;     { using V __attribute__ ((vector_size (16))) = int; }
    CpLastVec := 0;
    CpExpect('=');
    Inc(CpInAliasType);
    t := CpParseTypeId;
    if CpLastVec = 0 then CpLastVec := dep;
    t := CpApplyVec(t);
    Dec(CpInAliasType);
    CpExpect(';');
    d := CtDecl(cdkTypedef, CpScope, name, tok);
    CtDType[d] := t;
    if CpClassOfScope(CpScope) >= 0 then CtDAccess[d] := CpAccess;
    CpLastDecl := d;
    Exit;
  end;
  { using-declaration: using A::b, C::d; }
  repeat
    isType := CpAccept('typename');
    sc := CpParseQualifier(dep);
    tok := CpP;
    if CpIs('operator') or CpIs('~') then
    begin
      u := CpParseIdExpr;
      name := CtNStr[u];
    end
    else
    begin
      name := CpTok;
      CpNext;
    end;
    isPack := CpAccept('...');
    if sc >= 0 then d := CpLookupIn(sc, name) else d := -1;
    if isType and (sc = -2) then
    begin
      { `using typename Base::T;`: T names a (dependent) type here }
      u := CtDecl(cdkTypedef, CpScope, name, tok);
      CtDType[u] := CtTyDependent(dep, name, -1);
      if CpClassOfScope(CpScope) >= 0 then CtDAccess[u] := CpAccess;
      Continue;
    end;
    u := CtDecl(cdkUsing, CpScope, name, tok);
    CtDTarget[u] := d;
    if sc = -2 then CtDType[u] := CtTyDependent(dep, name, -1)
    { a template-id qualifier with concrete arguments (`using bf<0,
      int>::f;`): the lookup above saw the pattern; sema takes the member
      of the instance (variant's _Build_FUNs, one using per base) }
    else if (sc >= 0) and (dep >= 0) and (CtTKind[dep] = ctkSpecial) then CtDType[u] := CtTyDependent(dep, name, -1);
    if CpClassOfScope(CpScope) >= 0 then CtDAccess[u] := CpAccess;
    { `using bf<I, T>::f...;`: one using per pack element, on instantiation }
    if isPack then CtDFlags[u] := CtDFlags[u] or cdfPack;
    { inheriting constructors: using Base::Base }
    if (sc >= 0) and (CtSOwner[sc] >= 0) and (CtDName[CtSOwner[sc]] = name) then
      CtDFlags[u] := CtDFlags[u] or cdfCtor
    { `using parent::parent;` with parent an alias of a dependent base
      (gcc iterator-utils list_iterator, wrapper_iterator<T *>): the name
      repeating the qualifier'''s last component names the constructor
      ([class.qual]/2); a concrete one too (gcc rtl-ssa's def_mux:
      `using parent = pointer_mux<def_info, def_node>; using
      parent::parent;`) }
    else if CpQualLastIs(tok, name) then
    begin
      CtDFlags[u] := CtDFlags[u] or cdfCtor;
      { the qualifier's type kept, for sema to find the base it names
        (`using std::string::string;` in a class derived from
        std::string, nlohmann's unit-bson huge_string_t) }
      if (CtDType[u] < 0) and (dep >= 0) then CtDType[u] := dep
      else if (CtDType[u] < 0) and (sc >= 0) and (CtSOwner[sc] >= 0) and
              (CtDKind[CtSOwner[sc]] in [cdkClass, cdkUnion]) then
        CtDType[u] := CtTyClass(CtSOwner[sc]);
    end;
  until not CpAccept(',');
  CpExpect(';');
end;

{ ---------------------------------------------------------------- declarations }

function CpParseDeclaration: Integer;
var n, last, saveExt: Integer;
begin
  Result := -1;
  CpSkipAttributes;
  if CpIs(';') then begin CpNext; Exit; end;
  if CpIs('namespace') then begin CpParseNamespace(False); Exit; end;
  if CpIs('inline') and (CpPeek(1) = 'namespace') then begin CpNext; CpParseNamespace(True); Exit; end;
  if CpIs('using') then begin CpParseUsing; Exit; end;
  if CpIs('template') then begin CpParseTemplateDecl; Exit; end;
  if CpGuideAhead then begin CpParseGuide; Exit; end;
  if CpIs('extern') and (CpPeek(1) = 'template') then
  begin
    CpNext;
    CpExternTpl := True;
    CpParseTemplateDecl;   { extern template: a declaration only }
    CpExternTpl := False;
    Exit;
  end;
  if CpIs('extern') and (CpPeekKind(1) = CXK_STR) then
  begin
    CpNext;
    { "C" / "C++": extern "C++" (all of libstdc++'s <exception>) restores
      C++ linkage inside an extern "C" too }
    saveExt := CpExternC;
    if Pos('C++', CpTok) > 0 then CpExternC := 0 else Inc(CpExternC);
    CpNext;
    if CpIs('{') then
    begin
      CpNext;
      while not CpIs('}') do
      begin
        if CpKind = CXK_EOF then CpError('unterminated extern "C"');
        CpParseDeclaration();
      end;
      CpNext;
    end
    else
    begin
      CpLinkExternOnce := True;
      CpParseDeclaration();
      CpLinkExternOnce := False;
    end;
    CpExternC := saveExt;
    Exit;
  end;
  if CpIs('static_assert') or CpIs('_Static_assert') then
  begin
    n := CpParseSimpleDecl(True);
    if CpTopAsserts < 0 then
    begin
      CpTopAsserts := CtNode(cnkCompound, CtNTok[n]);
      CpTopAssertLast := -1;
    end;
    CtNScope[CtNKid[n]] := CpScope;   { where its names are looked up (CxsCheckTopAsserts) }
    CtAddKid(CpTopAsserts, CtNKid[n], CpTopAssertLast);
    Exit;
  end;
  if (CpIs('asm') or CpIs('__asm__')) and (CpPeek(1) = '(') then
  begin
    CpNext;
    CpSkipGroup;
    CpExpect(';');
    Exit;
  end;
  last := -1;
  Result := CpParseSimpleDecl(True);
end;

{ ---------------------------------------------------------------- the dump }

function CpNodeStr(n: Integer): AnsiString; forward;

function CpKidsStr(n: Integer): AnsiString;
var k: Integer;
begin
  Result := '';
  k := CtNKid[n];
  while k >= 0 do
  begin
    Result := Result + ' ' + CpNodeStr(k);
    k := CtNNext[k];
  end;
end;

function CpOpt(n: Integer): AnsiString;
begin
  if n < 0 then Result := ' -' else Result := ' ' + CpNodeStr(n);
end;

function CpNodeStr(n: Integer): AnsiString;
begin
  if n < 0 then begin Result := '-'; Exit; end;
  case CtNKind[n] of
    cnkCompound: Result := '{' + CpKidsStr(n) + ' }';
    cnkExprStmt: if CtNA[n] < 0 then Result := ';' else Result := CpNodeStr(CtNA[n]) + ';';
    cnkDeclStmt: Result := '(decl' + CpKidsStr(n) + ')';
    cnkVarDecl:
      begin
        Result := '(var ' + CtDName[CtNDecl[n]] + ' ' + CtTypeStr(CtDType[CtNDecl[n]]);
        if CtNA[n] >= 0 then Result := Result + ' init' + CtIntS(CtNIVal[n]) + ' ' + CpNodeStr(CtNA[n]);
        Result := Result + ')';
      end;
    cnkIf:
      begin
        Result := '(if';
        if CtNIVal[n] = 1 then Result := Result + ' constexpr';
        if CtNKid[n] >= 0 then Result := Result + ' init' + CpKidsStr(n);
        Result := Result + CpOpt(CtNA[n]) + CpOpt(CtNB[n]) + CpOpt(CtNC[n]) + ')';
      end;
    cnkWhile: Result := '(while' + CpOpt(CtNA[n]) + CpOpt(CtNB[n]) + ')';
    cnkDo: Result := '(do' + CpOpt(CtNB[n]) + CpOpt(CtNA[n]) + ')';
    cnkFor: Result := '(for' + CpKidsStr(n) + ' ;' + CpOpt(CtNA[n]) + CpOpt(CtNC[n]) + CpOpt(CtNB[n]) + ')';
    cnkRangeFor: Result := '(for ' + CtDName[CtNDecl[n]] + ' ' + CtTypeStr(CtDType[CtNDecl[n]]) + ' :' +
                           CpOpt(CtNA[n]) + CpOpt(CtNB[n]) + ')';
    cnkSwitch: Result := '(switch' + CpOpt(CtNA[n]) + CpOpt(CtNB[n]) + ')';
    cnkCase: Result := '(case' + CpOpt(CtNA[n]) + CpOpt(CtNB[n]) + ')';
    cnkDefault: Result := '(default' + CpOpt(CtNB[n]) + ')';
    cnkBreak: Result := 'break;';
    cnkContinue: Result := 'continue;';
    cnkReturn: Result := '(return' + CpOpt(CtNA[n]) + ')';
    cnkGoto: Result := '(goto ' + CtNStr[n] + ')';
    cnkLabeled: Result := '(label ' + CtNStr[n] + CpOpt(CtNB[n]) + ')';
    cnkTry: Result := '(try' + CpOpt(CtNB[n]) + CpKidsStr(n) + ')';
    cnkHandler:
      begin
        Result := '(catch ';
        if CtNDecl[n] >= 0 then Result := Result + CtDName[CtNDecl[n]] + ' ' + CtTypeStr(CtDType[CtNDecl[n]])
        else Result := Result + '...';
        Result := Result + CpOpt(CtNB[n]) + ')';
      end;
    cnkStaticAssert: Result := '(static_assert' + CpOpt(CtNA[n]) + ' "' + CtNStr[n] + '")';
    cnkAsm: Result := '(asm)';
    cnkIntLit: Result := CtIntS(CtNIVal[n]) + ':' + CtTypeStr(CtNType[n]);
    cnkFloatLit: Result := CtNStr[n] + ':' + CtTypeStr(CtNType[n]);
    cnkCharLit: Result := '''' + CtIntS(CtNIVal[n]) + ''':' + CtTypeStr(CtNType[n]);
    cnkStrLit: Result := '"' + CtNStr[n] + '":' + CtTypeStr(CtNType[n]);
    cnkBoolLit: if CtNIVal[n] = 1 then Result := 'true' else Result := 'false';
    cnkNullptr: Result := 'nullptr';
    cnkThis: Result := 'this';
    cnkName:
      begin
        Result := CtNStr[n];
        if CtNQual[n] >= 0 then
        begin
          if CtSOwner[CtNQual[n]] >= 0 then Result := CtDeclQualName(CtSOwner[CtNQual[n]]) + '::' + Result
          else Result := '::' + Result;
        end
        else if CtNQual[n] = -2 then Result := CtTypeStr(CtNType2[n]) + '::' + Result;
        if CtNTArgs[n] >= 0 then Result := Result + '<' + CtIntS(CtListLen(CtNTArgs[n])) + ' args>';
      end;
    cnkMember:
      begin
        if CtNIVal[n] = 1 then Result := '(-> ' else Result := '(. ';
        Result := Result + CpNodeStr(CtNA[n]) + ' ' + CtNStr[n] + ')';
      end;
    cnkCall: Result := '(call ' + CpNodeStr(CtNA[n]) + CpKidsStr(n) + ')';
    cnkUnary:
      if CtNIVal[n] = 1 then Result := '(post' + CtNOp[n] + ' ' + CpNodeStr(CtNA[n]) + ')'
      else Result := '(' + CtNOp[n] + ' ' + CpNodeStr(CtNA[n]) + ')';
    cnkBinary: Result := '(' + CtNOp[n] + ' ' + CpNodeStr(CtNA[n]) + ' ' + CpNodeStr(CtNB[n]) + ')';
    cnkAssign: Result := '(' + CtNOp[n] + ' ' + CpNodeStr(CtNA[n]) + ' ' + CpNodeStr(CtNB[n]) + ')';
    cnkCond: Result := '(?' + CpOpt(CtNA[n]) + CpOpt(CtNB[n]) + CpOpt(CtNC[n]) + ')';
    cnkComma:
      if CtNIVal[n] = 1 then Result := '(paren ' + CpNodeStr(CtNB[n]) + ')'
      else Result := '(, ' + CpNodeStr(CtNA[n]) + ' ' + CpNodeStr(CtNB[n]) + ')';
    cnkIndex: Result := '([] ' + CpNodeStr(CtNA[n]) + ' ' + CpNodeStr(CtNB[n]) + ')';
    cnkCast:
      begin
        Result := '(cast' + CtIntS(CtNIVal[n]) + ' ' + CtTypeStr(CtNType[n]);
        if CtNA[n] >= 0 then Result := Result + ' ' + CpNodeStr(CtNA[n]);
        Result := Result + CpKidsStr(n) + ')';
      end;
    cnkSizeof, cnkAlignof:
      begin
        if CtNKind[n] = cnkSizeof then Result := '(sizeof ' else Result := '(alignof ';
        if CtNA[n] >= 0 then Result := Result + CpNodeStr(CtNA[n]) else Result := Result + CtTypeStr(CtNType2[n]);
        Result := Result + ')';
      end;
    cnkNew:
      begin
        Result := '(new ' + CtTypeStr(CtNType2[n]);
        if CtNA[n] >= 0 then Result := Result + ' [' + CpNodeStr(CtNA[n]) + ']';
        if CtNList[n] >= 0 then Result := Result + ' placement' + CpKidsStr(CtNList[n]);
        Result := Result + CpKidsStr(n) + ')';
      end;
    cnkDelete: if CtNIVal[n] = 1 then Result := '(delete[] ' + CpNodeStr(CtNA[n]) + ')'
               else Result := '(delete ' + CpNodeStr(CtNA[n]) + ')';
    cnkThrow: Result := '(throw' + CpOpt(CtNA[n]) + ')';
    cnkLambda:
      begin
        Result := '(lambda';
        if CtNIVal[n] = 1 then Result := Result + ' [=]' else if CtNIVal[n] = 2 then Result := Result + ' [&]';
        Result := Result + CpKidsStr(n) + ' ' + CtTypeStr(CtDType[CtLookupHere(CtDInner[CtNDecl[n]], 'operator()')]) +
                  ' ' + CpNodeStr(CtNB[n]) + ')';
      end;
    cnkCapture:
      begin
        if CtNIVal[n] = 1 then Result := '&' + CtNStr[n] else Result := CtNStr[n];
        if CtNA[n] >= 0 then Result := Result + '=' + CpNodeStr(CtNA[n]);
      end;
    cnkInitList: Result := '{init' + CpKidsStr(n) + ' }';
    cnkTypeid: Result := '(typeid' + CpOpt(CtNA[n]) + ')';
    cnkNoexcept: Result := '(noexcept' + CpOpt(CtNA[n]) + ')';
    cnkPackExpand: Result := '(... ' + CpNodeStr(CtNA[n]) + ')';
    cnkFold: Result := '(fold ' + CtNOp[n] + CpOpt(CtNA[n]) + CpOpt(CtNB[n]) + ')';
    cnkSizeofPack: Result := '(sizeof... ' + CtNStr[n] + ')';
    cnkTypeTrait: Result := '(' + CtNStr[n] + CpKidsStr(n) + ')';
    cnkBuiltinCall: Result := '(' + CtNStr[n] + CpKidsStr(n) + ')';
    cnkTypeExpr: Result := '[' + CtTypeStr(CtNType2[n]) + ']';
    cnkStmtExpr: Result := '(stmtexpr ' + CpNodeStr(CtNB[n]) + ')';
    cnkMemInit:
      begin
        if CtNStr[n] <> '' then Result := '(meminit ' + CtNStr[n] else Result := '(meminit ' + CtTypeStr(CtNType2[n]);
        Result := Result + CpKidsStr(n) + ')';
      end;
  else
    Result := '(?' + CtIntS(CtNKind[n]) + ')';
  end;
end;

function CpKindName(k: Integer): AnsiString;
begin
  case k of
    cdkNamespace: Result := 'namespace'; cdkClass: Result := 'class'; cdkUnion: Result := 'union';
    cdkEnum: Result := 'enum'; cdkEnumerator: Result := 'enumerator'; cdkFunc: Result := 'func';
    cdkVar: Result := 'var'; cdkField: Result := 'field'; cdkParam: Result := 'param';
    cdkTypedef: Result := 'typedef'; cdkTemplate: Result := 'template';
    cdkTTypeParm: Result := 'tparam'; cdkTValueParm: Result := 'tvparam'; cdkTTmplParm: Result := 'ttparam';
    cdkUsing: Result := 'using'; cdkNsAlias: Result := 'nsalias'; cdkLabel: Result := 'label';
  else
    Result := '?';
  end;
end;

function CpFlagsStr(d: Integer): AnsiString;
var f: Int64;
begin
  f := CtDFlags[d];
  Result := '';
  if (f and cdfStatic) <> 0 then Result := Result + ' static';
  if (f and cdfExtern) <> 0 then Result := Result + ' extern';
  if (f and cdfInline) <> 0 then Result := Result + ' inline';
  if (f and cdfConstexpr) <> 0 then Result := Result + ' constexpr';
  if (f and cdfVirtual) <> 0 then Result := Result + ' virtual';
  if (f and cdfPure) <> 0 then Result := Result + ' pure';
  if (f and cdfOverride) <> 0 then Result := Result + ' override';
  if (f and cdfFinal) <> 0 then Result := Result + ' final';
  if (f and cdfExplicit) <> 0 then Result := Result + ' explicit';
  if (f and cdfDeleted) <> 0 then Result := Result + ' deleted';
  if (f and cdfDefaulted) <> 0 then Result := Result + ' defaulted';
  if (f and cdfExternC) <> 0 then Result := Result + ' extern-C';
  if (f and cdfMutable) <> 0 then Result := Result + ' mutable';
  if (f and cdfFriend) <> 0 then Result := Result + ' friend';
  if (f and cdfScopedEnum) <> 0 then Result := Result + ' scoped';
  if (f and cdfPack) <> 0 then Result := Result + ' pack';
  if (f and cdfCtor) <> 0 then Result := Result + ' ctor';
  if (f and cdfDtor) <> 0 then Result := Result + ' dtor';
  if (f and cdfConv) <> 0 then Result := Result + ' conv';
  if (f and cdfClosure) <> 0 then Result := Result + ' closure';
  if (f and cdfAnonymous) <> 0 then Result := Result + ' anonymous';
  case CtDAccess[d] of
    ctaPublic: Result := Result + ' public';
    ctaProtected: Result := Result + ' protected';
    ctaPrivate: Result := Result + ' private';
  end;
end;

{ the dump: every declaration of the program's own files, in order }
procedure CpDump;
var d, i, b: Integer; s: AnsiString;
begin
  for d := 0 to CtDN - 1 do
  begin
    if (CtDKind[d] = cdkUsing) and ((CtDFlags[d] and cdfImplicit) <> 0) then Continue;
    if (CtDTok[d] >= 0) and (CtDTok[d] < CxTokN) and not CxFileLower[CxTokFile[CtDTok[d]]] then Continue;
    if CtDKind[d] = cdkParam then Continue;
    { locals appear inside their function's body }
    if (CtDScope[d] >= 0) and ((CtSKind[CtDScope[d]] = cskBlock) or (CtSKind[CtDScope[d]] = cskFunc)) then Continue;
    s := CpKindName(CtDKind[d]) + ' ' + CtDeclQualName(d);
    if CtDType[d] >= 0 then s := s + ' : ' + CtTypeStr(CtDType[d]);
    s := s + CpFlagsStr(d);
    if (CtDKind[d] = cdkClass) and (CtDBases[d] >= 0) then
    begin
      s := s + ' bases';
      for i := 0 to CtListLen(CtDBases[d]) - 1 do
      begin
        b := CtListAt(CtDBases[d], i);
        s := s + ' ' + CtTypeStr(CtBType[b]);
        if CtBVirtual[b] then s := s + '(virtual)';
      end;
    end;
    if (CtDKind[d] = cdkTemplate) and (CtDPattern[d] >= 0) then
      s := s + ' of ' + CpKindName(CtDKind[CtDPattern[d]]) + ' with ' + CtIntS(CtListLen(CtDTParams[d])) + ' params';
    if (CtDPattern[d] >= 0) and (CtDKind[d] <> cdkTemplate) then
      s := s + ' specializes ' + CtDeclQualName(CtDPattern[d]);
    if CtDKind[d] = cdkUsing then
    begin
      if CtDTarget[d] >= 0 then s := s + ' -> ' + CtDeclQualName(CtDTarget[d]) else s := s + ' -> ?';
    end;
    if CtDLinkName[d] <> '' then s := s + ' asm(' + CtDLinkName[d] + ')';
    WriteLn(s);
    if (CtDKind[d] = cdkFunc) and (CtDBody[d] >= 0) then
    begin
      if CtNList[CtDBody[d]] >= 0 then WriteLn('  inits', CpKidsStr(CtNList[CtDBody[d]]));
      WriteLn('  ', CpNodeStr(CtDBody[d]));
    end
    else if ((CtDKind[d] = cdkVar) or (CtDKind[d] = cdkField) or (CtDKind[d] = cdkEnumerator)) and (CtDBody[d] >= 0) then
      WriteLn('  = ', CpNodeStr(CtDBody[d]));
  end;
  if CpTopAsserts >= 0 then WriteLn('asserts', CpKidsStr(CpTopAsserts));
end;

{ ---------------------------------------------------------------- entry }

procedure CxxParse17(var src: AnsiString; const mainNm: AnsiString);
begin
  CxSrc := src;
  CxTokN := 0; CxFileN := 0;
  CxLex(mainNm);
  CtReset;
  CpP := 0;
  CpSplitN := 0;
  CpAltScope := -1;
  SetLength(CpAltOf, 0);
  CpParamParent := -1;
  CpScope := CtGlobal;
  CpAccess := ctaNone;
  CpTDepth := 0;
  CpDeferN := 0;
  CpNoGt := 0;
  CpExternC := 0;
  CpLastDecl := -1;
  CpLastSpecOf := -1;
  CpTopAsserts := -1;
  CpTopAssertLast := -1;
  while CpKind <> CXK_EOF do
    CpParseDeclaration;
end;
