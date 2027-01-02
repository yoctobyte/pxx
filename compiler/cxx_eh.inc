{ ============================================================================
  cxx_eh.inc -- exceptions for the C++17 frontend (workstream C)

  The emitter (cxx_emit.inc) calls these hooks; this file lowers them onto
  lib/cxxrt (setjmp-based, contract in lib/cxxrt/pxx_cxxrt.h), which
  CxgEhAddRuntime puts in front of the emitted C.

  Hooks, as the emitter uses them:
    CxgEhEnabled          false: no registration, destructors stay direct calls
    CxgEhRegister(d)      a local d with a destructor was just constructed
    CxgEhPopLine(d)       its cleanup line at scope exit ('' = direct dtor call)
    CxgEhLeaveTo(mark)    an early exit (return/break/continue) to cleanup depth
                          mark: the try_leave / end_catch lines ('' = none)
    CxgEhTry(n)           a cnkTry statement (B = body, kids = cnkHandler)
    CxgEhThrow(n)         a cnkThrow expression (A = operand, -1 = rethrow)
    CxgEhFuncEnter/Leave  per-function state

  THE LOWERING (names: ehf<k> the try frame, eha<k> the adjusted pointer,
  ehc_<local> a registered cleanup):

    try { B } catch (T &x) { H } catch (...) { G }
  ->
    { pxx_cxx_frame ehf1; void *eha1;
      if (__pxx_setjmp(ehf1.jb) == 0) {
        pxx_cxx_try_enter(&ehf1);  B  pxx_cxx_try_leave(&ehf1);
      } else if (pxx_cxx_catch_match(&_ZTI1T, &eha1)) {
        pxx_cxx_begin_catch(); { T *x = eha1; H } pxx_cxx_end_catch();
      } else if (pxx_cxx_catch_match(0, &eha1)) {
        pxx_cxx_begin_catch(); { G } pxx_cxx_end_catch();
      } else pxx_cxx_resume(); }

    throw e;  ->  (t = pxx_cxx_alloc_exception(sizeof(E)), <copy e into *(E *)t>,
                   pxx_cxx_throw(t, &_ZTI1E, <E's destructor thunk or 0>))
    throw;    ->  pxx_cxx_rethrow()

  A local with a destructor is registered when constructed, in every
  function (a throw in a callee unwinds this frame too), and popped and run
  at scope exit in place of the direct destructor call. return / break /
  continue out of a try body leave its frame, and out of a handler end its
  catch, before the cleanups.

  Accepted limits: locals of the function holding the try that the try body
  changes and the handler reads must be volatile (setjmp); a try/catch
  inside libstdc++.so is not entered (its unwinder is bypassed).
  ============================================================================ }

var
  CxgEhTryK: Integer = 0;                 { numbering of try frames in the unit }
  { the try bodies and handlers the emitter is inside, innermost last }
  CxgEhStkKind: array of Integer;         { 1 try body (frame k), 2 handler, 3 noexcept guard }
  CxgEhStkFrame: array of Integer;
  CxgEhStkMark: array of Integer;         { CxgCleanN at entry }
  CxgEhStkLoop: array of Integer;         { CxgLoopId at entry }
  CxgEhStkN: Integer = 0;
  CxgEhBase: Integer = 0;                 { the current function's first entry }
  CxgEhBaseSave: array of Integer;        { CxgEhBase of the functions being emitted around it }
  CxgEhBaseN: Integer = 0;
  CxgEhReg: array of Boolean;             { decl d is registered with cxxrt }

procedure CxgEhPush(kind, frame: Integer);
begin
  if CxgEhStkN >= Length(CxgEhStkKind) then
  begin
    SetLength(CxgEhStkKind, CxgEhStkN * 2 + 8);
    SetLength(CxgEhStkFrame, CxgEhStkN * 2 + 8);
    SetLength(CxgEhStkMark, CxgEhStkN * 2 + 8);
    SetLength(CxgEhStkLoop, CxgEhStkN * 2 + 8);
  end;
  CxgEhStkKind[CxgEhStkN] := kind;
  CxgEhStkFrame[CxgEhStkN] := frame;
  CxgEhStkMark[CxgEhStkN] := CxgCleanN;
  CxgEhStkLoop[CxgEhStkN] := CxgLoopId;
  Inc(CxgEhStkN);
end;

function CxgEhIsReg(d: Integer): Boolean;
begin
  Result := (d >= 0) and (d < Length(CxgEhReg)) and CxgEhReg[d];
end;

{ ---- type_info ------------------------------------------------------------ }

{ the library defines type_info for the fundamental types and for pointers
  to (cv-qualified) fundamental types; the rest are the unit's }
function CxgEhLibraryTi(u: Integer): Boolean;
begin
  if CtTKind[u] = ctkBuiltin then begin Result := True; Exit; end;
  Result := (CtTKind[u] = ctkPtr) and (CtTKind[CtUnqual(CtTSub[u])] = ctkBuiltin);
end;

{ an array type with its elements' cv dropped, at every level }
function CxgEhArrayUnqual(u: Integer): Integer;
var e: Integer;
begin
  Result := CtUnqual(u);
  if CtTKind[Result] <> ctkArray then Exit;
  e := CxgEhArrayUnqual(CtTSub[Result]);
  Result := CtTyArray(e, CtTN[Result]);
end;

{ C text for the address of the type_info of t as a throw and a catch see
  it: references and top-level cv dropped }
function CxgEhTi(t: Integer): AnsiString;
var u, sub, flags: Integer; sym, pti, cls: AnsiString;
begin
  u := CtUnqual(CtNonRef(t));
  { a handler's type written as a member type of concrete classes
    (doctest's CHECK_THROWS_AS: `catch (const typename
    types::remove_const<typename types::remove_reference<E>::type>::type &)`
    outside any template) is resolved here, as sema leaves it }
  if (u >= 0) and ((CtTKind[u] = ctkDependent) or (CtTKind[u] = ctkSpecial) or (CtTKind[u] = ctkDecltype)) then
    u := CtUnqual(CtNonRef(CxsResolveT(u)));
  if CtTKind[u] = ctkClass then
  begin
    Result := '(void *)&' + CxgTypeinfo(CtTDecl[u]);
    Exit;
  end;
  { an array's cv is its elements' ([basic.type.qualifier]/3): typeid drops
    it with the rest of the top level, typeid (const std::string[2]) is
    A2_NSt7__cxx1112basic_string... (gtest's type names, fmt format-test) }
  if CtTKind[u] = ctkArray then u := CxgEhArrayUnqual(u);
  sym := CxbTypeinfoSymbol(u);
  if CxgEhLibraryTi(u) then
  begin
    CxgStdExtern('extern char ' + sym + '[];', 'eh-ti:' + sym);
    Result := '(void *)' + sym;
    Exit;
  end;
  Result := '(void *)&' + sym;
  if Pos(';' + sym + ';', CxgTiSeen) > 0 then Exit;
  CxgTiSeen := CxgTiSeen + ';' + sym + ';';
  case CtTKind[u] of
    ctkEnum:
      begin
        CxgStdExtern('extern void *_ZTVN10__cxxabiv116__enum_type_infoE[];', 'ti-enum');
        AppendString(CxgGlobals, 'static struct { void *vp; char *name; } ' + sym +
          ' = { &_ZTVN10__cxxabiv116__enum_type_infoE[2], ' + CxgStrLit(Copy(sym, 5, MaxInt)) + ' };' + #10);
      end;
    ctkPtr:
      begin
        { __pointer_type_info: flags are the pointee's qualifiers }
        sub := CtTSub[u];
        flags := 0;
        if (CtTCv[sub] and CtCvConst) <> 0 then flags := flags or 1;
        if (CtTCv[sub] and CtCvVolatile) <> 0 then flags := flags or 2;
        pti := CxgEhTi(sub);
        CxgStdExtern('extern void *_ZTVN10__cxxabiv119__pointer_type_infoE[];', 'ti-ptr');
        AppendString(CxgGlobals, 'static struct { void *vp; char *name; unsigned int flags; void *pointee; } ' +
          sym + ' = { &_ZTVN10__cxxabiv119__pointer_type_infoE[2], ' + CxgStrLit(Copy(sym, 5, MaxInt)) +
          ', ' + CtIntS(flags) + ', ' + pti + ' };' + #10);
      end;
    ctkArray:
      begin
        { __array_type_info adds nothing to type_info either }
        CxgStdExtern('extern void *_ZTVN10__cxxabiv117__array_type_infoE[];', 'ti-array');
        AppendString(CxgGlobals, 'static struct { void *vp; char *name; } ' + sym +
          ' = { &_ZTVN10__cxxabiv117__array_type_infoE[2], ' + CxgStrLit(Copy(sym, 5, MaxInt)) + ' };' + #10);
      end;
    ctkTrait:
      begin
        { a GNU vector: g++ writes a __fundamental_type_info in the unit }
        CxgStdExtern('extern void *_ZTVN10__cxxabiv123__fundamental_type_infoE[];', 'ti-fund');
        AppendString(CxgGlobals, 'static struct { void *vp; char *name; } ' + sym +
          ' = { &_ZTVN10__cxxabiv123__fundamental_type_infoE[2], ' + CxgStrLit(Copy(sym, 5, MaxInt)) + ' };' + #10);
      end;
    ctkFunc:
      begin
        { __function_type_info adds nothing to type_info: std::function's
          manager asks typeid(_Functor) of a plain function pointer }
        CxgStdExtern('extern void *_ZTVN10__cxxabiv120__function_type_infoE[];', 'ti-func');
        AppendString(CxgGlobals, 'static struct { void *vp; char *name; } ' + sym +
          ' = { &_ZTVN10__cxxabiv120__function_type_infoE[2], ' + CxgStrLit(Copy(sym, 5, MaxInt)) + ' };' + #10);
      end;
    ctkMemPtr:
      begin
        { __pointer_to_member_type_info: __pointer_type_info's fields and
          the class (std::function's manager asks typeid of a member
          function pointer functor: llvm-readtapi's
          &InterfaceFile::extract) }
        sub := CtTSub[u];
        flags := 0;
        if (CtTCv[sub] and CtCvConst) <> 0 then flags := flags or 1;
        if (CtTCv[sub] and CtCvVolatile) <> 0 then flags := flags or 2;
        pti := CxgEhTi(sub);
        cls := CxgEhTi(CtTSub2[u]);
        CxgStdExtern('extern void *_ZTVN10__cxxabiv129__pointer_to_member_type_infoE[];', 'ti-memptr');
        AppendString(CxgGlobals, 'static struct { void *vp; char *name; unsigned int flags; void *pointee; void *context; } ' +
          sym + ' = { &_ZTVN10__cxxabiv129__pointer_to_member_type_infoE[2], ' + CxgStrLit(Copy(sym, 5, MaxInt)) +
          ', ' + CtIntS(flags) + ', ' + pti + ', ' + cls + ' };' + #10);
      end;
  else
    CxsError(-1, 'C++: no type_info yet for this kind of thrown or caught type');
  end;
end;

{ ---- typeid -------------------------------------------------------------- }

{ std::type_info's class decl, or -1 when <typeinfo> was not included }
function CxsTypeInfoClass: Integer;
var ns: Integer;
begin
  Result := -1;
  ns := CtLookupHere(CtGlobal, 'std');
  if (ns < 0) or (CtDInner[ns] < 0) then Exit;
  Result := CtLookupHere(CtDInner[ns], 'type_info');
  if (Result >= 0) and (CtDKind[Result] <> cdkClass) then Result := -1;
end;

{ typeid(type) and typeid(expr): an lvalue of const std::type_info. The
  operand of the expression form is evaluated only for a glvalue of a
  polymorphic class (then the dynamic type is read through the vptr) }
procedure CxsTypeid(n: Integer);
var ti: Integer;
begin
  if CtNType2[n] >= 0 then CtNType2[n] := CxsResolveT(CtNType2[n])
  else if CtNA[n] >= 0 then CxsExpr(CtNA[n]);
  ti := CxsTypeInfoClass;
  if ti < 0 then
  begin
    CxsError(n, 'typeid needs <typeinfo> (std::type_info is not declared)');
    Exit;
  end;
  CtNType[n] := CtTyCv(CtTyClass(ti), CtCvConst);
  CtNCat[n] := ccLvalue;
end;

function CxgTypeid(n: Integer): AnsiString;
var t, u, cls, a: Integer; tip: AnsiString;
begin
  tip := CxgClassPtrT(CtTDecl[CtUnqual(CtNType[n])]);
  a := CtNA[n];
  if CtNType2[n] >= 0 then t := CtNType2[n] else t := CtNType[a];
  u := CtUnqual(CtNonRef(t));
  cls := -1;
  if CtTKind[u] = ctkClass then cls := CtTDecl[u];
  if (CtNType2[n] < 0) and (cls >= 0) and (CtNCat[a] <> ccPrvalue) and CxbHasVptr(cls) then
  begin
    { Itanium: the vtable's slot -1 is the complete object's type_info }
    Result := '(*(' + tip + ')((*(void ***)' + CxgAddr(a) + ')[-1]))';
    Exit;
  end;
  Result := '(*(' + tip + ')' + CxgEhTi(t) + ')';
end;

{ ---- dynamic_cast ([expr.dynamic.cast]) --------------------------------- }

{ the helpers, once per unit: libsupc++'s __dynamic_cast with no hint
  (-1), null kept null for a pointer, std::bad_cast for a reference, and
  void * as the complete object (the vtable's offset-to-top, slot -2) }
procedure CxgNeedDynCast;
begin
  if CxgProtoSeen('dyncast-helpers') then Exit;
  AppendString(CxgProtos,
    'extern void *__dynamic_cast(const void *, const void *, const void *, long);' + #10 +
    'extern void __cxa_bad_cast(void);' + #10 +
    'static void *cxdc_ptr(const void *p, const void *s, const void *d);' + #10 +
    'static void *cxdc_ref(const void *p, const void *s, const void *d);' + #10 +
    'static void *cxdc_void(const void *p);' + #10);
  AppendString(CxgFuncs,
    'static void *cxdc_ptr(const void *p, const void *s, const void *d)' + #10 +
    '{' + #10 + '  return p ? __dynamic_cast(p, s, d, -1) : (void *)0;' + #10 + '}' + #10 +
    'static void *cxdc_ref(const void *p, const void *s, const void *d)' + #10 +
    '{' + #10 + '  void *r = __dynamic_cast(p, s, d, -1);' + #10 + '  if (!r) __cxa_bad_cast();' + #10 + '  return r;' + #10 + '}' + #10 +
    'static void *cxdc_void(const void *p)' + #10 +
    '{' + #10 + '  return p ? (void *)((char *)p + ((const long *)*(void *const *)p)[-2]) : (void *)0;' + #10 + '}' + #10);
end;

{ dynamic_cast<T> (v) when it needs the run-time check: a downcast or a
  cross cast of a polymorphic class, or a cast to void *. An upcast (or
  to the same class) is the static conversion: '' leaves it to
  CxgCastExpr. It was always the static cast: dynamic_cast<B *> of a
  Base * to an A was non-null (cmake's cmDyndepCollation took a
  cmInstallTargetGenerator for a cmInstallCxxModuleBmiGenerator) }
function CxgDynCast(n: Integer): AnsiString;
var t, a, st, dstT, srcT, fromCls, toCls: Integer; isRef: Boolean;
begin
  Result := '';
  t := CtNType[n];
  a := CtNA[n];
  if (t < 0) or (a < 0) then Exit;
  st := CtUnqual(CtNonRef(CtNType[a]));
  isRef := CtIsRef(t) or ((CtNCat[n] <> ccPrvalue) and (CxsClassOf(CtUnqual(t)) >= 0));
  if isRef then begin
    dstT := CtUnqual(CtNonRef(t));
    srcT := st;
  end else begin
    if (CtTKind[CtUnqual(t)] <> ctkPtr) or (st < 0) or (CtTKind[st] <> ctkPtr) then Exit;
    dstT := CtUnqual(CtTSub[CtUnqual(t)]);
    srcT := CtUnqual(CtTSub[st]);
  end;
  fromCls := CxsClassOf(srcT);
  if (fromCls < 0) or not CxbHasVptr(fromCls) then Exit;
  if (not isRef) and CxsIsVoid(dstT) then begin
    CxgNeedDynCast;
    Result := '((' + CxgDeclarator(t, '') + ')cxdc_void(' + CxgExpr(a) + '))';
    Exit;
  end;
  toCls := CxsClassOf(dstT);
  if toCls < 0 then Exit;
  if (toCls = fromCls) or CxsDerivesFrom(fromCls, toCls, 0) then Exit;
  CxgNeedDynCast;
  if isRef then
    Result := '(*(' + CxgDeclarator(CtTyPtr(CtNonRef(t)), '') + ')cxdc_ref(' + CxgAddr(a) + ', ' +
      CxgEhTi(srcT) + ', ' + CxgEhTi(dstT) + '))'
  else
    Result := '((' + CxgDeclarator(t, '') + ')cxdc_ptr(' + CxgExpr(a) + ', ' +
      CxgEhTi(srcT) + ', ' + CxgEhTi(dstT) + '))';
end;

{ ---- destructor thunks -------------------------------------------------- }

{ void <thunk>(void *p): the complete destructor of class cls, or of an
  array of cnt of them, in the shape cxxrt calls a cleanup and an
  exception's destructor }
function CxgEhDtorThunk(cls: Integer; cnt: Int64): AnsiString;
var key, call: AnsiString;
begin
  Result := 'cxeh_dtor_' + Copy(CxbTypeinfoSymbol(CtTyClass(cls)), 5, MaxInt);
  if cnt >= 0 then Result := Result + '_' + CtIntS(cnt);
  key := 'eh-dtor:' + Result;
  if CxgProtoSeen(key) then Exit;
  AppendString(CxgProtos, 'static void ' + Result + '(void *p);' + #10);
  { the call first: CxgArrDtor/CxgDtorCall may append to CxgFuncs themselves }
  if cnt >= 0 then
    call := CxgArrDtor(cls) + '((' + CxgClassPtrT(cls) + ')p, ' + CtIntS(cnt) + ')'
  else
    call := CxgDtorCall(cls, '((' + CxgClassPtrT(cls) + ')p)');
  AppendString(CxgFuncs, 'static void ' + Result + '(void *p)' + #10 + '{' + #10 + '  ' + call + ';' + #10 + '}' + #10);
end;

{ ---- hooks ----------------------------------------------------------------- }

procedure CxgEhRegister(d: Integer);
var cls, ec: Integer; cnt: Int64; nm: AnsiString;
begin
  if not CxgEhEnabled then Exit;
  if d >= Length(CxgEhReg) then SetLength(CxgEhReg, d + d div 2 + 256);
  nm := CxgLocalName(d);
  ec := CxgArrElem(CtDType[d], cnt);
  if ec >= 0 then
    CxgLine('pxx_cxx_cleanup ehc_' + nm + '; pxx_cxx_cleanup_push(&ehc_' + nm + ', ' +
            CxgEhDtorThunk(ec, cnt) + ', (void *)' + nm + ');')
  else
  begin
    cls := CtTDecl[CtUnqual(CtDType[d])];
    CxgLine('pxx_cxx_cleanup ehc_' + nm + '; pxx_cxx_cleanup_push(&ehc_' + nm + ', ' +
            CxgEhDtorThunk(cls, -1) + ', (void *)&' + nm + ');');
  end;
  CxgEhReg[d] := True;
end;

function CxgEhPopLine(d: Integer): AnsiString;
begin
  if CxgEhIsReg(d) then
    Result := 'pxx_cxx_cleanup_pop(&ehc_' + CxgLocalName(d) + ', 1);'
  else Result := '';
end;

{ the frames and catches an exit leaves, innermost first: a return
  (mark < 0) leaves every try body and handler of the function; a break or
  continue (mark = the loop's cleanup depth) those entered inside the loop
  or switch it leaves, which are the ones entered under the current
  CxgLoopId -- a cleanup depth cannot tell: `try { for (;;) { break; } }`
  has the try and the loop at the same depth }
function CxgEhLeaveTo(mark: Integer): AnsiString;
var k: Integer;
begin
  Result := '';
  for k := CxgEhStkN - 1 downto CxgEhBase do
  begin
    if (mark >= 0) and (CxgEhStkLoop[k] <> CxgLoopId) then Break;
    if Result <> '' then Result := Result + ' ';
    if CxgEhStkKind[k] = 1 then
      Result := Result + 'pxx_cxx_try_leave(&ehf' + CtIntS(CxgEhStkFrame[k]) + ');'
    else if CxgEhStkKind[k] = 3 then
      Result := Result + 'pxx_cxx_try_leave(&ehnx);'
    else
      Result := Result + 'pxx_cxx_end_catch();';
  end;
end;

{ bind handler h's parameter from the adjusted pointer adj (cxxrt gives the
  object's address, or for a caught pointer the pointer value itself) }
procedure CxgEhBindParam(h: Integer; const adj: AnsiString);
var d, t, u, cls, sz, al: Integer; nm, line: AnsiString;
begin
  d := CtNDecl[h];
  if d < 0 then Exit;
  t := CtDType[d];
  nm := CxgLocalName(d);
  CxgNeedType(t, True);
  if CtIsRef(t) or (CtTKind[CtUnqual(t)] = ctkPtr) then
  begin
    CxgLine(CxgDeclarator(t, nm) + ' = ' + adj + ';');
    Exit;
  end;
  u := CtUnqual(t);
  if CtTKind[u] = ctkClass then
  begin
    cls := CtTDecl[u];
    CxgLine(CxgDeclarator(t, nm) + ';');
    { the user copy constructor if there is one, else the implicit copy }
    if not CxbSizeAlign(u, sz, al) then sz := 0;
    { CxgCopyPart gives '  stmt;' + newline }
    line := CxgCopyPart(cls, '&' + nm, '((' + CxgClassPtrT(cls) + ')' + adj + ')', sz);
    CxgLine(Copy(line, 3, Length(line) - 3));
    if CxgNeedsDtor(cls, 0) then
    begin
      CxgPushClean(d);
      CxgEhRegister(d);
    end;
    Exit;
  end;
  CxgLine(CxgDeclarator(t, nm) + ' = *(' + CxgDeclarator(CtTyPtr(u), '') + ')' + adj + ';');
end;

procedure CxgEhTry(n: Integer);
var k, h, mark: Integer; ks, adj, cond: AnsiString; first, fn, fnd: Boolean;
begin
  { a destructor's function try block: its handlers end in a rethrow too
    ([except.handle]/15); pxx let the exception end there, and the
    destructor's caller went on as if nothing was thrown }
  fnd := (CtNIVal[n] = 1) and (CxsFn >= 0) and CxgIsDtor(CxsFn);
  { a constructor's function try block: the bases and members are built
    inside it, and its handlers end in a rethrow ([except.handle]/15) }
  fn := CxgSubInTry and (CtNIVal[n] = 1);
  if fn then CxgSubInTry := False;
  if not CxgEhEnabled then
  begin
    if fn then CxgLine(#1 + 'P');
    CxgStmt(CtNB[n]);
    Exit;
  end;
  Inc(CxgEhTryK);
  k := CxgEhTryK;
  ks := CtIntS(k);
  adj := 'eha' + ks;
  CxgLine('{');
  CxgLine('pxx_cxx_frame ehf' + ks + '; void *' + adj + ';');
  CxgLine('if (__pxx_setjmp(ehf' + ks + '.jb) == 0) {');
  CxgLine('pxx_cxx_try_enter(&ehf' + ks + ');');
  CxgEhPush(1, k);
  if fn then CxgLine(#1 + 'P');
  CxgStmt(CtNB[n]);
  if fn and CxgSubOn then CxgLine('pxx_cxx_cleanup_pop(&ehkc, 0);');
  Dec(CxgEhStkN);
  CxgLine('pxx_cxx_try_leave(&ehf' + ks + ');');
  CxgLine('}');
  first := True;
  h := CtNKid[n];
  while h >= 0 do
  begin
    if CtNDecl[h] >= 0 then cond := CxgEhTi(CtDType[CtNDecl[h]])
    else if (CtNType[h] >= 0) then cond := CxgEhTi(CtNType[h])
    else cond := '0';
    CxgLine('else if (pxx_cxx_catch_match(' + cond + ', &' + adj + ')) {');
    CxgLine('pxx_cxx_begin_catch();');
    mark := CxgCleanN;
    CxgEhPush(2, k);
    { a destructor's members and bases are destroyed before its handler
      runs ([except.ctor]/3, [except.handle]/13): the handler rethrows,
      so the tail after the body never runs. CxgFunction puts the
      epilogue of each flavour in place of the mark }
    if fnd then CxgLine(#1 + 'E');
    CxgLine('{');
    CxgEhBindParam(h, adj);
    CxgStmt(CtNB[h]);
    CxgEmitCleanups(mark);
    CxgCleanN := mark;
    CxgLine('}');
    if fn or fnd then CxgLine('pxx_cxx_rethrow();');
    Dec(CxgEhStkN);
    CxgLine('pxx_cxx_end_catch();');
    CxgLine('}');
    first := False;
    h := CtNNext[h];
  end;
  CxgLine('else pxx_cxx_resume();');
  CxgLine('}');
end;

function CxgEhThrow(n: Integer): AnsiString;
var e, t, u, cls: Integer; tmp, ty, init, dt: AnsiString;
begin
  e := CtNA[n];
  if e < 0 then
  begin
    Result := 'pxx_cxx_rethrow()';
    Exit;
  end;
  t := CtNType[e];   { the throw node itself is void; the object has the operand's type }
  u := CtUnqual(CtNonRef(t));
  CxgNeedType(u, True);
  ty := CxgDeclarator(u, '');
  tmp := CxgNewTemp(CtTyPtr(CtTyBuiltin(ctbVoid)));
  dt := '0';
  if CtTKind[u] = ctkClass then
  begin
    cls := CtTDecl[u];
    if CxgInitInto(e, '((' + CxgClassPtrT(cls) + ')' + tmp + ')', init) then
    else if CxsNontrivialCopy(cls, 0) then
      init := CxgImplCopy(cls) + '((' + CxgClassPtrT(cls) + ')' + tmp + ', &(' + CxgExpr(e) + '))'
    else
      init := '(*(' + CxgClassPtrT(cls) + ')' + tmp + ' = ' + CxgExpr(e) + ')';
    if CxgNeedsDtor(cls, 0) then dt := CxgEhDtorThunk(cls, -1);
  end
  else
    init := '(*(' + CxgDeclarator(CtTyPtr(u), '') + ')' + tmp + ' = ' + CxgExpr(e) + ')';
  Result := '(' + tmp + ' = pxx_cxx_alloc_exception(sizeof(' + ty + ')), ' + init +
            ', pxx_cxx_throw(' + tmp + ', ' + CxgEhTi(u) + ', ' + dt + '))';
end;

{ a function whose body a throw must not leave: declared noexcept (the
  parser flags plain noexcept, noexcept(true) and throw()). Implicitly
  noexcept destructors are not guarded. }
{ is function g one whose call cannot throw, by its declared type: a
  destructor, or noexcept (true). A conditional noexcept(expr) does not
  count here: this is the strict test that lets a guard go }
function CxgEhCtorNoThrow(f, depth: Integer): Boolean; forward;

{ can class cls be default-constructed without a throw: its default
  constructor, or for a class without user constructors its bases and
  members each, a default member initializer walked like a body }
function CxgEhDefaultNoThrow(cls, depth: Integer): Boolean;
var d, m, u, i: Integer;
begin
  Result := False;
  if (cls < 0) or (CtDInner[cls] < 0) or (depth > 16) then Exit;
  if CxsHasUserCtor(cls) then
  begin
    d := CtSFirst[CtDInner[cls]];
    while d >= 0 do
    begin
      if (CtDKind[d] = cdkFunc) and ((CtDFlags[d] and cdfCtor) <> 0) and (CxoRequired(d) = 0) then
      begin
        Result := CxgEhNothrowFn(d);
        Exit;
      end;
      d := CtDNextInScope[d];
    end;
    Exit;
  end;
  for i := 0 to CtListLen(CtDBases[cls]) - 1 do
    if not CxgEhDefaultNoThrow(CxsClassOf(CtUnqual(CtBType[CtListAt(CtDBases[cls], i)])), depth + 1) then Exit;
  m := CtSFirst[CtDInner[cls]];
  while m >= 0 do
  begin
    if CxbIsDataMember(m) then
    begin
      if CtDBody[m] >= 0 then
      begin
        if not CxsIsDone(CtDBody[m]) or not CxgEhNoThrow(CtDBody[m], depth + 1) then Exit;
      end
      else if (CtDPattern[m] >= 0) and (CtDBody[CtDPattern[m]] >= 0) then Exit
      else
      begin
        u := CtUnqual(CtDType[m]);
        while (u >= 0) and (CtTKind[u] = ctkArray) do u := CtUnqual(CtTSub[u]);
        if (u >= 0) and CxsIsClassT(u) and not CxgEhDefaultNoThrow(CxsClassOf(u), depth + 1) then Exit;
      end;
    end;
    m := CtDNextInScope[m];
  end;
  Result := True;
end;

{ can constructor f run without a throw: its mem-initializers, the bases
  and class members it initializes implicitly (by default construction),
  and its body. `allocator () noexcept { }`, `__normal_iterator (const
  _Iterator &i) noexcept : _M_current (i) { }`: each kept a guard frame }
function CxgEhCtorNoThrow(f, depth: Integer): Boolean;
var body, cls, l, i, k, b, m, u: Integer; done: array of Integer;
begin
  Result := False;
  body := CtDBody[f];
  if (body < 0) or (CtNKind[body] <> cnkCompound) or (depth > 16) then Exit;
  if (CtDScope[f] < 0) or (CtSKind[CtDScope[f]] <> cskClass) then Exit;
  cls := CtSOwner[CtDScope[f]];
  if (cls < 0) or (CtDInner[cls] < 0) then Exit;
  SetLength(done, 0);
  if CtNList[body] >= 0 then
  begin
    l := CxsKids(CtNList[body]);
    for i := 0 to CtListLen(l) - 1 do
    begin
      k := CtListAt(l, i);
      if CtNKind[k] <> cnkMemInit then Exit;
      if not CxgEhNoThrow(CtNA[k], depth + 1) then Exit;
      SetLength(done, Length(done) + 1);
      done[High(done)] := k;
    end;
  end;
  { a delegating constructor: the other constructor did the rest }
  if (Length(done) = 1) and (CtNType2[done[0]] >= 0) and (CxsClassOf(CtUnqual(CtNType2[done[0]])) = cls) then
  begin
    Result := CxgEhNoThrow(body, depth + 1);
    Exit;
  end;
  for i := 0 to CtListLen(CtDBases[cls]) - 1 do
  begin
    b := CxsClassOf(CtUnqual(CtBType[CtListAt(CtDBases[cls], i)]));
    u := -1;
    for k := 0 to High(done) do
      if (CtNType2[done[k]] >= 0) and (CxsClassOf(CtUnqual(CtNType2[done[k]])) = b) then u := k;
    if (u < 0) and not CxgEhDefaultNoThrow(b, depth + 1) then Exit;
  end;
  m := CtSFirst[CtDInner[cls]];
  while m >= 0 do
  begin
    if CxbIsDataMember(m) then
    begin
      u := -1;
      for k := 0 to High(done) do
        if (CtNType2[done[k]] < 0) and (CtNStr[done[k]] = CtDName[m]) then u := k;
      if u < 0 then
      begin
        if CtDBody[m] >= 0 then
        begin
          if not CxsIsDone(CtDBody[m]) or not CxgEhNoThrow(CtDBody[m], depth + 1) then Exit;
        end
        else if (CtDPattern[m] >= 0) and (CtDBody[CtDPattern[m]] >= 0) then Exit
        else
        begin
          u := CtUnqual(CtDType[m]);
          while (u >= 0) and (CtTKind[u] = ctkArray) do u := CtUnqual(CtTSub[u]);
          if (u >= 0) and CxsIsClassT(u) and not CxgEhDefaultNoThrow(CxsClassOf(u), depth + 1) then Exit;
        end;
      end;
    end;
    m := CtDNextInScope[m];
  end;
  Result := CxgEhNoThrow(body, depth + 1);
end;

var
  { per function decl: 0 not asked, 1 being walked, 2 cannot throw, 3 may }
  CxgEhFnMemo: array of Byte;

function CxgEhNothrowFn(g: Integer): Boolean;
begin
  Result := (g >= 0) and (CtDKind[g] = cdkFunc) and
            (((CtDFlags[g] and cdfDtor) <> 0) or
             ((CtDType[g] >= 0) and (CtTKind[CtDType[g]] = ctkFunc) and
              ((CtTFlags[CtDType[g]] and ctfNoexcept) <> 0)));
  if Result or (g < 0) or (CtDKind[g] <> cdkFunc) then Exit;
  { not declared noexcept, but its body here cannot throw either: std::min,
    basic_string::_M_is_local. A non-virtual function that is not a
    constructor (mem-initializers are outside the body), with a body; a
    recursion is taken as may throw. basic_string::max_size calls
    std::min and kept its guard: 39% of llvm APIntTest
    SolveQuadraticEquationWrap's instructions }
  if ((CtDFlags[g] and cdfVirtual) <> 0) or (CtDBody[g] < 0) then Exit;
  if g >= Length(CxgEhFnMemo) then SetLength(CxgEhFnMemo, CtDN + CtDN div 2 + 1024);
  case CxgEhFnMemo[g] of
    1, 3: Exit;
    2: begin Result := True; Exit; end;
  end;
  CxgEhFnMemo[g] := 1;
  if (CtDFlags[g] and cdfCtor) <> 0 then Result := CxgEhCtorNoThrow(g, 0)
  else Result := CxgEhNoThrow(CtDBody[g], 0);
  if g >= Length(CxgEhFnMemo) then SetLength(CxgEhFnMemo, CtDN + CtDN div 2 + 1024);
  if Result then CxgEhFnMemo[g] := 2 else CxgEhFnMemo[g] := 3;
end;

{ can statement or expression n not throw, by a whitelist: every node is a
  kind that cannot, and every function it calls is CxgEhNothrowFn. Anything
  else (a class-typed or static local, new, throw, try, range-for, a
  lambda, a dynamic_cast, a call through a pointer, a construction or
  assignment by an implicit member, a class returned by value) may }
function CxgEhNoThrow(n, depth: Integer): Boolean;
var k, d, u: Integer;
begin
  Result := True;
  if n < 0 then Exit;
  Result := False;
  if depth > 400 then Exit;
  case CtNKind[n] of
    cnkCompound, cnkExprStmt, cnkDeclStmt, cnkIf, cnkWhile, cnkDo, cnkFor, cnkSwitch, cnkCase,
    cnkDefault, cnkBreak, cnkContinue, cnkGoto, cnkLabeled, cnkReturn,
    cnkIntLit, cnkFloatLit, cnkCharLit, cnkStrLit, cnkBoolLit, cnkNullptr, cnkThis, cnkName,
    cnkMember, cnkUnary, cnkBinary, cnkCond, cnkComma, cnkIndex, cnkBuiltinCall, cnkTemp,
    cnkDelete:
      if (CtNDecl[n] >= 0) and (CtNKind[n] in [cnkMember, cnkUnary, cnkBinary, cnkIndex, cnkComma]) and
         (CtDKind[CtNDecl[n]] = cdkFunc) and not CxgEhNothrowFn(CtNDecl[n]) then Exit;
    cnkStaticAssert, cnkSizeof, cnkAlignof, cnkTypeTrait, cnkNoexcept, cnkSizeofPack:
      begin Result := True; Exit; end;   { unevaluated }
    cnkAssign:
      if CtNDecl[n] >= 0 then
      begin
        if not CxgEhNothrowFn(CtNDecl[n]) then Exit;
      end
      else if (CtNA[n] >= 0) and (CtNType[CtNA[n]] >= 0) and CxsIsClassT(CtUnqual(CtNonRef(CtNType[CtNA[n]]))) then
        Exit;
    cnkCall:
      if not CxgEhNothrowFn(CtNDecl[n]) then Exit;
    cnkConstruct:
      if not CxgEhNothrowFn(CtNDecl[n]) then Exit;
    cnkCast:
      if (CtNIVal[n] = 4) or ((CtNDecl[n] >= 0) and not CxgEhNothrowFn(CtNDecl[n])) then Exit;
    cnkVarDecl:
      begin
        d := CtNDecl[n];
        if (d < 0) or (CtDType[d] < 0) or ((CtDFlags[d] and (cdfStatic or cdfThreadLocal)) <> 0) then Exit;
        u := CtUnqual(CtDType[d]);
        if CxsIsClassT(u) or (CtTKind[u] = ctkArray) then Exit;
      end;
  else
    Exit;
  end;
  if (CtNKind[n] = cnkReturn) and (CtNA[n] >= 0) and (CtNType[CtNA[n]] >= 0) and
     CxsIsClassT(CtUnqual(CtNType[CtNA[n]])) then Exit;
  if not CxgEhNoThrow(CtNA[n], depth + 1) or not CxgEhNoThrow(CtNB[n], depth + 1) or
     not CxgEhNoThrow(CtNC[n], depth + 1) then Exit;
  k := CtNKid[n];
  while k >= 0 do
  begin
    if not CxgEhNoThrow(k, depth + 1) then Exit;
    k := CtNNext[k];
  end;
  Result := True;
end;

{ does noexcept function f need its guard frame: a body that cannot throw
  needs none. Every non-inlined noexcept accessor (basic_string::size,
  max_size, capacity) pushed and popped a frame: 45% of the instructions of
  llvm APIntTest.SolveQuadraticEquationWrap }
function CxgEhGuarded(f: Integer): Boolean;
var ft: Integer;
begin
  ft := CtDType[f];
  Result := (ft >= 0) and (CtTKind[ft] = ctkFunc) and ((CtTFlags[ft] and ctfNoexcept) <> 0) and
            (CtDBody[f] >= 0);
  if Result then
  begin
    if (CtDFlags[f] and cdfCtor) <> 0 then
    begin
      if CxgEhCtorNoThrow(f, 0) then Result := False;
    end
    else if CxgEhNoThrow(CtDBody[f], 0) then Result := False;
  end;
end;

{ a function can be emitted while another is (an instantiation): its tries
  start above the outer one's }
procedure CxgEhFuncEnter(f: Integer);
begin
  if CxgEhBaseN >= Length(CxgEhBaseSave) then SetLength(CxgEhBaseSave, CxgEhBaseN * 2 + 8);
  CxgEhBaseSave[CxgEhBaseN] := CxgEhBase;
  Inc(CxgEhBaseN);
  CxgEhBase := CxgEhStkN;
  if CxgEhEnabled and CxgEhGuarded(f) then
  begin
    CxgLine('pxx_cxx_frame ehnx; pxx_cxx_noexcept_enter(&ehnx);');
    CxgEhPush(3, 0);
  end;
end;

{ the fall-through end of f's body: leave its noexcept guard }
function CxgEhFuncTail(f: Integer): AnsiString;
begin
  Result := '';
  if (CxgEhStkN > CxgEhBase) and (CxgEhStkKind[CxgEhBase] = 3) then
    Result := 'pxx_cxx_try_leave(&ehnx);';
end;


procedure CxgEhFuncLeave(f: Integer);
begin
  CxgEhStkN := CxgEhBase;
  if CxgEhBaseN > 0 then
  begin
    Dec(CxgEhBaseN);
    CxgEhBase := CxgEhBaseSave[CxgEhBaseN];
  end;
end;

{ ---- the runtime -------------------------------------------------------- }

{ ElfRtFileExists's body: that one comes later in the include stream }
function CxgEhFileExists(const path: AnsiString): Boolean;
var fd: Integer;
begin
  fd := sysopen(path, 0);
  Result := fd >= 0;
  if fd >= 0 then sysclose(fd);
end;

{ a file of the pxx tree by its path relative to the root: PXX_HOME, the
  configured home, then beside the compiler; '' when none has it }
function CxgLibPath(const rel: AnsiString): AnsiString;
var hdir: AnsiString;
begin
  hdir := PxxGetEnv('PXX_HOME');
  if Length(hdir) = 0 then hdir := PxxCfgHome;
  if Length(hdir) > 0 then
  begin
    if hdir[Length(hdir)] <> '/' then hdir := hdir + '/';
    Result := hdir + rel;
    if CxgEhFileExists(Result) then Exit;
  end;
  if ExeDir <> '' then
  begin
    Result := ExeDir + '../' + rel;
    if CxgEhFileExists(Result) then Exit;
    Result := ExeDir + '../../' + rel;
    if CxgEhFileExists(Result) then Exit;
  end;
  Result := rel;
  if not CxgEhFileExists(Result) then Result := '';
end;

function CxgEhRuntimePath: AnsiString;
begin
  Result := CxgLibPath('lib/cxxrt/pxx_cxxrt.c');
end;

{ `#include "<crtl stdarg.h>"` when the emitted C names __builtin_va_list,
  else ''. The C++ side knows the type from the preprocessed headers, but
  the emitter prints it by name and the emitted C is not preprocessed
  again, so its typedef (and va_list's layout) must come with the prelude:
  libstdc++'s __convert_from_v (<iostream>) declares one in a body. }
function CxgVaListInclude(const src: AnsiString): AnsiString;
var path: AnsiString;
begin
  Result := '';
  if (Pos('__builtin_va_list', src) = 0) and (Pos('struct __pxx_va_elem', src) = 0) then Exit;
  path := CxgLibPath('lib/crtl/include/stdarg.h');
  if path = '' then Exit;
  if path[1] <> '/' then path := '/proc/self/cwd/' + path;
  Result := '#include "' + path + '"' + #10;
  { its one user so far calls __builtin_vsnprintf, which the C stage reads
    as vsnprintf; the prototype needs va_list, so it comes here }
  if Pos('__builtin_vsnprintf', src) > 0 then
    Result := Result + 'int vsnprintf(char *, __typeof__(sizeof 0), const char *, va_list);' + #10;
end;

{ `#define PXX_USER_<sym> 1` for every replaceable ::operator new / delete
  the emitted C src defines (a line `void *_Znwm(unsigned long l1_n)` not
  ending in `;`): lib/cxxrt then leaves its weak default out. Both in one
  unit, the program's was made weak too and the runtime's own defaults
  called theirs ([replacement.functions]) }
function CxgUserAllocDefines(const src: AnsiString): AnsiString;
const NAMES: array[0..9] of AnsiString = ('void *_Znwm(', 'void *_Znam(', 'void *_ZnwmRKSt9nothrow_t(',
  'void *_ZnamRKSt9nothrow_t(', 'void _ZdlPv(', 'void _ZdaPv(', 'void _ZdlPvm(', 'void _ZdaPvm(',
  'void _ZdlPvRKSt9nothrow_t(', 'void _ZdaPvRKSt9nothrow_t(');
var i, k, e, from: Integer; pat, nm: AnsiString;
begin
  Result := '';
  for i := 0 to 9 do
  begin
    pat := #10 + NAMES[i];
    from := 1;
    while from <= Length(src) do
    begin
      k := Pos(pat, Copy(src, from, MaxInt));
      if k = 0 then Break;
      k := from + k - 1;
      e := k + 1;
      while (e <= Length(src)) and (src[e] <> #10) do Inc(e);
      if src[e - 1] <> ';' then
      begin
        nm := NAMES[i];
        nm := Copy(nm, Pos('_Z', nm), MaxInt);
        nm := Copy(nm, 1, Length(nm) - 1);
        Result := Result + '#define PXX_USER_' + nm + ' 1' + #10;
        Break;
      end;
      from := e;
    end;
  end;
end;

{ Put lib/cxxrt, preprocessed on its own in freestanding mode (no libc
  header, so nothing clashes with the declarations the emitter wrote), in
  front of the emitted C. Its std::__throw_*, __cxa_* and operator new /
  delete are then the program's own, exported for libstdc++.so.6 to call. }
procedure CxgEhAddRuntime(var src: AnsiString);
var path, rt, dir, va: AnsiString; k, ninc: Integer;
begin
  va := CxgVaListInclude(src);
  { the runtime is C of its own: the command line's -include files (C++
    headers: ninja's googletest builds with `-include cstdint`) belong to
    the translation unit, which has them already. Forced into this C,
    cstdint's `namespace std` stopped the C parser }
  ninc := CCmdIncludeCount;
  CCmdIncludeCount := 0;
  { the emitted C is a unit of its own: a crtl impl the C++ headers' pass
    pulled (stdarg.c, through the __builtin_va_list pre-pull) went to the
    C++ frontend, not into it, so it must be pulled again here }
  CrtlSrcPulledCount := 0;
  if not CxgEhEnabled then
  begin
    { no runtime: the va_list prelude alone }
    if va <> '' then
    begin
      CPreprocess(va, '');
      src := va + #10 + '# 1 "' + CxFiles[0] + '"' + #10 + src;
    end;
    CCmdIncludeCount := ninc;
    Exit;
  end;
  path := CxgEhRuntimePath;
  if path = '' then
  begin
    writeln(StdErr, 'pxx: lib/cxxrt/pxx_cxxrt.c not found (set PXX_HOME); C++ exceptions need it');
    Halt(1);
  end;
  dir := path;
  k := Length(dir);
  while (k > 0) and (dir[k] <> '/') do Dec(k);
  dir := Copy(dir, 1, k);
  { by file name, found in dir: a relative path (the compiler run as
    ./compiler/pascal26) would otherwise be taken relative to dir again }
  rt := va + '#define PXX_CXXRT_FREESTANDING 1' + #10 + CxgUserAllocDefines(src) + '#include "pxx_cxxrt.c"' + #10;
  CPreprocess(rt, dir);
  CCmdIncludeCount := ninc;
  src := rt + #10 + '# 1 "' + CxFiles[0] + '"' + #10 + src;
end;
