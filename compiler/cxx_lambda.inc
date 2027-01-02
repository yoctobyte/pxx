{ ============================================================================
  cxx_lambda.inc -- lambdas for the C++17 frontend (workstream C)

  The parser makes a closure class (cdfClosure) with an inline operator()
  whose body is the lambda's. Here:

  sema
    CxsLambda(n)             names the closure; declares a field for each
                             explicit capture (and __this when the lambda
                             may use the enclosing object); analyses the
                             operator() body, which adds the implicit
                             captures; then the capture initializers, in the
                             enclosing context -- so in a nested lambda a
                             capture is captured by the lambda around it in
                             turn
    CxsLambdaCapture(n, d)   a name n in a lambda body meaning local d of an
                             enclosing function: n becomes this->field (a
                             by-reference capture is a reference field)
    CxsLambdaThis(n)         `this` in a lambda body: this->__this
    CxsLambdaOuterThis(tok)  the same for the trunk's implicit member access
  emit
    CxgLambdaInto(n, addr)   fill the closure at addr, field by field
    CxgLambda(n)             a full-expression closure temporary, filled

  The closure's own `this` is built here (CxlSelf), marked CtNIVal = 1.
  Fields are declared in capture order; capture k is initialised from
  CxlCapInit[k], an expression of the enclosing context.

  A capture-less non-generic lambda converts to a pointer to function
  (CxlAddConv, CxgLambdaConv): the conversion function returns a static
  invoker that calls operator() on a closure of its own.

  [*this] copies the enclosing object into a field __cself; `this` in the
  body is its address.

  Not yet: a generic lambda's conversion
  (a conversion template).
  ============================================================================ }

var
  CxlNode: array of Integer;       { closure class decl -> its cnkLambda node }
  CxlCapD: array of Integer;       { capture k: the captured local (an init-capture's own); -2 this }
  CxlCapF: array of Integer;       { capture k: its field }
  CxlCapInit: array of Integer;    { capture k: the initializer (enclosing context) }
  CxlCapRef: array of Boolean;     { capture k: by reference }
  CxlCapCls: array of Integer;     { capture k: whose closure }
  CxlCapPre: array of Boolean;     { capture k: its initializer is analysed already }
  CxlCapN: Integer = 0;
  { closure class -> the type its __this would have, when a default capture
    may capture the enclosing object; it is captured on first use (g++ lays
    implicit captures out in the order the body first uses them, and leaves
    out a this the body never uses) }
  CxlThisT: array of Integer;
  CxlSeq: Integer = 0;
  CxlSigKey: array of AnsiString;  { (context, operator() parameters) seen ... }
  CxlSigCnt: array of Integer;     { ... and how many closures had them }
  CxlSigN: Integer = 0;
  CxlConvD: array of Integer;      { a capture-less closure's conversion to a function pointer ... }
  CxlConvOp: array of Integer;     { ... and that closure's operator() }
  CxlConvN: Integer = 0;

function CxlClosureOf(fn: Integer): Integer;
var c: Integer;
begin
  Result := -1;
  if fn < 0 then Exit;
  c := CxsMemberScopeClass(fn);
  if (c >= 0) and ((CtDFlags[c] and cdfClosure) <> 0) then Result := c;
end;

function CxlFind(cls, d: Integer): Integer;
var k: Integer;
begin
  for k := 0 to CxlCapN - 1 do
    if (CxlCapCls[k] = cls) and (CxlCapD[k] = d) then begin Result := k; Exit; end;
  Result := -1;
end;

{ declare the capture's field nm of type t (by reference: a reference to t) }
function CxlAddCapture(cls, d: Integer; const nm: AnsiString; t, init: Integer; byRef: Boolean;
                       tok: Integer): Integer;
var f: Integer;
begin
  if CxlCapN >= Length(CxlCapD) then
  begin
    SetLength(CxlCapD, CxlCapN * 2 + 16);
    SetLength(CxlCapF, CxlCapN * 2 + 16);
    SetLength(CxlCapInit, CxlCapN * 2 + 16);
    SetLength(CxlCapRef, CxlCapN * 2 + 16);
    SetLength(CxlCapCls, CxlCapN * 2 + 16);
    SetLength(CxlCapPre, CxlCapN * 2 + 16);
  end;
  { not the captured name: a generic lambda's instances look names up
    through the closure's own scope, and must find the enclosing local
    (which CxsLambdaCapture maps to this field), not the field itself }
  if d < -1 then f := CtDecl(cdkField, CtDInner[cls], nm, tok)
  else f := CtDecl(cdkField, CtDInner[cls], '__cap_' + nm, tok);
  if byRef then CtDType[f] := CtTyLRef(t) else CtDType[f] := t;
  CxlCapD[CxlCapN] := d;
  CxlCapF[CxlCapN] := f;
  CxlCapInit[CxlCapN] := init;
  CxlCapRef[CxlCapN] := byRef;
  CxlCapCls[CxlCapN] := cls;
  CxlCapPre[CxlCapN] := False;
  Result := CxlCapN;
  Inc(CxlCapN);
end;

{ CxlFind, and the same local seen through a function template's pattern:
  a generic lambda's body looks names up from the pattern, so in an
  instance it finds the pattern's local (type S2 const &) where the
  capture list named the instance's. The instance's local is a clone of
  the pattern's: the same name, declared at the same token. A capture made
  for the pattern's (dependent) one is retargeted to the instance's. Else
  the closure got both, the pattern's laid out as an int (llvm
  SetOperations' [&S2](const auto &E): "an assignment between a struct
  and a scalar") }
function CxlIsAutoT(t: Integer): Boolean;
begin
  t := CtUnqual(CtNonRef(t));
  Result := (t >= 0) and (CtTKind[t] = ctkAuto);
end;

function CxlFindLocal(cls, d: Integer): Integer;
var k, e: Integer;
begin
  Result := CxlFind(cls, d);
  if (Result >= 0) or (d < 0) or (CtDType[d] < 0) or (CtDTok[d] < 0) then Exit;
  for k := 0 to CxlCapN - 1 do
  begin
    e := CxlCapD[k];
    if (CxlCapCls[k] <> cls) or (e < 0) or (CtDType[e] < 0) or (CtDName[e] <> CtDName[d]) or
       (CtDTok[e] <> CtDTok[d]) then Continue;
    Result := k;
    { or an `auto` local not deduced in the pattern: fmt std.h's
      `auto out = ctx.out (); std::visit ([&] (const auto &v) { out =
      ... (out, v, ctx); }, value);` captured the pattern's out, of type
      auto, and invoke_result of the lambda had no type (no viable visit) }
    if (CtIsDependent(CtDType[e]) or CxlIsAutoT(CtDType[e])) and
       not CtIsDependent(CtDType[d]) and not CxlIsAutoT(CtDType[d]) then
    begin
      CxlCapD[k] := d;
      if CxlCapRef[k] then CtDType[CxlCapF[k]] := CtTyLRef(CtNonRef(CtDType[d]))
      else CtDType[CxlCapF[k]] := CtNonRef(CtDType[d]);
    end;
    Exit;
  end;
end;

{ a name node for local d, analysed later in the enclosing context }
function CxlNameNode(d, tok: Integer): Integer;
begin
  Result := CtNode(cnkName, tok);
  CtNStr[Result] := CtDName[d];
  CtNQual[Result] := -1;
  CtNTArgs[Result] := -1;
end;

{ capture local d in cls: by copy the referenced type, cv kept }
function CxlCaptureLocal(cls, d: Integer; byRef: Boolean; tok: Integer): Integer;
begin
  Result := CxlAddCapture(cls, d, CtDName[d], CtNonRef(CtDType[d]), CxlNameNode(d, tok), byRef, tok);
end;

{ *this of the closure whose operator() is being analysed }
function CxlSelf(tok: Integer): Integer;
var t, cls: Integer;
begin
  cls := CxlClosureOf(CxsFn);
  t := CtNode(cnkThis, tok);
  CtNIVal[t] := 1;
  CtNType[t] := CtTyPtr(CtTyCv(CtTyClass(cls), CxsThisCv));
  CtNCat[t] := ccPrvalue;
  CxsSetDone(t);
  Result := CtNode(cnkUnary, tok);
  CtNOp[Result] := '*';
  CtNA[Result] := t;
  CtNType[Result] := CtTSub[CtNType[t]];
  CtNCat[Result] := ccLvalue;
  CxsSetDone(Result);
end;

{ the closure's default capture is by reference ([&]); false for a closure
  CxsLambda has not registered }
function CxlDefaultByRef(cls: Integer): Boolean;
begin
  Result := (cls >= 0) and (cls < Length(CxlNode)) and (CxlNode[cls] > 0) and
            (CtNIVal[CxlNode[cls]] = 2);
end;

procedure CxsLambdaCapture(n, d: Integer);
var cls, k: Integer;
begin
  cls := CxlClosureOf(CxsFn);
  if cls < 0 then Exit;
  k := CxlFindLocal(cls, d);
  { not listed: the default capture decides; with none (an error in C++
    unless d is not odr-used, as a constant is) it is copied }
  if k < 0 then k := CxlCaptureLocal(cls, d, CxlDefaultByRef(cls), CtNTok[n]);
  CxsMakeMember(n, CxlSelf(CtNTok[n]), CxlCapF[k]);
  CxsSetDone(n);
end;

{ this->__this of the closure being analysed, as node n }
procedure CxlOuterThisInto(n: Integer);
var cls, k, m: Integer;
begin
  cls := CxlClosureOf(CxsFn);
  k := CxlFind(cls, -2);
  { the first use of this under a default capture captures it; its
    initializer is analysed after the body, in the enclosing context }
  if (k < 0) and (cls < Length(CxlThisT)) and (CxlThisT[cls] >= 0) then
    k := CxlAddCapture(cls, -2, '__this', CxlThisT[cls], CtNode(cnkThis, CtNTok[n]), False, CtNTok[n]);
  if k < 0 then
  begin
    { [*this]: the address of the closure's copy }
    k := CxlFind(cls, -3);
    if k < 0 then CxsError(n, '`this` is not captured by this lambda');
    m := CtNode(cnkMember, CtNTok[n]);
    CxsMakeMember(m, CxlSelf(CtNTok[n]), CxlCapF[k]);
    CxsSetDone(m);
    CtNKind[n] := cnkUnary;
    CtNOp[n] := '&';
    CtNA[n] := m;
    CtNType[n] := CtTyPtr(CtNType[m]);
    CtNCat[n] := ccPrvalue;
    CxsSetDone(n);
    Exit;
  end;
  CxsMakeMember(n, CxlSelf(CtNTok[n]), CxlCapF[k]);
  CtNType[n] := CtUnqual(CtNType[n]);
  CtNCat[n] := ccPrvalue;
  CxsSetDone(n);
end;

function CxsLambdaThis(n: Integer): Boolean;
begin
  Result := False;
  if CtNIVal[n] = 1 then Exit;
  if CxlClosureOf(CxsFn) < 0 then Exit;
  CxlOuterThisInto(n);
  Result := True;
end;

function CxsLambdaOuterThis(tok: Integer): Integer;
begin
  Result := CtNode(cnkThis, tok);
  CxlOuterThisInto(Result);
end;

{ can the closure being analysed reach the enclosing this: captured
  (this or *this), or a default capture that would capture it. Not a
  closure: True }
function CxsLambdaCanThis: Boolean;
var cls: Integer;
begin
  cls := CxlClosureOf(CxsFn);
  Result := (cls < 0) or (CxlFind(cls, -2) >= 0) or (CxlFind(cls, -3) >= 0) or
            ((cls < Length(CxlThisT)) and (CxlThisT[cls] >= 0));
end;

{ the Itanium closure number: lambdas are counted per parameter signature
  within their context (the enclosing function), in source order: the
  first is UlvE_, the next UlvE0_ }
function CxlNumber(op: Integer): Integer;
var key: AnsiString; ft, pl, i: Integer;
begin
  key := CtIntS(CxsFn) + ':';
  ft := CtDType[op];
  pl := CtTList[ft];
  for i := 0 to CtListLen(pl) - 1 do key := key + CtTypeStr(CtListAt(pl, i)) + ',';
  if (CtTFlags[ft] and ctfVariadic) <> 0 then key := key + '...';
  for i := 0 to CxlSigN - 1 do
    if CxlSigKey[i] = key then
    begin
      Result := CxlSigCnt[i];
      Inc(CxlSigCnt[i]);
      Exit;
    end;
  if CxlSigN >= Length(CxlSigKey) then
  begin
    SetLength(CxlSigKey, CxlSigN * 2 + 16);
    SetLength(CxlSigCnt, CxlSigN * 2 + 16);
  end;
  CxlSigKey[CxlSigN] := key;
  CxlSigCnt[CxlSigN] := 1;
  Inc(CxlSigN);
  Result := 0;
end;

{ ---- generic lambdas: the implicit captures, found before analysis ---------

  A generic lambda's operator() is a member template: its body is analysed
  per instance, after the enclosing context is gone, so the implicit
  captures cannot be collected then. CxlPrescan walks the unanalysed body
  (nested lambdas' bodies too) and captures, by the default capture, every
  name that looks up to a local of an enclosing function. A name that turns
  out not to be odr-used (an unevaluated operand, a constant) is captured
  anyway: harmless, and never wrong for the program's output. }

{ is d a local of a function enclosing op's body (not one of the body's own) }
function CxlIsOuterLocal(d, op: Integer): Boolean;
var s: Integer;
begin
  Result := False;
  if (d < 0) or ((CtDKind[d] <> cdkVar) and (CtDKind[d] <> cdkParam)) then Exit;
  s := CtDScope[d];
  if (s < 0) or ((CtSKind[s] <> cskBlock) and (CtSKind[s] <> cskFunc)) then Exit;
  if (CtDFlags[d] and (cdfStatic or cdfExtern)) <> 0 then Exit;
  { inside op's own scopes? walk up from d's scope to op's parameter scope }
  while s >= 0 do
  begin
    if s = CtDInner[op] then Exit;
    s := CtSParent[s];
  end;
  Result := True;
end;

{ the type `this` has in the context being analysed (the enclosing one of
  a lambda being declared), without analysing a node: in a lambda body that
  would capture it in the enclosing closure. -1 when there is none, or for
  a [*this] closure (its copy's address: analysed the old way) }
function CxlEnclosingThisT: Integer;
var c, k: Integer;
begin
  Result := -1;
  c := CxlClosureOf(CxsFn);
  if c >= 0 then
  begin
    k := CxlFind(c, -2);
    if k >= 0 then Result := CtUnqual(CtDType[CxlCapF[k]])
    else if (c < Length(CxlThisT)) and (CxlThisT[c] >= 0) then Result := CxlThisT[c];
  end
  else if CxsThisCls >= 0 then Result := CtTyPtr(CtTyCv(CtTyClass(CxsThisCls), CxsThisCv));
end;

{ a generic lambda's body uses the enclosing object: capture it now, in the
  order of the body (CxlPrescanNode) }
procedure CxlPrescanThis(cls, tok: Integer);
begin
  if (cls < Length(CxlThisT)) and (CxlThisT[cls] >= 0) and (CxlFind(cls, -2) < 0) then
    CxlAddCapture(cls, -2, '__this', CxlThisT[cls], CtNode(cnkThis, tok), False, tok);
end;

procedure CxlPrescanNode(cls, op, n, scope: Integer);
var k, d: Integer;
begin
  if n < 0 then Exit;
  if (CtNKind[n] = cnkCompound) and (CtNScope[n] >= 0) then scope := CtNScope[n];
  if (CtNKind[n] = cnkThis) and (CtNIVal[n] <> 1) then CxlPrescanThis(cls, CtNTok[n]);
  if (CtNKind[n] = cnkName) and (CtNQual[n] < 0) then
  begin
    d := CxsLookupFrom(scope, CtNStr[n], CtNTok[n]);
    if d >= 0 then d := CxsTarget(d);
    if CxlIsOuterLocal(d, op) and (CxlFindLocal(cls, d) < 0) then
      CxlCaptureLocal(cls, d, CxlDefaultByRef(cls), CtNTok[n])
    { a non-static member of the enclosing class: implicit this->m }
    else if (d >= 0) and ((CtDKind[d] = cdkField) or (CtDKind[d] = cdkFunc)) and
            ((CtDFlags[d] and cdfStatic) = 0) and (CxsMemberScopeClass(d) >= 0) and
            ((CtDFlags[CxsMemberScopeClass(d)] and cdfClosure) = 0) then
      CxlPrescanThis(cls, CtNTok[n]);
  end;
  CxlPrescanNode(cls, op, CtNA[n], scope);
  CxlPrescanNode(cls, op, CtNB[n], scope);
  CxlPrescanNode(cls, op, CtNC[n], scope);
  k := CtNKid[n];
  while k >= 0 do
  begin
    CxlPrescanNode(cls, op, k, scope);
    k := CtNNext[k];
  end;
end;

{ does the context being analysed have an enclosing object: a member
  function's this, or in a lambda body the one its closure captured }
function CxlHasThis: Boolean;
var c: Integer;
begin
  c := CxlClosureOf(CxsFn);
  if c >= 0 then Result := (CxlFind(c, -2) >= 0) or (CxlFind(c, -3) >= 0) or
                           ((c < Length(CxlThisT)) and (CxlThisT[c] >= 0))
  else Result := CxsThisCls >= 0;
end;

{ operator R(*)(P...)() const of a capture-less closure }
procedure CxlAddConv(cls, op, tok: Integer);
var ft, pt, d: Integer;
begin
  ft := CtDType[op];
  pt := CtTyPtr(CtTyFunc(CtTSub[ft], CtTList[ft], CtTFlags[ft], 0, 0));
  d := CtDecl(cdkFunc, CtDInner[cls], 'operator ' + CtTypeStr(pt), tok);
  CtDType[d] := CtTyFunc(pt, -1, 0, CtTCv[ft], 0);
  CtDFlags[d] := CtDFlags[d] or cdfConv or cdfImplicit or cdfInline;
  if CxlConvN >= Length(CxlConvD) then
  begin
    SetLength(CxlConvD, CxlConvN + 64);
    SetLength(CxlConvOp, CxlConvN + 64);
  end;
  CxlConvD[CxlConvN] := d;
  CxlConvOp[CxlConvN] := op;
  Inc(CxlConvN);
end;

procedure CxsLambda(n: Integer);
var cls, op, fn, cap, d, k, t, first, init, saveFn, saveCls, saveCv, saveScope, ics, v: Integer;
    byRef, thisDone: Boolean;
begin
  cls := CtNDecl[n];
  if cls >= Length(CxlNode) then SetLength(CxlNode, cls + cls div 2 + 1024);
  if cls >= Length(CxlThisT) then
  begin
    k := Length(CxlThisT);
    SetLength(CxlThisT, cls + cls div 2 + 1024);
    while k < Length(CxlThisT) do begin CxlThisT[k] := -1; Inc(k); end;
  end;
  CxlThisT[cls] := -1;
  CxlNode[cls] := n;
  Inc(CxlSeq);
  CtDName[cls] := '__lambda' + CtIntS(CxlSeq);
  first := CxlCapN;
  thisDone := False;
  op := CpLookupIn(CtDInner[cls], 'operator()');
  { a generic lambda's operator() is a member template: fn is its pattern,
    the function every instance is cloned from }
  fn := op;
  if CtDKind[op] = cdkTemplate then fn := CtDPattern[op];
  { the parser leaves its parameter scope unowned: a class declared in the
    body (a nested closure) mangles as local to this operator() }
  if (CtDInner[fn] >= 0) and (CtSOwner[CtDInner[fn]] < 0) then CtSOwner[CtDInner[fn]] := fn;
  CtDSeq[cls] := CxlNumber(fn);
  ics := -1;
  cap := CtNKid[n];
  while cap >= 0 do
  begin
    byRef := CtNIVal[cap] = 1;
    if CtNStr[cap] = 'this' then
    begin
      { in the capture list's order, as g++ lays the fields out }
      thisDone := True;
      if not CxlHasThis then CxsError(cap, '`this` captured outside a member function');
      init := CtNode(cnkThis, CtNTok[cap]);
      CxsExpr(init);
      k := CxlAddCapture(cls, -2, '__this', CtUnqual(CtNType[init]), init, False, CtNTok[cap]);
      CxlCapPre[k] := True;
    end
    else if CtNStr[cap] = '*this' then
    begin
      { the enclosing object by copy (C++17): a field __cself; `this` in
        the body is its address }
      if not CxlHasThis then CxsError(cap, '`*this` captured outside a member function');
      init := CtNode(cnkUnary, CtNTok[cap]);
      CtNOp[init] := '*';
      CtNA[init] := CtNode(cnkThis, CtNTok[cap]);
      CxsExpr(init);
      t := CtUnqual(CtNType[init]);
      CxsConvert(init, t);
      k := CxlAddCapture(cls, -3, '__cself', t, init, False, CtNTok[cap]);
      CxlCapPre[k] := True;
    end
    else if CtNA[cap] >= 0 then
    begin
      { an init-capture: its type is the initializer's }
      CxsExpr(CtNA[cap]);
      if byRef then t := CtNType[CtNA[cap]]
      else
      begin
        CxsDecay(CtNA[cap]);
        t := CtUnqual(CtNType[CtNA[cap]]);
        { the field is direct-initialized from it: `[q = std::move (p)]`
          moves a unique_ptr, where the C copied it through the deleted
          copy constructor (an undefined symbol at link time) }
        if CxsIsClassT(t) and (CtNCat[CtNA[cap]] <> ccPrvalue) then CxsConvert(CtNA[cap], t);
      end;
      { its name, for the body: a variable in a scope between the
        operator()'s parameters and the enclosing block, so a use of it
        reaches CxsLambdaCapture like an enclosing local's }
      if ics < 0 then
      begin
        ics := CtScope(cskBlock, CtSParent[CtDInner[fn]], -1);
        CtSParent[CtDInner[fn]] := ics;
      end;
      v := CtDecl(cdkVar, ics, CtNStr[cap], CtNTok[cap]);
      if byRef then CtDType[v] := CtTyLRef(CtNonRef(t)) else CtDType[v] := t;
      k := CxlAddCapture(cls, v, CtNStr[cap], CtNonRef(t), CtNA[cap], byRef, CtNTok[cap]);
      CxlCapPre[k] := True;
    end
    else
    begin
      d := CxsLookupFrom(CxsScope, CtNStr[cap], CtNTok[cap]);
      if d < 0 then CxsError(cap, '`' + CtNStr[cap] + '` was not declared');
      CxlCaptureLocal(cls, CxsTarget(d), byRef, CtNTok[cap]);
    end;
    cap := CtNNext[cap];
  end;
  { the enclosing object: captured by `this` and by a default capture, when
    there is one -- analysed now, so the field has its type before the body
    uses it (a lambda inside a lambda captures the outer closure's __this) }
  if not thisDone and (CtNIVal[n] <> 0) and (CxlFind(cls, -3) < 0) and CxlHasThis then
  begin
    { a default capture: on first use (CxlOuterThisInto, CxlPrescanThis) }
    CxlThisT[cls] := CxlEnclosingThisT;
    if CxlThisT[cls] < 0 then
    begin
      init := CtNode(cnkThis, CtNTok[n]);
      CxsExpr(init);
      k := CxlAddCapture(cls, -2, '__this', CtUnqual(CtNType[init]), init, False, CtNTok[n]);
      CxlCapPre[k] := True;
    end;
  end;
  if fn <> op then
    { generic: the instances are analysed on use, after this context is
      gone, so the implicit captures are found now, before analysis }
    CxlPrescanNode(cls, fn, CtDBody[fn], CtDInner[fn])
  else
  begin
    { the body, as the closure's operator(): the implicit captures join }
    CxsMarkUsed(op);
    saveFn := CxsFn; saveCls := CxsThisCls; saveCv := CxsThisCv; saveScope := CxsScope;
    CxsFunction(op);
    CxsFn := saveFn; CxsThisCls := saveCls; CxsThisCv := saveCv; CxsScope := saveScope;
  end;
  { a capture-less non-generic lambda converts to a pointer to function:
    a conversion function of the closure, emitted with a static invoker }
  if (fn = op) and (CtNIVal[n] = 0) and (CtNKid[n] < 0) then CxlAddConv(cls, op, CtNTok[n]);
  { the initializers of the captured locals, in the enclosing context }
  for k := first to CxlCapN - 1 do
    if (CxlCapCls[k] = cls) and ((CxlCapD[k] >= 0) or (CxlCapD[k] = -2)) and not CxlCapPre[k] then
      CxsExpr(CxlCapInit[k]);
  { the body's uses are all seen: a this captured later (a generic lambda's
    instance using it where the prescan saw no use) would have no
    initializer }
  if (CxlThisT[cls] >= 0) and (CxlFind(cls, -2) < 0) and (fn <> op) then
  begin
    init := CtNode(cnkThis, CtNTok[n]);
    CxsExpr(init);
    k := CxlAddCapture(cls, -2, '__this', CtUnqual(CtNType[init]), init, False, CtNTok[n]);
    CxlCapPre[k] := True;
  end;
  CxlThisT[cls] := -1;
  CtNType[n] := CtTyClass(cls);
  CtNCat[n] := ccPrvalue;
end;

{ ---- emit ------------------------------------------------------------------ }

{ a statement line ('  x;' + LF) as an expression }
function CxlBare(const s: AnsiString): AnsiString;
var a, b: Integer;
begin
  a := 1;
  b := Length(s);
  while (a <= b) and (s[a] = ' ') do Inc(a);
  while (b >= a) and ((s[b] = #10) or (s[b] = ' ') or (s[b] = ';')) do Dec(b);
  Result := Copy(s, a, b - a + 1);
end;

{ closure cls's capture k (CxeCaptureHook), False past the last }
function CxlCaptureK(cls, k: Integer; var fld, init: Integer; var byRef: Boolean): Boolean;
var i: Integer;
begin
  Result := False;
  for i := 0 to CxlCapN - 1 do
    if CxlCapCls[i] = cls then
    begin
      if k = 0 then
      begin
        fld := CxlCapF[i]; init := CxlCapInit[i]; byRef := CxlCapRef[i];
        Result := True;
        Exit;
      end;
      Dec(k);
    end;
end;

function CxgLambdaInto(n: Integer; const addr: AnsiString): AnsiString;
var cls, k, f, e, ft, sz, al: Integer; dst, s: AnsiString;
begin
  cls := CtNDecl[n];
  CxgNeedStruct(cls);
  Result := '';
  for k := 0 to CxlCapN - 1 do
  begin
    if CxlCapCls[k] <> cls then Continue;
    f := CxlCapF[k];
    e := CxlCapInit[k];
    ft := CtDType[f];
    dst := '(' + addr + ')->' + CtDName[f];
    if CxlCapRef[k] then
      s := dst + ' = &(' + CxgExpr(e) + ')'
    else if CxsIsClassT(CtUnqual(ft)) then
    begin
      if not CxgInitInto(e, '&' + dst, s) then
      begin
        sz := 0; al := 1;
        CxbSizeAlign(CtUnqual(ft), sz, al);
        s := CxlBare(CxgCopyPart(CtTDecl[CtUnqual(ft)], '&' + dst, '&(' + CxgExpr(e) + ')', sz));
      end;
    end
    else
      s := dst + ' = ' + CxgExpr(e);
    if Result <> '' then Result := Result + ', ';
    Result := Result + s;
  end;
  if Result = '' then Result := '(void)0';
  Result := '(' + Result + ')';
end;

function CxgLambda(n: Integer): AnsiString;
var t: AnsiString;
begin
  t := CxgObjTemp(CtTyClass(CtNDecl[n]));
  Result := '(' + CxgLambdaInto(n, '&' + t) + ', ' + CxgFTPush(t) + t + ')';
end;

{ the conversion function d of a capture-less closure, if it is one: its
  definition and its invoker }
function CxgLambdaConv(d: Integer): Boolean;
var i, op, cls, p: Integer; inv, sig, thisp, call, head, tag: AnsiString; sret: Boolean;
begin
  Result := False;
  op := -1;
  for i := 0 to CxlConvN - 1 do
    if CxlConvD[i] = d then op := CxlConvOp[i];
  if op < 0 then Exit;
  Result := True;
  cls := CxsMemberScopeClass(op);
  CxgNeedStruct(cls);
  tag := CxgTag(cls);
  inv := 'cxinv_' + tag;
  { the invoker: operator()'s signature without this }
  thisp := CxgDeclarator(CtTyPtr(CtTyClass(cls)), 'this');
  sig := CxgSignature(op, inv, True);
  if Pos(thisp + ', ', sig) > 0 then
    Delete(sig, Pos(thisp + ', ', sig), Length(thisp) + 2)
  else if Pos(', ' + thisp, sig) > 0 then
    Delete(sig, Pos(', ' + thisp, sig), Length(thisp) + 2)
  else if Pos(thisp, sig) > 0 then
  begin
    i := Pos(thisp, sig);
    Delete(sig, i, Length(thisp));
    Insert('void', sig, i);
  end;
  CxgNeedProto(op, '');
  sret := not CtIsRef(CtTSub[CtDType[op]]) and CxgByRef(CtTSub[CtDType[op]]);
  call := CxgFnName(op, '') + '(';
  if sret then call := call + 'cxret, ';
  call := call + '&cxc';
  if CtDInner[op] >= 0 then
  begin
    p := CtSFirst[CtDInner[op]];
    while p >= 0 do
    begin
      if CtDKind[p] = cdkParam then call := call + ', ' + CxgLocalName(p);
      p := CtDNextInScope[p];
    end;
  end;
  call := call + ')';
  if sret or CxsIsVoid(CtTSub[CtDType[op]]) then call := '  ' + call + ';' + #10 + '  return;' + #10
  else call := '  return ' + call + ';' + #10;
  AppendString(CxgProtos, 'static ' + sig + ';' + #10);
  AppendString(CxgFuncs, 'static ' + sig + #10 + '{' + #10 + '  struct ' + tag + ' cxc;' + #10 + call + '}' + #10);
  { the conversion function }
  head := CxgStorage(d);
  if head = 'extern ' then head := '';
  AppendString(CxgFuncs, head + CxgSignature(d, CxgFnName(d, ''), True) + #10 + '{' + #10 +
              '  (void)this;' + #10 + '  return ' + inv + ';' + #10 + '}' + #10);
end;
