{ SPDX-License-Identifier: Zlib }
{ `reference to` types and anonymous routines (Delphi), as a rewrite of the
  tokens of a source before anything of it is parsed:

    T = reference to function(x: A): R;
      -> T = interface function Invoke(x: A): R; end;

    procedure P(k: Integer);             type CF$1 = class(TInterfacedObject)
    begin                                       k: Integer; end;
      F := function(x: A): R        ->        TA$1 = class(TInterfacedObject)
           begin .. k .. end;                   F$: CF$1; .. function Invoke(x: A): R; end;
    end;                                 and in P  F := TA$1.Create(cf$)

  The variables of P that its anonymous routines name live in the object cf$,
  for P too, so all of them see one variable and it outlives P. TA$1 gets the
  interface it is assigned to where the question comes up (AnonGainInterface).
  What a method's anonymous routine names of the class is found when Invoke is
  parsed (AnonOuterMembers), by the rule of a nested routine.
  feature-p-reference-to-and-anonymous-routines }

const
  ANON_VALUE = 0; ANON_REF = 1; ANON_CONST = 2; ANON_TYPE = 3;
var
  AnonSeq: Integer;
  AnonTok: array[0..1] of array of TRawToken;   { 0 bodies, 1 declarations }
  AnonSrc: array[0..1] of array of Integer;     { the token each was, or -1 }
  AnonLen: array[0..1] of Integer;
  { the variables, constants and types of the routine at hand }
  AnonNm: array of AnsiString;
  AnonKd, AnonT0, AnonT1: array of Integer;
  AnonCap: array of Boolean;
  AnonVars: Integer;
  { its anonymous routines }
  AnonA0, AnonA1: array of Integer;
  AnonCnt: Integer;
  { the type parameters around it: the classes made here take the same }
  AnonGen: array of AnsiString;
  AnonGens: Integer;

procedure AnonPut(b: Integer; k: TTokenKind; const nm: AnsiString; v: Int64; ln: Integer);
begin
  if AnonLen[b] >= Length(AnonTok[b]) then
  begin
    SetLength(AnonTok[b], AnonLen[b] * 2 + 256);
    SetLength(AnonSrc[b], AnonLen[b] * 2 + 256);
  end;
  AnonTok[b][AnonLen[b]].Kind := k;
  AnonTok[b][AnonLen[b]].IVal := v;
  AnonTok[b][AnonLen[b]].Line := ln;
  AnonTok[b][AnonLen[b]].SOffset := 0;
  AnonTok[b][AnonLen[b]].SLen := Length(nm);
  if nm <> '' then AnonTok[b][AnonLen[b]].SOffset := NestStrOff(nm);
  AnonSrc[b][AnonLen[b]] := -1;
  Inc(AnonLen[b]);
end;

procedure AnonId(b: Integer; const nm: AnsiString; ln: Integer);
begin
  AnonPut(b, tkIdent, nm, 0, ln);
end;

procedure AnonCopy(b, t: Integer);
begin
  AnonPut(b, tkIdent, '', 0, 0);
  AnonTok[b][AnonLen[b] - 1] := Tokens[t];
  AnonSrc[b][AnonLen[b] - 1] := t;
end;

function AnonText(t: Integer): AnsiString;
begin
  AnonText := GetTokenStrFromRaw(Tokens[t].SOffset, Tokens[t].SLen);
end;

procedure AnonParams(b, ln: Integer);
{ <T, U>, where there are any }
var i: Integer;
begin
  if AnonGens = 0 then Exit;
  AnonPut(b, tkLt, '', 0, ln);
  for i := 0 to AnonGens - 1 do
  begin
    if i > 0 then AnonPut(b, tkComma, '', 0, ln);
    AnonId(b, AnonGen[i], ln);
  end;
  AnonPut(b, tkGt, '', 0, ln);
end;

procedure AnonDeclName(b: Integer; const nm: AnsiString; ln: Integer);
{ nm where it is declared: `nm = class` }
begin
  if (AnonGens > 0) and not DelphiMode then AnonId(b, 'generic', ln);
  AnonId(b, nm, ln);
  AnonParams(b, ln);
end;

procedure AnonUseName(b: Integer; const nm: AnsiString; ln: Integer);
{ nm where it is used as a type }
begin
  if (AnonGens > 0) and not DelphiMode then AnonId(b, 'specialize', ln);
  AnonId(b, nm, ln);
  AnonParams(b, ln);
end;

procedure AnonBodyName(b: Integer; const nm: AnsiString; ln: Integer);
{ nm in front of `.method` where that has its body }
begin
  AnonId(b, nm, ln);
  if DelphiMode then AnonParams(b, ln);
end;

function AnonAngle(t: Integer; take: Boolean): Integer;
{ t at the `<` of declared type parameters: past the `>`, their names noted }
var i: Integer; known, isName: Boolean;
begin
  Inc(t);
  isName := True;
  while (t < TokCount) and (Tokens[t].Kind <> tkGt) do
  begin
    if (Tokens[t].Kind = tkIdent) and isName and take then
    begin
      known := False;
      for i := 0 to AnonGens - 1 do
        if TokenCaseEqual(t, AnonGen[i]) then known := True;
      if not known then
      begin
        if AnonGens >= Length(AnonGen) then SetLength(AnonGen, AnonGens * 2 + 4);
        AnonGen[AnonGens] := AnonText(t);
        Inc(AnonGens);
      end;
    end;
    if Tokens[t].Kind = tkColon then isName := False
    else if Tokens[t].Kind = tkSemicolon then isName := True;
    Inc(t);
  end;
  AnonAngle := t + 1;
end;

procedure AnonInsert(b, at: Integer);
{ Buffer b becomes the tokens from `at` on. }
var i: Integer; keep: Boolean;
begin
  keep := (b = 0) and (PendNestCount + AnonLen[b] < MAX_NESTED_TOKENS);
  if keep then
    for i := 0 to AnonLen[b] - 1 do
      if AnonSrc[b][i] >= 0 then StashTokParallel(PendNestCount + i, AnonSrc[b][i]);
  InsertTokens(at, AnonTok[b], AnonLen[b]);
  if keep then
    for i := 0 to AnonLen[b] - 1 do
      if AnonSrc[b][i] >= 0 then UnstashTokParallel(at + i, PendNestCount + i);
  AnonLen[b] := 0;
end;

function AnonStartsAt(t: Integer): Boolean;
begin
  AnonStartsAt := False;
  if not (Tokens[t].Kind in [tkProcedure, tkFunction]) or (t = 0) or (t + 1 >= TokCount) then Exit;
  if not (Tokens[t - 1].Kind in [tkAssign, tkLParen, tkComma, tkLBrack]) then Exit;
  AnonStartsAt := Tokens[t + 1].Kind in [tkLParen, tkColon, tkBegin, tkVar, tkConst, tkType];
end;

function AnonClose(t: Integer): Integer;
{ past the parenthesis that closes the one at t }
var depth: Integer;
begin
  depth := 0;
  while t < TokCount do
  begin
    if Tokens[t].Kind in [tkLParen, tkLBrack] then Inc(depth)
    else if Tokens[t].Kind in [tkRParen, tkRBrack] then
    begin
      Dec(depth);
      if depth = 0 then begin AnonClose := t + 1; Exit; end;
    end;
    Inc(t);
  end;
  AnonClose := t;
end;

function AnonSigEnd(t: Integer; isFunc: Boolean): Integer;
{ past the parameters and the result type that start at t }
var depth: Integer;
begin
  if Tokens[t].Kind = tkLParen then t := AnonClose(t);
  if isFunc and (Tokens[t].Kind = tkColon) then
  begin
    t := t + 2;
    while Tokens[t].Kind = tkDot do t := t + 2;
    if Tokens[t].Kind = tkLt then
    begin
      depth := 0;
      while t < TokCount do
      begin
        if Tokens[t].Kind = tkLt then Inc(depth)
        else if Tokens[t].Kind = tkGt then Dec(depth);
        Inc(t);
        if depth = 0 then Break;
      end;
    end;
  end;
  AnonSigEnd := t;
end;

function AnonBlockEnd(t: Integer): Integer;
{ past the `end` of the `begin` at t }
var depth: Integer;
begin
  depth := 1;
  Inc(t);
  while (t < TokCount) and (depth > 0) do
  begin
    if Tokens[t].Kind in [tkBegin, tkCase, tkTry, tkAsm] then Inc(depth)
    else if Tokens[t].Kind = tkEnd then Dec(depth);
    Inc(t);
  end;
  AnonBlockEnd := t;
end;

function AnonBody(t: Integer): Integer;
{ the `begin` of the anonymous routine at t }
begin
  AnonBody := NestBodyBeginAt(AnonSigEnd(t + 1, Tokens[t].Kind = tkFunction));
end;

function AnonDeclares(t: Integer; isFunc: Boolean; const nm: AnsiString): Boolean;
{ Has the routine whose parameters start at t a name of its own nm? }
var e, b: Integer; colon: Boolean;
begin
  AnonDeclares := False;
  e := t;
  if Tokens[t].Kind = tkLParen then
  begin
    e := AnonClose(t);
    colon := False;
    while t < e do
    begin
      if Tokens[t].Kind = tkColon then colon := True
      else if Tokens[t].Kind = tkSemicolon then colon := False
      else if (Tokens[t].Kind = tkIdent) and not colon and TokenCaseEqual(t, nm) then
      begin AnonDeclares := True; Exit; end;
      Inc(t);
    end;
  end;
  if isFunc then e := AnonSigEnd(e, True);
  b := NestBodyBeginAt(e);
  colon := True;
  while e < b do
  begin
    if NestIsRoutineDecl(e) then
    begin
      if TokenCaseEqual(e + 1, nm) then begin AnonDeclares := True; Exit; end;
      e := NestRoutineEndAt(e); colon := False; Continue;
    end;
    if Tokens[e].Kind in [tkColon, tkEq] then colon := True
    else if Tokens[e].Kind in [tkSemicolon, tkVar, tkConst, tkType] then colon := False
    else if (Tokens[e].Kind = tkIdent) and not colon and TokenCaseEqual(e, nm) then
    begin AnonDeclares := True; Exit; end;
    Inc(e);
  end;
end;

function AnonShadowed(from, t: Integer; const nm: AnsiString): Boolean;
{ Does a routine that starts at `from` or behind it, around token t, declare nm? }
begin
  AnonShadowed := True;
  while from < t do
  begin
    if AnonStartsAt(from) then
    begin
      if (AnonBlockEnd(AnonBody(from)) > t) and
         AnonDeclares(from + 1, Tokens[from].Kind = tkFunction, nm) then Exit;
    end
    else if NestIsRoutineDecl(from) then
      if (NestRoutineEndAt(from) > t) and
         AnonDeclares(from + 2, Tokens[from].Kind = tkFunction, nm) then Exit;
    Inc(from);
  end;
  AnonShadowed := False;
end;

function AnonFindVar(const nm: AnsiString): Integer;
var i: Integer;
begin
  AnonFindVar := -1;
  for i := AnonVars - 1 downto 0 do
    if CaseEqual(AnonNm[i], nm) then begin AnonFindVar := i; Exit; end;
end;

procedure AnonAddVar(const nm: AnsiString; kd, t0, t1: Integer);
begin
  if AnonVars >= Length(AnonNm) then
  begin
    SetLength(AnonNm, AnonVars * 2 + 32);
    SetLength(AnonKd, AnonVars * 2 + 32);
    SetLength(AnonT0, AnonVars * 2 + 32);
    SetLength(AnonT1, AnonVars * 2 + 32);
    SetLength(AnonCap, AnonVars * 2 + 32);
  end;
  AnonNm[AnonVars] := nm;
  AnonKd[AnonVars] := kd;
  AnonT0[AnonVars] := t0;
  AnonT1[AnonVars] := t1;
  AnonCap[AnonVars] := False;
  Inc(AnonVars);
end;

function AnonItemEnd(t, lim: Integer; stopAtEq: Boolean): Integer;
{ the `;`, `)` or (stopAtEq) `=` that ends what starts at t }
var depth: Integer;
begin
  depth := 0;
  while t < lim do
  begin
    if Tokens[t].Kind in [tkLParen, tkLBrack, tkRecord] then Inc(depth)
    else if Tokens[t].Kind in [tkRParen, tkRBrack, tkEnd] then
    begin
      if depth = 0 then Break;
      Dec(depth);
    end
    else if (depth = 0) and ((Tokens[t].Kind = tkSemicolon) or (stopAtEq and (Tokens[t].Kind = tkEq))) then Break;
    Inc(t);
  end;
  AnonItemEnd := t;
end;

procedure AnonCollect(hdr, bodyB: Integer);
{ the names the routine whose name is at hdr declares, up to its `begin` }
var t, first, e, k, kd: Integer; mode: TTokenKind;
begin
  AnonVars := 0;
  t := hdr + 1;
  while Tokens[t].Kind = tkDot do t := t + 2;
  if Tokens[t].Kind = tkLParen then
  begin
    e := AnonClose(t) - 1;
    Inc(t);
    while t < e do
    begin
      kd := ANON_VALUE;
      if Tokens[t].Kind in [tkVar, tkConst] then
      begin
        if Tokens[t].Kind = tkVar then kd := ANON_REF;
        Inc(t);
      end
      else if (Tokens[t].Kind = tkIdent) and (Tokens[t + 1].Kind = tkIdent) then
      begin
        if TokenCaseEqual(t, 'out') then kd := ANON_REF;
        Inc(t);
      end;
      first := AnonVars;
      while (t < e) and not (Tokens[t].Kind in [tkColon, tkSemicolon]) do
      begin
        if Tokens[t].Kind = tkIdent then AnonAddVar(AnonText(t), kd, -1, -1);
        Inc(t);
      end;
      if (t < e) and (Tokens[t].Kind = tkColon) then
      begin
        k := AnonItemEnd(t + 1, e, True);
        while first < AnonVars do
        begin
          AnonT0[first] := t + 1; AnonT1[first] := k;
          Inc(first);
        end;
        t := AnonItemEnd(k, e, False);
      end;
      Inc(t);
    end;
  end;
  mode := tkEOF;
  while t < bodyB do
  begin
    if NestIsRoutineDecl(t) then begin t := NestRoutineEndAt(t); mode := tkEOF; Continue; end;
    if Tokens[t].Kind in [tkVar, tkConst, tkType] then begin mode := Tokens[t].Kind; Inc(t); Continue; end;
    if (mode = tkEOF) or (Tokens[t].Kind <> tkIdent) then begin Inc(t); Continue; end;
    first := AnonVars;
    if mode = tkVar then
    begin
      while (t < bodyB) and (Tokens[t].Kind <> tkColon) do
      begin
        if Tokens[t].Kind = tkIdent then AnonAddVar(AnonText(t), ANON_VALUE, -1, -1);
        Inc(t);
      end;
      k := AnonItemEnd(t + 1, bodyB, True);
      while first < AnonVars do
      begin
        AnonT0[first] := t + 1; AnonT1[first] := k;
        Inc(first);
      end;
      t := k;
    end
    else
    begin
      kd := ANON_CONST;
      if mode = tkType then kd := ANON_TYPE;
      k := AnonItemEnd(t, bodyB, False);
      AnonAddVar(AnonText(t), kd, t, k + 1);
      t := k;
    end;
    while (t < bodyB) and (Tokens[t].Kind <> tkSemicolon) do Inc(t);
    Inc(t);
  end;
end;

function AnonNameIn(t, from: Integer): Integer;
{ the captured variable or constant token t names in the routine at `from`, -1 }
var v: Integer;
begin
  AnonNameIn := -1;
  if (Tokens[t].Kind <> tkIdent) or (Tokens[t - 1].Kind = tkDot) or (Tokens[t + 1].Kind = tkColon) then Exit;
  v := AnonFindVar(AnonText(t));
  if v < 0 then Exit;
  if AnonShadowed(from, t, AnonNm[v]) then Exit;
  AnonNameIn := v;
end;

procedure AnonStmtEndAt(var t: Integer);
{ from the first token of a statement to the one behind it }
var depth, thens: Integer;
begin
  depth := 0; thens := 0;
  while t < TokCount do
  begin
    if Tokens[t].Kind in [tkLParen, tkLBrack, tkBegin, tkCase, tkTry, tkAsm, tkRepeat] then Inc(depth)
    else if Tokens[t].Kind in [tkRParen, tkRBrack, tkEnd, tkUntil] then
    begin
      if depth = 0 then Exit;
      Dec(depth);
    end
    else if depth = 0 then
      case Tokens[t].Kind of
        tkSemicolon, tkExcept, tkFinally: Exit;
        tkThen: Inc(thens);
        tkElse:
          if thens = 0 then Exit else Dec(thens);
      end;
    Inc(t);
  end;
end;

procedure AnonRewriteHost(n0, bodyB, nEnd, j: Integer; const cf: AnsiString; const seqs: AnsiString; framed: Boolean);
{ The routine at n0: its anonymous routines become objects, and the variables
  they name fields of cf$. From the back, so that no place moves. }
var t, a, v, k, d, ln: Integer; inner: Boolean;
begin
  AnonLen[0] := 0;
  t := nEnd - 1;
  while t > n0 do
  begin
    ln := Tokens[t].Line;
    if (j > 0) and (t < AnonA1[j - 1]) then
    begin
      Dec(j);
      a := AnonA0[j];
      RemoveTokens(a, AnonA1[j] - a);
      AnonUseName(0, 'TA$' + seqs + '_' + MangleSuffix(j + 1), ln);
      AnonPut(0, tkDot, '', 0, ln);
      AnonId(0, 'Create', ln);
      if framed then
      begin
        AnonPut(0, tkLParen, '', 0, ln);
        AnonId(0, cf, ln);
        AnonPut(0, tkRParen, '', 0, ln);
      end;
      AnonInsert(0, a);
      t := a - 1;
      Continue;
    end;
    v := -1;
    if Tokens[t].Kind = tkIdent then v := AnonNameIn(t, n0 + 2);
    if v >= 0 then
      if not AnonCap[v] or (AnonKd[v] <> ANON_VALUE) then v := -1;
    if (v >= 0) and (t < bodyB) then
    begin
      { a nested routine names it, or this is its declaration }
      inner := False;
      for k := n0 + 1 to t - 1 do
        if NestIsRoutineDecl(k) then
          if NestRoutineEndAt(k) > t then inner := True;
      if not inner then v := -1;
    end;
    if v >= 0 then
      if Tokens[t - 1].Kind = tkFor then
      begin
        { the counter stays a plain variable; each round hands its value on }
        d := t; k := 0;
        while (d < TokCount) and ((Tokens[d].Kind <> tkDo) or (k > 0)) do
        begin
          if Tokens[d].Kind in [tkLParen, tkLBrack] then Inc(k)
          else if Tokens[d].Kind in [tkRParen, tkRBrack] then Dec(k);
          Inc(d);
        end;
        k := d + 1;
        AnonStmtEndAt(k);
        AnonPut(0, tkEnd, '', 0, ln);
        AnonInsert(0, k);
        AnonPut(0, tkBegin, '', 0, ln);
        AnonId(0, cf, ln);
        AnonPut(0, tkDot, '', 0, ln);
        AnonId(0, AnonNm[v], ln);
        AnonPut(0, tkAssign, '', 0, ln);
        AnonId(0, AnonNm[v], ln);
        AnonPut(0, tkSemicolon, '', 0, ln);
        AnonInsert(0, d + 1);
      end
      else
      begin
        AnonId(0, cf, ln);
        AnonPut(0, tkDot, '', 0, ln);
        AnonInsert(0, t);
      end;
    Dec(t);
  end;
end;

procedure AnonEmitClass(j: Integer; const cf, seqs, outer: AnsiString; framed: Boolean);
{ Anonymous routine j: its class into buffer 1, the body of Invoke into 0 }
var a, sig, body, t, v, ln, k: Integer; ta: AnsiString;
begin
  a := AnonA0[j];
  ln := Tokens[a].Line;
  ta := 'TA$' + seqs + '_' + MangleSuffix(j + 1);
  sig := AnonSigEnd(a + 1, Tokens[a].Kind = tkFunction);
  body := AnonBody(a);
  AnonDeclName(1, ta, ln); AnonPut(1, tkEq, '', 0, ln); AnonPut(1, tkClass, '', 0, ln);
  AnonPut(1, tkLParen, '', 0, ln); AnonId(1, 'TInterfacedObject', ln); AnonPut(1, tkRParen, '', 0, ln);
  if framed then
  begin
    AnonId(1, 'F$', ln); AnonPut(1, tkColon, '', 0, ln); AnonUseName(1, 'C' + cf, ln); AnonPut(1, tkSemicolon, '', 0, ln);
    AnonId(1, 'I$', ln); AnonPut(1, tkColon, '', 0, ln); AnonId(1, 'IInterface', ln); AnonPut(1, tkSemicolon, '', 0, ln);
    for k := 0 to 1 do
    begin
      AnonId(k, 'constructor', ln);
      if k = 0 then begin AnonBodyName(k, ta, ln); AnonPut(k, tkDot, '', 0, ln); end;
      AnonId(k, 'Create', ln); AnonPut(k, tkLParen, '', 0, ln);
      AnonId(k, 'a$', ln); AnonPut(k, tkColon, '', 0, ln); AnonUseName(k, 'C' + cf, ln);
      AnonPut(k, tkRParen, '', 0, ln); AnonPut(k, tkSemicolon, '', 0, ln);
    end;
    AnonPut(0, tkBegin, '', 0, ln);
    AnonId(0, 'F$', ln); AnonPut(0, tkAssign, '', 0, ln); AnonId(0, 'a$', ln); AnonPut(0, tkSemicolon, '', 0, ln);
    AnonId(0, 'I$', ln); AnonPut(0, tkAssign, '', 0, ln); AnonId(0, 'a$', ln); AnonPut(0, tkSemicolon, '', 0, ln);
    AnonPut(0, tkEnd, '', 0, ln); AnonPut(0, tkSemicolon, '', 0, ln);
  end;
  for k := 0 to 1 do
  begin
    AnonCopy(k, a);
    if k = 0 then begin AnonBodyName(k, ta, ln); AnonPut(k, tkDot, '', 0, ln); end;
    AnonId(k, 'Invoke', ln);
    for t := a + 1 to sig - 1 do AnonCopy(k, t);
    AnonPut(k, tkSemicolon, '', 0, ln);
  end;
  AnonPut(1, tkEnd, '', 0, ln); AnonPut(1, tkSemicolon, '', 0, ln);
  { the constants it names, and the types }
  for v := 0 to AnonVars - 1 do
    if AnonCap[v] and (AnonKd[v] in [ANON_CONST, ANON_TYPE]) then
      if not AnonDeclares(a + 1, Tokens[a].Kind = tkFunction, AnonNm[v]) then
      begin
        if AnonKd[v] = ANON_CONST then AnonPut(0, tkConst, '', 0, ln) else AnonPut(0, tkType, '', 0, ln);
        for t := AnonT0[v] to AnonT1[v] - 1 do AnonCopy(0, t);
      end;
  if Tokens[sig].Kind = tkSemicolon then Inc(sig);
  for t := sig to AnonA1[j] - 1 do
  begin
    v := AnonNameIn(t, a);
    if (v >= 0) and (AnonKd[v] = ANON_VALUE) then
    begin
      AnonId(0, 'Self', Tokens[t].Line); AnonPut(0, tkDot, '', 0, ln);
      AnonId(0, 'F$', Tokens[t].Line); AnonPut(0, tkDot, '', 0, ln);
    end
    else if (outer <> '') and (Tokens[t].Kind = tkIdent) and (Tokens[t - 1].Kind <> tkDot) and
            TokenCaseEqual(t, 'Self') then
    begin
      AnonCopy(0, t); AnonPut(0, tkDot, '', 0, ln);
      AnonId(0, 'F$', Tokens[t].Line); AnonPut(0, tkDot, '', 0, ln);
      AnonId(0, 'Self$', Tokens[t].Line);
      Continue;
    end;
    AnonCopy(0, t);
  end;
  AnonPut(0, tkSemicolon, '', 0, ln);
end;

function AnonIsRoutineHead(t: Integer): Boolean;
begin
  AnonIsRoutineHead := True;
  if NestIsRoutineDecl(t) then Exit;
  if (Tokens[t].Kind = tkIdent) and (t > 0) then
    if Tokens[t - 1].Kind in [tkSemicolon, tkClass, tkIdent] then
      if TokenCaseEqual(t, 'constructor') or TokenCaseEqual(t, 'destructor') or TokenCaseEqual(t, 'operator') then Exit;
  AnonIsRoutineHead := False;
end;

procedure AnonInRoutine(from, p0, p1, n0: Integer);
{ All anonymous routines of the routine at n0, itself or a routine around it at
  p0..p1. n0 < 0: those of the statements from p0 to p1 of a program or unit. }
var bodyB, nEnd, t, j, v, k, ln, hd, o0, o1: Integer;
    outer, cf, seqs: AnsiString;
    framed, again, ownGen: Boolean;
begin
  AnonGens := 0;
  ownGen := False;
  o0 := 0; o1 := 0;
  Inc(AnonSeq);
  seqs := MangleSuffix(AnonSeq);
  cf := 'F$' + seqs;
  outer := '';
  AnonVars := 0;
  ln := Tokens[p0].Line;
  if n0 >= 0 then
  begin
    { the names of the routine that is not nested itself }
    hd := p0;
    while not AnonIsRoutineHead(hd) do Inc(hd);
    t := hd + 1;
    o0 := t; o1 := t;
    repeat
      again := False;
      k := t + 1;
      if Tokens[k].Kind = tkLt then k := AnonAngle(k, True);
      if Tokens[k].Kind = tkDot then
      begin
        if outer <> '' then outer := outer + '.';
        outer := outer + AnonText(t);
        o1 := k;
        t := k + 1;
        again := True;
      end;
    until not again;
    if (outer <> '') and not DelphiMode then
      { its class names them where it is declared }
      for k := from to p0 - 1 do
        if (Tokens[k].Kind = tkLt) and (Tokens[k - 1].Kind = tkIdent) and (Tokens[k - 2].Kind = tkIdent) then
          if TokenCaseEqual(k - 2, 'generic') and TokenCaseEqual(k - 1, outer) then
          begin
            v := AnonAngle(k, False);
            if (Tokens[v].Kind = tkEq) and (Tokens[v + 1].Kind in [tkClass, tkRecord, tkPacked]) then
            begin
              v := AnonAngle(k, True);
              ownGen := True;
            end;
          end;
    k := n0 + 1;
    while not (Tokens[k].Kind in [tkLParen, tkSemicolon, tkColon]) do Inc(k);
    t := k - 1;
    while Tokens[k].Kind <> tkSemicolon do
      if Tokens[k].Kind = tkLParen then k := AnonClose(k) else Inc(k);
    bodyB := NestBodyBeginAt(k);
    nEnd := AnonBlockEnd(bodyB);
    AnonCollect(t, bodyB);
    if (hd > 0) and (Tokens[hd - 1].Kind = tkClass) then outer := '';
    { a record has no object to keep }
    if (outer <> '') and (Pos('.', outer) = 0) then
      for k := from to p0 - 1 do
        if (Tokens[k].Kind = tkEq) and (Tokens[k + 1].Kind in [tkRecord, tkPacked]) then
          if TokenCaseEqual(k - 1, outer) then outer := '';
  end
  else
  begin
    bodyB := p0;
    nEnd := p1;
  end;

  AnonCnt := 0;
  t := bodyB;
  while t < nEnd do
    if AnonStartsAt(t) then
    begin
      if AnonCnt >= Length(AnonA0) then
      begin
        SetLength(AnonA0, AnonCnt * 2 + 16);
        SetLength(AnonA1, AnonCnt * 2 + 16);
      end;
      AnonA0[AnonCnt] := t;
      t := AnonBlockEnd(AnonBody(t));
      AnonA1[AnonCnt] := t;
      Inc(AnonCnt);
    end
    else Inc(t);

  for j := 0 to AnonCnt - 1 do
    for t := AnonA0[j] + 1 to AnonA1[j] - 1 do
    begin
      v := AnonNameIn(t, AnonA0[j]);
      if v < 0 then Continue;
      if AnonKd[v] = ANON_REF then
        ErrorAtTok(Tokens[t].Line, t, 'an anonymous routine cannot use ' + AnonNm[v] +
                   ', a var or out parameter: it may outlive the variable');
      AnonCap[v] := True;
    end;
  { constants of constants }
  repeat
    again := False;
    for k := 0 to AnonVars - 1 do
      if AnonCap[k] and (AnonT0[k] >= 0) then
        for t := AnonT0[k] to AnonT1[k] - 1 do
          if Tokens[t].Kind = tkIdent then
          begin
            v := AnonFindVar(AnonText(t));
            if (v >= 0) and (v <> k) then
              if not AnonCap[v] and (AnonKd[v] in [ANON_CONST, ANON_TYPE]) then
              begin
                if AnonKd[k] = ANON_VALUE then
                  ErrorAtTok(Tokens[t].Line, t, 'the type of ' + AnonNm[k] +
                             ', which an anonymous routine uses, must be declared outside the routine');
                AnonCap[v] := True;
                again := True;
              end;
          end;
  until not again;

  framed := outer <> '';
  for v := 0 to AnonVars - 1 do
    if AnonCap[v] and (AnonKd[v] = ANON_VALUE) then framed := True;

  AnonLen[0] := 0;
  AnonLen[1] := 0;
  AnonPut(1, tkType, '', 0, ln);
  if framed then
  begin
    AnonDeclName(1, 'C' + cf, ln); AnonPut(1, tkEq, '', 0, ln); AnonPut(1, tkClass, '', 0, ln);
    AnonPut(1, tkLParen, '', 0, ln); AnonId(1, 'TInterfacedObject', ln); AnonPut(1, tkRParen, '', 0, ln);
    for v := 0 to AnonVars - 1 do
      if AnonCap[v] and (AnonKd[v] = ANON_VALUE) then
      begin
        AnonId(1, AnonNm[v], ln); AnonPut(1, tkColon, '', 0, ln);
        for t := AnonT0[v] to AnonT1[v] - 1 do AnonCopy(1, t);
        AnonPut(1, tkSemicolon, '', 0, ln);
      end;
    if outer <> '' then
    begin
      AnonId(1, 'Self$', ln); AnonPut(1, tkColon, '', 0, ln);
      if ownGen then AnonUseName(1, outer, ln)
      else
        for t := o0 to o1 - 1 do AnonCopy(1, t);
      AnonPut(1, tkSemicolon, '', 0, ln);
      { an anonymous routine around this one is counted, and must stay }
      if Pos('TA$', outer) = 1 then
      begin
        AnonId(1, 'K$', ln); AnonPut(1, tkColon, '', 0, ln); AnonId(1, 'IInterface', ln);
        AnonPut(1, tkSemicolon, '', 0, ln);
      end;
    end;
    AnonPut(1, tkEnd, '', 0, ln); AnonPut(1, tkSemicolon, '', 0, ln);
  end;
  for j := 0 to AnonCnt - 1 do AnonEmitClass(j, cf, seqs, outer, framed);

  { the bodies come behind the routine; in front of the statements of a program }
  if n0 < 0 then
  begin
    k := AnonLen[0];
    AnonInsert(0, p0);
    for j := 0 to AnonCnt - 1 do
    begin
      AnonA0[j] := AnonA0[j] + k;
      AnonA1[j] := AnonA1[j] + k;
    end;
    AnonRewriteHost(bodyB + k - 1, bodyB + k, nEnd + k, AnonCnt, cf, seqs, False);
    AnonInsert(1, p0);
    Exit;
  end;
  AnonInsert(0, p1);
  AnonRewriteHost(n0, bodyB, nEnd, AnonCnt, cf, seqs, framed);
  if framed then
  begin
    { cf$ := CF$.Create; ci$ := cf$; and the parameters }
    AnonLen[0] := 0;
    AnonId(0, cf, ln); AnonPut(0, tkAssign, '', 0, ln); AnonUseName(0, 'C' + cf, ln);
    AnonPut(0, tkDot, '', 0, ln); AnonId(0, 'Create', ln); AnonPut(0, tkSemicolon, '', 0, ln);
    AnonId(0, 'I' + cf, ln); AnonPut(0, tkAssign, '', 0, ln); AnonId(0, cf, ln); AnonPut(0, tkSemicolon, '', 0, ln);
    if outer <> '' then
    begin
      AnonId(0, cf, ln); AnonPut(0, tkDot, '', 0, ln); AnonId(0, 'Self$', ln);
      AnonPut(0, tkAssign, '', 0, ln); AnonId(0, 'Self', ln); AnonPut(0, tkSemicolon, '', 0, ln);
      if Pos('TA$', outer) = 1 then
      begin
        AnonId(0, cf, ln); AnonPut(0, tkDot, '', 0, ln); AnonId(0, 'K$', ln);
        AnonPut(0, tkAssign, '', 0, ln); AnonId(0, 'Self', ln); AnonPut(0, tkSemicolon, '', 0, ln);
      end;
    end;
    for v := 0 to AnonVars - 1 do
      if AnonCap[v] and (AnonKd[v] = ANON_VALUE) and (AnonT0[v] < bodyB) then
      begin
        { a parameter, or a variable with a first value }
        t := AnonT0[v];
        k := n0;
        while (k < t) and (Tokens[k].Kind <> tkLParen) and (Tokens[k].Kind <> tkSemicolon) do Inc(k);
        if (Tokens[k].Kind = tkLParen) and (t < AnonClose(k)) or (Tokens[AnonT1[v]].Kind = tkEq) then
        begin
          AnonId(0, cf, ln); AnonPut(0, tkDot, '', 0, ln); AnonId(0, AnonNm[v], ln);
          AnonPut(0, tkAssign, '', 0, ln); AnonId(0, AnonNm[v], ln); AnonPut(0, tkSemicolon, '', 0, ln);
        end;
      end;
    AnonInsert(0, bodyB + 1);
    AnonPut(0, tkVar, '', 0, ln);
    AnonId(0, cf, ln); AnonPut(0, tkColon, '', 0, ln); AnonUseName(0, 'C' + cf, ln); AnonPut(0, tkSemicolon, '', 0, ln);
    AnonId(0, 'I' + cf, ln); AnonPut(0, tkColon, '', 0, ln); AnonId(0, 'IInterface', ln); AnonPut(0, tkSemicolon, '', 0, ln);
    AnonInsert(0, bodyB);
  end;
  AnonInsert(1, p0);
end;

function AnonTypeBodyEnd(t: Integer): Integer;
{ past the class, record, object or interface body whose first word is at t;
  t itself when that starts none }
var depth: Integer;
begin
  AnonTypeBodyEnd := t;
  if t = 0 then Exit;
  if not (Tokens[t - 1].Kind in [tkEq, tkColon, tkPacked, tkOf]) then Exit;
  if not ((Tokens[t].Kind in [tkClass, tkRecord]) or
          ((Tokens[t].Kind = tkIdent) and (TokenCaseEqual(t, 'object') or TokenCaseEqual(t, 'interface') or
                                           TokenCaseEqual(t, 'dispinterface')))) then Exit;
  Inc(t);
  if Tokens[t].Kind = tkOf then Exit;
  if Tokens[t].Kind = tkLParen then t := AnonClose(t);
  if Tokens[t].Kind = tkSemicolon then Exit;
  depth := 1;
  while (t < TokCount) and (depth > 0) do
  begin
    if Tokens[t].Kind = tkEnd then Dec(depth)
    else if (Tokens[t].Kind = tkRecord) or
            ((Tokens[t].Kind = tkClass) and (Tokens[t - 1].Kind = tkEq) and
             not (Tokens[t + 1].Kind in [tkOf, tkSemicolon])) or
            ((Tokens[t].Kind = tkIdent) and (Tokens[t - 1].Kind = tkEq) and TokenCaseEqual(t, 'interface')) then
      Inc(depth);
    Inc(t);
  end;
  AnonTypeBodyEnd := t;
end;

function AnonRoutineBodyless(t: Integer; var next: Integer): Boolean;
{ Is the routine declared at t forward or external? next = what follows it. }
var depth: Integer;
begin
  AnonRoutineBodyless := False;
  depth := 0;
  while (t < TokCount) and ((Tokens[t].Kind <> tkSemicolon) or (depth > 0)) do
  begin
    if Tokens[t].Kind = tkLParen then Inc(depth)
    else if Tokens[t].Kind = tkRParen then Dec(depth);
    Inc(t);
  end;
  Inc(t);
  while (t < TokCount) and (Tokens[t].Kind in [tkIdent, tkForward]) do
  begin
    if (Tokens[t].Kind = tkForward) or TokenCaseEqual(t, 'external') then AnonRoutineBodyless := True
    else if TokenCaseEqual(t, 'label') or TokenCaseEqual(t, 'constructor') or TokenCaseEqual(t, 'destructor') or
            TokenCaseEqual(t, 'operator') or TokenCaseEqual(t, 'initialization') then Break;
    while (t < TokCount) and (Tokens[t].Kind <> tkSemicolon) do Inc(t);
    Inc(t);
  end;
  next := t;
end;

function AnonInnermost(n0, a: Integer): Integer;
{ the routine nested in the one at n0 whose statements hold token a }
var t, e, b: Integer;
begin
  AnonInnermost := n0;
  t := n0;
  while Tokens[t].Kind <> tkSemicolon do
    if Tokens[t].Kind = tkLParen then t := AnonClose(t) else Inc(t);
  b := NestBodyBeginAt(t);
  while (t < b) and (t < a) do
    if NestIsRoutineDecl(t) then
    begin
      e := NestRoutineEndAt(t);
      if a < e then begin AnonInnermost := AnonInnermost(t, a); Exit; end;
      t := e;
    end
    else Inc(t);
end;

procedure DesugarAnonymousRoutines(from: Integer);
{ ...of the tokens from `from` to the end: one source, just read. }
var t, a, e, p0, p1, impl, rounds: Integer; found: Boolean;
begin
  t := from; found := False;
  while t < TokCount - 1 do
  begin
    if Tokens[t].Kind in [tkProcedure, tkFunction] then
    begin
      if AnonStartsAt(t) then found := True
      else if (t >= from + 3) and (Tokens[t - 1].Kind = tkTo) and (Tokens[t - 2].Kind = tkIdent) and
              (Tokens[t - 3].Kind = tkEq) then
        if TokenCaseEqual(t - 2, 'reference') then
        begin
          Tokens[t - 2].SOffset := NestStrOff('interface');
          Tokens[t - 2].SLen := 9;
          Tokens[t - 1] := Tokens[t];
          e := AnonSigEnd(t + 1, Tokens[t].Kind = tkFunction);
          Tokens[t].Kind := tkIdent;
          Tokens[t].SOffset := NestStrOff('Invoke');
          Tokens[t].SLen := 6;
          AnonLen[0] := 0;
          AnonPut(0, tkSemicolon, '', 0, Tokens[t].Line);
          AnonPut(0, tkEnd, '', 0, Tokens[t].Line);
          AnonInsert(0, e);
        end;
    end;
    Inc(t);
  end;
  if not found then Exit;

  impl := from;
  for t := from to TokCount - 1 do
    if (Tokens[t].Kind = tkIdent) and TokenCaseEqual(t, 'implementation') then begin impl := t + 1; Break; end;
  rounds := 0;
  t := impl;
  while t < TokCount do
  begin
    { the next anonymous routine; its declaration is found from the start }
    a := t;
    while (a < TokCount) and not AnonStartsAt(a) do Inc(a);
    if a >= TokCount then Exit;
    Inc(rounds);
    if rounds > 100000 then Error('anonymous routines: too deeply nested');
    while t <= a do
    begin
      e := AnonTypeBodyEnd(t);
      if e > t then begin t := e; Continue; end;
      if AnonIsRoutineHead(t) then
      begin
        if AnonRoutineBodyless(t, e) then begin t := e; Continue; end;
        p1 := NestRoutineEndAt(t);
        if a >= p1 then begin t := p1; Continue; end;
        p0 := t;
        while (p0 > impl) and ((Tokens[p0 - 1].Kind = tkClass) or
              ((Tokens[p0 - 1].Kind = tkIdent) and TokenCaseEqual(p0 - 1, 'generic'))) do Dec(p0);
        AnonInRoutine(from, p0, p1, AnonInnermost(t, a));
        t := p0;
        Break;
      end;
      if (Tokens[t].Kind = tkBegin) or
         ((Tokens[t].Kind = tkIdent) and (TokenCaseEqual(t, 'initialization') or TokenCaseEqual(t, 'finalization'))) then
      begin
        e := t;
        if Tokens[t].Kind = tkBegin then p1 := AnonBlockEnd(t)
        else
        begin
          p1 := t + 1;
          while (p1 < TokCount) and not (Tokens[p1].Kind = tkEOF) do Inc(p1);
        end;
        if a >= p1 then begin t := p1; Continue; end;
        AnonInRoutine(from, e, p1, -1);
        t := e;
        Break;
      end;
      Inc(t);
    end;
    if t > a then Error('an anonymous routine is not supported here');
  end;
end;

function AnonOuterOf(ci: Integer): Integer;
{ the class whose method an anonymous routine of class ci was written in, -1 }
var f: Integer;
begin
  AnonOuterOf := -1;
  f := FindUField(ci, 'F$');
  if f < 0 then Exit;
  if UFldRec_[f] < REC_UCLASS_BASE then Exit;
  f := FindUField(UFldRec_[f] - REC_UCLASS_BASE, 'Self$');
  if f < 0 then Exit;
  if UFldRec_[f] < REC_UCLASS_BASE then Exit;
  AnonOuterOf := UFldRec_[f] - REC_UCLASS_BASE;
end;

procedure AnonOuterMembers(ci: Integer);
{ The body of Invoke of an anonymous routine's class is about to be parsed: what
  it names of the class of the method around it gets `Self.F$.Self$.` in front. }
var t, first, e, sig, hops, o, k: Integer; nm: AnsiString;
begin
  if (ci < 0) or (Pos('TA$', GetSliceName(UClsNOff[ci], UClsNLen[ci])) <> 1) then Exit;
  if AnonOuterOf(ci) < 0 then Exit;
  { back to `function TA$.Invoke`; the header is one `(..)` and a type }
  first := TokPos - 1;
  while (first > 0) and not (NestIsRoutineDecl(first) and (Tokens[first + 2].Kind = tkDot)) do Dec(first);
  if not TokenCaseEqual(first + 3, 'Invoke') then Exit;
  sig := first + 4;
  e := AnonBlockEnd(NestBodyBeginAt(AnonSigEnd(sig, Tokens[first].Kind = tkFunction)));
  t := e - 1;
  while t >= TokPos - 1 do
  begin
    if (Tokens[t].Kind = tkIdent) and (Tokens[t - 1].Kind <> tkDot) and
       (Tokens[t + 1].Kind <> tkColon) then
    begin
      nm := AnonText(t);
      hops := 0;
      o := AnonOuterOf(ci);
      while (o >= 0) and (Pos('$', nm) = 0) do
      begin
        Inc(hops);
        if (FindUField(o, nm) >= 0) or (FindUMeth(o, nm) >= 0) or (FindUProp(o, nm) >= 0) or
           (FindClassVar(o, nm) >= 0) or (FindClassConst(o, nm) >= 0) then Break;
        o := AnonOuterOf(o);
      end;
      if (o >= 0) and (Pos('$', nm) = 0) and not CaseEqual(nm, 'Self') then
        if not AnonDeclares(sig, Tokens[first].Kind = tkFunction, nm) and not AnonShadowed(sig, t, nm) then
        begin
          AnonLen[0] := 0;
          AnonId(0, 'Self', Tokens[t].Line);
          AnonPut(0, tkDot, '', 0, Tokens[t].Line);
          for k := 1 to hops do
          begin
            AnonId(0, 'F$', Tokens[t].Line);
            AnonPut(0, tkDot, '', 0, Tokens[t].Line);
            AnonId(0, 'Self$', Tokens[t].Line);
            AnonPut(0, tkDot, '', 0, Tokens[t].Line);
          end;
          AnonInsert(0, t);
        end;
    end;
    Dec(t);
  end;
  Dec(TokPos);
  Next;
end;

function InvokeSuffix(node: Integer; stmt: Boolean): Integer;
{ `f(x)` on a value of a `reference to` type is f.Invoke(x), and so is a
  statement `f;` }
var rec: Integer; tk: TTypeKind;
begin
  while node >= 0 do
  begin
    if CurTok.Kind <> tkLParen then
    begin
      if not stmt or not (CurTok.Kind in [tkSemicolon, tkEnd, tkElse, tkUntil, tkFinally, tkExcept]) then Break;
      if not (ASTKind[node] in [AN_IDENT, AN_FIELD, AN_INDEX, AN_DEREF]) then Break;
    end;
    if IntToTypeKind(ASTTk[node]) <> tyRecord then Break;
    if IsNodeArray(node) then Break;
    rec := ResolveNodeRec(node);
    if rec < REC_UCLASS_BASE then Break;
    if not IntfIsInvokable(rec - REC_UCLASS_BASE) then Break;
    AnonLen[0] := 0;
    AnonPut(0, tkDot, '', 0, CurTok.Line);
    AnonId(0, 'Invoke', CurTok.Line);
    AnonInsert(0, TokPos - 1);
    Dec(TokPos);
    Next;
    tk := tyRecord;
    node := ParseClassRecordSelectors(node, rec, tk);
    LastExprTk := tk;
  end;
  InvokeSuffix := node;
end;
