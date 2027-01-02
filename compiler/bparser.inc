{ SPDX-License-Identifier: MPL-2.0 }
{ ===== BASIC Parser ===== }

function ParseBStatement: Integer; forward;
function ParseBBlock(endKind1, endKind2: TTokenKind): Integer; forward;

{ ---- GOTO / GOSUB / RETURN (bug-basic-goto-gosub-halts-program) ----
  Line-number jumps ride the shared AN_LABEL/AN_GOTO + GotoLabel* machinery
  the C frontend already uses: a prescan over the main-program tokens finds
  every `GOTO n` / `GOSUB n`, registers a label name "L<n>" per distinct
  target line (and "G<k>" per gosub site for its return point), and
  ParseBBlock emits an AN_LABEL when it meets a line number that is a
  registered target (other line numbers are skipped as before).

  GOSUB/RETURN return addresses use a shift-register stack in one Int64
  (__gosub_ret): each of the (max 63) gosub SITES has a 6-bit id k; GOSUB
  pushes `ret := ret*64 + k`, jumps, and places return label G<k> after
  itself; RETURN pops `id := ret mod 64; ret := ret div 64` and dispatches
  over an if/else chain to the matching G<k>. Depth limit 10 (10*6 = 60
  bits), guarded at runtime: overflow or RETURN-without-GOSUB prints a
  message and halts 1 — never silently wrong, per the ticket's whole point. }

const
  MAX_BASIC_GOSUB_SITES  = 63;    { 6-bit ids in the Int64 shift-register }
  MAX_BASIC_LINE_TARGETS = 512;
  { push guard: one more 6-bit push overflows past this (2^57) }
  BASIC_GOSUB_DEPTH_CAP  = 144115188075855872;

var
  BLineTargetCount: Integer;
  BLineTargetLine : array[0..MAX_BASIC_LINE_TARGETS-1] of Int64;
  BLineTargetNOff : array[0..MAX_BASIC_LINE_TARGETS-1] of Integer;
  BLineTargetNLen : array[0..MAX_BASIC_LINE_TARGETS-1] of Integer;
  BLineTargetPlaced: array[0..MAX_BASIC_LINE_TARGETS-1] of Boolean;
  BGosubSiteCount: Integer;   { ids assigned in token order by the prescan }
  BGosubRetNOff  : array[1..MAX_BASIC_GOSUB_SITES] of Integer;  { "G<k>" }
  BGosubRetNLen  : array[1..MAX_BASIC_GOSUB_SITES] of Integer;
  BGosubParseIdx : Integer;   { id of the LAST gosub met during the parse }
  BGosubRetSym   : Integer;   { __gosub_ret symbol }
  BGosubIdSym    : Integer;   { __gosub_id pop scratch symbol }

function BIntToStr(n: Int64): AnsiString;
var rev, res: AnsiString; i: Integer;
begin
  rev := '';
  if n = 0 then AppendChar(rev, '0')
  else
    while n > 0 do
    begin
      AppendChar(rev, Chr(Ord('0') + (n mod 10)));
      n := n div 10;
    end;
  res := '';
  for i := Length(rev) downto 1 do AppendChar(res, rev[i]);
  Result := res;
end;

{ case-insensitive text check of an arbitrary token (BASIC is case-blind) }
function BTokTextIs(i: Integer; const kw: AnsiString): Boolean;
var s, lower: AnsiString; j: Integer;
begin
  Result := False;
  if Tokens[i].Kind <> tkIdent then Exit;
  s := GetTokenStr(i);
  if Length(s) <> Length(kw) then Exit;
  SetLength(lower, Length(s));
  for j := 1 to Length(s) do
  begin
    if s[j] in ['A'..'Z'] then lower[j] := Chr(Ord(s[j]) + 32)
    else lower[j] := s[j];
  end;
  Result := lower = kw;
end;

function BCurIs(const kw: AnsiString): Boolean;
begin
  Result := (CurTok.Kind = tkIdent) and BTokTextIs(TokPos - 1, kw);
end;

{ store a synthetic name / message into TokChars, return its offset }
function BStoreChars(const s: AnsiString): Integer;
var i: Integer;
begin
  Result := TokCharLen;
  for i := 1 to Length(s) do
  begin
    if not TokCharFits(TokCharLen + 1) then Error('BASIC: token char buffer overflow');
    TokChars[TokCharLen] := s[i];
    Inc(TokCharLen);
  end;
end;

procedure BAddGotoLabel(off, len: Integer);
begin
  if GotoLabelCount >= MAX_GOTO_LABELS then Error('BASIC: too many labels');
  GotoLabelNOff[GotoLabelCount] := off;
  GotoLabelNLen[GotoLabelCount] := len;
  GotoLabelCodePos[GotoLabelCount] := -1;
  GotoLabelIRId[GotoLabelCount] := -1;
  Inc(GotoLabelCount);
end;

function BFindLineTarget(line: Int64): Integer;
var i: Integer;
begin
  Result := -1;
  for i := 0 to BLineTargetCount - 1 do
    if BLineTargetLine[i] = line then begin Result := i; Exit; end;
end;

procedure BScanJumpTargets;
var i: Integer; nm: AnsiString; isGosub: Boolean;
begin
  BLineTargetCount := 0; BGosubSiteCount := 0; BGosubParseIdx := 0;
  i := 0;
  while i + 1 < MainProgramTokCount do
  begin
    isGosub := BTokTextIs(i, 'gosub');
    if (isGosub or BTokTextIs(i, 'goto')) and (Tokens[i + 1].Kind = tkInteger) then
    begin
      if BFindLineTarget(Tokens[i + 1].IVal) < 0 then
      begin
        if BLineTargetCount >= MAX_BASIC_LINE_TARGETS then
          Error('BASIC: too many distinct GOTO/GOSUB target lines');
        nm := 'L' + BIntToStr(Tokens[i + 1].IVal);
        BLineTargetLine[BLineTargetCount] := Tokens[i + 1].IVal;
        BLineTargetNOff[BLineTargetCount] := BStoreChars(nm);
        BLineTargetNLen[BLineTargetCount] := Length(nm);
        BLineTargetPlaced[BLineTargetCount] := False;
        BAddGotoLabel(BLineTargetNOff[BLineTargetCount], BLineTargetNLen[BLineTargetCount]);
        Inc(BLineTargetCount);
      end;
      if isGosub then
      begin
        if BGosubSiteCount >= MAX_BASIC_GOSUB_SITES then
          Error('BASIC: more than 63 GOSUB statements (shift-register return-stack limit)');
        Inc(BGosubSiteCount);
        nm := 'G' + BIntToStr(BGosubSiteCount);
        BGosubRetNOff[BGosubSiteCount] := BStoreChars(nm);
        BGosubRetNLen[BGosubSiteCount] := Length(nm);
        BAddGotoLabel(BGosubRetNOff[BGosubSiteCount], BGosubRetNLen[BGosubSiteCount]);
      end;
      Inc(i, 2);
    end
    else
      Inc(i);
  end;
end;

{ small node builders, local names to avoid cross-frontend coupling }
function BMkInt(v: Int64): Integer;
begin
  Result := AllocNode(AN_INT_LIT);
  ASTIVal[Result] := v;
  ASTTk[Result] := Ord(tyInt64);
end;

function BMkIdentN(symIdx: Integer): Integer;
begin
  Result := AllocNode(AN_IDENT);
  ASTIVal[Result] := symIdx;
  ASTTk[Result] := Ord(Syms[symIdx].TypeKind);
end;

function BMkAssign(l, r: Integer): Integer;
begin
  Result := AllocNode(AN_ASSIGN);
  ASTLeft[Result] := l;
  ASTRight[Result] := r;
  ASTTk[Result] := Ord(tyUnknown);
end;

function BMkBin(op: TTokenKind; l, r: Integer; tk: TTypeKind): Integer;
begin
  Result := AllocNode(AN_BINOP);
  ASTIVal[Result] := Ord(op);
  ASTLeft[Result] := l;
  ASTRight[Result] := r;
  ASTTk[Result] := Ord(tk);
end;

function BMkGoto(nOff, nLen: Integer): Integer;
begin
  Result := AllocNode(AN_GOTO);
  ASTSOffset[Result] := nOff;
  ASTSLen[Result] := nLen;
  ASTTk[Result] := Ord(tyUnknown);
end;

{ append stmt to an AN_SEQ chain (head = -1 starts one); returns the head }
function BSeqAppend(head, stmt: Integer): Integer;
var curr: Integer;
begin
  if stmt = -1 then begin Result := head; Exit; end;
  if head = -1 then
  begin
    Result := AllocNode(AN_SEQ);
    ASTLeft[Result] := stmt;
    ASTRight[Result] := -1;
    Exit;
  end;
  curr := head;
  while ASTRight[curr] <> -1 do curr := ASTRight[curr];
  ASTRight[curr] := AllocNode(AN_SEQ);
  curr := ASTRight[curr];
  ASTLeft[curr] := stmt;
  ASTRight[curr] := -1;
  Result := head;
end;

{ PRINT "<msg>"; HALT 1 — the runtime-error tail for the gosub guards }
function BMkRuntimeError(const msg: AnsiString): Integer;
var wr, arg, lit, halt: Integer; off: Integer;
begin
  off := BStoreChars(msg);
  lit := AllocNode(AN_STR_LIT);
  ASTSOffset[lit] := off;
  ASTSLen[lit] := Length(msg);
  ASTTk[lit] := Ord(tyString);
  arg := AllocNode(AN_ARG);
  ASTLeft[arg] := lit;
  ASTRight[arg] := -1;
  wr := AllocNode(AN_WRITE);
  ASTKind[wr] := AN_WRITELN;
  ASTLeft[wr] := arg;
  halt := AllocNode(AN_HALT);
  ASTLeft[halt] := BMkInt(1);
  ASTTk[halt] := Ord(tyUnknown);
  Result := BSeqAppend(BSeqAppend(-1, wr), halt);
end;

function BMkIf(cond, thenN, elseN: Integer): Integer;
var pairNode: Integer;
begin
  Result := AllocNode(AN_IF);
  ASTLeft[Result] := cond;
  pairNode := AllocNode(AN_PAIR);
  ASTLeft[pairNode] := thenN;
  ASTRight[pairNode] := elseN;
  ASTRight[Result] := pairNode;
  ASTTk[Result] := Ord(tyUnknown);
end;

function ParseBPrint: Integer;
var
  node, argNode, lastArg, exprNode: Integer;
begin
  node := AllocNode(AN_WRITE);
  ASTKind[node] := AN_WRITELN;
  
  lastArg := -1;
  repeat
    ParseExpr;
    exprNode := CurASTNode;
    argNode := AllocNode(AN_ARG);
    ASTLeft[argNode] := exprNode;
    ASTRight[argNode] := -1;
    
    if lastArg = -1 then
      ASTLeft[node] := argNode
    else
      ASTRight[lastArg] := argNode;
    lastArg := argNode;
  until not Eat(tkComma);
  
  Result := node;
end;

function BVarTypeForInit(rhsNode: Integer): TTypeKind;
{ The type a BASIC variable takes from its initialiser.

  BASIC has no character type, no `A$` sigil and no type declarations -- a
  variable is whatever its first assignment says it is, and there are exactly
  two spellings it can hold: a number or a string. So a ONE-CHARACTER literal is
  a string here, and this is where that had to be said.

  It was not, and both copies of this rule read `ASTTk = tyString` alone. The
  RHS comes from the shared Pascal expression parser, which tags `'x'` as
  tyChar and `'xy'` as tyString -- so `DIM m = "x" : PRINT m` fell through to
  tyInteger and printed **120**, while `DIM m = "hello"` printed hello and
  `PRINT "x"` written directly printed x. A silent wrong answer in a two-line
  program, reachable only through a variable, and only for a literal of length
  one. bug-a-basic-prints-a-string-variable-as-its-character-code

  Note this is NOT a case of teaching BASIC about tyChar: it is normalising the
  ONE shape BASIC actually has (devdocs/dev/normalise-dont-special-case.md).
  A frozen tyString variable is what every downstream BASIC path already
  handles; a tyChar variable is a third shape nothing here supports. The two
  call sites -- `DIM`/`VAR` and the LET-less `I = <expr>` form -- had drifted
  into two copies of the rule, which is how one of them would have been fixed
  and the other left. }
begin
  if (ASTTk[rhsNode] = Ord(tyString)) or
     (ASTTk[rhsNode] = Ord(tyAnsiString)) or
     (ASTTk[rhsNode] = Ord(tyChar)) then
    BVarTypeForInit := tyString
  else
    BVarTypeForInit := tyInteger;
end;

function ParseBStatement: Integer;
var
  stmtNode: Integer;
  vname: AnsiString;
  symIdx: Integer;
  lhsNode, rhsNode: Integer;
  vtype: TTypeKind;
  condNode, thenNode, elseNode, pairNode: Integer;
  bodyNode, whileNode: Integer;
  initNode, limitNode: Integer;
  stepVal: Int64;
  bodySeq: Integer;
  lhsValNode, lhsIncNode, stepConstNode, lhsValIncNode, addNode, incAssignNode, initAssignNode, curr: Integer;
  procIdx: Integer;
  tgtIdx, gk, lblNode, dispNode: Integer;
begin
  stmtNode := -1;

  if CurTok.Kind = tkUses then
  begin
    Next;
    if CurTok.Kind <> tkIdent then Error('BASIC uses: expected unit name');
    vname := CurTok.SVal;
    Next;
    ParseUsesUnit(vname);
  end
  else if CurTok.Kind = tkVar then
  begin
    Next;
    if CurTok.Kind <> tkIdent then Error('Expected identifier');
    vname := CurTok.SVal;
    Next;
    if CurTok.Kind <> tkEq then Error('Expected =');
    Next;
    ParseExpr;
    rhsNode := CurASTNode;
    
    symIdx := FindSym(vname);
    if symIdx < 0 then
    begin
      vtype := BVarTypeForInit(rhsNode);
      symIdx := AllocVar(vname, vtype);
    end;
    
    lhsNode := AllocNode(AN_IDENT);
    ASTIVal[lhsNode] := symIdx;
    ASTTk[lhsNode] := Ord(Syms[symIdx].TypeKind);

    stmtNode := AllocNode(AN_ASSIGN);
    ASTLeft[stmtNode] := lhsNode;
    ASTRight[stmtNode] := rhsNode;
    ASTTk[stmtNode] := Ord(tyUnknown);
  end
  else if CurTok.Kind = tkwriteln then
  begin
    Next;
    stmtNode := ParseBPrint;
  end
  else if CurTok.Kind = tkIf then
  begin
    Next;
    ParseExpr;
    condNode := CurASTNode;
    Expect(tkThen, 'THEN');
    
    if CurTok.Kind = tkSemicolon then
    begin
      Next;
      thenNode := ParseBBlock(tkElse, tkEnd);
      elseNode := -1;
      if CurTok.Kind = tkElse then
      begin
        Next;
        if CurTok.Kind = tkSemicolon then Next;
        elseNode := ParseBBlock(tkEnd, tkEOF);
      end;
      Expect(tkEnd, 'END');
      Expect(tkIf, 'IF');
    end
    else
    begin
      thenNode := ParseBStatement();
      elseNode := -1;
      if Eat(tkElse) then
        elseNode := ParseBStatement();
    end;
      
    stmtNode := AllocNode(AN_IF);
    ASTLeft[stmtNode] := condNode;
    pairNode := AllocNode(AN_PAIR);
    ASTLeft[pairNode] := thenNode;
    ASTRight[pairNode] := elseNode;
    ASTRight[stmtNode] := pairNode;
    ASTTk[stmtNode] := Ord(tyUnknown);
  end
  else if CurTok.Kind = tkWhile then
  begin
    Next;
    ParseExpr;
    condNode := CurASTNode;
    bodyNode := ParseBBlock(tkEnd, tkEOF);
    Expect(tkEnd, 'WEND');
    
    stmtNode := AllocNode(AN_WHILE);
    ASTLeft[stmtNode] := condNode;
    ASTRight[stmtNode] := bodyNode;
    ASTTk[stmtNode] := Ord(tyUnknown);
  end
  else if CurTok.Kind = tkFor then
  begin
    Next;
    if CurTok.Kind <> tkIdent then Error('Expected identifier after FOR');
    vname := CurTok.SVal;
    Next;
    
    symIdx := FindSym(vname);
    if symIdx < 0 then
      symIdx := AllocVar(vname, tyInteger);
      
    Expect(tkEq, '=');
    ParseExpr;
    initNode := CurASTNode;
    
    Expect(tkTo, 'TO');
    ParseExpr;
    limitNode := CurASTNode;
    
    stepVal := 1;
    if Eat(tkTo) then
    begin
      if CurTok.Kind <> tkInteger then Error('Expected step integer');
      stepVal := CurTok.IVal;
      Next;
    end;
    
    bodySeq := ParseBBlock(tkEnd, tkEOF);
    Expect(tkEnd, 'NEXT');
    if CurTok.Kind = tkIdent then Next;
    
    lhsNode := AllocNode(AN_IDENT);
    ASTIVal[lhsNode] := symIdx;
    ASTTk[lhsNode] := Ord(Syms[symIdx].TypeKind);
    
    initAssignNode := AllocNode(AN_ASSIGN);
    ASTLeft[initAssignNode] := lhsNode;
    ASTRight[initAssignNode] := initNode;
    ASTTk[initAssignNode] := Ord(tyUnknown);
    
    lhsValNode := AllocNode(AN_IDENT);
    ASTIVal[lhsValNode] := symIdx;
    ASTTk[lhsValNode] := Ord(Syms[symIdx].TypeKind);
    
    condNode := AllocNode(AN_BINOP);
    ASTIVal[condNode] := Ord(tkLe);
    ASTLeft[condNode] := lhsValNode;
    ASTRight[condNode] := limitNode;
    ASTTk[condNode] := Ord(tyBoolean);
    
    lhsIncNode := AllocNode(AN_IDENT);
    ASTIVal[lhsIncNode] := symIdx;
    ASTTk[lhsIncNode] := Ord(Syms[symIdx].TypeKind);
    
    stepConstNode := AllocNode(AN_INT_LIT);
    ASTIVal[stepConstNode] := stepVal;
    ASTTk[stepConstNode] := Ord(tyInteger);
    
    lhsValIncNode := AllocNode(AN_IDENT);
    ASTIVal[lhsValIncNode] := symIdx;
    ASTTk[lhsValIncNode] := Ord(Syms[symIdx].TypeKind);
    
    addNode := AllocNode(AN_BINOP);
    ASTIVal[addNode] := Ord(tkPlus);
    ASTLeft[addNode] := lhsValIncNode;
    ASTRight[addNode] := stepConstNode;
    ASTTk[addNode] := Ord(tyInteger);
    
    incAssignNode := AllocNode(AN_ASSIGN);
    ASTLeft[incAssignNode] := lhsIncNode;
    ASTRight[incAssignNode] := addNode;
    ASTTk[incAssignNode] := Ord(tyUnknown);
    
    if bodySeq = -1 then
      bodySeq := incAssignNode
    else
    begin
      curr := bodySeq;
      while ASTRight[curr] <> -1 do
        curr := ASTRight[curr];
      ASTRight[curr] := AllocNode(AN_SEQ);
      curr := ASTRight[curr];
      ASTLeft[curr] := incAssignNode;
      ASTRight[curr] := -1;
    end;
    
    whileNode := AllocNode(AN_WHILE);
    ASTLeft[whileNode] := condNode;
    ASTRight[whileNode] := bodySeq;
    ASTTk[whileNode] := Ord(tyUnknown);
    
    stmtNode := AllocNode(AN_SEQ);
    ASTLeft[stmtNode] := initAssignNode;
    ASTRight[stmtNode] := AllocNode(AN_SEQ);
    ASTLeft[ASTRight[stmtNode]] := whileNode;
    ASTRight[ASTRight[stmtNode]] := -1;
  end
  else if CurTok.Kind = tkEnd then
  begin
    Next;
    stmtNode := AllocNode(AN_HALT);
    ASTTk[stmtNode] := Ord(tyUnknown);
  end
  else if BCurIs('goto') then
  begin
    Next;
    if CurTok.Kind <> tkInteger then Error('BASIC: expected line number after GOTO');
    tgtIdx := BFindLineTarget(CurTok.IVal);
    if tgtIdx < 0 then Error('BASIC: internal error — GOTO target missed by prescan');
    Next;
    stmtNode := BMkGoto(BLineTargetNOff[tgtIdx], BLineTargetNLen[tgtIdx]);
  end
  else if BCurIs('gosub') then
  begin
    Next;
    if CurTok.Kind <> tkInteger then Error('BASIC: expected line number after GOSUB');
    tgtIdx := BFindLineTarget(CurTok.IVal);
    if tgtIdx < 0 then Error('BASIC: internal error — GOSUB target missed by prescan');
    Next;
    { site id in token order — the prescan assigned them the same way }
    Inc(BGosubParseIdx);
    gk := BGosubParseIdx;
    if gk > BGosubSiteCount then Error('BASIC: internal error — GOSUB site count mismatch');
    { 1) depth guard  2) push id  3) jump  4) return label G<k> }
    stmtNode := BSeqAppend(-1,
      BMkIf(BMkBin(tkGe, BMkIdentN(BGosubRetSym), BMkInt(BASIC_GOSUB_DEPTH_CAP), tyBoolean),
            BMkRuntimeError('RUNTIME ERROR: GOSUB nesting deeper than 10'), -1));
    stmtNode := BSeqAppend(stmtNode,
      BMkAssign(BMkIdentN(BGosubRetSym),
                BMkBin(tkPlus,
                       BMkBin(tkStar, BMkIdentN(BGosubRetSym), BMkInt(64), tyInt64),
                       BMkInt(gk), tyInt64)));
    stmtNode := BSeqAppend(stmtNode, BMkGoto(BLineTargetNOff[tgtIdx], BLineTargetNLen[tgtIdx]));
    lblNode := AllocNode(AN_LABEL);
    ASTSOffset[lblNode] := BGosubRetNOff[gk];
    ASTSLen[lblNode] := BGosubRetNLen[gk];
    ASTTk[lblNode] := Ord(tyUnknown);
    stmtNode := BSeqAppend(stmtNode, lblNode);
  end
  else if CurTok.Kind = tkExit then
  begin
    Next;
    if CurProc >= 0 then
    begin
      { RETURN inside a proc = plain function return }
      stmtNode := AllocNode(AN_EXIT);
      ASTTk[stmtNode] := Ord(tyUnknown);
    end
    else
    begin
      { main-line RETURN = gosub return: pop the shift-register, dispatch
        to the matching G<k>; id 0 = stack empty = RETURN without GOSUB. }
      dispNode := BMkRuntimeError('RUNTIME ERROR: RETURN without GOSUB');
      for gk := BGosubSiteCount downto 1 do
        dispNode := BMkIf(BMkBin(tkEq, BMkIdentN(BGosubIdSym), BMkInt(gk), tyBoolean),
                          BMkGoto(BGosubRetNOff[gk], BGosubRetNLen[gk]),
                          dispNode);
      stmtNode := BSeqAppend(-1,
        BMkAssign(BMkIdentN(BGosubIdSym),
                  BMkBin(tkMod, BMkIdentN(BGosubRetSym), BMkInt(64), tyInt64)));
      stmtNode := BSeqAppend(stmtNode,
        BMkAssign(BMkIdentN(BGosubRetSym),
                  BMkBin(tkDiv, BMkIdentN(BGosubRetSym), BMkInt(64), tyInt64)));
      stmtNode := BSeqAppend(stmtNode, dispNode);
    end;
  end;
  
  if stmtNode = -1 then
  begin
    if CurTok.Kind = tkIdent then
    begin
      vname := CurTok.SVal;
      symIdx := FindSym(vname);
      if symIdx < 0 then
      begin
        procIdx := FindProc(vname);
        if procIdx >= 0 then
        begin
          ParseExpr;
          stmtNode := CurASTNode;
        end
        else
        begin
          { CurTok is Tokens[TokPos-1], so the token AFTER the identifier is
            Tokens[TokPos] — the old TokPos+1 check looked one too far and
            made every LET-less first assignment (`I = 0`) an "Undefined
            variable" error (pre-existing off-by-one, verified against the
            pinned stable binary while fixing the GOTO ticket). }
          if (TokPos < TokCount) and (Tokens[TokPos].Kind = tkEq) then
          begin
            Next;
            Next;
            ParseExpr;
            rhsNode := CurASTNode;
            vtype := BVarTypeForInit(rhsNode);
            symIdx := AllocVar(vname, vtype);
            
            lhsNode := AllocNode(AN_IDENT);
            ASTIVal[lhsNode] := symIdx;
            ASTTk[lhsNode] := Ord(Syms[symIdx].TypeKind);

            stmtNode := AllocNode(AN_ASSIGN);
            ASTLeft[stmtNode] := lhsNode;
            ASTRight[stmtNode] := rhsNode;
            ASTTk[stmtNode] := Ord(tyUnknown);
          end
          else
            Error('Undefined variable or procedure: ' + vname);
        end;
      end
      else
      begin
        Next;
        if CurTok.Kind <> tkEq then Error('Expected =');
        Next;
        ParseExpr;
        rhsNode := CurASTNode;

        lhsNode := AllocNode(AN_IDENT);
        ASTIVal[lhsNode] := symIdx;
        ASTTk[lhsNode] := Ord(Syms[symIdx].TypeKind);

        stmtNode := AllocNode(AN_ASSIGN);
        ASTLeft[stmtNode] := lhsNode;
        ASTRight[stmtNode] := rhsNode;
        ASTTk[stmtNode] := Ord(tyUnknown);
      end;
    end;
  end;
  
  Result := stmtNode;
end;

function ParseBBlock(endKind1, endKind2: TTokenKind): Integer;
var
  stmtList, lastStmt, stmtNode, lblNode: Integer;
begin
  stmtList := -1;
  lastStmt := -1;
  while (CurTok.Kind <> tkEOF) and (TokPos - 1 < MainProgramTokCount) and (CurTok.Kind <> endKind1) and (CurTok.Kind <> endKind2) do
  begin
    if CurTok.Kind = tkSemicolon then
    begin
      Next;
    end
    else if CurTok.Kind = tkInteger then
    begin
      { a line number: emit an AN_LABEL if some GOTO/GOSUB targets it,
        otherwise skip it as before }
      stmtNode := BFindLineTarget(CurTok.IVal);
      if stmtNode >= 0 then
      begin
        if BLineTargetPlaced[stmtNode] then
          Error('BASIC: duplicate line number ' + BIntToStr(CurTok.IVal) + ' (GOTO/GOSUB target)');
        BLineTargetPlaced[stmtNode] := True;
        lblNode := AllocNode(AN_LABEL);
        ASTSOffset[lblNode] := BLineTargetNOff[stmtNode];
        ASTSLen[lblNode] := BLineTargetNLen[stmtNode];
        ASTTk[lblNode] := Ord(tyUnknown);
        if stmtList = -1 then
        begin
          stmtList := AllocNode(AN_SEQ);
          ASTLeft[stmtList] := lblNode;
          ASTRight[stmtList] := -1;
          lastStmt := stmtList;
        end
        else
        begin
          ASTRight[lastStmt] := AllocNode(AN_SEQ);
          lastStmt := ASTRight[lastStmt];
          ASTLeft[lastStmt] := lblNode;
          ASTRight[lastStmt] := -1;
        end;
      end;
      Next;
    end
    else
    begin
      stmtNode := ParseBStatement;
      if stmtNode <> -1 then
      begin
        if stmtList = -1 then
        begin
          stmtList := AllocNode(AN_SEQ);
          ASTLeft[stmtList] := stmtNode;
          ASTRight[stmtList] := -1;
          lastStmt := stmtList;
        end
        else
        begin
          ASTRight[lastStmt] := AllocNode(AN_SEQ);
          lastStmt := ASTRight[lastStmt];
          ASTLeft[lastStmt] := stmtNode;
          ASTRight[lastStmt] := -1;
        end;
      end;
    end;
  end;
  Result := stmtList;
end;

function BSourceUsesAUnit: Boolean;
{ Does this .bas source contain a USES statement?

  It reads like a stylistic question and it is not: the emitted AnsiString
  runtime is a set of SHIMS, and every shim's actual body is a builtinheap
  procedure (`AnsiStrFromLiteralAddr` is nine pushes around
  `EmitCallProc(FindProc('PXXStrFromLit'))`). BASIC pulls builtinheap through
  exactly one door -- `USES <unit>` during the parse -- so "will builtinheap be
  here" and "does this source say USES" are the SAME question, and it is the
  only honest predicate for whether the shims can be emitted.

  IT IS ONE OF TWO DOORS SINCE 2026-09-22, AND THE FUNCTION NAME NO LONGER
  ANSWERS THE QUESTION ON ITS OWN. `USES` was the only way builtinheap could
  reach a BASIC program while this driver was the one skeleton frontend that
  never called PullTargetRuntimeUnits -- which is why `10 PRINT A` refused on
  riscv32 and xtensa with `PXXWriteDecW not found`. Now that the call is here,
  those two targets get builtinheap with no USES anywhere, so this scan is
  still TRUE about what it measures and no longer sufficient for what the
  caller needs. Read the caller's `bPullsBuiltinHeap`, not this: it ORs in
  TargetCodegenCallsHeapRuntime and is the honest answer to "will builtinheap
  be here". Deliberately NOT folded into this function, because a scan named
  for a source construct that silently also answers about the target is the
  shape that produced the bug above.
  bug-a-a-basic-program-cannot-print-anything-on-riscv32-or-xtensa

  DetectPascalRuntimeNeeds cannot answer it either, and THE REASON CHANGED ON
  2026-09-22 WHILE THE ANSWER DID NOT. What this paragraph used to say, and
  what was true when it was written: `needsAnsiRuntime` was
  `PasDefineExists('PXX_MANAGED_STRING')` first thing, PasInitDefines
  (paslexer.inc) defined PXX_MANAGED_STRING unconditionally, so for EVERY
  program in every frontend it returned True and then set needsHeap from it --
  not a discriminator, a constant. That is why a unit-free `10 PRINT "hello"`
  got the shim, and the shim called a builtinheap body that was never going to
  arrive.

  523833fde retired that: needsAnsiRuntime now starts False and is set from
  evidence, so it is a real discriminator. It is still the wrong one HERE,
  for a reason that was always the deeper one -- it answers "does this program
  use managed strings", and the question this function asks is "will
  builtinheap BE HERE", which for BASIC is decided by `USES` and by nothing
  else. A BASIC program can want a string and still have no door for the body
  to arrive through. Do not replace this scan with that flag now that the flag
  works.
  bug-a-a-unit-free-basic-program-calls-a-helper-it-never-emits }
var i: Integer;
begin
  BSourceUsesAUnit := False;
  for i := 0 to TokCount - 1 do
    if Tokens[i].Kind = tkUses then
    begin
      BSourceUsesAUnit := True;
      Exit;
    end;
end;

function BSourceOperatesOnStrings: Boolean;
{ Does this program CONCATENATE or COMPARE strings? Those lower onto
  PXXStrConcat / PXXStrEq through the emitted AnsiString shims, whose bodies are
  builtinheap procedures. On riscv32, xtensa, aarch64 and arm32 the target pull
  brings builtinheap anyway; on x86-64 and i386 nothing did. `DIM s = "abc" /
  DIM t = "def" / PRINT s + t` was `call to a runtime stub that was never
  emitted` on x86-64 and `PXXStrConcat not found` on i386, and printed abcdef
  on the other four.

  A TOKEN scan, because the answer is needed before the parse (see
  PullTargetRuntimeUnits' position comment below: pulling after any AST exists
  moves the symbol table under it). It is deliberately an OVER-approximation
  in one direction only. A false True costs size (the program links
  builtinheap, as it would on four targets anyway); a false False is the
  compiler error above. So:
    string-valued names: a name assigned (statement-start `name =`, after
    DIM/LET/THEN/ELSE/a line number) from an expression that contains a
    string literal or another string-valued name, iterated to a fixpoint;
    an operation: `+` or a comparison with a string literal or a
    string-valued name directly on either side, an assignment `=` excepted.
  `PRINT "x"` and `DIM b = "hello" / PRINT b` stay False: printing and
  storing a string need no builtinheap body, and those programs keep their
  4 KB size.
  bug-a-basic-string-concat-in-a-unit-free-program-is-a-compiler-error }
const MAXSN = 256;
var names: array[0..MAXSN-1] of AnsiString;
    nNames, i, j, k: Integer; changed, isStr: Boolean; nm: AnsiString;

  function BStrStmtStart(t: Integer): Boolean;
  begin
    if t <= 0 then begin BStrStmtStart := True; Exit; end;
    case Tokens[t-1].Kind of
      tkSemicolon, tkVar, tkThen, tkElse: BStrStmtStart := True;
      tkInteger: BStrStmtStart := (t-1 = 0) or (Tokens[t-2].Kind = tkSemicolon);
    else BStrStmtStart := False;
    end;
  end;

  function BStrIsAssignEq(t: Integer): Boolean;
  begin
    BStrIsAssignEq := (Tokens[t].Kind = tkEq) and (t >= 1) and
                  (Tokens[t-1].Kind = tkIdent) and BStrStmtStart(t-1);
  end;

  function BStrKnown(const n: AnsiString): Boolean;
  var q: Integer;
  begin
    BStrKnown := False;
    for q := 0 to nNames - 1 do
      if names[q] = n then begin BStrKnown := True; Exit; end;
  end;

  function BStrStringish(t: Integer): Boolean;
  begin
    BStrStringish := False;
    if (t < 0) or (t >= TokCount) then Exit;
    if Tokens[t].Kind = tkString then BStrStringish := True
    else if Tokens[t].Kind = tkIdent then BStrStringish := BStrKnown(ULower(GetTokenStr(t)));
  end;

begin
  BSourceOperatesOnStrings := False;
  nNames := 0;
  repeat
    changed := False;
    for i := 1 to TokCount - 1 do
      if BStrIsAssignEq(i) then
      begin
        nm := ULower(GetTokenStr(i-1));
        if BStrKnown(nm) then Continue;
        isStr := False;
        j := i + 1;
        while (j < TokCount) and not (Tokens[j].Kind in [tkSemicolon, tkEOF, tkElse]) do
        begin
          if BStrStringish(j) then begin isStr := True; Break; end;
          Inc(j);
        end;
        if isStr then
        begin
          if nNames >= MAXSN then begin BSourceOperatesOnStrings := True; Exit; end;
          names[nNames] := nm; Inc(nNames); changed := True;
        end;
      end;
  until not changed;
  for k := 0 to TokCount - 1 do
    if (Tokens[k].Kind in [tkPlus, tkEq, tkNeq, tkLt, tkLe, tkGt, tkGe]) and
       not BStrIsAssignEq(k) and (BStrStringish(k - 1) or BStrStringish(k + 1)) then
    begin
      BSourceOperatesOnStrings := True;
      Exit;
    end;
end;

procedure ParseBProgram;
var
  stmtList: Integer;
  jmpPatch, i: Integer;
  bPullsBuiltinHeap: Boolean;   { see its computation -- USES *or* the target }
  bStrOps: Boolean;             { BSourceOperatesOnStrings, computed once }
begin
  { The whole starting checklist, in one call. This driver is the reason the
    routine exists: it was caught missing SIX of these steps, one at a time,
    each found by a user-visible failure rather than by a check -- the
    --threadsafe I/O lock stubs (a call to code offset 0 that hung until the
    stack was gone), the signal runtime (shipped with none), the System
    intrinsics (`unknown type: TGuid` reported inside a compiler builtin,
    against a program mentioning neither), the emitted AnsiString runtime, the
    shared ENTRY stub (thirteen bytes of x86-64 at the entry point of an
    aarch64 binary -- SIGILL, and it compiled cleanly, because the .bas jobs run
    in the native tier only), and EmitFinalizerRunnerBody. Six separate rounds
    of "this frontend is the one that did not make a call every other driver
    makes"; there is now no call for it to miss.
    refactor-a-one-program-driver-prologue-for-every-frontend }
  { ...with ONE argument this driver has to compute itself: whether the emitted
    AnsiString shims can be emitted at all, i.e. whether their BODIES will
    arrive. A unit-free program gets no shims, emits no call into them, and is
    SMALLER for it (933B -> 559B for `10 PRINT "hello"`).
    bug-a-a-unit-free-basic-program-calls-a-helper-it-never-emits

    TWO DOORS, ONE VARIABLE, COMPUTED ONCE. `USES` was the only door until
    2026-09-22; PullTargetRuntimeUnits below is the second, and it opens on
    target alone with nothing in the source to say so. Spelling the union once
    here rather than asking each question where it happens to be needed is the
    same repair the C driver took the same day (cParsesBuiltinHeap,
    cparser.inc): two spellings of one condition that agree today are how that
    one broke.

    THE DEAD DetectPascalRuntimeNeeds CALL THAT USED TO SIT HERE IS GONE. Its
    three outputs were never read by anything, and the comment explaining why
    still said bNeedsAnsi "is a constant True for every program ever compiled"
    -- which 523833fde retired, as BSourceUsesAUnit's own header already
    records. A dead call under a stale justification is the arrangement where
    the next reader repairs the comment and wires the call back in. }
  { THIRD DOOR (2026-11-19): a source that concatenates or compares strings
    gets builtinheap on every target, not only where the backend needs it.
    bug-a-basic-string-concat-in-a-unit-free-program-is-a-compiler-error }
  bStrOps := BSourceOperatesOnStrings;
  bPullsBuiltinHeap := BSourceUsesAUnit or TargetCodegenCallsHeapRuntime or bStrOps;
  EmitProgramPrologue(False, bPullsBuiltinHeap, True, jmpPatch);

  { The units this TARGET's codegen calls into -- see PullTargetRuntimeUnits
    (frontend_prologue.inc). BASIC never called it, so riscv32 and xtensa
    lowered PRINT onto builtinheap routines that were never pulled and EVERY
    BASIC PROGRAM THAT PRINTED ANYTHING refused on both targets. Measured over
    four constructs x six targets: a program with no PRINT built everywhere,
    while `10 PRINT A` and `10 PRINT "hi"` built on x86-64/i386/arm32/aarch64
    and refused on riscv32 and xtensa -- the row saying this is the write path
    and not the frontend.

    POSITION IS LOAD-BEARING IN TWO DIRECTIONS AND I HIT BOTH WALLS. It must be
    late enough that the pulled bodies exist before codegen asks FindProc, and
    early enough that no AST has been built yet:

      after EmitExit    -- `PXXWriteNL not found` on riscv32, UNCHANGED, from a
                           binary that already had the fix. This is what the
                           routine's own header tells you to do ("CALL IT AFTER
                           THE PROGRAM'S EXIT, never before") and that header is
                           written from the CALL-STUB drivers, where the body is
                           not compiled between prologue and exit. aparser and
                           gparser carry a warning about exactly this; read one
                           before moving this line.
      after ParseBBlock -- `invalid IR symbol reference in store_sym` on all
                           four non-x86 targets, because parsing a Pascal unit
                           moves the symbol table under an AST that already
                           holds indices into it. `10 LET A = 1` was enough.
      HERE              -- before the prescan, before any BASIC symbol is
                           allocated and before any node exists. The units'
                           globals land first and BASIC's are allocated after
                           them, so nothing the AST references can move.

    The re-registration block further down handles the OTHER direction of the
    same hazard -- a `USES` met during the parse wiping the label table -- and
    is unaffected: pulling here happens before that table is built at all.

    Self-guards on TargetCodegenCallsHeapRuntime, so x86-64/i386 pay nothing.
    bug-a-a-frontend-cannot-see-that-a-backend-calls-library-routines-it-never-mentions }
  PullTargetRuntimeUnitsEx(bStrOps);

  { GOTO/GOSUB: reset the shared label table (C resets it per function; the
    BASIC main program is one scope), prescan for jump targets, and allocate
    the gosub shift-register stack (globals — BSS-zeroed, so the empty-stack
    state 0 needs no explicit init). }
  GotoLabelCount := 0;
  BScanJumpTargets;
  BGosubRetSym := AllocVar('__gosub_ret', tyInt64);
  BGosubIdSym := AllocVar('__gosub_id', tyInt64);

  stmtList := ParseBBlock(tkEOF, tkEOF);

  PatchProgramEntryJump(jmpPatch);

  { A `USES unit` met during the parse compiles that unit through the Pascal
    parser, which resets GotoLabelCount per scope — wiping the L*/G* labels
    the prescan registered. The AST references labels by NAME (TokChars
    slices), so re-registering them here, right before lowering, restores
    resolution. }
  GotoLabelCount := 0;
  for i := 0 to BLineTargetCount - 1 do
    BAddGotoLabel(BLineTargetNOff[i], BLineTargetNLen[i]);
  for i := 1 to BGosubSiteCount do
    BAddGotoLabel(BGosubRetNOff[i], BGosubRetNLen[i]);

  CurASTNode := AllocNode(AN_BLOCK);
  ASTLeft[CurASTNode] := stmtList;
  ASTTk[CurASTNode] := Ord(tyUnknown);

  CompileAST(CurASTNode);
  EmitExit(0);

  { The finalizer-runner BODY -- the closing step every other driver makes and
    this one did not, which is the FIFTH missing step found in this driver
    (refactor-a-one-program-driver-prologue-for-every-frontend).

    A `Halt` site -- BASIC's `END`, and the runtime-error tail of the GOSUB
    guards -- emits a call to the `__pxx_run_finalizers` shell, whose body is
    registered lazily and emitted here. Without this call the proc stayed at
    BodyAddr = -1 and every Halt site kept its PLACEHOLDER branch.

    On x86-64 that placeholder is `call rel32=0`, which targets the very next
    instruction and therefore falls through: wrong, but invisible. On ARM the
    same placeholder is `bl` with a zero displacement, and ARM's PC reads 8
    ahead, so it lands one instruction PAST the next one -- it SKIPS an
    instruction. The skipped instruction was `mov r7, #248` at the head of
    END's exit sequence, so the svc that followed ran with r7 still holding 4
    (write) and the program did not exit at all: it fell into the subroutine
    below and died with "RETURN without GOSUB".

    That is the general shape worth remembering: a placeholder that is benign
    on one target is not automatically benign on another, and this one had been
    hidden because .bas never ran anywhere but x86-64.

    ...and the shared EPILOGUE, which is the BODY plus the ApplyCallFixups that
    resolves this driver's forward calls. That second half was deliberately
    withheld when this comment was first written, because adding it turned a
    unit-free .bas program with a string literal into `unresolved forward:
    PXXStrFromLit` -- the shim was emitted, its builtinheap body was not, and
    the only thing hiding it was that NOTHING resolved this driver's forward
    calls, so the placeholder survived the whole compile and (on x86-64) fell
    through. A call that silently does not happen.

    That hole is closed above: the shims are now emitted only when builtinheap
    will actually be there, so there is no dangling forward left to resolve and
    the pass can finally run.
    bug-a-a-unit-free-basic-program-calls-a-helper-it-never-emits
    bug-a-a-basic-program-is-an-illegal-instruction-on-aarch64-and-arm32 }
  EmitProgramEpilogue;
end;
