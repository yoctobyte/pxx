{ ============================================================================
  cxx_sema.inc -- the C++17 frontend's semantic analysis (workstream A).

  After cxx_parse*.inc has built decls and syntax trees, sema walks every
  function body and variable initializer and
  - binds each name to its decl (CtNDecl), honouring the point of
    declaration of locals and the class scope of out-of-line members;
  - gives each expression its type (CtNType, never a reference: a reference
    shows as the referred type plus CtNCat = lvalue/xvalue) and category;
  - picks the function of each call and overloaded operator through
    cxx_overload.inc (CxoResolve), and appends default arguments;
  - makes every implicit conversion explicit: a cnkCast with CtNIVal = 6
    (cxcImplicit) whose CtNType is the target. A target of reference type
    means "bind": the emitter takes the operand's address (materializing a
    temporary for a prvalue);
  - turns object construction into cnkConstruct (CtNDecl = the constructor,
    -1 = the implicit default/copy one, kids = converted arguments).

  The rewriting is in place: a node that needs wrapping is cloned and the
  original handle becomes the wrapper, so parents never need fixing.

  Entry point: CxsAnalyze (after CxxParse17). Not yet: templates bodies
  (instantiation), lambdas, exceptions, range-for over classes, operator->.
  ============================================================================ }

const
  cxcImplicit = 6;   { cnkCast CtNIVal of a sema-made conversion }

var
  CxsFn: Integer = -1;        { the function being analysed }
  CxsThisCls: Integer = -1;   { its class, when it is a non-static member }
  CxsThisCv: Integer = 0;
  CxsScope: Integer = -1;     { the innermost scope at the node being analysed }
  CxsUneval: Integer = 0;     { > 0 inside sizeof/decltype/noexcept }
  CxsAddrMember: Boolean = False;   { analysing the operand of &C::m: a member names itself }
  CxsDone: array of Boolean;  { node already analysed (shared default arguments) }
  CxsUsed: array of Boolean;  { decl is referenced (for the emitter) }
  CxsUsedBy: array of Integer;  { the function whose body first referenced decl, -1 none }
  CxsUseDepth: array of Integer;  { template instances on the CxsUsedBy chain up to decl (CxsMarkUsed) }

procedure CxsExpr(n: Integer); forward;
procedure CxsCast(n: Integer); forward;
procedure CxsStmt(n: Integer); forward;
function CxsSynName(d, tok: Integer): Integer; forward;
procedure CxsConvert(n, t: Integer); forward;
function CxsCompositePtr(tb, tc: Integer): Integer; forward;
function CxsVecElemSize(t: Integer): Integer; forward;
procedure CxsInitListTo(n, t: Integer); forward;
function CxsAnonFieldIn(sc: Integer; const name: AnsiString; depth: Integer): Integer; forward;
function CxsListCtor(cls: Integer): Integer; forward;
function CxsInit(d, st, i, tok: Integer): Integer; forward;
procedure CxsConvertArg(n, pt, kind, udecl: Integer); forward;
procedure CxsDefaults(n, f, have: Integer); forward;
procedure CxsTemplateIdArg(k: Integer); forward;
function CxsConstructNode(tok, cls, args: Integer; direct: Boolean): Integer; forward;
function CxgNeedsCtor(cls: Integer; depth: Integer): Boolean; forward;   { cxx_emit.inc }

function CxsPrettyFunction(f: Integer): AnsiString; forward;

procedure CxsError(n: Integer; const msg: AnsiString);
var i, k: Integer;
begin
  { a decltype tried for SFINAE (a partial specialization's argument): the
    error is the substitution failure, not the program's }
  if CxtProbe > 0 then begin CxtProbeFailed := True; Exit; end;
  if (n >= 0) and (n < CtNN_) and (CtNTok[n] >= 0) then CpP := CtNTok[n];
  { name the function whose body was being analysed: an error inside a
    library template (basic_string.h:888) says nothing about which
    instance, or which caller, brought it in }
  if (CxsFn >= 0) and (CxsFn < CtDN) then
  begin
    writeln('pascal26: note: in ', CxsPrettyFunction(CxsFn));
    { and who brought it in: the function that first used it, and so on
      (a template instance's error says little without its requester) }
    k := CxsFn;
    for i := 1 to 8 do
    begin
      if (k < 0) or (k >= Length(CxsUsedBy)) then Break;
      k := CxsUsedBy[k];
      if (k < 0) or (k >= CtDN) or (CtDKind[k] <> cdkFunc) then Break;
      writeln('pascal26: note: used by ', CxsPrettyFunction(k));
    end;
  end;
  CpError(msg);
end;

var
  { set while a variable of static storage duration is initialized: a
    std::initializer_list made there gets a backing array of static
    storage too ([dcl.init.list]/6: the array lives as long as the list
    object; gcc cp/parser.cc's `static auto alist = { "noreturn", ... }`
    pointed into the stack after the first call) }
  CxsListStatic: Boolean = False;
  CxsListVar: Integer = -1;
  CxsListKeep: Boolean = False;
  CxsWork: array of Integer;   { functions/variables to analyse }
  CxsWorkN: Integer = 0;
  CxsInhMemo: array of Integer;  { per class: its inherited constructors (a list), -2 not yet made }

{ cxx_lambda.inc (claude-pxx2) }
procedure CxsLambda(n: Integer); forward;
function CxlCaptureK(cls, k: Integer; var fld, init: Integer; var byRef: Boolean): Boolean; forward;
function CxsStdInitListTemplate(sc: Integer): Integer; forward;
function CxsInitListElem(t: Integer): Integer; forward;
{ cxx_eh.inc (claude-pxx2) }
procedure CxsTypeid(n: Integer); forward;
procedure CxsLambdaCapture(n, d: Integer); forward;
function CxsLambdaThis(n: Integer): Boolean; forward;
function CxsLambdaOuterThis(tok: Integer): Integer; forward;
function CxsLambdaCanThis: Boolean; forward;
function CxsInClosure: Boolean; forward;
function CxsCallRet(f: Integer): Integer; forward;

{ Uses found in a body analysed only for its return type, from inside
  decltype or sizeof, are held until that function is used itself.
  FMT_COMPILE ("{0}{1}") names get_type<-1, Args> in a branch if constexpr
  discards; get<-1>'s body, analysed for its `const auto &`, marked get<-2>
  used, and that was emitted although it has no call to resolve.
  CxsHold[CxsHoldBase .. CxsHoldN - 1] are the functions being analysed so;
  none: a use counts at once. CxsHeldHead, by function, starts the list of
  what it uses }
var
  CxsHold: array of Integer;
  CxsHoldBase: Integer = 0;
  CxsHoldN: Integer = 0;
  CxsHeldHead: array of Integer;
  CxsHeldD, CxsHeldNext: array of Integer;
  CxsHeldN: Integer = 0;

procedure CxsHoldPush(f: Integer);
begin
  if CxsHoldN >= Length(CxsHold) then SetLength(CxsHold, CxsHoldN * 2 + 16);
  CxsHold[CxsHoldN] := f;
  Inc(CxsHoldN);
end;

procedure CxsHoldUse(f, d: Integer);
var i: Integer;
begin
  if f >= Length(CxsHeldHead) then begin
    i := Length(CxsHeldHead);
    SetLength(CxsHeldHead, CtDN + CtDN div 2 + 1024);
    while i < Length(CxsHeldHead) do begin CxsHeldHead[i] := -1; Inc(i); end;
  end;
  if CxsHeldN >= Length(CxsHeldD) then begin
    SetLength(CxsHeldD, CxsHeldN * 2 + 64);
    SetLength(CxsHeldNext, CxsHeldN * 2 + 64);
  end;
  CxsHeldD[CxsHeldN] := d;
  CxsHeldNext[CxsHeldN] := CxsHeldHead[f];
  CxsHeldHead[f] := CxsHeldN;
  Inc(CxsHeldN);
end;

procedure CxsMarkUsed(d: Integer);
var i, sBase, sFn: Integer;
begin
  if d < 0 then Exit;
  { a name in an unevaluated operand is not odr-used ([basic.def.odr]/4):
    decltype(__and_fn<_Bn...>(0)) names a function that has no definition }
  if CxsUneval > 0 then Exit;
  if d >= Length(CxsUsed) then
  begin
    i := Length(CxsUsed);
    SetLength(CxsUsed, CtDN + CtDN div 2 + 1024);
    SetLength(CxsUsedBy, CtDN + CtDN div 2 + 1024);
    while i < Length(CxsUsed) do begin CxsUsed[i] := False; CxsUsedBy[i] := -1; Inc(i); end;
  end;
  if CxsUsed[d] then Exit;
  if CxsHoldN > CxsHoldBase then
  begin
    for i := CxsHoldBase to CxsHoldN - 1 do CxsHoldUse(CxsHold[i], d);
    Exit;
  end;
  CxsUsed[d] := True;
  CxsUsedBy[d] := CxsFn;
  { [temp.inst]/16 leaves the depth of nested instantiation to the
    implementation; gcc stops at 900. A recursion of template instances
    with no end (an if constexpr that does not fold, fmt's FMT_COMPILE
    parse_tail: bug-cxx17-if-constexpr-on-a-class-valued-constexpr-call-
    recurses-without-end) otherwise grows until memory runs out }
  if Length(CxsUseDepth) < Length(CxsUsed) then begin
    i := Length(CxsUseDepth);
    SetLength(CxsUseDepth, Length(CxsUsed));
    while i < Length(CxsUseDepth) do begin CxsUseDepth[i] := 0; Inc(i); end;
  end;
  if (CxsFn >= 0) and (CxsFn < Length(CxsUseDepth)) then CxsUseDepth[d] := CxsUseDepth[CxsFn]
  else CxsUseDepth[d] := 0;
  if (CtDKind[d] = cdkFunc) and (CtDPattern[d] >= 0) then begin
    Inc(CxsUseDepth[d]);
    if CxsUseDepth[d] > 900 then
      CxsError(-1, 'template instantiation depth exceeds the maximum of 900, instantiating ' + CxsPrettyFunction(d));
  end;
  if CxsWorkN >= Length(CxsWork) then SetLength(CxsWork, CxsWorkN * 2 + 64);
  CxsWork[CxsWorkN] := d;
  Inc(CxsWorkN);
  if (d < Length(CxsHeldHead)) and (CxsHeldHead[d] >= 0) then
  begin
    i := CxsHeldHead[d];
    CxsHeldHead[d] := -1;
    sFn := CxsFn; sBase := CxsHoldBase;
    CxsFn := d; CxsHoldBase := CxsHoldN;
    while i >= 0 do begin CxsMarkUsed(CxsHeldD[i]); i := CxsHeldNext[i]; end;
    CxsFn := sFn; CxsHoldBase := sBase;
  end;
end;

function CxsIsUsed(d: Integer): Boolean;
begin
  Result := (d >= 0) and (d < Length(CxsUsed)) and CxsUsed[d];
end;

function CxsOverloadSet(d: Integer): Integer; forward;

{ the usual deallocation function class cls declares (or a base does):
  its `static void operator delete (void *)`, -1 when it has none. A
  delete-expression and the deleting destructor call it in place of the
  global one ([expr.delete]/9). gcc's pp_token, allocated in an obstack,
  has a no-op one: pxx freed the obstack's memory, "free(): invalid size"
  on cc1plus's first diagnostic }
function CxsClassOpDeleteNamed(cls: Integer; const nm: AnsiString): Integer;
var d, l, i, f, ft: Integer;
begin
  Result := -1;
  if (cls < 0) or (CtDInner[cls] < 0) then Exit;
  d := CxtMemberDecl(cls, nm);
  if d < 0 then Exit;
  l := CxsOverloadSet(d);
  for i := 0 to CtListLen(l) - 1 do
  begin
    f := CtListAt(l, i);
    if (f < 0) or (CtDKind[f] <> cdkFunc) then Continue;
    ft := CtDType[f];
    if (ft < 0) or (CtTKind[ft] <> ctkFunc) or (CtListLen(CtTList[ft]) <> 1) then Continue;
    Result := f;
    Exit;
  end;
  { no `operator delete (void *)`: the sized one, `(void *, size_t)`, is
    the usual deallocation function then ([basic.stc.dynamic.deallocation]/3).
    Skipped, the object went to the global delete: gcc's _slp_tree, whose
    operator new takes it from slp_tree_pool and whose operator delete
    (void *, size_t) gives it back, was freed with free() -- `free():
    invalid pointer` in the SLP vectorizer of a pxx-built cc1 }
  for i := 0 to CtListLen(l) - 1 do
  begin
    f := CtListAt(l, i);
    if (f < 0) or (CtDKind[f] <> cdkFunc) then Continue;
    ft := CtDType[f];
    if (ft < 0) or (CtTKind[ft] <> ctkFunc) or (CtListLen(CtTList[ft]) <> 2) or
       not CtIsIntegral(CtUnqual(CtListAt(CtTList[ft], 1))) then Continue;
    Result := f;
    Exit;
  end;
end;

function CxsClassOpDelete(cls: Integer): Integer;
begin
  Result := CxsClassOpDeleteNamed(cls, 'operator delete');
end;

{ the class's own `operator delete[]` (or a base's): the usual
  (void *) form, else the sized (void *, size_t) one; -1 when none }
function CxsClassOpDeleteArr(cls: Integer): Integer;
begin
  Result := CxsClassOpDeleteNamed(cls, 'operator delete[]');
end;

{ the class's own `operator new (size_t)` (or a base's), -1 when it has
  none: a new-expression of one object of the class allocates with it
  ([expr.new]/12). Without it llvm's TrieNode, whose delete is the class
  one, was allocated by the global one }
function CxsClassOpNewNamed(cls: Integer; const nm: AnsiString): Integer;
var d, l, i, f, ft: Integer;
begin
  Result := -1;
  if (cls < 0) or (CtDInner[cls] < 0) then Exit;
  d := CxtMemberDecl(cls, nm);
  if d < 0 then Exit;
  l := CxsOverloadSet(d);
  for i := 0 to CtListLen(l) - 1 do
  begin
    f := CtListAt(l, i);
    if (f < 0) or (CtDKind[f] <> cdkFunc) then Continue;
    ft := CtDType[f];
    if (ft < 0) or (CtTKind[ft] <> ctkFunc) or (CtListLen(CtTList[ft]) <> 1) then Continue;
    Result := f;
    Exit;
  end;
end;

function CxsClassOpNew(cls: Integer): Integer;
begin
  Result := CxsClassOpNewNamed(cls, 'operator new');
end;

{ the class's own `operator new[] (size_t)` (or a base's), -1 when none:
  `new T[n]` allocates with it ([expr.new]/12) }
function CxsClassOpNewArr(cls: Integer): Integer;
begin
  Result := CxsClassOpNewNamed(cls, 'operator new[]');
end;

{ `new T[n]` / `delete[] p` of class T keeps the element count before the
  array (the Itanium array cookie, 8 bytes) when T has a non-trivial
  destructor, or when T's usual operator delete[] is the sized one, which
  is given the whole allocation's size }
function CxsArrSizedDelete(cls: Integer): Boolean;
var f: Integer;
begin
  f := CxsClassOpDeleteArr(cls);
  Result := (f >= 0) and (CtListLen(CtTList[CtDType[f]]) = 2);
end;

{ ---------------------------------------------------------------- nodes }

function CxsClone(n: Integer): Integer;
var m: Integer;
begin
  m := CtNode(CtNKind[n], CtNTok[n]);
  CtNA[m] := CtNA[n]; CtNB[m] := CtNB[n]; CtNC[m] := CtNC[n];
  CtNKid[m] := CtNKid[n];
  CtNType[m] := CtNType[n]; CtNType2[m] := CtNType2[n]; CtNCat[m] := CtNCat[n];
  CtNDecl[m] := CtNDecl[n]; CtNQual[m] := CtNQual[n]; CtNTArgs[m] := CtNTArgs[n];
  CtNList[m] := CtNList[n]; CtNScope[m] := CtNScope[n];
  CtNIVal[m] := CtNIVal[n]; CtNFVal[m] := CtNFVal[n];
  CtNStr[m] := CtNStr[n]; CtNOp[m] := CtNOp[n];
  Result := m;
end;

{ n becomes a node of kind k whose A is (a copy of) the old n; CtNNext stays }
procedure CxsWrap(n, k: Integer);
var m: Integer;
begin
  m := CxsClone(n);
  CtNKind[n] := k;
  CtNA[n] := m; CtNB[n] := -1; CtNC[n] := -1; CtNKid[n] := -1;
  CtNType2[n] := -1; CtNDecl[n] := -1; CtNQual[n] := -1; CtNTArgs[n] := -1;
  CtNList[n] := -1; CtNIVal[n] := 0; CtNStr[n] := ''; CtNOp[n] := '';
  if n >= Length(CxsDone) then SetLength(CxsDone, CtNN_ + CtNN_ div 2 + 1024);
  if m >= Length(CxsDone) then SetLength(CxsDone, CtNN_ + CtNN_ div 2 + 1024);
  CxsDone[m] := True;
  CxsDone[n] := True;
end;

procedure CxsSetDone(n: Integer);
begin
  if n >= Length(CxsDone) then SetLength(CxsDone, CtNN_ + CtNN_ div 2 + 1024);
  CxsDone[n] := True;
end;

function CxsIsDone(n: Integer): Boolean;
begin
  Result := (n < Length(CxsDone)) and CxsDone[n];
end;

function CxsKids(n: Integer): Integer;
var items: array of Integer; k, c: Integer;
begin
  c := 0;
  SetLength(items, 8);
  k := CtNKid[n];
  while k >= 0 do
  begin
    if c >= Length(items) then SetLength(items, c * 2);
    items[c] := k;
    Inc(c);
    k := CtNNext[k];
  end;
  Result := CtListFrom(items, c);
end;

procedure CxsAppendKid(n, k: Integer);
var c: Integer;
begin
  CtNNext[k] := -1;
  if CtNKid[n] < 0 then begin CtNKid[n] := k; Exit; end;
  c := CtNKid[n];
  while CtNNext[c] >= 0 do c := CtNNext[c];
  CtNNext[c] := k;
end;

{ a wide string literal k (u"", U"", L"") initializing an array: turned,
  in place, into a brace list of its code units and terminator. pxx's C
  stage reads the narrow bytes the literal is emitted as one per element:
  wchar_t w[6] = L"hi" had w[1] = 0, char16_t b[] = u"hi" was six elements }
procedure CxsWideLitToList(k: Integer);
var s: AnsiString; i, n, e, last: Integer; v: Int64;
begin
  if (k < 0) or (CtNKind[k] <> cnkStrLit) or (CtNIVal[k] <= 1) then Exit;
  s := CtNStr[k];
  CtNKind[k] := cnkInitList;
  CtNKid[k] := -1;
  last := -1;
  n := Length(s) div 4;
  for i := 0 to n do
  begin
    if i < n then
      v := Ord(s[i * 4 + 1]) or (Int64(Ord(s[i * 4 + 2])) shl 8) or (Int64(Ord(s[i * 4 + 3])) shl 16) or (Int64(Ord(s[i * 4 + 4])) shl 24)
    else v := 0;
    e := CtNode(cnkIntLit, CtNTok[k]);
    CtNIVal[e] := v;
    CtNType[e] := CtTBuiltin[ctbInt];
    CtNNext[e] := -1;
    if last < 0 then CtNKid[k] := e else CtNNext[last] := e;
    last := e;
  end;
end;

{ ---------------------------------------------------------------- types }

function CxsIsClassT(t: Integer): Boolean;
begin
  Result := (t >= 0) and (CtTKind[t] = ctkClass);
end;

function CxsClassOf(t: Integer): Integer;
begin
  if CxsIsClassT(t) then Result := CtTDecl[t] else Result := -1;
end;

function CxsIsPtr(t: Integer): Boolean;
begin
  Result := (t >= 0) and (CtTKind[t] = ctkPtr);
end;

function CxsIsBuiltin(t, b: Integer): Boolean;
begin
  t := CtUnqual(t);
  Result := (t >= 0) and (CtTKind[t] = ctkBuiltin) and (CtTB[t] = b);
end;

function CxsIsVoid(t: Integer): Boolean;
begin
  Result := CxsIsBuiltin(t, ctbVoid);
end;

function CxsIsScalarArith(t: Integer): Boolean;
begin
  t := CtUnqual(t);
  Result := (t >= 0) and (CtIsArithmetic(t) or (CtTKind[t] = ctkEnum));
end;

{ the integral promotion of an arithmetic/enum type }
function CxsPromote(t: Integer): Integer;
var u: Integer;
begin
  t := CtUnqual(t);
  if CtTKind[t] = ctkEnum then
  begin
    { [conv.prom]/4: an enumeration with a fixed underlying type promotes
      to that type promoted; without one, to int while every value fits,
      else to the wider type that holds them. fmt's `enum : ullong {
      is_unpacked_bit = 1ULL << 63 }` promoted to int and lost the bit, so
      every basic_format_args read as packed ("argument not found") }
    Result := CtTBuiltin[ctbInt];
    if CtTDecl[t] < 0 then Exit;
    if CtDTarget[CtTDecl[t]] >= 0 then u := CtDTarget[CtTDecl[t]]
    else u := CxtEnumUnderlying(CtTDecl[t]);
    if (u >= 0) and (CtTKind[CtUnqual(u)] = ctkBuiltin) and
       (CtTB[CtUnqual(u)] in [ctbLong, ctbULong, ctbLLong, ctbULLong]) then Result := CtUnqual(u)
    else if (u >= 0) and (CtDTarget[CtTDecl[t]] >= 0) and (CtTKind[CtUnqual(u)] = ctkBuiltin) and
       (CtTB[CtUnqual(u)] = ctbUInt) then Result := CtUnqual(u);
    Exit;
  end;
  Result := t;
  if CtTKind[t] <> ctkBuiltin then Exit;
  case CtTB[t] of
    { wchar_t is a signed 32-bit type on x86-64 Linux (and aarch64 Linux's
      is unsigned in gcc only for -funsigned-wchar): it promotes to int.
      Taken as unsigned, `(wchar_t) -1 < 0` was false and libstdc++'s
      __numeric_traits_integer<wchar_t>::__digits 32, not 31 }
    ctbBool, ctbChar, ctbSChar, ctbUChar, ctbShort, ctbUShort, ctbChar8, ctbChar16, ctbWChar:
      Result := CtTBuiltin[ctbInt];
    ctbChar32: Result := CtTBuiltin[ctbUInt];
  end;
end;

{ the type node n takes part in arithmetic with: a bit-field narrower than
  int promotes to int whatever its declared type ([conv.prom]/5), so an
  `unsigned bi : 16` compares and subtracts as a signed int (gcc's
  ipa_param_adjustments::get_max_base_index, `max_index < apm->base_index`
  from max_index = -1); a 32-bit one is int or unsigned int by its sign;
  a wider one keeps its declared type }
function CxsArithT(n: Integer): Integer;
var d, w, t: Integer;
begin
  Result := CtUnqual(CtNType[n]);
  if (CtNKind[n] <> cnkMember) and (CtNKind[n] <> cnkName) then Exit;
  d := CtNDecl[n];
  if (d < 0) or (CtDKind[d] <> cdkField) then Exit;
  t := Result;
  if (t < 0) or not CtIsIntegral(t) then Exit;
  w := CxbBitWidth(d);
  if w < 0 then Exit;
  if w < 32 then Result := CtTBuiltin[ctbInt]
  else if w = 32 then
  begin
    if (CtTKind[t] = ctkBuiltin) and (CtTB[t] in [ctbUInt, ctbULong, ctbULLong]) then
      Result := CtTBuiltin[ctbUInt]
    else Result := CtTBuiltin[ctbInt];
  end;
end;

function CxsRankOf(t: Integer): Integer;
begin
  case CtTB[t] of
    ctbInt: Result := 1; ctbUInt: Result := 2; ctbLong: Result := 3; ctbULong: Result := 4;
    ctbLLong: Result := 5; ctbULLong: Result := 6; ctbInt128: Result := 7; ctbUInt128: Result := 8;
    ctbFloat: Result := 20; ctbDouble: Result := 21; ctbLDouble: Result := 22; ctbFloat128: Result := 23;
  else Result := 0;
  end;
end;

{ the usual arithmetic conversions }
function CxsCommonArith(a, b: Integer): Integer;
var ra, rb: Integer;
begin
  a := CxsPromote(a);
  b := CxsPromote(b);
  if a = b then begin Result := a; Exit; end;
  ra := CxsRankOf(a);
  rb := CxsRankOf(b);
  { long and unsigned int: long holds every unsigned int on LP64 }
  if ra >= rb then Result := a else Result := b;
end;

function CxsFuncRet(ft: Integer): Integer;
begin
  Result := CtTSub[ft];
end;

{ an undeduced `auto` (`auto&`, `const auto&`, `auto&&`, `auto *`) return type }
function CxsIsAutoRet(rt: Integer): Boolean;
begin
  Result := False;
  if rt < 0 then Exit;
  if (CtTKind[rt] = ctkLRef) or (CtTKind[rt] = ctkRRef) then rt := CtTSub[rt];
  { `auto *` (clang ASTContext.cpp's getCommonSizeExpr): undeduced, its
    calls' type was `auto *` and matched no parameter }
  if (CtTKind[CtUnqual(rt)] = ctkPtr) and (CtTSub[CtUnqual(rt)] >= 0) and
     (CtTKind[CtUnqual(CtTSub[CtUnqual(rt)])] = ctkAuto) then begin Result := True; Exit; end;
  Result := CtTKind[CtUnqual(rt)] = ctkAuto;
end;

{ the function being analysed returns rt now }
procedure CxsSetRet(rt: Integer);
var ft: Integer;
begin
  ft := CtDType[CxsFn];
  CtDType[CxsFn] := CtTyFunc(rt, CtTList[ft], CtTFlags[ft], CtTCv[ft], CtTRefQ[ft]);
end;


{ the category of a call/cast whose (declared) type is t }
{ ---------------------------------------------------------------- template instances }

var
  CxsResMemo: array of Integer;     { type -> resolved type + 1 (0 = not yet) }
  CxsPrepped: array of Boolean;     { class decl -> its member types resolved }

{ CxsResolveT is declared forward in cxx_overload.inc }

{ CxsPrepClass's class while it resolves its member functions' signatures
  under a template instantiation (CxtCloningN > 0), else -1. A
  declaration needs no complete type: optional<M> named by M's member
  getOrNone was instantiated while is_trivially_destructible<M> (whose
  instantiation prepared M) was still being cloned, its _Optional_payload
  default read that trait unfinished and kept one argument, memoized
  (llvm LICM.cpp, AliasSetTracker.cpp) }
var CxsSigPrepCls: Integer = -1;

{ does argument list l name class cls as a plain type argument? }
function CxsArgsNameClass(l, cls: Integer): Boolean;
var i, a, t: Integer;
begin
  Result := False;
  for i := 0 to CtListLen(l) - 1 do
  begin
    a := CtListAt(l, i);
    if (CtAKind[a] <> 1) or (CtAType[a] < 0) then Continue;
    t := CtUnqual(CtAType[a]);
    if (CtTKind[t] = ctkClass) and (CtTDecl[t] = cls) then begin Result := True; Exit; end;
  end;
end;

function CxsMemberScopeClass(d: Integer): Integer; forward;
function CxsDerivesFrom(cls, base: Integer; depth: Integer): Boolean; forward;

{ a using-declaration's member of a class that is not cls nor one of its
  bases: the member of that name in a base, as resolved now. `using
  SuperClass::set_size;` in llvm's SmallVectorImpl<T> was bound while the
  instance was cloned, when SmallVectorBase<SmallVectorSizeType<T>>'s
  sizeof (T) did not fold yet (T's class had a bound `char
  b[max ({...})]` the evaluator could not run then): the base resolved
  later is SmallVectorBase<unsigned>, another instance, and `this->set_size`
  had no viable candidate (llvm MaterializationUtils.cpp) }
procedure CxsRebindUsing(cls, d: Integer);
var bl, i, bt, r, oc: Integer;
begin
  if (CtDTarget[d] < 0) or not (CtDKind[CtDTarget[d]] in [cdkFunc, cdkField, cdkVar]) then Exit;
  oc := CxsMemberScopeClass(CtDTarget[d]);
  if (oc < 0) or CxsDerivesFrom(cls, oc, 0) then Exit;
  bl := CtDBases[cls];
  for i := 0 to CtListLen(bl) - 1 do
  begin
    bt := CtUnqual(CtBType[CtListAt(bl, i)]);
    if not CxsIsClassT(bt) then Continue;
    r := CxtMemberDecl(CtTDecl[bt], CtDName[d]);
    if (r >= 0) and (CtDKind[r] = CtDKind[CtDTarget[d]]) then begin CtDTarget[d] := r; Exit; end;
  end;
end;

{ resolve the types of class cls's fields, bases and member functions }
procedure CxsPrepClass(cls: Integer);
var d, bl, i, save, sp, bk, bt: Integer; sc: Boolean;
begin
  if cls < 0 then Exit;
  if cls >= Length(CxsPrepped) then
  begin
    i := Length(CxsPrepped);
    SetLength(CxsPrepped, CtDN + CtDN div 2 + 1024);
    while i < Length(CxsPrepped) do begin CxsPrepped[i] := False; Inc(i); end;
  end;
  if CxsPrepped[cls] then Exit;
  { a class only declared so far, or whose body is still being parsed: an
    instantiation can reach it (cmMakefile.h's stack of
    unique_ptr<cmFunctionBlocker> prepared cmFunctionBlocker, whose
    signatures name cmMakefile, then cmGlobalGenerator, then cmake). Not
    marked prepared, or the members declared later are never resolved:
    class cmake was laid out with int placeholders, 0x120 bytes, not 0x8a8 }
  if ((CtDKind[cls] = cdkClass) or (CtDKind[cls] = cdkUnion)) and
     ((CtDFlags[cls] and (cdfDefined or cdfInstantiated)) = 0) then Exit;
  CxsPrepped[cls] := True;
  bl := CtDBases[cls];
  { a base names things from the class's enclosing scope
    (`struct __and_ : decltype(__detail::__and_fn<_Bn...>(0))`) }
  save := CxsScope;
  if CtDScope[cls] >= 0 then CxsScope := CtDScope[cls];
  CxtResolveInstanceBases(cls);   { an instance's decltype bases, under its arguments }
  { through locals: resolving a base can instantiate classes and grow
    CtBType, and FPC takes the element's address before the call when
    the index is a call, storing into the old array (an FPC-built
    compiler then kept llvm LoopInfo's base LoopInfoBase<...> a
    template-id: AttributorAttributes.cpp, getLoopsInPreorder no viable) }
  for i := 0 to CtListLen(bl) - 1 do begin
    bk := CtListAt(bl, i);
    bt := CxsResolveT(CtBType[bk]);
    CtBType[bk] := bt;
  end;
  CxsScope := save;
  if CtDInner[cls] < 0 then Exit;
  CxsScope := CtDInner[cls];
  { the fields held by value first: they are the layout, and a signature
    or pointer resolved before them can come back to this class's size
    (cmLinkItem (cmGeneratorTarget const *, ...) prepared cmGeneratorTarget,
    whose std::set<cmLinkItem> wanted sizeof (cmLinkItem) while its
    std::string Feature was still a template-id: the failed layout was
    memoized, and cmLinkImplItem's bool sat over the base's String) }
  d := CtSFirst[CtDInner[cls]];
  while d >= 0 do
  begin
    if (CtDKind[d] = cdkField) and (CtDType[d] >= 0) and
       not (CtTKind[CtDType[d]] in [ctkPtr, ctkLRef, ctkRRef, ctkMemPtr]) then
      CtDType[d] := CxsResolveT(CtDType[d]);
    d := CtDNextInScope[d];
  end;
  d := CtSFirst[CtDInner[cls]];
  while d >= 0 do
  begin
    if (CtDKind[d] = cdkField) or (CtDKind[d] = cdkVar) then
      CtDType[d] := CxsResolveT(CtDType[d])
    else if CtDKind[d] = cdkUsing then
      CxsRebindUsing(cls, d)
    else if CtDKind[d] = cdkFunc then begin
      { a member function's signature: CxtSigCtx (valarray's _Expr) }
      sc := CxtSigCtx; CxtSigCtx := True;
      sp := CxsSigPrepCls;
      if CxtCloningN > 0 then CxsSigPrepCls := cls else CxsSigPrepCls := -1;
      if CxtPrepN >= Length(CxtPrepTmpl) then SetLength(CxtPrepTmpl, CxtPrepN + 16);
      CxtPrepTmpl[CxtPrepN] := -1;
      if ((CtDFlags[cls] and cdfInstantiated) <> 0) and (CtDPattern[cls] >= 0) then CxtPrepTmpl[CxtPrepN] := CtDPattern[cls];
      Inc(CxtPrepN);
      CtDType[d] := CxsResolveT(CtDType[d]);
      Dec(CxtPrepN);
      CxsSigPrepCls := sp;
      CxtSigCtx := sc;
    end;
    d := CtDNextInScope[d];
  end;
  CxsScope := save;
end;

{ does a decltype operand still depend on a template parameter (a pattern's,
  not yet substituted)? A dependent qualifier, a dependent type operand or
  template argument, or a name declared as a template parameter }
{ the class a name's type qualifier names, if that qualifier resolves to
  one now (`decltype (l)::operator ()`, `L::operator ()` with `using L =
  decltype (l)` at block scope): tried as a probe, -1 when it does not }
function CxsConcreteQualClass(t: Integer): Integer;
var sp: Integer; sf: Boolean;
begin
  Result := -1;
  if (t < 0) or (CxtCtxN > 0) then Exit;
  sp := CxtProbe; sf := CxtProbeFailed;
  CxtProbe := CxtProbe + 1; CxtProbeFailed := False;
  t := CxsResolveTQuiet(t);
  if not CxtProbeFailed and (t >= 0) and (CtTKind[CtUnqual(t)] = ctkClass) and not CtIsDependent(t) then
    Result := CtTDecl[CtUnqual(t)];
  CxtProbe := sp; CxtProbeFailed := sf;
end;


{ is type t dependent, a decltype (under cv, pointers and references)
  judged by its operand: `using items = decltype (view ().items ());` is
  concrete, and so is `decltype (items ().begin ())` written after it.
  CtIsDependent calls every decltype dependent, CxsDecltypeOf declined the
  outer one, and json_view's items iterator stayed `decltype(...)`, no
  operator== for it (nlohmann unit-json_view, 7 units) }
function CxsDepType(t, depth: Integer): Boolean;
var u: Integer;
begin
  Result := False;
  if t < 0 then Exit;
  u := CtUnqual(t);
  while (u >= 0) and (CtTKind[u] in [ctkPtr, ctkLRef, ctkRRef]) do u := CtUnqual(CtTSub[u]);
  if (u >= 0) and (CtTKind[u] = ctkDecltype) and (Integer(CtTN[u]) >= 0) and (depth < 200) then
    Result := CxsNodeDependent(Integer(CtTN[u]), depth + 1)
  else Result := CtIsDependent(t);
end;

{ template arguments, a decltype type argument judged by its operand
  (std::declval<items_type> (), items_type a concrete decltype) }
function CxsArgsDep(l, depth: Integer): Boolean;
var i, a, one: Integer;
begin
  Result := False;
  if (l < 0) or not CxtArgsDependent(l) then Exit;
  for i := 0 to CtListLen(l) - 1 do
  begin
    a := CtListAt(l, i);
    if (a >= 0) and (CtAKind[a] = 1) then
    begin
      if CxsDepType(CtAType[a], depth) then begin Result := True; Exit; end;
    end else begin
      one := CtList(1);
      CtListSet(one, 0, a);
      if CxtArgsDependent(one) then begin Result := True; Exit; end;
    end;
  end;
end;

function CxsNodeDependent(n: Integer; depth: Integer): Boolean;
var k, d: Integer;
begin
  Result := False;
  if (n < 0) or (depth > 200) then Exit;
  if (CtNKind[n] = cnkName) and (CtNQual[n] = -2) then
  begin
    { a qualifier that is a decltype of something concrete is no
      dependence: decltype (&decltype (l)::operator ()) was left
      unanswered outside any template, so std::function's deduction
      guide (__function_guide_helper<decltype (&F::operator ())>) and
      every trait probing a lambda's call operator failed }
    if not ((CtNType2[n] >= 0) and (CxsConcreteQualClass(CtNType2[n]) >= 0)) then Result := True;
    if Result then Exit;
  end
  else if (CtNType2[n] >= 0) and CxsDepType(CtNType2[n], depth) then begin Result := True; Exit; end;
  if (CtNKind[n] = cnkCast) and (CtNType[n] >= 0) and CxsDepType(CtNType[n], depth) then begin Result := True; Exit; end;
  if (CtNTArgs[n] >= 0) and CxsArgsDep(CtNTArgs[n], depth) then begin Result := True; Exit; end;
  if CtNKind[n] = cnkName then
  begin
    d := CpLookup(CtNStr[n]);
    if (CtNQual[n] < 0) and (d >= 0) and
       ((CtDKind[d] = cdkTValueParm) or (CtDKind[d] = cdkTTypeParm)) then
    begin
      Result := True;
      Exit;
    end;
    { a parameter or variable of a dependent type, seen from where sema
      resolves (a trailing return type's `decltype(node->x)` with
      node_type node in a class template) }
    if (CtNQual[n] < 0) and (CxsScope >= 0) then
    begin
      d := CpLookupFrom(CxsScope, CtNStr[n]);
      if (d >= 0) and ((CtDKind[d] = cdkParam) or (CtDKind[d] = cdkVar)) and
         (CtDType[d] >= 0) and CxsDepType(CtDType[d], depth) then
      begin
        Result := True;
        Exit;
      end;
    end;
  end;
  if CxsNodeDependent(CtNA[n], depth + 1) or CxsNodeDependent(CtNB[n], depth + 1) or
     CxsNodeDependent(CtNC[n], depth + 1) then begin Result := True; Exit; end;
  k := CtNKid[n];
  while k >= 0 do
  begin
    if CxsNodeDependent(k, depth + 1) then begin Result := True; Exit; end;
    k := CtNNext[k];
  end;
end;

{ decltype(e) ([dcl.type.decltype]): an unparenthesized name or member
  access is its declared type; otherwise e's type, T& for an lvalue and T&&
  for an xvalue. -1 when e still depends on template parameters }
function CxsDecltypeOf(e: Integer): Integer;
var isId: Boolean; saveFn, saveThis: Integer;
begin
  Result := -1;
  if (e < 0) or CxsNodeDependent(e, 0) then Exit;
  isId := (CtNKind[e] = cnkName) or (CtNKind[e] = cnkMember);
  saveFn := CxsFn;
  saveThis := CxsThisCls;
  Inc(CxsUneval);
  CxsExpr(e);
  Dec(CxsUneval);
  CxsFn := saveFn;
  CxsThisCls := saveThis;
  if (CxtProbe > 0) and CxtProbeFailed then Exit;
  if isId and (CtNDecl[e] >= 0) and
     ((CtDKind[CtNDecl[e]] = cdkVar) or (CtDKind[CtNDecl[e]] = cdkParam) or
      (CtDKind[CtNDecl[e]] = cdkField)) then
    Result := CtDType[CtNDecl[e]]
  { a function named is its type, as a variable is ([dcl.type.decltype]
    /1.3): it was an lvalue reference to it, and `decltype (cmp) *` a
    pointer to a reference (llvm SplitModule.cpp's priority_queue<...,
    decltype (compareClusters) *> took no comparator) }
  else if isId and (CtNDecl[e] >= 0) and (CtDKind[CtNDecl[e]] = cdkFunc) and (CtNType[e] >= 0) and
          (CtTKind[CtUnqual(CtNType[e])] = ctkFunc) then
    Result := CtNType[e]
  else if CtNCat[e] = ccLvalue then Result := CtTyLRef(CtNType[e])
  else if CtNCat[e] = ccXvalue then Result := CtTyRRef(CtNType[e])
  else Result := CtNType[e];
  if CtIsTypeofOperand(e) then Result := CtNonRef(Result);
end;

{ CxtDecltypeOf: decltype(e) for e cloned into a body being instantiated,
  its names looked up from that body's scope, not the caller's }
{ does e (depth-bounded) name, unqualified, a local whose `auto` type is
  not deduced yet? }
function CxsNamesUndeducedAuto(e, depth: Integer): Boolean;
var d, k, t: Integer;
begin
  Result := False;
  if (e < 0) or (depth > 32) then Exit;
  if (CtNKind[e] = cnkName) and (CtNQual[e] < 0) then
  begin
    d := CtLookup(CxsScope, CtNStr[e]);
    { a local only: a namespace's or a class's `auto` variable is deduced on
      use (CxsDeduceAutoOnUse), which analysing the operand does. A header's
      `inline constexpr const auto &cpo = holder<F>::value`, named
      unqualified in a class template member's trailing decltype, was left
      undeduced, and the void_t probe around it always failed (a
      qualified ::ns::cpo was not looked at here, and worked) }
    if (d >= 0) and (CtDKind[d] = cdkVar) and (CtDType[d] >= 0) and (CtDScope[d] >= 0) and
       (CtSKind[CtDScope[d]] <> cskNamespace) and (CtSKind[CtDScope[d]] <> cskClass) then
    begin
      t := CtUnqual(CtNonRef(CtDType[d]));
      if (t >= 0) and (CtTKind[t] = ctkAuto) then begin Result := True; Exit; end;
    end;
  end;
  Result := CxsNamesUndeducedAuto(CtNA[e], depth + 1) or CxsNamesUndeducedAuto(CtNB[e], depth + 1) or
            CxsNamesUndeducedAuto(CtNC[e], depth + 1);
  k := CtNKid[e];
  while (k >= 0) and not Result do
  begin
    Result := CxsNamesUndeducedAuto(k, depth + 1);
    k := CtNNext[k];
  end;
end;

{ ...seen from scope (the parser's) }
function CxsNamesUndeducedAutoAt(e, scope: Integer): Boolean;
var ss: Integer;
begin
  ss := CxsScope;
  if scope >= 0 then CxsScope := scope;
  Result := CxsNamesUndeducedAuto(e, 0);
  CxsScope := ss;
end;

function CxsIsNonStaticMember(d: Integer): Boolean; forward;
function CxsDecltypeIn(e, scope: Integer): Integer;
var save, sCls, sCv, f, fs: Integer;
begin
  save := CxsScope; sCls := CxsThisCls; sCv := CxsThisCv;
  if scope >= 0 then CxsScope := scope;
  { written in a member function's parameter list (a trailing return
    type): `this` is that function's, with its cv. std::map's
    `find (const _Kt &) const -> decltype (_M_t._M_find_tr (__x))` took the
    non-const _M_find_tr (an iterator) and its body's const_iterator had
    no conversion: "no viable function for a call to _Rb_tree_iterator"
    (llvm VirtualFileSystem.cpp, a std::map with std::less<>) }
  { ...or in a block of its body (cmake's `using ParallelType = decltype
    (this->AutogenTarget.Parallel);`, resolved while parsing) }
  fs := scope;
  while (fs >= 0) and (CtSKind[fs] = cskBlock) do fs := CtSParent[fs];
  if (fs >= 0) and (CtSKind[fs] = cskFunc) then begin
    f := CtSOwner[fs];
    { a template's instance: scope is the clone of its parameters, owned by it
      (its CtDInner is the pattern's) }
    if (f >= 0) and (CtDKind[f] = cdkFunc) and CxsIsNonStaticMember(f) and
       (CtDType[f] >= 0) then begin
      CxsThisCls := CxsMemberScopeClass(f);
      { the pattern's member function, met in an instance's member
        signature while the instance is cloned: `this` is the instance's
        (fmt scan.h's decltype (range_.begin ()), CxiCloningInner) }
      if (CxsThisCls >= 0) and (CtDInner[CxsThisCls] >= 0) then
        CxsThisCls := CtSOwner[CxiCloningInner(CtDInner[CxsThisCls])];
      CxsThisCv := CtTCv[CtDType[f]];
    end;
  end;
  { a local `auto` the body declares is deduced when the body is analysed,
    after it is cloned: decltype(l) of `auto l = [] (int &) {}` came out
    as the undeduced auto (std::is_invocable_v<decltype (l), int &> was
    false in every template body, and variant's _M_reset found no
    __invoke_r). Left as a decltype, for the analysis to resolve. }
  if CxsNamesUndeducedAuto(e, 0) then Result := -1
  else Result := CxsDecltypeOf(e);
  CxsScope := save; CxsThisCls := sCls; CxsThisCv := sCv;
end;

{ t with every non-dependent class template specialization in it replaced
  by its class instance (CxtInstantiateClass) }
{ a template argument list with its type arguments resolved (a member
  type of a concrete class written Q::name<...>): the specialization is
  named, and mangled, with the types themselves
  (std::is_same_v<W<int>::v<1>, L<int>>; is_same_v<decltype (v = 2), V &>) }
{ a type argument sema may still resolve: decltype(e) or a dependent name,
  bare or under pointers, references and array bounds (`decltype (f) &`,
  `decltype (f) *`: both were left dependent in plain code, so
  `callx<decltype (l) &> (l)` found no viable callx and
  `Z<decltype (f) *>::n` was "a dependent name outside a template") }
var CxsResDepth: Integer = 0;

function CxsResolvableArg(t: Integer): Boolean;
var wrapped: Boolean; i, p: Integer;
begin
  wrapped := False;
  while (t >= 0) and ((CtTKind[t] = ctkPtr) or (CtTKind[t] = ctkLRef) or
                      (CtTKind[t] = ctkRRef) or (CtTKind[t] = ctkArray)) do
  begin
    t := CtTSub[t];
    wrapped := True;
  end;
  { a pointer or reference to a concrete template-id: Fn<int, V<int> *>
    kept V<int> as written, and in its _Function_handler std::forward<A>
    (a) took a V<int> * that was not the parameter's V<int> * (no viable
    forward at std_function.h:292, std::function<bool (std::string *)>
    in cmake's cmSystemTools) }
  if wrapped and (t >= 0) and (CtTKind[t] = ctkSpecial) and (CtTList[t] >= 0) then
  begin
    Result := True;
    Exit;
  end;
  { or a template-id over one, an alias's included: `same<B, ...>` with
    `using B = rr<decltype ((c))>` at namespace scope, rr an alias for
    typename rm<T>::type, kept B dependent ("a dependent name outside a
    template instantiation"; fmt's FMT_STRING, whose char_type is
    remove_cvref_t<decltype (s[0])>) }
  Result := (t >= 0) and ((CtTKind[t] = ctkDependent) or (CtTKind[t] = ctkDecltype) or
                          ((CtTKind[t] = ctkSpecial) and (CtTList[t] >= 0) and CxtDependent(t)));
  { a member pointer whose member type is a template-id: is_same<W<char>
    A::*, decltype (&A::w)> compared the written template-id with the
    instance and was false }
  if not Result and (t >= 0) and (CtTKind[t] = ctkMemPtr) then
    Result := (CtTSub[t] >= 0) and (CtTKind[CtTSub[t]] = ctkSpecial) or CxsResolvableArg(CtTSub[t]);
  { a function type whose return or parameter types are: the written
    filter_iterator<W, bool (*) (const std::pair<...> &)> kept the
    template-id inside the parameter, the one deduced from &filterSet had
    the instance, and the two filter_iterators were different types (llvm
    StructurizeCFG.cpp's make_filter_range: no viable iterator_range) }
  { ...also one level down, in a concrete template-id's type arguments:
    iterator_range<filter_iterator<W, bool (*) (const NodeRef &)>> }
  if not Result and (t >= 0) and (CtTKind[t] = ctkSpecial) and (CtTList[t] >= 0) and (CxsResDepth < 8) then
  begin
    Inc(CxsResDepth);
    i := 0;
    while not Result and (i < CtListLen(CtTList[t])) do
    begin
      p := CtListAt(CtTList[t], i);
      Result := (CtAKind[p] = 1) and (CtAType[p] >= 0) and (CtTKind[CtUnqual(CtAType[p])] <> ctkSpecial) and
                CxsResolvableArg(CtAType[p]);
      Inc(i);
    end;
    Dec(CxsResDepth);
  end;
  if not Result and (t >= 0) and (CtTKind[t] = ctkFunc) then
  begin
    Result := (CtTSub[t] >= 0) and
              (((CtTKind[CtUnqual(CtTSub[t])] = ctkSpecial) and (CtTList[CtUnqual(CtTSub[t])] >= 0)) or
               CxsResolvableArg(CtTSub[t]));
    i := 0;
    while not Result and (i < CtListLen(CtTList[t])) do
    begin
      p := CtListAt(CtTList[t], i);
      Result := (p >= 0) and
                (((CtTKind[CtUnqual(p)] = ctkSpecial) and (CtTList[CtUnqual(p)] >= 0)) or CxsResolvableArg(p));
      Inc(i);
    end;
  end;
end;

{ value argument a, `Q::m` with Q a type that resolves to a class whose m
  is a type: that type, as a type argument; -1 otherwise. The parser could
  not tell: Q was dependent while parsing, a decltype it could not
  resolve yet (`using S = decltype (s); is_same<S::char_type, wchar_t>`,
  s a lambda's result; fmt's FMT_STRING local class read through
  format_string_char<S>, xchar-test) }
function CxsQualTypeArg(a: Integer): Integer;
var e, q, cls, m: Integer;
begin
  Result := -1;
  if (a < 0) or (CtAKind[a] <> 2) or (CtADecl[a] >= 0) or (CtANode[a] < 0) then Exit;
  e := CtANode[a];
  if (CtNKind[e] <> cnkName) or (CtNQual[e] <> -2) or (CtNType2[e] < 0) or (CtNTArgs[e] >= 0) then Exit;
  q := CxsResolveT(CtNType2[e]);
  { a decltype the parser could not type (a lambda's call, its return
    type deduced from the body): typed here, in the scope it is used in }
  if (q >= 0) and (CtTKind[CtUnqual(q)] = ctkDecltype) and (CtTN[CtUnqual(q)] >= 0) and Assigned(CxtDecltypeOf) then
  begin
    { where it was written: `using T1 = decltype (f (1))` in namespace N,
      read from main, names N::f }
    cls := CpDecltypeScopeOf(CtTN[CtUnqual(q)]);
    if cls < 0 then cls := CxsScope;
    cls := CxtDecltypeOf(CtTN[CtUnqual(q)], cls);
    if cls >= 0 then q := CtNonRef(cls);
  end;
  if (q < 0) or CxtDependent(q) then Exit;
  cls := CxtClassOf(CtUnqual(q));
  if cls < 0 then Exit;
  m := CxtMemberDecl(cls, CtNStr[e]);
  if (m < 0) or not CpDeclIsType(m) then Exit;
  q := CxsResolveT(CtTyDependent(CtUnqual(q), CtNStr[e], -1));
  if (q < 0) or CxtDependent(q) or (CtTKind[CtUnqual(q)] = ctkDependent) then Exit;
  Result := CtArg(1, q, -1, -1, 0);
end;

{ type argument a, a decltype the parser could not type, typed in the
  current scope (CxtDecltypeOf); -1 when it is something else or stays
  dependent }
function CxsDecltypeTypeArg(a: Integer): Integer;
var t, r: Integer;
begin
  Result := -1;
  if (a < 0) or (CtAKind[a] <> 1) or (CtAType[a] < 0) or not Assigned(CxtDecltypeOf) then Exit;
  t := CtUnqual(CtAType[a]);
  if (CtTKind[t] <> ctkDecltype) or (CtTN[t] < 0) then Exit;
  { typed where it was written (row fmt_shapes_sizeof_sfinae_alias_tag_ns_
    decltype: N::T1 = decltype (f (1)) read from main had no f) }
  r := CpDecltypeScopeOf(CtTN[t]);
  if r < 0 then r := CxsScope;
  r := CxtDecltypeOf(CtTN[t], r);
  if (r < 0) or CxtDependent(r) or (CtTKind[CtUnqual(r)] = ctkDecltype) then Exit;
  Result := CtArg(1, CtTyCv(r, CtTCv[CtAType[a]] or CtTCv[r]), -1, -1, 0);
end;

function CxsResolveArgTypes(l: Integer): Integer;
var i, c, r: Integer;
begin
  Result := l;
  if l < 0 then Exit;
  for i := 0 to CtListLen(l) - 1 do
  begin
    c := CtListAt(l, i);
    r := CxsQualTypeArg(c);
    if r >= 0 then
    begin
      if Result = l then
      begin
        Result := CtList(CtListLen(l));
        for c := 0 to CtListLen(l) - 1 do CtListSet(Result, c, CtListAt(l, c));
      end;
      CtListSet(Result, i, r);
      Continue;
    end;
    if (CtAKind[c] = 1) and CxsResolvableArg(CtAType[c]) then
    begin
      r := CxsResolveT(CtAType[c]);
      if (r <> CtAType[c]) and not CxtDependent(r) then
      begin
        if Result = l then
        begin
          Result := CtList(CtListLen(l));
          for c := 0 to CtListLen(l) - 1 do CtListSet(Result, c, CtListAt(l, c));
          c := CtListAt(l, i);
        end;
        CtListSet(Result, i, CtArg(1, r, CtANode[c], CtADecl[c], CtAVal[c]));
      end;
    end;
  end;
end;

{ the names in l's value arguments resolved where the template-id is
  written: av<par, MAXP> (a namespace-scope const, gcc genrecog's
  auto_vec<parameter, MAX_PATTERN_PARAMS>) kept MAXP unresolved, the
  instance's N had no value and T m_data[N] no bound. Only an argument
  not yet analysed; a failure is left to the evaluation }
{ does expression e (through operands, depth-bounded) name something not
  yet resolved }
function CxsHasUnresolvedName(e, depth: Integer): Boolean;
var k: Integer;
begin
  Result := False;
  if (e < 0) or (depth > 32) then Exit;
  if CtNKind[e] = cnkName then begin Result := CtNDecl[e] < 0; Exit; end;
  Result := CxsHasUnresolvedName(CtNA[e], depth + 1) or CxsHasUnresolvedName(CtNB[e], depth + 1) or
            CxsHasUnresolvedName(CtNC[e], depth + 1);
  if Result then Exit;
  k := CtNKid[e];
  while (k >= 0) and not Result do begin
    Result := CxsHasUnresolvedName(k, depth + 1);
    k := CtNNext[k];
  end;
end;

procedure CxsResolveValueArgs(l: Integer);
var i, a, e, t, n, ss: Integer; pf: Boolean;
begin
  if (l < 0) or (CxsScope < 0) then Exit;
  for i := 0 to CtListLen(l) - 1 do
  begin
    a := CtListAt(l, i);
    { a member template named through a concrete specialization: the
      instance's (CxtMemberTmplArg) }
    if (a >= 0) and (CtAKind[a] = 3) and (CtAType[a] >= 0) then begin
      e := CxtMemberTmplArg(a);
      if e <> a then CtListSet(l, i, e);
      Continue;
    end;
    { ... and those of a template-id argument, through pointers and
      references (generic_wide_int<extended_tree<BIGP>>: the inner
      instance comes from a partial specialization's deduction, which
      read N as the unresolved name) }
    if (a >= 0) and (CtAKind[a] = 1) then
    begin
      t := CtAType[a];
      n := 0;
      while (t >= 0) and (n < 16) and (CtTKind[t] in [ctkPtr, ctkLRef, ctkRRef, ctkArray]) do
      begin
        t := CtTSub[t];
        Inc(n);
      end;
      if t >= 0 then t := CtUnqual(t);
      if (t >= 0) and (CtTKind[t] = ctkSpecial) and (CtTList[t] >= 0) then CxsResolveValueArgs(CtTList[t]);
      Continue;
    end;
    if (a < 0) or (CtAKind[a] <> 2) or (CtADecl[a] >= 0) then Continue;
    e := CtANode[a];
    if (e < 0) or (CtNType[e] >= 0) then Continue;
    if not CxsHasUnresolvedName(e, 0) then Continue;
    pf := CxtProbeFailed;
    ss := CxsScope;
    if (CtNKind[e] <> cnkCompound) and (CtNScope[e] >= 0) then CxsScope := CtNScope[e];
    Inc(CxtProbe);
    CxsExpr(e);
    Dec(CxtProbe);
    CxsScope := ss;
    CxtProbeFailed := pf;
  end;
end;

{ value arguments naming a member of the class template pattern the
  function being analysed is an instance member of (`read_key<&reader::
  get_key>` in reader<J>::run, `reader` its injected name): that
  instance's member. The pattern's get_key was called, its `string_t &`
  parameter still J's dependent member type (nlohmann binary_reader's
  read_object_key<&binary_reader::get_cbor_object_key>: "a cast to a
  scalar type needs a scalar operand" in the C stage) }
function CxsInstanceMemberArgs(l: Integer): Integer;
var i, a, d, e, m, cls, nl: Integer;
begin
  Result := l;
  cls := CxsThisCls;
  if (l < 0) or (cls < 0) or ((CtDFlags[cls] and cdfInstantiated) = 0) or (CtDInner[cls] < 0) then Exit;
  nl := -1;
  for i := 0 to CtListLen(l) - 1 do
  begin
    a := CtListAt(l, i);
    if (a < 0) or (CtAKind[a] <> 2) then Continue;
    d := CtADecl[a];
    if (d < 0) and (CtANode[a] >= 0) then begin
      e := CtANode[a];
      if (CtNKind[e] = cnkUnary) and (CtNOp[e] = '&') then e := CtNA[e];
      if (e >= 0) and (CtNKind[e] = cnkName) then d := CtNDecl[e];
    end;
    if (d < 0) or (CtDScope[d] < 0) or (CtSKind[CtDScope[d]] <> cskClass) or
       (CtDScope[d] = CtDInner[cls]) then Continue;
    m := CtSFirst[CtDInner[cls]];
    while (m >= 0) and (CtDPattern[m] <> d) do m := CtDNextInScope[m];
    if m < 0 then Continue;
    if nl < 0 then begin
      nl := CtList(CtListLen(l));
      for e := 0 to CtListLen(l) - 1 do CtListSet(nl, e, CtListAt(l, e));
    end;
    CtListSet(nl, i, CtArg(2, CtAType[a], CtANode[a], m, CtAVal[a]));
  end;
  if nl >= 0 then Result := nl;
end;

var
  { set by a CxsResolveT whose answer must not be memoized; seen by the
    calls enclosing it, which must not memoize theirs either }
  CxsResVolatile: Boolean = False;

{ t is a class type (cv-qualified or not) whose class is no template
  instance }
function CxsPlainClassType(t: Integer): Boolean;
var u: Integer;
begin
  Result := False;
  if t < 0 then Exit;
  u := CtUnqual(t);
  if CtTKind[u] <> ctkClass then Exit;
  if CtTDecl[u] < 0 then Exit;
  Result := (CtDFlags[CtTDecl[u]] and cdfInstantiated) = 0;
end;

function CxsResolveT(t: Integer): Integer;
var r, i, l, nl, c, nlI, pe, ao: Integer; ch, sf, af, noMemo, volOuter: Boolean; bv, bv2: Int64;
begin
  Result := t;
  if t < 0 then Exit;
  if t >= Length(CxsResMemo) then
  begin
    i := Length(CxsResMemo);
    SetLength(CxsResMemo, CtTN_ + CtTN_ div 2 + 1024);
    while i < Length(CxsResMemo) do begin CxsResMemo[i] := 0; Inc(i); end;
  end;
  if CxsResMemo[t] > 0 then begin Result := CxsResMemo[t] - 1; Exit; end;
  r := t;
  noMemo := False;
  volOuter := CxsResVolatile;
  CxsResVolatile := False;
  case CtTKind[t] of
    ctkSpecial:
    begin
      nl := CtTList[t];
      { a -1 list is a template's own injected name: dependent }
      if CtTList[t] >= 0 then
      begin
        { arguments first: `_Vector_base<int, A>::pointer` is a type once
          looked into }
        l := CtTList[t];
        nl := l;
        for i := 0 to CtListLen(l) - 1 do
        begin
          c := CtListAt(l, i);
          { a value argument that names a type (CxsQualTypeArg), or a type
            argument that is a decltype the parser could not type (S =
            decltype (s), s a lambda's result: fmt's FMT_STRING class read
            through format_string_char<S>) }
          pe := CxsQualTypeArg(c);
          if (pe < 0) and (CtAKind[c] = 1) then pe := CxsDecltypeTypeArg(c);
          if pe >= 0 then
          begin
            if nl = l then
            begin
              nl := CtList(CtListLen(l));
              for nlI := 0 to CtListLen(l) - 1 do CtListSet(nl, nlI, CtListAt(l, nlI));
            end;
            CtListSet(nl, i, pe);
            Continue;
          end;
          { also decltype(e) of a local: `W<decltype(f)>::value` (the
            std::function probe, through a lambda's type) }
          if (CtAKind[c] = 1) and CxsResolvableArg(CtAType[c]) and
             (CxsResolveT(CtAType[c]) <> CtAType[c]) then
          begin
            if nl = l then
            begin
              nl := CtList(CtListLen(l));
              for nlI := 0 to CtListLen(l) - 1 do CtListSet(nl, nlI, CtListAt(l, nlI));
            end;
            CtListSet(nl, i, CtArg(1, CxsResolveT(CtAType[c]), CtANode[c], CtADecl[c], CtAVal[c]));
          end;
        end;
        if nl <> l then r := CtTyCv(CtTySpecial(CtTDecl[t], nl), CtTCv[t]);
      end;
      if (CtTList[t] >= 0) and (nl <> CtTList[t]) then
        r := CxsResolveT(r)
      else if (CtTList[t] >= 0) and not CxtArgsDependent(CtTList[t]) and
              (CxtAliasOf(CtTDecl[t]) >= 0) then
      begin
        { an alias template's specialization is its substituted pattern
          (`__int_traits<unsigned long>` is __numeric_traits_integer<...>) }
        CxtWhy := '';
        af := CxtSubstFailed;
        CxtSubstFailed := False;
        { a member alias template of a class template's pattern, named as
          written in an instance's member (std::function's
          `_Handler<_Functor>` in its constructor template): its pattern
          names the class's own parameters (_Res (_ArgTypes...)), bound
          by the instance the function being analysed belongs to. With
          no binding pushed they stayed dependent, and
          `_My_handler::_M_not_empty_function` was "a dependent name
          outside a template instantiation" (cmake's cmArgumentParser
          lambdas). The answer depends on that function: not memoized }
        pe := 0;
        ao := -1;
        if (CtDScope[CtTDecl[t]] >= 0) and (CtSKind[CtDScope[CtTDecl[t]]] = cskClass) then
          ao := CtSOwner[CtDScope[CtTDecl[t]]];
        if (CxtCtxN = 0) and (ao >= 0) and ((CtDFlags[ao] and cdfInstantiated) = 0) and
           (CxsFn >= 0) and (CtDScope[CxsFn] >= 0) then
        begin
          pe := CxtPushEnclosing(CtDScope[CxsFn]);
          if pe > 0 then noMemo := True;
        end;
        r := CxtSubstType(t);
        while pe > 0 do begin CxtPopCtx; Dec(pe); end;
        { a substitution that failed (SFINAE in a defaulted alias parameter)
          gives an alias specialization back, with a fresh list: keep it
          rather than resolve it again, which would loop }
        if CxtSubstFailed or
           ((CtTKind[CtUnqual(r)] = ctkSpecial) and (CxtAliasOf(CtTDecl[CtUnqual(r)]) >= 0)) then
          r := t;
        CxtSubstFailed := af;
        if r <> t then r := CxsResolveT(r);
      end
      { a member signature of the class being prepared under a template
        instantiation, naming that class: left a template-id (CxsSigPrepCls)
        unless it has an instance already: TypeSize's operator ScalarTy
        names its CRTP base FixedOrScalableQuantity<TypeSize, uint64_t> }
      else if (CxsSigPrepCls >= 0) and (CtTList[t] >= 0) and CxsArgsNameClass(CtTList[t], CxsSigPrepCls) and
              (CxtFindInstance(CtTDecl[t], CtTList[t]) < 0) then
        noMemo := True
      else if (CtTList[t] >= 0) and not CxtArgsDependent(CtTList[t]) then
      begin
        CxtWhy := '';
        CxsResolveValueArgs(CtTList[t]);
        c := CxtInstantiateClass(CtTDecl[t], CtTList[t]);
        if c >= 0 then
        begin
          r := CtTyClass(c);
          if CtTCv[t] <> 0 then r := CtTyCv(r, CtTCv[t]);
          CxsPrepClass(c);
        end
        { no instance now (the class is still being instantiated: std::
          map<int, FS> while std::map<int, std::map<int, FS>> inside FS
          made its pair, llvm SampleProf.h): not memoized, so the next
          resolution finds it made }
        else noMemo := True;
      end;
    end;
    ctkClass:
      CxsPrepClass(CtTDecl[t]);
    ctkDependent:
    begin
      { Q::name the parser could not look into (`Vec<int>::iterator`):
        once Q is a class, the member type, itself resolved }
      { value arguments folded first: a literal is a node until then, and
        counted as dependent (`W<int>::v<1>`, libstdc++'s
        variant<...>::__to_type<1>) }
      nl := CtTList[t];
      if (nl >= 0) and not CxtArgsDependent(nl) then nl := nl
      else if nl >= 0 then begin
        sf := CxtSubstFailed;
        nl := CxtFoldedArgs(nl);
        CxtSubstFailed := sf;
      end;
      if (nl < 0) or not CxtArgsDependent(nl) then
      begin
        { the qualifier may itself be Q2::name, resolved first }
        c := CxsResolveT(CtTSub[t]);
        if CtTKind[c] = ctkClass then
        begin
          CxtWhy := '';
          sf := CxtSubstFailed;
          l := CxtMemberType(c, CtTName[t], nl, t);
          CxtSubstFailed := sf;
          if (l >= 0) and (l <> t) then
          begin
            l := CxsResolveT(l);
            if not CxtDependent(l) then
            begin
              r := l;
              if CtTCv[t] <> 0 then r := CtTyCv(r, CtTCv[t]);
            end;
          end;
        end;
      end;
      { not found in a concrete class, at any depth of the qualifier: the
        class may be mid-instantiation, its members not all made yet.
        nlohmann/json's internal_iterator<basic_json<...>>, made while
        basic_json<...> was, has `typename BasicJsonType::object_t::
        iterator object_iterator`: memoized unresolved, iter_impl's
        `m_it.object_iterator != ...->end ()` had no viable operator!=
        (a range-for over a json, and dump () of an object) }
      if r = t then
      begin
        c := CtTSub[t];
        i := 0;
        while (c >= 0) and (CtTKind[c] = ctkDependent) and (i < 16) do begin c := CtTSub[c]; Inc(i); end;
        if (c >= 0) and (CtTKind[c] = ctkClass) then noMemo := True;
      end;
    end;
    ctkDecltype:
      begin
        { the C emitter used to print these as int: `decltype((a)) r = a;`
          was a copy, not a reference }
        { in the scope it was written in, when that is a class (a member
          alias naming a base's member), a parameter list (a trailing
          return type naming the parameters) or a namespace (`namespace N
          { using T = decltype (g (1)); }` used from outside N: g was "not
          declared", fmt's detail::file_ref); else where it is used }
        l := CpDecltypeScopeOf(Integer(CtTN[t]));
        if (l >= 0) and ((CtSKind[l] = cskClass) or (CtSKind[l] = cskFunc) or (CtSKind[l] = cskNamespace)) then c := CxsDecltypeIn(Integer(CtTN[t]), l)
        else c := CxsDecltypeOf(Integer(CtTN[t]));
        if (c >= 0) and (c <> t) then
        begin
          r := CxsResolveT(c);
          if CtTCv[t] <> 0 then r := CtTyCv(r, CtTCv[t]);
        end;
      end;
    { a pointer or reference to a class that is not an instance: nothing
      to resolve, and its members are not wanted, so it is not prepared
      (an instance still is: code after it counts on its members cloned,
      llvm Recycler<T, sizeof (T)> in CodeGen/Analysis.cpp). Only while
      a class's members are cloned: a function body's `AAType *AAPtr`
      needs the class's bases for *AAPtr to convert to its base (llvm
      Attributor.h updateAA).
      PointerUnion<C *, Agg *> cloned inside Val's layout reached a
      signature naming Agg *, prepared Agg, and made its SmallVector<Val>
      field while sizeof (Val) was not known: N did not fold, the base
      SmallVectorBase<SmallVectorSizeType<T>> kept T (llvm Evaluator.h) }
    ctkPtr:
      if (CxtCloningN > 0) and CxsPlainClassType(CtTSub[t]) then r := t
      else begin
        r := CtTyPtr(CxsResolveT(CtTSub[t]));
        if CtTCv[t] <> 0 then r := CtTyCv(r, CtTCv[t]);
      end;
    ctkLRef: if (CxtCloningN > 0) and CxsPlainClassType(CtTSub[t]) then r := t else r := CtTyLRef(CxsResolveT(CtTSub[t]));
    ctkRRef: if (CxtCloningN > 0) and CxsPlainClassType(CtTSub[t]) then r := t else r := CtTyRRef(CxsResolveT(CtTSub[t]));
    { a member pointer's member type and class resolved as a pointer's
      target is: `W<char> A::*` as written stayed a template-id while
      decltype (&A::w) had the instance, and they were not the same type
      (cmake's cmArgumentParser Bind of a member of a template-id type) }
    ctkMemPtr:
      begin
        r := CtTyMemPtr(CxsResolveT(CtTSub[t]), CxsResolveT(CtTSub2[t]));
        if CtTCv[t] <> 0 then r := CtTyCv(r, CtTCv[t]);
      end;
    ctkArray:
      begin
        { a bound the parser left unfolded: node -2 - bound }
        bv := CtTN[t];
        if bv <= -2 then
        begin
          CxsExpr(Integer(-2 - bv));
          if CxeEval(Integer(-2 - bv), bv2) then bv := bv2;
        end;
        r := CtTyArray(CxsResolveT(CtTSub[t]), bv);
      end;
    ctkTrait:
      if CtTN[t] <= -2 then
      begin
        { vector_size (k / 2 * 2) of a constant k }
        i := Integer(-2 - CtTN[t]);
        CxsExpr(i);
        if CxeEval(i, bv2) then
          if (bv2 <= 0) or (bv2 > 65536) or ((bv2 and (bv2 - 1)) <> 0) then CxsError(i, 'a vector_size that is no power of two')
          else r := CtTyCv(CtTyVec(CxsResolveT(CtListAt(CtTList[t], 0)), Integer(bv2)), CtTCv[t]);
      end;
    ctkFunc:
      begin
        l := CtTList[t];
        nl := l;
        ch := False;
        for i := 0 to CtListLen(l) - 1 do
          if CxsResolveT(CtListAt(l, i)) <> CtListAt(l, i) then ch := True;
        if ch then
        begin
          nl := CtList(CtListLen(l));
          for i := 0 to CtListLen(l) - 1 do CtListSet(nl, i, CxsResolveT(CtListAt(l, i)));
        end;
        r := CxsResolveT(CtTSub[t]);
        if ch or (r <> CtTSub[t]) then r := CtTyFunc(r, nl, CtTFlags[t], CtTCv[t], CtTRefQ[t])
        else r := t;
      end;
  end;
  if t >= Length(CxsResMemo) then
  begin
    i := Length(CxsResMemo);
    SetLength(CxsResMemo, CtTN_ + CtTN_ div 2 + 1024);
    while i < Length(CxsResMemo) do begin CxsResMemo[i] := 0; Inc(i); end;
  end;
  { (in a member function's signature an instance may be left
    incomplete, CxtSigCtx: not the answer for a use) }
  if CxtSigCtx then noMemo := True;
  { an answer not memoized below (a member type of a class still being
    instantiated) is not memoized here either: `const typename
    object_t::key_type &`, iter_impl<basic_json<>>::key ()'s return
    type, was resolved while basic_json<> had no object_t yet (a
    decltype (declval<iter_impl>().key ()) instantiated early). The
    dependent member type was redone at each use, but the reference
    and function types around it kept the unresolved answer, and
    `const std::string &k = it.key ()` made a string through
    basic_string's string_view constructor (nlohmann/json items ()) }
  if CxsResVolatile then noMemo := True;
  CxsResVolatile := volOuter or noMemo;
  if not noMemo then CxsResMemo[t] := r + 1;
  Result := r;
end;

{ CxsResolveT with a failed substitution not reported: the parser's
  redeclaration match asks (CpConcreteMemberType) }
function CxsResolveTQuiet(t: Integer): Integer;
var sf: Boolean; why: AnsiString;
begin
  sf := CxtSubstFailed; why := CxtWhy;
  Result := CxsResolveT(t);
  CxtSubstFailed := sf; CxtWhy := why;
end;

{ ...with the names a decltype in t holds looked up from scope (the
  parser's, when it asks while parsing: CxsScope is sema's) }
function CxsResolveTQuietAt(t, scope: Integer): Integer;
var ss: Integer;
begin
  ss := CxsScope;
  if scope >= 0 then CxsScope := scope;
  Result := CxsResolveTQuiet(t);
  CxsScope := ss;
end;

{ the candidates' declared types, resolved before overload resolution }
procedure CxsPrepCands(l: Integer);
var i, d: Integer;
begin
  for i := 0 to CtListLen(l) - 1 do
  begin
    d := CtListAt(l, i);
    if (d >= 0) and (CtDKind[d] = cdkFunc) then CtDType[d] := CxsResolveT(CtDType[d]);
  end;
end;

{ the values of enum ed's enumerators: an initializer's value, else one
  more than the previous (first: 0), into CtDIVal }
var
  CxsEnumDone: array of Boolean;
  { the enum whose enumerator initializers sema is checking: inside its
    body an enumerator of it has the underlying type, not the enum's
    ([dcl.enum]/5), so `owner_all = owner_read | owner_write` is the
    built-in |, not a later operator| (perms, perms) }
  CxsEnumBody: Integer = -1;

procedure CxsEnumValues(ed: Integer);
var e, i, save, sBody: Integer; v, nv: Int64;
begin
  if ed < 0 then Exit;
  if ed >= Length(CxsEnumDone) then
  begin
    i := Length(CxsEnumDone);
    SetLength(CxsEnumDone, CtDN + CtDN div 2 + 1024);
    while i < Length(CxsEnumDone) do begin CxsEnumDone[i] := False; Inc(i); end;
  end;
  if CxsEnumDone[ed] then Exit;
  CxsEnumDone[ed] := True;
  v := -1;
  save := CxsScope;
  sBody := CxsEnumBody;
  CxsEnumBody := ed;
  for e := ed + 1 to CtDN - 1 do
    if (CtDKind[e] = cdkEnumerator) and (CtDTarget[e] = ed) then
    begin
      if CtDBody[e] >= 0 then
      begin
        CxsScope := CtDScope[e];
        CxsExpr(CtDBody[e]);
        CxeWhy := '';
        if CxeEval(CtDBody[e], nv) then v := nv
        else begin
          if not CxsNodeDependent(CtDBody[e], 0) and not CxeEnumInPattern(e) then
            CxsError(CtDBody[e], 'the value of enumerator `' + CtDName[e] + '` is not a constant pxx can evaluate: ' + CxeWhy);
          v := v + 1;
        end;
      end
      else
        v := v + 1;
      CtDIVal[e] := v;
    end;
  CxsScope := save;
  CxsEnumBody := sBody;
end;

procedure CxsSetFromDeclared(n, t: Integer);
begin
  t := CxsResolveT(t);
  if (t >= 0) and (CtTKind[t] = ctkLRef) then
  begin
    CtNType[n] := CtTSub[t];
    CtNCat[n] := ccLvalue;
  end
  else if (t >= 0) and (CtTKind[t] = ctkRRef) then
  begin
    CtNType[n] := CtTSub[t];
    if CtTKind[CtTSub[t]] = ctkFunc then CtNCat[n] := ccLvalue else CtNCat[n] := ccXvalue;
  end
  else
  begin
    CtNType[n] := t;
    CtNCat[n] := ccPrvalue;
  end;
end;

{ ---------------------------------------------------------------- lookup }

{ a local declared after the use is not visible yet }
function CxsVisible(d, tok: Integer): Boolean;
var sk: Integer;
begin
  Result := True;
  if (CtDScope[d] < 0) or (tok < 0) then Exit;
  sk := CtSKind[CtDScope[d]];
  { a function body's own locals sit in its function scope, beside the
    parameters (which come before any use): `int a = g (); int g = 3;`
    called the local int, and llvm Archive.cpp's `isThin ()` before
    `bool isThin = ...` was "the called expression is not a function" }
  if ((sk = cskBlock) or (sk = cskFunc)) and (CtDKind[d] <> cdkFunc) and (CtDTok[d] >= 0) then
    Result := CtDTok[d] <= tok;
end;

function CxsVisibleNs(d, tok: Integer): Boolean; forward;

{ is any declaration of name on d's chain visible at tok? Then the chain
  stands as found: the overload set is d's (a function declared before
  the use and defined after it is two decls of one entity, and the
  definition must stay a candidate: nlohmann's concat_length) }
function CxsAnyVisibleNs(d: Integer; const name: AnsiString; tok: Integer): Boolean;
var k: Integer;
begin
  Result := False;
  k := 0;
  while (d >= 0) and (k < 100000) do
  begin
    if (CtDName[d] = name) and CxsVisibleNs(d, tok) then begin Result := True; Exit; end;
    d := CtDShadow[d];
    Inc(k);
  end;
end;

{ name in namespace scope s where some declaration of it is visible at
  tok: its own chain, then through its using-directives (an unnamed
  namespace's included), skipping a chain declared wholly after tok }
function CxsLookupNsVisible(s: Integer; const name: AnsiString; tok, depth: Integer): Integer;
var d, u, inner: Integer;
begin
  Result := -1;
  if (s < 0) or (depth > 16) then Exit;
  d := CtLookupHere(s, name);
  if CxsAnyVisibleNs(d, name, tok) then begin Result := d; Exit; end;
  u := CtSUsing[s];
  while u >= 0 do
  begin
    inner := CpInnerOf(CtDTarget[u]);
    if inner >= 0 then
    begin
      d := CxsLookupNsVisible(inner, name, tok, depth + 1);
      if d >= 0 then begin Result := d; Exit; end;
    end;
    u := CtDPrev[u];
  end;
end;

{ a function (or function template) of a namespace declared after token
  tok is not visible there. Instances, and decls with no position, are }
function CxsVisibleNs(d, tok: Integer): Boolean;
var f, k: Integer;
begin
  Result := True;
  if (tok < 0) or (CtDTok[d] < 0) or (CtDScope[d] < 0) or (CtSKind[CtDScope[d]] <> cskNamespace) then Exit;
  if (CtDFlags[d] and cdfInstantiated) <> 0 then Exit;
  f := d;
  if (CtDKind[f] = cdkTemplate) and (CtDPattern[f] >= 0) then f := CtDPattern[f];
  if CtDKind[f] <> cdkFunc then Exit;
  Result := CtDTok[d] <= tok;
  { a definition after the use of a function declared before it: the one
    entity, visible (nlohmann's concat_length, declared, then defined
    after the overloads that call it) }
  k := 0;
  while not Result and (k < 64) do
  begin
    if (CtDPrev[d] >= 0) and (CtDPrev[d] <> d) then d := CtDPrev[d]
    else if (CtDPrev[f] >= 0) and (CtDPrev[f] <> f) then begin f := CtDPrev[f]; d := f; end
    else Break;
    if (CtDKind[d] = cdkTemplate) and (CtDPattern[d] >= 0) then f := CtDPattern[d] else f := d;
    Result := (CtDTok[d] >= 0) and (CtDTok[d] <= tok);
    Inc(k);
  end;
end;

function CxsLookupFrom(scope: Integer; const name: AnsiString; tok: Integer): Integer;
var s, d, e, steps, alt, viaDir: Integer;
begin
  Result := -1;
  s := scope;
  steps := 0;
  alt := -1;
  viaDir := -1;
  while s >= 0 do
  begin
    Inc(steps);
    if steps > 100000 then CpError('internal: a scope is its own ancestor');
    { a block's using-directive names are found as if declared in an
      enclosing namespace ([namespace.udir]/2): after the class's members
      (CpLookupFrom's note) }
    if (viaDir >= 0) and (CtSKind[s] = cskNamespace) then begin Result := viaDir; Exit; end;
    if (CtSKind[s] = cskBlock) or (CtSKind[s] = cskFunc) then
    begin
      d := CtLookupHere(s, name);
      while (d >= 0) and not CxsVisible(d, tok) do d := CtDShadow[d];
      if (d < 0) and (viaDir < 0) then viaDir := CpLookupUsing(s, name, 0);
    end
    else
    begin
      d := CpLookupIn(s, name);
      { a namespace's function declared after the use is not visible
        there ([basic.lookup.unqual]): an earlier overload of it is, or
        the scopes around are searched. HashingTest's TestBody, in an
        unnamed namespace, saw that namespace's later `hash_value
        (HashableDummy)` alone, and hash_value (42) had no viable
        function }
      if (d >= 0) and (CtSKind[s] = cskNamespace) and not CxsAnyVisibleNs(d, name, tok) then
        d := CxsLookupNsVisible(s, name, tok, 0);
    end;
    { a function template's own pattern, in its template-parameter scope,
      is not a name that hides: the name finds the template, with its
      overloads, in the scope around (nlohmann's `input_adapter (T
      (&)[N]) -> decltype (input_adapter (array, array + N))` found only
      itself, failed to substitute, and json::parse ("...") took the
      pointer overload) }
    if (d >= 0) and (CtDKind[d] = cdkFunc) and (CtSKind[s] = cskTemplate) and (CtSOwner[s] >= 0) and
       (CtDPattern[CtSOwner[s]] = d) then d := -1;
    { nor is an explicit specialization, in its `template <>` scope: a
      specialization is never found by name, its template is (fmt's
      `template <> write_big (..., float value, ...)` returns `write_big
      (out, n, double (value), ...)`, which saw the float one alone: "no
      viable function") }
    if (d >= 0) and (CtDKind[d] = cdkFunc) and (CtSKind[s] = cskTemplate) and (CtDPattern[d] >= 0) and
       (CtDKind[CtDPattern[d]] = cdkTemplate) then d := -1;
    { a variable or function hides a class or enum of the same name in the
      same scope, whichever was declared first (gcc tree-core.h's
      builtin_info array, and tree-loop-distribution.cc's later struct
      builtin_info) }
    if (d >= 0) and (CtDKind[d] in [cdkClass, cdkUnion, cdkEnum]) then
    begin
      e := CtDShadow[d];
      while (e >= 0) and not ((CtDKind[e] = cdkVar) or (CtDKind[e] = cdkFunc) or
            ((CtDKind[e] = cdkTemplate) and (CtDPattern[e] >= 0) and (CtDKind[CtDPattern[e]] = cdkFunc))) do
        e := CtDShadow[e];
      if (e >= 0) and (CtDScope[e] = CtDScope[d]) then d := e;
    end;
    if d >= 0 then begin Result := d; Exit; end;
    { an out-of-line definition's lexical scope: searched after its own chain }
    if (alt < 0) and (s < Length(CpAltOf)) and (CpAltOf[s] >= 0) then alt := CpAltOf[s];
    s := CtSParent[s];
  end;
  if viaDir >= 0 then Result := viaDir
  else if alt >= 0 then Result := CxsLookupFrom(alt, name, tok);
end;

{ follow using-declarations and namespace aliases }
function CxsTarget(d: Integer): Integer;
var steps, c: Integer;
begin
  steps := 0;
  { `using bf<0, int>::f;` in a class that is no template: the parser
    leaves the qualifier a template-id (a dependent-looking using); once
    the qualifier is no longer dependent, its member }
  if (d >= 0) and (CtDKind[d] = cdkUsing) and (CtDType[d] >= 0) and
     (CtTKind[CtDType[d]] = ctkDependent) and (CtTSub[CtDType[d]] >= 0) and not CxtDependent(CtTSub[CtDType[d]]) then begin
    c := CxtClassOf(CxtSubstType(CtTSub[CtDType[d]]));
    if c >= 0 then begin
      CxsPrepClass(c);
      c := CxtMemberDecl(c, CtDName[d]);
      if c >= 0 then CtDTarget[d] := c;
    end;
    { resolved once }
    CtDType[d] := -1;
  end;
  while (d >= 0) and ((CtDKind[d] = cdkUsing) or (CtDKind[d] = cdkNsAlias)) and (CtDTarget[d] >= 0) and (steps < 64) do
  begin
    d := CtDTarget[d];
    Inc(steps);
  end;
  Result := d;
end;

{ the function a function template d templates, or -1. A member template
  of a class template instance is a clone whose pattern is the template's
  member template, whose pattern is the function. }
function CxsTmplFunc(d: Integer): Integer;
begin
  Result := -1;
  if (d < 0) or (CtDKind[d] <> cdkTemplate) or (CtDPattern[d] < 0) then Exit;
  d := CtDPattern[d];
  if (CtDKind[d] = cdkTemplate) and (CtDPattern[d] >= 0) then d := CtDPattern[d];
  if CtDKind[d] = cdkFunc then Result := d;
end;

function CxsIsFuncLike(d: Integer): Boolean;
begin
  d := CxsTarget(d);
  Result := (d >= 0) and ((CtDKind[d] = cdkFunc) or (CxsTmplFunc(d) >= 0));
end;

{ the target t of class-scope using-declaration e, moved from a class
  template's pattern to the instance among e's class's bases: `using
  TrailingObjects::getTrailingObjects;` names the base through its
  injected class name, which resolved to the primary template, so the
  overloads were the pattern's dependent ones and llvm
  TrailingObjectsTest's `getTrailingObjects ()` had no viable function }
function CxsUsingInstTarget(e, t: Integer): Integer;
var cls, pat, bl, i, b, hit: Integer;
begin
  Result := t;
  if (t < 0) or (CtDScope[e] < 0) or (CtDScope[t] < 0) then Exit;
  if (CtSKind[CtDScope[e]] <> cskClass) or (CtSKind[CtDScope[t]] <> cskClass) then Exit;
  cls := CtSOwner[CtDScope[e]];
  pat := CtSOwner[CtDScope[t]];
  if (cls < 0) or (pat < 0) or (cls = pat) then Exit;
  { only one base may be an instance of the pattern: with several
    (variant's _Build_FUNs, a base _Build_FUN<I, T, Ti> per alternative and
    `using _Build_FUN<...>::_S_fun...;`) the using does not say which, and
    taking the first collapsed the overload set to one _S_fun: `Owner =
    OB {}` had no viable operator= }
  hit := -1;
  bl := CtDBases[cls];
  for i := 0 to CtListLen(bl) - 1 do
  begin
    b := CtUnqual(CtBType[CtListAt(bl, i)]);
    if (b < 0) or not CxsIsClassT(b) then Continue;
    b := CtTDecl[b];
    if (b = pat) or not CxtIsInstanceOf(b, pat) then Continue;
    if hit >= 0 then Exit;
    hit := b;
  end;
  if hit < 0 then Exit;
  CxsPrepClass(hit);
  b := CxtMemberDecl(hit, CtDName[e]);
  if b >= 0 then Result := b;
end;

{ every function or function template named like d in d's scope (and,
  through using-declarations, elsewhere): the overload set }
function CxsOverloadSet(d: Integer): Integer;
var items, hs: array of Integer; c, sc: Integer; negSeen: Boolean;

  { has x been added already: a hash set of the items, local to this
    call. The list was scanned per candidate, CxsTarget resolved again
    for every entry: an operator's set in a namespace full of friend
    copies (json's operator== per json_pointer and basic_json instance)
    cost that squared, minutes for json's unit-json_pointer.cpp }
  function Seen(x: Integer): Boolean;
  var h, cap, k: Integer; o: array of Integer;
  begin
    if x < 0 then
    begin
      Result := negSeen;
      negSeen := True;
      Exit;
    end;
    if (c + 1) * 2 > Length(hs) then
    begin
      o := hs;
      cap := Length(hs) * 2;
      if cap < 64 then cap := 64;
      SetLength(hs, cap);
      for k := 0 to cap - 1 do hs[k] := -1;
      for k := 0 to Length(o) - 1 do
        if o[k] >= 0 then
        begin
          h := (o[k] xor (o[k] shr 9)) and (cap - 1);
          while hs[h] >= 0 do h := (h + 1) and (cap - 1);
          hs[h] := o[k];
        end;
    end;
    cap := Length(hs);
    h := (x xor (x shr 9)) and (cap - 1);
    while (hs[h] >= 0) and (hs[h] <> x) do h := (h + 1) and (cap - 1);
    Result := hs[h] = x;
    if not Result then hs[h] := x;
  end;

  procedure AddChain0(e, depth: Integer);
  var t, x: Integer;
  begin
    while e >= 0 do
    begin
      { a using-declaration brings in every overload its target names
        ([namespace.udecl]/1), and the earlier usings of the same name
        stay (using B0::f; using B1::f;, variant's _Build_FUNs). Its
        target's chain is walked the same way: a using found there (a
        base's own `using PT::get;`, llvm TrailingObjectsImpl's recursion
        through getTrailingObjectsImpl) brings its overloads in too,
        the const and the non-const one alike }
      if (CtDKind[e] = cdkUsing) and ((CtDTarget[e] >= 0) or (CtDType[e] >= 0)) then
      begin
        { CxsTarget first: it resolves a using whose qualifier was a
          dependent-looking template-id (`using __base_type::operator=;`
          in std::atomic<int>) }
        t := CxsTarget(e);
        if CtDTarget[e] >= 0 then t := CtDTarget[e];
        while (t >= 0) and (CtDKind[t] = cdkNsAlias) and (CtDTarget[t] >= 0) do t := CtDTarget[t];
        t := CxsUsingInstTarget(e, t);
        if (depth < 32) and (t >= 0) and (t <> e) then AddChain0(t, depth + 1);
      end
      else if CxsIsFuncLike(e) then
      begin
        x := CxsTarget(e);
        if ((CtDFlagsOf(x) and cdfGuide) = 0) and not CxtIsPatternFriend(x) and not Seen(x) then
        begin
          if c >= Length(items) then SetLength(items, c * 2);
          items[c] := x;
          Inc(c);
        end;
      end;
      { a using's target's chain is walked by the call above only once: the
        shadows after the target itself are its scope's overloads }
      e := CtDShadow[e];
    end;
  end;

  procedure AddChain(e: Integer);
  begin
    AddChain0(e, 0);
  end;

  { the members named like d of namespace scope s and of the inline
    namespaces in it, at any depth }
  procedure AddInline(s, depth: Integer);
  var f, u, inner: Integer;
  begin
    if (s < 0) or (depth > 8) then Exit;
    if depth > 0 then begin
      f := CtLookupHere(s, CtDName[d]);
      if (f >= 0) and (f <> d) then AddChain(f);
    end;
    u := CtSUsing[s];
    while u >= 0 do
    begin
      if (CtDTarget[u] >= 0) and ((CtDFlags[CtDTarget[u]] and cdfInline) <> 0) then begin
        inner := CpInnerOf(CtDTarget[u]);
        if (inner >= 0) and (inner <> s) and (CtSParent[inner] = s) then AddInline(inner, depth + 1);
      end;
      u := CtDPrev[u];
    end;
  end;

begin
  c := 0;
  negSeen := False;
  SetLength(items, 8);
  AddChain(d);
  { [namespace.def]/7: an inline namespace's members are members of the
    enclosing namespace too, so one overload set. std::rotate found
    pstl's rotate (ExecutionPolicy&&, ...) in std and never the
    three-iterator one in std::_V2: std::stable_sort and every rotate
    call had no viable function }
  if (d >= 0) and (CtDName[d] <> '') then begin
    sc := CtDScope[d];
    if (sc >= 0) and (CtSKind[sc] = cskNamespace) then begin
      while (CtSOwner[sc] >= 0) and ((CtDFlags[CtSOwner[sc]] and cdfInline) <> 0) and
            (CtSParent[sc] >= 0) and (CtSKind[CtSParent[sc]] = cskNamespace) do
      begin
        sc := CtSParent[sc];
        AddChain(CtLookupHere(sc, CtDName[d]));
      end;
      AddInline(sc, 0);
    end;
  end;
  Result := CtListFrom(items, c);
end;

{ the class whose member function body is being analysed, from the scope chain }
function CxsClassOfScope(s: Integer): Integer;
begin
  Result := -1;
  while s >= 0 do
  begin
    if CtSKind[s] = cskClass then begin Result := CtSOwner[s]; Exit; end;
    s := CtSParent[s];
  end;
end;

function CxsMemberScopeClass(d: Integer): Integer;
var s: Integer;
begin
  Result := -1;
  s := CtDScope[d];
  while (s >= 0) and (CtSKind[s] = cskTemplate) do s := CtSParent[s];
  if (s >= 0) and (CtSKind[s] = cskClass) then Result := CtSOwner[s];
end;

function CxsIsNonStaticMember(d: Integer): Boolean;
begin
  Result := (CxsMemberScopeClass(d) >= 0) and ((CtDFlags[d] and cdfStatic) = 0) and
            ((CtDKind[d] = cdkField) or (CtDKind[d] = cdkFunc));
end;

{ is cls derived from (or equal to) base? }
function CxsDerivesFrom(cls, base: Integer; depth: Integer): Boolean;
var bl, i, bt: Integer;
begin
  Result := cls = base;
  if Result or (cls < 0) or (depth > CXX_CLASS_DEPTH) then Exit;
  bl := CtDBases[cls];
  { a base still a template-id resolved, as CxoIsBaseOf does }
  for i := 0 to CtListLen(bl) - 1 do
  begin
    bt := CxtBaseClassOf(CtListAt(bl, i));
    if (bt >= 0) and CxsDerivesFrom(bt, base, depth + 1) then
    begin
      Result := True;
      Exit;
    end;
  end;
end;

{ does class cls declare neither a copy nor a move assignment (its own,
  not a template)? }
function CxsNoCopyMoveAssign(cls: Integer): Boolean;
var declared: array[0..7] of Boolean;
begin
  CxrDeclared(cls, declared);
  Result := not declared[4] and not declared[5];
end;

{ ---------------------------------------------------------------- this }

function CxsThisNode(tok: Integer): Integer;
begin
  { an implicit member access in a lambda body: the enclosing object's }
  if CxsInClosure then begin Result := CxsLambdaOuterThis(tok); Exit; end;
  if CxsThisCls < 0 then
  begin
    CpP := tok;
    CpError('a non-static member used outside a member function');
  end;
  Result := CtNode(cnkThis, tok);
  CtNType[Result] := CtTyPtr(CtTyCv(CtTyClass(CxsThisCls), CxsThisCv));
  CtNCat[Result] := ccPrvalue;
  CxsSetDone(Result);
end;

{ *this as an lvalue }
function CxsThisObj(tok: Integer): Integer;
var t: Integer;
begin
  t := CxsThisNode(tok);
  Result := CtNode(cnkUnary, tok);
  CtNOp[Result] := '*';
  CtNA[Result] := t;
  CtNType[Result] := CtTSub[CtNType[t]];
  CtNCat[Result] := ccLvalue;
  CxsSetDone(Result);
end;

{ a member access node on an analysed object (always `.`, never `->`) }
procedure CxsMakeMember(n, obj, d: Integer);
var ft, cv, u, af, m: Integer;
begin
  { a member of an anonymous union: through the union's unnamed field
    (`s.buf` is `s.__anon_7.buf`; nested ones recurse) }
  if (CtDKind[d] = cdkField) and (CtDScope[d] >= 0) then
  begin
    u := CtSOwner[CtDScope[d]];
    af := CpAnonMemberField(u);
    if af >= 0 then
    begin
      m := CtNode(cnkMember, CtNTok[n]);
      CxsMakeMember(m, obj, af);
      obj := m;
    end;
  end;
  CtNKind[n] := cnkMember;
  CtNA[n] := obj;
  CtNIVal[n] := 0;
  CtNDecl[n] := d;
  CtNQual[n] := -1;
  CtNStr[n] := CtDName[d];
  if CtDKind[d] = cdkField then
  begin
    { a specialization in the field's type instantiated, as a variable's is
      when its name is used: a header struct's field sema had not analysed
      (gcc gimple-ssa.h `hash_map<tree, tree> *decls_to_pointers`) stayed
      the raw template-id, and emit-rtl.cc's `->get` on it found no class }
    CtDType[d] := CxsResolveT(CtDType[d]);
    ft := CtDType[d];
    if CtIsRef(ft) then
    begin
      CtNType[n] := CtTSub[ft];
      CtNCat[n] := ccLvalue;
    end
    else
    begin
      cv := CtTCv[CtNType[obj]];
      if (CtDFlags[d] and cdfMutable) <> 0 then cv := cv and not CtCvConst;
      CtNType[n] := CtTyCv(ft, CtTCv[ft] or cv);
      if CtNCat[obj] = ccPrvalue then CtNCat[n] := ccXvalue else CtNCat[n] := CtNCat[obj];
    end;
  end
  else
  begin
    CtNType[n] := CtDType[d];
    CtNCat[n] := ccLvalue;
  end;
end;

{ ---------------------------------------------------------------- names }


{ is the function being analysed a lambda's operator()? }
function CxsInClosure: Boolean;
var c: Integer;
begin
  Result := False;
  if CxsFn < 0 then Exit;
  c := CxsMemberScopeClass(CxsFn);
  Result := (c >= 0) and ((CtDFlags[c] and cdfClosure) <> 0);
end;

{ a variable or parameter of a function enclosing the lambda being analysed:
  block-scoped, and outside the operator()'s own scopes }
function CxsOuterLocal(d: Integer): Boolean;
var s, own: Integer;
begin
  Result := False;
  if (CxsFn < 0) or (CtDInner[CxsFn] < 0) then Exit;
  if (CtDFlags[d] and (cdfStatic or cdfExtern)) <> 0 then Exit;
  s := CtDScope[d];
  if (s < 0) or not ((CtSKind[s] = cskBlock) or (CtSKind[s] = cskFunc)) then Exit;
  own := CtDInner[CxsFn];
  while s >= 0 do
  begin
    if s = own then Exit;
    s := CtSParent[s];
  end;
  { an outer local's scope encloses the lambda's: a function template's
    parameter cloned for its trailing return type (decltype(__cont.begin())
    met while deducing std::begin(v) in a lambda body) is in a scope of its
    own, and is no capture }
  s := CtSParent[own];
  while s >= 0 do
  begin
    if s = CtDScope[d] then begin Result := True; Exit; end;
    s := CtSParent[s];
  end;
end;

{ the scope of a base (direct or not) of class c named nm, an instance of
  that name other than the pattern pat itself; -1 if none }
function CxsBaseNamedScope(c: Integer; const nm: AnsiString; pat, depth: Integer): Integer;
var i, b: Integer;
begin
  Result := -1;
  if (c < 0) or (depth > 16) then Exit;
  CxsPrepClass(c);
  for i := 0 to CtListLen(CtDBases[c]) - 1 do
  begin
    b := CxsClassOf(CtUnqual(CxsResolveTQuiet(CtBType[CtListAt(CtDBases[c], i)])));
    if b < 0 then Continue;
    if (CtDName[b] = nm) and (b <> pat) and (CtDInner[b] >= 0) then begin Result := CtDInner[b]; Exit; end;
  end;
  for i := 0 to CtListLen(CtDBases[c]) - 1 do
  begin
    b := CxsClassOf(CtUnqual(CxsResolveTQuiet(CtBType[CtListAt(CtDBases[c], i)])));
    if b < 0 then Continue;
    Result := CxsBaseNamedScope(b, nm, pat, depth + 1);
    if Result >= 0 then Exit;
  end;
end;

{ q, a class scope in the pattern of instance class inst (the pattern's
  own, or a class nested in it): the instance's corresponding scope, -1 if
  q is neither }
function CxsInstanceScope(q, inst: Integer): Integer;
var names: array of AnsiString; cnt, s, i, x: Integer;
begin
  Result := -1;
  cnt := 0;
  SetLength(names, 8);
  s := q;
  { a scoped enum nested in the pattern maps to the instance's enum too
    (X<int>::Values::One) }
  while (s >= 0) and ((CtSKind[s] = cskClass) or (CtSKind[s] = cskEnum)) and (CtSOwner[s] >= 0) do
  begin
    { the pattern, or the instance itself: a qualifier the parser
      already took into the instance (`R<int>::Cap` with R's later
      parameter defaulted, llvm's ArrayRecycler<T, Align = alignof (T)>::
      Capacity::get) maps to itself. Walked past the instance it found no
      class and fell back to the instance's own scope: get not declared }
    if CtDName[CtSOwner[s]] = CtDName[inst] then Break;
    if cnt >= Length(names) then SetLength(names, cnt * 2);
    names[cnt] := CtDName[CtSOwner[s]];
    Inc(cnt);
    s := CtSParent[s];
  end;
  if (s < 0) or (CtSKind[s] <> cskClass) or (CtSOwner[s] < 0) then Exit;
  Result := CtDInner[inst];
  for i := cnt - 1 downto 0 do
  begin
    if Result < 0 then Exit;
    x := CtLookupHere(Result, names[i]);
    while (x >= 0) and not ((CtDKind[x] = cdkClass) or (CtDKind[x] = cdkUnion) or (CtDKind[x] = cdkEnum)) do x := CtDShadow[x];
    if x < 0 then begin Result := -1; Exit; end;
    Result := CtDInner[x];
  end;
end;

{ an unqualified function name's overload set, plus the same-named
  functions of the namespaces that using-directives between the use and
  the scope where lookup found the name nominate: with `using namespace
  std;` at file scope, `remove (b, e, v)` sees std::remove beside stdio's
  ::remove ([namespace.udir]/2; ninja's manifest_parser.cc) }
function CxsWithUsingOverloads(base, d0: Integer; const name: AnsiString): Integer;
var fs, sc, u, inner, e, i, j, c, m: Integer; items: array of Integer; add: Integer; dup: Boolean;
begin
  Result := base;
  { the scope lookup found the name in: a using-declaration's own scope,
    not its target's. llvm ADL.h's `using std::begin;` in adl_detail with
    `using namespace yaml;` at file scope (YAMLParser.cpp): std is no
    ancestor of the use, so the walk ran to the file scope and added
    yaml::begin, and append_range's adl_begin found begin ambiguous }
  fs := CtDScope[d0];
  if (fs < 0) or (CtSKind[fs] = cskClass) then Exit;
  c := CtListLen(base);
  SetLength(items, c + 8);
  for i := 0 to c - 1 do items[i] := CtListAt(base, i);
  m := c;
  sc := CxsScope;
  while sc >= 0 do
  begin
    u := CtSUsing[sc];
    while u >= 0 do
    begin
      inner := CpInnerOf(CtDTarget[u]);
      if inner >= 0 then
      begin
        e := CtLookupHere(inner, name);
        if (e >= 0) and CxsIsFuncLike(CxsTarget(e)) then
        begin
          add := CxsOverloadSet(e);
          for j := 0 to CtListLen(add) - 1 do
          begin
            dup := False;
            for i := 0 to c - 1 do if items[i] = CtListAt(add, j) then dup := True;
            if not dup then
            begin
              if c >= Length(items) then SetLength(items, c * 2 + 4);
              items[c] := CtListAt(add, j);
              Inc(c);
            end;
          end;
        end;
      end;
      u := CtDPrev[u];
    end;
    if sc = fs then Break;
    sc := CtSParent[sc];
  end;
  if c > m then Result := CtListFrom(items, c);
end;

{ a namespace-scope or static member `auto` variable named before sema
  analysed it (in a template's SFINAE probe, a trailing return type):
  its type from the initializer now, the initialization itself left to
  CxsVarInit. nlohmann/json's `inline constexpr const auto &to_json =
  detail::static_const<detail::to_json_fn>::value;` stayed `auto const &`
  in adl_serializer's `decltype (::nlohmann::to_json (j, ...))`, so
  has_to_json was false and `json j = 5;` found no viable constructor.
  Only a reference or a plain (not array, not function) type here;
  arrays and functions decay, and CxsInit deduces those. }
function CxsIsTemplated(d: Integer): Boolean; forward;
procedure CxsVarInit(d: Integer); forward;
var CxsVarInitDone: array of Boolean;   { CxsVarInit ran (on use, or from the worklist) }

{ The initializer is the variable's definition, evaluated when the variable
  is, never part of the operand that names it: analysed from a use inside
  decltype or sizeof, it runs with CxsUneval cleared, or the names it uses
  are never marked odr-used (CxsMarkUsed) and never emitted, since the
  evaluated use that comes later finds the initializer already analysed.
  And outside the SFINAE probe (CxtProbe) the use is in: an error in it is
  the program's, not a substitution failure of the template being tried.
  nlohmann's `constexpr const auto& to_json = static_const<to_json_fn>::value`
  is first named in adl_serializer::to_json's trailing decltype, and
  `json j = 1` failed to link with static_const<to_json_fn>::value
  undeclared. }
procedure CxsCtadVar(d: Integer); forward;

procedure CxsDeduceAutoOnUse(d: Integer);
var t, i, sScope, sFn, sThis, sCv, it, sUn, sPr: Integer;
  sBase: Integer;
begin
  if CtDKind[d] <> cdkVar then Exit;
  CxsCtadVar(d);
  t := CtDType[d];
  { a class template instance's `static constexpr auto v = N;`: its
    initializer is instantiated on use, so first, or v stayed `auto` and
    decltype (K<'x'>::v) was no const char }
  if (t >= 0) and (CtDBody[d] < 0) and (CtDPattern[d] >= 0) and (CtDKind[CtDPattern[d]] = cdkVar) and
     (CtDBody[CtDPattern[d]] >= 0) and (CtTKind[CtUnqual(CtNonRef(t))] = ctkAuto) and not CxsIsTemplated(d) then
  begin
    CxtWhy := '';
    CxtNoDefinition := False;
    CxtInstantiateFunc(d);
  end;
  i := CtDBody[d];
  if (t < 0) or (i < 0) or (CtDScope[d] < 0) then Exit;
  if (CtSKind[CtDScope[d]] <> cskNamespace) and (CtSKind[CtDScope[d]] <> cskClass) then Exit;
  if CtTKind[CtUnqual(CtNonRef(t))] <> ctkAuto then Exit;
  if (CtTKind[t] = ctkPtr) or CxsIsTemplated(d) then Exit;
  if CtNKind[i] = cnkInitList then begin
    { `static auto ruleReplaceVars = { "...", ... };` (cmake
      cmLocalGenerator.cxx) used by a function analysed first (the
      worklist goes by declaration, and the constructor was declared in
      the header): the whole initialization, which makes the
      std::initializer_list; a range-for over the bare auto found no
      begin }
    sScope := CxsScope; sFn := CxsFn; sThis := CxsThisCls; sCv := CxsThisCv; sUn := CxsUneval; sPr := CxtProbe;
    CxsUneval := 0; CxtProbe := 0;
    sBase := CxsHoldBase; CxsHoldBase := CxsHoldN;
    CxsVarInit(d);
    CxsHoldBase := sBase;
    CxsScope := sScope; CxsFn := sFn; CxsThisCls := sThis; CxsThisCv := sCv; CxsUneval := sUn; CxtProbe := sPr;
    Exit;
  end;
  sScope := CxsScope; sFn := CxsFn; sThis := CxsThisCls; sCv := CxsThisCv; sUn := CxsUneval; sPr := CxtProbe;
  CxsFn := -1; CxsThisCls := -1; CxsScope := CtDScope[d]; CxsUneval := 0; CxtProbe := 0;
  sBase := CxsHoldBase; CxsHoldBase := CxsHoldN;
  CxsExpr(i);
  CxsHoldBase := sBase;
  CxsScope := sScope; CxsFn := sFn; CxsThisCls := sThis; CxsThisCv := sCv; CxsUneval := sUn; CxtProbe := sPr;
  it := CtNType[i];
  if (it < 0) or (CtTKind[CtUnqual(CtNonRef(t))] <> ctkAuto) then Exit;
  if CtTKind[t] = ctkLRef then CtDType[d] := CtTyLRef(CtTyCv(it, CtTCv[CtTSub[t]] or CtTCv[it]))
  else if CtTKind[t] = ctkRRef then begin
    if CtNCat[i] = ccLvalue then CtDType[d] := CtTyLRef(it) else CtDType[d] := CtTyRRef(CtUnqual(it));
  end else if (CtTKind[CtUnqual(it)] <> ctkArray) and (CtTKind[CtUnqual(it)] <> ctkFunc) then
    CtDType[d] := CtTyCv(CtUnqual(it), CtTCv[t]);
end;

{ a namespace-scope const (or constexpr) scalar named before the worklist
  reached it: its initialization now, so a constant expression that reads
  it (an array bound) evaluates an initializer sema has resolved. llvm
  CrashRecoveryContext's `static const unsigned NumSignals =
  std::size(Signals);`, the bound of PrevActions, which a function
  analysed first uses: evaluated raw, the call took the wrong std::size
  ("an unresolved name: value") and PrevActions was left sizeless and
  unemitted }
procedure CxsConstInitOnUse(d: Integer);
var t, sScope, sFn, sThis, sCv, sUn, sPr, sBase: Integer;
begin
  if (CtDKind[d] <> cdkVar) or (CtDBody[d] < 0) or (CtDScope[d] < 0) then Exit;
  if CtSKind[CtDScope[d]] <> cskNamespace then Exit;
  t := CtDType[d];
  if t < 0 then Exit;
  if ((CtDFlags[d] and cdfConstexpr) = 0) and ((CtTCv[t] and CtCvConst) = 0) then Exit;
  if CtTKind[CtUnqual(t)] <> ctkBuiltin then Exit;
  if CxsIsTemplated(d) then Exit;
  if (d < Length(CxsVarInitDone)) and CxsVarInitDone[d] then Exit;
  { evaluated, as CxsDeduceAutoOnUse's }
  sScope := CxsScope; sFn := CxsFn; sThis := CxsThisCls; sCv := CxsThisCv; sUn := CxsUneval; sPr := CxtProbe;
  CxsUneval := 0; CxtProbe := 0;
  sBase := CxsHoldBase; CxsHoldBase := CxsHoldN;
  CxsVarInit(d);
  CxsHoldBase := sBase;
  CxsScope := sScope; CxsFn := sFn; CxsThisCls := sThis; CxsThisCv := sCv; CxsUneval := sUn; CxtProbe := sPr;
end;

{ ---- __PRETTY_FUNCTION__ as g++ spells it ----
  `const char* ns::name() [with D = int]`, `static const char* ns::C<A,
  N>::m() [with A = char; int N = 3]`. llvm's getTypeName<T> () reads the
  type out of the `[with DesiredTypeName = ...]` part (TypeName.h; pass
  names), and the bare function name pxx gave had none: substr (npos)
  threw (TypeNameTest.Names). }
function CxsGnuScopeName(s: Integer): AnsiString; forward;
function CxsGnuArgs(l: Integer): AnsiString; forward;

var CxsGnuStrip: AnsiString = '';     { the namespaces in front of the function: not repeated in [with ...] }
    CxsGnuPattern: Boolean = False;   { spell a class instance by its template's parameters }

function CxsGnuBuiltin(b: Integer): AnsiString;
begin
  case b of
    ctbShort: Result := 'short int';
    ctbUShort: Result := 'short unsigned int';
    ctbLong: Result := 'long int';
    ctbULong: Result := 'long unsigned int';
    ctbLLong: Result := 'long long int';
    ctbULLong: Result := 'long long unsigned int';
  else
    Result := CtBuiltinName(b);
  end;
end;

{ a template's parameter names, `A, N` }
function CxsGnuParamNames(tmpl: Integer): AnsiString;
var params, i: Integer;
begin
  Result := '';
  params := CxtParams(tmpl);
  for i := 0 to CtListLen(params) - 1 do
  begin
    if i > 0 then Result := Result + ', ';
    Result := Result + CtDName[CtListAt(params, i)];
  end;
end;

{ a class or enum's name with its scopes, an instance's arguments after it }
function CxsGnuDeclName(d: Integer): AnsiString;
begin
  Result := CtDName[d];
  if Result = '' then Result := '<unnamed>';
  if (CtDTArgs[d] >= 0) and ((CtDKind[d] = cdkClass) or (CtDKind[d] = cdkUnion)) then
  begin
    if CxsGnuPattern and (CtDPattern[d] >= 0) and (CtDKind[CtDPattern[d]] = cdkTemplate) then
      Result := Result + '<' + CxsGnuParamNames(CtDPattern[d]) + '>'
    else
      Result := Result + '<' + CxsGnuArgs(CtDTArgs[d]) + '>';
  end;
  Result := CxsGnuScopeName(CtDScope[d]) + Result;
  if (CxsGnuStrip <> '') and (Copy(Result, 1, Length(CxsGnuStrip)) = CxsGnuStrip) then
    Delete(Result, 1, Length(CxsGnuStrip));
end;

{ an array type's bounds as g++ writes them, `[4][2]`, and its element }
function CxsGnuDims(t: Integer; var elem: Integer): AnsiString;
var u: Integer;
begin
  Result := '';
  u := CtUnqual(t);
  while (u >= 0) and (CtTKind[u] = ctkArray) do
  begin
    if CtTN[u] >= 0 then Result := Result + '[' + CtIntS(CtTN[u]) + ']'
    else Result := Result + '[]';
    t := CtTSub[u];
    u := CtUnqual(t);
  end;
  elem := t;
end;

function CxsGnuType(t: Integer): AnsiString;
var u, cv, e: Integer; dims: AnsiString;
begin
  Result := '?';
  if t < 0 then Exit;
  u := CtUnqual(t);
  cv := CtTCv[t];
  { an array, and a pointer or reference to one: `char [4]`,
    `const char (&)[4]`, `int (*)[2][3]` }
  if CtTKind[u] = ctkArray then
  begin
    dims := CxsGnuDims(u, e);
    Result := CxsGnuType(e) + ' ' + dims;
    Exit;
  end;
  if ((CtTKind[u] = ctkPtr) or (CtTKind[u] = ctkLRef) or (CtTKind[u] = ctkRRef)) and
     (CtTSub[u] >= 0) and (CtTKind[CtUnqual(CtTSub[u])] = ctkArray) then
  begin
    dims := CxsGnuDims(CtTSub[u], e);
    case CtTKind[u] of
      ctkPtr: Result := CxsGnuType(e) + ' (*)' + dims;
      ctkLRef: Result := CxsGnuType(e) + ' (&)' + dims;
    else Result := CxsGnuType(e) + ' (&&)' + dims;
    end;
    Exit;
  end;
  case CtTKind[u] of
    ctkPtr: begin
      Result := CxsGnuType(CtTSub[u]) + '*';
      if (cv and CtCvConst) <> 0 then Result := Result + ' const';
      if (cv and CtCvVolatile) <> 0 then Result := Result + ' volatile';
      Exit;
    end;
    ctkLRef: begin Result := CxsGnuType(CtTSub[u]) + '&'; Exit; end;
    ctkRRef: begin Result := CxsGnuType(CtTSub[u]) + '&&'; Exit; end;
    ctkBuiltin: Result := CxsGnuBuiltin(CtTB[u]);
    ctkClass, ctkEnum: Result := CxsGnuDeclName(CtTDecl[u]);
  else
    Result := CtTypeStr(u);
  end;
  if (cv and CtCvVolatile) <> 0 then Result := 'volatile ' + Result;
  if (cv and CtCvConst) <> 0 then Result := 'const ' + Result;
end;

function CxsGnuArgs(l: Integer): AnsiString;
var i, a: Integer;
begin
  Result := '';
  for i := 0 to CtListLen(l) - 1 do
  begin
    a := CtListAt(l, i);
    if i > 0 then Result := Result + ', ';
    case CtAKind[a] of
      1: Result := Result + CxsGnuType(CtAType[a]);
      2: if (CtADecl[a] >= 0) then Result := Result + CtDName[CtADecl[a]]
         else Result := Result + CtIntS(CtAVal[a]);
      3: if CtADecl[a] >= 0 then Result := Result + CtDName[CtADecl[a]];
      4: Result := Result + CxsGnuArgs(CtAType[a]);
    end;
  end;
end;

{ a function's parameter list as g++ prints it: `(int, double)` }
{ the type g++ writes for a template instance: its pattern's, in the
  template parameters' names (`n(const T&) [with T = char [4]]`) }
function CxsGnuSigType(f: Integer): Integer;
var p: Integer;
begin
  Result := CtDType[f];
  p := CtDPattern[f];
  if p < 0 then Exit;
  if CtDKind[p] = cdkTemplate then
  begin
    p := CxtFuncPatternType(p);
    if p >= 0 then Result := p;
  end
  else if (CtDKind[p] = cdkFunc) and (CtDType[p] >= 0) then
    Result := CtDType[p];
end;

function CxsGnuParams(f: Integer): AnsiString;
var ft, i: Integer;
begin
  Result := '(';
  ft := CxsGnuSigType(f);
  if (ft >= 0) and (CtTKind[CtUnqual(ft)] = ctkFunc) then
  begin
    ft := CtUnqual(ft);
    for i := 0 to CtListLen(CtTList[ft]) - 1 do
    begin
      if i > 0 then Result := Result + ', ';
      Result := Result + CxsGnuType(CtListAt(CtTList[ft], i));
    end;
    if (CtTFlags[ft] and ctfVariadic) <> 0 then
    begin
      if CtListLen(CtTList[ft]) > 0 then Result := Result + ', ';
      Result := Result + '...';
    end;
  end;
  Result := Result + ')';
end;

{ the scopes in front of a name, each with `::`: namespaces (`{anonymous}`
  for an unnamed one), classes (an instance with its arguments), and the
  function a local class is declared in }
function CxsGnuScopeName(s: Integer): AnsiString;
var o: Integer;
begin
  Result := '';
  while (s >= 0) and (CtSOwner[s] >= 0) do
  begin
    o := CtSOwner[s];
    case CtSKind[s] of
      cskNamespace:
        if CxbIsAnonNs(o) or (CtDName[o] = '') then Result := '{anonymous}::' + Result
        else Result := CtDName[o] + '::' + Result;
      cskClass:
        begin
          Result := CxsGnuDeclName(o) + '::' + Result;
          Exit;
        end;
      cskFunc:
        begin
          Result := CxsGnuScopeName(CtDScope[o]) + CtDName[o] + CxsGnuParams(o) + '::' + Result;
          Exit;
        end;
    end;
    s := CtSParent[s];
  end;
end;

{ `D = int`, `int N = 3`: the parameters of template tmpl bound to args }
function CxsGnuWith(tmpl, args: Integer): AnsiString;
var params, i, p, a: Integer;
begin
  Result := '';
  if (tmpl < 0) or (args < 0) then Exit;
  params := CxtParams(tmpl);
  for i := 0 to CtListLen(params) - 1 do
  begin
    if i >= CtListLen(args) then Break;
    p := CtListAt(params, i);
    a := CtListAt(args, i);
    if Result <> '' then Result := Result + '; ';
    if CtDKind[p] = cdkTValueParm then
      Result := Result + CxsGnuType(CtAType[a]) + ' ' + CtDName[p] + ' = ' + CxsGnuArgs(CtListFrom([a], 1))
    else
      Result := Result + CtDName[p] + ' = ' + CxsGnuArgs(CtListFrom([a], 1));
  end;
end;

function CxsPrettyFunction(f: Integer): AnsiString;
var fl: Int64; ft, cls, w, s: Integer; withs: AnsiString;
begin
  Result := 'top level';
  if f < 0 then Exit;
  fl := CtDFlags[f];
  ft := CxsGnuSigType(f);
  Result := '';
  if ((fl and cdfStatic) <> 0) and (CtDScope[f] >= 0) and (CtSKind[CtDScope[f]] = cskClass) then
    Result := 'static ';
  if ((fl and (cdfCtor or cdfDtor or cdfConv)) = 0) and (ft >= 0) and (CtTKind[CtUnqual(ft)] = ctkFunc) then
    Result := Result + CxsGnuType(CtTSub[CtUnqual(ft)]) + ' ';
  CxsGnuPattern := True;
  Result := Result + CxsGnuScopeName(CtDScope[f]) + CtDName[f];
  CxsGnuPattern := False;
  Result := Result + CxsGnuParams(f);
  if (ft >= 0) and ((CtTCv[ft] and CtCvConst) <> 0) and (CtDScope[f] >= 0) and
     (CtSKind[CtDScope[f]] = cskClass) then Result := Result + ' const';
  { the template arguments in force: the enclosing class instances' and
    the function template's own. Their types are written without the
    function's own namespaces (`[with D = S]` in ns::name) }
  s := CtDScope[f];
  while (s >= 0) and (CtSKind[s] <> cskNamespace) do s := CtSParent[s];
  CxsGnuStrip := CxsGnuScopeName(s);
  withs := '';
  s := CtDScope[f];
  while (s >= 0) and (CtSOwner[s] >= 0) do
  begin
    cls := CtSOwner[s];
    if (CtSKind[s] = cskClass) and (CtDTArgs[cls] >= 0) and (CtDPattern[cls] >= 0) and
       (CtDKind[CtDPattern[cls]] = cdkTemplate) then
    begin
      w := CtListLen(CtDTArgs[cls]);
      if w > 0 then
      begin
        if withs <> '' then withs := CxsGnuWith(CtDPattern[cls], CtDTArgs[cls]) + '; ' + withs
        else withs := CxsGnuWith(CtDPattern[cls], CtDTArgs[cls]);
      end;
    end;
    s := CtSParent[s];
  end;
  if (CtDTArgs[f] >= 0) and (CtDPattern[f] >= 0) and (CtDKind[CtDPattern[f]] = cdkTemplate) then
  begin
    if withs <> '' then withs := withs + '; ';
    withs := withs + CxsGnuWith(CtDPattern[f], CtDTArgs[f]);
  end;
  CxsGnuStrip := '';
  if withs <> '' then Result := Result + ' [with ' + withs + ']';
end;

{ do two direct bases of class cls find different members named name? }
function CxsAmbiguousInBases(cls: Integer; const name: AnsiString): Boolean;
var bl, i, bc, x, found: Integer;
begin
  Result := False;
  bl := CtDBases[cls];
  if (bl < 0) or (CtListLen(bl) < 2) then Exit;
  found := -1;
  for i := 0 to CtListLen(bl) - 1 do
  begin
    bc := CxsClassOf(CtUnqual(CxsResolveT(CtBType[CtListAt(bl, i)])));
    if (bc < 0) or (CtDInner[bc] < 0) then Continue;
    x := CpLookupIn(CtDInner[bc], name);
    if x < 0 then Continue;
    if found < 0 then found := x
    else if x <> found then begin Result := True; Exit; end;
  end;
end;

procedure CxsName(n: Integer);
var d, d0, q, c, iq, bits, pin, i: Integer; name: AnsiString; v: Int64; sgn: Boolean;
begin
  name := CtNStr[n];
  { one function already chosen (a value template argument's, CxiNode) }
  pin := -1;
  if (CtNList[n] >= 0) and (CtListLen(CtNList[n]) = 1) then pin := CtListAt(CtNList[n], 0);
  q := CtNQual[n];
  { a function template-id's value arguments naming a local constant
    (`std::get<Native> (Path)` with `constexpr int Native` in the loop
    body, llvm Path.cpp): resolved where they are written. Left to the
    deduction, the local was not found and the argument was 0, so
    std::get<N> read element 0 }
  if CtNTArgs[n] >= 0 then CxsResolveValueArgs(CtNTArgs[n]);
  if CtNTArgs[n] >= 0 then CtNTArgs[n] := CxsInstanceMemberArgs(CtNTArgs[n]);
  if (q = -2) and (CtNType2[n] >= 0) then
  begin
    { `decltype(f(0))::value`: the qualifier's type is known now }
    c := CxsResolveT(CtNType2[n]);
    if c >= 0 then c := CtUnqual(c);
    { ...or an enumeration's, found through a class template base:
      `MachineDominatorTree::VerificationLevel::Basic`, the enum a member
      of the base DominatorTreeBase<MachineBasicBlock, false> (llvm
      MachineDominators.cpp, MachinePostDominators.cpp) }
    if (c >= 0) and ((CtTKind[c] = ctkClass) or (CtTKind[c] = ctkEnum)) and
       (CtTDecl[c] >= 0) and (CtDInner[CtTDecl[c]] >= 0) then
    begin
      q := CtDInner[CtTDecl[c]];
      CtNType2[n] := -1;
      { the node is a qualified-id of that class now: `&decltype (s)::m`
        is a pointer to member, as &S::m is }
      CtNQual[n] := q;
    end;
  end;
  if q = -2 then begin CxsError(n, 'a dependent name outside a template instantiation'); Exit; end;
  if (q >= 0) and (CtNType2[n] >= 0) then
  begin
    { qualified by a specialization: the instance's member, not the pattern's }
    c := CxsResolveT(CtNType2[n]);
    if (CtTKind[c] = ctkClass) and (CtDInner[CtTDecl[c]] >= 0) then
    begin
      { `desc<int>::lh::hash`: a class nested in the pattern maps to the
        instance's nested class (was the instance itself: not declared) }
      iq := CxsInstanceScope(q, CtTDecl[c]);
      if iq >= 0 then q := iq else q := CtDInner[CtTDecl[c]];
    end;
  end;
  { `OptionValue::Other` with OptionValue a scoped enum of a class
    template, the qualifier resolved by the parser in the pattern (a
    member's body) or through a base specialization: the enum seen from
    here is the instance's clone, and its enumerator has the clone's type.
    The pattern's had the pattern's enum type, so run1 (OptionValue) had
    no viable candidate (llvm CommandLineTest's cl::init (OptionValue::Val)
    in a PrintOptionTestBase<F> member) }
  if (q >= 0) and (CtSKind[q] = cskEnum) and (CtSOwner[q] >= 0) and (CxsScope >= 0) then
  begin
    c := CtSOwner[q];
    if (CtDScope[c] >= 0) and (CtSKind[CtDScope[c]] = cskClass) and (CtSOwner[CtDScope[c]] >= 0) and
       ((CtDFlags[CtSOwner[CtDScope[c]]] and cdfInstantiated) = 0) then
    begin
      iq := CxsLookupFrom(CxsScope, CtDName[c], CtNTok[n]);
      { (an unscoped enum's clone shares the pattern's scope: its
        enumerators, of the clone's type, are the instance class's members) }
      if (iq >= 0) and (iq <> c) and (CtDKind[iq] = cdkEnum) and (CtDPattern[iq] = c) and (CtDInner[iq] >= 0) then
      begin
        if CtDInner[iq] <> q then q := CtDInner[iq]
        else if CtDScope[iq] >= 0 then q := CtDScope[iq];
      end;
    end;
  end;
  { a class's bases resolved before looking into it (a decltype base) }
  if (q >= 0) and (CtSKind[q] = cskClass) and (CtSOwner[q] >= 0) then CxsPrepClass(CtSOwner[q]);
  if q >= 0 then d := CpLookupIn(q, name)
  else d := CxsLookupFrom(CxsScope, name, CtNTok[n]);
  { not found from where sema stands: from where the name was written.
    An array bound in a template argument, `ArrayRef<OperandType
    [MaxOperands]>` in a class naming its own static member, is
    evaluated when the specialization is resolved, outside the class
    (llvm DWARFCFIProgram.h's getOperandTypes) }
  if (d < 0) and (q < 0) and (n < Length(CpBoundScope)) and (CpBoundScope[n] >= 0) and
     (CpBoundScope[n] <> CxsScope) then
    d := CxsLookupFrom(CpBoundScope[n], name, CtNTok[n]);
  if (d < 0) and ((name = '__func__') or (name = '__FUNCTION__') or (name = '__PRETTY_FUNCTION__')) then
  begin
    { the predefined function-name string: the enclosing function's name
      (g++'s __PRETTY_FUNCTION__ spells the whole signature; the name is
      enough for the assertion and diagnostic messages that use it) }
    CtNKind[n] := cnkStrLit;
    if CxsFn >= 0 then CtNStr[n] := CtDName[CxsFn] else CtNStr[n] := 'top level';
    if (name = '__PRETTY_FUNCTION__') and (CxsFn >= 0) then CtNStr[n] := CxsPrettyFunction(CxsFn);
    CtNIVal[n] := 1;
    CtNType[n] := CtTyArray(CtTyCv(CtTBuiltin[ctbChar], CtCvConst), Length(CtNStr[n]) + 1);
    CtNCat[n] := ccLvalue;
    Exit;
  end;
  if d < 0 then begin CxsError(n, '`' + name + '` was not declared'); Exit; end;
  { C::m that C does not declare, found in two of its bases as different
    members: ambiguous ([class.member.lookup]), so in a substitution a
    failure. llvm PassManagerInternal.h's ResultHasInvalidateMethod takes
    &Checker<T>::invalidate, Checker deriving from CheckerBase { int
    invalidate; } and T, to tell whether T has an invalidate member; the
    first base's was taken, and every result type was "without" one }
  if (CxtProbe > 0) and (q >= 0) and (CtSKind[q] = cskClass) and (CtSOwner[q] >= 0) and
     (CtLookupHere(q, name) < 0) and CxsAmbiguousInBases(CtSOwner[q], name) then
  begin
    CxsError(n, '`' + name + '` is ambiguous');
    Exit;
  end;
  { a member of a class template's pattern, named unqualified in a
    probe while the pattern's parameters are bound to concrete arguments
    (a member template's default `typename = decltype (conv<T> (get
    ()))`, substituted under the instance's arguments): the instance's
    member, whose types are known. The pattern's get () returned the
    dependent typename R::type, and every such conversion failed }
  if (CxtProbe > 0) and (q < 0) and (CtDScope[d] >= 0) and (CtSKind[CtDScope[d]] = cskClass) and
     (CtSOwner[CtDScope[d]] >= 0) and ((CtDKind[d] = cdkFunc) or (CtDKind[d] = cdkVar) or (CtDKind[d] = cdkTemplate)) then
  begin
    c := CxtBoundInstance(CtSOwner[CtDScope[d]]);
    if (c >= 0) and (CtDInner[c] >= 0) then
    begin
      iq := CpLookupIn(CtDInner[c], name);
      if iq >= 0 then d := iq;
    end;
  end;
  { a class, union or enum name used as a value: a variable, function or
    enumerator of the same name in the same scope hides it, whichever was
    declared first ([basic.scope.hiding]/2; gcc i386 x86-tune-costs.h
    `{6, loop, false}`, enum stringop_alg's loop and cfgloop.h's class loop) }
  if (CtDKind[d] = cdkClass) or (CtDKind[d] = cdkUnion) or (CtDKind[d] = cdkEnum) then
  begin
    c := CtDShadow[d];
    while c >= 0 do
    begin
      if (CtDScope[c] = CtDScope[d]) and ((CtDKind[c] = cdkVar) or (CtDKind[c] = cdkFunc) or
         (CtDKind[c] = cdkEnumerator) or (CtDKind[c] = cdkField)) then
      begin
        d := c;
        Break;
      end;
      c := CtDShadow[c];
    end;
  end;
  d0 := d;
  d := CxsTarget(d);
  case CtDKind[d] of
    cdkVar, cdkParam:
      begin
        CtNDecl[n] := d;
        CxsMarkUsed(d);
        { a declaration sema never analysed (`extern ostream cout;`): its
          type, a typedef of a specialization, instantiated on first use }
        CtDType[d] := CxsResolveT(CtDType[d]);
        CxsDeduceAutoOnUse(d);
        CxsConstInitOnUse(d);
        { `T a[] = {...}` not analysed yet (a header's, analysed only when
          its use is drained): the bound from its initializer now, as
          CxsInit sets it, or `T (&)[N]` cannot deduce N (gcc c-lang.cc
          `{ c_objc_attribute_table }` to array_slice) }
        { a const one too (`static const int Signals[] = {...}`, its cv on the
          array type): llvm CrashRecoveryContext's std::size (Signals) as
          the bound of PrevActions, used by a function analysed first, left
          the array sizeless and unemitted }
        if (CtDKind[d] = cdkVar) and (CtDType[d] >= 0) and (CtTKind[CtUnqual(CtDType[d])] = ctkArray) and
           (CtTN[CtUnqual(CtDType[d])] < 0) and (CtDBody[d] >= 0) then
        begin
          if CtNKind[CtDBody[d]] = cnkInitList then
            CtDType[d] := CtTyCv(CtTyArray(CtTSub[CtUnqual(CtDType[d])], CtKidCount(CtDBody[d])), CtTCv[CtDType[d]])
          else if CtNKind[CtDBody[d]] = cnkStrLit then
            CtDType[d] := CtTyCv(CtTyArray(CtTSub[CtUnqual(CtDType[d])], Length(CtNStr[CtDBody[d]]) + 1), CtTCv[CtDType[d]]);
        end;
        { a class template instance's static member array whose bound the
          out-of-class definition's initializer gives (`template <class T>
          const int Q<T>::Arr[] = {1, 2, 3, 4};`, llvm ItaniumDemangle.h's
          Ops and NumOps = sizeof (Ops) / sizeof (Ops[0])): the pattern's
          list has as many elements under any arguments, without a pack
          expansion. sizeof (Arr) was one element }
        if (CtDKind[d] = cdkVar) and (CtDType[d] >= 0) and (CtTKind[CtUnqual(CtDType[d])] = ctkArray) and
           (CtTN[CtUnqual(CtDType[d])] < 0) and (CtDBody[d] < 0) and (CtDPattern[d] >= 0) and
           (CtDKind[CtDPattern[d]] = cdkVar) and (CtDBody[CtDPattern[d]] >= 0) and
           (CtNKind[CtDBody[CtDPattern[d]]] = cnkInitList) then
        begin
          c := CtNKid[CtDBody[CtDPattern[d]]];
          while (c >= 0) and (CtNKind[c] <> cnkPackExpand) do c := CtNNext[c];
          if c < 0 then
            CtDType[d] := CtTyCv(CtTyArray(CtTSub[CtUnqual(CtDType[d])], CtKidCount(CtDBody[CtDPattern[d]])),
                                 CtTCv[CtDType[d]]);
        end;
        if CtIsRef(CtDType[d]) then CtNType[n] := CtTSub[CtDType[d]]
        else CtNType[n] := CtDType[d];
        CtNCat[n] := ccLvalue;
        if CxsInClosure and CxsOuterLocal(d) then CxsLambdaCapture(n, d)
        { a constant local of the enclosing function, named in a local
          class's member function: read for its value, not odr-used
          ([basic.def.odr]/4), so its value. fmt core-test's
          `constexpr int buffer_size = 256;` in throwing_iterator::
          operator= was the other function's local in the emitted code:
          "undeclared identifier 'l71168_buffer_size'" }
        else if (CxsUneval = 0) and (CtDKind[d] = cdkVar) and CxsOuterLocal(d) and (CtDBody[d] >= 0) and
                (((CtDFlags[d] and cdfConstexpr) <> 0) or ((CtTCv[CtNonRef(CtDType[d])] and CtCvConst) <> 0)) and
                not CtIsRef(CtDType[d]) and CxeIntInfo(CtUnqual(CtDType[d]), bits, sgn) and CxeEval(n, v) then
        begin
          CtNKind[n] := cnkIntLit;
          CtNIVal[n] := v;
          CtNType[n] := CtUnqual(CtDType[d]);
          CtNCat[n] := ccPrvalue;
          CtNDecl[n] := -1;
        end;
      end;
    cdkField:
      begin
        if (CxsUneval > 0) or CxsAddrMember then
        begin
          CtNDecl[n] := d;
          CtNType[n] := CtNonRef(CtDType[d]);
          { a class template's member named in a decltype evaluated under
            the instance's arguments (a member template's trailing return
            type, decltype (compare (m_root)) of gcc's rooted_splay_tree
            lookup): its type under those arguments }
          if (CxtCtxN > CxtCtxBase) and (CtNType[n] >= 0) and CxtDependent(CtNType[n]) then
            CtNType[n] := CxtSubstType(CtNType[n]);
          { this->m: const in a const member function's trailing return
            type (std::map's `find (const _Kt &) const -> decltype
            (_M_t._M_find_tr (__x))` took the non-const _M_find_tr, an
            iterator; llvm VirtualFileSystem.cpp). decltype (m) itself is
            the declared type (CxsDecltypeOf) }
          if (CxsUneval > 0) and not CxsAddrMember and (CxsThisCls >= 0) and (CxsThisCv <> 0) and
             (CtNType[n] >= 0) and not CtIsRef(CtDType[d]) and ((CtDFlags[d] and cdfStatic) = 0) and
             ((CtDFlags[d] and cdfMutable) = 0) then
            CtNType[n] := CtTyCv(CtNType[n], CtTCv[CtNType[n]] or CxsThisCv);
          CtNCat[n] := ccLvalue;
          Exit;
        end;
        CxsMakeMember(n, CxsThisObj(CtNTok[n]), d);
      end;
    cdkEnumerator:
      begin
        CxsEnumValues(CtDTarget[d]);
        CtNDecl[n] := d;
        CtNType[n] := CtDType[d];
        if (CxsEnumBody >= 0) and (CtDTarget[d] = CxsEnumBody) then begin
          { in its own enum's body: the fixed underlying type, else int.
            llvm sys::fs::perms' owner_all folded to 0 through the
            non-constexpr operator|, and every create_directory took mode
            000 (FileSystemTest: 39 failures) }
          if CtDTarget[CxsEnumBody] >= 0 then CtNType[n] := CtDTarget[CxsEnumBody]
          else CtNType[n] := CtTBuiltin[ctbInt];
        end;
        if CtNType[n] < 0 then CtNType[n] := CtTBuiltin[ctbInt];
        CtNCat[n] := ccPrvalue;
      end;
    cdkFunc, cdkTemplate:
      begin
        if CxtIsVarTemplate(d) then
        begin
          { a variable template: `is_integral_v<T>` names its specialization }
          if CtNTArgs[n] < 0 then begin CxsError(n, 'the variable template `' + name + '` needs template arguments'); Exit; end;
          CtNTArgs[n] := CxsResolveArgTypes(CtNTArgs[n]);
          d := CxtSpecialize(d, CtNTArgs[n]);
          CtDType[d] := CxsResolveT(CtDType[d]);
          CxsMarkUsed(d);
          CtNDecl[n] := d;
          CtNType[n] := CtDType[d];
          CtNCat[n] := ccLvalue;
          Exit;
        end;
        if not CxsIsFuncLike(d) then begin CxsError(n, '`' + name + '` is a template, not a value'); Exit; end;
        CtNDecl[n] := d;
        CtNList[n] := CxsOverloadSet(d0);
        if q = -1 then CtNList[n] := CxsWithUsingOverloads(CtNList[n], d0, name);
        if (pin >= 0) and (CtListLen(CtNList[n]) > 1) then
          for i := 0 to CtListLen(CtNList[n]) - 1 do
            if CtListAt(CtNList[n], i) = pin then
            begin
              d := pin;
              CtNDecl[n] := d;
              CtNList[n] := CtListFrom([d], 1);
              Break;
            end;
        { a function template's specialization, which the set holds as its
          template (`template <R (*Func) (A)>` given sumT<char, int>,
          clang's VariadicFunction of makeDynCastAllOfComposite<T, U>):
          that one. The set alone was the template, called with no
          arguments to deduce from }
        if (pin >= 0) and (d <> pin) and (CtDKind[pin] = cdkFunc) and
           ((CtDFlags[pin] and cdfInstantiated) <> 0) and (CtDName[pin] = name) then
        begin
          d := pin;
          CtNDecl[n] := d;
          CtNList[n] := CtListFrom([d], 1);
        end;
        { a single function has its type; an overload set has none until a
          call or a target type picks one ([over.over]) }
        if (CtDKind[d] = cdkFunc) and (CtListLen(CtNList[n]) <= 1) then
          CtNType[n] := CxsResolveTQuiet(CtDType[d]);   { as `&f` (CxsUnary) }
        CtNCat[n] := ccLvalue;
      end;
  else
    CxsError(n, '`' + name + '` is not a value');
  end;
end;

{ ---------------------------------------------------------------- conversions }

{ a class object initialized from args: a constructor call (or the
  implicit trivial default/copy) }
function CxsHasUserCtor(cls: Integer): Boolean;
var d: Integer;
begin
  Result := False;
  if CtDInner[cls] < 0 then Exit;
  d := CtSFirst[CtDInner[cls]];
  while d >= 0 do
  begin
    if (CtDKind[d] = cdkFunc) and ((CtDFlags[d] and cdfCtor) <> 0) then begin Result := True; Exit; end;
    if (CxsTmplFunc(d) >= 0) and ((CtDFlags[CxsTmplFunc(d)] and cdfCtor) <> 0) then
    begin
      Result := True;
      Exit;
    end;
    d := CtDNextInScope[d];
  end;
end;

{ the parameter types of f, as a key: two constructors with the same one
  (a derived class's own hides the inherited) }
function CxsParamKey(f: Integer): AnsiString;
var l, i: Integer;
begin
  Result := '';
  if (f < 0) or (CtDType[f] < 0) then Exit;
  l := CtTList[CtDType[f]];
  for i := 0 to CtListLen(l) - 1 do Result := Result + CxtTypeKeyS(CxsResolveT(CtListAt(l, i))) + ',';
end;

{ inheriting constructors ([namespace.udecl]/3, [class.inhctor.init]):
  `using Base::Base;` makes each constructor of Base, other than its
  copy and move ones and those cls declares itself, a constructor
  of cls that initializes the Base subobject from its arguments. Each is
  made as an ordinary constructor, D(params) : Base(params) {}, kept out
  of cls's scope (it does not suppress cls's implicit default
  constructor). unique_ptr's __uniq_ptr_data. }
{ a constructor of class cls inherited from base constructor k (the base
  named by type bt): it takes k's parameters and passes them on to the base
  through a mem-initializer ([namespace.udecl]/3, [class.inhctor.init]) }
function CxsMakeInherited(cls, bt, k: Integer): Integer;
var nd, ps, inits, mi, last, l, la, j, pt, u, arg, mi2, body, bp: Integer;
begin
  { the base constructor's own parameters, as CxsDefaults has them: a
    member of a class template instance shares its pattern's (and their
    defaults) until instantiated, and the copied `allocator_type ()` of
    std::vector (size_type, const T &, const allocator_type & =
    allocator_type ()) named the template, not allocator<T> (cmake's
    MaybeEmpty<std::vector<std::string>> CMakeFlags { 1, "CMAKE_FLAGS" },
    cmCoreTryCompile.h) }
  CxoSpecDefaults(k);
  if (CtDBody[k] < 0) and (CtDPattern[k] >= 0) and (CtDInner[k] >= 0) and
     ((CtDInner[CtDPattern[k]] = CtDInner[k]) or (CtSOwner[CtDInner[k]] <> k)) then
    CxtInstantiateFunc(k);
  l := CtTList[CtDType[k]];
  la := CtListLen(l);
  nd := CtDecl(cdkFunc, -1, CtDName[cls], CtDTok[k]);
  CtDScope[nd] := CtDInner[cls];
  { not in the name index either: a later rehash would file it
    under its scope, and a lookup of the class name find it }
  CtDFlags[nd] := cdfCtor or cdfInline or cdfNoLookup;
  { constexpr when the base's is: `constexpr std::optional<int> o (5);`
    constructs its _Optional_base through one }
  if ((CtDFlags[k] and cdfConstexpr) <> 0) or
     ((CtDPattern[k] >= 0) and ((CtDFlags[CtDPattern[k]] and cdfConstexpr) <> 0)) then
    CtDFlags[nd] := CtDFlags[nd] or cdfConstexpr;
  CtDAccess[nd] := CtDAccess[k];
  CtDType[nd] := CtDType[k];
  ps := CtScope(cskFunc, CtDInner[cls], nd);
  CtDInner[nd] := ps;
  inits := CtNode(cnkCompound, CtDTok[k]);
  mi := CtNode(cnkMemInit, CtDTok[k]);
  CtNType2[mi] := bt;
  last := -1;
  { the base constructor's parameters, for their default arguments }
  bp := -1;
  if CtDInner[k] >= 0 then bp := CtSFirst[CtDInner[k]];
  for j := 0 to la - 1 do
  begin
    pt := CtListAt(l, j);
    u := CtDecl(cdkParam, ps, 'cxinh' + CtIntS(j), CtDTok[k]);
    CtDType[u] := pt;
    { with the base's default argument: `D d (5)` through `using B::B;`
      and B (int, int = 2) had no viable constructor (llvm's
      StringMapEntry<std::nullopt_t> (key.size ()) through
      StringMapEntryStorage (size_t, std::nullopt_t = std::nullopt);
      FileCollector.cpp, TarWriter.cpp) }
    while (bp >= 0) and (CtDKind[bp] <> cdkParam) do bp := CtDNextInScope[bp];
    if bp >= 0 then
    begin
      CtDBody[u] := CtDBody[bp];
      bp := CtDNextInScope[bp];
    end;
    { the argument: the parameter forwarded (std::forward<Args>(args)...,
      [class.inhctor.init]/1), an xvalue unless it is an lvalue reference:
      a by-value class parameter is moved on, not copied (cmake's
      JobCompileUicT (MappingHandleT, std::unique_ptr<std::string>) through
      `using JobCompileT::JobCompileT;` named unique_ptr's deleted copy
      constructor; cmQtAutoMocUic.cxx) }
    arg := CtNode(cnkName, CtDTok[k]);
    CtNStr[arg] := CtDName[u];
    CtNQual[arg] := -1;
    if (CtTKind[pt] = ctkRRef) or (CtTKind[pt] = ctkClass) then
    begin
      mi2 := CtNode(cnkCast, CtDTok[k]);
      CtNIVal[mi2] := 1;
      CtNType[mi2] := CtTyRRef(pt);
      CtNA[mi2] := arg;
      arg := mi2;
    end;
    CtAddKid(mi, arg, last);
  end;
  last := -1;
  CtAddKid(inits, mi, last);
  body := CtNode(cnkCompound, CtDTok[k]);
  CtNList[body] := inits;
  CtNScope[body] := -1;
  CtDBody[nd] := body;
  Result := nd;
end;

function CxsInheritedCtors(cls: Integer): Integer;
var items: array of Integer; c, i, j, b, bc, u, k, nd, ps, pt, body, inits, mi, mi2, last, arg, la, own: Integer;
    l: Integer; usesIt, hidden: Boolean; key: AnsiString;
begin
  Result := -1;
  if cls >= Length(CxsInhMemo) then
  begin
    i := Length(CxsInhMemo);
    SetLength(CxsInhMemo, CtDN + CtDN div 2 + 1024);
    while i < Length(CxsInhMemo) do begin CxsInhMemo[i] := -2; Inc(i); end;
  end;
  if CxsInhMemo[cls] <> -2 then begin Result := CxsInhMemo[cls]; Exit; end;
  CxsInhMemo[cls] := -1;
  if (CtDInner[cls] < 0) or (CtListLen(CtDBases[cls]) = 0) then Exit;
  c := 0;
  SetLength(items, 8);
  for i := 0 to CtListLen(CtDBases[cls]) - 1 do
  begin
    b := CtListAt(CtDBases[cls], i);
    if (CtBType[b] < 0) or not CxsIsClassT(CtUnqual(CxsResolveT(CtBType[b]))) then Continue;
    bc := CtTDecl[CtUnqual(CxsResolveT(CtBType[b]))];
    usesIt := False;
    u := CtSFirst[CtDInner[cls]];
    while u >= 0 do
    begin
      if (CtDKind[u] = cdkUsing) and (CtDName[u] = CtDName[bc]) then usesIt := True;
      { `using T::T;` in an instance: the base it names (CxtCloneMembers) }
      if (CtDKind[u] = cdkUsing) and ((CtDFlags[u] and cdfCtor) <> 0) and (CtDType[u] >= 0) and
         (CtTKind[CtUnqual(CtDType[u])] = ctkClass) and (CtTDecl[CtUnqual(CtDType[u])] = bc) then usesIt := True;
      { `using TS::TS;`, `using std::string::string;`: the qualifier a
        typedef of this base, kept as the using's type (or the qualifier
        of a dependent member type `TS::TS`). Looked for only in the
        class's own scope and the base's, a typedef at namespace scope
        was missed and std::string's constructors were not inherited
        (nlohmann unit-bson: no viable function for huge_string_t) }
      if (CtDKind[u] = cdkUsing) and ((CtDFlags[u] and cdfCtor) <> 0) and (CtDType[u] >= 0) and not usesIt then
      begin
        own := CtUnqual(CtDType[u]);
        if (CtTKind[own] = ctkDependent) and (CtTSub[own] >= 0) then own := CtUnqual(CtTSub[own]);
        own := CtUnqual(CxsResolveTQuiet(own));
        { the base itself, or its pattern when the qualifier's scope was
          the template's (std::string's basic_string) }
        if CxsIsClassT(own) and ((CtTDecl[own] = bc) or (CtDPattern[bc] = CtTDecl[own]) or
           ((CtDPattern[bc] >= 0) and (CtDPattern[CtDPattern[bc]] = CtTDecl[own]))) then usesIt := True;
      end;
      { `using parent::parent;` with parent a typedef of this base: the
        class's own, or the base's (`using BaseT = mapped_iterator_base;`
        in llvm's mapped_iterator_base, `using BaseT::BaseT;` in a class
        derived from it: "no constructor of CustomMapIterator takes ...") }
      if (CtDKind[u] = cdkUsing) and ((CtDFlags[u] and cdfCtor) <> 0) and (CtDName[u] <> CtDName[bc]) then
      begin
        own := CtLookupHere(CtDInner[cls], CtDName[u]);
        while (own >= 0) and (CtDKind[own] <> cdkTypedef) do own := CtDShadow[own];
        if (own < 0) and (CtDInner[bc] >= 0) then
        begin
          own := CtLookupHere(CtDInner[bc], CtDName[u]);
          while (own >= 0) and (CtDKind[own] <> cdkTypedef) do own := CtDShadow[own];
        end;
        if (own >= 0) and (CtDType[own] >= 0) and CxsIsClassT(CtUnqual(CxsResolveT(CtDType[own]))) and
           (CtTDecl[CtUnqual(CxsResolveT(CtDType[own]))] = bc) then usesIt := True;
      end;
      u := CtDNextInScope[u];
    end;
    if not usesIt then Continue;
    CxsPrepClass(bc);
    if CtDInner[bc] < 0 then Continue;
    k := CtSFirst[CtDInner[bc]];
    while k >= 0 do
    begin
      if (CtDKind[k] = cdkFunc) and ((CtDFlags[k] and cdfCtor) <> 0) and (CtDType[k] >= 0) and
         ((CtTFlags[CtDType[k]] and ctfVariadic) = 0) then
      begin
        CtDType[k] := CxsResolveT(CtDType[k]);
        l := CtTList[CtDType[k]];
        la := CtListLen(l);
        { not copy/move (one Base reference); the default constructor only
          when cls has no implicit one of its own (it declares some) }
        if ((la = 0) and not CxsHasUserCtor(cls)) or ((la = 1) and CtIsRef(CtListAt(l, 0)) and
           CxsIsClassT(CtUnqual(CtTSub[CtListAt(l, 0)])) and (CtTDecl[CtUnqual(CtTSub[CtListAt(l, 0)])] = bc)) then
        begin
          k := CtDNextInScope[k];
          Continue;
        end;
        key := CxsParamKey(k);
        hidden := False;
        own := CtSFirst[CtDInner[cls]];
        while own >= 0 do
        begin
          if (CtDKind[own] = cdkFunc) and ((CtDFlags[own] and cdfCtor) <> 0) and (CxsParamKey(own) = key) then hidden := True;
          own := CtDNextInScope[own];
        end;
        if not hidden then
        begin
          nd := CxsMakeInherited(cls, CtBType[b], k);
          if c >= Length(items) then SetLength(items, c * 2);
          items[c] := nd;
          Inc(c);
        end;
      end;
      { a constructor template (__uniq_ptr_impl's template<typename _Del>
        __uniq_ptr_impl (pointer, _Del &&), used by __uniq_ptr_data): it
        competes as it is; the specialization chosen gets its forwarding
        constructor in cls (CxsInheritChosen) }
      if (CxsTmplFunc(k) >= 0) and ((CtDFlags[CxsTmplFunc(k)] and cdfCtor) <> 0) then
      begin
        if c >= Length(items) then SetLength(items, c * 2);
        items[c] := k;
        Inc(c);
      end;
      k := CtDNextInScope[k];
    end;
    { and those the base inherits itself ([namespace.udecl]/3: the
      constructors named are the base's, inherited ones included;
      std::variant's _Variant_base reaches _Variant_storage's through
      four `using _Base::_Base` layers) }
    l := CxsInheritedCtors(bc);
    for j := 0 to CtListLen(l) - 1 do
    begin
      k := CtListAt(l, j);
      if CtDKind[k] = cdkFunc then
      begin
        key := CxsParamKey(k);
        hidden := False;
        own := CtSFirst[CtDInner[cls]];
        while own >= 0 do
        begin
          if (CtDKind[own] = cdkFunc) and ((CtDFlags[own] and cdfCtor) <> 0) and (CxsParamKey(own) = key) then hidden := True;
          own := CtDNextInScope[own];
        end;
        if hidden then Continue;
        k := CxsMakeInherited(cls, CtBType[b], k);
      end;
      if c >= Length(items) then SetLength(items, c * 2);
      items[c] := k;
      Inc(c);
    end;
  end;
  if c > 0 then CxsInhMemo[cls] := CtListFrom(items, c);
  Result := CxsInhMemo[cls];
end;

var
  CxsInhChosenCls, CxsInhChosenBase, CxsInhChosenDecl: array of Integer;
  CxsInhChosenN: Integer = 0;

{ f chosen to construct a cls: when it is a base's constructor (a
  specialization of an inherited constructor template), the constructor
  cls inherits from it, made once }
function CxsInheritChosen(cls, f: Integer): Integer;
var i, b, bc, mid, f1: Integer;
begin
  Result := f;
  if (f < 0) or (CtDKind[f] <> cdkFunc) or ((CtDFlags[f] and cdfCtor) = 0) then Exit;
  bc := CxsMemberScopeClass(f);
  if (bc < 0) or (bc = cls) then Exit;
  for i := 0 to CxsInhChosenN - 1 do
    if (CxsInhChosenCls[i] = cls) and (CxsInhChosenBase[i] = f) then begin Result := CxsInhChosenDecl[i]; Exit; end;
  for i := 0 to CtListLen(CtDBases[cls]) - 1 do
  begin
    b := CtListAt(CtDBases[cls], i);
    if (CtBType[b] >= 0) and CxsIsClassT(CtUnqual(CxsResolveT(CtBType[b]))) and
       (CtTDecl[CtUnqual(CxsResolveT(CtBType[b]))] = bc) then
    begin
      CtDType[f] := CxsResolveT(CtDType[f]);
      Result := CxsMakeInherited(cls, CtBType[b], f);
      if CxsInhChosenN >= Length(CxsInhChosenCls) then
      begin
        SetLength(CxsInhChosenCls, CxsInhChosenN * 2 + 16);
        SetLength(CxsInhChosenBase, CxsInhChosenN * 2 + 16);
        SetLength(CxsInhChosenDecl, CxsInhChosenN * 2 + 16);
      end;
      CxsInhChosenCls[CxsInhChosenN] := cls;
      CxsInhChosenBase[CxsInhChosenN] := f;
      CxsInhChosenDecl[CxsInhChosenN] := Result;
      Inc(CxsInhChosenN);
      Exit;
    end;
  end;
  { a constructor of a base's base, inherited through that base: the
    base's inheriting constructor first, then cls's from it }
  for i := 0 to CtListLen(CtDBases[cls]) - 1 do
  begin
    b := CtListAt(CtDBases[cls], i);
    if (CtBType[b] < 0) or not CxsIsClassT(CtUnqual(CxsResolveT(CtBType[b]))) then Continue;
    mid := CtTDecl[CtUnqual(CxsResolveT(CtBType[b]))];
    if not CxsDerivesFrom(mid, bc, 0) then Continue;
    f1 := CxsInheritChosen(mid, f);
    if f1 = f then Continue;
    Result := CxsInheritChosen(cls, f1);
    if CxsInhChosenN >= Length(CxsInhChosenCls) then
    begin
      SetLength(CxsInhChosenCls, CxsInhChosenN * 2 + 16);
      SetLength(CxsInhChosenBase, CxsInhChosenN * 2 + 16);
      SetLength(CxsInhChosenDecl, CxsInhChosenN * 2 + 16);
    end;
    CxsInhChosenCls[CxsInhChosenN] := cls;
    CxsInhChosenBase[CxsInhChosenN] := f;
    CxsInhChosenDecl[CxsInhChosenN] := Result;
    Inc(CxsInhChosenN);
    Exit;
  end;
end;

function CxsCtorSet(cls: Integer): Integer;
var items: array of Integer; c, d, inh, i: Integer;
begin
  c := 0;
  SetLength(items, 8);
  inh := CxsInheritedCtors(cls);
  for i := 0 to CtListLen(inh) - 1 do
  begin
    if c >= Length(items) then SetLength(items, c * 2);
    items[c] := CtListAt(inh, i);
    Inc(c);
  end;
  if CtDInner[cls] >= 0 then
  begin
    d := CtSFirst[CtDInner[cls]];
    while d >= 0 do
    begin
      if ((CtDKind[d] = cdkFunc) and ((CtDFlags[d] and cdfCtor) <> 0)) or
         ((CxsTmplFunc(d) >= 0) and ((CtDFlags[CxsTmplFunc(d)] and cdfCtor) <> 0)) then
      begin
        if c >= Length(items) then SetLength(items, c * 2);
        items[c] := d;
        Inc(c);
      end;
      d := CtDNextInScope[d];
    end;
  end;
  Result := CtListFrom(items, c);
end;

{ the class's user-declared copy constructor: one parameter (or more with
  defaults) of type `[cv] C &` }
function CxsCopyCtor(cls: Integer): Integer;
var d, pl, pt: Integer;
begin
  Result := -1;
  if CtDInner[cls] < 0 then Exit;
  d := CtSFirst[CtDInner[cls]];
  while d >= 0 do
  begin
    if (CtDKind[d] = cdkFunc) and ((CtDFlags[d] and cdfCtor) <> 0) then
    begin
      pl := CxoParams(d);
      if (CtListLen(pl) >= 1) and (CxoRequired(d) <= 1) then
      begin
        pt := CtListAt(pl, 0);
        if (CtTKind[pt] = ctkLRef) and (CtUnqual(CtTSub[pt]) = CtTyClass(cls)) then
        begin
          Result := d;
          Exit;
        end;
      end;
    end;
    d := CtDNextInScope[d];
  end;
end;

{ cls's move constructor (a first parameter cls&&, the rest defaulted), or -1 }
function CxsMoveCtor(cls: Integer): Integer;
var d, pl, pt: Integer;
begin
  Result := -1;
  if CtDInner[cls] < 0 then Exit;
  d := CtSFirst[CtDInner[cls]];
  while d >= 0 do
  begin
    if (CtDKind[d] = cdkFunc) and ((CtDFlags[d] and cdfCtor) <> 0) then
    begin
      pl := CxoParams(d);
      if (CtListLen(pl) >= 1) and (CxoRequired(d) <= 1) then
      begin
        pt := CtListAt(pl, 0);
        if (CtTKind[pt] = ctkRRef) and (CtUnqual(CtTSub[pt]) = CtTyClass(cls)) then
        begin
          Result := d;
          Exit;
        end;
      end;
    end;
    d := CtDNextInScope[d];
  end;
end;

{ copying a cls object needs code: a copy constructor somewhere inside, or a vptr.
  A user move constructor counts: it deletes the implicit copy constructor
  ([class.copy.ctor]/6), so a copy is never a struct copy, and overload
  resolution picks the move for an xvalue (and the Itanium ABI passes such
  a class through memory) }
{ a constructor defaulted on its first declaration (`pair(const pair&) =
  default;`): trivial when the bases and members are ([class.copy.ctor]/11),
  so it does not make the class non-trivial for calls (the Itanium ABI
  returns std::pair<bool, size_t> in registers: libstdc++.so's
  _Prime_rehash_policy::_M_need_rehash) }
function CxsDefaultedFirst(d: Integer): Boolean;
begin
  Result := (d >= 0) and ((CtDFlags[d] and cdfDefaulted) <> 0) and ((CtDFlags[d] and cdfDeleted) = 0);
end;

function CxsNontrivialCopy(cls: Integer; depth: Integer): Boolean;
var d, bl, i, t: Integer;
begin
  Result := True;
  if (CxsCopyCtor(cls) >= 0) and not CxsDefaultedFirst(CxsCopyCtor(cls)) then Exit;
  if (CxsMoveCtor(cls) >= 0) and not CxsDefaultedFirst(CxsMoveCtor(cls)) then Exit;
  if CxbHasVptr(cls) then Exit;
  Result := False;
  if depth > CXX_CLASS_DEPTH then Exit;
  bl := CtDBases[cls];
  for i := 0 to CtListLen(bl) - 1 do
    if CxsNontrivialCopy(CtTDecl[CtUnqual(CtBType[CtListAt(bl, i)])], depth + 1) then begin Result := True; Exit; end;
  if CtDInner[cls] < 0 then Exit;
  d := CtSFirst[CtDInner[cls]];
  while d >= 0 do
  begin
    if CtDKind[d] = cdkField then
    begin
      t := CtUnqual(CtDType[d]);
      while CtTKind[t] = ctkArray do t := CtUnqual(CtTSub[t]);
      if CxsIsClassT(t) and CxsNontrivialCopy(CtTDecl[t], depth + 1) then begin Result := True; Exit; end;
    end;
    d := CtDNextInScope[d];
  end;
end;

{ is m a conversion function template, explicit or not }
function CxsIsConvTmpl(m: Integer): Boolean;
var p, k: Integer;
begin
  p := CtDPattern[m];
  k := 0;
  while (p >= 0) and (CtDKind[p] = cdkTemplate) and (k < 4) do begin p := CtDPattern[p]; Inc(k); end;
  Result := (p >= 0) and (CtDKind[p] = cdkFunc) and ((CtDFlags[p] and cdfConv) <> 0);
end;

{ a conversion function of cls (or a base) to a non-class type; the one
  returning want when there is one }
function CxsConvFn(cls, want: Integer; depth: Integer): Integer;
var d, bl, i, r: Integer;
begin
  Result := -1;
  if (cls < 0) or (depth > CXX_CLASS_DEPTH) then Exit;
  if CtDInner[cls] >= 0 then
  begin
    d := CtSFirst[CtDInner[cls]];
    while d >= 0 do
    begin
      if (CtDKind[d] = cdkFunc) and ((CtDFlags[d] and cdfConv) <> 0) then
      begin
        if (Result < 0) or (CtUnqual(CtNonRef(CtTSub[CtDType[d]])) = CtUnqual(want)) then Result := d;
      end;
      d := CtDNextInScope[d];
    end;
  end;
  { a conversion function template deduced from the wanted type, when no
    plain one gives it exactly (nlohmann's custom number type `template
    <class T, enable_if_t<is_arithmetic<T>::value, int> = 0> explicit
    operator T () const`, static_cast<std::uint64_t> (number_integer)) }
  if (want >= 0) and (CtDInner[cls] >= 0) and
     ((Result < 0) or (CtUnqual(CtNonRef(CtTSub[CtDType[Result]])) <> CtUnqual(want))) then
  begin
    d := CtSFirst[CtDInner[cls]];
    while d >= 0 do
    begin
      if (CtDKind[d] = cdkTemplate) and CxsIsConvTmpl(d) then
      begin
        r := CxoConvFnSpec(d, CtUnqual(want));
        if (r >= 0) and (CtDKind[r] = cdkFunc) and (CtDType[r] >= 0) and
           (CtUnqual(CtNonRef(CtTSub[CtDType[r]])) = CtUnqual(want)) then begin Result := r; Exit; end;
      end;
      d := CtDNextInScope[d];
    end;
  end;
  { one giving a class, where the target is none: a base's may give a
    scalar. clang CanProxy<RecordType>'s operator CanQual<T> was taken for
    `const RecordType *RT = T->getAs<RecordType> ()` over CanProxyBase's
    operator const T *, and the C cast a struct to a pointer (SemaAccess) }
  if (Result >= 0) and not ((want >= 0) and not CxsIsClassT(CtUnqual(want)) and
     CxsIsClassT(CtUnqual(CtNonRef(CtTSub[CtDType[Result]])))) then Exit;
  bl := CtDBases[cls];
  for i := 0 to CtListLen(bl) - 1 do
  begin
    r := CxsConvFn(CtTDecl[CtUnqual(CtBType[CtListAt(bl, i)])], want, depth + 1);
    if (r >= 0) and not CxsIsClassT(CtUnqual(CtNonRef(CtTSub[CtDType[r]]))) then begin Result := r; Exit; end;
    if (r >= 0) and (Result < 0) then Result := r;
  end;
end;

{ a conversion function of cls (or a base) to a pointer type (to object),
  -1: the operand of a builtin `*` or `[]` ([over.built]/6, /14) }
function CxsConvFnToPtr(cls: Integer; depth: Integer): Integer;
var d, bl, i, rt: Integer;
begin
  Result := -1;
  if (cls < 0) or (depth > CXX_CLASS_DEPTH) then Exit;
  if CtDInner[cls] >= 0 then
  begin
    d := CtSFirst[CtDInner[cls]];
    while d >= 0 do
    begin
      if (CtDKind[d] = cdkFunc) and ((CtDFlags[d] and cdfConv) <> 0) and (CtDType[d] >= 0) then
      begin
        rt := CtUnqual(CtNonRef(CtTSub[CtDType[d]]));
        if (rt >= 0) and CxsIsPtr(rt) then begin Result := d; Exit; end;
      end;
      d := CtDNextInScope[d];
    end;
  end;
  bl := CtDBases[cls];
  for i := 0 to CtListLen(bl) - 1 do
  begin
    Result := CxsConvFnToPtr(CtTDecl[CtUnqual(CtBType[CtListAt(bl, i)])], depth + 1);
    if Result >= 0 then Exit;
  end;
end;

{ a conversion function of cls (or a base) to a pointer or reference to a
  function, -1: a call of an object with no operator() goes through it
  ([over.call.object]/2, a surrogate call function) }
function CxsConvFnToFnPtr(cls: Integer; depth: Integer): Integer;
var d, bl, i, rt: Integer;
begin
  Result := -1;
  if (cls < 0) or (depth > CXX_CLASS_DEPTH) then Exit;
  if CtDInner[cls] >= 0 then
  begin
    d := CtSFirst[CtDInner[cls]];
    while d >= 0 do
    begin
      if (CtDKind[d] = cdkFunc) and ((CtDFlags[d] and cdfConv) <> 0) and (CtDType[d] >= 0) then
      begin
        rt := CtUnqual(CtNonRef(CtTSub[CtDType[d]]));
        if (rt >= 0) and ((CtTKind[rt] = ctkFunc) or
           CxsIsPtr(rt) and (CtTSub[rt] >= 0) and (CtTKind[CtUnqual(CtTSub[rt])] = ctkFunc)) then
        begin Result := d; Exit; end;
      end;
      d := CtDNextInScope[d];
    end;
  end;
  bl := CtDBases[cls];
  for i := 0 to CtListLen(bl) - 1 do
  begin
    Result := CxsConvFnToFnPtr(CtTDecl[CtUnqual(CtBType[CtListAt(bl, i)])], depth + 1);
    if Result >= 0 then Exit;
  end;
end;

{ a class operand of a builtin `*` or `[]` converted to the pointer its
  conversion function gives (fmt's format_to_result, `operator char * ()
  const`: `auto end = fmt::format_to (buf, ...); *end = 0;` was
  "indirection through a non-pointer", ranges-test) }
procedure CxsClassToPtr(n: Integer);
var f: Integer;
begin
  if not CxsIsClassT(CtUnqual(CtNType[n])) then Exit;
  f := CxsConvFnToPtr(CtTDecl[CtUnqual(CtNType[n])], 0);
  if f < 0 then Exit;
  CxsConvertArg(n, CtNonRef(CtTSub[CtDType[f]]), cxcUser, f);
end;

{ a class-typed operand used by a builtin operator: through its conversion function }
{ a non-const conversion function of cls (or a base) to an lvalue
  reference to an arithmetic or enum type, -1 }
function CxsConvFnToLRefScalar(cls: Integer; depth: Integer): Integer;
var d, bl, i, rt: Integer;
begin
  Result := -1;
  if (cls < 0) or (depth > CXX_CLASS_DEPTH) then Exit;
  if CtDInner[cls] >= 0 then
  begin
    d := CtSFirst[CtDInner[cls]];
    while d >= 0 do
    begin
      if (CtDKind[d] = cdkFunc) and ((CtDFlags[d] and cdfConv) <> 0) and (CtDType[d] >= 0) and
         (CtTSub[CtDType[d]] >= 0) and (CtTKind[CtTSub[CtDType[d]]] = ctkLRef) then
      begin
        rt := CtTSub[CtTSub[CtDType[d]]];
        if (rt >= 0) and ((CtTCv[rt] and CtCvConst) = 0) and CxsIsScalarArith(CtUnqual(rt)) then begin Result := d; Exit; end;
      end;
      d := CtDNextInScope[d];
    end;
  end;
  bl := CtDBases[cls];
  for i := 0 to CtListLen(bl) - 1 do
  begin
    Result := CxsConvFnToLRefScalar(CtTDecl[CtUnqual(CtBType[CtListAt(bl, i)])], depth + 1);
    if Result >= 0 then Exit;
  end;
end;

procedure CxsClassToScalar(n, want: Integer);
var f: Integer;
begin
  if not CxsIsClassT(CtUnqual(CtNType[n])) then Exit;
  f := CxsConvFn(CtTDecl[CtUnqual(CtNType[n])], want, 0);
  if f < 0 then begin CxsError(n, 'no conversion from ' + CtTypeStr(CtNType[n]) + ' for a builtin operator'); Exit; end;
  CxsConvertArg(n, CtNonRef(CtTSub[CtDType[f]]), cxcUser, f);
end;

{ convert argument node n to parameter type pt by the way overload resolution chose }
procedure CxsConvertArg(n, pt, kind, udecl: Integer);
var cls, args: Integer;
begin
  if (CtNKind[n] = cnkInitList) and ((CtNType[n] < 0) or
     ((pt >= 0) and (CtTKind[CtUnqual(CtNonRef(pt))] = ctkArray))) then
  begin
    { a braced list argument initializes the parameter (copy-list-init);
      also one already typed when the parameter is an array or a
      reference to one, as CxoRow took it;
      a template-id parameter type is its instance, as CxoRow saw it }
    pt := CxoExistingTarget(pt);
    CxsInitListTo(n, CtUnqual(CtNonRef(pt)));
    if CtIsRef(pt) then CxsConvert(n, pt);
    Exit;
  end;
  if (kind = cxcUser) and (udecl >= 0) and ((CtDFlags[udecl] and cdfCtor) <> 0) then
  begin
    { a converting constructor makes a prvalue of its class; an
      inherited one (a base's constructor, chosen for the derived target)
      becomes the derived class's forwarding constructor }
    cls := CxsMemberScopeClass(udecl);
    if CxsIsClassT(CtUnqual(CxsResolveT(CtNonRef(pt)))) and (CtTDecl[CtUnqual(CxsResolveT(CtNonRef(pt)))] <> cls) and
       CxsDerivesFrom(CtTDecl[CtUnqual(CxsResolveT(CtNonRef(pt)))], cls, 0) then
    begin
      cls := CtTDecl[CtUnqual(CxsResolveT(CtNonRef(pt)))];
      udecl := CxsInheritChosen(cls, udecl);
    end;
    CxsWrap(n, cnkConstruct);
    args := CtNA[n];
    CtNA[n] := -1;
    CtNKid[n] := args;
    CtNNext[args] := -1;
    CtNDecl[n] := udecl;
    CxsMarkUsed(udecl);
    CtNType[n] := CtTyClass(cls);
    CtNCat[n] := ccPrvalue;
    CxsConvert(args, CtListAt(CxoParams(udecl), 0));
    { the converting constructor's remaining parameters take their
      defaults: `x / 2` through gcc's `sreal (int64_t sig, int exp = 0)`
      passed no exp at all, so the callee read a stack word (an
      ASLR-dependent zero divisor in ipa-fnsummary) }
    if CtListLen(CxoParams(udecl)) > 1 then CxsDefaults(n, udecl, 1);
    CxsConvert(n, pt);
    Exit;
  end;
  if (kind = cxcUser) and (udecl >= 0) then
  begin
    { a conversion function: obj.operator T() }
    CxsWrap(n, cnkCall);
    args := CtNA[n];
    CtNA[n] := CtNode(cnkMember, CtNTok[n]);
    CxsSetDone(CtNA[n]);
    CxsMakeMember(CtNA[n], args, udecl);
    CtNDecl[n] := udecl;
    CxsMarkUsed(udecl);
    CxsSetFromDeclared(n, CxsCallRet(udecl));
    CxsConvert(n, pt);
    Exit;
  end;
  CxsConvert(n, pt);
end;

{ make n (analysed) a value of type t: an implicit conversion node unless
  nothing changes. A reference t binds. }
{ a pointer or reference to a function: where an overload set may go }
function CxsIsFuncTarget(t: Integer): Boolean;
begin
  Result := False;
  if t < 0 then Exit;
  if (CtTKind[t] = ctkPtr) or CtIsRef(t) then t := CtTSub[t];
  t := CxsResolveT(CtUnqual(t));   { first: it may make types, growing CtTKind }
  if (CtTKind[t] = ctkMemPtr) and (CtTSub[t] >= 0) then t := CxsResolveT(CtUnqual(CtTSub[t]));
  Result := CtTKind[t] = ctkFunc;
end;

{ two function types the same for [over.over]: return and parameter types
  (resolved), variadic and cv; noexcept is not part of the match }
function CxsSameFuncType(a, b: Integer): Boolean;
var i: Integer;
begin
  Result := False;
  if (a < 0) or (b < 0) or (CtTKind[a] <> ctkFunc) or (CtTKind[b] <> ctkFunc) then Exit;
  if CxsResolveT(CtTSub[a]) <> CxsResolveT(CtTSub[b]) then Exit;
  if CtListLen(CtTList[a]) <> CtListLen(CtTList[b]) then Exit;
  if ((CtTFlags[a] xor CtTFlags[b]) and ctfVariadic) <> 0 then Exit;
  for i := 0 to CtListLen(CtTList[a]) - 1 do
    if CxsResolveT(CtListAt(CtTList[a], i)) <> CxsResolveT(CtListAt(CtTList[b], i)) then Exit;
  Result := True;
end;

{ [over.over]: the function an overload-set name n denotes where a value of
  function type ft is wanted (a function pointer or reference parameter,
  `ostream& (*)(ostream&)` for std::endl). A non-template whose type is ft
  wins; else the one template that deduces to ft. -1 when none or more than
  one fits. Overload resolution asks this through CxoAddrOfHook. }
{ is function template d the same entity as one in seen[0..cnt-1]: on the
  CtDPrev chain either way, or declared in the same scope under the same
  name with as many template parameters (a declaration and its later
  definition are not chained; both specialized to the target type here,
  they are one candidate). The index found, -1 none }
function CxsSameTmplSeen(d: Integer; const seen: array of Integer; cnt: Integer): Integer;
var j, w, k: Integer;
begin
  for j := 0 to cnt - 1 do begin
    Result := j;
    if seen[j] = d then Exit;
    w := CtDPrev[d]; k := 0;
    while (w >= 0) and (k < 64) do begin if w = seen[j] then Exit; w := CtDPrev[w]; Inc(k); end;
    w := CtDPrev[seen[j]]; k := 0;
    while (w >= 0) and (k < 64) do begin if w = d then Exit; w := CtDPrev[w]; Inc(k); end;
    if (CtDScope[d] = CtDScope[seen[j]]) and (CtDName[d] = CtDName[seen[j]]) and
       (CtListLen(CxtParams(d)) = CtListLen(CxtParams(seen[j]))) then Exit;
  end;
  Result := -1;
end;

function CxsAddrOfOverload(n, ft: Integer): Integer;
var l, i, j, d, f, targs, spec, nt, nf, mcls, dcls: Integer; mem: Boolean; seen: array of Integer;
begin
  Result := -1;
  if (n < 0) or (ft < 0) then Exit;
  { a pointer to member function (`&state::add_equal_cond` to a
    `void (state::*)(value *, value *)` parameter, gcc sym-exec-state.cc):
    the non-static members of that function type }
  { ...through a reference to one first (std::pair's `const T &` with T a
    pointer to member function: clang ContainerModeling's CallDescriptionMap
    entries `{{...}, &ContainerModeling::handleErase}`, handleErase
    overloaded) }
  if CtIsRef(CtUnqual(ft)) then ft := CtTSub[CtUnqual(ft)];
  ft := CxsResolveT(CtUnqual(ft));
  mem := (CtTKind[ft] = ctkMemPtr) and (CtTSub[ft] >= 0);
  mcls := -1;
  if mem and (CtTSub2[ft] >= 0) then mcls := CxsClassOf(CtUnqual(CtTSub2[ft]));
  if mem then ft := CtTSub[ft];
  if CtTKind[ft] = ctkPtr then ft := CtTSub[ft];
  if CtIsRef(ft) then ft := CtTSub[ft];
  ft := CxsResolveT(CtUnqual(ft));
  if CtTKind[ft] <> ctkFunc then Exit;
  l := CtNList[n];
  if l < 0 then Exit;
  nf := 0; f := -1;
  for i := 0 to CtListLen(l) - 1 do
  begin
    d := CxsTarget(CtListAt(l, i));
    if (CtDKind[d] = cdkFunc) and (CxsIsNonStaticMember(d) = mem) and
       CxsSameFuncType(CxsResolveT(CtDType[d]), ft) then
    begin
      { a member of the target's class or of one of its bases only
        ([conv.mem]/2): clang Stmt.cpp's `children_t Stmt::*` took
        WhileStmt's own children, and the Stmt overload meant to lose won }
      dcls := -1;
      if mem and (CtDScope[d] >= 0) and (CtSKind[CtDScope[d]] = cskClass) then dcls := CtSOwner[CtDScope[d]];
      if (mcls >= 0) and (dcls >= 0) and (dcls <> mcls) and not CxoIsBaseOf(dcls, mcls) then Continue;
      Inc(nf); f := d;
    end;
  end;
  if nf = 1 then begin Result := f; Exit; end;
  if nf > 1 then Exit;
  nt := 0;
  SetLength(seen, CtListLen(l));
  for i := 0 to CtListLen(l) - 1 do
  begin
    d := CxsTarget(CtListAt(l, i));
    { an instance's member template has a template for its pattern
      (C2<int>::A<P>): CxsTmplFunc looks through it }
    if CxsTmplFunc(d) < 0 then Continue;
    { a function template declared, then defined, is in the set twice:
      one template, so one candidate (doctest's TEST_CASE_TEMPLATE,
      `template <typename T> static void func ();` before its body:
      TestCase (func<Type>, ...) found two and took neither, "no viable
      function for a call to TestCase", 13 nlohmann unit tests) }

    targs := CxtDeduceFromType(d, CtNTArgs[n], ft);
    { every template argument written (&MB<int>::Impl<P>): the
      specialization, its type resolved, is the test. Deducing from the
      target type left an instance's member template's trailing
      decltype unevaluated, so googletest's two SFINAE-split
      MatchAndExplainImpl<P> both missed }
    if (targs < 0) and (CtNTArgs[n] >= 0) and (CtListLen(CtNTArgs[n]) = CtListLen(CxtParams(d))) then
      targs := CxsResolveArgTypes(CtNTArgs[n]);
    if targs < 0 then Continue;
    spec := CxtSpecialize(d, targs);
    if (spec < 0) or not CxsSameFuncType(CxsResolveT(CtDType[spec]), ft) then Continue;
    if (nt > 0) and (spec = f) then Continue;
    j := CxsSameTmplSeen(d, seen, nt);
    if j >= 0 then begin
      { the same template again: keep the specialization of the one with
        a body (the definition), which is the one emitted }
      if (CtDBody[spec] >= 0) or ((CxsTmplFunc(d) >= 0) and (CtDBody[CxsTmplFunc(d)] >= 0)) then f := spec;
      Continue;
    end;
    seen[nt] := d;
    Inc(nt); f := spec;
  end;
  if nt = 1 then Result := f;
end;

{ integer vectors of the same element size: a comparison's result (signed
  elements) converts to the unsigned vector without a cast, as in g++ }
function CxsVecSameShape(a, b: Integer): Boolean;
begin
  Result := (CtVecBytes(a) > 0) and (CtVecBytes(a) = CtVecBytes(b)) and
            (CxsVecElemSize(a) = CxsVecElemSize(b)) and
            (CtTKind[CtVecElem(a)] = ctkBuiltin) and (CtTKind[CtVecElem(b)] = ctkBuiltin) and
            not (CtTB[CtVecElem(a)] in [ctbFloat, ctbDouble]) and not (CtTB[CtVecElem(b)] in [ctbFloat, ctbDouble]);
end;

{ CxtAddrOfHook: the function of an overload-set value template argument n
  for a parameter of type t, -1 when t takes no function or none fits }
function CxsAddrOfTArg(n, t: Integer): Integer;
begin
  Result := -1;
  if CxsIsFuncTarget(t) then Result := CxsAddrOfOverload(n, t);
end;

procedure CxsConvert(n, t: Integer);
var src, dst, cls, args, f: Integer; uics: TCxoIcs;
begin
  if t < 0 then Exit;
  if (CtNKind[n] = cnkName) and (CtNList[n] >= 0) and
     ((CtNType[n] < 0) or (CtListLen(CtNList[n]) > 1)) and CxsIsFuncTarget(t) then
  begin
    { an overload set to a function pointer or reference: the one that fits }
    f := CxsAddrOfOverload(n, t);
    if f < 0 then begin CxsError(n, 'no function in the overload set `' + CtNStr[n] + '` fits ' + CtTypeStr(t)); Exit; end;
    CtNDecl[n] := f;
    CtNType[n] := CtDType[f];
    CtNCat[n] := ccLvalue;
    CxsMarkUsed(f);
  end
  else if (CtNKind[n] = cnkUnary) and (CtNOp[n] = '&') and (CtNType[n] < 0) and (CtNList[n] >= 0) and
          CxsIsFuncTarget(t) then
  begin
    { &C::f of an overload set to a pointer to member function }
    f := CxsAddrOfOverload(n, t);
    if f < 0 then begin CxsError(n, 'no member function in the overload set fits ' + CtTypeStr(t)); Exit; end;
    CtNDecl[n] := f;
    CtNDecl[CtNA[n]] := f;
    if CxsIsNonStaticMember(f) then
      CtNType[n] := CtTyMemPtr(CxsResolveT(CtDType[f]), CtTyClass(CxsMemberScopeClass(f)))
    else
    begin
      { &f of free functions or static members: a function pointer, its
        operand the one chosen }
      CtNList[CtNA[n]] := CtListFrom([f], 1);
      CtNTArgs[CtNA[n]] := -1;
      CtNType[CtNA[n]] := CxsResolveT(CtDType[f]);
      CtNCat[CtNA[n]] := ccLvalue;
      CtNType[n] := CtTyPtr(CxsResolveT(CtDType[f]));
    end;
    CtNCat[n] := ccPrvalue;
    CxsMarkUsed(f);
  end;
  src := CtNType[n];
  { the target as overload resolution saw it (CxoIcs): a closed template-id
    is its existing instance }
  t := CxoExistingTarget(t);
  if (src >= 0) and ((CtVecBytes(t) > 0) or (CtVecBytes(src) > 0)) and not CxsIsClassT(CtUnqual(src)) and not CxsIsClassT(CtUnqual(t)) and
     not CtIsRef(t) and (CtUnqual(CtNonRef(src)) <> CtUnqual(t)) and not CxsIsVoid(t) and not CxsVecSameShape(src, t) then
    CxsError(n, 'no conversion from ' + CtTypeStr(src) + ' to ' + CtTypeStr(t) + ' without a cast');
  if CtIsRef(t) then
  begin
    dst := CtTSub[t];
    { a reference to a class from an unrelated class with a conversion
      function to it (gcc value_range::operator const vrange &): call it and
      bind its result. Converting to the class by value first sliced a copy
      into an abstract base, so ranger's gimple_infer_range::range() handed
      out a vrange whose vtable held only __cxa_pure_virtual }
    if CxsIsClassT(CtUnqual(src)) and CxsIsClassT(CtUnqual(dst)) and
       (CtUnqual(src) <> CtUnqual(dst)) and
       not CxsDerivesFrom(CtTDecl[CtUnqual(src)], CtTDecl[CtUnqual(dst)], 0) then
    begin
      f := CxsConvFnTo(CtTDecl[CtUnqual(src)], CtTDecl[CtUnqual(dst)], 0);
      if (f >= 0) and ((CtDFlags[f] and cdfExplicit) = 0) then
      begin
        CxsConvertArg(n, t, cxcUser, f);
        Exit;
      end;
    end;
    { a reference to a class from an unrelated class or a scalar of another
      type: convert first, bind the temporary }
    if (CtUnqual(src) <> CtUnqual(dst)) and not
       (CxsIsClassT(CtUnqual(src)) and CxsIsClassT(CtUnqual(dst)) and
        CxsDerivesFrom(CtTDecl[CtUnqual(src)], CtTDecl[CtUnqual(dst)], 0)) and
       (CtTKind[dst] <> ctkFunc) then
    begin
      CxsConvert(n, CtUnqual(dst));
    end;
    CxsWrap(n, cnkCast);
    CtNIVal[n] := cxcImplicit;
    CtNType[n] := t;
    CtNCat[n] := ccLvalue;
    Exit;
  end;
  if CxsIsClassT(CtUnqual(src)) and not CxsIsClassT(CtUnqual(t)) and not CxsIsVoid(t) then
  begin
    { a class to a scalar: through its conversion function }
    CxsClassToScalar(n, CtUnqual(t));
    src := CtNType[n];
  end;
  if CtUnqual(src) = CtUnqual(t) then
  begin
    if CxsIsClassT(CtUnqual(t)) and (CtNCat[n] <> ccPrvalue) then
    begin
      { a copy of a class lvalue: the copy constructor (an implicit trivial
        copy is a C struct copy) }
      cls := CtTDecl[CtUnqual(t)];
      if not CxsNontrivialCopy(cls, 0) then Exit;
      CxsWrap(n, cnkConstruct);
      args := CtNA[n];
      CtNA[n] := -1;
      CtNKid[n] := args;
      CtNNext[args] := -1;
      CtNType[n] := CtUnqual(t);
      CtNCat[n] := ccPrvalue;
      CtNDecl[n] := -1;
      { with no user copy or move constructor the implicit one copies, as
        CxsConstructNode does for direct-initialization: resolving among
        the user constructors alone let a constructor template win
        (generic_wide_int's template <T> (const T &) for std::swap's
        _Tp __tmp = std::move (__a), which read the uninitialized len of a
        default-constructed wide_int: pxx-built cc1 crashed in ifcombine) }
      if CxsHasUserCtor(cls) and ((CxsCopyCtor(cls) >= 0) or (CxsMoveCtor(cls) >= 0)) then
        CtNDecl[n] := CxoResolve(CxsCtorSet(cls), CtListFrom([args], 1), -1, -1, CxsScope);
      CtNDecl[n] := CxsInheritChosen(cls, CtNDecl[n]);
      if CtNDecl[n] >= 0 then
      begin
        CxsMarkUsed(CtNDecl[n]);
        CxsConvert(args, CtListAt(CxoParams(CtNDecl[n]), 0));
      end
      else
      begin
        { the implicit copy; from an xvalue the implicit move (`T x =
          std::move (y);`, libstdc++'s sort `__val = std::move (*__i)`:
          gcc text-art/ruler.cc copied a label whose styled_string has a
          deleted copy constructor, undefined at link) }
        if (CtNCat[args] = ccXvalue) and (CxsCopyCtor(cls) < 0) and (CxsMoveCtor(cls) < 0) then
          CtNIVal[n] := 1;
        CxsConvert(args, CtTyLRef(CtTyCv(CtUnqual(t), CtCvConst)));
      end;
    end;
    Exit;
  end;
  if CxsIsClassT(CtUnqual(t)) then
  begin
    { derived to base by value (slicing), or a converting constructor }
    if CxsIsClassT(CtUnqual(src)) and CxsDerivesFrom(CtTDecl[CtUnqual(src)], CtTDecl[CtUnqual(t)], 0) and
       ((CtNCat[n] = ccXvalue) or (CtNCat[n] = ccPrvalue)) and (CtTCv[src] = 0) then
    begin
      { an xvalue (a returned local, std::move(d)) slices through the
        base's move constructor: bound as Base&& }
      { and so does a prvalue, materialized ([conv.rval]): llvm
        Expected::takeError's `HasError ? Error (...) : Error::success ()`
        with ErrorSuccess derived from Error called Error's deleted copy
        constructor, undefined at link (36 SupportTests objects) }
      CxsConvert(n, CtTyRRef(CtUnqual(t)));
      CxsWrap(n, cnkUnary);
      CtNOp[n] := '*';
      CtNType[n] := CtUnqual(t);
      CtNCat[n] := ccXvalue;
      CxsConvert(n, t);
      Exit;
    end;
    if CxsIsClassT(CtUnqual(src)) and CxsDerivesFrom(CtTDecl[CtUnqual(src)], CtTDecl[CtUnqual(t)], 0) then
    begin
      CxsConvert(n, CtTyLRef(CtTyCv(CtUnqual(t), CtCvConst)));
      CxsWrap(n, cnkUnary);
      CtNOp[n] := '*';
      CtNType[n] := CtTyCv(CtUnqual(t), CtCvConst);
      CtNCat[n] := ccLvalue;
      CxsConvert(n, t);
      Exit;
    end;
    { copy-initialization from another class ([dcl.init]/17.6.3,
      [over.match.copy]): T's converting constructors, whose argument may not
      need a user conversion of its own, and the source's conversion
      functions, as CxoUser ranks them. When a conversion function wins,
      it is the one: nlohmann json's `binary_t b = j` went through
      binary_t (const std::vector<uint8_t> &) and json's conversion to a
      vector, the array path ("type must be array, but is binary") }
    if CxsIsClassT(CtUnqual(src)) then
    begin
      CxoUser(src, CtNCat[n], n, CtUnqual(t), uics);
      if (uics.Kind = cxcUser) and not uics.Ambiguous and (uics.UserDecl >= 0) and
         ((CtDFlags[uics.UserDecl] and cdfConv) <> 0) then
      begin
        CxsConvertArg(n, CtUnqual(t), cxcUser, uics.UserDecl);
        Exit;
      end;
    end;
    args := CxsClone(n);
    CxsSetDone(args);
    CtNNext[args] := -1;
    cls := CxsConstructNode(CtNTok[n], CtTDecl[CtUnqual(t)], CtListFrom([args], 1), False);
    { move the construct node's content into n }
    CtNKind[n] := cnkConstruct;
    CtNA[n] := -1; CtNB[n] := -1; CtNC[n] := -1;
    CtNKid[n] := CtNKid[cls];
    CtNDecl[n] := CtNDecl[cls];
    CtNType[n] := CtNType[cls];
    CtNCat[n] := ccPrvalue;
    CtNIVal[n] := 0; CtNStr[n] := ''; CtNOp[n] := ''; CtNList[n] := -1;
    Exit;
  end;
  { arrays and functions decay first }
  if (src >= 0) and (CtTKind[src] = ctkArray) and (CtTKind[CtUnqual(t)] = ctkPtr) then
  begin
    CxsWrap(n, cnkCast);
    CtNIVal[n] := cxcImplicit;
    CtNType[n] := CtUnqual(t);
    CtNCat[n] := ccPrvalue;
    Exit;
  end;
  CxsWrap(n, cnkCast);
  CtNIVal[n] := cxcImplicit;
  CtNType[n] := CtUnqual(t);
  CtNCat[n] := ccPrvalue;
end;

function CxsBoolT: Integer;
begin
  Result := CtTBuiltin[ctbBool];
end;

{ the size of an element of vector t }
function CxsVecElemSize(t: Integer): Integer;
var al: Integer;
begin
  if not CxbSizeAlign(CtVecElem(t), Result, al) then Result := 1;
end;

function CxsVecBinary(n: Integer; const op: AnsiString; a, b, ta, tb: Integer): Integer; forward;

{ n becomes `a op 0`, a being n's vector operand in slot A }
procedure CxsVecAgainstZero(n: Integer; const op: AnsiString);
var z: Integer;
begin
  z := CtNode(cnkIntLit, CtNTok[n]);
  CtNType[z] := CtTBuiltin[ctbInt];
  CxsSetDone(z);
  CtNKind[n] := cnkBinary; CtNOp[n] := op; CtNB[n] := z; CtNCat[n] := ccPrvalue;
  CtNType[n] := CxsVecBinary(n, op, CtNA[n], z, CtUnqual(CtNonRef(CtNType[CtNA[n]])), CtTBuiltin[ctbInt]);
end;

procedure CxsToBool(n: Integer);
begin
  if CtVecBytes(CtNType[n]) > 0 then begin CxsError(n, 'a vector where a condition is needed'); Exit; end;
  if CxsIsBuiltin(CtNType[n], ctbBool) then Exit;
  if CxsIsClassT(CtUnqual(CtNType[n])) then
    CxsClassToScalar(n, CxsBoolT);   { contextual conversion: operator bool() }
  CxsConvert(n, CxsBoolT);
end;

{ decay for a value use: arrays and functions to pointers, lvalue-to-rvalue }
procedure CxsDecay(n: Integer);
var t: Integer;
begin
  t := CtNType[n];
  if t < 0 then Exit;
  if CtTKind[t] = ctkArray then CxsConvert(n, CtTyPtr(CtTSub[t]))
  else if CtTKind[t] = ctkFunc then CxsConvert(n, CtTyPtr(t));
end;

{ ---------------------------------------------------------------- calls }

{ __builtin_FILE (), __builtin_LINE () and __builtin_FUNCTION (): node n made
  the literal for token tok in the function now analysed; False for any
  other node }
function CxsLocBuiltin(n, tok: Integer): Boolean;
var s: AnsiString;
begin
  Result := (CtNKind[n] = cnkBuiltinCall) and (CtNKid[n] < 0) and ((CtNStr[n] = '__builtin_FILE') or
            (CtNStr[n] = '__builtin_LINE') or (CtNStr[n] = '__builtin_FUNCTION'));
  if not Result then Exit;
  if (tok < 0) or (tok >= CxTokN) then tok := CxTokN - 1;
  CtNTok[n] := tok;
  if CtNStr[n] = '__builtin_LINE' then begin
    CtNKind[n] := cnkIntLit;
    CtNStr[n] := AIntToStr(CxTokLine[tok]);
    CtNIVal[n] := CxTokLine[tok];
    CtNType[n] := CtTBuiltin[ctbInt];
    CtNCat[n] := ccPrvalue;
    Exit;
  end;
  s := '';
  if CtNStr[n] = '__builtin_FILE' then s := CxFiles[CxTokFile[tok]]
  else if CxsFn >= 0 then s := CtDName[CxsFn];
  CtNKind[n] := cnkStrLit;
  CtNStr[n] := s;
  CtNIVal[n] := 1;
  CtNType[n] := CtTyArray(CtTyCv(CtTBuiltin[ctbChar], CtCvConst), Length(s) + 1);
  CtNCat[n] := ccLvalue;
end;

{ fill the default arguments call n lacks for function f }
procedure CxsDefaults(n, f, have: Integer);
var ps, i, p, ins, cnt, dn, sBase: Integer;
begin
  CxoSpecDefaults(f);
  { a member of a class template instance shares its pattern'''s parameters
    (and their defaults) until its body is instantiated: instantiated now,
    a default naming the class'''s parameters (`num_elements = N` of gcc
    trailing_wide_ints<N>::extra_size) is the instance'''s value }
  if (CtDBody[f] < 0) and (CtDPattern[f] >= 0) and (CtDInner[f] >= 0) and
     ((CtDInner[CtDPattern[f]] = CtDInner[f]) or (CtSOwner[CtDInner[f]] <> f)) then
    CxtInstantiateFunc(f);
  { instantiated first also when f is a function template's
    specialization still holding the pattern's parameters (its owner is
    the pattern, not f): analysed in the pattern's context, a dependent
    `_Alloc()` default read as a scalar T() and a literal 0 stayed written
    into the shared node, so every later instance called allocator(0)
    (gcc's opts-common.cc: a std::string member initializer next to a
    string built in an out-of-line constructor) }
  if CtDInner[f] < 0 then Exit;
  ps := CtDInner[f];
  i := 0;
  cnt := 0;
  p := CtSFirst[ps];
  while p >= 0 do
  begin
    if CtDKind[p] = cdkParam then
    begin
      if i >= have then
      begin
        dn := CtDBody[p];
        if dn < 0 then begin CxsError(n, 'too few arguments'); Exit; end;
        { `const char *file = __builtin_FILE ()`: where the call is, so each
          call has its own (gcc dumpfile.h, gimple.h) }
        if (CtNKind[dn] = cnkBuiltinCall) and (CtNKid[dn] < 0) and (Copy(CtNStr[dn], 1, 10) = '__builtin_') then
        begin
          ins := CtNode(cnkBuiltinCall, CtNTok[n]);
          CtNStr[ins] := CtNStr[dn];
          if CxsLocBuiltin(ins, CtNTok[n]) then
          begin
            CxsSetDone(ins);
            CxsAppendKid(n, ins);
            CxsConvert(ins, CtDType[p]);
            Inc(cnt); Inc(i);
            p := CtDNextInScope[p];
            Continue;
          end;
        end;
        { analyse in the function's parameter scope, once; the call gets a copy wrapper }
        if not CxsIsDone(dn) then
        begin
          ins := CxsScope;
          CxsScope := ps;
          sBase := CxsHoldBase; CxsHoldBase := CxsHoldN;
          { a braced default initializes the parameter (copy-list-init:
            gcc c-parser'''s `attr_state = {}`) }
          if (CtNKind[dn] = cnkInitList) and (CtNType[dn] < 0) then
          begin
            { the type resolved first: `std::string_view s = {}` on a
              function only declared here names basic_string_view<char>
              not yet instantiated, and no constructor was seen (cmake's
              cmJoin(..., cm::string_view initial = {})) }
            CxsInitListTo(dn, CtUnqual(CtNonRef(CxsResolveT(CtDType[p]))));
            CxsSetDone(dn);
          end
          else begin
            CxsExpr(dn);
            { a function template-id naming one specialization, as a
              written argument has it: `function_ref<void (const Value *)>
              Func = NoopCallback<StripKind>` stayed an overload set with
              no type, and the constructor template saw nothing to convert
              (llvm Value.cpp:707) }
            CxsTemplateIdArg(dn);
          end;
          CxsScope := ins;
          CxsHoldBase := sBase;
        end;
        ins := CtNode(cnkCast, CtNTok[n]);
        CtNIVal[ins] := 7;   { a default argument: emit A as is }
        CtNA[ins] := dn;
        CtNType[ins] := CtNType[dn];
        CtNCat[ins] := CtNCat[dn];
        CxsSetDone(ins);
        CxsAppendKid(n, ins);
        CxsConvert(ins, CtDType[p]);
        Inc(cnt);
      end;
      Inc(i);
    end;
    p := CtDNextInScope[p];
  end;
end;

{ convert the kids of call n (from index first) to the chosen function's parameters }
var
  { the call node CxsResolveOrDie last resolved, and CxoResolveSerial
    right after: CxsCallArgs's conversions are that resolution's only
    while no other ran }
  CxsResolvedFor: Integer = -1;
  CxsResolvedSerial: Integer = -1;

procedure CxsCallArgs(n, f, first: Integer);
var params, k, i, np, have, na: Integer; variadic, stale: Boolean; t: Integer;
    kinds, decls: array of Integer; tmp: TCxoIcs;
begin
  { the conversions of the chosen candidate, copied: converting one
    argument can analyse the default arguments of a converting
    constructor, whose own overload resolution refills (and resizes)
    CxoConvKind and CxoConvDecl }
  SetLength(kinds, Length(CxoConvKind));
  SetLength(decls, Length(CxoConvDecl));
  for i := 0 to Length(CxoConvKind) - 1 do kinds[i] := CxoConvKind[i];
  for i := 0 to Length(CxoConvDecl) - 1 do decls[i] := CxoConvDecl[i];
  params := CxoParams(f);
  np := CtListLen(params);
  variadic := (CtTFlags[CtDType[f]] and ctfVariadic) <> 0;
  { between the resolution and here, the callee's return type or its use
    can instantiate code that resolves calls of its own, overwriting the
    conversions: llvm DirectedGraphTest's scc_begin (G) found them empty
    and read past them (a compiler segfault), and with another call's
    left there it would convert by that call's. Then each argument's
    conversion again, from its parameter }
  na := CtKidCount(n);
  stale := (Length(kinds) < na) or ((CxsResolvedFor = n) and (CxsResolvedSerial <> CxoResolveSerial));
  if stale then
  begin
    SetLength(kinds, na + 1); SetLength(decls, na + 1);
    k := CtNKid[n]; i := 0;
    while k >= 0 do
    begin
      kinds[i] := cxcStandard; decls[i] := -1;
      if (i >= first) and (i - first < np) then
      begin
        CxoIcsClear(tmp);
        CxoIcs(CxoElemType(k), CtNCat[k], k, CtListAt(params, i - first), True, tmp);
        kinds[i] := tmp.Kind;
        if (tmp.Kind = cxcStandard) and (tmp.Rank = cxrExact) and not tmp.RefBind then kinds[i] := cxcIdentity;
        decls[i] := tmp.UserDecl;
      end;
      Inc(i); k := CtNNext[k];
    end;
  end;
  i := 0;
  have := 0;
  k := CtNKid[n];
  while k >= 0 do
  begin
    if i >= first then
    begin
      if i - first < np then
        CxsConvertArg(k, CtListAt(params, i - first), kinds[i], decls[i])
      else if variadic then
      begin
        CxsDecay(k);
        t := CtUnqual(CtNType[k]);
        if CxsIsBuiltin(t, ctbFloat) then CxsConvert(k, CtTBuiltin[ctbDouble])
        else if CxsIsScalarArith(t) and CtIsIntegral(CxsPromote(t)) and (CxsPromote(t) <> t) then
          CxsConvert(k, CxsPromote(t));
      end;
      Inc(have);
    end;
    Inc(i);
    k := CtNNext[k];
  end;
  if have < np then CxsDefaults(n, f, have);
end;

{ before a failed resolution's error: the arguments' types and the
  candidates, as g++ lists them, so a census line says why. (lexer<...>'s
  begin_token (integral_constant<bool, adapter_token>{}) said only "no
  viable function"; the argument's value was the question) }
procedure CxsNoteCall(cands, args, obj: Integer);
var i, a: Integer; s: AnsiString;
begin
  if CxtProbe > 0 then Exit;
  s := '';
  if obj >= 0 then s := 'object ' + CxsGnuType(CtNType[obj]) + '; ';
  for i := 0 to CtListLen(args) - 1 do
  begin
    a := CtListAt(args, i);
    if i > 0 then s := s + ', ';
    if CtNKind[a] = cnkInitList then s := s + '{...}'
    else if CtNType[a] >= 0 then s := s + CxsGnuType(CtNType[a])
    else s := s + '?';
  end;
  writeln('pascal26: note: arguments (', s, ')');
  for i := 0 to CtListLen(cands) - 1 do
  begin
    if i >= 8 then begin writeln('pascal26: note:   ... ', CtListLen(cands) - 8, ' more'); Break; end;
    a := CtListAt(cands, i);
    if (a >= 0) and (CtDKind[a] = cdkFunc) then writeln('pascal26: note:   candidate ', CxsPrettyFunction(a))
    else if (a >= 0) and (CtDKind[a] = cdkTemplate) and (CtDPattern[a] >= 0) then
      writeln('pascal26: note:   candidate template ', CxsPrettyFunction(CtDPattern[a]));
  end;
end;

function CxsResolveOrDie(n, cands, args, obj, targs: Integer; const what: AnsiString): Integer;
begin
  CxsPrepCands(cands);
  { explicit arguments written as decltype(e) (bare or `decltype (l) &`)
    name the type of e here: deduction compared the unresolved decltype
    with the argument, and `callx<decltype (l) &> (l)` found no viable callx
    (std::variant's copy assignment through __do_visit) }
  targs := CxsResolveArgTypes(targs);
  Result := CxoResolve(cands, args, obj, targs, CxsScope);
  CxsResolvedFor := n; CxsResolvedSerial := CxoResolveSerial;
  if Result < 0 then begin CxsNoteCall(cands, args, obj); CxsError(n, CxoWhy + ' for a call to `' + what + '`'); Exit; end;
  { [dcl.fct.def.delete]/2: selecting a deleted function is ill-formed (in
    a SFINAE probe, a substitution failure) }
  if (CtDFlags[Result] and cdfDeleted) <> 0 then begin
    CxsError(n, 'a call to the deleted function `' + what + '`');
    Result := -1; Exit;
  end;
  CxsMarkUsed(Result);
end;

{ a conversion function of class c (or a base), explicit or not, whose
  result is class cls (by value or by reference), or -1 }
function CxsConvFnTo(c, cls, depth: Integer): Integer;
var d, bl, i, sp: Integer;
begin
  Result := -1;
  if (c < 0) or (depth > 16) then Exit;
  if CtDInner[c] >= 0 then
  begin
    d := CtSFirst[CtDInner[c]];
    while d >= 0 do
    begin
      if (CtDKind[d] = cdkFunc) and ((CtDFlags[d] and cdfConv) <> 0) and (CtDType[d] >= 0) and
         (CtUnqual(CtNonRef(CxsResolveT(CtTSub[CtDType[d]]))) = CtTyClass(cls)) then
      begin
        Result := d;
        Exit;
      end;
      { a conversion function template deduced from cls (googletest's
        ComparisonBase `template <typename Lhs> operator Matcher<Lhs> ()`,
        `*this = Eq (s)` in Matcher<const std::string &>'s constructor) }
      if (CtDKind[d] = cdkTemplate) and CxoIsConvFnTemplate(d) then
      begin
        sp := CxoConvFnSpec(d, CtTyClass(cls));
        if (sp >= 0) and (CtDKind[sp] = cdkFunc) and (CtDType[sp] >= 0) and
           (CtUnqual(CtNonRef(CxsResolveT(CtTSub[CtDType[sp]]))) = CtTyClass(cls)) then
        begin
          Result := sp;
          Exit;
        end;
      end;
      d := CtDNextInScope[d];
    end;
  end;
  bl := CtDBases[c];
  for i := 0 to CtListLen(bl) - 1 do
  begin
    Result := CxsConvFnTo(CtTDecl[CtUnqual(CtBType[CtListAt(bl, i)])], cls, depth + 1);
    if Result >= 0 then Exit;
  end;
end;

{ class construction from analysed args }
{ is overload candidate d an explicit constructor or conversion? A
  constructor template's flag is on its pattern function: `template <class
  _Del = deleter_type, ...> explicit unique_ptr (pointer)` was kept for
  `return 0;` to a unique_ptr and tied with unique_ptr (nullptr_t), as
  "ambiguous" (clang ExecuteCompilerInvocation.cpp) }
function CxsExplicitCand(d: Integer): Boolean;
var t, k: Integer;
begin
  t := CxsTarget(d);
  { a member template of a class template instance names the pattern's
    template first, then its function (as CxoIsConvCtorTemplate walks) }
  k := 0;
  while (t >= 0) and (CtDKind[t] = cdkTemplate) and (CtDPattern[t] >= 0) and (k < 4) do begin t := CtDPattern[t]; Inc(k); end;
  Result := (t >= 0) and ((CtDFlagsOf(t) and cdfExplicit) <> 0);
end;

function CxsConstructNode(tok, cls, args: Integer; direct: Boolean): Integer;
var n, i, c, last, cs, nc, cnt: Integer; hu: Boolean;
begin
  n := CtNode(cnkConstruct, tok);
  CxsSetDone(n);
  CtNType[n] := CtTyClass(cls);
  CtNCat[n] := ccPrvalue;
  CtNDecl[n] := -1;
  last := -1;
  for i := 0 to CtListLen(args) - 1 do
  begin
    c := CtListAt(args, i);
    CtNNext[c] := -1;
    if last < 0 then CtNKid[n] := c else CtNNext[last] := c;
    last := c;
  end;
  { inherited constructors count once there are arguments; D() is still
    the implicit default }
  hu := CxsHasUserCtor(cls) or ((CtListLen(args) > 0) and (CtListLen(CxsInheritedCtors(cls)) > 0));
  { direct-initialization T(s) from another class S that no constructor of
    T takes: S's conversion function to T, an explicit one too, makes the
    object the copy/move constructor takes ([over.match.ref]/1.1,
    [class.conv.fct]/2; hashtable's iterator(__loc) through __location_type's
    `explicit operator iterator()`). Copy-initialization too, through a
    conversion function that is not explicit ([over.match.copy]/1.2;
    gcc's `mode = apply_result_mode[regno]`, fixed_size_mode's copy
    assignment from a pod_mode<fixed_size_mode> by its operator T()) }
  if CtListLen(args) = 1 then
  begin
    c := CtListAt(args, 0);
    if CxsIsClassT(CtUnqual(CtNType[c])) and (CtUnqual(CtNType[c]) <> CtTyClass(cls)) and
       not CxsDerivesFrom(CtTDecl[CtUnqual(CtNType[c])], cls, 0) and
       (not hu or (CxoResolve(CxsCtorSet(cls), args, -1, -1, CxsScope) < 0)) then
    begin
      i := CxsConvFnTo(CtTDecl[CtUnqual(CtNType[c])], cls, 0);
      if (i >= 0) and not direct and ((CtDFlags[i] and cdfExplicit) <> 0) then i := -1;
      if i >= 0 then
      begin
        CxsMarkUsed(i);
        CxsConvertArg(c, CtNonRef(CtTSub[CtDType[i]]), cxcUser, i);
        CtNKid[n] := c;
      end;
    end;
  end;
  if hu and (CtListLen(args) = 1) and (CxsCopyCtor(cls) < 0) and (CxsMoveCtor(cls) < 0) and
     ((CtUnqual(CtNType[CtListAt(args, 0)]) = CtTyClass(cls)) or
      { a derived object binds the implicit copy constructor's const B &
        too, when no user constructor takes it: a base initialised from
        the derived object (`D (D &&t) : B (t)`, _Hashtable's move
        constructor `: __hashtable_base (__ht)`; unordered_map's move) }
      (CxsIsClassT(CtUnqual(CtNType[CtListAt(args, 0)])) and
       CxsDerivesFrom(CtTDecl[CtUnqual(CtNType[CtListAt(args, 0)])], cls, 0) and
       (CxoResolve(CxsCtorSet(cls), args, -1, -1, CxsScope) < 0))) then
  begin
    { the implicit copy constructor (a user move constructor deletes it);
      the implicit move constructor from an rvalue (CtNIVal 1) }
    if CtNCat[CtListAt(args, 0)] <> ccLvalue then CtNIVal[n] := 1;
    CxsConvert(CtListAt(args, 0), CtTyLRef(CtTyCv(CtTyClass(cls), CtCvConst)));
  end
  else if hu and (CtListLen(args) = 1) and (CtNKind[CtListAt(args, 0)] = cnkInitList) and
          (CtNKid[CtListAt(args, 0)] >= 0) and (CxsCopyCtor(cls) < 0) and (CxsMoveCtor(cls) < 0) and
          (CxsListCtor(cls) < 0) and (CxoResolve(CxsCtorSet(cls), args, -1, -1, CxsScope) < 0) then
  begin
    { `T x ({a, b})`: the list makes a T, which the implicit move
      constructor takes (gcc tree-if-conv `scalar_cond_masked_key
      pred_cond ({ cond, 1 });`). Not when a constructor takes the list
      itself: `G g ({"C", "CXX"})` with G (const std::vector<std::string> &)
      (llvm) makes the vector, not a G from two elements }
    CxsInitListTo(CtListAt(args, 0), CtTyClass(cls));
    CtNIVal[n] := 1;
    CxsConvert(CtListAt(args, 0), CtTyLRef(CtTyCv(CtTyClass(cls), CtCvConst)));
  end
  else if hu then
  begin
    cs := CxsCtorSet(cls);
    { copy-initialization takes no explicit constructor ([over.match.copy],
      [over.match.list]). Under a SFINAE probe only, so far: libstdc++'s
      variant asks _Arr<_Ti>{{declval<_Tp> ()}} of every alternative, and
      an `explicit E (int)` alternative took an int. Outside a probe an
      ill-formed `E e = 5;` is still accepted }
    if not direct and (CxtProbe > 0) then
    begin
      c := CxoResolve(cs, args, -1, -1, CxsScope);
      if (c >= 0) and CxsExplicitCand(c) then
      begin
        cnt := 0;
        for i := 0 to CtListLen(cs) - 1 do
          if not CxsExplicitCand(CtListAt(cs, i)) then Inc(cnt);
        nc := CtList(cnt);
        cnt := 0;
        for i := 0 to CtListLen(cs) - 1 do
          if not CxsExplicitCand(CtListAt(cs, i)) then
          begin
            CtListSet(nc, cnt, CtListAt(cs, i));
            Inc(cnt);
          end;
        cs := nc;
        if (cnt = 0) or (CxoResolve(cs, args, -1, -1, CxsScope) < 0) then
        begin
          CxtProbeFailed := True;
          Result := n;
          Exit;
        end;
      end;
    end;
    { outside a probe too, when the explicit ones make it ambiguous: gmock's
      `return polymorphic_matcher_or_value;` (nullptr) to Matcher<const
      Instruction *> tied `explicit Matcher (const MatcherInterface<const T
      &> *)` with `Matcher (T value)` (llvm CtxProfAnalysisTest) }
    if not direct and (CxtProbe = 0) and (CxoResolve(cs, args, -1, -1, CxsScope) < 0) and (CxoWhy = 'ambiguous') then
    begin
      cnt := 0;
      for i := 0 to CtListLen(cs) - 1 do
        if not CxsExplicitCand(CtListAt(cs, i)) then Inc(cnt);
      nc := CtList(cnt);
      cnt := 0;
      for i := 0 to CtListLen(cs) - 1 do
        if not CxsExplicitCand(CtListAt(cs, i)) then
        begin
          CtListSet(nc, cnt, CtListAt(cs, i));
          Inc(cnt);
        end;
      if (cnt > 0) and (CxoResolve(nc, args, -1, -1, CxsScope) >= 0) then cs := nc;
    end;
    CtNDecl[n] := CxsResolveOrDie(n, cs, args, -1, -1, CtDName[cls]);
    if CtNDecl[n] < 0 then Exit;   { a failed SFINAE probe }
    CtNDecl[n] := CxsInheritChosen(cls, CtNDecl[n]);
    CxsCallArgs(n, CtNDecl[n], 0);
  end
  else if CtListLen(args) = 1 then
  begin
    { the implicit copy: from a class of the same type (or a derived one);
      anything else has no constructor to convert through, and converting
      it to the class again would come straight back here }
    c := CtListAt(args, 0);
    { `P p ({3, 4})` of an aggregate: the list makes a P, then moved. An
      empty list too, a value-initialized P: `const incomplete_type &
      external_instance = {};` (fmt format-test) had "no constructor of
      incomplete_type takes <none>" }
    if CtNKind[c] = cnkInitList then CxsInitListTo(c, CtTyClass(cls));
    if not (CxsIsClassT(CtUnqual(CtNType[c])) and
            ((CtUnqual(CtNType[c]) = CtTyClass(cls)) or
             CxsDerivesFrom(CtTDecl[CtUnqual(CtNType[c])], cls, 0))) then
    begin
      CpP := tok;
      { under a SFINAE probe the substitution's failure: libstdc++'s
        variant _Build_FUN asks `_Arr<_Ti>{{std::declval<_Tp> ()}}` of every
        alternative, and llvm's LockFileManager variant<OwnerUnknown,
        OwnedByUs, OwnedByAnother> stopped at "no constructor of OwnedByUs
        takes OwnerUnknown" }
      if CxtProbe > 0 then begin CxtProbeFailed := True; Result := n; Exit; end;
      if CtDInner[cls] < 0 then
        CpError('`' + CtDName[cls] + '` is incomplete: no constructor takes ' + CtTypeStr(CtNType[c]))
      else
        CpError('no constructor of `' + CtDName[cls] + '` takes ' + CtTypeStr(CtNType[c]));
    end;
    if (CtNCat[c] <> ccLvalue) and (CtUnqual(CtNType[c]) = CtTyClass(cls)) then CtNIVal[n] := 1;
    CxsConvert(c, CtTyLRef(CtTyCv(CtTyClass(cls), CtCvConst)));
  end
  else if CtListLen(args) > 1 then
  begin
    CpP := tok;
    if CxtProbe > 0 then begin CxtProbeFailed := True; Result := n; Exit; end;
    CpError('no constructor of `' + CtDName[cls] + '` takes ' + CtIntS(CtListLen(args)) + ' arguments');
  end;
  Result := n;
end;

procedure CxsAssign(n: Integer); forward;

{ argument-dependent lookup for an unqualified call f(args) ([basic.lookup.
  argdep]): the namespaces of the class and enum arguments, joined to what
  ordinary lookup found (d, -1 when nothing). -1 when it adds nothing, or
  when ordinary lookup found something other than namespace-scope
  functions (a member, a variable, a block-scope declaration). gcc's
  add_vrange (vr, hstate) finds inchash::add_vrange through inchash::hash. }
function CxsAdlCands(const name: AnsiString; args, d: Integer): Integer;
var items: array of Integer; c, i, j, e, t, cls, s, base, added: Integer; dup: Boolean;

  procedure Add(x: Integer; counts: Boolean);
  var q: Integer;
  begin
    for q := 0 to c - 1 do if items[q] = x then Exit;
    if c >= Length(items) then SetLength(items, c * 2 + 4);
    items[c] := x;
    Inc(c);
    if counts then Inc(added);
  end;

  { the namespace of class k, and of its bases at any depth
    ([basic.lookup.argdep]/2: my << x with my : std::ostream) }
  procedure AddClassNs(k, depth: Integer);
  var sc, f, q, bl: Integer; fs: Integer;
  begin
    if (k < 0) or (depth > 16) then Exit;
    sc := CtDScope[k];
    while (sc >= 0) and (CtSKind[sc] <> cskNamespace) do sc := CtSParent[sc];
    { the namespace, and the enclosing ones of an inline namespace
      ([namespace.def]/7: std::__cxx11::basic_string finds std::getline) }
    while sc >= 0 do
    begin
      f := CtLookupHere(sc, name);
      if f >= 0 then
      begin
        fs := CxsOverloadSet(f);
        { a class template instance's friend (CxtInstFriends puts one copy
          per instance in the namespace) is a candidate only through its
          own class ([basic.lookup.argdep]/4.2: hidden friends of the
          associated classes). Every copy was a candidate: an allocator
          `a != b` deduced each __new_allocator<X>'s friend operator!=,
          each deduction made more instances, and cmake
          cmQtAutoGenInitializer.cxx never finished }
        for q := 0 to CtListLen(fs) - 1 do
          if (CxtFriendCopyClass(CtListAt(fs, q)) < 0) or (CxtFriendCopyClass(CtListAt(fs, q)) = k) then
            Add(CtListAt(fs, q), True);
      end;
      if (CtSOwner[sc] >= 0) and ((CtDFlags[CtSOwner[sc]] and cdfInline) <> 0) then
      begin
        sc := CtSParent[sc];
        while (sc >= 0) and (CtSKind[sc] <> cskNamespace) do sc := CtSParent[sc];
      end
      else sc := -1;
    end;
    if CtDKind[k] = cdkEnum then Exit;
    CxsPrepClass(k);
    bl := CtDBases[k];
    for q := 0 to CtListLen(bl) - 1 do
      AddClassNs(CxsClassOf(CtUnqual(CtBType[CtListAt(bl, q)])), depth + 1);
  end;

  { the namespaces type t brings: a class's or an enum's, through
    references, pointers and arrays; a function type's (a function or a
    pointer to one as the argument), those of its parameter and return
    types ([basic.lookup.argdep]/2.6: fmt's do_report_error
    (format_system_error, ...) from namespace fmt found detail's
    do_report_error through format_system_error's detail::buffer<char> &) }
  procedure AddTypeNs(t, depth: Integer);
  var k, q: Integer;
  begin
    if (t < 0) or (depth > 8) then Exit;
    t := CtUnqual(t);
    if CtTKind[t] in [ctkLRef, ctkRRef] then t := CtUnqual(CtTSub[t]);
    while (t >= 0) and (CtTKind[t] in [ctkPtr, ctkArray]) do t := CtUnqual(CtTSub[t]);
    if t < 0 then Exit;
    { a template argument kept as written (std::string's
      basic_string<char>, not instantiated): its class, made. Unresolved
      it brought no namespace, and `swap (it1, it2)` on two
      nlohmann::detail::iter_impl<basic_json<...>> found no std::swap
      (json unit-concepts) }
    if (CtTKind[t] = ctkSpecial) or (CtTKind[t] = ctkDependent) then
      t := CtUnqual(CxsResolveTQuiet(t));
    if CtTKind[t] = ctkFunc then begin
      AddTypeNs(CtTSub[t], depth + 1);
      for q := 0 to CtListLen(CtTList[t]) - 1 do AddTypeNs(CtListAt(CtTList[t], q), depth + 1);
      Exit;
    end;
    if CtTKind[t] = ctkEnum then k := CtTDecl[t]
    else k := CxsClassOf(t);
    if k >= 0 then AddClassNs(k, 0);
    { a template specialization: the namespaces of its type arguments too
      ([basic.lookup.argdep]/2.2). std::vector's iterator is
      __gnu_cxx::__normal_iterator<T *, std::vector<T>>, and an unqualified
      find (v.begin (), v.end (), x) found std::find only through
      std::vector (cmake cmCTest.cxx, cmComputeLinkDepends.cxx's for_each) }
    if (k >= 0) and (CtDKind[k] <> cdkEnum) and (CtDTArgs[k] >= 0) then
      for q := 0 to CtListLen(CtDTArgs[k]) - 1 do
        if CtAKind[CtListAt(CtDTArgs[k], q)] = 1 then
          AddTypeNs(CtAType[CtListAt(CtDTArgs[k], q)], depth + 1);
  end;

begin
  Result := -1;
  c := 0; added := 0;
  SetLength(items, 8);
  if d >= 0 then
  begin
    base := CxsOverloadSet(d);
    if CtListLen(base) = 0 then Exit;
    for i := 0 to CtListLen(base) - 1 do
    begin
      e := CtListAt(base, i);
      if (CxsMemberScopeClass(e) >= 0) or (CtDScope[e] < 0) or
         ((CtSKind[CtDScope[e]] <> cskNamespace) and (CtSKind[CtDScope[e]] <> cskTemplate)) then Exit;
      { a class template instance's hidden friend is invisible to ordinary
        lookup ([namespace.memdef]/3); only its own class brings it back
        (AddClassNs). basic_json's less_general calls operator< (lhs_type,
        rhs_type) on two value_t: its friend operator< templates took the
        enums through the converting constructor, detail::operator<
        (value_t, value_t) was never added (nothing counted as found), and
        every json `a < b` was ambiguous }
      if CxtFriendCopyClass(e) >= 0 then begin Inc(added); Continue; end;
      Add(e, False);
    end;
  end;
  for i := 0 to CtListLen(args) - 1 do
  begin
    t := CtNType[CtListAt(args, i)];
    { a function named as the argument (an overload set sema has not
      resolved yet: its first function's type) }
    if (t < 0) and (CtNKind[CtListAt(args, i)] = cnkName) and (CtNDecl[CtListAt(args, i)] >= 0) and
       (CtDKind[CtNDecl[CtListAt(args, i)]] = cdkFunc) then t := CtDType[CtNDecl[CtListAt(args, i)]];
    AddTypeNs(t, 0);
  end;
  if added = 0 then Exit;
  Result := CtList(c);
  for i := 0 to c - 1 do CtListSet(Result, i, items[i]);
end;

{ a call argument naming one function template with all its arguments
  (`ForEach (list, internal::Delete<TestInfo>)`, googletest's
  ~TestSuite): the specialization, as a plain function's name is, so a
  deduced parameter takes its type ([temp.deduct.call]/6) }
{ an object expression with nothing to evaluate: a name, `this`, or a
  member of one (`DFG` inside a member function is this->DFG) }
function CxsPlainObject(e: Integer): Boolean;
var depth: Integer;
begin
  Result := False;
  depth := 0;
  while (e >= 0) and (depth < 16) do
  begin
    if (CtNKind[e] = cnkName) or (CtNKind[e] = cnkThis) then begin Result := True; Exit; end;
    { `*this`, as an implicit member access has it }
    if (CtNKind[e] = cnkUnary) and (CtNOp[e] = '*') and (CtNA[e] >= 0) and (CtNKind[CtNA[e]] = cnkThis) then
    begin
      Result := True;
      Exit;
    end;
    if CtNKind[e] <> cnkMember then Exit;
    if CtNA[e] < 0 then begin Result := True; Exit; end;
    e := CtNA[e];
    Inc(depth);
  end;
end;

procedure CxsTemplateIdArg(k: Integer);
var d, f, sp: Integer;
begin
  { `DFG.IsRef<NodeAttrs::Use>`, a static member function template named
    through an object (llvm RDFLiveness.cpp's members_if): the static
    function, as `DataFlowGraph::IsRef<...>` would be. Only through an
    object with nothing to evaluate (CxsPlainObject) }
  if (CtNKind[k] = cnkMember) and (CtNType[k] < 0) and (CtNTArgs[k] >= 0) and (CtNDecl[k] >= 0) and
     CxsPlainObject(CtNA[k]) and (CtListLen(CtNList[k]) = 1) then
  begin
    d := CxsTarget(CtNDecl[k]);
    if (d >= 0) and (CtDKind[d] = cdkTemplate) and not CxtIsVarTemplate(d) then
    begin
      f := CxsTmplFunc(d);
      if (f >= 0) and not CxsIsNonStaticMember(f) then
      begin
        CtNKind[k] := cnkName;
        CtNA[k] := -1;
      end;
    end;
  end;
  { ...and a static member function that is no template (`DFG.IsUse`):
    the emitted member access looked for a data member IsUse }
  if (CtNKind[k] = cnkMember) and (CtNTArgs[k] < 0) and (CtNDecl[k] >= 0) and
     CxsPlainObject(CtNA[k]) and (CtListLen(CtNList[k]) <= 1) then
  begin
    d := CxsTarget(CtNDecl[k]);
    if (d >= 0) and (CtDKind[d] = cdkFunc) and not CxsIsNonStaticMember(d) and
       (CtDScope[d] >= 0) and (CtSKind[CtDScope[d]] = cskClass) then
    begin
      CtNKind[k] := cnkName;
      CtNA[k] := -1;
      CtNDecl[k] := d;
      if CtNType[k] < 0 then CtNType[k] := CtDType[d];
      Exit;
    end;
  end;
  if (CtNKind[k] <> cnkName) or (CtNType[k] >= 0) or (CtNTArgs[k] < 0) or (CtNDecl[k] < 0) then Exit;
  if CtListLen(CtNList[k]) <> 1 then Exit;
  d := CxsTarget(CtNDecl[k]);
  if (CtDKind[d] <> cdkTemplate) or CxtIsVarTemplate(d) then Exit;
  f := CxsTmplFunc(d);
  if (f < 0) or CxsIsNonStaticMember(f) then Exit;
  if CtListLen(CtNTArgs[k]) <> CtListLen(CxtParams(d)) then Exit;
  sp := CxtSpecialize(d, CxsResolveArgTypes(CtNTArgs[k]));
  if (sp < 0) or (CtDKind[sp] <> cdkFunc) or (CtDType[sp] < 0) then Exit;
  CtDType[sp] := CxsResolveT(CtDType[sp]);
  CtNDecl[k] := sp;
  CtNList[k] := CtListFrom([sp], 1);
  CtNTArgs[k] := -1;
  CtNType[k] := CtDType[sp];
end;

procedure CxsCall(n: Integer);
var callee, args, cands, f, obj, k, cls, ft, first, m: Integer; name: AnsiString; contrived: Boolean;
begin
  { a parenthesized callee, `(std::min)(a, b)` (which also keeps a
    function-like macro from expanding): the name inside }
  while (CtNKind[CtNA[n]] = cnkComma) and (CtNIVal[CtNA[n]] = 1) and (CtNA[CtNA[n]] < 0) and
        (CtNB[CtNA[n]] >= 0) do
    CtNA[n] := CtNB[CtNA[n]];
  callee := CtNA[n];
  { `Entries::value_type (k, v)` with Entries a typedef of a member of a
    concrete specialization (ninja's build_log.cc, Entries =
    ExternalStringHashMap<LogEntry *>::Type): the parser could not tell
    the member is a type and made a call; the instance says it is one, so
    this is a functional cast }
  if (CtNKind[callee] = cnkName) and (CtNQual[callee] = -2) and (CtNType2[callee] >= 0) and
     (CtNTArgs[callee] < 0) then
  begin
    ft := CxsResolveT(CtNType2[callee]);
    if ft >= 0 then ft := CtUnqual(ft);
    if (ft >= 0) and (CtTKind[ft] = ctkClass) then
    begin
      cls := CtTDecl[ft];
      CxsPrepClass(cls);
      f := CxtMemberDecl(cls, CtNStr[callee]);
      if (f >= 0) and CpDeclIsType(f) and (CtDKind[f] <> cdkTemplate) then
      begin
        CtNKind[n] := cnkCast;
        CtNIVal[n] := 5;
        CtNType[n] := CxsResolveT(CpTypeOfDecl(f));
        CtNA[n] := -1;
        CxsCast(n);   { n is marked done already: CxsExpr would skip it }
        Exit;
      end;
    end;
  end;
  { Base::operator=(x) where Base declares none: its implicit copy/move
    assignment, the built-in one on the Base subobject,
    static_cast<Base &>(*this) = x (std::list's _List_size::operator=) }
  if (CtNKind[callee] = cnkName) and (CtNStr[callee] = 'operator=') and
     ((CtNQual[callee] >= 0) or (CtNType2[callee] >= 0)) and
     (CxsThisCls >= 0) and (CtNKid[n] >= 0) and (CtNNext[CtNKid[n]] < 0) then
  begin
    { the qualifier: a scope, or a type (storage::operator= with storage a
      substituted template parameter, gcc wide-int.h generic_wide_int) }
    cls := -1;
    if CtNType2[callee] >= 0 then
    begin
      ft := CxsResolveT(CtNType2[callee]);
      if (ft >= 0) and (CtTKind[ft] = ctkClass) then cls := CtTDecl[ft];
    end
    else cls := CtSOwner[CtNQual[callee]];
    if (cls >= 0) and ((CtDKind[cls] = cdkClass) or (CtDKind[cls] = cdkUnion)) then CxsPrepClass(cls);
    { or Base declares assignments but no copy or move assignment: the
      implicit ones are still there, and `static_cast<Base &> (*this) = x`
      chooses among all of them (llvm cl::opt_storage's
      `DataType::operator= (V)` with DataType std::optional<unsigned long>,
      whose copy assignment is implicit beside its operator= templates) }
    if (cls >= 0) and ((CtDKind[cls] = cdkClass) or (CtDKind[cls] = cdkUnion)) and
       (CtDInner[cls] >= 0) and ((CpLookupIn(CtDInner[cls], 'operator=') < 0) or CxsNoCopyMoveAssign(cls)) then
    begin
      k := CtNode(cnkThis, CtNTok[callee]);
      m := CtNode(cnkUnary, CtNTok[callee]);
      CtNOp[m] := '*';
      CtNA[m] := k;
      k := CtNode(cnkCast, CtNTok[callee]);
      CtNIVal[k] := 1;
      CtNType[k] := CtTyLRef(CtTyClass(cls));
      CtNA[k] := m;
      CtNKind[n] := cnkAssign;
      CtNOp[n] := '=';
      CtNA[n] := k;
      CtNB[n] := CtNKid[n];
      CtNKid[n] := -1;
      CxsAssign(n);
      Exit;
    end;
  end;
  { x.operator= (v), p->operator= (v) where the class declares none: the
    implicit assignment, x = v }
  if (CtNKind[callee] = cnkMember) and (CtNStr[callee] = 'operator=') and (CtNQual[callee] < 0) and
     (CtNKid[n] >= 0) and (CtNNext[CtNKid[n]] < 0) then
  begin
    CxsExpr(CtNA[callee]);
    ft := CtUnqual(CtNType[CtNA[callee]]);
    if CtNIVal[callee] = 1 then
    begin
      if (ft >= 0) and (CtTKind[ft] = ctkPtr) then ft := CtUnqual(CtTSub[ft]) else ft := -1;
    end;
    cls := CxsClassOf(ft);
    if (cls >= 0) and ((CtDKind[cls] = cdkClass) or (CtDKind[cls] = cdkUnion)) then CxsPrepClass(cls);
    if (cls >= 0) and ((CtDKind[cls] = cdkClass) or (CtDKind[cls] = cdkUnion)) and
       (CtDInner[cls] >= 0) and (CpLookupIn(CtDInner[cls], 'operator=') < 0) then
    begin
      k := CtNA[callee];
      if CtNIVal[callee] = 1 then
      begin
        m := CtNode(cnkUnary, CtNTok[callee]);
        CtNOp[m] := '*';
        CtNA[m] := k;
        k := m;
      end;
      CtNKind[n] := cnkAssign;
      CtNOp[n] := '=';
      CtNA[n] := k;
      CtNB[n] := CtNKid[n];
      CtNKid[n] := -1;
      CxsAssign(n);
      Exit;
    end;
  end;
  { this->Base::operator= (v), o.Base::operator= (v) where Base declares
    none of its own (a base's operator= is hidden by Base's implicit
    one): that implicit assignment on the Base subobject,
    static_cast<Base &> (o) = v (llvm OwningArrayRef's move assignment,
    `this->MutableArrayRef<T>::operator= (Other)`; ArrayRef.h:472) }
  if (CtNKind[callee] = cnkMember) and (CtNStr[callee] = 'operator=') and
     ((CtNQual[callee] >= 0) or (CtNType2[callee] >= 0)) and
     (CtNKid[n] >= 0) and (CtNNext[CtNKid[n]] < 0) then
  begin
    cls := -1;
    if CtNType2[callee] >= 0 then
    begin
      ft := CxsResolveT(CtNType2[callee]);
      if ft >= 0 then cls := CxsClassOf(CtUnqual(ft));
    end
    else if CtSOwner[CtNQual[callee]] >= 0 then cls := CtSOwner[CtNQual[callee]];
    if (cls >= 0) and ((CtDKind[cls] = cdkClass) or (CtDKind[cls] = cdkUnion)) then CxsPrepClass(cls);
    if (cls >= 0) and ((CtDKind[cls] = cdkClass) or (CtDKind[cls] = cdkUnion)) and
       (CtDInner[cls] >= 0) and (CtLookupHere(CtDInner[cls], 'operator=') < 0) then
    begin
      k := CtNA[callee];
      if CtNIVal[callee] = 1 then
      begin
        m := CtNode(cnkUnary, CtNTok[callee]);
        CtNOp[m] := '*';
        CtNA[m] := k;
        k := m;
      end;
      m := CtNode(cnkCast, CtNTok[callee]);
      CtNIVal[m] := 1;
      CtNType[m] := CtTyLRef(CtTyClass(cls));
      CtNA[m] := k;
      CtNKind[n] := cnkAssign;
      CtNOp[n] := '=';
      CtNA[n] := m;
      CtNB[n] := CtNKid[n];
      CtNKid[n] := -1;
      CxsAssign(n);
      Exit;
    end;
  end;
  { a builtin-free `T(args)` reaches here only as a cast; callee first }
  k := CtNKid[n];
  while k >= 0 do
  begin
    CxsExpr(k);
    CxsTemplateIdArg(k);
    k := CtNNext[k];
  end;
  args := CxsKids(n);
  { an ADL-only name may carry explicit template arguments: a tuple-like
    structured binding's get<i> (e). And a template-id call is an
    unqualified call like any other once its name is a template
    ([basic.lookup.argdep], C++17 [temp.arg.explicit]/8): fmt's
    `using std::get; ... get<Is> (declval<Tuple> ())` over the test's
    tuple_like, whose get<N> (const tuple_like &) is global, found only
    std::get (ranges-test) }
  if (CtNKind[callee] = cnkName) and (CtNQual[callee] < 0) and (CtNType2[callee] < 0) then
  { (an operator function named in call syntax, `operator< (a, b)`, is an
    unqualified call like any other, ADL included [basic.lookup.argdep]/1;
    nlohmann's less_general relies on it for detail::operator< (value_t,
    value_t)) }
  begin
    if CtNIVal[callee] = 3 then
      cands := CxsAdlCands(CtNStr[callee], args, -1)   { a range-for's begin/end }
    else
      cands := CxsAdlCands(CtNStr[callee], args, CxsLookupFrom(CxsScope, CtNStr[callee], CtNTok[callee]));
    if cands >= 0 then
    begin
      name := CtNStr[callee];
      CxsPrepCands(cands);
      f := CxsResolveOrDie(n, cands, args, -1, CtNTArgs[callee], name);
      if f < 0 then Exit;   { a failed SFINAE probe }
      CxsSetDone(callee);
      CtNList[callee] := cands;
      CtNDecl[n] := f;
      CtNDecl[callee] := f;
      CtNType[callee] := CtDType[f];
      CtNCat[callee] := ccLvalue;
      CxsMarkUsed(f);
      CxsSetFromDeclared(n, CxsCallRet(f));
      CxsCallArgs(n, f, 0);
      Exit;
    end;
  end;
  if CtNKind[callee] = cnkName then
  begin
    CxsExpr(callee);
    if CtNKind[callee] = cnkName then
    begin
      f := CtNDecl[callee];
      if (f >= 0) and CxsIsFuncLike(f) then
      begin
        name := CtNStr[callee];
        cands := CtNList[callee];
        { a member function named without an object: this->f(), when this exists }
        obj := -1;
        if (CxsMemberScopeClass(CxsTarget(f)) >= 0) and (CxsThisCls >= 0) then
        begin
          { only when a candidate is non-static: a set of static ones
            (R::cmp (a, b) in a captureless lambda, gcc
            constraint-manager.cc) needs no this }
          for k := 0 to CtListLen(cands) - 1 do
          begin
            m := CxsTarget(CtListAt(cands, k));
            if CtDKind[m] = cdkTemplate then m := CxsTmplFunc(m);
            if (m < 0) or CxsIsNonStaticMember(m) then
            begin
              { a lambda that cannot reach this: the set's static members
                only, and overload resolution decides (cmake
                cmGeneratorExpressionNode.cxx's captureless `cmList::append
                (list, b, e)`, a static template beside non-static ones:
                "`this` is not captured by this lambda") }
              if CxsInClosure and not CxsLambdaCanThis then Break;
              obj := CxsThisObj(CtNTok[callee]);
              Break;
            end;
          end;
        end;
        { no this (a static member, a friend defined in the class, a
          lambda that cannot reach it): a non-static member still competes,
          its implied object a contrived one of its class ([over.call.func]
          /3), and is an error only when chosen. Without one, the first
          argument became its object, and nlohmann's friend operator>'s
          `compares_unordered (lhs, rhs)` was ambiguous between the static
          (lhs, rhs, inverse = false) and the member (rhs, inverse) }
        contrived := False;
        if (obj < 0) and (CxsMemberScopeClass(CxsTarget(f)) >= 0) then
          for k := 0 to CtListLen(cands) - 1 do
          begin
            m := CxsTarget(CtListAt(cands, k));
            if CtDKind[m] = cdkTemplate then m := CxsTmplFunc(m);
            if (m >= 0) and CxsIsNonStaticMember(m) then
            begin
              obj := CtNode(cnkIntLit, CtNTok[callee]);
              CtNType[obj] := CtTyClass(CxsMemberScopeClass(CxsTarget(f)));
              CtNCat[obj] := ccLvalue;
              CxsSetDone(obj);
              contrived := True;
              Break;
            end;
          end;
        { a qualified name (base_t::erase (pos)) names its members in the
          class lookup found them in: a using-declaration of the derived
          class it is called from does not make them that class's }
        k := CxoNamingCls;
        if ((CtNQual[callee] >= 0) or (CtNType2[callee] >= 0)) and (CtDScope[f] >= 0) then
          CxoNamingCls := CtSOwner[CtDScope[f]]
        else CxoNamingCls := -1;
        f := CxsResolveOrDie(n, cands, args, obj, CtNTArgs[callee], name);
        CxoNamingCls := k;
        if f < 0 then Exit;   { a failed SFINAE probe }
        CtNDecl[n] := f;
        CtNDecl[callee] := f;
        CtNType[callee] := CtDType[f];
        if contrived then obj := -1;
        if CxsIsNonStaticMember(f) then
        begin
          if obj < 0 then begin CxsError(n, 'a call of a non-static member function without an object'); Exit; end;
          m := callee;
          first := CtNQual[callee];
          CxsMakeMember(m, obj, f);
          if first >= 0 then CtNIVal[m] := 2;   { qualified: no virtual dispatch }
        end;
        CxsSetFromDeclared(n, CxsCallRet(f));
        CxsCallArgs(n, f, 0);
        Exit;
      end;
    end;
  end
  else if CtNKind[callee] = cnkMember then
  begin
    CxsExpr(callee);
    f := CtNDecl[callee];
    if (f >= 0) and CxsIsFuncLike(f) then
    begin
      obj := CtNA[callee];
      if CtNQual[callee] >= 0 then CtNIVal[callee] := 2;
      { the object goes to every candidate: a static one ignores it, and the
        name found first need not be the one called (symtab_node's
        noninterposable_alias () and static noninterposable_alias (node,
        data), the static declared later) }
      f := CxsResolveOrDie(n, CtNList[callee], args, obj, CtNTArgs[callee], CtNStr[callee]);
      if f < 0 then Exit;   { a failed SFINAE probe }
      CtNDecl[n] := f;
      CtNDecl[callee] := f;
      CtNType[callee] := CtDType[f];
      CxsSetFromDeclared(n, CxsCallRet(f));
      CxsCallArgs(n, f, 0);
      Exit;
    end;
  end
  else
    CxsExpr(callee);
  { a call through a function pointer or a class object with operator() }
  ft := CtNType[callee];
  cls := CxsClassOf(CtUnqual(ft));
  if cls >= 0 then
  begin
    f := CpLookupIn(CtDInner[cls], 'operator()');
    { no operator(): through a conversion to a function pointer (llvm's
      `cl::opt<FunctionPassCtor, ...> ISHeuristic; ISHeuristic (this,
      OptLevel)`, opt_storage's `operator DataType () const`) }
    if f < 0 then
    begin
      f := CxsConvFnToFnPtr(cls, 0);
      if f >= 0 then
      begin
        CxsConvertArg(callee, CtNonRef(CtTSub[CtDType[f]]), cxcUser, f);
        ft := CtUnqual(CtNonRef(CtNType[callee]));
        cls := -1;
      end;
    end;
  end;
  if cls >= 0 then
  begin
    if f < 0 then begin CxsError(n, 'the called object has no operator()'); Exit; end;
    f := CxsResolveOrDie(n, CxsOverloadSet(f), args, callee, -1, 'operator()');
    if f < 0 then Exit;   { a failed SFINAE probe }
    m := CtNode(cnkMember, CtNTok[callee]);
    CxsSetDone(m);
    CxsMakeMember(m, callee, f);
    CtNA[n] := m;
    CtNDecl[n] := f;
    CxsSetFromDeclared(n, CxsCallRet(f));
    CxsCallArgs(n, f, 0);
    Exit;
  end;
  if CxsIsPtr(ft) and (CtTKind[CtTSub[ft]] = ctkFunc) then ft := CtTSub[ft];
  if (ft < 0) or (CtTKind[ft] <> ctkFunc) then begin CxsError(n, 'the called expression is not a function'); Exit; end;
  { as many arguments as parameters, more only through `...` (a
    function type has no default arguments): else not a call, and a
    SFINAE probe fails (std::function<R (A, B, C)>'s constructor took a
    function of two parameters, `std::declval<F &> () (a, b, c)` being
    well-formed, and cmake's cmArgumentParser Bind overloads were
    ambiguous: cmCoreTryCompile.cxx) }
  first := 0;
  k := CtNKid[n];
  while k >= 0 do begin Inc(first); k := CtNNext[k]; end;
  if first < CtListLen(CtTList[ft]) then begin CxsError(n, 'too few arguments'); Exit; end;
  if (first > CtListLen(CtTList[ft])) and ((CtTFlags[ft] and ctfVariadic) = 0) then
  begin
    CxsError(n, 'too many arguments');
    Exit;
  end;
  CxsSetFromDeclared(n, CtTSub[ft]);
  { arguments to the parameter types }
  first := 0;
  k := CtNKid[n];
  while k >= 0 do
  begin
    if first < CtListLen(CtTList[ft]) then CxsConvert(k, CtListAt(CtTList[ft], first))
    else CxsDecay(k);
    Inc(first);
    k := CtNNext[k];
  end;
end;

{ ---------------------------------------------------------------- operators }

{ the operator functions a @ b may call: members of a's class, then
  non-members found from the current scope }
function CxsOperatorCands(const op: AnsiString; a, b: Integer): Integer;
var items, seen: array of Integer; c, i, d, cls, nSeen: Integer; l: Integer;

  { k: the associated class whose namespace s comes from, or -1. A class
    template instance's friend copy (CxtInstFriends) is found only through
    its own class ([basic.lookup.argdep]/4.2), never by ordinary lookup:
    every __new_allocator<X>'s friend operator!= was a candidate of each
    allocator `a != b`, and each deduction made more instances (cmake
    cmQtAutoGenInitializer.cxx never finished) }
  procedure AddSet(s, k: Integer);
  var j, e, q: Integer; dup: Boolean;
  begin
    for j := 0 to CtListLen(s) - 1 do
    begin
      e := CtListAt(s, j);
      if (CxtFriendCopyClass(e) >= 0) and (CxtFriendCopyClass(e) <> k) then Continue;
      dup := False;
      for q := 0 to c - 1 do if items[q] = e then dup := True;
      if dup then Continue;
      if c >= Length(items) then SetLength(items, c * 2 + 4);
      items[c] := e;
      Inc(c);
    end;
  end;

  { the class's namespace and those of its bases, at any depth
    ([basic.lookup.argdep]/2): `my << "x"`, my derived from std::ostream,
    finds std::operator<< (basic_ostringstream lives in std::__cxx11) }
  procedure AddClassNs(k, depth: Integer);
  var bl, j, s, e, ta, tt: Integer;
  begin
    if (k < 0) or (depth > 16) then Exit;
    for j := 0 to nSeen - 1 do if seen[j] = k then Exit;
    if nSeen >= Length(seen) then SetLength(seen, nSeen * 2 + 8);
    seen[nSeen] := k; Inc(nSeen);
    { a class template specialization: the classes and enums of its type
      arguments too (llvm Orc DebugUtils.cpp's SequencePrinter printing a
      DenseMapPair<orc::SymbolStringPtr, JITSymbolFlags> finds
      orc::operator<< for SymbolFlagsMap::value_type) }
    if (CtDKind[k] = cdkClass) or (CtDKind[k] = cdkUnion) then
      for j := 0 to CtListLen(CtDTArgs[k]) - 1 do begin
        ta := CtListAt(CtDTArgs[k], j);
        if (ta < 0) or (CtAKind[ta] <> 1) or (CtAType[ta] < 0) then Continue;
        tt := CtUnqual(CtNonRef(CtAType[ta]));
        while (tt >= 0) and ((CtTKind[tt] = ctkPtr) or (CtTKind[tt] = ctkArray)) do tt := CtUnqual(CtTSub[tt]);
        { an argument kept as written, a template-id not made yet: made, as
          the call path's AddTypeNs does. SmallSet<std::pair<PlatformType,
          VersionTuple>, 3> brought nothing of std::pair's arguments, and
          clang InstallAPI's `Diag << Platforms` missed llvm::MachO's
          operator<< (DylibVerifier.cpp) }
        if (tt >= 0) and (CtTKind[tt] = ctkSpecial) and not CtIsDependent(tt) then
          tt := CtUnqual(CxsResolveTQuiet(tt));
        if (tt >= 0) and ((CtTKind[tt] = ctkClass) or (CtTKind[tt] = ctkEnum)) and (CtTDecl[tt] >= 0) then
          AddClassNs(CtTDecl[tt], depth + 1);
      end;
    s := CtDScope[k];
    while (s >= 0) and (CtSKind[s] <> cskNamespace) do s := CtSParent[s];
    { an inline namespace's enclosing namespace too ([namespace.def]/7):
      std::__cxx11::basic_string + const char * finds std::operator+ }
    while s >= 0 do begin
      e := CtLookupHere(s, 'operator' + op);
      if e >= 0 then AddSet(CxsOverloadSet(e), k);
      if (CtSOwner[s] >= 0) and ((CtDFlags[CtSOwner[s]] and cdfInline) <> 0) then s := CtSParent[s]
      else s := -1;
    end;
    bl := CtDBases[k];
    for j := 0 to CtListLen(bl) - 1 do
      if CxsIsClassT(CtUnqual(CtBType[CtListAt(bl, j)])) then
        AddClassNs(CtTDecl[CtUnqual(CtBType[CtListAt(bl, j)])], depth + 1);
  end;

begin
  c := 0;
  nSeen := 0;
  SetLength(items, 8);
  cls := CxsClassOf(CtUnqual(CtNType[a]));
  if cls >= 0 then
  begin
    d := CpLookupIn(CtDInner[cls], 'operator' + op);
    if d >= 0 then AddSet(CxsOverloadSet(d), -1);
    { the implicitly declared copy and move assignments compete too
      (gcc wide-int.h `storage::operator = (x)` with an int, into a
      fixed_wide_int_storage that declares no operator= but converts
      from T); CxsTryOperator leaves one that wins to CxsAssign }
    if op = '=' then
      for i := 4 to 5 do begin
        d := CxrImplicit(cls, i);
        if (d >= 0) and ((CtDFlags[d] and cdfDeleted) = 0) then AddSet(CtListFrom([d], 1), -1);
      end;
    { `using Base::operator=;` where Base declares none: its implicit copy
      and move assignments ([namespace.udecl]/4 hides only the derived
      class's own signatures). llvm NonOwningSymbolStringPtr's
      `ANP2 = A;`, A a SymbolStringPtr (SymbolStringPoolTest) }
    if op = '=' then
    begin
      d := CpLookupIn(CtDInner[cls], 'operator=');
      while d >= 0 do
      begin
        if (CtDKind[d] = cdkUsing) and (CtDTarget[d] < 0) and (CtDScope[d] = CtDInner[cls]) then
        begin
          for l := 0 to CtListLen(CtDBases[cls]) - 1 do
            if CxsIsClassT(CtUnqual(CtBType[CtListAt(CtDBases[cls], l)])) then
              for i := 4 to 5 do begin
                nSeen := CxrImplicit(CtTDecl[CtUnqual(CtBType[CtListAt(CtDBases[cls], l)])], i);
                if (nSeen >= 0) and ((CtDFlags[nSeen] and cdfDeleted) = 0) then AddSet(CtListFrom([nSeen], 1), -1);
              end;
          nSeen := 0;
          Break;
        end;
        d := CtDShadow[d];
      end;
    end;
  end;
  d := CxsLookupFrom(CxsScope, 'operator' + op, -1);
  if (d >= 0) and not CxsIsNonStaticMember(CxsTarget(d)) then AddSet(CxsOverloadSet(d), -1);
  { ...and what using-directives nominate for the scopes up to the one
    that lookup stopped in: their members count as declared in it
    ([namespace.udir]/2). llvm HLSLRootSignatureDumpTest's `OS << Flags`
    with `using namespace llvm::hlsl::rootsig;` at global scope, where
    gtest-message.h declares an `operator<<` of its own: only that one
    was a candidate. Namespace scopes only, and not `=` (a member
    only): a class scope's using-declarations are no directives }
  i := CxsScope;
  if op = '=' then i := -1;
  while i >= 0 do
  begin
    if CtSKind[i] = cskNamespace then l := CtSUsing[i] else l := -1;
    while l >= 0 do
    begin
      if CpInnerOf(CtDTarget[l]) >= 0 then
      begin
        cls := CtLookupHere(CpInnerOf(CtDTarget[l]), 'operator' + op);
        if (cls >= 0) and not CxsIsNonStaticMember(CxsTarget(cls)) then AddSet(CxsOverloadSet(cls), -1);
      end;
      l := CtDPrev[l];
    end;
    if (d >= 0) and (CtDScope[d] = i) then Break;
    i := CtSParent[i];
  end;
  { argument-dependent: the namespaces (and friends) of the operands' classes }
  for l := 0 to 1 do
  begin
    if l = 0 then cls := CxsClassOf(CtUnqual(CtNType[a]))
    else if b >= 0 then cls := CxsClassOf(CtUnqual(CtNType[b]))
    else cls := -1;
    { an enumeration's innermost enclosing namespace too
      ([basic.lookup.argdep]/2): `std::ios::in | std::ios::binary` from
      outside std is std::operator|(_Ios_Openmode, _Ios_Openmode), an
      openmode, not the built-in | (an int no ifstream constructor takes:
      cmake's cmsys::ifstream fin(path, std::ios::in | std::ios::binary)) }
    if cls < 0 then
    begin
      if l = 0 then i := CtUnqual(CtNType[a]) else if b >= 0 then i := CtUnqual(CtNType[b]) else i := -1;
      if (i >= 0) and (CtTKind[i] = ctkEnum) and (CtTDecl[i] >= 0) then AddClassNs(CtTDecl[i], 0);
      Continue;
    end;
    d := CtLookupHere(CtDScope[cls], 'operator' + op);
    if d >= 0 then AddSet(CxsOverloadSet(d), cls);
    AddClassNs(cls, 0);
    { friends declared in the class live in its namespace already }
  end;
  Result := CtListFrom(items, c);
end;

{ try an overloaded operator for unary/binary node n; True when one was chosen }
{ does class type t (or a base) declare a non-explicit conversion function }
function CxsHasConvFn(t, depth: Integer): Boolean;
var c, m, i: Integer;
begin
  Result := False;
  if depth > 16 then Exit;
  c := CxsClassOf(t);
  if (c < 0) or (CtDInner[c] < 0) then Exit;
  m := CtSFirst[CtDInner[c]];
  while m >= 0 do begin
    { to a scalar: a built-in operator takes no class (std::string's
      operator basic_string_view made `s + ".x"` add a struct) }
    if (CtDKind[m] in [cdkFunc, cdkTemplate]) and ((CtDFlags[m] and cdfConv) <> 0) and
       ((CtDFlags[m] and cdfExplicit) = 0) and
       ((CtDKind[m] = cdkTemplate) or (CtDType[m] < 0) or (CtTSub[CtDType[m]] < 0) or
        not CxsIsClassT(CtUnqual(CtNonRef(CtTSub[CtDType[m]])))) then begin Result := True; Exit; end;
    m := CtDNextInScope[m];
  end;
  for i := 0 to CtListLen(CtDBases[c]) - 1 do
    if CxsHasConvFn(CtBType[CtListAt(CtDBases[c], i)], depth + 1) then begin Result := True; Exit; end;
end;

{ [over.match.oper]/3.2: with no class operand, a non-member operator
  function is a candidate only if a parameter is the enumeration operand's
  type (or a reference to it): `1 << pred::not_inlined_condition` is not
  sreal's operator<< through sreal (long), `(op << 20) | mode` is the
  built-in | (gcc ipa-fnsummary.cc, optabs-query.h). Templates stay: their
  parameters are only known after deduction }
function CxsEnumOnlyCands(cands, a, b: Integer): Integer;
var items: array of Integer; c, i, j, f, pl, pt, ot, opnd: Integer; keep: Boolean;
begin
  c := 0;
  SetLength(items, CtListLen(cands) + 1);
  for i := 0 to CtListLen(cands) - 1 do
  begin
    f := CtListAt(cands, i);
    keep := CtDKind[f] <> cdkFunc;
    if not keep and (CtDType[f] >= 0) then
    begin
      pl := CtTList[CtDType[f]];
      for j := 0 to 1 do
      begin
        if j = 0 then opnd := a else opnd := b;
        if (opnd < 0) or (j >= CtListLen(pl)) then Continue;
        ot := CtUnqual(CtNType[opnd]);
        pt := CtUnqual(CtNonRef(CtListAt(pl, j)));
        if (CtTKind[ot] = ctkEnum) and (pt = ot) then keep := True;
      end;
    end;
    if keep then begin items[c] := f; Inc(c); end;
  end;
  Result := CtListFrom(items, c);
end;

function CxsTryOperator(n: Integer; const op: AnsiString; a, b: Integer): Boolean;
var cands, args, f, k: Integer;

  { an operand of class or enumeration type; an untyped one (-1) is
    neither: CtTKind[-1] read the word before the array }
  function ClassOrEnum(e: Integer): Boolean;
  var t: Integer;
  begin
    Result := False;
    if e < 0 then Exit;
    t := CtUnqual(CtNType[e]);
    if t < 0 then Exit;
    Result := CxsIsClassT(t) or (CtTKind[t] = ctkEnum);
  end;

begin
  Result := False;
  if not (ClassOrEnum(a) or ClassOrEnum(b)) then Exit;
  cands := CxsOperatorCands(op, a, b);
  if not CxsIsClassT(CtUnqual(CtNType[a])) and ((b < 0) or not CxsIsClassT(CtUnqual(CtNType[b]))) then
    cands := CxsEnumOnlyCands(cands, a, b);
  if CtListLen(cands) = 0 then Exit;
  CxsPrepCands(cands);
  if b >= 0 then args := CtListFrom([a, b], 2) else args := CtListFrom([a], 1);
  f := CxoResolve(cands, args, -1, -1, CxsScope);
  { the implicit copy or move assignment: CxsAssign's member-wise copy,
    the operand converted to the class there }
  { a base's, brought by `using Base::operator=;`: the left operand as
    that base, then the member-wise copy (llvm SymbolStringPoolTest) }
  if (f >= 0) and (op = '=') and ((CtDFlags[f] and cdfImplicit) <> 0) and (b >= 0) and
     (CxsMemberScopeClass(f) >= 0) and (CxsMemberScopeClass(f) <> CxsClassOf(CtUnqual(CtNType[a]))) then
  begin
    args := CtNode(cnkCast, CtNTok[n]);
    CtNIVal[args] := 1;
    CtNType[args] := CtTyLRef(CtTyClass(CxsMemberScopeClass(f)));
    CtNA[args] := a;
    CtNA[n] := args;
    CxsAssign(n);
    Result := True;
    Exit;
  end;
  if (f >= 0) and (op = '=') and ((CtDFlags[f] and cdfImplicit) <> 0) then Exit;
  if f < 0 then
  begin
    { unary & and the comma always have their built-in meaning to fall back
      on ([over.match.oper]): `this->init(&_M_stringbuf)` in <sstream> saw
      only the ios flag enums' binary operator& and failed }
    if ((op = '&') and (b < 0)) or (op = ',') then Exit;
    { !, && and || convert their operands to bool contextually, an explicit
      operator bool included (gcc_assert (rc) on a std::unique_ptr:
      analyzer/diagnostic-manager.cc) }
    if ((op = '!') or (op = '&&') or (op = '||')) and (CxoWhy = 'no viable function') then Exit;
    { no operator function fits, but every class operand converts to a
      scalar: the built-in candidates of [over.built] are left (gcc's
      scalar_int_mode `iv->mode != iv->extend_mode` beside wide-int.h's
      operator templates) }
    if (CxoWhy = 'no viable function') and
       (not CxsIsClassT(CtUnqual(CtNType[a])) or CxsHasConvFn(CtUnqual(CtNType[a]), 0)) and
       ((b < 0) or not CxsIsClassT(CtUnqual(CtNType[b])) or CxsHasConvFn(CtUnqual(CtNType[b]), 0)) then Exit;
    if CxsIsClassT(CtUnqual(CtNType[a])) or ((b >= 0) and CxsIsClassT(CtUnqual(CtNType[b]))) then
      CxsError(n, CxoWhy + ' for `operator' + op + '`');
    Exit;
  end;
  CxsMarkUsed(f);
  { becomes a call: callee = the function (member: on a), kids = operands }
  CtNKind[n] := cnkCall;
  CtNDecl[n] := f;
  CtNA[n] := CtNode(cnkName, CtNTok[n]);
  CxsSetDone(CtNA[n]);
  CtNDecl[CtNA[n]] := f;
  CtNType[CtNA[n]] := CtDType[f];
  CtNStr[CtNA[n]] := CtDName[f];
  CtNNext[a] := -1;
  if b >= 0 then CtNNext[b] := -1;
  if CxsIsNonStaticMember(f) then
  begin
    { a.operator@(b) }
    k := CtNA[n];
    CxsMakeMember(k, a, f);
    CtNKid[n] := b;
    CtNA[n] := k;
    CtNB[n] := -1;
    CxsSetFromDeclared(n, CxsCallRet(f));
    if b >= 0 then
    begin
      { CxoConvKind is indexed by the argument list, which held a first }
      CxoConvKind[0] := CxoConvKind[1];
      CxoConvDecl[0] := CxoConvDecl[1];
    end;
    CxsCallArgs(n, f, 0);
  end
  else
  begin
    CtNKid[n] := a;
    if b >= 0 then CtNNext[a] := b;
    CtNB[n] := -1;
    CxsSetFromDeclared(n, CxsCallRet(f));
    CxsCallArgs(n, f, 0);
  end;
  CtNOp[n] := '';
  Result := True;
end;

procedure CxsUnary(n: Integer);
var a, t, d: Integer; op: AnsiString;
begin
  op := CtNOp[n];
  a := CtNA[n];
  { &C::m, m a non-static member: a pointer to member ([expr.unary.op]/3),
    typed by the member's own class; &(C::m) stays an ordinary address }
  if (op = '&') and (CtNKind[a] = cnkName) and
     ((CtNQual[a] >= 0) or
      { &decltype (s)::m: the qualifier a class once resolved }
      ((CtNQual[a] = -2) and (CtNType2[a] >= 0) and (CxsConcreteQualClass(CtNType2[a]) >= 0))) then
  begin
    CxsAddrMember := True;
    CxsExpr(a);
    CxsAddrMember := False;
    d := CtNDecl[a];
    if (d >= 0) and (CtDKind[d] = cdkFunc) and (CtListLen(CtNList[a]) > 1) then
    begin
      { an overload set: untyped until its target type picks one
        (CxsConvert, overload resolution through CxoAddrOfHook) }
      CtNList[n] := CtNList[a];
      CtNType[n] := -1;
      CtNDecl[n] := -1;
      CtNCat[n] := ccPrvalue;
      Exit;
    end;
    if (d >= 0) and CxsIsNonStaticMember(d) and not ((CtDFlags[d] and cdfCtor) <> 0) then
    begin
      CtNDecl[n] := d;
      { `&In::get` of `auto get () const`: its return deduced first, as a
        call's is; typed `auto`, a `template <auto F>` given it kept the
        auto return in decltype (F) (llvm SandboxIR GenericSetter) }
      if CtDKind[d] = cdkFunc then CxsCallRet(d);
      CtNType[n] := CtTyMemPtr(CxsResolveT(CtDType[d]), CtTyClass(CxsMemberScopeClass(d)));
      CtNCat[n] := ccPrvalue;
      Exit;
    end;
  end;
  CxsExpr(a);
  if op = '&' then CxsTemplateIdArg(a);   { &f<int>: that specialization }
  { &C::g<1>, g a non-static member template: the specialization is known
    only now, and it is a pointer to member too. Typed as a plain function
    address, it converted to a null pointer to member function, so a call
    through `int (S::*F[]) () const = {&S::g<N>...}` jumped to 0 (llvm
    concat_iterator::get, STLExtrasTest) }
  if (op = '&') and (CtNKind[a] = cnkName) and (CtNQual[a] >= 0) and (CtNType[a] < 0) and
     (CtNTArgs[a] >= 0) and (CtNDecl[a] >= 0) and (CtListLen(CtNList[a]) = 1) then
  begin
    d := CxsTarget(CtNDecl[a]);
    if (CtDKind[d] = cdkTemplate) and not CxtIsVarTemplate(d) and (CxsTmplFunc(d) >= 0) and
       CxsIsNonStaticMember(CxsTmplFunc(d)) and (CtListLen(CtNTArgs[a]) = CtListLen(CxtParams(d))) then
      d := CxtSpecialize(d, CxsResolveArgTypes(CtNTArgs[a]))
    else d := -1;
    if (d >= 0) and (CtDKind[d] = cdkFunc) and (CtDType[d] >= 0) and ((CtDFlags[d] and cdfCtor) = 0) then
    begin
      CtDType[d] := CxsResolveT(CtDType[d]);
      CtNDecl[a] := d;
      CtNList[a] := CtListFrom([d], 1);
      CtNTArgs[a] := -1;
      CtNType[a] := CtDType[d];
      CxsMarkUsed(d);
      CtNDecl[n] := d;
      CtNType[n] := CtTyMemPtr(CxsResolveT(CtDType[d]), CtTyClass(CxsMemberScopeClass(d)));
      CtNCat[n] := ccPrvalue;
      Exit;
    end;
  end;
  { &f<P> of several templates (or functions) still untyped: the target
    type picks one, like &C::f above. googletest's MatcherBase::GetVTable,
    `{&MatchAndExplainImpl<P>, ...}` with two MatchAndExplainImpl
    templates, one removed by SFINAE, reached the C stage as the bare name }
  if (op = '&') and (CtNKind[a] = cnkName) and (CtNType[a] < 0) and (CtListLen(CtNList[a]) > 1) then
  begin
    CtNList[n] := CtNList[a];
    CtNTArgs[n] := CtNTArgs[a];
    CtNType[n] := -1;
    CtNDecl[n] := -1;
    CtNCat[n] := ccPrvalue;
    Exit;
  end;
  t := CtNType[a];
  if ((op = '++') or (op = '--')) and (CtNIVal[n] = 1) then
  begin
    { postfix: operator++(int) takes a dummy int }
    if CxsIsClassT(CtUnqual(t)) then
    begin
      CtNB[n] := CtNode(cnkIntLit, CtNTok[n]);
      CtNType[CtNB[n]] := CtTBuiltin[ctbInt];
      CxsSetDone(CtNB[n]);
      if CxsTryOperator(n, op, a, CtNB[n]) then Exit;
    end;
  end
  else if CxsTryOperator(n, op, a, -1) then Exit;
  if op = '*' then
  begin
    CxsClassToPtr(a);
    a := CtNA[n];
    CxsDecay(a);
    t := CtNType[a];
    if not CxsIsPtr(CtUnqual(t)) then begin CxsError(n, 'indirection through a non-pointer'); Exit; end;
    CtNType[n] := CtTSub[CtUnqual(t)];
    CtNCat[n] := ccLvalue;
  end
  else if op = '&' then
  begin
    if (CtNKind[a] = cnkName) and (CtNDecl[a] >= 0) and CxsIsFuncLike(CtNDecl[a]) then
      { resolved: `&f` with f returning std::function<Expected<T> (int)>
        kept that template-id unresolved, and deducing a forwarding
        reference from it failed (clang Transformer Parsing.cpp's
        StringMap<RangeSelectorOp<...>> M = {{"name", name}, ...}) }
      CtNType[n] := CtTyPtr(CxsResolveTQuiet(CtNType[a]))
    else
    begin
      if CtNCat[a] = ccPrvalue then begin CxsError(n, 'taking the address of a temporary'); Exit; end;
      CtNType[n] := CtTyPtr(t);
    end;
    CtNCat[n] := ccPrvalue;
  end
  else if (op = '!') and (CtVecBytes(CtNonRef(CtNType[a])) > 0) then CxsVecAgainstZero(n, '==')
  else if op = '!' then
  begin
    CxsToBool(a);
    CtNType[n] := CxsBoolT;
    CtNCat[n] := ccPrvalue;
  end
  else if (op = '++') or (op = '--') then
  begin
    CtNType[n] := t;
    if CtNIVal[n] = 1 then CtNCat[n] := ccPrvalue else CtNCat[n] := ccLvalue;
  end
  else if (op = '__real__') or (op = '__imag__') then
  begin
    t := CtUnqual(t);
    if (CtTKind[t] = ctkTrait) and (CtTName[t] = '_Complex') then CtNType[n] := CtListAt(CtTList[t], 0)
    else CtNType[n] := t;
    CtNCat[n] := CtNCat[a];
  end
  else
  begin
    { - + ~ : the promoted operand }
    CxsDecay(a);
    { a class operand (no operator found): through its conversion function,
      `+[]{...}` the function pointer of a capture-less lambda }
    if CxsIsClassT(CtUnqual(CtNType[a])) then CxsClassToScalar(a, CtTBuiltin[ctbInt]);
    if CxsIsScalarArith(CtNType[a]) then
    begin
      t := CxsPromote(CxsArithT(a));
      CxsConvert(a, t);
      CtNType[n] := t;
    end
    else
      CtNType[n] := CtUnqual(CtNType[a]);
    CtNCat[n] := ccPrvalue;
  end;
end;

function CxsIsCompare(const op: AnsiString): Boolean;
begin
  Result := (op = '==') or (op = '!=') or (op = '<') or (op = '>') or (op = '<=') or (op = '>=');
end;

function CxsIsNullConst(n: Integer): Boolean;
begin
  Result := ((CtNKind[n] = cnkIntLit) and (CtNIVal[n] = 0)) or (CtNKind[n] = cnkNullptr) or
            CxsIsBuiltin(CtNType[n], ctbNullptr);
end;

{ a op b with a GNU vector among them: a scalar stands for every element, a
  comparison makes the vector of signed integers of that size }
function CxsVecBinary(n: Integer; const op: AnsiString; a, b, ta, tb: Integer): Integer;
var v, w, es, al: Integer;
begin
  if CtVecBytes(ta) > 0 then v := CtUnqual(ta) else v := CtUnqual(tb);
  w := v;
  Result := v;
  if CtVecBytes(ta) = 0 then CxsConvert(a, CtVecElem(v))
  else if CtVecBytes(tb) = 0 then CxsConvert(b, CtVecElem(v))
  else if CtVecBytes(ta) <> CtVecBytes(tb) then CxsError(n, 'vectors of different sizes in `' + op + '`');
  if CxsIsCompare(op) and CxbSizeAlign(CtVecElem(v), es, al) then
  begin
    case es of
      1: w := CtTBuiltin[ctbSChar];
      2: w := CtTBuiltin[ctbShort];
      4: w := CtTBuiltin[ctbInt];
    else
      if CxsIsBuiltin(CtVecElem(v), ctbLLong) or CxsIsBuiltin(CtVecElem(v), ctbULLong) then w := CtTBuiltin[ctbLLong]
      else w := CtTBuiltin[ctbLong];
    end;
    Result := CtTyVec(w, CtVecBytes(v));
  end;
end;

{ two pointers with no composite pointer type ([expr.eq], [expr.type]): an
  object pointer and a function pointer, or pointers to two different
  arithmetic types (int * vs long *). Class pointees, base and derived, are
  not judged here. }
function CxsPtrsIncomparable(ta, tb: Integer): Boolean;
var pa, pb: Integer;
begin
  Result := False;
  if not (CxsIsPtr(ta) and CxsIsPtr(tb)) then Exit;
  pa := CtUnqual(CtTSub[ta]);
  pb := CtUnqual(CtTSub[tb]);
  if (pa < 0) or (pb < 0) or (pa = pb) then Exit;
  if CxsIsBuiltin(pa, ctbVoid) or CxsIsBuiltin(pb, ctbVoid) then Exit;
  if (CtTKind[pa] = ctkFunc) <> (CtTKind[pb] = ctkFunc) then Result := True
  else if (CtTKind[pa] = ctkBuiltin) and (CtTKind[pb] = ctkBuiltin) then Result := True;
end;

procedure CxsBinary(n: Integer);
var a, b, ta, tb, t: Integer; op: AnsiString;
begin
  op := CtNOp[n];
  a := CtNA[n];
  b := CtNB[n];
  CxsExpr(a);
  CxsExpr(b);
  if ((op = '.*') or (op = '->*')) and (CtNType[b] >= 0) and (CtTKind[CtUnqual(CtNType[b])] = ctkMemPtr) then
  begin
    { a member through a pointer to member: the member's type; a member
      function only as the callee of a call ([expr.mptr.oper]) }
    tb := CtUnqual(CtNType[b]);
    if op = '->*' then
    begin
      CxsDecay(a);
      ta := CtUnqual(CtNType[a]);
      if not CxsIsPtr(ta) then begin CxsError(n, '->* on a non-pointer'); Exit; end;
      ta := CtTSub[ta];
    end
    else
      ta := CtNType[a];
    if CtTKind[CtTSub[tb]] = ctkFunc then
    begin
      CtNType[n] := CtTSub[tb];
      CtNCat[n] := ccPrvalue;
    end
    else
    begin
      { the member's type as a template-id resolved to its class
        (std::vector<cm::string_view> Result::* through a class
        template's parameter: `(r.*m).emplace_back (arg)` was member
        access on a non-class) }
      CtNType[n] := CtTyCv(CxsResolveT(CtTSub[tb]), CtTCv[CtTSub[tb]] or CtTCv[ta]);
      if (op = '.*') and (CtNCat[a] <> ccLvalue) then CtNCat[n] := ccXvalue else CtNCat[n] := ccLvalue;
    end;
    Exit;
  end;
  if CxsTryOperator(n, op, a, b) then Exit;
  CtNCat[n] := ccPrvalue;
  { pointers to members compare for equality, with each other or a null
    constant ([expr.eq]/4) }
  if ((op = '==') or (op = '!=')) and
     (((CtNType[a] >= 0) and (CtTKind[CtUnqual(CtNType[a])] = ctkMemPtr)) or
      ((CtNType[b] >= 0) and (CtTKind[CtUnqual(CtNType[b])] = ctkMemPtr))) then
  begin
    if (CtNType[a] >= 0) and (CtTKind[CtUnqual(CtNType[a])] = ctkMemPtr) then t := CtUnqual(CtNType[a])
    else t := CtUnqual(CtNType[b]);
    CxsConvert(a, t);
    CxsConvert(b, t);
    CtNType[n] := CxsBoolT;
    Exit;
  end;
  if ((op = '&&') or (op = '||')) and ((CtVecBytes(CtNonRef(CtNType[a])) > 0) or (CtVecBytes(CtNonRef(CtNType[b])) > 0)) then
  begin
    { element by element: (a != 0) & (b != 0), both evaluated }
    if (CtVecBytes(CtNonRef(CtNType[a])) = 0) or (CtVecBytes(CtNonRef(CtNType[b])) = 0) then
      begin CxsError(n, 'a vector and a scalar in `' + op + '`'); Exit; end;
    CxsWrap(a, cnkBinary); CxsVecAgainstZero(a, '!=');
    CxsWrap(b, cnkBinary); CxsVecAgainstZero(b, '!=');
    if op = '&&' then CtNOp[n] := '&' else CtNOp[n] := '|';
    CtNType[n] := CxsVecBinary(n, CtNOp[n], a, b, CtNType[a], CtNType[b]);
    CtNCat[n] := ccPrvalue;
    Exit;
  end;
  if (op = '&&') or (op = '||') then
  begin
    CxsToBool(a);
    CxsToBool(b);
    CtNType[n] := CxsBoolT;
    Exit;
  end;
  if CxsIsClassT(CtUnqual(CtNType[a])) then CxsClassToScalar(a, CtUnqual(CtNType[b]));
  if CxsIsClassT(CtUnqual(CtNType[b])) then CxsClassToScalar(b, CtUnqual(CtNType[a]));
  CxsDecay(a);
  CxsDecay(b);
  ta := CxsArithT(a);
  tb := CxsArithT(b);
  if (CtVecBytes(ta) > 0) or (CtVecBytes(tb) > 0) then begin
    CtNType[n] := CxsVecBinary(n, op, a, b, ta, tb);
    Exit;
  end;
  if (op = '<<') or (op = '>>') then
  begin
    t := CxsPromote(ta);
    CxsConvert(a, t);
    CxsConvert(b, CxsPromote(tb));
    CtNType[n] := t;
    Exit;
  end;
  if CxsIsPtr(ta) or CxsIsPtr(tb) or CxsIsBuiltin(ta, ctbNullptr) or CxsIsBuiltin(tb, ctbNullptr) then
  begin
    if CxsIsCompare(op) then
    begin
      { only as a substitution failure for now (json's sentinel parse
        overload, can_compare_ne<const char *, lambda>): outside a probe
        the comparison is still taken }
      if (CxtProbe > 0) and CxsPtrsIncomparable(ta, tb) then
      begin
        CxsError(n, 'comparison between distinct pointer types');
        Exit;
      end;
      if CxsIsPtr(ta) and not CxsIsPtr(tb) then CxsConvert(b, ta)
      else if CxsIsPtr(tb) and not CxsIsPtr(ta) then CxsConvert(a, tb)
      else if CxsIsPtr(ta) and CxsIsPtr(tb) and CxsIsClassT(CtUnqual(CtTSub[ta])) and
              CxsIsClassT(CtUnqual(CtTSub[tb])) and (CtUnqual(CtTSub[ta]) <> CtUnqual(CtTSub[tb])) then
      begin
        { a derived and a base pointer: both to the base ([expr.eq]/3). The
          addresses differ when the base is not at offset 0 }
        t := CxsCompositePtr(ta, tb);
        if CtUnqual(CtTSub[t]) <> CtUnqual(CtTSub[ta]) then CxsConvert(a, t)
        else if (CxsClassOf(CtUnqual(CtTSub[t])) >= 0) and
                CxoIsBaseOf(CxsClassOf(CtUnqual(CtTSub[t])), CxsClassOf(CtUnqual(CtTSub[tb]))) then CxsConvert(b, t);
      end;
      CtNType[n] := CxsBoolT;
    end
    else if (op = '-') and CxsIsPtr(ta) and CxsIsPtr(tb) then
      CtNType[n] := CtTBuiltin[ctbLong]
    else if CxsIsPtr(ta) then
      CtNType[n] := ta
    else
      CtNType[n] := tb;
    Exit;
  end;
  if CxsIsScalarArith(ta) and CxsIsScalarArith(tb) then
  begin
    t := CxsCommonArith(ta, tb);
    CxsConvert(a, t);
    CxsConvert(b, t);
    if CxsIsCompare(op) then CtNType[n] := CxsBoolT else CtNType[n] := t;
    Exit;
  end;
  CxsError(n, 'invalid operands to `' + op + '` (' + CtTypeStr(ta) + ', ' + CtTypeStr(tb) + ')');
end;
{ b's type is a's class, and the class declares no copy or move
  assignment of its own: the implicit copy assignment is the one }
function CxsSameClassNoUserAssign(ta, tb: Integer): Boolean;
var ua, ub, d, f: Integer;
begin
  Result := False;
  if (ta < 0) or (tb < 0) then Exit;
  ua := CtUnqual(ta);
  ub := CtUnqual(CtNonRef(tb));
  if (CtTKind[ua] <> ctkClass) or (CtTKind[ub] <> ctkClass) or (CtTDecl[ua] <> CtTDecl[ub]) then Exit;
  d := CtTDecl[ua];
  if (d < 0) or (CtDInner[d] < 0) then Exit;
  { implicitly declared ([class.copy.assign]: no user operator=(X), (X&),
    (const X&), (volatile ...), (X&&); a template never counts) and not
    defined as deleted (a member or base forbidding it) }
  f := CxrImplicit(d, 4);
  Result := (f >= 0) and ((CtDFlags[f] and cdfDeleted) = 0);
end;

procedure CxsAssign(n: Integer);
var a, b, t, f: Integer; op: AnsiString;
begin
  op := CtNOp[n];
  a := CtNA[n];
  b := CtNB[n];
  CxsExpr(a);
  CxsExpr(b);
  t := CtNType[a];
  if CxsIsClassT(CtUnqual(t)) then
  begin
    { [class.copy.assign]: a class whose own operator= takes something else
      (ostreambuf_iterator's operator=(_CharT)) still has the implicit copy
      assignment, and that is what `a = b` from the same class calls
      (libstdc++ num_put::do_put's `__s = _M_insert_int(...)`) }
    if (op = '=') and CxsSameClassNoUserAssign(t, CtNType[b]) then
    begin
      if CtNCat[b] <> ccLvalue then CtNIVal[n] := 1 else CtNIVal[n] := 0;
      CxsConvert(b, CtTyLRef(CtTyCv(CtUnqual(t), CtCvConst)));
      CtNType[n] := t;
      CtNCat[n] := ccLvalue;
      Exit;
    end;
    if CxsTryOperator(n, op, a, b) then Exit;
    { x op= v with x a class converting to an lvalue reference to a
      scalar: the built-in operator on what it refers to (llvm
      ARMJITSymbolFlags' `operator TargetFlagsType & ()`, `Flags |=
      ARMJITSymbolFlags::Thumb`) }
    if op <> '=' then begin
      f := CxsConvFnToLRefScalar(CtTDecl[CtUnqual(t)], 0);
      if f < 0 then begin CxsError(n, 'no `operator' + op + '` for ' + CtTypeStr(t)); Exit; end;
      CxsConvertArg(a, CtTSub[CtDType[f]], cxcUser, f);
      t := CtNonRef(CtNType[a]);
    end else begin
    { the implicit copy assignment; the implicit move assignment from an
      rvalue (CtNIVal 1) }
    { `tok = {}`, `r = { a, b }`: a T list-initialized, then moved in }
    if CtNKind[b] = cnkInitList then CxsInitListTo(b, CtUnqual(t));
    if CtNCat[b] <> ccLvalue then CtNIVal[n] := 1 else CtNIVal[n] := 0;
    CxsConvert(b, CtTyLRef(CtTyCv(CtUnqual(t), CtCvConst)));
    CtNType[n] := t;
    CtNCat[n] := ccLvalue;
    Exit;
    end;
  end;
  if CxsTryOperator(n, op, a, b) then Exit;
  if CtNCat[a] = ccPrvalue then begin CxsError(n, 'assignment to a temporary'); Exit; end;
  { x op= c with c a class: the built-in operator through c's conversion
    function, as for x op c (tree-ssa-uninit's `bb->flags |= ft_reachable`,
    an auto_bb_flag; `=` converts in CxsConvert) }
  if (op <> '=') and CxsIsClassT(CtUnqual(CtNType[b])) then CxsClassToScalar(b, CtUnqual(t));
  CxsDecay(b);
  if (op <> '=') and (CtVecBytes(t) > 0) then begin
    if CtVecBytes(CtNType[b]) = 0 then CxsConvert(b, CtVecElem(t));
  end
  else if op = '=' then CxsConvert(b, CtUnqual(t))
  else if (op = '<<=') or (op = '>>=') then CxsConvert(b, CxsPromote(CxsArithT(b)))
  else if CxsIsScalarArith(t) and CxsIsScalarArith(CtNType[b]) then
    CxsConvert(b, CxsCommonArith(t, CxsArithT(b)));
  CtNType[n] := t;
  CtNCat[n] := ccLvalue;
end;

{ the composite pointer type of two object pointer types ([expr.type]/4):
  pointees alike but for cv, either one void, or one a base of the other,
  each case with the union of their cvs. It was the first operand's type,
  so `true ? p : cq` was N * and std::common_type_t<N *, const N *> too:
  std::less<> on a pointer and a pointer to const had no viable
  operator() (LLVM's BalancedPartitioning) }
function CxsCompositePtr(tb, tc: Integer): Integer;
var pb, pc, ub, uc, cv, cb, cc: Integer;
begin
  Result := tb;
  pb := CtTSub[tb]; pc := CtTSub[tc];
  if (pb < 0) or (pc < 0) then Exit;
  ub := CtUnqual(pb); uc := CtUnqual(pc);
  cv := CtTCv[pb] or CtTCv[pc];
  if ub = uc then Result := CtTyPtr(CtTyCv(ub, cv))
  else if CxsIsVoid(ub) then Result := CtTyPtr(CtTyCv(ub, cv))
  else if CxsIsVoid(uc) then Result := CtTyPtr(CtTyCv(uc, cv))
  else if CxsIsClassT(ub) and CxsIsClassT(uc) then begin
    cb := CxsClassOf(ub); cc := CxsClassOf(uc);
    if CxoIsBaseOf(cc, cb) then Result := CtTyPtr(CtTyCv(uc, cv))
    else if CxoIsBaseOf(cb, cc) then Result := CtTyPtr(CtTyCv(ub, cv));
  end;
end;

{ `m ? b : c` of a vector m (g++'s extension): an element of b or c each }
procedure CxsVecCond(n: Integer);
var a, b, c, tb, tc, t, cnt: Integer;
begin
  a := CtNA[n]; b := CtNB[n]; c := CtNC[n];
  CxsExpr(b);
  CxsExpr(c);
  CxsDecay(b);
  CxsDecay(c);
  tb := CtUnqual(CtNonRef(CtNType[b]));
  tc := CtUnqual(CtNonRef(CtNType[c]));
  cnt := CtVecBytes(CtNonRef(CtNType[a])) div CxsVecElemSize(CtNonRef(CtNType[a]));
  if CtVecBytes(tb) > 0 then
  begin
    t := tb;
    if CtVecBytes(tc) = 0 then CxsConvert(c, CtVecElem(t))
    else if tc <> tb then begin CxsError(n, 'a vector ?: with arms of different types'); Exit; end;
  end
  else if CtVecBytes(tc) > 0 then
  begin
    t := tc;
    CxsConvert(b, CtVecElem(t));
  end
  else
  begin
    if not CtIsArithmetic(tb) or not CtIsArithmetic(tc) then begin CxsError(n, 'a vector ?: with an arm that is no number'); Exit; end;
    t := CxsCommonArith(tb, tc);
    if tb = tc then t := tb;
    CxsConvert(b, t);
    CxsConvert(c, t);
    t := CtTyVec(t, cnt * CxsVecElemSize(CtTyVec(t, 16)));
  end;
  if (CtVecBytes(t) div CxsVecElemSize(t) <> cnt) or
     (CxsVecElemSize(t) <> CxsVecElemSize(CtNonRef(CtNType[a]))) then
    begin CxsError(n, 'a vector ?: whose arms do not have the shape of the condition'); Exit; end;
  CtNKind[n] := cnkBuiltinCall; CtNStr[n] := '__pxx_vec_select';
  CtNA[n] := -1; CtNB[n] := -1; CtNC[n] := -1;
  CtNKid[n] := a; CtNNext[a] := b; CtNNext[b] := c; CtNNext[c] := -1;
  CtNType[n] := t; CtNCat[n] := ccPrvalue;
end;

procedure CxsCond(n: Integer);
var a, b, c, tb, tc, t, i: Integer; sbc, scb: TCxoIcs; okBC, okCB: Boolean;
begin
  a := CtNA[n]; b := CtNB[n]; c := CtNC[n];
  CxsExpr(a);
  if CtVecBytes(CtNonRef(CtNType[a])) > 0 then begin CxsVecCond(n); Exit; end;
  CxsToBool(a);
  CxsExpr(b);
  CxsExpr(c);
  tb := CtNType[b];
  tc := CtNType[c];
  if (tb = tc) and (CtNCat[b] = ccLvalue) and (CtNCat[c] = ccLvalue) then
  begin
    CtNType[n] := tb;
    CtNCat[n] := ccLvalue;
    Exit;
  end;
  { two class lvalues, one binding directly to an lvalue reference to the
    other's type (derived to base, or adding cv): an lvalue of that type
    ([expr.cond]/4.1). cmake's `WriteBuild (cond ? os :
    *this->GetImplFileStream (config), build)`, an std::ostream & and a
    cmGeneratedFileStream, had no viable function: the result was a
    prvalue copy of the stream }
  if (CtNCat[b] = ccLvalue) and (CtNCat[c] = ccLvalue) and (tb >= 0) and (tc >= 0) and
     CxsIsClassT(CtUnqual(CtNonRef(tb))) and CxsIsClassT(CtUnqual(CtNonRef(tc))) then
  begin
    t := -1;
    if CxoRefCompatible(CtNonRef(tb), CtNonRef(tc)) and not CxoRefCompatible(CtNonRef(tc), CtNonRef(tb)) then t := CtNonRef(tb)
    else if CxoRefCompatible(CtNonRef(tc), CtNonRef(tb)) and not CxoRefCompatible(CtNonRef(tb), CtNonRef(tc)) then t := CtNonRef(tc);
    if t >= 0 then
    begin
      { each operand not of that type becomes its base subobject, an
        lvalue (a static_cast<B &>'s cast node, IVal 1: emitted as
        `(*base pointer)`; a conversion to the reference type was
        already an address, and the call took the address again) }
      if CtUnqual(CtNonRef(tb)) <> CtUnqual(t) then begin
        CxsWrap(b, cnkCast); CtNIVal[b] := 1; CtNType[b] := t; CtNCat[b] := ccLvalue;
      end;
      if CtUnqual(CtNonRef(tc)) <> CtUnqual(t) then begin
        CxsWrap(c, cnkCast); CtNIVal[c] := 1; CtNType[c] := t; CtNCat[c] := ccLvalue;
      end;
      CtNType[n] := t;
      CtNCat[n] := ccLvalue;
      Exit;
    end;
  end;
  CtNCat[n] := ccPrvalue;
  if CxsIsVoid(tb) or CxsIsVoid(tc) then begin CtNType[n] := CtTBuiltin[ctbVoid]; Exit; end;
  { a class operand against an array, before the array decays: the
    literal reaches a constructor taking `const char (&)[N]` (llvm's
    `ErrorMessage.empty () ? "invalid JSON contents" : ErrorMessage` with
    a StringLiteral is a StringLiteral; as a char * it was the
    StringLiteral cast to char *, refused by C, JSON.cpp:231) }
  if (CxsIsClassT(CtUnqual(CtNonRef(tb))) and (CtTKind[CtUnqual(CtNonRef(tc))] = ctkArray)) or
     (CxsIsClassT(CtUnqual(CtNonRef(tc))) and (CtTKind[CtUnqual(CtNonRef(tb))] = ctkArray)) then
  begin
    tb := CtUnqual(CtNonRef(tb));
    tc := CtUnqual(CtNonRef(tc));
    CxoIcs(CtNType[b], CtNCat[b], b, tc, True, sbc);
    CxoIcs(CtNType[c], CtNCat[c], c, tb, True, scb);
    okBC := (sbc.Kind <> cxcNone) and not sbc.Ambiguous;
    okCB := (scb.Kind <> cxcNone) and not scb.Ambiguous;
    if okBC and not okCB and CxsIsClassT(tc) then t := tc
    else if okCB and not okBC and CxsIsClassT(tb) then t := tb
    else t := -1;
    if t >= 0 then begin
      CxsConvert(b, t);
      CxsConvert(c, t);
      CtNType[n] := t;
      Exit;
    end;
  end;
  CxsDecay(b);
  CxsDecay(c);
  tb := CtUnqual(CtNType[b]);
  tc := CtUnqual(CtNType[c]);
  { the same type on both sides is the result's: an enum stays the enum
    (gcc's TYPE_MODE, `v ? vector_type_mode (t) : t->type_common.mode`,
    passed to get_mode_alignment (machine_mode)); the usual arithmetic
    conversions only meet two different types ([expr.cond]/7) }
  if tb = tc then t := tb
  else if CxsIsScalarArith(tb) and CxsIsScalarArith(tc) then t := CxsCommonArith(CxsArithT(b), CxsArithT(c))
  { a class operand first, before a pointer on the other side: libcody's
    `words.size () == 2 ? words[1] : u8"malformed error response"` is a
    std::string (the literal through its constructor), not a char * (the
    string through operator string_view, which C then refused to cast) }
  else if CxsIsClassT(tb) or CxsIsClassT(tc) then
  begin
    { a class operand: each converted to the other's type, the way that
      works is the result ([expr.cond]/4): `c ? 0 : GET_MODE_SIZE (m)` is a
      poly_uint16 (0 through its constructor), not an int }
    CxoIcs(CtNType[b], CtNCat[b], b, tc, True, sbc);
    CxoIcs(CtNType[c], CtNCat[c], c, tb, True, scb);
    okBC := (sbc.Kind <> cxcNone) and not sbc.Ambiguous;
    okCB := (scb.Kind <> cxcNone) and not scb.Ambiguous;
    if okBC and not okCB then t := tc else t := tb;
    { neither converts to the other, a class against a pointer: the
      builtin T operator?: (bool, T, T) of [over.built]/25 through the
      class's conversion to a pointer, the composite of both. clang
      FileEntryRef (operator const FileEntry *) against a FileEntry *
      (PPMacroExpansion.cpp) was a FileEntryRef made from the pointer }
    if not okBC and not okCB then begin
      if CxsIsClassT(tb) and CxsIsPtr(tc) then i := CxsConvFnToPtr(CtTDecl[CtUnqual(tb)], 0)
      else if CxsIsClassT(tc) and CxsIsPtr(tb) then i := CxsConvFnToPtr(CtTDecl[CtUnqual(tc)], 0)
      else i := -1;
      if (i >= 0) and CxsIsPtr(CtUnqual(CtNonRef(CtTSub[CtDType[i]]))) then begin
        if CxsIsPtr(tc) then t := CxsCompositePtr(CtUnqual(CtNonRef(CtTSub[CtDType[i]])), tc)
        else t := CxsCompositePtr(tb, CtUnqual(CtNonRef(CtTSub[CtDType[i]])));
        if CxsIsClassT(tb) then CxsClassToPtr(b) else CxsClassToPtr(c);
      end;
    end;
  end
  else if CxsIsPtr(tb) and CxsIsPtr(tc) then t := CxsCompositePtr(tb, tc)
  else if CxsIsPtr(tb) then t := tb
  else if CxsIsPtr(tc) then t := tc
  else t := tb;
  CxsConvert(b, t);
  CxsConvert(c, t);
  CtNType[n] := t;
end;

procedure CxsIndex(n: Integer);
var a, b, ta: Integer;
begin
  a := CtNA[n]; b := CtNB[n];
  CxsExpr(a);
  CxsExpr(b);
  if CxsTryOperator(n, '[]', a, b) then Exit;
  if CtVecBytes(CtNType[a]) > 0 then begin
    { an element of a vector }
    CxsDecay(b);
    if CxsIsClassT(CtUnqual(CtNType[b])) then CxsClassToScalar(b, CtTBuiltin[ctbLong]);
    CtNType[n] := CtTyCv(CtVecElem(CtNType[a]), CtTCv[CtNType[a]]);
    if CtNCat[a] = ccPrvalue then CtNCat[n] := ccPrvalue else CtNCat[n] := CtNCat[a];
    Exit;
  end;
  if not CxsIsPtr(CtUnqual(CtNType[b])) and (CtTKind[CtUnqual(CtNonRef(CtNType[b]))] <> ctkArray) then begin
    CxsClassToPtr(a);
    a := CtNA[n];
  end;
  CxsDecay(a);
  CxsDecay(b);
  ta := CtUnqual(CtNType[a]);
  if not CxsIsPtr(ta) then
  begin
    { i[p] }
    if CxsIsPtr(CtUnqual(CtNType[b])) then
    begin
      CtNA[n] := b; CtNB[n] := a;
      a := CtNA[n]; b := CtNB[n];
      ta := CtUnqual(CtNType[a]);
    end
    else
      CxsError(n, 'subscript of a non-array');
  end;
  { a class-typed index converts through its conversion function to an
    integer or enum ([over.built]/14): gcc's mode_class[Pmode], a
    scalar_int_mode with `operator machine_mode`, subscripted with the
    object's address in C (cc1 init_derived_machine_modes) }
  if CxsIsClassT(CtUnqual(CtNType[b])) then CxsClassToScalar(b, CtTBuiltin[ctbLong]);
  CtNType[n] := CtTSub[ta];
  CtNCat[n] := ccLvalue;
end;

{ does the condition of f's noexcept (expr) hold: parsed, instantiated and
  evaluated when first asked. One that cannot be evaluated here (dependent, or
  asked again while being answered) counts as noexcept. It always did:
  noexcept (std::__relocate_a (...)) held for a type whose copy throws, so
  growing a vector of it terminated instead of passing the exception on }
function CxsNxHolds(f: Integer): Boolean;
var n, sc, save, sp, sUnev, base: Integer; sf, sSub: Boolean; sWhy, sEWhy: AnsiString; v: Int64;
begin
  Result := CtDNxVal[f] <> 1;
  if CtDNxVal[f] <> 0 then Exit;
  { the pattern itself, uninstantiated }
  if (CtDPattern[f] < 0) and (CtDNxDepth[f] > 0) then Exit;
  CtDNxVal[f] := 3;
  sSub := CxtSubstFailed; sWhy := CxtWhy; sEWhy := CxeWhy;
  sp := CxtProbe; sf := CxtProbeFailed;
  CxtProbe := CxtProbe + 1; CxtProbeFailed := False;
  CxtSubstFailed := False;
  CxtDedPush;
  if CtDNxTok[f] >= 0 then begin n := CpNoexceptCond(f); sc := CtDNxScope[f]; end
  else begin
    n := 0; sc := -1;
    if not CxtInstantiateFuncOr(f, n, sc) then n := -1;
  end;
  if (n >= 0) and not CxtSubstFailed and not CxtProbeFailed then
  begin
    save := CxsScope; sUnev := CxsUneval; base := CxtCtxBase;
    CxsScope := sc; CxsUneval := 0; CxtCtxBase := CxtCtxN;
    CxsExpr(n);
    if not CxtProbeFailed and CxeEval(n, v) then CtDNxVal[f] := 1 + Ord(v <> 0);
    CxsScope := save; CxsUneval := sUnev; CxtCtxBase := base;
  end;
  CxtDedPop;
  { PXXDBG=cxe.why: the condition that was not evaluated, and why }
  if (CtDNxVal[f] = 3) and PxxDbgEnabled('cxe.why') then
    writeln(StdErr, '[cxe.why] noexcept of ', CtDName[f], ': ', CxtWhy, ' ', CxeWhy);
  CxtProbe := sp; CxtProbeFailed := sf;
  CxtSubstFailed := sSub; CxtWhy := sWhy; CxeWhy := sEWhy;
  Result := CtDNxVal[f] <> 1;
end;

function CxsDeclaredNoexcept(f: Integer): Boolean;
begin
  Result := (f >= 0) and (CtDType[f] >= 0) and
            (((CtTFlags[CtDType[f]] and ctfNoexcept) <> 0) or
             (((CtTFlags[CtDType[f]] and ctfNoexceptExpr) <> 0) and CxsNxHolds(f)));
end;

{ can analysed expression e throw ([except.spec]/6, approximately): a call
  or construction of a function not declared noexcept, a call through a
  pointer, new, throw }
function CxsFnNoexcept(f: Integer): Boolean;
var c, k: Integer;
begin
  Result := CxsDeclaredNoexcept(f);
  if Result or (f < 0) then Exit;
  Result := (CtDFlags[f] and cdfDtor) <> 0;
  if Result or ((CtDFlags[f] and (cdfImplicit or cdfDefaulted)) = 0) then Exit;
  { a compiler-made or defaulted member: as its class's members' are }
  Result := True;
  c := -1;
  if (CtDScope[f] >= 0) and (CtSKind[CtDScope[f]] = cskClass) then c := CtSOwner[CtDScope[f]];
  if c < 0 then Exit;
  k := CxrKindOf(c, f);
  if (k >= 1) and (k <= 5) then Result := CxrSubobjectsOk(c, k, 2);
end;

{ e makes a class object with no constructor named: a copy or move of
  another object of the class, or a default one, by the implicit member.
  Can that one throw, as its members' can }
function CxsImplicitMayThrow(e: Integer): Boolean;
var t, s, st, args: Integer;
begin
  Result := False;
  if (CtNType[e] < 0) or CtIsRef(CtNType[e]) then Exit;
  t := CtUnqual(CtNType[e]);
  if (CtTKind[t] <> ctkClass) or CxtDependent(t) then Exit;
  if CtNKind[e] = cnkCast then s := CtNA[e] else s := CtNKid[e];
  if s < 0 then begin
    if CtNKind[e] <> cnkConstruct then Exit;
    args := CtList(0);
  end
  else begin
    if (CtNNext[s] >= 0) or not (CtNCat[s] in [ccLvalue, ccXvalue]) or (CtNType[s] < 0) then Exit;
    st := CtNonRef(CtNType[s]);
    if (CtTKind[CtUnqual(st)] <> ctkClass) or (CtTDecl[CtUnqual(st)] <> CtTDecl[t]) then Exit;
    { (an implicit move is marked so, its operand bound as a const &) }
    if (CtNKind[e] = cnkConstruct) and (CtNIVal[e] = 1) then args := CtListFrom([CtTyRRef(CtUnqual(st))], 1)
    else if CtNCat[s] = ccLvalue then args := CtListFrom([CtTyLRef(st)], 1) else args := CtListFrom([CtTyRRef(st)], 1);
  end;
  Result := CxrConstructible(t, args, 0) and not CxrConstructible(t, args, 2);
end;

{ a call through a pointer or reference to a noexcept function type }
function CxsCalleeNoexcept(c: Integer): Boolean;
var t: Integer;
begin
  Result := False;
  if (c < 0) or (CtNType[c] < 0) then Exit;
  t := CtUnqual(CtNonRef(CtNType[c]));
  if CtTKind[t] = ctkPtr then t := CtUnqual(CtTSub[t]);
  Result := (CtTKind[t] = ctkFunc) and ((CtTFlags[t] and ctfNoexcept) <> 0);
end;

function CxsMayThrow(e, depth: Integer): Boolean;
var k: Integer;
begin
  Result := False;
  if (e < 0) or (depth > 200) then Exit;
  if (CtNKind[e] in [cnkCast, cnkConstruct]) and (CtNDecl[e] < 0) and CxsImplicitMayThrow(e) then
  begin
    Result := True;
    Exit;
  end;
  case CtNKind[e] of
    cnkThrow, cnkNew: begin Result := True; Exit; end;
    cnkCall:
      if ((CtNDecl[e] < 0) and not CxsCalleeNoexcept(CtNA[e])) or
         ((CtNDecl[e] >= 0) and not CxsFnNoexcept(CtNDecl[e])) then
        { a pseudo-destructor call has no function: it cannot throw }
        if not ((CtNA[e] >= 0) and (CtNKind[CtNA[e]] = cnkMember) and (Copy(CtNStr[CtNA[e]], 1, 1) = '~')) then
        begin Result := True; Exit; end;
    cnkConstruct:
      if (CtNDecl[e] >= 0) and not CxsFnNoexcept(CtNDecl[e]) then begin Result := True; Exit; end;
    cnkNoexcept, cnkSizeof, cnkAlignof, cnkTypeTrait, cnkTypeid: Exit;   { unevaluated }
  end;
  if (CtNDecl[e] >= 0) and (CtNKind[e] in [cnkUnary, cnkBinary, cnkAssign, cnkIndex]) and
     (CtDKind[CtNDecl[e]] = cdkFunc) and not CxsFnNoexcept(CtNDecl[e]) then
  begin
    { an overloaded operator }
    Result := True;
    Exit;
  end;
  if CxsMayThrow(CtNA[e], depth + 1) or CxsMayThrow(CtNB[e], depth + 1) or CxsMayThrow(CtNC[e], depth + 1) then
  begin
    Result := True;
    Exit;
  end;
  k := CtNKid[e];
  while k >= 0 do
  begin
    if CxsMayThrow(k, depth + 1) then begin Result := True; Exit; end;
    k := CtNNext[k];
  end;
end;

{ the constexpr evaluator's hook: noexcept node n, analysed in scope (its
  operand's names looked up there); False when it could not be }
function CxsNoexceptIn(n, scope: Integer): Boolean;
var save, sp: Integer; sf, failed: Boolean;
begin
  Result := False;
  if (n < 0) or (CtNKind[n] <> cnkNoexcept) or (CtNA[n] < 0) then Exit;
  save := CxsScope;
  if scope >= 0 then CxsScope := scope;
  { a probe: an operand that cannot be analysed here (still dependent)
    leaves the node unanswered, not a program error }
  sp := CxtProbe; sf := CxtProbeFailed;
  CxtProbe := CxtProbe + 1; CxtProbeFailed := False;
  Inc(CxsUneval);
  CxsExpr(CtNA[n]);
  Dec(CxsUneval);
  failed := CxtProbeFailed;
  CxtProbe := sp; CxtProbeFailed := sf;
  CxsScope := save;
  if failed then Exit;
  if CxsMayThrow(CtNA[n], 0) then CtNIVal[n] := 2 else CtNIVal[n] := 3;
  Result := True;
end;

{ ---- class template argument deduction ([over.match.class.deduct]) ----

  `ArrayRef (p, n)`, `std::pair p (1, 2.0)`: a class template's name with no
  template arguments, as the type of a functional cast or of a variable
  with an initializer. Its explicit deduction guides
  (`template <typename T> ArrayRef (const T *, size_t) -> ArrayRef<T>;`,
  parsed as cdfGuide functions) are each wrapped in a function template and
  resolved against the initializer's arguments as a call; the chosen
  guide's return type is the class. Without it pxx took the bare name as a
  scalar: "a scalar initialised from several values" in 7 LLVMSupport
  units. Not yet: the implicit guides from the constructors (a class
  template without explicit guides keeps the old path), and a braced
  initializer (`std::vector v {1, 2}`, `std::array a {1, 2}`), which needs
  them. }
var
  CxsGuideScanned: Integer = 0;          { CtDN when the guides were last collected }
  CxsGuideOf, CxsGuideTm: array of Integer;   { guide wrapper template, and its class template }
  CxsGuideN: Integer = 0;

procedure CxsCollectGuides;
var d, w: Integer;
begin
  d := CxsGuideScanned;
  CxsGuideScanned := CtDN;
  while d < CxsGuideScanned do
  begin
    if (CtDKind[d] = cdkFunc) and ((CtDFlags[d] and cdfGuide) <> 0) and (CtDPattern[d] >= 0) and
       (CtDTParams[d] >= 0) then
    begin
      w := CtDecl(cdkTemplate, -1, CtDName[d], CtDTok[d]);
      CtDScope[w] := CtDScope[d];
      CtDPattern[w] := d;
      CtDTParams[w] := CtDTParams[d];
      CtDFlags[w] := cdfNoLookup;
      if CxsGuideN >= Length(CxsGuideOf) then
      begin
        SetLength(CxsGuideOf, CxsGuideN * 2 + 16);
        SetLength(CxsGuideTm, CxsGuideN * 2 + 16);
      end;
      CxsGuideOf[CxsGuideN] := w;
      CxsGuideTm[CxsGuideN] := CtDPattern[d];
      Inc(CxsGuideN);
    end;
    Inc(d);
  end;
end;

{ class template tm's implicit deduction guides ([over.match.class.deduct]):
  for each constructor of the pattern, a function template over tm's
  parameters (and a constructor template's own) taking the constructor's
  parameters and returning tm<its parameters>. The copy deduction
  candidate is CxsCtadType's; a constructor taking the class itself is
  left to it. Made once per template }
var CxsImpGuideTm, CxsImpGuideList: array of Integer;
    CxsImpGuideN: Integer = 0;

function CxsImplicitGuides(tm: Integer): Integer;
var pat, d, f, w, fn, own, tp, items, n, i, pl, u, ret, start: Integer; arr: array of Integer;
begin
  for i := 0 to CxsImpGuideN - 1 do
    if CxsImpGuideTm[i] = tm then begin Result := CxsImpGuideList[i]; Exit; end;
  { the guides made here are no explicit ones for CxsCollectGuides }
  CxsCollectGuides;
  start := CtDN;
  n := 0;
  SetLength(arr, 0);
  pat := CtDPattern[tm];
  if (pat >= 0) and (CtDInner[pat] >= 0) then
  begin
    ret := CtTySpecial(tm, CxtOwnArgs(tm));
    d := CtSFirst[CtDInner[pat]];
    while d >= 0 do
    begin
      fn := -1; own := -1;
      if (CtDKind[d] = cdkFunc) and ((CtDFlags[d] and cdfCtor) <> 0) then fn := d
      else if (CtDKind[d] = cdkTemplate) and (CtDPattern[d] >= 0) and (CtDKind[CtDPattern[d]] = cdkFunc) and
              ((CtDFlags[CtDPattern[d]] and cdfCtor) <> 0) then
      begin
        fn := CtDPattern[d]; own := CxtParams(d);
      end;
      if (fn >= 0) and (CtDType[fn] >= 0) and (CtTKind[CtDType[fn]] = ctkFunc) and
         ((CtDFlags[fn] and cdfDeleted) = 0) then
      begin
        pl := CxoParams(fn);
        { X (const X &), X (X &&), X (const X<T> &): the copy candidate's }
        if CtListLen(pl) >= 1 then
        begin
          u := CtUnqual(CtNonRef(CtListAt(pl, 0)));
          if (u >= 0) and (((CtTKind[u] = ctkSpecial) and (CtTDecl[u] = tm)) or
             ((CtTKind[u] = ctkClass) and (CtTDecl[u] = pat))) then fn := -1;
        end;
      end else fn := -1;
      if fn >= 0 then
      begin
        tp := CxtParams(tm);
        if own >= 0 then
        begin
          items := CtList(CtListLen(tp) + CtListLen(own));
          for i := 0 to CtListLen(tp) - 1 do CtListSet(items, i, CtListAt(tp, i));
          for i := 0 to CtListLen(own) - 1 do CtListSet(items, CtListLen(tp) + i, CtListAt(own, i));
          tp := items;
        end;
        f := CtDecl(cdkFunc, -1, CtDName[tm], CtDTok[fn]);
        CtDScope[f] := CtDScope[tm];
        CtDType[f] := CtTyFunc(ret, pl, CtTFlags[CtDType[fn]], 0, 0);
        CtDInner[f] := CtDInner[fn];
        CtDPattern[f] := tm;
        CtDTParams[f] := tp;
        CtDFlags[f] := cdfGuide or cdfNoLookup;
        w := CtDecl(cdkTemplate, -1, CtDName[tm], CtDTok[fn]);
        CtDScope[w] := CtDScope[tm];
        CtDPattern[w] := f;
        CtDTParams[w] := tp;
        CtDFlags[w] := cdfNoLookup;
        if n >= Length(arr) then SetLength(arr, n * 2 + 8);
        arr[n] := w; Inc(n);
      end;
      d := CtDNextInScope[d];
    end;
  end;
  Result := CtListFrom(arr, n);
  if CxsGuideScanned = start then CxsGuideScanned := CtDN;
  if CxsImpGuideN >= Length(CxsImpGuideTm) then
  begin
    SetLength(CxsImpGuideTm, CxsImpGuideN * 2 + 16);
    SetLength(CxsImpGuideList, CxsImpGuideN * 2 + 16);
  end;
  CxsImpGuideTm[CxsImpGuideN] := tm;
  CxsImpGuideList[CxsImpGuideN] := Result;
  Inc(CxsImpGuideN);
end;

{ t (as written) a class template's name with no arguments? }
function CxsIsCtadPlaceholder(t: Integer): Boolean;
var u, tm: Integer;
begin
  Result := False;
  if t < 0 then Exit;
  u := CtUnqual(t);
  if (u < 0) or (CtTKind[u] <> ctkSpecial) or (CtTList[u] >= 0) then Exit;
  tm := CtTDecl[u];
  Result := (tm >= 0) and (CtDKind[tm] = cdkTemplate) and (CtDPattern[tm] >= 0) and
            ((CtDKind[CtDPattern[tm]] = cdkClass) or (CtDKind[CtDPattern[tm]] = cdkUnion));
end;

{ `std::greater g;`, `std::greater {}`: nothing to deduce from, every
  parameter its default, through the default constructor; -1 when one has none
  bug-cxx17-class-template-arguments-are-not-deduced-from-defaults-alone }
function CxsCtadDefaults(tm: Integer): Integer;
var prm, args, i, k: Integer; sf: Boolean;
begin
  Result := -1;
  prm := CxtParams(tm);
  if CtListLen(prm) < 1 then Exit;
  for i := 0 to CtListLen(prm) - 1 do
    if ((CtDFlags[CtListAt(prm, i)] and cdfPack) = 0) and (CxtTypeDefault(CtListAt(prm, i)) < 0) and
       (CtDBody[CtListAt(prm, i)] < 0) then Exit;
  sf := CxtSubstFailed;
  CxtSubstFailed := False;
  args := CxtCompleteArgs(tm, CtList(0));
  if not CxtSubstFailed and not CxtArgsDependent(args) then
  begin
    k := CxtInstantiateClass(tm, args);
    if k >= 0 then Result := CtTyClass(k);
  end;
  CxtSubstFailed := sf;
end;

{ the class type deduced for placeholder t from argument nodes args
  (analysed here), cv of t kept; -1 when no guide fits }
function CxsCtadType(t, args: Integer): Integer;
var tm, i, cands, nc, pick, r: Integer;
begin
  Result := -1;
  if not CxsIsCtadPlaceholder(t) then Exit;
  tm := CtTDecl[CtUnqual(t)];
  CxsCollectGuides;
  nc := 0;
  for i := 0 to CxsGuideN - 1 do
    if CxsGuideTm[i] = tm then Inc(nc);
  cands := CtList(nc);
  nc := 0;
  for i := 0 to CxsGuideN - 1 do
    if CxsGuideTm[i] = tm then begin CtListSet(cands, nc, CxsGuideOf[i]); Inc(nc); end;
  for i := 0 to CtListLen(args) - 1 do CxsExpr(CtListAt(args, i));
  { the copy deduction candidate `X (X<T>) -> X<T>`: one argument that is
    already a specialization of the template deduces its own type (`Ref r
    = Ref (p, 2)` was Ref<Ref<double>>, through `Ref (const T &)`) }
  if (CtListLen(args) = 1) and (CtNType[CtListAt(args, 0)] >= 0) then
  begin
    r := CxsClassOf(CtUnqual(CtNonRef(CtNType[CtListAt(args, 0)])));
    if (r >= 0) and (CtDPattern[r] = tm) and (CtDTArgs[r] >= 0) then
    begin
      Result := CtTyCv(CtUnqual(CtNonRef(CtNType[CtListAt(args, 0)])), CtTCv[t]);
      Exit;
    end;
  end;
  pick := -1;
  if nc > 0 then pick := CxoResolve(cands, args, -1, -1, -1);
  { no explicit guide fits: the implicit ones, one per constructor
    (`MutableArrayRef (std::begin (x), std::end (x))` through
    MutableArrayRef (T *begin, T *end), which has no guide; `Box (4.25)`
    through `Box (T)`) }
  if pick < 0 then
  begin
    cands := CxsImplicitGuides(tm);
    if CtListLen(cands) > 0 then pick := CxoResolve(cands, args, -1, -1, -1);
  end;
  if (pick < 0) and (CtListLen(args) = 0) then
  begin
    r := CxsCtadDefaults(tm);
    if r >= 0 then Result := CtTyCv(r, CtTCv[t]);
    Exit;
  end;
  if (pick < 0) or (CtDType[pick] < 0) or (CtTKind[CtDType[pick]] <> ctkFunc) then Exit;
  r := CxsResolveT(CtTSub[CtDType[pick]]);
  if (r < 0) or not CxsIsClassT(CtUnqual(r)) then Exit;
  Result := CtTyCv(CtUnqual(r), CtTCv[t]);
end;

{ `std::greater g;` at namespace scope: its type, before it is used }
procedure CxsCtadVar(d: Integer);
var t: Integer;
begin
  if (CtDBody[d] >= 0) or (CtDScope[d] < 0) or not CxsIsCtadPlaceholder(CtDType[d]) or CxsIsTemplated(d) then Exit;
  t := CxsCtadType(CtDType[d], CtList(0));
  if t >= 0 then CtDType[d] := t;
end;

{ does class template tm's pattern have an initializer-list constructor
  (first parameter std::initializer_list<...>)? }
function CxsPatternHasListCtor(tm: Integer): Boolean;
var pat, d, pl, u: Integer;
begin
  Result := True;
  pat := CtDPattern[tm];
  if (pat < 0) or (CtDInner[pat] < 0) then Exit;
  d := CtSFirst[CtDInner[pat]];
  while d >= 0 do
  begin
    if (CtDKind[d] = cdkFunc) and ((CtDFlags[d] and cdfCtor) <> 0) then
    begin
      pl := CxoParams(d);
      if CtListLen(pl) >= 1 then
      begin
        if CxsInitListElem(CtListAt(pl, 0)) >= 0 then Exit;
        u := CtUnqual(CtNonRef(CtListAt(pl, 0)));
        if (u >= 0) and (CtTKind[u] = ctkSpecial) and (CtTDecl[u] >= 0) and
           (CtDName[CtTDecl[u]] = 'initializer_list') then Exit;
      end;
    end
    else if (CtDKind[d] = cdkTemplate) and (CtDPattern[d] >= 0) and (CtDKind[CtDPattern[d]] = cdkFunc) and
            ((CtDFlags[CtDPattern[d]] and cdfCtor) <> 0) then
    begin
      pl := CxoParams(CtDPattern[d]);
      if CtListLen(pl) >= 1 then
      begin
        u := CtUnqual(CtNonRef(CtListAt(pl, 0)));
        if (u >= 0) and (CtTKind[u] = ctkSpecial) and (CtTDecl[u] >= 0) and
           (CtDName[CtTDecl[u]] = 'initializer_list') then Exit;
      end;
    end;
    d := CtDNextInScope[d];
  end;
  Result := False;
end;

{ T {e0, ...} with class template tm's initializer-list constructor
  `T (std::initializer_list<P>, defaulted...)`, P tm's first parameter:
  its implicit guide deduces P from the elements as `auto l = {e0, ...}`
  does (e0's decayed type), the other parameters from their defaults
  (std::vector{1, 2, 3} is vector<int>; std::vector{it, it} is
  vector<iterator>, as the standard has it). -1 when no such constructor,
  or e0 has no type (a nested braced list) }
function CxsCtadFromListCtor(tm, lst: Integer): Integer;
var pat, d, pl, u, prm, e, k, sub: Integer;
begin
  Result := -1;
  pat := CtDPattern[tm];
  if CtNKid[lst] < 0 then begin Result := CxsCtadDefaults(tm); Exit; end;
  if (pat < 0) or (CtDInner[pat] < 0) then Exit;
  prm := CxtParams(tm);
  if CtListLen(prm) < 1 then Exit;
  d := CtSFirst[CtDInner[pat]];
  while d >= 0 do
  begin
    if (CtDKind[d] = cdkFunc) and ((CtDFlags[d] and cdfCtor) <> 0) then
    begin
      pl := CxoParams(d);
      if (CtListLen(pl) >= 1) and (CxoRequired(d) <= 1) then
      begin
        u := CtUnqual(CtNonRef(CtListAt(pl, 0)));
        if (u >= 0) and (CtTKind[u] = ctkSpecial) and (CtTDecl[u] >= 0) and
           (CtDName[CtTDecl[u]] = 'initializer_list') and (CtTList[u] >= 0) and (CtListLen(CtTList[u]) = 1) then
        begin
          k := CtListAt(CtTList[u], 0);
          if CtAKind[k] = 1 then
          begin
            sub := CtUnqual(CtAType[k]);
            if (sub >= 0) and (CtTKind[sub] = ctkTParam) and (CtTDecl[sub] = CtListAt(prm, 0)) then
            begin
              e := CtNKid[lst];
              if CtNKind[e] = cnkInitList then Exit;
              CxsExpr(e);
              CxsDecay(e);
              if CtNType[e] < 0 then Exit;
              k := CxtInstantiateClass(tm, CtListFrom([CtArg(1, CtUnqual(CtNonRef(CtNType[e])), -1, -1, 0)], 1));
              if k >= 0 then Result := CtTyClass(k);
              Exit;
            end;
          end;
        end;
      end;
    end;
    d := CtDNextInScope[d];
  end;
end;

{ is a cast between classes a and b one along their derivation (the same
  class, a base or a derived class), not a conversion }
function CxsCastRelated(a, b: Integer): Boolean;
begin
  Result := (a = b) or CxsDerivesFrom(a, b, 0) or CxsDerivesFrom(b, a, 0);
end;

procedure CxsCast(n: Integer);
var a, t, cls, cl: Integer;
begin
  { T (args) / T {args} with T a class template's bare name: deduce it }
  if (CtNIVal[n] = 5) and CxsIsCtadPlaceholder(CtNType[n]) and
     not ((CtNKid[n] >= 0) and (CtNKind[CtNKid[n]] = cnkInitList)) then
  begin
    if CtNKid[n] >= 0 then cl := CxsKids(n)
    else if CtNA[n] >= 0 then cl := CtListFrom([CtNA[n]], 1)
    else cl := CtList(0);
    t := CxsCtadType(CtNType[n], cl);
    if t >= 0 then CtNType[n] := t;
  end
  { T {args}: [over.match.class.deduct] tries the initializer-list
    constructors first, with the list as one argument. Only the explicit
    guides are known (no implicit ones from the constructors), so a class
    with an initializer-list constructor is left as it was; for the rest
    the elements are the guides' arguments, as for T (args)
    (CxsCtadFromListCtor covers the common initializer-list constructor). std::pair{1,
    2.5} was "a scalar initialised from several values" (llvm
    CommandLineTest's for (auto &[o, w] : {std::pair{"--bar", bar}, ...})) }
  else if (CtNIVal[n] = 5) and CxsIsCtadPlaceholder(CtNType[n]) and (CtNKid[n] >= 0) and
          (CtNKind[CtNKid[n]] = cnkInitList) and (CtNNext[CtNKid[n]] < 0) then
  begin
    if CxsPatternHasListCtor(CtTDecl[CtUnqual(CtNType[n])]) then
    begin
      t := CxsCtadFromListCtor(CtTDecl[CtUnqual(CtNType[n])], CtNKid[n]);
      if t >= 0 then t := CtTyCv(t, CtTCv[CtNType[n]]);
    end
    else t := CxsCtadType(CtNType[n], CxsKids(CtNKid[n]));
    if t >= 0 then CtNType[n] := t;
  end;
  CtNType[n] := CxsResolveT(CtNType[n]);
  a := CtNA[n];
  t := CtNType[n];
  { A {1, 2, 3} with A an array type (`using A = int[]`): a prvalue array,
    its bound completed from the list as a variable's is. It lowers as the
    C compound literal initializer_list's backing array is. fmt's
    FMT_APPLY_VARIADIC, `(void) unused {0, (expr, 0)...}`, was "a scalar
    initialised from several values" }
  if (CtNIVal[n] = 5) and (t >= 0) and ((CtTKind[CtUnqual(t)] = ctkArray) or (CtVecBytes(t) > 0)) and (CtNKid[n] >= 0) and
     (CtNKind[CtNKid[n]] = cnkInitList) and (CtNNext[CtNKid[n]] < 0) then
  begin
    a := CtNKid[n];
    if (CtTKind[CtUnqual(t)] = ctkArray) and (CtTN[CtUnqual(t)] < 0) then
      t := CtTyCv(CtTyArray(CtTSub[CtUnqual(t)], CtKidCount(a)), CtTCv[t]);
    CxsInitListTo(a, t);
    CtNKind[n] := cnkInitList;
    CtNKid[n] := CtNKid[a];
    CtNIVal[n] := CtNIVal[a];
    CtNA[n] := -1;
    CtNType[n] := t;
    CtNCat[n] := ccPrvalue;
    Exit;
  end;
  if (CtNIVal[n] = 5) and CxsIsClassT(CtUnqual(t)) then
  begin
    { T{...}: list-initialisation (an aggregate, or the constructors);
      not T ({...}), one braced argument (CtNOp '(') }
    a := CtNKid[n];
    if (a >= 0) and (CtNKind[a] = cnkInitList) and (CtNNext[a] < 0) and (CtNOp[n] <> '(') then
    begin
      CxsInitListTo(a, t);
      CtNKind[n] := CtNKind[a];
      CtNOp[n] := CtNOp[a];
      CtNKid[n] := CtNKid[a];
      CtNA[n] := -1;
      CtNDecl[n] := CtNDecl[a];
      CtNType[n] := CtNType[a];
      CtNCat[n] := ccPrvalue;
      Exit;
    end;
    { T(args): construction }
    cls := CtTDecl[CtUnqual(t)];
    a := CtNKid[n];
    if a < 0 then a := CtNA[n];
    while a >= 0 do begin CxsExpr(a); a := CtNNext[a]; end;
    if CtNKid[n] >= 0 then a := CxsConstructNode(CtNTok[n], cls, CxsKids(n), True)
    else if CtNA[n] >= 0 then a := CxsConstructNode(CtNTok[n], cls, CtListFrom([CtNA[n]], 1), True)
    else
    begin
      a := CxsConstructNode(CtNTok[n], cls, CtList(0), True);
      { T () with T's implicit default constructor deleted, by a base's
        or a member's ([class.default.ctor]/2): ill-formed, in a SFINAE
        probe a substitution failure. fmt's has_formatter_impl
        (`formatter<U, Char> ().format (...)`) found formatter<std::stack
        <unformattable>> usable: it derives from a disabled formatter }
      if (CtNDecl[a] < 0) and not CxrConstructible(CtUnqual(t), CtList(0), 0) then
      begin
        CxsError(n, 'the default constructor of `' + CtDName[cls] + '` is deleted');
        Exit;
      end;
    end;
    CtNKind[n] := cnkConstruct;
    CtNKid[n] := CtNKid[a];
    CtNA[n] := -1;
    CtNDecl[n] := CtNDecl[a];
    CtNType[n] := CtNType[a];
    CtNCat[n] := ccPrvalue;
    { the construction's own flag: 1 = the implicit move constructor.
      M (std::move (m)) of an aggregate holding a unique_ptr called the
      implicit copy (an undefined unique_ptr copy constructor at load) }
    CtNIVal[n] := CtNIVal[a];
    Exit;
  end;
  if (a < 0) and (CtNIVal[n] = 5) then
  begin
    { a scalar T{x} or T(x) (the operand parsed as an argument) is a cast
      of x; T{} and T() are a value-initialised zero }
    a := CtNKid[n];
    if (a >= 0) and (CtNKind[a] = cnkInitList) then a := CtNKid[a];
    if (a >= 0) and (CtNNext[a] >= 0) then begin CxsError(n, 'a scalar initialised from several values'); Exit; end;
    if (a < 0) and (CtVecBytes(t) > 0) then
    begin
      { V (): every element zero, an empty list }
      CtNKind[n] := cnkInitList;
      CtNKid[n] := -1;
      CtNA[n] := -1;
      CtNType[n] := CtUnqual(t);
      CtNCat[n] := ccPrvalue;
      Exit;
    end;
    if a < 0 then
    begin
      a := CtNode(cnkIntLit, CtNTok[n]);
      CtNIVal[a] := 0;
      CtNType[a] := CtTBuiltin[ctbInt];
    end;
    CtNA[n] := a;
    CtNKid[n] := -1;
  end;
  if a >= 0 then CxsExpr(a);
  { NormalCtor_t (callDefaultCtor<P>): the template-id is its
    specialization (llvm's INITIALIZE_PASS emitted the bare name) }
  if a >= 0 then CxsTemplateIdArg(a);
  if (a >= 0) and CtIsRef(t) then
  begin
    { static_cast<const T (&)[N]> (w) of a class to a reference of a
      non-class type: through its conversion function to that reference
      ([expr.static.cast]/4, `T &r (w);`). The class object itself was
      reinterpreted as the array: std::reference_wrapper's operator T &
      skipped, fmt's unwrap (std::cref (str)) printed junk }
    if (CtNIVal[n] = 1) and CxsIsClassT(CtUnqual(CtNType[a])) and
       (not CxsIsClassT(CtUnqual(CtNonRef(CxsResolveT(t)))) or
        not CxsCastRelated(CtTDecl[CtUnqual(CtNType[a])], CtTDecl[CtUnqual(CtNonRef(CxsResolveT(t)))])) and
       (CxsConvFn(CtTDecl[CtUnqual(CtNType[a])], CxsResolveT(t), 0) >= 0) then
      CxsClassToScalar(a, CxsResolveT(t));
    CxsSetFromDeclared(n, t);
    Exit;
  end;
  { the same class from a glvalue is a construction too, a copy or a
    move: llvm any_cast's `static_cast<T> (std::move (*p))` moved nothing
    and its result aliased the Any's storage (AnyTest.CopiesAndMoves).
    Only a prvalue of the class is the object itself }
  if (a >= 0) and CxsIsClassT(CtUnqual(t)) and
     not (CxsIsClassT(CtUnqual(CtNType[a])) and (CtTDecl[CtUnqual(CtNType[a])] = CtTDecl[CtUnqual(t)]) and
          (CtNCat[a] = ccPrvalue)) then
  begin
    { (T)e and static_cast<T>(e) to a class T from another type: the
      direct-initialization T t(e) ([expr.static.cast]/4). Only T(e) was
      a construction; (sreal)9 / (sreal)10 in predict.cc stayed an int
      handed to sreal::operator/ (a C error, struct from scalar) }
    cls := CtTDecl[CtUnqual(t)];
    a := CxsConstructNode(CtNTok[n], cls, CtListFrom([a], 1), True);
    CtNKind[n] := cnkConstruct;
    CtNKid[n] := CtNKid[a];
    CtNA[n] := -1;
    CtNDecl[n] := CtNDecl[a];
    CtNType[n] := CtNType[a];
    CtNCat[n] := ccPrvalue;
    { the construction's own flag: 1 = the implicit move constructor.
      M (std::move (m)) of an aggregate holding a unique_ptr called the
      implicit copy (an undefined unique_ptr copy constructor at load) }
    CtNIVal[n] := CtNIVal[a];
    Exit;
  end;
  if a >= 0 then
  begin
    CxsDecay(a);
    if CxsIsClassT(CtUnqual(CtNType[a])) and not CxsIsClassT(CtUnqual(t)) and not CxsIsVoid(t) then
      CxsClassToScalar(a, t);
  end;
  CtNType[n] := t;
  CtNCat[n] := ccPrvalue;
end;

{ the i-th non-static data member of class cls, or of its first base that
  has any (a structured binding to an aggregate: pair, to_chars_result) }
function CxsBindingField(cls, i, depth: Integer): Integer;
var d, k, bl, j: Integer;
begin
  Result := -1;
  if (cls < 0) or (depth > 16) then Exit;
  CxsPrepClass(cls);
  k := 0;
  if CtDInner[cls] >= 0 then
  begin
    d := CtSFirst[CtDInner[cls]];
    while d >= 0 do
    begin
      if (CtDKind[d] = cdkField) and ((CtDFlags[d] and (cdfStatic or cdfAnonymous)) = 0) then
      begin
        if k = i then begin Result := d; Exit; end;
        Inc(k);
      end;
      d := CtDNextInScope[d];
    end;
  end;
  if k > 0 then Exit;
  bl := CtDBases[cls];
  for j := 0 to CtListLen(bl) - 1 do
  begin
    Result := CxsBindingField(CxsClassOf(CtUnqual(CtBType[CtListAt(bl, j)])), i, depth + 1);
    if Result >= 0 then Exit;
  end;
end;

{ std::tuple_size<t> is complete, with a `value`: t is tuple-like }
function CxsTupleLike(t: Integer): Boolean;
var ns, tm, x: Integer;
begin
  Result := False;
  ns := CtLookupHere(CtGlobal, 'std');
  if (ns < 0) or (CtDInner[ns] < 0) then Exit;
  tm := CtLookupHere(CtDInner[ns], 'tuple_size');
  while (tm >= 0) and (CtDKind[tm] <> cdkTemplate) do tm := CtDShadow[tm];
  if tm < 0 then Exit;
  x := CxtInstantiateClass(tm, CtListFrom([CtArg(1, t, -1, -1, 0)], 1));
  if (x < 0) or (CtDInner[x] < 0) then Exit;
  CxsPrepClass(x);
  Result := CpLookupIn(CtDInner[x], 'value') >= 0;
end;

procedure CxsMember(n: Integer);
var a, t, cls, d, d0, c, m, depth, q, qt, iq, fs, fm: Integer; name: AnsiString;
begin
  a := CtNA[n];
  CxsExpr(a);
  t := CtNType[a];
  if Copy(CtNStr[n], 1, 3) = '#sb' then
  begin
    { a structured binding's i-th element (CpParseSimpleDecl): the i-th data
      member. Tuple-like types other than such classes (std::tuple) and
      arrays are not done. }
    cls := CxsClassOf(CtUnqual(CtNonRef(t)));
    m := 0;
    for c := 4 to Length(CtNStr[n]) do m := m * 10 + Ord(CtNStr[n][c]) - Ord('0');
    { a tuple-like type ([dcl.struct.bind]/4: std::tuple_size<E> is
      complete): the element is get<i> (e), a member get when E has one, or
      found by argument-dependent lookup. std::tuple's elements are in
      _Tuple_impl's bases, so the data-member walk below found none (LLVM's
      zip, `for (auto [x, y] : zip (a, b))`) }
    if (cls >= 0) and CxsTupleLike(CtUnqual(CtNonRef(t))) then
    begin
      q := CtNode(cnkIntLit, CtNTok[n]);
      CtNIVal[q] := m;
      CtNType[q] := CtTBuiltin[ctbULong];
      CxsExpr(q);
      CxsPrepClass(cls);
      d0 := -1;
      if CtDInner[cls] >= 0 then d0 := CpLookupIn(CtDInner[cls], 'get');
      if (d0 >= 0) and (CtDKind[d0] = cdkTemplate) then
      begin
        c := CtNode(cnkMember, CtNTok[n]);
        CtNA[c] := a;
        CtNStr[c] := 'get';
      end else begin
        { found by argument-dependent lookup alone, as range-for's begin }
        c := CtNode(cnkName, CtNTok[n]);
        CtNStr[c] := 'get';
        CtNIVal[c] := 3;
        a := -1;
      end;
      CtNTArgs[c] := CtListFrom([CtArg(2, -1, q, -1, m)], 1);
      { n becomes the call: its parent (the binding's initializer) keeps it }
      CtNKind[n] := cnkCall;
      CtNStr[n] := '';
      CtNIVal[n] := 0;
      CtNKid[n] := -1;
      if a < 0 then begin
        CtNKid[n] := CtNA[n];
        CtNNext[CtNA[n]] := -1;
      end;
      CtNA[n] := c;
      CxsCall(n);   { n is marked done already: CxsExpr would skip it }
      Exit;
    end;
    d := -1;
    if cls >= 0 then d := CxsBindingField(cls, m, 0);
    if d < 0 then begin CxsError(n, 'a structured binding of this type is not supported'); Exit; end;
    CtNStr[n] := CtDName[d];
  end;
  if CtNIVal[n] = 1 then
  begin
    { x->m on a class: (x.operator->())->m, applied again while the result
      is still a class ([over.ref]; unique_ptr, __allocated_obj) }
    depth := 0;
    while CxsIsClassT(CtUnqual(CtNType[a])) and (depth < 16) do
    begin
      Inc(depth);
      cls := CxsClassOf(CtUnqual(CtNType[a]));
      CxsPrepClass(cls);
      d := CpLookupIn(CtDInner[cls], 'operator->');
      if d < 0 then begin CxsError(n, '`->` on a class without operator->'); Exit; end;
      d := CxsResolveOrDie(n, CxsOverloadSet(d), CtList(0), a, -1, 'operator->');
      if d < 0 then Exit;   { a failed SFINAE probe }
      CxsMarkUsed(d);
      c := CtNode(cnkCall, CtNTok[n]);
      m := CtNode(cnkMember, CtNTok[n]);
      CxsSetDone(m);
      CxsMakeMember(m, a, d);
      CtNA[c] := m;
      CtNKid[c] := -1;
      CtNDecl[c] := d;
      CxsSetDone(c);
      CxsSetFromDeclared(c, CxsCallRet(d));
      CxsCallArgs(c, d, 0);
      a := c;
      CtNA[n] := a;
    end;
    CxsDecay(a);
    t := CtUnqual(CtNType[a]);
    if not CxsIsPtr(t) then begin CxsError(n, '`->` on a non-pointer'); Exit; end;
    { p->m is (*p).m }
    CxsWrap(a, cnkUnary);
    CtNOp[a] := '*';
    CtNType[a] := CtTSub[t];
    CtNCat[a] := ccLvalue;
    t := CtTSub[t];
    CtNIVal[n] := 0;
  end;
  cls := CxsClassOf(CtUnqual(t));
  { a member's type not resolved yet (an instance's data member whose
    substituted type is still the template-id: fmt scan.h's range_, named
    in a decltype of the instance's member signature while it is cloned) }
  if (cls < 0) and (CxsClassOf(CtUnqual(CxsResolveTQuiet(t))) >= 0) then
  begin
    t := CxsResolveTQuiet(t);
    if CtNA[n] >= 0 then CtNType[CtNA[n]] := CxsResolveTQuiet(CtNType[CtNA[n]]);
    cls := CxsClassOf(CtUnqual(t));
  end;
  { a destructor name: ~T for the class T denotes ([class.dtor]), its own
    destructor when declared; otherwise (a scalar, an implicit destructor)
    a pseudo-destructor call, of type void() (`((T *)0)->~T()` in
    __do_is_destructible_impl's test) }
  if Copy(CtNStr[n], 1, 1) = '~' then begin
    d := -1;
    if cls >= 0 then begin
      CxsPrepClass(cls);
      d := CpLookupIn(CtDInner[cls], '~' + CtDName[cls]);
    end;
    { in an unevaluated operand only the type matters: void() }
    if (d >= 0) and (CxsUneval = 0) then CtNStr[n] := '~' + CtDName[cls]
    else begin
      CtNDecl[n] := -1;
      CtNType[n] := CtTyFunc(CtTBuiltin[ctbVoid], -1, 0, 0, 0);
      CtNCat[n] := ccLvalue;
      Exit;
    end;
  end;
  if cls < 0 then begin CxsError(n, 'member access on a non-class (' + CtTypeStr(t) + ')'); Exit; end;
  name := CtNStr[n];
  CxsPrepClass(cls);
  { a qualifier that is a specialization (`this->B<T>::operator= (r)`,
    __shared_ptr's move assignment from shared_ptr's; `e.B<int>::f ()`):
    its instance's member, as CxsName finds it. Dropped, the name was
    looked up in the object's class: the derived operator= called itself }
  q := CtNQual[n];
  if (q = -2) and (CtNType2[n] >= 0) then
  begin
    qt := CxsResolveT(CtNType2[n]);
    if (qt >= 0) and (CtTKind[qt] = ctkClass) and (CtDInner[CtTDecl[qt]] >= 0) then
      q := CtDInner[CtTDecl[qt]];
  end
  else if (q >= 0) and (CtNType2[n] >= 0) then
  begin
    qt := CxsResolveT(CtNType2[n]);
    if (qt >= 0) and (CtTKind[qt] = ctkClass) and (CtDInner[CtTDecl[qt]] >= 0) then
    begin
      iq := CxsInstanceScope(q, CtTDecl[qt]);
      if iq >= 0 then q := iq else q := CtDInner[CtTDecl[qt]];
    end;
  end;
  if q >= 0 then
  begin
    CtNQual[n] := q;
    if (CtSKind[q] = cskClass) and (CtSOwner[q] >= 0) then CxsPrepClass(CtSOwner[q]);
    d := CpLookupIn(q, name);
  end
  else d := CpLookupIn(CtDInner[cls], name);
  { a qualifier naming a base class template by its own name (its injected
    class name): that base instance of the object's class. clang CIndex's
    `EnqueueVisitor (...).ConstStmtVisitor::Visit (S)`, Visit declared in
    ConstStmtVisitor<EnqueueVisitor, void>'s base: looked up in the
    pattern, it was "no member" }
  if (q >= 0) and (CtSKind[q] = cskClass) and (CtSOwner[q] >= 0) and (CtSOwner[q] <> cls) and
     (CtDTArgs[CtSOwner[q]] < 0) then
  begin
    iq := CxsBaseNamedScope(cls, CtDName[CtSOwner[q]], CtSOwner[q], 0);
    if (iq >= 0) and (iq <> q) then
    begin
      q := iq;
      CtNQual[n] := q;
      if CtSOwner[q] >= 0 then CxsPrepClass(CtSOwner[q]);
      d := CpLookupIn(q, name);
    end;
  end;
  if d < 0 then begin CxsError(n, '`' + CtDName[cls] + '` has no member `' + name + '`'); Exit; end;
  { a type found where a data member of the same name is declared in the
    same class: the member hides it ([class.member.lookup]; llvm
    IHexRecord's `uint16_t Type;` and later `enum Type`: `Rec.Type` was
    "not a data member") }
  if CtDKind[d] in [cdkEnum, cdkClass, cdkUnion, cdkTypedef] then begin
    if q >= 0 then fs := q else fs := CtDInner[cls];
    if fs >= 0 then begin
      fm := CtSFirst[fs];
      while fm >= 0 do begin
        if ((CtDKind[fm] = cdkField) or (CtDKind[fm] = cdkVar)) and (CtDName[fm] = name) then begin d := fm; Break; end;
        fm := CtDNextInScope[fm];
      end;
    end;
  end;
  d0 := d;
  d := CxsTarget(d);
  if CxsIsFuncLike(d) then
  begin
    CtNDecl[n] := d;
    CtNList[n] := CxsOverloadSet(d0);
    if CtDKind[d] = cdkFunc then CtNType[n] := CtDType[d];
    CtNCat[n] := ccLvalue;
    Exit;
  end;
  if (CtDKind[d] = cdkVar) or (CtDKind[d] = cdkEnumerator) then
  begin
    { a static member through an object: the object is evaluated, the member named }
    { an enumerator's values are computed as for its name: `t.K` alone,
      K never named otherwise, read an unset 0 (emit falls back to
      CtDIVal when the object is no constant) }
    if CtDKind[d] = cdkEnumerator then CxsEnumValues(CtDTarget[d]);
    { `static constexpr auto` named through an object before sema reached
      it: deduced now, as a qualified name does (llvm CoverageMappingTest's
      `TheBuilder.NumTestVectors < TheBuilder.HardMaxTVs`: int < auto) }
    if CtDKind[d] = cdkVar then CxsDeduceAutoOnUse(d);
    CtNDecl[n] := d;
    CxsMarkUsed(d);
    CtNType[n] := CtNonRef(CtDType[d]);
    if (CtDKind[d] = cdkEnumerator) and (CtNType[n] < 0) then CtNType[n] := CtTBuiltin[ctbInt];
    if CtDKind[d] = cdkVar then CtNCat[n] := ccLvalue else CtNCat[n] := ccPrvalue;
    Exit;
  end;
  if CtDKind[d] <> cdkField then begin CxsError(n, '`' + name + '` is not a data member'); Exit; end;
  CxsMakeMember(n, a, d);
end;

{ T{...} / a braced list used as a value of class or scalar type t }
{ a member an aggregate's braced list initializes: a data member, not an
  unnamed bit-field }
function CxsIsAggMember(f: Integer): Boolean;
begin
  Result := (CtDKind[f] = cdkField) and ((CtDFlags[f] and cdfAnonymous) = 0);
end;

{ how many scalars an aggregate takes with every brace elided: an array's
  length times its element's, a class without constructors (and bases) the
  sum over its fields, anything else 1 }
function CxsAggLeaves(t: Integer; depth: Integer): Integer;
var cls, f, i: Integer;
begin
  Result := 1;
  t := CtUnqual(t);
  if (t < 0) or (depth > 16) then Exit;
  if (CtTKind[t] = ctkArray) and (CtTN[t] > 0) then
    Result := CtTN[t] * CxsAggLeaves(CtTSub[t], depth + 1)
  else
  begin
    cls := CxsClassOf(t);
    if (cls < 0) or CxsHasUserCtor(cls) or (CtDInner[cls] < 0) or
       (CtDKind[cls] = cdkUnion) then Exit;
    Result := 0;
    { the bases' leaves first: an aggregate's bases are its first elements
      (`D d{1, 2}` elides B's braces around the 1) }
    for i := 0 to CtListLen(CtDBases[cls]) - 1 do
      Result := Result + CxsAggLeaves(CxsResolveT(CtBType[CtListAt(CtDBases[cls], i)]), depth + 1);
    f := CtSFirst[CtDInner[cls]];
    while f >= 0 do
    begin
      if CxsIsAggMember(f) then Result := Result + CxsAggLeaves(CtDType[f], depth + 1);
      f := CtDNextInScope[f];
    end;
    if Result < 1 then Result := 1;
  end;
end;

{ brace elision ([dcl.init.aggr]/16): element k of list n (after prev)
  initializes an aggregate of type et without braces of its own, so it and
  the elements after it, as many as et takes, become et's braced list.
  Returns the element now standing at k's place. }
{ is t (an array type) an array of a character type, one a string
  literal initializes itself ([dcl.init.string]) }
function CxsIsCharArray(t: Integer): Boolean;
var e: Integer;
begin
  Result := False;
  t := CtUnqual(t);
  if (t < 0) or (CtTKind[t] <> ctkArray) then Exit;
  e := CtUnqual(CtTSub[t]);
  Result := (e >= 0) and (CtTKind[e] = ctkBuiltin) and
            (CtTB[e] in [ctbChar, ctbSChar, ctbUChar, ctbWChar, ctbChar16, ctbChar32, ctbChar8]);
end;

{ element k of list n (after prev) is `{"lit"}` for a char array et: the
  braces are optional ([dcl.init.string]), so the literal takes k's place
  in the chain. Returns the element now at k's place. }
function CxsUnbraceStr(n, prev, k, et: Integer): Integer;
var s: Integer;
begin
  Result := k;
  if (k < 0) or (CtNKind[k] <> cnkInitList) then Exit;
  s := CtNKid[k];
  if (s < 0) or (CtNNext[s] >= 0) or (CtNKind[s] <> cnkStrLit) or not CxsIsCharArray(et) then Exit;
  CtNNext[s] := CtNNext[k];
  if prev < 0 then CtNKid[n] := s else CtNNext[prev] := s;
  Result := s;
end;

{ element k is `T {...}` already analysed (CxsCast makes an aggregate's T
  {...} an init list typed T) and T is a class other than et: a value to
  convert to et, not braces around et's own initializer. fmt's
  format_tuple_element {0, ctx, string_literal<Char, ':', ' '>{}} took the
  empty string_literal {} as `{}` for the string_view member, and std::map
  printed {"a"1} }
function CxsTypedListValue(k, et: Integer): Boolean;
begin
  Result := (k >= 0) and (CtNKind[k] = cnkInitList) and (CtNType[k] >= 0) and
            CxsIsClassT(CtUnqual(CtNType[k])) and (CtUnqual(CtNType[k]) <> CtUnqual(et));
end;

function CxsElide(n, prev, k, et: Integer): Integer;
var il, last, cnt, want, kt: Integer;
begin
  Result := k;
  { a braced list is braces of its own; `T {...}` of an aggregate T (an
    init list sema typed T) is a value, as an element of an array member:
    clang Builtins.h's MakeInfos<N> ({Builtin::Info{...}, ...}) into a
    std::array<Info, N>, `A a = {I{1, 2}, I{3, 4}}` with I e[2]:
    "no conversion from I" to I[2] }
  if (CtNKind[k] = cnkInitList) and not ((CtNType[k] >= 0) and CxsIsClassT(CtUnqual(CtNType[k]))) then Exit;
  et := CtUnqual(et);
  kt := CtUnqual(CtNType[k]);
  if CtTKind[et] = ctkArray then
  begin
    { a string literal initializes a char array itself; for an array of
      pointers it is one element (std::array<const char *, 3>{"[]", "<>",
      "()"}, llvm FormatProviders.h: "too many initializers") }
    if ((CtNKind[k] = cnkStrLit) and CxsIsCharArray(et)) or
       ((CtNKind[k] <> cnkStrLit) and (CtTKind[kt] = ctkArray)) or (CtTN[et] <= 0) then Exit;
  end
  { (one leaf too, from a scalar: `ArrS<OA> {{5}}`, OA { int pid; } as x[0]
    with x an OA[1]; no conversion takes int to an aggregate, so its braces
    are elided. "no constructor of `OA` takes int", and libstdc++'s
    variant narrowing probe _Arr<_Ti>{{declval<_Tp> ()}} ruled OA out) }
  else if (CxsClassOf(et) < 0) or (kt = et) or
          ((CxsAggLeaves(et, 0) <= 1) and ((kt < 0) or (CxsClassOf(kt) >= 0))) or
          CxsHasUserCtor(CxsClassOf(et)) or (CxsIsClassT(kt) and CxsDerivesFrom(CtTDecl[kt], CxsClassOf(et), 0)) then
    Exit;
  want := CxsAggLeaves(et, 0);
  { elements of the array's own class type: one each }
  if (CtTKind[et] = ctkArray) and (kt >= 0) and (kt = CtUnqual(CtTSub[et])) then want := CtTN[et];
  il := CtNode(cnkInitList, CtNTok[k]);
  CtNKid[il] := k;
  last := k;
  cnt := 1;
  while (cnt < want) and (CtNNext[last] >= 0) do begin last := CtNNext[last]; Inc(cnt); end;
  CtNNext[il] := CtNNext[last];
  CtNNext[last] := -1;
  if prev < 0 then CtNKid[n] := il else CtNNext[prev] := il;
  Result := il;
end;

{ field f's default member initializer, analysed (a class template
  instance's from its pattern's), or -1 }
function CxsFieldInit(f: Integer): Integer;
var saveScope, saveFn, saveThis, saveCv, sBase, sProbe: Integer; sPF, sSF: Boolean;
begin
  Result := -1;
  if (CtDBody[f] < 0) and (CtDPattern[f] >= 0) and (CtDKind[CtDPattern[f]] = cdkField) and
     (CtDBody[CtDPattern[f]] >= 0) then
    CxtInstantiateFunc(f);
  if CtDBody[f] < 0 then Exit;
  if not CxsIsDone(CtDBody[f]) then
  begin
    saveScope := CxsScope; saveFn := CxsFn; saveThis := CxsThisCls; saveCv := CxsThisCv;
    CxsScope := CtDScope[f];
    { a non-static member's initializer runs in a constructor: `this` is
      its class's, wherever it is analysed first (hashtable's
      _M_buckets = &_M_single_bucket, met first outside a constructor) }
    if (CtDFlags[f] and cdfStatic) = 0 then
    begin
      CxsThisCls := CxsMemberScopeClass(f);
      CxsThisCv := 0;
    end;
    sBase := CxsHoldBase; CxsHoldBase := CxsHoldN;
    { analysed once and for good, so not as part of a probe: met first
      in one (variant's converting-constructor decltype over an aggregate
      `S {...}`), whose failure elsewhere left every name in it unbound
      (llvm HLSLRootSignatureDumpTest, StaticSampler's initializers) }
    sProbe := CxtProbe; sPF := CxtProbeFailed; sSF := CxtSubstFailed;
    CxtProbe := 0; CxtProbeFailed := False; CxtSubstFailed := False;
    CtDBody[f] := CxsInit(f, 1, CtDBody[f], CtDTok[f]);
    CxtProbe := sProbe; CxtProbeFailed := sPF; CxtSubstFailed := sSF;
    CxsHoldBase := sBase;
    CxsScope := saveScope; CxsFn := saveFn; CxsThisCls := saveThis; CxsThisCv := saveCv;
  end;
  Result := CtDBody[f];
end;

{ E when t is std::initializer_list<E> (a reference to one too), else -1 }
function CxsInitListElem(t: Integer): Integer;
var c, a: Integer;
begin
  Result := -1;
  if t < 0 then Exit;
  c := CxsClassOf(CtUnqual(CtNonRef(t)));
  if (c < 0) or (CtDName[c] <> 'initializer_list') or (CtDTArgs[c] < 0) or
     (CtListLen(CtDTArgs[c]) <> 1) then Exit;
  a := CtListAt(CtDTArgs[c], 0);
  if CtAKind[a] <> 1 then Exit;
  Result := CtAType[a];
end;

{ the initializer_list<E> parameter type of cls's initializer-list
  constructor (first parameter initializer_list<E>, the rest defaulted), or
  -1 }
{ does cls have a default constructor (one callable with no argument)? }
function CxsHasDefaultCtor(cls: Integer): Boolean;
var d: Integer;
begin
  Result := True;
  if (cls < 0) or (CtDInner[cls] < 0) or not CxsHasUserCtor(cls) then Exit;
  d := CtSFirst[CtDInner[cls]];
  while d >= 0 do
  begin
    if (CtDKind[d] = cdkFunc) and ((CtDFlags[d] and cdfCtor) <> 0) and (CxoRequired(d) = 0) then Exit;
    d := CtDNextInScope[d];
  end;
  Result := False;
end;

function CxsListCtor(cls: Integer): Integer;
var d, pl, l, i: Integer;
begin
  Result := -1;
  if CtDInner[cls] < 0 then Exit;
  CxsPrepClass(cls);
  d := CtSFirst[CtDInner[cls]];
  while d >= 0 do
  begin
    if (CtDKind[d] = cdkFunc) and ((CtDFlags[d] and cdfCtor) <> 0) then
    begin
      pl := CxoParams(d);
      if (CtListLen(pl) >= 1) and (CxoRequired(d) <= 1) and
         (CxsInitListElem(CtListAt(pl, 0)) >= 0) then
      begin
        Result := CtUnqual(CtNonRef(CtListAt(pl, 0)));
        Exit;
      end;
    end;
    d := CtDNextInScope[d];
  end;
  { an inherited one (`using std::vector<int>::vector;`: `{ 4, 5 }` is
    two elements, not vector (4, 5)) }
  l := CxsInheritedCtors(cls);
  for i := 0 to CtListLen(l) - 1 do
  begin
    d := CtListAt(l, i);
    if (CtDKind[d] <> cdkFunc) or ((CtDFlags[d] and cdfCtor) = 0) then Continue;
    pl := CxoParams(d);
    if (CtListLen(pl) >= 1) and (CxoRequired(d) <= 1) and
       (CxsInitListElem(CtListAt(pl, 0)) >= 0) then
    begin
      Result := CtUnqual(CtNonRef(CtListAt(pl, 0)));
      Exit;
    end;
  end;
end;

{ the initializer_list<E> parameter type of the initializer-list
  constructor of cls that braced list n converts to best, -1 when none
  is viable. With one, CxsListCtor's. llvm Orc SymbolLookupSet has
  initializer_list<pair<SymbolStringPtr, SymbolLookupFlags>> and
  initializer_list<SymbolStringPtr> (a defaulted Flags after it):
  `SymbolLookupSet SLS{A, B}` is the second, and only the first was
  tried }
function CxsListCtorFor(cls, n: Integer): Integer;
var d, pl, l, i, pt: Integer; s, bs: TCxoIcs;
  procedure TryCtor(c: Integer);
  begin
    if (CtDKind[c] <> cdkFunc) or ((CtDFlags[c] and cdfCtor) = 0) then Exit;
    pl := CxoParams(c);
    if (CtListLen(pl) < 1) or (CxoRequired(c) > 1) or (CxsInitListElem(CtListAt(pl, 0)) < 0) then Exit;
    pt := CtUnqual(CtNonRef(CtListAt(pl, 0)));
    if not CxoListIcs(n, pt, s) then Exit;
    if (Result < 0) or (CxoBetterIcs(s, bs) > 0) then begin Result := pt; bs := s; end;
  end;
begin
  Result := CxsListCtor(cls);
  if Result < 0 then Exit;
  Result := -1;
  d := CtSFirst[CtDInner[cls]];
  while d >= 0 do begin TryCtor(d); d := CtDNextInScope[d]; end;
  l := CxsInheritedCtors(cls);
  for i := 0 to CtListLen(l) - 1 do TryCtor(CtListAt(l, i));
end;

{ braced list n as a std::initializer_list<E> prvalue of type t
  ([dcl.init.list]/5): a backing array of the converted elements, and
  { pointer to it, count } in the order libstdc++ declares the members
  (_M_array, _M_len). The array is a C compound literal, alive to the end
  of the enclosing block. }
procedure CxsMakeInitList(n, t: Integer);
var e, k, cnt, arr, ptr, len, prev, inner: Integer;
begin
  t := CtUnqual(CtNonRef(t));
  e := CxsInitListElem(t);
  { E as the instance class: std::initializer_list<std::string>'s argument
    is the template-id basic_string<char>, and the backing array was
    emitted as int [n] (std::vector<std::string> v { "x", "hello" }:
    std::bad_alloc) }
  if e >= 0 then e := CxsResolveT(e);
  CxsPrepClass(CxsClassOf(t));
  cnt := 0;
  prev := -1;
  k := CtNKid[n];
  while k >= 0 do
  begin
    { a braced element of a scalar E ({{7}}, {{}}): the value it holds, or
      E's zero ([dcl.init.list]/3.11, 3.12). The braces went into the C
      backing array as (int [1]){{7}}, which pxx's C stage rejects }
    if (CtNKind[k] = cnkInitList) and (e >= 0) and
       (CtTKind[CtUnqual(e)] in [ctkBuiltin, ctkPtr, ctkEnum]) and
       ((CtNKid[k] < 0) or ((CtNNext[CtNKid[k]] < 0) and (CtNKind[CtNKid[k]] <> cnkInitList))) then
    begin
      inner := CtNKid[k];
      if inner < 0 then
      begin
        inner := CtNode(cnkIntLit, CtNTok[k]);
        CtNIVal[inner] := 0;
        CtNType[inner] := CtTBuiltin[ctbInt];
        CtNCat[inner] := ccPrvalue;
        CxsSetDone(inner);
      end
      else CxsExpr(inner);
      CxsConvert(inner, CtUnqual(e));
      CtNNext[inner] := CtNNext[k];
      if prev < 0 then CtNKid[n] := inner else CtNNext[prev] := inner;
      k := inner;
    end
    else if CtNKind[k] = cnkInitList then CxsInitListTo(k, e)
    else
    begin
      CxsExpr(k);
      CxsConvert(k, CtUnqual(e));
    end;
    Inc(cnt);
    prev := k;
    k := CtNNext[k];
  end;
  ptr := -1;
  if cnt > 0 then
  begin
    arr := CtNode(cnkInitList, CtNTok[n]);
    CxsSetDone(arr);
    CtNKid[arr] := CtNKid[n];
    CtNType[arr] := CtTyArray(CtUnqual(e), cnt);
    CtNCat[arr] := ccPrvalue;
    if CxsListStatic then CtNStr[arr] := 'static'
    { a backing array that ends with the full-expression: its elements are
      destroyed there (CxgTempListArray). Not one an initializer_list
      variable keeps (`auto l = { ... }`, `std::initializer_list<A> l =
      ...`) nor a range-for's range (CxsListKeep): those live as long as
      the variable or the loop ('ilv') }
    else if not CxsListKeep and
            ((CxsListVar < 0) or
             ((CtUnqual(CtNonRef(CxsResolveT(CtDType[CxsListVar]))) <> t) and
              not CtIsDependent(CtDType[CxsListVar]) and (CtTKind[CtUnqual(CtDType[CxsListVar])] <> ctkAuto))) then
      CtNStr[arr] := 'ila'
    else
      { kept by the variable or the loop: destroyed with the block
        (CxgKeptListArray) }
      CtNStr[arr] := 'ilv';
    ptr := CtNode(cnkCast, CtNTok[n]);
    CxsSetDone(ptr);
    CtNIVal[ptr] := cxcImplicit;
    CtNA[ptr] := arr;
  end
  else
  begin
    ptr := CtNode(cnkIntLit, CtNTok[n]);
    CxsSetDone(ptr);
    CtNIVal[ptr] := 0;
  end;
  CtNType[ptr] := CtTyPtr(CtTyCv(CtUnqual(e), CtCvConst));
  CtNCat[ptr] := ccPrvalue;
  len := CtNode(cnkIntLit, CtNTok[n]);
  CxsSetDone(len);
  CtNIVal[len] := cnt;
  CtNType[len] := CtTBuiltin[ctbULong];
  CtNCat[len] := ccPrvalue;
  CtNNext[ptr] := len;
  CtNKind[n] := cnkInitList;
  CtNKid[n] := ptr;
  CtNType[n] := t;
  CtNCat[n] := ccPrvalue;
  CxsSetDone(n);
end;

{ construct cls from braced list n through its initializer-list constructor
  (lc = that constructor's parameter type): the construct node }
function CxsListConstruct(n, cls, lc: Integer): Integer;
var il: Integer;
begin
  il := CtNode(cnkInitList, CtNTok[n]);
  CtNKid[il] := CtNKid[n];
  CxsMakeInitList(il, lc);
  Result := CxsConstructNode(CtNTok[n], cls, CtListFrom([il], 1), True);
end;

{ [dcl.init.list]/7: is converting n to t inside braces a narrowing
  conversion? Floating to integer always is. Integer (or unscoped
  enumeration) to floating is, unless n is a constant. Integer to an integer
  that cannot hold every value of the source is, unless n is a constant
  that fits. Floating to a smaller floating type is not checked (telling a
  constant needs floating constant evaluation). std::variant's
  _Build_FUN relies on it: _Arr<int>{{double}} must fail, so a double
  chooses the double alternative. Checked in SFINAE probes only, for
  now: outside them a constant the evaluator cannot fold (but g++ can)
  would be a false error, where it was accepted before. }
function CxsNarrowing(n, t: Integer): Boolean;
var s, d, sb, db: Integer; ss, ds: Boolean; v: Int64;
begin
  Result := False;
  if (n < 0) or (CtNType[n] < 0) or (t < 0) then Exit;
  s := CtUnqual(CtNonRef(CtNType[n]));
  d := CtUnqual(CtNonRef(t));
  if (CtTKind[s] = ctkEnum) and ((CtDFlags[CtTDecl[s]] and cdfScopedEnum) <> 0) then Exit;
  if CtIsFloating(s) then begin
    Result := CtIsIntegral(d);
    Exit;
  end;
  if not (CtIsIntegral(s) or (CtTKind[s] = ctkEnum)) then Exit;
  if CtIsFloating(d) then begin
    Result := not CxeEval(n, v);
    Exit;
  end;
  if not CtIsIntegral(d) then Exit;
  if not CxeIntInfo(s, sb, ss) or not CxeIntInfo(d, db, ds) then Exit;
  { every source value fits: a wider (or as wide, same signedness) type }
  if (ss = ds) and (db >= sb) then Exit;
  if (not ss) and ds and (db > sb) then Exit;
  if CxeEval(n, v) then begin
    if ds then begin
      if db >= 64 then Exit;
      if (v >= -(Int64(1) shl (db - 1))) and (v < (Int64(1) shl (db - 1))) then Exit;
    end else begin
      if v < 0 then begin Result := True; Exit; end;
      if db >= 64 then Exit;
      if v < (Int64(1) shl db) then Exit;
    end;
  end;
  Result := True;
end;

{ field f's default member initializer as a list element, or an empty list }
function CxsSkippedElem(n, f: Integer): Integer;
var e: Integer;
begin
  e := CxsFieldInit(f);
  if e < 0 then begin Result := CtNode(cnkInitList, CtNTok[n]); Exit; end;
  { its own paren node: the initializer is shared }
  Result := CtNode(cnkComma, CtNTok[n]);
  CxsSetDone(Result);
  CtNIVal[Result] := 1;
  CtNStr[Result] := 'dmi';   { its `this` is the object the list makes }
  CtNA[Result] := -1;
  CtNB[Result] := e;
  CtNType[Result] := CtNType[e];
  CtNCat[Result] := ccPrvalue;
end;

{ braced list n with designators (CtNOp `.a.c`) for aggregate cls: made the
  plain list with an element for every member up to the last one named; of
  a union, the member named is kept in CtNDecl (CxsUnionPick). A name in an
  anonymous union or struct goes into a list for that member }
procedure CxsDesignate(n, cls: Integer);
var names, nm: AnsiString; k, nk, prev, f, il, ilast, p: Integer;

  function InField(g: Integer; const s: AnsiString): Boolean;
  var c, d: Integer;
  begin
    Result := CtDName[g] = s;
    if Result then Exit;
    c := CxsClassOf(CtUnqual(CtDType[g]));
    if (c < 0) or (CpAnonMemberField(c) <> g) or (CtDInner[c] < 0) then Exit;
    d := CtLookupHere(CtDInner[c], s);
    while (d >= 0) and (CtDKind[d] <> cdkField) do d := CtDShadow[d];
    Result := (d >= 0) or (CxsAnonFieldIn(CtDInner[c], s, 0) >= 0);
  end;

  procedure Put(e: Integer);
  begin
    if prev < 0 then CtNKid[n] := e else CtNNext[prev] := e;
    CtNNext[e] := -1;
    prev := e;
  end;

begin
  names := CtNOp[n];
  CtNOp[n] := '';
  if (CtListLen(CtDBases[cls]) > 0) or CxsHasUserCtor(cls) then
  begin
    CxsError(n, 'a designated initializer for a class with bases or constructors');
    Exit;
  end;
  k := CtNKid[n];
  CtNKid[n] := -1;
  prev := -1;
  il := -1;
  ilast := -1;
  f := CtSFirst[CtDInner[cls]];
  while (k >= 0) and (names <> '') do
  begin
    Delete(names, 1, 1);
    p := Pos('.', names);
    if p = 0 then p := Length(names) + 1;
    nm := Copy(names, 1, p - 1);
    Delete(names, 1, p - 1);
    nk := CtNNext[k];
    CtNNext[k] := -1;
    if (il >= 0) and InField(CtNDecl[il], nm) then
    begin
      { another member of the same anonymous struct }
      CtNOp[il] := CtNOp[il] + '.' + nm;
      CtNNext[ilast] := k;
      ilast := k;
      k := nk;
      Continue;
    end;
    il := -1;
    while f >= 0 do
    begin
      if CxsIsAggMember(f) then
      begin
        if InField(f, nm) then Break;
        if CtDKind[cls] <> cdkUnion then Put(CxsSkippedElem(n, f));
      end;
      f := CtDNextInScope[f];
    end;
    if f < 0 then
    begin
      CxsError(n, 'no member `' + nm + '` here for its designated initializer');
      Exit;
    end;
    if CtDKind[cls] = cdkUnion then
    begin
      if prev >= 0 then begin CxsError(n, 'too many initializers'); Exit; end;
      CtNDecl[n] := f;
    end;
    if CtDName[f] = nm then Put(k)
    else begin
      il := CtNode(cnkInitList, CtNTok[k]);
      CtNOp[il] := '.' + nm;
      CtNDecl[il] := f;
      CtNKid[il] := k;
      ilast := k;
      Put(il);
    end;
    f := CtDNextInScope[f];
    k := nk;
  end;
end;

{ gcc's `_Complex T` (unqualified t) }
function CxsIsComplexT(t: Integer): Boolean;
begin
  Result := (t >= 0) and (CtTKind[t] = ctkTrait) and (CtTName[t] = '_Complex') and (CtListLen(CtTList[t]) = 1);
end;

procedure CxsInitListTo(n, t: Integer);
var k, cls, f, prev, ft, g, last, bl, bi, bt, a: Integer;
    lics: TCxoIcs;
begin
  t := CtUnqual(t);
  cls := CxsClassOf(t);
  k := CtNKid[n];
  while k >= 0 do
  begin
    if CtNKind[k] <> cnkInitList then CxsExpr(k);
    k := CtNNext[k];
  end;
  if (CtNOp[n] <> '') and (CtNOp[n][1] = '.') then
  begin
    if (cls < 0) or (CtDInner[cls] < 0) then begin CxsError(n, 'a designated initializer for a non-class type'); Exit; end;
    CxsDesignate(n, cls);
  end;
  if CxsInitListElem(t) >= 0 then
  begin
    { a braced list converted to std::initializer_list<E> itself }
    CxsMakeInitList(n, t);
    Exit;
  end;
  { one prvalue element of the class itself: the object is initialized
    from it directly ([dcl.init.list]/3.2, C++17 elision), not through a
    constructor overload over the elements. g ({ M (9) }) with M holding
    a unique_ptr copied through M's implicit copy constructor (the
    deleted unique_ptr copy, undefined at link) }
  k := CtNKid[n];
  if (cls >= 0) and (k >= 0) and (CtNNext[k] < 0) and (CtNKind[k] <> cnkInitList) and
     (CtNType[k] >= 0) and (CtNCat[k] = ccPrvalue) and (CxsListCtor(cls) < 0) and
     CxsIsClassT(CtUnqual(CtNType[k])) and (CtUnqual(CtNType[k]) = t) then
  begin
    CtNKind[n] := cnkCast;
    CtNA[n] := k;
    CtNKid[n] := -1;
    CtNType[n] := t;
    CtNCat[n] := ccPrvalue;
    Exit;
  end;
  { ... and of an aggregate, one element of the class or a class derived
    from it, in any category: the object is copy-initialized from it, not
    its first member (llvm FeatureBitset's `: Bits{B}`, a std::array from a
    const std::array &: "no conversion from std::array const") }
  if (cls >= 0) and (k >= 0) and (CtNNext[k] < 0) and (CtNKind[k] <> cnkInitList) and
     (CtNType[k] >= 0) and not CxsHasUserCtor(cls) and (CxsListCtor(cls) < 0) and
     CxsIsClassT(CtUnqual(CtNonRef(CtNType[k]))) and
     ((CtUnqual(CtNonRef(CtNType[k])) = t) or CxoIsBaseOf(cls, CtTDecl[CtUnqual(CtNonRef(CtNType[k]))])) then
  begin
    if (CtNCat[k] = ccPrvalue) and (CtUnqual(CtNType[k]) = t) then
    begin
      CtNKind[n] := cnkCast;
      CtNA[n] := k;
      CtNKid[n] := -1;
      CtNType[n] := t;
      CtNCat[n] := ccPrvalue;
      Exit;
    end;
    { from a glvalue, or a derived object: a construction, the copy or
      move. A cast of the lvalue made no object, and as the object of a
      member call it emitted nothing: `(t1 = , &t1)` (cmake
      cmCoreTryCompile's `cmArgumentParser<Arguments> { Base }.Bind (...)`) }
    a := CxsConstructNode(CtNTok[n], cls, CtListFrom([k], 1), False);
    CtNKind[n] := cnkConstruct;
    CtNKid[n] := CtNKid[a];
    CtNA[n] := -1;
    CtNDecl[n] := CtNDecl[a];
    CtNType[n] := CtNType[a];
    CtNCat[n] := ccPrvalue;
    CtNIVal[n] := CtNIVal[a];
    Exit;
  end;
  if (cls >= 0) and (CxsHasUserCtor(cls) or
     ((CtNKid[n] >= 0) and (CtListLen(CxsInheritedCtors(cls)) > 0))) then
  begin
    { [over.match.list]: a non-empty list tries the initializer-list
      constructor first }
    { ...when it is viable: every element converts to E. Otherwise all the
      constructors, with the elements as the arguments (gcc lto-partition
      `partition_set (p.data, {it + begin, it + end})`, a vector<int> from
      two iterators). }
    if ((CtNKid[n] >= 0) or not CxsHasDefaultCtor(cls)) and (CxsListCtorFor(cls, n) >= 0) then
      f := CxsListConstruct(n, cls, CxsListCtorFor(cls, n))
    else
      f := CxsConstructNode(CtNTok[n], cls, CxsKids(n), True);
    CtNKind[n] := cnkConstruct;
    CtNOp[n] := '{';   { its arguments are evaluated left to right (CxgConstructInto) }
    CtNKid[n] := CtNKid[f];
    CtNDecl[n] := CtNDecl[f];
    CtNType[n] := CtNType[f];
    CtNCat[n] := ccPrvalue;
    Exit;
  end;
  { an aggregate: members in order; an array: elements }
  CtNType[n] := t;
  CtNCat[n] := ccPrvalue;
  if cls >= 0 then
  begin
    f := CxsUnionPick(n, cls);
    if f < 0 then f := CtSFirst[CtDInner[cls]];
    k := CtNKid[n];
    prev := -1;
    { [dcl.init.aggr]/2: the bases come first, in declaration order (`struct
      D : B { int b; }; D d{{1}, 2};`). Every base gets an element, one the
      list leaves out a value-initialized one, so the emitter can take the
      first ones as the bases (CxgListBases) }
    bl := CtDBases[cls];
    for bi := 0 to CtListLen(bl) - 1 do
    begin
      bt := CtUnqual(CxsResolveT(CtBType[CtListAt(bl, bi)]));
      if k < 0 then
      begin
        k := CtNode(cnkInitList, CtNTok[n]);
        CxsInitListTo(k, bt);
        if prev < 0 then CtNKid[n] := k else CtNNext[prev] := k;
      end
      else
      begin
        k := CxsElide(n, prev, k, bt);
        if CtNKind[k] = cnkInitList then CxsInitListTo(k, bt)
        else CxsConvert(k, bt);
      end;
      prev := k;
      k := CtNNext[k];
    end;
    while k >= 0 do
    begin
      while (f >= 0) and not CxsIsAggMember(f) do f := CtDNextInScope[f];
      if f < 0 then begin CxsError(n, 'too many initializers'); Exit; end;
      ft := CtUnqual(CtDType[f]);
      { brace elision: `std::array<int, 3> a = {1, 2, 3}` fills the member
        array _M_elems; `Q q = {4, 5, 6}` its member P from 4 and 5 }
      k := CxsElide(n, prev, k, ft);
      k := CxsUnbraceStr(n, prev, k, ft);
      if (CtNKind[k] = cnkInitList) and not CxsTypedListValue(k, CtDType[f]) then CxsInitListTo(k, CtDType[f])
      else if (CtNKind[k] = cnkStrLit) and (CtNIVal[k] > 1) and CxsIsCharArray(ft) then
      begin
        CxsWideLitToList(k);
        CxsInitListTo(k, CtDType[f]);
      end
      else if (CtNKind[k] = cnkStrLit) and CxsIsCharArray(ft) then
        { a char array member from a string literal: the literal itself (a
          cast to the array type was garbage in C) }
        CtNType[k] := ft
      else begin
        if (CxtProbe > 0) and CxsNarrowing(k, CtDType[f]) then
          CxsError(k, 'a narrowing conversion from ' + CtTypeStr(CtNType[k]) + ' to ' + CtTypeStr(CtDType[f]) + ' in braces');
        CxsConvert(k, CtDType[f]);
      end;
      f := CtDNextInScope[f];
      if CtDKind[cls] = cdkUnion then f := -1;
      prev := k;
      k := CtNNext[k];
    end;
    { members the list leaves out take their default member initializers
      (`struct B { int s = 5; }; B c{};` was {0}): append them, up to the
      last that has one; the ones between are value-initialized. So is a
      member of a class with something to construct: `struct T { int a; P
      p; }; T t{1};` left p zeroed, its default constructor never run }
    last := -1;
    g := f;
    while g >= 0 do
    begin
      if CxsIsAggMember(g) and
         ((CtDBody[g] >= 0) or ((CtDPattern[g] >= 0) and (CtDKind[CtDPattern[g]] = cdkField) and
                                (CtDBody[CtDPattern[g]] >= 0)) or
          (CxsIsClassT(CtUnqual(CtDType[g])) and CxgNeedsCtor(CtTDecl[CtUnqual(CtDType[g])], 0))) then last := g;
      g := CtDNextInScope[g];
    end;
    g := f;
    while (last >= 0) and (g >= 0) do
    begin
      if CxsIsAggMember(g) then
      begin
        k := CxsSkippedElem(n, g);
        if CtNKind[k] = cnkInitList then CxsInitListTo(k, CtDType[g]);
        if prev < 0 then CtNKid[n] := k else CtNNext[prev] := k;
        prev := k;
      end;
      if g = last then Break;
      g := CtDNextInScope[g];
    end;
  end
  else if CtVecBytes(t) > 0 then
  begin
    k := CtNKid[n];
    if (k >= 0) and (CtNNext[k] < 0) and (CtNKind[k] <> cnkInitList) and (CtUnqual(CtNonRef(CtNType[k])) = t) then
    begin
      { V {v}: the value itself }
      CtNKind[n] := cnkCast; CtNA[n] := k; CtNKid[n] := -1;
      CtNType[n] := t; CtNCat[n] := ccPrvalue;
      Exit;
    end;
    if CtKidCount(n) > CtVecBytes(t) div CxsVecElemSize(t) then CxsError(n, 'more values than ' + CtTypeStr(t) + ' has elements');
    while k >= 0 do begin CxsConvert(k, CtVecElem(t)); k := CtNNext[k]; end;
    CtNType[n] := t;
    CtNCat[n] := ccPrvalue;
  end
  else if CxsIsComplexT(t) then
  begin
    { gcc's `_Complex double z {r, i}`: the real and the imaginary part,
      the record of two the C front has it as. As a scalar's list it kept
      the first and dropped the other: libstdc++'s complex<double> (r, i)
      is `_M_value {__r, __i}`, and every imag () was 0 }
    k := CtNKid[n];
    if (k >= 0) and (CtNNext[k] < 0) and (CtNKind[k] <> cnkInitList) and (CtUnqual(CtNonRef(CtNType[k])) = t) then
    begin
      CtNKind[n] := cnkCast; CtNA[n] := k; CtNKid[n] := -1;
      CtNType[n] := t; CtNCat[n] := ccPrvalue;
      Exit;
    end;
    if CtKidCount(n) > 2 then CxsError(n, 'more than two values for ' + CtTypeStr(t));
    while k >= 0 do begin CxsDecay(k); CxsConvert(k, CtListAt(CtTList[t], 0)); k := CtNNext[k]; end;
    CtNType[n] := t;
    CtNCat[n] := ccPrvalue;
  end
  else if CtTKind[t] = ctkArray then
  begin
    k := CtNKid[n];
    prev := -1;
    while k >= 0 do
    begin
      k := CxsElide(n, prev, k, CtTSub[t]);
      k := CxsUnbraceStr(n, prev, k, CtTSub[t]);
      if (CtNKind[k] = cnkStrLit) and (CtNIVal[k] > 1) and CxsIsCharArray(CtTSub[t]) then CxsWideLitToList(k);
      if (CtNKind[k] = cnkInitList) and not CxsTypedListValue(k, CtTSub[t]) then CxsInitListTo(k, CtTSub[t])
      else if (CtNKind[k] = cnkStrLit) and (CtTKind[CtUnqual(CtTSub[t])] = ctkArray) then
        CtNType[k] := CtUnqual(CtTSub[t])
      else begin
        if (CxtProbe > 0) and CxsNarrowing(k, CtTSub[t]) then
          CxsError(k, 'a narrowing conversion from ' + CtTypeStr(CtNType[k]) + ' to ' + CtTypeStr(CtTSub[t]) + ' in braces');
        CxsConvert(k, CtTSub[t]);
      end;
      prev := k;
      k := CtNNext[k];
    end;
  end
  else
  begin
    k := CtNKid[n];
    if k >= 0 then begin
      if (CtNKind[k] <> cnkInitList) and (CxtProbe > 0) and CxsNarrowing(k, t) then
        CxsError(k, 'a narrowing conversion from ' + CtTypeStr(CtNType[k]) + ' to ' + CtTypeStr(t) + ' in braces');
      CxsConvert(k, t);
    end;
  end;
end;

procedure CxsNew(n: Integer);
var t, cls, k, c, el, ecls, lst, last, nx, cq: Integer;
begin
  { new std::pair (1, 2.5): deduced as T (args) is }
  if (CtNA[n] < 0) and CxsIsCtadPlaceholder(CtNType2[n]) then
  begin
    if (CtNKid[n] >= 0) and (CtNKind[CtNKid[n]] = cnkInitList) and (CtNNext[CtNKid[n]] < 0) then
    begin
      if CxsPatternHasListCtor(CtTDecl[CtUnqual(CtNType2[n])]) then
        t := CxsCtadFromListCtor(CtTDecl[CtUnqual(CtNType2[n])], CtNKid[n])
      else t := CxsCtadType(CtNType2[n], CxsKids(CtNKid[n]));
    end
    else t := CxsCtadType(CtNType2[n], CxsKids(n));
    if t >= 0 then
    begin
      CtNType2[n] := t;
      CtNType[n] := CtTyPtr(t);
    end;
  end;
  CtNType2[n] := CxsResolveT(CtNType2[n]);
  CtNType[n] := CxsResolveT(CtNType[n]);
  t := CtNType2[n];
  if CtNA[n] >= 0 then
  begin
    CxsExpr(CtNA[n]);
    CxsConvert(CtNA[n], CtTBuiltin[ctbULong]);
  end;
  { new T { a, b, {} } of an aggregate (or a scalar): the braced list
    initializes the object, as in a declaration (gcc tree-ssa-sccvn
    pd_range, read-rtl map_value, cfgexpand entry); there is no
    constructor to call }
  cls := CxsClassOf(CtUnqual(t));
  if (CtNA[n] < 0) and (CtNList[n] < 0) and (CtTKind[CtUnqual(t)] <> ctkArray) then
    CxsMarkUsed(CxsClassOpNew(cls));
    { called when the constructor throws ([expr.new]/26) }
    if CxsClassOpNew(cls) >= 0 then CxsMarkUsed(CxsClassOpDelete(cls));
  { an untyped new (CtNType -1) has no element: CtTSub[-1] read the word
    before the array }
  if ((CtNA[n] >= 0) or (CtTKind[CtUnqual(t)] = ctkArray)) and (CtNType[n] >= 0) then
  begin
    CxsMarkUsed(CxsClassOpNewArr(CxsClassOf(CtUnqual(CtTSub[CtNType[n]]))));
    { the sized operator delete[] is what makes the cookie: emitted too }
    CxsMarkUsed(CxsClassOpDeleteArr(CxsClassOf(CtUnqual(CtTSub[CtNType[n]]))));
  end;
  if ((CtNIVal[n] and 2) <> 0) and (CtNA[n] < 0) and (CtTKind[CtUnqual(t)] <> ctkArray) and
     (CtNKid[n] >= 0) and (CtNKind[CtNKid[n]] = cnkInitList) and (CtNNext[CtNKid[n]] < 0) and
     ((cls < 0) or not CxsHasUserCtor(cls)) then
  begin
    if CtNList[n] >= 0 then begin
      k := CtNKid[CtNList[n]];
      while k >= 0 do begin CxsExpr(k); k := CtNNext[k]; end;
    end;
    CxsInitListTo(CtNKid[n], CtUnqual(t));
    CxsSetDone(CtNKid[n]);
    CtNType[n] := CtTyPtr(t);
    CtNCat[n] := ccPrvalue;
    Exit;
  end;
  { new T{a, b} of a class with constructors and no initializer_list one:
    direct-list-initialization, the list's elements are the constructor's
    arguments ([dcl.init.list]/3.7). Passed on as one braced argument, the
    implicit move constructor took it (through the explicit constructor),
    and googletest's `new FactoryImpl{std::move(factory)}` called
    TestFactoryBase's deleted copy constructor: undefined at link }
  if ((CtNIVal[n] and 2) <> 0) and (CtNA[n] < 0) and (cls >= 0) and (CtTKind[CtUnqual(t)] <> ctkArray) and
     (CtNKid[n] >= 0) and (CtNKind[CtNKid[n]] = cnkInitList) and (CtNNext[CtNKid[n]] < 0) and
     CxsHasUserCtor(cls) and (CxsListCtor(cls) < 0) then
    CtNKid[n] := CtNKid[CtNKid[n]];
  { new T[n]{}: value-initialized, as new T[n]() (cfgexpand
    vars_ssa_cache's new entry[num_ssa_names]{}) }
  if ((CtNIVal[n] and 2) <> 0) and (CtNA[n] >= 0) and (CtNKid[n] >= 0) and
     (CtNKind[CtNKid[n]] = cnkInitList) and (CtNKid[CtNKid[n]] < 0) and (CtNNext[CtNKid[n]] < 0) then
  begin
    CtNKid[n] := -1;
    CtNIVal[n] := (CtNIVal[n] and not 2) or 1;
  end;
  { new T[n]{a, b}: each element is copy-initialized from its item, the
    rest value-initialized ([expr.new]/18, [dcl.init.aggr]/5). The list
    stays the new's one kid, its items now the elements' constructions or
    conversions, for CxgNewExpr (llvm APFloat.cpp's
    `new APFloat[2]{APFloat(semIEEEdouble), APFloat(semIEEEdouble)}`) }
  if ((CtNIVal[n] and 2) <> 0) and ((CtNA[n] >= 0) or (CtTKind[CtUnqual(t)] = ctkArray)) and
     (CtNKid[n] >= 0) and (CtNKind[CtNKid[n]] = cnkInitList) and (CtNKid[CtNKid[n]] >= 0) and
     (CtNNext[CtNKid[n]] < 0) then
  begin
    if CtNA[n] >= 0 then el := t else el := CtTSub[CtUnqual(t)];
    ecls := CxsClassOf(CtUnqual(el));
    if CtNList[n] >= 0 then begin
      k := CtNKid[CtNList[n]];
      while k >= 0 do begin CxsExpr(k); k := CtNNext[k]; end;
    end;
    lst := CtNKid[n];
    k := CtNKid[lst];
    last := -1;
    while k >= 0 do
    begin
      nx := CtNNext[k];
      CtNNext[k] := -1;
      if ecls >= 0 then
      begin
        if CtNKind[k] <> cnkInitList then CxsExpr(k);
        c := CxsConstructNode(CtNTok[k], ecls, CtListFrom([k], 1), False);
      end
      else
      begin
        if CtNKind[k] = cnkInitList then CxsInitListTo(k, CtUnqual(el))
        else begin CxsExpr(k); CxsConvert(k, el); end;
        c := k;
      end;
      CtNNext[c] := -1;
      if last < 0 then CtNKid[lst] := c else CtNNext[last] := c;
      last := c;
      k := nx;
    end;
    CxsSetDone(lst);
    if CtNA[n] >= 0 then CtNType[n] := CtTyPtr(t) else CtNType[n] := CtTyPtr(CtTSub[CtUnqual(t)]);
    CtNCat[n] := ccPrvalue;
    Exit;
  end;
  { (a function template-id among them is its specialization, as in a
    call: llvm's INITIALIZE_PASS, `new PassInfo (..., NormalCtor_t
    (callDefaultCtor<P>), ...)`, emitted the bare template name) }
  k := CtNKid[n];
  while k >= 0 do begin CxsExpr(k); CxsTemplateIdArg(k); k := CtNNext[k]; end;
  { placement arguments: the kids of the call node the parser made }
  if CtNList[n] >= 0 then begin
    k := CtNKid[CtNList[n]];
    while k >= 0 do begin CxsExpr(k); k := CtNNext[k]; end;
    { a placement whose first argument is a class object other than
      std::nothrow: a user's `void *operator new (size_t, const A &)`,
      called as operator new (sizeof (T), args...) (llvm MemoryBuffer.cpp's
      NamedBufferAlloc, which allocates room for the buffer name too).
      The standard (void *) form and nothrow keep their direct lowering. }
    k := CtNKid[CtNList[n]];
    { the allocated class's own placement operator new (or a base's) is
      looked up first ([expr.new]/12): llvm ConstantsContext.h's `new
      (AllocMarker) ConstantClass (...)` with User's protected `operator
      new (size_t, IntrusiveOperandsAllocMarker)` found no global one }
    cq := -1;
    cls := CxsClassOf(CtUnqual(t));
    if (k >= 0) and (CtNA[n] < 0) and (cls >= 0) and (CtTKind[CtUnqual(t)] <> ctkArray) and
       ((CtNIVal[n] and 8) = 0) and
       (CtDInner[cls] >= 0) and (CxtMemberDecl(cls, 'operator new') >= 0) then
      cq := CtDInner[cls];
    if (k >= 0) and (CtNA[n] < 0) and (CtTKind[CtUnqual(t)] <> ctkArray) and (CtNType[k] >= 0) and
       ((cq >= 0) or
        ((CxsClassOf(CtUnqual(CtNonRef(CtNType[k]))) >= 0) and
         (CtDName[CxsClassOf(CtUnqual(CtNonRef(CtNType[k])))] <> 'nothrow_t'))) then
    begin
      c := CtNode(cnkSizeof, CtNTok[n]);
      CtNType2[c] := t;
      CtNNext[c] := k;
      CtNKid[CtNList[n]] := c;
      k := CtNode(cnkName, CtNTok[n]);
      CtNStr[k] := 'operator new';
      { else the global one, not an enclosing class's: clang
        DeclTemplate.cpp's `new (C) Common` in a member of a Decl, whose
        operator new (size_t, const ASTContext &, DeclContext *, ...)
        unqualified lookup found first }
      if cq >= 0 then CtNQual[k] := cq else CtNQual[k] := CtGlobal;
      CtNA[CtNList[n]] := k;
      CxsSetDone(CtNList[n]);
      CxsDone[CtNList[n]] := False;
      CxsExpr(CtNList[n]);
    end;
  end;
  cls := CxsClassOf(CtUnqual(t));
  if (cls >= 0) and ((CtNKid[n] >= 0) or CxsHasUserCtor(cls)) then
  begin
    c := CxsConstructNode(CtNTok[n], cls, CxsKids(n), True);
    if (CtNIVal[n] and 2) <> 0 then CtNOp[c] := '{';
    CtNKid[n] := c;
    CtNNext[c] := -1;
  end
  else if CtNKid[n] >= 0 then
    CxsConvert(CtNKid[n], t);
  if CtNA[n] >= 0 then CtNType[n] := CtTyPtr(t)
  else if CtTKind[t] = ctkArray then CtNType[n] := CtTyPtr(CtTSub[t])
  else CtNType[n] := CtTyPtr(t);
  CtNCat[n] := ccPrvalue;
end;

{ the type of a GCC __atomic_* / __sync_* builtin call (gcc's "Built-in
  Functions for Memory Model Aware Atomic Operations" and "Legacy __sync
  Built-in Functions"): the value forms give the object's type (its
  first operand's pointee, unqualified), the predicates bool, the rest
  void }
function CxsAtomicType(const name: AnsiString; k: Integer): Integer;
var p: Integer;
begin
  if (name = '__atomic_compare_exchange') or (name = '__atomic_compare_exchange_n') or
     (name = '__atomic_test_and_set') or (name = '__atomic_always_lock_free') or
     (name = '__atomic_is_lock_free') or (name = '__sync_bool_compare_and_swap') then begin
    Result := CtTBuiltin[ctbBool]; Exit;
  end;
  if (name = '__atomic_load') or (name = '__atomic_store') or (name = '__atomic_store_n') or
     (name = '__atomic_exchange') or (name = '__atomic_clear') or (name = '__atomic_thread_fence') or
     (name = '__atomic_signal_fence') or (name = '__sync_synchronize') or (name = '__sync_lock_release') then begin
    Result := CtTBuiltin[ctbVoid]; Exit;
  end;
  Result := CtTBuiltin[ctbInt];
  if (k < 0) or (CtNType[k] < 0) then Exit;
  p := CtUnqual(CtNonRef(CtNType[k]));
  if CtTKind[p] = ctkPtr then Result := CtUnqual(CtTSub[p]);
end;

procedure CxsExpr(n: Integer);
var k, t: Integer;
begin
  if n < 0 then Exit;
  if (CxtProbe > 0) and CxtProbeFailed then Exit;   { a failed SFINAE probe: stop }
  if CxsIsDone(n) then Exit;
  CxsSetDone(n);
  case CtNKind[n] of
    cnkIntLit, cnkCharLit:
      CtNCat[n] := ccPrvalue;
    cnkFloatLit:
      begin
        if CtNType[n] < 0 then CtNType[n] := CtTBuiltin[ctbDouble];
        CtNCat[n] := ccPrvalue;
      end;
    cnkStrLit:
      CtNCat[n] := ccLvalue;
    cnkBoolLit:
      begin CtNType[n] := CxsBoolT; CtNCat[n] := ccPrvalue; end;
    cnkNullptr:
      begin CtNType[n] := CtTBuiltin[ctbNullptr]; CtNCat[n] := ccPrvalue; end;
    cnkThrow:
      begin
        { throw e: the exception object is a copy of e, decayed, cv dropped
          (a class lvalue becomes a copy construction) }
        if CtNA[n] >= 0 then
        begin
          CxsExpr(CtNA[n]);
          CxsDecay(CtNA[n]);
          CxsConvert(CtNA[n], CtUnqual(CtNonRef(CtNType[CtNA[n]])));
        end;
        CtNType[n] := CtTBuiltin[ctbVoid];
        CtNCat[n] := ccPrvalue;
      end;
    cnkThis:
      if not ((CxsFn >= 0) and CxsInClosure and CxsLambdaThis(n)) then
      begin
        if CxsThisCls < 0 then begin CxsError(n, '`this` outside a member function'); Exit; end;
        CtNType[n] := CtTyPtr(CtTyCv(CtTyClass(CxsThisCls), CxsThisCv));
        CtNCat[n] := ccPrvalue;
      end;
    cnkName: CxsName(n);
    cnkLambda: CxsLambda(n);
    cnkMember: CxsMember(n);
    cnkCall: CxsCall(n);
    cnkUnary: CxsUnary(n);
    cnkBinary: CxsBinary(n);
    cnkAssign: CxsAssign(n);
    cnkCond: CxsCond(n);
    cnkComma:
      begin
        if (CtNIVal[n] = 1) and (CtNA[n] < 0) and (CtNB[n] >= 0) then
        begin
          { (e): analysed, the parentheses fold into e }
          k := CtNB[n];
          CxsExpr(k);
          CtNKind[n] := CtNKind[k];
          CtNA[n] := CtNA[k]; CtNB[n] := CtNB[k]; CtNC[n] := CtNC[k];
          CtNKid[n] := CtNKid[k];
          CtNType[n] := CtNType[k]; CtNType2[n] := CtNType2[k]; CtNCat[n] := CtNCat[k];
          CtNDecl[n] := CtNDecl[k]; CtNQual[n] := CtNQual[k]; CtNTArgs[n] := CtNTArgs[k];
          CtNList[n] := CtNList[k]; CtNScope[n] := CtNScope[k];
          CtNIVal[n] := CtNIVal[k]; CtNFVal[n] := CtNFVal[k];
          CtNStr[n] := CtNStr[k]; CtNOp[n] := CtNOp[k];
          Exit;
        end;
        CxsExpr(CtNA[n]);
        CxsExpr(CtNB[n]);
        CtNType[n] := CtNType[CtNB[n]];
        CtNCat[n] := CtNCat[CtNB[n]];
      end;
    cnkIndex: CxsIndex(n);
    cnkCast: CxsCast(n);
    cnkSizeof, cnkAlignof:
      begin
        if CtNA[n] >= 0 then
        begin
          Inc(CxsUneval);
          CxsExpr(CtNA[n]);
          Dec(CxsUneval);
        end
        else if CtNType2[n] >= 0 then
          { sizeof(decltype(e)), sizeof(an instance): the resolved type }
          CtNType2[n] := CxsResolveT(CtNType2[n]);
        CtNType[n] := CtTBuiltin[ctbULong];
        CtNCat[n] := ccPrvalue;
      end;
    cnkNew: CxsNew(n);
    cnkDelete:
      begin
        CxsExpr(CtNA[n]);
        CxsDecay(CtNA[n]);
        t := CtUnqual(CtNType[CtNA[n]]);
        { a class operand: through its conversion function to a pointer
          ([expr.delete]/1; gcc tree-vect-loop.cc `delete first_loop_vinfo`,
          an opt_pointer_wrapper with `operator T ()`) }
        if CxsIsClassT(t) then
        begin
          k := CxsConvFn(CtTDecl[t], -1, 0);
          if (k >= 0) and CxsIsPtr(CtUnqual(CtNonRef(CtTSub[CtDType[k]]))) then
          begin
            CxsConvertArg(CtNA[n], CtNonRef(CtTSub[CtDType[k]]), cxcUser, k);
            t := CtUnqual(CtNType[CtNA[n]]);
          end;
        end;
        if not CxsIsPtr(t) then begin CxsError(n, 'delete of a non-pointer'); Exit; end;
        if CtNIVal[n] <> 1 then CxsMarkUsed(CxsClassOpDelete(CxsClassOf(CtUnqual(CtTSub[t]))))
        else CxsMarkUsed(CxsClassOpDeleteArr(CxsClassOf(CtUnqual(CtTSub[t]))));
        CtNType[n] := CtTBuiltin[ctbVoid];
        CtNCat[n] := ccPrvalue;
      end;
    cnkInitList:
      begin
        k := CtNKid[n];
        while k >= 0 do begin CxsExpr(k); k := CtNNext[k]; end;
        CtNCat[n] := ccPrvalue;
      end;
    cnkTypeid: CxsTypeid(n);
    cnkTypeTrait, cnkNoexcept:
      begin
        { noexcept(e): e analysed as an unevaluated operand; whether it can
          throw is kept in IVal, 2 + the result, for the constexpr
          evaluator (it was never analysed, and evaluated as 0: libstdc++'s
          __is_nothrow_invocable false for every callable) }
        if (CtNKind[n] = cnkNoexcept) and (CtNA[n] >= 0) and (CtNIVal[n] < 2) then
        begin
          Inc(CxsUneval);
          CxsExpr(CtNA[n]);
          Dec(CxsUneval);
          if CxsMayThrow(CtNA[n], 0) then CtNIVal[n] := 2 else CtNIVal[n] := 3;
        end;
        CtNType[n] := CxsBoolT;
        CtNCat[n] := ccPrvalue;
      end;
    cnkBuiltinCall:
      if CxsLocBuiltin(n, CtNTok[n]) then
      else begin
        { a type operand (__builtin_va_arg (ap, T), __builtin_offsetof (T,
          m), __builtin_bit_cast (T, x)) is resolved, not analysed }
        k := CtNKid[n];
        while k >= 0 do begin
          if CtNKind[k] = cnkTypeExpr then CtNType2[k] := CxsResolveT(CtNType2[k])
          else if not ((CtNStr[n] = '__builtin_offsetof') and (k <> CtNKid[n])) then begin
            CxsExpr(k);
            { a va_list operand stays the object (an array type: decayed, the
              C stage would get a cast pointer where it wants the va_list) }
            { nor is addressof's: an array's address is the array's, not a
              decayed temporary's (std::cref (str) of a char[11] referred
              to garbage: fmt args-test strings_and_refs) }
            if not ((Copy(CtNStr[n], 1, 13) = '__builtin_va_') and (k = CtNKid[n])) and
               not (CtNStr[n] = '__builtin_addressof') then CxsDecay(k);
          end;
          k := CtNNext[k];
        end;
        k := CtNKid[n];
        if (k >= 0) and (CtNNext[k] >= 0) and (CtNKind[CtNNext[k]] = cnkTypeExpr) and (CtNStr[n] = '__builtin_va_arg') then
          CtNType[n] := CtNType2[CtNNext[k]]
        else if (k >= 0) and (CtNKind[k] = cnkTypeExpr) and (CtNStr[n] = '__builtin_bit_cast') then
          CtNType[n] := CtNType2[k]
        else if (k >= 0) and (CtNStr[n] = '__builtin_shuffle') then CtNType[n] := CtUnqual(CtNType[k])
        else if (k >= 0) and (CtNStr[n] = '__builtin_convertvector') and (CtNNext[k] >= 0) then
          CtNType[n] := CxsResolveT(CtNType2[CtNNext[k]])
        else if (k >= 0) and (CtNStr[n] = '__builtin_shufflevector') and (CtVecBytes(CtNType[k]) > 0) then
          CtNType[n] := CtTyVec(CtVecElem(CtNType[k]), (CtKidCount(n) - 2) * CxsVecElemSize(CtNType[k]))
        else if CtNStr[n] = '__builtin_offsetof' then
          CtNType[n] := CtTBuiltin[ctbULong];
        if CtNType[n] < 0 then
        begin
          if (CtNStr[n] = '__builtin_expect') or (CtNStr[n] = '__builtin_expect_with_probability') then
            CtNType[n] := CtTBuiltin[ctbLong]
          else if (CtNStr[n] = '__builtin_strlen') or (CtNStr[n] = '__builtin_object_size') or
                  (CtNStr[n] = '__builtin_bswap64') then CtNType[n] := CtTBuiltin[ctbULong]
          { a builtin that returns a pointer is not int: libstdc++ 15's
            std::find on char pointers keeps `auto __p1 = __builtin_memchr
            (...)`, which was an int, and the match's address was cut to 32
            bits (ninja's SplitStringPiece crashed in memchr's caller) }
          else if (CtNStr[n] = '__builtin_memchr') or (CtNStr[n] = '__builtin_memcpy') or
                  (CtNStr[n] = '__builtin_memmove') or (CtNStr[n] = '__builtin_memset') or
                  (CtNStr[n] = '__builtin_mempcpy') or (CtNStr[n] = '__builtin_alloca') or
                  (CtNStr[n] = '__builtin_malloc') or (CtNStr[n] = '__builtin_return_address') or
                  (CtNStr[n] = '__builtin_frame_address') or (CtNStr[n] = '__builtin_assume_aligned') or
                  (CtNStr[n] = '__builtin_extract_return_addr') then
            CtNType[n] := CtTyPtr(CtTBuiltin[ctbVoid])
          else if (CtNStr[n] = '__builtin_strchr') or (CtNStr[n] = '__builtin_strrchr') or
                  (CtNStr[n] = '__builtin_strstr') or (CtNStr[n] = '__builtin_strcpy') or
                  (CtNStr[n] = '__builtin_strncpy') or (CtNStr[n] = '__builtin_strcat') or
                  (CtNStr[n] = '__builtin_stpcpy') or (CtNStr[n] = '__builtin_strpbrk') then
            CtNType[n] := CtTyPtr(CtTBuiltin[ctbChar])
          else if CtNStr[n] = '__builtin_bswap32' then CtNType[n] := CtTBuiltin[ctbUInt]
          else if CtNStr[n] = '__builtin_bswap16' then CtNType[n] := CtTBuiltin[ctbUShort]
          else if (CtNStr[n] = '__builtin_huge_val') or (CtNStr[n] = '__builtin_inf') or
                  (CtNStr[n] = '__builtin_nan') or (CtNStr[n] = '__builtin_fabs') then
            CtNType[n] := CtTBuiltin[ctbDouble]
          else if (CtNStr[n] = '__builtin_huge_valf') or (CtNStr[n] = '__builtin_inff') or
                  (CtNStr[n] = '__builtin_nanf') or (CtNStr[n] = '__builtin_fabsf') then
            CtNType[n] := CtTBuiltin[ctbFloat]
          else if (CtNStr[n] = '__builtin_unreachable') or (CtNStr[n] = '__builtin_trap') then
            CtNType[n] := CtTBuiltin[ctbVoid]
          else if CtNStr[n] = '__builtin_is_constant_evaluated' then
            CtNType[n] := CtTBuiltin[ctbBool]
          else if (CtNStr[n] = '__builtin_addressof') and (CtNKid[n] >= 0) then
            CtNType[n] := CtTyPtr(CtNType[CtNKid[n]])
          { std::launder: the pointer itself (no optimizer to fence) }
          else if (CtNStr[n] = '__builtin_launder') and (CtNKid[n] >= 0) then
            CtNType[n] := CtUnqual(CtNonRef(CtNType[CtNKid[n]]))
          else if (Copy(CtNStr[n], 1, 9) = '__atomic_') or (Copy(CtNStr[n], 1, 7) = '__sync_') then
            CtNType[n] := CxsAtomicType(CtNStr[n], CtNKid[n])
          { gcc's complex math (`__builtin_cproj (__z.__rep ())`, libstdc++'s
            <complex>): cabs and carg give the part type, the others a
            complex of the argument's type. Typed int, std::proj's result
            was cast to a scalar, which the C stage refuses on a _Complex }
          else if (Copy(CtNStr[n], 1, 11) = '__builtin_c') and (CtNKid[n] >= 0) and
                  CxsIsComplexT(CtUnqual(CtNonRef(CtNType[CtNKid[n]]))) then
          begin
            if (CtNStr[n] = '__builtin_cabs') or (CtNStr[n] = '__builtin_cabsf') or (CtNStr[n] = '__builtin_cabsl') or
               (CtNStr[n] = '__builtin_carg') or (CtNStr[n] = '__builtin_cargf') or (CtNStr[n] = '__builtin_cargl') then
              CtNType[n] := CtListAt(CtTList[CtUnqual(CtNonRef(CtNType[CtNKid[n]]))], 0)
            else
              CtNType[n] := CtUnqual(CtNonRef(CtNType[CtNKid[n]]));
          end
          else CtNType[n] := CtTBuiltin[ctbInt];
        end;
        CtNCat[n] := ccPrvalue;
      end;
    cnkConstruct, cnkTemp:
      ;
    cnkStmtExpr:
      begin
        CxsStmt(CtNB[n]);
        CtNType[n] := CtTBuiltin[ctbVoid];
        k := CtNKid[CtNB[n]];
        while (k >= 0) and (CtNNext[k] >= 0) do k := CtNNext[k];
        if (k >= 0) and (CtNKind[k] = cnkExprStmt) and (CtNA[k] >= 0) then CtNType[n] := CtNType[CtNA[k]];
        CtNCat[n] := ccPrvalue;
      end;
  else
    CxsError(n, 'this expression is not supported by the C++17 frontend yet (node kind ' + CtIntS(CtNKind[n]) + ')');
  end;
end;

{ ---------------------------------------------------------------- statements }

{ initialize variable decl d from init-style st and initializer node i;
  returns the (possibly new) initializer node }
{ does declared type dt hold auto under its pointers (auto *, auto **) }
function CxsAutoUnderPtr(dt: Integer): Boolean;
begin
  Result := False;
  while (dt >= 0) and (CtTKind[dt] = ctkPtr) do
  begin
    dt := CtTSub[dt];
    if (dt >= 0) and (CtTKind[CtUnqual(dt)] = ctkAuto) then begin Result := True; Exit; end;
  end;
end;

{ declared type dt (auto under pointers) matched against initializer type
  it: auto takes what is left, with the cv written beside it; -1 when the
  shapes differ }
function CxsAutoMatch(dt, it: Integer): Integer;
var s: Integer;
begin
  Result := -1;
  if (dt < 0) or (it < 0) then Exit;
  if CtTKind[CtUnqual(dt)] = ctkAuto then
  begin
    Result := CtTyCv(CtUnqual(it), CtTCv[it] or CtTCv[dt]);
    Exit;
  end;
  if (CtTKind[dt] = ctkPtr) and (CtTKind[CtUnqual(it)] = ctkPtr) then
  begin
    s := CxsAutoMatch(CtTSub[dt], CtTSub[CtUnqual(it)]);
    if s >= 0 then Result := CtTyCv(CtTyPtr(s), CtTCv[dt]);
  end;
end;

function CxsInitBody(d, st, i, tok: Integer): Integer; forward;

function CxsInit(d, st, i, tok: Integer): Integer;
var save: Boolean; sk, sv: Integer;
begin
  save := CxsListStatic;
  sk := -1;
  if CtDScope[d] >= 0 then sk := CtSKind[CtDScope[d]];
  { st 2/3 are member initializers (the member lives in its object) or a
    variable's direct initialization; a variable of static storage keeps a
    static backing array however it is initialized ([dcl.init.list]/6):
    `static std::initializer_list<...> const keys{ ... };` in a function
    kept a frame array, dangling from the second call (cmake's
    cmQtAutoGenInitializer::GetQtVersion, all Qt5Autogen tests). Only
    when the variable is that initializer_list: `static std::vector<A>
    v{ A (1), A (2) };` passes its constructor a temporary list }
  CxsListStatic := ((st < 2) or ((CtDKind[d] = cdkVar) and (CtDType[d] >= 0) and not CxsIsCtadPlaceholder(CtDType[d]) and
                    (CxsInitListElem(CtUnqual(CxsResolveT(CtDType[d]))) >= 0))) and
    (CtDKind[d] <> cdkParam) and
    (((CtDFlags[d] and cdfStatic) <> 0) or ((sk <> cskBlock) and (sk <> cskFunc)));
  sv := CxsListVar;
  CxsListVar := d;
  Result := CxsInitBody(d, st, i, tok);
  CxsListVar := sv;
  CxsListStatic := save;
end;

function CxsInitBody(d, st, i, tok: Integer): Integer;
var t, cls, k, ns, tm, cl: Integer;
    lics: TCxoIcs;
begin
  Result := i;
  { `ArrayRef r (p, n);`, `std::pair q = {1, 2.0};`: a class template's
    bare name, deduced from the initializer (CxsCtadType) }
  if (i >= 0) and CxsIsCtadPlaceholder(CtDType[d]) and ((st = 2) or (CtNKind[i] <> cnkInitList)) then
  begin
    { `T x (a, b)` (st 2, the parenthesised list) or `T x = e`; a braced
      list is left alone, as for T{...} above }
    if st = 2 then cl := CxsKids(i)
    else cl := CtListFrom([i], 1);
    t := CxsCtadType(CtDType[d], cl);
    if t >= 0 then CtDType[d] := t;
  end
  { `Box b {4.25};`, `std::pair p = {1, 2.0};`: as T {args} (CxsCast) }
  else if (i >= 0) and CxsIsCtadPlaceholder(CtDType[d]) and (CtNKind[i] = cnkInitList) then
  begin
    tm := CtTDecl[CtUnqual(CtDType[d])];
    if CxsPatternHasListCtor(tm) then
    begin
      t := CxsCtadFromListCtor(tm, i);
      if t >= 0 then t := CtTyCv(t, CtTCv[CtDType[d]]);
    end
    else t := CxsCtadType(CtDType[d], CxsKids(i));
    if t >= 0 then CtDType[d] := t;
  end
  else if (i < 0) and (CtDKind[d] = cdkVar) and CxsIsCtadPlaceholder(CtDType[d]) then
  begin
    t := CxsCtadType(CtDType[d], CtList(0));
    if t >= 0 then CtDType[d] := t;
  end;
  CtDType[d] := CxsResolveT(CtDType[d]);
  t := CtDType[d];
  { auto *p = e, auto **pp = e: the initializer's (pointer) type, the
    declared cv kept at each level (gcc rtl-ssa `auto **base =
    static_cast<access_info **> (...)` was ptr(ptr(auto))) }
  if (t >= 0) and CxsAutoUnderPtr(t) and (i >= 0) then
  begin
    if (CtNKind[i] = cnkInitList) and (CtNKid[i] >= 0) then i := CtNKid[i];
    CxsExpr(i);
    CxsDecay(i);
    Result := i;
    k := CxsAutoMatch(CtDType[d], CtUnqual(CtNType[i]));
    if k >= 0 then t := k else t := CtTyCv(CtUnqual(CtNType[i]), CtTCv[t]);
    CtDType[d] := t;
    CxsConvert(i, CtUnqual(t));
    Exit;
  end;
  { auto *&e = m[k], auto *const &p = q: a reference to auto under
    pointers, auto matched against the initializer itself, not decayed.
    It was left a reference to `auto *`, and llvm Metadata.cpp's
    `auto *&Entry = Store[MD]; ... replaceAllUsesWith (Entry)` found no
    replaceAllUsesWith (Value *) for it }
  if (t >= 0) and CtIsRef(t) and CxsAutoUnderPtr(CtTSub[t]) and (i >= 0) and
     (CtNKind[i] <> cnkInitList) then
  begin
    CxsExpr(i);
    Result := i;
    k := CxsAutoMatch(CtTSub[t], CtUnqual(CtNType[i]));
    if k >= 0 then
    begin
      if CtTKind[t] = ctkLRef then CtDType[d] := CtTyLRef(k) else CtDType[d] := CtTyRRef(k);
      CxsConvert(i, CtDType[d]);
      Exit;
    end;
  end;
  { auto: the initializer's type, decayed, cv dropped }
  if (t >= 0) and (CtTKind[CtNonRef(t)] = ctkAuto) and (i >= 0) then
  begin
    if (CtNKind[i] = cnkInitList) and (st = 2) and (CtNKid[i] >= 0) then i := CtNKid[i];
    { `auto x {e}`, one element: x's type is e's ([dcl.type.auto.deduct]/1
      since N3922, C++17); only `auto x = {e}` makes an initializer_list.
      It was initializer_list<int>, and `if (auto t {f ()}; t == 4)` said
      "invalid operands to `==` (auto, int)" }
    if (CtNKind[i] = cnkInitList) and (st = 3) and (CtNKid[i] >= 0) and (CtNNext[CtNKid[i]] < 0) and
       (CtNKind[CtNKid[i]] <> cnkInitList) then i := CtNKid[i];
    if CtNKind[i] <> cnkInitList then
    begin
      CxsExpr(i);
      Result := i;
      if CtIsRef(t) then
      begin
        if CtTKind[t] = ctkLRef then t := CtTyLRef(CtTyCv(CtNType[i], CtTCv[CtTSub[t]] or CtTCv[CtNType[i]]))
        else if CtNCat[i] = ccLvalue then t := CtTyLRef(CtNType[i])
        else t := CtTyRRef(CtUnqual(CtNType[i]));
      end
      else
      begin
        CxsDecay(i);
        t := CtTyCv(CtUnqual(CtNType[i]), CtTCv[t]);
      end;
      CtDType[d] := t;
      st := 1;
    end
    else if (CtNKid[i] >= 0) and (CtNType[i] < 0) and not CtIsRef(t) then
    begin
      { `auto l = {1, 2, 3}`: std::initializer_list<E>, E from the first
        element ([dcl.type.auto.deduct]; gcc cp/parser.cc's
        `static auto alist = { "noreturn", ... }`), as the range-for's
        `for (auto x : {a, b})` does }
      ns := CtLookupHere(CtGlobal, 'std');
      tm := -1;
      if (ns >= 0) and (CtDInner[ns] >= 0) then tm := CtLookupHere(CtDInner[ns], 'initializer_list');
      { the template, not the latest instance declared under its name (each
        initializer_list<E> is a class named initializer_list in std): with one
        made earlier the list was no initializer_list, and a range-for looked
        begin up by ADL alone (cmake's for (auto n : { "a"_s, "b"_s })) }
      if (tm >= 0) and (CtDKind[tm] <> cdkTemplate) then tm := CxsStdInitListTemplate(CtDInner[ns]);
      if (tm >= 0) and (CtDKind[tm] = cdkTemplate) then
      begin
        k := CtNKid[i];
        CxsExpr(k);
        CxsDecay(k);
        k := CtUnqual(CtNonRef(CtNType[k]));
        k := CxtInstantiateClass(tm, CtListFrom([CtArg(1, k, -1, -1, 0)], 1));
        if k >= 0 then
        begin
          t := CtTyCv(CtTyClass(k), CtTCv[t]);
          CtDType[d] := t;
          CxsMakeInitList(i, CtTyClass(k));
          Result := i;
          Exit;
        end;
      end;
    end;
  end;
  if t < 0 then Exit;
  cls := CxsClassOf(CtUnqual(t));
  if CtIsRef(t) then
  begin
    { `extern char &LoopSimplifyID;` in a function body declares a
      reference defined elsewhere (llvm LoopUtils.cpp) }
    if (i < 0) and (d >= 0) and ((CtDFlags[d] and cdfExtern) <> 0) then Exit;
    if i < 0 then
    begin
      if (tok >= 0) and (CxtProbe = 0) then CpP := tok;
      CxsError(-1, 'a reference without an initializer');
      Exit;
    end;
    if (CtNKind[i] = cnkInitList) and (CtNKid[i] >= 0) and (CtNNext[CtNKid[i]] < 0) then i := CtNKid[i];
    Result := i;
    CxsExpr(i);
    CxsConvert(i, t);
    Exit;
  end;
  { `std::initializer_list<int> m = {4, 5}`, `auto l = {1, 2}`: the list is
    the initializer_list itself ([dcl.init.list]/3.6), not an argument list
    for its constructors (gcc cp/parser.cc's `static auto alist = {...}`) }
  if (cls >= 0) and (i >= 0) and (CtNKind[i] = cnkInitList) and (CtNType[i] < 0) and
     (CxsInitListElem(CtUnqual(t)) >= 0) then
  begin
    CxsInitListTo(i, CtUnqual(t));
    Exit;
  end;
  if cls >= 0 then
  begin
    if i < 0 then
    begin
      { default initialization }
      if CxsHasUserCtor(cls) then Result := CxsConstructNode(tok, cls, CtList(0), True)
      else Result := -1;
      Exit;
    end;
    if (st = 2) or ((st = 3) and CxsHasUserCtor(cls)) or ((st = 1) and (CtNKind[i] = cnkInitList) and CxsHasUserCtor(cls)) then
    begin
      { the elements first: whether the initializer-list constructor is
        viable is whether each of them converts to E (CxsInitListTo) }
      k := CtNKid[i];
      while k >= 0 do
      begin
        if (st = 2) or (CtNKind[k] <> cnkInitList) then CxsExpr(k);
        k := CtNNext[k];
      end;
      k := CtNKid[i];
      { an empty list skips that phase only for a class with a default
        constructor ([over.match.list]/1): llvm json::Value has none,
        so `Value D = {}` is Value (initializer_list<Value>) of nothing }
      if (st <> 2) and (CtNKind[i] = cnkInitList) and ((k >= 0) or not CxsHasDefaultCtor(cls)) and
         (CxsListCtorFor(cls, i) >= 0) then
      begin
        { `std::list<int> l = {1, 2, 3}`, `V v{4, 5}` }
        Result := CxsListConstruct(i, cls, CxsListCtorFor(cls, i));
        Exit;
      end;
      k := CtNKid[i];
      while k >= 0 do
      begin
        if (st <> 2) and (CtNKind[k] = cnkInitList) then CxsExpr(k);
        k := CtNNext[k];
      end;
      Result := CxsConstructNode(tok, cls, CxsKids(i), st <> 1);
      if st <> 2 then CtNOp[Result] := '{';
      Exit;
    end;
    if (CtNKind[i] = cnkInitList) and (CtNKid[i] < 0) and CxgNeedsCtor(cls, 0) then
    begin
      { `mixed m{}` of an aggregate whose member has a constructor:
        value-initialized, so zeroed and then the members' constructors
        (CxgConstructInto). As an empty aggregate list the member's
        constructor never ran (gcc genmatch). }
      Result := CxsConstructNode(tok, cls, CtList(0), True);
      Exit;
    end;
    if CtNKind[i] = cnkInitList then
    begin
      CxsInitListTo(i, t);
      Exit;
    end;
    CxsExpr(i);
    CxsConvert(i, CtUnqual(t));
    Exit;
  end;
  if i < 0 then Exit;
  if CtTKind[t] = ctkArray then
  begin
    { `char s[] {"lit"}`, `char s[] = {"lit"}`: the braces around a string
      literal are optional ([dcl.init.string]); the list was one element,
      so s had one char, the literal's address }
    if (CtNKind[i] = cnkInitList) and (CtNKid[i] >= 0) and (CtNNext[CtNKid[i]] < 0) and
       (CtNKind[CtNKid[i]] = cnkStrLit) and CxsIsCharArray(t) then
    begin
      i := CtNKid[i];
      Result := i;
    end;
    if (CtNKind[i] = cnkStrLit) and (CtNIVal[i] > 1) and CxsIsCharArray(t) then CxsWideLitToList(i);
    if CtNKind[i] = cnkInitList then
    begin
      CxsInitListTo(i, t);
      if CtTN[t] < 0 then CtDType[d] := CtTyCv(CtTyArray(CtTSub[t], CtKidCount(i)), CtTCv[t]);
    end
    else
    begin
      CxsExpr(i);
      if (CtNKind[i] = cnkStrLit) and (CtTN[t] < 0) then CtDType[d] := CtTyArray(CtTSub[t], CtTN[CtNType[i]]);
    end;
    Exit;
  end;
  if (CtNKind[i] = cnkInitList) and ((st <> 2) or (CtNKid[i] < 0)) and
     ((CtVecBytes(t) > 0) or (CxsIsComplexT(CtUnqual(t)) and (CtNKid[i] >= 0))) then
  begin
    { a GNU vector's list, elements; a _Complex's, its two parts }
    CxsInitListTo(i, CtUnqual(t));
    CxsSetDone(i);
    Exit;
  end;
  if CtNKind[i] = cnkInitList then
  begin
    if CtNKid[i] < 0 then
    begin
      { T x{}; value-initialized: a zero }
      k := CtNode(cnkIntLit, tok);
      CtNType[k] := CtTBuiltin[ctbInt];
      CxsSetDone(k);
      CxsConvert(k, CtUnqual(t));
      Result := k;
      Exit;
    end;
    i := CtNKid[i];
    Result := i;
  end;
  CxsExpr(i);
  CxsDecay(i);
  CxsConvert(i, CtUnqual(t));
end;

procedure CxsVarDecl(n: Integer);
var d: Integer;
begin
  d := CtNDecl[n];
  { a block-scope typedef shares the declarator path, so it arrives here too:
    resolve its type, but it has no object to initialize (a reference
    typedef stopped as "a reference without an initializer": libstdc++'s
    __fill_a1 `typedef ... const _Tp& ... _Up;`) }
  if CtDKind[d] = cdkTypedef then
  begin
    CtDType[d] := CxsResolveT(CtDType[d]);
    Exit;
  end;
  CtNA[n] := CxsInit(d, CtNIVal[n], CtNA[n], CtNTok[n]);
  if (CtNA[n] >= 0) and (CtDBody[d] >= 0) then CtDBody[d] := CtNA[n];
end;

procedure CxsCondExpr(n: Integer);
var k, d, e: Integer;
begin
  if n < 0 then Exit;
  if CtNKind[n] = cnkDeclStmt then
  begin
    CxsStmt(n);
    { `if (T x = e)` with T a class: the condition is x contextually
      converted to bool ([stmt.pre]/4; gcc diagnostic-format-json's
      `if (std::unique_ptr<json::object> loc_obj = ...)`). B of the
      declaration statement holds it; the emitter tests it in place of x }
    k := CtNKid[n];
    while (k >= 0) and (CtNNext[k] >= 0) do k := CtNNext[k];
    if k >= 0 then d := CtNDecl[k] else d := -1;
    { ...a reference to a class too (cmake's `if (auto const &loc =
      this->BmiLocation)`, a cm::optional<std::string>): the emitter now
      tests a declared reference's object, and the object needs the
      conversion }
    if (d >= 0) and (CtDType[d] >= 0) and CxsIsClassT(CtUnqual(CtNonRef(CtDType[d]))) then
    begin
      e := CxsSynName(d, CtNTok[n]);
      CxsToBool(e);
      CtNB[n] := e;
    end;
    Exit;
  end;
  CxsExpr(n);
  CxsToBool(n);
end;

var
  CxsSynN: Integer = 0;

{ a bound name of decl d, already analysed }
function CxsSynName(d, tok: Integer): Integer;
begin
  Result := CtNode(cnkName, tok);
  CtNStr[Result] := CtDName[d];
  CtNDecl[Result] := d;
  CxsSetDone(Result);
  CxsSetFromDeclared(Result, CtDType[d]);
  CtNCat[Result] := ccLvalue;
end;

{ `T d = init;` as a declaration statement, analysed }
function CxsSynDecl(d, init, tok: Integer): Integer;
var v: Integer;
begin
  v := CtNode(cnkVarDecl, tok);
  CtNDecl[v] := d;
  CtNA[v] := init;
  CtNIVal[v] := 1;
  Result := CtNode(cnkDeclStmt, tok);
  CtNKid[Result] := v;
  CxsVarDecl(v);
end;

{ a class's member function named name, in it or a base }
{ std::initializer_list, the class template: the scope's members in
  order, as lookup by name answers with the latest declaration of the name,
  which is an instance once one is made }
function CxsStdInitListTemplate(sc: Integer): Integer;
var d: Integer;
begin
  Result := -1;
  d := CtSFirst[sc];
  while d >= 0 do
  begin
    if (CtDKind[d] = cdkTemplate) and (CtDName[d] = 'initializer_list') then begin Result := d; Exit; end;
    d := CtDNextInScope[d];
  end;
end;

function CxsHasMemberFn(cls: Integer; const name: AnsiString): Boolean;
var d: Integer;
begin
  Result := False;
  if CtDInner[cls] < 0 then Exit;
  d := CxsTarget(CpLookupIn(CtDInner[cls], name));
  Result := (d >= 0) and (CtDKind[d] = cdkFunc);
end;

{ for (decl : range) body, as the standard spells it:
    { auto &&__range = range; auto __begin = begin-expr; auto __end = end-expr;
      for (; __begin != __end; ++__begin) { decl = *__begin; body } }
  n becomes that compound }
procedure CxsRangeFor(n: Integer);
var sk: Boolean; sc, a, tok, rt, dr, db, de, s1, s2, s3, be, ee, f, c, body, lv, x, cls, ns, tm: Integer; suf: AnsiString;
begin
  tok := CtNTok[n];
  a := CtNA[n];
  { `for (auto x : { a, b, c })`: the range is a std::initializer_list<E>,
    E from the first element as `auto r = { ... }` deduces it (gcc
    read-rtl.cc `for (auto attrs : { codes.attrs, ints.attrs, modes.attrs })`) }
  tm := -1;
  if (CtNKind[a] = cnkInitList) and (CtNKid[a] >= 0) then
  begin
    ns := CtLookupHere(CtGlobal, 'std');
    if (ns >= 0) and (CtDInner[ns] >= 0) then tm := CtLookupHere(CtDInner[ns], 'initializer_list');
    { the template, not the latest instance declared under its name (each
      initializer_list<E> is a class named initializer_list in std): with one
      made earlier the list was no initializer_list, and a range-for looked
      begin up by ADL alone (cmake's for (auto n : { "a"_s, "b"_s })) }
    if (tm >= 0) and (CtDKind[tm] <> cdkTemplate) then tm := CxsStdInitListTemplate(CtDInner[ns]);
    if (tm >= 0) and (CtDKind[tm] = cdkTemplate) then
    begin
      x := CtNKid[a];
      CxsExpr(x);
      CxsDecay(x);
      x := CtUnqual(CtNonRef(CtNType[x]));
      x := CxtInstantiateClass(tm, CtListFrom([CtArg(1, x, -1, -1, 0)], 1));
      { the range's backing array lives for the whole loop }
      sk := CxsListKeep; CxsListKeep := True;
      if x >= 0 then CxsMakeInitList(a, CtTyClass(x)) else tm := -1;
      CxsListKeep := sk;
    end
    else tm := -1;
  end;
  { the range is looked up outside the loop variable's scope
    ([stmt.ranged]: `auto &&__range = range-init;` comes first):
    `for (const Record *Records : Records.getAllDerivedDefinitions (...))`
    in llvm DXILEmitter.cpp names the parameter, and took the loop
    variable ("member access on a non-class") }
  if tm < 0 then begin
    sk := CxsListKeep; CxsListKeep := True;
    sc := CxsScope;
    if (CtNScope[n] >= 0) and (CxsScope = CtNScope[n]) and (CtSParent[CxsScope] >= 0) then
      CxsScope := CtSParent[CxsScope];
    CxsExpr(a);
    CxsScope := sc;
    CxsListKeep := sk;
  end;
  Inc(CxsSynN);
  suf := CtIntS(CxsSynN);
  rt := CtNType[a];
  dr := CtDecl(cdkVar, CxsScope, '__range' + suf, tok);
  if CtNCat[a] = ccPrvalue then CtDType[dr] := CtUnqual(rt)
  else CtDType[dr] := CtTyLRef(rt);
  s1 := CxsSynDecl(dr, a, tok);
  rt := CtUnqual(CtNonRef(CtDType[dr]));
  if CtTKind[rt] = ctkArray then
  begin
    be := CxsSynName(dr, tok);
    ee := CtNode(cnkBinary, tok);
    CtNOp[ee] := '+';
    CtNA[ee] := CxsSynName(dr, tok);
    CtNB[ee] := CtNode(cnkIntLit, tok);
    CtNIVal[CtNB[ee]] := CtTN[rt];
    CtNType[CtNB[ee]] := CtTBuiltin[ctbLong];
  end
  else
  begin
    cls := CxsClassOf(rt);
    be := CtNode(cnkCall, tok);
    ee := CtNode(cnkCall, tok);
    if (cls >= 0) and CxsHasMemberFn(cls, 'begin') and CxsHasMemberFn(cls, 'end') then
    begin
      CtNA[be] := CtNode(cnkMember, tok);
      CtNA[CtNA[be]] := CxsSynName(dr, tok);
      CtNStr[CtNA[be]] := 'begin';
      CtNA[ee] := CtNode(cnkMember, tok);
      CtNA[CtNA[ee]] := CxsSynName(dr, tok);
      CtNStr[CtNA[ee]] := 'end';
    end
    else
    begin
      { begin(range) / end(range), found by argument-dependent lookup alone
        ([stmt.ranged]/1.3; CtNIVal 3): in a member of a class with its own
        begin (gcc cp/module.cc's depset::hash, a hash_table, iterating a
        vec<constructor_elt, va_gc> *), ordinary lookup found the member }
      CtNA[be] := CtNode(cnkName, tok);
      CtNIVal[CtNA[be]] := 3;
      CtNStr[CtNA[be]] := 'begin';
      CtNKid[be] := CxsSynName(dr, tok);
      CtNA[ee] := CtNode(cnkName, tok);
      CtNIVal[CtNA[ee]] := 3;
      CtNStr[CtNA[ee]] := 'end';
      CtNKid[ee] := CxsSynName(dr, tok);
    end;
  end;
  db := CtDecl(cdkVar, CxsScope, '__begin' + suf, tok);
  CtDType[db] := CtTyAuto(False);
  s2 := CxsSynDecl(db, be, tok);
  de := CtDecl(cdkVar, CxsScope, '__end' + suf, tok);
  CtDType[de] := CtTyAuto(False);
  s3 := CxsSynDecl(de, ee, tok);
  { the loop }
  f := CtNode(cnkFor, tok);
  c := CtNode(cnkBinary, tok);
  CtNOp[c] := '!=';
  CtNA[c] := CxsSynName(db, tok);
  CtNB[c] := CxsSynName(de, tok);
  CtNA[f] := c;
  x := CtNode(cnkUnary, tok);
  CtNOp[x] := '++';
  CtNA[x] := CxsSynName(db, tok);
  CtNC[f] := x;
  body := CtNode(cnkCompound, tok);
  lv := CtNode(cnkVarDecl, tok);
  CtNDecl[lv] := CtNDecl[n];
  x := CtNode(cnkUnary, tok);
  CtNOp[x] := '*';
  CtNA[x] := CxsSynName(db, tok);
  CtNA[lv] := x;
  CtNIVal[lv] := 1;
  CtNKid[body] := CtNode(cnkDeclStmt, tok);
  CtNKid[CtNKid[body]] := lv;
  { a structured binding `for (auto [a, b] : r)`: the names bound to the
    element's members follow the whole (CpDeclareBindings); they were
    dropped, so `a` was an undeduced auto (llvm FloatingPointMode.cpp's
    `(Mask & BitTest)`) }
  if (CtNList[n] >= 0) and (CtNKid[CtNList[n]] >= 0) then
    CtNNext[lv] := CtNNext[CtNKid[CtNList[n]]];
  CtNNext[CtNKid[body]] := CtNB[n];
  if CtNB[n] >= 0 then CtNNext[CtNB[n]] := -1;
  CtNB[f] := body;
  CxsStmt(f);
  { n becomes the compound }
  CtNKind[n] := cnkCompound;
  CtNA[n] := -1; CtNB[n] := -1; CtNC[n] := -1; CtNDecl[n] := -1;
  CtNKid[n] := s1;
  CtNNext[s1] := s2;
  CtNNext[s2] := s3;
  CtNNext[s3] := f;
  CtNNext[f] := -1;
end;

{ the return type a `return e;` deduces for an `auto` function (from the
  first return; later ones convert to it) }
var CxsRetParen: Boolean = False;   { the return operand was parenthesized }

function CxsDeduceRet(e, rt: Integer): Integer;
var base, et: Integer;
begin
  base := rt;
  if (CtTKind[rt] = ctkLRef) or (CtTKind[rt] = ctkRRef) then base := CtTSub[rt];
  et := CtNType[e];
  if CtTKind[rt] = ctkLRef then
    Result := CtTyLRef(CtTyCv(CtUnqual(et), CtTCv[et] or CtTCv[base]))
  else if CtTKind[rt] = ctkRRef then
  begin
    { a forwarding reference: an lvalue gives T&, else T&& }
    if CtNCat[e] = ccLvalue then Result := CtTyLRef(et) else Result := CtTyRRef(CtUnqual(et));
  end
  else if CtTKind[CtUnqual(rt)] = ctkPtr then
  begin
    { `auto *`: the decayed pointer, `const auto *` adding its const to
      the pointee }
    CxsDecay(e);
    et := CtUnqual(CtNType[e]);
    if (et >= 0) and (CtTKind[et] = ctkPtr) and (CtTSub[et] >= 0) then
      Result := CtTyPtr(CtTyCv(CtUnqual(CtTSub[et]), CtTCv[CtTSub[et]] or CtTCv[CtTSub[CtUnqual(rt)]]))
    else Result := et;
  end
  else if CtTN[CtUnqual(rt)] = 1 then
  begin
    { decltype(auto): an lvalue that is not a plain name is T& }
    if (CtNCat[e] = ccLvalue) and ((CtNKind[e] <> cnkName) or CxsRetParen) then Result := CtTyLRef(et)
    { an xvalue is T&& ([dcl.type.decltype]/1.4): std::move (x),
      static_cast<T &&> (x). std::__variant_cast's rvalue branch returned
      the variant by value, so variant's move constructor visited a
      temporary copy and destroyed it: a double free }
    else if (CtNCat[e] = ccXvalue) and ((CtNKind[e] <> cnkName) or CxsRetParen) then Result := CtTyRRef(et)
    { a plain name: its declared type, a reference included
      ([dcl.type.decltype]/1.3). llvm Casting.h's `decltype (auto)
      unwrapValue (T &t) { return t; }` returned a copy, so
      dyn_cast_or_null<MDNode> (TrackingMDRef &) had no doCastIfPossible
      (From &) to take it (MetadataLoader.cpp) }
    else if (CtNKind[e] = cnkName) and (CtNDecl[e] >= 0) and
            ((CtDKind[CtNDecl[e]] = cdkVar) or (CtDKind[CtNDecl[e]] = cdkParam) or (CtDKind[CtNDecl[e]] = cdkField)) and
            (CtDType[CtNDecl[e]] >= 0) and CtIsRef(CxsResolveT(CtDType[CtNDecl[e]])) then
      Result := CxsResolveT(CtDType[CtNDecl[e]])
    else Result := et;
  end
  else
  begin
    CxsDecay(e);
    Result := CtUnqual(CtNType[e]);
  end;
  CxsSetRet(Result);
end;

{ does decl d name an object of automatic storage: a parameter, or a
  block-scope variable that is not static, extern or thread_local? Only
  such a returned name is implicitly moved ([class.copy.elision]/3).
  `static IntrusiveRefCntPtr<FileSystem> FS (...); return FS;` (llvm
  vfs::getRealFileSystem) moved out of the static, so every later call
  returned null (VirtualFileSystemTest's real-FS tests crashed) }
function CxsAutomaticVar(d: Integer): Boolean;
begin
  Result := False;
  if d < 0 then Exit;
  if CtDKind[d] = cdkParam then begin Result := True; Exit; end;
  if CtDKind[d] <> cdkVar then Exit;
  if (CtDFlags[d] and (cdfStatic or cdfExtern or cdfThreadLocal)) <> 0 then Exit;
  Result := (CtDScope[d] >= 0) and ((CtSKind[CtDScope[d]] = cskBlock) or (CtSKind[CtDScope[d]] = cskFunc));
end;

{ a block-scope static_assert ([dcl.pre]/10): its condition analysed as a
  probe (an error there is a gap, not the program's) and evaluated. A
  condition that comes out false is a warning, not yet an error: a false
  one may be a constant-evaluation gap of pxx's, and an error would stop
  valid code. One that cannot be evaluated says nothing. The
  namespace-scope ones: CxsCheckTopAsserts. Not yet: a class's members.
  feature-cxx17-static-assert-is-not-checked }
procedure CxsCheckStaticAssert(n: Integer);
var c, k: Integer; v: Int64; oldFailed: Boolean;
begin
  c := CtNA[n];
  if c < 0 then Exit;
  oldFailed := CxtProbeFailed;
  CxtProbeFailed := False;
  Inc(CxtProbe);
  CxsExpr(c);
  Dec(CxtProbe);
  if CxtProbeFailed then begin CxtProbeFailed := oldFailed; Exit; end;
  CxtProbeFailed := oldFailed;
  if CxeEval(c, v) and (v = 0) then
  begin
    k := CtNTok[n];
    if (k >= 0) and (k < CxTokN) then
      writeln(StdErr, 'pascal26: warning: ', CxFiles[CxTokFile[k]], ':', CxTokLine[k],
              ': C++: static assertion failed: ', CtNStr[n])
    else
      writeln(StdErr, 'pascal26: warning: C++: static assertion failed: ', CtNStr[n]);
  end;
end;

{ static_assert n, a member of class template pattern o (template tmpl):
  checked once per instance made from that pattern, its condition cloned
  under the instance's arguments ([temp.inst]/3: the member declarations
  of an implicit instantiation, static_asserts among them).
  template <int N> struct E { static_assert (N > 0); }; E<0> e; is an
  error in g++. An instance made from a partial or explicit
  specialization has that specialization's members, not o's }
{ does argument list l, or a template-id or instance among its type
  arguments, hold a value argument that is an expression still naming
  template parameters (CxsInPatternValueInstance's arguments, one level
  down: Dur<long, R<G<P1::num, P2::num>::value, 1>>) }
function CxsArgsNamePatternValues(l, depth: Integer): Boolean; forward;

{ does node e name a member of such an instance (`ratio<...>::num` of a
  ratio made from G<P1::num, ...>::value: libstdc++'s typename __r::type) }
function CxsNodeNamesPatternInstance(e, depth: Integer): Boolean;
var k, d, c, u: Integer;
begin
  Result := False;
  if (e < 0) or (depth > 32) then Exit;
  if CtNKind[e] = cnkName then begin
    d := CtNDecl[e];
    if (d >= 0) and (CtDScope[d] >= 0) and (CtSKind[CtDScope[d]] = cskClass) then begin
      c := CtSOwner[CtDScope[d]];
      if (c >= 0) and (CtDTArgs[c] >= 0) and CxsArgsNamePatternValues(CtDTArgs[c], depth + 1) then begin Result := True; Exit; end;
    end;
    if CtNType2[e] >= 0 then begin
      u := CtUnqual(CtNType2[e]);
      if (CtTKind[u] = ctkSpecial) and CxsArgsNamePatternValues(CtTList[u], depth + 1) then begin Result := True; Exit; end;
      if (CtTKind[u] = ctkClass) and (CtTDecl[u] >= 0) and (CtDTArgs[CtTDecl[u]] >= 0) and
         CxsArgsNamePatternValues(CtDTArgs[CtTDecl[u]], depth + 1) then begin Result := True; Exit; end;
    end;
  end;
  if CxsNodeNamesPatternInstance(CtNA[e], depth + 1) or CxsNodeNamesPatternInstance(CtNB[e], depth + 1) or
     CxsNodeNamesPatternInstance(CtNC[e], depth + 1) then begin Result := True; Exit; end;
  k := CtNKid[e];
  while k >= 0 do begin
    if CxsNodeNamesPatternInstance(k, depth + 1) then begin Result := True; Exit; end;
    k := CtNNext[k];
  end;
end;

function CxsArgsNamePatternValues(l, depth: Integer): Boolean;
var i, a, u: Integer;
begin
  Result := False;
  if (l < 0) or (depth > 8) then Exit;
  for i := 0 to CtListLen(l) - 1 do begin
    a := CtListAt(l, i);
    if a < 0 then Continue;
    if (CtAKind[a] = 2) and (CtADecl[a] < 0) and (CtANode[a] >= 0) and
       not CxtLiteralNode(CtANode[a]) and
       (CxsNodeDependent(CtANode[a], 0) or CxsNodeNamesPatternInstance(CtANode[a], depth + 1)) then begin Result := True; Exit; end;
    if (CtAKind[a] = 1) and (CtAType[a] >= 0) then begin
      u := CtUnqual(CtAType[a]);
      if (CtTKind[u] = ctkSpecial) and CxsArgsNamePatternValues(CtTList[u], depth + 1) then begin Result := True; Exit; end;
      if (CtTKind[u] = ctkClass) and (CtTDecl[u] >= 0) and (CtDTArgs[CtTDecl[u]] >= 0) and
         CxsArgsNamePatternValues(CtDTArgs[CtTDecl[u]], depth + 1) then begin Result := True; Exit; end;
      { a unique type partial ordering synthesized for a parameter
        (CxtAtLeastAsSpecialized, CxtSpecAtLeast0): duration<long,
        __synth9> was made there and its period assert warned }
      if (CtTKind[u] = ctkClass) and (CtTDecl[u] >= 0) and (CtDScope[CtTDecl[u]] < 0) and
         (Copy(CtDName[CtTDecl[u]], 1, 7) = '__synth') then begin Result := True; Exit; end;
    end;
  end;
end;

procedure CxsCheckInstAsserts(n, o, tmpl: Integer);
var i, c, sargs, spec, pushed, a, save, base: Integer; failed: Boolean;
begin
  { a condition with a call in it is left alone, as CxiNode0 leaves an
    if constexpr's: its calls are not resolved in the clone, and
    std::ratio_less's `__are_both_ratios<_R1, _R2> ()` substituted _R1
    without end (row member_templates_of_a_concrete_specialization) }
  if CxiHasCall(CtNA[n], 0) then Exit;
  save := CxsScope;
  for i := 0 to CxtSpecN - 1 do begin
    if CxtSpecTmpl[i] <> tmpl then Continue;
    c := CxtSpecDecl[i];
    if (c < 0) or (CtDPattern[c] <> tmpl) or (CtDInner[c] < 0) or (CtDTArgs[c] < 0) then Continue;
    if CxtArgsDependent(CtDTArgs[c]) then Continue;
    { an instance made under a pattern's unbound parameters is no real
      one: its assert is not checked (libstdc++ chrono.h:519 warned for
      common_type's duration<..., ratio<__static_gcd<...>::value, ...>>) }
    if CxsArgsNamePatternValues(CtDTArgs[c], 0) then Continue;
    { an instance only a declaration's signature named is one g++ never
      makes: llvm's ArrayRef<const uint8_t> (const std::vector<T, A> &)
      names std::vector<const unsigned char>, whose value_type assert
      fails (CodeGen/Analysis.cpp and most llvm units warned) }
    if not CxtInstanceWanted(c) then Continue;
    failed := CxtSubstFailed;
    sargs := -1;
    spec := CxtChooseSpec(tmpl, CtDTArgs[c], sargs);
    CxtSubstFailed := failed;
    if spec <> -1 then Continue;
    base := CxtCtxBase;
    CxtCtxBase := CxtCtxN;
    pushed := CxtPushEnclosing(CtDScope[tmpl]);
    CxtPushCtx(CxtParams(tmpl), CtDTArgs[c]);
    CxiBaseScope := CtDInner[o];
    a := CtNode(cnkStaticAssert, CtNTok[n]);
    CtNA[a] := CxiNodeFresh(CtNA[n]);
    CtNStr[a] := CtNStr[n];
    CxiBaseScope := -1;
    CxsScope := CtDInner[c];
    if not CxtSubstFailed then CxsCheckStaticAssert(a);
    CxsScope := save;
    CxtPopCtx;
    while pushed > 0 do begin CxtPopCtx; Dec(pushed); end;
    CxtCtxBase := base;
    CxtSubstFailed := failed;
  end;
end;

{ the namespace-scope static_asserts (CpTopAsserts), each looked up in the
  scope it was written in; one inside a template (a dependent condition)
  is left alone, except a direct member of a class template, checked per
  instance (CxsCheckInstAsserts) }
procedure CxsCheckTopAsserts;
var n, k, save, o: Integer; inT: Boolean;
begin
  if CpTopAsserts < 0 then Exit;
  save := CxsScope;
  Inc(CxeAssertCheckN);
  n := CtNKid[CpTopAsserts];
  while n >= 0 do begin
    inT := False;
    k := CtNScope[n];
    while k >= 0 do begin
      if CtSKind[k] = cskTemplate then inT := True;
      k := CtSParent[k];
    end;
    if not inT and (CtNKind[n] = cnkStaticAssert) then begin
      if CtNScope[n] >= 0 then CxsScope := CtNScope[n];
      CxsCheckStaticAssert(n);
      CxsScope := save;
    end;
    k := CtNScope[n];
    if inT and (CtNKind[n] = cnkStaticAssert) and (k >= 0) and (CtSKind[k] = cskClass) then begin
      o := CtSOwner[k];
      if (o >= 0) and (CtDScope[o] >= 0) and (CtSKind[CtDScope[o]] = cskTemplate) and
         (CtSOwner[CtDScope[o]] >= 0) and (CtDPattern[CtSOwner[CtDScope[o]]] = o) then
        CxsCheckInstAsserts(n, o, CtSOwner[CtDScope[o]]);
    end;
    n := CtNNext[n];
  end;
  Dec(CxeAssertCheckN);
  CxsScope := save;
end;

procedure CxsStmt(n: Integer);
var k, k2, d, save, t, rt: Integer; cv: Int64;
begin
  if n < 0 then Exit;
  case CtNKind[n] of
    cnkCompound:
      begin
        save := CxsScope;
        if CtNScope[n] >= 0 then CxsScope := CtNScope[n];
        k := CtNKid[n];
        while k >= 0 do begin CxsStmt(k); k := CtNNext[k]; end;
        CxsScope := save;
      end;
    cnkExprStmt:
      if CtNA[n] >= 0 then CxsExpr(CtNA[n]);
    cnkRangeFor:
      begin
        save := CxsScope;
        if CtNScope[n] >= 0 then CxsScope := CtNScope[n];
        CxsRangeFor(n);
        CxsScope := save;
      end;
    cnkTry:
      begin
        CxsStmt(CtNB[n]);
        k := CtNKid[n];
        while k >= 0 do
        begin
          { a handler: its parameter lives in the handler's own block scope }
          save := CxsScope;
          if (CtNDecl[k] >= 0) and (CtDScope[CtNDecl[k]] >= 0) then
          begin
            CxsScope := CtDScope[CtNDecl[k]];
            CtNType[k] := CtDType[CtNDecl[k]];
          end;
          CxsStmt(CtNB[k]);
          CxsScope := save;
          k := CtNNext[k];
        end;
      end;
    cnkDeclStmt:
      begin
        k := CtNKid[n];
        while k >= 0 do
        begin
          if CtNKind[k] = cnkVarDecl then CxsVarDecl(k)
          else if CtNKind[k] = cnkStaticAssert then CxsCheckStaticAssert(k);
          k := CtNNext[k];
        end;
      end;
    cnkVarDecl: CxsVarDecl(n);
    cnkIf:
      begin
        save := CxsScope;
        if CtNScope[n] >= 0 then CxsScope := CtNScope[n];
        k := CtNKid[n];
        while k >= 0 do begin CxsStmt(k); k := CtNNext[k]; end;
        CxsCondExpr(CtNA[n]);
        { if constexpr ([stmt.if]/2): the discarded branch is not
          instantiated, so not analysed nor emitted (vector's
          _M_realloc_append under _S_use_relocate()) }
        if CtNIVal[n] = 1 then
        begin
          CxeWhy := '';
          if CxeEval(CtNA[n], cv) then
          begin
            if cv <> 0 then CtNC[n] := -1 else CtNB[n] := -1;
          end
          { PXXDBG=cxe.why: the condition that kept both branches, and why }
          else if PxxDbgEnabled('cxe.why') then
            writeln(StdErr, '[cxe.why] if constexpr at token ', CtNTok[n], ': ', CxeWhy);
        end;
        CxsStmt(CtNB[n]);
        CxsStmt(CtNC[n]);
        CxsScope := save;
      end;
    cnkWhile:
      begin
        save := CxsScope;
        if CtNScope[n] >= 0 then CxsScope := CtNScope[n];
        CxsCondExpr(CtNA[n]);
        CxsStmt(CtNB[n]);
        CxsScope := save;
      end;
    cnkDo:
      begin
        CxsStmt(CtNB[n]);
        CxsCondExpr(CtNA[n]);
      end;
    cnkFor:
      begin
        save := CxsScope;
        if CtNScope[n] >= 0 then CxsScope := CtNScope[n];
        k := CtNKid[n];
        while k >= 0 do begin CxsStmt(k); k := CtNNext[k]; end;
        CxsCondExpr(CtNA[n]);
        if CtNC[n] >= 0 then CxsExpr(CtNC[n]);
        CxsStmt(CtNB[n]);
        CxsScope := save;
      end;
    cnkSwitch:
      begin
        save := CxsScope;
        if CtNScope[n] >= 0 then CxsScope := CtNScope[n];
        { switch (T x = e): the declaration is an init-statement and the
          condition is x (gcc tree-ssa-alias `switch (auto fn = ...)`) }
        if (CtNA[n] >= 0) and (CtNKind[CtNA[n]] = cnkDeclStmt) then
        begin
          d := CtNA[n];
          k := CtNKid[d];
          while (k >= 0) and (CtNNext[k] >= 0) do k := CtNNext[k];
          if (k >= 0) and (CtNDecl[k] >= 0) then
          begin
            CtNNext[d] := -1;
            if CtNKid[n] < 0 then CtNKid[n] := d
            else begin
              k2 := CtNKid[n];
              while CtNNext[k2] >= 0 do k2 := CtNNext[k2];
              CtNNext[k2] := d;
            end;
            CtNA[n] := CxsSynName(CtNDecl[k], CtNTok[d]);
          end;
        end;
        k := CtNKid[n];
        while k >= 0 do begin CxsStmt(k); k := CtNNext[k]; end;
        CxsExpr(CtNA[n]);
        { a class condition converts to an integer or enum ([stmt.switch]/2):
          gcc'''s `switch (mode)` on a scalar_float_mode switched on the
          struct itself, so default_libgcc_floating_mode_supported_p said no
          to SFmode and cc1 built no _Float32/64/128 types }
        if CxsIsClassT(CtUnqual(CtNonRef(CtNType[CtNA[n]]))) then CxsClassToScalar(CtNA[n], CtTBuiltin[ctbLong]);
        CxsDecay(CtNA[n]);
        if CxsIsScalarArith(CtNType[CtNA[n]]) then CxsConvert(CtNA[n], CxsPromote(CtNType[CtNA[n]]));
        CxsStmt(CtNB[n]);
        CxsScope := save;
      end;
    cnkCase:
      begin
        CxsExpr(CtNA[n]);
        if CtNC[n] >= 0 then CxsExpr(CtNC[n]);
        CxsStmt(CtNB[n]);
      end;
    cnkDefault, cnkLabeled:
      CxsStmt(CtNB[n]);
    cnkReturn:
      if (CtNA[n] < 0) and CxsIsAutoRet(CxsFuncRet(CtDType[CxsFn])) then
        CxsSetRet(CtTBuiltin[ctbVoid])
      else if CtNA[n] >= 0 then
      begin
        rt := CxsFuncRet(CtDType[CxsFn]);
        t := CtNA[n];
        if CtNKind[t] = cnkInitList then
        begin
          if CxsIsClassT(CtUnqual(rt)) then CxsInitListTo(t, rt)
          else if CtNKid[t] >= 0 then
          begin
            CtNA[n] := CtNKid[t];
            CxsExpr(CtNA[n]);
            CxsConvert(CtNA[n], rt);
          end;
        end
        else
        begin
          { decltype(auto) tells `return (x);` from `return x;` }
          CxsRetParen := (CtNKind[t] = cnkComma) and (CtNIVal[t] = 1);
          CxsExpr(t);
          if CxsIsAutoRet(rt) then rt := CxsDeduceRet(t, rt);
          if not CxsIsVoid(rt) then
          begin
            { not to a class: its constructor may take the array itself
              (llvm StringLiteral's `template <N> StringLiteral (const char
              (&)[N])`: `return "x";` in a member had no viable one) }
            if not CtIsRef(rt) and not CxsIsClassT(CtUnqual(rt)) then CxsDecay(t);
            if CxsIsClassT(CtUnqual(rt)) and (CtNCat[t] = ccLvalue) and (CtNKind[t] = cnkName) and
               (CtNDecl[t] >= 0) and (CtDKind[CtNDecl[t]] <> cdkField) and not CtIsRef(CtDType[CtNDecl[t]]) and
               CxsAutomaticVar(CtNDecl[t]) and
               ((CtUnqual(CtNType[t]) = CtUnqual(rt)) or CxsIsClassT(CtUnqual(CtNType[t]))) then
            begin
              { return of a local: moved (copy elision is the emitter's). A
                local of another class type is moved into the return type's
                converting constructor too ([class.copy.elision]/3, CWG1579:
                `return arr;` with arr a unique_ptr<json::array> and the
                function's unique_ptr<json::value>, gcc timevar.cc), and a
                local of a derived class into the base's move constructor:
                g++ applies P1825 in C++17 mode too. }
              CtNCat[t] := ccXvalue;
            end;
            CxsConvert(t, rt);
          end;
        end;
      end;
    cnkAsm:
      begin
        { an extended asm's operand expressions (an output stays an lvalue) }
        k := CtNKid[n];
        while k >= 0 do
        begin
          if CtNA[k] >= 0 then
          begin
            CxsExpr(CtNA[k]);
            if CtNIVal[k] = 2 then CxsDecay(CtNA[k]);
          end;
          k := CtNNext[k];
        end;
      end;
    cnkStaticAssert: CxsCheckStaticAssert(n);
    cnkBreak, cnkContinue, cnkGoto:
      ;
  else
    CxsError(n, 'this statement is not supported by the C++17 frontend yet (node kind ' + CtIntS(CtNKind[n]) + ')');
  end;
end;

{ ---------------------------------------------------------------- functions }

{ the field called name in an anonymous union or struct member of the
  class scope sc, nested ones too, or -1 (`usage_info () : flag_word (0)`
  with flag_word in an anonymous union, gcc gimple-ssa-backprop) }
function CxsAnonFieldIn(sc: Integer; const name: AnsiString; depth: Integer): Integer;
var m, d: Integer;
begin
  Result := -1;
  if (sc < 0) or (depth > 16) then Exit;
  m := CtSFirst[sc];
  while m >= 0 do
  begin
    if ((CtDKind[m] = cdkClass) or (CtDKind[m] = cdkUnion)) and (CpAnonMemberField(m) >= 0) and
       (CtDInner[m] >= 0) then
    begin
      d := CtLookupHere(CtDInner[m], name);
      while (d >= 0) and (CtDKind[d] <> cdkField) do d := CtDShadow[d];
      if d < 0 then d := CxsAnonFieldIn(CtDInner[m], name, depth + 1);
      if d >= 0 then begin Result := d; Exit; end;
    end;
    m := CtDNextInScope[m];
  end;
end;

procedure CxsMemInits(f, body: Integer);
var l, i, mi, cls, d, k, bt: Integer;
begin
  l := CxsKids(CtNList[body]);   { a cnkCompound of cnkMemInit }
  cls := CxsThisCls;
  for i := 0 to CtListLen(l) - 1 do
  begin
    mi := CtListAt(l, i);
    k := CtNKid[mi];
    while k >= 0 do begin CxsExpr(k); k := CtNNext[k]; end;
    if CtNType2[mi] >= 0 then
    begin
      { a base (or a delegating constructor) }
      { a template-id base (`function_summary<thunk_info *> (table, ggc)`,
        `auto_vec <cpp_string> (alloc)`): the instance it names }
      bt := CtUnqual(CxsResolveT(CtNType2[mi]));
      if not CxsIsClassT(bt) then begin CxsError(mi, 'a mem-initializer names a non-class'); Exit; end;
      CtNType2[mi] := bt;
      { a braced base initializer is list-initialization: an aggregate base
        takes its members from the list (atomic_flag's
        `__atomic_flag_base{ _S_init(__i) }`) }
      if CtNIVal[mi] = 1 then begin
        k := CxsClone(mi);
        CtNKind[k] := cnkInitList;
        CtNType[k] := -1;
        CxsInitListTo(k, bt);
        CtNA[mi] := k;
        Continue;
      end;
      CtNA[mi] := CxsConstructNode(CtNTok[mi], CtTDecl[bt], CxsKids(mi), True);
      Continue;
    end;
    d := CtLookupHere(CtDInner[cls], CtNStr[mi]);
    while (d >= 0) and (CtDKind[d] <> cdkField) and (CtDKind[d] <> cdkClass) and (CtDKind[d] <> cdkTypedef) do
      d := CtDShadow[d];
    if d < 0 then d := CxsAnonFieldIn(CtDInner[cls], CtNStr[mi], 0);
    if d < 0 then
    begin
      d := CpLookupIn(CtDInner[cls], CtNStr[mi]);
      if (d >= 0) and CpDeclIsType(d) then
      begin
        bt := CtUnqual(CtDType[d]);
        if (CtDKind[d] = cdkClass) then bt := CtTyClass(d);
        CtNType2[mi] := bt;
        CtNA[mi] := CxsConstructNode(CtNTok[mi], CtTDecl[bt], CxsKids(mi), True);
        Continue;
      end;
      CxsError(mi, '`' + CtNStr[mi] + '` is not a member of `' + CtDName[cls] + '`');
    end;
    if (CtDKind[d] = cdkClass) or (CtDKind[d] = cdkTypedef) then
    begin
      if CtDKind[d] = cdkClass then bt := CtTyClass(d) else bt := CtUnqual(CtDType[d]);
      CtNType2[mi] := bt;
      CtNA[mi] := CxsConstructNode(CtNTok[mi], CtTDecl[bt], CxsKids(mi), True);
      Continue;
    end;
    CtNDecl[mi] := d;
    k := CxsClone(mi);
    CtNKind[k] := cnkInitList;   { the parenthesized/braced arguments }
    CtNType[k] := -1;
    if CtNIVal[mi] = 1 then CtNA[mi] := CxsInit(d, 3, k, CtNTok[mi])
    else CtNA[mi] := CxsInit(d, 2, k, CtNTok[mi]);
  end;
end;

var CxsFnDone: array of Byte;   { 1 = being analysed, 2 = analysed }

procedure CxsFunction(f: Integer);
var body, saveFn, saveCls, saveCv, saveScope, i, saveUneval, sHold, sBase: Integer; saveAddr: Boolean;
begin
  body := CtDBody[f];
  if body < 0 then Exit;
  if f >= Length(CxsFnDone) then
  begin
    i := Length(CxsFnDone);
    SetLength(CxsFnDone, CtDN + CtDN div 2 + 1024);
    while i < Length(CxsFnDone) do begin CxsFnDone[i] := 0; Inc(i); end;
  end;
  if CxsFnDone[f] <> 0 then Exit;
  CxsFnDone[f] := 1;
  CtDType[f] := CxsResolveT(CtDType[f]);
  if CxsMemberScopeClass(f) >= 0 then CxsPrepClass(CxsMemberScopeClass(f));
  if CtDInner[f] >= 0 then
  begin
    saveFn := CtSFirst[CtDInner[f]];
    while saveFn >= 0 do
    begin
      if CtDKind[saveFn] = cdkParam then begin
        CtDType[saveFn] := CxsResolveT(CtDType[saveFn]);
        { a member alias template of the class's pattern, taken as the
          instance's (clang DynamicRecursiveASTVisitor.h's MaybeConst<Stmt> *S) }
        if CxoHasSpecial(CtDType[saveFn]) and not CxtDependent(CtDType[saveFn]) then
          CtDType[saveFn] := CxsResolveT(CxoInstanceAlias(CtDType[saveFn], f));
      end;
      saveFn := CtDNextInScope[saveFn];
    end;
  end;
  saveFn := CxsFn; saveCls := CxsThisCls; saveCv := CxsThisCv; saveScope := CxsScope;
  { a body is never an unevaluated operand, though its return type may be
    deduced from inside one: std::__invoke_result's
    decltype (std::__invoke (...)) analysed a [this] generic lambda's
    operator()<int> first, and its `k` stayed a bare field name in the C
    (std::variant's copy assignment, whose visitor writes this->...) }
  saveUneval := CxsUneval; saveAddr := CxsAddrMember;
  sHold := CxsHoldN; sBase := CxsHoldBase;
  if CxsIsUsed(f) then CxsHoldBase := CxsHoldN
  else if saveUneval > 0 then begin CxsHoldBase := CxsHoldN; CxsHoldPush(f); end
  else if CxsHoldN > CxsHoldBase then CxsHoldPush(f);
  CxsUneval := 0; CxsAddrMember := False;
  CxsFn := f;
  CxsThisCls := -1;
  CxsThisCv := 0;
  if CxsIsNonStaticMember(f) or ((CtDFlags[f] and (cdfCtor or cdfDtor)) <> 0) then
  begin
    CxsThisCls := CxsMemberScopeClass(f);
    if CtDType[f] >= 0 then CxsThisCv := CtTCv[CtDType[f]];
  end;
  if CtDInner[f] >= 0 then CxsScope := CtDInner[f] else CxsScope := CtDScope[f];
  if (CtNKind[body] = cnkCompound) and (CtNScope[body] >= 0) then CxsScope := CtNScope[body];
  if (CtNKind[body] = cnkCompound) and (CtNList[body] >= 0) then CxsMemInits(f, body);
  if CtDInner[f] >= 0 then CxsScope := CtDInner[f];
  CxsStmt(body);
  if CxsIsAutoRet(CxsFuncRet(CtDType[f])) then CxsSetRet(CtTBuiltin[ctbVoid]);
  CxsFnDone[f] := 2;
  CxsFn := saveFn; CxsThisCls := saveCls; CxsThisCv := saveCv; CxsScope := saveScope;
  CxsUneval := saveUneval; CxsAddrMember := saveAddr;
  CxsHoldN := sHold; CxsHoldBase := sBase;
end;

{ is d inside a template (so analysed only per instance)? An explicit
  specialization's `template <>` scope declares no parameters and does not
  count: `template <> struct isi<int> { static constexpr bool value = true; };`
  is an ordinary class, and its members are emitted }
function CxsIsTemplated(d: Integer): Boolean;
var s, p: Integer; hasParam: Boolean;
begin
  { a friend defined in a class template: per instance (CxtInstFriends) }
  Result := CxtIsPatternFriend(d);
  if Result then Exit;
  { a friend function template defined in a (non-template) class: declared
    into the namespace, so its template-parameter scope is not on its scope
    chain (llvm VersionTuple.h's `template <typename HasherT, endianness E>
    friend void addHash (HashBuilder<HasherT, E> &, const VersionTuple &)`,
    analysed as plain code: "member access on a non-class") }
  if (CtDKind[d] = cdkFunc) and ((CtDFlags[d] and cdfFriend) <> 0) and (CtDTParams[d] >= 0) and
     (CtListLen(CtDTParams[d]) > 0) and (CtDTArgs[d] < 0) and ((CtDFlags[d] and cdfInstantiated) = 0) then
  begin
    Result := True;
    Exit;
  end;
  s := CtDScope[d];
  while s >= 0 do
  begin
    { a member of a class template instance is concrete, wherever the
      instance is scoped (base<int>::St<int>, an instance of a member
      template, sits in that template's parameter scope) }
    if (CtSKind[s] = cskClass) and (CtSOwner[s] >= 0) and ((CtDFlags[CtSOwner[s]] and cdfInstantiated) <> 0) then Exit;
    if CtSKind[s] = cskTemplate then
    begin
      hasParam := False;
      p := CtSFirst[s];
      while (p >= 0) and not hasParam do
      begin
        if (CtDKind[p] = cdkTTypeParm) or (CtDKind[p] = cdkTValueParm) or (CtDKind[p] = cdkTTmplParm) then
          hasParam := True;
        p := CtDNextInScope[p];
      end;
      if hasParam then begin Result := True; Exit; end;
    end;
    { a class defined out of its enclosing class (`template <typename F>
      struct FC::TS<F, int> { ... }`, libstdc++'s __future_base::_Task_state
      partial specialization): its scope's parent is FC's, and the template
      header is its second parent (CpSetAlt). Its members were analysed as
      plain code (`F + int`: "invalid operands"; packaged_task) }
    if (CtSKind[s] = cskClass) and (s < Length(CpAltOf)) and (CpAltOf[s] >= 0) and
       (CtSKind[CpAltOf[s]] = cskTemplate) then
    begin
      p := CtSFirst[CpAltOf[s]];
      while p >= 0 do
      begin
        if (CtDKind[p] = cdkTTypeParm) or (CtDKind[p] = cdkTValueParm) or (CtDKind[p] = cdkTTmplParm) then
        begin
          Result := True;
          Exit;
        end;
        p := CtDNextInScope[p];
      end;
    end;
    s := CtSParent[s];
  end;
end;

{ a call's result type: an `auto` function's, deduced from its body first }
function CxsCallRet(f: Integer): Integer;
var kinds, decls: array of Integer;
begin
  if CxsIsAutoRet(CxsFuncRet(CtDType[f])) and not CxsIsTemplated(f) then
  begin
    { the caller's resolution is kept: analysing the body resolves calls
      of its own, refilling CxoConvKind, which the caller's CxsCallArgs
      then read past its end (std::variant's index(), whose body
      instantiates _Traits' fold-initialized statics) }
    kinds := Copy(CxoConvKind, 0, Length(CxoConvKind));
    decls := Copy(CxoConvDecl, 0, Length(CxoConvDecl));
    if (CtDBody[f] < 0) and (CtDPattern[f] >= 0) then CxtInstantiateFunc(f);
    if (f < Length(CxsFnDone)) and (CxsFnDone[f] = 1) then
      CxsError(-1, '`' + CtDName[f] + '` is used before its return type is deduced');
    CxsFunction(f);
    CxoConvKind := kinds;
    CxoConvDecl := decls;
  end;
  Result := CxsFuncRet(CtDType[f]);
end;

procedure CxsVarInit(d: Integer);
var k: Integer;
begin
  { once: run on use (CxsDeduceAutoOnUse) and again from the worklist, the
    second would convert the converted initializer again }
  if d >= Length(CxsVarInitDone) then begin
    k := Length(CxsVarInitDone);
    SetLength(CxsVarInitDone, CtDN + CtDN div 2 + 1024);
    while k < Length(CxsVarInitDone) do begin CxsVarInitDone[k] := False; k := k + 1; end;
  end;
  if CxsVarInitDone[d] then Exit;
  CxsVarInitDone[d] := True;
  CxsFn := -1;
  CxsThisCls := -1;
  CxsScope := CtDScope[d];
  CtDBody[d] := CxsInit(d, 1, CtDBody[d], CtDTok[d]);
end;

{ `vec() = default;` / `~vec() = default;`: an empty body, with the
  prologue (bases, members, default member initializers) and the epilogue an
  implicit one has. Neither was ever emitted: an undefined _ZN3vecC1Ev
  (std::vector's own default constructor). A defaulted copy or move is the
  emitter's (CxgDefaultedSpecial). }
procedure CxsSynthDefaulted(d: Integer);
begin
  if (d >= 0) and (CtDKind[d] = cdkFunc) and (CtDBody[d] < 0) and ((CtDFlags[d] and cdfDefaulted) <> 0) and
     (((CtDFlags[d] and cdfDtor) <> 0) or (((CtDFlags[d] and cdfCtor) <> 0) and (CxoRequired(d) = 0))) then
    CtDBody[d] := CtNode(cnkCompound, CtDTok[d]);
end;

{ the main file's functions and namespace-scope variables, then whatever
  they use (headers' inline functions only when called) }
{ the constexpr evaluator's hook: constexpr function f analysed before
  it is evaluated (not in a SFINAE probe, whose errors are swallowed) }
procedure CxsAnalyseConstexpr(f: Integer);
var fn, cls, sc, un: Integer;
begin
  { a constexpr object: its constructor chosen before its fields are read
    (`inline constexpr in_place_t in_place { };`, named by a constant
    optional's initializer before anything else used it) }
  if (f >= 0) and (CtDKind[f] = cdkVar) then begin
    if (CxtProbe > 0) or ((CtDFlags[f] and cdfConstexpr) = 0) or (CtDBody[f] < 0) or (CtDScope[f] < 0) or
       (CtDType[f] < 0) or not (CtSKind[CtDScope[f]] in [cskNamespace, cskClass]) or
       not CxsIsClassT(CtUnqual(CtDType[f])) or CxsIsTemplated(f) then Exit;
    fn := CxsFn; cls := CxsThisCls; sc := CxsScope; un := CxsUneval;
    CxsUneval := 0;
    CxsVarInit(f);
    CxsFn := fn; CxsThisCls := cls; CxsScope := sc; CxsUneval := un;
    Exit;
  end;
  if (f < 0) or (CxtProbe > 0) or (CtDKind[f] <> cdkFunc) or (CtDBody[f] < 0) then Exit;
  if (CtDFlags[f] and cdfConstexpr) = 0 then Exit;
  if CxsIsTemplated(f) then Exit;
  if (f < Length(CxsFnDone)) and (CxsFnDone[f] <> 0) then Exit;
  CxsFunction(f);
end;

{ the constant evaluator's second hook: a variable template's
  specialization whose initializer would not evaluate unanalysed (a call
  to a function template still to deduce, llvm BitmaskEnum.h's BitWidth<E>
  = bitWidth (uint64_t {to_underlying (E::LLVM_BITMASK_LARGEST_ENUMERATOR)}))
  analysed now, so its calls are resolved. A class layout asks for a
  bit-field width before sema reaches the specialization: clang Type.h's
  `unsigned Dependence : llvm::BitWidth<TypeDependence>` was width 0 and
  the member was gone }
function CxsVarInitDoneOf(v: Integer): Boolean;
begin
  Result := (v >= 0) and (v < Length(CxsVarInitDone)) and CxsVarInitDone[v];
end;

procedure CxsAnalyseVarSpec(v: Integer);
var fn, cls, sc, un: Integer;
begin
  if (v < 0) or (CxtProbe > 0) or (CtDKind[v] <> cdkVar) or (CtDBody[v] < 0) or (CtDPattern[v] < 0) or
     (CtDScope[v] < 0) or CxsIsTemplated(v) then Exit;
  if (v < Length(CxsVarInitDone)) and CxsVarInitDone[v] then Exit;
  fn := CxsFn; cls := CxsThisCls; sc := CxsScope; un := CxsUneval;
  CxsUneval := 0;
  CxsVarInit(v);
  CxsFn := fn; CxsThisCls := cls; CxsScope := sc; CxsUneval := un;
end;

{ the initializer `C d;` stands for, C's default constructor chosen by
  overload resolution as `C d {};` chooses it; -1 when there is none to choose }
function CxsDefaultOf(d: Integer): Integer;
var fn, cls, sc, un: Integer;
begin
  Result := -1;
  if CxtProbe = 0 then CxsCtadVar(d);
  if (CxtProbe > 0) or (CtDScope[d] < 0) or CxsIsTemplated(d) or not CxsIsClassT(CtUnqual(CtDType[d])) then Exit;
  fn := CxsFn; cls := CxsThisCls; sc := CxsScope; un := CxsUneval;
  CxsFn := -1; CxsThisCls := -1; CxsScope := CtDScope[d]; CxsUneval := 0;
  Result := CxsInit(d, 1, CtNode(cnkInitList, CtDTok[d]), CtDTok[d]);
  CxsFn := fn; CxsThisCls := cls; CxsScope := sc; CxsUneval := un;
end;

var
  CxsWorkPos: Integer = 0;   { the worklist is analysed up to here }

{ analyse everything marked used and not analysed yet; the emitter calls it
  again, since emitting (an implicit constructor, a vtable) can use more }
{ is d a member of a class instance one of whose value arguments is an
  expression still naming template parameters (`G<P1::num, P1::num>`
  made while a partial specialization's alias was substituted with P1
  unbound): that instance is no real one. Its static member's
  initializer `B == 0 ? A : G<B, A % B>::value` made another such G, and
  that one another, without end (libstdc++ chrono's common_type of two
  durations, std::ratio over __static_gcd) }
function CxsInPatternValueInstance(d: Integer): Boolean;
var c, l, i, a: Integer;
begin
  Result := False;
  if (CtDScope[d] < 0) or (CtSKind[CtDScope[d]] <> cskClass) then Exit;
  c := CtSOwner[CtDScope[d]];
  if (c < 0) or (CtDTArgs[c] < 0) then Exit;
  l := CtDTArgs[c];
  for i := 0 to CtListLen(l) - 1 do begin
    a := CtListAt(l, i);
    if (a >= 0) and (CtAKind[a] = 2) and (CtADecl[a] < 0) and (CtANode[a] >= 0) and
       not CxtLiteralNode(CtANode[a]) and CxsNodeDependent(CtANode[a], 0) then begin
      Result := True; Exit;
    end;
  end;
end;

procedure CxsDrain;
var d: Integer;
begin
  while CxsWorkPos < CxsWorkN do
  begin
    d := CxsWork[CxsWorkPos];
    Inc(CxsWorkPos);
    if CxsIsTemplated(d) then Continue;
    if CxsInPatternValueInstance(d) then Continue;
    CxsSynthDefaulted(d);
    if ((CtDKind[d] = cdkFunc) or (CtDKind[d] = cdkVar)) and (CtDBody[d] < 0) and (CtDPattern[d] >= 0) then
    begin
      { a function template specialization or a class template instance's
        member: its body, instantiated on use }
      CxtWhy := '';
      CxtNoDefinition := False;
      if not CxtInstantiateFunc(d) and (CxtWhy <> '') and not CxtNoDefinition then
        CxsError(-1, 'cannot instantiate ' + CtDName[d] + ': ' + CxtWhy);
    end;
    if (CtDKind[d] = cdkFunc) and (CtDBody[d] >= 0) then CxsFunction(d)
    else if (CtDKind[d] = cdkVar) and (CtDBody[d] >= 0) and (CtDScope[d] >= 0) and
            ((CtSKind[CtDScope[d]] = cskNamespace) or (CtSKind[CtDScope[d]] = cskClass)) then
      CxsVarInit(d)
    else if (CtDKind[d] = cdkVar) and (CtDBody[d] < 0) and (CtDScope[d] >= 0) and
            (CtSKind[CtDScope[d]] = cskNamespace) and not CxsIsTemplated(d) then
    begin
      { no initializer: its type all the same, an array bound that is a
        constant expression (gcc tree-streamer.cc
        `unsigned char streamer_mode_table[MAX_MACHINE_MODE];`, emitted as
        `unsigned char cxd16_[];` and so undefined at link) }
      CxsFn := -1;
      CxsThisCls := -1;
      CxsScope := CtDScope[d];
      CtDType[d] := CxsResolveT(CtDType[d]);
    end;
  end;
end;

function CxgDefinedInClass(d: Integer): Boolean; forward;   { cxx_emit.inc }
function CxgDefaultedOutOfLine(d: Integer): Boolean; forward;   { cxx_emit.inc }

{ a definition only this translation unit may give: a function or variable
  with external linkage that is not inline, not constexpr, not a template's
  and not defined in its class. A header holding one would be a duplicate
  at link time, so wherever its tokens say they come from it is this file's.
  gcc's generated insn-*.cc files are mostly `#line N "i386.md"` sections,
  and pxx's preprocessor marks a #line like an include: insn-attrtab.o held
  none of its 65 functions. Only in the program's own files (CxFileLower),
  not system headers }
{ a friend function defined inside its class (implicitly inline): its
  parameter scope's parent is the class, where one defined at namespace
  scope has the namespace }
function CxsFriendDefinedInClass(d: Integer): Boolean;
begin
  Result := (CtDKind[d] = cdkFunc) and ((CtDFlags[d] and cdfFriend) <> 0) and (CtDBody[d] >= 0) and
            (CtDInner[d] >= 0) and (CtSParent[CtDInner[d]] >= 0) and (CtSKind[CtSParent[CtDInner[d]]] = cskClass);
end;

function CxsIsOneDefinition(d: Integer): Boolean;
var f: Int64;
begin
  Result := False;
  if (CtDTok[d] < 0) or (CtDBody[d] < 0) or (CtDPattern[d] >= 0) then Exit;
  if not CxFileLower[CxTokFile[CtDTok[d]]] then Exit;
  f := CtDFlags[d];
  if (f and (cdfInline or cdfConstexpr or cdfImplicit or cdfDefaulted or cdfDeleted or
             cdfInstantiated or cdfExternInst)) <> 0 then Exit;
  { a friend defined in its class is inline; one only declared there and
    defined at namespace scope is not (googletest's MakeAndRegisterTestInfo,
    a friend of TestInfo, defined in gtest.cc that gtest-all.cc includes:
    the object had no definition and ninja_test failed to link) }
  if ((f and cdfFriend) <> 0) and ((CtDInner[d] < 0) or CxsFriendDefinedInClass(d)) then Exit;
  if ((f and cdfStatic) <> 0) and (CxsMemberScopeClass(d) < 0) then Exit;
  if CtDKind[d] = cdkFunc then
  begin
    if CxgDefinedInClass(d) then Exit;
  end
  else
  begin
    { a namespace-scope variable, or a static data member defined out of
      its class; a const one without `extern` has internal linkage }
    if (CtDScope[d] < 0) or (CtSKind[CtDScope[d]] <> cskNamespace) then Exit;
    if (CtDType[d] >= 0) and ((CtTCv[CtDType[d]] and CtCvConst) <> 0) and ((f and cdfExtern) = 0) then Exit;
  end;
  Result := True;
end;

{ explicit instantiation definitions (`template class X<A>;`, `template
  void f (A);`): this unit emits the instance's member functions, or the
  function's specialization, used here or not (gcc rtlanal.cc's
  generic_subrtx_iterator<...>, dumpfile.cc's dump_dec<...>: the cc1 link
  had them undefined) }
procedure CxsExplicitInstances;
var i, t, c, m, d, l, j, tg, targs, spec: Integer;
begin
  for i := 0 to CpDefInstN - 1 do
  begin
    t := CxsResolveT(CpDefInst[i]);
    if (t < 0) or (CtTKind[t] <> ctkClass) then Continue;
    c := CtTDecl[t];
    if (c < 0) or (CtDInner[c] < 0) then Continue;
    CxsPrepClass(c);
    { the class too: its vtable and type_info are this unit's to export
      (CxgVtHome), for the units that see `extern template class` }
    if (CtDFlags[c] and cdfExternInst) = 0 then CtDFlags[c] := CtDFlags[c] or cdfExplicitInst;
    m := CtSFirst[CtDInner[c]];
    while m >= 0 do
    begin
      if (CtDKind[m] = cdkFunc) and ((CtDFlags[m] and (cdfDeleted or cdfImplicit)) = 0) then
      begin
        if (CtDBody[m] < 0) and (CtDPattern[m] >= 0) then CxtInstantiateFunc(m);
        if CtDBody[m] >= 0 then
        begin
          CtDFlags[m] := CtDFlags[m] or cdfExplicitInst;
          CxsMarkUsed(m);
        end;
      end;
      m := CtDNextInScope[m];
    end;
  end;
  for i := 0 to CpFnInstN - 1 do
  begin
    d := CpLookupIn(CpFnInst[i].Scope, CpFnInst[i].Name);
    if d < 0 then Continue;
    l := CxsOverloadSet(d);
    for j := 0 to CtListLen(l) - 1 do
    begin
      tg := CxsTarget(CtListAt(l, j));
      if (CtDKind[tg] <> cdkTemplate) or (CtDPattern[tg] < 0) or (CtDKind[CtDPattern[tg]] <> cdkFunc) then Continue;
      { the explicit arguments as written: `template int plain<S> (int);`
        names T only there, and nothing was deduced, so nothing emitted
        (llvm TableGen optimizeRules<GroupMatcher>: undefined in the
        llvm-tblgen link) }
      targs := CxtDeduceFromType(tg, CpFnInst[i].Args, CxsResolveT(CpFnInst[i].Ty));
      if targs < 0 then Continue;
      spec := CxtSpecialize(tg, targs);
      if spec < 0 then Continue;
      if CtDBody[spec] < 0 then CxtInstantiateFunc(spec);
      if CtDBody[spec] >= 0 then
      begin
        CtDFlags[spec] := CtDFlags[spec] or cdfExplicitInst;
        CxsMarkUsed(spec);
        Break;
      end;
    end;
  end;
end;

{ the alignment an alignas operand e of an instance's member asks, e
  analysed in scope first (CxtAlignEval); 0 for none }
{ the variables an analysed expression names get their initializers
  analysed (CxsVarInit), and theirs: the evaluator reads them as sema
  leaves them (`alignas (Align)`, Align = std::max ({alignof (T),
  alignof (Ts)...}): a braced list sema has not made an initializer_list
  does not fold) }
procedure CxsAlignVarInits(n, depth: Integer);
var d, k, sFn, sCls, sScope: Integer;
begin
  if (n < 0) or (depth > 12) then Exit;
  if (CtNKind[n] = cnkName) and (CtNDecl[n] >= 0) then
  begin
    d := CtNDecl[n];
    { an instance's static member: its initializer instantiated first
      (the evaluator otherwise read the pattern's, unanalysed) }
    if (CtDKind[d] = cdkVar) and (CtDBody[d] < 0) and (CtDPattern[d] >= 0) and
       (CtDBody[CtDPattern[d]] >= 0) then
    begin
      CxtWhy := '';
      CxtNoDefinition := False;
      CxtInstantiateFunc(d);
    end;
    if (CtDKind[d] = cdkVar) and (CtDBody[d] >= 0) and
       ((d >= Length(CxsVarInitDone)) or not CxsVarInitDone[d]) then
    begin
      sFn := CxsFn; sCls := CxsThisCls; sScope := CxsScope;
      CxsVarInit(d);
      CxsFn := sFn; CxsThisCls := sCls; CxsScope := sScope;
      CxsAlignVarInits(CtDBody[d], depth + 1);
    end;
  end;
  CxsAlignVarInits(CtNA[n], depth + 1);
  CxsAlignVarInits(CtNB[n], depth + 1);
  k := CtNKid[n];
  while k >= 0 do begin CxsAlignVarInits(k, depth + 1); k := CtNNext[k]; end;
end;

function CxsAlignEvalIn(e, scope: Integer): Integer;
var save, sc: Integer; v: Int64;
begin
  Result := 0;
  save := CxsScope; sc := CxeScope;
  if scope >= 0 then begin CxsScope := scope; CxeScope := scope; end;
  CxsExpr(e);
  CxsAlignVarInits(e, 0);
  if CxeEval(e, v) and (v > 0) and (v <= 1 shl 28) then Result := v;
  CxsScope := save; CxeScope := sc;
end;

{ is d a namespace-scope object of class type (or an array of them)? Its
  constructor and destructor run whether anything names it or not:
  `static struct A { A () { ... } } a;` was dropped, silently }
function CxsMayConstruct(d: Integer): Boolean;
var t: Integer;
begin
  Result := False;
  if (CtDScope[d] < 0) or (CtSKind[CtDScope[d]] <> cskNamespace) or (CtDType[d] < 0) then Exit;
  t := CtUnqual(CtDType[d]);
  while (t >= 0) and (CtTKind[t] = ctkArray) do t := CtUnqual(CtTSub[t]);
  Result := (t >= 0) and ((CtTKind[t] = ctkClass) or (CtTKind[t] = ctkSpecial));
end;

{ the instances CxtNoteUnfolded kept whose argument is a constant pxx can
  still not evaluate: an error, the instance took it for 0 }
procedure CxsCheckUnfolded;
var i, j, a, f, c, sc, k: Integer; v: Int64;
begin
  i := 0;
  while i < CxtUnfoldedN do
  begin
    c := CxtUnfoldedCls[i];
    for j := 0 to CtListLen(CtDTArgs[c]) - 1 do
    begin
      a := CxtUnfoldedArg(CtListAt(CtDTArgs[c], j));
      if (a < 0) or CxsNodeDependent(CtANode[a], 0) then Continue;
      { a bare name bound to nothing: a member template's own parameter,
        met while its signature was cloned into a class template's
        instance (`template <T N> void set (typename HT::template L<N>::P)`,
        N's type T the class's): that instance is the pattern's and is
        never used; a name really undeclared is reported where it is used.
        It was "not a constant pxx can evaluate: an unbound template
        parameter N" (llvm's PointerSumType::set) }
      if (CtANode[a] >= 0) and (CtNKind[CtANode[a]] = cnkName) and (CtNQual[CtANode[a]] = -1) and
         (CtNDecl[CtANode[a]] < 0) and (CtNTArgs[CtANode[a]] < 0) and (CpLookup(CtNStr[CtANode[a]]) < 0) then Continue;
      CxeWhy := '';
      f := CxtFoldArg(a);
      if f = a then
        CxsError(CtANode[a], 'the value of argument ' + CtIntS(j + 1) + ' of template `' + CtDName[c] +
                 '` is not a constant pxx can evaluate: ' + CxeWhy)
      { it folds now, but the instance was made without it }
      else if (CtAKind[f] = 2) and (CtADecl[f] < 0) and (CtAVal[f] <> 0) then
        CxsError(CtANode[a], 'the value of argument ' + CtIntS(j + 1) + ' of template `' + CtDName[c] +
                 '` was not known where it was needed (' + CtIntS(CtAVal[f]) + ')');
    end;
    Inc(i);
  end;
  { and an alignas whose operand has no value: it asked for nothing }
  for i := 0 to CtDN - 1 do
    if (CtDAlignReq[i] >= 0) and (CtNKind[CtDAlignReq[i]] <> cnkIntLit) and (CxbAlignReq(i) = 0) then
    begin
      a := CtDAlignReq[i];
      if CxsNodeDependent(a, 0) or not CxeArgClosed(a, 0) then Continue;   { a pattern's }
      { ...or of an instance partial ordering made, for a type it
        synthesized (SmallVectorStorage<__synth135, N>, its `alignas (T)`
        the size of an incomplete type: clang Format and Frontend units) }
      if (CtDKind[i] = cdkClass) or (CtDKind[i] = cdkUnion) then c := i
      else if (CtDScope[i] >= 0) and (CtSKind[CtDScope[i]] = cskClass) then c := CtSOwner[CtDScope[i]]
      else c := -1;
      if (c >= 0) and (CtDTArgs[c] >= 0) and CxsArgsNamePatternValues(CtDTArgs[c], 0) then Continue;
      { ...also a local of a function whose signature is dependent: a
        generic lambda's operator () pattern, whose `alignas (XTy)`, with
        `using XTy = decltype (X)` of its auto parameter, has no value
        (llvm InstrProfReader.cpp's BitVector::apply lambda). Its
        instances' copies are folded by layout }
      sc := CtDScope[i];
      k := 0;
      while (sc >= 0) and (k < 256) do begin
        if (CtSKind[sc] = cskFunc) and (CtSOwner[sc] >= 0) and (CtDType[CtSOwner[sc]] >= 0) and
           CtIsDependent(CtDType[CtSOwner[sc]]) then Break;
        sc := CtSParent[sc]; Inc(k);
      end;
      if (sc >= 0) and (k < 256) then Continue;
      sc := CxeScope;
      if CtDScope[i] >= 0 then CxeScope := CtDScope[i];
      CxeWhy := '';
      f := Ord(CxeEval(a, v));
      CxeScope := sc;
      { an instance named with its arguments: which one failed is the clue }
      { an instance whose argument is not complete yet here (MapVector's
        default SmallVector<std::pair<KeyT, ValueT>, 0>, ValueT only
        declared; clang Frontend units): named, never needed complete. A
        use that lays it out reports its own error }
      if (f = 0) and (c >= 0) and ((CtDFlags[c] and cdfInstantiated) <> 0) and
         (Pos('incomplete', CxeWhy) > 0) then Continue;
      { ...also a local of a member function of such an instance:
        std::atomic<T>::load's `alignas (_Tp) unsigned char
        __buf[sizeof (_Tp)]` with T not complete yet (doctest's
        MultiLaneAtomic in every nlohmann json unit). Laid out when the
        function is emitted, which reports its own error }
      if (f = 0) and (c < 0) and (Pos('incomplete', CxeWhy) > 0) then
      begin
        sc := CtDScope[i];
        k := 0;
        while (sc >= 0) and (k < 256) and (CtSKind[sc] <> cskClass) do begin sc := CtSParent[sc]; Inc(k); end;
        if (sc >= 0) and (k < 256) and (CtSOwner[sc] >= 0) and
           ((CtDFlags[CtSOwner[sc]] and cdfInstantiated) <> 0) then Continue;
      end;
      if f = 0 then CxsError(a, 'the alignment of `' + CtTypeStr(CtTyClass(i)) + '` is not a constant pxx can evaluate: ' + CxeWhy);
    end;
end;

{ `extern template class X<A>;` of an instance made before that line:
  `template <> int collate<char>::_M_compare (...) const throw ();` makes
  collate<char>, 1500 lines ahead of libstdc++'s extern template, which the
  parser keeps for instances still to come. Not one this unit defines }
procedure CxsLateExternInstances;
var i, k, c, t: Integer; here: Boolean;
begin
  for i := 0 to CpExternInstN - 1 do
  begin
    c := CxtFindInstance(CtTDecl[CpExternInst[i]], CtTList[CpExternInst[i]]);
    if (c < 0) or ((CtDFlags[c] and cdfInstantiated) = 0) or ((CtDFlags[c] and cdfExternInst) <> 0) then Continue;
    here := False;
    for k := 0 to CpDefInstN - 1 do
    begin
      t := CpDefInst[k];
      if CtTKind[t] = ctkSpecial then
      begin
        if CxtFindInstance(CtTDecl[t], CtTList[t]) = c then here := True;
      end
      else if (CtTKind[t] = ctkClass) and (CtTDecl[t] = c) then here := True;
    end;
    if not here then CtDFlags[c] := CtDFlags[c] or cdfExternInst;
  end;
end;

procedure CxsAnalyze;
var d, i: Integer;
begin
  CxeInstallHooks;   { value template arguments fold under the template context }
  CxeNoexceptHook := @CxsNoexceptIn;    { noexcept(e) met by the constexpr evaluator first }
  CxeCaptureHook := @CxlCaptureK;       { a closure object in a constant expression }
  CxeAnalyseHook := @CxsAnalyseConstexpr;   { a constexpr body analysed before it is evaluated }
  CxeDefaultHook := @CxsDefaultOf;
  CxePrepHook := @CxsPrepClass;   { sizeof(an instance) met by the constexpr evaluator first }
  CxoAddrOfHook := @CxsAddrOfOverload;   { overload-set arguments in overload resolution }
  CxtAddrOfHook := @CxsAddrOfTArg;       { an overload set as a value template argument }
  CxtDecltypeOf := @CxsDecltypeIn;       { decltype(e) in an instantiated body }
  CxtAlignEval := @CxsAlignEvalIn;       { an instance member's alignas operand }
  CxtSpecArgResolve := @CxsResolveT;     { an explicit specialization's argument types }
  CxsLateExternInstances;
  CxtRechainFuncSpecs;   { explicit function specializations on the template of their type }
  CxtRecheckSpecInstances;   { instances made while parsing, before a later explicit specialization }
  SetLength(CxsDone, CtNN_ + CtNN_ div 2 + 1024);
  SetLength(CxsUsed, CtDN + CtDN div 2 + 1024);
  SetLength(CxsUsedBy, CtDN + CtDN div 2 + 1024);
  for i := 0 to Length(CxsDone) - 1 do CxsDone[i] := False;
  for i := 0 to Length(CxsUsed) - 1 do begin CxsUsed[i] := False; CxsUsedBy[i] := -1; end;
  SetLength(CxsUseDepth, Length(CxsUsed));
  for i := 0 to Length(CxsUseDepth) - 1 do CxsUseDepth[i] := 0;
  CxsWorkN := 0;
  { a lambda's members are not roots: CxsLambda analyses them from the
    enclosing function, which they need (captures, the default capture).
    They were roots when the lambda sat in the main file inside a member
    function declared in a header (gcc's rtl-ssa/blocks.cc), and analysing
    operator() first read the capture table of a closure CxsLambda had not
    seen yet }
  { a root: declared in the main file, or defined there (a function or
    variable declared in a header and defined in the .cc: CtDTok is the
    header's declaration, and gcc's rtl-ssa/insns.cc, all out-of-line
    members of header classes, compiled to an object with none of them).
    Not a template's instance: its body is the pattern's, and it is
    analysed when used, in its own context }
  for d := 0 to CtDN - 1 do
    if ((CtDKind[d] = cdkFunc) or (CtDKind[d] = cdkVar)) and (CtDBody[d] >= 0) and
       (((CtDTok[d] >= 0) and (CxTokFile[CtDTok[d]] = 0)) or CxsIsOneDefinition(d) or
        ((CtDPattern[d] < 0) and (CtNTok[CtDBody[d]] >= 0) and (CxTokFile[CtNTok[CtDBody[d]]] = 0))) and
       not CxsIsTemplated(d) and
       not ((CxsMemberScopeClass(d) >= 0) and ((CtDFlags[CxsMemberScopeClass(d)] and cdfClosure) <> 0)) then
      CxsMarkUsed(d);
  { a copy or move special defaulted out of line in the main file: this
    unit's definition, used here or not (CxgDefaultedOutOfLine) }
  for d := 0 to CtDN - 1 do
    if (CtDKind[d] = cdkFunc) and (CtDBody[d] < 0) and CxgDefaultedOutOfLine(d) and
       (CtDTok[d] >= 0) and CxFileLower[CxTokFile[CtDTok[d]]] then
      CxsMarkUsed(d);
  CxsExplicitInstances;
  { an alias (`__attribute__((alias("t")))`) defines its name here: gcc
    ggc-page.cc's ggc_internal_alloc, of ggc_internal_alloc_ }
  for d := 0 to CtDN - 1 do
    if (CtDKind[d] = cdkFunc) and (CtDAliasOf[d] <> '') and not CxsIsTemplated(d) then CxsMarkUsed(d);
  { a class object a header of the program defines with an initializer:
    constructed here, named or not. And A SCALAR WHOSE INITIALIZER CALLS:
    its dynamic initialization runs here, named or not. doctest registers
    every reporter with `static const int anon = consume(&anon,
    registerReporter<R>(...))` in doctest.h; none was reached, so no
    reporter existed and every doctest program (all of nlohmann json's unit
    tests) printed nothing and exited 0. }
  for d := 0 to CtDN - 1 do
    if (CtDKind[d] = cdkVar) and (CtDBody[d] >= 0) and ((CtDFlags[d] and cdfStatic) <> 0) and
       (CtDTok[d] >= 0) and CxFileLower[CxTokFile[CtDTok[d]]] and (CtDPattern[d] < 0) and
       (CxsMayConstruct(d) or
        ((CtDScope[d] >= 0) and (CtSKind[CtDScope[d]] = cskNamespace) and CxiHasCall(CtDBody[d], 0))) and
       not CxsIsTemplated(d) then
      CxsMarkUsed(d);
  { a variable defined without an initializer (`int counter;`): it is this
    file's definition all the same (gcc toplev.cc's asm_out_file) }
  for d := 0 to CtDN - 1 do
    if (CtDKind[d] = cdkVar) and (CtDBody[d] < 0) and ((CtDFlags[d] and cdfDefined) <> 0) and
       (((CtDFlags[d] and cdfStatic) = 0) or (CxsMemberScopeClass(d) >= 0) or CxsMayConstruct(d)) and   { `int *C::ptr;` too }
       (CtDTok[d] >= 0) and CxFileLower[CxTokFile[CtDTok[d]]] and
       (CtDPattern[d] < 0) and not CxsIsTemplated(d) then
      CxsMarkUsed(d);
  CxsWorkPos := 0;
  CxsDrain;
  CxsCheckTopAsserts;
  CxsCheckUnfolded;
end;
