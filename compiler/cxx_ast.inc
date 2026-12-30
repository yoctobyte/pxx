{ ============================================================================
  cxx_ast.inc -- the C++17 frontend's shared model: types, declarations,
  scopes and the syntax tree. Every other cxx_*.inc unit reads and writes
  these tables; this file owns their shape (workstream A).

  Ticket: feature-cpp17-a-typed-cpp17-frontend-on-libstdcxx.

  Pipeline:  preprocessed text -> tokens (CxLex, shared with cxxfront.inc)
             -> cxx_parse.inc builds DECLs and NODEs
             -> cxx_sema*.inc gives every expression a TYPE and every name a DECL
             -> cxx_emit.inc writes C (names from cxx_abi.inc)

  Four tables, all parallel arrays indexed by Integer handles (-1 = none):

  TYPES (Ct*T*) are INTERNED: two structurally equal types have the same
  handle, so type identity is `a = b`. Build them only with the CtTy*
  constructors. cv-qualifiers are part of the type (CtCvConst/Volatile), so
  `const int` and `int` are different handles; CtUnqual strips them.

  DECLs (CtD*) are named entities: namespaces, classes, enums, functions,
  variables, fields, parameters, typedefs/aliases, templates, template
  parameters, enumerators, using-declarations. Each sits in a SCOPE.

  SCOPEs (CtS*) are lookup regions: a namespace, a class, a function's
  parameters, a block, a template's parameter list. A scope has a parent and
  a member chain (CtSFirst -> CtDNextInScope); CtLookupHere finds a name in
  one scope, CtLookup walks outward. Class bases, using-directives and ADL
  are the sema units' business; the hooks are here (CtSUsing, CtDBases).

  NODEs (CtN*) are the syntax tree: statements and expressions. Children
  are a first-child / next-sibling chain (CtNKid, CtNNext); fixed slots for
  the common shapes (CtNA, CtNB, CtNC: e.g. condition / then / else).
  Sema fills CtNType (the expression's type) and CtNCat (value category).

  Lists (CtL*) are shared: a handle h holds a count then the items, as in
  cxx_abi.inc's CxaLst.
  ============================================================================ }

const
  CXX_CLASS_DEPTH = 1024; { how deep a walk over base classes and members goes: std::tuple with n elements is a chain of n bases }
  { ---- type kinds ---- }
  ctkBuiltin  = 1;   { CtTB: one of ctb* below }
  ctkPtr      = 2;   { CtTSub = pointee }
  ctkLRef     = 3;   { CtTSub = referee }
  ctkRRef     = 4;
  ctkArray    = 5;   { CtTSub = element, CtTN = bound (-1 = unknown) }
  ctkFunc     = 6;   { CtTSub = return, CtTList = params; CtTFlags: variadic, noexcept;
                       CtTCv / CtTRefQ: a member function's cv and ref-qualifier }
  ctkClass    = 7;   { CtTDecl = the class (or union) decl }
  ctkEnum     = 8;   { CtTDecl = the enum decl }
  ctkMemPtr   = 9;   { CtTSub = member type, CtTSub2 = class type }
  ctkTParam   = 10;  { CtTDecl = the template parameter decl (depth/index there) }
  ctkDependent= 11;  { typename Q::name: CtTSub = qualifier type, CtTName = name,
                       CtTList = template args (-1 none) }
  ctkPack     = 12;  { pack expansion T... : CtTSub = pattern }
  ctkAuto     = 13;  { placeholder: CtTN = 0 auto, 1 decltype(auto) }
  ctkDecltype = 14;  { decltype(expr) of a dependent expr: CtTN = the node }
  ctkSpecial  = 15;  { a class-template specialization not yet instantiated:
                       CtTDecl = the template, CtTList = template args }
  ctkTrait    = 16;  { a gcc type-yielding builtin: __underlying_type(T), __remove_cv(T),
                       __remove_reference, __remove_cvref, __decay, __add_pointer,
                       __add_lvalue_reference, __add_rvalue_reference, __remove_pointer,
                       __remove_extent, __remove_all_extents, __type_pack_element...:
                       CtTName = the builtin, CtTList = its type operands; sema evaluates }

  { ---- builtin types (CtTB) ---- }
  ctbVoid = 1;  ctbBool = 2;  ctbChar = 3;  ctbSChar = 4;  ctbUChar = 5;
  ctbWChar = 6; ctbChar16 = 7; ctbChar32 = 8; ctbShort = 9; ctbUShort = 10;
  ctbInt = 11;  ctbUInt = 12; ctbLong = 13; ctbULong = 14; ctbLLong = 15;
  ctbULLong = 16; ctbInt128 = 17; ctbUInt128 = 18; ctbFloat = 19;
  ctbDouble = 20; ctbLDouble = 21; ctbNullptr = 22; ctbChar8 = 23;
  ctbFloat128 = 24;
  ctbLast = 24;

  { cv bits (CtTCv) }
  CtCvConst = 1; CtCvVolatile = 2; CtCvRestrict = 4;
  { ref-qualifier (CtTRefQ): 0 none, 1 &, 2 && }
  { CtTFlags }
  ctfVariadic = 1; ctfNoexcept = 2;
  ctfNoexceptExpr = 4;   { noexcept(expr) other than true/false: sema evaluates it later }

  { ---- decl kinds ---- }
  cdkNamespace = 1;  cdkClass = 2;  cdkUnion = 3;  cdkEnum = 4;
  cdkEnumerator = 5; cdkFunc = 6;   cdkVar = 7;    cdkField = 8;
  cdkParam = 9;      cdkTypedef = 10; { typedef and alias-declaration }
  cdkTemplate = 11;  { CtDPattern = the templated decl, CtDTParams = list of its parameter decls, CtDInner = their scope }
  cdkTTypeParm = 12; cdkTValueParm = 13; cdkTTmplParm = 14;
  cdkUsing = 15;     { using-declaration: CtDTarget = the named decl }
  cdkNsAlias = 16;   { namespace alias: CtDTarget = the namespace }
  cdkLabel = 17;

  { CtDFlags }
  cdfStatic = $1;  cdfExtern = $2;  cdfInline = $4;  cdfConstexpr = $8;
  cdfVirtual = $10; cdfPure = $20; cdfOverride = $40; cdfFinal = $80;
  cdfExplicit = $100; cdfDeleted = $200; cdfDefaulted = $400; cdfExternC = $800;
  cdfMutable = $1000; cdfFriend = $2000; cdfScopedEnum = $4000; cdfDefined = $8000;
  cdfThreadLocal = $10000; cdfPack = $20000; cdfCtor = $40000; cdfDtor = $80000;
  cdfConv = $100000; cdfOperator = $200000; cdfImplicit = $400000; { compiler-made }
  cdfInstantiated = $800000; cdfAnonymous = $1000000; cdfNoexcept = $2000000;
  cdfStruct = $4000000;   { declared with `struct` (default public) }
  cdfClosure = $8000000;  { a lambda's closure class: CtDSeq is its number }
  cdfGuide    = $40000000;  { a deduction guide `X(T) -> X<T>`: CtDPattern = the class
                               template, CtDType = func type whose return is the deduced type }
  cdfNoLookup = $20000000;  { not in the name index (a specialization: its name is
                               its template's, but lookup must keep finding the template) }
  cdfExplicitInst = $200000000; { made by an explicit instantiation definition
                              (`template class X<int>;`): external linkage }
  cdfWasExtern = $400000000; { some declaration said `extern` (cdfExtern goes
                              when the variable is defined): `extern const T
                              x[];` in a header gives the definition external
                              linkage ([basic.link]/3) }
  cdfNoUnique = $800000000; { a member declared [[no_unique_address]]: an empty one
                              overlaps like an empty base (Itanium ABI) }
  cdfExternInst = $100000000; { an instance named by `extern template class X<..>;`,
                              or a member of one left to the unit that instantiates it }
  cdfPodLayout = $10000000; { POD for the purpose of layout (C++98 sense): no
                             user ctor/copy-assign/dtor, no non-public fields,
                             no bases, not dynamic, all members POD; decides
                             tail-padding reuse (Itanium ABI). Set by sema. }

  { access (CtDAccess) }
  ctaNone = 0; ctaPublic = 1; ctaProtected = 2; ctaPrivate = 3;

  { ---- scope kinds ---- }
  cskNamespace = 1; cskClass = 2; cskFunc = 3; cskBlock = 4; cskTemplate = 5;
  cskEnum = 6;      { a scoped enum's enumerators }

  { ---- node kinds: statements ---- }
  cnkCompound = 1;   { kids = statements; CtNScope = its block scope }
  cnkExprStmt = 2;   { A = expr (-1 = the empty statement) }
  cnkDeclStmt = 3;   { kids = cnkVarDecl nodes }
  cnkVarDecl  = 4;   { CtNDecl = the variable; A = initializer (-1 none);
                       CtNIVal = init style: 0 none, 1 `= e`, 2 `(args)`, 3 `{args}` }
  cnkIf       = 5;   { A = cond, B = then, C = else; CtNIVal 1 = if constexpr;
                       kids = init-statement (C++17) }
  cnkWhile    = 6;   { A = cond, B = body }
  cnkDo       = 7;   { A = cond, B = body }
  cnkFor      = 8;   { kids = init; A = cond, B = body, C = step }
  cnkRangeFor = 9;   { CtNDecl = loop variable, A = range expr, B = body }
  cnkSwitch   = 10;  { A = cond, B = body; kids = init }
  cnkCase     = 11;  { A = value (constant expr), B = statement }
  cnkDefault  = 12;  { B = statement }
  cnkBreak    = 13;
  cnkContinue = 14;
  cnkReturn   = 15;  { A = value or -1 }
  cnkGoto     = 16;  { CtNDecl = label }
  cnkLabeled  = 17;  { CtNDecl = label, B = statement }
  cnkTry      = 18;  { B = body; kids = cnkHandler }
  cnkHandler  = 19;  { CtNDecl = the caught variable (-1 = catch(...)), CtNType = caught type, B = body }
  cnkStaticAssert = 20; { A = cond, CtNStr = message }
  cnkAsm      = 21;  { CtNStr = the text }

  { ---- node kinds: expressions ---- }
  cnkIntLit   = 40;  { CtNIVal; CtNType says which integer type }
  cnkFloatLit = 41;  { CtNStr = spelling; CtNFVal }
  cnkCharLit  = 42;  { CtNIVal }
  cnkStrLit   = 43;  { CtNStr = bytes (escapes resolved); CtNIVal = char width 1/2/4 }
  cnkBoolLit  = 44;  { CtNIVal 0/1 }
  cnkNullptr  = 45;
  cnkThis     = 46;
  cnkName     = 47;  { an id-expression: CtNStr = spelling, CtNQual = qualifier node
                       (-1), CtNTArgs = explicit template args list (-1);
                       sema sets CtNDecl (or an overload set: CtNList) }
  cnkMember   = 48;  { A = object, CtNStr = member name, CtNIVal 1 = `->`;
                       CtNTArgs; sema sets CtNDecl }
  cnkCall     = 49;  { A = callee, kids = args; sema sets CtNDecl = chosen function }
  cnkUnary    = 50;  { CtNOp = operator token text ('-', '!', '~', '*', '&', '++', '--'),
                       CtNIVal 1 = postfix; A = operand; CtNDecl = overloaded operator }
  cnkBinary   = 51;  { CtNOp, A, B; CtNDecl = overloaded operator }
  cnkAssign   = 52;  { CtNOp ('=', '+=', ...), A, B }
  cnkCond     = 53;  { A ? B : C }
  cnkComma    = 54;  { A, B }
  cnkIndex    = 55;  { A[B] }
  cnkCast     = 56;  { CtNIVal: 0 C-style, 1 static, 2 const, 3 reinterpret, 4 dynamic,
                       5 functional T(x), 6 implicit (sema-made); CtNType = target; A = operand }
  cnkSizeof   = 57;  { A = expr or -1 with CtNType2 = the type operand }
  cnkAlignof  = 58;
  cnkNew      = 59;  { CtNType2 = allocated type, A = array size or -1,
                       kids = initializer args, CtNIVal bit 1 = (), 2 = {}, 4 = placement
                       (then CtNList = placement args) }
  cnkDelete   = 60;  { A = operand, CtNIVal 1 = delete[] }
  cnkThrow    = 61;  { A = operand or -1 (rethrow) }
  cnkLambda   = 62;  { CtNDecl = the closure class; kids = captures (cnkCapture);
                       B = body; CtNIVal = default capture 0 none, 1 '=', 2 '&' }
  cnkCapture  = 63;  { CtNStr = name ('this' / '*this'), CtNIVal 1 = by reference,
                       A = init-capture expr or -1 }
  cnkInitList = 64;  { kids = elements; braced-init-list }
  cnkTypeid   = 65;  { A = expr or -1 with CtNType2 }
  cnkNoexcept = 66;  { A }
  cnkPackExpand = 67;{ A = pattern ... }
  cnkFold     = 68;  { CtNOp, A = pack side, B = init or -1, CtNIVal 1 = left fold }
  cnkSizeofPack = 69;{ CtNStr = pack name }
  cnkTypeTrait = 70; { a gcc builtin trait: CtNStr = '__is_same' ..., CtNList = type args }
  cnkBuiltinCall = 71; { a __builtin_xxx call: CtNStr = name, kids = args }
  cnkConstruct = 72; { sema-made: construct CtNType from kids via CtNDecl (ctor) }
  cnkTemp     = 73;  { sema-made: a materialized temporary of A }
  cnkStmtExpr = 74;  { GNU ({ ... }): B = compound }
  cnkDesignated = 75;{ .field = A inside an init list: CtNStr = field }
  cnkTypeExpr = 76;  { a type in expression position (template arg, T{...} head): CtNType2 }
  cnkMemInit  = 77;  { a ctor's mem-initializer: CtNStr = member name, or CtNType2 = the base
                       type; kids = args; CtNIVal 1 = braced; kids of the ctor body's
                       cnkCompound come after these in CtNList (list of cnkMemInit) }

  { value categories (CtNCat) }
  ccPrvalue = 0; ccLvalue = 1; ccXvalue = 2;

var
  { ---- types ---- }
  CtTN_: Integer = 0;                     { number of types }
  CtTKind, CtTB, CtTCv, CtTSub, CtTSub2, CtTList, CtTRefQ, CtTFlags, CtTDecl: array of Integer;
  CtTN: array of Int64;                   { array bound / auto kind / decltype node }
  CtTName: array of AnsiString;
  CtTHash: array of Integer;              { open-addressed: type handle or -1 }
  CtTHashCap: Integer = 0;
  CtTBuiltin: array[0..ctbLast] of Integer;

  { ---- lists ---- }
  CtLN: Integer = 0;
  CtL: array of Integer;

  { ---- decls ---- }
  CtDN: Integer = 0;
  CtDKind, CtDScope, CtDType, CtDAccess, CtDNextInScope: array of Integer;
  CtDFlags: array of Int64;
  CtDName: array of AnsiString;
  CtDTok: array of Integer;               { where it was declared (diagnostics) }
  CtDBody: array of Integer;              { function: body node; var: init node; enumerator: value node }
  CtDInner: array of Integer;             { the scope it opens (namespace, class, function, enum), -1 }
  CtDBases: array of Integer;             { class: list of base entries (CtB*) }
  CtDTarget: array of Integer;            { using / alias / template: what it names }
  CtDPattern: array of Integer;           { template: the templated decl; instance: its template }
  { a function declared noexcept (expr), expr not true or false: the token
    of its `(`, the parameter scope and template depth it is written at,
    the parsed expression (-1 before), and whether it holds (0 not
    asked, 1 no, 2 yes, 3 being asked or not known). CxsNxHolds }
  CtDNxTok, CtDNxScope, CtDNxDepth, CtDNxNode, CtDNxVal: array of Integer;
  CtDTParams: array of Integer;           { template: list of its template-parameter decls }
  CtDTArgs: array of Integer;             { instance / specialization: list of template args (CtA*) }
  CtDDepth, CtDIndex: array of Integer;   { template parameter position }
  CtDPrev: array of Integer;              { the previous declaration of the same entity (redecl chain) }
  CtDMangled: array of AnsiString;        { cache: the symbol name, '' = not yet }
  CtDLinkName: array of AnsiString;       { the C identifier emitted for it }
  CtDAliasOf: array of AnsiString;        { __attribute__((alias("t"))): another name for t }
  CtDWeak: array of Boolean;              { __attribute__((weak)) on a variable: a weak definition }
  CtDIVal: array of Int64;                { enumerator value; field offset; class size }
  CtDAlign: array of Integer;             { class / field alignment }
  CtDAlignReq: array of Integer;          { alignas / aligned(N): the operand node, -1 = none }
  { for the mangler (cxx_abi.inc) }
  CtDAbiTags: array of AnsiString;        { __attribute__((abi_tag)) tags, comma separated
                                            (a namespace's are inherited by its members) }
  CtDDisc: array of Integer;              { local entity: occurrence of this name among same-named
                                            locals of one function body, 0 = first (_ZZ..E1y_0) }
  CtDSeq: array of Integer;               { closure class: lambda number within its context, counted
                                            per parameter signature (UlvE_, UlvE0_); unnamed class:
                                            the Ut_/Ut0_ number; -1 = not applicable }
  CtClassSpecEpoch: Integer;    { class specializations chained so far (CpChainSpec) }
  CtDSpecFirst, CtDSpecNext: array of Integer; { template: its explicit/partial specializations
                                            (decls with CtDPattern = the template), chained }
  CtDLambdaCtx: array of Integer;         { closure class: the decl whose scope numbers it (the
                                            enclosing function, or the variable / data member it
                                            initializes: 3lamM), -1 }

  { base entries }
  CtBN: Integer = 0;
  CtBType, CtBAccess: array of Integer;
  CtBVirtual: array of Boolean;
  CtBOffset: array of Integer;            { filled by layout }

  { template arguments: a type, a value (node + folded value) or a template }
  CtAN: Integer = 0;
  CtAKind, CtAType, CtANode, CtADecl: array of Integer;   { kind: 1 type, 2 value, 3 template, 4 pack (CtAType = list) }
  CtAVal: array of Int64;

  { ---- scopes ---- }
  CtSN: Integer = 0;
  CtSKind, CtSParent, CtSOwner, CtSFirst, CtSLast, CtSUsing: array of Integer;
  CtGlobal: Integer = -1;                 { the global namespace's scope }

  { name lookup index: (scope, name) -> newest decl with that name in that scope;
    older ones follow CtDShadow }
  CtDShadow: array of Integer;
  CtNameHash: array of Integer;           { decl handle or -1 }
  CtNameHashCap: Integer = 0;
  CtNameHashUsed: Integer = 0;

  { ---- nodes ---- }
  CtNN_: Integer = 0;
  CtNKind, CtNTok, CtNA, CtNB, CtNC, CtNKid, CtNNext, CtNType, CtNType2,
    CtNCat, CtNDecl, CtNQual, CtNTArgs, CtNList, CtNScope: array of Integer;
  CtNIVal: array of Int64;
  CtNFVal: array of Double;
  CtNStr, CtNOp: array of AnsiString;

{ ---------------------------------------------------------------- lists }

function CtList(n: Integer): Integer;
var i: Integer;
begin
  if CtLN + n + 1 > Length(CtL) then SetLength(CtL, (CtLN + n + 1) * 2 + 256);
  Result := CtLN;
  CtL[CtLN] := n;
  for i := 1 to n do CtL[CtLN + i] := -1;
  CtLN := CtLN + n + 1;
end;

function CtListLen(h: Integer): Integer;
begin
  if h < 0 then Result := 0 else Result := CtL[h];
end;

function CtListAt(h, i: Integer): Integer;
begin
  Result := CtL[h + 1 + i];
end;

procedure CtListSet(h, i, v: Integer);
begin
  CtL[h + 1 + i] := v;
end;

{ a list from a growing buffer: the parser collects into an open array then freezes }
function CtListFrom(const items: array of Integer; n: Integer): Integer;
var i: Integer;
begin
  Result := CtList(n);
  for i := 0 to n - 1 do CtL[Result + 1 + i] := items[i];
end;

{ ---------------------------------------------------------------- hashing }

{ FNV-1a, 32 bits; the product is masked explicitly so overflow-checked
  builds (fpc -Co) do not trap on the intended wraparound }
function CtHashStr(const s: AnsiString): Cardinal;
var i: Integer; h: QWord;
begin
  h := 2166136261;
  for i := 1 to Length(s) do
    h := ((h xor QWord(Ord(s[i]))) * 16777619) and $FFFFFFFF;
  Result := Cardinal(h);
end;

{ digits into a fixed buffer, one string at the end: `s := digit + s` made
  a new string per digit, on a routine the emitter calls everywhere }
function CtIntS(v: Int64): AnsiString;
var neg: Boolean; buf: array[0..23] of Char; k, i: Integer; u: QWord; s: AnsiString;
begin
  if v = 0 then begin Result := '0'; Exit; end;
  neg := v < 0;
  if neg then u := QWord(-(v + 1)) + 1 else u := QWord(v);
  k := 24;
  while u > 0 do
  begin
    Dec(k);
    buf[k] := Chr(Ord('0') + Integer(u mod 10));
    u := u div 10;
  end;
  if neg then begin Dec(k); buf[k] := '-'; end;
  { a fresh local: Result can share its buffer with the caller's string }
  s := '';
  SetLength(s, 24 - k);
  for i := 1 to 24 - k do s[i] := buf[k + i - 1];
  Result := s;
end;

{ ---------------------------------------------------------------- types }

procedure CtTGrow;
var n: Integer;
begin
  if CtTN_ < Length(CtTKind) then Exit;
  n := CtTN_ * 2 + 256;
  SetLength(CtTKind, n); SetLength(CtTB, n); SetLength(CtTCv, n); SetLength(CtTSub, n);
  SetLength(CtTSub2, n); SetLength(CtTList, n); SetLength(CtTRefQ, n); SetLength(CtTFlags, n);
  SetLength(CtTDecl, n); SetLength(CtTN, n); SetLength(CtTName, n);
end;

{ interning hashes and compares the fields themselves; it built a string
  key of every field (ten numbers spelled out) on each call, hit or miss }
function CtTMix(h: Cardinal; v: Int64): Cardinal;
var x: QWord;
begin
  x := QWord(h);
  x := ((x xor (QWord(v) and $FFFFFFFF)) * 16777619) and $FFFFFFFF;
  x := ((x xor ((QWord(v) shr 32) and $FFFFFFFF)) * 16777619) and $FFFFFFFF;
  Result := Cardinal(x);
end;

{ the list's contents as they were when the type was made: a list can be
  changed later (CtListSet), and identity is the contents at interning time,
  as the old string key had it }
var
  CtTLPool: array of Integer;
  CtTLPoolN: Integer;
  CtTLOff, CtTLLen: array of Integer;

function CtTHashOf(kind, b, cv, sub, sub2, list, refq, flags, decl: Integer; n: Int64;
                   const name: AnsiString): Cardinal;
var h: Cardinal; i: Integer;
begin
  h := 2166136261;
  h := CtTMix(h, kind); h := CtTMix(h, b); h := CtTMix(h, cv); h := CtTMix(h, sub);
  h := CtTMix(h, sub2); h := CtTMix(h, refq); h := CtTMix(h, flags); h := CtTMix(h, decl);
  h := CtTMix(h, n);
  for i := 1 to Length(name) do h := CtTMix(h, Ord(name[i]));
  { a list takes part by its contents; no list (-1) is not an empty one }
  if list >= 0 then
  begin
    h := CtTMix(h, -7);
    for i := 0 to CtListLen(list) - 1 do h := CtTMix(h, CtListAt(list, i));
  end;
  Result := h;
end;

{ the same hash for an interned type, from its snapshot }
function CtTHashOfT(t: Integer): Cardinal;
var h: Cardinal; i: Integer;
begin
  h := CtTHashOf(CtTKind[t], CtTB[t], CtTCv[t], CtTSub[t], CtTSub2[t], -1, CtTRefQ[t],
                 CtTFlags[t], CtTDecl[t], CtTN[t], CtTName[t]);
  if CtTLLen[t] >= 0 then
  begin
    h := CtTMix(h, -7);
    for i := 0 to CtTLLen[t] - 1 do h := CtTMix(h, CtTLPool[CtTLOff[t] + i]);
  end;
  Result := h;
end;

function CtTSameAs(t, kind, b, cv, sub, sub2, list, refq, flags, decl: Integer; n: Int64;
                   const name: AnsiString): Boolean;
var i: Integer;
begin
  Result := False;
  if (CtTKind[t] <> kind) or (CtTB[t] <> b) or (CtTCv[t] <> cv) or (CtTSub[t] <> sub) or
     (CtTSub2[t] <> sub2) or (CtTRefQ[t] <> refq) or (CtTFlags[t] <> flags) or
     (CtTDecl[t] <> decl) or (CtTN[t] <> n) then Exit;
  if (CtTLLen[t] >= 0) <> (list >= 0) then Exit;
  if list >= 0 then
  begin
    if CtTLLen[t] <> CtListLen(list) then Exit;
    for i := 0 to CtTLLen[t] - 1 do
      if CtTLPool[CtTLOff[t] + i] <> CtListAt(list, i) then Exit;
  end;
  if CtTName[t] <> name then Exit;
  Result := True;
end;

procedure CtTRehash;
var i, cap: Integer; h: Cardinal;
begin
  cap := CtTHashCap * 2;
  if cap < 1024 then cap := 1024;
  SetLength(CtTHash, cap);
  for i := 0 to cap - 1 do CtTHash[i] := -1;
  CtTHashCap := cap;
  for i := 0 to CtTN_ - 1 do
  begin
    h := CtTHashOfT(i) mod Cardinal(cap);
    while CtTHash[h] >= 0 do h := (h + 1) mod Cardinal(cap);
    CtTHash[h] := i;
  end;
end;

{ the one place a type is made: returns the existing handle when an equal
  type exists. The key spells every field that takes part in identity. }
function CtTIntern(kind, b, cv, sub, sub2, list, refq, flags, decl: Integer; n: Int64;
                   const name: AnsiString): Integer;
var h: Cardinal; t, i, ln: Integer;
begin
  if (CtTN_ + 1) * 2 > CtTHashCap then CtTRehash;
  h := CtTHashOf(kind, b, cv, sub, sub2, list, refq, flags, decl, n, name) mod Cardinal(CtTHashCap);
  while CtTHash[h] >= 0 do
  begin
    t := CtTHash[h];
    if CtTSameAs(t, kind, b, cv, sub, sub2, list, refq, flags, decl, n, name) then begin Result := t; Exit; end;
    h := (h + 1) mod Cardinal(CtTHashCap);
  end;
  CtTGrow;
  t := CtTN_;
  CtTKind[t] := kind; CtTB[t] := b; CtTCv[t] := cv; CtTSub[t] := sub; CtTSub2[t] := sub2;
  CtTList[t] := list; CtTRefQ[t] := refq; CtTFlags[t] := flags; CtTDecl[t] := decl;
  CtTN[t] := n; CtTName[t] := name;
  if Length(CtTLOff) < Length(CtTKind) then
  begin
    SetLength(CtTLOff, Length(CtTKind));
    SetLength(CtTLLen, Length(CtTKind));
  end;
  CtTLOff[t] := CtTLPoolN;
  CtTLLen[t] := -1;
  if list >= 0 then
  begin
    ln := CtListLen(list);
    if CtTLPoolN + ln > Length(CtTLPool) then SetLength(CtTLPool, (CtTLPoolN + ln) * 2 + 1024);
    for i := 0 to ln - 1 do CtTLPool[CtTLPoolN + i] := CtListAt(list, i);
    CtTLPoolN := CtTLPoolN + ln;
    CtTLLen[t] := ln;
  end;
  CtTHash[h] := t;
  CtTN_ := CtTN_ + 1;
  Result := t;
end;

function CtTyBuiltin(b: Integer): Integer;
begin
  Result := CtTIntern(ctkBuiltin, b, 0, -1, -1, -1, 0, 0, -1, 0, '');
end;

{ the same type with cv bits ADDED (cv on a reference or function is dropped,
  as C++ says; cv on an array goes to its element) }
function CtTyCv(t, cv: Integer): Integer;
begin
  if (cv = 0) or (t < 0) then begin Result := t; Exit; end;
  case CtTKind[t] of
    ctkLRef, ctkRRef, ctkFunc: Result := t;
    ctkArray: Result := CtTIntern(ctkArray, 0, 0, CtTyCv(CtTSub[t], cv), -1, -1, 0, 0, -1, CtTN[t], '');
  else
    Result := CtTIntern(CtTKind[t], CtTB[t], CtTCv[t] or cv, CtTSub[t], CtTSub2[t], CtTList[t],
                        CtTRefQ[t], CtTFlags[t], CtTDecl[t], CtTN[t], CtTName[t]);
  end;
end;

function CtUnqual(t: Integer): Integer;
begin
  if (t < 0) or (CtTCv[t] = 0) or (CtTKind[t] = ctkFunc) then begin Result := t; Exit; end;
  Result := CtTIntern(CtTKind[t], CtTB[t], 0, CtTSub[t], CtTSub2[t], CtTList[t],
                      CtTRefQ[t], CtTFlags[t], CtTDecl[t], CtTN[t], CtTName[t]);
end;

function CtTyPtr(t: Integer): Integer;
begin
  Result := CtTIntern(ctkPtr, 0, 0, t, -1, -1, 0, 0, -1, 0, '');
end;

{ reference collapsing: T& & = T&, T&& & = T&, T& && = T&, T&& && = T&& }
function CtTyLRef(t: Integer): Integer;
begin
  if (t >= 0) and ((CtTKind[t] = ctkLRef) or (CtTKind[t] = ctkRRef)) then t := CtTSub[t];
  Result := CtTIntern(ctkLRef, 0, 0, t, -1, -1, 0, 0, -1, 0, '');
end;

function CtTyRRef(t: Integer): Integer;
begin
  if (t >= 0) and (CtTKind[t] = ctkLRef) then begin Result := t; Exit; end;
  if (t >= 0) and (CtTKind[t] = ctkRRef) then t := CtTSub[t];
  Result := CtTIntern(ctkRRef, 0, 0, t, -1, -1, 0, 0, -1, 0, '');
end;

function CtTyArray(elem: Integer; bound: Int64): Integer;
begin
  Result := CtTIntern(ctkArray, 0, 0, elem, -1, -1, 0, 0, -1, bound, '');
end;

function CtTyFunc(ret, params, flags, cv, refq: Integer): Integer;
begin
  Result := CtTIntern(ctkFunc, 0, cv, ret, -1, params, refq, flags, -1, 0, '');
end;

{ a function type whose noexcept operand is a value template parameter's
  name (`R (T::*) (A...) noexcept (N)`, libstdc++'s
  __function_guide_helper): the operand's node kept as CtTN = -2 - node,
  as an unfolded array bound is, so deduction can give N and
  substitution fold it }
function CtTyFuncNx(ret, params, flags, cv, refq, nxNode: Integer): Integer;
begin
  if nxNode < 0 then Result := CtTyFunc(ret, params, flags, cv, refq)
  else Result := CtTIntern(ctkFunc, 0, cv, ret, -1, params, refq, flags, -1, -2 - nxNode, '');
end;

function CtTyClass(decl: Integer): Integer;
begin
  Result := CtTIntern(ctkClass, 0, 0, -1, -1, -1, 0, 0, decl, 0, '');
end;

function CtTyEnum(decl: Integer): Integer;
begin
  Result := CtTIntern(ctkEnum, 0, 0, -1, -1, -1, 0, 0, decl, 0, '');
end;

function CtTyMemPtr(member, cls: Integer): Integer;
begin
  Result := CtTIntern(ctkMemPtr, 0, 0, member, cls, -1, 0, 0, -1, 0, '');
end;

function CtTyTParam(decl: Integer): Integer;
begin
  Result := CtTIntern(ctkTParam, 0, 0, -1, -1, -1, 0, 0, decl, 0, '');
end;

function CtTyDependent(qual: Integer; const name: AnsiString; targs: Integer): Integer;
begin
  Result := CtTIntern(ctkDependent, 0, 0, qual, -1, targs, 0, 0, -1, 0, name);
end;

function CtTyPack(pattern: Integer): Integer;
begin
  Result := CtTIntern(ctkPack, 0, 0, pattern, -1, -1, 0, 0, -1, 0, '');
end;

function CtTyAuto(declTypeAuto: Boolean): Integer;
begin
  if declTypeAuto then Result := CtTIntern(ctkAuto, 0, 0, -1, -1, -1, 0, 0, -1, 1, '')
  else Result := CtTIntern(ctkAuto, 0, 0, -1, -1, -1, 0, 0, -1, 0, '');
end;

function CtArg(kind, ty, node, decl: Integer; val: Int64): Integer; forward;

var
  { per type: the one plain type argument entry naming it (-1 none yet) }
  CtACanonOf: array of Integer;

{ a template-id of tmpl with targs. Its plain type arguments are put in
  one entry per type first, so two spellings of the same template-id
  intern to one type: a template only declared is never resolved to a
  class, and llvm Type.h's isSized (SmallPtrSetImpl<Type *> *) passing its
  parameter to isSizedDerivedType (SmallPtrSetImpl<Type *> *) found no
  conversion between the two (LowLevelTypeUtils.cpp, without
  SmallPtrSet.h) }
function CtTySpecial(tmpl, targs: Integer): Integer;
var i, a, t, c, k, l: Integer;
begin
  l := targs;
  for i := 0 to CtListLen(targs) - 1 do
  begin
    a := CtListAt(targs, i);
    if (a < 0) or (CtAKind[a] <> 1) or (CtANode[a] >= 0) or (CtADecl[a] >= 0) or (CtAVal[a] <> 0) then Continue;
    t := CtAType[a];
    if t < 0 then Continue;
    if t >= Length(CtACanonOf) then
    begin
      k := Length(CtACanonOf);
      SetLength(CtACanonOf, t * 2 + 1024);
      while k < Length(CtACanonOf) do begin CtACanonOf[k] := -1; Inc(k); end;
    end;
    c := CtACanonOf[t];
    if c < 0 then begin CtACanonOf[t] := a; c := a; end;
    if c <> a then
    begin
      if l = targs then
      begin
        l := CtList(CtListLen(targs));
        for k := 0 to CtListLen(targs) - 1 do CtListSet(l, k, CtListAt(targs, k));
      end;
      CtListSet(l, i, c);
    end;
  end;
  Result := CtTIntern(ctkSpecial, 0, 0, -1, -1, l, 0, 0, tmpl, 0, '');
end;

function CtTyTrait(const name: AnsiString; args: Integer): Integer;
begin
  Result := CtTIntern(ctkTrait, 0, 0, -1, -1, args, 0, 0, -1, 0, name);
end;

{ the decltype operands written at namespace scope, by node: nothing
  there can depend on a template parameter (`using AppendFnType =
  decltype (&appendToGlobalCtors);` in llvm ModuleUtilsTest) }
var CtDecltypeConcrete: array of Boolean;

function CtDecltypeIsConcrete(node: Integer): Boolean;
begin
  Result := (node >= 0) and (node < Length(CtDecltypeConcrete)) and CtDecltypeConcrete[node];
end;

function CtTyDecltype(node: Integer): Integer;
begin
  Result := CtTIntern(ctkDecltype, 0, 0, -1, -1, -1, 0, 0, -1, node, '');
end;

function CtIsRef(t: Integer): Boolean;
begin
  Result := (t >= 0) and ((CtTKind[t] = ctkLRef) or (CtTKind[t] = ctkRRef));
end;

function CtNonRef(t: Integer): Integer;
begin
  if CtIsRef(t) then Result := CtTSub[t] else Result := t;
end;

function CtIsIntegral(t: Integer): Boolean;
begin
  Result := (t >= 0) and (CtTKind[t] = ctkBuiltin) and (CtTB[t] >= ctbBool) and
            (CtTB[t] <= ctbUInt128) or ((t >= 0) and (CtTKind[t] = ctkBuiltin) and (CtTB[t] = ctbChar8));
end;

function CtIsFloating(t: Integer): Boolean;
begin
  Result := (t >= 0) and (CtTKind[t] = ctkBuiltin) and
            (((CtTB[t] >= ctbFloat) and (CtTB[t] <= ctbLDouble)) or (CtTB[t] = ctbFloat128));
end;

function CtIsArithmetic(t: Integer): Boolean;
begin
  Result := CtIsIntegral(t) or CtIsFloating(t);
end;

{ a GNU vector type, `elem __attribute__ ((vector_size (bytes)))`: the trait
  _Vector<bytes> of its element type. feature-c-gnu-vector-types }
function CtTyVec(elem, bytes: Integer): Integer;
var s: AnsiString;
begin
  Str(bytes, s);
  Result := CtTyTrait('_Vector' + s, CtListFrom([CtUnqual(elem)], 1));
end;

{ a vector whose size names a template parameter: the trait _Vec with the
  size's expression kept as CtTN = -2 - node, as an unfolded array bound is }
function CtTyVecDep(elem, n: Integer): Integer;
begin
  Result := CtTIntern(ctkTrait, 0, 0, -1, -1, CtListFrom([CtUnqual(elem)], 1), 0, 0, -1, n, '_Vec');
end;

{ the size of vector type t, 0 when it is none }
function CtVecBytes(t: Integer): Integer;
var i: Integer;
begin
  Result := 0;
  if t < 0 then Exit;
  t := CtUnqual(t);
  if (CtTKind[t] <> ctkTrait) or (Copy(CtTName[t], 1, 7) <> '_Vector') then Exit;
  for i := 8 to Length(CtTName[t]) do Result := Result * 10 + Ord(CtTName[t][i]) - Ord('0');
end;

function CtVecElem(t: Integer): Integer;
begin
  Result := CtListAt(CtTList[CtUnqual(t)], 0);
end;

{ element reads through a call that may grow the array: `CtTList[F(x)]`
  loads CtTList's base before F runs, and a grow in F leaves the load
  reading freed memory (fdad6d399d unmaps a freed block of 1 MiB or more;
  see CxtFoldArg). Passing F(x) to one of these evaluates it first }
function CtTListOf(t: Integer): Integer; begin Result := CtTList[t]; end;
function CtTFlagsOf(t: Integer): Integer; begin Result := CtTFlags[t]; end;
function CtTKindOf(t: Integer): Integer; begin Result := CtTKind[t]; end;
function CtDFlagsOf(d: Integer): Int64; begin Result := CtDFlags[d]; end;

{ is the type (or something inside it) a template parameter or otherwise dependent? }
{ is d nested (at any depth) in a class template's pattern (CpNestedInPattern) }
function CtNestedInPattern(d: Integer): Boolean;
var s, o, ts, k: Integer;
begin
  Result := False;
  { an instance (of a member template, scoped in the pattern: __uniq_ptr_impl's
    _Ptr<int, default_delete<int>>) is a concrete class }
  if (d < 0) or ((CtDFlags[d] and cdfInstantiated) <> 0) then Exit;
  s := CtDScope[d];
  k := 0;
  while (s >= 0) and (CtSKind[s] = cskClass) and (k < 64) do begin
    o := CtSOwner[s];
    if o < 0 then Exit;
    ts := CtDScope[o];
    if (ts >= 0) and (CtSKind[ts] = cskTemplate) and (CtSOwner[ts] >= 0) and (CtDPattern[CtSOwner[ts]] = o) then begin
      Result := True; Exit;
    end;
    s := ts; Inc(k);
  end;
end;

{ is template d a member template of a class template's pattern, a
  primary's or a partial specialization's: as a template template
  argument it stands for each instance's own copy }
function CtPatternMemberTemplate(d: Integer): Boolean;
var s, o, ts: Integer;
begin
  Result := False;
  if (d < 0) or (CtDKind[d] <> cdkTemplate) then Exit;
  if CtNestedInPattern(d) then begin Result := True; Exit; end;
  s := CtDScope[d];
  if (s < 0) or (CtSKind[s] <> cskClass) then Exit;
  o := CtSOwner[s];
  if (o < 0) or ((CtDFlags[o] and cdfInstantiated) <> 0) then Exit;
  ts := CtDScope[o];
  Result := (ts >= 0) and (CtSKind[ts] = cskTemplate) and (CtSOwner[ts] < 0) and (CtDTArgs[o] >= 0) and
            (CtDTParams[o] >= 0) and (CtSParent[ts] >= 0);
end;

function CtIsDependent(t: Integer): Boolean;
var i: Integer;
begin
  Result := False;
  if t < 0 then Exit;
  case CtTKind[t] of
    ctkTParam, ctkDependent, ctkPack: Result := True;
    { one a namespace-scope declaration wrote is not: its base class
      template-id `WithParam<std::tuple<..., decltype (&f)>>` was, and the
      class's members unknown (Suite::ParamType "expected `;`") }
    ctkDecltype: Result := not CtDecltypeIsConcrete(CtTN[t]);
    ctkTrait:
    begin
      if CtTN[t] <= -2 then Result := True;
      for i := 0 to CtListLen(CtTList[t]) - 1 do
        if CtIsDependent(CtListAt(CtTList[t], i)) then Result := True;
    end;
    ctkSpecial:
      begin
        { a template template parameter's specialization: dependent by nature }
        if (CtTDecl[t] >= 0) and (CtDKind[CtTDecl[t]] = cdkTTmplParm) then Result := True;
        { the injected class name (no argument list): the current
          instantiation, dependent. `using AllocatorBase<BumpPtrAllocatorImpl>
          ::Allocate;` inside BumpPtrAllocatorImpl<...> (llvm Allocator.h)
          instantiated AllocatorBase with the bare name as its argument }
        if CtTList[t] < 0 then Result := True;
        for i := 0 to CtListLen(CtTList[t]) - 1 do
          if (CtAKind[CtListAt(CtTList[t], i)] <> 2) and CtIsDependent(CtAType[CtListAt(CtTList[t], i)]) then
            Result := True
          else if CtAKind[CtListAt(CtTList[t], i)] = 4 then Result := True
          { a template template parameter as the argument (S<B> in
            `template <template <typename> class B> struct S : B<S<B>>`):
            not substituted, the base was RC<S<B>>, no RC<S<RC>> (llvm
            IntrusiveRefCntPtrTest's SimpleRefCounted, frank) }
          else if (CtAKind[CtListAt(CtTList[t], i)] = 3) and (CtADecl[CtListAt(CtTList[t], i)] >= 0) and
                  (CtDKind[CtADecl[CtListAt(CtTList[t], i)]] = cdkTTmplParm) then Result := True
          { a member template of a class template's pattern: each instance
            has its own (llvm Orc WrapperFunction<Sig>'s alias template
            ResultSerializer as a template template argument) }
          else if (CtAKind[CtListAt(CtTList[t], i)] = 3) and (CtADecl[CtListAt(CtTList[t], i)] >= 0) and
                  (CtAType[CtListAt(CtTList[t], i)] < 0) and CtPatternMemberTemplate(CtADecl[CtListAt(CtTList[t], i)]) then Result := True;
      end;
    ctkPtr, ctkLRef, ctkRRef, ctkArray: Result := CtIsDependent(CtTSub[t]);
    ctkMemPtr: Result := CtIsDependent(CtTSub[t]) or CtIsDependent(CtTSub2[t]);
    ctkFunc:
      begin
        { noexcept (N): the operand is a parameter's (CtTyFuncNx) }
        Result := (CtTN[t] <= -2) or CtIsDependent(CtTSub[t]);
        for i := 0 to CtListLen(CtTList[t]) - 1 do
          if CtIsDependent(CtListAt(CtTList[t], i)) then Result := True;
      end;
  end;
end;

{ ---------------------------------------------------------------- template args }

function CtArg(kind, ty, node, decl: Integer; val: Int64): Integer;
var n: Integer;
begin
  if CtAN >= Length(CtAKind) then
  begin
    n := CtAN * 2 + 128;
    SetLength(CtAKind, n); SetLength(CtAType, n); SetLength(CtANode, n);
    SetLength(CtADecl, n); SetLength(CtAVal, n);
  end;
  Result := CtAN;
  CtAKind[Result] := kind; CtAType[Result] := ty; CtANode[Result] := node;
  CtADecl[Result] := decl; CtAVal[Result] := val;
  CtAN := CtAN + 1;
end;

{ ---------------------------------------------------------------- scopes and decls }

function CtScope(kind, parent, owner: Integer): Integer;
var n: Integer;
begin
  if CtSN >= Length(CtSKind) then
  begin
    n := CtSN * 2 + 128;
    SetLength(CtSKind, n); SetLength(CtSParent, n); SetLength(CtSOwner, n);
    SetLength(CtSFirst, n); SetLength(CtSLast, n); SetLength(CtSUsing, n);
  end;
  Result := CtSN;
  CtSKind[Result] := kind; CtSParent[Result] := parent; CtSOwner[Result] := owner;
  CtSFirst[Result] := -1; CtSLast[Result] := -1; CtSUsing[Result] := -1;
  CtSN := CtSN + 1;
end;

procedure CtNameRehash; forward;

function CtNameSlot(scope: Integer; const name: AnsiString): Cardinal;
begin
  Result := (CtHashStr(name) xor Cardinal(scope * 40503)) mod Cardinal(CtNameHashCap);
end;

{ newest decl of `name` declared directly in `scope`, or -1 }
function CtLookupHere(scope: Integer; const name: AnsiString): Integer;
var h: Cardinal; d: Integer;
begin
  Result := -1;
  if CtNameHashCap = 0 then Exit;
  h := CtNameSlot(scope, name);
  while CtNameHash[h] >= 0 do
  begin
    d := CtNameHash[h];
    if (CtDScope[d] = scope) and (CtDName[d] = name) then begin Result := d; Exit; end;
    h := (h + 1) mod Cardinal(CtNameHashCap);
  end;
end;

procedure CtNameIndex(d: Integer);
var h: Cardinal; old: Integer;
begin
  if (CtDName[d] = '') or (CtDScope[d] < 0) then Exit;
  if (CtNameHashUsed + 1) * 2 > CtNameHashCap then
  begin
    { the rehash files every decl, d included (newest wins the slot); d
      still has to shadow the previous head of its chain }
    old := CtLookupHere(CtDScope[d], CtDName[d]);
    CtNameRehash;
    if old <> d then CtDShadow[d] := old;
    Exit;
  end;
  h := CtNameSlot(CtDScope[d], CtDName[d]);
  while CtNameHash[h] >= 0 do
  begin
    old := CtNameHash[h];
    { the rehash just above already filed d itself (it walks every decl,
      d included); shadowing itself would make every overload walk endless }
    if old = d then Exit;
    if (CtDScope[old] = CtDScope[d]) and (CtDName[old] = CtDName[d]) then
    begin
      CtDShadow[d] := old;     { overloads and redeclarations: newest first }
      CtNameHash[h] := d;
      Exit;
    end;
    h := (h + 1) mod Cardinal(CtNameHashCap);
  end;
  CtNameHash[h] := d;
  CtNameHashUsed := CtNameHashUsed + 1;
end;

procedure CtNameRehash;
var i, cap: Integer; h: Cardinal;
begin
  cap := CtNameHashCap * 2;
  if cap < 4096 then cap := 4096;
  SetLength(CtNameHash, cap);
  for i := 0 to cap - 1 do CtNameHash[i] := -1;
  CtNameHashCap := cap;
  CtNameHashUsed := 0;
  { reinsert only the head of each shadow chain: walk decls newest-last and
    keep the newest per (scope, name) }
  for i := 0 to CtDN - 1 do
    if (CtDName[i] <> '') and (CtDScope[i] >= 0) and ((CtDFlags[i] and cdfNoLookup) = 0) then
    begin
      h := CtNameSlot(CtDScope[i], CtDName[i]);
      while (CtNameHash[h] >= 0) and not ((CtDScope[CtNameHash[h]] = CtDScope[i]) and
            (CtDName[CtNameHash[h]] = CtDName[i])) do
        h := (h + 1) mod Cardinal(cap);
      if CtNameHash[h] < 0 then CtNameHashUsed := CtNameHashUsed + 1;
      CtNameHash[h] := i;     { later decls overwrite: the newest wins }
    end;
end;

function CtDecl(kind, scope: Integer; const name: AnsiString; tok: Integer): Integer;
var n: Integer;
begin
  if CtDN >= Length(CtDKind) then
  begin
    n := CtDN * 2 + 256;
    SetLength(CtDKind, n); SetLength(CtDScope, n); SetLength(CtDType, n); SetLength(CtDAccess, n);
    SetLength(CtDNextInScope, n); SetLength(CtDFlags, n); SetLength(CtDName, n); SetLength(CtDTok, n);
    SetLength(CtDBody, n); SetLength(CtDInner, n); SetLength(CtDBases, n); SetLength(CtDTarget, n);
    SetLength(CtDPattern, n); SetLength(CtDTParams, n); SetLength(CtDTArgs, n);
    SetLength(CtDDepth, n); SetLength(CtDIndex, n); SetLength(CtDPrev, n);
    SetLength(CtDMangled, n); SetLength(CtDLinkName, n); SetLength(CtDAliasOf, n); SetLength(CtDWeak, n); SetLength(CtDIVal, n);
    SetLength(CtDAlign, n); SetLength(CtDAlignReq, n); SetLength(CtDShadow, n);
    SetLength(CtDAbiTags, n); SetLength(CtDDisc, n); SetLength(CtDSeq, n); SetLength(CtDLambdaCtx, n);
    SetLength(CtDSpecFirst, n); SetLength(CtDSpecNext, n);
    SetLength(CtDNxTok, n); SetLength(CtDNxScope, n); SetLength(CtDNxDepth, n); SetLength(CtDNxNode, n); SetLength(CtDNxVal, n);
  end;
  Result := CtDN;
  CtDNxTok[Result] := -1; CtDNxScope[Result] := -1; CtDNxDepth[Result] := 0; CtDNxNode[Result] := -1; CtDNxVal[Result] := 0;
  CtDKind[Result] := kind; CtDScope[Result] := scope; CtDType[Result] := -1;
  CtDAccess[Result] := ctaNone; CtDNextInScope[Result] := -1; CtDFlags[Result] := 0;
  CtDName[Result] := name; CtDTok[Result] := tok; CtDBody[Result] := -1; CtDInner[Result] := -1;
  CtDBases[Result] := -1; CtDTarget[Result] := -1; CtDPattern[Result] := -1;
  CtDTParams[Result] := -1; CtDTArgs[Result] := -1; CtDDepth[Result] := 0; CtDIndex[Result] := 0;
  CtDPrev[Result] := -1; CtDMangled[Result] := ''; CtDLinkName[Result] := ''; CtDAliasOf[Result] := ''; CtDWeak[Result] := False; CtDIVal[Result] := 0;
  CtDAlign[Result] := 0; CtDAlignReq[Result] := -1; CtDShadow[Result] := -1;
  CtDAbiTags[Result] := ''; CtDDisc[Result] := 0; CtDSeq[Result] := -1; CtDLambdaCtx[Result] := -1;
  CtDSpecFirst[Result] := -1; CtDSpecNext[Result] := -1;
  CtDN := CtDN + 1;
  if scope >= 0 then
  begin
    if CtSLast[scope] < 0 then CtSFirst[scope] := Result
    else CtDNextInScope[CtSLast[scope]] := Result;
    CtSLast[scope] := Result;
    CtNameIndex(Result);
  end;
end;

{ a decl that opens a scope (namespace, class, enum, function) }
function CtDeclScoped(kind, scope: Integer; const name: AnsiString; tok, innerKind: Integer): Integer;
begin
  Result := CtDecl(kind, scope, name, tok);
  CtDInner[Result] := CtScope(innerKind, scope, Result);
end;

{ unqualified lookup through enclosing scopes only. Class bases,
  using-directives and ADL are layered on top by the sema unit (CxsLookup). }
function CtLookup(scope: Integer; const name: AnsiString): Integer;
var s, d: Integer;
begin
  s := scope;
  while s >= 0 do
  begin
    d := CtLookupHere(s, name);
    if d >= 0 then begin Result := d; Exit; end;
    s := CtSParent[s];
  end;
  Result := -1;
end;

function CtBase(ty, access: Integer; virt: Boolean): Integer;
var n: Integer;
begin
  if CtBN >= Length(CtBType) then
  begin
    n := CtBN * 2 + 64;
    SetLength(CtBType, n); SetLength(CtBAccess, n); SetLength(CtBVirtual, n); SetLength(CtBOffset, n);
  end;
  Result := CtBN;
  CtBType[Result] := ty; CtBAccess[Result] := access; CtBVirtual[Result] := virt; CtBOffset[Result] := 0;
  CtBN := CtBN + 1;
end;

{ ---------------------------------------------------------------- nodes }

var
  { the operands of __typeof__ (e): gcc's typeof is the type of e, never a
    reference, where decltype (e) of an lvalue is T& }
  CtNTypeofMark: array of Boolean;

procedure CtMarkTypeof(n: Integer);
var i, old: Integer;
begin
  if n < 0 then Exit;
  if n >= Length(CtNTypeofMark) then
  begin
    old := Length(CtNTypeofMark);
    SetLength(CtNTypeofMark, n * 2 + 1024);
    for i := old to Length(CtNTypeofMark) - 1 do CtNTypeofMark[i] := False;
  end;
  CtNTypeofMark[n] := True;
end;

function CtIsTypeofOperand(n: Integer): Boolean;
begin
  Result := (n >= 0) and (n < Length(CtNTypeofMark)) and CtNTypeofMark[n];
end;

function CtNode(kind, tok: Integer): Integer;
var n: Integer;
begin
  if CtNN_ >= Length(CtNKind) then
  begin
    n := CtNN_ * 2 + 1024;
    SetLength(CtNKind, n); SetLength(CtNTok, n); SetLength(CtNA, n); SetLength(CtNB, n);
    SetLength(CtNC, n); SetLength(CtNKid, n); SetLength(CtNNext, n); SetLength(CtNType, n);
    SetLength(CtNType2, n); SetLength(CtNCat, n); SetLength(CtNDecl, n); SetLength(CtNQual, n);
    SetLength(CtNTArgs, n); SetLength(CtNList, n); SetLength(CtNScope, n); SetLength(CtNIVal, n);
    SetLength(CtNFVal, n); SetLength(CtNStr, n); SetLength(CtNOp, n);
  end;
  Result := CtNN_;
  CtNKind[Result] := kind; CtNTok[Result] := tok; CtNA[Result] := -1; CtNB[Result] := -1;
  CtNC[Result] := -1; CtNKid[Result] := -1; CtNNext[Result] := -1; CtNType[Result] := -1;
  CtNType2[Result] := -1; CtNCat[Result] := ccPrvalue; CtNDecl[Result] := -1; CtNQual[Result] := -1;
  CtNTArgs[Result] := -1; CtNList[Result] := -1; CtNScope[Result] := -1; CtNIVal[Result] := 0;
  CtNFVal[Result] := 0; CtNStr[Result] := ''; CtNOp[Result] := '';
  CtNN_ := CtNN_ + 1;
end;

{ append `kid` to n's child chain; `last` is the caller's cursor (-1 at start) }
procedure CtAddKid(n, kid: Integer; var last: Integer);
begin
  if kid < 0 then Exit;
  if last < 0 then CtNKid[n] := kid else CtNNext[last] := kid;
  last := kid;
end;

function CtKidCount(n: Integer): Integer;
var k: Integer;
begin
  Result := 0;
  k := CtNKid[n];
  while k >= 0 do begin Inc(Result); k := CtNNext[k]; end;
end;

{ ---------------------------------------------------------------- printing (diagnostics, tests) }

function CtBuiltinName(b: Integer): AnsiString;
begin
  case b of
    ctbVoid: Result := 'void';       ctbBool: Result := 'bool';
    ctbChar: Result := 'char';       ctbSChar: Result := 'signed char';
    ctbUChar: Result := 'unsigned char'; ctbWChar: Result := 'wchar_t';
    ctbChar16: Result := 'char16_t'; ctbChar32: Result := 'char32_t';
    ctbChar8: Result := 'char8_t';
    ctbShort: Result := 'short';     ctbUShort: Result := 'unsigned short';
    ctbInt: Result := 'int';         ctbUInt: Result := 'unsigned int';
    ctbLong: Result := 'long';       ctbULong: Result := 'unsigned long';
    ctbLLong: Result := 'long long'; ctbULLong: Result := 'unsigned long long';
    ctbInt128: Result := '__int128'; ctbUInt128: Result := 'unsigned __int128';
    ctbFloat: Result := 'float';     ctbDouble: Result := 'double';
    ctbLDouble: Result := 'long double'; ctbFloat128: Result := '__float128';
    ctbNullptr: Result := 'decltype(nullptr)';
  else
    Result := '?';
  end;
end;

function CtDeclQualName(d: Integer): AnsiString;
var s: Integer;
begin
  Result := CtDName[d];
  s := CtDScope[d];
  while (s >= 0) and (CtSOwner[s] >= 0) do
  begin
    if (CtSKind[s] = cskNamespace) or (CtSKind[s] = cskClass) or (CtSKind[s] = cskEnum) then
      Result := CtDName[CtSOwner[s]] + '::' + Result;
    s := CtSParent[s];
  end;
end;

function CtCvText(cv: Integer): AnsiString;
begin
  Result := '';
  if (cv and CtCvConst) <> 0 then Result := Result + ' const';
  if (cv and CtCvVolatile) <> 0 then Result := Result + ' volatile';
end;

{ a readable spelling (not C, not mangled): `const int *`, `int (&)[3]` is
  written `ref(array 3 of int)` -- regular, for tests, not pretty }
function CtTypeStr(t: Integer): AnsiString;
var i: Integer;
begin
  if t < 0 then begin Result := '<none>'; Exit; end;
  case CtTKind[t] of
    ctkBuiltin: Result := CtBuiltinName(CtTB[t]);
    ctkPtr: Result := 'ptr(' + CtTypeStr(CtTSub[t]) + ')';
    ctkLRef: Result := 'ref(' + CtTypeStr(CtTSub[t]) + ')';
    ctkRRef: Result := 'rref(' + CtTypeStr(CtTSub[t]) + ')';
    ctkArray:
      if CtTN[t] < 0 then Result := 'array of ' + CtTypeStr(CtTSub[t])
      else Result := 'array ' + CtIntS(CtTN[t]) + ' of ' + CtTypeStr(CtTSub[t]);
    ctkFunc:
      begin
        Result := 'func(';
        for i := 0 to CtListLen(CtTList[t]) - 1 do
        begin
          if i > 0 then Result := Result + ', ';
          Result := Result + CtTypeStr(CtListAt(CtTList[t], i));
        end;
        if (CtTFlags[t] and ctfVariadic) <> 0 then Result := Result + ', ...';
        Result := Result + ') -> ' + CtTypeStr(CtTSub[t]);
      end;
    ctkClass, ctkEnum: Result := CtDeclQualName(CtTDecl[t]);
    ctkMemPtr: Result := 'memptr(' + CtTypeStr(CtTSub2[t]) + ', ' + CtTypeStr(CtTSub[t]) + ')';
    ctkTParam: Result := CtDName[CtTDecl[t]];
    ctkDependent: Result := 'typename ' + CtTypeStr(CtTSub[t]) + '::' + CtTName[t];
    ctkPack: Result := CtTypeStr(CtTSub[t]) + '...';
    ctkAuto: if CtTN[t] = 1 then Result := 'decltype(auto)' else Result := 'auto';
    ctkDecltype: Result := 'decltype(...)';
    ctkTrait:
      begin
        Result := CtTName[t] + '(';
        for i := 0 to CtListLen(CtTList[t]) - 1 do
        begin
          if i > 0 then Result := Result + ', ';
          Result := Result + CtTypeStr(CtListAt(CtTList[t], i));
        end;
        Result := Result + ')';
      end;
    ctkSpecial: Result := CtDeclQualName(CtTDecl[t]) + '<...>';
  else
    Result := '?';
  end;
  Result := Result + CtCvText(CtTCv[t]);
end;

{ ---------------------------------------------------------------- reset }

var
  CtResetGen: Integer = 0;   { counts CtReset: caches keyed by decl or scope check it }

procedure CtReset;
var i: Integer;
begin
  Inc(CtResetGen);
  CtTN_ := 0; CtTLPoolN := 0; CtLN := 0; CtDN := 0; CtBN := 0; CtAN := 0; CtSN := 0; CtNN_ := 0;
  CtTHashCap := 0; SetLength(CtTHash, 0);
  CtNameHashCap := 0; CtNameHashUsed := 0; SetLength(CtNameHash, 0);
  CtGlobal := CtScope(cskNamespace, -1, -1);
  for i := 0 to ctbLast do CtTBuiltin[i] := -1;
  for i := 1 to ctbLast do CtTBuiltin[i] := CtTyBuiltin(i);
end;
