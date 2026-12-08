{ ============================================================================
  cxx_abi_bridge.inc -- from the C++17 frontend's model (cxx_ast.inc) to the
  Itanium ABI unit (cxx_abi.inc). Include after both.

  The frontend asks:
    CxbSymbol(d, variant)   the linker symbol of decl d: a function, a
                            variable or a static data member. variant picks a
                            constructor or destructor flavour ('1' complete,
                            '2' base, '0' deleting); '' for anything else.
    CxbVtableSymbol(cls)    _ZTV<class>, and CxbTypeinfoSymbol for _ZTI.
  CxbErr is non-empty after a call that met something the ABI unit cannot
  spell yet (a decltype in a signature, a dependent name); the symbol is then
  not to be used. CtDMangled caches the default-variant symbol.

  The mapping is one to one: every decl in a scope chain becomes one CxaName,
  every Ct type one Cxa type, both memoized (Ct types are interned, so a type
  handle is its identity).

  Conventions this file assumes of the parser (frontend, workstream A):
  - an operator function's CtDName is 'operator' followed by its token
    spelling: 'operator+', 'operator()', 'operator[]', 'operator new',
    'operator delete[]', 'operator""_x' is not supported yet;
  - a conversion function has cdfConv and its target in the return type;
  - constructors and destructors carry cdfCtor / cdfDtor;
  - the anonymous namespace is a cdkNamespace with an empty name;
  - a function template specialization is a decl with CtDPattern = the
    template (cdkTemplate) and CtDTArgs = its arguments; the template's
    CtDPattern is the templated decl, whose CtDType keeps ctkTParam types.
  ============================================================================ }

var
  CxbErr: AnsiString = '';
  CxbDeclMemo: array of Integer;     { CtD -> CxaName, -1 not yet }
  CxbTypeMemo: array of Integer;     { CtT -> Cxa type, -1 not yet }
  CxbLocalMemo: array of Integer;    { function CtD -> its cxnLocal node }

function CxbCode(b: Integer): AnsiString;
begin
  case b of
    ctbVoid: Result := 'v';     ctbBool: Result := 'b';      ctbChar: Result := 'c';
    ctbSChar: Result := 'a';    ctbUChar: Result := 'h';     ctbWChar: Result := 'w';
    ctbChar16: Result := 'Ds';  ctbChar32: Result := 'Di';   ctbChar8: Result := 'Du';
    ctbShort: Result := 's';    ctbUShort: Result := 't';    ctbInt: Result := 'i';
    ctbUInt: Result := 'j';     ctbLong: Result := 'l';      ctbULong: Result := 'm';
    ctbLLong: Result := 'x';    ctbULLong: Result := 'y';    ctbInt128: Result := 'n';
    ctbUInt128: Result := 'o';  ctbFloat: Result := 'f';     ctbDouble: Result := 'd';
    ctbLDouble: Result := 'e';  ctbNullptr: Result := 'Dn';  ctbFloat128: Result := 'g';
  else
    Result := '?';
  end;
end;

{ operator spellings -> the ABI's two-letter codes }
function CxbOpCode(const sp: AnsiString): AnsiString;
begin
  if sp = 'new' then Result := 'nw' else if sp = 'new[]' then Result := 'na'
  else if sp = 'delete' then Result := 'dl' else if sp = 'delete[]' then Result := 'da'
  else if sp = '+' then Result := 'pl' else if sp = '-' then Result := 'mi'
  else if sp = '*' then Result := 'ml' else if sp = '/' then Result := 'dv'
  else if sp = '%' then Result := 'rm' else if sp = '&' then Result := 'an'
  else if sp = '|' then Result := 'or' else if sp = '^' then Result := 'eo'
  else if sp = '=' then Result := 'aS' else if sp = '+=' then Result := 'pL'
  else if sp = '-=' then Result := 'mI' else if sp = '*=' then Result := 'mL'
  else if sp = '/=' then Result := 'dV' else if sp = '%=' then Result := 'rM'
  else if sp = '&=' then Result := 'aN' else if sp = '|=' then Result := 'oR'
  else if sp = '^=' then Result := 'eO' else if sp = '<<' then Result := 'ls'
  else if sp = '>>' then Result := 'rs' else if sp = '<<=' then Result := 'lS'
  else if sp = '>>=' then Result := 'rS' else if sp = '==' then Result := 'eq'
  else if sp = '!=' then Result := 'ne' else if sp = '<' then Result := 'lt'
  else if sp = '>' then Result := 'gt' else if sp = '<=' then Result := 'le'
  else if sp = '>=' then Result := 'ge' else if sp = '<=>' then Result := 'ss'
  else if sp = '!' then Result := 'nt' else if sp = '&&' then Result := 'aa'
  else if sp = '||' then Result := 'oo' else if sp = '++' then Result := 'pp'
  else if sp = '--' then Result := 'mm' else if sp = ',' then Result := 'cm'
  else if sp = '->*' then Result := 'pm' else if sp = '->' then Result := 'pt'
  else if sp = '()' then Result := 'cl' else if sp = '[]' then Result := 'ix'
  else if sp = '~' then Result := 'co'
  else Result := '';
end;

function CxbTrim(const s: AnsiString): AnsiString;
var a, b: Integer;
begin
  a := 1; b := Length(s);
  while (a <= b) and (s[a] = ' ') do a := a + 1;
  while (b >= a) and (s[b] = ' ') do b := b - 1;
  Result := Copy(s, a, b - a + 1);
end;

function CxbMemoGet(var memo: array of Integer; i: Integer): Integer;
begin
  if (i < 0) or (i >= Length(memo)) then Result := -1 else Result := memo[i];
end;

procedure CxbGrow;
var i, o: Integer;
begin
  if Length(CxbDeclMemo) < CtDN then begin
    o := Length(CxbDeclMemo);
    SetLength(CxbDeclMemo, CtDN + 64); SetLength(CxbLocalMemo, CtDN + 64);
    for i := o to Length(CxbDeclMemo) - 1 do begin CxbDeclMemo[i] := -1; CxbLocalMemo[i] := -1; end;
  end;
  if Length(CxbTypeMemo) < CtTN_ then begin
    o := Length(CxbTypeMemo);
    SetLength(CxbTypeMemo, CtTN_ + 64);
    for i := o to Length(CxbTypeMemo) - 1 do CxbTypeMemo[i] := -1;
  end;
end;

function CxbType(t: Integer): Integer; forward;
function CxbDeclName(d: Integer): Integer; forward;

function CxbTypeList(l: Integer): Integer;
var i: Integer;
begin
  Result := CxaList(CtListLen(l));
  for i := 0 to CtListLen(l) - 1 do CxaListSet(Result, i, CxbType(CtListAt(l, i)));
end;

function CxbArgList(l: Integer): Integer;
var i, a, r: Integer;
begin
  Result := CxaList(CtListLen(l));
  for i := 0 to CtListLen(l) - 1 do begin
    a := CtListAt(l, i);
    case CtAKind[a] of
      1: r := CxaArgType(CxbType(CtAType[a]));
      2: if CtADecl[a] >= 0 then begin
           { a value naming an entity: &f, &v (a reference parameter binds without &) }
           if CtDKind[CtADecl[a]] = cdkFunc then r := CxaArgAddrOf(CxbDeclName(CtADecl[a]), CxbType(CtDType[CtADecl[a]]))
           else r := CxaArgAddrOf(CxbDeclName(CtADecl[a]), -1);
         end else
           r := CxaArgLit(CxbType(CtAType[a]), CtAVal[a]);
      3: r := CxaArgTemplate(CxbDeclName(CtADecl[a]));
      4: r := CxaArgPackOf(CxbArgList(CtAType[a]));
    else
      begin CxbErr := 'template argument kind ' + CxaIntStr(CtAKind[a]); r := CxaArgType(CxaTyBuiltin('?')); end;
    end;
    CxaListSet(Result, i, r);
  end;
end;

function CxbType(t: Integer): Integer;
var r: Integer;
begin
  CxbGrow;
  r := CxbMemoGet(CxbTypeMemo, t);
  if r >= 0 then begin Result := r; Exit; end;
  case CtTKind[t] of
    ctkBuiltin: r := CxaTyBuiltin(CxbCode(CtTB[t]));
    ctkPtr:   r := CxaTyPtr(CxbType(CtTSub[t]));
    ctkLRef:  r := CxaTyLRef(CxbType(CtTSub[t]));
    ctkRRef:  r := CxaTyRRef(CxbType(CtTSub[t]));
    ctkPack:  r := CxaTyPack(CxbType(CtTSub[t]));
    ctkArray: if CtTN[t] < 0 then begin CxbErr := 'array of unknown bound'; r := CxaTyArray(0, CxbType(CtTSub[t])); end
              else r := CxaTyArray(CtTN[t], CxbType(CtTSub[t]));
    ctkFunc: begin
      r := CxaTyFunc(CxbType(CtTSub[t]), CxbTypeList(CtTList[t]), (CtTFlags[t] and ctfVariadic) <> 0);
      CxaTRefQ[r] := CtTRefQ[t];
      CxaTNoexcept[r] := (CtTFlags[t] and ctfNoexcept) <> 0;
    end;
    ctkClass, ctkEnum: r := CxaTyNamed(CxbDeclName(CtTDecl[t]));
    ctkMemPtr: r := CxaTyMemPtr(CxbType(CtTSub2[t]), CxbType(CtTSub[t]));
    ctkTParam: r := CxaTyTParam(CtDIndex[CtTDecl[t]]);
    ctkSpecial: begin
      r := CxaName(CxaNParent[CxbDeclName(CtTDecl[t])], cxnClass, CtDName[CtTDecl[t]]);
      CxaNTags[r] := CxaNTags[CxbDeclName(CtTDecl[t])];
      CxaNameArgs(r, CxbArgList(CtTList[t]));
      r := CxaTyNamed(r);
    end;
  else
    begin
      CxbErr := 'type kind ' + CxaIntStr(CtTKind[t]) + ' (' + CtTypeStr(t) + ')';
      r := CxaTyBuiltin('?');
    end;
  end;
  { cv after the shape: a member function type keeps its cv on the F..E }
  if (CtTCv[t] <> 0) and (CtTKind[t] <> ctkFunc) then r := CxaTyCV(r, CtTCv[t])
  else if CtTKind[t] = ctkFunc then CxaTCV[r] := CtTCv[t];
  CxbGrow;
  CxbTypeMemo[t] := r;
  Result := r;
end;

{ the CxaName of the scope s: -1 for the global namespace; a function body
  (any block inside it) is that function's cxnLocal node }
function CxbScopeName(s: Integer): Integer;
var o, f: Integer;
begin
  Result := -1;
  while (s >= 0) and ((CtSKind[s] = cskTemplate) or (CtSKind[s] = cskEnum)) do s := CtSParent[s];
  if s < 0 then Exit;
  if (CtSKind[s] = cskBlock) or (CtSKind[s] = cskFunc) then begin
    while (s >= 0) and (CtSKind[s] <> cskFunc) do s := CtSParent[s];
    if s < 0 then Exit;
    f := CtSOwner[s];
    CxbGrow;
    Result := CxbMemoGet(CxbLocalMemo, f);
    if Result < 0 then begin
      Result := CxaLocalScope(CxbDeclName(f), CxbType(CtDType[f]));
      CxbLocalMemo[f] := Result;
    end;
    Exit;
  end;
  o := CtSOwner[s];
  if o >= 0 then Result := CxbDeclName(o);
end;

function CxbIsAnonNs(d: Integer): Boolean;
begin
  Result := (CtDKind[d] = cdkNamespace) and (CtDName[d] = '');
end;

{ the decl whose type and name a template specialization mangles with }
function CxbPatternOf(d: Integer): Integer;
begin
  Result := d;
  if (CtDPattern[d] >= 0) and (CtDKind[CtDPattern[d]] = cdkTemplate) and (CtDPattern[CtDPattern[d]] >= 0) then
    Result := CtDPattern[CtDPattern[d]];
end;

function CxbDeclName(d: Integer): Integer;
var parent, kind, r, s, p, ctx, call: Integer; id, tags, cur: AnsiString; fl: Int64;
begin
  CxbGrow;
  r := CxbMemoGet(CxbDeclMemo, d);
  if r >= 0 then begin Result := r; Exit; end;
  fl := CtDFlags[d];
  parent := CxbScopeName(CtDScope[d]);
  id := CtDName[d];
  kind := cxnFunc;
  case CtDKind[d] of
    cdkNamespace: begin
      kind := cxnNamespace;
      if id = '' then id := '_GLOBAL__N_1';
    end;
    cdkClass, cdkUnion, cdkEnum: kind := cxnClass;
    cdkVar, cdkField: kind := cxnVar;
    cdkFunc: kind := cxnFunc;
    cdkTemplate: begin
      { a template names its pattern }
      Result := CxbDeclName(CtDPattern[d]); CxbDeclMemo[d] := Result; Exit;
    end;
  end;
  if (fl and cdfClosure) <> 0 then begin
    kind := cxnLambda;
    ctx := CtDLambdaCtx[d];
    if (ctx >= 0) and ((CtDKind[ctx] = cdkVar) or (CtDKind[ctx] = cdkField)) then parent := CxbDeclName(ctx);
  end else if (kind = cxnClass) and (id = '') then kind := cxnUnnamed;
  if kind = cxnFunc then begin
    if (fl and cdfCtor) <> 0 then begin kind := cxnRaw; id := 'C1'; end
    else if (fl and cdfDtor) <> 0 then begin kind := cxnRaw; id := 'D1'; end
    else if (fl and cdfConv) <> 0 then kind := cxnConv
    else if (Copy(id, 1, 8) = 'operator') and (CxbOpCode(CxbTrim(Copy(id, 9, MaxInt))) <> '') then begin
      kind := cxnRaw; id := CxbOpCode(CxbTrim(Copy(id, 9, MaxInt)));
    end;
  end;
  r := CxaName(parent, kind, id);
  CxbDeclMemo[d] := r;
  if kind = cxnConv then CxaNTy[r] := CxbType(CtTSub[CtDType[CxbPatternOf(d)]]);
  if kind = cxnLambda then begin
    call := CtLookupHere(CtDInner[d], 'operator()');
    if call >= 0 then CxaNTy[r] := CxbType(CtDType[call])
    else begin CxbErr := 'a closure without operator()'; CxaNTy[r] := CxaTyFunc(CxaTyBuiltin('v'), CxaList(0), False); end;
  end;
  if (kind = cxnLambda) or (kind = cxnUnnamed) then begin
    if CtDSeq[d] > 0 then CxaNDisc[r] := CtDSeq[d];
  end else
    CxaNDisc[r] := CtDDisc[d];
  { ABI tags }
  tags := CtDAbiTags[d];
  while tags <> '' do begin
    p := Pos(',', tags);
    if p = 0 then begin cur := tags; tags := ''; end
    else begin cur := Copy(tags, 1, p - 1); tags := Copy(tags, p + 1, MaxInt); end;
    CxaNameTag(r, CxbTrim(cur));
  end;
  { internal linkage at namespace scope: static, or inside the anonymous namespace }
  if (kind = cxnFunc) or (kind = cxnVar) then begin
    s := CtDScope[d];
    while (s >= 0) and (CtSKind[s] = cskTemplate) do s := CtSParent[s];
    if (s >= 0) and (CtSKind[s] = cskNamespace) then begin
      if (fl and cdfStatic) <> 0 then CxaNInternal[r] := True;
      if (CtSOwner[s] >= 0) and CxbIsAnonNs(CtSOwner[s]) then CxaNInternal[r] := True;
    end;
  end;
  { a specialization: its template arguments }
  if CtDTArgs[d] >= 0 then CxaNameArgs(r, CxbArgList(CtDTArgs[d]));
  Result := r;
end;

{ the symbol of a function, variable or static data member }
function CxbSymbol(d: Integer; const variant: AnsiString): AnsiString;
var n, ft, pat: Integer; fl: Int64;
begin
  CxbErr := '';
  if (variant = '') and (CtDMangled[d] <> '') then begin Result := CtDMangled[d]; Exit; end;
  fl := CtDFlags[d];
  if ((fl and cdfExternC) <> 0) or ((CtDKind[d] = cdkFunc) and (CtDName[d] = 'main')
     and (CxbScopeName(CtDScope[d]) < 0)) then begin
    Result := CtDName[d]; CtDMangled[d] := Result; Exit;
  end;
  n := CxbDeclName(d);
  if CtDKind[d] = cdkFunc then begin
    if (variant <> '') and (CxaNKind[n] = cxnRaw) then begin
      n := CxaName(CxaNParent[n], cxnRaw, Copy(CxaNIdent[n], 1, 1) + variant);
    end;
    pat := CxbPatternOf(d);
    ft := CxbType(CtDType[pat]);
    Result := CxaMangleFunc(n, CxaTList[ft], CxaTSub[ft], CxaTCV[ft], CxaTRefQ[ft], CxaTVariadic[ft]);
  end else
    Result := CxaMangleVar(n, CxbType(CtDType[d]));
  if (variant = '') and (CxbErr = '') then CtDMangled[d] := Result;
end;

function CxbVtableSymbol(cls: Integer): AnsiString;
begin
  CxbErr := '';
  Result := CxaMangleSpecial('TV', CxaTyNamed(CxbDeclName(cls)));
end;

function CxbTypeinfoSymbol(t: Integer): AnsiString;
begin
  CxbErr := '';
  Result := CxaMangleSpecial('TI', CxbType(t));
end;
