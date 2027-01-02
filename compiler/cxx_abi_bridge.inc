{ ============================================================================
  cxx_abi_bridge.inc -- from the C++17 frontend's model (cxx_ast.inc) to the
  Itanium ABI unit (cxx_abi.inc). Include after both.

  The frontend asks:
    CxbSymbol(d, variant)   the linker symbol of decl d: a function, a
                            variable or a static data member. variant picks a
                            constructor or destructor flavour ('1' complete,
                            '2' base, '0' deleting); '' for anything else.
    CxbVtableSymbol(cls)    _ZTV<class>, and CxbTypeinfoSymbol for _ZTI.
    CxbLayout, CxbVtable, CxbVirtSlot ...   class layout and vtables; see
                            the second part of this file.
    CxbVTT, CxbCtorVtable   VTTs and construction vtables; the third part.
  CxbErr is non-empty after a call that met something the ABI unit cannot
  spell yet (a decltype in a signature, a dependent name); the symbol is then
  not to be used. CtDMangled caches the default-variant symbol.

  The mapping is one to one: every decl in a scope chain becomes one CxaName,
  every Ct type one Cxa type, both memoized (Ct types are interned, so a type
  handle is its identity).

  Conventions this file assumes of the parser (frontend, workstream A):
  - an operator function's CtDName is 'operator' followed by its token
    spelling: 'operator+', 'operator()', 'operator[]', 'operator new',
    'operator delete[]', 'operator""_x' (a literal operator, li2_x);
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
    SetLength(CxbDeclMemo, CtDN + CtDN div 2 + 64); SetLength(CxbLocalMemo, CtDN + CtDN div 2 + 64);
    for i := o to Length(CxbDeclMemo) - 1 do begin CxbDeclMemo[i] := -1; CxbLocalMemo[i] := -1; end;
  end;
  if Length(CxbTypeMemo) < CtTN_ then begin
    o := Length(CxbTypeMemo);
    SetLength(CxbTypeMemo, CtTN_ + CtTN_ div 2 + 64);
    for i := o to Length(CxbTypeMemo) - 1 do CxbTypeMemo[i] := -1;
  end;
end;

function CxbType(t: Integer): Integer; forward;
function CxbSizeAlign(t: Integer; var size, align: Integer): Boolean; forward;
function CxbDeclName(d: Integer): Integer; forward;
function CxbResolvedCallee(n: Integer): Integer; forward;

{ the name of declaration d in a mangled name. crtl's va_list element,
  struct __pxx_va_elem, is the x86-64 psABI's __va_list_tag: a function
  taking a va_list mangles as g++'s (diagnostic_impl's PA1_13__va_list_tag),
  or a pxx object and a g++ object of gcc do not link }
function CxbAbiIdent(d: Integer): AnsiString;
begin
  Result := CtDName[d];
  if (Result = '__pxx_va_elem') and ((CtDScope[d] < 0) or (CtSKind[CtDScope[d]] = cskNamespace)) then
    Result := '__va_list_tag';
end;
function CxbArgList(l: Integer): Integer; forward;

var
  { the scope unresolved names in a signature's expressions are looked up
    in: the parameter scope of the function being mangled }
  CxbExprScope: Integer = -1;

{ the position of parameter d among its function's parameters }
function CxbParamIndex(d: Integer): Integer;
var m: Integer;
begin
  Result := 0;
  m := CtSFirst[CtDScope[d]];
  while (m >= 0) and (m <> d) do begin
    if CtDKind[m] = cdkParam then Result := Result + 1;
    m := CtDNextInScope[m];
  end;
end;

{ does expression n mention a parameter pack (a function parameter pack,
  a template parameter pack)? Decides which side of a binary fold is the pack }
function CxbMentionsPack(n: Integer): Boolean;
var d, k: Integer;
begin
  Result := False;
  if n < 0 then Exit;
  if CtNKind[n] = cnkName then begin
    d := CtNDecl[n];
    if (d < 0) and (CtNQual[n] = -1) and (CxbExprScope >= 0) then d := CtLookup(CxbExprScope, CtNStr[n]);
    if d >= 0 then
      Result := ((CtDKind[d] = cdkParam) and (CtDType[d] >= 0) and (CtTKind[CtDType[d]] = ctkPack)) or
                (((CtDKind[d] = cdkTTypeParm) or (CtDKind[d] = cdkTValueParm)) and ((CtDFlags[d] and cdfPack) <> 0));
    Exit;
  end;
  if CtNKind[n] = cnkPackExpand then Exit;   { already expanded }
  Result := CxbMentionsPack(CtNA[n]) or CxbMentionsPack(CtNB[n]) or CxbMentionsPack(CtNC[n]);
  k := CtNKid[n];
  while (k >= 0) and not Result do begin Result := CxbMentionsPack(k); k := CtNNext[k]; end;
end;

{ a double's (or, isFloat, a float's) IEEE bits as lowercase hex, as g++
  writes a floating literal in a mangled name: 1.5 -> 3ff8000000000000.
  Normal numbers and zero. }
function CxbFloatHex(v: Double; isFloat: Boolean): AnsiString;
const digs = '0123456789abcdef';
var bits: Int64; m: Double; e, i, nd, top: Integer; neg: Boolean;
begin
  neg := v < 0;
  if neg then m := -v else m := v;
  bits := 0;
  if m <> 0 then begin
    e := 0;
    while m >= 2 do begin m := m / 2; e := e + 1; end;
    while m < 1 do begin m := m * 2; e := e - 1; end;
    m := m - 1;
    if isFloat then bits := (Int64(e + 127) shl 23) or Round(m * 8388608.0)
    else bits := (Int64(e + 1023) shl 52) or Round(m * 4503599627370496.0);
  end;
  { the sign bit is the top digit's 8, added without shifting a negative }
  if isFloat then nd := 8 else nd := 16;
  Result := '';
  for i := 1 to nd do begin
    top := bits and 15;
    if (i = nd) and neg then top := top + 8;
    Result := digs[top + 1] + Result;
    bits := bits div 16;
  end;
end;

{ the AST children of n as a list of ABI expressions }
function CxbExpr(n: Integer): Integer; forward;
function CxbKidExprs(n: Integer): Integer;
var k, i, l: Integer;
begin
  i := 0; k := CtNKid[n];
  while k >= 0 do begin i := i + 1; k := CtNNext[k]; end;
  l := CxaList(i);
  i := 0; k := CtNKid[n];
  while k >= 0 do begin CxaListSet(l, i, CxbExpr(k)); i := i + 1; k := CtNNext[k]; end;
  Result := l;
end;

{ the ABI expression for AST expression n (a decltype operand or a template
  argument in a dependent signature) }
function CxbExpr(n: Integer): Integer;
var d, k, l, i, t: Integer; op: AnsiString;
begin
  Result := -1;
  case CtNKind[n] of
    cnkFloatLit: begin
      t := CtNType[n];
      if t < 0 then t := CtTBuiltin[ctbDouble];
      Result := CxaExFloatLit(CxbType(t), CxbFloatHex(CtNFVal[n], (CtTKind[t] = ctkBuiltin) and (CtTB[t] = ctbFloat)));
    end;
    cnkFold: begin
      op := CxaOpCode(CtNOp[n], 2);
      if op = '' then begin CxbErr := 'fold over ' + CtNOp[n]; op := '?'; end;
      if CtNIVal[n] = 1 then Result := CxaExFold(0, op, CxbExpr(CtNA[n]), -1)          { ( ... op e ) }
      else if CtNB[n] < 0 then Result := CxaExFold(1, op, CxbExpr(CtNA[n]), -1)        { ( e op ... ) }
      else if CxbMentionsPack(CtNA[n]) then
        Result := CxaExFold(3, op, CxbExpr(CtNA[n]), CxbExpr(CtNB[n]))                  { ( e op ... op i ) }
      else
        Result := CxaExFold(2, op, CxbExpr(CtNA[n]), CxbExpr(CtNB[n]));                 { ( i op ... op e ) }
    end;
    cnkNew: begin
      t := CxbType(CtNType2[n]);
      if CtNA[n] >= 0 then begin
        if CtNKind[CtNA[n]] = cnkIntLit then t := CxaTyArray(CtNIVal[CtNA[n]], t)
        else CxbErr := 'new of an array with a dependent bound in a signature';
      end;
      l := -1;
      if ((CtNIVal[n] and 4) <> 0) and (CtNList[n] >= 0) then l := CxbKidExprs(CtNList[n]);
      k := -1;
      if (CtNIVal[n] and 3) <> 0 then begin
        if ((CtNIVal[n] and 2) <> 0) and (CtNKid[n] >= 0) and (CtNKind[CtNKid[n]] = cnkInitList) and
           (CtNNext[CtNKid[n]] < 0) then k := CxbKidExprs(CtNKid[n])
        else k := CxbKidExprs(n);
      end;
      Result := CxaExNewE(t, l, k, CtNA[n] >= 0, (CtNIVal[n] and 2) <> 0);
    end;
    cnkDelete: Result := CxaExDelete(CxbExpr(CtNA[n]), CtNIVal[n] = 1);
    cnkThrow: if CtNA[n] < 0 then Result := CxaExThrow(-1) else Result := CxaExThrow(CxbExpr(CtNA[n]));
    cnkInitList: Result := CxaExBraced(-1, CxbKidExprs(n));
    cnkComma:
      { a parenthesized marker (A = -1) is the expression itself }
      if CtNA[n] < 0 then Result := CxbExpr(CtNB[n])
      else Result := CxaExBinary('cm', CxbExpr(CtNA[n]), CxbExpr(CtNB[n]));
    cnkAssign: begin
      op := CxaOpCode(CtNOp[n], 2);
      if op = '' then begin CxbErr := 'operator ' + CtNOp[n] + ' in an expression'; op := '?'; end;
      Result := CxaExBinary(op, CxbExpr(CtNA[n]), CxbExpr(CtNB[n]));
    end;
    cnkAlignof:
      if CtNA[n] >= 0 then Result := CxaExAlignofExpr(CxbExpr(CtNA[n]))
      else Result := CxaExAlignofType(CxbType(CtNType2[n]));
    cnkNoexcept: Result := CxaExNoexcept(CxbExpr(CtNA[n]));
    { nullptr in an expression: LDnE (g++; a call's argument in a trailing
      decltype, nlohmann's json_pointer::object_member_impl
      emplace_hint (..., key, nullptr), was 1?, a C-stage stray token) }
    cnkNullptr: Result := CxaExLit(CxaTyBuiltin('Dn'), 0);
    { "ab" is a braced const char[3], its bytes as numbers, trailing zeros left out }
    cnkStrLit: if CtNIVal[n] <= 1 then begin
      t := CxaTyCV(CxbType(CtTBuiltin[ctbChar]), 1);
      d := Length(CtNStr[n]);
      k := d;
      while (k > 0) and (CtNStr[n][k] = #0) do k := k - 1;
      l := CxaList(k);
      for i := 1 to k do CxaListSet(l, i - 1, CxaExLit(t, Ord(CtNStr[n][i])));
      Result := CxaExBraced(CxaTyArray(d + 1, t), l);
    end
    else CxbErr := 'a wide string literal in an expression';
    cnkIntLit, cnkCharLit, cnkBoolLit: begin
      t := CtNType[n];
      if t < 0 then begin
        if CtNKind[n] = cnkBoolLit then t := CtTBuiltin[ctbBool]
        else if CtNKind[n] = cnkCharLit then t := CtTBuiltin[ctbChar]
        else t := CtTBuiltin[ctbInt];
      end;
      Result := CxaExLit(CxbType(t), CtNIVal[n]);
    end;
    cnkName: begin
      if CtNQual[n] = -2 then begin
        l := -1;
        if CtNTArgs[n] >= 0 then l := CxbArgList(CtNTArgs[n]);
        Result := CxaExScoped(CxbType(CtNType2[n]), CtNStr[n], l);
        Exit;
      end;
      d := CtNDecl[n];
      if (d < 0) and (CtNQual[n] = -1) and (CxbExprScope >= 0) then d := CtLookup(CxbExprScope, CtNStr[n]);
      if (d >= 0) and (CtDKind[d] = cdkParam) then Result := CxaExFParam(CxbParamIndex(d))
      else if (d >= 0) and (CtDKind[d] = cdkTValueParm) then Result := CxaExTParam(CtDIndex[d])
      else begin
        l := -1;
        if CtNTArgs[n] >= 0 then l := CxbArgList(CtNTArgs[n]);
        Result := CxaExName(CtNStr[n], l);
      end;
    end;
    cnkUnary, cnkBinary: begin
      if CtNKind[n] = cnkUnary then op := CxaOpCode(CtNOp[n], 1) else op := CxaOpCode(CtNOp[n], 2);
      if op = '' then begin CxbErr := 'operator ' + CtNOp[n] + ' in an expression'; op := '?'; end;
      { a prefix ++/-- is written with a _ }
      if (CtNKind[n] = cnkUnary) and ((op = 'pp') or (op = 'mm')) and (CtNIVal[n] <> 1) then op := op + '_';
      if CtNKind[n] = cnkUnary then Result := CxaExUnary(op, CxbExpr(CtNA[n]))
      else Result := CxaExBinary(op, CxbExpr(CtNA[n]), CxbExpr(CtNB[n]));
    end;
    cnkCall: begin
      i := 0; k := CtNKid[n];
      while k >= 0 do begin i := i + 1; k := CtNNext[k]; end;
      l := CxaList(i);
      i := 0; k := CtNKid[n];
      while k >= 0 do begin CxaListSet(l, i, CxbExpr(k)); i := i + 1; k := CtNNext[k]; end;
      { an unqualified callee naming one function that is no template,
        no argument depending on a type: resolved where the template is
        defined, g++ writes the function (`decltype (f ("", sizeof (T)))`
        is cl L_Z1fPKclE ...) }
      d := CxbResolvedCallee(n);
      if d >= 0 then Result := CxaExCall(CxaExEntity(CxbDeclName(d), CxbType(CtDType[d])), l)
      else Result := CxaExCall(CxbExpr(CtNA[n]), l);
    end;
    cnkMember: Result := CxaExMember(CxbExpr(CtNA[n]), CtNStr[n], CtNIVal[n] = 1);
    cnkIndex: Result := CxaExBinary('ix', CxbExpr(CtNA[n]), CxbExpr(CtNB[n]));
    cnkCond: begin
      l := CxaList(3);
      CxaListSet(l, 0, CxbExpr(CtNA[n])); CxaListSet(l, 1, CxbExpr(CtNB[n])); CxaListSet(l, 2, CxbExpr(CtNC[n]));
      Result := CxaExCond(l);
    end;
    cnkPackExpand: Result := CxaExPackExp(CxbExpr(CtNA[n]));
    cnkSizeofPack: begin
      { sizeof...(P): P a template parameter pack or a function parameter pack }
      d := -1;
      if CxbExprScope >= 0 then d := CtLookup(CxbExprScope, CtNStr[n]);
      if (d >= 0) and (CtDKind[d] = cdkParam) then Result := CxaExSizeofPack(CxaExFParam(CxbParamIndex(d)))
      else if (d >= 0) and ((CtDKind[d] = cdkTTypeParm) or (CtDKind[d] = cdkTValueParm)) then
        Result := CxaExSizeofPack(CxaExTParam(CtDIndex[d]))
      else begin
        CxbErr := 'sizeof... of ' + CtNStr[n] + ', not a parameter pack';
        Result := CxaExName(CtNStr[n], -1);
      end;
    end;
    cnkSizeof:
      if CtNA[n] >= 0 then Result := CxaExSizeofExpr(CxbExpr(CtNA[n]))
      else Result := CxaExSizeofType(CxbType(CtNType2[n]));
    cnkCast: begin
      case CtNIVal[n] of
        1: op := 'sc'; 2: op := 'cc'; 3: op := 'rc'; 4: op := 'dc';
      else
        op := 'cv';
      end;
      if (CtNIVal[n] = 5) and (CtNA[n] < 0) then begin
        { T(args) / T{args}: the parser keeps the operands as kids }
        if (CtNKid[n] >= 0) and (CtNKind[CtNKid[n]] = cnkInitList) and (CtNNext[CtNKid[n]] < 0) then
          Result := CxaExBraced(CxbType(CtNType[n]), CxbKidExprs(CtNKid[n]))
        else
          Result := CxaExCast('cv', CxbType(CtNType[n]), CxbKidExprs(n));
        Exit;
      end;
      l := CxaList(1); CxaListSet(l, 0, CxbExpr(CtNA[n]));
      Result := CxaExCast(op, CxbType(CtNType[n]), l);
    end;
    cnkTypeExpr: Result := CxaExSizeofType(CxbType(CtNType2[n]));   { not reached in a valid signature }
  else
    CxbErr := 'expression kind ' + CxaIntStr(CtNKind[n]) + ' in a signature';
    Result := CxaExName('?', -1);
  end;
end;

{ a function's parameter types: a parameter's top-level cv is not part of
  the function's type ([dcl.fct]/5), so it is not mangled:
  _List_node_base::_M_hook(_List_node_base* const) is _M_hookEPS0_ in
  libstdc++.so, not ..EKPS0_ }
function CxbTypeList(l: Integer): Integer;
var i: Integer;
begin
  Result := CxaList(CtListLen(l));
  for i := 0 to CtListLen(l) - 1 do CxaListSet(Result, i, CxbType(CtUnqual(CtListAt(l, i))));
end;

var CxbInPack: Boolean = False;   { CxbArgList is mangling a pack's elements }

function CxbArgList(l: Integer): Integer;
var i, a, r, f, t, packTy: Integer; sp: Boolean;
begin
  Result := CxaList(CtListLen(l));
  { a pack's elements all have the pack parameter's type: one computed in
    the expansion (gtest's MakeIndexSequence, `IndexSequence<I...,
    (sizeofT + I)..., 2 * sizeofT>`) had none and mangled as L?24E, so the
    generated C had a struct name with a `?` in it }
  packTy := -1;
  sp := CxbInPack;
  CxbInPack := False;
  if sp then
    for i := 0 to CtListLen(l) - 1 do begin
      a := CtListAt(l, i);
      if (packTy < 0) and (CtAKind[a] = 2) and (CtAType[a] >= 0) and not CtIsDependent(CtAType[a]) then
        packTy := CtAType[a];
    end;
  for i := 0 to CtListLen(l) - 1 do begin
    a := CtListAt(l, i);
    { a constant expression is its value: int_hash<int, 0, -1> inside
      hash_map's arguments is Lin1E as g++ has it, not X ngLi1E E (gcc's
      call_summary map_hash); only a dependent one stays an expression }
    if (CtAKind[a] = 2) and (CtADecl[a] < 0) and (CtANode[a] >= 0) and (CtNKind[CtANode[a]] <> cnkIntLit) and
       (CtNKind[CtANode[a]] <> cnkBoolLit) and (CtNKind[CtANode[a]] <> cnkCharLit) then
    begin
      f := CxtFoldArg(a);
      if (f <> a) and (CtANode[f] >= 0) and (CtNKind[CtANode[f]] = cnkIntLit) and (CtADecl[f] < 0) and
         (CtAType[f] >= 0) and not CtIsDependent(CtAType[f]) then a := f;
    end;
    case CtAKind[a] of
      1: r := CxaArgType(CxbType(CtAType[a]));
      2: if (CtADecl[a] >= 0) and (CtDKind[CtADecl[a]] = cdkTValueParm) then
           r := CxaArgExpr(CxaExTParam(CtDIndex[CtADecl[a]]))
         else if (CtADecl[a] < 0) and (CtANode[a] >= 0) and (CtNKind[CtANode[a]] <> cnkIntLit) and
                 (CtNKind[CtANode[a]] <> cnkBoolLit) and (CtNKind[CtANode[a]] <> cnkCharLit) then
           { an expression in a dependent signature: X...E }
           r := CxaArgExpr(CxbExpr(CtANode[a]))
         else if CtADecl[a] >= 0 then begin
           { a value naming an entity: &f, &v (a reference parameter binds without &) }
           if CtDKind[CtADecl[a]] = cdkFunc then r := CxaArgAddrOf(CxbDeclName(CtADecl[a]), CxbType(CtDType[CtADecl[a]]))
           else r := CxaArgAddrOf(CxbDeclName(CtADecl[a]), -1);
         end else begin
           t := CtAType[a];
           if (t < 0) and (CtANode[a] >= 0) and (CtNType[CtANode[a]] >= 0) then t := CtUnqual(CtNType[CtANode[a]]);
           if t < 0 then t := packTy;
           r := CxaArgLit(CxbType(t), CtAVal[a]);
         end;
      3: r := CxaArgTemplate(CxbDeclName(CtADecl[a]));
      4: begin CxbInPack := True; r := CxaArgPackOf(CxbArgList(CtAType[a])); end;
    else
      begin CxbErr := 'template argument kind ' + CxaIntStr(CtAKind[a]); r := CxaArgType(CxaTyBuiltin('?')); end;
    end;
    CxaListSet(Result, i, r);
  end;
end;

{ the index of template tmpl's trailing parameter pack, -1 when it has none }
function CxbPackIndex(tmpl: Integer): Integer;
var m, i: Integer;
begin
  Result := -1;
  if (tmpl < 0) or (CtDKind[tmpl] <> cdkTemplate) or (CtDInner[tmpl] < 0) then Exit;
  i := 0;
  m := CtSFirst[CtDInner[tmpl]];
  while m >= 0 do begin
    if (CtDKind[m] = cdkTTypeParm) or (CtDKind[m] = cdkTValueParm) or (CtDKind[m] = cdkTTmplParm) then begin
      if (CtDFlags[m] and cdfPack) <> 0 then Result := i else Result := -1;
      Inc(i);
    end;
    m := CtDNextInScope[m];
  end;
end;

{ template tmpl's arguments l: a class instance keeps them flat
  (H<int, int, long> for <R, A...>), the mangling groups the pack's, J...E }
function CxbTmplArgList(tmpl, l: Integer): Integer;
var k, i, n, pl, r, a, e, ps, ty: Integer; fresh, sf: Boolean;
begin
  { a literal value argument as the parser left it (no type; a bool or
    char literal's value not copied): a specialization written inside
    another's arguments is never completed (`ht<int, traits<true>>`
    mangled traits<?0> for true and false alike). The parameter's type,
    else the literal's own, and the literal's value }
  fresh := False;
  if (l >= 0) and (tmpl >= 0) then
  begin
    ps := CtDTParams[tmpl];
    for i := 0 to CtListLen(l) - 1 do
    begin
      a := CtListAt(l, i);
      e := CtANode[a];
      { a constant expression as written (int_hash <int, 0, -1> in gcc's
        call_summary, -1 a negation): its value, as g++ mangles it }
      if (CtAKind[a] = 2) and (CtADecl[a] < 0) and (e >= 0) and (CtNKind[e] <> cnkIntLit) and
         (CtNKind[e] <> cnkBoolLit) and (CtNKind[e] <> cnkCharLit) then
      begin
        k := CxtFoldArg(a);
        if (k <> a) and (CtANode[k] >= 0) and (CtNKind[CtANode[k]] = cnkIntLit) and (CtADecl[k] < 0) then
        begin
          a := CtArg(2, -1, CtANode[k], -1, CtAVal[k]);
          e := CtANode[a];
        end;
      end;
      if (CtAKind[a] = 2) and ((CtAType[a] < 0) or CxtDependent(CtAType[a]) or (CtANode[a] <> CtANode[CtListAt(l, i)])) and (CtADecl[a] < 0) and (e >= 0) and
         ((CtNKind[e] = cnkIntLit) or (CtNKind[e] = cnkBoolLit) or (CtNKind[e] = cnkCharLit)) then
      begin
        ty := CtNType[e];
        if (ps >= 0) and (i < CtListLen(ps)) and (CtDKind[CtListAt(ps, i)] = cdkTValueParm) and
           (CtDType[CtListAt(ps, i)] >= 0) and not CxtDependent(CtDType[CtListAt(ps, i)]) then
          ty := CtDType[CtListAt(ps, i)]
        else if (ps >= 0) and (i < CtListLen(ps)) and (CtDKind[CtListAt(ps, i)] = cdkTValueParm) and
           (CtDType[CtListAt(ps, i)] >= 0) and (CtTKind[CtUnqual(CtDType[CtListAt(ps, i)])] = ctkTParam) then
        begin
          { `template <typename Type, Type Deleted>`: the type bound to Type }
          n := CtDIndex[CtTDecl[CtUnqual(CtDType[CtListAt(ps, i)])]];
          if (n >= 0) and (n < i) and (CtDKind[CtListAt(ps, n)] = cdkTTypeParm) and
             (CtDName[CtListAt(ps, n)] = CtDName[CtTDecl[CtUnqual(CtDType[CtListAt(ps, i)])]]) and
             (CtAKind[CtListAt(l, n)] = 1) and not CtIsDependent(CtAType[CtListAt(l, n)]) then
            ty := CtAType[CtListAt(l, n)];
        end
        { a parameter whose type depends on earlier ones in any other way:
          cmake's enum_set<Enum, enable_if_t<is_enum<Enum>::value ...,
          int> = 0>, which g++ mangles Li0E; the parameter's type as
          written went into the name instead, so pxx's objects and g++'s
          named cmWindowsRegistry's constructor differently }
        else if (ps >= 0) and (i < CtListLen(ps)) and (CtDKind[CtListAt(ps, i)] = cdkTValueParm) and
           (CtDType[CtListAt(ps, i)] >= 0) and Assigned(CxtResolveHook) then
        begin
          sf := CxtSubstFailed;
          CxtSubstFailed := False;
          CxtPushCtx(CxtParams(tmpl), l);
          n := CxtSubstType(CtDType[CtListAt(ps, i)]);
          if (n >= 0) and not CxtSubstFailed then n := CxtResolveHook(n);
          CxtPopCtx;
          if (n >= 0) and not CxtSubstFailed and not CxtDependent(n) and
             (CtTKind[CtUnqual(n)] in [ctkBuiltin, ctkEnum]) then ty := CtUnqual(n);
          CxtSubstFailed := sf;
        end;
        if not fresh then
        begin
          r := CtList(CtListLen(l));
          for n := 0 to CtListLen(l) - 1 do CtListSet(r, n, CtListAt(l, n));
          l := r;
          fresh := True;
        end;
        CtListSet(l, i, CtArg(2, ty, e, -1, CtNIVal[e]));
      end;
    end;
  end;
  k := CxbPackIndex(tmpl);
  if (k < 0) or (l < 0) or (k > CtListLen(l)) or
     ((k < CtListLen(l)) and (CtAKind[CtListAt(l, k)] = 4)) then begin
    Result := CxbArgList(l); Exit;
  end;
  { a pack expansion argument (Ts... in a dependent signature) stays as it is }
  for i := k to CtListLen(l) - 1 do
    if (CtAKind[CtListAt(l, i)] = 1) and (CtTKind[CtAType[CtListAt(l, i)]] = ctkPack) then begin
      Result := CxbArgList(l); Exit;
    end;
  n := CtListLen(l) - k;
  pl := CtList(n);
  for i := 0 to n - 1 do CtListSet(pl, i, CtListAt(l, k + i));
  r := CtList(k + 1);
  for i := 0 to k - 1 do CtListSet(r, i, CtListAt(l, i));
  CtListSet(r, k, CtArg(4, pl, -1, -1, 0));
  Result := CxbArgList(r);
end;

{ l with its value arguments folded (wis<(2048) * (64)> is wis<131072>),
  typed by tmpl's parameter. A parameter whose type is itself dependent
  (`template <typename Type, Type E>`, gcc's int_hash<location_t,
  ((location_t) 0)>) keeps the argument as written, which
  CxbTmplArgList types; packs are left as they are }
function CxbFoldValueArgs(tmpl, l: Integer): Integer;
var i, a, f, n, ps, pt: Integer;
begin
  Result := l;
  if (l < 0) or (tmpl < 0) then Exit;
  ps := CtDTParams[tmpl];
  for i := 0 to CtListLen(l) - 1 do
  begin
    a := CtListAt(l, i);
    if CtAKind[a] <> 2 then Continue;
    if (ps < 0) or (i >= CtListLen(ps)) or (CtDKind[CtListAt(ps, i)] <> cdkTValueParm) or
       ((CtDFlags[CtListAt(ps, i)] and cdfPack) <> 0) then Continue;
    pt := CtDType[CtListAt(ps, i)];
    if (pt < 0) or CtIsDependent(pt) then Continue;
    f := CxtFoldArg(a);
    if (f < 0) or (f = a) then Continue;
    if Result = l then
    begin
      Result := CtList(CtListLen(l));
      for n := 0 to CtListLen(l) - 1 do CtListSet(Result, n, CtListAt(l, n));
    end;
    CtListSet(Result, i, CtArg(2, pt, -1, -1, CtAVal[f]));
  end;
end;

{ the non-type template parameter an array bound names, or -1: the name
  is resolved in the signature's scope (CxbExprScope) when the parser left
  it unresolved }
function CxbBoundParam(n: Integer): Integer;
var d: Integer;
begin
  Result := -1;
  if (n < 0) or (CtNKind[n] <> cnkName) or (CtNQual[n] <> -1) then Exit;
  d := CtNDecl[n];
  if (d < 0) and (CxbExprScope >= 0) then d := CtLookup(CxbExprScope, CtNStr[n]);
  if (d >= 0) and (CtDKind[d] = cdkTValueParm) then Result := d;
end;

{ does template argument list l hold a pack or a pack expansion }
function CxbHasPackArg(l: Integer): Boolean;
var i, a: Integer;
begin
  Result := False;
  for i := 0 to CtListLen(l) - 1 do begin
    a := CtListAt(l, i);
    if (CtAKind[a] = 4) or ((CtAKind[a] = 1) and (CtAType[a] >= 0) and (CtTKind[CtAType[a]] = ctkPack)) or
       ((CtAKind[a] = 2) and (CtANode[a] >= 0) and (CtNKind[CtANode[a]] = cnkPackExpand)) then begin Result := True; Exit; end;
  end;
end;

{ is default type t built of template parameters, builtins, classes,
  pointers, references and template-ids of those alone: substituting it
  makes template-ids and instantiates nothing. Mangling runs while the
  emitter's arrays are sized to the declarations sema made; a default such
  as `typename _Alloc::value_type`, resolved there, instantiated classes,
  and their new declarations were written past those arrays (heap
  corruption: a garbage type in CxbTypeMemo, a segfault mangling
  std::vector's members) }
function CxbSafeDefaultType(t, depth: Integer): Boolean;
var i, a: Integer;
begin
  Result := False;
  if (t < 0) or (depth > 8) then Exit;
  case CtTKind[t] of
    ctkTParam, ctkBuiltin, ctkClass, ctkEnum: Result := True;
    ctkPtr, ctkLRef, ctkRRef: Result := CxbSafeDefaultType(CtTSub[t], depth + 1);
    ctkSpecial: begin
      if (CtTList[t] < 0) or (CtTDecl[t] < 0) or (CtDKind[CtTDecl[t]] <> cdkTemplate) or
         (CxtAliasOf(CtTDecl[t]) >= 0) then Exit;
      for i := 0 to CtListLen(CtTList[t]) - 1 do begin
        a := CtListAt(CtTList[t], i);
        if (CtAKind[a] <> 1) or not CxbSafeDefaultType(CtAType[a], depth + 1) then Exit;
      end;
      Result := True;
    end;
  end;
end;

{ is alias pattern type t built of template parameters, builtins, classes,
  pointers and references alone (substituting it makes no class) }
function CxbAliasPlain(t, depth: Integer): Boolean;
begin
  Result := False;
  if (t < 0) or (depth > 16) then Exit;
  case CtTKind[t] of
    ctkTParam, ctkBuiltin, ctkClass, ctkEnum: Result := True;
    ctkPtr, ctkLRef, ctkRRef: Result := CxbAliasPlain(CtTSub[t], depth + 1);
  end;
end;

{ alias template tmpl's pattern with dependent args, substituted where that
  is safe while mangling (see the ctkSpecial arm of CxbType); -1 else }
function CxbAliasExpansion(tmpl, args: Integer): Integer;
var a, pat, q, sf: Integer; failed: Boolean;
begin
  Result := -1;
  a := CxtAliasOf(tmpl);
  if (a < 0) or (CtDType[a] < 0) then Exit;
  pat := CtDType[a];
  failed := CxtSubstFailed;
  CxtSubstFailed := False;
  CxtPushCtx(CxtParams(tmpl), args);
  if CxbAliasPlain(CtUnqual(pat), 0) then
    Result := CxtSubstType(pat)
  else if (CtTKind[CtUnqual(pat)] = ctkDependent) and (CtTList[CtUnqual(pat)] < 0) and
          (CtTSub[CtUnqual(pat)] >= 0) and (CtTKind[CtTSub[CtUnqual(pat)]] = ctkSpecial) and
          (CtTDecl[CtTSub[CtUnqual(pat)]] >= 0) and (CxtAliasOf(CtTDecl[CtTSub[CtUnqual(pat)]]) < 0) then begin
    q := CxtSubstType(CtTSub[CtUnqual(pat)]);
    if (q >= 0) and (CtTKind[q] = ctkSpecial) and CxtDependent(q) then
      Result := CtTyCv(CtTyDependent(q, CtTName[CtUnqual(pat)], -1), CtTCv[pat]);
  end;
  CxtPopCtx;
  sf := Ord(CxtSubstFailed);
  CxtSubstFailed := failed;
  if sf <> 0 then Result := -1;
end;

{ are the defaults of template tmpl's parameters from index from on all
  safe to substitute while mangling (CxbSafeDefaultType; a value default
  a literal) }
function CxbSafeDefaults(tmpl, from: Integer): Boolean;
var ps, i, p, e: Integer;
begin
  Result := False;
  ps := CxtParams(tmpl);
  if ps < 0 then Exit;
  for i := from to CtListLen(ps) - 1 do begin
    p := CtListAt(ps, i);
    if (CtDFlags[p] and cdfPack) <> 0 then Exit;
    if CtDKind[p] = cdkTTypeParm then begin
      if not CxbSafeDefaultType(CtDBody[p], 0) then Exit;
    end else if CtDKind[p] = cdkTValueParm then begin
      e := CtDBody[p];
      if (e < 0) or not ((CtNKind[e] = cnkIntLit) or (CtNKind[e] = cnkBoolLit) or (CtNKind[e] = cnkCharLit)) then Exit;
    end else Exit;
  end;
  Result := True;
end;

{ is node n made of literals, names of value template parameters or of
  non-template variables, and unary and binary operators on them only }
function CxbValueOnly(n, depth: Integer): Boolean;
var d: Integer;
begin
  Result := False;
  if (n < 0) or (depth > 32) then Exit;
  case CtNKind[n] of
    cnkIntLit, cnkBoolLit, cnkCharLit, cnkStrLit, cnkFloatLit: Result := True;
    cnkName: begin
      d := CtNDecl[n];
      { a pattern's names are looked up where the signature is (as for
        sizeof...) }
      if (d < 0) and (CtNQual[n] = -1) and (CxbExprScope >= 0) then d := CtLookup(CxbExprScope, CtNStr[n]);
      Result := (CtNTArgs[n] < 0) and (CtNQual[n] = -1) and (d >= 0) and
                ((CtDKind[d] = cdkTValueParm) or (CtDKind[d] = cdkEnumerator) or
                 ((CtDKind[d] = cdkVar) and (CtDType[d] >= 0) and not CxtDependent(CtDType[d])));
    end;
    cnkUnary: Result := (CtNOp[n] <> '&') and (CtNOp[n] <> '*') and CxbValueOnly(CtNA[n], depth + 1);
    cnkBinary: Result := CxbValueOnly(CtNA[n], depth + 1) and CxbValueOnly(CtNB[n], depth + 1);
  end;
end;

function CxbValueOnlyCast(n: Integer): Boolean;
var k: Integer;
begin
  Result := False;
  if CtNIVal[n] = 5 then begin
    if CtNA[n] >= 0 then begin Result := CxbValueOnly(CtNA[n], 0); Exit; end;
    k := CtNKid[n];
    if k < 0 then Exit;
    if (CtNKind[k] = cnkInitList) then Exit;   { T{...}: g++ keeps tl }
    while k >= 0 do begin
      if not CxbValueOnly(k, 0) then Exit;
      k := CtNNext[k];
    end;
    Result := True;
  end else
    Result := CxbValueOnly(CtNA[n], 0);
end;

{ the function call n's callee names when it is an unqualified name with
  no template arguments whose lookup finds one non-template function with
  C++ linkage, and no argument depends on a type: -1 else }
{ the type of a call argument the bridge accepts (CxbResolvedCallee):
  a literal, sizeof/alignof, or a named value parameter or variable; -1
  when it cannot tell }
function CxbArgTypeOf(k: Integer): Integer;
var d: Integer;
begin
  Result := -1;
  case CtNKind[k] of
    cnkIntLit: if CtNType[k] >= 0 then Result := CtNType[k] else Result := CtTBuiltin[ctbInt];
    cnkCharLit: if CtNType[k] >= 0 then Result := CtNType[k] else Result := CtTBuiltin[ctbChar];
    cnkBoolLit: Result := CtTBuiltin[ctbBool];
    cnkStrLit: if CtNIVal[k] = 1 then Result := CtTyPtr(CtTyCv(CtTBuiltin[ctbChar], CtCvConst));
    cnkSizeof, cnkAlignof: Result := CtTBuiltin[ctbULong];
    cnkName: begin
      d := CtNDecl[k];
      if (d < 0) and (CtNQual[k] = -1) and (CxbExprScope >= 0) then d := CtLookup(CxbExprScope, CtNStr[k]);
      if (d >= 0) and ((CtDKind[d] = cdkTValueParm) or (CtDKind[d] = cdkVar)) and (CtDType[d] >= 0) and
         not CxtDependent(CtDType[d]) then Result := CtUnqual(CtDType[d]);
    end;
  end;
end;

{ among the functions on d's CtDShadow chain (overloads and
  redeclarations, newest first), the one whose parameter types are call
  n's argument types exactly; -1 when none or more than one type fits }
function CxbExactOverload(d, n: Integer): Integer;
var e, ft, k, i, depth: Integer; ok: Boolean; key, found: AnsiString;
begin
  Result := -1;
  { redeclarations of one function only (declared, then defined): it }
  key := ''; ok := True;
  e := d; depth := 0;
  while (e >= 0) and (depth < 64) do begin
    Inc(depth);
    if (CtDKind[e] <> cdkFunc) or (CtDType[e] < 0) then begin ok := False; Break; end;
    if key = '' then key := CtTypeStr(CtDType[e])
    else if CtTypeStr(CtDType[e]) <> key then begin ok := False; Break; end;
    e := CtDShadow[e];
  end;
  if ok then begin Result := d; Exit; end;
  found := '';
  e := d; depth := 0;
  while (e >= 0) and (depth < 64) do begin
    Inc(depth);
    if (CtDKind[e] = cdkFunc) and (CtDType[e] >= 0) and (CtTKind[CtDType[e]] = ctkFunc) then begin
      ft := CtDType[e];
      ok := (CtTFlags[ft] and ctfVariadic) = 0;
      k := CtNKid[n]; i := 0;
      while ok and (k >= 0) do begin
        if i >= CtListLen(CtTList[ft]) then ok := False
        else if (CxbArgTypeOf(k) < 0) or CtIsRef(CtListAt(CtTList[ft], i)) or
                (CtTypeStr(CxbArgTypeOf(k)) <> CtTypeStr(CtUnqual(CtListAt(CtTList[ft], i)))) then ok := False;
        k := CtNNext[k]; Inc(i);
      end;
      if ok and (i = CtListLen(CtTList[ft])) then begin
        key := CtTypeStr(ft);
        if found = '' then begin found := key; Result := e; end
        else if key <> found then begin Result := -1; Exit; end;
      end;
    end
    else if CtDKind[e] <> cdkFunc then begin Result := -1; Exit; end;   { a template among them }
    e := CtDShadow[e];
  end;
end;

function CxbValueOnlyArgs(n: Integer): Boolean;
var k: Integer;
begin
  Result := False;
  k := CtNKid[n];
  while k >= 0 do begin
    if not CxbValueOnly(k, 0) then Exit;
    k := CtNNext[k];
  end;
  Result := True;
end;

function CxbResolvedCallee(n: Integer): Integer;
var c, d, k: Integer;
begin
  Result := -1;
  c := CtNA[n];
  if (c < 0) or (CtNKind[c] <> cnkName) or (CtNQual[c] <> -1) or (CtNTArgs[c] >= 0) then Exit;
  k := CtNKid[n];
  while k >= 0 do begin
    if not (CxbValueOnly(k, 0) or (CtNKind[k] = cnkSizeof) or (CtNKind[k] = cnkAlignof)) then Exit;
    k := CtNNext[k];
  end;
  d := CtNDecl[c];
  if (d < 0) and (CxbExprScope >= 0) then d := CtLookup(CxbExprScope, CtNStr[c]);
  if (d < 0) or (CtDKind[d] <> cdkFunc) or (CtDType[d] < 0) then Exit;
  { overloads: the one whose parameters are the arguments' types exactly
    (g++ resolves `decltype (h (sizeof (T)))` with h(int) and h(unsigned
    long) to L_Z1hmE); anything less certain stays the bare name }
  if CtDShadow[d] >= 0 then d := CxbExactOverload(d, n);
  if (d < 0) or CxtDependent(CtDType[d]) or ((CtDFlags[d] and cdfExternC) <> 0) then Exit;
  Result := d;
end;


function CxbType(t: Integer): Integer;
var r, dn, l: Integer; sf: Boolean;
begin
  { NO TYPE (-1) IS AN ERROR, NOT A MEMO SLOT. CxbType(-1) read CtTKind[-1]
    and then stored CxbTypeMemo[-1] := r: the upper half of the memo's own
    length word (caught with a hardware watchpoint), so Length(CxbTypeMemo)
    turned into garbage, CxbGrow stopped growing it, and every type made
    later read a stale slot. A function name then mangled with a `?` in it
    (`_ZSt14__relocate_a_1IiiE?PT_...`, row
    injected_name_alias_and_value_pattern_expansion).
    bug-cxx17-the-mangler-type-memo-is-overwritten }
  if t < 0 then
  begin
    CxbErr := 'no type';
    Result := CxaTyBuiltin('?');
    Exit;
  end;
  CxbGrow;
  r := CxbMemoGet(CxbTypeMemo, t);
  if r >= 0 then begin Result := r; Exit; end;
  case CtTKind[t] of
    ctkBuiltin: r := CxaTyBuiltin(CxbCode(CtTB[t]));
    ctkPtr:   r := CxaTyPtr(CxbType(CtTSub[t]));
    ctkLRef:  r := CxaTyLRef(CxbType(CtTSub[t]));
    ctkRRef:  r := CxaTyRRef(CxbType(CtTSub[t]));
    ctkPack:  r := CxaTyPack(CxbType(CtTSub[t]));
    { an array of unknown bound (extern prime_ent const prime_tab[]): A_<elem> }
    ctkArray: if CtTN[t] = -1 then begin r := CxaTyArray(0, CxbType(CtTSub[t])); CxaTCode[r] := ''; end
              else if (CtTN[t] < -1) and (CxbBoundParam(-2 - CtTN[t]) >= 0) then
                { a bound that is a non-type template parameter: A T_ _ (g++:
                  template <int I> int len (const char (&)[I]) is
                  _Z3lenILi5EEiRAT__Kc, not RA0_) }
                r := CxaTyArrayDep(CxaTyTParam(CtDIndex[CxbBoundParam(-2 - CtTN[t])]), CxbType(CtTSub[t]))
              else if CtTN[t] < 0 then begin CxbErr := 'array of unknown bound'; r := CxaTyArray(0, CxbType(CtTSub[t])); end
              else r := CxaTyArray(CtTN[t], CxbType(CtTSub[t]));
    ctkFunc: begin
      r := CxaTyFunc(CxbType(CtTSub[t]), CxbTypeList(CtTList[t]), (CtTFlags[t] and ctfVariadic) <> 0);
      CxaTRefQ[r] := CtTRefQ[t];
      CxaTNoexcept[r] := (CtTFlags[t] and ctfNoexcept) <> 0;
    end;
    ctkClass, ctkEnum: r := CxaTyNamed(CxbDeclName(CtTDecl[t]));
    ctkMemPtr: r := CxaTyMemPtr(CxbType(CtTSub2[t]), CxbType(CtTSub[t]));
    ctkTrait:
      if (CtVecBytes(t) > 0) and CxbSizeAlign(CtVecElem(t), l, dn) and (l > 0) then begin
        r := CxaTyArray(CtVecBytes(t) div l, CxbType(CtVecElem(t)));
        CxaTCode[r] := 'v' + CxaTCode[r];
      end
      { _Complex double: Cd. It was a type with no mangling, made `i`, and
        libstdc++'s __complex_abs (complex<double>) and (complex<float>)
        were one function: std::abs of either read garbage }
      else if (CtTName[t] = '_Complex') and (CtListLen(CtTList[t]) = 1) then
        r := CxaTyWrap(cxtComplex, CxbType(CtListAt(CtTList[t], 0)))
      else begin CxbErr := 'a type with no mangling: ' + CtTypeStr(t); r := CxaTyBuiltin('i'); end;
    ctkTParam: r := CxaTyTParam(CtDIndex[CtTDecl[t]]);
    { a placeholder return type (a template's pattern keeps it): auto Da,
      decltype(auto) Dc }
    ctkAuto: if CtTN[t] = 1 then r := CxaTyBuiltin('Dc') else r := CxaTyBuiltin('Da');
    ctkDecltype:
      { decltype(nullptr), std::nullptr_t's spelling: not dependent, so the
        type itself, Dn ([abi] mangles Dt only an instantiation-dependent
        decltype); the expression had no mangling, unique_ptr(nullptr_t)
        came out as ...EEDt1?E, a C-stage stray `E` }
      if CtNKind[CtTN[t]] = cnkNullptr then r := CxaTyBuiltin('Dn')
      else if (CtNKind[CtTN[t]] = cnkComma) and (CtNA[CtTN[t]] < 0) then begin
        { decltype((e)): parenthesized, so never the Dt of an id-expression }
        r := CxaTyDecltype(CxbExpr(CtNB[CtTN[t]]));
        CxaTCode[r] := 'T';
      end
      { a cast written with parentheses to a type that is not dependent,
        its operands naming value parameters only: g++ writes the type
        (`decltype (P ("ab", I))` is 1P, `decltype (int (I))` i). An
        operand naming a type (sizeof (T)) or a braced T{...} keeps DT }
      else if (CtNKind[CtTN[t]] = cnkCast) and (CtNIVal[CtTN[t]] in [1, 5]) and (CtNType[CtTN[t]] >= 0) and
              not CxtDependent(CtNType[CtTN[t]]) and CxbValueOnlyCast(CtTN[t]) then
        r := CxbType(CtNType[CtTN[t]])
      { ...and a call of one resolved function with such operands (or
        none): its return type (`decltype (g (I))` is i) }
      else if (CtNKind[CtTN[t]] = cnkCall) and CxbValueOnlyArgs(CtTN[t]) and (CxbResolvedCallee(CtTN[t]) >= 0) and
              (CtTKind[CtDType[CxbResolvedCallee(CtTN[t])]] = ctkFunc) and (CtTSub[CtDType[CxbResolvedCallee(CtTN[t])]] >= 0) then
        r := CxbType(CtTSub[CtDType[CxbResolvedCallee(CtTN[t])]])
      else
        r := CxaTyDecltype(CxbExpr(CtTN[t]));
    ctkDependent: begin
      { typename Q::name: a member of a class name is a nested name; of a
        template parameter or decltype, N <Q> <name> E }
      r := CxbType(CtTSub[t]);
      if CxaTKind[r] = cxtNamed then begin
        r := CxaName(CxaTSub[r], cxnClass, CtTName[t]);
        if CtTList[t] >= 0 then CxaNameArgs(r, CxbArgList(CtTList[t]));
        r := CxaTyNamed(r);
      end else if CtTList[t] >= 0 then r := CxaTyDependent(r, CtTName[t], CxbArgList(CtTList[t]))
      else r := CxaTyDependent(r, CtTName[t], -1);
    end;
    ctkSpecial: begin
      { an alias template's specialization is what it denotes: jsoncpp's
        Allocator<char>, `typename conditional<false, SecureAllocator<T>,
        allocator<T>>::type`, mangled as N1J9AllocatorIcEE where g++ has
        SaIcE, and cmake's ctest found no Json::Value::Members functions }
      if (CtTList[t] >= 0) and (CxtAliasOf(CtTDecl[t]) >= 0) and not CxtDependent(t) and
         not CxtArgsDependent(CtTList[t]) then
      begin
        sf := CxtSubstFailed;
        CxtSubstFailed := False;
        l := CxtSubstType(CtUnqual(t));
        if not CxtSubstFailed and (l >= 0) and (l <> CtUnqual(t)) then begin
          CxtSubstFailed := sf;
          r := CxbType(l);
          if CtTCv[t] <> 0 then r := CxaTyCV(r, CtTCv[t]);
          CxbGrow;
          CxbTypeMemo[t] := r;
          Result := r;
          Exit;
        end;
        CxtSubstFailed := sf;
      end;
      { ...and with dependent arguments too (a function template's
        signature): `std::enable_if_t<C, int> f (T)` is
        NSt9enable_ifIXCEiE4typeE in g++, `ptr_t<T> g (T *)` is PT_. pxx
        mangled the alias (St11enable_if_t...). Only patterns whose
        substitution cannot instantiate a class while mangling (the
        emitter's arrays are sized already, CxbSafeDefaultType): built of
        parameters, pointers and references, or `typename Q<...>::name`
        with Q<...> still dependent once substituted }
      if (CtTList[t] >= 0) and (CxtAliasOf(CtTDecl[t]) >= 0) and not CxbHasPackArg(CtTList[t]) then
      begin
        l := CxbAliasExpansion(CtTDecl[t], CtTList[t]);
        if l >= 0 then begin
          r := CxbType(l);
          if CtTCv[t] <> 0 then r := CxaTyCV(r, CtTCv[t]);
          CxbGrow;
          CxbTypeMemo[t] := r;
          Result := r;
          Exit;
        end;
      end;
      { the call first: CxaNParent[CxbDeclName(..)] read the array's
        address before the call, which can grow (reallocate) it, so the
        parent came from freed memory: a garbage name, then a segfault
        mangling it (gcc lto-cgraph.cc, int_hash) }
      dn := CxbDeclName(CtTDecl[t]);
      r := CxaName(CxaNParent[dn], cxnClass, CxbAbiIdent(CtTDecl[t]));
      CxaNTags[r] := CxaNTags[dn];
      { a specialization never instantiated (only pointed to: gcc's
        `vec<string_int_pair> *` in a hook's signature) still mangles with
        its defaulted arguments: vec<T, va_heap, vl_ptr> }
      l := CtTList[t];
      { dependent arguments get the defaults too, under them: `std::vector<T>
        const &` in a function template's signature is vector<T,
        allocator<T>>, St6vectorIT_SaIS0_EE (cmake's
        SetImportLinkProperty<cmLinkItem> was St6vectorIT_E). Not with a
        pack among them, whose length is not known }
      if (l >= 0) and CxtArgsDependent(l) and not CxbHasPackArg(l) and
         (CtListLen(l) < CtListLen(CxtParams(CtTDecl[t]))) and CxbSafeDefaults(CtTDecl[t], CtListLen(l)) then
      begin
        sf := CxtSubstFailed;
        CxtSubstFailed := False;
        l := CxtCompleteArgs(CtTDecl[t], l);
        if CxtSubstFailed or (l < 0) then l := CtTList[t];
        CxtSubstFailed := sf;
      end
      else if (l >= 0) and not CxtArgsDependent(l) then
      begin
        sf := CxtSubstFailed;
        CxtSubstFailed := False;
        if CtListLen(l) < CtListLen(CxtParams(CtTDecl[t])) then l := CxtCompleteArgs(CtTDecl[t], l);
        { and its value arguments folded: wis<(2048) * (64)> is
          wis<131072> (gcc's widest_int_storage<WIDEST_INT_MAX_PRECISION>) }
        if not CxtSubstFailed then l := CxbFoldValueArgs(CtTDecl[t], l);
        if CxtSubstFailed then l := CtTList[t];
        CxtSubstFailed := sf;
      end;
      CxaNameArgs(r, CxbTmplArgList(CtTDecl[t], l));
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
{ the function type that encodes f as the context of its local entities.
  A template specialization: the pattern's (its encoding writes the return
  type). Otherwise the parameters with a void return: the encoding has no
  return type, and a deduced return type may be a closure declared in f
  itself (auto adder(int k) { return [k](int x) {...}; }), which needs
  this very scope to be named. }
function CxbPatternOf(d: Integer): Integer; forward;

function CxbLocalFnType(f: Integer): Integer;
var pat, t: Integer;
begin
  pat := CxbPatternOf(f);
  if pat <> f then begin Result := CxbType(CtDType[pat]); Exit; end;
  t := CtDType[f];
  Result := CxaTyFunc(CxaTyBuiltin('v'), CxbTypeList(CtTList[t]), (CtTFlags[t] and ctfVariadic) <> 0);
  CxaTRefQ[Result] := CtTRefQ[t];
  CxaTNoexcept[Result] := (CtTFlags[t] and ctfNoexcept) <> 0;
  CxaTCV[Result] := CtTCv[t];
end;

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
      Result := CxaLocalScope(CxbDeclName(f), CxbLocalFnType(f));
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
  { a class template instance's member template points at the pattern
    class's member template: follow it to that template's function
    (std::string's _M_construct<It>) }
  while (Result >= 0) and (CtDKind[Result] = cdkTemplate) do Result := CtDPattern[Result];
  if Result < 0 then Result := d;
end;

{ the first typedef in d's scope naming the unnamed class or enum d }
function CxbTypedefNameFor(d: Integer): AnsiString;
var m, t: Integer;
begin
  Result := '';
  if CtDScope[d] < 0 then Exit;
  m := CtSFirst[CtDScope[d]];
  while m >= 0 do begin
    if (CtDKind[m] = cdkTypedef) and (CtDName[m] <> '') and (CtDType[m] >= 0) then begin
      t := CtDType[m];
      if ((CtTKind[t] = ctkClass) or (CtTKind[t] = ctkEnum)) and (CtTCv[t] = 0) and (CtTDecl[t] = d) then begin
        Result := CtDName[m]; Exit;
      end;
    end;
    m := CtDNextInScope[m];
  end;
end;

{ ---- implicit ABI tags ([abi-tag], gcc cp/class.cc check_abi_tags) ----
  A variable, or a function whose return type is not part of its mangled
  name, carries the ABI tags its (return) type uses that it and its scopes
  do not already have: gcc's `std::string attr_access::array_as_string
  (tree) const` is _ZNK11attr_access15array_as_stringB5cxx11EP9tree_node,
  the tag from std::__cxx11 }

{ the tags on the scopes from s outwards (the owners' abi_tag) }
function CxbScopeTags(s: Integer): AnsiString;
var tags, cur: AnsiString; p: Integer;
begin
  Result := '';
  while s >= 0 do begin
    if (CtSOwner[s] >= 0) and (CtDAbiTags[CtSOwner[s]] <> '') then begin
      tags := CtDAbiTags[CtSOwner[s]];
      while tags <> '' do begin
        p := Pos(',', tags);
        if p = 0 then begin cur := tags; tags := ''; end
        else begin cur := Copy(tags, 1, p - 1); tags := Copy(tags, p + 1, MaxInt); end;
        Result := CxaTagsAdd(Result, CxbTrim(cur));
      end;
    end;
    s := CtSParent[s];
  end;
end;

function CxbTagsUnion(const a, b: AnsiString): AnsiString;
var tags, cur: AnsiString; p: Integer;
begin
  Result := a; tags := b;
  while tags <> '' do begin
    p := Pos(',', tags);
    if p = 0 then begin cur := tags; tags := ''; end
    else begin cur := Copy(tags, 1, p - 1); tags := Copy(tags, p + 1, MaxInt); end;
    Result := CxaTagsAdd(Result, CxbTrim(cur));
  end;
end;

{ the tags of decl d and its enclosing scopes }
function CxbDeclTags(d: Integer): AnsiString;
begin
  Result := CxbTagsUnion(CxbScopeTags(CtDScope[d]), CtDAbiTags[d]);
end;

{ every tag a type uses: each class or enum in it with its scopes' tags,
  and a class template specialization's type arguments (gcc's
  inherit_targ_abi_tags) }
function CxbTypeTags(t, depth: Integer): AnsiString;
var i, l, a, dc: Integer; sf: Boolean;
begin
  Result := '';
  if (t < 0) or (depth > 40) then Exit;
  t := CtUnqual(t);
  case CtTKind[t] of
    ctkPtr, ctkLRef, ctkRRef, ctkArray, ctkPack: Result := CxbTypeTags(CtTSub[t], depth + 1);
    ctkMemPtr: Result := CxbTagsUnion(CxbTypeTags(CtTSub[t], depth + 1), CxbTypeTags(CtTSub2[t], depth + 1));
    ctkFunc: begin
      Result := CxbTypeTags(CtTSub[t], depth + 1);
      l := CtTList[t];
      for i := 0 to CtListLen(l) - 1 do Result := CxbTagsUnion(Result, CxbTypeTags(CtListAt(l, i), depth + 1));
    end;
    { a specialization never instantiated (the return type of a virtual
      function declared and not defined here, named only by the vtable:
      std::pair<std::vector<std::string>, std::string> Find (int) const is
      _ZNK1D4FindB5cxx11Ei, and its slot named _ZNK1D4FindEi was
      undefined; cmake's cmExport*Generator) has the tags of its template
      and of its type arguments, as its instance would; the arguments
      defaulted too (std::vector<std::string>'s allocator) }
    ctkSpecial: begin
      dc := CtTDecl[t];
      if dc < 0 then Exit;
      Result := CxbDeclTags(dc);
      l := CtTList[t];
      if (l >= 0) and not CxtArgsDependent(l) and (CtDKind[dc] = cdkTemplate) and
         (CtListLen(l) < CtListLen(CxtParams(dc))) then begin
        sf := CxtSubstFailed;
        l := CxtCompleteArgs(dc, l);
        CxtSubstFailed := sf;
      end;
      if l >= 0 then
        for i := 0 to CtListLen(l) - 1 do begin
          a := CtListAt(l, i);
          if CtAKind[a] = 1 then Result := CxbTagsUnion(Result, CxbTypeTags(CtAType[a], depth + 1));
        end;
    end;
    ctkClass, ctkEnum: begin
      dc := CtTDecl[t];
      if dc < 0 then Exit;
      Result := CxbDeclTags(dc);
      l := CtDTArgs[dc];
      if l >= 0 then
        for i := 0 to CtListLen(l) - 1 do begin
          a := CtListAt(l, i);
          if (CtAKind[a] = 1) or (CtAKind[a] = 4) then
            if CtAKind[a] = 1 then Result := CxbTagsUnion(Result, CxbTypeTags(CtAType[a], depth + 1));
        end;
    end;
  end;
end;

{ the implicit tags of d: those its type uses that d and its scopes lack }
function CxbImplicitTags(d: Integer; fl: Int64): AnsiString;
var t, have, cand, cur: AnsiString; ty, p: Integer;
begin
  Result := '';
  ty := CtDType[d];
  if ty < 0 then Exit;
  if CtDKind[d] = cdkFunc then begin
    { the return type is mangled in a template specialization's name; no
      return type for ctors, dtors and conversions (the type is the name) }
    if (CtDTArgs[d] >= 0) or ((fl and (cdfCtor or cdfDtor or cdfConv)) <> 0) then Exit;
    if CtTKind[CtUnqual(ty)] <> ctkFunc then Exit;
    cand := CxbTypeTags(CtTSub[CtUnqual(ty)], 0);
  end else if CtDKind[d] = cdkVar then
    cand := CxbTypeTags(ty, 0)
  else Exit;
  if cand = '' then Exit;
  have := CxbDeclTags(d);
  { a tag the parameter types show is in the mangled name already (g++:
    std::string *f (std::string *) has none, std::string *f (int) has
    B5cxx11) }
  if CtDKind[d] = cdkFunc then
    for p := 0 to CtListLen(CtTList[CtUnqual(ty)]) - 1 do
      have := CxbTagsUnion(have, CxbTypeTags(CtListAt(CtTList[CtUnqual(ty)], p), 0));
  t := cand;
  while t <> '' do begin
    p := Pos(',', t);
    if p = 0 then begin cur := t; t := ''; end
    else begin cur := Copy(t, 1, p - 1); t := Copy(t, p + 1, MaxInt); end;
    if not CxaTagsHas(have, cur) then Result := CxaTagsAdd(Result, cur);
  end;
end;

function CxbDeclName(d: Integer): Integer;
var parent, kind, r, s, p, ctx, call, np, ty: Integer; id, tags, cur: AnsiString; fl: Int64;
begin
  CxbGrow;
  r := CxbMemoGet(CxbDeclMemo, d);
  if r >= 0 then begin Result := r; Exit; end;
  fl := CtDFlags[d];
  s := CtDScope[d];
  { a block-scope function declaration or extern variable names the
    entity of the innermost enclosing namespace ([basic.link]/7): gcc's
    vec.h `extern void gt_ggc_mx (T &);` inside a function template,
    expand_expr_real_2's gimple_zero_one_valued_p }
  if ((CtDKind[d] = cdkFunc) or ((CtDKind[d] = cdkVar) and ((fl and cdfExtern) <> 0))) and
     ((fl and cdfClosure) = 0) then begin
    p := s;
    while (p >= 0) and ((CtSKind[p] = cskTemplate) or (CtSKind[p] = cskEnum)) do p := CtSParent[p];
    if (p >= 0) and ((CtSKind[p] = cskBlock) or (CtSKind[p] = cskFunc)) then begin
      while (p >= 0) and (CtSKind[p] <> cskNamespace) do p := CtSParent[p];
      s := p;
    end;
  end;
  parent := CxbScopeName(s);
  id := CxbAbiIdent(d);
  kind := cxnFunc;
  case CtDKind[d] of
    cdkNamespace: begin
      kind := cxnNamespace;
      if id = '' then id := '_GLOBAL__N_1';
    end;
    cdkClass, cdkUnion, cdkEnum: kind := cxnClass;
    cdkVar, cdkField: kind := cxnVar;
    cdkFunc: kind := cxnFunc;
    cdkTemplate:
      { a class template instance's copy of a member template (its pattern
        the pattern's member template) is named in the instance:
        Helper<Wrapper<double>::RS, char> is HelperIN7WrapperIdE2RSEcE.
        Named in the pattern, Wrapper<double>'s and Wrapper<short>'s
        Helper instances were one symbol (llvm Orc WrapperFunction's
        ResultSerializer alias template as a template template argument) }
      if (CtDPattern[d] >= 0) and (CtDKind[CtDPattern[d]] = cdkTemplate) and (s >= 0) and
         (CtSKind[s] = cskClass) and (CtDScope[CtDPattern[d]] <> s) then
        kind := cxnClass
      else begin
        { a template names its pattern }
        Result := CxbDeclName(CtDPattern[d]); CxbDeclMemo[d] := Result; Exit;
      end;
  end;
  if (fl and cdfClosure) <> 0 then begin
    kind := cxnLambda;
    ctx := CtDLambdaCtx[d];
    if (ctx >= 0) and ((CtDKind[ctx] = cdkVar) or (CtDKind[ctx] = cdkField)) then parent := CxbDeclName(ctx);
  end else if (kind = cxnClass) and (id = '') then begin
    { an unnamed class or enum with a typedef name for linkage purposes
      ([dcl.typedef]/9: `typedef struct {...} __mbstate_t;`) mangles as
      that name, g++'s 11__mbstate_t (std::fpos<__mbstate_t> in streambuf's
      seekpos, which libstdc++.so exports) }
    id := CxbTypedefNameFor(d);
    if id = '' then kind := cxnUnnamed;
  end;
  if kind = cxnFunc then begin
    if (fl and cdfCtor) <> 0 then begin kind := cxnRaw; id := 'C1'; end
    else if (fl and cdfDtor) <> 0 then begin kind := cxnRaw; id := 'D1'; end
    else if (fl and cdfConv) <> 0 then kind := cxnConv
    { a literal operator: operator""_s is li2_s ([mangle.operator-name]) }
    else if (Copy(id, 1, 10) = 'operator""') and (Length(id) > 10) then begin
      kind := cxnRaw; id := 'li' + AIntToStr(Length(id) - 10) + Copy(id, 11, MaxInt);
    end
    else if (Copy(id, 1, 8) = 'operator') and (CxbOpCode(CxbTrim(Copy(id, 9, MaxInt))) <> '') then begin
      kind := cxnRaw; id := CxbOpCode(CxbTrim(Copy(id, 9, MaxInt)));
      { a unary + - * & has its own code ([mangle.operator-name]: ps ng de
        ad): a member with no parameter, a non-member with one (gcc
        double_int::operator- () const is _ZNK10double_intngEv) }
      if ((id = 'pl') or (id = 'mi') or (id = 'ml') or (id = 'an')) and
         (CtDType[d] >= 0) and (CtTKind[CtDType[d]] = ctkFunc) then
      begin
        np := CtListLen(CtTList[CtDType[d]]);
        { a member (its scope a class, past template scopes) has the object
          as its first operand }
        s := CtDScope[d];
        while (s >= 0) and (CtSKind[s] = cskTemplate) do s := CtSParent[s];
        if (s >= 0) and (CtSKind[s] = cskClass) and ((fl and cdfStatic) = 0) then Inc(np);
        if np = 1 then
          if id = 'pl' then id := 'ps' else if id = 'mi' then id := 'ng'
          else if id = 'ml' then id := 'de' else id := 'ad';
      end;
    end;
  end;
  r := CxaName(parent, kind, id);
  CxbDeclMemo[d] := r;
  { the type into a local first: CxbType can grow CxaNTy, whose element
    address an `CxaNTy[r] := CxbType (...)` takes before the call (a
    segfault once mangling filled in dependent defaults) }
  if kind = cxnConv then begin ty := CxbType(CtTSub[CtDType[CxbPatternOf(d)]]); CxaNTy[r] := ty; end;
  if kind = cxnLambda then begin
    call := CtLookupHere(CtDInner[d], 'operator()');
    { a generic lambda's operator() is a member template: its pattern's
      type, the invented parameters as T_, T0_, ... (UlT_E_) }
    if (call >= 0) and (CtDKind[call] = cdkTemplate) then call := CtDPattern[call];
    if call >= 0 then begin ty := CxbType(CtDType[call]); CxaNTy[r] := ty; end
    else begin CxbErr := 'a closure without operator()'; ty := CxaTyFunc(CxaTyBuiltin('v'), CxaList(0), False); CxaNTy[r] := ty; end;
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
  if (kind = cxnFunc) or (kind = cxnVar) or (kind = cxnRaw) then begin
    tags := CxbImplicitTags(d, fl);
    while tags <> '' do begin
      p := Pos(',', tags);
      if p = 0 then begin cur := tags; tags := ''; end
      else begin cur := Copy(tags, 1, p - 1); tags := Copy(tags, p + 1, MaxInt); end;
      CxaNameTag(r, cur);
    end;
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
  { (an explicit specialization keeps its arguments as written: one
    written short of a defaulted parameter mangles with the default, as
    the instance does. `template <> struct format_provider<json::Value>`
    with `typename Enable = void` defined format_provider<Value>::format,
    the users named format_provider<Value, void>::format: llvm JSON.cpp's
    and Chrono.cpp's, undefined for SupportTests) }
  if (CtDTArgs[d] >= 0) and ((CtDKind[d] = cdkClass) or (CtDKind[d] = cdkUnion)) and
     (CtDPattern[d] >= 0) and (CtDKind[CtDPattern[d]] = cdkTemplate) and
     ((CtDFlags[d] and cdfInstantiated) = 0) and
     (CtListLen(CtDTArgs[d]) < CtListLen(CxtParams(CtDPattern[d]))) and
     not CpArgsDependent(CtDTArgs[d]) then
    CxaNameArgs(r, CxbTmplArgList(CtDPattern[d], CxtCompleteArgs(CtDPattern[d], CtDTArgs[d])))
  { an explicit specialization of a function template, its arguments as
    written: a literal among them typed from its parameter, a defaulted
    parameter left out completed, as the calls' instance mangles them.
    fmt printf.h's `template <> auto find<false, char> (...)`, with
    `typename Ptr = const T *`, read the untyped `false` past the type
    arrays and came out as garbage, a C-stage stray EcEEbT1_S3_T0_RS3_ }
  else if (CtDTArgs[d] >= 0) and (CtDKind[d] = cdkFunc) and (CtDPattern[d] >= 0) and
          (CtDKind[CtDPattern[d]] = cdkTemplate) and ((CtDFlags[d] and cdfInstantiated) = 0) and
          not CpArgsDependent(CtDTArgs[d]) then begin
    if CtListLen(CtDTArgs[d]) < CtListLen(CxtParams(CtDPattern[d])) then
      CxaNameArgs(r, CxbTmplArgList(CtDPattern[d], CxtCompleteArgs(CtDPattern[d], CtDTArgs[d])))
    else CxaNameArgs(r, CxbTmplArgList(CtDPattern[d], CtDTArgs[d]));
  end
  else if CtDTArgs[d] >= 0 then
    if (CtDKind[d] = cdkClass) or (CtDKind[d] = cdkUnion) then
      CxaNameArgs(r, CxbTmplArgList(CtDPattern[d], CtDTArgs[d]))
    else CxaNameArgs(r, CxbArgList(CtDTArgs[d]));
  Result := r;
end;

{ the symbol of a function, variable or static data member }
function CxbSymbol(d: Integer; const variant: AnsiString): AnsiString;
var n, ft, pat: Integer; fl: Int64;
begin
  CxbErr := '';
  if (variant = '') and (CtDMangled[d] <> '') then begin Result := CtDMangled[d]; Exit; end;
  fl := CtDFlags[d];
  { [dcl.link]/5: C language linkage is ignored for class members (libcpp's
    internal.h is extern "C" { }; _cpp_trigraph_map_s's constructor got
    the bare name for C1 and C2, and C1's call of C2 called itself) }
  if (CtDScope[d] >= 0) and (CtSKind[CtDScope[d]] = cskClass) then fl := fl and not cdfExternC;
  if ((fl and cdfExternC) <> 0) or ((CtDKind[d] = cdkFunc) and (CtDName[d] = 'main')
     and (CxbScopeName(CtDScope[d]) < 0)) then begin
    Result := CtDName[d]; CtDMangled[d] := Result; Exit;
  end;
  n := CxbDeclName(d);
  if CtDKind[d] = cdkFunc then begin
    if (variant <> '') and (CxaNKind[n] = cxnRaw) then begin
      { C2/D2: the same name, its template arguments kept (a constructor
        template's specializations: C2IJiEE vs C2IJilEE; without them two
        specializations shared one symbol and calls went to the wrong one) }
      pat := CxaNArgs[n];
      n := CxaName(CxaNParent[n], cxnRaw, Copy(CxaNIdent[n], 1, 1) + variant);
      CxaNameArgs(n, pat);
    end;
    pat := CxbPatternOf(d);
    { (asked of the clone itself: CxbPatternOf goes on to the function, so
      asking pat never held, and Om<char>::put<int> (V, C) was
      ...EiT_S2_, C mangled as V, where g++ has ...EiT_c) }
    if (CtDPattern[d] >= 0) and (CtDKind[CtDPattern[d]] = cdkTemplate) and (CtDPattern[CtDPattern[d]] >= 0) and
       (CtDKind[CtDPattern[CtDPattern[d]]] = cdkTemplate) and (CtDType[CtDPattern[d]] >= 0) then begin
      { a member template of a class template instance (Os<char>::put<V>):
        the instance's clone carries the function's type with the
        instance's arguments, its own parameters left as T_ }
      CxbExprScope := CtDInner[pat];
      ft := CxbType(CtDType[CtDPattern[d]]);
    end else begin
      CxbExprScope := CtDInner[pat];
      ft := CxbType(CtDType[pat]);
    end;
    CxbExprScope := -1;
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

{ ============================================================================
  Class layout and vtables for the frontend (Itanium ABI 2.4 to 2.5)

  CxbLayout(cls): Boolean
    lays out class (or union) cls and writes the result into the AST:
    CtDIVal[cls] = sizeof, CtDAlign[cls] = alignof, CtDIVal[field] = the
    byte offset of each non-static data member, and CtBOffset[b] = each base
    entry's offset. For a virtual base that is its offset in a complete
    object. A bit-field (CtDTarget[field] >= 0, its width expression) gets
    its BIT offset in CtDIVal instead; CxbBitWidth(field) is its width.
    False with CxbErr when the layout cannot be computed (an incomplete or
    dependent member type).
  CxbDSize(cls), CxbHasVptr(cls), CxbVBaseOffset(cls, vb), CxbVBaseSlot(cls, vb)
    the data size (without tail padding), whether a vptr sits at offset 0
    (any dynamic class), a virtual base's offset in a complete cls, and the
    vtable slot (-3, -4, ... from the address point) that holds it.
  CxbVtable(cls): Boolean
    cls's vtable group, entry by entry: CxbVt[0..CxbVtN-1] are strings, a
    number, a _ZTI symbol, a function or thunk symbol, __cxa_pure_virtual or
    __cxa_deleted_virtual. CxbVtAddr[k] is the entry index of the k-th
    address point, and CxbVtAddrOff[k] / CxbVtAddrCls[k] the subobject
    (offset, class decl) whose vptr points there.
  CxbVirtSlot(fn, variant)
    the slot of virtual function fn in the vtable of its own class, counted
    from the address point; variant '1' or '0' picks a destructor's complete
    or deleting entry. -1 when fn is not virtual.

  What the frontend leaves and this reads: base entries (CtDBases), data
  members (cdkField; a cdkVar without cdfStatic in a class scope too),
  member functions with cdfVirtual / cdfPure / cdfDeleted / cdfDtor, and
  cdfPodLayout on a class that is a POD for layout purposes (set by sema).
  A function that overrides a virtual one of a base (same name, parameter
  types and qualifiers) is virtual without cdfVirtual. A class without a
  user-declared destructor whose base has a virtual one gets the implicit
  virtual destructor's slots.
  ============================================================================ }

type
  TCxbIntArr = array of Integer;

var
  CxbClsMemo: TCxbIntArr;      { CtD -> CxaC record, -1 not yet, -2 failed }
  CxbFieldMemo: TCxbIntArr;    { CtD field -> CxaF record }
  CxbBitsMemo: TCxbIntArr;     { CtD field -> bit width, read before layout overwrote CtDIVal }
  CxbVirtMemo: TCxbIntArr;     { CtD function -> CxaV record }
  CxbClsOfCxa: array of Integer;     { CxaC record -> CtD }
  CxbVtN, CxbVtAddrN: Integer;
  CxbVt: array of AnsiString;
  CxbVtAddr, CxbVtAddrOff, CxbVtAddrCls: array of Integer;

function CxbMemoAt(const memo: TCxbIntArr; i: Integer): Integer;
begin
  if i < Length(memo) then Result := memo[i] else Result := -1;
end;

procedure CxbMemoPut(var memo: TCxbIntArr; i, v: Integer);
var k, old: Integer;
begin
  if i >= Length(memo) then begin
    old := Length(memo);
    SetLength(memo, i * 2 + 64);
    for k := old to High(memo) do memo[k] := -1;
  end;
  memo[i] := v;
end;

function CxbIsDataMember(m: Integer): Boolean;
begin
  Result := (CtDKind[m] = cdkField) or ((CtDKind[m] = cdkVar) and ((CtDFlags[m] and cdfStatic) = 0) and
            (CtDScope[m] >= 0) and (CtSKind[CtDScope[m]] = cskClass));
end;

function CxbFirst(d: Integer): Integer;
begin
  Result := -1;
  if CtDInner[d] >= 0 then Result := CtSFirst[CtDInner[d]];
end;

function CxbClassOf(t: Integer): Integer;
var u: Integer;
begin
  Result := -1;
  if t < 0 then Exit;
  u := CtUnqual(t);
  if CtTKind[u] = ctkClass then Result := CtTDecl[u];
end;

{ A width that is not a literal is a constant expression: a constant
  variable (gcc's ira-int.h `crossed_calls_abis : NUM_ABI_IDS` with
  `const size_t NUM_ABI_IDS = 8`), an enumerator expression, or in a class
  template a template parameter (`v : N`, folded when the instance's
  members are cloned: CxtCloneMembers). Those fields were left out of the
  struct. }
{ the alignment alignas / aligned (N) asks of decl d, 0 = none (an
  operand that does not fold, still dependent, asks nothing) }
function CxbAlignReq(d: Integer): Integer;
var e, sc: Integer; v: Int64;
begin
  Result := 0;
  if (d < 0) or (CtDAlignReq[d] < 0) then Exit;
  e := CtDAlignReq[d];
  if CtNKind[e] = cnkIntLit then
  begin
    Result := CtNIVal[e];
    { several alignas, or-ed (CpAlignJoin) and folded: the strictest }
    while (Result and (Result - 1)) <> 0 do Result := Result and (Result - 1);
    Exit;
  end;
  sc := CxeScope;
  if CtDScope[d] >= 0 then CxeScope := CtDScope[d];
  if CxeEval(e, v) and (v > 0) and (v <= 1 shl 28) then Result := v
  else if ((CtDFlags[d] and cdfInstantiated) <> 0) and Assigned(CxtAlignEval) then
  begin
    { an instance's operand the clone substituted: analysed first (a
      braced list as std::max's initializer_list) }
    v := CxtAlignEval(e, CtDScope[d]);
    if (v > 0) and (v <= 1 shl 28) then Result := v;
  end;
  { several alignas, or-ed (CpAlignJoin): the strictest }
  while (Result and (Result - 1)) <> 0 do Result := Result and (Result - 1);
  CxeScope := sc;
end;

function CxbBitWidth(f: Integer): Integer;
var w, sc: Integer; v: Int64;
begin
  Result := CxbMemoAt(CxbBitsMemo, f);
  if Result >= 0 then Exit;
  Result := -1;
  if CtDKind[f] <> cdkField then Exit;
  w := CtDTarget[f];
  if w < 0 then Exit;
  if CtNKind[w] = cnkIntLit then Result := CtNIVal[w]
  else
  begin
    sc := CxeScope;
    if CtDScope[f] >= 0 then CxeScope := CtDScope[f];
    if CxeEval(w, v) then Result := v else Result := CtDIVal[f];
    CxeScope := sc;
  end;
  CxbMemoPut(CxbBitsMemo, f, Result);
end;

function CxbLayout(cls: Integer): Boolean; forward;

{ the size and alignment a member of type t occupies }
function CxbSizeAlign(t: Integer; var size, align: Integer): Boolean;
var u, d, m, n: Integer; lo, hi: Int64;
begin
  Result := True;
  if t < 0 then begin Result := False; Exit; end;
  if CtIsRef(t) then begin size := 8; align := 8; Exit; end;
  u := CtUnqual(t);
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
    ctkPtr: begin size := 8; align := 8; end;
    ctkTrait:
      if CtVecBytes(u) > 0 then begin size := CtVecBytes(u); align := size; end
      else if (CtTName[u] = '_Complex') and CxbSizeAlign(CtListAt(CtTList[u], 0), size, align) then size := size * 2
      else Result := False;
    ctkMemPtr: begin
      align := 8;
      if CtTKind[CtTSub[u]] = ctkFunc then size := 16 else size := 8;
    end;
    ctkEnum: begin
      d := CtTDecl[u];
      if CtDTarget[d] >= 0 then Result := CxbSizeAlign(CtDTarget[d], size, align)
      else if (CtDFlags[d] and cdfScopedEnum) <> 0 then begin size := 4; align := 4; end
      else begin
        { an unscoped enum without a fixed type: 4 bytes unless an
          enumerator needs more (its own scope holds them, or using-entries
          naming them) }
        lo := 0; hi := 0;
        m := CxbFirst(d);
        while m >= 0 do begin
          n := -1;
          if CtDKind[m] = cdkEnumerator then n := m
          else if (CtDKind[m] = cdkUsing) and (CtDTarget[m] >= 0) and (CtDKind[CtDTarget[m]] = cdkEnumerator) then
            n := CtDTarget[m];
          if n >= 0 then begin
            if CtDIVal[n] < lo then lo := CtDIVal[n];
            if CtDIVal[n] > hi then hi := CtDIVal[n];
          end;
          m := CtDNextInScope[m];
        end;
        if (lo < -2147483648) or (hi > 4294967295) or ((lo < 0) and (hi > 2147483647)) then begin
          size := 8; align := 8;
        end else begin size := 4; align := 4; end;
      end;
    end;
    ctkArray: begin
      lo := CtTN[u];
      { a bound left unfolded where it was substituted (`sizeof (_Tp)` of
        a class still being instantiated, libstdc++'s __aligned_membuf<
        pair<const string, basic_json>>, TrailingObjects' `char buffer[Size]`
        with Size from sizeof (BaseTy) of the class deriving from it): folded
        now }
      if (lo < -1) and not (CxeEval(Integer(-2 - lo), hi) and (hi >= 0)) then hi := -1
      else if lo < -1 then lo := hi;
      Result := (lo >= 0) and CxbSizeAlign(CtTSub[u], size, align);
      if Result then size := size * lo;
    end;
    ctkClass: begin
      d := CtTDecl[u];
      Result := CxbLayout(d);
      size := CtDIVal[d]; align := CtDAlign[d];
    end;
  else
    Result := False;
  end;
  if not Result then CxbErr := 'the size of a member type is not known';
end;

{ do function types a and b take the same parameters with the same qualifiers? }
function CxbSameSig(a, b: Integer): Boolean;
begin
  Result := (a >= 0) and (b >= 0) and (CtTKind[a] = ctkFunc) and (CtTKind[b] = ctkFunc) and
    (CtTList[a] = CtTList[b]) and (CtTCv[a] = CtTCv[b]) and (CtTRefQ[a] = CtTRefQ[b]) and
    ((CtTFlags[a] and ctfVariadic) = (CtTFlags[b] and ctfVariadic));
end;

{ does class d or a base declare a virtual function matching m (a
  destructor matches any destructor)? }
function CxbIsVirtual(d, m: Integer): Boolean; forward;

function CxbBaseVirtual(d, m: Integer): Boolean;
var i, b, k: Integer;
begin
  Result := False;
  for i := 0 to CtListLen(CtDBases[d]) - 1 do begin
    b := CxbClassOf(CtBType[CtListAt(CtDBases[d], i)]);
    if b < 0 then Continue;
    k := CxbFirst(b);
    while k >= 0 do begin
      if (CtDKind[k] = cdkFunc) and
         ((((CtDFlags[m] and cdfDtor) <> 0) and ((CtDFlags[k] and cdfDtor) <> 0)) or
          (((CtDFlags[m] and cdfDtor) = 0) and (CtDName[k] = CtDName[m]) and CxbSameSig(CtDType[k], CtDType[m]))) and
         CxbIsVirtual(b, k) then begin Result := True; Exit; end;
      k := CtDNextInScope[k];
    end;
    if CxbBaseVirtual(b, m) then begin Result := True; Exit; end;
  end;
end;

function CxbIsVirtual(d, m: Integer): Boolean;
begin
  Result := (CtDKind[m] = cdkFunc) and ((CtDFlags[m] and cdfStatic) = 0) and ((CtDFlags[m] and cdfCtor) = 0);
  if not Result then Exit;
  Result := ((CtDFlags[m] and (cdfVirtual or cdfPure or cdfOverride or cdfFinal)) <> 0) or CxbBaseVirtual(d, m);
end;

{ does a base of d have a virtual destructor (declared or implicit)? }
function CxbBaseVirtualDtor(d: Integer): Boolean;
var i, b, k: Integer;
begin
  Result := False;
  for i := 0 to CtListLen(CtDBases[d]) - 1 do begin
    b := CxbClassOf(CtBType[CtListAt(CtDBases[d], i)]);
    if b < 0 then Continue;
    k := CxbFirst(b);
    while k >= 0 do begin
      if (CtDKind[k] = cdkFunc) and ((CtDFlags[k] and cdfDtor) <> 0) and CxbIsVirtual(b, k) then begin
        Result := True; Exit;
      end;
      k := CtDNextInScope[k];
    end;
    if CxbBaseVirtualDtor(b) then begin Result := True; Exit; end;
  end;
end;

{ [Itanium 1.1] POD for the purpose of layout: a POD in the C++98 sense --
  no base, no virtual function, no user-declared constructor, destructor or
  copy assignment, no default member initializer, no private or protected
  non-static data member, no
  reference member, and every data member POD (arrays by their element). A
  POD base's tail padding is never reused (struct D : B { unsigned y : 4; }
  over a 4-byte B with a 3-bit field is 8 bytes, not 4). }
function CxbPodType(t, depth: Integer): Boolean; forward;
function CxbPodForLayout(d, depth: Integer): Boolean;
var m, t: Integer;
begin
  Result := False;
  if (d < 0) or (depth > CXX_CLASS_DEPTH) then Exit;
  if (CtDFlags[d] and cdfPodLayout) <> 0 then begin Result := True; Exit; end;
  if CtListLen(CtDBases[d]) > 0 then Exit;
  if CtDInner[d] < 0 then Exit;
  m := CtSFirst[CtDInner[d]];
  while m >= 0 do begin
    if (CtDFlags[m] and cdfImplicit) = 0 then begin
      if (CtDFlags[m] and (cdfVirtual or cdfPure or cdfCtor or cdfDtor)) <> 0 then Exit;
      if ((CtDFlags[m] and cdfOperator) <> 0) and (CtDName[m] = 'operator=') then Exit;
    end;
    if ((CtDKind[m] = cdkField) or ((CtDKind[m] = cdkVar) and ((CtDFlags[m] and cdfStatic) = 0))) then begin
      if (CtDAccess[m] = ctaPrivate) or (CtDAccess[m] = ctaProtected) then Exit;
      t := CtDType[m];
      if (t < 0) or CtIsRef(t) or not CxbPodType(t, depth + 1) then Exit;
      { a default member initializer makes the default constructor
        non-trivial: g++ reuses such a base's tail padding (struct A
        { long l; int i = 0; }; struct B : A { int x; } is 16 bytes, and
        llvm's SimpleAAQueryInfo over AAQueryInfo) }
      if (CtDKind[m] = cdkField) and ((CtDBody[m] >= 0) or
         ((CtDPattern[m] >= 0) and (CtDBody[CtDPattern[m]] >= 0))) then Exit;
    end;
    m := CtDNextInScope[m];
  end;
  Result := True;
end;

function CxbPodType(t, depth: Integer): Boolean;
var u: Integer;
begin
  Result := True;
  u := CtUnqual(t);
  while (u >= 0) and (CtTKind[u] = ctkArray) do u := CtUnqual(CtTSub[u]);
  if (u >= 0) and (CtTKind[u] = ctkClass) then Result := CxbPodForLayout(CtTDecl[u], depth);
end;

{ the CxaC record of class d, built on first use; -1 for a union, -2 on failure }
{ is class x d, or derived from d (through any base) }
function CxbDerivesFrom(x, d, depth: Integer): Boolean;
var i, b: Integer;
begin
  Result := x = d;
  if Result or (x < 0) or (depth > CXX_CLASS_DEPTH) then Exit;
  for i := 0 to CtListLen(CtDBases[x]) - 1 do begin
    b := CxbClassOf(CtBType[CtListAt(CtDBases[x], i)]);
    if (b >= 0) and CxbDerivesFrom(b, d, depth + 1) then begin Result := True; Exit; end;
  end;
end;

function CxbPackOf(d: Integer): Integer;
{ the `#pragma pack` in force where the class was declared, 0 for none }
begin
  Result := 0;
  if (d >= 0) and (CtDTok[d] >= 0) then Result := CxPackAt(CtDTok[d]);
end;

var
  { set when a layout met a class whose instance is still being cloned:
    the failure is not memoized, in it or any class laid out around it }
  CxbSawCloning: Boolean = False;
  { set when a layout was refused because a class is only declared (CxbLayout) }
  CxbSawIncomplete: Boolean = False;

function CxbClass0(d: Integer): Integer; forward;

function CxbClass(d: Integer): Integer;
var saw: Boolean;
begin
  saw := CxbSawCloning;
  CxbSawCloning := False;
  Result := CxbClass0(d);
  { ...nor a failure inside an instantiation: a bound there (llvm
    AlignedCharArrayUnion's std::max ({sizeof (T), sizeof (Ts)...}) while
    gtest's SuiteApiResolver<BasicAATest> took sizeof (T)) may not fold
    yet, and the failure memoized for SimpleAAQueryInfo and every class
    holding it made the layout fail later, outside, where it folds }
  if (Result = -2) and (CxbSawCloning or (CxtCloningN > 0)) then CxbMemoPut(CxbClsMemo, d, -1);
  CxbSawCloning := CxbSawCloning or saw;
end;

function CxbClass0(d: Integer): Integer;
var c, i, b, bc, m, f, sz, al, fc, ft, v, flags, rc, pk: Integer; hasDtor: Boolean;
begin
  Result := CxbMemoAt(CxbClsMemo, d);
  if Result <> -1 then Exit;
  if CtDKind[d] = cdkUnion then begin Result := -3; Exit; end;
  { a class template instance whose members are still being cloned is
    incomplete: laid out then, and memoized, it kept only the members
    cloned so far (`using object_t = std::map<long, bj>; long n;
    object_t *object;`: the map's instantiation laid bj<int> out with n
    alone, `b.object` was "no member named" and nlohmann/json's
    std::map<std::string, basic_json> corrupted the heap) }
  for i := 0 to CxtCloningN - 1 do
    if CxtCloningCls[i] = d then begin CxbSawCloning := True; CxbErr := 'an incomplete class'; Result := -2; Exit; end;
  CxbMemoPut(CxbClsMemo, d, -2);   { a cycle (a class containing itself) fails }
  c := CxaClsNew(CxbDeclName(d), CxbPodForLayout(d, 0));
  CxaCMinAlign[c] := CxbAlignReq(d);
  if c >= Length(CxbClsOfCxa) then SetLength(CxbClsOfCxa, c * 2 + 64);
  CxbClsOfCxa[c] := d;
  { an instance whose base was made while a class its arguments need was
    still being cloned: that base is no class, or cannot be laid out, and
    the bases substituted again now, once, mend it (llvm Attributor's
    SmallVectorTemplateCommon<pair<ValueAndContext, ValueScope>>, made
    while that pair was cloned, kept SmallVectorBase<SmallVectorSizeType<
    T>>) }
  for i := 0 to CtListLen(CtDBases[d]) - 1 do begin
    b := CtListAt(CtDBases[d], i);
    bc := CxbClassOf(CtBType[b]);
    { a base still naming a template-id, not made when the instance's bases
      were substituted: made now, as a member's type is (llvm Attributor's
      IRAttribute<None, StateWrapper<BitIntegerState<uint32_t, 511>,
      AbstractAttribute>, AAMemoryLocation>: the StateWrapper instance was
      no class yet, IRAttribute's layout failed and AAMemoryLocation's with
      it, "cannot lay out class AAMemoryLocation" in OpenMPOpt.cpp) }
    if (bc < 0) and (CtBType[b] >= 0) and (CtTKind[CtUnqual(CtBType[b])] = ctkSpecial) and
       not CtIsDependent(CtBType[b]) and Assigned(CxtResolveHook) then begin
      rc := CxtResolveHook(CtBType[b]);
      if (rc >= 0) and (CxbClassOf(rc) >= 0) then begin CtBType[b] := rc; bc := CxbClassOf(rc); end;
    end;
    if bc >= 0 then rc := CxbClass(bc) else rc := -2;
    if (rc < 0) and (i = 0) and CxtBasesUnresolved(d) and CxtRedoBases(d) then begin
      b := CtListAt(CtDBases[d], i);
      bc := CxbClassOf(CtBType[b]);
      if bc >= 0 then begin CxbMemoPut(CxbClsMemo, bc, -1); rc := CxbClass(bc); end;
    end;
    if bc < 0 then begin CxbErr := 'a base is not a class'; Result := -2; Exit; end;
    if rc < 0 then begin CxbErr := 'a base cannot be laid out'; Result := -2; Exit; end;
    CxaClsBase(c, rc, CtBVirtual[b]);
  end;
  hasDtor := False;
  m := CxbFirst(d);
  while m >= 0 do begin
    if CxbIsDataMember(m) then begin
      { a member still naming a template-id although its class is prepared:
        prepared in the middle of another instantiation, the member's
        resolution failed then and was never tried again. cmGlobalGenerator,
        prepared while std::map<cmLinkItem, size_t> was instantiated, kept
        `std::map<std::string, std::map<std::string, std::vector<std::
        string>>> PerConfigModuleDbs` unresolved; every layout failed, and
        cmGlobalCommonGenerator was sized without its base, 0x60 bytes for
        0x7d8 (cmake's configure crashed in cmNinjaNormalTargetGenerator) }
      if (CtDType[m] >= 0) and (CtTKind[CtUnqual(CtDType[m])] = ctkSpecial) and Assigned(CxtResolveHook) then
        CtDType[m] := CxtResolveHook(CtDType[m]);
      { a flexible array member (`char name[]` ending glibc's struct
        inotify_event): no size, its element's alignment, as g++ lays it
        out. alignas (struct inotify_event) in clang's
        DirectoryWatcher-linux.cpp was "not a constant" }
      ft := CtUnqual(CtDType[m]);
      if (ft >= 0) and (CtTKind[ft] = ctkArray) and (CtTN[ft] = -1) and
         CxbSizeAlign(CtTSub[ft], sz, al) then sz := 0
      else if not CxbSizeAlign(CtDType[m], sz, al) then begin
        { a member still naming a template-id (std::map<std::string,
          std::string> DisplayName, its class not prepped yet): not
          resolved yet, not unresolvable, so not memoized. cmCPackIFWPackage,
          laid out early as the second of a std::map node's pair, kept the
          failure for good, and the node's `_M_storage[sizeof(_Tp)]` never
          folded (cmake cmCPackIFWPackage.cxx) }
        if CtTKind[CtUnqual(CtDType[m])] = ctkSpecial then CxbSawCloning := True;
        { ...nor a bound not folded yet (CtTN < -1): llvm AlignedCharArrayUnion's
          std::max over sizeof (T), sizeof (Ts)... laid out inside a SFINAE
          probe, where the constexpr evaluator leaves std::max's body
          unanalysed and `__l.begin ()` unresolved. Memoized, the failure
          went up through SmallDenseMap, SetVector and the pair holding
          it, sizeof of that pair never folded, SmallVectorSizeType stayed
          an unfolded conditional_t, and mallocForGrow's qualified base
          call found no viable function (clang SemaDecl.cpp,
          Sema::WeakUndeclaredIdentifiers after Overload.h) }
        if (ft >= 0) and (CtTKind[ft] = ctkArray) and (CtTN[ft] < -1) then CxbSawCloning := True;
        if CxbErr = '' then CxbErr := 'its member `' + CtDName[m] + '` of type ' + CtTypeStr(CtDType[m]) + ' has no size'
        else CxbErr := CxbErr + ' (`' + CtDName[m] + '` of ' + CtDName[d] + ')';
        Result := -2; Exit; end;
      fc := -1;
      if (not CtIsRef(CtDType[m])) and (CxbClassOf(CtDType[m]) >= 0) then begin
        fc := CxbClass(CxbClassOf(CtDType[m]));
        if fc < 0 then fc := -1;
      end;
      { `#pragma pack(N)` caps every member's alignment at N, the class's
        own following from its members (CxPackAt: the packing at the class) }
      pk := CxbPackOf(d);
      if (pk > 0) and (al > pk) then al := pk;
      { alignas on the member raises it ([dcl.align]; gcc: past a pack too) }
      if CxbAlignReq(m) > al then al := CxbAlignReq(m);
      f := CxaClsField(c, sz, al, fc, CxbBitWidth(m));
      CxaFNua[f] := (CtDFlags[m] and cdfNoUnique) <> 0;
      CxbMemoPut(CxbFieldMemo, m, f);
    end
    else if (CtDKind[m] = cdkFunc) and CxbIsVirtual(d, m) then begin
      flags := 0;
      if (CtDFlags[m] and cdfPure) <> 0 then flags := flags or cxvPure;
      if (CtDFlags[m] and cdfDeleted) <> 0 then flags := flags or cxvDeleted;
      if (CtDFlags[m] and cdfDtor) <> 0 then begin flags := flags or cxvDtor; hasDtor := True; end;
      ft := CxbType(CtDType[m]);
      if CxaTVariadic[ft] then flags := flags or cxvVariadic;
      v := CxaClsVirt(c, CxbDeclName(m), CxaTList[ft], CxaTCV[ft], CxaTRefQ[ft], flags);
      CxbMemoPut(CxbVirtMemo, m, v);
      { a pointer or reference to a class returned: covariance }
      { ... unless that class derives from d, still being laid out: its
        own layout would need d's and fail, and the failure is memoized
        (gcc analyzer's known_function::dyn_cast_builtin_kf returns a
        builtin_known_function *: that class then had no vtable, and
        its pure builtin_code() was called directly, an undefined symbol) }
      rc := CtTSub[CtDType[m]];
      { d itself (`M *clone() const override`): its record is c }
      if (rc >= 0) and ((CtTKind[rc] = ctkPtr) or CtIsRef(rc)) and (CxbClassOf(CtTSub[rc]) = d) then
        CxaVirtReturns(v, c)
      else if (rc >= 0) and ((CtTKind[rc] = ctkPtr) or CtIsRef(rc)) and (CxbClassOf(CtTSub[rc]) >= 0) and
         not CxbDerivesFrom(CxbClassOf(CtTSub[rc]), d, 0) then begin
        rc := CxbClass(CxbClassOf(CtTSub[rc]));
        if rc >= 0 then CxaVirtReturns(v, rc);
      end;
    end
    else if (CtDKind[m] = cdkFunc) and ((CtDFlags[m] and cdfDtor) <> 0) then hasDtor := True;
    m := CtDNextInScope[m];
  end;
  { the implicitly declared destructor overrides a virtual one }
  if (not hasDtor) and CxbBaseVirtualDtor(d) then
    CxaClsVirt(c, CxaName(CxbDeclName(d), cxnRaw, 'D1'), CxaList(0), 0, 0, cxvDtor);
  CxbMemoPut(CxbClsMemo, d, c);
  Result := c;
end;

function CxbLayoutUnion(d: Integer): Boolean;
var m, sz, al, size, align, pk: Integer;
begin
  Result := False;
  size := 0; align := 1;
  m := CxbFirst(d);
  while m >= 0 do begin
    if CxbIsDataMember(m) then begin
      CxbBitWidth(m);
      if not CxbSizeAlign(CtDType[m], sz, al) then Exit;
      if CxbBitWidth(m) >= 0 then sz := (CxbBitWidth(m) + 7) div 8;
      pk := CxbPackOf(d);
      if (pk > 0) and (al > pk) then al := pk;
      if CxbAlignReq(m) > al then al := CxbAlignReq(m);
      if sz > size then size := sz;
      if al > align then align := al;
      CtDIVal[m] := 0;
    end;
    m := CtDNextInScope[m];
  end;
  if size = 0 then size := 1;
  if CxbAlignReq(d) > align then align := CxbAlignReq(d);
  CtDIVal[d] := ((size + align - 1) div align) * align;
  CtDAlign[d] := align;
  Result := True;
end;

function CxbLayout(cls: Integer): Boolean;
var c, i, b, m, k: Integer;
begin
  CxbErr := '';
  if (CtDAlign[cls] > 0) and (CtDIVal[cls] > 0) then begin Result := True; Exit; end;
  { a class whose body the parser is still in has only the members before
    this point: laid out now, that layout stayed }
  for i := 0 to CpOpenN - 1 do
    if CpOpenCls[i] = cls then
    begin
      CxbErr := 'the class is still being defined';
      { a class laid out around it (a member, a base) is not memoized
        as failing either: std::optional's _Optional_payload, sized while
        its T was only declared, failed for good, and the C stage could not
        lay it out at all (clang Interpreter CodeCompletion.cpp) }
      CxbSawCloning := True;
      Result := False;
      Exit;
    end;
  { ...or only declared yet: laid out as an empty class (size 1), that
    stayed once its definition came. clang Format's UnwrappedLineNode, the
    sizeof in std::list<UnwrappedLineNode>'s node storage taken before its
    definition: one pointer, aligned 1, and the C had "no member named
    'Children'" (as CxtInstantiateClass0 tells a declared-only pattern) }
  if ((CtDKind[cls] = cdkClass) or (CtDKind[cls] = cdkUnion)) and ((CtDFlags[cls] and cdfDefined) = 0) and
     not CpClassIsOpen(cls) and (CtDBases[cls] < 0) and ((CtDInner[cls] < 0) or (CtSFirst[CtDInner[cls]] < 0)) then
  begin
    CxbErr := 'the class is incomplete';
    CxbSawCloning := True;
    CxbSawIncomplete := True;
    Result := False;
    Exit;
  end;
  { its member and base types resolved first (CxsPrepClass): a class no
    code names the members of (cmGeneratedFileStreamBase, held by value
    in class cmake) kept its std::string members unresolved template-ids,
    the layout failed, and the C stage used int placeholders }
  CxsPrepClass(cls);
  CxbErr := '';
  if CtDKind[cls] = cdkUnion then begin Result := CxbLayoutUnion(cls); Exit; end;
  c := CxbClass(cls);
  Result := c >= 0;
  { a base still a concrete template-id though the class was prepared
    (llvm DWARFDie::iterator's iterator_facade_base<iterator, ...>, the
    class declared in DWARFDie and defined after it, in DWARFUnit.cpp):
    the instance it names, and the layout once more. Only on a failure:
    resolving bases here in general brought back other regressions }
  if not Result and (CtDKind[cls] = cdkClass) then begin
    k := 0;
    for i := 0 to CtListLen(CtDBases[cls]) - 1 do begin
      b := CtListAt(CtDBases[cls], i);
      m := CtUnqual(CtBType[b]);
      if (m >= 0) and (CtTKind[m] = ctkSpecial) and not CtIsDependent(m) then begin
        m := CxsResolveT(CtBType[b]);
        if (m >= 0) and (CtTKind[CtUnqual(m)] = ctkClass) then begin CtBType[b] := m; Inc(k); end;
      end;
    end;
    if k > 0 then begin
      CxbMemoPut(CxbClsMemo, cls, -1);
      CxbErr := '';
      c := CxbClass(cls);
      Result := c >= 0;
    end;
  end;
  if not Result then begin
    if CxbErr = '' then CxbErr := 'the class cannot be laid out';
    Exit;
  end;
  CxaLayout(c);
  if CxaCErr[c] <> '' then begin CxbErr := CxaCErr[c]; Result := False; Exit; end;
  CtDIVal[cls] := CxaCSize[c]; CtDAlign[cls] := CxaCAlign[c];
  { bases, in declaration order as both sides list them }
  b := CxaCBase0[c];
  for i := 0 to CtListLen(CtDBases[cls]) - 1 do begin
    k := CtListAt(CtDBases[cls], i);
    if CxaBVirtual[b] then CtBOffset[k] := CxaVBaseOffset(c, CxaBCls[b]) else CtBOffset[k] := CxaBOff[b];
    b := CxaBNext[b];
  end;
  m := CxbFirst(cls);
  while m >= 0 do begin
    if CxbIsDataMember(m) then begin
      k := CxbMemoAt(CxbFieldMemo, m);
      if CxbBitWidth(m) >= 0 then CtDIVal[m] := CxaFOff[k] else CtDIVal[m] := CxaFOff[k] div 8;
    end;
    m := CtDNextInScope[m];
  end;
end;

function CxbDSize(cls: Integer): Integer;
var c: Integer;
begin
  Result := -1;
  if not CxbLayout(cls) then Exit;
  if CtDKind[cls] = cdkUnion then Result := CtDIVal[cls]
  else begin c := CxbClass(cls); Result := CxaCDSize[c]; end;   { the call first: it may grow CxaCDSize }
end;

{ the bytes cls occupies as a base subobject: its data size without the
  virtual bases, which the complete object places after its own members
  (basic_ostream<char> is 8 bytes in basic_ostringstream, whose
  _M_stringbuf follows it and whose basic_ios comes last); the data size
  for a class with no virtual bases }
function CxbNvDSize(cls: Integer): Integer;
var c: Integer;
begin
  Result := -1;
  if not CxbLayout(cls) then Exit;
  if CtDKind[cls] = cdkUnion then Result := CtDIVal[cls]
  else begin c := CxbClass(cls); Result := CxaCNVSize[c]; end;
end;

function CxbHasVptr(cls: Integer): Boolean;
var c: Integer;
begin
  Result := False;
  if (CtDKind[cls] = cdkUnion) or not CxbLayout(cls) then Exit;
  c := CxbClass(cls);   { the call first: it may grow CxaCDynamic }
  Result := CxaCDynamic[c];
end;

function CxbVBaseOffset(cls, vb: Integer): Integer;
begin
  Result := -1;
  if CxbLayout(cls) and CxbLayout(vb) then Result := CxaVBaseOffset(CxbClass(cls), CxbClass(vb));
end;

function CxbVBaseSlot(cls, vb: Integer): Integer;
begin
  Result := 0;
  if CxbLayout(cls) and CxbLayout(vb) then Result := CxaVBaseSlot(CxbClass(cls), CxbClass(vb));
end;

function CxbVtable(cls: Integer): Boolean;
var i, c: Integer;
begin
  CxbVtN := 0; CxbVtAddrN := 0;
  Result := CxbLayout(cls) and (CtDKind[cls] <> cdkUnion);
  if not Result then Exit;
  c := CxbClass(cls);
  Result := CxaVtable(c);
  if not Result then begin
    if CxaCErr[c] <> '' then CxbErr := CxaCErr[c] else CxbErr := 'the class has no vtable';
    Exit;
  end;
  CxbVtN := CxaVtN; SetLength(CxbVt, CxbVtN);
  for i := 0 to CxbVtN - 1 do CxbVt[i] := CxaVt[i];
  CxbVtAddrN := CxaVtAddrN;
  SetLength(CxbVtAddr, CxbVtAddrN); SetLength(CxbVtAddrOff, CxbVtAddrN); SetLength(CxbVtAddrCls, CxbVtAddrN);
  for i := 0 to CxbVtAddrN - 1 do begin
    CxbVtAddr[i] := CxaVtAddr[i]; CxbVtAddrOff[i] := CxaVtAddrOff[i];
    CxbVtAddrCls[i] := CxbClsOfCxa[CxaVtAddrCls[i]];
  end;
end;

{ fn's slot in its class's primary vtable: the entry naming fn after the
  first address point, before the next distinct one }
{ found slots, by function and variant ('' '0' '1' '2'): slot + 1, 0 when
  not known. A virtual call needs one slot and the lookup built the class's
  whole vtable group each time, mangled keys and all: two thirds of gcc's
  range-op.cc, whose operator classes have dozens of virtuals. A class's
  vtable does not change once it is laid out; a slot not found (yet) is
  looked up again. }
var
  CxbSlotMemo: array[0..3] of array of Integer;

function CxbSlotMemoIdx(const variant: AnsiString): Integer;
begin
  if variant = '' then Result := 0
  else if variant = '0' then Result := 1
  else if variant = '1' then Result := 2
  else if variant = '2' then Result := 3
  else Result := -1;
end;

function CxbVirtSlot0(fn: Integer; const variant: AnsiString): Integer; forward;

function CxbVirtSlot(fn: Integer; const variant: AnsiString): Integer;
var vi, old, k: Integer;
begin
  vi := CxbSlotMemoIdx(variant);
  if (vi >= 0) and (fn >= 0) and (fn < Length(CxbSlotMemo[vi])) and (CxbSlotMemo[vi][fn] > 0) then
  begin
    Result := CxbSlotMemo[vi][fn] - 1;
    Exit;
  end;
  Result := CxbVirtSlot0(fn, variant);
  if (Result >= 0) and (vi >= 0) and (fn >= 0) then
  begin
    if fn >= Length(CxbSlotMemo[vi]) then
    begin
      old := Length(CxbSlotMemo[vi]);
      SetLength(CxbSlotMemo[vi], fn * 2 + 256);
      for k := old to High(CxbSlotMemo[vi]) do CxbSlotMemo[vi][k] := 0;
    end;
    CxbSlotMemo[vi][fn] := Result + 1;
  end;
end;

function CxbVirtSlot0(fn: Integer; const variant: AnsiString): Integer;
var cls, i, stop: Integer; sym: AnsiString; ok: Boolean;
begin
  Result := -1;
  cls := CtSOwner[CtDScope[fn]];
  if not CxbIsVirtual(cls, fn) then Exit;
  { a pure virtual is still called through its slot (fsb<int>::alloc's
    is_ggc() in gcc's symbol-summary.h); find the slot by its own symbol }
  CxaPureAsSym := (CtDFlags[fn] and cdfPure) <> 0;
  ok := CxbVtable(cls);
  CxaPureAsSym := False;
  if not ok then Exit;
  if (CtDFlags[fn] and cdfDtor) <> 0 then begin
    if variant = '' then sym := CxbSymbol(fn, '1') else sym := CxbSymbol(fn, variant);
  end else sym := CxbSymbol(fn, '');
  { a class shares its address point with its primary bases: the primary
    vtable runs to the next address point that is further on }
  stop := CxbVtN;
  for i := 1 to CxbVtAddrN - 1 do
    if (CxbVtAddr[i] > CxbVtAddr[0]) and (CxbVtAddr[i] < stop) then stop := CxbVtAddr[i];
  for i := CxbVtAddr[0] to stop - 1 do
    if CxbVt[i] = sym then begin Result := i - CxbVtAddr[0]; Exit; end;
end;

{ ---- VTTs and construction vtables (ABI 2.6) ----

  CxbVTT(cls): Boolean
    cls's VTT, entries CxbTT[0..CxbTTN-1] as 'symbol+bytes'; none when cls
    has no virtual bases. Also:
    CxbTTSubCls/Off/Idx[0..CxbTTSubN-1]: where the sub-VTT of the base
      class at that offset starts. A constructor passes &vtt[idx] to that
      base's base-object constructor (C2/D2). The complete-object
      constructor's vtt is _ZTT<cls>; a base-object constructor's is the
      one it receives, since a sub-VTT has the layout of the VTT without
      its virtual-base part.
    CxbTTPtrCls/Off/Idx[0..CxbTTPtrN-1]: the entries a base-object
      constructor of cls stores into its own vptrs, for the subobject
      (class, offset) of a complete cls. Offset 0 is cls itself. For a
      virtual base, the offset is only right in a complete cls, and a
      base-object constructor finds the base through the vbase offset in
      its vtable. Subobjects not listed take cls's complete vtable (CxbVtable).
    CxbTTCCls/Off[0..CxbTTCN-1]: the construction vtable groups the VTT
      points into (CxbCtorVtable).
  CxbCtorVtable(cls, base, off): Boolean
    the construction vtable group for base class `base` at offset off of
    cls, in CxbVt/CxbVtAddr* as CxbVtable fills them; its symbol is
    CxbCtorVtableSymbol(cls, off, base), and the VTT's is CxbVTTSymbol(cls). }

var
  CxbTTN, CxbTTSubN, CxbTTPtrN, CxbTTCN: Integer;
  CxbTT: array of AnsiString;
  CxbTTSubCls, CxbTTSubOff, CxbTTSubIdx, CxbTTPtrCls, CxbTTPtrOff, CxbTTPtrIdx, CxbTTCCls, CxbTTCOff: array of Integer;

function CxbVTT(cls: Integer): Boolean;
var i, c: Integer;
begin
  CxbTTN := 0; CxbTTSubN := 0; CxbTTPtrN := 0; CxbTTCN := 0;
  Result := CxbLayout(cls) and (CtDKind[cls] <> cdkUnion);
  if not Result then Exit;
  c := CxbClass(cls);
  Result := CxaVTT(c);
  if not Result then begin CxbErr := CxaCErr[c]; Exit; end;
  CxbTTN := CxaTTN; SetLength(CxbTT, CxbTTN);
  for i := 0 to CxbTTN - 1 do CxbTT[i] := CxaTT[i];
  CxbTTSubN := CxaTTSubN;
  SetLength(CxbTTSubCls, CxbTTSubN); SetLength(CxbTTSubOff, CxbTTSubN); SetLength(CxbTTSubIdx, CxbTTSubN);
  for i := 0 to CxbTTSubN - 1 do begin
    CxbTTSubCls[i] := CxbClsOfCxa[CxaTTSubCls[i]]; CxbTTSubOff[i] := CxaTTSubOff[i]; CxbTTSubIdx[i] := CxaTTSubIdx[i];
  end;
  CxbTTPtrN := CxaTTPtrN;
  SetLength(CxbTTPtrCls, CxbTTPtrN); SetLength(CxbTTPtrOff, CxbTTPtrN); SetLength(CxbTTPtrIdx, CxbTTPtrN);
  for i := 0 to CxbTTPtrN - 1 do begin
    CxbTTPtrCls[i] := CxbClsOfCxa[CxaTTPtrCls[i]]; CxbTTPtrOff[i] := CxaTTPtrOff[i]; CxbTTPtrIdx[i] := CxaTTPtrIdx[i];
  end;
  CxbTTCN := CxaTTCN;
  SetLength(CxbTTCCls, CxbTTCN); SetLength(CxbTTCOff, CxbTTCN);
  for i := 0 to CxbTTCN - 1 do begin
    CxbTTCCls[i] := CxbClsOfCxa[CxaTTCCls[i]]; CxbTTCOff[i] := CxaTTCOff[i];
  end;
end;

function CxbCtorVtable(cls, base, off: Integer): Boolean;
var i, c: Integer;
begin
  CxbVtN := 0; CxbVtAddrN := 0;
  Result := CxbLayout(cls) and CxbLayout(base) and (CtDKind[cls] <> cdkUnion);
  if not Result then Exit;
  c := CxbClass(cls);
  Result := CxaCtorVtable(c, CxbClass(base), off);
  if not Result then begin
    if CxaCErr[c] <> '' then CxbErr := CxaCErr[c] else CxbErr := 'the base has no vtable';
    Exit;
  end;
  CxbVtN := CxaVtN; SetLength(CxbVt, CxbVtN);
  for i := 0 to CxbVtN - 1 do CxbVt[i] := CxaVt[i];
  CxbVtAddrN := CxaVtAddrN;
  SetLength(CxbVtAddr, CxbVtAddrN); SetLength(CxbVtAddrOff, CxbVtAddrN); SetLength(CxbVtAddrCls, CxbVtAddrN);
  for i := 0 to CxbVtAddrN - 1 do begin
    CxbVtAddr[i] := CxaVtAddr[i]; CxbVtAddrOff[i] := CxaVtAddrOff[i];
    CxbVtAddrCls[i] := CxbClsOfCxa[CxaVtAddrCls[i]];
  end;
end;

function CxbCtorVtableSymbol(cls, off, base: Integer): AnsiString;
begin
  CxbErr := '';
  Result := CxaMangleCtorVtable(CxbClass(cls), off, CxbClass(base));
end;

function CxbVTTSymbol(cls: Integer): AnsiString;
begin
  CxbErr := '';
  Result := CxaMangleSpecial('TT', CxaTyNamed(CxbDeclName(cls)));
end;
