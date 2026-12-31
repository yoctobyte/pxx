{ ============================================================================
  cxx_abi.inc -- the Itanium C++ ABI: name mangling (and, later, the layout
  rules for classes, vtables, virtual bases and type_info).

  Ticket: feature-cpp17-a-typed-cpp17-frontend-on-libstdcxx, workstream B.

  Why exactly-g++: the C++17 frontend links the system libstdc++.so.6, whose
  out-of-line symbols (std::cout, the extern-template instantiations of
  basic_string, ...) are found by their mangled names. A name that differs
  from g++'s by one character is an undefined symbol at link time, or worse,
  a different overload. The oracle is `nm` of a g++ object; the test row
  test/cpp17/abi_mangle.pas prints our names and diffs them against it.

  Self-contained on purpose: it has its own small entity model (names and
  types, below) so it can be written and tested before the frontend's AST
  exists. The frontend translates its resolved entities into these tables
  and asks for a symbol; nothing here looks at tokens or the C frontend.

  ## The model

  A NAME (CxaN*) is one entity in a scope chain: a namespace, a class, a
  function, a variable, or a special unqualified name (a constructor `C1`,
  a destructor `D0`, an operator `pl`, written as the ABI spells them;
  kind cxnRaw). Each has a parent (-1 = the global scope), optional
  template arguments (a list in CxaArg*) and optional ABI tags.

  A TYPE (CxaT*) is a builtin (the ABI's code, e.g. 'i', 'Dn'), a named
  class or enum, a pointer, an lvalue or rvalue reference, a function type,
  an array, a pointer to member, a template parameter (T_, T0_, ...) or a
  pack expansion (Dp). cv-qualification is a bit set on the node
  (1 const, 2 volatile, 4 restrict).

  Lists (parameter types, template arguments) live in CxaLst: a handle h
  is an index whose cell holds the count, followed by the items.

  ## Substitutions

  The ABI compresses a repeated component to S_, S0_, S1_, ... The
  candidates are the prefixes of nested names, template names, template-ids
  and every type except builtins, each added after it has been mangled
  (post-order). Two components are "the same" when their mangling WITHOUT
  substitutions is equal; that is the key stored in CxaSubKey. The std
  abbreviations (St, Sa, Sb, Ss, Si, So, Sd) are not candidates themselves.

  ## ABI tags

  A name may carry tags (`__attribute__((abi_tag("x")))`, written
  B1x after its unqualified name). A namespace's tags are inherited by its
  members without being written (that is how std::__cxx11 tags
  basic_string). A function or variable whose type mentions a tagged type
  (the return type, recursing into template arguments) gets the tags its
  parameters do not already carry, as g++ does: std::string f() is
  _Z1fB5cxx11v.
  ============================================================================ }

const
  cxnNamespace = 1;
  cxnClass     = 2;   { class, struct, union, enum: anything that is a type }
  cxnFunc      = 3;
  cxnVar       = 4;
  cxnRaw       = 5;   { the ident is already ABI text: C1, D0, pl, cv... }
  cxnConv      = 6;   { conversion operator: `cv` + CxaNTy }
  cxnLambda    = 8;   { a closure type: CxaNTy is a CxaTyFunc whose params are the
                        lambda's; CxaNDisc its number among same-signature lambdas
                        of one context (0 = first). Under a cxnVar parent the
                        context is that variable's initializer: 3lamM UliE_ }
  cxnUnnamed   = 9;   { an unnamed class or enum without a typedef name: Ut_, Ut0_;
                        CxaNDisc its number }
  cxnLocal     = 7;   { the body of a function: CxaNFn names it, CxaNTy is its
                        function type (cv/refq for a member); entities declared
                        in it are its children and mangle as Z<encoding>E<name> }

  cxtBuiltin = 1;
  cxtNamed   = 2;
  cxtPtr     = 3;
  cxtLRef    = 4;
  cxtRRef    = 5;
  cxtFunc    = 6;
  cxtArray   = 7;
  cxtMemPtr  = 8;
  cxtTParam  = 9;
  cxtPack    = 10;  { a pack expansion T... : Dp <type> }
  cxtDecltype = 11; { decltype(e): CxaTSub = the expression; Dt e E for an
                      id-expression or member access, DT e E otherwise }
  cxtDepMember = 12; { typename Q::name (Q not a class name: T_, decltype):
                      N <Q> <source-name> [<template-args>] E; CxaTSub = Q,
                      CxaTCode = name, CxaTList = template args or -1 }
  cxtComplex = 13;  { _Complex T (gcc's __complex__): C <type>, substitutable
                      as a pointer is; CxaTSub = T }

  { expressions (CxaE*), in decltype and in template arguments: ABI 5.1.6 }
  cxxeLit     = 1;   { L <type> <value> E: CxaETy, CxaEVal }
  cxxeFParam  = 2;   { fp_ fp0_ ...: CxaEVal = the parameter's index }
  cxxeTParam  = 3;   { T_ T0_ ...: CxaEVal = the template parameter's index }
  cxxeUnary   = 4;   { <operator-name> A: CxaEOp }
  cxxeBinary  = 5;   { <operator-name> A B }
  cxxeCall    = 6;   { cl A <args> E: CxaEList }
  cxxeName    = 7;   { an unresolved name: <source-name> [<template-args>]: CxaEOp = name, CxaEList }
  cxxeScoped  = 8;   { Q::name: sr <type Q> <source-name> [<template-args>]: CxaETy }
  cxxeMember  = 9;   { dt / pt A <source-name>: CxaEVal 1 = -> }
  cxxeSizeofT = 10;  { st <type> }
  cxxeSizeofE = 11;  { sz A }
  cxxeCast    = 12;  { CxaEOp (cv sc cc rc dc) <type> A, or cv <type> _ <args> E for more than one }
  cxxeSizeofPack = 13; { sZ A: A is the pack (a template or function parameter) }
  cxxePackExp = 14;  { sp A: a pack expansion A... }
  cxxeCond    = 15;  { qu A B C: CxaEList = the three }
  cxxeFold    = 16;  { CxaEVal 0 fl, 1 fr (A), 2 fL, 3 fR (A B, source order); CxaEOp = the operator code }
  cxxeNew     = 17;  { nw / na <placement>* _ <type> (pi <args>* E | il <args>* E | E):
                       CxaETy, CxaEA = placement list or -1, CxaEList = initializer or -1,
                       CxaEVal bit 1 array, bit 2 braced }
  cxxeDelete  = 18;  { dl / da A: CxaEVal 1 = delete[] }
  cxxeThrow   = 19;  { tw A, or tr (A = -1) }
  cxxeBraced  = 20;  { tl <type> <args>* E, or il <args>* E (CxaETy = -1): CxaEList }
  cxxeAlignofT = 21; { at <type> }
  cxxeAlignofE = 22; { az A }
  cxxeNoexcept = 23; { nx A }
  cxxeFloatLit = 24; { L <type> <hex of the IEEE bits> E: CxaEOp = the hex digits }
  cxxeEntity  = 25;  { L_Z <encoding> E: a function named by an expression and
                       resolved where the template is defined. CxaEA = the
                       name, CxaETy = its function type; the encoding shares
                       the enclosing substitutions }

  cxaType  = 1;     { template argument kinds }
  cxaLit   = 2;     { an integer literal: CxaArgTy is the builtin type, CxaArgVal the value }
  cxaPack  = 3;     { an argument pack: CxaArgTy is a list handle of arguments }
  cxaTmpl  = 4;     { a template template argument: CxaArgTy is a NAME }
  cxaAddr  = 5;     { &entity: CxaArgTy is its NAME, CxaArgVal its function type
                      (-1: a variable); written X ad L <encoding> E E }
  cxaRef   = 6;     { an entity bound to a reference parameter: L <encoding> E }
  cxaExpr  = 7;     { an expression: CxaArgTy is a CxaE handle; X <expr> E, but a
                      literal is L...E and a template parameter T_ }

var
  CxaNN: Integer = 0;
  CxaNKind, CxaNParent, CxaNArgs, CxaNTy: array of Integer;
  CxaNIdent, CxaNTags: array of AnsiString;
  CxaNFn, CxaNDisc: array of Integer;
  CxaNInternal: array of Boolean;       { internal linkage at namespace scope: g++ writes L<source-name> }   { cxnLocal's function; a local entity's
                                          occurrence number (0 = first, no discriminator) }

  CxaTN: Integer = 0;
  CxaTKind, CxaTCV, CxaTSub, CxaTSub2, CxaTList, CxaTRefQ: array of Integer;
  CxaTCode: array of AnsiString;
  CxaTVariadic, CxaTNoexcept: array of Boolean;

  CxaEN: Integer = 0;
  CxaEKind, CxaEA, CxaEB, CxaEList, CxaETy: array of Integer;
  CxaEOp: array of AnsiString;
  CxaEVal: array of Int64;
  CxaArgN: Integer = 0;
  CxaArgKind, CxaArgTy: array of Integer;
  CxaArgVal: array of Int64;

  CxaLstN: Integer = 0;
  CxaLst: array of Integer;

  CxaSubN: Integer = 0;
  CxaSubKey: array of AnsiString;
  CxaRawMode: Boolean = False;    { True: mangle without substitutions (computes keys) }
  { True: unqualified names without their ABI tags (CxaVKey). An override
    matches by name, parameters and qualifiers: `std::string do_grouping ()
    const override` in a user's numpunct<char> carries [abi:cxx11] from its
    return type, the base's in std::__cxx11 does not, and the override took
    a new vtable slot -- libstdc++'s grouping () called the base's }
  CxaNoTags: Boolean = False;
  CxaStdNs: Integer = -1;         { the name node of ::std, created on first use }

function CxaIntStr(v: Int64): AnsiString;
var neg: Boolean; s: AnsiString;
begin
  if v = 0 then begin Result := '0'; Exit; end;
  neg := v < 0;
  if neg then v := -v;
  s := '';
  while v > 0 do begin
    s := Chr(Ord('0') + Integer(v mod 10)) + s;
    v := v div 10;
  end;
  if neg then s := '-' + s;
  Result := s;
end;

function CxaSrcName(const s: AnsiString): AnsiString;
begin
  Result := CxaIntStr(Length(s)) + s;
end;

{ ---- construction ---- }

function CxaList(n: Integer): Integer;
var i: Integer;
begin
  if CxaLstN + n + 1 > Length(CxaLst) then SetLength(CxaLst, (CxaLstN + n + 1) * 2 + 64);
  Result := CxaLstN;
  CxaLst[CxaLstN] := n;
  for i := 1 to n do CxaLst[CxaLstN + i] := -1;
  CxaLstN := CxaLstN + n + 1;
end;

procedure CxaListSet(h, i, v: Integer);
begin
  CxaLst[h + 1 + i] := v;
end;

function CxaListLen(h: Integer): Integer;
begin
  if h < 0 then Result := 0 else Result := CxaLst[h];
end;

function CxaListAt(h, i: Integer): Integer;
begin
  Result := CxaLst[h + 1 + i];
end;

function CxaName(parent, kind: Integer; const ident: AnsiString): Integer;
begin
  if CxaNN >= Length(CxaNKind) then begin
    SetLength(CxaNKind, CxaNN * 2 + 64); SetLength(CxaNParent, CxaNN * 2 + 64);
    SetLength(CxaNArgs, CxaNN * 2 + 64); SetLength(CxaNTy, CxaNN * 2 + 64);
    SetLength(CxaNIdent, CxaNN * 2 + 64); SetLength(CxaNTags, CxaNN * 2 + 64);
    SetLength(CxaNFn, CxaNN * 2 + 64); SetLength(CxaNDisc, CxaNN * 2 + 64);
    SetLength(CxaNInternal, CxaNN * 2 + 64);
  end;
  Result := CxaNN;
  CxaNKind[Result] := kind; CxaNParent[Result] := parent; CxaNArgs[Result] := -1;
  CxaNTy[Result] := -1; CxaNIdent[Result] := ident; CxaNTags[Result] := '';
  CxaNFn[Result] := -1; CxaNDisc[Result] := 0; CxaNInternal[Result] := False;
  CxaNN := CxaNN + 1;
end;

{ the scope of a function body: fnTy is CxaTyFunc(ret, params, variadic),
  with CxaTCV / CxaTRefQ set for a qualified member function }
function CxaLocalScope(fn, fnTy: Integer): Integer;
begin
  Result := CxaName(-1, cxnLocal, '');
  CxaNFn[Result] := fn; CxaNTy[Result] := fnTy;
end;

function CxaStd: Integer;
begin
  if CxaStdNs < 0 then CxaStdNs := CxaName(-1, cxnNamespace, 'std');
  Result := CxaStdNs;
end;

{ tags: comma separated; kept sorted and unique, as g++ writes them }
function CxaTagsHas(const tags, t: AnsiString): Boolean;
begin
  Result := Pos(',' + t + ',', ',' + tags + ',') > 0;
end;

function CxaTagsAdd(const tags, t: AnsiString): AnsiString;
var parts: array of AnsiString; n, i, j, p: Integer; s, cur: AnsiString;
begin
  if (t = '') or CxaTagsHas(tags, t) then begin Result := tags; Exit; end;
  s := tags; n := 0;
  SetLength(parts, 0);
  while s <> '' do begin
    p := Pos(',', s);
    if p = 0 then begin cur := s; s := ''; end
    else begin cur := Copy(s, 1, p - 1); s := Copy(s, p + 1, Length(s)); end;
    SetLength(parts, n + 1); parts[n] := cur; n := n + 1;
  end;
  SetLength(parts, n + 1); parts[n] := t; n := n + 1;
  for i := 1 to n - 1 do begin
    cur := parts[i]; j := i - 1;
    while (j >= 0) and (parts[j] > cur) do begin parts[j + 1] := parts[j]; j := j - 1; end;
    parts[j + 1] := cur;
  end;
  Result := parts[0];
  for i := 1 to n - 1 do Result := Result + ',' + parts[i];
end;

procedure CxaNameTag(n: Integer; const tag: AnsiString);
begin
  CxaNTags[n] := CxaTagsAdd(CxaNTags[n], tag);
end;

procedure CxaNameArgs(n, argList: Integer);
begin
  CxaNArgs[n] := argList;
end;

function CxaTyNew(kind: Integer): Integer;
begin
  if CxaTN >= Length(CxaTKind) then begin
    SetLength(CxaTKind, CxaTN * 2 + 64); SetLength(CxaTCV, CxaTN * 2 + 64);
    SetLength(CxaTSub, CxaTN * 2 + 64); SetLength(CxaTSub2, CxaTN * 2 + 64);
    SetLength(CxaTList, CxaTN * 2 + 64); SetLength(CxaTRefQ, CxaTN * 2 + 64);
    SetLength(CxaTCode, CxaTN * 2 + 64); SetLength(CxaTVariadic, CxaTN * 2 + 64);
    SetLength(CxaTNoexcept, CxaTN * 2 + 64);
  end;
  Result := CxaTN;
  CxaTKind[Result] := kind; CxaTCV[Result] := 0; CxaTSub[Result] := -1; CxaTSub2[Result] := -1;
  CxaTList[Result] := -1; CxaTRefQ[Result] := 0; CxaTCode[Result] := ''; CxaTVariadic[Result] := False;
  CxaTNoexcept[Result] := False;
  CxaTN := CxaTN + 1;
end;

function CxaTyBuiltin(const code: AnsiString): Integer;
begin
  Result := CxaTyNew(cxtBuiltin); CxaTCode[Result] := code;
end;

function CxaTyNamed(n: Integer): Integer;
begin
  Result := CxaTyNew(cxtNamed); CxaTSub[Result] := n;
end;

function CxaTyWrap(kind, t: Integer): Integer;
begin
  Result := CxaTyNew(kind); CxaTSub[Result] := t;
end;

function CxaTyPtr(t: Integer): Integer;  begin Result := CxaTyWrap(cxtPtr, t); end;
function CxaTyLRef(t: Integer): Integer; begin Result := CxaTyWrap(cxtLRef, t); end;
function CxaTyRRef(t: Integer): Integer; begin Result := CxaTyWrap(cxtRRef, t); end;
function CxaTyPack(t: Integer): Integer; begin Result := CxaTyWrap(cxtPack, t); end;

{ a copy of t with cv bits added }
function CxaTyCV(t, cv: Integer): Integer;
begin
  Result := CxaTyNew(CxaTKind[t]);
  CxaTCV[Result] := CxaTCV[t] or cv; CxaTSub[Result] := CxaTSub[t]; CxaTSub2[Result] := CxaTSub2[t];
  CxaTList[Result] := CxaTList[t]; CxaTRefQ[Result] := CxaTRefQ[t];
  CxaTCode[Result] := CxaTCode[t]; CxaTVariadic[Result] := CxaTVariadic[t];
  CxaTNoexcept[Result] := CxaTNoexcept[t];
end;

{ a function type: ret, params (list handle); for a member function type,
  cv = its cv-qualifiers and refq 1 = &, 2 = && }
function CxaTyFunc(ret, params: Integer; variadic: Boolean): Integer;
begin
  Result := CxaTyNew(cxtFunc); CxaTSub[Result] := ret; CxaTList[Result] := params;
  CxaTVariadic[Result] := variadic;
end;

function CxaTyArray(dim: Int64; elem: Integer): Integer;
begin
  Result := CxaTyNew(cxtArray); CxaTSub[Result] := elem; CxaTCode[Result] := CxaIntStr(dim);
end;

{ an array whose bound is a template parameter (T (&)[N]): RAT0__T_ }
function CxaTyArrayDep(dimTy, elem: Integer): Integer;
begin
  Result := CxaTyNew(cxtArray); CxaTSub[Result] := elem; CxaTSub2[Result] := dimTy;
end;

function CxaTyMemPtr(cls, mem: Integer): Integer;
begin
  Result := CxaTyNew(cxtMemPtr); CxaTSub[Result] := cls; CxaTSub2[Result] := mem;
end;

{ template parameter number idx (0-based) of the innermost template }
function CxaTyTParam(idx: Integer): Integer;
begin
  Result := CxaTyNew(cxtTParam); CxaTSub[Result] := idx;
end;

function CxaArgNew(kind, ty: Integer; val: Int64): Integer;
begin
  if CxaArgN >= Length(CxaArgKind) then begin
    SetLength(CxaArgKind, CxaArgN * 2 + 64); SetLength(CxaArgTy, CxaArgN * 2 + 64);
    SetLength(CxaArgVal, CxaArgN * 2 + 64);
  end;
  Result := CxaArgN;
  CxaArgKind[Result] := kind; CxaArgTy[Result] := ty; CxaArgVal[Result] := val;
  CxaArgN := CxaArgN + 1;
end;

function CxaArgType(t: Integer): Integer;              begin Result := CxaArgNew(cxaType, t, 0); end;
function CxaArgExpr(e: Integer): Integer;              begin Result := CxaArgNew(cxaExpr, e, 0); end;

function CxaTyDecltype(e: Integer): Integer;
begin
  Result := CxaTyNew(cxtDecltype); CxaTSub[Result] := e;
end;

{ typename q::name<targs> for a q that is not a class name }
function CxaTyDependent(q: Integer; const name: AnsiString; targs: Integer): Integer;
begin
  Result := CxaTyNew(cxtDepMember); CxaTSub[Result] := q; CxaTCode[Result] := name; CxaTList[Result] := targs;
end;

function CxaExNew(kind: Integer): Integer;
begin
  if CxaEN >= Length(CxaEKind) then begin
    SetLength(CxaEKind, CxaEN * 2 + 64); SetLength(CxaEA, CxaEN * 2 + 64); SetLength(CxaEB, CxaEN * 2 + 64);
    SetLength(CxaEList, CxaEN * 2 + 64); SetLength(CxaETy, CxaEN * 2 + 64);
    SetLength(CxaEOp, CxaEN * 2 + 64); SetLength(CxaEVal, CxaEN * 2 + 64);
  end;
  Result := CxaEN;
  CxaEKind[Result] := kind; CxaEA[Result] := -1; CxaEB[Result] := -1; CxaEList[Result] := -1;
  CxaETy[Result] := -1; CxaEOp[Result] := ''; CxaEVal[Result] := 0;
  CxaEN := CxaEN + 1;
end;

function CxaExLit(t: Integer; v: Int64): Integer;
begin Result := CxaExNew(cxxeLit); CxaETy[Result] := t; CxaEVal[Result] := v; end;
function CxaExFParam(idx: Integer): Integer;
begin Result := CxaExNew(cxxeFParam); CxaEVal[Result] := idx; end;
function CxaExTParam(idx: Integer): Integer;
begin Result := CxaExNew(cxxeTParam); CxaEVal[Result] := idx; end;
{ op: the ABI's operator code (pl, ng, ...) }
function CxaExUnary(const op: AnsiString; a: Integer): Integer;
begin Result := CxaExNew(cxxeUnary); CxaEOp[Result] := op; CxaEA[Result] := a; end;
function CxaExBinary(const op: AnsiString; a, b: Integer): Integer;
begin Result := CxaExNew(cxxeBinary); CxaEOp[Result] := op; CxaEA[Result] := a; CxaEB[Result] := b; end;
function CxaExCall(fn, args: Integer): Integer;
begin Result := CxaExNew(cxxeCall); CxaEA[Result] := fn; CxaEList[Result] := args; end;
function CxaExName(const name: AnsiString; targs: Integer): Integer;
begin Result := CxaExNew(cxxeName); CxaEOp[Result] := name; CxaEList[Result] := targs; end;
function CxaExScoped(q: Integer; const name: AnsiString; targs: Integer): Integer;
begin Result := CxaExNew(cxxeScoped); CxaETy[Result] := q; CxaEOp[Result] := name; CxaEList[Result] := targs; end;
function CxaExMember(a: Integer; const name: AnsiString; arrow: Boolean): Integer;
begin Result := CxaExNew(cxxeMember); CxaEA[Result] := a; CxaEOp[Result] := name; CxaEVal[Result] := Ord(arrow); end;
function CxaExSizeofType(t: Integer): Integer;
begin Result := CxaExNew(cxxeSizeofT); CxaETy[Result] := t; end;
function CxaExSizeofExpr(a: Integer): Integer;
begin Result := CxaExNew(cxxeSizeofE); CxaEA[Result] := a; end;
{ code: cv (functional / C-style), sc, cc, rc, dc; args: a list of expressions }
function CxaExSizeofPack(a: Integer): Integer;
begin Result := CxaExNew(cxxeSizeofPack); CxaEA[Result] := a; end;
function CxaExPackExp(a: Integer): Integer;
begin Result := CxaExNew(cxxePackExp); CxaEA[Result] := a; end;
function CxaExCond(lst: Integer): Integer;
begin Result := CxaExNew(cxxeCond); CxaEList[Result] := lst; end;
function CxaExFold(kind: Integer; const op: AnsiString; a, b: Integer): Integer;
begin Result := CxaExNew(cxxeFold); CxaEVal[Result] := kind; CxaEOp[Result] := op; CxaEA[Result] := a; CxaEB[Result] := b; end;
function CxaExNewE(t, placement, init: Integer; isArray, braced: Boolean): Integer;
begin
  Result := CxaExNew(cxxeNew); CxaETy[Result] := t; CxaEA[Result] := placement; CxaEList[Result] := init;
  CxaEVal[Result] := Ord(isArray) or (Ord(braced) * 2);
end;
function CxaExDelete(a: Integer; isArray: Boolean): Integer;
begin Result := CxaExNew(cxxeDelete); CxaEA[Result] := a; CxaEVal[Result] := Ord(isArray); end;
function CxaExThrow(a: Integer): Integer;
begin Result := CxaExNew(cxxeThrow); CxaEA[Result] := a; end;
{ T{args} (t >= 0) or a bare {args} (t = -1) }
function CxaExBraced(t, args: Integer): Integer;
begin Result := CxaExNew(cxxeBraced); CxaETy[Result] := t; CxaEList[Result] := args; end;
function CxaExAlignofType(t: Integer): Integer;
begin Result := CxaExNew(cxxeAlignofT); CxaETy[Result] := t; end;
function CxaExAlignofExpr(a: Integer): Integer;
begin Result := CxaExNew(cxxeAlignofE); CxaEA[Result] := a; end;
function CxaExNoexcept(a: Integer): Integer;
begin Result := CxaExNew(cxxeNoexcept); CxaEA[Result] := a; end;
{ hex: the value's IEEE bits as lowercase hex digits, high first (g++ writes
  16 for a double, 8 for a float) }
function CxaExFloatLit(t: Integer; const hex: AnsiString): Integer;
begin Result := CxaExNew(cxxeFloatLit); CxaETy[Result] := t; CxaEOp[Result] := hex; end;
function CxaExCast(const code: AnsiString; t, args: Integer): Integer;
begin Result := CxaExNew(cxxeCast); CxaEOp[Result] := code; CxaETy[Result] := t; CxaEList[Result] := args; end;
function CxaExEntity(n, fnTy: Integer): Integer;
begin Result := CxaExNew(cxxeEntity); CxaEA[Result] := n; CxaETy[Result] := fnTy; end;

{ the ABI's <operator-name> for a C++ operator token; arity 1 or 2; '' for none }
function CxaOpCode(const tok: AnsiString; arity: Integer): AnsiString;
begin
  Result := '';
  if arity = 1 then begin
    if tok = '+' then Result := 'ps' else if tok = '-' then Result := 'ng'
    else if tok = '&' then Result := 'ad' else if tok = '*' then Result := 'de'
    else if tok = '~' then Result := 'co' else if tok = '!' then Result := 'nt'
    else if tok = '++' then Result := 'pp' else if tok = '--' then Result := 'mm';
    Exit;
  end;
  if tok = '+' then Result := 'pl' else if tok = '-' then Result := 'mi'
  else if tok = '*' then Result := 'ml' else if tok = '/' then Result := 'dv'
  else if tok = '%' then Result := 'rm' else if tok = '&' then Result := 'an'
  else if tok = '|' then Result := 'or' else if tok = '^' then Result := 'eo'
  else if tok = '=' then Result := 'aS' else if tok = '+=' then Result := 'pL'
  else if tok = '-=' then Result := 'mI' else if tok = '*=' then Result := 'mL'
  else if tok = '/=' then Result := 'dV' else if tok = '%=' then Result := 'rM'
  else if tok = '&=' then Result := 'aN' else if tok = '|=' then Result := 'oR'
  else if tok = '^=' then Result := 'eO' else if tok = '<<' then Result := 'ls'
  else if tok = '>>' then Result := 'rs' else if tok = '<<=' then Result := 'lS'
  else if tok = '>>=' then Result := 'rS' else if tok = '==' then Result := 'eq'
  else if tok = '!=' then Result := 'ne' else if tok = '<' then Result := 'lt'
  else if tok = '>' then Result := 'gt' else if tok = '<=' then Result := 'le'
  else if tok = '>=' then Result := 'ge' else if tok = '&&' then Result := 'aa'
  else if tok = '||' then Result := 'oo' else if tok = ',' then Result := 'cm'
  else if tok = '->*' then Result := 'pm';
end;
function CxaArgLit(t: Integer; v: Int64): Integer;     begin Result := CxaArgNew(cxaLit, t, v); end;
function CxaArgPackOf(lst: Integer): Integer;          begin Result := CxaArgNew(cxaPack, lst, 0); end;
function CxaArgTemplate(n: Integer): Integer;          begin Result := CxaArgNew(cxaTmpl, n, 0); end;
{ &f (fnTy = its CxaTyFunc) or &v (fnTy = -1) as a template argument }
function CxaArgAddrOf(n, fnTy: Integer): Integer;      begin Result := CxaArgNew(cxaAddr, n, fnTy); end;
function CxaArgRefTo(n, fnTy: Integer): Integer;       begin Result := CxaArgNew(cxaRef, n, fnTy); end;

{ ---- substitutions ---- }

{ one symbol's mangling is a generation: the substitution table and the
  raw (substitution-free) strings of types and prefixes, computed again
  and again as substitution keys, last that long. A std::variant of ~100
  alternatives in a lambda's enclosing function (llvm
  OpenMPDecompositionTest) made every key a full re-mangle and every
  lookup a linear scan: 40 minutes and not done }
var
  CxaGen: Integer = 1;
  CxaSubHash: array of Integer;      { slot -> index + 1, 0 = empty }
  CxaSubHashGen: array of Integer;
  CxaRawTGen, CxaRawPGen: array of Integer;
  CxaRawTStr, CxaRawPStr: array of AnsiString;
  { the slots filled this generation (type t as t, prefix n as -n - 1),
    emptied at the next: kept, every node's string stayed alive for the
    whole unit, and OpenMPDecompositionTest grew past 80 GB }
  CxaRawUsed: array of Integer;
  CxaRawUsedN: Integer = 0;

procedure CxaSubReset;
var i, k: Integer;
begin
  CxaSubN := 0;
  Inc(CxaGen);
  for i := 0 to CxaRawUsedN - 1 do begin
    k := CxaRawUsed[i];
    if k >= 0 then CxaRawTStr[k] := '' else CxaRawPStr[-k - 1] := '';
  end;
  CxaRawUsedN := 0;
end;

procedure CxaRawNoteUsed(k: Integer);
begin
  if CxaRawUsedN >= Length(CxaRawUsed) then SetLength(CxaRawUsed, CxaRawUsedN * 2 + 64);
  CxaRawUsed[CxaRawUsedN] := k;
  Inc(CxaRawUsedN);
end;

function CxaSubHashOf(const key: AnsiString): Integer;
var i: Integer; h: LongWord;
begin
  h := 2166136261;
  for i := 1 to Length(key) do h := (h xor Ord(key[i])) * 16777619;
  Result := Integer(h and LongWord(Length(CxaSubHash) - 1));
end;

procedure CxaSubRehash;
var i, j, n: Integer;
begin
  n := Length(CxaSubHash) * 2;
  if n < 256 then n := 256;
  SetLength(CxaSubHash, n); SetLength(CxaSubHashGen, n);
  for i := 0 to n - 1 do CxaSubHashGen[i] := 0;
  for i := 0 to CxaSubN - 1 do begin
    j := CxaSubHashOf(CxaSubKey[i]);
    while CxaSubHashGen[j] = CxaGen do j := (j + 1) and (n - 1);
    CxaSubHashGen[j] := CxaGen; CxaSubHash[j] := i + 1;
  end;
end;

function CxaSubFind(const key: AnsiString): Integer;
var j: Integer;
begin
  Result := -1;
  if CxaRawMode or (Length(CxaSubHash) = 0) then Exit;
  j := CxaSubHashOf(key);
  while CxaSubHashGen[j] = CxaGen do begin
    if CxaSubKey[CxaSubHash[j] - 1] = key then begin Result := CxaSubHash[j] - 1; Exit; end;
    j := (j + 1) and (Length(CxaSubHash) - 1);
  end;
end;

procedure CxaSubAdd(const key: AnsiString);
var j: Integer;
begin
  if CxaRawMode then Exit;
  if CxaSubFind(key) >= 0 then Exit;
  if CxaSubN >= Length(CxaSubKey) then SetLength(CxaSubKey, CxaSubN * 2 + 32);
  CxaSubKey[CxaSubN] := key;
  CxaSubN := CxaSubN + 1;
  if CxaSubN * 2 > Length(CxaSubHash) then CxaSubRehash
  else begin
    j := CxaSubHashOf(key);
    while CxaSubHashGen[j] = CxaGen do j := (j + 1) and (Length(CxaSubHash) - 1);
    CxaSubHashGen[j] := CxaGen; CxaSubHash[j] := CxaSubN;
  end;
end;

{ S_, S0_, ..., S9_, SA_, ..., SZ_, S10_, ... }
function CxaSubRef(i: Integer): AnsiString;
const digs = '0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ';
var s: AnsiString; v: Integer;
begin
  if i = 0 then begin Result := 'S_'; Exit; end;
  v := i - 1; s := '';
  repeat
    s := digs[(v mod 36) + 1] + s;
    v := v div 36;
  until v = 0;
  Result := 'S' + s + '_';
end;

{ ---- the mangler proper ---- }

function CxaMType(t: Integer): AnsiString; forward;
function CxaMPrefix(n: Integer; addSelf: Boolean): AnsiString; forward;

function CxaCVStr(cv: Integer): AnsiString;
begin
  Result := '';
  if (cv and 4) <> 0 then Result := Result + 'r';
  if (cv and 2) <> 0 then Result := Result + 'V';
  if (cv and 1) <> 0 then Result := Result + 'K';
end;

{ (the generation is negated under CxaNoTags: its strings differ) }
function CxaRawGen: Integer;
begin
  if CxaNoTags then Result := -CxaGen else Result := CxaGen;
end;

function CxaRawType(t: Integer): AnsiString;
var save: Boolean; i: Integer;
begin
  if (t >= 0) and (t < Length(CxaRawTGen)) and (CxaRawTGen[t] = CxaRawGen) then begin
    Result := CxaRawTStr[t]; Exit;
  end;
  save := CxaRawMode; CxaRawMode := True;
  Result := CxaMType(t);
  CxaRawMode := save;
  if t >= 0 then begin
    if t >= Length(CxaRawTGen) then begin
      i := Length(CxaRawTGen);
      SetLength(CxaRawTGen, t * 2 + 64); SetLength(CxaRawTStr, t * 2 + 64);
      while i < Length(CxaRawTGen) do begin CxaRawTGen[i] := 0; Inc(i); end;
    end;
    CxaRawTGen[t] := CxaRawGen; CxaRawTStr[t] := Result;
    CxaRawNoteUsed(t);
  end;
end;

function CxaRawPrefix(n: Integer): AnsiString;
var save: Boolean; i: Integer;
begin
  if (n >= 0) and (n < Length(CxaRawPGen)) and (CxaRawPGen[n] = CxaRawGen) then begin
    Result := CxaRawPStr[n]; Exit;
  end;
  save := CxaRawMode; CxaRawMode := True;
  Result := CxaMPrefix(n, True);
  CxaRawMode := save;
  if n >= 0 then begin
    if n >= Length(CxaRawPGen) then begin
      i := Length(CxaRawPGen);
      SetLength(CxaRawPGen, n * 2 + 64); SetLength(CxaRawPStr, n * 2 + 64);
      while i < Length(CxaRawPGen) do begin CxaRawPGen[i] := 0; Inc(i); end;
    end;
    CxaRawPGen[n] := CxaRawGen; CxaRawPStr[n] := Result;
    CxaRawNoteUsed(-n - 1);
  end;
end;

function CxaMTArgs(lst: Integer): AnsiString; forward;
function CxaEntityEncoding(n, fnTy: Integer): AnsiString; forward;

function CxaMExpr(e: Integer): AnsiString; forward;

function CxaMArg(a: Integer): AnsiString;
var t, e: Integer;
begin
  case CxaArgKind[a] of
    { a pack expansion among template arguments is an argument pack of it: J Dp... E }
    cxaType: if CxaTKind[CxaArgTy[a]] = cxtPack then Result := 'J' + CxaMType(CxaArgTy[a]) + 'E'
             else Result := CxaMType(CxaArgTy[a]);
    cxaExpr: begin
      e := CxaArgTy[a];
      { a literal is an <expr-primary>, written bare; a non-type template
        parameter is an <expression>, X T_ E (g++: gcc's pp_wide_integer
        <N, C> (pretty_printer *, const poly_int<N, C> &) is
        ...RK8poly_intIXT_ET0_E) }
      if CxaEKind[e] = cxxeLit then Result := CxaMExpr(e)
      else Result := 'X' + CxaMExpr(e) + 'E';
    end;
    cxaLit: begin
      t := CxaArgTy[a];
      if CxaArgVal[a] < 0 then Result := 'L' + CxaMType(t) + 'n' + CxaIntStr(-CxaArgVal[a]) + 'E'
      else Result := 'L' + CxaMType(t) + CxaIntStr(CxaArgVal[a]) + 'E';
    end;
    cxaAddr: Result := 'XadL_Z' + CxaEntityEncoding(CxaArgTy[a], Integer(CxaArgVal[a])) + 'EE';
    cxaRef:  Result := 'L_Z' + CxaEntityEncoding(CxaArgTy[a], Integer(CxaArgVal[a])) + 'E';
    cxaPack: Result := 'J' + Copy(CxaMTArgs(CxaArgTy[a]), 2, MaxInt);   { I...E -> J...E }
    cxaTmpl: Result := CxaMPrefix(CxaArgTy[a], True);
  else
    Result := '?';
  end;
end;

function CxaMTArgs(lst: Integer): AnsiString;
var i: Integer;
begin
  Result := 'I';
  for i := 0 to CxaListLen(lst) - 1 do Result := Result + CxaMArg(CxaListAt(lst, i));
  Result := Result + 'E';
end;

function CxaMParamIdx(const pre: AnsiString; idx: Int64): AnsiString;
begin
  if idx = 0 then Result := pre + '_' else Result := pre + CxaIntStr(idx - 1) + '_';
end;

{ <expression> (ABI 5.1.6) }
function CxaMExpr(e: Integer): AnsiString;
var i: Integer;
begin
  case CxaEKind[e] of
    cxxeLit:
      if CxaMType(CxaETy[e]) = 'Dn' then Result := 'LDnE'
      else if CxaEVal[e] < 0 then Result := 'L' + CxaMType(CxaETy[e]) + 'n' + CxaIntStr(-CxaEVal[e]) + 'E'
      else Result := 'L' + CxaMType(CxaETy[e]) + CxaIntStr(CxaEVal[e]) + 'E';
    cxxeFParam: Result := CxaMParamIdx('fp', CxaEVal[e]);
    cxxeTParam: Result := CxaMParamIdx('T', CxaEVal[e]);
    cxxeUnary:  Result := CxaEOp[e] + CxaMExpr(CxaEA[e]);
    cxxeBinary: Result := CxaEOp[e] + CxaMExpr(CxaEA[e]) + CxaMExpr(CxaEB[e]);
    cxxeCall: begin
      Result := 'cl' + CxaMExpr(CxaEA[e]);
      for i := 0 to CxaListLen(CxaEList[e]) - 1 do Result := Result + CxaMExpr(CxaListAt(CxaEList[e], i));
      Result := Result + 'E';
    end;
    cxxeName: begin
      Result := CxaSrcName(CxaEOp[e]);
      if CxaEList[e] >= 0 then Result := Result + CxaMTArgs(CxaEList[e]);
    end;
    cxxeScoped: begin
      Result := 'sr' + CxaMType(CxaETy[e]) + CxaSrcName(CxaEOp[e]);
      if CxaEList[e] >= 0 then Result := Result + CxaMTArgs(CxaEList[e]);
    end;
    cxxeMember: begin
      if CxaEVal[e] = 1 then Result := 'pt' else Result := 'dt';
      Result := Result + CxaMExpr(CxaEA[e]) + CxaSrcName(CxaEOp[e]);
    end;
    cxxeSizeofT: Result := 'st' + CxaMType(CxaETy[e]);
    cxxeSizeofE: Result := 'sz' + CxaMExpr(CxaEA[e]);
    cxxeSizeofPack: Result := 'sZ' + CxaMExpr(CxaEA[e]);
    cxxePackExp: Result := 'sp' + CxaMExpr(CxaEA[e]);
    cxxeFold: begin
      case CxaEVal[e] of
        0: Result := 'fl'; 1: Result := 'fr'; 2: Result := 'fL';
      else
        Result := 'fR';
      end;
      Result := Result + CxaEOp[e] + CxaMExpr(CxaEA[e]);
      if CxaEVal[e] >= 2 then Result := Result + CxaMExpr(CxaEB[e]);
    end;
    cxxeNew: begin
      if (CxaEVal[e] and 1) <> 0 then Result := 'na' else Result := 'nw';
      for i := 0 to CxaListLen(CxaEA[e]) - 1 do Result := Result + CxaMExpr(CxaListAt(CxaEA[e], i));
      Result := Result + '_' + CxaMType(CxaETy[e]);
      { the initializer's E ends the expression; without one, an E of its own }
      if CxaEList[e] >= 0 then begin
        if (CxaEVal[e] and 2) <> 0 then Result := Result + 'il' else Result := Result + 'pi';
        for i := 0 to CxaListLen(CxaEList[e]) - 1 do Result := Result + CxaMExpr(CxaListAt(CxaEList[e], i));
        Result := Result + 'E';
      end else
        Result := Result + 'E';
    end;
    cxxeDelete: if CxaEVal[e] = 1 then Result := 'da' + CxaMExpr(CxaEA[e]) else Result := 'dl' + CxaMExpr(CxaEA[e]);
    cxxeThrow: if CxaEA[e] < 0 then Result := 'tr' else Result := 'tw' + CxaMExpr(CxaEA[e]);
    cxxeBraced: begin
      if CxaETy[e] >= 0 then Result := 'tl' + CxaMType(CxaETy[e]) else Result := 'il';
      for i := 0 to CxaListLen(CxaEList[e]) - 1 do Result := Result + CxaMExpr(CxaListAt(CxaEList[e], i));
      Result := Result + 'E';
    end;
    cxxeAlignofT: Result := 'at' + CxaMType(CxaETy[e]);
    cxxeAlignofE: Result := 'az' + CxaMExpr(CxaEA[e]);
    cxxeNoexcept: Result := 'nx' + CxaMExpr(CxaEA[e]);
    cxxeFloatLit: Result := 'L' + CxaMType(CxaETy[e]) + CxaEOp[e] + 'E';
    cxxeCond: begin
      Result := 'qu';
      for i := 0 to CxaListLen(CxaEList[e]) - 1 do Result := Result + CxaMExpr(CxaListAt(CxaEList[e], i));
    end;
    cxxeCast:
      if CxaListLen(CxaEList[e]) = 1 then
        Result := CxaEOp[e] + CxaMType(CxaETy[e]) + CxaMExpr(CxaListAt(CxaEList[e], 0))
      else begin
        Result := CxaEOp[e] + CxaMType(CxaETy[e]) + '_';
        for i := 0 to CxaListLen(CxaEList[e]) - 1 do Result := Result + CxaMExpr(CxaListAt(CxaEList[e], i));
        Result := Result + 'E';
      end;
    cxxeEntity: Result := 'L_Z' + CxaEntityEncoding(CxaEA[e], CxaETy[e]) + 'E';
  else
    Result := '?';
  end;
end;

function CxaTagStr(const tags: AnsiString): AnsiString;
var s, cur: AnsiString; p: Integer;
begin
  Result := ''; s := tags;
  while s <> '' do begin
    p := Pos(',', s);
    if p = 0 then begin cur := s; s := ''; end
    else begin cur := Copy(s, 1, p - 1); s := Copy(s, p + 1, Length(s)); end;
    Result := Result + 'B' + CxaSrcName(cur);
  end;
end;

{ the unqualified name of n, without template args; extraTags are added
  (the return-type tags of a function or the type tags of a variable) }
function CxaMBareFn(params: Integer; variadic: Boolean): AnsiString; forward;

function CxaMUnq(n: Integer; const extraTags: AnsiString): AnsiString;
var tags, s, cur: AnsiString; p: Integer;
begin
  case CxaNKind[n] of
    cxnRaw:  Result := CxaNIdent[n];
    cxnConv: Result := 'cv' + CxaMType(CxaNTy[n]);
    cxnLambda: begin
      Result := 'Ul' + CxaMBareFn(CxaTList[CxaNTy[n]], CxaTVariadic[CxaNTy[n]]) + 'E';
      if CxaNDisc[n] > 0 then Result := Result + CxaIntStr(CxaNDisc[n] - 1);
      Result := Result + '_';
    end;
    cxnUnnamed: begin
      Result := 'Ut';
      if CxaNDisc[n] > 0 then Result := Result + CxaIntStr(CxaNDisc[n] - 1);
      Result := Result + '_';
    end;
  else
    Result := CxaSrcName(CxaNIdent[n]);
    if CxaNInternal[n] then Result := 'L' + Result;
  end;
  { a namespace's tags are inherited by its members and never written }
  if CxaNKind[n] = cxnNamespace then tags := '' else tags := CxaNTags[n];
  s := extraTags;
  while s <> '' do begin
    p := Pos(',', s);
    if p = 0 then begin cur := s; s := ''; end
    else begin cur := Copy(s, 1, p - 1); s := Copy(s, p + 1, Length(s)); end;
    tags := CxaTagsAdd(tags, cur);
  end;
  if not CxaNoTags then Result := Result + CxaTagStr(tags);
end;

function CxaIsStdChild(n: Integer): Boolean;
var p: Integer;
begin
  p := CxaNParent[n];
  Result := (p >= 0) and (CxaNKind[p] = cxnNamespace) and (CxaNIdent[p] = 'std')
    and (CxaNParent[p] < 0);
end;

{ the std:: abbreviations for a whole template-id: Ss Si So Sd }
function CxaIsCharTraitsChar(a: Integer; const tmpl: AnsiString): Boolean;
var t, n, l: Integer;
begin
  Result := False;
  if CxaArgKind[a] <> cxaType then Exit;
  t := CxaArgTy[a];
  if (CxaTKind[t] <> cxtNamed) or (CxaTCV[t] <> 0) then Exit;
  n := CxaTSub[t];
  if not CxaIsStdChild(n) or (CxaNIdent[n] <> tmpl) then Exit;
  l := CxaNArgs[n];
  if CxaListLen(l) <> 1 then Exit;
  if CxaArgKind[CxaListAt(l, 0)] <> cxaType then Exit;
  t := CxaArgTy[CxaListAt(l, 0)];
  Result := (CxaTKind[t] = cxtBuiltin) and (CxaTCV[t] = 0) and (CxaTCode[t] = 'c');
end;

function CxaIsArgChar(a: Integer): Boolean;
var t: Integer;
begin
  Result := False;
  if CxaArgKind[a] <> cxaType then Exit;
  t := CxaArgTy[a];
  Result := (CxaTKind[t] = cxtBuiltin) and (CxaTCV[t] = 0) and (CxaTCode[t] = 'c');
end;

function CxaStdWhole(n: Integer): AnsiString;
var l: Integer; id: AnsiString;
begin
  Result := '';
  if not CxaIsStdChild(n) then Exit;
  l := CxaNArgs[n]; id := CxaNIdent[n];
  if CxaNTags[n] <> '' then Exit;
  if (id = 'basic_string') and (CxaListLen(l) = 3) and CxaIsArgChar(CxaListAt(l, 0))
     and CxaIsCharTraitsChar(CxaListAt(l, 1), 'char_traits')
     and CxaIsCharTraitsChar(CxaListAt(l, 2), 'allocator') then Result := 'Ss'
  else if (CxaListLen(l) = 2) and CxaIsArgChar(CxaListAt(l, 0))
     and CxaIsCharTraitsChar(CxaListAt(l, 1), 'char_traits') then begin
    if id = 'basic_istream' then Result := 'Si'
    else if id = 'basic_ostream' then Result := 'So'
    else if id = 'basic_iostream' then Result := 'Sd';
  end;
end;

{ Sa, Sb: the template NAME alone }
function CxaStdTmplName(n: Integer): AnsiString;
begin
  Result := '';
  if not CxaIsStdChild(n) or (CxaNTags[n] <> '') then Exit;
  if CxaNIdent[n] = 'allocator' then Result := 'Sa'
  else if CxaNIdent[n] = 'basic_string' then Result := 'Sb';
end;

{ The <prefix> chain of n, ending with n itself (with its template args).
  addSelf: n's own full component is a substitution candidate (true for
  types and prefixes, false for the function or variable being encoded --
  whose TEMPLATE-prefix is still a candidate). The result never carries
  N...E; CxaMName adds those. }
function CxaLocalEnc(L: Integer): AnsiString; forward;

function CxaMPrefixEx(n: Integer; addSelf: Boolean; const extraTags: AnsiString): AnsiString;
var key, tkey, par, ab: AnsiString; i: Integer;
begin
  if n < 0 then begin Result := ''; Exit; end;
  if CxaNKind[n] = cxnLocal then begin
    { CxaMName writes the Z...E in front; a raw key carries it so a local
      class never matches a global one of the same name }
    if CxaRawMode then Result := 'Z' + CxaLocalEnc(n) + 'E' else Result := '';
    Exit;
  end;
  if (CxaNKind[n] = cxnNamespace) and (CxaNIdent[n] = 'std') and (CxaNParent[n] < 0) then begin
    Result := 'St'; Exit;
  end;
  key := '';
  if addSelf then begin
    ab := CxaStdWhole(n);
    if ab <> '' then begin Result := ab; Exit; end;
  end;
  if addSelf and not CxaRawMode then begin
    key := CxaRawPrefix(n);
    i := CxaSubFind(key);
    if i >= 0 then begin Result := CxaSubRef(i); Exit; end;
  end;
  if CxaNArgs[n] >= 0 then begin
    { template-prefix, then the args }
    ab := CxaStdTmplName(n);
    if ab <> '' then par := ab
    else begin
      if not CxaRawMode then begin
        tkey := '#' + CxaRawPrefix(CxaNParent[n]) + CxaMUnq(n, '');
        { a raw key for the template NAME; '#' keeps it apart from the
          template-id, whose key is the full prefix }
        i := CxaSubFind(tkey);
      end else i := -1;
      if i >= 0 then par := CxaSubRef(i)
      else begin
        par := CxaMPrefixEx(CxaNParent[n], True, '');
        par := par + CxaMUnq(n, extraTags);
        if not CxaRawMode then CxaSubAdd(tkey);
      end;
    end;
    Result := par + CxaMTArgs(CxaNArgs[n]);
  end else
    Result := CxaMPrefixEx(CxaNParent[n], True, '') + CxaMUnq(n, extraTags);
  { a variable reached as a prefix is the context of a closure in its
    initializer: <data-member-prefix> ::= <source-name> M }
  if addSelf and (CxaNKind[n] = cxnVar) then Result := Result + 'M';
  if addSelf and not CxaRawMode then CxaSubAdd(key);
end;

function CxaMPrefix(n: Integer; addSelf: Boolean): AnsiString;
begin
  Result := CxaMPrefixEx(n, addSelf, '');
end;

{ is n written as an <unscoped-name> (no N...E)? }
function CxaIsUnscoped(n: Integer): Boolean;
var p: Integer;
begin
  p := CxaNParent[n];
  Result := (p < 0) or (CxaNKind[p] = cxnLocal) or ((CxaNKind[p] = cxnNamespace) and (CxaNIdent[p] = 'std') and (CxaNParent[p] < 0));
end;

{ <name> of a class type, or of the entity being encoded (addSelf false);
  cvq/refq: a member function's qualifiers, written inside N...E }
function CxaMName(n: Integer; addSelf: Boolean; cvq, refq: Integer; const extraTags: AnsiString): AnsiString;
var body, q, pre, disc: AnsiString; L, d: Integer;
begin
  { a local entity: Z <function encoding> E <name below the body> [<discriminator>] }
  pre := ''; disc := '';
  if not CxaRawMode then begin
    L := CxaNParent[n];
    while (L >= 0) and (CxaNKind[L] <> cxnLocal) do L := CxaNParent[L];
    if L >= 0 then begin
      if addSelf and (CxaSubFind(CxaRawPrefix(n)) >= 0) then begin
        Result := CxaSubRef(CxaSubFind(CxaRawPrefix(n))); Exit;
      end;
      pre := 'Z' + CxaLocalEnc(L) + 'E';
      if (CxaNParent[n] = L) and (CxaNDisc[n] > 0) and (CxaNKind[n] <> cxnLambda)
         and (CxaNKind[n] <> cxnUnnamed) then begin
        d := CxaNDisc[n] - 1;
        if d < 10 then disc := '_' + CxaIntStr(d) else disc := '__' + CxaIntStr(d) + '_';
      end;
    end;
  end;
  q := CxaCVStr(cvq);
  if refq = 1 then q := q + 'R' else if refq = 2 then q := q + 'O';
  if CxaIsUnscoped(n) and (q = '') then begin
    Result := pre + CxaMPrefixEx(n, addSelf, extraTags) + disc;
    Exit;
  end;
  if pre <> '' then begin
    Result := pre + 'N' + q + CxaMPrefixEx(n, addSelf, extraTags) + 'E' + disc;
    Exit;
  end;
  if addSelf and (q = '') then begin
    { a substitution or abbreviation for the whole name stands alone }
    body := CxaStdWhole(n);
    if body <> '' then begin Result := body; Exit; end;
    if CxaSubFind(CxaRawPrefix(n)) >= 0 then begin
      Result := CxaSubRef(CxaSubFind(CxaRawPrefix(n))); Exit;
    end;
  end;
  body := CxaMPrefixEx(n, addSelf, extraTags);
  Result := 'N' + q + body + 'E';
end;

function CxaMBareFn(params: Integer; variadic: Boolean): AnsiString;
var i: Integer;
begin
  Result := '';
  for i := 0 to CxaListLen(params) - 1 do Result := Result + CxaMType(CxaListAt(params, i));
  if variadic then Result := Result + 'z';
  if Result = '' then Result := 'v';
end;

function CxaMTypeUnq(t: Integer): AnsiString;
begin
  case CxaTKind[t] of
    cxtBuiltin: Result := CxaTCode[t];
    cxtNamed:   Result := CxaMName(CxaTSub[t], True, 0, 0, '');
    cxtPtr:     Result := 'P' + CxaMType(CxaTSub[t]);
    cxtLRef:    Result := 'R' + CxaMType(CxaTSub[t]);
    cxtRRef:    Result := 'O' + CxaMType(CxaTSub[t]);
    cxtPack:    Result := 'Dp' + CxaMType(CxaTSub[t]);
    cxtComplex: Result := 'C' + CxaMType(CxaTSub[t]);
    cxtFunc: begin
      if CxaTNoexcept[t] then Result := 'DoF' else Result := 'F';
      Result := Result + CxaMType(CxaTSub[t]) + CxaMBareFn(CxaTList[t], CxaTVariadic[t]);
      if CxaTRefQ[t] = 1 then Result := Result + 'R' else if CxaTRefQ[t] = 2 then Result := Result + 'O';
      Result := Result + 'E';
    end;
    cxtArray:   if CxaTSub2[t] >= 0 then Result := 'A' + CxaMType(CxaTSub2[t]) + '_' + CxaMType(CxaTSub[t])
                { a GNU vector: Dv <count> _ <element> }
                else if Copy(CxaTCode[t], 1, 1) = 'v' then Result := 'D' + CxaTCode[t] + '_' + CxaMType(CxaTSub[t])
                else Result := 'A' + CxaTCode[t] + '_' + CxaMType(CxaTSub[t]);
    cxtMemPtr:  Result := 'M' + CxaMType(CxaTSub[t]) + CxaMType(CxaTSub2[t]);
    cxtTParam:  if CxaTSub[t] = 0 then Result := 'T_'
                else Result := 'T' + CxaIntStr(CxaTSub[t] - 1) + '_';
    cxtDecltype:
      if CxaTCode[t] = 'T' then Result := 'DT' + CxaMExpr(CxaTSub[t]) + 'E'
      else case CxaEKind[CxaTSub[t]] of
        cxxeFParam, cxxeName, cxxeScoped, cxxeMember: Result := 'Dt' + CxaMExpr(CxaTSub[t]) + 'E';
      else
        Result := 'DT' + CxaMExpr(CxaTSub[t]) + 'E';
      end;
    cxtDepMember: begin
      Result := 'N' + CxaMType(CxaTSub[t]) + CxaSrcName(CxaTCode[t]);
      if CxaTList[t] >= 0 then Result := Result + CxaMTArgs(CxaTList[t]);
      Result := Result + 'E';
    end;
  else
    Result := '?';
  end;
end;

{ <type>, with its substitution handling. A cv-qualified type: the
  unqualified type is a candidate, then the qualified one. A function type's
  cv-qualifiers (a member function type) bind to the F...E. }
function CxaMType(t: Integer): AnsiString;
var key, inner, qs: AnsiString; i, u: Integer;
begin
  if (CxaTKind[t] = cxtBuiltin) and (CxaTCV[t] = 0) then begin
    Result := CxaTCode[t]; Exit;
  end;
  if CxaRawMode then begin
    { keys: cv text then the unqualified raw text }
    Result := CxaCVStr(CxaTCV[t]) + CxaMTypeUnq(t); Exit;
  end;
  key := CxaRawType(t);
  i := CxaSubFind(key);
  if i >= 0 then begin Result := CxaSubRef(i); Exit; end;
  if CxaTCV[t] <> 0 then begin
    qs := CxaCVStr(CxaTCV[t]);
    if CxaTKind[t] = cxtBuiltin then inner := CxaTCode[t]
    else begin
      u := CxaTyCV(t, 0); CxaTCV[u] := 0;
      inner := CxaMType(u);
    end;
    Result := qs + inner;
    CxaSubAdd(key);
    Exit;
  end;
  if CxaTKind[t] = cxtNamed then begin
    { the class name's own candidates are its prefix keys, added by
      CxaMPrefixEx; the type is that same entity }
    Result := CxaMTypeUnq(t); Exit;
  end;
  Result := CxaMTypeUnq(t);
  CxaSubAdd(key);
end;

{ ---- the tags a type mentions (for the return-type / variable-type rule) ---- }

function CxaTypeTags(t: Integer): AnsiString; forward;

function CxaArgListTags(l: Integer): AnsiString;
var i, a: Integer; s, cur, sub: AnsiString; p: Integer;
begin
  Result := '';
  for i := 0 to CxaListLen(l) - 1 do begin
    a := CxaListAt(l, i);
    sub := '';
    if CxaArgKind[a] = cxaType then sub := CxaTypeTags(CxaArgTy[a])
    else if CxaArgKind[a] = cxaPack then sub := CxaArgListTags(CxaArgTy[a]);
    s := sub;
    while s <> '' do begin
      p := Pos(',', s);
      if p = 0 then begin cur := s; s := ''; end
      else begin cur := Copy(s, 1, p - 1); s := Copy(s, p + 1, Length(s)); end;
      Result := CxaTagsAdd(Result, cur);
    end;
  end;
end;

function CxaTagsUnion(const a, b: AnsiString): AnsiString;
var s, cur: AnsiString; p: Integer;
begin
  Result := a; s := b;
  while s <> '' do begin
    p := Pos(',', s);
    if p = 0 then begin cur := s; s := ''; end
    else begin cur := Copy(s, 1, p - 1); s := Copy(s, p + 1, Length(s)); end;
    Result := CxaTagsAdd(Result, cur);
  end;
end;

function CxaTagsMinus(const a, b: AnsiString): AnsiString;
var s, cur: AnsiString; p: Integer;
begin
  Result := ''; s := a;
  while s <> '' do begin
    p := Pos(',', s);
    if p = 0 then begin cur := s; s := ''; end
    else begin cur := Copy(s, 1, p - 1); s := Copy(s, p + 1, Length(s)); end;
    if not CxaTagsHas(b, cur) then Result := CxaTagsAdd(Result, cur);
  end;
end;

function CxaNameTags(n: Integer): AnsiString;
begin
  Result := '';
  while n >= 0 do begin
    Result := CxaTagsUnion(Result, CxaNTags[n]);
    if CxaNArgs[n] >= 0 then Result := CxaTagsUnion(Result, CxaArgListTags(CxaNArgs[n]));
    n := CxaNParent[n];
  end;
end;

function CxaTypeTags(t: Integer): AnsiString;
var i: Integer;
begin
  Result := '';
  if t < 0 then Exit;
  case CxaTKind[t] of
    cxtNamed: Result := CxaNameTags(CxaTSub[t]);
    cxtPtr, cxtLRef, cxtRRef, cxtPack, cxtArray, cxtComplex: Result := CxaTypeTags(CxaTSub[t]);
    cxtMemPtr: Result := CxaTagsUnion(CxaTypeTags(CxaTSub[t]), CxaTypeTags(CxaTSub2[t]));
    cxtFunc: begin
      Result := CxaTypeTags(CxaTSub[t]);
      for i := 0 to CxaListLen(CxaTList[t]) - 1 do
        Result := CxaTagsUnion(Result, CxaTypeTags(CxaListAt(CxaTList[t], i)));
    end;
  end;
end;

{ ---- entry points: each returns a complete symbol ---- }

{ <encoding> of a function, without the _Z. ret >= 0 only where the ABI
  writes the return type: function template specializations (not their
  constructors, destructors or conversion operators). }
function CxaFuncEncoding(n, params, ret, cvq, refq: Integer; variadic: Boolean; withRet: Boolean): AnsiString;
var extra, paramTags: AnsiString; i: Integer;
begin
  paramTags := CxaNameTags(n);
  for i := 0 to CxaListLen(params) - 1 do
    paramTags := CxaTagsUnion(paramTags, CxaTypeTags(CxaListAt(params, i)));
  extra := CxaTagsMinus(CxaTypeTags(ret), paramTags);
  Result := CxaMName(n, False, cvq, refq, extra);
  if withRet and (ret >= 0) then Result := Result + CxaMType(ret);
  Result := Result + CxaMBareFn(params, variadic);
end;


{ does the encoding of function name n carry its return type? A template
  specialization's does, except a constructor's or destructor's (raw C1..,
  D0..) and a conversion operator's; an operator template's (raw cl, ls)
  does }
function CxaEncodesReturn(n: Integer): Boolean;
var id: AnsiString;
begin
  Result := False;
  if (CxaNArgs[n] < 0) or (CxaNKind[n] = cxnConv) then Exit;
  if CxaNKind[n] = cxnRaw then begin
    id := CxaNIdent[n];
    if (Length(id) >= 2) and ((id[1] = 'C') or (id[1] = 'D')) and (id[2] >= '0') and (id[2] <= '9') then Exit;
  end;
  Result := True;
end;

function CxaLocalEnc(L: Integer): AnsiString;
var fn, ft: Integer; withRet: Boolean;
begin
  fn := CxaNFn[L]; ft := CxaNTy[L];
  withRet := CxaEncodesReturn(fn);
  Result := CxaFuncEncoding(fn, CxaTList[ft], CxaTSub[ft], CxaTCV[ft], CxaTRefQ[ft],
    CxaTVariadic[ft], withRet);
end;

{ a function. ret: the return type (-1 = void/none); it is written only for
  a template specialization (n carries template args), as the ABI says. }
function CxaMangleFunc(n, params, ret, cvq, refq: Integer; variadic: Boolean): AnsiString;
var withRet: Boolean;
begin
  CxaSubReset;
  withRet := CxaEncodesReturn(n);
  if withRet and (ret < 0) then ret := CxaTyBuiltin('v');
  Result := '_Z' + CxaFuncEncoding(n, params, ret, cvq, refq, variadic, withRet);
end;

{ a variable at namespace or class scope. A plain global without tags is
  not mangled, as in C. }
function CxaVarEncoding(n, ty: Integer): AnsiString;
var extra: AnsiString;
begin
  { g++ adds the type's tags to namespace- and class-scope variables only,
    not to a function's local statics }
  if (CxaNParent[n] >= 0) and (CxaNKind[CxaNParent[n]] = cxnLocal) then extra := ''
  else extra := CxaTagsMinus(CxaTypeTags(ty), CxaNameTags(n));
  Result := CxaMName(n, False, 0, 0, extra);
end;

function CxaEntityEncoding(n, fnTy: Integer): AnsiString;
var withRet: Boolean;
begin
  if fnTy < 0 then begin Result := CxaVarEncoding(n, -1); Exit; end;
  withRet := CxaEncodesReturn(n);
  Result := CxaFuncEncoding(n, CxaTList[fnTy], CxaTSub[fnTy], CxaTCV[fnTy], CxaTRefQ[fnTy],
    CxaTVariadic[fnTy], withRet);
end;

function CxaMangleVar(n, ty: Integer): AnsiString;
var enc: AnsiString;
begin
  CxaSubReset;
  if (CxaNParent[n] < 0) and (CxaNArgs[n] < 0) and (CxaNTags[n] = '')
     and (CxaTagsMinus(CxaTypeTags(ty), '') = '') then begin
    Result := CxaNIdent[n]; Exit;
  end;
  enc := CxaVarEncoding(n, ty);
  Result := '_Z' + enc;
end;

{ the guard variable of a function-local or inline static: _ZGV<name> }
function CxaMangleGuard(n, ty: Integer): AnsiString;
begin
  CxaSubReset;
  Result := '_ZGV' + CxaVarEncoding(n, ty);
end;

{ _ZTV (vtable), _ZTI (type_info), _ZTS (type_info name), _ZTT (VTT) of a class type }
function CxaMangleSpecial(const which: AnsiString; clsTy: Integer): AnsiString;
begin
  CxaSubReset;
  Result := '_Z' + which + CxaMType(clsTy);
end;

{ a this-adjusting thunk for a virtual function: _ZThn<off>_<encoding>
  (non-virtual adjustment off, a positive number of bytes subtracted), or
  with vcallOff <> 0 a virtual thunk _ZTv<off>_n<vcall>_<encoding> }
function CxaMangleThunk(off, vcallOff: Int64; n, params, cvq, refq: Integer; variadic: Boolean): AnsiString;
var h: AnsiString;
begin
  CxaSubReset;
  if vcallOff = 0 then begin
    if off < 0 then h := 'hn' + CxaIntStr(-off) + '_' else h := 'h' + CxaIntStr(off) + '_';
  end else begin
    if off < 0 then h := 'vn' + CxaIntStr(-off) else h := 'v' + CxaIntStr(off);
    if vcallOff < 0 then h := h + '_n' + CxaIntStr(-vcallOff) + '_' else h := h + '_' + CxaIntStr(vcallOff) + '_';
  end;
  Result := '_ZT' + h + CxaFuncEncoding(n, params, -1, cvq, refq, variadic, False);
end;

{ a call offset: h<nv>_, or v<nv>_<vcall or vbase slot>_ }
function CxaCallOffset(nv, v: Int64): AnsiString;
begin
  if v = 0 then begin
    if nv < 0 then Result := 'hn' + CxaIntStr(-nv) + '_' else Result := 'h' + CxaIntStr(nv) + '_';
  end else begin
    if nv < 0 then Result := 'vn' + CxaIntStr(-nv) else Result := 'v' + CxaIntStr(nv);
    if v < 0 then Result := Result + '_n' + CxaIntStr(-v) + '_' else Result := Result + '_' + CxaIntStr(v) + '_';
  end;
end;

{ a covariant return thunk: _ZTc<this adjustment><return adjustment><encoding> }
function CxaMangleCovThunk(nv, vcall, rnv, rv: Int64; n, params, cvq, refq: Integer; variadic: Boolean): AnsiString;
begin
  CxaSubReset;
  Result := '_ZTc' + CxaCallOffset(nv, vcall) + CxaCallOffset(rnv, rv) +
    CxaFuncEncoding(n, params, -1, cvq, refq, variadic, False);
end;

{ ============================================================================
  Part 2: class layout and vtables (Itanium ABI sections 2.4 to 2.6),
  including virtual bases. It covers indirect primary bases, vcall and
  vbase offsets, virtual thunks, VTTs (CxaVTT) and construction vtables
  (CxaCtorVtable), all checked against g++ by rows abi_layout and
  abi_vtt.

  A CLASS record (CxaC*) is separate from its NAME: the name mangles, the
  record lays out. The frontend fills in, in declaration order:
    CxaClsNew(name, podForLayout)
    CxaClsBase(c, baseCls, isVirtual)
    CxaClsField(c, size, align, fieldCls, bitWidth)   -- fieldCls -1: not a class;
                                                         bitWidth -1: not a bit-field
    CxaClsVirt(c, fn, params, cvq, refq, flags)       -- a virtual function it declares
  then calls CxaLayout(c) (bases first; CxaLayout lays them out on demand)
  and reads CxaCSize/CxaCAlign/CxaCDSize, CxaBOff, CxaFOff (bits), and the
  vtable via CxaVtable(c).

  podForLayout: the class is a POD in the C++98 sense (no user-declared
  constructor, no private or protected non-static data member, no base, no
  virtual function, no non-POD member, no user-declared copy assignment or
  destructor). A POD base's tail padding is never reused; any other base's
  is (g++: struct T1 (int i; char c; T1();); struct T2 : T1 (char d;)
  has d at 5 and sizeof 8).
  ============================================================================ }

const
  cxvPure    = 1;   { = 0: the slot holds __cxa_pure_virtual }
  cxvDtor    = 2;   { a virtual destructor: two slots, complete (D1) then deleting (D0) }
  cxvDeleted = 4;   { = delete: __cxa_deleted_virtual }
  cxvVariadic = 8;  { declared with ... }

var
  CxaCN: Integer = 0;
  CxaCName, CxaCBase0, CxaCBaseN, CxaCField0, CxaCFieldN, CxaCVirt0, CxaCVirtN: array of Integer;
  CxaCSize, CxaCAlign, CxaCDSize, CxaCPrimary, CxaCState: array of Integer;
  CxaCMinAlign: array of Integer;   { alignas on the class: its alignment is at least this }
  CxaCNVSize, CxaCNVAlign: array of Integer;   { the non-virtual part: what a base subobject occupies }
  CxaCVBases, CxaCVBOffs: array of Integer;    { CxaLst handles: the virtual bases in inheritance
                                                 graph order, and their offsets in a complete object }
  CxaCPrimVirt: array of Integer;              { a nearly empty virtual base chosen as primary, or -1 }
  CxaCPod, CxaCDynamic, CxaCEmpty: array of Boolean;
  CxaCErr: array of AnsiString;
  CxaCNextBase, CxaCNextField, CxaCNextVirt: array of Integer;  { chains while declaring }

  CxaBN: Integer = 0;
  CxaBOwner, CxaBCls, CxaBOff, CxaBNext: array of Integer;
  CxaBVirtual: array of Boolean;

  CxaFN: Integer = 0;
  CxaFOwner, CxaFSize, CxaFAlign, CxaFCls, CxaFBits, CxaFNext: array of Integer;
  CxaFOff: array of Int64;        { in BITS, so bit-fields and plain fields read alike }
  CxaFNua: array of Boolean;      { [[no_unique_address]]: an empty one is laid out as an empty base }

  CxaVN: Integer = 0;
  CxaVOwner, CxaVFn, CxaVParams, CxaVCV, CxaVRefQ, CxaVFlags, CxaVNext: array of Integer;
  CxaVRet: array of Integer;   { the class a virtual function returns a pointer or reference to, or -1 }
  { CxaVKey's answer per virtual function, '' not made yet: a function's
    record never changes once made (CxaClsVirt) }
  CxaVKeyMemo: array of AnsiString;

  CxaRTTI: Boolean = True;        { False: -fno-rtti, the type_info slot is 0 }

  { the vtable CxaVtable built: one string per 8-byte entry, a symbol or a
    number; CxaVtAddr[k] is the entry index of the k-th address point,
    CxaVtAddrOff[k] the subobject offset it belongs to }
  CxaVtN: Integer = 0;
  CxaVt: array of AnsiString;
  CxaVtAddrN: Integer = 0;
  CxaVtAddr, CxaVtAddrOff: array of Integer;

function CxaClsNew(name: Integer; podForLayout: Boolean): Integer;
var m: Integer;
begin
  if CxaCN >= Length(CxaCName) then begin
    m := CxaCN * 2 + 32;
    SetLength(CxaCName, m); SetLength(CxaCBase0, m); SetLength(CxaCBaseN, m);
    SetLength(CxaCField0, m); SetLength(CxaCFieldN, m); SetLength(CxaCVirt0, m);
    SetLength(CxaCVirtN, m); SetLength(CxaCSize, m); SetLength(CxaCAlign, m);
    SetLength(CxaCDSize, m); SetLength(CxaCPrimary, m); SetLength(CxaCState, m);
    SetLength(CxaCNVSize, m); SetLength(CxaCNVAlign, m); SetLength(CxaCVBases, m);
    SetLength(CxaCVBOffs, m); SetLength(CxaCPrimVirt, m);
    SetLength(CxaCPod, m); SetLength(CxaCDynamic, m); SetLength(CxaCEmpty, m);
    SetLength(CxaCErr, m); SetLength(CxaCNextBase, m); SetLength(CxaCNextField, m);
    SetLength(CxaCNextVirt, m); SetLength(CxaCMinAlign, m);
  end;
  Result := CxaCN;
  CxaCMinAlign[Result] := 0;
  CxaCName[Result] := name; CxaCPod[Result] := podForLayout;
  CxaCBase0[Result] := -1; CxaCBaseN[Result] := 0;
  CxaCField0[Result] := -1; CxaCFieldN[Result] := 0;
  CxaCVirt0[Result] := -1; CxaCVirtN[Result] := 0;
  CxaCSize[Result] := 0; CxaCAlign[Result] := 1; CxaCDSize[Result] := 0;
  CxaCNVSize[Result] := 0; CxaCNVAlign[Result] := 1; CxaCVBases[Result] := -1;
  CxaCVBOffs[Result] := -1; CxaCPrimVirt[Result] := -1;
  CxaCPrimary[Result] := -1; CxaCState[Result] := 0;
  CxaCDynamic[Result] := False; CxaCEmpty[Result] := False; CxaCErr[Result] := '';
  CxaCNextBase[Result] := -1; CxaCNextField[Result] := -1; CxaCNextVirt[Result] := -1;
  CxaCN := CxaCN + 1;
end;

function CxaClsBase(c, base: Integer; isVirtual: Boolean): Integer;
var m: Integer;
begin
  if CxaBN >= Length(CxaBOwner) then begin
    m := CxaBN * 2 + 32;
    SetLength(CxaBOwner, m); SetLength(CxaBCls, m); SetLength(CxaBOff, m);
    SetLength(CxaBNext, m); SetLength(CxaBVirtual, m);
  end;
  Result := CxaBN;
  CxaBOwner[Result] := c; CxaBCls[Result] := base; CxaBOff[Result] := 0;
  CxaBVirtual[Result] := isVirtual; CxaBNext[Result] := -1;
  if CxaCBase0[c] < 0 then CxaCBase0[c] := Result else CxaBNext[CxaCNextBase[c]] := Result;
  CxaCNextBase[c] := Result;
  CxaCBaseN[c] := CxaCBaseN[c] + 1;
  CxaBN := CxaBN + 1;
end;

function CxaClsField(c, size, align, fieldCls, bitWidth: Integer): Integer;
var m: Integer;
begin
  if CxaFN >= Length(CxaFOwner) then begin
    m := CxaFN * 2 + 32;
    SetLength(CxaFOwner, m); SetLength(CxaFSize, m); SetLength(CxaFAlign, m);
    SetLength(CxaFCls, m); SetLength(CxaFBits, m); SetLength(CxaFNext, m); SetLength(CxaFOff, m);
    SetLength(CxaFNua, m);
  end;
  Result := CxaFN;
  CxaFOwner[Result] := c; CxaFSize[Result] := size; CxaFAlign[Result] := align;
  CxaFCls[Result] := fieldCls; CxaFBits[Result] := bitWidth; CxaFOff[Result] := 0;
  CxaFNext[Result] := -1; CxaFNua[Result] := False;
  if CxaCField0[c] < 0 then CxaCField0[c] := Result else CxaFNext[CxaCNextField[c]] := Result;
  CxaCNextField[c] := Result;
  CxaCFieldN[c] := CxaCFieldN[c] + 1;
  CxaFN := CxaFN + 1;
end;

{ fn: the function's NAME node (for a destructor, any node under the class;
  the slots are named C::D1/D0); params/cvq/refq as for CxaMangleFunc }
{ virtual function v returns a pointer or reference to class r: an
  override returning a class derived from its base's may need a covariant
  return thunk }
procedure CxaVirtReturns(v, r: Integer);
begin
  CxaVRet[v] := r;
end;

function CxaClsVirt(c, fn, params, cvq, refq, flags: Integer): Integer;
var m: Integer;
begin
  if CxaVN >= Length(CxaVOwner) then begin
    m := CxaVN * 2 + 32;
    SetLength(CxaVOwner, m); SetLength(CxaVFn, m); SetLength(CxaVParams, m);
    SetLength(CxaVCV, m); SetLength(CxaVRefQ, m); SetLength(CxaVFlags, m); SetLength(CxaVNext, m);
    SetLength(CxaVRet, m);
  end;
  Result := CxaVN;
  CxaVOwner[Result] := c; CxaVFn[Result] := fn; CxaVParams[Result] := params;
  CxaVCV[Result] := cvq; CxaVRefQ[Result] := refq; CxaVFlags[Result] := flags;
  CxaVNext[Result] := -1; CxaVRet[Result] := -1;
  if CxaCVirt0[c] < 0 then CxaCVirt0[c] := Result else CxaVNext[CxaCNextVirt[c]] := Result;
  CxaCNextVirt[c] := Result;
  CxaCVirtN[c] := CxaCVirtN[c] + 1;
  CxaVN := CxaVN + 1;
end;

{ ---- layout ---- }

function CxaAlignUp(v, a: Int64): Int64;
begin
  if a <= 1 then Result := v else Result := ((v + a - 1) div a) * a;
end;

{ the empty-subobject bookkeeping of one layout: (class, byte offset) pairs }
var
  CxaEmN: Integer = 0;
  CxaEmCls, CxaEmOff: array of Integer;

procedure CxaEmAdd(c, off: Integer);
begin
  if CxaEmN >= Length(CxaEmCls) then begin
    SetLength(CxaEmCls, CxaEmN * 2 + 32); SetLength(CxaEmOff, CxaEmN * 2 + 32);
  end;
  CxaEmCls[CxaEmN] := c; CxaEmOff[CxaEmN] := off;
  CxaEmN := CxaEmN + 1;
end;

{ every empty class subobject of an object of class c placed at off:
  c itself if empty, its bases', and its class-type members' }
procedure CxaEmCollect(c, off: Integer; doAdd: Boolean; var clash: Boolean);
var b, f, i: Integer;
begin
  if CxaCEmpty[c] then begin
    for i := 0 to CxaEmN - 1 do
      if (CxaEmCls[i] = c) and (CxaEmOff[i] = off) then clash := True;
    if doAdd then CxaEmAdd(c, off);
  end;
  b := CxaCBase0[c];
  while b >= 0 do begin
    if not CxaBVirtual[b] then CxaEmCollect(CxaBCls[b], off + CxaBOff[b], doAdd, clash);
    b := CxaBNext[b];
  end;
  f := CxaCField0[c];
  while f >= 0 do begin
    if CxaFCls[f] >= 0 then CxaEmCollect(CxaFCls[f], off + Integer(CxaFOff[f] div 8), doAdd, clash);
    f := CxaFNext[f];
  end;
end;

function CxaEmClash(c, off: Integer): Boolean;
var clash: Boolean;
begin
  clash := False;
  CxaEmCollect(c, off, False, clash);
  Result := clash;
end;

{ the virtual bases of c in inheritance graph order (depth first, left to
  right, each at its first occurrence), appended to the Pascal list vb }
procedure CxaCollectVB(c: Integer; var vb: array of Integer; var n: Integer);
var b, i: Integer; seen: Boolean;
begin
  b := CxaCBase0[c];
  while b >= 0 do begin
    if CxaBVirtual[b] then begin
      seen := False;
      for i := 0 to n - 1 do if vb[i] = CxaBCls[b] then seen := True;
      if not seen then begin vb[n] := CxaBCls[b]; n := n + 1; end;
    end;
    CxaCollectVB(CxaBCls[b], vb, n);
    b := CxaBNext[b];
  end;
end;

{ the indirect primary bases of c: every virtual base that is the
  (virtual) primary base of some class among c's bases }
function CxaIsIndirectPrimary(c, v: Integer): Boolean;
var b: Integer;
begin
  Result := False;
  b := CxaCBase0[c];
  while b >= 0 do begin
    if CxaCPrimVirt[CxaBCls[b]] = v then begin Result := True; Exit; end;
    if CxaIsIndirectPrimary(CxaBCls[b], v) then begin Result := True; Exit; end;
    b := CxaBNext[b];
  end;
end;

{ where an indirect primary base v of c sits: at the offset of the first
  base subobject (inheritance graph order) whose primary base it is and
  whose own offset is known (vb/vo: c's virtual bases and their offsets so
  far, -1 = not yet); -1 when none is known yet }
function CxaPrimHostOff(c, v: Integer; const vb, vo: array of Integer; nvb: Integer): Integer;

  function Walk(k, off: Integer): Integer;
  var b, i, o: Integer;
  begin
    Result := -1;
    b := CxaCBase0[k];
    while b >= 0 do begin
      o := -1;
      if CxaBVirtual[b] then begin
        for i := 0 to nvb - 1 do if vb[i] = CxaBCls[b] then o := vo[i];
      end else o := off + CxaBOff[b];
      if o >= 0 then begin
        if CxaCPrimVirt[CxaBCls[b]] = v then begin Result := o; Exit; end;
        Result := Walk(CxaBCls[b], o);
        if Result >= 0 then Exit;
      end;
      b := CxaBNext[b];
    end;
  end;

begin
  Result := Walk(c, 0);
end;

function CxaCountBases(c: Integer): Integer;
var b: Integer;
begin
  Result := 0;
  b := CxaCBase0[c];
  while b >= 0 do begin
    Result := Result + 1 + CxaCountBases(CxaBCls[b]);
    b := CxaBNext[b];
  end;
end;

procedure CxaLayout(c: Integer);
var b, f, bc, off, dsize, align, size, saveEm, nvb, k, pass: Integer;
    bits, unitBits: Int64; saveEmCls, saveEmOff, vb, vo: array of Integer; i: Integer;
    clash: Boolean;
begin
  if CxaCState[c] = 2 then Exit;
  if CxaCState[c] = 1 then begin CxaCErr[c] := 'a class that contains itself'; Exit; end;
  CxaCState[c] := 1;
  { bases first: their layouts, and whether this class is dynamic }
  b := CxaCBase0[c];
  while b >= 0 do begin
    CxaLayout(CxaBCls[b]);
    if CxaCErr[CxaBCls[b]] <> '' then CxaCErr[c] := CxaCErr[CxaBCls[b]];
    if CxaCDynamic[CxaBCls[b]] then CxaCDynamic[c] := True;
    b := CxaBNext[b];
  end;
  f := CxaCField0[c];
  while f >= 0 do begin
    if CxaFCls[f] >= 0 then CxaLayout(CxaFCls[f]);
    f := CxaFNext[f];
  end;
  if CxaCVirtN[c] > 0 then CxaCDynamic[c] := True;
  { the virtual bases, in inheritance graph order; any makes the class dynamic }
  SetLength(vb, CxaCountBases(c) + 1);
  nvb := 0;
  CxaCollectVB(c, vb, nvb);
  if nvb > 0 then CxaCDynamic[c] := True;
  { the primary base: the first non-virtual dynamic base; failing that, the
    first nearly empty virtual base (dynamic, nothing but its vptr) that is
    not an indirect primary base, or failing that the first one }
  b := CxaCBase0[c];
  while b >= 0 do begin
    if (not CxaBVirtual[b]) and CxaCDynamic[CxaBCls[b]] then begin CxaCPrimary[c] := b; Break; end;
    b := CxaBNext[b];
  end;
  if CxaCPrimary[c] < 0 then begin
    for i := 0 to nvb - 1 do
      if CxaCDynamic[vb[i]] and (CxaCNVSize[vb[i]] = 8) and not CxaIsIndirectPrimary(c, vb[i]) then begin
        CxaCPrimVirt[c] := vb[i]; Break;
      end;
    if CxaCPrimVirt[c] < 0 then
      for i := 0 to nvb - 1 do
        if CxaCDynamic[vb[i]] and (CxaCNVSize[vb[i]] = 8) then begin CxaCPrimVirt[c] := vb[i]; Break; end;
  end;
  { this layout's empty-subobject table; nested layouts above used their own }
  saveEm := CxaEmN;
  SetLength(saveEmCls, saveEm); SetLength(saveEmOff, saveEm);
  for i := 0 to saveEm - 1 do begin saveEmCls[i] := CxaEmCls[i]; saveEmOff[i] := CxaEmOff[i]; end;
  CxaEmN := 0;

  dsize := 0; align := 1; size := 0;
  if CxaCDynamic[c] and (CxaCPrimary[c] < 0) then begin dsize := 8; align := 8; size := 8; end;
  if CxaCMinAlign[c] > align then align := CxaCMinAlign[c];
  if CxaCPrimVirt[c] >= 0 then begin
    clash := False; CxaEmCollect(CxaCPrimVirt[c], 0, True, clash);
  end;
  { the primary base at 0, then the others in declaration order }
  if CxaCPrimary[c] >= 0 then begin
    b := CxaCPrimary[c]; bc := CxaBCls[b];
    CxaBOff[b] := 0;
    clash := False; CxaEmCollect(bc, 0, True, clash);
    if CxaCPod[bc] then dsize := CxaCSize[bc] else dsize := CxaCNVSize[bc];
    size := Integer(CxaAlignUp(CxaCNVSize[bc], CxaCNVAlign[bc]));
    if CxaCPod[bc] then size := CxaCSize[bc];
    if CxaCNVAlign[bc] > align then align := CxaCNVAlign[bc];
  end;
  b := CxaCBase0[c];
  while b >= 0 do begin
    if (b <> CxaCPrimary[c]) and not CxaBVirtual[b] then begin
      bc := CxaBCls[b];
      if CxaCEmpty[bc] then begin
        off := 0;
        while CxaEmClash(bc, off) do begin
          if off < dsize then off := CxaAlignUp(dsize, CxaCAlign[bc])
          else off := off + CxaCAlign[bc];
        end;
      end else begin
        off := CxaAlignUp(dsize, CxaCNVAlign[bc]);
        while CxaEmClash(bc, off) do off := off + CxaCNVAlign[bc];
      end;
      CxaBOff[b] := off;
      clash := False; CxaEmCollect(bc, off, True, clash);
      if not CxaCEmpty[bc] then begin
        if CxaCPod[bc] then dsize := off + CxaCSize[bc] else dsize := off + CxaCNVSize[bc];
      end;
      if CxaCEmpty[bc] or CxaCPod[bc] then k := off + CxaCSize[bc]
      else k := off + Integer(CxaAlignUp(CxaCNVSize[bc], CxaCNVAlign[bc]));
      if k > size then size := k;
      if CxaCNVAlign[bc] > align then align := CxaCNVAlign[bc];
    end;
    b := CxaBNext[b];
  end;
  { the data members; bits counts in bits from here }
  bits := Int64(dsize) * 8;
  f := CxaCField0[c];
  while f >= 0 do begin
    if CxaFBits[f] >= 0 then begin
      unitBits := Int64(CxaFSize[f]) * 8;
      if CxaFBits[f] = 0 then
        bits := CxaAlignUp(bits, Int64(CxaFAlign[f]) * 8)  { unnamed :0 -- does not raise the alignment }
      else begin
        if (bits mod unitBits) + CxaFBits[f] > unitBits then bits := CxaAlignUp(bits, unitBits);
        CxaFOff[f] := bits;
        bits := bits + CxaFBits[f];
        if CxaFAlign[f] > align then align := CxaFAlign[f];
      end;
    end else if CxaFNua[f] and (CxaFCls[f] >= 0) and CxaCEmpty[CxaFCls[f]] then begin
      { [[no_unique_address]] of an empty class: placed as an empty base
        is, at the lowest offset where no subobject of its type already
        sits, and it adds no data size (libstdc++ 15's _Hashtable_ebo_helper:
        unordered_map is 56 bytes, as g++ lays it out) }
      dsize := Integer((bits + 7) div 8);
      off := 0;
      while CxaEmClash(CxaFCls[f], off) do begin
        if off < dsize then off := CxaAlignUp(dsize, CxaFAlign[f])
        else off := off + CxaFAlign[f];
      end;
      CxaFOff[f] := Int64(off) * 8;
      clash := False; CxaEmCollect(CxaFCls[f], off, True, clash);
      if off + CxaFSize[f] > size then size := off + CxaFSize[f];
      if CxaFAlign[f] > align then align := CxaFAlign[f];
    end else begin
      off := CxaAlignUp((bits + 7) div 8, CxaFAlign[f]);
      if CxaFCls[f] >= 0 then
        while CxaEmClash(CxaFCls[f], off) do off := off + CxaFAlign[f];
      CxaFOff[f] := Int64(off) * 8;
      if CxaFCls[f] >= 0 then begin clash := False; CxaEmCollect(CxaFCls[f], off, True, clash); end;
      bits := Int64(off + CxaFSize[f]) * 8;
      if CxaFAlign[f] > align then align := CxaFAlign[f];
    end;
    f := CxaFNext[f];
  end;
  dsize := Integer((bits + 7) div 8);
  if dsize > size then size := dsize;
  CxaCNVSize[c] := dsize;
  CxaCNVAlign[c] := align;
  { the virtual bases, after the non-virtual part, each its non-virtual part }
  CxaCVBases[c] := CxaList(nvb);
  CxaCVBOffs[c] := CxaList(nvb);
  SetLength(vo, nvb + 1);
  for i := 0 to nvb - 1 do vo[i] := -1;
  for i := 0 to nvb - 1 do begin
    bc := vb[i];
    CxaListSet(CxaCVBases[c], i, bc);
    if bc = CxaCPrimVirt[c] then begin CxaListSet(CxaCVBOffs[c], i, 0); vo[i] := 0; Continue; end;
    { an indirect primary base shares the address of a base it is primary for }
    if CxaIsIndirectPrimary(c, bc) then Continue;
    if CxaCEmpty[bc] then begin
      off := 0;
      while CxaEmClash(bc, off) do begin
        if off < dsize then off := CxaAlignUp(dsize, CxaCNVAlign[bc]) else off := off + CxaCNVAlign[bc];
      end;
    end else begin
      off := CxaAlignUp(dsize, CxaCNVAlign[bc]);
      while CxaEmClash(bc, off) do off := off + CxaCNVAlign[bc];
      dsize := off + CxaCNVSize[bc];
    end;
    CxaListSet(CxaCVBOffs[c], i, off); vo[i] := off;
    clash := False; CxaEmCollect(bc, off, True, clash);
    if off + CxaCNVSize[bc] > size then size := off + CxaCNVSize[bc];
    if CxaCNVAlign[bc] > align then align := CxaCNVAlign[bc];
  end;
  for pass := 1 to nvb do
    for i := 0 to nvb - 1 do
      if vo[i] < 0 then begin
        vo[i] := CxaPrimHostOff(c, vb[i], vb, vo, nvb);
        if vo[i] >= 0 then CxaListSet(CxaCVBOffs[c], i, vo[i]);
      end;
  for i := 0 to nvb - 1 do
    if vo[i] < 0 then CxaCErr[c] := 'an indirect primary base with no place';
  { empty: no data (a :0 bit-field is none), not dynamic, every base empty }
  CxaCEmpty[c] := (dsize = 0) and not CxaCDynamic[c];
  b := CxaCBase0[c];
  while b >= 0 do begin
    if not CxaCEmpty[CxaBCls[b]] then CxaCEmpty[c] := False;
    b := CxaBNext[b];
  end;
  if size = 0 then size := 1;
  CxaCDSize[c] := dsize;
  CxaCAlign[c] := align;
  CxaCSize[c] := Integer(CxaAlignUp(size, align));

  CxaEmN := saveEm;
  for i := 0 to saveEm - 1 do begin CxaEmCls[i] := saveEmCls[i]; CxaEmOff[i] := saveEmOff[i]; end;
  CxaCState[c] := 2;
end;

{ ---- vtables ----

  The primary vtable of a class lists its primary base's slots, then each
  virtual function it declares that is not already one of those, in
  declaration order -- including one that overrides a function of a
  NON-primary base (g++: struct D : B1, B2 (void h2() override;) gives
  D::h2 a slot in D's primary vtable too). A destructor is one slot written
  as two entries, complete then deleting.

  The frontend declares a class's implicit virtual destructor (any base has
  a virtual one) with CxaClsVirt like any other, after its own members.

  Each entry of a vtable for subobject S at offset o of the most derived
  class C is filled by the final overrider: along the path C, ..., S and
  then S's primary chain (all at o), the first class that declares the
  function. If that class's subobject is not at o the entry is a thunk
  that adjusts `this` by the difference. }

function CxaUnqRaw(n: Integer): AnsiString;
var save: Boolean;
begin
  save := CxaRawMode; CxaRawMode := True;
  Result := CxaMUnq(n, '');
  CxaRawMode := save;
end;

{ the overriding key: the unqualified name, parameter types and qualifiers;
  all destructors share one key }
function CxaVKey(v: Integer): AnsiString;
var i: Integer;
begin
  if (CxaVFlags[v] and cxvDtor) <> 0 then begin Result := '~'; Exit; end;
  { made once: CxaVDeclared asks for every function of a class per vtable
    slot, a raw mangling each time. clang's DynamicRecursiveASTVisitor,
    a thousand and more virtual Traverse/WalkUpFrom/Visit functions,
    spent its 40 minutes mangling those keys again }
  if (v < Length(CxaVKeyMemo)) and (CxaVKeyMemo[v] <> '') then begin Result := CxaVKeyMemo[v]; Exit; end;
  CxaNoTags := True;
  Result := CxaUnqRaw(CxaVFn[v]) + '(';
  CxaNoTags := False;
  for i := 0 to CxaListLen(CxaVParams[v]) - 1 do Result := Result + CxaRawType(CxaListAt(CxaVParams[v], i));
  Result := Result + ')' + CxaCVStr(CxaVCV[v]) + CxaIntStr(CxaVRefQ[v]);
  if v >= Length(CxaVKeyMemo) then SetLength(CxaVKeyMemo, v * 2 + 64);
  CxaVKeyMemo[v] := Result;
end;

{ CxaVDeclared's index: (class, key) -> the class's first virtual function
  with that key, an open-addressing table; CxaVDDone[c] says how many of
  c's functions (in list order) are in it. CxaVtMethods asks it per slot
  and per class of the primary chain; it scanned the class's functions
  each time, which for clang's DynamicRecursiveASTVisitor (a thousand and
  more virtual functions) was the larger part of 40 minutes }
var
  CxaVDCls, CxaVDV: array of Integer;
  CxaVDKey: array of AnsiString;
  CxaVDUsed: Integer = 0;
  CxaVDDone: array of Integer;

{ FNV-1a over the key, mixed with the class (as CtHashStr; the ABI
  harnesses include this file without cxx_ast.inc) }
function CxaVDHash(c: Integer; const key: AnsiString): Integer;
var i: Integer; h: QWord;
begin
  h := 2166136261;
  for i := 1 to Length(key) do
    h := ((h xor QWord(Ord(key[i]))) * 16777619) and $FFFFFFFF;
  Result := Integer((h xor (QWord(c) * 40503)) and $7FFFFFFF);
end;

function CxaVDSlot(c: Integer; const key: AnsiString): Integer;
var cap: Integer;
begin
  cap := Length(CxaVDCls);
  Result := CxaVDHash(c, key) and (cap - 1);
  while (CxaVDCls[Result] >= 0) and not ((CxaVDCls[Result] = c) and (CxaVDKey[Result] = key)) do
    Result := (Result + 1) and (cap - 1);
end;

procedure CxaVDInsert(c: Integer; const key: AnsiString; v: Integer);
var oc, ov: array of Integer; ok: array of AnsiString; i, h, cap: Integer;
begin
  if (CxaVDUsed + 1) * 2 > Length(CxaVDCls) then
  begin
    oc := CxaVDCls; ov := CxaVDV; ok := CxaVDKey;
    cap := Length(CxaVDCls) * 2;
    if cap < 1024 then cap := 1024;
    CxaVDCls := nil; CxaVDV := nil; CxaVDKey := nil;
    SetLength(CxaVDCls, cap); SetLength(CxaVDV, cap); SetLength(CxaVDKey, cap);
    for i := 0 to cap - 1 do CxaVDCls[i] := -1;
    CxaVDUsed := 0;
    for i := 0 to Length(oc) - 1 do
      if oc[i] >= 0 then
      begin
        h := CxaVDSlot(oc[i], ok[i]);
        CxaVDCls[h] := oc[i]; CxaVDKey[h] := ok[i]; CxaVDV[h] := ov[i];
        CxaVDUsed := CxaVDUsed + 1;
      end;
  end;
  h := CxaVDSlot(c, key);
  if CxaVDCls[h] >= 0 then Exit;   { the first one with the key stays }
  CxaVDCls[h] := c; CxaVDKey[h] := key; CxaVDV[h] := v;
  CxaVDUsed := CxaVDUsed + 1;
end;

function CxaVDeclared(c: Integer; const key: AnsiString): Integer;
var v, k, n, i: Integer;
begin
  Result := -1;
  if c >= Length(CxaVDDone) then
  begin
    n := Length(CxaVDDone);
    SetLength(CxaVDDone, c * 2 + 64);
    for i := n to Length(CxaVDDone) - 1 do CxaVDDone[i] := 0;
  end;
  if CxaVDDone[c] < CxaCVirtN[c] then
  begin
    v := CxaCVirt0[c]; k := 0;
    while v >= 0 do begin
      if k >= CxaVDDone[c] then CxaVDInsert(c, CxaVKey(v), v);
      k := k + 1;
      v := CxaVNext[v];
    end;
    CxaVDDone[c] := k;
  end;
  if Length(CxaVDCls) = 0 then Exit;
  i := CxaVDSlot(c, key);
  if CxaVDCls[i] = c then Result := CxaVDV[i];
end;

{ the slot keys of c's primary vtable, each followed by '|' }
function CxaRetAdj(d, b: Integer; var nv, vslot: Int64): Boolean; forward;

{ a decimal number }
function CxaIntVal(const t: AnsiString): Integer;
var i: Integer;
begin
  Result := 0;
  for i := 1 to Length(t) do Result := Result * 10 + Ord(t[i]) - Ord('0');
end;

{ the return class of the nearest declaration of key below c along c's primary chain, or -2 }
function CxaChainRet(c: Integer; const key: AnsiString): Integer;
var k: Integer;
begin
  Result := -2;
  while c >= 0 do begin
    if CxaCPrimary[c] >= 0 then c := CxaBCls[CxaCPrimary[c]]
    else c := CxaCPrimVirt[c];
    if c < 0 then Exit;
    k := CxaVDeclared(c, key);
    if k >= 0 then begin Result := CxaVRet[k]; Exit; end;
  end;
end;

function CxaSlotList(c: Integer): AnsiString;
var v, br, i, p, h, cap, n: Integer; s, k, e: AnsiString; nv, vs: Int64; hs: array of AnsiString;

  { is plain key x a slot already (an entry of s without '@'): a hash set
    of them. Pos ('|' + k + '|', '|' + s) per function was quadratic in
    the slot count: clang's DynamicRecursiveASTVisitor, a thousand and
    more slots, spent most of its time there }
  function Has(const x: AnsiString): Boolean;
  begin
    h := CxaVDHash(0, x) and (cap - 1);
    while (hs[h] <> '') and (hs[h] <> x) do h := (h + 1) and (cap - 1);
    Result := hs[h] = x;
  end;

  procedure Add(const x: AnsiString);
  var o: array of AnsiString; j: Integer;
  begin
    if (n + 1) * 2 > cap then
    begin
      o := hs;
      cap := cap * 2;
      hs := nil;
      SetLength(hs, cap);
      for j := 0 to Length(o) - 1 do
        if o[j] <> '' then
        begin
          h := CxaVDHash(0, o[j]) and (cap - 1);
          while hs[h] <> '' do h := (h + 1) and (cap - 1);
          hs[h] := o[j];
        end;
    end;
    if Has(x) then Exit;
    hs[h] := x;
    n := n + 1;
  end;

begin
  if CxaCPrimary[c] >= 0 then s := CxaSlotList(CxaBCls[CxaCPrimary[c]])
  else if CxaCPrimVirt[c] >= 0 then s := CxaSlotList(CxaCPrimVirt[c])
  else s := '';
  cap := 64; n := 0;
  SetLength(hs, cap);
  p := 1;
  for i := 1 to Length(s) do
    if s[i] = '|' then
    begin
      e := Copy(s, p, i - p);
      if Pos('@', e) = 0 then Add(e);
      p := i + 1;
    end;
  v := CxaCVirt0[c];
  while v >= 0 do begin
    k := CxaVKey(v);
    if not Has(k) then begin s := s + k + '|'; Add(k); end
    else begin
      { it overrides a slot of the primary chain: a covariant return that
        needs adjusting takes a slot of its own as well }
      br := CxaChainRet(c, k);
      if (br >= 0) and CxaRetAdj(CxaVRet[v], br, nv, vs) then s := s + k + '@' + CxaIntStr(c) + '|';
    end;
    v := CxaVNext[v];
  end;
  Result := s;
end;

{ ---- the subobject graph of a vtable group ----

  One node per base subobject of the root class R, at its offset in the
  layout class D. For a complete-object vtable R = D. For a construction
  vtable R is a base of D at offset CxaGROff, and R's virtual bases sit
  where D puts them. A virtual base is a single shared node. CxaSoUp is a
  node's non-virtual parent (-1 for R and for virtual bases). Edges keep
  base declaration order. }

var
  CxaSoN: Integer = 0;
  CxaSoCls, CxaSoOff, CxaSoUp: array of Integer;
  CxaSoVirt: array of Boolean;
  CxaEdN: Integer = 0;
  CxaEdFrom, CxaEdTo, CxaEdBase: array of Integer;
  CxaGLayout: Integer = -1;   { D }
  CxaGROff: Integer = 0;      { R's offset in D }
  CxaGCtor: Boolean = False;  { building a construction vtable }
  { the offsets builder: entries nearest the address point first }
  CxaOfN: Integer = 0;
  CxaOfVal: array of Int64;
  CxaOfKey: array of AnsiString;      { a vcall offset's function key; '#<class>' for a vbase offset }
  CxaOfVisited: AnsiString = '';      { '|cls|' marks of the virtual bases given an offset }
  CxaOfKeys: AnsiString = '';         { '|key|' marks of the functions given a vcall offset }
  { address points of the last vtable group: entry index, subobject class and offset }
  CxaVtAddrCls: array of Integer;

procedure CxaVtPut(const e: AnsiString);
begin
  if CxaVtN >= Length(CxaVt) then SetLength(CxaVt, CxaVtN * 2 + 32);
  CxaVt[CxaVtN] := e;
  CxaVtN := CxaVtN + 1;
end;

{ the offset of virtual base v in a complete object of class c, or -1 }
function CxaVBaseOffset(c, v: Integer): Integer;
var i: Integer;
begin
  Result := -1;
  CxaLayout(c);
  for i := 0 to CxaListLen(CxaCVBases[c]) - 1 do
    if CxaListAt(CxaCVBases[c], i) = v then begin Result := CxaListAt(CxaCVBOffs[c], i); Exit; end;
end;

function CxaSoNew(c, off, up: Integer; virt: Boolean): Integer;
begin
  if CxaSoN >= Length(CxaSoCls) then begin
    SetLength(CxaSoCls, CxaSoN * 2 + 16); SetLength(CxaSoOff, CxaSoN * 2 + 16);
    SetLength(CxaSoUp, CxaSoN * 2 + 16); SetLength(CxaSoVirt, CxaSoN * 2 + 16);
  end;
  CxaSoCls[CxaSoN] := c; CxaSoOff[CxaSoN] := off; CxaSoUp[CxaSoN] := up; CxaSoVirt[CxaSoN] := virt;
  Result := CxaSoN;
  CxaSoN := CxaSoN + 1;
end;

procedure CxaEdNew(x, t, br: Integer);
begin
  if CxaEdN >= Length(CxaEdFrom) then begin
    SetLength(CxaEdFrom, CxaEdN * 2 + 16); SetLength(CxaEdTo, CxaEdN * 2 + 16); SetLength(CxaEdBase, CxaEdN * 2 + 16);
  end;
  CxaEdFrom[CxaEdN] := x; CxaEdTo[CxaEdN] := t; CxaEdBase[CxaEdN] := br;
  CxaEdN := CxaEdN + 1;
end;

{ the shared node of virtual base class c, or -1 }
function CxaSoVNode(c: Integer): Integer;
var i: Integer;
begin
  Result := -1;
  for i := 0 to CxaSoN - 1 do
    if CxaSoVirt[i] and (CxaSoCls[i] = c) then begin Result := i; Exit; end;
end;

procedure CxaSoBuild(x: Integer);
var b, t, c: Integer;
begin
  b := CxaCBase0[CxaSoCls[x]];
  while b >= 0 do begin
    c := CxaBCls[b];
    if CxaBVirtual[b] then begin
      t := CxaSoVNode(c);
      if t < 0 then begin
        t := CxaSoNew(c, CxaVBaseOffset(CxaGLayout, c), -1, True);
        CxaEdNew(x, t, b);
        CxaSoBuild(t);
      end else
        CxaEdNew(x, t, b);
    end else begin
      t := CxaSoNew(c, CxaSoOff[x] + CxaBOff[b], x, False);
      CxaEdNew(x, t, b);
      CxaSoBuild(t);
    end;
    b := CxaBNext[b];
  end;
end;

{ the graph of root class r at offset rOff in layout class d; node 0 is r }
procedure CxaSoGraph(d, r, rOff: Integer; isCtor: Boolean);
begin
  CxaSoN := 0; CxaEdN := 0;
  CxaGLayout := d; CxaGROff := rOff; CxaGCtor := isCtor;
  CxaLayout(d); CxaLayout(r);
  if isCtor and (r <> d) and (CxaVBaseOffset(d, r) = rOff) then
    CxaSoBuild(CxaSoNew(r, rOff, -1, True))
  else
    CxaSoBuild(CxaSoNew(r, rOff, -1, False));
end;

{ the node x's primary base shares x's vtable: its node, or -1 }
function CxaSoPrimary(x: Integer): Integer;
var e, c, br: Integer;
begin
  Result := -1;
  c := CxaSoCls[x];
  for e := 0 to CxaEdN - 1 do
    if CxaEdFrom[e] = x then begin
      br := CxaEdBase[e];
      if (CxaCPrimary[c] >= 0) and (br = CxaCPrimary[c]) then begin Result := CxaEdTo[e]; Exit; end;
      if (CxaCPrimary[c] < 0) and CxaBVirtual[br] and (CxaBCls[br] = CxaCPrimVirt[c]) and
         (CxaSoOff[CxaEdTo[e]] = CxaSoOff[x]) then begin Result := CxaEdTo[e]; Exit; end;
    end;
end;

{ is s a base subobject of x (or x itself)? }
function CxaSoReach(x, s: Integer): Boolean;
var e: Integer;
begin
  Result := x = s;
  if Result then Exit;
  for e := 0 to CxaEdN - 1 do
    if (CxaEdFrom[e] = x) and CxaSoReach(CxaEdTo[e], s) then begin Result := True; Exit; end;
end;

{ the final overrider of the function with key, introduced by node intro:
  among the subobjects containing intro that declare it, the one no other
  of them derives from. The CxaV record; ovNode is where it sits. }
function CxaSoOverrider(intro: Integer; const key: AnsiString; var ovNode: Integer): Integer;
var x, y, k: Integer; best: Boolean;
begin
  Result := -1; ovNode := -1;
  for x := 0 to CxaSoN - 1 do begin
    k := CxaVDeclared(CxaSoCls[x], key);
    if (k < 0) or not CxaSoReach(x, intro) then Continue;
    best := True;
    for y := 0 to CxaSoN - 1 do
      if (y <> x) and (CxaVDeclared(CxaSoCls[y], key) >= 0) and CxaSoReach(y, x) then begin best := False; Break; end;
    if best then begin Result := k; ovNode := x; Exit; end;
  end;
end;

{ the virtual base node whose non-virtual part holds x, or x's root }
function CxaSoTop(x: Integer): Integer;
begin
  Result := x;
  while CxaSoUp[Result] >= 0 do Result := CxaSoUp[Result];
end;

{ the node of x's base for CxaB record br, or -1 }
function CxaSoKid(x, br: Integer): Integer;
var e: Integer;
begin
  Result := -1;
  for e := 0 to CxaEdN - 1 do
    if (CxaEdFrom[e] = x) and (CxaEdBase[e] = br) then begin Result := CxaEdTo[e]; Exit; end;
end;

{ ---- vcall and vbase offsets (ABI 2.5.2), nearest the address point first ---- }

procedure CxaOfPut(v: Int64; const key: AnsiString);
begin
  if CxaOfN >= Length(CxaOfVal) then begin
    SetLength(CxaOfVal, CxaOfN * 2 + 16); SetLength(CxaOfKey, CxaOfN * 2 + 16);
  end;
  CxaOfVal[CxaOfN] := v; CxaOfKey[CxaOfN] := key;
  CxaOfN := CxaOfN + 1;
end;

{ a vbase offset for each virtual base of c not given one yet, in
  inheritance graph order; vtOff is the vtable's subobject offset }
procedure CxaOfVBases(c, vtOff: Integer; vals: Boolean);
var b, bc: Integer;
begin
  b := CxaCBase0[c];
  while b >= 0 do begin
    bc := CxaBCls[b];
    if CxaBVirtual[b] and (Pos('|' + CxaIntStr(bc) + '|', CxaOfVisited) = 0) then begin
      CxaOfVisited := CxaOfVisited + '|' + CxaIntStr(bc) + '|';
      if vals then CxaOfPut(CxaVBaseOffset(CxaGLayout, bc) - vtOff, '#' + CxaIntStr(bc))
      else CxaOfPut(0, '#' + CxaIntStr(bc));
    end;
    CxaOfVBases(bc, vtOff, vals);
    b := CxaBNext[b];
  end;
end;

{ a vcall offset for each virtual function of class c (node x when vals)
  without one yet: its primary base's first, then its own in declaration
  order, then those of its other non-virtual bases. The value is the
  final overrider's offset less the virtual base's (vbOff). }
procedure CxaOfVCalls(x, c, vbOff: Integer; vals: Boolean);
var b, v, ovn, k, kx: Integer; key: AnsiString;
begin
  if CxaCPrimary[c] >= 0 then begin
    kx := -1; if vals then kx := CxaSoKid(x, CxaCPrimary[c]);
    CxaOfVCalls(kx, CxaBCls[CxaCPrimary[c]], vbOff, vals);
  end else if CxaCPrimVirt[c] >= 0 then begin
    kx := -1; if vals then kx := CxaSoVNode(CxaCPrimVirt[c]);
    CxaOfVCalls(kx, CxaCPrimVirt[c], vbOff, vals);
  end;
  v := CxaCVirt0[c];
  while v >= 0 do begin
    key := CxaVKey(v);
    if Pos('|' + key + '|', CxaOfKeys) = 0 then begin
      CxaOfKeys := CxaOfKeys + '|' + key + '|';
      if vals then begin
        k := CxaSoOverrider(x, key, ovn);
        if ovn >= 0 then CxaOfPut(CxaSoOff[ovn] - vbOff, key) else CxaOfPut(0, key);
      end else
        CxaOfPut(0, key);
    end;
    v := CxaVNext[v];
  end;
  b := CxaCBase0[c];
  while b >= 0 do begin
    if (not CxaBVirtual[b]) and (b <> CxaCPrimary[c]) then begin
      kx := -1; if vals then kx := CxaSoKid(x, b);
      CxaOfVCalls(kx, CxaBCls[b], vbOff, vals);
    end;
    b := CxaBNext[b];
  end;
end;

{ the offsets of the vtable for class c (node x when vals), a virtual base
  in the layout class when isVirt, at offset vtOff }
procedure CxaOfAll(x, c: Integer; isVirt: Boolean; vtOff: Integer; vals: Boolean);
var kx: Integer;
begin
  if CxaCPrimary[c] >= 0 then begin
    kx := -1; if vals then kx := CxaSoKid(x, CxaCPrimary[c]);
    CxaOfAll(kx, CxaBCls[CxaCPrimary[c]], False, vtOff, vals);
  end else if CxaCPrimVirt[c] >= 0 then begin
    kx := -1; if vals then kx := CxaSoVNode(CxaCPrimVirt[c]);
    CxaOfAll(kx, CxaCPrimVirt[c], True, vtOff, vals);
  end;
  CxaOfVBases(c, vtOff, vals);
  if isVirt then CxaOfVCalls(x, c, vtOff, vals);
end;

procedure CxaOfReset;
begin
  CxaOfN := 0; CxaOfVisited := ''; CxaOfKeys := '';
end;

{ where virtual base class vb's vtable keeps the vcall offset for key, in
  bytes from its address point (-24, -32, ...); 0 when it has none }
function CxaVCallSlot(vb: Integer; const key: AnsiString): Int64;
var i: Integer;
begin
  Result := 0;
  CxaOfReset;
  CxaOfAll(-1, vb, True, 0, False);
  for i := 0 to CxaOfN - 1 do
    if CxaOfKey[i] = key then begin Result := -8 * Int64(3 + i); Exit; end;
end;

{ the offset of base class b in the non-virtual part of class c, or -1 }
function CxaNVBaseOff(c, b: Integer): Integer;
var r, k: Integer;
begin
  Result := -1;
  if c = b then begin Result := 0; Exit; end;
  r := CxaCBase0[c];
  while r >= 0 do begin
    if not CxaBVirtual[r] then begin
      k := CxaNVBaseOff(CxaBCls[r], b);
      if k >= 0 then begin Result := CxaBOff[r] + k; Exit; end;
    end;
    r := CxaBNext[r];
  end;
end;

{ converting a pointer to class d into one to its base b: a fixed nv, or
  first the offset of virtual base vb read from d's vtable slot (bytes from
  the address point) and then nv. False when no adjustment is needed. }
function CxaRetAdj(d, b: Integer; var nv, vslot: Int64): Boolean;
var i, k, vb: Integer;
begin
  nv := 0; vslot := 0;
  Result := False;
  if (d < 0) or (b < 0) or (d = b) then Exit;
  CxaLayout(d);
  k := CxaNVBaseOff(d, b);
  if k >= 0 then begin nv := k; Result := k <> 0; Exit; end;
  for i := 0 to CxaListLen(CxaCVBases[d]) - 1 do begin
    vb := CxaListAt(CxaCVBases[d], i);
    k := CxaNVBaseOff(vb, b);
    if k >= 0 then begin
      CxaOfReset;
      CxaOfAll(-1, d, False, 0, False);
      for k := 0 to CxaOfN - 1 do
        if CxaOfKey[k] = '#' + CxaIntStr(vb) then vslot := -8 * Int64(3 + k);
      nv := CxaNVBaseOff(vb, b);
      Result := True;
      Exit;
    end;
  end;
end;

{ ---- one vtable, and the group ---- }

{ the symbol of virtual function v (or its destructor variant) as an entry
  of a vtable: direct, or a thunk adjusting this by nv and then (vcall <> 0)
  by the vcall offset stored vcall bytes from the address point }
{ set while CxbVirtSlot looks for a pure virtual's slot: the slot named
  by the function's own symbol instead of __cxa_pure_virtual, which every
  pure slot shares }
var CxaPureAsSym: Boolean;

function CxaVEntry(v: Integer; const dvariant: AnsiString; nv, vcall, rnv, rv: Int64): AnsiString;
var n, p: Integer;
begin
  if ((CxaVFlags[v] and cxvPure) <> 0) and not CxaPureAsSym then begin Result := '__cxa_pure_virtual'; Exit; end;
  if (CxaVFlags[v] and cxvDeleted) <> 0 then begin Result := '__cxa_deleted_virtual'; Exit; end;
  if dvariant <> '' then begin
    n := CxaName(CxaCName[CxaVOwner[v]], cxnRaw, dvariant); p := CxaList(0);
  end else begin
    n := CxaVFn[v]; p := CxaVParams[v];
  end;
  if (rnv <> 0) or (rv <> 0) then
    Result := CxaMangleCovThunk(nv, vcall, rnv, rv, n, p, CxaVCV[v], CxaVRefQ[v], (CxaVFlags[v] and cxvVariadic) <> 0)
  else if (nv = 0) and (vcall = 0) then
    Result := CxaMangleFunc(n, p, -1, CxaVCV[v], CxaVRefQ[v], (CxaVFlags[v] and cxvVariadic) <> 0)
  else
    Result := CxaMangleThunk(nv, vcall, n, p, CxaVCV[v], CxaVRefQ[v], (CxaVFlags[v] and cxvVariadic) <> 0);
end;

procedure CxaVtAddrPut(x: Integer);
begin
  if CxaVtAddrN >= Length(CxaVtAddr) then begin
    SetLength(CxaVtAddr, CxaVtAddrN * 2 + 8); SetLength(CxaVtAddrOff, CxaVtAddrN * 2 + 8);
    SetLength(CxaVtAddrCls, CxaVtAddrN * 2 + 8);
  end;
  CxaVtAddr[CxaVtAddrN] := CxaVtN; CxaVtAddrOff[CxaVtAddrN] := CxaSoOff[x];
  CxaVtAddrCls[CxaVtAddrN] := CxaSoCls[x];
  CxaVtAddrN := CxaVtAddrN + 1;
end;

{ the function entries of node s's vtable, each followed by '|'. Each
  slot belongs to the class nearest s along s's primary chain that
  declares it (b). A slot only a lost primary declares, a virtual primary
  base that sits elsewhere in this layout, is never called through: 0.
  Otherwise the final overrider fills the slot. When the overrider is not
  at b's offset the entry is a thunk. If b lies in the non-virtual part of
  the overrider the thunk adjusts by a fixed amount. Otherwise it adjusts
  to the virtual base vb holding b, then by vb's vcall offset. }
function CxaVtMethods(s: Integer): AnsiString;
var i, x, v, ovn, intro, bn, vb, chainN, p, lostAt, c, slotCls, kn, ki: Integer; keys, key: AnsiString;
    kl: array of AnsiString;
    chain: array of Integer; nv, vc, rnv, rv: Int64; inside: Boolean;
begin
  Result := '';
  { s's primary chain, class by class; lostAt: the first lost link }
  SetLength(chain, CxaSoN + 1);
  chainN := 0; x := s; lostAt := -1;
  while x >= 0 do begin
    chain[chainN] := x; chainN := chainN + 1;
    c := CxaSoCls[x];
    if CxaCPrimary[c] >= 0 then x := CxaSoKid(x, CxaCPrimary[c])
    else if CxaCPrimVirt[c] >= 0 then begin
      x := CxaSoVNode(CxaCPrimVirt[c]);
      if (x >= 0) and (lostAt < 0) and (CxaSoOff[x] <> CxaSoOff[s]) then lostAt := chainN;
    end else x := -1;
  end;
  if lostAt < 0 then lostAt := chainN;
  { the slot keys, split once: taking the head off the string each time
    copied the rest, a thousand slots long }
  keys := CxaSlotList(CxaSoCls[s]);
  kn := 0; p := 1;
  for i := 1 to Length(keys) do
    if keys[i] = '|' then
    begin
      if kn >= Length(kl) then SetLength(kl, kn * 2 + 16);
      kl[kn] := Copy(keys, p, i - p);
      kn := kn + 1;
      p := i + 1;
    end;
  for ki := 0 to kn - 1 do begin
    key := kl[ki];
    { the declaration the slot was made for: the deepest of the chain, or for key@c, c's }
    slotCls := -1;
    if Pos('@', key) > 0 then begin
      slotCls := CxaIntVal(Copy(key, Pos('@', key) + 1, Length(key)));
      key := Copy(key, 1, Pos('@', key) - 1);
    end;
    bn := -1; intro := s;
    for i := 0 to chainN - 1 do
      if CxaVDeclared(CxaSoCls[chain[i]], key) >= 0 then begin
        if bn < 0 then bn := i;
        intro := chain[i];
      end;
    if (bn < 0) or (bn >= lostAt) then begin Result := Result + '0|'; Continue; end;
    bn := chain[bn];
    v := CxaSoOverrider(intro, key, ovn);
    if v < 0 then begin Result := Result + '?|'; Continue; end;
    if slotCls < 0 then slotCls := CxaSoCls[intro];
    rnv := 0; rv := 0;
    if CxaVDeclared(slotCls, key) >= 0 then
      CxaRetAdj(CxaVRet[v], CxaVRet[CxaVDeclared(slotCls, key)], rnv, rv);
    nv := 0; vc := 0;
    if CxaSoOff[ovn] <> CxaSoOff[bn] then begin
      inside := False; x := bn;
      while x >= 0 do begin
        if x = ovn then inside := True;
        x := CxaSoUp[x];
      end;
      if inside then nv := CxaSoOff[ovn] - CxaSoOff[bn]
      else begin
        vb := CxaSoTop(bn);
        nv := CxaSoOff[vb] - CxaSoOff[bn];
        vc := CxaVCallSlot(CxaSoCls[vb], key);
      end;
    end;
    if (CxaVFlags[v] and cxvDtor) <> 0 then
      Result := Result + CxaVEntry(v, 'D1', nv, vc, 0, 0) + '|' + CxaVEntry(v, 'D0', nv, vc, 0, 0) + '|'
    else
      Result := Result + CxaVEntry(v, '', nv, vc, rnv, rv) + '|';
  end;
end;

var
  { for a construction vtable: the function entries of each node of the
    base's own complete object, which g++ uses unchanged }
  CxaCtorEnt: array of AnsiString;

{ the vtable of node s }
procedure CxaVtOne(s: Integer);
var i, x, p: Integer; ents: AnsiString;
begin
  CxaOfReset;
  CxaOfAll(s, CxaSoCls[s], CxaSoVirt[s] and not (CxaGCtor and (s = 0)), CxaSoOff[s], True);
  for i := CxaOfN - 1 downto 0 do CxaVtPut(CxaIntStr(CxaOfVal[i]));
  CxaVtPut(CxaIntStr(CxaGROff - CxaSoOff[s]));
  if CxaRTTI then CxaVtPut(CxaMangleSpecial('TI', CxaTyNamed(CxaCName[CxaSoCls[0]])))
  else CxaVtPut('0');
  { s and its primary chain share this address point }
  x := s;
  while x >= 0 do begin
    CxaVtAddrPut(x);
    x := CxaSoPrimary(x);
  end;
  if CxaGCtor then ents := CxaCtorEnt[s] else ents := CxaVtMethods(s);
  while ents <> '' do begin
    p := Pos('|', ents);
    CxaVtPut(Copy(ents, 1, p - 1));
    ents := Copy(ents, p + 1, Length(ents));
  end;
end;

procedure CxaVtPrimSec(x: Integer; morallyVirt: Boolean); forward;

{ the secondary vtables for the non-virtual bases below node x, depth
  first; a primary base shares x's vtable but its bases are still visited }
procedure CxaVtSec(x: Integer; morallyVirt: Boolean);
var e, t, pr: Integer;
begin
  pr := CxaSoPrimary(x);
  for e := 0 to CxaEdN - 1 do begin
    if (CxaEdFrom[e] <> x) or CxaBVirtual[CxaEdBase[e]] then Continue;
    t := CxaEdTo[e];
    if not CxaCDynamic[CxaSoCls[t]] then Continue;
    { a construction vtable group leaves out bases that need no
      construction vtable (ABI 2.6.4) }
    if CxaGCtor and (not morallyVirt) and (CxaListLen(CxaCVBases[CxaSoCls[t]]) = 0) then Continue;
    if t = pr then CxaVtSec(t, morallyVirt) else CxaVtPrimSec(t, morallyVirt);
  end;
end;

procedure CxaVtPrimSec(x: Integer; morallyVirt: Boolean);
begin
  CxaVtOne(x);
  CxaVtSec(x, morallyVirt);
end;

{ is class v the primary base of some node, at that node's offset? }
function CxaSoIsPrimaryVB(v: Integer): Boolean;
var x: Integer;
begin
  Result := False;
  for x := 0 to CxaSoN - 1 do
    if (CxaCPrimary[CxaSoCls[x]] < 0) and (CxaCPrimVirt[CxaSoCls[x]] = v) and
       (CxaSoVNode(v) >= 0) and (CxaSoOff[CxaSoVNode(v)] = CxaSoOff[x]) then begin Result := True; Exit; end;
end;

{ the vtables of the virtual bases below class c, in inheritance graph
  order, leaving out primary ones (they share their derived class's) }
procedure CxaVtVBases(c: Integer; var visited: AnsiString);
var b, bc: Integer;
begin
  b := CxaCBase0[c];
  while b >= 0 do begin
    bc := CxaBCls[b];
    if CxaBVirtual[b] and CxaCDynamic[bc] and (not CxaSoIsPrimaryVB(bc)) and
       (Pos('|' + CxaIntStr(bc) + '|', visited) = 0) then begin
      visited := visited + '|' + CxaIntStr(bc) + '|';
      CxaVtPrimSec(CxaSoVNode(bc), True);
    end;
    if CxaListLen(CxaCVBases[bc]) > 0 then CxaVtVBases(bc, visited);
    b := CxaBNext[b];
  end;
end;

procedure CxaVtGroup;
var visited: AnsiString;
begin
  CxaVtN := 0; CxaVtAddrN := 0;
  CxaVtPrimSec(0, False);
  visited := '';
  CxaVtVBases(CxaSoCls[0], visited);
end;

{ the vtable group of class c into CxaVt[0..CxaVtN-1], address points in
  CxaVtAddr*; False when c is not dynamic or cannot be laid out (CxaCErr
  says why) }
function CxaVtable(c: Integer): Boolean;
begin
  CxaVtN := 0; CxaVtAddrN := 0;
  CxaLayout(c);
  Result := (CxaCErr[c] = '') and CxaCDynamic[c];
  if not Result then Exit;
  CxaSoGraph(c, c, 0, False);
  CxaVtGroup;
end;

{ the construction vtable group for base class r at offset rOff of class d
  (ABI 2.6.4: the vtables r's constructors see while d is built) }
function CxaCtorVtable(d, r, rOff: Integer): Boolean;
var i: Integer;
begin
  CxaVtN := 0; CxaVtAddrN := 0;
  CxaLayout(d);
  Result := (CxaCErr[d] = '') and CxaCDynamic[r];
  if not Result then Exit;
  { the entries of r's own complete object; the graphs number their nodes alike }
  CxaSoGraph(r, r, 0, False);
  SetLength(CxaCtorEnt, CxaSoN + 1);
  for i := 0 to CxaSoN - 1 do
    if CxaCDynamic[CxaSoCls[i]] then CxaCtorEnt[i] := CxaVtMethods(i) else CxaCtorEnt[i] := '';
  CxaSoGraph(d, r, rOff, True);
  CxaVtGroup;
end;

{ _ZTC<d>_<off>_<r>: the construction vtable symbol }
function CxaMangleCtorVtable(d, rOff, r: Integer): AnsiString;
begin
  CxaSubReset;
  Result := '_ZTC' + CxaMType(CxaTyNamed(CxaCName[d]));
  Result := Result + CxaIntStr(rOff) + '_' + CxaMType(CxaTyNamed(CxaCName[r]));
end;

{ ---- the VTT (ABI 2.6.2) ----
  CxaVTT(c) fills CxaTT[0..CxaTTN-1] with entries 'symbol+bytes'; empty
  when c has no virtual bases. It rebuilds CxaVt (complete and
  construction groups) as it goes. CxaTTSub* say where each sub-VTT
  starts and CxaTTPtr* which entries hold c's own vptrs. A sub-VTT has the
  layout of the base's VTT without its virtual-base part, so the indices
  hold both in c's complete VTT and in c's sub-VTT inside a derived
  class's. }

var
  CxaTTN: Integer = 0;
  CxaTT: array of AnsiString;
  { the construction vtable groups the VTT points into: base class and offset }
  CxaTTCN: Integer = 0;
  CxaTTCCls, CxaTTCOff: array of Integer;
  { where each sub-VTT starts (base class, offset, index): what a
    constructor passes to that base's base-object constructor }
  CxaTTSubN: Integer = 0;
  CxaTTSubCls, CxaTTSubOff, CxaTTSubIdx: array of Integer;
  { the entries holding the class's own vptrs (subobject class, offset,
    index): what its base-object constructor stores, from the VTT it gets }
  CxaTTPtrN: Integer = 0;
  CxaTTPtrCls, CxaTTPtrOff, CxaTTPtrIdx: array of Integer;
  CxaTTTop: Boolean = False;

procedure CxaTTPtrNote(cls, off: Integer);
begin
  if not CxaTTTop then Exit;
  if CxaTTPtrN >= Length(CxaTTPtrCls) then begin
    SetLength(CxaTTPtrCls, CxaTTPtrN * 2 + 8); SetLength(CxaTTPtrOff, CxaTTPtrN * 2 + 8);
    SetLength(CxaTTPtrIdx, CxaTTPtrN * 2 + 8);
  end;
  CxaTTPtrCls[CxaTTPtrN] := cls; CxaTTPtrOff[CxaTTPtrN] := off; CxaTTPtrIdx[CxaTTPtrN] := CxaTTN;
  CxaTTPtrN := CxaTTPtrN + 1;
end;

procedure CxaTTPut(const e: AnsiString);
begin
  if CxaTTN >= Length(CxaTT) then SetLength(CxaTT, CxaTTN * 2 + 16);
  CxaTT[CxaTTN] := e;
  CxaTTN := CxaTTN + 1;
end;

{ the address point of subobject (cls, off) in the current group, as 'sym+bytes' }
function CxaTTAddr(const sym: AnsiString; cls, off: Integer): AnsiString;
var i: Integer;
begin
  Result := sym + '+?';
  for i := 0 to CxaVtAddrN - 1 do
    if (CxaVtAddrCls[i] = cls) and (CxaVtAddrOff[i] = off) then begin
      Result := sym + '+' + CxaIntStr(8 * CxaVtAddr[i]); Exit;
    end;
end;

{ the secondary virtual pointers below class k at off (the current group
  being sym): bases with virtual bases or on a virtual path, except
  non-virtual primary bases }
procedure CxaTTVPtrs(d, k, off: Integer; morallyVirt: Boolean; const sym: AnsiString; var visited: AnsiString);
var b, bc, bo: Integer; mv: Boolean;
begin
  if (CxaListLen(CxaCVBases[k]) = 0) and not morallyVirt then Exit;
  b := CxaCBase0[k];
  while b >= 0 do begin
    bc := CxaBCls[b];
    if CxaCDynamic[bc] then begin
      mv := morallyVirt;
      if CxaBVirtual[b] then begin
        if Pos('|' + CxaIntStr(bc) + '|', visited) > 0 then begin b := CxaBNext[b]; Continue; end;
        visited := visited + '|' + CxaIntStr(bc) + '|';
        bo := CxaVBaseOffset(d, bc);
        mv := True;
      end else
        bo := off + CxaBOff[b];
      if not ((not CxaBVirtual[b]) and (CxaCPrimary[k] = b)) and
         ((CxaListLen(CxaCVBases[bc]) > 0) or mv) then begin
        CxaTTPtrNote(bc, bo);
        CxaTTPut(CxaTTAddr(sym, bc, bo));
      end;
      CxaTTVPtrs(d, bc, bo, mv, sym, visited);
    end;
    b := CxaBNext[b];
  end;
end;

procedure CxaTTLayout(d, r, rOff: Integer; isVirt: Boolean);
var sym, visited: AnsiString; b: Integer;
begin
  if CxaListLen(CxaCVBases[r]) = 0 then Exit;
  if r = d then begin
    CxaVtable(d);
    sym := CxaMangleSpecial('TV', CxaTyNamed(CxaCName[d]));
  end else begin
    CxaCtorVtable(d, r, rOff);
    sym := CxaMangleCtorVtable(d, rOff, r);
    if CxaTTCN >= Length(CxaTTCCls) then begin
      SetLength(CxaTTCCls, CxaTTCN * 2 + 8); SetLength(CxaTTCOff, CxaTTCN * 2 + 8);
    end;
    CxaTTCCls[CxaTTCN] := r; CxaTTCOff[CxaTTCN] := rOff;
    CxaTTCN := CxaTTCN + 1;
  end;
  if r <> d then begin
    if CxaTTSubN >= Length(CxaTTSubCls) then begin
      SetLength(CxaTTSubCls, CxaTTSubN * 2 + 8); SetLength(CxaTTSubOff, CxaTTSubN * 2 + 8);
      SetLength(CxaTTSubIdx, CxaTTSubN * 2 + 8);
    end;
    CxaTTSubCls[CxaTTSubN] := r; CxaTTSubOff[CxaTTSubN] := rOff; CxaTTSubIdx[CxaTTSubN] := CxaTTN;
    CxaTTSubN := CxaTTSubN + 1;
  end;
  { the primary vtable pointer }
  CxaTTTop := r = d;
  CxaTTPtrNote(r, rOff);
  CxaTTPut(CxaTTAddr(sym, r, rOff));
  { the secondary VTTs of the non-virtual bases }
  b := CxaCBase0[r];
  while b >= 0 do begin
    if not CxaBVirtual[b] then CxaTTLayout(d, CxaBCls[b], rOff + CxaBOff[b], False);
    b := CxaBNext[b];
  end;
  { the secondary virtual pointers: rebuild this group, the sub-VTTs replaced it }
  if r = d then CxaVtable(d) else CxaCtorVtable(d, r, rOff);
  visited := '';
  CxaTTTop := r = d;
  CxaTTVPtrs(d, r, rOff, isVirt, sym, visited);
  CxaTTTop := False;
end;

procedure CxaTTVirtual(d, k: Integer; var visited: AnsiString);
var b, bc: Integer;
begin
  b := CxaCBase0[k];
  while b >= 0 do begin
    bc := CxaBCls[b];
    if CxaBVirtual[b] then begin
      if Pos('|' + CxaIntStr(bc) + '|', visited) > 0 then begin b := CxaBNext[b]; Continue; end;
      visited := visited + '|' + CxaIntStr(bc) + '|';
      CxaTTLayout(d, bc, CxaVBaseOffset(d, bc), True);
    end;
    if CxaListLen(CxaCVBases[bc]) > 0 then CxaTTVirtual(d, bc, visited);
    b := CxaBNext[b];
  end;
end;

function CxaVTT(c: Integer): Boolean;
var visited: AnsiString;
begin
  CxaTTN := 0; CxaTTCN := 0; CxaTTSubN := 0; CxaTTPtrN := 0;
  CxaLayout(c);
  Result := CxaCErr[c] = '';
  if not Result then Exit;
  if CxaListLen(CxaCVBases[c]) = 0 then Exit;
  CxaTTLayout(c, c, 0, False);
  visited := '';
  CxaTTVirtual(c, c, visited);
end;

{ ---- virtual bases: where they are, and where a vtable says so ---- }


{ the vtable slot, in 8-byte entries from the address point (-3, -4, ...),
  holding virtual base v's offset in c's primary vtable: the primary
  base's vbase offsets come nearest, then c's other virtual bases in
  inheritance graph order, with a virtual primary base's vcall offsets
  among them. 0 when c has no such virtual base. }
function CxaVBaseSlot(c, v: Integer): Integer;
var k: Integer;
begin
  { read off the offsets the vtable is built with (CxaOfAll), as
    CxaRetAdj does: with a virtual primary base its vcall offsets come
    between, and that case had answered 0 (slot 0 is the first virtual
    function: `struct C : virtual F` with F holding only its vptr, in a
    diamond X : C, B, crashed in B's base constructor) }
  Result := 0;
  CxaLayout(c);
  CxaOfReset;
  CxaOfAll(-1, c, False, 0, False);
  for k := 0 to CxaOfN - 1 do
    if CxaOfKey[k] = '#' + CxaIntStr(v) then begin Result := -3 - k; Exit; end;
end;
