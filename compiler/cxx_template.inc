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
      body is not instantiated here (CxtInstantiate, later, once the winner
      of overload resolution is known).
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

var
  CxtWhy: AnsiString = '';
  { the binding stack: parameter lists and their argument lists }
  CxtCtxN: Integer = 0;
  CxtCtxParams, CxtCtxArgs: array of Integer;
  { CxtSpecialize's memo }
  CxtSpecN: Integer = 0;
  CxtSpecTmpl, CxtSpecDecl: array of Integer;
  CxtSpecKey: array of AnsiString;
  { the deduction in progress: one slot per template parameter }
  CxtDedN: Integer = 0;
  CxtSynthN: Integer = 0;   { synthesized types for partial ordering }
  CxtDedParam, CxtDedType: array of Integer;   { CtD of the parameter; the deduced type or -1 }
  CxtDedVal: array of Int64;
  CxtDedHasVal: array of Boolean;
  CxtDedPack: array of Integer;                { a pack: the CtL list of deduced types, built up }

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
var c, i, q: Integer;
begin
  Result := -1;
  for c := CxtCtxN - 1 downto 0 do
    for i := 0 to CtListLen(CxtCtxParams[c]) - 1 do begin
      q := CtListAt(CxtCtxParams[c], i);
      if (q = p) or ((CtDDepth[q] = CtDDepth[p]) and (CtDIndex[q] = CtDIndex[p]) and (CtDKind[q] = CtDKind[p])) then begin
        if i < CtListLen(CxtCtxArgs[c]) then Result := CtListAt(CxtCtxArgs[c], i);
        Exit;
      end;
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

function CxtSubstList(l: Integer): Integer; forward;
function CxtSubstArgs(l: Integer): Integer; forward;
function CxtInstantiateClass(tmpl, targs: Integer): Integer; forward;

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
    if ((CtAKind[a] = 1) and CtIsDependent(CtAType[a])) or ((CtAKind[a] = 4) and CxtArgsDependent(CtAType[a])) then begin
      Result := True; Exit;
    end;
  end;
end;

function CxtSubstType(t: Integer): Integer;
var a, r: Integer;
begin
  Result := t;
  if t < 0 then Exit;
  { a trait builtin denotes its result once its operands are known }
  if CtTKind[t] = ctkTrait then begin
    r := CxtSubstList(CtTList[t]);
    if CxtArgsTypesDependent(r) then Result := CtTyTrait(CtTName[t], r)
    else begin
      r := CxtTypeTrait(CtTName[t], r);
      if r >= 0 then Result := r;
    end;
    Exit;
  end;
  if not CtIsDependent(t) then Exit;
  case CtTKind[t] of
    ctkTParam: begin
      a := CxtBound(CtTDecl[t]);
      if (a >= 0) and (CtAKind[a] = 1) then Result := CtTyCv(CtAType[a], CtTCv[t]);
    end;
    ctkPtr:   Result := CtTyCv(CtTyPtr(CxtSubstType(CtTSub[t])), CtTCv[t]);
    ctkLRef:  Result := CtTyLRef(CxtSubstType(CtTSub[t]));
    ctkRRef:  Result := CtTyRRef(CxtSubstType(CtTSub[t]));
    ctkArray: Result := CtTyArray(CxtSubstType(CtTSub[t]), CtTN[t]);
    ctkMemPtr: Result := CtTyCv(CtTyMemPtr(CxtSubstType(CtTSub[t]), CxtSubstType(CtTSub2[t])), CtTCv[t]);
    ctkFunc:  begin
      r := CtTyFunc(CxtSubstType(CtTSub[t]), CxtSubstList(CtTList[t]), CtTFlags[t], CtTCv[t], CtTRefQ[t]);
      Result := r;
    end;
    ctkSpecial: begin
      r := CxtSubstArgs(CtTList[t]);
      if CxtArgsDependent(r) then Result := CtTyCv(CtTySpecial(CtTDecl[t], r), CtTCv[t])
      else begin
        a := CxtInstantiateClass(CtTDecl[t], r);
        if a >= 0 then Result := CtTyCv(CtTyClass(a), CtTCv[t])
        else Result := CtTyCv(CtTySpecial(CtTDecl[t], r), CtTCv[t]);
      end;
    end;
  end;
end;

{ a type list; a pack expansion element expands to its pack's types }
function CxtSubstList(l: Integer): Integer;
var i, j, n, t, a, k, pk: Integer;
begin
  n := 0;
  for i := 0 to CtListLen(l) - 1 do begin
    t := CtListAt(l, i);
    if (CtTKind[t] = ctkPack) and (CtTKind[CtTSub[t]] = ctkTParam) then begin
      a := CxtBound(CtTDecl[CtTSub[t]]);
      if (a >= 0) and (CtAKind[a] = 4) then n := n + CtListLen(CtAType[a]) else n := n + 1;
    end else n := n + 1;
  end;
  Result := CtList(n);
  k := 0;
  for i := 0 to CtListLen(l) - 1 do begin
    t := CtListAt(l, i);
    if (CtTKind[t] = ctkPack) and (CtTKind[CtTSub[t]] = ctkTParam) then begin
      a := CxtBound(CtTDecl[CtTSub[t]]);
      if (a >= 0) and (CtAKind[a] = 4) then begin
        pk := CtAType[a];
        for j := 0 to CtListLen(pk) - 1 do begin
          CtListSet(Result, k, CtAType[CtListAt(pk, j)]); k := k + 1;
        end;
        Continue;
      end;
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

function CxtSubstArgs(l: Integer): Integer;
var i, j, a, n, k, pk: Integer;
begin
  n := 0;
  for i := 0 to CtListLen(l) - 1 do begin
    pk := CxtPackExpansionArg(CtListAt(l, i));
    if pk >= 0 then n := n + CtListLen(CtAType[pk]) else n := n + 1;
  end;
  Result := CtList(n);
  k := 0;
  for i := 0 to CtListLen(l) - 1 do begin
    a := CtListAt(l, i);
    pk := CxtPackExpansionArg(a);
    if pk >= 0 then begin
      for j := 0 to CtListLen(CtAType[pk]) - 1 do begin
        CtListSet(Result, k, CtListAt(CtAType[pk], j)); k := k + 1;
      end;
      Continue;
    end;
    if CtAKind[a] = 1 then a := CtArg(1, CxtSubstType(CtAType[a]), CtANode[a], CtADecl[a], CtAVal[a]);
    CtListSet(Result, k, a); k := k + 1;
  end;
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
end;

{ is class decl c an instance of class template tmpl? }
function CxtIsInstanceOf(c, tmpl: Integer): Boolean;
begin
  Result := (c >= 0) and (CtDPattern[c] >= 0) and
    ((CtDPattern[c] = tmpl) or (CtDPattern[CtDPattern[c]] = tmpl) or (CtDPattern[tmpl] = CtDPattern[c]));
end;

function CxtDeduceType(p, a: Integer): Boolean; forward;

{ deduce from template argument lists: P's (may be dependent) against A's }
function CxtDeduceArgs(pl, al: Integer): Boolean;
var i, j, pa, aa, k, pt, rest: Integer;
begin
  Result := False;
  al := CxtFlatArgs(al);
  for i := 0 to CtListLen(pl) - 1 do begin
    pa := CtListAt(pl, i);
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
    if i >= CtListLen(al) then Exit;
    aa := CtListAt(al, i);
    if (CtAKind[pa] = 1) and (CtAKind[aa] = 1) then begin
      if not CxtDeduceType(CtAType[pa], CtAType[aa]) then Exit;
    end else if (CtAKind[pa] = 2) and (CtAKind[aa] = 2) then begin
      { a value parameter named directly binds; anything else must equal }
      if (CtADecl[pa] >= 0) and (CtDKind[CtADecl[pa]] = cdkTValueParm) then begin
        k := CxtSlot(CtADecl[pa]);
        if k < 0 then Exit;
        if CxtDedHasVal[k] and (CxtDedVal[k] <> CtAVal[aa]) then Exit;
        CxtDedHasVal[k] := True; CxtDedVal[k] := CtAVal[aa];
      end else if CtAVal[pa] <> CtAVal[aa] then Exit;
    end else if CtAKind[pa] <> CtAKind[aa] then Exit;
  end;
  Result := CtListLen(pl) = CtListLen(al);
end;

{ the template-id P against a class type A, or one of A's bases ([temp.deduct.call]/4.3) }
function CxtDeduceSpecial(p, a: Integer): Boolean;
var c, l, i: Integer;
begin
  Result := False;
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
function CxtDeduceType(p, a: Integer): Boolean;
var k, i, up, ua, pcv, acv: Integer;
begin
  Result := True;
  if (p < 0) or not CtIsDependent(p) then Exit;
  pcv := CtTCv[p]; acv := CtTCv[a];
  up := p; ua := a;
  if CtTKind[p] = ctkTParam then begin
    k := CxtSlot(CtTDecl[p]);
    if k < 0 then Exit;   { an outer template's parameter: already bound }
    { P = cv T matches A = cv' U with cv subset of cv': T = U with cv' minus cv }
    if (pcv and not acv) <> 0 then begin Result := False; Exit; end;
    Result := CxtBindType(k, CtTyCv(CtUnqual(a), acv and not pcv));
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
    end;
    ctkMemPtr: begin
      if CtTKind[ua] <> ctkMemPtr then begin Result := False; Exit; end;
      Result := CxtDeduceType(CtTSub[up], CtTSub[ua]) and CxtDeduceType(CtTSub2[up], CtTSub2[ua]);
    end;
    ctkFunc: begin
      if (CtTKind[ua] <> ctkFunc) or (CtListLen(CtTList[up]) <> CtListLen(CtTList[ua])) then begin
        Result := False; Exit;
      end;
      Result := CxtDeduceType(CtTSub[up], CtTSub[ua]);
      for i := 0 to CtListLen(CtTList[up]) - 1 do
        if Result then Result := CxtDeduceType(CtListAt(CtTList[up], i), CtListAt(CtTList[ua], i));
    end;
    ctkSpecial: Result := CxtDeduceSpecial(up, ua);
    ctkDependent: Result := True;   { a non-deduced context }
  end;
end;

{ one call argument (node n) against function parameter type p ([temp.deduct.call]/2-4) }
function CxtDeduceArg(p, n: Integer): Boolean;
var a, ref, k: Integer;
begin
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
    Result := CxtDeduceType(CtUnqual(ref), a);
    Exit;
  end;
  { P not a reference: decay A, drop its top-level cv }
  if CtTKind[CtUnqual(a)] = ctkArray then a := CtTyPtr(CtTSub[CtUnqual(a)])
  else if CtTKind[CtUnqual(a)] = ctkFunc then a := CtTyPtr(CtUnqual(a))
  else a := CtUnqual(a);
  p := CtUnqual(p);
  Result := CxtDeduceType(p, a);
  { a pointer to a template-id may deduce from a pointer to a derived class }
  if (not Result) and (CtTKind[p] = ctkPtr) and (CtTKind[CtUnqual(CtTSub[p])] = ctkSpecial) and (CtTKind[a] = ctkPtr) then
    Result := CxtDeduceSpecial(CtUnqual(CtTSub[p]), CtTSub[a]);
end;

function CxtDeduce(tmpl, explicitTArgs, args: Integer): Integer;
var params, ptypes, i, j, k, na, np, p, pt, packSlot, pl, pk: Integer; ok: Boolean;
begin
  Result := -1;
  CxtWhy := '';
  params := CxtParams(tmpl);
  CxtDedN := CtListLen(params);
  SetLength(CxtDedParam, CxtDedN + 1); SetLength(CxtDedType, CxtDedN + 1);
  SetLength(CxtDedVal, CxtDedN + 1); SetLength(CxtDedHasVal, CxtDedN + 1); SetLength(CxtDedPack, CxtDedN + 1);
  for i := 0 to CxtDedN - 1 do begin
    CxtDedParam[i] := CtListAt(params, i); CxtDedType[i] := -1;
    CxtDedHasVal[i] := False; CxtDedVal[i] := 0; CxtDedPack[i] := -1;
  end;
  { explicit arguments fill the first parameters }
  for i := 0 to CtListLen(explicitTArgs) - 1 do begin
    if i >= CxtDedN then begin CxtWhy := 'too many template arguments'; Exit; end;
    j := CtListAt(explicitTArgs, i);
    if CtAKind[j] = 1 then CxtDedType[i] := CtAType[j]
    else if CtAKind[j] = 2 then begin CxtDedHasVal[i] := True; CxtDedVal[i] := CtAVal[j]; end;
  end;
  ptypes := CtTList[CtDType[CtDPattern[tmpl]]];
  np := CtListLen(ptypes);
  na := CtListLen(args);
  j := 0;   { the argument }
  ok := True;
  for i := 0 to np - 1 do begin
    pt := CtListAt(ptypes, i);
    if CtTKind[pt] = ctkPack then begin
      { a trailing function parameter pack: each remaining argument deduces one element }
      packSlot := -1;
      if CtTKind[CtNonRef(CtTSub[pt])] = ctkTParam then packSlot := CxtSlot(CtTDecl[CtNonRef(CtTSub[pt])]);
      pl := CtList(na - j);
      for k := j to na - 1 do begin
        if packSlot >= 0 then CxtDedType[packSlot] := -1;
        if not CxtDeduceArg(CtTSub[pt], CtListAt(args, k)) then begin ok := False; Break; end;
        if packSlot >= 0 then CtListSet(pl, k - j, CxtDedType[packSlot]);
      end;
      if packSlot >= 0 then begin CxtDedPack[packSlot] := pl; CxtDedType[packSlot] := -1; end;
      j := na;
      Break;
    end;
    if j >= na then Break;   { defaulted function parameters deduce nothing }
    if not CxtDeduceArg(pt, CtListAt(args, j)) then begin ok := False; Break; end;
    j := j + 1;
  end;
  if not ok then begin CxtWhy := 'deduction failed for argument ' + CtIntS(j + 1); Exit; end;
  if j < na then begin CxtWhy := 'too many arguments'; Exit; end;
  { the result; defaults for what was not deduced; an undeduced pack is empty }
  Result := CtList(CxtDedN);
  for i := 0 to CxtDedN - 1 do begin
    p := CxtDedParam[i];
    if (CtDFlags[p] and cdfPack) <> 0 then begin
      pl := CxtDedPack[i];
      if pl < 0 then pl := CtList(0);
      pk := CtList(CtListLen(pl));
      for k := 0 to CtListLen(pl) - 1 do CtListSet(pk, k, CtArg(1, CtListAt(pl, k), -1, -1, 0));
      CtListSet(Result, i, CtArg(4, pk, -1, -1, 0));
    end else if CtDKind[p] = cdkTTypeParm then begin
      if (CxtDedType[i] < 0) and (CtDType[p] >= 0) then begin
        { a default argument may name earlier parameters }
        CxtPushCtx(params, Result);
        CxtDedType[i] := CxtSubstType(CtDType[p]);
        CxtPopCtx;
      end;
      if CxtDedType[i] < 0 then begin CxtWhy := 'could not deduce ' + CtDName[p]; Result := -1; Exit; end;
      CtListSet(Result, i, CtArg(1, CxtDedType[i], -1, -1, 0));
    end else if CtDKind[p] = cdkTValueParm then begin
      if not CxtDedHasVal[i] then begin CxtWhy := 'could not deduce ' + CtDName[p]; Result := -1; Exit; end;
      CtListSet(Result, i, CtArg(2, CtDType[p], -1, -1, CxtDedVal[i]));
    end else begin
      CxtWhy := 'template template parameters are not deduced yet'; Result := -1; Exit;
    end;
  end;
end;

{ ---- specialization of a declaration ---- }

function CxtArgsKey(l: Integer): AnsiString;
var i, a: Integer;
begin
  Result := '';
  for i := 0 to CtListLen(l) - 1 do begin
    a := CtListAt(l, i);
    Result := Result + CtIntS(CtAKind[a]) + ':';
    case CtAKind[a] of
      1: Result := Result + CtIntS(CtAType[a]);
      2: Result := Result + CtIntS(CtAVal[a]);
      3: Result := Result + CtIntS(CtADecl[a]);
      4: Result := Result + '(' + CxtArgsKey(CtAType[a]) + ')';
    end;
    Result := Result + ',';
  end;
end;

function CxtSpecialize(tmpl, targs: Integer): Integer;
var key: AnsiString; i, pat, d: Integer;
begin
  key := CxtArgsKey(targs);
  for i := 0 to CxtSpecN - 1 do
    if (CxtSpecTmpl[i] = tmpl) and (CxtSpecKey[i] = key) then begin Result := CxtSpecDecl[i]; Exit; end;
  pat := CtDPattern[tmpl];
  d := CtDecl(CtDKind[pat], -1, CtDName[pat], CtDTok[pat]);
  CtDScope[d] := CtDScope[tmpl];      { not entered into the scope: lookup finds the template }
  CtDFlags[d] := CtDFlags[pat] or cdfInstantiated;
  CtDPattern[d] := tmpl; CtDTArgs[d] := targs;
  CtDAbiTags[d] := CtDAbiTags[pat];
  CtDInner[d] := CtDInner[pat];        { the pattern's parameters (defaults); CxtInstantiate clones }
  CxtPushCtx(CxtParams(tmpl), targs);
  CtDType[d] := CxtSubstType(CtDType[pat]);
  CxtPopCtx;
  if CxtSpecN >= Length(CxtSpecTmpl) then begin
    SetLength(CxtSpecTmpl, CxtSpecN * 2 + 16); SetLength(CxtSpecDecl, CxtSpecN * 2 + 16);
    SetLength(CxtSpecKey, CxtSpecN * 2 + 16);
  end;
  CxtSpecTmpl[CxtSpecN] := tmpl; CxtSpecDecl[CxtSpecN] := d; CxtSpecKey[CxtSpecN] := key;
  CxtSpecN := CxtSpecN + 1;
  Result := d;
end;

{ ---- class templates ---- }

{ fresh deduction slots for the parameters in list params }
procedure CxtDedInit(params: Integer);
var i: Integer;
begin
  CxtDedN := CtListLen(params);
  SetLength(CxtDedParam, CxtDedN + 1); SetLength(CxtDedType, CxtDedN + 1);
  SetLength(CxtDedVal, CxtDedN + 1); SetLength(CxtDedHasVal, CxtDedN + 1); SetLength(CxtDedPack, CxtDedN + 1);
  for i := 0 to CxtDedN - 1 do begin
    CxtDedParam[i] := CtListAt(params, i); CxtDedType[i] := -1;
    CxtDedHasVal[i] := False; CxtDedVal[i] := 0; CxtDedPack[i] := -1;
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
      for k := 0 to CtListLen(CxtDedPack[i]) - 1 do CtListSet(pk, k, CtArg(1, CtListAt(CxtDedPack[i], k), -1, -1, 0));
      CtListSet(Result, i, CtArg(4, pk, -1, -1, 0));
    end else if CtDKind[p] = cdkTTypeParm then begin
      if CxtDedType[i] < 0 then begin Result := -1; Exit; end;
      CtListSet(Result, i, CtArg(1, CxtDedType[i], -1, -1, 0));
    end else if CtDKind[p] = cdkTValueParm then begin
      if not CxtDedHasVal[i] then begin Result := -1; Exit; end;
      CtListSet(Result, i, CtArg(2, CtDType[p], -1, -1, CxtDedVal[i]));
    end else begin
      Result := -1; Exit;
    end;
  end;
end;

{ does partial specialization spec match the arguments al? Its deduced
  arguments ([temp.class.spec.match]: deduction, then the specialization's
  arguments with those substituted must be al), or -1 }
function CxtMatchSpec(spec, al: Integer): Integer;
var params, back: Integer;
begin
  Result := -1;
  params := CtDTParams[spec];
  CxtDedInit(params);
  if not CxtDeduceArgs(CtDTArgs[spec], al) then Exit;
  Result := CxtDedResult;
  if Result < 0 then Exit;
  CxtPushCtx(params, Result);
  back := CxtSubstArgs(CtDTArgs[spec]);
  CxtPopCtx;
  if CxtArgsKey(CxtFlatArgs(back)) <> CxtArgsKey(CxtFlatArgs(al)) then Result := -1;
end;

{ [temp.class.order]: is partial specialization s1 at least as
  specialized as s2? s2 must match s1's arguments with s1's parameters
  replaced by unique synthesized values }
function CxtSpecAtLeast(s1, s2: Integer): Boolean;
var params1, synth, i, p, d: Integer;
begin
  params1 := CtDTParams[s1];
  synth := CtList(CtListLen(params1));
  for i := 0 to CtListLen(params1) - 1 do begin
    p := CtListAt(params1, i);
    d := CtDecl(cdkClass, -1, '__synth' + CtIntS(CxtSynthN), 0);
    CxtSynthN := CxtSynthN + 1;
    if (CtDFlags[p] and cdfPack) <> 0 then
      CtListSet(synth, i, CtArg(4, CtListFrom([CtArg(1, CtTyClass(d), -1, -1, 0)], 1), -1, -1, 0))
    else if CtDKind[p] = cdkTValueParm then
      CtListSet(synth, i, CtArg(2, CtDType[p], -1, -1, -1000000 - CxtSynthN))
    else
      CtListSet(synth, i, CtArg(1, CtTyClass(d), -1, -1, 0));
  end;
  CxtPushCtx(params1, synth);
  i := CxtSubstArgs(CtDTArgs[s1]);
  CxtPopCtx;
  Result := CxtMatchSpec(s2, i) >= 0;
end;

{ the specialization of class template tmpl that the arguments targs
  select: an explicit specialization, the most specialized matching
  partial specialization (its deduced arguments in sargs), or the primary
  (-1). -2 when the choice is ambiguous (CxtWhy). }
function CxtChooseSpec(tmpl, targs: Integer; var sargs: Integer): Integer;
var sp, k, best, bestArgs, nBest, i: Integer; key: AnsiString; cand, candArgs: array of Integer;
begin
  Result := -1; sargs := -1;
  key := CxtArgsKey(CxtFlatArgs(targs));
  { explicit specializations }
  sp := CtDSpecFirst[tmpl];
  while sp >= 0 do begin
    if (CtDKind[sp] <> cdkTemplate) and ((CtDTParams[sp] < 0) or (CtListLen(CtDTParams[sp]) = 0)) and
       (CtDTArgs[sp] >= 0) and (CxtArgsKey(CxtFlatArgs(CtDTArgs[sp])) = key) then begin
      Result := sp; Exit;
    end;
    sp := CtDSpecNext[sp];
  end;
  { partial specializations that match }
  SetLength(cand, 0); SetLength(candArgs, 0);
  sp := CtDSpecFirst[tmpl];
  while sp >= 0 do begin
    if (CtDTParams[sp] >= 0) and (CtListLen(CtDTParams[sp]) > 0) and (CtDTArgs[sp] >= 0) then begin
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
  for k := 0 to High(cand) do begin
    i := 0;
    while (i <= High(cand)) and ((i = k) or (CxtSpecAtLeast(cand[k], cand[i]) and not CxtSpecAtLeast(cand[i], cand[k]))) do
      i := i + 1;
    if i > High(cand) then begin best := cand[k]; bestArgs := candArgs[k]; nBest := nBest + 1; end;
  end;
  if nBest <> 1 then begin
    CxtWhy := 'ambiguous partial specializations of ' + CtDName[tmpl];
    Result := -2; Exit;
  end;
  Result := best; sargs := bestArgs;
end;

{ the class instance of class template tmpl for targs, memoized. An
  explicit specialization that targs name is the class itself. Otherwise
  the members (and bases) come from the most specialized matching partial
  specialization, with its deduced arguments substituted, or from the
  primary pattern. Member function bodies are not instantiated
  (CxtInstantiate, on use). -1 when the choice is ambiguous (CxtWhy). }
function CxtInstantiateClass(tmpl, targs: Integer): Integer;
var key: AnsiString; i, pat, c, m, nm, l, nl, b, spec, sargs: Integer; params: Integer;
begin
  key := 'class:' + CxtArgsKey(CxtFlatArgs(targs));
  for i := 0 to CxtSpecN - 1 do
    if (CxtSpecTmpl[i] = tmpl) and (CxtSpecKey[i] = key) then begin Result := CxtSpecDecl[i]; Exit; end;
  spec := CxtChooseSpec(tmpl, targs, sargs);
  if spec = -2 then begin Result := -1; Exit; end;
  if (spec >= 0) and (sargs < 0) then begin
    { an explicit specialization is the class itself }
    if CxtSpecN >= Length(CxtSpecTmpl) then begin
      SetLength(CxtSpecTmpl, CxtSpecN * 2 + 16); SetLength(CxtSpecDecl, CxtSpecN * 2 + 16);
      SetLength(CxtSpecKey, CxtSpecN * 2 + 16);
    end;
    CxtSpecTmpl[CxtSpecN] := tmpl; CxtSpecDecl[CxtSpecN] := spec; CxtSpecKey[CxtSpecN] := key;
    CxtSpecN := CxtSpecN + 1;
    Result := spec; Exit;
  end;
  pat := CtDPattern[tmpl];
  if spec >= 0 then pat := spec;   { the members come from the partial specialization }
  c := CtDeclScoped(CtDKind[pat], -1, CtDName[pat], CtDTok[pat], cskClass);
  CtDScope[c] := CtDScope[tmpl];
  CtSParent[CtDInner[c]] := CtDScope[tmpl];
  CtDFlags[c] := CtDFlags[pat] or cdfInstantiated;
  CtDPattern[c] := tmpl; CtDTArgs[c] := targs;
  CtDAbiTags[c] := CtDAbiTags[pat];
  { memoize before the members: they may name the class itself }
  if CxtSpecN >= Length(CxtSpecTmpl) then begin
    SetLength(CxtSpecTmpl, CxtSpecN * 2 + 16); SetLength(CxtSpecDecl, CxtSpecN * 2 + 16);
    SetLength(CxtSpecKey, CxtSpecN * 2 + 16);
  end;
  CxtSpecTmpl[CxtSpecN] := tmpl; CxtSpecDecl[CxtSpecN] := c; CxtSpecKey[CxtSpecN] := key;
  CxtSpecN := CxtSpecN + 1;
  Result := c;
  if pat < 0 then Exit;
  if spec >= 0 then begin
    params := CtDTParams[spec]; CxtPushCtx(params, sargs);
  end else begin
    params := CxtParams(tmpl); CxtPushCtx(params, targs);
  end;
  l := CtDBases[pat];
  if l >= 0 then begin
    nl := CtList(CtListLen(l));
    for i := 0 to CtListLen(l) - 1 do begin
      b := CtListAt(l, i);
      CtListSet(nl, i, CtBase(CxtSubstType(CtBType[b]), CtBAccess[b], CtBVirtual[b]));
    end;
    CtDBases[c] := nl;
  end;
  if CtDInner[pat] >= 0 then begin
    m := CtSFirst[CtDInner[pat]];
    while m >= 0 do begin
      nm := CtDecl(CtDKind[m], CtDInner[c], CtDName[m], CtDTok[m]);
      CtDFlags[nm] := CtDFlags[m] or cdfInstantiated;
      CtDType[nm] := CxtSubstType(CtDType[m]);
      CtDAccess[nm] := CtDAccess[m];
      CtDPattern[nm] := m;          { a member: its pattern is the template's member }
      CtDInner[nm] := CtDInner[m];  { parameters and defaults, until the body is instantiated }
      CtDAbiTags[nm] := CtDAbiTags[m];
      m := CtDNextInScope[m];
    end;
  end;
  CxtPopCtx;
end;

{ ---- partial ordering ([temp.func.order], [temp.deduct.partial]) ---- }


{ can template t2's parameters be deduced from t1's parameter types, with
  t1's template parameters replaced by unique synthesized types? Only the
  first nArgs function parameters (those the call uses) take part. }
function CxtAtLeastAsSpecialized(t1, t2, nArgs: Integer): Boolean;
var params1, params2, synth, i, k, p, pt1, pt2, a, d: Integer;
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
      CtListSet(synth, i, CtArg(2, CtDType[p], -1, -1, -1000000 - CxtSynthN))
    else
      CtListSet(synth, i, CtArg(1, CtTyClass(d), -1, -1, 0));
  end;
  { t2's deduction slots }
  CxtDedN := CtListLen(params2);
  SetLength(CxtDedParam, CxtDedN + 1); SetLength(CxtDedType, CxtDedN + 1);
  SetLength(CxtDedVal, CxtDedN + 1); SetLength(CxtDedHasVal, CxtDedN + 1); SetLength(CxtDedPack, CxtDedN + 1);
  for i := 0 to CxtDedN - 1 do begin
    CxtDedParam[i] := CtListAt(params2, i); CxtDedType[i] := -1;
    CxtDedHasVal[i] := False; CxtDedVal[i] := 0; CxtDedPack[i] := -1;
  end;
  k := CtListLen(CtTList[CtDType[CtDPattern[t1]]]);
  if CtListLen(CtTList[CtDType[CtDPattern[t2]]]) < k then k := CtListLen(CtTList[CtDType[CtDPattern[t2]]]);
  if nArgs < k then k := nArgs;
  for i := 0 to k - 1 do begin
    pt1 := CtListAt(CtTList[CtDType[CtDPattern[t1]]], i);
    pt2 := CtListAt(CtTList[CtDType[CtDPattern[t2]]], i);
    if (CtTKind[pt1] = ctkPack) or (CtTKind[pt2] = ctkPack) then begin
      { a pack is less specialized than anything else in its position }
      if CtTKind[pt2] <> ctkPack then Exit;
      Continue;
    end;
    CxtPushCtx(params1, synth);
    a := CxtSubstType(pt1);
    CxtPopCtx;
    { references and top-level cv do not take part }
    if CtIsRef(a) then a := CtNonRef(a);
    if CtIsRef(pt2) then pt2 := CtNonRef(pt2);
    if not CxtDeduceType(CtUnqual(pt2), CtUnqual(a)) then Exit;
    { a non-dependent P must match exactly }
    if (not CtIsDependent(pt2)) and (CtUnqual(pt2) <> CtUnqual(a)) then Exit;
  end;
  Result := True;
end;

{ [temp.deduct.partial]/9: when both directions succeed, a reference
  parameter whose referred type is more cv-qualified is more specialized }
function CxtRefCvTiebreak(t1, t2, nArgs: Integer): Boolean;
var i, k, p1, p2, c1, c2: Integer; better, worse: Boolean;
begin
  better := False; worse := False;
  k := CtListLen(CtTList[CtDType[CtDPattern[t1]]]);
  if CtListLen(CtTList[CtDType[CtDPattern[t2]]]) < k then k := CtListLen(CtTList[CtDType[CtDPattern[t2]]]);
  if nArgs < k then k := nArgs;
  for i := 0 to k - 1 do begin
    p1 := CtListAt(CtTList[CtDType[CtDPattern[t1]]], i);
    p2 := CtListAt(CtTList[CtDType[CtDPattern[t2]]], i);
    if CtIsRef(p1) and CtIsRef(p2) then begin
      c1 := CtTCv[CtNonRef(p1)]; c2 := CtTCv[CtNonRef(p2)];
      if (c1 <> c2) and ((c2 and not c1) = 0) then better := True;
      if (c1 <> c2) and ((c1 and not c2) = 0) then worse := True;
    end;
  end;
  Result := better and not worse;
end;

function CxtMoreSpecialized(t1, t2, nArgs: Integer): Boolean;
var a, b: Boolean;
begin
  a := CxtAtLeastAsSpecialized(t1, t2, nArgs);
  b := CxtAtLeastAsSpecialized(t2, t1, nArgs);
  if a and b then Result := CxtRefCvTiebreak(t1, t2, nArgs)
  else Result := a and not b;
end;
