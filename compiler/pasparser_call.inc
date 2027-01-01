{ ===== pasparser_call.inc — Pascal frontend: calls, operators, directives ====

  Carved out of pasparser_*.inc, byte-for-byte, by
  refactor-a-carve-out-plexer-pparser-so-p-owns-its-own-files.

  Owned by Track P (Pascal frontend). Included from compiler.pas at exactly the
  point it used to occupy, so include ORDER is unchanged — that is what makes
  the carve-out provable by the self-host fixedpoint rather than by reading it.

  Contents: what a CALL SITE needs — `operator` overload definitions, argument
  parsing and default-argument filling, overload ranking and the method/ctor
  overload search, calling-convention and interface-method directives, the
  class-reference / metaclass operators, property index arguments, and GUID
  literals.

  DO NOT factor anything here into a shared helper with pyparser.inc/cparser.inc.
  What is shared between frontends is the AST and the IR, never the parser:
  devdocs/dev/the-substrate-is-ast-and-ir-not-the-parser.md }

{ The (kind, record id) an operator OPERAND's declared type name denotes.

  Both operands resolve through here, so the LEFT key and the SECOND key cannot
  disagree about what `TVec` or `Double` means — which is the failure mode the
  two-key table exists to remove, not one to reintroduce by resolving each side
  its own way. feature-a-operator-table-keyed-on-both-operands }
procedure OperandTypeKindRec(const nm: AnsiString; var tk, rec: Integer);
var ci, ai: Integer; stk: TTypeKind;
begin
  { Record the operand's real type kind so the registration tag matches how the
    use site looks it up (a record operand carries ASTTk=tyRecord, a class
    operand tyClass). Registering everything as tyClass made FindOpOverload miss
    for record operands, so `a + b` on records silently fell through to a scalar
    binop. }
  rec := IsRecordType(nm);
  if rec <> REC_NONE then
  begin
    tk := Ord(tyRecord);
    Exit;
  end;
  ci := FindUClass(nm);
  if ci >= 0 then
  begin
    rec := REC_UCLASS_BASE + ci;
    tk := Ord(tyClass);
    Exit;
  end;
  { SCALAR operand types (FPC allows operators on any type — tgenfunc8's
    `operator := (aOther: LongInt): String`). Keyed on the type kind with recId
    REC_NONE. }
  rec := REC_NONE;
  if CaseEqual(nm, 'string') or CaseEqual(nm, 'ansistring') then
    stk := tyAnsiString
  else
  begin
    { the shared builtin-type-name table, not a private copy of the float names
      — which is how `Extended` came to register as tyDouble here while
      ParseTypeKind gave it tyExtended. }
    stk := BuiltinTypeNameTk(nm);
    { ...and `shortstring`, which that table deliberately EXCLUDES because it
      sets LastTypeStrCap and the table holds only side-effect-free names. So
      `operator + (a, b: ShortString)` answered `ShortString is not a supported
      operand type` -- a builtin name with no door, while `AnsiString` and
      `Char` had one. Asked second, so a name the scalar table knows can never
      be shadowed, which is the same ordering the alias arm below relies on. }
    if stk = tyUnknown then stk := StringTypeNameKind(nm);
  end;
  if stk = tyUnknown then
  begin
    { A NAMED SCALAR ALIAS -- `type TInt = Integer`, and `type Twice = type
      Integer` with it. Last, so a builtin name can never be shadowed by an
      alias row, and reached ONLY on the path that used to call Error outright:
      every declaration this arm accepts was refused a line ago, so it can
      regress nothing. Records and classes never arrive here (IsRecordType and
      FindUClass answered above), and array types are not in this table at all
      -- tarray18's `array of LongInt` operand is a different gap and stays one.

      MEASURED 2026-09-07 at compiler 19bee89a03e6: `operator enumerator(a:
      TInt): T` with `TInt = Integer` is accepted by fpc 3.2.2, which prints 7,
      and pxx answered `TInt is not a supported operand type`. So this refused
      working code, and the alias did not have to be DISTINCT for that -- the
      operand table simply could not name one.

      THE KIND IS ALL THIS CARRIES, DELIBERATELY. `Twice = type Integer` and
      `Integer` both register under (tyInteger, REC_NONE), so two operators that
      differ only by a distinct alias still collapse onto one row and the first
      declared wins -- tforin15, which stays skipped. Giving the table alias
      IDENTITY needs the use site to carry one too, and today only an AN_IDENT
      argument does (SymAliasIdx); `Twice(1)` is a cast with no symbol behind
      it. bug-p-a-distinct-type-declaration-is-parsed-but-is-not-distinct
      settled that a channel which GUESSES is worse than one that abstains, and
      half-plumbing this one here would be that guess. }
    ai := FindTypeAlias(nm);
    if (ai >= 0) and (IntToTypeKind(AliasTk[ai]) <> tyUnknown) then
      stk := IntToTypeKind(AliasTk[ai]);
  end;
  { A NAMED ARRAY TYPE -- `TArr = array of Char`, toperator78's `TTests`,
    tarray18's `array of LongInt`. Arrays are not in the scalar alias table at
    all (they live in ArrType*), so the name reached the Error below and
    `operator and (a, b: TArr)` answered "not a supported operand type".

    THE KIND ALONE IS NOT ENOUGH AND KEYING ON IT WAS MEASURED WRONG. An
    array's TypeKind IS its element kind, so registering `TArr` as (tyChar,
    REC_NONE) makes it the same table row as `Char`: with both operators
    declared, `c and d` on two Chars ran the ARRAY body and segfaulted inside
    Length. REC_ARRAY_OPERAND is what separates them, and the use site pairs it
    through OperandRecOfNode. See defs.inc for why the sentinel is negative.

    ELEMENT-KIND-BLIND, deliberately: `array of Char` and `array of LongInt`
    both key as (elemKind, REC_ARRAY_OPERAND), so they are distinct rows for
    the same reason two scalar kinds are. What this does NOT distinguish is a
    FIXED array from a dynamic one of the same element -- fpc does, and a
    program declaring both would take the first. Recorded rather than fixed:
    the operand table has no place to put an extent, and no measured program
    wants it. }
  if stk = tyUnknown then
  begin
    ai := FindArrayType(nm);
    if (ai >= 0) and (IntToTypeKind(ArrTypeElemTk[ai]) <> tyUnknown) then
    begin
      stk := IntToTypeKind(ArrTypeElemTk[ai]);
      rec := REC_ARRAY_OPERAND;
    end;
  end;
  if stk = tyUnknown then
    Error('operator overloading: ' + nm + ' is not a supported operand type');
  tk := Ord(stk);
end;

{ Parses: operator < (a, b: TMyType): Boolean; begin...end;
  Called when CurTok = tkIdent('operator') at top level }
procedure DeclareClassOperatorsAhead; forward;

function PasOneRow(node: Integer): Boolean;
{ node is a one-dimensional fixed array of plain elements, or a row that is one;
  the NDInfoElem* columns then have its element }
var subs, arr: Integer;
begin
  Result := False;
  if node < 0 then Exit;
  subs := 0;
  arr := node;
  if ASTKind[node] = AN_INDEX then
  begin
    subs := ASTNDRowSubs[node];
    if subs <= 0 then Exit;
    arr := ASTLeft[node];
  end;
  if (arr < 0) or not (ASTKind[arr] in [AN_IDENT, AN_FIELD, AN_DEREF]) then Exit;
  if not NodeArrShape(arr) then Exit;
  Result := (NDInfoNDims - subs = 1) and (NodeArrElemDynDepth(arr) = 0);
end;

function PasRowAsPtr(node: Integer): Integer;
{ a row, or an array in a record, where a pointer to its element is wanted is its address, as a whole
  array is: the row's first element was passed as one
  bug-p-a-matrix-row-passed-as-a-pointer-passes-its-first-element }
begin
  Result := node;
  if not PasSourceNow or (node < 0) then Exit;
  if not (ASTKind[node] in [AN_INDEX, AN_FIELD, AN_DEREF]) then Exit;
  if not PasOneRow(node) then Exit;
  Result := AllocNode(AN_ADDR);
  ASTLeft[Result] := node;
  ASTTk[Result] := Ord(tyPointer);
end;

procedure ParseUnitPropertySection;
{ `property P: T read G write S;` outside a class: a name for the two accessors.
  bug-p-a-property-declared-in-a-unit-is-refused }
var depth: Integer; nm, rd, wr: AnsiString;
begin
  Next;
  { `implementation` is an identifier too }
  while (CurTok.Kind = tkIdent) and (TokPos < TokCount) and (Tokens[TokPos].Kind in [tkColon, tkLBrack]) do
  begin
    nm := CurTok.SVal;
    rd := '';
    wr := '';
    Next;
    depth := 0;
    while (CurTok.Kind <> tkEOF) and ((depth > 0) or (CurTok.Kind <> tkSemicolon)) do
    begin
      if CurTok.Kind in [tkLParen, tkLBrack] then Inc(depth)
      else if CurTok.Kind in [tkRParen, tkRBrack] then Dec(depth)
      else if (depth = 0) and (CurTok.Kind = tkRead) then
      begin
        Next;
        rd := CurTok.SVal;
      end
      else if (depth = 0) and (CurTok.Kind = tkwrite) then
      begin
        Next;
        wr := CurTok.SVal;
      end
      else if (depth = 0) and CaseEqual(CurTok.SVal, 'index') then
        Error('property ' + nm + ': `index` is not supported for a property of a unit');
      Next;
    end;
    Expect(tkSemicolon, ';');
    if (rd = '') and (wr = '') then Error('property ' + nm + ' has neither read nor write');
    if UnitPropCount >= Length(UnitPropName) then
    begin
      depth := UnitPropCount * 2 + 16;
      SetLength(UnitPropName, depth);
      SetLength(UnitPropRead, depth);
      SetLength(UnitPropWrite, depth);
      SetLength(UnitPropUnit, depth);
    end;
    UnitPropName[UnitPropCount] := nm;
    UnitPropRead[UnitPropCount] := rd;
    UnitPropWrite[UnitPropCount] := wr;
    UnitPropUnit[UnitPropCount] := CurrentUnitIdx;
    Inc(UnitPropCount);
  end;
end;

procedure ExpandUnitProperty(asTarget: Boolean);
{ CurTok names a property of a unit: write its accessor there instead. As the
  target of an assignment, `P := e` is `S(e)` and `P[i] := e` is `S(i, e)`. }
var i, at, k, depth, close, assign: Integer; acc: AnsiString; toks: array[0..1] of TRawToken;
begin
  if not PasSourceNow or (CurTok.Kind <> tkIdent) then Exit;
  at := TokPos - 1;                  { the token of the name itself }
  i := UnitPropCount - 1;
  while (i >= 0) and not CaseEqual(UnitPropName[i], CurTok.SVal) do Dec(i);
  if i >= 0 then
  begin
    if (at > 0) and (Tokens[at - 1].Kind = tkDot) then Exit;
    if (FindSym(CurTok.SVal) >= 0) or (FindProc(CurTok.SVal) >= 0) or
       SelfMemberTakesName(CurTok.SVal, -1) or WithScopeTakesName(CurTok.SVal) then Exit;
  end
  else
  begin
    { `Unit.P` }
    if (TokPos + 1 >= TokCount) or (Tokens[TokPos].Kind <> tkDot) or (Tokens[TokPos + 1].Kind <> tkIdent) then Exit;
    acc := GetTokenStr(TokPos + 1);
    i := UnitPropCount - 1;
    while (i >= 0) and not CaseEqual(UnitPropName[i], acc) do Dec(i);
    if i < 0 then Exit;
    if FindSym(CurTok.SVal) >= 0 then Exit;
    if FindUnitOrAlias(CurTok.SVal) <> UnitPropUnit[i] then Exit;
    at := TokPos + 1;
  end;
  close := -1;                       { `P[...]`: its bracket's end }
  k := at + 1;
  if (k < TokCount) and (Tokens[k].Kind = tkLBrack) then
  begin
    depth := 0;
    while k < TokCount do
    begin
      if Tokens[k].Kind in [tkLParen, tkLBrack] then Inc(depth)
      else if Tokens[k].Kind in [tkRParen, tkRBrack] then Dec(depth);
      if depth = 0 then Break;
      Inc(k);
    end;
    close := k;
    k := close + 1;
  end;
  assign := -1;
  if asTarget and (k < TokCount) and (Tokens[k].Kind = tkAssign) then assign := k;
  if assign >= 0 then acc := UnitPropWrite[i] else acc := UnitPropRead[i];
  if acc = '' then
    if assign >= 0 then Error('property ' + UnitPropName[i] + ' is read-only')
    else Error('property ' + UnitPropName[i] + ' is write-only');
  if FindProc(acc) >= 0 then
  begin
    if assign >= 0 then
    begin
      depth := 0;
      k := assign + 1;
      while k < TokCount do
      begin
        if Tokens[k].Kind in [tkLParen, tkLBrack] then Inc(depth)
        else if Tokens[k].Kind in [tkRParen, tkRBrack] then Dec(depth)
        else if (depth = 0) and (Tokens[k].Kind in [tkSemicolon, tkEnd, tkElse, tkUntil, tkExcept, tkFinally, tkEOF]) then Break;
        Inc(k);
      end;
      depth := 0;
      NestTok(toks, depth, tkRParen, ')', 0, Tokens[k - 1].Line);
      InsertTokens(k, toks, 1);
      if close >= 0 then
      begin
        Tokens[close].Kind := tkComma;
        RemoveTokens(assign, 1);
      end
      else
        Tokens[assign].Kind := tkLParen;
    end
    else if close >= 0 then
      Tokens[close].Kind := tkRParen;
    if close >= 0 then Tokens[at + 1].Kind := tkLParen;
  end;
  depth := 0;
  k := Tokens[at].Line;
  NestTok(toks, depth, tkIdent, acc, 0, k);
  Tokens[at] := toks[0];
  if (at = TokPos - 1) and (UnitPropUnit[i] <> CurrentUnitIdx) and (UnitPropUnit[i] >= 0) then
  begin
    depth := 0;
    NestTok(toks, depth, tkIdent, Strs[UnitPropUnit[i]].Text, 0, k);
    NestTok(toks, depth, tkDot, '.', 0, k);
    InsertTokens(at, toks, 2);
  end;
  Dec(TokPos);
  Next;
end;

function OpConvTwinName(const nm: AnsiString): Boolean;
{ a type that is another one of fpc's under a second name here }
begin
  Result := CaseEqual(nm, 'currency') or CaseEqual(nm, 'comp') or CaseEqual(nm, 'extended') or
            CaseEqual(nm, 'string') or CaseEqual(nm, 'ansistring');
end;

procedure ParseOperatorDef;
var
  headerSeen: Boolean;   { a pass over the headers has put in `function __op__...` }
  opKind: TTokenKind;
  opKey, dupPi: Integer;
  scalarTk2: TTypeKind;
  synName: AnsiString;
  typeName, rightName, resultName: AnsiString;
  paramCount, bdepth: Integer;
  opAlreadyReg, scalarAlreadyReg: Boolean;
  recId: Integer;
  opTypeKind: Integer;
  rightTk, rightRec: Integer;
  depth, i, j: Integer;
  isFunc, foundClose: Boolean;
  nameOff, nameLen: Integer;
  procIdx: Integer;
  isClassOp: Boolean;          { the declaration was spelled `class operator` }
  qualName: AnsiString;        { ...and the `TRec.` it was qualified with }
  qualTk, qualRec: Integer;
  savedCMC, savedMIOp: Integer;  { CurMethClass / MethImplOwnerCi across the body -- see below }
begin
  { `class operator TPt.+ (const a, b: TPt): TPt;` — FPC's ADVANCED-RECORD operator syntax.
    Both the `class` prefix and the `TRec.` qualifier are accepted and dropped: pxx keys an
    operator on its OPERAND TYPES, not on an owning type, so the qualifier carries no
    information the signature does not already have. A plain top-level
    `operator + (a, b: TPt): TPt` was already supported and means exactly the same thing —
    this just lets FPC's spelling through to the same machinery. }
  isClassOp := (CurTok.Kind = tkClass);
  if isClassOp then
    if (TokPos + 2 < TokCount) and (Tokens[TokPos + 1].Kind = tkIdent) and (Tokens[TokPos + 2].Kind = tkDot) then
    begin
      { an operator of a generic record is kept like any body of a template:
        each specialization gets its own.
        bug-p-the-operators-of-a-generic-record-are-refused }
      qualName := GetTokenStr(TokPos + 1);
      if (FindUClassInUnit(qualName, CurrentUnitIdx) < 0) and IsGenericTemplateName(qualName) then
      begin
        BufferGenericMethod(FindNameableTemplate(qualName, -1), TokPos - 1);
        Exit;
      end;
      if not InInterface then DeclareClassOperatorsAhead;
    end;
  if isClassOp then Next;
  Next; { consume 'operator' }
  qualName := '';
  if (CurTok.Kind = tkIdent) and (TokPos < TokCount) and (Tokens[TokPos].Kind = tkDot) then
  begin
    qualName := GetTokenStrFromRaw(Tokens[TokPos - 1].SOffset, Tokens[TokPos - 1].SLen);
    Next;   { the TRec qualifier }
    Next;   { the dot }
  end;
  { A `class operator` is a METHOD, so at top level it must name the record it
    belongs to. `class operator Add(A, B: TFoo): TFoo;` written outside any type
    is toperator10's %fail, and FPC says "constructors, destructors and class
    operators must be methods".

    This is reachable only from the top level: an in-record `class operator`
    DECLARATION never arrives here at all -- ParseTypeSection's member loop skips
    the signature to its `;` and discards it, because pxx keys an operator on its
    operand types and the declaration carries nothing the definition does not. So
    "no qualifier" here means "not attached to any record", with no third case.

    Before the Delphi NAME spellings landed the row was refused for an unrelated
    reason -- `Add` was not a recognised operator name -- and this check is what
    replaces that accident with the rule it was standing in for. }
  if isClassOp and (qualName = '') then
    Error('constructors, destructors and class operators must be methods: a '
          + '`class operator` outside a record or class body has no type to '
          + 'belong to (write `class operator TRec.<op>`, or drop `class` for a '
          + 'global operator)');
  { Resolve the qualifier HERE rather than after the body, because the body
    needs it: it is the scope the body parses in (see the CurMethClass note at
    ParseSubroutine below). ONE call, so the scope the body gets and the type the
    signature is checked against cannot disagree -- which is the same argument
    OperandTypeKindRec's own header makes about the two operand keys. A
    qualifier that names no type now reports at the HEADER instead of after the
    body, which is where it is. }
  qualTk := 0; qualRec := REC_NONE;
  if qualName <> '' then OperandTypeKindRec(qualName, qualTk, qualRec);
  opKind := CurTok.Kind;
  opKey := -1;
  { `in` and `><` are here for the same reason the keyword ones are: both are
    real operators the expression parser already builds an AN_BINOP for --
    `Ord(tkIn)` at the membership arm, `tkSymDiff` all the way down to five
    backends' codegen -- and neither could be OVERLOADED only because this list
    did not name it. Nothing else had to change for `operator in`.

    The KEYWORD-spelled operators (and/or/xor/shl/shr/not) belong in this list
    beside the punctuation ones: they are the same overloadable operators with a
    different lexeme, and FPC's own constexp.pas declares five of them on
    Tconstexprint. Leaving them out made `operator and (const a,b:T):T` a syntax
    error while `operator + (const a,b:T):T` was fine, which is a distinction
    the language does not draw. `not` is the unary one; the arity branch below
    is what separates it. }
  if opKind in [tkPlus, tkMinus, tkStar, tkSlash, tkDiv, tkMod, tkEq, tkNeq, tkLt, tkLe, tkGt, tkGe,
                tkAnd, tkOr, tkXor, tkShl, tkShr, tkNot, tkIn, tkSymDiff,
                tkPow] then
    opKey := Ord(opKind)
  else if opKind = tkAssign then
    { `operator :=(src): TDst` — implicit conversion at assignment }
    opKey := Ord(tkAssign)
  else if opKind = tkIdent then
  begin
    { Named operators (FPC): Implicit = the := form; Explicit fires at
      value casts; Inc/Dec at the Inc()/Dec() statements; Enumerator at for-in.
      Initialize/Finalize are MANAGEMENT operators — the compiler invokes them
      at a variable's lifetime events, not at an expression. }
    if CaseEqual(CurTok.SVal, 'implicit') then opKey := Ord(tkAssign)
    else if CaseEqual(CurTok.SVal, 'explicit') then opKey := OPK_EXPLICIT
    else if CaseEqual(CurTok.SVal, 'inc') then opKey := OPK_INC
    else if CaseEqual(CurTok.SVal, 'dec') then opKey := OPK_DEC
    else if CaseEqual(CurTok.SVal, 'enumerator') then opKey := OPK_ENUMERATOR
    else if CaseEqual(CurTok.SVal, 'initialize') then opKey := OPK_INITIALIZE
    else if CaseEqual(CurTok.SVal, 'finalize') then opKey := OPK_FINALIZE
    else if CaseEqual(CurTok.SVal, 'addref') then opKey := OPK_ADDREF
    else if CaseEqual(CurTok.SVal, 'copy') then opKey := OPK_COPY
    { THE DELPHI NAMES FOR THE OPERATORS ALREADY SPELLED ABOVE AS SYMBOLS.
      `class operator Add(a, b: T): T` and `operator + (a, b: T): T` declare the
      same thing; only the lexeme differs, exactly as `Implicit` and `:=` above
      already do. So they map onto the SAME opKey rather than growing a second
      key space -- the use site is an AN_BINOP carrying a token ordinal, and a
      separate key would mean every lookup asking twice.
      devdocs/dev/normalise-dont-special-case.md

      The table is written WHOLE rather than filled in as rows demand it. A
      partial table is the arm that stays broken: the corpus asks for Add,
      Subtract, Multiply, Modulus, Negative, Positive, NotEqual, GreaterThan,
      RightShift, LogicalAnd/Or/Xor/Not and In, and there is no reason the
      thirteenth spelling should be the one that errors.

      Delphi draws a Logical/Bitwise distinction that Pascal's `and`/`or`/`xor`/
      `not` do not: both spellings mean the same operator on the same operand
      types here, and pxx keys an operator on its operand types, so they
      deliberately collapse onto one key. RightShift lands on tkShrLogical for
      the reason the `shr` arm below documents -- the lexer gives `shr` no token
      of its own and the AST carries the renamed ordinal. }
    else if CaseEqual(CurTok.SVal, 'add') then opKey := Ord(tkPlus)
    else if CaseEqual(CurTok.SVal, 'positive') then opKey := Ord(tkPlus)
    else if CaseEqual(CurTok.SVal, 'subtract') then opKey := Ord(tkMinus)
    else if CaseEqual(CurTok.SVal, 'negative') then opKey := Ord(tkMinus)
    else if CaseEqual(CurTok.SVal, 'multiply') then opKey := Ord(tkStar)
    else if CaseEqual(CurTok.SVal, 'divide') then opKey := Ord(tkSlash)
    else if CaseEqual(CurTok.SVal, 'intdivide') then opKey := Ord(tkDiv)
    else if CaseEqual(CurTok.SVal, 'modulus') then opKey := Ord(tkMod)
    else if CaseEqual(CurTok.SVal, 'leftshift') then opKey := Ord(tkShl)
    else if CaseEqual(CurTok.SVal, 'logicaland') then opKey := Ord(tkAnd)
    else if CaseEqual(CurTok.SVal, 'bitwiseand') then opKey := Ord(tkAnd)
    else if CaseEqual(CurTok.SVal, 'logicalor') then opKey := Ord(tkOr)
    else if CaseEqual(CurTok.SVal, 'bitwiseor') then opKey := Ord(tkOr)
    else if CaseEqual(CurTok.SVal, 'logicalxor') then opKey := Ord(tkXor)
    else if CaseEqual(CurTok.SVal, 'bitwisexor') then opKey := Ord(tkXor)
    else if CaseEqual(CurTok.SVal, 'logicalnot') then opKey := Ord(tkNot)
    else if CaseEqual(CurTok.SVal, 'bitwisenot') then opKey := Ord(tkNot)
    else if CaseEqual(CurTok.SVal, 'equal') then opKey := Ord(tkEq)
    else if CaseEqual(CurTok.SVal, 'notequal') then opKey := Ord(tkNeq)
    else if CaseEqual(CurTok.SVal, 'greaterthan') then opKey := Ord(tkGt)
    else if CaseEqual(CurTok.SVal, 'greaterthanorequal') then opKey := Ord(tkGe)
    else if CaseEqual(CurTok.SVal, 'lessthan') then opKey := Ord(tkLt)
    else if CaseEqual(CurTok.SVal, 'lessthanorequal') then opKey := Ord(tkLe)
    else if CaseEqual(CurTok.SVal, 'in') then opKey := Ord(tkIn)
    { `shr` is here rather than in the token list above because THE LEXER DOES
      NOT GIVE IT A TOKEN: `shl` lexes as tkShl (lexer.inc:327) and Pascal `shr`
      lexes as a plain tkIdent whose text is 'shr' -- ParseTerm spells the pair
      `(CurTok.Kind in [... tkShl]) or ((CurTok.Kind = tkIdent) and
      (CurTok.SVal = 'shr'))` at every one of its three sites for exactly that
      reason. That is a LEXING asymmetry and it survives; what does not is the
      operator id it used to leak into the AST. ParseTerm now renames it once,
      on the way in, so `ASTIVal[node]` carries Ord(tkShrLogical) — and this
      OVERLOAD KEY has to be the same value, because it is what FindOpOverload2
      is queried with when the use site's AN_BINOP is matched. The two must move
      together; test/test_operator_unary_and_keyword_forms.pas covers the pair and
      is what notices if they do not.
      bug-a-shr-reaches-the-ir-spelled-as-tkident }
    else if CaseEqual(CurTok.SVal, 'shr') then opKey := Ord(tkShrLogical)
    else if CaseEqual(CurTok.SVal, 'rightshift') then opKey := Ord(tkShrLogical);
  end;
  if opKey < 0 then
    Error('expected operator symbol after operator keyword');
  { Stay on operator token — do NOT call Next. TokPos → '(' }

  { Lookahead: the operand type name after EACH ':' at paren depth 1 — the
    first names the LEFT operand, the last the RIGHT one. `(a, b: T)` has one
    colon and both operands are T; `(a: Double; b: TCx)` has two and they
    differ, which is the whole point of the second key.

    The name comes from the token's own SOURCE TEXT, for every kind. This used
    to map four builtin type TOKENS back to names by hand (Integer/Boolean/
    Char/String), so `operator + (a: Double; b: TCx)` died at `operator: cannot
    determine operand type` — Double, Real, Single, Extended and LongWord are
    type KEYWORDS in this lexer and none of them was in the list. The resolution
    below already handles those names; only the token-to-name step was missing,
    and a hand-maintained list of which tokens have names is a list that will be
    short again the next time a type name becomes a keyword.
    feature-a-operator-table-keyed-on-both-operands }
  typeName := '';
  rightName := '';
  { PARAMETER COUNT, counted here because the synthesised NAME needs it and the
    name is built before ParseSubroutine has told us Procs[].ParamCount.
    `1 +` the separators at paren depth 1: `(const a,b: op1)` is 2,
    `(a: Double; b: TCx)` is 2, `(a: TFoo)` is 1. Bracket depth guards a set or
    array default value, which no operator has today and which would otherwise
    make a comma inside `[...]` look like a parameter break. }
  paramCount := 1;
  depth := 0;
  bdepth := 0;
  i := TokPos; { Tokens[TokPos] = '(' }
  while i < TokCount do
  begin
    if Tokens[i].Kind = tkLParen then Inc(depth)
    else if Tokens[i].Kind = tkRParen then
    begin
      Dec(depth);
      if depth = 0 then i := TokCount;   { end of the parameter list }
    end
    else if Tokens[i].Kind = tkLBrack then Inc(bdepth)
    else if Tokens[i].Kind = tkRBrack then Dec(bdepth)
    else if (depth = 1) and (bdepth = 0) and
            ((Tokens[i].Kind = tkComma) or (Tokens[i].Kind = tkSemicolon)) then
      Inc(paramCount)
    else if (Tokens[i].Kind = tkColon) and (depth = 1) then
    begin
      Inc(i);
      if (i < TokCount) and (Tokens[i].SLen > 0) then
      begin
        rightName := GetTokenStrFromRaw(Tokens[i].SOffset, Tokens[i].SLen);
        if typeName = '' then typeName := rightName;
      end;
    end;
    Inc(i);
  end;
  if typeName = '' then Error('operator: cannot determine operand type');
  if rightName = '' then rightName := typeName;

  OperandTypeKindRec(typeName, opTypeKind, recId);
  { `String` registers under BOTH the managed and frozen kinds — a string
    expression types as either depending on origin. }
  scalarTk2 := tyUnknown;
  if (recId = REC_NONE) and
     (CaseEqual(typeName, 'string') or CaseEqual(typeName, 'ansistring')) then
    scalarTk2 := tyString;

  { Determine function vs procedure: find matching ')' then check for ':' }
  depth := 0;
  i := TokPos;
  foundClose := False;
  while (i < TokCount) and not foundClose do
  begin
    if Tokens[i].Kind = tkLParen then Inc(depth)
    else if Tokens[i].Kind = tkRParen then
    begin
      Dec(depth);
      if depth = 0 then begin Inc(i); foundClose := True; end;
    end;
    if not foundClose then Inc(i);
  end;
  isFunc := (i < TokCount) and (Tokens[i].Kind = tkColon);

  { FPC named-result form: `operator + (a, b: T) z: T;` — the ident between ')'
    and ':' names the result variable. Excise it from the token stream (leaving
    the plain `): T` form) and bind it as an alias of Result for the body via
    OpResultAlias (consumed in FindSym). An alias — not a copy-out epilogue —
    so an early Exit still returns the value assigned so far. }
  OpResultAlias := '';
  if (not isFunc) and (i + 1 < TokCount) and (Tokens[i].Kind = tkIdent) and
     (Tokens[i + 1].Kind = tkColon) then
  begin
    OpResultAlias := GetTokenStrFromRaw(Tokens[i].SOffset, Tokens[i].SLen);
    { …and the thirteen token-parallel arrays, which this hand-written remove
      moved none of. It is the same class as the nested-routine lift's:
      open-coded rather than routed through RemoveTokens, so ShiftTokParallel --
      which is where that call would have got it for free -- never ran, and
      grepping RemoveTokens' callers cannot find it because it is not one.
      bug-p-after-a-nested-routine-is-lifted-a-later-syntax-error-names-the-wrong-token }
    ShiftTokParallel(i, -1);
    for j := i to TokCount - 2 do
    begin
      Tokens[j].Kind := Tokens[j + 1].Kind;
      Tokens[j].IVal := Tokens[j + 1].IVal;
      Tokens[j].Line := Tokens[j + 1].Line;
      Tokens[j].SOffset := Tokens[j + 1].SOffset;
      Tokens[j].SLen := Tokens[j + 1].SLen;
    end;
    Dec(TokCount);
    AdjustPass2Spans(i, -1);
    { the file map is keyed on absolute token indices — move it with the tokens
      (bug-a-a-diagnostic-in-a-used-unit-names-the-wrong-source-file) }
    AdjustSrcRanges(i, -1);
    isFunc := True;
  end;

  { THE SYNTHESISED NAME IS A SCHEME, NOT A COUNTER, AND THAT IS THE WHOLE FIX.

    It used to be `__op__` + OvrlCount, which is unique per PARSE rather than
    per DECLARATION -- so an interface header and its implementation definition
    would be given two different names and become two procs, one declared and
    never defined. That is why the interface header could not simply be routed
    here, and why a unit's operator was invisible to anything compiled before
    its implementation section (a circular implementation-`uses` is exactly that
    situation).

    Two operator declarations must collide in this name if and only if they are
    the SAME declaration, so every component FPC uses to tell two operators
    apart is in it and nothing else is:

      opKey | left operand type | right operand type | param count | result type

    ARITY has to be here: `operator -(a: TFoo): TFoo` and
    `operator -(a, b: TFoo): TFoo` agree on every other component, because
    rightName is read off the LAST colon and is TFoo for both. THE RESULT TYPE
    has to be here too: `operator :=(a: Integer): TA` beside
    `operator :=(a: Integer): TB` is a legal pair the duplicate-conversion check
    deliberately allows.

    Type names go in as their SOURCE TEXT, so two spellings of one type (a name
    and its alias) would make two procs and a `forward declared but not defined`
    -- the same thing FPC reports for a mismatched forward, and for the same
    reason. Case does not matter: FindProc falls back to a case-insensitive
    match, so `op1` and `Op1` still find one proc.
    bug-p-an-operator-declared-in-a-unit-interface-is-not-registered-until-its-body-is-parsed }
  resultName := '';
  if isFunc and (i + 1 < TokCount) and (Tokens[i + 1].SLen > 0) then
    resultName := GetTokenStrFromRaw(Tokens[i + 1].SOffset, Tokens[i + 1].SLen);
  synName := '__op__';
  AppendChar(synName, Chr(Ord('0') + (opKey div 1000) mod 10));
  AppendChar(synName, Chr(Ord('0') + (opKey div 100) mod 10));
  AppendChar(synName, Chr(Ord('0') + (opKey div 10) mod 10));
  AppendChar(synName, Chr(Ord('0') + opKey mod 10));
  synName := synName + '_' + typeName + '_' + rightName + '_';
  AppendChar(synName, Chr(Ord('0') + (paramCount div 10) mod 10));
  AppendChar(synName, Chr(Ord('0') + paramCount mod 10));
  synName := synName + '_' + resultName;

  { Insert 'function/procedure synName' at TokPos (before '(') }
  headerSeen := (TokPos + 1 < TokCount) and
    (Tokens[TokPos].Kind in [tkFunction, tkProcedure]) and
    (Tokens[TokPos + 1].Kind = tkIdent);
  if not headerSeen then
  begin
  EnsureTokCapacity(TokCount + 3);
  { The same for the INSERT side, and this one is MEASURED: with an `operator`
    definition in the file, a later `if q 2 then` was reported as
    `expected 'then' before 'WriteLn'` -- two tokens late, which is exactly the
    insert width -- with the `near:` window shifted to match. Delete the operator
    and the identical error names '2'. ShiftTokParallel's positive branch also
    fills the two new slots: directive state inherited from atPos-1, spelling and
    C-attribute channels zeroed, which is right because both tokens are
    synthesized and have no source range. Called with the OLD TokCount in place,
    which is its stated contract. }
  ShiftTokParallel(TokPos, 2);
  for j := TokCount - 1 downto TokPos do
  begin
    Tokens[j + 2].Kind := Tokens[j].Kind;
    Tokens[j + 2].IVal := Tokens[j].IVal;
    Tokens[j + 2].Line := Tokens[j].Line;
    Tokens[j + 2].SOffset := Tokens[j].SOffset;
    Tokens[j + 2].SLen := Tokens[j].SLen;
  end;
  Inc(TokCount, 2);
  AdjustPass2Spans(TokPos, 2);
  AdjustSrcRanges(TokPos, 2);   { …and the same for the insert }
  { No AdjustPass2Spans, for the reason spelled out at the splice in
    pasparser_generic.inc: ParseOperatorDef is reached only from ParseProgram
    and ParseUnit — an operator DEFINITION, never a body — so Pass2Active cannot
    be true here. Verified by instrumentation, not only by reading.
    bug-a-the-specialization-splice-does-not-adjust-the-body-pass-spans }

  if isFunc then Tokens[TokPos].Kind := tkFunction
  else Tokens[TokPos].Kind := tkProcedure;
  Tokens[TokPos].IVal := 0; Tokens[TokPos].Line := 0;
  Tokens[TokPos].SOffset := 0; Tokens[TokPos].SLen := 0;

  nameOff := TokCharLen;
  nameLen := Length(synName);
  if TokCharLen + nameLen > TOKCHAR_CAP then Error('token char pool overflow');
  for j := 1 to nameLen do
  begin
    TokChars[TokCharLen] := synName[j];
    Inc(TokCharLen);
  end;
  Tokens[TokPos+1].Kind := tkIdent;
  Tokens[TokPos+1].IVal := 0; Tokens[TokPos+1].Line := 0;
  Tokens[TokPos+1].SOffset := nameOff;
  Tokens[TokPos+1].SLen := nameLen;
  end;

  { A `class operator TRec.<op>` BODY IS A STATIC METHOD OF TRec, and until now
    it was parsed as a bare global `function __op__NN`. So the body could not
    see the record's own `class var`s, class consts or nested types without a
    qualifier -- `Inc(InitializeCount)` inside `class operator TFoo.Initialize`
    was `undefined variable (InitializeCount)` while the identical line inside
    `procedure TFoo.Bump` and inside `class procedure TFoo.CBump` both resolved.
    ONE ARM OF A THREE-WAY CASE, and the two that worked are what made this read
    as a management-operator gap rather than a scope one (fpc testsuite
    tmoperator7). devdocs/dev/normalise-dont-special-case.md

    CurMethClass is the whole mechanism: FindVarSym falls back to FindClassVar on
    it, and the class-const, property and nested-type lookups key on it too. It
    is exactly what ParseProcDecl sets for a method impl.

    CurSelfClass is deliberately NOT set. A class operator is STATIC -- there is
    no instance and no Self -- and ParseProcDecl draws the same line one line
    apart: `if not UMthIsStatic[mmi] then CurSelfClass := ...` and then
    CurMethClass unconditionally. Setting Self here would make a bare FIELD name
    resolve in a body that has no object to read it from.

    ParseProcDecl clears CurMethClass on its way out, so the restore below is
    what a nested operator definition would need; ParseOperatorDef is top-level
    only today, and the save/restore costs nothing and stops that being a fact
    the next caller has to rediscover. }
  savedCMC := CurMethClass;
  savedMIOp := MethImplOwnerCi;
  if qualRec <> REC_NONE then CurMethClass := qualRec;
  { ...and MethImplOwnerCi, because NESTED TYPES key on that one and not on
    CurMethClass. `var n: TAlias` in the operator body, where TAlias is declared
    inside TFoo, is resolved by ParseTypeKind through FindNestedType against
    MethImplOwnerCi -- so setting only the class-var/class-const scope left
    `unknown type: TAlias` behind. TWO variables carry "which type is this body
    a member of", and a fix that sets one of them looks complete right up to the
    first declaration that reads the other. ParseProcDecl saves and restores
    MethImplOwnerCi itself, so this value holds for exactly the body. }
  if qualRec >= REC_UCLASS_BASE then MethImplOwnerCi := qualRec - REC_UCLASS_BASE;

  { Advance into the injected 'function/procedure' token }
  Next;
  ParseSubroutine;
  CurMethClass := savedCMC;
  MethImplOwnerCi := savedMIOp;
  OpResultAlias := '';

  { After ParseSubroutine, the proc is registered — look it up by synName }
  procIdx := FindProc(synName);
  if procIdx < 0 then Error('operator: internal error, proc not found after parse');
  { The SECOND key, resolved now that the arity is known. A unary or conversion
    operator has no right operand and stores none — it is looked up by the
    single-key FindOpOverload, which does not read these columns. }
  rightTk := Ord(tyUnknown);
  rightRec := REC_NONE;
  if Procs[procIdx].ParamCount = 2 then
    OperandTypeKindRec(rightName, rightTk, rightRec);
  { THE SAME DECLARATION, SEEN TWICE. With the name scheme above, a unit's
    interface header and its implementation definition are ONE proc, so both
    parses arrive here with every component of the row equal. Registering again
    is harmless for lookup and NOT harmless for the duplicate-conversion check
    below, which reads the table and would refuse every interface-declared
    `:=`/`Implicit`/`Explicit` as a duplicate of itself. Asked once, here, so
    the two consumers cannot disagree about what "already there" means. }
  opAlreadyReg := OpOverloadRowExists(opKey, opTypeKind, recId, rightTk, rightRec, procIdx);
  scalarAlreadyReg := (scalarTk2 <> tyUnknown) and
    OpOverloadRowExists(opKey, Ord(scalarTk2), REC_NONE, rightTk, rightRec, procIdx);
  { Arity: conversion/unary named operators take exactly ONE parameter —
    FPC rejects `operator :=(S1, S2: String)` (tassignmentoperator1 %fail). }
  { AddRef is recognised so the spelling is not a syntax error, and still
    refused: accepting one silently would give a record whose invariant simply
    never runs, which is worse than not compiling.

    COPY IS DISPATCHED NOW and AddRef is not, which is not an arbitrary split.
    Measured against fpc 3.2.2 with three programs differing only in which
    operators are declared: the two fire at DISJOINT SITES and neither ever
    displaces the other. Copy is the ASSIGNMENT event (`b := a`, `b := Mk`,
    `arr[0] := a`) and hooks the record-assignment lowering, which already had
    the branch to hang it on. AddRef is the BY-VALUE PARAMETER copy and ONLY
    that -- a `const` or `var` parameter runs neither -- so it is a different
    hook in a different pass, and the ticket's old framing of one event with a
    precedence rule between two operators described a choice that has no site
    at which it could arise.
    feature-pascal-management-operators-copy-and-addref }
  if opKey = OPK_COPY then
  begin
    { `class operator Copy(constref src: TFoo; var dst: TFoo)` — FPC's shape.
      Both parameters cross by reference, which the emitter relies on: it hands
      the operator two ADDRESSES. `var` is by-ref and a `const` record parameter
      is forced by-ref as well, so this holds for a small record too. }
    if Procs[procIdx].ParamCount <> 2 then
      Error('class operator Copy must take exactly two parameters '
            + '(constref source, var destination)');
    if Procs[procIdx].IsFunc then
      Error('class operator Copy must be a procedure (no result)');
    if recId = REC_NONE then
      Error('class operator Copy needs a record operand type');
    if not Procs[procIdx].Params[1].IsRef then
      Error('class operator Copy takes its destination as a var parameter');
  end;
  if (opKey = OPK_INITIALIZE) or (opKey = OPK_FINALIZE) or (opKey = OPK_ADDREF) then
  begin
    { `class operator Initialize(var a: TFoo)` — exactly one VAR parameter of
      the record type, and no result. FPC's own shape.

      AddRef has the SAME shape and joins this arm rather than getting a fourth
      copy of the identical four checks. It differs only in WHERE it fires — the
      by-value parameter copy, see IRRecUnaryOpCall — never in how it is
      declared. }
    if Procs[procIdx].ParamCount <> 1 then
      Error('a management operator must take exactly one parameter');
    if Procs[procIdx].IsFunc then
      Error('a management operator must be a procedure (no result)');
    if recId = REC_NONE then
      Error('a management operator needs a record or class operand type');
    if not Procs[procIdx].Params[0].IsRef then
      Error('a management operator takes its operand as a var parameter');
  end
  else if (opKey = Ord(tkAssign)) or (opKey = OPK_EXPLICIT) or (opKey = OPK_INC) or
     (opKey = OPK_DEC) or (opKey = OPK_ENUMERATOR) then
  begin
    if Procs[procIdx].ParamCount <> 1 then
      Error('this operator must take exactly one parameter');
    { FPC forbids an EXPLICIT conversion operator between two BUILT-IN ordinal
      types (toperator90's `operator Explicit (LongInt): Boolean` %fail): a
      standard conversion already exists, and a cast has to mean the standard
      one. A string/record/class/float on either side makes it a legal user
      conversion (tgenfunc8's LongInt <-> String).

      THE IMPLICIT FORM IS ALLOWED and used to be refused here beside it,
      because `Implicit` and `:=` share OPK with nothing separating them. The
      corpus states the rule as a PAIR and states it explicitly: toperator89 is
      `operator := (aArg: LongInt): Boolean` carrying `{ %NORUN }` and the
      comment "overloading the implicit assignment is allowed", toperator90 is
      the same conversion spelled `Explicit` carrying `{ %FAIL }` and the
      comment "overloading the explicit assignment is NOT allowed". Same
      operand types, same result type, opposite answers, differing only in the
      key -- which is as clean a discriminator as this corpus offers, and it is
      why this is not a widening judged by taste.
      Nothing else in the %FAIL population depends on the `:=` half: the other
      three refusable `operator :=` rows are tassignmentoperator1 (two
      parameters -- the arity branch above) and toperator92/95 (two conversions
      to the same result type -- the duplicate check below), and String is not
      ordinal in any case. }
    if (opKey = OPK_EXPLICIT) and
       (recId = REC_NONE) and TypeIsOrdinal(IntToTypeKind(opTypeKind)) and
       TypeIsOrdinal(Procs[procIdx].RetType) then
      Error('impossible operator overload: a standard conversion between these types exists');
  end
  else if ((opKey = Ord(tkMinus)) or (opKey = Ord(tkNot)) or (opKey = Ord(tkPlus))) and
          (Procs[procIdx].ParamCount = 1) then
  begin
    { The UNARY overload of a symbol that is also binary. `-` carries both in
      FPC and in real code -- constexp.pas declares the pair on Tconstexprint --
      so the arity is what tells them apart, here and in FindOpOverloadUnary.
      `not` is unary only, and rides the same branch rather than getting one of
      its own.

      Unary `+` is here too, since 2026-09-05. It was excluded because
      ParseSimpleExpr ate a leading plus as an identity before any node existed
      -- and the note said that if a corpus ever needed it, that was a ticket
      rather than a line here. The corpus needs it: terecs6 and terecs14 both
      declare `class operator Positive`, and terecs6 asserts the CALL happens
      (its body returns a.F+1, so identity gives the wrong VALUE rather than a
      diagnostic). ParseSimpleExpr now remembers the plus and dispatches on the
      parsed operand; nothing else moved.

      Same operand rule as the binary branch: the operation must not already be
      predefined, i.e. the operand has to be an aggregate. }
    if recId = REC_NONE then
      Error('impossible operator overload: this operation is predefined for built-in operand types');
    if not Procs[procIdx].IsFunc then
      Error('a unary operator must be a function (it has a result)');
  end
  else
  begin
    if Procs[procIdx].ParamCount <> 2 then
      Error('binary operator must take exactly two parameters');
    { FPC forbids overloading a BINARY symbol operator when the operation is
      predefined for the operand types — at least one operand must be a
      record/class (toperator13..68 %fails: +,-,<,= on LongInt/AnsiString).

      EITHER operand, which is what FPC means and what this checked wrongly:
      it read the LEFT operand only, so `operator * (a: Integer; b: TCx)` — a
      scalar on the left, the record on the right — was refused as if it were
      Integer*Integer. Widening the check alone would have been WORSE than the
      refusal: the table is keyed on the left operand, so the entry lands under
      (tkStar, tyInteger, REC_NONE) and a plain `3 * 5` would find it. What
      makes it safe is the use sites, which now consult the table only when one
      of the operands actually IS an aggregate, and take no fallback when the
      left one is not. See decide-operator-table-keyed-on-one-operand-or-two.
      feature-a-operator-table-keyed-on-both-operands }
    { `**` IS THE ONE BINARY SYMBOL WITH NO PREDEFINED MEANING, so the rule this
      check states does not reach it: there is nothing for a scalar `**` overload
      to shadow. fpc agrees and its own math unit relies on it -- `operator **`
      there is declared on plain floats, and toperator78 declares
      `operator ** (left, right: LongInt)` at top level as a row that must
      COMPILE.

      The safety argument the comment above makes for the widened check is what
      lets this through rather than an exception to it. What made a scalar-keyed
      entry dangerous was the FALLBACK: `3 * 5` would find an (tkStar, tyInteger)
      row. ParsePowTerm has no fallback to poison -- `**` has no arithmetic path
      at all, so the table lookup is the ONLY thing it can do and a scalar entry
      is exactly what it must find. }
    { ASK THE TABLE, not "is one operand an aggregate". The rule fpc applies is
      that the operation must not ALREADY be defined for these operand types,
      and the aggregate test was an approximation of it that refused 92 of the
      209 measured same-type cells fpc accepts -- `operator div (a, b: Single)`,
      `operator and (a, b: Char)`, `operator >< (a, b: LongInt)`,
      `operator - (a, b: AnsiString)` are all legal fpc and were all refused.
      OperationIsPredefined carries the measured table and the reasoning.

      `**` NO LONGER NEEDS ITS EXEMPTION and does not have one: it is a row of
      the table with nothing in it. The old `opKey <> Ord(tkPow)` clause existed
      because the aggregate rule had nowhere to put a row.
      bug-p-the-operator-predefined-check-is-an-aggregate-approximation }
    { AN ARRAY OPERAND IS NEVER THE PREDEFINED SCALAR OPERATION, and asking the
      table without this row said it was. OperationIsPredefined keys on the two
      KINDS, and an array's kind IS its element's -- so `operator + (a, b:
      TNums)` over `array of LongInt` was refused as "predefined for built-in
      operand types", naming integer `+`. fpc 3.2.2 accepts it, measured
      alongside the other two rows of test_operator_array_operand.

      The third consumer of the same fact in this fix, which is the shape worth
      naming: the operand NAME door (OperandTypeKindRec), the use-site KEY
      (OperandRecOfNode) and this CHECK each had to learn that an array is not
      its element. REC_ARRAY_OPERAND is what all three ask, so a fourth consumer
      asks it too rather than re-deriving it from the kind.
      bug-p-an-enum-or-array-type-cannot-be-named-as-an-operator-operand }
    if (recId <> REC_ARRAY_OPERAND) and (rightRec <> REC_ARRAY_OPERAND) and
       OperationIsPredefined(opKey, opTypeKind, rightTk) then
      Error('impossible operator overload: this operation is predefined for built-in operand types');
  end;
  { FPC-parity rejections (bug-pascal-missing-diagnostics-fail-tests): }
  { = / <> are predefined for CLASS operands (reference equality) and cannot
    be overloaded (toperator71). The PXX dialect deliberately allows it (value
    equality on classes, test_op_overload.pas), so the rejection is strict-only.
    Other operators on records/classes are the normal overload surface and stay. }
  if StrictOperator and (opTypeKind = Ord(tyClass)) and
     ((opKey = Ord(tkEq)) or (opKey = Ord(tkNeq))) then
    Error('impossible operator overload: = and <> are predefined for class types (reference equality)');
  { A SECOND := / Implicit / Explicit from the same source type to the same
    RESULT type is ambiguous at every use site — String[80] vs String[90]
    targets are indistinguishable (toperator92; toperator95 splits the same
    pair across a class operator and a global one). Distinct results remain
    legal.

    "The same result type" used to mean the same type KIND, which made two
    conversions to two different RECORDS a duplicate — `operator :=(Integer):
    TA` and `operator :=(Integer): TB` are both `tyRecord`. FPC takes that pair,
    and so does the lookup now that it keys on the destination's record id, so
    the check asks the lookup rather than re-deciding what "same" means.

    maxRank 0: only an EXACT source-kind clash is a duplicate. QWord and Int64
    to one destination are two conversions, not one written twice — that is the
    pair FPC's own constexp.pas declares. }
  if ((opKey = Ord(tkAssign)) or (opKey = OPK_EXPLICIT)) and (not opAlreadyReg) then
  begin
    dupPi := FindOpConvDeclDup(opKey, opTypeKind, recId,
                               Ord(Procs[procIdx].RetType), ProcRetRecId[procIdx],
                               ProcRetStrCap[procIdx]);
    { Currency is Double here, Comp is Int64 and a plain string may be AnsiString:
      the two conversions are one, and the first serves
      bug-p-a-conversion-operator-for-currency-beside-one-for-double }
    if (dupPi >= 0) and PasSourceNow and
       (OpConvTwinName(typeName) or OpConvTwinName(resultName)) then
      opAlreadyReg := True
    else if dupPi >= 0 then
      Error('duplicate conversion operator: this source type already converts to this result type');
  end;
  { `class operator TFoo.GreaterThan(i, j: TBar): Boolean` -- a qualified
    operator none of whose types is the type it is qualified with. terecs7's
    %fail, and FPC states the rule in its own message, which is where this
    wording comes from rather than from a guess:
      "Either the result or at least one parameter must be of type TFoo"
    THE RESULT COUNTS, and that half is not decoration: a conversion INTO the
    record -- `class operator TFoo.Implicit(a: Integer): TFoo` -- has no operand
    of TFoo at all and is legal, verified against fpc 3.2.2 before this check
    was written. Testing the operands alone would have refused it.

    Only when the qualifier RESOLVES to a record: an unresolvable qualifier
    would otherwise answer REC_NONE and make every operator under it illegal. }
  if qualName <> '' then
  begin
    { qualTk/qualRec were resolved at the header -- see the note there. }
    if (qualRec <> REC_NONE) and (recId <> qualRec) and (rightRec <> qualRec) and
       (ProcRetRecId[procIdx] <> qualRec) then
      Error('either the result or at least one parameter must be of type '
            + qualName);
  end;
  { A SECOND operator under a key the table ALREADY holds for a different proc.
    FindOpOverload returns the FIRST matching row, so the second declaration is
    dead: it compiles, it is never called, and nothing said so.

    This is not new -- two identical declarations always collapsed this way --
    but it became REACHABLE THROUGH TWO DIFFERENT SPELLINGS the moment a named
    scalar alias could name an operand (OperandTypeKindRec, this file). With
    `Twice = type Integer`, `operator enumerator(a: Integer)` and
    `operator enumerator(a: Twice)` are two source lines that produce one key,
    and tforin15 is exactly that program: it ran the Integer body and printed 1
    where fpc prints 2. A SILENT WRONG ANSWER IS WORSE THAN THE REFUSAL IT
    REPLACED, so the collision has to say so -- CLAUDE.md, loud beats silent.

    A warning and not an Error: pxx keys operators on operand types and the
    dialect deliberately allows what fpc refuses, so rejecting the pair would
    turn a diagnostic gap into a compat one. Distinguishing the two rows for
    real needs alias IDENTITY in the table AND at the use site, which
    bug-p-a-distinct-type-declaration-is-parsed-but-is-not-distinct settled is a
    channel, not a predicate -- filed, not half-built here. }
  { NOT FOR CONVERSION OPERATORS, and that exclusion is the whole population
    question. `:=`/Implicit/Explicit are identified by their RESULT type as well
    as their operands -- `Explicit(TTest): String[80]` and `: String[90]` are two
    different conversions -- and the Ovrl* key does not carry a result type, so
    every legitimate pair of them looks like a collision here. They have their
    own guard (the duplicate-conversion check above, which reads the result and
    its capacity) and their own destination-aware lookup (FindOpConvRanked), so
    the earlier row is NOT what their use sites find.

    Measured 2026-09-07, after this warning was written without the exclusion:
    it fired on the TString80/TString90 pair in the same program where both
    casts correctly reached their own operator. A warning that fires on working
    code is worse than none -- it trains the reader to ignore the one case it
    exists for. }
  if (not opAlreadyReg) and
     (opKey <> Ord(tkAssign)) and (opKey <> OPK_EXPLICIT) and
     (recId <> REC_ARRAY_OPERAND) and (rightRec <> REC_ARRAY_OPERAND) and
     OpOverloadKeyTakenByOther(opKey, opTypeKind, recId, rightTk, rightRec, procIdx) then
    Warn('operator is already overloaded for these operand types: this ' +
         'declaration is registered but the earlier one is what every use site ' +
         'finds');
  if not opAlreadyReg then
  begin
    RegisterOpOverload(opKey, opTypeKind, recId, rightTk, rightRec, procIdx);
    if recId = REC_ARRAY_OPERAND then OvrlLeftArrAi[OvrlCount - 1] := FindArrayType(typeName);
    if rightRec = REC_ARRAY_OPERAND then OvrlRightArrAi[OvrlCount - 1] := FindArrayType(rightName);
  end;
  if (scalarTk2 <> tyUnknown) and (not scalarAlreadyReg) then
    RegisterOpOverload(opKey, Ord(scalarTk2), REC_NONE, rightTk, rightRec, procIdx);
end;

{ An operator's body is compiled where it stands, and it may use an operator of
  the record whose body comes later: `Result := a + (-b)` in the binary `-`
  above the unary one. The headers of the class operators that follow are read
  first, as a unit's interface does, so all of them are registered. Called at
  the `class` of the first one; a header read before is left alone.
  bug-p-an-operator-body-cannot-use-an-operator-whose-body-comes-later }
procedure DeclareClassOperatorsAhead;
var i, d, savePos: Integer; saveIface: Boolean; q: AnsiString;
begin
  savePos := TokPos - 1;
  saveIface := InInterface;
  i := TokPos + 3;
  { the header of this one was read by an earlier call: so were the rest }
  if (i + 1 < TokCount) and (Tokens[i + 1].Kind in [tkFunction, tkProcedure]) then Exit;
  while (i + 5 < TokCount) and (Tokens[i].Kind <> tkEOF) and
        not ((Tokens[i].Kind = tkEnd) and (Tokens[i + 1].Kind = tkDot)) do
  begin
    if (Tokens[i].Kind = tkClass) and (Tokens[i + 1].Kind = tkIdent) and
       (Tokens[i + 2].Kind = tkIdent) and (Tokens[i + 3].Kind = tkDot) and
       (Tokens[i + 5].Kind = tkLParen) and TokenCaseEqual(i + 1, 'operator') then
    begin
      q := GetTokenStr(i + 2);
      { a named result (`): T z: T`) is cut out of the tokens by the parse, so
        such a header can be read only once }
      d := i + 5;
      while (d < TokCount) and (Tokens[d].Kind <> tkRParen) and (Tokens[d].Kind <> tkEOF) do Inc(d);
      if (FindUClass(q) >= 0) and (d + 1 < TokCount) and (Tokens[d + 1].Kind <> tkIdent) then
      begin
        TokPos := i;
        Next;
        InInterface := True;
        ParseOperatorDef;
        InInterface := saveIface;
      end;
    end;
    Inc(i);
  end;
  TokPos := savePos;
  Next;
end;

{ Linear (row-major) index of an N-D fixed array element, built from AST nodes so
  it feeds the ordinary 1-D AN_INDEX (no codegen change). Reads the dims from
  NDInfoLo/Span and the parsed index exprs from NDIdxNode; nd dimensions.
  Horner form: acc = (i0-lo0); acc = acc*span_d + (i_d - lo_d) for d = 1..nd-1. }
function NDChkIdx(idxNode: Integer; lo, hi: Int64): Integer;
{ {$R+}: wrap ONE N-D subscript in PXXRangeChkI64(i, lo, hi) — the flattened
  Horner index reaches IR as a single expression, so per-dimension bounds can
  only be applied here at composition time (statement-anchored, like every
  other {$R+} site). Passthrough when checks are off; REFUSED when they are
  on and builtinheap is absent, as in IRWrapChkBounds
  (feature-range-checks-nd-bases). }
var pi, a1, a2, a3, litN: Integer;
begin
  Result := idxNode;
  if not StmtRChecks then Exit;
  pi := FindProc('PXXRangeChkI64');
  if pi < 0 then
    Error('{$R+}: PXXRangeChkI64 runtime helper not found (builtinheap not loaded)');
  a1 := AllocNode(AN_ARG); ASTLeft[a1] := idxNode; ASTTk[a1] := Ord(tyInt64);
  litN := AllocNode(AN_INT_LIT); ASTIVal[litN] := lo; ASTTk[litN] := Ord(tyInt64);
  a2 := AllocNode(AN_ARG); ASTLeft[a2] := litN; ASTTk[a2] := Ord(tyInt64);
  ASTRight[a1] := a2;
  litN := AllocNode(AN_INT_LIT); ASTIVal[litN] := hi; ASTTk[litN] := Ord(tyInt64);
  a3 := AllocNode(AN_ARG); ASTLeft[a3] := litN; ASTTk[a3] := Ord(tyInt64);
  ASTRight[a2] := a3;
  Result := AllocNode(AN_CALL); ASTIVal[Result] := pi;
  ASTLeft[Result] := a1; ASTRight[Result] := -1; ASTTk[Result] := Ord(tyInt64);
end;

function BuildFlatNDIndex(nd: Integer): Integer;
var d, loLit, spanLit, diff, scaled, acc: Integer;
begin
  loLit := AllocNode(AN_INT_LIT); ASTIVal[loLit] := NDInfoLo[0]; ASTTk[loLit] := Ord(tyInteger);
  acc := AllocNode(AN_BINOP); ASTIVal[acc] := Ord(tkMinus);
  ASTLeft[acc] := NDChkIdx(NDIdxNode[0], NDInfoLo[0],
                           NDInfoLo[0] + NDInfoSpan[0] - 1);
  ASTRight[acc] := loLit; ASTTk[acc] := Ord(tyInteger);
  for d := 1 to nd - 1 do
  begin
    spanLit := AllocNode(AN_INT_LIT); ASTIVal[spanLit] := NDInfoSpan[d]; ASTTk[spanLit] := Ord(tyInteger);
    scaled := AllocNode(AN_BINOP); ASTIVal[scaled] := Ord(tkStar);   { acc * span_d }
    ASTLeft[scaled] := acc; ASTRight[scaled] := spanLit; ASTTk[scaled] := Ord(tyInteger);
    loLit := AllocNode(AN_INT_LIT); ASTIVal[loLit] := NDInfoLo[d]; ASTTk[loLit] := Ord(tyInteger);
    diff := AllocNode(AN_BINOP); ASTIVal[diff] := Ord(tkMinus);    { i_d - lo_d }
    ASTLeft[diff] := NDChkIdx(NDIdxNode[d], NDInfoLo[d],
                              NDInfoLo[d] + NDInfoSpan[d] - 1);
    ASTRight[diff] := loLit; ASTTk[diff] := Ord(tyInteger);
    acc := AllocNode(AN_BINOP); ASTIVal[acc] := Ord(tkPlus);       { scaled + diff }
    ASTLeft[acc] := scaled; ASTRight[acc] := diff; ASTTk[acc] := Ord(tyInteger);
  end;
  Result := acc;
end;

{ A single leading subscript on an >=2-D fixed array selects a whole sub-array
  (row): `m[i]` of `array[a..b, c..d] of T` is the row `array[c..d] of T` at
  byte offset (i-lo0)*span1*..*span_{nd-1} elements. Build that flat element
  index so the ordinary element-stride AN_INDEX lands on the row's first
  element; its address is then the row base (what a `var`/`const` array param or
  whole-row reference needs). NDInfo* must be filled (NodeArrNDInfo). }
function BuildPartialNDIndex(indexNode: Integer; k: Integer): Integer;
var d, trailing, spanLit, acc, flat: Integer;
begin
  flat := BuildFlatNDIndex(k);
  trailing := 1;
  for d := k to NDInfoNDims - 1 do trailing := trailing * NDInfoSpan[d];
  acc := flat;
  if trailing <> 1 then
  begin
    spanLit := AllocNode(AN_INT_LIT); ASTIVal[spanLit] := trailing; ASTTk[spanLit] := Ord(tyInteger);
    acc := AllocNode(AN_BINOP); ASTIVal[acc] := Ord(tkStar);
    ASTLeft[acc] := flat; ASTRight[acc] := spanLit; ASTTk[acc] := Ord(tyInteger);
  end;
  ASTRight[indexNode] := acc;
  { The stamp and the index arithmetic are set TOGETHER, by one routine that
    takes the index node, because they are one fact stated twice and every call
    site is another chance to state only half of it. The row builder used to
    return the arithmetic and let each caller assign it; a caller that then
    forgot the stamp would build a sub-array that every consumer reads as an
    element -- silently, which is precisely what this column exists to end. }
  ASTNDRowSubs[indexNode] := k;
  Result := acc;
end;

procedure BuildPartialNDRowIndex(indexNode: Integer; rowIdxNode: Integer);
begin
  NDIdxNode[0] := rowIdxNode;
  BuildPartialNDIndex(indexNode, 1);
end;

{ If `node` is an N-D fixed array reference (a SymArrNDims ident, an
  UFldArrNDims record field, or a DEREF of a pointer to one), fill NDInfo* and
  return True. Lets m[..], r.m[..] and p^[..] share one path.

  The deref arm reads the pointee's shape off the POINTER symbol, where
  SymPtrElemNDims and the SymArrDimLo/Span rows already carry it (a pointer
  symbol has SymArrNDims=0, so those slots are free — the C frontend's
  `elem (*p)[A][B]` has stored them there all along). Without it a deref base
  answered False, the comma chain fell through to the jagged/dynamic sugar, and
  `qg^[i, j]` over `^array[0..1, 0..2]` indexed the FLAT extent as if it were
  one dimension: `0 1 2 1 2 10` where FPC prints `0 1 2 10 11 12`. Silent, exit
  0, and reading three elements past the row it was asked for.
  bug-p-a-pointer-to-a-multidim-array-indexes-and-measures-the-flat-extent }
{ ANY RANK, ONE INCLUDED. NodeArrNDInfo below is this function plus a `>= 2`
  refusal, so there is ONE switch over the four spellings and two contracts
  named after what each answers -- rather than a reader that says False to a
  rank-1 array and forces every caller wanting one to keep its own
  AN_IDENT/AN_FIELD pair beside the call, which is the duplication this whole
  family exists to delete.

  THE SIBLING TICKET'S FIX SKETCH WAS A NO-OP AND THAT IS THE MEASURED PART.
  It said to drop the `>= 2` tests to `>= 1`. SymArrNDims and UFldArrNDims are
  **0** for a rank-1 array, not 1 -- read off every writer: ParseVarDecl sets
  VDIsArrND only when VDNdCnt <> 1 and SymArrNDims is otherwise left at the 0
  AllocArray stamps, and the field side writes UFldArrNDims only `if fNDims >= 2`
  (RecFieldArrLo's own comment says so in as many words: "UFldArrNDims stays
  0/1 so nothing that dispatches on the N-D shape changes"). So `>= 1` is False
  on exactly the arrays the change was meant to admit, and the whole edit does
  nothing.

  A RANK-1 ARRAY HAS NO DIMENSION ROW; ITS DIM 0 IS SYNTHESISED HERE, from the
  columns that actually hold it -- Syms[].ConstVal and .ArrLen for an
  identifier, UFldArrDimLo and UFldArrLen for a record field. The field low
  bound is in dim 0 of the N-D table even for 1-D fields, which is not an
  accident: it was put there by
  bug-p-record-field-array-with-a-non-zero-low-bound-writes-out-of-bounds,
  whose symptom was `r.c[i]` on `array[1..3]` writing one element past its
  extent into the next field.
  refactor-p-nodearrndinfo-answers-nothing-for-a-rank-1-array }
function NodeArrShape(node: Integer): Boolean;
var baseRec, fIdx, sym, d, base: Integer; fname: AnsiString;
begin
  Result := False;
  { Widened past the plain-identifier base 2026-09-01: the arm below read the
    pointer SYMBOL and a field / call result / array element / nested deref has
    none, so `r.q^[i, j]` over a `^array[0..1, 0..1]` answered False here and
    fell through to the jagged comma sugar -- element [0,0] right, every other
    element written at the flat offset. DerefPtrArrayNDInfo asks the symbol
    first and the pointee's ArrType row second, so the identifier spelling
    takes byte-for-byte the path it did.
    bug-a-p-caret-index-is-only-correct-when-the-pointer-is-a-plain-identifier }
  if DerefPtrArrayShape(node) then
    Result := True
  { THE ND CONDITION IS THE FIRST DISJUNCT AND IS UNCHANGED, deliberately. The
    rank-1 admission is an OR beside it, never an extra AND over it: a widening
    written as a stricter conjunction is a NARROWING wearing a widening's
    commit message, and the ND contract's callers would have paid for it
    silently. }
  else if (ASTKind[node] = AN_IDENT) and (ASTIVal[node] >= 0) and
          ((SymArrNDims[ASTIVal[node]] >= 2) or
           (Syms[ASTIVal[node]].IsArray and (SymDynDepth[ASTIVal[node]] = 0) and
            (Syms[ASTIVal[node]].ArrLen > 0))) then
  begin
    sym := ASTIVal[node];
    base := sym * MAX_ARR_DIMS;
    if SymArrNDims[sym] >= 2 then
    begin
      NDInfoNDims := SymArrNDims[sym];
      for d := 0 to NDInfoNDims - 1 do
      begin NDInfoLo[d] := SymArrDimLo[base + d]; NDInfoSpan[d] := SymArrDimSpan[base + d]; end;
    end
    else
    begin
      { rank 1, synthesised. ArrLen is the extent and ConstVal is the low
        bound -- the same pair the Low/High folds read for a whole 1-D static
        array, so this arm reports what those already agree on rather than a
        new rule. A DYNAMIC array is excluded above: it has no compile-time
        extent, which is the same refusal the deref half makes. }
      NDInfoNDims := 1;
      NDInfoLo[0] := Syms[sym].ConstVal;
      NDInfoSpan[0] := Syms[sym].ArrLen;
    end;
    { The element, where the symbol is already in hand. Every caller that
      needed it used to re-open the spelling question one line after this
      function answered it -- see the NDInfoElem* declarations for the three C
      bugs that were all a missing FIELD half of that second switch. }
    NDInfoElemTk := Ord(Syms[sym].ElemType);
    NDInfoElemRec := Syms[sym].ElemRecName;
    NDInfoElemSize := TypeStorageSize(Syms[sym].ElemType, Syms[sym].ElemRecName);
    Result := True;
  end
  { `d[i]` of a dynamic array of multi-dimensional rows: the row's own type }
  else if (ASTKind[node] = AN_INDEX) and (ASTLeft[node] >= 0) and
          (ASTKind[ASTLeft[node]] = AN_IDENT) and (ASTIVal[ASTLeft[node]] >= 0) and
          (SymDynElemRowAi[ASTIVal[ASTLeft[node]]] > 0) then
  begin
    sym := ASTIVal[ASTLeft[node]];
    base := SymDynElemRowAi[sym] - 1;
    NDInfoNDims := ArrTypeNDims[base];
    for d := 0 to NDInfoNDims - 1 do
    begin
      NDInfoLo[d] := ArrTypeDimLo[base * MAX_ARR_DIMS + d];
      NDInfoSpan[d] := ArrTypeDimSpan[base * MAX_ARR_DIMS + d];
    end;
    NDInfoElemTk := Ord(Syms[sym].ElemType);
    NDInfoElemRec := Syms[sym].ElemRecName;
    NDInfoElemSize := TypeStorageSize(Syms[sym].ElemType, Syms[sym].ElemRecName);
    Result := True;
  end
  else if ASTKind[node] = AN_FIELD then
  begin
    baseRec := ResolveNodeRec(ASTLeft[node]);
    if baseRec >= REC_UCLASS_BASE then
    begin
      fname := GetASTIdentName(node);
      fIdx := FindUField(baseRec - REC_UCLASS_BASE, fname);
      if (fIdx >= 0) and
         ((UFldArrNDims[fIdx] >= 2) or
          (UFldIsArray[fIdx] and (UFldDynDepth[fIdx] = 0) and (UFldArrLen[fIdx] > 0))) then
      begin
        base := fIdx * MAX_ARR_DIMS;
        if UFldArrNDims[fIdx] >= 2 then
        begin
          NDInfoNDims := UFldArrNDims[fIdx];
          for d := 0 to NDInfoNDims - 1 do
          begin NDInfoLo[d] := UFldArrDimLo[base + d]; NDInfoSpan[d] := UFldArrDimSpan[base + d]; end;
        end
        else
        begin
          { rank 1, synthesised -- see the header. UFldArrLen is the extent and
            UFldArrDimLo[fi*MAX] holds the low bound even for a 1-D field,
            which RecFieldArrLo already reads from exactly there. }
          NDInfoNDims := 1;
          NDInfoLo[0] := UFldArrDimLo[base];
          NDInfoSpan[0] := UFldArrLen[fIdx];
        end;
        { ...and the FIELD half, which is the one that was missing at every
          caller's own second switch. Asked through RecFieldType/RecFieldRecId,
          the same pair the field spelling is asked everywhere else. }
        NDInfoElemTk := Ord(RecFieldType(baseRec, fname));
        NDInfoElemRec := RecFieldRecId(baseRec, fname);
        NDInfoElemSize := TypeStorageSize(RecFieldType(baseRec, fname),
                                          RecFieldRecId(baseRec, fname));
        Result := True;
      end;
    end;
  end;
end;

{ MULTI-DIM ONLY -- what every existing caller of this name means, unchanged.
  It is NodeArrShape plus a refusal, so the four-spelling switch is written
  once. The refusal CLEARS NDInfoNDims: a rank-1 shape left in the globals
  under a False return would be a plausible answer sitting where a stale one
  used to sit, and this family's failure mode is always a plausible wrong
  stride rather than a crash. }
function NodeArrNDInfo(node: Integer): Boolean;
begin
  Result := NodeArrShape(node);
  if Result and (NDInfoNDims < 2) then
  begin
    NDInfoNDims := 0;
    Result := False;
  end;
end;

{ FIXED -- bug-p-a-nested-n-d-subscript-clobbers-the-outer-subscripts-global-parse-state.
  THIS BLOCK IS RATIONALE FOR THE FUNCTION BELOW, NOT A LIVE DEFECT REPORT, and
  it says so first because it did not: a peer read the present tense, took the
  repro shapes for current behaviour, and sent them back to me as a fresh
  finding. Four paragraphs of "is" with the slug on the last line is a comment
  that reads as an open bug to everyone who does not reach the end.

  WHAT IT WAS. NDInfo* and NDIdxNode[] are global, and every N-D subscript loop
  HELD them across a ParseExpr that can re-enter NodeArrNDInfo. A nested N-D
  subscript in any index position -- `z3[1, 2, z2[1,1]]` -- refilled
  NDInfoNDims/Lo/Span for the INNER array and overwrote NDIdxNode[0..] with the
  inner array's index nodes. Two faces, and only one of them was loud:

    a[0, b[0], 0]        rank 3, b rank 1 -> `too many subscripts for array`,
                         because the count check compares this array's index
                         count against the inner array's rank. Refused, visible.
    z3[1, 2, z2[1,1]]    both N-D -> compiles, and yields z3[1,1,2]. The outer's
                         saved index nodes were replaced by the inner's, so the
                         emitted address is a DIFFERENT ELEMENT of the right
                         array. Measured 112 against fpc's 122; predicted
                         exactly by the inner indices (z2[0,2] gives 22,
                         z2[2,0] gives 202). No diagnostic.

  A nested subscript of rank 1 clobbers nothing -- NodeArrNDInfo refuses and
  clears -- so a probe built from a 1-D inner array measures the address path
  as CLEAN and is correct about a case this bug cannot reach.

  So each loop keeps its own LOCAL rank and its own LOCAL index nodes, and
  re-primes the globals here immediately before BuildFlatNDIndex /
  BuildPartialNDIndex read them. Locals, not one global save slot, because the
  nesting has no depth limit: `z3[1, 2, z2[a[1,1], 0]]` is two levels.
  bug-p-a-nested-n-d-subscript-clobbers-the-outer-subscripts-global-parse-state }
procedure NDRePrime(base: Integer);
var reprimed: Boolean;
begin
  reprimed := NodeArrNDInfo(base);
end;
{ A PARTIAL fixed N-D subscript -- `pa[0]` on `array[0..2] of TG`, `r2.rows[0]`,
  `p^[0]` -- names a whole SUB-ARRAY. Answer True and describe it as a 1-D
  array: how many elements it holds, and of what.

  This is the reader ASTNDRowSubs exists for. The AN_INDEX node's own ASTTk
  holds the ELEMENT's kind (there is nowhere else on an index node to put it),
  so every consumer that dispatches on the tag reads `pa[0]` as one Int64 --
  the same lie AN_DEREF tells for `p^` over a pointer-to-array, one node kind
  out, and the reason IsNodeArray needed its DerefPtrArrayInfo arm.

  Shape re-derived from the BASE through NodeArrNDInfo rather than copied onto
  the index node at parse time: the base is one field away and the array's own
  dim columns are the single source. Only dims 1..n-1 are read here because
  only one leading subscript can be spelled today; when a k-subscript partial
  index is accepted (the 3-D `b[0][0]` arm of the same ticket), the row is dims
  k..n-1 and the count is the product over that range -- k is what
  ASTNDRowSubs stores so that generalisation is a loop bound, not a new column.
  bug-a-2d-array-row-as-a-const-array-param-still-segfaults }
function NodePlaneShape(node: Integer; var elemDyn: Integer): Boolean;
{ NodeArrShape, and also for a plane or row `c[1]` and a function's array; the
  elements' dynamic depth in elemDyn
  bug-p-a-plane-of-string-rows-is-refused-for-an-open-array }
var k, d, ai: Integer;
begin
  Result := False;
  elemDyn := 0;
  if node < 0 then Exit;
  if ASTNodeIsCall(node) then
  begin
    if (ASTIVal[node] < 0) or (ASTIVal[node] >= ProcCount) then Exit;
    if (ProcRetFixedArrBytes[ASTIVal[node]] <= 0) or ProcRetIsDynArray[ASTIVal[node]] then Exit;
    ai := ProcRetArrAi[ASTIVal[node]];
    if ai < 0 then Exit;
    if ArrTypeIsDyn[ai] then Exit;
    if ArrTypeNDims[ai] >= 2 then
    begin
      NDInfoNDims := ArrTypeNDims[ai];
      for d := 0 to NDInfoNDims - 1 do
      begin NDInfoLo[d] := ArrTypeDimLo[ai * MAX_ARR_DIMS + d]; NDInfoSpan[d] := ArrTypeDimSpan[ai * MAX_ARR_DIMS + d]; end;
    end
    else
    begin
      NDInfoNDims := 1;
      NDInfoLo[0] := ArrTypeLo[ai]; NDInfoSpan[0] := ArrTypeHi[ai] - ArrTypeLo[ai] + 1;
    end;
    NDInfoElemTk := ArrTypeElemTk[ai];
    NDInfoElemRec := ArrTypeElemRec[ai];
    elemDyn := ArrTypeElemDynDepth[ai];
    Result := True;
    Exit;
  end;
  if ASTKind[node] = AN_INDEX then
  begin
    k := ASTNDRowSubs[node];
    if k > 0 then
    begin
      ai := ASTLeft[node];
      if (ai < 0) or not (ASTKind[ai] in [AN_IDENT, AN_FIELD, AN_DEREF]) then Exit;
      if not NodeArrShape(ai) then Exit;
      if k >= NDInfoNDims then Exit;
      NDInfoNDims := NDInfoNDims - k;
      for d := 0 to NDInfoNDims - 1 do
      begin NDInfoLo[d] := NDInfoLo[d + k]; NDInfoSpan[d] := NDInfoSpan[d + k]; end;
      elemDyn := NodeArrElemDynDepth(ai);
      Result := True;
      Exit;
    end;
  end;
  if not (ASTKind[node] in [AN_IDENT, AN_FIELD, AN_DEREF, AN_INDEX]) then Exit;
  Result := NodeArrShape(node);
  if Result then elemDyn := NodeArrElemDynDepth(node);
end;

function NDRowSourceInfo(node: Integer; var rowCount: Integer;
                         var rowElemTk: TTypeKind; var rowElemRec: Integer): Boolean;
var nrBase, d: Integer;
begin
  Result := False;
  rowCount := 0; rowElemTk := tyUnknown; rowElemRec := REC_NONE;
  if node < 0 then Exit;
  if ASTKind[node] <> AN_INDEX then Exit;
  if ASTNDRowSubs[node] <= 0 then Exit;
  nrBase := ASTLeft[node];
  if nrBase < 0 then Exit;
  if not NodeArrNDInfo(nrBase) then Exit;
  if ASTNDRowSubs[node] >= NDInfoNDims then Exit;
  rowCount := 1;
  for d := ASTNDRowSubs[node] to NDInfoNDims - 1 do rowCount := rowCount * NDInfoSpan[d];
  if rowCount <= 0 then begin rowCount := 0; Exit; end;
  { THE SECOND SWITCH IS GONE. This used to re-open the ident / field / deref
    spelling question one line after NodeArrNDInfo had answered it -- the same
    duplication Track C's CNodeArrayShape was made of, and the same one whose
    missing FIELD half was three shipped C bugs. NodeArrNDInfo now publishes
    the element beside the spans, filled in whichever of its four arms
    matched, so the answer comes from the arm that actually resolved the array
    rather than from a second guess about the node's shape.
    THE TEST IS ON tyUnknown AND NOT ON THE NODE KIND, which is the point: a
    node shape this function has never heard of cannot reach here at all --
    NodeArrNDInfo returned True, so one of its arms matched -- and a future
    arm that resolves an array without being able to name its element says so
    in the column instead of falling into an `else` nobody updated.
    refactor-p-nodearrndinfo-yields-spans-but-not-the-element }
  if NDInfoElemTk = Ord(tyUnknown) then begin rowCount := 0; Exit; end;
  rowElemTk := IntToTypeKind(NDInfoElemTk);
  rowElemRec := NDInfoElemRec;
  Result := True;
end;


{ Bytes one ELEMENT of the array `base` names takes (a variable or a field; a
  frozen string by its declared capacity, a dynamic element as a handle), 0 when
  `base` is neither. }
function ArrayElemByteSize(base: Integer): Integer;
var tk: TTypeKind; rec, cap, br: Integer; fname: AnsiString;
begin
  Result := 0;
  if base < 0 then Exit;
  if (ASTKind[base] = AN_IDENT) and (ASTIVal[base] >= 0) and Syms[ASTIVal[base]].IsArray then
  begin
    if SymElemDynDepth[ASTIVal[base]] > 0 then begin Result := TARGET_PTR_SIZE; Exit; end;
    tk := Syms[ASTIVal[base]].ElemType;
    rec := Syms[ASTIVal[base]].ElemRecName;
    cap := SymStrCap[ASTIVal[base]];
  end
  else if ASTKind[base] = AN_FIELD then
  begin
    br := ResolveNodeRec(ASTLeft[base]);
    fname := GetASTIdentName(base);
    if not RecFieldIsArray(br, fname) then Exit;
    if RecFieldElemDynDepth(br, fname) > 0 then begin Result := TARGET_PTR_SIZE; Exit; end;
    tk := RecFieldType(br, fname);
    rec := RecFieldRecId(br, fname);
    cap := RecFieldStrCap(br, fname);
  end
  else if ASTKind[base] = AN_DEREF then
  begin
    { `sizeof(p^[1])` }
    br := DerefPtrElemArrAi(base);
    if br < 0 then Exit;
    if ArrTypeIsDyn[br] then Exit;
    if ArrTypeElemDynDepth[br] > 0 then begin Result := TARGET_PTR_SIZE; Exit; end;
    tk := IntToTypeKind(ArrTypeElemTk[br]);
    rec := ArrTypeElemRec[br];
    cap := ArrTypeElemStrCap[br];
  end
  else Exit;
  if TypeIsFrozenString(tk) then Result := SizeOfSlot(tk, cap)
  else Result := TypeStorageSize(tk, rec);
end;

{ Bytes of the array value an expression node names, 0 when it names none (or
  one of a shape not known here): what SizeOf answers for `d[1]`, `h[0][1]`,
  `r.n[3]`. The node's own kind is its element's, so the caller cannot tell. }
function NodeArrayByteSize(node: Integer): Integer;
var cnt, rec, d, sym: Integer; tk: TTypeKind;
begin
  Result := 0;
  if node < 0 then Exit;
  if (ASTKind[node] = AN_DEREF) and ((not PasSourceNow) or (DerefPtrArrayDynDepth(node) = 0)) then Exit;
  if NodeDynDepth(node) > 0 then begin Result := TARGET_PTR_SIZE; Exit; end;
  if ASTKind[node] = AN_INDEX then
  begin
    if ASTLeft[node] < 0 then Exit;
    if ASTKind[ASTLeft[node]] = AN_IDENT then
    begin
      sym := ASTIVal[ASTLeft[node]];
      if (sym >= 0) and (SymDynElemRowLen[sym] > 0) then
      begin
        Result := SymDynElemRowLen[sym] * ArrayElemByteSize(ASTLeft[node]);
        Exit;
      end;
    end;
    if NDRowSourceInfo(node, cnt, tk, rec) then
    begin
      Result := ArrayElemByteSize(ASTLeft[node]);
      if Result = 0 then Result := TypeStorageSize(tk, rec);
      Result := Result * cnt;
    end;
  end
  else if (ASTKind[node] = AN_FIELD) and NodeArrShape(node) then
  begin
    Result := ArrayElemByteSize(node);
    for d := 0 to NDInfoNDims - 1 do Result := Result * NDInfoSpan[d];
  end;
end;

function CastTargetBytes(node: Integer): Integer;
{ The bytes of the variable a cast is written through: a whole array or record
  has its own size, not that of its element or of a slot.
  bug-p-a-cast-of-an-array-or-record-as-a-destination-is-refused }
var d: Integer;
begin
  Result := TypeSlotSize(IntToTypeKind(ASTTk[node]));
  if not PasSourceNow then Exit;
  if NodeDynDepth(node) > 0 then begin Result := TARGET_PTR_SIZE; Exit; end;
  d := NodeArrayByteSize(node);
  if d > 0 then begin Result := d; Exit; end;
  if (ASTKind[node] = AN_IDENT) and ASTNodeIsWholeArray(node) and NodeArrShape(node) then
  begin
    Result := ArrayElemByteSize(node);
    for d := 0 to NDInfoNDims - 1 do Result := Result * NDInfoSpan[d];
  end
  else if IntToTypeKind(ASTTk[node]) = tyRecord then
    Result := RecSize(ResolveNodeRec(node));
end;

function ArrayBitsNode(n: Integer; castTk: TTypeKind): Integer;
{ `Int64(b)` over `b: array[0..7] of Byte` reads the array's bytes as that type;
  the array's address came out.
  bug-p-a-cast-of-an-array-to-a-number-gives-its-address }
var a, sz: Integer;
begin
  Result := n;
  if not PasSourceNow then Exit;
  if (n < 0) or not (ASTKind[n] in [AN_IDENT, AN_FIELD, AN_INDEX, AN_DEREF]) then Exit;
  if NodeDynDepth(n) > 0 then Exit;
  if (ASTKind[n] = AN_IDENT) and (ASTIVal[n] >= 0) then
    if not Syms[ASTIVal[n]].IsArray or (Syms[ASTIVal[n]].ArrLen <= 0) then Exit;
  if ASTKind[n] = AN_DEREF then
  begin
    if not IsNodeArray(n) then Exit;
    sz := TypeStorageSize(castTk, REC_NONE);   { its extent is not at hand }
  end
  else if ASTKind[n] = AN_IDENT then sz := CastTargetBytes(n)
  else sz := NodeArrayByteSize(n);
  if sz <= 0 then Exit;
  if sz <> TypeStorageSize(castTk, REC_NONE) then
    Error('an array of ' + AIntToStr(sz) + ' bytes cannot be cast to a type of ' +
          AIntToStr(TypeStorageSize(castTk, REC_NONE)));
  a := AllocNode(AN_ADDR);
  ASTLeft[a] := n;
  ASTTk[a] := Ord(tyPointer);
  Result := AllocNode(AN_DEREF);
  ASTLeft[Result] := a;
  ASTTk[Result] := Ord(castTk);
  ASTSLen[Result] := Ord(castTk);
end;

{ The BOUNDS of the dimension a PARTIAL N-D subscript has not consumed --
  `Low(m[5])`, `High(m[5])` and `Length(m[5])` over
  `array[5..9, 2..3, 7..10] of LongInt`, where fpc 3.2.2 answers 2, 3 and 2 and
  pxx answered 5, -1 and 0 at every depth.

  A SIBLING OF NDRowSourceInfo ABOVE, NOT A WIDENING OF IT, and the difference
  is the whole reason this exists. That one answers "how many elements does the
  sub-array HOLD" -- the flat product over dims k..n-1 -- which is exactly what
  a const-array parameter needs and exactly what `Length` must not be told:
  `Length(m[5])` on the 3-D array above is 2, the span of dim 1 alone, not 8.
  One column, two questions, and a reader that answered the wrong one would be
  right on every 2-D array and wrong on every deeper one.

  Nothing new is recorded to make this work. `ASTNDRowSubs[node]` already holds
  k (BuildPartialNDIndex stamps it with the arithmetic, one routine for both,
  because they are one fact stated twice) and NodeArrNDInfo already holds the
  dimension rows. They had simply never been asked TOGETHER -- the bounds
  intrinsics guard their whole-array arms on
  `(ASTKind[valNode] = AN_IDENT) and (ASTIVal[valNode] = idx)`, so a subscripted
  operand fell past every arm to the runtime Length tail, which reads a
  [data-8] header a static array has none of.

  `k >= NDInfoNDims` is a REFUSAL and not a bug: every dimension consumed means
  the operand is an ELEMENT, and Low/High/Length of an element is a question
  about the element's own type, which the arms further down already answer.
  bug-p-low-and-high-of-a-nested-static-array-row-answer-the-outer-arrays-bounds }
function NDRowDimBounds(node: Integer; var rowLo, rowSpan: Integer): Boolean;
var k: Integer;
begin
  Result := False;
  rowLo := 0;
  rowSpan := 0;
  if node < 0 then Exit;
  { a call whose result is a fixed array: the type's own bounds
    bug-p-length-of-a-fixed-array-result-is-garbage }
  if NodeIsFixedArrayCallResult(node) then
  begin
    k := ProcRetArrAi[Integer(ASTIVal[node])];
    if ArrTypeNDims[k] >= 2 then
    begin
      rowLo := ArrTypeDimLo[k * MAX_ARR_DIMS];
      rowSpan := ArrTypeDimSpan[k * MAX_ARR_DIMS];
    end
    else
    begin
      rowLo := ArrTypeLo[k];
      rowSpan := ArrTypeHi[k] - ArrTypeLo[k] + 1;
    end;
    Result := rowSpan > 0;
    Exit;
  end;
  { `F[1]`, a row of a call's result: (tmp := F, tmp[1])
    bug-p-high-of-a-row-of-a-two-dimensional-function-result }
  if (ASTKind[node] = AN_COMMA) and (ASTRight[node] >= 0) then
    if (ASTKind[ASTRight[node]] = AN_INDEX) and (ASTNDRowSubs[ASTRight[node]] > 0) then node := ASTRight[node];
  if ASTKind[node] <> AN_INDEX then Exit;
  k := ASTNDRowSubs[node];
  if k <= 0 then Exit;
  if ASTLeft[node] < 0 then Exit;
  if not NodeArrNDInfo(ASTLeft[node]) then Exit;
  if k >= NDInfoNDims then Exit;
  rowLo := NDInfoLo[k];
  rowSpan := NDInfoSpan[k];
  Result := rowSpan > 0;
end;


{ ---- The ONE read-or-write decision for a property access ------------------
  A property access chooses its READ or its WRITE accessor by looking for `:=`,
  and for an INDEXED property that `:=` sits after the whole subscript group,
  not after the name. Seven sites in pasparser_lval.inc make that choice --
  bare name in a method, `Self.P`, `c.P`, `TCls.P`, with-scope, the selector
  walker, the default property -- and the three-line balanced scan had been
  copy-pasted to four of them. Nothing at any site said which kind it was, and
  the difference was invisible until an indexed property reached one of the
  other three: measured 2026-09-05, ONE declaration
  (`property A[i: LongInt]: LongInt read FR write FW`, distinct backing fields)
  gave THREE answers across four receiver spellings -- `c.A[2]` and `Self.A[1]`
  stored through FW, a bare `A[1]` was refused outright, and
  `with c do A[3] := 9` stored through **FR**, silently, with the read-back
  agreeing because the read went to the same wrong place.

  `afterNameTok` is the index in Tokens[] of the first token AFTER the property
  name, because the callers do not agree on whether the name is consumed: the
  arms reached from ParseLValueAST's entry have it consumed already (CurTok is
  the `[` or the `:=`, so pass `TokPos - 1`), while the selector walker still
  has CurTok on the name (pass `TokPos`). That disagreement is exactly why two
  of the copied scans started at TokPos and two at TokPos - 1, and why the
  parameter is spelled out rather than derived here.

  The bracket test is on the TOKEN and not on UPropIsIndexed: a FIELD-backed
  property whose field is an array carries a subscript group too, and pxx
  accepts that spelling (FPC does not, so there is no oracle for it -- but
  answering differently in four places is an internal inconsistency, which is a
  defect under any policy). One group only, deliberately: `P[i][j] := v`
  indexes the property's RESULT, which is not a write to the property, and all
  four proven copies stopped at the first group. }
function PropAccessIsWrite(afterNameTok: Integer): Boolean;
var i, w: Integer;
begin
  Result := False;
  if afterNameTok >= TokCount then Exit;
  if Tokens[afterNameTok].Kind = tkAssign then
  begin
    Result := True;
    Exit;
  end;
  if Tokens[afterNameTok].Kind <> tkLBrack then Exit;
  i := afterNameTok; w := 0;
  while i < TokCount do
  begin
    if Tokens[i].Kind = tkLBrack then Inc(w)
    else if Tokens[i].Kind = tkRBrack then
    begin
      Dec(w);
      if w = 0 then begin Inc(i); Break; end;
    end;
    Inc(i);
  end;
  Result := (i < TokCount) and (Tokens[i].Kind = tkAssign);
end;

function PropIsWritten(pri, p: Integer): Boolean;
{ PropAccessIsWrite for property pri, whose name ends in front of token p.
  `Dict[2] := x` reads a Dict that takes no index and writes its default
  property or its element.
  bug-p-a-default-property-write-through-a-bare-read-only-property-is-refused }
begin
  PropIsWritten := PropAccessIsWrite(p) and
                   (UPropIsIndexed[pri] or (Tokens[p].Kind <> tkLBrack));
end;

{ Parse an indexed-property subscript `[e1 {, e2}]` (bracket not yet consumed)
  into a chain of AN_ARG nodes. head = first arg, tail = last (so a setter's value
  arg can be spliced after). Supports multi-index `obj.Cells[a, b]` / `obj[a, b]`. }
{ The `index N` constant of a property, as the accessor's first argument. Does nothing for a
  property without one, so it is safe to call unconditionally beside ParsePropIndexArgs. }
procedure PropIndexConstArg(pri: Integer; var head, tail: Integer);
var n: Integer;
begin
  if (pri < 0) or (not UPropHasIndex[pri]) then Exit;
  n := AllocNode(AN_INT_LIT);
  ASTIVal[n] := UPropIndexVal[pri];
  ASTTk[n] := Ord(tyInteger);
  head := AllocNode(AN_ARG);
  ASTLeft[head] := n;
  tail := head;
end;

{ ParseArgExpr, not ParseExpr: an index is an expression in the frontend's
  OWN grammar, and under NilPy ParseExpr is Pascal's chain, which has no
  value-returning `or`/`and` and no conditional expression. `d[unit or "s"]`
  was "expected ']' before 'or'" while `k = unit or "s"` one line earlier
  compiled -- the call-argument door had the hook and this one did not
  (bug-n-a-subscript-accepts-a-narrower-expression-grammar-than-the-one-
  outside-it). Without NilPy the hook IS ParseExpr. }
procedure ParsePropIndexArgs(var head, tail: Integer);
var n: Integer;
begin
  Expect(tkLBrack, '[');
  ParseArgExpr;
  { `d[a, b]` in Python is one key, a tuple }
  if isNilPy and (CurTok.Kind = tkComma) then CurASTNode := PyMakeTupleFrom(CurASTNode);
  head := AllocNode(AN_ARG); ASTLeft[head] := CurASTNode; tail := head;
  while CurTok.Kind = tkComma do
  begin
    Next;
    ParseArgExpr;
    n := AllocNode(AN_ARG); ASTLeft[n] := CurASTNode;
    ASTRight[tail] := n; tail := n;
  end;
  Expect(tkRBrack, ']');
end;

{ ---- One place that knows how a property ACCESSOR is dispatched ------------
  Eleven sites built this by hand -- every default-property arm, both
  Self-relative arms, the qualified `o.Prop`, the grouped `(expr).Prop` in
  pasparser_expr.inc -- and all eleven spelled the SAME two-way choice:
  AN_VIRTUAL_CALL when the accessor has a vtable slot, AN_CALL when it does
  not. The choice is THREE-way. An interface receiver dispatches through the
  IMT (AN_INTF_CALL), takes Self from the interface value itself -- which IS the
  instance pointer (FPC's ABI), not the second word of a fat pair -- instead of
  argument 0,
  and carries its slot in ASTSOffset rather than ASTRight. None of the eleven
  copies knew that, so a property declared in an interface read a class VMT off
  an interface value -- the ordinary method call `i.M(...)` had the arm (see the
  AN_INTF_CALL site in ParseClassRecordSelectors) and the property path, being
  a separate copy, did not.

  recvNode = the receiver (instance or interface value). firstArg = the head of
  the caller's already-built AN_ARG chain of REAL arguments -- index args, then
  a setter's value -- or -1. Self is deliberately NOT in that chain: where Self
  goes is exactly the difference between the three shapes, and is this
  function's job rather than each caller's. }
function MakeAccessorCall(mci, mmi, mpi, recvNode, firstArg: Integer): Integer;
var callN, selfArg: Integer;
begin
  if (mci >= 0) and UClsIsInterface[mci] then
  begin
    callN := AllocNode(AN_INTF_CALL);
    ASTRight[callN] := recvNode;              { the interface value }
    ASTSOffset[callN] := UMthVirSlot[mmi];    { IMT slot }
    ASTLeft[callN] := firstArg;               { args, with NO Self at the head }
  end
  else if ProcNoSelf[mpi] then
  begin
    { A `static` accessor has no Self, whatever the receiver was spelled
      through: `R.P := 3` over `class procedure SetCV(const v: Integer);
      static` handed it R as v on riscv32 (i386/aarch64/arm32 refused the
      arity; x86-64 ignored the extra register). GenMakeStaticMethodCall's
      rule. bug-p-a-static-class-property-setter-is-passed-the-metaclass }
    callN := AllocNode(AN_CALL);
    ASTLeft[callN] := firstArg;
  end
  else
  begin
    if (UMthVirSlot[mmi] >= 0) and (recvNode <> InhSelfNode) then
    begin
      callN := AllocNode(AN_VIRTUAL_CALL);
      ASTRight[callN] := UMthVirSlot[mmi];
    end
    else
      callN := AllocNode(AN_CALL);
    selfArg := AllocNode(AN_ARG);
    ASTLeft[selfArg] := recvNode;
    ASTRight[selfArg] := firstArg;
    ASTLeft[callN] := selfArg;                { args, Self first }
  end;
  ASTIVal[callN] := mpi;
  ASTTk[callN] := Ord(Procs[mpi].RetType);
  Result := callN;
end;

{ A SETTER's argument chain: the index args (if any) followed by the value,
  spliced onto the tail that ParsePropIndexArgs / PropIndexConstArg reported.
  Returns the head, for MakeAccessorCall's firstArg. Five of the eleven sites
  spelled this same if/else out. }
function AccessorArgChain(margIdx, mlastArg, valueNode: Integer): Integer;
var vArg: Integer;
begin
  vArg := AllocNode(AN_ARG);
  ASTLeft[vArg] := valueNode;
  if margIdx >= 0 then
  begin
    ASTRight[mlastArg] := vArg;
    Result := margIdx;
  end
  else
    Result := vArg;
end;

{ Append AN_INT_LIT default-value args for method params fromIdx..ParamCount-1
  (a call that omitted trailing defaulted args — mirrors the ctor fill at the
  TFoo.Create arity check). Errors if a remaining param has no default. The
  caller links head into the call node when lastArg starts at -1. }
{ The AST node for parameter k's declared default value. Errors when k has no
  default. Shared by the trailing-arg fill below and the Nil Python
  keyword-argument bind, which needs the same node for a HOLE in the middle. }
function DefaultArgValueNode(mpi, k: Integer): Integer;
var exprNode: Integer;
begin
  { `super().__init__(a)` into a dataclass: its fields' defaults }
  if PyDcParamDefault(mpi, k, exprNode) then begin Result := exprNode; Exit; end;
  if (k >= MAX_PROC_PARAMS) or (not ProcParamHasDefault[mpi * MAX_PROC_PARAMS + k]) then
    Error('not enough arguments to ' + Procs[mpi].Name +
          ' (parameter ' + Procs[mpi].Params[k].Name + ' has no default)');
  { A NON-CONSTANT NilPy default (`b=[]`, `b={}`, `b=w`) was evaluated ONCE into
    a hidden global at the def statement, because that is when Python evaluates
    it — and it is what makes the shared-mutable-default idiom accumulate. The
    omitted argument therefore READS that global; it does not rebuild a value,
    which would give a fresh container per call and diverge on the accumulator
    idiom (bug-nilpy-non-constant-parameter-defaults-silently-become-none). }
  PyDefaultSymFix(mpi * MAX_PROC_PARAMS + k);
  if ProcParamDefaultSym[mpi * MAX_PROC_PARAMS + k] >= 0 then
    exprNode := PyMakeIdent(ProcParamDefaultSym[mpi * MAX_PROC_PARAMS + k])
  else if ProcParamDefaultIsStr[mpi * MAX_PROC_PARAMS + k] then
  begin
    exprNode := AllocNode(AN_STR_LIT);
    ASTSOffset[exprNode] := ProcParamDefaultSOff[mpi * MAX_PROC_PARAMS + k];
    ASTSLen[exprNode] := ProcParamDefaultSLen[mpi * MAX_PROC_PARAMS + k];
    { Tag the literal with the PARAMETER's own string kind. tyString is the
      FROZEN inline-length kind; a parameter declared tyAnsiString is the
      managed refcounted one, and a frozen literal handed to it arrived as the
      EMPTY string. That is why a @dataclass `s: str = "t"` silently defaulted
      to '' while the int/float/bool defaults beside it were all correct —
      which is exactly what made the class look like defaults work.
      bug-nilpy-dataclass-str-field-default-is-dropped }
    { UNDECIDED, and MEASURED REACHABLE 2026-09-06: `const a: TLA = nil` on a
      named dynamic array is accepted by pxx AND by fpc 3.2.2 (both print
      len=0), so every ParamStoredKind read in this default-value block can be
      handed an array row whose kind is its ELEMENT's. Today that lands on the
      INT_LIT arm below and tags a 0 with tyInteger, which happens to be right
      because a dyn array is a pointer. Right by luck, not by rule. }
    if ParamStoredKind(mpi, k) = tyAnsiString then
      ASTTk[exprNode] := Ord(tyAnsiString)
    else
      ASTTk[exprNode] := Ord(tyString);
  end
  else if ProcParamDefaultIsFloat[mpi * MAX_PROC_PARAMS + k] then
  begin
    { the stored ordinal IS the double's IEEE bits — see PyParamDefaultAt }
    exprNode := AllocNode(AN_FLOAT_LIT);
    ASTIVal[exprNode] := ProcParamDefaultVal[mpi * MAX_PROC_PARAMS + k];
    ASTTk[exprNode] := Ord(tyDouble);
  end
  else if ProcParamDefaultIsSet[mpi * MAX_PROC_PARAMS + k] then
  begin
    { a SET default: the value is the Data[] offset of the mask baked at the
      declaration, so the call site just references it }
    exprNode := AllocNode(AN_SET_CONST_REF);
    ASTIVal[exprNode] := ProcParamDefaultVal[mpi * MAX_PROC_PARAMS + k];
    ASTTk[exprNode] := Ord(tySet);
  end
  else if isNilPy and (ParamStoredKind(mpi, k) = tyVariant) and
          (ProcParamDefaultIsNone[mpi * MAX_PROC_PARAMS + k] or
           ((ProcUnitIdx[mpi] >= 0) and
            (not UnitIsPyModule(ProcUnitIdx[mpi])) and
            { ...but only the ZERO default is that sentinel (149 of 151
              Variant defaults in lib/ and builtin/). A non-zero one, zlib's
              `value: Variant = 1`, is a real value: it is boxed below like a
              NilPy def's, so the callee sees the 1 that Pascal callers get.
              bug-n-a-variant-default-parameter-arrives-as-none-from-nilpy-while-typed-defaults-apply }
            (ProcParamDefaultVal[mpi * MAX_PROC_PARAMS + k] = 0))) then
    { A variant parameter is passed by REFERENCE — the callee reads a 16-byte
      slot through a pointer — so a `= None` default cannot be a bare ordinal:
      the callee dereferences it the moment it touches the parameter.
      `def go(self, x, s=None)` called as `A().go(1)` segfaulted on it.

      A NilPy def's declared value falls through to the ordinal node below and
      is boxed by IRLowerCallArg, exactly as a WRITTEN literal argument is —
      passing None for every default meant `def f(a=1)` called as `f()` ran
      with a=None, silently.

      A LIBRARY routine (ProcUnitIdx >= 0) is the other way round. Its
      `const opt: Variant = 0` spells "not supplied", and every façade in
      lib/pcl tests `pyvartag(v) <> 0` to find out. Boxing the 0 as an INTEGER
      made an omitted option look GIVEN: `canvas.configure(yscrollcommand=...)`
      passed a filled xscrollcommand too, and tkinter refused it — the first
      thing songformatter did at run time. }
    exprNode := PyMakeNone
  else if isNilPy and ProcParamDefaultIsBool[mpi * MAX_PROC_PARAMS + k] and
          (ParamStoredKind(mpi, k) = tyVariant) then
  begin
    { `b=True` into a VARIANT parameter: recorded as the ordinal 1, and boxed as
      an integer the variant prints 1 rather than True. }
    exprNode := AllocNode(AN_BOOL_LIT);
    ASTIVal[exprNode] := ProcParamDefaultVal[mpi * MAX_PROC_PARAMS + k];
    ASTTk[exprNode] := Ord(tyBoolean);
  end
  else
  begin
    exprNode := AllocNode(AN_INT_LIT);
    ASTIVal[exprNode] := ProcParamDefaultVal[mpi * MAX_PROC_PARAMS + k];
    ASTTk[exprNode] := Ord(ParamStoredKind(mpi, k));
    { A REFERENCE-shaped parameter's only constant default is `nil`, and the
      node has to be the one a WRITTEN nil argument builds -- INT_LIT 0 tagged
      tyPointer -- not the literal 0 wearing the parameter's own kind. Tagged
      tyRecord (a method pointer, an interface) or tyClass, IRLowerCallArg read
      it as an aggregate and dereferenced address 0: `TakeDef;` on `procedure
      TakeDef(e: TEv = nil)` segfaulted while `TakeDef(nil)` two lines up was
      fine. Same shape as the tyVariant case below, one type family over.
      bug-a-nil-is-not-accepted-as-a-method-pointer-argument }
    if ProcParamIsNilable(mpi, k) and
       (ProcParamDefaultVal[mpi * MAX_PROC_PARAMS + k] = 0) then
      ASTTk[exprNode] := Ord(tyPointer);
    { A VARIANT parameter takes the literal as an INTEGER, so IRLowerCallArg
      boxes it into a variant temp and passes the temp's address. Tagged with
      the parameter's own type it looked like a variant already, the boxing was
      skipped, and the callee dereferenced a bare ordinal — `def g(self, x,
      s=5)` called as `A().g(1)` segfaulted. }
    if ParamStoredKind(mpi, k) = tyVariant then
      ASTTk[exprNode] := Ord(tyInteger);
  end;
  DefaultArgValueNode := exprNode;
end;

{ THE ONE MOMENT THE COMPILER HAS TO KNOW A FILE'S ELEMENT WIDTH.
  `file of T` resolves to one shared RTL record (FileRec), so the width is not
  in the type — it rides on the SYMBOL (SymFileRecSize, stamped by Alloc* from
  the LastTypeFileRecSize channel). Every later operation reads it back out of
  the record, which means exactly one call has to carry it in, and Assign is
  that call because Pascal guarantees it runs first.

  Keyed on the PARAMETER NAME rather than on the routine's, so the mechanism is
  declared where it is used: any RTL routine that wants the width writes
  `__recsize: Integer = 128` as its trailing parameter and gets it. Keying on
  `Assign` would have put the knowledge in the compiler and left the RTL's
  signature looking like an ordinary defaulted argument.

  Silent when the first argument is not a file variable — a hand-written third
  argument never reaches here (nothing is being defaulted), and a FileRec that
  was declared through something Alloc* did not stamp keeps the declared 128
  rather than a zero. feature-pascal-typed-and-untyped-files }
function FileRecSizeArgOverride(mpi, k, firstArg: Integer): Integer;
var fsym: Integer;
begin
  Result := 0;
  if (k >= MAX_PROC_PARAMS) or (not CaseEqual(Procs[mpi].Params[k].Name, '__recsize')) then Exit;
  if firstArg < 0 then Exit;
  fsym := ASTLeft[firstArg];
  if (fsym < 0) or (ASTKind[fsym] <> AN_IDENT) then Exit;
  if (ASTIVal[fsym] < 0) or (ASTIVal[fsym] >= SymCount) then Exit;
  Result := SymFileRecSize[ASTIVal[fsym]];
end;

procedure FillDefaultArgs(mpi, fromIdx, callNode: Integer; var lastArg: Integer);
var exprNode, argSeq, k, recSz: Integer;
begin
  k := fromIdx;
  while k <= Procs[mpi].ParamCount - 1 do
  begin
    { a NilPy VIRTUAL call: the default of the method that runs, which an
      override may declare differently (FrontendOverrideAwareDefault) }
    exprNode := -1;
    if isNilPy and (ASTKind[callNode] = AN_VIRTUAL_CALL) and
       (ASTLeft[callNode] >= 0) then
      exprNode := FrontendOverrideAwareDefault(ASTLeft[ASTLeft[callNode]], mpi, k);
    if exprNode < 0 then exprNode := DefaultArgValueNode(mpi, k);
    recSz := FileRecSizeArgOverride(mpi, k, ASTLeft[callNode]);
    if (recSz > 0) and (ASTKind[exprNode] = AN_INT_LIT) then
      ASTIVal[exprNode] := recSz;
    argSeq := AllocNode(AN_ARG);
    ASTLeft[argSeq] := exprNode;
    if lastArg = -1 then ASTLeft[callNode] := argSeq
    else ASTRight[lastArg] := argSeq;
    lastArg := argSeq;
    Inc(k);
  end;
end;

{ HALF of CanFillDefaultsFrom, and the half a PARENLESS call needs.

  `CanFillDefaultsFrom` asks two questions under one name: *the argument list
  ends here* AND *the rest can default*. With no parentheses at all there is no
  list and CurTok is `;`, so it answers False for a method whose parameters
  plainly do have defaults -- and a caller who reaches for the obvious-looking
  helper gets a guard that silently declines. That is not hypothetical: it is
  how `i.M;` through an INTERFACE reference came to emit a call with no
  arguments at all, compile clean, and segfault, while `i.M(3)` on the same
  reference in the same file was correct.

  Split out rather than left as a hand-spelled `ProcParamHasDefault[mpi *
  MAX_PROC_PARAMS + 1]` at each parenless arm, because that spelling was already
  written out once (the instance-method arm in ParseLValueAST, which found this
  bug first) and copying it is how the interface arms would have got their
  fourth copy instead of their first fix.
  bug-p-an-interface-dispatched-call-that-omits-a-defaulted-argument-segfaults }
function ParamsDefaultedFrom(mpi, nextIdx: Integer): Boolean;
begin
  Result := (mpi >= 0) and (nextIdx <= Procs[mpi].ParamCount - 1) and
            (nextIdx < MAX_PROC_PARAMS) and
            ProcParamHasDefault[mpi * MAX_PROC_PARAMS + nextIdx];
end;

{ True when the arg list may stop here: next token is `)` and every remaining
  param (nextIdx..) carries a declared default. }
function CanFillDefaultsFrom(mpi, nextIdx: Integer): Boolean;
begin
  Result := (CurTok.Kind = tkRParen) and ParamsDefaultedFrom(mpi, nextIdx);
end;

{ EMPTY PARENS on a method call -- `obj.F()`, `F()` -- which is TWO different
  calls wearing one spelling, and the parser has to decide which before its
  argument loop runs at all (the loop would hand the `)` to ParseExpr and report
  "expected expression").

  All-defaulted: FPC accepts it, fcl-json's own suite calls `J.FormatJSON()`,
  and the defaults are filled here. A method with NO parameters already worked,
  because the loop simply never ran.

  REQUIRED parameters: it is a missing-argument error, not a free pass. The
  shortcut that set argIdx past the arity loop unconditionally left the required
  slots unfilled and the callee read an UNINITIALISED frame -- `c.m()` against
  `def m(self, a)` SEGFAULTED, and `[1,2,3].count()` quietly returned a wrong
  value, which is the worse of the two. Not NilPy-only: `c.M()` against
  `function M(a: Integer)` was accepted in Pascal too, where FPC rejects it.
  `*args`/`**kwargs` methods are variadic by construction and are exempt; the
  call-site star-unpack form is handled by each caller.
  bug-nilpy-too-few-args-to-container-method-compiles-and-segfaults

  SHARED because it was written twice and then MISSING from a third site, which
  is the whole shape devdocs/dev/normalise-dont-special-case.md warns about: the
  bare implicit-Self statement call (`Desc();` inside the class that declares
  Desc) had no empty-parens arm at all, so it read a garbage descriptor -- n=8
  against `const a: array of const` -- while `Self.Desc()` two lines away
  refused it correctly. Two copies did not drift; the copy that was never made
  is what stayed broken.
  bug-p-empty-parens-at-a-bare-method-call-reads-a-garbage-argument

  argIdx is set PAST the arity loop either way: there is nothing to parse, and
  the caller's Expect/ExpectCallRParen consumes the `)`.

  selfBase IS 1 FOR AN ORDINARY METHOD AND 0 FOR A `static` ONE, and it is the
  reason this takes a parameter rather than a constant: a static method has NO
  Self, so `Procs[].Params[0]` is a REAL parameter and "how many arguments does
  this require" is off by one between the two. `GenMakeStaticMethodCall` carries
  the same quantity under the same name. Hardcoding 1 here would tell a
  no-argument static that it requires one fewer than it does -- and for a
  one-parameter static, that it requires none. }
procedure ApplyEmptyCallParens(mpi: Integer; const calleeName: AnsiString;
                               callNode: Integer; var lastArg: Integer;
                               var argIdx: Integer; selfBase: Integer);
begin
  if (mpi < 0) or (mpi >= ProcCount) then Exit;
  if (Procs[mpi].ParamCount > selfBase) and CanFillDefaultsFrom(mpi, selfBase) then
    FillDefaultArgs(mpi, selfBase, callNode, lastArg)
  else if (Procs[mpi].ParamCount > selfBase) and
          (ProcPyStarIdx[mpi] < 0) and (ProcPyKwIdx[mpi] < 0) then
    Error(calleeName + '() requires ' +
          AIntToStr(Procs[mpi].ParamCount - selfBase) +
          ' argument(s), none given');
  argIdx := Procs[mpi].ParamCount;   { nothing to parse; the caller consumes the `)` }
end;

{ Would CALLING this method already produce the method pointer the context
  wants? Then it is a CALL, not a reference, and TryParseParenlessMethodRef must
  stand down.

  This is Delphi's extended-syntax rule, and it is the only thing separating the
  two readings of a bare routine name in a context that wants a procedural
  value: the routine is CALLED when its result fits the target, and ADDRESSED
  when it does not. Every caller of the helper has already established that a
  METHOD POINTER is wanted, so "fits the target" is exactly "returns a method
  pointer" -- no other result type is assignable there, so no other result type
  changes the reading.

  Measured against FPC 3.2.2, which calls in both spellings:

    function TSvc.Handler: TSel;              { parameterless, returns TSel }
    t := Self.Handler;   -> FPC CALLS Handler
    t := Handler;        -> FPC CALLS Handler

  pxx took Handler's ADDRESS on the dotted spelling, stored a {Code, Data} pair
  built from the wrong routine, compiled clean, and SIGSEGV'd on the first call
  through `t`. That is the same failure shape as
  bug-p-a-class-method-cast-to-a-method-pointer-inline-segfaults, one construct
  further on, and it is why this test lives in the helper rather than in the arm
  that happened to need it: all three receiver spellings reach it.

  A method that REQUIRES arguments cannot be the call reading -- there are no
  arguments here, the `(` case exits earlier -- so it stays a reference.
  ParamCount includes the hidden Self. }
function MethodResultSatisfiesTarget(mmi: Integer): Boolean;
var mpi: Integer;
begin
  Result := False;
  if MethodPtrRecId = REC_NONE then Exit;
  mpi := UMthProc_[mmi];
  if (mpi < 0) or (mpi >= ProcCount) then Exit;
  if not Procs[mpi].IsFunc then Exit;
  if Procs[mpi].ParamCount > 1 then Exit;
  Result := (Procs[mpi].RetType = tyRecord) and (ProcRetRecId[mpi] = MethodPtrRecId);
end;

{ The procedural SIGNATURE of an arbitrary lvalue NODE: the Procs[] index to
  marshal an indirect call through it, or -1 when the node is not a procedural
  value. The Pascal twin of the C frontend's CNodeProcSig.

  It exists because "is this designator a procedural value?" was answered
  SPELLING BY SPELLING and never node-keyed, so each spelling had to be taught
  separately and only the first one ever was. A bare identifier read
  SymProcSig, a record field read UFldProcSig at its own AN_CALL_IND site, an
  array element read SymElemProcSig at another -- five AN_CALL_IND construction
  sites in pasparser_lval.inc plus one in pasparser_stmt.inc, each deriving the
  fact locally from whatever it happened to have in hand. The consequence is
  bug-p-a-parameterless-procedural-value-is-only-callable-bare-as-an-identifier:
  `m;` called, and `h.nul;`, `h.p;` and `a[0];` were all read as the start of an
  assignment and reported `expected ':=' before ';'`. The boundary was not `of
  object` and not the record field -- removing each showed it was neither -- it
  was that the designator is not a single identifier. FPC accepts all four, and
  real Pascal writes `OnClick;` far more often than `OnClick()`.

  Kinds it answers, which are the ones an lvalue walk can produce for a
  procedural value:
    AN_IDENT   a variable or parameter          -> SymProcSig
    AN_FIELD   a record/class field             -> UFldProcSig, via ResolveNodeRec
    AN_INDEX   an element of an array of them   -> SymElemProcSig / UFldProcSig

  Anything else answers -1, which is the "not a procedural value" reading and
  leaves every existing path untouched. devdocs/dev/normalise-dont-special-case.md }
function PasNodeProcSig(node: Integer): Integer;
var baseRec, fIdx, bi, base: Integer;
begin
  Result := -1;
  if (node < 0) or (node >= ASTNodeCount) then Exit;
  if ASTProcCast[node] > 0 then
    Result := AliasProcSig[ASTProcCast[node] - 1]
  else if ASTKind[node] = AN_IDENT then
  begin
    bi := Integer(ASTIVal[node]);
    if (bi >= 0) and (bi < SymCount) then Result := SymProcSig[bi];
  end
  else if ASTKind[node] = AN_FIELD then
  begin
    baseRec := ResolveNodeRec(ASTLeft[node]);
    if baseRec >= REC_UCLASS_BASE then
    begin
      fIdx := FindUField(baseRec - REC_UCLASS_BASE, GetASTIdentName(node));
      if (fIdx >= 0) and (not UFldIsArray[fIdx]) then Result := UFldProcSig[fIdx];
    end;
  end
  else if ASTKind[node] = AN_DEREF then
  begin
    { a pointer to a procedural type }
    bi := NodePtrAlias(node);
    if bi >= 0 then Result := AliasProcSig[bi];
  end
  else if ASTKind[node] = AN_INDEX then
  begin
    base := ASTLeft[node];
    while ASTKind[base] = AN_INDEX do base := ASTLeft[base];   { a[i][j] }
    if ASTKind[base] = AN_IDENT then
    begin
      bi := Integer(ASTIVal[base]);
      if (bi >= 0) and (bi < SymCount) then Result := SymElemProcSig[bi];
    end
    else if ASTKind[base] = AN_DEREF then
    begin
      { p^[i], p a pointer to an array of them }
      bi := -1;
      if ASTKind[ASTLeft[base]] = AN_IDENT then
        bi := SymPtrElemArrAi[Integer(ASTIVal[ASTLeft[base]])]
      else
      begin
        fIdx := NodePtrAlias(ASTLeft[base]);
        if fIdx >= 0 then bi := AliasPtrElemArrAi[fIdx];
      end;
      if bi >= 0 then Result := ArrTypeElemProcSig[bi];
    end
    else if ASTKind[base] = AN_CALL then
    begin
      bi := Integer(ASTIVal[base]);
      if (bi >= 0) and (bi < ProcCount) and (ProcRetArrAi[bi] >= 0) then
        Result := ArrTypeElemProcSig[ProcRetArrAi[bi]];
    end
    else if ASTKind[base] = AN_FIELD then
    begin
      baseRec := ResolveNodeRec(ASTLeft[base]);
      if baseRec >= REC_UCLASS_BASE then
      begin
        fIdx := FindUField(baseRec - REC_UCLASS_BASE, GetASTIdentName(base));
        if (fIdx >= 0) and UFldIsArray[fIdx] then Result := UFldProcSig[fIdx];
      end;
    end;
  end;
  { A signature is a Procs[] row; anything outside it is the "unset" -1, whatever
    sentinel the source column happened to carry. }
  if (Result < 0) or (Result >= ProcCount) then Result := -1;
end;

function ParamWantsProcValue(pi, slot: Integer): Boolean;
{ may this parameter be meant to receive the procedural value itself? }
var k: Integer;
begin
  Result := True;
  if (pi < 0) or (slot < 0) or (slot >= Procs[pi].ParamCount) or (slot >= MAX_PROC_PARAMS) then Exit;
  k := pi * MAX_PROC_PARAMS + slot;
  if (ProcParamProcSig[k] >= 0) or ProcParamUntyped[k] or Procs[pi].Params[slot].IsRef or
     Procs[pi].Params[slot].IsArray then Exit;
  Result := Procs[pi].Params[slot].TypeKind in [tyUnknown, tyPointer, tyVariant];
  if Procs[pi].Params[slot].TypeKind = tyRecord then Result := ProcParamRecId[k] = MethodPtrRecId;
end;

function ProcValueCalled(node: Integer): Integer;
{ Mode delphi: a procedural value named where its result is wanted -- an operand,
  a Write argument, an argument for a parameter that is not procedural -- is
  called. The node of the call, or node itself when it is not such a value (or
  needs arguments, or gives no result).
  bug-p-a-procedural-value-in-a-value-position-is-not-called-in-mode-delphi }
var sig: Integer;
begin
  Result := node;
  if (not DelphiMode) or (node < 0) then Exit;
  if not (ASTKind[node] in [AN_IDENT, AN_FIELD, AN_INDEX, AN_DEREF]) then Exit;
  if not (IntToTypeKind(ASTTk[node]) in [tyPointer, tyRecord]) then Exit;
  if IsNodeArray(node) then Exit;
  sig := PasNodeProcSig(node);
  if sig < 0 then Exit;
  if (Procs[sig].ParamCount <> 0) or (not Procs[sig].IsFunc) then Exit;
  Result := AllocNode(AN_CALL_IND);
  ASTIVal[Result] := sig;
  ASTLeft[Result] := -1;
  ASTRight[Result] := node;
  ASTSLen[Result] := Ord(IntToTypeKind(ASTTk[node]) = tyRecord);   { Self goes in from Data }
  ASTTk[Result] := Ord(Procs[sig].RetType);
end;

{ The same question as MethodResultSatisfiesTarget, asked about a FREE ROUTINE
  and against a procedural-valued TARGET SYMBOL: is `x := F` the CALL of F or
  the ADDRESS of F?

  It is the same Delphi extended-syntax rule and the same measured failure one
  construct over. The method arm got the rule when
  bug-p-a-parenless-method-reference-handles-two-of-four-receiver-spellings was
  fixed; the free-routine arm beside it (the AN_PROCADDR reading in
  pasparser_stmt.inc's assignment path) never had one, so it took the ADDRESS of
  any routine name at all. Measured 2026-09-04 against fpc 3.2.2 -Mdelphi, one
  program, two rows, both wrong in different ways:

    function MakeSel: TSel;  { TSel = procedure of object }
    function MakePl:  TPl;   { TPl  = procedure           }
    m := MakeSel;  m();   -> pxx SEGFAULT   (a {Code,Data} pair built from
                             MakeSel's own entry address, then called)
    p := MakePl;   p();   -> pxx SILENTLY calls MakePl instead of Plain
                             (no output where FPC prints `plain`)

  FPC calls in both. The address reading is not too strict here, it is the WRONG
  READING -- the same sentence MethodResultSatisfiesTarget's own note ends on.

  Deliberately NARROW: it answers True only when the routine's result actually
  FITS the target, so every program that compiles today and does not hit one of
  the two rows above keeps the address reading unchanged. A routine whose result
  does not fit was never a call candidate in FPC either (`@F` is how you spell
  the address, and it still is).

  TryDelphiBareProcArg states the same precedence for ARGUMENT position and
  reaches it the other way round -- a paramless function parses as a call there
  and falls back to @F through MatchCallDelphiProcAddr. Assignment has no such
  retry, so the decision has to be made up front, which is what this is.
  A routine that REQUIRES arguments cannot be the call reading: there are no
  arguments here (the `(` case exits earlier). }
{ The same question asked about the target's KIND rather than its SYMBOL, so a
  destination that is not a plain variable can ask it. A record FIELD and an
  array ELEMENT of a procedural type are procedural slots with no symbol of
  their own -- the symbol in hand is the record or the array, whose own
  TypeKind and SymProcSig say nothing about the slot being written.
  bug-p-delphi-mode-binds-a-bare-routine-name-only-for-a-variable-target }
function ProcSigCompatible(aPi, bPi: Integer): Boolean;
{ Two procedural signatures describe the same shape: same function-ness, same
  return type, same parameter count and the same parameter kinds in order.
  STRUCTURAL, not identity -- `ParseProcTypeSignature` mints a fresh
  `$proctype` Procs[] row per declaration, so two spellings of one shape are
  different rows and an identity test would call them incompatible.

  It exists because the question "does this routine's RESULT fit this
  procedural slot?" had no way to be asked: ProcResultSatisfiesKind answered
  "the result is A procedural value" and its own comment claimed that was
  "deliberately NARROW ... only when the routine's result actually FITS the
  target". The narrow test was never written.
  bug-p-a-bare-routine-name-whose-result-is-itself-procedural-is-called-not-taken }
var i: Integer;
begin
  Result := False;
  if (aPi < 0) or (aPi >= ProcCount) or (bPi < 0) or (bPi >= ProcCount) then Exit;
  if Procs[aPi].IsFunc <> Procs[bPi].IsFunc then Exit;
  if Procs[aPi].IsFunc and (Procs[aPi].RetType <> Procs[bPi].RetType) then Exit;
  if Procs[aPi].ParamCount <> Procs[bPi].ParamCount then Exit;
  if Procs[aPi].ParamCount > MAX_PROC_PARAMS then Exit;
  for i := 0 to Procs[aPi].ParamCount - 1 do
    { STORED kind on purpose: this asks whether two rows are the SAME row,
      and for two array parameters that question is about their elements.
      ParamOwnKind here would answer tyUnknown on both sides and make every
      pair of array parameters compare equal -- a widening, not a fix. }
    if ParamStoredKind(aPi, i) <> ParamStoredKind(bPi, i) then Exit;
  Result := True;
end;

function ProcResultSatisfiesKind(pi: Integer; targetTk: TTypeKind;
                                 targetSig: Integer): Boolean;
begin
  Result := False;
  if (pi < 0) or (pi >= ProcCount) then Exit;
  if not Procs[pi].IsFunc then Exit;
  if Procs[pi].ParamCount > 0 then Exit;
  if targetTk = tyRecord then
    { a method-pointer target: "fits" is "returns a method pointer", exactly as
      for the method arm -- no other result type is assignable there. }
    Result := (MethodPtrRecId <> REC_NONE) and
              (Procs[pi].RetType = tyRecord) and (ProcRetRecId[pi] = MethodPtrRecId)
  else
    { a plain procedural target (tyPointer): "fits" is "returns a procedural
      value", which ProcRetProcSig records. That column was filled only by the C
      frontend until the Pascal return-type parse started carrying
      LastTypeProcSig onto it for bug-p-result-is-not-a-method-pointer-lvalue --
      the two fixes are the same missing fact read by two different consumers. }
    { …AND THE RESULT MUST FIT THIS TARGET, WHICH IS WHAT THE NOTE ABOVE ALREADY
      CLAIMED. The test was `RetType = tyPointer and ProcRetProcSig >= 0` --
      "returns A procedural value", any procedural value -- so a routine whose
      result is a DIFFERENT procedural shape than the slot read as a CALL and
      the returned routine was stored into a slot it does not fit. Measured
      against fpc 3.2.2 -Mdelphi, `TOuter = function: TInner`:
      `fo := MkOuter` CALLED MkOuter (side-effect counter 1 against fpc's 0),
      stored the TInner into the TOuter slot with no diagnostic, and the next
      `fo()` segfaulted. The paramless-ordinal control on the row above
      (`f := Src`) was 0 in both, which is what says the fit test and not the
      rule. bug-p-a-bare-routine-name-whose-result-is-itself-procedural-is-called-not-taken }
    Result := (Procs[pi].RetType = tyPointer) and (ProcRetProcSig[pi] >= 0) and
              ProcSigCompatible(ProcRetProcSig[pi], targetSig);
end;

function ProcResultSatisfiesTarget(pi, targetIdx: Integer): Boolean;
{ the symbol-keyed spelling, unchanged in meaning: it reads the kind off the
  symbol and asks the one question above. }
begin
  Result := False;
  if (targetIdx < 0) or (targetIdx >= SymCount) then Exit;
  Result := ProcResultSatisfiesKind(pi, Syms[targetIdx].TypeKind,
                                    SymProcSig[targetIdx]);
end;

{ `obj.M` / `TClass.M` with no `@` and no argument list, read as a method
  REFERENCE rather than a call.

  Delphi lets the `@` be omitted where a method POINTER is wanted, so the same
  three tokens mean two different things and only the CONTEXT separates them.
  Two contexts supply that context today -- an assignment whose LHS is a
  method-pointer variable, and a CAST whose target is a method-pointer type --
  and they were answering the question separately: the assignment arms had the
  reading, the cast arm did not, so `TSel(s.IPick)` fell through to the ordinary
  expression path, was parsed as a zero-argument CALL, and the returned integer
  was reinterpreted as a {Code, Data} pair. That crashed
  (bug-p-a-class-method-cast-to-a-method-pointer-inline-segfaults) until the
  arity check turned it into a diagnostic, which made it honest but no more
  correct: the call reading is not too strict, it is the WRONG READING.

  So the decision lives here, once, and the callers differ only in how they
  establish that a method pointer is wanted -- exactly the split
  BuildIndirectCallAST states for the callee node. Writing a fifth
  AN_METHODREF construction site instead is what root-cause-over-microfix.md
  says to stop and count rather than do.

  Both receiver flavours are handled because they are one concept: a VARIABLE
  (Self is the instance, AN_IDENT) and a CLASS NAME (Self is the metaclass, the
  RTTI blob, AN_CLASSREF -- whose VMT lives at +24, not [Self+0], which is
  IRMethodRefCode's business).

  Returns -1 without consuming anything when the tokens are not this shape, so
  a caller can simply fall through to ParseExpr. A following `(` means an
  argument list, i.e. a real call, and is left alone. }
function WithOperandOfMethod(const nm: AnsiString; var mmi: Integer): Integer;
{ The operand of the innermost enclosing `with` that has the member `nm`, if
  that is an instance method of a class; else -1.
  bug-p-a-method-call-in-a-with-converts-no-argument }
var w, recId, ci: Integer;
begin
  WithOperandOfMethod := -1;
  mmi := -1;
  if not PasSourceNow then Exit;
  for w := WithStackDepth - 1 downto 0 do
  begin
    recId := ResolveNodeRec(WithStack[w]);
    ci := recId - REC_UCLASS_BASE;
    if (recId >= REC_UCLASS_BASE) and (ci < UClsCount) and not WithMemberHidden(ci, nm) then
    begin
      if (FindUField(ci, nm) >= 0) or (FindUProp(ci, nm) >= 0) or (FindClassVar(ci, nm) >= 0) then Exit;
      mmi := FindUMeth(ci, nm);
      if mmi >= 0 then
      begin
        if not (UClsIsRecord[ci] or UClsIsInterface[ci] or UMthIsStatic[mmi]) then
          WithOperandOfMethod := WithStack[w];
        Exit;
      end;
    end;
  end;
end;

function TryParseParenlessMethodRef: Integer;
var rsym, rci, rmmi, opNode, refNode: Integer;
    atLastDot, chainCi, savedCur: Integer;
    trialTok, trialProc, trialSym, trialFrame, trialAst: Integer;
    savedTk, chainTk: TTypeKind;
begin
  Result := -1;
  if not DelphiMode then Exit;
  if CurTok.Kind <> tkIdent then Exit;
  if TokPos + 2 >= TokCount then Exit;

  { NO RECEIVER AT ALL -- a bare method name inside the class's own method,
    `TSel(Pick)`. Same concept as the two dotted spellings and the same node:
    the receiver is the implicit `Self`, which is an ordinary symbol in scope
    here, so this arm resolves it and then joins the instance-variable path
    unchanged rather than growing a third construction.

    Two guards make it safe to try before the dot test. A name that IS a symbol
    in scope is a variable and shadows the method, so it is not this shape --
    and that check runs FIRST, which is what keeps a local named after a method
    reading as the local. A following `(` is an argument list, i.e. a real call.
    Everything else falls through to the dotted arms untouched, with no tokens
    consumed.

    A class method's `Self` is the metaclass and its symbol carries REC_NONE, so
    it fails the class test below and exits -- the metaclass receiver is the
    separate arm C, which needs a sym-level predicate split out of
    NodeMetaclassCi and is a Track A change.
    bug-p-a-parenless-method-reference-handles-two-of-four-receiver-spellings }
  if (Tokens[TokPos].Kind <> tkDot) and (Tokens[TokPos].Kind <> tkLParen) then
  begin
    { a method of the operand of a `with` }
    opNode := WithOperandOfMethod(CurTok.SVal, rmmi);
    if opNode >= 0 then
    begin
      if MethodResultSatisfiesTarget(rmmi) then Exit;
      refNode := AllocNode(AN_METHODREF);
      ASTIVal[refNode] := UMthProc_[rmmi];
      ASTLeft[refNode] := opNode;
      ASTRight[refNode] := UMthVirSlot[rmmi];
      ASTTk[refNode] := Ord(tyRecord);
      Next;
      Result := refNode;
      Exit;
    end;
  end;
  if (Tokens[TokPos].Kind <> tkDot) and (Tokens[TokPos].Kind <> tkLParen) and
     (FindSym(CurTok.SVal) < 0) then
  begin
    rsym := FindSym('Self');
    if rsym < 0 then Exit;
    if Syms[rsym].RecName < REC_UCLASS_BASE then Exit;
    if UClsIsRecord[Syms[rsym].RecName - REC_UCLASS_BASE] then Exit;
    rci := Syms[rsym].RecName - REC_UCLASS_BASE;
    rmmi := FindUMeth(rci, CurTok.SVal);
    if rmmi < 0 then Exit;
    if MethodResultSatisfiesTarget(rmmi) then Exit;

    { committed }
    opNode := AllocNode(AN_IDENT);
    ASTIVal[opNode] := rsym;
    ASTTk[opNode] := Ord(tyClass);
    refNode := AllocNode(AN_METHODREF);
    ASTIVal[refNode] := UMthProc_[rmmi];
    ASTLeft[refNode] := opNode;
    ASTRight[refNode] := UMthVirSlot[rmmi];
    ASTTk[refNode] := Ord(tyRecord);
    Next;   { consume the method name; there was no receiver to consume }
    Result := refNode;
    Exit;
  end;

  if Tokens[TokPos].Kind <> tkDot then Exit;

  { A CHAINED RECEIVER IS THE FIFTH SPELLING, AND IT IS THE ONE THAT NEEDS A
    REWIND. `TG.F := TG.Create.Foo` -- construct, then bind one of the
    instance's methods -- answered `wrong number of parameters in call to
    TG.Foo`: every arm below resolves the receiver from a SINGLE identifier
    (a symbol, a class name, a metaclass variable), and a chain is a fourth
    thing, an EXPRESSION whose type is a class. The depth-1 row works, so the
    defect is the receiver's shape and not the parenless form.

    THE `@` SPELLING OF THIS EXACT CHAIN WAS FIXED A DAY EARLIER and could
    simply recurse: `@` commits the arm the moment it is seen, so its sibling
    site says "rewind nothing, set the stop, recurse". This arm is a TRIAL --
    it must leave the stream untouched when the shape turns out to be a call --
    so the same three lines need the marks around them. Same lookahead
    (LastDotOfDesignator), same stop (AtStopDotTok), same resolution
    (ResolveNodeRec + FindUMeth); only the failure path differs.

    GATED ON THE LAST DOT BEING DEEPER THAN THE FIRST, so every depth-1
    designator reaches the arms below untouched and this opens exactly the
    population that could not compile at all. It also has to run BEFORE them:
    for `g.Mk.Foo` the depth-1 arm would find `Mk`, commit to `g.Mk` as the
    reference, and leave `.Foo` stranded -- which is how the `@` twin of this
    shape used to die on `a statement cannot start with '.'`.

    A `(` after the method name is an argument list, i.e. a real call, and is
    excluded here as it is below -- the check has to move with the name it is
    about, which at this depth is at atLastDot + 1 rather than TokPos + 1. }
  atLastDot := LastDotOfDesignator(TokPos - 1);
  if (atLastDot > TokPos) and IsMethodNameTokAt(atLastDot + 1) and
     ((atLastDot + 2 >= TokCount) or (Tokens[atLastDot + 2].Kind <> tkLParen)) then
  begin
    trialTok   := TokPos;
    trialProc  := ProcCount;
    trialSym   := SymCount;
    trialFrame := FrameSize;
    trialAst   := ASTNodeCount;
    savedCur   := CurASTNode;
    savedTk    := LastExprTk;
    { ONE ROUTE. This carried two until 2026-09-09 -- hand-build the receiver
      node and call ParseClassRecordSelectors when the root is a SYMBOL, call
      ParseFactor when it is a class name -- because only ParseClassRecordSelectors
      consulted AtStopDotTok and ParseLValueAST, where ParseFactor sends a
      symbol-rooted designator, walked straight past the stop. That was one fact
      about the walkers encoded at four sites. ParseLValueAST now reads the flag
      too, so ParseFactor serves both roots and the split is gone.
      refactor-p-atstopdottok-is-honoured-by-one-of-the-two-selector-walkers }
    AtStopDotTok := atLastDot;
    ParseFactor;
    AtStopDotTok := -1;
    rmmi   := -1;
    chainCi := -1;
    { The walk must have stopped exactly where the lookahead said it would; if
      it did not, there is no method name to resolve and the rewind is the
      honest answer rather than a guess about what it read instead. }
    if (TokPos - 1 = atLastDot) and (CurTok.Kind = tkDot) then
    begin
      chainCi := ResolveNodeRec(CurASTNode);
      if (chainCi >= REC_UCLASS_BASE) and
         (not UClsIsRecord[chainCi - REC_UCLASS_BASE]) then
        rmmi := FindUMeth(chainCi - REC_UCLASS_BASE, GetTokenStr(atLastDot + 1));
    end;
    if (rmmi >= 0) and (not MethodResultSatisfiesTarget(rmmi)) then
    begin
      { committed }
      opNode := CurASTNode;
      Next;   { the stop '.'; CurTok = method name }
      refNode := AllocNode(AN_METHODREF);
      ASTIVal[refNode] := UMthProc_[rmmi];
      ASTLeft[refNode] := opNode;
      ASTRight[refNode] := UMthVirSlot[rmmi];
      ASTTk[refNode] := Ord(tyRecord);
      Next;   { consume method name }
      Result := refNode;
      Exit;
    end;
    { NOT a reference: rewind the four tables a trial parse dirties and the
      token stream with them, then leave. The caller's ordinary designator
      parse is the correct reading and must see the stream as it was.
      SymCount is the one that moves most and the one an inherited rollback
      list omitted at the other trial site in this compiler. }
    ProcRollbackTo(trialProc);
    SymRollbackTo(trialSym);
    FrameSize    := trialFrame;
    ASTNodeCount := trialAst;
    CurASTNode   := savedCur;
    LastExprTk   := savedTk;
    TokPos := trialTok - 1; Next;
    Exit;
  end;

  if Tokens[TokPos + 1].Kind <> tkIdent then Exit;
  if Tokens[TokPos + 2].Kind = tkLParen then Exit;   { an argument list: a CALL }

  rci := -1;
  rmmi := -1;
  rsym := FindSym(CurTok.SVal);
  if (rsym >= 0) and (Syms[rsym].RecName >= REC_UCLASS_BASE) and
     (not UClsIsRecord[Syms[rsym].RecName - REC_UCLASS_BASE]) then
    rci := Syms[rsym].RecName - REC_UCLASS_BASE
  else if (rsym < 0) and (FindUClass(CurTok.SVal) >= 0) and
          (not UClsIsRecord[FindUClass(CurTok.SVal)]) then
    rci := FindUClass(CurTok.SVal)
  else if (rsym >= 0) and (SymMetaclassCi(rsym) >= 0) then
    { a METACLASS VARIABLE receiver -- `mc: class of TSvc; TSel(mc.Pick)`. It is
      a tyPointer whose POINTEE is a class, not a symbol whose RecName is one, so
      it misses both arms above. Asked through SymMetaclassCi, which is
      NodeMetaclassCi's AN_IDENT arm split to sym level precisely so this site
      does not have to allocate a node before it is committed. }
    rci := SymMetaclassCi(rsym)
  else
    Exit;

  rmmi := FindUMeth(rci, GetTokenStr(TokPos + 1));
  if rmmi < 0 then Exit;
  if MethodResultSatisfiesTarget(rmmi) then Exit;

  { committed: nothing below can fail, so no tokens are consumed speculatively }
  if rsym >= 0 then
  begin
    opNode := AllocNode(AN_IDENT);
    ASTIVal[opNode] := rsym;
    if SymMetaclassCi(rsym) >= 0 then
      ASTTk[opNode] := Ord(tyPointer)   { the variable holds the RTTI blob }
    else
      ASTTk[opNode] := Ord(tyClass);
  end
  else
  begin
    opNode := AllocNode(AN_CLASSREF);
    ASTIVal[opNode] := rci;
    ASTTk[opNode] := Ord(tyPointer);
  end;

  Next; Next;   { receiver name and '.'; CurTok = method name }
  refNode := AllocNode(AN_METHODREF);
  ASTIVal[refNode] := UMthProc_[rmmi];
  ASTLeft[refNode] := opNode;
  ASTRight[refNode] := UMthVirSlot[rmmi];   { VMT slot (>=0 virtual) }
  ASTTk[refNode] := Ord(tyRecord);
  Next;         { consume method name }
  Result := refNode;
end;

{ A method mentioned with NO argument list at all, where the method REQUIRES
  arguments: `s.IPick;` on `IPick(A: LongInt)`. Every method-call site shares the
  shape `if CurTok.Kind = tkLParen then begin ...parse args... end;` with no
  else, so the call node was returned holding only Self and the callee read
  whatever the argument register happened to contain. FPC rejects it; a FREE
  routine in the same position was already rejected here. One concept, two
  paths, and the second path is the one that stayed broken
  (normalise-dont-special-case.md).

  Too-few arguments INSIDE parens was never the hole -- Expect(tkComma) and
  ExpectCallRParen already catch that -- so this fires only on the no-paren
  shape, and shares ExpectCallRParen's wording because it is the same defect
  reported from the other side.

  What it must NOT reject: `p := s.Act` (a method POINTER, which is legitimately
  not a call) and `n := s.NoArgs` (parameterless). The first never reaches a call
  site at all -- it is resolved to AN_METHODREF earlier -- and the second is
  excluded by the ParamCount test. A trailing default is likewise not missing:
  Pascal defaults are trailing, so the flag on the FIRST unsupplied parameter
  settles the whole tail.
  bug-p-a-method-call-with-missing-arguments-is-accepted-and-reads-garbage }
procedure CheckMethodCallArity(mpi: Integer);
begin
  if (mpi < 0) or (mpi >= ProcCount) then Exit;
  if Procs[mpi].ParamCount <= 1 then Exit;          { Self only: nothing required }
  if (1 < MAX_PROC_PARAMS) and
     ProcParamHasDefault[mpi * MAX_PROC_PARAMS + 1] then Exit;
  ErrorRecover('wrong number of parameters in call to ' + Procs[mpi].Name);
end;

{ "Would the arguments the caller ACTUALLY WROTE be accepted by this candidate?"
  -- forwarded because its body belongs beside FillMatchArgChannelsAt, which is
  the machinery it drives and which is declared several hundred lines below
  TryFillTrailingDefaults's only caller-visible use. Same-file forward rather
  than a second copy of the fill: the channels are globals with a fill/valid/
  clear protocol, and two spellings of that protocol is the shape
  normalise-dont-special-case.md is about. }
function TrailingDefaultArgsAcceptable(cand, nArgs, argsHead: Integer): Boolean; forward;

{ A call written with FEWER arguments than any overload declares, where the
  missing ones all carry defaults — `filedialog.askopenfilename()` against
  `askopenfilename(title=''; filetypes=...; ...)`. The method paths have filled
  trailing defaults for a long time (CanFillDefaultsFrom); the plain
  qualified/unqualified CALL path never did, so a Python call that simply
  omitted every optional argument reported "no overload matches these
  arguments" and named no reason.

  Returns the proc it filled for, or -1 to leave the caller's diagnostic alone.
  Only trailing parameters are supplied, and only when EVERY one of them has a
  declared default — an arity that is short by a non-defaulted parameter is
  still a real mismatch. }
function TryFillTrailingDefaults(const name: AnsiString; qUnit: Integer;
  var nArgs, argsHead, lastArg: Integer): Integer;
var i, k, cand, exprNode, argSeq, recSz: Integer; ok: Boolean;
begin
  cand := -1;
  for i := 0 to ProcCount - 1 do
    if ((Procs[i].Name = name) or
        ((not ProcCaseSensitive[i]) and CaseEqual(Procs[i].Name, name))) and
       ((qUnit < 0) or (ProcUnitIdx[i] = qUnit)) and
       (Procs[i].ParamCount > nArgs) and (Procs[i].ParamCount <= MAX_PROC_PARAMS) then
    begin
      ok := True;
      for k := nArgs to Procs[i].ParamCount - 1 do
      begin
        if not ProcParamHasDefault[i * MAX_PROC_PARAMS + k] then ok := False;
      end;
      { ...AND THE ARGUMENTS THE CALLER DID SUPPLY MUST FIT. This scan asked
        NAME and ARITY only until 2026-09-17, and it runs exactly where the
        ordinary match has already refused -- so a call that was refused for
        being WRONGLY TYPED was rescued here and bound anyway, with the
        argument passed raw. It needs no overload to reach: a lone
        `function P(const c: AnsiString; k: Integer = 0)` called as `P(rec)`
        or `P(['x'])` compiled and read the record's bytes as a string
        (Length(c) = 17297991344808736); `P(c: Integer; k: Integer = 0)`
        called with an AnsiString printed the string's ADDRESS. fpc 3.2.2
        refuses all three ("Incompatible type for arg no. 1"). The SAME
        signature with the trailing argument WRITTEN OUT is refused by pxx
        too, which is what says the defect is this door and not the check:
        the defaulted spelling and the supplied one are the two spellings of
        one call and only one of them was wired to the type rule.
        bug-p-a-defaulted-trailing-parameter-disables-argument-type-checking }
      if ok and not TrailingDefaultArgsAcceptable(i, nArgs, argsHead) then
        ok := False;
      if ok then
      begin
        cand := i;
        Break;
      end;
    end;
  if cand < 0 then
  begin
    TryFillTrailingDefaults := -1;
    Exit;
  end;
  for k := nArgs to Procs[cand].ParamCount - 1 do
  begin
    exprNode := DefaultArgValueNode(cand, k);
    { The file element width, same rule as in FillDefaultArgs — BOTH paths fill
      omitted trailing arguments and a statement-level `Assign(f, name)` takes
      this one, so an override written in only one of them is the second path
      that stays broken. }
    recSz := FileRecSizeArgOverride(cand, k, argsHead);
    if (recSz > 0) and (ASTKind[exprNode] = AN_INT_LIT) then
      ASTIVal[exprNode] := recSz;
    argSeq := AllocNode(AN_ARG);
    ASTLeft[argSeq] := exprNode;
    ASTRight[argSeq] := -1;
    if lastArg = -1 then argsHead := argSeq
    else ASTRight[lastArg] := argSeq;
    lastArg := argSeq;
  end;
  nArgs := Procs[cand].ParamCount;
  { THE SECOND DOOR onto the set-literal retag. See RetagSetLitArgsForProc. }
  RetagSetLitArgsForProc(cand, nArgs, argsHead);
  TryFillTrailingDefaults := cand;
end;

{ Count the arguments of the call whose NAME is CurTok (Tokens[TokPos] = '('
  when parenthesized): top-level commas + 1; 0 for `()` or no parens. Used to
  pick among method OVERLOADS before the signature-driven arg loop parses. }
function IsCallConvName(const s: AnsiString): Boolean;
{ THE list of calling-convention directive spellings. Every position that
  accepts one asks HERE, so adding a convention is one edit.

  Only the spellings are shared, not the guard: a directive LIST looks at
  CurTok and needs the not-reserved-word check below, while a procedural type's
  tail peeks one token past its own ';'. Sharing the guard too is what made the
  procedural-type site keep its own hard-coded `cdecl` and drift
  (compat-pascal-calling-convention-directives-uneven). }
begin
  Result := CaseEqual(s, 'cdecl') or CaseEqual(s, 'stdcall') or
            CaseEqual(s, 'safecall') or CaseEqual(s, 'register') or
            CaseEqual(s, 'pascal') or CaseEqual(s, 'mwpascal');
end;

function IsCallConvDirectiveTok: Boolean;
{ A calling-convention directive in ANY directive list — class-body member
  (`function QueryInterface(...): HResult; virtual; cdecl;` — testutils),
  record method, interface method signature, routine implementation header, and
  the routine pre-scan. They are plain identifiers, and pxx is a whole-program
  compiler with one internal convention, so they are parse-and-ignore
  everywhere.

  ONE list, five call sites, deliberately: each of those loops grew its own
  spelling of the set and they drifted apart — the implementation-side loop
  knew `cdecl` and `register` but not `stdcall`, so `procedure TC.Poke;
  stdcall;` parsed in the class body and then died on its own body's header.
  Add a convention to IsCallConvName and every position accepts it.

  Guarded on a following ';' because these words are not reserved: a FIELD named
  `register` is legal, and `register: Integer;` has a ':' next, so it stays a
  field. A directive is always followed by the semicolon. }
begin
  Result := False;
  if CurTok.Kind <> tkIdent then Exit;
  if not IsCallConvName(CurTok.SVal) then Exit;
  Result := (TokPos < TokCount) and (Tokens[TokPos].Kind = tkSemicolon);
end;

procedure NotePublicAlias(at: Integer);
{ Tokens[at] is the `[` of `[public, alias: 'X']`: keep X with the name of the
  routine whose header ends here }
var k, a: Integer;
begin
  a := at;
  while (a < TokCount) and not (Tokens[a].Kind in [tkString, tkRBrack, tkEOF]) do Inc(a);
  if Tokens[a].Kind <> tkString then Exit;
  k := at;
  while (k > 0) and not (Tokens[k].Kind in [tkProcedure, tkFunction]) do Dec(k);
  if not (Tokens[k].Kind in [tkProcedure, tkFunction]) then Exit;
  if PubAliasCount >= Length(PubAliasSym) then
  begin
    SetLength(PubAliasSym, PubAliasCount + 32);
    SetLength(PubAliasRoutine, PubAliasCount + 32);
  end;
  PubAliasSym[PubAliasCount] := GetTokenStr(a);
  PubAliasRoutine[PubAliasCount] := GetTokenStr(k + 1);
  Inc(PubAliasCount);
end;

function BindPublicAlias(const nm: AnsiString): Boolean;
{ CurTok is the `external` of routine nm. True when a routine of this program
  has the link name: the clause becomes `forward`, and the calls go to that
  routine once every body is there (ApplyPublicAliases). }
var i, j: Integer; sym: AnsiString;
begin
  BindPublicAlias := False;
  if EmitObjMode or EmitSharedMode or (TokPos + 2 >= TokCount) or (Tokens[TokPos + 1].Kind <> tkString) or
     (Tokens[TokPos + 2].Kind <> tkSemicolon) or not TokenCaseEqual(TokPos, 'name') then Exit;
  sym := GetTokenStr(TokPos + 1);
  j := -1;
  for i := 0 to PubAliasCount - 1 do
    if PubAliasSym[i] = sym then j := i;
  if j < 0 then
  begin
    i := TokPos;
    while (j < 0) and (i + 2 < TokCount) do
    begin
      if (Tokens[i].Kind = tkIdent) and (Tokens[i + 1].Kind = tkColon) and (Tokens[i + 2].Kind = tkString) and
         TokenCaseEqual(i, 'alias') and (GetTokenStr(i + 2) = sym) then
      begin
        NotePublicAlias(i);
        j := PubAliasCount - 1;
      end;
      Inc(i);
    end;
  end;
  if j < 0 then Exit;
  if PubBindCount >= Length(PubBindName) then
  begin
    SetLength(PubBindName, PubBindCount + 32);
    SetLength(PubBindTarget, PubBindCount + 32);
    SetLength(PubBindUnit, PubBindCount + 32);
  end;
  PubBindName[PubBindCount] := nm;
  PubBindTarget[PubBindCount] := PubAliasRoutine[j];
  PubBindUnit[PubBindCount] := CurrentUnitIdx;
  Inc(PubBindCount);
  RemoveTokens(TokPos, 2);
  Tokens[TokPos - 1].Kind := tkForward;
  CurTok.Kind := tkForward;
  BindPublicAlias := True;
end;

function IsInertRoutineDirectiveTok: Boolean;
{ A routine/method directive that pxx parses and IGNORES because it cannot mean
  anything here — as opposed to one it ignores because it has not got round to
  it. Same shape and same guard as IsCallConvDirectiveTok, and the same reason
  for existing: five directive loops each grew their own spelling of the set.

  - `noreturn`      a hint that the routine never returns. Nothing pxx emits
                    depends on it; FPC uses it to suppress a warning.
                    (fpc-source compiler/constexp.pas:93 is what needed it.)
  - `nostackframe`  omit the frame. An optimisation pxx does not make; emitting
                    a frame anyway is correct, only bigger.
  - `noinline`      the inverse hint. pxx's optimiser decides inlining on
                    shape, and already ignores a written `inline` for the same
                    reason (docs/language/dialect.md).
  - `far`, `near`   16-bit memory models. There is nothing to address far.
  - `local`         FPC: not visible outside its unit. pxx is a whole-program
                    compiler with no separate unit output, so a routine is
                    local exactly when nothing else names it.

  NOT here, deliberately, though they are all one-word directives that would
  parse just as easily: `varargs` (changes how a call marshals), `public`,
  `export` and `alias` (change linkage, which `--emit-obj` can observe),
  `compilerproc`/`internproc`/`rtlproc` (mark a routine the compiler supplies,
  and internproc has no body to parse), and `hardfloat`/`softfloat` (select a
  float ABI, and pxx HAS arm32 and riscv32 targets where the two differ).
  Ignoring any of those would make pxx compile something other than what was
  written, which is worse than refusing it.

  `weakexternal` WAS on that list and came off it on 2026-09-14, by being
  IMPLEMENTED rather than by being reclassified -- pasparser_proc.inc parses it
  beside `external` and elfwriter.inc emits the symbol STB_WEAK UND. That is
  the only way off this list: the entry was correct while it stood, and the
  reasoning it gave is the reasoning that forbids ever moving one of the others
  here instead. feature-a-optional-imports-an-undefined-weak-dynamic-symbol }
var k: Integer;
begin
  Result := False;
  { `procedure P; [public, alias: 'X'];` gives P a link name. Nothing outside
    of an executable can use it, so there it says nothing; an object file or a
    library would need the name.
    bug-p-a-routine-with-a-public-alias-in-brackets-is-refused }
  if (CurTok.Kind = tkLBrack) and PasSourceNow and (TokPos < TokCount) and
     (Tokens[TokPos].Kind = tkSemicolon) then
  begin
    Result := True;   { cut down by the scan ahead, below }
    Exit;
  end;
  if (CurTok.Kind = tkLBrack) and PasSourceNow and (TokPos + 1 < TokCount) and
     (TokenCaseEqual(TokPos, 'public') or TokenCaseEqual(TokPos, 'alias')) then
  begin
    k := TokPos;
    while (k < TokCount) and not (Tokens[k].Kind in [tkRBrack, tkSemicolon, tkEOF]) do Inc(k);
    if (k + 1 < TokCount) and (Tokens[k].Kind = tkRBrack) and (Tokens[k + 1].Kind = tkSemicolon) then
    begin
      if EmitObjMode or EmitSharedMode then Error('[public, alias] is not supported in an object file or a library');
      NotePublicAlias(TokPos - 1);
      { the callers read one token and a `;` }
      RemoveTokens(TokPos, k + 1 - TokPos);
      Result := True;
    end;
    Exit;
  end;
  if CurTok.Kind <> tkIdent then Exit;
  if not (CaseEqual(CurTok.SVal, 'noreturn') or CaseEqual(CurTok.SVal, 'nostackframe') or
          CaseEqual(CurTok.SVal, 'noinline') or CaseEqual(CurTok.SVal, 'far') or
          CaseEqual(CurTok.SVal, 'near') or CaseEqual(CurTok.SVal, 'local')) then Exit;
  Result := (TokPos < TokCount) and (Tokens[TokPos].Kind = tkSemicolon);
end;

{ `enumerator MoveNext;` / `enumerator Current;` -- an FPC MEMBER DIRECTIVE that
  nominates which member plays which half of the for-in protocol, so a type can
  spell its enumerator `StepForward`/`Value` and still be iterable.

  Returns 1 for MoveNext, 2 for Current, 0 for "not this". TWO WORDS, and the
  second is the role rather than free text: FPC defines exactly these two, so an
  `enumerator Frobnicate;` is a typo and must NOT be silently eaten -- it is
  reported where it stands.

  Guarded exactly like the one-word directives beside it: `enumerator` is not a
  reserved word (a field, method or variable may be called that), so the shape is
  only a directive when an identifier and a ';' follow. Anything else and this
  declines without consuming a token, and the member loop's own error reports the
  position. }
function EatEnumeratorMemberDirective: Integer;
begin
  Result := 0;
  if CurTok.Kind <> tkIdent then Exit;
  if not CaseEqual(CurTok.SVal, 'enumerator') then Exit;
  if (TokPos >= TokCount) or (Tokens[TokPos].Kind <> tkIdent) then Exit;
  if (TokPos + 1 >= TokCount) or (Tokens[TokPos + 1].Kind <> tkSemicolon) then Exit;
  Next;                                   { past `enumerator` -- now on the role }
  if CaseEqual(CurTok.SVal, 'MoveNext') then Result := 1
  else if CaseEqual(CurTok.SVal, 'Current') then Result := 2
  else
    Error('enumerator directive: expected MoveNext or Current, got ' + CurTok.SVal);
  Next;
  Eat(tkSemicolon);
end;

function EatIntfMethodDirective: Boolean;
{ One directive on an INTERFACE method signature, plus its trailing ';'.
  An interface method is abstract and virtual by definition, so the dispatch
  directives (virtual/override/abstract/static) mean nothing here and FPC
  rejects them; what IS legal is `overload`, a calling convention, and the
  hint directives. All are parse-and-ignore -- overload resolution is
  signature-keyed, pxx is a whole-program compiler with one internal calling
  convention, and a hint changes no code.

  The interface member loop had NO directive handling at all, so a signature
  carrying one stopped the parse where it stood: rtl-generics' very first
  declaration is `function Compare(constref Left, Right: T): Integer;
  overload;`. Guarded like IsCallConvDirectiveTok -- these words are not
  reserved, so a directive is recognised only where a ';' (or `deprecated`'s
  message string) follows. }
begin
  Result := False;
  if CurTok.Kind = tkOverload then
  begin
    Next; Eat(tkSemicolon); Result := True; Exit;
  end;
  if IsCallConvDirectiveTok or IsInertRoutineDirectiveTok then
  begin
    Next; Eat(tkSemicolon); Result := True; Exit;
  end;
  if (CurTok.Kind = tkIdent) and
     (CaseEqual(CurTok.SVal, 'deprecated') or CaseEqual(CurTok.SVal, 'platform') or
      CaseEqual(CurTok.SVal, 'experimental') or CaseEqual(CurTok.SVal, 'unimplemented') or
      CaseEqual(CurTok.SVal, 'library') or CaseEqual(CurTok.SVal, 'varargs')) and
     (TokPos < TokCount) and
     ((Tokens[TokPos].Kind = tkSemicolon) or (Tokens[TokPos].Kind = tkString)) then
  begin
    Next;
    if CurTok.Kind = tkString then Next;   { `deprecated 'message'` }
    Eat(tkSemicolon);
    Result := True;
  end;
end;

function IsConstParamTok: Boolean;
{ `const` or FPC's `constref` opening a parameter group. constref is a plain
  identifier, not a keyword. FPC defines it as const that is ALWAYS passed by
  reference; pxx already passes const records/variants by reference (a TGUID is a
  record), and for a scalar the distinction is unobservable to the callee, so it
  maps onto const. testutils' IInterface.QueryInterface(constref IID: TGUID; ...)
  is what needs it. }
begin
  Result := (CurTok.Kind = tkConst) or
            ((CurTok.Kind = tkIdent) and CaseEqual(CurTok.SVal, 'constref'));
end;

function TrailingCommaAt(i: Integer): Boolean;
{ Is the comma at token i a TRAILING one — nothing but the closing paren after
  it? Python allows `f(a, )` and so does this parser, but the argument COUNTER
  scored it as a second argument, which is the same silent miscount a
  brace-nested comma caused: no overload has the inflated arity, the candidate
  set comes back empty, and the caller falls back to the first-declared
  overload. `d.update(m, )` segfaulted for exactly that reason, with no dict
  literal in sight. Newlines are skipped so a comma trailing the last argument
  of a multi-line call reads the same as a single-line one. }
var k: Integer;
begin
  k := i + 1;
  while (k < TokCount) and (Tokens[k].Kind in [tkNewline, tkIndent, tkDedent]) do
    Inc(k);
  Result := (k < TokCount) and (Tokens[k].Kind = tkRParen);
end;

function CountCallArgsAhead: Integer;
var i, d: Integer;
begin
  Result := 0;
  { CurTok = the call NAME (paren at TokPos), or already ON the '(' (inherited
    path, name consumed) — scan from whichever position holds the '('  }
  if (TokPos < TokCount) and (Tokens[TokPos].Kind = tkLParen) then
    i := TokPos
  else if CurTok.Kind = tkLParen then
    i := TokPos - 1
  else
    Exit;
  if (i + 1 < TokCount) and (Tokens[i + 1].Kind = tkRParen) then Exit;
  Result := 1;
  d := 0;
  while i < TokCount do
  begin
    { `d.get(k, lambda a, b: a)`: a comma of the lambda's own }
    if PyExprMode then i := PyLambdaColon(i);
    { tkBegin/tkEnd count as a nesting level too. In Pascal they are the
      begin/end KEYWORDS — an opening brace is a comment there, so it never
      reaches the token stream — and only an anonymous-method argument brings
      them here, where nesting is what you want anyway. In NIL PYTHON they are
      the BRACES, and leaving them out meant every comma inside a dict or set
      literal counted as an ARGUMENT separator: a two-entry dict literal passed
      to d.update(...) was read as a 2-argument call, no update overload has
      that arity, so the arity-viable candidate set came back EMPTY and the
      caller fell back to the first-declared overload — update(TPyList) — which
      read a TPyDict as a list and segfaulted. A one-entry literal has no comma
      and was therefore always fine, which is what made this look like a
      dict-literal bug rather than a counting one.
      bug-n-inline-multi-entry-dict-literal-arg-loses-its-values }
    if Tokens[i].Kind in [tkLParen, tkLBrack, tkBegin] then Inc(d)
    else if Tokens[i].Kind in [tkRParen, tkRBrack, tkEnd] then
    begin
      Dec(d);
      if d = 0 then Exit;
    end
    else if (Tokens[i].Kind = tkSemicolon) or (Tokens[i].Kind = tkEOF) then Exit
    else if (Tokens[i].Kind = tkComma) and (d = 1) and
            not TrailingCommaAt(i) then Inc(Result)
    { a generator is the one argument, `f(t for a, p in b for t, u in p)` }
    else if PyExprMode and (d = 1) and (Tokens[i].Kind = tkIdent) and (Tokens[i].SLen = 3) then
      if GetTokenStr(i) = 'for' then Exit;
    Inc(i);
  end;
end;

function OverloadArgRank(pTk, aTk: TTypeKind): Integer;
{ How good a fit an argument of type aTk is for a parameter of type pTk, lower is
  better: 0 exact, 1 preferred conversion, 2 merely compatible, 3 impossible.

  The ranking exists because TypesCompatible alone is too coarse to CHOOSE with: a
  Char argument is compatible with Integer (both ordinal) AND with string, so a
  first-match scan handed `P('x')` to `P(Integer)` and passed 120. FPC prefers the
  string conversion for a character, and prefers numeric widening between numbers,
  so those two get rank 1 and everything else compatible sinks to 2. }
begin
  if pTk = aTk then begin Result := 0; Exit; end;

  { char -> string, and string flavour -> string flavour (a frozen tyString
    literal onto a managed AnsiString param).

    TypeIsFrozenString on the ARGUMENT, not `= tyString`: a record field of a
    `string[N]` keeps tyShortString where a bare variable normalises to
    tyString, so the field sank to rank 2 (merely compatible) while the
    variable got rank 1 in the same program -- a ranking asymmetry between two
    spellings of one type, which is how an overload gets chosen differently for
    `P(r.f)` than for `P(s)`. The PARAMETER side stays as it is: a frozen
    formal keeps its own exact match at rank 0 above.
    bug-a-a-frozen-record-field-is-refused-by-overload-resolution-against-an-ansistring-parameter }
  if ((pTk = tyString) or (pTk = tyAnsiString)) and
     (TypeIsFrozenString(aTk) or (aTk = tyAnsiString) or (aTk = tyChar)) then
  begin Result := 1; Exit; end;

  { numeric widening between INTEGERS -- TypeIsMachineInt, which is the
    predicate that owns this set and says so in its own comment: "Boolean, Char,
    Pointer, Bool8 and UCS4Char are ordinals that do not take part in
    integer-vs-float overload ranking".

    THIS ARM USED TO ASK TypeIsOrdinal, WHICH ADMITS tyPointer AND tyBoolean,
    so an integer argument scored a "preferred conversion" against a parameter
    that is not a number at all. It then TIED with the genuine widening onto the
    integer overload, and the tie is broken by declaration order -- so whichever
    was written first won. Measured 2026-09-07 against fpc 3.2.2, one overload
    pair per row, the non-integer parameter declared FIRST and an `Integer`
    argument; fpc answers the LongInt overload on every row:

      param    pxx before   pxx after
      Pointer  Pointer      LongInt
      TCmp     TCmp         LongInt      (a procedural type is stored tyPointer)
      PChar    PChar        LongInt
      Boolean  Boolean      LongInt
      WideChar WideChar     LongInt
      UCS4Char UCS4Char     LongInt

    THE TICKET REPORTED ONE ROW. It named the procedural parameter and guessed
    at a third refinement beside the class-identity and pointer-element ones
    below; the mechanism is one line above them and covers six spellings, of
    which `Pointer` is the one real code hits. Swapping the declaration order
    flipped the answer, which is what said "tie", and a LongInt argument (an
    exact match, rank 0) already won -- so the defect needed an argument whose
    integer kind is not the parameter's.

    THE Boolean ROW ALSO MAKES THE RANKER AGREE WITH THE TYPE CHECKER. It is the
    one pair here that TypesCompatible refuses outright (`(pType <> tyBoolean)
    or (aType = tyBoolean)`, the fpjson CreateJSON(Boolean) incident), so it now
    falls to rank 3 and the candidate is removed -- the same answer the
    NON-overloaded path has always given. Measured: `procedure P(x: Boolean)`
    called with an Integer is refused today when it is the only candidate, and
    was SELECTED when a sibling made it an overload. The other five stay
    selectable at rank 2 (TypesCompatible says yes for any ordinal pair whose
    parameter is not Boolean), so nothing that compiles loses its only
    candidate; they simply stop beating an exact or widening match.
    bug-p-an-integer-argument-binds-a-procedural-overload-over-an-exact-integer-one }
  if TypeIsMachineInt(pTk) and TypeIsMachineInt(aTk) then
  begin Result := 1; Exit; end;

  if TypesCompatible(pTk, aTk) then begin Result := 2; Exit; end;
  Result := 3;
end;

function OverloadSignMiss(pTk, aTk: TTypeKind): Integer;
{ 1 when a machine-integer parameter and a machine-integer argument disagree
  about SIGNEDNESS, 0 otherwise. A TIE-BREAK, summed over the arguments and
  consulted only when two candidates score identically -- never a rank.

  It is not a rank on purpose. OverloadArgRank ties EVERY machine-int pair at
  1, and demoting a sign mismatch to 2 would sink it to the same level as
  "merely compatible", where it would tie with a Pointer or procedural
  parameter and reintroduce the six-row defect the TypeIsMachineInt arm above
  was written to close. The ranks that decide today keep deciding; this only
  replaces the tie-break that was there, which was DECLARATION ORDER.

  Measured 2026-09-09 against fpc 3.2.2, both declaration orders, arguments
  Byte/Word/Cardinal/Integer against an `Int64`/`QWord` overload pair: fpc is
  stable across the swap and picks by signedness on every row; pxx followed
  the swap on every row, through all three doors -- the free path (Phase 1c2
  in MatchProcCall, which gets the same rule as a strict sub-pass), the method
  path and the constructor path. The negative row was a wrong VALUE and not a
  preference: `Big(v: QWord)` declared first ran `-5 > 1000000` as TRUE.
  compat-pascal-overload-prefers-signed-for-an-unsigned-argument }
begin
  Result := 0;
  if TypeIsMachineInt(pTk) and TypeIsMachineInt(aTk) and
     (TypeSigned(pTk) <> TypeSigned(aTk)) then
    Result := 1;
end;

function HexDigitVal(c: Char): Integer;
begin
  if (c >= '0') and (c <= '9') then Result := Ord(c) - Ord('0')
  else if (c >= 'a') and (c <= 'f') then Result := Ord(c) - Ord('a') + 10
  else if (c >= 'A') and (c <= 'F') then Result := Ord(c) - Ord('A') + 10
  else Result := -1;
end;

function GuidLiteralBytes(const s: AnsiString): AnsiString;
{ the 16 bytes of a GUID in text, in the order ParseGuidLiteral describes; ''
  when it is none }
var hex: AnsiString; i: Integer; b: array[0..15] of Byte;
begin
  Result := '';
  hex := '';
  for i := 1 to Length(s) do
  begin
    if HexDigitVal(s[i]) >= 0 then hex := hex + s[i]
    else if (s[i] <> '{') and (s[i] <> '}') and (s[i] <> '-') then Exit;
  end;
  if Length(hex) <> 32 then Exit;
  for i := 0 to 15 do
    b[i] := Byte(HexDigitVal(hex[i * 2 + 1]) * 16 + HexDigitVal(hex[i * 2 + 2]));
  for i := 3 downto 0 do Result := Result + Chr(b[i]);
  Result := Result + Chr(b[5]) + Chr(b[4]) + Chr(b[7]) + Chr(b[6]);
  for i := 8 to 15 do Result := Result + Chr(b[i]);
end;

procedure ParseGuidLiteral(ci: Integer; const s: AnsiString);
{ Record an interface's `['{XXXXXXXX-XXXX-XXXX-XXXX-XXXXXXXXXXXX}']` as the 16 raw
  bytes in TGuid MEMORY order — D1 is a little-endian u32, D2/D3 little-endian u16,
  D4 the remaining 8 bytes in written order. That is what a runtime `TGuid` looks
  like in memory, so GetInterface can compare the compile-time blob against the
  caller's TGuid byte for byte with no marshalling.

  A malformed literal is ignored rather than an error: the GUID is optional, and a
  source that carries a broken one still compiled before this. }
var b: AnsiString; i: Integer;
begin
  b := GuidLiteralBytes(s);
  if b = '' then Exit;
  for i := 0 to 15 do UClsGuidB[ci * 16 + i] := Ord(b[i + 1]);
  UClsHasGuid[ci] := True;
end;

function InternGuidBlob(ci: Integer): Integer;
{ The 16 GUID bytes of interface `ci`, interned as a data blob, returning the
  string-table index -- AN_GUIDCONST's payload. Interning rather than emitting a
  fresh blob per mention means the same interface named twice costs one copy, and
  it reuses the one data-emission path that already exists.

  The bytes are already in TGuid MEMORY order (ParseGuidLiteral put them there so
  __pxxGetInterface can compare against a caller's TGuid without marshalling), so
  this is a straight byte-for-byte copy. }
var s: AnsiString; i: Integer;
begin
  s := '';
  for i := 0 to 15 do s := s + Chr(UClsGuidB[ci * 16 + i]);
  InternGuidBlob := InternStr(s);
end;

{ NilPy spells `TFoo.ClassName` as `Foo.__name__` — the CLASS-side counterpart of
  `type(x).__name__`, which already answers through the same RTTI name. Mapped to
  the Pascal op rather than given a second lowering, so the two spellings cannot
  drift apart. bug-n-pyexception-leaks-through-name-and-repr }
function MapNilPyClassRefOpName(const nm: AnsiString): AnsiString;
begin
  if isNilPy and (CaseEqual(nm, '__name__') or CaseEqual(nm, '__qualname__')) then
    MapNilPyClassRefOpName := 'ClassName'
  else
    MapNilPyClassRefOpName := nm;
end;

function IsMsgOpName(const nm: AnsiString): Boolean;
begin
  IsMsgOpName := IsPascalFrontend and (CaseEqual(nm, 'Dispatch') or CaseEqual(nm, 'DefaultHandler') or
                                       CaseEqual(nm, 'DispatchStr') or CaseEqual(nm, 'DefaultHandlerStr'));
end;

function MsgOpCall(pi, inst: Integer): Integer;
{ pi(inst, m) with the `(m)` still to be parsed }
var a1, a2: Integer;
begin
  Expect(tkLParen, '(');
  ParseExpr;
  a2 := AllocNode(AN_ARG);
  ASTLeft[a2] := CurASTNode;
  Expect(tkRParen, ')');
  a1 := AllocNode(AN_ARG);
  ASTLeft[a1] := inst;
  ASTRight[a1] := a2;
  a2 := AllocNode(AN_CALL);
  ASTIVal[a2] := pi;
  ASTTk[a2] := Ord(Procs[pi].RetType);
  ASTLeft[a2] := a1;
  MsgOpCall := a2;
end;

{ The class-reference operations FPC puts on TObject in System, so they are reached
  with no `uses`:

    x.ClassName       the class's name
    x.ClassType       the class itself, as a TClass    (instances only)
    x.InheritsFrom(C) is x's class C, or a descendant of it

  Each is a walk over the RTTI blob, and each takes both shapes x can have:

    an INSTANCE       -> blob is __pxxRttiOf(x)   ([[x+0] - 8])
    a CLASS REFERENCE -> blob IS the value        (a TClass value is the blob ptr)

  blobNode is that blob. Returns -1 when the builtin helpers are not linked, so the
  caller can fall through to its normal handling. }
function GenMakeClassRefOp(blobNode: Integer; const opRaw: AnsiString; var outTk: TTypeKind): Integer;
var pi, callNode, argSeq, argSeq2: Integer; op: AnsiString;
begin
  Result := -1;
  { x.Dispatch(m), x.DefaultHandler(m): on the instance the blob is of }
  if IsMsgOpName(opRaw) then
  begin
    if ASTKind[blobNode] <> AN_RTTIOF then Exit;
    if CaseEqual(opRaw, 'Dispatch') then pi := FindProc('PXXDispatch')
    else if CaseEqual(opRaw, 'DispatchStr') then pi := FindProc('PXXDispatchStr')
    else if CaseEqual(opRaw, 'DefaultHandlerStr') then pi := FindProc('PXXNoHandler')
    else pi := FindProc('PXXDefaultHandler');
    if pi < 0 then Exit;
    Result := MsgOpCall(pi, ASTLeft[blobNode]);
    outTk := tyInteger;
    Exit;
  end;
  { NilPy's `__name__` is ClassName — mapped here as well as in the predicate,
    so the two always agree about which names this handles. }
  op := MapNilPyClassRefOpName(opRaw);

  if CaseEqual(op, 'ClassType') then
  begin
    { ClassType IS the blob pointer -- no call at all, just a retype. }
    outTk := tyPointer;
    if CurTok.Kind = tkLParen then
    begin
      Next;
      Expect(tkRParen, ')');
    end;
    Result := blobNode;
    Exit;
  end;

  if CaseEqual(op, 'ClassName') then
  begin
    pi := FindProc('__pxxClassName');
    if pi < 0 then Exit;
    outTk := tyAnsiString;
  end
  else if CaseEqual(op, 'ClassParent') then
  begin
    { Answers a class reference, so outTk is tyPointer and ParseClassRefOpTail
      will happily chain further operations onto it --
      `d.ClassParent.ClassName`, which is the shape it is actually used in. }
    pi := FindProc('__pxxClassParent');
    if pi < 0 then Exit;
    outTk := tyPointer;
  end
  else if CaseEqual(op, 'InheritsFrom') then
  begin
    pi := FindProc('__pxxInheritsFrom');
    if pi < 0 then Exit;
    outTk := tyBoolean;
  end
  else if CaseEqual(op, 'UnitName') then
  begin
    { the blob's +96 word, which rtti_emit writes from UClsUnitIdx (and stamps
      'System' for TObject, matching FPC). Same one-field shape as ClassName
      and InstanceSize -- the value is emitted, this is only the accessor.
      feature-pascal-builtin-tobject-class }
    pi := FindProc('__pxxUnitName');
    if pi < 0 then Exit;
    outTk := tyAnsiString;
  end
  else if isNilPy and CaseEqual(op, '__module__') then
  begin
    { the same word as Python names modules }
    pi := FindProc('PyClsModule');
    if pi < 0 then Exit;
    outTk := tyAnsiString;
  end
  else if CaseEqual(op, 'ClassInfo') then
  begin
    { the blob's +104 word: the typinfo facade's PTypeInfo header, which
      rtti_emit back-links after EmitTypeInfoHeaders. Same one-field shape as
      UnitName -- the value is emitted, this is only the accessor.
      outTk is tyPointer because that is FPC's signature and because the two
      things callers do with it -- compare it to TypeInfo(T), or cast it to
      PTypeInfo and walk it -- both want an untyped pointer.
      feature-a-classinfo-returns-the-typinfo-header }
    pi := FindProc('__pxxClassInfo');
    if pi < 0 then Exit;
    outTk := tyPointer;
  end
  else if CaseEqual(op, 'InstanceSize') then
  begin
    { the blob's +16 word, which rtti_emit has always written }
    pi := FindProc('__pxxInstanceSize');
    if pi < 0 then Exit;
    outTk := tyInt64;
  end
  else if CaseEqual(op, 'ClassNameIs') then
  begin
    pi := FindProc('__pxxClassNameIs');
    if pi < 0 then Exit;
    outTk := tyBoolean;
  end
  else if PasSourceNow and CaseEqual(op, 'MethodAddress') then
  begin
    { bug-p-methodaddress-without-an-object-in-front-is-refused }
    pi := FindProc('__pxxClassMethodAddress');
    if pi < 0 then Exit;
    outTk := tyPointer;
  end
  else if PasSourceNow and CaseEqual(op, 'MethodName') then
  begin
    pi := FindProc('__pxxClassMethodName');
    if pi < 0 then Exit;
    outTk := tyAnsiString;
  end
  else
    Exit;

  callNode := AllocNode(AN_CALL);
  ASTIVal[callNode] := pi;
  ASTTk[callNode] := Ord(Procs[pi].RetType);
  argSeq := AllocNode(AN_ARG);
  ASTLeft[argSeq] := blobNode;
  ASTLeft[callNode] := argSeq;

  if CaseEqual(op, 'InheritsFrom') or CaseEqual(op, 'ClassNameIs') or
     CaseEqual(op, 'MethodAddress') or CaseEqual(op, 'MethodName') then
  begin
    { the one argument: a class reference (blob pointer) for InheritsFrom, a
      string for ClassNameIs. Same shape, so the same arm builds it. }
    Expect(tkLParen, '(');
    ParseExpr;
    argSeq2 := AllocNode(AN_ARG);
    ASTLeft[argSeq2] := CurASTNode;
    ASTRight[argSeq] := argSeq2;
    Expect(tkRParen, ')');
  end
  else if CurTok.Kind = tkLParen then
  begin
    { FPC allows both `x.ClassName` and `x.ClassName()`. }
    Next;
    Expect(tkRParen, ')');
  end;

  Result := callNode;
  { a nested NilPy class is registered under its __qualname__; its __name__ is
    what follows the last dot }
  if isNilPy and CaseEqual(opRaw, '__name__') and (FindProc('PyQualTail') >= 0) then
  begin
    Result := AllocNode(AN_CALL);
    ASTIVal[Result] := FindProc('PyQualTail');
    ASTTk[Result] := Ord(tyAnsiString);
    ASTLeft[Result] := AllocNode(AN_ARG);
    ASTLeft[ASTLeft[Result]] := callNode;
    ASTRight[ASTLeft[Result]] := -1;
    ASTRight[Result] := -1;
  end;
end;

{ True for the names GenMakeClassRefOp handles. }
function IsClassRefOpName(const nm: AnsiString): Boolean;
var m: AnsiString;
begin
  m := MapNilPyClassRefOpName(nm);
  if isNilPy and NilPyUserCode and (m = nm) then
  begin
    { an attribute of a Python class may well be called `classname` }
    IsClassRefOpName := False;
    Exit;
  end;
  IsClassRefOpName := CaseEqual(m, 'ClassName') or CaseEqual(m, 'ClassType') or
                      CaseEqual(m, 'InheritsFrom') or CaseEqual(m, 'ClassParent') or
                      CaseEqual(m, 'InstanceSize') or CaseEqual(m, 'ClassNameIs') or
                      CaseEqual(m, 'UnitName') or CaseEqual(m, 'ClassInfo') or IsMsgOpName(nm) or
                      PasSourceNow and
                      (CaseEqual(m, 'MethodAddress') or CaseEqual(m, 'MethodName'));
end;

{ The class RTTI blob of an INSTANCE expression. An IR node, not a builtin call:
  `obj.ClassMethod(...)` has to pass the instance's RUNTIME class as Self, and NOTHING
  in the token stream predicts such a call, so the token pre-scan cannot know to pull
  the builtin unit for it. It is two loads either way. }
function GenMakeRttiOfCall(objNode: Integer): Integer;
var n: Integer;
begin
  n := AllocNode(AN_RTTIOF);
  ASTLeft[n] := objNode;
  ASTTk[n] := Ord(tyPointer);
  Result := n;
end;

{ Chain further class-reference operations onto one that just produced a TClass.

  `E.ClassType.InheritsFrom(AExceptionClass)` (fpcunit) is the case: ClassType yields
  a class reference, and the next selector applies to THAT, not to E. Only a
  class-reference result (tyPointer, i.e. ClassType) can carry a tail -- ClassName
  gives a string and InheritsFrom a Boolean, and neither takes these selectors. }
function ParseClassRefOpTail(node: Integer; var outTk: TTypeKind): Integer;
var nm: AnsiString; nxt: Integer;
begin
  Result := node;
  while (outTk = tyPointer) and (CurTok.Kind = tkDot) and
        (Tokens[TokPos].Kind = tkIdent) and IsClassRefOpName(GetTokenStr(TokPos)) do
  begin
    Next;                 { consume '.' -- CurTok is now the operation name }
    nm := CurTok.SVal;
    Next;                 { consume the operation name }
    nxt := GenMakeClassRefOp(Result, nm, outTk);
    if nxt < 0 then Exit;
    Result := nxt;
  end;
  if (outTk = tyPointer) and (CurTok.Kind = tkDot) and (Tokens[TokPos].Kind = tkIdent) and
     PasSourceNow and TokenCaseEqual(TokPos, 'Create') then
  begin
    Next;
    Next;
    BareTClassCreate(Result, 'Create', outTk);
  end;
end;

{ Build a call to a STATIC (class) method, given the node that supplies its Self --
  the metaclass. CurTok is on the token AFTER the method name; an argument list, if
  present, is parsed here. Mirrors the qualified `TA.M(...)` block, which is the same
  call with the class named explicitly.

  Used for the BARE, unqualified form inside a method body, where the receiver is
  implicit:
    in a CLASS method    Self already IS the metaclass -> pass it straight through,
                         so `TMyTest.Suite` reaches TAssert.Suite with Self = TMyTest
                         and the class propagates down the chain;
    in an INSTANCE method the runtime class of Self -> __pxxRttiOf(Self). }
{ Walk a surplus argument tail to the `)` that closes THIS call, counting
  nested parens so a surplus that is itself a call (`P(1, Q(2), 3)`) does not
  stop at Q's. Lifted out of ExpectCallRParen because a caller that has ALREADY
  reported the arity itself still needs the resync: without it the parser is
  left on a comma and Expect(tkRParen) adds a second, differently-worded
  diagnostic for one mistake. See the bare implicit-Self site in
  pasparser_stmt.inc, which is its only other caller and says why. }
procedure SkipSurplusCallArgTail;
var depth: Integer;
begin
  depth := 0;
  while CurTok.Kind <> tkEOF do
  begin
    if CurTok.Kind = tkLParen then Inc(depth)
    else if CurTok.Kind = tkRParen then
    begin
      if depth = 0 then Break;
      Dec(depth);
    end;
    Next;
  end;
end;

{ Close a METHOD call's argument list, reporting a surplus instead of dying on
  the paren.

  Every method-argument loop in the Pascal frontend is INDEX-DRIVEN: it parses
  exactly as many arguments as the method declares and then Expects `)`. So
  `c.M(1, 2)` on a parameterless M died as `Expected: ), but got:` pointing at
  the comma — a SYNTAX diagnostic for an ARITY mistake, and a halt, so nothing
  else in the file was reported. The plain-routine call path has said "no
  overload of X matches these arguments" and recovered since slice 3; the method
  paths could not even name the problem.

  There are SEVEN copies of that loop (pasparser_call, four in pasparser_lval,
  two in pasparser_expr), which is exactly why this is a shared tail and not a
  seventh hand-written guard — the copy is what stays broken
  (devdocs/dev/normalise-dont-special-case.md).

  Swallowing the surplus lands the parser after the `)` where a good call would
  have left it, so there is nothing to resync. Nothing reaches codegen: the
  driver halts on ErrCount before any emission.
  feature-a-error-does-not-halt-so-a-parse-can-be-speculative }
procedure ExpectCallRParen(mpi: Integer; lastArg: Integer);
var absorbed: Boolean;
begin
  { An elided `array of const` tail is absorbed HERE rather than in each of the
    seven argument loops, for the same reason this tail is shared at all: the
    copy is what stays broken. lastArg is the loop's final AN_ARG (-1 where the
    caller has no meaningful one); AbsorbVariadicTailArgs re-homes its payload
    into a TVarRec vector and consumes the surplus, after which CurTok is `)`
    and the error below correctly does not fire.
    feature-writeln-as-library, method slice. }
  { Called UNCONDITIONALLY, not only when a surplus is visible. The
    single-element case `g.D('only')` leaves CurTok sitting on `)` -- there is
    nothing surplus about it -- and gating on `<> tkRParen` is exactly how the
    first cut of this silently kept that call crashing. The helper does its own
    (cheap) refusal: it exits unless the callee's LAST parameter is
    `array of const`. }
  absorbed := AbsorbVariadicTailArgs(mpi, lastArg);
  if (not absorbed) and (CurTok.Kind <> tkRParen) and
     (mpi >= 0) and (mpi < ProcCount) then
  begin
    { AN ARITY MESSAGE FOR AN ARGUMENT THAT WAS CUT SHORT NAMES A RULE THE
      SOURCE IS NOT BREAKING. This tail fires whenever the index-driven loop
      above has parsed its declared number of arguments and CurTok is not `)`,
      and there are two ways to arrive: a genuine SURPLUS, which starts at a
      comma, and a last argument the loop stopped reading, which stops at an
      OPERATOR. `o.Bump(a + b)` on `var r: array of LongInt` reported "wrong
      number of parameters" for a call that passes exactly one -- the by-ref arm
      parsed `a` as a bare lvalue and left the `+` sitting here.

      The refusal itself is right and stays: a `var`/`out` parameter binds a
      VARIABLE, and fpc 3.2.2 accepts `o.Bump(a + b)` by writing into a
      temporary the caller never sees, which is a divergence nobody should want
      us to copy. Only the wording was wrong.

      Written in the SHARED tail rather than in the seven argument loops, for
      the same reason the tail exists at all.
      bug-p-a-bracket-at-the-head-of-an-argument-cannot-be-an-operators-left-operand }
    if CurTok.Kind in [tkPlus, tkMinus, tkStar, tkSlash, tkDiv, tkMod,
                       tkAnd, tkOr, tkXor, tkShl, tkSymDiff, tkPow,
                       tkEq, tkNeq, tkLt, tkLe, tkGt, tkGe] then
      ErrorRecover('an argument to ' + Procs[mpi].Name
        + ' was read as a bare variable and stops at an operator: a `var`/`out`'
        + ' parameter binds a VARIABLE, not an expression')
    else
      ErrorRecover('wrong number of parameters in call to ' + Procs[mpi].Name);
    SkipSurplusCallArgTail;
  end;
  Expect(tkRParen, ')');
end;

{ THE ONE ARGUMENT LOOP FOR A BARE IMPLICIT-SELF CALL -- `Log(...)` written
  inside a sibling method of the class that declares Log, with no receiver.

  There were TWO hand-rolled copies of this loop, one in the STATEMENT parser
  and one in the expression parser's factor, and between them five doors were
  found missing, one at a time, by five different sessions:

    `[...]` is an open array here, not a set   bug-p-an-array-of-const-literal-is-a-set-at-a-bare-self-method-call
    a bare method NAME is a reference          bug-p-a-bare-method-name-in-argument-position-is-called-instead-of-referenced
    the arity is checked at all                bug-p-a-bare-method-call-inside-its-own-class-ignores-arity
    an elided `array of const` tail is absorbed bug-p-a-bare-variadic-method-call-segfaults-where-the-bracketed-spelling-works
    empty parens against a required parameter  bug-p-empty-parens-at-a-bare-method-call-reads-a-garbage-argument

  EVERY ONE OF THOSE WAS FIXED IN THE STATEMENT COPY ONLY, and the expression
  copy still had none of them -- `Desc(['a', 1])` answered n=0 there because the
  bracket was read as a set, `Desc('a', 1)` segfaulted, `Req(1, 2, 3)` against a
  one-parameter method was accepted and returned 3, and `Req()` read garbage.
  Not four bugs: one loop that was never given the fixes. Each of those five
  fix comments ends with some version of *every other call path asks; this one
  hand-rolled its loop and asked nothing*, and being able to write that five
  times is the argument for this routine rather than for a sixth patch.
  bug-p-the-bare-self-call-in-expression-position-has-none-of-the-doors

  Called with CurTok just past the `(`; consumes the `)`. mai is in/out because
  a caller may already have filled slots, and counts from 1 because parameter 0
  is the implicit Self -- so it IS the callee slot each argument fills, which is
  what the bracket door needs to ask its question.

  TWO OF THREE ARMS, AND THE THIRD IS NAMED HERE ON PURPOSE. The record-static
  call arm is a separate hand-rolled copy with the same omissions and this
  routine cannot reach it: measured by frankS at fd01b434e7ff,
  `TR.One(1, 2, 3)` against a one-parameter `static` gives 3 and `TR.One()`
  gives 12 -- uninitialised memory, exit 0, no diagnostic. Its Self handling
  genuinely differs (UMthNoSelf, a lifted record temp, or a -1 self), so it is
  not a substitution into this routine. Written down rather than left implicit
  because the whole reason this routine exists is that the class kept closing
  on paper while a copy kept its holes, five times running.
  bug-p-the-record-static-call-arm-is-a-third-hand-rolled-argument-loop

  arityAlreadyReported is the caller's pre-check verdict, and it does two
  things: it suppresses the empty-parens arm (a too-few call the pre-check
  already named) and it routes the tail past ExpectCallRParen's own arity
  report (a surplus the pre-check already named). ONE MISTAKE, ONE DIAGNOSTIC:
  the pre-check catches BOTH directions and the shared tail structurally cannot
  see the too-few one, so the pre-check is the site's single arity authority
  and all that is owed here is the resync. }
procedure ParseSharedCallArgs(mpi: Integer; const calleeName: AnsiString;
                              callNode: Integer; var lastArg: Integer;
                              var mai: Integer;
                              arityAlreadyReported: Boolean;
                              selfBase: Integer);
var argSeq, entryLastArg: Integer;

  { THE ARGUMENT CHAIN CAN BE EMPTY, which is the one structural difference
    between the implicit-Self arms and the record-static one. A `static` method
    has no Self, so there is no head AN_ARG to hang the chain off and the FIRST
    argument goes into ASTLeft[callNode] -- the empty-chain convention
    GenMakeStaticMethodCall already speaks, and the reason lastArg is allowed to
    arrive as -1. Written once here rather than as an `if` at each append. }
  procedure AppendArg(argSeq: Integer);
  begin
    if lastArg < 0 then ASTLeft[callNode] := argSeq
    else ASTRight[lastArg] := argSeq;
    lastArg := argSeq;
  end;

begin
  entryLastArg := lastArg;
  if (CurTok.Kind = tkRParen) and (not arityAlreadyReported) then
    ApplyEmptyCallParens(mpi, calleeName, callNode, lastArg, mai, selfBase);
  { NilPy `d.update(**e)` / `dict(a=1)`: this callee's keywords are dict KEYS,
    so the whole run is one argument. Inert outside NilPy -- PyKwDictArgsHere
    is guarded on isNilPy, which is why it can live in the shared routine
    rather than at the one caller that used to ask it. }
  if PyKwDictArgsHere(mpi) then
  begin
    argSeq := AllocNode(AN_ARG);
    ASTLeft[argSeq] := PyBuildKeywordDictHere;
    ASTIVal[argSeq] := 0;
    AppendArg(argSeq);
    Inc(mai);
  end;
  { BOUNDED at the declared parameter count, like every other method-argument
    loop in the frontend rather than swallowing to the `)`. The one shape that
    legitimately passes MORE arguments than the signature has is variadic
    bracket-elision, and it is the shared tail below that absorbs it. }
  while (CurTok.Kind <> tkRParen) and
        ((mpi < 0) or (mai < Procs[mpi].ParamCount)) do
  begin
    { THE BRACKET DOOR: `[...]` at an argument position is a SET to ParseExpr
      and an `array of const` / open-array LITERAL to the callee, and only the
      parameter can say which. THE REFUSAL IS THE LUCKY CASE -- `['#0']` is two
      characters and could not be a set, so it was diagnosed; `['x']` is a legal
      single-character set, so it COMPILED and the callee read a Length off a
      set. Any single-char or integer element has that shape. }
    argSeq := TryParseBracketArgForSlot(mpi, mai);
    if argSeq >= 0 then CurASTNode := argSeq
    else
    begin
      { THE BARE-METHOD-NAME DOOR: `Take(HashIt)` against a method-pointer
        parameter must OFFER the reference reading. Without it ParseExpr takes
        the bare name under call-first precedence and hands the callee a
        LongInt. It looked like a lowering bug because the overload PROBES do
        ask, so a methodref really was built and really did decide the match --
        and was then discarded with the probe while this loop re-parsed the
        argument as a call. The verdict came from one reading and the tree from
        another. }
      argSeq := TryDelphiBareProcArg;
      if argSeq >= 0 then CurASTNode := argSeq else ParseExpr;
    end;
    CurASTNode := ImplicitOpArgNode(mpi, mai, CurASTNode);
    CoerceCharLitArg(mpi, mai, CurASTNode);
    argSeq := AllocNode(AN_ARG);
    ASTLeft[argSeq] := CurASTNode;
    AppendArg(argSeq);
    Inc(mai);
    { THE COMMA IS LEFT IN PLACE ONCE THE DECLARED SLOTS ARE FULL, and that is
      load-bearing rather than tidy: AbsorbVariadicTailArgs reads
      `while CurTok.Kind = tkComma`, so eating it here would leave the tail
      standing on the first surplus EXPRESSION, wrap element 0 only, and then
      report an arity error for the one call shape the extension exists to
      accept. }
    if (CurTok.Kind = tkComma) and
       ((mpi < 0) or (mai < Procs[mpi].ParamCount)) then Next;
  end;
  if arityAlreadyReported then
  begin
    SkipSurplusCallArgTail;
    Expect(tkRParen, ')');
  end
  else if lastArg = entryLastArg then
    { EMPTY PARENS, and handing THAT to the absorber wraps the implicit SELF
      POINTER as element 0: `Desc()` against `Desc(const a: array of const)`
      printed n=1 with a garbage element. -1 is the absorber's own "no
      meaningful last argument" convention. }
    ExpectCallRParen(mpi, -1)
  else
    ExpectCallRParen(mpi, lastArg);
  { the lowering fills the trailing defaults of a plain call, not of a virtual one
    bug-p-a-bare-virtual-method-call-loses-its-default-arguments }
  if (not arityAlreadyReported) and (not PyExprMode) and (mpi >= 0) and
     (ASTKind[callNode] = AN_VIRTUAL_CALL) and (mai < Procs[mpi].ParamCount) then
    if ParamsDefaultedFrom(mpi, mai) then
      FillDefaultArgs(mpi, mai, callNode, lastArg);
end;

function GenMakeStaticMethodCall(mpi: Integer; selfNode: Integer): Integer;
var callNode, lastArg, argSeq, exprNode, argIdx, ai, selfBase: Integer;
    mkw, kwHead, kwCount: Integer;
    brkArg: Integer;   { the shared bracket door's result -- see the delegation below }
begin
  callNode := AllocNode(AN_CALL);
  ASTIVal[callNode] := mpi;
  ASTTk[callNode] := Ord(Procs[mpi].RetType);
  { A VIRTUAL class method dispatches on the RUNTIME class, exactly as an instance one does:
    fpjson's `class function JSONType: TJSONType; virtual;` is read through a TJSONData
    reference and must answer for the object actually there. Self is the metaclass, so the
    VMT comes from the blob rather than from [Self+0] -- see AN_CLASS_VIRTUAL_CALL. }
  if GenVirtSlot >= 0 then
  begin
    ASTKind[callNode] := AN_CLASS_VIRTUAL_CALL;
    ASTSOffset[callNode] := GenVirtSlot;
  end;
  GenVirtSlot := -1;   { consumed: never leaks into the next call built }

  { A `static` method has NO Self, so there is no head argument to hang the
    chain off and parameter 0 is a REAL parameter. `selfNode = -1` is the
    caller's way of saying so and `lastArg = -1` is the empty-chain convention
    FillDefaultArgs already speaks. One place, because the alternative is
    correcting seven call sites that each build a metaclass argument by hand.
    bug-p-a-static-class-functions-address-carries-a-hidden-self }
  if ProcNoSelf[mpi] then selfNode := -1;
  if selfNode >= 0 then
  begin
    selfBase := 1;
    argSeq := AllocNode(AN_ARG);
    ASTLeft[argSeq] := selfNode;
    ASTLeft[callNode] := argSeq;
    lastArg := argSeq;
  end
  else
  begin
    selfBase := 0;
    ASTLeft[callNode] := -1;
    lastArg := -1;
  end;

  if CurTok.Kind = tkLParen then
  begin
    Next;
    { Nil Python: `C.st(1, 2)` into a static or class method that collects }
    if PyExprMode and (selfBase = 1) and
       ((ProcPyStarIdx[mpi] >= 0) or (ProcPyKwIdx[mpi] >= 0)) then
    begin
      ai := 1;
      PyParseStarMethodArgs(mpi, callNode, lastArg, ai);
      Expect(tkRParen, ')');
      Result := callNode;
      Exit;
    end;
    ai := selfBase;             { param 0 is Self -- unless the method is static }
    { `obj.F()` -- EMPTY parens on a method whose parameters ALL have defaults. FPC accepts
      it (it is the ordinary way to call `FormatJSON()` in fcl-json's own test suite); the
      loop below would hand the `)` to ParseExpr and report "expected expression". A method
      with no parameters at all already worked, because the loop simply never ran. }
    if CurTok.Kind = tkRParen then
    begin
      if (Procs[mpi].ParamCount > selfBase) and CanFillDefaultsFrom(mpi, selfBase) then
        FillDefaultArgs(mpi, selfBase, callNode, lastArg);
      ai := Procs[mpi].ParamCount;    { nothing to parse; Expect(tkRParen) below consumes it }
    end;
    while ai <= Procs[mpi].ParamCount - 1 do
    begin
      { An `array of const` argument written as a LITERAL -- `DoError(msg, ['Nil', x])`
        (fpjson) -- and an open-array scalar literal. Without these the '[' is parsed as a
        SET and dies on "set item must be one character". The plain-routine call path has
        always checked for them; the method paths did not. }
      { `Base.st(1, b=7)` — a KEYWORD argument to a STATIC method reached
        through the class name. This loop is index-driven and interleaves
        FillDefaultArgs as it goes, which is why the keyword pair
        PyKwArgIndex/PyBindKwArgs was not simply bolted on when the INSTANCE
        shape got it: the two mechanisms would both claim the holes. So a
        keyword switches this call to the chain-driven discipline — tag the arg
        with its parameter index, stop at `)`, and let PyBindKwArgs do the
        reordering and hole-filling it already does for five other call sites.
        The no-keyword path below is untouched, and PyKwArgIndex returns 0
        unless isNilPy, so every Pascal call through here is byte-identical.
        bug-nilpy-a-static-method-called-on-the-class-takes-no-keyword-arguments }
      mkw := PyKwArgIndex(mpi, 1);
      { THE BRACKET DOOR, DELEGATED. `[...]` at an argument position is a SET to
        the grammar and an open-array / array-of-const LITERAL to the callee, and
        only the PARAMETER can say which. This arm used to ask that question by
        hand; TryParseBracketArgForSlot (pasparser_lval.inc) is the same two arms
        and is now the only place they are written.
        bug-p-the-bracket-argument-door-is-hand-written-at-every-call-path }
      brkArg := TryParseBracketArgForSlot(mpi, ai);
      if brkArg >= 0 then
        exprNode := brkArg
      else if Procs[mpi].Params[ai].IsRef or Procs[mpi].Params[ai].IsArray then
      begin
        { `T.check(3, int)`: a name that is no variable is a value; and which of
          the names of all modules it is, the expression parser knows }
        if PyExprMode or ByRefArgStartsExpression(ParamBindsAnExpression(mpi, ai)) or
           isNilPy and (NamedSym(CurTok.SVal) < 0) then
        begin
          { Python's operators: `C.st(1, v & 7)` }
          if PyExprMode then ParseArgExpr else ParseExpr;
          exprNode := CurASTNode;
        end
        else
        begin
          argIdx := NamedSym(CurTok.SVal); Next;
          exprNode := ParseLValueAST(argIdx, TokPos - 2);
        end;
      end
      else
      begin
        if PyExprMode then ParseArgExpr else ParseExpr;
        exprNode := CurASTNode;
      end;
      SetLitCheckArg(exprNode, mpi, ai);
      exprNode := ImplicitOpArgNode(mpi, ai, exprNode);
      CoerceCharLitArg(mpi, ai, exprNode);
      argSeq := AllocNode(AN_ARG);
      ASTLeft[argSeq] := exprNode;
      ASTIVal[argSeq] := mkw;
      if lastArg = -1 then ASTLeft[callNode] := argSeq
      else ASTRight[lastArg] := argSeq;
      lastArg := argSeq;
      if mkw <> 0 then
      begin
        if CurTok.Kind = tkRParen then Break;
        Expect(tkComma, ',');
        Inc(ai);
        Continue;
      end;
      if (ai < Procs[mpi].ParamCount - 1) and CanFillDefaultsFrom(mpi, ai + 1) then
      begin
        FillDefaultArgs(mpi, ai + 1, callNode, lastArg);
        ai := Procs[mpi].ParamCount - 1;
      end
      else if ai < Procs[mpi].ParamCount - 1 then Expect(tkComma, ',');
      Inc(ai);
    end;
    ExpectCallRParen(mpi, lastArg);
    { The chain starts at the SELF argument, exactly as the instance path hands
      it over — PyKwArgIndex returns the ABSOLUTE parameter index, and self is
      parameter 0, so the two agree without an offset. A no-keyword chain is
      returned untouched (PyBindKwArgs exits on its own first test). }
    kwHead := ASTLeft[callNode];
    kwCount := 0;
    PyBindKwArgs(mpi, kwHead, lastArg, kwCount);
    ASTLeft[callNode] := kwHead;
  end
  else if CanFillDefaultsFrom(mpi, selfBase) or
          { `c.Show;`: only a direct call gets its defaults while lowering
            bug-p-a-virtual-method-called-without-parentheses-in-a-with-gets-no-defaults }
          (PasSourceNow and (ASTKind[callNode] = AN_CLASS_VIRTUAL_CALL) and
           ParamsDefaultedFrom(mpi, selfBase)) then
    FillDefaultArgs(mpi, selfBase, callNode, lastArg)
  else
    CheckMethodCallArity(mpi);

  Result := callNode;
end;

{ The metaclass to pass as Self for a BARE static-method call in the CURRENT body.
  -1 when there is no enclosing method. }
function GenMakeImplicitMetaclass: Integer;
var selfIdx, selfNode: Integer;
begin
  Result := -1;
  if CurProc < 0 then Exit;
  if ProcNoSelf[CurProc] and (CurMethClass >= REC_UCLASS_BASE) then
  begin
    { a `static` method or a class constructor: no Self, so the class itself, as
      in fpc. Its first parameter used to be taken for Self. }
    if UClsIsRecord[CurMethClass - REC_UCLASS_BASE] then Exit;
    Result := AllocNode(AN_CLASSREF);
    ASTIVal[Result] := CurMethClass - REC_UCLASS_BASE;
    ASTTk[Result] := Ord(tyPointer);
    Exit;
  end;
  { in a routine nested in a class method Self is a captured variable }
  selfIdx := -1;
  if PasSourceNow and (CurSelfClass < REC_UCLASS_BASE) and (Pos('.', Procs[CurProc].Name) = 0) then
    selfIdx := FindSym('Self')
  else if Procs[CurProc].ParamCount > 0 then
    selfIdx := Procs[CurProc].Params[0].SymIdx;
  if selfIdx < 0 then Exit;
  selfNode := AllocNode(AN_IDENT);
  ASTIVal[selfNode] := selfIdx;
  ASTTk[selfNode] := Ord(Syms[selfIdx].TypeKind);
  if CurSelfClass >= REC_UCLASS_BASE then
    { an INSTANCE method: Self is the object -- take its RUNTIME class }
    Result := GenMakeRttiOfCall(selfNode)
  else
    { a CLASS method: Self already IS the metaclass }
    Result := selfNode;
end;

{ Is this bare identifier a value of CLASS-REFERENCE type (a TClass variable, param,
  or a field of the enclosing class)? A class reference is tyPointer whose element is
  tyClass -- the shape TClass, a metaclass Self, and ClassType all carry. Used to spot
  `E is <classref>`, where the class is a runtime value rather than a name. }
function IdentIsClassRefValue(const nm: AnsiString): Boolean;
var si, fi: Integer;
begin
  IdentIsClassRefValue := False;
  si := FindSym(nm);
  if si >= 0 then
  begin
    if (Syms[si].TypeKind = tyPointer) and (Syms[si].PtrElemTk = tyClass) then
    begin
      IdentIsClassRefValue := True;
      Exit;
    end;
    if (Syms[si].TypeKind = tyClass) and (Syms[si].RecName = REC_NONE) then
    begin
      IdentIsClassRefValue := True;
      Exit;
    end;
    Exit;   { a symbol of some other type shadows -- `is` is not an operator here }
  end;
  if (CurProc >= 0) and (CurMethClass >= REC_UCLASS_BASE) then
  begin
    fi := FindUField(CurMethClass - REC_UCLASS_BASE, nm);
    if fi >= 0 then
    begin
      { a class-reference FIELD carries the same "class with no concrete class id"
        shape, whether it is recorded as a pointer-to-class or a bare class }
      if (UFldTk[fi] = Ord(tyPointer)) and (UFldPtrElemTk[fi] = Ord(tyClass)) then
        IdentIsClassRefValue := True
      else if (UFldTk[fi] = Ord(tyClass)) and (UFldRec_[fi] = REC_NONE) then
        IdentIsClassRefValue := True;
    end;
  end;
end;

function SupportsIsBuiltinHere(pi: Integer): Boolean;
{ `Supports(x, IFoo ...)`, TokPos at the '(', IFoo the name of an interface type;
  SysUtils has routines for a GUID that is no such name.
  bug-p-supports-of-a-class-answers-false }
var i, d, ci: Integer;
begin
  SupportsIsBuiltinHere := pi < 0;
  if pi < 0 then Exit;
  if ProcUnitIdx[pi] < 0 then Exit;
  if not CaseEqual(Strs[ProcUnitIdx[pi]].Text, 'sysutils') then Exit;
  i := TokPos + 1; d := 0;
  while (i < TokCount) and not ((d = 0) and (Tokens[i].Kind = tkComma)) do
  begin
    if Tokens[i].Kind in [tkLParen, tkLBrack] then Inc(d)
    else if Tokens[i].Kind in [tkRParen, tkRBrack] then Dec(d);
    if d < 0 then Exit;
    Inc(i);
  end;
  if i + 2 >= TokCount then Exit;
  if (Tokens[i + 1].Kind <> tkIdent) or not (Tokens[i + 2].Kind in [tkRParen, tkComma]) then Exit;
  ci := FindUClass(GetTokenStr(i + 1));
  if ci >= 0 then SupportsIsBuiltinHere := UClsIsInterface[ci];
end;

{ The lookup that fills `target`: a variable of a COM interface type releases
  what it held, anything else (an untyped out parameter, a Pointer) may hold
  garbage. feature-a-getinterface-refcounting }
function GetInterfaceProcFor(target: Integer): Integer;
var rec: Integer;
begin
  Result := FindProc('__pxxGetInterface');
  rec := ResolveNodeRec(target);
  if (rec >= REC_UCLASS_BASE) and (rec - REC_UCLASS_BASE < UClsCount) and
     UClsIsInterface[rec - REC_UCLASS_BASE] and UClsIsComInterface[rec - REC_UCLASS_BASE] and
     (FindProc('__pxxGetInterfaceVar') >= 0) then
    Result := FindProc('__pxxGetInterfaceVar');
end;

function GenMakeGetInterfaceCall(objNode: Integer): Integer;
{ Rewrite `<obj>.GetInterface(IID, Obj)` (and the bare, implicit-Self form) to
  __pxxGetInterface(<obj>, @IID, @Obj). CurTok must be on the '('.

  Both arguments go by ADDRESS. An AN_ADDR over a by-ref parameter auto-derefs in
  IRLowerAddress and yields the CALLER's address, so this is correct whether the
  argument is a plain variable (`var o: IFoo; obj.GetInterface(g, o)`) or an untyped
  `out` parameter being forwarded — which is exactly testutils' shape:

      function TNoRefCountObject.QueryInterface(constref IID: TGUID; out Obj): HResult;
      begin
        if GetInterface(IID, Obj) then ...

  Returns -1 when the builtin helper is not linked, so the caller can fall through
  to its normal "no such method" handling. }
var
  pi, callNode, a1, a2, addr1, addr2: Integer;
begin
  Result := -1;
  pi := FindProc('__pxxGetInterface');
  if pi < 0 then Exit;

  Expect(tkLParen, '(');

  callNode := AllocNode(AN_CALL);
  ASTIVal[callNode] := pi;
  ASTTk[callNode] := Ord(Procs[pi].RetType);

  a1 := AllocNode(AN_ARG);            { arg 0 = the instance }
  ASTLeft[a1] := objNode;
  ASTLeft[callNode] := a1;

  ParseExpr;                          { IID }
  { the text of a GUID; bug-p-getinterface-refuses-a-guid-as-text }
  if IsConstStrLitNode(CurASTNode) and (GuidLiteralBytes(ConstStrLitValue(CurASTNode)) <> '') then
  begin
    a2 := InternStr(GuidLiteralBytes(ConstStrLitValue(CurASTNode)));
    CurASTNode := AllocNode(AN_GUIDCONST);
    ASTIVal[CurASTNode] := a2;
    ASTTk[CurASTNode] := Ord(tyRecord);
  end;
  addr1 := AllocNode(AN_ADDR);
  ASTLeft[addr1] := CurASTNode;
  ASTTk[addr1] := Ord(tyPointer);
  a2 := AllocNode(AN_ARG);
  ASTLeft[a2] := addr1;
  ASTRight[a1] := a2;

  Expect(tkComma, ',');

  ParseExpr;                          { Obj }
  ASTIVal[callNode] := GetInterfaceProcFor(CurASTNode);
  addr2 := AllocNode(AN_ADDR);
  ASTLeft[addr2] := CurASTNode;
  ASTTk[addr2] := Ord(tyPointer);
  a1 := AllocNode(AN_ARG);
  ASTLeft[a1] := addr2;
  ASTRight[a2] := a1;

  Expect(tkRParen, ')');
  Result := callNode;
end;

procedure EmitMainBodyIntfTempRelease;
{ Release the COM-interface `as`-cast temps materialised in the MAIN program body
  (skGlobal, AddRef'd on creation by IRMaterializeIntfCast) at program exit. FPC
  keeps such an expression temp alive to end-of-main, so its object is destroyed
  AFTER the last body statement — not early when the source `iwX := nil` drops the
  global var's reference. pxx modelled the temp as a plain skGlobal alias (no
  retain, no release), so the object died at `iwX := nil` and the differential
  oracle saw a wrong exit checksum (bug-pascal-mainbody-ascast-temp-finalization
  -timing). Emitted after the main body, before EmitExit; PXXIntfRelease is
  nil-safe, so an as-cast whose branch never ran (nil BSS slot) is harmless. }
var i, pi, seqNode, lastSeq, callNode, aAddr, arg0, arg1, identNode, ci, sym: Integer;
begin
  if MainBodyIntfTempCount = 0 then Exit;
  pi := FindProc('PXXIntfRelease');
  if pi < 0 then Exit;
  seqNode := AllocNode(AN_SEQ);
  lastSeq := seqNode;
  for i := 0 to MainBodyIntfTempCount - 1 do
  begin
    sym := MainBodyIntfTempSym[i];
    ci := Syms[sym].RecName - REC_UCLASS_BASE;
    identNode := AllocNode(AN_IDENT);
    ASTIVal[identNode] := sym;
    ASTTk[identNode] := Ord(Syms[sym].TypeKind);
    aAddr := AllocNode(AN_ADDR);            { @slot }
    ASTLeft[aAddr] := identNode;
    ASTTk[aAddr] := Ord(tyPointer);
    arg0 := AllocNode(AN_ARG);
    ASTLeft[arg0] := aAddr;
    arg1 := AllocNode(AN_ARG);
    ASTLeft[arg1] := AllocNode(AN_INT_LIT);
    ASTIVal[ASTLeft[arg1]] := ci;
    ASTTk[ASTLeft[arg1]] := Ord(tyNativeInt);
    ASTRight[arg0] := arg1;
    callNode := AllocNode(AN_CALL);
    ASTIVal[callNode] := pi;
    ASTTk[callNode] := Ord(Procs[pi].RetType);
    ASTLeft[callNode] := arg0;
    if ASTLeft[lastSeq] = -1 then
      ASTLeft[lastSeq] := callNode
    else
    begin
      ASTRight[lastSeq] := AllocNode(AN_SEQ);
      lastSeq := ASTRight[lastSeq];
      ASTLeft[lastSeq] := callNode;
    end;
  end;
  CompileAST(seqNode);
end;

function HasFuncOverload(p: Integer): Boolean;
{ Is p, or another routine of its name, a function: does `p(...)` have a value?
  bug-p-a-function-that-overloads-a-procedure-is-undefined-in-an-expression }
var i: Integer;
begin
  HasFuncOverload := True;
  if Procs[p].IsFunc then Exit;
  for i := 0 to ProcCount - 1 do
    if Procs[i].IsFunc and CaseEqual(Procs[i].Name, Procs[p].Name) then Exit;
  HasFuncOverload := False;
end;

procedure ReserveLineBreak;
{ The text of LineEnding. Called before a constant's text is put together at the
  end of TokChars: made halfway, it would land inside that text. }
begin
  if (LineBreakOff > 0) and (LineBreakOff < TokCharLen) and (TokChars[LineBreakOff] = #10) then Exit;
  if TokCharLen + 1 >= TOKCHAR_CAP then Error('string constant buffer overflow');
  if TokCharLen = 0 then begin TokChars[0] := ' '; Inc(TokCharLen); end;
  LineBreakOff := TokCharLen;
  TokChars[TokCharLen] := #10;
  Inc(TokCharLen);
end;

function RegisterLineEndingConst: Integer;
{ Intern System.LineEnding as an ordinary untyped string constant and return its index,
  so every later use is just a frozen string literal. Called lazily, only once nothing
  else has claimed the name — see the callers. Posix; Windows is not a target. }
begin
  Result := FindStrConst('LineEnding');
  if Result >= 0 then Exit;
  if StrConstCount >= MAX_TYPEALIAS then Error('too many string constants');
  ReserveLineBreak;
  StrConstName[StrConstCount] := 'LineEnding';
  StrConstOwner[StrConstCount] := -1;   { System.LineEnding is global }
  StrConstSOff[StrConstCount] := LineBreakOff;
  StrConstSLen[StrConstCount] := 1;
  Result := StrConstCount;
  StrConstUnitIdx[StrConstCount] := CurrentUnitIdx; StrConstDeclImpl[StrConstCount] := DeclInImplNow; Inc(StrConstCount);
end;

{ WHICH arguments in the call's parenthesised list START with '[' at bracket
  depth 0 -- an `array of const` literal (`TC.Log(fmt, ['answer', 42])`) or an
  open-array constructor. Bit j is argument j, 0-based over the EXPLICIT
  arguments; arguments past 31 are not represented (see the caller, which only
  narrows on the bits it has). Purely token-level: the real parse needs a
  parameter to bind against before it can tell either from a SET literal, and
  the speculative probe below has no parameter. lp is the index of the '('.

  Returns a MASK rather than a Boolean because the caller has to know the SLOT.
  Told only "somewhere in this call", it could do nothing but abandon type-aware
  selection entirely, and first-declared then won -- silently, and for a call
  that has exactly one right answer.
  bug-p-a-bracket-argument-turns-off-method-overload-selection }
function ArgListBracketElemMask(lp: Integer): LongWord;
var i, depth, slot: Integer; atElemStart: Boolean; tk: TTokenKind;
begin
  Result := 0;
  if lp < 0 then Exit;
  depth := 0; atElemStart := True; i := lp + 1; slot := 0;
  while i < TokCount do
  begin
    tk := Tokens[i].Kind;
    if tk = tkEOF then Exit;
    if (tk = tkLBrack) and (depth = 0) and atElemStart and (slot < 32) then
      Result := Result or (LongWord(1) shl slot);
    if (tk = tkLParen) or (tk = tkLBrack) then Inc(depth)
    else if (tk = tkRBrack) then Dec(depth)
    else if tk = tkRParen then
    begin
      if depth = 0 then Exit;
      Dec(depth);
    end;
    atElemStart := (tk = tkComma) and (depth = 0);
    if atElemStart then Inc(slot);
    Inc(i);
  end;
end;

{ Element classes for BracketArgElemClass below. Plain constants rather than an
  enum: they cross into BracketCandRank as an Integer and nothing else consumes
  them. }
const
  BEC_UNKNOWN = 0;   { not confidently classifiable -- behave as before }
  BEC_ORDINAL = 1;   { every element an integer literal }
  BEC_REAL    = 2;   { every element numeric, at least one a float literal }
  BEC_STRING  = 3;   { every element a string literal, at least one not 1 char }
  BEC_CHAR    = 4;   { every element a one-character string literal }

{ WHAT KIND OF THING the bracketed argument at `slot` is made of, decided at
  TOKEN level because that is all this layer has. The overload probe cannot
  parse a `[...]` -- there is no parameter to bind against, so ParseArgExpr
  reads it as a set literal and Error halts -- and that was recorded as "two
  array overloads at a bracket slot cannot be ranked". They can: FPC's rule
  needs the elements' CLASS, not their parsed types, and a class is readable
  from the tokens.

  DELIBERATELY CONSERVATIVE: an element counts only if it is exactly ONE
  token, a literal or a plain variable. `[x + 1]`, `[f(y)]`, `[1..5]` answer
  BEC_UNKNOWN, and the caller then behaves exactly as it did before this
  existed. The point is to rank the cases where the answer is certain, not to
  reimplement expression typing here; a wrong confident answer costs more than
  an honest unknown.

  An EMPTY `[]` is BEC_UNKNOWN on purpose rather than a class of its own. FPC
  refuses `c.P(1, [])` against two array overloads outright -- "Can't determine
  which overloaded function to call" -- and we accept it as the first declared.
  Us accepting what FPC rejects is not a defect, so there is nothing here to
  match and no reason to grow a rule for it.
  bug-p-two-non-const-array-overloads-at-a-bracket-slot-cannot-be-ranked-by-element-type }
function BracketArgElemClass(lp, slot: Integer): Integer;
var i, depth, cur, nTok, nElem, nInt, nFloat, nStr, nStr1, lastTok: Integer;
    tk: TTokenKind; atElemStart, started: Boolean;

  { One element has just ended. It counts only if it was exactly one literal
    token -- see the header on why anything else is deliberately unknown. }
  procedure CountOne(at: Integer);
  var si: Integer;
  begin
    if nTok <> 1 then Exit;
    if at < 0 then Exit;
    case Tokens[at].Kind of
      tkInteger: Inc(nInt);
      tkFloat:   Inc(nFloat);
      tkString:  begin
                   Inc(nStr);
                   if Tokens[at].SLen = 1 then Inc(nStr1);
                 end;
      tkIdent:   begin   { a plain variable or constant }
                   si := FindSym(GetTokenStr(at));
                   if (si >= 0) and not Syms[si].IsArray then
                     case Syms[si].TypeKind of
                       tyChar: begin Inc(nStr); Inc(nStr1); end;
                       tyString, tyAnsiString: Inc(nStr);
                       tyInteger, tyInt32, tyInt64: if SymSemId[si] = SEM_NONE then Inc(nInt);
                       tySingle, tyDouble: Inc(nFloat);
                     end;
                 end;
    end;
  end;

begin
  Result := BEC_UNKNOWN;
  if lp < 0 then Exit;
  { find the '[' that opens argument `slot` -- same walk as ArgListBracketElemMask }
  depth := 0; atElemStart := True; i := lp + 1; cur := 0; started := False;
  while i < TokCount do
  begin
    tk := Tokens[i].Kind;
    if tk = tkEOF then Exit;
    if (tk = tkLBrack) and (depth = 0) and atElemStart and (cur = slot) then
    begin started := True; Break; end;
    if (tk = tkLParen) or (tk = tkLBrack) then Inc(depth)
    else if tk = tkRBrack then Dec(depth)
    else if tk = tkRParen then
    begin
      if depth = 0 then Exit;
      Dec(depth);
    end;
    atElemStart := (tk = tkComma) and (depth = 0);
    if atElemStart then Inc(cur);
    Inc(i);
  end;
  if not started then Exit;

  { walk the elements at bracket depth 1 }
  nElem := 0; nInt := 0; nFloat := 0; nStr := 0; nStr1 := 0;
  nTok := 0; lastTok := -1;
  depth := 0;
  while i < TokCount do
  begin
    tk := Tokens[i].Kind;
    if tk = tkEOF then Exit;
    if (tk = tkLParen) or (tk = tkLBrack) then
    begin
      Inc(depth);
      if depth = 1 then begin Inc(i); Continue; end;   { the opening '[' itself }
    end
    else if (tk = tkRParen) or (tk = tkRBrack) then
    begin
      Dec(depth);
      if depth = 0 then
      begin
        if nTok > 0 then begin Inc(nElem); CountOne(lastTok); end;
        Break;
      end;
    end
    else if (tk = tkComma) and (depth = 1) then
    begin
      Inc(nElem); CountOne(lastTok);
      nTok := 0; lastTok := -1;
      Inc(i); Continue;
    end;
    Inc(nTok); lastTok := i;
    Inc(i);
  end;

  if nElem = 0 then Exit;                       { `[]` -- see the header }
  if nInt = nElem then Result := BEC_ORDINAL
  else if (nFloat > 0) and ((nInt + nFloat) = nElem) then Result := BEC_REAL
  else if nStr = nElem then
  begin
    if nStr1 = nElem then Result := BEC_CHAR else Result := BEC_STRING;
  end;
end;

{ HOW WELL does parameter `pj` of candidate `pi` want an element list of class
  `cls`? Higher wins; -1 means the candidate cannot take it at all.

  MEASURED, not designed. fpc 3.2.2, 2026-09-09, a 72-row matrix over six
  candidate pairs x six element lists x BOTH declaration orders. Two facts the
  table makes plain and that the old fall-through could not express:

    1. FPC'S ANSWER DOES NOT DEPEND ON DECLARATION ORDER. Every pair answered
       identically in both orders. Ours depended on nothing else, which is the
       defect.
    2. THE INTERESTING HALF IS THE REFUSALS WE EMIT, NOT THE BODIES WE PICK.
       With `array of string` declared first, `c.P(1, [7, 8])` was REFUSED --
       `incompatible types: cannot assign Integer to AnsiString` -- where fpc
       compiles it and runs the Integer body. Legal code turned away, in the
       pinned compiler too, and a silently-wrong body is the milder sibling.

  The scores encode exactly the rows that were measured:
    ordinal elements -> a signed/unsigned machine-word array beats a NARROWER
      ordinal one (fpc takes `array of Integer` over `array of Byte`), which
      beats a float array (`array of Double` when it is the only numeric
      candidate), and a string array is not viable at all.
    real elements -> only a float array; fpc refuses when the only other
      candidate is `array of string`.
    string elements -> only a string array; one-character ones prefer an
      `array of char` (SysUtils' Split has both).

  NOT ENCODED, AND ON PURPOSE: `tySet` at the slot. fpc gives the SET the slot
  for ordinal elements even against `array of Integer`, and matching that means
  changing how the argument is PARSED and not merely which candidate is named
  -- the veto above and ParamIsVarRecArray have to agree, or the probe's
  reading and the committed parse disagree, which is the worst shape this file
  has. Left as the veto, measured and written up in
  bug-p-a-set-candidate-at-a-bracket-slot-vetoes-the-narrowing-instead-of-winning-it. }
function BracketCandRank(pi, pj, cls: Integer): Integer;
var ek: TTypeKind;
begin
  Result := -1;
  if cls = BEC_UNKNOWN then Exit;
  if (pi < 0) or (pj < 0) then Exit;
  if not Procs[pi].Params[pj].IsArray then
  begin
    { A SET PARAMETER TAKES THE SLOT WHEN THE ELEMENTS ARE ORDINAL, AND ONLY
      THEN. Measured against fpc 3.2.2, both declaration orders: with
      `set of Byte` against `array of Integer`, `[7, 8]` and `[700, 800]` both
      run the SET body; against `array of string`, `[7, 8]` runs the SET and
      `['a', 'b']` runs the string array; `[1.5, 2.5]` is refused outright
      ("Ordinal expression expected"). So the set outranks every array for an
      ordinal list and is not viable for any other.

      100 rather than 90 is the whole rule: it has to beat `array of Integer`,
      which scores 90 on the same list.

      THE PARSE SIDE NEEDS NO CHANGE AND THAT IS WHY THIS IS SAFE. Naming the
      set candidate is enough: TryParseBracketArgForSlot is handed the CHOSEN
      Procs[] row, finds neither ParamIsVarRecArray nor ParamIsOpenArrayScalar
      on a set parameter, returns -1, and the argument goes to ParseExpr --
      which parses `[7, 8]` as the set literal it now is. The probe's reading
      and the committed parse are the same row, which is the property that
      makes a half-wired door impossible here.
      bug-p-a-set-candidate-at-a-bracket-slot-vetoes-the-narrowing-instead-of-winning-it }
    if (cls = BEC_ORDINAL) and (ParamOwnKind(pi, pj) = tySet) then Result := 100;
    { one-character texts are ordinal as well when a set takes them, and
      no set of Byte does }
    if (cls = BEC_CHAR) and (ParamOwnKind(pi, pj) = tySet) and (pj < MAX_PROC_PARAMS) and
       ((ProcParamSetElemTk[pi * MAX_PROC_PARAMS + pj] = Ord(tyChar)) or
        (ProcParamSetElemTk[pi * MAX_PROC_PARAMS + pj] = 0)) then Result := 96;
    Exit;
  end;
  ek := ParamElemKind(pi, pj);
  case cls of
    BEC_ORDINAL:
      case ek of
        tyInteger, tyInt32, tyInt64, tyNativeInt,
        tyUInt32, tyUInt64, tyNativeUInt: Result := 90;
        tyInt8, tyUInt8, tyInt16, tyUInt16, tyChar, tyBoolean: Result := 80;
        tySingle, tyDouble, tyExtended: Result := 70;
      end;
    BEC_REAL:
      case ek of
        tySingle, tyDouble, tyExtended: Result := 90;
      end;
    BEC_STRING, BEC_CHAR:
      case ek of
        tyString, tyAnsiString: Result := 90;
        { `[',']` with both an `array of char` and an `array of string` there }
        tyChar: if cls = BEC_CHAR then Result := 95;
      end;
  end;
end;

{ True when some argument in the call's parenthesised list STARTS with a
  NilPy unpack -- `*xs` or `**kw` at bracket depth 0 (`**` lexes as two tkStar,
  so one test covers both). Purely token-level, and a
  sibling of ArgListBracketElemMask above for the same reason: a star is not an
  expression, so the speculative probe below hands it to ParseArgExpr, which
  reports "expected expression" -- and Error HALTS, so the probe's own
  "unsupported arg shape" escape (nArgs <> nExplicitArgs) is never reached and
  the compile dies on a call that is perfectly well formed.

  `c.take(*xs)` against `def take(self, *a)` was refused outright. The boundary
  is the arity filter: the probe only runs when the written arguments already
  fill the fixed parameters, which is why `c.take(0, *xs)` compiled and the
  shorter form did not -- a shape difference that looks like a call-site rule
  and is really "did the probe get to run".

  Answered BEFORE the probe, exactly as the `**` dict-keyword case is answered
  in PyDictKwOverloadAhead and the `[` case in ArgListBracketElemMask: a shape
  the probe cannot parse has to be settled before it, not after. Selection then
  falls back to arity, which is what these calls had before the probe existed --
  and arity is all that is knowable anyway, since an unpacked list's LENGTH is
  a runtime value.

  lp is the index of the '('.
  regression-test-nilpy-test-nilpy-star-unpack-into-a-collecting-callee }
function ArgListHasStarUnpack(lp: Integer): Boolean;
begin
  Result := isNilPy and PyCallHasStarArgAt(lp);
end;

function OverloadArgParamIdx(pi, base, j, kwTok: Integer): Integer;
{ Which PARAMETER of `pi` does the probe's argument `j` bind to?

  For a positional argument that is `base + j` and always was. For a NilPy
  KEYWORD argument it is wherever the name says, and the difference is not
  cosmetic: `meth(a=0, v=(8, 6))` against
  `meth(a: Integer = -1; const s: AnsiString = ''; const v: Variant = 0)`
  binds its second argument to `v`, while `base + j` says `s`. The probe then
  judged a tuple against an AnsiString parameter, found a reference-shaped
  argument on a string slot, and refused a legal call:
  `no overload of meth matches these arguments`.

  The probe used to DISCARD the keyword name -- it steps over `name=` so the
  name is not parsed as an expression -- on the stated ground that it "only
  needs the argument's TYPE; which parameter it binds to is settled later by
  PyKwArgIndex". That is true of what the two loops below want to know, and
  false of how they INDEX, which is positional. So the name is recorded as a
  token index and resolved here instead of being thrown away.

  -1 means "no parameter of that name", which is not an error: a callee with
  `**kwargs` legitimately takes it. Both callers ABSTAIN on -1 rather than
  reject, which is this file's standing rule -- an unsound refusal of a legal
  program is worse than the looseness it replaces.
  bug-n-a-methods-keyword-call-drops-a-tuple-argument-when-an-earlier-default-is-skipped }
var i: Integer;
    nm: AnsiString;
begin
  if kwTok < 0 then
  begin
    OverloadArgParamIdx := base + j;
    Exit;
  end;
  OverloadArgParamIdx := -1;
  if (pi < 0) or (pi >= ProcCount) then Exit;
  nm := GetTokenStr(kwTok);
  for i := base to Procs[pi].ParamCount - 1 do
    if ParamNamed(pi, i, nm) then
    begin
      OverloadArgParamIdx := i;
      Exit;
    end;
end;

{ A typed-pointer ARGUMENT's POINTEE, and tyUnknown whenever it is not certain.

  The same certainty discipline MatchArgScalar and MatchArgArray follow, and for
  the same reason: tyUnknown doubles as the untyped-`Pointer` sentinel, so a
  guess here does not merely rank an overload wrongly, it REFUSES a PWideChar
  argument to the only overload that takes one. Exactly one shape is certain --
  a named pointer variable of depth one -- and everything else stays
  unconstrained. IsNodePChar's other three arms (cast, field, call result) are
  deliberately out: each would need its own wide twin before it could answer
  symmetrically, and a half-answer here is worse than no answer.

  The signed/unsigned byte spellings normalise onto tyChar because a PChar
  formal is written all three ways across the RTL and the C bindings.

  ONE definition, three consumers: the argument-match channel below, and the two
  METHOD overload rankers, which do not fill the channels (they parse their
  arguments speculatively and rewind, so there is no AN_ARG chain to walk).
  bug-p-a-pchar-and-a-pwidechar-parameter-are-one-overload }
function NodeIsClassRefOp(node: Integer): Boolean;
begin
  NodeIsClassRefOp := False;
  if (ASTKind[node] = AN_CALL) and (ASTIVal[node] >= 0) then
    NodeIsClassRefOp := ASTIVal[node] = FindProc('__pxxClassParent');
  if (ASTKind[node] = AN_PTR_CAST) and (ASTIVal[node] >= 0) then   { TClass(p) }
    NodeIsClassRefOp := IntToTypeKind(AliasElemTk[Integer(ASTIVal[node])]) = tyClass;
end;

function NodePtrElemTkCertain(node: Integer; argTk: TTypeKind): TTypeKind;
begin
  Result := tyUnknown;
  if (argTk <> tyPointer) or (node < 0) then Exit;
  { a class name, `o.ClassType`: a class reference
    bug-p-overloads-on-pointers-to-different-records-run-the-first }
  if PasSourceNow then
    if (ASTKind[node] in [AN_CLASSREF, AN_RTTIOF]) or (NodeMetaclassCi(node) >= 0) or NodeIsClassRefOp(node) then
    begin
      Result := tyClass;
      Exit;
    end;
  if (ASTKind[node] <> AN_IDENT) or (ASTIVal[node] < 0) or
     (ASTIVal[node] >= SymCount) then Exit;
  if (Syms[ASTIVal[node]].TypeKind <> tyPointer) or
     (SymTR[ASTIVal[node]].PtrDepth <> 1) then Exit;
  Result := IntToTypeKind(SymTR[ASTIVal[node]].PtrBaseTk);
  if (Result = tyUInt8) or (Result = tyInt8) then Result := tyChar;
end;

function NodePtrRecCertain(node: Integer; argTk: TTypeKind): Integer;
{ The record a typed pointer argument points to, or REC_NONE. Not for `@r`,
  which is untyped. bug-p-overloads-on-pointers-to-different-records-run-the-first }
var tk: TTypeKind; rec, rem, bTk, bRec: Integer;
begin
  NodePtrRecCertain := REC_NONE;
  if (argTk <> tyPointer) or (node < 0) or (not PasSourceNow) then Exit;
  if not (ASTKind[node] in [AN_IDENT, AN_FIELD, AN_INDEX, AN_CALL, AN_PTR_CAST]) then Exit;
  tk := tyUnknown; rec := REC_NONE; rem := 0; bTk := Ord(tyUnknown); bRec := REC_NONE;
  ResolveDerefShape(node, tk, rec, rem, bTk, bRec);
  if (tk = tyRecord) and (rem = 0) then NodePtrRecCertain := rec;
end;

{ Does argument `node` (of kind `argTk`) DISAGREE with parameter `pj` of
  candidate `pi` about the part of the type the KIND does not carry -- a managed
  string's element WIDTH, or a typed pointer's POINTEE?

  "Disagree" needs both sides to say something: an untyped `Pointer` formal, or
  a parameter from a path that never recorded a pointee, keeps matching whatever
  it matched before. Used to break a rank-0 TIE in the two method rankers, the
  same way the class-identity refinement beside it does -- and to rank 2 (merely
  compatible), never 3, because passing a PWideChar to the only overload taking
  a PChar is a real conversion FPC performs. What FPC does not do is PREFER it
  when a candidate that matches exactly exists. }
function OverloadArgElemMismatch(pi, pj, node: Integer; argTk: TTypeKind): Boolean;
var pe, ae, ar: Integer;
begin
  Result := False;
  if (pj < 0) or (pj >= MAX_PROC_PARAMS) then Exit;
  { UNDECIDED, both arms: an `array of AnsiString` (or `array of Pointer`)
    parameter reaches these tests on its ELEMENT's kind and is then compared
    against the argument's string width or pointee. Own-kind is the question
    being asked; the element kind is what answers. Not converted -- see the
    ticket's suspect list. }
  if (argTk = tyAnsiString) and (ParamStoredKind(pi, pj) = tyAnsiString) then
  begin
    Result := StrElemIsWide(ASTStrElemTkOf(node)) <>
              StrElemIsWide(ProcParamStrElemTk[pi * MAX_PROC_PARAMS + pj]);
    Exit;
  end;
  if (argTk = tyPointer) and (ParamStoredKind(pi, pj) = tyPointer) then
  begin
    pe := ProcParamPtrElemTk[pi * MAX_PROC_PARAMS + pj];
    ae := Ord(NodePtrElemTkCertain(node, argTk));
    ar := NodePtrRecCertain(node, argTk);
    if ar <> REC_NONE then ae := Ord(tyRecord);
    Result := (pe <> Ord(tyUnknown)) and (ae <> Ord(tyUnknown)) and (pe <> ae);
    if (not Result) and (ar <> REC_NONE) and (pe = Ord(tyRecord)) then
    begin
      pe := ProcParamPtrElemRec[pi * MAX_PROC_PARAMS + pj];
      Result := (pe <> REC_NONE) and (pe <> ar);
    end;
  end;
end;

function NodeIsOneValue(node: Integer): Boolean;
{ certainly one number, character, string or object, not an array of them }
var tk: TTypeKind; rl, rlo: Integer;
begin
  Result := False;
  if node < 0 then Exit;
  tk := IntToTypeKind(ASTTk[node]);
  if not (TypeIsOrdinal(tk) or TypeIsFloat(tk) or (tk = tyClass) or (tk = tyPointer) or
     (tk in [tyString, tyAnsiString, tyShortString, tyFixedString])) then Exit;
  if ASTKind[node] in [AN_INT_LIT, AN_FLOAT_LIT, AN_BOOL_LIT, AN_STR_LIT, AN_NEG, AN_NOT] then
  begin
    Result := True;
    Exit;
  end;
  { `P(TBase(o))`, `P(o as TBase)`: one object
    bug-p-one-cast-object-for-an-open-array-is-read-as-the-array }
  if (ASTKind[node] in [AN_CLASS_CAST, AN_AS_CAST]) and (tk = tyClass) then
  begin
    Result := True;
    Exit;
  end;
  if ASTKind[node] = AN_BINOP then
  begin
    Result := NodeDynDepth(node) = 0;
    Exit;
  end;
  if ASTKind[node] = AN_CALL then
  begin
    if (ASTIVal[node] < 0) or (ASTIVal[node] >= ProcCount) then Exit;
    Result := not ProcRetIsDynArray[ASTIVal[node]] and (ProcRetFixedArrBytes[ASTIVal[node]] = 0);
    Exit;
  end;
  if not (ASTKind[node] in [AN_IDENT, AN_FIELD, AN_INDEX, AN_DEREF]) then Exit;
  if (ASTKind[node] = AN_IDENT) and ((ASTIVal[node] < 0) or Syms[ASTIVal[node]].IsArray) then Exit;
  { a row of a multi-dimensional array, unless every dimension is there }
  if (ASTKind[node] = AN_INDEX) and (ASTNDRowSubs[node] > 0) and
     not (NodeArrNDInfo(ASTLeft[node]) and (ASTNDRowSubs[node] >= NDInfoNDims)) then Exit;
  { d[i] of a dynamic array of fixed rows is a row }
  if NodeFixedRowInfo(node, rl, rlo) then Exit;
  if (NodeDynDepth(node) > 0) or IsNodeArray(node) and (ASTKind[node] <> AN_INDEX) then Exit;
  Result := not ASTNodeIsWholeArray(node);
end;

function NodeIsOneRecord(node: Integer): Boolean;
{ certainly one record, not an array of them }
begin
  Result := False;
  if (node < 0) or (IntToTypeKind(ASTTk[node]) <> tyRecord) then Exit;
  if ASTKind[node] = AN_CALL then
  begin
    if (ASTIVal[node] < 0) or (ASTIVal[node] >= ProcCount) then Exit;
    Result := not ProcRetIsDynArray[ASTIVal[node]] and (ProcRetFixedArrBytes[ASTIVal[node]] = 0);
    Exit;
  end;
  if not (ASTKind[node] in [AN_IDENT, AN_FIELD, AN_INDEX, AN_DEREF]) then Exit;
  if (ASTKind[node] = AN_IDENT) and ((ASTIVal[node] < 0) or Syms[ASTIVal[node]].IsArray) then Exit;
  if (ASTKind[node] = AN_INDEX) and (ASTNDRowSubs[node] > 0) then Exit;
  if NodeDynDepth(node) > 0 then Exit;
  Result := not ASTNodeIsWholeArray(node);
end;

procedure FillMatchArgChannelsAt(i, node: Integer; argTk: TTypeKind);
{ Fill the argument-match SIDE CHANNELS for ONE argument. SEVEN of them since
  2026-09-05 -- five, then MatchArgStrElemTk and MatchArgPtrElemTk -- so read
  the list below rather than this sentence's number.

  MatchParamCompatible, MatchParamExact and MatchArgRecMismatch (symtab.inc) are
  not functions of the two type kinds. They read MatchArgRec, MatchArgNil,
  MatchArgScalar, MatchArgArray, MatchArgArrayElemTk, MatchArgStrElemTk and
  MatchArgPtrElemTk, and every one of them was added because the kind pair alone
  gave a WRONG ANSWER -- the ticket citations below name which defect each
  time. Until 2026-09-05 all five were filled by five
  separate walks of the AN_ARG chain inside MatchCallDelphiProcAddr, so the
  knowledge lived in one caller and no other caller could reach it.

  PER-ARGUMENT, not per-chain, and that is deliberate. Every fill turned out to
  be a pure function of (node, argTk) -- none reads a neighbour, none needs the
  chain -- so the chain walking was incidental. Taking a chain would force the
  speculative overload probe in FindUMethOverloadAhead (below) to BUILD one from
  nodes it has already parsed, and that probe REWINDS its token stream: the
  tokens come back, but AN_ARG nodes allocated into the arena would not. A
  per-argument entry point lets the probe call this exactly where it already
  holds the node and allocate nothing.

  The caller sets the *Valid flags after its loop, and there are FEWER of them
  than there are channels: MatchArgArray/MatchArgArrayElemTk share
  MatchArgArrayValid, and MatchArgStrElemTk/MatchArgPtrElemTk share
  MatchArgElemValid (defs.inc). Count them there, not here.

  refactor-p-the-overload-probe-cannot-see-the-argument-match-channels }
var litV: Int64;
    mElem, mDim: Integer;   { MatchArgListElemDyn: the element list's first element }
begin
  if i >= MAX_PROC_PARAMS then Exit;

  { Record identity, for rec-aware overload phases.
    An AN_METHODREF argument is reported as tyRecord (it fills a method-pointer
    param) but ResolveNodeRec would yield the OBJECT's class, not the
    method-pointer record -- leave the record identity unconstrained so it binds
    to the `of object` param (its {Code,Data} pair is built at IR lowering).
    tyClass added with bug-a-overload-resolution-ignores-class-identity: without
    the argument's class id the matcher stays blind and binds an unrelated class
    to any class-typed parameter.
    bug-overload-resolution-record-identity }
  if ASTKind[node] = AN_METHODREF then MatchArgRec[i] := REC_NONE
  else if (argTk = tyRecord) or (argTk = tyClass) then
  begin
    MatchArgRec[i] := ResolveNodeRec(node);
    { `p^`, p a pointer to an array of rows: a parameter names the row's record
      bug-p-a-pointer-to-an-array-of-rows-of-records-is-refused-as-an-argument }
    if PasSourceNow and (argTk = tyRecord) then
      if NodeDynDepth(node) = 1 then
        if RowWrapIsPlain(MatchArgRec[i]) then
          MatchArgRec[i] := UFldRec_[UClsFBase[MatchArgRec[i] - REC_UCLASS_BASE]];
  end
  else MatchArgRec[i] := REC_NONE;

  { ...and which arguments are the literal `nil`. Its own channel rather than
    folded into MatchArgRec because it answers a different question -- not
    "which record is this" but "may this bind a nil-able parameter of ANY of the
    nil-able kinds".
    bug-a-nil-is-not-accepted-as-a-method-pointer-argument }
  MatchArgNil[i] := IsNilLiteralNode(node);

  { ...and the ALIAS the argument was declared through, so a DISTINCT type
    (`type TMyB = type byte`) can refuse the base-typed parameter FPC refuses it
    for. Only a symbol-bearing node can answer -- read the boundary in
    MatchArgAliasIdx's own header in defs.inc rather than guessing from here.
    bug-p-a-distinct-type-declaration-is-parsed-but-is-not-distinct }
  MatchArgAliasIdx[i] := -1;
  if (ASTKind[node] = AN_IDENT) and (ASTIVal[node] >= 0) and
     (ASTIVal[node] < SymCount) then
    MatchArgAliasIdx[i] := SymAliasIdx[Integer(ASTIVal[node])];

  { ...and whether the argument is a ROUTINE OR METHOD ADDRESS. Both node kinds
    are typed tyPointer deliberately (so `TakesPtr(@h.M)` works), and a
    procedural parameter is a tyRecord or carries a ProcParamProcSig, so the
    kind pair cannot answer it. MatchArgProcAddrOk (symtab.inc) reads this and
    asks the DESTINATION, exactly as MatchArgNilOk does.
    refactor-p-the-overload-probe-still-cannot-answer-two-argument-shapes }
  MatchArgProcAddr[i] := (ASTKind[node] = AN_PROCADDR) or
                         (ASTKind[node] = AN_METHODREF);
  MatchArgSig[i] := -1;
  MatchArgSigSkip[i] := 0;
  MatchArgBareCall[i] := BareCallRoutine(node);
  if IsPascalFrontend then
  begin
    if MatchArgProcAddr[i] then
    begin
      { which of its own overloads `@F` means is settled by the parameter }
      if (ASTIVal[node] >= 0) and (ASTIVal[node] < ProcCount) and
         not ProcHasNamesake(Integer(ASTIVal[node])) then
        MatchArgSig[i] := Integer(ASTIVal[node]);
      if ASTKind[node] = AN_METHODREF then MatchArgSigSkip[i] := 1;
    end
    else if (argTk = tyRecord) or (argTk = tyPointer) then
      MatchArgSig[i] := PasNodeProcSig(node);
  end;

  { ...and whether the argument is DEFINITELY a scalar value, which disqualifies
    an ARRAY parameter. argTk cannot answer that: a fixed-array parameter and a
    fixed-array argument both present their ELEMENT kind, so an
    `array[0..2] of Integer` overload looked exactly like an `Integer` one and
    won by declaration order -- `Sum(n)` then read three elements off a 4-byte
    variable and segfaulted. Only shapes whose scalar-ness is CERTAIN are
    marked; anything else stays False and matches as before.
    bug-a-an-integer-argument-binds-a-fixed-array-overload }
  MatchArgScalar[i] :=
    ((TypeIsOrdinal(argTk) or TypeIsFloat(argTk)) and
     (argTk <> tyChar) and (argTk <> tyPointer)) and
    (((ASTKind[node] = AN_INT_LIT) or (ASTKind[node] = AN_FLOAT_LIT) or
      (ASTKind[node] = AN_NEG) or (ASTKind[node] = AN_NOT) or
      (ASTKind[node] = AN_BINOP)) or
     ((ASTKind[node] = AN_IDENT) and (ASTIVal[node] >= 0) and
      (ASTIVal[node] < SymCount) and not Syms[ASTIVal[node]].IsArray) or
     ((ASTKind[node] = AN_CALL) and (ASTIVal[node] >= 0) and
      (ProcRetFixedArrBytes[ASTIVal[node]] = 0) and
      not ProcRetIsDynArray[ASTIVal[node]]));

  { ...and the STRING twin of the same blindness. `array of AnsiString` presents
    tyAnsiString exactly as a plain `AnsiString` parameter does, so `P('hello')`
    bound whichever was DECLARED FIRST and the callee then read a dyn-array
    header off a string handle: `P(const v: array of AnsiString)` before
    `P(const v: AnsiString)` printed `arr 5` instead of `str hello`. Silent
    wrong dispatch, no diagnostic.
    A string LITERAL is its own node shape (AN_STR_LIT) and has to be listed;
    the rest reuse the shapes above unchanged, including AN_BINOP so a
    concatenation counts. Char stays out for the same reason it is out above:
    char<->string conversions are legitimate and ranked, not blocked.
    bug-p-a-string-argument-binds-an-array-of-string-overload }
  if (argTk = tyAnsiString) or (argTk = tyString) or
     (argTk = tyShortString) or (argTk = tyFixedString) then
    MatchArgScalar[i] :=
      (ASTKind[node] = AN_STR_LIT) or (ASTKind[node] = AN_BINOP) or
      ((ASTKind[node] = AN_IDENT) and (ASTIVal[node] >= 0) and
       (ASTIVal[node] < SymCount) and not Syms[ASTIVal[node]].IsArray) or
      ((ASTKind[node] = AN_CALL) and (ASTIVal[node] >= 0) and
       (ProcRetFixedArrBytes[ASTIVal[node]] = 0) and
       not ProcRetIsDynArray[ASTIVal[node]]);

  { ...and the mirror channel: which arguments are DEFINITELY an array, which
    disqualifies a SCALAR parameter. NOT the negation of MatchArgScalar --
    everything uncertain must stay False in BOTH, or an argument shape neither
    channel recognises would be blocked from every candidate at once.
    Same certainty discipline: a named array symbol, or a call to a routine
    whose RESULT is a fixed or dynamic array. Nothing else.
    bug-p-an-array-argument-binds-a-scalar-overload }
  MatchArgArray[i] :=
    ((ASTKind[node] = AN_IDENT) and (ASTIVal[node] >= 0) and
     (ASTIVal[node] < SymCount) and
     (Syms[ASTIVal[node]].IsArray or (SymDynDepth[ASTIVal[node]] > 0))) or
    ((ASTKind[node] = AN_CALL) and (ASTIVal[node] >= 0) and
     ((ProcRetFixedArrBytes[ASTIVal[node]] > 0) or
      ProcRetIsDynArray[ASTIVal[node]]));
  MatchArgArrayElemTk[i] := tyUnknown;
  if MatchArgArray[i] and (ASTKind[node] = AN_IDENT) and
     (ASTIVal[node] >= 0) and (ASTIVal[node] < SymCount) then
    MatchArgArrayElemTk[i] := Syms[ASTIVal[node]].TypeKind
  else if PasSourceNow and MatchArgArray[i] and (ASTKind[node] = AN_CALL) and (argTk = tyChar) and
          (ASTCharArrayCap(node) >= 0) then
    MatchArgArrayElemTk[i] := tyChar;       { a function's array of Char is text }

  { ...and the EIGHTH: an array argument's DYN DEPTH, which separates a named
    dynamic array from an open one. Certainty discipline, so only a symbol that
    records a depth and a call whose RESULT is a dynamic array set it -- an
    element list, a fixed array and anything unrecognised stay 0 and remain
    matchable against both, which is today's answer for them.
    ProcRetIsDynArray answers "yes, dynamic" without a depth, so 1 stands for
    "certainly dynamic, depth not carried here": the reader asks `> 0` and
    never the value, because the question at a parameter door is which of two
    PARAMETER SPELLINGS this is, not how deeply nested the array is.
    bug-p-an-open-array-and-a-named-dynamic-array-parameter-are-one-signature }
  MatchArgDynDepth[i] := 0;
  if (ASTKind[node] = AN_IDENT) and (ASTIVal[node] >= 0) and
     (ASTIVal[node] < SymCount) then
    MatchArgDynDepth[i] := SymDynDepth[Integer(ASTIVal[node])]
  else if (ASTKind[node] = AN_CALL) and (ASTIVal[node] >= 0) and
          ProcRetIsDynArray[ASTIVal[node]] then
    MatchArgDynDepth[i] := 1
  else if ASTKind[node] = AN_ARRAY_CTOR then
    MatchArgDynDepth[i] := ASTCtorDynDepth[node];
  { a field, a row, what a pointer points at, Copy, Concat, a method's result:
    their node says the element's kind too
    bug-p-an-array-field-or-row-binds-a-scalar-overload }
  if PasSourceNow and (not MatchArgArray[i]) and
     (ASTKind[node] in [AN_FIELD, AN_INDEX, AN_DEREF, AN_DYN_COPY, AN_DYN_INSERT,
                        AN_VIRTUAL_CALL, AN_CLASS_VIRTUAL_CALL, AN_INTF_CALL, AN_CALL_IND]) and IsNodeArray(node) then
  begin
    MatchArgArray[i] := True;
    if NodeDynDepth(node) > 0 then
    begin
      MatchArgDynDepth[i] := NodeDynDepth(node);
      if NodeDynBaseTk(node) <> tyUnknown then MatchArgArrayElemTk[i] := NodeDynBaseTk(node);
    end;
    if MatchArgArrayElemTk[i] = tyUnknown then MatchArgArrayElemTk[i] := argTk;
  end;
  NodeArrTypeOf(node, MatchArgArrAi[i], MatchArgArrBytes[i], MatchArgArrDyn[i], MatchArgArrRow[i]);
  if (not MatchArgArray[i]) and (MatchArgArrBytes[i] > 0) then
  begin
    MatchArgArray[i] := True;
    if MatchArgArrayElemTk[i] = tyUnknown then MatchArgArrayElemTk[i] := argTk;
  end;
  { ...and the mirror. An AN_ARRAY_CTOR in ARGUMENT position is one of exactly
    two things -- the `[...]` list, or `TDynArr.Create(...)` -- and
    ASTCtorDynDepth is what the second one stamps, so a zero here is the
    ABSENCE OF A TYPE NAME rather than an unknown. The other retag callers
    (assignment, Insert, the concatenation gate) never produce a node that
    reaches a parameter door. }
  MatchArgOneRec[i] := (argTk = tyRecord) and NodeIsOneRecord(node);
  MatchArgCharLit[i] := IsPascalFrontend and (ASTKind[node] = AN_STR_LIT) and
    (argTk in [tyString, tyAnsiString, tyShortString, tyFixedString]);
  MatchArgOneVal[i] := IsPascalFrontend and (argTk <> tyRecord) and NodeIsOneValue(node);
  MatchArgFlat[i] := 0;
  mElem := node;
  if (ASTKind[node] = AN_SLICE) and (ASTLeft[node] >= 0) then mElem := ASTLeft[ASTLeft[node]];
  if (mElem >= 0) and ((ASTKind[mElem] in [AN_IDENT, AN_FIELD, AN_DEREF]) or
     (PasSourceNow and ((ASTKind[mElem] = AN_INDEX) or ASTNodeIsCall(mElem)))) then
    if NodePlaneShape(mElem, mDim) then
    begin
      MatchArgFlatDyn[i] := mDim;
      MatchArgFlat[i] := 1;
      for mDim := 0 to NDInfoNDims - 1 do MatchArgFlat[i] := MatchArgFlat[i] * NDInfoSpan[mDim];
      MatchArgSpan[i] := NDInfoSpan[0];
      MatchArgFlatTk[i] := IntToTypeKind(NDInfoElemTk);
      MatchArgFlatRec[i] := NDInfoElemRec;
    end;
  MatchArgRowTk[i] := tyUnknown;
  if PasSourceNow then
    if PasOneRow(node) then
    begin
      MatchArgRowTk[i] := IntToTypeKind(NDInfoElemTk);
      MatchArgRowRec[i] := NDInfoElemRec;
    end;
  MatchArgOpenCtor[i] := (ASTKind[node] = AN_ARRAY_CTOR) and
                         (ASTCtorDynDepth[node] = 0);
  { ...and what that list's ELEMENTS are, read off its first one; see the
    declaration in defs.inc. bug-p-an-open-array-of-a-dynamic-array-and-an-open-array-of-its-element-are-one-signature }
  MatchArgListElemDyn[i] := 0;
  if (((ASTKind[node] = AN_ARRAY_CTOR) and (ASTCtorDynDepth[node] = 0)) or
      (ASTKind[node] = AN_SET_LIT)) and
     (ASTLeft[node] >= 0) and (ASTLeft[ASTLeft[node]] >= 0) then
  begin
    mElem := ASTLeft[ASTLeft[node]];
    if NodeDynDepth(mElem) > 0 then
      MatchArgListElemDyn[i] := 1
    else if (ASTKind[mElem] = AN_SET_LIT) or (ASTKind[mElem] = AN_ARRAY_CTOR) then
      MatchArgListElemDyn[i] := 2   { a nested `[...]`: a row, or a set value }
    else if (ASTKind[mElem] = AN_INT_LIT) or (ASTKind[mElem] = AN_FLOAT_LIT) or
            (ASTKind[mElem] = AN_STR_LIT) or (ASTKind[mElem] = AN_BOOL_LIT) then
      MatchArgListElemDyn[i] := -1;
  end;

  { ...and the sixth: a managed string's ELEMENT WIDTH, which the kind channel
    cannot carry because AnsiString, WideString and UnicodeString are all
    tyAnsiString. Derived through ASTStrElemTkOf rather than stamped, for the
    reason that function's own header gives -- ASTStrElemTk is a carrier with
    few writers, so a PRODUCED wide string (`w1 + w2`, a wide-returning call)
    would read narrow off the raw slot. NORMALISED to Ord(tyChar) so 0 keeps
    meaning "not a managed string" here as it does everywhere else.
    bug-p-a-widestring-and-an-ansistring-parameter-are-one-overload }
  if argTk = tyAnsiString then
  begin
    if ASTStrElemTkOf(node) = Ord(tyWideChar) then
      MatchArgStrElemTk[i] := Ord(tyWideChar)
    else MatchArgStrElemTk[i] := Ord(tyChar);
  end
  else MatchArgStrElemTk[i] := 0;

  { ...and the seventh: a typed pointer's POINTEE, so PChar and PWideChar stop
    being one exact match. CERTAIN SHAPES ONLY, the discipline MatchArgScalar
    and MatchArgArray already follow -- a named pointer variable of depth one,
    and nothing else. IsNodePChar's other three arms (cast, field, call result)
    deliberately stay out: each would need its own wide twin to be symmetric,
    and a channel that answers narrow for a shape it cannot really see would
    refuse a PWideChar argument to the only overload that takes one. tyUnknown
    means "unconstrained", which is what every uncertain shape must stay.
    The signed/unsigned byte spellings normalise onto tyChar because a PChar
    formal is spelled all three ways across the RTL and the C bindings.
    bug-p-a-pchar-and-a-pwidechar-parameter-are-one-overload }
  MatchArgPtrElemTk[i] := NodePtrElemTkCertain(node, argTk);
  MatchArgPtrElemRec[i] := NodePtrRecCertain(node, argTk);
  if MatchArgPtrElemRec[i] <> REC_NONE then MatchArgPtrElemTk[i] := tyRecord;
  { In a Pascal call the other PChar shapes count too (a cast, a field, a call's
    result): with P(x: Pointer) beside P(x: PChar) "unconstrained" is a choice
    for the first. }
  if IsPascalFrontend and (argTk = tyPointer) and (MatchArgPtrElemTk[i] = tyUnknown) and
     IsNodePChar(node) then
    MatchArgPtrElemTk[i] := tyChar;
  MatchArgLitTk[i] := argTk;
  MatchArgEnum[i] := -1;
  MatchArgSizedBool[i] := IsPascalFrontend and TypeIsMachineInt(argTk) and SemIsBool(NodeSemIdOf(node));
  MatchArgTextLit[i] := (ASTKind[node] = AN_STR_LIT) or
    (IsPascalFrontend and (argTk = tyChar) and ASTConstIntValue(node, litV, 0));
  if IsPascalFrontend and TypeIsMachineInt(argTk) then MatchArgEnum[i] := SemEnumOf(NodeSemIdOf(node));
  if IsPascalFrontend and TypeIsMachineInt(argTk) then
    MatchArgLitTk[i] := IntToTypeKind(OpConvSrcTkOfNode(node));
end;

function TrailingDefaultArgsAcceptable(cand, nArgs, argsHead: Integer): Boolean;
{ The gate TryFillTrailingDefaults grew on 2026-09-17; see the forward
  declaration above it for what it is for.

  It asks MatchParamAccepted -- the UNION of what MatchProcCall's phases
  accept -- rather than a stricter predicate of its own, because this function
  is a FALLBACK: anything it refuses becomes "no overload matches", so a rule
  narrower than the real one turns a working call into a diagnostic. Three
  callers share it (the expression site, the statement site and NilPy's), so
  the union is also the only answer all three can live with.

  The channels are filled here for the same reason the method probe fills its
  own: MatchParamCompatible reaches MatchArgNilOk and MatchArgProcAddrOk, and
  with the channels INVALID both answer False -- which would refuse a
  procedure-address argument against a procedural parameter, a shape that
  compiles today. Unlike the method probe there is no rewind to schedule
  around: the argument list is fully parsed by the time this runs, so the fill
  reads finished nodes and no nested probe can overwrite it.

  ABSTAINS ON tyUnknown rather than refusing. That is the sentinel for "this
  node's type was never settled", which is ordinary under NilPy and for a
  poisoned node downstream of an earlier error; a refusal there would report a
  type mismatch as the second diagnostic of one mistake. Untyped, array and
  `nil` parameters/arguments abstain for the reasons the method probe states
  at its own copy of this skip list. }
var j, argSeq, node: Integer; aTk: TTypeKind;
begin
  Result := True;
  if (cand < 0) or (cand >= ProcCount) then Exit;

  argSeq := argsHead; j := 0;
  while (argSeq >= 0) and (j < nArgs) and (j < MAX_PROC_PARAMS) do
  begin
    node := ASTLeft[argSeq];
    if node >= 0 then
      FillMatchArgChannelsAt(j, node, ArgKindOf(node));
    argSeq := ASTRight[argSeq];
    Inc(j);
  end;
  MatchArgRecValid := True;
  MatchArgAliasValid := True;
  MatchArgNilValid := True;
  MatchArgScalarValid := True;
  MatchArgArrayValid := True;
  MatchArgElemValid := True;
  MatchArgProcAddrValid := True;

  argSeq := argsHead; j := 0;
  while (argSeq >= 0) and (j < nArgs) and (j < MAX_PROC_PARAMS) do
  begin
    node := ASTLeft[argSeq];
    if (node >= 0) and (j < Procs[cand].ParamCount) then
    begin
      aTk := ArgKindOf(node);
      if (aTk <> tyUnknown) and
         (not Procs[cand].Params[j].IsArray) and
         (not ProcParamUntyped[cand * MAX_PROC_PARAMS + j]) and
         (not IsNilLiteralNode(node)) then
        if not MatchParamAccepted(cand, j, aTk) then Result := False;
    end;
    argSeq := ASTRight[argSeq];
    Inc(j);
  end;

  { Nothing downstream may read a fill made for THIS argument list. }
  MatchArgProcAddrValid := False;
  MatchArgRecValid := False;
  MatchArgAliasValid := False;
  MatchArgNilValid := False;
  MatchArgScalarValid := False;
  MatchArgArrayValid := False;
  MatchArgElemValid := False;
end;

{ RankAddArg for an argument the method and constructor probes hold as a node:
  its channels are filled in the parameter's slot, asked, and closed again.
  The result: can the argument go there at all? }
function RankMethodArg(pi, pj, node: Integer; aTk: TTypeKind; accepted: Boolean): Boolean;
begin
  FillMatchArgChannelsAt(pj, node, aTk);
  MatchArgRecValid := True;
  MatchArgAliasValid := True;
  MatchArgNilValid := True;
  MatchArgScalarValid := True;
  MatchArgArrayValid := True;
  MatchArgElemValid := True;
  { `accepted`: by the kinds. A nil and a PChar are not judged by those. }
  RankMethodArg := accepted or MatchArgNilOk(pi, pj) or PasPCharToStr(pi, pj, aTk) or PasBoolArgOk(pi, pj) or PasWideToStr(pi, pj, aTk);
  if MatchArgSigMismatch(pi, pj) then RankMethodArg := False;
  { a whole array at a scalar parameter, as for free routines }
  if MatchArgArray[pj] and (not Procs[pi].Params[pj].IsArray) and MatchArgRecMismatch(pi, pj, aTk) then
    RankMethodArg := False;
  { two record types, and no operator between them: C(p: TPoint) and C(r: TRect)
    both took the first. bug-p-method-overloads-by-record-type-run-the-first-body }
  if (aTk = tyRecord) and (Procs[pi].Params[pj].TypeKind = tyRecord) and
     MatchArgRecMismatch(pi, pj, aTk) then
  begin
    if ParamImplicitOpFor(pi, pj, aTk) < 0 then RankMethodArg := False
    else Inc(RankKey[0]);                     { through an operator: the last choice }
  end;
  RankAddArg(pi, pj, aTk);
  MatchArgRecValid := False;
  MatchArgAliasValid := False;
  MatchArgNilValid := False;
  MatchArgScalarValid := False;
  MatchArgArrayValid := False;
  MatchArgElemValid := False;
end;

function UMthFirstParam(mmi: Integer): Integer;
{ the parameter slot a method's first explicit argument goes to: after Self,
  which every method has but one declared `static` }
begin
  if UMthNoSelf[mmi] then Result := 0 else Result := 1;
end;

function FindUMethOverloadAhead(ci: Integer; const name: AnsiString; nExplicitArgs: Integer): Integer;
{ TYPE-aware method overload selection.

  FindUMethArity picks the first name match whose ARITY fits, so same-arity
  overloads (`AssertEquals(string)` vs `AssertEquals(Integer)` — fpcunit is built
  out of these) always ran the FIRST body no matter what was passed: silent wrong
  code, no diagnostic.

  Candidates = name matches up the parent chain whose arity accepts the call. With
  0 or 1 candidate this IS FindUMethArity, so the single-method paths are
  untouched. With more than one, the call's argument expressions are parsed
  SPECULATIVELY to learn their types, the token stream is rewound to exactly where
  it was, and the candidate whose parameters match wins — exact types first, then
  TypesCompatible (which is what maps a tyString literal onto an `AnsiString`
  param). See bug-pascal-method-overload-ignores-arg-types. }
const MAX_OVL_CAND = 32;
var usePas: Boolean;
  cand: array[0..MAX_OVL_CAND-1] of Integer;
  argTk: array[0..MAX_PROC_PARAMS-1] of TTypeKind;
  argRec: array[0..MAX_PROC_PARAMS-1] of Integer;
  argIsNil: array[0..MAX_PROC_PARAMS-1] of Boolean;   { the literal `nil` at argument j }
  argNode: array[0..MAX_PROC_PARAMS-1] of Integer;    { argument j's parsed AST node, kept
                                                        across the rewind so the channels can
                                                        be filled AFTER all parsing is done --
                                                        see the fill in the nCand=1 gate }
  argKwTok: array[0..MAX_PROC_PARAMS-1] of Integer;   { token index of argument j's NilPy
                                                        keyword name, -1 if positional }
  pj: Integer;                                        { argument j's parameter slot }
  nCand, nArgs, i, j, c, pi, base, want, curr, mbase, cnt, lp, savedCurIdx, best: Integer;
  score, bestScore, rank, pRec, aRec, upDist, upCurr: Integer;
  signMiss, bestSign: Integer;   { the signedness tie-break -- OverloadSignMiss }
  nBr, brOnly: Integer;
  bcls, bestRank, bestCand, nBest, rk, nSet: Integer;   { element-class ranking at a bracket slot }
  nVR, vrOnly: Integer;   { ...and how many of those are `array of const` }
  rep, varNote: AnsiString;   { varNote: VarRowWidthNote of a dropped row }
  rep0: AnsiString;   { the refusal's argument-type list — see the Error below }
  bmask: LongWord;
  brSkip: LongWord;   { argument slots holding a `[...]` the probe steps over }
  candRk: array[0..MAX_OVL_CAND-1] of Integer;
  ok, okBr, okVR, okSet, vetoed, okAny: Boolean;
  okCand: Integer;   { the first candidate the union check accepted }
  lo, name2: AnsiString;
  probeHoist: Integer;   { the NilPy hoist queue, parked across the probe }
begin
  Result := -1;
  brSkip := 0;
  varNote := '';
  name2 := name;
  lo := ULower(name2);

  { NilPy `d.update(a=1, b=2)` / `d.update(**e)`: the keywords are dict KEYS, so
    the argument list is ONE TPyDict however many of them there are. Answered
    before the arity filter (which counts them) and before the speculative probe
    (which cannot parse a `**` at all). PyDictKwOverloadAhead carries the why. }
  if isNilPy then
  begin
    i := PyDictKwOverloadAhead(ci, name, False);
    if i >= 0 then begin Result := i; Exit; end;
  end;

  { 1. collect the arity-viable candidates }
  nCand := 0;
  curr := ci;
  while curr >= 0 do
  begin
    mbase := UClsMBase[curr];
    cnt   := UClsMCount[curr];
    i := 0;
    while i < cnt do
    begin
      if UMemberNameMatch(UMthNOff[mbase + i], UMthNLen[mbase + i], curr, name, lo) then
      begin
        { a class method's Self is the metaclass; only a `static` one has none }
        want := nExplicitArgs + UMthFirstParam(mbase + i);
        { ...and a NilPy generator METHOD carries its injected instance ahead
          of Self, one parameter the call never spells }
        if isNilPy and ProcIsGenerator[UMthProc_[mbase + i]] and
           ProcIsStackless[UMthProc_[mbase + i]] then
          Inc(want);
        if ProcArityMatches(UMthProc_[mbase + i], want) and (nCand < MAX_OVL_CAND) then
        begin
          cand[nCand] := mbase + i;
          Inc(nCand);
        end;
      end;
      Inc(i);
    end;
    { Object Pascal HIDING: a method declared in a descendant without
      `overload` hides every inherited method of that name, so the walk stops
      after the level that declares it. Without this the parent's differently
      typed method stayed a candidate and could out-rank the descendant's:
      `l.Add(TFoo.Create(3))` on fgl's TFPGList<IFoo> bound
      TFPSList.Add(Item: Pointer) — a class instance IS compatible with
      Pointer — which dereferences its argument and stored the object's VMT
      word. The next read segfaulted.
      bug-p-a-descendant-method-does-not-hide-the-inherited-one }
    if UClsLevelHidesMeth(curr, name, lo) then Break;
    curr := UClsParent[curr];
  end;

  { nCand = 1 probes too. It used to short-circuit to FindUMethArity, which
    filters on ARITY alone, so the one-method case — most method calls in any
    program — never looked at its argument types at all: `c.M(p)` with
    `p: Pointer` and `M(const s: AnsiString)` compiled, while the identical free
    `FreeProc(p)` was refused, because the free path goes through MatchCall*
    which does check. Two resolvers for one concept and only one finished.
    Selection for the single candidate is UNCHANGED below (still
    FindUMethArity); the probe buys the REJECTION and nothing else.
    bug-p-a-single-candidate-method-call-does-not-check-its-argument-types }
  if nCand = 0 then
  begin
    Result := FindUMethArity(ci, name, nExplicitArgs);
    Exit;
  end;
  { A lone generator method is the answer: the type probe below lines the
    arguments up from Params[1], which for a generator is Self, not the first
    argument. The generator value builder checks the count itself. }
  if isNilPy and (nCand = 1) and ProcIsGenerator[UMthProc_[cand[0]]] and
     ProcIsStackless[UMthProc_[cand[0]]] then
  begin
    Result := cand[0];
    Exit;
  end;

  { 2. probe the argument types, then rewind. CurTok is Tokens[TokPos-1], so
       restoring TokPos to that index and calling Next reproduces it exactly. }
  savedCurIdx := TokPos - 1;
  if (TokPos < TokCount) and (Tokens[TokPos].Kind = tkLParen) then
    lp := TokPos
  else if CurTok.Kind = tkLParen then
    lp := TokPos - 1
  else
    lp := -1;

  { An `array of const` LITERAL or an open-array constructor written as `[...]`
    in an argument position. The probe parses arguments with ParseArgExpr, which
    has no parameter to bind against, so it reads the '[' as a SET LITERAL and
    dies on "set item must be one character" -- and Error halts, so the probe's
    own "unsupported arg shape" escape further down is never reached. Both
    conditions are required: a bare '[' really may be a set (that parses fine),
    and an open-array param really may be handed a variable (that parses fine
    too). It is the combination the probe cannot survive.

    Answered BEFORE the probe runs, the same way the NilPy `**` case is answered
    above -- a shape the probe cannot parse has to be settled before it, not
    after. Selection then falls back to arity, which is exactly what these calls
    had before the probe existed. Making the probe parameter-aware instead is
    refactor-p-the-overload-probe-cannot-see-the-argument-match-channels.
    regression-test-core-test-arrayofconst-to-method-b287 }
  { …and the NilPy unpack shapes, for the same reason and with no candidate
    test: `*xs` cannot be parsed by the probe under ANY signature. }
  if isNilPy and ArgListHasStarUnpack(lp) then
  begin
    Result := FindUMethArity(ci, name, nExplicitArgs);
    Exit;
  end;

  bmask := ArgListBracketElemMask(lp);
  if bmask <> 0 then
  begin
    ok := False;
    for c := 0 to nCand - 1 do
    begin
      pi := UMthProc_[cand[c]];
      for j := UMthFirstParam(cand[c]) to Procs[pi].ParamCount - 1 do
        if (j < MAX_PROC_PARAMS) and Procs[pi].Params[j].IsArray then ok := True;
    end;
    if ok then
    begin
      { Narrow on the bracket SLOTS before giving up on types. A candidate is
        viable here only if EVERY bracketed argument lands on an array
        parameter of its own; `Skip: Boolean` at that slot does not become
        legal because the overload set contains an array somewhere else.

        A tySet parameter at a bracket slot VETOES the narrowing outright --
        the `[...]` really may be a set there, and the same veto is what
        ParamIsVarRecArray applies on the parse side, so the two decisions
        cannot disagree about which spelling won.

        With exactly one survivor that is the answer, and it is the answer FPC
        gives. With none or several, fall through to the arity behaviour these
        calls had before the probe existed -- unchanged, deliberately: the
        probe still cannot PARSE a bracket argument, so it cannot rank one. }
      nBr := 0; brOnly := -1; vetoed := False;
      nVR := 0; vrOnly := -1; nSet := 0;
      for c := 0 to nCand - 1 do
      begin
        pi := UMthProc_[cand[c]];
        okBr := True;
        okVR := True;
        okSet := True;
        for j := 0 to nExplicitArgs - 1 do
          if (j < 32) and ((bmask and (LongWord(1) shl j)) <> 0) then
          begin
            pj := UMthFirstParam(cand[c]) + j;
            if (pj >= MAX_PROC_PARAMS) or (pj >= Procs[pi].ParamCount) then
            begin
              okBr := False;
              okVR := False;
              okSet := False;
            end
            else
            begin
              if ParamOwnKind(pi, pj) = tySet then vetoed := True
              else okSet := False;
              if not Procs[pi].Params[pj].IsArray then okBr := False;
              if not ParamIsVarRecArrayAt(pi, pj) then okVR := False;
            end;
          end;
        if okBr then begin Inc(nBr); brOnly := cand[c]; end;
        if okBr and okVR then begin Inc(nVR); vrOnly := cand[c]; end;
        if okSet then Inc(nSet);
      end;
      if (nBr = 1) and not vetoed then
      begin
        Result := brOnly;
        Exit;
      end;
      { TWO OR MORE ARRAY CANDIDATES AT THE BRACKET SLOT, which the probe cannot
        rank because it cannot PARSE a `[...]` at all -- no parameter to bind
        against, so ParseArgExpr reads the '[' as a set literal and Error halts.
        It therefore has no element type with which to rank `array of Integer`
        against `array of const`, and the call fell through to arity, i.e. to
        first-declared. `c.P2(2, [7, 8])` ran the Integer body; fpc runs the
        array-of-const one, and reversing the two declarations flipped pxx.

        THE ANSWER NEEDS NO ARGUMENT TYPES, WHICH IS WHY THIS IS AVAILABLE
        WITHOUT FIXING THE PROBE: fpc prefers `array of const` at a bracket slot
        unconditionally. Measured 2026-09-09 against fpc 3.2.2, BOTH declaration
        orders, against `array of Integer`, `array of string`, `array of Double`
        and `array of Byte`, with element lists of integers, strings, floats and
        an EMPTY `[]`: `array of const` wins every one of those rows. It also
        wins where the elements could not possibly convert, so this is a rule
        about the PARAMETER and not about the literal.

        Between two non-const arrays fpc does rank by element type
        (`[7, 8]` takes `array of Integer` over `array of string` in both
        orders), and THAT still needs the probe -- so this narrows the ticket
        rather than closing its mechanism. With no varrec candidate, or more
        than one, the fall-through below is unchanged.
        bug-p-two-array-parameters-at-one-bracket-slot-are-decided-by-declaration-order }
      if (nBr > 1) and (nVR = 1) and not vetoed then
      begin
        Result := vrOnly;
        Exit;
      end;
      { TWO OR MORE PLAIN ARRAY CANDIDATES, RANKED BY WHAT THE ELEMENTS ARE.
        This is the residual the comment above handed to
        bug-p-two-non-const-array-overloads-at-a-bracket-slot-cannot-be-ranked-by-element-type,
        and the blocker it named was the wrong one: it said the probe cannot
        PARSE a `[...]`, which is true and does not matter, because fpc's rule
        needs the elements' CLASS and a class is readable from the tokens.
        A blocker names an input, not an answer.

        WHAT THIS FIXES IS A REFUSAL OF LEGAL CODE, not only a wrong pick. With
        `array of string` declared before `array of Integer`, `c.P(1, [7, 8])`
        was refused outright -- `incompatible types: cannot assign Integer to
        AnsiString` -- because arity handed the slot to the first-declared
        candidate and the committed parse then bound the literal to it. fpc
        compiles it and runs the Integer body, in BOTH declaration orders; so
        does the pinned compiler refuse it, so this is not a regression being
        repaired but a gap being closed.

        A TIE OR AN UNCLASSIFIABLE LIST FALLS THROUGH UNCHANGED. Ranking only
        decides when exactly one candidate scores best; equal scores, no viable
        candidate, or BEC_UNKNOWN all reach the same arity fallback these calls
        had before. That is deliberate -- a confident wrong answer here is a
        silently miscompiled argument, and the honest unknown costs nothing that
        was not already being paid. }
      if nBr + nSet > 1 then
      begin
        bcls := BEC_UNKNOWN;
        for j := 0 to nExplicitArgs - 1 do
          if (j < 32) and ((bmask and (LongWord(1) shl j)) <> 0) then
          begin
            bcls := BracketArgElemClass(lp, j);
            Break;   { rank on the FIRST bracketed slot; see the note below }
          end;
        if bcls <> BEC_UNKNOWN then
        begin
          bestRank := -1; bestCand := -1; nBest := 0;
          for c := 0 to nCand - 1 do
          begin
            pi := UMthProc_[cand[c]];
            okBr := True;
            rk := -1;
            for j := 0 to nExplicitArgs - 1 do
              if (j < 32) and ((bmask and (LongWord(1) shl j)) <> 0) then
              begin
                pj := UMthFirstParam(cand[c]) + j;
                if (pj >= MAX_PROC_PARAMS) or (pj >= Procs[pi].ParamCount) then
                  okBr := False
                else if rk < 0 then
                  rk := BracketCandRank(pi, pj, BracketArgElemClass(lp, j));
              end;
            candRk[c] := -1;
            if okBr then candRk[c] := rk;
            if okBr and (rk > 0) then
            begin
              if rk > bestRank then
              begin bestRank := rk; bestCand := cand[c]; nBest := 1; end
              else if rk = bestRank then Inc(nBest);
            end;
          end;
          if (nBest = 1) and (bestCand >= 0) then
          begin
            Result := bestCand;
            Exit;
          end;
          { SEVERAL TAKE THE LIST EQUALLY WELL: the other arguments decide, as
            in `s.Split([','], 2)` against a count and an options overload.
            The probe below steps over the brackets it cannot parse. }
          if (nBest > 1) and not isNilPy and (nExplicitArgs > 1) then
          begin
            i := 0;
            for c := 0 to nCand - 1 do
              if candRk[c] = bestRank then
              begin
                cand[i] := cand[c];
                Inc(i);
              end;
            nCand := i;
            brSkip := bmask;
          end;
        end;
      end;
      if brSkip = 0 then
      begin
        Result := FindUMethArity(ci, name, nExplicitArgs);
        Exit;
      end;
    end;
  end;

  nArgs := 0;
  for i := 0 to MAX_PROC_PARAMS - 1 do argIsNil[i] := False;
  for i := 0 to MAX_PROC_PARAMS - 1 do argKwTok[i] := -1;
  { The probe is a TRIAL parse, so it must not leave statements behind: a NilPy
    argument can hoist setup (a generator value allocates and seeds its
    instance, a list literal is built by statements), and those were queued
    once by the probe and again by the real parse -- `ys.extend(g(2))` made two
    generator instances and leaked the first. Parked here, dropped after. }
  if isNilPy then probeHoist := PyHoistPark;
  if (lp >= 0) and (nExplicitArgs > 0) then
  begin
    TokPos := lp + 1;
    Next;
    while (CurTok.Kind <> tkRParen) and (CurTok.Kind <> tkEOF) and
          (nArgs < MAX_PROC_PARAMS) do
    begin
      { NilPy `name=expr`: step over the keyword before probing, or the name is
        parsed as an expression and reported as an undefined variable — an
        OVERLOADED façade method could not be called with keyword arguments at
        all (`canvas.create_window((0,0), window=w)`). The name is RECORDED
        as well as stepped over. It used to be discarded here, on the ground
        that the probe "only needs the argument's TYPE; which parameter it
        binds to is settled later by PyKwArgIndex" -- true of what the loops
        below want to know, and false of how they INDEX, which is positional.
        See OverloadArgParamIdx. }
      if isNilPy and (CurTok.Kind = tkIdent) and
         (TokPos < TokCount) and (Tokens[TokPos].Kind = tkAssign) then
      begin
        argKwTok[nArgs] := TokPos - 1;   { CurTok IS the name; TokPos is its `=` }
        Next;   { the name }
        Next;   { the '=' }
      end;
      if (nArgs < 32) and ((brSkip and (LongWord(1) shl nArgs)) <> 0) then
      begin
        i := 0;
        repeat
          if (CurTok.Kind = tkLBrack) or (CurTok.Kind = tkLParen) then Inc(i)
          else if (CurTok.Kind = tkRBrack) or (CurTok.Kind = tkRParen) then Dec(i);
          Next;
        until (i = 0) or (CurTok.Kind = tkEOF);
        argTk[nArgs] := tyUnknown;
        argNode[nArgs] := -1;
        argRec[nArgs] := REC_NONE;
        Inc(nArgs);
        if CurTok.Kind = tkComma then begin Next; Continue; end else Break;
      end;
      { ParseArgExpr, not ParseExpr: under NilPy an argument obeys PYTHON
        precedence and grammar, so a tuple argument `(0, 0)` is one expression
        here. Probed with the Pascal chain it stopped at the comma, typed the
        argument Integer and counted the tuple as two — which then ranked a
        `(x, y: Integer)` overload above the tuple one. }
      i := TryDelphiBareProcArg;
      if i >= 0 then CurASTNode := i else ParseArgExpr;
      if DelphiMode and (ProcValueCalled(CurASTNode) <> CurASTNode) then
      begin
        { a procedural value no candidate takes as such: its result }
        ok := False;
        for c := 0 to nCand - 1 do
          if ParamWantsProcValue(UMthProc_[cand[c]], UMthFirstParam(cand[c]) + nArgs) then ok := True;
        if not ok then CurASTNode := ProcValueCalled(CurASTNode);
      end;
      argTk[nArgs] := ArgKindOf(CurASTNode);
      { the literal `nil`, for the single-candidate gate below. Read off the
        node here rather than through MatchArgNil[], which is the FREE path's
        side channel (pasparser_lval.inc:5704) and is not populated on this
        one — consulting it from here answered False for every nil and refused
        `SetOnKeyPtrCompare(nil)` across the whole fgl rung. }
      argIsNil[nArgs] := IsNilLiteralNode(CurASTNode);
      argNode[nArgs] := CurASTNode;   { for the channel fill below; the rewind restores
                                        TokPos only, so the node stays valid in the arena }
      { `@obj.Method` (AN_METHODREF) is typed tyPointer, but as an argument it
        fills a method-pointer parameter (TMethod / `of object`), so report it as
        tyRecord -- the rule both FREE-call paths already apply
        (pasparser_expr.inc, pasparser_stmt.inc). Missing here, a METHOD call
        refused `Bar.AddButton(t, 'Btn', @h.PickA)` as "(Integer, ShortString,
        Pointer)" while the identical free-function call compiled and fired.
        bug-p-the-address-of-a-method-is-typed-pointer-so-it-cannot-match-a-tmethod-parameter }
      if ASTKind[CurASTNode] = AN_METHODREF then argTk[nArgs] := tyRecord;
      if argTk[nArgs] = tyClass then
        argRec[nArgs] := ResolveNodeRec(CurASTNode)
      else
        argRec[nArgs] := REC_NONE;
      Inc(nArgs);
      if CurTok.Kind = tkComma then Next else Break;
    end;
  end;
  TokPos := savedCurIdx;
  Next;
  if isNilPy then PyHoistRestore(probeHoist);

  if nArgs <> nExplicitArgs then
  begin
    { probe disagreed with the token-level count (an unsupported arg shape) —
      keep the old behaviour rather than guess }
    Result := FindUMethArity(ci, name, nExplicitArgs);
    Exit;
  end;

  { 3. pick the candidate with the lowest total argument rank; ties keep the
       first-declared one (FPC's own tie-break). A candidate with any impossible
       argument is out. }
  best := -1;
  bestScore := 0;
  bestSign := 0;
  usePas := IsPascalFrontend and (nCand > 0);
  for j := 0 to nArgs - 1 do
    if (argTk[j] = tyVariant) or TypeIsPromoInt(argTk[j]) or (argKwTok[j] >= 0) then usePas := False;
  for c := 0 to nCand - 1 do
  begin
    pi := UMthProc_[cand[c]];
    RankClear;
    base := UMthFirstParam(cand[c]);
    ok := True;
    score := 0;
    signMiss := 0;
    for j := 0 to nArgs - 1 do
    begin
      if (j < 32) and ((brSkip and (LongWord(1) shl j)) <> 0) then continue;
      pj := OverloadArgParamIdx(pi, base, j, argKwTok[j]);
      if (pj < base) or (pj >= MAX_PROC_PARAMS) then continue;   { abstain: see the helper }
      { STORED kind on purpose: an array parameter is ranked by its ELEMENT
        against an argument that carries the same element tag, which is how
        `Test(la)` separates from `Test(array of LongInt)` at all. The two
        meanings are both wanted here, one per IsArray state. }
      rank := OverloadArgRank(ParamStoredKind(pi, pj), argTk[j]);
      if (rank >= 3) and (argTk[j] = tyRecord) and (argNode[j] >= 0) then
        if IntfFitsPointer(pi, pj, ResolveNodeRec(argNode[j])) then rank := 2;
      { an object is no routine
        bug-p-a-method-overload-on-a-procedural-type-takes-an-object }
      if PasSourceNow and (argTk[j] = tyClass) and not Procs[pi].Params[pj].IsArray then
        if (ProcParamProcSig[pi * MAX_PROC_PARAMS + pj] >= 0) or
           ((MethodPtrRecId <> REC_NONE) and (ProcParamRecId[pi * MAX_PROC_PARAMS + pj] = MethodPtrRecId)) then
          rank := 3;
      { CLASS-IDENTITY-aware refinement: two tyClass params tie at rank 0, so
        `Add(TJSONData)` vs `Add(TJSONObject)` picked whichever was declared
        first regardless of the argument's class. FPC picks the EXACT class,
        accepts an up-cast to an ancestor as merely compatible, and rejects an
        unrelated class. Both recs must be known — REC_NONE (nil, untagged)
        keeps the kind-level rank. (bug-pascal-overload-impl-decl-signature-match) }
      if (rank < 3) and (ParamStoredKind(pi, pj) = tyClass) and
         (argTk[j] = tyClass) then
      begin
        pRec := ProcParamRecId[pi * MAX_PROC_PARAMS + pj];
        aRec := argRec[j];
        if (pRec >= REC_UCLASS_BASE) and (aRec >= REC_UCLASS_BASE) and (pRec <> aRec) then
        begin
          upDist := 0;
          upCurr := aRec - REC_UCLASS_BASE;
          while (upCurr >= 0) and (upCurr <> pRec - REC_UCLASS_BASE) do
          begin
            Inc(upDist);
            upCurr := UClsParent[upCurr];
          end;
          { TObject is in no parent chain
            bug-p-a-method-overload-on-tobject-never-takes-an-object }
          if (upCurr < 0) and not (PasSourceNow and (pRec - REC_UCLASS_BASE = FindUClass('TObject'))) then
            rank := 3                         { unrelated class: impossible }
          else rank := 2;                     { ancestor up-cast: exact wins }
        end;
      end;
      { ...and the ELEMENT-aware refinement, the same shape as the class one
        above and for the same reason: two tyPointer params tie at rank 0, so
        `m(p: PChar)` and `m(p: PWideChar)` were picked by declaration order and
        a PWideChar argument ran the PChar body. Rank 2, not 3 -- the conversion
        is real and must stay available when it is the only candidate; what it
        must not do is beat an exact match. Covers the managed-string WIDTH
        twin as well, which ties the same way once WideString is not an alias.
        bug-p-a-pchar-and-a-pwidechar-parameter-are-one-overload }
      if (rank = 0) and OverloadArgElemMismatch(pi, pj, argNode[j], argTk[j]) then
        rank := 2;
      { `'ab'` is the characters of an `array of Char`, never an array of strings }
      if (argNode[j] >= 0) and Procs[pi].Params[pj].IsArray and IsPascalFrontend and
         (ASTKind[argNode[j]] = AN_STR_LIT) and
         (argTk[j] in [tyString, tyAnsiString, tyShortString, tyFixedString]) then
      begin
        if ParamStoredKind(pi, pj) = tyChar then
        begin
          if usePas then
          begin
            if ok then ok := RankMethodArg(pi, pj, argNode[j], tyChar, True);
          end
          else score := score + 1;
          continue;
        end;
        if ParamStoredKind(pi, pj) = tyAnsiString then rank := 3;
      end;
      if usePas then
      begin
        if ok then ok := RankMethodArg(pi, pj, argNode[j], argTk[j], rank < 3);
      end
      else if rank >= 3 then ok := False;
      score := score + rank;
      signMiss := signMiss + OverloadSignMiss(ParamStoredKind(pi, pj), argTk[j]);
    end;
    { The tie-break used to be "keep the first-declared", which for two integer
      parameters is the whole of the decision -- they tie at rank 1 by
      construction. Signedness is asked first now and declaration order still
      settles what it cannot separate. }
    if usePas then
    begin
      if ok and ((best < 0) or RankBetter) then
      begin
        best := cand[c];
        RankTake;
      end;
    end
    else if ok and ((best < 0) or (score < bestScore) or
               ((score = bestScore) and (signMiss < bestSign))) then
    begin
      best := cand[c];
      bestScore := score;
      bestSign := signMiss;
    end;
  end;

  { The single candidate IS the method; the only question the probe answers for
    it is whether its arguments are possible. Rank 3 is `not TypesCompatible`,
    the same predicate the free-call path rejects on, so this is reaching the
    shared answer rather than inventing a stricter one. }
  { ...AND THE CASE WHERE THE RANKER COULD NOT ACCEPT ANY OF THEM, which used to
    fall out of the bottom of this function into `FindUMethArity` -- the FIRST
    name match whose arity fits, i.e. a guess. Measured 2026-09-07: `TT` with
    `Take(LongInt)` and `Take(string)`, called with a record, ran the LongInt
    body and printed the record's first field as an integer; a Double and a
    TObject reached the same body as 0. fpc 3.2.2 refuses all three. Every
    candidate scored rank 3 (`not TypesCompatible`), so `best` stayed -1 and the
    blind fallback bound the call anyway -- the checking was already done and
    then discarded.

    THE FIX IS NOT "REFUSE WHEN best < 0". That is the unsound gate the
    allowlist below was written to avoid: rank is a KIND pair and four classes of
    legal call cannot be judged from one. It is to run the SAME check this gate
    already runs for a single candidate, over all of them, and refuse only when
    every candidate rejects the arguments through the shared predicate with the
    channels filled. When one accepts, the answer is exactly what it was before.
    bug-p-a-bare-method-overload-call-accepts-any-argument-type-and-runs-the-first-body }
  if ((nCand = 1) or (best < 0)) and (brSkip = 0) then
  begin
    { An ALLOWLIST, and deliberately a narrow one.

      The obvious gate — refuse whenever TypesCompatible says no — is UNSOUND
      here, and measuring it is the only reason that is known. Four distinct
      classes of legal call were refused, each traced to a channel this
      speculative probe does not have and the free-call path does:

        `CreateFmt('%s', [s])`      an `array of const` parameter, whose
                                    TypeKind is its ELEMENT kind  (MatchArgArray)
        `slist.Add('test', l)`      a generic type parameter, tyUnknown at the
                                    declaration                   (7 conformance
                                    programs and tgeneric9 between them)
        `SetOnKeyPtrCompare(nil)`   nil binds any reference-shaped parameter
                                                                  (MatchArgNil)
        `inherited Sort(ItemPtrCompare)`  a bare routine name as a procedural
                                    value, which the probe types as neither

      Each of those five side channels in pasparser_lval.inc exists because a
      previous agent hit the same wall: the KIND pair is not a sound predicate
      on its own. A denylist of exemptions would only be as complete as the
      corpora I happened to run, and an unsound gate that refuses a legal
      program is strictly worse than the looseness it replaces — the ticket
      notes the looseness is not a wrong answer, only a hidden one.

      So: refuse ONLY a reference-shaped argument bound to a string or numeric
      parameter. That is the shape the ticket was filed about (a `Pointer`
      reaching a `const AnsiString`, printing empty today and crashing the day
      the coercion is not benign), it cannot arise from any of the four classes
      above, and everything else abstains ON PURPOSE.

      Making the full check sound needs the probe to build an AN_ARG chain and
      run the free path's own populate-and-match, which means extracting that
      population out of pasparser_lval.inc into a helper both callers share.
      That is the real fix and it is a refactor, not this. }
    { ONE CANDIDATE OR ALL OF THEM, same body. With nCand = 1 this loop runs
      once over cand[0] and is exactly what it was. The channels are GLOBAL, so
      each candidate fills, asks and clears within its own iteration -- a fill
      left standing for the next candidate is the defect PyParseVariadicMinMax
      was filed for, one scope out. Stops at the first candidate that accepts:
      the QUESTION here is "are these arguments possible at all", not "which
      overload wins", and answering the second from this probe would override a
      ranking that has already run. }
    okAny := False;
    okCand := -1;
    c := 0;
    while (c < nCand) and not okAny do
    begin
    pi := UMthProc_[cand[c]];
    base := UMthFirstParam(cand[c]);

    { THE ARGUMENT-MATCH SIDE CHANNELS, filled here so this gate can reach the
      free path's own answer instead of re-deriving a weaker one from kinds.
      Step 2 of
      refactor-p-the-overload-probe-cannot-see-the-argument-match-channels.

      WHERE this sits is the whole safety argument, so it is stated rather than
      left to be re-derived. The channels are GLOBALS with no per-call
      lifetime, and this probe runs NESTED inside argument parsing -- a method
      call in an argument position (`a.M(b.N(x), y)`) runs a second probe
      inside the first one's parse loop. Filling from that loop would therefore
      let the inner probe overwrite the outer one's channels before the outer
      one had read them.

      So the fill happens HERE, after `TokPos := savedCurIdx; Next`, in a
      window that was measured to contain no parsing at all: from the rewind to
      the end of this function there is no Parse*, Next, Expect, Eat, Rewind*
      or recursive probe call. That is the same discipline
      MatchCallDelphiProcAddr keeps for its own fill -- fill, match, retry, all
      with the token stream untouched -- and it is the reason the nodes are
      carried in argNode[] rather than read off CurASTNode in the loop.

      Indexed by the PARAMETER slot pj, not by the argument slot j: Params[0]
      is Self on every method, so the channels and MatchArgRecMismatch must
      agree about which slot they mean, and the predicate reads Params[j] and
      MatchArg*[j] with ONE j. Under NilPy keywords OverloadArgParamIdx makes
      that mapping non-identity, which is the other reason not to assume j.

      Cleared again below: no caller of MatchProcCall* may be left reading a
      fill that was made for a different argument list, which is the defect
      fixed in PyParseVariadicMinMax. }
    for j := 0 to nArgs - 1 do
    begin
      pj := OverloadArgParamIdx(pi, base, j, argKwTok[j]);
      if (pj >= base) and (pj < MAX_PROC_PARAMS) then
        FillMatchArgChannelsAt(pj, argNode[j], argTk[j]);
    end;
    MatchArgRecValid := True;
    MatchArgAliasValid := True;
    MatchArgNilValid := True;
    MatchArgScalarValid := True;
    MatchArgArrayValid := True;
    MatchArgElemValid := True;
    MatchArgProcAddrValid := True;

    ok := True;
    { A NilPy `*args` / `**kwargs` METHOD HAS NOT BEEN PACKED YET, so its
      arguments are not in its parameter slots and comparing them there asks a
      question about the wrong pairing. `def take(self, a, *rest, **kw)` called
      as `b.take(1, 2, 3)` presents three Integers; after PyPackStarArgs the
      callee sees `a`, a LIST and a DICT. This check runs BEFORE that packing --
      the packing is done by the NilPy call site once the argument list is
      parsed -- so arguments 2 and 3 were matched against the list and dict
      parameters and refused: "no overload of take matches these arguments",
      test_nilpy_star_methods_and_targets, an auto-filed Track T RED.

      Skipped rather than made precise on purpose. The pre-pack argument list
      and the post-pack parameter list are DIFFERENT SHAPES, not a shifted
      version of one shape, so there is no j-to-pj mapping this loop could use;
      OverloadArgParamIdx answers about the declared slots, which is right for
      every caller that has already packed and wrong for this one. Restoring
      the pre-a79ea9af6 answer for exactly these procs is the narrow fix, and
      the wide one -- checking after packing -- belongs where the packing is.

      NOT A REGRESSION IN THE GATE'S OWN TERMS: a79ea9af6 measured zero change
      across the Pascal corpus, conformance and fgl, and NilPy is in none of
      those three. A green scoped to the populations it was measured on.
      regression-test-core-test-nilpy-star-methods-and-targets-2 }
    if (ProcPyStarIdx[pi] >= 0) or (ProcPyKwIdx[pi] >= 0) or ProcPyStarPascal[pi] then
      ok := True
    else
    for j := 0 to nArgs - 1 do
    begin
      pj := OverloadArgParamIdx(pi, base, j, argKwTok[j]);
      if (pj >= base) and (pj < MAX_PROC_PARAMS) then
      begin
        { The shared answer, reached rather than re-derived. This is the
          predicate the FREE path refuses on, and the asymmetry it removes was
          silent: `d.One(ia)` with `One(v: Integer)` and `ia: array[0..2] of
          Integer` compiled and printed the array's ADDRESS (4306992), while
          the identical free `One(ia)` was refused -- because the free path
          fills MatchArgArray and this probe could not. FPC 3.2.2 refuses both:
          "Incompatible type for arg no. 1: Got "TIA", expected "LongInt"".
          Measured on pin v403 too, so it is not a regression, it is the gap
          this ticket was filed about.
          bug-p-an-array-argument-binds-a-scalar-overload, method spelling. }
        { A scalar a user implicit operator converts into this RECORD
          parameter is accepted, as MatchProcCall's Phase 2d accepts it for a
          free call. Only here, after ranking: a candidate the ranker took
          (any built-in conversion) has already won, and fpc ranks the user
          conversion below all of them. IRCoerceCharArgToString wraps it.
          feature-p-an-implicit-conversion-operator-applies-to-a-call-argument }
        if ParamImplicitOpFor(pi, pj, argTk[j]) >= 0 then continue;
        if MatchArgRecMismatch(pi, pj, argTk[j]) then
        begin
          ok := False;
          if VarRowWidthNote(pi, pj, argTk[j]) <> '' then
            varNote := VarRowWidthNote(pi, pj, argTk[j]);
        end;
        if Procs[pi].Params[pj].IsArray then continue;
        if ProcParamUntyped[pi * MAX_PROC_PARAMS + pj] then continue;
        if argIsNil[j] then continue;
        { The UNION of what MatchProcCall's phases accept, not the one phase
          that asks about types. The free path reaches the looser answers by
          falling through to a later phase; this probe has rewound its token
          stream and gets one question, so it has to ask the union directly. }
        if not MatchParamAccepted(pi, pj, argTk[j]) then
          ok := False;
      end;
    end;
    { Nothing downstream may read a fill made for THIS argument list. }
    MatchArgProcAddrValid := False;
    MatchArgRecValid := False;
    MatchArgAliasValid := False;
    MatchArgNilValid := False;
    MatchArgScalarValid := False;
    MatchArgArrayValid := False;
    MatchArgElemValid := False;
      if ok then begin okAny := True; okCand := cand[c]; end;
      c := c + 1;
    end;   { candidate loop }
    if not okAny then
    begin
      { THE ARGUMENT TYPES, because the METHOD probe never populates
        OverloadReport and the FREE path does. Both sites print the same
        sentence and only one of them says anything a reader can act on: the
        free arm at pasparser_stmt.inc appends OverloadReport (argument types
        plus candidates), and this arm appended nothing at all, so a refusal
        here named the routine and left you to guess which argument it
        disliked. Measured 2026-09-06 on fcl-fpcunit: `no overload of
        AssertNullIntf matches these arguments` and not one word more, on a
        call whose two arguments are both spelled correctly at the call site --
        the whole cost of the row was that the compiler knew the answer and did
        not say it.

        Argument types ONLY, not candidates. This probe has REWOUND its token
        stream and asks the union of MatchProcCall's phases directly (see the
        note above), so it does not hold the per-candidate rejection reasons the
        free path's builder walks; printing a candidate list from here would
        mean re-deriving it against a different question and could disagree with
        the refusal it accompanies. Half a report that is true beats a whole one
        that is reconstructed. }
      rep := '';
      AppendChar(rep, Chr(10));
      rep := rep + '  argument types: (';
      { REFILL THE CHANNELS BY ARGUMENT INDEX BEFORE SPELLING. The candidate
        loop above fills them by PARAMETER slot pj (Params[0] is Self) and
        invalidates them at the end of every candidate's iteration, so by the
        time this printer runs there is nothing valid to read -- which is why
        this half spelled an array argument as its bare ELEMENT kind while the
        free path's candidate list spelled the parameter `array of record`.
        Refilling through the shared FillMatchArgChannelsAt rather than asking
        the node here keeps ONE place that knows what each channel means; a
        second derivation is the arm that would stay broken.
        Safe in this window for the reason the fill above documents: from the
        rewind to the end of this function nothing parses. Not cleared
        afterwards because Error halts. }
      for j := 0 to nExplicitArgs - 1 do
        if j < MAX_PROC_PARAMS then
          FillMatchArgChannelsAt(j, argNode[j], argTk[j]);
      MatchArgArrayValid := True;
      for j := 0 to nExplicitArgs - 1 do
      begin
        if j > 0 then rep := rep + ', ';
        rep := rep + ArgSpellingForReport(j, argTk[j]);
      end;
      rep := rep + ')';
      if varNote <> '' then
      begin
        AppendChar(rep, Chr(10));
        rep := rep + '  ' + varNote;
      end;
      { a trial of Nil Python's, where a name may not have its type yet }
      if not PyTypingPass then Error('no overload of ' + name + ' matches these arguments' + rep);
    end;
    { THE CANDIDATE THAT ACCEPTED, not the first whose arity fits. They were
      the same while every accepted shape was one the ranker also saw; an
      implicit operator is not, so `f(7)` against `f(s: string)` and
      `f(c: TCE)` would have bound the STRING body after the check found only
      TCE acceptable. feature-p-an-implicit-conversion-operator-applies-to-a-call-argument }
    if (nCand > 1) and (okCand >= 0) then Result := okCand
    else Result := FindUMethArity(ci, name, nExplicitArgs);
    Exit;
  end;

  if best < 0 then best := FindUMethArity(ci, name, nExplicitArgs);
  Result := best;
end;

{ `Read` / `Write` / `Readln` / `Writeln` at the CURRENT token, naming a METHOD of
  the enclosing class rather than the console intrinsic. The four names lex as
  intrinsic keyword tokens (paslexer.inc), so every position that expects an
  identifier has to ask this before dispatching -- pasparser_name.inc already
  re-admits them in member-NAME and method-NAME position, which is why the
  declaration and the qualified calls `Self.Read(b,c)` / `s.Read(b,c)` work.

  ONE predicate with two callers, deliberately. The statement arm
  (pasparser_stmt.inc, tkwriteln/tkwrite/tkReadln/tkRead) grew this test first
  for `bug-bare-read-write-in-method-hits-intrinsic`, and ParseFactorCore was
  never given it -- so `Read(B,C)` was a working STATEMENT and an
  `expected expression` in any EXPRESSION, which is the exact shape
  devdocs/dev/normalise-dont-special-case.md warns about: the second path is the
  one that stays broken. Widening it in one place now widens it for both.

  GATED ON A FOLLOWING `(` so a bare console `Write` / `Writeln` keeps the
  intrinsic path, and ARITY-GATED so a call no member could accept falls through
  to the intrinsic rather than binding to a member that cannot take it -- the
  arity gate is not optional politeness, it is
  bug-p-a-write-call-inside-a-method-named-write-binds-to-the-member-whatever-its-arity,
  where the copy that asked FindUMeth (name alone) wrote an empty file and
  returned True on x86-64 while refusing to build on three other targets. }
{ Is the token at index `ti` a BARE handle for record type `recId`? One core for
  three callers -- TextIOFileSym and FileIOFileSym below read it at the CURRENT
  token, and the call-site router reads it one token PAST an unconsumed `(`.
  The two CurTok-shaped predicates were byte-for-byte the same function with one
  record name changed, and a third copy taking an index would have been the
  point at which they started to drift.

  BARE means the next token is `,` or `)` -- not `f.field` / `f[i]`, since
  `WriteLn(f.Name)` is a console write of the string field, not a file write.
  SymOwnRecOf rather than the type KIND, so `var f: array[0..1] of Text` cannot
  be read as a handle: an array of Text carries TypeKind = tyRecord, and the old
  spelling said no only because AllocArray clears RecName.
  audit-a-typekind-tyrecord-is-not-a-guard-against-an-array-symbol }
function IOHandleSymAt(ti, recId: Integer): Integer;
var vidx: Integer;
begin
  Result := -1;
  if recId = REC_NONE then Exit;
  if (ti < 0) or (ti >= TokCount) then Exit;
  if Tokens[ti].Kind <> tkIdent then Exit;
  if not ((ti + 1 < TokCount) and (Tokens[ti + 1].Kind in [tkComma, tkRParen])) then Exit;
  vidx := OwnFieldBeatsSym(FindSym(GetTokenStr(ti)), GetTokenStr(ti));   { a field `ErrOutput` is not the file }
  if (vidx >= 0) and (SymOwnRecOf(vidx) = recId) then
    Result := vidx;
end;

function IOHandleDesigAt(ti, recId: Integer): Boolean;
{ The DESIGNATOR twin of IOHandleSymAt: is the argument starting at token `ti` a
  dotted chain (`r.F`, `Self.F`, a bare implicit-Self field) whose final type is
  `recId`, ending at the argument separator?

  IOHandleSymAt answers about a SYMBOL and cannot answer about a field, because
  a field has no Syms[] row. That was not a cosmetic limit. Measured 2026-09-06
  against fpc 3.2.2, with `F: Text` a class field:

    WriteLn(F, 'FIELD LINE');   -> printed `3FIELD LINE` ON THE CONSOLE and left
                                   the file created and EMPTY, exit 0. The `3`
                                   is the Text record itself, formatted as an
                                   ordinary write argument.
    while not EOF(F) ... ReadLn(F, s)  -> reads STDIN, so EOF never comes and
                                   the program HANGS.

  Both because the handle went unrecognised and the console path took the call.
  A silent wrong destination and a hang, from one missing lookup — and
  fcl-passrc's TFileLineReader (pscanner.pp:433) is exactly this shape, which is
  what found it.

  Token-level and conservative: anything it cannot resolve answers False and the
  behaviour is what it was. It does NOT accept an index or a dereference in the
  chain (`fs[i]`, `p^.F`) — those need the expression parser to answer and are
  left for whoever meets them.
  bug-p-a-text-file-reached-through-a-field-is-not-recognised-as-a-file-handle }
var k, rec, si: Integer; nm: AnsiString;
begin
  Result := False;
  if recId = REC_NONE then Exit;
  if (ti < 0) or (ti >= TokCount) then Exit;
  if Tokens[ti].Kind <> tkIdent then Exit;
  { the chain must START with a dot; the bare spelling is IOHandleSymAt's, and
    leaving it there keeps the console path byte-identical for every program
    that already worked }
  nm := GetTokenStr(ti);
  si := FindSym(nm);
  rec := REC_NONE;
  if si >= 0 then rec := SymOwnRecOf(si);
  { ...and the fallbacks are tried when the SYMBOL LOOKUP ANSWERED REC_NONE, not
    only when it found nothing. `Self` IS a symbol in a method and SymOwnRecOf
    answers REC_NONE for it, so an `else` here left `Self.F` unrecognised while
    the bare field worked -- measured: `WriteLn(Self.F, 'two')` printed `3two` on
    the console and left the file empty, with `WriteLn(F, 'one')` two lines away
    writing correctly. Two spellings of one construct, one of them silently
    wrong, which is the shape a bare-name-only guard produces every time. }
  if rec = REC_NONE then
  begin
    if (CurMethClass >= REC_UCLASS_BASE) and CaseEqual(nm, 'Self') then
      rec := CurMethClass
    else if CurMethClass >= REC_UCLASS_BASE then
      rec := RecFieldRecId(CurMethClass, nm);
  end;
  k := ti;
  while (rec <> REC_NONE) and (k + 2 < TokCount) and
        (Tokens[k + 1].Kind = tkDot) and (Tokens[k + 2].Kind = tkIdent) do
  begin
    rec := RecFieldRecId(rec, GetTokenStr(k + 2));
    k := k + 2;
  end;
  if (k = ti) and (si >= 0) then Exit;
  { a bare name that IS a symbol is IOHandleSymAt's answer, not this one; a bare
    name with no symbol can only be a field, which is exactly the gap. }
  if not ((k + 1 < TokCount) and (Tokens[k + 1].Kind in [tkComma, tkRParen])) then Exit;
  Result := rec = recId;
end;

{ Does the call starting at the CURRENT token pass a file handle as its FIRST
  argument? Asked with the routine name still unconsumed and `(` at Tokens[TokPos],
  so the first argument is Tokens[TokPos + 1].

  This is what decides `Write(f, x)` between the I/O intrinsic and a same-named
  METHOD of the enclosing class. No ordinary member takes a Text or a FileRec in
  first position by accident, so a file handle there is unambiguous -- whereas
  ARITY is not: a 2-parameter `Write(const Buffer; Count: Longint)` accepts
  `Write(f, 'payload')` on arity alone, and `const Buffer` is an untyped formal
  that accepts anything, so the type-directed overload probe does not rescue it.
  bug-p-a-two-argument-write-to-a-text-file-inside-a-class-with-a-write-member-silently-writes-nothing }
function CallFirstArgIsIOHandle: Boolean;
begin
  Result := False;
  if (TokPos >= TokCount) or (Tokens[TokPos].Kind <> tkLParen) then Exit;
  Result := (IOHandleSymAt(TokPos + 1, IORecType('text')) >= 0) or
            (IOHandleSymAt(TokPos + 1, IORecType('filerec')) >= 0) or
            { ...and the same question for a handle reached through a field --
              see IOHandleDesigAt. Without this arm a class with its own `Write`
              member takes the member for `Write(FLog, x)` on the same reasoning
              the bare case already rejects. }
            IOHandleDesigAt(TokPos + 1, IORecType('text')) or
            IOHandleDesigAt(TokPos + 1, IORecType('filerec'));
end;

function WithNamesIOHere: Boolean;
{ CurTok is Read, Write, ReadLn or WriteLn, and a member of a `with` operand has
  that name: the member is meant, as inside a method of its class. A text file as
  the first argument means the console routine.
  bug-p-write-inside-with-does-not-call-the-operands-method }
begin
  Result := False;
  if (WithStackDepth = 0) or not PasSourceNow then Exit;
  if not (CurTok.Kind in [tkRead, tkwrite, tkReadln, tkwriteln]) then Exit;
  if not (Tokens[TokPos].Kind in [tkLParen, tkSemicolon, tkEnd, tkElse]) then Exit;
  if TokPos > 1 then
    if Tokens[TokPos - 2].Kind = tkDot then Exit;   { System.Write }
  if Tokens[TokPos].Kind = tkLParen then
    if CallFirstArgIsIOHandle then Exit;
  Result := WithScopeTakesName(GetTokenStr(TokPos - 1));
end;

function IntrinsicNamesSelfMethodHere: Boolean;
var w, r: Integer;
begin
  Result := False;
  { ...and a type name with a token of its own: a method Byte or Double hides it.
    bug-p-a-method-named-like-a-type-is-taken-as-a-cast }
  if (CurTok.Kind in [tkInteger_T, tkBoolean_T, tkChar_T, tkString_T, tkReal_T, tkLongWord_T,
                      tkSingle_T, tkDouble_T, tkExtended_T]) and IsPascalFrontend and
     (not NilPyUserCode) and (CurProc >= 0) and (CurSelfClass >= REC_UCLASS_BASE) and
     (Tokens[TokPos].Kind = tkLParen) then
  begin
    Result := FindUMeth(SelfMemberCi(CurTok.SVal), CurTok.SVal) >= 0;
    Exit;
  end;
  { a method named Default, with or without arguments; `Default(T)` has no other
    spelling, so the member wins whenever there is one }
  if CurTok.Kind = tkDefault then
  begin
    Result := (CurProc >= 0) and (CurSelfClass >= REC_UCLASS_BASE) and
              (FindUMeth(SelfMemberCi(CurTok.SVal), CurTok.SVal) >= 0);
    { a parameter, variable, field or property of that name, likewise
      bug-p-a-parameter-named-default-is-not-an-argument }
    if not Result and IsPascalFrontend and not NilPyUserCode then
    begin
      Result := (FindSym(CurTok.SVal) >= 0) or SelfMemberTakesName(CurTok.SVal, -1);
      for w := 0 to WithStackDepth - 1 do
      begin
        r := ResolveNodeRec(WithStack[w]) - REC_UCLASS_BASE;
        if (r >= 0) and (r < UClsCount) and
           ((FindUField(r, CurTok.SVal) >= 0) or (FindUProp(r, CurTok.SVal) >= 0)) then Result := True;
      end;
    end;
    Exit;
  end;
  if not (CurTok.Kind in [tkRead, tkwrite, tkReadln, tkwriteln]) then Exit;
  if (CurProc < 0) or (CurSelfClass < REC_UCLASS_BASE) then Exit;
  if Tokens[TokPos].Kind <> tkLParen then Exit;
  { A FILE HANDLE in first position means the INTRINSIC, whatever a member's
    arity says. Arity alone is not enough and the gap was a silent wrong value:
    a 2-parameter `Write(const Buffer; Count: Longint)` accepts
    `Write(f, 'payload')` on arity, `const Buffer` is an untyped formal that
    accepts anything so the type-directed probe does not reject it either, and
    the call bound to the member -- file created, left EMPTY, exit 0. fpc 3.2.2
    refuses that source outright; we did neither, which is the one outcome
    nobody can act on.
    A member that genuinely WANTS a handle first is still reachable by
    qualifying (`Self.Write(f, n)`) -- the same escape hatch fpc makes you use
    to reach the intrinsic, pointed the other way. }
  if CallFirstArgIsIOHandle then Exit;
  Result := FindUMethArityStrict(SelfMemberCi(CurTok.SVal), CurTok.SVal,
                                 CountCallArgsAhead) >= 0;
end;

{ The same question about a GLOBAL routine: does a user-declared `Read` / `Write`
  / `Readln` / `Writeln` at unit or program level shadow the console intrinsic
  here? FPC's rule is plain shadowing -- measured against fpc 3.2.2, a program
  declaring `function Write(const s: string): Integer` has `Write('abcd')`
  return 4, the user routine, not a console write.

  SIBLING OF IntrinsicNamesSelfMethodHere ABOVE, carrying its three gates
  verbatim and for its reasons:

    * a following `(`, so a bare console `Write` / `Writeln` is untouched;
    * NOT a file handle in first position -- `Write(f, x)` is the intrinsic
      whatever a routine's arity says, which is
      bug-p-a-two-argument-write-to-a-text-file-inside-a-class-with-a-write-member-silently-writes-nothing
      pointed at free routines;
    * ARITY, so a console `Write(a, b, c)` in a program that also declares a
      one-argument `Write` still reaches the intrinsic instead of binding to a
      routine that cannot take it.

  THIS PREDICATE IS FALSE ON EVERY TREE THAT EXISTS TODAY, which is why the
  declaration widening in pasparser_proc.inc can land beside it: no unit in
  lib/rtl or the compiler can DECLARE such a routine (the header was refused),
  so FindProcArity cannot match one until somebody writes it. The behaviour
  change is scoped to source that is refused outright today.

  The METHOD predicate is asked first at both dispatch sites: an unqualified
  name inside a method means the member, and a global of the same name is what
  `Self.` exists to disambiguate away from -- the same precedence FPC has. }
function IntrinsicNamesGlobalRoutineHere: Boolean;
begin
  Result := False;
  if CurTok.Kind = tkDefault then
  begin
    Result := FindProc(CurTok.SVal) >= 0;
    Exit;
  end;
  if not (CurTok.Kind in [tkRead, tkwrite, tkReadln, tkwriteln]) then Exit;
  if (TokPos >= TokCount) or (Tokens[TokPos].Kind <> tkLParen) then Exit;
  if CallFirstArgIsIOHandle then Exit;
  Result := FindProcArity(CurTok.SVal, CountCallArgsAhead) >= 0;
end;

{ Does ANY constructor of class ci take an `array of const` / open array at explicit argument
  position argIdx (0-based, Self excluded)? The `TFoo.Create(args)` path parses its arguments
  BEFORE it picks the overload -- it has to, since it ranks the overloads by argument type --
  so it cannot ask the chosen signature whether a '[' is an array-of-const literal or a set.
  Asking whether ANY candidate wants one there is enough: `[` in that position has no other
  meaning for a constructor argument.

  Without this, `TJSONArray.Create([0, 'string', ...])` (fcl-json) parsed the literal as a SET
  and died on "set item must be one character" -- or, with an overloaded ctor, quietly picked
  the parameterless one and passed garbage. }
function ClassCtorWantsVarRecAt(ci, argIdx: Integer): Boolean;
var mi, mpi, base, cnt, k: Integer;
begin
  Result := False;
  if (ci < 0) or (ci >= UClsCount) then Exit;
  base := UClsMBase[ci];
  cnt := UClsMCount[ci];
  for k := 0 to cnt - 1 do
  begin
    mi := base + k;
    if not UMthIsCtor[mi] then continue;
    mpi := UMthProc_[mi];
    if mpi < 0 then continue;
    if (argIdx + 1) < Procs[mpi].ParamCount then
      if Procs[mpi].Params[argIdx + 1].IsArray then
      begin
        Result := True;
        Exit;
      end;
  end;
end;

function ClassCtorArraySigAt(ci, argIdx: Integer; const ctorName: AnsiString): Integer;
{ WHICH constructor wants an array at this argument slot, not WHETHER one does.

  ClassCtorWantsVarRecAt above answers the Boolean, and a Boolean is all the
  caller could act on: it sent EVERY `[...]` to ParseVarRecLiteralAST, so a
  constructor taking `const A: array of Integer` got a TVarRec vector and the
  callee read it with an Integer stride. Measured 2026-09-06:
  `TC.Create([10, 20, 30])` summed to 10 against fpc's 60, while `o.M([10, 20,
  30])` on the identical signature in the same file was correct -- the METHOD
  paths ask the two-armed question and the constructor path did not.

  Returning the Procs[] row lets the caller reach TryParseBracketArgForSlot, the
  same door every other call path now goes through, so the decision is written
  once rather than a tenth time.

  SCOPED TO ONE NAME, AND THAT IS A REGRESSION FIX, NOT A REFINEMENT. This
  routine used to scan every constructor of the class regardless of NAME, which
  was harmless while first-match ran (the called ctor was usually the first one
  declared) and became a wrong answer the moment the array-of-const preference
  below was added: `TC.Create([10, 20, 30])` against
  `constructor Create(const A: array of Integer)` found `CreateV(const A: array
  of const)` two lines further down the same class and parsed the bracket as a
  TVarRec vector -- sum 10 against fpc's 60, the exact defect
  test_a_bracket_argument_reaches_the_same_door_at_every_call_path was written
  to catch, reintroduced through the other half of the same predicate. Found by
  Track T's full tier at af0e5a0ad099 and by frankH; `gate.sh quick` was GREEN
  on the same tree. **`Create` and `CreateV` are two NAMES, not two overloads**,
  and fpc's preference is between overloads. The parent walk comes with the
  restriction: without it a class that inherits `Create` and declares
  `CreateX(array of Integer)` would name-miss on its own rows and answer with
  neither.

  AN `array of const` AT THE SLOT WINS OVER ANY OTHER ARRAY, and only then does
  first-match decide. This half of the ordering IS rankable and the comment here
  used to say it was not -- it argued that the bracket must be parsed before
  overload resolution can run, so there is nothing to rank the candidates by.
  True, and it rules out ranking by the ARGUMENT; fpc's actual rule needs no
  argument at all. Measured 2026-09-09 against fpc 3.2.2 on the method path, in
  both declaration orders, against Integer/string/Double/Byte element types and
  against an empty `[]`: `array of const` takes the slot every time. So the
  preference is a property of the PARAMETERS, available right here.

  Same change, same reason, as the nVR/vrOnly pass in FindUMethOverloadAhead --
  one property, two addresses, which is why the ticket covers both.

  WHAT IS STILL FIRST-MATCH: two non-const arrays differing only in element
  type. THAT needs the argument, so it needs the probe to become
  parameter-aware, and it is
  bug-p-two-non-const-array-overloads-at-a-bracket-slot-cannot-be-ranked-by-element-type.
  bug-p-two-array-parameters-at-one-bracket-slot-are-decided-by-declaration-order
  bug-p-the-bracket-argument-door-is-hand-written-at-every-call-path }
var mi, mpi, base, cnt, k, pass, curr: Integer;
    lo: AnsiString;
begin
  Result := -1;
  if (ci < 0) or (ci >= UClsCount) then Exit;
  lo := ULower(ctorName);
  for pass := 0 to 1 do
  begin
    curr := ci;
    while curr >= 0 do
    begin
      base := UClsMBase[curr];
      cnt := UClsMCount[curr];
      for k := 0 to cnt - 1 do
      begin
        mi := base + k;
        if not UMthIsCtor[mi] then continue;
        if not UMemberNameMatch(UMthNOff[mi], UMthNLen[mi], curr, ctorName, lo) then continue;
        mpi := UMthProc_[mi];
        if mpi < 0 then continue;
        if (argIdx + 1) < Procs[mpi].ParamCount then
          if Procs[mpi].Params[argIdx + 1].IsArray then
            if (pass = 1) or ParamIsVarRecArrayAt(mpi, argIdx + 1) then
            begin
              Result := mpi;
              Exit;
            end;
      end;
      curr := UClsParent[curr];
    end;
  end;
end;

function FindUCtorOverloadArgs(ci: Integer; argsHead: Integer): Integer;
{ Constructor overload selection from the ALREADY-PARSED argument list.

  Unlike a method call, a ctor's args are parsed BEFORE the ctor is chosen, so the
  argument types are sitting on the AST and no token probe is needed. Picking the
  first `Create` by name (the old behaviour) meant an overloaded ctor set always
  resolved to whichever Create was declared first — so `TFoo.Create('x')` against a
  parameterless first Create died with "too many arguments", and a same-arity set
  silently ran the wrong body. Same ranking as FindUMethOverloadAhead. }
const MAX_OVL_CAND = 32;
var usePas: Boolean;
  cand: array[0..MAX_OVL_CAND-1] of Integer;
  argTk: array[0..MAX_PROC_PARAMS-1] of TTypeKind;
  argNodeC: array[0..MAX_PROC_PARAMS-1] of Integer;   { the argument NODES, for the element-aware tie-break }
  nCand, nArgs, i, j, c, pi, want, curr, mbase, cnt, best: Integer;
  score, bestScore, rank, argSeq: Integer;
  signMiss, bestSign: Integer;   { the signedness tie-break -- OverloadSignMiss }
  pRec, aRec, upCurr: Integer;   { the class-identity refinement }
  ok: Boolean;
  lo, nm: AnsiString;
begin
  nm := UCtorName(ci);
  lo := ULower(nm);

  nArgs := 0;
  argSeq := argsHead;
  while (argSeq <> -1) and (nArgs < MAX_PROC_PARAMS) do
  begin
    argTk[nArgs] := ArgKindOf(ASTLeft[argSeq]);
    { a method reference fills a method-pointer parameter, as in FindUMethOverloadAhead }
    if ASTKind[ASTLeft[argSeq]] = AN_METHODREF then argTk[nArgs] := tyRecord;
    { the NODE too, not only its kind: the element-aware tie-break below asks
      about a managed string's width and a typed pointer's pointee, and neither
      is on the kind. Kept here rather than re-walked, because this loop is the
      one place the chain and the index line up. }
    argNodeC[nArgs] := ASTLeft[argSeq];
    Inc(nArgs);
    argSeq := ASTRight[argSeq];
  end;

  nCand := 0;
  curr := ci;
  while curr >= 0 do
  begin
    mbase := UClsMBase[curr];
    cnt   := UClsMCount[curr];
    i := 0;
    while i < cnt do
    begin
      if UMemberNameMatch(UMthNOff[mbase + i], UMthNLen[mbase + i], curr, nm, lo) then
      begin
        want := nArgs + 1;   { Self at 0 for every method, class methods included }
        if ProcArityMatches(UMthProc_[mbase + i], want) and (nCand < MAX_OVL_CAND) then
        begin
          cand[nCand] := mbase + i;
          Inc(nCand);
        end;
      end;
      Inc(i);
    end;
    { A Python __init__ REPLACES the base's — the type's own is what
      `Sub(arg)` runs, never an inherited constructor that happens to accept the
      same argument better. Ranking by argument TYPE picked the base's whenever
      the subclass's parameter was unannotated (i.e. a variant), so
      `class SettingsEditor(tk.Frame)` constructed a bare Frame and the
      subclass's body never ran. Pascal keeps the inherited-ctor lookup: FPC
      really does let `TSub.Create` resolve to the base's. }
    if isNilPy and (nCand > 0) then Break;
    curr := UClsParent[curr];
  end;

  if nCand = 0 then
  begin
    Result := FindUMeth(ci, UCtorName(ci));
    Exit;
  end;

  best := -1;
  bestScore := 0;
  bestSign := 0;
  usePas := IsPascalFrontend and (nCand > 0);
  for j := 0 to nArgs - 1 do
    if (argTk[j] = tyVariant) or TypeIsPromoInt(argTk[j]) then usePas := False;
  for c := 0 to nCand - 1 do
  begin
    pi := UMthProc_[cand[c]];
    RankClear;
    ok := True;
    score := 0;
    signMiss := 0;
    for j := 0 to nArgs - 1 do
    begin
      { STORED kind on purpose -- see the twin in FindUMethOverloadAhead. }
      rank := OverloadArgRank(ParamStoredKind(pi, 1 + j), argTk[j]);
      { CLASS IDENTITY, the twin of the refinement in FindUMethOverloadAhead:
        two tyClass parameters tie at rank 0 on the kind, so `K(b: TPyBytes)`
        and `K(l: TPyList)` ran whichever Create was declared first whatever
        the argument was -- silently, the wrong body on the wrong object. The
        exact class wins, an ancestor up-cast is merely compatible, and an
        unrelated class cannot bind. Both ids must be known; REC_NONE keeps
        the kind-level rank.
        bug-n-an-overloaded-constructor-is-picked-by-name-ignoring-argument-type }
      if (rank < 3) and (ParamStoredKind(pi, 1 + j) = tyClass) and
         (argTk[j] = tyClass) and (1 + j < MAX_PROC_PARAMS) then
      begin
        pRec := ProcParamRecId[pi * MAX_PROC_PARAMS + 1 + j];
        aRec := ResolveNodeRec(argNodeC[j]);
        if (pRec >= REC_UCLASS_BASE) and (aRec >= REC_UCLASS_BASE) and (pRec <> aRec) then
        begin
          upCurr := aRec - REC_UCLASS_BASE;
          while (upCurr >= 0) and (upCurr <> pRec - REC_UCLASS_BASE) do
            upCurr := UClsParent[upCurr];
          if upCurr < 0 then rank := 3 else rank := 2;
        end;
      end;
      { see the twin site in FindUMethOverloadAhead: two tyPointer (or two
        tyAnsiString) parameters tie at rank 0, and the part that separates them
        is not on the kind. }
      if (rank = 0) and OverloadArgElemMismatch(pi, 1 + j, argNodeC[j], argTk[j]) then
        rank := 2;
      if usePas and (1 + j < MAX_PROC_PARAMS) then
      begin
        if ok then ok := RankMethodArg(pi, 1 + j, argNodeC[j], argTk[j], rank < 3);
      end
      else if rank >= 3 then ok := False;
      score := score + rank;
      signMiss := signMiss + OverloadSignMiss(ParamStoredKind(pi, 1 + j), argTk[j]);
    end;
    { the twin of the tie-break in FindUMethOverloadAhead, same reason }
    if usePas then
    begin
      if ok and ((best < 0) or RankBetter) then
      begin
        best := cand[c];
        RankTake;
      end;
    end
    else if ok and ((best < 0) or (score < bestScore) or
               ((score = bestScore) and (signMiss < bestSign))) then
    begin
      best := cand[c];
      bestScore := score;
      bestSign := signMiss;
    end;
  end;

  if best < 0 then best := cand[0];
  Result := best;
end;

function IsVarArgLvalueCast(n: Integer): Boolean;
{ FPC "variable typecast" as a var/out argument: `Cardinal(FTokenLength)` —
  a cast over a plain lvalue. The address is the operand's (IRLowerAddress peels
  the cast, for BOTH kinds, and has since the interface-cast arm went in).
  Pascal Script's ParseToken call.

  A CLASS/INTERFACE cast counts and used to not. `ReleaseAndNil(TPasElement(
  InterfaceName))` — fcl-passrc pastree.pp:2101, and the destructor does it three
  times — was refused with `by-reference argument must be a variable`, while the
  identical shape spelled with a pointer cast compiled. Class references are all
  pointer-sized, so this is a same-size variable typecast by FPC's own rule, and
  the callee nilling `e` must nil the caller's variable: the whole point of
  ReleaseAndNil. An ENUMERATED PREDICATE one member short — the list was written
  when only the pointer spelling had a caller.

  `as` is deliberately NOT here, and it is the discriminator rather than an
  omission: `d as TBase` performs a checked conversion and yields a VALUE, and
  fpc refuses it in this position too — `Can't take the address of constant
  expressions` (measured, fpc 3.2.2). A hard cast reinterprets an lvalue; a
  checked cast produces one.
  bug-p-a-class-typecast-is-refused-as-a-by-reference-argument }
begin
  Result := (n >= 0) and
            ((ASTKind[n] = AN_PTR_CAST) or (ASTKind[n] = AN_CLASS_CAST)) and
            (ASTLeft[n] >= 0) and
            ((ASTKind[ASTLeft[n]] = AN_IDENT) or (ASTKind[ASTLeft[n]] = AN_FIELD) or
             (ASTKind[ASTLeft[n]] = AN_INDEX) or (ASTKind[ASTLeft[n]] = AN_DEREF));
end;

function ASTSubtreeRuns(n, depth: Integer): Boolean;
{ Does evaluating this subtree RUN anything -- a call of any kind, an
  assignment, an Inc/Dec, a comma sequence, a fresh array or object? Walked
  through ASTChildLeft/ASTChildRight, so a slot that holds a symbol or proc
  index is never read as a node. Too deep to see the bottom answers True: the
  caller then materialises once, which is always correct. }
begin
  Result := False;
  if n < 0 then Exit;
  if depth > 48 then begin Result := True; Exit; end;
  case ASTKind[n] of
    AN_CALL, AN_VIRTUAL_CALL, AN_CLASS_VIRTUAL_CALL, AN_INTF_CALL, AN_CALL_IND,
    AN_SYSCALL, AN_ASSIGN, AN_INCDEC, AN_COMPOUND_ASSIGN, AN_COMMA,
    AN_ARRAY_CTOR, AN_METACLASS_NEW:
      Result := True;
  else
    Result := ASTSubtreeRuns(ASTChildLeft(n), depth + 1) or
              ASTSubtreeRuns(ASTChildRight(n), depth + 1);
  end;
end;

function PureDesignator(n: Integer): Boolean;
{ A node that can be re-evaluated with no observable effect: a variable, a field
  or element of one, a dereference, or a cast over any of those. Callers that
  CloneAST an operand into several places need this — a call or an operator
  expression would run more than once.

  A cast recurses into its operand rather than being accepted outright: `(f() as
  T)` is a cast, and re-evaluating it re-calls f(). An `as` cast also re-runs its
  runtime type check per copy, which is wasteful but not observable.

  The SHAPE is not enough, and it was the whole test until 2026-09-26: an
  element, field or dereference counted as pure whatever sat BELOW it, so
  `a[Pick()]`, `F().x` and `F()^` were all "re-readable". Dispose cloned
  `Slots[Slot(i)]` three times -- Slot ran three times per Dispose and the
  block it freed was not the one it finalized (56 B/iter) -- and `a[F()].Free`
  had the same three calls. So the designator must also contain nothing that
  runs (ASTSubtreeRuns); both callers already materialise anything else into a
  hidden temp. }
var depth: Integer;
begin
  PureDesignator := False;
  depth := 0;
  while (n >= 0) and (depth < 32) do
  begin
    if (ASTKind[n] = AN_IDENT) or (ASTKind[n] = AN_FIELD) or
       (ASTKind[n] = AN_INDEX) or (ASTKind[n] = AN_DEREF) then
    begin
      PureDesignator := not ASTSubtreeRuns(n, 0);
      Exit;
    end;
    if (ASTKind[n] = AN_CLASS_CAST) or (ASTKind[n] = AN_PTR_CAST) or
       (ASTKind[n] = AN_AS_CAST) then
    begin
      n := ASTLeft[n];
      Inc(depth);
    end
    else
      Exit;
  end;
end;

function BuiltinFreeHere(node, recId: Integer; const fieldName: AnsiString;
                        afterNameTok: Integer): Boolean;
{ Is this `<designator>.Free;` — the built-in TObject.Free on a class instance
  with no user-declared Free — reached through a general member-access path?

  ParseStatementAST has recognised `obj.Free;` for a BARE IDENTIFIER for a long
  time, by matching the literal token shape `ident . Free ;`. Anything with a
  selector in front of it — `a[0].Free`, `d[0].Free`, `r.f.Free`, `h.f.Free`,
  `(o as T).Free` — misses that shape, falls through to ordinary member lookup,
  and dies as `"Free": no such member on this record/class`, because Free is
  not a member of any class the frontend knows. `FList[i].Free` is everyday
  Pascal, so that was a real hole
  (bug-p-free-and-destroy-only-work-on-a-simple-variable).

  The conditions, and why each is needed:
    - the base is a user CLASS, not a record (records are not freed);
    - the class declares no `Free` of its own — a user method named Free wins,
      exactly as the bare-identifier case already decides;
    - the token after the name ends a statement, so this is `x.Free;` and not
      a value position or a call with arguments. Same guard the existing case
      uses;
  THE FOURTH CONDITION IS GONE AND ITS REMOVAL IS THE FIX, not a relaxation.
  It read `PureDesignator(node)`, and it was correct for the desugaring it
  protected: GenMakeFreeObjectExpr CloneASTs its operand three times (nil test,
  Destroy, FreeMem), so a getter or a call would have run three times. But the
  guard turned that into a REFUSAL of everyday Pascal — `L.Objects[i].Free`,
  `b.Pick(i).Free`, and fcl-passrc pscanner.pp's `FStreams.Objects[i].Free` at
  :2729 and :2899 — reported as `"Free": no such member on this record/class`,
  a message about member lookup for a defect about evaluation, so the text
  pointed away from the cause. `b.FA[i].Free` on the same objects compiled,
  which is the three-row boundary in the ticket.

  GenMakeFreeObjectExpr now materialises a non-designator receiver into a
  hidden local and clones the LOCAL, so there is nothing left for this
  condition to protect. Deleting it without that change would have turned a
  refusal into a silently wrong program — three getter calls, one object freed.
  bug-p-free-on-a-computed-receiver-is-refused-because-the-desugaring-clones-it

  `x.Destroy;` of a class without a destructor is taken as well where TObject
  has no Destroy row yet, which is everywhere in a unit
  (EnsureTObjectRootMethodsEx). It differs from Free for nil only.
  bug-p-destroy-of-a-class-without-a-destructor-is-refused-in-a-unit }
begin
  BuiltinFreeHere :=
    (node >= 0) and (recId >= REC_UCLASS_BASE) and
    (not UClsIsRecord[recId - REC_UCLASS_BASE]) and
    (CaseEqual(fieldName, 'Free') or (PasSourceNow and CaseEqual(fieldName, 'Destroy'))) and
    (FindUMeth(recId - REC_UCLASS_BASE, fieldName) < 0) and
    (afterNameTok < TokCount) and
    (Tokens[afterNameTok].Kind in [tkSemicolon, tkEnd, tkElse]);
end;

procedure RequireValueHasMembers(recId: Integer; const fieldName: AnsiString);
{ The hole one step to the LEFT of RequireRecMember: recId = REC_NONE, i.e. the
  receiver is not a record or class AT ALL. RecFieldType's not-found default
  fires the same way, so the fallthrough read the VALUE'S OWN BYTES at offset 0
  and typed them tyInteger. With a `type helper for string` in scope,
  `s.Twice.Twice` printed 24929 — the two bytes of 'aa' as an Int32 — and
  `s.Twice.IsEmpty` printed 24929 as well, the trailing member silently dropped,
  because a helper method's return type resets recId to REC_NONE and the
  selector loop then kept going. `(F).Twice` printed 113, ord('q').
  bug-p-a-member-on-a-computed-value-silently-reads-the-values-own-bytes

  SEPARATE from RequireRecMember, and called from only the two COMPUTED-receiver
  sites, deliberately. Folding it into RequireRecMember put it on all four
  member-dispatch copies, and two of those are DEREF sites where REC_NONE is
  normal and harmless: `arr[i]^.Field` over an array-of-pointer-to-record leaves
  the parser's running recId at REC_NONE while the field still resolves
  correctly downstream, so the shared arm refused valid code
  (test_arr_of_ptr_elemrec_b354, regression at 10dada0b7689). REC_NONE means
  "no record id HERE"; only on a computed value does it also mean "and there
  never will be one". }
begin
  if recId = REC_NONE then
    ErrorRecover('"' + fieldName + '": this value has no members (only records, '
                 + 'classes, interfaces and variants do)');
end;

procedure RequireRecMember(recId: Integer; const fieldName: AnsiString);
{ Guard on the AN_FIELD fallthrough paths: a member name that resolved to
  NOTHING on a user record/class (no field, no method/property/class var —
  those all dispatched earlier) must ERROR. Without this, RecFieldType's
  not-found default (tyInteger at offset 0) let an undefined field COMPILE
  and read garbage (bug-pascal-undefined-field-on-empty-record-compiles).
  Builtin records keep the lax path — their field names are compiler-authored. }
begin
  if (recId >= REC_UCLASS_BASE) and
     (FindUField(recId - REC_UCLASS_BASE, fieldName) < 0) then
    { RECOVERABLE: the caller then falls into RecFieldType's not-found default
      (tyInteger at offset 0) and carries on reading the file, which is exactly
      what used to happen SILENTLY. Reporting it is what changed; nothing is
      emitted, because the driver halts on ErrCount before any output.
      feature-a-error-does-not-halt-so-a-parse-can-be-speculative }
    ErrorRecover('"' + fieldName + '": no such member on this record/class');
end;

function ParamIsConstVariant(pi, slot: Integer): Boolean;
{ True for a `const v: Variant` parameter — by-ref internally (boxed at
  IRLowerCallArg), but NEVER a genuine var-binding target, so an expression may
  bind to it. The by-ref argument VALIDATOR two call sites up already treats it
  that way; ByRefArgStartsExpression below needs the same fact to stop reading
  `obj.method(a + b)` as a bare lvalue.
  bug-a-const-variant-arg-expression-fails-outside-pyexprmode }
begin
  Result := (pi >= 0) and (slot >= 0) and (slot < MAX_PROC_PARAMS) and
            (slot < Procs[pi].ParamCount) and
            { STORED kind, and it answers True for `const a: array of Variant`
              because that is the ELEMENT's kind. RIGHT FOR THE WRONG REASON and
              deliberately left: the one caller asks "may an expression bind
              here", and an array-of-Variant parameter is not a var-binding
              target either. Correcting it changes pyparser.inc, which calls
              this from five sites, for no measured reason.
              refactor-p-a-parameters-own-kind-and-its-element-kind-are-one-field-and-the-name-says-neither }
            (ParamStoredKind(pi, slot) = tyVariant) and
            ProcParamIsConst[pi * MAX_PROC_PARAMS + slot];
end;

function ParamBindsAnExpression(pi, slot: Integer): Boolean;
{ THE PARAMETER IS BY-REF INTERNALLY AND IS STILL NOT A VAR-BINDING TARGET, so
  an argument that is an EXPRESSION rather than a bare lvalue may bind to it.
  That is the whole question ByRefArgStartsExpression needs answered, and it had
  exactly one answer -- `const Variant`. The second one is `const array of T`:

    procedure TCls.P(const r: array of LongInt);
    o.P(a + b);   -> wrong number of parameters in call to TCls.P

  The method argument loops parse a by-ref/array argument as a bare LVALUE
  unless this says otherwise, so `a` was the whole argument and the loop met `+`
  where it wanted `,` or `)` -- an ARITY diagnostic for an expression that was
  never read. The identical call to a FREE routine compiled, because that path
  reaches ParseExpr. Seven copies of the loop, one of them right.

  Kept as a UNION rather than by widening ParamIsConstVariant, because that
  predicate is also called from pyparser.inc and NilPy is a separate frontend.

  NOTE FOR refactor-p-a-parameters-own-kind-and-its-element-kind-are-one-field:
  ParamIsConstVariant tests `Params[slot].TypeKind = tyVariant` without asking
  IsArray, so it already answers True for `const a: array of Variant` -- the
  ELEMENT kind read as the parameter's own. It is harmless there (an array
  parameter is not a var-binding target either, so True is the answer this
  predicate's CALLER wanted) and it is a fourth landed instance of that field
  meaning two things. Left alone deliberately: correcting it would change
  behaviour in pyparser.inc for no measured reason. }
begin
  { THE UNION WAS TWO NAMED INSTANCES OF ONE RULE, and the rule is `const`.
    A `const` parameter takes a VALUE; the by-ref transport underneath it is an
    ABI decision the language does not expose, so an expression may always bind
    there. Only `var`, `out` and untyped are genuine var-binding targets, and
    those are exactly what this still answers False for -- the gate the clause
    in ByRefArgStartsExpression calls load-bearing is unchanged in the direction
    that matters (a call RESULT must not bind to a `var` parameter).

    The third instance is what forced it: `const p: TRec` -- by-ref because a
    record is, const because it is written const -- was neither a Variant nor an
    open array, so `FE.MC(CurPos)` reached the bare-lvalue arm and reported
    `undefined variable (CurPos)` for a perfectly good parameterless method,
    while `FE.MC(Self.CurPos)` and the identical call to a FREE routine both
    compiled. Enumerating const TYPES one defect at a time was going to keep
    producing this; the predicate now asks the question its own name asks.
    bug-p-a-parameterless-method-is-undefined-as-a-by-ref-argument }
  { ...AND THE OTHER PARAMETER THAT IS BY-REF ONLY UNDERNEATH: a plain
    BY-VALUE record over 8 bytes, which the ABI passes by address (IsRef)
    though the source wrote neither `var`, `out` nor `const`.
    `o.Take(l + 1)` with `Take(c: TCE)` stopped at the `+`, while the same
    call to a free routine compiled. ProcParamExplicitByRef is the
    source-level fact recorded before the ABI forces IsRef, which is the
    question here. feature-p-an-implicit-conversion-operator-applies-to-a-call-argument }
  Result := (pi >= 0) and (slot >= 0) and (slot < MAX_PROC_PARAMS) and
            (slot < Procs[pi].ParamCount) and
            (ProcParamIsConst[pi * MAX_PROC_PARAMS + slot] or
             { ...and an array written without `var` }
             ((Procs[pi].Params[slot].IsRef or Procs[pi].Params[slot].IsArray) and
              (not ProcParamUntyped[pi * MAX_PROC_PARAMS + slot]) and
              (not ProcParamExplicitByRef[pi * MAX_PROC_PARAMS + slot])));
end;

function ByRefArgStartsExpression(constVariantParam: Boolean): Boolean;
var bx, bd: Integer;
{ True when the next by-ref/array argument cannot be a bare variable lvalue:
  not an ident at all, or an ident that names no symbol and is followed by
  '(' — a type-cast lvalue like `PChar(s)^` / `Pointer(p)^` passed to a
  var/untyped parameter (bug-cast-deref-as-varparam-arg). Such args go
  through ParseExpr, whose cast/deref path yields an addressable node. }
begin
  if CurTok.Kind <> tkIdent then begin Result := True; Exit; end;
  { NilPy: a `const` parameter is by-ref, so a Python argument that merely
    STARTS with a name — `xs.append(a + b)` — was parsed as a bare lvalue and
    the parser stopped at the operator ("unexpected token" on the second
    operand). An ident followed by anything that continues an EXPRESSION rather
    than an lvalue is therefore an expression. The lvalue continuations are
    '.', '[' and '^'; ',' and ')' end a bare-variable argument.

    Gated on PyExprMode: Pascal's var-parameter binding must keep passing a
    bare variable by reference, and that path is under the self-host gate.
    Literal operands already worked, which is what hid this — only two NAMED
    operands hit it (bug-nilpy-expression-arg-to-a-const-param).

    ...and on constVariantParam, which lifts the same logic into PASCAL source
    for a `const Variant` parameter only. That parameter is by-ref internally
    but is never a genuine var-binding target, so there is no bare-lvalue
    requirement to protect — `pair.append(start + i)` failed in a plain Pascal
    unit (pylib.pas's own body) for exactly this reason. Genuine var/out/array
    by-ref params still require the gate.
    bug-a-const-variant-arg-expression-fails-outside-pyexprmode }
  if PyExprMode or constVariantParam then
  begin
    { Skip the whole lvalue CHAIN — `self._tok_quote_char`, `a.b[i].c` — and
      judge by what FOLLOWS it. One-token lookahead is not enough: uforth's
      operand is a field chain, so the next token is '.' either way. }
    bx := TokPos;
    while bx < TokCount do
    begin
      if (Tokens[bx].Kind = tkDot) and (bx + 1 < TokCount) and
         (Tokens[bx + 1].Kind = tkIdent) then
        bx := bx + 2
      else if Tokens[bx].Kind = tkCaret then
        Inc(bx)
      else if Tokens[bx].Kind = tkLBrack then
      begin
        bd := 0;
        while bx < TokCount do
        begin
          if Tokens[bx].Kind = tkLBrack then Inc(bd)
          else if Tokens[bx].Kind = tkRBrack then
          begin
            Dec(bd);
            if bd = 0 then begin Inc(bx); Break; end;
          end;
          Inc(bx);
        end;
      end
      else Break;
    end;
    if (bx < TokCount) and not (Tokens[bx].Kind in [tkComma, tkRParen]) then
    begin
      Result := True;
      Exit;
    end;
    { ...and a bare name that ENDS the argument (`obj.m(zero)`) is an expression
      when it names no symbol but DOES name a parameterless — or all-defaulted —
      function. It is a call producing a value, and a `const Variant` parameter
      takes values, so there is nothing to bind by reference.

      Without this the name fell to the bare-lvalue arm, reached ParseLValueAST
      with FindSym = -1, and came out as `undefined variable (zero)` — a
      diagnostic pointing at the ARGUMENT, naming a perfectly good function
      undefined, while the identical call through a FREE function compiled.

      Measured boundary: only METHOD + `const Variant` + a BARE name failed.
      By-value Variant, `const AnsiString`, and an explicit `zero()` (the `(`
      reaches the clause below) all compiled already.

      GATED, and the gate is load-bearing — this was tried ungated and it is a
      regression, not a generalisation. The method by-ref path has no validator
      that rejects a non-lvalue: it relies on this predicate answering False to
      force the bare-lvalue parse. Ungating therefore let a call RESULT bind to
      a genuine `var` parameter and the program COMPILED, where fpc says "Can't
      take the address of constant expressions". A wrong diagnostic beats a
      silent accept.
      bug-p-a-parameterless-function-is-undefined-as-a-method-call-argument }
    if NamedSym(CurTok.SVal) < 0 then
    begin
      { a string constant has no symbol
        bug-p-a-string-literal-as-an-untyped-const-argument-is-refused }
      if FindStrConst(CurTok.SVal) >= 0 then
      begin
        Result := True;
        Exit;
      end;
      bd := FindProc(CurTok.SVal);
      if (bd >= 0) and Procs[bd].IsFunc and
         ((Procs[bd].ParamCount = 0) or
          ProcParamHasDefault[bd * MAX_PROC_PARAMS + 0]) then
      begin
        Result := True;
        Exit;
      end;
      { ...AND THE METHOD SPELLING OF THE SAME NAME, which the clause above
        cannot see: a bare parameterless METHOD inside its own class body names
        no SYMBOL and no free PROC, so both lookups miss and the argument fell
        to the bare-lvalue arm. Same defect, same diagnostic, one scope out --
        `Engine.CreateElement(..., CurSourcePos, ...)` in fcl-passrc's
        pparser.pp is the real instance, and the reduced form is
        `FE.Make(Cur)` where `Cur` is a parameterless function method of the
        ENCLOSING class. Measured boundary: every other spelling of the same
        call already worked (`q := Cur`, `Own(Cur)`, `Free1(Cur)`, `Cur.Row`,
        `FE.Make(Self.Cur)`), so only the argument list of a call on a
        QUALIFIED receiver was affected -- the one path with no implicit-Self
        arm anywhere on it.

        Self is Params[0] on a method, so parameterless is ParamCount = 1 and
        the all-defaulted form starts at slot 1. SelfMemberCi is the same
        lookup order the bare-name paths use (a class HELPER in front of the
        extended class, for names the helper declares), so this cannot resolve
        a name those paths would resolve differently.
        bug-p-a-parameterless-method-is-undefined-as-a-by-ref-argument }
      if (CurSelfClass >= REC_UCLASS_BASE) and (CurProc >= 0) then
      begin
        bd := FindUMeth(SelfMemberCi(CurTok.SVal), CurTok.SVal);
        if bd >= 0 then bd := UMthProc_[bd];
        if (bd >= 0) and Procs[bd].IsFunc and (Procs[bd].ParamCount >= 1) and
           ((Procs[bd].ParamCount = 1) or
            ProcParamHasDefault[bd * MAX_PROC_PARAMS + 1]) then
        begin
          Result := True;
          Exit;
        end;
      end;
      { ...AND A MODULE-QUALIFIED MEMBER, which is the THIRD instance of the two
        bugs above and the one the lvalue-CHAIN skip at the top of this routine
        cannot reach. `math.pi` and `obj.field` are the same token shape -- ident
        dot ident, then ')' -- so the chain skip walks both and judges both
        bare-lvalue, and the module one then reaches ParseLValueAST with
        FindSym = -1 and dies as `undefined variable (math)`, naming the MODULE
        and not the member. Measured 2026-09-12: the same call through a FREE
        function compiles, `o.m(0 + math.pi)` compiles, and a CONSTRUCTED
        receiver compiles -- the identical asymmetry the two clauses above
        record, because those paths reach ParseArgExpr unconditionally.

        A module member is a VALUE READ, never a binding target, so answering
        True here is what the argument means. The test is the ROOT only: under
        this routine's gate the name cannot be a Pascal unit whose variable is a
        genuine var-binding target -- PyExprMode is false while an .npy
        program's Pascal RTL units are parsed, and a `const Variant` parameter
        is never a var-binding target at all (the gate's own comment above).

        Probed before it was written, not predicted: PyParseFactorCore ALREADY
        resolves this correctly through ConsumeUnitQualifier (unit 651 for
        `math`, `pi` resolved, TokPos 38). The bug was a SECOND reading of the
        same tokens from TokPos 37, so the fix is to stop the bare-lvalue arm
        claiming them -- NOT to add a unit door here, which would be a duplicate
        of one that already answered.
        bug-n-a-bare-module-attribute-is-undefined-as-a-whole-argument-to-a-method }
      if (TokPos + 1 < TokCount) and (Tokens[TokPos].Kind = tkDot) and
         (Tokens[TokPos + 1].Kind = tkIdent) and
         (FindUnitOrAlias(LowerCase(CurTok.SVal)) >= 0) then
      begin
        Result := True;
        Exit;
      end;
      { ...AND A MODELLED STDLIB VALUE, the fourth instance and the one the unit
        test above cannot see: `sys` is a deferred stdlib import, so it is no
        unit and no symbol, and `self.say(text, sys.stderr)` into an untyped
        (so `const Variant`, so by-ref) parameter died as `undefined variable
        (sys)`. The same argument to a FREE function compiled, because that
        path reaches ParseArgExpr unconditionally — the identical asymmetry all
        three clauses above record. A stream or `sys.argv` is a value read,
        never a binding target. Asked of the frontend through a region hook,
        because only NilPy knows which stdlib members it models. }
      if PyExprMode and FrontendStdlibValueAhead then
      begin
        Result := True;
        Exit;
      end;
    end;
  end;
  Result := (NamedSym(CurTok.SVal) < 0) and (TokPos < TokCount) and
            (Tokens[TokPos].Kind = tkLParen);
end;

function SelfMemberTakesName(const nm: AnsiString; qUnit: Integer): Boolean;
{ A bare `nm` in a method body names a field, property or class var of the
  class: it hides a builtin that is written without parentheses (Eof,
  ParamCount). Not in NilPy, where a member is always spelled self.x.
  bug-p-a-builtin-writes-the-global-instead-of-the-field-of-the-same-name }
begin
  SelfMemberTakesName := (qUnit = -1) and (not NilPyUserCode) and (CurSelfClass >= REC_UCLASS_BASE) and
    ((FindUField(SelfMemberCi(nm), nm) >= 0) or (FindUProp(SelfMemberCi(nm), nm) >= 0) or
     (FindClassVar(SelfMemberCi(nm), nm) >= 0));
end;

function OwnFieldBeatsSym(idx: Integer; const nm: AnsiString): Integer;
{ FPC scope order inside a method body: a MEMBER of the enclosing class --
  field, method, property, class var -- that is visible here beats
  any unit-level name of the same spelling (const, var, typed const); only a
  genuine local or parameter shadows the field. A name that bound to a unit
  symbol is demoted to "unbound" here, which is what lets the implicit-Self
  field paths — they all fire on `idx < 0` — resolve it instead.

  Every bare-name resolution site must call this, or reads and writes disagree:
  an earlier attempt that changed only the assignment path made `s := v` reach
  the field while `s[1]` still read the const, which is worse than a uniform
  error. Same rule the bare class-CONST path already implements.
  bug-unit-const-shadows-a-field. }
var m, ci: Integer;
begin
  Result := idx;
  if idx < 0 then Exit;
  if Syms[idx].Kind in [skLocal, skParam] then Exit;
  { `System.Output`: CurTok is what follows the qualifier }
  if PasSourceNow and (TokPos >= 3) and (Tokens[TokPos - 2].Kind = tkDot) and
     TokenCaseEqual(TokPos - 3, 'System') and TokenCaseEqual(TokPos - 1, nm) and
     ((TokPos < 4) or (Tokens[TokPos - 4].Kind <> tkDot)) then Exit;
  { needs a real Self to hang the field off: an instance/advanced-record method,
    never a class procedure (no Self) or a plain routine. }
  if (CurProc < 0) or ((CurSelfClass < REC_UCLASS_BASE) and (CurMethClass < REC_UCLASS_BASE)) then Exit;
  { ...nor the routine's own typed constant }
  if (Procs[CurProc].ScopeBase > 0) and (idx >= Procs[CurProc].ScopeBase) then Exit;
  { PYTHON INVERTS THIS RULE, so NilPy user code must not take it. There is no
    implicit Self in Python -- a member is spelled `self.x`, always -- so a BARE
    name in a method body has no business reaching a field at all, and demoting
    a perfectly good module global to make room for one produces a silently
    wrong VALUE rather than a diagnostic.

        MARGIN = 99
        class P:
            MARGIN = 14
            def show(self): return MARGIN     # CPython 99; we answered 14

    Measured 2026-09-10 on binary f45ed34d4012: FindSym returned the module
    symbol 537 six times in a row and this routine handed the caller -1, which
    is exactly what the doc comment above describes it doing, correctly, for
    Pascal. The implicit-Self paths downstream all fire on `idx < 0`, so the
    demotion IS the rewrite: `return MARGIN` came out as AN_FIELD over Self.

    Gated here rather than at the two call sites because of this routine's own
    rule -- every bare-name resolution site must agree, or reads and writes
    diverge -- and the statement half lives in a SHARED path (ParseStatementAST)
    that a NilPy assignment also goes through. One gate, both halves.

    NilPyUserCode, not isNilPy: an .npy program's Pascal RTL units are parsed
    with isNilPy true and PyExprMode false, and those units want FPC's rule.

    What survives: a class attribute with NO module-level name of the same
    spelling still resolves, because `idx` is already -1 there and this routine
    exits at the top. CPython raises NameError for that program, so it stays an
    upward-compatible widening -- which is what track N allows -- instead of a
    wrong answer, which it is not.
    bug-n-the-class-body-scope-is-wired-into-the-wrong-one-of-two-doors }
  if NilPyUserCode then Exit;
  if (CurSelfClass >= REC_UCLASS_BASE) and (Procs[CurProc].ParamCount > 0) then
  begin
    m := FindUField(CurSelfClass - REC_UCLASS_BASE, nm);
    if (m >= 0) and MemberVisHere(FieldDeclClass(m), UFldVis[m]) then begin Result := -1; Exit; end;
    ci := SelfMemberCi(nm);
    m := FindUMeth(ci, nm);
    if (m >= 0) and MemberVisHere(MethDeclClass(m), UMthVis[m]) then begin Result := -1; Exit; end;
    m := FindUProp(ci, nm);
    if m >= 0 then
    begin
      while (ci >= 0) and ((m < UClsPBase[ci]) or (m >= UClsPBase[ci] + UClsPCount[ci])) do ci := UClsParent[ci];
      if MemberVisHere(ci, UPropVis[m]) then begin Result := -1; Exit; end;
    end;
  end;
  { a class routine reaches class members only }
  if CurMethClass >= REC_UCLASS_BASE then
  begin
    ci := CurMethClass - REC_UCLASS_BASE;
    if ClassVarVisibleHere(ci, nm) then begin Result := -1; Exit; end;
    if CurSelfClass >= REC_UCLASS_BASE then Exit;
    m := FindUMeth(ci, nm);
    if (m >= 0) and UMthIsStatic[m] and MemberVisHere(MethDeclClass(m), UMthVis[m]) then begin Result := -1; Exit; end;
    m := FindUProp(ci, nm);
    if (m >= 0) and UPropIsClass[m] then Result := -1;
  end;
end;
