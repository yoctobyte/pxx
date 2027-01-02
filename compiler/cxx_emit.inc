{ ============================================================================
  cxx_emit.inc -- the C++17 frontend's back half: C source from the typed
  tree (workstream A). The C goes to pxx's own C frontend unpreprocessed, so
  it is self-contained: every struct, prototype and global it needs is
  written here.

  Mapping:
  - a class is `struct cx<mangled type>`; a base subobject is a field b<i>
    (bases first, in declaration order), so derived-to-base is a member
    path, never pointer arithmetic; an empty class gets one char;
  - a reference is a pointer: a reference variable `T &r` is `T *r` and a use
    is `(*r)`; a bind (cnkCast cxcImplicit to a reference type) is `&(e)`;
  - a member function takes `this` first; a constructor is `void C1(this,..)`;
  - names: linker-visible entities use the Itanium symbol (cxx_abi_bridge.inc),
    extern "C" ones and main their own name; locals l<decl>_<name>;
  - a temporary is a function-level slot t<k>, filled by a comma expression;
  - destructors of locals run at the end of their block and before return,
    break and continue (cleanup stack).
  Not yet: virtual dispatch through vtables (waits on CxbVtable), exceptions,
  temporaries' destructors, templates.
  ============================================================================ }

var
  CxgTypes, CxgProtos, CxgGlobals, CxgFuncs, CxgFwd: AnsiString;
  { the constant-initialized references, defined after every global they
    can name (CxgConstRefInit) }
  CxgLateDefs: AnsiString;
  CxgStructDone: array of Integer;   { 0 not yet, 1 in progress, 2 written }
  CxgProtoDone: array of Boolean;
  CxgBody: AnsiString;               { the function being written }
  CxgTemps: AnsiString;              { its temporaries' declarations }
  CxgTempN: Integer = 0;
  CxgIndent: AnsiString = '';
  { cleanup stack: decls of locals with destructors; marks per scope }
  CxgClean: array of Integer;
  CxgCleanN: Integer = 0;
  { the statement each cleanup entry belongs to (the innermost block, for,
    while, do, switch or if being emitted when it was pushed): a goto
    destroys the objects of the statements it leaves }
  CxgCleanAt: array of Integer;
  CxgStmtNow: Integer = -1;
  CxgLoopMark: Integer = -1;         { cleanup depth at the innermost loop/switch }
  CxgLoopId: Integer = 0;            { identity of the innermost loop/switch (0 = none); for EH }
  CxgLoopIdN: Integer = 0;
  CxgIlaDone: AnsiString = '';   { the static initializer_list backing arrays declared }
  { a for loop whose condition declares a variable runs its step in the
    body, where that variable is in scope: `continue` there jumps to this
    label (cleaning down to CxgContMark, the body's own locals), not to the
    C loop's step. '' in every other loop }
  CxgContLabel: AnsiString = '';
  CxgContMark: Integer = 0;
  CxgInits: AnsiString;              { dynamic initialization of globals }
  CxgInitKey: array of Integer;      { ... one part per global, by source position }
  CxgInitPart: array of AnsiString;
  CxgInitN: Integer;
  { the variable CxgGlobalDecl just emitted is one definition shared by
    every object that uses it (weak: a class template's static member, an
    inline static member), so its initializer runs once, behind a guard }
  CxgDeclShared: Boolean = False;
  CxgSdtorN: Integer = 0;           { CxgStaticDtor's thunks (cxsdtorN) }
  CxgTlsNow: Boolean = False;       { emitting a thread_local: CxgStaticDtor registers per thread }
  CxgTlsHelp: Boolean = False;      { cxtl_atexit and its anchor are emitted }
  CxgExitUsed: Boolean = False;     { CxgSym renamed exit to cx_pxx_exit }
  CxgSret: Boolean = False;          { the function returns through cxret }
  CxgNrvo: Integer = -1;             { the local that IS *cxret (NRVO) }
  CxgNrvoEh: Boolean = False;        { it has an unwind record, ehc_cxnrvo }
  CxgSretDst: AnsiString = '';       { CxgCallInto: where the call's result goes }
  CxgConstInitNow: Boolean = False;  { emitting a global's constant initializer }
  { full-expression temporaries with destructors: names and classes }
  CxgFT: array of AnsiString;
  CxgFTC: array of Integer;
  CxgFTG: array of AnsiString;   { '' or the flag that says the temporary was made }
  CxgFTE: array of AnsiString;   { '' or its unwind record (CxgFTPush) }
  CxgFTN: Integer = 0;
  { the node CxgLhs is emitting as an lvalue: a wide bit-field read gets a
    cast to its declared type, its store must not }
  CxgLvalNode: Integer = -1;
  CxgRetSlot: Boolean = False;

{ the bytes of wide string literal n, its terminator included }
function CxgWideLitBytes(n: Integer): Int64;
var t, e: Integer;
begin
  Result := 0;
  t := CtUnqual(CtNType[n]);
  if (t < 0) or (CtTKind[t] <> ctkArray) then Exit;
  e := CtUnqual(CtTSub[t]);
  if (e >= 0) and (CtTKind[e] = ctkBuiltin) and (CtTB[e] = ctbChar16) then Result := CtTN[t] * 2
  else Result := CtTN[t] * 4;
end;

function CxgExpr(n: Integer): AnsiString; forward;

{ exception hooks, defined in cxx_eh.inc (workstream C) }
var
  CxgEhEnabled: Boolean = False;   { false: no registration, destructors stay direct }
procedure CxgEhRegister(d: Integer); forward;              { after a local with a destructor is constructed }
function CxgEhPopLine(d: Integer): AnsiString; forward;     { its cleanup line at scope exit, '' = direct dtor call }
function CxgEhLeaveTo(mark: Integer): AnsiString; forward;  { early exit to cleanup depth mark (-1 = return: every try): try_leave lines }
procedure CxgEhTry(n: Integer); forward;                    { a cnkTry statement }
function CxgEhThrow(n: Integer): AnsiString; forward;       { a cnkThrow expression }
function CxgTypeid(n: Integer): AnsiString; forward;        { a cnkTypeid expression }
function CxgDynCast(n: Integer): AnsiString; forward;      { a dynamic_cast needing the runtime check, '' when static }
procedure CxgEhFuncEnter(f: Integer); forward;
procedure CxgEhFuncLeave(f: Integer); forward;
function CxgEhFuncTail(f: Integer): AnsiString; forward;   { at the body's fall-through end, '' for most }
function CxgDeclarator(t: Integer; const inner: AnsiString): AnsiString; forward;
function CxgPtrToBase(const p: AnsiString; from, toCls: Integer): AnsiString; forward;
function CxgProtoSeen(const key: AnsiString): Boolean; forward;
procedure CxgNeedType(t: Integer; byValue: Boolean); forward;
function CxgBitWidth(d: Integer): AnsiString; forward;
function CxgByRef(t: Integer): Boolean; forward;
function CxgCallExpr(n: Integer): AnsiString; forward;
function CxgConstructInto(n: Integer; const addr: AnsiString): AnsiString; forward;
{ a member array whose bound did not fold is a hard error: emitted as
  `[]` it was a C flexible array member, 0 bytes, and the class silently
  smaller than g++ lays it out (llvm AlignedCharArrayUnion's
  `char buffer[std::max ({sizeof (T)...})]` made SmallDenseMap 8 bytes,
  not 40; its inline buckets overwrote what followed) }
{ an array bound the parser left as an expression, folded at emission }
function CxgFoldBound(e: Integer; var v: Int64): Boolean;
var why: AnsiString;
begin
  why := CxeWhy;
  Result := (e >= 0) and CxeEval(e, v) and (v >= 0);
  CxeWhy := why;
end;

function CxgTag(cls: Integer): AnsiString; forward;
procedure CxgCheckFieldBound(d: Integer);
var t, k, e, c: Integer; v: Int64; cs: AnsiString;
begin
  t := CtDType[d];
  k := 0;
  while (t >= 0) and (k < 16) do
  begin
    t := CtUnqual(t);
    if CtTKind[t] <> ctkArray then Exit;
    if CtTN[t] <= -2 then
    begin
      e := Integer(-2 - CtTN[t]);
      CxeWhy := '';
      if CxeEval(e, v) then Exit;   { folds now: the type was resolved earlier }
      c := -1; cs := '';
      if (CtDScope[d] >= 0) and (CtSKind[CtDScope[d]] = cskClass) then c := CtSOwner[CtDScope[d]];
      if c >= 0 then cs := ' of ' + CxgTag(c);
      CxsError(e, 'the array bound of member ' + CtDName[d] + cs +
               ' is not a constant expression pxx can evaluate (' + CxeWhy + ')');
      Exit;
    end;
    t := CtTSub[t];
    Inc(k);
  end;
end;

procedure CxgNeedStruct(cls: Integer); forward;
procedure CxgStmt(n: Integer); forward;
procedure CxgStmtInner(n: Integer); forward;
function CxgFnName(d: Integer; const variant: AnsiString): AnsiString; forward;
procedure CxgNeedProto(d: Integer; const variant: AnsiString); forward;
function CxgIsCConst(n: Integer): Boolean; forward;
function CxgTlsLazy(d: Integer): Boolean; forward;
procedure CxgAddInit(key: Integer; const part: AnsiString); forward;
function CxgVttSig(const sig: AnsiString): AnsiString; forward;
function CxgTakesVtt(d: Integer; const v: AnsiString): Boolean; forward;
function CxgDefaultInit(cls: Integer; const addr: AnsiString): AnsiString; forward;
function CxgImplCopy(cls: Integer): AnsiString; forward;
function CxgImplCopyM(cls: Integer; move: Boolean): AnsiString; forward;
function CxgSubFinish(const s: AnsiString; cls, mode: Integer; on_: Boolean): AnsiString; forward;
function CxgHasVBases(cls: Integer): Boolean; forward;
function CxgImplAssign(cls: Integer; move: Boolean): AnsiString; forward;
function CxgNontrivialAssign(c, depth: Integer): Boolean; forward;
function CxgDefaultedSpecial(d: Integer; const variant: AnsiString): Boolean; forward;
function CxgArrElem(t: Integer; var count: Int64): Integer; forward;
function CxgArrCtor(cls: Integer): AnsiString; forward;
function CxgArrNewCtor(cls: Integer; const p, i, n: AnsiString): AnsiString; forward;
function CxgArrPart(cls: Integer): AnsiString; forward;
function CxgEhDtorThunk(cls: Integer; cnt: Int64): AnsiString; forward;
function CxgEhDefaultNoThrow(cls, depth: Integer): Boolean; forward;
function CxgEhNoThrow(n, depth: Integer): Boolean; forward;
function CxgEhNothrowFn(g: Integer): Boolean; forward;
function CxgOpDeleteCall(cls: Integer; const p: AnsiString): AnsiString; forward;
var
  { a constructor that may throw after a subobject with a destructor was
    built (CxgSubFinish) }
  CxgSubNeed: Boolean;            { set by CxgCtorPrologue: this one may }
  CxgSubMode: Integer;            { its flavour: 0, 1 complete, 2 base object }
  CxgSubOn: Boolean = False;      { the constructor being emitted has the cleanup }
  CxgSubInTry: Boolean = False;   { its prologue goes into its function try block }
  CxgSubCase: Boolean = False;    { CxgDtorEpilogue: with case labels }
  CxgSubVars: AnsiString = '';    { set by CxgCtorPrologue, taken by CxgSubFinish: the variant
                                    members it initializes, a line "field:destructor call" each }
  CxgSubVarN: Integer = 0;
  CxgDtorTail: Boolean = False;   { the destructor being emitted has an epilogue }
  CxgDtorGoto: Boolean = False;   { and a return jumps to it }
function CxgArrDtor(cls: Integer): AnsiString; forward;
function CxgStaticDtor(t: Integer; const addr: AnsiString; var ptrSet: AnsiString): AnsiString; forward;
function CxgInitElem(e: Integer; const addr: AnsiString): AnsiString; forward;
function CxgNextAggMember(f: Integer): Integer; forward;
function CxgVptrStores(cls: Integer; const thisp: AnsiString): AnsiString; forward;

{ appended in place: `CxgBody := CxgBody + ...` copied the whole function
  body for every line, and a long function (gcc's cfgexpand.cc) took GBs }
procedure CxgLine(const s: AnsiString);
begin
  AppendString(CxgBody, CxgIndent);
  AppendString(CxgBody, s);
  AppendChar(CxgBody, #10);
end;

function CxgNL: AnsiString;
begin
  Result := #10;
end;

{ ---------------------------------------------------------------- names }

function CxgIsCLinkage(d: Integer): Boolean;
begin
  { a class member has C++ linkage even in an extern "C" block ([dcl.link]/5) }
  Result := (((CtDFlags[d] and cdfExternC) <> 0) and
             not ((CtDScope[d] >= 0) and (CtSKind[CtDScope[d]] = cskClass))) or
            ((CtDName[d] = 'main') and (CtDScope[d] = CtGlobal));
end;

{ is s a C identifier (an asm label usable as the emitted name) }
function CxgIsCIdent(const s: AnsiString): Boolean;
var i: Integer;
begin
  Result := False;
  if (s = '') or (s[1] in ['0'..'9']) then Exit;
  for i := 1 to Length(s) do
    if not (s[i] in ['A'..'Z', 'a'..'z', '0'..'9', '_']) then Exit;
  Result := True;
end;

function CxgSym(d: Integer; const variant: AnsiString): AnsiString;
begin
  { `T f(...) __asm__("name")` / `extern int v __asm__("name")`: the symbol
    is the label, as g++ has it (glibc's C++ headers redirect strtol and
    friends this way). A label that is not a C identifier keeps the usual
    name. }
  if (variant = '') and (d >= 0) and CxgIsCIdent(CtDLinkName[d]) then
  begin
    Result := CtDLinkName[d];
    Exit;
  end;
  if CxgIsCLinkage(d) and (variant = '') and (CxsMemberScopeClass(d) < 0) then
  begin
    Result := CtDName[d];
    { a C++ program imports libc, whose libc.so has no atexit (glibc keeps
      it in libc_nonshared.a: "undefined symbol: atexit" at run time), and
      pxx's exit path never runs glibc's __cxa_atexit list. atexit is the
      pxx runtime's table, the one main's return drains (static destructors
      are there too, CxgStaticDtor); exit drains it, then is libc's (which
      flushes stdio) }
    if (CtDKind[d] = cdkFunc) and (CtDScope[d] = CtGlobal) then
    begin
      if Result = 'atexit' then Result := '__pxx_atexit'
      else if Result = 'exit' then begin Result := 'cx_pxx_exit'; CxgExitUsed := True; end;
    end;
    Exit;
  end;
  { a structured binding'''s whole object at namespace scope (`[a,b]`; g++
    _ZDC1a1bE): this file'''s own, nothing else names it }
  if (d >= 0) and (Copy(CtDName[d], 1, 1) = '[') then
  begin
    Result := 'cxsb' + CtIntS(d);
    Exit;
  end;
  CxbErr := '';
  Result := CxbSymbol(d, variant);
  if (CxbErr <> '') or (Result = '') then
    Result := 'cxd' + CtIntS(d) + '_' + variant;
end;

var CxgTagMemo: array of AnsiString;

{ a class's C struct tag: its mangled type name, else cx d<decl>. Fixed at
  first use, so one class never gets two tags (a closure whose mangling
  succeeds only later would otherwise split into two C types) }
function CxgIsVaElem(cls: Integer): Boolean;
begin
  Result := (cls >= 0) and (CtDName[cls] = '__pxx_va_elem') and
            ((CtDScope[cls] < 0) or (CtSKind[CtDScope[cls]] = cskNamespace));
end;

function CxgTag(cls: Integer): AnsiString;
var s: AnsiString; i: Integer;
begin
  if cls >= Length(CxgTagMemo) then
  begin
    i := Length(CxgTagMemo);
    SetLength(CxgTagMemo, cls + cls div 2 + 1024);
    while i < Length(CxgTagMemo) do begin CxgTagMemo[i] := ''; Inc(i); end;
  end;
  if (cls >= 0) and (CxgTagMemo[cls] <> '') then begin Result := CxgTagMemo[cls]; Exit; end;
  { crtl's va_list control block (stdarg.h, pre-pulled for the C++ pass):
    the C stage lowers va_start/va_arg on ITS type, so the class is spelled
    as that type, and its definition comes from the stdarg include }
  if CxgIsVaElem(cls) then
  begin
    Result := '__pxx_va_elem';
    CxgTagMemo[cls] := Result;
    Exit;
  end;
  { an unnamed class: the C tag needs no ABI name, and two of them in one
    scope mangle alike (Ut_ is not numbered here) }
  if (cls >= 0) and (CtDName[cls] = '') and ((CtDFlags[cls] and cdfAnonymous) <> 0) and
     ((CtDFlags[cls] and cdfClosure) = 0) then
  begin
    Result := 'cxd' + CtIntS(cls);
    CxgTagMemo[cls] := Result;
    Exit;
  end;
  CxbErr := '';
  CxaSubReset;
  s := CxaMType(CxbType(CtTyClass(cls)));
  CxaSubReset;
  if (CxbErr <> '') or (s = '') then s := 'd' + CtIntS(cls);
  Result := 'cx' + s;
  if cls >= 0 then CxgTagMemo[cls] := Result;
end;

function CxgLocalName(d: Integer): AnsiString;
begin
  { a structured binding'''s whole object is named `[a,b]`: no C identifier }
  if Copy(CtDName[d], 1, 1) = '[' then Result := 'l' + CtIntS(d) + '_sb'
  else Result := 'l' + CtIntS(d) + '_' + CtDName[d];
end;

function CxgVarName(d: Integer): AnsiString;
var sk: Integer;
begin
  sk := -1;
  if CtDScope[d] >= 0 then sk := CtSKind[CtDScope[d]];
  if (CtDKind[d] = cdkParam) or (((sk = cskBlock) or (sk = cskFunc)) and ((CtDFlags[d] and cdfExtern) = 0)) then
    Result := CxgLocalName(d)
  else
  begin
    Result := CxgSym(d, '');
    { a dynamically initialized namespace-scope thread_local is reached
      through its per-thread wrapper (CxgGlobal) }
    if CxgTlsLazy(d) then Result := '(*cxtlw_' + Result + '())';
  end;
end;

{ ---------------------------------------------------------------- types }

function CxgBuiltinC(b: Integer): AnsiString;
begin
  case b of
    ctbVoid: Result := 'void';
    ctbBool: Result := '_Bool';
    ctbChar: Result := 'char';
    ctbSChar: Result := 'signed char';
    ctbUChar, ctbChar8: Result := 'unsigned char';
    ctbWChar: Result := 'int';
    ctbChar16: Result := 'unsigned short';
    ctbChar32: Result := 'unsigned int';
    ctbShort: Result := 'short';
    ctbUShort: Result := 'unsigned short';
    ctbInt: Result := 'int';
    ctbUInt: Result := 'unsigned int';
    ctbLong: Result := 'long';
    ctbULong: Result := 'unsigned long';
    ctbLLong: Result := 'long long';
    ctbULLong: Result := 'unsigned long long';
    ctbInt128: Result := '__int128';
    ctbUInt128: Result := 'unsigned __int128';
    ctbFloat: Result := 'float';
    ctbDouble: Result := 'double';
    ctbLDouble: Result := 'long double';
    ctbNullptr: Result := 'void *';
    ctbFloat128: Result := '__float128';
  else Result := 'int';
  end;
end;

function CxgEnumBase(t: Integer): Integer;
begin
  Result := CxtEnumUnderlying(CtTDecl[t]);
  if (Result < 0) or (CtTKind[Result] <> ctkBuiltin) then Result := CtTBuiltin[ctbInt];
end;

{ a declarator: the C spelling of type t around the name (or abstract) inner }
{ a pointer to member function is a pair, laid out as the ARM C++ ABI has
  it (functions need not sit at even addresses here, so the Itanium
  low-bit-of-p flag does not work): p the function's address, or its
  vtable offset for a virtual one; a twice the this adjustment, plus 1 for
  a virtual one. A pointer to data member is the member's offset, -1 the
  null value }
procedure CxgNeedMfp;
begin
  if CxgProtoSeen('struct cxmfp') then Exit;
  AppendString(CxgTypes, 'struct cxmfp { long p; long a; };' + #10 +
    'static struct cxmfp cxmfp_make (long p, long a) { struct cxmfp r; r.p = p; r.a = a; return r; }' + #10 +
    'static int cxmfp_nn (struct cxmfp x) { return x.p != 0 || (x.a & 1); }' + #10 +
    'static int cxmfp_eq (struct cxmfp x, struct cxmfp y) { return (!cxmfp_nn (x) && !cxmfp_nn (y)) || (x.p == y.p && x.a == y.a); }' + #10 +
    'static struct cxmfp cxmfp_adj (struct cxmfp x, long d) { x.a += d; return x; }' + #10 +
    'static long cxmp_adj (long v, long d) { return v == -1 ? -1 : v + d; }' + #10);
end;

function CxgDeclarator(t: Integer; const inner: AnsiString): AnsiString;
var s, p: AnsiString; i, l: Integer; bv: Int64;
begin
  if t < 0 then begin Result := 'int ' + inner; Exit; end;
  case CtTKind[t] of
    ctkMemPtr:
      begin
        if CtTKind[CtTSub[t]] = ctkFunc then begin CxgNeedMfp; s := 'struct cxmfp'; end else s := 'long';
        if inner = '' then Result := s else Result := s + ' ' + inner;
      end;
    ctkBuiltin:
      begin
        s := CxgBuiltinC(CtTB[t]);
        if (CtTCv[t] and CtCvVolatile) <> 0 then s := 'volatile ' + s;
        if inner = '' then Result := s else Result := s + ' ' + inner;
      end;
    ctkEnum:
      begin
        s := CxgBuiltinC(CtTB[CxgEnumBase(t)]);
        if inner = '' then Result := s else Result := s + ' ' + inner;
      end;
    ctkClass:
      begin
        if CtDKind[CtTDecl[t]] = cdkUnion then s := 'union ' else s := 'struct ';
        s := s + CxgTag(CtTDecl[t]);
        if (CtTCv[t] and CtCvVolatile) <> 0 then s := 'volatile ' + s;
        if inner = '' then Result := s else Result := s + ' ' + inner;
      end;
    ctkPtr, ctkLRef, ctkRRef:
      begin
        l := CtTSub[t];
        { a pointer to an array inside an array declarator, T (*name[N])[M]:
          the C stage refuses that spelling for a struct member or a
          parameter, so the pointee array gets a typedef of its own, as
          gcc's source has it (ira.h: move_table *ira_register_move_cost[N]) }
        if (CtTKind[l] = ctkArray) and (Pos('[', inner) > 0) then
        begin
          s := 'cxarr_' + CtIntS(l);
          if not CxgProtoSeen('typedef ' + s) then
          begin
            CxgNeedType(l, True);
            AppendString(CxgTypes, 'typedef ' + CxgDeclarator(l, s) + ';' + #10);
          end;
          Result := s + ' *' + inner;
        end
        else if (CtTKind[l] = ctkArray) or (CtTKind[l] = ctkFunc) then Result := CxgDeclarator(l, '(*' + inner + ')')
        else Result := CxgDeclarator(l, '*' + inner);
      end;
    ctkArray:
      begin
        { a bound that does not fold is a GNU variable-length array
          (`char w[n]` in a function): C keeps it, with its runtime sizeof.
          Written as `[]`, w had no storage and sizeof (w) was 1 }
        { a bound that folds now (its types complete) is its value: llvm
          AlignedCharArrayUnion's member `char buffer[std::max ({sizeof
          (T)...})]` passed CxgCheckFieldBound, then was written as the
          call, which C does not allow in a struct (ScopedPrinterTest) }
        if CtTN[t] >= 0 then s := '[' + CtIntS(CtTN[t]) + ']'
        else if (CtTN[t] < -1) and CxgFoldBound(Integer(-2 - CtTN[t]), bv) then s := '[' + CtIntS(bv) + ']'
        else if (CtTN[t] < -1) and (CtNType[-2 - CtTN[t]] >= 0) then s := '[' + CxgExpr(-2 - CtTN[t]) + ']'
        else s := '[]';
        Result := CxgDeclarator(CtTSub[t], inner + s);
      end;
    ctkFunc:
      begin
        { as the functions themselves are emitted (CxgSignature): a class
          returned by value that is not trivial for calls comes back
          through a hidden first pointer, and one passed by value goes by
          invisible reference. A pointer to `G ()` with G holding a
          shared_ptr was `struct G (*)(void)`, so a call through it read a
          struct return the function never made (googletest's
          ParameterizedTestSuiteInfo calling the INSTANTIATE generator:
          leveldb_tests crashed before its first test) }
        p := '';
        if (CtTSub[t] >= 0) and not CtIsRef(CtTSub[t]) and CxgByRef(CtTSub[t]) then
          p := CxgDeclarator(CtTyPtr(CtUnqual(CtTSub[t])), '');
        l := CtTList[t];
        for i := 0 to CtListLen(l) - 1 do
        begin
          if p <> '' then p := p + ', ';
          if not CtIsRef(CtListAt(l, i)) and CxgByRef(CtListAt(l, i)) then
            p := p + CxgDeclarator(CtTyPtr(CtUnqual(CtListAt(l, i))), '')
          else
            p := p + CxgDeclarator(CtListAt(l, i), '');
        end;
        if (CtTFlags[t] and ctfVariadic) <> 0 then
        begin
          if p <> '' then p := p + ', ...' else p := '...';
        end;
        if p = '' then p := 'void';
        if (CtTSub[t] >= 0) and not CtIsRef(CtTSub[t]) and CxgByRef(CtTSub[t]) then
          Result := 'void ' + inner + '(' + p + ')'
        else
          Result := CxgDeclarator(CtTSub[t], inner + '(' + p + ')');
      end;
    ctkTrait:
      begin
        if (CtTName[t] = '_Complex') then
          Result := '_Complex ' + CxgDeclarator(CtListAt(CtTList[t], 0), inner)
        else if CtTName[t] = '__builtin_va_list' then
          Result := '__builtin_va_list ' + inner
        else if CtVecBytes(t) > 0 then
          Result := '__attribute__ ((__pxx_vector_size__ (' + Copy(CtTName[t], 8, 9) + '))) ' + CxgDeclarator(CtVecElem(t), inner)
        else
          Result := 'int ' + inner;
      end;
  else
    Result := 'int /* ' + CtTypeStr(t) + ' */ ' + inner;
  end;
end;

{ make sure every class this type mentions is declared (by value: defined) }
{ pointer arithmetic, a subscript or a dereference strides by the pointee:
  a class only ever used through pointers was only forward-declared, and the
  C stage stepped `T *` over an incomplete T by one byte (gcc
  ipa-icf-gimple.cc: vec<ipa_jump_func>::operator[] instantiated where
  ipa_jump_func was never needed by value; jf = data + i bytes, cp-demangle
  -O2 crashed in ipa_vr::known_p) }
procedure CxgNeedPointee(n: Integer);
var t: Integer;
begin
  if (n < 0) or (CtNType[n] < 0) then Exit;
  t := CtUnqual(CtNonRef(CtNType[n]));
  if (t >= 0) and (CtTKind[t] = ctkPtr) and (CtTSub[t] >= 0) then CxgNeedType(CtUnqual(CtTSub[t]), True);
end;

procedure CxgNeedType(t: Integer; byValue: Boolean);
var i: Integer;
begin
  if t < 0 then Exit;
  case CtTKind[t] of
    ctkClass:
      if byValue then CxgNeedStruct(CtTDecl[t])
      else if (CtTDecl[t] < Length(CxgStructDone)) and (CxgStructDone[CtTDecl[t]] = 0) then
      begin
        if CtDKind[CtTDecl[t]] = cdkUnion then CxgFwd := CxgFwd + 'union ' + CxgTag(CtTDecl[t]) + ';' + #10
        else CxgFwd := CxgFwd + 'struct ' + CxgTag(CtTDecl[t]) + ';' + #10;
        CxgStructDone[CtTDecl[t]] := 3;   { forward-declared }
      end;
    ctkPtr, ctkLRef, ctkRRef: CxgNeedType(CtTSub[t], False);
    ctkArray: CxgNeedType(CtTSub[t], byValue);
    ctkFunc:
      begin
        { a class passed or returned by value is defined first: the C stage
          passed a struct whose type was still incomplete at the function
          type by address (gcc_target's scalar_mode_supported_p hook took
          an address for a scalar_mode, cc1 crashed in
          ix86_scalar_mode_supported_p) }
        CxgNeedType(CtTSub[t], True);
        for i := 0 to CtListLen(CtTList[t]) - 1 do
          CxgNeedType(CtListAt(CtTList[t], i), True);
      end;
  end;
end;

function CxgIsEmptyClass(cls: Integer): Boolean;
var d: Integer;
begin
  Result := False;
  if CtListLen(CtDBases[cls]) > 0 then Exit;
  if CtDInner[cls] < 0 then begin Result := True; Exit; end;
  d := CtSFirst[CtDInner[cls]];
  while d >= 0 do
  begin
    if CtDKind[d] = cdkField then Exit;
    d := CtDNextInScope[d];
  end;
  Result := True;
end;

{ a member of an empty class type (not an array, not a reference): it has
  no bytes of its own to store or copy, and under [[no_unique_address]]
  its one byte is another member's }
function CxgEmptyField(d: Integer): Boolean;
var t: Integer;
begin
  Result := False;
  if (CtDKind[d] <> cdkField) or CtIsRef(CtDType[d]) then Exit;
  t := CtUnqual(CtDType[d]);
  Result := CxsIsClassT(t) and (CtDKind[CtTDecl[t]] <> cdkUnion) and CxrIsEmpty(CtTDecl[t]);
end;

{ a [[no_unique_address]] member of an empty class: it shares its offset
  with what the layout put there }
function CxgNuaEmpty(d: Integer): Boolean;
var c: Integer;
begin
  Result := False;
  if (CtDKind[d] <> cdkField) or ((CtDFlags[d] and cdfNoUnique) = 0) or (CtDTarget[d] >= 0) then Exit;
  c := CxsClassOf(CtUnqual(CtDType[d]));
  Result := (c >= 0) and (CxbDSize(c) = 0);
end;

{ does union cls, or a member of it, carry an alignas? }
function CxgUnionAligned(cls: Integer): Boolean;
var d: Integer;
begin
  Result := CxbAlignReq(cls) > 0;
  if Result or (CtDInner[cls] < 0) then Exit;
  d := CtSFirst[CtDInner[cls]];
  while (d >= 0) and not Result do
  begin
    if (CtDKind[d] = cdkField) and (CxbAlignReq(d) > 0) then Result := True;
    d := CtDNextInScope[d];
  end;
end;

procedure CxgNeedStruct(cls: Integer);
var s, why: AnsiString; bl, i, d, bt, ft, n, k, off, cur, sz, al, tmp, bitEnd, j, gEnd, gMax: Integer;
    io, ik, iw: array of Integer;   { items: offset, kind (0 base, 1 field), which }
    grp: Boolean;
begin
  if cls >= Length(CxgStructDone) then
  begin
    i := Length(CxgStructDone);
    SetLength(CxgStructDone, CtDN + CtDN div 2 + 256);
    while i < Length(CxgStructDone) do begin CxgStructDone[i] := 0; Inc(i); end;
  end;
  if (CxgStructDone[cls] = 1) or (CxgStructDone[cls] = 2) then Exit;
  if CxgIsVaElem(cls) then begin CxgStructDone[cls] := 2; Exit; end;
  CxgStructDone[cls] := 1;
  bl := CtDBases[cls];
  for i := 0 to CtListLen(bl) - 1 do CxgNeedType(CtUnqual(CtBType[CtListAt(bl, i)]), True);
  if CtDInner[cls] >= 0 then
  begin
    d := CtSFirst[CtDInner[cls]];
    while d >= 0 do
    begin
      if CtDKind[d] = cdkField then CxgNeedType(CtDType[d], True);
      d := CtDNextInScope[d];
    end;
  end;
  if CtDKind[cls] = cdkUnion then s := 'union ' else s := 'struct ';
  s := s + CxgTag(cls) + ' {' + #10;
  CxbErr := '';
  if (CtDKind[cls] <> cdkUnion) and CxbLayout(cls) then
  begin
    { the Itanium layout: every member at its offset, a base as the bytes of
      its data size (tail padding and empty bases where g++ puts them) }
    n := 0;
    SetLength(io, 16); SetLength(ik, 16); SetLength(iw, 16);
    for i := 0 to CtListLen(bl) - 1 do
    begin
      if CtBVirtual[CtListAt(bl, i)] then Continue;
      bt := CtUnqual(CtBType[CtListAt(bl, i)]);
      if CxbNvDSize(CtTDecl[bt]) <= 0 then Continue;
      if n >= Length(io) then begin SetLength(io, n * 2); SetLength(ik, n * 2); SetLength(iw, n * 2); end;
      io[n] := CtBOffset[CtListAt(bl, i)]; ik[n] := 0; iw[n] := i; Inc(n);
    end;
    if CtDInner[cls] >= 0 then
    begin
      d := CtSFirst[CtDInner[cls]];
      while d >= 0 do
      begin
        if CtDKind[d] = cdkField then
        begin
          CxgCheckFieldBound(d);
          if n >= Length(io) then begin SetLength(io, n * 2); SetLength(ik, n * 2); SetLength(iw, n * 2); end;
          if CtDTarget[d] >= 0 then io[n] := CtDIVal[d] div 8 else io[n] := CtDIVal[d];
          ik[n] := 1; iw[n] := d; Inc(n);
        end;
        d := CtDNextInScope[d];
      end;
    end;
    { by offset (stable) }
    for i := 1 to n - 1 do
    begin
      k := i;
      while (k > 0) and (io[k - 1] > io[k]) do
      begin
        tmp := io[k]; io[k] := io[k - 1]; io[k - 1] := tmp;
        tmp := ik[k]; ik[k] := ik[k - 1]; ik[k - 1] := tmp;
        tmp := iw[k]; iw[k] := iw[k - 1]; iw[k - 1] := tmp;
        Dec(k);
      end;
    end;
    cur := 0;
    k := 0;
    bitEnd := -1;   { the bit after the last bit-field of the current run }
    for i := 0 to n - 1 do
    begin
      off := io[i];
      { the next bit-field of a run shares the bytes the last one ended in
        (vec_prefix's m_alloc : 31, m_using_auto_storage : 1) }
      if (ik[i] = 1) and (CtDTarget[iw[i]] >= 0) and (bitEnd >= 0) and (CtDIVal[iw[i]] >= bitEnd) and
         (CtDIVal[iw[i]] div 8 < cur) then
      begin
        d := iw[i];
        if CtDIVal[d] > bitEnd then
          s := s + '  ' + CxgDeclarator(CtDType[d], '') + ' : ' + CtIntS(CtDIVal[d] - bitEnd) + ';' + #10;
        s := s + '  ' + CxgDeclarator(CtDType[d], CtDName[d]) + ' : ' + CtIntS(CxbBitWidth(d)) + ';' + #10;
        bitEnd := CtDIVal[d] + CxbBitWidth(d);
        cur := (bitEnd + 7) div 8;
        Continue;
      end;
      if off > cur then
      begin
        s := s + '  char cxpad' + CtIntS(k) + '[' + CtIntS(off - cur) + '];' + #10;
        Inc(k);
        cur := off;
      end;
      { items at one offset where an empty [[no_unique_address]] member
        sits: an anonymous union of them, so each stays a member by its
        name (`union { struct EH h; long x; };`) }
      if (off >= 0) and ((off >= cur) or ((ik[i] = 1) and CxgNuaEmpty(iw[i]))) then
      begin
        gEnd := i;
        while (gEnd + 1 < n) and (io[gEnd + 1] = off) do Inc(gEnd);
        grp := False;
        for j := i to gEnd do
          if (ik[j] = 1) and CxgNuaEmpty(iw[j]) then grp := True;
        for j := i to gEnd do
          if (ik[j] = 1) and (CtDTarget[iw[j]] >= 0) then grp := False;   { not with a bit-field }
        if grp and (gEnd > i) then
        begin
          s := s + '  union {' + #10;
          gMax := 0;
          for j := i to gEnd do
          begin
            if ik[j] = 0 then
            begin
              bt := CtUnqual(CtBType[CtListAt(bl, iw[j])]);
              sz := CxbNvDSize(CtTDecl[bt]);
              s := s + '    char b' + CtIntS(iw[j]) + '[' + CtIntS(sz) + '];' + #10;
            end
            else
            begin
              if not CxbSizeAlign(CtDType[iw[j]], sz, al) then sz := 0;
              s := s + '    ' + CxgDeclarator(CtDType[iw[j]], CtDName[iw[j]]) + ';' + #10;
            end;
            if off + sz > gMax then gMax := off + sz;
          end;
          s := s + '  };' + #10;
          if gMax > cur then cur := gMax;
          bitEnd := -1;
          { the group's items are done: mark them past the loop's reach }
          for j := i + 1 to gEnd do io[j] := -1;
          Continue;
        end;
      end;
      if off < cur then Continue;
      if ik[i] = 0 then
      begin
        bt := CtUnqual(CtBType[CtListAt(bl, iw[i])]);
        sz := CxbNvDSize(CtTDecl[bt]);
        s := s + '  char b' + CtIntS(iw[i]) + '[' + CtIntS(sz) + '];' + #10;
        cur := off + sz;
        bitEnd := -1;
      end
      else
      begin
        d := iw[i];
        ft := CtDType[d];
        if CtDTarget[d] >= 0 then
        begin
          { a bit-field run: C lays consecutive bit-fields out as Itanium does }
          if CtDIVal[d] mod 8 <> 0 then
            s := s + '  ' + CxgDeclarator(ft, '') + ' : ' + CtIntS(CtDIVal[d] mod 8) + ';' + #10;
          s := s + '  ' + CxgDeclarator(ft, CtDName[d]) + ' : ' + CtIntS(CxbBitWidth(d)) + ';' + #10;
          bitEnd := CtDIVal[d] + CxbBitWidth(d);
          cur := (bitEnd + 7) div 8;
          Continue;
        end;
        CxgCheckFieldBound(d);
        if not CxbSizeAlign(ft, sz, al) then sz := 0;
        s := s + '  ' + CxgDeclarator(ft, CtDName[d]) + ';' + #10;
        cur := off + sz;
        bitEnd := -1;
      end;
    end;
    if CtDIVal[cls] > cur then s := s + '  char cxtail[' + CtIntS(CtDIVal[cls] - cur) + '];' + #10;
    s := s + '} __attribute__((packed, aligned(' + CtIntS(CtDAlign[cls]) + ')));' + #10;
    AppendString(CxgTypes, s);
    CxgStructDone[cls] := 2;
    Exit;
  end;
  { the layout failed: the members alone below drop every base. With a base
    that has data (or none pxx can lay out) that is a wrong size and wrong
    offsets, found only as a crash far away (cmGlobalCommonGenerator was 0x60
    bytes for g++'s 0x7d8, its base's layout failing unseen) }
  if CtDKind[cls] <> cdkUnion then
  begin
    why := CxbErr;
    for i := 0 to CtListLen(bl) - 1 do
    begin
      bt := CtUnqual(CtBType[CtListAt(bl, i)]);
      CxbSawIncomplete := False;
      if (CtTKind[bt] <> ctkClass) or (CtTDecl[bt] < 0) or not CxbLayout(CtTDecl[bt]) or
         (CxbNvDSize(CtTDecl[bt]) > 0) then
      begin
        { a base failing on a type the unit only declares: an instance
          named, never made or used (std::optional<ASTSourceDescriptor> in
          a signature, ASTSourceDescriptor never defined in clang
          Interpreter CodeCompletion.cpp). Emitted with its members alone }
        if CxbSawIncomplete and not CxbLayout(CtTDecl[bt]) then Break;
        if why = '' then why := 'the class cannot be laid out';
        CxsError(-1, 'pxx cannot lay out class ' + CtDName[cls] + ', which has bases: ' + why);
        Break;
      end;
    end;
  end;
  if CxgIsEmptyClass(cls) then s := s + '  char cx_empty;' + #10;
  if CtDInner[cls] >= 0 then
  begin
    d := CtSFirst[CtDInner[cls]];
    while d >= 0 do
    begin
      if CtDKind[d] = cdkField then
      begin
        ft := CtDType[d];
        CxgCheckFieldBound(d);
        if CtDTarget[d] >= 0 then
          s := s + '  ' + CxgDeclarator(ft, CtDName[d]) + ' : ' + CxgBitWidth(d) + ';' + #10
        else
          s := s + '  ' + CxgDeclarator(ft, CtDName[d]) + ';' + #10;
      end;
      d := CtDNextInScope[d];
    end;
  end;
  { a union under `#pragma pack`: the C stage would align it naturally, so
    give it the capped alignment the bridge computed (CxbLayoutUnion) }
  if (CtDKind[cls] = cdkUnion) and (CxbPackOf(cls) > 0) and CxbLayout(cls) then
    s := s + '} __attribute__((packed, aligned(' + CtIntS(CtDAlign[cls]) + ')));' + #10
  else
  { ...and one with an alignas, on it or on a member: the alignment the
    bridge computed, which the C stage cannot see in the members }
  if (CtDKind[cls] = cdkUnion) and CxgUnionAligned(cls) and CxbLayout(cls) then
    s := s + '} __attribute__((aligned(' + CtIntS(CtDAlign[cls]) + ')));' + #10
  else
    s := s + '};' + #10;
  AppendString(CxgTypes, s);
  CxgStructDone[cls] := 2;
end;

{ ---------------------------------------------------------------- helpers }

{ a bit-field's width: CtDTarget is the width expression }
function CxgBitWidth(d: Integer): AnsiString;
var v: Int64;
begin
  Result := '1';
  if CtDTarget[d] < 0 then Exit;
  if CxeEval(CtDTarget[d], v) then Result := CtIntS(v)
  else CxsError(CtDTarget[d], 'the width of bit-field `' + CtDName[d] + '` is not a constant pxx can evaluate: ' + CxeWhy);
end;

{ the vtable slot of a virtual function: waits on the ABI bridge }
function CxgVirtSlot(d: Integer; const variant: AnsiString): Integer;
begin
  Result := CxbVirtSlot(d, variant);
end;

function CxgNewTemp(t: Integer): AnsiString;
begin
  Result := 't' + CtIntS(CxgTempN);
  Inc(CxgTempN);
  CxgNeedType(t, True);
  AppendString(CxgTemps, '  ' + CxgDeclarator(t, Result) + ';' + #10);
end;

{ the offset of base class toCls inside class from (non-virtual paths) }
{ the offset of toCls in a complete top object, from its cur subobject at
  offset curOff: a non-virtual step adds the base's offset, a virtual one
  lands where top puts that virtual base (basic_ios is at 112 in
  basic_ostringstream, not at the 8 a complete basic_ostream has it) }
function CxgBaseOffIn(top, cur, curOff, toCls, depth: Integer): Integer;
var bl, i, bt, b, at: Integer;
begin
  Result := curOff;
  if (cur = toCls) or (depth > CXX_CLASS_DEPTH) then Exit;
  CxbLayout(cur);
  bl := CtDBases[cur];
  for i := 0 to CtListLen(bl) - 1 do
  begin
    b := CtListAt(bl, i);
    bt := CtUnqual(CtBType[b]);
    if CxsIsClassT(bt) and CxsDerivesFrom(CtTDecl[bt], toCls, 0) then
    begin
      at := -1;
      if CtBVirtual[b] then at := CxbVBaseOffset(top, CtTDecl[bt]);
      if at < 0 then at := curOff + CtBOffset[b];
      Result := CxgBaseOffIn(top, CtTDecl[bt], at, toCls, depth + 1);
      Exit;
    end;
  end;
end;

{ the offset of toCls in a complete from object }
function CxgBaseOff(from, toCls: Integer; depth: Integer): Integer;
begin
  Result := CxgBaseOffIn(from, from, 0, toCls, depth);
end;

function CxgClassPtrT(cls: Integer): AnsiString;
begin
  CxgNeedType(CtTyClass(cls), False);
  Result := CxgDeclarator(CtTyPtr(CtTyClass(cls)), '');
end;

{ a pointer to the toCls base of the object p (a C pointer expression) points to }
{ a plain C identifier: safe to write more than once }
function CxgIsIdent(const e: AnsiString): Boolean;
var i: Integer;
begin
  Result := e <> '';
  for i := 1 to Length(e) do
    if not (e[i] in ['A'..'Z', 'a'..'z', '0'..'9', '_']) then begin Result := False; Exit; end;
end;

{ is the path from class from to its base toCls through a virtual base? }
function CxgBasePathVirtual(from, toCls, depth: Integer): Boolean;
var bl, i, bt, b: Integer;
begin
  Result := False;
  if (from = toCls) or (depth > CXX_CLASS_DEPTH) then Exit;
  bl := CtDBases[from];
  for i := 0 to CtListLen(bl) - 1 do
  begin
    b := CtListAt(bl, i);
    bt := CtUnqual(CtBType[b]);
    if CxsIsClassT(bt) and ((CtTDecl[bt] = toCls) or CxsDerivesFrom(CtTDecl[bt], toCls, 0)) then
    begin
      Result := CtBVirtual[b] or CxgBasePathVirtual(CtTDecl[bt], toCls, depth + 1);
      Exit;
    end;
  end;
end;

{ char-pointer arithmetic from p (a char * expression naming a from
  object, evaluated as often as it is written) to its toCls base: a
  non-virtual step adds its fixed offset; a virtual one the vbase offset
  the object's vtable holds, since where a virtual base sits depends on the
  complete object (a B* into a C is not a B's layout) }
function CxgBasePath(const p: AnsiString; from, toCls, depth: Integer): AnsiString;
var bl, i, bt, b, sl: Integer; q: AnsiString;
begin
  Result := p;
  if (from = toCls) or (depth > CXX_CLASS_DEPTH) then Exit;
  CxbLayout(from);
  bl := CtDBases[from];
  for i := 0 to CtListLen(bl) - 1 do
  begin
    b := CtListAt(bl, i);
    bt := CtUnqual(CtBType[b]);
    if CxsIsClassT(bt) and ((CtTDecl[bt] = toCls) or CxsDerivesFrom(CtTDecl[bt], toCls, 0)) then
    begin
      sl := 0;
      if CtBVirtual[b] then sl := CxbVBaseSlot(from, CtTDecl[bt]);
      if CtBVirtual[b] and (sl <> 0) then
        q := '(' + p + ' + *(long *)(*(char **)' + p + ' + ' + CtIntS(sl * 8) + '))'
      else if CtBOffset[b] <> 0 then
        q := '(' + p + ' + ' + CtIntS(CtBOffset[b]) + ')'
      else q := p;
      Result := CxgBasePath(q, CtTDecl[bt], toCls, depth + 1);
      Exit;
    end;
  end;
end;

{ a user-level derived* -> base* conversion: through a virtual base the
  offset comes from the object's vtable. Not for constructors and
  destructors, whose vptr is not set yet when they reach bases: those keep
  CxgPtrToBase's fixed, complete-object offsets }
function CxgPtrToBaseDyn(const p: AnsiString; from, toCls: Integer): AnsiString;
var tmp: AnsiString;
begin
  if CxgBasePathVirtual(from, toCls, 0) then
  begin
    { p is read once per virtual step: a temporary unless it is a name }
    if CxgIsIdent(p) then tmp := '((char *)' + p + ')'
    else
    begin
      tmp := CxgNewTemp(CtTyPtr(CtTBuiltin[ctbChar]));
      Result := '(' + tmp + ' = (char *)(' + p + '), ((' + CxgClassPtrT(toCls) + ')' +
                CxgBasePath(tmp, from, toCls, 0) + '))';
      Exit;
    end;
    Result := '((' + CxgClassPtrT(toCls) + ')' + CxgBasePath(tmp, from, toCls, 0) + ')';
    Exit;
  end;
  Result := CxgPtrToBase(p, from, toCls);
end;

function CxgPtrToBase(const p: AnsiString; from, toCls: Integer): AnsiString;
var off: Integer;
begin
  off := CxgBaseOff(from, toCls, 0);
  if off = 0 then Result := '((' + CxgClassPtrT(toCls) + ')(' + p + '))'
  else Result := '((' + CxgClassPtrT(toCls) + ')((char *)(' + p + ') + ' + CtIntS(off) + '))';
end;

function CxgIsClassVal(t: Integer): Boolean;
begin
  Result := CxsIsClassT(CtUnqual(t));
end;

{ the class has a destructor to call (user-declared, or members/bases with one) }
function CxgDtorOf(cls: Integer): Integer;
var d: Integer;
begin
  Result := -1;
  if CtDInner[cls] < 0 then Exit;
  d := CtSFirst[CtDInner[cls]];
  while d >= 0 do
  begin
    if (CtDKind[d] = cdkFunc) and ((CtDFlags[d] and cdfDtor) <> 0) then begin Result := d; Exit; end;
    d := CtDNextInScope[d];
  end;
end;

function CxgNeedsDtor(cls: Integer; depth: Integer): Boolean;
var d, bl, i, t: Integer;
begin
  { a destructor defaulted on its first declaration and not virtual is
    trivial when the bases' and members' are ([class.dtor]/8): no call,
    and the class stays trivial for calls (std::pair's __pair_base has
    `~__pair_base() = default;`, so pair<bool, size_t> came back through
    a hidden pointer libstdc++.so never wrote) }
  d := CxgDtorOf(cls);
  Result := (d >= 0) and not (((CtDFlags[d] and cdfDefaulted) <> 0) and ((CtDFlags[d] and (cdfVirtual or cdfDeleted)) = 0));
  { a union destroys no member implicitly ([class.dtor]/7): only its own
    declared destructor counts }
  if Result or (depth > CXX_CLASS_DEPTH) or (CtDKind[cls] = cdkUnion) then Exit;
  bl := CtDBases[cls];
  for i := 0 to CtListLen(bl) - 1 do
    if CxgNeedsDtor(CtTDecl[CtUnqual(CtBType[CtListAt(bl, i)])], depth + 1) then begin Result := True; Exit; end;
  if CtDInner[cls] < 0 then Exit;
  d := CtSFirst[CtDInner[cls]];
  while d >= 0 do
  begin
    if CtDKind[d] = cdkField then
    begin
      t := CtUnqual(CtDType[d]);
      while CtTKind[t] = ctkArray do t := CtUnqual(CtTSub[t]);
      if CxsIsClassT(t) and CxgNeedsDtor(CtTDecl[t], depth + 1) then begin Result := True; Exit; end;
    end;
    d := CtDNextInScope[d];
  end;
end;

{ the destructor call on the object at address addr (a C expression) }
function CxgDtorCall(cls: Integer; const addr: AnsiString): AnsiString;
var d: Integer;
begin
  d := CxgDtorOf(cls);
  if d >= 0 then
  begin
    CxgNeedProto(d, '1');
    Result := CxgFnName(d, '1') + '(' + addr + ')';
  end
  else
  begin
    CxgNeedProto(-cls - 2, 'D');
    Result := 'cximpl_dtor_' + CxgTag(cls) + '(' + addr + ')';
  end;
end;

{ a class the Itanium ABI passes and returns through memory: a non-trivial
  copy constructor or destructor }
function CxgByRef(t: Integer): Boolean;
begin
  Result := False;
  if t < 0 then Exit;
  t := CtUnqual(t);
  if not CxsIsClassT(t) then Exit;
  Result := CxsNontrivialCopy(CtTDecl[t], 0) or CxgNeedsDtor(CtTDecl[t], 0);
end;

{ a temporary object destroyed at the end of the full expression }
function CxgObjTemp(t: Integer): AnsiString;
begin
  Result := CxgNewTemp(CtUnqual(t));
  if CxsIsClassT(CtUnqual(t)) and CxgNeedsDtor(CtTDecl[CtUnqual(t)], 0) then
  begin
    if CxgFTN >= Length(CxgFT) then
    begin
      SetLength(CxgFT, CxgFTN * 2 + 16);
      SetLength(CxgFTC, CxgFTN * 2 + 16);
      SetLength(CxgFTG, CxgFTN * 2 + 16);
      SetLength(CxgFTE, CxgFTN * 2 + 16);
    end;
    CxgFT[CxgFTN] := Result;
    CxgFTC[CxgFTN] := CtTDecl[CtUnqual(t)];
    CxgFTG[CxgFTN] := '';
    CxgFTE[CxgFTN] := '';
    Inc(CxgFTN);
  end;
end;

{ ', <push>, ' for full-expression temporary nm once it is constructed: a
  throw later in the full-expression destroys it while the stack unwinds
  ([except.ctor]/2). Its normal destruction (CxgFTDtor) drops the record
  again. Without it `f (R (1), R (-1))` never destroyed the R (1)
  (bug-c-cxx17-a-throw-leaks-the-temporaries-of-its-full-expression).
  Empty when nm is no such temporary or exceptions are off; the caller
  puts it between the construction and the use: `(init, push, tmp)` }
function CxgFTPush(const nm: AnsiString): AnsiString;
var i: Integer; r: AnsiString;
begin
  Result := '';
  if not CxgEhEnabled then Exit;
  i := CxgFTN - 1;
  while (i >= 0) and (CxgFT[i] <> nm) do Dec(i);
  if (i < 0) or (CxgFTE[i] <> '') then Exit;
  r := 'eht' + CtIntS(CxgTempN);
  Inc(CxgTempN);
  AppendString(CxgTemps, '  pxx_cxx_cleanup ' + r + ';' + #10);
  CxgFTE[i] := r;
  Result := 'pxx_cxx_cleanup_push(&' + r + ', ' + CxgEhDtorThunk(CxgFTC[i], -1) + ', (void *)&' + nm + '), ';
end;

{ the destructor call of full-expression temporary i; one made in only
  one arm of ?:, && or || runs only if that arm did ([class.temporary]/4
  with [expr.cond]): its flag says so, and is cleared again for a loop's
  next round. Unconditional, cmake's cmCTestBuildCommand
  (`!Target.empty() ? Target : M->GetSafe("CTEST_BUILD_TARGET")`) freed
  the std::string the true arm never built }
function CxgFTDtor(i: Integer): AnsiString;
begin
  Result := CxgDtorCall(CxgFTC[i], '&' + CxgFT[i]);
  if CxgFTE[i] <> '' then Result := '(pxx_cxx_cleanup_drop(&' + CxgFTE[i] + '), ' + Result + ')';
  if CxgFTG[i] <> '' then
    Result := '(' + CxgFTG[i] + ' ? (' + Result + ', (void)(' + CxgFTG[i] + ' = 0)) : (void)0)';
end;

{ arm s made the temporaries since mark: flag each not flagged already (an
  inner arm's flag implies this one ran) and set the flags as s runs }
function CxgGuardArm(mark: Integer; const s: AnsiString): AnsiString;
var i: Integer; g: AnsiString;
begin
  Result := s;
  for i := CxgFTN - 1 downto mark do
    if CxgFTG[i] = '' then
    begin
      g := 'tg' + CtIntS(CxgTempN);
      Inc(CxgTempN);
      AppendString(CxgTemps, '  int ' + g + ' = 0;' + #10);
      CxgFTG[i] := g;
      Result := g + ' = 1, ' + Result;
    end;
  if Result <> s then Result := '(' + Result + ')';
end;

{ the node behind no-op casts to its own class type }
function CxgStripSame(e: Integer): Integer;
begin
  { (the parentheses sema puts around a default member initializer too:
    `struct S { std::string a, t = "tt"; }; S s = {"abc"};` copied t
    bitwise, its short buffer pointer still pointing into the temporary) }
  while (e >= 0) and CxsIsClassT(CtUnqual(CtNType[e])) do
    if (CtNKind[e] = cnkCast) and (CtNA[e] >= 0) and (CtUnqual(CtNType[CtNA[e]]) = CtUnqual(CtNType[e])) then e := CtNA[e]
    else if (CtNKind[e] = cnkComma) and (CtNA[e] < 0) and (CtNIVal[e] = 1) and (CtNB[e] >= 0) and
            (CtUnqual(CtNType[CtNB[e]]) = CtUnqual(CtNType[e])) then e := CtNB[e]
    else Break;
  Result := e;
end;

{ the function type call n calls: its declaration's, or the callee's (a
  pointer to function, a reference, a function-typed value); -1 for none }
function CxgCallFnType(n: Integer): Integer;
var callee: Integer;
begin
  if CtNDecl[n] >= 0 then begin Result := CtDType[CtNDecl[n]]; Exit; end;
  Result := -1;
  callee := CtNA[n];
  if (callee < 0) or (CtNType[callee] < 0) then Exit;
  Result := CtUnqual(CtNonRef(CtNType[callee]));
  if CtTKind[Result] = ctkPtr then Result := CtUnqual(CtTSub[Result]);
  if CtTKind[Result] <> ctkFunc then Result := -1;
end;

{ a call that returns its class value through a hidden pointer (through a
  function pointer too: copied bitwise out of a slot of its own, a
  std::string's short buffer pointer still pointed into the slot) }
function CxgIsSretCall(e: Integer): Boolean;
var ft: Integer;
begin
  Result := False;
  e := CxgStripSame(e);
  if (e < 0) or (CtNKind[e] <> cnkCall) then Exit;
  ft := CxgCallFnType(e);
  if (ft < 0) or (CtTSub[ft] < 0) or CtIsRef(CtTSub[ft]) then Exit;
  Result := CxgByRef(CtTSub[ft]);
end;

{ the call e, its result constructed at addr }
function CxgCallInto(e: Integer; const addr: AnsiString): AnsiString;
begin
  e := CxgStripSame(e);
  CxgSretDst := addr;
  Result := CxgCallExpr(e);
  CxgSretDst := '';
end;

{ a class prvalue e constructed straight at addr, when it can be }
{ cxx_lambda.inc (claude-pxx2) }
function CxgLambda(n: Integer): AnsiString; forward;
function CxgLambdaInto(n: Integer; const addr: AnsiString): AnsiString; forward;
function CxgLambdaConv(d: Integer): Boolean; forward;   { a capture-less closure's conversion to a function pointer }

function CxgCondArmsInto(x: Integer; const addr: AnsiString; var s: AnsiString): Boolean; forward;
function CxgStaticListArray(n, t: Integer): AnsiString; forward;

{ the class of braced list n when it initializes an aggregate with bases
  (C++17 [dcl.init.aggr]), else -1. Sema gives every base an element, the
  first ones of the list. A base sits in the C struct as raw bytes at its
  offset (CxgNeedStruct), which a designated initializer cannot name, so
  such a list is built in place (CxgListInto), never as a C initializer. }
function CxgListBases(n: Integer): Integer;
var t: Integer;
begin
  Result := -1;
  if (n < 0) or (CtNKind[n] <> cnkInitList) or (CtNKid[n] < 0) then Exit;
  t := CtUnqual(CtNType[n]);
  if (t < 0) or (CtTKind[t] = ctkArray) then Exit;
  Result := CxsClassOf(t);
  if (Result < 0) or (CtListLen(CtDBases[Result]) = 0) then Result := -1;
end;

{ the class of braced list n when it is built in place (CxgListInto): it
  has bases, or one of its class members is constructed by its element
  (a constructor, a call returning through a hidden pointer, a nested list
  built in place). Such a member built in a temporary of the C compound
  literal and copied by bytes kept pointers into that temporary
  (`struct P { std::string k; }; P p{"ab"};`, std::string's short-string
  pointer: free(): invalid pointer) }
function CxgListInPlace(n: Integer): Integer; forward;

{ braced list n for an array whose elements are built in place: one of
  them is (a constructor, a call returning through a hidden pointer, a
  class list built in place, a nested such array list). As a member of a
  class list, the array was a C compound literal's and each std::string
  copied out by bytes (`struct A2 { std::string e[2]; }; A2 T = {{
  "BOOL", "PATH" }};`, cmake's std::array<std::string, 7>
  cmCacheEntryTypes, cmState.cxx: free(): invalid size at exit) }
function CxgArrListInPlace(n: Integer): Boolean;
var t, k, x: Integer;
begin
  Result := False;
  if (n < 0) or (CtNKind[n] <> cnkInitList) or (CtNKid[n] < 0) then Exit;
  t := CtUnqual(CtNType[n]);
  if (t < 0) or (CtTKind[t] <> ctkArray) then Exit;
  k := CtNKid[n];
  while k >= 0 do
  begin
    x := CxgStripSame(k);
    if (x >= 0) and ((CtNKind[x] = cnkConstruct) or CxgIsSretCall(x) or
       (CxgListInPlace(x) >= 0) or CxgArrListInPlace(x)) then
    begin Result := True; Exit; end;
    k := CtNNext[k];
  end;
end;

{ what `this` is in the C text, when not the function's own: the object a
  braced list builds, inside one of its default member initializers }
var CxgThisText: AnsiString = '';

function CxgUsesThis(n: Integer): Boolean;
var k: Integer;
begin
  Result := False;
  if n < 0 then Exit;
  if CtNKind[n] = cnkThis then begin Result := True; Exit; end;
  if CxgUsesThis(CtNA[n]) or CxgUsesThis(CtNB[n]) or CxgUsesThis(CtNC[n]) then begin Result := True; Exit; end;
  k := CtNKid[n];
  while k >= 0 do
  begin
    if CxgUsesThis(k) then begin Result := True; Exit; end;
    k := CtNNext[k];
  end;
end;

{ element k is a default member initializer that reads its own object }
function CxgSelfInit(k: Integer): Boolean;
begin
  Result := (CtNKind[k] = cnkComma) and (CtNStr[k] = 'dmi') and CxgUsesThis(CtNB[k]);
end;

function CxgListInPlace(n: Integer): Integer;
var t, k, x, f: Integer;
begin
  Result := CxgListBases(n);
  if Result >= 0 then Exit;
  if (n < 0) or (CtNKind[n] <> cnkInitList) or (CtNKid[n] < 0) or (CtNStr[n] = 'static') then Exit;
  t := CtUnqual(CtNType[n]);
  if (t < 0) or (CtTKind[t] = ctkArray) then Exit;
  f := CxsClassOf(t);
  if (f < 0) or (CtDInner[f] < 0) or (CtDKind[f] = cdkUnion) then Exit;
  k := CtNKid[n];
  while k >= 0 do
  begin
    x := CxgStripSame(k);
    if (x >= 0) and ((CtNKind[x] = cnkConstruct) or CxgIsSretCall(x) or (CxgListInPlace(x) >= 0) or
       CxgArrListInPlace(x) or CxgSelfInit(k)) then
    begin Result := f; Exit; end;
    k := CtNNext[k];
  end;
end;

function CxgInitInto(e: Integer; const addr: AnsiString; var s: AnsiString): Boolean; forward;

{ array list n built element by element into array lvalue arr (on zeroed
  storage): a C comma expression; the slots it leaves out of a class
  array that needs a constructor are default-constructed }
function CxgArrListInto(n: Integer; const arr: AnsiString): AnsiString;
var t, k, idx, cls: Integer; a, s: AnsiString;
begin
  t := CtUnqual(CtNType[n]);
  Result := '((void)0';
  idx := 0;
  k := CtNKid[n];
  while k >= 0 do
  begin
    a := '(' + arr + ')[' + CtIntS(idx) + ']';
    if CxgArrListInPlace(CxgStripSame(k)) then Result := Result + ', ' + CxgArrListInto(CxgStripSame(k), a)
    else if CxgInitInto(k, '&' + a, s) then Result := Result + ', (void)(' + s + ')'
    else Result := Result + ', (' + a + ' = ' + CxgExpr(k) + ')';
    Inc(idx);
    k := CtNNext[k];
  end;
  if CtTN[t] > idx then
  begin
    cls := CxsClassOf(CtUnqual(CtTSub[t]));
    if (cls >= 0) and CxgNeedsCtor(cls, 0) then
      Result := Result + ', ' + CxgArrCtor(cls) + '(' + arr + ', ' + CtIntS(idx) + ', ' + CtIntS(CtTN[t]) + ')';
  end;
  Result := Result + ')';
end;

{ ', <push>' for a just-built subobject of type t at address a of an
  aggregate still being built, and its drop put in front of drops: a
  later element that throws destroys it ([dcl.init.aggr]/9 with
  [except.ctor]/3). `A a = { T (1), T (-2) };` left the T (1) }
function CxgAggPush(t: Integer; const a: AnsiString; var drops: AnsiString): AnsiString;
var ec, cls: Integer; cnt: Int64; r, th: AnsiString;
begin
  Result := '';
  if not CxgEhEnabled or (t < 0) then Exit;
  t := CtUnqual(t);
  ec := CxgArrElem(t, cnt);
  if ec >= 0 then
  begin
    if not CxgNeedsDtor(ec, 0) then Exit;
    th := CxgEhDtorThunk(ec, cnt);
  end
  else
  begin
    if not CxsIsClassT(t) then Exit;
    cls := CtTDecl[t];
    if not CxgNeedsDtor(cls, 0) then Exit;
    th := CxgEhDtorThunk(cls, -1);
  end;
  r := 'ehg' + CtIntS(CxgTempN);
  Inc(CxgTempN);
  AppendString(CxgTemps, '  pxx_cxx_cleanup ' + r + ';' + #10);
  Result := ', pxx_cxx_cleanup_push(&' + r + ', ' + th + ', (void *)(' + a + '))';
  drops := ', pxx_cxx_cleanup_drop(&' + r + ')' + drops;
end;

{ build aggregate-with-bases list n at addr (a C pointer expression): a C
  comma expression. Zeroed first (value-initialization of what the list
  leaves out), then each base at its offset and each member in order. }
function CxgListInto(n: Integer; const addr: AnsiString): AnsiString;
var cls, bl, i, b, bc, k, f, ft: Integer; p, ba, ma, sThis, drops: AnsiString; un: Boolean;
begin
  drops := '';
  cls := CxgListInPlace(n);
  CxgNeedType(CtUnqual(CtNType[n]), True);
  p := '(' + CxgClassPtrT(cls) + ')(' + addr + ')';
  { an empty class has no bytes to zero: its one byte may be another
    member's (a [[no_unique_address]] `EH<E2> e {}` over A::x) }
  if CxrIsEmpty(cls) then Result := '((void)0'
  else Result := '(__builtin_memset(' + p + ', 0, sizeof (*' + p + '))';
  bl := CtDBases[cls];
  k := CtNKid[n];
  for i := 0 to CtListLen(bl) - 1 do
  begin
    if k < 0 then Break;
    b := CtListAt(bl, i);
    bc := CxsClassOf(CtUnqual(CtBType[b]));
    ba := '((' + CxgClassPtrT(bc) + ')((char *)' + p + ' + ' + CtIntS(CtBOffset[b]) + '))';
    if CxgListInPlace(k) >= 0 then Result := Result + ', ' + CxgListInto(k, ba)
    else Result := Result + ', ' + CxgInitElem(k, ba);
    if CtNNext[k] >= 0 then Result := Result + CxgAggPush(CtBType[b], ba, drops);
    k := CtNNext[k];
  end;
  un := CtDKind[cls] = cdkUnion;
  f := CxsUnionPick(n, cls);
  if f < 0 then f := CxgNextAggMember(CtSFirst[CtDInner[cls]]);
  while (k >= 0) and (f >= 0) do
  begin
    ma := '(' + p + ')->' + CtDName[f];
    ft := CtUnqual(CtDType[f]);
    sThis := CxgThisText;
    if CxgSelfInit(k) then CxgThisText := '(' + p + ')';
    if CxgListInPlace(CxgStripSame(k)) >= 0 then Result := Result + ', ' + CxgListInto(CxgStripSame(k), '&' + ma)
    else if (CtTKind[ft] = ctkArray) and CxgArrListInPlace(CxgStripSame(k)) then
      Result := Result + ', ' + CxgArrListInto(CxgStripSame(k), ma)
    else if CtNKind[CxgStripSame(k)] = cnkConstruct then Result := Result + ', ' + CxgConstructInto(CxgStripSame(k), '&' + ma)
    else if CxgIsSretCall(k) then Result := Result + ', ' + CxgCallInto(k, '&' + ma)
    else if (CtTKind[ft] = ctkArray) and (CtNKind[k] = cnkStrLit) and (CtNIVal[k] <= 1) then
      Result := Result + ', __builtin_strncpy(' + ma + ', ' + CxgExpr(k) + ', sizeof (' + ma + '))'
    else if (CtTKind[ft] = ctkArray) and (CtNKind[k] = cnkStrLit) then
      { a wide literal: strncpy stopped at its first zero byte. The rest
        zero-filled, as strncpy does, and no more read than it has }
      Result := Result + ', __builtin_memset(' + ma + ', 0, sizeof (' + ma + ')), __builtin_memcpy(' + ma + ', ' +
        CxgExpr(k) + ', ' + CtIntS(CxgWideLitBytes(k)) + ' < sizeof (' + ma + ') ? ' + CtIntS(CxgWideLitBytes(k)) +
        ' : sizeof (' + ma + '))'
    else if CtTKind[ft] = ctkArray then
      Result := Result + ', __builtin_memcpy(' + ma + ', ' + CxgExpr(k) + ', sizeof (' + ma + '))'
    else Result := Result + ', (' + ma + ' = ' + CxgExpr(k) + ')';
    CxgThisText := sThis;
    if not un and (CtNNext[k] >= 0) then
    begin
      if CtTKind[ft] = ctkArray then Result := Result + CxgAggPush(ft, ma, drops)
      else Result := Result + CxgAggPush(ft, '&' + ma, drops);
    end;
    k := CtNNext[k];
    f := CxgNextAggMember(CtDNextInScope[f]);
  end;
  Result := Result + drops + ')';
end;

function CxgInitInto(e: Integer; const addr: AnsiString; var s: AnsiString): Boolean;
var x: Integer;
begin
  Result := True;
  x := CxgStripSame(e);
  if CtNKind[x] = cnkConstruct then s := CxgConstructInto(x, addr)
  else if CxgIsSretCall(x) then s := CxgCallInto(x, addr)
  else if CtNKind[x] = cnkLambda then s := CxgLambdaInto(x, addr)
  else if CxgListInPlace(x) >= 0 then s := CxgListInto(x, addr)
  { c ? B : C of class type: each branch constructed at addr. Built into a
    temporary and copied bitwise, a std::string kept its short-string
    pointer into the temporary (libcody's `words.size () == 2 ? words[1]
    : u8"malformed error response"`: free(): invalid size) }
  else if (CtNKind[x] = cnkCond) and (CtNCat[x] = ccPrvalue) and CxgCondArmsInto(x, addr, s) then
  else Result := False;
end;

{ class prvalue e built in a temporary of the full-expression (destroyed at
  its end); s is a C expression naming that object }
function CxgObjTempInto(e: Integer; var s: AnsiString): Boolean;
var tmp, init: AnsiString; mark: Integer;
begin
  mark := CxgFTN;
  tmp := CxgObjTemp(CtUnqual(CtNType[e]));
  Result := CxgInitInto(e, '&' + tmp, init);
  if Result then s := '(' + init + ', ' + CxgFTPush(tmp) + tmp + ')'
  else CxgFTN := mark;
end;

{ the destructor calls, as a C comma list, of the temporaries made since
  mark; they leave the full-expression list }
function CxgArmTempDtors(mark: Integer): AnsiString;
var i: Integer;
begin
  Result := '';
  for i := CxgFTN - 1 downto mark do
    Result := Result + ', ' + CxgFTDtor(i);
  if CxgFTN > mark then CxgFTN := mark;
end;

{ c ? B : C, each branch constructed at addr. Only the branch taken makes
  its temporaries, so each destroys its own before the ?: ends (gcc
  tree_nonzero_bits: `neg_p (s) ? rshift (n, -s) : lshift (n, s)` destroyed
  the -s it never made, a double free in pxx-built cc1) }
function CxgCondArmsInto(x: Integer; const addr: AnsiString; var s: AnsiString): Boolean;
var mark0, mark: Integer; cs, sb, sc: AnsiString;
begin
  Result := False;
  mark0 := CxgFTN;
  cs := CxgExpr(CtNA[x]);
  mark := CxgFTN;
  if not CxgInitInto(CtNB[x], addr, sb) then begin CxgFTN := mark0; Exit; end;
  sb := sb + CxgArmTempDtors(mark);
  if not CxgInitInto(CtNC[x], addr, sc) then begin CxgFTN := mark0; Exit; end;
  sc := sc + CxgArmTempDtors(mark);
  s := '(' + cs + ' ? (void)(' + sb + ') : (void)(' + sc + '))';
  Result := True;
end;

{ braced list n of class elements built into array nm (of type t), slot by slot, as
  lines of the current body }
procedure CxgArrayInto(n, t: Integer; const nm: AnsiString);
var k, idx, cls: Integer; s, a: AnsiString;
begin
  idx := 0;
  k := CtNKid[n];
  while k >= 0 do
  begin
    a := '&' + nm + '[' + CtIntS(idx) + ']';
    if CxgInitInto(k, a, s) then CxgLine(s + ';')
    else CxgLine(nm + '[' + CtIntS(idx) + '] = ' + CxgExpr(k) + ';');
    Inc(idx);
    k := CtNNext[k];
  end;
  { the slots it leaves out: value-initialized, so (on zeroed static
    storage) default-constructed. Left as zero bytes, `E three[3] =
    { { "x", "y" } };` destroyed two std::strings it never made }
  if (t >= 0) and (CtTKind[t] = ctkArray) and (CtTN[t] > idx) then
  begin
    cls := CxsClassOf(CtUnqual(CtTSub[t]));
    if (cls >= 0) and CxgNeedsCtor(cls, 0) then
      CxgLine(CxgArrCtor(cls) + '(' + nm + ', ' + CtIntS(idx) + ', ' + CtIntS(CtTN[t]) + ');');
  end;
end;

{ an initializer_list's backing array for a variable of static storage
  (CxsListStatic): a static array, each element built into its slot (a
  class element constructed in place, not copied bitwise from a
  temporary), the expression its address }
function CxgStaticListArray(n, t: Integer): AnsiString;
var name, s, a: AnsiString; k, idx: Integer;
begin
  name := 'cxila' + CtIntS(n);
  if Pos(' ' + name + ' ', CxgIlaDone) = 0 then
  begin
    CxgIlaDone := CxgIlaDone + ' ' + name + ' ';
    AppendString(CxgGlobals, 'static ' + CxgDeclarator(t, name) + ';' + #10);
  end;
  Result := '(';
  idx := 0;
  k := CtNKid[n];
  while k >= 0 do
  begin
    a := '&' + name + '[' + CtIntS(idx) + ']';
    if CxgInitInto(k, a, s) then
      Result := Result + '(void)(' + s + '), '
    else if CtNKind[k] = cnkInitList then
      Result := Result + '__builtin_memcpy(' + a + ', &' + CxgExpr(k) + ', sizeof ' + name + '[0]), '
    else
      Result := Result + name + '[' + CtIntS(idx) + '] = ' + CxgExpr(k) + ', ';
    Inc(idx);
    k := CtNNext[k];
  end;
  Result := Result + name + ')';
end;

{ an initializer_list's backing array that ends with the full-expression
  (CxsMakeInitList's 'ila'): a frame array, each class element built into
  its slot and destroyed with the full-expression's temporaries. It was a
  compound literal of copies of frame temporaries, neither ever destroyed:
  every std::vector<std::string> v { "a", "b" } leaked its strings }
function CxgTempListArray(n, t: Integer): AnsiString;
var name, s, a: AnsiString; k, idx, ec: Integer;
begin
  name := CxgNewTemp(t);
  ec := CtTDecl[CtUnqual(CtTSub[t])];
  Result := '(';
  idx := 0;
  k := CtNKid[n];
  while k >= 0 do
  begin
    a := '&' + name + '[' + CtIntS(idx) + ']';
    if CxgInitInto(k, a, s) then
      Result := Result + '(void)(' + s + '), '
    else if CtNKind[k] = cnkInitList then
      Result := Result + '__builtin_memcpy(' + a + ', &' + CxgExpr(k) + ', sizeof ' + name + '[0]), '
    else
      Result := Result + name + '[' + CtIntS(idx) + '] = ' + CxgExpr(k) + ', ';
    if CxgFTN >= Length(CxgFT) then
    begin
      SetLength(CxgFT, CxgFTN * 2 + 16);
      SetLength(CxgFTC, CxgFTN * 2 + 16);
      SetLength(CxgFTG, CxgFTN * 2 + 16);
      SetLength(CxgFTE, CxgFTN * 2 + 16);
    end;
    CxgFT[CxgFTN] := name + '[' + CtIntS(idx) + ']';
    CxgFTC[CxgFTN] := ec;
    CxgFTG[CxgFTN] := '';
    CxgFTE[CxgFTN] := '';
    Inc(CxgFTN);
    Result := Result + CxgFTPush(CxgFT[CxgFTN - 1]);
    Inc(idx);
    k := CtNNext[k];
  end;
  Result := Result + name + ')';
end;

procedure CxgPushClean(d: Integer); forward;

{ an initializer_list's backing array an initializer_list variable or a
  range-for keeps (CxsMakeInitList's 'ilv'): a synthetic local array, each
  class element built into its slot, destroyed with the enclosing block
  (the range-for's is the block sema lowers the loop into). It is not
  registered for unwinding: an exception leaves it undestroyed, as the
  old compound literal always did. `auto l = { A (7), A (8) };` leaked
  both elements }
function CxgKeptListArray(n, t: Integer): AnsiString;
var name, s, a: AnsiString; k, idx, ld: Integer;
begin
  ld := CtDecl(cdkVar, -1, 'cxilv' + CtIntS(n), CtNTok[n]);
  CtDType[ld] := t;
  name := CxgLocalName(ld);
  AppendString(CxgTemps, '  ' + CxgDeclarator(t, name) + ';' + #10);
  Result := '(';
  idx := 0;
  k := CtNKid[n];
  while k >= 0 do
  begin
    a := '&' + name + '[' + CtIntS(idx) + ']';
    if CxgInitInto(k, a, s) then
      Result := Result + '(void)(' + s + '), '
    else if CtNKind[k] = cnkInitList then
      Result := Result + '__builtin_memcpy(' + a + ', &' + CxgExpr(k) + ', sizeof ' + name + '[0]), '
    else
      Result := Result + name + '[' + CtIntS(idx) + '] = ' + CxgExpr(k) + ', ';
    Inc(idx);
    k := CtNNext[k];
  end;
  Result := Result + name + ')';
  CxgPushClean(ld);
end;

{ ---------------------------------------------------------------- functions }

function CxgFnName(d: Integer; const variant: AnsiString): AnsiString;
begin
  Result := CxgSym(d, variant);
end;

function CxgIsCtor(d: Integer): Boolean;
begin
  Result := (CtDFlags[d] and cdfCtor) <> 0;
end;

function CxgIsDtor(d: Integer): Boolean;
begin
  Result := (CtDFlags[d] and cdfDtor) <> 0;
end;

{ the C signature of function d named nm }
function CxgSignature(d: Integer; const nm: AnsiString; withNames: Boolean): AnsiString;
var ft, ret, cls, p, i, l: Integer; ps, pn: AnsiString; variadic: Boolean;
begin
  ft := CtDType[d];
  ret := CtTSub[ft];
  cls := CxsMemberScopeClass(d);
  ps := '';
  if not CxgIsCtor(d) and not CxgIsDtor(d) and not CtIsRef(ret) and CxgByRef(ret) then
  begin
    { the Itanium hidden return pointer, before this }
    CxgNeedType(CtUnqual(ret), False);
    ps := CxgDeclarator(CtTyPtr(CtUnqual(ret)), 'cxret');
    ret := CtTBuiltin[ctbVoid];
  end;
  if (cls >= 0) and (((CtDFlags[d] and cdfStatic) = 0) or CxgIsCtor(d) or CxgIsDtor(d)) then
  begin
    CxgNeedType(CtTyClass(cls), False);
    if ps <> '' then ps := ps + ', ';
    ps := ps + CxgDeclarator(CtTyPtr(CtTyClass(cls)), 'this');
  end;
  if withNames and (CtDInner[d] >= 0) then
  begin
    p := CtSFirst[CtDInner[d]];
    while p >= 0 do
    begin
      if CtDKind[p] = cdkParam then
      begin
        CxgNeedType(CtDType[p], not CtIsRef(CtDType[p]));
        if ps <> '' then ps := ps + ', ';
        pn := CxgLocalName(p);
        if not CtIsRef(CtDType[p]) and CxgByRef(CtDType[p]) then
          ps := ps + CxgDeclarator(CtTyPtr(CtUnqual(CtDType[p])), pn)   { by invisible reference }
        else
          ps := ps + CxgDeclarator(CtDType[p], pn);
      end;
      p := CtDNextInScope[p];
    end;
  end
  else
  begin
    l := CtTList[ft];
    for i := 0 to CtListLen(l) - 1 do
    begin
      CxgNeedType(CtListAt(l, i), not CtIsRef(CtListAt(l, i)));
      if ps <> '' then ps := ps + ', ';
      if not CtIsRef(CtListAt(l, i)) and CxgByRef(CtListAt(l, i)) then
        ps := ps + CxgDeclarator(CtTyPtr(CtUnqual(CtListAt(l, i))), '')
      else
        ps := ps + CxgDeclarator(CtListAt(l, i), '');
    end;
  end;
  variadic := (CtTFlags[ft] and ctfVariadic) <> 0;
  if variadic then
  begin
    if ps <> '' then ps := ps + ', ...' else ps := '...';
  end;
  if ps = '' then ps := 'void';
  if CxgIsCtor(d) or CxgIsDtor(d) then ret := CtTBuiltin[ctbVoid];
  CxgNeedType(ret, not CtIsRef(ret) and not CxsIsVoid(ret));
  Result := CxgDeclarator(ret, nm + '(' + ps + ')');
end;

function CxgIsLocalLinkage(d: Integer): Boolean;
begin
  { inline functions and members defined in their class are emitted per
    translation unit; give them internal linkage until weak/comdat }
  Result := ((CtDFlags[d] and (cdfInline or cdfConstexpr)) <> 0) or
            ((CtDFlags[d] and cdfStatic) <> 0) and (CxsMemberScopeClass(d) < 0);
end;

function CxgDefinedInClass(d: Integer): Boolean;
var s: Integer;
begin
  { a member whose body was parsed inside the class (deferred) }
  { a definition written out of line (`int C::f () {...}` in the .cc, its
    parameter scope also seeing where it is written, CpSetAlt) is not,
    however near the class it sits: gcc rtl-ssa/insns.cc's members were
    emitted static and the object exported none of them }
  if (CtDInner[d] >= 0) and (CtDInner[d] < Length(CpAltOf)) and (CpAltOf[CtDInner[d]] >= 0) then
  begin
    Result := False;
    Exit;
  end;
  s := CxsMemberScopeClass(d);
  Result := (s >= 0) and (CtDBody[d] >= 0) and (CtDInner[s] >= 0) and
            (CtNTok[CtDBody[d]] > CtDTok[s]) and (CtNTok[CtDBody[d]] < CtDTok[d] + 100000) and
            (CtDInner[d] >= 0) and (CtSParent[CtDInner[d]] = CtDInner[s]);
end;

{ d is declared in an unnamed namespace, so has internal linkage
  ([basic.link]/4): every object's own. Exported, cmake's presets readers'
  `namespace { auto const VariablesHelper = ...; }` in five files were one
  variable under --allow-multiple-definition, built and destroyed five times. }
function CxgInAnonNs(d: Integer): Boolean;
var s: Integer;
begin
  Result := False;
  s := CtDScope[d];
  while s >= 0 do
  begin
    if (CtSKind[s] = cskNamespace) and (CtSOwner[s] >= 0) and (CtDKind[CtSOwner[s]] = cdkNamespace) and
       ((CtDFlags[CtSOwner[s]] and cdfAnonymous) <> 0) then
    begin
      Result := True;
      Exit;
    end;
    s := CtSParent[s];
  end;
end;

function CxgWeakKey(cls: Integer): Integer; forward;

function CxgStorage(d: Integer): AnsiString;
var c: Integer;
begin
  c := -1;
  if (CtDKind[d] = cdkFunc) and ((CtDFlags[d] and cdfInline) <> 0) then c := CxsMemberScopeClass(d);
  if (CtDFlags[d] and cdfExternInst) <> 0 then Result := 'extern '   { an extern template's member }
  else if ((CtDFlags[d] and cdfExplicitInst) <> 0) and (CtDBody[d] >= 0) then Result := ''   { exported }
  { a virtual declared in its class and defined inline out of it: weak, as
    the vtable (CxgWeakKey) when it is the would-be key function. Any such
    virtual: a unit that sees only the class still names it in a derived
    class's vtable (llvm DemangleTests' OutputBuffer::printRight) }
  else if (c >= 0) and ((CxgWeakKey(c) = d) or
          (CxbIsVirtual(c, d) and (CtDBody[d] >= 0) and not CxgDefinedInClass(d) and
           (CxgWeakKey(c) >= 0))) then Result := '__attribute__((weak)) '
  else if CxgIsLocalLinkage(d) or CxgDefinedInClass(d) or CxsFriendDefinedInClass(d) or CxgInAnonNs(d) then Result := 'static '
  { a template instance (`finalize<hash_map<...> >`, wi::fits_to_tree_p<...>,
    an out-of-line member of a class template instance): every object that
    uses it has its own, as an inline function does. Exported, it was
    defined in every object that instantiated it (cc1 and genmatch links). }
  else if (CtDPattern[d] >= 0) and ((CtDFlags[d] and cdfInstantiated) <> 0) and (CtDBody[d] >= 0) then Result := 'static '
  else if CtDBody[d] < 0 then Result := 'extern '
  else Result := '';
end;

var
  CxgProtoKey: array of AnsiString;
  CxgProtoN: Integer = 0;
  { CxgProtoSeen's hash: open addressing over indexes into CxgProtoKey, -1
    empty. CxgProtoHashN is the CxgProtoN it was last filled for; a reset of
    CxgProtoN to 0 (CxgEmitUnit) is seen as a mismatch and clears it. }
  CxgProtoHash: array of Integer;
  CxgProtoHashN: Integer = -1;

function CxgProtoHashOf(const key: AnsiString): Integer;
var i, h: Integer;
begin
  h := 5381;
  for i := 1 to Length(key) do h := ((h * 33) + Ord(key[i])) and $FFFFFF;
  Result := h;
end;

procedure CxgProtoHashPut(idx: Integer);
var m, b: Integer;
begin
  m := Length(CxgProtoHash) - 1;
  b := CxgProtoHashOf(CxgProtoKey[idx]) and m;
  while CxgProtoHash[b] >= 0 do b := (b + 1) and m;
  CxgProtoHash[b] := idx;
end;

procedure CxgProtoHashRebuild(cap: Integer);
var i: Integer;
begin
  SetLength(CxgProtoHash, cap);
  for i := 0 to cap - 1 do CxgProtoHash[i] := -1;
  for i := 0 to CxgProtoN - 1 do CxgProtoHashPut(i);
end;

{ Has this prototype key been seen in this unit; records it if not. It was a
  linear scan of every key so far, which made the prototype pass quadratic:
  5.7 percent of gcc's insn-output.cc. }

{ gcc's complex math builtins, which libstdc++'s <complex> calls
  (`__builtin_cabs (__z.__rep ())` for std::abs and so on): the libm
  function of the name, declared once for the unit. SysV passes and returns
  `_Complex double` as the C stage's struct of two doubles (two SSE
  eightbytes) and `_Complex float` as one of two floats (one), so the call
  is libm's. A long double one goes in memory and comes back in st0 and st1
  (ABIX64SysVRet). nm is the builtin's name; callee is set to libm's. }
function CxgComplexLibm(const nm: AnsiString; var callee: AnsiString): Boolean;
const
  fns: array[0..18] of AnsiString = ('abs', 'arg', 'cos', 'cosh', 'exp', 'log', 'sin', 'sinh', 'sqrt', 'tan', 'tanh',
                                     'pow', 'acos', 'asin', 'atan', 'acosh', 'asinh', 'atanh', 'proj');
var base, fn, ct, rt, proto: AnsiString; i: Integer; isF, isL: Boolean;
begin
  Result := False;
  if Copy(nm, 1, 11) <> '__builtin_c' then Exit;
  base := Copy(nm, 12, Length(nm));
  isF := False; isL := False;
  fn := '';
  for i := Low(fns) to High(fns) do
    if base = fns[i] then fn := base
    else if base = fns[i] + 'f' then begin fn := fns[i]; isF := True; end
    else if (base = fns[i] + 'l') and (TargetArch = TARGET_X86_64) then begin fn := fns[i]; isL := True; end;
  if fn = '' then Exit;
  if isF then begin ct := '_Complex float'; rt := 'float'; end
  else if isL then begin ct := '_Complex long double'; rt := 'long double'; end
  else begin ct := '_Complex double'; rt := 'double'; end;
  callee := 'c' + base;
  if not CxgProtoSeen('complex-libm ' + callee) then
  begin
    if (fn = 'abs') or (fn = 'arg') then proto := rt + ' ' + callee + '(' + ct + ');'
    else if fn = 'pow' then proto := ct + ' ' + callee + '(' + ct + ', ' + ct + ');'
    else proto := ct + ' ' + callee + '(' + ct + ');';
    AppendString(CxgTypes, '# 1 "complex.h"' + #10 + 'extern ' + proto + #10 + '# 1 "' + CxFiles[0] + '"' + #10);
  end;
  Result := True;
end;

function CxgProtoSeen(const key: AnsiString): Boolean;
var m, b: Integer;
begin
  Result := True;
  if (CxgProtoHashN <> CxgProtoN) or (Length(CxgProtoHash) = 0) then
  begin
    if CxgProtoN = 0 then CxgProtoHashRebuild(1024)
    else
    begin
      m := 1024;
      while m < 4 * CxgProtoN do m := m * 2;
      CxgProtoHashRebuild(m);
    end;
  end;
  m := Length(CxgProtoHash) - 1;
  b := CxgProtoHashOf(key) and m;
  while CxgProtoHash[b] >= 0 do
  begin
    if CxgProtoKey[CxgProtoHash[b]] = key then Exit;
    b := (b + 1) and m;
  end;
  if CxgProtoN >= Length(CxgProtoKey) then SetLength(CxgProtoKey, CxgProtoN * 2 + 64);
  CxgProtoKey[CxgProtoN] := key;
  Inc(CxgProtoN);
  if 2 * CxgProtoN > Length(CxgProtoHash) then CxgProtoHashRebuild(4 * Length(CxgProtoHash))
  else CxgProtoHash[b] := CxgProtoN - 1;
  CxgProtoHashN := CxgProtoN;
  Result := False;
end;

procedure CxgImplDtor(cls: Integer); forward;

{ the prototype of d (variant: ctor/dtor flavour), once }
procedure CxgNeedProto(d: Integer; const variant: AnsiString);
var nm: AnsiString;
begin
  if d <= -2 then
  begin
    { an implicit destructor of class -d-2 }
    if CxgProtoSeen('impl-dtor-' + CtIntS(-d - 2)) then Exit;
    CxgImplDtor(-d - 2);
    Exit;
  end;
  CxsSynthDefaulted(d);
  if CxgDefaultedSpecial(d, variant) then Exit;
  nm := CxgFnName(d, variant);
  if CxgProtoSeen(nm) then Exit;
  { a template's member or specialization first needed while emitting: its
    body now, so it is not taken for a library function; and emitted }
  if (CtDBody[d] < 0) and (CtDPattern[d] >= 0) then CxtInstantiateFunc(d);
  { its signature as the definition will have it: a member of a class
    template instance can still hold a template-id here (llvm
    BlockFrequencyInfoImpl<BasicBlock>::getBlockName's std::string, first
    needed for the vtable): the prototype said `int`, two parameters, and
    the definition returned through cxret, three ("conflicting types") }
  if (CtDType[d] >= 0) and (CtTKind[CtDType[d]] = ctkFunc) then CtDType[d] := CxsResolveT(CtDType[d]);
  if CtDBody[d] >= 0 then CxsMarkUsed(d);
  if (CtDAliasOf[d] <> '') and (CtDBody[d] < 0) then
  begin
    { defined here as another name for its target, not imported }
    AppendString(CxgProtos, 'extern ' + CxgSignature(d, nm, False) + ' __attribute__((alias("' +
                 CtDAliasOf[d] + '")));' + #10);
    Exit;
  end;
  if CxgStorage(d) = 'extern ' then
  begin
    { pxx binds an undefined declaration to the shared library its header is
      named after: a C function to its own header (libc), a C++ one to
      stdc++.h (libstdc++.so.6) }
    if CxgIsCLinkage(d) and (CtDTok[d] >= 0) then
      AppendString(CxgProtos, '# 1 "' + CxFiles[CxTokFile[CtDTok[d]]] + '"' + #10)
    else
      AppendString(CxgProtos, '# 1 "stdc++.h"' + #10);
    if CxgTakesVtt(d, variant) then
      AppendString(CxgProtos, CxgStorage(d) + CxgVttSig(CxgSignature(d, nm, False)) + ';' + #10)
    else
      AppendString(CxgProtos, CxgStorage(d) + CxgSignature(d, nm, False) + ';' + #10);
    AppendString(CxgProtos, '# 1 "' + CxFiles[0] + '"' + #10);
    Exit;
  end;
  if CxgTakesVtt(d, variant) then
    AppendString(CxgProtos, CxgStorage(d) + CxgVttSig(CxgSignature(d, nm, False)) + ';' + #10)
  else
    AppendString(CxgProtos, CxgStorage(d) + CxgSignature(d, nm, False) + ';' + #10);
end;

{ ---------------------------------------------------------------- expressions }

function CxgStrLit(const s: AnsiString): AnsiString;
var i, c: Integer;
begin
  Result := '"';
  for i := 1 to Length(s) do
  begin
    c := Ord(s[i]);
    if (c = Ord('"')) or (c = Ord('\')) then Result := Result + '\' + s[i]
    else if (c >= 32) and (c < 127) then Result := Result + s[i]
    else Result := Result + '\' + Chr(Ord('0') + (c shr 6) and 7) + Chr(Ord('0') + (c shr 3) and 7) + Chr(Ord('0') + c and 7);
  end;
  Result := Result + '"';
end;

{ string literal node n as C text: a wide one (u"", U"", L"") as the
  bytes of its code units at the element's width, its terminator
  completed past the C literal's own NUL. Its units are kept as 4-byte
  groups (CpStrLit); written out as they were, u"ab" read as 'a', 0 and
  L"abc" had no wide terminator: std::wstring (L"abc").size () was 10.
  As a static array of its units, not a string of their bytes: that sat at
  any address, and glibc's wcslen and wmemchr take an aligned one
  (wcslen (L"[a-z]") was 4, and std::wregex refused the pattern) }
var CxgWideLitN: Integer = 0;

function CxgStrLitNode(n: Integer): AnsiString;
var w, i, k: Integer; s, b: AnsiString; et: Integer; v: Int64;
begin
  s := CtNStr[n];
  if CtNIVal[n] <= 1 then begin Result := CxgStrLit(s); Exit; end;
  w := 4;
  et := CtUnqual(CtNType[n]);
  if (et >= 0) and (CtTKind[et] = ctkArray) then begin
    et := CtUnqual(CtTSub[et]);
    if (et >= 0) and (CtTKind[et] = ctkBuiltin) and (CtTB[et] = ctbChar16) then w := 2;
  end;
  b := '';
  i := 1;
  while i + 3 <= Length(s) do begin
    v := 0;
    for k := w - 1 downto 0 do v := v * 256 + Ord(s[i + k]);
    b := b + CtIntS(v) + 'u, ';
    i := i + 4;
  end;
  Result := '__pxx_wlit' + CtIntS(CxgWideLitN);
  Inc(CxgWideLitN);
  if w = 2 then s := 'unsigned short ' else s := 'int ';
  AppendString(CxgGlobals, 'static ' + s + Result + '[] = { ' + b + '0 };' + #10);
end;


function CxgIntLit(v: Int64; t: Integer): AnsiString;
begin
  Result := CtIntS(v);
  t := CtUnqual(t);
  if (t >= 0) and (CtTKind[t] = ctkBuiltin) then
    case CtTB[t] of
      ctbUInt: Result := Result + 'U';
      ctbLong: Result := Result + 'L';
      ctbULong: Result := Result + 'UL';
      ctbLLong: Result := Result + 'LL';
      ctbULLong: Result := Result + 'ULL';
    end;
  if v < 0 then Result := '(' + Result + ')';
  { 2^63: unsigned when its type is (`0x8000000000000000` is unsigned
    long). The signed spelling made `double{0x8000000000000000}` negative
    (llvm JSONTest.Integers) }
  if v = Low(Int64) then
  begin
    if (t >= 0) and (CtTKind[t] = ctkBuiltin) and (CtTB[t] = ctbULong) then
      Result := '9223372036854775808UL'
    else if (t >= 0) and (CtTKind[t] = ctkBuiltin) and (CtTB[t] = ctbULLong) then
      Result := '9223372036854775808ULL'
    else
      Result := '(-9223372036854775807LL - 1)';
  end;
end;

{ the address of lvalue node n (a prvalue gets a temporary) }
{ an lvalue the C can name twice without repeating a side effect: a
  name, this, and members, dereferences and subscripts of those }
function CxgPureLvalue(n: Integer): Boolean;
begin
  Result := False;
  if n < 0 then Exit;
  case CtNKind[n] of
    cnkName, cnkThis, cnkIntLit: Result := True;
    cnkMember: Result := CxgPureLvalue(CtNA[n]);
    cnkUnary: Result := (CtNOp[n] = '*') and (CtNDecl[n] < 0) and CxgPureLvalue(CtNA[n]);
    cnkIndex: Result := (CtNDecl[n] < 0) and CxgPureLvalue(CtNA[n]) and CxgPureLvalue(CtNB[n]);
    cnkCast: Result := (CtNA[n] >= 0) and CxgPureLvalue(CtNA[n]);
  end;
end;

{ a const static data member with an initializer, of integral or enum type,
  named by n: its value, folded (it may have no definition to link to).
  Not a pointer or a floating type: gcc tree-ssa-threadedge.cc's
  `const basic_block jt_state::BB_MARKER = (basic_block) -1;` became the
  integer -1, and bound to safe_push's const reference, `&((-1))`, which the
  C stage cannot lower (IR_UNSUPPORTED kind 6) }
function CxgConstValue(n: Integer; var s: AnsiString): Boolean; forward;
function CxgFoldedConstMember(n: Integer; var s: AnsiString): Boolean;
var d, u, bits: Integer; sg: Boolean;
begin
  Result := False;
  if (n < 0) or (CtNKind[n] <> cnkName) then Exit;
  d := CtNDecl[n];
  if (d < 0) or (CtDKind[d] <> cdkVar) or (CxsMemberScopeClass(d) < 0) or (CtDBody[d] < 0) or
     (CtDType[d] < 0) or ((CtTCv[CtDType[d]] and CtCvConst) = 0) then Exit;
  u := CtUnqual(CtDType[d]);
  if not ((CtTKind[u] = ctkBuiltin) or (CtTKind[u] = ctkEnum)) or not CxeIntInfo(u, bits, sg) then Exit;
  { defined in this unit (`const char Proxy::ID = 0;`): the object is
    emitted, so its address is its own, as in any unit that only declares
    it. llvm RTTIExtends' `&ThisT::ID` was a temporary's address in
    VirtualFileSystem.cpp and the symbol's in the tests, so isa<> never
    matched (VirtualFileSystemTest.Visit) }
  if (CtDFlags[d] and cdfDefined) <> 0 then Exit;
  Result := CxgConstValue(n, s);
end;

function CxgAddr(n: Integer): AnsiString;
var tmp, s: AnsiString; mk: Integer;
begin
  { a folded constant bound to a reference: a temporary holding its value }
  if CxgFoldedConstMember(n, s) then
  begin
    tmp := CxgNewTemp(CtUnqual(CtNonRef(CtNType[n])));
    Result := '(' + tmp + ' = ' + s + ', &' + tmp + ')';
    Exit;
  end;
  if (CtNKind[n] = cnkUnary) and (CtNOp[n] = '*') then
  begin
    Result := CxgExpr(CtNA[n]);
    Exit;
  end;
  { a BIT-FIELD has no address: a const reference to one binds a temporary
    holding its value ([dcl.init.ref]). `&(t->type_common.precision)` gave
    the address of the word holding it, and gcc'''s layout_type, building a
    poly_int from TYPE_PRECISION through a const unsigned &, read the mode
    bits too: every integer type got VOIDmode in pxx-built cc1 }
  if (CtNDecl[n] >= 0) and (CtDKind[CtNDecl[n]] = cdkField) and (CtDTarget[CtNDecl[n]] >= 0) and
     (CtNCat[n] <> ccPrvalue) then
  begin
    tmp := CxgNewTemp(CtUnqual(CtNonRef(CtNType[n])));
    Result := '(' + tmp + ' = ' + CxgExpr(n) + ', &' + tmp + ')';
    Exit;
  end;
  if CtNKind[n] = cnkStrLit then
  begin
    { a string literal bound to a reference (`const char (&)[N]`, a
      make_unique<...>("text") argument): the array's address is the
      literal's own; pxx's C stage does not lower &"text" (IR_UNSUPPORTED
      kind 2, gcc analyzer/sm-signal.cc) }
    Result := '((' + CxgDeclarator(CtTyPtr(CtNonRef(CtNType[n])), '') + ')(' + CxgExpr(n) + '))';
    Exit;
  end;
  if (CtNKind[n] = cnkCond) and (CtNCat[n] <> ccPrvalue) then
  begin
    { an lvalue conditional: C has none, so the address of either arm }
    Result := '(' + CxgExpr(CtNA[n]) + ' ? ';
    mk := CxgFTN;
    Result := Result + CxgGuardArm(mk, CxgAddr(CtNB[n])) + ' : ';
    mk := CxgFTN;
    Result := Result + CxgGuardArm(mk, CxgAddr(CtNC[n])) + ')';
    Exit;
  end;
  if (CtNKind[n] = cnkComma) and (CtNCat[n] <> ccPrvalue) then
  begin
    Result := '(' + CxgExpr(CtNA[n]) + ', ' + CxgAddr(CtNB[n]) + ')';
    Exit;
  end;
  { a built-in assignment or prefix ++/-- is an lvalue in C++ (libstdc++'s
    `_Ios_Iostate& operator|=(_Ios_Iostate& __a, _Ios_Iostate __b)
    { return __a = __a | __b; }`) but not in C: `&(a = b)` does not lower.
    Do it, then take the address of the operand, which names it twice --
    only when that repeats no side effect; otherwise through a pointer
    temporary to the operand, evaluated once }
  if (CtNCat[n] <> ccPrvalue) and (CtNDecl[n] < 0) and
     ((CtNKind[n] = cnkAssign) or
      ((CtNKind[n] = cnkUnary) and (CtNIVal[n] = 0) and ((CtNOp[n] = '++') or (CtNOp[n] = '--')))) then
  begin
    if CxgPureLvalue(CtNA[n]) then
    begin
      Result := '(' + CxgExpr(n) + ', ' + CxgAddr(CtNA[n]) + ')';
      Exit;
    end;
    if not CxgIsClassVal(CtNType[n]) then
    begin
      tmp := CxgNewTemp(CtTyPtr(CtNonRef(CtNType[CtNA[n]])));
      if CtNKind[n] = cnkAssign then
        Result := '(' + tmp + ' = ' + CxgAddr(CtNA[n]) + ', *' + tmp + ' ' + CtNOp[n] + ' ' +
                  CxgExpr(CtNB[n]) + ', ' + tmp + ')'
      else
        Result := '(' + tmp + ' = ' + CxgAddr(CtNA[n]) + ', ' + CtNOp[n] + '*' + tmp + ', ' + tmp + ')';
      Exit;
    end;
    { ...and a trivially copied class, the struct copy cnkAssign writes
      (llvm InstrRefLDVTest: MInLocs[0][0] = MOutLocs[0][0] = LiveInRsp,
      two operator[] calls) }
    if (CtNKind[n] = cnkAssign) and
       not CxgNontrivialAssign(CxsClassOf(CtUnqual(CtNType[n])), 0) and
       not CxrIsEmpty(CxsClassOf(CtUnqual(CtNType[n]))) then
    begin
      tmp := CxgNewTemp(CtTyPtr(CtNonRef(CtNType[CtNA[n]])));
      Result := '(' + tmp + ' = ' + CxgAddr(CtNA[n]) + ', *' + tmp + ' = *(' +
                CxgExpr(CtNB[n]) + '), ' + tmp + ')';
      Exit;
    end;
  end;
  { an implicit cv-adding conversion of an array lvalue (`const int
    (&)[3]` bound to an int[3]): the same object, not a copy (C has no
    array cast) }
  if (CtNKind[n] = cnkCast) and (CtNIVal[n] = cxcImplicit) and (CtNA[n] >= 0) and
     (CtNCat[CtNA[n]] <> ccPrvalue) and (CtNType[n] >= 0) and (CtNType[CtNA[n]] >= 0) and
     (CtTKind[CtUnqual(CtNType[n])] = ctkArray) and
     (CxoNoCv(CtNType[n]) = CxoNoCv(CtNType[CtNA[n]])) then
  begin
    Result := CxgAddr(CtNA[n]);
    Exit;
  end;
  if CtNCat[n] = ccPrvalue then
  begin
    tmp := CxgObjTemp(CtUnqual(CtNType[n]));
    if CxgInitInto(n, '&' + tmp, s) then
    begin
      { construct straight into the slot }
      Result := '(' + s + ', ' + CxgFTPush(tmp) + '&' + tmp + ')';
      Exit;
    end;
    { an array prvalue (a braced list bound to `const int (&)[2]`): C
      cannot assign arrays, so the value is copied; `t = (int [2]){5, 6}`
      kept only part of it }
    if CtTKind[CtUnqual(CtNType[n])] = ctkArray then
    begin
      Result := '(__builtin_memcpy(&' + tmp + ', ' + CxgExpr(n) + ', sizeof (' + tmp + ')), &' + tmp + ')';
      Exit;
    end;
    Result := '(' + tmp + ' = ' + CxgExpr(n) + ', ' + CxgFTPush(tmp) + '&' + tmp + ')';
    Exit;
  end;
  Result := '&(' + CxgExpr(n) + ')';
end;

{ the operand of an assignment or ++/--, spelled as a C lvalue: a C++
  lvalue conditional or comma is none in C, `(c ? a.x : b.y) = v` does not
  lower (gcc's SET_DECL_PT_UID in tree-ssa-structalias, IR_UNSUPPORTED kind
  67), so through the address of the selected operand }
function CxgLhs(n: Integer): AnsiString;
var k: Integer;
begin
  k := n;
  while (k >= 0) and (CtNKind[k] = cnkComma) and (CtNA[k] < 0) do k := CtNB[k];
  if (k >= 0) and (CtNCat[k] <> ccPrvalue) and
     ((CtNKind[k] = cnkCond) or ((CtNKind[k] = cnkComma) and (CtNA[k] >= 0))) then
    Result := '(*' + CxgAddr(k) + ')'
  else
  begin
    k := CxgLvalNode;
    CxgLvalNode := n;
    Result := CxgExpr(n);
    CxgLvalNode := k;
  end;
end;

{ one argument of a call, as C text }
function CxgArg1(k: Integer): AnsiString;
var tmp, s: AnsiString;
begin
  if not CtIsRef(CtNType[k]) and CxgByRef(CtNType[k]) and (CtNCat[k] = ccPrvalue) then
  begin
    { a by-value class argument: the caller's temporary, passed by address,
      destroyed at the end of the full expression }
    tmp := CxgObjTemp(CtNType[k]);
    if CxgInitInto(k, '&' + tmp, s) then Result := '(' + s + ', ' + CxgFTPush(tmp) + '&' + tmp + ')'
    else Result := '(' + tmp + ' = ' + CxgExpr(k) + ', ' + CxgFTPush(tmp) + '&' + tmp + ')';
  end
  else if not CtIsRef(CtNType[k]) and CxgByRef(CtNType[k]) then
    Result := CxgAddr(k)
  else
    Result := CxgExpr(k);
end;

function CxgArgs(n: Integer; const first: AnsiString): AnsiString;
var k: Integer;
begin
  Result := first;
  k := CtNKid[n];
  while k >= 0 do
  begin
    if Result <> '' then Result := Result + ', ';
    Result := Result + CxgArg1(k);
    k := CtNNext[k];
  end;
end;

{ C++17 fixes the order in which some operands are evaluated; C does not,
  and the C stage goes right to left. Where the order can be seen, the
  operand that comes first is put in a temporary: (t = first, f (t, rest)).
  It can be seen when one operand has a side effect and the other is not a
  constant. }

{ evaluating n may have a side effect }
function CxgEffects(n: Integer): Boolean;
var k: Integer;
begin
  Result := False;
  if n < 0 then Exit;
  case CtNKind[n] of
    cnkCall, cnkAssign, cnkNew, cnkDelete, cnkThrow, cnkStmtExpr, cnkBuiltinCall:
      begin Result := True; Exit; end;
    cnkLambda, cnkSizeof, cnkAlignof, cnkNoexcept, cnkTypeTrait: Exit;
    cnkConstruct: if CtNDecl[n] >= 0 then begin Result := True; Exit; end;
    cnkUnary: if (CtNOp[n] = '++') or (CtNOp[n] = '--') then begin Result := True; Exit; end;
  end;
  if CxgEffects(CtNA[n]) or CxgEffects(CtNB[n]) or CxgEffects(CtNC[n]) then begin Result := True; Exit; end;
  k := CtNKid[n];
  while k >= 0 do
  begin
    if CxgEffects(k) then begin Result := True; Exit; end;
    k := CtNNext[k];
  end;
end;

function CxgOrdConst(n: Integer): Boolean; forward;

{ the address of n does not depend on when it is taken }
function CxgOrdAddr(n: Integer): Boolean;
begin
  Result := False;
  if n < 0 then Exit;
  case CtNKind[n] of
    cnkName, cnkStrLit: Result := True;
    cnkUnary: Result := (CtNOp[n] = '*') and (CtNA[n] >= 0) and (CtNKind[CtNA[n]] = cnkThis);
    cnkMember: Result := (CtNIVal[n] <> 1) and CxgOrdAddr(CtNA[n]);
    cnkCast:
      if CtNCat[n] = ccPrvalue then Result := CxgOrdConst(n)   { a value: read when it is made }
      else Result := CxgOrdAddr(CtNA[n]);
    cnkComma: Result := (CtNA[n] < 0) and CxgOrdAddr(CtNB[n]);
  else
    Result := CxgOrdConst(n);
  end;
end;

{ the value of n does not depend on when it is computed }
function CxgOrdConst(n: Integer): Boolean;
var d: Integer;
begin
  Result := False;
  if n < 0 then Exit;
  if (CtNType[n] >= 0) and (CtNKind[n] = cnkCast) and (CtNA[n] >= 0) and
     (CtIsRef(CtNType[n]) or ((CtNType[CtNA[n]] >= 0) and
      (CtTKind[CtUnqual(CtNonRef(CtNType[CtNA[n]]))] = ctkArray))) then
  begin
    Result := CxgOrdAddr(CtNA[n]);
    Exit;
  end;
  case CtNKind[n] of
    cnkIntLit, cnkFloatLit, cnkCharLit, cnkStrLit, cnkBoolLit, cnkNullptr, cnkThis, cnkSizeof, cnkAlignof,
    cnkNoexcept, cnkTypeTrait: Result := True;
    cnkName:
      begin
        d := CtNDecl[n];
        Result := (d >= 0) and ((CtDKind[d] = cdkFunc) or (CtDKind[d] = cdkEnumerator));
      end;
    cnkCast: Result := CxgOrdConst(CtNA[n]);
    cnkComma: Result := (CtNA[n] < 0) and CxgOrdConst(CtNB[n]);
    cnkUnary:
      if CtNOp[n] = '&' then Result := CxgOrdAddr(CtNA[n])
      else Result := ((CtNOp[n] = '-') or (CtNOp[n] = '+') or (CtNOp[n] = '~') or (CtNOp[n] = '!')) and
                     CxgOrdConst(CtNA[n]);
  end;
end;

{ operands a and b of an operator that fixes their order: does it show? }
function CxgOrdMatters(a, b: Integer): Boolean;
begin
  Result := (CxgEffects(b) and not CxgOrdConst(a)) or (CxgEffects(a) and not CxgOrdConst(b));
end;

{ t is a scalar a temporary can hold }
function CxgOrdScalar(t: Integer): Boolean;
begin
  Result := False;
  if (t < 0) or CtIsRef(t) then Exit;
  t := CtUnqual(t);
  Result := (CtTKind[t] = ctkPtr) or (CtTKind[t] = ctkEnum) or ((CtTKind[t] = ctkBuiltin) and not CxsIsVoid(t));
end;

{ what holds argument k's C text (CxgArg1) }
function CxgArgTemp(k: Integer): AnsiString;
var t: Integer;
begin
  t := CtNType[k];
  if CtIsRef(t) then t := CtTyPtr(CtNonRef(t))
  else if CxgByRef(t) then t := CtTyPtr(CtUnqual(t))
  else t := CtUnqual(t);
  Result := CxgNewTemp(t);
end;

{ the arguments of n evaluated left to right: the assignments that must run
  before the call go to seq ('' or 't = .., '), the result is the list }
function CxgArgsLtr(n: Integer; const first: AnsiString; var seq: AnsiString): AnsiString;
var k, i, last: Integer; before, after: Boolean; s, tmp: AnsiString;
begin
  seq := '';
  last := -1; i := 0;
  k := CtNKid[n];
  while k >= 0 do begin
    if CxgEffects(k) then last := i;
    Inc(i);
    k := CtNNext[k];
  end;
  before := False; after := False; i := 0;
  k := CtNKid[n];
  while k >= 0 do begin
    if (i <> last) and not CxgOrdConst(k) then
      if i < last then before := True else after := True;
    Inc(i);
    k := CtNNext[k];
  end;
  if (last < 0) or not (before or after) then begin Result := CxgArgs(n, first); Exit; end;
  Result := first;
  i := 0;
  k := CtNKid[n];
  while k >= 0 do
  begin
    s := CxgArg1(k);
    if ((i < last) or ((i = last) and after)) and not CxgOrdConst(k) then
    begin
      tmp := CxgArgTemp(k);
      seq := seq + tmp + ' = ' + s + ', ';
      s := tmp;
    end;
    if Result <> '' then Result := Result + ', ';
    Result := Result + s;
    Inc(i);
    k := CtNNext[k];
  end;
end;

{ call n's object or callee x is to be evaluated before the arguments, and
  that shows }
function CxgFirstMatters(n, x: Integer; addr: Boolean): Boolean;
var k: Integer; eff, stable: Boolean;
begin
  Result := False;
  if CtNKid[n] < 0 then Exit;
  if addr then stable := CxgOrdAddr(x) else stable := CxgOrdConst(x);
  if stable then Exit;
  eff := CxgEffects(x);
  k := CtNKid[n];
  while k >= 0 do
  begin
    if CxgEffects(k) or (eff and not CxgOrdConst(k)) then begin Result := True; Exit; end;
    k := CtNNext[k];
  end;
end;

{ operator functions whose operands go left to right ([over.match.oper]/2) }
function CxgLtrOp(const nm: AnsiString): Boolean;
begin
  Result := (nm = 'operator<<') or (nm = 'operator>>') or (nm = 'operator,') or (nm = 'operator&&') or
            (nm = 'operator||') or (nm = 'operator->*');
end;

{ a member function whose object goes before the arguments: all but the
  assignments (right to left) and the operators with no order }
function CxgObjFirst(const nm: AnsiString): Boolean;
begin
  Result := (Copy(nm, 1, 8) <> 'operator') or CxgLtrOp(nm) or (nm = 'operator()') or (nm = 'operator[]');
end;

{ construction of class cls into the object at address addr }
function CxgConstructInto(n: Integer; const addr: AnsiString): AnsiString;
var cls, k, x: Integer; s, seq: AnsiString;
begin
  cls := CtTDecl[CtUnqual(CtNType[n])];
  CxgNeedStruct(cls);
  if CtNDecl[n] >= 0 then
  begin
    CxgNeedProto(CtNDecl[n], '1');
    if CtNOp[n] = '{' then
    begin
      { from a braced list: its elements left to right }
      s := CxgArgsLtr(n, addr, seq);
      Result := CxgFnName(CtNDecl[n], '1') + '(' + s + ')';
      if seq <> '' then Result := '(' + seq + Result + ')';
    end
    else
      Result := CxgFnName(CtNDecl[n], '1') + '(' + CxgArgs(n, addr) + ')';
    { a default constructor that is not user-provided (`vec () = default;`):
      T () and T {} zero the object first ([dcl.init]/8). gcc genautomata's
      `vla_hwint_t transition_vect = vla_hwint_t ();` kept a junk m_vec and
      crashed in truncate. Plain `T x;` gets it too, which costs a memset and
      changes nothing it could rely on. }
    if (CtNKid[n] < 0) and ((CtDFlags[CtNDecl[n]] and cdfDefaulted) <> 0) and (CtDBody[CtNDecl[n]] >= 0) and
       not CxrIsEmpty(cls) then
      Result := '(__builtin_memset(' + addr + ', 0, sizeof(' + CxgDeclarator(CtTyClass(cls), '') + ')), ' +
                Result + ')';
    Exit;
  end;
  k := CtNKid[n];
  { the copy of a temporary a braced list of the class made is elided
    ([dcl.init]/17.6.1): the list goes straight to addr. Copied, the
    temporary's destructor ran at the end of the full expression too, and
    `new D[2] {{4}, {5}}` destroyed every element twice }
  x := k;
  while (x >= 0) and ((CtNKind[x] = cnkTemp) or (CtNKind[x] = cnkCast)) and (CtNA[x] >= 0) and
        (CtUnqual(CtNonRef(CtNType[CtNA[x]])) = CtUnqual(CtNonRef(CtNType[x]))) do
    x := CtNA[x];
  if (k >= 0) and (CtNNext[k] < 0) and (x >= 0) and (CtNKind[x] = cnkInitList) and (CtNStr[x] <> 'static') and
     (CtUnqual(CtNType[x]) = CtUnqual(CtNType[n])) and
     (CtDKind[cls] <> cdkUnion) and not CxsNontrivialCopy(cls, 0) then
  begin
    if CxgListInPlace(x) >= 0 then Result := CxgListInto(x, addr)
    else Result := '(*(' + addr + ') = ' + CxgExpr(x) + ')';
    Exit;
  end;
  if (k >= 0) and CxsNontrivialCopy(cls, 0) then
    Result := CxgImplCopyM(cls, CtNIVal[n] = 1) + '(' + addr + ', ' + CxgExpr(k) + ')'
  else if (k >= 0) and CxrIsEmpty(cls) then
    Result := '((void)(' + CxgExpr(k) + '), (void)0)'   { an empty class: no bytes to copy (they may be another member's) }
  else if k >= 0 then
    Result := '(*(' + addr + ') = *(' + CxgExpr(k) + '))'   { the implicit copy: arg is a bound reference }
  else if CxgNeedsCtor(cls, 0) and CxrIsEmpty(cls) then
    Result := CxgDefaultInit(cls, addr)   { empty: nothing to zero (its byte may be another member's) }
  else if CxgNeedsCtor(cls, 0) then
    { T () of a class with no user-provided constructor (an aggregate
      { int; counted c; long; }): zeroed, then the implicit constructor runs
      the members' ones ([dcl.init]/8) }
    Result := '(__builtin_memset(' + addr + ', 0, sizeof(' + CxgDeclarator(CtTyClass(cls), '') + ')), ' +
              CxgDefaultInit(cls, addr) + ')'
  else
    { no constructor to run: zeroed, as T () value-initializes (std::list's
      _List_node_header::_M_init: _List_size::operator= (_List_size ())
      stored an uninitialized _M_size) }
    if CxrIsEmpty(cls) then Result := '(void)0'
    else Result := '__builtin_memset(' + addr + ', 0, sizeof(' + CxgDeclarator(CtTyClass(cls), '') + '))';
end;

{ the C function pointer type of a member function of class cls with
  function type ft (this first, as CxgSignature writes it) }
function CxgMfpSig(ft, cls: Integer; const nm: AnsiString): AnsiString;
var ret, i, l: Integer; ps: AnsiString;
begin
  { the member function type as resolved: a parameter written as an alias
    of a class template's specialization (std::string_view) was emitted
    as `int /* std::basic_string_view<...> */`, and the call through the
    pointer passed the view as garbage }
  ft := CxsResolveT(ft);
  ret := CtTSub[ft];
  ps := '';
  if not CtIsRef(ret) and CxgByRef(ret) then
  begin
    CxgNeedType(CtUnqual(ret), False);
    ps := CxgDeclarator(CtTyPtr(CtUnqual(ret)), 'cxret') + ', ';
    ret := CtTBuiltin[ctbVoid];
  end;
  CxgNeedType(CtTyClass(cls), False);
  ps := ps + CxgDeclarator(CtTyPtr(CtTyClass(cls)), '');
  l := CtTList[ft];
  for i := 0 to CtListLen(l) - 1 do
  begin
    CxgNeedType(CtListAt(l, i), not CtIsRef(CtListAt(l, i)));
    if not CtIsRef(CtListAt(l, i)) and CxgByRef(CtListAt(l, i)) then
      ps := ps + ', ' + CxgDeclarator(CtTyPtr(CtUnqual(CtListAt(l, i))), '')
    else
      ps := ps + ', ' + CxgDeclarator(CtListAt(l, i), '');
  end;
  if (CtTFlags[ft] and ctfVariadic) <> 0 then ps := ps + ', ...';
  CxgNeedType(ret, not CtIsRef(ret) and not CxsIsVoid(ret));
  Result := CxgDeclarator(ret, nm + '(' + ps + ')');
end;

{ the address of the object a .* or ->* (node n) applies its member pointer
  to, as a pointer to the member pointer's class }
function CxgMemPtrObj(n: Integer): AnsiString;
var a, ot, oc, mc: Integer;
begin
  a := CtNA[n];
  if CtNOp[n] = '->*' then begin Result := CxgExpr(a); ot := CtTSub[CtUnqual(CtNType[a])]; end
  else begin Result := CxgAddr(a); ot := CtNType[a]; end;
  oc := CxsClassOf(CtUnqual(ot));
  mc := CxsClassOf(CtTSub2[CtUnqual(CtNType[CtNB[n]])]);
  if (oc >= 0) and (mc >= 0) and (oc <> mc) then Result := CxgPtrToBaseDyn(Result, oc, mc);
end;

{ a member assignment operator, its right operand evaluated first }
function CxgIsAsgOp(const nm: AnsiString): Boolean;
begin
  Result := (Copy(nm, 1, 8) = 'operator') and (Length(nm) > 8) and (nm[Length(nm)] = '=') and
            (nm <> 'operator==') and (nm <> 'operator!=') and (nm <> 'operator<=') and (nm <> 'operator>=');
end;

function CxgCallExpr(n: Integer): AnsiString;
var f, callee, obj, ft, cls, c, mt: Integer; s, this_, tmp, dst, pre, tf, tobj: AnsiString;
begin
  f := CtNDecl[n];
  callee := CtNA[n];
  { a pseudo-destructor call (p->~T() for a scalar T, or a class without a
    declared destructor): no effect ([expr.prim.id.dtor]) }
  if (callee >= 0) and (CtNKind[callee] = cnkMember) and (CtNDecl[callee] < 0) and
     (Copy(CtNStr[callee], 1, 1) = '~') then begin
    { ...but a class whose implicit destructor is NOT trivial (a base or
      member has one) is destroyed by it: gcc's ggc_delete does
      `ptr->~T ()` on ipa_edge_args_sum_t, and ~call_summary unregisters
      the edge-removal hook; skipped, the hook fired on freed memory and
      pxx-built cc1 crashed on any input with a call }
    c := -1;
    if (CtNA[callee] >= 0) and (CtNType[CtNA[callee]] >= 0) then
      c := CxsClassOf(CtUnqual(CtNType[CtNA[callee]]));
    if (c >= 0) and CxgNeedsDtor(c, 0) then
      Result := CxgDtorCall(c, CxgAddr(CtNA[callee]))
    else
      Result := '((void)0)';
    Exit;
  end;
  dst := CxgSretDst;
  CxgSretDst := '';
  pre := '';
  ft := CxgCallFnType(n);
  if (ft >= 0) and (CtTSub[ft] >= 0) and not CtIsRef(CtTSub[ft]) and CxgByRef(CtTSub[ft]) then
  begin
    if dst = '' then
    begin
      { a bare value: a slot of its own (copied out bitwise, not destroyed here) }
      tmp := CxgNewTemp(CtUnqual(CtTSub[ft]));
      Result := '(' + CxgCallInto(n, '&' + tmp) + ', ' + tmp + ')';
      Exit;
    end;
    pre := dst;
  end;
  if (f >= 0) and (CtNKind[callee] = cnkMember) and CxsIsNonStaticMember(f) then
  begin
    obj := CtNA[callee];
    this_ := CxgAddr(obj);
    { a base-class member on a derived object: the base subobject }
    cls := CxsClassOf(CtUnqual(CtNType[obj]));
    tf := '';
    if CxgIsAsgOp(CtDName[f]) and (CtNKid[n] >= 0) and (CtNNext[CtNKid[n]] < 0) and
       ((CxgEffects(CtNKid[n]) and not CxgOrdAddr(obj)) or (CxgEffects(obj) and not CxgOrdConst(CtNKid[n]))) then
    begin
      tobj := CxgArg1(CtNKid[n]);
      tf := CxgArgTemp(CtNKid[n]);
      tobj := tf + ' = ' + tobj + ', ';
    end;
    if (cls >= 0) and (CxsMemberScopeClass(f) <> cls) then
      this_ := CxgPtrToBaseDyn(this_, cls, CxsMemberScopeClass(f));   { a virtual base: where the object's vtable says }
    if (CtNIVal[callee] <> 2) and CxbIsVirtual(CxsMemberScopeClass(f), f) and (CxbVirtSlot(f, '') >= 0) then
    begin
      { through the vptr: the slot of f in its own class's vtable }
      tmp := CxgNewTemp(CtTyPtr(CtTyClass(CxsMemberScopeClass(f))));
      if pre <> '' then pre := pre + ', ';
      s := '(' + tmp + ' = ' + this_ + ', ((' + CxgSignature(f, '(*)', False) + ')((*(void ***)' + tmp + ')[' +
           CtIntS(CxbVirtSlot(f, '')) + ']))(';
      if tf <> '' then s := '(' + tobj + s + pre + tmp + ', ' + tf + ')))'
      else s := s + CxgArgs(n, pre + tmp) + '))';
    end
    else
    begin
      CxgNeedProto(f, '');
      if pre <> '' then pre := pre + ', ';
      if tf <> '' then
        s := '(' + tobj + CxgFnName(f, '') + '(' + pre + this_ + ', ' + tf + '))'
      else if CxgObjFirst(CtDName[f]) and CxgFirstMatters(n, obj, True) then
      begin
        tmp := CxgNewTemp(CtTyPtr(CtTyClass(CxsMemberScopeClass(f))));
        s := '(' + tmp + ' = (' + CxgDeclarator(CtTyPtr(CtTyClass(CxsMemberScopeClass(f))), '') + ')(' + this_ + '), ' +
             CxgFnName(f, '') + '(' + CxgArgs(n, pre + tmp) + '))';
      end
      else
        s := CxgFnName(f, '') + '(' + CxgArgs(n, pre + this_) + ')';
    end;
  end
  else if f >= 0 then
  begin
    CxgNeedProto(f, '');
    if CxgLtrOp(CtDName[f]) then
    begin
      s := CxgArgsLtr(n, pre, tmp);
      s := CxgFnName(f, '') + '(' + s + ')';
      if tmp <> '' then s := '(' + tmp + s + ')';
    end
    else
      s := CxgFnName(f, '') + '(' + CxgArgs(n, pre) + ')';
  end
  else
  begin
    c := callee;
    while (c >= 0) and (CtNKind[c] = cnkComma) and (CtNA[c] < 0) do c := CtNB[c];
    if (c >= 0) and (CtNKind[c] = cnkBinary) and ((CtNOp[c] = '.*') or (CtNOp[c] = '->*')) then
    begin
      { (o.*pmf) (args): this is o adjusted by pmf.a; the function is
        pmf.p, or the vtable entry at offset pmf.p - 1 when that is odd }
      mt := CtUnqual(CtNType[CtNB[c]]);
      cls := CxsClassOf(CtTSub2[mt]);
      tf := CxgNewTemp(mt);
      tobj := CxgNewTemp(CtTyPtr(CtTBuiltin[ctbChar]));
      { a class returned through the hidden pointer goes first, as for a
        named member: (a.*Op) (b, ov) returning llvm::APInt passed no
        result slot, and llvm checkedAdd's callee wrote its APInt through
        the object pointer (CheckedArithmeticTest: 9 crashes) }
      if pre <> '' then pre := pre + ', ';
      s := '(' + tf + ' = ' + CxgExpr(CtNB[c]) + ', ' + tobj + ' = (char *)(' + CxgMemPtrObj(c) + ') + (' + tf + '.a >> 1), ((' +
           CxgMfpSig(CtTSub[mt], cls, '(*)') + ')((' + tf + '.a & 1) ? *(long *)(*(char **)' + tobj + ' + ' + tf +
           '.p) : ' + tf + '.p))(' + CxgArgs(n, pre + '(' + CxgDeclarator(CtTyPtr(CtTyClass(cls)), '') + ')' + tobj) + '))';
    end
    else
    if (CtNType[callee] >= 0) and (CtTKind[CtUnqual(CtNonRef(CtNType[callee]))] = ctkPtr) and
       CxgFirstMatters(n, callee, False) then
    begin
      this_ := CxgExpr(callee);
      tmp := CxgNewTemp(CtUnqual(CtNonRef(CtNType[callee])));
      s := '(' + tmp + ' = ' + this_ + ', (' + tmp + ')(' + CxgArgs(n, pre) + '))';
    end
    else
      s := '(' + CxgExpr(callee) + ')(' + CxgArgs(n, pre) + ')';
  end;
  if f >= 0 then ft := CtDType[f]
  else
  begin
    ft := CtNType[callee];
    if CxsIsPtr(ft) then ft := CtTSub[ft];
  end;
  if (ft >= 0) and (CtTKind[ft] = ctkFunc) and CtIsRef(CtTSub[ft]) then s := '(*' + s + ')';
  Result := s;
end;

{ base pointer p (an expression) to derived class toCls: back by the
  base's offset (static_cast<D *> (pb), a non-virtual path); a null
  pointer stays null when nullOk }
function CxgPtrToDerived(const p: AnsiString; fromCls, toCls: Integer; nullOk: Boolean): AnsiString;
var off: Integer; dt: AnsiString;
begin
  off := CxgBaseOff(toCls, fromCls, 0);
  dt := CxgDeclarator(CtTyPtr(CtTyClass(toCls)), '');
  if off = 0 then Result := '((' + dt + ')(' + p + '))'
  else if not nullOk then Result := '((' + dt + ')((char *)(' + p + ') - ' + CtIntS(off) + '))'
  else Result := '((' + p + ') ? (' + dt + ')((char *)(' + p + ') - ' + CtIntS(off) + ') : (' + dt + ')0)';
end;

function CxgCastExpr(n: Integer): AnsiString;
var a, t, st, fromCls, toCls, off: Integer; e, tmp: AnsiString;
begin
  a := CtNA[n];
  t := CtNType[n];
  if CtNIVal[n] = 7 then begin Result := CxgExpr(a); Exit; end;
  if CtNIVal[n] = 4 then begin
    Result := CxgDynCast(n);
    if Result <> '' then Exit;
  end;
  if (CtNIVal[n] = cxcImplicit) and CtIsRef(t) then
  begin
    { bind: the address, adjusted to a base }
    st := CtUnqual(CtNType[a]);
    fromCls := CxsClassOf(st);
    toCls := CxsClassOf(CtUnqual(CtTSub[t]));
    if (fromCls >= 0) and (toCls >= 0) and (fromCls <> toCls) and (CtNCat[a] <> ccPrvalue) then
      Result := CxgPtrToBaseDyn(CxgAddr(a), fromCls, toCls)
    else if CtTKind[CtUnqual(CtTSub[t])] = ctkFunc then
      Result := CxgExpr(a)
    else
      Result := CxgAddr(a);
    Exit;
  end;
  if not CtIsRef(t) and (a >= 0) and (CtNCat[n] <> ccPrvalue) and (CtNIVal[n] <> cxcImplicit) then
  begin
    { a cast to a reference type typed as its referent with a glvalue
      category (`static_cast<T&&>(t)`, std::move, std::forward): the
      operand's object, not a value cast of it (`&((int)(*t))` was the
      address of a temporary) }
    fromCls := CxsClassOf(CtUnqual(CtNType[a]));
    toCls := CxsClassOf(CtUnqual(t));
    if (fromCls >= 0) and (toCls >= 0) and (fromCls <> toCls) and CxsDerivesFrom(fromCls, toCls, 0) then
      { derived to base: the base subobject (static_cast<B &> (d) and
        (B &) d named the derived object's first bytes: a silent
        miscompile for any base not at offset 0) }
      Result := '(*' + CxgPtrToBase(CxgAddr(a), fromCls, toCls) + ')'
    else if (fromCls >= 0) and (toCls >= 0) and (fromCls <> toCls) and CxsDerivesFrom(toCls, fromCls, 0) and
            not CxgBasePathVirtual(toCls, fromCls, 0) then
      Result := '(*' + CxgPtrToDerived(CxgAddr(a), fromCls, toCls, False) + ')'
    else
      Result := '(*(' + CxgDeclarator(CtTyPtr(t), '') + ')' + CxgAddr(a) + ')';
    Exit;
  end;
  if CtIsRef(t) then
  begin
    { an explicit cast to a reference type: an lvalue of the target, the
      base subobject for a derived-to-base cast }
    fromCls := CxsClassOf(CtUnqual(CtNType[a]));
    toCls := CxsClassOf(CtUnqual(CtTSub[t]));
    if (fromCls >= 0) and (toCls >= 0) and (fromCls <> toCls) and CxsDerivesFrom(fromCls, toCls, 0) then
      Result := '(*' + CxgPtrToBase(CxgAddr(a), fromCls, toCls) + ')'
    else if (fromCls >= 0) and (toCls >= 0) and (fromCls <> toCls) and CxsDerivesFrom(toCls, fromCls, 0) and
            not CxgBasePathVirtual(toCls, fromCls, 0) then
      Result := '(*' + CxgPtrToDerived(CxgAddr(a), fromCls, toCls, False) + ')'
    else
      Result := '(*(' + CxgDeclarator(CtTyPtr(CtTSub[t]), '') + ')' + CxgAddr(a) + ')';
    Exit;
  end;
  e := CxgExpr(a);
  st := CtUnqual(CtNType[a]);
  if CxsIsVoid(t) then begin Result := '((void)(' + e + '))'; Exit; end;
  { pointers to members: from a null constant, to bool }
  if (CtUnqual(t) >= 0) and (CtTKind[CtUnqual(t)] = ctkMemPtr) then
  begin
    if (st >= 0) and (CtTKind[st] = ctkMemPtr) then
    begin
      Result := e;
      { B::* to D::*: the base's offset in D is added, to the offset of a
        data member (-1, null, stays null) or to a member function
        pointer's this adjustment (a, twice the bytes, beside the
        virtual bit) }
      fromCls := -1; toCls := -1;
      if CxsIsClassT(CtUnqual(CtTSub2[st])) then fromCls := CtTDecl[CtUnqual(CtTSub2[st])];
      if CxsIsClassT(CtUnqual(CtTSub2[CtUnqual(t)])) then toCls := CtTDecl[CtUnqual(CtTSub2[CtUnqual(t)])];
      if (fromCls >= 0) and (toCls >= 0) and (fromCls <> toCls) then
      begin
        off := CxgBaseOff(toCls, fromCls, 0);
        if off <> 0 then
        begin
          if CtTKind[CtTSub[st]] = ctkFunc then
          begin
            CxgNeedMfp;
            Result := 'cxmfp_adj(' + e + ', ' + CtIntS(2 * off) + ')';
          end
          else
          begin
            CxgNeedMfp;
            Result := 'cxmp_adj(' + e + ', ' + CtIntS(off) + ')';
          end;
        end;
      end;
    end
    else if CtTKind[CtTSub[CtUnqual(t)]] = ctkFunc then begin CxgNeedMfp; Result := 'cxmfp_make(0, 0)'; end
    else Result := '(-1L)';
    Exit;
  end;
  if (st >= 0) and (CtTKind[st] = ctkMemPtr) then
  begin
    if CtTKind[CtTSub[st]] = ctkFunc then Result := 'cxmfp_nn(' + e + ')'
    else Result := '((' + e + ') != -1)';
    Exit;
  end;
  if (st >= 0) and (CtTKind[st] = ctkArray) and CxsIsPtr(CtUnqual(t)) then
  begin
    Result := '((' + CxgDeclarator(CtUnqual(t), '') + ')(' + e + '))';
    Exit;
  end;
  { derived* -> base*: the base subobject }
  if CxsIsPtr(st) and CxsIsPtr(CtUnqual(t)) then
  begin
    fromCls := CxsClassOf(CtUnqual(CtTSub[st]));
    toCls := CxsClassOf(CtUnqual(CtTSub[CtUnqual(t)]));
    if (fromCls >= 0) and (toCls >= 0) and (fromCls <> toCls) and CxsDerivesFrom(fromCls, toCls, 0) then
    begin
      if (CxgBaseOff(fromCls, toCls, 0) = 0) and not CxgBasePathVirtual(fromCls, toCls, 0) then
        Result := CxgPtrToBase(e, fromCls, toCls)
      else
      begin
        { null stays null; the operand once (it was written twice, so
          `V *p = new A` allocated and constructed two A's) }
        if not CxgIsIdent(e) then
        begin
          tmp := CxgNewTemp(st);
          Result := '((' + tmp + ' = ' + e + ') ? ' + CxgPtrToBaseDyn(tmp, fromCls, toCls) +
                    ' : (' + CxgDeclarator(CtUnqual(t), '') + ')0)';
        end
        else
          Result := '((' + e + ') ? ' + CxgPtrToBaseDyn(e, fromCls, toCls) +
                    ' : (' + CxgDeclarator(CtUnqual(t), '') + ')0)';
      end;
      Exit;
    end;
    { base* -> derived* (static_cast, or a C-style cast): back by the
      offset; null stays null }
    if (fromCls >= 0) and (toCls >= 0) and (fromCls <> toCls) and CxsDerivesFrom(toCls, fromCls, 0) and
       not CxgBasePathVirtual(toCls, fromCls, 0) and (CxgBaseOff(toCls, fromCls, 0) <> 0) then
    begin
      if not CxgIsIdent(e) then
      begin
        tmp := CxgNewTemp(st);
        Result := '((' + tmp + ' = ' + e + ') ? (' + CxgDeclarator(CtUnqual(t), '') + ')((char *)(' + tmp + ') - ' +
                  CtIntS(CxgBaseOff(toCls, fromCls, 0)) + ') : (' + CxgDeclarator(CtUnqual(t), '') + ')0)';
      end
      else
        Result := CxgPtrToDerived(e, fromCls, toCls, True);
      Exit;
    end;
  end;
  if CxgIsClassVal(t) then
  begin
    Result := e;
    Exit;
  end;
  { to a function pointer: a null constant is plain 0, and a function (or a
    pointer to one) of that very type needs no cast. gcc insn-output.cc's
    operand_data[24276] and insn_data[14969] tables wrote one cast per entry,
    and pxx's C stage makes a procedure type per cast written: "too many
    procedures" }
  if CxsIsPtr(CtUnqual(t)) and (CtTKindOf(CxsResolveT(CtUnqual(CtTSub[CtUnqual(t)]))) = ctkFunc) then
  begin
    if (e = '0') or (e = '(0)') then begin Result := '0'; Exit; end;
    if (st >= 0) and (CtTKind[st] = ctkFunc) and
       CxsSameFuncType(CxsResolveT(st), CxsResolveT(CtUnqual(CtTSub[CtUnqual(t)]))) then
    begin
      Result := e;
      Exit;
    end;
    if CxsIsPtr(st) and (CtTKindOf(CxsResolveT(CtUnqual(CtTSub[st]))) = ctkFunc) and
       CxsSameFuncType(CxsResolveT(CtUnqual(CtTSub[st])), CxsResolveT(CtUnqual(CtTSub[CtUnqual(t)]))) then
    begin
      Result := e;
      Exit;
    end;
  end;
  CxgNeedType(CtUnqual(t), False);
  Result := '((' + CxgDeclarator(CtUnqual(t), '') + ')(' + e + '))';
end;

{ does value-initialization (`T ()`, `T {}`) zero a cls object before any
  constructor runs? Yes unless cls has a user-provided default constructor
  ([dcl.init]/8): an implicit one, or one defaulted on its first declaration
  (gcc's vec: `vec () = default;`), leaves the zeroing to the initializer. }
function CxgValueInitZeroes(cls: Integer): Boolean;
var d: Integer;
begin
  Result := True;
  if (cls < 0) or (CtDInner[cls] < 0) then Exit;
  d := CtSFirst[CtDInner[cls]];
  while d >= 0 do
  begin
    if (CtDKind[d] = cdkFunc) and ((CtDFlags[d] and cdfCtor) <> 0) and
       ((CtDFlags[d] and (cdfDefaulted or cdfImplicit or cdfDeleted)) = 0) and (CxoRequired(d) = 0) then
    begin
      Result := False;
      Exit;
    end;
    d := CtDNextInScope[d];
  end;
end;

{ class value e constructed at addr, an aggregate's braced list member by
  member: `new S {"a", 5}` copied the list's temporary bitwise }
function CxgInitAt(e: Integer; const addr: AnsiString): AnsiString;
begin
  e := CxgStripSame(e);
  if CxgListInPlace(e) >= 0 then Result := CxgListInto(e, addr)
  else Result := CxgInitElem(e, addr);
end;

{ void cxeh_opdel_T(void *p): cls's own operator delete }
function CxgOpDeleteThunk(cls: Integer): AnsiString;
var call: AnsiString;
begin
  Result := 'cxeh_opdel_' + CxgTag(cls);
  if CxgProtoSeen(Result) then Exit;
  AppendString(CxgProtos, 'static void ' + Result + '(void *p);' + #10);
  call := CxgOpDeleteCall(cls, 'p');
  AppendString(CxgFuncs, 'static void ' + Result + '(void *p)' + #10 + '{' + #10 + '  ' + call + ';' + #10 + '}' + #10);
end;

{ `new T[n]` of class T: the class's own operator new[] when sema marked
  it used, else the global one; returns the function to call }
function CxgArrNewFn(cls: Integer): AnsiString;
var f: Integer;
begin
  Result := '_Znam';
  if cls < 0 then Exit;
  f := CxsClassOpNewArr(cls);
  if (f >= 0) and (CxsIsUsed(f) or (CtDBody[f] < 0)) then
  begin
    CxgNeedProto(f, '');
    Result := CxgFnName(f, '');
  end;
end;

{ an Itanium array cookie (the element count, 8 bytes before the array):
  a non-trivial destructor, or a sized usual operator delete[] (CxsArrSizedDelete) }
function CxgArrCookie(cls: Integer): Boolean;
begin
  Result := (cls >= 0) and (CxgNeedsDtor(cls, 0) or CxsArrSizedDelete(cls));
end;

{ the deallocation of `delete[] p` (p not null, its elements destroyed):
  the class's operator delete[] (given the whole allocation's size when it
  is the sized one), else the global one; the cookie's 8 bytes start it }
function CxgArrDelCall(cls: Integer; const p: AnsiString): AnsiString;
var f: Integer; base: AnsiString;
begin
  if CxgArrCookie(cls) then base := '(char *)' + p + ' - 8' else base := p;
  if cls >= 0 then f := CxsClassOpDeleteArr(cls) else f := -1;
  if (f >= 0) and (CxsIsUsed(f) or (CtDBody[f] < 0)) then
  begin
    CxgNeedProto(f, '');
    if CtListLen(CtTList[CtDType[f]]) = 2 then
      Result := CxgFnName(f, '') + '(' + base + ', ((unsigned long *)' + p + ')[-1] * sizeof (*(' +
                CxgClassPtrT(cls) + ')0) + 8)'
    else
      Result := CxgFnName(f, '') + '(' + base + ')';
  end
  else
    Result := '_ZdaPv(' + base + ')';
end;

function CxgNewExpr(n: Integer): AnsiString;
var t, elem, cls, acls, k, i: Integer; p, sz, q, c, mem, eh, pop: AnsiString; cookie, rest: Boolean; cv: Int64;
begin
  t := CtNType2[n];
  elem := CtTSub[CtNType[n]];
  CxgNeedType(elem, True);
  cls := CxsClassOf(CtUnqual(elem));
  { ::new T[n]: the global operator new[], and the cookie a destructor
    alone asks for (CxgArrDelCall of ::delete[] matches) }
  if (CtNIVal[n] and 8) <> 0 then acls := -1 else acls := cls;
  { new T[n]{a, b}: CxsNew made the list's items the elements'
    initializations; the elements past them are value-initialized }
  if ((CtNA[n] >= 0) or (CtTKind[t] = ctkArray)) and (CtNKid[n] >= 0) and
     (CtNKind[CtNKid[n]] = cnkInitList) then
  begin
    cookie := CxgArrCookie(acls) or ((cls >= 0) and CxgNeedsDtor(cls, 0));
    q := CxgNewTemp(CtTyBuiltin(ctbULong));
    p := CxgNewTemp(CtNType[n]);
    if CtNA[n] >= 0 then c := CxgExpr(CtNA[n]) else c := CtIntS(CtTN[t]);
    Result := '(' + q + ' = (unsigned long)(' + c + '), ';
    sz := q + ' * sizeof(' + CxgDeclarator(elem, '') + ')';
    if cookie then
      Result := Result + p + ' = (' + CxgDeclarator(CtNType[n], '') + ')((char *)' + CxgArrNewFn(acls) + '(' + sz + ' + 8) + 8), ' +
                '((unsigned long *)' + p + ')[-1] = ' + q + ', '
    else
      Result := Result + p + ' = (' + CxgDeclarator(CtNType[n], '') + ')' + CxgArrNewFn(acls) + '(' + sz + '), ';
    { a constant count the list fills leaves nothing to value-initialize
      (and APFloat has no default constructor to do it with) }
    i := 0;
    k := CtNKid[CtNKid[n]];
    while k >= 0 do begin Inc(i); k := CtNNext[k]; end;
    if CtNA[n] >= 0 then
    begin
      if not CxeEval(CtNA[n], cv) then cv := High(Int64);
    end
    else cv := CtTN[t];
    rest := (cv > i) and (cls >= 0) and CxgNeedsCtor(cls, 0);
    { an element that throws destroys the ones before it and gives the
      memory back ([except.ctor]/3, [expr.new]/26): new T[3]{0, 0, 1}
      leaked the array and both elements before the throwing one }
    eh := ''; pop := '';
    if CxgEhEnabled and
       (not CxgEhNoThrow(CtNKid[n], 0) or (rest and not CxgEhDefaultNoThrow(cls, 0))) then
    begin
      eh := 'ehan' + CtIntS(CxgTempN);
      Inc(CxgTempN);
      if cls >= 0 then
      begin
        AppendString(CxgTemps, '  struct cxehpart ' + eh + '; pxx_cxx_cleanup ' + eh + 'c;' + #10);
        if cookie then c := '(char *)' + p + ' - 8' else c := '(void *)' + p;
        sz := CxgArrPart(cls);
        Result := Result + '(' + eh + '.p = ' + p + ', ' + eh + '.b = 0, ' + eh + '.i = 0, ' +
                  eh + '.m = ' + c + ', pxx_cxx_cleanup_push(&' + eh + 'c, ' + sz + ', &' + eh + ')), ';
      end
      else
      begin
        AppendString(CxgTemps, '  pxx_cxx_cleanup ' + eh + 'c;' + #10);
        Result := Result + 'pxx_cxx_cleanup_push(&' + eh + 'c, _ZdaPv, (void *)' + p + '), ';
      end;
      pop := 'pxx_cxx_cleanup_pop(&' + eh + 'c, 0), ';
    end;
    i := 0;
    k := CtNKid[CtNKid[n]];
    while k >= 0 do
    begin
      if CtNKind[k] = cnkConstruct then
        Result := Result + CxgConstructInto(k, '(' + p + ' + ' + CtIntS(i) + ')') + ', '
      else if cls >= 0 then
        Result := Result + CxgInitAt(k, '(' + p + ' + ' + CtIntS(i) + ')') + ', '
      else
        Result := Result + '(' + p + ')[' + CtIntS(i) + '] = ' + CxgExpr(k) + ', ';
      Inc(i);
      if (eh <> '') and (cls >= 0) then Result := Result + eh + '.i = ' + CtIntS(i) + ', ';
      k := CtNNext[k];
    end;
    if cv <= i then
    begin
      Result := Result + pop + p + ')';
      Exit;
    end;
    if (cls < 0) or CxgValueInitZeroes(cls) or not CxgNeedsCtor(cls, 0) then
      Result := Result + '(' + q + ' > ' + CtIntS(i) + ' ? (void)__builtin_memset(' + p + ' + ' + CtIntS(i) +
                ', 0, (' + q + ' - ' + CtIntS(i) + ') * sizeof(' + CxgDeclarator(elem, '') + ')) : (void)0), ';
    { the rest: their own partial cleanup only, this one frees the memory }
    if rest then
    begin
      if eh <> '' then Result := Result + CxgArrCtor(cls) + '(' + p + ', ' + CtIntS(i) + ', ' + q + '), '
      else Result := Result + CxgArrNewCtor(cls, p, CtIntS(i), q) + ', ';
    end;
    Result := Result + pop + p + ')';
    Exit;
  end;
  if (cls >= 0) and ((CtNA[n] >= 0) or (CtTKind[t] = ctkArray)) and
     (CxgNeedsCtor(cls, 0) or CxgNeedsDtor(cls, 0) or (CxsClassOpNewArr(acls) >= 0) or
      (CxsClassOpDeleteArr(acls) >= 0)) then
  begin
    { new T[n] of class objects: an Itanium array cookie (the count, 8 bytes
      before the array) when the elements have a destructor }
    cookie := CxgArrCookie(acls) or ((cls >= 0) and CxgNeedsDtor(cls, 0));
    q := CxgNewTemp(CtTyBuiltin(ctbULong));
    p := CxgNewTemp(CtNType[n]);
    if CtNA[n] >= 0 then c := CxgExpr(CtNA[n]) else c := CtIntS(CtTN[t]);
    Result := '(' + q + ' = (unsigned long)(' + c + '), ';
    sz := q + ' * sizeof(' + CxgDeclarator(elem, '') + ')';
    if cookie then
      Result := Result + p + ' = (' + CxgDeclarator(CtNType[n], '') + ')((char *)' + CxgArrNewFn(acls) + '(' + sz + ' + 8) + 8), ' +
                '((unsigned long *)' + p + ')[-1] = ' + q + ', '
    else
      Result := Result + p + ' = (' + CxgDeclarator(CtNType[n], '') + ')' + CxgArrNewFn(acls) + '(' + sz + '), ';
    { new T[n] () of a class whose default constructor is not
      user-provided: zeroed first, as T () is }
    if ((CtNIVal[n] and 3) <> 0) and CxgValueInitZeroes(cls) then
      Result := Result + '__builtin_memset(' + p + ', 0, ' + sz + '), ';
    if CxgNeedsCtor(cls, 0) then Result := Result + CxgArrNewCtor(cls, p, '0', q) + ', ';
    Result := Result + p + ')';
    Exit;
  end;
  if CtNA[n] >= 0 then
  begin
    sz := '(sizeof(' + CxgDeclarator(elem, '') + ') * (' + CxgExpr(CtNA[n]) + '))';
    { new T[n] () / new T[n] {} value-initializes every element: zeroed.
      LLVM's APInt getClearedMemory is `new uint64_t[numWords] ()`, and a
      65-bit APInt read its second word from whatever the heap held
      (APIntTest: 37 failures) }
    if (CtNIVal[n] and 3) <> 0 then
    begin
      q := CxgNewTemp(CtTyBuiltin(ctbULong));
      p := CxgNewTemp(CtNType[n]);
      Result := '(' + q + ' = ' + sz + ', ' + p + ' = (' + CxgDeclarator(CtNType[n], '') + ')_Znam(' + q + '), ' +
                '__builtin_memset(' + p + ', 0, ' + q + '), ' + p + ')';
      Exit;
    end;
    Result := '((' + CxgDeclarator(CtNType[n], '') + ')_Znam(' + sz + '))';
    Exit;
  end;
  if CtTKind[t] = ctkArray then
  begin
    sz := '(sizeof(' + CxgDeclarator(t, '') + '))';
    if (CtNIVal[n] and 3) <> 0 then
    begin
      p := CxgNewTemp(CtNType[n]);
      Result := '(' + p + ' = (' + CxgDeclarator(CtNType[n], '') + ')_Znam(' + sz + '), ' +
                '__builtin_memset(' + p + ', 0, ' + sz + '), ' + p + ')';
      Exit;
    end;
    Result := '((' + CxgDeclarator(CtNType[n], '') + ')_Znam(' + sz + '))';
    Exit;
  end;
  p := CxgNewTemp(CtNType[n]);
  mem := '';
  { new (ptr) T, the standard placement form operator new(size_t, void*):
    the object goes where ptr points }
  if (CtNList[n] >= 0) and (CtNKid[CtNList[n]] >= 0) and (CtNNext[CtNKid[CtNList[n]]] < 0) and
     (CtNType[CtNKid[CtNList[n]]] >= 0) and (CtTKind[CtUnqual(CtNonRef(CtNType[CtNKid[CtNList[n]]]))] in [ctkPtr, ctkArray]) then
    Result := '(' + p + ' = (' + CxgDeclarator(CtNType[n], '') + ')(void *)(' + CxgExpr(CtNKid[CtNList[n]]) + ')'
  { a user placement operator new, resolved by CxsNew }
  else if (CtNList[n] >= 0) and (CtNA[CtNList[n]] >= 0) then
    Result := '(' + p + ' = (' + CxgDeclarator(CtNType[n], '') + ')(void *)(' + CxgExpr(CtNList[n]) + ')'
  { the class's own operator new (CxsClassOpNew), which sema marked used }
  else if (cls >= 0) and ((CtNIVal[n] and 8) = 0) and (CxsClassOpNew(cls) >= 0) and
          (CxsIsUsed(CxsClassOpNew(cls)) or (CtDBody[CxsClassOpNew(cls)] < 0)) then
  begin
    CxgNeedProto(CxsClassOpNew(cls), '');
    Result := '(' + p + ' = (' + CxgDeclarator(CtNType[n], '') + ')' + CxgFnName(CxsClassOpNew(cls), '') +
              '(sizeof(' + CxgDeclarator(elem, '') + '))';
    mem := 'c';
  end
  else
  begin
    Result := '(' + p + ' = (' + CxgDeclarator(CtNType[n], '') + ')_Znwm(sizeof(' + CxgDeclarator(elem, '') + '))';
    mem := 'g';
  end;
  k := CtNKid[n];
  { an initialization that throws gives the memory back ([expr.new]/26) }
  if (mem <> '') and CxgEhEnabled and
     (((k >= 0) and not CxgEhNoThrow(k, 0)) or
      ((k < 0) and (cls >= 0) and CxgNeedsCtor(cls, 0) and not CxgEhDefaultNoThrow(cls, 0))) then
  begin
    if mem = 'c' then mem := CxgOpDeleteThunk(cls) else mem := '_ZdlPv';
    q := 'ehn' + CtIntS(CxgTempN);
    Inc(CxgTempN);
    AppendString(CxgTemps, '  pxx_cxx_cleanup ' + q + ';' + #10);
    Result := Result + ', pxx_cxx_cleanup_push(&' + q + ', ' + mem + ', (void *)' + p + ')';
    mem := ', pxx_cxx_cleanup_pop(&' + q + ', 0)';
  end
  else mem := '';
  if (k >= 0) and (CtNKind[k] = cnkConstruct) then
  begin
    { `new (p) T ()` through a constructor that is not user-provided (`vec ()
      = default;`): CxgConstructInto zeroes first, as for T () }
    Result := Result + ', ' + CxgConstructInto(k, p);
  end
  else if (k >= 0) and (cls >= 0) then
    Result := Result + ', ' + CxgInitAt(k, p)
  else if k >= 0 then
    Result := Result + ', *' + p + ' = ' + CxgExpr(k)
  else if (cls >= 0) and CxgNeedsCtor(cls, 0) then
  begin
    { `new T ()` of a class whose default constructor is not user-provided:
      zeroed, then the implicit constructor (members that have one) }
    if ((CtNIVal[n] and 3) <> 0) and CxgValueInitZeroes(cls) then
      Result := Result + ', __builtin_memset(' + p + ', 0, sizeof(' + CxgDeclarator(elem, '') + '))';
    Result := Result + ', ' + CxgDefaultInit(cls, p);
  end
  else if (CtNIVal[n] and 3) <> 0 then
  begin
    { `new T ()` / `new (ptr) T ()` value-initializes: a class with no
      constructor to run is zeroed, as T () is. The placement form left the
      old bytes: gcc's vec::safe_grow_cleared builds its elements with
      `::new (dst) T ()`, and genmatch's vector of vectors kept a stale
      pointer in a slot it never pushed to. }
    if cls < 0 then Result := Result + ', *' + p + ' = 0'
    else Result := Result + ', __builtin_memset(' + p + ', 0, sizeof(' + CxgDeclarator(elem, '') + '))';
  end;
  Result := Result + mem + ', ' + p + ')';
end;

{ the slot of cls's deleting destructor in its primary vtable when that
  destructor is implicit and virtual because a base's is, or -1 }
function CxgImplDtorSlot(cls: Integer): Integer;
var x, sym: AnsiString; i, stop: Integer;
begin
  Result := -1;
  if not CxbBaseVirtualDtor(cls) then Exit;
  x := Copy(CxbVtableSymbol(cls), 5, MaxInt);
  if x = '' then Exit;
  if x[1] = 'N' then sym := '_Z' + Copy(x, 1, Length(x) - 1) + 'D0Ev'
  else sym := '_ZN' + x + 'D0Ev';
  if not CxbVtable(cls) then Exit;
  stop := CxbVtN;
  for i := 1 to CxbVtAddrN - 1 do
    if (CxbVtAddr[i] > CxbVtAddr[0]) and (CxbVtAddr[i] < stop) then stop := CxbVtAddr[i];
  for i := CxbVtAddr[0] to stop - 1 do
    if CxbVt[i] = sym then begin Result := i - CxbVtAddr[0]; Exit; end;
end;

{ the deallocation of object p of class cls: the class's own operator
  delete (CxsClassOpDelete) when it has one sema made sure exists, else
  the global one }
function CxgOpDeleteCall(cls: Integer; const p: AnsiString): AnsiString;
var f: Integer;
begin
  f := CxsClassOpDelete(cls);
  if (f >= 0) and (CxsIsUsed(f) or (CtDBody[f] < 0)) then
  begin
    CxgNeedProto(f, '');
    { the sized form gets the object's size: cls is the object's own class
      (a deleting destructor's, or the static type when the destructor is
      not virtual) }
    if CtListLen(CtTList[CtDType[f]]) = 2 then
      Result := CxgFnName(f, '') + '(' + p + ', sizeof (*(' + CxgClassPtrT(cls) + ')0))'
    else
      Result := CxgFnName(f, '') + '(' + p + ')';
  end
  else
    Result := '_ZdlPv(' + p + ')';
end;

function CxgDeleteExpr(n: Integer): AnsiString;
var t, cls, d, k: Integer; p, q: AnsiString;
begin
  t := CtUnqual(CtNType[CtNA[n]]);
  cls := CxsClassOf(CtUnqual(CtTSub[t]));
  p := CxgNewTemp(t);
  { ::delete / ::delete[]: the global deallocation functions, never the
    class's ([expr.delete]/9). A virtual destructor: the complete-object
    one (D1, the slot before D0) through the vtable, then ::operator delete
    of the most derived object (offset-to-top, vtable[-2]) }
  if CtNStr[n] = '::' then
  begin
    if CtNIVal[n] = 1 then
    begin
      if (cls >= 0) and CxgNeedsDtor(cls, 0) then
        Result := '(' + p + ' = ' + CxgExpr(CtNA[n]) + ', ' + p + ' ? (' + CxgArrDtor(cls) + '(' + p +
                  ', ((unsigned long *)' + p + ')[-1]), _ZdaPv((char *)' + p + ' - 8)) : (void)0)'
      else
        Result := '(' + p + ' = ' + CxgExpr(CtNA[n]) + ', _ZdaPv(' + p + '))';
      Exit;
    end;
    if (cls >= 0) and CxgNeedsDtor(cls, 0) then
    begin
      d := CxgDtorOf(cls);
      k := -1;
      if (d >= 0) and CxbIsVirtual(cls, d) then k := CxgVirtSlot(d, '0')
      else if d < 0 then k := CxgImplDtorSlot(cls);
      if k >= 1 then
      begin
        q := CxgNewTemp(CtTyPtr(CtTBuiltin[ctbVoid]));
        Result := '(' + p + ' = ' + CxgExpr(CtNA[n]) + ', ' + p + ' ? (' + q + ' = (char *)' + p +
                  ' + ((long *)*(void ***)' + p + ')[-2], ((void (*)(void *))((*(void ***)' + p + ')[' +
                  CtIntS(k - 1) + ']))(' + p + '), _ZdlPv(' + q + ')) : (void)0)';
        Exit;
      end;
      Result := '(' + p + ' = ' + CxgExpr(CtNA[n]) + ', ' + p + ' ? (' + CxgDtorCall(cls, p) + ', _ZdlPv(' + p +
                ')) : (void)0)';
      Exit;
    end;
    Result := '_ZdlPv(' + CxgExpr(CtNA[n]) + ')';
    Exit;
  end;
  if (CtNIVal[n] = 1) and (cls >= 0) and CxgNeedsDtor(cls, 0) then
  begin
    Result := '(' + p + ' = ' + CxgExpr(CtNA[n]) + ', ' + p + ' ? (' + CxgArrDtor(cls) + '(' + p +
              ', ((unsigned long *)' + p + ')[-1]), ' + CxgArrDelCall(cls, p) + ') : (void)0)';
    Exit;
  end;
  if (CtNIVal[n] = 1) and (cls >= 0) and (CxsClassOpDeleteArr(cls) >= 0) then
  begin
    Result := '(' + p + ' = ' + CxgExpr(CtNA[n]) + ', ' + p + ' ? ' + CxgArrDelCall(cls, p) + ' : (void)0)';
    Exit;
  end;
  if CtNIVal[n] = 1 then
  begin
    Result := '(' + p + ' = ' + CxgExpr(CtNA[n]) + ', _ZdaPv(' + p + '))';
    Exit;
  end;
  if (cls >= 0) and CxgNeedsDtor(cls, 0) then
  begin
    d := CxgDtorOf(cls);
    if (d >= 0) and CxbIsVirtual(cls, d) and (CxgVirtSlot(d, '0') >= 0) then
    begin
      { the deleting destructor through the vtable: slot of D0 }
      Result := '(' + p + ' = ' + CxgExpr(CtNA[n]) + ', ' + p + ' ? ((void (*)(void *))((*(void ***)' + p + ')[' +
                CtIntS(CxgVirtSlot(d, '0')) + ']))(' + p + ') : (void)0)';
      Exit;
    end;
    { an implicit destructor is virtual when a base's is ([class.dtor]/13),
      a virtual base's too: the object may be bigger than cls and start
      before it }
    if d < 0 then k := CxgImplDtorSlot(cls) else k := -1;
    if k >= 0 then
    begin
      Result := '(' + p + ' = ' + CxgExpr(CtNA[n]) + ', ' + p + ' ? ((void (*)(void *))((*(void ***)' + p + ')[' +
                CtIntS(k) + ']))(' + p + ') : (void)0)';
      Exit;
    end;
    Result := '(' + p + ' = ' + CxgExpr(CtNA[n]) + ', ' + p + ' ? (' + CxgDtorCall(cls, p) + ', ' + CxgOpDeleteCall(cls, p) + ') : (void)0)';
    Exit;
  end;
  if cls >= 0 then
  begin
    Result := '(' + p + ' = ' + CxgExpr(CtNA[n]) + ', ' + CxgOpDeleteCall(cls, p) + ')';
    Exit;
  end;
  Result := '_ZdlPv(' + CxgExpr(CtNA[n]) + ')';
end;

{ the value of a decl used as a constant (enumerator, const static member) }
function CxgConstValue(n: Integer; var s: AnsiString): Boolean;
var v: Int64;
begin
  Result := False;
  if not CxeEval(n, v) then Exit;
  s := CxgIntLit(v, CtNType[n]);
  Result := True;
end;

{ a nested braced list as a C initializer: `{a, b}`, its own nested lists
  likewise }
function CxgInitBraces(n: Integer): AnsiString; forward;

{ the next member a class's braced list initializes, from decl f on (-1 at
  the end) }
function CxgNextAggMember(f: Integer): Integer;
begin
  while (f >= 0) and not CxsIsAggMember(f) do f := CtDNextInScope[f];
  Result := f;
end;

{ the elements of braced list n, comma-separated. For a class they are
  designated (`.c = 3`): the C struct may hold padding members the
  layout inserted (`char cxpad0[2]`, an unnamed bit-field) that a
  positional initializer would fill instead }
function CxgInitElems(n: Integer): AnsiString;
var k, cls, f, e: Integer; t: Integer;
begin
  Result := '';
  t := CtUnqual(CtNType[n]);
  cls := -1;
  if (t >= 0) and (CtTKind[t] <> ctkArray) then cls := CxsClassOf(t);
  f := -1;
  if cls >= 0 then f := CxsUnionPick(n, cls);
  if (f < 0) and (cls >= 0) and (CtDInner[cls] >= 0) then f := CxgNextAggMember(CtSFirst[CtDInner[cls]]);
  { appended in place: `Result := Result + e` per element copied the whole
    list each time and kept every copy, so a 218382-byte table (libcpp
    uname2c_tree) needed far more than 75 GB }
  k := CtNKid[n];
  while k >= 0 do
  begin
    if Result <> '' then AppendString(Result, ', ');
    if f >= 0 then
    begin
      AppendString(Result, '.' + CtDName[f] + ' = ');
      f := CxgNextAggMember(CtDNextInScope[f]);
    end;
    { a member's default initializer, `int a[3] = {1, 2, 3}`, arrives as
      a 'dmi' comma (CxsSkippedElem), maybe under an implicit conversion:
      as an expression it was a compound
      literal `.a = ((int [3]){1, 2, 3})`, an array expression the C stage
      read as 0 (`B{}.a[1]` was 0; fmt ranges-test
      lvalue_qualified_begin_end) }
    e := k;
    if (CtNKind[e] = cnkComma) and (CtNStr[e] = 'dmi') and (CtNB[e] >= 0) then e := CtNB[e];
    while (CtNKind[e] = cnkCast) and (CtNIVal[e] = cxcImplicit) and (CtNA[e] >= 0) do e := CtNA[e];
    { only to an array: an implicit conversion of a list to another type
      (std::initializer_list<int> from `{1, 2, 3}`) is a real one }
    if (CtNKind[e] = cnkInitList) and ((e = k) or
       ((CtUnqual(CtNType[e]) >= 0) and (CtTKind[CtUnqual(CtNType[e])] = ctkArray) and
        (CtUnqual(CtNType[k]) >= 0) and (CtTKind[CtUnqual(CtNType[k])] = ctkArray))) then
      AppendString(Result, CxgInitBraces(e))
    else AppendString(Result, CxgExpr(k));
    k := CtNNext[k];
  end;
  if Result = '' then Result := '0';
end;

function CxgInitBraces(n: Integer): AnsiString;
begin
  { an aggregate with bases is built in a temporary, an expression of its
    type (a block-scope C initializer may be one) }
  if CxgListInPlace(n) >= 0 then begin Result := CxgExpr(n); Exit; end;
  CxgNeedType(CtUnqual(CtNType[n]), True);
  Result := '{' + CxgInitElems(n) + '}';
end;

{ GNU ({ stmt; ...; expr; }) as the same C construct: the statements are
  emitted into a string of their own, the last expression statement is the
  value. gcc's obstack macros (XOBNEW -> obstack_alloc) are the users.
  A local with a destructor inside would need its destructor after the
  value is computed; that is refused rather than run early. }
function CxgStmtExpr(n: Integer): AnsiString;
var saveBody, saveIndent, inner, value: AnsiString; k, last, mark: Integer;
begin
  saveBody := CxgBody;
  saveIndent := CxgIndent;
  CxgBody := '';
  CxgIndent := '';
  mark := CxgCleanN;
  value := '';
  last := -1;
  k := CtNKid[CtNB[n]];
  while k >= 0 do
  begin
    if CtNNext[k] < 0 then last := k
    else CxgStmt(k);
    k := CtNNext[k];
  end;
  if last >= 0 then
  begin
    if (CtNKind[last] = cnkExprStmt) and (CtNA[last] >= 0) then value := CxgExpr(CtNA[last])
    else CxgStmt(last);
  end;
  if CxgCleanN <> mark then
    CxsError(n, 'C++: a statement expression with a local that has a destructor is not supported yet');
  CxgCleanN := mark;
  inner := CxgBody;
  CxgBody := saveBody;
  CxgIndent := saveIndent;
  if value <> '' then Result := '({ ' + inner + value + '; })'
  else Result := '({ ' + inner + '(void)0; })';
end;

{ is s an identifier followed only by `[...]` subscripts (each bracket
  group balanced)? Such an index base needs no parentheses }
function CxgIsPlainPostfix(const s: AnsiString): Boolean;
var i, depth: Integer;
begin
  Result := False;
  if (s = '') or not (s[1] in ['A'..'Z', 'a'..'z', '_']) then Exit;
  i := 1;
  while (i <= Length(s)) and (s[i] in ['A'..'Z', 'a'..'z', '0'..'9', '_']) do Inc(i);
  while i <= Length(s) do
  begin
    if s[i] <> '[' then Exit;
    depth := 0;
    repeat
      if s[i] = '[' then Inc(depth)
      else if s[i] = ']' then Dec(depth);
      Inc(i);
    until (depth = 0) or (i > Length(s));
    if depth <> 0 then Exit;
  end;
  Result := True;
end;

function CxgExpr(n: Integer): AnsiString;
var d, k, cls, t, a: Integer; s, tmp, sa, callee: AnsiString;
begin
  if n < 0 then begin Result := ''; Exit; end;
  case CtNKind[n] of
    cnkIntLit: Result := CxgIntLit(CtNIVal[n], CtNType[n]);
    cnkCharLit: Result := CxgIntLit(CtNIVal[n], CtTBuiltin[ctbInt]);
    cnkBoolLit: Result := CtIntS(CtNIVal[n]);
    cnkNullptr: Result := '((void *)0)';
    cnkFloatLit:
      begin
        s := CtNStr[n];
        Result := s;
      end;
    cnkStrLit: Result := CxgStrLitNode(n);
    cnkThis: if CxgThisText <> '' then Result := CxgThisText else Result := 'this';
    cnkLambda: Result := CxgLambda(n);
    cnkThrow: Result := CxgEhThrow(n);
    cnkName:
      begin
        d := CtNDecl[n];
        if d < 0 then begin Result := '0 /* unbound ' + CtNStr[n] + ' */'; Exit; end;
        case CtDKind[d] of
          cdkEnumerator:
            if not CxgConstValue(n, Result) then Result := '0';
          cdkFunc:
            begin
              CxgNeedProto(d, '');
              Result := CxgFnName(d, '');
            end;
          cdkVar, cdkParam:
            begin
              if CxgFoldedConstMember(n, s) then
              begin
                Result := s;
                Exit;
              end;
              if (d = CxgNrvo) and (d >= 0) then begin Result := '(*cxret)'; Exit; end;
              Result := CxgVarName(d);
              if CtIsRef(CtDType[d]) then Result := '(*' + Result + ')'
              else if (CtDKind[d] = cdkParam) and CxgByRef(CtDType[d]) then Result := '(*' + Result + ')';
            end;
        else
          Result := CtDName[d];
        end;
      end;
    cnkMember:
      begin
        d := CtNDecl[n];
        { an enumerator through an object (`this->ONE_PACKAGE`, `result.EQ`,
          cmake cmCPackIFWGenerator.cxx / cmPkgConfigResolver.cxx): its
          value, not a field: "no member named 'EQ' in this struct/union" }
        if (d >= 0) and (CtDKind[d] = cdkEnumerator) then
        begin
          if not CxgConstValue(n, Result) then Result := CtIntS(CtDIVal[d]);
          Exit;
        end;
        if (d >= 0) and (CtDKind[d] = cdkVar) then
        begin
          Result := CxgVarName(d);
          if CtIsRef(CtDType[d]) then Result := '(*' + Result + ')';
          Exit;
        end;
        cls := CxsClassOf(CtUnqual(CtNType[CtNA[n]]));
        { a member access reads the layout: the full struct, not a forward
          declaration (a class only an inline member function uses) }
        if cls >= 0 then CxgNeedStruct(cls);
        if (d >= 0) and (cls >= 0) and (CxsMemberScopeClass(d) <> cls) then
          Result := '(' + CxgPtrToBaseDyn(CxgAddr(CtNA[n]), cls, CxsMemberScopeClass(d)) + ')->' + CtNStr[n]
        { (*p).m as p->m: the same member, and pxx's C frontend misreads
          a member of a double dereference of a call, `(**f()).v`
          (crashed a trailing-return-type test, see backlog ticket) }
        else if (CtNKind[CtNA[n]] = cnkUnary) and (CtNOp[CtNA[n]] = '*') then
          Result := '(' + CxgExpr(CtNA[CtNA[n]]) + ')->' + CtNStr[n]
        { a member of a class prvalue that needs destroying: the object is
          a temporary of the full-expression, destroyed at its end. As a bare
          value its slot was never destroyed (gcc tree_nonzero_bits:
          `wi::bit_and (a, b) == 0` leaked a wide_int per call) }
        else if (CtNCat[CtNA[n]] = ccPrvalue) and (cls >= 0) and CxgNeedsDtor(cls, 0) and
                CxgObjTempInto(CtNA[n], s) then
          Result := '(' + s + ').' + CtNStr[n]
        else
          Result := '(' + CxgExpr(CtNA[n]) + ').' + CtNStr[n];
        if (d >= 0) and (CtDKind[d] = cdkField) and CtIsRef(CtDType[d]) then Result := '(*' + Result + ')';
        { a bit-field wider than int has its declared type in C++
          arithmetic; in C (gcc's and pxx's) it keeps its own width, so
          uint64_t m_val : 61 multiplied modulo 2^61. gcc's
          profile_count::probability_in computes m_val * max_probability:
          pxx-built cc1 got other branch probabilities and allocated
          other registers. A read is cast to the declared type }
        if (d >= 0) and (CtDKind[d] = cdkField) and (n <> CxgLvalNode) and
           (CtDTarget[d] >= 0) and (CxbBitWidth(d) > 32) then
          Result := '((' + CxgDeclarator(CtDType[d], '') + ')' + Result + ')';
      end;
    cnkCall: Result := CxgCallExpr(n);
    cnkUnary:
      begin
        if CtNOp[n] = '*' then begin CxgNeedPointee(CtNA[n]); Result := '(*' + CxgExpr(CtNA[n]) + ')'; end
        else if (CtNOp[n] = '&') and (CtNDecl[n] >= 0) and (CtNType[n] >= 0) and (CtTKind[CtUnqual(CtNType[n])] = ctkMemPtr) then
        begin
          d := CtNDecl[n];
          cls := CxsMemberScopeClass(d);
          if CtDKind[d] = cdkField then
          begin
            CxgNeedStruct(cls);
            Result := '((long)&((' + CxgDeclarator(CtTyPtr(CtTyClass(cls)), '') + ')0)->' + CtDName[d] + ')';
          end
          else
          begin
            CxgNeedMfp;
            if CxbIsVirtual(cls, d) and (CxbVirtSlot(d, '') >= 0) then
              Result := 'cxmfp_make(' + CtIntS(8 * CxbVirtSlot(d, '')) + ', 1)'
            else
            begin
              CxgNeedProto(d, '');
              Result := 'cxmfp_make((long)' + CxgFnName(d, '') + ', 0)';
            end;
            { in a global's constant initializer C takes no call: the two
              words as an aggregate (`int (S::*g) (int) = &S::get;`, llvm
              ScalarEvolution's ExtendOpTraits<...>::GetExtendExpr, "expected
              ';'") }
            if CxgConstInitNow then
              Result := '{ ' + Copy(Result, 12, Length(Result) - 12) + ' }';
          end;
        end
        else if CtNOp[n] = '&' then Result := CxgAddr(CtNA[n])
        else if (CtNOp[n] = '++') or (CtNOp[n] = '--') then
        begin
          CxgNeedPointee(CtNA[n]);
          if CtNIVal[n] = 1 then Result := '(' + CxgLhs(CtNA[n]) + CtNOp[n] + ')'
          else Result := '(' + CtNOp[n] + CxgLhs(CtNA[n]) + ')';
        end
        else if (CtNOp[n] = '__real__') or (CtNOp[n] = '__imag__') then
        begin
          { gcc's complex parts, an lvalue: the C front has a _Complex T as
            the struct of two T, __re and __im (pxx/complex_types.h). As
            `(__real__ x)` it read a call to an undeclared __real__
            (libstdc++ <complex>'s real (), fmt std-test). Of a real
            operand gcc's __real__ is the operand, __imag__ zero }
          t := -1;
          if CtNA[n] >= 0 then t := CtNType[CtNA[n]];
          if t >= 0 then t := CtUnqual(CtNonRef(t));
          if (t >= 0) and (CtTKind[t] = ctkTrait) and (CtTName[t] = '_Complex') then
          begin
            if CtNOp[n] = '__real__' then Result := '((' + CxgExpr(CtNA[n]) + ').__re)'
            else Result := '((' + CxgExpr(CtNA[n]) + ').__im)';
          end
          else if CtNOp[n] = '__real__' then Result := '(' + CxgExpr(CtNA[n]) + ')'
          else Result := '((void)(' + CxgExpr(CtNA[n]) + '), 0)';
        end
        else Result := '(' + CtNOp[n] + ' ' + CxgExpr(CtNA[n]) + ')';
      end;
    cnkBinary:
      if (CtNOp[n] = '.*') or (CtNOp[n] = '->*') then
        { a data member through its offset }
        Result := '(*(' + CxgDeclarator(CtTyPtr(CtNType[n]), '') + ')((char *)(' + CxgMemPtrObj(n) + ') + ' +
                  CxgExpr(CtNB[n]) + '))'
      else if ((CtNOp[n] = '==') or (CtNOp[n] = '!=')) and (CtNType[CtNA[n]] >= 0) and
              (CtTKind[CtUnqual(CtNType[CtNA[n]])] = ctkMemPtr) and (CtTKind[CtTSub[CtUnqual(CtNType[CtNA[n]])]] = ctkFunc) then
      begin
        Result := 'cxmfp_eq(' + CxgExpr(CtNA[n]) + ', ' + CxgExpr(CtNB[n]) + ')';
        if CtNOp[n] = '!=' then Result := '(!' + Result + ')';
      end
      else
      begin
        if (CtNOp[n] = '+') or (CtNOp[n] = '-') then begin CxgNeedPointee(CtNA[n]); CxgNeedPointee(CtNB[n]); end;
        if ((CtNOp[n] = '<<') or (CtNOp[n] = '>>')) and CxgOrdScalar(CtNType[CtNA[n]]) and
           CxgOrdMatters(CtNA[n], CtNB[n]) then
        begin
          s := CxgExpr(CtNA[n]);
          tmp := CxgNewTemp(CtUnqual(CtNType[CtNA[n]]));
          Result := '(' + tmp + ' = ' + s + ', ' + tmp + ' ' + CtNOp[n] + ' ' + CxgExpr(CtNB[n]) + ')';
          Exit;
        end;
        Result := '(' + CxgExpr(CtNA[n]) + ' ' + CtNOp[n] + ' ';
        k := CxgFTN;
        if (CtNOp[n] = '&&') or (CtNOp[n] = '||') then
          Result := Result + CxgGuardArm(k, CxgExpr(CtNB[n])) + ')'
        else
          Result := Result + CxgExpr(CtNB[n]) + ')';
      end;
    cnkAssign:
      begin
        if CxgIsClassVal(CtNType[n]) and CxgNontrivialAssign(CxsClassOf(CtUnqual(CtNType[n])), 0) then
          { the implicit copy/move assignment, member by member (a struct
            copy skipped the members' own operator=) }
          Result := '(*' + CxgImplAssign(CxsClassOf(CtUnqual(CtNType[n])), CtNIVal[n] = 1) +
                    '(&(' + CxgExpr(CtNA[n]) + '), ' + CxgExpr(CtNB[n]) + '))'
        else if CxgIsClassVal(CtNType[n]) and CxrIsEmpty(CxsClassOf(CtUnqual(CtNType[n]))) then
          { an empty class has no state, and as an empty base it shares its
            byte with the next member: a struct copy of that byte overwrote
            the low byte of unique_ptr's pointer (tuple<P*, default_delete>,
            gcc cc1 update_printer) }
          Result := '((void)(' + CxgExpr(CtNB[n]) + '), ' + CxgLhs(CtNA[n]) + ')'
        else if CxgIsClassVal(CtNType[n]) and CxgEffects(CtNB[n]) and not CxgOrdAddr(CtNA[n]) then
        begin
          s := CxgExpr(CtNB[n]);   { a pointer to the right operand }
          tmp := CxgNewTemp(CtTyPtr(CtUnqual(CtNonRef(CtNType[CtNB[n]]))));
          Result := '(' + tmp + ' = (' + CxgDeclarator(CtTyPtr(CtUnqual(CtNonRef(CtNType[CtNB[n]]))), '') + ')(' + s + '), ' +
                    CxgLhs(CtNA[n]) + ' = *' + tmp + ')';
        end
        else if CxgIsClassVal(CtNType[n]) then
          Result := '(' + CxgLhs(CtNA[n]) + ' = *(' + CxgExpr(CtNB[n]) + '))'
        else if CxgOrdScalar(CtNType[CtNB[n]]) and (CtNKind[CtNB[n]] <> cnkInitList) and
                ((CxgEffects(CtNB[n]) and ((CtNOp[n] <> '=') or not CxgOrdAddr(CtNA[n]))) or
                 (CxgEffects(CtNA[n]) and not CxgOrdConst(CtNB[n]))) then
        begin
          { the right operand first }
          if (CtNOp[n] = '+=') or (CtNOp[n] = '-=') then CxgNeedPointee(CtNA[n]);
          s := CxgExpr(CtNB[n]);
          tmp := CxgNewTemp(CtUnqual(CtNType[CtNB[n]]));
          Result := '(' + tmp + ' = ' + s + ', ' + CxgLhs(CtNA[n]) + ' ' + CtNOp[n] + ' ' + tmp + ')';
        end
        else
        begin
          if (CtNOp[n] = '+=') or (CtNOp[n] = '-=') then CxgNeedPointee(CtNA[n]);
          Result := '(' + CxgLhs(CtNA[n]) + ' ' + CtNOp[n] + ' ' + CxgExpr(CtNB[n]) + ')';
        end;
      end;
    cnkCond:
      { an lvalue conditional used as an object (`(c ? x : y).k = 30`,
        `(c ? i : j) = 9`): C has no lvalue conditional (the IR could
        not lower the assignment), so the object at either arm's address.
        Not an array (string literal arms, `w == A ? "a" : "p"`): a C
        conditional of arrays decays already, and `*(c ? (char (*)[2]) "a"
        : ...)` read a char where the decayed pointer was meant }
      if (CtNCat[n] <> ccPrvalue) and (CtNType[n] >= 0) and (CtTKind[CtUnqual(CtNonRef(CtNType[n]))] <> ctkFunc) and
         (CtTKind[CtUnqual(CtNonRef(CtNType[n]))] <> ctkArray) then
        Result := '(*' + CxgAddr(n) + ')'
      else
      begin
        Result := '(' + CxgExpr(CtNA[n]) + ' ? ';
        k := CxgFTN;
        Result := Result + CxgGuardArm(k, CxgExpr(CtNB[n])) + ' : ';
        k := CxgFTN;
        Result := Result + CxgGuardArm(k, CxgExpr(CtNC[n])) + ')';
      end;
    cnkComma:
      { A < 0: a parenthesized expression kept as such }
      if CtNA[n] < 0 then Result := '(' + CxgExpr(CtNB[n]) + ')'
      else Result := '(' + CxgExpr(CtNA[n]) + ', ' + CxgExpr(CtNB[n]) + ')';
    cnkIndex:
      begin
        { a subscript of a decayed array subscripts the array itself: the C
          frontend lost the row shape of `((int (*)[2])(m))[1]` (a pointer to
          an array, then subscripted and decayed again), so m[1][0] on an
          `int m[2][2]` read through garbage }
        a := CtNA[n];
        if (CtNKind[a] = cnkCast) and (CtNIVal[a] = cxcImplicit) and (CtNA[a] >= 0) and
           (CtNType[CtNA[a]] >= 0) and (CtTKind[CtUnqual(CtNonRef(CtNType[CtNA[a]]))] = ctkArray) then
          a := CtNA[a];
        CxgNeedPointee(a);
        CxgNeedPointee(CtNB[n]);
        if CxsIsPtr(CtNType[a]) and CxgOrdScalar(CtNType[a]) and CxgOrdMatters(a, CtNB[n]) and
           (CtTKind[CtUnqual(CtTSub[CtUnqual(CtNType[a])])] <> ctkArray) then
        begin
          { the pointer before the index }
          s := CxgExpr(a);
          tmp := CxgNewTemp(CtUnqual(CtNType[a]));
          Result := '(*(' + tmp + ' = ' + s + ', ' + tmp + ' + ' + CxgExpr(CtNB[n]) + '))';
          Exit;
        end;
        sa := CxgExpr(a);
        { a base that is a name or a subscript chain is written bare, so
          a chain over a multi-dimensional array stays one chain for the
          C stage: `(((colorcodes)[bg])[bold])[c]` on llvm's `const char
          colorcodes[2][2][16][11]` read a pointer from the table's bytes
          (the C stage flattens `m[i][j]..` only unparenthesized; a partial
          `(m[i])` is a row pointer without the row's shape), and
          raw_ostream::changeColor crashed (raw_ostreamTest.Colors,
          WithColorTest.ColorMode) }
        if CxgIsPlainPostfix(sa) then Result := sa + '[' + CxgExpr(CtNB[n]) + ']'
        else Result := '(' + sa + ')[' + CxgExpr(CtNB[n]) + ']';
      end;
    cnkCast: Result := CxgCastExpr(n);
    cnkSizeof, cnkAlignof:
      begin
        if CtNA[n] >= 0 then t := CtNType[CtNA[n]] else t := CtNType2[n];
        CxgNeedType(CtNonRef(t), True);
        if CtNKind[n] = cnkSizeof then Result := '(sizeof(' + CxgDeclarator(CtNonRef(t), '') + '))'
        else Result := '(_Alignof(' + CxgDeclarator(CtNonRef(t), '') + '))';
      end;
    cnkNew: Result := CxgNewExpr(n);
    cnkDelete: Result := CxgDeleteExpr(n);
    cnkConstruct:
      begin
        t := CtUnqual(CtNType[n]);
        tmp := CxgNewTemp(t);
        Result := '(' + CxgConstructInto(n, '&' + tmp) + ', ' + tmp + ')';
      end;
    cnkInitList:
      begin
        t := CtUnqual(CtNType[n]);
        CxgNeedType(t, True);
        { a nested list is a brace-enclosed initializer of the element, not
          a compound literal: an array member cannot be initialized from an
          array expression }
        if CtNStr[n] = 'static' then
          Result := CxgStaticListArray(n, t)
        else if (CtNStr[n] = 'ila') and (CtTKind[t] = ctkArray) and CxsIsClassT(CtUnqual(CtTSub[t])) and
                CxgNeedsDtor(CtTDecl[CtUnqual(CtTSub[t])], 0) then
          Result := CxgTempListArray(n, t)
        else if (CtNStr[n] = 'ilv') and (CtTKind[t] = ctkArray) and CxsIsClassT(CtUnqual(CtTSub[t])) and
                CxgNeedsDtor(CtTDecl[CtUnqual(CtTSub[t])], 0) then
          Result := CxgKeptListArray(n, t)
        else if CxgListInPlace(n) >= 0 then
        begin
          tmp := CxgNewTemp(t);
          Result := '(' + CxgListInto(n, '&' + tmp) + ', ' + tmp + ')';
        end
        else
        begin
          s := CxgInitElems(n);
          Result := '((' + CxgDeclarator(t, '') + '){' + s + '})';
        end;
      end;
    cnkTypeid: Result := CxgTypeid(n);
    cnkStmtExpr: Result := CxgStmtExpr(n);
    cnkTypeTrait, cnkNoexcept:
      if not CxgConstValue(n, Result) then Result := '0';
    cnkBuiltinCall:
      { std::addressof: the object's real address, past any operator& (the
        C has no overloads, so that is the plain address) }
      if (CtNStr[n] = '__builtin_addressof') and (CtNKid[n] >= 0) then
        Result := '(' + CxgAddr(CtNKid[n]) + ')'
      else if (CtNStr[n] = '__builtin_launder') and (CtNKid[n] >= 0) then
        Result := '(' + CxgExpr(CtNKid[n]) + ')'
      { code that runs is never constant evaluation (the constant evaluator
        answers 1 itself): libstdc++'s bitset<N>::_M_do_set and friends ask
        unguarded, and the C stage knew no such function (11 llvm Analysis
        units through std::bitset) }
      else if CtNStr[n] = '__builtin_is_constant_evaluated' then
        Result := '0'
      else if (CtNStr[n] = '__builtin_convertvector') and (CtNKid[n] >= 0) and (CtNNext[CtNKid[n]] >= 0) then
        Result := '__builtin_convertvector (' + CxgExpr(CtNKid[n]) + ', ' + CxgDeclarator(CtNType[n], '') + ')'
      else if (CtNStr[n] = '__builtin_va_arg') and (CtNKid[n] >= 0) and (CtNNext[CtNKid[n]] >= 0) and
              (CtNKind[CtNNext[CtNKid[n]]] = cnkTypeExpr) then
        { the C stage's va_arg, with the type spelled in C }
        Result := '__builtin_va_arg(' + CxgExpr(CtNKid[n]) + ', ' + CxgDeclarator(CtNType2[CtNNext[CtNKid[n]]], '') + ')'
      else if CxgComplexLibm(CtNStr[n], callee) then
        Result := callee + '(' + CxgArgs(n, '') + ')'
      else
        Result := CtNStr[n] + '(' + CxgArgs(n, '') + ')';
  else
    begin
      CxsError(n, 'the C emitter has no rule for node kind ' + CtIntS(CtNKind[n]));
      Result := '0';
    end;
  end;
end;

{ ---------------------------------------------------------------- statements }

procedure CxgPushClean(d: Integer);
begin
  if CxgCleanN >= Length(CxgClean) then SetLength(CxgClean, CxgCleanN * 2 + 32);
  if CxgCleanN >= Length(CxgCleanAt) then SetLength(CxgCleanAt, Length(CxgClean));
  CxgClean[CxgCleanN] := d;
  CxgCleanAt[CxgCleanN] := CxgStmtNow;
  Inc(CxgCleanN);
end;

{ destructor calls for the cleanup stack down to depth mark }
procedure CxgEmitCleanups(mark: Integer);
var i, d, ec: Integer; cnt: Int64;
begin
  for i := CxgCleanN - 1 downto mark do
  begin
    d := CxgClean[i];
    ec := CxgArrElem(CtDType[d], cnt);
    if CxgEhEnabled and (CxgEhPopLine(d) <> '') then
      CxgLine(CxgEhPopLine(d))
    else if ec >= 0 then
      CxgLine(CxgArrDtor(ec) + '((' + CxgClassPtrT(ec) + ')' + CxgLocalName(d) + ', ' + CtIntS(cnt) + ');')
    else
      CxgLine(CxgDtorCall(CtTDecl[CtUnqual(CtDType[d])], '&' + CxgLocalName(d)) + ';');
  end;
end;

{ leave a function without a value: a constructor's subobject cleanup ends,
  and a destructor still has its members and bases to destroy (`~R() { if
  (m == 1) return; ... }` left them all) }
procedure CxgReturnLine;
begin
  if CxgSubOn and CxgIsCtor(CxsFn) then CxgLine('pxx_cxx_cleanup_pop(&ehkc, 0);');
  if CxgDtorTail and CxgIsDtor(CxsFn) then
  begin
    CxgDtorGoto := True;
    CxgLine('goto cxd_tail;');
  end
  else CxgLine('return;');
end;

procedure CxgFlushTemps(mark: Integer);
var i: Integer;
begin
  for i := CxgFTN - 1 downto mark do
    CxgLine(CxgFTDtor(i) + ';');
  if CxgFTN > mark then CxgFTN := mark;
end;

{ `const T &r = f ();`, `T &&r = T (x);`: a class temporary bound to a
  local reference lives as long as the reference ([class.temporary]/6).
  It was the full-expression's temporary, destroyed at the `;`: gtest's
  StringStreamToString (`const std::string &str = ss->str ();`) read a
  freed buffer, so every --gtest_* flag longer than the short-string
  buffer went unrecognized. The object is now a hidden local of its own
  (a synthetic declaration, `<name>_lx`), built in place, destroyed with
  the block. True when it emitted the declaration. }
function CxgRefLocalExtends(d, t, i: Integer; const nm: AnsiString): Boolean;
var e, cls, rc, ld: Integer; lnm, s, p: AnsiString;
begin
  Result := False;
  if i < 0 then Exit;
  e := i;
  { the reference binding's own casts: to the reference type, to the same
    class, to a base of it }
  while (e >= 0) and (CtNKind[e] = cnkCast) and (CtNA[e] >= 0) and (CtNType[CtNA[e]] >= 0) and
        CxsIsClassT(CtUnqual(CtNonRef(CtNType[e]))) and CxsIsClassT(CtUnqual(CtNonRef(CtNType[CtNA[e]]))) do
    e := CtNA[e];
  if (e < 0) or (CtNCat[e] <> ccPrvalue) or (CtNType[e] < 0) or CtIsRef(CtNType[e]) then Exit;
  if not CxsIsClassT(CtUnqual(CtNType[e])) then Exit;
  cls := CtTDecl[CtUnqual(CtNType[e])];
  if not CxgNeedsDtor(cls, 0) then Exit;   { nothing ends its life early }
  rc := CxsClassOf(CtUnqual(CtNonRef(t)));
  if rc < 0 then Exit;
  if (rc <> cls) and not CxsDerivesFrom(cls, rc, 0) then Exit;
  { only the shapes CxgInitInto builds in place; any other keeps the old
    full-expression temporary }
  ld := CtDecl(cdkVar, -1, CtDName[d] + '_lx', CtDTok[d]);
  CtDType[ld] := CtUnqual(CtNType[e]);
  lnm := CxgLocalName(ld);
  CxgNeedType(CtDType[ld], True);
  if not CxgInitInto(e, '&' + lnm, s) then Exit;
  CxgLine(CxgDeclarator(CtDType[ld], lnm) + ';');
  CxgLine(s + ';');
  p := '&' + lnm;
  if rc <> cls then p := CxgPtrToBase(p, cls, rc);
  CxgLine(CxgDeclarator(t, nm) + ' = ' + p + ';');
  CxgPushClean(ld);
  if CxgEhEnabled then CxgEhRegister(ld);
  Result := True;
end;

{ `thread_local` / `__thread` (cdfThreadLocal): the C declarations a
  variable appended to CxgGlobals from `from` on get `__thread`, after their
  `extern ` or `static `. It was dropped, so every thread shared one object,
  and an extern reference to libstdc++'s `__once_callable` (std::call_once)
  was a non-TLS one the link refused. A line inside a declaration's
  initializer, or a `# 1` line marker, is left as it is. A dynamically
  initialized one is still initialized once, for the main thread. }
procedure CxgTlsMark(from: Integer);
var tail, ln, outs: AnsiString; p, q: Integer; atStart: Boolean;
begin
  tail := Copy(CxgGlobals, from + 1, MaxInt);
  outs := '';
  atStart := True;
  p := 1;
  while p <= Length(tail) do
  begin
    q := p;
    while (q <= Length(tail)) and (tail[q] <> #10) do Inc(q);
    ln := Copy(tail, p, q - p);
    { the destructor thunks and the per-thread atexit helper are functions
      and plain statics, not thread-locals }
    if atStart and (ln <> '') and (ln[1] <> '#') and (Copy(ln, 1, 19) <> 'static void cxsdtor') and
       (Copy(ln, 1, 16) <> 'int __pxx_atexit') and (Copy(ln, 1, 17) <> 'int __cxa_thread_') and
       (Pos('cxtl_', ln) = 0) then
    begin
      if (Copy(ln, 1, 7) = 'extern ') or (Copy(ln, 1, 7) = 'static ') then
        ln := Copy(ln, 1, 7) + '__thread ' + Copy(ln, 8, MaxInt)
      else
        ln := '__thread ' + ln;
    end;
    atStart := (ln = '') or (ln[1] = '#') or (ln[Length(ln)] = ';');
    outs := outs + ln;
    if q <= Length(tail) then outs := outs + #10;
    p := q + 1;
  end;
  CxgGlobals := Copy(CxgGlobals, 1, from) + outs;
end;

procedure CxgVarDeclBody(n: Integer);
var d, t, i, cls, ec, e, sm: Integer; nm, st, pt, s, ea, dl, ps, al: AnsiString; cnt, k: Int64; sl, part: Boolean;
begin
  d := CtNDecl[n];
  { a block-scope typedef names a type, not an object: nothing to emit (its
    uses print the type itself) }
  if CtDKind[d] = cdkTypedef then Exit;
  t := CtDType[d];
  i := CtNA[n];
  nm := CxgLocalName(d);
  CxgNeedType(t, not CtIsRef(t));
  st := '';
  if (CtDFlags[d] and cdfStatic) <> 0 then st := 'static ';
  { a block-scope thread_local is static too ([basic.stc.thread]/1) }
  if (CtDFlags[d] and cdfThreadLocal) <> 0 then st := 'static ';
  { alignas on the variable: the C stage aligns its slot }
  al := '';
  if CxbAlignReq(d) > 0 then al := '__attribute__((aligned(' + CtIntS(CxbAlignReq(d)) + '))) ';
  { static storage: the attribute alone is not (an aligned automatic
    array became a function-static behind a run-once guard, its initializer
    run on the first call only: llvm xxhash.cpp's xxh3 `alignas (16)
    uint64_t acc[8] = {...}`, which frank found) }
  sl := st <> '';
  st := st + al;
  if (CtDFlags[d] and cdfExtern) <> 0 then
  begin
    CxgLine('extern ' + CxgDeclarator(t, CxgSym(d, '')) + ';');
    Exit;
  end;
  cls := CxsClassOf(CtUnqual(t));
  { a block-scope static with no or a constant initializer and nothing to
    construct: at file scope (its name is unique). A lambda's body is a C
    function of its own and names the enclosing function's statics without
    capturing them (gcc ira-color's assign_hard_reg: `costs` was undeclared
    in the lambda) }
  ec := CxgArrElem(t, cnt);
  if sl and not CtIsRef(t) and ((cls < 0) or not (CxgNeedsCtor(cls, 0) or CxgNeedsDtor(cls, 0))) and
     ((ec < 0) or not (CxgNeedsCtor(ec, 0) or CxgNeedsDtor(ec, 0))) and ((i < 0) or CxgIsCConst(i)) then
  begin
    if i < 0 then s := ''
    else if CtNKind[i] = cnkInitList then
    begin
      s := CxgExpr(i);
      s := ' = ' + Copy(s, Pos('{', s), MaxInt);
      s := Copy(s, 1, Length(s) - 1);   { the compound literal's closing paren }
    end
    else s := ' = ' + CxgExpr(i);
    AppendString(CxgGlobals, 'static ' + al + CxgDeclarator(t, nm) + s + ';' + #10);
    Exit;
  end;
  { any other block-scope static (a constructor to run, or an initializer
    that is not constant): initialized once, on the first pass, behind a
    guard ([stmt.dcl]/4). It ran its constructor on every call: genmatch's
    `static hash_map<location_hash, int> loc_id_map;` came back empty each
    time and the line-number table took every location twice or more. }
  if sl and not CtIsRef(t) and (ec < 0) then
  begin
    { the object and its guard at file scope, so a lambda's body (a C
      function of its own) names it too (cmake's static string_view
      prop_names[] read by a captureless lambda) }
    AppendString(CxgGlobals, 'static ' + al + CxgDeclarator(t, nm) + ';' + #10 +
                 'static char ' + nm + '_cxguard;' + #10);
    { the guard is set once the object is there: a constructor that throws
      is run again on the next pass ([stmt.dcl]/4)
      bug-cxx17-a-local-static-whose-constructor-throws-is-not-tried-again }
    CxgLine('if (!' + nm + '_cxguard)');
    CxgLine('{');
    { the initializer's temporaries are destroyed inside the guard: they
      were destroyed after it, on every pass, and from the second call on
      freed what was never built (cmake's cmListCommand, a static
      std::set<..., std::function<...>> built from a braced list and a
      lambda: free(): invalid pointer) }
    sm := CxgFTN;
    if (cls >= 0) and (i >= 0) and CxgInitInto(i, '&' + nm, s) then CxgLine('  ' + s + ';')
    else if (i >= 0) and (CtNKind[i] = cnkInitList) then
      CxgLine('  __builtin_memcpy(&' + nm + ', &' + CxgExpr(i) + ', sizeof(' + nm + '));')
    else if i >= 0 then CxgLine('  ' + nm + ' = ' + CxgExpr(i) + ';')
    else if (cls >= 0) and CxgNeedsCtor(cls, 0) then CxgLine('  ' + CxgDefaultInit(cls, '&' + nm) + ';');
    CxgFlushTemps(sm);
    s := CxgStaticDtor(t, '', ps);
    if s <> '' then CxgLine('  ' + ps + '&' + nm + '; ' + s);
    CxgLine('  ' + nm + '_cxguard = 1;');
    CxgLine('}');
    Exit;
  end;
  if (d = CxgNrvo) and (d >= 0) then
  begin
    { the named return value lives in the caller's slot }
    if i < 0 then
    begin
      if CxgNeedsCtor(cls, 0) then CxgLine(CxgDefaultInit(cls, 'cxret') + ';');
    end
    else if CxgInitInto(i, 'cxret', s) then CxgLine(s + ';')
    else CxgLine('*cxret = ' + CxgExpr(i) + ';');
    { a throw before the return destroys it, as it would a local: json's
      `basic_json result; parser (...).parse (true, result); return
      result;` leaked the half-built value of every failed parse. Each
      return takes the record off unrun (CxgNrvoPop). Dropped first, as a
      declaration in a loop runs again with its record still on }
    if CxgEhEnabled and (cls >= 0) and CxgNeedsDtor(cls, 0) then
    begin
      if not CxgNrvoEh then AppendString(CxgTemps, '  pxx_cxx_cleanup ehc_cxnrvo;' + #10);
      CxgNrvoEh := True;
      CxgLine('pxx_cxx_cleanup_drop(&ehc_cxnrvo); pxx_cxx_cleanup_push(&ehc_cxnrvo, ' +
              CxgEhDtorThunk(cls, -1) + ', (void *)cxret);');
    end;
    Exit;
  end;
  if CtIsRef(t) then
  begin
    if not sl and CxgRefLocalExtends(d, t, i, nm) then Exit;
    CxgLine(CxgDeclarator(t, nm) + ' = ' + CxgExpr(i) + ';');
    Exit;
  end;
  ec := CxgArrElem(t, cnt);
  if (ec >= 0) and (CxgNeedsCtor(ec, 0) or CxgNeedsDtor(ec, 0) or ((i >= 0) and (CtNKind[i] = cnkInitList))) then
  begin
    { an array of class objects: element by element. A static one at file
      scope, constructed once behind a guard (it was rebuilt on every call,
      and a lambda's body did not see it) }
    if sl then
    begin
      AppendString(CxgGlobals, 'static ' + al + CxgDeclarator(t, nm) + ';' + #10 +
                   'static char ' + nm + '_cxguard;' + #10);
      CxgLine('if (!' + nm + '_cxguard)');
      CxgLine('{');
    end
    else CxgLine(CxgDeclarator(t, nm) + ';');
    sm := CxgFTN;
    pt := '((' + CxgClassPtrT(ec) + ')' + nm + ')';
    k := 0;
    part := False;
    if (i >= 0) and (CtNKind[i] = cnkInitList) then
    begin
      CxgLine('__builtin_memset(' + nm + ', 0, sizeof(' + nm + '));');
      { a listed element that throws destroys the ones before it }
      part := CxgEhEnabled and not sl and CxgNeedsDtor(ec, 0);
      if part then
        CxgLine('struct cxehpart ehp_' + nm + '; pxx_cxx_cleanup ehq_' + nm + '; ehp_' + nm + '.p = ' + nm +
                '; ehp_' + nm + '.b = 0; ehp_' + nm + '.i = 0; ehp_' + nm + '.m = 0; pxx_cxx_cleanup_push(&ehq_' +
                nm + ', ' + CxgArrPart(ec) + ', &ehp_' + nm + ');');
      e := CtNKid[i];
      while (e >= 0) and (k < cnt) do
      begin
        CxgLine(CxgInitElem(e, pt + ' + ' + CtIntS(k)) + ';');
        Inc(k);
        if part then CxgLine('ehp_' + nm + '.i = ' + CtIntS(k) + ';');
        e := CtNNext[e];
      end;
    end;
    if (k < cnt) and CxgNeedsCtor(ec, 0) then
      CxgLine(CxgArrCtor(ec) + '(' + pt + ', ' + CtIntS(k) + ', ' + CtIntS(cnt) + ');');
    if part then CxgLine('pxx_cxx_cleanup_pop(&ehq_' + nm + ', 0);');
    if sl then
    begin
      CxgFlushTemps(sm);
      s := CxgStaticDtor(t, '', ps);
      if s <> '' then CxgLine('  ' + ps + '&' + nm + '; ' + s);
      CxgLine('  ' + nm + '_cxguard = 1;');
      CxgLine('}');
    end;
    if not sl and CxgNeedsDtor(ec, 0) then
    begin
      CxgPushClean(d);
      if CxgEhEnabled then CxgEhRegister(d);
    end;
    Exit;
  end;
  if (cls >= 0) and (i >= 0) and CxgInitInto(i, '&' + nm, s) then
  begin
    CxgLine(st + CxgDeclarator(t, nm) + ';');
    CxgLine(s + ';');
  end
  else if i >= 0 then
  begin
    if (CtNKind[i] = cnkInitList) then
    begin
      { the compound literal's braces, its closing paren replaced by `;`.
        The line is built finished: the old way trimmed CxgBody afterwards,
        a copy of the whole function body per braced local, which on gcc's
        gimple-match functions came to GBs. CxgExpr runs once: a second
        run (kept only to find the brace) made the elements' temporaries
        again, and their destructors ran on objects never constructed
        (ninja's `Edge *edges[3] = { GetNode("out1")->in_edge(), ... }`:
        free(): invalid size) }
      dl := st + CxgDeclarator(t, nm);
      ea := CxgExpr(i);
      ea := Copy(ea, Pos('{', ea), MaxInt);
      CxgLine(dl + ' = ' + Copy(ea, 1, Length(ea) - 1) + ';');
    end
    else
      CxgLine(st + CxgDeclarator(t, nm) + ' = ' + CxgExpr(i) + ';');
  end
  else
  begin
    CxgLine(st + CxgDeclarator(t, nm) + ';');
    if (cls >= 0) and CxgNeedsCtor(cls, 0) then CxgLine(CxgDefaultInit(cls, '&' + nm) + ';');
  end;
  if (cls >= 0) and not sl and CxgNeedsDtor(cls, 0) then
  begin
    CxgPushClean(d);
    if CxgEhEnabled then CxgEhRegister(d);
  end;
end;

procedure CxgVarDecl(n: Integer);
var from: Integer;
begin
  from := Length(CxgGlobals);
  CxgTlsNow := (CtNDecl[n] >= 0) and ((CtDFlags[CtNDecl[n]] and cdfThreadLocal) <> 0);
  CxgVarDeclBody(n);
  CxgTlsNow := False;
  if (CtNDecl[n] >= 0) and ((CtDFlags[CtNDecl[n]] and cdfThreadLocal) <> 0) then CxgTlsMark(from);
end;

procedure CxgBlockInner(n: Integer; const pre: AnsiString); forward;

procedure CxgBlock(n: Integer; const pre: AnsiString);
var saveAt: Integer;
begin
  saveAt := CxgStmtNow;
  CxgStmtNow := n;
  CxgBlockInner(n, pre);
  CxgStmtNow := saveAt;
end;

procedure CxgBlockInner(n: Integer; const pre: AnsiString);
var k, mark: Integer; save: AnsiString;
begin
  mark := CxgCleanN;
  CxgLine('{');
  save := CxgIndent;
  CxgIndent := CxgIndent + '  ';
  if pre <> '' then CxgLine(pre);
  k := CtNKid[n];
  while k >= 0 do begin CxgStmt(k); k := CtNNext[k]; end;
  CxgEmitCleanups(mark);
  CxgCleanN := mark;
  CxgIndent := save;
  CxgLine('}');
end;

procedure CxgSub(n: Integer);
var save: AnsiString; mark: Integer;
begin
  if (n >= 0) and (CtNKind[n] = cnkCompound) then CxgBlock(n, '')
  else
  begin
    mark := CxgCleanN;
    CxgLine('{');
    save := CxgIndent;
    CxgIndent := CxgIndent + '  ';
    CxgStmt(n);
    CxgEmitCleanups(mark);
    CxgCleanN := mark;
    CxgIndent := save;
    CxgLine('}');
  end;
end;

function CxgCondText(n: Integer): AnsiString;
var k, mark: Integer; tmp: AnsiString;
begin
  if CtNKind[n] = cnkDeclStmt then
  begin
    CxgStmt(n);
    if CtNB[n] >= 0 then begin Result := CxgExpr(CtNB[n]); Exit; end;   { a class: converted (CxsCondExpr) }
    k := CtNKid[n];
    while (k >= 0) and (CtNNext[k] >= 0) do k := CtNNext[k];
    Result := CxgLocalName(CtNDecl[k]);
    { a reference (`if (T *&r = map.get_or_insert (k))`) is a pointer in
      C: the condition is the object it names, not its address, which is
      never null. gcc's deduction_guides_for took a fresh cache slot as
      filled and read through its null pointer; cc1plus crashed on class
      template argument deduction }
    if (CtDType[CtNDecl[k]] >= 0) and CtIsRef(CtDType[CtNDecl[k]]) then Result := '(*' + Result + ')';
    Exit;
  end;
  { the condition is a full-expression: its temporaries die before the
    branch runs. Left on the list, a branch that returned skipped their
    destructors (gcc tree_nonzero_bits: if (wi::bit_and (a, b) == 0)
    return ...; leaked a wide_int) }
  mark := CxgFTN;
  Result := CxgExpr(n);
  if CxgFTN > mark then
  begin
    tmp := CxgNewTemp(CtTBuiltin[ctbBool]);
    CxgLine(tmp + ' = (' + Result + ') != 0;');
    CxgFlushTemps(mark);
    Result := tmp;
  end;
end;

{ does expression n make class temporaries (a call or construct of a class) }
function CxgHasObjTemps(n: Integer): Boolean;
var k: Integer;
begin
  Result := False;
  if n < 0 then Exit;
  if ((CtNKind[n] = cnkCall) or (CtNKind[n] = cnkConstruct)) and CxsIsClassT(CtUnqual(CtNType[n])) then
  begin
    Result := True;
    Exit;
  end;
  if CxgHasObjTemps(CtNA[n]) or CxgHasObjTemps(CtNB[n]) or CxgHasObjTemps(CtNC[n]) then begin Result := True; Exit; end;
  k := CtNKid[n];
  while k >= 0 do
  begin
    if CxgHasObjTemps(k) then begin Result := True; Exit; end;
    k := CtNNext[k];
  end;
end;

{ `__asm__ [volatile] ("tmpl" : "=a" (x), .. : "0" (y), .. : "memory")` with
  the operands as C expressions (the parser's CtNIVal 1 form) }
procedure CxgAsmStmt(n: Integer);
var k, sec, s2: Integer; s, ops: AnsiString; first: Boolean;
begin
  s := '__asm__ ';
  if CtNC[n] = 1 then s := s + '__volatile__ ';
  s := s + '(' + CtNStr[n];
  { the highest section used decides how many colons are written }
  sec := 0;
  k := CtNKid[n];
  while k >= 0 do begin if CtNIVal[k] > sec then sec := CtNIVal[k]; k := CtNNext[k]; end;
  for s2 := 1 to sec do
  begin
    ops := '';
    first := True;
    k := CtNKid[n];
    while k >= 0 do
    begin
      if CtNIVal[k] = s2 then
      begin
        if not first then ops := ops + ', ';
        first := False;
        if s2 = 3 then ops := ops + CtNStr[k]
        else ops := ops + CtNStr[k] + ' (' + CxgExpr(CtNA[k]) + ')';
      end;
      k := CtNNext[k];
    end;
    s := s + ' : ' + ops;
  end;
  CxgLine(s + ');');
end;

{ the labeled statement named name inside statement s, or -1 }
function CxgFindLabel(s: Integer; const name: AnsiString; depth: Integer): Integer;
var k: Integer;
begin
  Result := -1;
  if (s < 0) or (depth > 400) then Exit;
  if (CtNKind[s] = cnkLabeled) and (CtNStr[s] = name) then begin Result := s; Exit; end;
  if CtNKind[s] = cnkLambda then Exit;   { another function }
  k := CtNKid[s];
  while (k >= 0) and (Result < 0) do begin Result := CxgFindLabel(k, name, depth + 1); k := CtNNext[k]; end;
  if Result < 0 then Result := CxgFindLabel(CtNA[s], name, depth + 1);
  if Result < 0 then Result := CxgFindLabel(CtNB[s], name, depth + 1);
  if Result < 0 then Result := CxgFindLabel(CtNC[s], name, depth + 1);
end;

{ how many cleanup entries stay alive at label name ([stmt.jump]/2: a jump
  out of a scope destroys its objects; one back over a declaration destroys
  that object too). Entry i stays if its statement contains the label and
  it was declared before the label; the stack nests, so the first such
  entry from the top keeps everything below it. gcc cp/tree.cc's
  cp_walk_subtrees: `{ cp_unevaluated u; WALK_SUBTREE (x); ... }` with
  WALK_SUBTREE's `goto out` left cp_unevaluated_operand raised }
function CxgGotoKeep(const name: AnsiString): Integer;
var i, lab: Integer;
begin
  Result := 0;
  for i := CxgCleanN - 1 downto 0 do
  begin
    lab := -1;
    if (i < Length(CxgCleanAt)) and (CxgCleanAt[i] >= 0) then lab := CxgFindLabel(CxgCleanAt[i], name, 0);
    if (lab >= 0) and (CtNTok[lab] > CtDTok[CxgClean[i]]) then
    begin
      Result := i + 1;
      Exit;
    end;
  end;
end;

procedure CxgStmt(n: Integer);
var ftm, saveAt, i: Integer;
begin
  if n < 0 then Exit;
  ftm := CxgFTN;
  saveAt := CxgStmtNow;
  if CtNKind[n] in [cnkFor, cnkWhile, cnkDo, cnkSwitch, cnkIf] then CxgStmtNow := n;
  CxgStmtInner(n);
  CxgStmtNow := saveAt;
  { temporaries of a condition or a loop header: not destroyed (yet).
    An unwind record pushed for one leaves the chain here, or it would
    outlive the frame (CxgFTPush) }
  for i := CxgFTN - 1 downto ftm do
    if CxgFTE[i] <> '' then CxgLine('pxx_cxx_cleanup_drop(&' + CxgFTE[i] + ');');
  if CxgFTN > ftm then CxgFTN := ftm;
end;

procedure CxgStmtInner(n: Integer);
var hi: AnsiString; k, saveLoop, saveId, mark, rt, c, mk, saveCMark: Integer; save, s, r, leave, saveBody, extra, save2, saveCont: AnsiString;
begin
  if n < 0 then Exit;
  case CtNKind[n] of
    cnkCompound: CxgBlock(n, '');
    cnkExprStmt:
      begin
        mark := CxgFTN;
        if CtNA[n] < 0 then CxgLine(';')
        else if CxgIsSretCall(CtNA[n]) then
        begin
          { a discarded class result: a temporary, destroyed here }
          s := CxgObjTemp(CtNType[CxgStripSame(CtNA[n])]);
          CxgLine(CxgCallInto(CtNA[n], '&' + s) + ';');
        end
        else CxgLine(CxgExpr(CtNA[n]) + ';');
        CxgFlushTemps(mark);
      end;
    cnkDeclStmt:
      begin
        k := CtNKid[n];
        while k >= 0 do
        begin
          mark := CxgFTN;
          if CtNKind[k] = cnkVarDecl then CxgVarDecl(k);
          CxgFlushTemps(mark);
          k := CtNNext[k];
        end;
      end;
    cnkVarDecl:
      begin
        mark := CxgFTN;
        CxgVarDecl(n);
        CxgFlushTemps(mark);
      end;
    cnkIf:
      begin
        mark := CxgCleanN;
        CxgLine('{');
        save := CxgIndent;
        CxgIndent := CxgIndent + '  ';
        k := CtNKid[n];
        while k >= 0 do begin CxgStmt(k); k := CtNNext[k]; end;
        CxgLine('if (' + CxgCondText(CtNA[n]) + ')');
        CxgSub(CtNB[n]);
        { an `else if` chain stays flat: each nested if was its own block in
          an else block, two brace levels per link, and gcc's generated
          insn-latencytab.cc (chains of hundreds) overflowed the C stage's
          stack. A link flattens when its condition needs no lines and no
          cleanups of its own; otherwise it is a block as before. }
        c := CtNC[n];
        while (c >= 0) and (CtNKind[c] = cnkIf) and (CtNKid[c] < 0) and
              (CtNKind[CtNA[c]] <> cnkDeclStmt) do
        begin
          saveBody := CxgBody;
          CxgBody := '';
          mk := CxgCleanN;
          s := CxgCondText(CtNA[c]);
          extra := CxgBody;
          CxgBody := saveBody;
          if (extra = '') and (CxgCleanN = mk) then
          begin
            CxgLine('else if (' + s + ')');
            CxgSub(CtNB[c]);
            c := CtNC[c];
          end
          else
          begin
            CxgLine('else');
            CxgLine('{');
            save2 := CxgIndent;
            CxgIndent := CxgIndent + '  ';
            AppendString(CxgBody, extra);
            CxgLine('if (' + s + ')');
            CxgSub(CtNB[c]);
            if CtNC[c] >= 0 then
            begin
              CxgLine('else');
              CxgSub(CtNC[c]);
            end;
            CxgEmitCleanups(mk);
            CxgCleanN := mk;
            CxgIndent := save2;
            CxgLine('}');
            c := -1;
          end;
        end;
        if c >= 0 then
        begin
          CxgLine('else');
          CxgSub(c);
        end;
        CxgEmitCleanups(mark);
        CxgCleanN := mark;
        CxgIndent := save;
        CxgLine('}');
      end;
    cnkWhile:
      begin
        saveCont := CxgContLabel; saveCMark := CxgContMark; CxgContLabel := '';
        saveLoop := CxgLoopMark;
        saveId := CxgLoopId;
        Inc(CxgLoopIdN);
        CxgLoopId := CxgLoopIdN;
        CxgLoopMark := CxgCleanN;
        if CtNKind[CtNA[n]] = cnkDeclStmt then
        begin
          CxgLine('for (;;) {');
          save := CxgIndent;
          CxgIndent := CxgIndent + '  ';
          CxgLoopMark := CxgCleanN;
          s := CxgCondText(CtNA[n]);
          { a class-typed condition variable is destroyed on the way out too }
          CxgLine('if (!(' + s + ')) {');
          CxgIndent := CxgIndent + '  ';
          CxgEmitCleanups(CxgLoopMark);
          CxgLine('break;');
          CxgIndent := Copy(CxgIndent, 3, Length(CxgIndent));
          CxgLine('}');
          CxgSub(CtNB[n]);
          CxgEmitCleanups(CxgLoopMark);
          CxgCleanN := CxgLoopMark;
          CxgIndent := save;
          CxgLine('}');
        end
        else if CxgHasObjTemps(CtNA[n]) then
        begin
          { the condition is a full-expression: its temporaries die each
            round before the body. In a C while header they were never
            destroyed (a leak per iteration) }
          CxgLine('for (;;) {');
          save := CxgIndent;
          CxgIndent := CxgIndent + '  ';
          s := CxgCondText(CtNA[n]);
          CxgLine('if (!(' + s + ')) break;');
          CxgSub(CtNB[n]);
          CxgIndent := save;
          CxgLine('}');
        end
        else
        begin
          CxgLine('while (' + CxgExpr(CtNA[n]) + ')');
          CxgSub(CtNB[n]);
        end;
        CxgLoopMark := saveLoop;
        CxgLoopId := saveId;
        CxgContLabel := saveCont; CxgContMark := saveCMark;
      end;
    cnkDo:
      begin
        saveCont := CxgContLabel; saveCMark := CxgContMark; CxgContLabel := '';
        saveLoop := CxgLoopMark;
        saveId := CxgLoopId;
        Inc(CxgLoopIdN);
        CxgLoopId := CxgLoopIdN;
        CxgLoopMark := CxgCleanN;
        if CxgHasObjTemps(CtNA[n]) then
        begin
          { the condition's temporaries die after it is evaluated; continue
            goes to the condition, not to the top }
          CxgLine('for (;;) {');
          save := CxgIndent;
          CxgIndent := CxgIndent + '  ';
          CxgContLabel := 'cxcont' + CtIntS(CxgLoopId);
          CxgContMark := CxgCleanN;
          CxgSub(CtNB[n]);
          CxgLine(CxgContLabel + ':;');
          CxgContLabel := '';
          s := CxgCondText(CtNA[n]);
          CxgLine('if (!(' + s + ')) break;');
          CxgIndent := save;
          CxgLine('}');
        end
        else
        begin
          CxgLine('do');
          CxgSub(CtNB[n]);
          CxgLine('while (' + CxgExpr(CtNA[n]) + ');');
        end;
        CxgLoopMark := saveLoop;
        CxgLoopId := saveId;
        CxgContLabel := saveCont; CxgContMark := saveCMark;
      end;
    cnkFor:
      begin
        mark := CxgCleanN;
        CxgLine('{');
        save := CxgIndent;
        CxgIndent := CxgIndent + '  ';
        k := CtNKid[n];
        while k >= 0 do begin CxgStmt(k); k := CtNNext[k]; end;
        saveCont := CxgContLabel; saveCMark := CxgContMark; CxgContLabel := '';
        saveLoop := CxgLoopMark;
        saveId := CxgLoopId;
        Inc(CxgLoopIdN);
        CxgLoopId := CxgLoopIdN;
        CxgLoopMark := CxgCleanN;
        r := '';
        if (CtNA[n] >= 0) and (CtNKind[CtNA[n]] = cnkDeclStmt) then
        begin
          { a declaration as the condition, declared afresh each round, as
            the while loop's (gcc cp/module.cc's trees_in::tree_list:
            `for (tree *chain = &res; tree value = tree_node (); chain =
            &TREE_CHAIN (*chain))`) }
          { the step is in the condition variable's scope ([stmt.for]: `{
            init; while (cond) { body; step; } }`; module.cc's next loop
            steps with `probe = linemap_lookup (line_table, from)`, from
            its condition): it runs in the body, after a label that
            `continue` goes to }
          CxgLine('for (;;) {');
          save2 := CxgIndent;
          CxgIndent := CxgIndent + '  ';
          CxgLoopMark := CxgCleanN;
          s := CxgCondText(CtNA[n]);
          { a class-typed condition variable is destroyed on the way out too }
          CxgLine('if (!(' + s + ')) {');
          CxgIndent := CxgIndent + '  ';
          CxgEmitCleanups(CxgLoopMark);
          CxgLine('break;');
          CxgIndent := Copy(CxgIndent, 3, Length(CxgIndent));
          CxgLine('}');
          CxgContLabel := 'cxcont' + CtIntS(CxgLoopId);
          CxgContMark := CxgCleanN;
          CxgSub(CtNB[n]);
          CxgLine(CxgContLabel + ':;');
          CxgContLabel := '';
          if CtNC[n] >= 0 then
          begin
            mk := CxgFTN;
            CxgLine(CxgExpr(CtNC[n]) + ';');
            CxgFlushTemps(mk);
          end;
          CxgEmitCleanups(CxgLoopMark);
          CxgCleanN := CxgLoopMark;
          CxgIndent := save2;
          CxgLine('}');
        end
        else if CxgHasObjTemps(CtNA[n]) or CxgHasObjTemps(CtNC[n]) then
        begin
          { the condition and the step are full-expressions: their
            temporaries die each round. In a C for header they were never
            destroyed }
          CxgLine('for (;;) {');
          save2 := CxgIndent;
          CxgIndent := CxgIndent + '  ';
          if CtNA[n] >= 0 then
          begin
            s := CxgCondText(CtNA[n]);
            CxgLine('if (!(' + s + ')) break;');
          end;
          CxgContLabel := 'cxcont' + CtIntS(CxgLoopId);
          CxgContMark := CxgCleanN;
          CxgSub(CtNB[n]);
          CxgLine(CxgContLabel + ':;');
          CxgContLabel := '';
          if CtNC[n] >= 0 then
          begin
            mk := CxgFTN;
            CxgLine(CxgExpr(CtNC[n]) + ';');
            CxgFlushTemps(mk);
          end;
          CxgIndent := save2;
          CxgLine('}');
        end
        else
        begin
          s := '';
          if CtNA[n] >= 0 then s := CxgExpr(CtNA[n]);
          if CtNC[n] >= 0 then r := CxgExpr(CtNC[n]);
          CxgLine('for (; ' + s + '; ' + r + ')');
          CxgSub(CtNB[n]);
        end;
        CxgLoopMark := saveLoop;
        CxgLoopId := saveId;
        CxgContLabel := saveCont; CxgContMark := saveCMark;
        CxgEmitCleanups(mark);
        CxgCleanN := mark;
        CxgIndent := save;
        CxgLine('}');
      end;
    cnkSwitch:
      begin
        mark := CxgCleanN;
        CxgLine('{');
        save := CxgIndent;
        CxgIndent := CxgIndent + '  ';
        k := CtNKid[n];
        while k >= 0 do begin CxgStmt(k); k := CtNNext[k]; end;
        saveLoop := CxgLoopMark;
        saveId := CxgLoopId;
        Inc(CxgLoopIdN);
        CxgLoopId := CxgLoopIdN;
        CxgLoopMark := CxgCleanN;
        { the condition's temporaries die before the cases run }
        mk := CxgFTN;
        s := CxgExpr(CtNA[n]);
        if CxgFTN > mk then
        begin
          extra := CxgNewTemp(CtUnqual(CtNonRef(CtNType[CtNA[n]])));
          CxgLine(extra + ' = ' + s + ';');
          CxgFlushTemps(mk);
          s := extra;
        end;
        CxgLine('switch (' + s + ')');
        CxgSub(CtNB[n]);
        CxgLoopMark := saveLoop;
        CxgLoopId := saveId;
        CxgEmitCleanups(mark);
        CxgCleanN := mark;
        CxgIndent := save;
        CxgLine('}');
      end;
    cnkCase:
      begin
        if not CxgConstValue(CtNA[n], s) then s := CxgExpr(CtNA[n]);
        { a GNU range `case 1 ... 5:`; its end was dropped }
        if CtNC[n] >= 0 then begin
          if not CxgConstValue(CtNC[n], hi) then hi := CxgExpr(CtNC[n]);
          s := s + ' ... ' + hi;
        end;
        CxgLine('case ' + s + ':');
        CxgStmt(CtNB[n]);
      end;
    cnkDefault:
      begin
        CxgLine('default:');
        CxgStmt(CtNB[n]);
      end;
    cnkBreak:
      begin
        if CxgLoopMark >= 0 then
        begin
          if CxgEhEnabled and (CxgEhLeaveTo(CxgLoopMark) <> '') then CxgLine(CxgEhLeaveTo(CxgLoopMark));
          CxgEmitCleanups(CxgLoopMark);
        end;
        CxgLine('break;');
      end;
    cnkContinue:
      if CxgContLabel <> '' then
      begin
        if CxgEhEnabled and (CxgEhLeaveTo(CxgContMark) <> '') then CxgLine(CxgEhLeaveTo(CxgContMark));
        CxgEmitCleanups(CxgContMark);
        CxgLine('goto ' + CxgContLabel + ';');
      end
      else
      begin
        if CxgLoopMark >= 0 then
        begin
          if CxgEhEnabled and (CxgEhLeaveTo(CxgLoopMark) <> '') then CxgLine(CxgEhLeaveTo(CxgLoopMark));
          CxgEmitCleanups(CxgLoopMark);
        end;
        CxgLine('continue;');
      end;
    cnkReturn:
      begin
        leave := '';
        if CxgEhEnabled then leave := CxgEhLeaveTo(-1);
        if CxgSret and (CtNA[n] >= 0) then
        begin
          { into the caller's slot; nothing to do for the named return value }
          mark := CxgFTN;
          k := CxgStripSame(CtNA[n]);
          if CxgNrvo < 0 then   { with NRVO, every return names the slot's own object }
          begin
            if CxgInitInto(CtNA[n], 'cxret', s) then CxgLine(s + ';')
            else CxgLine('*cxret = ' + CxgExpr(CtNA[n]) + ';');
          end;
          CxgFlushTemps(mark);
          if leave <> '' then CxgLine(leave);
          CxgEmitCleanups(0);
          if CxgNrvoEh then CxgLine('pxx_cxx_cleanup_drop(&ehc_cxnrvo);');
          CxgLine('return;');
        end
        else if (CtNA[n] < 0) then
        begin
          if leave <> '' then CxgLine(leave);
          CxgEmitCleanups(0);
          CxgReturnLine;
        end
        else
        begin
          rt := CtTSub[CtDType[CxsFn]];
          if CxsIsVoid(rt) then
          begin
            CxgLine(CxgExpr(CtNA[n]) + ';');
            if leave <> '' then CxgLine(leave);
            CxgEmitCleanups(0);
            CxgReturnLine;
          end
          else if (CxgCleanN = 0) and (leave = '') and (CxgFTN = 0) and not CxgHasObjTemps(CtNA[n]) then
            CxgLine('return ' + CxgExpr(CtNA[n]) + ';')
          else
          begin
            CxgLine('{');
            save := CxgIndent;
            CxgIndent := CxgIndent + '  ';
            CxgNeedType(rt, not CtIsRef(rt));
            mark := CxgFTN;
            CxgLine(CxgDeclarator(CtUnqual(rt), 'r') + ' = ' + CxgExpr(CtNA[n]) + ';');
            CxgFlushTemps(mark);
            if leave <> '' then CxgLine(leave);
            CxgEmitCleanups(0);
            CxgLine('return r;');
            CxgIndent := save;
            CxgLine('}');
          end;
        end;
      end;
    { labels are function-scoped in C as in C++: by name (the parser does
      not bind them, and a template body's clone would need them rebound) }
    cnkGoto:
      if CtNA[n] >= 0 then CxgLine('goto *(' + CxgExpr(CtNA[n]) + ');')
      else
      begin
        mk := CxgGotoKeep(CtNStr[n]);
        if mk < CxgCleanN then
        begin
          if CxgEhEnabled and (CxgEhLeaveTo(mk) <> '') then CxgLine(CxgEhLeaveTo(mk));
          CxgEmitCleanups(mk);
        end;
        CxgLine('goto cxl_' + CtNStr[n] + ';');
      end;
    cnkTry: CxgEhTry(n);
    cnkLabeled:
      begin
        CxgLine('cxl_' + CtNStr[n] + ':;');
        CxgStmt(CtNB[n]);
      end;
    cnkStaticAssert: ;
    cnkAsm:
      if CtNIVal[n] = 1 then CxgAsmStmt(n)
      else CxgLine('__asm__(' + CxgStrLit(CtNStr[n]) + ');');
  else
    CxsError(n, 'the C emitter has no rule for statement kind ' + CtIntS(CtNKind[n]));
  end;
end;

{ ---------------------------------------------------------------- vtables }

var
  CxgTiSeen, CxgVtSeen: AnsiString;   { ';sym;' lists }

procedure CxgStdExtern(const decl, key: AnsiString);
begin
  if CxgProtoSeen(key) then Exit;
  AppendString(CxgProtos, '# 1 "stdc++.h"' + #10 + decl + #10 + '# 1 "' + CxFiles[0] + '"' + #10);
end;

{ the class among cls and its bases whose typeinfo symbol is sym }
function CxgTiClass(cls: Integer; const sym: AnsiString; depth: Integer): Integer;
var bl, i, r: Integer;
begin
  Result := -1;
  if depth > CXX_CLASS_DEPTH then Exit;
  if CxbTypeinfoSymbol(CtTyClass(cls)) = sym then begin Result := cls; Exit; end;
  bl := CtDBases[cls];
  for i := 0 to CtListLen(bl) - 1 do
  begin
    r := CxgTiClass(CtTDecl[CtUnqual(CtBType[CtListAt(bl, i)])], sym, depth + 1);
    if r >= 0 then begin Result := r; Exit; end;
  end;
end;

{ the Itanium key function rule: a polymorphic class's vtable and
  type_info live with its key function, the first virtual function that is
  neither pure nor inline. When that function has no body here, they are
  another unit's (libstdc++'s for std::exception and family) }
function CxgVtExternal(cls: Integer): Boolean;
var d: Integer;
begin
  Result := False;
  if (cls < 0) or (CtDInner[cls] < 0) or not CxbHasVptr(cls) then Exit;
  { an implicit instance of a class template has no home unit: its vtable
    and type_info have vague linkage, emitted wherever used (Itanium 5.2.3).
    A key function defined out of class (std::__numpunct_cache's dtor in
    locale_facets.tcc) does not make them another unit's: libstdc++.so
    exports neither, and <iostream> needed them. Where a library does export
    them, the local copy compares equal by name. }
  { ... unless `extern template class` names it: the unit with the
    explicit instantiation (libstdc++.so) has them }
  if (CtDFlags[cls] and cdfExternInst) <> 0 then begin Result := True; Exit; end;
  if (CtDFlags[cls] and cdfInstantiated) <> 0 then Exit;
  d := CtSFirst[CtDInner[cls]];
  while d >= 0 do
  begin
    if (CtDKind[d] = cdkFunc) and CxbIsVirtual(cls, d) and
       ((CtDFlags[d] and (cdfPure or cdfInline or cdfDeleted or cdfDefaulted)) = 0) and
       not CxgDefinedInClass(d) then
    begin
      Result := CtDBody[d] < 0;
      Exit;
    end;
    d := CtDNextInScope[d];
  end;
end;

{ cls's vtable and type_info are this unit's to export: its key function
  (the first virtual neither pure nor inline) is defined here, and cls is
  not in an anonymous namespace or a function. Emitted static they were
  never found by the other units, whose CxgVtExternal names them (gcc's
  opt_pass, irange: ~1000 undefined references in cc1). Classes without a
  key function and template instances keep a local copy per unit (vague
  linkage). }
{ cls's key function: the first virtual neither pure nor inline, or -1 }
function CxgKeyFunction(cls: Integer): Integer;
var d: Integer;
begin
  Result := -1;
  if (cls < 0) or (CtDInner[cls] < 0) then Exit;
  d := CtSFirst[CtDInner[cls]];
  while d >= 0 do
  begin
    if (CtDKind[d] = cdkFunc) and CxbIsVirtual(cls, d) and
       ((CtDFlags[d] and (cdfPure or cdfInline or cdfDeleted or cdfDefaulted)) = 0) and
       not CxgDefinedInClass(d) then
    begin
      Result := d;
      Exit;
    end;
    d := CtDNextInScope[d];
  end;
end;

{ cls's would-be key function when it is defined `inline` out of class
  (`virtual void printLeft (const Node &);` in the class,
  `inline void OutputBuffer::printLeft (...) {...}` later): a unit that
  sees only the class takes it for the key function and names the vtable
  and the function as another unit's, so the units that see the inline
  definition must export them, weak (g++: comdat). Kept static,
  llvm DemangleTests had undefined references to OutputBuffer's vtable,
  printLeft and printRight. -1 when there is none or it does not apply }
function CxgWeakKey(cls: Integer): Integer;
var d, s: Integer;
begin
  Result := -1;
  if (cls < 0) or (CtDInner[cls] < 0) or not CxbHasVptr(cls) then Exit;
  if (CtDFlags[cls] and (cdfInstantiated or cdfExternInst or cdfExplicitInst)) <> 0 then Exit;
  s := CtDScope[cls];
  while s >= 0 do begin
    if (CtSOwner[s] >= 0) and (CtDKind[CtSOwner[s]] = cdkNamespace) and
       ((CtDFlags[CtSOwner[s]] and cdfAnonymous) <> 0) then Exit;
    if (CtSKind[s] = cskFunc) or (CtSKind[s] = cskBlock) then Exit;
    s := CtSParent[s];
  end;
  d := CtSFirst[CtDInner[cls]];
  while d >= 0 do
  begin
    if (CtDKind[d] = cdkFunc) and CxbIsVirtual(cls, d) and
       ((CtDFlags[d] and (cdfPure or cdfDeleted or cdfDefaulted)) = 0) and
       not CxgDefinedInClass(d) then
    begin
      if ((CtDFlags[d] and cdfInline) <> 0) and (CtDBody[d] >= 0) then Result := d;
      Exit;
    end;
    d := CtDNextInScope[d];
  end;
end;

function CxgVtHome(cls: Integer): Boolean;
var d, s: Integer;
begin
  Result := False;
  if (cls < 0) or (CtDInner[cls] < 0) or not CxbHasVptr(cls) then Exit;
  if (CtDFlags[cls] and cdfExternInst) <> 0 then Exit;
  { an explicit instantiation definition (`template class opt<bool>;` in
    llvm CommandLine.cpp): the home of the instance's vtable and type_info,
    which every unit seeing `extern template class opt<bool>;` names
    (CxgVtExternal). Kept local, ADTTests/SupportTests had ~100 undefined
    vtables for llvm::cl::opt<bool/int/std::string> }
  if ((CtDFlags[cls] and cdfExplicitInst) <> 0) and ((CtDFlags[cls] and cdfInstantiated) <> 0) then
  begin
    s := CtDScope[cls];
    while s >= 0 do begin
      if (CtSOwner[s] >= 0) and (CtDKind[CtSOwner[s]] = cdkNamespace) and (CtDName[CtSOwner[s]] = '') then Exit;
      if (CtSKind[s] = cskFunc) or (CtSKind[s] = cskBlock) then Exit;
      s := CtSParent[s];
    end;
    Result := True;
    Exit;
  end;
  if (CtDFlags[cls] and cdfInstantiated) <> 0 then Exit;
  s := CtDScope[cls];
  while s >= 0 do begin
    if (CtSOwner[s] >= 0) and (CtDKind[CtSOwner[s]] = cdkNamespace) and (CtDName[CtSOwner[s]] = '') then Exit;
    if (CtSKind[s] = cskFunc) or (CtSKind[s] = cskBlock) then Exit;
    s := CtSParent[s];
  end;
  d := CtSFirst[CtDInner[cls]];
  while d >= 0 do
  begin
    if (CtDKind[d] = cdkFunc) and CxbIsVirtual(cls, d) and
       ((CtDFlags[d] and (cdfPure or cdfInline or cdfDeleted or cdfDefaulted)) = 0) and
       not CxgDefinedInClass(d) then
    begin
      Result := CtDBody[d] >= 0;
      Exit;
    end;
    d := CtDNextInScope[d];
  end;
end;

{ 'static ', '' or weak: the storage of cls's vtable, VTT and type_info }
function CxgVtStorage(cls: Integer): AnsiString;
begin
  if CxgVtHome(cls) then Result := ''
  else if CxgWeakKey(cls) >= 0 then Result := '__attribute__((weak)) '
  else Result := 'static ';
end;

{ the Itanium type_info object of class cls (after those of its bases) }
function CxgTypeinfo(cls: Integer): AnsiString;
var sym, nm, body, st: AnsiString; bl, i, n, b, bc: Integer; virt: Boolean; flags: Int64;
begin
  CxbLayout(cls);
  sym := CxbTypeinfoSymbol(CtTyClass(cls));
  Result := sym;
  if Pos(';' + sym + ';', CxgTiSeen) > 0 then Exit;
  AppendString(CxgTiSeen, ';' + sym + ';');
  if CxgVtExternal(cls) then
  begin
    CxgStdExtern('extern char ' + sym + '[];', sym);
    Exit;
  end;
  bl := CtDBases[cls];
  n := CtListLen(bl);
  for i := 0 to n - 1 do CxgTypeinfo(CtTDecl[CtUnqual(CtBType[CtListAt(bl, i)])]);
  nm := '_ZTS' + Copy(sym, 5, MaxInt);
  st := CxgVtStorage(cls);
  AppendString(CxgGlobals, st + 'char ' + nm + '[] = ' + CxgStrLit(Copy(sym, 5, MaxInt)) + ';' + #10);
  virt := False;
  for i := 0 to n - 1 do if CtBVirtual[CtListAt(bl, i)] then virt := True;
  if n = 0 then
  begin
    CxgStdExtern('extern void *_ZTVN10__cxxabiv117__class_type_infoE[];', 'ti-class');
    AppendString(CxgGlobals, st + 'struct { void *vp; char *name; } ' + sym +
      ' = { &_ZTVN10__cxxabiv117__class_type_infoE[2], ' + nm + ' };' + #10);
  end
  else if (n = 1) and not virt and (CtBAccess[CtListAt(bl, 0)] = ctaPublic) and
          (CtBOffset[CtListAt(bl, 0)] = 0) then
  begin
    CxgStdExtern('extern void *_ZTVN10__cxxabiv120__si_class_type_infoE[];', 'ti-si');
    AppendString(CxgGlobals, st + 'struct { void *vp; char *name; void *base; } ' + sym +
      ' = { &_ZTVN10__cxxabiv120__si_class_type_infoE[2], ' + nm + ', &' +
      CxbTypeinfoSymbol(CtTyClass(CtTDecl[CtUnqual(CtBType[CtListAt(bl, 0)])])) + ' };' + #10);
  end
  else
  begin
    CxgStdExtern('extern void *_ZTVN10__cxxabiv121__vmi_class_type_infoE[];', 'ti-vmi');
    body := '';
    for i := 0 to n - 1 do
    begin
      b := CtListAt(bl, i);
      bc := CtTDecl[CtUnqual(CtBType[b])];
      flags := Int64(CtBOffset[b]) shl 8;
      if CtBVirtual[b] then flags := ((Int64(CxbVBaseSlot(cls, bc)) * 8) shl 8) or 1;
      if CtBAccess[b] = ctaPublic then flags := flags or 2;
      if body <> '' then body := body + ', ';
      body := body + '{ &' + CxbTypeinfoSymbol(CtTyClass(bc)) + ', ' + CtIntS(flags) + 'L }';
    end;
    AppendString(CxgGlobals, st + 'struct { void *vp; char *name; unsigned int flags; unsigned int n; ' +
      'struct { void *ti; long of; } b[' + CtIntS(n) + ']; } ' + sym +
      ' = { &_ZTVN10__cxxabiv121__vmi_class_type_infoE[2], ' + nm + ', 0, ' + CtIntS(n) + ', { ' + body + ' } };' + #10);
  end;
end;

{ the member function of cls or a base whose symbol (in some flavour) is sym }
function CxgFindFn(cls: Integer; const sym: AnsiString; var variant: AnsiString; depth: Integer): Integer;
var d, bl, i, r: Integer;
begin
  Result := -1;
  if (cls < 0) or (depth > CXX_CLASS_DEPTH) then Exit;
  if CtDInner[cls] >= 0 then
  begin
    d := CtSFirst[CtDInner[cls]];
    while d >= 0 do
    begin
      if CtDKind[d] = cdkFunc then
      begin
        if CxgIsDtor(d) then
        begin
          if CxgFnName(d, '1') = sym then begin variant := '1'; Result := d; Exit; end;
          if CxgFnName(d, '0') = sym then begin variant := '0'; Result := d; Exit; end;
          if CxgFnName(d, '2') = sym then begin variant := '2'; Result := d; Exit; end;
        end
        else if CxgFnName(d, '') = sym then begin variant := ''; Result := d; Exit; end;
      end;
      d := CtDNextInScope[d];
    end;
  end;
  bl := CtDBases[cls];
  for i := 0 to CtListLen(bl) - 1 do
  begin
    r := CxgFindFn(CtTDecl[CtUnqual(CtBType[CtListAt(bl, i)])], sym, variant, depth + 1);
    if r >= 0 then begin Result := r; Exit; end;
  end;
end;

{ the symbol prefix of class cls's members: _ZN<qualified name> without E }
function CxgMemberPrefix(cls: Integer): AnsiString;
var mt: AnsiString;
begin
  CxaSubReset;
  mt := CxaMType(CxbType(CtTyClass(cls)));
  CxaSubReset;
  if (Length(mt) > 0) and (mt[1] = 'N') then Result := '_Z' + Copy(mt, 1, Length(mt) - 1)
  else Result := '_ZN' + mt;
end;

{ an implicit destructor named by a vtable: which class, which flavour }
function CxgImplDtorClass(cls: Integer; const sym: AnsiString; var variant: AnsiString; depth: Integer): Integer;
var bl, i, r: Integer; pre: AnsiString;
begin
  Result := -1;
  if (cls < 0) or (depth > CXX_CLASS_DEPTH) then Exit;
  pre := CxgMemberPrefix(cls);
  for i := 0 to 2 do
  begin
    { the ABI's own spelling as well, which the vtable used: a local
      class's members are _ZZ<function>EN<class>..., which the '_ZN' +
      class prefix does not spell (gcc analyzer/program-state.cc's
      my_path_context, whose implicit virtual dtor was never emitted) }
    CxaSubReset;
    if (sym = pre + 'D' + CtIntS(i) + 'Ev') or
       (sym = CxaMangleFunc(CxaName(CxbDeclName(cls), cxnRaw, 'D' + CtIntS(i)), CxaList(0), -1, 0, 0, False)) then
    begin
      CxaSubReset;
      variant := CtIntS(i);
      Result := cls;
      Exit;
    end;
  end;
  CxaSubReset;
  bl := CtDBases[cls];
  for i := 0 to CtListLen(bl) - 1 do
  begin
    r := CxgImplDtorClass(CtTDecl[CtUnqual(CtBType[CtListAt(bl, i)])], sym, variant, depth + 1);
    if r >= 0 then begin Result := r; Exit; end;
  end;
end;

{ the class destructor d belongs to (cls when it cannot tell) }
function CxgDtorOwner(d, cls: Integer): Integer;
begin
  Result := cls;
  if (d >= 0) and (CtDScope[d] >= 0) and (CtSKind[CtDScope[d]] = cskClass) and (CtSOwner[CtDScope[d]] >= 0) then
    Result := CtSOwner[CtDScope[d]];
end;

{ make the function a vtable names exist: a member (and its deleting
  destructor), an implicit destructor, or a this-adjusting thunk }
procedure CxgVtFunction(cls: Integer; const sym: AnsiString);
var d, c, k, adj, p, vc: Integer; variant, target, args, ret, athis: AnsiString; neg, sret: Boolean;
    rk: Char; rn, rv: Integer;

  { a number of a mangled call offset at k, `n` for minus; and its `_` }
  function CallNum: Integer;
  var m: Boolean;
  begin
    Result := 0;
    m := (k <= Length(sym)) and (sym[k] = 'n');
    if m then Inc(k);
    while (k <= Length(sym)) and (sym[k] >= '0') and (sym[k] <= '9') do
    begin
      Result := Result * 10 + Ord(sym[k]) - Ord('0');
      Inc(k);
    end;
    if m then Result := -Result;
    Inc(k);
  end;

begin
  if CxgProtoSeen('vtfn-' + sym) then Exit;
  d := CxgFindFn(cls, sym, variant, 0);
  if d >= 0 then
  begin
    if variant = '0' then
    begin
      CxgNeedProto(d, '1');
      AppendString(CxgProtos, 'static void ' + sym + '(void *this);' + #10);
      AppendString(CxgFuncs, 'static void ' + sym + '(void *this)' + #10 + '{' + #10 + '  ' +
                  CxgFnName(d, '1') + '(this);' + #10 + '  ' + CxgOpDeleteCall(CxgDtorOwner(d, cls), 'this') + ';' + #10 + '}' + #10);
    end
    else
      CxgNeedProto(d, variant);
    Exit;
  end;
  c := CxgImplDtorClass(cls, sym, variant, 0);
  if c >= 0 then
  begin
    CxgNeedProto(-c - 2, 'D');
    AppendString(CxgProtos, 'static void ' + sym + '(void *this);' + #10);
    AppendString(CxgFuncs, 'static void ' + sym + '(void *this)' + #10 + '{' + #10 + '  cximpl_dtor_' +
                CxgTag(c) + '(this);' + #10);
    if variant = '0' then CxgFuncs := CxgFuncs + '  ' + CxgOpDeleteCall(c, 'this') + ';' + #10;
    AppendString(CxgFuncs, '}' + #10);
    Exit;
  end;
  if Copy(sym, 1, 4) = '_ZTc' then
  begin
    { _ZTc<this adjustment><return adjustment><encoding>, each h<n>_ or
      v<n>_<slot>_: a covariant return thunk. The pointer the overrider
      returns goes to the overridden function's return class: the virtual
      step (an offset its vtable holds) first, then the fixed one; null
      stays null }
    k := 6;
    adj := CallNum;
    athis := '((char *)this + ' + CtIntS(adj) + ')';
    if sym[5] = 'v' then
    begin
      vc := CallNum;
      athis := '(' + athis + ' + *(long *)(*(char **)' + athis + ' + ' + CtIntS(vc) + '))';
    end;
    rk := sym[k];
    Inc(k);
    rn := CallNum;
    rv := 0;
    if rk = 'v' then rv := CallNum;
    target := '_Z' + Copy(sym, k, MaxInt);
    CxgVtFunction(cls, target);
    d := CxgFindFn(cls, target, variant, 0);
    if d < 0 then
    begin
      AppendString(CxgProtos, '/* thunk ' + sym + ': target not found */' + #10);
      Exit;
    end;
    args := '(void *)' + athis;
    if CtDInner[d] >= 0 then
    begin
      p := CtSFirst[CtDInner[d]];
      while p >= 0 do
      begin
        if CtDKind[p] = cdkParam then args := args + ', ' + CxgLocalName(p);
        p := CtDNextInScope[p];
      end;
    end;
    AppendString(CxgProtos, 'static ' + CxgSignature(d, sym, False) + ';' + #10);
    AppendString(CxgFuncs, 'static ' + CxgSignature(d, sym, True) + #10 + '{' + #10 +
                '  char *cxr = (char *)' + CxgFnName(d, variant) + '(' + args + ');' + #10);
    if rk = 'v' then
      AppendString(CxgFuncs, '  if (cxr) cxr = cxr + *(long *)(*(char **)cxr + ' + CtIntS(rv) + ');' + #10);
    AppendString(CxgFuncs, '  return (void *)(cxr ? cxr + ' + CtIntS(rn) + ' : cxr);' + #10 + '}' + #10);
    Exit;
  end;
  if (Copy(sym, 1, 4) = '_ZTh') or (Copy(sym, 1, 4) = '_ZTv') then
  begin
    { _ZTh[n]<offset>_<encoding>: this += (-)offset, then the target.
      _ZTv[n]<offset>_[n]<vcall>_<encoding>, a virtual thunk (a function
      reached through a virtual base: libstdc++'s basic_ostringstream
      dtor): this += offset, then += the vcall offset the vtable holds at
      byte vcall from its address point }
    k := 5;
    neg := sym[k] = 'n';
    if neg then Inc(k);
    adj := 0;
    while (k <= Length(sym)) and (sym[k] >= '0') and (sym[k] <= '9') do
    begin
      adj := adj * 10 + Ord(sym[k]) - Ord('0');
      Inc(k);
    end;
    if neg then adj := -adj;
    athis := '((char *)this + ' + CtIntS(adj) + ')';
    if sym[4] = 'v' then
    begin
      Inc(k);   { the '_' after the offset }
      neg := (k <= Length(sym)) and (sym[k] = 'n');
      if neg then Inc(k);
      vc := 0;
      while (k <= Length(sym)) and (sym[k] >= '0') and (sym[k] <= '9') do
      begin
        vc := vc * 10 + Ord(sym[k]) - Ord('0');
        Inc(k);
      end;
      if neg then vc := -vc;
      athis := '(' + athis + ' + *(long *)(*(char **)' + athis + ' + ' + CtIntS(vc) + '))';
    end;
    target := '_Z' + Copy(sym, k + 1, MaxInt);
    CxgVtFunction(cls, target);
    d := CxgFindFn(cls, target, variant, 0);
    if d < 0 then
    begin
      c := CxgImplDtorClass(cls, target, variant, 0);
      if c < 0 then
      begin
        AppendString(CxgProtos, '/* thunk ' + sym + ': target not found */' + #10);
        Exit;
      end;
    end;
    if (d < 0) or CxgIsDtor(d) then
    begin
      AppendString(CxgProtos, 'static void ' + sym + '(void *this);' + #10);
      AppendString(CxgFuncs, 'static void ' + sym + '(void *this)' + #10 + '{' + #10 + '  ' + target +
                  '(' + athis + ');' + #10 + '}' + #10);
      Exit;
    end;
    args := '(void *)' + athis;
    { a class returned through the hidden pointer: the thunk's own cxret
      is passed on, before this }
    sret := not CtIsRef(CtTSub[CtDType[d]]) and CxgByRef(CtTSub[CtDType[d]]);
    if sret then args := 'cxret, ' + args;
    if CtDInner[d] >= 0 then
    begin
      p := CtSFirst[CtDInner[d]];
      while p >= 0 do
      begin
        if CtDKind[p] = cdkParam then args := args + ', ' + CxgLocalName(p);
        p := CtDNextInScope[p];
      end;
    end;
    if sret or CxsIsVoid(CtTSub[CtDType[d]]) then ret := '  ' else ret := '  return ';
    AppendString(CxgProtos, 'static ' + CxgSignature(d, sym, False) + ';' + #10);
    AppendString(CxgFuncs, 'static ' + CxgSignature(d, sym, True) + #10 + '{' + #10 + ret +
                CxgFnName(d, variant) + '(' + args + ');' + #10 + '}' + #10);
    Exit;
  end;
  AppendString(CxgProtos, '/* vtable entry ' + sym + ' not found */' + #10);
end;

{ the vtable group of cls, written once; its symbol }
function CxgVtable(cls: Integer): AnsiString;
var ents: array of AnsiString; n, i: Integer; e, body: AnsiString;
begin
  Result := CxbVtableSymbol(cls);
  if Pos(';' + Result + ';', CxgVtSeen) > 0 then Exit;
  AppendString(CxgVtSeen, ';' + Result + ';');
  if CxgVtExternal(cls) then
  begin
    CxgStdExtern('extern void *' + Result + '[];', Result);
    Exit;
  end;
  CxbErr := '';
  if not CxbVtable(cls) then CxsError(-1, 'no vtable for class ' + CtDName[cls] + ': ' + CxbErr);
  n := CxbVtN;
  SetLength(ents, n);
  for i := 0 to n - 1 do ents[i] := CxbVt[i];
  body := '';
  for i := 0 to n - 1 do
  begin
    e := ents[i];
    if body <> '' then body := body + ', ';
    if e = '0' then body := body + '(void *)0'
    else if (Length(e) > 0) and (((e[1] >= '0') and (e[1] <= '9')) or (e[1] = '-')) then
      body := body + '(void *)(' + e + 'L)'
    else if Copy(e, 1, 4) = '_ZTI' then
    begin
      if CxgTiClass(cls, e, 0) >= 0 then CxgTypeinfo(CxgTiClass(cls, e, 0))
      else CxgStdExtern('extern char ' + e + '[];', e);
      body := body + '(void *)&' + e;
    end
    else if (e = '__cxa_pure_virtual') or (e = '__cxa_deleted_virtual') then
    begin
      CxgStdExtern('extern void ' + e + '(void);', e);
      body := body + '(void *)' + e;
    end
    else
    begin
      CxgVtFunction(cls, e);
      body := body + '(void *)' + e;
    end;
  end;
  e := CxgVtStorage(cls);
  AppendString(CxgGlobals, e + 'void *' + Result + '[' + CtIntS(n) + '] = { ' + body + ' };' + #10);
end;

{ point every vptr of a cls object at thisp to cls's vtable group }
function CxgVptrStores(cls: Integer; const thisp: AnsiString): AnsiString;
var sym: AnsiString; i: Integer;
begin
  Result := '';
  sym := CxgVtable(cls);
  if not CxbVtable(cls) then Exit;
  for i := 0 to CxbVtAddrN - 1 do
    Result := Result + '  *(void ***)((char *)' + thisp + ' + ' + CtIntS(CxbVtAddrOff[i]) + ') = &' + sym + '[' +
              CtIntS(CxbVtAddr[i]) + '];' + #10;
end;

{ does a default-initialized cls object need code: a user default
  constructor, a vptr, or a part that needs one }
function CxgNeedsCtor(cls: Integer; depth: Integer): Boolean;
var d, bl, i, t: Integer;
begin
  Result := True;
  if CxsHasUserCtor(cls) then Exit;
  if CxbHasVptr(cls) then Exit;
  Result := False;
  if depth > CXX_CLASS_DEPTH then Exit;
  bl := CtDBases[cls];
  for i := 0 to CtListLen(bl) - 1 do
    if CxgNeedsCtor(CtTDecl[CtUnqual(CtBType[CtListAt(bl, i)])], depth + 1) then begin Result := True; Exit; end;
  if CtDInner[cls] < 0 then Exit;
  d := CtSFirst[CtDInner[cls]];
  while d >= 0 do
  begin
    if CtDKind[d] = cdkField then
    begin
      if (CtDBody[d] >= 0) or ((CtDPattern[d] >= 0) and (CtDKind[CtDPattern[d]] = cdkField) and
                               (CtDBody[CtDPattern[d]] >= 0)) then begin Result := True; Exit; end;
      t := CtUnqual(CtDType[d]);
      while CtTKind[t] = ctkArray do t := CtUnqual(CtTSub[t]);
      if CxsIsClassT(t) and CxgNeedsCtor(CtTDecl[t], depth + 1) then begin Result := True; Exit; end;
    end;
    d := CtDNextInScope[d];
  end;
end;

function CxgCtorPrologue(f, body: Integer): AnsiString; forward;

{ does class cls have virtual bases (directly or through its bases)? }
function CxgHasVBases(cls: Integer): Boolean;
var c: Integer;
begin
  Result := False;
  if (cls < 0) or (CtDKind[cls] = cdkUnion) or not CxbLayout(cls) then Exit;
  c := CxbClass(cls);   { first: it may grow CxaCVBases }
  Result := CxaListLen(CxaCVBases[c]) > 0;
end;

{ is expression e, a member's default initializer, a zero: `{}`, 0,
  false, nullptr, '\0', possibly under an implicit conversion }
function CxgZeroInitExpr(e: Integer): Boolean;
begin
  Result := False;
  while (e >= 0) and (CtNKind[e] = cnkCast) and (CtNIVal[e] = 6) do e := CtNA[e];
  if e < 0 then Exit;
  case CtNKind[e] of
    cnkInitList: Result := (CtNKid[e] < 0) or
                           ((CtNNext[CtNKid[e]] < 0) and CxgZeroInitExpr(CtNKid[e]));
    cnkIntLit, cnkBoolLit, cnkCharLit: Result := CtNIVal[e] = 0;
    cnkNullptr: Result := True;
  end;
end;

{ does default-initializing an object of class cls with static storage
  only zero it, so the zero-filled storage already holds it and no
  constructor may run? Its default constructor is implicit or defaulted,
  no vptr, and every base and member is the same or has a zero
  initializer. [basic.start.static]/2 makes that constant initialization:
  llvm's `static ManagedStatic<CommandLineParser> GlobalParser`
  (`constexpr ManagedStaticBase() = default`, `std::atomic<void *> Ptr{}`)
  was constructed by cx_global_init, which wiped the command-line options
  other files had registered from their own initializers
  (SupportTests ProgramEnvTest.CreateProcessTrailingSlash) }
function CxgStaticZeroInit(cls: Integer; depth: Integer): Boolean;
var d, bl, i, t, ft, f: Integer;
begin
  Result := False;
  if (cls < 0) or (depth > CXX_CLASS_DEPTH) or (CtDKind[cls] = cdkUnion) then Exit;
  if CxbHasVptr(cls) or CxgHasVBases(cls) then Exit;
  if CtDInner[cls] < 0 then Exit;
  d := CtSFirst[CtDInner[cls]];
  while d >= 0 do
  begin
    f := d;
    if (CtDKind[f] <> cdkFunc) and (CxsTmplFunc(f) >= 0) then f := CxsTmplFunc(f);
    if (CtDKind[f] = cdkFunc) and ((CtDFlags[f] and cdfCtor) <> 0) then
    begin
      ft := CtDType[f];
      { a constructor callable with no arguments must be the defaulted one;
        any other constructor, even with defaults, is code to run }
      if (ft < 0) or (CtTKind[ft] <> ctkFunc) then Exit;
      { callable with no arguments is every parameter defaulted, not no
        parameters: `hash_set<rtx> compact_syntax;` (gcc gensupport.cc,
        hash_set (size_t n = 13, ...)) passed as zero-filled, its table stayed
        null and genoutput crashed in hash_set::contains }
      if (CxoRequired(f) = 0) and ((CtDFlags[f] and cdfDefaulted) = 0) then Exit;
      if (CtDKind[f] <> cdkFunc) or (f <> d) then Exit;
    end;
    if CtDKind[d] = cdkField then
    begin
      if CtDBody[d] >= 0 then
      begin
        if not CxgZeroInitExpr(CtDBody[d]) then Exit;
      end
      else if (CtDPattern[d] >= 0) and (CtDKind[CtDPattern[d]] = cdkField) and (CtDBody[CtDPattern[d]] >= 0) then
        Exit;
      t := CtUnqual(CtDType[d]);
      while CtTKind[t] = ctkArray do t := CtUnqual(CtTSub[t]);
      if CtTKind[t] in [ctkLRef, ctkRRef] then Exit;
      if CxsIsClassT(t) and CxgNeedsCtor(CtTDecl[t], 0) and not CxgStaticZeroInit(CtTDecl[t], depth + 1) then Exit;
    end;
    d := CtDNextInScope[d];
  end;
  bl := CtDBases[cls];
  for i := 0 to CtListLen(bl) - 1 do
  begin
    t := CtTDecl[CtUnqual(CtBType[CtListAt(bl, i)])];
    if CxgNeedsCtor(t, 0) and not CxgStaticZeroInit(t, depth + 1) then Exit;
  end;
  Result := True;
end;


{ ---- virtual bases: the complete-object (C1/D1) and base-object (C2/D2)
  flavours of constructors and destructors (Itanium 2.6, 5.1.4). A class
  with virtual bases has two: the complete one constructs the virtual
  bases and stores its own vtable group; the base-object one, given a VTT
  (`void **vtt`, after this), skips the virtual bases and stores the vptrs
  the VTT holds, so a base subobject points at a construction vtable whose
  vbase offsets are those of the object really being built. }

var
  CxgCtorMode: Integer = 0;   { the next prologue/epilogue: 0 by the class, 1 complete, 2 base object }

{ sig (a CxgSignature) with the VTT parameter after this }
function CxgVttSig(const sig: AnsiString): AnsiString;
var p: Integer;
begin
  p := Pos('*this', sig);
  if p = 0 then Result := sig
  else Result := Copy(sig, 1, p + 4) + ', void **vtt' + Copy(sig, p + 5, MaxInt);
end;

{ does function d (a constructor or destructor) take a VTT in variant v? }
function CxgTakesVtt(d: Integer; const v: AnsiString): Boolean;
begin
  Result := (v = '2') and (CxgIsCtor(d) or CxgIsDtor(d)) and (CxsMemberScopeClass(d) >= 0) and
            CxgHasVBases(CxsMemberScopeClass(d));
end;

{ a VTT or construction vtable entry 'symbol+bytes' as a C initializer }
function CxgTTEntry(const e: AnsiString): AnsiString;
var p: Integer;
begin
  p := Pos('+', e);
  if p = 0 then Result := '(void *)' + e
  else Result := '(void *)((char *)' + Copy(e, 1, p - 1) + ' + ' + Copy(e, p + 1, MaxInt) + ')';
end;

{ the construction vtable group for base class base at off in cls }
function CxgCtorVtable(cls, base, off: Integer): AnsiString;
var ents: array of AnsiString; n, i: Integer; e, body: AnsiString;
begin
  Result := CxbCtorVtableSymbol(cls, off, base);
  if Pos(';' + Result + ';', CxgVtSeen) > 0 then Exit;
  AppendString(CxgVtSeen, ';' + Result + ';');
  if CxgVtExternal(cls) then
  begin
    CxgStdExtern('extern void *' + Result + '[];', Result);
    Exit;
  end;
  CxbErr := '';
  if not CxbCtorVtable(cls, base, off) then CxsError(-1, 'no construction vtable for ' + CtDName[base] +
    ' in ' + CtDName[cls] + ': ' + CxbErr);
  n := CxbVtN;
  SetLength(ents, n);
  for i := 0 to n - 1 do ents[i] := CxbVt[i];
  body := '';
  for i := 0 to n - 1 do
  begin
    e := ents[i];
    if body <> '' then body := body + ', ';
    if e = '0' then body := body + '(void *)0'
    else if (Length(e) > 0) and (((e[1] >= '0') and (e[1] <= '9')) or (e[1] = '-')) then
      body := body + '(void *)(' + e + 'L)'
    else if Copy(e, 1, 4) = '_ZTI' then
    begin
      if CxgTiClass(cls, e, 0) >= 0 then CxgTypeinfo(CxgTiClass(cls, e, 0))
      else CxgStdExtern('extern char ' + e + '[];', e);
      body := body + '(void *)&' + e;
    end
    else if (e = '__cxa_pure_virtual') or (e = '__cxa_deleted_virtual') then
    begin
      CxgStdExtern('extern void ' + e + '(void);', e);
      body := body + '(void *)' + e;
    end
    else
    begin
      CxgVtFunction(base, e);
      body := body + '(void *)' + e;
    end;
  end;
  AppendString(CxgGlobals, 'static void *' + Result + '[' + CtIntS(n) + '] = { ' + body + ' };' + #10);
end;

{ cls's VTT, written once (with the vtable groups it points into); its symbol }
function CxgVTT(cls: Integer): AnsiString;
var ents: array of AnsiString; cc, co: array of Integer; n, m, i: Integer; body: AnsiString;
begin
  Result := CxbVTTSymbol(cls);
  if Pos(';' + Result + ';', CxgVtSeen) > 0 then Exit;
  AppendString(CxgVtSeen, ';' + Result + ';');
  if CxgVtExternal(cls) then
  begin
    CxgStdExtern('extern void *' + Result + '[];', Result);
    Exit;
  end;
  CxbErr := '';
  if not CxbVTT(cls) then CxsError(-1, 'no VTT for class ' + CtDName[cls] + ': ' + CxbErr);
  n := CxbTTN;
  SetLength(ents, n);
  for i := 0 to n - 1 do ents[i] := CxbTT[i];
  m := CxbTTCN;
  SetLength(cc, m); SetLength(co, m);
  for i := 0 to m - 1 do begin cc[i] := CxbTTCCls[i]; co[i] := CxbTTCOff[i]; end;
  CxgVtable(cls);
  for i := 0 to m - 1 do CxgCtorVtable(cls, cc[i], co[i]);
  body := '';
  for i := 0 to n - 1 do
  begin
    if body <> '' then body := body + ', ';
    body := body + CxgTTEntry(ents[i]);
  end;
  { the vtable's home unit exports the VTT too: an inline constructor or
    destructor in another unit refers to it }
  body := CxgVtStorage(cls) + 'void *' + Result + '[' + CtIntS(n) + '] = { ' + body;
  AppendString(CxgGlobals, body + ' };' + #10);
end;

{ the index in cls's VTT of the sub-VTT for its base subobject bc at off; -1 if none }
function CxgSubVtt(cls, bc, off: Integer): Integer;
var i: Integer;
begin
  Result := -1;
  if not CxbVTT(cls) then Exit;
  for i := 0 to CxbTTSubN - 1 do
    if (CxbTTSubCls[i] = bc) and (CxbTTSubOff[i] = off) then begin Result := CxbTTSubIdx[i]; Exit; end;
end;

{ the VTT argument for constructing or destroying base subobject bc at off
  of a cls being built in mode (1 complete: cls's own VTT; 2 base object:
  the VTT received, whose sub-VTTs sit at the same indices); '' when bc
  takes none }
function CxgVttArg(cls, bc, off, mode: Integer): AnsiString;
var idx: Integer;
begin
  Result := '';
  if (mode = 0) or not CxgHasVBases(bc) then Exit;
  if mode = 1 then CxgVTT(cls);
  idx := CxgSubVtt(cls, bc, off);
  if idx < 0 then begin CxsError(-1, 'no sub-VTT for ' + CtDName[bc] + ' in ' + CtDName[cls]); Exit; end;
  if mode = 1 then Result := '(&' + CxbVTTSymbol(cls) + '[' + CtIntS(idx) + '])'
  else Result := '(vtt + ' + CtIntS(idx) + ')';
end;

{ a base-object constructor's vptr stores, from the VTT it was given: the
  primary first, since a virtual base is found through the vbase offset in
  the vtable it points to }
function CxgVttVptrStores(cls: Integer): AnsiString;
var i, k, c, vc, vd, off, voff, best, bestOff, nv: Integer; addr: AnsiString;
    pc, po, pi: array of Integer; n: Integer;
begin
  Result := '';
  if not CxbVTT(cls) then Exit;
  n := CxbTTPtrN;
  SetLength(pc, n); SetLength(po, n); SetLength(pi, n);
  for i := 0 to n - 1 do begin pc[i] := CxbTTPtrCls[i]; po[i] := CxbTTPtrOff[i]; pi[i] := CxbTTPtrIdx[i]; end;
  nv := CxbNvDSize(cls);
  c := CxbClass(cls);
  for i := 0 to n - 1 do
  begin
    off := po[i];
    { the virtual base holding it: the nearest one at or below off, for a
      subobject past the non-virtual part or at a virtual base's own offset }
    best := -1; bestOff := -1;
    for k := 0 to CxaListLen(CxaCVBases[c]) - 1 do
    begin
      vc := CxaListAt(CxaCVBases[c], k);
      vd := CxbClsOfCxa[vc];
      if vd < 0 then Continue;
      voff := CxbVBaseOffset(cls, vd);
      if (voff >= 0) and (voff <= off) and (voff > bestOff) and ((off >= nv) or (voff = off)) and
         ((off > 0) or (pc[i] = vd)) then
      begin
        best := vd; bestOff := voff;
      end;
    end;
    if (best >= 0) and not ((off = 0) and (pc[i] = cls)) then
    begin
      addr := '((char *)this + *(long *)(*(char **)this + ' + CtIntS(CxbVBaseSlot(cls, best) * 8) + ')';
      if off <> bestOff then addr := addr + ' + ' + CtIntS(off - bestOff);
      addr := addr + ')';
    end
    else if off = 0 then addr := '((char *)this)'
    else addr := '((char *)this + ' + CtIntS(off) + ')';
    Result := Result + '  *(void **)' + addr + ' = vtt[' + CtIntS(pi[i]) + '];' + #10;
  end;
end;

function CxgImplCtor2(cls: Integer): AnsiString; forward;
function CxgSubUnwind(cls, mode: Integer): AnsiString; forward;
function CxgImplDtor2(cls: Integer): AnsiString; forward;

{ construct base subobject bc at addr: n its mem-initializer (a construct
  node) or -1; vtt the VTT argument when bc's base-object constructor takes
  one (CxgVttArg) }
function CxgConstructBase(n, bc: Integer; const addr, vtt: AnsiString): AnsiString;
begin
  Result := '';
  { an aggregate base from a braced list: its compound literal stored }
  if (n >= 0) and (CtNKind[n] = cnkInitList) then
  begin
    CxgNeedStruct(bc);
    Result := '(*(' + CxgClassPtrT(bc) + ')(' + addr + ') = ' + CxgExpr(n) + ')';
    Exit;
  end;
  if vtt = '' then
  begin
    if n >= 0 then Result := CxgConstructInto(n, addr)
    else if CxgNeedsCtor(bc, 0) then Result := CxgDefaultInit(bc, addr);
    Exit;
  end;
  if (n < 0) and CxsHasUserCtor(bc) then n := CxsConstructNode(CtDTok[bc], bc, CtList(0), True);
  if (n >= 0) and (CtNDecl[n] >= 0) then
  begin
    CxgNeedStruct(bc);
    CxgNeedProto(CtNDecl[n], '2');
    Result := CxgFnName(CtNDecl[n], '2') + '(' + CxgArgs(n, addr + ', ' + vtt) + ')';
    Exit;
  end;
  if n >= 0 then
  begin
    CxsError(-1, 'copying a ' + CtDName[bc] + ' base subobject (a class with virtual bases) is not supported yet');
    Exit;
  end;
  Result := CxgImplCtor2(bc) + '(' + addr + ', ' + vtt + ')';
end;

{ destroy base subobject bc at addr (vtt as for CxgConstructBase) }
function CxgDestroyBase(bc: Integer; const addr, vtt: AnsiString): AnsiString;
var d: Integer;
begin
  if vtt = '' then begin Result := CxgDtorCall(bc, addr); Exit; end;
  d := CxgDtorOf(bc);
  if d >= 0 then
  begin
    CxgNeedProto(d, '2');
    Result := CxgFnName(d, '2') + '(' + addr + ', ' + vtt + ')';
  end
  else Result := CxgImplDtor2(bc) + '(' + addr + ', ' + vtt + ')';
end;

{ the implicit base-object default constructor of a class with virtual bases }
{ the lines of a constructor's prologue s, whose #1M<k> marks say that its
  k-th subobject with a destructor is built and #1D that a delegated-to
  constructor has built the whole object. on: a throw from there on must
  destroy those ([except.ctor]/3), so the marks count them for
  cxeh_sub<mode>_T, or register the destructor. The function's exits pop
  the cleanup ehkc. bug-cxx17-a-throwing-constructor-... }
function CxgSubFinish(const s: AnsiString; cls, mode: Integer; on_: Boolean): AnsiString;
var i, j: Integer; fn, push, vars: AnsiString; pushed: Boolean;
begin
  vars := CxgSubVars;
  CxgSubVars := '';
  if Pos(#1, s) = 0 then
  begin
    Result := s;
    if not on_ then Exit;
  end;
  Result := '';
  pushed := False;
  push := '';
  if on_ then
  begin
    Result := '  struct cxehsub ehk; pxx_cxx_cleanup ehkc;' + #10;
    if Pos(#1 + 'D', s) = 0 then
    begin
      CxgSubVars := vars;
      fn := CxgSubUnwind(cls, mode);
      if mode = 2 then push := '  ehk.v = vtt;' + #10;
      push := '  ehk.p = this;' + #10 + push;
      push := push + '  pxx_cxx_cleanup_push(&ehkc, ' + fn + ', &ehk);' + #10;
    end
    else
      push := '  pxx_cxx_cleanup_push(&ehkc, ' + CxgEhDtorThunk(cls, -1) + ', this);' + #10;
  end;
  i := 1;
  while i <= Length(s) do
  begin
    j := i;
    while (j <= Length(s)) and (s[j] <> #1) do Inc(j);
    if j > i then AppendString(Result, Copy(s, i, j - i));
    if j > Length(s) then Break;
    i := j + 2;
    while (j <= Length(s)) and (s[j] <> #10) do Inc(j);
    if on_ then
    begin
      if s[i - 1] = 'M' then AppendString(Result, '  ehk.i = ' + Copy(s, i, j - i) + ';' + #10);
      if not pushed then AppendString(Result, push);
      pushed := True;
    end;
    i := j + 1;
  end;
  if on_ and not pushed then AppendString(Result, '  ehk.i = 0;' + #10 + push);
end;

function CxgImplCtor2(cls: Integer): AnsiString;
var pro, saveTemps, saveBody, dt: AnsiString; saveN, i, ftMark: Integer; subNeed: Boolean;
begin
  Result := 'cximpl_ctor2_' + CxgTag(cls);
  if CxgProtoSeen(Result) then Exit;
  CxgNeedStruct(cls);
  AppendString(CxgProtos, 'static void ' + Result + '(' + CxgClassPtrT(cls) + 'this, void **vtt);' + #10);
  saveTemps := CxgTemps; saveBody := CxgBody; saveN := CxgTempN;
  CxgTemps := ''; CxgTempN := 0;
  CxgCtorMode := 2;
  ftMark := CxgFTN;
  pro := CxgCtorPrologue(-cls - 2, -1);
  subNeed := CxgSubNeed;
  pro := CxgSubFinish(pro, cls, CxgSubMode, subNeed);
  if subNeed then pro := pro + '  pxx_cxx_cleanup_pop(&ehkc, 0);' + #10;
  { the member initializers' temporaries are this function's locals, as in
    CxgImplCtor: destroyed here, not by the derived constructor that
    called it (cmake's vcall_diamond, an undeclared t0) }
  dt := '';
  for i := CxgFTN - 1 downto ftMark do
    dt := dt + '  ' + CxgFTDtor(i) + ';' + #10;
  if CxgFTN > ftMark then CxgFTN := ftMark;
  AppendString(CxgFuncs, 'static void ' + Result + '(' + CxgClassPtrT(cls) + 'this, void **vtt)' + #10 + '{' + #10 +
              CxgTemps + pro + dt + '}' + #10);
  CxgTemps := saveTemps; CxgBody := saveBody; CxgTempN := saveN;
end;

{ the element class of a (nested) array type and its element count; -1 if none }
function CxgArrElem(t: Integer; var count: Int64): Integer;
begin
  Result := -1;
  count := 1;
  if t < 0 then Exit;
  t := CtUnqual(t);
  if CtTKind[t] <> ctkArray then Exit;
  while CtTKind[t] = ctkArray do
  begin
    if CtTN[t] >= 0 then count := count * CtTN[t];
    t := CtUnqual(CtTSub[t]);
  end;
  if CxsIsClassT(t) then Result := CtTDecl[t];
end;

{ void cxeh_part_T(void *q): a throw while an array of T is constructed:
  destroy the elements made so far (q: struct cxehpart), last first, and
  free the memory a new[] took for them ([except.ctor]/3, [expr.new]/26)
  bug-cxx17-a-throwing-element-constructor-leaks-the-elements-before-it }
function CxgArrPart(cls: Integer): AnsiString;
var call: AnsiString;
begin
  Result := 'cxeh_part_' + CxgTag(cls);
  if not CxgProtoSeen('struct cxehpart') then
    AppendString(CxgProtos, 'struct cxehpart { void *p; long b; long i; void *m; };' + #10);
  if CxgProtoSeen(Result) then Exit;
  AppendString(CxgProtos, 'static void ' + Result + '(void *v);' + #10);
  { the call first: it may append the destructor to CxgFuncs }
  call := '';
  if CxgNeedsDtor(cls, 0) then
    call := '  ' + CxgArrDtor(cls) + '((' + CxgClassPtrT(cls) + ')q->p + q->b, q->i - q->b);' + #10;
  AppendString(CxgFuncs, 'static void ' + Result + '(void *v)' + #10 + '{' + #10 +
              '  struct cxehpart *q = (struct cxehpart *)v;' + #10 + call +
              '  if (q->m) _ZdaPv(q->m);' + #10 + '}' + #10);
end;

function CxgArrCtorFn(cls: Integer; mem: Boolean): AnsiString; forward;

function CxgArrCtor(cls: Integer): AnsiString;
begin
  Result := CxgArrCtorFn(cls, False);
end;

{ the elements i..n-1 of a new[]'s array at p (a
  cookie before them if T has a destructor) }
function CxgArrNewCtor(cls: Integer; const p, i, n: AnsiString): AnsiString;
begin
  if not CxgEhEnabled or CxgEhDefaultNoThrow(cls, 0) then
    Result := CxgArrCtor(cls) + '(' + p + ', ' + i + ', ' + n + ')'
  else if CxgNeedsDtor(cls, 0) then
    Result := CxgArrCtorFn(cls, True) + '(' + p + ', ' + i + ', ' + n + ', (char *)' + p + ' - 8)'
  else
    Result := CxgArrCtorFn(cls, True) + '(' + p + ', ' + i + ', ' + n + ', ' + p + ')';
end;

{ void cximpl_actor_T(T *p, long i, long n): default-construct p[i..n-1];
  mem: cximpl_nactor_T, with the memory to free if one throws }
function CxgArrCtorFn(cls: Integer; mem: Boolean): AnsiString;
var init, saveTemps, saveBody, temps, arg, part: AnsiString; saveN, ftMark, j: Integer;
begin
  if mem then begin Result := 'cximpl_nactor_' + CxgTag(cls); arg := ', void *m'; end
  else begin Result := 'cximpl_actor_' + CxgTag(cls); arg := ''; end;
  if CxgProtoSeen(Result) then Exit;
  CxgNeedStruct(cls);
  AppendString(CxgProtos, 'static void ' + Result + '(' + CxgClassPtrT(cls) + 'p, long i, long n' + arg + ');' + #10);
  part := '';
  if CxgEhEnabled and (mem or CxgNeedsDtor(cls, 0)) and not CxgEhDefaultNoThrow(cls, 0) then
    part := CxgArrPart(cls);
  saveTemps := CxgTemps; saveBody := CxgBody; saveN := CxgTempN;
  CxgTemps := ''; CxgTempN := 0;
  ftMark := CxgFTN;
  init := CxgDefaultInit(cls, 'p + i');
  { the default constructor's default arguments' temporaries (`E (P off =
    P ())`) belong to each element's construction: destroyed in the loop,
    as CxgImplCtor does for member initializers. Left on the list, the
    new[]'s statement destroyed them, naming a t0 and eht1 it does not
    have (llvm InterleavedLoadCombinePass's `new ElementInfo[n]`) }
  for j := CxgFTN - 1 downto ftMark do
    init := init + ', ' + CxgFTDtor(j);
  if CxgFTN > ftMark then CxgFTN := ftMark;
  temps := CxgTemps;
  CxgTemps := saveTemps; CxgBody := saveBody; CxgTempN := saveN;
  AppendString(CxgFuncs, 'static void ' + Result + '(' + CxgClassPtrT(cls) + 'p, long i, long n' + arg + ')' + #10 +
              '{' + #10 + temps);
  if part <> '' then
  begin
    if mem then arg := 'm' else arg := '0';
    AppendString(CxgFuncs, '  struct cxehpart q; pxx_cxx_cleanup c;' + #10 +
                '  q.p = p; q.b = i; q.i = i; q.m = ' + arg + ';' + #10 +
                '  pxx_cxx_cleanup_push(&c, ' + part + ', &q);' + #10 +
                '  for (; i < n; i++) { q.i = i; ' + init + '; }' + #10 +
                '  pxx_cxx_cleanup_pop(&c, 0);' + #10 + '}' + #10);
  end
  else
    AppendString(CxgFuncs, '  for (; i < n; i++) ' + init + ';' + #10 + '}' + #10);
end;

{ void cximpl_adtor_T(T *p, long n): destroy p[n-1] down to p[0] }
function CxgArrDtor(cls: Integer): AnsiString;
var call: AnsiString;
begin
  Result := 'cximpl_adtor_' + CxgTag(cls);
  if CxgProtoSeen(Result) then Exit;
  CxgNeedStruct(cls);
  AppendString(CxgProtos, 'static void ' + Result + '(' + CxgClassPtrT(cls) + 'p, long n);' + #10);
  { the call first: it may append the implicit destructor to CxgFuncs }
  call := CxgDtorCall(cls, 'p + n');
  AppendString(CxgFuncs, 'static void ' + Result + '(' + CxgClassPtrT(cls) + 'p, long n)' + #10 + '{' + #10 +
              '  while (n > 0) { n--; ' + call + '; }' + #10 + '}' + #10);
end;

{ initialize one array element at addr from initializer node e }
{ (a braced element, a call returning through a hidden pointer, a ?:
  of class type: built at addr too. Built in a temporary and assigned, a
  std::string kept its short-string pointer into the temporary: `E
  local[3] = { { "l1", "..." }, ... };` aborted in free() at scope exit) }
function CxgInitElem(e: Integer; const addr: AnsiString): AnsiString;
begin
  e := CxgStripSame(e);
  if CtNKind[e] = cnkConstruct then Result := CxgConstructInto(e, addr)
  else if not CxgInitInto(e, addr, Result) then Result := '(*(' + addr + ') = ' + CxgExpr(e) + ')';
end;

{ copy (move: move) one subobject of class c from src to dst (C pointer
  expressions) }
function CxgCopyPartM(c: Integer; const dst, src: AnsiString; size: Integer; move: Boolean): AnsiString;
var cc: Integer;
begin
  cc := -1;
  if move then cc := CxsMoveCtor(c);
  if cc < 0 then cc := CxsCopyCtor(c);
  if cc >= 0 then
  begin
    CxsMarkUsed(cc);
    CxgNeedProto(cc, '1');
    Result := '  ' + CxgFnName(cc, '1') + '(' + dst + ', ' + src + ');' + #10;
  end
  else if CxsNontrivialCopy(c, 0) then
    Result := '  ' + CxgImplCopyM(c, move) + '(' + dst + ', ' + src + ');' + #10
  else
    Result := '  __builtin_memcpy(' + dst + ', ' + src + ', ' + CtIntS(size) + ');' + #10;
end;


{ cls's user operator= for a copy (move: a move, else the copy one): one
  taking cls by reference; -1 if none (one by value is not used here) }
function CxgAssignOp(c: Integer; move: Boolean): Integer;
var d, pl, pt, cp: Integer;
begin
  Result := -1;
  cp := -1;
  if (c < 0) or (CtDInner[c] < 0) then Exit;
  d := CtSFirst[CtDInner[c]];
  while d >= 0 do
  begin
    if (CtDKind[d] = cdkFunc) and (CtDName[d] = 'operator=') and ((CtDFlags[d] and cdfDeleted) = 0) then
    begin
      pl := CxoParams(d);
      if CtListLen(pl) = 1 then
      begin
        pt := CtListAt(pl, 0);
        if (CtTKind[pt] = ctkRRef) and (CtUnqual(CtTSub[pt]) = CtTyClass(c)) then
        begin
          if move then begin Result := d; Exit; end;
        end
        else if (CtTKind[pt] = ctkLRef) and (CtUnqual(CtTSub[pt]) = CtTyClass(c)) and (cp < 0) then
          cp := d;
      end;
    end;
    d := CtDNextInScope[d];
  end;
  Result := cp;
end;

{ does assigning a c take more than a byte copy: a user operator= in it, a
  base or a member }
function CxgNontrivialAssign(c, depth: Integer): Boolean;
var d, bl, i, t: Integer;
begin
  Result := False;
  if (c < 0) or (depth > CXX_CLASS_DEPTH) then Exit;
  if (CxgAssignOp(c, False) >= 0) or (CxgAssignOp(c, True) >= 0) then begin Result := True; Exit; end;
  bl := CtDBases[c];
  for i := 0 to CtListLen(bl) - 1 do
    if CxgNontrivialAssign(CtTDecl[CtUnqual(CtBType[CtListAt(bl, i)])], depth + 1) then begin Result := True; Exit; end;
  if CtDInner[c] < 0 then Exit;
  d := CtSFirst[CtDInner[c]];
  while d >= 0 do
  begin
    if CtDKind[d] = cdkField then
    begin
      t := CtUnqual(CtDType[d]);
      while CtTKind[t] = ctkArray do t := CtUnqual(CtTSub[t]);
      if CxsIsClassT(t) and CxgNontrivialAssign(CtTDecl[t], depth + 1) then begin Result := True; Exit; end;
    end;
    d := CtDNextInScope[d];
  end;
end;

{ assign (move: move-assign) one subobject of class c from src to dst }
function CxgAssignPart(c: Integer; const dst, src: AnsiString; size: Integer; move: Boolean): AnsiString;
var op: Integer;
begin
  op := CxgAssignOp(c, move);
  if op >= 0 then
  begin
    CxsMarkUsed(op);
    CxgNeedProto(op, '');
    Result := '  ' + CxgFnName(op, '') + '(' + dst + ', ' + src + ');' + #10;
  end
  else if CxgNontrivialAssign(c, 0) then
    Result := '  ' + CxgImplAssign(c, move) + '(' + dst + ', ' + src + ');' + #10
  else
    Result := '  __builtin_memcpy(' + dst + ', ' + src + ', ' + CtIntS(size) + ');' + #10;
end;

{ the implicit copy (move: move) assignment of cls: bases, then members,
  each by its own operator=; returns this }
function CxgImplAssign(cls: Integer; move: Boolean): AnsiString;
var bl, i, d, t, k, n: Integer; body, ft: AnsiString; sz, al: Integer;
begin
  if move then Result := 'cximpl_massign_' + CxgTag(cls) else Result := 'cximpl_assign_' + CxgTag(cls);
  if CxgProtoSeen(Result) then Exit;
  CxgNeedStruct(cls);
  ft := '(' + CxgClassPtrT(cls) + 'this, ' + CxgClassPtrT(cls) + 'src)';
  AppendString(CxgProtos, 'static ' + CxgClassPtrT(cls) + Result + ft + ';' + #10);
  body := '';
  bl := CtDBases[cls];
  for i := 0 to CtListLen(bl) - 1 do
  begin
    t := CtTDecl[CtUnqual(CtBType[CtListAt(bl, i)])];
    if CxbNvDSize(t) > 0 then
      body := body + CxgAssignPart(t, CxgPtrToBase('this', cls, t), CxgPtrToBase('src', cls, t), CxbNvDSize(t), move);
  end;
  if CtDInner[cls] >= 0 then
  begin
    d := CtSFirst[CtDInner[cls]];
    while d >= 0 do
    begin
      if (CtDKind[d] = cdkField) and ((CtDFlags[d] and cdfAnonymous) = 0) then
      begin
        t := CtUnqual(CtDType[d]);
        n := 1;
        while CtTKind[t] = ctkArray do
        begin
          if CtTN[t] > 0 then n := n * CtTN[t];
          t := CtUnqual(CtTSub[t]);
        end;
        if CxsIsClassT(t) and CxgNontrivialAssign(CtTDecl[t], 0) then
        begin
          CxbSizeAlign(t, sz, al);
          if CtTKind[CtUnqual(CtDType[d])] = ctkArray then
          begin
            for k := 0 to n - 1 do
              body := body + CxgAssignPart(CtTDecl[t],
                '(' + CxgClassPtrT(CtTDecl[t]) + ')this->' + CtDName[d] + ' + ' + CtIntS(k),
                '(' + CxgClassPtrT(CtTDecl[t]) + ')src->' + CtDName[d] + ' + ' + CtIntS(k), sz, move);
          end
          else
            body := body + CxgAssignPart(CtTDecl[t], '&this->' + CtDName[d], '&src->' + CtDName[d], sz, move);
        end
        else if CtDTarget[d] >= 0 then
          body := body + '  this->' + CtDName[d] + ' = src->' + CtDName[d] + ';' + #10
        else if CxgEmptyField(d) then
          { no bytes to assign }
        else
          body := body + '  __builtin_memmove(&this->' + CtDName[d] + ', &src->' + CtDName[d] +
                  ', sizeof(this->' + CtDName[d] + '));' + #10;
      end;
      d := CtDNextInScope[d];
    end;
  end;
  AppendString(CxgFuncs, 'static ' + CxgClassPtrT(cls) + Result + ft + #10 + '{' + #10 + body +
              '  return this;' + #10 + '}' + #10);
end;

{ a defaulted copy or move constructor or assignment, needed as symbol
  variant: its C function, calling the implicit one (it was never
  emitted, so an undefined symbol). False when d is none of those. }
{ d defaulted where it is defined out of its class, not in a template
  instance (whose members have vague linkage): user-provided, so this
  unit's external definition. g++ exports `C::C (C &&) noexcept =
  default;`; pxx emitted it static where it was used, or not at all, and
  ctest's cmCTestMultiProcessHandler had cmUVJobServerClient's move
  constructor and assignment undefined }
function CxgDefaultedOutOfLine(d: Integer): Boolean;
var cls: Integer;
begin
  Result := False;
  if (d < 0) or ((CtDFlags[d] and cdfDefaulted) = 0) or ((CtDFlags[d] and (cdfDeleted or cdfInline or cdfInstantiated)) <> 0) then Exit;
  if (CtDInner[d] < 0) or (CtDInner[d] >= Length(CpAltOf)) or (CpAltOf[CtDInner[d]] < 0) then Exit;
  cls := CxsMemberScopeClass(d);
  if (cls < 0) or ((CtDFlags[cls] and (cdfInstantiated or cdfClosure)) <> 0) or (CtDPattern[d] >= 0) then Exit;
  Result := not CxsIsTemplated(d);
end;

function CxgDefaultedSpecial(d: Integer; const variant: AnsiString): Boolean;
var cls, pt: Integer; pl: Integer; move, ctor: Boolean; nm, ft, helper, st: AnsiString;
begin
  Result := False;
  if (d < 0) or (CtDKind[d] <> cdkFunc) or (CtDBody[d] >= 0) or ((CtDFlags[d] and cdfDefaulted) = 0) then Exit;
  cls := CxsMemberScopeClass(d);
  if cls < 0 then Exit;
  ctor := (CtDFlags[d] and cdfCtor) <> 0;
  if not ctor and (CtDName[d] <> 'operator=') then Exit;
  pl := CxoParams(d);
  if CtListLen(pl) < 1 then Exit;
  pt := CtListAt(pl, 0);
  if not (((CtTKind[pt] = ctkLRef) or (CtTKind[pt] = ctkRRef)) and (CtUnqual(CtTSub[pt]) = CtTyClass(cls))) then Exit;
  move := CtTKind[pt] = ctkRRef;
  nm := CxgFnName(d, variant);
  Result := True;
  if CxgProtoSeen(nm) then Exit;
  CxgNeedStruct(cls);
  if CxgDefaultedOutOfLine(d) then st := '' else st := 'static ';
  ft := '(' + CxgClassPtrT(cls) + 'this, ' + CxgClassPtrT(cls) + 'src)';
  if ctor then
  begin
    AppendString(CxgProtos, st + 'void ' + nm + ft + ';' + #10);
    if CxsNontrivialCopy(cls, 0) then
    begin
      { the helper first: making it appends to CxgFuncs }
      helper := CxgImplCopyM(cls, move);
      AppendString(CxgFuncs, st + 'void ' + nm + ft + #10 + '{' + #10 + '  ' +
                  helper + '(this, src);' + #10 + '}' + #10);
    end
    else
      AppendString(CxgFuncs, st + 'void ' + nm + ft + #10 + '{' + #10 +
                  '  __builtin_memcpy(this, src, sizeof(*this));' + #10 + '}' + #10);
  end
  else
  begin
    AppendString(CxgProtos, st + CxgClassPtrT(cls) + nm + ft + ';' + #10);
    { memberwise: the implicit assignment of cls's own bases and members }
    helper := CxgImplAssign(cls, move);
    AppendString(CxgFuncs, st + CxgClassPtrT(cls) + nm + ft + #10 + '{' + #10 + '  return ' +
                helper + '(this, src);' + #10 + '}' + #10);
  end;
end;

{ copy one subobject of class c from src to dst (C pointer expressions) }
function CxgCopyPart(c: Integer; const dst, src: AnsiString; size: Integer): AnsiString;
var cc: Integer;
begin
  cc := CxsCopyCtor(c);
  if cc >= 0 then
  begin
    CxsMarkUsed(cc);
    CxgNeedProto(cc, '1');
    Result := '  ' + CxgFnName(cc, '1') + '(' + dst + ', ' + src + ');' + #10;
  end
  else if CxsNontrivialCopy(c, 0) then
    Result := '  ' + CxgImplCopy(c) + '(' + dst + ', ' + src + ');' + #10
  else
    Result := '  __builtin_memcpy(' + dst + ', ' + src + ', ' + CtIntS(size) + ');' + #10;
end;

{ can copying (move: moving) a cls object not throw }
function CxgCopyNoThrow(c: Integer; move: Boolean; depth: Integer): Boolean;
var cc, i, d, t: Integer;
begin
  Result := False;
  if (c < 0) or (depth > 16) then Exit;
  cc := -1;
  if move then cc := CxsMoveCtor(c);
  if cc < 0 then cc := CxsCopyCtor(c);
  if cc >= 0 then begin Result := CxgEhNothrowFn(cc); Exit; end;
  Result := True;
  if not CxsNontrivialCopy(c, 0) then Exit;
  Result := False;
  for i := 0 to CtListLen(CtDBases[c]) - 1 do
    if not CxgCopyNoThrow(CtTDecl[CtUnqual(CtBType[CtListAt(CtDBases[c], i)])], move, depth + 1) then Exit;
  if CtDInner[c] >= 0 then
  begin
    d := CtSFirst[CtDInner[c]];
    while d >= 0 do
    begin
      if CtDKind[d] = cdkField then
      begin
        t := CtUnqual(CtDType[d]);
        while CtTKind[t] = ctkArray do t := CtUnqual(CtTSub[t]);
        if CxsIsClassT(t) and not CxgCopyNoThrow(CtTDecl[t], move, depth + 1) then Exit;
      end;
      d := CtDNextInScope[d];
    end;
  end;
  Result := True;
end;

{ the implicit copy constructor of cls }
function CxgImplCopy(cls: Integer): AnsiString;
begin
  Result := CxgImplCopyM(cls, False);
end;

{ the implicit copy (move: move) constructor of cls: bases and members,
  each by its own constructor, then the vptrs }
function CxgImplCopyM(cls: Integer; move: Boolean): AnsiString;
var bl, i, d, t, k, n, kd: Integer; body, ft, saveTemps: AnsiString; sz, al: Integer; sub, need: Boolean;
begin
  if move then Result := 'cximpl_move_' + CxgTag(cls) else Result := 'cximpl_copy_' + CxgTag(cls);
  if CxgProtoSeen(Result) then Exit;
  CxgNeedStruct(cls);
  ft := '(' + CxgClassPtrT(cls) + 'this, ' + CxgClassPtrT(cls) + 'src)';
  AppendString(CxgProtos, 'static void ' + Result + ft + ';' + #10);
  body := '';
  kd := 0; need := False;
  sub := CxgEhEnabled and (CtDKind[cls] <> cdkUnion) and not CxgHasVBases(cls);
  bl := CtDBases[cls];
  for i := 0 to CtListLen(bl) - 1 do
  begin
    t := CtTDecl[CtUnqual(CtBType[CtListAt(bl, i)])];
    if CxbNvDSize(t) > 0 then
      body := body + CxgCopyPartM(t, CxgPtrToBase('this', cls, t), CxgPtrToBase('src', cls, t), CxbNvDSize(t), move);
    if sub then
    begin
      if (kd > 0) and not need then need := not CxgCopyNoThrow(t, move, 0);
      if CxgNeedsDtor(t, 0) then begin Inc(kd); body := body + #1 + 'M' + CtIntS(kd) + #10; end;
    end;
  end;
  if CtDInner[cls] >= 0 then
  begin
    d := CtSFirst[CtDInner[cls]];
    while d >= 0 do
    begin
      if CtDKind[d] = cdkField then
      begin
        t := CtUnqual(CtDType[d]);
        n := 1;
        while CtTKind[t] = ctkArray do
        begin
          if CtTN[t] > 0 then n := n * CtTN[t];
          t := CtUnqual(CtTSub[t]);
        end;
        if CxsIsClassT(t) and CxsNontrivialCopy(CtTDecl[t], 0) then
        begin
          CxbSizeAlign(t, sz, al);
          if (CtTKind[CtUnqual(CtDType[d])] = ctkArray) then
          begin
            for k := 0 to n - 1 do
              body := body + CxgCopyPartM(CtTDecl[t],
                '(' + CxgClassPtrT(CtTDecl[t]) + ')this->' + CtDName[d] + ' + ' + CtIntS(k),
                '(' + CxgClassPtrT(CtTDecl[t]) + ')src->' + CtDName[d] + ' + ' + CtIntS(k), sz, move);
          end
          else
            body := body + CxgCopyPartM(CtTDecl[t], '&this->' + CtDName[d], '&src->' + CtDName[d], sz, move);
          if sub and (kd > 0) and not need then need := not CxgCopyNoThrow(CtTDecl[t], move, 0);
        end
        else if CtDTarget[d] >= 0 then
          body := body + '  this->' + CtDName[d] + ' = src->' + CtDName[d] + ';' + #10
        else if CxgEmptyField(d) then
          { no bytes to copy }
        else
          body := body + '  __builtin_memcpy(&this->' + CtDName[d] + ', &src->' + CtDName[d] +
                  ', sizeof(this->' + CtDName[d] + '));' + #10;
        if sub and CxsIsClassT(t) and CxgNeedsDtor(CtTDecl[t], 0) then
        begin Inc(kd); body := body + #1 + 'M' + CtIntS(kd) + #10; end;
      end;
      d := CtDNextInScope[d];
    end;
  end;
  if sub then
  begin
    body := CxgSubFinish(body, cls, 0, need);
    if need then body := body + '  pxx_cxx_cleanup_pop(&ehkc, 0);' + #10;
  end;
  saveTemps := CxgTemps;
  if CxbHasVptr(cls) then body := body + CxgVptrStores(cls, 'this');
  CxgTemps := saveTemps;
  AppendString(CxgFuncs, 'static void ' + Result + ft + #10 + '{' + #10 + body + '}' + #10);
end;

{ default initialization of a cls object at addr }
function CxgDefaultInit(cls: Integer; const addr: AnsiString): AnsiString;
var c, i, ftMark: Integer; nm, pro, saveTemps, saveBody, dt: AnsiString; saveN: Integer; subNeed: Boolean;
begin
  if CxsHasUserCtor(cls) then
  begin
    c := CxsConstructNode(CtDTok[cls], cls, CtList(0), True);
    Result := CxgConstructInto(c, addr);
    Exit;
  end;
  nm := 'cximpl_ctor_' + CxgTag(cls);
  Result := nm + '(' + addr + ')';
  if CxgProtoSeen(nm) then Exit;
  CxgNeedStruct(cls);
  AppendString(CxgProtos, 'static void ' + nm + '(' + CxgClassPtrT(cls) + 'this);' + #10);
  saveTemps := CxgTemps; saveBody := CxgBody; saveN := CxgTempN;
  CxgTemps := ''; CxgTempN := 0;
  ftMark := CxgFTN;
  pro := CxgCtorPrologue(-cls - 2, -1);
  subNeed := CxgSubNeed;
  pro := CxgSubFinish(pro, cls, CxgSubMode, subNeed);
  if subNeed then pro := pro + '  pxx_cxx_cleanup_pop(&ehkc, 0);' + #10;
  { the member initializers' full-expression temporaries (the allocator of
    `std::string breakMode = "never"`) are this function's locals: their
    destructors end it. Left on the list, the caller's statement
    destroyed them, naming a t0 it does not have (cmake's
    dap::ExceptionInfoResponse, cmDebuggerExceptionManager.cxx) }
  dt := '';
  for i := CxgFTN - 1 downto ftMark do
    dt := dt + '  ' + CxgFTDtor(i) + ';' + #10;
  if CxgFTN > ftMark then CxgFTN := ftMark;
  AppendString(CxgFuncs, 'static void ' + nm + '(' + CxgClassPtrT(cls) + 'this)' + #10 + '{' + #10 +
              CxgTemps + pro + dt + '}' + #10);
  CxgTemps := saveTemps; CxgBody := saveBody; CxgTempN := saveN;
end;

{ ---------------------------------------------------------------- definitions }

{ the access path from the object to field f when f lies inside the
  anonymous member field top (`__anon_7.flag_word`, nested ones
  `__anon_7.__anon_9.x`), or '' }
function CxgAnonPath(f, top, depth: Integer): AnsiString;
var u, af: Integer;
begin
  Result := '';
  if (f < 0) or (depth > 16) or (CtDScope[f] < 0) then Exit;
  u := CtSOwner[CtDScope[f]];
  if u < 0 then Exit;
  af := CpAnonMemberField(u);
  if af < 0 then Exit;
  if af = top then Result := CtDName[af] + '.' + CtDName[f]
  else begin
    Result := CxgAnonPath(af, top, depth + 1);
    if Result <> '' then Result := Result + '.' + CtDName[f];
  end;
end;

{ the destructions of the full-expression temporaries made since mark, as
  prologue lines; they are no longer pending }
function CxgTakeTemps(mark: Integer): AnsiString;
var i: Integer;
begin
  Result := '';
  for i := CxgFTN - 1 downto mark do Result := Result + '  ' + CxgFTDtor(i) + ';' + #10;
  if CxgFTN > mark then CxgFTN := mark;
end;

{ a constructor's prologue: bases, vptrs, then members in declaration order
  (f = -cls-2: the implicit default constructor of cls). Each
  mem-initializer is a full-expression: its temporaries die after it.
  `D (C t) : B (std::move (t), 0)` (B (C, int)) never destroyed the C its
  parameter was made from: llvm unique_function's callable, moved into
  UniqueFunctionBase (CallableT Callable, ...) by value, leaked a
  destruction (UniqueFunctionTest.MovedFromStateIsDestroyedCorrectly) }
function CxgCtorPrologue(f, body: Integer): AnsiString;
var cls, l, i, mi, bl, b, bt, d, t, found, mode, c, vk, vd, off, sThis, sCv, mk: Integer; s, line, path: AnsiString; cnt: Int64;
    kd: Integer; sub, need: Boolean; vars: AnsiString;

  { the variant member m, at this->path, is built: a throw from here on
    destroys it, though the class's destructor does not
    ([except.ctor]/3; the field of cls it is in or is: fd) }
  procedure SubVariant(m, fd: Integer; const path: AnsiString);
  var vt, ve: Integer; vn: Int64; call: AnsiString;
  begin
    vt := CtUnqual(CtDType[m]);
    if CxsIsClassT(vt) then
    begin
      if not CxgNeedsDtor(CtTDecl[vt], 0) then Exit;
      call := CxgDtorCall(CtTDecl[vt], '&this->' + path);
    end
    else
    begin
      ve := CxgArrElem(vt, vn);
      if ve < 0 then Exit;
      if not CxgNeedsDtor(ve, 0) then Exit;
      call := CxgArrDtor(ve) + '((' + CxgClassPtrT(ve) + ')this->' + path + ', ' + CtIntS(vn) + ')';
    end;
    vars := vars + CtIntS(fd) + ':' + call + #10;
    Inc(kd);
    s := s + #1 + 'M' + CtIntS(kd) + #10;
  end;

  { a base (from initializer node n, else default-constructed) is built }
  procedure SubBase(bc, n: Integer);
  begin
    if not sub then Exit;
    if (kd > 0) and not need then
    begin
      if n >= 0 then need := not CxgEhNoThrow(n, 0) else need := not CxgEhDefaultNoThrow(bc, 0);
    end;
    if CxgNeedsDtor(bc, 0) then
    begin
      Inc(kd);
      s := s + #1 + 'M' + CtIntS(kd) + #10;
    end;
  end;

begin
  mode := CxgCtorMode;
  CxgCtorMode := 0;   { consumed: a class constructed meanwhile has its own }
  s := '';
  kd := 0; need := False; vars := '';
  CxgSubNeed := False; CxgSubMode := 0; CxgSubVars := '';
  if f >= 0 then cls := CxsMemberScopeClass(f) else cls := -f - 2;
  { a constructor that cannot throw (or may not: terminate) needs no
    cleanup }
  sub := CxgEhEnabled and ((f < 0) or not CxgEhNothrowFn(f));
  l := -1;
  if (body >= 0) and (CtNKind[body] = cnkCompound) and (CtNList[body] >= 0) then l := CxsKids(CtNList[body]);
  { a delegating constructor (P(int a) : P(a, 1)): the target constructs
    the whole object, bases, vptrs and members included (it was dropped:
    the prologue matched mem-initializers to bases and members only) }
  for i := 0 to CtListLen(l) - 1 do
  begin
    mi := CtListAt(l, i);
    if (CtNType2[mi] >= 0) and (CtNA[mi] >= 0) and CxsIsClassT(CtUnqual(CtNType2[mi])) and
       (CtTDecl[CtUnqual(CtNType2[mi])] = cls) then
    begin
      mk := CxgFTN;
      Result := '  ' + CxgConstructInto(CtNA[mi], 'this') + ';' + #10;
      Result := Result + CxgTakeTemps(mk);
      if sub and CxgNeedsDtor(cls, 0) and not CxgEhNoThrow(body, 0) then
      begin
        Result := Result + #1 + 'D' + #10;
        CxgSubNeed := True;
      end;
      Exit;
    end;
  end;
  if CxgHasVBases(cls) then begin if mode = 0 then mode := 1; end else mode := 0;
  if mode = 1 then
  begin
    { the complete object: its virtual bases first, each once, where the
      complete layout puts them }
    c := CxbClass(cls);
    for vk := 0 to CxaListLen(CxaCVBases[c]) - 1 do
    begin
      vd := CxbClsOfCxa[CxaListAt(CxaCVBases[c], vk)];
      if vd < 0 then Continue;
      found := -1;
      for i := 0 to CtListLen(l) - 1 do
      begin
        mi := CtListAt(l, i);
        if (CtNType2[mi] >= 0) and CxsIsClassT(CtUnqual(CtNType2[mi])) and (CtTDecl[CtUnqual(CtNType2[mi])] = vd) then
          found := mi;
      end;
      off := CxbVBaseOffset(cls, vd);
      if found >= 0 then found := CtNA[found];
      mk := CxgFTN;
      line := CxgConstructBase(found, vd, '((' + CxgClassPtrT(vd) + ')((char *)this + ' + CtIntS(off) + '))',
                               CxgVttArg(cls, vd, off, 1));
      if line <> '' then s := s + '  ' + line + ';' + #10;
      s := s + CxgTakeTemps(mk);
      SubBase(vd, found);
    end;
  end;
  bl := CtDBases[cls];
  for b := 0 to CtListLen(bl) - 1 do
  begin
    bt := CtUnqual(CtBType[CtListAt(bl, b)]);
    if (mode <> 0) and CtBVirtual[CtListAt(bl, b)] then Continue;   { built by the complete object }
    found := -1;
    for i := 0 to CtListLen(l) - 1 do
    begin
      mi := CtListAt(l, i);
      if (CtNType2[mi] >= 0) and (CtUnqual(CtNType2[mi]) = bt) then found := mi;
    end;
    if found >= 0 then found := CtNA[found];
    mk := CxgFTN;
    line := CxgConstructBase(found, CtTDecl[bt], CxgPtrToBase('this', cls, CtTDecl[bt]),
                             CxgVttArg(cls, CtTDecl[bt], CtBOffset[CtListAt(bl, b)], mode));
    if line <> '' then s := s + '  ' + line + ';' + #10;
    s := s + CxgTakeTemps(mk);
    SubBase(CtTDecl[bt], found);
  end;
  if mode = 2 then s := s + CxgVttVptrStores(cls)
  else if CxbHasVptr(cls) then s := s + CxgVptrStores(cls, 'this');
  if CtDInner[cls] >= 0 then
  begin
    d := CtSFirst[CtDInner[cls]];
    while d >= 0 do
    begin
      if CtDKind[d] = cdkField then
      begin
        found := -1;
        for i := 0 to CtListLen(l) - 1 do
        begin
          mi := CtListAt(l, i);
          if CtNDecl[mi] = d then found := mi;
        end;
        t := CtUnqual(CtDType[d]);
        line := '';
        mk := CxgFTN;
        if (found >= 0) and (CtNA[found] >= 0) then
        begin
          if CtNKind[CtNA[found]] = cnkConstruct then line := CxgConstructInto(CtNA[found], '&this->' + CtDName[d])
          else if CtIsRef(CtDType[d]) then line := 'this->' + CtDName[d] + ' = ' + CxgExpr(CtNA[found])
          else if (CtTKind[CtUnqual(CtDType[d])] = ctkArray) and (CtNKind[CtNA[found]] = cnkInitList) then
            { `Big() : v{1, 2, 3, 4}`: C cannot assign an array; copy the
              compound literal (which zero-fills what the list leaves out) }
            line := '__builtin_memcpy(this->' + CtDName[d] + ', ' + CxgExpr(CtNA[found]) +
                    ', sizeof(this->' + CtDName[d] + '))'
          else if CxgEmptyField(d) then line := '(void)(' + CxgExpr(CtNA[found]) + ')'
          else line := 'this->' + CtDName[d] + ' = ' + CxgExpr(CtNA[found]);
        end
        else if (found < 0) and ((CtDBody[d] >= 0) or
                ((CtDPattern[d] >= 0) and (CtDKind[CtDPattern[d]] = cdkField) and
                 (CtDBody[CtDPattern[d]] >= 0) and CxtInstantiateFunc(d) and (CtDBody[d] >= 0))) then
        begin
          { a default member initializer (a class template instance's from
            its pattern's, under the instance's arguments) }
          if not CxsIsDone(CtDBody[d]) then
          begin
            CxsScope := CtDInner[cls];
            { in the constructor: `this` is cls's (&_M_single_bucket) }
            sThis := CxsThisCls; sCv := CxsThisCv;
            CxsThisCls := cls; CxsThisCv := 0;
            CtDBody[d] := CxsInit(d, 1, CtDBody[d], CtDTok[d]);
            CxsThisCls := sThis; CxsThisCv := sCv;
          end;
          if CtNKind[CtDBody[d]] = cnkConstruct then line := CxgConstructInto(CtDBody[d], '&this->' + CtDName[d])
          else if (CtTKind[CtUnqual(CtDType[d])] = ctkArray) and (CtNKind[CtDBody[d]] = cnkInitList) then
            line := '__builtin_memcpy(this->' + CtDName[d] + ', ' + CxgExpr(CtDBody[d]) +
                    ', sizeof(this->' + CtDName[d] + '))'
          else if CxgEmptyField(d) then line := '(void)(' + CxgExpr(CtDBody[d]) + ')'
          else line := 'this->' + CtDName[d] + ' = ' + CxgExpr(CtDBody[d]);
        end
        { a union's members the constructor does not name are not
          initialized ([class.base.init]/9.2: std::variant's
          _Variadic_union() : _M_rest() leaves _M_first, which has no
          default constructor, alone) }
        else if CtDKind[cls] = cdkUnion then
          line := ''
        else if CxsIsClassT(t) and CxgNeedsCtor(CtTDecl[t], 0) then
          line := CxgDefaultInit(CtTDecl[t], '&this->' + CtDName[d])
        else if (CxgArrElem(t, cnt) >= 0) and CxgNeedsCtor(CxgArrElem(t, cnt), 0) then
          line := CxgArrCtor(CxgArrElem(t, cnt)) + '((' + CxgClassPtrT(CxgArrElem(t, cnt)) + ')this->' +
                  CtDName[d] + ', 0, ' + CtIntS(cnt) + ')';
        if line <> '' then s := s + '  ' + line + ';' + #10;
        s := s + CxgTakeTemps(mk);
        if sub then
        begin
          if (kd > 0) and (line <> '') and not need then
          begin
            if (found >= 0) and (CtNA[found] >= 0) then need := not CxgEhNoThrow(CtNA[found], 0)
            else if (found < 0) and (CtDBody[d] >= 0) then need := not CxgEhNoThrow(CtDBody[d], 0)
            else if CxsIsClassT(t) then need := not CxgEhDefaultNoThrow(CtTDecl[t], 0)
            else need := not CxgEhDefaultNoThrow(CxgArrElem(t, cnt), 0);
          end;
          if CtDKind[cls] = cdkUnion then
          begin
            if line <> '' then SubVariant(d, d, CtDName[d]);
          end
          else if (CxsIsClassT(t) and CxgNeedsDtor(CtTDecl[t], 0)) or
             ((CxgArrElem(t, cnt) >= 0) and CxgNeedsDtor(CxgArrElem(t, cnt), 0)) then
          begin
            Inc(kd);
            s := s + #1 + 'M' + CtIntS(kd) + #10;
          end;
        end;
        { mem-initializers of fields inside this anonymous union or struct
          member (`usage_info () : flag_word (0)`): through its path }
        for i := 0 to CtListLen(l) - 1 do
        begin
          mi := CtListAt(l, i);
          if (CtNType2[mi] >= 0) or (CtNDecl[mi] < 0) or (CtNA[mi] < 0) or (CtNDecl[mi] = d) then Continue;
          line := CxgAnonPath(CtNDecl[mi], d, 0);
          if line = '' then Continue;
          path := line;
          mk := CxgFTN;
          if CtNKind[CtNA[mi]] = cnkConstruct then line := CxgConstructInto(CtNA[mi], '&this->' + line)
          else line := 'this->' + line + ' = ' + CxgExpr(CtNA[mi]);
          s := s + '  ' + line + ';' + #10;
          s := s + CxgTakeTemps(mk);
          if sub and (kd > 0) and not need then need := not CxgEhNoThrow(CtNA[mi], 0);
          if sub then SubVariant(CtNDecl[mi], d, path);
        end;
      end;
      d := CtDNextInScope[d];
    end;
  end;
  if sub and (kd > 0) and not need and (body >= 0) then need := not CxgEhNoThrow(body, 0);
  CxgSubNeed := need;   { last: the constructions above emit others }
  CxgSubMode := mode;
  CxgSubVars := vars;
  Result := s;
end;

{ a destructor's epilogue: members in reverse, then bases }
function CxgDtorEpilogue(cls: Integer): AnsiString;
var items: array of Integer; c, i, d, t, bl, mode, vk, vd, off: Integer; s: AnsiString; cnt: Int64;
    parts: array of AnsiString; np: Integer; cs: Boolean; vars: AnsiString;

  procedure Part(const x: AnsiString);
  begin
    if np >= Length(parts) then SetLength(parts, np * 2 + 8);
    parts[np] := x;
    Inc(np);
  end;

  { the variant members in field fd, last built first }
  procedure Variants(fd: Integer);
  var e, b, c2: Integer; pre: AnsiString;
  begin
    pre := CtIntS(fd) + ':';
    e := Length(vars);
    while e > 0 do
    begin
      b := e - 1;
      while (b > 0) and (vars[b] <> #10) do Dec(b);
      c2 := Length(pre);
      if Copy(vars, b + 1, c2) = pre then Part(Copy(vars, b + 1 + c2, e - b - 1 - c2));
      e := b;
    end;
  end;

begin
  cs := CxgSubCase;
  CxgSubCase := False;
  vars := '';
  if cs then begin vars := CxgSubVars; CxgSubVars := ''; end;
  np := 0;
  mode := CxgCtorMode;
  CxgCtorMode := 0;
  if CxgHasVBases(cls) then begin if mode = 0 then mode := 1; end else mode := 0;
  s := '';
  c := 0;
  SetLength(items, 8);
  { a union's destructor destroys no member: the program destroys the
    active one itself (gcc's value_range::buffer_type has an empty
    ~buffer_type () and destroys m_vrange by hand; destroying every
    member freed the storage of the inactive ones) }
  if (CtDInner[cls] >= 0) and ((CtDKind[cls] <> cdkUnion) or (vars <> '')) then
  begin
    d := CtSFirst[CtDInner[cls]];
    while d >= 0 do
    begin
      if CtDKind[d] = cdkField then
      begin
        if c >= Length(items) then SetLength(items, c * 2);
        items[c] := d;
        Inc(c);
      end;
      d := CtDNextInScope[d];
    end;
  end;
  for i := c - 1 downto 0 do
  begin
    if vars <> '' then Variants(items[i]);
    if CtDKind[cls] = cdkUnion then Continue;
    t := CtUnqual(CtDType[items[i]]);
    if CxsIsClassT(t) and CxgNeedsDtor(CtTDecl[t], 0) then
      Part(CxgDtorCall(CtTDecl[t], '&this->' + CtDName[items[i]]))
    else if (CxgArrElem(t, cnt) >= 0) and CxgNeedsDtor(CxgArrElem(t, cnt), 0) then
      Part(CxgArrDtor(CxgArrElem(t, cnt)) + '((' + CxgClassPtrT(CxgArrElem(t, cnt)) + ')this->' +
           CtDName[items[i]] + ', ' + CtIntS(cnt) + ')');
  end;
  bl := CtDBases[cls];
  for i := CtListLen(bl) - 1 downto 0 do
  begin
    t := CtUnqual(CtBType[CtListAt(bl, i)]);
    if (mode <> 0) and CtBVirtual[CtListAt(bl, i)] then Continue;   { the complete object's, below }
    if CxsIsClassT(t) and CxgNeedsDtor(CtTDecl[t], 0) then
      Part(CxgDestroyBase(CtTDecl[t], CxgPtrToBase('this', cls, CtTDecl[t]),
                          CxgVttArg(cls, CtTDecl[t], CtBOffset[CtListAt(bl, i)], mode)));
  end;
  if mode = 1 then
  begin
    { the complete object: its virtual bases last, in reverse order }
    c := CxbClass(cls);
    for vk := CxaListLen(CxaCVBases[c]) - 1 downto 0 do
    begin
      vd := CxbClsOfCxa[CxaListAt(CxaCVBases[c], vk)];
      if (vd < 0) or not CxgNeedsDtor(vd, 0) then Continue;
      off := CxbVBaseOffset(cls, vd);
      Part(CxgDestroyBase(vd, '((' + CxgClassPtrT(vd) + ')((char *)this + ' + CtIntS(off) + '))',
                          CxgVttArg(cls, vd, off, 1)));
    end;
  end;
  { with labels, `case k:` starts at the k-th one built and falls through }
  for i := 0 to np - 1 do
  begin
    if cs then s := s + '  case ' + CtIntS(np - i) + ':' + #10;
    s := s + '  ' + parts[i] + ';' + #10;
  end;
  Result := s;
end;

{ void cxeh_sub<mode>_T(void *v): destroy the first q->i subobjects with a
  destructor of a cls object under construction, last first }
function CxgSubUnwind(cls, mode: Integer): AnsiString;
var epi, saveBody, vtt: AnsiString;
begin
  Result := 'cxeh_sub' + CtIntS(mode) + '_' + CxgTag(cls);
  if CxgSubVars <> '' then
  begin
    { this constructor's own }
    Inc(CxgSubVarN);
    Result := Result + '_v' + CtIntS(CxgSubVarN);
  end;
  if not CxgProtoSeen('struct cxehsub') then
    AppendString(CxgProtos, 'struct cxehsub { void *p; void **v; int i; };' + #10);
  if CxgProtoSeen(Result) then Exit;
  CxgNeedStruct(cls);
  AppendString(CxgProtos, 'static void ' + Result + '(void *v);' + #10);
  saveBody := CxgBody;
  CxgCtorMode := mode;
  CxgSubCase := True;
  epi := CxgDtorEpilogue(cls);
  CxgBody := saveBody;
  if mode = 2 then vtt := '  void **vtt = q->v;' + #10 else vtt := '';
  AppendString(CxgFuncs, 'static void ' + Result + '(void *v)' + #10 + '{' + #10 +
              '  struct cxehsub *q = (struct cxehsub *)v;' + #10 +
              '  ' + CxgClassPtrT(cls) + 'this = (' + CxgClassPtrT(cls) + ')q->p;' + #10 + vtt +
              '  switch (q->i) {' + #10 + epi + '  }' + #10 + '}' + #10);
end;

{ the implicit base-object destructor of a class with virtual bases }
function CxgImplDtor2(cls: Integer): AnsiString;
var epi, saveBody: AnsiString;
begin
  Result := 'cximpl_dtor2_' + CxgTag(cls);
  if CxgProtoSeen(Result) then Exit;
  CxgNeedStruct(cls);
  AppendString(CxgProtos, 'static void ' + Result + '(' + CxgClassPtrT(cls) + 'this, void **vtt);' + #10);
  saveBody := CxgBody;
  CxgCtorMode := 2;
  epi := CxgDtorEpilogue(cls);
  CxgBody := saveBody;
  AppendString(CxgFuncs, 'static void ' + Result + '(' + CxgClassPtrT(cls) + 'this, void **vtt)' + #10 + '{' + #10 +
              epi + '}' + #10);
end;

{ an implicit destructor: members and bases }
procedure CxgImplDtor(cls: Integer);
var s, saveBody: AnsiString;
begin
  CxgNeedStruct(cls);
  AppendString(CxgProtos, 'static void cximpl_dtor_' + CxgTag(cls) + '(struct ' + CxgTag(cls) + ' *this);' + #10);
  s := 'static void cximpl_dtor_' + CxgTag(cls) + '(struct ' + CxgTag(cls) + ' *this)' + #10 + '{' + #10;
  saveBody := CxgBody;
  s := s + CxgDtorEpilogue(cls) + '}' + #10;
  CxgBody := saveBody;
  AppendString(CxgFuncs, s);
end;

{ the local every return statement of body names, if there is one }
procedure CxgNrvoScan(n: Integer; var d: Integer; var ok: Boolean; depth: Integer);
var k, e: Integer;
begin
  if (n < 0) or not ok or (depth > 400) then Exit;
  if CtNKind[n] = cnkReturn then
  begin
    e := CxgStripSame(CtNA[n]);
    { an implicit copy of a name: the name }
    if (e >= 0) and (CtNKind[e] = cnkConstruct) and (CtNKid[e] >= 0) and (CtNNext[CtNKid[e]] < 0) then
    begin
      k := CtNKid[e];
      while (CtNKind[k] = cnkCast) and (CtNA[k] >= 0) do k := CtNA[k];
      if CtNKind[k] = cnkName then e := k;
    end;
    if (e < 0) or (CtNKind[e] <> cnkName) or (CtNDecl[e] < 0) or (CtDKind[CtNDecl[e]] <> cdkVar) or
       ((CtDFlags[CtNDecl[e]] and (cdfStatic or cdfExtern)) <> 0) or
       (CxgVarName(CtNDecl[e]) <> CxgLocalName(CtNDecl[e])) or
       (CtUnqual(CtDType[CtNDecl[e]]) <> CtUnqual(CtTSub[CtDType[CxsFn]])) then
    begin
      ok := False;
      Exit;
    end;
    if (d >= 0) and (d <> CtNDecl[e]) then begin ok := False; Exit; end;
    d := CtNDecl[e];
    Exit;
  end;
  if CtNKind[n] = cnkLambda then Exit;
  CxgNrvoScan(CtNA[n], d, ok, depth + 1);
  CxgNrvoScan(CtNB[n], d, ok, depth + 1);
  CxgNrvoScan(CtNC[n], d, ok, depth + 1);
  k := CtNKid[n];
  while k >= 0 do
  begin
    CxgNrvoScan(k, d, ok, depth + 1);
    k := CtNNext[k];
  end;
end;

{ s with every mark m replaced by r }
function CxgSubstMark(const s, m, r: AnsiString): AnsiString;
var rest: AnsiString; i: Integer;
begin
  Result := '';
  rest := s;
  i := Pos(m, rest);
  while i > 0 do
  begin
    Result := Result + Copy(rest, 1, i - 1) + r;
    rest := Copy(rest, i + Length(m), Length(rest));
    i := Pos(m, rest);
  end;
  Result := Result + rest;
end;

{ The unit-wide output strings, spilled in pieces. Appending to one string
  of tens of MB reallocated it at every append to a block a little larger
  than the one just freed, and the freed blocks were never reused:
  OpenMPDecompositionTest.cpp's 1 GB of live data took 6 GB of heap,
  5 GB of it free, and the unit ran out of memory. CxgSpillAll moves each
  of these (append-only until the end) into a list of ~1 MB pieces at every
  function; CxgUnspill joins a list and its tail with one allocation. }
var CxgSpillK: array[0..3] of array of AnsiString;
    CxgSpillN: array[0..3] of Integer;

procedure CxgSpill1(k: Integer; var buf: AnsiString);
begin
  if Length(buf) < 1048576 then Exit;
  if CxgSpillN[k] >= Length(CxgSpillK[k]) then SetLength(CxgSpillK[k], CxgSpillN[k] * 2 + 16);
  CxgSpillK[k][CxgSpillN[k]] := buf;
  Inc(CxgSpillN[k]);
  buf := '';
end;

procedure CxgSpillAll;
begin
  CxgSpill1(0, CxgFwd);
  CxgSpill1(1, CxgTypes);
  CxgSpill1(2, CxgProtos);
  CxgSpill1(3, CxgFuncs);
end;

function CxgUnspill(k: Integer; const buf: AnsiString): AnsiString;
var i, n, at: Integer;
begin
  n := Length(buf);
  for i := 0 to CxgSpillN[k] - 1 do n := n + Length(CxgSpillK[k][i]);
  SetLength(Result, n);
  at := 1;
  for i := 0 to CxgSpillN[k] - 1 do
  begin
    if Length(CxgSpillK[k][i]) > 0 then Move(CxgSpillK[k][i][1], Result[at], Length(CxgSpillK[k][i]));
    at := at + Length(CxgSpillK[k][i]);
    CxgSpillK[k][i] := '';
  end;
  if Length(buf) > 0 then Move(buf[1], Result[at], Length(buf));
  CxgSpillN[k] := 0;
end;

procedure CxgFunction(f: Integer);
var body, saveTempN, saveCleanN, cls, saveNrvo, saveFTN: Integer; saveNrvoEh: Boolean; saveBody, saveTemps, saveIndent, head, pro, epi, nm, tail: AnsiString;
    pro1, epi1, sig, eh, body1, vars: AnsiString; hv, saveOn, saveTry, saveTail, saveGoto, need: Boolean; m1, i: Integer;
    saveFn: Integer; saveSret, ok, inTry: Boolean; ehl: Integer;
begin
  inTry := False;
  CxgSpillAll;
  { the key function's unit emits its class's vtable (and type_info) even
    when nothing here uses them: read-md.cc defines
    noop_reader::handle_unknown_directive and constructs no noop_reader,
    and the generators that do had `vtable for noop_reader` undefined }
  if (CtDScope[f] >= 0) and (CtSKind[CtDScope[f]] = cskClass) then
  begin
    cls := CtSOwner[CtDScope[f]];
    { so does an explicit instantiation definition's, key function or not:
      llvm CommandLine.cpp's `template class opt<int>;` constructs no
      opt<int>, and every SupportTests unit naming its vtable found none }
    if (cls >= 0) and CxgVtHome(cls) and
       ((CxgKeyFunction(cls) = f) or ((CtDFlags[cls] and cdfExplicitInst) <> 0)) then CxgVtable(cls);
  end;
  body := CtDBody[f];
  saveBody := CxgBody; saveTemps := CxgTemps; saveIndent := CxgIndent;
  saveTempN := CxgTempN; saveCleanN := CxgCleanN;
  saveFn := CxsFn;
  CxsFn := f;
  CxgBody := '';
  CxgTemps := '';
  CxgTempN := 0;
  CxgCleanN := 0;
  CxgIndent := '  ';
  saveSret := CxgSret; saveNrvo := CxgNrvo; saveFTN := CxgFTN; saveNrvoEh := CxgNrvoEh;
  CxgNrvoEh := False;
  CxgFTN := 0;
  CxgSret := not CxgIsCtor(f) and not CxgIsDtor(f) and not CtIsRef(CtTSub[CtDType[f]]) and CxgByRef(CtTSub[CtDType[f]]);
  CxgNrvo := -1;
  if CxgSret then
  begin
    ok := True;
    CxgNrvoScan(body, CxgNrvo, ok, 0);
    if not ok then CxgNrvo := -1;
  end;
  { the noexcept guard's frame goes before a constructor's prologue: a
    member's or base's constructor that throws (HasThrower () noexcept,
    with a member whose constructor throws) ran before the guard and the
    exception left the noexcept constructor ([except.spec]/5: terminate) }
  ehl := Length(CxgBody);
  CxgEhFuncEnter(f);
  eh := Copy(CxgBody, ehl + 1, Length(CxgBody) - ehl);
  SetLength(CxgBody, ehl);
  if CxsMemberScopeClass(f) >= 0 then CxgNeedStruct(CxsMemberScopeClass(f));
  pro := '';
  epi := '';
  cls := CxsMemberScopeClass(f);
  hv := (CxgIsCtor(f) or CxgIsDtor(f)) and CxgHasVBases(cls);
  pro1 := ''; epi1 := '';
  saveOn := CxgSubOn; saveTry := CxgSubInTry; saveTail := CxgDtorTail; saveGoto := CxgDtorGoto;
  CxgSubOn := False; CxgSubInTry := False; CxgDtorTail := False; CxgDtorGoto := False;
  if CxgIsCtor(f) then
  begin
    need := False;
    if hv then begin CxgCtorMode := 2; pro := CxgCtorPrologue(f, body); need := CxgSubNeed; CxgCtorMode := 1; end;
    pro1 := CxgCtorPrologue(f, body);
    need := need or CxgSubNeed;
    m1 := CxgSubMode;
    vars := CxgSubVars;
    pro1 := CxgSubFinish(pro1, cls, m1, need);
    { (both flavours have the cleanup or neither: they share the body) }
    CxgSubVars := '';
    if hv then begin CxgSubVars := vars; pro := CxgSubFinish(pro, cls, 2, need); end else pro := pro1;
    CxgSubOn := need;
    CxgSubInTry := (CtNKind[body] = cnkCompound) and (CtNKid[body] >= 0) and
                   (CtNKind[CtNKid[body]] = cnkTry) and (CtNIVal[CtNKid[body]] = 1);
    inTry := CxgSubInTry;
  end;
  if CxgIsDtor(f) then
  begin
    if hv then begin CxgCtorMode := 2; epi := CxgDtorEpilogue(cls); CxgCtorMode := 1; end;
    epi1 := CxgDtorEpilogue(cls);
    if not hv then epi := epi1;
    if CxbHasVptr(cls) then
    begin
      pro1 := CxgVptrStores(cls, 'this');
      if hv then pro := CxgVttVptrStores(cls) else pro := pro1;
    end;
  end;
  CxgDtorTail := (epi <> '') or (epi1 <> '');
  if CtNKind[body] = cnkCompound then
  begin
    CxgBlock(body, '');
  end
  else
    CxgStmt(body);
  if CxgSubOn and not inTry then CxgLine('pxx_cxx_cleanup_pop(&ehkc, 0);');
  if CxgEhEnabled then
  begin
    tail := CxgEhFuncTail(f);
    if tail <> '' then CxgLine(tail);
  end;
  if CxgDtorGoto then CxgLine('cxd_tail: ;');
  body1 := CxgBody;
  if CxgIsDtor(f) and (Pos(#1 + 'E', CxgBody) > 0) then
  begin
    CxgBody := CxgSubstMark(CxgBody, #1 + 'E', epi);
    body1 := CxgSubstMark(body1, #1 + 'E', epi1);
  end;
  if inTry then
  begin
    { the prologue inside the function try block: a line of its own }
    i := Pos(#1 + 'P', CxgBody);
    body1 := Copy(CxgBody, 1, i - 1) + #10 + pro1 + Copy(CxgBody, i + 2, Length(CxgBody));
    CxgBody := Copy(CxgBody, 1, i - 1) + #10 + pro + Copy(CxgBody, i + 2, Length(CxgBody));
    pro := ''; pro1 := '';
  end;
  CxgSubOn := saveOn; CxgSubInTry := saveTry; CxgDtorTail := saveTail; CxgDtorGoto := saveGoto;
  if CxgIsCtor(f) then nm := CxgFnName(f, '2')
  else if CxgIsDtor(f) then nm := CxgFnName(f, '2')
  else nm := CxgFnName(f, '');
  head := CxgStorage(f);
  if head = 'extern ' then head := '';
  if hv then sig := CxgVttSig(CxgSignature(f, nm, True)) else sig := CxgSignature(f, nm, True);
  AppendString(CxgFuncs, head + sig + #10 + '{' + #10 + CxgTemps + eh + pro +
              CxgBody);
  if epi <> '' then
  begin
    { a destructor's own body ran; then members and bases }
    AppendString(CxgFuncs, epi);
  end;
  AppendString(CxgFuncs, '}' + #10);
  if hv then
  begin
    { a class with virtual bases: the complete-object flavour is a function
      of its own, the same body between the complete prologue and epilogue }
    AppendString(CxgProtos, head + CxgVttSig(CxgSignature(f, nm, False)) + ';' + #10);
    CxgNeedProto(f, '1');
    AppendString(CxgFuncs, head + CxgSignature(f, CxgFnName(f, '1'), True) + #10 + '{' + #10 + CxgTemps +
                eh + pro1 + body1 + epi1 + '}' + #10);
  end
  else if CxgIsCtor(f) or CxgIsDtor(f) then
  begin
    { the complete-object flavour: the base one (no virtual bases) }
    AppendString(CxgProtos, head + CxgSignature(f, nm, False) + ';' + #10);
    CxgNeedProto(f, '1');
    AppendString(CxgFuncs, head + CxgSignature(f, CxgFnName(f, '1'), True) + #10 + '{' + #10 + '  ' + nm + '(this');
    body := CtSFirst[CtDInner[f]];
    while body >= 0 do
    begin
      if CtDKind[body] = cdkParam then CxgFuncs := CxgFuncs + ', ' + CxgLocalName(body);
      body := CtDNextInScope[body];
    end;
    AppendString(CxgFuncs, ');' + #10 + '}' + #10);
  end;
  CxgBody := saveBody; CxgTemps := saveTemps; CxgIndent := saveIndent;
  CxgTempN := saveTempN; CxgCleanN := saveCleanN;
  CxgSret := saveSret; CxgNrvo := saveNrvo; CxgFTN := saveFTN; CxgNrvoEh := saveNrvoEh;
  CxgEhFuncLeave(f);
  CxsFn := saveFn;
end;

{ an initializer C accepts at file scope: literals, and operators,
  casts and conditionals over them; a function's or a global's address.
  Reading a variable is not one (the C frontend took `int g = S::value;` as 0) }
{ e is a member (or constant-index element) of a null pointer constant
  cast to a class pointer, through at least one member: offsetof }
function CxgNullMemberChain(e: Integer): Boolean;
var seen: Boolean;
begin
  Result := False;
  seen := False;
  while e >= 0 do
  begin
    case CtNKind[e] of
      cnkMember: begin seen := True; e := CtNA[e]; end;
      cnkIndex:
        begin
          if (CtNDecl[e] >= 0) or (CtNB[e] < 0) or (CtNKind[CtNB[e]] <> cnkIntLit) then Exit;
          e := CtNA[e];
        end;
      cnkUnary: begin if CtNOp[e] <> '*' then Exit; e := CtNA[e]; end;
      cnkCast: e := CtNA[e];
      cnkComma: if CtNA[e] < 0 then e := CtNB[e] else Exit;
      cnkIntLit: begin Result := seen and (CtNIVal[e] = 0); Exit; end;
    else
      Exit;
    end;
  end;
end;

function CxgIsCConst(n: Integer): Boolean;
var k, d: Integer;
begin
  Result := True;
  if n < 0 then Exit;
  case CtNKind[n] of
    cnkIntLit, cnkFloatLit, cnkStrLit, cnkBoolLit, cnkCharLit, cnkSizeof, cnkNullptr: Exit;
    cnkInitList:
      begin
        { an aggregate with bases is built in place (CxgListInto) }
        if CxgListInPlace(n) >= 0 then begin Result := False; Exit; end;
        { constant when its elements are: a member built by a constructor
          call (gcc's `const modref_access_node unspecified_modref_access_node
          = {0, -1, -1, 0, ...}`, poly_int members) is dynamic
          initialization, its temporaries in the init function }
        k := CtNKid[n];
        while (k >= 0) and Result do begin Result := CxgIsCConst(k); k := CtNNext[k]; end;
        Exit;
      end;
    cnkCast:
      begin
        if CtNA[n] >= 0 then Result := CxgIsCConst(CtNA[n])
        else begin
          k := CtNKid[n];
          while (k >= 0) and Result do begin Result := CxgIsCConst(k); k := CtNNext[k]; end;
        end;
        Exit;
      end;
    cnkUnary:
      begin
        if CtNOp[n] = '&' then
        begin
          { the address of a global or a function, or of a global array's
            element at a constant index (gcc insn-output.cc's insn_data
            `&operand_data[1234]`: the table was built at run time, by an
            array assignment C does not have) }
          k := CtNA[n];
          { the classic offsetof, &((T *) 0)->m.n[2]: an address constant
            the C stage folds. Taken as dynamic, gcc's rtx_code_size
            (RTX_HDR_SIZE is offsetof (struct rtx_def, u)) was filled at
            startup, after cselib's static value_pool had read
            RTX_CODE_SIZE (VALUE) as 0: 8-byte VALUE rtxes overlapped and
            pxx-built cc1 crashed in DSE at -O1 }
          if CxgNullMemberChain(k) then Exit;
          while (k >= 0) and (CtNKind[k] = cnkIndex) and (CtNDecl[k] < 0) and (CtNKind[CtNB[k]] = cnkIntLit) do
            k := CtNA[k];
          while (k >= 0) and (CtNKind[k] = cnkCast) and (CtNA[k] >= 0) and (CtNKind[CtNA[k]] = cnkName) do
            k := CtNA[k];
          Result := (k >= 0) and (CtNKind[k] = cnkName) and (CtNDecl[k] >= 0) and
                    ((CtDKind[CtNDecl[k]] = cdkFunc) or (CtDKind[CtNDecl[k]] = cdkVar));
          if Result and (CtDKind[CtNDecl[k]] = cdkVar) and (CtDScope[CtNDecl[k]] >= 0) then
            Result := (CtSKind[CtDScope[CtNDecl[k]]] = cskNamespace) or (CtSKind[CtDScope[CtNDecl[k]]] = cskClass);
          { not through a reference: &r is the pointer r holds, read at
            start-up (`const std::string *p = &ref;` was `= &(*ref)` in the
            C data, a pointer the C stage loaded before ref was bound) }
          if Result and (CtDKind[CtNDecl[k]] = cdkVar) and CtIsRef(CtDType[CtNDecl[k]]) then
            Result := False;
          Exit;
        end;
        Result := ((CtNOp[n] = '-') or (CtNOp[n] = '+') or (CtNOp[n] = '!') or (CtNOp[n] = '~')) and
                  (CtNDecl[n] < 0) and CxgIsCConst(CtNA[n]);
        Exit;
      end;
    cnkBinary:
      begin
        { not an assignment, a comma, or an overloaded operator }
        k := Length(CtNOp[n]);
        Result := (CtNDecl[n] < 0) and (CtNOp[n] <> ',') and
                  not ((k >= 1) and (CtNOp[n][k] = '=') and (CtNOp[n] <> '==') and (CtNOp[n] <> '!=') and
                       (CtNOp[n] <> '<=') and (CtNOp[n] <> '>=')) and
                  CxgIsCConst(CtNA[n]) and CxgIsCConst(CtNB[n]);
        Exit;
      end;
    cnkCond:
      begin
        Result := CxgIsCConst(CtNA[n]) and CxgIsCConst(CtNB[n]) and CxgIsCConst(CtNC[n]);
        Exit;
      end;
    cnkName:
      begin
        d := CtNDecl[n];
        Result := (d >= 0) and ((CtDKind[d] = cdkFunc) or (CtDKind[d] = cdkEnumerator));
        { a global array, which decays to its address (insn_data's
          `.multi = output_1`, a static array of strings) }
        if not Result and (d >= 0) and (CtDKind[d] = cdkVar) and (CtDScope[d] >= 0) and
           ((CtSKind[CtDScope[d]] = cskNamespace) or (CtSKind[CtDScope[d]] = cskClass)) and
           (CtDType[d] >= 0) and (CtTKind[CtUnqual(CtDType[d])] = ctkArray) then
          Result := True;
        Exit;
      end;
    cnkDesignated: begin Result := CxgIsCConst(CtNA[n]); Exit; end;
  end;
  Result := False;
end;

{ the class of an array type's innermost elements (or -1), and how many
  elements all its dimensions hold }
function CxgArrElemCls(t: Integer; var cnt: Int64): Integer;
var u: Integer;
begin
  Result := -1;
  cnt := 1;
  u := CtUnqual(t);
  while CtTKind[u] = ctkArray do
  begin
    if CtTN[u] < 0 then Exit;
    cnt := cnt * CtTN[u];
    u := CtUnqual(CtTSub[u]);
  end;
  Result := CxsClassOf(u);
end;

{ t is a const object type (an array of const elements too) }
function CxgConstObject(t: Integer): Boolean;
begin
  Result := False;
  if (t < 0) or CtIsRef(t) then Exit;
  while CtTKind[t] = ctkArray do t := CtTSub[t];
  Result := (CtTCv[t] and CtCvConst) <> 0;
end;

{ an object of static storage duration of type t is destroyed at exit, in
  reverse order of construction ([basic.start.term]): g++ registers each
  with __cxa_atexit right after it is constructed. The destructor call goes
  in a file-scope thunk (cxsdtorN, appended to CxgGlobals) and the result is
  the statement registering it, '' when t needs no destruction. addr is the
  object's address as the thunk sees it; for a block-scope static, which the
  thunk cannot name, pass '' and the thunk reads it through a file-scope
  pointer cxsdtorNp that the caller sets first (ptrSet: that assignment).
  The handler goes in the pxx runtime's own table (__pxx_atexit,
  lib/rtl/pxxcio.pas), which the entry stub drains when main returns. A
  C++ program imports libc, and libc.so has no atexit (glibc keeps it in
  libc_nonshared.a), and glibc's __cxa_atexit list is never run by pxx's
  exit path. }
function CxgStaticDtor(t: Integer; const addr: AnsiString; var ptrSet: AnsiString): AnsiString;
var u, ec: Integer; cnt: Int64; nm, a, call: AnsiString;
begin
  Result := '';
  ptrSet := '';
  if (t < 0) or CtIsRef(t) then Exit;
  u := CtUnqual(t);
  nm := 'cxsdtor' + CtIntS(CxgSdtorN);
  a := addr;
  if a = '' then a := nm + 'p';
  if CxsIsClassT(u) then
  begin
    if not CxgNeedsDtor(CtTDecl[u], 0) then Exit;
    call := CxgDtorCall(CtTDecl[u], '((' + CxgClassPtrT(CtTDecl[u]) + ')(void *)' + a + ')');
  end
  else if CtTKind[u] = ctkArray then
  begin
    ec := CxgArrElemCls(t, cnt);
    if (ec < 0) or (cnt <= 0) or not CxgNeedsDtor(ec, 0) then Exit;
    call := CxgArrDtor(ec) + '((' + CxgClassPtrT(ec) + ')(void *)' + a + ', ' + CtIntS(cnt) + ')';
  end
  else Exit;
  Inc(CxgSdtorN);
  if CxgSdtorN = 1 then AppendString(CxgGlobals, 'int __pxx_atexit(void (*)(void));' + #10);
  if addr = '' then
  begin
    AppendString(CxgGlobals, 'static void *' + nm + 'p;' + #10);
    ptrSet := nm + 'p = (void *)';
  end;
  AppendString(CxgGlobals, 'static void ' + nm + '(void) { ' + call + '; }' + #10);
  Result := '__pxx_atexit(' + nm + ');';
  { a thread_local is destroyed when ITS thread exits ([basic.start.term]/1):
    glibc's __cxa_thread_atexit_impl list, run by the thread's own exit.
    The main thread's goes in pxx's table, which its exit path does run;
    cxtl_main is set first thing by the init function, so a thread with
    another anchor address is not main. }
  if CxgTlsNow then
  begin
    if not CxgTlsHelp then
    begin
      CxgTlsHelp := True;
      AppendString(CxgGlobals, 'static __thread char cxtl_anchor;' + #10 +
        'static char *cxtl_main;' + #10 +
        'int __cxa_thread_atexit_impl(void (*)(void *), void *, void *);' + #10 +
        'static void cxtl_atexit(void (*f)(void)) { if (!cxtl_main || &cxtl_anchor == cxtl_main) ' +
        '__pxx_atexit(f); else __cxa_thread_atexit_impl((void (*)(void *))f, 0, &cxtl_main); }' + #10);
      CxgAddInit(-1, '  cxtl_main = &cxtl_anchor;' + #10);
    end;
    Result := 'cxtl_atexit(' + nm + ');';
  end;
end;

{ a global's dynamic initialization, keyed by where it is in the source:
  [basic.start.dynamic] runs one file's initializers in definition order,
  but the work list reaches a header constant only when something uses it.
  gcc's i386-common.cc built processor_alias_table from PTA_64BIT & co
  before they were computed, so every CPU had no ISA flags and cc1 said
  "CPU you selected does not support x86-64". }
procedure CxgAddInit(key: Integer; const part: AnsiString);
begin
  if CxgInitN >= Length(CxgInitKey) then
  begin
    SetLength(CxgInitKey, CxgInitN * 2 + 16);
    SetLength(CxgInitPart, CxgInitN * 2 + 16);
  end;
  CxgInitKey[CxgInitN] := key;
  CxgInitPart[CxgInitN] := part;
  Inc(CxgInitN);
end;

{ is lvalue n a C address constant: a variable of static storage, a
  member of one, an element of a static array at a constant index? A
  reference bound to it is constant-initialized ([basic.start.static]/2),
  before any dynamic initialization reads it }
function CxgConstAddrLv(n: Integer): Boolean;
var d, a: Integer; v: Int64;
begin
  Result := False;
  if n < 0 then Exit;
  case CtNKind[n] of
    cnkName:
      begin
        d := CtNDecl[n];
        Result := (d >= 0) and (CtDKind[d] = cdkVar) and (CtDScope[d] >= 0) and
                  ((CtSKind[CtDScope[d]] = cskNamespace) or (CtSKind[CtDScope[d]] = cskClass)) and
                  (CtDType[d] >= 0) and not CtIsRef(CtDType[d]) and
                  ((CtDFlags[d] and cdfThreadLocal) = 0);
      end;
    cnkMember:
      begin
        d := CtNDecl[n];
        Result := (CtNIVal[n] = 0) and (d >= 0) and (CtDKind[d] = cdkField) and
                  (CtDType[d] >= 0) and not CtIsRef(CtDType[d]) and CxgConstAddrLv(CtNA[n]);
      end;
    cnkIndex:
      begin
        a := CtNA[n];
        { through the array-to-pointer conversion, to the array itself }
        while (a >= 0) and (CtNKind[a] = cnkCast) and (CtNA[a] >= 0) and
              not ((CtNType[a] >= 0) and (CtTKind[CtUnqual(CtNonRef(CtNType[a]))] = ctkArray)) do
          a := CtNA[a];
        Result := (CtNDecl[n] < 0) and (a >= 0) and (CtNB[n] >= 0) and CxeEval(CtNB[n], v) and
                  (CtNType[a] >= 0) and (CtTKind[CtUnqual(CtNonRef(CtNType[a]))] = ctkArray) and
                  CxgConstAddrLv(a);
      end;
    cnkCast:
      { only a cast that changes nothing but cv (a derived-to-base one may
        go through a virtual base) }
      Result := (CtNA[n] >= 0) and (CtNType[n] >= 0) and (CtNType[CtNA[n]] >= 0) and
                (CtUnqual(CtNonRef(CtNType[n])) = CtUnqual(CtNonRef(CtNType[CtNA[n]]))) and
                CxgConstAddrLv(CtNA[n]);
  end;
end;

procedure CxgGlobalDecl(d: Integer);
var t, i, cls, ec: Integer; nm, st, saveBody, saveTemps, ini, ps: AnsiString; v, cnt: Int64; gm: Integer;
begin
  t := CtDType[d];
  i := CtDBody[d];
  nm := CxgSym(d, '');
  CxgNeedType(t, not CtIsRef(t));
  st := '';
  if ((CtDFlags[d] and cdfStatic) <> 0) and (CxsMemberScopeClass(d) < 0) then st := 'static ';
  if Copy(CtDName[d], 1, 1) = '[' then st := 'static ';   { a binding'''s whole object (CxgSym) }
  if CxgInAnonNs(d) then st := 'static ';
  { a static data member initialized in its class (C++17: inline, or not a
    definition at all), or one of a class template instance: every object
    that uses it has its own, like the in-class member functions
    (CxgStorage). Exported, `pointer_hash<void const>::empty_zero_p` was
    defined twice when gcc's genmatch linked. An out-of-class definition of a
    plain class's member (cdfDefined) stays exported. }
  cls := CxsMemberScopeClass(d);
  if (cls >= 0) and ((CtDFlags[d] and cdfExplicitInst) = 0) and
     (((CtDFlags[cls] and cdfInstantiated) <> 0) or ((CtDFlags[d] and cdfDefined) = 0)) and
     ((CtDFlags[d] and cdfExtern) = 0) and (i >= 0) then
  begin
    st := 'static ';
    { ... except an instance's member defined out of class with a constant
      initializer (`template <typename T> int Registry<T>::count = 40;`):
      one object for the program, weak, as g++'s unique symbol. An object
      that sees only the class refers to it (below), and kept local the two
      were different objects. A dynamic initializer stays local: running it
      in every object on one copy would need g++'s guard variable }
    if ((CtDFlags[cls] and cdfInstantiated) <> 0) and ((CtDFlags[d] and cdfDefined) <> 0) and
       not CtIsRef(t) and (CtIsIntegral(CtUnqual(t)) or (CtTKind[CtUnqual(t)] = ctkEnum)) and
       CxeEval(i, v) then
      st := '__attribute__((weak)) ';
  end;
  { a static data member this file only declares (`static bitmap_obstack
    crashme;` in gcc bitmap.h, defined in bitmap.cc): extern here. As a C
    tentative definition it was defined in every object that used it. A
    class template instance's too, as g++ makes it (U): the unit that sees
    the out-of-class definition defines it. Local, each object had its own:
    fmt's format_facet<std::locale>::id, defined in format-inl.h, which only
    format.cc includes, was a second id in each test object, and a facet
    the test installed was not the one fmt's library looked up
    (format-test format_facet). }
  if (cls >= 0) and (i < 0) and ((CtDFlags[d] and cdfDefined) = 0) and ((CtDFlags[d] and cdfExplicitInst) = 0) and
     ((CtDFlags[d] and cdfInline) = 0) then
  begin
    AppendString(CxgGlobals, 'extern ' + CxgDeclarator(t, nm) + ';' + #10);
    Exit;
  end;
  { an inline static data member with no initializer (`static inline P
    dp;`): its declaration is the definition, one for the program as for
    an inline function; extern, a program that used it named nothing }
  if (cls >= 0) and (i < 0) and ((CtDFlags[d] and cdfInline) <> 0) and (st = '') then
    st := '__attribute__((weak)) ';
  { a static data member of an `extern template class` instance is the one
    its explicit instantiation defines, in another object or the library.
    std::collate<char>::id was a copy of ours with a number of its own, and
    use_facet read past the locale's table. An in-class constant (npos)
    stays a copy, its value being known }
  if (cls >= 0) and ((CtDFlags[cls] and cdfExternInst) <> 0) and ((CtDFlags[d] and (cdfExplicitInst or cdfConstexpr)) = 0) and
     ((i < 0) or (CtNKind[i] = cnkConstruct)) then
  begin
    if (CtDTok[d] >= 0) and (CxTokFile[CtDTok[d]] <> 0) then
      AppendString(CxgGlobals, '# 1 "stdc++.h"' + #10 + 'extern ' + CxgDeclarator(t, nm) + ';' + #10 +
                    '# 1 "' + CxFiles[0] + '"' + #10)
    else
      AppendString(CxgGlobals, 'extern ' + CxgDeclarator(t, nm) + ';' + #10);
    Exit;
  end;
  { a namespace-scope const or constexpr variable has internal linkage
    ([basic.link]/3): one defined in a header (`constexpr opt_code
    all_warnings`, `const addr_space_t ADDR_SPACE_SEG_FS`) is every object's
    own. One defined in the main file keeps its linkage, since a header may
    declare it extern. A header's `extern` declaration of one the main file
    defines (rtl.h's rtx_name, hash-table.h's prime_tab) keeps it external:
    CtDTok is that header declaration, so cdfWasExtern says so. }
  if (cls < 0) and (st = '') and ((CtDFlags[d] and (cdfExtern or cdfWasExtern)) = 0) and (CtDTok[d] >= 0) and
     (CxTokFile[CtDTok[d]] <> 0) and (CxgConstObject(t) or ((CtDFlags[d] and cdfConstexpr) <> 0)) and
     (CtDAliasOf[d] = '') then
    st := 'static ';
  { a weak definition (every unit's copy of llvm's
    VerifyDisableABIBreakingChecks): the linker keeps one }
  if CtDWeak[d] and (st = '') and ((CtDFlags[d] and cdfExtern) = 0) then st := '__attribute__((weak)) ';
  { a static data member of a class template instance defined out of class
    without an initializer (`template <typename L> locale::id
    format_facet<L>::id;`): one object for the program, as g++'s unique
    symbol (u) is. Exported, every object that used it defined it, and two
    did not link; weak, the linker keeps one. (Each object's constructor
    call runs on that one; g++ guards it. Ticketed if it matters.) }
  if (cls >= 0) and (i < 0) and (st = '') and ((CtDFlags[cls] and cdfInstantiated) <> 0) and
     ((CtDFlags[d] and (cdfExtern or cdfExplicitInst)) = 0) then st := '__attribute__((weak)) ';
  if (CtDAliasOf[d] <> '') and (i < 0) then
  begin
    { `extern T v __attribute__((alias("t")))`: another name for t, defined
      here, as a function alias is }
    AppendString(CxgGlobals, 'extern ' + CxgDeclarator(t, nm) + ' __attribute__((alias("' +
                 CtDAliasOf[d] + '")));' + #10);
    Exit;
  end;
  if (CtDFlags[d] and cdfExtern) <> 0 then
  begin
    if i < 0 then
    begin
      { like an undefined function: one a header declares binds to the
        library the header is named after (`stdout` to libc, `std::cout`
        to libstdc++.so.6); the program's own stays unmarked }
      if (CtDTok[d] >= 0) and (CxTokFile[CtDTok[d]] <> 0) then
      begin
        if CxgIsCLinkage(d) then
          AppendString(CxgGlobals, '# 1 "' + CxFiles[CxTokFile[CtDTok[d]]] + '"' + #10)
        else
          AppendString(CxgGlobals, '# 1 "stdc++.h"' + #10);
        AppendString(CxgGlobals, 'extern ' + CxgDeclarator(t, nm) + ';' + #10 +
                      '# 1 "' + CxFiles[0] + '"' + #10);
      end
      else
        AppendString(CxgGlobals, 'extern ' + CxgDeclarator(t, nm) + ';' + #10);
      Exit;
    end;
  end;
  if CxbAlignReq(d) > 0 then st := st + '__attribute__((aligned(' + CtIntS(CxbAlignReq(d)) + '))) ';
  CxgDeclShared := (Pos('weak', st) > 0) and not CtDWeak[d];
  cls := CxsClassOf(CtUnqual(t));
  { an integral constant: its value (`int g = S::value;`,
    `constexpr bool is_integral_v<long> = is_integral<long>::value;`) }
  if (i >= 0) and not CtIsRef(t) and (CtNKind[i] <> cnkConstruct) and
     (CtIsIntegral(CtUnqual(t)) or (CtTKind[CtUnqual(t)] = ctkEnum)) and
     not CxgIsCConst(i) and CxeEval(i, v) then
  begin
    if v = Low(Int64) then ini := '(-9223372036854775807LL - 1)'
    else ini := CtIntS(v) + 'LL';
    AppendString(CxgGlobals, st + CxgDeclarator(t, nm) + ' = ' + ini + ';' + #10);
    Exit;
  end;
  { a reference bound to an object of static storage: constant
    initialization, the address in the data. Bound at start-up, it was
    still null when an earlier initializer copied it (cmake's
    `const std::string& DEFAULT = cmComputeLinkDepends::LinkEntry::DEFAULT;`
    took LinkEntry::DEFAULT = cmLinkItem::DEFAULT before it was set: a
    segfault in cmComputeLinkInformation::Compute). Declared here, as a C
    tentative definition, and defined after every global it can name. }
  if (i >= 0) and CtIsRef(t) and ((CtDFlags[d] and cdfThreadLocal) = 0) and CxgConstAddrLv(i) then
  begin
    AppendString(CxgGlobals, st + CxgDeclarator(t, nm) + ';' + #10);
    AppendString(CxgLateDefs, st + CxgDeclarator(t, nm) + ' = ' + CxgExpr(i) + ';' + #10);
    Exit;
  end;
  if (i >= 0) and ((CtNKind[i] = cnkConstruct) or CtIsRef(t) or not CxgIsCConst(i)) then
  begin
    { dynamic initialization: in the init function }
    AppendString(CxgGlobals, st + CxgDeclarator(t, nm) + ';' + #10);
    saveBody := CxgBody;
    saveTemps := CxgTemps;
    CxgBody := '';
    CxgTemps := '';
    CxgIndent := '  ';
    gm := CxgFTN;
    if CtNKind[i] = cnkConstruct then CxgLine(CxgConstructInto(i, '&' + nm) + ';')
    else if CtTKind[CtUnqual(t)] = ctkArray then
    begin
      { C has no array assignment (`vals = (int [3]){f (), 2, 3};` kept
        nothing): build it in a local, which may have such an initializer,
        and copy the bytes. The count is the DESTINATION'''s size: it is the
        object being written. The C stage sized the local from the commas inside
        its parenthesised `(ctor (&t, (v = 1, &v)), t)` elements, so
        sizeof (cxarr) overran gcc'''s mode_size and zeroed mode_precision
        behind it }
      if (CtNKind[i] = cnkInitList) and CxsIsClassT(CtUnqual(CtTSub[CtUnqual(t)])) then
        { class elements: each built in its slot. Built in the local and
          copied by bytes, a std::string kept its short-string pointer into
          the dead local (cmake's `const cmDocumentationEntry
          cmDocumentationUsage[2] = {...}`: free(): invalid size at exit).
          The slots the list leaves out stay zero, as static storage is }
        CxgArrayInto(i, CtUnqual(t), nm)
      else
      begin
        ini := CxgExpr(i);
        if CtNKind[i] = cnkInitList then ini := Copy(ini, Pos('{', ini), Length(ini) - Pos('{', ini));
        CxgLine(CxgDeclarator(CtUnqual(t), 'cxarr') + ' = ' + ini + ';');
        CxgLine('for (unsigned long cxi = 0; cxi < sizeof (' + nm + '); cxi++) ((char *)&' + nm +
                ')[cxi] = ((char *)&cxarr)[cxi];');
      end;
    end
    else if (cls >= 0) and CxgInitInto(i, '&' + nm, ini) then CxgLine(ini + ';')
    else CxgLine(nm + ' = ' + CxgExpr(i) + ';');
    { the initializer's temporaries end with it, in this block: they were
      never destroyed, and their unwind records (CxgFTPush) were left on
      the chain pointing into this block's dead frame }
    CxgFlushTemps(gm);
    ini := CxgStaticDtor(t, '&' + nm, ps);
    if ini <> '' then CxgLine(ini);
    if CtNTok[i] >= 0 then CxgAddInit(CtNTok[i], '  {' + #10 + CxgTemps + CxgBody + '  }' + #10)
    else CxgAddInit(CtDTok[d], '  {' + #10 + CxgTemps + CxgBody + '  }' + #10);
    CxgBody := saveBody;
    CxgTemps := saveTemps;
    Exit;
  end;
  if (i < 0) and (cls >= 0) and CxgNeedsCtor(cls, 0) and not CxgStaticZeroInit(cls, 0) then
  begin
    { default initialization that runs code without a user constructor:
      `std::map<int, int> m;`, whose `map() = default` builds _Rb_tree_impl
      through its members' constructors. Sema makes a construct node only
      for a user constructor, so the object stayed zero (a header node
      linked to nothing) and the first insert crashed (gcc gcov.cc,
      `static map<unsigned, function_info *> ident_to_fn`). A local does
      this through CxgNeedsCtor too. }
    AppendString(CxgGlobals, st + CxgDeclarator(t, nm) + ';' + #10);
    { a user constructor's default arguments make temporaries
      (`ExitOnError ExitOnErr;`, whose ExitOnError (std::string Banner = "")
      builds a std::string and its allocator): declared in this init's
      block, as a dynamic initializer's are. Left on the list, the init
      function named a t0 it did not have (llvm lli ChildTarget, llvm-dis,
      llvm-link and every other tool with a global ExitOnErr) }
    saveBody := CxgBody;
    saveTemps := CxgTemps;
    CxgBody := '';
    CxgTemps := '';
    CxgIndent := '  ';
    gm := CxgFTN;
    ini := CxgDefaultInit(cls, '&' + nm);
    CxgLine(ini + ';');
    CxgFlushTemps(gm);
    CxgAddInit(CtDTok[d], '  {' + #10 + CxgTemps + CxgBody + '  }' + #10);
    CxgBody := saveBody;
    CxgTemps := saveTemps;
  end
  else if (i < 0) and (CtTKind[CtUnqual(t)] = ctkArray) and (CxgArrElemCls(t, cnt) >= 0) and
          CxgNeedsCtor(CxgArrElemCls(t, cnt), 0) then
  begin
    { the same for an array of them (`static Outer outers[2];`), every
      dimension: one run over the elements in order }
    ec := CxgArrElemCls(t, cnt);
    AppendString(CxgGlobals, st + CxgDeclarator(t, nm) + ';' + #10);
    CxgAddInit(CtDTok[d], '  ' + CxgArrCtor(ec) + '((' + CxgClassPtrT(ec) + ')(void *)&' + nm +
                ', 0, ' + CtIntS(cnt) + ');' + #10);
  end
  else if i >= 0 then
  begin
    { the initializer first: emitting it may append to CxgGlobals }
    CxgConstInitNow := True;
    ini := CxgExpr(i);
    CxgConstInitNow := False;
    if CtNKind[i] = cnkInitList then
      AppendString(CxgGlobals, st + CxgDeclarator(t, nm) + ' = ' + Copy(ini, Pos('{', ini), Length(ini) - Pos('{', ini)) + ';' + #10)
    else
      AppendString(CxgGlobals, st + CxgDeclarator(t, nm) + ' = ' + ini + ';' + #10);
  end
  else
    AppendString(CxgGlobals, st + CxgDeclarator(t, nm) + ';' + #10);
  { the destructor's registration, after the construction above (the same
    key: CxgEmit's sort is stable); for a constant-initialized object, or
    one with nothing to construct (`struct D { ~D (); } d;`), it is all
    that runs at start-up. The dynamic-initialization path above registers
    its own, inside its block }
  ini := CxgStaticDtor(t, '&' + nm, ps);
  if ini <> '' then CxgAddInit(CtDTok[d], '  ' + ini + #10);
end;

{ a namespace-scope thread_local that needs dynamic initialization is
  built for EVERY thread, on its first use there ([basic.stc.thread],
  [basic.start.dynamic]/7, what g++'s _ZTW wrapper does): its init parts go
  in a wrapper behind a per-thread guard, and every use names
  `(*cxtlw_X())` (CxgVarName). They ran once, at startup, for the main
  thread only: a std::thread saw a zeroed std::string.
  feature-cxx17-thread-local-dynamic-init-per-thread }
function CxgTlsLazy(d: Integer): Boolean;
var t, u, ec: Integer; cnt: Int64;
begin
  Result := False;
  if (d < 0) or (CtDKind[d] <> cdkVar) or ((CtDFlags[d] and cdfThreadLocal) = 0) then Exit;
  if (CtDFlags[d] and cdfExtern) <> 0 then Exit;
  if (CtDScope[d] < 0) or ((CtSKind[CtDScope[d]] <> cskNamespace) and (CtSKind[CtDScope[d]] <> cskClass)) then Exit;
  t := CtDType[d];
  if (t < 0) or CtIsRef(t) then Exit;
  u := CtUnqual(t);
  if CxsIsClassT(u) and (CxgNeedsCtor(CtTDecl[u], 0) or CxgNeedsDtor(CtTDecl[u], 0)) then
  begin Result := True; Exit; end;
  ec := CxgArrElemCls(t, cnt);
  if (ec >= 0) and (CxgNeedsCtor(ec, 0) or CxgNeedsDtor(ec, 0)) then begin Result := True; Exit; end;
  Result := (CtDBody[d] >= 0) and not CxgIsCConst(CtDBody[d]);
end;

procedure CxgGlobal(d: Integer);
var from, n0, k, j: Integer; tl: Boolean; body, nm, wd: AnsiString;
begin
  from := Length(CxgGlobals);
  n0 := CxgInitN;
  tl := (CtDFlags[d] and cdfThreadLocal) <> 0;
  CxgTlsNow := tl;
  CxgDeclShared := False;
  CxgGlobalDecl(d);
  CxgTlsNow := False;
  if tl then CxgTlsMark(from);
  { one definition for the program, an initializer in every object that
    uses it: a class template's static member (`template <typename T> P
    TT<T>::tp;`) and an inline static member were constructed once per
    object, so a later object's initializer rebuilt what an earlier one had
    already built and used. g++'s guard variable (_ZGV) runs it once, the
    destructor's registration with it }
  if CxgDeclShared and not tl and (CxgInitN > n0) then
  begin
    nm := CxgSym(d, '');
    if Copy(nm, 1, 2) = '_Z' then wd := '_ZGV' + Copy(nm, 3, Length(nm)) else wd := 'cxgv_' + nm;
    AppendString(CxgGlobals, '__attribute__((weak)) long long ' + wd + ';' + #10);
    j := CxgInitKey[n0];
    for k := n0 to CxgInitN - 1 do
    begin
      CxgInitPart[k] := '  if (!' + wd + ')' + #10 + CxgInitPart[k];
      if CxgInitKey[k] > j then j := CxgInitKey[k];
    end;
    CxgAddInit(j, '  ' + wd + ' = 1;' + #10);
  end;
  if tl and CxgTlsLazy(d) then
  begin
    body := '';
    j := n0;
    for k := n0 to CxgInitN - 1 do
      if CxgInitKey[k] = -1 then
      begin
        CxgInitKey[j] := CxgInitKey[k]; CxgInitPart[j] := CxgInitPart[k]; Inc(j);
      end
      else body := body + CxgInitPart[k];
    CxgInitN := j;
    nm := CxgSym(d, '');
    { `T *w(void)`; an array needs the parentheses, `T (*w(void))[N]` }
    wd := '*cxtlw_' + nm + '(void)';
    if CtTKind[CtUnqual(CtDType[d])] = ctkArray then wd := '(' + wd + ')';
    AppendString(CxgGlobals, 'static __thread char cxtlg_' + nm + ';' + #10 +
      'static ' + CxgDeclarator(CtDType[d], wd) + #10 +
      '{' + #10 + '  if (!cxtlg_' + nm + ')' + #10 + '  {' + #10 + '  cxtlg_' + nm + ' = 1;' + #10 +
      body + '  }' + #10 + '  return &' + nm + ';' + #10 + '}' + #10);
  end;
end;

{ C source for the analysed program }
function CxgEmit: AnsiString;
var d, w, j, k: Integer; part: AnsiString;
begin
  CxgTypes := ''; CxgProtos := ''; CxgGlobals := ''; CxgFuncs := ''; CxgFwd := ''; CxgIlaDone := '';
  for k := 0 to 3 do CxgSpillN[k] := 0;
  CxgLateDefs := '';
  CxgInits := '';
  CxgInitN := 0;
  CxgSdtorN := 0;
  CxgTlsHelp := False;
  CxgExitUsed := False;
  CxgProtoN := 0;
  CxgTiSeen := '';
  CxgVtSeen := '';
  SetLength(CxgStructDone, CtDN + CtDN div 2 + 256);
  for d := 0 to Length(CxgStructDone) - 1 do CxgStructDone[d] := 0;
  CxgProtos := '# 1 "stdc++.h"' + #10 +
               'void *_Znwm(unsigned long);' + #10 + 'void *_Znam(unsigned long);' + #10 +
               'void _ZdlPv(void *);' + #10 + 'void _ZdaPv(void *);' + #10 +
               { the C stage calls abort for __builtin_trap (LLVM_BUILTIN_TRAP):
                 declared whether or not the unit includes <cstdlib> (llvm
                 yaml-parser-fuzzer) }
               'void abort(void);' + #10 +
               '# 1 "' + CxFiles[0] + '"' + #10;
  { in worklist order; emitting can use more (an implicit constructor
    calls a base's), so analyse and emit until nothing new turns up }
  w := 0;
  while True do
  begin
    CxsDrain;
    if w >= CxsWorkN then Break;
    d := CxsWork[w];
    Inc(w);
    if CxsIsTemplated(d) then Continue;
    if (CtDKind[d] = cdkFunc) and (CtDBody[d] >= 0) then CxgFunction(d)
    else if (CtDKind[d] = cdkFunc) and CxgDefaultedOutOfLine(d) then
    begin
      { both constructor variants, as g++ exports them }
      if (CtDFlags[d] and cdfCtor) <> 0 then begin CxgDefaultedSpecial(d, '1'); CxgDefaultedSpecial(d, '2'); end
      else CxgDefaultedSpecial(d, '');
    end
    else if (CtDKind[d] = cdkFunc) and (CtDAliasOf[d] <> '') then CxgNeedProto(d, '')
    else if (CtDKind[d] = cdkFunc) and ((CtDFlags[d] and cdfConv) <> 0) and CxgLambdaConv(d) then
    else if (CtDKind[d] = cdkVar) and (CtDScope[d] >= 0) and
            ((CtSKind[CtDScope[d]] = cskNamespace) or (CtSKind[CtDScope[d]] = cskClass)) then
      CxgGlobal(d);
  end;
  Result := '/* C++17 frontend output */' + #10 + CxgUnspill(0, CxgFwd) + CxgUnspill(1, CxgTypes) +
            CxgUnspill(2, CxgProtos) + CxgGlobals + CxgLateDefs;
  CxgFwd := ''; CxgTypes := ''; CxgProtos := '';
  { before every function body, so before main: a program pxx links runs
    only the constructors declared ahead of main (everything it calls has a
    prototype above) }
  { definition order (CxgAddInit): a stable insertion sort, the parts are
    mostly in order already }
  for w := 1 to CxgInitN - 1 do
  begin
    k := CxgInitKey[w];
    part := CxgInitPart[w];
    j := w - 1;
    while (j >= 0) and (CxgInitKey[j] > k) do
    begin
      CxgInitKey[j + 1] := CxgInitKey[j];
      CxgInitPart[j + 1] := CxgInitPart[j];
      Dec(j);
    end;
    CxgInitKey[j + 1] := k;
    CxgInitPart[j + 1] := part;
  end;
  for w := 0 to CxgInitN - 1 do AppendString(CxgInits, CxgInitPart[w]);
  if CxgInits <> '' then
    Result := Result + '__attribute__((constructor)) static void cx_global_init(void)' + #10 + '{' + #10 +
              CxgInits + '}' + #10;
  Result := Result + CxgUnspill(3, CxgFuncs);
  CxgFuncs := '';
  { static, declared first: the prototype CxgNeedProto writes later has no
    storage class and so keeps this internal linkage (C11 6.2.2p5); each
    object has its own, and several link together }
  if CxgExitUsed then
    Result := 'static void cx_pxx_exit(int);' + #10 + Result +
              'void exit(int);' + #10 + 'void __pxx_atexit_run(void);' + #10 +
              'static void cx_pxx_exit(int cxcode) { __pxx_atexit_run(); exit(cxcode); }' + #10;
end;
