{ ============================================================================
  cxx_template.inc -- C++17 templates on the model of cxx_ast.inc:
  argument deduction ([temp.deduct.call]), substitution, and the
  specialization of a function template's declaration. Workstream B.

  Entry points:
    CxtDeduce(tmpl, explicitTArgs, args): Integer
      a CtA list binding every template parameter of tmpl (in order; a pack
      binds a kind-4 arg whose CtAType is a CtA list), deduced from the
      argument NODES args (typed by sema) against the pattern's parameter
      types; -1 with CxtWhy when deduction fails.
    CxtSpecialize(tmpl, targs): Integer
      the specialization's declaration, memoized per (tmpl, targs): a
      cdkFunc decl with CtDPattern = tmpl, CtDTArgs = targs, cdfInstantiated
      and CtDType = the pattern's type with the arguments substituted. Its
      body is not instantiated here (CxtInstantiateFunc, later, once the
      winner of overload resolution is known).
    CxtInstantiateFunc(spec): Boolean
      the body of a specialization or of a class template instance's member
      function, deep-copied from the pattern under the arguments (below);
      for an instance's static data member, its initializer (CtDBody).
    CxtSubstType(t): Integer
      t with every template parameter bound by the context stack replaced
      by its argument. CxtPushCtx(tmplParams, targs) / CxtPopCtx manage the
      stack; a parameter is looked up by (CtDDepth, CtDIndex).

  A template's parameters are the CtL list CtDTParams[tmpl], or when that is
  -1, the template-parameter decls of its scope CtDInner[tmpl] in order.
  A type parameter's default argument is its CtDType (-1 = none).

  Not yet: partial ordering of function templates, class template argument
  deduction, deduction from a braced-init-list, non-type parameters deduced
  from array bounds, template template parameters deduced from arguments.
  ============================================================================ }

type
  TCxtIntArr = array of Integer;
  TCxtArgEval = function(n: Integer; var v: Int64): Boolean;
  TCxtArgEntity = function(e: Integer): Integer;
  TCxtDecltype = function(e, scope: Integer): Integer;
  TCxtResolve = function(t: Integer): Integer;

var
  { class instances whose members are being cloned (CxtInstantiateClass):
    not laid out until complete (CxbClass) }
  CxtCloningCls: array of Integer;
  CxtCloningN: Integer = 0;
  { set while a member function's signature is substituted or resolved
    (CxtCloneMembers, CxsPrepClass): there CxtInstantiateClass leaves an
    instance that nests CxtSelfNestMax of its own template's instances
    incomplete (CxtSelfNest). A use (a call's type) resolves it outside }
  CxtSigCtx: Boolean = False;
  { the templates of the classes whose member signatures CxsPrepClass is
    resolving (with CxtCloningTmpl: a template recursing through them) }
  CxtPrepTmpl: array of Integer;
  CxtPrepN: Integer = 0;
  CxtSelfNestMax: Integer = 2;
  CxtWhy: AnsiString = '';
  CxtPackIdx: Integer = -1;   { >= 0: substituting element CxtPackIdx of a pack expansion }
  { a substitution met something ill-formed (a member type that does not
    exist): SFINAE removes the candidate. Set, never cleared, by CxtSubstType. }
  CxtSubstFailed: Boolean = False;
  { set by constexpr evaluation when a sizeof's operand, substituted
    outside a body, was ill-formed (sizeof (F::_p), F without _p): the value
    argument holding it fails its substitution (CxtSubstArgs) }
  CxtSizeofIllFormed: Boolean = False;
  { evaluates a non-type template argument's expression under the context
    (cxx_constexpr.inc installs CxeEval with CxeInstallHooks); nil folds
    literals only }
  CxtArgEval: TCxtArgEval = nil;
  { the function or variable a non-type template argument names (add_cb,
    &add_cb, &var), or -1; installed beside CxtArgEval }
  CxtArgEntity: TCxtArgEntity = nil;
  { the type of decltype(e) for an instantiated expression, its names
    looked up from scope; -1 when it is still dependent (sema installs
    CxsDecltypeIn); nil leaves it decltype }
  CxtDecltypeOf: TCxtDecltype = nil;
  { an alignas operand of an instance's member, analysed in scope and
    folded: the alignment it asks, 0 for none (sema installs
    CxsAlignEvalIn); nil asks nothing }
  CxtAlignEval: TCxtDecltype = nil;
  { t with its non-dependent specializations instantiated (sema installs
    CxsResolveT); nil leaves types as they are }
  CxtResolveHook: TCxtResolve = nil;
  { sema's resolution of a type an explicit specialization's argument
    names (CxsResolveT) }
  CxtSpecArgResolve: TCxtResolve = nil;
  { [over.over] for a value template argument naming an overload set: the
    function of the parameter's type (sema installs CxsAddrOfOverload) }
  CxtAddrOfHook: TCxtDecltype = nil;
  { > 0 while a function body is being instantiated: CxiNode's maps are
    this instantiation's, so a decltype's expression can be cloned }
  CxiInBody: Integer = 0;
  { > 0 while CxiInBody is held at 0 with a body's instantiation still in
    flight (CxeName evaluating a static member's initializer): a function
    instantiated meanwhile must save and restore that body's maps }
  CxiInBodyHeld: Integer = 0;
  { >= 0 while a class instance's bases are substituted: a decltype base
    (__and_ : decltype(__and_fn<_Bn...>(0))) is resolved on its own, its
    names looked up from this (the pattern's) scope }
  CxiBaseScope: Integer = -1;
  { >= 0: an unanalysed name in a folded template argument is looked up
    from this scope (a specialization's FLEXIBLE_PRECISION) }
  CxtFoldScope: Integer = -1;
  { the scope the parser saw the template argument being folded in
    (CtNScope of its top node): the last place CxeTemplateName looks an
    unresolved name up }
  CxtArgNodeScope: Integer = -1;
  CxtSubstDepth: Integer = 0;
  { > 0: sema errors only mark CxtProbeFailed (a decltype tried in isolation) }
  CxtProbe: Integer = 0;
  CxtProbeFailed: Boolean = False;
  CxtRibActive: array of Integer;       { classes whose decltype bases are being resolved }
  CxtRibActiveN: Integer = 0;
  CxiDtActive: array of Integer;        { decltype nodes being evaluated in isolation }
  CxiDtActiveKey: array of AnsiString;  { ... and the arguments each is evaluated under }
  CxiDtActiveN: Integer = 0;
  CxtTmplClassMemo: array of Integer;   { template scope -> its class's inner scope (-2 unknown) }
  { the binding stack: parameter lists and their argument lists }
  CxtCtxN: Integer = 0;
  { the binding stack below this is hidden: a class instance's members see
    only its own arguments and its enclosing templates', not those of the
    body that happened to name it (Q<F>::ne inside a member template g<F>,
    whose F has ne's T's depth and index) }
  CxtCtxBase: Integer = 0;
  CxtCtxParams, CxtCtxArgs: array of Integer;
  { CxtSpecialize's memo }
  CxtSpecN: Integer = 0;
  CxtSpecTmpl, CxtSpecDecl: array of Integer;
  CxtSpecEpoch: array of Integer;   { CtClassSpecEpoch when the entry was made }
  CxtSpecKey: array of AnsiString;
  { a class template's specialization keyed before the template was
    defined (by what it is written as, 'S...'): the instance key it will
    have (CxtEarlyInst) and that key (CxtEarlyKey); its instance, once
    made, keeps the early key (CxtInstEarlyKey, by decl) }
  CxtEarlyN: Integer = 0;
  CxtEarlyInst, CxtEarlyKey: array of AnsiString;
  CxtInstEarlyKey: array of AnsiString;
  { the deduction in progress: one slot per template parameter }
  CxtDedN: Integer = 0;
  CxtSynthN: Integer = 0;   { synthesized types for partial ordering }
  CxtOrdering: Integer = 0;   { > 0 while partial ordering substitutes synthesized arguments }
  CxtDedParam, CxtDedType: array of Integer;   { CtD of the parameter; the deduced type or -1 }
  CxtDedVal: array of Int64;
  CxtDedHasVal: array of Boolean;
  CxtDedPack: array of Integer;                { a pack: the CtL list of deduced types, built up }
  CxtDedEnt: TCxtIntArr;   { an entity value argument's function or variable, -1 }
  { CxtDedPush / CxtDedPop: the deduction in progress, kept across a
    substitution that may deduce something else in the same slots }
  CxtDedStkI: array of Integer;
  CxtDedStkV: array of Int64;
  CxtDedStkIN: Integer = 0;
  CxtDedStkVN: Integer = 0;

procedure CxtDedPush;
var i: Integer;
begin
  if CxtDedStkIN + 5 * CxtDedN + 1 >= Length(CxtDedStkI) then SetLength(CxtDedStkI, (CxtDedStkIN + 5 * CxtDedN + 1) * 2 + 64);
  if CxtDedStkVN + CxtDedN >= Length(CxtDedStkV) then SetLength(CxtDedStkV, (CxtDedStkVN + CxtDedN) * 2 + 64);
  for i := 0 to CxtDedN - 1 do begin
    CxtDedStkI[CxtDedStkIN] := CxtDedParam[i];
    CxtDedStkI[CxtDedStkIN + 1] := CxtDedType[i];
    CxtDedStkI[CxtDedStkIN + 2] := CxtDedPack[i];
    CxtDedStkI[CxtDedStkIN + 3] := Ord(CxtDedHasVal[i]);
    CxtDedStkI[CxtDedStkIN + 4] := CxtDedEnt[i];
    CxtDedStkIN := CxtDedStkIN + 5;
    CxtDedStkV[CxtDedStkVN] := CxtDedVal[i];
    CxtDedStkVN := CxtDedStkVN + 1;
  end;
  CxtDedStkI[CxtDedStkIN] := CxtDedN;
  CxtDedStkIN := CxtDedStkIN + 1;
end;

procedure CxtDedPop;
var i, n: Integer;
begin
  CxtDedStkIN := CxtDedStkIN - 1;
  n := CxtDedStkI[CxtDedStkIN];
  CxtDedN := n;
  SetLength(CxtDedParam, n + 1); SetLength(CxtDedType, n + 1);
  SetLength(CxtDedVal, n + 1); SetLength(CxtDedHasVal, n + 1); SetLength(CxtDedPack, n + 1); SetLength(CxtDedEnt, n + 1);
  CxtDedStkIN := CxtDedStkIN - 5 * n;
  CxtDedStkVN := CxtDedStkVN - n;
  for i := 0 to n - 1 do begin
    CxtDedParam[i] := CxtDedStkI[CxtDedStkIN + 5 * i];
    CxtDedType[i] := CxtDedStkI[CxtDedStkIN + 5 * i + 1];
    CxtDedPack[i] := CxtDedStkI[CxtDedStkIN + 5 * i + 2];
    CxtDedHasVal[i] := CxtDedStkI[CxtDedStkIN + 5 * i + 3] <> 0;
    CxtDedEnt[i] := CxtDedStkI[CxtDedStkIN + 5 * i + 4];
    CxtDedVal[i] := CxtDedStkV[CxtDedStkVN + i];
  end;
end;

{ ---- parameters and contexts ---- }

function CxtParams(tmpl: Integer): Integer;
var m, n, k: Integer;
begin
  if CtDTParams[tmpl] >= 0 then begin Result := CtDTParams[tmpl]; Exit; end;
  n := 0;
  if CtDInner[tmpl] >= 0 then begin
    m := CtSFirst[CtDInner[tmpl]];
    while m >= 0 do begin
      if (CtDKind[m] = cdkTTypeParm) or (CtDKind[m] = cdkTValueParm) or (CtDKind[m] = cdkTTmplParm) then n := n + 1;
      m := CtDNextInScope[m];
    end;
  end;
  Result := CtList(n);
  k := 0;
  if CtDInner[tmpl] >= 0 then begin
    m := CtSFirst[CtDInner[tmpl]];
    while m >= 0 do begin
      if (CtDKind[m] = cdkTTypeParm) or (CtDKind[m] = cdkTValueParm) or (CtDKind[m] = cdkTTmplParm) then begin
        CtListSet(Result, k, m); k := k + 1;
      end;
      m := CtDNextInScope[m];
    end;
  end;
  CtDTParams[tmpl] := Result;
end;

procedure CxtPushCtx(params, targs: Integer);
begin
  if CxtCtxN >= Length(CxtCtxParams) then begin
    SetLength(CxtCtxParams, CxtCtxN * 2 + 8); SetLength(CxtCtxArgs, CxtCtxN * 2 + 8);
  end;
  CxtCtxParams[CxtCtxN] := params; CxtCtxArgs[CxtCtxN] := targs;
  CxtCtxN := CxtCtxN + 1;
end;

procedure CxtPopCtx;
begin
  if CxtCtxN > 0 then CxtCtxN := CxtCtxN - 1;
end;

{ the argument bound to template parameter decl p, innermost context first, or -1 }
function CxtBound(p: Integer): Integer;
var c, i, q, k, n, l: Integer;
begin
  Result := -1;
  for c := CxtCtxN - 1 downto CxtCtxBase do
    for i := 0 to CtListLen(CxtCtxParams[c]) - 1 do begin
      q := CtListAt(CxtCtxParams[c], i);
      if (q = p) or ((CtDDepth[q] = CtDDepth[p]) and (CtDIndex[q] = CtDIndex[p]) and (CtDKind[q] = CtDKind[p])) then begin
        if i < CtListLen(CxtCtxArgs[c]) then Result := CtListAt(CxtCtxArgs[c], i);
        { a class instance's arguments are flat (H<int, int, long> for
          <R, A...>): a trailing pack parameter is bound to the rest, as
          one pack argument (deduction binds kind 4 itself) }
        if ((CtDFlags[q] and cdfPack) <> 0) and (i = CtListLen(CxtCtxParams[c]) - 1) and
           ((Result < 0) or (CtAKind[Result] <> 4)) and (CxtCtxArgs[c] >= 0) then begin
          n := CtListLen(CxtCtxArgs[c]) - i;
          if n < 0 then n := 0;
          l := CtList(n);
          for k := 0 to n - 1 do CtListSet(l, k, CtListAt(CxtCtxArgs[c], i + k));
          Result := CtArg(4, l, -1, -1, 0);
        end;
        Exit;
      end;
    end;
end;

{ CxtBound for parameter decl p itself, not one at its depth and index
  (another template's): -1 when p is not bound }
function CxtBoundExact(p: Integer): Integer;
var c, i, k, n, l: Integer;
begin
  Result := -1;
  for c := CxtCtxN - 1 downto CxtCtxBase do
    for i := 0 to CtListLen(CxtCtxParams[c]) - 1 do
      if CtListAt(CxtCtxParams[c], i) = p then begin
        if i < CtListLen(CxtCtxArgs[c]) then Result := CtListAt(CxtCtxArgs[c], i);
        if ((CtDFlags[p] and cdfPack) <> 0) and (i = CtListLen(CxtCtxParams[c]) - 1) and
           ((Result < 0) or (CtAKind[Result] <> 4)) and (CxtCtxArgs[c] >= 0) then begin
          n := CtListLen(CxtCtxArgs[c]) - i;
          if n < 0 then n := 0;
          l := CtList(n);
          for k := 0 to n - 1 do CtListSet(l, k, CtListAt(CxtCtxArgs[c], i + k));
          Result := CtArg(4, l, -1, -1, 0);
        end;
        Exit;
      end;
end;

{ ---- substitution ---- }

{ ---- gcc's type-yielding trait builtins (ctkTrait) ---- }

{ t without cv; an array's cv sits on its element type }
function CxtNoCv(t: Integer): Integer;
begin
  if CtTKind[t] = ctkArray then Result := CtTyArray(CxtNoCv(CtTSub[t]), CtTN[t])
  else Result := CtUnqual(t);
end;

{ [defns.referenceable]: an object type, a function type without cv or
  ref-qualifier, or a reference }
function CxtReferenceable(t: Integer): Boolean;
var u: Integer;
begin
  if CtIsRef(t) then begin Result := True; Exit; end;
  u := CtUnqual(t);
  if CtTKind[t] = ctkFunc then Result := (CtTCv[t] = 0) and (CtTRefQ[t] = 0)
  else Result := not ((CtTKind[u] = ctkBuiltin) and (CtTB[u] = ctbVoid));
end;

{ an unscoped enum without a fixed type: int when every enumerator fits
  in it and one is negative, unsigned int when none is negative and all
  fit in it, else long / unsigned long }
function CxtEnumUnderlying(ed: Integer): Integer;
var m, e: Integer; lo, hi: Int64;
begin
  if CtDTarget[ed] >= 0 then begin Result := CtDTarget[ed]; Exit; end;
  if (CtDFlags[ed] and cdfScopedEnum) <> 0 then begin Result := CtTBuiltin[ctbInt]; Exit; end;
  lo := 0; hi := 0;
  { the enum's scope holds its enumerators, or for an unscoped enum the
    using-entries that name them (the enumerators live in the enclosing
    scope); sema has folded their values into CtDIVal }
  m := -1;
  if CtDInner[ed] >= 0 then m := CtSFirst[CtDInner[ed]];
  while m >= 0 do begin
    e := -1;
    if CtDKind[m] = cdkEnumerator then e := m
    else if (CtDKind[m] = cdkUsing) and (CtDTarget[m] >= 0) and (CtDKind[CtDTarget[m]] = cdkEnumerator) then e := CtDTarget[m];
    if e >= 0 then begin
      if CtDIVal[e] < lo then lo := CtDIVal[e];
      if CtDIVal[e] > hi then hi := CtDIVal[e];
    end;
    m := CtDNextInScope[m];
  end;
  if lo < 0 then begin
    if (lo >= -2147483648) and (hi <= 2147483647) then Result := CtTBuiltin[ctbInt] else Result := CtTBuiltin[ctbLong];
  end else begin
    if hi <= 4294967295 then Result := CtTBuiltin[ctbUInt] else Result := CtTBuiltin[ctbULong];
  end;
end;

function CxtTypeTrait(const name: AnsiString; types: Integer): Integer;
var t, u: Integer;
begin
  Result := -1;
  if CtListLen(types) < 1 then begin CxtWhy := name + ' without operands'; Exit; end;
  t := CtListAt(types, 0);
  u := CtUnqual(t);
  if (Copy(name, 1, 7) = '_Vector') or (name = '_Complex') then begin
    Result := CtTyTrait(name, CtListFrom([u], 1));
    Exit;
  end;
  if name = '__underlying_type' then begin
    if CtTKind[u] = ctkEnum then Result := CxtEnumUnderlying(CtTDecl[u])
    else CxtWhy := '__underlying_type of a non-enum';
  end
  else if name = '__remove_cv' then begin
    if CtIsRef(t) then Result := t else Result := CxtNoCv(t);
  end
  else if name = '__remove_reference' then Result := CtNonRef(t)
  else if name = '__remove_cvref' then Result := CxtNoCv(CtNonRef(t))
  else if name = '__remove_pointer' then begin
    if CtTKind[u] = ctkPtr then Result := CtTSub[u] else Result := t;
  end
  else if name = '__remove_extent' then begin
    if CtTKind[u] = ctkArray then Result := CtTSub[u] else Result := t;
  end
  else if name = '__remove_all_extents' then begin
    Result := t;
    while CtTKind[CtUnqual(Result)] = ctkArray do Result := CtTSub[CtUnqual(Result)];
  end
  else if name = '__add_pointer' then begin
    { [meta.trans.ptr]: a pointer to the referred type, to a referenceable
      type or to void; a function type with cv or a ref-qualifier stays }
    if CtIsRef(t) then Result := CtTyPtr(CtTSub[t])
    else if CxtReferenceable(t) or ((CtTKind[u] = ctkBuiltin) and (CtTB[u] = ctbVoid)) then Result := CtTyPtr(t)
    else Result := t;
  end
  else if name = '__add_lvalue_reference' then begin
    if CxtReferenceable(t) then Result := CtTyLRef(t) else Result := t;
  end
  else if name = '__add_rvalue_reference' then begin
    if CxtReferenceable(t) then Result := CtTyRRef(t) else Result := t;
  end
  else if name = '__decay' then begin
    t := CtNonRef(t); u := CtUnqual(t);
    if CtTKind[u] = ctkArray then Result := CtTyPtr(CtTSub[u])
    else if CtTKind[u] = ctkFunc then Result := CtTyPtr(u)
    else Result := u;
  end
  else
    CxtWhy := 'the trait ' + name + ' is not evaluated yet';
end;

function CxlClosureOf(fn: Integer): Integer; forward;
function CxtSubstList(l: Integer): Integer; forward;
function CxtSubstArgs(l: Integer): Integer; forward;
function CxtInstantiateClass(tmpl, targs: Integer): Integer; forward;
function CxtSubstType(t: Integer): Integer; forward;

{ does any type of type list l depend on a template parameter? }
function CxtArgsTypesDependent(l: Integer): Boolean;
var i: Integer;
begin
  Result := False;
  for i := 0 to CtListLen(l) - 1 do
    if CtIsDependent(CtListAt(l, i)) then begin Result := True; Exit; end;
end;

function CxtArgsDependent(l: Integer): Boolean;
var i, a: Integer;
begin
  Result := False;
  for i := 0 to CtListLen(l) - 1 do begin
    a := CtListAt(l, i);
    { an argument not deduced yet (a deduction's partial context) is not known }
    if a < 0 then begin Result := True; Exit; end;
    if ((CtAKind[a] = 1) and CtIsDependent(CtAType[a])) or ((CtAKind[a] = 4) and CxtArgsDependent(CtAType[a])) or
       { a template template parameter not substituted (S<B> in
         `template <template <typename> class B> struct S`): S<B> was
         instantiated as a class of its own, and B<S> (S's injected name)
         was another RC than the base B<S<B>> (llvm IntrusiveRefCntPtrTest's
         SimpleRefCounted, `: Base<SimpleRefCounted> (RHS)`) }
       ((CtAKind[a] = 3) and (CtADecl[a] >= 0) and (CtDKind[CtADecl[a]] = cdkTTmplParm)) or
       { a member template of a class template's pattern, each instance
         having its own (llvm Orc WrapperFunction<Sig>'s alias template
         ResultSerializer as a template template argument) }
       ((CtAKind[a] = 3) and (CtAType[a] < 0) and CtPatternMemberTemplate(CtADecl[a])) then begin
      Result := True; Exit;
    end;
  end;
end;

{ CxtArgsDependent, but an argument not filled in yet (-1) is no
  dependence: a default template argument is substituted while the later
  parameters are still unset, and may name only the earlier ones
  (googletest's IsContainerTest<C, Iterator = decltype(
  declval<const C &>().begin()), ...>). Only there: mid-deduction an unset
  slot is an argument not deduced yet (std::function's __invoke_r) }
var CxtDefaultArgs: Integer = -1;   { the argument list a type parameter's default is substituted under (deduction) }
function CxtArgsDependentSoFar(l: Integer): Boolean;
var i, a: Integer;
begin
  if (l < 0) or (l <> CxtDefaultArgs) then begin Result := CxtArgsDependent(l); Exit; end;
  Result := False;
  for i := 0 to CtListLen(l) - 1 do begin
    a := CtListAt(l, i);
    if a < 0 then Continue;
    if ((CtAKind[a] = 1) and CtIsDependent(CtAType[a])) or ((CtAKind[a] = 4) and CxtArgsDependent(CtAType[a])) or
       { a template template parameter not substituted (S<B> in
         `template <template <typename> class B> struct S`): S<B> was
         instantiated as a class of its own, and B<S> (S's injected name)
         was another RC than the base B<S<B>> (llvm IntrusiveRefCntPtrTest's
         SimpleRefCounted, `: Base<SimpleRefCounted> (RHS)`) }
       ((CtAKind[a] = 3) and (CtADecl[a] >= 0) and (CtDKind[CtADecl[a]] = cdkTTmplParm)) then begin
      Result := True; Exit;
    end;
  end;
end;

{ the class decl a (non-dependent) type names: a class, or a template-id,
  which is instantiated; -1 for anything else }
function CxtAliasOf(tmpl: Integer): Integer; forward;

function CxtClassOf(t: Integer): Integer;
var u, r: Integer;
begin
  Result := -1;
  if t < 0 then Exit;
  u := CtUnqual(t);
  if CtTKind[u] = ctkClass then Result := CtTDecl[u]
  else if (CtTKind[u] = ctkSpecial) and not CxtArgsDependent(CtTList[u]) and
          (CtDPattern[CtTDecl[u]] >= 0) and (CtDKind[CtDPattern[CtTDecl[u]]] <> cdkTypedef) then
    Result := CxtInstantiateClass(CtTDecl[u], CtTList[u])
  else if (CtTKind[u] = ctkSpecial) and (CtTList[u] >= 0) and not CxtArgsDependent(CtTList[u]) and
          (CxtAliasOf(CtTDecl[u]) >= 0) then begin
    { an alias template's specialization (true_type is
      __bool_constant<true>): the class it denotes }
    r := CxtSubstType(u);
    { only progress is followed: substitution that left an alias
      specialization (its arguments not all known) would come back here
      forever (gcc's rtl-ssa, std::function) }
    if r >= 0 then begin
      r := CtUnqual(r);
      if CtTKind[r] = ctkClass then Result := CtTDecl[r]
      else if (CtTKind[r] = ctkSpecial) and (CxtAliasOf(CtTDecl[r]) < 0) then Result := CxtClassOf(r);
    end;
  end;
end;

{ member `name` of class cls, found in cls or (depth first) its bases; -1 }
procedure CxtResolveInstanceBases(cls: Integer); forward;

{ the class of base entry b of a class. A base written with a member of
  a class template instance that was not instantiated yet (llvm's
  GraphTraits<DomTreeNode *> : DomTreeGraphTraitsBase<DomTreeNode,
  DomTreeNode::const_iterator>) kept `typename NB<int>::const_iterator`, a
  dependent type, so the base was no class and po_iterator's default
  SmallPtrSet<typename GraphTraits<GraphT>::NodeRef, 8> failed: the
  instance lost that argument and its operator== took no po_iterator.
  Substituted again it is concrete, and kept }
{ the bases being substituted here, outermost first: one met again
  inside its own substitution is the pattern's base reached through its
  own argument (llvm ConstantLog2<N> : integral_constant<size_t,
  ConstantLog2<N / 2>::value + 1>, its value's type asked while N / 2 is
  folded), which asked again without end (WholeProgramDevirt.cpp). An
  instance's chain (<8>, <4>, ...) goes through each instance's own base }
var CxtBaseSubstB: array[0..63] of Integer;
    CxtBaseSubstN: Integer = 0;
function CxtBaseClassOf(b: Integer): Integer;
var t, k: Integer; failed: Boolean; why: AnsiString;
begin
  { ...and one met again while CxtClassOf instantiates it below: the
    instance's arguments fold through a static member found through this
    base (llvm DIETest overflowed the stack in CxtMemberDecl (..., 'value')) }
  Result := -1;
  for k := 0 to CxtBaseSubstN - 1 do if CxtBaseSubstB[k] = b then Exit;
  if CxtBaseSubstN > High(CxtBaseSubstB) then Exit;
  CxtBaseSubstB[CxtBaseSubstN] := b; Inc(CxtBaseSubstN);
  Result := CxtClassOf(CtBType[b]);
  Dec(CxtBaseSubstN);
  if (Result >= 0) or (CtBType[b] < 0) or (CtTKind[CtUnqual(CtBType[b])] <> ctkSpecial) then Exit;
  if CxtBaseSubstN > High(CxtBaseSubstB) then Exit;
  CxtBaseSubstB[CxtBaseSubstN] := b; Inc(CxtBaseSubstN);
  failed := CxtSubstFailed; why := CxtWhy;
  t := CxtSubstType(CtBType[b]);
  Dec(CxtBaseSubstN);
  if not CxtSubstFailed and (t >= 0) and not CtIsDependent(t) then
  begin
    Result := CxtClassOf(t);
    if Result >= 0 then CtBType[b] := t;
  end;
  CxtSubstFailed := failed; CxtWhy := why;
end;

function CxtMemberDecl(cls: Integer; const name: AnsiString): Integer;
var i, b: Integer;
begin
  Result := -1;
  if (cls < 0) or (CtDInner[cls] < 0) then Exit;
  Result := CtLookupHere(CtDInner[cls], name);
  if Result >= 0 then Exit;
  CxtResolveInstanceBases(cls);
  for i := 0 to CtListLen(CtDBases[cls]) - 1 do begin
    b := CxtBaseClassOf(CtListAt(CtDBases[cls], i));
    if b >= 0 then Result := CxtMemberDecl(b, name);
    if Result >= 0 then Exit;
  end;
end;

{ is the lookup of member `name` in cls ambiguous: not declared in cls,
  and two of its bases (or one base's own bases) find different
  declarations ([class.member.lookup]/6)? One declaration reached on two
  paths (a static member, a virtual base) counts as found once }
function CxtMemberAmbiguous(cls: Integer; const name: AnsiString): Boolean;
var i, b, d, first: Integer;
begin
  Result := False;
  if (cls < 0) or (CtDInner[cls] < 0) then Exit;
  if CtLookupHere(CtDInner[cls], name) >= 0 then Exit;
  CxtResolveInstanceBases(cls);
  first := -1;
  for i := 0 to CtListLen(CtDBases[cls]) - 1 do begin
    b := CxtBaseClassOf(CtListAt(CtDBases[cls], i));
    if b < 0 then Continue;
    if CxtMemberAmbiguous(b, name) then begin Result := True; Exit; end;
    d := CxtMemberDecl(b, name);
    if d < 0 then Continue;
    if (first >= 0) and (d <> first) then begin Result := True; Exit; end;
    first := d;
  end;
end;

function CxtValueParamNamed(const name: AnsiString): Integer; forward;
function CxtValueParamOfNode(e: Integer): Integer; forward;

{ e names a bound non-type template parameter (N): its value }
function CxtBoundValueName(e: Integer; var v: Int64): Boolean;
var p, a: Integer;
begin
  Result := False;
  if (CtNKind[e] <> cnkName) or (CtNQual[e] <> -1) or (CtNTArgs[e] >= 0) then Exit;
  p := CxtValueParamOfNode(e);
  if p < 0 then Exit;
  a := CxtBound(p);
  if (a < 0) or (CtAKind[a] <> 2) then Exit;
  { an argument still an expression has no value yet }
  if (CtANode[a] >= 0) and (CtNKind[CtANode[a]] <> cnkIntLit) and (CtNKind[CtANode[a]] <> cnkBoolLit) and
     (CtNKind[CtANode[a]] <> cnkCharLit) then Exit;
  v := CtAVal[a];
  { a literal argument is its own value: a char pack element (`Char... C`,
    fmt's string_literal<Char, ':', ' '>) had CtAVal 0 }
  if (CtANode[a] >= 0) and (CtNKind[CtANode[a]] in [cnkIntLit, cnkBoolLit, cnkCharLit]) then v := CtNIVal[CtANode[a]];
  Result := True;
end;

{ the value of a non-type template argument's expression, when it can be
  known: a literal, a bound parameter, or what CxtArgEval says }
{ a non-type template argument that names a function or a variable
  (`template <int (*Cb)(int *, A)>` given add_cb): CtADecl is the entity }
function CxtIsEntityArg(a: Integer): Boolean;
begin
  Result := (a >= 0) and (CtAKind[a] = 2) and (CtADecl[a] >= 0) and
            ((CtDKind[CtADecl[a]] = cdkFunc) or (CtDKind[CtADecl[a]] = cdkVar) or
             (CtDKind[CtADecl[a]] = cdkField));
end;

{ the type an `auto` non-type template parameter takes from value
  argument a: its own type, or its expression's; sizeof and alignof are
  size_t; an unanalysed literal is an int }
function CxtDependent(t: Integer): Boolean; forward;
function CxtAutoArgType(a: Integer): Integer;
var e, t: Integer;
begin
  Result := CtTBuiltin[ctbInt];
  if a < 0 then Exit;
  if (CtAType[a] >= 0) and (CtTKind[CtUnqual(CtAType[a])] <> ctkAuto) then begin Result := CtUnqual(CtAType[a]); Exit; end;
  e := CtANode[a];
  if e < 0 then Exit;
  if (CtNKind[e] = cnkSizeof) or (CtNKind[e] = cnkAlignof) then Result := CtTBuiltin[ctbULong]
  else if (CtNType[e] >= 0) and (CtTKind[CtUnqual(CtNType[e])] <> ctkAuto) then Result := CtUnqual(CtNType[e])
  else if (CtNKind[e] <> cnkIntLit) and Assigned(CxtDecltypeOf) then
  begin
    { an expression sema has not analysed: its type as decltype gives it
      (a prvalue's own type). `alignTo<static_cast<uint8_t> (128)>` took
      int, so llvm MathExtras' alignTo<A> computed in int, not uint8_t,
      and its result did not wrap (MathExtras.AlignTo) }
    t := CxtDecltypeOf(e, CtNScope[e]);
    if (t >= 0) and (CtTKind[CtUnqual(CtNonRef(t))] <> ctkAuto) and not CxtDependent(t) then
      Result := CtUnqual(CtNonRef(t));
  end;
end;

function CxsNodeDependent(n: Integer; depth: Integer): Boolean; forward;   { cxx_sema.inc }
var
  CxeWhy: AnsiString = '';   { why a constant evaluation failed (cxx_constexpr.inc sets it) }

function CxtFoldArg(a: Integer): Integer;
var e, d, sNs: Integer; v: Int64; ok, sf, pf: Boolean;
begin
  Result := a;
  if (CtAKind[a] <> 2) or (CtANode[a] < 0) then Exit;
  if CxtIsEntityArg(a) then Exit;
  e := CtANode[a];
  { `&C::m`, m a non-static data member: a pointer to member, an entity
    (mangled XadL_Z...E), never the number its offset folds to: every
    such argument was 0, so `this->*M` read the first member }
  if (CtNKind[e] = cnkUnary) and (CtNOp[e] = '&') and (CtNA[e] >= 0) and (CtNKind[CtNA[e]] = cnkName) then begin
    d := CtADecl[a];
    if d < 0 then d := CtNDecl[CtNA[e]];
    if (d >= 0) and (CtDKind[d] = cdkField) then begin
      if CtADecl[a] < 0 then Result := CtArg(2, CtAType[a], e, d, 0);
      Exit;
    end;
  end;
  if (CtNKind[e] = cnkIntLit) or (CtNKind[e] = cnkBoolLit) or (CtNKind[e] = cnkCharLit) then v := CtNIVal[e]
  else begin
    sNs := CxtArgNodeScope;
    if CtNScope[e] >= 0 then CxtArgNodeScope := CtNScope[e];
    ok := CxtBoundValueName(e, v) or (Assigned(CxtArgEval) and CxtArgEval(e, v));
    { not analysed yet: a cast has its type already, so CxtArgExprType never
      asked for its operand's, and a member call in it stayed unresolved:
      `I<(int) E ().g ()>::v` was 0. Analysed now, and tried again }
    if (not ok) and ((CtNKind[e] in [cnkCast, cnkComma, cnkBinary, cnkUnary, cnkMember, cnkIndex, cnkCond]) or
        ((CtNKind[e] = cnkCall) and (CtNDecl[e] < 0))) and
       (CxtCtxN = 0) and (CxiInBody = 0) and Assigned(CxtDecltypeOf) and Assigned(CxtArgEval) and
       not CxsNodeDependent(e, 0) then
    begin
      { a probe: a name only its own scope knows (fmt's `FMT_ENABLE_IF
        (check)`, a template parameter) is no error of the program's }
      sf := CxtSubstFailed; pf := CxtProbeFailed;
      CxtProbeFailed := False;
      Inc(CxtProbe);
      d := CxtDecltypeOf(e, CtNScope[e]);
      Dec(CxtProbe);
      if CxtProbeFailed then d := -1;
      CxtSubstFailed := sf; CxtProbeFailed := pf;
      if (d >= 0) and not CxtDependent(d) then ok := CxtArgEval(e, v);
    end;
    CxtArgNodeScope := sNs;
  end;
  if (CtNKind[e] = cnkIntLit) or (CtNKind[e] = cnkBoolLit) or (CtNKind[e] = cnkCharLit) then
  else if not ok then
  begin
    if PxxDbgEnabled('cxe.why') then
      writeln(StdErr, '[cxe.why] template argument, node kind ', CtNKind[e], ' `', CtNStr[e], '` at token ', CtNTok[e], ' not folded (ctx ', CxtCtxN, ', body ', CxiInBody, '): ', CxeWhy);
    { not a value: perhaps an entity, which the argument then carries
      (it was an IntLit 0 before, every callback the same instance) }
    if (CtADecl[a] < 0) and Assigned(CxtArgEntity) then begin
      d := CxtArgEntity(e);
      if d >= 0 then Result := CtArg(2, CtAType[a], e, d, 0);
    end;
    Exit;
  end
  else begin
    { the value replaces the expression, so the argument is a literal now }
    e := CtNode(cnkIntLit, CtNTok[CtANode[a]]);
    CtNIVal[e] := v; CtNType[e] := CtNType[CtANode[a]];
  end;
  Result := CtArg(2, CtAType[a], e, CtADecl[a], v);
end;

{ the number of arguments the template parameter pack called name is
  bound to in the context, -1 when it is not bound to a pack }
function CxiPackOf(const name: AnsiString): Integer; forward;

{ the length of the pack called name: a template parameter pack bound in
  the context, else a function parameter pack of the body being
  instantiated. Without the second, `integral_constant<size_t, sizeof...
  (ap)>` in a body (ap a function parameter pack) was never folded, its
  `value` undeclared in C, and make_index_sequence<sizeof... (ap) - 1>
  deduced nothing (llvm STLExtras' all_of_zip) }
function CxtPackLenNamed(const name: AnsiString): Integer;
var c, i, q, a: Integer;
begin
  Result := -1;
  for c := CxtCtxN - 1 downto CxtCtxBase do
    for i := 0 to CtListLen(CxtCtxParams[c]) - 1 do
    begin
      q := CtListAt(CxtCtxParams[c], i);
      if (CtDName[q] <> name) or ((CtDFlags[q] and cdfPack) = 0) then Continue;
      a := CxtBound(q);
      if (a >= 0) and (CtAKind[a] = 4) then Result := CtListLen(CtAType[a]);
      Exit;
    end;
  Result := CxiPackOf(name);
end;

function CxtLiteralNode(e: Integer): Boolean;
begin
  Result := (e < 0) or (CtNKind[e] = cnkIntLit) or (CtNKind[e] = cnkBoolLit) or (CtNKind[e] = cnkCharLit);
end;

{ does expression e hold a logical || or && }
function CxtNodeHasLogical(e, depth: Integer): Boolean;
var k: Integer;
begin
  Result := False;
  if (e < 0) or (depth > 64) then Exit;
  if (CtNKind[e] = cnkBinary) and ((CtNOp[e] = '||') or (CtNOp[e] = '&&')) then begin Result := True; Exit; end;
  if CxtNodeHasLogical(CtNA[e], depth + 1) or CxtNodeHasLogical(CtNB[e], depth + 1) or
     CxtNodeHasLogical(CtNC[e], depth + 1) then begin Result := True; Exit; end;
  k := CtNKid[e];
  while k >= 0 do begin
    if CxtNodeHasLogical(k, depth + 1) then begin Result := True; Exit; end;
    k := CtNNext[k];
  end;
end;

{ the qualifier types of the names in expression e (`Q<...>::value`) that
  are dependent: one found when dep, or else each substituted under the
  current context, True when one of them fails ([temp.deduct]/7: every
  type in the expression is substituted, a skipped || operand's too) }
function CxtNodeQualTypes(e, depth: Integer; dep: Boolean): Boolean;
var k, sv: Integer; f: Boolean;
begin
  Result := False;
  if (e < 0) or (depth > 64) then Exit;
  if (CtNKind[e] = cnkName) and (CtNType2[e] >= 0) and CxtDependent(CtNType2[e]) then begin
    if dep then begin Result := True; Exit; end;
    f := CxtSubstFailed;
    CxtSubstFailed := False;
    sv := CxtSubstType(CtNType2[e]);
    Result := CxtSubstFailed or (sv < 0);
    CxtSubstFailed := f;
    if Result then Exit;
  end;
  if CxtNodeQualTypes(CtNA[e], depth + 1, dep) or CxtNodeQualTypes(CtNB[e], depth + 1, dep) or
     CxtNodeQualTypes(CtNC[e], depth + 1, dep) then begin Result := True; Exit; end;
  k := CtNKid[e];
  while k >= 0 do begin
    if CxtNodeQualTypes(k, depth + 1, dep) then begin Result := True; Exit; end;
    k := CtNNext[k];
  end;
end;

{ an expression of literals and operators alone, with no name, type or
  template argument in it: (256), (2048 * 64) after the preprocessor (gcc
  tree.h's extended_tree<WIDEST_INT_MAX_PRECISION>). It folds anywhere, so
  a template argument written as one is not value-dependent }
function CxtNamespaceConstNode(e: Integer): Boolean; forward;

function CxtClosedNode(e, depth: Integer): Boolean;
var k: Integer;
begin
  Result := True;
  if e < 0 then Exit;
  Result := False;
  if depth > 64 then Exit;
  if CxtLiteralNode(e) then begin Result := True; Exit; end;
  { a cast of a closed operand to a concrete builtin type (gcc's
    UNKNOWN_LOCATION, ((location_t) 0), as int_hash's Empty) }
  if (CtNKind[e] = cnkCast) and (CtNType[e] >= 0) and (CtTKind[CtNType[e]] = ctkBuiltin) and
     (CtNType2[e] < 0) and (CtNTArgs[e] < 0) and (CtNDecl[e] < 0) then begin
    k := CtNKid[e];
    while k >= 0 do begin
      if not CxtClosedNode(k, depth + 1) then Exit;
      k := CtNNext[k];
    end;
    Result := CxtClosedNode(CtNA[e], depth + 1) and CxtClosedNode(CtNB[e], depth + 1);
    Exit;
  end;
  { sizeof... (T) names its pack in CtNStr alone: closed it folded with no
    context (base integral_constant<size_t, sizeof... (T)> of
    std::tuple_size<tuple<T...>>, whose value was then never defined) }
  { an enumerator or constant no template encloses is closed inside an
    expression too, as it is alone: `Last - First + 1` and
    `static_cast<size_t> (InlineCostFeatureIndex::NumberOfFeatures)` as
    std::array's bound counted as dependent under every context, and the
    constraints on tuple's and optional's constructors were never
    checked: two viable, ambiguous (llvm InstrProf.cpp, MLInlineAdvisor) }
  if (CtNKind[e] = cnkName) and (CtNTArgs[e] < 0) and CxtNamespaceConstNode(e) then begin Result := True; Exit; end;
  { an arithmetic of closed operands, typed by sema already (`Last + 1`) }
  if ((CtNKind[e] = cnkBinary) or (CtNKind[e] = cnkUnary)) and (CtNDecl[e] < 0) and (CtNTArgs[e] < 0) and
     (CtNType2[e] < 0) and ((CtNType[e] < 0) or (CtTKind[CtUnqual(CtNType[e])] in [ctkBuiltin, ctkEnum])) then begin
    Result := CxtClosedNode(CtNA[e], depth + 1) and CxtClosedNode(CtNB[e], depth + 1);
    Exit;
  end;
  if (CtNKind[e] = cnkName) or (CtNKind[e] = cnkSizeofPack) or (CtNType[e] >= 0) or (CtNType2[e] >= 0) or
     (CtNTArgs[e] >= 0) or (CtNDecl[e] >= 0) then Exit;
  if not (CxtClosedNode(CtNA[e], depth + 1) and CxtClosedNode(CtNB[e], depth + 1) and
          CxtClosedNode(CtNC[e], depth + 1)) then Exit;
  k := CtNKid[e];
  while k >= 0 do begin
    if not CxtClosedNode(k, depth + 1) then Exit;
    k := CtNNext[k];
  end;
  Result := True;
end;

{ a name sema resolved to an enumerator or a variable of namespace scope
  (int_hash<machine_mode, E_VOIDmode, E_BLKmode>, gcc's vec_info::mode_set):
  it means the same under any context, so it is not value-dependent. Since
  such names are resolved where written (2c8647828e), hash_set's member
  hash_table<Traits, Lazy> was keyed once by the int_hash instance and once
  by the template-id, two hash_tables whose iterators did not convert
  (gcc tree-vect-stmts.cc: no viable function for a call to `iterator`) }
function CxtNamespaceConstNode(e: Integer): Boolean;
var d, k: Integer;
begin
  Result := False;
  if (e < 0) or (CtNKind[e] <> cnkName) then Exit;
  d := CtNDecl[e];
  { a name sema has not met (an argument inside a template-id): looked up
    from where it was written }
  if (d < 0) and (CtNTArgs[e] < 0) then begin
    if CtNQual[e] >= 0 then d := CpLookupIn(CtNQual[e], CtNStr[e])
    else if (CtNQual[e] = -1) and (CtNScope[e] >= 0) then d := CpLookupFrom(CtNScope[e], CtNStr[e]);
    k := 0;
    while (d >= 0) and (CtDKind[d] = cdkUsing) and (CtDTarget[d] >= 0) and (k < 8) do begin d := CtDTarget[d]; Inc(k); end;
  end;
  if (d < 0) or not ((CtDKind[d] = cdkEnumerator) or (CtDKind[d] = cdkVar)) then Exit;
  Result := (CtDScope[d] >= 0) and ((CtSKind[CtDScope[d]] = cskNamespace) or
            ((CtSKind[CtDScope[d]] = cskEnum) and (CtSParent[CtDScope[d]] >= 0) and
             (CtSKind[CtSParent[CtDScope[d]]] = cskNamespace)));
  { ...and a static member (or a member enum's enumerator) of a class no
    template encloses: `struct PN { static constexpr unsigned K = 3;
    typedef std::array<uint64_t, K> AA; }`. Taken as dependent under a
    context, PN::AA never keyed as its instance: std::optional<PN::AA>'s
    _Tp was not the array its constructors deduce, every converting
    constructor stayed viable (llvm MicrosoftDemangle,
    PointerAuthQualifierNode::ArgArray) }
  if Result or (CtDScope[d] < 0) then Exit;
  k := CtDScope[d];
  if CtSKind[k] = cskEnum then k := CtSParent[k];
  if (k < 0) or (CtSKind[k] <> cskClass) then Exit;
  while k >= 0 do begin
    if CtSKind[k] = cskTemplate then Exit;
    if (CtSKind[k] = cskClass) and (CtSOwner[k] >= 0) and
       ((CtDFlags[CtSOwner[k]] and cdfInstantiated) <> 0) then Exit;
    if CtSKind[k] = cskNamespace then begin Result := True; Exit; end;
    k := CtSParent[k];
  end;
end;

{ CtIsDependent, and also: a non-type template argument that is still an
  expression (N, __is_integral(T), is_int<T>::value) and so is folded only
  under a context }
{ is class d nested (at any depth) in a class template's pattern: a
  member of every instance, so a type naming it depends on the arguments
  (hash_map<K, V>::hash_entry as hash_table's Descriptor) }
function CxtNestedInPattern(d: Integer): Boolean;
begin
  Result := CpNestedInPattern(d);
end;

{ a member alias template's pattern naming its enclosing template (the
  injected class name, or a parameter that is not the alias's own):
  `template <class C> using vbw = wr<bj, C>;` in bj<K> }
var CxtAliasOuterOff: Integer = 0;

function CxtAliasNamesOuter(ty, own, depth: Integer): Boolean;
var i, a: Integer;
begin
  Result := False;
  if (ty < 0) or (depth > 16) then Exit;
  case CtTKind[ty] of
    ctkTParam: Result := (CtTDecl[ty] >= 0) and (CtDScope[CtTDecl[ty]] <> own);
    ctkPtr, ctkLRef, ctkRRef, ctkArray, ctkPack: Result := CxtAliasNamesOuter(CtTSub[ty], own, depth + 1);
    ctkMemPtr: Result := CxtAliasNamesOuter(CtTSub[ty], own, depth + 1) or CxtAliasNamesOuter(CtTSub2[ty], own, depth + 1);
    ctkFunc: begin
      Result := CxtAliasNamesOuter(CtTSub[ty], own, depth + 1);
      for i := 0 to CtListLen(CtTList[ty]) - 1 do
        if not Result then Result := CxtAliasNamesOuter(CtListAt(CtTList[ty], i), own, depth + 1);
    end;
    ctkSpecial: begin
      if CtTList[ty] < 0 then begin Result := True; Exit; end;
      for i := 0 to CtListLen(CtTList[ty]) - 1 do begin
        a := CtListAt(CtTList[ty], i);
        if (CtAKind[a] = 1) and CxtAliasNamesOuter(CtAType[a], own, depth + 1) then begin Result := True; Exit; end;
      end;
    end;
  end;
end;

{ CxtLiteralNode of argument a's folded form, folding before CtANode is read:
  CxtFoldArg may grow the argument arrays (see CxtFoldsToNonLiteral) }
function CxtFoldsToLiteral(a: Integer): Boolean;
var f: Integer;
begin
  f := CxtFoldArg(a);
  Result := CxtLiteralNode(CtANode[f]);
end;

function CxtDependent(t: Integer): Boolean;
var i, a: Integer;
begin
  Result := CtIsDependent(t);
  if Result or (t < 0) then Exit;
  case CtTKind[t] of
    { a class or enum nested in a template's pattern: the instance has its
      own (opt_mode<T>::from_int, gcc machmode.h, whose constructor
      opt_mode (from_int) otherwise kept the pattern's enum and lost to
      template<U> opt_mode (const U &)) }
    ctkClass, ctkEnum: Result := CxtNestedInPattern(CtTDecl[t]);
    ctkSpecial: begin
      { the injected class name: X<its own parameters> }
      if CtTList[t] < 0 then begin Result := True; Exit; end;
      { a member template of a class template's pattern, even with concrete
        arguments: `template<class C> struct impl : na {}; impl<int> m;` in
        tree<V> is a member of the current instantiation. Instantiated
        while the pattern was parsed, impl<int>'s base na stayed al<V *>
        for every tree<X> (libstdc++'s _Rb_tree_impl, whose _Node_allocator
        base was still `rebind<...>::other`: std::map's copy constructor
        found no _S_select_on_copy in jsoncpp). Not a member alias template:
        an instance's members name those as written (tuple's
        _ImplicitCtor<...> constraints) }
      if (CtTDecl[t] >= 0) and (CtDKind[CtTDecl[t]] = cdkTemplate) and (CxtAliasOf(CtTDecl[t]) < 0) and
         CxtNestedInPattern(CtTDecl[t]) then begin
        Result := True; Exit;
      end;
      { a member alias template whose pattern names the enclosing template
        is a member of the current instantiation too: left as written, the
        instance's member function `g (vbw<char> *)` kept the pattern's
        type, resolved once for whichever instance came first (nlohmann's
        to_binary_vector lambda `vector_binary_writer<uint8_t> &` in a
        with_array_t<std::deque> json had no viable call) }
      if (CxtAliasOuterOff = 0) and (CtTDecl[t] >= 0) and (CtDKind[CtTDecl[t]] = cdkTemplate) and (CxtAliasOf(CtTDecl[t]) >= 0) and
         CxtNestedInPattern(CtTDecl[t]) and
         CxtAliasNamesOuter(CtDType[CxtAliasOf(CtTDecl[t])], CtDInner[CtTDecl[t]], 0) then begin
        Result := True; Exit;
      end;
      for i := 0 to CtListLen(CtTList[t]) - 1 do begin
        a := CtListAt(CtTList[t], i);
        { a value argument naming no template parameter folds outside any
          substitution (`wirs<Y::s, false>`, gcc's WIDE_INT_REF_FOR
          (rtx_mode_t) = wide_int_ref_storage<wi::int_traits<rtx_mode_t>::
          is_sign_extended, ...> in plain code): not dependent. Under a
          context it would fold against the current bindings, so there a
          name stays dependent }
        if ((CtAKind[a] = 2) and not CxtLiteralNode(CtANode[a]) and not CxtClosedNode(CtANode[a], 0) and
            not CxtIsEntityArg(a) and not CxtNamespaceConstNode(CtANode[a]) and
            not ((CxtCtxN = 0) and CxtFoldsToLiteral(a) and
                 { `true || is_convertible<decltype (C ...), void>::value`
                   folds with no context, but its skipped operand names
                   a parameter and is still substituted (t2<const char
                   (&)[2]> fails, g++) }
                 not (CxtNodeHasLogical(CtANode[a], 0) and CxtNodeQualTypes(CtANode[a], 0, True)))) or
           ((CtAKind[a] = 1) and CxtDependent(CtAType[a])) then begin Result := True; Exit; end;
      end;
    end;
    ctkPtr, ctkLRef, ctkRRef: Result := CxtDependent(CtTSub[t]);
    ctkArray: Result := (CtTN[t] <= -2) or CxtDependent(CtTSub[t]);
    ctkMemPtr: Result := CxtDependent(CtTSub[t]) or CxtDependent(CtTSub2[t]);
    ctkFunc: begin
      Result := (CtTN[t] <= -2) or CxtDependent(CtTSub[t]);
      for i := 0 to CtListLen(CtTList[t]) - 1 do
        if CxtDependent(CtListAt(CtTList[t], i)) then begin Result := True; Exit; end;
    end;
  end;
end;

{ the typedef an alias template stands for, or -1. A member template of
  a class template instance is a clone whose CtDPattern is the member
  template itself: look through it }
function CxtAliasOf(tmpl: Integer): Integer;
var p: Integer;
begin
  Result := -1;
  if (tmpl < 0) or (CtDKind[tmpl] <> cdkTemplate) then Exit;
  p := CtDPattern[tmpl];
  if (p >= 0) and (CtDKind[p] = cdkTemplate) then p := CtDPattern[p];
  if (p >= 0) and (CtDKind[p] = cdkTypedef) then Result := p;
end;

function CxtPushEnclosing(s: Integer): Integer; forward;

{ typename Q::name (with targs: Q::template name<targs>) once Q is known:
  the member type, or a substitution failure }
{ the class cls or a base of it whose injected class name is name
  (typename basic_ostream<C>::ios_base): -1 when none }
function CxtInjectedClass(cls: Integer; const name: AnsiString): Integer;
var i, b: Integer;
begin
  Result := -1;
  if cls < 0 then Exit;
  if CtDName[cls] = name then begin Result := cls; Exit; end;
  for i := 0 to CtListLen(CtDBases[cls]) - 1 do begin
    b := CxtClassOf(CtBType[CtListAt(CtDBases[cls], i)]);
    if b >= 0 then Result := CxtInjectedClass(b, name);
    if Result >= 0 then Exit;
  end;
end;

function CxtCompleteArgs(tmpl, targs: Integer): Integer; forward;

function CxtFriendCopyClass(x: Integer): Integer; forward;

{ the scope whose class instances bind a template's enclosing arguments:
  its own, or for a friend template defined in a class template instance
  that instance's (the friend itself lives in the namespace) }
function CxtTmplEnclosing(tmpl: Integer): Integer;
var fc: Integer;
begin
  Result := CtDScope[tmpl];
  if (tmpl < 0) or (CtDKind[tmpl] <> cdkTemplate) or ((CtDFlags[tmpl] and cdfInstantiated) = 0) then Exit;
  fc := CxtFriendCopyClass(tmpl);
  if (fc >= 0) and (CtDInner[fc] >= 0) then Result := CtDInner[fc];
end;

{ is scope s concrete code: no template's parameters on its chain (a
  class template instance's members are concrete wherever they sit) }
function CxtConcreteScope(s: Integer): Boolean;
var p: Integer;
begin
  Result := False;
  while s >= 0 do
  begin
    if (CtSKind[s] = cskClass) and (CtSOwner[s] >= 0) and ((CtDFlags[CtSOwner[s]] and cdfInstantiated) <> 0) then Break;
    if CtSKind[s] = cskTemplate then
    begin
      p := CtSFirst[s];
      while p >= 0 do
      begin
        if (CtDKind[p] = cdkTTypeParm) or (CtDKind[p] = cdkTValueParm) or (CtDKind[p] = cdkTTmplParm) then Exit;
        p := CtDNextInScope[p];
      end;
    end;
    s := CtSParent[s];
  end;
  Result := True;
end;

{ CxtInstantiateClass's nesting, and for a member clone whose type is
  being substituted the nesting it started at (0: none) }
var CxtClassInstDepth: Integer = 0;
    CxtCloneDepth: array of Integer;

function CxtCloneDepthOf(m: Integer): Integer;
begin
  Result := 0;
  if (m >= 0) and (m < Length(CxtCloneDepth)) then Result := CxtCloneDepth[m];
end;

function CxtMemberType0(q: Integer; const name: AnsiString; targs: Integer; t: Integer): Integer;
var c, m, inst, pushed: Integer;
begin
  { on a failure: what is known, substituted (sema reports it) }
  Result := CtTyDependent(q, name, targs);
  c := CxtClassOf(q);
  if c < 0 then begin
    CxtSubstFailed := True; CxtWhy := CtTypeStr(q) + ' is not a class'; Exit;
  end;
  m := CxtMemberDecl(c, name);
  { the member typedef being declared is not in scope in its own type-id:
    `using reference = typename scc_iterator::reference;` names the
    base's (llvm's scc_iterator over iterator_facade_base). Found as
    itself, with no type yet, `*I` had none, and binding it to `const
    std::vector<NodeRef> &` found no viable vector (SCCIteratorTest) }
  { ...but one asked for by another class's instantiation that its own
    type started (`typedef Map<K, int, Modifying<K>> **ExtraData;`, Map's
    `using ExtraData = typename Config::ExtraData;`, llvm ValueMapTest):
    still to come, so the qualified name stays for sema to resolve once
    it has its type. The base's ExtraData was taken, and no constructor
    of the map took the pointer }
  if (m >= 0) and (CtDKind[m] = cdkTypedef) and (CtDType[m] < 0) and (CtDScope[m] = CtDInner[c]) and
     (CxtCloneDepthOf(m) > 0) and (CxtClassInstDepth > CxtCloneDepthOf(m)) then Exit;
  if (m >= 0) and (CtDKind[m] = cdkTypedef) and (CtDType[m] < 0) and (CtDScope[m] = CtDInner[c]) then begin
    CxtResolveInstanceBases(c);
    m := -1;
    for inst := 0 to CtListLen(CtDBases[c]) - 1 do
      if m < 0 then begin
        pushed := CxtClassOf(CtBType[CtListAt(CtDBases[c], inst)]);
        if pushed >= 0 then m := CxtMemberDecl(pushed, name);
      end;
  end;
  { in a typename-specifier a class's own name is its injected class name,
    not its constructor (std::ios_base declares ios_base()) }
  if (targs < 0) and ((m < 0) or (CtDKind[m] = cdkFunc) or (CtDKind[m] = cdkTemplate) and
     (CtDPattern[m] >= 0) and (CtDKind[CtDPattern[m]] = cdkFunc)) then begin
    inst := CxtInjectedClass(c, name);
    if inst >= 0 then m := inst;
  end;
  if m < 0 then begin
    CxtSubstFailed := True; CxtWhy := 'no member ' + name + ' in ' + CtDName[c]; Exit;
  end;
  { a template-id names the member template, not an instance of it the
    scope holds under the same name (__alloc_traits<A>'s rebind<pair>
    found its rebind<_Rb_tree_node> made earlier: std::map's _ValPtr was
    the node pointer, and _Node_traits fell back to its primary) }
  if (targs >= 0) and ((CtDKind[m] = cdkClass) or (CtDKind[m] = cdkUnion)) and
     ((CtDFlags[m] and cdfInstantiated) <> 0) and (CtDPattern[m] >= 0) and
     (CtDKind[CtDPattern[m]] = cdkTemplate) then
    m := CtDPattern[m];
  case CtDKind[m] of
    { a non-dependent template-id it names is its instance (`typedef
      wide_int result_type` in gcc's binary_traits partial specialization,
      wide_int = generic_wide_int<wide_int_storage> written before
      instantiation): one type with the argument's, `wide_int *` against
      divmod_trunc's WI_BINARY_RESULT (T1, T2) * }
    cdkTypedef: begin
      Result := CtDType[m];
      { a typedef of a decltype written outside any template (`using
        difference_type = std::size_t;` after doctest's `typedef
        decltype (sizeof (void *)) size_t;`): its type now. Left as the
        decltype it counted as dependent, std::iterator_traits' __void_t
        partial specialization never matched, and an iterator's
        iterator_category was "a dependent name outside a template
        instantiation" (nlohmann unit-user_defined_input) }
      if (Result >= 0) and (CtTKind[CtUnqual(Result)] = ctkDecltype) and Assigned(CxtDecltypeOf) and
         CxtConcreteScope(CtDScope[m]) then
      begin
        inst := CxtDecltypeOf(CtTN[CtUnqual(Result)], CtDScope[m]);
        if (inst >= 0) and not CxtDependent(inst) and (CtTKind[CtUnqual(CtNonRef(inst))] <> ctkAuto) then
          Result := CtTyCv(inst, CtTCv[Result] or CtTCv[inst]);
      end;
      if (Result >= 0) and (CtTKind[CtUnqual(Result)] = ctkSpecial) and (CtTList[CtUnqual(Result)] >= 0) and
         (CxtAliasOf(CtTDecl[CtUnqual(Result)]) < 0) and not CxtDependent(Result) then begin
        inst := CxtInstantiateClass(CtTDecl[CtUnqual(Result)], CtTList[CtUnqual(Result)]);
        if inst >= 0 then Result := CtTyCv(CtTyClass(inst), CtTCv[Result]);
      end;
    end;
    cdkClass, cdkUnion: Result := CtTyClass(m);
    cdkEnum: Result := CtTyEnum(m);
    cdkTemplate: begin
      if targs < 0 then begin CxtSubstFailed := True; CxtWhy := name + ' needs template arguments'; Exit; end;
      if CxtAliasOf(m) >= 0 then begin
        { the alias may name the enclosing instance's parameters too }
        pushed := CxtPushEnclosing(CtDScope[m]);
        { defaulted alias parameters too (variant's __accepted_type<_Tp,
          typename = enable_if_t<__not_self<_Tp>>>), SFINAE when one fails }
        if CtListLen(targs) < CtListLen(CxtParams(m)) then begin
          targs := CxtCompleteArgs(m, targs);
          if CxtSubstFailed then begin
            while pushed > 0 do begin CxtPopCtx; pushed := pushed - 1; end;
            Result := CtTyDependent(q, name, targs);
            Exit;
          end;
        end;
        CxtPushCtx(CxtParams(m), targs);
        Result := CxtSubstType(CtDType[CxtAliasOf(m)]);
        CxtPopCtx;
        while pushed > 0 do begin CxtPopCtx; pushed := pushed - 1; end;
      end else begin
        inst := CxtInstantiateClass(m, targs);
        if inst >= 0 then Result := CtTyClass(inst) else Result := CtTySpecial(m, targs);
      end;
    end;
  else
    CxtSubstFailed := True; CxtWhy := name + ' in ' + CtDName[c] + ' is not a type';
  end;
end;

{ member type name of class q: CxtMemberType0's answer. A member alias of a
  class no template makes (a local class in a lambda) is concrete as
  written, but what it names may be a template-id or decltype the parser
  could not type (fmt's FMT_STRING class, `using char_type =
  remove_cvref_t<decltype (s[0])>`, read through format_string_char<S> in
  a function template's default argument Char). It looks dependent only
  because it is untyped: resolved here as sema would, or Char stayed the
  alias and the instance was mangled from the decltype expression (Dt ix
  ... with a `?` for the literal, a C-stage stray token; fmt xchar-test) }
function CxtMemberType(q: Integer; const name: AnsiString; targs: Integer; t: Integer): Integer;
var c, r: Integer;
begin
  Result := CxtMemberType0(q, name, targs, t);
  if (Result < 0) or not Assigned(CxtResolveHook) then Exit;
  if not (CtTKind[CtUnqual(Result)] in [ctkSpecial, ctkDecltype]) then Exit;
  c := CxtClassOf(q);
  if (c < 0) or ((CtDFlags[c] and cdfInstantiated) <> 0) or (CtDPattern[c] >= 0) then Exit;
  r := CxtResolveHook(Result);
  if r >= 0 then Result := r;
end;

{ a template parameter's default argument: the parser keeps it in
  CtDBody (a type handle, or a value's expression node); hand-built
  templates in CtDType for a type parameter. -1 for none }
function CxtTypeDefault(p: Integer): Integer;
begin
  Result := -1;
  if CtDKind[p] <> cdkTTypeParm then Exit;
  if CtDType[p] >= 0 then Result := CtDType[p] else Result := CtDBody[p];
end;

{ an array bound the parser left as an expression (CtTN = -2 - node),
  folded under the context; -2 - node again when it cannot be yet }
function CxiNode(n: Integer): Integer; forward;
function CxiScope(s: Integer): Integer; forward;

function CxiNodeFresh(n: Integer): Integer; forward;

{ the template parameters an array bound being copied may name
  (CxtArrayBound, CxiTParam), else -1 }
var CxiBoundParams: Integer = -1;

function CxtArrayBound(t: Integer): Integer;
var a, e, sb: Integer;
begin
  Result := CtTN[t];
  if Result > -2 then Exit;
  a := CxtFoldArg(CtArg(2, -1, -2 - Result, -1, 0));
  if CxtLiteralNode(CtANode[a]) then Result := CtAVal[a]
  else if CxtCtxN > CxtCtxBase then begin
    { not foldable yet (`_M_storage[sizeof(_Tp)]` in __aligned_membuf<rec>,
      made while rec is still being parsed: gcc pair-fusion.cc's
      std::list<access_record>::iterator inside access_record): the bound
      substituted, for sema to evaluate once rec is complete. The
      pattern's own expression named _Tp, and the node was 0 bytes }
    { outside a body being cloned, the clone maps are whatever the last
      clone left: a member's bound (char buffer[std::max ({sizeof (Ts)
      ...})]) of U<char, Big> and of U<short> was one node, and both
      instances, and llvm json::Value's storage, took the size of
      whichever was evaluated with the arguments bound last }
    sb := CxiBoundParams;
    CxiBoundParams := CxtCtxParams[CxtCtxN - 1];
    if CxiInBody = 0 then e := CxiNodeFresh(-2 - Result)
    else e := CxiNode(-2 - Result);
    CxiBoundParams := sb;
    if e >= 0 then Result := -2 - e;
  end;
end;

{ a vector_size operand no literal arithmetic gives: its value (a named
  constant), or -2 - node when it waits for template arguments }
function CxtVecBound(e: Integer): Integer;
var a: Integer;
begin
  Result := -2 - e;
  a := CxtFoldArg(CtArg(2, -1, e, -1, 0));
  if CxtLiteralNode(CtANode[a]) then Result := Integer(CtAVal[a]);
  if Result = 0 then Result := -1;
end;

{ the template's own parameters as an argument list: X inside its own
  template means X<params> (the injected class name, which the parser
  gives as CtTySpecial(X, -1)) }
function CxtOwnArgs(tmpl: Integer): Integer;
var params, i, p, e, a: Integer;
begin
  params := CxtParams(tmpl);
  Result := CtList(CtListLen(params));
  for i := 0 to CtListLen(params) - 1 do begin
    p := CtListAt(params, i);
    if CtDKind[p] = cdkTValueParm then begin
      e := CtNode(cnkName, CtDTok[p]); CtNStr[e] := CtDName[p];
      CtNQual[e] := -1; CtNTArgs[e] := -1; CtNDecl[e] := p;
      if (CtDFlags[p] and cdfPack) <> 0 then begin
        a := CtNode(cnkPackExpand, CtDTok[p]); CtNA[a] := e; e := a;
      end;
      CtListSet(Result, i, CtArg(2, CtDType[p], e, -1, 0));
    end else if (CtDKind[p] = cdkTTmplParm) and ((CtDFlags[p] and cdfPack) = 0) then
      { a template template parameter: a template argument naming it, which
        substitution maps to the bound template (hash_table<D, Lazy,
        Allocator>'''s injected name keyed differently from hash_table<D> with
        the default xcallocator, so its copy constructor took another
        instance: gcc hash-map.h:151) }
      CtListSet(Result, i, CtArg(3, -1, -1, p, 0))
    else if (CtDFlags[p] and cdfPack) <> 0 then
      CtListSet(Result, i, CtArg(1, CtTyPack(CtTyTParam(p)), -1, -1, 0))
    else
      CtListSet(Result, i, CtArg(1, CtTyTParam(p), -1, -1, 0));
  end;
end;


{ d, a class nested in a class template's pattern (O<C>::sentry), as the
  instance the current context's arguments make (O<char>::sentry): -1 when
  d is not nested in a pattern, or the arguments are not all bound }
var CxtNIDepth: Integer = 0;

function CxtNestedInstance(d: Integer): Integer;
var s, o, ts, tmpl, params, args, i, a: Integer;
begin
  Result := -1;
  if (d < 0) or (CtDName[d] = '') then Exit;
  s := CtDScope[d];
  if (s < 0) or (CtSKind[s] <> cskClass) then Exit;
  o := CtSOwner[s];
  if o < 0 then Exit;
  ts := CtDScope[o];
  if (ts >= 0) and (CtSKind[ts] = cskTemplate) and (CtSOwner[ts] >= 0) and (CtDPattern[CtSOwner[ts]] = o) then begin
    tmpl := CtSOwner[ts];
    params := CxtParams(tmpl);
    args := CtList(CtListLen(params));
    for i := 0 to CtListLen(params) - 1 do begin
      a := CxtBound(CtListAt(params, i));
      if a < 0 then Exit;
      CtListSet(args, i, a);
    end;
    { a member template of a class template's pattern: the enclosing
      instance's copy of it, whose members have the outer arguments
      (googlemock's ReturnAction<R>::Impl<U>::State in a member of
      ReturnAction<DIInliningInfo>::Impl<...>: the pattern's Impl<U>
      left State's `const R &` as R) }
    if (CxtNIDepth < 32) and (CtDScope[tmpl] >= 0) and (CtSKind[CtDScope[tmpl]] = cskClass) then begin
      Inc(CxtNIDepth);
      i := CxtNestedInstance(tmpl);
      Dec(CxtNIDepth);
      if (i >= 0) and (i <> tmpl) and (CtDKind[i] = cdkTemplate) then tmpl := i;
    end;
    o := CxtInstantiateClass(tmpl, args);
  end
  else if (ts >= 0) and (CtSKind[ts] = cskTemplate) and (CtSOwner[ts] < 0) and (CtDTArgs[o] >= 0) and
          (CtDTParams[o] >= 0) and (CtSParent[ts] >= 0) then begin
    { nested in a partial specialization's pattern (as CxtPatternInstance):
      its arguments under the bindings name the primary's instance. llvm's
      TrailingObjectsImpl<Align, BaseTy, TopTrailingObj, PrevTy, NextTy,
      MoreTys...>::RequiresRealignment::value named the pattern's
      member, undeclared in C (TrieRawHashMap.cpp) }
    tmpl := CtLookupHere(CtSParent[ts], CtDName[o]);
    { a member class template's, written out of its class (`template
      <typename F> struct FC::TS<F, int>`): the primary is FC's member, and
      the class scope's parent is FC's (libstdc++'s __future_base::
      _Task_state<_Fn, _Alloc, _Res(_Args...)>, whose nested _Impl stayed the
      pattern's: packaged_task "no viable function for _Impl") }
    if ((tmpl < 0) or (CtDKind[tmpl] <> cdkTemplate)) and (CtDInner[o] >= 0) and (CtSParent[CtDInner[o]] >= 0) and
       (CtSParent[CtDInner[o]] <> ts) then
    begin
      tmpl := CtLookupHere(CtSParent[CtDInner[o]], CtDName[o]);
      while (tmpl >= 0) and (CtDKind[tmpl] <> cdkTemplate) do tmpl := CtDShadow[tmpl];
    end;
    if (tmpl < 0) or (CtDKind[tmpl] <> cdkTemplate) then Exit;
    for i := 0 to CtListLen(CtDTParams[o]) - 1 do
      if CxtBound(CtListAt(CtDTParams[o], i)) < 0 then Exit;
    args := CxtSubstArgs(CtDTArgs[o]);
    if CxtArgsDependent(args) then Exit;
    o := CxtInstantiateClass(tmpl, args);
  end else
    o := CxtNestedInstance(o);
  if (o < 0) or (CtDInner[o] < 0) then Exit;
  Result := CtLookupHere(CtDInner[o], CtDName[d]);
  { a member template finds the member template, not an instance of it
    the scope holds under the same name (CxtMemberType's case): the second
    _Rb_tree_impl<...> std::map's _Rb_tree asked for kept the pattern's
    _Rb_tree_impl, its _Node_allocator base still `rebind<...>::other`,
    and the copy constructor found no _S_select_on_copy }
  if (Result >= 0) and (CtDKind[d] = cdkTemplate) and (CtDKind[Result] <> cdkTemplate) and
     ((CtDFlags[Result] and cdfInstantiated) <> 0) and (CtDPattern[Result] >= 0) and
     (CtDKind[CtDPattern[Result]] = cdkTemplate) then
    Result := CtDPattern[Result];
  if (Result >= 0) and (CtDKind[Result] <> CtDKind[d]) then Result := -1;
end;

{ is d a class nested (at any depth) in a partial specialization's
  pattern? Only for mapping it to the instance's own (CxtPatternInstance):
  counting such classes dependent everywhere (CpNestedInPattern) broke
  std::visit<R>'s __invoke_r }
function CxtNestedInPartialSpec(d: Integer): Boolean;
var s, o, ts, k: Integer;
begin
  Result := False;
  if (d < 0) or ((CtDFlags[d] and cdfInstantiated) <> 0) then Exit;
  s := CtDScope[d];
  k := 0;
  while (s >= 0) and (CtSKind[s] = cskClass) and (k < 64) do begin
    o := CtSOwner[s];
    if o < 0 then Exit;
    ts := CtDScope[o];
    if (ts >= 0) and (CtSKind[ts] = cskTemplate) and (CtSOwner[ts] < 0) and (CtDTArgs[o] >= 0) and
       (CtDTParams[o] >= 0) and ((CtDFlags[o] and cdfInstantiated) = 0) then begin
      Result := True; Exit;
    end;
    s := ts; Inc(k);
  end;
end;

{ the instance, under the current bindings, of class o when o is a class
  template's pattern (a partial specialization's too) or a class nested in
  one; -1 otherwise or when a parameter is unbound }
function CxtPatternInstance(o: Integer): Integer;
var ts, tmpl, params, args, i, a: Integer;
begin
  Result := -1;
  if o < 0 then Exit;
  ts := CtDScope[o];
  if (ts >= 0) and (CtSKind[ts] = cskTemplate) and (CtSOwner[ts] >= 0) and (CtDPattern[CtSOwner[ts]] = o) then begin
    tmpl := CtSOwner[ts];
    params := CxtParams(tmpl);
    args := CtList(CtListLen(params));
    for i := 0 to CtListLen(params) - 1 do begin
      a := CxtBound(CtListAt(params, i));
      if a < 0 then Exit;
      CtListSet(args, i, a);
    end;
    Result := CxtInstantiateClass(tmpl, args);
  end
  else if (ts >= 0) and (CtSKind[ts] = cskTemplate) and (CtSOwner[ts] < 0) and (CtDTArgs[o] >= 0) and
          (CtDTParams[o] >= 0) and (CtSParent[ts] >= 0) then begin
    { a partial specialization (call_summary<T *>): its pattern arguments
      under the bindings name the primary's instance }
    tmpl := CtLookupHere(CtSParent[ts], CtDName[o]);
    { a member class template's, written out of its class (`template
      <typename F> struct FC::TS<F, int>`): the primary is FC's member, and
      the class scope's parent is FC's (libstdc++'s __future_base::
      _Task_state<_Fn, _Alloc, _Res(_Args...)>, whose nested _Impl stayed the
      pattern's: packaged_task "no viable function for _Impl") }
    if ((tmpl < 0) or (CtDKind[tmpl] <> cdkTemplate)) and (CtDInner[o] >= 0) and (CtSParent[CtDInner[o]] >= 0) and
       (CtSParent[CtDInner[o]] <> ts) then
    begin
      tmpl := CtLookupHere(CtSParent[CtDInner[o]], CtDName[o]);
      while (tmpl >= 0) and (CtDKind[tmpl] <> cdkTemplate) do tmpl := CtDShadow[tmpl];
    end;
    if (tmpl < 0) or (CtDKind[tmpl] <> cdkTemplate) then Exit;
    for i := 0 to CtListLen(CtDTParams[o]) - 1 do
      if CxtBound(CtListAt(CtDTParams[o], i)) < 0 then Exit;
    args := CxtSubstArgs(CtDTArgs[o]);
    if CxtArgsDependent(args) then Exit;
    Result := CxtInstantiateClass(tmpl, args);
  end
  else if CxtNestedInPattern(o) or CxtNestedInPartialSpec(o) then
    Result := CxtNestedInstance(o);
end;

{ the instantiated counterpart of the pattern scope CxiNode is in }
function CxiCurMapped: Integer; forward;
function CxiDecltypeIsolated(node: Integer): Integer; forward;

{ are a and b one class template (its forward declaration and its
  definition are two decls: valarray's std::_Expr) }
function CxtSameTmpl(a, b: Integer): Boolean;
begin
  Result := (a = b) or ((a >= 0) and (b >= 0) and (CtDKind[a] = cdkTemplate) and (CtDKind[b] = cdkTemplate) and
            (CtDName[a] = CtDName[b]) and (CtDScope[a] = CtDScope[b]));
end;

{ is an instance of tmpl having its members cloned or its member
  signatures resolved up the stack? Only a template recursing through its
  own members' signatures is left incomplete: tuple<tuple<int>> named in
  an unrelated signature nests as deep and is made (std::tuple's
  __assignable, whose noexcept asks __and_<is_assignable<...>>::value) }
function CxtTmplBusy(tmpl: Integer): Boolean;
var k: Integer;
begin
  Result := True;
  for k := 0 to CxtCloningN - 1 do if CxtSameTmpl(CtDPattern[CxtCloningCls[k]], tmpl) then Exit;
  for k := 0 to CxtPrepN - 1 do if CxtSameTmpl(CxtPrepTmpl[k], tmpl) then Exit;
  Result := False;
end;

{ the class template whose instance (or template-id) type t is, or -1 }
function CxtTmplOfType(t: Integer): Integer;
var u: Integer;
begin
  Result := -1;
  if t < 0 then Exit;
  u := CtUnqual(t);
  if (CtTKind[u] = ctkClass) and (CtTDecl[u] >= 0) and ((CtDFlags[CtTDecl[u]] and cdfInstantiated) <> 0) and
     (CtDTArgs[CtTDecl[u]] >= 0) and (CtDPattern[CtTDecl[u]] >= 0) and (CtDKind[CtDPattern[CtTDecl[u]]] = cdkTemplate) then
    Result := CtDPattern[CtTDecl[u]]
  else if (CtTKind[u] = ctkSpecial) and (CtTList[u] >= 0) and (CtTDecl[u] >= 0) and (CtDKind[CtTDecl[u]] = cdkTemplate) then
    Result := CtTDecl[u];
end;


{ how deep instances of class template tmpl nest inside type t, through
  the template arguments of the classes t names (_Expr<_UnClos<op,
  _Expr, _Expr<...>>, T> is 2 for _Expr); stops counting at limit }
function CxtSelfNest(tmpl, t, limit: Integer): Integer;
var u, l, i, a, d, own: Integer;
begin
  Result := 0;
  if (t < 0) or (limit <= 0) then Exit;
  u := CtUnqual(t);
  while (u >= 0) and (CtTKind[u] in [ctkPtr, ctkLRef, ctkRRef, ctkArray]) do u := CtUnqual(CtTSub[u]);
  if u < 0 then Exit;
  l := -1; own := 0;
  if (CtTKind[u] = ctkClass) and (CtTDecl[u] >= 0) and ((CtDFlags[CtTDecl[u]] and cdfInstantiated) <> 0) then begin
    l := CtDTArgs[CtTDecl[u]];
    { (an instance has its template's name and scope) }
    if (CtDName[CtTDecl[u]] = CtDName[tmpl]) and (CtDScope[CtTDecl[u]] = CtDScope[tmpl]) then own := 1;
  end
  else if (CtTKind[u] = ctkSpecial) and (CtTList[u] >= 0) then begin
    l := CtTList[u];
    if CxtSameTmpl(CtTDecl[u], tmpl) then own := 1;
  end;
  if l < 0 then begin Result := own; Exit; end;
  d := 0;
  for i := 0 to CtListLen(l) - 1 do begin
    a := CtListAt(l, i);
    if (CtAKind[a] = 1) and (CtAType[a] >= 0) then begin
      a := CxtSelfNest(tmpl, CtAType[a], limit - own);
      if a > d then d := a;
    end;
  end;
  Result := own + d;
end;
function CxiInside(s: Integer): Boolean; forward;

{ the scope names of the innermost template context are looked up from:
  its template's parameter scope, or for a class template the class
  (its members, its bases' _S_test); -1 without a context }
function CxtCtxScope: Integer;
var r, i: Integer;
begin
  Result := -1;
  if (CxtCtxN <= CxtCtxBase) or (CxtCtxParams[CxtCtxN - 1] < 0) or (CtListLen(CxtCtxParams[CxtCtxN - 1]) = 0) then Exit;
  Result := CtDScope[CtListAt(CxtCtxParams[CxtCtxN - 1], 0)];
  r := Result;
  if (r >= 0) and (CtSKind[r] = cskTemplate) and (CtSOwner[r] >= 0) then begin
    r := CtSOwner[r];
    if (CtDKind[r] = cdkTemplate) and (CtDPattern[r] >= 0) and (CtDInner[CtDPattern[r]] >= 0) then
      Result := CtDInner[CtDPattern[r]]
    else if (CtDKind[r] = cdkClass) and (CtDInner[r] >= 0) then Result := CtDInner[r];
  end else if (r >= 0) and (CtSKind[r] = cskTemplate) then begin
    { a partial specialization's scope has no owner: its class is the one
      declared in it }
    if r >= Length(CxtTmplClassMemo) then begin
      i := Length(CxtTmplClassMemo);
      SetLength(CxtTmplClassMemo, r + r div 2 + 256);
      while i < Length(CxtTmplClassMemo) do begin CxtTmplClassMemo[i] := -2; i := i + 1; end;
    end;
    if CxtTmplClassMemo[r] = -2 then begin
      CxtTmplClassMemo[r] := -1;
      for i := 0 to CtDN - 1 do
        if (CtDScope[i] = r) and ((CtDKind[i] = cdkClass) or (CtDKind[i] = cdkUnion)) and (CtDInner[i] >= 0) then begin
          CxtTmplClassMemo[r] := CtDInner[i]; Break;
        end;
    end;
    if CxtTmplClassMemo[r] >= 0 then Result := CxtTmplClassMemo[r];
  end;
end;

function CxtSubstType0(t: Integer): Integer; forward;
function CxtInsidePattern(tm: Integer): Boolean; forward;

function CxiLocalClass(d: Integer): Integer; forward;

{ substitution nests through aliases, packs and instances; past a depth
  no real program reaches (g++ stops at 900 instantiations) it fails as a
  substitution failure instead of overflowing the stack. A deep chain
  that is real (Node<700, T>::Next) meets the cap a few times and goes on
  from shallower; a runaway one meets it again and again, every enclosing
  level backing out and going on with its next member, and multiplied: a
  std::valarray negated (nlohmann's unit tests) ran for half an hour and
  past 17 GB. Met that often it is a fatal error, as in g++ }
var CxtSubstCapHits: Integer = 0;
{ does argument list l name, as a plain type argument, a class instance
  still being cloned (CxtCloningCls)? }
function CxtArgsNameCloning(l: Integer): Boolean;
var i, k, a, t: Integer;
begin
  Result := False;
  for i := 0 to CtListLen(l) - 1 do
  begin
    a := CtListAt(l, i);
    if (CtAKind[a] <> 1) or (CtAType[a] < 0) then Continue;
    t := CtUnqual(CtAType[a]);
    if CtTKind[t] <> ctkClass then Continue;
    for k := 0 to CxtCloningN - 1 do
      if CxtCloningCls[k] = CtTDecl[t] then begin Result := True; Exit; end;
  end;
end;

function CxtSubstType(t: Integer): Integer;
begin
  if CxtSubstDepth >= 600 then
  begin
    Inc(CxtSubstCapHits);
    if CxtSubstCapHits >= 2000 then
      CpError('template instantiation depth exceeds the maximum of 600, substituting ' +
              Copy(CtTypeStr(t), 1, 200));
    CxtSubstFailed := True; Result := t; Exit;
  end;
  CxtSubstDepth := CxtSubstDepth + 1;
  Result := CxtSubstType0(t);
  CxtSubstDepth := CxtSubstDepth - 1;
end;

{ does t name, through pointers, references, arrays or a function's
  return and parameter types, a class or enum local to the body being
  instantiated? Such a type is not dependent, yet the instance's copy is
  another class: `B &set (B &)` of a struct B local to a function
  template kept the pattern's B, and the instance's object was no
  argument for it (fmt's bounded_output_iterator in write_padded's lambda,
  `no constructor of B takes B`) }
function CxtMentionsLocal(t, depth: Integer): Boolean;
var i: Integer;
begin
  Result := False;
  if (t < 0) or (depth > 16) then Exit;
  case CtTKind[t] of
    ctkClass, ctkEnum: Result := CxiLocalClass(CtTDecl[t]) <> CtTDecl[t];
    ctkPtr, ctkLRef, ctkRRef, ctkArray: Result := CxtMentionsLocal(CtTSub[t], depth + 1);
    ctkFunc: begin
      Result := CxtMentionsLocal(CtTSub[t], depth + 1);
      for i := 0 to CtListLen(CtTList[t]) - 1 do
        if not Result then Result := CxtMentionsLocal(CtListAt(CtTList[t], i), depth + 1);
    end;
    { ...or a template-id's type argument, or a member pointer's class or
      member: cmArgumentParser<Arguments> of a struct Arguments local to a
      function template kept the pattern's Arguments while
      &Arguments::ValueName named the clone's, and Bind's
      is_base_of<cT, Result> failed (cmake's
      cmCMakeHostSystemInformationCommand.cxx:586) }
    ctkSpecial:
      if CtTList[t] >= 0 then
        for i := 0 to CtListLen(CtTList[t]) - 1 do
          if not Result and (CtAKind[CtListAt(CtTList[t], i)] = 1) then
            Result := CxtMentionsLocal(CtAType[CtListAt(CtTList[t], i)], depth + 1);
    ctkMemPtr: Result := CxtMentionsLocal(CtTSub[t], depth + 1) or CxtMentionsLocal(CtTSub2[t], depth + 1);
  end;
end;

function CxtSubstType0(t: Integer): Integer;
var a, r, i, e: Integer;
begin
  Result := t;
  if t < 0 then Exit;
  { a trait builtin denotes its result once its operands are known }
  if CtTKind[t] = ctkTrait then begin
    if CtTN[t] <= -2 then begin
      { vector_size (N * sizeof (T)) }
      a := CxtSubstType(CtListAt(CtTList[t], 0));
      e := CxtArrayBound(t);
      if a < 0 then Result := -1
      else if e <= -2 then Result := CtTyCv(CtTyVecDep(a, e), CtTCv[t])
      else if (e <= 0) or ((e and (e - 1)) <> 0) then CxtSubstFailed := True
      else Result := CtTyCv(CtTyVec(a, e), CtTCv[t]);
      Exit;
    end;
    r := CxtSubstList(CtTList[t]);
    if CxtArgsTypesDependent(r) then Result := CtTyTrait(CtTName[t], r)
    else begin
      r := CxtTypeTrait(CtTName[t], r);
      if r >= 0 then Result := CtTyCv(r, CtTCv[t]);
    end;
    Exit;
  end;
  { an alias template's specialization denotes its substituted pattern }
  if (CtTKind[t] = ctkSpecial) and (CxtAliasOf(CtTDecl[t]) >= 0) then begin
    r := CxtSubstArgs(CtTList[t]);
    { while partial ordering substitutes synthesized arguments, an alias
      whose pattern names none of its parameters is that pattern, even
      where its arguments do not substitute: void_t<typename __synth0::type>
      is void. libstdc++'s __common_type_fold<C, __common_type_pack<R...>,
      __void_t<typename C::type>> against <C, R, void> was ambiguous, so
      common_type<A, B, C> had no `type`. Outside ordering the alias stays,
      so a partial specialization's void_t<...> still SFINAEs }
    if (CxtOrdering > 0) and not CxtDependent(CtDType[CxtAliasOf(CtTDecl[t])]) then begin
      Result := CtTyCv(CtDType[CxtAliasOf(CtTDecl[t])], CtTCv[t]); Exit; end;
    { (dependent as written, not as a member of the current instantiation:
      that is what is substituted here) }
    CxtAliasOuterOff := CxtAliasOuterOff + 1;
    e := Ord(CxtArgsDependent(r) or CxtDependent(CtTySpecial(CtTDecl[t], r)));
    CxtAliasOuterOff := CxtAliasOuterOff - 1;
    if e <> 0 then begin Result := CtTyCv(CtTySpecial(CtTDecl[t], r), CtTCv[t]); Exit; end;
    { defaulted alias parameters: substituted in order, and SFINAE when one
      fails (libstdc++'s __rvalue_stream_insertion_t) }
    a := CxtPushEnclosing(CtDScope[CtTDecl[t]]);
    if CtListLen(r) < CtListLen(CxtParams(CtTDecl[t])) then r := CxtCompleteArgs(CtTDecl[t], r);
    while a > 0 do begin CxtPopCtx; a := a - 1; end;
    if CxtSubstFailed then begin Result := CtTyCv(CtTySpecial(CtTDecl[t], r), CtTCv[t]); Exit; end;
    a := CxtPushEnclosing(CtDScope[CtTDecl[t]]);
    CxtPushCtx(CxtParams(CtTDecl[t]), r);
    Result := CtTyCv(CxtSubstType(CtDType[CxtAliasOf(CtTDecl[t])]), CtTCv[t]);
    CxtPopCtx;
    while a > 0 do begin CxtPopCtx; a := a - 1; end;
    Exit;
  end;
  if (CtTKind[t] = ctkClass) or (CtTKind[t] = ctkEnum) then begin
    { a class or enum local to the body being instantiated: its clone
      (`struct _Guard_elts` in vector::_M_realloc_append) }
    if CxiInBody > 0 then begin
      a := CxiLocalClass(CtTDecl[t]);
      if a <> CtTDecl[t] then begin
        if CtTKind[t] = ctkEnum then Result := CtTyCv(CtTyEnum(a), CtTCv[t])
        else Result := CtTyCv(CtTyClass(a), CtTCv[t]);
        Exit;
      end;
    end;
    a := CxtNestedInstance(CtTDecl[t]);
    if a >= 0 then begin
      if CtTKind[t] = ctkEnum then Result := CtTyCv(CtTyEnum(a), CtTCv[t])
      else Result := CtTyCv(CtTyClass(a), CtTCv[t]);
    end;
    Exit;
  end;
  if not CxtDependent(t) and not ((CxiInBody > 0) and CxtMentionsLocal(t, 0)) then Exit;
  case CtTKind[t] of
    ctkDecltype:
      { decltype(e) in a body being instantiated: e under the arguments,
        its type once it is no longer dependent
        (is_pointer<decltype(std::__niter_base(__first))>) }
      { ...unless it was written outside that body: another function's
        trailing return type met while deducing a call in the body
        (vector's std::__niter_base(it)), a class's member alias
        (__is_destructible_impl's decltype(__test<_Tp>(0))). Those are
        under their own template's arguments, not the body's maps. }
      if (CxiInBody > 0) and not ((CpDecltypeScopeOf(CtTN[t]) >= 0) and
         not CxiInside(CpDecltypeScopeOf(CtTN[t]))) then begin
        a := CxiNode(CtTN[t]);
        r := -1;
        { written in a parameter list nested in the body (a lambda's
          `[] (EltTy elt) -> decltype ((elt.second))`, llvm STLExtras.h
          make_second_range): the parameters are names there, so it is
          resolved in that list's clone, not at the current point }
        e := CpDecltypeScopeOf(CtTN[t]);
        if (e >= 0) and (CtSKind[e] = cskFunc) and CxiInside(e) then e := CxiScope(e)
        else e := CxiCurMapped;
        if Assigned(CxtDecltypeOf) then r := CxtDecltypeOf(a, e);
        if r >= 0 then Result := CtTyCv(r, CtTCv[t] or CtTCv[r])
        else Result := CtTyCv(CtTyDecltype(a), CtTCv[t]);
      end else if (CxiBaseScope >= 0) and Assigned(CxtDecltypeOf) then begin
        { names from where the decltype was written: a base class
          template's trailing return type over its own parameters
          (gcc splay-tree-utils.h's child (node, index) ->
          decltype (node->m_children[index]) &, reached as a base of
          default_splay_tree_accessors_with_parent) saw no node or index
          from the derived class's scope, stayed unresolved and became an
          int: every child link of rtl-ssa's clobber trees was garbage }
        a := CxiBaseScope;
        if CpDecltypeScopeOf(CtTN[t]) >= 0 then CxiBaseScope := CpDecltypeScopeOf(CtTN[t]);
        r := CxiDecltypeIsolated(CtTN[t]);
        CxiBaseScope := a;
        if r >= 0 then Result := CtTyCv(r, CtTCv[t] or CtTCv[r]);
      end else if Assigned(CxtDecltypeOf) and (CxtCtxN > CxtCtxBase) and
                  (CxtCtxArgs[CxtCtxN - 1] >= 0) and not CxtArgsDependentSoFar(CxtCtxArgs[CxtCtxN - 1]) and
                  (CtListLen(CxtCtxParams[CxtCtxN - 1]) > 0) then begin
        { a class member's or a partial specialization argument's decltype
          (__is_allocator's void_t<decltype(declval<_Alloc&>().allocate(n))>):
          under the arguments, its names looked up from the template's }
        a := CxiBaseScope;
        if CxtFoldScope >= 0 then CxiBaseScope := CxtFoldScope
        else CxiBaseScope := CxtCtxScope;
        { names from where the decltype was written: std::declval's
          trailing `decltype(__declval<_Tp>(0))`, met while a global
          partial specialization's void_t<decltype(T(std::declval<U>()))>
          is folded, is looked up in std, not from the specialization
          (std::variant's _Build_FUN<..., void_t<decltype(_Arr<_Ti>{{
          std::declval<_Tp>()}})>> never matched) }
        if CpDecltypeScopeOf(CtTN[t]) >= 0 then CxiBaseScope := CpDecltypeScopeOf(CtTN[t]);
        if CxiBaseScope >= 0 then begin
          r := CxiDecltypeIsolated(CtTN[t]);
          { a member of the pattern (`A st; using t = decltype (st);`,
            LLVM's zippy `ZippyIteratorTuple<ItType, decltype (storage),
            ...>`) is found with the pattern's type: that under the
            arguments too, or the alias stayed dependent }
          if (r >= 0) and CxtDependent(r) then r := CxtSubstType(r);
          if r >= 0 then Result := CtTyCv(r, CtTCv[t] or CtTCv[r]);
        end;
        CxiBaseScope := a;
      end;
    ctkDependent: begin
      a := CxtSubstType(CtTSub[t]);
      r := CtTList[t];
      if r >= 0 then r := CxtSubstArgs(r);
      { still dependent: keep its cv (const Key &, Key = typename
        Traits::key_type, in gcc hash_map's hash_entry::equal) }
      if CxtDependent(a) or ((r >= 0) and CxtArgsDependent(r)) then Result := CtTyCv(CtTyDependent(a, CtTName[t], r), CtTCv[t])
      else Result := CtTyCv(CxtMemberType(a, CtTName[t], r, t), CtTCv[t]);
    end;
    ctkTParam: begin
      a := CxtBound(CtTDecl[t]);
      { inside a pack expansion, a pack stands for its current element }
      if (a >= 0) and (CtAKind[a] = 4) and (CxtPackIdx >= 0) and (CxtPackIdx < CtListLen(CtAType[a])) then
        a := CtListAt(CtAType[a], CxtPackIdx);
      if (a >= 0) and (CtAKind[a] = 1) then Result := CtTyCv(CtAType[a], CtTCv[t]);
    end;
    ctkPtr:   Result := CtTyCv(CtTyPtr(CxtSubstType(CtTSub[t])), CtTCv[t]);
    ctkLRef:  Result := CtTyLRef(CxtSubstType(CtTSub[t]));
    ctkRRef:  Result := CtTyRRef(CxtSubstType(CtTSub[t]));
    ctkArray: Result := CtTyArray(CxtSubstType(CtTSub[t]), CxtArrayBound(t));
    ctkMemPtr: begin
      a := CxtSubstType(CtTSub[t]);
      { a concrete template-id member type is its instance, as decltype
        (&A::w) has it: `W<char> A::*` of a class A local to the body
        (substituted for A's clone) was not the same type, and Bind's
        is_base_of check of cmake's cmArgumentParser failed }
      if (a >= 0) and (CtTKind[a] = ctkSpecial) and (CtTList[a] >= 0) and
         not CxtArgsDependent(CtTList[a]) and (CxtAliasOf(CtTDecl[a]) < 0) then begin
        e := CxtInstantiateClass(CtTDecl[a], CtTList[a]);
        if e >= 0 then a := CtTyCv(CtTyClass(e), CtTCv[a]);
      end;
      { ...and so is the class: a partial specialization's own name
        (`void (M::*)(int)` in M<T *>) is M<T *>, under the arguments
        M<char *>, the instance &M::del has }
      e := CxtSubstType(CtTSub2[t]);
      if (e >= 0) and (CtTKind[e] = ctkSpecial) and (CtTList[e] >= 0) and
         not CxtArgsDependent(CtTList[e]) and (CxtAliasOf(CtTDecl[e]) < 0) then begin
        r := CxtInstantiateClass(CtTDecl[e], CtTList[e]);
        if r >= 0 then e := CtTyCv(CtTyClass(r), CtTCv[e]);
      end;
      Result := CtTyCv(CtTyMemPtr(a, e), CtTCv[t]);
    end;
    ctkFunc:  begin
      { noexcept (N): folded, it is noexcept or not; still dependent, kept }
      e := -1;
      a := CtTFlags[t];
      if CtTN[t] <= -2 then begin
        e := CxtArrayBound(t);
        if e >= 0 then begin
          a := a and not (ctfNoexcept or ctfNoexceptExpr);
          if e <> 0 then a := a or ctfNoexcept;
          e := -1;
        end
        else e := -2 - e;
      end;
      r := CxtSubstType(CtTSub[t]);
      { a function returning an array or a function is a deduction
        failure ([temp.deduct]/11): nlohmann/json's
        `ValueType value (const key_type &, const ValueType &)` with
        ValueType = char[4] from value ("k", "bar") was chosen over the
        ValueType && overload, and get_impl<char[4]> had no from_json }
      if (r >= 0) and CxtDependent(CtTSub[t]) and
         ((CtTKind[CtUnqual(r)] = ctkArray) or (CtTKind[CtUnqual(r)] = ctkFunc)) then
      begin
        CxtSubstFailed := True;
        CxtWhy := 'a function returning an array or a function';
      end;
      r := CtTyFuncNx(r, CxtSubstList(CtTList[t]), a, CtTCv[t], CtTRefQ[t], e);
      Result := r;
    end;
    ctkSpecial: begin
      { a class template's bare name whose own parameters are not bound
        here is no injected class name but a placeholder for class
        template argument deduction (`ArrayRef (p, n)` in a function
        template's body). Its parameters taken by depth and index were the
        function template's: f<int>'s AR (p, 2) became AR<int>, and no
        constructor took a const char * (llvm HashBuilder.h, frank) }
      if (CtTList[t] < 0) and (CtDKind[CtTDecl[t]] = cdkTemplate) and (CtDPattern[CtTDecl[t]] >= 0) and
         ((CtDKind[CtDPattern[CtTDecl[t]]] = cdkClass) or (CtDKind[CtDPattern[CtTDecl[t]]] = cdkUnion)) and
         (CtListLen(CxtParams(CtTDecl[t])) > 0) and
         (CxtBoundExact(CtListAt(CxtParams(CtTDecl[t]), 0)) < 0) and
         not CxtInsidePattern(CtTDecl[t]) then begin
        Result := t; Exit;
      end;
      if CtTList[t] < 0 then r := CxtSubstArgs(CxtOwnArgs(CtTDecl[t]))
      else r := CxtSubstArgs(CtTList[t]);
      { a template template parameter's template-id names the template it
        is bound to (hash_table's `Allocator <value_type>::data_alloc`) }
      i := CtTDecl[t];
      if CtDKind[i] = cdkTTmplParm then begin
        a := CxtBound(i);
        if (a >= 0) and (CtAKind[a] = 3) and (CtADecl[a] >= 0) then i := CtADecl[a];
        { bound to an alias template: Op<A...> is the alias's pattern under
          A..., and fails as that does. It stayed an unexpanded template-id
          that never failed, so detector<..., void_t<Op<Args...>>, Op,
          Args...> matched for a call that is ill-formed (nlohmann/json's
          is_detected<to_json_function, ...> for any T) }
        if (i <> CtTDecl[t]) and (CtDKind[i] = cdkTemplate) and (CxtAliasOf(i) >= 0) then begin
          Result := CtTyCv(CxtSubstType(CtTySpecial(i, r)), CtTCv[t]);
          Exit;
        end;
      end;
      { a member template of a class template's pattern: the instance's own
        (tree<int>::impl, whose bases name tree<int>'s typedefs; std::
        _Rb_tree<...>::_Rb_tree_impl<_Key_compare> : _Header_t) }
      { ...a partial specialization's too (googlemock's Action<R (Args...)>
        ::IgnoreArgs in Init's body: the pattern's, mangled under T_ and
        Args, its operator () returning the pattern's R). Not one with
        partial specializations of its own: the instance's copy is
        matched against none, and _Multi_array<...>::__untag_result was
        always false_type (std::visit took the __invoke_r branch) }
      if (CtDKind[i] = cdkTemplate) and (CxtNIDepth = 0) and
         (CxtNestedInPattern(i) or CxtNestedInPartialSpec(i)) then begin
        { not re-entered: instantiating the enclosing class meets its own
          members' template-ids again (std::swap through ADL never ended) }
        Inc(CxtNIDepth);
        a := CxtNestedInstance(i);
        Dec(CxtNIDepth);
        if a >= 0 then i := a;
      end;
      if CxtArgsDependent(r) or CxtDependent(CtTySpecial(i, r)) then
        Result := CtTyCv(CtTySpecial(i, r), CtTCv[t])
      { a member function's signature naming the class being cloned
        (`SmallVector<Interval, 2> operator- (...)` in Interval<T>): a
        declaration needs no complete type, and the instance made now saw
        an Interval<I> without its fields, so its sizeof-based members
        (ValueParamT) never folded. Left a template-id; sema instantiates
        it when the signature is resolved, the class laid out by then }
      else if CxtSigCtx and (CxtCloningN > 0) and CxtArgsNameCloning(r) then
        Result := CtTyCv(CtTySpecial(i, r), CtTCv[t])
      else begin
        a := CxtInstantiateClass(i, r);
        if a >= 0 then Result := CtTyCv(CtTyClass(a), CtTCv[t])
        else Result := CtTyCv(CtTySpecial(i, r), CtTCv[t]);
      end;
    end;
  end;
end;

function CxtTypePackLen(t: Integer): Integer; forward;

{ a type list; a pack expansion element P... expands to P once per element
  of the pack it mentions (Ts... to the types, const Ts&... to references) }
function CxtSubstList(l: Integer): Integer;
var i, j, n, t, k, cnt, saved: Integer;
begin
  n := 0;
  for i := 0 to CtListLen(l) - 1 do begin
    t := CtListAt(l, i);
    cnt := -1;
    if CtTKind[t] = ctkPack then cnt := CxtTypePackLen(CtTSub[t]);
    if cnt >= 0 then n := n + cnt else n := n + 1;
  end;
  Result := CtList(n);
  k := 0;
  for i := 0 to CtListLen(l) - 1 do begin
    t := CtListAt(l, i);
    cnt := -1;
    if CtTKind[t] = ctkPack then cnt := CxtTypePackLen(CtTSub[t]);
    if cnt >= 0 then begin
      saved := CxtPackIdx;
      for j := 0 to cnt - 1 do begin
        CxtPackIdx := j;
        CtListSet(Result, k, CxtSubstType(CtTSub[t])); k := k + 1;
      end;
      CxtPackIdx := saved;
      Continue;
    end;
    CtListSet(Result, k, CxtSubstType(t)); k := k + 1;
  end;
end;

{ is template argument a the expansion of a parameter pack (Ts...)?
  the pack's bound argument (kind 4) when it is bound, else -1 }
function CxtPackExpansionArg(a: Integer): Integer;
begin
  Result := -1;
  if (CtAKind[a] = 1) and (CtTKind[CtAType[a]] = ctkPack) and (CtTKind[CtTSub[CtAType[a]]] = ctkTParam) then begin
    Result := CxtBound(CtTDecl[CtTSub[CtAType[a]]]);
    if (Result >= 0) and (CtAKind[Result] <> 4) then Result := -1;
  end;
end;

{ the non-type template parameter named `name` bound in the context, innermost first, or -1 }
function CxtValueParamNamed(const name: AnsiString): Integer;
var c, i, q: Integer;
begin
  Result := -1;
  for c := CxtCtxN - 1 downto CxtCtxBase do
    for i := 0 to CtListLen(CxtCtxParams[c]) - 1 do begin
      q := CtListAt(CxtCtxParams[c], i);
      if (CtDKind[q] = cdkTValueParm) and (CtDName[q] = name) then begin Result := q; Exit; end;
    end;
end;

{ the bound value parameter name node e stands for: by its name, else
  (a member defined out of line under other names, `template <bool
  Const> bool Base<Const>::f` of a `template <bool C> class Base`) the
  parameter its own scope finds, bound as the class's at its depth and
  index. clang DynamicRecursiveASTVisitor.cpp: Impl<Const> (*this)
  instantiated Impl with the unfolded name `Const`, an instance of its
  own that no Base<false> converted to }
function CxtValueParamOfNode(e: Integer): Integer;
var c, i, q, w: Integer;
begin
  Result := CxtValueParamNamed(CtNStr[e]);
  if (Result >= 0) or (CtNScope[e] < 0) then Exit;
  { the parser's lookup: the parameter scope's alternate is where the
    definition is written, its template header (CpSetAlt) }
  w := CpLookupFrom(CtNScope[e], CtNStr[e]);
  if (w < 0) or (CtDKind[w] <> cdkTValueParm) then Exit;
  for c := CxtCtxN - 1 downto CxtCtxBase do
    for i := 0 to CtListLen(CxtCtxParams[c]) - 1 do begin
      q := CtListAt(CxtCtxParams[c], i);
      if (CtDKind[q] = cdkTValueParm) and (CtDDepth[q] = CtDDepth[w]) and (CtDIndex[q] = CtDIndex[w]) then begin
        Result := q; Exit;
      end;
    end;
end;

{ the type parameter of the binding stack named name, or -1 }
function CxtTypeParamNamed(const name: AnsiString): Integer;
var c, i, q: Integer;
begin
  Result := -1;
  for c := CxtCtxN - 1 downto CxtCtxBase do
    for i := 0 to CtListLen(CxtCtxParams[c]) - 1 do begin
      q := CtListAt(CxtCtxParams[c], i);
      if (CtDKind[q] = cdkTTypeParm) and (CtDName[q] = name) then begin Result := q; Exit; end;
    end;
end;

{ a template argument list under the context. A pack expansion expands:
  a type pattern P... once per element of the pack P mentions (Ts...,
  Ts*..., Box<Ts>...), and `Ns...` for a pack of non-type parameters to
  their values. A non-type argument that names a bound parameter (N)
  becomes its value. Anything else is kept, or has its type substituted. }
{ the type of the current element (CxtPackIdx) of the first bound value
  pack expression n names (else the pack's declared type), -1 for none }
function CxtPackElemType(n: Integer): Integer;
var p, b, k: Integer;
begin
  Result := -1;
  if n < 0 then Exit;
  if (CtNKind[n] = cnkName) and (CtNQual[n] = -1) then begin
    p := CxtValueParamNamed(CtNStr[n]);
    if p >= 0 then begin
      b := CxtBound(p);
      if (b >= 0) and (CtAKind[b] = 4) and (CxtPackIdx >= 0) and (CxtPackIdx < CtListLen(CtAType[b])) then begin
        b := CtListAt(CtAType[b], CxtPackIdx);
        if (b >= 0) and (CtAKind[b] = 2) then begin
          { an explicit argument keeps no type of its own: the pack's }
          Result := CtAType[b];
          if Result < 0 then Result := CtDType[p];
          Exit;
        end;
      end;
    end;
  end;
  Result := CxtPackElemType(CtNA[n]);
  if Result < 0 then Result := CxtPackElemType(CtNB[n]);
  if Result < 0 then Result := CxtPackElemType(CtNC[n]);
  k := CtNKid[n];
  while (Result < 0) and (k >= 0) do begin
    Result := CxtPackElemType(k);
    k := CtNNext[k];
  end;
end;

{ the length of the pack expression n expands, -1 for none }
function CxiNodePackLen(n: Integer): Integer; forward;

{ a template template argument naming a member template through a
  concrete specialization (`of<double>::type`, the parser's qualifier in
  CtAType): the instance's member. The pattern's named of's K unbound, and
  `O<char, int>` in B<of<double>::type> was P<K, int>, no class (nlohmann's
  json::with_object_t<object_for<key_full>::type>, frank) }
function CxtMemberTmplArg(a: Integer): Integer;
var qt, j: Integer;
begin
  Result := a;
  if (a < 0) or (CtAKind[a] <> 3) or (CtADecl[a] < 0) or (CtAType[a] < 0) or
     (CtDKind[CtADecl[a]] <> cdkTemplate) then Exit;
  qt := CxtSubstType(CtAType[a]);
  if (qt >= 0) and (CtTKind[CtUnqual(qt)] = ctkSpecial) and Assigned(CxtSpecArgResolve) then
    qt := CxtSpecArgResolve(qt);
  if (qt < 0) or (CtTKind[CtUnqual(qt)] <> ctkClass) or (CtTDecl[CtUnqual(qt)] < 0) or
     (CtDInner[CtTDecl[CtUnqual(qt)]] < 0) then Exit;
  j := CtSFirst[CtDInner[CtTDecl[CtUnqual(qt)]]];
  while (j >= 0) and not ((CtDKind[j] = cdkTemplate) and
        ((CtDPattern[j] = CtADecl[a]) or (CtDName[j] = CtDName[CtADecl[a]]))) do j := CtDNextInScope[j];
  if (j >= 0) and (j <> CtADecl[a]) then Result := CtArg(3, -1, -1, j, 0);
end;

function CxiNamesLocal(n, depth: Integer): Boolean; forward;

function CxtSubstArgs(l: Integer): Integer;
var i, j, a, n, cnt, saved, p, b, e, qt, qc: Integer; items: array of Integer; sFailed: Boolean; sWhy: AnsiString;

  procedure Put(x: Integer);
  begin
    if n >= Length(items) then SetLength(items, n * 2 + 8);
    items[n] := x; n := n + 1;
  end;

begin
  n := 0; SetLength(items, 0);
  for i := 0 to CtListLen(l) - 1 do begin
    a := CtListAt(l, i);
    if (CtAKind[a] = 1) and (CtAType[a] >= 0) and (CtTKind[CtAType[a]] = ctkPack) then begin
      cnt := CxtTypePackLen(CtTSub[CtAType[a]]);
      if cnt >= 0 then begin
        saved := CxtPackIdx;
        for j := 0 to cnt - 1 do begin
          CxtPackIdx := j;
          Put(CtArg(1, CxtSubstType(CtTSub[CtAType[a]]), -1, -1, 0));
        end;
        CxtPackIdx := saved;
        Continue;
      end;
    end;
    if (CtAKind[a] = 2) and (CtANode[a] >= 0) then begin
      e := CtANode[a];
      { __integer_pack (N)...: the values 0 .. N-1, gcc'''s builtin behind
        std::make_index_sequence and _Build_index_tuple (piecewise pair,
        tuple apply); N unknown yet (dependent) keeps the expansion }
      if (CtNKind[e] = cnkPackExpand) and (CtNA[e] >= 0) and (CtNKind[CtNA[e]] = cnkCall) and
         (CtNA[CtNA[e]] >= 0) and (CtNKind[CtNA[CtNA[e]]] = cnkName) and
         (CtNStr[CtNA[CtNA[e]]] = '__integer_pack') and (CtNKid[CtNA[e]] >= 0) then begin
        b := CxtFoldArg(CtArg(2, CtTBuiltin[ctbULong], CtNKid[CtNA[e]], -1, 0));
        if (CtANode[b] >= 0) and CxtLiteralNode(CtANode[b]) and (CtAVal[b] >= 0) then begin
          for j := 0 to CtAVal[b] - 1 do begin
            p := CtNode(cnkIntLit, CtNTok[e]);
            CtNIVal[p] := j; CtNType[p] := CtTBuiltin[ctbULong];
            Put(CtArg(2, CtTBuiltin[ctbULong], p, -1, j));
          end;
          Continue;
        end;
      end;
      { Ns... }
      if (CtNKind[e] = cnkPackExpand) and (CtNA[e] >= 0) and (CtNKind[CtNA[e]] = cnkName) and
         (CtNQual[CtNA[e]] = -1) then begin
        p := CxtValueParamNamed(CtNStr[CtNA[e]]);
        { a type pack written where an expression could stand
          (_S_test<_Functor, _ArgTypes...>(0)) }
        if p < 0 then p := CxtTypeParamNamed(CtNStr[CtNA[e]]);
        if p >= 0 then begin
          b := CxtBound(p);
          if (b >= 0) and (CtAKind[b] = 4) then begin
            for j := 0 to CtListLen(CtAType[b]) - 1 do Put(CtListAt(CtAType[b], j));
            Continue;
          end;
        end;
      end;
      { `(K + I)...`: the pattern folded once per element of the pack it
        names (googletest's DoubleSequence, IndexSequence<I...,
        (sizeofT + I)...>) }
      { (and `Ms::Tag...`, a member of each element of a type pack: a
        qualified name the `Ns...` case above does not take. Left
        unexpanded, llvm PointerSumTypeHelper's Min<MemberTs::Tag...> took
        the primary template, which asked for Min<> again and again
        until the compiler's stack ran out) }
      { (and `sz_v<Vs>...`, a variable template-id: variant's
        _Multi_array<..., variant_size_v<remove_reference_t<_Variants>>...>
        took the primary, which has no _M_access) }
      if (CtNKind[e] = cnkPackExpand) and (CtNA[e] >= 0) and
         ((CtNKind[CtNA[e]] <> cnkName) or (CtNQual[CtNA[e]] <> -1) or (CtNTArgs[CtNA[e]] >= 0)) then begin
        cnt := CxiNodePackLen(CtNA[e]);
        if cnt >= 0 then begin
          saved := CxtPackIdx;
          for j := 0 to cnt - 1 do begin
            CxtPackIdx := j;
            b := CxtFoldArg(CtArg(2, CtAType[a], CtNA[e], -1, 0));
            { the element's type: the folded value's own (the pattern
              argument has none), as a written literal argument has }
            if CtAType[b] < 0 then begin
              p := CxtPackElemType(CtNA[e]);
              if (p < 0) and (CtANode[b] >= 0) then p := CtNType[CtANode[b]];
              if p >= 0 then b := CtArg(2, p, CtANode[b], CtADecl[b], CtAVal[b]);
            end;
            Put(b);
          end;
          CxtPackIdx := saved;
          Continue;
        end;
      end;
      { N, or an element of Ns inside an expansion }
      if (CtNKind[e] = cnkName) and (CtNQual[e] = -1) and (CtNTArgs[e] < 0) then begin
        p := CxtValueParamOfNode(e);
        if p >= 0 then begin
          b := CxtBound(p);
          if (b >= 0) and (CtAKind[b] = 4) and (CxtPackIdx >= 0) and (CxtPackIdx < CtListLen(CtAType[b])) then
            b := CtListAt(CtAType[b], CxtPackIdx);
          if (b >= 0) and (CtAKind[b] = 2) then begin Put(b); Continue; end;
        end;
      end;
    end;
    { `decltype (idx)::value` with no typename: the parser takes it for a
      type (in plain code `decltype (m)::value_type` is one). The
      instance says which: a static data member or an enumerator makes it
      a value, folded under the arguments. As a type it never folded, and
      variant's `_Nth_type<decltype (__rhs_index)::value>` was the first
      alternative for every index }
    if (CtAKind[a] = 1) and (CtAType[a] >= 0) and (CtTKind[CtAType[a]] = ctkDependent) and
       (CtTCv[CtAType[a]] = 0) and (CtTList[CtAType[a]] < 0) and (CtTSub[CtAType[a]] >= 0) and
       (CtTKind[CtUnqual(CtTSub[CtAType[a]])] = ctkDecltype) then begin
      { a probe: a failure here is the type path's to report, not ours }
      sFailed := CxtSubstFailed; sWhy := CxtWhy;
      b := CxtSubstType(CtTSub[CtAType[a]]);
      p := -1;
      if not CxtSubstFailed and not CxtDependent(b) then p := CxtClassOf(b);
      if p >= 0 then p := CxtMemberDecl(p, CtTName[CtAType[a]]);
      CxtSubstFailed := sFailed; CxtWhy := sWhy;
      if (p >= 0) and ((CtDKind[p] = cdkEnumerator) or
                       ((CtDKind[p] = cdkVar) and ((CtDFlags[p] and cdfStatic) <> 0))) then begin
        e := CtNode(cnkName, 0);
        CtNStr[e] := CtTName[CtAType[a]];
        CtNQual[e] := -2;
        CtNType2[e] := b;
        CtNDecl[e] := p;
        CtNType[e] := CtDType[p];
        Put(CxtFoldArg(CtArg(2, CtDType[p], e, -1, 0)));
        Continue;
      end;
    end;
    if CtAKind[a] = 1 then a := CtArg(1, CxtSubstType(CtAType[a]), CtANode[a], CtADecl[a], CtAVal[a])
    else if CtAKind[a] = 2 then begin
      { a value whose sizeof operand is ill-formed under the arguments
        (enable_if<(sizeof (F::_p) != 0), int> for a FILE without _p):
        SFINAE, as g++ has it. It stayed unfolded and dependent, and the
        overload stayed viable (fmt's get_file was ambiguous) }
      CxtSizeofIllFormed := False;
      { every dependent qualifier type in it is substituted, a skipped ||
        or && operand's too: one that is ill-formed under the arguments
        is SFINAE (llvm's raw_ostream operator<< over enable_if_t<... ||
        is_convertible<decltype (declval<C> () (declval<OS &> ())), void>
        ::value>; the folded `true ||` skipped it, the template stayed
        viable) }
      if (CxtCtxN > 0) and (CtANode[a] >= 0) and CxtNodeHasLogical(CtANode[a], 0) and
         CxtNodeQualTypes(CtANode[a], 0, False) then CxtSubstFailed := True;
      a := CxtFoldArg(a);
      if CxtSizeofIllFormed and not CxtLiteralNode(CtANode[a]) then CxtSubstFailed := True;
      CxtSizeofIllFormed := False;
      { not a value yet, and it names a local of the body being cloned
        (`constexpr auto end = parse_text (str, P + 1); tail<end> (...)`):
        the instance's own local, which sema has analysed by the time the
        call is. The pattern's node was kept, its initializer never
        analysed, and the argument was silently 0 (fmt FMT_COMPILE) }
      if (CxiInBody > 0) and (CtADecl[a] < 0) and (CtANode[a] >= 0) and not CxtLiteralNode(CtANode[a]) and
         CxiNamesLocal(CtANode[a], 0) then
        a := CtArg(2, CtAType[a], CxiNode(CtANode[a]), -1, CtAVal[a]);
      { `&Q::name` (or Q::name) with Q dependent: under the arguments, a Q
        without that member is a substitution failure ([temp.deduct]/8).
        llvm YAMLTraits' has_MappingTraits<T> probes
        SameType<Signature_mapping, &U::mapping>, and MappingTraits<Other>
        (no mapping) must make the probe fail }
      e := CtANode[a];
      if (e >= 0) and (CtNKind[e] = cnkUnary) and (CtNOp[e] = '&') then e := CtNA[e];
      if (e >= 0) and (CtNKind[e] = cnkName) and (CtNQual[e] = -2) and (CtNType2[e] >= 0) and
         CxtDependent(CtNType2[e]) then
      begin
        qt := CxtSubstType(CtNType2[e]);
        if (qt >= 0) and not CxtDependent(qt) then
        begin
          { an enumeration has its enumerators for members (`En::Last`
            with En an enum: llvm EnumeratedArray's `Enumeration
            LargestEnum = Enumeration::Last`, frank) }
          if (CtTKind[CtUnqual(qt)] = ctkEnum) and (CtTDecl[CtUnqual(qt)] >= 0) then
          begin
            qc := CtTDecl[CtUnqual(qt)];
            if (CtDInner[qc] < 0) or (CtLookupHere(CtDInner[qc], CtNStr[e]) < 0) then CxtSubstFailed := True;
          end
          else
          begin
            qc := CxtClassOf(qt);
            if (qc < 0) or (CxtMemberDecl(qc, CtNStr[e]) < 0) then CxtSubstFailed := True;
            { found in two bases: ambiguous, also a failure. llvm
              YAMLTraits' has_FlowTraits<T> derives from T and a Fallback
              with `flow`, and probes &Derived::flow: a T with its own
              flow makes the probe fail, so flow sequences are flow style }
            if (qc >= 0) and CxtMemberAmbiguous(qc, CtNStr[e]) then CxtSubstFailed := True;
          end;
        end;
      end;
    end
    else if (CtAKind[a] = 3) and (CtADecl[a] >= 0) and (CtAType[a] >= 0) and
            (CtDKind[CtADecl[a]] = cdkTemplate) then
      a := CxtMemberTmplArg(a)
    else if (CtAKind[a] = 3) and (CtAType[a] < 0) and (CxtNIDepth = 0) and CtPatternMemberTemplate(CtADecl[a]) then begin
      { a member template of the class pattern being instantiated, named as
        a template template argument: the instance's own, its enclosing
        parameters bound now. Left the pattern's, an alias template's
        outer parameter was unbound where the argument is applied: llvm
        Orc WrapperFunction<SPSError (...)>'s `template <class RetT> using
        ResultSerializer = detail::ResultSerializer<SPSRetTagT, RetT>`
        gave ResultSerializer<ErrorSuccess, ...> }
      Inc(CxtNIDepth);
      b := CxtNestedInstance(CtADecl[a]);
      Dec(CxtNIDepth);
      if (b >= 0) and (b <> CtADecl[a]) then a := CtArg(3, -1, -1, b, 0);
    end
    else if (CtAKind[a] = 3) and (CtADecl[a] >= 0) and (CtDKind[CtADecl[a]] = cdkTTmplParm) then begin
      { a template template parameter: the template it is bound to }
      b := CxtBound(CtADecl[a]);
      if (b >= 0) and (CtAKind[b] = 3) then a := b;
    end
    else if (CtAKind[a] = 4) and (CtADecl[a] >= 0) and (CtDKind[CtADecl[a]] = cdkTTmplParm) then begin
      { `Ops...` of a template template parameter pack: the templates it
        is bound to. Left the pack, cmake's cmRt2CtSelector<Ops...>
        matched its partial specialization <Comp> with Comp the pack, and
        `Comp<T> () (lhs, rhs)` was "not a function"
        (cmConditionEvaluator.cxx) }
      b := CxtBound(CtADecl[a]);
      if (b >= 0) and (CtAKind[b] = 4) then begin
        for j := 0 to CtListLen(CtAType[b]) - 1 do Put(CtListAt(CtAType[b], j));
        Continue;
      end;
    end;
    Put(a);
  end;
  Result := CtListFrom(items, n);
end;

{ an argument list with each pack argument (kind 4) spread into its elements }
function CxtFlatArgs(l: Integer): Integer;
var i, j, n, k, a: Integer;
begin
  n := 0;
  for i := 0 to CtListLen(l) - 1 do begin
    a := CtListAt(l, i);
    if CtAKind[a] = 4 then n := n + CtListLen(CtAType[a]) else n := n + 1;
  end;
  Result := CtList(n);
  k := 0;
  for i := 0 to CtListLen(l) - 1 do begin
    a := CtListAt(l, i);
    if CtAKind[a] = 4 then begin
      for j := 0 to CtListLen(CtAType[a]) - 1 do begin
        CtListSet(Result, k, CtListAt(CtAType[a], j)); k := k + 1;
      end;
    end else begin
      CtListSet(Result, k, a); k := k + 1;
    end;
  end;
end;

{ ---- deduction ---- }

function CxtSlot(p: Integer): Integer;
var i: Integer;
begin
  Result := -1;
  for i := 0 to CxtDedN - 1 do
    if (CxtDedParam[i] = p) or ((CtDDepth[CxtDedParam[i]] = CtDDepth[p]) and (CtDIndex[CxtDedParam[i]] = CtDIndex[p])
       and (CtDKind[CxtDedParam[i]] = CtDKind[p])) then begin Result := i; Exit; end;
end;

{ bind slot k to type a; False on a conflict }
function CxtBindType(k, a: Integer): Boolean;
begin
  if CxtDedType[k] < 0 then begin CxtDedType[k] := a; Result := True; end
  else Result := CxtDedType[k] = a;
  { the same type spelled two ways: an uninstantiated specialization and
    its instance (gcc c-common.cc vec_safe_push (tree_vector_cache, vec):
    T from vec<tree_gc_vec, va_gc>'s argument, the written
    vec<tree, va_gc> *, and from the second argument, the instance pointer) }
  if not Result and Assigned(CxtResolveHook) then
  begin
    Result := CxtResolveHook(CxtDedType[k]) = CxtResolveHook(a);
    if Result then CxtDedType[k] := CxtResolveHook(a);
  end;
end;

{ is class decl c an instance of class template tmpl? }
function CxtIsInstanceOf(c, tmpl: Integer): Boolean;
begin
  Result := (c >= 0) and (CtDPattern[c] >= 0) and
    ((CtDPattern[c] = tmpl) or (CtDPattern[CtDPattern[c]] = tmpl) or (CtDPattern[tmpl] = CtDPattern[c]));
end;

function CxtDeduceType(p, a: Integer): Boolean; forward;

{ deduce from template argument lists: P's (may be dependent) against A's }
{ the deduction slot of the non-type parameter called name, or -1 }
function CxtSlotNamed(const name: AnsiString): Integer;
var i: Integer;
begin
  Result := -1;
  for i := 0 to CxtDedN - 1 do
    if (CtDKind[CxtDedParam[i]] = cdkTValueParm) and (CtDName[CxtDedParam[i]] = name) then begin
      Result := i; Exit;
    end;
end;

{ an element of value pack p as deduced: of p's type, as a lone value
  parameter's result is (an argument folded from a literal has the
  literal's type, or none, and the mangled name showed L?0E) }
function CxtPackValueArg(p, a: Integer): Integer;
var e: Integer;
begin
  e := -1;
  if CxtIsEntityArg(a) then e := CtADecl[a];
  Result := CtArg(2, CtDType[p], -1, e, CtAVal[a]);
end;

{ two deduced value packs, element by element (the same pack deduced twice) }
function CxtSameValueList(a, b: Integer): Boolean;
var i: Integer;
begin
  Result := CtListLen(a) = CtListLen(b);
  if Result then
    for i := 0 to CtListLen(a) - 1 do
      if CtAVal[CtListAt(a, i)] <> CtAVal[CtListAt(b, i)] then begin Result := False; Exit; end;
end;

function CxtSameTypeLoose(a, b, depth: Integer): Boolean; forward;

function CxtTypeKeyS(t: Integer): AnsiString; forward;

{ Does argument a fold to an expression that is not a literal? Folds ONCE,
  before CtANode is read: CxtFoldArg may make an argument (CtArg), and
  `CtANode[CxtFoldArg(pa)]` loaded CtANode's base first, so a grow in the call
  left the read in the freed array. Harmless while freed blocks stayed
  mapped; since big blocks go back to the kernel (fdad6d399d) it was SIGSEGV
  on cmake's cmSubdirCommand.cxx and seven more cmake units. }
function CxtFoldsToNonLiteral(a: Integer): Boolean;
var f: Integer;
begin
  f := CxtFoldArg(a);
  Result := (CtANode[f] >= 0) and not CxtLiteralNode(CtANode[f]);
end;

function CxtDeduceArgs(pl, al: Integer): Boolean;
var i, j, pa, aa, k, pt, rest, fp, fa: Integer;
begin
  Result := False;
  al := CxtFlatArgs(al);
  for i := 0 to CtListLen(pl) - 1 do begin
    pa := CtListAt(pl, i);
    { a value pack expansion (Is...) as the last argument deduces the rest,
      each a value (ix<I...> against _Index_tuple<0, 1>: std::pair's
      piecewise constructor, every index_sequence) }
    if (CtAKind[pa] = 2) and (CtANode[pa] >= 0) and (CtNKind[CtANode[pa]] = cnkPackExpand) and
       (CtNA[CtANode[pa]] >= 0) and (CtNKind[CtNA[CtANode[pa]]] = cnkName) and (CtNQual[CtNA[CtANode[pa]]] = -1) then begin
      k := CxtSlotNamed(CtNStr[CtNA[CtANode[pa]]]);
      if (k < 0) or ((CtDFlags[CxtDedParam[k]] and cdfPack) = 0) or (i <> CtListLen(pl) - 1) then Exit;
      rest := CtList(CtListLen(al) - i);
      for j := i to CtListLen(al) - 1 do begin
        aa := CxtFoldArg(CtListAt(al, j));
        if CtAKind[aa] <> 2 then Exit;
        CtListSet(rest, j - i, CxtPackValueArg(CxtDedParam[k], aa));
      end;
      if (CxtDedPack[k] >= 0) and not CxtSameValueList(CxtDedPack[k], rest) then Exit;
      CxtDedPack[k] := rest;
      Result := True;
      Exit;
    end;
    { a template template parameter pack (Ops...) as the last argument:
      the rest, each a template (cmake's cmRt2CtSelector<Comp, Ops...>;
      the partial specialization never matched and its eval was not
      declared) }
    if (CtAKind[pa] = 4) and (CtADecl[pa] >= 0) and (CtDKind[CtADecl[pa]] = cdkTTmplParm) and
       ((CtDFlags[CtADecl[pa]] and cdfPack) <> 0) then begin
      if i <> CtListLen(pl) - 1 then Exit;
      k := CxtSlot(CtADecl[pa]);
      if k < 0 then Exit;
      rest := CtList(CtListLen(al) - i);
      for j := i to CtListLen(al) - 1 do begin
        aa := CtListAt(al, j);
        if CtAKind[aa] <> 3 then Exit;
        CtListSet(rest, j - i, aa);
      end;
      CxtDedPack[k] := rest;
      Result := True;
      Exit;
    end;
    { a pack expansion P (Ts...) as the last argument deduces from all the rest }
    if (CtAKind[pa] = 1) and (CtTKind[CtAType[pa]] = ctkPack) then begin
      if i <> CtListLen(pl) - 1 then Exit;
      pt := CtTSub[CtAType[pa]];
      if CtTKind[pt] <> ctkTParam then Exit;
      k := CxtSlot(CtTDecl[pt]);
      if k < 0 then Exit;
      rest := CtList(CtListLen(al) - i);
      for j := i to CtListLen(al) - 1 do begin
        aa := CtListAt(al, j);
        if CtAKind[aa] <> 1 then Exit;
        CtListSet(rest, j - i, CtAType[aa]);
      end;
      CxtDedPack[k] := rest;
      Result := True;
      Exit;
    end;
    { a trailing expansion of an expression (`(Is >= 0)...`) deduces
      nothing, a non-deduced context ([temp.deduct.type]/5.3); it matches
      what is left, none included. Against integer_sequence<bool> (Is
      deduced empty from another parameter) it failed here, and fmt's
      is_tuple_formattable_<std::tuple<>> took the false_type overload:
      formatting an empty tuple used the deleted primary formatter }
    if (i >= CtListLen(al)) and (i = CtListLen(pl) - 1) and (CtAKind[pa] = 2) and (CtANode[pa] >= 0) and
       (CtNKind[CtANode[pa]] = cnkPackExpand) then begin Result := True; Exit; end;
    if i >= CtListLen(al) then Exit;
    aa := CtListAt(al, i);
    if (CtAKind[pa] = 1) and (CtAKind[aa] = 1) then begin
      { a template argument with nothing to deduce must be the same type:
        O<char, T> does not match O<int, long> (no conversions in here) }
      if not CxtDependent(CtAType[pa]) then begin
        { Tr<char> written in a partial specialization's pattern against
          the instance Tr<char> in A: one type (libstdc++'s
          hash<basic_string<char, char_traits<char>, _Alloc>>) }
        if not CxtSameTypeLoose(CtAType[pa], CtAType[aa], 0) and
           { or a concrete decltype on one side: doctest's std::size_t, a
             typedef of decltype (sizeof (void *)), in json's index_sequence
             <Is...> = integer_sequence<size_t, Is...> against the instance's
             unsigned long (make_ascii_copyable had no viable function) }
           not (Assigned(CxtResolveHook) and
                ((CtTKind[CtUnqual(CtAType[pa])] = ctkDecltype) or (CtTKind[CtUnqual(CtAType[aa])] = ctkDecltype)) and
                (CxtResolveHook(CtAType[pa]) >= 0) and
                (CxtResolveHook(CtAType[pa]) = CxtResolveHook(CtAType[aa]))) and
           { or one written through an alias template: std::true_type,
             libstdc++'s __bool_constant<true>, is the instance
             integral_constant<bool, true> (fmt's is_back_insert_iterator
             <It, bool_constant<...>> against its true_type default
             never matched, and fmt's three copy<T> overloads were
             ambiguous) }
           (CxtTypeKeyS(CtAType[pa]) <> CxtTypeKeyS(CtAType[aa])) then Exit;
      end else
      if not CxtDeduceType(CtAType[pa], CtAType[aa]) then Exit;
    end else if (CtAKind[pa] = 2) and (CtAKind[aa] = 2) then begin
      { a value parameter named directly binds; anything else must equal }
      k := -1;
      if (CtADecl[pa] >= 0) and (CtDKind[CtADecl[pa]] = cdkTValueParm) then k := CxtSlot(CtADecl[pa])
      else if (CtANode[pa] >= 0) and (CtNKind[CtANode[pa]] = cnkName) and (CtNQual[CtANode[pa]] = -1) then
        k := CxtSlotNamed(CtNStr[CtANode[pa]]);
      if k >= 0 then begin
        { A's value folded first: a written argument that is an expression
          (et<(256)>, extended_tree<WIDEST_INT_MAX_PRECISION> in gcc's
          tree.h) carries no value until it is }
        aa := CxtFoldArg(aa);
        if CxtDedHasVal[k] and (CxtDedVal[k] <> CtAVal[aa]) then Exit;
        if CxtIsEntityArg(aa) then begin
          if CxtDedHasVal[k] and (CxtDedEnt[k] <> CtADecl[aa]) then Exit;
          CxtDedEnt[k] := CtADecl[aa];
        end;
        CxtDedHasVal[k] := True; CxtDedVal[k] := CtAVal[aa];
      end
      { a value written as an expression of the parameters
        (integral_constant<bool, sizeof (It) == 4>, fmt's
        bool_constant<std::is_same<decltype (...), It>::value>): a
        non-deduced context ([temp.deduct.type]/5.3). It folded to 0 here
        and the spec never matched; a partial specialization's
        back-substitution checks it once the rest is deduced }
      else if not CxtIsEntityArg(pa) and CxtFoldsToNonLiteral(pa) then
      else begin
        { each folded before either is read: CxtFoldArg may make an
          argument, and CtArg growing CtAVal between the two reads left the
          first through the freed array (both FPC and pascal26 load the
          array before the second call). Garbage there failed the `false`
          of __ptr_traits_ptr_to<_Tp *, _Tp, false> depending on how many
          arguments a unit had made, so pointer_to of char * came from the
          primary: "a dependent name outside a template instantiation" at
          ptr_traits.h:113 }
        fp := CxtFoldArg(pa);
        fa := CxtFoldArg(aa);
        if CtAVal[fp] <> CtAVal[fa] then Exit;
      end;
    end else if (CtAKind[pa] = 3) and (CtAKind[aa] = 3) then begin
      { a template template parameter binds the template A names
        (`template<template<class...> class Op> struct q<void, Op>`;
        nlohmann/json's detector<..., void_t<Op<Args...>>, Op, Args...>,
        whose is_detected never matched, so has_to_json was false); a
        template written in P must be A's }
      k := -1;
      if (CtADecl[pa] >= 0) and (CtDKind[CtADecl[pa]] = cdkTTmplParm) then k := CxtSlot(CtADecl[pa]);
      if k >= 0 then begin
        if CxtDedHasVal[k] and (CxtDedEnt[k] <> CtADecl[aa]) then Exit;
        CxtDedHasVal[k] := True; CxtDedEnt[k] := CtADecl[aa];
      end else if CtADecl[pa] <> CtADecl[aa] then Exit;
    end else if CtAKind[pa] <> CtAKind[aa] then Exit;
  end;
  { P may leave trailing defaults out (vec<T> against vec<int, va_heap,
    vl_ptr>, gcc's vec_alloc (vec<T> *&)); the deduced P, its defaults
    filled in, must then equal A where it is compared }
  Result := CtListLen(pl) <= CtListLen(al);
end;

{ the template-id P against a class type A, or one of A's bases ([temp.deduct.call]/4.3) }
function CxtDeduceSpecial(p, a: Integer): Boolean;
var c, l, i, k, tm, had, ent: Integer;
begin
  Result := False;
  { P = TT<Ts...> with TT a template template parameter being deduced
    (`template <template <typename...> class D, typename... Ts> class
    MatcherBaseImpl<D<Ts...>>`, googlemock): TT binds A's template, then
    the arguments deduce as for that template. It was compared as a
    template of its own, and no partial specialization of that form
    ever matched }
  if (CtTDecl[p] >= 0) and (CtDKind[CtTDecl[p]] = cdkTTmplParm) and (CtTList[p] >= 0) then
  begin
    k := CxtSlot(CtTDecl[p]);
    if k < 0 then Exit;
    if (CtTKind[CtUnqual(a)] = ctkSpecial) and (CtTList[CtUnqual(a)] >= 0) and (CtTDecl[CtUnqual(a)] >= 0) and
       (CtDKind[CtTDecl[CtUnqual(a)]] = cdkTemplate) and (CxtAliasOf(CtTDecl[CtUnqual(a)]) < 0) then
    begin
      tm := CtTDecl[CtUnqual(a)];
      l := CxtCompleteArgs(tm, CtTList[CtUnqual(a)]);
    end
    else if CtTKind[CtUnqual(a)] = ctkClass then
    begin
      c := CtTDecl[CtUnqual(a)];
      tm := CtDPattern[c];
      if (tm >= 0) and (CtDKind[tm] <> cdkTemplate) then tm := CtDPattern[tm];
      if (tm < 0) or (CtDKind[tm] <> cdkTemplate) or (CtDTArgs[c] < 0) then
      begin
        { or one of A's bases }
        l := CtDBases[c];
        for i := 0 to CtListLen(l) - 1 do
          if CxtDeduceSpecial(p, CtBType[CtListAt(l, i)]) then begin Result := True; Exit; end;
        Exit;
      end;
      l := CtDTArgs[c];
    end
    else Exit;
    if CxtDedHasVal[k] and (CxtDedEnt[k] <> tm) then Exit;
    had := Ord(CxtDedHasVal[k]); ent := CxtDedEnt[k];
    CxtDedHasVal[k] := True; CxtDedEnt[k] := tm;
    Result := CxtDeduceArgs(CtTList[p], l);
    if not Result then begin CxtDedHasVal[k] := had <> 0; CxtDedEnt[k] := ent; end;
    Exit;
  end;
  { a specialization not instantiated yet, written with the same template
    (`pair<const int, long>` in a top-level typedef against the partial
    specialization's pair<const _Key, _Val>): its written arguments }
  if (CtTKind[CtUnqual(a)] = ctkSpecial) and (CtTDecl[CtUnqual(a)] = CtTDecl[p]) and
     (CtTList[CtUnqual(a)] >= 0) and (CxtAliasOf(CtTDecl[p]) < 0) then
  begin
    { its defaults filled in: X<char> against X<A, B> of
      `template <typename A, typename B = int> class X`; gcc's
      wide_int_ref_storage<false> against int_traits' <SE, HDP> }
    Result := CxtDeduceArgs(CtTList[p], CxtCompleteArgs(CtTDecl[p], CtTList[CtUnqual(a)]));
    Exit;
  end;
  if CtTKind[CtUnqual(a)] <> ctkClass then Exit;
  c := CtTDecl[CtUnqual(a)];
  if CxtIsInstanceOf(c, CtTDecl[p]) and (CtDTArgs[c] >= 0) then begin
    Result := CxtDeduceArgs(CtTList[p], CtDTArgs[c]);
    if Result then Exit;
  end;
  l := CtDBases[c];
  for i := 0 to CtListLen(l) - 1 do
    if CxtDeduceSpecial(p, CtBType[CtListAt(l, i)]) then begin Result := True; Exit; end;
end;

{ structural deduction of P from A; a P without template parameters
  deduces nothing and is left to the implicit conversion check }
{ an array type's cv is its element's ([basic.type.qualifier]/3); pxx
  keeps it on the innermost element, the array itself unqualified }
function CxtElemCv(t: Integer): Integer;
begin
  while (t >= 0) and (CtTKind[t] = ctkArray) do t := CtTSub[t];
  if t < 0 then Result := 0 else Result := CtTCv[t];
end;

{ t with cv taken off (an array: off its innermost element) }
function CxtDropCv(t, cv: Integer): Integer;
begin
  if (t >= 0) and (CtTKind[t] = ctkArray) then
    Result := CtTIntern(ctkArray, 0, 0, CxtDropCv(CtTSub[t], cv), -1, -1, 0, 0, -1, CtTN[t], '')
  else
    Result := CtTyCv(CtUnqual(t), CtTCv[t] and not cv);
end;

function CxtDeduceType(p, a: Integer): Boolean;
var k, i, up, ua, pcv, acv, n, rest: Integer;
begin
  Result := True;
  if (p < 0) or not CxtDependent(p) then Exit;
  pcv := CtTCv[p]; acv := CtTCv[a];
  up := p; ua := a;
  if CtTKind[p] = ctkTParam then begin
    k := CxtSlot(CtTDecl[p]);
    if k < 0 then Exit;   { an outer template's parameter: already bound }
    { P = cv T matches A = cv' U with cv subset of cv': T = U with cv' minus
      cv. An array A's cv is its element's: const T (&)[N] from int[2][3]
      binds T = int[3] (P's element const int[3] after the reference adds
      const); read off the array, it was 0 and std::size of a 2-D array
      had no viable function (llvm CommandLineTest) }
    if (a >= 0) and (CtTKind[a] = ctkArray) then acv := CxtElemCv(a);
    if (pcv and not acv) <> 0 then begin Result := False; Exit; end;
    if (a >= 0) and (CtTKind[a] = ctkArray) then Result := CxtBindType(k, CxtDropCv(a, pcv))
    else Result := CxtBindType(k, CtTyCv(CtUnqual(a), acv and not pcv));
    Exit;
  end;
  if (pcv and not acv) <> 0 then begin Result := False; Exit; end;
  up := CtUnqual(p); ua := CtUnqual(a);
  case CtTKind[up] of
    ctkPtr, ctkLRef, ctkRRef: begin
      if CtTKind[ua] <> CtTKind[up] then begin Result := False; Exit; end;
      Result := CxtDeduceType(CtTSub[up], CtTSub[ua]);
    end;
    ctkArray: begin
      if CtTKind[ua] <> ctkArray then begin Result := False; Exit; end;
      Result := CxtDeduceType(CtTSub[up], CtTSub[ua]);
      { T (&)[N]: N from A's bound (std::swap of arrays) }
      if Result and (CtTN[up] <= -2) and (CtTN[ua] >= 0) then begin
        n := -2 - CtTN[up];
        k := -1;
        if (CtNKind[n] = cnkName) and (CtNDecl[n] >= 0) and (CtDKind[CtNDecl[n]] = cdkTValueParm) then k := CxtSlot(CtNDecl[n])
        else if (CtNKind[n] = cnkName) and (CtNQual[n] = -1) then k := CxtSlotNamed(CtNStr[n]);
        if k >= 0 then begin
          if CxtDedHasVal[k] and (CxtDedVal[k] <> CtTN[ua]) then begin Result := False; Exit; end;
          CxtDedHasVal[k] := True; CxtDedVal[k] := CtTN[ua];
        end;
      end else if Result and (CtTN[up] >= 0) and (CtTN[ua] >= 0) and (CtTN[up] <> CtTN[ua]) then Result := False;
    end;
    ctkMemPtr: begin
      if CtTKind[ua] <> ctkMemPtr then begin Result := False; Exit; end;
      Result := CxtDeduceType(CtTSub[up], CtTSub[ua]) and CxtDeduceType(CtTSub2[up], CtTSub2[ua]);
    end;
    ctkFunc: begin
      if CtTKind[ua] <> ctkFunc then begin Result := False; Exit; end;
      { a member function's cv and ref-qualifiers are part of its type and
        match exactly: T (C::*)() const & took &E::getInfo (const, no
        ref-qualifier) too, and gmock's testing::Property was ambiguous
        (llvm unittests/Support/ErrorTest.cpp) }
      if (CtTRefQ[up] <> CtTRefQ[ua]) or (CtTCv[up] <> CtTCv[ua]) then begin Result := False; Exit; end;
      { noexcept (N): N is whether A is noexcept ([temp.deduct.type]/8) }
      if CtTN[up] <= -2 then begin
        n := -2 - CtTN[up];
        k := -1;
        if (CtNKind[n] = cnkName) and (CtNDecl[n] >= 0) and (CtDKind[CtNDecl[n]] = cdkTValueParm) then k := CxtSlot(CtNDecl[n]);
        if k >= 0 then begin
          if (CtTFlags[ua] and ctfNoexcept) <> 0 then i := 1 else i := 0;
          if CxtDedHasVal[k] and (CxtDedVal[k] <> i) then begin Result := False; Exit; end;
          CxtDedHasVal[k] := True; CxtDedVal[k] := i;
        end;
      end;
      n := CtListLen(CtTList[up]);
      { R(A...): a trailing pack of parameters takes the rest of A's }
      if (n > 0) and (CtTKind[CtListAt(CtTList[up], n - 1)] = ctkPack) and
         (CtTKind[CtTSub[CtListAt(CtTList[up], n - 1)]] = ctkTParam) then begin
        k := CxtSlot(CtTDecl[CtTSub[CtListAt(CtTList[up], n - 1)]]);
        if (k < 0) or (CtListLen(CtTList[ua]) < n - 1) then begin Result := False; Exit; end;
        Result := CxtDeduceType(CtTSub[up], CtTSub[ua]);
        for i := 0 to n - 2 do
          if Result then Result := CxtDeduceType(CtListAt(CtTList[up], i), CtListAt(CtTList[ua], i));
        if not Result then Exit;
        rest := CtList(CtListLen(CtTList[ua]) - (n - 1));
        for i := n - 1 to CtListLen(CtTList[ua]) - 1 do CtListSet(rest, i - (n - 1), CtListAt(CtTList[ua], i));
        CxtDedPack[k] := rest;
        Exit;
      end;
      if CtListLen(CtTList[up]) <> CtListLen(CtTList[ua]) then begin
        Result := False; Exit;
      end;
      Result := CxtDeduceType(CtTSub[up], CtTSub[ua]);
      for i := 0 to CtListLen(CtTList[up]) - 1 do
        if Result then Result := CxtDeduceType(CtListAt(CtTList[up], i), CtListAt(CtTList[ua], i));
    end;
    ctkSpecial:
      if CxtAliasOf(CtTDecl[up]) >= 0 then begin
        { an alias template's specialization is its pattern: P = ptr<T> is T* }
        CxtPushCtx(CxtParams(CtTDecl[up]), CtTList[up]);
        k := CxtSubstType(CtDType[CxtAliasOf(CtTDecl[up])]);
        CxtPopCtx;
        Result := CxtDeduceType(CtTyCv(k, pcv), a);
      end else
        Result := CxtDeduceSpecial(up, ua);
    ctkDependent: Result := True;   { a non-deduced context }
  end;
end;

{ one call argument (node n) against function parameter type p ([temp.deduct.call]/2-4) }
{ the type deduction sees for function d of an overload set: a pointer to
  member for `&C::f` of a non-static member, else a pointer to the function
  (P a reference: the function type); -1 when none }
function CxtOverloadSetType(p, n, d: Integer): Integer;
var c: Integer;
begin
  Result := -1;
  if (d < 0) or (CtDKind[d] <> cdkFunc) or (CtDType[d] < 0) then Exit;
  if (CtDScope[d] >= 0) and (CtSKind[CtDScope[d]] = cskClass) and ((CtDFlags[d] and cdfStatic) = 0) then begin
    if CtNKind[n] <> cnkUnary then Exit;
    c := CtSOwner[CtDScope[d]];
    if c < 0 then Exit;
    Result := CtTyMemPtr(CtDType[d], CtTyClass(c));
    Exit;
  end;
  if CtIsRef(p) then Result := CtDType[d] else Result := CtTyPtr(CtDType[d]);
end;

{ the same type, also once resolved (a typedef'd `Stmt::child_range`, an
  iterator_range<...> specialization, against the instance class) }
function CxtShapeSameT(a, b: Integer): Boolean;
begin
  Result := a = b;
  if not Result and (a >= 0) and (b >= 0) and Assigned(CxtResolveHook) then
    Result := CxtResolveHook(a) = CxtResolveHook(b);
end;

{ does A's function type have P's shape where P names no parameter: the
  same cv and ref qualifiers, the same non-dependent return and parameter
  types (children () beside children () const) }
function CxtFuncShapeOk(p, a: Integer): Boolean;
var i: Integer;
begin
  Result := True;
  p := CtUnqual(p); a := CtUnqual(a);
  while (p >= 0) and (a >= 0) and (CtTKind[p] = CtTKind[a]) and (CtTKind[p] in [ctkPtr, ctkMemPtr, ctkLRef, ctkRRef]) do begin
    p := CtUnqual(CtTSub[p]); a := CtUnqual(CtTSub[a]);
  end;
  if (p < 0) or (a < 0) or (CtTKind[p] <> ctkFunc) or (CtTKind[a] <> ctkFunc) then Exit;
  if (CtTCv[p] <> CtTCv[a]) or (CtTRefQ[p] <> CtTRefQ[a]) or (CtListLen(CtTList[p]) <> CtListLen(CtTList[a])) then begin
    Result := False; Exit;
  end;
  if (CtTSub[p] >= 0) and not CxtDependent(CtTSub[p]) and not CxtShapeSameT(CtTSub[p], CtTSub[a]) then begin Result := False; Exit; end;
  for i := 0 to CtListLen(CtTList[p]) - 1 do
    if not CxtDependent(CtListAt(CtTList[p], i)) and not CxtShapeSameT(CtListAt(CtTList[p], i), CtListAt(CtTList[a], i)) then begin
      Result := False; Exit;
    end;
end;

function CxtDeduceOverloadSet(p, n: Integer): Boolean;
var l, i, d, t, cnt, good, k, cnt2, good2: Integer; pp: Integer;
begin
  Result := True;
  l := CtNList[n];
  pp := CtUnqual(CtNonRef(p));
  cnt := 0; good := -1; cnt2 := 0; good2 := -1;
  for i := 0 to CtListLen(l) - 1 do begin
    d := CtListAt(l, i);
    k := 0;
    while (d >= 0) and (CtDKind[d] = cdkUsing) and (CtDTarget[d] >= 0) and (k < 8) do begin d := CtDTarget[d]; Inc(k); end;
    if d < 0 then Continue;
    if CtDKind[d] = cdkTemplate then Exit;   { non-deduced }
    t := CxtOverloadSetType(p, n, d);
    if t < 0 then Continue;
    CxtDedPush;
    if CxtDeduceType(pp, t) then begin
      Inc(cnt); good := t;
      if CxtFuncShapeOk(pp, t) then begin Inc(cnt2); good2 := t; end;
    end;
    CxtDedPop;
  end;
  if cnt = 1 then Result := CxtDeduceType(pp, good)
  else if (cnt > 1) and (cnt2 = 1) then Result := CxtDeduceType(pp, good2);
end;

function CxtDeduceArg(p, n: Integer): Boolean;
var a, ref, k: Integer;
begin
  { a braced list against a P with nothing to deduce ([temp.deduct.call]/1:
    a non-deduced context unless P is initializer_list or an array): the
    conversion is overload resolution'''s. `const T &` of a constructor
    template in pair<pair<..>, ..> is const pair<unsigned, unsigned> &, a
    template-id that matched no list (gcc tree-vect-slp
    vperm.quick_push ({{p.first, 0}, ...})) }
  if (n >= 0) and (CtNKind[n] = cnkInitList) and not CxtDependent(p) then begin
    Result := True; Exit;
  end;
  { ... and, a bare list (not T{...}, which has its type), against a P
    that is neither an initializer_list nor an array, whatever it holds: `template<class I> f (I, I)` called f (it, {})
    deduces I from it alone, and the list converts to I afterwards (the
    istreambuf_iterator range constructor of basic_string in jsoncpp's
    json_reader) }
  if (n >= 0) and (CtNKind[n] = cnkInitList) and (CtNType[n] < 0) then begin
    k := CtUnqual(CtNonRef(p));
    if (CtTKind[k] <> ctkArray) and
       not ((CtTKind[k] = ctkSpecial) and (CtTDecl[k] >= 0) and (CtDName[CtTDecl[k]] = 'initializer_list')) then begin
      Result := True; Exit;
    end;
  end;
  { a bare list against initializer_list<P'> ([temp.deduct.call]/1): P'
    from each element, all agreeing. std::max ({alignof (char), alignof
    (double)}) and any f ({1, 2, 3}) with f (initializer_list<T>) had no
    viable function (LLVMSupport's AlignOf.h:26 in 8 units) }
  if (n >= 0) and (CtNKind[n] = cnkInitList) and (CtNType[n] < 0) then begin
    k := CtUnqual(CtNonRef(p));
    if (CtTKind[k] = ctkSpecial) and (CtTDecl[k] >= 0) and (CtDName[CtTDecl[k]] = 'initializer_list') and
       (CtListLen(CtTList[k]) = 1) and (CtAKind[CtListAt(CtTList[k], 0)] = 1) and CxtDependent(k) then begin
      ref := CtAType[CtListAt(CtTList[k], 0)];
      a := CtNKid[n];
      Result := True;
      while (a >= 0) and Result do begin
        Result := CxtDeduceArg(ref, a);
        a := CtNNext[a];
      end;
      Exit;
    end;
  end;
  { any P with no template parameter in it deduces nothing; the argument
    converts as for a non-template ([temp.arg.explicit]/6): an alias
    template's specialization taken by reference from a derived object
    (gcc rtl-ssa next_call_clobbers (insn_call_clobbers_tree &, ...) given
    an ebb_call_clobbers_info, insn_call_clobbers_tree being
    default_splay_tree<insn_call_clobbers_note *>) }
  if (n >= 0) and not CxtDependent(p) then begin
    Result := True; Exit;
  end;
  { an overload set ([temp.deduct.call]/6): each function tried, the
    deduction kept when exactly one succeeds; a set holding a template, or
    none or several succeeding, deduce nothing. clang Stmt.cpp's
    implements_children (&WhileStmt::children), children () beside
    children () const against `children_t T::*`: the template was
    dropped, and the Stmt::* overload's `bad` met is_good (good) }
  if (n >= 0) and (CtNType[n] < 0) and (CtNList[n] >= 0) and
     ((CtNKind[n] = cnkName) or ((CtNKind[n] = cnkUnary) and (CtNOp[n] = '&'))) then begin
    Result := CxtDeduceOverloadSet(p, n);
    Exit;
  end;
  a := CtNType[n];
  if CtIsRef(p) then begin
    ref := CtNonRef(p);
    { a forwarding reference: T&& (no cv) with an lvalue deduces T = A& }
    if (CtTKind[p] = ctkRRef) and (CtTKind[ref] = ctkTParam) and (CtTCv[ref] = 0) and (CtNCat[n] = ccLvalue) then begin
      k := CxtSlot(CtTDecl[ref]);
      if k >= 0 then begin Result := CxtBindType(k, CtTyLRef(a)); Exit; end;
    end;
    { P = cv T&: P's own cv is matched off A's (the deduced A may be more
      cv-qualified than A), the rest deduces structurally }
    a := CtTyCv(CtUnqual(a), CtTCv[a] and not CtTCv[ref]);
    { an array's cv is its element's ([basic.type.qualifier]/3): const T &
      from a string literal (const char[21]) deduces T = char[21]. T was
      const char[21], and cmake's enable_if_pathable<Source> (char * after
      decay) rejected it, so cmCMakePath::Append ("x") was ambiguous between
      two converting overloads (cmLocalUnixMakefileGenerator3), or quietly
      took the wrong one }
    if (CtTCv[ref] <> 0) and (CtTKind[CtUnqual(ref)] = ctkTParam) and (CtTKind[CtUnqual(a)] = ctkArray) and
       ((CxtElemCv(a) and CtTCv[ref]) <> 0) then
      a := CxtDropCv(CtUnqual(a), CtTCv[ref]);   { any rank: const int[4][5] gives int[4][5] }
    { const T (&)[N] from char[20]: the reference binds to a more
      cv-qualified array, so the element takes P's element cv first
      (std::size (buf) of a plain char array had no viable function:
      llvm NativeFormatting.cpp, Signals.inc) }
    if (CtTKind[CtUnqual(ref)] = ctkArray) and (CtTKind[CtUnqual(a)] = ctkArray) and
       (CtTSub[CtUnqual(ref)] >= 0) and (CtTSub[CtUnqual(a)] >= 0) and
       ((CtTCv[CtTSub[CtUnqual(ref)]] and not CtTCv[CtTSub[CtUnqual(a)]]) <> 0) then
      a := CtTyCv(CtTyArray(CtTyCv(CtUnqual(CtTSub[CtUnqual(a)]),
             CtTCv[CtTSub[CtUnqual(a)]] or CtTCv[CtTSub[CtUnqual(ref)]]), CtTN[CtUnqual(a)]), CtTCv[a]);
    Result := CxtDeduceType(CtUnqual(ref), a);
    Exit;
  end;
  { P not a reference: decay A, drop its top-level cv }
  if CtTKind[CtUnqual(a)] = ctkArray then a := CtTyPtr(CtTSub[CtUnqual(a)])
  else if CtTKind[CtUnqual(a)] = ctkFunc then a := CtTyPtr(CtUnqual(a))
  else a := CtUnqual(a);
  p := CtUnqual(p);
  { [temp.deduct.call]/4: a qualification conversion may make A's pointee
    as cv-qualified as P's (const T* from int*) }
  if (CtTKind[p] = ctkPtr) and (CtTKind[a] = ctkPtr) and ((CtTCv[CtTSub[p]] and not CtTCv[CtTSub[a]]) <> 0) then
    a := CtTyPtr(CtTyCv(CtUnqual(CtTSub[a]), CtTCv[CtTSub[a]] or CtTCv[CtTSub[p]]));
  Result := CxtDeduceType(p, a);
  { a pointer to a template-id may deduce from a pointer to a derived class }
  if (not Result) and (CtTKind[p] = ctkPtr) and (CtTKind[CtUnqual(CtTSub[p])] = ctkSpecial) and (CtTKind[a] = ctkPtr) then
    Result := CxtDeduceSpecial(CtUnqual(CtTSub[p]), CtTSub[a]);
end;

{ deduction slots for params, the explicit arguments filling the first;
  False when there are too many }
{ an explicit type argument as deduction binds it: a non-dependent class
  template specialization is its instance (tt = ic<bool, true>, its value
  argument folded), so the specialization's name mangles as g++'s }
function CxtConcreteType(t: Integer): Integer;
var u, c: Integer;
begin
  Result := t;
  if t < 0 then Exit;
  u := CtUnqual(t);
  if (CtTKind[u] = ctkSpecial) and not CxtDependent(u) then begin
    c := CxtClassOf(u);
    if c >= 0 then Result := CtTyCv(CtTyClass(c), CtTCv[t]);
  end;
end;

function CxtDedStart(params, explicitTArgs: Integer): Boolean;
var i, j, k, m, pl: Integer;
begin
  Result := False;
  { the explicit arguments resolved first: making one's instance can
    deduce another call (a default `bool = is_trivially_destructible<T>::
    value`, whose is_destructible resolves a function template), and that
    deduction resets the CxtDed* slots this one is filling. With
    Tester<S<int>, false> () the `false` then went to the inner
    deduction's slots, and Tester had no viable candidate (llvm
    TypeTraitsTest's TrivialityTester<SmallVector<int>, false, false>).
    The instances are memoized, so the loop below finds them again }
  for i := 0 to CtListLen(explicitTArgs) - 1 do
  begin
    j := CxtFoldArg(CtListAt(explicitTArgs, i));
    if CtAKind[j] = 1 then CxtConcreteType(CtAType[j])
    else if CtAKind[j] = 4 then
      for m := 0 to CtListLen(CtAType[j]) - 1 do
        if CtAKind[CtListAt(CtAType[j], m)] = 1 then CxtConcreteType(CtAType[CtListAt(CtAType[j], m)]);
  end;
  CxtDedN := CtListLen(params);
  SetLength(CxtDedParam, CxtDedN + 1); SetLength(CxtDedType, CxtDedN + 1);
  SetLength(CxtDedVal, CxtDedN + 1); SetLength(CxtDedHasVal, CxtDedN + 1); SetLength(CxtDedPack, CxtDedN + 1); SetLength(CxtDedEnt, CxtDedN + 1);
  for i := 0 to CxtDedN - 1 do begin
    CxtDedParam[i] := CtListAt(params, i); CxtDedType[i] := -1;
    CxtDedHasVal[i] := False; CxtDedVal[i] := 0; CxtDedPack[i] := -1; CxtDedEnt[i] := -1;
  end;
  { explicit arguments fill the first parameters; a pack takes the rest
  (__and_fn<_Bn...>(0)) }
  for i := 0 to CtListLen(explicitTArgs) - 1 do begin
    if i >= CxtDedN then begin CxtWhy := 'too many template arguments'; Exit; end;
    if (CtDFlags[CxtDedParam[i]] and cdfPack) <> 0 then begin
      pl := CtList(CtListLen(explicitTArgs) - i);
      for k := i to CtListLen(explicitTArgs) - 1 do begin
        j := CtListAt(explicitTArgs, k);
        if CtAKind[j] = 4 then begin
          { an already grouped pack argument }
          pl := CtList(CtListLen(CtAType[j]));
          for m := 0 to CtListLen(CtAType[j]) - 1 do
            if CtDKind[CxtDedParam[i]] = cdkTValueParm then CtListSet(pl, m, CxtPackValueArg(CxtDedParam[i], CxtFoldArg(CtListAt(CtAType[j], m))))
            else CtListSet(pl, m, CtAType[CtListAt(CtAType[j], m)]);
          Break;
        end;
        if CtDKind[CxtDedParam[i]] = cdkTValueParm then begin
          { a value pack given explicitly (f<1, 2> (), template <int... N>) }
          j := CxtFoldArg(j);
          if CtAKind[j] <> 2 then begin CxtWhy := 'a type given for a non-type pack'; Exit; end;
          CtListSet(pl, k - i, CxtPackValueArg(CxtDedParam[i], j));
          Continue;
        end;
        if CtAKind[j] <> 1 then begin CxtWhy := 'a non-type pack argument given explicitly'; Exit; end;
        CtListSet(pl, k - i, CxtConcreteType(CtAType[j]));
      end;
      CxtDedPack[i] := pl;
      Break;
    end;
    j := CxtFoldArg(CtListAt(explicitTArgs, i));
    { a literal given for a type parameter: this template is not viable
      (std::get<0> (pair) against get<_Tp, _Up> (pair<_Tp, _Up> &), which
      made the call ambiguous). Only a literal: a type misread as a value
      is still taken. A value with no expression (a value parameter
      substituted: std::get<I> (declval<Tp> ()) in fmt's get_formatters,
      I deduced) is a value as surely: every by-type get (pair) took it,
      and the call had no viable function (ranges-test, a map) }
    if (i < CxtDedN) and (CtDKind[CxtDedParam[i]] = cdkTTypeParm) and (CtAKind[j] = 2) and
       ((CtANode[j] < 0) or CxtLiteralNode(CtANode[j])) then begin
      CxtWhy := 'a value given for a type parameter'; Exit;
    end;
    if CtAKind[j] = 1 then CxtDedType[i] := CxtConcreteType(CtAType[j])
    else if CtAKind[j] = 2 then begin
      CxtDedHasVal[i] := True; CxtDedVal[i] := CtAVal[j];
      if CxtIsEntityArg(j) then CxtDedEnt[i] := CtADecl[j];
      { `template <auto A>` given explicitly: the type it takes, from the
        argument as written (the fold above dropped its expression). A
        value parameter's type slot is otherwise unused; CxtDedResult
        reads it. alignTo<static_cast<uint8_t> (128)> (v) took the
        placeholder, so A was an int (mangled LDa128E, g++ Lh128E) and
        llvm MathExtras' alignTo<A> did not wrap in uint8_t }
      if (i < CxtDedN) and (CtDKind[CxtDedParam[i]] = cdkTValueParm) and
         (CtDType[CxtDedParam[i]] >= 0) and (CtTKind[CtUnqual(CtDType[CxtDedParam[i]])] = ctkAuto) then
        CxtDedType[i] := CxtAutoArgType(CtListAt(explicitTArgs, i));
    end
    { a template for a template template parameter (f<std::less> (a, b)),
      kept as CxtDedResult reads it }
    else if (CtAKind[j] = 3) and (CtADecl[j] >= 0) then begin
      CxtDedHasVal[i] := True; CxtDedEnt[i] := CtADecl[j];
    end;
  end;
  Result := True;
end;

{ after deduction: the template arguments (defaults filled, an undeduced
  pack empty), -1 when one is missing or substituting them into the
  function type fails }
{ function template tmpl's function type, as deduction sees it. A member
  template of a class template instance (Os<char>::ins<V>) is a clone whose
  pattern is the template's member template: its function's type with the
  instance's arguments substituted, its own parameters left in place }
function CxtFuncPatternType(tmpl: Integer): Integer;
var pat, pushed: Integer;
begin
  pat := CtDPattern[tmpl];
  if (pat >= 0) and (CtDKind[pat] = cdkTemplate) and (CtDType[tmpl] >= 0) then Result := CtDType[tmpl]
  else if (pat >= 0) and (CtDKind[pat] = cdkTemplate) and (CtDPattern[pat] >= 0) then begin
    pushed := CxtPushEnclosing(CtDScope[tmpl]);
    Result := CxtSubstType(CtDType[CtDPattern[pat]]);
    while pushed > 0 do begin CxtPopCtx; pushed := pushed - 1; end;
  end else
    Result := CtDType[pat];
end;

function CxtFoldedArgs(l: Integer): Integer; forward;
function CxtArgsKeyS(l: Integer): AnsiString; forward;

{ the instance memo (CxtSpecTmpl/Decl/Key) indexed by template and key:
  a linear scan of every instance ever made, on every instantiation
  request, was most of a typed-test unit's time (llvm SmallVectorTest:
  49 minutes). Open addressing; a slot holds entry index + 1. The memo
  only grows, and an earlier entry stays first on its probe path, so the
  first match is the one the scan found }
var CxtSpecHash: array of Integer; CxtSpecHashCap: Integer = 0;

function CxtSpecHashOf(tmpl: Integer; const key: AnsiString): Integer;
var h: Int64; i: Integer;
begin
  h := tmpl and $3FFFFFFF;
  for i := 1 to Length(key) do h := ((h * 16777619) xor Ord(key[i])) and $3FFFFFFF;
  Result := Integer(h);
end;

procedure CxtSpecHashPut(e: Integer);
var j: Integer;
begin
  j := CxtSpecHashOf(CxtSpecTmpl[e], CxtSpecKey[e]) and (CxtSpecHashCap - 1);
  while CxtSpecHash[j] <> 0 do j := (j + 1) and (CxtSpecHashCap - 1);
  CxtSpecHash[j] := e + 1;
end;

{ entry index of tmpl's instance for key, -1 when none }
function CxtSpecLookup(tmpl: Integer; const key: AnsiString): Integer;
var j, e: Integer;
begin
  Result := -1;
  if CxtSpecHashCap = 0 then Exit;
  j := CxtSpecHashOf(tmpl, key) and (CxtSpecHashCap - 1);
  while CxtSpecHash[j] <> 0 do
  begin
    e := CxtSpecHash[j] - 1;
    if (CxtSpecTmpl[e] = tmpl) and (CxtSpecKey[e] = key) then begin Result := e; Exit; end;
    j := (j + 1) and (CxtSpecHashCap - 1);
  end;
end;

procedure CxtSpecAdd(tmpl, d: Integer; const key: AnsiString);
var i: Integer;
begin
  if CxtSpecN >= Length(CxtSpecTmpl) then begin
    SetLength(CxtSpecTmpl, CxtSpecN * 2 + 16); SetLength(CxtSpecDecl, CxtSpecN * 2 + 16);
    SetLength(CxtSpecKey, CxtSpecN * 2 + 16); SetLength(CxtSpecEpoch, CxtSpecN * 2 + 16);
  end;
  CxtSpecTmpl[CxtSpecN] := tmpl; CxtSpecDecl[CxtSpecN] := d; CxtSpecKey[CxtSpecN] := key;
  CxtSpecEpoch[CxtSpecN] := CtClassSpecEpoch;
  CxtSpecN := CxtSpecN + 1;
  if CxtSpecN * 2 > CxtSpecHashCap then
  begin
    if CxtSpecHashCap = 0 then CxtSpecHashCap := 1024;
    while CxtSpecN * 2 > CxtSpecHashCap do CxtSpecHashCap := CxtSpecHashCap * 2;
    SetLength(CxtSpecHash, CxtSpecHashCap);
    for i := 0 to CxtSpecHashCap - 1 do CxtSpecHash[i] := 0;
    for i := 0 to CxtSpecN - 1 do CxtSpecHashPut(i);
  end
  else CxtSpecHashPut(CxtSpecN - 1);
end;

{ CxtFindInstance never instantiates, and keying its arguments must not
  either: inside it a template-id argument with no instance yet is a miss
  (CxtFindMiss), because an instance whose key names that argument made the
  argument's instance when it was keyed. Instantiated only to be keyed,
  llvm Attributor.h's PotentialValuesState was made in the middle of
  std::pair's members (a base lookup from the open class AAPotentialValues,
  CpLookupBases -> CxtFoundSpecScope), the pair had no size in that cycle,
  and SmallVector's set_size had no viable function }
var CxtFindNoInst: Integer = 0;
    CxtFindMiss: Boolean = False;

{ the existing instance of class template tmpl for targs, -1 when none
  (never instantiates) }
function CxtFindInstance(tmpl, targs: Integer): Integer;
var key: AnsiString; i: Integer; miss: Boolean;
begin
  Result := -1;
  if (tmpl < 0) or (CtDKind[tmpl] <> cdkTemplate) or (targs < 0) then Exit;
  miss := CxtFindMiss;
  CxtFindMiss := False;
  Inc(CxtFindNoInst);
  key := 'class:' + CxtArgsKeyS(CxtFoldedArgs(CxtCompleteArgs(tmpl, targs)));
  Dec(CxtFindNoInst);
  if CxtFindMiss then begin CxtFindMiss := miss; Exit; end;
  CxtFindMiss := miss;
  i := CxtSpecLookup(tmpl, key);
  if i >= 0 then begin Result := CxtSpecDecl[i]; Exit; end;
end;

{ type t with each closed template-id pointee that has an instance already
  replaced by that instance class; nothing is instantiated. Pointees only:
  the same for references and by-value made std::pair<std::pair<..>, ..>
  constructible, which then never finished compiling (an endless
  __or_/__and_ trait evaluation; backlog
  bug-c-cxx17-template-id-class-argument-param-types-and-pair-of-pair) }
function CxtExistingInstances(t: Integer): Integer;
var u, s, d: Integer;
begin
  Result := t;
  if t < 0 then Exit;
  u := CtUnqual(t);
  case CtTKind[u] of
    ctkPtr: begin
      s := CtTSub[u];
      if (CtTKind[CtUnqual(s)] = ctkSpecial) and (CtTList[CtUnqual(s)] >= 0) then begin
        d := CxtFindInstance(CtTDecl[CtUnqual(s)], CtTList[CtUnqual(s)]);
        if d >= 0 then s := CtTyCv(CtTyClass(d), CtTCv[s]);
      end
      else s := CxtExistingInstances(s);
      if s <> CtTSub[u] then Result := CtTyCv(CtTyPtr(s), CtTCv[t]);
    end;
  end;
end;

{ types a and b equal, a closed template-id counting as its existing
  instance (a function given for `bool (*f)(..., Arg)` with Arg =
  vec<const T *> * as written, the function taking the instance: gcc
  hash_map::traverse<vec<...> *, add_decl_warning>) }
function CxtSameTypeLoose(a, b, depth: Integer): Boolean;
var ua, ub, i, d: Integer; sf: Boolean;
begin
  Result := a = b;
  if Result or (a < 0) or (b < 0) or (depth > 12) then Exit;
  if CtTCv[a] <> CtTCv[b] then Exit;
  ua := CtUnqual(a); ub := CtUnqual(b);
  if ua = ub then begin Result := True; Exit; end;
  if (CtTKind[ua] = ctkSpecial) and (CtTKind[ub] = ctkClass) then begin d := ua; ua := ub; ub := d; end;
  if (CtTKind[ua] = ctkClass) and (CtTKind[ub] = ctkSpecial) then begin
    Result := (CtTList[ub] >= 0) and (CxtFindInstance(CtTDecl[ub], CtTList[ub]) = CtTDecl[ua]);
    Exit;
  end;
  { two template-ids of one specialization, written with and without its
    defaulted arguments (gcc tree-cfg's traverse<hash_set<gimple *> *,
    verify_eh_throw_stmt_node>: hash_set<gimple *> against the parameter
    type's hash_set<gimple *, false, default_hash_traits<gimple *>>) }
  if (CtTKind[ua] = ctkSpecial) and (CtTKind[ub] = ctkSpecial) and (CtTDecl[ua] = CtTDecl[ub]) and
     (CtTList[ua] >= 0) and (CtTList[ub] >= 0) and
     not CxtArgsDependent(CtTList[ua]) and not CxtArgsDependent(CtTList[ub]) then begin
    sf := CxtSubstFailed;
    Result := CxtArgsKeyS(CxtFoldedArgs(CxtCompleteArgs(CtTDecl[ua], CtTList[ua]))) =
              CxtArgsKeyS(CxtFoldedArgs(CxtCompleteArgs(CtTDecl[ub], CtTList[ub])));
    if CxtSubstFailed then Result := False;
    CxtSubstFailed := sf;
    Exit;
  end;
  if CtTKind[ua] <> CtTKind[ub] then Exit;
  case CtTKind[ua] of
    ctkPtr, ctkLRef, ctkRRef: Result := CxtSameTypeLoose(CtTSub[ua], CtTSub[ub], depth + 1);
    ctkMemPtr: Result := CxtSameTypeLoose(CtTSub[ua], CtTSub[ub], depth + 1) and
                         CxtSameTypeLoose(CtTSub2[ua], CtTSub2[ub], depth + 1);
    ctkFunc: begin
      if (CtListLen(CtTList[ua]) <> CtListLen(CtTList[ub])) or (CtTFlags[ua] <> CtTFlags[ub]) then Exit;
      if not CxtSameTypeLoose(CtTSub[ua], CtTSub[ub], depth + 1) then Exit;
      for i := 0 to CtListLen(CtTList[ua]) - 1 do
        if not CxtSameTypeLoose(CtListAt(CtTList[ua], i), CtListAt(CtTList[ub], i), depth + 1) then Exit;
      Result := True;
    end;
  end;
end;

{ the deduction slots set back from a snapshot: a default substituted
  while finishing a deduction can instantiate a class whose members pick
  overloads by deduction, which reuses the global slots for its own
  parameters (an outer slot read back afterwards held a stale or zero
  entity: std::pair's converting constructor's `bool = true` mangled as
  XadL_Z<declaration 0>E, its address, in gcc's gimple-match-exports.cc) }
procedure CxtDedPut(n: Integer; const sP, sT, sPk, sE: array of Integer; const sV: array of Int64;
                    const sH: array of Boolean);
var i: Integer;
begin
  CxtDedN := n;
  SetLength(CxtDedParam, n + 1); SetLength(CxtDedType, n + 1);
  SetLength(CxtDedVal, n + 1); SetLength(CxtDedHasVal, n + 1); SetLength(CxtDedPack, n + 1); SetLength(CxtDedEnt, n + 1);
  for i := 0 to n - 1 do begin
    CxtDedParam[i] := sP[i]; CxtDedType[i] := sT[i]; CxtDedPack[i] := sPk[i];
    CxtDedVal[i] := sV[i]; CxtDedHasVal[i] := sH[i]; CxtDedEnt[i] := sE[i];
  end;
end;

{ does expression node e (written in scope sc) name, unqualified, a member
  of an enclosing class? }
function CxtNodeNamesClassMember(e, sc: Integer): Boolean;
var s, k: Integer;
begin
  Result := False;
  if e < 0 then Exit;
  if (CtNKind[e] = cnkName) and (CtNQual[e] < 0) then
  begin
    s := sc;
    while (s >= 0) and (CtSKind[s] <> cskNamespace) do
    begin
      if CpLookupIn(s, CtNStr[e]) >= 0 then
      begin
        Result := CtSKind[s] = cskClass;
        Exit;
      end;
      s := CtSParent[s];
    end;
    Exit;
  end;
  if CxtNodeNamesClassMember(CtNA[e], sc) or CxtNodeNamesClassMember(CtNB[e], sc) or
     CxtNodeNamesClassMember(CtNC[e], sc) then begin Result := True; Exit; end;
  k := CtNKid[e];
  while k >= 0 do
  begin
    if CxtNodeNamesClassMember(k, sc) then begin Result := True; Exit; end;
    k := CtNNext[k];
  end;
end;

{ may a member template's type-parameter default t be substituted under
  the deduced arguments like a namespace-scope one's? Yes when no
  decltype in it names a member of the enclosing class: llvm ArrayRef's
  converting `template <typename C, typename = enable_if_t<...
  decltype(std::declval<const C &>().data()) ...>>` stayed deferred, never
  failed, and SmallVector<StringRef> converted to ArrayRef<const char *>
  (Program.cpp's commandLineFitsWithinSystemLimits ambiguous). Defaults
  that do name one (__is_invocable_impl's decltype(_S_conv<_Tp>(_S_get())))
  stay deferred. }
function CxtMemberDefaultIsOwn(t: Integer): Boolean; forward;

{ a value template argument's expression in such a default: its qualified
  names' template arguments checked like types (std::conjunction_v<
  std::is_convertible<decltype (...) ...>>); an unqualified name might be
  a class member, so it is not taken as own }
function CxtValueArgIsOwn(e: Integer): Boolean;
var i, a, k: Integer;
begin
  Result := True;
  if e < 0 then Exit;
  if CtNKind[e] = cnkName then
  begin
    if CtNQual[e] < 0 then begin Result := False; Exit; end;
    for i := 0 to CtListLen(CtNTArgs[e]) - 1 do
    begin
      a := CtListAt(CtNTArgs[e], i);
      if (CtAKind[a] = 1) and not CxtMemberDefaultIsOwn(CtAType[a]) then begin Result := False; Exit; end;
      if (CtAKind[a] = 2) and not CxtValueArgIsOwn(CtANode[a]) then begin Result := False; Exit; end;
    end;
    Exit;
  end;
  if not (CxtValueArgIsOwn(CtNA[e]) and CxtValueArgIsOwn(CtNB[e]) and CxtValueArgIsOwn(CtNC[e])) then
  begin Result := False; Exit; end;
  k := CtNKid[e];
  while k >= 0 do
  begin
    if not CxtValueArgIsOwn(k) then begin Result := False; Exit; end;
    k := CtNNext[k];
  end;
end;

function CxtMemberDefaultIsOwn(t: Integer): Boolean;
var i, a: Integer;
begin
  Result := True;
  if t < 0 then Exit;
  case CtTKind[t] of
    ctkDecltype:
      Result := (CpDecltypeScopeOf(CtTN[t]) >= 0) and
                not CxtNodeNamesClassMember(CtTN[t], CpDecltypeScopeOf(CtTN[t]));
    ctkPtr, ctkLRef, ctkRRef, ctkPack: Result := CxtMemberDefaultIsOwn(CtTSub[t]);
    ctkSpecial, ctkDependent:
      begin
        if CtTKind[t] = ctkDependent then
          if not CxtMemberDefaultIsOwn(CtTSub[t]) then begin Result := False; Exit; end;
        for i := 0 to CtListLen(CtTList[t]) - 1 do
        begin
          a := CtListAt(CtTList[t], i);
          if (CtAKind[a] = 1) and not CxtMemberDefaultIsOwn(CtAType[a]) then begin Result := False; Exit; end;
          if (CtAKind[a] = 2) and not CxtValueArgIsOwn(CtANode[a]) then begin Result := False; Exit; end;
        end;
      end;
  end;
end;

{ the parameters of class pattern c: its template's (a primary's
  pattern), or a partial specialization's own; -1 when c is no pattern }
var CxtPartSpec, CxtPartDecl: array of Integer; CxtPartKey: array of AnsiString; CxtPartN: Integer = 0;

function CxtPatternParams(c: Integer): Integer;
var ts: Integer;
begin
  Result := -1;
  if (c < 0) or ((CtDFlags[c] and cdfInstantiated) <> 0) then Exit;
  ts := CtDScope[c];
  if (ts < 0) or (CtSKind[ts] <> cskTemplate) then Exit;
  if (CtSOwner[ts] >= 0) and (CtDPattern[CtSOwner[ts]] = c) then Result := CxtParams(CtSOwner[ts])
  else if (CtSOwner[ts] < 0) and (CtDTParams[c] >= 0) then Result := CtDTParams[c];
end;

{ c, a class template's pattern (or a partial specialization) whose
  parameters are all bound to concrete arguments in the current context:
  c; else -1 }
function CxtPatternBoundConcrete(c: Integer): Integer;
var pl, i, a: Integer;
begin
  Result := -1;
  pl := CxtPatternParams(c);
  if CtListLen(pl) <= 0 then Exit;
  for i := 0 to CtListLen(pl) - 1 do begin
    a := CxtBoundExact(CtListAt(pl, i));
    if a < 0 then Exit;
    if (CtAKind[a] = 1) and CxtDependent(CtAType[a]) then Exit;
    if (CtAKind[a] = 4) and CxtArgsDependent(CtAType[a]) then Exit;
  end;
  Result := c;
end;

{ the bound arguments of pattern c's parameters (CxtPatternBoundConcrete) }
function CxtPatternBoundArgs(c: Integer): Integer;
var pl, i: Integer;
begin
  pl := CxtPatternParams(c);
  Result := CtList(CtListLen(pl));
  for i := 0 to CtListLen(pl) - 1 do CtListSet(Result, i, CxtBoundExact(CtListAt(pl, i)));
end;

{ the instance of c's class template for the concrete arguments its
  parameters are bound to now (CxtPatternBoundConcrete); -1 }
function CxtBoundInstance(c: Integer): Integer;
var pl, al, i: Integer; key: AnsiString;
begin
  Result := -1;
  if CxtPatternBoundConcrete(c) < 0 then Exit;
  { a partial specialization: the instance made from it with those
    arguments, if there is one yet }
  if CtSOwner[CtDScope[c]] < 0 then begin
    key := CxtArgsKeyS(CxtFoldedArgs(CxtFlatArgs(CxtPatternBoundArgs(c))));
    for i := 0 to CxtPartN - 1 do
      if (CxtPartSpec[i] = c) and (CxtPartKey[i] = key) then begin Result := CxtPartDecl[i]; Exit; end;
    Exit;
  end;
  pl := CxtParams(CtSOwner[CtDScope[c]]);
  al := CtList(CtListLen(pl));
  for i := 0 to CtListLen(pl) - 1 do CtListSet(al, i, CxtBoundExact(CtListAt(pl, i)));
  Result := CxtInstantiateClass(CtSOwner[CtDScope[c]], al);
end;

function CxtDedFinish0(tmpl, params: Integer): Integer;
var i, k, p, pl, pk, n, t, pushed, oc: Integer;
    sP, sT, sPk, sE: array of Integer; sV: array of Int64; sH: array of Boolean;
begin
  n := CxtDedN;
  SetLength(sP, n + 1); SetLength(sT, n + 1); SetLength(sPk, n + 1); SetLength(sE, n + 1);
  SetLength(sV, n + 1); SetLength(sH, n + 1);
  for i := 0 to n - 1 do begin
    sP[i] := CxtDedParam[i]; sT[i] := CxtDedType[i]; sPk[i] := CxtDedPack[i];
    sV[i] := CxtDedVal[i]; sH[i] := CxtDedHasVal[i]; sE[i] := CxtDedEnt[i];
  end;
  { the result; defaults for what was not deduced; an undeduced pack is empty }
  Result := CtList(n);
  for i := 0 to n - 1 do begin
    CxtDedPut(n, sP, sT, sPk, sE, sV, sH);
    p := CxtDedParam[i];
    if (CtDFlags[p] and cdfPack) <> 0 then begin
      pl := CxtDedPack[i];
      if pl < 0 then pl := CtList(0);
      pk := CtList(CtListLen(pl));
      for k := 0 to CtListLen(pl) - 1 do
        if CtDKind[p] = cdkTValueParm then CtListSet(pk, k, CtListAt(pl, k))   { values: args already }
        else CtListSet(pk, k, CtArg(1, CtListAt(pl, k), -1, -1, 0));
      CtListSet(Result, i, CtArg(4, pk, -1, -1, 0));
    end else if CtDKind[p] = cdkTTypeParm then begin
      if (CxtDedType[i] < 0) and (CxtTypeDefault(p) >= 0) then begin
        { a default argument may name earlier parameters }
        { a member template of a concrete class (a plain class, or an
          instance, its arguments bound around the default's): the
          default naming the class's members is substituted now, and a
          substitution failure removes the candidate. Deferred, a
          `typename = decltype (conv<T> (get ()))` never failed:
          __is_invocable_impl::_S_test took any conversion, std::function
          was constructible from a lambda of any arity, and cmake's
          cmArgumentParser::Bind (name, lambda) was ambiguous }
        pushed := 0;
        oc := -1;
        if (CtDScope[tmpl] >= 0) and (CtSKind[CtDScope[tmpl]] = cskClass) then oc := CtSOwner[CtDScope[tmpl]];
        if (oc >= 0) and not ((((CtDFlags[oc] and cdfInstantiated) <> 0) and (CtDTArgs[oc] >= 0) and
                               not CxtArgsDependent(CtDTArgs[oc])) or
                              (((CtDFlags[oc] and cdfInstantiated) = 0) and (CtDTArgs[oc] < 0) and
                               not CpNestedInPattern(oc) and
                               not ((CtDScope[oc] >= 0) and (CtSKind[CtDScope[oc]] = cskTemplate)))) then oc := -1;
        { the pattern's member, met while the pattern's own parameters
          are bound to concrete arguments (an instance's member alias,
          `using type = decltype (_S_test<_Ret, true> (1))`): those are
          the class's arguments already }
        if (oc < 0) and (CtDScope[tmpl] >= 0) and (CtSKind[CtDScope[tmpl]] = cskClass) then
          oc := CxtBoundInstance(CtSOwner[CtDScope[tmpl]])
        else if oc >= 0 then pushed := CxtPushEnclosing(CtDScope[tmpl]);
        CxtPushCtx(params, Result);
        { a namespace-scope template's only: a member template's default
          may name the enclosing class's members, looked up in the
          pattern (type_traits' __is_invocable_impl::_S_test's
          decltype(_S_conv<_Tp>(_S_get()))), and stays deferred }
        k := CxtDefaultArgs;
        if (CtDScope[tmpl] >= 0) and ((CtSKind[CtDScope[tmpl]] = cskNamespace) or (oc >= 0) or
           CxtMemberDefaultIsOwn(CxtTypeDefault(p))) then CxtDefaultArgs := Result;
        t := CxtSubstType(CxtTypeDefault(p));
        CxtDefaultArgs := k;
        CxtPopCtx;
        while pushed > 0 do begin CxtPopCtx; pushed := pushed - 1; end;
        CxtDedPut(n, sP, sT, sPk, sE, sV, sH);
        CxtDedType[i] := t; sT[i] := t;
      end;
      if CxtSubstFailed then begin CxtSubstFailed := False; CxtWhy := 'substitution failure: ' + CxtWhy; Result := -1; Exit; end;
      if CxtDedType[i] < 0 then begin CxtWhy := 'could not deduce ' + CtDName[p]; Result := -1; Exit; end;
      CtListSet(Result, i, CtArg(1, CxtDedType[i], -1, -1, 0));
    end else if CtDKind[p] = cdkTValueParm then begin
      if (not CxtDedHasVal[i]) and (CtDBody[p] >= 0) then begin
        { the default, which may name the parameters before it }
        CxtPushCtx(params, Result);
        k := CxtFoldArg(CtArg(2, CtDType[p], CtDBody[p], -1, 0));
        CxtPopCtx;
        CxtDedPut(n, sP, sT, sPk, sE, sV, sH);
        if CxtLiteralNode(CtANode[k]) then begin
          CxtDedHasVal[i] := True; CxtDedVal[i] := CtAVal[k]; CxtDedEnt[i] := -1;
          sH[i] := True; sV[i] := CtAVal[k]; sE[i] := -1;
        end;
      end;
      if not CxtDedHasVal[i] then begin CxtWhy := 'could not deduce ' + CtDName[p]; Result := -1; Exit; end;
      { its type may name the parameters before it, and fail
        (typename enable_if<cond, bool>::type = true): not viable }
      pl := CtDType[p];
      if CxtDependent(pl) then begin
        { as a type parameter's default: the enclosing bindings and the
          arguments so far in scope, so a decltype in it types under them
          (enable_if_t<... || is_convertible<decltype (declval<C> () (...)),
          void>::value> *: a call on an array reference is ill-formed) }
        pushed := 0;
        if CtDScope[tmpl] >= 0 then pushed := CxtPushEnclosing(CxtTmplEnclosing(tmpl));
        CxtPushCtx(params, Result);
        k := CxtDefaultArgs;
        if (CtDScope[tmpl] >= 0) and (CtSKind[CtDScope[tmpl]] = cskNamespace) then CxtDefaultArgs := Result;
        pl := CxtSubstType(pl);
        CxtDefaultArgs := k;
        CxtPopCtx;
        while pushed > 0 do begin CxtPopCtx; pushed := pushed - 1; end;
        CxtDedPut(n, sP, sT, sPk, sE, sV, sH);
        if CxtSubstFailed then begin CxtSubstFailed := False; CxtWhy := 'substitution failure: ' + CxtWhy; Result := -1; Exit; end;
      end;
      { a function given for a pointer-to-function parameter must have its
        type exactly ([temp.arg.nontype]): hash_map's two traverse<Arg, f>,
        f taking `const Value &` or `Value *`, keep only the one that fits }
      if (CxtDedEnt[i] >= 0) and (CtDKind[CxtDedEnt[i]] = cdkFunc) and (pl >= 0) and
         (CtTKind[CtUnqual(pl)] = ctkPtr) and (CtTKind[CtUnqual(CtTSub[CtUnqual(pl)])] = ctkFunc) and
         not CxtDependent(pl) and
         not CxtSameTypeLoose(CtUnqual(CtTSub[CtUnqual(pl)]), CtUnqual(CtDType[CxtDedEnt[i]]), 0) then begin
        CxtWhy := CtDName[CxtDedEnt[i]] + ' does not have the type of ' + CtDName[p];
        Result := -1; Exit;
      end;
      if (pl >= 0) and (CtTKind[CtUnqual(pl)] = ctkAuto) and (CxtDedType[i] >= 0) then pl := CxtDedType[i];
      CtListSet(Result, i, CtArg(2, pl, -1, CxtDedEnt[i], CxtDedVal[i]));
    end else if (CtDKind[p] = cdkTTmplParm) and CxtDedHasVal[i] and (CxtDedEnt[i] >= 0) then
      { given explicitly, or deduced from a template-id argument }
      CtListSet(Result, i, CtArg(3, -1, -1, CxtDedEnt[i], 0))
    else begin
      CxtWhy := 'template template parameters are not deduced yet'; Result := -1; Exit;
    end;
  end;
  { [temp.deduct]/8: substituting the arguments into the function type may
    fail (typename enable_if<false>::type), as may a default argument
    above; then the template is not viable }
  CxtPushCtx(params, Result);
  CxtSubstType(CxtFuncPatternType(tmpl));
  CxtPopCtx;
  CxtDedPut(n, sP, sT, sPk, sE, sV, sH);
  if CxtSubstFailed then begin
    CxtSubstFailed := False;
    CxtWhy := 'substitution failure: ' + CxtWhy;
    Result := -1;
  end;
end;

{ the deduction's result: defaults, value parameters' types and the
  function type are substituted with the enclosing instance's arguments
  bound too (template<class U = A> in a member of pr<A>, and in a friend
  template defined in pr<A>: llvm TypeSize's `template <typename U =
  ScalarTy> friend enable_if_t<is_signed_v<U>, LeafTy> operator- (const
  LeafTy &)` was taken for an unsigned quantity, and -Size had no type) }
function CxtDedFinish(tmpl, params: Integer): Integer;
var pushed: Integer;
begin
  pushed := CxtPushEnclosing(CxtTmplEnclosing(tmpl));
  Result := CxtDedFinish0(tmpl, params);
  while pushed > 0 do begin CxtPopCtx; pushed := pushed - 1; end;
end;

{ does type t mention a template parameter whose slot is at or after nFixed
  (one the explicit arguments did not give)? [temp.arg.explicit]/6: a
  parameter mentioning none takes the argument by implicit conversion,
  without deduction. Unknown shapes count as mentioning one. }
function CxtMentionsUnfixed(t, nFixed: Integer): Boolean;
var i, a, k: Integer;
begin
  Result := False;
  if (t < 0) or not CxtDependent(t) then Exit;
  Result := True;
  case CtTKind[t] of
    ctkTParam: begin
      k := CxtSlot(CtTDecl[t]);
      Result := (k < 0) or (k >= nFixed) or ((CtDFlags[CtTDecl[t]] and cdfPack) <> 0);
    end;
    ctkPtr, ctkLRef, ctkRRef: Result := CxtMentionsUnfixed(CtTSub[t], nFixed);
    { a bound not folded (`const C (&)[N]`, N a parameter) counts as
      unfixed: len<char> ("hello") deduces N from the argument. It was
      never deduced from, and fmt's compile_string_to_view<char_type> (s)
      in FMT_STRING had no viable function }
    ctkArray: Result := (CtTN[t] <= -2) or CxtMentionsUnfixed(CtTSub[t], nFixed);
    ctkMemPtr: Result := CxtMentionsUnfixed(CtTSub[t], nFixed) or CxtMentionsUnfixed(CtTSub2[t], nFixed);
    ctkFunc: begin
      if CtTN[t] <= -2 then Exit;
      if CxtMentionsUnfixed(CtTSub[t], nFixed) then Exit;
      for i := 0 to CtListLen(CtTList[t]) - 1 do
        if CxtMentionsUnfixed(CtListAt(CtTList[t], i), nFixed) then Exit;
      Result := False;
    end;
    ctkSpecial: begin
      if CtTList[t] < 0 then Exit;
      for i := 0 to CtListLen(CtTList[t]) - 1 do begin
        a := CtListAt(CtTList[t], i);
        if CtAKind[a] <> 1 then Exit;
        if CxtMentionsUnfixed(CtAType[a], nFixed) then Exit;
      end;
      Result := False;
    end;
  end;
end;

{ does dependent type t mention a template parameter in a deduced context?
  False when every one is under a dependent member type (`typename
  std::iterator_traits<It>::value_type`, [temp.deduct.type]/5.1). Such a
  parameter deduces nothing, and its argument is only converted
  ([temp.deduct.call]/1, after deduction). Unknown shapes count as
  deducible. }
{ is t an alias template-id whose target is a dependent member type, at
  the end of any chain of aliases (std::conditional_t<...>, typename
  conditional<...>::type): a non-deduced context ([temp.deduct.type]/5.1).
  fmt's `vformat_to (OutputIt, const S &, basic_format_args
  <buffered_context<Char>>)`, Char defaulted from S and buffered_context a
  conditional_t: Char was deduced from the format_arg_store argument, which
  failed, where it should have been left to its default and the store
  converted (xchar-test) }
function CxtAliasNonDeduced(t: Integer): Boolean;
var k, al, tt: Integer;
begin
  Result := False;
  for k := 1 to 8 do
  begin
    if t < 0 then Exit;
    t := CtUnqual(t);
    if CtTKind[t] = ctkDependent then begin Result := k > 1; Exit; end;
    if (CtTKind[t] <> ctkSpecial) or (CtTDecl[t] < 0) then Exit;
    al := CxtAliasOf(CtTDecl[t]);
    if al < 0 then Exit;
    tt := CtDType[al];
    if tt < 0 then Exit;
    t := tt;
  end;
end;

function CxtDeducibleIn(t: Integer): Boolean;
var i, a: Integer;
begin
  Result := False;
  if (t < 0) or not CxtDependent(t) then Exit;
  Result := True;
  if CxtAliasNonDeduced(t) then begin Result := False; Exit; end;
  case CtTKind[t] of
    ctkDependent: Result := False;
    ctkPtr, ctkLRef, ctkRRef: Result := CxtDeducibleIn(CtTSub[t]);
    ctkArray: Result := (CtTN[t] <= -2) or CxtDeducibleIn(CtTSub[t]);
    ctkMemPtr: Result := CxtDeducibleIn(CtTSub[t]) or CxtDeducibleIn(CtTSub2[t]);
    ctkFunc: begin
      if CtTN[t] <= -2 then Exit;
      if CxtDeducibleIn(CtTSub[t]) then Exit;
      for i := 0 to CtListLen(CtTList[t]) - 1 do
        if CxtDeducibleIn(CtListAt(CtTList[t], i)) then Exit;
      Result := False;
    end;
    ctkSpecial: begin
      if CtTList[t] < 0 then Exit;
      for i := 0 to CtListLen(CtTList[t]) - 1 do begin
        a := CtListAt(CtTList[t], i);
        { a value argument deduces only as a bare parameter name; a literal
          or an expression of parameters (DT::IsPostDominator) is no
          deduced context ([temp.deduct.type]/5.3). llvm's
          DomTreeBuilder::ApplyUpdates (DomTreeT &, GraphDiff<typename
          DomTreeT::NodePtr, DomTreeT::IsPostDominator> &, GraphDiff<...> *)
          given nullptr as the third argument failed deduction. A pack
          expansion (index_sequence<Ns...>) deduces }
        if (CtAKind[a] = 2) and (CtANode[a] >= 0) and (CtNKind[CtANode[a]] <> cnkPackExpand) and
           not ((CtNKind[CtANode[a]] = cnkName) and (CtNQual[CtANode[a]] = -1) and
                ((CtNDecl[CtANode[a]] < 0) or (CtDKind[CtNDecl[CtANode[a]]] = cdkTValueParm))) then Continue;
        if CtAKind[a] <> 1 then Exit;
        if CxtDeducibleIn(CtAType[a]) then Exit;
      end;
      Result := False;
    end;
  end;
end;

{ the slot of the parameter pack a function parameter pack's pattern
  expands: the pattern itself (T...), or under pointers, references and cv
  (`Tys *... elts`, llvm StructType::get (Type *, Tys *...)); -1 else. Only
  a bare T was looked at, and a pointer pack deduced nothing }
function CxtPackPatternSlot(t: Integer): Integer;
var k: Integer;
begin
  Result := -1;
  k := 0;
  while (t >= 0) and (k < 16) do
  begin
    t := CtUnqual(t);
    if CtTKind[t] = ctkTParam then begin Result := CxtSlot(CtTDecl[t]); Exit; end;
    if not (CtTKind[t] in [ctkPtr, ctkLRef, ctkRRef]) then Exit;
    t := CtTSub[t];
    Inc(k);
  end;
end;

function CxtDeduce(tmpl, explicitTArgs, args: Integer): Integer;
var params, ptypes, i, j, k, na, np, p, pt, packSlot, pl, pk, nFixed: Integer; ok: Boolean;
begin
  Result := -1;
  CxtWhy := '';
  CxtSubstFailed := False;
  params := CxtParams(tmpl);
  if not CxtDedStart(params, explicitTArgs) then Exit;
  { the slots the explicit arguments fixed: up to a pack, which takes all
    the rest of them and leaves the parameters after it to deduction
    (variant's `template <typename... _Types, typename _Tp>
    __variant_cast(_Tp&&)` called as __variant_cast<_Types...>(*this): _Tp
    counted as given and was never deduced) }
  nFixed := CtListLen(explicitTArgs);
  for i := 0 to CtListLen(params) - 1 do
    if (i < nFixed) and ((CtDFlags[CtListAt(params, i)] and cdfPack) <> 0) then nFixed := i;
  ptypes := CtTListOf(CxtFuncPatternType(tmpl));
  np := CtListLen(ptypes);
  na := CtListLen(args);
  j := 0;   { the argument }
  ok := True;
  for i := 0 to np - 1 do begin
    pt := CtListAt(ptypes, i);
    { a function parameter pack before the last parameter is a non-deduced
      context ([temp.deduct.type]/5): its pack is the elements given
      explicitly, or empty. fmt's ostream_params (T... params, int
      new_oflag) takes (int) with T = {}; the pack took the int and the
      trailing int had no argument ("no viable function", fmt's os-test) }
    if (CtTKind[pt] = ctkPack) and (i < np - 1) then begin
      packSlot := -1;
      packSlot := CxtPackPatternSlot(CtTSub[pt]);
      if packSlot < 0 then Continue;   { a pattern naming no plain parameter: none taken }
      if CxtDedPack[packSlot] < 0 then begin CxtDedPack[packSlot] := CtList(0); CxtDedType[packSlot] := -1; end;
      j := j + CtListLen(CxtDedPack[packSlot]);
      if j > na then begin ok := False; Break; end;
      Continue;
    end;
    if CtTKind[pt] = ctkPack then begin
      { a trailing function parameter pack: each remaining argument deduces one element }
      packSlot := -1;
      packSlot := CxtPackPatternSlot(CtTSub[pt]);
      pl := CtList(na - j);
      { the elements given explicitly are not deduced: their arguments
        convert ([temp.arg.explicit]/9), a braced list too. It deduced no
        element, which then replaced the explicit one:
        std::make_unique<std::set<StringRef>, std::set<StringRef>> ({...})
        had no viable function (clang UnsafeBufferUsage.cpp) }
      pk := -1;
      if (packSlot >= 0) and (CxtDedPack[packSlot] >= 0) and (CxtDedType[packSlot] < 0) then pk := CxtDedPack[packSlot];
      for k := j to na - 1 do begin
        if (pk >= 0) and (k - j < CtListLen(pk)) and (CtListAt(pk, k - j) >= 0) then begin
          CtListSet(pl, k - j, CtListAt(pk, k - j));
          Continue;
        end;
        if packSlot >= 0 then CxtDedType[packSlot] := -1;
        if not CxtDeduceArg(CtTSub[pt], CtListAt(args, k)) then begin ok := False; Break; end;
        if packSlot >= 0 then CtListSet(pl, k - j, CxtDedType[packSlot]);
      end;
      if packSlot >= 0 then begin CxtDedPack[packSlot] := pl; CxtDedType[packSlot] := -1; end;
      j := na;
      Break;
    end;
    if j >= na then Break;   { defaulted function parameters deduce nothing }
    { a parameter whose template parameters were all given explicitly is
      not deduced from: twice<short>(5) converts 5 }
    { every template parameter given explicitly (nFixed stops at a pack):
      nothing is deduced, whatever shape the parameter has. llvm
      YAMLTraits' has_MappingTraits probes `test<MappingTraits<T>>
      (nullptr)` against `test (SameType<Signature_mapping, &U::mapping> *)`,
      whose &U::mapping value argument CxtMentionsUnfixed takes for an
      unknown shape, and the deduction from nullptr failed:
      has_MappingTraits was false and AMDGPUMetadata.cpp's
      `YamlInput >> HSAMetadata` had no viable operator>> }
    if (explicitTArgs >= 0) and (((nFixed >= CtListLen(params)) and not CxtArgsDependent(explicitTArgs)) or
                                 not CxtMentionsUnfixed(pt, nFixed)) then begin
      j := j + 1; Continue;
    end;
    { only non-deduced contexts: llvm's array_pod_sort (Start, End,
      int (*)(const typename std::iterator_traits<It>::value_type *, ...))
      given a captureless lambda, which converts once It is known
      (OptimizedStructLayout.cpp:106) }
    if not CxtDeducibleIn(pt) and CxtDependent(pt) then begin
      j := j + 1; Continue;
    end;
    if not CxtDeduceArg(pt, CtListAt(args, j)) then begin ok := False; Break; end;
    j := j + 1;
  end;
  if not ok then begin CxtWhy := 'deduction failed for argument ' + CtIntS(j + 1); Exit; end;
  { f(...): the C ellipsis takes the rest, deducing nothing }
  if (j < na) and ((CtTFlagsOf(CxtFuncPatternType(tmpl)) and ctfVariadic) = 0) then begin
    CxtWhy := 'too many arguments'; Exit;
  end;
  Result := CxtDedFinish(tmpl, params);
end;

{ [temp.deduct.funcaddr]: the arguments of function template tmpl whose
  specialization has function type ftype (taking the address of an
  overloaded name, &f or f converted to a pointer or reference to
  function), -1 when there are none. The deduced type must then equal
  ftype exactly. }
function CxtDeduceFromType(tmpl, explicitTArgs, ftype: Integer): Integer;
var params, t: Integer;
begin
  Result := -1;
  CxtWhy := '';
  CxtSubstFailed := False;
  { an instance's member template has the pattern's member template for
    its pattern (CxtFuncPatternType substitutes through it): C2<int>::A<P> }
  if (ftype < 0) or (CtTKind[ftype] <> ctkFunc) or (CtDPattern[tmpl] < 0) or
     not ((CtDKind[CtDPattern[tmpl]] = cdkFunc) or
          ((CtDKind[CtDPattern[tmpl]] = cdkTemplate) and (CtDPattern[CtDPattern[tmpl]] >= 0) and
           (CtDKind[CtDPattern[CtDPattern[tmpl]]] = cdkFunc))) then begin
    CxtWhy := 'not a function type'; Exit;
  end;
  params := CxtParams(tmpl);
  if not CxtDedStart(params, explicitTArgs) then Exit;
  if not CxtDeduceType(CxtFuncPatternType(tmpl), ftype) then begin CxtWhy := 'deduction failed for the target type'; Exit; end;
  Result := CxtDedFinish(tmpl, params);
  if Result < 0 then Exit;
  CxtPushCtx(params, Result);
  t := CxtSubstType(CxtFuncPatternType(tmpl));
  CxtPopCtx;
  CxtSubstFailed := False;
  { or the same type written another way: a parameter `const Du<double> &`
    is a template-id in the pattern and the class instance in the target
    (an explicit instantiation `template int f<int> (const Du<double> &)`,
    cmake's cmDurationTo<unsigned>, which emitted nothing) }
  if (t <> ftype) and not CxtSameTypeLoose(t, ftype, 0) then begin
    CxtWhy := 'the specialization''s type differs from the target'; Result := -1;
  end;
end;

{ [temp.deduct.conv]: the arguments of conversion function template tmpl
  converting to type t (P its return type, A the type required; a
  reference on either side is looked through, and a non-reference P
  meets A without its cv), -1 when there are none. gcc hash_map's
  reference_pair::operator std::pair<K, V> () }
function CxtDeduceConv(tmpl, t: Integer): Integer;
var params, pt, a: Integer;
begin
  Result := -1;
  CxtWhy := '';
  CxtSubstFailed := False;
  if (t < 0) or (CtDPattern[tmpl] < 0) then Exit;
  params := CxtParams(tmpl);
  if not CxtDedStart(params, -1) then Exit;
  { into a local first: the call can grow the type arrays, and A[f()]
    reads the block A had before the call }
  pt := CxtFuncPatternType(tmpl);
  pt := CtTSub[pt];
  if pt < 0 then Exit;
  a := CtNonRef(t);
  if CtIsRef(pt) then pt := CtNonRef(pt)
  else a := CtUnqual(a);
  if not CxtDeduceType(CtUnqual(pt), CtUnqual(a)) then begin CxtWhy := 'deduction failed for the conversion''s type'; Exit; end;
  Result := CxtDedFinish(tmpl, params);
end;

{ ---- specialization of a declaration ---- }

function CxtArgsKey(l: Integer): AnsiString;
var i, a: Integer;
begin
  Result := '';
  for i := 0 to CtListLen(l) - 1 do begin
    a := CtListAt(l, i);
    { an argument not deduced yet (-1, as CxtArgsDependentSoFar skips):
      CtAKind[-1] read the word before the array, so the key, and with it
      which instance was reused, hung on memory layout (clang SemaDecl.cpp:
      SmallVectorBase's Size_T left a conditional_t) }
    if a < 0 then begin Result := Result + '?,'; Continue; end;
    Result := Result + CtIntS(CtAKind[a]) + ':';
    case CtAKind[a] of
      1: Result := Result + CtIntS(CtAType[a]);
      2: if CxtIsEntityArg(a) then Result := Result + 'e' + CtIntS(CtADecl[a])
         else begin
           Result := Result + CtIntS(CtAVal[a]);
           { a value of a type other than int keys with it: `template <auto
             A>` given (uint8_t) 1 and 1 are two instances (Lh1E, Li1E),
             and the second took the first }
           if (CtAType[a] >= 0) and (CtUnqual(CtAType[a]) <> CtTBuiltin[ctbInt]) and
              (CtTKind[CtUnqual(CtAType[a])] <> ctkAuto) then
             Result := Result + 't' + CtIntS(CtUnqual(CtAType[a]));
         end;
      3: Result := Result + CtIntS(CtADecl[a]);
      4: Result := Result + '(' + CxtArgsKey(CtAType[a]) + ')';
    end;
    Result := Result + ',';
  end;
end;


{ targs for tmpl as a specialization needs them: the defaults of missing
  trailing parameters filled in, value arguments folded and given their
  parameter's type (the mangling writes it: L<type><value>E) }
{ CxtArgsKey with types compared by structure where two handles can name
  one type: a specialization written twice (pair<const int, long> as
  written and as a partial specialization's substituted pattern), and the
  cv-qualified types around them }
var
  CxtKeyDepth: Integer = 0;

{ the key of class c's type: 'C' and its handle, or, for the instance of
  a specialization first named while its template was only declared, the
  key it had then. `template <typename T> class BT; using R =
  cmRange<std::vector<BT<std::string>>::const_iterator>;` (cmake's
  cmAlgorithms.h) made vector<BT<string>, allocator<BT<string>>> with the
  allocator keyed by how BT<string> was written; after BT's definition
  BT<string> is an instance, keyed 'C', and vector<BT<string>> was a
  second class: its const_iterator was not R's (no viable function) }
function CxtInstKeyS(c: Integer): AnsiString;
begin
  if (c >= 0) and (c < Length(CxtInstEarlyKey)) and (CxtInstEarlyKey[c] <> '') then
    Result := CxtInstEarlyKey[c]
  else Result := 'C' + CtIntS(c);
end;

{ specialization tmpl<targs> keyed ks while it has no instance: what its
  instance's key will be, for CxtInstantiateClass to find }
procedure CxtNoteEarly(tmpl, targs: Integer; const ks: AnsiString);
var i: Integer; ik: AnsiString; failed: Boolean;
begin
  if (CxtKeyDepth > 4) or (tmpl < 0) or (CtDKind[tmpl] <> cdkTemplate) then Exit;
  for i := 0 to CxtEarlyN - 1 do
    if CxtEarlyKey[i] = ks then Exit;
  failed := CxtSubstFailed;
  Inc(CxtKeyDepth);
  ik := CtIntS(tmpl) + '|class:' + CxtArgsKeyS(CxtFoldedArgs(CxtCompleteArgs(tmpl, targs)));
  Dec(CxtKeyDepth);
  CxtSubstFailed := failed;
  if CxtEarlyN >= Length(CxtEarlyInst) then begin
    SetLength(CxtEarlyInst, CxtEarlyN * 2 + 8); SetLength(CxtEarlyKey, CxtEarlyN * 2 + 8);
  end;
  CxtEarlyInst[CxtEarlyN] := ik; CxtEarlyKey[CxtEarlyN] := ks;
  Inc(CxtEarlyN);
end;

function CxtTypeKeyS(t: Integer): AnsiString;
var c, r, i: Integer; failed: Boolean;
begin
  if t < 0 then begin Result := '-'; Exit; end;
  if (CtTCv[t] <> 0) and (CtUnqual(t) <> t) then
  begin
    Result := 'c' + CtIntS(CtTCv[t]) + '.' + CxtTypeKeyS(CtUnqual(t));
    Exit;
  end;
  case CtTKind[t] of
    ctkSpecial:
      begin
        { the class instance it names, when it names one: the same key as
          that instance's own type (a substituted pattern resolves to it) }
        c := -1;
        if (CtTList[t] >= 0) and (CxtAliasOf(CtTDecl[t]) < 0) and not CxtDependent(t) then
        begin
          failed := CxtSubstFailed;
          if CxtFindNoInst > 0 then
          begin
            c := CxtFindInstance(CtTDecl[t], CtTList[t]);
            if (c < 0) and (CtDPattern[CtTDecl[t]] >= 0) and
               ((CtDFlags[CtDPattern[CtTDecl[t]]] and cdfDefined) <> 0) then CxtFindMiss := True;
          end
          else
            c := CxtInstantiateClass(CtTDecl[t], CtTList[t]);
          CxtSubstFailed := failed;
        end;
        { an alias template's specialization is the type it denotes: keyed
          by its handle, each copy of Json::Allocator<char> (jsoncpp's
          conditional<..., std::allocator<T>>::type) was another
          basic_string, whose members made more copies without end }
        if (c < 0) and (CtTList[t] >= 0) and (CxtAliasOf(CtTDecl[t]) >= 0) and (CxtKeyDepth < 16) and
           not CxtDependent(t) then
        begin
          failed := CxtSubstFailed;
          CxtSubstFailed := False;
          r := CxtSubstType(t);
          if CxtSubstFailed then r := -1;
          CxtSubstFailed := failed;
          if (r >= 0) and (r <> t) then begin
            Inc(CxtKeyDepth); Result := CxtTypeKeyS(r); Dec(CxtKeyDepth); Exit;
          end;
        end;
        if c >= 0 then Result := CxtInstKeyS(c)
        else if (CtTList[t] >= 0) and (CxtAliasOf(CtTDecl[t]) < 0) then
        begin
          Result := 'S' + CtIntS(CtTDecl[t]) + '<' + CxtArgsKeyS(CtTList[t]) + '>';
          if not CxtDependent(t) then CxtNoteEarly(CtTDecl[t], CtTList[t], Result);
        end
        { one it cannot resolve yet (over partial ordering's synthesized
          types: __alloc_rebind<__synth, __synth>) is keyed by what it is
          written as: by its handle, each copy was a new allocator_traits
          whose members made another, and std::sort on a
          vector<std::string> never finished }
        else if (CtTList[t] >= 0) and (CxtKeyDepth < 16) then begin
          Inc(CxtKeyDepth);
          Result := 'A' + CtIntS(CtTDecl[t]) + '<' + CxtArgsKeyS(CtTList[t]) + '>';
          Dec(CxtKeyDepth);
        end
        else Result := CtIntS(t);
      end;
    ctkClass: Result := CxtInstKeyS(CtTDecl[t]);
    ctkPtr: Result := 'p.' + CxtTypeKeyS(CtTSub[t]);
    ctkLRef: Result := 'r.' + CxtTypeKeyS(CtTSub[t]);
    ctkRRef: Result := 'rr.' + CxtTypeKeyS(CtTSub[t]);
    { a function type by its parts: a parameter written as a template-id
      (int (W<int> *)) and the same type substituted with the instance
      are two handles, and std::function<int (std::vector<int>)> was two
      instances, so pair<int, that function> two pairs: vector's back ()
      returned the other one, "no viable function for a call to pair"
      (clang Tooling Execution.cpp) }
    ctkFunc:
      if CxtKeyDepth < 16 then begin
        Inc(CxtKeyDepth);
        Result := 'f' + CtIntS(CtTFlags[t]) + '.' + CxtTypeKeyS(CtTSub[t]) + '(';
        for i := 0 to CtListLen(CtTList[t]) - 1 do
          Result := Result + CxtTypeKeyS(CtListAt(CtTList[t], i)) + ',';
        Result := Result + ')';
        Dec(CxtKeyDepth);
      end
      else Result := CtIntS(t);
    { an array of a known bound likewise (an unfolded one stays its handle) }
    ctkArray:
      if CtTN[t] >= -1 then Result := 'a' + CtIntS(CtTN[t]) + '.' + CxtTypeKeyS(CtTSub[t])
      else Result := CtIntS(t);
  else
    Result := CtIntS(t);
  end;
end;

function CxtArgsKeyS(l: Integer): AnsiString;
var i, a: Integer;
begin
  Result := '';
  for i := 0 to CtListLen(l) - 1 do begin
    a := CtListAt(l, i);
    { not deduced yet: as CxtArgsKey }
    if a < 0 then begin Result := Result + '?,'; Continue; end;
    Result := Result + CtIntS(CtAKind[a]) + ':';
    case CtAKind[a] of
      1: Result := Result + CxtTypeKeyS(CtAType[a]);
      { a value not folded (still an expression) is its own, never 0's }
      2: if CxtIsEntityArg(a) then Result := Result + 'e' + CtIntS(CtADecl[a])
         else if (CtANode[a] >= 0) and not CxtLiteralNode(CtANode[a]) then Result := Result + 'n' + CtIntS(CtANode[a])
         else Result := Result + CtIntS(CtAVal[a]);
      3: Result := Result + CtIntS(CtADecl[a]);
      4: Result := Result + '(' + CxtArgsKeyS(CtAType[a]) + ')';
    end;
    Result := Result + ',';
  end;
end;

function CxtTTmplDefault(p: Integer): Integer;
var d, n: Integer;
begin
  Result := -1;
  n := CtDBody[p];
  d := CtNDecl[n];
  if (d < 0) and (CtNKind[n] = cnkName) then
  begin
    if CtNQual[n] >= 0 then d := CtLookupHere(CtNQual[n], CtNStr[n])
    else if CtNQual[n] = -1 then d := CtLookup(CtDScope[p], CtNStr[n]);
  end;
  { the name can find an instance of the template (xcallocator<T>, which
    instantiation entered in the template's scope under the same name):
    its template. Otherwise once one existed, hash_table's
    `Allocator = xcallocator` was not completable, the instance kept its
    one written argument, and `Lazy` was undeclared in its members (gcc
    cfghooks.cc, through mem-stats.h) }
  if (d >= 0) and ((CtDKind[d] = cdkClass) or (CtDKind[d] = cdkUnion)) and (CtDPattern[d] >= 0) and
     (CtDKind[CtDPattern[d]] = cdkTemplate) then
    d := CtDPattern[d];
  while (d >= 0) and (CtDKind[d] <> cdkTemplate) and (CtDKind[d] <> cdkTTmplParm) do d := CtDShadow[d];
  if d >= 0 then
  begin
    if CtNDecl[n] < 0 then CtNDecl[n] := d;   { found once, kept }
    Result := CtArg(3, -1, -1, d, 0);
  end;
end;

function CxtIsAliasSpec(t: Integer): Boolean;
begin
  Result := (t >= 0) and (CtTKind[CtUnqual(t)] = ctkSpecial) and (CtTDecl[CtUnqual(t)] >= 0) and
            (CxtAliasOf(CtTDecl[CtUnqual(t)]) >= 0);
end;

{ does type t hold an alias template's specialization below its top
  (a parameter or return type, a pointee, an argument)? }
function CxtNestsAliasSpec(t, depth: Integer): Boolean;
var i, u: Integer;
begin
  Result := False;
  if (t < 0) or (depth > 12) then Exit;
  u := CtUnqual(t);
  case CtTKind[u] of
    ctkPtr, ctkLRef, ctkRRef, ctkArray:
      Result := CxtIsAliasSpec(CtTSub[u]) or CxtNestsAliasSpec(CtTSub[u], depth + 1);
    ctkFunc: begin
      if CxtIsAliasSpec(CtTSub[u]) or CxtNestsAliasSpec(CtTSub[u], depth + 1) then begin Result := True; Exit; end;
      for i := 0 to CtListLen(CtTList[u]) - 1 do
        if CxtIsAliasSpec(CtListAt(CtTList[u], i)) or CxtNestsAliasSpec(CtListAt(CtTList[u], i), depth + 1) then
        begin Result := True; Exit; end;
    end;
  end;
end;

{ t with the alias specializations nested in it replaced by the types
  they name (CxtNestsAliasSpec's places), so one compound type written
  through an alias and without it is one type id }
function CxtDeAlias(t, depth: Integer): Integer;
var u, s1, l, i, e, f: Integer; changed, failed: Boolean;
begin
  Result := t;
  if (t < 0) or (depth > 12) then Exit;
  u := CtUnqual(t);
  case CtTKind[u] of
    ctkSpecial:
      if CxtIsAliasSpec(u) and not CxtDependent(u) then begin
        failed := CxtSubstFailed;
        s1 := CxtSubstType(u);
        if CxtSubstFailed and not failed then s1 := u;
        CxtSubstFailed := failed;
        if s1 <> u then Result := CtTyCv(CxtDeAlias(s1, depth + 1), CtTCv[t]);
      end;
    ctkPtr, ctkLRef, ctkRRef, ctkArray: begin
      s1 := CxtDeAlias(CtTSub[u], depth + 1);
      if s1 <> CtTSub[u] then
        Result := CtTyCv(CtTIntern(CtTKind[u], CtTB[u], CtTCv[u], s1, CtTSub2[u], CtTList[u], CtTRefQ[u],
                                   CtTFlags[u], CtTDecl[u], CtTN[u], CtTName[u]), CtTCv[t]);
    end;
    ctkFunc: begin
      s1 := CxtDeAlias(CtTSub[u], depth + 1);
      changed := s1 <> CtTSub[u];
      l := CtTList[u];
      if l >= 0 then begin
        f := CtList(CtListLen(l));
        for i := 0 to CtListLen(l) - 1 do begin
          e := CxtDeAlias(CtListAt(l, i), depth + 1);
          if e <> CtListAt(l, i) then changed := True;
          CtListSet(f, i, e);
        end;
        if changed then l := f;
      end;
      if changed then
        Result := CtTyCv(CtTIntern(ctkFunc, CtTB[u], CtTCv[u], s1, CtTSub2[u], l, CtTRefQ[u],
                                   CtTFlags[u], CtTDecl[u], CtTN[u], CtTName[u]), CtTCv[t]);
    end;
  end;
end;

function CxtCompleteArgs(tmpl, targs: Integer): Integer;
var params, n, i, a, p, t, cn, f: Integer; items: array of Integer; failed0: Boolean;
begin
  Result := targs;
  if targs < 0 then Exit;
  params := CxtParams(tmpl);
  n := CtListLen(targs);
  if CtListLen(params) > n then n := CtListLen(params);
  SetLength(items, n);
  for i := 0 to n - 1 do begin
    if i < CtListLen(targs) then a := CtListAt(targs, i) else a := -1;
    if i < CtListLen(params) then p := CtListAt(params, i) else p := -1;
    if (p >= 0) and ((CtDFlags[p] and cdfPack) <> 0) then begin
      { a pack takes the rest as they are }
      if a < 0 then begin SetLength(items, i); Break; end;
      items[i] := a; Continue;
    end;
    if (a < 0) and (p >= 0) then begin
      { a default may name the parameters before it }
      CxtPushCtx(params, CtListFrom(items, i));
      failed0 := CxtSubstFailed;
      if CxtTypeDefault(p) >= 0 then begin
        a := CtArg(1, CxtSubstType(CxtTypeDefault(p)), -1, -1, 0);
        { a default that fails (_Require<...> without ::type) fails the
          whole template-id; the later defaults are not tried, CxtSubstFailed
          stays set for the deduction that substitutes this }
        if CxtSubstFailed and not failed0 then begin CxtPopCtx; Result := targs; Exit; end;
      end
      else if (CtDKind[p] = cdkTValueParm) and (CtDBody[p] >= 0) then begin
        { the value has the parameter's type as substituted: gcc's
          int_hash<unsigned, 4294967295u> completes Deleted = Empty with an
          unsigned (Lj4294967295E), not a `Type` (LT_4294967295E) }
        t := CtDType[p];
        if CtIsDependent(t) then t := CxtSubstType(t);
        { a parameter type that fails (enable_if<false-or-ill-formed,
          int>::type = 0, the usual SFINAE default) fails the template-id,
          as a failing type default does }
        if CxtSubstFailed and not failed0 then begin CxtPopCtx; Result := targs; Exit; end;
        a := CxtFoldArg(CtArg(2, t, CtDBody[p], -1, 0));
        if not CxtLiteralNode(CtANode[a]) then a := -1;
      end
      else if (CtDKind[p] = cdkTTmplParm) and (CtDBody[p] >= 0) then
        { a template template parameter's default (`class Allocator =
          xcallocator`), looked up from where the parameter is declared }
        a := CxtTTmplDefault(p);
      CxtPopCtx;
      if a < 0 then begin Result := targs; Exit; end;   { not completable: as it was }
    end;
    if (CtAKind[a] = 2) and (p >= 0) and (CtDKind[p] = cdkTValueParm) then begin
      a := CxtFoldArg(a);
      if CtAType[a] < 0 then begin
        t := CtDType[p];
        if CtIsDependent(t) then begin
          CxtPushCtx(params, CtListFrom(items, i)); t := CxtSubstType(t); CxtPopCtx;
        end;
        a := CtArg(2, t, CtANode[a], CtADecl[a], CtAVal[a]);
      end;
      { `&Module::functions`, an overloaded member, for a parameter
        `iterator_range<...> (Module::*Iterator) ()`: the overload of the
        parameter's type ([over.over]). The first one stood, the const
        overload, and `(M.*Iterator) ()` on a Module was "no conversion
        from Module" (llvm SymbolRewriter.cpp) }
      cn := CtANode[a];
      if (cn >= 0) and (CtNKind[cn] = cnkUnary) and (CtNOp[cn] = '&') and (CtNA[cn] >= 0) then cn := CtNA[cn];
      if (cn >= 0) and (CtNKind[cn] = cnkName) and (CtListLen(CtNList[cn]) > 1) and Assigned(CxtAddrOfHook) then
      begin
        t := CtDType[p];
        if CtIsDependent(t) then begin
          CxtPushCtx(params, CtListFrom(items, i)); t := CxtSubstType(t); CxtPopCtx;
        end;
        if t >= 0 then
        begin
          f := CxtAddrOfHook(CtANode[a], t);
          if (f >= 0) and (f <> CtADecl[a]) then
          begin
            CtNDecl[cn] := f;
            if CtANode[a] <> cn then CtNDecl[CtANode[a]] := f;
            a := CtArg(2, t, CtANode[a], f, CtAVal[a]);
          end;
        end;
      end;
    end;
    { an alias template's specialization is the type it names:
      S<__umap_traits<false>> is S<_Hashtable_traits<false, false, true>>.
      Inside a compound type too: googletest's signatures are spelled
      identity_t<int> () (MOCK_METHOD's GMOCK_INTERNAL_SIGNATURE), and
      MockSpec<identity_t<int> ()> written twice made two instances, the
      returned one with no constructor of the other's: "no viable function
      for a call to MockSpec" at every MOCK_METHOD (fmt's core-test) }
    if (a >= 0) and (CtAKind[a] = 1) and (CtAType[a] >= 0) and CxtNestsAliasSpec(CtAType[a], 0) and
       not CxtDependent(CtAType[a]) then
      a := CtArg(1, CxtDeAlias(CtAType[a], 0), CtANode[a], CtADecl[a], CtAVal[a]);
    if (a >= 0) and (CtAKind[a] = 1) and (CtAType[a] >= 0) and
       (CtTKind[CtUnqual(CtAType[a])] = ctkSpecial) and
       (CxtAliasOf(CtTDecl[CtUnqual(CtAType[a])]) >= 0) and not CxtDependent(CtAType[a]) then
    begin
      failed0 := CxtSubstFailed;
      t := CxtSubstType(CtAType[a]);
      if not CxtSubstFailed or failed0 then a := CtArg(1, t, CtANode[a], CtADecl[a], CtAVal[a]);
      CxtSubstFailed := failed0;
    end;
    items[i] := a;
  end;
  Result := CtListFrom(items, Length(items));
end;

{ the explicit specialization chained on tmpl (or, for a member template
  of a class instance, on the template it was cloned from) whose function
  type is t and, when it names its arguments, whose arguments are targs;
  -1 if none. The type alone cannot tell gcc value-range.h's
  `template <> bool is_a <irange> (vrange &)` from is_a <frange>: both are
  bool (vrange &), and is_a <irange> ran is_a <frange>'s body (cc1 on
  hello.c: an ICE in get_legacy_range) }
function CxtExplicitSpecOfType(tmpl, t, targs: Integer): Integer;
var sp, k, tm: Integer; key, keyS: AnsiString;
begin
  Result := -1;
  keyS := '';
  tm := tmpl;
  k := 0;
  key := '';
  if targs >= 0 then key := CxtArgsKey(targs);
  while (tm >= 0) and (k < 4) do begin
    sp := CtDSpecFirst[tm];
    while sp >= 0 do begin
      if (CtDKind[sp] = cdkFunc) and (CtDType[sp] = t) and
         ((targs < 0) or (CtDTArgs[sp] < 0) or (CxtArgsKey(CxtCompleteArgs(tm, CtDTArgs[sp])) = key)) then
      begin Result := sp; Exit; end;
      { the arguments written by structure: `template <> inline String
        V::as<String> () const` against `r.as<String> ()`, two handles for
        one basic_string. Taken for the implicit instance, the inline
        definition was never emitted (jsoncpp's Value::as<String>) }
      if (CtDKind[sp] = cdkFunc) and (targs >= 0) and (CtDTArgs[sp] >= 0) and (tm = tmpl) then
      begin
        if keyS = '' then keyS := 'S' + CxtArgsKeyS(targs);
        if 'S' + CxtArgsKeyS(CxtCompleteArgs(tm, CtDTArgs[sp])) = keyS then begin Result := sp; Exit; end;
      end;
      sp := CtDSpecNext[sp];
    end;
    if (CtDPattern[tm] >= 0) and (CtDKind[CtDPattern[tm]] = cdkTemplate) then tm := CtDPattern[tm] else tm := -1;
    Inc(k);
  end;
end;

{ does explicit function specialization d fit template t: t's function
  type under d's written arguments is d's type }
function CxtSpecFitsTemplate(t, d: Integer): Boolean;
var pat, args, st: Integer; sf: Boolean;
begin
  Result := False;
  if (t < 0) or (CtDKind[t] <> cdkTemplate) then Exit;
  pat := CtDPattern[t];
  if (pat < 0) or (CtDKind[pat] <> cdkFunc) or (CtDType[pat] < 0) then Exit;
  sf := CxtSubstFailed;
  args := CxtCompleteArgs(t, CtDTArgs[d]);
  CxtPushCtx(CxtParams(t), args);
  st := CxtSubstType(CtDType[pat]);
  CxtPopCtx;
  { or the same type written another way: cmake's out-of-class
    `template <> std::unique_ptr<cmList::TransformSelector>
    cmList::TransformSelector::New<AT> (...)` against the member template's
    `std::unique_ptr<TransformSelector>`, two template-ids of one class.
    Every specialization stayed on the last New declared, was defined
    under that one's name, and the calls found no definition }
  Result := not CxtSubstFailed and ((st = CtDType[d]) or CxtSameTypeLoose(st, CtDType[d], 0));
  CxtSubstFailed := sf;
end;

{ explicit function specializations (template<> R f<A> (P)) moved to the
  template of their name whose type they have. The parser chains one to
  the first template lookup finds, before the declarator's type is known:
  gcc value-range.h's `template <> bool is_a <irange> (vrange &)` went to
  is_a (const vrange &), was mangled as that one's instance
  _Z4is_aI6irangeEbRK6vrange, and the instance, defined under the same
  name, called itself (cc1 on hello.c). Run once, before sema }
procedure CxtRechainFuncSpecs;
var d, tm, t2, c, prev, k, a: Integer; sf: Boolean; why: AnsiString;
begin
  { an explicit specialization that names no arguments (`template <> bool
    get (int, bool *)` of `template <class T> T get (int, T *)`): its
    arguments deduced from its type ([temp.expl.spec]/11), from the
    template it was chained to or another of its name. Left without, both
    specializations of cmake's cmGeneratorTarget_CompatibleInterface.cxx
    were mangled as the primary, _Z3getiPT_, and the program crashed.
    An empty list (`template <> raw_ostream &WriteGraph<> (raw_ostream &,
    const EdgeBundles &, ...)`) names none either: kept empty, it stayed on
    the other WriteGraph lookup found first, and the call instantiated the
    primary's body, which needed GraphTraits<EdgeBundles> (llvm
    EdgeBundles.cpp) }
  for d := 0 to CtDN - 1 do
  begin
    if (CtDKind[d] <> cdkFunc) or ((CtDTArgs[d] >= 0) and (CtListLen(CtDTArgs[d]) > 0)) or (CtDType[d] < 0) or
       ((CtDFlags[d] and (cdfInstantiated or cdfGuide)) <> 0) then Continue;
    tm := CtDPattern[d];
    if (tm < 0) or (CtDKind[tm] <> cdkTemplate) or (CtDScope[tm] < 0) or (CtDName[tm] = '') then Continue;
    sf := CxtSubstFailed; why := CxtWhy;
    t2 := tm;
    k := 0;
    a := -1;
    while (t2 >= 0) and (k < 64) do
    begin
      if (CtDKind[t2] = cdkTemplate) and (CtDPattern[t2] >= 0) and (CtDKind[CtDPattern[t2]] = cdkFunc) then
      begin
        a := CxtDeduceFromType(t2, -1, CtDType[d]);
        if a >= 0 then Break;
      end;
      if t2 = tm then t2 := CtLookupHere(CtDScope[tm], CtDName[tm]) else t2 := CtDShadow[t2];
      if t2 = tm then t2 := CtDShadow[t2];
      Inc(k);
    end;
    CxtSubstFailed := sf; CxtWhy := why;
    if a >= 0 then CtDTArgs[d] := a;
  end;
  for d := 0 to CtDN - 1 do
  begin
    if (CtDKind[d] <> cdkFunc) or (CtDTArgs[d] < 0) or (CtDType[d] < 0) or
       ((CtDFlags[d] and cdfInstantiated) <> 0) then Continue;
    tm := CtDPattern[d];
    if (tm < 0) or (CtDKind[tm] <> cdkTemplate) or (CtDScope[tm] < 0) or (CtDName[tm] = '') then Continue;
    { `static` is written on the member template only: its explicit
      specializations, defined out of the class, are static too (cmake's
      TransformSelector::New<AT>, a member function without it, took the
      call's first argument as its object: no viable function) }
    if (CtDPattern[tm] >= 0) and ((CtDFlags[CtDPattern[tm]] and cdfStatic) <> 0) then
      CtDFlags[d] := CtDFlags[d] or cdfStatic;
    if CxtSpecFitsTemplate(tm, d) then Continue;
    t2 := CtLookupHere(CtDScope[tm], CtDName[tm]);
    k := 0;
    while (t2 >= 0) and (k < 64) do
    begin
      if (t2 <> tm) and CxtSpecFitsTemplate(t2, d) then Break;
      t2 := CtDShadow[t2];
      Inc(k);
    end;
    if (t2 < 0) or (k >= 64) then Continue;
    { out of tm's chain, into t2's }
    prev := -1; c := CtDSpecFirst[tm];
    while (c >= 0) and (c <> d) do begin prev := c; c := CtDSpecNext[c]; end;
    if c <> d then Continue;
    if prev < 0 then CtDSpecFirst[tm] := CtDSpecNext[d] else CtDSpecNext[prev] := CtDSpecNext[d];
    CtDSpecNext[d] := CtDSpecFirst[t2];
    CtDSpecFirst[t2] := d;
    CtDPattern[d] := t2;
    if (CtDPattern[t2] >= 0) and ((CtDFlags[CtDPattern[t2]] and cdfStatic) <> 0) then
      CtDFlags[d] := CtDFlags[d] or cdfStatic;
  end;
end;

{ is template t a variable template: its pattern a variable, through the
  class template's own member template when t was cloned into an instance
  (std::variant<int, double>'s __accepted_index<_Tp>) }
function CxtIsVarTemplate(t: Integer): Boolean;
var p, guard: Integer;
begin
  Result := False;
  if (t < 0) or (CtDKind[t] <> cdkTemplate) then Exit;
  p := CtDPattern[t]; guard := 0;
  while (p >= 0) and (CtDKind[p] = cdkTemplate) and (guard < 8) do begin p := CtDPattern[p]; guard := guard + 1; end;
  Result := (p >= 0) and (CtDKind[p] = cdkVar);
end;

function CxtSpecialize(tmpl, targs: Integer): Integer;
var key: AnsiString; i, pat, d, pushed, own: Integer;
begin
  targs := CxtCompleteArgs(tmpl, targs);
  key := CxtArgsKey(targs);
  { a member template of a class template's pattern is one template for
    every instance: the instance it is specialized under is part of the
    key (variant<int, double>'s __accepted_index<double &&> is 1,
    variant<double>'s 0; the first was taken for both) }
  if (CtDScope[tmpl] >= 0) and (CtSKind[CtDScope[tmpl]] = cskClass) then begin
    own := CtSOwner[CtDScope[tmpl]];
    if own >= 0 then begin
      d := CtDScope[own];
      if (d >= 0) and (CtSKind[d] = cskTemplate) and (CtSOwner[d] >= 0) and (CtDPattern[CtSOwner[d]] = own) then begin
        pat := CxtParams(CtSOwner[d]);
        key := key + '@';
        for i := 0 to CtListLen(pat) - 1 do begin
          pushed := CxtBound(CtListAt(pat, i));
          if pushed < 0 then begin key := key + '?'; Break; end;
          key := key + CxtArgsKey(CtListFrom([pushed], 1)) + ';';
        end;
      end else begin
        i := CxtNestedInstance(own);
        if (i >= 0) and (i <> own) then key := key + '@' + CtIntS(i);
      end;
    end;
  end;
  i := CxtSpecLookup(tmpl, key);
  if i >= 0 then begin Result := CxtSpecDecl[i]; Exit; end;
  pat := CtDPattern[tmpl];
  { a member template of a class template instance: the pattern's own,
    under the instance's arguments too }
  if (pat >= 0) and (CtDKind[pat] = cdkTemplate) then pat := CtDPattern[pat];
  pushed := CxtPushEnclosing(CtDScope[tmpl]);
  d := CtDecl(CtDKind[pat], -1, CtDName[pat], CtDTok[pat]);
  CtDScope[d] := CtDScope[tmpl];      { not entered into the scope: lookup finds the template }
  { cdfNoLookup: the name index's rehash files every decl with a scope,
    and would let this one hide its template (declval<_Args>() parsed as
    a comparison afterwards) }
  CtDFlags[d] := CtDFlags[pat] or cdfInstantiated or cdfNoLookup;
  CtDPattern[d] := tmpl; CtDTArgs[d] := targs;
  CtDAbiTags[d] := CtDAbiTags[pat];
  CtDInner[d] := CtDInner[pat];        { the pattern's parameters (defaults); CxtInstantiate clones }
  CxtPushCtx(CxtParams(tmpl), targs);
  CtDType[d] := CxtSubstType(CtDType[pat]);
  CxtPopCtx;
  while pushed > 0 do begin CxtPopCtx; pushed := pushed - 1; end;
  { an explicit specialization whose arguments are deduced from its
    signature (`template<> int f(char)`, gcc's `template<> template<> bool
    is_a_helper<cgraph_node *>::test (symtab_node *)`) is this specialization }
  if CtDKind[d] = cdkFunc then begin
    i := CxtExplicitSpecOfType(tmpl, CtDType[d], targs);
    if i >= 0 then begin
      d := i;
      { its written arguments carry no type for a value (`template <>
        constexpr size_t CTLog2<1> ()`, llvm MathExtras.h): the symbol was
        _ZN4llvm6CTLog2IL?1EEEmv. The completed arguments it matched
        under are the same values, typed by their parameters }
      if (CtDTArgs[d] >= 0) and (CtListLen(CtDTArgs[d]) = CtListLen(targs)) then begin
        own := 0;
        for pushed := 0 to CtListLen(targs) - 1 do
          if (CtAKind[CtListAt(CtDTArgs[d], pushed)] = 2) and (CtAType[CtListAt(CtDTArgs[d], pushed)] < 0) then own := 1;
        if own = 1 then CtDTArgs[d] := targs;
      end;
    end;
  end;
  CxtSpecAdd(tmpl, d, key);
  Result := d;
end;

{ ---- class templates ---- }

{ fresh deduction slots for the parameters in list params }
procedure CxtDedInit(params: Integer);
var i: Integer;
begin
  CxtDedN := CtListLen(params);
  SetLength(CxtDedParam, CxtDedN + 1); SetLength(CxtDedType, CxtDedN + 1);
  SetLength(CxtDedVal, CxtDedN + 1); SetLength(CxtDedHasVal, CxtDedN + 1); SetLength(CxtDedPack, CxtDedN + 1); SetLength(CxtDedEnt, CxtDedN + 1);
  for i := 0 to CxtDedN - 1 do begin
    CxtDedParam[i] := CtListAt(params, i); CxtDedType[i] := -1;
    CxtDedHasVal[i] := False; CxtDedVal[i] := 0; CxtDedPack[i] := -1; CxtDedEnt[i] := -1;
  end;
end;

{ the deduced arguments of the slots, or -1 when one was not deduced }
function CxtDedResult: Integer;
var i, k, p, pk: Integer;
begin
  Result := CtList(CxtDedN);
  for i := 0 to CxtDedN - 1 do begin
    p := CxtDedParam[i];
    if (CtDFlags[p] and cdfPack) <> 0 then begin
      if CxtDedPack[i] < 0 then CxtDedPack[i] := CtList(0);
      pk := CtList(CtListLen(CxtDedPack[i]));
      for k := 0 to CtListLen(CxtDedPack[i]) - 1 do
        if (CtDKind[p] = cdkTValueParm) or (CtDKind[p] = cdkTTmplParm) then CtListSet(pk, k, CtListAt(CxtDedPack[i], k))
        else CtListSet(pk, k, CtArg(1, CtListAt(CxtDedPack[i], k), -1, -1, 0));
      CtListSet(Result, i, CtArg(4, pk, -1, -1, 0));
    end else if CtDKind[p] = cdkTTypeParm then begin
      if CxtDedType[i] < 0 then begin Result := -1; Exit; end;
      CtListSet(Result, i, CtArg(1, CxtDedType[i], -1, -1, 0));
    end else if CtDKind[p] = cdkTValueParm then begin
      if not CxtDedHasVal[i] then begin Result := -1; Exit; end;
      CtListSet(Result, i, CtArg(2, CtDType[p], -1, CxtDedEnt[i], CxtDedVal[i]));
    end else if (CtDKind[p] = cdkTTmplParm) and CxtDedHasVal[i] and (CxtDedEnt[i] >= 0) then begin
      CtListSet(Result, i, CtArg(3, -1, -1, CxtDedEnt[i], 0));
    end else begin
      Result := -1; Exit;
    end;
  end;
end;

{ does partial specialization spec match the arguments al? Its deduced
  arguments ([temp.class.spec.match]: deduction, then the specialization's
  arguments with those substituted must be al), or -1 }
function CxtMatchSpec0(spec, al: Integer): Integer;
var params, back, sInBody, sBase, sCtxBase: Integer; failed, ok: Boolean;
begin
  Result := -1;
  { matched with a clean failure flag: one left set by an earlier,
    unrelated substitution (`int is not a class`) made an alias in the
    spec's arguments give up (void_t<typename Y::tag> stayed void_t<int>),
    and the spec did not match (__shared_ptr's __has_esft_base<_Yp2>
    took the primary inside _M_enable_shared_from_this_with) }
  failed := CxtSubstFailed;
  CxtSubstFailed := False;
  params := CtDTParams[spec];
  CxtDedInit(params);
  { deduced apart from any body being instantiated, as the arguments are
    checked below: an enclosing context's parameter at the same depth and
    index is not the spec's. In `template <typename T> int f () { return
    A<bi<T>>::value; }`, A's `A<It, integral_constant<bool,
    is_bii<It>::value>>` folded is_bii<It> with It bound to f's T (float,
    not bi<float>), and the spec never matched (fmt's is_buffer_appender
    inside get_buffer's SFINAE, base_test.get_buffer) }
  sInBody := CxiInBody; sBase := CxiBaseScope; sCtxBase := CxtCtxBase;
  if sInBody > 0 then Inc(CxiInBodyHeld);
  CxiInBody := 0; CxiBaseScope := -1; CxtCtxBase := CxtCtxN;
  ok := CxtDeduceArgs(CtDTArgs[spec], al);
  CxiInBody := sInBody; CxiBaseScope := sBase; CxtCtxBase := sCtxBase;
  if sInBody > 0 then Dec(CxiInBodyHeld);
  if ok then begin
    Result := CxtDedResult;
    if Result >= 0 then begin
      CxtPushCtx(params, Result);
      { the spec's arguments are the class template's, not part of a body
        being instantiated: `sizeof (E::LLVM_BITMASK_LARGEST_ENUMERATOR)`
        in llvm's is_bitmask_enum<E> partial specialization, reached from
        a decltype (&P::Get (m)) in googletest's MatcherBase instance
        through llvm's operator& template, was typed by the body's maps
        and failed hard instead of failing the match (as CxeName's
        initializer of a class template's member holds them) }
      sInBody := CxiInBody; sBase := CxiBaseScope;
      if sInBody > 0 then Inc(CxiInBodyHeld);
      CxiInBody := 0; CxiBaseScope := -1;
      back := CxtSubstArgs(CtDTArgs[spec]);
      CxiInBody := sInBody; CxiBaseScope := sBase;
      if sInBody > 0 then Dec(CxiInBodyHeld);
      CxtPopCtx;
      if CxtSubstFailed or (CxtArgsKeyS(CxtFlatArgs(back)) <> CxtArgsKeyS(CxtFlatArgs(al))) then Result := -1;
    end;
  end else Result := -1;
  CxtSubstFailed := failed;
end;

{ CxtMatchSpec0 with the deduction in progress kept: choosing an enclosing
  instance's partial specialization (CxtPushEnclosing, from CxtDedFinish
  of a member template of A<long>) must not wipe the member template's
  deduced slots, nor leave its CxtWhy behind }
function CxtMatchSpec(spec, al: Integer): Integer;
var n, i: Integer; why: AnsiString;
    sParam, sType, sPack, sEnt: array of Integer; sVal: array of Int64; sHas: array of Boolean;
begin
  n := CxtDedN;
  why := CxtWhy;
  SetLength(sParam, n); SetLength(sType, n); SetLength(sPack, n); SetLength(sVal, n); SetLength(sHas, n);
  SetLength(sEnt, n);
  for i := 0 to n - 1 do begin
    sParam[i] := CxtDedParam[i]; sType[i] := CxtDedType[i]; sPack[i] := CxtDedPack[i];
    sVal[i] := CxtDedVal[i]; sHas[i] := CxtDedHasVal[i]; sEnt[i] := CxtDedEnt[i];
  end;
  Result := CxtMatchSpec0(spec, al);
  CxtDedN := n;
  SetLength(CxtDedParam, n + 1); SetLength(CxtDedType, n + 1);
  SetLength(CxtDedVal, n + 1); SetLength(CxtDedHasVal, n + 1); SetLength(CxtDedPack, n + 1); SetLength(CxtDedEnt, n + 1);
  for i := 0 to n - 1 do begin
    CxtDedParam[i] := sParam[i]; CxtDedType[i] := sType[i]; CxtDedPack[i] := sPack[i];
    CxtDedVal[i] := sVal[i]; CxtDedHasVal[i] := sHas[i]; CxtDedEnt[i] := sEnt[i];
  end;
  CxtWhy := why;
end;

{ the unique value a synthesized value parameter takes in partial
  ordering: large and positive, so as an array bound (`T[N]` of
  extent<_Tp[_Size], 0>) it is a size. Negative, it read as the bound's
  expression node, int[N] matched no `T[N]`, neither of extent's
  <_Tp[_Size], _Uint> and <_Tp[_Size], 0> came out more specialized and
  std::extent<int[4][5], 1> had no value (reported by frank) }
function CxtSynthVal: Int64;
begin
  Result := 1000000000 + CxtSynthN;
end;

{ [temp.class.order]: is partial specialization s1 at least as
  specialized as s2? s2 must match s1's arguments with s1's parameters
  replaced by unique synthesized values }
{ the primary template whose partial specializations CxtChooseSpec0 is
  ordering (-1 outside it): their written arguments may leave the
  primary's defaults out }
var CxtOrderTmpl: Integer = -1;
function CxtHasPackParam(l: Integer): Boolean; forward;

{ arguments l (concrete) completed with tmpl's defaults, l itself when
  that fails or nothing is missing }
function CxtOrderComplete(tmpl, l: Integer): Integer;
var k: Integer;
begin
  Result := l;
  if (tmpl < 0) or (CtListLen(l) >= CtListLen(CxtParams(tmpl))) then Exit;
  CxtSubstFailed := False;
  k := CxtCompleteArgs(tmpl, l);
  if not CxtSubstFailed then Result := k;
  CxtSubstFailed := False;
end;

function CxtSpecAtLeast0(s1, s2: Integer; packLen: Integer): Boolean;
var params1, synth, i, p, d, k, short, full: Integer;
begin
  params1 := CtDTParams[s1];
  synth := CtList(CtListLen(params1));
  for i := 0 to CtListLen(params1) - 1 do begin
    p := CtListAt(params1, i);
    d := CtDecl(cdkClass, -1, '__synth' + CtIntS(CxtSynthN), 0);
    CxtSynthN := CxtSynthN + 1;
    if (CtDFlags[p] and cdfPack) <> 0 then begin
      if packLen = 0 then CtListSet(synth, i, CtArg(4, CtList(0), -1, -1, 0))
      { a value pack's element is a value: a type there matched no
        `seq<I...>`, so neither of variant's two __gen_vtable_impl
        <_Multi_array<R (*)(V, Vs...), D...>, index_sequence<I...>>
        specializations came out more specialized (ambiguous, and
        std::visit found no __visit_invoke) }
      else if CtDKind[p] = cdkTValueParm then
        CtListSet(synth, i, CtArg(4, CtListFrom([CtArg(2, CtDType[p], -1, -1, CxtSynthVal)], 1), -1, -1, 0))
      else CtListSet(synth, i, CtArg(4, CtListFrom([CtArg(1, CtTyClass(d), -1, -1, 0)], 1), -1, -1, 0));
    end
    else if CtDKind[p] = cdkTValueParm then
      CtListSet(synth, i, CtArg(2, CtDType[p], -1, -1, CxtSynthVal))
    else
      CtListSet(synth, i, CtArg(1, CtTyClass(d), -1, -1, 0));
  end;
  CxtPushCtx(params1, synth);
  Inc(CxtOrdering);
  i := CxtSubstArgs(CtDTArgs[s1]);
  Dec(CxtOrdering);
  CxtPopCtx;
  { written without the primary's defaulted arguments (Ty<T0> and
    Ty<T0, T1> of `template <class T0 = void, class T1 = void, class T2 =
    void> struct Ty`, llvm PatternMatch's m_Intrinsic_Ty): both sides
    completed, as CxtChooseSpec0 matches them. Compared as written, one
    argument against two, neither was more specialized, and a return type
    `typename Ty<T0>::T` failed deduction (m_Intrinsic<ID> (a, b)) }
  if (CxtOrderTmpl >= 0) and not CxtHasPackParam(params1) and
     not CxtHasPackParam(CtDTParams[s2]) and
     (CtListLen(i) < CtListLen(CxtParams(CxtOrderTmpl))) then
  begin
    i := CxtOrderComplete(CxtOrderTmpl, i);
    if CtListLen(CtDTArgs[s2]) < CtListLen(i) then
    begin
      short := CtList(CtListLen(CtDTArgs[s2]));
      for k := 0 to CtListLen(CtDTArgs[s2]) - 1 do CtListSet(short, k, CtListAt(i, k));
      k := CxtMatchSpec(s2, short);
      Result := False;
      if k >= 0 then begin
        CxtPushCtx(CtDTParams[s2], k);
        CxtSubstFailed := False;
        full := CxtCompleteArgs(CxtOrderTmpl, CxtSubstArgs(CtDTArgs[s2]));
        CxtPopCtx;
        Result := not CxtSubstFailed and (CxtArgsKeyS(CxtFoldedArgs(full)) = CxtArgsKeyS(CxtFoldedArgs(i)));
        CxtSubstFailed := False;
      end;
      Exit;
    end;
  end;
  Result := CxtMatchSpec(s2, i) >= 0;
end;

{ [temp.class.order]: is partial specialization s1 at least as
  specialized as s2? s2 must match s1's arguments with s1's parameters
  replaced by unique synthesized values. A synthesized pack is matched
  only by a pack ([temp.deduct.type]/9): s2 must match it both empty and
  with one element. One element alone let <1, T0, T1, R...> pass for
  <1, T0, T1, T2, R...> (libstdc++'s _Nth_type<1, int, double, char> was
  ambiguous); empty alone let <I, H, T...> pass for <I, H> (_Tuple_impl) }
function CxtSpecAtLeast(s1, s2: Integer): Boolean;
var params1, i: Integer; hasPack: Boolean;
begin
  params1 := CtDTParams[s1];
  hasPack := False;
  for i := 0 to CtListLen(params1) - 1 do
    if (CtDFlags[CtListAt(params1, i)] and cdfPack) <> 0 then hasPack := True;
  Result := CxtSpecAtLeast0(s1, s2, 1);
  if Result and hasPack then Result := CxtSpecAtLeast0(s1, s2, 0);
end;

{ the specialization of class template tmpl that the arguments targs
  select: an explicit specialization, the most specialized matching
  partial specialization (its deduced arguments in sargs), or the primary
  (-1). -2 when the choice is ambiguous (CxtWhy). }
{ l flattened, its value arguments folded: template<> struct cond<true>'s
  `true` is a literal node until folded (CtAVal 0), and must not match
  cond<false> }
function CxtFoldedArgs(l: Integer): Integer;
var i, a: Integer;
begin
  l := CxtFlatArgs(l);
  Result := CtList(CtListLen(l));
  for i := 0 to CtListLen(l) - 1 do begin
    a := CtListAt(l, i);
    if CtAKind[a] = 2 then a := CxtFoldArg(a);
    CtListSet(Result, i, a);
  end;
end;

{ the template whose specializations a member template of a class
  instance takes: its own chain, else the same-named member template of
  the pattern class it was cloned from (a partial specialization declared
  in a class template, __shared_count<_Lp>'s __not_alloc_shared_tag
  <_Sp_alloc_shared_tag<_Tp>>, is chained on the pattern's only). Not yet:
  a specialization naming the enclosing class's parameters (in<T *, L> of
  O<L>) never matches; it is not taken wrongly either }
{ list l with its value arguments folded where they fold, packs kept as
  packs: a copy if anything changed. An instance made from a variable
  template's value (M<sz_v<short>>, variant's _Multi_array<...,
  variant_size_v<remove_reference_t<_Variants>>...>) kept the expression,
  so its partial specialization was not chosen and the arguments were
  reported "not known where needed" }
function CxtUnfoldedArg(a: Integer): Integer; forward;
function CxtFoldValueArgs(l: Integer): Integer;
var i, a, f, sub: Integer;
begin
  Result := l;
  if l < 0 then Exit;
  for i := 0 to CtListLen(l) - 1 do begin
    a := CtListAt(l, i);
    f := a;
    if a < 0 then Continue;
    if CtAKind[a] = 2 then begin
      if CxtUnfoldedArg(a) >= 0 then f := CxtFoldArg(a);
    end
    else if (CtAKind[a] = 4) and (CtAType[a] >= 0) then begin
      sub := CxtFoldValueArgs(CtAType[a]);
      if sub <> CtAType[a] then f := CtArg(4, sub, CtANode[a], CtADecl[a], CtAVal[a]);
    end;
    if f <> a then begin
      if Result = l then begin
        Result := CtList(CtListLen(l));
        for sub := 0 to CtListLen(l) - 1 do CtListSet(Result, sub, CtListAt(l, sub));
      end;
      CtListSet(Result, i, f);
    end;
  end;
end;

function CxtChooseSpec(tmpl, targs: Integer; var sargs: Integer): Integer; forward;
function CxtSpecSource(tmpl: Integer): Integer;
var s, o, t, pc, m: Integer;
begin
  Result := tmpl;
  if CtDSpecFirst[tmpl] >= 0 then Exit;
  s := CtDScope[tmpl];
  if (s < 0) or (CtSKind[s] <> cskClass) then Exit;
  o := CtSOwner[s];
  if (o < 0) or ((CtDFlags[o] and cdfInstantiated) = 0) or (CtDPattern[o] < 0) then Exit;
  t := CtDPattern[o];
  if (CtDKind[t] = cdkTemplate) and (CtDPattern[t] >= 0) then pc := CtDPattern[t] else pc := t;
  if (pc = o) or (CtDInner[pc] < 0) then Exit;
  m := CtLookupHere(CtDInner[pc], CtDName[tmpl]);
  if (m >= 0) and (m <> tmpl) and (CtDKind[m] = cdkTemplate) and (CtDSpecFirst[m] >= 0) then begin Result := m; Exit; end;
  { an instance made from a partial specialization: the member template
    is that specialization's (variant's _Multi_array<_Ret (*) (...), ...>
    ::__untag_result, whose own partial specializations make
    __result_is_deduced) }
  if (CtDKind[t] = cdkTemplate) and (CtDTArgs[o] >= 0) then begin
    pc := CxtChooseSpec(t, CtDTArgs[o], m);
    if (pc >= 0) and (CtDInner[pc] >= 0) then begin
      m := CtLookupHere(CtDInner[pc], CtDName[tmpl]);
      if (m >= 0) and (m <> tmpl) and (CtDKind[m] = cdkTemplate) and (CtDSpecFirst[m] >= 0) then Result := m;
    end;
  end;
end;

{ does template parameter list l have a pack: a specialization's
  arguments then end in its expansion (St<true, Ts...>), which takes the
  rest of the arguments, not the defaults }
function CxtHasPackParam(l: Integer): Boolean;
var i: Integer;
begin
  Result := False;
  for i := 0 to CtListLen(l) - 1 do
    if (CtDFlags[CtListAt(l, i)] and cdfPack) <> 0 then begin Result := True; Exit; end;
end;

{ does argument list l, as written, hold a pack expansion at its top
  level (`C<T, Ts...>`), which may stand for the trailing arguments? One
  inside an argument (`C<std::variant<Ts...>>`) is one argument }
function CxtTopLevelExpansion(l: Integer): Boolean;
var i, a: Integer;
begin
  Result := False;
  for i := 0 to CtListLen(l) - 1 do begin
    a := CtListAt(l, i);
    if (CtAKind[a] = 4) or
       ((CtAKind[a] = 1) and (CtAType[a] >= 0) and (CtTKind[CtAType[a]] = ctkPack)) or
       ((CtAKind[a] = 2) and (CtANode[a] >= 0) and (CtNKind[CtANode[a]] = cnkPackExpand)) or
       ((CtAKind[a] = 3) and (CtADecl[a] >= 0) and ((CtDFlags[CtADecl[a]] and cdfPack) <> 0)) then begin
      Result := True; Exit;
    end;
  end;
end;

function CxtChooseSpec0(tmpl, targs: Integer; var sargs: Integer): Integer;
var sp, k, best, bestArgs, nBest, i, short, full, a, r, saveOrder: Integer; key: AnsiString; cand, candArgs: array of Integer;
begin
  Result := -1; sargs := -1;
  { by structure: `template <> struct int_traits <rtx_mode_t>` names
    std::pair<rtx, machine_mode> through a written template-id, a handle
    of its own; the instance it selects for is another (gcc rtl.h, the
    wide_int_ref_storage<..>(const rtx_mode_t &) in loop-doloop.cc) }
  { both sides with their defaults ([temp.expl.spec]: `template <>
    struct __promote<double>` is __promote<double, false>; a lookup under
    deduction (std::pow's __promote_2<int, long>::__type) arrives
    completed) }
  if (CtListLen(targs) < CtListLen(CxtParams(tmpl))) and not CxtArgsDependent(targs) then begin
    CxtSubstFailed := False;
    k := CxtCompleteArgs(tmpl, targs);
    if not CxtSubstFailed then targs := k;
    CxtSubstFailed := False;
  end;
  key := CxtArgsKeyS(CxtFoldedArgs(targs));
  { explicit specializations }
  sp := CtDSpecFirst[CxtSpecSource(tmpl)];
  while sp >= 0 do begin
    { an argument written as a member type of concrete classes (fmt's
      `template <> struct buffer_sizes<long_double>`, long_double being
      `std::conditional<C, long double, no_long_double>::type`): the type
      it names. Kept as written, its key matched no use, and
      buffer_sizes<long_double>::hex took the incomplete primary }
    if (CtDKind[sp] <> cdkTemplate) and ((CtDTParams[sp] < 0) or (CtListLen(CtDTParams[sp]) = 0)) and
       (CtDTArgs[sp] >= 0) and Assigned(CxtSpecArgResolve) then
      for k := 0 to CtListLen(CtDTArgs[sp]) - 1 do begin
        a := CtListAt(CtDTArgs[sp], k);
        if (a >= 0) and (CtAKind[a] = 1) and (CtAType[a] >= 0) and
           (CtTKind[CtUnqual(CtAType[a])] = ctkDependent) then begin
          r := CxtSpecArgResolve(CtAType[a]);
          if (r >= 0) and (r <> CtAType[a]) and not CtIsDependent(r) then
            CtListSet(CtDTArgs[sp], k, CtArg(1, r, -1, -1, 0));
        end;
      end;
    if (CtDKind[sp] <> cdkTemplate) and ((CtDTParams[sp] < 0) or (CtListLen(CtDTParams[sp]) = 0)) and
       (CtDTArgs[sp] >= 0) and (CtListLen(CtDTArgs[sp]) < CtListLen(CxtParams(tmpl))) and
       not CxtArgsDependent(CtDTArgs[sp]) then begin
      CxtSubstFailed := False;
      k := CxtCompleteArgs(tmpl, CtDTArgs[sp]);
      if not CxtSubstFailed then CtDTArgs[sp] := k;
      CxtSubstFailed := False;
    end;
    if (CtDKind[sp] <> cdkTemplate) and ((CtDTParams[sp] < 0) or (CtListLen(CtDTParams[sp]) = 0)) and
       (CtDTArgs[sp] >= 0) and (CxtArgsKeyS(CxtFoldedArgs(CtDTArgs[sp])) = key) then begin
      CtDTArgs[sp] := CxtFoldedArgs(CtDTArgs[sp]);   { its symbol names the values }
      Result := sp; Exit;
    end;
    sp := CtDSpecNext[sp];
  end;
  { partial specializations that match }
  SetLength(cand, 0); SetLength(candArgs, 0);
  sp := CtDSpecFirst[CxtSpecSource(tmpl)];
  while sp >= 0 do begin
    if (CtDTParams[sp] >= 0) and (CtListLen(CtDTParams[sp]) > 0) and (CtDTArgs[sp] >= 0) then begin
      { a pack parameter used only inside an argument
        (`DenseMapInfo<std::variant<Ts...>>` of DenseMapInfo<T, Enable =
        void>, llvm DenseMapInfoVariant.h) leaves the defaults to complete
        as well: matched whole, the one argument against two, it was not
        taken, and getHashValue was not declared }
      if (CtListLen(CtDTArgs[sp]) < CtListLen(targs)) and not CxtArgsDependent(targs) and
         not CxtTopLevelExpansion(CtDTArgs[sp]) then begin
        { written without the primary's defaulted arguments (`template
          <class T> struct C<T *>` of `template <class T, class U = void>
          struct C`): matched on the leading arguments, the rest are the
          defaults completed under what it deduced }
        short := CtList(CtListLen(CtDTArgs[sp]));
        for i := 0 to CtListLen(CtDTArgs[sp]) - 1 do CtListSet(short, i, CtListAt(targs, i));
        k := CxtMatchSpec(sp, short);
        if k >= 0 then begin
          CxtPushCtx(CtDTParams[sp], k);
          CxtSubstFailed := False;
          full := CxtCompleteArgs(tmpl, CxtSubstArgs(CtDTArgs[sp]));
          CxtPopCtx;
          if CxtSubstFailed or (CxtArgsKeyS(CxtFoldedArgs(full)) <> key) then k := -1;
          CxtSubstFailed := False;
        end;
      end else
        k := CxtMatchSpec(sp, targs);
      if k >= 0 then begin
        SetLength(cand, Length(cand) + 1); SetLength(candArgs, Length(candArgs) + 1);
        cand[High(cand)] := sp; candArgs[High(candArgs)] := k;
      end;
    end;
    sp := CtDSpecNext[sp];
  end;
  if Length(cand) = 0 then Exit;
  { the one more specialized than every other }
  best := -1; bestArgs := -1; nBest := 0;
  saveOrder := CxtOrderTmpl; CxtOrderTmpl := tmpl;
  for k := 0 to High(cand) do begin
    i := 0;
    while (i <= High(cand)) and ((i = k) or (CxtSpecAtLeast(cand[k], cand[i]) and not CxtSpecAtLeast(cand[i], cand[k]))) do
      i := i + 1;
    if i > High(cand) then begin best := cand[k]; bestArgs := candArgs[k]; nBest := nBest + 1; end;
  end;
  CxtOrderTmpl := saveOrder;
  if nBest <> 1 then begin
    CxtWhy := 'ambiguous partial specializations of ' + CtDName[tmpl];
    Result := -2; Exit;
  end;
  Result := best; sargs := bestArgs;
end;

{ the specialization tmpl<targs> uses. Names in the specializations'
  arguments (binary_traits<T1, T2, FLEXIBLE_PRECISION, ...>) were never
  analysed; they fold looked up from the template's scope }
function CxtChooseSpec(tmpl, targs: Integer; var sargs: Integer): Integer;
var saved: Integer;
begin
  saved := CxtFoldScope;
  CxtFoldScope := CtDScope[tmpl];
  Result := CxtChooseSpec0(tmpl, targs, sargs);
  CxtFoldScope := saved;
end;

{ the class instance of class template tmpl for targs, memoized. An
  explicit specialization that targs name is the class itself. Otherwise
  the members (and bases) come from the most specialized matching partial
  specialization, with its deduced arguments substituted, or from the
  primary pattern. Member function bodies are not instantiated
  (CxtInstantiate, on use). -1 when the choice is ambiguous (CxtWhy). }
{ the members of pattern class scope src, declared in instance scope dst
  under the current context. A nested class gets its own copy (its scope,
  bases and members, recursively), so O<char>::sentry is not O::sentry;
  anything else shares the pattern's inner scope (a member function's
  parameters, until its body is instantiated). }
procedure CxtCloneNested(m, nm: Integer); forward;
function CxtNestedDefinedLater(m: Integer): Boolean; forward;

{ an alignas operand of pattern decl src, folded under the arguments in
  force onto its instance dst (`template <int A> struct alignas (A) S`,
  llvm TrailingObjectsAligner). One that does not fold yet is
  substituted, as an array bound is (CxtArrayBound), and layout
  analyses it before folding (CxbAlignReq), so a braced list reaches
  the evaluator as an initializer_list. llvm AlignedCharArrayUnion's
  `alignas (Align)`, Align = std::max ({alignof (T), alignof (Ts)...}),
  asked nothing: alignment 1 }
procedure CxtFoldAlignReq(src, dst: Integer);
var e, a: Integer; v: Int64;
begin
  if (src < 0) or (dst < 0) or (CtDAlignReq[src] < 0) then Exit;
  e := CtDAlignReq[src];
  if CtNKind[e] = cnkIntLit then CtDAlignReq[dst] := e
  else if Assigned(CxtArgEval) and CxtArgEval(e, v) then begin
    CtDAlignReq[dst] := CtNode(cnkIntLit, CtNTok[e]);
    CtNIVal[CtDAlignReq[dst]] := v; CtNType[CtDAlignReq[dst]] := CtTBuiltin[ctbInt];
  end
  else if CxtCtxN > CxtCtxBase then begin
    { substituted, for layout to analyse and fold (CxtAlignEval) }
    if CxiInBody = 0 then a := CxiNodeFresh(e) else a := CxiNode(e);
    if a >= 0 then CtDAlignReq[dst] := a;
  end;
end;

procedure CxtCloneMembers(src, dst: Integer);
var m, nm, l, nl, i, b, e, a, au, dn: Integer; failed, sl: Boolean; mname: AnsiString; bw: Int64;
    dSrc, dDst: array of Integer;
begin
  dn := 0;
  m := CtSFirst[src];
  while m >= 0 do begin
    { the unnamed field of an anonymous union or struct (`__anon_<u>`,
      CpAnonMemberField): named after, and typed as, u's clone (cloned
      before it, in declaration order) }
    mname := CtDName[m];
    au := -1;
    if (CtDKind[m] = cdkField) and (Copy(mname, 1, 7) = '__anon_') and (CtDType[m] >= 0) and
       (CtTKind[CtUnqual(CtDType[m])] = ctkClass) then begin
      au := CtSFirst[dst];
      while (au >= 0) and not (((CtDKind[au] = cdkClass) or (CtDKind[au] = cdkUnion)) and
            (CtDPattern[au] = CtTDecl[CtUnqual(CtDType[m])])) do au := CtDNextInScope[au];
      if au >= 0 then mname := '__anon_' + CtIntS(au);
    end
    { a named field of an unnamed class declared in the pattern
      (`struct { alignas (A) char buffer[sizeof (value_type)]; } Value;`,
      llvm Endian.h's packed_endian_specific_integral): typed as that
      class's clone, as a named nested class is by substitution. It kept
      the pattern's class, its bound never substituted: 0 bytes, and the
      bytes written through it overwrote the next member }
    else if (CtDKind[m] = cdkField) and (CtDType[m] >= 0) and
       (CtTKind[CtUnqual(CtDType[m])] = ctkClass) and (CtTDecl[CtUnqual(CtDType[m])] >= 0) and
       (CtDName[CtTDecl[CtUnqual(CtDType[m])]] = '') and
       (CtDScope[CtTDecl[CtUnqual(CtDType[m])]] = src) then begin
      au := CtSFirst[dst];
      while (au >= 0) and not (((CtDKind[au] = cdkClass) or (CtDKind[au] = cdkUnion)) and
            (CtDPattern[au] = CtTDecl[CtUnqual(CtDType[m])])) do au := CtDNextInScope[au];
    end;
    nm := CtDecl(CtDKind[m], dst, mname, CtDTok[m]);
    CtDFlags[nm] := CtDFlags[m] or cdfInstantiated;
    failed := CxtSubstFailed;
    if CtDKind[m] <> cdkUsing then begin
      sl := CxtSigCtx;
      CxtSigCtx := CtDKind[m] = cdkFunc;
      if CtDKind[m] = cdkTypedef then begin
        if nm >= Length(CxtCloneDepth) then SetLength(CxtCloneDepth, nm * 2 + 1024);
        CxtCloneDepth[nm] := CxtClassInstDepth;
      end;
      CtDType[nm] := CxtSubstType(CtDType[m]);
      if (CtDKind[m] = cdkTypedef) then CxtCloneDepth[nm] := 0;
      CxtSigCtx := sl;
    end;
    { a member template's clone: its function's type under the instance's
      arguments, the template's own parameters left in place (deduction
      and the symbol read it) }
    if (CtDKind[m] = cdkTemplate) and (CtDPattern[m] >= 0) and (CtDKind[CtDPattern[m]] = cdkFunc) then
      CtDType[nm] := CxtSubstType(CtDType[CtDPattern[m]]);
    if au >= 0 then CtDType[nm] := CtTyCv(CtTyClass(au), CtTCv[CtDType[m]]);
    CxtSubstFailed := failed;
    CtDAccess[nm] := CtDAccess[m];
    CtDPattern[nm] := m;          { a member: its pattern is the template's member }
    CtDAbiTags[nm] := CtDAbiTags[m];
    if CtDKind[m] = cdkEnum then begin
      CtDTarget[nm] := CtDTarget[m];   { the underlying type }
    end;
    CxtFoldAlignReq(m, nm);
    { a bit-field's width, folded under the instance's arguments (`v : N`):
      without one the field was laid out and emitted as a whole int }
    if (CtDKind[m] = cdkField) and (CtDTarget[m] >= 0) then begin
      if CtNKind[CtDTarget[m]] = cnkIntLit then CtDTarget[nm] := CtDTarget[m]
      else if Assigned(CxtArgEval) and CxtArgEval(CtDTarget[m], bw) then begin
        e := CtNode(cnkIntLit, CtNTok[CtDTarget[m]]);
        CtNIVal[e] := bw; CtNType[e] := CtTBuiltin[ctbInt];
        CtDTarget[nm] := e;
      end;
    end;
    if CtDKind[m] = cdkEnumerator then begin
      { an unscoped enumerator of the class: of the instance's enum, its
        value folded under the arguments (enum { width = sizeof(T) * 8 }) }
      if CtSKind[dst] = cskEnum then e := CtSOwner[dst]   { a scoped enum's own scope }
      else begin
        e := CtSFirst[dst];
        while (e >= 0) and not ((CtDKind[e] = cdkEnum) and (CtDPattern[e] = CtDTarget[m])) do e := CtDNextInScope[e];
      end;
      if e >= 0 then begin CtDTarget[nm] := e; CtDType[nm] := CtTyEnum(e); end
      else CtDTarget[nm] := CtDTarget[m];
      { no body: the value is the pattern's initializer evaluated under the
        instance's arguments, on demand (CxeName; the evaluator may not be
        installed yet while the parser instantiates) }
    end;
    if CtDKind[m] = cdkUsing then begin
      { using Base<T>::name: the member of the instance's base }
      CtDType[nm] := CtDType[m];
      CtDTarget[nm] := CtDTarget[m];
      if ((CtDFlags[m] and cdfPack) <> 0) and (CtDType[m] >= 0) and (CtTKind[CtDType[m]] = ctkDependent) and
         (CxtTypePackLen(CtTSub[CtDType[m]]) >= 0) then begin
        { using bf<I, T>::f...: one using per element (variant's
          _Build_FUNs<index_sequence<I...>, T...> : _Build_FUN<I, T>...) }
        l := CxtTypePackLen(CtTSub[CtDType[m]]);
        CtDFlags[nm] := CtDFlags[nm] and not cdfPack;
        CtDType[nm] := -1;
        CtDTarget[nm] := -1;
        for i := 0 to l - 1 do begin
          if i = 0 then nl := nm else begin
            nl := CtDecl(cdkUsing, dst, mname, CtDTok[m]);
            CtDFlags[nl] := CtDFlags[nm]; CtDAccess[nl] := CtDAccess[m];
          end;
          CxtPackIdx := i;
          a := CxtClassOf(CxtSubstType(CtTSub[CtDType[m]]));
          CxtPackIdx := -1;
          if a >= 0 then CtDTarget[nl] := CxtMemberDecl(a, CtDName[m]);
        end;
      end else
      if (CtDTarget[m] < 0) and (CtDType[m] >= 0) and (CtTKind[CtDType[m]] = ctkDependent) then begin
        a := CxtClassOf(CxtSubstType(CtTSub[CtDType[m]]));
        { `using T::T;` (inheriting constructors through a type parameter,
          cmake's ArgumentParser::MaybeEmpty<T> : T): the base itself,
          for CxsInheritedCtors; its constructors are not named `T` }
        if (CtDFlags[m] and cdfCtor) <> 0 then
        begin
          if a >= 0 then CtDType[nm] := CtTyClass(a);
        end
        else if a >= 0 then CtDTarget[nm] := CxtMemberDecl(a, CtDName[m]);
      end;
    end;
    if ((CtDKind[m] = cdkClass) or (CtDKind[m] = cdkUnion)) and (CtDInner[m] >= 0) and
       ((CtDFlags[m] and cdfClosure) = 0) then begin
      { its bases and members once every member of dst is declared: a
        nested class declared before a sibling it uses (`struct data;`,
        then `union json_value`, then data's definition holding a
        json_value: nlohmann/json's basic_json) had that member typed as
        the pattern's sibling, and `m_data.m_value = v` had no viable
        operator= }
      CtDInner[nm] := CtScope(cskClass, dst, nm);
      { ... but a nested class defined where it is declared is complete
        there ([class.mem]/8), and a later member may need its layout:
        `SmallVector<SMSNode, 8> Dense;` after `struct SMSNode {...}`
        laid SMSNode out with no field (llvm SparseMultiSet: "no member
        named 'Prev'"). Only a definition that comes after a later sibling
        waits }
      if CxtNestedDefinedLater(m) then begin
        if dn >= Length(dSrc) then begin SetLength(dSrc, dn + 8); SetLength(dDst, dn + 8); end;
        dSrc[dn] := m; dDst[dn] := nm; dn := dn + 1;
      end else
        CxtCloneNested(m, nm);
    end else if (CtDKind[m] = cdkEnum) and ((CtDFlags[m] and cdfScopedEnum) <> 0) and (CtDInner[m] >= 0) then begin
      { a scoped enum's enumerators: of the instance's enum, so
        X<int>::Values::One converts to a parameter of type Values }
      CtDInner[nm] := CtScope(cskEnum, dst, nm);
      CxtCloneMembers(CtDInner[m], CtDInner[nm]);
    end else
      CtDInner[nm] := CtDInner[m];  { parameters and defaults, until the body is instantiated }
    m := CtDNextInScope[m];
  end;
  for e := 0 to dn - 1 do CxtCloneNested(dSrc[e], dDst[e]);
end;

{ nested class nm of an instance, from pattern m: its bases and members }
procedure CxtCloneNested(m, nm: Integer);
var l, nl, i, b: Integer;
begin
  l := CtDBases[m];
  if l >= 0 then begin
    nl := CtList(CtListLen(l));
    for i := 0 to CtListLen(l) - 1 do begin
      b := CtListAt(l, i);
      CtListSet(nl, i, CtBase(CxtSubstType(CtBType[b]), CtBAccess[b], CtBVirtual[b]));
    end;
    CtDBases[nm] := nl;
  end;
  CxtCloneMembers(CtDInner[m], CtDInner[nm]);
end;

{ is nested class m (a member of a class pattern) defined after a later
  sibling, as `struct data;` ... `union json_value` ... `struct data {...}`
  is: some member of it declared past the next member of the scope }
function CxtNestedDefinedLater(m: Integer): Boolean;
var n2, k: Integer;
begin
  Result := True;
  n2 := CtDNextInScope[m];
  if n2 < 0 then begin Result := False; Exit; end;
  if (CtDInner[m] < 0) or (CtDTok[n2] < 0) then Exit;
  k := CtSFirst[CtDInner[m]];
  while k >= 0 do begin
    if (CtDTok[k] < 0) or (CtDTok[k] > CtDTok[n2]) then Exit;
    k := CtDNextInScope[k];
  end;
  Result := False;
end;

{ [temp.inst]/[class.friend]: a friend function defined in a class
  template (libstdc++'s iterator operator== / operator!=, found by
  argument-dependent lookup) is a function of the enclosing namespace per
  instance. The pattern's friends are skipped as candidates
  (CxtIsPatternFriend); each instance gets its own, typed under the
  instance's arguments, its body instantiated on use in the instance's
  class scope (CxtFriendClassOf). }
var
  CxtFriendSpec, CxtFriendCls: TCxtIntArr;
  CxtFriendN: Integer;
  { CxtInstFriends' candidates per namespace scope: the functions and
    templates of the scope that are no instance copies, in scope order
    (a chain through CxtFrCandNext, by decl), and the last declaration of
    the scope already looked at. Each class instance walked the whole
    namespace, every friend copy before it included: json's mixed
    json_pointer comparisons cost a second or more each (bug-c-cxx17-json-
    pointer-unit-takes-53-minutes-to-compile) }
  CxtFrCandHead, CxtFrCandTail, CxtFrScanned: TCxtIntArr;
  CxtFrCandNext: TCxtIntArr;
  CxtFrGen: Integer = -1;
  { the class each recorded friend belongs to, by decl (-1: none), so
    lookup can ask in constant time (CxtFriendClassOf scanned the list) }
  CxtFriendClsOf: TCxtIntArr;

procedure CxtFriendNoteCls(nf, c: Integer);
var k, old: Integer;
begin
  if nf >= Length(CxtFriendClsOf) then begin
    old := Length(CxtFriendClsOf);
    SetLength(CxtFriendClsOf, nf * 2 + 1024);
    for k := old to Length(CxtFriendClsOf) - 1 do CxtFriendClsOf[k] := -1;
  end;
  CxtFriendClsOf[nf] := c;
end;

{ the class whose instance declared friend copy x (CxtInstFriends), or -1 }
function CxtFriendCopyClass(x: Integer): Integer;
begin
  Result := -1;
  if (x >= 0) and (x < Length(CxtFriendClsOf)) then Result := CxtFriendClsOf[x];
end;

function CxtFriendClassOf(spec: Integer): Integer;
var i: Integer;
begin
  Result := -1;
  if spec < 0 then Exit;
  { a specialization of an instance's friend template: the template's }
  if (CtDKind[spec] = cdkFunc) and (CtDPattern[spec] >= 0) and (CtDKind[CtDPattern[spec]] = cdkTemplate) then
    spec := CtDPattern[spec];
  if (CtDKind[spec] <> cdkTemplate) and ((CtDFlags[spec] and cdfFriend) = 0) then Exit;
  for i := 0 to CxtFriendN - 1 do
    if CxtFriendSpec[i] = spec then begin Result := CxtFriendCls[i]; Exit; end;
end;

{ the scope a friend's parameter scope hangs off, past the template<...>
  scope of a friend template }
function CxtFriendHost(ps: Integer): Integer;
begin
  Result := ps;
  while (Result >= 0) and (CtSKind[Result] = cskTemplate) do Result := CtSParent[Result];
end;

function CxtIsPatternFriend(f: Integer): Boolean;
var ps, cls: Integer;
begin
  Result := False;
  if (f >= 0) and (CtDKind[f] = cdkTemplate) then f := CtDPattern[f];
  if (f < 0) or (CtDKind[f] <> cdkFunc) or ((CtDFlags[f] and cdfFriend) = 0) or
     ((CtDFlags[f] and cdfInstantiated) <> 0) or (CtDInner[f] < 0) then Exit;
  ps := CxtFriendHost(CtSParent[CtDInner[f]]);
  if (ps < 0) or (CtSKind[ps] <> cskClass) then Exit;
  cls := CtSOwner[ps];
  Result := (cls >= 0) and (CtDScope[cls] >= 0) and
            ((CtSKind[CtDScope[cls]] = cskTemplate) or CpNestedInPattern(cls));   { or a class nested in one }
end;

procedure CxtFriendRecord(nf, c: Integer);
begin
  if CxtFriendN >= Length(CxtFriendSpec) then begin
    SetLength(CxtFriendSpec, CxtFriendN * 2 + 16); SetLength(CxtFriendCls, CxtFriendN * 2 + 16);
  end;
  CxtFriendSpec[CxtFriendN] := nf; CxtFriendCls[CxtFriendN] := c;
  CxtFriendN := CxtFriendN + 1;
  CxtFriendNoteCls(nf, c);
end;

{ bring scope ns's candidate chain up to date: the declarations added
  since the last look. Scopes only grow at their end (CtDecl). The full
  test stays in CxtInstFriends, at use: a body, a pattern or a flag may
  come later than the declaration }
procedure CxtFrCandUpdate(ns: Integer);
var i, n, f: Integer;
begin
  if CxtFrGen <> CtResetGen then
  begin
    SetLength(CxtFrScanned, 0); SetLength(CxtFrCandHead, 0); SetLength(CxtFrCandTail, 0);
    CxtFrGen := CtResetGen;
  end;
  if ns >= Length(CxtFrScanned) then
  begin
    n := Length(CxtFrScanned);
    SetLength(CxtFrScanned, ns + ns div 2 + 256); SetLength(CxtFrCandHead, ns + ns div 2 + 256); SetLength(CxtFrCandTail, ns + ns div 2 + 256);
    for i := n to Length(CxtFrScanned) - 1 do begin CxtFrScanned[i] := -2; CxtFrCandHead[i] := -1; CxtFrCandTail[i] := -1; end;
  end;
  if CxtFrScanned[ns] = -2 then f := CtSFirst[ns]
  else f := CtDNextInScope[CxtFrScanned[ns]];
  while f >= 0 do
  begin
    if ((CtDKind[f] = cdkFunc) or (CtDKind[f] = cdkTemplate)) and ((CtDFlags[f] and cdfInstantiated) = 0) then
    begin
      if f >= Length(CxtFrCandNext) then SetLength(CxtFrCandNext, f + f div 2 + 4096);
      CxtFrCandNext[f] := -1;
      if CxtFrCandTail[ns] < 0 then CxtFrCandHead[ns] := f else CxtFrCandNext[CxtFrCandTail[ns]] := f;
      CxtFrCandTail[ns] := f;
    end;
    CxtFrScanned[ns] := f;
    f := CtDNextInScope[f];
  end;
end;

procedure CxtInstFriends(pat, c: Integer);
var ns, f, nf, p, nt: Integer; failed: Boolean;
begin
  ns := CtDInner[pat];
  while (ns >= 0) and (CtSKind[ns] <> cskNamespace) do ns := CtSParent[ns];
  if ns < 0 then Exit;
  CxtFrCandUpdate(ns);
  f := CxtFrCandHead[ns];
  while f >= 0 do begin
    if (CtDKind[f] = cdkFunc) and ((CtDFlags[f] and cdfFriend) <> 0) and (CtDInner[f] >= 0) and
       (CtDBody[f] >= 0) and (CtSParent[CtDInner[f]] = CtDInner[pat]) and
       ((CtDFlags[f] and cdfInstantiated) = 0) then begin
      nf := CtDecl(cdkFunc, ns, CtDName[f], CtDTok[f]);
      CtDFlags[nf] := CtDFlags[f] or cdfInstantiated;
      failed := CxtSubstFailed;
      CtDType[nf] := CxtSubstType(CtDType[f]);
      CxtSubstFailed := failed;
      CtDPattern[nf] := f;
      CtDAccess[nf] := CtDAccess[f];
      if CxtFriendN >= Length(CxtFriendSpec) then begin
        SetLength(CxtFriendSpec, CxtFriendN * 2 + 16); SetLength(CxtFriendCls, CxtFriendN * 2 + 16);
      end;
      CxtFriendSpec[CxtFriendN] := nf; CxtFriendCls[CxtFriendN] := c;
      CxtFriendN := CxtFriendN + 1;
      CxtFriendNoteCls(nf, c);
    end;
    { a friend template defined in the class (the deque iterator's
      template<class R2, class P2> friend operator-(const _Self&,
      const _Deque_iterator<T, R2, P2>&)): a template per instance, its
      function typed under the instance's arguments, its own parameters
      left for deduction }
    if (CtDKind[f] = cdkTemplate) and (CtDPattern[f] >= 0) then begin
      p := CtDPattern[f];
      if (CtDKind[p] = cdkFunc) and ((CtDFlags[p] and cdfFriend) <> 0) and (CtDInner[p] >= 0) and
         (CtDBody[p] >= 0) and (CxtFriendHost(CtSParent[CtDInner[p]]) = CtDInner[pat]) and
         ((CtDFlags[p] and cdfInstantiated) = 0) then begin
        nf := CtDecl(cdkFunc, -1, CtDName[p], CtDTok[p]);
        CtDScope[nf] := ns;
        CtDFlags[nf] := CtDFlags[p] or cdfInstantiated or cdfNoLookup;   { the template nt is found }
        failed := CxtSubstFailed;
        CtDType[nf] := CxtSubstType(CtDType[p]);
        CxtSubstFailed := failed;
        CtDBody[nf] := CtDBody[p];
        CtDInner[nf] := CtDInner[p];
        CtDTParams[nf] := CtDTParams[p];
        nt := CtDecl(cdkTemplate, ns, CtDName[f], CtDTok[f]);
        CtDPattern[nt] := nf;
        CtDTParams[nt] := CtDTParams[f];
        CtDInner[nt] := CtDInner[f];
        CtDFlags[nt] := CtDFlags[f] or cdfInstantiated;
        CxtFriendRecord(nt, c);
      end;
    end;
    f := CxtFrCandNext[f];
  end;
end;

{ the friends defined in a class nested in the pattern, per instance of
  the nested class (llvm IntervalTree<P, V>::find_iterator's friend
  operator== and operator!=, found by argument-dependent lookup). Only the
  template's own class was looked at: `it != tree.find_end ()` had no
  viable operator!= }
procedure CxtInstNestedFriends(sc, depth: Integer);
var x, m: Integer;
begin
  if (sc < 0) or (depth > 16) then Exit;
  x := CtSFirst[sc];
  while x >= 0 do begin
    if ((CtDKind[x] = cdkClass) or (CtDKind[x] = cdkUnion)) and (CtDInner[x] >= 0) and
       ((CtDFlags[x] and cdfClosure) = 0) then begin
      m := CtDPattern[x];
      if (m >= 0) and ((CtDKind[m] = cdkClass) or (CtDKind[m] = cdkUnion)) and (CtDInner[m] >= 0) and
         (CtDInner[m] <> CtDInner[x]) then begin
        CxtInstFriends(m, x);
        CxtInstNestedFriends(CtDInner[x], depth + 1);
      end;
    end;
    x := CtDNextInScope[x];
  end;
end;

{ memo entry i, an instance made before the template's latest class
  specialization was chained: made from the primary (or a partial
  specialization) while an explicit specialization for its arguments came
  later, it takes that specialization's members and bases from then on }
procedure CxtRecheckSpecEntry(i, targs: Integer);
var tmpl, spec, sargs, e: Integer;
begin
  CxtSpecEpoch[i] := CtClassSpecEpoch;
  tmpl := CxtSpecTmpl[i];
  if (CtDPattern[CxtSpecDecl[i]] >= 0) and (CtDSpecFirst[tmpl] >= 0) and (targs >= 0) then begin
    spec := CxtChooseSpec(tmpl, targs, sargs);
    if (spec >= 0) and (sargs < 0) and (spec <> CxtSpecDecl[i]) then begin
      { the instance takes the specialization's members and bases, and
        stays the one class: types made before the specialization name
        it (llvm DenseMapInfo<AA::RangeTy> in AttributorAttributes.cpp,
        named by Attributor.h's DenseMap<AA::RangeTy, ...>). Switched to
        the specialization's decl instead, the two were different
        classes, and DenseMapIterator<..., true> did not convert }
      e := CxtSpecDecl[i];
      CtDInner[e] := CtDInner[spec];
      CtDBases[e] := CtDBases[spec];
      CtDFlags[e] := CtDFlags[e] or (CtDFlags[spec] and cdfDefined);
    end;
  end;
end;

{ every instance made while the unit was still being parsed, once it is
  parsed: one that no later lookup asks for again still takes an explicit
  specialization declared after it. clang ASTContext.cpp defines
  `template <> struct llvm::DenseMapInfo<llvm::FoldingSetNodeID>` after
  DeclOpenMP.h made DenseMapInfo<FoldingSetNodeID> from the empty primary
  (while parsing); ASTContext's DenseMap<FoldingSetNodeID, AutoType *>
  names that instance as a class, so nothing looked it up again, and
  doFind found no `isEqual` }
procedure CxtRecheckSpecInstances;
var i: Integer;
begin
  for i := 0 to CxtSpecN - 1 do
    if (CxtSpecEpoch[i] <> CtClassSpecEpoch) and (CxtSpecDecl[i] >= 0) then
      CxtRecheckSpecEntry(i, CtDTArgs[CxtSpecDecl[i]]);
end;

function CxtInstantiateClass0(tmpl, targs: Integer; sigCtx: Boolean): Integer; forward;

{ (the instance's own bases, fields and nested classes are not in the
  signature context of whoever asked for it) }
var CxtSigOnlyN: Integer = 0;          { requests running under one from a signature }
    CxtWanted: array of Boolean;        { by decl: an instance asked for outside any signature }

function CxtInstanceWanted(c: Integer): Boolean;
begin
  Result := (c >= 0) and (c < Length(CxtWanted)) and CxtWanted[c];
end;

{ targs with each type argument that is a concrete decltype resolved
  (a new list when one changes): doctest's `namespace std { typedef
  decltype (sizeof (void *)) size_t; }` made std::atomic<std::size_t> the
  primary atomic<decltype (...)>, not atomic<unsigned long>. It has no
  operator ++, so MultiLaneAtomic's `laneCounter++` became an increment of
  a struct in C and crashed every nlohmann json unit; its load's `alignas
  (_Tp) __buf` had no size, too }
function CxtResolveDecltypeArgs(targs: Integer): Integer;
var i, j, a, t, r: Integer;
begin
  Result := targs;
  if (targs < 0) or not Assigned(CxtResolveHook) then Exit;
  for i := 0 to CtListLen(targs) - 1 do begin
    a := CtListAt(targs, i);
    if (a < 0) or (CtAKind[a] <> 1) or (CtAType[a] < 0) then Continue;
    t := CtAType[a];
    if (CtTKind[t] <> ctkDecltype) or not CtDecltypeIsConcrete(CtTN[t]) then Continue;
    r := CxtResolveHook(t);
    if (r < 0) or (CtTKind[CtUnqual(r)] = ctkDecltype) then Continue;
    if Result = targs then begin
      Result := CtList(CtListLen(targs));
      for j := 0 to CtListLen(targs) - 1 do CtListSet(Result, j, CtListAt(targs, j));
    end;
    CtListSet(Result, i, CtArg(1, r, -1, -1, 0));
  end;
end;

function CxtInstantiateClass(tmpl, targs: Integer): Integer;
var sc: Boolean;
begin
  targs := CxtResolveDecltypeArgs(targs);
  sc := CxtSigCtx; CxtSigCtx := False;
  if sc then Inc(CxtSigOnlyN);
  Inc(CxtClassInstDepth);
  Result := CxtInstantiateClass0(tmpl, targs, sc);
  Dec(CxtClassInstDepth);
  if sc then Dec(CxtSigOnlyN);
  { asked for by code, not only by a declaration's signature (or by what
    such an instance needs itself): an instance g++ would make }
  if not sc and (CxtSigOnlyN = 0) and (Result >= 0) then begin
    if Result >= Length(CxtWanted) then SetLength(CxtWanted, Result * 2 + 1024);
    CxtWanted[Result] := True;
  end;
  CxtSigCtx := sc;
end;

{ value argument a (or one in a pack) that is still an expression: its
  value was read as 0 }
function CxtUnfoldedArg(a: Integer): Integer;
var i, r: Integer;
begin
  Result := -1;
  if CtAKind[a] = 4 then begin
    for i := 0 to CtListLen(CtAType[a]) - 1 do begin
      r := CxtUnfoldedArg(CtListAt(CtAType[a], i));
      if r >= 0 then begin Result := r; Exit; end;
    end;
    Exit;
  end;
  if (CtAKind[a] <> 2) or (CtADecl[a] >= 0) or (CtANode[a] < 0) then Exit;
  if CtNKind[CtANode[a]] in [cnkIntLit, cnkBoolLit, cnkCharLit, cnkNullptr, cnkPackExpand] then Exit;
  Result := a;
end;

{ a value argument that points to a function whose return is still
  `auto`: the parser typed `&In::get` before sema deduced `auto get ()
  const`, and `template <auto F>`'s decltype (F) kept the auto return
  (llvm SandboxIR GenericSetter<&CmpInst::getPredicate, ...> could not
  be laid out). Its type again, as decltype gives it now }
procedure CxtRetypeAutoFnArgs(targs: Integer);
var i, a, t, f: Integer;
begin
  if (targs < 0) or not Assigned(CxtDecltypeOf) then Exit;
  for i := 0 to CtListLen(targs) - 1 do begin
    a := CtListAt(targs, i);
    if (CtAKind[a] <> 2) or (CtANode[a] < 0) or (CtAType[a] < 0) then Continue;
    t := CtUnqual(CtAType[a]);
    { only `&f` of a function: a plain `auto` here is also an argument the
      parser could not type at all }
    if (CtNKind[CtANode[a]] <> cnkUnary) or (CtNOp[CtANode[a]] <> '&') then Continue;
    if CtTKind[t] <> ctkAuto then begin
      if (CtTKind[t] <> ctkPtr) and (CtTKind[t] <> ctkMemPtr) then Continue;
      f := CtTSub[t];
      if (f < 0) or (CtTKind[CtUnqual(f)] <> ctkFunc) then Continue;
      f := CtUnqual(f);
      if (CtTSub[f] < 0) or (CtTKind[CtUnqual(CtTSub[f])] <> ctkAuto) then Continue;
    end;
    t := CxtDecltypeOf(CtANode[a], CtNScope[CtANode[a]]);
    if t < 0 then Continue;
    t := CtUnqual(CtNonRef(t));
    if ((CtTKind[t] = ctkPtr) or (CtTKind[t] = ctkMemPtr)) and (CtTSub[t] >= 0) and
       (CtTKind[CtUnqual(CtTSub[t])] = ctkFunc) and (CtTSub[CtUnqual(CtTSub[t])] >= 0) and
       (CtTKind[CtUnqual(CtTSub[CtUnqual(CtTSub[t])])] <> ctkAuto) then
      CtAType[a] := t;
  end;
end;

{ class instances made with such an argument outside any probe; looked at
  again when everything is analysed (CxsCheckUnfolded) }
var
  CxtUnfoldedCls: array of Integer;
  CxtUnfoldedN: Integer = 0;

procedure CxtNoteUnfolded(c: Integer);
var i: Integer;
begin
  if CxtProbe > 0 then Exit;
  for i := 0 to CtListLen(CtDTArgs[c]) - 1 do
    if CxtUnfoldedArg(CtListAt(CtDTArgs[c], i)) >= 0 then begin
      if CxtUnfoldedN >= Length(CxtUnfoldedCls) then SetLength(CxtUnfoldedCls, CxtUnfoldedN * 2 + 16);
      CxtUnfoldedCls[CxtUnfoldedN] := c;
      Inc(CxtUnfoldedN);
      Exit;
    end;
end;

var
  CxtCompletingT, CxtCompletingA: array[0..63] of Integer;   { template-ids whose arguments are being completed }
  CxtCompletingN: Integer = 0;

{ a type argument of an instance's base that is not a type yet: still
  dependent, or a template-id, dependent name, decltype or trait that did
  not resolve when the class was made }
function CxtArgUnresolved(t: Integer): Boolean;
var u: Integer;
begin
  Result := False;
  if t < 0 then Exit;
  u := CtUnqual(t);
  { dependent too: an instance's base never names a parameter, and one
    that still does (SmallVectorSizeType<T> left as written) was not
    substituted at all }
  Result := CxtDependent(u) or (CtTKind[u] in [ctkSpecial, ctkDependent, ctkDecltype, ctkTrait]);
end;

{ does an instance's base name a class whose type arguments did not resolve
  when the instance was made? SmallVector<Val> made while Val was not
  complete (llvm Evaluator.h: a PointerUnion over a later class) had
  SmallVectorTemplateCommon<Val>'s base SmallVectorBase<
  SmallVectorSizeType<Val>> with the conditional on sizeof (Val) still
  unresolved, and *this matched no SmallVectorBase<unsigned> member
  (mallocForGrow: no viable function) }
function CxtBasesUnresolved(c: Integer): Boolean;
var i, k, b, j, a: Integer;
begin
  Result := False;
  if (c < 0) or (CtDBases[c] < 0) then Exit;
  for i := 0 to CtListLen(CtDBases[c]) - 1 do begin
    b := CtListAt(CtDBases[c], i);
    k := CxtClassOf(CtBType[b]);
    if (k < 0) or (CtDTArgs[k] < 0) then Continue;
    for j := 0 to CtListLen(CtDTArgs[k]) - 1 do begin
      a := CtListAt(CtDTArgs[k], j);
      if (a >= 0) and (CtAKind[a] = 1) and CxtArgUnresolved(CtAType[a]) then begin Result := True; Exit; end;
    end;
  end;
end;

{ the bases of instance c of a primary class template at namespace scope
  substituted again under its arguments, now that the classes they need
  are complete. False when c is not such an instance }
function CxtRedoBases(c: Integer): Boolean;
var pat, tmpl, l, i, b, bt, nb: Integer; nl: Integer;
begin
  Result := False;
  pat := CtDPattern[c];
  if (pat < 0) or (CtDTArgs[c] < 0) then Exit;
  { the instance's pattern is the template or its class }
  if CtDKind[pat] = cdkTemplate then begin tmpl := pat; pat := CtDPattern[tmpl]; end
  else if (CtDScope[pat] >= 0) and (CtSKind[CtDScope[pat]] = cskTemplate) then tmpl := CtSOwner[CtDScope[pat]]
  else Exit;
  if (tmpl < 0) or (pat < 0) or (CtDBases[pat] < 0) then Exit;
  { an enclosing template's arguments are not at hand here }
  if (CtDScope[tmpl] >= 0) and (CtSKind[CtDScope[tmpl]] in [cskTemplate, cskClass]) then Exit;
  l := CtDBases[pat];
  nb := CtListLen(l);
  for i := 0 to nb - 1 do
    if (CtBType[CtListAt(l, i)] >= 0) and (CtTKind[CtBType[CtListAt(l, i)]] = ctkPack) then Exit;
  CxtPushCtx(CxtParams(tmpl), CtDTArgs[c]);
  nl := CtList(nb);
  for i := 0 to nb - 1 do begin
    b := CtListAt(l, i);
    if CtDInner[pat] >= 0 then CxiBaseScope := CtDInner[pat] else CxiBaseScope := CtDScope[tmpl];
    bt := CxtSubstType(CtBType[b]);
    CxiBaseScope := -1;
    CtListSet(nl, i, CtBase(bt, CtBAccess[b], CtBVirtual[b]));
  end;
  CxtPopCtx;
  CtDBases[c] := nl;
  Result := True;
end;

function CxtInstantiateClass0(tmpl, targs: Integer; sigCtx: Boolean): Integer;
var key: AnsiString; i, j, nb, bt, pat, c, m, nm, l, nl, b, spec, sargs, pushed, base, encP, encA, nest: Integer; params: Integer; bases: array of Integer;
    failed: Boolean;
begin
  { the same template-id again while its own arguments are being
    completed: folding a value default asked a member of a class whose
    base is this very instance, which completed its arguments again,
    without end (llvm WholeProgramDevirt.cpp, a segfault) }
  for j := 0 to CxtCompletingN - 1 do
    if (j < Length(CxtCompletingT)) and (CxtCompletingT[j] = tmpl) and (CxtCompletingA[j] = targs) then begin
      CxtWhy := CtDName[tmpl] + ' completes its arguments through itself';
      Result := -1; Exit;
    end;
  if CxtCompletingN < Length(CxtCompletingT) then begin
    CxtCompletingT[CxtCompletingN] := tmpl; CxtCompletingA[CxtCompletingN] := targs;
  end;
  Inc(CxtCompletingN);
  targs := CxtCompleteArgs(tmpl, targs);
  Dec(CxtCompletingN);
  targs := CxtFoldValueArgs(targs);
  CxtRetypeAutoFnArgs(targs);
  { by structure: S<TT<false, true>> written and S<UT<false>> (an alias
    for it) are one instance }
  key := 'class:' + CxtArgsKeyS(CxtFoldedArgs(targs));   { flat, values folded (`true` is 1) }
  { a member template of a class template's pattern (or partial
    specialization), named while that pattern's parameters are bound to
    concrete arguments (a member template default `enable_if_t<
    _Callable<F>::value>` in std::function<R (Args...)>): one instance per
    binding of the enclosing parameters too. Keyed by its own arguments
    only, every std::function<...> shared the first one's _Callable<L>,
    and a lambda was a viable argument for a std::function of any arity
    (cmake's cmArgumentParser::Bind (name, lambda) was ambiguous) }
  if (CtDScope[tmpl] >= 0) and (CtSKind[CtDScope[tmpl]] = cskClass) and (CtSOwner[CtDScope[tmpl]] >= 0) and
     (CxtPatternBoundConcrete(CtSOwner[CtDScope[tmpl]]) >= 0) then
  begin
    encP := CxtPatternParams(CtSOwner[CtDScope[tmpl]]);
    encA := CxtPatternBoundArgs(CtSOwner[CtDScope[tmpl]]);
    key := key + '@' + CxtArgsKeyS(CxtFoldedArgs(encA));
  end
  else begin encP := -1; encA := -1; end;
  i := CxtSpecLookup(tmpl, key);
  { an instance made from the primary before an explicit specialization
    for its arguments was declared: the specialization from then on.
    llvm GraphTraits<BasicBlock *>, made while IteratedDominanceFrontier.h
    cloned ChildrenGetterTy<BasicBlock>, before CFG.h's specialization;
    df_iterator found the primary's (NodeRef UnknownGraphTypeError) and
    GVNHoist's depth_first had no viable `==` }
  if (i >= 0) and (CxtSpecEpoch[i] <> CtClassSpecEpoch) then CxtRecheckSpecEntry(i, targs);
  if i >= 0 then begin Result := CxtSpecDecl[i]; Exit; end;
  { an instance whose arguments nest instances of its own template too
    deep is left incomplete: an expression template's member signatures
    (valarray's _Expr<_Clos, _Tp>::operator+ () returning _Expr<_UnClos<
    __unary_plus, _Expr, _Clos>, _Tp>) name a deeper instance each, and
    making the instances they name made one _Expr after another, to the
    depth limit or without end (std::valarray<int> alone; nlohmann's unit
    tests through <valarray>). A declaration needs no complete type;
    a call that uses one resolves its type outside a signature, and makes
    it then }
  nest := 0;
  for j := 0 to CtListLen(targs) - 1 do begin
    b := CtListAt(targs, j);
    if (CtAKind[b] = 1) and (CtAType[b] >= 0) then begin
      { this template's instances in the argument, and the argument's own
        template's: _Expr<_UnClos<op, _Expr, _UnClos<...>>, T> grows in
        _UnClos, the closure, not in _Expr }
      l := CxtSelfNest(tmpl, CtAType[b], CxtSelfNestMax + 2) + 1;
      if l > nest then nest := l;
      bt := CxtTmplOfType(CtAType[b]);
      if bt >= 0 then begin
        l := CxtSelfNest(bt, CtAType[b], CxtSelfNestMax + 2);
        if l > nest then nest := l;
      end;
    end;
  end;
  if sigCtx and (nest >= CxtSelfNestMax) and CxtTmplBusy(tmpl) then begin
    CxtWhy := CtDName[tmpl] + ' nests its own instances too deep';
    Result := -1; Exit;
  end;
  spec := CxtChooseSpec(tmpl, targs, sargs);
  if spec = -2 then begin Result := -1; Exit; end;
  if (spec >= 0) and (sargs < 0) then begin
    { an explicit specialization is the class itself }
    CxtSpecAdd(tmpl, spec, key);
    Result := spec; Exit;
  end;
  pat := CtDPattern[tmpl];
  { a member template of a class template instance: the clone's pattern is
    the member template, whose pattern is the class; the enclosing
    instance's arguments are in scope for its members }
  if (pat >= 0) and (CtDKind[pat] = cdkTemplate) then pat := CtDPattern[pat];
  if spec >= 0 then pat := spec;   { the members come from the partial specialization }
  { a template only declared, never defined: its instance is incomplete }
  if pat < 0 then begin Result := -1; Exit; end;
  { ... and one only declared so far (<iosfwd>'s basic_iostream, asked for
    before <istream> defines it): no instance yet, or the memoized one
    keeps the forward declaration's no bases and no members for good, and
    `ss << 3` on a std::stringstream found no basic_ostream::operator<<.
    A request after the definition makes the real one }
  { (not a primary declared only for its partial specializations to
    define, as hashtable_policy.h's _Rehash_base) }
  if ((CtDFlags[pat] and cdfDefined) = 0) and not CpClassIsOpen(pat) and (CtDBases[pat] < 0) and
     (CtDSpecFirst[CxtSpecSource(tmpl)] < 0) and
     ((CtDInner[pat] < 0) or (CtSFirst[CtDInner[pat]] < 0)) then begin Result := -1; Exit; end;
  c := CtDeclScoped(CtDKind[pat], -1, CtDName[pat], CtDTok[pat], cskClass);
  CtDScope[c] := CtDScope[tmpl];
  CtSParent[CtDInner[c]] := CtDScope[tmpl];
  { cdfNoLookup, as for a function template's instance above: once the
    name index is rehashed (a big enough translation unit: <functional>)
    the newest decl of a name in a scope wins, and `std::pair (a, b)` named
    some pair<...> instance instead of the template (no viable constructor) }
  CtDFlags[c] := CtDFlags[pat] or cdfInstantiated or cdfNoLookup;
  for i := 0 to CpExternInstN - 1 do
    if (CtTDecl[CpExternInst[i]] = tmpl) and
       ('class:' + CxtArgsKeyS(CxtFoldedArgs(CxtCompleteArgs(tmpl, CtTList[CpExternInst[i]]))) = key) then
    begin
      CtDFlags[c] := CtDFlags[c] or cdfExternInst;
      Break;
    end;
  { ... unless this unit defines it (`template struct O<char>;` too) }
  if (CtDFlags[c] and cdfExternInst) <> 0 then
    for i := 0 to CpDefInstN - 1 do
      if (CtTKind[CpDefInst[i]] = ctkSpecial) and (CtTDecl[CpDefInst[i]] = tmpl) and
         ('class:' + CxtArgsKeyS(CxtFoldedArgs(CxtCompleteArgs(tmpl, CtTList[CpDefInst[i]]))) = key) then
      begin
        CtDFlags[c] := CtDFlags[c] and not cdfExternInst;
        Break;
      end;
  CtDPattern[c] := tmpl; CtDTArgs[c] := targs;
  CxtNoteUnfolded(c);
  { a partial specialization's instance, found again by the arguments
    its parameters were deduced as (CxtBoundInstance) }
  if (spec >= 0) and (sargs >= 0) then begin
    if CxtPartN >= Length(CxtPartSpec) then begin
      SetLength(CxtPartSpec, CxtPartN * 2 + 16); SetLength(CxtPartKey, CxtPartN * 2 + 16);
      SetLength(CxtPartDecl, CxtPartN * 2 + 16);
    end;
    CxtPartSpec[CxtPartN] := spec; CxtPartKey[CxtPartN] := CxtArgsKeyS(CxtFoldedArgs(CxtFlatArgs(sargs)));
    CxtPartDecl[CxtPartN] := c; CxtPartN := CxtPartN + 1;
  end;
  CtDAbiTags[c] := CtDAbiTags[pat];
  { memoize before the members: they may name the class itself }
  CxtSpecAdd(tmpl, c, key);
  { named (and keyed) before the template's definition: it keeps that key }
  if CxtEarlyN > 0 then
    for i := 0 to CxtEarlyN - 1 do
      if CxtEarlyInst[i] = CtIntS(tmpl) + '|' + key then begin
        if c >= Length(CxtInstEarlyKey) then SetLength(CxtInstEarlyKey, c * 2 + 64);
        CxtInstEarlyKey[c] := CxtEarlyKey[i];
        Break;
      end;
  Result := c;
  if pat < 0 then Exit;
  { an ill-formed member is not in a deduction's immediate context: it does
    not make the substitution that named the class fail }
  failed := CxtSubstFailed;
  base := CxtCtxBase;
  CxtCtxBase := CxtCtxN;
  pushed := CxtPushEnclosing(CtDScope[tmpl]);
  { the enclosing pattern's binding it is keyed by, in scope for it }
  if encP >= 0 then begin CxtPushCtx(encP, encA); pushed := pushed + 1; end;
  if spec >= 0 then begin
    params := CtDTParams[spec]; CxtPushCtx(params, sargs);
  end else begin
    params := CxtParams(tmpl); CxtPushCtx(params, targs);
  end;
  l := CtDBases[pat];
  if l >= 0 then begin
    { a pack expansion base-specifier (m1<T>... ; variant's
      _Build_FUN<_Ind, _Tp>...) is one base per element }
    SetLength(bases, 0); nb := 0;
    for i := 0 to CtListLen(l) - 1 do begin
      b := CtListAt(l, i);
      if CtDInner[pat] >= 0 then CxiBaseScope := CtDInner[pat] else CxiBaseScope := CtDScope[tmpl];
      bt := CtBType[b];
      if (bt >= 0) and (CtTKind[bt] = ctkPack) and (CxtTypePackLen(CtTSub[bt]) >= 0) then begin
        for j := 0 to CxtTypePackLen(CtTSub[bt]) - 1 do begin
          CxtPackIdx := j;
          SetLength(bases, nb + 1); bases[nb] := CtBase(CxtSubstType(CtTSub[bt]), CtBAccess[b], CtBVirtual[b]); Inc(nb);
          CxtPackIdx := -1;
        end;
      end else begin
        SetLength(bases, nb + 1); bases[nb] := CtBase(CxtSubstType(bt), CtBAccess[b], CtBVirtual[b]); Inc(nb);
      end;
      CxiBaseScope := -1;
    end;
    nl := CtList(nb);
    for i := 0 to nb - 1 do CtListSet(nl, i, bases[i]);
    CtDBases[c] := nl;
  end;
  if CxtCloningN >= Length(CxtCloningCls) then SetLength(CxtCloningCls, CxtCloningN + 16);
  CxtCloningCls[CxtCloningN] := c; CxtCloningN := CxtCloningN + 1;
  CxtFoldAlignReq(pat, c);
  if CtDInner[pat] >= 0 then CxtCloneMembers(CtDInner[pat], CtDInner[c]);
  CxtCloningN := CxtCloningN - 1;
  if CtDInner[pat] >= 0 then CxtInstFriends(pat, c);
  if CtDInner[c] >= 0 then CxtInstNestedFriends(CtDInner[c], 0);
  CxtPopCtx;
  while pushed > 0 do begin CxtPopCtx; pushed := pushed - 1; end;
  CxtCtxBase := base;
  CxtSubstFailed := failed;
end;

{ a class instance's decltype bases (__and_<B...> : decltype(__and_fn<B...>(0)))
  resolved under its own arguments. The instance may have been made while
  parsing, before sema could type an expression; sema calls this before
  looking into the class (CxsPrepClass), as does member lookup here. }
procedure CxtResolveInstanceBases0(cls: Integer); forward;

{ guarded: resolving a base can look a member up in cls itself
  (__and_<...>), which must not start over }
procedure CxtResolveInstanceBases(cls: Integer);
var i: Integer;
begin
  for i := 0 to CxtRibActiveN - 1 do
    if CxtRibActive[i] = cls then Exit;
  if CxtRibActiveN >= Length(CxtRibActive) then SetLength(CxtRibActive, CxtRibActiveN + 16);
  CxtRibActive[CxtRibActiveN] := cls; CxtRibActiveN := CxtRibActiveN + 1;
  CxtResolveInstanceBases0(cls);
  CxtRibActiveN := CxtRibActiveN - 1;
end;

procedure CxtResolveInstanceBases0(cls: Integer);
var tmpl, pat, l, i, b, t, pushed: Integer;
begin
  if (cls < 0) or not Assigned(CxtDecltypeOf) then Exit;
  { an instance inside another pattern (__or_<_Bn...>): nothing to resolve yet }
  if (CtDTArgs[cls] >= 0) and CxtArgsDependent(CtDTArgs[cls]) then Exit;
  l := CtDBases[cls];
  if l < 0 then Exit;
  tmpl := CtDPattern[cls];
  if (tmpl < 0) or (CtDKind[tmpl] <> cdkTemplate) or (CtDTArgs[cls] < 0) then Exit;
  for i := 0 to CtListLen(l) - 1 do begin
    b := CtListAt(l, i);
    t := CtBType[b];
    if (t < 0) or (CtTKind[CtUnqual(t)] <> ctkDecltype) then Continue;
    pat := CtDPattern[tmpl];
    if (pat >= 0) and (CtDKind[pat] = cdkTemplate) then pat := CtDPattern[pat];
    pushed := CxtPushEnclosing(CtDScope[tmpl]);
    CxtPushCtx(CxtParams(tmpl), CtDTArgs[cls]);
    if (pat >= 0) and (CtDInner[pat] >= 0) then CxiBaseScope := CtDInner[pat] else CxiBaseScope := CtDScope[tmpl];
    t := CxtSubstType(t);
    CxiBaseScope := -1;
    CxtPopCtx;
    while pushed > 0 do begin CxtPopCtx; pushed := pushed - 1; end;
    if CtTKind[CtUnqual(t)] <> ctkDecltype then CtBType[b] := t;
  end;
end;

{ CpSpecScopeHook: the inner scope of tm<args>'s instance, -1 when it has none }
{ t with each concrete class template-id inside a function type (its
  return or parameter types, through pointers and references) made the
  instance it names; inFn: already inside one. Only there: a
  template-id elsewhere in an argument stays, as instantiating at parse
  time can be too early }
function CxtFnArgConcrete(t: Integer; inFn: Boolean; depth: Integer): Integer;
var i, r, x: Integer; l: Integer; ch: Boolean;
begin
  Result := t;
  if (t < 0) or (depth > 8) then Exit;
  case CtTKind[t] of
    ctkPtr: begin r := CxtFnArgConcrete(CtTSub[t], inFn, depth + 1); if r <> CtTSub[t] then Result := CtTyCv(CtTyPtr(r), CtTCv[t]); end;
    ctkLRef: begin r := CxtFnArgConcrete(CtTSub[t], inFn, depth + 1); if r <> CtTSub[t] then Result := CtTyLRef(r); end;
    ctkRRef: begin r := CxtFnArgConcrete(CtTSub[t], inFn, depth + 1); if r <> CtTSub[t] then Result := CtTyRRef(r); end;
    ctkFunc: begin
      ch := False;
      l := CtTList[t];
      for i := 0 to CtListLen(CtTList[t]) - 1 do
        if CxtFnArgConcrete(CtListAt(CtTList[t], i), True, depth + 1) <> CtListAt(CtTList[t], i) then ch := True;
      r := CxtFnArgConcrete(CtTSub[t], True, depth + 1);
      if ch then begin
        l := CtList(CtListLen(CtTList[t]));
        for i := 0 to CtListLen(CtTList[t]) - 1 do CtListSet(l, i, CxtFnArgConcrete(CtListAt(CtTList[t], i), True, depth + 1));
      end;
      if ch or (r <> CtTSub[t]) then Result := CtTyFunc(r, l, CtTFlags[t], CtTCv[t], CtTRefQ[t]);
    end;
    ctkSpecial:
      if inFn and (CtTList[t] >= 0) and (CtTDecl[t] >= 0) and not CtIsDependent(t) and
         (CxtAliasOf(CtTDecl[t]) < 0) and (CtDPattern[CtTDecl[t]] >= 0) and
         (CtDKind[CtDPattern[CtTDecl[t]]] = cdkClass) then begin
        x := CxtInstantiateClass(CtTDecl[t], CtTList[t]);
        if x >= 0 then Result := CtTyCv(CtTyClass(x), CtTCv[t]);
      end;
  end;
end;

function CxtSpecScope(tm, args: Integer): Integer;
var c, i, j, a, nt: Integer; failed: Boolean;
begin
  Result := -1;
  { the instance sema will name: a function type in an argument with its
    template-ids as instances (llvm Interpreter ExternalFunctions.cpp's
    std::map<const Function *, ExFunc>::iterator, ExFunc a pointer to a
    function taking ArrayRef<GenericValue>: made from the template-id, it
    was another _Rb_tree than m's, and `iterator FI = m.find (F)` had no
    viable constructor) }
  for i := 0 to CtListLen(args) - 1 do begin
    a := CtListAt(args, i);
    if (CtAKind[a] = 1) and (CtAType[a] >= 0) then begin
      nt := CxtFnArgConcrete(CtAType[a], False, 0);
      if nt <> CtAType[a] then begin
        c := CtList(CtListLen(args));
        for j := 0 to CtListLen(args) - 1 do CtListSet(c, j, CtListAt(args, j));
        CtListSet(c, i, CtArg(1, nt, -1, -1, 0));
        args := c;
      end;
    end;
  end;
  { a value argument that does not fold yet is value-dependent
    (ic<bool, local> where local's initializer uses F): no instance now,
    or it would be keyed by a value it does not have }
  for i := 0 to CtListLen(args) - 1 do begin
    a := CtListAt(args, i);
    if (CtAKind[a] = 2) and (CtANode[a] >= 0) and not CxtLiteralNode(CtANode[a]) and
       (CxtFoldArg(a) = a) then Exit;
  end;
  failed := CxtSubstFailed;
  c := CxtInstantiateClass(tm, args);
  CxtSubstFailed := failed;
  if c >= 0 then Result := CtDInner[c];
end;

{ the scope of an existing instance or explicit specialization of
  tm<args> (CxtFindInstance), -1 when none: the parser's lookup into a base
  specialization that is already there }
function CxtFoundSpecScope(tm, args: Integer): Integer;
var c: Integer;
begin
  Result := -1;
  c := CxtFindInstance(tm, args);
  { an explicit specialization the parser has (sema registers it later) }
  if c < 0 then c := CpMatchSpec(tm, args);
  if (c >= 0) and ((CtDFlags[c] and cdfDefined) <> 0) and (CtDInner[c] >= 0) then Result := CtDInner[c];
end;

{ set by CxtInstantiateFunc when the pattern was declared and never defined
  in this unit: the instance is another unit's (gcc rtl-iter.h declares
  generic_subrtx_iterator<T>::add_subrtxes_to_queue, rtlanal.cc defines it
  and instantiates `template class generic_subrtx_iterator<...>`), so a use
  is an external reference, as g++ makes it, not an error }
var CxtNoDefinition: Boolean;

{ the parser's hooks into this unit; the driver installs them before parsing }
{ m, a class nested in a class template's pattern, just defined out of
  the class: every instance already made has a copy cloned from the bare
  declaration, with no members. Fill those in under each instance's
  arguments (CxtCloneMembers' nested-class arm, done late) }
procedure CxtRefreshNestedClones(m: Integer);
var os, o, ts, tmpl, i, c, nm, l, nl, j, b: Integer;
begin
  if (m < 0) or (CtDInner[m] < 0) then Exit;
  os := CtDScope[m];
  if (os < 0) or (CtSKind[os] <> cskClass) then Exit;
  o := CtSOwner[os];
  if o < 0 then Exit;
  ts := CtDScope[o];
  if (ts < 0) or (CtSKind[ts] <> cskTemplate) or (CtSOwner[ts] < 0) or (CtDPattern[CtSOwner[ts]] <> o) then Exit;
  tmpl := CtSOwner[ts];
  for i := 0 to CxtSpecN - 1 do
  begin
    if CxtSpecTmpl[i] <> tmpl then Continue;
    c := CxtSpecDecl[i];
    if (c < 0) or (CtDInner[c] < 0) or (CtDPattern[c] <> tmpl) then Continue;
    nm := CtLookupHere(CtDInner[c], CtDName[m]);
    if (nm < 0) or (CtDKind[nm] <> CtDKind[m]) then Continue;
    if (CtDInner[nm] >= 0) and (CtDInner[nm] <> CtDInner[m]) and (CtSFirst[CtDInner[nm]] >= 0) then Continue;
    CxtPushCtx(CxtParams(tmpl), CtDTArgs[c]);
    if (CtDInner[nm] < 0) or (CtDInner[nm] = CtDInner[m]) then CtDInner[nm] := CtScope(cskClass, CtDInner[c], nm);
    l := CtDBases[m];
    if l >= 0 then begin
      nl := CtList(CtListLen(l));
      for j := 0 to CtListLen(l) - 1 do begin
        b := CtListAt(l, j);
        CtListSet(nl, j, CtBase(CxtSubstType(CtBType[b]), CtBAccess[b], CtBVirtual[b]));
      end;
      CtDBases[nm] := nl;
    end;
    CxtCloneMembers(CtDInner[m], CtDInner[nm]);
    CtDFlags[nm] := CtDFlags[nm] or (CtDFlags[m] and cdfDefined);
    CxtPopCtx;
  end;
end;

{ CpAliasTypeHook: what alias specialization t denotes, -1 when t is not
  one or its arguments are not concrete. The outer substitution's failure
  state is not this one's }
function CxtAliasType(t: Integer): Integer;
var failed: Boolean; u: Integer;
begin
  Result := -1;
  u := CtUnqual(t);
  if (CtTKind[u] <> ctkSpecial) or (CtTList[u] < 0) or (CxtAliasOf(CtTDecl[u]) < 0) then Exit;
  { only an alias of a member type (`typename conditional<...>::type`, which
    no structural comparison sees through): an alias of a template-id
    compares as written, and substituting it here instantiates the class
    at parse time, too early (gcc's default_splay_tree<N>: its accessors'
    decltype failed and the cached instance had int members) }
  if CtTKind[CtUnqual(CtDType[CxtAliasOf(CtTDecl[u])])] <> ctkDependent then Exit;
  if CxtDependent(t) or CxtArgsDependent(CtTList[u]) then Exit;
  failed := CxtSubstFailed;
  CxtSubstFailed := False;
  Result := CxtSubstType(t);
  if CxtSubstFailed or (Result = t) then Result := -1;
  CxtSubstFailed := failed;
end;

{ CpAliasTargetHook: the template-id alias template-id t (concrete
  arguments) stands for, its arguments substituted: for a qualifier
  (`ilist<Node>::iterator`), which needs the instance anyway. -1 when t is
  no alias specialization or the target is no template-id }
function CxtAliasTarget(t: Integer): Integer;
var failed: Boolean; u: Integer;
begin
  Result := -1;
  u := CtUnqual(t);
  if (CtTKind[u] <> ctkSpecial) or (CtTList[u] < 0) or (CxtAliasOf(CtTDecl[u]) < 0) then Exit;
  { a template-id, or a member template-id of one (`using FixedSizeStorage
    = TO<C1, short>::FS<Ty...>;`, llvm's TrailingObjects) }
  if not ((CtTKind[CtUnqual(CtDType[CxtAliasOf(CtTDecl[u])])] = ctkSpecial) or
          ((CtTKind[CtUnqual(CtDType[CxtAliasOf(CtTDecl[u])])] = ctkDependent) and
           (CtTList[CtUnqual(CtDType[CxtAliasOf(CtTDecl[u])])] >= 0))) then Exit;
  if CxtDependent(t) or CxtArgsDependent(CtTList[u]) then Exit;
  failed := CxtSubstFailed;
  CxtSubstFailed := False;
  Result := CxtSubstType(t);
  if CxtSubstFailed or (Result = t) then Result := -1;
  CxtSubstFailed := failed;
end;

{ CpAliasIdHook: the template-id that alias template-id t names, its
  arguments substituted, dependent ones too (`DomTreeBase<BlockT>`, an
  alias of DominatorTreeBase<BlockT, false>): no class is instantiated, the
  result is a template-id itself. -1 when t is no such alias specialization }
function CxtAliasTemplateId(t: Integer): Integer;
var failed: Boolean; u, tg: Integer;
begin
  Result := -1;
  u := CtUnqual(t);
  if (CtTKind[u] <> ctkSpecial) or (CtTList[u] < 0) or (CxtAliasOf(CtTDecl[u]) < 0) then Exit;
  tg := CtDType[CxtAliasOf(CtTDecl[u])];
  if (tg < 0) or (CtTKind[CtUnqual(tg)] <> ctkSpecial) or (CxtAliasOf(CtTDecl[CtUnqual(tg)]) >= 0) then Exit;
  { dependent arguments only: concrete ones would instantiate the class at
    parse time (CxtAliasType) }
  if not CxtArgsDependent(CtTList[u]) then Exit;
  failed := CxtSubstFailed;
  CxtSubstFailed := False;
  CxtPushCtx(CxtParams(CtTDecl[u]), CtTList[u]);
  Result := CxtSubstType(tg);
  CxtPopCtx;
  if CxtSubstFailed or (Result = u) or (CtTKind[CtUnqual(Result)] <> ctkSpecial) then Result := -1
  else Result := CtTyCv(Result, CtTCv[t]);
  CxtSubstFailed := failed;
end;

{ CpAliasIsInstanceHook: does alias template-id t (`TimePoint<>`, an alias
  of time_point<system_clock, D>) name class instance cl? t's arguments,
  its defaults filled in, are put into the alias target's template-id
  arguments, which must equal cl's. The target itself is not instantiated
  (CxtAliasType's note: instantiating at parse time can be too early). }
function CxtAliasIsInstance(t, cl: Integer): Boolean;
var u, al, tgt, c, params, args, i, n, p, k: Integer; failed: Boolean;
begin
  Result := False;
  u := CtUnqual(t);
  if (CtTKind[u] <> ctkSpecial) or (CxtAliasOf(CtTDecl[u]) < 0) then Exit;
  al := CxtAliasOf(CtTDecl[u]);
  if CtDType[al] < 0 then Exit;
  tgt := CtUnqual(CtDType[al]);
  if (CtTKind[tgt] <> ctkSpecial) or (CtTList[tgt] < 0) then Exit;
  if CtTKind[CtUnqual(cl)] <> ctkClass then Exit;
  c := CtTDecl[CtUnqual(cl)];
  if (c < 0) or ((CtDFlags[c] and cdfInstantiated) = 0) or (CtDPattern[c] <> CtTDecl[tgt]) or
     (CtDTArgs[c] < 0) then Exit;
  params := CxtParams(CtTDecl[u]);
  n := CtListLen(params);
  if (CtTList[u] >= 0) and (CtListLen(CtTList[u]) > n) then Exit;
  failed := CxtSubstFailed;
  CxtSubstFailed := False;
  args := CtList(n);
  for i := 0 to n - 1 do
  begin
    p := CtListAt(params, i);
    if (CtDFlags[p] and cdfPack) <> 0 then begin CxtSubstFailed := failed; Exit; end;
    if (CtTList[u] >= 0) and (i < CtListLen(CtTList[u])) then
      CtListSet(args, i, CtListAt(CtTList[u], i))
    else if (CtDKind[p] = cdkTTypeParm) and (CxtTypeDefault(p) >= 0) then
    begin
      CxtPushCtx(params, args);
      k := CxtSubstType(CxtTypeDefault(p));
      CxtPopCtx;
      CtListSet(args, i, CtArg(1, k, -1, -1, 0));
    end
    else begin CxtSubstFailed := failed; Exit; end;
  end;
  if CxtArgsDependent(args) then begin CxtSubstFailed := failed; Exit; end;
  CxtPushCtx(params, args);
  k := CxtSubstArgs(CtTList[tgt]);
  CxtPopCtx;
  if CxtSubstFailed or (k < 0) then begin CxtSubstFailed := failed; Exit; end;
  CxtSubstFailed := failed;
  if CtListLen(k) > CtListLen(CtDTArgs[c]) then Exit;
  for i := 0 to CtListLen(k) - 1 do
    if not CpSameRedeclArg(CtListAt(k, i), CtListAt(CtDTArgs[c], i)) then Exit;
  Result := True;
end;

{ CpMemberAliasHook: typename Q<args>::name, args concrete, where name in
  Q's primary pattern is an alias of a template-id (`using OptVal =
  OptionValue<DataType>`): that template-id with Q's arguments put in.
  Nothing is instantiated (CxtAliasType's note), and a Q with explicit or
  partial specializations, which may declare the member otherwise, is
  left alone. -1 otherwise. }
function CxtMemberAliasType(t: Integer): Integer;
var u, q, tmpl, args, pat, m, at, params, k, c: Integer; failed: Boolean;
begin
  Result := -1;
  u := CtUnqual(t);
  if (u < 0) or (CtTKind[u] <> ctkDependent) or (CtTList[u] >= 0) or (CtTSub[u] < 0) then Exit;
  q := CtUnqual(CtTSub[u]);
  if CtTKind[q] = ctkSpecial then
  begin
    tmpl := CtTDecl[q];
    args := CtTList[q];
  end
  else if CtTKind[q] = ctkClass then
  begin
    c := CtTDecl[q];
    if (c < 0) or ((CtDFlags[c] and cdfInstantiated) = 0) then Exit;
    tmpl := CtDPattern[c];
    args := CtDTArgs[c];
  end
  else Exit;
  if (tmpl < 0) or (CtDKind[tmpl] <> cdkTemplate) or (args < 0) or CxtArgsDependent(args) then Exit;
  if CtDSpecFirst[CxtSpecSource(tmpl)] >= 0 then Exit;
  pat := CtDPattern[tmpl];
  if (pat < 0) or (CtDKind[pat] <> cdkClass) or (CtDInner[pat] < 0) then Exit;
  m := CtLookupHere(CtDInner[pat], CtTName[u]);
  if (m < 0) or (CtDKind[m] <> cdkTypedef) or (CtDType[m] < 0) then Exit;
  at := CtUnqual(CtDType[m]);
  if (CtTKind[at] <> ctkSpecial) or (CtTList[at] < 0) or (CtTCv[CtDType[m]] <> 0) then Exit;
  params := CxtParams(tmpl);
  if CtListLen(params) <> CtListLen(args) then Exit;
  failed := CxtSubstFailed;
  CxtSubstFailed := False;
  CxtPushCtx(params, args);
  k := CxtSubstArgs(CtTList[at]);
  CxtPopCtx;
  if not CxtSubstFailed and (k >= 0) and not CxtArgsDependent(k) then Result := CtTySpecial(CtTDecl[at], k);
  CxtSubstFailed := failed;
end;

procedure CxtInstallParserHooks;
begin
  CpMemberAliasHook := @CxtMemberAliasType;
  CpAliasIsInstanceHook := @CxtAliasIsInstance;
  CpAliasIdHook := @CxtAliasTemplateId;
  CpAliasTypeHook := @CxtAliasType;
  CpAliasTargetHook := @CxtAliasTarget;
  CpSpecScopeHook := @CxtSpecScope;
  CpFoundSpecScopeHook := @CxtFoundSpecScope;
  CpNestedDefHook := @CxtRefreshNestedClones;
end;

{ ---- function bodies ([temp.inst]) ----

  CxtInstantiateFunc(spec): Boolean
    gives spec its body: a function template specialization (CxtSpecialize;
    CtDPattern = the template), or a member function of a class template
    instance (CxtInstantiateClass; CtDPattern = the pattern member). The
    pattern's body is deep-copied under the template arguments:
    - every type (CtNType, CtNType2, the types in CtNTArgs) is substituted;
    - the parameter scope, block scopes and every decl in them are cloned,
      so names in the copy find the copies. The parameter scope's parent
      is spec's own scope: the instance class's, or the template's
      namespace or class. Each pack of function parameters `Ts... a`
      becomes a#0, a#1, ...;
    - a name for a non-type template parameter becomes a cnkIntLit of
      the argument's value;
    - `e...` in an argument or initializer list expands per element,
      `sizeof...(P)` becomes a literal, and a fold expression becomes its
      chain of binary operations;
    - a name with a dependent qualifier (CtNQual = -2) keeps its spelling,
      with CtNType2 substituted.
    Nothing is analysed: sema does that when it reaches spec. Sets
    CtDBody[spec] and CtDInner[spec] (the cloned parameter scope). False
    with CxtWhy when the pattern has no body (it is not defined, or its
    definition is not seen). An instance that already has a body is
    left alone. }

var
  CxiNodeMap, CxiScopeMap, CxiDeclMap: TCxtIntArr;
  CxiOldPS, CxiNewPS, CxiSpec: Integer;
  CxiPackName: array of AnsiString;
  CxiPackCount: array of Integer;
  CxiPackN: Integer;
  CxiCurScope: Integer;     { the pattern scope the walk is in, for name lookup }

{ the clone maps (old node, scope or decl -> its copy) are hash tables in
  an integer array: m[0] the entry count, then key, value pairs, key -1
  free, a power of two of them. Indexed directly by the old number, every
  clone began with an empty map and grew it to twice the unit's node count
  and filled that with -1: each friend, member or body cloned cost the
  whole unit again (json's json_pointer comparisons, a second or more
  each). Nothing is ever removed; an absent key reads -1 }
procedure CxiMapInit(var m: TCxtIntArr; cap: Integer);
var k: Integer;
begin
  SetLength(m, 1 + 2 * cap);
  m[0] := 0;
  for k := 0 to cap - 1 do m[1 + 2 * k] := -1;
end;

function CxiMapSlot(const m: TCxtIntArr; i: Integer): Integer;
var cap: Integer;
begin
  cap := (Length(m) - 1) div 2;
  Result := (i xor (i shr 9) xor (i shr 19)) and (cap - 1);
  while (m[1 + 2 * Result] <> -1) and (m[1 + 2 * Result] <> i) do Result := (Result + 1) and (cap - 1);
end;

procedure CxiMapPut(var m: TCxtIntArr; i, v: Integer);
var old: TCxtIntArr; k, h, cap: Integer;
begin
  if i < 0 then Exit;
  if Length(m) = 0 then CxiMapInit(m, 64);
  cap := (Length(m) - 1) div 2;
  if (m[0] + 1) * 2 > cap then
  begin
    old := m;
    m := nil;
    CxiMapInit(m, cap * 2);
    for k := 0 to cap - 1 do
      if old[1 + 2 * k] <> -1 then
      begin
        h := CxiMapSlot(m, old[1 + 2 * k]);
        m[1 + 2 * h] := old[1 + 2 * k];
        m[2 + 2 * h] := old[2 + 2 * k];
        m[0] := m[0] + 1;
      end;
  end;
  h := CxiMapSlot(m, i);
  if m[1 + 2 * h] = -1 then
  begin
    m[1 + 2 * h] := i;
    m[0] := m[0] + 1;
  end;
  m[2 + 2 * h] := v;
end;

function CxiMapAt(const m: TCxtIntArr; i: Integer): Integer;
var h: Integer;
begin
  Result := -1;
  if (i < 0) or (Length(m) = 0) then Exit;
  h := CxiMapSlot(m, i);
  if m[1 + 2 * h] = i then Result := m[2 + 2 * h];
end;

{ does scope s lie inside the pattern's parameter scope (or is it)? }
{ is the code being substituted written inside class template tm (its
  pattern, a partial specialization of it, or a member of either)? There
  tm's bare name is its injected class name }
function CxtInsidePattern(tm: Integer): Boolean;
var sc, k, o: Integer;
begin
  Result := False;
  sc := CxiCurScope;
  if sc < 0 then sc := CxtCtxScope;
  k := 0;
  while (sc >= 0) and (k < 128) do begin
    if (CtSKind[sc] = cskClass) and (CtSOwner[sc] >= 0) then begin
      o := CtSOwner[sc];
      if (CpTemplateOf(o) = tm) or ((CtDPattern[o] >= 0) and (CpTemplateOf(CtDPattern[o]) = tm)) then begin
        Result := True; Exit;
      end;
    end;
    sc := CtSParent[sc]; Inc(k);
  end;
end;

function CxiInside(s: Integer): Boolean;
begin
  Result := False;
  while s >= 0 do begin
    if s = CxiOldPS then begin Result := True; Exit; end;
    s := CtSParent[s];
  end;
end;

function CxiPackOf(const name: AnsiString): Integer;
var i: Integer;
begin
  Result := -1;
  for i := 0 to CxiPackN - 1 do
    if CxiPackName[i] = name then begin Result := CxiPackCount[i]; Exit; end;
end;

function CxiDecl(d: Integer): Integer; forward;

{ the length of the template parameter pack type t mentions, -1 for none }

function CxtTypePackLen(t: Integer): Integer;
var a, i: Integer;
begin
  Result := -1;
  if t < 0 then Exit;
  case CtTKind[t] of
    ctkTParam: begin
      a := CxtBound(CtTDecl[t]);
      if (a >= 0) and (CtAKind[a] = 4) then Result := CtListLen(CtAType[a]);
    end;
    ctkPtr, ctkLRef, ctkRRef, ctkArray: Result := CxtTypePackLen(CtTSub[t]);
    ctkMemPtr: begin
      Result := CxtTypePackLen(CtTSub[t]);
      if Result < 0 then Result := CxtTypePackLen(CtTSub2[t]);
    end;
    ctkFunc, ctkTrait: begin
      if CtTKind[t] = ctkFunc then Result := CxtTypePackLen(CtTSub[t]);
      for i := 0 to CtListLen(CtTList[t]) - 1 do
        if Result < 0 then Result := CxtTypePackLen(CtListAt(CtTList[t], i));
    end;
    ctkSpecial:
      for i := 0 to CtListLen(CtTList[t]) - 1 do begin
        a := CtListAt(CtTList[t], i);
        if (Result < 0) and (CtAKind[a] = 1) and (CtTKind[CtAType[a]] <> ctkPack) then
          Result := CxtTypePackLen(CtAType[a]);
        { a value argument's expression may name the pack
          (enable_if_t<bool(_Bn::value)>...) }
        if (Result < 0) and (CtAKind[a] = 2) and (CtANode[a] >= 0) then
          Result := CxiNodePackLen(CtANode[a]);
      end;
    ctkDependent: begin
      Result := CxtTypePackLen(CtTSub[t]);
      for i := 0 to CtListLen(CtTList[t]) - 1 do begin
        a := CtListAt(CtTList[t], i);
        if (Result < 0) and (CtAKind[a] = 1) and (CtTKind[CtAType[a]] <> ctkPack) then
          Result := CxtTypePackLen(CtAType[a]);
      end;
    end;
    { decltype(e)... expands over the pack e names: gcc recog.h's
      insn_gen_fn::operator() casts to rtx_insn *(*) (decltype ((void) args,
      NULL_RTX)...), one rtx parameter per argument. Uncounted, the
      expansion stayed one int parameter, the rtx arguments were cut to 32
      bits, and cc1 crashed in its first RTL move (gen_movsi) }
    ctkDecltype: Result := CxiNodePackLen(CtTN[t]);
  end;
end;

{ the template parameter decl a name in the pattern refers to, or -1 }
function CxiTParam(const name: AnsiString): Integer;
var d, sc: Integer;
begin
  Result := -1;
  { a base-specifier's arguments (`EB<I>...` over `int... I`; googletest's
    FlatTupleElemBase<FlatTuple<T...>, Idx>...) are looked up from the
    class (CxiBaseScope): CxiCurScope is then the global scope }
  sc := CxiBaseScope;
  if sc < 0 then sc := CxiCurScope;
  d := -1;
  if sc >= 0 then d := CtLookup(sc, name);
  if (d >= 0) and ((CtDKind[d] = cdkTValueParm) or (CtDKind[d] = cdkTTypeParm)) then Result := d;
  { an array bound copied while a class is instantiated
    (CxiBoundParams, CxtArrayBound): its nodes have no scope, and
    CxiCurScope is wherever the instantiation was asked for. Nothing
    found from there: the parameter of that name of the template being
    instantiated. SmallVectorStorage<pair<..>, N>'s `N * sizeof (T)`,
    cloned while std::pair's noexcept was evaluated, kept the name N
    (llvm Evaluator.cpp, Attributor.h) }
  if (d < 0) and (CxiBoundParams >= 0) then
    for sc := 0 to CtListLen(CxiBoundParams) - 1 do
      if CtDName[CtListAt(CxiBoundParams, sc)] = name then begin Result := CtListAt(CxiBoundParams, sc); Exit; end;
end;

{ the length of the pack expression n expands, -1 for none }
function CxiNodePackLen(n: Integer): Integer;
var k, p, a: Integer;
begin
  Result := -1;
  if n < 0 then Exit;
  if CtNKind[n] = cnkPackExpand then Exit;   { a nested expansion is its own }
  Result := CxtTypePackLen(CtNType[n]);
  if Result < 0 then Result := CxtTypePackLen(CtNType2[n]);
  if (Result < 0) and (CtNKind[n] = cnkName) and (CtNQual[n] = -1) then begin
    Result := CxiPackOf(CtNStr[n]);
    if Result < 0 then begin
      p := CxiTParam(CtNStr[n]);
      { outside a body (a template argument list), the context's own }
      if p < 0 then p := CxtValueParamNamed(CtNStr[n]);
      if p >= 0 then begin
        a := CxtBound(p);
        if (a >= 0) and (CtAKind[a] = 4) then Result := CtListLen(CtAType[a]);
      end;
    end;
  end;
  { a name's explicit template arguments: declval<_Args>()... }
  if (Result < 0) and (CtNTArgs[n] >= 0) then
    for k := 0 to CtListLen(CtNTArgs[n]) - 1 do begin
      a := CtListAt(CtNTArgs[n], k);
      if (Result < 0) and (CtAKind[a] = 1) and (CtAType[a] >= 0) and (CtTKind[CtAType[a]] <> ctkPack) then
        Result := CxtTypePackLen(CtAType[a]);
      { a value argument naming a value pack: std::thread's _Invoker,
        `std::__invoke(std::get<_Ind>(std::move(_M_t))...)` }
      if (Result < 0) and (CtAKind[a] = 2) and (CtANode[a] >= 0) then
        Result := CxiNodePackLen(CtANode[a]);
    end;
  if Result < 0 then Result := CxiNodePackLen(CtNA[n]);
  if Result < 0 then Result := CxiNodePackLen(CtNB[n]);
  if Result < 0 then Result := CxiNodePackLen(CtNC[n]);
  k := CtNKid[n];
  while (Result < 0) and (k >= 0) do begin
    Result := CxiNodePackLen(k);
    k := CtNNext[k];
  end;
end;

{ a clone of decl d into scope ns (the pattern's, d's scope already cloned) }
procedure CxiCloneDecl(d, ns: Integer);
var nd, j, n, t: Integer;
begin
  t := CtDType[d];
  { a function parameter pack: one parameter per element }
  if (CtDKind[d] = cdkParam) and (t >= 0) and (CtTKind[t] = ctkPack) then begin
    n := CxtTypePackLen(CtTSub[t]);
    if n >= 0 then begin
      if CxiPackN >= Length(CxiPackName) then begin
        SetLength(CxiPackName, CxiPackN * 2 + 8); SetLength(CxiPackCount, CxiPackN * 2 + 8);
      end;
      CxiPackName[CxiPackN] := CtDName[d]; CxiPackCount[CxiPackN] := n; CxiPackN := CxiPackN + 1;
      for j := 0 to n - 1 do begin
        CxtPackIdx := j;
        nd := CtDecl(cdkParam, ns, CtDName[d] + '__pk' + CtIntS(j), CtDTok[d]);
        CtDType[nd] := CxtSubstType(CtTSub[t]);
        CtDFlags[nd] := CtDFlags[d];
        CxtPackIdx := -1;
        if j = 0 then CxiMapPut(CxiDeclMap, d, nd);
      end;
      Exit;
    end;
  end;
  nd := CtDecl(CtDKind[d], ns, CtDName[d], CtDTok[d]);
  CxiMapPut(CxiDeclMap, d, nd);
  CtDFlags[nd] := CtDFlags[d];
  { a template parameter keeps its depth and index: deduction finds a
    parameter's slot by them (CxtSlot), and the types written in the clone
    still name the pattern's parameter. A generic lambda in a template
    body got a clone of its invented `auto:1` at depth 0, its operator()
    type kept the depth-1 original, and every call of it failed (`could
    not deduce auto:1`; variant's visitors) }
  CtDDepth[nd] := CtDDepth[d];
  CtDIndex[nd] := CtDIndex[d];
  CtDType[nd] := CxtSubstType(t);
  CtDAccess[nd] := CtDAccess[d];
  CtDIVal[nd] := CtDIVal[d]; CtDAlign[nd] := CtDAlign[d]; CtDAlignReq[nd] := CtDAlignReq[d];
  { a local's alignas operand under the instance's arguments, as a
    member's (CxtFoldAlignReq): `alignas (XTy) uint8_t W[sizeof (X)];`
    with `using XTy = decltype (X);` in a generic lambda kept the
    pattern's XTy, "the size of an incomplete or unsized type" (llvm
    InstrProfReader.cpp's BitVector::apply lambda) }
  CxtFoldAlignReq(d, nd);
  CtDAbiTags[nd] := CtDAbiTags[d]; CtDDisc[nd] := CtDDisc[d]; CtDSeq[nd] := CtDSeq[d];
  CtDPattern[nd] := CtDPattern[d];
  { a template declared in the body being cloned (a generic lambda's
    operator()) has its pattern cloned too: kept, the operator() of
    `[&] (auto x) { return Ty::v () + x; }` in an instance of f<A> was
    instantiated from the pattern's body, which still named Ty ("a
    dependent name outside a template instantiation"; llvm TableGen's
    PredicateListMatcher::contains<Ty>, isa<Ty> (P.get ())) }
  if (CtDKind[d] = cdkTemplate) and (CtDPattern[d] >= 0) then CtDPattern[nd] := CxiDecl(CtDPattern[d]);
  if CtDTArgs[d] >= 0 then CtDTArgs[nd] := CxtSubstArgs(CtDTArgs[d]);
  if CtDBases[d] >= 0 then begin
    n := CtList(CtListLen(CtDBases[d]));
    for j := 0 to CtListLen(CtDBases[d]) - 1 do begin
      t := CtListAt(CtDBases[d], j);
      CtListSet(n, j, CtBase(CxtSubstType(CtBType[t]), CtBAccess[t], CtBVirtual[t]));
    end;
    CtDBases[nd] := n;
  end;
  case CtDKind[d] of
    cdkUsing, cdkLabel: if CtDTarget[d] >= 0 then CtDTarget[nd] := CxiDecl(CtDTarget[d]);
    cdkField: if CtDTarget[d] >= 0 then CtDTarget[nd] := CxiNode(CtDTarget[d]);
  else
    CtDTarget[nd] := CtDTarget[d];
  end;
  if CtDLambdaCtx[d] >= 0 then CtDLambdaCtx[nd] := CxiDecl(CtDLambdaCtx[d]);
  if CtDInner[d] >= 0 then CtDInner[nd] := CxiScope(CtDInner[d]);
  if CtDBody[d] >= 0 then CtDBody[nd] := CxiNode(CtDBody[d]);
end;

{ the clone of pattern scope s, made with all its decls on first use; s
  itself when it lies outside the pattern }
function CxiScope(s: Integer): Integer;
var m, owner: Integer;
begin
  Result := s;
  if s < 0 then Exit;
  if s = CxiOldPS then begin Result := CxiNewPS; Exit; end;
  Result := CxiMapAt(CxiScopeMap, s);
  if Result >= 0 then Exit;
  if not CxiInside(s) then begin Result := s; Exit; end;
  owner := CtSOwner[s];
  Result := CtScope(CtSKind[s], CxiScope(CtSParent[s]), -1);
  CxiMapPut(CxiScopeMap, s, Result);
  if owner >= 0 then CtSOwner[Result] := CxiDecl(owner);
  CtSUsing[Result] := CtSUsing[s];
  m := CtSFirst[s];
  while m >= 0 do begin
    if CxiMapAt(CxiDeclMap, m) < 0 then CxiCloneDecl(m, Result);
    m := CtDNextInScope[m];
  end;
end;

function CxiCurMapped: Integer;
begin
  Result := CxiScope(CxiCurScope);
end;

{ decltype(e) outside a body instantiation (a class instance's decltype
  base): e cloned under the context with fresh maps, its type from sema;
  the instantiation state of any body in progress is kept aside. -1 when
  it can't be resolved. }
function CxiDecltypeIsolated0(node: Integer): Integer; forward;
function CxeCloningMember(d: Integer): Integer; forward;

{ guarded: a decltype whose evaluation comes back to itself (an instance
  needing its own member's type) is left for later, not recursed into }
function CxiDecltypeIsolated(node: Integer): Integer;
var i: Integer; key: AnsiString;
begin
  Result := -1;
  { only under known arguments: an instance made inside another pattern
    (__or_<_Bn...>) has its parameters for arguments, and its decltype
    would expand a pack into itself }
  if (CxtCtxN > 0) and (CxtCtxArgs[CxtCtxN - 1] >= 0) and CxtArgsDependentSoFar(CxtCtxArgs[CxtCtxN - 1]) then Exit;
  { coming back to itself is the same node under the same arguments: the
    same node under others is a nested use (std::declval's
    decltype(__declval<_Tp>(0)) for __is_allocator's _Alloc&, nine
    contexts inside another declval: refused, __is_allocator<allocator
    <char>> chose its primary and std::string (n, c) had no viable
    constructor; LLVM's YAMLParser) }
  key := '';
  if (CxtCtxN > 0) and (CxtCtxArgs[CxtCtxN - 1] >= 0) then key := CxtArgsKeyS(CxtCtxArgs[CxtCtxN - 1]);
  for i := 0 to CxiDtActiveN - 1 do
    if (CxiDtActive[i] = node) and (CxiDtActiveKey[i] = key) then Exit;
  { nested through clones, whose node ids differ. Twelve was too few:
    nlohmann's basic_json conversion operator probes get<V>, whose
    has_from_json reaches from_json's is_constructible_array_type and
    std::string's constructors, and std::declval<std::string &> first met
    twelve decltypes deep kept an unresolved return type for good: every
    later `declval<S &> ().append (...)` failed and concat_into had no
    viable candidate (json::parse, dump of an object) }
  if CxiDtActiveN >= 48 then Exit;
  if CxiDtActiveN >= Length(CxiDtActive) then begin SetLength(CxiDtActive, 64); SetLength(CxiDtActiveKey, 64); end;
  CxiDtActive[CxiDtActiveN] := node; CxiDtActiveKey[CxiDtActiveN] := key; CxiDtActiveN := CxiDtActiveN + 1;
  { the deduction in progress too: the operand's calls deduce (declval
    <const T &> ()) in the same slots. A partial specialization's
    `bc<is_arithmetic<decltype (format_as (declval<const T &> ()))>::
    value>` was substituted while its T was being deduced, T came back
    as declval's const T &, and the specialization never matched: fmt's
    use_format_as was false, an enum with format_as took the custom path
    (printf-test, printf_context's arg (name): no viable function) }
  CxtDedPush;
  Result := CxiDecltypeIsolated0(node);
  CxtDedPop;
  CxiDtActiveN := CxiDtActiveN - 1;
end;

{ the scope a decltype in an instance's member signature looks names up
  in: the class instance being cloned (CxtCloningCls), not its pattern,
  when s is the pattern's class scope. fmt scan.h's `auto begin () const
  -> decltype (range_.begin ())` in scan_data<Range, T...> found the
  pattern's range_, of type Range: "member access on a non-class (Range
  const)" (scan-test) }
function CxiCloningInner(s: Integer): Integer;
var own, k, inst, pat: Integer;
begin
  Result := s;
  if (s < 0) or (CtSKind[s] <> cskClass) then Exit;
  own := CtSOwner[s];
  if (own < 0) or ((CtDFlags[own] and cdfInstantiated) <> 0) then Exit;
  for k := CxtCloningN - 1 downto 0 do begin
    inst := CxtCloningCls[k];
    if inst < 0 then Continue;
    pat := CtDPattern[inst];
    if (pat >= 0) and (CtDKind[pat] = cdkTemplate) then pat := CtDPattern[pat];
    if (pat = own) and (CtDInner[inst] >= 0) then begin Result := CtDInner[inst]; Exit; end;
  end;
end;

{ expression node cloned under the context as an operand of its own, not as
  a part of a body being instantiated: with that body's pattern scope still
  set, `bool B = noexcept (...)` cloned the body around it, without end }
function CxiOperandIsolated(node: Integer): Integer;
var sNode, sScope, sDecl: TCxtIntArr; sOld, sNew, sSpec, sPackN, sCur, sBase: Integer;
    sPackName: array of AnsiString; sPackCount: array of Integer;
begin
  sNode := CxiNodeMap; sScope := CxiScopeMap; sDecl := CxiDeclMap;
  sOld := CxiOldPS; sNew := CxiNewPS; sSpec := CxiSpec; sPackN := CxiPackN; sCur := CxiCurScope;
  sBase := CxiBaseScope;
  sPackName := Copy(CxiPackName, 0, Length(CxiPackName));
  sPackCount := Copy(CxiPackCount, 0, Length(CxiPackCount));
  CxiNodeMap := nil; CxiScopeMap := nil; CxiDeclMap := nil;
  CxiOldPS := -1; CxiNewPS := -1; CxiSpec := -1; CxiPackN := 0;
  CxiCurScope := CxiBaseScope; CxiBaseScope := -1;
  Result := CxiNode(node);
  CxiNodeMap := sNode; CxiScopeMap := sScope; CxiDeclMap := sDecl;
  CxiOldPS := sOld; CxiNewPS := sNew; CxiSpec := sSpec; CxiPackN := sPackN; CxiCurScope := sCur;
  CxiBaseScope := sBase;
  CxiPackName := sPackName; CxiPackCount := sPackCount;
end;

function CxiDecltypeIsolated0(node: Integer): Integer;
var sNode, sScope, sDecl: TCxtIntArr; sOld, sNew, sSpec, sPackN, sCur, sIdx, sBase, a, ps, m: Integer; sFail, sSub: Boolean;
    sPackName: array of AnsiString; sPackCount: array of Integer;
begin
  sNode := CxiNodeMap; sScope := CxiScopeMap; sDecl := CxiDeclMap;
  sOld := CxiOldPS; sNew := CxiNewPS; sSpec := CxiSpec; sPackN := CxiPackN; sCur := CxiCurScope;
  sIdx := CxtPackIdx; sBase := CxiBaseScope;
  sPackName := Copy(CxiPackName, 0, Length(CxiPackName));
  sPackCount := Copy(CxiPackCount, 0, Length(CxiPackCount));
  CxiNodeMap := nil; CxiScopeMap := nil; CxiDeclMap := nil;
  { the pack index stays: `zi<decltype (f<N> ())...>` substitutes N per
    element of the expansion it is in (an inner `...` in the operand sets
    its own, CxiChain). Reset, every element was f<N> () of the whole pack
    and the types were wrong: LLVM's ZippyIteratorTuple, ItType<decltype
    (adl_begin (std::get<Ns> (...)))...>, so zip's iterators had no != }
  CxiOldPS := -1; CxiNewPS := -1; CxiSpec := -1; CxiPackN := 0;
  CxiCurScope := CxiBaseScope;
  CxiBaseScope := -1;
  { a function template's trailing return type (decltype(mk(it))): its
    parameters typed under the arguments, as the body would see them }
  ps := -1;
  if (CxiCurScope >= 0) and (CtSKind[CxiCurScope] = cskFunc) then begin
    CxiOldPS := CxiCurScope;
    CxiNewPS := CtScope(cskFunc, CtSParent[CxiCurScope], -1);
    CtSOwner[CxiNewPS] := CtSOwner[CxiCurScope];
    m := CtSFirst[CxiCurScope];
    while m >= 0 do begin
      if CxiMapAt(CxiDeclMap, m) < 0 then CxiCloneDecl(m, CxiNewPS);
      m := CtDNextInScope[m];
    end;
    ps := CxiNewPS;
  end;
  a := CxiNode(node);
  sFail := CxtProbeFailed; CxtProbeFailed := False;
  { a failure already met in the same substitution stays one: analysing
    this operand instantiates and deduces, which clear the flag for their
    own use. is_same<decltype (c.data ()), decltype (c.size ())> with no
    data () kept only the second's success, and llvm ArrayRef's
    constructor template from a container stayed viable for cl::list }
  sSub := CxtSubstFailed;
  CxtProbe := CxtProbe + 1;
  if ps >= 0 then Result := CxtDecltypeOf(a, ps)
  else Result := CxtDecltypeOf(a, CxiCurScope);
  CxtProbe := CxtProbe - 1;
  if CxtProbeFailed then begin Result := -1; CxtSubstFailed := True; end;
  if sSub then CxtSubstFailed := True;
  CxtProbeFailed := sFail;
  CxiNodeMap := sNode; CxiScopeMap := sScope; CxiDeclMap := sDecl;
  CxiOldPS := sOld; CxiNewPS := sNew; CxiSpec := sSpec; CxiPackN := sPackN; CxiCurScope := sCur;
  CxtPackIdx := sIdx; CxiBaseScope := sBase;
  CxiPackName := sPackName; CxiPackCount := sPackCount;
end;

function CxiDecl(d: Integer): Integer;
begin
  Result := d;
  if d < 0 then Exit;
  if (CtDScope[d] < 0) or not CxiInside(CtDScope[d]) then Exit;
  Result := CxiMapAt(CxiDeclMap, d);
  if Result >= 0 then Exit;
  CxiScope(CtDScope[d]);
  Result := CxiMapAt(CxiDeclMap, d);
  if Result < 0 then begin CxiCloneDecl(d, CxiScope(CtDScope[d])); Result := CxiMapAt(CxiDeclMap, d); end;
end;

{ does expression n name a variable of the body being cloned, or a name
  not resolved yet, which could be one }
function CxiNamesLocal(n, depth: Integer): Boolean;
var k, d: Integer;
begin
  Result := False;
  if (n < 0) or (depth > 64) then Exit;
  if (CtNKind[n] = cnkName) and (CtNQual[n] = -1) then begin
    d := CtNDecl[n];
    if (d < 0) and (CtNScope[n] >= 0) then d := CtLookup(CtNScope[n], CtNStr[n]);
    { an operand (`end + 3`) has neither yet: it may be one, and sema
      resolves the clone from the instance's scope }
    if (d < 0) and (CtNScope[n] < 0) then begin Result := True; Exit; end;
    if (d >= 0) and (CtDKind[d] = cdkVar) and (CtDScope[d] >= 0) and CxiInside(CtDScope[d]) then begin Result := True; Exit; end;
  end;
  if CxiNamesLocal(CtNA[n], depth + 1) or CxiNamesLocal(CtNB[n], depth + 1) or CxiNamesLocal(CtNC[n], depth + 1) then begin Result := True; Exit; end;
  k := CtNKid[n];
  while k >= 0 do begin
    if CxiNamesLocal(k, depth + 1) then begin Result := True; Exit; end;
    k := CtNNext[k];
  end;
end;

{ CxtSubstType's view of CxiDecl: a class declared inside the pattern
  body maps to its clone }
function CxiLocalClass(d: Integer): Integer;
begin
  Result := d;
  if (d < 0) or (CtDScope[d] < 0) or (CxiOldPS < 0) or not CxiInside(CtDScope[d]) then Exit;
  Result := CxiDecl(d);
end;

function CxiChain(first: Integer): Integer; forward;

{ a binary node op(a, b) as the parser builds it }
function CxiBin(const op: AnsiString; a, b, tok: Integer): Integer;
begin
  if op = ',' then Result := CtNode(cnkComma, tok)
  else if (op <> '==') and (op <> '<=') and (op <> '>=') and (op <> '!=') and (Length(op) >= 1) and
          (op[Length(op)] = '=') then Result := CtNode(cnkAssign, tok)
  else Result := CtNode(cnkBinary, tok);
  CtNOp[Result] := op; CtNA[Result] := a; CtNB[Result] := b;
end;

function CxiNodeList(l: Integer): Integer;
var i: Integer;
begin
  Result := l;
  if l < 0 then Exit;
  Result := CtList(CtListLen(l));
  for i := 0 to CtListLen(l) - 1 do CtListSet(Result, i, CxiNode(CtListAt(l, i)));
end;

function CxiNode0(n: Integer): Integer; forward;

{ a clone of a typeof operand stays one }
function CxiNode(n: Integer): Integer;
begin
  Result := CxiNode0(n);
  if CtIsTypeofOperand(n) then CtMarkTypeof(Result);
end;

{ does expression n hold a call (or an operator that could be one)? An
  if constexpr condition folded while its body is cloned must not: its
  calls are not resolved yet, and the evaluator would take the first
  overload of the name (vector's `if constexpr (_S_use_relocate ())`
  took the wrong branch and push_back lost an element) }
{ n cloned with clone maps of its own (none shared with a body clone) }
function CxiNodeFresh(n: Integer): Integer;
var sNode, sScope, sDecl: TCxtIntArr;
begin
  sNode := CxiNodeMap; sScope := CxiScopeMap; sDecl := CxiDeclMap;
  CxiNodeMap := nil; CxiScopeMap := nil; CxiDeclMap := nil;
  Result := CxiNode(n);
  CxiNodeMap := sNode; CxiScopeMap := sScope; CxiDeclMap := sDecl;
end;

function CxiHasCall(n, depth: Integer): Boolean;
var k: Integer;
begin
  Result := False;
  if (n < 0) or (depth > 64) then Exit;
  if (CtNKind[n] = cnkCall) or (CtNKind[n] = cnkNew) then begin Result := True; Exit; end;
  { a constexpr local named: its initializer (`constexpr bool b = f ();`) }
  if (CtNKind[n] = cnkName) and (CtNDecl[n] >= 0) and (CtDKind[CtNDecl[n]] = cdkVar) and
     (CtDBody[CtNDecl[n]] >= 0) and CxiHasCall(CtDBody[CtNDecl[n]], depth + 1) then begin Result := True; Exit; end;
  if CxiHasCall(CtNA[n], depth + 1) or CxiHasCall(CtNB[n], depth + 1) or CxiHasCall(CtNC[n], depth + 1) then begin Result := True; Exit; end;
  k := CtNKid[n];
  while k >= 0 do begin
    if CxiHasCall(k, depth + 1) then begin Result := True; Exit; end;
    k := CtNNext[k];
  end;
end;

function CxiNode0(n: Integer): Integer;
var r, p, a, cnt, j, saved, e, q: Integer; name, sw: AnsiString; sf, ok: Boolean; cv: Int64;
begin
  Result := n;
  if n < 0 then Exit;
  if CxtPackIdx < 0 then begin
    Result := CxiMapAt(CxiNodeMap, n);
    if Result >= 0 then Exit;
  end;
  saved := CxiCurScope;
  if CtNScope[n] >= 0 then CxiCurScope := CtNScope[n];
  { a non-type template parameter, or an element of a pack of them }
  if (CtNKind[n] = cnkName) and (CtNQual[n] = -1) and (CtNTArgs[n] < 0) and (CxiPackOf(CtNStr[n]) < 0) then begin
    p := CxiTParam(CtNStr[n]);
    if (p >= 0) and (CtDKind[p] = cdkTValueParm) then begin
      a := CxtBound(p);
      if (a >= 0) and (CtAKind[a] = 4) and (CxtPackIdx >= 0) and (CxtPackIdx < CtListLen(CtAType[a])) then
        a := CtListAt(CtAType[a], CxtPackIdx);
      if CxtIsEntityArg(a) then begin
        { the function (or &variable) the argument names }
        Result := CtNode(cnkName, CtNTok[n]);
        CtNStr[Result] := CtDName[CtADecl[a]];
        CtNQual[Result] := CtDScope[CtADecl[a]];
        { that one function, not its overload set looked up again (the
          const overload of `&Module::functions` came first) }
        CtNList[Result] := CtListFrom([CtADecl[a]], 1);
        { a variable, and a non-static member function (a pointer to
          member, `template <T *(T::*Next) () const>`): its address }
        { a reference parameter (`template <const Sem &S>`) names the
          variable itself }
        q := CxtSubstType(CtDType[p]);
        if ((CtDKind[CtADecl[a]] = cdkVar) and not ((q >= 0) and (CtTKind[CtUnqual(q)] in [ctkLRef, ctkRRef]))) or
           (CtDKind[CtADecl[a]] = cdkField) or
           ((CtDKind[CtADecl[a]] = cdkFunc) and (CtDScope[CtADecl[a]] >= 0) and
            (CtSKind[CtDScope[CtADecl[a]]] = cskClass) and ((CtDFlags[CtADecl[a]] and cdfStatic) = 0)) then begin
          q := CtNode(cnkUnary, CtNTok[n]);
          CtNOp[q] := '&'; CtNA[q] := Result; Result := q;
        end;
        CxiCurScope := saved;
        if CxtPackIdx < 0 then CxiMapPut(CxiNodeMap, n, Result);
        Exit;
      end;
      if (a >= 0) and (CtAKind[a] = 2) then begin
        Result := CtNode(cnkIntLit, CtNTok[n]);
        CtNIVal[Result] := CtAVal[a];
        if (CtANode[a] >= 0) and (CtNKind[CtANode[a]] in [cnkIntLit, cnkBoolLit, cnkCharLit]) then CtNIVal[Result] := CtNIVal[CtANode[a]];   { as CxtArgLiteral: a literal is its own value }
        CtNType[Result] := CxtSubstType(CtDType[p]);
        if (CtNType[Result] >= 0) and (CtTKind[CtNType[Result]] = ctkPack) then
          CtNType[Result] := CxtSubstType(CtTSub[CtNType[Result]]);
        { `template <auto A>`: the argument's type ([temp.param]/4,
          deduced from it). It stayed `auto`, and llvm's
          `alignTo<alignof (NextTy)> (SizeSoFar)`, `(Value + A - 1)`, had
          invalid operands (TrailingObjects.h) }
        if (CtNType[Result] >= 0) and (CtTKind[CtUnqual(CtNType[Result])] = ctkAuto) then
          CtNType[Result] := CxtAutoArgType(a);
        { a parameter type spelled through a typedef of decltype: doctest's
          own `namespace std { typedef decltype (sizeof (void *)) size_t; }`
          made every `template <std::size_t N>` value a decltype operand,
          and json's put_literal `N - 1` had invalid operands (every
          nlohmann json unit). Resolved as sema resolves the typedef }
        if (CtNType[Result] >= 0) and (CtTKind[CtUnqual(CtNType[Result])] = ctkDecltype) and
           Assigned(CxtResolveHook) and (CxtResolveHook(CtUnqual(CtNType[Result])) >= 0) then
          CtNType[Result] := CxtResolveHook(CtUnqual(CtNType[Result]));
        CxiCurScope := saved;
        if CxtPackIdx < 0 then CxiMapPut(CxiNodeMap, n, Result);
        Exit;
      end;
    end;
  end;
  { sizeof...(P) }
  if CtNKind[n] = cnkSizeofPack then begin
    cnt := CxiPackOf(CtNStr[n]);
    if cnt < 0 then begin
      p := CxiTParam(CtNStr[n]);
      if p >= 0 then begin
        a := CxtBound(p);
        if (a >= 0) and (CtAKind[a] = 4) then cnt := CtListLen(CtAType[a]);
      end;
    end;
    { a template template parameter pack (`sizeof... (Ops)`), which
      CxiTParam does not name }
    if cnt < 0 then cnt := CxtPackLenNamed(CtNStr[n]);
    if cnt >= 0 then begin
      Result := CtNode(cnkIntLit, CtNTok[n]);
      CtNIVal[Result] := cnt; CtNType[Result] := CtTBuiltin[ctbULong];
      CxiCurScope := saved;
      Exit;
    end;
  end;
  { a fold expression: its chain of binary operations }
  if CtNKind[n] = cnkFold then begin
    { ( I op ... op E ): the parser keeps the source order, so the pack is B }
    if (CtNIVal[n] <> 1) and (CtNB[n] >= 0) and (CxiNodePackLen(CtNA[n]) < 0) then begin
      cnt := CxiNodePackLen(CtNB[n]);
      if cnt >= 0 then begin
        Result := CxiNode(CtNA[n]);
        for j := 0 to cnt - 1 do begin
          CxtPackIdx := j; e := CxiNode(CtNB[n]); CxtPackIdx := -1;
          Result := CxiBin(CtNOp[n], Result, e, CtNTok[n]);
        end;
        CxiCurScope := saved;
        Exit;
      end;
    end;
    cnt := CxiNodePackLen(CtNA[n]);
    if cnt >= 0 then begin
      Result := -1;
      if CtNIVal[n] = 1 then begin
        { (... op E) / (I op ... op E): left to right }
        if CtNB[n] >= 0 then Result := CxiNode(CtNB[n]);
        for j := 0 to cnt - 1 do begin
          CxtPackIdx := j; e := CxiNode(CtNA[n]); CxtPackIdx := -1;
          if Result < 0 then Result := e else Result := CxiBin(CtNOp[n], Result, e, CtNTok[n]);
        end;
      end else begin
        { (E op ...) / (E op ... op I): right to left }
        if CtNB[n] >= 0 then Result := CxiNode(CtNB[n]);
        for j := cnt - 1 downto 0 do begin
          CxtPackIdx := j; e := CxiNode(CtNA[n]); CxtPackIdx := -1;
          if Result < 0 then Result := e else Result := CxiBin(CtNOp[n], e, Result, CtNTok[n]);
        end;
      end;
      if Result < 0 then begin
        { an empty pack: && is true, || false, `,` void() }
        if CtNOp[n] = '&&' then begin Result := CtNode(cnkBoolLit, CtNTok[n]); CtNIVal[Result] := 1; end
        else if CtNOp[n] = '||' then begin Result := CtNode(cnkBoolLit, CtNTok[n]); CtNIVal[Result] := 0; end
        else begin
          Result := CtNode(cnkCast, CtNTok[n]); CtNIVal[Result] := 5;
          CtNType[Result] := CtTBuiltin[ctbVoid];
        end;
      end;
      CxiCurScope := saved;
      Exit;
    end;
  end;
  r := CtNode(CtNKind[n], CtNTok[n]);
  if CxtPackIdx < 0 then CxiMapPut(CxiNodeMap, n, r);
  Result := r;
  CtNIVal[r] := CtNIVal[n]; CtNFVal[r] := CtNFVal[n];
  CtNStr[r] := CtNStr[n]; CtNOp[r] := CtNOp[n]; CtNCat[r] := CtNCat[n];
  name := CtNStr[n];
  { an element of a pack of function parameters }
  if (CtNKind[n] = cnkName) and (CtNQual[n] = -1) and (CxtPackIdx >= 0) and (CxiPackOf(name) >= 0) then
    CtNStr[r] := name + '__pk' + CtIntS(CxtPackIdx);
  CtNType[r] := CxtSubstType(CtNType[n]);
  CtNType2[r] := CxtSubstType(CtNType2[n]);
  if CtNTArgs[n] >= 0 then CtNTArgs[r] := CxtSubstArgs(CtNTArgs[n]);
  { CtNQual: -1 none, -2 dependent (CtNType2), else the qualifying scope }
  if CtNQual[n] >= 0 then CtNQual[r] := CxiScope(CtNQual[n]) else CtNQual[r] := CtNQual[n];
  { a qualifier naming the class template's pattern through its injected
    name (`call_summary::symtab_removal` in call_summary<T *>, gcc
    symbol-summary.h), or a class nested in it
    (`obj::get_data (block)` in base_pool_allocator<T>::allocate, gcc
    alloc-pool.h): the instance's nested class, as CxtSubstType maps the
    type. The pattern's member was called, undefined at link. }
  if (CtNQual[r] >= 0) and (CtNQual[r] = CtNQual[n]) and (CtSKind[CtNQual[r]] = cskClass) and
     (CtSOwner[CtNQual[r]] >= 0) and (CxtNIDepth = 0) then begin
    Inc(CxtNIDepth);
    q := CxtPatternInstance(CtSOwner[CtNQual[r]]);
    Dec(CxtNIDepth);
    if (q >= 0) and (CtDInner[q] >= 0) then CtNQual[r] := CtDInner[q];
  end;
  { ... and a scoped enum of it: `S::E::cls` in a member of C<T>, E an enum of
    its nested struct S, was the pattern's E, and no argument for the
    instance's (std::regex's _BracketState::_Type::_Class) }
  if (CtNQual[r] >= 0) and (CtNQual[r] = CtNQual[n]) and (CtSKind[CtNQual[r]] = cskEnum) and
     (CtSOwner[CtNQual[r]] >= 0) and (CxtNIDepth = 0) then begin
    q := CxtNestedInstance(CtSOwner[CtNQual[r]]);
    if (q >= 0) and (CtDInner[q] >= 0) then begin
      CtNQual[r] := CtDInner[q];
      { bound at parse time: the enumerator of that name }
      if (CtNDecl[r] >= 0) and (CtNDecl[r] = CtNDecl[n]) and (CtDKind[CtNDecl[r]] = cdkEnumerator) then
        CtNDecl[r] := CxtMemberDecl(q, CtDName[CtNDecl[n]]);
    end;
  end;
  { a dependent qualifier that substitution made a class or an enum
    (nt<T>::d with T = int): the name is looked up in it. A class
    template's specialization too, as its instance: S::f (1) with S =
    t0<int> stayed unresolved, so decltype (S::f (1)) in an alias template
    was never a type (nlohmann/json's is_detected<to_json_function,
    adl_serializer<T>, ...> was false, and `json j = 5;` had no viable
    constructor) }
  if (CtNQual[r] = -2) and (CtNType2[r] >= 0) and not CxtDependent(CtNType2[r]) then begin
    q := CtUnqual(CtNType2[r]);
    if (CtTKind[q] = ctkSpecial) and (CxtClassOf(q) >= 0) then q := CtTyClass(CxtClassOf(q));
    if ((CtTKind[q] = ctkClass) or (CtTKind[q] = ctkEnum)) and (CtDInner[CtTDecl[q]] >= 0) then
      CtNQual[r] := CtDInner[CtTDecl[q]];
  end;
  if CtNScope[n] >= 0 then CtNScope[r] := CxiScope(CtNScope[n]);
  if CtNDecl[n] >= 0 then CtNDecl[r] := CxiDecl(CtNDecl[n]);
  { in a decltype of an instance's member signature, a name bound to the
    pattern class's member is the instance's (CxiCloningInner) }
  if (CtNDecl[r] >= 0) and (CxiDtActiveN > 0) and (CxtCloningN > 0) then CtNDecl[r] := CxeCloningMember(CtNDecl[r]);
  case CtNKind[n] of
    cnkTypeTrait: if CtNList[n] >= 0 then CtNList[r] := CxtSubstList(CtNList[n]);
    { a node: the mem-initializers (a cnkCompound of cnkMemInit), new's
      placement call, range-for's declaration }
    cnkNew, cnkCompound, cnkRangeFor: CtNList[r] := CxiNode(CtNList[n]);
  else
    CtNList[r] := CtNList[n];
  end;
  CtNA[r] := CxiNode(CtNA[n]);
  { if constexpr ([stmt.if]/2, [temp.inst]/10): the discarded branch of an
    instantiated body is not instantiated, so not substituted either. It
    was, and a substitution failure in it failed the whole body: std::variant's
    copy-assignment visitor for the valueless index, whose other branch
    has `using _Tj = typename _Nth_type<__j, _Types...>::type;` with
    __j = variant_npos, so __invoke_result had no type and `w = v` found
    no viable __invoke. Only a condition that folds now, holds no call
    (CxiHasCall), and has no init-statement (cloned after the condition) }
  if (CtNKind[n] = cnkIf) and (CtNIVal[n] = 1) and (CtNKid[n] < 0) and (CxiInBody > 0) and
     (CtNA[r] >= 0) and Assigned(CxtArgEval) and not CxiHasCall(CtNA[n], 0) then begin
    sf := CxtSubstFailed; sw := CxtWhy;
    ok := CxtArgEval(CtNA[r], cv);
    CxtSubstFailed := sf; CxtWhy := sw;
    if ok then begin
      if cv <> 0 then begin CtNB[r] := CxiNode(CtNB[n]); CtNC[r] := -1; end
      else begin CtNB[r] := -1; CtNC[r] := CxiNode(CtNC[n]); end;
      CxiCurScope := saved;
      Exit;
    end;
  end;
  CtNB[r] := CxiNode(CtNB[n]);
  CtNC[r] := CxiNode(CtNC[n]);
  CtNKid[r] := CxiChain(CtNKid[n]);
  CxiCurScope := saved;
end;

{ a kid chain; an element `e...` expands to one clone per pack element }
function CxiChain(first: Integer): Integer;
var k, cnt, j, c, last, i, n, outer: Integer; items: array of Integer;
begin
  n := 0; SetLength(items, 0);
  k := first;
  while k >= 0 do begin
    cnt := -1;
    { a type operand `A...` (a trait builtin's, __is_constructible(_Tp,
      _Args...) in is_constructible_v's initializer): one type operand per
      element of the pack }
    if (CtNKind[k] = cnkTypeExpr) and (CxtPackIdx < 0) and (CtNType2[k] >= 0) and
       (CtTKind[CtNType2[k]] = ctkPack) then begin
      cnt := CxtTypePackLen(CtTSub[CtNType2[k]]);
      if cnt >= 0 then begin
        for j := 0 to cnt - 1 do begin
          CxtPackIdx := j;
          c := CtNode(cnkTypeExpr, CtNTok[k]);
          CtNType2[c] := CxtSubstType(CtTSub[CtNType2[k]]);
          if CtNType[k] >= 0 then CtNType[c] := CxtSubstType(CtNType[k]);
          CtNCat[c] := CtNCat[k];
          CxtPackIdx := -1;
          SetLength(items, n + 1); items[n] := c; n := n + 1;
        end;
        k := CtNNext[k];
        Continue;
      end;
    end;
    { an expansion met while an outer one is being expanded (element
      CxtPackIdx of it) is a whole expansion of its own: std::visit's
      `static_cast<_Vp>(__variants)...` with `using _Vp =
      decltype(__variant::__as(std::declval<_Variants>()...))` substitutes
      _Vp per element, and the inner `...` stayed unexpanded (node kind 67).
      Its packs are its own, so the outer index is put aside meanwhile. }
    outer := CxtPackIdx;
    if CtNKind[k] = cnkPackExpand then begin
      CxtPackIdx := -1;
      cnt := CxiNodePackLen(CtNA[k]);
      CxtPackIdx := outer;
    end;
    if cnt >= 0 then begin
      for j := 0 to cnt - 1 do begin
        CxtPackIdx := j;
        c := CxiNode(CtNA[k]);
        CxtPackIdx := outer;
        SetLength(items, n + 1); items[n] := c; n := n + 1;
      end;
    end else begin
      SetLength(items, n + 1); items[n] := CxiNode(k); n := n + 1;
    end;
    k := CtNNext[k];
  end;
  Result := -1; last := -1;
  for i := 0 to n - 1 do begin
    c := items[i];
    if c < 0 then Continue;
    CtNNext[c] := -1;
    if last < 0 then Result := c else CtNNext[last] := c;
    last := c;
  end;
end;

{ push the contexts of the instantiated classes enclosing scope s,
  outermost first; the number pushed }
function CxtPushEnclosing(s: Integer): Integer;
var cls: array of Integer; n, i, c, spec, sargs: Integer;
begin
  n := 0;
  SetLength(cls, 0);
  while s >= 0 do begin
    if (CtSKind[s] = cskClass) and (CtSOwner[s] >= 0) then begin
      c := CtSOwner[s];
      if ((CtDFlags[c] and cdfInstantiated) <> 0) and (CtDPattern[c] >= 0) and
         (CtDKind[CtDPattern[c]] = cdkTemplate) and (CtDTArgs[c] >= 0) then begin
        SetLength(cls, n + 1); cls[n] := c; n := n + 1;
      end;
    end;
    s := CtSParent[s];
  end;
  for i := n - 1 downto 0 do begin
    c := cls[i];
    spec := CxtChooseSpec(CtDPattern[c], CtDTArgs[c], sargs);
    if (spec >= 0) and (sargs >= 0) then CxtPushCtx(CtDTParams[spec], sargs)
    else CxtPushCtx(CxtParams(CtDPattern[c]), CtDTArgs[c]);
  end;
  Result := n;
end;

{ the decl holding the body of function decl f: f, or a later declaration
  of the same entity (an out-of-line definition) }
function CxoSameTemplate(a, b: Integer): Boolean; forward;

function CxiDefinition(f: Integer): Integer;
var d, p: Integer;
begin
  Result := f;
  if CtDBody[f] >= 0 then Exit;
  for d := 0 to CtDN - 1 do
    if (CtDKind[d] = cdkFunc) and (CtDBody[d] >= 0) then begin
      p := CtDPrev[d];
      while p >= 0 do begin
        if p = f then begin Result := d; Exit; end;
        p := CtDPrev[p];
      end;
    end;
end;

function CxtInstantiateFunc0(spec: Integer): Boolean;
var tmpl, pat, pushed, oldPS, m, fc, k, vs, sargs: Integer;
begin
  Result := True;
  if CtDBody[spec] >= 0 then Exit;
  { = default / = delete: nothing to instantiate (the class's special
    members are synthesized as for any class) }
  if (CtDFlags[spec] and (cdfDefaulted or cdfDeleted)) <> 0 then Exit;
  { an explicit specialization of a function template, declared and not
    defined (`template<> istream &getline (istream &, string &, char);`
    in libstdc++'s basic_string.h): its definition is its own, in another
    unit (libstdc++.so), never the primary's body ([temp.expl.spec]). It
    was given the primary's, defined strong in every unit that called it,
    and cmake's 13 objects calling getline (in, s, ',') did not link }
  if (CtDKind[spec] = cdkFunc) and ((CtDFlags[spec] and cdfInstantiated) = 0) and (CtDTArgs[spec] >= 0) and
     (CtDPattern[spec] >= 0) and (CtDKind[CtDPattern[spec]] = cdkTemplate) then Exit;
  Result := False;
  CxtWhy := '';
  tmpl := -1;
  pat := CtDPattern[spec];
  if pat < 0 then begin CxtWhy := 'not an instance'; Exit; end;
  { a member of an `extern template class` instance: another unit's
    (libstdc++.so exports basic_ostringstream<char>'s constructors), an
    external reference as g++ makes it. Not a member template's
    specialization, nor what the body is needed for here: constexpr
    evaluation, a deduced return type }
  m := -1;
  if (CtDScope[spec] >= 0) and (CtSKind[CtDScope[spec]] = cskClass) then m := CtSOwner[CtDScope[spec]];
  if (CtDKind[spec] = cdkFunc) and (CtDKind[pat] <> cdkTemplate) and (m >= 0) and
     ((CtDFlags[m] and cdfExternInst) <> 0) and
     ((CtDFlags[spec] and (cdfConstexpr or cdfImplicit)) = 0) and
     (CtTSub[CtDType[spec]] >= 0) and (CtTKind[CtUnqual(CtTSub[CtDType[spec]])] <> ctkAuto) then
  begin
    CtDFlags[spec] := CtDFlags[spec] or cdfExternInst;
    CxtWhy := 'a member of an extern template instance';
    CxtNoDefinition := True;
    Exit;
  end;
  if (CtDKind[spec] = cdkVar) and (CtDKind[pat] = cdkTemplate) then begin
    { a variable template's specialization (is_integral_v<long>): the
      pattern's initializer under the arguments }
    tmpl := pat;
    pat := CtDPattern[tmpl];
    { a member variable template of a class template instance: the
      pattern class's own (variant's __not_self<_Tp>) }
    if (pat >= 0) and (CtDKind[pat] = cdkTemplate) then pat := CtDPattern[pat];
    { an explicit or partial specialization that matches gives the
      initializer, under the arguments it deduced (idx<T *> = 3;
      std::variant's __accepted_index<_Tp, _Variant,
      void_t<_FUN_type<_Tp, _Variant>>>) }
    sargs := -1;
    vs := CxtChooseSpec(tmpl, CtDTArgs[spec], sargs);
    if (vs >= 0) and (CtDKind[vs] = cdkVar) and (CtDBody[vs] >= 0) then pat := vs else vs := -1;
    if (pat < 0) or (CtDKind[pat] <> cdkVar) or (CtDBody[pat] < 0) then Exit;
    pushed := CxtPushEnclosing(CtDScope[tmpl]);
    if vs < 0 then begin CxtPushCtx(CxtParams(tmpl), CtDTArgs[spec]); Inc(pushed); end
    else if sargs >= 0 then begin CxtPushCtx(CtDTParams[vs], sargs); Inc(pushed); end;
    CxiOldPS := -1; CxiNewPS := -1; CxiSpec := spec;
    SetLength(CxiNodeMap, 0); SetLength(CxiScopeMap, 0); SetLength(CxiDeclMap, 0);
    CxiPackN := 0;
    CxtPackIdx := -1;
    CxiCurScope := CtDScope[pat];
    CtDBody[spec] := CxiNode(CtDBody[pat]);
    while pushed > 0 do begin CxtPopCtx; pushed := pushed - 1; end;
    Result := True;
    Exit;
  end;
  if (CtDKind[spec] = cdkVar) or (CtDKind[spec] = cdkField) then begin
    { a non-static data member: its default member initializer, likewise
      (`T s = 0;` in a class template was never run) }
    if CtDKind[pat] <> CtDKind[spec] then Exit;   { not a static data member: not here }
    { a static data member of a class template instance: its in-class
      initializer, instantiated on use ([temp.inst]/3). None (declared
      only, or defined out of line without one) is not an error. }
    if CtDBody[pat] < 0 then Exit;
    pushed := CxtPushEnclosing(CtDScope[spec]);
    CxiOldPS := -1; CxiNewPS := -1; CxiSpec := spec;
    SetLength(CxiNodeMap, 0); SetLength(CxiScopeMap, 0); SetLength(CxiDeclMap, 0);
    CxiPackN := 0;
    CxtPackIdx := -1;
    CxiCurScope := CtDScope[pat];
    { a non-static member's initializer is cloned as a body is, with the
      pattern class's scope as the root mapped to the instance's: a lambda
      there declares its closure in that class scope, and only a clone
      gives the instance its own `operator() (int)`. It kept the pattern's
      `operator() (D)` (llvm cl::opt's `std::function<void (const DataType
      &)> Callback = [] (const DataType &) {};` stopped in std::function's
      constructor). The instance's members stand for their patterns;
      unnamed classes (the closures, which class instantiation shares with
      the pattern's scope) are cloned fresh. }
    if (CtDKind[spec] = cdkField) and (CtDScope[pat] >= 0) and (CtDScope[spec] >= 0) and
       (CtSKind[CtDScope[pat]] = cskClass) and (CtDScope[pat] <> CtDScope[spec]) then
    begin
      CxiOldPS := CtDScope[pat]; CxiNewPS := CtDScope[spec];
      m := CtSFirst[CtDScope[spec]];
      while m >= 0 do
      begin
        if (CtDPattern[m] >= 0) and not ((CtDKind[m] = cdkClass) and (CtDName[m] = '')) then
          CxiMapPut(CxiDeclMap, CtDPattern[m], m);
        m := CtDNextInScope[m];
      end;
    end;
    Inc(CxiInBody);
    CtDBody[spec] := CxiNode(CtDBody[pat]);
    Dec(CxiInBody);
    while pushed > 0 do begin CxtPopCtx; pushed := pushed - 1; end;
    Result := True;
    Exit;
  end;
  if CtDKind[pat] = cdkTemplate then begin
    tmpl := pat;
    pat := CtDPattern[tmpl];
    { a member template of a class template instance: its pattern's, at
      any depth (a constructor template of a member class template of a
      class template: _Optional_payload_base<T>::_Storage<U>'s) }
    k := 0;
    while (pat >= 0) and (CtDKind[pat] = cdkTemplate) and (k < 8) do begin pat := CtDPattern[pat]; Inc(k); end;
  end;
  if pat < 0 then begin CxtWhy := 'the template has no pattern'; Exit; end;
  pat := CxiDefinition(pat);
  { a function template declared, then defined by a later declaration of
    the same template: reached through a using-declaration made between
    the two (`using llvm::hash_value;` in Hashing.h's get_hashable_data,
    before `template <typename T, typename U> hash_code hash_value (const
    std::pair<T, U> &)` is defined), the instance named the declaration
    and was left an undefined external (ADTTests HashingTest). The later
    one's body, under its own template parameters. }
  if (CtDBody[pat] < 0) and (tmpl >= 0) and (CtDKind[tmpl] = cdkTemplate) and (CtDScope[tmpl] >= 0) then
  begin
    k := CtSFirst[CtDScope[tmpl]];
    while k >= 0 do
    begin
      if (k <> tmpl) and (CtDKind[k] = cdkTemplate) and (CtDName[k] = CtDName[tmpl]) and
         (CtDPattern[k] >= 0) and (CtDKind[CtDPattern[k]] = cdkFunc) and (CtDBody[CtDPattern[k]] >= 0) and
         CxoSameTemplate(tmpl, k) then
      begin
        tmpl := k;
        pat := CtDPattern[k];
        Break;
      end;
      k := CtDNextInScope[k];
    end;
  end;
  { a pure virtual with no definition (function_summary_base<T>::is_ggc
    () = 0, called through the vtable): nothing to instantiate }
  if (CtDBody[pat] < 0) and ((CtDFlags[pat] and cdfPure) <> 0) then begin Result := True; Exit; end;
  if (CtDBody[pat] < 0) or (CtDInner[pat] < 0) then begin
    CxtWhy := CtDName[pat] + ' has no definition to instantiate';
    CxtNoDefinition := True;
    Exit;
  end;
  fc := CxtFriendClassOf(spec);
  if fc >= 0 then pushed := CxtPushEnclosing(CtDInner[fc])
  else if tmpl >= 0 then pushed := CxtPushEnclosing(CtDScope[tmpl])
  else pushed := CxtPushEnclosing(CtDScope[spec]);
  if tmpl >= 0 then begin CxtPushCtx(CxtParams(tmpl), CtDTArgs[spec]); pushed := pushed + 1; end;
  oldPS := CtDInner[pat];
  CxiOldPS := oldPS;
  { an instance friend sees its class, as the pattern's did }
  if fc >= 0 then CxiNewPS := CtScope(CtSKind[oldPS], CtDInner[fc], spec)
  { a generic lambda's init-captures live in a block scope between its
    operator()'s parameters and the template's (CxsLambda): the instance's
    parameters sit under it too, so a use is a capture (CxsOuterLocal).
    They went straight to the closure, and `[x = k] (auto a) { return a +
    x; }` was "`x` was not declared" (llvm VPlanTransforms.cpp's
    `[WideMember0, Idx = I] (const auto &P)`) }
  else if (CtSParent[oldPS] >= 0) and (CtSKind[CtSParent[oldPS]] = cskBlock) and
          (CtSOwner[CtSParent[oldPS]] < 0) and (CxlClosureOf(spec) >= 0) then
    CxiNewPS := CtScope(CtSKind[oldPS], CtSParent[oldPS], spec)
  { ...and a friend template defined in a class that is no template sees
    that class too, past its template<...> scope: clang Sanitizers.h's
    `template <typename HasherT, llvm::endianness E> friend void addHash
    (...)` reads the static member kNumElem, "was not declared" in
    CompilerInvocation.cpp's getModuleHash. A class template's friends
    are recorded per instance (CxtFriendClassOf, above) }
  else if ((CtDFlags[pat] and cdfFriend) <> 0) and (CtSParent[oldPS] >= 0) and
          (CxtFriendHost(CtSParent[oldPS]) >= 0) and (CtSKind[CxtFriendHost(CtSParent[oldPS])] = cskClass) then
    CxiNewPS := CtScope(CtSKind[oldPS], CxtFriendHost(CtSParent[oldPS]), spec)
  else CxiNewPS := CtScope(CtSKind[oldPS], CtDScope[spec], spec);
  CxiSpec := spec;
  SetLength(CxiNodeMap, 0); SetLength(CxiScopeMap, 0); SetLength(CxiDeclMap, 0);
  CxiPackN := 0;
  CxtPackIdx := -1;
  CxiCurScope := oldPS;
  CtSUsing[CxiNewPS] := CtSUsing[oldPS];
  { the body's outermost declarations live in the parameter scope: a
    local class there maps to its clone as in the blocks (CxiLocalClass) }
  Inc(CxiInBody);
  m := CtSFirst[oldPS];
  while m >= 0 do begin
    if CxiMapAt(CxiDeclMap, m) < 0 then CxiCloneDecl(m, CxiNewPS);
    m := CtDNextInScope[m];
  end;
  CtDInner[spec] := CxiNewPS;
  CtDBody[spec] := CxiNode(CtDBody[pat]);
  Dec(CxiInBody);
  while pushed > 0 do begin CxtPopCtx; pushed := pushed - 1; end;
  Result := True;
end;

{ a body instantiated while another is being cloned (constexpr evaluation
  of a template argument in it: tuple's __assignable inside
  unordered_map's operator[](const key_type&)) has its own clone state;
  the outer clone's (node, scope and decl maps, the parameter scopes, the
  packs) comes back after it. It was left reset, and the rest of the outer
  body cloned without its maps: its types kept the pattern's parameters }
function CxtNoexceptCond0(spec: Integer; var scope: Integer): Integer; forward;

{ nx < 0: spec's body. nx >= 0: the condition of its noexcept (expr), whose
  node comes back in nx (-1: none) and its scope in nxScope }
function CxtInstantiateFuncOr(spec: Integer; var nx, nxScope: Integer): Boolean;
var sNode, sScope, sDecl: TCxtIntArr; sOld, sNew, sSpec, sPackN, sCur, sIdx, sBase: Integer;
    sPackName: array of AnsiString; sPackCount: array of Integer;
begin
  { a base-specifier being cloned (CxiBaseScope) is not this body's: its
    names are looked up from the body's own scopes. __move_if_noexcept_cond
    <T>'s base __and_<__not_<is_nothrow_move_constructible<T>>, ...> asked
    for unordered_map's move noexcept, _Hashtable's _S_nothrow_move<true>
    () was instantiated under the base's scope, and its `if constexpr
    (_No_realloc)` was not declared (cmake's vector<cmStateDetail::
    BuildsystemDirectoryStateType>, std::move_if_noexcept of a map) }
  sBase := CxiBaseScope;
  CxiBaseScope := -1;
  if (nx < 0) and (CxiInBody = 0) and (CxiInBodyHeld = 0) then begin
    Result := CxtInstantiateFunc0(spec);
    CxiBaseScope := sBase;
    Exit;
  end;
  sNode := CxiNodeMap; sScope := CxiScopeMap; sDecl := CxiDeclMap;
  sOld := CxiOldPS; sNew := CxiNewPS; sSpec := CxiSpec; sPackN := CxiPackN; sCur := CxiCurScope;
  sIdx := CxtPackIdx;
  sPackName := Copy(CxiPackName, 0, Length(CxiPackName));
  sPackCount := Copy(CxiPackCount, 0, Length(CxiPackCount));
  CxiNodeMap := nil; CxiScopeMap := nil; CxiDeclMap := nil;
  if nx < 0 then Result := CxtInstantiateFunc0(spec)
  else begin nx := CxtNoexceptCond0(spec, nxScope); Result := nx >= 0; end;
  CxiNodeMap := sNode; CxiScopeMap := sScope; CxiDeclMap := sDecl;
  CxiOldPS := sOld; CxiNewPS := sNew; CxiSpec := sSpec; CxiPackN := sPackN; CxiCurScope := sCur;
  CxtPackIdx := sIdx;
  CxiPackName := sPackName; CxiPackCount := sPackCount;
  CxiBaseScope := sBase;
end;

function CxtInstantiateFunc(spec: Integer): Boolean;
var nx, sc: Integer;
begin
  if (CtDBody[spec] < 0) and (CtDTArgs[spec] >= 0) then CxtNoteUnfolded(spec);
  nx := -1; sc := -1;
  Result := CxtInstantiateFuncOr(spec, nx, sc);
end;

{ instance spec's noexcept condition: its pattern's, cloned under spec's
  template arguments with a parameter scope of its own, as a body is }
function CxtNoexceptCond0(spec: Integer; var scope: Integer): Integer;
var pat, tmpl, k, fc, pushed, oldPS, m, e: Integer;
begin
  Result := -1;
  pat := CtDPattern[spec]; tmpl := -1;
  if pat < 0 then Exit;
  if CtDKind[pat] = cdkTemplate then begin
    tmpl := pat;
    pat := CtDPattern[tmpl]; k := 0;
    while (pat >= 0) and (CtDKind[pat] = cdkTemplate) and (k < 8) do begin pat := CtDPattern[pat]; Inc(k); end;
  end;
  if (pat < 0) or (CtDKind[pat] <> cdkFunc) or (CtDNxTok[pat] < 0) then Exit;
  e := CpNoexceptCond(pat);
  if e < 0 then Exit;
  fc := CxtFriendClassOf(spec);
  if fc >= 0 then pushed := CxtPushEnclosing(CtDInner[fc])
  else if tmpl >= 0 then pushed := CxtPushEnclosing(CtDScope[tmpl])
  else pushed := CxtPushEnclosing(CtDScope[spec]);
  if tmpl >= 0 then begin CxtPushCtx(CxtParams(tmpl), CtDTArgs[spec]); pushed := pushed + 1; end;
  oldPS := CtDNxScope[pat];
  CxiOldPS := oldPS;
  if fc >= 0 then CxiNewPS := CtScope(CtSKind[oldPS], CtDInner[fc], spec)
  else CxiNewPS := CtScope(CtSKind[oldPS], CtDScope[spec], spec);
  CxiSpec := spec;
  CxiPackN := 0;
  CxtPackIdx := -1;
  CxiCurScope := oldPS;
  CtSUsing[CxiNewPS] := CtSUsing[oldPS];
  scope := CxiNewPS;
  Inc(CxiInBody);
  m := CtSFirst[oldPS];
  while m >= 0 do begin
    if CxiMapAt(CxiDeclMap, m) < 0 then CxiCloneDecl(m, CxiNewPS);
    m := CtDNextInScope[m];
  end;
  Result := CxiNode(e);
  Dec(CxiInBody);
  while pushed > 0 do begin CxtPopCtx; pushed := pushed - 1; end;
end;

{ two parameter types of one pattern written alike: the same node, or
  the same template-id with the same arguments as written }
function CxtSamePatternType(a, b: Integer): Boolean;
begin
  Result := (a = b) or CxtSameTypeLoose(a, b, 0);
  if Result or (a < 0) or (b < 0) then Exit;
  Result := (CtTKind[a] = ctkSpecial) and (CtTKind[b] = ctkSpecial) and (CtTDecl[a] = CtTDecl[b]) and
            (CtTList[a] >= 0) and (CtTList[b] >= 0) and (CtTCv[a] = CtTCv[b]) and
            (CxtArgsKeyS(CtTList[a]) = CxtArgsKeyS(CtTList[b]));
end;

{ ---- partial ordering ([temp.func.order], [temp.deduct.partial]) ---- }


{ can template t2's parameters be deduced from t1's parameter types, with
  t1's template parameters replaced by unique synthesized types? Only the
  first nArgs function parameters (those the call uses) take part. }
function CxtAtLeastAsSpecialized(t1, t2, nArgs: Integer): Boolean;
var params1, params2, synth, i, k, p, pt1, pt2, a, d: Integer; subst: array of Integer; sFail, pFail: Boolean; sWhy: AnsiString;
begin
  Result := False;
  params1 := CxtParams(t1); params2 := CxtParams(t2);
  synth := CtList(CtListLen(params1));
  for i := 0 to CtListLen(params1) - 1 do begin
    p := CtListAt(params1, i);
    d := CtDecl(cdkClass, -1, '__synth' + CtIntS(CxtSynthN), 0);
    CxtSynthN := CxtSynthN + 1;
    if (CtDFlags[p] and cdfPack) <> 0 then
      CtListSet(synth, i, CtArg(4, CtListFrom([CtArg(1, CtTyClass(d), -1, -1, 0)], 1), -1, -1, 0))
    else if CtDKind[p] = cdkTValueParm then
      CtListSet(synth, i, CtArg(2, CtDType[p], -1, -1, CxtSynthVal))
    { a template template parameter stands for itself: a unique template
      no other argument names. As a type, bj<O, A, S, B> did not
      substitute, became one unique type, and nlohmann's std::swap
      (basic_json<ObjectType, ArrayType, ...> &, ...) was no more
      specialized than swap (T &, T &): `std::swap (j1, j2)` ambiguous }
    else if CtDKind[p] = cdkTTmplParm then
      CtListSet(synth, i, CtArg(3, -1, -1, p, 0))
    else
      CtListSet(synth, i, CtArg(1, CtTyClass(d), -1, -1, 0));
  end;
  k := CtListLen(CtTListOf(CxtFuncPatternType(t1)));
  if CtListLen(CtTListOf(CxtFuncPatternType(t2))) < k then k := CtListLen(CtTListOf(CxtFuncPatternType(t2)));
  if nArgs < k then k := nArgs;
  { t1's parameter types with the synthesized arguments, all before t2's
    deduction slots are set up: substituting may instantiate a class
    (It<S0, S1>) whose members pick among partial specializations by
    deduction, which reuses those slots }
  SetLength(subst, k + 1);
  for i := 0 to k - 1 do begin
    pt1 := CtListAt(CtTListOf(CxtFuncPatternType(t1)), i);
    subst[i] := -1;
    if CtTKind[pt1] = ctkPack then Continue;
    { a parameter type written again is the same type again, synthesized
      once: sw (bj<O, S> &, bj<O, S> &) gave two unique types, and swap
      (T &, T &) could not deduce T from both (nlohmann's std::swap) }
    a := -1;
    for p := 0 to i - 1 do
      if (a < 0) and (subst[p] >= 0) and
         (CtTKind[CtListAt(CtTListOf(CxtFuncPatternType(t1)), p)] = CtTKind[pt1]) and
         (CtTCv[CtNonRef(CtListAt(CtTListOf(CxtFuncPatternType(t1)), p))] = CtTCv[CtNonRef(pt1)]) and
         CxtSamePatternType(CtUnqual(CtNonRef(CtListAt(CtTListOf(CxtFuncPatternType(t1)), p))), CtUnqual(CtNonRef(pt1))) then a := p;
    if a >= 0 then begin subst[i] := subst[a]; Continue; end;
    { a non-deduced context (an alias of a dependent member type:
      __type_identity_t<basic_string_view<C, T>>) is a unique type here,
      not what it resolves to with the synthesized arguments: else
      string_view's operator==(sv, sv) and operator==(sv,
      __type_identity_t<sv>) each deduce from the other, and
      `sv == derived_of_sv` was ambiguous (cmake's "NOTFOUND"_s) }
    d := CtUnqual(CtNonRef(pt1));
    if (CtTKind[d] = ctkSpecial) and (CxtAliasOf(CtTDecl[d]) >= 0) and
       (CtDType[CxtAliasOf(CtTDecl[d])] >= 0) and
       (CtTKind[CtUnqual(CtDType[CxtAliasOf(CtTDecl[d])])] = ctkDependent) then
    begin
      d := CtDecl(cdkClass, -1, '__synth' + CtIntS(CxtSynthN), 0);
      CxtSynthN := CxtSynthN + 1;
      subst[i] := CtTyClass(d);
      Continue;
    end;
    { a member of a synthesized type (`typename BasicJsonType::string_t
      &&` of nlohmann's to_json) is a unique type too, and the failure to
      find it is no substitution failure of the call being resolved:
      left set, it failed to_json_fn's operator() around it, and with
      JSON_HAS_FILESYSTEM `json k = "x"` had no viable constructor }
    sFail := CxtSubstFailed; sWhy := CxtWhy;
    CxtSubstFailed := False;
    { as a probe: substituting may instantiate a class over the
      synthesized types, and an error in it is no error of the program.
      nlohmann's from_json (const BJ &, std::unordered_map<K, V, H, E, A>
      &) made unordered_map<__synth...>, whose hash-caching default
      asked is_nothrow_invocable<const __synthH &, const __synthK &>,
      and __call_is_nt's body stopped the compile with "the called
      object has no operator()" (json unit-enum_keyed_maps) }
    pFail := CxtProbeFailed;
    CxtProbeFailed := False;
    Inc(CxtProbe);
    CxtPushCtx(params1, synth);
    subst[i] := CxtSubstType(pt1);
    CxtPopCtx;
    Dec(CxtProbe);
    if CxtProbeFailed then CxtSubstFailed := True;
    CxtProbeFailed := pFail;
    if CxtSubstFailed then begin
      d := CtDecl(cdkClass, -1, '__synth' + CtIntS(CxtSynthN), 0);
      CxtSynthN := CxtSynthN + 1;
      subst[i] := CtTyClass(d);
    end;
    CxtSubstFailed := sFail; CxtWhy := sWhy;
  end;
  { t2's deduction slots }
  CxtDedN := CtListLen(params2);
  SetLength(CxtDedParam, CxtDedN + 1); SetLength(CxtDedType, CxtDedN + 1);
  SetLength(CxtDedVal, CxtDedN + 1); SetLength(CxtDedHasVal, CxtDedN + 1); SetLength(CxtDedPack, CxtDedN + 1); SetLength(CxtDedEnt, CxtDedN + 1);
  for i := 0 to CxtDedN - 1 do begin
    CxtDedParam[i] := CtListAt(params2, i); CxtDedType[i] := -1;
    CxtDedHasVal[i] := False; CxtDedVal[i] := 0; CxtDedPack[i] := -1; CxtDedEnt[i] := -1;
  end;
  for i := 0 to k - 1 do begin
    pt1 := CtListAt(CtTListOf(CxtFuncPatternType(t1)), i);
    pt2 := CtListAt(CtTListOf(CxtFuncPatternType(t2)), i);
    if (CtTKind[pt1] = ctkPack) or (CtTKind[pt2] = ctkPack) then begin
      { a pack is less specialized than anything else in its position }
      if CtTKind[pt2] <> ctkPack then Exit;
      Continue;
    end;
    a := subst[i];
    { references and top-level cv do not take part }
    if CtIsRef(a) then a := CtNonRef(a);
    if CtIsRef(pt2) then pt2 := CtNonRef(pt2);
    if not CxtDeduceType(CtUnqual(pt2), CtUnqual(a)) then Exit;
    { a non-dependent P must match exactly (CxtDependent: ip<N>
      depends on its value parameter, which CtIsDependent does not see;
      std::variant's _Variadic_union(in_place_index_t<_Np>, ...) against
      (in_place_index_t<0>, ...)) }
    { A closed template-id counts as its instance: t1's UL<Mx>& came out
      of substitution as the instantiated class, t2's stayed as written,
      and condition_variable::wait_until(unique_lock<mutex>&,
      time_point<steady_clock, D>) was no more specialized than the
      (..., time_point<C, D>) one: every wait_until was ambiguous (llvm
      unittests/Support/Threading.cpp) }
    if (not CxtDependent(pt2)) and not CxtSameTypeLoose(CtUnqual(pt2), CtUnqual(a), 0) then Exit;
  end;
  Result := True;
end;

{ [temp.deduct.partial]/9: when both directions succeed, a reference
  parameter whose referred type is more cv-qualified is more specialized }
function CxtRefCvTiebreak(t1, t2, nArgs: Integer): Boolean;
var i, k, p1, p2, c1, c2: Integer; better, worse: Boolean;
begin
  better := False; worse := False;
  k := CtListLen(CtTListOf(CxtFuncPatternType(t1)));
  if CtListLen(CtTListOf(CxtFuncPatternType(t2))) < k then k := CtListLen(CtTListOf(CxtFuncPatternType(t2)));
  if nArgs < k then k := nArgs;
  for i := 0 to k - 1 do begin
    p1 := CtListAt(CtTListOf(CxtFuncPatternType(t1)), i);
    p2 := CtListAt(CtTListOf(CxtFuncPatternType(t2)), i);
    if CtIsRef(p1) and CtIsRef(p2) then begin
      c1 := CtTCv[CtNonRef(p1)]; c2 := CtTCv[CtNonRef(p2)];
      if (c1 <> c2) and ((c2 and not c1) = 0) then better := True;
      if (c1 <> c2) and ((c1 and not c2) = 0) then worse := True;
    end;
  end;
  Result := better and not worse;
end;

{ does function template t's parameter list end in a function parameter
  pack (`const Mods &... Ms`)? }
function CxtHasTrailingPack(t: Integer): Boolean;
var l: Integer;
begin
  Result := False;
  if (t < 0) or (CxtFuncPatternType(t) < 0) then Exit;
  l := CtTListOf(CxtFuncPatternType(t));
  if CtListLen(l) = 0 then Exit;
  Result := CtTKind[CtListAt(l, CtListLen(l) - 1)] = ctkPack;
end;

function CxtMoreSpecialized(t1, t2, nArgs: Integer): Boolean;
var a, b: Boolean;
begin
  a := CxtAtLeastAsSpecialized(t1, t2, nArgs);
  b := CxtAtLeastAsSpecialized(t2, t1, nArgs);
  if a and b then
  begin
    Result := CxtRefCvTiebreak(t1, t2, nArgs);
    { [temp.deduct.partial]/11: still tied, the one without a trailing
      function parameter pack is more specialized. llvm cl::apply's
      `apply (O *, const Mod &)` over `apply (O *, const Mod &, const
      Mods &...)` with Mods empty was ambiguous (CommandLine.h:1317, every
      cl::opt with one modifier) }
    if not Result and not CxtRefCvTiebreak(t2, t1, nArgs) then
      Result := CxtHasTrailingPack(t2) and not CxtHasTrailingPack(t1);
  end
  else Result := a and not b;
end;
