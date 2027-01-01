{ --threadsafe: a variable that several threads have. A read took the pointer
  and then counted it; between the two another thread could store a new value
  and free the old one, and a statement that only looks (`len(big)`) did not
  count at all. So a read takes its own reference under a lock (PyShGet..,
  pylib) into a temp that goes when the statement is done, and a store swaps
  the slot with a temp that has the new value.

  Such a variable is a global of a Python module, a class attribute, a variable
  a nested def has too, or a field of a Python class. Run over the tree of a
  whole body before it is lowered, so it is the same for every target.
  bug-n-a-global-rebound-by-one-thread-while-another-reads-it-is-a-use-after-free }

type TPyShTemps = record N: Integer; Sym: array of Integer; end;
var
  PyShSeen: array of Integer;     { by node: the run that did it }
  PyShRun: Integer;
  PyShNow: TPyShTemps;            { taken by the statement at hand }
  PyShFree: TPyShTemps;           { to be had again in this body }
  PyShInit: Boolean;              { the body is an __init__: nobody else has self yet }

{ A name that gets one value and keeps it needs none of this. By the hash of the
  name, over all modules (two names in one place: the careful answer for both). }
const PYSH_ONE = 1; PYSH_MORE = 2;
var
  PyShTop: array[0..4095] of Byte;      { bound outside a def: not, once, more }
  PyShLocal: array[0..4095] of Byte;    { in a def }
  PyShAttr: array[0..4095] of Boolean;  { `x.name = v`, other than once in an __init__ }
  PyShIni: array[0..4095] of Integer;   { the __init__ that stored it last }
  PyShScanned, PyShScanGen: Integer;
  PyShAllAttrs: Boolean;                { `setattr(o, name, v)`, `__dict__` }

procedure PyShBind(h: Integer; inDef, twice: Boolean);
begin
  if inDef then
  begin
    if twice or (PyShLocal[h] > 0) then PyShLocal[h] := PYSH_MORE else PyShLocal[h] := PYSH_ONE;
  end
  else if twice or (PyShTop[h] > 0) then PyShTop[h] := PYSH_MORE
  else PyShTop[h] := PYSH_ONE;
end;

{ Token i, a name, is bound here }
procedure PyShTarget(i: Integer; inDef, loop: Boolean; init: Integer);
var h: Integer;
begin
  h := PyTokHash(i);
  if Tokens[i - 1].Kind <> tkDot then begin PyShBind(h, inDef, loop); Exit; end;
  if (init > 0) and not loop and PyNcIs(i - 2, 'self') and (Tokens[i - 3].Kind <> tkDot) and (PyShIni[h] <> init) then
    PyShIni[h] := init
  else PyShAttr[h] := True;
end;

procedure PyShScanLine(a, e: Integer; inDef, loop: Boolean; init: Integer);
{ the statement in tokens a..e-1 }
var i, d, p, from: Integer; w: TTokenKind;
begin
  p := -1;
  d := 0;
  for i := a to e - 1 do
    if Tokens[i].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(d)
    else if Tokens[i].Kind in [tkRParen, tkRBrack, tkEnd] then Dec(d)
    else if (Tokens[i].Kind = tkAssign) and (d = 0) then p := i;
  from := -1;
  for i := a to e - 1 do
  begin
    if PyNcIs(i, 'for') then from := i
    else if Tokens[i].Kind = tkIn then from := -1;
    if (Tokens[i].Kind <> tkIdent) or (i = 0) then Continue;
    w := Tokens[i + 1].Kind;
    if (i < p) and (w in [tkAssign, tkComma, tkRParen, tkRBrack, tkColon]) then PyShTarget(i, inDef, loop, init)
    else if (PyAugBinTok(w) <> tkEOF) or (w = tkPowEq) or (w = tkColon) and (Tokens[i + 2].Kind = tkAssign) or
            (from >= 0) and (i > from) or PyNcIs(a, 'del') then PyShTarget(i, inDef, True, 0)
    else if PyNcIs(i - 1, 'as') then PyShTarget(i, inDef, loop, init)
    else if (Tokens[a].Kind = tkUses) or PyNcIs(a, 'from') or (Tokens[i - 1].Kind in [tkFunction, tkClass]) then PyShBind(PyTokHash(i), inDef, loop)
    else if PyNcIs(a, 'global') then begin PyShTop[PyTokHash(i)] := PYSH_MORE; end
    else if PyNcIs(a, 'nonlocal') then begin PyShLocal[PyTokHash(i)] := PYSH_MORE; end
    else if PyNcIs(i, 'setattr') and (w = tkLParen) then
    begin
      d := PySubItemEnd(i + 2, e);
      if (Tokens[d + 1].Kind = tkString) and (Tokens[d + 2].Kind = tkComma) then PyShAttr[PyNameHash(GetTokenStr(d + 1))] := True
      else PyShAllAttrs := True;
    end
    else if PyNcIs(i, '__dict__') then PyShAllAttrs := True;
  end;
end;

procedure PyShScan;
const DEEP = 200;
var idx, lo, hi, i, a, e, d, n, h: Integer; isLoop, isDef: array[0..DEEP] of Boolean; init: array[0..DEEP] of Integer;
    pLoop, pDef: Boolean; pInit: Integer;
begin
  n := 0;
  while PyPyRangeAt(n, lo, hi) do Inc(n);
  if (PyShScanned = n + 1) and (PyShScanGen = TokSpliceGen) then Exit;
  PyShScanned := n + 1;
  PyShScanGen := TokSpliceGen;
  PyShAllAttrs := False;
  for h := 0 to 4095 do
  begin
    PyShTop[h] := 0; PyShLocal[h] := 0; PyShAttr[h] := False; PyShIni[h] := 0;
  end;
  idx := 0;
  while PyPyRangeAt(idx, lo, hi) do
  begin
    Inc(idx);
    d := 0;
    isLoop[0] := False; isDef[0] := False; init[0] := 0;
    pLoop := False; pDef := False; pInit := 0;
    i := lo;
    while i < hi do
    begin
      if Tokens[i].Kind = tkIndent then
      begin
        if d < DEEP then Inc(d);
        isLoop[d] := pLoop or isLoop[d - 1] and not pDef;
        isDef[d] := pDef or isDef[d - 1];
        if pDef then init[d] := pInit else init[d] := init[d - 1];
        Inc(i);
      end
      else if Tokens[i].Kind = tkDedent then begin if d > 0 then Dec(d); Inc(i); end
      else if Tokens[i].Kind in [tkNewline, tkSemicolon] then Inc(i)
      else
      begin
        a := i;
        e := a;
        while (e < hi) and not (Tokens[e].Kind in [tkNewline, tkSemicolon, tkIndent, tkDedent, tkEOF]) do Inc(e);
        h := a;
        if PyNcIs(h, 'async') then Inc(h);
        pLoop := (Tokens[h].Kind = tkWhile) or PyNcIs(h, 'for');
        pDef := Tokens[h].Kind = tkFunction;
        pInit := 0;
        if pDef then if PyNcIs(h + 1, '__init__') then pInit := h;
        PyShScanLine(a, e, isDef[d], isLoop[d], init[d]);
        i := e;
        if Tokens[i].Kind = tkEOF then Inc(i);
      end;
    end;
  end;
end;

{ Does the slot n get a value more than once? }
function PyShVaries(n: Integer): Boolean;
var s, h: Integer; nm: AnsiString;
begin
  Result := True;
  PyShScan;
  if ASTKind[n] = AN_FIELD then
  begin
    nm := PyRawName(ASTSOffset[n], ASTSLen[n]);
    if (nm <> '') and not PyShAllAttrs then Result := PyShAttr[PyNameHash(nm)];
    Exit;
  end;
  if ASTKind[n] <> AN_IDENT then Exit;
  s := ASTIVal[n];
  nm := Syms[s].Name;
  if Copy(nm, 1, 9) = '$clsattr.' then
  begin
    h := Length(nm);
    while nm[h] <> '.' do Dec(h);
    h := PyNameHash(Copy(nm, h + 1, Length(nm)));
    Result := PyShAllAttrs or PyShAttr[h] or (PyShIni[h] <> 0);
  end
  else if Syms[s].Kind = skGlobal then
  begin
    h := PyNameHash(nm);
    Result := (PyShTop[h] = PYSH_MORE) or PyShAttr[h];
  end;
end;

function PyShSuffix(tk: TTypeKind): AnsiString;
begin
  Result := '';
  if tk = tyClass then Result := 'Obj'
  else if tk = tyVariant then Result := 'Var'
  else if tk = tyAnsiString then Result := 'Str'
  else if TypeIsPromoInt(tk) then Result := 'Int';
end;

procedure PyShPush(var t: TPyShTemps; sym: Integer);
begin
  if t.N >= Length(t.Sym) then SetLength(t.Sym, 16 + 2 * t.N);
  t.Sym[t.N] := sym;
  Inc(t.N);
end;

function PyShTemp(tk: TTypeKind; rec: Integer): Integer;
var i: Integer;
begin
  Result := -1;
  for i := PyShFree.N - 1 downto 0 do
    if Result < 0 then
      if (Syms[PyShFree.Sym[i]].TypeKind = tk) and (Syms[PyShFree.Sym[i]].RecName = rec) then
      begin
        Result := PyShFree.Sym[i];
        PyShFree.Sym[i] := PyShFree.Sym[PyShFree.N - 1];
        Dec(PyShFree.N);
      end;
  if Result < 0 then
  begin
    Result := AllocVar(PyHiddenName('sh'), tk);
    Syms[Result].RecName := rec;
  end;
  PyShPush(PyShNow, Result);
end;

{ `ASTLeft[n] := f()` where f makes nodes stores in the array as it was before it
  grew: through these, the value is there first }
procedure PyShSetL(n, v: Integer);
begin
  ASTLeft[n] := v;
end;

procedure PyShSetR(n, v: Integer);
begin
  ASTRight[n] := v;
end;

function PyShAddr(n: Integer): Integer;
begin
  Result := AllocNode(AN_ADDR);
  ASTLeft[Result] := n;
  ASTTk[Result] := Ord(tyPointer);
end;

function PyShCall(const nm: AnsiString; a, b: Integer): Integer;
var arg, arg2: Integer;
begin
  Result := AllocNode(AN_CALL);
  ASTIVal[Result] := FindProc(nm);
  if ASTIVal[Result] < 0 then Error('Nil Python: pylib (' + nm + ') not loaded');
  ASTTk[Result] := Ord(tyUnknown);
  arg := AllocNode(AN_ARG);
  ASTLeft[arg] := a;
  ASTRight[arg] := -1;
  ASTLeft[Result] := arg;
  if b < 0 then Exit;
  arg2 := AllocNode(AN_ARG);
  ASTLeft[arg2] := b;
  ASTRight[arg2] := -1;
  ASTRight[arg] := arg2;
end;

function PyShCopy(n: Integer): Integer;
{ the node alone; its children stay where they are }
begin
  Result := AllocNode(ASTKind[n]);
  ASTIVal[Result] := ASTIVal[n];
  ASTSOffset[Result] := ASTSOffset[n];
  ASTSLen[Result] := ASTSLen[n];
  ASTTk[Result] := ASTTk[n];
  ASTLine[Result] := ASTLine[n];
  ASTFile[Result] := ASTFile[n];
  ASTTok[Result] := ASTTok[n];
  ASTSemId[Result] := ASTSemId[n];
  ASTPyUser[Result] := ASTPyUser[n];
  ASTNilChk[Result] := ASTNilChk[n];
  ASTLeft[Result] := ASTLeft[n];
  ASTRight[Result] := ASTRight[n];
end;

function PyShIsSlot(n: Integer): Boolean;
var s, ci: Integer; nm: AnsiString;
begin
  Result := False;
  if (n < 0) or (PyShSuffix(IntToTypeKind(ASTTk[n])) = '') then Exit;
  if ASTKind[n] = AN_IDENT then
  begin
    s := ASTIVal[n];
    if (s < 0) or (s >= SymCount) then Exit;
    if Syms[s].IsArray or (Syms[s].TypeKind <> IntToTypeKind(ASTTk[n])) then Exit;
    if SymCellPtr[s] >= 0 then begin Result := True; Exit; end;
    { a nested def has the variable of the one around it as a hidden parameter }
    if CurProc >= 0 then
      for ci := Procs[CurProc].ParamCount - PyCapCount[CurProc] to Procs[CurProc].ParamCount - 1 do
        if ci >= 0 then
          if (Procs[CurProc].Params[ci].SymIdx = s) and Procs[CurProc].Params[ci].IsRef then begin Result := True; Exit; end;
    if Syms[s].Kind <> skGlobal then Exit;
    if (SymUnitIdx[s] >= 0) and not UnitIsPyModule(SymUnitIdx[s]) then Exit;
    nm := Syms[s].Name;
    Result := (nm <> '') and (Copy(nm, 1, 5) <> '__py_') and ((nm[1] <> '$') or (Copy(nm, 1, 9) = '$clsattr.'));
  end
  else if ASTKind[n] = AN_DEREF then
  begin
    { the cell of a captured variable }
    if ASTLeft[n] < 0 then Exit;
    if ASTKind[ASTLeft[n]] <> AN_IDENT then Exit;
    s := ASTIVal[ASTLeft[n]];
    if s < 0 then Exit;
    ci := SymCount - 1;
    while (ci >= 0) and not Result do
    begin
      Result := SymCellPtr[ci] = s;
      Dec(ci);
    end;
  end
  else if ASTKind[n] = AN_FIELD then
  begin
    if (ASTLeft[n] < 0) or (IntToTypeKind(ASTTk[ASTLeft[n]]) <> tyClass) then Exit;
    ci := ResolveNodeRec(ASTLeft[n]) - REC_UCLASS_BASE;
    if (ci < 0) or (ci >= UClsCount) then Exit;
    if not UClsCaseSensFields[ci] then Exit;      { written in Pascal }
    if PyShInit and (ASTKind[ASTLeft[n]] = AN_IDENT) then
      if Syms[ASTIVal[ASTLeft[n]]].Name = Syms[Procs[CurProc].Params[0].SymIdx].Name then Exit;
    Result := True;
  end;
end;

function PyShHere(n: Integer): Boolean;
begin
  Result := PyShIsSlot(n);
  if Result then Result := PyShVaries(n);
end;

procedure PyShWalk(n: Integer; place: Boolean); forward;

{ The children of a node that is a place to store in, or whose address goes on }
procedure PyShWalkPlace(n: Integer);
begin
  if n < 0 then Exit;
  if ASTKind[n] = AN_FIELD then
    PyShWalk(ASTLeft[n], IntToTypeKind(ASTTk[ASTLeft[n]]) <> tyClass)
  else if (ASTKind[n] <> AN_IDENT) and not PyShHere(n) then PyShWalk(n, True);
end;

procedure PyShStore(n: Integer);
{ slot := value  ->  temp := value; swap(temp, slot) }
var l, t, a: Integer; tk: TTypeKind;
begin
  l := PyShCopy(ASTLeft[n]);      { `x += 1` has one node for both sides }
  PyShWalk(ASTRight[n], False);
  tk := IntToTypeKind(ASTTk[l]);
  if ASTKind[l] = AN_IDENT then t := PyShTemp(tk, Syms[ASTIVal[l]].RecName)
  else if tk = tyClass then t := PyShTemp(tk, ResolveNodeRec(l))
  else t := PyShTemp(tk, REC_NONE);
  PyShWalkPlace(l);
  a := PyShCopy(n);
  PyShSetL(a, PyMakeIdent(t));
  ASTKind[n] := AN_COMMA;
  ASTLeft[n] := a;
  PyShSetR(n, PyShCall('PyShPut' + PyShSuffix(tk), PyShAddr(PyMakeIdent(t)), PyShAddr(l)));
  ASTTk[n] := Ord(tyUnknown);
end;

procedure PyShLoad(n: Integer);
{ slot  ->  (get(temp, slot), temp) }
var l, t: Integer; tk: TTypeKind;
begin
  l := PyShCopy(n);
  tk := IntToTypeKind(ASTTk[l]);
  if ASTKind[l] = AN_IDENT then t := PyShTemp(tk, Syms[ASTIVal[l]].RecName)
  else if tk = tyClass then t := PyShTemp(tk, ResolveNodeRec(l))
  else t := PyShTemp(tk, REC_NONE);
  PyShWalkPlace(l);
  ASTKind[n] := AN_COMMA;
  PyShSetL(n, PyShCall('PyShGet' + PyShSuffix(tk), PyShAddr(PyMakeIdent(t)), PyShAddr(l)));
  PyShSetR(n, PyMakeIdent(t));
end;

procedure PyShStmt(n: Integer);
{ One statement of an AN_SEQ: what it took is dropped behind it }
var mark, i, s, tail: Integer; drop: Integer;
begin
  mark := PyShNow.N;
  PyShWalk(ASTLeft[n], False);
  if PyShNow.N = mark then Exit;
  tail := -1;
  for i := PyShNow.N - 1 downto mark do
  begin
    s := PyShNow.Sym[i];
    drop := AllocNode(AN_SEQ);
    PyShSetL(drop, PyShCall('PyShDrop' + PyShSuffix(Syms[s].TypeKind), PyShAddr(PyMakeIdent(s)), -1));
    ASTRight[drop] := tail;
    tail := drop;
    PyShPush(PyShFree, s);
  end;
  PyShNow.N := mark;
  drop := tail;
  while ASTRight[drop] >= 0 do drop := ASTRight[drop];
  ASTRight[drop] := ASTRight[n];
  ASTRight[n] := tail;
end;

procedure PyShArgs(n: Integer);
var a, k, p: Integer; ref: Boolean;
begin
  p := ASTIVal[n];
  a := ASTLeft[n];
  k := 0;
  while a >= 0 do
  begin
    ref := False;
    if (p >= 0) and (p < ProcCount) then
      if k < Procs[p].ParamCount then
        ref := Procs[p].Params[k].IsRef and not ProcParamIsConst[p * MAX_PROC_PARAMS + k];
    PyShWalk(ASTLeft[a], ref);
    a := ASTRight[a];
    Inc(k);
  end;
end;

procedure PyShWalk(n: Integer; place: Boolean);
var next: Integer;
begin
  while n >= 0 do
  begin
    if n >= Length(PyShSeen) then SetLength(PyShSeen, 2 * n + 1024);
    if PyShSeen[n] = PyShRun then Exit;
    PyShSeen[n] := PyShRun;
    next := -1;
    if ASTKind[n] = AN_SEQ then
    begin
      next := ASTRight[n];
      PyShStmt(n);
    end
    else if (ASTKind[n] = AN_ASSIGN) and PyShHere(ASTLeft[n]) then PyShStore(n)
    else if ASTKind[n] = AN_ASSIGN then
    begin
      PyShWalk(ASTRight[n], False);
      PyShWalkPlace(ASTLeft[n]);
    end
    else if ASTKind[n] = AN_ADDR then PyShWalkPlace(ASTLeft[n])
    else if PyShHere(n) then
    begin
      if place then PyShWalkPlace(n) else PyShLoad(n);
    end
    else if ASTKind[n] = AN_FIELD then PyShWalkPlace(n)
    else if (ASTKind[n] = AN_CALL) or (ASTKind[n] = AN_VIRTUAL_CALL) then PyShArgs(n)
    else if not (ASTKind[n] in [AN_IDENT, AN_INT_LIT, AN_STR_LIT, AN_FLOAT_LIT]) then
    begin
      PyShWalk(ASTChildLeft(n), place);
      next := ASTChildRight(n);
    end;
    n := next;
  end;
end;

{ Does the def at token f say `.start(`, or `submit`: another thread may see self }
function PyShStarts(f: Integer): Boolean;
var i: Integer;
begin
  Result := f <= 0;
  if Result then Exit;
  for i := f to PyNcEnd(f) - 1 do
    if PyNcIs(i, 'start') or PyNcIs(i, 'submit') or PyNcIs(i, 'start_new_thread') then Result := True;
end;

procedure PyShareRewrite(node: Integer);
var i, k: Integer;
begin
  if (node < 0) or not ThreadSafeMode or not isNilPy or PyTypingPass or not NilPyUserCode then Exit;
  Inc(PyShRun);
  PyShNow.N := 0;
  PyShFree.N := 0;
  PyShInit := False;
  if CurProc >= 0 then
    if Procs[CurProc].ParamCount > 0 then PyShInit := PyNameEndsIn(Procs[CurProc].Name, '__init__') and not PyShStarts(ProcPyDefTok[CurProc]);
  if ASTKind[node] <> AN_SEQ then
  begin
    i := PyShCopy(node);
    ASTKind[node] := AN_SEQ;
    ASTLeft[node] := i;
    ASTRight[node] := -1;
    ASTTk[node] := 0;
  end;
  PyShWalk(node, False);
  { the init routine of a module comes here statement by statement: its start,
    which clears the locals, has been before these temps }
  if CurProc >= 0 then
    for i := 0 to PyShFree.N - 1 do
    begin
      k := PyShCopy(node);
      if Syms[PyShFree.Sym[i]].TypeKind = tyClass then
        PyShSetL(node, PyShCall('PyShNewObj', PyShAddr(PyMakeIdent(PyShFree.Sym[i])), -1))
      else
      begin
        PyShSetL(node, AllocNode(AN_VAR_DECL));
        ASTIVal[ASTLeft[node]] := PyShFree.Sym[i];
        ASTLeft[ASTLeft[node]] := -1;
      end;
      ASTRight[node] := k;
    end;
end;
