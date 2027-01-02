{ ===== pasparser_lval.inc — Pascal frontend: designators and selectors =======

  Carved out of pasparser_*.inc, byte-for-byte, by
  refactor-a-carve-out-plexer-pparser-so-p-owns-its-own-files.

  Owned by Track P (Pascal frontend). Included from compiler.pas at exactly the
  point it used to occupy, so include ORDER is unchanged — that is what makes
  the carve-out provable by the self-host fixedpoint rather than by reading it.

  Contents: everything that parses a DESIGNATOR — ParseLValueAST and the
  selector chain behind it (field, index, deref, class/record and metaclass
  member tails), lvalue address compilation, set and array-constructor
  literals, open-array and variant-record argument shapes, and the static
  `array of Char`-is-a-string rules.

  DO NOT factor anything here into a shared helper with pyparser.inc/cparser.inc.
  What is shared between frontends is the AST and the IR, never the parser:
  devdocs/dev/the-substrate-is-ast-and-ir-not-the-parser.md }

{ ===== a name that did not resolve =====

  Both halves of recovering from one, so the four sites that report it stay in
  step. Splitting them was how the three-way diagnostic below drifted between
  its copies in the first place (normalise-dont-special-case.md).

  ReportUndefinedName prints, counts, and RETURNS; PoisonSym then hands the
  parse an ordinary Integer variable under the failed name, so everything after
  it -- the assignment being parsed, the expression it sits in, the rest of the
  file -- carries on against a symbol that behaves. It is REGISTERED under that
  name, so a typo repeated five times is reported once rather than five times.

  Nothing is ever emitted from a poisoned parse: the driver halts on ErrCount
  after ParseProgram, before any output.
  feature-a-error-does-not-halt-so-a-parse-can-be-speculative }
{ ===== the indirect-call tail =====

  `(args)` applied to a value that is already known to be callable — a proc-var
  ident, a method-pointer field, or a procedural-type CAST. CurTok is on the
  '('; on return it is past the ')'.

  ONE copy of it, because there were about to be three: ParseProcVarCallAST and
  the anonymous proc-var arm inside ParseLValueAST had already written this loop
  out twice, and `TFn(p)(args)` needed a third. Two is a smell
  (root-cause-over-microfix.md), so the callers now differ only in how they
  produce the CALLEE NODE, which is the only thing that actually differs
  between them.

  `isMethodPtr` marks a 16-byte {Code, Data} method pointer, whose lowering
  injects Data as Self and calls Code; ASTSLen carries the flag, as it did in
  both originals.
  bug-p-cannot-call-directly-through-a-procedural-type-cast }
procedure ParseCastPostfixSuffix(var node: Integer; var tk: TTypeKind;
                                 var recName: Integer;
                                 aliasIdx: Integer;
                                 seedTk: TTypeKind; seedRec: Integer;
                                 seedDepth, seedBaseTk, seedBaseRec: Integer); forward;
  { the ONE postfix `^ / .field / [i]` walker — every opener with a suffix ends here }
procedure ApplyCallResultPtrSuffix(node, procIdx: Integer); forward;   { the ONE materialisation point for a suffix on a call RESULT — the index arm below hands array-returning calls to it }

function BracketListIsFollowedBy(k: TTokenKind): Boolean;
{ CurTok is a `[`: is its matching `]` directly followed by a `k`? }
var i, depth: Integer;
begin
  Result := False;
  depth := 1;
  i := TokPos;                        { the token AFTER CurTok's `[` }
  while (i < TokCount) and (depth > 0) do
  begin
    if Tokens[i].Kind = tkLBrack then Inc(depth)
    else if Tokens[i].Kind = tkRBrack then Dec(depth);
    Inc(i);
  end;
  Result := (depth = 0) and (i < TokCount) and (Tokens[i].Kind = k);
end;

function BracketArgIsTheWholeArgument: Boolean;
{ CurTok is the `[` at the HEAD of an argument. True when the matching `]`
  is immediately followed by `,` or `)` -- i.e. the bracket IS the argument
  rather than the LEFT OPERAND of something.

  WHY THIS EXISTS: the door below consumes a `[...]` as a complete argument, so
  a `[` at the head of an argument could never be an operator's left operand.
  Measured by frankS at 0aecf7ac8109, with the two rows that make it a door
  problem and not a concatenation problem:

    N(a + [4])     bracket NOT at the head          -> 4, correct
    t := [0] + a   same expression, statement position -> length 4, correct
    N([0] + a)     bracket AT the head              -> expected comma or close parenthesis

  Concatenation is fine and the operands are fine; the argument door is where
  `[0]` stops being an expression. Returning -1 hands the whole thing to the
  ordinary expression parser, which already parses this shape -- that is what
  the second row above proves, and it is why the fix is a REFUSAL to take the
  door rather than a continuation built into it.

  Bounded by TokCount, so a runaway `[` answers False and the normal path
  produces the normal diagnostic.
  bug-p-a-bracket-at-the-head-of-an-argument-cannot-be-an-operators-left-operand }
var i, depth: Integer;
begin
  Result := False;
  depth := 1;
  i := TokPos;                        { the token AFTER CurTok's `[` }
  while (i < TokCount) and (depth > 0) do
  begin
    if Tokens[i].Kind = tkLBrack then Inc(depth)
    else if Tokens[i].Kind = tkRBrack then Dec(depth);
    Inc(i);
  end;
  if depth <> 0 then Exit;            { unbalanced -- not ours to decide }
  if i >= TokCount then Exit;
  Result := (Tokens[i].Kind = tkComma) or (Tokens[i].Kind = tkRParen) or (Tokens[i].Kind in [tkSemicolon, tkEnd, tkElse, tkUntil]);
end;

function BracketSlotOwner(procIdx, slot: Integer): Integer;
{ procIdx is what a call of a plain routine found by NAME; the `[` under the
  cursor is argument `slot`. The overload whose parameter tells how to read it:
  of those that take this many arguments the best for the elements (the rule of
  a method call, BracketCandRank), `array of const` ahead of all.
  bug-p-an-overload-without-the-directive-hides-its-siblings-from-a-bracket-argument }
var i, rk, best, bestRk, cls, total, depth: Integer; tk: TTokenKind; hasSet: Boolean;
begin
  Result := procIdx;
  if (procIdx < 0) or (slot < 0) or (slot >= MAX_PROC_PARAMS) or not PasSourceNow then Exit;
  if Length(LastDotName(Procs[procIdx].Name)) <> Length(Procs[procIdx].Name) then Exit;
  { the arguments of the whole call }
  total := slot + 1; depth := 0; i := TokPos - 1;
  while i < TokCount do
  begin
    tk := Tokens[i].Kind;
    if tk = tkEOF then Exit;
    if (tk = tkLParen) or (tk = tkLBrack) then Inc(depth)
    else if (tk = tkRParen) or (tk = tkRBrack) then
    begin
      Dec(depth);
      if depth < 0 then Break;
    end
    else if (tk = tkComma) and (depth = 0) then Inc(total);
    Inc(i);
  end;
  cls := BracketArgElemClass(TokPos - 2, 0);
  best := -1; bestRk := -1; hasSet := False;
  i := ProcChainHead(Procs[procIdx].Name);
  while i >= 0 do
  begin
    if CaseEqual(Procs[i].Name, Procs[procIdx].Name) and
       ((ProcUnitIdx[i] = ProcUnitIdx[procIdx]) or ProcOverloadDirective[i]) and
       (Procs[i].ParamCount >= total) and
       ((Procs[i].ParamCount = total) or ProcParamHasDefault[i * MAX_PROC_PARAMS + total]) then
    begin
      if ParamOwnKind(i, slot) = tySet then hasSet := True;
      if ParamIsVarRecArrayAt(i, slot) then rk := 1000
      else
      begin
        rk := BracketCandRank(i, slot, cls);
        if (rk < 0) and Procs[i].Params[slot].IsArray then rk := 0;
      end;
      if (rk > bestRk) or ((rk = bestRk) and (i = procIdx)) then
      begin best := i; bestRk := rk; end;
    end;
    i := ProcHashNext[i];
  end;
  if (best < 0) or (hasSet and ((bestRk <= 0) or (bestRk = 1000))) then Exit;
  Result := best;
end;

function TryParseBracketArgForSlot(procIdx, slotIdx: Integer): Integer;
{ THE ONE PLACE THAT DECIDES WHETHER A `[...]` ARGUMENT IS A LITERAL VECTOR OR
  A SET. Returns the parsed node, or -1 for "not mine, parse it normally".

  The decision has to be made BEFORE overload resolution -- ParamIsVarRecArray's
  own note says why: the parser cannot even parse `[...]` without knowing which
  it is. It was asked on the DIRECT call path only, so an indirect call through
  a procedural type parsed every bracket as a set:

    TCb = procedure(const A: array of Integer);
    c := @Show;  c([7,8,9]);   -> Length(A) = 263845145632
    o := @s.M;   o([7,8,9]);   -> Length(A) = 0        (`of object`)

  against fpc 3.2.2's 3 for both, while the same callee called DIRECTLY, and the
  same indirect call passing a VARIABLE, were correct. Four of six rows agreed,
  and the wrong value was self-identifying once read: A[0] came back 896, which
  is the set bitmask for {7,8,9}. The program was printing its own misparse.

  A FUNCTION RATHER THAN A SECOND COPY. The direct site had grown four
  behaviours here -- the two below plus TryDelphiBareProcArg and SetLitCheckArg
  -- and the indirect site had none. Copying the block would have made the
  second copy that drifts; those last two arrived after this hole opened and are
  exactly what a copy loses. Only the bracket question is shared, because only
  it is common to both: each caller keeps its own default arm.
  bug-p-an-open-array-literal-loses-its-length-through-a-procedural-type-call }
begin
  Result := -1;
  { `TC.K(Rev)` in Delphi mode: a bare routine name. Asked here because every
    argument loop comes through this door.
    bug-p-a-bare-routine-name-is-refused-as-a-class-method-argument }
  if DelphiMode and (CurTok.Kind = tkIdent) then
  begin
    Result := TryDelphiBareProcArg;
    Exit;
  end;
  if CurTok.Kind <> tkLBrack then Exit;
  { A `[` that is the LEFT OPERAND of an operator is not an argument this door
    can answer for -- see BracketArgIsTheWholeArgument just above. }
  if not BracketArgIsTheWholeArgument then Exit;
  procIdx := BracketSlotOwner(procIdx, slotIdx);
  if ParamIsVarRecArray(procIdx, slotIdx) then
    Result := ParseVarRecLiteralAST
  else if ParamIsOpenArrayScalar(procIdx, slotIdx) then
  begin
    Result := ParseArrayCtorAST(ParamElemKind(procIdx, slotIdx),
      OpenArrayCtorRowLen(procIdx, slotIdx),
      ProcParamElemRowLo[procIdx * MAX_PROC_PARAMS + slotIdx]);
    { `array of string[N]`: the N, which the kind does not say. Slot SLen is
      the row's low bound only when there is a row.
      bug-p-an-array-constructor-of-short-strings-passes-garbage }
    if TypeIsFrozenString(ParamElemKind(procIdx, slotIdx)) and (ASTSOffset[Result] <= 0) then
      ASTSLen[Result] := ProcParamStrCap[procIdx * MAX_PROC_PARAMS + slotIdx]
    { ...and which record }
    else if (ParamElemKind(procIdx, slotIdx) = tyRecord) and (ASTSOffset[Result] <= 0) then
      ASTSLen[Result] := ParamOpenArrayRec(procIdx, slotIdx);
  end;
end;

procedure ParseSetterValue(mpi: Integer);
{ The value of `o.P := v` for a setter METHOD, left in CurASTNode: the last
  argument of a call and converted like one -- a list for an array parameter, an
  implicit operator, a PChar for a string.
  bug-p-a-property-setter-skips-the-argument-conversions }
var slot, n: Integer;
begin
  if (not IsPascalFrontend) or (mpi < 0) or (mpi >= ProcCount) then begin ParseExpr; Exit; end;
  slot := Procs[mpi].ParamCount - 1;
  n := TryParseBracketArgForSlot(mpi, slot);
  if n < 0 then begin ParseExpr; n := CurASTNode; end;
  n := ImplicitOpArgNode(mpi, slot, n);
  CoerceCharLitArg(mpi, slot, n);
  CurASTNode := n;
end;

function BuildIndirectCallAST(calleeNode, sigPi: Integer; isMethodPtr: Boolean): Integer;
var argsHead, lastArg, argSeq, nArgs, callIndNode, argNode: Integer;
begin
  Expect(tkLParen, '(');
  argsHead := -1; lastArg := -1; nArgs := 0;
  while CurTok.Kind <> tkRParen do
  begin
    { A signature row IS a Procs[] index, so the bracket question is answerable
      here with what this function already holds -- the same argument this
      file's suffix handoff makes forty lines down. nArgs is the slot. }
    argNode := TryParseBracketArgForSlot(sigPi, nArgs);
    if argNode >= 0 then CurASTNode := argNode else ParseExpr;
    CurASTNode := ImplicitOpArgNode(sigPi, nArgs, CurASTNode);
    argSeq := AllocNode(AN_ARG);
    ASTLeft[argSeq] := CurASTNode;
    if argsHead = -1 then argsHead := argSeq
    else ASTRight[lastArg] := argSeq;
    lastArg := argSeq;
    Inc(nArgs);
    if CurTok.Kind = tkComma then Next
    else if CurTok.Kind <> tkRParen then Error('expected comma or close parenthesis');
  end;
  Expect(tkRParen, ')');
  if nArgs > Procs[sigPi].ParamCount then
    Error('procedural call: wrong number of arguments');
  callIndNode := AllocNode(AN_CALL_IND);
  ASTLeft[callIndNode]  := argsHead;
  { A SHORT argument list is legal exactly when the remaining parameters carry
    declared defaults, which is what the DIRECT path has always done and what
    this path could not do while ParseProcTypeSignature refused to parse a
    default at all. Now that `TCb = procedure(a: Integer; b: Integer = 7)`
    declares one, `c(1)` has to fill it -- and the arity check above had to stop
    being an equality, because a short list is no longer a wrong count.

    The order matters: FillDefaultArgs writes ASTLeft[callNode] itself when the
    list was empty, so the node has to exist before the fill and the fill has to
    happen before ASTLeft is read for anything else.

    NOT ParamsDefaultedFrom's caller's job to check every remaining slot: Pascal
    requires defaults to be trailing, so the first missing one having a default
    is the whole question, and this is the same guard CanFillDefaultsFrom asks
    on the direct path.
    bug-p-a-procedural-types-parameter-cannot-carry-a-default-value }
  if nArgs < Procs[sigPi].ParamCount then
  begin
    if not ParamsDefaultedFrom(sigPi, nArgs) then
      Error('procedural call: wrong number of arguments');
    FillDefaultArgs(sigPi, nArgs, callIndNode, lastArg);
  end;
  ASTRight[callIndNode] := calleeNode;
  ASTIVal[callIndNode]  := sigPi;
  ASTTk[callIndNode]    := Ord(Procs[sigPi].RetType);
  if isMethodPtr then ASTSLen[callIndNode] := 1 else ASTSLen[callIndNode] := 0;

  { …and a SUFFIX on the result -- `fp(8).c`, `mp(8).c`, `TF(p)(8).c` -- handed
    to ApplyCallResultPtrSuffix, which its own forward declaration calls "the
    ONE materialisation point for a suffix on a call RESULT". It takes a Procs[]
    index and a signature row IS one, so no signature-only entry point is
    needed: `Procs[sigPi].RetType` and every `ProcRet*[sigPi]` column it reads
    are populated for a procedural type exactly as for a declared routine.

    Here rather than at the three callers, because this function already exists
    to stop the argument loop being written a fourth time and the suffix
    question has the same shape -- ParseProcVarCallAST (`fp(8)`),
    ParseLValueAST's method-pointer ident arm (`mp(8)`) and the procedural-cast
    arm in pasparser_expr.inc (`TF(p)(8)`) all reached the `.` with a finished
    call node in hand and none of them asked. Member access on a DIRECT call
    result has worked since feature-member-access-on-call-result; the indirect
    spellings just never reached the helper.

    NOT in NilPy: ParseProcVarCallAST may still wrap this node
    (PyWrapHeapCallableCall reads ASTLeft off it to rebuild the call), and a
    suffix node would hand that wrapper the wrong shape. NilPy's selectors are
    its own twin anyway -- PyParseClassRecordSelectors -- so this is the region
    carve holding, not an exception being carved.
    bug-p-member-access-on-a-procedural-variable-call-result-is-rejected }
  if (not PyExprMode) and (CurTok.Kind in [tkDot, tkLBrack, tkCaret, tkLParen]) then
  begin
    ApplyCallResultPtrSuffix(callIndNode, sigPi);
    BuildIndirectCallAST := CurASTNode;
    Exit;
  end;

  BuildIndirectCallAST := callIndNode;
end;

procedure CallProcValueSuffix(var node: Integer; var tk: TTypeKind; sigPi: Integer);
{ `(args)` after a value of the procedural type whose signature is sigPi (-1 =
  not procedural): the call replaces the node. }
begin
  if (sigPi < 0) or (CurTok.Kind <> tkLParen) then Exit;
  if (tk <> tyPointer) and (tk <> tyRecord) then Exit;
  node := BuildIndirectCallAST(node, sigPi, tk = tyRecord);
  tk := Procs[sigPi].RetType;
end;

procedure ReportUndefinedName(const nm: AnsiString);
begin
  ErrorIdent := nm;
  if HiddenByDeclOrder(nm) then
    ErrorRecover('undefined variable — it is a global declared later, declare it before use')
  else if HiddenByForwardOrder(nm) then
    ErrorRecover('routine used before its declaration — define it above, or add a forward; declaration (--strict/require-forward)')
  else
    ErrorRecover('undefined variable');
end;

{ Consume a balanced (...) group starting at the current token, so a recovered
  statement does not leave its argument list behind for the statement parser to
  choke on. `NoSuchProc(1, 2);` is a CALL to a name that does not exist, and a
  stand-in VARIABLE cannot absorb the arguments — the second diagnostic was
  `unexpected token`, which says nothing and buries the one that mattered.
  feature-a-error-does-not-halt-so-a-parse-can-be-speculative }
procedure SkipParenGroup;
var depth: Integer;
begin
  if CurTok.Kind <> tkLParen then Exit;
  depth := 0;
  while CurTok.Kind <> tkEOF do
  begin
    if CurTok.Kind = tkLParen then Inc(depth)
    else if CurTok.Kind = tkRParen then
    begin
      Dec(depth);
      if depth = 0 then begin Next; Exit; end;
    end;
    Next;
  end;
end;

function PoisonSym(const nm: AnsiString): Integer;
begin
  { the same shape --auto-locals mints for an undeclared name, minus the warning
    and minus any chance of reaching codegen. A plain scalar deliberately: the
    point is a symbol no later check has to special-case. }
  LastTypeIsSub := False;
  LastTypeRecId := REC_NONE;
  Result := AllocVar(nm, tyInteger);
  if PoisonSymCount < MAX_REPORTED_ERRORS then
  begin
    PoisonSyms[PoisonSymCount] := Result;
    Inc(PoisonSymCount);
  end;
end;

function SymIsPoisoned(idx: Integer): Boolean;
var i: Integer;
begin
  Result := False;
  if idx < 0 then Exit;
  for i := 0 to PoisonSymCount - 1 do
    if PoisonSyms[i] = idx then begin Result := True; Exit; end;
end;

{ Does this expression's value come from a name that did not resolve?

  The stand-in PoisonSym mints is an Integer, and an Integer is a fact about the
  RECOVERY, not about the program -- so any later check that reads its type is
  describing something the user never wrote. `Length(NoSuchVar)` said
  "undefined variable (NoSuchVar)" and then "Length needs a string, an array or
  a PChar, not Integer": one real diagnostic and one about the compiler's own
  invention, on the same line, where fpc reports exactly one.

  Recurses through the operators an enclosing expression can wrap it in, so
  `Length(NoSuchVar + 'x')` is quiet for the same reason.
  feature-a-error-does-not-halt-so-a-parse-can-be-speculative }
function ASTIsPoisoned(node: Integer): Boolean;
begin
  Result := False;
  if node < 0 then Exit;
  if PoisonSymCount = 0 then Exit;
  case ASTKind[node] of
    AN_IDENT: Result := SymIsPoisoned(ASTIVal[node]);
    AN_NEG, AN_NOT, AN_DEREF, AN_ADDR, AN_PTR_CAST:
      Result := ASTIsPoisoned(ASTLeft[node]);
    AN_BINOP, AN_INDEX, AN_FIELD:
      Result := ASTIsPoisoned(ASTLeft[node]) or ASTIsPoisoned(ASTRight[node]);
  end;
end;

{ …and the VALUE-shaped half, which the caller in expression position needs and
  which was being written out longhand at each site. Swallow an argument list if
  one follows (a stand-in VARIABLE cannot absorb `(1, 2)`, and the leftover
  parens bury the real diagnostic under `unexpected token`), then hand back an
  ordinary Integer node: every enclosing operator accepts one, so
  `i := TC.NoSuchMethod + 1` reports the member and does NOT produce a second
  complaint about the `+` that never got an operand.
  feature-a-error-does-not-halt-so-a-parse-can-be-speculative }
function PoisonValueNode(const nm: AnsiString; var tk: TTypeKind;
                         var recName: Integer): Integer;
begin
  if CurTok.Kind = tkLParen then SkipParenGroup;
  Result := AllocNode(AN_IDENT);
  ASTIVal[Result] := PoisonSym(nm);
  ASTTk[Result] := Ord(tyInteger);
  tk := tyInteger;
  recName := REC_NONE;
end;

function IndexDynArrayValue(node, elemTk, elemRec, dynDepth, tailRec: Integer; var outTk: TTypeKind): Integer; forward;   { the ONE materialisation point for a suffix on a dyn-array VALUE }

procedure StampDerefFromShape(derefNode: Integer; var node: Integer;
                             var tk: TTypeKind; var recName: Integer);
{ Finish a `^` whose pointee CANNOT be answered from the opener, and stamp the
  deref node the way the main chain stamps its own.

  Three hand-rolled postfix walks each learned the same lesson separately and
  each wrote this block out by hand: once the walk has left the thing the
  opener described -- a call RESULT after the first `^`, a cast's chain after
  it was handed to ParseClassRecordSelectors -- the value in hand is a FIELD or
  an ELEMENT with a pointee of its own, and answering from the opener's alias
  or the call's element type tags the deref with something unrelated. The bytes
  were always right; only the TAG was wrong, which is why every instance of it
  was found as a silently wrong PRINT rather than as an error.

  So this is the shared body, not a fourth copy: the encoding it writes is the
  one every AN_DEREF in the tree carries (levels REMAINING in ASTSOffset, the
  ultimate base in ASTSLen/ASTIVal), and IsNodePChar and IRPointerStride read
  exactly those. refactor-p-three-hand-rolled-postfix-loops. }
var rem, baseTk, baseRec: Integer;
begin
  rem := 0; baseTk := Ord(tyUnknown); baseRec := REC_NONE;
  ResolveDerefShape(node, tk, recName, rem, baseTk, baseRec);
  ASTSOffset[derefNode] := rem;
  ASTSLen[derefNode]    := baseTk;
  if baseRec > 0 then ASTIVal[derefNode] := baseRec;
  ASTTk[derefNode]      := StrValTk(tk);
  node := derefNode;
end;

function PtrToArrElement(var node: Integer; tk: TTypeKind): Boolean;
{ Outside mode delphi `p[i]`, p a pointer to a fixed array, is `(p + i)^`: the
  i-th whole array. True = node is the sum and CurTok reads as the caret.
  bug-p-arithmetic-on-a-pointer-to-an-array-steps-one-element }
var ai, sum: Integer; one: array[0..0] of TRawToken;
begin
  Result := False;
  ai := PtrPointeeArrAi(node);
  if ai < 0 then Exit;
  Next;
  ParseExpr;
  sum := AllocNode(AN_BINOP);
  ASTLeft[sum] := node; ASTRight[sum] := CurASTNode;
  ASTIVal[sum] := Ord(tkPlus);
  ASTTk[sum] := Ord(tyPointer);
  node := sum;
  if CurTok.Kind = tkComma then
  begin
    { `p[1, 2]` is `p[1][2]` }
    one[0] := Tokens[TokPos - 1];
    one[0].Kind := tkRBrack;
    Tokens[TokPos - 1].Kind := tkLBrack;
    InsertTokens(TokPos - 1, one, 1);
    CurTok.Kind := tkRBrack;
  end;
  if CurTok.Kind <> tkRBrack then Expect(tkRBrack, ']');
  CurTok.Kind := tkCaret;   { this once: the source keeps its bracket }
  Result := True;
end;

function DelphiArrPtrSubscript(var node: Integer; tk: TTypeKind): Boolean;
{ Mode delphi: `p[i]` with p a pointer to an array is `p^[i]`. True = the caret
  now stands before the `[` CurTok was on.
  bug-p-a-subscript-of-a-pointer-to-an-array-in-mode-delphi-reads-other-memory }
var der, l, lo: Integer; one: array[0..0] of TRawToken;
begin
  Result := False;
  if (not PasSourceNow) or (tk <> tyPointer) or (CurTok.Kind <> tkLBrack) then Exit;
  if IsNodeArray(node) or (NodeDynDepth(node) > 0) or NodeFixedRowInfo(node, l, lo) then Exit;
  if not DelphiMode then
  begin
    Result := PtrToArrElement(node, tk);
    Exit;
  end;
  der := AllocNode(AN_DEREF);
  ASTLeft[der] := node;
  if DerefPtrElemArrAi(der) < 0 then
    if DerefPtrArraySymAny(der) < 0 then Exit;
  one[0] := Tokens[TokPos - 1];
  one[0].Kind := tkCaret;
  InsertTokens(TokPos - 1, one, 1);
  CurTok.Kind := tkCaret;
  Result := True;
end;

function PasSubIntLit(v: Integer): Integer;
begin
  Result := AllocNode(AN_INT_LIT);
  ASTIVal[Result] := v;
  ASTTk[Result] := Ord(tyInteger);
end;

function CallReturnsArray(node: Integer): Boolean;
{ a call whose result is an array: `o.F[2]` indexes that, whatever its elements
  are  bug-p-an-index-on-a-method-result-that-is-an-array-of-records-is-refused }
begin
  Result := False;
  if PyExprMode or not ASTNodeIsCall(node) then Exit;
  if (ASTIVal[node] < 0) or (ASTIVal[node] >= ProcCount) then Exit;
  Result := ProcRetIsDynArray[ASTIVal[node]] or (ProcRetFixedArrBytes[ASTIVal[node]] > 0);
end;

function PasVariantSubscript(var node: Integer; tk: TTypeKind): Boolean;
{ `v[i]`, `v[i, j]` with v a Variant: a variant array's element,
  __VarArrayElem(v, n, i, j, 0, 0)^. It indexed the slot's bytes.
  feature-p-variant-arrays }
var pi, call, arg, first, last, n, j, lev, k: Integer; store: Boolean;
begin
  Result := False;
  if (tk <> tyVariant) or (not PasSourceNow) or (CurTok.Kind <> tkLBrack) or (node < 0) then Exit;
  if IsNodeArray(node) or (NodeDynDepth(node) > 0) then Exit;
  if IntToTypeKind(ASTTk[node]) <> tyVariant then Exit;
  { `F[i]`, F returning an array of Variants
    bug-p-a-call-returning-an-array-of-variants-clears-another-variable }
  if ASTNodeIsCall(node) and (ASTIVal[node] >= 0) and (ASTIVal[node] < ProcCount) then
    if (ProcRetFixedArrBytes[ASTIVal[node]] > 0) or ProcRetIsDynArray[ASTIVal[node]] then Exit;
  { a store? the [ ] groups end at an assignment }
  j := TokPos - 1; lev := 0;
  while j < TokCount do
  begin
    if Tokens[j].Kind in [tkLBrack, tkLParen] then Inc(lev)
    else if Tokens[j].Kind in [tkRBrack, tkRParen] then Dec(lev);
    Inc(j);
    if (lev = 0) and ((j >= TokCount) or (Tokens[j].Kind <> tkLBrack)) then break;
  end;
  store := False;
  if j < TokCount then
    store := Tokens[j].Kind in [tkAssign, tkPlusEq, tkMinusEq, tkStarEq, tkSlashEq];
  if store then pi := FindProc('__VarArrayElemW') else pi := FindProc('__VarArrayElem');
  if pi < 0 then Error('an index on a Variant needs the unit Variants');
  call := AllocNode(AN_CALL);
  ASTIVal[call] := pi;
  ASTTk[call] := Ord(tyPointer);
  ASTRight[call] := -1;
  first := node;
  if store then
  begin
    first := AllocNode(AN_ADDR);
    ASTLeft[first] := node;
    ASTTk[first] := Ord(tyPointer);
  end;
  arg := AllocNode(AN_ARG);
  ASTLeft[arg] := first;
  ASTRight[arg] := -1;
  ASTLeft[call] := arg;
  last := AllocNode(AN_ARG);
  ASTRight[arg] := last;
  k := last;     { the count, known behind the ] }
  n := 0;
  Next;
  repeat
    if n > 3 then Error('a variant array takes at most four indexes here');
    ParseExpr;
    Inc(n);
    arg := AllocNode(AN_ARG);
    ASTLeft[arg] := CurASTNode;
    ASTRight[arg] := -1;
    ASTRight[last] := arg;
    last := arg;
  until not Eat(tkComma);
  Expect(tkRBrack, ']');
  ASTLeft[k] := PasSubIntLit(n);
  for j := n to 3 do
  begin
    arg := AllocNode(AN_ARG);
    ASTLeft[arg] := PasSubIntLit(0);
    ASTRight[arg] := -1;
    ASTRight[last] := arg;
    last := arg;
  end;
  node := AllocNode(AN_DEREF);
  ASTLeft[node] := call;
  ASTTk[node] := Ord(tyVariant);
  CurASTNode := node;
  Result := True;
end;

function AutoDerefRec(node, derefNode: Integer): Integer;
{ The record `p.field` means when p is one level from it, else REC_NONE;
  derefNode is a deref of node. `list^[1].Name`, a pointer element behind a
  pointer to an array, is known by its shape only.
  bug-p-a-pointer-element-of-a-dereferenced-array-has-no-implicit-dereference }
var dTk: TTypeKind; dRec, rem, bTk, bRec: Integer;
begin
  Result := ResolveNodeRec(derefNode);
  if Result <> REC_NONE then Exit;
  dTk := tyUnknown; dRec := REC_NONE; rem := 0; bTk := Ord(tyUnknown); bRec := REC_NONE;
  ResolveDerefShape(node, dTk, dRec, rem, bTk, bRec);
  if (rem = 0) and (dTk = tyRecord) then Result := dRec
  else if ASTKind[node] = AN_INDEX then
    if DerefPtrArrayElemPtr(ASTLeft[node], rem, bTk, bRec) then
      if (rem = 1) and (bTk = Ord(tyRecord)) then Result := bRec;
end;

function OwnNameResultSym(const name: AnsiString): Integer;
{ The result variable a bare OWN NAME reads, or -1 when `name` is not the
  current function's own name. FPC's `FuncName` synonym for `Result`, e.g.
  `F := F + x` — and, the reason this is a routine rather than a condition
  spelled twice, `Inc(FuncName[0])`: FPC's own cutils.pas:1429 builds a
  shortstring with `inc(minilzw_encode[0])`, and the Inc/Dec arm resolved its
  target with a bare FindSym, which misses a PROC name and reported
  `undefined variable`. The expression-read arm had the rule; the lvalue arms
  did not.

  {$mode delphi} delta: in Delphi a bare own-name read is NEVER the result var
  — it is a reference to the routine — so this answers -1 there and `Result` is
  the only spelling. A following `(` is a recursive call, not a result read, and
  is excluded by the caller (which sees the token) rather than here. }
begin
  Result := -1;
  if DelphiMode then Exit;
  if (CurProc < 0) or (not Procs[CurProc].IsFunc) then Exit;
  if (name = Procs[CurProc].Name) or
     CaseEqual(name, LastDotName(Procs[CurProc].Name)) then
    Result := Procs[CurProc].RetSymIdx;
end;

{ `FuncName` as an ASSIGNMENT TARGET — `F := x`, `F.field := x`, `F[i] := x`,
  `F^ := x`. A DIFFERENT QUESTION FROM OwnNameResultSym ABOVE, and the difference
  is the whole reason this is not that:

  OwnNameResultSym answers about a READ, and its {$mode delphi} delta is correct
  for one -- in Delphi a bare own-name READ is a reference to the routine, never
  the result var. **A WRITE is the Result synonym in Delphi too.** Measured
  2026-09-06: fpc 3.2.2 -Mdelphi compiles and runs `function f(x: LongInt):
  Boolean; begin f := x > 0; end;` and so does pxx, through the tkIdent arm in
  pasparser_stmt.inc that this routine is extracted from. Reusing
  OwnNameResultSym for the write question would have imported a read-only rule
  and quietly refused delphi-mode sources that work today.

  The four-token test IS the `(` exclusion OwnNameResultSym's header hands to the
  caller: a call is `(`, and none of `:=` `.` `[` `^` is one.

  THREE CALLERS, deliberately: the tkIdent own-name arm this was lifted from, the
  keyword-token twin in the tkwrite/tkRead arm, and the soft-keyword guard before
  the statement dispatch (`exit := x` inside `function exit`). The first two were
  already two spellings of one condition; the third is the arm that was missing,
  and adding a fourth hand-written copy is how the first two came to differ. }
function OwnNameLValueHere(const name: AnsiString): Boolean;
begin
  Result := (CurProc >= 0) and Procs[CurProc].IsFunc and
            (TokPos < TokCount) and
            (Tokens[TokPos].Kind in [tkAssign, tkDot, tkLBrack, tkCaret]) and
            ((name = Procs[CurProc].Name) or
             CaseEqual(name, LastDotName(Procs[CurProc].Name)));
end;

function RowWrapIsPlain(rec: Integer): Boolean;
{ Is `rec` the hidden record of a row that a variable, parameter or result of
  the same type describes by ArrTypeElemRowLen instead -- the same bytes under
  another element kind? }
var fi: Integer;
begin
  Result := False;
  if (rec < REC_UCLASS_BASE) or (rec - REC_UCLASS_BASE >= UClsCount) then Exit;
  if not UClsIsRowWrap[rec - REC_UCLASS_BASE] then Exit;
  fi := UClsFBase[rec - REC_UCLASS_BASE];
  Result := (UFldElemDynDepth[fi] = 0) and not RowNeedsWrap(IntToTypeKind(UFldTk[fi]), UFldRec_[fi]);
end;

function IntOperandKind(node: Integer): TTypeKind;
{ An operand's machine-integer kind, the smallest that holds a literal;
  tyUnknown when it is not a machine integer. }
var v: Int64;
begin
  if (ASTKind[node] = AN_INT_LIT) and TypeIsMachineInt(IntToTypeKind(ASTTk[node])) and (ASTSLen[node] = 0) then
  begin
    v := ASTIVal[node];
    if (v >= -128) and (v <= 127) then Result := tyInt8
    else if (v >= 0) and (v <= 255) then Result := tyUInt8
    else if (v >= -32768) and (v <= 32767) then Result := tyInt16
    else if (v >= 0) and (v <= 65535) then Result := tyUInt16
    else if (v >= -2147483647 - 1) and (v <= 2147483647) then Result := tyInteger
    else if (v >= 0) and (v <= $FFFFFFFF) then Result := tyUInt32
    else Result := tyInt64;
    Exit;
  end;
  Result := ArgKindOf(node);
  if not TypeIsMachineInt(Result) then Result := tyUnknown;
end;

function BitOpArgKind(node: Integer): TTypeKind;
{ What fpc calls the type of `a and b`, `a xor b`, `a shl n` over operands of at
  most 32 bits, for the choice of an overload only: the arithmetic itself stays
  64 bits wide, and every value and/or/xor yields fits the kind given here.
  tyUnknown: keep the node's own kind.
  bug-p-a-32-bit-xor-picks-the-int64-overload }
var op: Integer; a, b: TTypeKind; sa, sb: Integer;
begin
  Result := tyUnknown;
  op := Integer(ASTIVal[node]);
  if (op <> Ord(tkAnd)) and (op <> Ord(tkOr)) and (op <> Ord(tkXor)) and (op <> Ord(tkShl)) and (op <> Ord(tkShr)) then Exit;
  if (ASTLeft[node] < 0) or (ASTRight[node] < 0) then Exit;
  a := IntOperandKind(ASTLeft[node]);
  if a = tyUnknown then Exit;
  sa := TypeStorageSize(a, REC_NONE);
  if sa > 4 then Exit;
  if (op = Ord(tkShl)) or (op = Ord(tkShr)) then
  begin
    if TypeSigned(a) then Result := tyInteger else Result := tyUInt32;
    Exit;
  end;
  b := IntOperandKind(ASTRight[node]);
  if b = tyUnknown then Exit;
  sb := TypeStorageSize(b, REC_NONE);
  if sb > 4 then Exit;
  if TypeSigned(a) = TypeSigned(b) then
  begin
    if sa >= sb then Result := a else Result := b;
  end
  else if op = Ord(tkAnd) then
  begin
    if (not TypeSigned(a) and (sa = 4)) or (not TypeSigned(b) and (sb = 4)) then Result := tyUInt32
    else if (sa = 4) or (sb = 4) or (not TypeSigned(a) and (sa = 2)) or (not TypeSigned(b) and (sb = 2)) then Result := tyInteger
    else Result := tyInt16;
  end;
end;

function ArgKindOf(node: Integer): TTypeKind;
{ An argument's kind for overload matching: an array has its element's. }
var rec: Integer; bk: TTypeKind;
begin
  Result := IntToTypeKind(ASTTk[node]);
  if (ASTKind[node] = AN_BINOP) and TypeIsMachineInt(Result) and PasSourceNow then
  begin
    bk := BitOpArgKind(node);
    if bk <> tyUnknown then Result := bk;
    Exit;
  end;
  if (Result <> tyRecord) or not (ASTKind[node] in [AN_INDEX, AN_FIELD, AN_DEREF]) then Exit;
  if NodeDynDepth(node) <> 1 then Exit;
  rec := ResolveNodeRec(node);
  if RowWrapIsPlain(rec) then Result := IntToTypeKind(UFldTk[UClsFBase[rec - REC_UCLASS_BASE]]);
end;

function ArrTypeCtorTk(ai: Integer): TTypeKind;
{ What `TDyn(...)`/`TDyn.Create(...)` builds a list of: the element's kind, the
  hidden record for a dynamic array of fixed rows. }
begin
  if ArrTypeElemRowLen[ai] > 0 then Result := tyRecord
  else Result := IntToTypeKind(ArrTypeElemTk[ai]);
end;

function ArrTypeCtorShape(ai: Integer): Integer;
{ ... and the shape beside it: NodeDynCtorShape for a named array type }
begin
  if ArrTypeElemRowLen[ai] > 0 then Result := ArrTypeElemWrap[ai]
  else if IntToTypeKind(ArrTypeElemTk[ai]) = tyRecord then Result := ArrTypeElemRec[ai]
  else Result := ArrTypeElemStrCap[ai];
end;

function RowElemNode(node: Integer; var tk: TTypeKind; var rec: Integer): Integer;
{ A subscript just built. If it yields the hidden record of a dynamic array of
  fixed arrays (RowWrapRec), select the row inside it: `d[i]` is the array. }
var ci, fi: Integer;
begin
  Result := node;
  if (ASTKind[node] <> AN_INDEX) or (IntToTypeKind(ASTTk[node]) <> tyRecord) then Exit;
  if (NodeDynDepth(node) > 0) or NDRowIsPartial(node) then Exit;
  ci := ResolveNodeRec(node) - REC_UCLASS_BASE;
  if (ci < 0) or (ci >= UClsCount) then Exit;
  if not UClsIsRowWrap[ci] then Exit;
  fi := UClsFBase[ci];
  Result := AllocNode(AN_FIELD);
  ASTLeft[Result] := node;
  ASTSOffset[Result] := UFldNOff[fi];
  ASTSLen[Result] := UFldNLen[fi];
  tk := IntToTypeKind(UFldTk[fi]);
  rec := UFldRec_[fi];
  ASTTk[Result] := UFldTk[fi];
end;

{ The fixed N-D subscript TAIL, in both spellings: `[i, j]` and `[i][j]`.

  Call it with `indexNode` = the AN_INDEX node being built, `base` = the node
  being indexed and the FIRST subscript already parsed into CurASTNode. On a
  fixed N-D array it consumes the remaining subscripts AND the closing
  bracket(s) and returns the flattened index node; otherwise it consumes
  NOTHING, returns -1, and the caller closes its own bracket exactly as before.
  `isNDOut` reports what NodeArrNDInfo said, because the callers need it
  afterwards for the single-subscript case, which arrives here as no tail at
  all.

  FEWER subscripts than dimensions is not an error and no longer says it is.
  `pb[1][2]` on a 3-D array names a PLANE exactly as `pa[0]` on a 2-D one names
  a row, and it used to be rejected with `wrong number of array subscripts` --
  untrue, and untrue in a way that hid the sibling defect: the 2-D row it does
  accept was miscompiled rather than refused. One builder answers for every k
  now (BuildPartialNDIndex), so the k=1 row and the k=2 plane cannot diverge.
  `indexNode` is threaded in for that builder, which stamps ASTNDRowSubs on the
  node it is composing.
  bug-a-2d-array-row-as-a-const-array-param-still-segfaults

  EXTRACTED, not copied. ParseLValueAST was the only one of the three suffix
  walks that had this; ParseClassRecordSelectors and ApplyCallResultPtrSuffix
  each parsed ONE expression and demanded `]`. So on a pointer spelled as a cast
  or a call result, `TP(raw)^[i, j]` did not PARSE ("expected ']' before ','")
  while the identical construct on a plain identifier compiled and ran, and
  `TP(raw)^[i][j]` built a NESTED index over a flat N-D array and silently read
  the wrong element -- 1.50 0.00 where every other spelling said 1.50 6.00.
  A third copy here would have been the defect, not the fix:
  refactor-a-collapse-nodeptrelem-into-the-deref-walk records that the copies
  stamp different subsets of the tags and accept different subsets of the
  grammar; this is the same root wearing a third face, the copies ASKING
  different questions. NodeArrNDInfo could answer for all three spellings
  already -- nobody was asking it.

  bug-a-a-comma-indexed-multi-dim-subscript-is-not-parsed-through-a-cast-or-call-result }
function NodeArrElemDynDepth(node: Integer): Integer;
{ the dynamic-array depth of a fixed array's elements, 0 when they are not }
var fi, br: Integer; fname: AnsiString;
begin
  Result := 0;
  if node < 0 then Exit;
  if (ASTKind[node] = AN_IDENT) and (ASTIVal[node] >= 0) then
    Result := SymElemDynDepth[ASTIVal[node]]
  else if ASTKind[node] = AN_FIELD then
  begin
    br := ResolveNodeRec(ASTLeft[node]);
    fname := GetASTIdentName(node);
    if br >= REC_UCLASS_BASE then Result := RecFieldElemDynDepth(br, fname);
  end
  else if ASTKind[node] = AN_DEREF then Result := DerefArrElemDynDepth(node);
end;

function ParseNDSubscriptTail(indexNode: Integer; base: Integer; var isNDOut: Boolean): Integer;
var nIdx, d, ndims: Integer;
    idxSave: array[0..MAX_ARR_DIMS-1] of Integer;
begin
  ParseNDSubscriptTail := -1;
  isNDOut := NodeArrNDInfo(base);
  if not isNDOut then Exit;
  { LOCAL rank and LOCAL index nodes -- see NDRePrime. ParseExpr below can
    re-enter NodeArrNDInfo and take both globals with it. }
  ndims := NDInfoNDims;
  if CurTok.Kind = tkComma then
  begin
    idxSave[0] := CurASTNode; nIdx := 1;
    while (nIdx < ndims) and Eat(tkComma) do
    begin
      ParseExpr; idxSave[nIdx] := CurASTNode; Inc(nIdx);
    end;
    if (CurTok.Kind = tkComma) and (NodeArrElemDynDepth(base) > 0) then
      { `b[1, 1, 0]` with elements that are dynamic arrays: the rest indexes
        the element, as `b[1, 1][0]` does }
      CurTok.Kind := tkLBrack
    else if CurTok.Kind = tkComma then
      Error('too many subscripts for array')
    else
      Expect(tkRBrack, ']');
    while (CurTok.Kind = tkLBrack) and (nIdx < ndims) do      { z[1, 3][6] }
    begin
      repeat
        Next;                   { '[' or ',' }
        if nIdx >= ndims then Error('too many subscripts for array');
        ParseExpr; idxSave[nIdx] := CurASTNode; Inc(nIdx);
      until (CurTok.Kind <> tkComma) or ((nIdx >= ndims) and (NodeArrElemDynDepth(base) > 0));
      if CurTok.Kind = tkComma then
      begin
        CurTok.Kind := tkLBrack;   { `z[1, 3][6, 0]` }
        Break;
      end;
      Expect(tkRBrack, ']');
    end;
    NDRePrime(base);
    for d := 0 to nIdx - 1 do NDIdxNode[d] := idxSave[d];
    ParseNDSubscriptTail := BuildPartialNDIndex(indexNode, nIdx);
  end
  { `[i][j]` -- the bounds check on TokPos is not in the ParseLValueAST original
    this was lifted from; it is added because the two new callers can sit at a
    different distance from EOF, and reading one past the last token to decide a
    lookahead is exactly the kind of thing that answers rather than faulting. }
  else if (CurTok.Kind = tkRBrack) and (TokPos < TokCount) and
          (Tokens[TokPos].Kind = tkLBrack) then
  begin
    idxSave[0] := CurASTNode; nIdx := 1;
    Expect(tkRBrack, ']');
    while (CurTok.Kind = tkLBrack) and (nIdx < ndims) do
    begin
      Expect(tkLBrack, '[');
      ParseExpr; idxSave[nIdx] := CurASTNode; Inc(nIdx);
      while (CurTok.Kind = tkComma) and ((nIdx < ndims) or (NodeArrElemDynDepth(base) = 0)) do     { z[1][3, 6] }
      begin
        Next;
        if nIdx >= ndims then Error('too many subscripts for array');
        ParseExpr; idxSave[nIdx] := CurASTNode; Inc(nIdx);
      end;
      if CurTok.Kind = tkComma then
      begin
        CurTok.Kind := tkLBrack;   { `b[1][5, 0]`: the 0 indexes the element, a dynamic array }
        Break;
      end;
      Expect(tkRBrack, ']');
    end;
    NDRePrime(base);
    for d := 0 to nIdx - 1 do NDIdxNode[d] := idxSave[d];
    ParseNDSubscriptTail := BuildPartialNDIndex(indexNode, nIdx);
  end;
end;

{ FoldDerefArrayLowBound IS GONE. It folded a pointee's low bound into a
  `p^[i]` subscript, in place, because ir.inc's `lo` ladder had an AN_IDENT arm
  and an AN_FIELD arm and no AN_DEREF arm -- so for that ONE spelling the parser
  paid instead, and every site minting an AN_INDEX over a deref owed the
  subtraction. It said there were THREE such sites for a day, then four; the
  real count was three, and the comment warned to re-derive rather than read it.

  A rule whose cost is "every future minting site must know it" is the rule that
  should not exist. ir.inc's ArrayLoOf now answers the low bound for every
  spelling, node-keyed, so an AN_INDEX subscript is RAW everywhere and there is
  nothing to owe. The exclusion this carried -- never fold for the N-D shapes,
  because BuildFlatNDIndex already subtracts every dimension's bound including
  dim 0, so folding again indexes (i - 2*lo0) -- disappears with it rather than
  becoming a rule someone has to remember.
  bug-a-an-array-low-bound-is-answered-by-two-mechanisms-and-a-deref-uses-the-other }

function PlaceStartsWithCall: Boolean;
{ CurTok, a name that is no variable: a function, a method of Self or a cast
  with something behind it }
var ci: Integer;
begin
  PlaceStartsWithCall := False;
  if (not PasSourceNow) or (CurTok.Kind <> tkIdent) then Exit;
  if Tokens[TokPos].Kind = tkLParen then begin PlaceStartsWithCall := True; Exit; end;
  if not (Tokens[TokPos].Kind in [tkDot, tkCaret]) then Exit;
  ci := CurSelfClass - REC_UCLASS_BASE;
  PlaceStartsWithCall := (FindProc(CurTok.SVal) >= 0) or
    ((ci >= 0) and (FindUField(ci, CurTok.SVal) < 0) and (FindUMeth(ci, CurTok.SVal) >= 0));
end;

function CastDestAhead: Boolean; forward;
function CastAsPlace(n: Integer): Integer; forward;

function GenMakeIntLit(v: Int64): Integer; forward;
function ParseReallocMem(var place: Integer): Integer; forward;
function ParseIntrinsicDestLValue(var symOut: Integer): Integer;
{ THE DESTINATION ARGUMENT OF AN INTRINSIC THAT WRITES THROUGH IT -- Str, Val,
  New, ReallocMem, Include/Exclude, LoadFile, SysWrite, ArgStr. CurTok is the
  identifier; on return it is consumed, `symOut` holds its Syms[] index (-1 if
  none) and the result is the parsed lvalue node.

  Twelve sites each spelled the same two lines:

      idx := FindSym(CurTok.SVal); identTokIdx := TokPos - 1; Next;
      valNode := ParseLValueAST(idx, identTokIdx);

  What none of them said is that A FUNCTION'S OWN NAME IS ITS RESULT VARIABLE.
  FindSym cannot see it -- the name is a PROC, not a symbol -- so inside
  `function G`, `Str(7, G)`, `Val(s, G)`, `New(G)` and `Include(G, x)` all
  answered `undefined variable (G)`, while `Fill(G)` -- the same name to a USER
  procedure's var parameter, in the same program -- worked, because that path
  goes through the expression parser, which has the rule.

  AND THE RULE WAS ALREADY WRITTEN DOWN. OwnNameResultSym above is it, extracted
  when somebody hit `Inc(FuncName[0])` in FPC's cutils.pas -- and exactly ONE of
  the thirteen callers ever learned about it. Twelve copies of a two-line
  resolution that agree with each other perfectly and are all missing the same
  fact: the instrument for a missing caller is the callee's own contract, never
  a diff of its callers.

  MEASURED against fpc 3.2.2, which accepts the own name in all six shapes
  probed -- Str, Val, New, GetMem, Include, ReallocMem. Five of the six were
  refused here, and the one that worked, GetMem, worked because it takes its
  destination through ParseExpr and so never had a copy to be wrong.
  bug-p-a-functions-own-name-is-not-an-lvalue-to-str-and-val }
var destTokIdx: Integer;
begin
  { a field of the class whose method this is hides a global of the name.
    bug-p-a-builtin-writes-the-global-instead-of-the-field-of-the-same-name }
  symOut := OwnFieldBeatsSym(FindSym(CurTok.SVal), CurTok.SVal);
  { Only when nothing else claimed the name, so a local shadowing the function
    still wins; and not before a `(`, which is a recursive CALL and not an
    lvalue -- OwnNameResultSym's own header says that exclusion belongs to the
    caller, because only the caller sees the token. Identical to the Inc/Dec
    site, deliberately: two spellings of this guard is how it went missing. }
  if (symOut < 0) and (Tokens[TokPos].Kind <> tkLParen) then
    symOut := OwnNameResultSym(CurTok.SVal);
  { `Inc(GetC.F)`, `Dec(GetP()^)`, `Include(TC(o).S, 1)`: a place behind a call
    or a cast
    bug-p-inc-of-a-place-behind-a-call-is-refused }
  if CastDestAhead or
     ((symOut < 0) and (PlaceStartsWithCall or (UnitQualifierAhead(TokPos - 1) >= 0))) then
  begin
    ParseExpr;
    Result := CastAsPlace(CurASTNode);
    Exit;
  end;
  destTokIdx := TokPos - 1;
  Next;
  Result := ParseLValueAST(symOut, destTokIdx);
end;

function ParseReallocMem(var place: Integer): Integer;
{ ReallocMem's arguments, behind the parenthesis: `place := <realloc>(place, n)`.
  The old size comes from the block's header. As a function it is the new pointer
  too: feature-p-small-names-of-system-and-the-units-that-packages-use }
var idx, valNode, exprNode, argSeq, opNode: Integer;
begin
  if CurTok.Kind <> tkIdent then Error('ReallocMem: expected pointer variable');
  valNode := ParseIntrinsicDestLValue(idx);   { assign target }
  Expect(tkComma, ',');
  ParseExpr;                                  { new size -> CurASTNode }
  Expect(tkRParen, ')');
  { The variable itself only when the destination IS the variable: for
    `ReallocMem(P[k], n)` idx is P's symbol too, and reading AN_IDENT(P)
    passed the ARRAY's address as the old block -- the contents were
    lost and the real old block leaked, on every call.
    bug-p-reallocmem-of-an-array-element-reads-the-array-not-the-element }
  if (idx >= 0) and (ASTKind[valNode] = AN_IDENT) then
  begin
    exprNode := AllocNode(AN_IDENT);          { old pointer value }
    ASTIVal[exprNode] := idx; ASTTk[exprNode] := Ord(tyPointer);
  end
  else
    { field/complex lvalue (ReallocMem(FList, ...) in a method): reuse the
      resolved lvalue node as the read. Double-lowering the node is pure
      address math. }
    exprNode := valNode;
  argSeq := AllocNode(AN_ARG); ASTLeft[argSeq] := exprNode;
  ASTRight[argSeq] := AllocNode(AN_ARG);
  ASTLeft[ASTRight[argSeq]] := CurASTNode;    { new size }
  opNode := AllocNode(AN_CALL);
  ASTIVal[opNode] := -103;
  ASTLeft[opNode] := argSeq; ASTTk[opNode] := Ord(tyPointer);
  { Only the x86-64 backend lowers -103 (inline, under the heap lock).
    Elsewhere the heap unit's PXXRealloc(p, size, align) does the same
    (bug-a-reallocmem-builds-only-on-x86-64). }
  if (TargetArch <> TARGET_X86_64) and (FindProc('PXXRealloc') >= 0) then
  begin
    ASTRight[ASTRight[argSeq]] := AllocNode(AN_ARG);
    ASTLeft[ASTRight[ASTRight[argSeq]]] := GenMakeIntLit(8);   { align }
    ASTIVal[opNode] := FindProc('PXXRealloc');
  end;
  Result := AllocNode(AN_ASSIGN);
  ASTLeft[Result] := valNode; ASTRight[Result] := opNode;
  place := exprNode;
end;

function ClassMethodCallOn(recv, ci, mmi: Integer): Integer;
{ `TX(o).ClassMethod(...)`: Self is the receiver's runtime class, or the
  receiver itself for a record or a type helper.
  bug-p-a-class-method-called-on-a-cast-gets-the-object-as-its-class }
begin
  if not (UClsIsRecord[ci] and (UClsHelperTk[ci] <> Ord(tyClass))) then
    recv := GenMakeRttiOfCall(recv);
  GenVirtSlot := UMthVirSlot[mmi];
  ClassMethodCallOn := GenMakeStaticMethodCall(UMthProc_[mmi], recv);
end;

function CallResultSuffixed(node, pi: Integer): Integer;
{ node, a finished call of pi, with the `.member`, `[i]` or `^` that follows it;
  LastExprTk is the kind of the whole.
  bug-p-a-member-of-a-static-call-in-a-class-method-is-not-parsed }
var tk: TTypeKind;
begin
  Result := node;
  if not (CurTok.Kind in [tkDot, tkLBrack, tkCaret]) then Exit;
  if (CurTok.Kind <> tkCaret) and (Procs[pi].RetType in [tyClass, tyRecord]) then
  begin
    tk := Procs[pi].RetType;
    Result := ParseClassRecordSelectors(node, ProcRetRecId[pi], tk);
    LastExprTk := tk;
    Exit;
  end;
  ApplyCallResultPtrSuffix(node, pi);
  Result := CurASTNode;
  LastExprTk := IntToTypeKind(ASTTk[Result]);
end;

{ The rec id of a helper of a with operand (`recId`) that declares `name`, or
  -1: a class helper through ClassHelperRecFor (which answers recId itself when
  no helper claims the name), a record helper -- plain or advanced record --
  through FindHelperForType on the record. A member counts whether it is a
  method or a property, as for the dotted spelling. }
function SeenAsAncestor(node, recId, asRec: Integer): Integer;
{ ClassHelperRecFor sent a member lookup on recId to asRec. When that is an
  ancestor, the nearer member of the name being private to another unit, the
  receiver is looked at as the ancestor: a field is found by name again later.
  bug-p-a-private-member-of-another-unit-hides-the-inherited-one }
begin
  Result := node;
  if (asRec = recId) or (recId < REC_UCLASS_BASE) or (asRec < REC_UCLASS_BASE) or not PasSourceNow then Exit;
  if (UClsHelperTk[asRec - REC_UCLASS_BASE] >= 0) or UClsIsRecord[asRec - REC_UCLASS_BASE] then Exit;
  Result := AllocNode(AN_CLASS_CAST);
  ASTLeft[Result] := node;
  ASTIVal[Result] := asRec - REC_UCLASS_BASE;
  ASTTk[Result] := Ord(tyClass);
end;

function WithHelperRecFor(recId: Integer; const name: AnsiString): Integer;
var h: Integer;
begin
  WithHelperRecFor := -1;
  if recId = REC_NONE then Exit;
  { A class or an advanced record: ClassHelperRecFor is the one lookup every
    member loop asks (its record arm, own member first, landed in cc9ea7228a),
    so `with` asks it too rather than keeping a second copy. }
  if recId >= REC_UCLASS_BASE then
  begin
    h := ClassHelperRecFor(recId, name);
    if h <> recId then WithHelperRecFor := h;
    Exit;
  end;
  { A plain record has no class row, which ClassHelperRecFor needs. }
  h := FindHelperForType(tyRecord, recId);
  if (h < 0) or (UClsHelperRec[h] <> recId) then Exit;
  if (FindUMeth(h, name) >= 0) or (FindUProp(h, name) >= 0) then
    WithHelperRecFor := REC_UCLASS_BASE + h;
end;

function RecHelperCtorCi(recId: Integer; const nm: AnsiString): Integer;
{ The helper of the record type recId that declares a constructor `nm`, or -1 }
var h, m: Integer;
begin
  RecHelperCtorCi := -1;
  if (recId = REC_NONE) or not PasSourceNow then Exit;
  h := WithHelperRecFor(recId, nm);
  if h < REC_UCLASS_BASE then Exit;
  m := FindUMeth(h - REC_UCLASS_BASE, nm);
  if m >= 0 then
    if UMthIsCtor[m] and not UMthIsStatic[m] then RecHelperCtorCi := h - REC_UCLASS_BASE;
end;

function WithScopeTakesName(const nm: AnsiString): Boolean;
{ A bare `nm` is a member of the operand of an enclosing `with`: the innermost
  scope, ahead of every routine. `with r do WriteLn(Date)` printed today.
  bug-p-a-routine-hides-a-member-of-the-with-operand }
var w, recId, ci: Integer;
begin
  WithScopeTakesName := False;
  if NilPyUserCode then Exit;
  for w := WithStackDepth - 1 downto 0 do
  begin
    recId := ResolveNodeRec(WithStack[w]);
    ci := recId - REC_UCLASS_BASE;
    if (recId >= REC_UCLASS_BASE) and (ci < UClsCount) and not WithMemberHidden(ci, nm) then
      if (FindUField(ci, nm) >= 0) or (FindUProp(ci, nm) >= 0) or (FindUMeth(ci, nm) >= 0) or
         (FindClassVar(ci, nm) >= 0) or (FindClassConst(ci, nm) >= 0) then
      begin
        WithScopeTakesName := True;
        Exit;
      end;
    if WithHelperRecFor(recId, nm) >= 0 then
    begin
      WithScopeTakesName := True;
      Exit;
    end;
  end;
end;

function ParseClassPropAccess(ci, cpPri: Integer; const fieldName: AnsiString; qualNameTok: Integer): Integer;
{ `TFoo.Prop`, or a bare `Prop` in a class method of TFoo: class property cpPri
  read or assigned, the token behind its name current. }
var cpIsAssign: Boolean; cpName: AnsiString;
    i, cpMmi, cpMpi, cpArgs, fldIdx, mselfArg, margIdx, mlastArg, mcallNode, margSeq: Integer;
begin
  cpIsAssign := PropAccessIsWrite(TokPos - 1);
  cpName := '';
  if cpIsAssign then
  begin
    if UPropWriteMLen[cpPri] <= 0 then Error('class property is read-only: ' + fieldName);
    for i := 0 to UPropWriteMLen[cpPri] - 1 do
      AppendChar(cpName, TokChars[UPropWriteMOff[cpPri] + i]);
  end
  else
  begin
    if UPropReadMLen[cpPri] <= 0 then Error('class property is write-only: ' + fieldName);
    for i := 0 to UPropReadMLen[cpPri] - 1 do
      AppendChar(cpName, TokChars[UPropReadMOff[cpPri] + i]);
  end;
  cpMmi := FindPropMeth(ci, cpPri, cpName, cpIsAssign);

  { A CLASS VAR is a legal accessor, and it was the only kind this
    path could not reach. `class property V: T read FV write FV`
    over `class var FV: T` is what fpc calls a static class
    property; the declaration parsers put any accessor that is not
    an instance FIELD into the method slot, so the name arrives here
    and FindUMeth answered -1 with `accessor not found` -- a
    diagnostic naming the lookup that failed rather than the one
    that was missing.

    Re-enter on the backing global exactly as the class-VAR arm
    below does, rather than growing a third accessor kind through
    the four UProp slots and every consumer of them. That also
    means read and write both work from one line: the re-entered
    path is an lvalue, and it parses the suffixes, so
    `TC.V[0]` on a class-var ARRAY behaves like `TC.FV[0]` already
    does. bug-p-a-class-property-cannot-be-backed-by-a-class-var }
  if cpMmi < 0 then
  begin
    fldIdx := FindClassVar(ci, cpName);
    if fldIdx >= 0 then
    begin
      Result := ParseLValueAST(fldIdx, qualNameTok);
      Exit;
    end;
  end;

  if cpMmi < 0 then Error('class property accessor not found: ' + cpName);
  cpMpi := UMthProc_[cpMmi];

  mselfArg := AllocNode(AN_CLASSREF);
  ASTIVal[mselfArg] := ci;
  ASTTk[mselfArg] := Ord(tyPointer);

  { The accessor's REAL arguments, in its declared order and before
    the value. Two kinds and they are exclusive: a declared
    subscript (`class property A[i: LongInt]`) is parsed from the
    token stream, and an `index N` modifier is a constant. This arm
    used neither -- it CALLED PropIndexConstArg and then dropped the
    chain it built, and had no subscript arm at all -- so `TC.A[2]`
    left the `[` for a caller with no use for it (`expected ')'
    before '['`) and `class property P0: LongInt index 0` called a
    one-parameter getter with none. Both spellings work through
    every other receiver; this is the one-concept-two-paths shape
    that pasparser_call.inc's four accessor helpers exist to stop,
    and the eleventh site was not using them.
    bug-p-a-class-property-cannot-be-indexed }
  margIdx := -1; mlastArg := -1;
  if UPropIsIndexed[cpPri] then ParsePropIndexArgs(margIdx, mlastArg)
  else PropIndexConstArg(cpPri, margIdx, mlastArg);

  if cpIsAssign then
  begin
    Expect(tkAssign, ':=');
    ParseSetterValue(cpMpi);
    cpArgs := AccessorArgChain(margIdx, mlastArg, CurASTNode);
  end
  else
    cpArgs := margIdx;

  if (not cpIsAssign) and (cpArgs < 0) then
  begin
    { No arguments at all: the plain `TJSONData.CompressedJSON`
      read, left on the static-call path VERBATIM. That path also
      parses a trailing `(...)`, which is behaviour this fix has no
      measurement about and therefore does not move. }
    GenVirtSlot := UMthVirSlot[cpMmi];
    mcallNode := GenMakeStaticMethodCall(cpMpi, mselfArg);
  end
  else
  begin
    { MakeAccessorCall is the INSTANCE dispatcher and cannot serve
      here: a class method's virtual dispatch reads the VMT out of
      the metaclass blob (AN_CLASS_VIRTUAL_CALL), not out of
      [Self+0]. This is GenMakeStaticMethodCall's own head, with the
      argument chain supplied rather than parsed from `(...)`. }
    mcallNode := AllocNode(AN_CALL);
    ASTIVal[mcallNode] := cpMpi;
    ASTTk[mcallNode] := Ord(Procs[cpMpi].RetType);
    if UMthVirSlot[cpMmi] >= 0 then
    begin
      ASTKind[mcallNode] := AN_CLASS_VIRTUAL_CALL;
      ASTSOffset[mcallNode] := UMthVirSlot[cpMmi];
    end;
    { A `static` accessor has NO Self (GenMakeStaticMethodCall's own
      rule): heading the chain with the metaclass handed
      `class procedure SetLevel(v: Integer); static` two arguments.
      x86-64 ignored the extra register; i386/aarch64/arm32 refused
      ("call argument count mismatch") and riscv32 stored the CLASS
      POINTER as v, silently.
      bug-p-a-static-class-property-setter-is-passed-the-metaclass }
    if ProcNoSelf[cpMpi] then
      ASTLeft[mcallNode] := cpArgs
    else
    begin
      margSeq := AllocNode(AN_ARG);
      ASTLeft[margSeq] := mselfArg;
      ASTRight[margSeq] := cpArgs;
      ASTLeft[mcallNode] := margSeq;
    end;
  end;

  if not cpIsAssign then mcallNode := CallResultSuffixed(mcallNode, cpMpi);
  Result := mcallNode;
end;

function ParseLValueAST(idx: Integer; identTokIdx: Integer): Integer;
var ixRem, ixBaseTk, ixBaseRec: Integer;
   
  mBrkArg: Integer;   { the shared bracket door's result -- see the delegation below }
  augBin: TTokenKind; augRead, augNode: Integer;   { `d[k] += v` }
  qualNameTok: Integer;   { token index of the member name in `TClass.member` }
  ccInstNode, ccInstSym: Integer; ccInstTk: TTypeKind;   { a class CONST through an instance receiver -- see ClassConstThroughReceiver }
  augPow: Boolean;   { `d[k] **= v` — `**` has no binary token, see PyAugDunderName }
  viaProp: Boolean;   { fieldName was rewritten from a PROPERTY's backing field — visibility is the property's, skip the field check }
  mblobNode, cpPri, cpMmi, cpMpi, cpArgs: Integer;
  mkw, mslot, mnArgs: Integer;   { NilPy keyword argument: binding+1, target param, rebound count }
  cpIsAssign: Boolean;
  cpName: AnsiString;
  node, indexNode, fieldNode, prevTok, recName, i: Integer;
  sliceLo, slicePair, sliceNode: Integer;   { `a[lo..hi]`: the low bound already parsed as a subscript, and the AN_PAIR that carries both bounds }
  baseNode, baseRec, fIdx, aliasIdx: Integer;
  remDepth, ptrBaseTk, ptrBaseRec: Integer;
  isND: Boolean; nIdx: Integer; alreadyResolved: Boolean; mcFin: Boolean;
  ndFlat: Integer;   { flattened N-D subscript from ParseNDSubscriptTail, or -1 }
  frLen, frLo: Integer;
  tk: TTypeKind;
  fieldName: AnsiString;
  mci, mmi, mpi, mcallNode, mselfArg, mlastArg, margSeq, margIdx, mexprNode, mai, pri, ci: Integer;
  hostCi, helperRec: Integer;   { class-helper metaclass redirect: the class the call was SPELLED on, and the rec it redirected to }
  methName: AnsiString;
  isAssign: Boolean;
  selfClassCi, selfIdx, fldIdx, selfNode: Integer;
  cvIdx: Integer;
  guidRec: Integer;   { REC id of the built-in TGuid, for an interface name used as a GUID value }
  helperTk: TTypeKind; helperAi: Integer;   { TARGET-type-name receiver for a type helper — `UInt32.GetSignMask` }
  idxHelperNode: Integer;   { a type-helper call on an INDEXED receiver — `a[i].ToUpper` }
  w, withNode, recId: Integer;
  whRec: Integer;   { the with operand's helper that declares the name -- WithHelperRecFor }
  propFOff, propFLen: Integer;
  withResolved: Boolean;
  fldSigPi, callIndNode, argsHead2, lastArg2, argSeq2, baseRecFld: Integer;
  isMethodPtr: Boolean;
  autoDeref, peRec: Integer;
  dpaCount, dpaLo, dpaFlat: Integer;                           { `p^[i]` over a pointer to a named FIXED array }
  dpeTk, dpeRec, dpeCap: Integer;   { ...and its ELEMENT, for any spelling of p }
  ccReg, ccNode: Integer; ccKey: AnsiString; ccTk: TTypeKind;   { qualified TClass.Const }
  keyNode: Integer;   { __getitem__/__setitem__ subscript key }
  pyInitCall: Boolean;   { NilPy `Base.__init__(self, ...)` — run the ctor BODY on self, never construct }
  ctorSelfN, ctorSelfRec, ctorValN: Integer;   { an INSTANCE-reached constructor's receiver and its rec — the expression's value, see the ctor arm at the instance-method tail }
  lvCastNode: Integer;   { `inst.TNested(x)` — see TryNestedTypeCastOnReceiver }
begin
  hostCi := -1; helperRec := -1;   { no class-helper metaclass redirect yet }
  ctorSelfN := -1; ctorSelfRec := REC_NONE; ctorValN := -1;
  { NilPy runs its own copy of this routine (pyparser.inc). The dispatch is here
    rather than at the ~50 call sites so that every caller stays untouched. }
  if PyExprMode then
  begin
    Result := PyParseLValueAST(idx, identTokIdx);
    Exit;
  end;
  prevTok := identTokIdx;
  if DebugTrace then writeln('ParseLValueAST: idx = ', idx, ' prevTok = ', prevTok, ' TokenStr = "', GetTokenStr(prevTok), '" CurTok.Line = ', CurTok.Line, ' TokPos = ', TokPos);

  fieldName := GetTokenStr(prevTok);
  withResolved := False;

  { Indirect call through a proc-var / METHOD-POINTER ident: v(args). A
    method-pointer var is tyRecord, so ParseFactor routes it here (not its
    own proc-var branch) and it used to fall into the field path and die on
    the '('. Mirrors ParseProcVarCallAST minus the name consume. }
  if (idx >= 0) and (SymProcSig[idx] >= 0) and (CurTok.Kind = tkLParen) then
  begin
    isMethodPtr := Syms[idx].TypeKind = tyRecord;
    fldSigPi := SymProcSig[idx];
    node := AllocNode(AN_IDENT);
    ASTIVal[node] := idx;
    if isMethodPtr then ASTTk[node] := Ord(tyRecord)
    else ASTTk[node] := Ord(tyPointer);
    Result := BuildIndirectCallAST(node, fldSigPi, isMethodPtr);
    Exit;
  end;

  { TYPE-HELPER dispatch: a '.' member on a plain (non-class/record) receiver
    whose type has a `record helper for T` in scope, and the member names one
    of the helper's methods — `s.ToLower` with s: AnsiString. Reuses the
    class/record selector machinery with the HELPER as the record id; the
    method's Self (param 0) is the target BY REFERENCE, so passing the
    receiver node as the Self argument takes its address, exactly like an
    advanced-record method. Guarded on the member actually existing, so every
    other '.' path is untouched. }
  { An ARRAY receiver is admitted only when a helper names ITS array type. The
    guard excluded every array outright, which is why `a.Cnt` answered "an array
    variable has no members" for a type that had a helper -- and the exclusion
    was correct while a helper could not name an array target at all. Keyed on
    the ArrType ROW and never on the shape: `TA = array of LongInt` and
    `TB = array of LongInt` are indistinguishable by shape, and a helper for TA
    must not attach to a TB. }
  if (idx >= 0) and (CurTok.Kind = tkDot) and
     (Syms[idx].RecName < REC_UCLASS_BASE) and
     ((not Syms[idx].IsArray) or
      ((SymArrAi[idx] > 0) and (FindHelperForArrayType(SymArrAi[idx] - 1) >= 0))) and
     not (Syms[idx].TypeKind in [tyRecord, tyClass, tyVariant, tyPointer]) and
     (TokPos < TokCount) and (Tokens[TokPos].Kind = tkIdent) and
     { a field of the with operand is nearer than a variable of its name }
     not (PasSourceNow and WithScopeTakesName(fieldName)) then
  begin
    if Syms[idx].IsArray then
      mci := FindHelperForArrayType(SymArrAi[idx] - 1)
    else if Syms[idx].TypeKind = tySet then
      mci := FindHelperForSet(SymSetEnumId[idx], SymSetElemTk[idx])
    else
      mci := FindHelperForSem(Syms[idx].TypeKind, Syms[idx].RecName, SymSemId[idx]);
    { A PROPERTY counts as a member here too, not just a method. FPC declares
      TStringHelper.Length as `property Length: SizeInt read GetLength` over a
      PRIVATE accessor, so a method-only guard makes the single most-used member
      of that surface unreachable while every sibling works —
      bug-p-a-type-helper-cannot-declare-a-property. ParseClassRecordSelectors
      below already resolves properties (it is the same machinery advanced
      records use), so this widens the GUARD rather than adding a second path:
      the property arm was never missing, it was merely never reached. }
    if (mci >= 0) and ((FindUMeth(mci, GetTokenStr(TokPos)) >= 0) or
                       (FindUProp(mci, GetTokenStr(TokPos)) >= 0)) then
    begin
      node := AllocNode(AN_IDENT);
      ASTIVal[node] := idx;
      ASTTk[node] := Ord(Syms[idx].TypeKind);
      tk := Syms[idx].TypeKind;
      node := ParseClassRecordSelectors(node, REC_UCLASS_BASE + mci, tk);
      LastExprTk := tk;
      Result := node;
      Exit;
    end;
  end;

  { `U.X` names the unit's X, whatever the operand declares
    bug-p-with-takes-a-unit-qualified-name }
  if (WithStackDepth > 0) and not (PasSourceNow and (idx >= 0) and (identTokIdx > 0) and
                                   (Tokens[identTokIdx - 1].Kind = tkDot)) then
  begin
    for w := WithStackDepth - 1 downto 0 do
    begin
      withNode := WithStack[w];
      recId := ResolveNodeRec(withNode);
      { A HELPER of the with operand that declares the name, FIRST: FPC binds a
        helper member before the operand's own (ClassHelperRecFor's rule), and
        a bare `Two` inside `with c do` is `c.Two`. Every arm below looked only
        at the operand's own fields, properties and methods, so any helper
        member -- class helper, record helper, method or property -- was
        `undefined variable`. The name is handed to the SAME walker `c.Two`
        takes, entered at the name instead of at a dot, so Self (by reference
        for a record helper), overloads, properties and any trailing selector
        are the dotted spelling's, not a copy of it.
        bug-p-with-rec-do-a-helper-member-is-undefined }
      whRec := WithHelperRecFor(recId, fieldName);
      if (whRec < 0) and (recId >= REC_UCLASS_BASE) then
        if WithMemberHidden(recId - REC_UCLASS_BASE, fieldName) then Continue;
      { a class method, whose Self is the operand's class, and ClassName & co:
        the dotted spelling's walker again
        bug-p-a-class-method-called-on-a-cast-gets-the-object-as-its-class }
      if (whRec < 0) and (recId >= REC_UCLASS_BASE) then
        if not (UClsIsInterface[recId - REC_UCLASS_BASE] or UClsIsRecord[recId - REC_UCLASS_BASE]) then
          if (FindUField(recId - REC_UCLASS_BASE, fieldName) < 0) and
             (FindUProp(recId - REC_UCLASS_BASE, fieldName) < 0) then
          begin
            mmi := FindUMeth(recId - REC_UCLASS_BASE, fieldName);
            if mmi >= 0 then
            begin
              if UMthIsStatic[mmi] then whRec := recId;
            end
            else if IsClassRefOpName(fieldName) then whRec := recId;
          end;
      if whRec >= 0 then
      begin
        TokPos := prevTok;
        Next;                         { stand on the name, as after a `.` }
        SelMemberTok := prevTok;
        tk := IntToTypeKind(ASTTk[withNode]);
        node := ParseClassRecordSelectors(SeenAsAncestor(withNode, recId, whRec), whRec, tk);
        SelMemberTok := -1;
        LastExprTk := tk;
        Result := node;
        Exit;
      end;
      if recId >= REC_UCLASS_BASE then
      begin
        selfClassCi := recId - REC_UCLASS_BASE;
        fldIdx := FindUField(selfClassCi, fieldName);
        if fldIdx < 0 then
        begin
          { with-scoped PROPERTY with a FIELD accessor — `with TFTPSend.Create
            do ... Username := User` (ftpsend): rewrite to the backing field.
            Write accessor when an assignment follows, read otherwise; method
            accessors are out of scope here (fall through). }
          { with-scoped CLASS VAR, bare (`with a do FV := 7`). The with operand
            names the TYPE here, not the storage: a class var is one shared
            global, so re-enter on it and drop withNode. Asked before the
            property arm below because an own class var of that name is the
            thing itself, not an accessor for something else.

            `cvIdx <> idx` is the RECURSION guard and it is load-bearing: this
            with-scope block runs on every entry, including the re-entry below,
            and it resolves from identTokIdx -- the same token -- so without it
            the re-entry finds the same class var and recurses until the stack
            dies (measured: three probes segfaulted the compiler). Comparing the
            resolved symbol rather than gating on `idx < 0` keeps a with-scoped
            class var shadowing an unrelated global of the same name.
            bug-p-a-class-property-cannot-be-backed-by-a-class-var }
          cvIdx := FindClassVar(selfClassCi, fieldName);
          if (cvIdx >= 0) and (cvIdx <> idx) then
          begin
            Result := ParseLValueAST(cvIdx, identTokIdx);
            Exit;
          end;

          { ...or a class CONSTANT; a typed one is storage like a class var }
          ccReg := FindClassConst(selfClassCi, fieldName);
          if ccReg >= 0 then
          begin
            ccKey := ClassConstMangle(ClassConstCi[ccReg], fieldName);
            ccNode := EmitClassConstNode(ccKey, tk);
            if ccNode >= 0 then
            begin
              LastExprTk := tk;
              Result := ccNode;
              Exit;
            end;
            cvIdx := FindSym(ccKey);
            if (cvIdx >= 0) and (cvIdx <> idx) then
            begin
              Result := ParseLValueAST(cvIdx, identTokIdx);
              Exit;
            end;
          end;

          pri := FindUProp(selfClassCi, fieldName);
          if pri >= 0 then
          begin
            { ...and a with-scoped class PROPERTY backed by one. The accessor
              slots read below are the FIELD pair; a class-var backing is in the
              METHOD pair, because both declaration parsers put anything that is
              not an instance field there. }
            propFOff := 0; propFLen := 0;
            isAssign := PropIsWritten(pri, TokPos - 1);
            if isAssign and (UPropWriteMLen[pri] > 0) then
            begin
              propFOff := UPropWriteMOff[pri];
              propFLen := UPropWriteMLen[pri];
            end
            else if (not isAssign) and (UPropReadMLen[pri] > 0) then
            begin
              propFOff := UPropReadMOff[pri];
              propFLen := UPropReadMLen[pri];
            end;
            if propFLen > 0 then
            begin
              methName := '';
              for i := 0 to propFLen - 1 do
                AppendChar(methName, TokChars[propFOff + i]);
              cvIdx := FindClassVar(selfClassCi, methName);
              if (cvIdx >= 0) and (cvIdx <> idx) then
              begin
                Result := ParseLValueAST(cvIdx, identTokIdx);
                Exit;
              end;
            end;

            { THE SILENT ONE. This peek used to be `CurTok.Kind = tkAssign`, so
              `with c do A[3] := 9` over
              `property A[i: LongInt]: LongInt read FR write FW` saw the `[`,
              chose the READ field, and stored through FR -- with the read-back
              agreeing, because the read went to the same wrong place. The
              instance-qualified and Self spellings of that identical line both
              stored through FW. }
            if PropAccessIsWrite(TokPos - 1) and (UPropWriteFLen[pri] > 0) then
            begin
              propFOff := UPropWriteFOff[pri];
              propFLen := UPropWriteFLen[pri];
            end
            { a setter METHOD: below. bug-p-with-scoped-property-write-skips-the-setter }
            else if (UPropReadFLen[pri] > 0) and
                    not (PropAccessIsWrite(TokPos - 1) and (UPropWriteMLen[pri] > 0)) then
            begin
              propFOff := UPropReadFOff[pri];
              propFLen := UPropReadFLen[pri];
            end
            else
              propFLen := 0;
            if propFLen > 0 then
            begin
              methName := '';
              for i := 0 to propFLen - 1 do
                AppendChar(methName, TokChars[propFOff + i]);
              ToPropOwner(selfClassCi, withNode, pri, methName);
              fldIdx := FindUField(selfClassCi, methName);
              if fldIdx >= 0 then
              begin
                fieldNode := AllocNode(AN_FIELD);
                ASTLeft[fieldNode] := withNode;
                { codegen re-resolves the field by its own span }
                ASTSOffset[fieldNode] := propFOff;
                ASTSLen[fieldNode] := propFLen;
                tk := IntToTypeKind(UFldTk[fldIdx]);
                recName := UFldRec_[fldIdx];
                ASTTk[fieldNode] := Ord(tk);
                node := fieldNode;
                withResolved := True;
                Break;
              end;
            end;

            { ...and a with-scoped property with METHOD accessors, which this
              arm used to decline IN PROSE -- the note above said "method
              accessors are out of scope here (fall through)" and the fall
              through went all the way out: past the field arm, past the `Free`
              desugar, past the method lookup (a property name is not a method
              name), out of the with loop, and out as `undefined variable`.

              `with c do V := 5` over `property V: LongInt read GetV write
              SetV` is the plainest spelling of a property there is, and every
              OTHER receiver already resolved it -- `c.V`, a bare `V` inside a
              method, `Self.V`. One concept, four resolution paths, and the
              fourth declined in a comment. A comment recording a gap is not a
              guard against reaching it.

              MakeAccessorCall is the right dispatcher here, unlike the
              class-NAME arm further down: the receiver is an INSTANCE, so Self
              belongs at argument 0 for a plain or virtual call and IS the
              receiver itself for an interface. That three-way choice is the one
              thing the eleven hand-rolled accessor calls each got wrong in
              their own way, and it is why this arm asks rather than builds.
              bug-p-a-with-scoped-property-with-method-accessors-is-undefined }
            isAssign := PropIsWritten(pri, TokPos - 1);

            if isAssign and (UPropWriteMLen[pri] > 0) then
            begin
              methName := '';
              for i := 0 to UPropWriteMLen[pri] - 1 do
                AppendChar(methName, TokChars[UPropWriteMOff[pri] + i]);
              mmi := FindPropMeth(selfClassCi, pri, methName, True);
              if mmi >= 0 then
              begin
                mpi := UMthProc_[mmi];
                margIdx := -1; mlastArg := -1;
                if UPropIsIndexed[pri] then ParsePropIndexArgs(margIdx, mlastArg)
                else PropIndexConstArg(pri, margIdx, mlastArg);
                Expect(tkAssign, ':=');
                ParseSetterValue(mpi);
                { A complete call STATEMENT, the same shape the unqualified
                  setter arm below returns: the caller does not go on to expect
                  a `:=` it has already consumed. }
                Result := MakeAccessorCall(selfClassCi, mmi, mpi, withNode,
                            AccessorArgChain(margIdx, mlastArg, CurASTNode));
                Exit;
              end;
            end
            else if (not isAssign) and (UPropReadMLen[pri] > 0) then
            begin
              methName := '';
              for i := 0 to UPropReadMLen[pri] - 1 do
                AppendChar(methName, TokChars[UPropReadMOff[pri] + i]);
              mmi := FindPropMeth(selfClassCi, pri, methName, False);
              if mmi >= 0 then
              begin
                mpi := UMthProc_[mmi];
                margIdx := -1; mlastArg := -1;
                if UPropIsIndexed[pri] then ParsePropIndexArgs(margIdx, mlastArg)
                else PropIndexConstArg(pri, margIdx, mlastArg);
                node := MakeAccessorCall(selfClassCi, mmi, mpi, withNode, margIdx);
                tk := Procs[mpi].RetType;
                recName := ProcRetRecId[mpi];
                if (tk <> tyClass) and (tk <> tyRecord) then recName := REC_NONE;
                { Break, not Exit: a trailing selector on the RESULT
                  (`with c do WriteLn(Items[0].Name)`) is the suffix loop's job,
                  exactly as it is for the field-backed arm above. }
                withResolved := True;
                Break;
              end;
            end;
          end;
        end;
        if fldIdx >= 0 then
        begin
          fieldNode := AllocNode(AN_FIELD);
          ASTLeft[fieldNode] := withNode;
          ASTSOffset[fieldNode] := Tokens[prevTok].SOffset;
          ASTSLen[fieldNode] := Tokens[prevTok].SLen;
          tk := IntToTypeKind(UFldTk[fldIdx]);
          recName := UFldRec_[fldIdx];
          ASTTk[fieldNode] := Ord(tk);
          node := fieldNode;
          { ...and CALLED, when it is a procedural field and a `(` follows:
            `with p^ do init()` (FPC globals.pas:1742). The dotted spelling
            `p^.init()` has its own arm in the selector walk; this one built the
            field and stopped, so the statement parser met the `(` with a
            non-call in hand -- `init is not a procedure or function`. Same
            shared builder as every other procedural call, so defaults, open
            array literals and a result suffix are the dotted spelling's.
            bug-p-a-with-scoped-procedural-field-cannot-be-called-with-parentheses }
          if (CurTok.Kind = tkLParen) and (not UFldIsArray[fldIdx]) and
             (UFldProcSig[fldIdx] >= 0) and ((tk = tyPointer) or (tk = tyRecord)) then
          begin
            node := BuildIndirectCallAST(fieldNode, UFldProcSig[fldIdx], tk = tyRecord);
            tk := Procs[UFldProcSig[fldIdx]].RetType;
            recName := ProcRetRecId[UFldProcSig[fldIdx]];
          end;
          withResolved := True;
          Break;
        end;
        { with-scoped `Free;` with no user Free method — the builtin
          TObject.Free desugar over the with operand (ftpsend's finally). }
        if CaseEqual(fieldName, 'Free') and (CurTok.Kind in [tkSemicolon, tkEnd, tkElse]) and
           (FindUMeth(selfClassCi, 'Free') < 0) then
        begin
          node := GenMakeFreeObjectExpr(CloneAST(withNode), selfClassCi);
          tk := tyInteger;
          recName := REC_NONE;
          withResolved := True;
          Break;
        end;
        { with-scoped METHOD, bare or with args — `with TFTPSend.Create do
          ... if not Login then` (ftpsend). Self = the with operand (a
          materialised temp for call operands, so evaluation is per-call of
          the METHOD, not a re-Create). }
        mmi := FindUMethOverloadAhead(selfClassCi, fieldName, CountCallArgsAhead);
        if (mmi >= 0) and PasSourceNow then
        begin
          { `x.Name(...)` with x the operand: read by the selectors, which know
            defaults, conversions, `[...]` and routines as arguments
            bug-p-a-method-call-in-a-with-converts-no-argument }
          TokPos := prevTok;
          Next;
          SelMemberTok := prevTok;
          tk := IntToTypeKind(ASTTk[withNode]);
          node := ParseClassRecordSelectors(withNode, recId, tk);
          SelMemberTok := -1;
          recName := REC_NONE;
          if (tk = tyClass) or (tk = tyRecord) then recName := ResolveNodeRec(node);
          withResolved := True;
          Break;
        end;
        if mmi >= 0 then
        begin
          EnforceMethVis(mmi, fieldName);
          mpi := UMthProc_[mmi];
          mselfArg := AllocNode(AN_ARG);
          ASTLeft[mselfArg] := withNode;
          if UMthVirSlot[mmi] >= 0 then
          begin
            mcallNode := AllocNode(AN_VIRTUAL_CALL);
            ASTRight[mcallNode] := UMthVirSlot[mmi];
          end
          else
            mcallNode := AllocNode(AN_CALL);
          ASTIVal[mcallNode] := mpi;
          ASTTk[mcallNode] := Ord(Procs[mpi].RetType);
          ASTLeft[mcallNode] := mselfArg;
          mlastArg := mselfArg;
          { A `static` method has no Self: `with R do Add(4)` over `class
            function Add(n: Integer): Integer; static` passed R as n on riscv32
            (6 where FPC says 5; the other 32-bit targets refused the arity).
            The chain then starts at the first real argument.
            bug-p-a-static-class-property-setter-is-passed-the-metaclass }
          if ProcNoSelf[mpi] then
          begin
            ASTLeft[mcallNode] := -1;
            mlastArg := -1;
          end;
          if CurTok.Kind = tkLParen then
          begin
            Next;
            while CurTok.Kind <> tkRParen do
            begin
              ParseExpr;
              margSeq := AllocNode(AN_ARG);
              ASTLeft[margSeq] := CurASTNode;
              if mlastArg < 0 then ASTLeft[mcallNode] := margSeq
              else ASTRight[mlastArg] := margSeq;
              mlastArg := margSeq;
              if CurTok.Kind = tkComma then Next
              else if CurTok.Kind <> tkRParen then Error('expected comma or close parenthesis');
            end;
            Expect(tkRParen, ')');
          end;
          tk := Procs[mpi].RetType;
          recName := ProcRetRecId[mpi];
          node := mcallNode;
          withResolved := True;
          Break;
        end;
      end
      else if (recId <> REC_NONE) and (recId < REC_UCLASS_BASE) then
      begin
        tk := RecFieldType(recId, fieldName);
        if tk <> tyUnknown then
        begin
          fieldNode := AllocNode(AN_FIELD);
          ASTLeft[fieldNode] := withNode;
          ASTSOffset[fieldNode] := Tokens[prevTok].SOffset;
          ASTSLen[fieldNode] := Tokens[prevTok].SLen;
          recName := RecFieldRecId(recId, fieldName);
          ASTTk[fieldNode] := Ord(tk);
          node := fieldNode;
          withResolved := True;
          Break;
        end;
      end;
    end;
  end;

  if not withResolved then
  begin
    if idx < 0 then
    begin
      fldIdx := -1;
      if (CurSelfClass >= REC_UCLASS_BASE) and (CurProc >= 0) and (Procs[CurProc].ParamCount > 0) then
      begin
        selfClassCi := SelfMemberCi(fieldName);
        fldIdx := FindUField(selfClassCi, fieldName);
        if PasSourceNow and (identTokIdx >= 0) and (selfClassCi <> CurSelfClass - REC_UCLASS_BASE) and
           (UClsHelperTk[selfClassCi] < 0) then
        begin
          { the name is an ancestor's, see SeenAsAncestor: as `TAnc(Self).Name` }
          node := GenMakeIdent(Procs[CurProc].Params[0].SymIdx, tyClass);
          node := SeenAsAncestor(node, CurSelfClass, REC_UCLASS_BASE + selfClassCi);
          TokPos := identTokIdx;
          Next;
          SelMemberTok := identTokIdx;
          tk := tyClass;
          node := ParseClassRecordSelectors(node, REC_UCLASS_BASE + selfClassCi, tk);
          SelMemberTok := -1;
          LastExprTk := tk;
          Result := node;
          Exit;
        end;
      end;

      { Bare `GetInterface(IID, Obj)` inside a method — implicit Self, which is how
        testutils' QueryInterface calls it. Only when the class has no method of that
        name, so a user's own GetInterface still wins. }
      if (CurSelfClass >= REC_UCLASS_BASE) and (CurProc >= 0) and
         (Procs[CurProc].ParamCount > 0) and
         CaseEqual(fieldName, 'GetInterface') and (CurTok.Kind = tkLParen) and
         (FindUMeth(CurSelfClass - REC_UCLASS_BASE, 'GetInterface') < 0) and
         (FindProc('__pxxGetInterface') >= 0) then
      begin
        selfIdx := Procs[CurProc].Params[0].SymIdx;
        selfNode := AllocNode(AN_IDENT);
        ASTIVal[selfNode] := selfIdx;
        { Self is tyClass for a class method but tyRecord for an ADVANCED RECORD's method
          — take the symbol's real type rather than assuming a class, or a record Self is
          dereferenced as an object pointer and the field access segfaults. }
        ASTTk[selfNode] := Ord(Syms[selfIdx].TypeKind);
        fldIdx := GenMakeGetInterfaceCall(selfNode);
        if fldIdx >= 0 then
        begin
          tk := tyBoolean;
          recName := REC_NONE;
          Result := fldIdx;
          Exit;
        end;
      end;

      { Bare `class var` name inside a method body (fpcunit's `Inc(AssertCount)`).
        Keyed on CurMethClass, not CurSelfClass, so it also resolves in a `class
        procedure` — that is static, has no Self, and a class var needs none: its
        storage is one shared global. An instance field of the same name wins,
        matching FPC. }
      cvIdx := -1;
      if (fldIdx < 0) and (CurMethClass >= REC_UCLASS_BASE) and (CurProc >= 0) then
        cvIdx := FindClassVar(CurMethClass - REC_UCLASS_BASE, fieldName);
      { …and a bare TYPED class const (`const X: T = ...`), which is writable
        STORAGE like a class var rather than a literal, so it resolves to a
        symbol and re-enters the same way. The untyped forms do NOT come through
        here — they have no symbol and are answered as literals by
        EmitClassConstNode further down. Placed beside the class-var lookup
        because they are the same question about the same kind of thing; a
        separate branch elsewhere is how the two would drift.
        bug-p-two-classes-typed-consts-of-the-same-name-collide }
      if (cvIdx < 0) and (fldIdx < 0) and (CurMethClass >= REC_UCLASS_BASE) and (CurProc >= 0) then
        cvIdx := FindClassConstSym(CurMethClass - REC_UCLASS_BASE, fieldName);

      { …and a bare CLASS PROPERTY whose accessor for THIS DIRECTION is a class
        var. Keyed on CurMethClass for the same reason the class var above is:
        a `class procedure ... static` has no Self, and a class var needs none,
        so the Self-keyed property path further down is never entered there and
        the name came out as `undefined variable` (tstatic2).

        THE DIRECTION IS NOT A DETAIL. tstatic2's property is
        `read FSomethingStatic write SetSomethingStatic` — a class var one way
        and a static method the other — so resolving the write side here would
        silently bypass the setter. Only the slot for the direction actually
        being parsed may answer.
        bug-p-a-class-property-cannot-be-backed-by-a-class-var }
      if (cvIdx < 0) and (fldIdx < 0) and (CurMethClass >= REC_UCLASS_BASE) and (CurProc >= 0) then
      begin
        pri := FindUProp(CurMethClass - REC_UCLASS_BASE, fieldName);
        if pri >= 0 then
        begin
          propFOff := 0; propFLen := 0;
          isAssign := PropIsWritten(pri, TokPos - 1);
          if isAssign and (UPropWriteMLen[pri] > 0) then
          begin
            propFOff := UPropWriteMOff[pri];
            propFLen := UPropWriteMLen[pri];
          end
          else if (not isAssign) and (UPropReadMLen[pri] > 0) then
          begin
            propFOff := UPropReadMOff[pri];
            propFLen := UPropReadMLen[pri];
          end;
          if propFLen > 0 then
          begin
            methName := '';
            for i := 0 to propFLen - 1 do
              AppendChar(methName, TokChars[propFOff + i]);
            cvIdx := FindClassVar(CurMethClass - REC_UCLASS_BASE, methName);
          end;
          { a method accessor, where there is no Self to reach it by
            bug-p-a-bare-class-property-is-undefined-in-a-class-method }
          if (cvIdx < 0) and (propFLen > 0) and UPropIsClass[pri] and (CurSelfClass < REC_UCLASS_BASE) then
          begin
            Result := ParseClassPropAccess(CurMethClass - REC_UCLASS_BASE, pri, fieldName, prevTok);
            Exit;
          end;
        end;
      end;

      if cvIdx >= 0 then
      begin
        { Re-enter with the backing global resolved: the idx >= 0 path already
          handles every suffix (index, field, deref) on it. }
        Result := ParseLValueAST(cvIdx, identTokIdx);
        Exit;
      end;

      if fldIdx >= 0 then
    begin
      { --strict-visibility: a bare (implicit-Self) field access. Own-class members
        always pass; the check bites an INHERITED strict-private field reached from
        a descendant method (tclass12b). }
      if StrictVisibility then
        EnforceMemberVis(FieldDeclClass(fldIdx), UFldVis[fldIdx], fieldName);
      selfIdx := Procs[CurProc].Params[0].SymIdx;
      selfNode := AllocNode(AN_IDENT);
      ASTIVal[selfNode] := selfIdx;
      ASTTk[selfNode] := Ord(Syms[selfIdx].TypeKind);   { tyRecord for an advanced-record method }

      fieldNode := AllocNode(AN_FIELD);
      ASTLeft[fieldNode] := selfNode;
      ASTSOffset[fieldNode] := Tokens[prevTok].SOffset;
      ASTSLen[fieldNode] := Tokens[prevTok].SLen;

      tk := IntToTypeKind(UFldTk[fldIdx]);
      recName := UFldRec_[fldIdx];
      ASTTk[fieldNode] := Ord(tk);

      node := fieldNode;

      { Indirect call through a procedural-type FIELD, unqualified inside a
        method: FOnKeyPtrCompare(a, b) == Self.FOnKeyPtrCompare(a, b)
        (fgl's compare-callback fields). Mirrors the qualified rec.field(args)
        path below. }
      if (CurTok.Kind = tkLParen) and (not UFldIsArray[fldIdx]) and
         ((tk = tyPointer) or (tk = tyRecord)) and (UFldProcSig[fldIdx] >= 0) then
      begin
        fldSigPi := UFldProcSig[fldIdx];
        isMethodPtr := (tk = tyRecord);
        Expect(tkLParen, '(');
        argsHead2 := -1; lastArg2 := -1;
        while CurTok.Kind <> tkRParen do
        begin
          ParseExpr;
          argSeq2 := AllocNode(AN_ARG);
          ASTLeft[argSeq2] := CurASTNode;
          if argsHead2 = -1 then argsHead2 := argSeq2
          else ASTRight[lastArg2] := argSeq2;
          lastArg2 := argSeq2;
          if CurTok.Kind = tkComma then Next
          else if CurTok.Kind <> tkRParen then Error('expected comma or close parenthesis');
        end;
        Expect(tkRParen, ')');
        callIndNode := AllocNode(AN_CALL_IND);
        ASTLeft[callIndNode]  := argsHead2;
        ASTRight[callIndNode] := fieldNode;
        ASTIVal[callIndNode]  := fldSigPi;
        ASTTk[callIndNode]    := Ord(Procs[fldSigPi].RetType);
        if isMethodPtr then ASTSLen[callIndNode] := 1 else ASTSLen[callIndNode] := 0;
        node := callIndNode;
        tk := Procs[fldSigPi].RetType;
        recName := ProcRetRecId[fldSigPi];
      end;
    end
    else if (CurSelfClass >= REC_UCLASS_BASE) and (CurProc >= 0)
            and (Procs[CurProc].ParamCount > 0)
            and (FindUProp(SelfMemberCi(fieldName), fieldName) >= 0) then
    begin
      { Bare (unqualified) property access inside a method -> implicit Self.<prop>.
        Field-backed read/write rewrites to the backing field (like the bare-field
        path above) using the correct accessor for the context. Method-backed READ
        builds the getter call; an INDEXED property builds the getter/setter call
        with the [index] args (fgl's InternalItems[i] / [i] := v). A non-indexed
        method-backed WRITE stays Self.<prop> := ... (needs the RHS earlier than
        this path sees it). See bug-unqualified-property-in-method. }
      selfClassCi := SelfMemberCi(fieldName);
      pri := FindUProp(selfClassCi, fieldName);
      isAssign := PropIsWritten(pri, TokPos - 1);
      selfIdx := Procs[CurProc].Params[0].SymIdx;
      selfNode := AllocNode(AN_IDENT);
      ASTIVal[selfNode] := selfIdx;
      ASTTk[selfNode] := Ord(Syms[selfIdx].TypeKind);   { tyRecord for an advanced-record method }
      if UPropIsIndexed[pri] and
         (((isAssign) and (UPropWriteFLen[pri] > 0)) or
          ((not isAssign) and (UPropReadFLen[pri] > 0))) then
      begin
        { An indexed property with a FIELD accessor. The subscript is an ARRAY
          index on the backing field, NOT a pair of accessor arguments, so the
          `[` has to stay in the stream for the trailing-selector loop -- which
          is why this is decided BEFORE ParsePropIndexArgs rather than inside
          the method branch below.

          FPC refuses this declaration outright (`Incompatible types: got
          "Array[0..3] Of LongInt" expected "LongInt"`), so there is no oracle
          for it and pxx accepting it is not a defect. Answering DIFFERENTLY in
          four places is: `c.A[1]`, `Self.A[1]` and `with c do A[1]` all
          resolved it through the selector walker's field arm, and the bare
          spelling alone said `indexed property has no setter`. An internal
          inconsistency is a bug under any policy -- the same reason the
          variant part's own alignment row was one.
          refactor-p-one-lvalue-path-for-statements-and-expressions }
        if isAssign then
        begin
          propFOff := UPropWriteFOff[pri]; propFLen := UPropWriteFLen[pri];
        end
        else
        begin
          propFOff := UPropReadFOff[pri]; propFLen := UPropReadFLen[pri];
        end;
        fieldName := '';
        for i := 0 to propFLen - 1 do
          AppendChar(fieldName, TokChars[propFOff + i]);
        ToPropOwner(selfClassCi, selfNode, pri, fieldName);
        fldIdx := FindUField(selfClassCi, fieldName);
        if fldIdx < 0 then Error('property backing field not found: ' + fieldName);
        viaProp := True;
        fieldNode := AllocNode(AN_FIELD);
        ASTLeft[fieldNode] := selfNode;
        { codegen re-resolves the field by its own span, as every other
          property-to-field rewrite here does }
        ASTSOffset[fieldNode] := propFOff;
        ASTSLen[fieldNode] := propFLen;
        tk := IntToTypeKind(UFldTk[fldIdx]);
        recName := UFldRec_[fldIdx];
        ASTTk[fieldNode] := Ord(tk);
        node := fieldNode;
        { falls through to the trailing-selector loop, which takes the `[i]` }
      end
      else if UPropIsIndexed[pri] then
      begin
        if CurTok.Kind <> tkLBrack then
          Error('indexed property requires an index: ' + fieldName);
        ParsePropIndexArgs(margIdx, mlastArg);
        methName := '';
        if isAssign then
        begin
          if UPropWriteMLen[pri] = 0 then Error('indexed property has no setter: ' + fieldName);
          for i := 0 to UPropWriteMLen[pri] - 1 do
            AppendChar(methName, TokChars[UPropWriteMOff[pri] + i]);
        end
        else
        begin
          if UPropReadMLen[pri] = 0 then Error('indexed property has no getter method: ' + fieldName);
          for i := 0 to UPropReadMLen[pri] - 1 do
            AppendChar(methName, TokChars[UPropReadMOff[pri] + i]);
        end;
        mmi := FindPropMeth(selfClassCi, pri, methName, isAssign);
        if mmi < 0 then Error('property accessor method not found: ' + methName);
        mpi := UMthProc_[mmi];
        if UMthVirSlot[mmi] >= 0 then
        begin
          mcallNode := AllocNode(AN_VIRTUAL_CALL);
          ASTRight[mcallNode] := UMthVirSlot[mmi];
        end
        else
          mcallNode := AllocNode(AN_CALL);
        ASTIVal[mcallNode] := mpi;
        ASTTk[mcallNode] := Ord(Procs[mpi].RetType);
        mselfArg := AllocNode(AN_ARG);
        ASTLeft[mselfArg] := selfNode;
        ASTLeft[mcallNode] := mselfArg;
        ASTRight[mselfArg] := margIdx;   { self, index... }
        { a `static` accessor of a class property takes no Self
          bug-p-an-indexed-static-class-property-is-passed-self }
        if ProcNoSelf[mpi] then ASTLeft[mcallNode] := margIdx;
        if isAssign then
        begin
          Expect(tkAssign, ':=');
          ParseSetterValue(mpi);
          margSeq := AllocNode(AN_ARG);
          ASTLeft[margSeq] := CurASTNode;  { self, index..., value }
          ASTRight[mlastArg] := margSeq;
          Result := mcallNode;   { complete setter statement; the statement
                                   caller accepts a returned call node as-is }
          Exit;
        end;
        tk := Procs[mpi].RetType;
        if (tk = tyClass) or (tk = tyRecord) then recName := ProcRetRecId[mpi]
        else recName := REC_NONE;
        node := mcallNode;
        { falls through to the trailing-selector loop (e.g. InternalItems[i]^) }
      end
      else if isAssign then
      begin
        { assignment target: use the WRITE accessor }
        if UPropWriteFLen[pri] > 0 then
        begin
          fieldName := '';
          for i := 0 to UPropWriteFLen[pri] - 1 do
            AppendChar(fieldName, TokChars[UPropWriteFOff[pri] + i]);
          ToPropOwner(selfClassCi, selfNode, pri, fieldName);
          fldIdx := FindUField(selfClassCi, fieldName);
          if fldIdx < 0 then Error('property backing field not found: ' + fieldName);
          fieldNode := AllocNode(AN_FIELD);
          ASTLeft[fieldNode] := selfNode;
          ASTSOffset[fieldNode] := UPropWriteFOff[pri];
          ASTSLen[fieldNode] := UPropWriteFLen[pri];
          tk := IntToTypeKind(UFldTk[fldIdx]);
          recName := UFldRec_[fldIdx];
          ASTTk[fieldNode] := Ord(tk);
          node := fieldNode;
        end
        else if UPropWriteMLen[pri] > 0 then
        begin
          { unqualified setter-method write: Capacity := v -> Self.SetCapacity(v)
            (same complete-call-statement shape as the indexed branch above) }
          methName := '';
          for i := 0 to UPropWriteMLen[pri] - 1 do
            AppendChar(methName, TokChars[UPropWriteMOff[pri] + i]);
          mmi := FindPropMeth(selfClassCi, pri, methName, True);

          { ...or a CLASS VAR. A property's accessor slot holds a NAME, and both
            declaration parsers put anything that is not an instance FIELD into
            the METHOD slot -- so a `class var` backing arrives here and the
            diagnostic names the lookup that failed rather than the one that was
            missing. Re-enter on the backing GLOBAL, exactly like the bare
            class-var path above; do NOT build a MakeAccessorCall against
            selfNode. That would compile and run and read PER-INSTANCE storage
            where the program asked for the shared slot -- a wrong value with no
            diagnostic. bug-p-a-class-property-cannot-be-backed-by-a-class-var }
          if mmi < 0 then Error('setter method not found: ' + methName);
          mpi := UMthProc_[mmi];
          Expect(tkAssign, ':=');
          ParseSetterValue(mpi);
          { Setter args: [index const], value; MakeAccessorCall places Self. }
          margIdx := -1; mlastArg := -1;
          PropIndexConstArg(pri, margIdx, mlastArg);
          mcallNode := MakeAccessorCall(selfClassCi, mmi, mpi, selfNode,
                         AccessorArgChain(margIdx, mlastArg, CurASTNode));
          Result := mcallNode;
          Exit;
        end
        else
          Error('property is read-only: ' + fieldName);
      end
      else if UPropReadFLen[pri] > 0 then
      begin
        { backing read field -> resolve + build Self.field }
        fieldName := '';
        for i := 0 to UPropReadFLen[pri] - 1 do
          AppendChar(fieldName, TokChars[UPropReadFOff[pri] + i]);
        ToPropOwner(selfClassCi, selfNode, pri, fieldName);
        fldIdx := FindUField(selfClassCi, fieldName);
        if fldIdx < 0 then Error('property backing field not found: ' + fieldName);
        fieldNode := AllocNode(AN_FIELD);
        ASTLeft[fieldNode] := selfNode;
        { source location of the BACKING field name (not the property name) — codegen
          re-resolves the field by this span, like the qualified Self.<prop> path. }
        ASTSOffset[fieldNode] := UPropReadFOff[pri];
        ASTSLen[fieldNode] := UPropReadFLen[pri];
        tk := IntToTypeKind(UFldTk[fldIdx]);
        recName := UFldRec_[fldIdx];
        ASTTk[fieldNode] := Ord(tk);
        node := fieldNode;
        { Indirect call through a PROCEDURAL-typed property, unqualified inside
          a method: OnStatus(Self, ...) with `property OnStatus: THook read
          FOnStatus` (blcksock's DoStatus). Same shape as the bare proc-field
          call above, over the backing field. }
        if (CurTok.Kind = tkLParen) and (not UFldIsArray[fldIdx]) and
           ((tk = tyPointer) or (tk = tyRecord)) and (UFldProcSig[fldIdx] >= 0) then
        begin
          fldSigPi := UFldProcSig[fldIdx];
          isMethodPtr := (tk = tyRecord);
          Expect(tkLParen, '(');
          argsHead2 := -1; lastArg2 := -1;
          while CurTok.Kind <> tkRParen do
          begin
            ParseExpr;
            argSeq2 := AllocNode(AN_ARG);
            ASTLeft[argSeq2] := CurASTNode;
            if argsHead2 = -1 then argsHead2 := argSeq2
            else ASTRight[lastArg2] := argSeq2;
            lastArg2 := argSeq2;
            if CurTok.Kind = tkComma then Next
            else if CurTok.Kind <> tkRParen then Error('expected comma or close parenthesis');
          end;
          Expect(tkRParen, ')');
          callIndNode := AllocNode(AN_CALL_IND);
          ASTLeft[callIndNode]  := argsHead2;
          ASTRight[callIndNode] := fieldNode;
          ASTIVal[callIndNode]  := fldSigPi;
          ASTTk[callIndNode]    := Ord(Procs[fldSigPi].RetType);
          if isMethodPtr then ASTSLen[callIndNode] := 1 else ASTSLen[callIndNode] := 0;
          node := callIndNode;
          tk := Procs[fldSigPi].RetType;
          recName := ProcRetRecId[fldSigPi];
        end;
      end
      else if UPropReadMLen[pri] > 0 then
      begin
        { backing getter method -> build a (virtual) call with Self as arg }
        methName := '';
        for i := 0 to UPropReadMLen[pri] - 1 do
          AppendChar(methName, TokChars[UPropReadMOff[pri] + i]);
        mmi := FindPropMeth(selfClassCi, pri, methName, False);

        { class-var backing -- the read sibling of the setter arm above, and it
          fails the same way for the same reason. }
        if mmi < 0 then Error('property getter method not found: ' + methName);
        mpi := UMthProc_[mmi];
        margIdx := -1; mlastArg := -1;
        PropIndexConstArg(pri, margIdx, mlastArg);
        mcallNode := MakeAccessorCall(selfClassCi, mmi, mpi, selfNode, margIdx);
        tk := Procs[mpi].RetType;
        recName := REC_NONE;
        if (tk = tyClass) or (tk = tyRecord) then recName := ProcRetRecId[mpi];
        node := mcallNode;
      end
      else
        Error('property is write-only: ' + fieldName);
    end
    else
    begin
      aliasIdx := FindTypeAlias(fieldName);
      if (aliasIdx >= 0) and (CurTok.Kind = tkLParen) then
      begin
        Next; { consume '(' }
        ParseExpr;
        Expect(tkRParen, ')');
        node := AllocNode(AN_PTR_CAST);
        ASTLeft[node] := CurASTNode;
        ASTIVal[node] := aliasIdx;
        ASTTk[node]   := Ord(tyPointer);
        tk := tyPointer;
        recName := AliasElemRec[aliasIdx];
      end
      else
      begin
        ci := FindUClass(fieldName);
        { TARGET-TYPE-NAME receiver for a type helper: `UInt32.GetSignMask`,
          `UInt32.SIZED_SIGN_MASK[i]`. The type's own name is not a class, so
          FindUClass misses and this used to be `undefined variable (UInt32)`.

          Resolving it to the HELPER's ci makes it the exact spelling that
          already works — `TU32Helper.GetSignMask` — so the whole static /
          class-var / class-const block below serves it unchanged, including
          the `UClsIsRecord[ci]` arm that passes a by-value dummy Self because a
          helper has no metaclass. One resolver, two spellings, rather than a
          second dispatch path (devdocs/dev/normalise-dont-special-case.md).

          Guarded three ways so no other `.` path can be caught: a dot must
          follow (a BARE `UInt32` must stay a type name, not become a class
          reference), the name must denote a type, and that type must actually
          have a helper in scope. A member that then does not exist still gets
          the ordinary "class method not found", which names the helper —
          strictly more informative than "undefined variable".
          feature-pascal-type-helpers v3 }
        if (ci < 0) and (CurTok.Kind = tkDot) then
        begin
          helperTk := BuiltinTypeNameTk(fieldName);
          if helperTk = tyUnknown then
          begin
            helperAi := FindTypeAlias(fieldName);
            if helperAi >= 0 then helperTk := IntToTypeKind(AliasTk[helperAi]);
          end;
          if helperTk <> tyUnknown then
            if helperTk = tySet then ci := FindHelperForSet(AliasElemTk[helperAi], AliasSetElemTk[helperAi])
            else ci := FindHelperForType(helperTk, REC_NONE);
          { an enum's helper, when the name after the dot is one of its methods and
            not a member of the enum }
          helperAi := FindEnumType(fieldName);
          if (helperAi >= 0) and (TokPos < TokCount) and (Tokens[TokPos].Kind = tkIdent) then
          begin
            ci := FindHelperForSem(tyInteger, REC_NONE, SemEnum(helperAi));
            if ci >= 0 then
              if FindUMeth(ci, GetTokenStr(TokPos)) < 0 then ci := -1;
          end;
        end;
        if PxxDbgEnabled('a.qual') then WriteLn('PXXDBG a.qual MEMBER field=', fieldName, ' flat=', ci);
        if ci >= 0 then
        begin
          if CurTok.Kind <> tkDot then
          begin
            { An INTERFACE name used as a value is NOT a metaclass -- an interface
              has no class reference. In Pascal it means its GUID, and nothing
              else: `g := IHello`, `obj.GetInterface(IHello, f)`. Falling through
              to AN_CLASSREF made the record copy read 16 bytes of the RTTI blob
              (a name pointer and a parent pointer) into the caller's TGuid, with
              no diagnostic and a plausible-looking result.
              bug-a-an-interface-name-as-a-guid-value-copies-rtti }
            if UClsIsInterface[ci] then
            begin
              if not UClsHasGuid[ci] then
                Error('interface "' + fieldName + '" has no GUID, so it has no value form');
              node := AllocNode(AN_GUIDCONST);
              ASTIVal[node] := InternGuidBlob(ci);
              { Typed as the RECORD TGuid, not as a pointer: that is what it is,
                and it is what lets the ordinary record paths carry it -- copy on
                assignment, by-address for a const parameter, overload matching
                against `const IID: TGuid`. RegisterBuiltinTGuid mints the record
                unconditionally, so the lookup cannot miss. }
              guidRec := FindUClass('TGuid');
              ASTTk[node] := Ord(tyRecord);
              tk := tyRecord;
              recName := REC_UCLASS_BASE + guidRec;
              ASTSLen[node] := recName;
              Result := node;
              Exit;
            end;
            { Class identifier used as a value (metaclass / class reference):
              `TForm1` passed to CreateForm etc. Yields the runtime address of
              the class's RTTI blob (PClassRTTI), resolved post-EmitRTTI. }
            node := AllocNode(AN_CLASSREF);
            ASTIVal[node] := ci;
            ASTTk[node] := Ord(tyPointer);
            tk := tyPointer;
            recName := REC_NONE;
            Result := node;
            Exit;
          end;
          Expect(tkDot, '.');
          if not IsMethodNameTok then Error('expected class method name');
          fieldName := GetTokenStr(TokPos - 1);  { keyword-token names carry no SVal }
          qualNameTok := TokPos - 1;             { for a class var: re-enter on it, suffixes and all }
          Next;

          { `TOuter.TInner.Create` — the middle name is a nested TYPE, i.e. a
            SCOPE, not a member. Without this the lookup asked touter for a
            method called `tinner` and said "class method not found", so a
            nested class could be named in a declaration and never constructed —
            a half-working feature. Loops, because nesting does.
            bug-a-duplicate-class-name-check-is-scope-blind }
          { FindNestedClassLikeCi, not FindNestedType: a nested type ALIAS
            (`type TP = TThing;` inside TTest) is a legal scope too, and it is
            invisible to the registry. `TTest.TP.Make` asked TTest for a METHOD
            called `TP` and answered `class method not found (TP)` while
            `var o: TTest.TP` compiled -- the declaration path already consulted
            both tables and this walk consulted one. The nested-CLASS spelling
            (`TTest.TInner.Make`) has always worked, which is what localises it.
            bug-p-a-qualified-nested-alias-is-invisible-to-low-high-and-a-constructor }
          while (CurTok.Kind = tkDot) and (FindNestedClassLikeCi(ci, fieldName) >= 0) do
          begin
            ci := FindNestedClassLikeCi(ci, fieldName);
            Expect(tkDot, '.');
            if not IsMethodNameTok then Error('expected class method name');
            fieldName := GetTokenStr(TokPos - 1);
            qualNameTok := TokPos - 1;
            Next;
          end;

          { ...and as a value, `o.ClassType = TOuter.TInner`, its class reference }
          if (CurTok.Kind <> tkLParen) and (FindNestedClassLikeCi(ci, fieldName) >= 0) then
          begin
            node := AllocNode(AN_CLASSREF);
            ASTIVal[node] := FindNestedClassLikeCi(ci, fieldName);
            ASTTk[node] := Ord(tyPointer);
            tk := tyPointer;
            recName := REC_NONE;
            Result := node;
            Exit;
          end;

          mmi := -1;

          { A CLASS HELPER'S class method, reached through the extended class's
            NAME: `TA.Other` where `TH = class helper for TA` declares
            `class function Other`. ClassHelperRecFor is the one resolver the two
            INSTANCE member-lookup loops ask -- its own note says it exists so a
            redirect cannot drift between them -- and this METACLASS path was the
            third loop that never asked it, so `TA.Other` answered `class method
            not found`. Third copy of one question, which is the shape
            normalise-dont-special-case names.

            hostCi KEEPS THE CLASS THE CALL WAS SPELLED ON, and that is not
            bookkeeping -- it is the answer to what `Self` is. In Delphi a class
            helper's class method receives the class reference the call was made
            through, so `TA.Other` passes TA and a descendant's spelling passes
            the descendant. The helper row itself has UClsIsRecord set and no
            VMT, so the arm below would otherwise hand it the by-value dummy that
            a record/type helper correctly gets, and the body would read nil.
            bug-p-a-class-helpers-class-method-is-refused-by-the-record-metaclass-rule }
          { ...AND IT IS ASKED FIRST, NOT AS A FALLBACK. This was `if mmi < 0 then`
            until 2026-09-09, i.e. only when the class had NO member of that name,
            so a helper could add a class method and never override one:
            `TTest.CS` found TTest's own CS and never asked. That is not FPC's
            rule and ClassHelperRecFor's own comment says so three lines up --
            the walk INTERLEAVES, consulting the helper for each class BEFORE
            that class's own members, which is exactly why it returns recId
            unchanged when the class's member wins. Asking it first therefore
            costs nothing for a class with no helper and is the only order that
            can answer both directions.
            THE SIBLING SITES ALREADY DID THIS. Both instance loops
            (:2699, :5478) call it unconditionally, in front of every lookup, and
            say so in their comments; only this metaclass path guarded it. So the
            observable was: helper INSTANCE methods dispatched and helper
            CLASS-LEVEL methods never did, with `static` innocent -- one question,
            three copies, and the copy added last added it wrong.
            bug-p-a-generic-routine-body-does-not-see-its-own-units-class-helper }
          helperRec := ClassHelperRecFor(REC_UCLASS_BASE + ci, fieldName);
          if helperRec <> REC_UCLASS_BASE + ci then
          begin
            hostCi := ci;
            ci := helperRec - REC_UCLASS_BASE;
            mmi := FindUMethOverloadAhead(ci, fieldName, CountCallArgsAhead);
            if mmi < 0 then mmi := FindUMeth(ci, fieldName);
            { the helper names it but not at this ARITY: fall back to the extended
              class, which is what the redirect was standing in front of }
            if mmi < 0 then begin ci := hostCi; hostCi := -1; end;
          end;

          { The extended class's own member, reached when no helper claimed the
            name. Overload-aware: `TAssert.AssertNotNull(x)` and
            `TAssert.AssertNotNull(msg, x)` are different methods. FindUMeth takes
            the first NAME match and ignores the argument count, so the wrong
            overload was picked (and then complained about the arguments it did
            not get). CountCallArgsAhead reads the call ahead -- the method name is
            already consumed here, so it is scanning from the '('. }
          if mmi < 0 then mmi := FindUMethOverloadAhead(ci, fieldName, CountCallArgsAhead);
          if mmi < 0 then mmi := FindUMeth(ci, fieldName);

          { NilPy `Base.__init__(self, n)` — the pre-super() spelling of a
            base-class constructor call, and still ordinary Python. The ctor is
            registered under PyMethodName's 'create', so the raw name above
            finds nothing and this died on 'class method not found: __init__'
            while the neighbouring `Base.show(self)` and `super().__init__(n)`
            both worked (bug-nilpy-unbound-base-class-init-call-is-rejected).

            The flag is the load-bearing half. Resolving the name alone would
            hand a CTOR to the UMthIsCtor branch below, which CONSTRUCTS via
            BuildMetaclassNew — a fresh instance, initialised and then thrown
            away, leaving self's base fields unset with no diagnostic. That is
            a silent wrong value where we currently have a clean error, so the
            flag steers past that branch into the unbound path, which calls the
            ctor BODY with the caller's self as receiver — exactly what
            `super().__init__` already lowers to. }
          pyInitCall := False;

          { A CLASS PROPERTY reached through the class name: `TJSONData.CompressedJSON := False`
            (fcl-json). Its accessors are static class methods, whose Self is the METACLASS --
            so the receiver is the class reference itself, and GenMakeStaticMethodCall does the
            rest. Checked after methods (a method of that name wins) and before class vars. }
          if mmi < 0 then
          begin
            cpPri := FindUProp(ci, fieldName);
            if cpPri >= 0 then
            begin
              Result := ParseClassPropAccess(ci, cpPri, fieldName, qualNameTok);
              Exit;
            end;
          end;

          if mmi < 0 then
          begin
            { class variable: TClass.cnt -> the backing global var (an lvalue, so
              read and write both work). }
            fldIdx := FindClassVar(ci, fieldName);
            if fldIdx >= 0 then
            begin
              { Re-enter with the backing global resolved, exactly like the bare-name
                path above: the idx >= 0 arm of this same function already parses every
                suffix. Building a bare AN_IDENT here instead left a following `[` for
                a caller that had no use for it, so `TC.F[0]` — a class-qualified read
                of a class-var ARRAY — was `unexpected token` while the same array
                indexed fine through `Self` or an instance. One resolver, three
                spellings. }
              Result := ParseLValueAST(fldIdx, qualNameTok);
              Exit;
            end;

            { `TFoo.MaxItems` — a class CONST, qualified by its class. Scoped ones
              (scalar/string/set) live under a mangled key in the class-const
              registry, resolved by walking the class chain from `ci`; visibility
              enforced under --strict-visibility. bug-pascal-class-const-visibility. }
            ccReg := FindClassConst(ci, fieldName);
            if ccReg >= 0 then
            begin
              if StrictVisibility then
                EnforceMemberVis(ClassConstCi[ccReg], ClassConstVis[ccReg], fieldName);
              ccKey := ClassConstMangle(ClassConstCi[ccReg], fieldName);
              ccNode := EmitClassConstNode(ccKey, ccTk);
              if ccNode >= 0 then
              begin
                tk := ccTk; recName := REC_NONE;
                Result := ccNode;
                Exit;
              end;
              { No literal backing — a TYPED class const (`const X: T = ...`)
                is writable STORAGE, not a value, so it has a symbol instead.
                Re-enter with that symbol exactly as the class-VAR branch above
                does, which is what makes `TFoo.TAG[1]` parse its suffixes.
                bug-p-two-classes-typed-consts-of-the-same-name-collide }
              fldIdx := FindSym(ccKey);
              if fldIdx >= 0 then
              begin
                Result := ParseLValueAST(fldIdx, qualNameTok);
                Exit;
              end;
            end;

            { Legacy/global fallback — a typed class const (real storage, still
              global) or a plain unit const named through its class. }
            fldIdx := FindStrConst(fieldName);     { a STRING const lives in its own table }
            if fldIdx >= 0 then
            begin
              node := AllocNode(AN_STR_LIT);
              ASTSOffset[node] := StrConstSOff[fldIdx];
              ASTSLen[node] := StrConstSLen[fldIdx];
              ASTTk[node] := Ord(tyString);
              tk := tyString;
              recName := REC_NONE;
              Result := node;
              Exit;
            end;
            fldIdx := FindSym(fieldName);
            if (fldIdx >= 0) and (Syms[fldIdx].Kind = skConst) then
            begin
              node := AllocNode(AN_INT_LIT);
              ASTIVal[node] := Syms[fldIdx].ConstVal;
              ASTTk[node] := Ord(Syms[fldIdx].TypeKind);
              tk := Syms[fldIdx].TypeKind;
              recName := REC_NONE;
              Result := node;
              Exit;
            end;

            { A class-reference operation named on the class LITERAL itself:
              `TMid.InheritsFrom(TBase)`, `TFoo.ClassName`. The class as a value IS
              its RTTI blob pointer (AN_CLASSREF), which is exactly the blob these
              operations walk. }
            if IsClassRefOpName(fieldName) then
            begin
              mcallNode := AllocNode(AN_CLASSREF);
              ASTIVal[mcallNode] := ci;
              ASTTk[mcallNode] := Ord(tyPointer);
              mcallNode := GenMakeClassRefOp(mcallNode, fieldName, tk);
              if mcallNode >= 0 then
              begin
                recName := REC_NONE;
                Result := ParseClassRefOpTail(mcallNode, tk);
                Exit;
              end;
            end;

            { RECOVERS: a member that does not exist on a class NAMED as a
              type is the metaclass twin of `r.nofield`, and the parser is in
              exactly the same place — a well-formed token stream, the member
              consumed, nothing to resync. It was the halt that stopped a file
              at its fifth mistake while fpc reported all fifteen.
              feature-a-error-does-not-halt-so-a-parse-can-be-speculative }
            { the root constructor of a class that declares none: `T.Create.Go;`
              bug-p-a-statement-starting-with-the-implicit-create-is-refused }
            if CaseEqual(fieldName, 'Create') and (not UClsIsRecord[ci]) and (not UClsIsInterface[ci]) and
               (not PyExprMode) then
            begin
              node := AllocNode(AN_CLASSREF);
              ASTIVal[node] := ci;
              ASTTk[node] := Ord(tyPointer);
              node := BuildMetaclassNew(node, ci, -1);
              tk := tyClass;
              recName := REC_UCLASS_BASE + ci;
              ParseCastPostfixSuffix(node, tk, recName, -1, tk, recName, 0, Ord(tyUnknown), REC_NONE);
              Result := node;
              Exit;
            end;
            ErrorIdent := fieldName;
            ErrorRecover('class method not found');
            Result := PoisonValueNode(fieldName, tk, recName);
            Exit;
          end;
          EnforceMethVis(mmi, fieldName);
          mpi := UMthProc_[mmi];

          if UMthIsCtor[mmi] and (not pyInitCall) then
          begin
            { TClass.AnyCtor(args) as an expression (raise EListError.CreateFmt
              ... shape) — construct via the metaclass path: static classref,
              virtual-or-direct ctor dispatch, defaults filled. The
              'create'-named fast path elsewhere covers only that name. }
            node := AllocNode(AN_CLASSREF);
            ASTIVal[node] := ci;
            ASTTk[node] := Ord(tyPointer);
            node := BuildMetaclassNew(node, ci, mmi);
            tk := tyClass;
            recName := REC_UCLASS_BASE + ci;
            ParseCastPostfixSuffix(node, tk, recName, -1, tk, recName, 0, Ord(tyUnknown), REC_NONE);
            Result := node;
            Exit;
          end;

          if not UMthIsStatic[mmi] then
            Error('cannot call non-static method on class type directly');

          { Self (param 0) is the CLASS being named -- `TMyTest.Suite` passes TMyTest,
            which is precisely what makes the metaclass idiom work. Passed even with no
            argument list, since it is not optional.

            The argument list itself goes through GenMakeStaticMethodCall, the same builder
            the bare and instance-reached forms use -- so an `array of const` LITERAL
            argument (`TJSONData.DoError(msg, ['Nil', x])`, fpjson) is recognised here too.
            This block used to hand-roll its own arg loop, which parsed the '[' as a SET and
            died on "set item must be one character". }
          if (hostCi >= 0) and (UClsHelperTk[ci] = Ord(tyClass)) then
          begin
            { a CLASS helper's class method: Self is the metaclass of the class
              the call was SPELLED ON, which is what Delphi passes and what the
              body needs. hostCi, not ci — ci is the helper row, which has no
              VMT of its own. See the redirect above. }
            mselfArg := AllocNode(AN_CLASSREF);
            ASTIVal[mselfArg] := hostCi;
            ASTTk[mselfArg] := Ord(tyPointer);
          end
          else if UClsIsRecord[ci] then
          begin
            { a record/type HELPER's static reached through the TYPE name
              (TU32Helper.GetSignMask): no metaclass exists — Self is a
              by-value dummy the static body may not read. }
            mselfArg := AllocNode(AN_INT_LIT);
            ASTIVal[mselfArg] := 0;
            ASTTk[mselfArg] := Ord(ParamOwnKind(mpi, 0));   { Self: never an array }
          end
          else
          begin
            mselfArg := AllocNode(AN_CLASSREF);
            ASTIVal[mselfArg] := ci;
            ASTTk[mselfArg] := Ord(tyPointer);
          end;
          GenVirtSlot := UMthVirSlot[mmi];
          mcallNode := GenMakeStaticMethodCall(mpi, mselfArg);
          tk := Procs[mpi].RetType;
          recName := ProcRetRecId[mpi];
          if (tk <> tyClass) and (tk <> tyRecord) then recName := REC_NONE;

          { ...and then FALL THROUGH to the selector loop below rather than
            Exit-ing, because the result can carry a tail: `TFactory.GetObj.Bump;`
            as a STATEMENT. Exiting here left `.Bump` in the token stream, where
            ParseStatementAST's catch-all `while not (CurTok.Kind in [...]) do Next`
            ate it -- GetObj ran, Bump never did, exit 0. The three lines above
            already compute exactly what the loop needs (the RESULT's tk and
            recName, not the receiver's), so nothing else is required.
            Sibling of the expression-position arm in pasparser_expr.inc's
            ParseFactorCore; the two entries are why the bug survived one fix.
            bug-p-a-call-chained-onto-a-class-method-result-is-dropped }
          node := mcallNode;
        end
        else
        begin
          ReportUndefinedName(fieldName);
          Result := PoisonValueNode(fieldName, tk, recName);
          Exit;
        end;
      end;
    end;
  end
  else
  begin
    node := AllocNode(AN_IDENT);
    ASTIVal[node] := idx;
    ASTSOffset[node] := Tokens[prevTok].SOffset;
    ASTSLen[node] := Tokens[prevTok].SLen;
    tk := Syms[idx].TypeKind;
    recName := Syms[idx].RecName;
    ASTTk[node] := StrValTk(tk);   { frozen fixed/short string presents as a tyString value }
  end;
  end;

  { THE STOP DOT, honoured here as it already is in ParseClassRecordSelectors.
    AtStopDotTok names the one dot a bounded selector walk must leave in the
    stream -- see its declaration in defs.inc. Only the OTHER walker consulted
    it, so every caller that wanted a bounded walk carried two routes: hand-build
    the receiver and call ParseClassRecordSelectors when the root is a symbol,
    call ParseFactor when it is a class name. That is one fact encoded four
    times.

    Safe by construction: AtStopDotTok is -1 on every path but the three arms
    that set it (pasparser_expr.inc's `@a.b.Foo` and its class-type sibling, and
    pasparser_call.inc's TryParseParenlessMethodRef), each of which resets it
    immediately, so this test cannot change any other parse.

    The guard is on the DOT only, and deliberately so: this loop also walks
    `[` and `^`, which ParseClassRecordSelectors does not, and a stop dot never
    names either. The two walks are not the same job -- this one is a superset --
    which is why the flag is read rather than the loops merged.
    refactor-p-atstopdottok-is-honoured-by-one-of-the-two-selector-walkers }
  while (CurTok.Kind in [tkLBrack, tkDot, tkCaret]) and
        ((AtStopDotTok < 0) or (CurTok.Kind <> tkDot) or
         (TokPos - 1 <> AtStopDotTok)) do
  begin
    if CurTok.Kind = tkLBrack then
      if DelphiArrPtrSubscript(node, tk) or PasVariantSubscript(node, tk) then continue;
    if CurTok.Kind = tkCaret then
    begin
      Next;
      indexNode := AllocNode(AN_DEREF);
      ASTLeft[indexNode] := node;
      if tk = tyPointer then
      begin
        ResolveDerefShape(node, tk, recName, remDepth, ptrBaseTk, ptrBaseRec);
        ASTSOffset[indexNode] := remDepth;
        ASTSLen[indexNode] := ptrBaseTk;
        if ptrBaseRec > 0 then ASTIVal[indexNode] := ptrBaseRec;
      end
      else
        Error('dereferenced value is not a pointer');
      ASTTk[indexNode] := StrValTk(tk);
      node := indexNode;
      { a pointer to a procedural type: `p^(args)` }
      if (CurTok.Kind = tkLParen) and ((tk = tyPointer) or (tk = tyRecord)) then
      begin
        fldSigPi := PasNodeProcSig(indexNode);
        if fldSigPi >= 0 then
        begin
          node := BuildIndirectCallAST(indexNode, fldSigPi, tk = tyRecord);
          tk := Procs[fldSigPi].RetType;
          recName := ProcRetRecId[fldSigPi];
        end;
      end;
    end
    else if CurTok.Kind = tkLBrack then
    begin
      { Default indexed property: `obj[i]` → obj.<default>[i] getter/setter.
        tyRecord as well as tyClass -- see the note at the chained-suffix site. }
      if ((tk = tyClass) or (tk = tyRecord)) and (recName >= REC_UCLASS_BASE) then
      begin
        mci := recName - REC_UCLASS_BASE;
        pri := FindDefaultProp(mci);
        { an array of such a class is indexed first }
        if (pri >= 0) and (IsNodeArray(node) or NodeFixedRowInfo(node, i, w) or CallReturnsArray(node)) then pri := -1;
        if pri >= 0 then
        begin
          { peek past the [...] group for a trailing := (assignment context) }
          isAssign := False;
          i := TokPos - 1; w := 0;   { TokPos-1 = the '[' }
          while i < TokCount do
          begin
            if Tokens[i].Kind = tkLBrack then Inc(w)
            else if Tokens[i].Kind = tkRBrack then
            begin Dec(w); if w = 0 then begin Inc(i); Break; end; end;
            Inc(i);
          end;
          if (i < TokCount) and (Tokens[i].Kind = tkAssign) then isAssign := True;
          { `d[k] += v` — an AUGMENTED assignment to a subscript. Python's most
            common counting idiom, and it reported "assignment target is not an
            lvalue" because the subscript lowered to a getter CALL and the
            augmented path then built an AN_ASSIGN over it. Desugared to
            `d[k] = d[k] OP v`; the index expression is evaluated twice, which is
            the same trade the `del d[k]` rewrite makes and is invisible for the
            pure index expressions the corpus uses.
            (feature-nilpy-augmented-subscript-assign) }
          augBin := tkEOF;
          augPow := False;

          ParsePropIndexArgs(margIdx, mlastArg);   { [a {, b}] (bracket consumed here) }

          if isAssign then
          begin
            if UPropWriteMLen[pri] <= 0 then Error('default property is read-only');
            methName := '';
            for i := 0 to UPropWriteMLen[pri] - 1 do AppendChar(methName, TokChars[UPropWriteMOff[pri] + i]);
            mmi := FindPropMeth(mci, pri, methName, True);
            if mmi < 0 then Error('setter method not found: ' + methName);
            mpi := UMthProc_[mmi];
            augRead := -1;
            if (augBin <> tkEOF) or augPow then
            begin
              { the read is built HERE, over a CLONE of the index arguments: the
                setter appends its value to margIdx's chain, and sharing that
                chain with the reader made the value an argument of the read —
                a cycle the compiler walked forever (it segfaulted). }
              augRead := PyMakeSubscriptRead(node, PyCloneArgChain(margIdx), mci, pri);
              Next;                                 { consume the `+=` token }
            end
            else Expect(tkAssign, ':=');
            ParseSetterValue(mpi);
            if augPow or (augBin <> tkEOF) then
              CurASTNode := PyAugValue(augRead, CurASTNode, augBin, augPow);
            { Setter args: index..., value; MakeAccessorCall places Self. }
            mcallNode := MakeAccessorCall(mci, mmi, mpi, node,
                           AccessorArgChain(margIdx, mlastArg, CurASTNode));
            node := mcallNode; Result := node; Exit;
          end
          else
          begin
            if UPropReadMLen[pri] <= 0 then Error('default property is write-only');
            methName := '';
            for i := 0 to UPropReadMLen[pri] - 1 do AppendChar(methName, TokChars[UPropReadMOff[pri] + i]);
            mmi := FindPropMeth(mci, pri, methName, False);
            if mmi < 0 then Error('getter method not found: ' + methName);
            mpi := UMthProc_[mmi];
            mcallNode := MakeAccessorCall(mci, mmi, mpi, node, margIdx);
            node := mcallNode;
            tk := IntToTypeKind(UPropTk[pri]); recName := UPropRec[pri];
            { an array: the property's own columns say its element
              bug-p-a-small-record-from-a-virtual-call-passed-by-value-is-an-address }
            if PasSourceNow and CallReturnsArray(node) then
            begin
              tk := Procs[mpi].RetType; recName := ProcRetRecId[mpi];
            end;
            ASTTk[node] := StrValTk(tk);
            continue;   { allow further postfix on the getter result }
          end;
        end
        else if (FindUMeth(mci, '__getitem__') >= 0) or
                (FindUMeth(mci, '__setitem__') >= 0) then
        begin
          { A user class with NO Pascal default property (pylib's own
            TPyList/TPyDict declare one; a plain user class never does) but
            defining Python's `__getitem__`/`__setitem__`. Without this,
            `obj[i]` fell all the way through to the generic AN_INDEX
            fallback below — raw array/pointer arithmetic on the instance,
            a silent WRONG value (`0` observed), not even a crash.
            Single-key subscript only (no `obj[a, b]` tuple key) -- the common
            shape; that one loudly errors below rather than guessing. The `+=`
            augmented form used to be refused here too and is now desugared;
            see the note on the aug scan below.
            bug-nilpy-dunder-protocols-ignored-fall-back-to-handle-arithmetic }
          isAssign := False;
          i := TokPos - 1; w := 0;   { TokPos-1 = the '[' }
          while i < TokCount do
          begin
            if Tokens[i].Kind = tkLBrack then Inc(w)
            else if Tokens[i].Kind = tkRBrack then
            begin Dec(w); if w = 0 then begin Inc(i); Break; end; end;
            Inc(i);
          end;
          { `c[k] += 1` on a class that subscripts through the DUNDERS. Kept
            IDENTICAL to the twin in pyparser.inc — this whole ~60-line block is
            a verbatim copy of it, and the copy is what this change had to touch
            twice. Which of the two a NilPy statement reaches depends on which
            lvalue parser its statement path entered, so fixing one and not the
            other is how a shape gets left behind; the duplication itself is
            filed as bug-n-the-dunder-subscript-arm-is-duplicated-verbatim-in-two-lvalue-parsers.
            Full rationale — why the refusal was right when it landed, and why
            the base and key must be evaluated ONCE — is on the twin.
            bug-n-an-augmented-subscript-on-a-dunder-class-is-refused }
          augBin := tkEOF;
          augPow := False;
          if (i < TokCount) and (Tokens[i].Kind = tkAssign) then isAssign := True
          else if i < TokCount then
          begin
            augBin := PyAugBinTok(Tokens[i].Kind);
            if augBin <> tkEOF then isAssign := True
            else if Tokens[i].Kind = tkPowEq then
            begin augPow := True; isAssign := True; end;
          end;
          Next;                       { consume '[' }
          PyParseBoolExpr;
          keyNode := CurASTNode;
          if CurTok.Kind = tkComma then
            Error('Nil Python: __getitem__/__setitem__ with a tuple key is not supported');
          Expect(tkRBrack, ']');
          if isAssign then
          begin
            augRead := -1;
            if (augBin <> tkEOF) or augPow then
            begin
              { an augmented store READS as well as writes, so it needs BOTH
                dunders; a run-time TypeError, not a compile error, so a
                try/except around it still compiles. Twin of the pyparser arm. }
              if FindUMeth(mci, '__getitem__') < 0 then
              begin
                Next;                 { the `+=` token }
                ParseExpr;
                node := PyNotSubscriptableNode(mci);
                if node < 0 then Error('Nil Python: pylib (not-subscriptable) not loaded');
                Result := node; Exit;
              end;
              node := PyEvalOnce(node);
              keyNode := PyEvalOnce(keyNode);
              augRead := PyCallMeth1(mci, '__getitem__', node, keyNode);
              Next;                   { consume the `+=` token }
            end
            else Expect(tkAssign, ':=');
            ParseExpr;
            if augPow or (augBin <> tkEOF) then
              CurASTNode := PyAugValue(augRead, CurASTNode, augBin, augPow);
            if FindUMeth(mci, '__setitem__') < 0 then
            begin
              { A genuine runtime error (a `try/except` around this must
                still compile and run its handler), not a compile-time
                Error() -- same reasoning as PyNotContainerError /
                PyNotCallableError above. The value is still parsed/
                evaluated first, matching Python's left-to-right order. }
              node := PyClassErrCallNode('PyNoSetitemError', mci);
              if node < 0 then Error('Nil Python: pylib (PyNoSetitemError) not loaded');
              Result := node; Exit;
            end;
            node := PyCallMeth2(mci, '__setitem__', node, keyNode, CurASTNode);
            Result := node; Exit;
          end
          else
          begin
            { …and the mirror of the missing-setter case: this arm is now
              entered for a class declaring only `__setitem__`, so a READ has
              no getter to call. Same run-time TypeError the neither-member arm
              above raises, rather than a compile error — `try: obj[k] /
              except TypeError:` must still compile.
              bug-nilpy-setitem-without-getitem-write-does-not-compile }
            if FindUMeth(mci, '__getitem__') < 0 then
            begin
              node := PyNotSubscriptableNode(mci);
              if node < 0 then Error('Nil Python: pylib (not-subscriptable) not loaded');
              tk := tyInt64; recName := REC_NONE;
              continue;
            end;
            node := PyCallMeth1(mci, '__getitem__', node, keyNode);
            tk := IntToTypeKind(ASTTk[node]); recName := ResolveNodeRec(node);
            continue;   { allow further postfix on the getter result }
          end;
        end
        else if (not PyExprMode) and (not IsNodeArray(node)) and (not NodeFixedRowInfo(node, frLen, frLo)) and
                not CallReturnsArray(node) then
          { A CLASS INSTANCE WITH NO DEFAULT PROPERTY IS NOT SUBSCRIPTABLE, and
            saying so is the whole point. Both arms above decline when the class
            has neither a default indexed property nor a Python dunder, and the
            fall-through builds a raw AN_INDEX over the INSTANCE POINTER --
            pointer arithmetic on an object, which answered 148897800 and
            -1189085176 in two runs of the same program. Silent, not a crash, and
            it has been that way since long before this ticket: the pinned
            compiler answers a different wrong number for the same source.

            The __getitem__ arm's own note already said this about the NilPy
            spelling -- "fell all the way through to the generic AN_INDEX
            fallback below -- raw array/pointer arithmetic on the instance, a
            silent WRONG value (0 observed), not even a crash" -- and closed it
            for classes that define a dunder. The Pascal side of the same
            fall-through was left open.

            IT IS CLOSED HERE BECAUSE THE default-CLAUSE SPLIT WOULD OTHERWISE
            HAVE WIDENED IT. A value clause used to set propIsDefault, so a class
            with `default 16` and no indexed property reached the arm above and
            was refused -- wrongly worded ("default property is write-only" where
            fpc says "No default property available"), but refused. With the flag
            correct, that same source falls here instead. Trading a badly worded
            refusal for a silent wrong number is strictly worse, and shipping
            the split without this would have done exactly that.
            IsNodeArray IS NOT A DEFENSIVE EXTRA -- it is half the condition.
            `FComponents: array of TComponent` carries tk=tyClass and the
            TComponent recName because tk/recName describe the ELEMENT, so an
            ordinary dynamic-array subscript arrives here indistinguishable from
            an instance subscript and the fall-through below is where it BELONGS.
            Without it lib/rtl/classes.pas:844 stopped compiling: the first
            version of this refusal was green on all three repros and on the
            quick tier, and the full suite is what said so.
            bug-p-a-property-default-value-clause-is-read-as-the-default-indexed-property-marker }
          Error('no default property available: '
                + GetSliceName(UClsNOff[mci], UClsNLen[mci])
                + ' has no default indexed property, so it cannot be subscripted');
      end;
      { An ARRAY-returning CALL indexed directly — `b.Arr[1]`, `b.ArrP(3)[0]`,
        `TBag.Create.Arr[0]`. A call's value is not an addressable base, so the
        raw AN_INDEX this arm would otherwise build indexes the HANDLE as though
        it were the slot holding it: `b.Arr[1]` printed 100663296 (0x06000000)
        and `TBag.Create.Arr[0]` printed 25769803781 (0x600000005 — elements 0
        and 1 read as one word), silently. The pinned compiler still REFUSED
        these with IR_UNSUPPORTED, so master had quietly traded a loud error for
        a wrong value at some point between.

        ApplyCallResultPtrSuffix is the one place that knows how to materialise
        a call result into a temp shaped like what it returns, and it already
        served the unqualified spelling `MakeArr[1]`. Handing the qualified ones
        to it is the "one materialisation point" this ticket asked for; it is
        also why the two spellings could drift apart in the first place.

        AN_CALL_IND USED TO BE EXCLUDED HERE, AND THE REASON GIVEN WAS FALSE:
        "its IVal is a signature, not a Procs[] index, so there is no return
        shape to read". A signature row IS a Procs[] index -- ParseProcTypeSignature
        returns a RegisterProc('$proctype') row -- which BuildIndirectCallAST's own
        note forty lines above this file's top already said in as many words. Two
        comments in one file, disagreeing, and this was the one a reader would act
        on. `r.fn()[1]` for a record field of type `function: TIntArr` answered
        `IR_UNSUPPORTED ... kind 53` where fpc 3.2.2 prints 6; the proc-VARIABLE
        spelling `f()[1]` was correct, because that one goes through
        BuildIndirectCallAST and reaches the suffix handoff.

        THE EXCLUSION WAS HARMLESS UNTIL AN HOUR AGO AND ONLY THEN BECAME A BUG.
        The ProcRet* array columns were never filled on a signature row, so the
        gate below (`ProcRetIsDynArray or ProcRetFixedArrBytes > 0`) was false for
        every AN_CALL_IND anyway and the wrong reason cost nothing. Filling those
        columns is what made the kind reachable -- so a comment that had been
        false since it was written started mattering the moment an unrelated hole
        was closed.

        ASTNodeIsCall rather than a hand-written list, for the third time in this
        commit: its own note says the test was copied five times and the copies
        drifted, and this arm is one of the copies.
        compat-pascal-index-a-function-call-result
        bug-p-a-procedural-type-cannot-return-an-array-or-another-procedural-type }
      if ASTNodeIsCall(node) and
         (Integer(ASTIVal[node]) >= 0) and (Integer(ASTIVal[node]) < ProcCount) and
         (ProcRetIsDynArray[ASTIVal[node]] or (ProcRetFixedArrBytes[ASTIVal[node]] > 0)) then
      begin
        ApplyCallResultPtrSuffix(node, Integer(ASTIVal[node]));
        node := CurASTNode;
        tk := LastExprTk;
        recName := ResolveNodeRec(node);
        if (tk <> tyClass) and (tk <> tyRecord) then recName := REC_NONE;
        continue;
      end;
      Next;
      alreadyResolved := False;
      indexNode := AllocNode(AN_INDEX);
      ASTLeft[indexNode] := node;
      ParseExpr;
      { N-D fixed array (variable or record field), both syntaxes folded into one
        flattened 1-D index: m[i0,i1,..]/r.m[..] (commas) and m[i0][i1]..
        (consecutive brackets). Handled here so no bogus intermediate m[i0] is
        built. NodeArrNDInfo fills NDInfo* (dims) for the base. }
      { `a[lo..hi]` -- a SLICE, not a subscript. Detected here because this is
        the one place that has already parsed the first subscript expression and
        can still see whether a `..` follows it; every other spelling of "an
        open-array argument" is decided far downstream in IRLowerCallArg, which
        by then has only a node kind to go on.

        The node is RETAGGED rather than freshly allocated: AN_INDEX and
        AN_SLICE hold the same Left, and the subscript already parsed is the
        slice's LOW bound, so there is nothing to rebuild. Same retag-not-
        rebuild argument as AN_SET_LIT -> AN_ARRAY_CTOR.

        NO ELEMENT-KIND RESOLUTION HERE ON PURPOSE. The lowering already knows
        how to get an element kind, size and base address out of a whole-array
        argument (StaticArraySourceInfo and its siblings); a slice differs from
        a whole array in exactly two numbers -- where it starts and how many --
        so resolving the element kind a second time in the parser would be a
        second answer to a question that already has one. ASTTk carries the
        base's element kind only where it is free (an AN_IDENT base), for
        overload matching. }
      if CurTok.Kind = tkDotDot then
      begin
        sliceLo := CurASTNode;
        Next;                       { '..' }
        ParseExpr;
        slicePair := AllocNode(AN_PAIR);
        ASTLeft[slicePair]  := sliceLo;
        ASTRight[slicePair] := CurASTNode;
        { LEFT IS THE FIRST ELEMENT'S LVALUE, NOT THE BASE -- the AN_INDEX just
          built IS `base[lo]`, so keep it and hang the slice off it.

          The first shape had Left = the base and let IRLowerAddress synthesize
          `base[lo]` on demand. That ALLOCATED AN AST NODE DURING LOWERING, and
          the `var` copy-OUT re-lowers this same node AFTER the call to find
          where to write back -- so the write-back's address came from a node
          minted at flush time. Measured 2026-09-06: `Touch(f[1..10])` wrote 'Z'
          into f correctly AND into an unrelated AnsiString `g` that merely held
          the same literal; the same program with the slice replaced by
          `f[1] := 'Z'` was correct. Building it ONCE, here, removes the
          allocation from the lowering entirely -- and the read and the write-back
          now share one node rather than two nodes that agreed by construction. }
        { The subscript the loop parsed was never stored -- the branches below
          assign ASTRight[indexNode] and this one bypasses them -- so `base[lo]`
          is only an lvalue once its LOW BOUND is actually in it. Without this
          the node lowered as an index with no offset:
          `invalid IR node reference in index offset`. }
        ASTRight[indexNode] := sliceLo;
        if NodeArrNDInfo(node) then BuildPartialNDRowIndex(indexNode, sliceLo);   { rows lo..hi }
        sliceNode := AllocNode(AN_SLICE);
        ASTLeft[sliceNode]  := indexNode;
        ASTRight[sliceNode] := slicePair;
        if (ASTKind[node] = AN_IDENT) and (ASTIVal[node] >= 0) and
           (ASTIVal[node] < SymCount) then
          ASTTk[sliceNode] := Ord(Syms[ASTIVal[node]].ElemType);
        Expect(tkRBrack, ']');
        node := sliceNode;
        tk := IntToTypeKind(ASTTk[sliceNode]);
        CurASTNode := node;
        LastExprTk := tk;
        continue;
      end;
      ndFlat := ParseNDSubscriptTail(indexNode, node, isND);
      if ndFlat >= 0 then
        ASTRight[indexNode] := ndFlat
      else if CurTok.Kind = tkComma then
      begin
        { Comma sugar m[i,j,..] == m[i][j].. for jagged / dynamic arrays: build
          the same nested AN_INDEX chain the bracket form does. (Fixed N-D arrays
          took the isND branch above; this is the dynamic / jagged path.) }
        ASTRight[indexNode] := CurASTNode;
        if IsNodeArray(node) then
        begin
          if ASTKind[node] = AN_IDENT then
          begin tk := Syms[ASTIVal[node]].ElemType; recName := Syms[ASTIVal[node]].ElemRecName; end
          else recName := ResolveNodeRec(node);
        end;
        ASTTk[indexNode] := StrValTk(tk);
        node := RowElemNode(indexNode, tk, recName);
        ndFlat := -1;
        while (ndFlat < 0) and Eat(tkComma) do
        begin
          ParseExpr;
          indexNode := AllocNode(AN_INDEX);
          ASTLeft[indexNode] := node;
          { d[i, j, k] where d[i] is a multi-dimensional row }
          ndFlat := ParseNDSubscriptTail(indexNode, node, isND);
          if ndFlat >= 0 then ASTRight[indexNode] := ndFlat
          else if isND then BuildPartialNDRowIndex(indexNode, CurASTNode)
          else ASTRight[indexNode] := CurASTNode;
          if IsNodeArray(node) then
          begin
            if ASTKind[node] = AN_IDENT then
            begin tk := Syms[ASTIVal[node]].ElemType; recName := Syms[ASTIVal[node]].ElemRecName; end
            else recName := ResolveNodeRec(node);
          end;
          ASTTk[indexNode] := StrValTk(tk);
          node := RowElemNode(indexNode, tk, recName);
        end;
        if ndFlat < 0 then Expect(tkRBrack, ']');
        alreadyResolved := True;
      end
      else if isND then
      begin
        { Partial: a single leading subscript on an N-D fixed array names a whole
          row (sub-array). Scale it to the row's first-element flat index so the
          element-stride AN_INDEX yields the row base address. }
        BuildPartialNDRowIndex(indexNode, CurASTNode);
        Expect(tkRBrack, ']');
      end
      else
      begin
        ASTRight[indexNode] := CurASTNode;
        Expect(tkRBrack, ']');
      end;
      if alreadyResolved then
        { type + node already set by the comma-sugar chain above }
      else if IsNodeArray(node) then
      begin
        if ASTKind[node] = AN_IDENT then
        begin
          tk := Syms[ASTIVal[node]].ElemType;
          recName := Syms[ASTIVal[node]].ElemRecName;
        end
        else if DerefPtrArrayElem(node, dpeTk, dpeRec, dpeCap) then
        begin
          { `p^[i]` -- the element kind, asked of the predicate that knows every
            spelling of p rather than read off the DEREF node's own tag. The tag
            is right when the caret arm could resolve the pointee (a variable, a
            field), and for `TP(raw)^` it holds what the CAST's scalar alias row
            says, which for a pointer-to-ARRAY alias is nothing: the element came
            out ordinal, so `TP(raw)^[i] := 'v'` stored an AnsiString handle into
            an untracked slot and reading it back SEGFAULTED, while the identical
            store through a field worked.
            bug-a-p-caret-index-is-only-correct-when-the-pointer-is-a-plain-identifier }
          tk := IntToTypeKind(dpeTk);
          recName := dpeRec;
        end
        else
          recName := ResolveNodeRec(node);
      end
      else if TypeIsFrozenString(tk) or (tk = tyAnsiString) then
      begin
        { THE one site that decides a string index's element kind. A UTF-16
          string's element is a CODE UNIT, so `w[i]` is a WideChar value and
          must say so HERE -- not at each of its consumers.

          Saying it here is what makes Write(w[i]), `s + w[i]`, a string
          ARGUMENT and a string assignment all correct at once: every one of
          them already routes a tyWideChar through WrapWideCharToUTF8, and none
          of them could see a node typed tyChar. Before this, only `Ord(w[i])`
          was right -- and it was right because ir.inc took the width off the
          ADDRESS node instead, which fixed the READ and left every other
          position printing the unit's low byte. Correct on all of ASCII,
          wrong on everything else, silently.

          A FROZEN string is always narrow, so it keeps tyChar unconditionally;
          only the managed kind carries a width.
          bug-p-a-wide-string-element-is-typed-tychar-so-only-the-ord-read-of-it-is-correct }
        if (tk = tyAnsiString) and (ASTStrElemTkOf(node) = Ord(tyWideChar)) then
          tk := tyWideChar
        else
          tk := tyChar;
      end
      else if (tk = tyPointer) and (ASTKind[node] = AN_IDENT) then
      begin
        { pointer indexing: p[i] yields the pointed-at element type }
        tk := Syms[ASTIVal[node]].PtrElemTk;
        recName := Syms[ASTIVal[node]].PtrElemRec;
      end
      else if (tk = tyPointer) and PasSourceNow and NodeFixedRowInfo(node, frLen, frLo) then
      begin
        { `v[1][0]`, v an array of rows of pointers: still a pointer
          bug-p-an-element-of-a-row-of-pointers-is-typed-as-what-it-points-at }
        recName := REC_NONE;
      end
      else if (tk = tyPointer) and (ASTKind[node] = AN_INDEX) and
              (not IsNodeArray(node)) and (NodeDynDepth(node) = 0) and
              (ASTKind[ASTLeft[node]] = AN_IDENT) and
              Syms[ASTIVal[ASTLeft[node]]].IsArray and
              (Syms[ASTIVal[ASTLeft[node]]].ElemType = tyPointer) and
              (SymPtrDepth[ASTIVal[ASTLeft[node]]] = 1) and
              (Syms[ASTIVal[ASTLeft[node]]].PtrElemTk <> tyUnknown) then
      begin
        { `P[k][i]` with P: array of PByte -- the element is a pointer, and
          indexing it yields what it points at, as `q[i]` does for a pointer
          variable. AllocArray records the elements' pointee on the array's
          symbol. Without this arm the element kind stayed tyPointer and
          ir.inc took the subscript as a second array dimension: `P[k][i] :=
          77` stored eight bytes at P[k+i].
          bug-p-indexing-an-array-of-pointers-element-indexes-the-array }
        tk := Syms[ASTIVal[ASTLeft[node]]].PtrElemTk;
        recName := Syms[ASTIVal[ASTLeft[node]]].PtrElemRec;
      end
      else if (tk = tyPointer) and FieldArrPtrElem(node, tk, recName) then
      begin
        { `r.G[k][i]`, the same array as a record or class field }
      end
      else if (tk = tyPointer) and PasSourceNow and
              (ASTKind[node] = AN_INDEX) and
              (not IsNodeArray(node)) and (NodeDynDepth(node) = 0) then
      begin
        { `q[k][i]`, q a pointer to pointers: what `q[k]^` is
          bug-p-an-indexed-pointer-to-pchar-has-no-characters }
        ResolveDerefShape(node, tk, recName, ixRem, ixBaseTk, ixBaseRec);
        if (tk <> tyRecord) and (tk <> tyClass) and (tk <> tyPointer) then recName := REC_NONE;
      end
      else if (tk = tyPointer) and (not isNilPy) and
              ((ASTKind[node] = AN_CALL) or (ASTKind[node] = AN_VIRTUAL_CALL) or
               (ASTKind[node] = AN_CLASS_VIRTUAL_CALL) or (ASTKind[node] = AN_INTF_CALL)) and
              (ASTIVal[node] >= 0) and (Procs[ASTIVal[node]].RetType = tyPointer) and
              (not ProcRetIsDynArray[ASTIVal[node]]) and (ProcRetFixedArrBytes[ASTIVal[node]] = 0) and
              (ProcRetPtrElemTk[ASTIVal[node]] <> Ord(tyUnknown)) then
      begin
        { `c.M[2]`, M a method that returns a typed pointer: it read an Integer
          bug-p-indexing-the-pointer-a-method-returns-reads-an-integer }
        tk := IntToTypeKind(ProcRetPtrElemTk[ASTIVal[node]]);
        recName := ProcRetPtrElemRec[ASTIVal[node]];
      end
      else if (tk = tyPointer) and (ASTKind[node] = AN_PTR_CAST) then
      begin
        aliasIdx := ASTIVal[node];
        tk := IntToTypeKind(AliasElemTk[aliasIdx]);
        recName := AliasElemRec[aliasIdx];
      end
      else if (tk = tyPointer) and (ASTKind[node] = AN_DEREF) then
      begin
        { `p^[i]` -- indexing the RESULT of a dereference. The caret branch above
          already parked that result's remaining depth in ASTSOffset and its
          ultimate base in ASTSLen/ASTIVal, so this arm reads the tag it wrote
          rather than re-deriving anything: one level left means the element IS
          the base type (`^PChar` -> `p^[i]` is a Char), two or more means the
          element is still a pointer.

          Without this arm `p^[i]` fell to the final else, which asks the BASE
          SYMBOL for its ElemType -- a pointer variable has none -- so the
          element came out tyUnknown and printed as an address. Both arms of the
          double case were broken identically, global and parameter alike, which
          is why the parameter-depth fix above did not move it. }
        if ASTSOffset[node] >= 2 then
        begin
          tk := tyPointer;
          recName := ASTIVal[node];
        end
        else if (ASTSOffset[node] = 1) and (ASTSLen[node] <> Ord(tyUnknown)) then
        begin
          tk := IntToTypeKind(ASTSLen[node]);
          recName := ASTIVal[node];
        end
        else
        begin
          tk := tyUnknown;
          recName := REC_NONE;
        end;
      end
      else if (tk = tyPointer) and (ASTKind[node] = AN_FIELD) then
      begin
        { pointer-typed field indexing FField[i]: element type/rec from the
          field's pointed-at metadata, so a trailing .field resolves correctly }
        baseNode := ASTLeft[node];
        baseRec := ResolveNodeRec(baseNode);
        fieldName := GetASTIdentName(node);
        fIdx := -1;
        if baseRec >= REC_UCLASS_BASE then
          fIdx := FindUField(baseRec - REC_UCLASS_BASE, fieldName);
        if fIdx >= 0 then
        begin
          tk := IntToTypeKind(UFldPtrElemTk[fIdx]);
          recName := UFldPtrElemRec[fIdx];
        end
        else
        begin
          tk := tyUnknown;
          recName := REC_NONE;
        end;
      end
      else if DerefPtrArrayInfo(node, dpaCount, dpaLo, dpaFlat) then
      begin
        { `p^[i]` where p points at a named FIXED ARRAY. The `^` arm already
          resolved tk/recName through PtrElemTk/PtrElemRec, which for this shape
          ARE the element's, so the subscript changes the ADDRESS and not the
          type — there is nothing to re-derive here.

          Falling through to the tail below instead asked the ROOT symbol for an
          ElemType, and a pointer variable has none: `p^[i]` came back with
          REC_NONE, so `p^[i].b` resolved every field at offset 0 and printed
          the FIRST field's value whatever you asked for. Silent, exit 0.
          bug-p-length-of-a-dereferenced-pointer-to-array-answers-zero

          IT STAYS HERE rather than moving to the head of the chain, and that is
          a measured call, not a preference. This arm also used to carry the
          pointee's LOW-BOUND normalisation, which made its POSITION matter: the
          day `IsNodeArray` learned this shape an earlier arm began winning and
          the subtraction stopped running, silently, in one row of one test.
          Moving the arm up fixes that and re-arms the same trap for whatever
          gets added above it next; the subtraction now runs after the whole
          chain instead (see below) and no longer cares who wins.

          With that gone, the head position buys nothing — ABLATED: forced to
          False, test_pointer_to_array_indexing,
          test_ptr_to_array_of_pointers_index and
          test_pointer_to_a_named_fixed_array all still pass, because
          `IsNodeArray`'s arm now answers this shape and its
          `recName := ResolveNodeRec(node)` covers the record-element case above.
          It buys real risk, though: at the head it SUPPRESSES that arm.
          frankA REPORTS that suppressing it broke `qrec^[1]^.x` with
          "dereferenced value is not a pointer" in his own attempt at this
          reorder — his measurement, not mine; what I measured is only that the
          head position is unnecessary here. That row passes either way in this
          tree, so the two are consistent and the cheaper position wins.
          bug-a-indexing-through-a-pointer-to-an-array-is-wrong-for-several-element-kinds }
      end
      else
      begin
        { A SCALAR cannot be indexed. `i[2]` over an Integer reached this
          fallback, took Syms[i].ElemType -- which for a scalar is its own type,
          not an element type -- and emitted an element load off the variable's
          own address. It compiled clean and read OUT OF BOUNDS: -2099249120 in
          the measured case, a segfault with a larger index. FPC says "Illegal
          qualifier".

          Guarded narrowly on purpose: only an ordinal or float BASE, and only
          when the base symbol is not an array.

          TWO exclusions, and the paragraph above was wrong without them — this
          arm is reachable for plenty of legal shapes, because it is the tail of
          a postfix CHAIN and not just a bare `v[i]`:

            - tk = tyPointer. TypeIsOrdinal answers TRUE for a pointer
              (symtab.inc lists 17 on purpose — a pointer has a simple ordinal
              value), and a dynamic array IS a tyPointer here.
            - the chain has already consumed something. `pa^[2]` (deref then
              index) and `g.m[i][j]` (field, index, index) arrive with `idx`
              still naming the ROOT symbol — `pa`, `g` — while `tk` has walked
              down to the element type, which is ordinary Integer/LongWord. So
              the base symbol's name in the message was not even the thing being
              indexed. `ASTKind[node] = AN_IDENT` is the test that this is the
              FIRST subscript applied directly to the variable, which is the
              only shape the diagnostic was ever measured against.

          Missing both cost four reds at once — test_nested_dynarray_field,
          test_ptr_deref_vararg, test_parallel_for_capture_aggr, and (through
          the sibling guard on Length) test_length_dynarray_call. The lesson is
          the one root-cause-over-microfix states: "everything indexable has
          already been claimed by an arm above" was reasoning, not measurement.
          bug-p-ten-constructs-fpc-rejects-are-accepted-and-silently-wrong,
          regression-test-core-test-nested-dynarray-field }
        if (idx >= 0) and (idx < SymCount) and (not Syms[idx].IsArray) and
           (tk <> tyPointer) and (ASTKind[node] = AN_IDENT) and
           (TypeIsOrdinal(tk) or TypeIsFloat(tk)) then
        begin
          ErrorIdent := Syms[idx].Name;
          ErrorRecover('this value cannot be indexed — only arrays, strings and '
                       + 'pointers can');
        end;
        if idx >= 0 then
        begin
          tk := Syms[idx].ElemType;
          recName := Syms[idx].ElemRecName;
        end
        else
        begin
          tk := tyUnknown;
          recName := REC_NONE;
        end;
      end;

      { The pointee's own LOW BOUND, for `p^[i]` over `^array[1..4]` — nothing
        downstream knows about it, so the subscript is normalised here, the one
        place that does.

        DELIBERATELY OUTSIDE THE CHAIN ABOVE, and this is the interesting part
        (frankA's design call, and he is right). It used to live inside the
        DerefPtrArrayInfo arm, which coupled it to chain POSITION: it ran only
        when that arm happened to be the one that won. The day `IsNodeArray`
        learned this shape (5d840acdd), an earlier arm started winning and the
        subtraction silently stopped running — `array[0..3]` was unaffected
        because its lo is 0, so exactly one row of one test moved and nothing
        else in the suite noticed.

        Moving that arm to the head of the chain fixes today's winner and leaves
        the same trap armed for the next arm anyone adds above it. Running it
        here does not care which arm typed the node, because TYPING AN ELEMENT
        and NORMALISING A SUBSCRIPT are different jobs that were never related
        by anything but adjacency.

        Two guards, both real. NOT when the ND path built the subscript:
        BuildFlatNDIndex already subtracts every dimension's low bound, dim 0
        included, so this would double-count it and index (i - 2*lo0) — correct
        only for the lo=0 case that hid it. NOT for the comma-sugar chain, which
        builds and types its own nodes and would get the subtraction applied to
        its last subscript alone; that shape is excluded rather than guessed at,
        exactly as it was before this moved.
        bug-a-indexing-through-a-pointer-to-an-array-is-wrong-for-several-element-kinds,
        regression-test-core-test-pointer-to-a-named-fixed-array }
      { The site that always had this, now asking the SHARED helper so the three
        minting sites cannot drift again. `alreadyResolved` is this loop's own
        extra condition and stays here: it means an earlier arm already built a
        normalised subscript. }
      if not alreadyResolved then
      ASTTk[indexNode] := StrValTk(tk);
      node := RowElemNode(indexNode, tk, recName);

      { Indirect call through a proc-typed array element: `arr[i](args)`. The
        element value is the proc pointer (tyPointer) or a {Code,Data} method
        pointer (tyRecord); AN_CALL_IND evaluates ASTRight (the index node) as the
        callee. Mirrors the record-field path below. The element signature is
        SymElemProcSig, captured at the array declaration. }
      fldSigPi := -1;
      if (CurTok.Kind = tkLParen) and ((tk = tyPointer) or (tk = tyRecord)) then
        fldSigPi := PasNodeProcSig(indexNode);
      if fldSigPi >= 0 then
      begin
        node := BuildIndirectCallAST(indexNode, fldSigPi, tk = tyRecord);
        tk := Procs[fldSigPi].RetType;
        recName := ProcRetRecId[fldSigPi];
      end;
    end
    else
    begin
      { `.member` directly on an ARRAY variable: arrays have no members in
        pxx (FPC's arr.Create constructor is only valid on the TYPE, and even
        that form is unsupported here). The old fall-through built a bogus
        field access that crashed at runtime (tarrconstr8). Element access
        `arr[i].field` takes the bracket branch above, strings take Length()
        style intrinsics — neither reaches this check. }
      { …unless a helper names this array's TYPE, in which case the member is
        the helper's and the dispatch above has already taken it. Reached only
        when it did not, so this stays the refusal for every array that has no
        helper -- the message was right for years and is right still, it was
        simply the only answer available. }
      if (ASTKind[node] = AN_IDENT) and (ASTIVal[node] >= 0) and
         Syms[ASTIVal[node]].IsArray and
         not ((SymArrAi[ASTIVal[node]] > 0) and
              (FindHelperForArrayType(SymArrAi[ASTIVal[node]] - 1) >= 0)) and
         not (Syms[ASTIVal[node]].TypeKind in [tyRecord, tyClass]) then
        Error('an array variable has no members (use SetLength / index it)');
      { …and the same refusal for every other memberless SCALAR, which the array
        check's own note assumed was already covered ("strings take Length()
        style intrinsics") and which nothing actually checked. The fall-through
        built a field access at offset 0 and READ THE VALUE'S OWN BYTES: on a
        string, `s.Length` for s='Hello' printed 1819043144 — the four bytes of
        'Hell' as an Int32 — and so did `s.NoSuchMember`, with no diagnostic
        either way. Ints, floats and booleans answered with themselves.

        Delphi's TStringHelper surface (`s.Length`, `s.ToUpper`, `s.Trim`,
        `s.Substring`) is exactly what modern Pascal writes, and FPC compiles it
        under {$modeswitch typehelpers}; we do not implement it yet. Refusing is
        the honest answer until we do, and the message says which it is so the
        reader is not left hunting a wrong number. Arrays and pointers already
        errored here — those are the shape this follows.

        NilPy is excluded: `s.upper()`, `n.bit_length()` and the dynamic-attribute
        fallback below are the ordinary Python spelling and resolve further down.
        tyRecord / tyClass / tyInterface / tyVariant / tyPointer / tyAuto /
        tyUnknown and the promotable-int family are all absent from the set on
        purpose — each has a real member path.

        Keyed on the RECEIVER SYMBOL's declared type, exactly like the array
        check above it, and NOT on the expression's `tk`. `tk` is wrong for a
        cast-then-deref receiver: `PPyVarRec(@v)^.Payload` (lib/rtl/atexit, ast,
        configparser) arrives here as a scalar with no record id, and a `tk`-keyed
        version of this check refused three working example programs. Requiring a
        plain declared variable keeps the refusal to the shape actually proved
        broken and leaves every computed receiver on its existing path.
        bug-p-a-member-on-a-scalar-silently-reads-the-values-own-bytes }
      if (not isNilPy) and (recName = REC_NONE) and
         (ASTKind[node] = AN_IDENT) and (ASTIVal[node] >= 0) and
         not Syms[ASTIVal[node]].IsArray and
         (Syms[ASTIVal[node]].TypeKind in
                [tyInteger, tyBoolean, tyChar, tyString, tyInt8, tyUInt8,
                 tyInt16, tyUInt16, tyInt32, tyUInt32, tyInt64, tyUInt64,
                 tyNativeInt, tyNativeUInt, tySingle, tyDouble, tyExtended,
                 tySet, tyAnsiString, tyShortString, tyFixedString]) then
      begin
        if Syms[ASTIVal[node]].TypeKind in
             [tyString, tyAnsiString, tyShortString, tyFixedString] then
          Error('a string has no members here: pxx does not implement Delphi''s ' +
                'string helpers (s.Length, s.ToUpper, s.Trim, s.Substring) — ' +
                'use the intrinsics Length(s), UpperCase(s), Trim(s), Copy(s, i, n)')
        else
          Error('a value of this type has no members (only records, classes, ' +
                'interfaces and variants do)');
      end;

      { The THIRD arm of the same hole, and the one the array note above
        ASSERTED was already covered: "Element access `arr[i].field` takes the
        bracket branch above". It does not. `arr[i]` arrives here as an AN_INDEX
        node with recName = REC_NONE, so neither guard above it fires, and the
        fall-through built a field access at offset 0 and read the ELEMENT's own
        bytes. Measured 2026-08-31: with `a: array[0..1] of AnsiString`,
        `a[0].NoSuchMember` COMPILED and printed a pointer as an integer, and so
        did `a[0].NoSuch.AndAnother`; `ai[0].NoSuch` over an array of Integer
        printed the element itself, the selector silently dropped. FPC rejects
        all of them.

        Two fixes in one guard, because the shape has two right answers and the
        wrong one was serving both: a type helper on the element is VALID and
        FPC compiles it (`a[0].Twice` = 'zz' under a `record helper for
        AnsiString`), so ask TypeHelperOnValue first — it materialises the
        element into a temp exactly as it does for a call result. Only when
        there is no helper method of that name is the member genuinely
        impossible, and then it must ERROR rather than answer.

        Keyed on AN_INDEX specifically, NOT on tk. The note on the scalar guard
        above records why: a cast-then-deref receiver (`PPyVarRec(@v)^.Payload`)
        also arrives as a scalar with REC_NONE and is CORRECT, so a tk-keyed
        refusal refused three working programs. A deref is AN_DEREF; this arm
        cannot see it. Same reason `arr[i]^.Field` over an array of pointer-to-
        record is untouched (test_arr_of_ptr_elemrec_b354).

        Third time this exact hole has been closed in a different routine —
        bug-p-a-member-on-a-scalar-silently-reads-the-values-own-bytes (the
        AN_IDENT arm, here) and
        bug-p-a-member-on-a-computed-value-silently-reads-the-values-own-bytes
        (ParseClassRecordSelectors, via RequireValueHasMembers). Each fix's own
        comment explained why the sibling was fine. Neither was.
        bug-p-a-member-on-an-array-element-silently-reads-the-elements-own-bytes }
      { the same question for a scalar FIELD or dereference, which has no refusal
        of its own to follow: `r.v.Bump(1)`, `p^.Twice` }
      { ...and for a method's result: `c.Name.Length` read the string's bytes
        bug-p-a-helper-on-a-methods-string-result-reads-its-bytes }
      if (not isNilPy) and
         (((recName = REC_NONE) and
           (ASTKind[node] in [AN_FIELD, AN_DEREF, AN_CALL, AN_VIRTUAL_CALL, AN_CLASS_VIRTUAL_CALL,
                              AN_INTF_CALL, AN_CALL_IND, AN_COMMA])) or
          { an array of records has its element's record }
          ((recName <> REC_NONE) and (ASTKind[node] in [AN_FIELD, AN_DEREF, AN_INDEX]) and
           (IsNodeArray(node) or (NodeDynDepth(node) > 0)))) then
      begin
        idxHelperNode := TypeHelperOnValue(node, tk);
        if idxHelperNode >= 0 then
        begin
          node := idxHelperNode;
          recName := REC_NONE;
          LastExprTk := tk;
          Continue;
        end;
      end;
      if (not isNilPy) and (recName = REC_NONE) and (ASTKind[node] = AN_INDEX) and
         (tk in [tyInteger, tyBoolean, tyChar, tyString, tyInt8, tyUInt8,
                 tyInt16, tyUInt16, tyInt32, tyUInt32, tyInt64, tyUInt64,
                 tyNativeInt, tyNativeUInt, tySingle, tyDouble, tyExtended,
                 tySet, tyAnsiString, tyShortString, tyFixedString]) then
      begin
        idxHelperNode := TypeHelperOnValue(node, tk);
        if idxHelperNode >= 0 then
        begin
          node := idxHelperNode;
          recName := REC_NONE;
          LastExprTk := tk;
          Continue;
        end;
        if tk in [tyString, tyAnsiString, tyShortString, tyFixedString] then
          Error('a string has no members here: pxx does not implement Delphi''s ' +
                'string helpers (s.Length, s.ToUpper, s.Trim, s.Substring) — ' +
                'use the intrinsics Length(s), UpperCase(s), Trim(s), Copy(s, i, n)')
        else
          Error('a value of this type has no members (only records, classes, ' +
                'interfaces and variants do)');
      end;
      Next;
      if CurTok.Kind in [tkEOF, tkSemicolon, tkAssign, tkRBrack, tkRParen] then Error('expected field name');
      prevTok := TokPos - 1;
      fieldName := '';
      for i := Tokens[prevTok].SOffset to Tokens[prevTok].SOffset + Tokens[prevTok].SLen - 1 do
        AppendChar(fieldName, TokChars[i]);
      { Default field-name source span = the parsed token; property-backed
        access overrides it below with the backing field's span. }
      propFOff := Tokens[prevTok].SOffset;
      propFLen := Tokens[prevTok].SLen;
      viaProp := False;

      { `inst.TNested(expr)` — the instance-qualified nested-type CAST. The
        SIBLING call: ParseClassRecordSelectors has the same one two thousand
        lines down, and both had to get it because either walker can be the one
        holding a `.name` on a class receiver. See TryNestedTypeCastOnReceiver
        for why the receiver is a scope and not a value, and why the rule is one
        function rather than an arm in each walker.
        bug-p-a-nested-type-can-be-declared-through-a-qualifier-but-not-cast-through-one }
      lvCastNode := TryNestedTypeCastOnReceiver(recName, fieldName, tk);
      if lvCastNode >= 0 then
      begin
        LastExprTk := tk;
        Result := lvCastNode;
        Exit;
      end;

      { A CLASS HELPER standing in front of the receiver's own members — see
        ClassHelperRecFor. Asked once, here, where the member name is known and
        before any of the lookups below run. }
      helperRec := recName;
      recName := ClassHelperRecFor(recName, fieldName);
      node := SeenAsAncestor(node, helperRec, recName);

      { `x.__class__.__name__`, ahead of the dynamic-attribute fallback below —
        which is what used to claim it and raise AttributeError at run time. }
      if PyIsClassNameChainAhead then
      begin
        node := PyMakeClassNameOf(node);
        tk := tyAnsiString; recName := REC_NONE;
        Result := node;
        Exit;
      end;
      { ...and the BARE `x.__class__`, the class object itself. Same position,
        same one builder — see PyMakeClassRefOf. }
      if PyIsBareClassRefAhead and (tk = tyClass) then
      begin
        node := PyMakeClassRefOf(node);
        tk := tyVariant; recName := REC_NONE;
        Result := node;
        Exit;
      end;
      { NilPy DYNAMIC attribute on a class instance: `vm._trans_ptr` where the
        class declares no such field/method/property. Python adds attributes at
        run time; route reads to pydynattr_get and writes to pydynattr_set (the
        instance pointer keys the store). Guarded to genuinely undeclared names,
        so nothing that resolves today changes. }
      { Python's dict VIEWS, mapped before the dynamic-attribute fallback below:
        pylib spells them keylist/vallist/itemlist (dodging the default `Items[]`
        property, Pascal being case-insensitive). Undeclared as written, so
        `d.values()` used to become a dynamic attribute read of a name no object
        has, and CALLING that None-valued attribute jumped to address 0
        (bug-nilpy-dict-values-method-missing). }
      if isNilPy and (tk = tyClass) and (recName >= REC_UCLASS_BASE) and
         (TokPos + 1 < TokCount) and (Tokens[TokPos].Kind = tkLParen) and
         (Tokens[TokPos + 1].Kind = tkRParen) then
      begin
        if CaseEqual(fieldName, 'values') and
           (FindUMeth(recName - REC_UCLASS_BASE, 'valview') >= 0) then
          fieldName := 'valview'
        else if CaseEqual(fieldName, 'keys') and
                (FindUMeth(recName - REC_UCLASS_BASE, 'keyview') >= 0) then
          fieldName := 'keyview'
        { `w.destroy()` — Python's spelling of a name Pascal reserves for the
          destructor, so the façade declares `destroy_` and the Python form maps
          onto it here. Same treatment as the dict views above. }
        else if CaseEqual(fieldName, 'destroy') and
                (FindUMeth(recName - REC_UCLASS_BASE, 'destroy_') >= 0) then
          fieldName := 'destroy_';
      end;
      { A Python method name Pascal RESERVES — the library convention is a
        trailing underscore (`set_`, `destroy_`), and `cfg.set(section, key,
        value)` (configparser's own spelling) must reach it. Any argument list,
        unlike the view methods above, so this guard is only "a call follows". }
      if isNilPy and (tk = tyClass) and (recName >= REC_UCLASS_BASE) and
         (TokPos < TokCount) and (Tokens[TokPos].Kind = tkLParen) then
      begin
        if (FindUMeth(recName - REC_UCLASS_BASE, fieldName) < 0) and
           (FindUProp(recName - REC_UCLASS_BASE, fieldName) < 0) and
           (FindUField(recName - REC_UCLASS_BASE, fieldName) < 0) and
           (FindUMeth(recName - REC_UCLASS_BASE, fieldName + '_') >= 0) then
          fieldName := fieldName + '_';
      end;
      { ...and the same for a pylib container method pylib declares under
        another name — `s.update(other)` on a set, which pylib spells
        setupdate. One table, shared with PyParseClassMethodCall's copy of this
        resolution (bug-nilpy-set-update-method-is-not-mapped). Guarded to
        names the class does NOT declare as written, so nothing that resolves
        today moves. }
      if isNilPy and (tk = tyClass) and (recName >= REC_UCLASS_BASE) and
         (TokPos < TokCount) and (Tokens[TokPos].Kind = tkLParen) then
        fieldName := PyMethNameFor(recName - REC_UCLASS_BASE, fieldName);
      { A class attribute written BOTH through its class name and through an
        instance: the one row where Python's model is visibly different from
        copy-at-construction, so it is spelled out. The instance's own override
        wins; absent one the read falls through to the shared slot; and a write
        CREATES the override rather than touching the slot every other instance
        reads. The `pydynattr` store is the same machinery an undeclared dynamic
        attribute uses — in Python `self.x = ...` and `obj.x = ...` really are
        the same operation, whether or not the class declares `x`. }
      if NilPyUserCode and (tk = tyClass) and (recName >= REC_UCLASS_BASE) and
         (FindUField(recName - REC_UCLASS_BASE, fieldName) < 0) and
         (FindUMeth(recName - REC_UCLASS_BASE, fieldName) < 0) and
         (PyClsAttrOvrSlot(recName - REC_UCLASS_BASE, fieldName) >= 0) then
      begin
        cvIdx := PyClsAttrOvrSlot(recName - REC_UCLASS_BASE, fieldName);
        Next;   { consume the field name }
        if CurTok.Kind = tkAssign then
        begin
          Next;
          ParseArgExpr;
          node := PyMakeDynAttrSet(node, fieldName, CurASTNode);
          tk := tyUnknown; Result := node; Exit;
        end;
        if PyAugBinTok(CurTok.Kind) <> tkEOF then
        begin
          fldSigPi := Ord(PyAugBinTok(CurTok.Kind));
          Next;
          ParseArgExpr;
          callIndNode := AllocNode(AN_BINOP);
          ASTIVal[callIndNode] := fldSigPi;
          ASTLeft[callIndNode] := PyClsAttrOvrGet(node, fieldName, cvIdx);
          ASTRight[callIndNode] := CurASTNode;
          ASTTk[callIndNode] := Ord(tyVariant);
          node := PyMakeDynAttrSet(node, fieldName, callIndNode);
          tk := tyUnknown; Result := node; Exit;
        end;
        node := PyClsAttrOvrGet(node, fieldName, cvIdx);
        tk := tyVariant; recName := REC_NONE;
        Continue;
      end;

      { NilPyUserCode, not isNilPy: `isNilPy` is true for the WHOLE compilation,
        including every PASCAL unit loaded into it (pylib and friends), so this
        Python-only fallback was hijacking ordinary Pascal member resolution
        inside those units. `o.ClassName` on a plain `TObject` local became a
        dynamic attribute fetch and died at run time with "'Dog' object has no
        attribute 'ClassName'", while the identical `TObject(p).ClassName` — a
        different SHAPE, same type — resolved to the RTTI call and worked
        (bug-classname-on-a-tobject-local-compiles-to-a-dynamic-attr-fetch).
        Same predicate that gates every other NilPy-only rule. }
      if NilPyUserCode and (tk = tyClass) and (recName >= REC_UCLASS_BASE) and
         (FindUField(recName - REC_UCLASS_BASE, fieldName) < 0) and
         (FindUMeth(recName - REC_UCLASS_BASE, fieldName) < 0) and
         (FindUProp(recName - REC_UCLASS_BASE, fieldName) < 0) and
         { a CLASS ATTRIBUTE lowered as a shared slot has no instance field on
           purpose — it is declared, not dynamic, and the class-variable branch
           further down resolves it. Without this the closed-world fallback
           claimed it first and every instance read raised AttributeError. }
         (FindClassVar(recName - REC_UCLASS_BASE, fieldName) < 0) then
      begin
        Next;   { consume the field name }
        if CurTok.Kind = tkAssign then
        begin
          Next;
          ParseArgExpr;
          node := PyMakeDynAttrSet(node, fieldName, CurASTNode);
          tk := tyUnknown; Result := node; Exit;
        end;
        { augmented assignment `vm._x += v` -> set(x, get(x) OP v). The base is
          re-read in the get; fine for the side-effect-free receivers here. }
        if PyAugBinTok(CurTok.Kind) <> tkEOF then
        begin
          fldSigPi := Ord(PyAugBinTok(CurTok.Kind));   { the binary op }
          Next;
          ParseArgExpr;
          callIndNode := AllocNode(AN_BINOP);
          ASTIVal[callIndNode] := fldSigPi;
          ASTLeft[callIndNode] := PyMakeDynAttrGet(node, fieldName);
          ASTRight[callIndNode] := CurASTNode;
          ASTTk[callIndNode] := Ord(tyVariant);
          node := PyMakeDynAttrSet(node, fieldName, callIndNode);
          tk := tyUnknown; Result := node; Exit;
        end;
        { A CALL of a name the class does not declare. Python would raise
          AttributeError; NilPy used to build a dynamic-attribute read, get None,
          and call it — a segfault before pyvar_callee_addr started checking, a
          runtime TypeError since, and either way no hint of which method. The
          class is a CLOSED world here, so the only way the name could be legal
          is a dynamic attribute holding a callable — which means some `.name =`
          exists somewhere in the module. If none does, say so at compile time
          (bug-nilpy-unknown-method-segfaults). }
        if (CurTok.Kind = tkLParen) and (not PyDynAttrEverAssigned(fieldName)) then
          Error('Nil Python: ' +
                PyRawName(UClsNOff[recName - REC_UCLASS_BASE],
                          UClsNLen[recName - REC_UCLASS_BASE])
                + ' has no method ' + fieldName);
        node := PyMakeDynAttrGet(node, fieldName);
        tk := tyVariant; recName := REC_NONE;
        Continue;
      end;

      { IMPLICIT DEREF: `p.field` where p is a pointer to a RECORD means `p^.field`
        (FPC/Delphi). Without this the AN_FIELD was built straight over the pointer,
        so the field resolved at an offset into the POINTER VALUE itself and read
        back garbage — silently, with no error. Only fires when the pointee is a
        record that really has this member, so nothing that resolves today changes:
        a metaclass (`class of T`) pointee is a CLASS, not a record, and keeps its
        own dispatch below. }
      if tk = tyPointer then
      begin
        autoDeref := AllocNode(AN_DEREF);
        ASTLeft[autoDeref] := node;
        peRec := AutoDerefRec(node, autoDeref);
        { The third member kind, exactly as in the shared walker's copy: without
          it `p.PA` was refused `"PA": a pointer has no members` on the ONE
          opener that had this rule, identical on pin v404. }
        if (peRec >= REC_UCLASS_BASE) and UClsIsRecord[peRec - REC_UCLASS_BASE] and
           ((FindUField(peRec - REC_UCLASS_BASE, fieldName) >= 0) or
            (FindUMeth(peRec - REC_UCLASS_BASE, fieldName) >= 0) or
            (FindUProp(peRec - REC_UCLASS_BASE, fieldName) >= 0)) then
        begin
          ASTTk[autoDeref] := Ord(tyRecord);
          if ResolveNodeRec(autoDeref) = REC_NONE then ASTIVal[autoDeref] := peRec;
          node := autoDeref;
          tk := tyRecord;
          recName := peRec;
        end;
      end;







      { Metaclass-dispatched construction `classRef.Create(args)`: the base is a
        metaclass value — either a `class of T` variable (AN_IDENT, a tyPointer
        whose element is a class) or an inline metaclass cast `TFooClass(expr)`
        (AN_PTR_CAST over a `class of` alias, e.g. the streamer's
        `TComponentClass(GetClass(name)).Create(owner)`). Build AN_METACLASS_NEW,
        which allocates the DYNAMIC class the ref points at and runs its virtual
        constructor — see the IR lowering. Distinct from the static `TFoo.Create`
        path, which resolves the class at compile time. }
      { All five spellings of a metaclass VALUE answer through one predicate —
        a `class of T` variable, an inline metaclass cast, an element of an
        array of them, a metaclass-typed field, and a function RESULT. The first
        four used to be four copies of the test right here, added one ticket at
        a time, which is why the fifth was missing for so long.
        bug-a-a-metaclass-returned-from-a-function-is-not-a-receiver }
      ci := NodeMetaclassCi(node);
      if ci >= 0 then
      begin
        { Constructors (any name -- UMthIsCtor, not the spelling), class methods,
          and the class-reference operations on a TYPED metaclass
          (`AClass.InheritsFrom(...)`, `AClass.ClassName` -- fpjson's
          SetJSONInstanceType does both) all live in ParseMetaclassMemberTail.
          A member of that name on the class still outranks an operation. }
        mcallNode := ParseMetaclassMemberTail(node, ci, tk, recName, mcFin);
        if mcallNode >= 0 then
        begin
          node := mcallNode;
          if mcFin then
          begin
            Result := node;
            Exit;
          end;
          Continue;   { allow trailing .field/[i] selectors on the value }
        end;
      end;

      { A class-reference OPERATION on ANY pointer-typed value: an array ELEMENT, a
        FIELD, a call result -- not just a bare identifier.

          MinJSONInstanceTypes[AType].ClassName      { fpjson }

        A class reference IS its RTTI blob pointer, and ClassName / ClassType /
        InheritsFrom need only that VALUE, not a compile-time class id -- so they can be
        answered for any pointer-typed expression. Nothing else on a pointer is spelled
        this way, which is what makes the test safe (the same reasoning as `is` against a
        class-reference value). Class-typed receivers with a concrete class id are handled
        further down, and take precedence via the mci path. }
      if (CurTok.Kind = tkIdent) and IsClassRefOpName(fieldName) and
         (tk = tyPointer) and (recName = REC_NONE) and
         (ASTKind[node] <> AN_IDENT) then
      begin
        Next;                          { consume the operation name }
        mcallNode := GenMakeClassRefOp(node, fieldName, tk);
        if mcallNode >= 0 then
        begin
          recName := REC_NONE;
          Result := ParseClassRefOpTail(mcallNode, tk);
          Exit;
        end;
      end;

      { Bare `object` reference (tyPointer whose element is tyClass with NO
        class id): member access cannot resolve — the reference carries no
        class. Require an explicit cast to a concrete class first
        (feature-object-reference-type). }
      if (ASTKind[node] = AN_IDENT) and (ASTIVal[node] >= 0) and
         (Syms[ASTIVal[node]].TypeKind = tyPointer) and
         (Syms[ASTIVal[node]].PtrElemTk = tyClass) and
         (Syms[ASTIVal[node]].PtrElemRec = REC_NONE) then
      begin
        { ...but the class-reference OPERATIONS are answerable on it: a TClass value
          IS the RTTI blob pointer. `GetN(C: TClass)` reads C.ClassName;
          `AClass.InheritsFrom(TTestCase)` walks C's parent chain. Both fpcunit. }
        if (CurTok.Kind = tkIdent) and IsClassRefOpName(fieldName) then
        begin
          Next;                     { consume the operation name }
          mcallNode := GenMakeClassRefOp(node, fieldName, tk);
          if mcallNode >= 0 then
          begin
            recName := REC_NONE;
            Result := ParseClassRefOpTail(mcallNode, tk);
            Exit;
          end;
        end;
        { `Self.Create`, `Self.Other(x)` in a class method: the bare name binds the
          same method, with the class this one was called on.
          bug-p-self-dot-method-in-a-class-method-is-refused }
        if (CurTok.Kind = tkIdent) and (CurProc >= 0) and (CurMethClass >= REC_UCLASS_BASE) and
           (Syms[ASTIVal[node]].Kind = skParam) and CaseEqual(Syms[ASTIVal[node]].Name, 'Self') and
           ((FindUMeth(CurMethClass - REC_UCLASS_BASE, fieldName) >= 0) or CaseEqual(fieldName, 'Create')) then
        begin
          ParseFactor;
          Result := CurASTNode;
          Exit;
        end;
        if PasSourceNow and (CurTok.Kind = tkIdent) and CaseEqual(fieldName, 'Create') then
        begin
          Next;
          if BareTClassCreate(node, fieldName, tk) then
          begin
            Result := node;
            Exit;
          end;
        end;
        Error('member access on a bare object reference; cast to a concrete class first');
      end;

      { Check if it is a property on a class }
      mci := -1; pri := -1;
      if recName >= REC_UCLASS_BASE then
      begin
        mci := recName - REC_UCLASS_BASE;
        { NilPy `d.items()` — Python's spelling collides with TPyDict's DEFAULT
          indexed property `Items[k]` (Pascal is case-insensitive), so the name
          resolved to the property and the following `(` was a parse error. A
          CALL is unambiguous: `d.items()` can only mean the method. Mapped onto
          `itemlist`, the same way keylist/vallist are named to stay clear of it. }
        if isNilPy and CaseEqual(fieldName, 'items') and
           (TokPos + 1 < TokCount) and (Tokens[TokPos].Kind = tkLParen) and
           (Tokens[TokPos + 1].Kind = tkRParen) and
           (FindUMeth(mci, 'itemview') >= 0) then
          fieldName := 'itemview';
        { `d.keys()` / `d.values()` as VALUES, same treatment: Python's spellings
          map onto keylist/vallist. Unmapped, they fell through to the dynamic
          method dispatch and produced a garbage receiver — `max(d.values())`
          segfaulted (bug-nilpy-dict-values-method-missing). }
        if isNilPy and (TokPos + 1 < TokCount) and
           (Tokens[TokPos].Kind = tkLParen) and (Tokens[TokPos + 1].Kind = tkRParen) then
        begin
          if CaseEqual(fieldName, 'keys') and (FindUMeth(mci, 'keyview') >= 0) then
            fieldName := 'keyview'
          else if CaseEqual(fieldName, 'values') and (FindUMeth(mci, 'valview') >= 0) then
            fieldName := 'valview';
        end;
        pri := FindUProp(mci, fieldName);
      end;

      if pri >= 0 then
      begin
        { CurTok is still the NAME on this path, so the group starts at TokPos. }
        isAssign := PropIsWritten(pri, TokPos);
        { AUGMENTED assignment through a method-backed property — `s.state += 1`.
          `isAssign` only ever tested for `:=`, so this fell into the READ arm
          below: the getter was called, its RESULT was handed to the assignment
          machinery as an lvalue, and the store went nowhere. Silently — the
          value simply never changed, on a STATICALLY typed receiver as much as a
          dynamic one, which is why it outlived the dropped-store bug it shares a
          concept with (bug-nilpy-property-setter-is-skipped-on-a-dynamically-
          typed-receiver: there the write vanished on the way IN, here on the way
          back OUT).

          Desugared the way Python defines it — `set(get() OP rhs)` — reusing
          this property's own accessors, so an override still dispatches through
          the VMT. The RECEIVER is evaluated twice (once per accessor); it is a
          variable, field or unboxed-cast read at every site that reaches here,
          so that is side-effect free — the same licence PyMakeTruthy and the
          dynamic-attribute augmented path already take, and the identical
          desugaring they use.

          Field-backed properties are untouched: they rewrite to their backing
          field above and the ordinary field lvalue handles `+=` correctly.
          Indexed properties keep the old path — the index expression would be
          evaluated twice too, and that is not always safe. }
        if (not isAssign) and (not UPropIsIndexed[pri]) and
           (UPropReadMLen[pri] > 0) and (UPropWriteMLen[pri] > 0) and
           (CurTok.Kind = tkIdent) and (TokPos < TokCount) and
           (PyAugBinTok(Tokens[TokPos].Kind) <> tkEOF) then
        begin
          methName := '';
          for i := 0 to UPropReadMLen[pri] - 1 do
            AppendChar(methName, TokChars[UPropReadMOff[pri] + i]);
          mmi := FindPropMeth(mci, pri, methName, False);
          if mmi < 0 then Error('getter method not found: ' + methName);
          mpi := UMthProc_[mmi];
          augRead := MakeAccessorCall(mci, mmi, mpi, node, -1);

          Next;                       { the property name }
          augBin := PyAugBinTok(CurTok.Kind);
          Next;                       { the augmented operator }
          ParseExpr;
          augNode := AllocNode(AN_BINOP);
          ASTIVal[augNode] := Ord(augBin);
          ASTLeft[augNode] := augRead;
          ASTRight[augNode] := CurASTNode;
          ASTTk[augNode] := Ord(Procs[mpi].RetType);

          methName := '';
          for i := 0 to UPropWriteMLen[pri] - 1 do
            AppendChar(methName, TokChars[UPropWriteMOff[pri] + i]);
          mmi := FindPropMeth(mci, pri, methName, True);
          if mmi < 0 then Error('setter method not found: ' + methName);
          mpi := UMthProc_[mmi];
          margSeq := AllocNode(AN_ARG);
          ASTLeft[margSeq] := augNode;
          mcallNode := MakeAccessorCall(mci, mmi, mpi, node, margSeq);

          node := mcallNode;
          Result := node; Exit;
        end;
        if isAssign then
        begin
          if UPropWriteFLen[pri] > 0 then
          begin
            fieldName := '';
            for i := 0 to UPropWriteFLen[pri] - 1 do
              AppendChar(fieldName, TokChars[UPropWriteFOff[pri] + i]);
            if ToPropOwner(mci, node, pri, fieldName) then recName := REC_UCLASS_BASE + mci;
            propFOff := UPropWriteFOff[pri];
            propFLen := UPropWriteFLen[pri];
            viaProp := True;
          end
          else if UPropWriteMLen[pri] > 0 then
          begin
            methName := '';
            for i := 0 to UPropWriteMLen[pri] - 1 do
              AppendChar(methName, TokChars[UPropWriteMOff[pri] + i]);
            mmi := FindPropMeth(mci, pri, methName, True);

            { class-var backing, reached through an INSTANCE qualifier: `a.V := 7`,
              `Self.V := 7`, and a record variable's `r.Val := 41` all land here.
              The qualifier is discarded on purpose -- a class var IS one shared
              global, so the receiver names the type, not the storage, and fpc
              3.2.2 agrees (measured: all three spellings print the same slot).
              `node` (the receiver expression) is dropped with it. }
            if mmi < 0 then
            begin
              cvIdx := FindClassVar(mci, methName);
              if cvIdx >= 0 then
              begin
                if CurTok.Kind = tkIdent then Next; { consume property name }
                Result := ParseLValueAST(cvIdx, TokPos - 1);
                Exit;
              end;
            end;

            if mmi < 0 then Error('setter method not found: ' + methName);
            mpi := UMthProc_[mmi];

            if CurTok.Kind = tkIdent then Next; { consume property name }
            margIdx := -1;
            if UPropIsIndexed[pri] then ParsePropIndexArgs(margIdx, mlastArg)
            else PropIndexConstArg(pri, margIdx, mlastArg);
            Expect(tkAssign, ':=');
            ParseSetterValue(mpi);

            { Setter args: [index...], value; MakeAccessorCall places Self. }
            mcallNode := MakeAccessorCall(mci, mmi, mpi, node,
                           AccessorArgChain(margIdx, mlastArg, CurASTNode));

            node := mcallNode;
            Result := node; Exit;
          end
          else
            Error('property is read-only');
        end
        else
        begin
          if UPropReadFLen[pri] > 0 then
          begin
            fieldName := '';
            for i := 0 to UPropReadFLen[pri] - 1 do
              AppendChar(fieldName, TokChars[UPropReadFOff[pri] + i]);
            if ToPropOwner(mci, node, pri, fieldName) then recName := REC_UCLASS_BASE + mci;
            propFOff := UPropReadFOff[pri];
            propFLen := UPropReadFLen[pri];
            viaProp := True;
          end
          else if UPropReadMLen[pri] > 0 then
          begin
            methName := '';
            for i := 0 to UPropReadMLen[pri] - 1 do
              AppendChar(methName, TokChars[UPropReadMOff[pri] + i]);
            mmi := FindPropMeth(mci, pri, methName, False);

            { class-var backing -- the read sibling of the instance-qualified
              setter arm above. }
            if mmi < 0 then
            begin
              cvIdx := FindClassVar(mci, methName);
              if cvIdx >= 0 then
              begin
                if CurTok.Kind = tkIdent then Next; { consume property name }
                Result := ParseLValueAST(cvIdx, TokPos - 1);
                Exit;
              end;
            end;

            if mmi < 0 then Error('getter method not found: ' + methName);
            mpi := UMthProc_[mmi];

            Next; { consume property name }
            margIdx := -1;
            if UPropIsIndexed[pri] then ParsePropIndexArgs(margIdx, mlastArg)
            else PropIndexConstArg(pri, margIdx, mlastArg);
            { Getter args: [index...]; MakeAccessorCall places Self. }
            mcallNode := MakeAccessorCall(mci, mmi, mpi, node, margIdx);

            node := mcallNode;
            tk := Procs[mpi].RetType;
            recName := ProcRetRecId[mpi];
            if (tk <> tyClass) and (tk <> tyRecord) then recName := REC_NONE;
            { trailing ^ on the getter result. A TYPED pointee is stamped by the
              shared StampDerefFromShape, as every other postfix walk's caret is:
              this loop tagged EVERY deref Int64 with no shape, so `c.L^[1]` over
              `property L: PIA read GetL` (PIA = ^array of Integer) indexed in
              8-byte steps and read element 2 -- 50 where FPC reads 30, on every
              target; a Word array read 0. TList's `list.List^[i]` is the same
              shape: right on 64-bit by the coincidence that a Pointer is 8
              bytes, wrong on i386/arm32/riscv32. The UNTYPED case keeps the old
              tag -- `T(FList.Items[i]^)` in fgl's enumerator: read as Int64, an
              outer ordinal cast narrows.
              bug-p-a-caret-on-a-property-getter-result-indexes-in-8-byte-steps }
            if CurTok.Kind = tkLBrack then
              if DelphiArrPtrSubscript(node, tk) then recName := REC_NONE;
            while CurTok.Kind = tkCaret do
            begin
              Next;
              mselfArg := AllocNode(AN_DEREF);
              ASTLeft[mselfArg] := node;
              if tk = tyPointer then StampDerefFromShape(mselfArg, node, tk, recName);
              if (node <> mselfArg) or (tk = tyUnknown) then   { not stamped, or no pointee known }
              begin
                ASTTk[mselfArg] := Ord(tyInt64);
                tk := tyInt64;
                recName := REC_NONE;
              end;
              node := mselfArg;
            end;

            { ...and then KEEP GOING. A getter's result is an ordinary value, so a selector
              may follow it: `Self.Items[I].Clone` (fpjson's TJSONArray.Clone). This path used
              to Exit here, leaving the `.Clone` unconsumed -- which the ASSIGNMENT path
              tolerated (the statement ended there anyway) but an argument list did not
              ("expected comma or close parenthesis"). That asymmetry is why it survived: the
              obvious way to write it, `x := obj.Items[i].Method`, happened to work. }
            if (CurTok.Kind = tkDot) or (CurTok.Kind = tkLBrack) then
              node := ParseClassRecordSelectors(node, recName, tk);

            Result := node; Exit;
          end
          else
            Error('property is write-only');
        end;
      end;

      { Check if this is a method call on a user class }
      mci := -1; mmi := -1; mpi := -1;
      if recName >= REC_UCLASS_BASE then
      begin
        mci := recName - REC_UCLASS_BASE;
        { overload-aware: pick the entry matching the call's arg count }
        mmi := FindUMethOverloadAhead(mci, fieldName, CountCallArgsAhead);
        { …and re-target by KEYWORD name too — arity alone still picks the
          first same-arity overload, which need not be the one declaring the
          name a `key=expr` argument uses (bug-nilpy-keyword-arg-vs-overload-set) }
        if isNilPy and (mmi >= 0) then
          mmi := PyPromoteOverloadByKwAt(mci, mmi, PyKwNamesTokPos, fieldName);
          { ...and the STAR twin: a star element re-targets onto the same-class
            `{$PYSTAR}` collector. Gated on the star, so a call without one is
            untouched. }
          mmi := PyPromoteOverloadByStarAt(mci, mmi, PyKwNamesTokPos, fieldName);
      end;

      { FPC's TObject.MethodAddress(name) / MethodName(addr): published-method RTTI,
        available with no `uses` because FPC declares them on TObject in System.
        fcl-fpcunit finds its tests with `Self.MethodAddress(FName)`. Rewritten to
        the __pxxMethodAddress / __pxxMethodName helpers in the builtin unit (pulled
        by the token pre-scan). Only when the class has NO method of that name, so a
        user's own MethodAddress still wins. }
      { obj.GetInterface(IID, Obj) — the GUID lookup, same builtin-shadowing rule }
      if (mmi < 0) and (mci >= 0) and (not UClsIsRecord[mci]) and
         (CurTok.Kind = tkIdent) and
         (Tokens[TokPos].Kind = tkLParen) and
         CaseEqual(fieldName, 'GetInterface') and
         (FindProc('__pxxGetInterface') >= 0) then
      begin
        Next;                        { consume 'GetInterface' }
        mcallNode := GenMakeGetInterfaceCall(node);
        if mcallNode >= 0 then
        begin
          tk := tyBoolean;
          recName := REC_NONE;
          Result := mcallNode;
          Exit;
        end;
      end;

      { obj.ClassName / obj.ClassType / obj.InheritsFrom(C) -- FPC has them on TObject
        in System. An instance reaches its blob through __pxxRttiOf. Only when the
        class has no member of that name, so a user's own still wins.

        A RECORD receiver is excluded, and a real FIELD of that name outranks the
        operation — the same two tests the sibling sites (the chained-value arm
        below, and the implicit-Self arm in pasparser_expr.inc) already make. This
        arm asked neither, which was invisible while the names were ClassName /
        ClassType / InheritsFrom / ClassParent — nobody calls a record field that.
        `InstanceSize` joined the set and IS a field of typinfo's TClassRTTI, so
        `cls^.InstanceSize` stopped being a field read at offset 16 and became
        __pxxRttiOf(cls^) — reading the record's first word as an object's class
        pointer. Every RTTI program segfaulted.
        bug-a-a-classref-operation-name-hijacks-a-record-field }
      if (mmi < 0) and (mci >= 0) and (CurTok.Kind = tkIdent) and
         IsClassRefOpName(fieldName) and
         (not UClsIsRecord[mci]) and (FindUField(mci, fieldName) < 0) then
      begin
        mblobNode := GenMakeRttiOfCall(node);
        if mblobNode >= 0 then
        begin
          Next;                      { consume the operation name }
          mcallNode := GenMakeClassRefOp(mblobNode, fieldName, tk);
          if mcallNode >= 0 then
          begin
            recName := REC_NONE;
            Result := ParseClassRefOpTail(mcallNode, tk);
            Exit;
          end;
        end;
      end;

      { …and the same record exclusion as the two arms above: these are TObject
        operations, and a RECORD has none of them. Both require a following `(`,
        so no field READ could reach them — but a proc-typed field called as
        `r.MethodAddress(x)` would, for the same reason
        `cls^.InstanceSize` did (bug-a-a-classref-operation-name-hijacks-a-record-field). }
      if (mmi < 0) and (mci >= 0) and (not UClsIsRecord[mci]) and
         (CurTok.Kind = tkIdent) and
         (Tokens[TokPos].Kind = tkLParen) and
         (CaseEqual(fieldName, 'MethodAddress') or CaseEqual(fieldName, 'MethodName')) then
      begin
        if CaseEqual(fieldName, 'MethodAddress') then
          ci := FindProc('__pxxMethodAddress')
        else
          ci := FindProc('__pxxMethodName');
        if ci >= 0 then
        begin
          Next;                  { consume the method name }
          Expect(tkLParen, '(');
          mcallNode := AllocNode(AN_CALL);
          ASTIVal[mcallNode] := ci;
          ASTTk[mcallNode] := Ord(Procs[ci].RetType);

          { arg 0 = the instance }
          margSeq := AllocNode(AN_ARG);
          ASTLeft[margSeq] := node;
          ASTLeft[mcallNode] := margSeq;

          { arg 1 = the name (or the code address) }
          ParseExpr;
          mlastArg := AllocNode(AN_ARG);
          ASTLeft[mlastArg] := CurASTNode;
          ASTRight[margSeq] := mlastArg;

          Expect(tkRParen, ')');
          tk := Procs[ci].RetType;
          recName := REC_NONE;
          Result := mcallNode;
          Exit;
        end;
      end;

      if mmi >= 0 then
      begin
        EnforceMethVis(mmi, fieldName);
        mpi := UMthProc_[mmi];
        Next; { consume method name }
        { NilPy: `obj.method` with NO following call is a BOUND-METHOD VALUE, not
          a paren-less call (Python has no paren-less calls). Capture {code, self}
          as a callable variant. uforth's exec env = {"push": self.push, ...} needs
          this to STORE without dropping self and segfaulting.
          (feature-nilpy-bound-method-value.) Virtual methods bind now off the
          receiver's VMT is a later refinement; uforth's push/pop are direct. }
        { The gate is "NilPy USER code", which is the main program OR a `.py`
          MODULE — not `CurrentUnitIdx < 0`, which means the main program only.
          A class defined in an imported `.py` therefore fell through to the
          call path and `self.canvas.yview` SEGFAULTED, while the identical
          class written in the main file worked; a method CALL on the same
          field was fine, so the field's class identity was never the problem
          (bug-nilpy-settings-editor-segfaults-on-bound-method-field).
          NilPyUserCode (symtab.inc) is that predicate — the whole NilPy-only
          rule set now shares it. }
        if NilPyUserCode and
           (CurTok.Kind <> tkLParen) and
           (mci >= 0) and not UClsIsInterface[mci] then
        begin
          node := PyMakeBoundMethod(mpi, node);
          tk := tyVariant; recName := REC_NONE;
          ASTTk[node] := Ord(tyVariant);
          Result := node;
          Exit;
        end;
        if (mci >= 0) and UClsIsInterface[mci] then
        begin
          { CORBA interface call `iface.M(args)`: dispatch through the IMT slot.
            Self IS the interface value -- one word, the instance pointer -- and
            the IMT is recovered from its RTTI at call time. }
          mcallNode := AllocNode(AN_INTF_CALL);
          ASTRight[mcallNode] := node;                 { the interface value }
          ASTIVal[mcallNode] := mpi;                   { signature proc (marshalling) }
          ASTSOffset[mcallNode] := UMthVirSlot[mmi];   { IMT slot }
          ASTTk[mcallNode] := Ord(Procs[mpi].RetType);
          mlastArg := -1;
          if CurTok.Kind = tkLParen then
          begin
            Next;
            mai := 1; { param 0 = Self (the interface value itself: the instance) }
            { `obj.F()` -- fill the defaults or refuse the missing arguments; the
              helper carries the reasoning and the two bugs behind it. A plain
              NAME receiver is what reaches this route; a literal or constructor
              receiver goes through PyParseClassMethodCall, which asks the same
              question itself. }
            if CurTok.Kind = tkRParen then
              ApplyEmptyCallParens(mpi, fieldName, mcallNode, mlastArg, mai, 1);
            { `d.update(a=1)` / `d.update(**e)` on a plain NAME receiver — the
              route this shape actually takes. Same builder as the other loops
              (four of them ask it now; that they are four is the shape
              devdocs/dev/normalise-dont-special-case.md warns about, and asking
              ONE function is how it is kept honest). }
            if PyKwDictArgsHere(mpi) then
            begin
              margSeq := AllocNode(AN_ARG);
              ASTLeft[margSeq] := PyBuildKeywordDictHere;
              ASTIVal[margSeq] := 0;
              ASTRight[mlastArg] := margSeq; mlastArg := margSeq;
              mai := Procs[mpi].ParamCount;
            end;
            { `obj.m(*xs)` — a call-site UNPACK (the callee declares ordinary
              parameters; the star is on the CALL). A star is not an expression, so
              the arity loop below cannot parse it: hand the whole argument list to
              the NilPy path, which expands the list across the remaining slots. }
            if isNilPy and (mai <= Procs[mpi].ParamCount-1) and PyArgListHasStarElem then
              PyStarUnpackMethodArgs(mpi, mcallNode, mlastArg, mai);
            while mai <= Procs[mpi].ParamCount-1 do
            begin
              { the bracket door, as in every other call loop }
              mBrkArg := TryParseBracketArgForSlot(mpi, mai);
              if mBrkArg >= 0 then mexprNode := mBrkArg
              else if Procs[mpi].Params[mai].IsRef or Procs[mpi].Params[mai].IsArray then
              begin
                if ByRefArgStartsExpression(ParamBindsAnExpression(mpi, mai)) then
                begin
                  { non-ident by-ref/array arg (@obj.Method to a method-pointer
                    param, [..] literals, casts): parse as an expression }
                  ParseArgExpr; mexprNode := CurASTNode;
                end
                else
                begin
                  { a bare def NAME passed as a value — Python's function object }
                  mexprNode := PyMakeFuncValue;
                  if mexprNode < 0 then
                  begin
                    margIdx := NamedSym(CurTok.SVal); Next;
                    mexprNode := ParseLValueAST(margIdx, TokPos - 2);
                  end;
                end;
              end
              else begin ParseArgExpr; mexprNode := CurASTNode; end;
              mexprNode := ImplicitOpArgNode(mpi, mai, mexprNode);
              CoerceCharLitArg(mpi, mai, mexprNode);   { `o.M('-')` to a PChar param — see pasparser_name.inc }
              margSeq := AllocNode(AN_ARG); ASTLeft[margSeq] := mexprNode;
              if mlastArg = -1 then ASTLeft[mcallNode] := margSeq
              else ASTRight[mlastArg] := margSeq;
              mlastArg := margSeq;
              if (mai < Procs[mpi].ParamCount-1) and CanFillDefaultsFrom(mpi, mai+1) then
              begin
                FillDefaultArgs(mpi, mai+1, mcallNode, mlastArg);
                mai := Procs[mpi].ParamCount-1;
              end
              else if mai < Procs[mpi].ParamCount-1 then Expect(tkComma, ',')
              else if isNilPy and (CurTok.Kind = tkComma) then Next;  { Python trailing comma }
              Inc(mai);
            end;
            ExpectCallRParen(mpi, mlastArg);
          end
          else
          begin
            { NO PARENS AT ALL -- `i.M;` where every parameter has a default.
              CheckMethodCallArity ACCEPTS that (it exits quietly when
              parameter 1 carries a default), and nothing then filled the
              arguments, so the call node went out with none and the callee read
              its parameter off whatever was in the register: compiled clean,
              segfaulted at run time, with `i.M(3)` on the same reference in the
              same file printing 3 and fpc printing the default for both.

              THE ARITY CHECK AND THE DEFAULT FILL ARE ONE DECISION AND THIS ARM
              HAD ONLY HALF OF IT. Accepting a short call BECAUSE the missing
              parameters have defaults, and then not supplying them, is not a
              partial implementation -- it is a guard whose whole justification
              is the thing it does not do. The class-method arm
              (pasparser_call.inc, `else if CanFillDefaultsFrom`) has both
              halves and always did.

              Measured 2026-09-06 across eight receiver shapes -- free routine,
              instance method, class method, metaclass, record method, selector
              chain, implicit Self, and this one -- with fpc 3.2.2 answering the
              default for all eight and pxx answering it for seven.
              bug-p-an-interface-dispatched-call-that-omits-a-defaulted-argument-segfaults }
            if ParamsDefaultedFrom(mpi, 1) then
              FillDefaultArgs(mpi, 1, mcallNode, mlastArg)
            else
              CheckMethodCallArity(mpi);
          end;
          { Continue the selector loop rather than exiting, so a trailing
            `.field` / `.M2(...)` / `[i]` on the RESULT is parsed -- the same
            call the class-method and instance-method arms below make. Exiting
            here did not fail loudly: the trailing selector was DROPPED and the
            expression evaluated to the intermediate result, so a metaclass-
            returning `g.IGet.Lookup(21)` silently yielded the metaclass
            pointer instead of calling Lookup.
            bug-a-nodemetaclassci-does-not-know-a-virtual-class-method-call }
          node := mcallNode;
          tk := Procs[mpi].RetType;
          recName := ProcRetRecId[mpi];
          if (tk <> tyClass) and (tk <> tyRecord) then recName := REC_NONE;
          Continue;
        end;
        if UMthIsStatic[mmi] then
        begin
          { A CLASS method reached through an INSTANCE: `obj.ClassMethod(...)`. FPC
            allows it, and Self is the instance's RUNTIME class -- not the static type
            of the variable -- so it comes from __pxxRttiOf(obj), not a fixed
            AN_CLASSREF.

            A RECORD HAS NO RUNTIME CLASS AND NO HEADER WORD TO READ ONE OUT OF,
            and `class function ... static` on a record is reached through an
            instance just as often as through the type name (terecs3.pp's
            `F.Test1(4)`). __pxxRttiOf then took the record's own first bytes as
            an object and the call SEGFAULTED, while the identical `TR.T1(4)` on
            the line above printed the right answer -- no diagnostic between the
            two spellings. ParseRecordMethodDecl types param 0 of a record's
            class method as the RECORD (by reference for a plain record, by
            value for a type helper), never as a metaclass, so the receiver
            itself is the argument the callee is declared to take; passing it
            also keeps a side-effecting receiver evaluated, which a dummy would
            not. A CLASS helper is the one UClsIsRecord entry whose Self really
            is a metaclass (UClsHelperTk = tyClass), and it keeps the RTTI path.
            bug-p-a-records-static-class-method-segfaults-through-an-instance }
          if UClsIsRecord[mci] and (UClsHelperTk[mci] <> Ord(tyClass)) then
            mselfArg := node
          else
            mselfArg := GenMakeRttiOfCall(node);
          GenVirtSlot := UMthVirSlot[mmi];
          mcallNode := GenMakeStaticMethodCall(mpi, mselfArg);
          node := mcallNode;
          tk := Procs[mpi].RetType;
          { The RESULT's record, not the receiver's -- the instance-METHOD arm
            below sets this on the same three lines and this one did not, so the
            receiver's class survived into the next selector: `f.GetObjC.M`
            resolved M against f's class instead of the returned one. Where the
            two classes both had M that CALLED THE WRONG METHOD on the wrong
            object silently (fpc: "identifier idents no member").
            bug-p-a-class-method-call-keeps-the-receivers-class }
          recName := ProcRetRecId[mpi];
          if (tk <> tyClass) and (tk <> tyRecord) then recName := REC_NONE;
          Continue;
        end
        else
        begin
          if mmi >= 0 then
          begin
            if UMthVirSlot[mmi] >= 0 then
            begin
              mcallNode := AllocNode(AN_VIRTUAL_CALL);
              ASTRight[mcallNode] := UMthVirSlot[mmi];
            end
            else
              mcallNode := AllocNode(AN_CALL);
          end
          else
            mcallNode := AllocNode(AN_CALL);
          ASTIVal[mcallNode] := mpi;
          ASTTk[mcallNode] := Ord(Procs[mpi].RetType);
          mselfArg := AllocNode(AN_ARG);
          ASTLeft[mselfArg] := node;
          ASTLeft[mcallNode] := mselfArg;
          mlastArg := mselfArg;
          ctorSelfN := node; ctorSelfRec := recName;   { before `node` becomes the call }
          if CurTok.Kind = tkLParen then
          begin
            Next;
            mai := 1;
            { `obj.F()` -- fill the defaults or refuse the missing arguments; the
              helper carries the reasoning and the two bugs behind it. A plain
              NAME receiver is what reaches this route; a literal or constructor
              receiver goes through PyParseClassMethodCall, which asks the same
              question itself. }
            if CurTok.Kind = tkRParen then
              ApplyEmptyCallParens(mpi, fieldName, mcallNode, mlastArg, mai, 1);
            { `d.update(**e)` — before the star branches below, because for
              `update` a `**` is not a kwargs pack to bind: its keys ARE the
              dict to merge. The plain-keyword form is caught in the loop, and
              both go through the one builder. }
            if PyKwDictArgsHere(mpi) then
            begin
              margSeq := AllocNode(AN_ARG);
              ASTLeft[margSeq] := PyBuildKeywordDictHere;
              ASTIVal[margSeq] := 0;
              ASTRight[mlastArg] := margSeq; mlastArg := margSeq;
              mai := Procs[mpi].ParamCount;    { the argument list is complete }
            end;
            { A method with `*args` / `**kwargs` has no fixed arity, so the
              arity-driven loop below cannot parse its call. Hand the whole
              argument list to the NilPy path, which packs the surplus. }
            if isNilPy and (mai <= Procs[mpi].ParamCount-1) and
               ((ProcPyStarIdx[mpi] >= 0) or (ProcPyKwIdx[mpi] >= 0)) then
              PyParseStarMethodArgs(mpi, mcallNode, mlastArg, mai);
            { `obj.m(*xs)` — a call-site UNPACK (the callee declares ordinary
              parameters; the star is on the CALL). A star is not an expression, so
              the arity loop below cannot parse it: hand the whole argument list to
              the NilPy path, which expands the list across the remaining slots. }
            if isNilPy and (mai <= Procs[mpi].ParamCount-1) and PyArgListHasStarElem then
              PyStarUnpackMethodArgs(mpi, mcallNode, mlastArg, mai);
            while mai <= Procs[mpi].ParamCount-1 do
            begin
              { `d.update(a=1)` / `d.update(**e)` — the method half of the
                keywords-are-KEYS case above; same builder, so the two forms
                cannot drift. }
              mexprNode := PyKwDictArgNode(mpi);
              if mexprNode >= 0 then
              begin
                margSeq := AllocNode(AN_ARG); ASTLeft[margSeq] := mexprNode;
                ASTIVal[margSeq] := 0;                { positional, not a keyword }
                ASTRight[mlastArg] := margSeq; mlastArg := margSeq;
                Break;
              end;
              { NilPy `key=expr` on the METHOD path. Params[0] is Self, so names
                resolve from 1 up; mslot is the parameter this argument actually
                fills, which drives the by-ref / open-array decisions below. }
              mkw := PyKwArgIndex(mpi, 1);
              if mkw > 0 then mslot := mkw - 1 else mslot := mai;
              { THE BRACKET DOOR, DELEGATED. `[...]` at an argument position is a SET to
                the grammar and an open-array / array-of-const LITERAL to the callee, and
                only the PARAMETER can say which. This arm used to ask that question by
                hand; TryParseBracketArgForSlot (pasparser_lval.inc) is the same two arms
                and is now the only place they are written.
                bug-p-the-bracket-argument-door-is-hand-written-at-every-call-path }
              mBrkArg := TryParseBracketArgForSlot(mpi, mslot);
              if mBrkArg >= 0 then
                mexprNode := mBrkArg
              else if Procs[mpi].Params[mslot].IsRef or Procs[mpi].Params[mslot].IsArray then
              begin
                if ByRefArgStartsExpression(ParamBindsAnExpression(mpi, mslot)) then
                begin
                  { non-ident by-ref/array arg (@obj.Method to a method-pointer
                    param, [..] literals, casts): parse as an expression }
                  ParseArgExpr; mexprNode := CurASTNode;
                end
                else
                begin
                  { a bare def NAME passed as a value — Python's function object }
                  mexprNode := PyMakeFuncValue;
                  if mexprNode < 0 then
                  begin
                    margIdx := NamedSym(CurTok.SVal); Next;
                    mexprNode := ParseLValueAST(margIdx, TokPos - 2);
                  end;
                end;
              end
              else
              begin
                ParseArgExpr; mexprNode := CurASTNode;
              end;
              SetLitCheckArg(mexprNode, mpi, mslot);
              mexprNode := ImplicitOpArgNode(mpi, mslot, mexprNode);
              CoerceCharLitArg(mpi, mslot, mexprNode);   { see pasparser_name.inc }
              margSeq := AllocNode(AN_ARG); ASTLeft[margSeq] := mexprNode;
              ASTIVal[margSeq] := mkw;
              ASTRight[mlastArg] := margSeq; mlastArg := margSeq;
              if mkw > 0 then
              begin
                { a keyword argument decouples arity from position: stop at `)`
                  and let PyBindKwArgs order the chain and fill the holes }
                if CurTok.Kind = tkRParen then Break;
                Expect(tkComma, ',');
                { a TRAILING comma after a keyword -- the multi-line call
                  `self.mk(\n a,\n extend=x,\n)` (uforth.py:1384). The count
                  below no longer ends the loop, so the `)` must. }
                if CurTok.Kind = tkRParen then Break;
                { counted only up to the last parameter: `s.init(m, baudrate=5,
                  phase=0)` has more arguments than parameters when one is a
                  duplicate, and stopping on the count left `phase` behind as
                  `expected ')'`. The `)` above ends the loop instead. }
                if mai < Procs[mpi].ParamCount-1 then Inc(mai);
                Continue;
              end;
              if (mai < Procs[mpi].ParamCount-1) and CanFillDefaultsFrom(mpi, mai+1) then
              begin
                FillDefaultArgs(mpi, mai+1, mcallNode, mlastArg);
                mai := Procs[mpi].ParamCount-1;
              end
              else if mai < Procs[mpi].ParamCount-1 then
              begin
                Expect(tkComma, ',');
                { Python's TRAILING comma before the closing paren — the shape a
                  multi-line call is written in:
                      w.bind(
                          "<Configure>",
                          lambda event: ...,
                      )
                  The loop would go round once more and demand another argument.
                  Stop here instead and let the omitted parameters take their
                  defaults, exactly as an argument list that simply ended. }
                if isNilPy and (CurTok.Kind = tkRParen) then
                begin
                  if CanFillDefaultsFrom(mpi, mai+1) then
                    FillDefaultArgs(mpi, mai+1, mcallNode, mlastArg);
                  Break;
                end;
              end
              else if isNilPy and (CurTok.Kind = tkComma) then Next;  { Python trailing comma }
              Inc(mai);
            end;
            ExpectCallRParen(mpi, mlastArg);
            mnArgs := 0;
            PyBindKwArgs(mpi, mselfArg, mlastArg, mnArgs);
            ASTLeft[mcallNode] := mselfArg;
          end
          else if ParamsDefaultedFrom(mpi, 1) then
            { NO parentheses at all on a method whose parameters are ALL
              defaulted: `d.Foo;` against `procedure Foo(a: Integer = 3);`.
              The empty-parens spelling `d.Foo()` two hundred lines up already
              fills them; this arm did not exist, so the call went out carrying
              only Self and the callee read an UNINITIALISED frame slot.

              Measured: on a VIRTUAL method that SEGFAULTS (`d.Foo;` where fpc
              prints n=3), and the non-virtual spelling of the same source is
              fine — which is exactly why it survived: the shape that crashes is
              the one whose sibling works.

              Found while fixing
              bug-p-inherited-ignores-the-parents-default-parameter-values, by
              varying the CALL SITE rather than the inherited call. Unrelated to
              `inherited`, unrelated to override, and older than both.

              NOT CanFillDefaultsFrom, deliberately: that helper answers
              `(CurTok.Kind = tkRParen) and <param has a default>`, so it is
              really "the argument list ENDS HERE and the rest can default".
              With no parentheses at all CurTok is `;`, and it answers False for
              a method whose parameters plainly do have defaults. Two questions
              wearing one name; this arm needs only the second half -- which is
              now SPELLED as ParamsDefaultedFrom rather than written out here,
              because three other arms had the same hole and would have copied
              this line rather than found this reasoning
              (bug-p-an-interface-dispatched-call-that-omits-a-defaulted-argument-segfaults).
              bug-p-a-parenless-call-to-an-all-defaulted-virtual-method-segfaults }
            FillDefaultArgs(mpi, 1, mcallNode, mlastArg)
          else
            CheckMethodCallArity(mpi);
          { Continue the selector loop (not Exit) so trailing `.field` / `[i]` on
            the method result are parsed: obj.M(args).field, obj.M.field, chained
            obj.M1.M2. The result's record (ProcRetRecId) drives field
            resolution; IR lowering materializes a record result temp. }
          node := mcallNode;
          { A CONSTRUCTOR reached through an already-constructed INSTANCE
            (`R.Create(...)`, `C.Create(...)`): FPC re-runs the ctor on that
            instance and the expression's VALUE is the instance. A ctor's proc
            carries NO return type -- ParseRecordMethodDecl sets `isFunc :=
            False` for `isCtor` -- so `Procs[mpi].RetType` below is tyInteger,
            and reading it raw is what typed the whole expression Integer. The
            metaclass arm (~6080) and the type-name arm (~1735) both override
            this by hand; this one did not, and record and class were broken
            IDENTICALLY, which is what pointed here rather than at either type's
            own path.

            Measured 2026-09-07 against fpc 3.2.2, four spellings:
              `R.Create(false);`            correct even before this -- a
                                            statement never asks for the value
              `R2 := R.Create(false);`      printed 20 20 against fpc's 10 20.
                                            A SILENT WRONG VALUE.
              `Writeln(R.Create(false).X)`  IR_UNSUPPORTED (AST kind 8)
              `Show(R.Create(false))`       "no overload of Show matches ...
                                            argument types: (Integer)" -- a
                                            diagnostic naming the CALLEE for a
                                            defect in the ARGUMENT

            `(call, receiver)` as an AN_COMMA, and the receiver is a FRESH
            AN_IDENT rather than `ctorSelfN` itself: the original is already
            hanging off mselfArg, and putting one node in the tree twice would
            evaluate the receiver twice. Restricted to an AN_IDENT receiver for
            the same reason -- that is the only shape a fresh copy reproduces
            exactly, and FPC accepts nothing but an lvalue here anyway. A
            non-AN_IDENT receiver keeps the old behaviour, which refuses rather
            than answering wrongly.
            bug-p-a-constructor-reached-through-an-instance-is-typed-integer-so-its-value-is-wrong }
          { ...EXCEPT an old-style OBJECT's constructor, whose value is its
            Boolean success, not the receiver: `ok := o.Init(4)` stored `o`.
            Registered as a Boolean function on a record-lowered type, which a
            Delphi record or class constructor never is.
            feature-p-legacy-value-object-types }
          if (mmi >= 0) and UMthIsCtor[mmi] and (ctorSelfN >= 0) and
             (ASTKind[ctorSelfN] = AN_IDENT) and
             not (Procs[mpi].IsFunc and (Procs[mpi].RetType = tyBoolean) and
                  (ctorSelfRec >= REC_UCLASS_BASE) and
                  UClsIsRecord[ctorSelfRec - REC_UCLASS_BASE]) then
          begin
            ctorValN := AllocNode(AN_IDENT);
            ASTIVal[ctorValN] := ASTIVal[ctorSelfN];
            ASTTk[ctorValN]   := ASTTk[ctorSelfN];
            node := AllocNode(AN_COMMA);
            ASTLeft[node]  := mcallNode;
            ASTRight[node] := ctorValN;
            ASTTk[node]    := ASTTk[ctorSelfN];
            tk       := TTypeKind(ASTTk[ctorSelfN]);
            recName  := ctorSelfRec;
            Continue;
          end;
          tk := Procs[mpi].RetType;
          recName := ProcRetRecId[mpi];
          Continue;
        end;
      end;
      { class variable accessed via an instance (obj.cnt): not an instance field —
        resolve to the shared backing global, so reads/writes hit the class var
        (FPC: a class var is reachable from instances too). }
      if (recName >= REC_UCLASS_BASE) and
         (FindUField(recName - REC_UCLASS_BASE, fieldName) < 0) then
      begin
        fldIdx := FindClassVar(recName - REC_UCLASS_BASE, fieldName);
        if fldIdx >= 0 then
        begin
          node := AllocNode(AN_IDENT);
          ASTIVal[node] := fldIdx;
          ASTTk[node] := Ord(Syms[fldIdx].TypeKind);
          tk := Syms[fldIdx].TypeKind;
          { AND ITS RECORD IDENTITY, because the loop CONTINUES and whatever
            comes next has to be looked up in SOMETHING. Cleared to REC_NONE,
            a class var of CLASS or RECORD type was correct on its own --
            `t := c.Inner` gave the right pointer, and `c.Inner.AnInstanceField`
            was right too, because a field read re-derives the record from the
            node further down. What could not re-derive it is the arm you are
            reading: it asks FindClassVar(recName - REC_UCLASS_BASE, ...)
            DIRECTLY, so with REC_NONE in hand a class var (or class const)
            selected off another class var fell past every arm to the
            no-namespace fallback and became a read at offset 0.
            MEASURED: `c.Inner.IV` printed 4265192 where fpc prints 22, the
            same constant for every member tried, which is the tell that no
            member was being read at all; `TC.Inner.IV` on the very same object
            was right. The instance spelling of a double case, again.
            THE TWO WORKING NEIGHBOURS ARE WHY IT SURVIVED: the shape only
            breaks when BOTH links are per-class, and the mixed chains on
            either side of it answer correctly.
            bug-p-a-chained-class-var-of-class-type-loses-its-record-identity }
          if (tk = tyClass) or (tk = tyRecord) then recName := ResolveNodeRec(node)
          else recName := REC_NONE;
          Next;   { consume field name }
          Continue;
        end;
        { ...and a class CONST through the same receiver, which is reachable from
          an instance for exactly the reason the class var above is: it is
          per-class, not per-instance. This arm was missing here and in
          ParseClassRecordSelectors, so `TC.K` compiled and `c.K` answered
          `"K": no such member` -- see ClassConstThroughReceiver. }
        ccInstNode := ClassConstThroughReceiver(recName - REC_UCLASS_BASE,
                                                fieldName, ccInstTk, ccInstSym);
        if ccInstNode >= 0 then
        begin
          node := ccInstNode;
          tk := ccInstTk;
          recName := REC_NONE;
          Next;   { consume field name }
          Continue;
        end;
        if ccInstSym >= 0 then
        begin
          { a TYPED class const is storage, so it enters as a symbol exactly the
            way the class var above does -- which is what keeps `c.TAG[1]`
            parsing its suffixes. }
          node := AllocNode(AN_IDENT);
          ASTIVal[node] := ccInstSym;
          ASTTk[node] := Ord(Syms[ccInstSym].TypeKind);
          tk := Syms[ccInstSym].TypeKind;
          { carries its record identity for the reason the class var above
            does -- a typed const of RECORD type is storage with members. }
          if (tk = tyClass) or (tk = tyRecord) then recName := ResolveNodeRec(node)
          else recName := REC_NONE;
          Next;   { consume field name }
          Continue;
        end;
      end;
      { An interface-typed value exposes ONLY the interface's (and ancestors'/
        IUnknown's) METHODS — never the implementing class's fields. A method or
        parameterless-method access already exited above (mmi>=0 / AN_INTF_CALL);
        reaching here with an interface base means the name is a field/backing
        field, which FPC rejects ("identifier idents no member"). Without this the
        fall-through built an AN_FIELD at the class field offset THROUGH the
        interface pointer and miscompiled to a SIGSEGV
        (bug-pascal-field-access-through-interface-var). }
      if (recName >= REC_UCLASS_BASE) and UClsIsInterface[recName - REC_UCLASS_BASE] then
        Error('interface has no member "' + fieldName + '" (an interface exposes only its methods)');
      { A pointer with NO pointee record has no member namespace to search: a plain
        `Pointer`, or a typed pointer to a non-record. The old fall-through built an
        AN_FIELD over it anyway, which lowered to "the pointer, at offset 0" — so
        `q.NoSuchThing` compiled and yielded the pointer itself, turning a typo into
        a silent no-op. A pointer TO a record has already been auto-dereffed above,
        and a metaclass has taken its own branch, so neither reaches here. }
      { ...AND THE SECOND CONJUNCT WAS DOING THE OPPOSITE OF WHAT ITS OWN
        COMMENT ARGUES. The note above is right that a pointer-to-record has
        already been auto-dereffed by the time this line runs -- which is
        exactly why `recName` cannot be the test: a HALF-dereferenced chain
        arrives here with the ULTIMATE base record in `recName` and a pointer
        still in hand. `ppp^.a` on a three-deep pointer therefore fell through
        and built AN_FIELD over the pointer, printing 4310376 where fpc 3.2.2
        says `Illegal qualifier`. Write NO caret and the same expression refuses
        cleanly, because there `recName` really is REC_NONE -- so the diagnostic
        existed, and one caret was enough to make it unreachable.

        Us accepting what fpc rejects would not be a defect; a plausible wrong
        NUMBER is, and the rule for a construct only a mistake produces is to
        leave the mistake visible. Every correct chain is a record by now, so
        anything still pointer-kinded at a `.` is short at least one `^`.
        bug-p-a-half-dereferenced-pointer-chain-answers-garbage-instead-of-refusing }
      if tk = tyPointer then
        Error('"' + fieldName + '": this value is still a POINTER here -- it needs another ^'
              + ' (a pointer has no members; the pointee type may also be unknown here)');

      { Property-backed access: FPC checks the PROPERTY's visibility, and the
        backing field is read on the declaring class's behalf — a private FField
        behind a public Count property must stay accessible (test_tfplist_b259). }
      { `<designator>.Free;` — see BuiltinFreeHere. Placed immediately before the
        member check that would otherwise reject it, because Free is not a
        member of anything. }
      if BuiltinFreeHere(node, recName, fieldName, TokPos) then
      begin
        Next;                        { consume 'Free' }
        Result := GenMakeFreeObjectExpr(node, recName - REC_UCLASS_BASE);
        Exit;
      end;
      if not viaProp then
      begin
        RequireRecMember(recName, fieldName);
        EnforceFieldVis(recName, fieldName);   { --strict-visibility member access control }
      end;
      fieldNode := AllocNode(AN_FIELD);
      ASTLeft[fieldNode] := node;
      ASTSOffset[fieldNode] := propFOff;
      ASTSLen[fieldNode] := propFLen;
      baseRecFld := recName;
      tk := RecFieldType(recName, fieldName);
      recName := RecFieldRecId(recName, fieldName);
      ASTTk[fieldNode] := Ord(tk);
      Next;
      node := fieldNode;

      { Indirect call through a procedural-type field: `rec.field(args)`. The
        field value is the proc pointer (tyPointer) or a {Code,Data} method
        pointer (tyRecord); AN_CALL_IND evaluates ASTRight (the field node) as
        the callee. Without this the statement parser sees a non-call lvalue and
        demands ':='. }
      fldSigPi := -1;
      if (baseRecFld >= REC_UCLASS_BASE) and (CurTok.Kind = tkLParen) and
         ((tk = tyPointer) or (tk = tyRecord)) then
      begin
        fIdx := FindUField(baseRecFld - REC_UCLASS_BASE, fieldName);
        if (fIdx >= 0) and (not UFldIsArray[fIdx]) then fldSigPi := UFldProcSig[fIdx];
      end;
      if fldSigPi >= 0 then
      begin
        isMethodPtr := (tk = tyRecord);
        Expect(tkLParen, '(');
        argsHead2 := -1; lastArg2 := -1;
        while CurTok.Kind <> tkRParen do
        begin
          ParseExpr;
          argSeq2 := AllocNode(AN_ARG);
          ASTLeft[argSeq2] := CurASTNode;
          if argsHead2 = -1 then argsHead2 := argSeq2
          else ASTRight[lastArg2] := argSeq2;
          lastArg2 := argSeq2;
          if CurTok.Kind = tkComma then Next
          else if CurTok.Kind <> tkRParen then Error('expected comma or close parenthesis');
        end;
        Expect(tkRParen, ')');
        callIndNode := AllocNode(AN_CALL_IND);
        ASTLeft[callIndNode]  := argsHead2;
        ASTRight[callIndNode] := fieldNode;
        ASTIVal[callIndNode]  := fldSigPi;
        ASTTk[callIndNode]    := Ord(Procs[fldSigPi].RetType);
        if isMethodPtr then ASTSLen[callIndNode] := 1 else ASTSLen[callIndNode] := 0;
        node := callIndNode;
        tk := Procs[fldSigPi].RetType;
        recName := ProcRetRecId[fldSigPi];
        { NilPy: a Callable field (Word.native) may hold a pyeval closure rather
          than a compiled function address (uforth's VARIABLE/CONSTANT words).
          Branch at runtime on the 1-arg `-> None` shape. Pascal is unaffected
          (gated on isNilPy). }
        if isNilPy and (not isMethodPtr) and (argsHead2 >= 0) and
           (ASTRight[argsHead2] = -1) and (Procs[fldSigPi].RetType = tyInteger) then
          node := PyWrapClosureFieldCall(fieldNode, ASTLeft[argsHead2], callIndNode);
      end;
    end;
  end;
  Result := node;
end;

function BuildMetaclassNew(crefNode, ci, mmi: Integer): Integer;
{ Build an AN_METACLASS_NEW for `<cref>.Create(args)` — metaclass-dispatched
  construction (allocate the dynamic class the ref points at, run its virtual
  ctor; see the IR lowering). On entry the `.Create` token pair has already been
  consumed; CurTok is at `(` or the following token. `crefNode` yields the
  classref (RTTI blob ptr), `ci` is the static base class, `mmi` its `create`
  UMeth. Shared by the metaclass-var path (ParseLValueAST) and the inline
  metaclass-cast path `TFooClass(expr).Create` (ParseFactor). }
var mpi, mcallNode, mlastArg, margSeq, margIdx, mexprNode, mai: Integer;
    xBrkArg: Integer;   { the shared bracket door's result -- see the delegation below }
begin
  { mmi = -1 is the IMPLICIT root constructor: the class declares none anywhere up
    its chain, so `Create` means FPC's empty TObject.Create. The static `TFoo.Create`
    path has always accepted that shape; this one rejected it with "a pointer has no
    members", so `cr.Create` compiled only for a hierarchy that happened to declare a
    ctor -- the same double case normalise-dont-special-case describes, with the
    unbuilt arm being the one that stayed broken.
    bug-a-metaclass-create-needs-a-declared-constructor }
  if mmi < 0 then mpi := -1 else mpi := UMthProc_[mmi];
  mcallNode := AllocNode(AN_METACLASS_NEW);
  ASTRight[mcallNode]   := crefNode;             { classref value }
  ASTIVal[mcallNode]    := mpi;                  { ctor proc idx, -1 = implicit root }
  if mmi < 0 then ASTSOffset[mcallNode] := -1
  else ASTSOffset[mcallNode] := UMthVirSlot[mmi]; { vmt slot, -1 if non-virtual }
  ASTSLen[mcallNode]    := REC_UCLASS_BASE + ci; { result record id }
  ASTTk[mcallNode]      := Ord(tyClass);
  mlastArg := -1;
  if mpi < 0 then
  begin
    { The root ctor takes nothing. Accept the empty parens FPC accepts and refuse
      arguments here rather than silently dropping them. }
    if CurTok.Kind = tkLParen then
    begin
      Next;
      if CurTok.Kind <> tkRParen then
        Error('this class declares no constructor, so Create takes no arguments');
      Expect(tkRParen, ')');
    end;
    Result := mcallNode;
    Exit;
  end;
  if CurTok.Kind = tkLParen then
  begin
    Next;
    mai := 1; { param 0 = Self (the allocated instance) }
    { `obj.F()` -- EMPTY parens on a method whose parameters ALL have defaults. FPC
      accepts it (fcl-json's own suite calls `J.FormatJSON()`); without this the loop hands
      the `)` to ParseExpr and reports "expected expression". A method with NO parameters
      already worked, because the loop simply never ran. }
    if CurTok.Kind = tkRParen then
    begin
      if (Procs[mpi].ParamCount > 1) and CanFillDefaultsFrom(mpi, 1) then
        FillDefaultArgs(mpi, 1, mcallNode, mlastArg);
      mai := Procs[mpi].ParamCount;   { nothing to parse; Expect(tkRParen) consumes it }
    end;
    { `obj.m(*xs)` — a call-site UNPACK (the callee declares ordinary
      parameters; the star is on the CALL). A star is not an expression, so
      the arity loop below cannot parse it: hand the whole argument list to
      the NilPy path, which expands the list across the remaining slots. }
    if isNilPy and (mai <= Procs[mpi].ParamCount-1) and PyArgListHasStarElem then
      PyStarUnpackMethodArgs(mpi, mcallNode, mlastArg, mai);
    while mai <= Procs[mpi].ParamCount-1 do
    begin
      { THE BRACKET DOOR, DELEGATED -- AND THIS ONE WAS A DEFECT, not merely a
        ninth variant of the predicate. It asked `IsArray` alone and sent every
        `[...]` to ParseVarRecLiteralAST, so a CONSTRUCTOR taking
        `const A: array of Integer` built a TVarRec vector and the callee read
        it with an Integer stride: `TC.Create([10, 20, 30])` summed to 10 where
        fpc sums 60, while `o.M([10, 20, 30])` on the identical signature -- the
        same file, the same literal -- was correct. The ticket recorded this arm
        as measured-and-not-diverging; that measurement was taken on a METHOD
        call, which never reaches here, after the ticket's own line numbers had
        drifted. Derive the site, then aim the probe at it.
        bug-p-the-bracket-argument-door-is-hand-written-at-every-call-path }
      xBrkArg := TryParseBracketArgForSlot(mpi, mai);
      if xBrkArg >= 0 then
        mexprNode := xBrkArg
      else if Procs[mpi].Params[mai].IsRef or Procs[mpi].Params[mai].IsArray then
      begin
        if ByRefArgStartsExpression(ParamBindsAnExpression(mpi, mai)) then
        begin
          { non-ident / cast-lvalue by-ref arg (PChar(s)^): full expression }
          ParseArgExpr; mexprNode := CurASTNode;
        end
        else
        begin
          if CurTok.Kind <> tkIdent then Error('expected variable');
          mexprNode := PyMakeFuncValue;
          if mexprNode < 0 then
          begin
            margIdx := NamedSym(CurTok.SVal); Next;
            mexprNode := ParseLValueAST(margIdx, TokPos - 2);
          end;
        end;
      end
      else
      begin
        ParseArgExpr; mexprNode := CurASTNode;
      end;
      mexprNode := ImplicitOpArgNode(mpi, mai, mexprNode);
      CoerceCharLitArg(mpi, mai, mexprNode);   { see pasparser_name.inc }
      margSeq := AllocNode(AN_ARG); ASTLeft[margSeq] := mexprNode;
      if mlastArg = -1 then ASTLeft[mcallNode] := margSeq
      else ASTRight[mlastArg] := margSeq;
      mlastArg := margSeq;
      if (mai < Procs[mpi].ParamCount-1) and CanFillDefaultsFrom(mpi, mai+1) then
      begin
        FillDefaultArgs(mpi, mai+1, mcallNode, mlastArg);
        mai := Procs[mpi].ParamCount-1;
      end
      else if mai < Procs[mpi].ParamCount-1 then Expect(tkComma, ',')
      else if isNilPy and (CurTok.Kind = tkComma) then Next;  { Python trailing comma }
      Inc(mai);
    end;
    ExpectCallRParen(mpi, mlastArg);
  end
  else if PasSourceNow and ParamsDefaultedFrom(mpi, 1) then
    { `c.Create;`  bug-p-a-constructor-through-a-class-reference-without-parentheses-gets-no-defaults }
    FillDefaultArgs(mpi, 1, mcallNode, mlastArg)
  else CheckMethodCallArity(mpi);
  Result := mcallNode;
end;

{ True when the `[...]` group starting at CurTok contains any element that is NOT a
  compile-time constant -- a variable, a deref, a computed expression. Scans to the matching
  ']' without consuming anything. }
function SetLiteralHasRuntimeElement: Boolean;
var i, d, si: Integer;
begin
  Result := False;
  if CurTok.Kind <> tkLBrack then Exit;
  i := TokPos;          { first token INSIDE the bracket }
  d := 1;
  while (i < TokCount) and (d > 0) do
  begin
    if Tokens[i].Kind = tkLBrack then Inc(d)
    else if Tokens[i].Kind = tkRBrack then
    begin
      Dec(d);
      if d = 0 then Exit;
    end
    else if Tokens[i].Kind = tkIdent then
    begin
      si := FindSym(GetTokenStr(i));
      { a plain constant (including an enum value) is fine; anything else is runtime }
      if (si < 0) or (Syms[si].Kind <> skConst) then
      begin
        Result := True;
        Exit;
      end;
    end
    else if not (Tokens[i].Kind in [tkInteger, tkString, tkComma, tkDotDot]) then
    begin
      { a deref, a call, an operator -- not a constant element }
      Result := True;
      Exit;
    end;
    Inc(i);
  end;
end;

function WideSetInAsCompares(inNode, leftExpr: Integer): Integer;
{ `q in [consts]` on a 32-bit target, when an item does not fit in Int32.

  The SPECIAL_IN walks of i386/arm32/riscv32 compare the LOW word of the test
  value plus a "fits in Int32" flag, which is right only while every item fits:
  `1 in [4294967297]` answered TRUE and `4294967297 in [4294967297]` FALSE on
  all three, while x86-64 and aarch64 were right. The ordinary comparison
  operators are already right at full width on these targets, so such a
  membership is spelled with them -- `(q = a) or ((q >= lo) and (q <= hi))` --
  instead of teaching three hand-emitted item loops a two-word compare. The test
  value is evaluated once, through a hidden temp when it is not a plain name.
  Returns inNode untouched when every item fits (the fast path is kept).
  bug-a-set-membership-32-bit-backends-truncate-the-set-constant }
var arg, item, tmp, asg, chain, term, lhs: Integer;
    lo, hi: Int64;   { VALUES, not node indices -- see loVal/hiVal below }
    wide: Boolean; tk: TTypeKind;

  function WsiLit(v: Int64): Integer;
  begin
    Result := AllocNode(AN_INT_LIT);
    ASTIVal[Result] := v;
    ASTTk[Result] := Ord(tk);
  end;

  function WsiCmp(op: TTokenKind; l, r: Integer): Integer;
  begin
    Result := AllocNode(AN_BINOP);
    ASTIVal[Result] := Ord(op);
    ASTLeft[Result] := l; ASTRight[Result] := r;
    ASTTk[Result] := Ord(tyBoolean);
  end;

  function WsiFits(v: Int64): Boolean;
  begin
    Result := (v >= -2147483648) and (v <= 2147483647);
  end;

begin
  Result := inNode;
  wide := False;
  arg := ASTRight[ASTLeft[inNode]];
  while arg >= 0 do
  begin
    item := ASTLeft[arg];
    if ASTKind[item] = AN_PAIR then
      wide := wide or not WsiFits(ASTIVal[ASTLeft[item]]) or not WsiFits(ASTIVal[ASTRight[item]])
    else
      wide := wide or not WsiFits(ASTIVal[item]);
    arg := ASTRight[arg];
  end;
  if not wide then Exit;
  { the items are compared at the test value's own 8-byte kind; a narrower test
    value compares against Int64 items (the pair widens, as for any compare) }
  tk := IntToTypeKind(ASTTk[leftExpr]);
  if tk <> tyUInt64 then tk := tyInt64;
  asg := -1;
  if ASTKind[leftExpr] in [AN_IDENT, AN_INT_LIT] then
    lhs := leftExpr
  else
  begin
    tmp := AllocVar('', IntToTypeKind(ASTTk[leftExpr]));
    lhs := AllocNode(AN_IDENT);
    ASTIVal[lhs] := tmp;
    ASTTk[lhs] := ASTTk[leftExpr];
    asg := AllocNode(AN_ASSIGN);
    ASTLeft[asg] := lhs;
    ASTRight[asg] := leftExpr;
  end;
  chain := -1;
  arg := ASTRight[ASTLeft[inNode]];
  while arg >= 0 do
  begin
    item := ASTLeft[arg];
    if ASTKind[item] = AN_PAIR then
    begin
      lo := ASTIVal[ASTLeft[item]];
      hi := ASTIVal[ASTRight[item]];
      term := WsiCmp(tkAnd, WsiCmp(tkGe, lhs, WsiLit(lo)), WsiCmp(tkLe, lhs, WsiLit(hi)));
    end
    else
      term := WsiCmp(tkEq, lhs, WsiLit(ASTIVal[item]));
    if chain < 0 then chain := term else chain := WsiCmp(tkOr, chain, term);
    arg := ASTRight[arg];
  end;
  if asg >= 0 then
  begin
    Result := AllocNode(AN_COMMA);
    ASTLeft[Result] := asg;
    ASTRight[Result] := chain;
    ASTTk[Result] := Ord(tyBoolean);
  end
  else
    Result := chain;
end;

function ParseSetMembershipAST(leftExpr: Integer): Integer;
var node, argNode, lastArg, itemNode: Integer; done: Boolean;
    { Int64, NOT Integer: ParseSetConst returns Int64 and ASTIVal is Int64, so
      declaring these Integer put a 32-bit funnel between a 64-bit source and a
      64-bit sink -- `1 in [4294967297]` answered TRUE on all five targets that
      support `in`, silently, because the item's low 32 bits are 1. They are
      VALUES; the identifiers beside them on the old line are AST node indices,
      which is how the narrowing went unnoticed.
      bug-p-set-membership-item-constant-truncated-to-32-bits }
    loVal, hiVal: Int64;
begin
  { `x in [#0, C]` where C is a VARIABLE (fcl-json's scanner scans a string with
    `FTokenStr^ in [#0, C]`, C being the active quote character). The constant-only path
    below cannot express that -- it folds every element to an AN_INT_LIT.

    But a set LITERAL already supports runtime elements (ParseSetLiteralAST builds the mask at
    runtime), and `x in <set value>` already works as an ordinary AN_BINOP. So a runtime
    literal simply routes through those two, and the all-constant case keeps its baked-blob
    fast path untouched -- which matters, because that path is what the self-host binary
    depends on being byte-identical. }
  if SetLiteralHasRuntimeElement then
  begin
    node := AllocNode(AN_BINOP);
    ASTIVal[node] := Ord(tkIn);
    ASTLeft[node] := leftExpr;
    ASTRight[node] := ParseSetLiteralAST;
    ASTTk[node] := Ord(tyBoolean);
    { `x in [...]`: the target element type is the LEFT operand's, which is
      already known here — no plumbing needed for this arm. }
    SetLitCheckAgainst(NodeSemIdOf(leftExpr));
    Result := node;
    Exit;
  end;

  node := AllocNode(AN_CALL);
  ASTIVal[node] := -SPECIAL_IN;
  { `x in [consts]` is a BOOLEAN. This node carried no type at all, so it defaulted to
    tyUnknown and was treated as an integer: `writeln(e in [a,b])` printed 1 instead of TRUE,
    and `(e in [a,b]) and (ch in ['a'..'z'])` did a BITWISE and of two booleans -- numerically
    right only because the operands happen to be 0/1. The runtime-set path (an ordinary binop)
    has always been typed tyBoolean, so the same expression behaved differently depending on
    which path it took. }
  ASTTk[node] := Ord(tyBoolean);

  argNode := AllocNode(AN_ARG);
  ASTLeft[argNode] := leftExpr;
  ASTLeft[node] := argNode;
  lastArg := argNode;

  Expect(tkLBrack, '[');
  SetLitBegin;
  if CurTok.Kind <> tkRBrack then
  begin
    done := False;
    while not done do
    begin
      loVal := ParseSetConst;
      if Eat(tkDotDot) then
      begin
        hiVal := ParseSetConst;
        itemNode := AllocNode(AN_PAIR);
        ASTLeft[itemNode] := AllocNode(AN_INT_LIT);
        ASTIVal[ASTLeft[itemNode]] := loVal;
        ASTRight[itemNode] := AllocNode(AN_INT_LIT);
        ASTIVal[ASTRight[itemNode]] := hiVal;
      end
      else
      begin
        itemNode := AllocNode(AN_INT_LIT);
        ASTIVal[itemNode] := loVal;
      end;

      argNode := AllocNode(AN_ARG);
      ASTLeft[argNode] := itemNode;
      ASTRight[lastArg] := argNode;
      lastArg := argNode;

      if not Eat(tkComma) then done := True;
    end;
  end;
  Expect(tkRBrack, ']');
  SetLitCheckAgainst(NodeSemIdOf(leftExpr));
  LastExprTk := tyBoolean;
  Result := node;
  if TARGET_PTR_SIZE = 4 then Result := WideSetInAsCompares(node, leftExpr);
end;

function SetElemEndsAtNextTok: Boolean;
{ Is the token AFTER the current one an element terminator? The three folded
  arms below consume exactly one token and return, so `['y' + 'z']` and
  `[1 + 2]` came back to the literal loop mid-expression and died on
  `expected ']' before '+'`. Folding is a fast path for a WHOLE element, not a
  way to read one; ask whether the element really ends here before taking it.
  `..` counts, because a range bound is an element too. }
begin
  SetElemEndsAtNextTok := (TokPos < TokCount) and
    (Tokens[TokPos].Kind in [tkComma, tkRBrack, tkDotDot]);
end;

function ParseSetElementAST: Integer;
{ One set-literal element. A compile-time constant (integer / 1-char string /
  const identifier — exactly what ParseSetConst accepts) folds to an AN_INT_LIT
  so an all-constant literal keeps the baked-blob fast path (byte-identical).
  Anything else (a variable, a computed expression) is parsed as a full
  expression for a runtime element; the lowering then builds the set at runtime
  with Include/range loops. }
var n, sci, savEnum: Integer; savMixed, savPlain, savNonSet: Boolean;
begin
  if (CurTok.Kind = tkInteger) and SetElemEndsAtNextTok then
  begin
    n := AllocNode(AN_INT_LIT); ASTIVal[n] := CurTok.IVal; ASTTk[n] := Ord(tyInteger); Next;
    SetLitNoteElem(-1, ASTIVal[n]);
    Result := n;
  end
  else if (CurTok.Kind = tkString) and (Length(CurTok.SVal) = 1) and
          SetElemEndsAtNextTok then
  begin
    n := AllocNode(AN_INT_LIT); ASTIVal[n] := Ord(CurTok.SVal[1]); ASTTk[n] := Ord(tyChar); Next;
    SetLitNoteElem(-1, ASTIVal[n]);
    Result := n;
  end
  else if (CurTok.Kind = tkIdent) and SetElemEndsAtNextTok and
          (FindSym(CurTok.SVal) >= 0) and
          (Syms[FindSym(CurTok.SVal)].Kind = skConst) then
  begin
    sci := FindSym(CurTok.SVal);
    n := AllocNode(AN_INT_LIT); ASTIVal[n] := Syms[sci].ConstVal; ASTTk[n] := Ord(Syms[sci].TypeKind);
    ASTSemId[n] := SymSemId[sci];
    Next;
    SetLitNoteElem(sci, Syms[sci].ConstVal);
    Result := n;
  end
  else
  begin
    { Runtime element: a variable or an arbitrary expression. The expression may
      itself contain a `[...]`, whose tally must not overwrite ours. }
    savEnum := SetLitEnumId; savMixed := SetLitMixed; savPlain := SetLitHasPlain;
    savNonSet := SetLitNonSet;
    ParseExpr;
    SetLitEnumId := savEnum; SetLitMixed := savMixed; SetLitHasPlain := savPlain;
    SetLitNonSet := savNonSet;
    { An enum-typed expression carries its identity on the symbol, so it can be
      tallied exactly. A BOOLEAN one can be tallied as plain: an enum-typed
      variable is tyInteger here, never tyBoolean, so this cannot mistake one
      for the other -- and `True` reaches this branch rather than the const-ident
      one above, which is why it was the row that still slipped through.
      Anything else stays untallied: a bare ordinal variable is indistinguishable
      from an enum-typed one at this level, and a missed diagnostic is a smaller
      failure than a wrong one. }
    if NodeSemIdOf(CurASTNode) >= 0 then
      SetLitNoteEnum(NodeSemIdOf(CurASTNode))
    else if (CurASTNode >= 0) and (IntToTypeKind(ASTTk[CurASTNode]) = tyBoolean) then
      SetLitHasPlain := True;
    { A STRING element (more than one character -- one is a Char and folded
      above) cannot be a set member in any dialect, but it is exactly what a
      dynamic-array constructor is made of. Note it and let the SET lowering be
      the thing that refuses; see SetLitNonSet. }
    if (CurASTNode >= 0) and
       (IntToTypeKind(ASTTk[CurASTNode]) in [tyString, tyAnsiString]) then
      SetLitNonSet := True;
    Result := CurASTNode;
  end;
end;

function ParseSetLiteralAST: Integer;
var node, argNode, lastArg, itemNode: Integer; done: Boolean;
begin
  node := AllocNode(AN_SET_LIT);
  ASTTk[node] := Ord(tySet);
  ASTLeft[node] := -1;
  lastArg := -1;

  Expect(tkLBrack, '[');
  SetLitBegin;
  if CurTok.Kind <> tkRBrack then
  begin
    done := False;
    while not done do
    begin
      itemNode := ParseSetElementAST;
      if Eat(tkDotDot) then
      begin
        { Range lo..hi. Either bound may be constant or runtime. }
        argNode := AllocNode(AN_PAIR);
        ASTLeft[argNode] := itemNode;
        ASTRight[argNode] := ParseSetElementAST;
        itemNode := argNode;
      end;

      argNode := AllocNode(AN_ARG);
      ASTLeft[argNode] := itemNode;
      ASTRight[argNode] := -1;

      if lastArg = -1 then
        ASTLeft[node] := argNode
      else
        ASTRight[lastArg] := argNode;
      lastArg := argNode;

      if not Eat(tkComma) then done := True;
    end;
  end;
  Expect(tkRBrack, ']');
  { Needs no target, so it fires HERE rather than at a binding site -- which is
    what makes it reach the contexts the target-driven check cannot, notably an
    assignment to a set variable. }
  if SetLitMixed then
    Error('set literal mixes elements from two different enum types');
  { Carried on the node rather than checked here: at the `]` nothing yet knows
    whether this is a set or an array constructor, and only one of the two
    consumers has a problem with a string element. }
  if SetLitNonSet then ASTSLen[node] := 1 else ASTSLen[node] := 0;
  Result := node;
end;

function ParseDynArrayInitElemsAST(nest: Integer): Integer;
{ `(e0, e1, ...)` or `[e0, e1, ...]` in a dynamic-array VAR/CONST initialiser.

  Yields the SAME node an expression `[...]` yields -- an AN_SET_LIT holding an
  AN_ARG chain -- so both spellings meet the single retag in ir.inc's AN_ASSIGN
  and there is no second place that decides what a dynamic-array literal is.
  The paren spelling is objfpc's (fpc-testsuite tarray15) and the bracket one
  Delphi's (tarray16); they differ in nothing but the delimiter.

  Elements are full expressions, not set elements: an initialiser is not a set
  and the one-character rule has no business here. A nested `(...)` / `[...]`
  is itself an element list, for `array of array of T`.

  THE `nest` PARAMETER EXISTS TO MAKE THE RECURSION A CALL. Written
  parameterless, `itemNode := ParseDynArrayInitElemsAST` inside this body is
  Pascal's RESULT VARIABLE, not a recursive call -- it reads an uninitialised
  Integer, consumes no tokens, and the loop then meets the `(` it never entered:
  `expected ')' before '('`, a parse error that says nothing about recursion.
  It compiled and it answered, about something else. }
var node, argNode, lastArg, itemNode, closeTk: Integer; done: Boolean;
begin
  node := AllocNode(AN_SET_LIT);
  ASTTk[node] := Ord(tySet);
  ASTLeft[node] := -1;
  ASTSLen[node] := 0;
  lastArg := -1;
  if CurTok.Kind = tkLBrack then begin closeTk := Ord(tkRBrack); Next; end
  else begin Expect(tkLParen, '('); closeTk := Ord(tkRParen); end;
  if Ord(CurTok.Kind) <> closeTk then
  begin
    done := False;
    while not done do
    begin
      if (CurTok.Kind = tkLParen) or (CurTok.Kind = tkLBrack) then
        itemNode := ParseDynArrayInitElemsAST(nest + 1)
      else
      begin
        ParseExpr;
        itemNode := CurASTNode;
      end;
      argNode := AllocNode(AN_ARG);
      ASTLeft[argNode] := itemNode;
      ASTRight[argNode] := -1;
      if lastArg = -1 then ASTLeft[node] := argNode
      else ASTRight[lastArg] := argNode;
      lastArg := argNode;
      if not Eat(tkComma) then done := True;
    end;
  end;
  if closeTk = Ord(tkRBrack) then Expect(tkRBrack, ']')
  else Expect(tkRParen, ')');
  Result := node;
end;

function MakeVarRecArrayFromArgs(elemHead: Integer): Integer;
{ THE one place that decides what an AN_VARREC_ARRAY *is*. `elemHead` is an
  AN_ARG chain of element expressions (-1 for `[]`).

  Extracted from ParseVarRecLiteralAST so that the two ways of obtaining that
  chain -- PARSING `[...]`, and ELIDING the brackets at a call whose trailing
  arguments are already an AN_ARG chain -- cannot disagree about the node. The
  tyRecord tag and TVarRecId are both load-bearing for overload matching (they
  are what makes the node read as the open-array-of-record argument), and a
  second hand-written copy that dropped either would fail only on elided calls
  -- a shape no test before this one covered. feature-writeln-as-library }
begin
  Result := AllocNode(AN_VARREC_ARRAY);
  ASTTk[Result]   := Ord(tyRecord);
  ASTIVal[Result] := TVarRecId;
  ASTLeft[Result] := elemHead;
end;

function ParseVarRecLiteralAST: Integer;
{ `[ e0, e1, ... ]` in an `array of const` argument position. Each element is a
  full expression; the element's static type picks its TVarRec tag at lowering
  time. Yields an AN_VARREC_ARRAY whose Left is the AN_ARG element chain; tagged
  tyRecord so overload matching sees it as the open-array-of-record argument.

  An element may carry `: width [ : decimals ]`, as the write STATEMENT's
  arguments may — `Log(['x=', x:8:2])`. This is phase 2 of
  feature-writeln-as-library, bracket spelling.

  IT IS AN EXTENSION, NOT PARITY, and the ticket's justification for it was
  wrong: it said "it is where FPC parses width/precision too", conflating the
  write statement with this context. Measured 2026-09-05 — fpc 3.2.2 -Mdelphi
  refuses `Log(['x=', x:8:2])` with `Syntax error, "]" expected but ":" found`,
  and pxx refused it identically before this. What is true is the other half of
  that sentence: the `:` is unambiguous here, since nothing else may follow an
  element expression inside the brackets. The extension earns its keep by
  closing the gap between the builtin `writeln(x:8:2)` and a library one, which
  is the whole point of the feature.

  NO vtFormatted TAG, WHICH IS A DELIBERATE DEPARTURE FROM THE TICKET'S DESIGN.
  It specified a new element tag carrying value, type, width and precision, with
  the library reader doing the formatting. But TextStrArg already exists and
  already does exactly this job for the write statement's variable-width path —
  strings padded, Boolean as TRUE/FALSE, floats via StrFloat with decimals,
  signed and unsigned integers, Char as its character — through the same builtin
  formatters `Str(...)` lowers to. Formatting here yields an ordinary string
  node, so the element boxes as a managed string and EVERY existing TVarRec
  consumer reads it unchanged: sysutils.Format's FmtArg*, lib/rtl/libwriteln.pas
  (phase 3), and any vendored FPC code doing `case VType of`, which would meet
  an unknown tag 19 and fall through its else. A new tag would have been a
  second implementation of a formatter we already have, and the second path is
  the one that stays broken — normalise-dont-special-case.md.

  What the tag would have bought is a consumer's ability to re-format from the
  raw value. No consumer does that, and if one ever needs to it can be added
  then, against a real caller rather than a predicted one. }
var node, argNode, lastArg, exprNode, widthVal, decVal: Integer; done: Boolean;
begin
  node := MakeVarRecArrayFromArgs(-1);
  lastArg := -1;
  Expect(tkLBrack, '[');
  if CurTok.Kind <> tkRBrack then
  begin
    done := False;
    while not done do
    begin
      ParseExpr;
      exprNode := CurASTNode;
      if CurTok.Kind = tkColon then
      begin
        Next;
        ParseExpr; widthVal := CurASTNode;
        decVal := -1;
        if CurTok.Kind = tkColon then
        begin
          Next;
          ParseExpr; decVal := CurASTNode;
        end;
        { Unconditionally, literal width or not. The write statement keeps a
          separate literal path because its CODEGEN reads the raw numbers off
          the arg node; an array-of-const element has no such consumer, so one
          path covers both and there is no second spelling to drift. }
        exprNode := TextStrArg(exprNode, widthVal, decVal,
                               'a formatted array-of-const element');
      end;
      argNode := AllocNode(AN_ARG);
      ASTLeft[argNode] := exprNode;
      ASTRight[argNode] := -1;
      if lastArg = -1 then ASTLeft[node] := argNode
      else ASTRight[lastArg] := argNode;
      lastArg := argNode;
      if not Eat(tkComma) then done := True;
    end;
  end;
  Expect(tkRBrack, ']');
  Result := node;
end;

function ParamOpenArrayRec(procIdx, argNo: Integer): Integer;
{ The element record of an `array of TRec` parameter that is NOT `array of
  const`, else REC_NONE. Every array of records counted as `array of const`, so
  `P([r, q])` built a TVarRec vector for an `array of TRec` and crashed.
  bug-p-a-bracket-list-for-an-open-array-of-records-builds-a-tvarrec-vector }
begin
  Result := REC_NONE;
  if (procIdx < 0) or (argNo < 0) or (argNo >= MAX_PROC_PARAMS) then Exit;
  if argNo >= Procs[procIdx].ParamCount then Exit;
  if ParamElemKind(procIdx, argNo) <> tyRecord then Exit;
  Result := ProcParamRecId[procIdx * MAX_PROC_PARAMS + argNo];
  if (Result < REC_UCLASS_BASE) or (Result = TVarRecId) then Result := REC_NONE;
end;

function ParamIsVarRecArrayAt(procIdx, argNo: Integer): Boolean;
{ True when proc procIdx's parameter argNo is an `array of const` (open array whose
  element record is TVarRec) — the signal to parse a `[...]` argument as a
  TVarRec element vector rather than a set literal. }
begin
  { Use the durable Proc/Param signature, not the param's frame symbol — that
    symbol slot is reused once the callee's scope closes, so by the time a later
    routine's call is parsed it no longer holds the param. }
  Result := (procIdx >= 0) and (TVarRecId <> REC_NONE) and
            (argNo >= 0) and (argNo < Procs[procIdx].ParamCount) and
            (ParamElemKind(procIdx, argNo) = tyRecord) and
            (ParamOpenArrayRec(procIdx, argNo) = REC_NONE);
end;

function UMethNameCanAbsorbVarRecTail(ci: Integer; const name: AnsiString): Boolean;
{ Does ANY method of this name, up the parent chain, end in an `array of const`?

  The question a caller has to ask before REFUSING a bare method call on arity,
  because variadic bracket-elision (`Desc('a', 1)` against
  `Desc(const a: array of const)`, feature-writeln-as-library) deliberately
  passes MORE explicit arguments than the signature has parameters. That is a
  pxx extension -- fpc refuses the same source with "Wrong number of parameters"
  -- so an arity gate written from fpc's answer would delete it.

  Asked of the NAME over the whole visible set rather than of one candidate,
  the same shape and for the same reason as ParamIsVarRecArray above: which
  candidate the name resolves to is not settled yet at the point the surplus
  has to be judged. }
var i, base, cnt, curr, pi: Integer; lo, name2: AnsiString;
begin
  Result := False;
  name2 := name;
  lo := ULower(name2);
  curr := ci;
  while curr >= 0 do
  begin
    base := UClsMBase[curr];
    cnt  := UClsMCount[curr];
    i := 0;
    while i < cnt do
    begin
      if UMemberNameMatch(UMthNOff[base + i], UMthNLen[base + i], curr, name, lo) then
      begin
        pi := UMthProc_[base + i];
        if (pi >= 0) and (Procs[pi].ParamCount > 1) and
           ParamIsVarRecArrayAt(pi, Procs[pi].ParamCount - 1) then
        begin
          Result := True;
          Exit;
        end;
      end;
      Inc(i);
    end;
    if UClsLevelHidesMeth(curr, name, lo) then Break;
    curr := UClsParent[curr];
  end;
end;

function AbsorbVariadicTailArgs(mpi, lastArg: Integer): Boolean;
{ Variadic bracket-elision for METHOD calls: `g.Log('x=', x)` against
  `procedure TLogger.Log(const a: array of const)`.
  Phase 1's second slice of feature-writeln-as-library.

  WHY THIS IS A DIFFERENT MECHANISM FROM THE BARE-ROUTINE ONE, rather than a
  missing call to it. TryElideVariadicBrackets hooks the `procIdx < 0` arm --
  it runs after MatchCallDelphiProcAddr has FAILED, and re-resolves. The method
  paths never go near that resolver: `mpi` is already bound by name on the
  class, and the arguments are then parsed SLOT BY SLOT, driven by the
  signature. So there is nothing to re-resolve and nothing that failed; the
  call simply runs out of declared slots with tokens left over, and
  ExpectCallRParen reports `wrong number of parameters`. The fix has to happen
  where the surplus is still in the token stream.

  IT CANNOT CHANGE THE MEANING OF A PROGRAM THAT COMPILES TODAY, by
  construction and not by care -- the same property phase 1 has, reached a
  different way. It is called only from ExpectCallRParen, and only on the
  branch where CurTok is not `)`, which is exactly the branch that was about to
  call ErrorRecover. Every MULTI-argument call this can see is one that fails
  to compile without it.

  THE SINGLE-ARGUMENT CASE IS DIFFERENT AND IS A DELIBERATE BEHAVIOUR CHANGE.
  `g.D('only')` -- one elided element, no comma -- compiles TODAY and segfaults
  at run time: the method loops do not know `array of const`, so the scalar is
  passed where a vector is required, with no diagnostic at all. Verified on the
  PINNED compiler, which predates this work entirely, so it is pre-existing and
  is not a regression introduced here. It is fixed rather than left alone
  because the bare-routine spelling of the very same source, `Desc('only')`,
  ALREADY yields a correct one-element vector through phase 1 -- so leaving it
  would ship a compiler in which `g.D('a', 1)` works and `g.D('a')` crashes.
  That two-spellings-one-concept split is what
  normalise-dont-special-case.md exists to refuse. Hence the gate is NOT
  `CurTok = tkComma`; the comma loop below simply absorbs zero or more extras.

  DELIBERATELY NOT GATED ON isNilPy, and that is not an oversight. The earlier
  slice recorded the two pyparser.inc resolver sites as out of scope, and the
  obvious-looking way to honour that here would be `if isNilPy then Exit`. That
  would be wrong for the reason defs.inc:3955 already documents: isNilPy is
  true for the WHOLE compilation, including the nested `uses` of every Pascal
  RTL unit a NilPy program drags in -- so it would disable this for ordinary
  Pascal library code merely because the program at the root was Python. The
  real gate is structural and language-independent: the callee's last parameter
  is `array of const`, and the call errors without us. Python's own `*args`
  packing is a separate mechanism (PyPackStarArgs / PyStarArgAhead) which fires
  earlier in the same loops and is untouched.

  The already-parsed final argument becomes element 0 rather than being
  re-parsed: it was parsed as an ordinary expression into lastArg's slot, and
  only its POSITION in the tree changes. }
var elemHead, elemLast, seq: Integer;
begin
  Result := False;
  if (mpi < 0) or (mpi >= ProcCount) or (lastArg < 0) then Exit;
  if not ParamIsVarRecArrayAt(mpi, Procs[mpi].ParamCount - 1) then Exit;
  if ASTLeft[lastArg] < 0 then Exit;
  { PASS-THROUGH MUST NOT BE WRAPPED. `Inner(a)` from inside
    `Outer(const a: array of const)` forwards the SAME vector and must never
    become `Inner([a])`. Phase 1 got this free -- such a call resolves, so its
    hook on the resolver's FAILURE was never reached. Here there is no
    resolution step to lean on, so the guard is explicit and it is a TYPE test:
    the argument is already a record-typed value. ParamIsVarRecArrayAt's own
    comment establishes the licence -- in this dialect an open array whose
    element type is a record is only ever `array of const`. Measured before it
    was written: a forwarded argument parses to AN_IDENT with tk = tyRecord,
    where an elided element (string, int, char, float, bool) never does.
    A plain record variable passed as a single element is skipped too. That is
    not meaningful input -- TVarRec has no record tag and FPC rejects it -- and
    skipping leaves its existing behaviour exactly as it was. }
  if ASTTk[ASTLeft[lastArg]] = Ord(tyRecord) then Exit;
  { Do not wrap a wrap. `g.Log(['a', 1], 2)` is a genuine arity error and keeps
    its diagnostic; absorbing it would build a vector whose first element is a
    vector, which the resolver would accept in silence. }
  if (ASTKind[ASTLeft[lastArg]] = AN_VARREC_ARRAY) or
     (ASTKind[ASTLeft[lastArg]] = AN_ARRAY_CTOR) then Exit;

  elemHead := AllocNode(AN_ARG);
  ASTLeft[elemHead] := ASTLeft[lastArg];
  elemLast := elemHead;
  while CurTok.Kind = tkComma do
  begin
    Next;
    ParseArgExpr;
    seq := AllocNode(AN_ARG);
    ASTLeft[seq] := CurASTNode;
    ASTRight[elemLast] := seq;
    elemLast := seq;
  end;
  { THE one place that decides what an AN_VARREC_ARRAY is -- shared with
    ParseVarRecLiteralAST and with phase 1, so the elided and bracketed
    spellings cannot drift apart. }
  ASTLeft[lastArg] := MakeVarRecArrayFromArgs(elemHead);
  Result := True;
end;

function ParamIsVarRecArray(procIdx, argNo: Integer): Boolean;
{ ...asked of the whole visible OVERLOAD SET, not just the candidate the name
  happened to resolve to first.

  This decision is made BEFORE overload resolution — the parser has to know
  whether `[...]` is a TVarRec vector or a set literal in order to parse it at
  all — so asking only the first candidate made the answer depend on which unit
  came first in the uses clause. With two units both exporting `g`, one taking
  `array of const`, putting THAT unit last made `g('%s', ['a'])` fail with

      argument types: (ShortString, set)
      candidates: g(Variant, AnsiString)
                  g(AnsiString, record)

  — both candidates found, so the merge was fine; the literal had simply
  already been parsed as a set and could no longer match. The failure looked
  like the call was wrong when nothing was.

  A SET parameter anywhere at this slot vetoes it: then `[...]` really may be a
  set, and guessing the other way would break a working call to buy this one.
  Nothing in the tree has an overload set that mixes the two, so the veto costs
  nothing today and keeps the rule honest.
  bug-a-array-of-const-literal-does-not-match-in-a-cross-unit-overload-set }
var i: Integer; hasVarRec, hasSet: Boolean;
begin
  Result := ParamIsVarRecArrayAt(procIdx, argNo);
  if Result or (procIdx < 0) or not ProcOverloadDirective[procIdx] then Exit;
  hasVarRec := False;
  hasSet := False;
  i := ProcChainHead(Procs[procIdx].Name);
  while i >= 0 do
  begin
    if ParamIsVarRecArrayAt(i, argNo) then hasVarRec := True
    else if (argNo >= 0) and (argNo < Procs[i].ParamCount) and
            (ParamOwnKind(i, argNo) = tySet) then hasSet := True;
    i := ProcHashNext[i];
  end;
  Result := hasVarRec and not hasSet;
end;

function ParamIsOpenArrayScalar(procIdx, argNo: Integer): Boolean;
{ True when param argNo is an `array of T` whose element is NOT TVarRec — the
  signal to parse a `[...]` argument as an array constructor (temp dyn-array)
  rather than a set literal. `array of const` is the one excluded shape, because
  it has its own builder.

  IT ALSO EXCLUDED tyVariant UNTIL 2026-09-06, and that exclusion was scope, not
  a constraint. It arrived with the original feature (6d285d57a, 2026-06-23),
  whose subject and comment both say scalar/string and neither mentions Variant:
  `array of Variant` was simply not in that slice, and the guard was written to
  the cases that had been tested. Nothing recorded a Variant element breaking
  the lowering, and it does not -- measured 2026-09-06,
  `TC.Create([11, 22, 33])` against `const A: array of Variant` now yields
  11 / 22 / 33 through VarToStr, byte-for-value with fpc 3.2.2, where before the
  exclusion sent it to whichever wrong answer the call path happened to hold:
  a set descriptor read as a length (n = 17291059250749801) on the method paths,
  and a TVarRec vector with the right COUNT and empty CONTENTS on the ctor one.
  The count matching is why it survived -- Length(A) is the same number for a
  correct open array and a TVarRec vector of the same arity, so only reading the
  ELEMENTS separates them.
  bug-p-the-bracket-argument-door-is-hand-written-at-every-call-path }
begin
  Result := (procIdx >= 0) and (argNo >= 0) and
            (argNo < Procs[procIdx].ParamCount) and
            Procs[procIdx].Params[argNo].IsArray and
            ((ParamElemKind(procIdx, argNo) <> tyRecord) or
             (ParamOpenArrayRec(procIdx, argNo) <> REC_NONE));
end;

function OpenArrayCtorRowLen(procIdx, argNo: Integer): Integer;
{ The `rowLen` to hand ParseArrayCtorAST for an open-array param, ENCODING both
  element shapes the temp can need. They are mutually exclusive (a named array
  type is fixed OR dynamic), so one integer carries both:
    > 0  the element is a named FIXED array — this many elements per row
    = 0  the element is a plain scalar/string
    < 0  the element is a named DYNAMIC array — its dyn depth, negated
  Without the third case the temp was built as `array of <base scalar>` and each
  `[a, b]` element stored a dyn HANDLE into a 4-byte Integer slot: silent garbage
  then a segfault (bug-p-open-array-of-a-named-dynamic-array-reads-garbage). }
begin
  Result := 0;
  if (procIdx < 0) or (argNo < 0) or (argNo >= MAX_PROC_PARAMS) then Exit;
  Result := ProcParamElemRowLen[procIdx * MAX_PROC_PARAMS + argNo];
  if Result = 0 then
    Result := -ProcParamElemDynDepth[procIdx * MAX_PROC_PARAMS + argNo];
end;

function ParseArrayCtorAST(elemTk: TTypeKind; rowLen, rowLo: Integer): Integer;
{ `[ e0, e1, ... ]` for an `array of T` (scalar/string) parameter. Builds an
  AN_ARRAY_CTOR whose Left is the element AN_ARG chain; ASTIVal/ASTTk carry the
  element type so overload matching binds it to the open-array param (whose
  TypeKind is the element type). Lowering builds a heap dyn-array temp.
  rowLen/rowLo (ASTSOffset/ASTSLen): the param's ELEMENT shape, encoded by
  OpenArrayCtorRowLen — > 0 a fixed-array row of that length (rowLo is its low
  bound; drives the temp's row stride and per-element row-copy), 0 a scalar,
  < 0 a dyn-array handle element of depth -rowLen. }
var node, argNode, lastArg: Integer; done: Boolean;
begin
  node := AllocNode(AN_ARRAY_CTOR);
  ASTIVal[node] := Ord(elemTk);
  ASTTk[node]   := Ord(elemTk);
  ASTSOffset[node] := rowLen;
  ASTSLen[node]    := rowLo;
  ASTLeft[node] := -1;
  lastArg := -1;
  Expect(tkLBrack, '[');
  if CurTok.Kind <> tkRBrack then
  begin
    done := False;
    while not done do
    begin
      ParseExpr;
      argNode := AllocNode(AN_ARG);
      ASTLeft[argNode] := CurASTNode;
      ASTRight[argNode] := -1;
      if lastArg = -1 then ASTLeft[node] := argNode
      else ASTRight[lastArg] := argNode;
      lastArg := argNode;
      if not Eat(tkComma) then done := True;
    end;
  end;
  Expect(tkRBrack, ']');
  Result := node;
end;

procedure EmitArgvToAddr;
begin
  { On entry: rax = argv index, rdi = destination address. }
  EmitAsmX64([
    'push rdi',
    'shl rax, 3']);
  EmitAsmX64(['mov rcx, [@glob]', BSS_INITIAL_RSP]);
  EmitAsmX64([
    'add rcx, 8',
    'add rax, rcx',
    'mov rax, [rax]',
    'mov rsi, rax',
    'xor rcx, rcx']);
  EmitAsmX64([
  '.scan:',
    'cmp byte [rsi+rcx], 0',
    'je short .found',
    'inc rcx',
    'jmp short .scan',
  '.found:']);
  EmitAsmX64([
    'pop rdi',
    'mov [rdi], rcx',
    'add rdi, 8']);
  EmitAsmX64(['rep movsb']);
end;

procedure CompileLValueAddressInternal(idx: Integer; var tk: TTypeKind; var recName: Integer);
var
  curTk: TTypeKind;
  curRec: Integer;
  offset, elemSize, lo: Integer;
  isArr: Boolean;
begin
  if Syms[idx].Kind = skGlobal then
  begin
    { Global variable base address }
    if Syms[idx].TypeKind = tyClass then
    begin
      { Global class pointer: load value from BSS variable }
      EmitAsmX64(['mov rax, [@glob]', Syms[idx].Offset]);
    end
    else
    begin
      EmitB($48); EmitB($8D); EmitB($04); EmitB($25); EmitGlobRef(Syms[idx].Offset);
    end;
  end
  else
  begin
    { Local variable or parameter base address }
    if (Syms[idx].Kind = skParam) and
       (Syms[idx].IsRef or Syms[idx].IsArray or TypeIsFrozenString(Syms[idx].TypeKind)) then
    begin
      { param slot holds pointer P; address of string/array struct = P }
      EmitAsmX64(['mov rax, [rbp+%]', Syms[idx].Offset]); { = P }
    end
    else
    begin
      { Local variable or regular parameter address }
      if Syms[idx].TypeKind = tyClass then
      begin
        { Local class pointer: load the heap address value }
        EmitB($48); EmitB($8B); EmitB($85); EmitI32(Syms[idx].Offset);
      end
      else
      begin
        EmitB($48); EmitB($8D); EmitB($85); EmitI32(Syms[idx].Offset);
      end;
    end;
  end;

  curTk := Syms[idx].TypeKind;
  curRec := Syms[idx].RecName;
  isArr := Syms[idx].IsArray;

  while CurTok.Kind in [tkLBrack, tkDot] do
  begin
    if CurTok.Kind = tkLBrack then
    begin
      Next;
      EmitAsmX64(['push rax']); { -- base address }
      ParseExpr; { rax = index }
      Expect(tkRBrack, ']');

      if isArr then
      begin
        if curTk = tyString then
        begin
          if Syms[idx].Kind = skGlobal then elemSize := STRING_CAP + 8
          else elemSize := LOCAL_STR_CAP + 8;
        end
        else if curTk = tyRecord then
        begin
          if curRec = REC_NONE then
            elemSize := RecSize(Syms[idx].ElemRecName)
          else
            elemSize := RecSize(curRec);
        end
        else
          elemSize := TypeSlotSize(curTk);

        if elemSize = 8 then
        begin
          EmitAsmX64(['shl rax, 3']);
        end
        else if elemSize > 1 then
        begin
          EmitAsmX64([
            'mov rcx, %', elemSize,
            'imul rax, rcx']);
        end;

        if curRec = REC_TPARAM then lo := 0
        else lo := Syms[idx].ConstVal;

        if lo <> 0 then
        begin
          EmitAsmX64(['sub rax, %', lo * elemSize]);
        end;

        EmitAsmX64(['pop rcx']); { -- base address }
        EmitAsmX64(['add rax, rcx']);

        isArr := False;
        if curRec = REC_TPARAM then
        begin
          curTk := tyRecord;
          curRec := REC_TPARAM;
        end
        else
        begin
          curTk := Syms[idx].ElemType;
          curRec := Syms[idx].ElemRecName;
        end;
      end
      else if curTk = tyString then
      begin
        { String character access! }
        { rax = index (1-based). We want to compute: base + 8 + (rax - 1) = base + 7 + rax }
        EmitB($48); EmitB($05); EmitI32(7);
        EmitAsmX64(['pop rcx']); { -- base address }
        EmitAsmX64(['add rax, rcx']);

        curTk := tyChar;
        curRec := REC_NONE;
      end
      else
        Error('subscripted value is not an array or string');
    end
    else
    begin
      Next;
      if CurTok.Kind in [tkEOF, tkSemicolon, tkAssign, tkRBrack, tkRParen] then Error('expected field name');
      if DebugTrace then writeln('Dot selector: curRec = ', curRec, ', field = ', CurTok.SVal);
      offset := RecFieldOffset(curRec, CurTok.SVal);
      EmitAsmX64(['add rax, %', offset]);

      isArr := RecFieldIsArray(curRec, CurTok.SVal);

      curTk := RecFieldType(curRec, CurTok.SVal);
      curRec := RecFieldRecId(curRec, CurTok.SVal);
      Next;
    end;
  end;
  tk := curTk;
  recName := curRec;
end;

procedure CompileLValueAddress(const name: AnsiString; var tk: TTypeKind; var recName: Integer);
var idx: Integer;
begin
  idx := FindSym(name);
  if idx < 0 then
  begin
    ReportUndefinedName(name);
    idx := PoisonSym(name);
  end;
  CompileLValueAddressInternal(idx, tk, recName);
end;

procedure ParseLValue(const name: AnsiString);
var
  idx, si, si2, rhsIdx, i: Integer;
  isComplex: Boolean;
  tk, rhsTk: TTypeKind;
  recName, rhsRecName: Integer;
  rhsName: AnsiString;
begin
  if DebugTrace then writeln('Parsing LValue: ', name);
  idx := FindSym(name);
  if idx < 0 then
  begin
    ReportUndefinedName(name);
    { a CALL to a name that does not exist: consume the argument list and end
      the statement here, rather than poisoning the name into a variable and
      letting `(1, 2)` reach the statement parser as `unexpected token`. }
    if (TokPos < TokCount) and (Tokens[TokPos].Kind = tkLParen) then
    begin
      Next;
      SkipParenGroup;
      Exit;
    end;
    idx := PoisonSym(name);
  end;

  Next; { consume identifier }
  isComplex := CurTok.Kind in [tkLBrack, tkDot];

  if not isComplex then
  begin
    Expect(tkAssign, ':=');
    if TypeIsFrozenString(Syms[idx].TypeKind) then
    begin
      if CurTok.Kind = tkString then
      begin
        si := InternStr(CurTok.SVal); Next;
        EmitStrAssignLiteral(idx, Strs[si].Offset, Strs[si].Len);
      end
      else if (CurTok.Kind = tkIdent) and
              (CaseEqual(CurTok.SVal, 'ParamStr') or CaseEqual(CurTok.SVal, 'ArgStr')) and
              SoftIntrinsicOpen(CurTok.SVal, -1) and (Tokens[TokPos].Kind = tkLParen) then
      begin
        Next; Expect(tkLParen, '(');
        ParseExpr;
        Expect(tkRParen, ')');
        EmitArgvToString(idx);
      end
      else
      begin
        si2 := FindSym(CurTok.SVal);
        if (si2 >= 0) and TypeIsFrozenString(Syms[si2].TypeKind) then
        begin
          EmitStrAssignVar(idx, si2); Next;
        end
        else if CurTok.Kind = tkIdent then
        begin
          rhsName := CurTok.SVal;
          if CurTok.Kind = tkIdent then
          begin
            Next; { consume RHS identifier before compiling its address }
            CompileLValueAddress(rhsName, rhsTk, rhsRecName);
            if rhsTk <> tyString then
            begin
              if DebugTrace then writeln('rhsTk: ', Ord(rhsTk));
              Error('type mismatch: expected string');
            end;
            EmitLeaStrDataRdi(idx);
            EmitAsmX64([
              'mov rsi, rax',
              'mov rax, [rsi]']);
            EmitStoreStrLen(idx);
            EmitAsmX64([
              'mov rcx, rax',
              'add rsi, 8']);
            EmitAsmX64(['rep movsb']);
          end;
        end
        else Error('string assignment: literal or string LValue required');
      end;
    end
    else
    begin
      ParseExpr;
      EmitStoreVar(idx);
    end;
  end
  else
  begin
    CompileLValueAddressInternal(idx, tk, recName);
    EmitAsmX64(['push rax']); { -- destination address }
    Expect(tkAssign, ':=');

    if tk = tyString then
    begin
      if CurTok.Kind = tkString then
      begin
        si := InternStr(CurTok.SVal); Next;
        EmitAsmX64(['pop rdi']); { -- LHS address }
        EmitB($48); EmitB($C7); EmitB($C0); EmitI32(Strs[si].Len);
        EmitB($48); EmitB($89); EmitB($07);
        EmitAsmX64(['mov rsi, @data', Strs[si].Offset + 8]);
        EmitB($48); EmitB($89); EmitB($C1);
        EmitB($48); EmitB($83); EmitB($C7); EmitB($08);
        EmitAsmX64(['rep movsb']);
      end
      else if (CurTok.Kind = tkIdent) and
              (CaseEqual(CurTok.SVal, 'ParamStr') or CaseEqual(CurTok.SVal, 'ArgStr')) and
              SoftIntrinsicOpen(CurTok.SVal, -1) and (Tokens[TokPos].Kind = tkLParen) then
      begin
        Next; Expect(tkLParen, '(');
        ParseExpr;
        EmitAsmX64(['push rax']);
        EmitAsmX64(['pop rdi']); { -- LHS address }
        EmitAsmX64(['pop rax']); { -- index }
        EmitArgvToAddr;
      end
      else
      begin
        { RHS is complex string or string var }
        rhsName := CurTok.SVal;
        Next; { consume RHS identifier before compiling its address }
        CompileLValueAddress(rhsName, rhsTk, rhsRecName);
        if rhsTk <> tyString then
        begin
          if DebugTrace then writeln('rhsTk: ', Ord(rhsTk));
          Error('type mismatch: expected string');
        end;
        EmitAsmX64(['pop rdi']); { -- LHS address }
        EmitAsmX64([
          'mov rsi, rax',
          'mov rax, [rsi]',
          'mov [rdi], rax',
          'mov rcx, rax',
          'add rsi, 8',
          'add rdi, 8']);
        EmitAsmX64(['rep movsb']);
      end;
    end
    else
    begin
      ParseExpr;
      EmitAsmX64(['pop rcx']); { -- LHS address }
      i := TypeSlotSize(tk);
      if i = 1 then
        begin EmitB($88); EmitB($01); end
      else if i = 2 then
        begin EmitB($66); EmitB($89); EmitB($01); end
      else if i = 4 then
        begin EmitB($89); EmitB($01); end
      else
        begin EmitB($48); EmitB($89); EmitB($01); end;
    end;
  end;
end;

procedure ParseCallArg(procIdx, argNo: Integer);
var idx: Integer; tk: TTypeKind; recName: Integer;
begin
  if Procs[procIdx].Params[argNo].IsRef or Procs[procIdx].Params[argNo].IsArray then
  begin
    if CurTok.Kind <> tkIdent then Error('by-reference argument must be a variable');
    idx := FindSym(CurTok.SVal);
    if idx < 0 then Error('undefined by-reference argument');
    Next;
    CompileLValueAddressInternal(idx, tk, recName);
  end
  else
    ParseExpr;
  EmitB($50);
end;

function GenMakeSelfIdent: Integer;
begin
  Result := AllocNode(AN_IDENT);
  ASTIVal[Result] := Procs[CurProc].Params[0].SymIdx;
  ASTTk[Result] := Ord(tyClass);
end;

function InMsgStrMeth: Boolean;
{ is the current routine a method declared `message 'text'` }
var k: Integer;
begin
  Result := False;
  for k := 0 to MsgMethCount - 1 do
    if (MsgMethId[k] < 0) and (UMthProc_[MsgMethIdx[k]] = CurProc) then Result := True;
end;

function InheritedMsgMeth(const nm: AnsiString): Integer;
{ for a bare `inherited` in a message method: the nearest ancestor's method for
  the same number; -2 = there is none; -1 = this is no message method, or an
  ancestor has a method of the name }
var k, id, c, m: Integer;
begin
  Result := -1;
  if CurMethClass < REC_UCLASS_BASE then Exit;
  c := CurMethClass - REC_UCLASS_BASE;
  id := -1;
  for k := 0 to MsgMethCount - 1 do
    if (MsgMethCls[k] = c) and (UMthProc_[MsgMethIdx[k]] = CurProc) then id := k;
  if id < 0 then Exit;
  Result := -2;
  c := UClsParent[c]; k := -1;
  while (c >= 0) and ClassMsgNext(c, c, k) do
    if MsgMethId[k] = MsgMethId[id] then begin Result := MsgMethIdx[k]; Exit; end;
end;

function ParseInheritedCallAST: Integer;
var
  ci, parentCi, mmi, mpi, selfIdx, node, selfArg, lastArg, argSeq, argNo: Integer;
  name: AnsiString;
  bare: Boolean;   { `inherited;` with NO name -- see the argument forwarding below }
  inClassMeth: Boolean;
  brk: Integer;
  fwdJ, fwdSym: Integer;
  selTk: TTypeKind;
begin
  { in a CLASS method (CurSelfClass is an instance method's) Self is the class
    reference. bug-p-inherited-in-a-class-method-is-refused }
  inClassMeth := (CurSelfClass < REC_UCLASS_BASE) and (CurProc >= 0) and
                 (CurMethClass >= REC_UCLASS_BASE) and (not ProcNoSelf[CurProc]);
  if ((CurSelfClass < REC_UCLASS_BASE) and (not inClassMeth)) or (CurProc < 0) then
    Error('inherited call outside method');
  if inClassMeth then ci := CurMethClass - REC_UCLASS_BASE
  else ci := CurSelfClass - REC_UCLASS_BASE;
  parentCi := UClsParent[ci];

  Next; { consume inherited }
  bare := (CurTok.Kind <> tkIdent);
  if CurTok.Kind = tkIdent then
  begin
    name := CurTok.SVal;
    Next;
  end
  else if IsMemberNameKind(CurTok.Kind) and (CurTok.Kind <> tkIdent) and PasSourceNow then
  begin
    { `Result := inherited Write(Buffer, Count)`: a word of its own to the lexer.
      It was taken for a bare `inherited`, with `Write(...)` as the next statement.
      bug-p-inherited-write-and-read-in-an-expression-run-the-wrong-method }
    bare := False;
    name := GetTokenStr(TokPos - 1);
    Next;
  end
  else
    name := LastDotName(Procs[CurProc].Name);

  { in a helper: its ancestor helper's method, else the extended type's own }
  if CurMethClass >= REC_UCLASS_BASE then
  begin
    ci := CurMethClass - REC_UCLASS_BASE;
    if ((UClsHelperTk[ci] = Ord(tyClass)) or (UClsHelperTk[ci] = Ord(tyRecord))) and
       (UClsHelperRec[ci] >= REC_UCLASS_BASE) then
    begin
      parentCi := UClsParent[ci];
      if (parentCi < 0) or (FindUMeth(parentCi, name) < 0) then
        parentCi := UClsHelperRec[ci] - REC_UCLASS_BASE;
    end;
  end;

  { inherited Destroy / inherited Create with no ancestor implementation is the
    implicit-root call — FPC's TObject.Destroy/Create are empty — so emit a
    no-op instead of erroring. This makes the universal
    `destructor Destroy; override; ... inherited Destroy;` idiom (and a root
    ctor's `inherited Create`) compile on a direct-root class. Any trailing
    (args) are parsed and discarded (the root method ignores them). See
    bug-tobject-destroy-not-virtual-override. }
  if (FindUMeth(parentCi, name) < 0) and
     (CaseEqual(name, 'Destroy') or CaseEqual(name, 'Create') or
      CaseEqual(name, 'AfterConstruction') or CaseEqual(name, 'BeforeDestruction')) then
  begin
    if CurTok.Kind = tkLParen then
    begin
      argNo := 0;
      repeat
        if CurTok.Kind = tkLParen then Inc(argNo)
        else if CurTok.Kind = tkRParen then Dec(argNo);
        Next;
      until (argNo = 0) or (CurTok.Kind = tkEOF);
    end;
    Result := GenMakeSeq(-1, -1);
    Exit;
  end;

  { inherited FreeInstance with no ancestor override: TObject's, the
    runtime's finalize-then-FreeMem (PXXFreeInstanceDefault) on Self.
    decide-a-tobject-freeinstance-needs-a-root-slot }
  if (FindUMeth(parentCi, name) < 0) and CaseEqual(name, 'FreeInstance') then
  begin
    if CurTok.Kind = tkLParen then
    begin
      Next;
      Expect(tkRParen, ')');
    end;
    mpi := FindProc('PXXFreeInstanceDefault');
    { the first pass of a restarting compile (FreeInstOverrideMet): the
      runtime has no FreeInstance yet and this pass's output is discarded }
    if (mpi < 0) and FreeInstRestart then
    begin
      Result := GenMakeSeq(-1, -1);
      Exit;
    end;
    if mpi < 0 then Error('FreeInstance: PXXFreeInstanceDefault (builtinheap) not loaded');
    node := AllocNode(AN_CALL);
    ASTIVal[node] := mpi;
    ASTTk[node] := Ord(Procs[mpi].RetType);
    selfArg := AllocNode(AN_ARG);
    ASTLeft[selfArg] := AllocNode(AN_IDENT);
    ASTIVal[ASTLeft[selfArg]] := Procs[CurProc].Params[0].SymIdx;
    ASTTk[ASTLeft[selfArg]] := Ord(tyClass);
    ASTLeft[node] := selfArg;
    Result := node;
    Exit;
  end;

  { `inherited;` in a message method: the ancestor's method for the same
    message, whatever its name, else DefaultHandler. And the two hooks of
    TObject itself, by name. }
  mmi := -1;
  if bare then mmi := InheritedMsgMeth(name);
  if (mmi >= 0) or (IsMsgOpName(name) and (FindUMeth(parentCi, name) < 0)) or (bare and (mmi = -2)) then
  begin
    if mmi >= 0 then mpi := UMthProc_[mmi]
    else if CaseEqual(name, 'Dispatch') then mpi := FindProc('PXXDispatchDefault')
    else if CaseEqual(name, 'DispatchStr') then mpi := FindProc('PXXDispatchStr')
    else if CaseEqual(name, 'DefaultHandlerStr') or (bare and InMsgStrMeth) then mpi := FindProc('PXXNoHandler')
    else mpi := FindProc('PXXDefaultHandler');
    if (mmi = -1) and CaseEqual(name, 'DefaultHandler') then mpi := FindProc('PXXNoHandler');
    if mpi < 0 then Error('inherited message call: builtinheap is not loaded');
    if (not bare) and (CurTok.Kind <> tkLParen) then Error('expected (');
    selfArg := GenMakeSelfIdent;
    if bare then
    begin
      lastArg := AllocNode(AN_ARG);
      ASTLeft[lastArg] := AllocNode(AN_IDENT);
      fwdSym := Procs[CurProc].Params[1].SymIdx;
      ASTIVal[ASTLeft[lastArg]] := fwdSym;
      ASTTk[ASTLeft[lastArg]] := Ord(Syms[fwdSym].TypeKind);
      node := AllocNode(AN_CALL);
      ASTIVal[node] := mpi;
      ASTTk[node] := Ord(Procs[mpi].RetType);
      ASTLeft[node] := AllocNode(AN_ARG);
      ASTLeft[ASTLeft[node]] := selfArg;
      ASTRight[ASTLeft[node]] := lastArg;
      Result := node;
    end
    else
      Result := MsgOpCall(mpi, selfArg);
    Exit;
  end;

  { `inherited Prop`, `inherited Prop[i]`, `inherited Field`: the walker takes
    it from the name, on Self seen as the ancestor.
    bug-p-an-inherited-property-or-field-is-refused }
  if (not bare) and (not inClassMeth) and (parentCi >= 0) and
     (FindUMeth(parentCi, name) < 0) and
     ((FindUProp(parentCi, name) >= 0) or (FindUField(parentCi, name) >= 0)) then
  begin
    argNo := TokPos - 2;          { the name's own token }
    TokPos := argNo;
    Next;
    SelMemberTok := argNo;
    node := AllocNode(AN_CLASS_CAST);     { a field of this class may have the name too }
    ASTLeft[node] := GenMakeSelfIdent;
    ASTIVal[node] := parentCi;
    ASTTk[node] := Ord(tyClass);
    fwdJ := InhSelfNode;
    InhSelfNode := node;
    selTk := tyClass;
    Result := ParseClassRecordSelectors(node, REC_UCLASS_BASE + parentCi, selTk);
    InhSelfNode := fwdJ;
    SelMemberTok := -1;
    Exit;
  end;

  { `inherited Equals(o)` in a class right under TObject, or whose ancestors
    leave it alone: TObject's own
    bug-p-inherited-equals-gethashcode-and-tostring-under-tobject-are-refused }
  if (RootVMTSlotOf(name) >= 0) and
     (CaseEqual(name, 'Equals') or CaseEqual(name, 'GetHashCode') or CaseEqual(name, 'ToString')) then
  begin
    argNo := -1;
    if parentCi >= 0 then argNo := FindUMeth(parentCi, name);
    if (argNo < 0) and (FindUClass('TObject') >= 0) then parentCi := FindUClass('TObject');
  end;
  if parentCi < 0 then Error('inherited call has no parent class');
  { overload-aware: `inherited Insert(i)` must pick the parent overload
    matching THIS call's arg count (CurTok = '(' or the follower) }
  { A BARE `inherited;` FORWARDS THIS METHOD'S OWN PARAMETERS, unchanged, to the
    ancestor's method of the same name -- so the overload it selects is the one
    with THIS arity, not the zero-argument one CountCallArgsAhead would report
    for a cursor sitting on `;`.

    Only the bare form, and that is measured rather than assumed: fpc 3.2.2
    refuses `inherited Create;` against `constructor Create(LongInt;
    ShortString)` with "Wrong number of parameters", while `inherited;` in the
    same body compiles and prints the caller's own arguments. Naming the method
    makes it an ordinary call with an ordinary argument list; leaving it out is
    what asks for the forward. bug-p-a-bare-inherited-does-not-forward-arguments }
  if bare then
    mmi := InheritedSameSig(parentCi, name, CurProc,
                            FindUMethOverloadAhead(parentCi, name, Procs[CurProc].ParamCount - 1))
  else
    mmi := FindUMethOverloadAhead(parentCi, name, CountCallArgsAhead);
  if mmi < 0 then Error('inherited method not found: ' + name);
  EnforceMethVis(mmi, name);
  mpi := UMthProc_[mmi];

  node := AllocNode(AN_CALL); { Deliberately static: call the ancestor body. }
  ASTIVal[node] := mpi;
  ASTTk[node] := Ord(Procs[mpi].RetType);
  if inClassMeth and (not UMthIsStatic[mmi]) then
    Error('a class method cannot call the inherited instance method ' + name);
  selfIdx := Procs[CurProc].Params[0].SymIdx;
  selfArg := AllocNode(AN_ARG);
  if UMthIsStatic[mmi] then
    ASTLeft[selfArg] := GenMakeImplicitMetaclass   { a class method's Self is the class }
  else
  begin
    ASTLeft[selfArg] := AllocNode(AN_IDENT);
    ASTIVal[ASTLeft[selfArg]] := selfIdx;
    ASTTk[ASTLeft[selfArg]] := Ord(tyClass);
  end;
  ASTLeft[node] := selfArg;
  lastArg := selfArg;
  argNo := 1;

  { ...and the forward itself: one AN_IDENT per parameter of the CURRENT method,
    in order, skipping Self at index 0. They are the caller's own symbols, so a
    `var` parameter forwards as the lvalue it already is and a managed one is
    not copied. }
  if bare then
    for fwdJ := 1 to Procs[CurProc].ParamCount - 1 do
    begin
      fwdSym := Procs[CurProc].Params[fwdJ].SymIdx;
      argSeq := AllocNode(AN_ARG);
      ASTLeft[argSeq] := AllocNode(AN_IDENT);
      ASTIVal[ASTLeft[argSeq]] := fwdSym;
      ASTTk[ASTLeft[argSeq]] := Ord(Syms[fwdSym].TypeKind);
      ASTTk[argSeq] := Ord(Syms[fwdSym].TypeKind);
      ASTRight[lastArg] := argSeq;
      lastArg := argSeq;
      Inc(argNo);
    end;

  if CurTok.Kind = tkLParen then
  begin
    Next;
    while CurTok.Kind <> tkRParen do
    begin
      { `[..]` for an open array or `array of const`, as in every other call
        bug-p-a-bracket-argument-of-an-inherited-call-is-parsed-as-a-set }
      brk := -1;
      if argNo < Procs[mpi].ParamCount then brk := TryParseBracketArgForSlot(mpi, argNo);
      if brk >= 0 then CurASTNode := brk else ParseExpr;
      if argNo < Procs[mpi].ParamCount then CoerceCharLitArg(mpi, argNo, CurASTNode);
      argSeq := AllocNode(AN_ARG);
      { argNo counts Self, so it is the parameter slot; `inherited v(-5)` to
        `v(const c: TCE)` handed the Int64 over raw as the record.
        feature-p-an-implicit-conversion-operator-applies-to-a-call-argument }
      ASTLeft[argSeq] := ImplicitOpArgNode(mpi, argNo, CurASTNode);
      ASTRight[lastArg] := argSeq;
      lastArg := argSeq;
      Inc(argNo);
      if CurTok.Kind = tkComma then
        Next
      else if CurTok.Kind <> tkRParen then
        Error('expected comma or close parenthesis');
    end;
    Expect(tkRParen, ')');
  end;
  { Omitted trailing arguments take the PARENT's declared defaults, the same
    way an ordinary call does. `inherited Create;` against
    `constructor Create(AN: Integer = 8)` was `inherited call argument count
    mismatch` — the arity check ran before anything filled defaults, so the
    capability existed on the ordinary call path and was simply never reached
    from here.

    Reusing FillDefaultArgs rather than growing a second defaults mechanism is
    the point (devdocs/dev/normalise-dont-special-case.md): `inherited` is a
    call, and this is the step every other call already takes. Defaults are
    trailing in Pascal, so a default on the first UNSUPPLIED parameter means
    every one after it has one too — checked over the whole tail anyway, since
    it is a handful of array reads and it keeps the arity error honest for a
    genuinely short call.
    bug-p-inherited-ignores-the-parents-default-parameter-values }
  if (argNo < Procs[mpi].ParamCount) and (argNo >= 1) and
     (argNo <= MAX_PROC_PARAMS - 1) and
     ProcParamHasDefault[mpi * MAX_PROC_PARAMS + argNo] then
  begin
    FillDefaultArgs(mpi, argNo, node, lastArg);
    argNo := Procs[mpi].ParamCount;
  end;
  if argNo <> Procs[mpi].ParamCount then
    Error('inherited call argument count mismatch');
  { trailing ^ — T(inherited GetLast^) in fgl: deref the returned (untyped)
    pointer, read as Int64; an outer ordinal cast narrows }
  while CurTok.Kind = tkCaret do
  begin
    Next;
    argSeq := AllocNode(AN_DEREF);
    ASTLeft[argSeq] := node;
    ASTTk[argSeq] := Ord(tyInt64);
    node := argSeq;
  end;
  { `inherited GetNode(i).Name` }
  if (CurTok.Kind = tkDot) and (ASTKind[node] = AN_CALL) and
     (ProcRetRecId[mpi] >= REC_UCLASS_BASE) then
  begin
    selTk := IntToTypeKind(ASTTk[node]);
    node := ParseClassRecordSelectors(node, ProcRetRecId[mpi], selTk);
  end;
  Result := node;
end;

{ Apply a chain of ^, [i], and .field to a function-call result that is a typed
  pointer, using the callee's recorded return element type (ProcRetPtrElemTk/Rec).
  Lets `f()^`, `f()^.field`, and `f()[i]` resolve without a typed intermediate
  variable. Sets CurASTNode and LastExprTk; consumes nothing when the result is
  not a typed pointer. }
{ Walk `.field` / `[i]` selectors on a class/record VALUE node (e.g. a call or
  method-call result whose record is recId). Returns the final node and the
  final element type in outTk. Method calls on the result and `^` deref are not
  handled (a class result is already the instance). Shared by the function-call
  suffix and the method-call sites so `f(a).x`, `Self.M(a).x`, `obj.M(a).x` all
  resolve their trailing members. }
{ `<value>.Method` — a TYPE-HELPER method on a receiver that is not a declared
  variable: a call result, a chained helper result, a grouped expression.

  The named-receiver dispatch (ParseSelectors, "TYPE-HELPER dispatch") keys on
  the receiver SYMBOL and passes its AN_IDENT as Self, which is right and must
  stay that way: a helper method's Self is BY REFERENCE, so a mutating method
  on a variable has to write through to the variable itself. A computed value
  has no such home, so it gets one — a hidden local, bound once, dispatched on.
  `(t := value, t.M(...))`, the same materialise-then-use move
  GenMakeStringValueIndex makes for `(s + 'x')[3]`.

  Binding is what makes the receiver evaluate ONCE. `F.ToUpper` must call F a
  single time, and the by-ref Self would otherwise need an address the call
  result does not have.

  Returns -1 and consumes nothing when this is not a helper call, so every
  caller can ask before falling through to its own member path. CurTok must be
  the '.', with the member name at TokPos.
  feature-p-delphi-string-helpers }
function HelperForArrNode(node: Integer): Integer;
{ The helper of a named array type for a field or an element: the newest one
  whose type has the same shape. }
var i, ai, dd: Integer; tk, rec: Integer;
begin
  Result := -1;
  dd := NodeDynDepth(node);
  if dd > 0 then begin tk := Ord(NodeDynBaseTk(node)); rec := NodeDynBaseRec(node); end
  else begin tk := ASTTk[node]; rec := ResolveNodeRec(node); end;
  for i := UClsCount - 1 downto 0 do
    if UClsHelperArrAi[i] > 0 then
    begin
      ai := UClsHelperArrAi[i] - 1;
      if ArrTypeIsDyn[ai] <> (dd > 0) then continue;
      if (dd > 0) and (ArrTypeDynDepth[ai] <> dd) and not ((dd = 1) and (ArrTypeDynDepth[ai] = 0)) then continue;
      if ArrTypeElemTk[ai] <> tk then continue;
      if (IntToTypeKind(tk) in [tyRecord, tyClass]) and (ArrTypeElemRec[ai] <> rec) then continue;
      if not HelperRowVisibleHere(i) then continue;
      Result := i;
      Exit;
    end;
end;

function ArrHelperOnCall(valNode: Integer; var tk: TTypeKind): Integer;
{ `F(x).Join('-')`: a helper of the dynamic array type F returns, on the result
  in a hidden variable. -1 when it is none.
  bug-p-a-helper-of-an-array-type-is-refused-on-a-function-result }
var ai, mci, s, callN: Integer; callTk: TTypeKind;
begin
  Result := -1;
  if not (ASTKind[valNode] in [AN_CALL, AN_VIRTUAL_CALL, AN_CLASS_VIRTUAL_CALL, AN_INTF_CALL]) then Exit;
  if (Integer(ASTIVal[valNode]) < 0) or (Integer(ASTIVal[valNode]) >= ProcCount) then Exit;
  ai := ProcRetArrAi[Integer(ASTIVal[valNode])];
  if ai < 0 then Exit;
  if not ArrTypeIsDyn[ai] then Exit;
  mci := FindHelperForArrayType(ai);
  if mci < 0 then Exit;
  if (FindUMeth(mci, GetTokenStr(TokPos)) < 0) and
     (FindUProp(mci, GetTokenStr(TokPos)) < 0) then Exit;
  LastTypeRecId := NodeDynBaseRec(valNode);
  s := AllocDynArray('', NodeDynBaseTk(valNode), NodeDynDepth(valNode));
  SymStrCap[s] := NodeDynBaseStrCap(valNode);
  Syms[s].ElemRecName := NodeDynBaseRec(valNode);
  SymArrAi[s] := ai + 1;
  SymSyncTypeRef(s);
  callTk := Syms[s].TypeKind;
  callN := ParseClassRecordSelectors(GenMakeIdent(s, callTk), REC_UCLASS_BASE + mci, callTk);
  Result := AllocNode(AN_COMMA);
  ASTLeft[Result] := GenMakeAssign(GenMakeIdent(s, Syms[s].TypeKind), valNode);
  ASTRight[Result] := callN;
  ASTTk[Result] := Ord(callTk);
  tk := callTk;
end;

procedure NodeSetElem(n: Integer; var en, etk: Integer);
{ The element enum (-1 = none) and element kind of the set value n; etk = 0 when
  the value does not say, as a constructor. }
var c, fi: Integer;
begin
  en := -1;
  etk := 0;
  while (n >= 0) and (ASTKind[n] = AN_BINOP) do n := ASTLeft[n];
  if n < 0 then Exit;
  c := NodeCallProcIdx(n);
  if c >= 0 then
  begin
    en := ProcRetSetEnumId[c];
    etk := ProcRetSetElemTk[c];
    Exit;
  end;
  while (n >= 0) and (ASTKind[n] = AN_INDEX) do n := ASTLeft[n];
  if n < 0 then Exit;
  if ASTKind[n] = AN_IDENT then
  begin
    en := SymSetEnumId[ASTIVal[n]];
    etk := SymSetElemTk[ASTIVal[n]];
  end
  else if ASTKind[n] = AN_FIELD then
  begin
    c := ResolveNodeRec(ASTLeft[n]);
    fi := -1;
    if c >= REC_UCLASS_BASE then fi := FindUField(c - REC_UCLASS_BASE, GetASTIdentName(n));
    if fi < 0 then Exit;
    en := UFldSetEnumId[fi];
    etk := UFldSetElemTk[fi];
  end;
end;

function TypeHelperOnValue(valNode: Integer; var tk: TTypeKind): Integer;
var mci, tmpSym, tmpN, asgn, comma, callN: Integer; callTk, tmpTk: TTypeKind;
begin
  Result := -1;
  if PyExprMode then Exit;
  if valNode < 0 then Exit;
  if CurTok.Kind <> tkDot then Exit;
  if (TokPos >= TokCount) or (Tokens[TokPos].Kind <> tkIdent) then Exit;
  Result := ArrHelperOnCall(valNode, tk);
  if Result >= 0 then Exit;
  if (ASTKind[valNode] in [AN_FIELD, AN_INDEX, AN_DEREF]) and
     (IsNodeArray(valNode) or (NodeDynDepth(valNode) > 0)) then
  begin
    mci := HelperForArrNode(valNode);
    if mci < 0 then Exit;
    if (FindUMeth(mci, GetTokenStr(TokPos)) < 0) and
       (FindUProp(mci, GetTokenStr(TokPos)) < 0) then Exit;
    callTk := tk;
    Result := ParseClassRecordSelectors(valNode, REC_UCLASS_BASE + mci, callTk);
    tk := callTk;
    Exit;
  end;
  { Only the shapes with no member path of their own. A record/class/interface
    value resolves through the real selector machinery, and asking a helper
    first would shadow a genuine member. }
  if tk in [tyUnknown, tyRecord, tyClass, tyVariant, tyPointer] then Exit;
  if tk = tySet then
  begin
    NodeSetElem(valNode, mci, tmpSym);
    mci := FindHelperForSet(mci, tmpSym);
  end
  else
    mci := FindHelperForSem(tk, REC_NONE, NodeSemIdOf(valNode));
  if mci < 0 then Exit;
  if (FindUMeth(mci, GetTokenStr(TokPos)) < 0) and
     (FindUProp(mci, GetTokenStr(TokPos)) < 0) then Exit;
  { An element, field or dereference of the target's own kind IS the receiver:
    Self is by reference, and `a[1].SetBit(0)` changes the element. }
  tmpTk := IntToTypeKind(UClsHelperTk[mci]);
  if ((tmpTk = tk) or ((tmpTk in [tyInteger, tyInt32]) and (tk in [tyInteger, tyInt32]))) and
     not (tk in [tyString, tyShortString, tyFixedString]) and
     ((ASTKind[valNode] = AN_FIELD) or (ASTKind[valNode] = AN_DEREF) or
      ((ASTKind[valNode] = AN_INDEX) and
       not (IntToTypeKind(ASTTk[ASTLeft[valNode]]) in [tyString, tyAnsiString, tyShortString, tyFixedString]))) then
  begin
    callTk := tk;
    Result := ParseClassRecordSelectors(valNode, REC_UCLASS_BASE + mci, callTk);
    tk := callTk;
    Exit;
  end;
  { The temp takes the HELPER'S declared target type, not the receiver's own.
    FindHelperForType treats frozen tyString and managed tyAnsiString as one
    family on purpose, so a `helper for string` legitimately matches a STRING
    LITERAL — whose node is tyString. Binding that to a tyString temp gave it
    the frozen default capacity and `'xy'.Twice` printed NOTHING where FPC
    prints xyxy; and Self is by-reference, so handing a `Self: AnsiString`
    parameter the address of a frozen slot would be wrong even when the
    capacity happened to fit. The declared target is the one type both ends
    agree on, and the assignment below does the conversion. }
  tmpTk := IntToTypeKind(UClsHelperTk[mci]);
  if tmpTk = tyUnknown then tmpTk := tk;
  tmpSym := AllocVar('', tmpTk);
  tmpN := AllocNode(AN_IDENT); ASTIVal[tmpN] := tmpSym; ASTTk[tmpN] := Ord(tmpTk);
  asgn := AllocNode(AN_ASSIGN);
  ASTLeft[asgn] := tmpN; ASTRight[asgn] := valNode;
  tmpN := AllocNode(AN_IDENT); ASTIVal[tmpN] := tmpSym; ASTTk[tmpN] := Ord(tmpTk);
  callTk := tmpTk;
  { ParseClassRecordSelectors consumes the '.', the member and any tail — so a
    chain like `s.Twice.ToUpper` unwinds through this one call. }
  callN := ParseClassRecordSelectors(tmpN, REC_UCLASS_BASE + mci, callTk);
  comma := AllocNode(AN_COMMA);
  ASTLeft[comma] := asgn; ASTRight[comma] := callN;
  ASTTk[comma] := Ord(callTk);
  tk := callTk;
  Result := comma;
end;

function TClassCastOp(var node: Integer; var outTk: TTypeKind): Boolean;
{ `TClass(p).ClassName`: a class reference of no known class has the class
  operations only. CurTok is on the name; nothing is consumed on False.
  bug-p-a-tclass-cast-is-refused }
var nm: AnsiString;
begin
  Result := False;
  if (ASTKind[node] <> AN_PTR_CAST) or (ASTIVal[node] < 0) or (CurTok.Kind <> tkIdent) then Exit;
  if (IntToTypeKind(AliasElemTk[Integer(ASTIVal[node])]) <> tyClass) or
     (AliasElemRec[Integer(ASTIVal[node])] >= REC_UCLASS_BASE) then Exit;
  nm := CurTok.SVal;
  if PasSourceNow and CaseEqual(nm, 'Create') then
  begin
    Next;
    Result := BareTClassCreate(node, nm, outTk);
    Exit;
  end;
  if not IsClassRefOpName(nm) then Exit;
  Next;
  node := GenMakeClassRefOp(node, nm, outTk);
  if node < 0 then Error('unknown class-reference operation: ' + nm);
  node := ParseClassRefOpTail(node, outTk);
  Result := True;
end;

function ParseClassRecordSelectors(node, recId: Integer; var outTk: TTypeKind): Integer;
var crBlob, crNode: Integer;   { class-reference ops on a chained value }
var dfCi, dfPri, dfMmi, dfMpi, dfI, dfIdxHead, dfIdxTail: Integer;   { default property on a chained value }
    dfName: AnsiString;
var sub, prevTok, seenRec: Integer; fieldName, accName: AnsiString; tk: TTypeKind;
    frLen, frLo: Integer;
    ndFlat: Integer; ndIsND: Boolean;   { fixed N-D subscript tail — ParseNDSubscriptTail }
    ci, mmi, mpi, callN, selfArg, lastA, aSeq, aNode, aIdx, mai: Integer;
    pri, i, w, margIdx: Integer; isAssign: Boolean;
    dfIsAssign: Boolean;   { the default-property `[` is an assignment TARGET }
    cvIdx: Integer;
    ccSelNode, ccSelSym: Integer; ccSelTk: TTypeKind;   { a class CONST through a chained receiver -- see ClassConstThroughReceiver }
    thNode: Integer;   { a chained type-helper call on the value so far }
    mcCi: Integer; mcFin: Boolean;   { a metaclass-valued step in the chain }
    dpsTk, dpsRec, dpsCap: Integer;   { `p^[i]` element shape, from DerefPtrArrayElem }
    cBrkArg: Integer;   { the shared bracket door's result -- see the delegation below }
    fldSig: Integer;   { a chained member's PROCEDURAL signature — see the call arm below }
    qcCastNode: Integer;   { `inst.TNested(x)` — see TryNestedTypeCastOnReceiver }
begin
  { NilPy has its OWN copy of this routine (PyParseClassRecordSelectors,
    pyparser.inc), split out 2026-08-09 by
    task-a-carve-nilpy-selectors-out-of-parser-inc. Everything below is the
    PASCAL selector parser; the dialect forks that used to be interleaved here
    live over there with their guards folded away. Keep it that way — a NilPy
    fix belongs in the twin, not in a new `if PyExprMode` arm here. }
  if PyExprMode then
  begin
    Result := PyParseClassRecordSelectors(node, recId, outTk);
    Exit;
  end;
  tk := IntToTypeKind(ASTTk[node]);
  { CurTok is Tokens[TokPos - 1], so that is the dot's own index. AtStopDotTok
    names the one dot this walk must leave in the stream -- see its declaration
    in defs.inc; it is -1 on every path but the `@a.b.Foo` arm. }
  while ((CurTok.Kind in [tkDot, tkLBrack]) or (TokPos - 1 = SelMemberTok)) and
        ((AtStopDotTok < 0) or (TokPos - 1 <> AtStopDotTok)) do
  begin
    if CurTok.Kind = tkLBrack then
      if DelphiArrPtrSubscript(node, tk) then break   { the caller's loop takes the caret }
      else if PasVariantSubscript(node, tk) then begin recId := REC_NONE; outTk := tyVariant; continue; end;
    if (CurTok.Kind = tkDot) or (TokPos - 1 = SelMemberTok) then
    begin
      { A dotless entry (SelMemberTok, the with-helper arm) stands ON the name
        already -- the state a `.` and its Next leave. }
      if TokPos - 1 = SelMemberTok then SelMemberTok := -1 else Next;
      if CurTok.Kind in [tkEOF, tkSemicolon, tkAssign, tkRBrack, tkRParen] then
        Error('expected field name after .');
      prevTok := TokPos - 1;
      fieldName := GetTokenStr(prevTok);

      { `inst.TNested(expr)` — the INSTANCE-QUALIFIED spelling of a typecast
        through a nested type, and the sibling of the `TOwner.TNested(expr)`
        strip in ParseFactorCore. fgl spells it (`ilist.TCompareFunc(@Cmp)`,
        tgeneric10.pp) and so does anything that reaches a nested comparator
        type through the container variable rather than through its type name.
        Without this the name fell to ordinary member lookup and answered
        `"TCompareFunc": no such member on this record/class` — a message about
        members, for a type.

        THE RECEIVER IS A SCOPE HERE AND NOT A VALUE, which is the whole reason
        this is an arm and not a member kind: `inst` contributes nothing but the
        class whose types are in scope, and `node` is discarded. That is FPC's
        reading and it is what makes the two spellings interchangeable in
        source.

        Handing the bare name back to ParseFactor rather than casting here is
        the same resolve-then-fall-through the type-qualified arm uses: every
        cast flavour, the method-pointer operand context, the array-cast
        address-of and the postfix suffix walk all live there already, and this
        walker has no cast machinery of its own to grow.

        QualTypeOwnerCi is set ACROSS the call and restored after it: a nested
        PROCEDURAL alias is invisible to a bare lookup (measured — `TPFn(@Cmp)`
        from outside the class is `undefined variable`), and ParseFactor's own
        wrapper saves and restores whatever it is given rather than clearing it,
        so a value set here survives into the cast arms and no further.

        FIRST in the dot branch, before every member arm, and that ordering is
        the guard: ClassDeclaresTypeNamed already declines a name the class
        declares as a METHOD or class var, so no member spelling can be captured
        — and a type and a member cannot share a name in the first place. }
      qcCastNode := TryNestedTypeCastOnReceiver(recId, fieldName, outTk);
      if qcCastNode >= 0 then begin Result := qcCastNode; Exit; end;

      { A METACLASS-valued step is a RECEIVER, not something to walk into:
        `TRec(q^).cr.NewN(3)` where `cr: class of TBase`. A `class of T` field
        records REC_NONE (the class lives in UFldPtrElemRec), so recId is
        REC_NONE here, ci stays -1, and every arm below declined — the walker
        reported `"NewN": this value has no members`.

        The three OTHER walkers that can reach a metaclass value each already
        handle it, through the same shared pair: NodeMetaclassCi is the
        five-spelling predicate, ParseMetaclassMemberTail the member parser.
        This is the fourth caller, not a fourth mechanism.

        Reached because the record-cast rvalue arm now delegates EVERY `.name`
        here (it used to keep plain fields on its own hand-rolled builder, which
        is what made `TLongWordRec(l).b[0]` read at the record's width). That
        delegation is right; this is the arm it needed and did not have.
        regression-test-core-test-pascal-cast-chain-method-call }
      mcCi := NodeMetaclassCi(node);
      if (mcCi < 0) and TClassCastOp(node, outTk) then Break;
      if mcCi >= 0 then
      begin
        sub := ParseMetaclassMemberTail(node, mcCi, tk, recId, mcFin);
        if sub < 0 then
        begin
          if FindUMeth(mcCi, fieldName) >= 0 then
            Error('an INSTANCE method cannot be called through a class reference: '
                  + fieldName);
          Error('unknown member on a class reference: ' + fieldName);
        end;
        node := sub;
        outTk := tk;
        if mcFin then Break;
        Continue;
      end;

      { IMPLICIT DEREF: `p.field` on a value that is STILL A POINTER means
        `p^.field` (FPC/Delphi). ParseLValueAST has had this arm for as long as
        `p.a` has worked; THE SHARED WALKER NEVER DID -- so every caller that
        delegates to it (the three postfix cast loops, the record-name cast, a
        call result) had no way to reach one, and its hand-rolled builder makes
        AN_FIELD and nothing else. The field offset was applied to the POINTER
        VALUE: `PRec(x).b` printed 0 and `PPRec(pp)^.b` printed 0 beside a low
        half-address for `.a`, where fpc 3.2.2 prints 22 and 11. Silent, no
        diagnostic, and one spelling of two -- `PRec(x)^.b` and `PPRec(pp)^^.b`
        were right throughout, which is what says this is the walk and not the
        alias table.

        Two tickets, one arm, and the count is the evidence rather than the
        claim: they are the depth-1 and depth-2 faces of the same absent step,
        and the depth-2 face survives ONLY through a cast, because the
        variable spelling `pp^.f` goes through ParseLValueAST's copy and was
        fixed there separately.

        WHAT MAKES THIS ARM SAFE IS WHERE IT SITS, NOT WHAT IT ASKS, and the
        distinction is measured rather than argued: frankS wrote the same arm
        one loop earlier, in the cast suffix walk, calling the same
        ResolveNodeRec on the same trial deref -- and `PPRec(pp).b` PASSED its
        guard and got ONE dereference where the shape needs two, a wrong number
        under a fix that looked right. ResolveNodeRec answers the ULTIMATE base,
        so it cannot be the thing that keeps a half-dereferenced chain out. What
        keeps it out is that by HERE the walker has already turned every
        complete chain into a record, so an incomplete one never arrives with a
        record in hand. Move this arm earlier and that property is gone even
        though every line of it is unchanged.

        Nothing that resolves today moves: the arm only fires when the pointee
        is a record that really has this member, so a metaclass cast
        (`TFooClass(fc).Create` -- a tyPointer whose pointee is a CLASS) is
        declined by UClsIsRecord and keeps its own dispatch, which four existing
        metaclass tests already assert.
        bug-p-a-cast-to-a-pointer-to-pointer-drops-the-implicit-second-deref
        bug-p-an-implicit-deref-over-a-typed-pointer-cast-is-dropped }
      if tk = tyPointer then
      begin
        sub := AllocNode(AN_DEREF);
        ASTLeft[sub] := node;
        w := AutoDerefRec(node, sub);
        { ...AND A PROPERTY IS THE THIRD MEMBER KIND. This list is a guard built
          by enumeration, and an enumeration goes wrong by the item nobody
          listed: with field and method only, `PRec(q).PA` and `pp^.PA` printed
          the pointer value and `p.PA` -- on ParseLValueAST's copy, the arm that
          has had this rule all along -- was REFUSED outright with `"PA": a
          pointer has no members`. All three identical on pin v404, so the hole
          predates both copies rather than arriving with either. Both copies
          take the same third disjunct.
          bug-p-a-cast-to-a-pointer-to-pointer-drops-the-implicit-second-deref }
        if (w >= REC_UCLASS_BASE) and UClsIsRecord[w - REC_UCLASS_BASE] and
           ((FindUField(w - REC_UCLASS_BASE, fieldName) >= 0) or
            (FindUMeth(w - REC_UCLASS_BASE, fieldName) >= 0) or
            (FindUProp(w - REC_UCLASS_BASE, fieldName) >= 0)) then
        begin
          ASTTk[sub] := Ord(tyRecord);
          if ResolveNodeRec(sub) = REC_NONE then ASTIVal[sub] := w;
          node  := sub;
          tk    := tyRecord;
          outTk := tyRecord;
          recId := w;
        end;
      end;

      ci := -1;
      if recId >= REC_UCLASS_BASE then ci := recId - REC_UCLASS_BASE;

      { A CLASS HELPER standing in front of the receiver's own members —
        see ClassHelperRecFor. }
      seenRec := recId;
      recId := ClassHelperRecFor(recId, fieldName);
      node := SeenAsAncestor(node, seenRec, recId);
      if recId >= REC_UCLASS_BASE then ci := recId - REC_UCLASS_BASE;

      { The class-reference OPERATIONS on a chained value: `(Data as TJSONArray).ClassType`,
        `(b as TD).ClassName`. They are not methods, so the method path below never matched --
        and a pointer accepts any member name silently, so the selector was simply DROPPED and
        the expression evaluated to the object pointer. It printed a number where a class name
        was expected, with no error at all.

        An INSTANCE reaches its blob through AN_RTTIOF; a class REFERENCE is the blob. A real
        member of that name on the class still wins. }
      if (ci >= 0) and (CurTok.Kind = tkIdent) and IsClassRefOpName(fieldName) and
         (FindUMeth(ci, fieldName) < 0) and (FindUField(ci, fieldName) < 0) and
         (not UClsIsRecord[ci]) then
      begin
        crBlob := GenMakeRttiOfCall(node);
        if crBlob >= 0 then
        begin
          Next;                          { consume the operation name }
          crNode := GenMakeClassRefOp(crBlob, fieldName, outTk);
          if crNode >= 0 then
          begin
            node := ParseClassRefOpTail(crNode, outTk);
            recId := REC_NONE;
            Continue;
          end;
        end;
      end;

      { Method call on the value: `.M(args)` (or 0-arg `.M`). Checked before the
        field path so a method name isn't mistaken for a field. Mirrors the
        instance-method arg parsing (ref/array params taken by lvalue). Self =
        the current node; virtual methods dispatch dynamically on the real object
        (a hard cast doesn't change the dynamic type). }

      { Property on the value: TT(c).Prop — resolve to the backing field
        (rename the AN_FIELD to the accessor field) or the getter/setter call,
        mirroring the plain member-access property path (~2200). Previously the
        property name fell through to the field builder unresolved, so
        RecFieldOffset found nothing and read offset 0 — the VMT pointer
        (bug-downcast-inherited-property-wrong-offset). }
      pri := -1;
      if ci >= 0 then pri := FindUProp(ci, fieldName);
      if pri >= 0 then
      begin
        { CurTok is still the NAME on this path, so the group starts at TokPos. }
        isAssign := PropIsWritten(pri, TokPos);
        if isAssign then
        begin
          if UPropWriteFLen[pri] > 0 then
          begin
            { field-backed write: rename to the backing field; the caller
              consumes the `:=` and builds the assignment }
            sub := AllocNode(AN_FIELD);
            ASTLeft[sub] := node;
            ASTSOffset[sub] := UPropWriteFOff[pri];
            ASTSLen[sub] := UPropWriteFLen[pri];
            accName := '';
            for i := 0 to UPropWriteFLen[pri] - 1 do
              AppendChar(accName, TokChars[UPropWriteFOff[pri] + i]);
            if ToPropOwner(ci, node, pri, accName) then
            begin
              ASTLeft[sub] := node;
              recId := REC_UCLASS_BASE + ci;
            end;
            tk := RecFieldType(recId, accName);
            recId := RecFieldRecId(recId, accName);
            ASTTk[sub] := Ord(tk);
            Next; { consume property name }
            node := sub;
            Continue;
          end
          else if UPropWriteMLen[pri] > 0 then
          begin
            accName := '';
            for i := 0 to UPropWriteMLen[pri] - 1 do
              AppendChar(accName, TokChars[UPropWriteMOff[pri] + i]);
            mmi := FindPropMeth(ci, pri, accName, True);
            if mmi < 0 then Error('setter method not found: ' + accName);
            mpi := UMthProc_[mmi];
            Next; { consume property name }
            margIdx := -1;
            if UPropIsIndexed[pri] then ParsePropIndexArgs(margIdx, lastA)
            else PropIndexConstArg(pri, margIdx, lastA);
            Expect(tkAssign, ':=');
            ParseSetterValue(mpi);
            { Setter args: [index...], value; MakeAccessorCall places Self. }
            callN := MakeAccessorCall(ci, mmi, mpi, node,
                       AccessorArgChain(margIdx, lastA, CurASTNode));
            outTk := Procs[mpi].RetType;
            Result := callN;   { a complete call statement; caller uses it as-is }
            Exit;
          end
          else
            Error('property is read-only');
        end
        else
        begin
          if UPropReadFLen[pri] > 0 then
          begin
            sub := AllocNode(AN_FIELD);
            ASTLeft[sub] := node;
            ASTSOffset[sub] := UPropReadFOff[pri];
            ASTSLen[sub] := UPropReadFLen[pri];
            accName := '';
            for i := 0 to UPropReadFLen[pri] - 1 do
              AppendChar(accName, TokChars[UPropReadFOff[pri] + i]);
            if ToPropOwner(ci, node, pri, accName) then
            begin
              ASTLeft[sub] := node;
              recId := REC_UCLASS_BASE + ci;
            end;
            tk := RecFieldType(recId, accName);
            recId := RecFieldRecId(recId, accName);
            ASTTk[sub] := Ord(tk);
            Next; { consume property name }
            node := sub;
            Continue;
          end
          else if UPropReadMLen[pri] > 0 then
          begin
            accName := '';
            for i := 0 to UPropReadMLen[pri] - 1 do
              AppendChar(accName, TokChars[UPropReadMOff[pri] + i]);
            mmi := FindPropMeth(ci, pri, accName, False);
            if mmi < 0 then Error('getter method not found: ' + accName);
            mpi := UMthProc_[mmi];
            Next; { consume property name }
            margIdx := -1;
            if UPropIsIndexed[pri] then ParsePropIndexArgs(margIdx, lastA)
            else PropIndexConstArg(pri, margIdx, lastA);
            { Getter args: [index...]; MakeAccessorCall places Self. }
            callN := MakeAccessorCall(ci, mmi, mpi, node, margIdx);
            tk := Procs[mpi].RetType;
            if (tk = tyClass) or (tk = tyRecord) then recId := ProcRetRecId[mpi]
            else recId := REC_NONE;
            node := callN;
            Continue;
          end
          else
            Error('property is write-only');
        end;
      end;

      mmi := -1;
      if ci >= 0 then mmi := FindUMethOverloadAhead(ci, fieldName, CountCallArgsAhead);
      if mmi >= 0 then
      begin
        EnforceMethVis(mmi, fieldName);
        mpi := UMthProc_[mmi];
        { NilPy: `<expr>.method` with NO following call is a BOUND-METHOD VALUE,
          exactly as ParseLValueAST treats `name.method`. That was the ONLY site
          building one, so the value form worked only when the receiver was a
          bare identifier: `C().m`, `objs[0].m`, `a.b.m` — every receiver that
          reaches the selector path instead — fell through to the call path and
          yielded a bare code address with no receiver, which SEGFAULTED when
          called (bug-nilpy-bound-method-of-a-temporary-receiver-segfaults).

          The same bare-vs-selector split that hid a class-attribute read
          through a non-bare receiver, in this same routine. Two paths for one
          construct, and the second one stays broken —
          devdocs/dev/normalise-dont-special-case.md.

          A TEMPORARY receiver survives because the pair RETAINS it
          (pybound_new), so `C().m` keeps its instance alive for the pair's
          lifetime rather than reading a freed block. }
        if NilPyUserCode and
           (TokPos < TokCount) and (Tokens[TokPos].Kind <> tkLParen) and
           (ci >= 0) and not UClsIsInterface[ci] then
        begin
          Next;                                  { consume the method name }
          node := PyMakeBoundMethod(mpi, node);
          ASTTk[node] := Ord(tyVariant);
          outTk := tyVariant;
          Result := node;
          Exit;
        end;
        if (ci >= 0) and UClsIsInterface[ci] then
        begin
          { INTERFACE receiver reached through a chained value — `IFoo(List[i]).M`,
            `(x as IFoo).M`. Must dispatch through the IMT slot like the
            ParseLValueAST path does: an interface method's proc is a body-less
            SIGNATURE, so building a plain AN_CALL to it called address 0. }
          callN := AllocNode(AN_INTF_CALL);
          ASTRight[callN] := node;                  { the interface value }
          ASTIVal[callN] := mpi;                    { signature proc (marshalling) }
          ASTSOffset[callN] := UMthVirSlot[mmi];    { IMT slot }
          ASTTk[callN] := Ord(Procs[mpi].RetType);
          lastA := -1;
          Next; { consume method name }
          { PARENLESS `(i).M;` IS FILLED HERE AND NOT IN AN `else` BELOW, and the
            position is the point. The `else` arm of the paren test is ~95 lines
            down past a nested argument loop; a fill written there did not run for
            this shape, and the four builds it took to establish that are the
            argument for putting the decision where the token is READ rather than
            where the block happens to close.
            bug-p-an-interface-dispatched-call-that-omits-a-defaulted-argument-segfaults }
          if (CurTok.Kind <> tkLParen) and ParamsDefaultedFrom(mpi, 1) then
            FillDefaultArgs(mpi, 1, callN, lastA);
          if CurTok.Kind = tkLParen then
          begin
            Next;
            mai := 1;   { param 0 = Self, supplied by the interface value }
            while CurTok.Kind <> tkRParen do
            begin
              ParseArgExpr; aNode := CurASTNode;
              aNode := ImplicitOpArgNode(mpi, mai, aNode);
              CoerceCharLitArg(mpi, mai, aNode);   { see pasparser_name.inc }
              aSeq := AllocNode(AN_ARG); ASTLeft[aSeq] := aNode;
              if lastA = -1 then ASTLeft[callN] := aSeq else ASTRight[lastA] := aSeq;
              lastA := aSeq;
              Inc(mai);
              if CurTok.Kind = tkComma then Next
              else if CurTok.Kind <> tkRParen then Error('expected comma or close parenthesis');
            end;
            Expect(tkRParen, ')');
          end;
          outTk := Procs[mpi].RetType;
          tk := outTk;
          recId := ProcRetRecId[mpi];
          if (tk <> tyClass) and (tk <> tyRecord) then recId := REC_NONE;
          node := callN;
          Continue;
        end;
        if UMthIsStatic[mmi] then
        begin
          Next;   { the method name }
          node := ClassMethodCallOn(node, ci, mmi);
          outTk := Procs[mpi].RetType;
          tk := outTk;
          recId := ProcRetRecId[mpi];
          if (tk <> tyClass) and (tk <> tyRecord) then recId := REC_NONE;
          Continue;
        end;
        if UMthVirSlot[mmi] >= 0 then
        begin
          callN := AllocNode(AN_VIRTUAL_CALL);
          ASTRight[callN] := UMthVirSlot[mmi];
        end
        else
          callN := AllocNode(AN_CALL);
        ASTIVal[callN] := mpi;
        ASTTk[callN] := Ord(Procs[mpi].RetType);
        selfArg := AllocNode(AN_ARG);
        ASTLeft[selfArg] := node;
        ASTLeft[callN] := selfArg;
        lastA := selfArg;
        Next; { consume method name }
        if CurTok.Kind = tkLParen then
        begin
          Next;
          mai := 1;  { param 0 = Self }
          { `obj.F()` -- EMPTY parens on a method whose parameters ALL have defaults. FPC
            accepts it (fcl-json's own suite calls `J.FormatJSON()`); without this the loop hands
            the `)` to ParseExpr and reports "expected expression". A method with NO parameters
            already worked, because the loop simply never ran. }
          if CurTok.Kind = tkRParen then
          begin
            if (Procs[mpi].ParamCount > 1) and CanFillDefaultsFrom(mpi, 1) then
              FillDefaultArgs(mpi, 1, callN, lastA);
            mai := Procs[mpi].ParamCount;   { nothing to parse; Expect(tkRParen) consumes it }
          end;
          while mai <= Procs[mpi].ParamCount - 1 do
          begin
            { THE BRACKET DOOR, DELEGATED. `[...]` at an argument position is a SET to
              the grammar and an open-array / array-of-const LITERAL to the callee, and
              only the PARAMETER can say which. This arm used to ask that question by
              hand; TryParseBracketArgForSlot (pasparser_lval.inc) is the same two arms
              and is now the only place they are written.
              bug-p-the-bracket-argument-door-is-hand-written-at-every-call-path }
            cBrkArg := TryParseBracketArgForSlot(mpi, mai);
            if cBrkArg >= 0 then
              aNode := cBrkArg
            else if Procs[mpi].Params[mai].IsRef or Procs[mpi].Params[mai].IsArray then
            begin
              if ByRefArgStartsExpression(ParamBindsAnExpression(mpi, mai)) then
              begin
                { non-ident by-ref/array arg (@obj.Method to a method-pointer
                  param, [..] literals, casts): parse as an expression }
                ParseArgExpr; aNode := CurASTNode;
              end
              else
              begin
                aIdx := NamedSym(CurTok.SVal); Next;
                aNode := ParseLValueAST(aIdx, TokPos - 2);
              end;
            end
            else
            begin
              ParseArgExpr; aNode := CurASTNode;
            end;
            aNode := ImplicitOpArgNode(mpi, mai, aNode);
            CoerceCharLitArg(mpi, mai, aNode);   { see pasparser_name.inc }
            aSeq := AllocNode(AN_ARG); ASTLeft[aSeq] := aNode;
            ASTRight[lastA] := aSeq; lastA := aSeq;
            if (mai < Procs[mpi].ParamCount-1) and CanFillDefaultsFrom(mpi, mai+1) then
            begin
              FillDefaultArgs(mpi, mai+1, callN, lastA);
              mai := Procs[mpi].ParamCount-1;
            end
            else if mai < Procs[mpi].ParamCount-1 then Expect(tkComma, ',')
            else if isNilPy and (CurTok.Kind = tkComma) then Next;  { Python trailing comma }
            Inc(mai);
          end;
          ExpectCallRParen(mpi, lastA);
        end
        else if PasSourceNow and (ASTKind[callN] = AN_VIRTUAL_CALL) and ParamsDefaultedFrom(mpi, 1) then
          { only a direct call gets its defaults while lowering
            bug-p-a-virtual-method-called-without-parentheses-in-a-with-gets-no-defaults }
          FillDefaultArgs(mpi, 1, callN, lastA)
        else CheckMethodCallArity(mpi);
        tk := Procs[mpi].RetType;
        if (tk = tyClass) or (tk = tyRecord) then recId := ProcRetRecId[mpi]
        else recId := REC_NONE;
        node := callN;
        { A method whose result is a STRING (e.g. bytes.decode) may be followed
          by str methods — `bytes(b).decode("latin-1").upper()`. The generic
          selector loop cannot resolve `.upper` (the result is not a class), so
          chain them here, exactly as ParseFactor does for a call result. }
        while isNilPy and PyIsStrBaseTk(tk) and (CurTok.Kind = tkDot) and
              (TokPos < TokCount) and (Tokens[TokPos].Kind = tkIdent) and
              (TokPos + 1 < TokCount) and (Tokens[TokPos + 1].Kind = tkLParen) do
        begin
          Next;                          { consume '.'; CurTok = method name }
          prevTok := TokPos - 1;
          Next;                          { consume the name; CurTok = '(' }
          node := PyParseStrMethod(node, GetTokenStr(prevTok));
          tk := IntToTypeKind(ASTTk[node]);
          recId := REC_NONE;
        end;
        outTk := tk;
        Continue;
      end;

      { `(o as T).Free;` and friends — see BuiltinFreeHere. Same reason and same
        guard as the ParseLValueAST site; this is the path a `(`-led statement
        takes. }
      if BuiltinFreeHere(node, recId, fieldName, TokPos) then
      begin
        Next;                        { consume 'Free' }
        outTk := tyInteger;
        Result := GenMakeFreeObjectExpr(node, recId - REC_UCLASS_BASE);
        Exit;
      end;
      { Class variable / class ATTRIBUTE reached through a NON-BARE receiver —
        the same fall-through the bare-identifier path already does in
        ParseFactor ("class variable accessed via an instance"). A class-written
        class attribute has no instance field BY CONSTRUCTION (it is one shared
        slot), so without this arm `Base(1).made` reaches RequireRecMember and
        dies as "no such member" while `b.made` on the very same object works —
        the sibling arm of a double case (normalise-dont-special-case.md). }
      if (recId >= REC_UCLASS_BASE) and
         (FindUField(recId - REC_UCLASS_BASE, fieldName) < 0) then
      begin
        { An attribute that instances ALSO write needs the per-instance override
          fall-through, not the bare slot — same precedence as the ParseFactor
          site, where this branch sits ahead of the plain class-var one. Reading
          the slot directly here would ignore an override that `self.attr = x`
          in a constructor had just created. }
        cvIdx := PyClsAttrOvrSlot(recId - REC_UCLASS_BASE, fieldName);
        if cvIdx >= 0 then
        begin
          Next;                        { consume the field name }
          node := PyClsAttrOvrGet(node, fieldName, cvIdx);
          tk := tyVariant;
          recId := REC_NONE;
          outTk := tk;
          Continue;
        end;
        cvIdx := FindClassVar(recId - REC_UCLASS_BASE, fieldName);
        if cvIdx >= 0 then
        begin
          sub := AllocNode(AN_IDENT);
          ASTIVal[sub] := cvIdx;
          ASTTk[sub] := Ord(Syms[cvIdx].TypeKind);
          tk := Syms[cvIdx].TypeKind;
          { the record identity too -- the sibling of the same clearing in
            ParseLValueAST, and it had the same consequence.
            bug-p-a-chained-class-var-of-class-type-loses-its-record-identity }
          if (tk = tyClass) or (tk = tyRecord) then recId := ResolveNodeRec(sub)
          else recId := REC_NONE;
          Next;                        { consume the field name }
          node := sub;
          outTk := tk;
          Continue;
        end;
        { ...and the class CONST beside it -- the sibling arm, see
          ClassConstThroughReceiver. Both receiver arms take it, because a
          member-dispatch rule added to one copy and not the other is how this
          one came to be missing in the first place. }
        ccSelNode := ClassConstThroughReceiver(recId - REC_UCLASS_BASE,
                                               fieldName, ccSelTk, ccSelSym);
        if ccSelNode >= 0 then
        begin
          tk := ccSelTk;
          recId := REC_NONE;
          Next;                        { consume the field name }
          node := ccSelNode;
          outTk := tk;
          Continue;
        end;
        if ccSelSym >= 0 then
        begin
          sub := AllocNode(AN_IDENT);
          ASTIVal[sub] := ccSelSym;
          ASTTk[sub] := Ord(Syms[ccSelSym].TypeKind);
          tk := Syms[ccSelSym].TypeKind;
          if (tk = tyClass) or (tk = tyRecord) then recId := ResolveNodeRec(sub)
          else recId := REC_NONE;
          Next;                        { consume the field name }
          node := sub;
          outTk := tk;
          Continue;
        end;
      end;
      { A CHAINED helper call: `s.Twice.ToUpper`. A helper method's return type
        resets recId to REC_NONE and the loop keeps running, so the second
        member arrives here with a receiver that is a VALUE. Asked before
        RequireRecMember, which would otherwise refuse it — that refusal is the
        honest fallback, not the answer (feature-p-delphi-string-helpers). }
      if recId = REC_NONE then
      begin
        { Rewind two tokens and re-read, so CurTok is the '.' again with the
          member name at TokPos — the position TypeHelperOnValue expects, and
          the exact state `Next` restores if it declines. }
        Dec(TokPos); Dec(TokPos); Next;
        thNode := TypeHelperOnValue(node, tk);
        if thNode >= 0 then
        begin
          node := thNode; outTk := tk; recId := REC_NONE;
          Continue;
        end;
        Next;                        { not a helper: re-consume the member name }
      end;
      { ...and the SAME refusal the lvalue walker states above, because a
        half-dereferenced chain reaches THIS builder with the ultimate base
        record in hand as well: `PPPRec(ppp)^.a` on a three-deep pointer arrives
        with recId = TRec (ResolveDerefShape reports the ULTIMATE base, which is
        the right answer to a different question) and tk still tyPointer, so
        both RequireValueHasMembers and RequireRecMember pass and the field went
        on the POINTER -- 4306200 where fpc 3.2.2 says `Illegal qualifier`.
        Neither Require* can catch it: they ask about the RECORD, and the record
        is fine; what is wrong is that we are not at it yet.

        Every complete chain is a record by the time it gets here -- the
        implicit-deref arm above turns one into a record and declines only when
        the deref count does not match the declared depth -- so anything still
        pointer-kinded at a `.` is short at least one `^`.
        bug-p-a-half-dereferenced-pointer-chain-answers-garbage-instead-of-refusing }
      if tk = tyPointer then
        Error('"' + fieldName + '": this value is still a POINTER here -- it needs another ^'
              + ' (a pointer has no members; the pointee type may also be unknown here)');
      RequireValueHasMembers(recId, fieldName);
      RequireRecMember(recId, fieldName);
      sub := AllocNode(AN_FIELD);
      ASTLeft[sub] := node;
      ASTSOffset[sub] := Tokens[prevTok].SOffset;
      ASTSLen[sub] := Tokens[prevTok].SLen;
      EnforceFieldVis(recId, fieldName);   { --strict-visibility member access control }
      tk := RecFieldType(recId, fieldName);
      { BEFORE recId moves off the owning record — the signature and the field
        have to be read out of the same record, and one line further down this
        is the wrong record. }
      fldSig := RecFieldProcSig(recId, fieldName);
      recId := RecFieldRecId(recId, fieldName);
      ASTTk[sub] := Ord(tk);
      Next;
      node := sub;

      { A PROCEDURAL member CALLED right here: `TR(o).R.Fn(1)`,
        `o.Items[0].Fn(1)`. This loop's state is (node, tk, recId) and a
        SIGNATURE is a fourth fact it never carried, so a `(` simply ended the
        walk and was left in the stream for whatever came next to misreport.
        THE ERROR TEXT THEREFORE NAMES THE FOLLOWING TOKEN AND NEVER THE
        DEFECT: `expected 'then' before '('` in a condition, `expected ')'
        before '('` in an argument, and `o is not a procedure or function` in
        statement position — which blames the BASE identifier for a callee four
        selectors away.

        The position that PARSED is the one that was dangerous. As an
        assignment RHS the argument list was DISCARDED and the method pointer's
        own truthiness was assigned, so `b := TR(o).R.Fn(-5)` answered TRUE for
        every argument, with no diagnostic. Proven with a body that can only
        return False: it still printed TRUE. A probe with a positive argument
        cannot see it — `Fn(5)` is correctly TRUE and wrongly TRUE — and
        neither can `not <chain>(x)`, which agrees with fpc by accident.

        DELEGATED, NOT HAND-ROLLED. BuildIndirectCallAST is the arity check
        whose absence is exactly what let the arguments vanish; it also carries
        the bracket-arg path and the suffix-on-the-result handoff, so
        `chain.Fn(1)^.x` falls out rather than needing a second fix. This is
        its sixth CALLER, not a fifth AllocNode(AN_CALL_IND).
        bug-p-a-call-through-an-indexed-property-in-the-chain-does-not-resolve }
      if (CurTok.Kind = tkLParen) and (fldSig >= 0) then
      begin
        node := BuildIndirectCallAST(node, fldSig, tk = tyRecord);
        tk := Procs[fldSig].RetType;
        if (tk = tyClass) or (tk = tyRecord) then recId := ProcRetRecId[fldSig]
        else recId := REC_NONE;
        outTk := tk;
        Continue;
      end;
    end
    else { tkLBrack — a DEFAULT PROPERTY on a class value, else index the array just selected }
    begin
      { `(Data as TJSONArray)[0]` (fcl-json's suite), `obj.Child[i]`. A class value with a
        DEFAULT property means the getter, not an array index -- and building a raw AN_INDEX
        over it left the base (an as-cast, say) with no address to take, which surfaced as
        "IR_UNSUPPORTED: could not lower AST node". ParseLValueAST's suffix loop has always
        dispatched this; the chained loop never did. }
      dfCi := -1;
      { ...and a RECORD reaches this too. The three sites that dispatch `x[i]`
        through a default property were each gated on `tk = tyClass`, so a record
        with `property Item[i: Integer]: Integer read GetIt; default;` silently
        fell past them into a raw AN_INDEX and answered 0 without calling the
        getter -- a wrong VALUE, not a refusal. The NAMED spelling `r.Item[i]`
        already worked and still does, which is the tell: one property, two
        spellings, and only the shorthand was class-only.
        Nothing else needed widening -- records live in the same UCls rows, carry
        their properties in the same UProp columns, and FindDefaultProp walks
        UClsParent, which is -1 for a record. The refusal below reads correctly
        for a record as well (it names the type and says it cannot be
        subscripted), which is what makes this a gate widening rather than a new
        arm. bug-p-a-record-property-cannot-be-indexed-or-default }
      if ((tk = tyClass) or (tk = tyRecord)) and (recId >= REC_UCLASS_BASE) then
        dfCi := recId - REC_UCLASS_BASE;
      if CallReturnsArray(node) then dfCi := -1;
      dfPri := -1;
      { an array of such a class is indexed first: tk is its element's
        bug-p-an-array-field-of-a-class-with-a-default-property-calls-the-property }
      if (dfCi >= 0) and (not IsNodeArray(node)) and (not NodeFixedRowInfo(node, frLen, frLo)) then
        dfPri := FindDefaultProp(dfCi);
      { The class-with-no-default-property refusal, second spelling. `TC(t)[0]`
        reaches this walker instead of ParseLValueAST's suffix loop, and without
        this it fell past the array-returning-call arm below into the generic
        AN_INDEX -- 130481955799048 for a class whose only property is a plain
        Integer. Same hole, same wording, and it has to be closed in BOTH loops
        or the cast spelling stays silent: normalise-dont-special-case's "fixed
        one arm of a double case? grep for the sibling before closing".
        PyExprMode is excluded because NilPy resolves `obj[k]` through the
        __getitem__/__setitem__ dunders, which are not properties; and
        IsNodeArray because tk/recName describe an array's ELEMENT, so an
        `array of TComponent` subscript reaches here wearing tyClass. }
      if (dfCi >= 0) and (dfPri < 0) and (not PyExprMode) and (not IsNodeArray(node)) and (not NodeFixedRowInfo(node, frLen, frLo)) then
        Error('no default property available: '
              + GetSliceName(UClsNOff[dfCi], UClsNLen[dfCi])
              + ' has no default indexed property, so it cannot be subscripted');

      { …and whether this `[` is an assignment TARGET, which decides getter vs
        SETTER. The NAMED-property arm ~200 lines above has asked this since it
        was written; this one never did and always built the getter, so
        `TDerived(b)[3] := 206` came back here as a CALL, the caller took it for
        a method-call statement, and the `:= 206` left over hit the
        "cannot assign to the result of a function call" guard at
        ParseStatementAST's exit. `TDerived(b).Items[3] := 206` — the SAME
        property, spelled with its name — stored 206, because that spelling
        reaches the named arm. One property, two spellings, one of them
        write-only-in-theory: the double case normalise-dont-special-case.md
        names, with the sibling arm already holding the answer.

        The `(b as TDerived)[3] := 206` spelling failed differently and worse —
        `IR_UNSUPPORTED: frontend could not lower AST node (kind 8)`, an
        internal error rather than a diagnostic — and is fixed by the same
        change, because both cast spellings hand their `[` to this walker.

        Peek past the whole bracket group, not just one token: `d[i+1] := v`
        and a multi-dimensional `d[i, j] := v` both put `:=` well past the `[`.
        CurTok is the `[`, so the group starts at Tokens[TokPos - 1] — the same
        convention and the same walk ParseLValueAST's own default-property arm
        uses.
        bug-p-a-class-cast-cannot-index-a-default-property-as-an-assignment-target }
      dfIsAssign := (dfPri >= 0) and PropAccessIsWrite(TokPos - 1);

      if dfIsAssign and (dfPri >= 0) then
      begin
        if UPropWriteMLen[dfPri] <= 0 then Error('default property is read-only');
        dfName := '';
        for dfI := 0 to UPropWriteMLen[dfPri] - 1 do
          AppendChar(dfName, TokChars[UPropWriteMOff[dfPri] + dfI]);
        dfMmi := FindPropMeth(dfCi, dfPri, dfName, True);
        if dfMmi < 0 then Error('default property setter not found: ' + dfName);
        dfMpi := UMthProc_[dfMmi];
        dfIdxHead := -1; dfIdxTail := -1;
        ParsePropIndexArgs(dfIdxHead, dfIdxTail);   { consumes [ .. ] }
        Expect(tkAssign, ':=');
        ParseSetterValue(dfMpi);
        { Setter args: [index...], value; MakeAccessorCall places Self, and it
          is the same builder the named arm uses — a virtual setter dispatches
          through its slot rather than being called directly. }
        callN := MakeAccessorCall(dfCi, dfMmi, dfMpi, node,
                   AccessorArgChain(dfIdxHead, dfIdxTail, CurASTNode));
        outTk := Procs[dfMpi].RetType;
        Result := callN;   { a complete call statement; caller uses it as-is }
        Exit;
      end;

      if (dfPri >= 0) and (UPropReadMLen[dfPri] > 0) then
      begin
        dfName := '';
        for dfI := 0 to UPropReadMLen[dfPri] - 1 do
          AppendChar(dfName, TokChars[UPropReadMOff[dfPri] + dfI]);
        dfMmi := FindPropMeth(dfCi, dfPri, dfName, False);
        if dfMmi < 0 then Error('default property getter not found: ' + dfName);
        dfMpi := UMthProc_[dfMmi];

        dfIdxHead := -1; dfIdxTail := -1;
        ParsePropIndexArgs(dfIdxHead, dfIdxTail);   { consumes [ .. ] }

        { bug-p-the-default-property-of-an-interface-that-a-call-returned }
        node := MakeAccessorCall(dfCi, dfMmi, dfMpi, node, dfIdxHead);
        tk := Procs[dfMpi].RetType;
        if (tk = tyClass) or (tk = tyRecord) then recId := ProcRetRecId[dfMpi]
        else recId := REC_NONE;
        Continue;
      end;

      { …and an ARRAY-returning CALL at the end of a chain — `TBag.Create.Arr[0]`,
        `obj.Child.Items[i]`. Third copy of the same omission the default-property
        note above describes: a raw AN_INDEX over a call indexes the returned
        HANDLE as though it were the slot holding it, so this printed
        25769803781 (0x600000005 — elements 0 and 1 read as one 8-byte word)
        where the pinned compiler still said IR_UNSUPPORTED. One materialisation
        point serves all three spellings.

        …and AN_CALL_IND now comes with ASTNodeIsCall rather than being excluded:
        see the twin arm earlier in this file for why the exclusion's stated
        reason was false and why it only started costing anything once a
        procedural type's signature row began carrying its array columns.
        compat-pascal-index-a-function-call-result
        bug-p-a-procedural-type-cannot-return-an-array-or-another-procedural-type }
      if ASTNodeIsCall(node) and
         (Integer(ASTIVal[node]) >= 0) and (Integer(ASTIVal[node]) < ProcCount) and
         (ProcRetIsDynArray[ASTIVal[node]] or (ProcRetFixedArrBytes[ASTIVal[node]] > 0)) then
      begin
        ApplyCallResultPtrSuffix(node, Integer(ASTIVal[node]));
        node := CurASTNode;
        tk := LastExprTk;
        recId := ResolveNodeRec(node);
        if (tk <> tyClass) and (tk <> tyRecord) then recId := REC_NONE;
        Continue;
      end;

      Next;
      sub := AllocNode(AN_INDEX);
      ASTLeft[sub] := node;
      ParseExpr;
      ndFlat := ParseNDSubscriptTail(sub, node, ndIsND);
      if ndFlat >= 0 then
        ASTRight[sub] := ndFlat
      else
      begin
        { A single subscript on a fixed N-D array names a whole ROW; scale it to
          that row's first-element flat index, exactly as ParseLValueAST does. }
        if ndIsND then BuildPartialNDRowIndex(sub, CurASTNode)
        else ASTRight[sub] := CurASTNode;
        { `f().a[1, 5]` is `f().a[1][5]` }
        if (CurTok.Kind = tkComma) and PasSourceNow and IsNodeArray(node) then CurTok.Kind := tkLBrack
        else Expect(tkRBrack, ']');
      end;
      { The STORE face of the low bound. This walker minted an AN_INDEX over a
        deref and never subtracted, so `PLo(@lo)^[2] := 55` wrote into lo[4]. }
      { `TP(raw)^[i] := ...` -- indexing a DEREF whose pointee is an ARRAY. The
        alias row deliberately records the ARRAY'S ELEMENT as the pointee kind
        (pasparser_decl.inc's `PArr = ^TArr` arm, so that `p^[i]` yields it), so
        `p^` arrives here tagged tyAnsiString and the string-index rule below
        then made `p^[i]` a CHAR: `TP(raw)^[i] := 'v'` was refused as "cannot
        assign ShortString to Char" for a literal, and for a computed string it
        compiled and stored a handle into an untracked slot -- exit 0, SIGSEGV
        on the read. Ask the array predicate first; it answers for every
        spelling of p and returns the element the alias row is describing.
        bug-a-p-caret-index-is-only-correct-when-the-pointer-is-a-plain-identifier }
      if DerefPtrArrayElem(node, dpsTk, dpsRec, dpsCap) then
        tk := IntToTypeKind(dpsTk)
      { ...and an ARRAY of strings gives a string: `F()[1].names[2]` was typed as
        the Char at 2 and printed one byte of the handle.
        bug-p-an-element-of-a-string-array-field-of-an-indexed-call-result-is-a-char }
      else if ((tk = tyString) or (tk = tyAnsiString) or (PasSourceNow and TypeIsFrozenString(tk))) and (not IsNodeArray(node)) and
              (NodeDynDepth(node) = 0) and not NDRowIsPartial(node) then tk := tyChar
      { `Obj.Prop[i]`, `Obj.Prop^[i]`, a getter that returns a pointer (to a
        pointer): what the pointer points at, as `^` would give
        bug-p-a-subscript-of-a-dereferenced-pointer-to-pointer-cast }
      else if (tk = tyPointer) and (not IsNodeArray(node)) and (NodeDynDepth(node) = 0) and
              (((ASTKind[node] = AN_DEREF) and (ASTSOffset[node] > 0)) or
               ((not PyExprMode) and
                ((ASTKind[node] = AN_CALL) or (ASTKind[node] = AN_VIRTUAL_CALL) or
                 (ASTKind[node] = AN_CLASS_VIRTUAL_CALL) or (ASTKind[node] = AN_INTF_CALL)) and
                (ASTIVal[node] >= 0) and (Procs[ASTIVal[node]].RetType = tyPointer) and
                (ProcRetPtrElemTk[ASTIVal[node]] <> Ord(tyUnknown)))) then
      begin
        ResolveDerefShape(node, tk, recId, dpsCap, dpsTk, dpsRec);
        if (tk <> tyClass) and (tk <> tyRecord) then recId := REC_NONE;
      end;
      ASTTk[sub] := Ord(tk);
      node := RowElemNode(sub, tk, recId);
    end;
  end;
  outTk := tk;
  Result := node;
end;

function PlainVarPath(node: Integer): Boolean;
{ a variable, its fields and elements: evaluating it does nothing else }
begin
  Result := False;
  if node < 0 then Exit;
  case ASTKind[node] of
    AN_IDENT, AN_INT_LIT: Result := True;
    AN_FIELD, AN_PTR_CAST: Result := PlainVarPath(ASTLeft[node]);
    AN_INDEX, AN_BINOP: Result := PlainVarPath(ASTLeft[node]) and PlainVarPath(ASTRight[node]);
  end;
end;

function ParseMetaclassMemberTail(node, mcCi: Integer; var outTk: TTypeKind;
                                  var outRec: Integer; var finished: Boolean): Integer;
{ One member access on a METACLASS VALUE (`class of T`), whatever the receiver is
  spelled as -- NodeMetaclassCi answers that, this answers what may follow it.
  CurTok is on the member NAME, the `.` already eaten by the caller.

  Returns the new node, or -1 having consumed NOTHING when the name is not a
  member this can serve (so a caller with further options can fall through, and
  one without can raise its own diagnostic). `finished` says the chain is
  complete -- the class-reference-operation tail consumes its own suffixes -- as
  opposed to a value the caller may keep applying selectors to.

  There were three copies of this: ParseLValueAST's suffix loop,
  ApplyCallResultPtrSuffix, and pyparser's twin, and the cast-deref chains had
  NONE, which is how `PRec(q)^.cr.Get(3)` came out as a plain AN_FIELD and
  evaluated to the class reference instead of calling the method -- the exact
  shape rtl-generics needs for `PPVmt(Self)^.__ClassRef.GetHashList(...)`.
  One resolver, not a fourth partial copy:
  devdocs/dev/normalise-dont-special-case.md.
  bug-pascal-record-cast-chain-drops-method-call }
var
  fieldName: AnsiString;
  mmi, mpi, mcallNode: Integer;
begin
  Result   := -1;
  finished := False;
  outRec   := REC_NONE;
  if CurTok.Kind <> tkIdent then Exit;
  fieldName := GetTokenStr(TokPos - 1);

  mmi := FindUMethOverloadAhead(mcCi, fieldName, CountCallArgsAhead);
  if mmi < 0 then mmi := FindUMeth(mcCi, fieldName);

  { a real member of that name outranks a class-reference operation }
  if (mmi < 0) and IsClassRefOpName(fieldName) then
  begin
    Next;                            { consume the operation name }
    mcallNode := GenMakeClassRefOp(node, fieldName, outTk);
    if mcallNode < 0 then
      Error('unknown class-reference operation: ' + fieldName);
    Result   := ParseClassRefOpTail(mcallNode, outTk);
    finished := True;
    Exit;
  end;
  { No member of that name anywhere up the chain, but the name is `Create`: that
    is the IMPLICIT root constructor every class inherits from TObject. The
    static `TFoo.Create` spelling has always accepted it; a metaclass receiver
    must too, or the factory idiom works only for classes that happen to declare
    a ctor of their own. bug-a-metaclass-create-needs-a-declared-constructor }
  if (mmi < 0) and CaseEqual(fieldName, 'Create') then
  begin
    Next;                            { consume `Create` }
    Result := BuildMetaclassNew(node, mcCi, -1);
    outTk  := tyClass;
    outRec := REC_UCLASS_BASE + mcCi;
    Exit;
  end;
  { `c.Count`, a class property or class variable through a class reference: one
    for the class and its descendants, so the declared class answers for it. A
    receiver with a call in it would lose that call, so it is still refused.
    feature-p-class-properties-through-a-class-reference }
  if (mmi < 0) and PasSourceNow and PlainVarPath(node) then
  begin
    mpi := FindUProp(mcCi, fieldName);
    if mpi >= 0 then
      if not UPropIsClass[mpi] then mpi := -1;
    if (mpi >= 0) or (FindClassVar(mcCi, fieldName) >= 0) then
    begin
      Next;                          { consume the member name }
      if mpi >= 0 then Result := ParseClassPropAccess(mcCi, mpi, fieldName, TokPos - 2)
      else Result := ParseLValueAST(FindClassVar(mcCi, fieldName), TokPos - 2);
      outTk := IntToTypeKind(ASTTk[Result]);
      if (outTk = tyClass) or (outTk = tyRecord) then outRec := ResolveNodeRec(Result);
      Exit;
    end;
  end;
  if mmi < 0 then Exit;

  { ANY constructor, not just one spelled `Create` -- FPC names them freely, and
    UMthIsCtor is what actually marks one. }
  if UMthIsCtor[mmi] then
  begin
    EnforceMethVis(mmi, fieldName);
    Next;                            { consume the constructor name }
    Result := BuildMetaclassNew(node, mcCi, mmi);
    outTk  := tyClass;
    outRec := REC_UCLASS_BASE + mcCi;
    Exit;
  end;

  { A class method: Self is a real argument, so passing the metaclass VALUE makes
    the dispatch dynamic for free. }
  if UMthIsStatic[mmi] and (UMthProc_[mmi] >= 0) then
  begin
    mpi := UMthProc_[mmi];
    Next;                            { consume the method name }
    GenVirtSlot := UMthVirSlot[mmi];
    Result := GenMakeStaticMethodCall(mpi, node);
    outTk  := Procs[mpi].RetType;
    outRec := ProcRetRecId[mpi];
    if (outTk <> tyClass) and (outTk <> tyRecord) then outRec := REC_NONE;
    Exit;
  end;
  { an INSTANCE method: found, but not callable this way -- -1, caller diagnoses }
end;

function ValueElemSubscripts(sub: Integer; var tk: TTypeKind): Integer;
{ The `[j]..` after an element of a materialised array: one per dynamic level,
  then a character of a managed string element. }
var tmpN: Integer;
begin
  while (CurTok.Kind = tkLBrack) and (NodeDynDepth(sub) > 0) do
  begin
    tmpN := sub;
    sub := AllocNode(AN_INDEX);
    ASTLeft[sub] := tmpN;
    Next;                                 { the next '[' }
    ParseExpr;
    ASTRight[sub] := CurASTNode;
    if CurTok.Kind = tkComma then CurTok.Kind := tkLBrack
    else Expect(tkRBrack, ']');
    ASTTk[sub] := StrValTk(tk);
  end;
  if (CurTok.Kind = tkLBrack) and ((tk = tyAnsiString) or (PasSourceNow and TypeIsFrozenString(tk))) and
     (NodeDynDepth(sub) = 0) and not NDRowIsPartial(sub) then
  begin
    tmpN := sub;
    sub := AllocNode(AN_INDEX);
    ASTLeft[sub] := tmpN;
    Next;
    ParseExpr;
    ASTRight[sub] := CurASTNode;
    Expect(tkRBrack, ']');
    tk := tyChar;
    ASTTk[sub] := Ord(tyChar);
  end;
  Result := sub;
end;

function IndexDynArrayValue(node, elemTk, elemRec, dynDepth, tailRec: Integer;
                            var outTk: TTypeKind): Integer;
{ `<dynamic-array-valued expression>[i]` — and any further suffix. AN_INDEX
  needs an ADDRESSABLE base, and a dyn-array VALUE is a bare heap handle, so the
  value is materialised into a hidden dyn-array temp and the answer is
  `(tmp := value, tmp[i])` as an AN_COMMA — which also evaluates the value
  exactly once.

  Keyed on the node and its element shape (element kind, element rec, `array of`
  depth, and the rec a record/class element's `.field` tail resolves against)
  rather than on a proc row, because the same construct arrives from callers
  that have no proc row: the dynamic-array `Copy(a, i, n)[k]` intrinsic builds
  an AN_DYN_COPY, not a call. One materialisation point, one lifetime story.

  The lifetime is the ordinary one and was measured: an AllocDynArray local in
  the enclosing scope gets the ordinary scope-exit release, and 200k iterations
  of `acc := acc + Make[1]` hold RSS flat.
  compat-pascal-index-a-function-call-result }
var tk: TTypeKind; sub, tmpSym, tmpN, ndD, prevTok: Integer;
begin
    tk := IntToTypeKind(elemTk);
    LastTypeRecId := elemRec;
    ndD := dynDepth;
    if ndD < 1 then ndD := 1;
    { `f()[2]` of an array of string[N] took the N of whatever came before }
    if PasSourceNow and TypeIsFrozenString(tk) then LastTypeStrCap := NodeDynBaseStrCap(node);
    tmpSym := AllocDynArray('', tk, ndD);
    Syms[tmpSym].ElemRecName := elemRec;
    { the element's enumeration, for `writeln(f()[1][0])` }
    if PasSourceNow and ASTNodeIsCall(node) and (ASTIVal[node] >= 0) and (ASTIVal[node] < ProcCount) then
      if ProcRetArrAi[ASTIVal[node]] >= 0 then
        if SemKindMatches(tk, ArrTypeElemEnumId[ProcRetArrAi[ASTIVal[node]]]) then
          SymElemEnumId[tmpSym] := ArrTypeElemEnumId[ProcRetArrAi[ASTIVal[node]]];
    SymSyncTypeRef(tmpSym);
    { the side-effect leg: tmp := call }
    tmpN := AllocNode(AN_IDENT);
    ASTIVal[tmpN] := tmpSym;
    ASTTk[tmpN] := Ord(tk);
    sub := AllocNode(AN_ASSIGN);
    ASTLeft[sub] := tmpN;
    ASTRight[sub] := node;
    node := sub;
    { the value leg: tmp[i] — and then any further suffix, since a dyn array
      of arrays indexes again and a record element selects fields }
    tmpN := AllocNode(AN_IDENT);
    ASTIVal[tmpN] := tmpSym;
    ASTTk[tmpN] := Ord(tk);
    sub := AllocNode(AN_INDEX);
    ASTLeft[sub] := tmpN;
    Next;                                   { the '[' }
    ParseExpr;
    ASTRight[sub] := CurASTNode;
    { `F[i, j]` is `F[i][j]`: the comma stands for the next bracket }
    if CurTok.Kind = tkComma then CurTok.Kind := tkLBrack
    else Expect(tkRBrack, ']');
    ASTTk[sub] := StrValTk(tk);
    { `MakeMat[1][0]` — an `array of array of T` result. A dyn array of dyn
      arrays is indexed one bracket per LEVEL (there is no `[i,j]` spelling for
      it, unlike the fixed arm's N-D temp), so keep taking brackets while
      levels remain. Without this the second `[` was left for the enclosing
      suffix loop, which built a raw AN_INDEX over the AN_COMMA below — a
      value with no address — and the program SEGFAULTED where it had been
      refused.

      The condition asks NodeDynDepth of the node built so far rather than
      counting down a depth taken from the proc row: the two can disagree
      (a result declared through a named `array of T` alias), and the node is
      the one that has to be right. }
    sub := ValueElemSubscripts(sub, tk);
    { A `[` still pending over a value that is no longer an array means the
      temp ran out of levels before the source did — `MakeMat[1][0]` where
      the proc row records depth 1 for an `array of array of T` result. The
      enclosing suffix loop would build a raw AN_INDEX over the AN_COMMA
      below, which has no address, and the program SEGFAULTS. Refuse instead:
      a loud error is what this construct had before, and trading it for a
      crash is the trade this ticket exists to refuse.
      bug-p-a-nested-dynamic-array-result-crashes-however-it-is-reached }
    sub := RowElemNode(sub, tk, tailRec);
    if (tk = tyPointer) and (CurTok.Kind in [tkCaret, tkDot, tkLBrack]) and
       (Syms[tmpSym].PtrElemTk <> tyUnknown) then
      ParseCastPostfixSuffix(sub, tk, tailRec, -1, Syms[tmpSym].PtrElemTk, Syms[tmpSym].PtrElemRec,
                             SymPtrDepth[tmpSym], SymPtrBaseTk[tmpSym], SymPtrBaseRec[tmpSym]);
    if (CurTok.Kind = tkLBrack) and (tk <> tyRecord) and (tk <> tyClass) and
       (ASTKind[sub] <> AN_FIELD) then
      Error('cannot index that deep into an array-returning function result — '
            + 'assign it to a variable first');
    if ((tk = tyRecord) or (tk = tyClass) or (ASTKind[sub] = AN_FIELD)) and (CurTok.Kind in [tkDot, tkLBrack]) then
    begin
      sub := ParseClassRecordSelectors(sub, tailRec, tk);
      if (tk = tyPointer) and (CurTok.Kind = tkCaret) and PasSourceNow then
        ParseCastPostfixSuffix(sub, tk, tailRec, -2, tyUnknown, REC_NONE, 0, Ord(tyUnknown), REC_NONE);
    end;
    prevTok := AllocNode(AN_COMMA);
    ASTLeft[prevTok] := node;
    ASTRight[prevTok] := sub;
    ASTTk[prevTok] := StrValTk(tk);
    node := prevTok;
    tk := IntToTypeKind(StrValTk(tk));
  outTk := tk;
  Result := node;
end;

function CallsReturnedRoutine(node: Integer): Boolean;
{ `o.Handler()(5)`: a second argument list after a call calls the routine it
  returned. Asked once after every factor and statement, for the receivers
  whose own selector loop knows only `.`, `[` and `^`: a method call was
  refused in an expression, and as a statement `(5)` was a statement of its own.
  bug-p-calling-the-routine-a-method-returns }
begin
  Result := False;
  if PyExprMode or (CurTok.Kind <> tkLParen) or not ASTNodeIsCall(node) then Exit;
  { `l.Handlers[0](5)`, `l.Handler(5)`: the getter of a property is a call that
    ends in a bracket or a name
    bug-p-calling-the-routine-a-property-getter-returns }
  if (TokPos < 2) or not (Tokens[TokPos - 2].Kind in [tkRParen, tkRBrack, tkIdent]) then Exit;
  if (ASTIVal[node] < 0) or (ASTIVal[node] >= ProcCount) then Exit;
  if (ProcRetProcSig[ASTIVal[node]] < 0) or (ProcRetProcSig[ASTIVal[node]] >= ProcCount) then Exit;
  ApplyCallResultPtrSuffix(node, Integer(ASTIVal[node]));
  Result := True;
end;

procedure ApplyCallResultPtrSuffix(node, procIdx: Integer);
var tk: TTypeKind; elemTk, elemRec, recId, sub, prevTok, tmpN: Integer; fieldName: AnsiString;
    mcCi, mcallNode: Integer; mcFin: Boolean;
    arrAi, tmpSym, ndD, nIdx: Integer; isND: Boolean;
    ndims, ndSaveD: Integer;
    idxSave: array[0..MAX_ARR_DIMS-1] of Integer;
    remDepth, ptrBaseTk, ptrBaseRec: Integer;  { the RESULT's pointer shape — now the walker's seed }
begin
  tk := Procs[procIdx].RetType;
  recId := REC_NONE;
  elemTk := ProcRetPtrElemTk[procIdx];
  elemRec := ProcRetPtrElemRec[procIdx];
  { The returned pointer's remaining levels and ultimate base, so a `^PChar`
    RESULT walks like a `^PChar` variable. Zero means "the declaration recorded
    no depth" -- the C fn-pointer signature path still does not -- and every arm
    below then keeps its old immediate-pointee behaviour.
    bug-p-dereferencing-a-function-result-of-pointer-to-pchar-loses-the-shape }
  remDepth := ProcRetPtrDepth[procIdx];
  ptrBaseTk := ProcRetPtrBaseTk[procIdx];
  ptrBaseRec := ProcRetPtrBaseRec[procIdx];

  { `Mk[1]`, Mk a function that returns a variant array }
  if PasVariantSubscript(node, tk) then
  begin
    while PasVariantSubscript(node, tyVariant) do ;
    CurASTNode := node;
    LastExprTk := tyVariant;
    Exit;
  end;

  { CALLING WHAT THE CALL RETURNED -- `fo()(41)` for `TOuter = function: TInner`,
    and `MkOuter()(41)`, the direct spelling of the same thing. fpc 3.2.2 answers
    42 for both; pxx refused both with `expected ')' before '('`.

    THE SUFFIX SET WAS A CLOSED-WORLD CLAIM AND `(` WAS THE MEMBER NOBODY LISTED.
    `.`, `[` and `^` are what you can do to a returned VALUE; `(` is what you can
    do to a returned ROUTINE. It needs no materialisation at all -- the result IS
    the code address, so it is the callee node of one more indirect call, and
    `f()()()` falls out because BuildIndirectCallAST comes back here.

    HERE, not at the callers, and that is the whole point of this procedure: the
    ticket recorded `MkOuter()(41)` as a DIRECT-call CONTROL that already worked,
    and the control row is what proved it did not. One arm in the one
    materialisation point fixes the direct and the indirect spelling together;
    an arm at BuildIndirectCallAST would have greened the ticket's own repro and
    left its control red, which is the shape of a one-site fix wearing a full
    green.

    ProcRetProcSig is the fact this asks, and it was already filled on a
    procedural type's signature row -- the READER was missing, not the column. A
    `procedure of object` result is a 16-byte {Code,Data} record, so the inner
    call takes the method-pointer shape by the same test its callers use.
    bug-p-a-procedural-type-cannot-return-an-array-or-another-procedural-type }
  if (CurTok.Kind = tkLParen) and (procIdx >= 0) and (procIdx < ProcCount) and
     (ProcRetProcSig[procIdx] >= 0) and (ProcRetProcSig[procIdx] < ProcCount) then
  begin
    CurASTNode := BuildIndirectCallAST(node, ProcRetProcSig[procIdx],
                                       Procs[procIdx].RetType = tyRecord);
    LastExprTk := IntToTypeKind(ASTTk[CurASTNode]);
    Exit;
  end;

  { A METACLASS-returning function is a RECEIVER, not a pointer whose fields you
    walk: `Give.Kind`, `Give.ClassName`, `Give.Create`. The pointer walk below
    would build an AN_FIELD over a class reference — which lowering cannot
    lower, so the user saw `IR_UNSUPPORTED ... would miscompile` rather than a
    diagnostic. Same three member kinds ParseLValueAST's metaclass arm handles,
    through the same builders; NodeMetaclassCi is the shared test.
    bug-a-a-metaclass-returned-from-a-function-is-not-a-receiver }
  mcCi := NodeMetaclassCi(node);
  if (mcCi >= 0) and (CurTok.Kind = tkDot) then
  begin
    Next;
    if CurTok.Kind <> tkIdent then Error('expected member name after .');
    prevTok := TokPos - 1;
    fieldName := GetTokenStr(prevTok);
    mcallNode := ParseMetaclassMemberTail(node, mcCi, tk, recId, mcFin);
    if mcallNode < 0 then
    begin
      if FindUMeth(mcCi, fieldName) >= 0 then
        Error('an INSTANCE method cannot be called through a class reference: '
              + fieldName);
      Error('unknown member on a class reference: ' + fieldName);
    end;
    if (not mcFin) and (CurTok.Kind = tkDot) and (recId >= REC_UCLASS_BASE) then
      mcallNode := ParseClassRecordSelectors(mcallNode, recId, tk);
    CurASTNode := mcallNode;
    LastExprTk := tk;
    Exit;
  end;

  { ..not for `G[1]`, G a function that returns an ARRAY of pointers
    bug-p-an-element-of-a-returned-array-of-pointers-is-the-pointee }
  if (tk = tyPointer) and (elemTk <> Ord(tyUnknown)) and
     not ((CurTok.Kind = tkLBrack) and
          (ProcRetIsDynArray[procIdx] or (ProcRetFixedArrBytes[procIdx] > 0))) then
  begin
    { ONE POSTFIX WALKER. This loop and ParseCastPostfixSuffix had the same
      three arms and the same terminator set, and every arm the cast one gained
      -- FindDefaultProp on `[`, the frozen-string element, the metaclass member
      tail, ResolveDerefShape after the walk has moved off the opener -- this one
      had to be given by hand or went without. Two of them it never got, and the
      call/variable differential is red on exactly those two rows.

      The seed is what made the merge possible: `aliasIdx < 0` already meant "no
      alias row, the caller knows the answer", and widening that answer from a
      PAIR to a SHAPE (levels + ultimate base) is precisely the ProcRetPtrDepth
      triple this loop carried privately.

      The two helpers only this loop called are not lost:
        - DerefPtrArrayElemPtr re-aimed the running elem/depth after `f()^[i]`
          so a following `^` was right. The cast loop reaches the same answer a
          different way -- its `[` arm sets pcMovedOff, so the next `^` asks
          ResolveDerefShape instead of the opener's constants. Measured on the
          exact `^array of PInteger` shape: call, variable and cast routes all
          print 10 20 against fpc's 10 20.
        - RequireRecMember could not fire. The escape guard three lines above it
          is its exact negation on the same recId and the same token -- proved
          with a reach canary and a fire canary: the valid-field control reaches
          the site twice (peek=a name=a, peek=b name=b), and `GetP^.nosuchfield`
          reaches the GUARD and never the site, refused by
          ParseClassRecordSelectors with the same wording.
      refactor-p-three-hand-rolled-postfix-loops }
    ParseCastPostfixSuffix(node, tk, recId, -1,
                           IntToTypeKind(elemTk), elemRec,
                           remDepth, ptrBaseTk, ptrBaseRec);
  end
  else if (tk = tyPointer) and (CurTok.Kind = tkCaret) then
  begin
    { Deref of an UNTYPED-pointer-returning call: `f(args)^` — legal where
      only the ADDRESS matters (untyped var/const args: blcksock's
      `Move(..., IncPoint(Buffer, rl)^, l)`). No pointee type, so model the
      deref as a Byte lvalue, same as the Pointer(expr)^ untyped deref. }
    Next;
    sub := AllocNode(AN_DEREF);
    ASTLeft[sub] := node;
    ASTTk[sub] := Ord(tyUInt8);
    node := sub;
    tk := tyUInt8;
  end
  else if PyExprMode and (tk = tyAnsiString) and (CurTok.Kind = tkLBrack) then
    { NilPy indexes a str-returning call the same way it indexes a NAMED str:
      0-based, negative from the end, and slices allowed. The BODY is the NilPy
      frontend's and lives in pyparser.inc; only the arm that selects it is
      shared, and it selects on nothing but PyExprMode and two shared token
      facts. First worked example of the region carve --
      refactor-a-carve-the-nilpy-arms-out-of-the-shared-pascal-argument-loops. }
    FrontendStrCallResultSuffix(node, tk)
  else if (tk = tyAnsiString) and (CurTok.Kind = tkLBrack) and
          not (ProcRetIsDynArray[procIdx] or (ProcRetFixedArrBytes[procIdx] > 0)) then
  begin
    { The SAME exclusion the tyClass/tyRecord arm below carries, and for the same
      reason: Procs[].RetType is the ELEMENT kind, so `function FS: array[0..2]
      of AnsiString` reads as tyAnsiString here and `FS[0]` took the
      index-a-string-VALUE path -- materialising the whole array into an
      AnsiString temp and indexing it 1-based by the byte. It answered Length 1
      and one garbage character where FPC answers the string that was assigned.
      What decides the arm is whether the RESULT is an array, not what its
      elements happen to be.

      The record arm grew this guard and its AnsiString sibling did not, which
      is the double case normalise-dont-special-case.md names: an array of
      RECORDS was already excluded here by hand, an array of STRINGS was not.
      Excluding it hands the call to the fixed/dyn-array arm below, which
      materialises a SHAPED temp and gets the N-D spelling for free.
      bug-a-indexing-a-function-result-that-is-an-array-of-managed-strings-yields-garbage }
    node := GenMakeStringValueIndex(node);
    tk := tyChar;
  end
  else if (tk in [tyString, tyShortString, tyFixedString]) and (CurTok.Kind = tkLBrack) and
          not (ProcRetIsDynArray[procIdx] or (ProcRetFixedArrBytes[procIdx] > 0)) then
  begin
    { The FROZEN sibling of the arm above: `g(x)[1]` on a ShortString-returning
      call reached the statement parser as a stray `[` ("a statement cannot
      start with '['"), FPC widestr.pas:201 `getascii(c, map)[1]`. Same
      materialise-and-index, into a frozen temp. Excluded for array results for
      the reason the arm above gives.
      bug-p-indexing-a-shortstring-function-result-does-not-parse }
    node := GenMakeStringValueIndexAs(node, tyString);
    tk := tyChar;
  end
  else if ((tk = tyClass) or (tk = tyRecord)) and (CurTok.Kind in [tkDot, tkLBrack]) and
          not ((CurTok.Kind = tkLBrack) and
               (ProcRetIsDynArray[procIdx] or (ProcRetFixedArrBytes[procIdx] > 0))) then
    { Member access on a class/record-returning call result: f(args).field[…].
      An ARRAY-of-record result reaching a `[` is NOT this case and is excluded:
      Procs[].RetType carries the ELEMENT kind, so `MkR[1].a` used to read as a
      record here by accident. It happened to work 1-D and could not work N-D --
      this arm consumes one subscript, so `MkR2[i,j].a` died as `unexpected
      token`. What decides the arm is whether the RESULT is an array, not what
      its elements happen to be; the element kind is then just the tail the
      shared arm hands back to these same selectors. }
  begin
    node := ParseClassRecordSelectors(node, ProcRetRecId[procIdx], tk);
    { `f().p^` bug-p-a-pointer-field-of-a-call-result-cannot-be-dereferenced }
    if (tk = tyPointer) and (CurTok.Kind = tkCaret) and PasSourceNow then
    begin
      recId := ResolveNodeRec(node);
      ParseCastPostfixSuffix(node, tk, recId, -2, tyUnknown, REC_NONE, 0, Ord(tyUnknown), REC_NONE);
    end;
  end
  else if ((ProcRetFixedArrBytes[procIdx] > 0) or ProcRetIsDynArray[procIdx]) and
          (CurTok.Kind = tkLBrack) then
    { Indexing an ARRAY-returning call directly, `MkArr[1]`, when the element is
      not a record. The record-element spelling arrives through the arm above
      (Procs[].RetType is the ELEMENT kind, so an array OF RECORDS reads as
      tyRecord there) and works; this one has no addressable base to index —
      lowering answers IR_UNSUPPORTED — and reached the statement parser as a
      stray `[`, i.e. `unexpected token` pointing at the wrong place.
      Say what is actually unsupported instead. Making it WORK means
      materialising the result into a hidden temp shaped like the array and
      indexing that, the way the AnsiString arm above already does with
      AN_COMMA — which also brings the N-D spelling `MkArr2[i,j]` with it,
      since a shaped temp carries the dim spans.
      bug-a-indexing-a-function-call-result-drops-the-field-selector }
  begin
    { Index a FIXED-array-returning call directly: `MkArr[i]`, `MkArr2[i,j]`.
      Same move as the AnsiString arm above -- AN_INDEX needs an ADDRESSABLE
      base, so materialise the result into a hidden temp and yield
      `(tmp := call, tmp[i])` via AN_COMMA, which also evaluates the call
      exactly once.

      The temp is SHAPED like the array rather than merely sized like it:
      AllocArray over the type's flattened bounds plus the SymArrNDims /
      SymArrDimLo / SymArrDimSpan stamp, exactly as the callee's own Result
      slot is built. That is what makes NodeArrNDInfo recognise it below, so
      the N-D spelling comes for free instead of needing an arm of its own --
      and it is why this needed ProcRetArrAi: ProcRetFixedArrBytes is a byte
      count, which can size a temp but cannot shape one.

      DYNAMIC-array results are still refused. The ticket's open question: a dyn
      result is a heap handle with an ownership story, not a value copied into a
      temp, so the temp would have to own its reference and release at scope
      exit. Refusing beats guessing at a lifetime.
      feature-a-index-an-array-returning-call-directly
      compat-pascal-index-a-function-call-result }
    { A DYNAMIC-array result is still refused, and the reason is now MEASURED
      rather than assumed. The temp itself is fine: AllocDynArray in the
      enclosing scope gets the ordinary dyn-array release (200k iterations of
      `acc := acc + Make[1]` hold RSS flat at 264kB). What is not fine is the
      OTHER end -- IRLowerAddress must answer the address of a SLOT HOLDING the
      handle, and a dyn-array call's IR value is the handle itself. Letting that
      call through the aggregate arm there makes the index path read the handle
      as if it were the slot: `TBag.Create.Arr[0]` printed 25769803781, which is
      0x600000005 -- elements 0 and 1 as one 8-byte word. A SILENT wrong value
      where there had been a loud refusal.
      Materialising a temp inside IRLowerAddress fixes both spellings and leaks
      one array per call, because that temp has no owner and no scope. The real
      shape is to route every call-result suffix through THIS procedure so there
      is one materialisation point with one lifetime story -- the ~20 mcallNode
      sites in ParseFactorCore each index a call node on their own today, which
      is also why `b.Arr[1]` is refused by the PINNED compiler despite the
      ticket recording it as working.
      Banked in compat-pascal-index-a-function-call-result with the measurement. }
    if ProcRetIsDynArray[procIdx] then
    begin
      { …and the DYNAMIC result, which the note above banked as open. The move
        itself lives in IndexDynArrayValue: it is keyed on the NODE and its
        element shape, not on a procIdx, because the same construct arrives from
        places that have no proc row at all (the dynamic-array `Copy(a, i, n)[k]`
        intrinsic is one). Everything the two callers do not share is in the
        four shape arguments. }
      nIdx := ProcRetElemRec[procIdx];
      if nIdx = REC_NONE then nIdx := ProcRetRecId[procIdx];
      tk := ProcRetElemTk[procIdx];
      LastTypeRecId := ProcRetElemRec[procIdx];
      ndD := ProcRetElemRec[procIdx];
      if (ProcRetArrAi[procIdx] >= 0) and (ArrTypeElemRowLen[ProcRetArrAi[procIdx]] > 0) then
      begin
        { `function F: TDR` -- the temp holds the rows in their record form }
        tk := tyRecord;
        ndD := ArrTypeElemWrap[ProcRetArrAi[procIdx]];
        nIdx := ndD;
      end;
      if (tk = tyPointer) and (ProcRetArrAi[procIdx] >= 0) then
        LoadPointeeFromArrType(ProcRetArrAi[procIdx]);
      node := IndexDynArrayValue(node, Ord(tk), ndD,
                                 ProcRetDynDepth[procIdx], nIdx, tk);
      if ProcRetArrAi[procIdx] >= 0 then
        CallProcValueSuffix(node, tk, ArrTypeElemProcSig[ProcRetArrAi[procIdx]]);
      CurASTNode := node;
      LastExprTk := tk;
      Exit;
    end;
    if ProcRetArrAi[procIdx] < 0 then
      Error('cannot index the result of an array-returning function directly — '
            + 'assign it to a variable first');
    arrAi := ProcRetArrAi[procIdx];
    { Take the element type from the ArrType entry, NOT from Procs[].RetType.
      They usually agree -- RetType IS the element kind for an array result --
      but the alias is the authority on a FROZEN-STRING element's width, and
      going through RetType lost it: `array[0..2] of string[8]` indexed off the
      call printed 3, the length byte, where FPC prints `mid`. Same source the
      variable-declaration path reads for exactly this reason. }
    tk := IntToTypeKind(ArrTypeElemTk[arrAi]);
    LastTypeRecId := ArrTypeElemRec[arrAi];
    LoadPointeeFromArrType(arrAi);
    if (tk = tyFixedString) or (tk = tyShortString) then
      LastTypeStrCap := ArrTypeElemStrCap[arrAi];
      if ArrTypeStrElemTk[arrAi] <> 0 then
        LastTypeStrElemTk := IntToTypeKind(ArrTypeStrElemTk[arrAi]);
    LastTypeElemDynDepth := ArrTypeElemDynDepth[arrAi];
    tmpSym := AllocArray('', tk, ArrTypeLo[arrAi], ArrTypeHi[arrAi]);
    LastTypeElemDynDepth := 0;
    SymElemProcSig[tmpSym] := ArrTypeElemProcSig[arrAi];
    if SemKindMatches(tk, ArrTypeElemEnumId[arrAi]) then SymElemEnumId[tmpSym] := ArrTypeElemEnumId[arrAi];
    if ArrTypeNDims[arrAi] >= 2 then
    begin
      SymArrNDims[tmpSym] := ArrTypeNDims[arrAi];
      for ndD := 0 to ArrTypeNDims[arrAi] - 1 do
      begin
        SymArrDimLo[tmpSym * MAX_ARR_DIMS + ndD]   := ArrTypeDimLo[arrAi * MAX_ARR_DIMS + ndD];
        SymArrDimSpan[tmpSym * MAX_ARR_DIMS + ndD] := ArrTypeDimSpan[arrAi * MAX_ARR_DIMS + ndD];
      end;
    end;
    SymSyncTypeRef(tmpSym);
    { the side-effect leg: tmp := call }
    tmpN := AllocNode(AN_IDENT);
    ASTIVal[tmpN] := tmpSym;
    ASTTk[tmpN] := Ord(tk);
    sub := AllocNode(AN_ASSIGN);
    ASTLeft[sub] := tmpN;
    ASTRight[sub] := node;
    node := sub;
    { the value leg: tmp[i] / tmp[i,j] / tmp[i][j] }
    tmpN := AllocNode(AN_IDENT);
    ASTIVal[tmpN] := tmpSym;
    ASTTk[tmpN] := Ord(tk);
    sub := AllocNode(AN_INDEX);
    ASTLeft[sub] := tmpN;
    Next;                                   { the '[' }
    ParseExpr;
    isND := NodeArrNDInfo(tmpN);
    ndims := NDInfoNDims;   { LOCAL rank -- see NDRePrime }
    if isND and (CurTok.Kind in [tkComma, tkRBrack]) then
    begin
      { m[i, j], m[i][j], m[i, j][k]: as many as there are; fewer than the
        dimensions make a row }
      idxSave[0] := CurASTNode; nIdx := 1;
      repeat
        while (CurTok.Kind = tkComma) and ((nIdx < ndims) or (ArrTypeElemDynDepth[arrAi] = 0)) do
        begin
          Next;
          if nIdx >= ndims then Error('too many subscripts for array');
          ParseExpr; idxSave[nIdx] := CurASTNode; Inc(nIdx);
        end;
        if CurTok.Kind = tkComma then begin CurTok.Kind := tkLBrack; break; end;   { `f[1][5, 0]` }
        Expect(tkRBrack, ']');
        if (CurTok.Kind <> tkLBrack) or (nIdx >= ndims) then break;
        Next;
        ParseExpr; idxSave[nIdx] := CurASTNode; Inc(nIdx);
      until False;
      NDRePrime(tmpN);
      for ndSaveD := 0 to nIdx - 1 do NDIdxNode[ndSaveD] := idxSave[ndSaveD];
      if nIdx < ndims then ndD := BuildPartialNDIndex(sub, nIdx)
      else ASTRight[sub] := BuildFlatNDIndex(nIdx);
    end
    else
    begin
      ASTRight[sub] := CurASTNode;
      if (CurTok.Kind = tkComma) and (ArrTypeElemDynDepth[arrAi] > 0) then CurTok.Kind := tkLBrack
      else Expect(tkRBrack, ']');
    end;
    { StrValTk, not Ord: a frozen string's STORAGE kind is tyFixedString and its
      VALUE kind is tyString -- the layouts are identical and only the slot size
      differs, so every `= tyString` value check downstream keys on the latter.
      Tagged with the storage kind, `MkStr[1]` on an `array[0..2] of string[8]`
      printed 3, its length word, where FPC prints `mid`: a SILENT wrong value,
      strictly worse than the refusal this arm replaced. }
    ASTTk[sub] := StrValTk(tk);
    sub := ValueElemSubscripts(sub, tk);
    recId := ArrTypeElemRec[arrAi];
    if PasSourceNow then sub := RowElemNode(sub, tk, recId);   { `f()[6][1][1]`, elements that are arrays of rows }
    { A RECORD/CLASS element continues into the ordinary selector walk --
      `MkR[1].a`, `MkR2[i,j].a.b`. On `sub` and not on the AN_COMMA below,
      because a field selector needs an ADDRESSABLE base and `tmp[i]` is one
      while the comma's yielded value is not. This is the whole reason the
      record spelling gets no arm of its own any more. }
    if ((tk = tyRecord) or (tk = tyClass) or (ASTKind[sub] = AN_FIELD)) and (CurTok.Kind in [tkDot, tkLBrack]) then
    begin
      nIdx := recId;
      if (nIdx = REC_NONE) and (ASTKind[sub] <> AN_FIELD) then nIdx := ProcRetRecId[procIdx];
      sub := ParseClassRecordSelectors(sub, nIdx, tk);
      if (tk = tyPointer) and (CurTok.Kind = tkCaret) and PasSourceNow then
        ParseCastPostfixSuffix(sub, tk, recId, -2, tyUnknown, REC_NONE, 0, Ord(tyUnknown), REC_NONE);
    end
    else if (tk = tyPointer) and (CurTok.Kind in [tkCaret, tkDot, tkLBrack]) and
       (Syms[tmpSym].PtrElemTk <> tyUnknown) then
      ParseCastPostfixSuffix(sub, tk, recId, -1, Syms[tmpSym].PtrElemTk, Syms[tmpSym].PtrElemRec,
                             SymPtrDepth[tmpSym], SymPtrBaseTk[tmpSym], SymPtrBaseRec[tmpSym]);
    prevTok := AllocNode(AN_COMMA);
    ASTLeft[prevTok] := node;
    ASTRight[prevTok] := sub;
    ASTTk[prevTok] := StrValTk(tk);
    node := prevTok;
    tk := IntToTypeKind(StrValTk(tk));
    CallProcValueSuffix(node, tk, ArrTypeElemProcSig[arrAi]);
  end;
  CurASTNode := node;
  LastExprTk := tk;
end;

{ Index a string VALUE — something with no addressable base: a call result
  (`UpperCase(s)[2]`), a parenthesised expression (`(a + b)[3]`), a literal
  (`'hello'[1]`). AN_INDEX needs an address, so materialise the value into a
  hidden temp and yield `(tmp := value, tmp[i])` via AN_COMMA
  (evaluate-left-yield-right), which also evaluates the value exactly once.

  On entry CurTok is the `[`; on exit the `]` is consumed. Returns a node of
  type tyChar.

  Extracted so the call-result arm and the grouped-expression arm cannot drift:
  the grouped arm used to build a RAW AN_INDEX over the string, which compiled
  and then SEGFAULTED at run time (`(s)[3]`) because the base it indexed was the
  string handle rather than a slot holding one.
  bug-a-indexing-a-parenthesised-string-compiles-and-segfaults }
{ True when `(node)[i]` means "the i'th CHARACTER of a string value" rather than
  "the i'th ELEMENT of an array".

  ASTTk alone cannot tell them apart: an array node carries its ELEMENT kind, so
  an `array of AnsiString` and a plain AnsiString both read tyAnsiString there.
  Testing the tag alone sent `(sa)[2]` — indexing an array of strings — down the
  materialise-into-a-string-temp path and yielded the wrong value. The symbol is
  what actually knows, so an identifier is asked; every other node kind that can
  reach here with a string tag is a string VALUE (a literal, a concatenation, a
  call result, an element already selected out of an array).
  bug-a-indexing-a-parenthesised-string-compiles-and-segfaults }
function NodeIsIndexableStringValue(n: Integer): Boolean;
var fRec: Integer;
begin
  Result := False;
  if n < 0 then Exit;
  { every string flavour, not just tyAnsiString: a parenthesised LITERAL is
    tagged tyString and a ShortString variable tyShortString, and both used to
    fall through to the array path — `('hello')[2]` printed a chunk of the data
    segment and `(ss)[2]` printed nothing. Materialising through an AnsiString
    temp is correct for all of them, and one path beats three. }
  if not (IntToTypeKind(ASTTk[n]) in
          [tyAnsiString, tyString, tyShortString, tyFixedString]) then Exit;
  if (ASTKind[n] = AN_IDENT) and (ASTIVal[n] >= 0) and
     (ASTIVal[n] < SymCount) and Syms[ASTIVal[n]].IsArray then Exit;
  { …and a record FIELD the same way: `(r.sa)[2]` selects an array element and
    `(r.s)[2]` a character, and again only the declaration knows which. The
    field is identified by its source span, which is how codegen re-resolves it
    too, so this asks the same question the same way. }
  if ASTKind[n] = AN_FIELD then
  begin
    fRec := ResolveNodeRec(ASTLeft[n]);
    if (fRec >= REC_UCLASS_BASE) and
       RecFieldIsArray(fRec, GetTokenStrFromRaw(ASTSOffset[n], ASTSLen[n])) then Exit;
  end;
  Result := True;
end;

function GenMakeStringValueIndex(valNode: Integer): Integer;
begin
  Result := GenMakeStringValueIndexAs(valNode, tyAnsiString);
end;

function GenMakeStringValueIndexAs(valNode: Integer; tmpTk: TTypeKind): Integer;
{ `(tmp := value, tmp[i])`, the temp of kind tmpTk: tyAnsiString for a managed
  string value, tyString (frozen, cap 255) for a ShortString one, so `[0]` reads
  the length byte as fpc's does rather than a managed string's out-of-range
  byte. bug-p-indexing-a-shortstring-function-result-does-not-parse }
var tmpSym, tmpN, asgn, idx, comma: Integer;
begin
  Next;                                      { consume '[' }
  tmpSym := AllocVar('', tmpTk);             { hidden temp (sym idx) }
  tmpN := AllocNode(AN_IDENT);
  ASTIVal[tmpN] := tmpSym;
  ASTTk[tmpN] := Ord(tmpTk);
  asgn := AllocNode(AN_ASSIGN);
  ASTLeft[asgn] := tmpN;
  ASTRight[asgn] := valNode;                 { the side-effect leg }
  tmpN := AllocNode(AN_IDENT);
  ASTIVal[tmpN] := tmpSym;
  ASTTk[tmpN] := Ord(tmpTk);
  idx := AllocNode(AN_INDEX);
  ASTLeft[idx] := tmpN;
  ParseExpr;
  ASTRight[idx] := CurASTNode;
  Expect(tkRBrack, ']');
  ASTTk[idx] := Ord(tyChar);
  comma := AllocNode(AN_COMMA);
  ASTLeft[comma] := asgn;
  ASTRight[comma] := idx;
  ASTTk[comma] := Ord(tyChar);
  Result := comma;
end;

function ParseProcVarCallAST(calleeSym, sigPi: Integer): Integer;
{ Parse an indirect call `v(args)` through a procedural-type variable. CurTok is
  the variable identifier; consume it and the argument list. Builds AN_CALL_IND
  whose callee value (ASTRight) is the proc-var and whose ASTIVal is the signature
  proc index (marshalling + return type). A method-pointer var is a 16-byte
  {Code,Data} record (TypeKind tyRecord): ASTSLen[node]=1 flags it so lowering
  injects Self (Data) and calls Code. }
var node, calleeNode, argsHead, nArgs: Integer; isMethod: Boolean;
begin
  isMethod := (Syms[calleeSym].TypeKind = tyRecord);
  Next;                                  { consume the variable name }
  calleeNode := AllocNode(AN_IDENT);
  ASTIVal[calleeNode] := calleeSym;
  if isMethod then ASTTk[calleeNode] := Ord(tyRecord)
  else ASTTk[calleeNode] := Ord(tyPointer);
  node := BuildIndirectCallAST(calleeNode, sigPi, isMethod);
  { read back off the node the helper built -- the arity is the signature's,
    which the helper has already checked }
  argsHead := ASTLeft[node];
  nArgs := Procs[sigPi].ParamCount;
  { NilPy: the value in a `Callable[...]` parameter may be a lambda or a closure
    — a heap OBJECT, not a code address — and the typed indirect call above
    jumps straight into it. Branch at run time; a compiled def keeps this exact
    path (bug-nilpy-callable-annotated-param-segfaults-on-a-heap-callable). }
  if PyExprMode and (not isMethod) and (Procs[sigPi].RetType = tyVariant) then
    node := PyWrapHeapCallableCall(calleeNode, argsHead, nArgs, node);
  Result := node;
end;

{ {$mode delphi} bare proc-value as a call argument: an identifier naming a
  routine (not a variable) that CANNOT be a value-producing call in this position
  -- a procedure, or a function that takes parameters -- standing alone as the
  whole argument (the next token closes/separates it) is that routine's address
  (@-optional). Paramless functions are deliberately NOT taken here: they parse
  as a call (call-first precedence) and only fall back to @F via
  MatchCallDelphiProcAddr. Returns an AN_PROCADDR node and consumes the name, or
  -1 with nothing consumed. }
function ProcIsAConstructor(pi: Integer): Boolean;
{ `Take(TFoo.Create)` makes an object, also in mode delphi }
var m: Integer;
begin
  Result := False;
  for m := 0 to UMthCount - 1 do
    if (UMthProc_[m] = pi) and UMthIsCtor[m] then
    begin
      Result := True;
      Exit;
    end;
end;

function TryDelphiBareProcArg: Integer;
var pi, node: Integer;
    rsym, rci, rmmi, mpi, opNode: Integer;
begin
  Result := -1;
  if not DelphiMode then Exit;
  if CurTok.Kind <> tkIdent then Exit;
  { `obj.Meth` whose method cannot be a value here: it is the method reference }
  if Tokens[TokPos].Kind = tkDot then
  begin
    if TryStaticMethodValue then
    begin
      Result := CurASTNode;
      Exit;
    end;
    rmmi := LastDotOfDesignator(TokPos - 1);
    if (rmmi < TokPos) or not (Tokens[rmmi + 2].Kind in [tkComma, tkRParen]) or
       not IsMethodNameTokAt(rmmi + 1) then Exit;
    rsym := TokPos;
    node := TryParseParenlessMethodRef;
    if node < 0 then Exit;
    mpi := Integer(ASTIVal[node]);
    if ProcIsAConstructor(mpi) or Procs[mpi].IsFunc and
       ((Procs[mpi].ParamCount <= 1) or ProcParamHasDefault[mpi * MAX_PROC_PARAMS + 1]) then
    begin
      TokPos := rsym - 1;
      Next;
      Exit;
    end;
    LastExprTk := tyRecord;
    Result := node;
    Exit;
  end;
  if not (Tokens[TokPos].Kind in [tkComma, tkRParen]) then Exit;
  if WithStackDepth > 0 then
  begin
    { a method of the operand of a `with`; the tests of the Self arm below }
    opNode := WithOperandOfMethod(CurTok.SVal, rmmi);
    if opNode >= 0 then
    begin
      mpi := UMthProc_[rmmi];
      if ProcIsAConstructor(mpi) or Procs[mpi].IsFunc and
         ((Procs[mpi].ParamCount <= 1) or ProcParamHasDefault[mpi * MAX_PROC_PARAMS + 1]) then Exit;
      node := TryParseParenlessMethodRef;
      if node >= 0 then LastExprTk := tyRecord;
      Result := node;
      Exit;
    end;
    if WithScopeTakesName(CurTok.SVal) then Exit;
  end;
  if FindSym(CurTok.SVal) >= 0 then Exit;
  pi := FindProc(CurTok.SVal);
  { NO FREE ROUTINE OF THAT NAME -- inside a method body it may still be one of
    the class's OWN methods, `Take(HashIt)`. FindProc sees free routines only,
    so before this arm existed the reference reading was never reached at all
    and the name fell through to call-first precedence: `HashIt` was CALLED and
    its LongInt result offered to a method-pointer parameter, which is the
    reported `no overload of Take matches these arguments / (LongInt)`.

    The receiver is the implicit `Self`, resolved exactly as
    TryParseParenlessMethodRef's no-receiver arm resolves it, and the node built
    here is that arm's node: AN_METHODREF, tyRecord, with ASTRight carrying the
    virtual slot. ASTRight is load-bearing rather than decorative -- omit it and
    a VIRTUAL method binds the base instead of the override, which no repro in
    the ticket exercises and which no diagnostic would catch.

    PARAMCOUNT IS OFF BY ONE FROM THE FREE-ROUTINE TESTS ABOVE, because
    Params[0] of a method is the implicit Self. So "paramless" is ParamCount = 1
    and the defaults probe reads slot 1. Reading slot 0 here asks whether SELF
    has a default -- always false, and false in the direction that silently
    takes an address where Delphi would have called.
    bug-p-a-bare-method-name-in-argument-position-is-called-instead-of-referenced }
  if pi < 0 then
  begin
    rsym := FindSym('Self');
    if rsym < 0 then Exit;
    if Syms[rsym].RecName < REC_UCLASS_BASE then Exit;
    if UClsIsRecord[Syms[rsym].RecName - REC_UCLASS_BASE] then Exit;
    rci := Syms[rsym].RecName - REC_UCLASS_BASE;
    rmmi := FindUMeth(rci, CurTok.SVal);
    if rmmi < 0 then Exit;
    mpi := UMthProc_[rmmi];
    if mpi < 0 then Exit;
    if Procs[mpi].IsFunc and (Procs[mpi].ParamCount = 1) then Exit;
    if Procs[mpi].IsFunc and (Procs[mpi].ParamCount > 1) and
       ProcParamHasDefault[mpi * MAX_PROC_PARAMS + 1] then Exit;
    opNode := AllocNode(AN_IDENT);
    ASTIVal[opNode] := rsym;
    ASTTk[opNode] := Ord(tyClass);
    node := AllocNode(AN_METHODREF);
    ASTIVal[node] := mpi;
    ASTLeft[node] := opNode;
    ASTRight[node] := UMthVirSlot[rmmi];
    ASTTk[node] := Ord(tyRecord);
    LastExprTk := tyRecord;
    Next;
    Result := node;
    Exit;
  end;
  { …and an ALL-DEFAULTED function is paramless AT THE CALL SITE, so it is a
    value-producing call here too and belongs in the same fall-back: FPC prints
    6 for `Chk('x', F, 6)` under {$MODE DELPHI} with `F(k: Integer = 3)`, while
    taking the address unconditionally passed a POINTER into an Integer sink and
    printed 4247470 — a silent wrong value, measured against FPC. It reaches
    @F through MatchCallDelphiProcAddr's retry when the sink really is
    procedural, which is exactly how a paramless function already gets there.
    Defaults are trailing in Pascal, so parameter 0 having one means all do.
    bug-p-bare-all-defaulted-routine-refused-in-argument-position }
  if Procs[pi].IsFunc and (Procs[pi].ParamCount = 0) then Exit;
  if Procs[pi].IsFunc and (Procs[pi].ParamCount > 0) and
     ProcParamHasDefault[pi * MAX_PROC_PARAMS] then Exit;
  node := AllocNode(AN_PROCADDR);
  ASTIVal[node] := pi;
  ASTTk[node] := Ord(tyPointer);
  LastExprTk := tyPointer;
  Next;
  Result := node;
end;

{ {$mode delphi} call-arg @-relax. A bare paramless function name passed as a
  call argument first parses as a CALL (call-first precedence: a paramless
  function used as a value is called). When no overload accepts the resulting
  call-result types, retry the overload match with each such argument retyped as
  a procedural VALUE (its address, tyPointer) — the Delphi @-optional fallback.
  On a successful retry, rewrite the matched proc-typed / Pointer arguments in
  place to AN_PROCADDR (their ASTIVal already holds the callee proc index).
  Returns the resolved procIdx, or -1. Outside delphi mode (or with no candidate
  args) this is exactly the plain MatchProcCall[InUnit]. }
{ Wrap a PChar argument node in a `PCharToString(node)` call so a PChar binds a
  string/AnsiString parameter (FPC's implicit conversion). The helper lives in the
  builtin unit, auto-pulled when a PChar is in scope (see ParseProgram token scan). }
function WrapPCharToString(argNode: Integer): Integer;
var procIdx, wArg, wCall: Integer;
begin
  procIdx := FindProc('PCharToString');
  if procIdx < 0 then Error('PChar->string conversion: PCharToString helper not loaded');
  wArg := AllocNode(AN_ARG);
  ASTLeft[wArg] := argNode; ASTRight[wArg] := -1; ASTTk[wArg] := Ord(tyPointer);
  wCall := AllocNode(AN_CALL);
  ASTIVal[wCall] := procIdx;
  ASTTk[wCall] := Ord(Procs[procIdx].RetType);
  ASTLeft[wCall] := wArg; ASTRight[wCall] := -1;
  Result := wCall;
end;

{ The WIDE sibling of WrapPCharToString: a raw PWideChar operand becomes a
  managed wide string, so every consumer downstream sees an ordinary string and
  needs to know nothing about pointers. Same normalisation, one width over.

  IT IS A LINE-FOR-LINE TWIN OF THE NARROW ONE, AND THE ONE THING TO KNOW IS
  WHAT IS ABSENT FROM IT.

  NOTHING STAMPS ProcRetStrElemTk HERE, AND AN EARLIER VERSION OF THIS FUNCTION
  DID. `PXXWideFromPWChar` is declared `: UnicodeString`, so the parser fills
  that row from the declaration and `ASTStrElemTkOf`'s AN_CALL arm reads it --
  which is what makes IRLowerAST's tkLength arm halve the byte length. Writing
  the row from here instead also works and shipped for an hour; what is wrong
  with it is that the row's value then depends on whether a Length was ever
  seen, so the callee's own type is true only after somebody asks. The argument
  for it was that a builtin implementing UTF-16 should not depend on the type it
  implements -- an argument, against frankH's measurement that the declaration
  simply works. bug-p-length-of-any-pwidechar-reads-a-managed-length-header }
function WrapPWideCharToWideStr(argNode: Integer): Integer;
var procIdx, wArg, wCall: Integer;
begin
  if PasDefineExists('PXX_WIDE_PAYLOAD') then procIdx := FindProc('PXXWideFromPWChar')
  else procIdx := FindProc('PXXNarrowFromPWChar');
  if procIdx < 0 then
    Error('PWideChar->widestring conversion needs builtinwide: name PWideChar, ' +
          'WideString or UnicodeString in the program so the UTF-16 runtime is pulled');
  wArg := AllocNode(AN_ARG);
  ASTLeft[wArg] := argNode; ASTRight[wArg] := -1; ASTTk[wArg] := Ord(tyPointer);
  wCall := AllocNode(AN_CALL);
  ASTIVal[wCall] := procIdx;
  ASTTk[wCall] := Ord(Procs[procIdx].RetType);
  ASTLeft[wCall] := wArg; ASTRight[wCall] := -1;
  Result := wCall;
end;

{ NodePtrElem was DELETED here 2026-09-01. It answered the pointee of a
  pointer-valued expression through six node kinds, and by then it was reached
  from exactly two places, both inside ResolveDerefShapeAt below: the final
  `else` and the tyUnknown backstop. Neither call survived the measurement.

  MEASURED, not assumed, and in both directions:
  - REACHABILITY. A full tier with PXXDBG=a.derefwalk hit those two lines 939
    and 220 times across 1050 job logs, and NodePtrElem answered NONE of them:
    `else-ans=0` and `backstop-ans=0` on every row. On the 35-file derefshape
    population plus compiler.pas, 11847 calls, neither line was reached at all.
    So the calls were live and ineffective, which is a stronger result than dead
    code: both fallbacks restored their defaults on a False return, so removing
    the call is behaviour-preserving wherever it was measured.
  - VALUE. With ResolveDerefShapeAt's ten typed arms disabled
    (PXXDBG=a.derefwalk:noarms, the probe's positive control), NodePtrElem
    answers 11356 of 11383 calls and test/derefshape goes 30/30 -> 27/30. It was
    the POORER walk. So its firing anywhere unmeasured would have OVERRIDDEN a
    correct default with a worse answer, not rescued a missing one -- which is
    the opposite of the safety net it read as.

  What the two kinds that reach those fallbacks actually name is WORK, not a
  net: AN_PTR_CAST (939) arrives because the cast arm guards on `ASTIVal >= 0`,
  AN_IDENT (218) because the ident arm can answer tyUnknown. Widen those guards.

  refactor-a-collapse-nodeptrelem-into-the-deref-walk, closing
  refactor-a-two-predicates-answer-what-a-caret-yields. Full history in both. }


{ ONE pointer-shape walk for a dereference, `x^`.

  It answers the five-field question every PChar/pointer predicate downstream
  asks -- the immediate pointee (tk, recName), the pointer levels REMAINING
  after this `^`, and the ULTIMATE base (kind, rec) -- for a variable, a field,
  an array element, a nested deref, a call result, a typed cast, and pointer
  arithmetic.

  It exists because there were FOUR copies of this walk: the lvalue suffix
  chain, the parenthesised postfix tail in pasparser_expr.inc, the inherited-call
  tail, and ApplyCallResultPtrSuffix -- and the copies disagreed. The
  parenthesised one resolved the immediate pointee via NodePtrElem and stamped
  NOTHING, so `(qa[0])^` over an `array of ^PChar` lost the shape that the
  identical `qa[0]^` one character to the left keeps: WriteLn printed the
  address, `'x' + it` was empty, `Length` answered the pointer. One concept,
  correct through one spelling and wrong through another -- the exact failure
  devdocs/dev/normalise-dont-special-case.md is about, and the reason this is
  extracted rather than copied a fifth time.
  refactor-centralize-managed-string-pchar-conversion }
{ THE POSITIVE CONTROL for the arm census below, and the reason its zeros mean
  anything. Normally this is `ASTKind[node]`. Under PXXDBG=a.derefwalk:noarms it
  answers a kind no arm tests for, so every node falls through the ten typed arms
  to the final `else` -- which must then make DwElseHits and DwElseAns fire.

  A counter that has never been observed nonzero is not evidence of absence; it
  is an unaimed instrument printing a zero. This is what a run has to show before
  a zero in the real column is worth acting on, and it is a runtime flag rather
  than a second build precisely so that showing it costs one command, not twelve
  seconds and a memory of having done it once.
  refactor-a-collapse-nodeptrelem-into-the-deref-walk }
function DwDispatchKind(node: Integer): Integer;
begin
  if DwArmsOff then DwDispatchKind := -1
  else DwDispatchKind := ASTKind[node];
end;

function PtrPtrElemRec(node: Integer): Integer;
var tk: TTypeKind; rec, rem, bTk, bRec: Integer;
begin
  rec := REC_NONE;
  ResolveDerefShape(node, tk, rec, rem, bTk, bRec);
  if (tk <> tyRecord) and (tk <> tyClass) then rec := REC_NONE;
  PtrPtrElemRec := rec;
end;

procedure ResolveDerefShapeAt(node: Integer; var tk: TTypeKind; var recName: Integer;
                              var remDepth, ptrBaseTk, ptrBaseRec: Integer;
                              depth: Integer); forward;

procedure ResolveDerefShape(node: Integer; var tk: TTypeKind; var recName: Integer;
                            var remDepth, ptrBaseTk, ptrBaseRec: Integer);
{ The public entry: the walk, from the top. The recursion carries a depth so the
  two arms that recurse into a SUB-expression (an index over a non-variable base,
  and pointer arithmetic) cannot loop on a malformed tree -- the same bound
  NodePtrElem has always had. }
begin
  ResolveDerefShapeAt(node, tk, recName, remDepth, ptrBaseTk, ptrBaseRec, 0);
end;

procedure ResolveDerefShapeAt(node: Integer; var tk: TTypeKind; var recName: Integer;
                            var remDepth, ptrBaseTk, ptrBaseRec: Integer;
                            depth: Integer);
var baseNode, baseRec, fIdx: Integer;
    fieldName: AnsiString;
begin
  if DwTotalCalls = 0 then
    { EXACT arg, not PxxDbgWants: that returns True for the `*` wildcard too, so
      `a.derefwalk:*` silently armed the CONTROL and both columns of the first
      run read 315/315. The instrument answered — about the control build. }
    DwArmsOff := (PxxDbgArg('a.derefwalk') = 'noarms') or
                 (PxxDbgArg('a.derefwalk') = 'noarms-hits');   { read once, on first entry }
  DwTotalCalls := DwTotalCalls + 1;   { PXXDBG=a.derefwalk — the denominator }
  remDepth := 0;
  ptrBaseTk := Ord(tyUnknown);
  ptrBaseRec := REC_NONE;
      { `F[1] + 1`, F an array of pointers: (tmp := F, tmp[1]) }
      while (not CProgramMode) and (ASTKind[node] = AN_COMMA) and (ASTRight[node] >= 0) do
        node := ASTRight[node];
      if DwDispatchKind(node) = AN_IDENT then
      begin
        tk := Syms[ASTIVal[node]].PtrElemTk;
        recName := Syms[ASTIVal[node]].PtrElemRec;
        if SymPtrDepth[ASTIVal[node]] > 0 then
        begin
          remDepth := SymPtrDepth[ASTIVal[node]] - 1;
          ptrBaseTk := SymPtrBaseTk[ASTIVal[node]];
          ptrBaseRec := SymPtrBaseRec[ASTIVal[node]];
        end;
      end
      else if DwDispatchKind(node) = AN_FIELD then
      begin
        baseNode := ASTLeft[node];
        baseRec := ResolveNodeRec(baseNode);
        fieldName := GetASTIdentName(node);
        fIdx := -1;
        if baseRec >= REC_UCLASS_BASE then
          fIdx := FindUField(baseRec - REC_UCLASS_BASE, fieldName);
        if fIdx >= 0 then
        begin
          tk := IntToTypeKind(UFldPtrElemTk[fIdx]);
          recName := UFldPtrElemRec[fIdx];
          { ...and the depth + ultimate base, exactly as the AN_IDENT arm
            reads them off a variable. `r.F^` over a `^PChar` FIELD came out a
            bare pointer with no levels left, so WriteLn printed the address
            and `=` compared pointers -- the same five-context signature the
            array-element and function-result shapes had.
            bug-p-dereferencing-a-function-result-of-pointer-to-pchar-loses-the-shape }
          if UFldPtrDepth[fIdx] > 0 then
          begin
            remDepth := UFldPtrDepth[fIdx] - 1;
            ptrBaseTk := UFldPtrBaseTk[fIdx];
            ptrBaseRec := UFldPtrBaseRec[fIdx];
          end;
        end
        else
        begin
          tk := tyUnknown;
          recName := REC_NONE;
        end;
      end
      else if DwDispatchKind(node) = AN_INDEX then
      begin
        baseNode := ASTLeft[node];
        { `p^[1]`, p a pointer to an array of pointers: the array type knows }
        if PasSourceNow and (ASTKind[baseNode] = AN_DEREF) then
          if DerefPtrArrayElemPtr(baseNode, remDepth, ptrBaseTk, ptrBaseRec) and (remDepth >= 1) then
          begin
            Dec(remDepth);
            recName := ptrBaseRec;
            if remDepth >= 1 then tk := tyPointer
            else tk := IntToTypeKind(ptrBaseTk);
            Exit;
          end
          else
          begin remDepth := 0; ptrBaseTk := Ord(tyUnknown); ptrBaseRec := REC_NONE; end;
        if ASTKind[baseNode] = AN_IDENT then
        begin
          tk := Syms[ASTIVal[baseNode]].PtrElemTk;
          recName := Syms[ASTIVal[baseNode]].PtrElemRec;
          { ...and the element's DEPTH and ultimate BASE, exactly as the
            AN_IDENT arm above reads them. This arm read only the immediate
            pointee, so `qa[0]^` over `array[0..1] of ^PChar` came out as a
            bare pointer with no depth and no base -- and every predicate that
            asks "one level remaining over a char base?" answered no.
            WriteLn(qa[0]^) printed the address, `'x' + qa[0]^` was empty and
            `qa[0]^ = 'alpha'` compared pointers, while the three contexts that
            work by the blanket AnsiString(<any pointer>) rule looked fine --
            the mix that reads as "half a shape is supported".

            This was recorded in the ticket as genuinely ABSENT metadata
            needing a new SymElemPtrDepth. It is not absent. An array symbol
            is not itself a pointer, so AllocArray parks the ELEMENT's depth
            and base in the symbol's own SymPtrDepth/SymPtrBaseTk slots --
            measured with PXXDBG=a.symptr, which needed extending to the array
            alloc paths before it could answer (it was scalar-only, i.e. blind
            to the one shape it was written to diagnose). Reader half, again.
            refactor-centralize-managed-string-pchar-conversion }
          if SymPtrDepth[ASTIVal[baseNode]] > 0 then
          begin
            remDepth := SymPtrDepth[ASTIVal[baseNode]] - 1;
            ptrBaseTk := SymPtrBaseTk[ASTIVal[baseNode]];
            ptrBaseRec := SymPtrBaseRec[ASTIVal[baseNode]];
            { `d[1]^`, d a pointer to pointers: the index took a level too
              bug-p-an-indexed-pointer-to-pointers-dereferenced-has-no-type }
            if PasSourceNow and (SymPtrDepth[ASTIVal[baseNode]] >= 2) and
               (Syms[ASTIVal[baseNode]].TypeKind = tyPointer) and (not Syms[ASTIVal[baseNode]].IsArray) and
               (SymPtrElemArrAi[ASTIVal[baseNode]] < 0) then
            begin
              remDepth := SymPtrDepth[ASTIVal[baseNode]] - 2;
              recName := ptrBaseRec;
              if remDepth >= 1 then tk := tyPointer
              else tk := IntToTypeKind(ptrBaseTk);
            end;
          end;
        end
        else if depth < 8 then
        begin
          { A base that is not a plain variable -- an element of a pointer-array
            FIELD (`PRec(raw)^.arr[1]^`), of a cast, of a nested index. This arm
            used to give up here and answer tyUnknown, and the tyUnknown
            backstop below then asked NodePtrElem, which recurses an INDEX into
            its base and so got the POINTEE right while dropping the DEPTH.

            That asymmetry -- ResolveDerefShape richer per shape, NodePtrElem
            richer in shapes, neither a superset -- is what made swapping a call
            site from one to the other a silent trade, and it shipped a
            regression when a call site was swapped (15ec54d7a, fixed in
            bfb7b4c59 by adding the backstop). Recursing into the base with THIS
            walk gets both: the base's arm supplies its own depth and ultimate
            base, so an element of a `^PChar` array field now resolves the way
            an element of a `^PChar` array VARIABLE already did.
            refactor-a-two-predicates-answer-what-a-caret-yields }
          ResolveDerefShapeAt(baseNode, tk, recName, remDepth, ptrBaseTk,
                              ptrBaseRec, depth + 1);
          { `e[0][1]^`, `r.q[1]^`: the index on a pointer took a level too
            bug-p-a-triple-pointer-indexed-twice-is-refused }
          if PasSourceNow and (remDepth >= 1) and
             (ASTKind[baseNode] in [AN_INDEX, AN_FIELD, AN_DEREF, AN_PTR_CAST, AN_BINOP]) and
             (ASTTk[baseNode] = Ord(tyPointer)) and
             (not IsNodeArray(baseNode)) and (NodeDynDepth(baseNode) = 0) then
          begin
            remDepth := remDepth - 1;
            recName := ptrBaseRec;
            if remDepth >= 1 then tk := tyPointer
            else tk := IntToTypeKind(ptrBaseTk);
          end;
        end
        else
        begin
          tk := tyUnknown;
          recName := REC_NONE;
        end;
      end
      else if (DwDispatchKind(node) = AN_BINOP) and
              (TTokenKind(ASTIVal[node]) in [tkPlus, tkMinus]) and (depth < 8) then
      begin
        { Pointer ARITHMETIC, `(p + k)^`. Pointer arithmetic keeps the pointer's
          type, so the shape comes from whichever operand carries one. This walk
          had no arm for it and fell to the final else, which asks NodePtrElem
          and therefore answered the pointee with remDepth 0 -- so `(pp + 1)^^`
          resolved one level where `pp[1]^^` resolved two.
          refactor-a-two-predicates-answer-what-a-caret-yields }
        ResolveDerefShapeAt(ASTLeft[node], tk, recName, remDepth, ptrBaseTk,
                            ptrBaseRec, depth + 1);
        if tk = tyUnknown then
          ResolveDerefShapeAt(ASTRight[node], tk, recName, remDepth, ptrBaseTk,
                              ptrBaseRec, depth + 1);
      end
      else if DwDispatchKind(node) = AN_DEREF then
      begin
        if ASTSOffset[node] > 0 then
        begin
          remDepth := ASTSOffset[node] - 1;
          ptrBaseTk := ASTSLen[node];
          ptrBaseRec := ASTIVal[node];
          if remDepth >= 1 then
          begin
            tk := tyPointer;
            recName := ptrBaseRec;
          end
          else if ptrBaseTk <> Ord(tyUnknown) then
          begin
            tk := IntToTypeKind(ptrBaseTk);
            recName := ptrBaseRec;
          end
          else
          begin
            tk := tyUnknown;
            recName := REC_NONE;
          end;
        end
        else
        begin
          tk := tyInteger;
          recName := REC_NONE;
        end;
      end
      else if (DwDispatchKind(node) = AN_CALL) or (DwDispatchKind(node) = AN_VIRTUAL_CALL) or
              (DwDispatchKind(node) = AN_CLASS_VIRTUAL_CALL) or (DwDispatchKind(node) = AN_INTF_CALL) or (DwDispatchKind(node) = AN_CALL_IND) then
      begin
        { `GetQ^` -- dereferencing a function RESULT. The callee's declaration
          records the returned pointer's whole triple (ProcRetPtrElemTk/Rec
          plus ProcRetPtrDepth / ProcRetPtrBaseTk / ProcRetPtrBaseRec), so
          this reads it exactly as the AN_IDENT arm reads a variable's.

          There was no arm here at all: a dereferenced call fell to the final
          else and came out tyInteger, so `WriteLn(GetQ^)` printed the address
          as a number. All three call shapes carry the Procs[] index in IVal.
          bug-p-dereferencing-a-function-result-of-pointer-to-pchar-loses-the-shape }
        if (ASTIVal[node] >= 0) and (ASTIVal[node] < ProcCount) then
        begin
          tk := IntToTypeKind(ProcRetPtrElemTk[ASTIVal[node]]);
          recName := ProcRetPtrElemRec[ASTIVal[node]];
          if ProcRetPtrDepth[ASTIVal[node]] > 0 then
          begin
            remDepth := ProcRetPtrDepth[ASTIVal[node]] - 1;
            ptrBaseTk := ProcRetPtrBaseTk[ASTIVal[node]];
            ptrBaseRec := ProcRetPtrBaseRec[ASTIVal[node]];
          end;
        end
        else
        begin
          tk := tyUnknown;
          recName := REC_NONE;
        end;
      end
      else if PasSourceNow and (DwDispatchKind(node) = AN_PTR_CAST) and (ASTIVal[node] = -2) then
      begin
        tk := tyChar;   { PChar(s): no alias row }
        recName := REC_NONE;
      end
      else if (DwDispatchKind(node) = AN_PTR_CAST) and (ASTIVal[node] >= 0) and
              (ASTIVal[node] < AliasCount) then
      begin
        { An inline typed pointer cast, `PPC(raw)^`. The alias row carries the
          same triple a variable's declaration does, and this walk had no arm
          for it at all -- it fell to the final else and came out tyInteger.
          NodePtrElem below reads the alias's immediate pointee, so the CAST
          spelling half-worked while the depth and base were dropped. }
        tk := IntToTypeKind(AliasElemTk[ASTIVal[node]]);
        recName := AliasElemRec[ASTIVal[node]];
        if AliasPtrDepth[ASTIVal[node]] > 0 then
        begin
          remDepth := AliasPtrDepth[ASTIVal[node]] - 1;
          ptrBaseTk := AliasPtrBaseTk[ASTIVal[node]];
          ptrBaseRec := AliasPtrBaseRec[ASTIVal[node]];
        end;
      end
      else
      begin
        { Anything else. This used to be where pointer ARITHMETIC landed --
          `(p + k)^`, which only the parenthesised tail can reach -- and
          NodePtrElem answered it by seeing through the binop to whichever
          operand carries a pointee, while knowing nothing of DEPTH, so a
          `^PChar` reached this way resolved one level only and printed a raw
          address. There is an arm for arithmetic above now, so this is the
          catch-all for node kinds no arm claims at all.

          MEASURED, with a counter on this line and on the tyUnknown backstop
          below: with the two new arms disabled, compiling
          test_deref_shape_through_arith_and_nonident_base.pas hits this line 3
          times and the backstop once; with them enabled, both are 0 and the new
          arms take exactly those 4. Neither fallback is reached by any shape in
          compiler.pas's own 436 calls. Not deleted on that evidence -- the
          population is a handful of files, and NodePtrElem answering False is
          load-bearing here in a way this else is not.
          refactor-a-collapse-nodeptrelem-into-the-deref-walk }
        { The two-walk era ends here. This `else` used to ask NodePtrElem for a
          node kind no arm above claimed, and restore these same defaults when
          it declined. MEASURED over a full tier with PXXDBG=a.derefwalk:
          939 hits on this line and 220 on the backstop below, and NodePtrElem
          answered NONE of them -- `else-ans=0` and `backstop-ans=0` on every
          one of 1050 job logs, plus 11847 calls across the derefshape
          population and compiler.pas where neither line was reached at all.
          So removing the call is behaviour-preserving wherever it was measured,
          and the defaults it restored on False are simply kept.

          It is not a safety net either, which the ARMS-DISABLED control settles
          rather than argues: with the ten typed arms off, NodePtrElem answers
          11356 of 11383 calls and derefshape goes 30/30 -> 27/30. It is the
          POORER walk. A fallback of it firing somewhere unmeasured would be the
          poorer walk overriding the default, not rescuing it.

          The kinds that DO reach here name the real work, and it is not a net:
          AN_PTR_CAST (939) arrives because the cast arm guards on ASTIVal >= 0,
          and AN_IDENT (218) because the ident arm can answer tyUnknown. Widen
          those two guards; do not keep a walk.
          refactor-a-collapse-nodeptrelem-into-the-deref-walk }
        DwElseHits := DwElseHits + 1;
        if PxxDbgArg('a.derefwalk') <> '' then
          WriteLn('PXXDBG a.derefwalk ELSE kind=', ASTKind[node], ' depth=', depth);
        tk := tyInteger;
        recName := REC_NONE;
      end;
      { A node whose KIND an arm above recognised but whose pointee it could not
        answer: an AN_INDEX whose base is not a plain variable — which is what
        `PRec(raw)^.arr[1]^` is, an element of a pointer-ARRAY FIELD — or an
        AN_FIELD whose record did not resolve. Those arms answered tyUnknown,
        and the alias-cast suffix walk in pasparser_expr.inc, having nothing
        else, then typed the `^` from the OUTER cast's alias: row b of
        test_cast_deref_chain_siblings printed a raw pointer instead of 'world'.

        NodePtrElem was the predicate that knew every spelling, and the final
        else already asked it — it just was not asked when an arm had already
        claimed the node. PAST TENSE since 2026-09-01: it answered 0 of the 220
        hits this line takes on a full tier, so the call was removed with it and
        this arm now keeps its defaults. See the epitaph above ResolveDerefShape
        for the measurement; the shape that reaches here is AN_IDENT with an
        unknown pointee, and the fix for it is to widen the ident arm.
        regression-test-core-test-cast-deref-chain-siblings }
      if tk = tyUnknown then
      begin
        DwBackHits := DwBackHits + 1;
        if PxxDbgArg('a.derefwalk') <> '' then
          WriteLn('PXXDBG a.derefwalk BACKSTOP kind=', ASTKind[node], ' depth=', depth);
        { …and the same for the backstop: NodePtrElem answered 0 of 220 hits on
          a full tier. The defaults it restored on False are kept. }
        tk := tyUnknown;
        recName := REC_NONE;
      end;
      if remDepth >= 1 then
      begin
        tk := tyPointer;
        recName := ptrBaseRec;
      end;
end;

{ Lives HERE, beside the walk it reports on, and NOT beside AsmMemoReport in
  asmtext.inc where it was first written. That placement cost a RED on seven
  (1cd7afe74731, test-asm#src:test/test_asm_emit_x64.pas): asmtext.inc has a
  SECOND including configuration -- a standalone oracle harness that mocks the
  defs.inc environment -- and the harness says so in its own header, that "a NEW
  reference from asmtext.inc into defs.inc surfaces HERE as undefined". The
  counters are defs.inc globals, so the report could not compile there.
  It was put beside AsmMemoReport only because that was the end-of-compile hook
  I found first; proximity to a HOOK is not a reason to live in a FILE.
  make compiler/pascal26 and gate.sh quick both passed it -- an include used by
  something that is not the compiler is exactly the shape the fixedpoint cannot
  see. }
{ One line under PXXDBG a.derefwalk, at end of compile: which arm of
  ResolveDerefShapeAt answered. `else` and `backstop` are the two NodePtrElem
  fallbacks; `-ans` counts the subset where NodePtrElem returned True, i.e.
  actually contributed an answer rather than being asked and declining.
  refactor-a-collapse-nodeptrelem-into-the-deref-walk }
procedure DerefWalkReport;
begin
  if PxxDbgArg('a.derefwalk') = '' then Exit;
  { `:hits` is the TIER RIDE-ALONG mode — silent unless a fallback actually
    fired. A tier's logs are what every other lane reads its verdicts from, and
    a probe that prints one line per compile either pollutes them or gets
    switched off; a probe that prints only on a hit can ride a run somebody was
    making anyway. It is also the only mode safe to leave armed across a suite
    whose tests compare compiler OUTPUT.

    `:noarms-hits` is the POSITIVE CONTROL FOR `:hits` ITSELF — arms off, so
    there are certainly hits, so the suppression must NOT apply. Without it the
    silent case is the only one ever observed, and a `:hits` that could never
    print would report a tier as clean forever while being switched on. The
    suppressing guard needs a case it must let through, exactly as the counters
    need a case that must make them fire. }
  if ((PxxDbgArg('a.derefwalk') = 'hits') or
      (PxxDbgArg('a.derefwalk') = 'noarms-hits')) and
     (DwElseHits = 0) and (DwBackHits = 0) then Exit;
  if DwArmsOff then
    WriteLn('PXXDBG a.derefwalk CONTROL (arms disabled — every node must reach the else)');
  WriteLn('PXXDBG a.derefwalk calls=', DwTotalCalls,
          ' else=', DwElseHits, ' else-ans=', DwElseAns,
          ' backstop=', DwBackHits, ' backstop-ans=', DwBackAns);
end;

{ ===== A static `array of Char` IS a string =====

  FPC treats `array[lo..hi] of Char` as string-compatible in BOTH directions and
  pxx did not, because the arrayness lives on the SYMBOL (Syms[].IsArray/ArrLen)
  while the AST node for `a` is typed tyChar. Every string context therefore saw
  a plain Char and quietly did something defensible with it: `a := 'abcdefgh'`
  stored the low byte of the literal's HANDLE into a[0] and left the rest alone,
  `s := a` answered '', `a = 'abcdefgh'` was False. All silent.

  These are the one conversion, called from the places that want a string —
  the same shape WrapPCharToString and WrapCharToStringExpr already have, and
  for the same reason: a wrap at the boundary beats a special case grown at
  each site. bug-p-a-char-array-is-not-a-string-in-any-direction }

function CharArraysToPointers(node: Integer; var left, right: Integer): Boolean;
{ `p - buf` and `buf - p`, node: an array of Char beside a pointer or beside
  another one is its address, as PChar(buf) is. Always True.
  bug-p-a-pointer-minus-a-char-array-is-printed-as-a-string }

  function AsPChar(n: Integer): Integer;
  var a: Integer;
  begin
    AsPChar := n;
    if ASTCharArrayCap(n) < 0 then Exit;
    a := AllocNode(AN_ADDR);
    ASTLeft[a] := n; ASTTk[a] := Ord(tyPointer);
    AsPChar := AllocNode(AN_PTR_CAST);
    ASTLeft[AsPChar] := a; ASTIVal[AsPChar] := -2; ASTTk[AsPChar] := Ord(tyPointer);
  end;

begin
  CharArraysToPointers := True;
  if not PasSourceNow then Exit;
  { `buf + 2`, `r.Name - 1` }
  if (ASTCharArrayCap(left) >= 0) and (ASTCharArrayCap(right) < 0) and
     TypeIsOrdinal(IntToTypeKind(ASTTk[right])) and
     not (IntToTypeKind(ASTTk[right]) in [tyChar, tyPointer, tyBoolean]) and not IsNodeArray(right) then
  begin
    left := AsPChar(left);
    ASTLeft[node] := left;
    Exit;
  end;
  if ASTIVal[node] <> Ord(tkMinus) then Exit;
  if (ASTTk[left] <> Ord(tyPointer)) and (ASTCharArrayCap(left) < 0) then Exit;
  if (ASTTk[right] <> Ord(tyPointer)) and (ASTCharArrayCap(right) < 0) then Exit;
  left := AsPChar(left); right := AsPChar(right);
  ASTLeft[node] := left; ASTRight[node] := right;
end;

function ASTCharArrayCap(node: Integer): Integer;
{ The element count if `node` denotes a STATIC Char array, else -1. A DYNAMIC
  array (ArrLen = -1) is a managed handle and a different animal; an array of
  anything but Char is not a string at all.

  THREE node shapes, because this is the ONE oracle the char-array-is-a-string
  conversion asks -- both directions, every site. It used to answer only for
  AN_IDENT and its name did not say so, which is the whole defect: a Char array
  reached through a record FIELD or a pointer DEREF answered -1, the conversion
  in ir.inc's AN_ASSIGN arm never fired, and the store fell through to the
  scalar type check, which correctly refused to put a string into a Char.

    r.szDescription := 'Synsock - ...';   { <- rejected }
    a := 'Synsock - ...';                 { <- the SAME assignment, accepted }

  That is `--mimic-fpc -Fuexternal/synapse`: two lines of synapse's ssfpc.inc
  (a `with WSData do` over `szDescription`/`szSystemStatus`, both
  `array[0..N] of Char`), one construct, and it took out all three lib_synapse
  jobs. Five of six lvalue shapes were refused and only the plain variable
  worked -- the exact mirror of the under-check AssignSideKind's own header
  records, where five of six were UNCHECKED. Same function, same six shapes,
  opposite sign: a predicate that answers about an IDENT while its name says
  NODE is wrong in whichever direction its caller happens to face.

  Reached through the accessors that already know each shape rather than by
  re-deriving the layout here -- IsNodeArray is the sibling predicate and asks
  exactly these three, for exactly this reason (its own header names
  `cannot assign ShortString to Char` as one of the four faces of one wrong
  answer).

  FOUR shapes now. A multi-dimensional array is still not a flat string in the
  IDENT, FIELD and DEREF arms -- the WHOLE array is not one -- but a PARTIAL
  index of it names a row, and a row of Char is. That fourth arm is below and it
  is the one that had a silent face: the store direction refused loudly
  (`cannot assign ShortString to Char`) while the LOAD direction quietly read
  one character, so `s := a[0]` gave `x` where fpc gives `xyz!`, exit 0.
  bug-p-a-char-array-is-not-a-string-in-any-direction
  bug-p-a-char-array-row-of-a-2d-array-is-not-a-string }
var sym, rec, ec, lo, flat, rowCnt, rowRec: Integer; fld: AnsiString;
    rowTk: TTypeKind;
begin
  Result := -1;
  if (node < 0) or (node >= ASTNodeCount) then Exit;
  if PasSourceNow and ASTNodeIsCall(node) then
  begin
    { a function that gives an array of Char }
    sym := NodeCallProcIdx(node);
    if sym < 0 then Exit;
    if (ProcRetFixedArrBytes[sym] <= 0) or ProcRetIsDynArray[sym] then Exit;
    sym := ProcRetArrAi[sym];
    if sym < 0 then Exit;
    if ArrTypeIsDyn[sym] or (ArrTypeNDims[sym] >= 2) or (ArrTypeElemDynDepth[sym] <> 0) or
       (ArrTypeElemTk[sym] <> Ord(tyChar)) then Exit;
    Result := ArrTypeHi[sym] - ArrTypeLo[sym] + 1;
    Exit;
  end;
  if ASTKind[node] = AN_IDENT then
  begin
    sym := ASTIVal[node];
    if (sym < 0) or (sym >= SymCount) then Exit;
    if not Syms[sym].IsArray then Exit;
    if Syms[sym].ArrLen < 0 then Exit;
    if SymElemDynDepth[sym] <> 0 then Exit;
    if Syms[sym].ElemType <> tyChar then Exit;
    if PasSourceNow and (SymArrNDims[sym] > 1) then Exit;   { `e := d[i]`: cut at the first row }
    Result := Syms[sym].ArrLen;
  end
  else if ASTKind[node] = AN_FIELD then
  begin
    { A record/class FIELD. UFldTk holds the ELEMENT kind for an array field --
      defs.inc says so at UFldSemId and makes the same demand of its readers:
      check IsArray FIRST, or a scalar Char field answers as a 1-char string. }
    rec := ResolveNodeRec(ASTLeft[node]);
    if rec = REC_NONE then Exit;
    fld := GetASTIdentName(node);
    if not RecFieldIsArray(rec, fld) then Exit;
    if RecFieldDynDepth(rec, fld) <> 0 then Exit;
    if PasSourceNow then if RecFieldElemDynDepth(rec, fld) <> 0 then Exit;   { of `array of Char` }
    if RecFieldArrNDims(rec, fld) > 1 then Exit;
    if RecFieldType(rec, fld) <> tyChar then Exit;
    flat := RecFieldArrLen(rec, fld);
    if flat < 0 then Exit;                 { dynamic, or a builtin record }
    Result := flat;
  end
  else if ASTKind[node] = AN_DEREF then
  begin
    { `p^` where p: ^array[0..N] of Char. The deref node's own ASTTk is the
      ELEMENT kind -- a deref has nowhere else to put it -- so tyChar here is
      the element, and DerefPtrArrayInfo is what knows there is an array at
      all. It already answers False for a DYNAMIC pointee, which has no
      compile-time extent. }
    if IntToTypeKind(ASTTk[node]) <> tyChar then Exit;
    if not IsDerefPtrArray(node) then Exit;
    if PasSourceNow then if DerefArrElemDynDepth(node) > 0 then Exit;
    if not DerefPtrArrayInfo(node, ec, lo, flat) then Exit;
    if flat <= 0 then Exit;
    if ec <> flat then Exit;               { multi-dimensional pointee }
    Result := flat;
  end
  else if ASTKind[node] = AN_INDEX then
  begin
    { A PARTIAL N-D subscript -- `a[0]` on `array[0..2, 0..15] of Char`, and the
      `array[0..2] of array[0..15] of Char` spelling, which flattens to the same
      store. It names a whole ROW, and a row of Char IS a string.

      The FOURTH shape, and the one the parent fix deliberately left out because
      the extent is not a single recorded number the way Syms[].ArrLen,
      RecFieldArrLen and DerefPtrArrayInfo's flatCount are. It is not derived
      here either: NDRowSourceInfo already answers `how many elements does this
      partial index name, and of what` -- it is the reader ASTNDRowSubs exists
      for, and it walks IDENT, FIELD and DEREF bases, so this arm inherits all
      three without a fifth copy of the layout.

      EXACTLY ONE DIMENSION MUST REMAIN. `a[0]` on a 3-D array names a 2-D
      sub-array, and fpc refuses a string there (`got "Constant String" expected
      "Array[0..1] Of Array[0..3] Of Char"`); NDRowSourceInfo would happily
      return the PRODUCT of the trailing dims, which is a plausible number and
      the wrong one -- a capacity that spans rows is a buffer write past the row
      in the store direction, which is the risk the parent fix refused to guess
      at. The subscript count is what separates them.

      Addressing needed nothing for a VARIABLE or a FIELD base:
      BuildPartialNDRowIndex already scales the leading subscript to the row's
      first-element flat index, so `@a[1]` was the row base at HEAD -- measured,
      not assumed. What was missing was only the ANSWER to this question, which
      is why both directions were broken at once and only one of them loudly.

      A DEREF base was EXCLUDED for a day, and the exclusion was CORRECT ABOUT
      SOMETHING ELSE. Measured then: `q^[1]` over `^array[0..2, 0..5] of Char`
      stored correctly and loaded three characters instead of six, while
      `q^[0]` loaded all six -- so the note said the load path had a second
      defect one row-index deep and refused the arm rather than ship a more
      plausible wrong answer. Instrumenting THIS predicate is what disproved
      that: it already answered rowCnt=6 with the right address. The pointee
      was CORRUPT. `New(q)` sized the block by the ELEMENT kind, so an 18-byte
      array got one byte rounded to sixteen, and row 1 read `103 104 32 0 0 0`
      -- three characters and a #0, which is exactly what a row-index-deep load
      bug would look like. Fixed in ArrTypeByteSize (symtab.inc); the deref base
      now loads all six and matches fpc byte for byte, so it is admitted.
      bug-p-a-char-array-row-of-a-2d-array-is-not-a-string
      bug-p-new-of-a-pointer-to-an-array-type-allocates-the-element-size }
    if ASTLeft[node] < 0 then Exit;
    { `d[i]`, d a dynamic array of `array[lo..hi] of Char` }
    if (NodeDynElemRowLen(ASTLeft[node]) > 0) and (NodeDynDepth(node) = 0) and
       (SymDynElemRowAi[ASTIVal[ASTLeft[node]]] = 0) then
    begin
      if (NodeDynBaseTk(ASTLeft[node]) = tyChar) or
         { an open array parameter of rows }
         (PasSourceNow and (ASTKind[ASTLeft[node]] = AN_IDENT) and (SymDynDepth[ASTIVal[ASTLeft[node]]] = 0) and
          (Syms[ASTIVal[ASTLeft[node]]].Kind = skParam) and (Syms[ASTIVal[ASTLeft[node]]].ElemType = tyChar)) then
        Result := NodeDynElemRowLen(ASTLeft[node]);
      Exit;
    end;
    if not NDRowSourceInfo(node, rowCnt, rowTk, rowRec) then Exit;
    if ASTNDRowSubs[node] <> NDInfoNDims - 1 then Exit;
    if rowTk <> tyChar then Exit;
    { a row of `array of Char` }
    if PasSourceNow then
      case ASTKind[ASTLeft[node]] of
        AN_IDENT: if SymElemDynDepth[ASTIVal[ASTLeft[node]]] > 0 then Exit;
        AN_DEREF: if DerefArrElemDynDepth(ASTLeft[node]) > 0 then Exit;
        AN_FIELD: if RecFieldElemDynDepth(ResolveNodeRec(ASTLeft[ASTLeft[node]]), GetASTIdentName(ASTLeft[node])) > 0 then Exit;
      end;
    if rowCnt <= 0 then Exit;
    Result := rowCnt;
  end;
end;

function ASTCharArrayLow(node: Integer): Integer;
{ The LOWER BOUND of the char array ASTCharArrayCap measured, where it is
  known; 0 where it is not (a 2-D row), which keeps the PChar reading there.
  It decides FPC's conversion rule, see WrapCharArrayToStringExpr. }
var sym, rec, ec, lo, flat: Integer;
begin
  Result := 0;
  if (node < 0) or (node >= ASTNodeCount) then Exit;
  if ASTKind[node] = AN_IDENT then
  begin
    sym := ASTIVal[node];
    { Rank 1 keeps its bound in ConstVal (Low()'s own arm reads it there);
      SymArrDimLo is filled for rank >= 2. A parameter keeps the PChar
      reading: its ConstVal is not a bound. }
    if (sym >= 0) and (sym < SymCount) and (Syms[sym].Kind <> skParam) then
    begin
      if SymArrNDims[sym] <= 1 then Result := Syms[sym].ConstVal
      else Result := SymArrDimLo[sym * MAX_ARR_DIMS];
    end;
  end
  else if ASTKind[node] = AN_FIELD then
  begin
    rec := ResolveNodeRec(ASTLeft[node]);
    if rec <> REC_NONE then
      Result := RecFieldArrLo(rec, GetASTIdentName(node));
  end
  else if (ASTKind[node] = AN_INDEX) and (NodeDynElemRowLen(ASTLeft[node]) > 0) then
    Result := NodeDynElemRowLo(ASTLeft[node])
  else if ASTKind[node] = AN_DEREF then
  begin
    if DerefPtrArrayInfo(node, ec, lo, flat) then Result := lo;
  end;
end;

function WrapCharArrayToStringExpr(node: Integer): Integer;
{ `a` in a string context -> __pxxCharArrayToStr(@a, cap). The helper stops at
  the first #0 within cap: an array[0..7] holding 'ABC'#0'EFGH' is the
  3-character 'ABC'.

  THIS IS NOT FPC'S RULE, and this comment said it was until 2026-09-06.
  Measured against fpc 3.2.2 at compiler 1268b32df468: for
  `a: array[1..4] of Char = 'pq'` -- bytes 112 113 0 0 on BOTH compilers, so the
  padding is identical -- fpc's `Writeln(a)` emits all four bytes and
  `Length(string(a))` is 4, where pxx emits two and answers 2. The BEHAVIOUR
  here is deliberate and load-bearing for C-interop buffers, where the bytes
  after the NUL are garbage rather than data; only the attribution was wrong,
  and a false attribution in the one place a reader would check is what stops
  them looking. Which behaviour real Pascal code wants has not been asked:
  bug-a-a-char-array-in-a-string-context-stops-at-the-first-nul-and-fpc-does-not

  RESOLVED 2026-11-19: FPC'S RULE IS THE LOWER BOUND, measured against 3.2.2.
  A ZERO-BASED char array converts as a PChar, stopping at the first #0 within
  cap (`array[0..3] = 'pq'` -> 'pq', Length 2). Any other lower bound converts
  ALL cap characters (`array[1..4]` and `array[2..5]` = 'pq' -> 'pq'#0#0,
  Length 4), and that holds for Write, assignment and concatenation alike. The
  C-interop buffers the old behaviour protected are `array[0..N]`, so they
  keep it. The helper's signature is unchanged: a NEGATIVE cap means "take all
  -cap characters", so a pinned compiler that builds this builtin still
  passes positive caps and gets the PChar reading it always had. }
var procIdx, cap, addrNode, a0, a1, capNode, callNode: Integer;
begin
  Result := node;
  cap := ASTCharArrayCap(node);
  if cap < 0 then Exit;
  if ASTNodeIsCall(node) then
  begin
    { a function's array: (tmp := F, text of tmp) }
    procIdx := ProcRetArrAi[Integer(ASTIVal[node])];
    a0 := AllocNode(AN_IDENT);
    ASTIVal[a0] := AllocArray('', tyChar, ArrTypeLo[procIdx], ArrTypeHi[procIdx]);
    ASTTk[a0] := Ord(tyChar);
    a1 := AllocNode(AN_ASSIGN);
    ASTLeft[a1] := a0; ASTRight[a1] := node; ASTTk[a1] := Ord(tyChar);
    addrNode := AllocNode(AN_IDENT);
    ASTIVal[addrNode] := ASTIVal[a0]; ASTTk[addrNode] := Ord(tyChar);
    Result := AllocNode(AN_COMMA);
    ASTLeft[Result] := a1;
    ASTRight[Result] := WrapCharArrayToStringExpr(addrNode);
    ASTTk[Result] := ASTTk[ASTRight[Result]];
    Exit;
  end;
  if ASTCharArrayLow(node) <> 0 then cap := -cap;
  procIdx := FindProc('__pxxCharArrayToStr');
  if procIdx < 0 then
    Error('a Char array in a string context needs __pxxCharArrayToStr (builtin unit not loaded)');
  addrNode := AllocNode(AN_ADDR);
  ASTLeft[addrNode] := node;
  ASTTk[addrNode] := Ord(tyPointer);
  capNode := AllocNode(AN_INT_LIT);
  ASTIVal[capNode] := cap;
  ASTTk[capNode] := Ord(tyInteger);
  a0 := AllocNode(AN_ARG);
  ASTLeft[a0] := addrNode; ASTTk[a0] := Ord(tyPointer);
  a1 := AllocNode(AN_ARG);
  ASTLeft[a1] := capNode;  ASTTk[a1] := Ord(tyInteger);
  ASTRight[a0] := a1;      ASTRight[a1] := -1;
  callNode := AllocNode(AN_CALL);
  ASTIVal[callNode] := procIdx;
  ASTTk[callNode] := Ord(Procs[procIdx].RetType);
  ASTLeft[callNode] := a0; ASTRight[callNode] := -1;
  Result := callNode;
end;

function WrapStringToCharArrayStmt(destNode, valueNode: Integer): Integer;
{ `a := s` -> __pxxStrToCharArray(@a, cap, s): Min(Length(s), cap) characters
  and then a ZERO fill, which is what leaves `a := 'abc'` on an 8-element array
  as 97 98 99 0 0 0 0 0 rather than five stale bytes. }
var procIdx, cap, addrNode, capNode, a0, a1, a2, callNode: Integer;
begin
  Result := -1;
  cap := ASTCharArrayCap(destNode);
  if cap < 0 then Exit;
  procIdx := FindProc('__pxxStrToCharArray');
  if procIdx < 0 then
    Error('a string assigned to a Char array needs __pxxStrToCharArray (builtin unit not loaded)');
  addrNode := AllocNode(AN_ADDR);
  ASTLeft[addrNode] := destNode;
  ASTTk[addrNode] := Ord(tyPointer);
  capNode := AllocNode(AN_INT_LIT);
  ASTIVal[capNode] := cap;
  ASTTk[capNode] := Ord(tyInteger);
  a0 := AllocNode(AN_ARG);
  ASTLeft[a0] := addrNode; ASTTk[a0] := Ord(tyPointer);
  a1 := AllocNode(AN_ARG);
  ASTLeft[a1] := capNode;  ASTTk[a1] := Ord(tyInteger);
  a2 := AllocNode(AN_ARG);
  ASTLeft[a2] := valueNode; ASTTk[a2] := Ord(tyAnsiString);
  ASTRight[a0] := a1; ASTRight[a1] := a2; ASTRight[a2] := -1;
  callNode := AllocNode(AN_CALL);
  ASTIVal[callNode] := procIdx;
  ASTTk[callNode] := Ord(Procs[procIdx].RetType);
  ASTLeft[callNode] := a0; ASTRight[callNode] := -1;
  Result := callNode;
end;

{ Promote a Char-typed expression to a 1-char string VALUE, reusing the exact
  `String(c)` desugar: assign the char into a hidden tyString temp, then read the
  temp (AN_STR_FROM_CHAR: Left = the store side-effect, Right = the yielded read).
  Works in both frozen and managed string modes with no backend code. Used where a
  Char appears in a string context that expects a string value — e.g. `Copy('a',
  1, 1)`, which FPC accepts by promoting the char (mirrors the promotion the `+`
  concat and String() cast already do). }
function WrapCharToStringExpr(charNode: Integer): Integer;
var tmpSym, resNode, lhsIdent, assignNode, readIdent: Integer;
begin
  tmpSym := AllocVar('', tyString);
  resNode := AllocNode(AN_STR_FROM_CHAR);
  lhsIdent := AllocNode(AN_IDENT);
  ASTIVal[lhsIdent] := tmpSym; ASTTk[lhsIdent] := Ord(Syms[tmpSym].TypeKind);
  assignNode := AllocNode(AN_ASSIGN);
  ASTLeft[assignNode] := lhsIdent; ASTRight[assignNode] := charNode;
  ASTTk[assignNode] := Ord(Syms[tmpSym].TypeKind);
  ASTLeft[resNode] := assignNode;
  readIdent := AllocNode(AN_IDENT);
  ASTIVal[readIdent] := tmpSym; ASTTk[readIdent] := Ord(Syms[tmpSym].TypeKind);
  ASTRight[resNode] := readIdent;
  ASTTk[resNode] := Ord(Syms[tmpSym].TypeKind);
  Result := resNode;
end;

{ A WIDECHAR value cast node — AN_PTR_CAST with the -3 sentinel (see the
  ordinal-cast site). String contexts convert it to UTF-8 instead of treating
  the 16-bit ordinal as a string pointer. }
function NodeIsWideCharVal(n: Integer): Boolean;
begin
  { Two ways to be a WideChar value, and both must answer here. The -3 marker on
    an AN_PTR_CAST is the original one and still the only evidence a CAST leaves.
    The TYPE KIND is the one that survives a variable: since tyWideChar exists
    (bug-a-writeln-of-a-widechar-prints-its-ordinal) a `w: WideChar` read carries
    its own kind instead of collapsing to tyUInt16, so the callers that used to
    need a separate "...or the operand is tyUInt16" clause beside every call are
    answered here instead. Those clauses stay where they are — they are a
    fallback for shapes neither arm reaches, and retiring them is its own
    migration. }
  Result := (n >= 0) and
            (((ASTKind[n] = AN_PTR_CAST) and (Integer(ASTIVal[n]) = -3)) or
             (IntToTypeKind(ASTTk[n]) = tyWideChar));
end;

{ Wrap a WideChar value node in __pxxWideCharToUTF8(node) so the UTF-16 code
  unit becomes its UTF-8 byte encoding (builtin unit, auto-pulled when a
  `widechar(` cast appears in the token pre-scan). }
function WrapWideCharToUTF8(argNode: Integer): Integer;
var procIdx, wArg, wCall: Integer;
begin
  procIdx := FindProc('__pxxWideCharToUTF8');
  if procIdx < 0 then Error('WideChar->string conversion: __pxxWideCharToUTF8 helper not loaded');
  wArg := AllocNode(AN_ARG);
  ASTLeft[wArg] := argNode; ASTRight[wArg] := -1; ASTTk[wArg] := Ord(tyInteger);
  wCall := AllocNode(AN_CALL);
  ASTIVal[wCall] := procIdx;
  ASTTk[wCall] := Ord(Procs[procIdx].RetType);
  ASTLeft[wCall] := wArg; ASTRight[wCall] := -1;
  Result := wCall;
end;

{ Wrap a tyUCS4Char value in __pxxUCS4ToUTF8(node), so a CODE POINT reaching a
  string context becomes its UTF-8 encoding rather than its ordinal. This is the
  conversion that makes tyUCS4Char worth its own kind — storage is tyUInt32's,
  but `s + c` must yield the character, not 104+233 truncated to a byte.
  feature-nilpy-text-string-kind }
function WrapUCS4ToUTF8(argNode: Integer): Integer;
var procIdx, wArg, wCall: Integer;
begin
  procIdx := FindProc('__pxxUCS4ToUTF8');
  if procIdx < 0 then Error('UCS4Char->string conversion: __pxxUCS4ToUTF8 helper not loaded');
  wArg := AllocNode(AN_ARG);
  ASTLeft[wArg] := argNode; ASTRight[wArg] := -1; ASTTk[wArg] := Ord(tyInteger);
  wCall := AllocNode(AN_CALL);
  ASTIVal[wCall] := procIdx;
  ASTTk[wCall] := Ord(Procs[procIdx].RetType);
  ASTLeft[wCall] := wArg; ASTRight[wCall] := -1;
  Result := wCall;
end;

{ NilPy: wrap a tyChar VALUE as pystr_ofchar(char) -> a real 1-char managed
  string. Used at call-arg marshalling to turn `s[i]` (pystr_at yields Char)
  into a tyAnsiString expression BEFORE argIsManagedTemp is decided, so a char
  passed to a string parameter (`len(s[i])`, a `const s: AnsiString` param)
  flows through the owning-arg-temp path and is released — instead of the raw
  char being materialised inline by codegen with no owner (leak). Returns the
  original node unchanged if pystr_ofchar is not loaded (non-NilPy builds). }
function WrapCharToPyStr(argNode: Integer): Integer;
var procIdx, wArg, wCall: Integer;
begin
  procIdx := FindProc('pystr_ofchar');
  if procIdx < 0 then begin WrapCharToPyStr := argNode; Exit; end;
  wArg := AllocNode(AN_ARG);
  ASTLeft[wArg] := argNode; ASTRight[wArg] := -1; ASTTk[wArg] := Ord(tyChar);
  wCall := AllocNode(AN_CALL);
  ASTIVal[wCall] := procIdx;
  ASTTk[wCall] := Ord(tyAnsiString);
  ASTLeft[wCall] := wArg; ASTRight[wCall] := -1;
  WrapCharToPyStr := wCall;
end;

{ Metaclass descendant enforcement. When the assignment target is a `class of
  TBase` variable (a tyPointer sym whose element is tyClass with a user-class
  rec id), the assigned value must be TBase or a descendant. Two RHS shapes
  carry a statically known class: a bare class name (AN_CLASSREF, ASTIVal =
  class id) and another metaclass variable (its own declared base id). Any
  other pointer expression (nil, casts, untyped pointers) stays unchecked —
  there is deliberately no general class-pointer assignment check today, this
  gates only the metaclass form. }
procedure CheckMetaclassAssign(lhsSym, rhsNode: Integer);
var baseCi, rhsCi, rhsSym, i: Integer; lhsName, rhsName: AnsiString;
begin
  if (lhsSym < 0) or (rhsNode < 0) then Exit;
  if (Syms[lhsSym].TypeKind <> tyPointer) or (Syms[lhsSym].PtrElemTk <> tyClass) or
     (Syms[lhsSym].PtrElemRec < REC_UCLASS_BASE) then Exit;
  baseCi := Syms[lhsSym].PtrElemRec - REC_UCLASS_BASE;
  rhsCi := -1;
  if ASTKind[rhsNode] = AN_CLASSREF then
    rhsCi := ASTIVal[rhsNode]
  else if (ASTKind[rhsNode] = AN_IDENT) and (ASTIVal[rhsNode] >= 0) then
  begin
    rhsSym := ASTIVal[rhsNode];
    if (Syms[rhsSym].TypeKind = tyPointer) and (Syms[rhsSym].PtrElemTk = tyClass) and
       (Syms[rhsSym].PtrElemRec >= REC_UCLASS_BASE) then
      rhsCi := Syms[rhsSym].PtrElemRec - REC_UCLASS_BASE;
  end;
  if rhsCi < 0 then Exit;
  if (rhsCi = baseCi) or IsSubclassOf(rhsCi, baseCi) then Exit;
  lhsName := ''; rhsName := '';
  for i := UClsNOff[baseCi] to UClsNOff[baseCi] + UClsNLen[baseCi] - 1 do
    AppendChar(lhsName, TokChars[i]);
  for i := UClsNOff[rhsCi] to UClsNOff[rhsCi] + UClsNLen[rhsCi] - 1 do
    AppendChar(rhsName, TokChars[i]);
  { every class descends from TObject, also one whose row records no parent.
    bug-p-class-of-as-an-anonymous-type-and-class-of-tobject-are-refused }
  if CaseEqual(lhsName, 'TObject') then Exit;
  Error('metaclass type mismatch: ' + rhsName + ' is not ' + lhsName +
        ' or a descendant');
end;

{ flexcolumn call tail. After a value argument to a routine declared with the
  `flexcolumn` directive, an optional write-style `:width[:decimals]` may
  follow. Each value argument expands to THREE actuals — value, width,
  decimals — with defaults 0 and -1 when a modifier is absent (write's
  defaults), so the callee declares (v; w, d) triples and arity/type checks
  run on the expanded list. Width/decimals are full expressions, not just
  literals. Appends the two extra AN_ARG nodes to the open argument list. }
procedure ParseFlexColumnTail(var lastArg, nArgs: Integer);
var wNode, dNode, aSeq: Integer;
begin
  if CurTok.Kind = tkColon then
  begin
    Next;
    ParseExpr; wNode := CurASTNode;
  end
  else
  begin
    wNode := AllocNode(AN_INT_LIT); ASTIVal[wNode] := 0; ASTTk[wNode] := Ord(tyInt64);
  end;
  if CurTok.Kind = tkColon then
  begin
    Next;
    ParseExpr; dNode := CurASTNode;
  end
  else
  begin
    dNode := AllocNode(AN_INT_LIT); ASTIVal[dNode] := -1; ASTTk[dNode] := Ord(tyInt64);
  end;
  aSeq := AllocNode(AN_ARG); ASTLeft[aSeq] := wNode;
  ASTRight[lastArg] := aSeq; lastArg := aSeq; Inc(nArgs);
  aSeq := AllocNode(AN_ARG); ASTLeft[aSeq] := dNode;
  ASTRight[lastArg] := aSeq; lastArg := aSeq; Inc(nArgs);
end;

function MatchCallDelphiProcAddrInner(const name: AnsiString; qUnit, nArgs, argsHead: Integer;
  const argTypes: array of TTypeKind): Integer;
var i, currArg, exprNode, pi, sidx, node, match0: Integer;
    procCand: array[0..MAX_PROC_PARAMS-1] of Boolean; retryTypes: array[0..MAX_PROC_PARAMS-1] of TTypeKind;
    litTypes: array[0..MAX_PROC_PARAMS-1] of TTypeKind;
    hasCand, needAddr, pcharRetry, hasPChar, litRetry: Boolean;
begin
  hasCand := False;
  if DelphiMode then
  begin
    currArg := argsHead;
    for i := 0 to nArgs-1 do
    begin
      exprNode := ASTLeft[currArg];
      { A PARENLESS all-defaulted call is a candidate too — `Apply(F, 5)` where
        `F(k: Integer = 3)` and Apply takes a procedural. Its arguments are
        compiler-filled, so ASTLeft is not -1 and ParamCount is not 0; the
        ASTCallParenless flag is what separates it from a written `F(2)`, which
        must NOT be silently turned into an address. }
      procCand[i] := (ASTKind[exprNode] = AN_CALL) and (ASTIVal[exprNode] >= 0) and
                     (((ASTLeft[exprNode] = -1) and
                       (Procs[ASTIVal[exprNode]].ParamCount = 0)) or
                      ASTCallParenless[exprNode]);
      if procCand[i] then hasCand := True;
      currArg := ASTRight[currArg];
    end;
  end;

  { A PChar argument may need the PChar->string coercion retry below, whose
    initial match legitimately fails — quiet the mismatch diagnostic for it. }
  hasPChar := False;
  currArg := argsHead;
  for i := 0 to nArgs-1 do
  begin
    if IsNodePChar(ASTLeft[currArg]) or NodeIsWideCharVal(ASTLeft[currArg]) or
       (argTypes[i] = tyUInt16) then
      hasPChar := True;   { either coercion retry below may run; quiet the first-match diag }
    currArg := ASTRight[currArg];
  end;

  { The argument-match SIDE CHANNELS, filled once per argument through the
    shared FillMatchArgChannelsAt (pasparser_call.inc); defs.inc owns the set
    and is where to count them. This function is the single entry into
    MatchProcCall*, so refilling here keeps the channels fresh; they stay valid
    across the retry matches below (same argument list).

    Until 2026-09-05 this was one separate walk of the same AN_ARG chain per
    channel, each with its own `i < MAX_PROC_PARAMS` guard -- and the
    knowledge of what each channel means lived HERE, in one caller, where the
    speculative overload probe could not reach it. Every fill turned out to be a
    pure function of (node, argTypes[i]), so the chain walking was incidental
    and the extraction is one loop instead of five.
    refactor-p-the-overload-probe-cannot-see-the-argument-match-channels }
  currArg := argsHead;
  for i := 0 to nArgs-1 do
  begin
    FillMatchArgChannelsAt(i, ASTLeft[currArg], argTypes[i]);
    currArg := ASTRight[currArg];
  end;
  MatchArgRecValid := True;
  MatchArgAliasValid := True;
  MatchArgNilValid := True;
  MatchArgScalarValid := True;
  MatchArgArrayValid := True;
  MatchArgElemValid := True;

  { FPC parity: an untyped integer LITERAL is typed by its VALUE — the smallest
    type that holds it — and overload resolution ranks against THAT. pxx types
    every literal LongInt (Int64 when it does not fit), so `hi($1234)` bound
    Hi(LongInt) and split 32 bits (0|4660) where FPC binds Hi(SmallInt) and
    splits 16 (18|52). Probed as a separate EXACT-only match ahead of the real
    one: an exact hit is unambiguously the candidate FPC would pick, and a miss
    costs one chain walk and changes nothing — which is what keeps `5` binding
    LongInt rather than Byte, since ShortInt does not widen into Byte and FPC
    ranks it the same way. The literal's own type is untouched, so arithmetic
    promotion is unaffected. }
  litRetry := False;
  currArg := argsHead;
  for i := 0 to nArgs-1 do
  begin
    if i < MAX_PROC_PARAMS then
    begin
      litTypes[i] := argTypes[i];
      exprNode := ASTLeft[currArg];
      { ASTSemId >= 0: an enum MEMBER folds to an AN_INT_LIT carrying its
        ordinal — re-typing that by value would rank it as a plain number. }
      if (ASTKind[exprNode] = AN_INT_LIT) and (ASTSemId[exprNode] < 0) and
         IsIntTypeKind(argTypes[i]) then
      begin
        litTypes[i] := LiteralIntKind(ASTIVal[exprNode]);
        if litTypes[i] <> argTypes[i] then litRetry := True;
      end;
    end;
    currArg := ASTRight[currArg];
  end;

  MatchQuiet := hasCand or hasPChar;   { the call-first / pchar probe must not print mismatch diag }
  match0 := -1;
  if litRetry and (nArgs <= MAX_PROC_PARAMS) then
  begin
    MatchExactOnly := True;
    if qUnit >= 0 then match0 := MatchProcCallInUnit(name, qUnit, nArgs, litTypes)
    else match0 := MatchProcCall(name, nArgs, litTypes, qUnit = -1);
    MatchExactOnly := False;
  end;
  if match0 < 0 then
  begin
    if qUnit >= 0 then match0 := MatchProcCallInUnit(name, qUnit, nArgs, argTypes)
    else match0 := MatchProcCall(name, nArgs, argTypes, qUnit = -1);   { qUnit=-1 plain unqualified -> builtin is fallback-only; -2 System keeps builtin }
  end;
  MatchQuiet := False;
  Result := match0;
  { PChar -> string implicit conversion in a call argument (FPC parity): when no
    overload matches as-is, retry treating each PChar argument as an AnsiString.
    If that matches, wrap every PChar arg whose matched parameter is a string in
    PCharToString. Runs only on a failed match so it never overrides a stricter
    one; e.g. dynlibs.LoadLibrary(PChar) into a `string` param. }
  if Result < 0 then
  begin
    pcharRetry := False;
    currArg := argsHead;
    for i := 0 to nArgs-1 do
    begin
      if IsNodePChar(ASTLeft[currArg]) then
        begin retryTypes[i] := tyAnsiString; pcharRetry := True; end
      else
        retryTypes[i] := argTypes[i];
      currArg := ASTRight[currArg];
    end;
    if pcharRetry then
    begin
      if qUnit >= 0 then pi := MatchProcCallInUnit(name, qUnit, nArgs, retryTypes)
      else pi := MatchProcCall(name, nArgs, retryTypes, qUnit = -1);
      if pi >= 0 then
      begin
        currArg := argsHead;
        for i := 0 to nArgs-1 do
        begin
          exprNode := ASTLeft[currArg];
          { UNDECIDED: `array of string` carries tyString here, so a PChar
            argument at that slot would be wrapped on the ELEMENT's kind.
            Same shape in the widechar twin below. }
          if IsNodePChar(exprNode) and
             ((ParamStoredKind(pi, i) = tyString) or
              (ParamStoredKind(pi, i) = tyAnsiString)) then
            ASTLeft[currArg] := WrapPCharToString(exprNode);
          currArg := ASTRight[currArg];
        end;
        Result := pi;
        Exit;
      end;
    end;
    { WideChar -> string implicit conversion in a call argument, same failed-match
      retry shape as PChar above: a WideChar VALUE binding a string parameter
      converts to its UTF-8 encoding (fpjson's UTF8Encode(WideChar(U1))). Catches
      both an explicit `WideChar(x)` cast (NodeIsWideCharVal) AND a bare `w: WideChar`
      variable read — the latter is a plain tyUInt16 ident (WideChar collapses to
      tyUInt16, no subtype marker), which the cast-only check missed, so `show(w)`
      failed overload resolution (bug-pascal-widechar-var-to-string-other-contexts).
      Mirrors the assign path (ir.inc: any tyUInt16 -> string is a widechar convert;
      a genuine Word->string is invalid in FPC and nonsensical here — strict-FPC
      parity would belong behind --strict-fpc). The as-is match already covers
      ordinal parameters and runs first, so this never overrides a stricter match. }
    pcharRetry := False;
    currArg := argsHead;
    for i := 0 to nArgs-1 do
    begin
      if NodeIsWideCharVal(ASTLeft[currArg]) or (argTypes[i] = tyUInt16) then
        begin retryTypes[i] := tyAnsiString; pcharRetry := True; end
      else
        retryTypes[i] := argTypes[i];
      currArg := ASTRight[currArg];
    end;
    if pcharRetry then
    begin
      if qUnit >= 0 then pi := MatchProcCallInUnit(name, qUnit, nArgs, retryTypes)
      else pi := MatchProcCall(name, nArgs, retryTypes, qUnit = -1);
      if pi >= 0 then
      begin
        currArg := argsHead;
        for i := 0 to nArgs-1 do
        begin
          exprNode := ASTLeft[currArg];
          if (NodeIsWideCharVal(exprNode) or (argTypes[i] = tyUInt16)) and
             ((ParamStoredKind(pi, i) = tyString) or
              (ParamStoredKind(pi, i) = tyAnsiString)) then
            ASTLeft[currArg] := WrapWideCharToUTF8(exprNode);
          currArg := ASTRight[currArg];
        end;
        Result := pi;
        Exit;
      end;
    end;
  end;

  if not hasCand then Exit;

  { Call-first precedence: keep the plain call when it matched, UNLESS a bare
    paramless-function candidate landed on a procedural parameter -- a function
    RESULT is never a procedural value, so that match is spurious (PXX treats a
    proc-typed param as a pointer, which a numeric result compatibility-matches).
    In that case the bare name must be the routine's address instead. }
  needAddr := match0 < 0;
  if match0 >= 0 then
    for i := 0 to nArgs-1 do
    begin
      { ProcParamProcSig, not the param SYMBOL's SymProcSig: RegisterProc leaves
        Params[].SymIdx pointing at a symbol that does NOT outlive the callee's
        scope, so in a program with enough symbols to recycle it the test
        silently answered "not procedural" and the spurious numeric match stood.
        Measured: `C2(Apply(F, 5), 10)` passed F's RESULT (6) where the callee
        called it as a function pointer and jumped to address 6, while the same
        `Apply(F, 5)` at statement level was fine — the parallel array is the
        one that answers from a caller, and its own comment in defs.inc says so.
        bug-p-bare-all-defaulted-routine-refused-in-argument-position }
      sidx := Procs[match0].Params[i].SymIdx;
      if procCand[i] and
         ((ProcParamProcSig[match0 * MAX_PROC_PARAMS + i] >= 0) or
          ((sidx >= 0) and (SymProcSig[sidx] >= 0))) then needAddr := True;
    end;
  if not needAddr then Exit;

  for i := 0 to nArgs-1 do
    if procCand[i] then retryTypes[i] := tyPointer else retryTypes[i] := argTypes[i];
  if qUnit >= 0 then pi := MatchProcCallInUnit(name, qUnit, nArgs, retryTypes)
  else pi := MatchProcCall(name, nArgs, retryTypes, qUnit = -1);
  if pi < 0 then Exit;   { retry failed -> leave the original result (genuine type error) }
  Result := pi;

  currArg := argsHead;
  for i := 0 to nArgs-1 do
  begin
    exprNode := ASTLeft[currArg];
    sidx := Procs[pi].Params[i].SymIdx;
    if procCand[i] and
       ((ParamStoredKind(pi, i) = tyPointer) or
        (ProcParamProcSig[pi * MAX_PROC_PARAMS + i] >= 0) or
        ((sidx >= 0) and (SymProcSig[sidx] >= 0))) then
    begin
      { Replace the call node with a fresh AN_PROCADDR (a clean node, like the
        explicit `@F` path) rather than retagging the AN_CALL in place -- the
        call node carries other AST fields that AN_PROCADDR codegen would
        misread. The callee proc index is the call node's ASTIVal. }
      node := AllocNode(AN_PROCADDR);
      ASTIVal[node] := ASTIVal[exprNode];
      ASTTk[node] := Ord(tyPointer);
      ASTLeft[currArg] := node;
    end;
    currArg := ASTRight[currArg];
  end;
end;

{ A SET LITERAL THAT THE CHOSEN CANDIDATE RECEIVES IN AN ARRAY PARAMETER IS AN
  ARRAY CONSTRUCTOR, AND NOTHING ELSE IT COULD BE.

  `[...]` is ambiguous by construction in this dialect and only the receiving
  parameter disambiguates it. The METHOD path settles that BEFORE parsing:
  FindUMethOverloadAhead reads the bracket's element class off the TOKENS
  (ArgListBracketElemMask / BracketCandRank, a scoring table measured against a
  72-row fpc 3.2.2 matrix) and hands the chosen Procs[] row to
  TryParseBracketArgForSlot, so the argument is parsed as a constructor in the
  first place. The FREE path has no equivalent and never consults that table --
  measured 2026-09-17, and it is the whole of the divergence:

    type TC = class ... P(const c: AnsiString) / P(const c: array of AnsiString)
    o.P([''x''])   fpc 2, pxx 2   -- `array count=1 [0]=x`, byte-identical
    P([''x''])     fpc 2, pxx REFUSES / passes a set

  Same two candidates, same literal, two spellings. So this is the sibling
  spelling again (normalise-dont-special-case.md), not a missing rule: the rule
  exists, is measured, and one of the two doors was never wired to it.

  THIS HALF IS THE SILENT ONE. Once the matcher has NAMED an array parameter for
  a set-literal node, the node is provably an array constructor -- a set cannot
  bind to an open array at all -- so the retag is unconditional there and needs
  no appeal to what the elements are. Without it the callee reads the set''s
  32-byte mask as an array handle: measured, `Length(c)` came back
  17297991344808736 while the call had selected the RIGHT overload and printed
  fpc''s own answer beside it. That is the shape that reads as fixed.

  A WRAPPER, because the inner function has five exits and every one of them
  leaves Result holding the final match. A retag written inside it would have to
  be repeated at each, which is the second path that stays broken.

  THREE GUARDS, each closing a shape the retag must not touch:
  - `ParamElemKind <> tySet`, so an `array of TSomeSet` keeps set elements.
  - ParamIsVarRecArray: `array of const` carries TVarRec, not a plain element
    type, and its own door builds the record list.
  - SetLitElemsArePlain: a literal holding a RANGE (`[1..3]`) is a set and
    cannot be an element list, which is the guard every other RetagSetLitAsArrayCtor
    caller already asks.

  What it deliberately does NOT do is make an array candidate WIN where the set
  reading matched -- the match is already decided when this runs, so
  `Q([fA])` with both a set and an `array of Integer` candidate keeps answering
  the set, which is fpc''s answer and cost nothing before.
  bug-p-an-array-constructor-in-argument-position-is-typed-as-a-set }
function SetLitArgElemTk(node: Integer): TTypeKind;
{ The ELEMENT kind an `[...]` argument would have AS AN ARRAY CONSTRUCTOR, or
  tyUnknown when it has no single answer.

  Read off the parsed ELEMENTS, not off the tokens, because by the time the free
  path matches, the argument is an AST node and the token stream has moved on --
  the METHOD path answers the same question from tokens (BracketArgElemClass)
  precisely because it runs BEFORE the parse.

  MIXED STRING WIDTHS COLLAPSE TO tyAnsiString, and that row is the whole reason
  this is not just "the first element''s kind": a ONE-character literal folds as
  a Char, so `[''x'', ''yy'']` presents tyChar then tyAnsiString -- two kinds for
  one list that fpc binds to a single `array of AnsiString`. Anything else mixed
  answers tyUnknown and the retry does not run, which leaves the ordinary
  diagnostic rather than guessing an element type. `[]` is tyUnknown too: an
  empty literal names no element type and is a legitimate empty SET.

  NOT A SECOND CLASSIFIER. It answers a narrower question than
  BracketArgElemClass (a kind, not a class) and is used for one thing: the type
  presented in the retry below. The scoring table stays the method path''s. }
var item, el: Integer; tk, first: TTypeKind; allStr, allNum, anyFlt, mixed: Boolean;
begin
  Result := tyUnknown;
  if (node < 0) or (ASTKind[node] <> AN_SET_LIT) then Exit;
  item := ASTLeft[node];
  if item = -1 then Exit;
  first := tyUnknown; allStr := True; allNum := True; anyFlt := False; mixed := False;
  while item <> -1 do
  begin
    el := ASTLeft[item];
    if el < 0 then Exit;
    tk := IntToTypeKind(ASTTk[el]);
    if tk = tyUnknown then Exit;
    if first = tyUnknown then first := tk
    else if tk <> first then mixed := True;
    if not ((tk = tyChar) or (tk = tyString) or (tk = tyAnsiString) or
            (tk = tyShortString) or (tk = tyFixedString)) then allStr := False;
    if (tk = tyDouble) or (tk = tySingle) then anyFlt := True
    else if not TypeIsMachineInt(tk) then allNum := False;
    item := ASTRight[item];
  end;
  if not mixed then Result := first
  else if allStr then Result := tyAnsiString
  else if allNum and IsPascalFrontend then
  begin
    if anyFlt then Result := tyDouble else Result := tyInt64;
  end;
end;

procedure RetagSetLitArgsForProc(procIdx, nArgs, argsHead: Integer);
{ TWO DOORS REACH THIS, WHICH IS WHY IT IS A ROUTINE AND NOT A LOOP INSIDE ONE
  OF THEM. A free call's candidate is named either by MatchCallDelphiProcAddr or
  -- when the call omits a trailing defaulted argument -- by
  TryFillTrailingDefaults, and only the first of those is the one anybody thinks
  of. Measured 2026-09-17: with the retag written into the matcher alone,
  `P([''x''])` against a pair whose second candidate carries `k: Integer = 0`
  still reported Length(c) = 17297991344808736, because that call never went
  through the matcher at all. Wiring one door and not the other is the defect
  this ticket is about, one layer up. }
var i, currArg, node, d: Integer; ek: TTypeKind;
begin
  if (procIdx < 0) or (procIdx >= ProcCount) then Exit;
  currArg := argsHead;
  i := 0;
  while (currArg >= 0) and (i < nArgs) and (i < MAX_PROC_PARAMS) do
  begin
    node := ASTLeft[currArg];
    { ...and an element list the PARSER already built as an open-array
      constructor (TryParseBracketArgForSlot) took its ELEMENT SHAPE from the
      candidate visible at parse time, which is the first one declared -- the
      shape has to be fixed before the elements can be parsed. When the call
      resolves to an overload whose element is a dynamic array where that one's
      was a scalar (or the reverse), the elements are the same expressions and
      only the encoding in ASTSOffset differs, so re-stamp it from the routine
      actually chosen: `P(a: array of LongInt)` + `P(a: array of TLA)` built
      `P([x, y])` as a list of LongInts and refused it. Fixed rows (> 0) are
      parsed differently and are left alone. bug-p-an-open-array-of-a-dynamic-array-and-an-open-array-of-its-element-are-one-signature }
    if (node >= 0) and (ASTKind[node] = AN_ARRAY_CTOR) and
       (ASTCtorDynDepth[node] = 0) and (ASTSOffset[node] <= 0) and
       (i < Procs[procIdx].ParamCount) and Procs[procIdx].Params[i].IsArray and
       (ProcParamDynDepth[procIdx * MAX_PROC_PARAMS + i] = 0) and
       (OpenArrayCtorRowLen(procIdx, i) <= 0) then
    begin
      ASTSOffset[node] := OpenArrayCtorRowLen(procIdx, i);
      if TypeIsFrozenString(ParamElemKind(procIdx, i)) then
        ASTSLen[node] := ProcParamStrCap[procIdx * MAX_PROC_PARAMS + i];
    end;
    if (node >= 0) and (ASTKind[node] = AN_SET_LIT) and
       (i < Procs[procIdx].ParamCount) and
       Procs[procIdx].Params[i].IsArray and
       (not ParamIsVarRecArray(procIdx, i)) and
       SetLitElemsArePlain(node) then
    begin
      ek := ParamElemKind(procIdx, i);
      if (ek <> tyUnknown) and (ek <> tySet) then
      begin
        d := ProcParamDynDepth[procIdx * MAX_PROC_PARAMS + i];
        if d < 1 then d := 1;
        RetagSetLitAsArrayCtor(node, ek, d, ProcParamStrCap[procIdx * MAX_PROC_PARAMS + i]);
      end;
    end;
    currArg := ASTRight[currArg];
    Inc(i);
  end;
end;

function BracketElemAlternative(tk: TTypeKind; n: Integer): TTypeKind;
{ The n-th (from 1) other array element kind that elements of kind tk convert
  to, nearest first; tyUnknown after the last. }
begin
  Result := tyUnknown;
  if TypeIsMachineInt(tk) then
    case n of
      1: Result := tyInteger;
      2: Result := tyInt64;
      3: Result := tyUInt32;
      4: Result := tyUInt64;
      5: Result := tyInt16;
      6: Result := tyUInt16;
      7: Result := tyInt8;
      8: Result := tyUInt8;
      9: Result := tyDouble;
      10: Result := tySingle;
      11: Result := tyVariant;
    end
  else if (tk = tyDouble) or (tk = tySingle) then
    case n of
      1: Result := tyDouble;
      2: Result := tySingle;
      3: Result := tyVariant;
    end
  else if (tk = tyChar) or PasIsStrKind(tk) then
    case n of
      1: Result := tyAnsiString;
      2: Result := tyString;
      3: Result := tyVariant;
    end
  else if (tk = tyBoolean) and (n = 1) then Result := tyVariant;
end;

function MatchCallProcAddrRetry(const name: AnsiString; qUnit, nArgs, argsHead: Integer;
  const argTypes: array of TTypeKind): Integer; forward;

function MatchCallDelphiProcAddr(const name: AnsiString; qUnit, nArgs, argsHead: Integer;
  const argTypes: array of TTypeKind): Integer;
{ `System.Val(s, v, c)` in a routine that is a Val itself: the runtime's.
  bug-p-a-system-qualified-call-binds-the-programs-own-routine }
var was: Boolean;
begin
  was := MatchSystemOnly;
  MatchSystemOnly := (qUnit = -2) and PasSourceNow and SystemHasProc(name);
  Result := MatchCallProcAddrRetry(name, qUnit, nArgs, argsHead, argTypes);
  MatchSystemOnly := was;
end;

function MatchCallProcAddrRetry(const name: AnsiString; qUnit, nArgs, argsHead: Integer;
  const argTypes: array of TTypeKind): Integer;
{ ...AND THE ARM WHERE NO CANDIDATE IS EVER NAMED, which the retag alone cannot
  reach. `P([''x''])` against `P(const c: AnsiString)` + `P(const c: array of
  AnsiString)` -- no defaults, nothing to fall back to -- fails the match
  outright, so there is no chosen parameter to retag from and pxx refused where
  fpc answers 2. THE SAME CALL AS A METHOD ALREADY WORKED, byte-identically to
  fpc, which is what says this is one door missing and not a missing rule.

  A RETRY, on the failed match only, in the shape this function already uses
  twice (litRetry for value-typed integer literals, pcharRetry for
  PChar->string). That placement is the whole safety argument and it is
  structural rather than a guard: where the SET reading matched, this never
  runs. `Q([fA])` with both a `TF` set candidate and an `array of Integer` one
  keeps answering 1 -- fpc''s answer, and the row the previous attempt at this
  ticket correctly refused to regress.

  MatchArgArray IS FORCED, and without it the retry picks the wrong candidate
  rather than failing. Presenting `[''x'']` as tyChar alone makes it compatible
  with the `AnsiString` parameter too (char->string is a PREFERRED conversion,
  rank 1), so both candidates match and declaration order decides -- answering 1
  where fpc answers 2. The channel is what refuses an array-shaped argument at a
  scalar parameter, which is the same discrimination the free path already
  relies on for a real array variable. ElemTk stays tyUnknown: "unconstrained",
  since the literal''s own element kind is the thing being offered, not a
  second constraint on it.
  bug-p-an-array-constructor-in-argument-position-is-typed-as-a-set }
var i, currArg, node, round: Integer; anySet, quiet0, more: Boolean; ek: TTypeKind;
    retry, first: array[0..MAX_PROC_PARAMS-1] of TTypeKind;
begin
  Result := MatchCallDelphiProcAddrInner(name, qUnit, nArgs, argsHead, argTypes);
  if (Result < 0) and DelphiMode and (nArgs > 0) and (nArgs <= MAX_PROC_PARAMS) then
  begin
    { mode delphi: the results of procedural values in place of the values }
    anySet := False;
    currArg := argsHead;
    for i := 0 to nArgs - 1 do
    begin
      retry[i] := argTypes[i];
      first[i] := tyUnknown;
      node := ProcValueCalled(ASTLeft[currArg]);
      if node <> ASTLeft[currArg] then
      begin
        retry[i] := IntToTypeKind(ASTTk[node]);
        first[i] := tyPointer;
        anySet := True;
      end;
      currArg := ASTRight[currArg];
    end;
    if anySet then
    begin
      quiet0 := MatchQuiet;
      MatchQuiet := True;
      currArg := argsHead;
      for i := 0 to nArgs - 1 do
      begin
        if first[i] = tyPointer then ASTLeft[currArg] := ProcValueCalled(ASTLeft[currArg]);
        currArg := ASTRight[currArg];
      end;
      Result := MatchCallDelphiProcAddrInner(name, qUnit, nArgs, argsHead, retry);
      MatchQuiet := quiet0;
      if Result < 0 then
      begin
        currArg := argsHead;
        for i := 0 to nArgs - 1 do
        begin
          if first[i] = tyPointer then ASTLeft[currArg] := ASTRight[ASTLeft[currArg]];
          currArg := ASTRight[currArg];
        end;
      end;
    end;
  end;

  if (Result < 0) and (nArgs > 0) and (nArgs <= MAX_PROC_PARAMS) then
  begin
    anySet := False;
    currArg := argsHead;
    for i := 0 to nArgs - 1 do
    begin
      retry[i] := argTypes[i];
      node := ASTLeft[currArg];
      if (node >= 0) and (ASTKind[node] = AN_SET_LIT) and SetLitElemsArePlain(node) then
      begin
        ek := SetLitArgElemTk(node);
        if ek <> tyUnknown then
        begin
          retry[i] := ek;
          anySet := True;
        end
        else if IsPascalFrontend and (ASTLeft[node] < 0) then
        begin
          { `[]`: an array of anything, which is what nil is }
          retry[i] := tyPointer;
          anySet := True;
        end;
      end;
      currArg := ASTRight[currArg];
    end;

    { The elements' own kind first, then every other element kind they convert
      to: `[5, 3]` is an `array of Word` or `array of Double` list too.
      bug-p-a-bracket-argument-only-matches-an-array-of-its-elements-own-type }
    for i := 0 to nArgs - 1 do first[i] := retry[i];
    round := 0;
    more := anySet;
    while more do
    begin
      currArg := argsHead;
      for i := 0 to nArgs - 1 do
      begin
        FillMatchArgChannelsAt(i, ASTLeft[currArg], retry[i]);
        if retry[i] <> argTypes[i] then
        begin
          MatchArgArray[i] := True;
          MatchArgArrayElemTk[i] := tyUnknown;
          if retry[i] = tyPointer then MatchArgNil[i] := True;
        end;
        currArg := ASTRight[currArg];
      end;
      MatchArgRecValid := True;
      MatchArgAliasValid := True;
      MatchArgNilValid := True;
      MatchArgScalarValid := True;
      MatchArgArrayValid := True;
      MatchArgElemValid := True;
      quiet0 := MatchQuiet;
      MatchQuiet := True;   { a failed retry must leave the caller''s diagnostic alone }
      if qUnit >= 0 then Result := MatchProcCallInUnit(name, qUnit, nArgs, retry)
      else Result := MatchProcCall(name, nArgs, retry, qUnit = -1);
      MatchQuiet := quiet0;
      MatchArgRecValid := False;
      MatchArgAliasValid := False;
      MatchArgNilValid := False;
      MatchArgScalarValid := False;
      MatchArgArrayValid := False;
      MatchArgElemValid := False;
      more := False;
      if (Result < 0) and IsPascalFrontend then
      begin
        Inc(round);
        for i := 0 to nArgs - 1 do
          if first[i] <> argTypes[i] then
          begin
            ek := BracketElemAlternative(first[i], round);
            if ek <> tyUnknown then
            begin
              retry[i] := ek;
              more := True;
            end;
          end;
      end;
    end;
  end;

  RetagSetLitArgsForProc(Result, nArgs, argsHead);
end;

function TryElideVariadicBrackets(const name: AnsiString; qUnit: Integer;
  var nArgs, argsHead, lastArg: Integer;
  const argTypes: array of TTypeKind): Integer;
{ Variadic bracket-elision. `Log('x=', x, ' y=', y)` against
  `procedure Log(const a: array of const)` becomes `Log(['x=', x, ' y=', y])`,
  which is what makes ANY user-defined variadic routine ergonomic -- Log,
  Format, Assert -- and not just a future library writeln.
  Phase 1 of feature-writeln-as-library.

  THE VARIADIC FORM IS A FALLBACK, and that is why this is called from the
  `procIdx < 0` arm beside TryFillTrailingDefaults rather than from the
  argument loop. Two things follow from the placement, and the second is the
  one that matters:

  1. It is the ticket's ambiguity rule for free. "Only elide when no
     non-variadic overload matches; prefer an exact non-variadic match" IS
     "run after MatchCallDelphiProcAddr has already failed".

  2. IT CANNOT CHANGE THE MEANING OF A PROGRAM THAT COMPILES TODAY, by
     construction rather than by care -- every call it can see is one that
     errors without it. The case that would otherwise worry me is `array of
     const` PASS-THROUGH (calling `Inner(a)` from inside
     `Outer(const a: array of const)`), which must stay a forward of the same
     vector and must never become `Inner([a])`. Checked by running it: it
     resolves, so procIdx >= 0 and this is never reached.

  The elided slot is picked LARGEST-FIRST -- most fixed parameters bound is the
  most specific reading -- and each candidate slot is committed, re-resolved
  through the real resolver, and rolled back on refusal. Nothing here decides
  whether a call MATCHES; MatchCallDelphiProcAddr does, on a chain that has
  been rewritten into the shape it already understands. So a candidate scan
  that is too loose costs a rejected retry, never a wrong bind. }
var i, vi, cand, prevNode, tailHead, newArg, k, n: Integer;
    savedHead, savedLast, savedRight, savedN: Integer;
    savedReport: AnsiString;
    tryTypes: array[0..MAX_PROC_PARAMS-1] of TTypeKind;
begin
  Result := -1;
  { No builtinheap unit means no TVarRec to build, and the declaration site
    (pasparser_proc.inc) has already refused the parameter. }
  if (TVarRecId = REC_NONE) or (nArgs >= MAX_PROC_PARAMS) then Exit;

  { THE RETRY IS SPECULATIVE, SO ITS DIAGNOSTIC MUST BE TOO. Every retry below
    goes through the real resolver, and MatchProcCall writes OverloadReport as
    a side effect on the way out -- so a retry that FAILS leaves the caller's
    `no overload of Q matches these arguments` describing the list this
    function invented, not the one the programmer wrote. Restored on the
    failure path for exactly the reason the argument chain itself is rolled
    back; the success path never reaches an error.

    Measured 2026-09-07 on `Q(n, n, ar)` against
    `Q(a: Integer; c: TCls; r: TArrR)`: the report's third argument read
    `record` where the method half read `array of record`, because the reported
    channels described an AN_VARREC_ARRAY this function had spliced in. The
    two halves of the report were consistent with each other all along --
    each was correct about a DIFFERENT argument list.

    Note the candidate scan below is deliberately loose (ParamIsVarRecArrayAt
    answers for ANY open array of a record, so a plain `array of TR` parameter
    is scanned too). That costs a rejected retry and never a wrong bind, which
    is its stated contract -- but the rejected retry is exactly what was
    overwriting the diagnostic, so the looseness was free only until something
    downstream of it was read.
    bug-p-the-two-halves-of-an-overload-report-spell-an-array-argument-differently }
  savedReport := OverloadReport;

  for vi := nArgs downto 0 do
  begin
    cand := -1;
    for i := 0 to ProcCount - 1 do
      if ((Procs[i].Name = name) or
          ((not ProcCaseSensitive[i]) and CaseEqual(Procs[i].Name, name))) and
         ((qUnit < 0) or (ProcUnitIdx[i] = qUnit)) and
         (Procs[i].ParamCount = vi + 1) and ParamIsVarRecArrayAt(i, vi) then
      begin
        cand := i;
        Break;
      end;
    if cand < 0 then Continue;

    { walk to the splice point: prevNode = arg vi-1, tailHead = arg vi }
    prevNode := -1;
    n := argsHead;
    for k := 0 to vi - 1 do
    begin
      prevNode := n;
      n := ASTRight[n];
    end;
    tailHead := n;                 { -1 when vi = nArgs, i.e. an elided `[]` }

    { Do not double-wrap an already-bracketed call. It should be unreachable --
      such a call resolves and never gets here -- but a wrap of a wrap would be
      silently accepted by the resolver, so it is refused where it is cheap. }
    if (vi + 1 = nArgs) and (tailHead >= 0) and
       ((ASTKind[ASTLeft[tailHead]] = AN_VARREC_ARRAY) or
        (ASTKind[ASTLeft[tailHead]] = AN_ARRAY_CTOR)) then Continue;

    savedHead := argsHead; savedLast := lastArg; savedN := nArgs;
    savedRight := -1;
    if prevNode >= 0 then savedRight := ASTRight[prevNode];

    newArg := AllocNode(AN_ARG);
    ASTLeft[newArg]  := MakeVarRecArrayFromArgs(tailHead);
    ASTRight[newArg] := -1;
    if prevNode >= 0 then ASTRight[prevNode] := newArg else argsHead := newArg;
    lastArg := newArg;
    nArgs := vi + 1;

    for k := 0 to vi - 1 do tryTypes[k] := argTypes[k];
    tryTypes[vi] := tyRecord;

    Result := MatchCallDelphiProcAddr(name, qUnit, nArgs, argsHead, tryTypes);
    if Result >= 0 then Exit;

    { roll back -- the tail chain itself was never edited, only unlinked }
    argsHead := savedHead; lastArg := savedLast; nArgs := savedN;
    if prevNode >= 0 then ASTRight[prevNode] := savedRight;
  end;
  OverloadReport := savedReport;
  Result := -1;
end;

{ Compile-time low/high bound of a built-in ordinal type. Returns False for a
  non-ordinal (float/string/record/etc). Ranges match FPC.

  The old second sentence said UInt64/NativeInt high "is left unsupported
  (returns False)", and the arms below have answered both for some time -- the
  comment was describing the code it was written against, not the code beneath
  it. Corrected rather than deleted, because the REASON it said so is still
  live and is what those arms document: 2^64-1 does not fit the Int64 this
  returns, so the bit pattern comes back as -1 and the value is only correct if
  the caller knows the type is unsigned. Both callers do. }
{ The two kinds whose values do not fit the Int64 the const evaluator carries,
  so the bit pattern is exact and only the INTERPRETATION differs. Everything
  that folds a constant asks this before choosing signed or unsigned semantics;
  it is one predicate rather than a repeated pair of comparisons so the set
  cannot drift between the fold sites.
  feature-p-const-evaluator-carries-unsigned-64-bit }
function TkIsUnsigned64(tk: TTypeKind): Boolean;
begin
  TkIsUnsigned64 := (tk = tyUInt64) or (tk = tyNativeUInt);
end;

function OrdinalTypeBound(tk: TTypeKind; wantHigh: Boolean; var v: Int64): Boolean;
begin
  Result := True;
  case tk of
    tyUInt8:   if wantHigh then v := 255 else v := 0;
    tyInt8:    if wantHigh then v := 127 else v := -128;
    tyUInt16:  if wantHigh then v := 65535 else v := 0;
    tyInt16:   if wantHigh then v := 32767 else v := -32768;
    tyUInt32:  if wantHigh then v := 4294967295 else v := 0;
    tyInt32:   if wantHigh then v := 2147483647 else v := -2147483647 - 1;
    tyInteger: if wantHigh then v := 2147483647 else v := -2147483647 - 1;
    tyInt64:   if wantHigh then v := 9223372036854775807 else v := -9223372036854775807 - 1;
    { The 64-bit ALIASES answered nothing at all, so `High(NativeInt)` and
      `High(PtrInt)` — the idiomatic way FPC code spells a machine-word bound —
      were rejected with "expected an ordinal type name" while `High(Int64)`
      was fine. bug-p-high-low-reject-the-64-bit-type-aliases }
    tyNativeInt: if wantHigh then v := 9223372036854775807 else v := -9223372036854775807 - 1;
    { The UNSIGNED 64-bit names were refused for a real reason, now answered
      rather than removed: 2^64-1 does not fit the Int64 this returns, so the
      bit pattern comes back as -1 and the VALUE is only correct if the caller
      knows the type is unsigned. Both callers do, and both say so —
      TryFoldHighLowType stamps ASTTk with `btk`, and TryConstHighLowValue
      publishes it through CEOrdTk, which ConstEvalTerm/Add/ConstEval then read
      to pick unsigned div/mod/shr and unsigned ordering. Without that half this
      would be exactly the wrong answer the old comment here warned about
      (`High(QWord) div 2` = 0 rather than 2^63-1), which is why the two halves
      landed together. feature-p-const-evaluator-carries-unsigned-64-bit }
    tyUInt64:     if wantHigh then v := -1 else v := 0;   { -1 = $FFFFFFFFFFFFFFFF }
    tyNativeUInt: if wantHigh then v := -1 else v := 0;
    tyBoolean: if wantHigh then v := 1 else v := 0;
    tyChar:    if wantHigh then v := 255 else v := 0;
    { The two character kinds CARVED OUT of integer kinds, and both were missing
      here for the same reason the variant unbox lists were: this case was
      COMPLETE when written. A WideChar variable was tyUInt16 (listed above,
      and 65535 is its right answer) and a UCS4Char was a 32-bit integer kind,
      so giving each its own kind took it silently out of a case that still
      reads as correct. `High(WideChar)` answered `undefined variable
      (WideChar)` -- not a wrong bound, a rejected NAME, because the caller
      reads a False here as "not an ordinal type name at all" and falls through
      to the variable path. fpc 3.2.2 answers 65535/0 and 1114111/0.

      1114111 is $10FFFF, the largest Unicode code POINT, and it is what fpc
      answers -- not 4294967295, which is what the 4-byte storage would suggest
      and what deriving the bound from the width would have produced. The bound
      is a statement about the range of the type, not about its slot. }
    tyWideChar: if wantHigh then v := 65535 else v := 0;
    tyUCS4Char: if wantHigh then v := 1114111 else v := 0;
  else
    Result := False;
  end;
end;

{ Map a built-in ordinal TYPE name to its TTypeKind, or tyUnknown if the name is
  not a (supported) ordinal builtin. Covers the names that lex as tkIdent (the
  dedicated type tokens are handled directly via ParseTypeKind). }
{ The built-in POINTER type names (PInteger, PByte, PDouble, ...): the type they point AT, or
  tyUnknown if the name is not one of them. Element rec is never a record here.

  These are consulted ONLY AFTER FindTypeAlias misses, everywhere they are used. That ordering is
  the whole safety property, and it is not optional: registering them as real aliases up front
  looks right, compiles, and SILENTLY BREAKS THE COMPILER -- FindTypeAlias scans forward and
  returns the FIRST match, so a pre-registered builtin shadows the source's own declaration, and
  this compiler declares `PWord = ^NativeInt` (the machine word). The self-host byte-identical
  gate is what caught that. See bug-pascal-builtin-pointer-type-cast. }
function BuiltinPtrNameIsWide(const nm: AnsiString): Boolean;
{ the pointee's characters, for the tyAnsiString names of the table below }
begin
  Result := False;
  if CaseEqual(nm, 'pwidestring') or CaseEqual(nm, 'punicodestring') then
    Result := PasDefineExists('PXX_WIDE_PAYLOAD');   { as the WideString name itself }
end;

function BuiltinPtrNameIsWideStr(const nm: AnsiString): Boolean;
begin
  Result := CaseEqual(nm, 'pwidestring') or CaseEqual(nm, 'punicodestring');
end;

function BuiltinPtrNameElemTk(const nm: AnsiString): TTypeKind;
begin
  if CaseEqual(nm, 'pinteger') or CaseEqual(nm, 'plongint') or CaseEqual(nm, 'pint32') then Result := tyInt32
  else if CaseEqual(nm, 'pshortint') or CaseEqual(nm, 'pint8') then Result := tyInt8
  else if CaseEqual(nm, 'psmallint') or CaseEqual(nm, 'pint16') then Result := tyInt16
  else if CaseEqual(nm, 'pbyte') or CaseEqual(nm, 'puint8') then Result := tyUInt8
  else if CaseEqual(nm, 'pword') or CaseEqual(nm, 'puint16') then Result := tyUInt16
  else if CaseEqual(nm, 'pcardinal') or CaseEqual(nm, 'plongword') or CaseEqual(nm, 'pdword') or CaseEqual(nm, 'puint32') or
          CaseEqual(nm, 'pucs4char') then Result := tyUInt32
  else if CaseEqual(nm, 'pint64') then Result := tyInt64
  else if CaseEqual(nm, 'pqword') or CaseEqual(nm, 'puint64') then Result := tyUInt64
  { `psizeint`/`psizeuint` are here because THIS TABLE WAS THE THIRD ONE TO BE
    MISSING THEM, and the drift is documented two doors down in this same file:
    BuiltinScalarTypeKind carried `sizeuint` and BuiltinTypeNameTk did not, and
    the comment there says the two tables serve DIFFERENT DOORS so nothing
    failed loudly. Same shape again -- both scalar tables now know SizeInt and
    SizeUInt, and the POINTER table knew neither, so `SizeUInt(v)` worked while
    `PSizeUInt` was `unknown type`. Measured 2026-09-10: it is the first failure
    of most of FPC's compiler units once bitsizeof is out of the way, and
    PSizeUInt is FPC's System-unit `^SizeUInt` and nothing more.
    (Adding a name here is safe only because this table is consulted AFTER
    FindTypeAlias misses -- see the note at the head of this function, and the
    self-host break that established it.) }
  else if CaseEqual(nm, 'pnativeint') or CaseEqual(nm, 'pptrint')
       or CaseEqual(nm, 'psizeint') then Result := tyNativeInt
  else if CaseEqual(nm, 'pnativeuint') or CaseEqual(nm, 'pptruint')
       or CaseEqual(nm, 'psizeuint') then Result := tyNativeUInt
  else if CaseEqual(nm, 'psingle') then Result := tySingle
  else if CaseEqual(nm, 'pdouble') or CaseEqual(nm, 'pextended') or
          CaseEqual(nm, 'pdatetime') or CaseEqual(nm, 'pdate') then Result := tyDouble
  else if CaseEqual(nm, 'pcurrency') then Result := tyCurrency
  else if CaseEqual(nm, 'pboolean') then Result := tyBoolean
  else if CaseEqual(nm, 'pvariant') or CaseEqual(nm, 'polevariant') then Result := tyVariant
  else if CaseEqual(nm, 'ppointer') or CaseEqual(nm, 'pcodepointer') or
          CaseEqual(nm, 'ppchar') or CaseEqual(nm, 'ppansichar') or
          CaseEqual(nm, 'pppchar') or CaseEqual(nm, 'pppansichar') then Result := tyPointer
  { PShortString — FPC's typinfo/fpcunit method-name tables are built out of it
    (`TMethodNameRec.name : pshortstring`). tyChar for PAnsiChar/PChar is deliberately
    NOT here: PChar has its own dedicated handling (PChar<->string conversions, the
    NUL-terminated model), and routing it through the generic builtin-pointer alias
    would bypass that. }
  { PShortString answers what `ShortString` itself answers: tyShortString, the
    one-byte length prefix. The two names must move together. They did not in
    phase 4 (fd186a975), and `PShortString(p)^` then read an 8-byte length and
    the characters 8 bytes in: `Length` 122511465736197, no diagnostic.
    bug-p-a-pshortstring-deref-reads-chars-at-the-wrong-prefix-offset
    bug-p-pshortstring-still-has-the-old-length-prefix }
  else if CaseEqual(nm, 'pshortstring') then Result := tyShortString
  { not a pointer to write `^` after, but the same shape: TClass(p).ClassName }
  else if CaseEqual(nm, 'tclass') then Result := tyClass
  else if CaseEqual(nm, 'pansistring') or CaseEqual(nm, 'putf8string') or
          CaseEqual(nm, 'prawbytestring') or CaseEqual(nm, 'pstring') or
          BuiltinPtrNameIsWideStr(nm) then Result := tyAnsiString
  else Result := tyUnknown;
end;

{ Every built-in SCALAR type name, in ONE place: the kind it denotes, or
  tyUnknown for a name that is not one. The sibling of BuiltinPtrNameElemTk
  above, and consulted under the same rule — only after FindTypeAlias misses,
  so a source or RTL declaration of the name still wins.

  It exists because the table used to exist TWICE and the two copies disagreed.
  ParseTypeKind (pasparser_decl.inc) knew ~40 names; the built-in typecast in
  pasparser_expr.inc knew ~12. A name added to the first did not become
  CASTABLE, so `var b: ByteBool` compiled and `ByteBool(2)` was
  "undefined variable (ByteBool)" — along with WordBool, LongBool, Comp,
  ValReal, TDateTime, Currency, SizeUInt, UTF8String, RawByteString, OleVariant
  and CodePointer, every one of them a legal cast in FPC. And where the two
  overlapped they did not always answer the same thing: the cast chain called
  `longint` tyInteger, `nativeint`/`ptrint` tyInt64 and `nativeuint`/`ptruint`
  tyUInt64. The declaration's answers won the merge, because a cast that
  produces a different kind from the DECLARATION of the same name means one of
  them is wrong, and NativeInt is pointer-sized by definition — tyInt64 is
  simply false on every 32-bit target.
  bug-a-the-builtin-type-name-table-exists-twice-and-the-two-disagree

  Only side-effect-free names live here. `shortstring` (sets LastTypeStrCap),
  `pwidechar` / `pchar` / `object` (set LastTypePointerElemTk), `textfile`,
  `file` and the promotable-int family keep their own arms at the declaration
  site, because they do more than name a kind. }
function BuiltinScalarTypeKind(const nm: AnsiString): TTypeKind;
begin
  { The keyword-token builtins BY NAME. The real lexer tokenizes these as
    tkBoolean_T/tkInteger_T/..., so a DECLARATION reaches them here only from a
    synthetic token stream that spells them as plain identifiers — the
    parallel-for capture accessor (`capj: ^Boolean` built via NestStrOff) being
    the one in-tree producer, and without the mapping a captured Boolean deref
    re-typed as Integer (bug-parallel-for-captured-boolean-loses-type). A
    TYPECAST reaches them by name every time. }
  if CaseEqual(nm, 'boolean') then Result := tyBoolean
  else if CaseEqual(nm, 'integer') then Result := tyInteger
  else if CaseEqual(nm, 'char') or CaseEqual(nm, 'ansichar') then Result := tyChar
  else if CaseEqual(nm, 'shortint') or CaseEqual(nm, 'int8') then Result := tyInt8
  else if CaseEqual(nm, 'byte') or CaseEqual(nm, 'uint8') then Result := tyUInt8
  else if CaseEqual(nm, 'smallint') or CaseEqual(nm, 'int16') then Result := tyInt16
  { FPC's System.TSystemCodePage is `Word` -- a code-page NUMBER (1252, 65001,
    CP_NONE = $FFFF), never a character. It rides in this table rather than in an
    RTL unit because FPC's System is IMPLICIT: cmsgs.pas uses it with nothing but
    `uses globtype`, so a unit declaration could not be reached from there.
    Added to OrdinalNameToTk below as well, so a CAST `TSystemCodePage(x)` and a
    DECLARATION `x: TSystemCodePage` agree -- the two tables are duplicates that
    have drifted before (sizeint/sizeuint were in one and not the other), and
    unifying them is refactor-a-the-const-cast-width-table-is-the-third-copy's
    job, not this row's. }
  else if CaseEqual(nm, 'word') or CaseEqual(nm, 'uint16') or
          CaseEqual(nm, 'tsystemcodepage') then Result := tyUInt16
  else if CaseEqual(nm, 'longint') or CaseEqual(nm, 'int32') or
          CaseEqual(nm, 'thandle') or CaseEqual(nm, 'hresult') then Result := tyInt32
  else if CaseEqual(nm, 'cardinal') or CaseEqual(nm, 'longword') or
          CaseEqual(nm, 'uint32') or CaseEqual(nm, 'dword') then Result := tyUInt32
  else if CaseEqual(nm, 'int64') then Result := tyInt64
  else if CaseEqual(nm, 'qword') or CaseEqual(nm, 'uint64') then Result := tyUInt64
  { pointer-sized by DEFINITION: the cast site used to answer tyInt64/tyUInt64,
    which is wrong on i386, arm32, riscv32 and xtensa }
  else if CaseEqual(nm, 'nativeint') or CaseEqual(nm, 'ptrint') or
          CaseEqual(nm, 'sizeint') or CaseEqual(nm, 'valsint') or
          CaseEqual(nm, 'alusint') then Result := tyNativeInt
  else if CaseEqual(nm, 'nativeuint') or CaseEqual(nm, 'ptruint') or
          CaseEqual(nm, 'sizeuint') or CaseEqual(nm, 'valuint') or
          CaseEqual(nm, 'aluuint') or CaseEqual(nm, 'tthreadid') then Result := tyNativeUInt
  else if CaseEqual(nm, 'pointer') or CaseEqual(nm, 'codepointer') then Result := tyPointer
  { floats. `Real` is the target's native float depth: ESP and riscv32 have no
    hardware double. `Extended` aliases Double on every target
    (feature-extended-alias-or-reject) and `ValReal` is FPC's "widest real". }
  else if CaseEqual(nm, 'real') then Result := RealTypeKind
  else if CaseEqual(nm, 'single') then Result := tySingle
  else if CaseEqual(nm, 'double') or CaseEqual(nm, 'extended') or
          CaseEqual(nm, 'valreal') or CaseEqual(nm, 'tdatetime') or
          CaseEqual(nm, 'tdate') or CaseEqual(nm, 'ttime') then Result := tyDouble
  else if CaseEqual(nm, 'currency') then Result := tyCurrency
  { FPC's sized booleans are C-ABI booleans — a fixed-width integer where
    nonzero means true. They must keep their WIDTH (LongBool 4, WordBool 2,
    ByteBool 1); mapping them onto tyBoolean would silently resize any struct
    or call that crosses to C.

    SIGNED, all three, and that is the C-ABI convention rather than a detail:
    FPC materialises True as ALL BITS SET and reads the value back through a
    signed ordinal, so `Ord(ByteBool(255))` is -1 and `Ord(WordBool(65535))` is
    -1. ByteBool and WordBool were tyUInt8/tyUInt16 and answered 255/65535.
    LongBool was already tyInteger and already agreed -- which is the control
    that says the mechanism here is SIGNEDNESS and not something else
    (measured by frankA, 2026-09-06, against fpc 3.2.2).
    A probe value must exceed the signed range to discriminate: `ByteBool(200)`
    separates the two worlds and `WordBool(200)` does not, because 200 fits a
    signed 16-bit and answers 200 either way.

    The booleanness itself is NOT here. It rides in the SemId channel beside
    the kind (BuiltinScalarSemId below), because the width is already right and
    it was only ever the MEANING that had nowhere to live.
    decide-how-a-type-carries-an-identity-its-kind-cannot-hold }
  else if CaseEqual(nm, 'longbool') then Result := tyInteger
  else if CaseEqual(nm, 'wordbool') then Result := tyInt16
  else if CaseEqual(nm, 'bytebool') then Result := tyInt8
  { ...and the fourth, which was simply ABSENT rather than wrong. Every piece of
    machinery a sized boolean needs already answered for width 8 --
    SemBool(8) = -24 is in defs.inc's own worked example of SEM_BOOL_BASE, and
    BoolStorageTypeKind(8) has always returned tyInt64 -- so `QWordBool` was one
    name missing from two tables while the design behind it was complete. It
    answered `unknown type: QWordBool` (tenum6.pp:6), which reads as an
    unimplemented type and was a gap in an enumeration.
    A rule spelled as a list fails by an ABSENT entry, and the three that were
    present agreed with each other perfectly. }
  else if CaseEqual(nm, 'qwordbool') then Result := tyInt64
  { THE SECOND FAMILY. fpc ships TWO sized-boolean families and we had one:
    Boolean16/32/64 are PASCAL booleans of a larger size, so `Ord(True)` is 1
    and the ordinal reads UNSIGNED -- `Boolean16(65535)` is 65535 where
    `WordBool(65535)` is -1 (fpc 3.2.2, 2026-09-09). Hence tyUInt*, not the
    signed kinds one arm up; the booleanness rides in BuiltinScalarSemId as
    SemPBool, the same way the C-ABI family's does.
    There is no `Boolean8`: plain `Boolean` already is the one-byte Pascal
    boolean, and fpc refuses the spelling.
    feature-p-the-booleannn-family-of-explicit-width-boolean-type-names }
  else if CaseEqual(nm, 'boolean16') then Result := tyUInt16
  else if CaseEqual(nm, 'boolean32') then Result := tyUInt32
  else if CaseEqual(nm, 'boolean64') then Result := tyUInt64
  { WideChar is a UTF-16 code UNIT; UCS4Char is a CODE POINT and converts to a
    string as UTF-8. Distinct kinds on purpose — see defs.inc.

    `UnicodeChar` is FPC's ALIAS OF WIDECHAR (system unit: UnicodeChar =
    WideChar), 2 bytes, not a code point. It sat on the ucs4char line and
    answered 4 — measured against fpc 3.2.2, which answers 2 for both the type
    name and a variable of it. The two kinds differ in more than width: a
    UCS4Char stringifies as the UTF-8 of a code point, and a character above the
    BMP takes TWO UnicodeChars in FPC, so an array of them had a different
    stride AND different contents than the same declaration there.
    bug-p-unicodechar-is-a-4-byte-code-point-and-fpc-makes-it-a-2-byte-code-unit }
  else if CaseEqual(nm, 'widechar') or CaseEqual(nm, 'unicodechar') then Result := tyWideChar
  else if CaseEqual(nm, 'ucs4char') then Result := tyUCS4Char
  else if CaseEqual(nm, 'comp') then Result := tyInt64
  else if CaseEqual(nm, 'variant') or CaseEqual(nm, 'olevariant') then Result := tyVariant
  { unicodestring/widestring: pragmatic alias to the native string type (byte
    semantics). FPC's UTF-16 payload model is a later slice. }
  else if CaseEqual(nm, 'ansistring') or CaseEqual(nm, 'unicodestring') or
          CaseEqual(nm, 'widestring') then
  begin
    if PasDefineExists('PXX_MANAGED_STRING') then
      Result := tyAnsiString
    else
      Result := tyString;
  end
  { UTF8String / RawByteString are unconditionally the managed kind, which is
    what the declaration site has always said. Kept distinct from the arm above
    rather than folded into it: the two differ, and merging tables is exactly
    how the divergence this function exists to end got started. }
  else if CaseEqual(nm, 'utf8string') or CaseEqual(nm, 'rawbytestring') then
    Result := tyAnsiString
  else Result := tyUnknown;
end;

{ The SEMANTIC IDENTITY of a built-in scalar type NAME, or SEM_NONE -- the
  companion to BuiltinScalarTypeKind above and, deliberately, its exact
  shadow: same names, same table, one call site.

  It is a SECOND FUNCTION rather than an out-parameter on the first because
  BuiltinScalarTypeKind has speculative callers -- pasparser_expr.inc asks it
  `<> tyUnknown` merely to test whether a token names a type -- and a lookup
  that also wrote a parser-wide channel would poison the window for whatever
  type is parsed next. That is the same argument BuiltinScalarTypeKind's own
  header makes for staying pure, and it is why the widestring alias break is a
  side effect on the CALLER's arm rather than in the table.

  THE INVARIANT IS THE ORDERING, NOT THE CALLER COUNT -- this paragraph said
  "ONE CALLER, and it must stay one" and there are two now, so the rule is
  restated as the property it was protecting. A caller must reach this table
  only AFTER FindTypeAlias has missed, so a user declaration of the same name
  still wins. Both callers do: ParseTypeKindInner's builtin arm, right where it
  already calls BuiltinScalarTypeKind, and SizedBoolBound below, which sits at
  the two High/Low doors in the slot OrdinalNameToTk already occupies -- the
  builtin ordinal table outranks the alias arm at those doors today, so the new
  arm inherits that precedence rather than introducing one.
  That ordering is load-bearing and inverting it is
  silent -- builtinheap's private `PWord = ^NativeInt` once outranked the
  builtin `PWord = ^UInt16` and wrote eight bytes where the source said two,
  at every -O level -- grep symtab.inc for `consulted BEFORE the builtin`, which
  is where that is written down, and cite it by that string rather than by a
  line number: the line moved, and the stale number was copied five times before
  anyone checked it (frankA, 2026-09-06).
  The hazard a second caller must not create is a SPLIT: a name that is BOTH a
  user alias and a builtin taking its LAYOUT from the user's declaration and
  its MEANING from this table. SizedBoolBound does not split -- it derives the
  storage kind from the width THIS table returns, so both halves of the answer
  come from the same row or neither does.

  Only the sized booleans answer today. Enums never reach here -- an enum is
  not a builtin name -- so this function returning SEM_NONE for everything
  else is not a hole, it is the table saying "no builtin scalar name but the
  sized booleans carries a meaning its kind cannot hold" -- FOUR of them since
  QWordBool joined, and the count is out of this sentence deliberately: it was
  written as "these three" while the fourth was missing from the table below,
  and a comment that states a cardinality goes stale the moment the list grows.
  decide-how-a-type-carries-an-identity-its-kind-cannot-hold }
function BuiltinScalarSemId(const nm: AnsiString): Integer;
begin
  if CaseEqual(nm, 'bytebool') then Result := SemBool(1)
  else if CaseEqual(nm, 'wordbool') then Result := SemBool(2)
  else if CaseEqual(nm, 'longbool') then Result := SemBool(4)
  else if CaseEqual(nm, 'qwordbool') then Result := SemBool(8)
  else if CaseEqual(nm, 'boolean16') then Result := SemPBool(2)
  else if CaseEqual(nm, 'boolean32') then Result := SemPBool(4)
  else if CaseEqual(nm, 'boolean64') then Result := SemPBool(8)
  else Result := SEM_NONE;
end;


{ Low/High of a STRING TYPE, one answer for every spelling that reaches it.

  Placed here, immediately after BuiltinScalarTypeKind, because it CALLS that
  function and the FPC seed build is single-pass -- the same constraint
  gate.sh's forward-decl canary exists to catch. It has no other reason to be
  at this point in the file.

  Written as a shared function rather than an arm in each caller because the
  two High/Low resolvers -- the expression one (TryFoldHighLowType) and the
  constant one (TryConstHighLowValue) -- are already documented as one concept
  in two places that must change together, and each of them asks this question
  twice: once for a builtin NAME and once for a user ALIAS of one. That is four
  sites, which is how the ordinal arms next door came to drift.

  `Low(AnsiString)` = 1 and `Low(ShortString)` = 0 is the string INDEX BASE,
  and the reason Delphi-compat code spells a loop `for i := Low(s) to
  High(s)`. The VARIABLE spelling has answered it correctly all along (the
  hlIsAnsi / hlIsFrozen arms in ParseFactorCore's Low), so `Low(s)` worked
  while `Low(AnsiString)` reported `undefined variable (AnsiString)` -- one
  concept, two spellings, and only the spelling nobody had written a test for
  was missing.

  HIGH OF A MANAGED STRING TYPE RETURNS FALSE ON PURPOSE. fpc 3.2.2 REFUSES
  `High(AnsiString)` ("type identifier not allowed here") because a managed
  string type has no upper bound to report, while it ANSWERS
  `High(ShortString)` = 255 and `High(S10)` = 10 for `S10 = string[10]`,
  because a frozen one does. Measured for all seven spellings before this was
  written; the asymmetry is fpc's, not an omission here.

  `cap` is the frozen capacity (AliasStrCap for an alias, 0 for a bare
  `ShortString`), and 0 means the kind default rather than a zero-length
  string -- the same convention SymStrCap uses. }
function StringTypeBound(strTk: TTypeKind; cap: Integer; wantHigh: Boolean; var v: Int64): Boolean;
begin
  Result := False;
  if TypeIsFrozenString(strTk) then
  begin
    if wantHigh then
    begin
      if cap > 0 then v := cap else v := DEFAULT_STR_CAP;
    end
    else v := 0;
    Result := True;
  end
  else if (strTk = tyString) or (strTk = tyAnsiString) then
  begin
    if wantHigh then Exit;
    v := 1; Result := True;
  end;
end;

{ The string kind a builtin TYPE NAME denotes, or tyUnknown.

  `shortstring` is asked BY NAME rather than left to BuiltinScalarTypeKind,
  which deliberately excludes it: that table holds only side-effect-free names
  and `shortstring` sets LastTypeStrCap. A BOUND needs the prefix convention
  and not the capacity, so asking the name here is right, and routing through
  ParseTypeKind for a capacity nobody reads would not be. }
function StringTypeNameKind(const nm: AnsiString): TTypeKind;
begin
  if CaseEqual(nm, 'shortstring') then Result := tyShortString
  else Result := BuiltinScalarTypeKind(nm);
end;


{ Low/High of a SIZED BOOLEAN type NAME -- ByteBool, WordBool, LongBool,
  QWordBool -- shared by the two High/Low resolvers for the same reason
  StringTypeBound above is shared: they are one concept in two places and they
  change together.

  WHY IT IS AN ARM OF ITS OWN AND NOT A ROW IN THE ORDINAL TABLE.
  OrdinalNameToTk does not hold these names, and its own header already argues
  why it must not delegate to BuiltinScalarTypeKind: that table answers with
  the C-ABI WIDTH, so LongBool comes back tyInteger and `High(LongBool)` would
  be 2147483647. The width there is RIGHT; it is the MEANING the kind cannot
  hold, which is the entire reason BuiltinScalarSemId exists -- so this asks
  the identity table and derives the storage kind back from the width it
  returns, rather than reading the kind table a second time.

  THE VALUES ARE OURS, AND FPC'S ARE NOT A SPECIFICATION HERE.
  Measured against fpc 3.2.2, 2026-09-06: `Int64(High(ByteBool))` is
  9223372036854775807 and `Int64(Low(ByteBool))` is -9223372036854775808 --
  the Int64 extremes, THE SAME PAIR FOR ALL FOUR WIDTHS, for a type whose only
  values fpc itself materialises are 0 and all-bits-set. That is not two
  implementations reporting their own representations honestly: fpc's own
  assembler REFUSES the value fpc's front end just produced -- for `b:
  ByteBool`, `b := Low(ByteBool)` is "Asm: byte value exceeds bounds
  -9223372036854775808" -- while `SizeOf(High(ByteBool))` answers 1. The
  expression has the type and the value does not fit in it. fpc answers 1 and 0
  for plain Boolean, so the sized ones are the ones with no range recorded,
  not a considered choice.

  READING IT THROUGH Ord() HIDES ALL OF THAT, and this file recorded the hidden
  reading first: `Ord(High(ByteBool))` prints -1 and `Ord(Low(ByteBool))`
  prints 0, because the Int64 extremes TRUNCATE to the type's width -- 0x7FFF..
  keeps 0xFF (-1 signed) and 0x8000.. keeps 0x00. Those are exactly the two
  values we return, so the probe that was supposed to establish fpc's answer
  reported agreement with us instead. `WriteLn(Low(ByteBool))` printing TRUE in
  fpc is the tell that survived: the ord is 0 and the untruncated value is not.
  A probe whose right answer collides with the failure value cannot fail --
  CLAUDE.md, "CHOOSE A PROBE WHOSE RIGHT ANSWER DIFFERS FROM THE DEFAULT".

  So: High is True (all bits set, Ord -1) and Low is False (0) -- the bounds of
  the type the caller NAMED, assignable to a variable of it, and what
  `for b := Low(ByteBool) to High(ByteBool)` means. CHOSEN, not tolerated;
  CLAUDE.md, "ON PAR WITH THE LANGUAGE, NOT WITH FPC".

  QWORDBOOL IS WHERE THE TRUNCATION COINCIDENCE STOPS, measured 2026-09-09 and
  worth having beside the paragraph above rather than discovered again. At
  widths 1/2/4 fpc's Int64 extremes truncate to exactly our -1/0 even through an
  Int64() readout -- the ordinal is narrower than the reader -- so the two
  answers agree and the divergence is invisible at every width the original
  measurement used. At width 8 there is nothing left to truncate:
  `Int64(Ord(High(QWordBool)))` is 9223372036854775807 there and -1 here. Same
  chosen divergence, one width later, and the only one that can be SEEN. A
  fixture asserting fpc's raw output therefore cannot carry the QWordBool bounds
  row while carrying the other three, which is not a defect in either compiler
  and is the reason test_booleannn_family.pas omits it and says so.

  And fpc cannot store its own answer: `wb := High(WordBool)` is refused by
  fpc's ASSEMBLER -- "word value exceeds bounds 9223372036854775807" -- while
  the same line compiles here. That is the front-end/back-end disagreement this
  paragraph predicted, now observed from the other side.

  `semId` comes back so the EXPRESSION door can stamp ASTSemId and WriteLn
  prints TRUE/FALSE rather than -1; the const door has no channel for a boolean
  identity yet and publishes tyBoolean through CEOrdTk instead.
  bug-p-thirteen-builtin-type-names-answer-at-some-doors-and-are-refused-at-others }
function SizedBoolSemBound(semId: Integer; wantHigh: Boolean; var v: Int64): Boolean;
begin
  Result := SemIsBool(semId);
  if not Result then Exit;
  { High is True and Low is False for both families; what "True" IS differs.
    All-bits-set for the C-ABI family (the paragraph above argues that choice
    at length), and 1 for the Pascal family -- where, unusually for this pair,
    fpc agrees with us exactly: `Ord(High(Boolean16))` is 1 and `Ord(Low(...))`
    is 0, the same answer it gives for plain Boolean, and none of the Int64-
    extreme strangeness the *Bool names have. Measured 2026-09-09 with the
    readout widened to Int64, which is the step that was missing when this
    file first recorded the *Bool row. }
  if not wantHigh then v := 0
  else if SemBoolIsPascal(semId) then v := 1
  else v := -1;
end;

{ ...and the same answer keyed by NAME, for the builtin spelling. The pair
  exists because the ALIAS spelling (`type TB = ByteBool`) reaches the doors
  with an identity and no name -- AliasSemId already holds SemBool(1) there --
  and answering it from a second copy of the values is how the ordinal arms
  next door drifted. }
function SizedBoolBound(const nm: AnsiString; wantHigh: Boolean;
                        var v: Int64; var semId: Integer): Boolean;
begin
  semId := BuiltinScalarSemId(nm);
  Result := SizedBoolSemBound(semId, wantHigh, v);
end;


{ The alias index for a built-in pointer name, REGISTERING it on first use. Registering lazily is
  what keeps a source declaration winning: FindTypeAlias is consulted first by every caller, so a
  real `PInteger` in the source or the RTL is found before we ever get here. Returns -1 for a name
  that is not a builtin pointer. }
{ Mint an implicit `^TArr` alias for a NAMED ARRAY TYPE, so that `TArr(x)` can
  be the same in-place reinterpret `PArr(@x)^` already is. Returns the alias
  index, or -1 when `nm` does not name an array type.

  Why an alias rather than a new cast arm with its own suffix walk: the whole
  `p^[i]` machinery answers from AliasPtrElemArrAi (element kind, extent, low
  bound, frozen-string capacity, dynamic-vs-fixed), and that column is reached
  through an ALIAS index or a SYMBOL. A cast has no symbol, so an alias is the
  carrier that already exists. Minting one buys every element kind at once and
  adds no sixth postfix loop -- refactor-p-three-hand-rolled-postfix-loops.

  Registered LAZILY, on first use, for the same reason EnsureBuiltinPtrAlias
  below is: FindTypeAlias runs first at the call site, so a real source
  declaration of the same name still wins (symtab.inc:6215).
  bug-p-a-cast-to-an-array-type-is-not-recognised }
function EnsureArrayPtrAlias(const nm: AnsiString): Integer;
{ The hidden pointer alias an array-type VALUE cast (`TArr(aa)[1]`) stands for,
  minted once per ARRAY TYPE ROW and reused.

  It is named `$arrptr<row>`, never `nm`. Registered under the array's own name
  (as it first was), it answered every LATER FindTypeAlias(nm): the cast site
  then took it for an ordinary pointer alias, skipped the address-of, and used
  the operand's VALUE as the address -- the first `t4(x)[i]` in a program read
  x's bytes and every later one segfaulted (or read garbage), FPC entfile.pas:376
  being two of them in one statement. Keyed by the ROW, two functions' local
  `tb` types of different sizes cannot share a row either.
  bug-p-a-statement-headed-by-an-array-type-cast-is-undefined }
var apAi, apNOff, apI: Integer; apKey, apNum: AnsiString;
begin
  Result := -1;
  apAi := FindArrayType(nm);
  if apAi < 0 then Exit;
  Str(apAi, apNum);
  apKey := '$arrptr' + apNum;
  Result := FindTypeAlias(apKey);
  if Result >= 0 then Exit;
  apNOff := TokCharLen;
  for apI := 1 to Length(apKey) do
  begin
    if not TokCharFits(TokCharLen + 1) then Error('token char buffer overflow');
    TokChars[TokCharLen] := apKey[apI];
    Inc(TokCharLen);
  end;
  { RegisterGeneralAlias reads the LastTypePointer* globals for a tyPointer
    alias (symtab.inc:308) -- the same route ParseTypeKind's `^T` arm fills
    them by. ElemArrAi is the load-bearing one; the rest describe the pointee
    so `^` and `.field` resolve. }
  LastTypePointerElemTk    := IntToTypeKind(ArrTypePointeeTk(apAi));
  LastTypePointerElemRec   := ArrTypePointeeRec(apAi);
  LastTypePointerElemAlias := -1;
  LastTypePointerDepth     := 1;
  LastTypePointerBaseTk    := ArrTypePointeeTk(apAi);
  LastTypePointerBaseRec   := ArrTypePointeeRec(apAi);
  LastTypePointerElemArrAi := apAi;
  RegisterGeneralAlias(apNOff, Length(apKey), Ord(tyPointer), REC_NONE);
  LastTypePointerElemArrAi := -1;   { a global: leaving it set poisons the next
                                      unrelated alias registration (defs.inc:5895) }
  Result := AliasCount - 1;
end;

function EnsureRecPtrAlias(recId: Integer): Integer;
{ The alias row a RECORD-NAME reinterpret cast needs, minted on demand.

  `TRec(ptr)` is a pxx extension meaning `PRec(ptr)` without a declared `PRec`,
  and its own comment says it "mirrors the pointer-alias path". It did not, for
  `[i]`: the cast node was stamped `ASTIVal := 0` to mean "plain reinterpret, no
  adapter", and ir.inc reads that field as an ALIAS INDEX --

      aliasIdx := ASTIVal[baseNode];
      if aliasIdx < 0 then ... else elemSize := TypeStorageSize(...AliasElemTk[aliasIdx]...)

  -- so 0 is not "no alias", it is ALIAS ROW ZERO: whatever type the program
  happened to declare first. A default that is also a real answer cannot mean
  "not applicable", which is the same trap the PChar adapter fallback carries a
  paragraph about one file over.

  Measured before the fix, `t: array[0..2] of TRec` with a[0..2].a = 10/11/12:

      PRec(raw)[0..2].a   10 11 12     correct
      TRec(raw)[0..2].a   10  0  0     element 0 right BY COINCIDENCE

  and as a target it is worse than wrong, it is quiet: `TRec(raw)[1].a := 71`
  left `t[1].a` at 11 and then READ BACK 71, because the read goes to the same
  wrong address. An assertion comparing a write to its own read-back cannot
  fail on that. Two IR sites read the field this way (the IR_INDEX stride and
  the pointee-record resolution), so this is fixed by giving the node a REAL
  row rather than by teaching either site about record casts.

  The minted row is named `^`, one character, which no identifier can spell --
  so FindTypeAlias can never return it for a source name. Deduped on (that
  name, this record), so a program that spells the cast a thousand times mints
  one row. }
var noff, i: Integer;
begin
  Result := -1;
  if recId <= REC_NONE then Exit;
  for i := 0 to AliasCount - 1 do
    if (AliasNLen[i] = 1) and (TokChars[AliasNOff[i]] = '^') and
       (AliasElemRec[i] = recId) and (AliasElemTk[i] = Ord(tyRecord)) then
    begin
      Result := i;
      Exit;
    end;
  if not TokCharFits(TokCharLen + 1) then Error('token char buffer overflow');
  noff := TokCharLen;
  TokChars[TokCharLen] := '^';
  Inc(TokCharLen);
  RegisterPtrAlias(noff, 1, Ord(tyRecord), recId, 0, 0);
  Result := AliasCount - 1;
end;

function IsUntypedPlace(n: Integer): Boolean;
{ `p^`, p an untyped pointer, or an untyped parameter }
begin
  Result := (n >= 0) and
            (((ASTKind[n] = AN_DEREF) and (ASTTk[n] = Ord(tyUnknown))) or
             ((ASTKind[n] = AN_IDENT) and IsUntypedVarParamSym(ASTIVal[n])));
end;

function UntypedPlaceAs(n: Integer; tk: TTypeKind; cap: Integer): Integer;
{ the untyped place n as a place of kind tk (a short string of cap characters):
  `(^T)(@n)^`
  bug-p-a-record-cast-of-an-untyped-dereference-is-refused-as-an-argument }
var adr, ai, i, noff: Integer;
begin
  ai := -1;
  for i := 0 to AliasCount - 1 do
    if (AliasNLen[i] = 1) and (TokChars[AliasNOff[i]] = '^') and
       (AliasElemTk[i] = Ord(tk)) and (AliasPtrStrCap[i] = cap) then
    begin
      ai := i;
      break;
    end;
  if ai < 0 then
  begin
    if not TokCharFits(TokCharLen + 1) then Error('token char buffer overflow');
    noff := TokCharLen;
    TokChars[TokCharLen] := '^';
    Inc(TokCharLen);
    RegisterPtrAlias(noff, 1, Ord(tk), REC_NONE, 0, 0);
    ai := AliasCount - 1;
    AliasPtrStrCap[ai] := cap;
    AliasPtrStrElemTk[ai] := 0;
    if tk = tyAnsiString then AliasPtrStrElemTk[ai] := Ord(tyChar);
  end;
  adr := AllocNode(AN_ADDR);
  ASTLeft[adr] := n;
  ASTTk[adr] := Ord(tyPointer);
  n := AllocNode(AN_PTR_CAST);
  ASTLeft[n] := adr;
  ASTIVal[n] := ai;
  ASTTk[n] := Ord(tyPointer);
  adr := AllocNode(AN_DEREF);
  ASTLeft[adr] := n;
  { a dereferenced short string is tyString; its layout is in ASTSLen }
  if TypeIsFrozenString(tk) then
  begin
    ASTSLen[adr] := Ord(tk);
    tk := tyString;
  end;
  ASTTk[adr] := Ord(tk);
  Result := adr;
end;

function PasStorageCast(tk: TTypeKind; cap: Integer): Boolean;
{ CurASTNode, just cast to a set or a string, is an untyped place: the value is
  what lies there, with a subscript that follows. A managed string without a
  subscript stays the cast node its readers know. False, and nothing done, for
  any other operand. }
begin
  Result := False;
  if not IsUntypedPlace(CurASTNode) then Exit;
  if not (TypeIsFrozenString(tk) or (tk = tySet) or
          ((tk = tyAnsiString) and (CurTok.Kind = tkLBrack))) then Exit;
  CurASTNode := UntypedPlaceAs(CurASTNode, tk, cap);
  LastExprTk := IntToTypeKind(ASTTk[CurASTNode]);
  if (tk <> tySet) and (CurTok.Kind = tkLBrack) then
  begin
    CurASTNode := ParseClassRecordSelectors(CurASTNode, REC_NONE, LastExprTk);
    LastExprTk := IntToTypeKind(ASTTk[CurASTNode]);
  end;
  Result := True;
end;

function CastDestAhead: Boolean;
{ `Str(5, string(x))`, `Val(s, Integer(x), e)`: a type keyword before a `(` }
begin
  Result := (CurTok.Kind in [tkString_T, tkInteger_T, tkLongWord_T, tkChar_T, tkBoolean_T,
                             tkReal_T, tkSingle_T, tkDouble_T, tkExtended_T]) and
            (Tokens[TokPos].Kind = tkLParen);
end;

function CastAsPlace(n: Integer): Integer;
{ the cast node n of an untyped place, as the place it writes to }
begin
  Result := n;
  if (ASTKind[n] = AN_PTR_CAST) and (ASTIVal[n] = -1) and IsUntypedPlace(ASTLeft[n]) then
    Result := UntypedPlaceAs(ASTLeft[n], IntToTypeKind(ASTTk[n]), 0)
  { an ordinal cast is a call of the type's word
    bug-p-an-ordinal-cast-of-an-untyped-dereference-is-no-place }
  else if (ASTKind[n] = AN_CALL) and (ASTIVal[n] < 0) and (ASTIVal[n] <> -Ord(tkOrd)) and
          TypeIsOrdinal(IntToTypeKind(ASTTk[n])) and (ASTLeft[n] >= 0) then
    if (ASTKind[ASTLeft[n]] = AN_ARG) and (ASTRight[ASTLeft[n]] < 0) and
       (ASTKind[ASTLeft[ASTLeft[n]]] = AN_DEREF) and (ASTTk[ASTLeft[ASTLeft[n]]] = ASTTk[n]) then
      Result := ASTLeft[ASTLeft[n]]      { the cast gave it its own kind already }
    else if (ASTKind[ASTLeft[n]] = AN_ARG) and (ASTRight[ASTLeft[n]] < 0) and
            IsUntypedPlace(ASTLeft[ASTLeft[n]]) then
      Result := UntypedPlaceAs(ASTLeft[ASTLeft[n]], IntToTypeKind(ASTTk[n]), 0);
end;

function MemberBeatsIntrinsic(var node: Integer; var tk: TTypeKind): Boolean;
{ CurTok is an unqualified name of a built-in routine, and a method of a `with`
  operand or of the enclosing class has it too and takes that many arguments: the
  method is meant, as in fpc. True: node is the call on the with operand. For
  the enclosing class the name becomes `Self.Name` in the token stream, CurTok
  its Self, and the answer stays False.
  bug-p-a-method-named-like-a-built-in-routine-is-never-called }
var nm: AnsiString; w, rec, n, at, s: Integer; ins: array[0..1] of TRawToken;
begin
  Result := False;
  if not (AnyIntrinsicNamedMeth and PasSourceNow) or (CurTok.Kind <> tkIdent) then Exit;
  if (WithStackDepth = 0) and (CurSelfClass < REC_UCLASS_BASE) then Exit;
  at := TokPos - 1;
  nm := CurTok.SVal;
  if (Length(nm) < 3) or (Length(nm) > 10) then Exit;
  if not NamesHardIntrinsic(nm) then Exit;
  if Tokens[TokPos].Kind in [tkAssign, tkDot] then Exit;
  if at > 0 then
    if Tokens[at - 1].Kind = tkDot then Exit;
  n := CountCallArgsAhead;
  if Tokens[TokPos].Kind <> tkLParen then n := 0;
  for w := WithStackDepth - 1 downto 0 do
  begin
    rec := ResolveNodeRec(WithStack[w]);
    if (rec >= REC_UCLASS_BASE) and (rec - REC_UCLASS_BASE < UClsCount) then
      if (FindUMethArityStrict(rec - REC_UCLASS_BASE, nm, n) >= 0) and
         not WithMemberHidden(rec - REC_UCLASS_BASE, nm) then
      begin
        SelMemberTok := at;
        tk := IntToTypeKind(ASTTk[WithStack[w]]);
        node := ParseClassRecordSelectors(WithStack[w], rec, tk);
        SelMemberTok := -1;
        Result := True;
        Exit;
      end;
  end;
  if (CurProc < 0) or (CurSelfClass < REC_UCLASS_BASE) or (FindSym('Self') < 0) then Exit;
  s := FindSym(nm);
  if s >= 0 then
    if Syms[s].Kind <> skGlobal then Exit;
  if FindUMethArityStrict(SelfMemberCi(nm), nm, n) < 0 then Exit;
  n := 0;
  NestTok(ins, n, tkIdent, 'Self', 0, CurTok.Line);
  NestTok(ins, n, tkDot, '', 0, CurTok.Line);
  InsertTokens(at, ins, n);
  Dec(TokPos);
  Next;
end;

function RecPropByteSize(rec: Integer; const nm: AnsiString): Integer;
{ the size of what the property nm of rec gives, 0 = no such property }
var pri: Integer;
begin
  Result := 0;
  if (rec < REC_UCLASS_BASE) or not PasSourceNow then Exit;
  pri := FindUProp(rec - REC_UCLASS_BASE, nm);
  if pri < 0 then Exit;
  if FindUField(rec - REC_UCLASS_BASE, nm) >= 0 then Exit;
  if (IntToTypeKind(UPropTk[pri]) = tyRecord) and (UPropRec[pri] >= 0) then Result := RecSize(UPropRec[pri])
  else Result := TypeSlotSize(IntToTypeKind(UPropTk[pri]));
end;

function BareTClassCreate(var node: Integer; const nm: AnsiString; var tk: TTypeKind): Boolean;
{ `c.Create`, c a TClass; CurTok is behind the name: TObject's constructor on
  whatever class c holds
  bug-p-create-through-a-tclass-is-refused }
begin
  Result := PasSourceNow and CaseEqual(nm, 'Create');
  if not Result then Exit;
  node := BuildMetaclassNew(node, FindUClass('TObject'), -1);
  tk := tyClass;
end;

function EnsureBuiltinPtrAlias(const nm: AnsiString): Integer;
var elemTk: TTypeKind; noff, i: Integer;
begin
  Result := -1;
  elemTk := BuiltinPtrNameElemTk(nm);
  if elemTk = tyUnknown then Exit;
  noff := TokCharLen;
  for i := 1 to Length(nm) do
  begin
    if not TokCharFits(TokCharLen + 1) then Error('token char buffer overflow');
    TokChars[TokCharLen] := nm[i];
    Inc(TokCharLen);
  end;
  RegisterPtrAlias(noff, Length(nm), Ord(elemTk), REC_NONE, 0, 0);
  Result := AliasCount - 1;
  { the rest of the row, as a declared `^T` leaves it }
  AliasPtrStrCap[Result] := 0;
  if elemTk = tyShortString then AliasPtrStrCap[Result] := 255;
  AliasPtrStrElemTk[Result] := 0;
  if elemTk = tyAnsiString then AliasPtrStrElemTk[Result] := Ord(tyChar);
  if BuiltinPtrNameIsWide(nm) then AliasPtrStrElemTk[Result] := Ord(tyWideChar);
  AliasPtrDepth[Result] := 1;
  AliasPtrBaseTk[Result] := Ord(elemTk);
  { bug-p-a-cast-to-ppchar-is-refused }
  if CaseEqual(nm, 'ppchar') or CaseEqual(nm, 'ppansichar') then
  begin
    AliasPtrDepth[Result] := 2;
    AliasPtrBaseTk[Result] := Ord(tyChar);
  end
  else if CaseEqual(nm, 'pppchar') or CaseEqual(nm, 'pppansichar') then
  begin
    AliasPtrDepth[Result] := 3;
    AliasPtrBaseTk[Result] := Ord(tyChar);
  end;
end;

function OrdinalNameToTk(const nm: AnsiString): TTypeKind;
begin
  if CaseEqual(nm, 'shortint') or CaseEqual(nm, 'int8') then Result := tyInt8
  else if CaseEqual(nm, 'byte') or CaseEqual(nm, 'uint8') then Result := tyUInt8
  else if CaseEqual(nm, 'smallint') or CaseEqual(nm, 'int16') then Result := tyInt16
  else if CaseEqual(nm, 'word') or CaseEqual(nm, 'uint16') or
          CaseEqual(nm, 'tsystemcodepage') then Result := tyUInt16
  else if CaseEqual(nm, 'longint') or CaseEqual(nm, 'int32') or
          CaseEqual(nm, 'thandle') or CaseEqual(nm, 'hresult') then Result := tyInt32
  else if CaseEqual(nm, 'integer') then Result := tyInteger
  else if CaseEqual(nm, 'cardinal') or CaseEqual(nm, 'longword') or CaseEqual(nm, 'uint32')
       or CaseEqual(nm, 'dword') then Result := tyUInt32
  else if CaseEqual(nm, 'int64') then Result := tyInt64
  else if CaseEqual(nm, 'qword') or CaseEqual(nm, 'uint64') then Result := tyUInt64
  else if CaseEqual(nm, 'nativeint') or CaseEqual(nm, 'ptrint')
       or CaseEqual(nm, 'sizeint') or CaseEqual(nm, 'valsint') or CaseEqual(nm, 'alusint')
       then Result := tyNativeInt
  { `sizeuint` was in BuiltinScalarTypeKind's nativeuint line and NOT in this
    one -- the exact drift BuiltinScalarTypeKind's own comment warns about
    ("sizeint/sizeuint were in one and not the other"), half repaired. SizeInt
    had since been added here; SizeUInt had not, and nothing failed loudly
    because the two tables serve DIFFERENT DOORS: the cast path and SizeOf ask
    BuiltinScalarTypeKind, so `SizeUInt(v)` and `SizeOf(SizeUInt)` were both
    correct, while High/Low and TypeInfo ask this one and answered
    `undefined variable (SizeUInt)` -- against fpc 3.2.2's
    18446744073709551615. One name, three doors, two right.

    Found by DIFFING THE TWO TABLES rather than by a failing program: this is a
    strict subset of BuiltinScalarTypeKind (30 names of 51) with no name
    disagreeing, so the only defect a diff could expose is a MISSING one, and
    there was exactly one ordinal missing.

    NOT delegating this function to BuiltinScalarTypeKind, which is what the
    subset relation invites. Measured against fpc first: of the 21 names only
    that table has, fpc accepts `High` for SizeUInt and for all four sized
    booleans. The sized booleans are deliberately mapped to
    tyInt8/tyInt16/tyInteger/tyInt64 there to keep their C-ABI WIDTH, so a
    delegation would answer High(LongBool) = 2147483647 and be wrong on four
    names to fix one. The general-looking fix is the one that adds cases. They
    need a kind that carries width AND boolean High/Low, which this table
    cannot express -- so they are answered by SizedBoolBound above, off the
    IDENTITY table, in the slot this call occupies at both High/Low doors.

    THIS PARAGRAPH USED TO SAY fpc "answers TRUE for ByteBool/LongBool/WordBool"
    AND THAT WAS READ OFF THE WRONG INSTRUMENT. fpc answers the Int64 extremes
    for all four -- `Int64(High(ByteBool))` is 9223372036854775807 -- and both
    `WriteLn` and `Ord` truncate them to the type's width before you see them,
    which is what "TRUE" and "-1" were. Corrected 2026-09-06 by casting to
    Int64 first; the row that gives it away without a cast is
    `WriteLn(Low(ByteBool))` printing TRUE while `Ord(Low(ByteBool))` is 0.
    refactor-p-five-dispatch-sites-for-one-named-type-cast }
  else if CaseEqual(nm, 'nativeuint') or CaseEqual(nm, 'ptruint')
       or CaseEqual(nm, 'sizeuint') or CaseEqual(nm, 'valuint') or CaseEqual(nm, 'aluuint')
       or CaseEqual(nm, 'tthreadid') then Result := tyNativeUInt
  else if CaseEqual(nm, 'boolean') then Result := tyBoolean
  else if CaseEqual(nm, 'char') or CaseEqual(nm, 'ansichar') then Result := tyChar
  { WideChar — a UTF-16 code UNIT, 2 bytes. Its own kind (storage is tyUInt16's)
    so that WriteLn can tell it from a Word; see the note on tyWideChar in
    defs.inc. `WideChar(x)` is fpjson's \u escape decoder. }
  { ...and `UnicodeChar`, which FPC declares as an alias of WideChar. The SECOND
    of the two tables that had it on the ucs4char line; they agreed with each
    other and both disagreed with FPC, so this was never the two-table split its
    parent audit was about — it is one entry, spelled twice.
    bug-p-unicodechar-is-a-4-byte-code-point-and-fpc-makes-it-a-2-byte-code-unit }
  else if CaseEqual(nm, 'widechar') or CaseEqual(nm, 'unicodechar') then Result := tyWideChar
  { UCS4Char is FPC's own name for a code point (system unit: UCS4Char = type
    LongWord) and, unlike WideChar, holds any character. Its own kind because it
    CONVERTS to a string as UTF-8 — see the note on tyUCS4Char in defs.inc. }
  else if CaseEqual(nm, 'ucs4char')
       then Result := tyUCS4Char
  else Result := tyUnknown;
end;

{ Map a BUILTIN scalar type NAME to its TTypeKind, tyUnknown when it is not one.
  The whole builtin set: the ordinals via OrdinalNameToTk above, plus the float
  family, Variant, Pointer and the string names.

  Exists because SizeOf kept its OWN copy of this table and the copy was a
  SUBSET -- integer family, Boolean, Char, String and nothing else -- so
  SizeOf(Double), SizeOf(Single), SizeOf(Extended), SizeOf(Real),
  SizeOf(Variant), SizeOf(WideChar) and SizeOf(UCS4Char) were every one of them
  REJECTED, with no diagnostic hinting that the type itself was fine. Found on
  rtl-generics' `SizeOf(System.Variant)`, then confirmed name by name against
  FPC 3.2.2. One table, so the next builtin type cannot be present in half the
  compiler (devdocs/dev/normalise-dont-special-case.md).

  Callers must consult a user type alias FIRST where that matters: this answers
  what the name means as a BUILTIN, not what the current scope binds it to. }
function BuiltinTypeNameTk(const nm: AnsiString): TTypeKind;
begin
  { ONE table, at last. This used to be its own list -- OrdinalNameToTk plus a
    hand-kept float/variant/pointer/string tail -- and it drifted from the
    DECLARATION path three separate times before this: `Real` answered 8 for a
    variable that occupied 4 (bug-a-sizeof-real-...), bare `string` answered 8
    for a variable that occupied 4 on 32-bit targets (bug-p-sizeof-string-...),
    and `Extended` answered 10 for a variable that occupies 8
    (bug-p-sizeof-extended-...). Three fixes, one line each, on the same two-table
    split -- which is the shape devdocs/dev/normalise-dont-special-case.md is
    about: the second path is the one that stays broken.

    MEASURED before this change, and the drift was worse than the reported bug:
    the declaration path accepted EIGHT names this one rejected outright with
    `SizeOf: unknown type or variable` -- ValReal, TDateTime, Currency, Comp,
    LongBool, WordBool, ByteBool and OleVariant -- every one of which declares a
    variable of the right width perfectly well. So `var v: Currency` worked and
    `SizeOf(Currency)` did not compile.

    BuiltinScalarTypeKind is a strict SUPERSET of what this list held, and the
    only name where the two DISAGREED was `extended`, which was this list being
    wrong. So there is nothing to preserve and no name to lose: delegate, and
    keep only the one genuine extra below. }
  Result := BuiltinScalarTypeKind(nm);
  if Result <> tyUnknown then Exit;

  { The one name SizeOf accepts that BuiltinScalarTypeKind deliberately does not
    carry: bare `string`. The declaration site keeps its own arm for it because
    it also sets LastTypeStrCap, and the rule up there is that only
    side-effect-free names live in the shared table. BareStringKind, not
    tyString -- hard-wiring it is exactly what made SizeOf(string) answer 8 on
    i386/arm32/riscv32 for a variable that occupied 4. }
  if CaseEqual(nm, 'string') then Result := BareStringKind
  else Result := tyUnknown;
end;

function PasCondOrdBoundOfTypeName(const nm: AnsiString; wantHigh: Boolean;
                                  var v: Int64): Boolean;
{ `high(<type name>)` / `low(...)` inside a `{$if}`, and the value twin of
  PasCondSizeOfTypeName below -- same door, same reason, same refusal.

  IT HOLDS NO BOUNDS OF ITS OWN. OrdinalNameToTk and OrdinalTypeBound are
  already the one place that answers this question for the constant evaluator
  (TryConstHighLowValueInner asks exactly this pair), and they take a NAME and a
  KIND rather than a CurTok, which is the whole reason this door can exist at
  all -- conditionals are resolved during LexAll, before anything is parsed, so
  nothing that needs the symbol table or the token cursor is reachable from
  here. A bound table written into paslexer.inc would be the second source of
  range truth, which is the defect PasCondSizeOfTypeName's own header records
  three separate fixes for.

  WHAT IT DELIBERATELY CANNOT ANSWER, and refuses rather than guessing: an ENUM
  (its members are declared, not builtin, and their count is a parse away), a
  SUBRANGE, a named ARRAY's index bounds, and the sized booleans -- all of which
  the parser-level twin does answer, because it has a symbol table and this does
  not. False makes the caller keep its existing diagnostic, which names the
  operand; a plausible bound would steer a branch, and a conditional that takes
  the wrong branch does not produce a wrong number, it produces a different
  program.
  bug-p-a-conditional-directive-cannot-read-a-const-whose-value-is-not-an-integer-literal }
var tk: TTypeKind;
begin
  Result := False;
  tk := OrdinalNameToTk(nm);
  if tk = tyUnknown then Exit;
  Result := OrdinalTypeBound(tk, wantHigh, v);
end;

function PasCondSizeOfTypeName(const nm: AnsiString): Int64;
{ `sizeof(<type name>)` inside a `{$if}` -- FPC's ordinary idiom for guarding a
  platform-dependent arm, and unanswerable here until now, so the file died in
  the PREPROCESSOR with `conditional directive: expected operator` and no
  mention of sizeof at all.

  IT ASKS BuiltinTypeNameTk AND HOLDS NO WIDTHS OF ITS OWN, which is the whole
  design of it. The obvious implementation is a small name-to-width table in
  paslexer.inc, next to the evaluator that needs it -- and that would be the
  SECOND SOURCE OF SIZE TRUTH this compiler has already paid for three times:
  the table above records `Real`, bare `string` and `Extended` each answering a
  width its own declaration path contradicted, one fix each, all three on the
  same two-table split. A fourth table would drift the same way and the drift
  would be invisible, because a conditional that takes the wrong branch does not
  produce a wrong number -- it produces a different program.

  ANSWERS ONLY WHAT A KIND ALONE DESCRIBES, and refuses the rest with -1 rather
  than guessing. A frozen string's width is its capacity plus a kind-dependent
  length prefix and a bare type NAME carries no capacity here; a record's width
  is its layout, which does not exist yet -- conditionals are resolved during
  LexAll, before any of it is parsed. -1 makes the caller say `sizeof: <name>`,
  which is a diagnostic naming the operand rather than a plausible number
  steering a branch.
  bug-p-the-conditional-evaluator-cannot-answer-sizeof-so-eleven-corpus-rows-die-in-the-preprocessor }
var tk: TTypeKind;
begin
  tk := BuiltinTypeNameTk(nm);
  if (tk = tyUnknown) or (tk = tyRecord) or TypeIsFrozenString(tk) then
    Result := -1
  else
    Result := TypeSlotSize(tk);
end;

{ If the current token names an ordinal TYPE (a type-keyword token, a builtin
  ordinal name like ShortInt/Word, an ordinal type alias, or a user enum),
  consume it and produce an AN_INT_LIT for High/Low of that type; return True.
  Otherwise consume nothing and return False (the caller falls back to the
  High/Low-of-array-variable path). A name that resolves to a VARIABLE is left
  for that path. }
function TryOrdinalVarBound(symIdx: Integer; wantHigh: Boolean;
                            var v: Int64; var tkOut: TTypeKind;
                            var eidOut: Integer): Boolean;
{ Low(x)/High(x) where x is an ordinal VARIABLE -- `var b: Byte` gave 0 and -1,
  and so did every other scalar: Byte, SmallInt, Char, Boolean, Integer, an
  enum, and a named subrange. Only the array-variable arms and the type-name
  fold ever answered.

  0 and -1 is not a random wrong pair, it is `Length(x) - 1` reached through the
  fallback at the bottom of both intrinsics: a non-array, non-string operand has
  no [data-8] header, Length answers 0, and High answers -1. So the single most
  idiomatic loop in Pascal, `for i := Low(x) to High(x)`, ran ZERO times over
  any ordinal -- silently, since 0..-1 is a legal empty range -- and `High(b)`
  used as a mask or a bound was -1. Found 2026-08-22 by an fpc differential
  sweep over arrays; fpc answers the variable's TYPE bounds for all of these.

  The bound's type comes back in tkOut so the literal prints like fpc's:
  Low(Char) is #0 and not 0, Low(Boolean) is FALSE and not 0. A named subrange
  keeps its base type (`TL = 'a'..'e'` is a Char), which is what SymSubLo/Hi are
  already stamped alongside for {$R+}.

  AND AN ENUM NEEDS A SECOND FACT A KIND CANNOT HOLD, which is eidOut. An enum
  value is a storage kind PLUS an identity, and this routine reported only the
  kind -- so `Low(a)` for `var a: D` answered the right ordinal 0 and printed
  `0` where fpc prints `mon`. The TYPE-NAME spelling `Low(D)` was correct the
  whole time, because TryFoldHighLowType stamps ASTSemId on the node it
  builds; the two spellings of one intrinsic disagreed because only one of them
  had a channel for the answer. `set of D` had the same hole one level down on
  the element. -1 = not an enum. }
var eLo, eHi: Integer;
begin
  Result := False;
  eidOut := -1;
  if (symIdx < 0) or (symIdx >= SymCount) then Exit;
  if Syms[symIdx].IsArray then Exit;
  tkOut := Syms[symIdx].TypeKind;
  { A named SUBRANGE answers its OWN bounds, not the base type's -- the same
    rule TryConstHighLowValue and TryFoldHighLowType apply to the type NAME.
    Without it `var i: TI` where `TI = 3..7` answered Integer's bounds, which
    is the bug bug-a-low-high-of-a-named-subrange-answer-the-base-type fixed
    for the type name and never reached the variable. }
  if SymIsSub[symIdx] then
  begin
    if wantHigh then v := SymSubHi[symIdx] else v := SymSubLo[symIdx];
    if SymSemId[symIdx] >= 0 then eidOut := SymSemId[symIdx];
    Result := True;
    Exit;
  end;
  if SymSemId[symIdx] >= 0 then
  begin
    EnumTypeOrdRange(SymSemId[symIdx], eLo, eHi);
    if wantHigh then v := eHi else v := eLo;
    eidOut := SymSemId[symIdx];
    Result := True;
    Exit;
  end;
  { A SET answers its ELEMENT type's bounds — `High(s)` on `set of Byte` is 255,
    not the set's own anything. tySet is not an ordinal, so OrdinalTypeBound
    below declined and both Low and High fell to the 0 / -1 pair described at
    the top of this routine: `for e := Low(s) to High(s)` ran zero times, and
    silently, since 0..-1 is a legal empty range.

    The same three-way this routine already applies to a plain variable, one
    level down on the element: the recorded subrange first, then the enum's
    ordinal range, then the element kind's own bounds. Answering only the last
    two would have been worse than the uniform gap — `set of 1..10` would get a
    plausible 0 / 2147483647 — which is why the subrange bounds were plumbed
    through rather than the arm being written without them.
    bug-p-low-and-high-of-a-set-do-not-answer-the-element-bounds }
  if tkOut = tySet then
  begin
    tkOut := IntToTypeKind(SymSetElemTk[symIdx]);
    if SymSetElemHi[symIdx] >= SymSetElemLo[symIdx] then
    begin
      if wantHigh then v := SymSetElemHi[symIdx] else v := SymSetElemLo[symIdx];
      Result := True;
      Exit;
    end;
    if SymSetEnumId[symIdx] >= 0 then
    begin
      EnumTypeOrdRange(SymSetEnumId[symIdx], eLo, eHi);
      if wantHigh then v := eHi else v := eLo;
      eidOut := SymSetEnumId[symIdx];
      Result := True;
      Exit;
    end;
    { `set of Byte` / `set of Char` — the element kind's own range. An element
      kind of 0 (nothing recorded) falls through to False, keeping the old
      answer rather than inventing one. }
    Result := (SymSetElemTk[symIdx] <> 0) and OrdinalTypeBound(tkOut, wantHigh, v);
    Exit;
  end;
  Result := OrdinalTypeBound(tkOut, wantHigh, v);
end;

function NodeOrdinalBound(node: Integer; wantHigh: Boolean; var v: Int64;
                          var tkOut: TTypeKind; var eidOut: Integer): Boolean;
{ Low/High of an ordinal that is not a plain variable -- a field, an element,
  `p^`: its type's bounds, and nothing is evaluated.
  bug-p-high-of-an-ordinal-field-is-minus-one }
var sLo, sHi: Int64; lo, hi: Integer;
begin
  Result := False;
  eidOut := -1;
  tkOut := IntToTypeKind(ASTTk[node]);
  if (not TypeIsOrdinal(tkOut)) or IsNodeArray(node) then Exit;
  if not ((ASTKind[node] = AN_FIELD) or (ASTKind[node] = AN_INDEX) or
          (ASTKind[node] = AN_DEREF) or (ASTKind[node] = AN_IDENT) or
          (ASTKind[node] = AN_CALL) or (ASTKind[node] = AN_VIRTUAL_CALL)) then Exit;
  if (ASTKind[node] = AN_FIELD) and
     RecFieldSubBounds(ResolveNodeRec(ASTLeft[node]),
                       GetASTIdentName(node), sLo, sHi) then
  begin
    if wantHigh then v := sHi else v := sLo;
    if NodeSemIdOf(node) < EnumTypeCount then eidOut := NodeSemIdOf(node);
    if eidOut < 0 then eidOut := -1;
    Result := True;
    Exit;
  end;
  if tkOut <> tyBoolean then eidOut := NodeSemIdOf(node);
  if (eidOut >= EnumTypeCount) or ((eidOut >= 0) and (EnumTypeValCount[eidOut] <= 0)) then
    eidOut := -1;
  if eidOut >= 0 then
  begin
    EnumTypeOrdRange(eidOut, lo, hi);
    if wantHigh then v := hi else v := lo;
    Result := True;
    Exit;
  end;
  Result := OrdinalTypeBound(tkOut, wantHigh, v);
end;

function TryArrayTypeBound(const nm: AnsiString; wantHigh: Boolean; var v: Int64;
                           var idxTk, idxEnumId: Integer): Boolean;
{ Low(T)/High(T) where T is a named ARRAY type -- `TA = array[5..9] of Integer`
  answered `undefined variable (TA)` while `Low(a)` over a VARIABLE of that type
  worked, so the idiomatic `for i := Low(TA) to High(TA)` had to be spelled with
  a dummy variable. Measured against fpc 3.2.2: Low(TA)=5, High(TA)=9; on an N-D
  type the bounds are the FIRST dimension's (`array[0..2, 0..3]` gives 0 and 2);
  on a dynamic type Low is 0 and High is REFUSED, since there is no length until
  an instance exists.

  Called from both TryConstHighLowValue (const contexts) and TryFoldHighLowType
  (expressions) -- those two are one concept in two places, as their own
  comments already say, so the array rule lands as ONE function rather than a
  third copy. Does not consume the name; the callers do that.

  The bound's TYPE comes back in idxTk/idxEnumId, in the ArrTypeIdxTk encoding
  (0 = nothing recorded = an ordinary Integer index). It used to be hard-wired
  to Integer here to MATCH the variable path, which printed 97 rather than 'a'
  for `array['a'..'e']` -- the comment that stood here said so, and said that
  answering differently would make `Low(TC)` and `Low(c)` disagree, which is
  worse than either answer. Both now read the recorded index type, and they
  stay together because there is one StampArrIdxType between them.
  bug-a-low-high-of-a-char-indexed-array-answer-the-ordinal }
var ai, base: Integer;
begin
  Result := False;
  idxTk := 0; idxEnumId := -1;
  ai := FindArrayType(nm);
  if ai < 0 then Exit;
  if ArrTypeIsDyn[ai] or (ArrTypeDynDepth[ai] > 0) then
  begin
    { fpc: Low is 0, High is a compile error. Refusing High keeps a wrong
      answer out of `for i := Low(T) to High(T)`, which would otherwise run
      from 0 to whatever ArrTypeHi happened to hold for a dynamic alias. }
    if wantHigh then Exit;
    v := 0;
    Result := True;
    Exit;
  end;
  if ArrTypeNDims[ai] >= 1 then
  begin
    base := ai * MAX_ARR_DIMS;
    if wantHigh then v := ArrTypeDimLo[base] + ArrTypeDimSpan[base] - 1
    else v := ArrTypeDimLo[base];
  end
  else if wantHigh then v := ArrTypeHi[ai]
  else v := ArrTypeLo[ai];
  idxTk := ArrTypeIdxTk[ai]; idxEnumId := ArrTypeIdxEnumId[ai];
  Result := True;
end;

function TrySetTypeBound(const nm: AnsiString; wantHigh: Boolean; var v: Int64;
                        var elemTk, elemEnumId: Integer): Boolean;
{ Low(T)/High(T) where T is a named SET type -- `TS = set of 'c'..'k'` answered
  `undefined variable (TS)` while `Low(s)` over a VARIABLE of that type answered
  c and k. fpc takes both and gives the ELEMENT type's bounds for each.

  The SET-alias twin of TryArrayTypeBound, and written as one function called
  from both TryConstHighLowValue and TryFoldHighLowType for the reason that one
  already gives: those two are one concept in two places, and a rule spelled
  once per caller fails by a MISSING copy rather than a divergent one, which no
  diff of the two arms can find because they agree.

  The three-way is TryOrdinalVarBound's set arm exactly -- recorded element
  subrange first, then the element enum's ordinal range, then the element kind's
  own bounds -- and it has to be, or the type name and the variable would answer
  differently for the same set. An element kind of 0 (nothing recorded) declines
  rather than inventing a range.
  bug-p-a-set-of-a-char-subrange-drops-its-element-kind }
var ai, eLo, eHi: Integer;
begin
  Result := False;
  elemTk := 0; elemEnumId := -1;
  ai := FindTypeAlias(nm);
  if (ai < 0) or (AliasTk[ai] <> Ord(tySet)) then Exit;
  elemTk := AliasSetElemTk[ai];
  if AliasSetElemHi[ai] >= AliasSetElemLo[ai] then
  begin
    if wantHigh then v := AliasSetElemHi[ai] else v := AliasSetElemLo[ai];
    Result := True;
    Exit;
  end;
  { AliasElemTk is where RegisterSetAlias parks the element ENUM ID for a set
    row -- not a type kind. See its header. }
  if AliasElemTk[ai] >= 0 then
  begin
    EnumTypeOrdRange(AliasElemTk[ai], eLo, eHi);
    if wantHigh then v := eHi else v := eLo;
    elemEnumId := AliasElemTk[ai];
    { tyInteger and NOT the element's storage kind, deliberately: an enum value
      is `tyInteger PLUS an id` by this compiler's own convention (see
      ParseSubrangeTail), and StampArrIdxType only carries the id alongside
      tyInteger. Handing back a packed one-byte storage kind here would drop
      the identity at the stamp and print the ordinal -- the exact defect this
      arm exists to close, one layer further out. }
    elemTk := Ord(tyInteger);
    Result := True;
    Exit;
  end;
  Result := (elemTk <> 0) and OrdinalTypeBound(IntToTypeKind(elemTk), wantHigh, v);
end;

function TryConstHighLowValueInner(wantHigh: Boolean; var v: Int64): Boolean; forward;

{ Wrapper, and it exists only to save and restore QualTypeOwnerCi -- exactly
  what ParseTypeKind's wrapper does and for exactly the same reason, stated in
  its header: the global must survive INTO the lookup (that is the channel that
  tells FindTypeAlias which owner's rows are admissible) and must NOT survive
  OUT (it widens alias visibility, so a value left behind lets a later
  unqualified name see some class's private alias).

  A WRAPPER RATHER THAN A RESTORE BEFORE EACH `Exit`: the inner body has nine
  exit points and a tenth added later would silently leak the widened scope --
  a rule spelled per exit is the same absent-copy shape this whole ticket is
  about, one scope down. }
function TryConstHighLowValue(wantHigh: Boolean; var v: Int64): Boolean;
var savedQTO: Integer;
begin
  savedQTO := QualTypeOwnerCi;
  TryConstHighLowValue := TryConstHighLowValueInner(wantHigh, v);
  QualTypeOwnerCi := savedQTO;
end;

function TryConstHighLowValueInner(wantHigh: Boolean; var v: Int64): Boolean;
{ Value twin of TryFoldHighLowType for the constant evaluator: CurTok sits on
  the (candidate) type name inside High(...)/Low(...); on success the bound is
  in v and the type name is consumed (bug-pascal-high-low-in-const-expr —
  ZenGL's `array[0..High(LongWord) shr 1 - 1]`).

  Each arm also publishes WHICH ordinal the bound is, through the same
  CEOrdTk/CEEnumId channel ConstEvalFactor resets before calling here. Its
  expression twin TryFoldHighLowType stamps ASTTk/ASTSemId on the node it
  builds; this one had the answer in hand at every arm and threw it away, so
  `const Z = Low(TE)` declared tyInteger and printed 0 instead of eA, and
  `const W = Low(TC)` printed 97 instead of 'a'.
  bug-p-the-constant-evaluator-erases-an-ordinals-type }
var btk: TTypeKind; strTk: TTypeKind; etid, aliasIdx, aliasEtid, eLo, eHi: Integer; nm: AnsiString;
    tabIdxTk, tabIdxEnumId: Integer;   { TryArrayTypeBound's index-type pair }
    sbSem: Integer;                    { SizedBoolBound's identity out-param }
begin
  Result := False;
  aliasEtid := -1;
  { the KEYWORD spelling `Low(string)`, answered before the ordinal-token
    branch because it arrives as a type TOKEN rather than an identifier. A
    keyword cannot be shadowed by a variable, so it needs no FindSym guard;
    the identifier spellings are answered after theirs.

    ParseTypeKind RESOLVES the keyword rather than this arm assuming a kind,
    which is the difference between agreeing with the declaration and only
    looking like it: `string` is tyAnsiString under managed strings and a
    FROZEN kind otherwise, and TypeIsFrozenString is true of tyString. Passing
    tyString made `Low(string)` answer 0 while `var s: string; Low(s)` answered
    1 -- the two spellings of one type disagreeing, and the type-name spelling
    is the one nobody would have checked against the variable one. It also sets
    LastTypeStrCap, which is what `string[N]` needs.

    Exits either way, like the ordinal-token branch below: the token is
    consumed, so there is no falling through to the variable path, and a False
    here is the right answer for `High(string)` -- which fpc refuses too. }
  if CurTok.Kind = tkString_T then
  begin
    btk := ParseTypeKind;
    Result := StringTypeBound(btk, LastTypeStrCap, wantHigh, v);
    Exit;
  end;
  if (CurTok.Kind = tkInteger_T) or (CurTok.Kind = tkLongWord_T) or
     (CurTok.Kind = tkBoolean_T) or (CurTok.Kind = tkChar_T) then
  begin
    btk := ParseTypeKind;   { consumes the type token, disambiguating byte/word/etc }
    Result := OrdinalTypeBound(btk, wantHigh, v);
    if Result and ((btk = tyBoolean) or (btk = tyChar) or TkIsUnsigned64(btk)) then
      CEOrdTk := btk;
    Exit;
  end;
  if CurTok.Kind <> tkIdent then Exit;
  nm := CurTok.SVal;
  { The const-context twin of the strip in TryFoldHighLowType, and duplicated
    here for the same reason its subrange and enum-alias arms are: these two are
    one concept in two places and they change together. Same save/restore. }
  EatQualifiedTypePrefix(nm);

  { a builtin string TYPE NAME -- AnsiString, UnicodeString, ShortString and
    the rest. After the FindSym shadow guard above, so a variable of that name
    still wins, and before the ordinal table, which does not hold them. }
  strTk := StringTypeNameKind(nm);
  if StringTypeBound(strTk, 0, wantHigh, v) then
  begin
    Next; Result := True; Exit;
  end;

  { a SIZED BOOLEAN type name -- ByteBool and its three siblings. In the same
    slot as the ordinal table below, and there for the same reason the string
    arm above is: that table does not hold these names, and the kind they would
    map to is the C-ABI width rather than a boolean. See SizedBoolBound.

    CEOrdTk carries the booleanness the way the tkBoolean_T arm above does, so
    `const B = High(ByteBool)` declares a boolean and prints TRUE. The WIDTH is
    dropped at this door -- CEOrdTk is a kind and there is no CESemId -- and
    that is right for an untyped const, which has no storage of its own to
    size. }
  if SizedBoolBound(nm, wantHigh, v, sbSem) then
  begin
    Next; CEOrdTk := tyBoolean; Result := True; Exit;
  end;

  btk := OrdinalNameToTk(nm);
  if btk = tyUnknown then
  begin
    aliasIdx := FindTypeAlias(nm);
    if aliasIdx >= 0 then
    begin
      { ...and a user ALIAS of one (`type TS = AnsiString`, `S10 =
        string[10]`), asking the same helper with the alias's own capacity so
        `High(S10)` is 10 rather than the 255 default. Without this arm an
        alias fell through to OrdinalTypeBound, which answers False for every
        string kind, and came back as `undefined variable (S10)`. }
      if StringTypeBound(IntToTypeKind(AliasTk[aliasIdx]), AliasStrCap[aliasIdx],
                         wantHigh, v) then
      begin
        Next; Result := True; Exit;
      end;
  { A named SUBRANGE answers its OWN bounds, not the base type's. `TDigit = 0..9`
    gave Low = -2147483648 / High = 2147483647 (Integer's), and `TLetter =
    'a'..'e'` gave #0/#255 — so the idiomatic `for i := Low(T) to High(T)` over a
    named subrange ran four billion times instead of ten, silently.
    The bounds are already retained: AliasIsSub/AliasSubLo/AliasSubHi were added
    for {$R+} range checks, and nothing here consulted them.
    bug-a-low-high-of-a-named-subrange-answer-the-base-type }
      if AliasIsSub[aliasIdx] then
      begin
        if wantHigh then v := AliasSubHi[aliasIdx] else v := AliasSubLo[aliasIdx];
        btk := IntToTypeKind(AliasTk[aliasIdx]);
        if (btk = tyBoolean) or (btk = tyChar) or TkIsUnsigned64(btk) then CEOrdTk := btk;
        if AliasSemId[aliasIdx] > 0 then CEEnumId := AliasSemId[aliasIdx] - 1;
        Next;
        Result := True; Exit;
      end;
      { …and a named ENUM alias answers its ENUM's range, for the same reason
        one line up. `type TD = D` gave Low = -2147483648 / High = 2147483647,
        because an enum's KIND is tyInteger and the line below reads exactly
        that -- so `for d := Low(TD) to High(TD)` ran four billion times where
        the identical loop over `D` runs four. Not a second enum arm: it
        resolves the id and lets the one below answer, so the identity that
        makes WriteLn print `mon` cannot drift between the two spellings.
        bug-p-a-type-alias-drops-the-enum-identity-and-a-set-drops-its-char-element-kind }
      { A SIZED BOOLEAN alias -- `type TB = ByteBool`. Answered here rather
        than falling into the enum arm below, which is where it went: an alias
        carries its identity in the same AliasSemId slot an enum alias uses,
        so a boolean sem was read as an enum id, FindEnumType missed it, and
        `High(TB)` came back `undefined variable (TB)`. Before that it was
        WORSE and this ticket records it -- the alias answered 255 from the
        C-ABI kind while the direct spelling was refused, a silent wrong bound
        beside a loud refusal.
        No `<> 0` guard is needed: AliasSemId is sem+1 with 0 meaning unset, so
        an unset row arrives here as SEM_NONE and SemIsBool declines it. }
      sbSem := AliasSemId[aliasIdx] - 1;
      if SizedBoolSemBound(sbSem, wantHigh, v) then
      begin
        Next; CEOrdTk := tyBoolean; Result := True; Exit;
      end;
      if AliasSemId[aliasIdx] <> 0 then
        aliasEtid := AliasSemId[aliasIdx] - 1
      else
        btk := IntToTypeKind(AliasTk[aliasIdx]);
    end;
  end;
  if (btk <> tyUnknown) and OrdinalTypeBound(btk, wantHigh, v) then
  begin
    if (btk = tyBoolean) or (btk = tyChar) or TkIsUnsigned64(btk) then CEOrdTk := btk;
    Next;
    Result := True; Exit;
  end;
  if aliasEtid >= 0 then etid := aliasEtid else etid := FindEnumType(nm);
  if etid >= 0 then
  begin
    EnumTypeOrdRange(etid, eLo, eHi);
    if wantHigh then v := eHi else v := eLo;
    CEEnumId := etid;
    Next;
    Result := True; Exit;
  end;

  { An ARRAY type's bound is a value of its INDEX type: `Low(TC)` where
    `TC = array['a'..'e'] of Integer` is 'a', not 97. TryArrayTypeBound has
    always handed the index-type pair back, and this caller used to discard it
    with a comment saying a const context has nowhere to put a type -- which was
    true only because the channel did not exist yet. }
  if TryArrayTypeBound(nm, wantHigh, v, tabIdxTk, tabIdxEnumId) then
  begin
    if (IntToTypeKind(tabIdxTk) = tyBoolean) or (IntToTypeKind(tabIdxTk) = tyChar) then
      CEOrdTk := IntToTypeKind(tabIdxTk);
    if tabIdxEnumId >= 0 then CEEnumId := tabIdxEnumId;
    Next;
    Result := True; Exit;
  end;

  { …and a named SET type, whose bound is a value of its ELEMENT type. Same
    helper as the expression twin below, same publish-the-ordinal rule as the
    array arm one line up. }
  if TrySetTypeBound(nm, wantHigh, v, tabIdxTk, tabIdxEnumId) then
  begin
    if (IntToTypeKind(tabIdxTk) = tyBoolean) or (IntToTypeKind(tabIdxTk) = tyChar) then
      CEOrdTk := IntToTypeKind(tabIdxTk);
    if tabIdxEnumId >= 0 then CEEnumId := tabIdxEnumId;
    Next;
    Result := True; Exit;
  end;
end;

function TryFoldHighLowTypeInner(wantHigh: Boolean; var outNode: Integer): Boolean; forward;

{ Expression twin of TryConstHighLowValue's wrapper, same save/restore, same
  reason -- see its header. }
function TryFoldHighLowType(wantHigh: Boolean; var outNode: Integer): Boolean;
var savedQTO: Integer;
begin
  savedQTO := QualTypeOwnerCi;
  TryFoldHighLowType := TryFoldHighLowTypeInner(wantHigh, outNode);
  QualTypeOwnerCi := savedQTO;
end;

function TryFoldHighLowTypeInner(wantHigh: Boolean; var outNode: Integer): Boolean;
var btk: TTypeKind; strTk: TTypeKind; bv: Int64; etid, aliasIdx, aliasEtid, eLo, eHi: Integer; nm: AnsiString;
    tabIdxTk, tabIdxEnumId: Integer;   { TryArrayTypeBound's index-type pair }
    sbSem: Integer;                    { SizedBoolBound's identity out-param }
begin
  Result := False;
  aliasEtid := -1;
  { the KEYWORD spelling `Low(string)`, answered before the ordinal-token
    branch because it arrives as a type TOKEN rather than an identifier. A
    keyword cannot be shadowed by a variable, so it needs no FindSym guard;
    the identifier spellings are answered after theirs.

    ParseTypeKind RESOLVES the keyword rather than this arm assuming a kind,
    which is the difference between agreeing with the declaration and only
    looking like it: `string` is tyAnsiString under managed strings and a
    FROZEN kind otherwise, and TypeIsFrozenString is true of tyString. Passing
    tyString made `Low(string)` answer 0 while `var s: string; Low(s)` answered
    1 -- the two spellings of one type disagreeing, and the type-name spelling
    is the one nobody would have checked against the variable one. It also sets
    LastTypeStrCap, which is what `string[N]` needs.

    Exits either way, like the ordinal-token branch below: the token is
    consumed, so there is no falling through to the variable path, and a False
    here is the right answer for `High(string)` -- which fpc refuses too. }
  if CurTok.Kind = tkString_T then
  begin
    btk := ParseTypeKind;
    if StringTypeBound(btk, LastTypeStrCap, wantHigh, bv) then
    begin
      outNode := AllocNode(AN_INT_LIT); ASTIVal[outNode] := bv;
      ASTTk[outNode] := Ord(tyInteger);
      Result := True;
    end;
    Exit;
  end;
  if (CurTok.Kind = tkInteger_T) or (CurTok.Kind = tkLongWord_T) or
     (CurTok.Kind = tkBoolean_T) or (CurTok.Kind = tkChar_T) then
  begin
    btk := ParseTypeKind;   { consumes the type token, disambiguating byte/word/etc }
    if OrdinalTypeBound(btk, wantHigh, bv) then
    begin
      outNode := AllocNode(AN_INT_LIT); ASTIVal[outNode] := bv; ASTTk[outNode] := Ord(btk);
      Result := True;
    end;
    Exit;   { it was a type token — never fall through to the variable path }
  end;
  if CurTok.Kind <> tkIdent then Exit;
  nm := CurTok.SVal;
  { An array variable takes the variable path; a type name does not. }
  if FindSym(nm) >= 0 then Exit;

  { `Low(TOuter.TNested)` — the fourth site of the qualifier strip and the one
    that had no copy. Saved and restored around every exit below, because
    EatQualifiedTypePrefix leaves QualTypeOwnerCi set for the lookup that
    follows and this function does its own lookups rather than routing through
    ParseTypeKind, which would restore it. A value left behind widens alias
    visibility for the next unqualified name in the file.
    bug-p-a-qualified-nested-alias-is-invisible-to-low-high-and-a-constructor }
  EatQualifiedTypePrefix(nm);

  { a builtin string TYPE NAME -- AnsiString, UnicodeString, ShortString and
    the rest. After the FindSym shadow guard above, so a variable of that name
    still wins, and before the ordinal table, which does not hold them. }
  strTk := StringTypeNameKind(nm);
  if StringTypeBound(strTk, 0, wantHigh, bv) then
  begin
    Next; outNode := AllocNode(AN_INT_LIT); ASTIVal[outNode] := bv;
    ASTTk[outNode] := Ord(tyInteger);
    Result := True; Exit;
  end;


  { a SIZED BOOLEAN type name -- the expression twin of the arm in
    TryConstHighLowValueInner, one concept in two places, changing together.

    The node gets the STORAGE kind (tyInt8 for ByteBool) plus the identity, not
    tyBoolean: that is the same pair a `var b: ByteBool` carries, so
    `SizeOf(High(ByteBool))` is 1 as fpc answers, `b := High(ByteBool)`
    assigns, and ASTSemId is what makes WriteLn print TRUE instead of -1 --
    the same stamp the enum arm below makes, and for the same reason. }
  if SizedBoolBound(nm, wantHigh, bv, sbSem) then
  begin
    Next; outNode := AllocNode(AN_INT_LIT); ASTIVal[outNode] := bv;
    ASTTk[outNode] := Ord(BoolStorageKindOf(sbSem));
    ASTSemId[outNode] := sbSem;
    Result := True; Exit;
  end;

  btk := OrdinalNameToTk(nm);
  if btk = tyUnknown then
  begin
    aliasIdx := FindTypeAlias(nm);
    if aliasIdx >= 0 then
    begin
      { ...and a user ALIAS of one (`type TS = AnsiString`, `S10 =
        string[10]`), asking the same helper with the alias's own capacity so
        `High(S10)` is 10 rather than the 255 default. Without this arm an
        alias fell through to OrdinalTypeBound, which answers False for every
        string kind, and came back as `undefined variable (S10)`. }
      if StringTypeBound(IntToTypeKind(AliasTk[aliasIdx]), AliasStrCap[aliasIdx],
                         wantHigh, bv) then
      begin
        Next; outNode := AllocNode(AN_INT_LIT); ASTIVal[outNode] := bv;
        ASTTk[outNode] := Ord(tyInteger);
        Result := True; Exit;
      end;
      { the same subrange rule as TryConstHighLowValue — these two are one
        concept in two places, so they change together }
      if AliasIsSub[aliasIdx] then
      begin
        if wantHigh then bv := AliasSubHi[aliasIdx] else bv := AliasSubLo[aliasIdx];
        Next; outNode := AllocNode(AN_INT_LIT); ASTIVal[outNode] := bv;
        ASTTk[outNode] := Ord(IntToTypeKind(AliasTk[aliasIdx]));
        if AliasSemId[aliasIdx] > 0 then ASTSemId[outNode] := AliasSemId[aliasIdx] - 1;
        Result := True; Exit;
      end;
      { the same ENUM-alias rule as TryConstHighLowValue, and for the same
        reason the subrange rule above is duplicated here: these two are one
        concept in two places and they change together }
      { A SIZED BOOLEAN alias -- `type TB = ByteBool`. Answered here rather
        than falling into the enum arm below, which is where it went: an alias
        carries its identity in the same AliasSemId slot an enum alias uses,
        so a boolean sem was read as an enum id, FindEnumType missed it, and
        `High(TB)` came back `undefined variable (TB)`. Before that it was
        WORSE and this ticket records it -- the alias answered 255 from the
        C-ABI kind while the direct spelling was refused, a silent wrong bound
        beside a loud refusal.
        No `<> 0` guard is needed: AliasSemId is sem+1 with 0 meaning unset, so
        an unset row arrives here as SEM_NONE and SemIsBool declines it. }
      sbSem := AliasSemId[aliasIdx] - 1;
      if SizedBoolSemBound(sbSem, wantHigh, bv) then
      begin
        Next; outNode := AllocNode(AN_INT_LIT); ASTIVal[outNode] := bv;
        ASTTk[outNode] := Ord(BoolStorageKindOf(sbSem));
        ASTSemId[outNode] := sbSem;
        Result := True; Exit;
      end;
      if AliasSemId[aliasIdx] <> 0 then
        aliasEtid := AliasSemId[aliasIdx] - 1
      else
        btk := IntToTypeKind(AliasTk[aliasIdx]);
    end;
  end;
  if (btk <> tyUnknown) and OrdinalTypeBound(btk, wantHigh, bv) then
  begin
    Next; outNode := AllocNode(AN_INT_LIT); ASTIVal[outNode] := bv; ASTTk[outNode] := Ord(btk);
    Result := True; Exit;
  end;

  if aliasEtid >= 0 then etid := aliasEtid else etid := FindEnumType(nm);
  if etid >= 0 then
  begin
    EnumTypeOrdRange(etid, eLo, eHi);
    if wantHigh then bv := eHi else bv := eLo;
    Next; outNode := AllocNode(AN_INT_LIT); ASTIVal[outNode] := bv; ASTTk[outNode] := Ord(tyInteger);
    { carry the enum identity, or `WriteLn(Low(TE))` prints 0 where fpc prints
      eA -- the ordinal was right and the node simply forgot which enum it came
      from. The same missing fact as the array-index case below. }
    ASTSemId[outNode] := etid;
    Result := True; Exit;
  end;

  if TryArrayTypeBound(nm, wantHigh, bv, tabIdxTk, tabIdxEnumId) then
  begin
    Next; outNode := AllocNode(AN_INT_LIT); ASTIVal[outNode] := bv; ASTTk[outNode] := Ord(tyInteger);
    { the type-name twin of the variable arms in pasparser_expr.inc -- same
      helper, so `Low(TC)` and `Low(c)` cannot drift apart }
    StampArrIdxType(outNode, tabIdxTk, tabIdxEnumId);
    Result := True; Exit;
  end;

  { …and a named SET type. StampArrIdxType is the same stamp the array arm
    uses -- an index type and a set's element type are both "the ordinal this
    bound is a value OF", and giving them one stamper is what keeps
    `Low(TS)` and `Low(s)` from drifting. }
  if TrySetTypeBound(nm, wantHigh, bv, tabIdxTk, tabIdxEnumId) then
  begin
    Next; outNode := AllocNode(AN_INT_LIT); ASTIVal[outNode] := bv; ASTTk[outNode] := Ord(tyInteger);
    StampArrIdxType(outNode, tabIdxTk, tabIdxEnumId);
    Result := True; Exit;
  end;
end;

{ The `^ / .field / [i]` suffix chain on an INLINE POINTER CAST, shared by the
  two spellings of one construct.

  `PRec(raw)^.n^.a` and `TRec(raw)^.n^.a` are the same access -- the second is
  `PRec(raw)` without a declared `PRec`, a pxx extension fpc refuses -- and
  until this procedure existed they were parsed by two hand-rolled loops in
  ParseFactorCore that had drifted apart arm by arm. The pointer-alias copy had
  grown ResolveDerefShape, ParseNDSubscriptTail, FoldDerefArrayLowBound,
  DerefPtrArrayElem, the default-property delegation and the implicit-deref
  arm; the record-name copy had a bare AN_INDEX and a fixed `tk := tyRecord`.
  Every one of those was a separately-filed silent wrong value on the copy that
  lacked it -- the notes inside are the record of that drift, and each one names
  the shape that goes wrong when its arm is missing.

  refactor-p-three-hand-rolled-postfix-loops. This is the merge that ticket
  asks for, and it is a PARAMETERISATION and not a lift: the two callers differ
  in what a `^` taken directly off the cast yields, so that answer is an
  argument rather than a branch on the caller's identity.

  `aliasIdx` is the alias row the cast went through, or -1 for the record-name
  spelling, which has NO alias row at all. That is load-bearing and not
  cosmetic: a record-name cast node carries `ASTIVal = 0` meaning "plain
  reinterpret, no adapter", while ResolveDerefShapeAt reads that same field as
  an ALIAS INDEX behind a `>= 0` guard that 0 satisfies -- so asking the shared
  resolver about a record-name cast answers from alias row ZERO, whatever the
  program happened to declare first. That is the bug
  test_record_name_cast_strides_by_its_record was written for: `TRec(raw)[0..2].a`
  gave `10 0 0`, element 0 right by coincidence.

  `seedTk` / `seedRec` are what the CAST says its pointee is -- for the alias
  spelling `AliasElemTk/AliasElemRec[aliasIdx]`, for the record-name spelling
  `tyRecord` and the record. Three readers: the resolver's decline-signature
  restore, the `[i]` fallback where the base is still a plain pointer, and the
  record-name caret arm. }
procedure SeedSpendOneLevel(var tk: TTypeKind; var recName: Integer;
                            var seedDepth: Integer;
                            seedTk: TTypeKind; seedRec, seedBaseTk, seedBaseRec: Integer);
{ ONE LEVEL OFF THE SEED'S POINTER SHAPE, FOR BOTH ARMS THAT SPEND ONE.

  `f()^` and `f()[i]` each consume exactly one level of the result's pointer
  depth -- indexing a `^PChar` result yields a PChar, and dereferencing it does
  too. The seed carries the remaining levels and the ultimate base, so spending
  one is Dec + "am I still a pointer, or am I the base now".

  IT LIVES HERE BECAUSE THE TWO ARMS ALREADY DRIFTED ONCE, IN THE LOOP THIS
  REFACTOR IS ABOUT. The deleted call-result loop carried this in both arms,
  and 217e530a0 gave the merged walker's `^` arm the seed's depth while its `[`
  arm kept handing back the seed UNSPENT -- so `GetQ^[1]` for
  `function GetQ: ^PChar` stayed a PChar and printed 1869376613111 where fpc
  prints `e`. The `midx` row (`b.Get^[1]`, the same chain off a METHOD) was
  green throughout, which is what said the arm and not the shape.

  That is the third time in this one loop that a fix landed on one of two arms:
  the movedOff guard, the low-bound fold, and now the seed. Prose asking the
  next author to remember the sibling has failed three times, so the rule is a
  procedure with one body instead.
  refactor-p-three-hand-rolled-postfix-loops }
begin
  tk := seedTk; recName := seedRec;
  if seedDepth <= 0 then Exit;
  Dec(seedDepth);
  if seedDepth >= 1 then
  begin
    tk := tyPointer; recName := seedBaseRec;
  end
  else if seedBaseTk <> Ord(tyUnknown) then
  begin
    tk := IntToTypeKind(seedBaseTk); recName := seedBaseRec;
  end;
end;

procedure ParseCastPostfixSuffix(var node: Integer; var tk: TTypeKind;
                                 var recName: Integer;
                                 aliasIdx: Integer;
                                 seedTk: TTypeKind; seedRec: Integer;
                                 seedDepth, seedBaseTk, seedBaseRec: Integer);
{ THE SEED IS A SHAPE, NOT A PAIR. `aliasIdx < 0` means "no alias row to ask, the
  caller already knows the answer", and for the two CAST openers that answer is
  exact at depth one: a record-name cast is a pointer to the named record and
  nothing else. A CALL RESULT is the third opener with no alias row and it is
  NOT depth one -- a `^PChar` result carries remaining levels and an ultimate
  base, in ProcRetPtrDepth/BaseTk/BaseRec, and answering it as a pair typed
  `WriteLn(GetQ^)` as the address. So the seed carries the levels too, and the
  cast callers pass 0/tyUnknown/REC_NONE, which is the arm they already had.
  refactor-p-three-hand-rolled-postfix-loops }
var
  pcMovedOff: Boolean;
  indexNode, fieldNode, prevTok, i: Integer;
  derefRem, derefBaseTk, derefBaseRec: Integer;
  dpeTk, dpeRec, dpeCap: Integer;
  ndFlat: Integer;
  ndIsND: Boolean;
  mcCi: Integer;
  mcFin: Boolean;
  fieldName: AnsiString;
begin
  pcMovedOff := aliasIdx = -2;   { -2: the node says it all, there is no cast to ask }
  while CurTok.Kind in [tkCaret, tkDot, tkLBrack] do
  begin
    if CurTok.Kind = tkLBrack then
      if DelphiArrPtrSubscript(node, tk) or PasVariantSubscript(node, tk) then continue;
    if CurTok.Kind = tkCaret then
    begin
      Next;
      indexNode := AllocNode(AN_DEREF);
      ASTLeft[indexNode] := node;
      { Once this chain has been handed to ParseClassRecordSelectors the
        value in hand is a METHOD RESULT or a PROPERTY, whose pointee has
        nothing to do with the alias this expression was cast through --
        so ask the shared resolver rather than the alias row. Identical
        fact to the record-name cast's twin above; the THIRD opener to
        need it and the first to get the shared body instead of a copy. }
      if pcMovedOff then
      begin
        StampDerefFromShape(indexNode, node, tk, recName);
        Continue;
      end;
      { After ^ the type is the pointee of the CURRENT node, which is
        not always the cast: by the second `^` in `PRec(raw)^.n^` the
        node is the FIELD `n`, and answering from aliasIdx here typed
        that deref as the record PRec points at. The deref still
        happened, so the bytes were right and only the TAG was wrong —
        Writeln printed the string's heap address as an integer, while
        the same chain with the cast parked in a variable was correct,
        and a `^Int64` field through the same cast "worked" because the
        wrong tag happened to match. Silent, and one of the two
        spellings of one expression.
        bug-p-a-second-deref-on-a-typecast-pointer-field-is-dropped

        …and NodePtrElem answers only the IMMEDIATE pointee, so this
        loop — a third copy of the deref suffix walk — knew nothing of
        DEPTH. `PPRec(pp)^^.f` therefore lost the record after the
        second `^`: the deref nodes carried no remaining-depth, no
        ultimate base kind and no base record, ResolveNodeRec answered
        REC_NONE, and every field resolved at OFFSET 0 while the same
        chain without the cast (`pp^^.f`) was right, because THAT one
        goes through ParseLValueAST, which has always called
        ResolveDerefShape. Silent wrong values, one of two spellings —
        the exact shape the note above describes, one level deeper.

        So this walk now asks the SHARED resolver and stamps the same
        three fields ParseLValueAST's copy does, instead of carrying a
        fourth private notion of what a `^` yields
        (devdocs/dev/normalise-dont-special-case.md).
        bug-p-a-pointer-to-a-pointer-through-a-typecast-loses-its-depth }
      { NO ALIAS ROW MEANS THE RESOLVER MUST NOT BE ASKED. A record-name cast
        node carries ASTIVal = 0 for "plain reinterpret, no adapter", and
        ResolveDerefShapeAt reads that field as an alias INDEX behind a `>= 0`
        guard that 0 satisfies -- so the answer would come from alias row zero,
        whatever the program declared first. The seed handed in is the answer
        for this spelling and it is exact: a record-name cast is a pointer to
        the named record and nothing else, at depth one. This is the whole
        reason the merge takes aliasIdx as a parameter rather than lifting the
        alias loop's body unchanged.
        test_record_name_cast_strides_by_its_record }
      if aliasIdx < 0 then
      begin
        ASTIVal[indexNode] := seedRec;
        tk := seedTk; recName := seedRec;
        ASTTk[indexNode] := Ord(seedTk);
        { …and when the seed carries LEVELS, spend one here and stamp the same
          three fields the main deref chain writes, exactly as the call-result
          loop did with its ProcRetPtrDepth triple. seedDepth is 0 for both cast
          openers, so this is unreachable from them and they are unchanged.
          bug-p-dereferencing-a-function-result-of-pointer-to-pchar-loses-the-shape }
        if seedDepth > 0 then
        begin
          SeedSpendOneLevel(tk, recName, seedDepth,
                            seedTk, seedRec, seedBaseTk, seedBaseRec);
          ASTSOffset[indexNode] := seedDepth;
          ASTSLen[indexNode]    := seedBaseTk;
          if seedBaseRec > 0 then ASTIVal[indexNode] := seedBaseRec;
          ASTTk[indexNode] := StrValTk(tk);
        end;
        node := indexNode;
        CallProcValueSuffix(node, tk, PasNodeProcSig(node));
        Continue;
      end;
      derefRem := 0; derefBaseTk := Ord(tyUnknown); derefBaseRec := REC_NONE;
      ResolveDerefShape(node, tk, recName, derefRem, derefBaseTk, derefBaseRec);
      ASTSOffset[indexNode] := derefRem;
      ASTSLen[indexNode]    := derefBaseTk;
      if derefBaseRec > 0 then ASTIVal[indexNode] := derefBaseRec;
      if (tk = tyInteger) and (recName = REC_NONE) and (derefRem = 0) and
         (derefBaseRec <= 0) then
      begin
        { No shape on the node at all — the ADAPTER casts (ival -1/-2)
          land here, since they carry no alias row for the resolver to
          read, and for them the alias in hand IS the right answer, as
          it always was. }
        tk      := seedTk;
        recName := seedRec;
      end;
      ASTTk[indexNode] := StrValTk(tk);
      node := indexNode;
      CallProcValueSuffix(node, tk, PasNodeProcSig(node));
    end
    else if CurTok.Kind = tkLBrack then
    begin
      pcMovedOff := True;   { see the twin note in the `.name` arm below }
      { A CLASS value with a DEFAULT PROPERTY means the accessor, not a
        raw subscript. The `.name` arm below has delegated to
        ParseClassRecordSelectors since it was written; this one never
        did, so `t := PTC(raw)^[3]` built an AN_INDEX straight over the
        object and read t=0 with NO ACCESSOR CALLED, while the same
        subscript off a plain variable (`pc^[3]`) and the same property
        named explicitly through the same cast (`PTC(raw)^.A[3]`) both
        answered 77 through the getter. Silent, and one spelling of
        three. The store face `PTC(raw)^[3] := 23` was refused outright.
        Pre-dates pin v403 on both faces.

        The shared walker already knows all of this -- getter, setter,
        the multi-index group and the PropAccessIsWrite lookahead that
        decides between them -- which is the argument for handing it the
        `[` rather than teaching this loop a second copy of a rule that
        is four arms long. refactor-p-three-hand-rolled-postfix-loops
        asks of each hand-built arm not whether it is reached but
        whether it is the right arm at all; this is the answer for this
        one. }
      if ((tk = tyClass) or (tk = tyRecord)) and (recName >= REC_UCLASS_BASE) and
         (FindDefaultProp(recName - REC_UCLASS_BASE) >= 0) then
      begin
        node := ParseClassRecordSelectors(node, recName, tk);
        recName := ResolveNodeRec(node);
        if CurTok.Kind <> tkCaret then Break;
        Continue;
      end;
      Next;
      indexNode := AllocNode(AN_INDEX);
      ASTLeft[indexNode] := node;
      ParseExpr;
      { The N-D subscript tail, through the ONE helper the lvalue side
        calls (ParseNDSubscriptTail in pasparser_lval.inc) rather than a
        second copy of the comma walk. Without it this arm read the first
        subscript and then demanded `]`, so `TP(raw)^[1, 1]` was a hard
        `expected ']' before ','` in EXPRESSION position while the
        byte-identical STORE compiled and ran correctly — one of two
        faces of one spelling, and the write face is the one every
        derefshape row exercised.
        bug-a-a-comma-indexed-multi-dim-subscript-is-not-parsed-through-a-cast-or-call-result }
      ndFlat := ParseNDSubscriptTail(indexNode, node, ndIsND);
      if ndFlat >= 0 then
        ASTRight[indexNode] := ndFlat
      else
      begin
        if ndIsND then BuildPartialNDRowIndex(indexNode, CurASTNode)
        else ASTRight[indexNode] := CurASTNode;
        if (CurTok.Kind = tkComma) and PasSourceNow and IsNodeArray(node) then CurTok.Kind := tkLBrack
        else Expect(tkRBrack, ']');
      end;
      { ...and the pointee's LOW BOUND, asked through the same
        DerefPtrArrayInfo the SHARED loop (pasparser_lval.inc) folds
        with. This private copy knew the element KIND and not the
        bound, so `PLo(@lo)^[3]` over `array[2..4]` read element 3
        instead of element 1 and answered 0 where fpc 3.2.2 answers 99
        -- silently, and only for an INLINE cast: the same line through
        a pointer VARIABLE was always right, because that spelling goes
        through the shared loop.

        Adding the shared PREDICATE here rather than a second copy of
        the arithmetic is the escape-not-a-fifth-loop shape
        refactor-p-three-hand-rolled-postfix-loops asks for.

        Excluded for the N-D shapes for the reason the shared loop
        states at its own copy: BuildFlatNDIndex already subtracts every
        dimension's low bound, so folding again indexes (i - 2*lo0),
        which is correct only for the lo=0 case that hides it.
        bug-p-an-inline-pointer-alias-cast-loses-the-pointees-low-bound }
      if DerefPtrArrayElem(ASTLeft[indexNode], dpeTk, dpeRec, dpeCap) then
      begin
        { `TP(raw)^[i]` where TP points at an ARRAY type. The alias row
          read below is the SCALAR alias table, and an array alias is not
          in it -- ParseTypeKind answers its unknown-name default for the
          pointee, which is the same hole AliasPtrElemArrAi was added to
          fill. So the element came out ordinal and an AnsiString store
          through this spelling wrote a handle into an untracked slot:
          exit 0 at the store, SIGSEGV at the read, while the identical
          store through a record field was correct.

          This is the FOURTH private notion of what a `^` yields that
          this loop has had to give up (see the ResolveDerefShape note
          in the tkCaret branch above); it is the same lesson one node
          kind further out.
          bug-a-p-caret-index-is-only-correct-when-the-pointer-is-a-plain-identifier }
        tk := IntToTypeKind(dpeTk);
        recName := dpeRec;
      end
      else if (aliasIdx >= 0) and (tk = tyPointer) and
              (ASTKind[ASTLeft[indexNode]] = AN_DEREF) and
              (ASTSOffset[ASTLeft[indexNode]] = 1) then
      begin
        { `PPRec(p)^[i]`: the deref before it left one level, whose base it
          recorded; the seed below still says what the cast points at.
          bug-p-a-subscript-of-a-dereferenced-pointer-to-pointer-cast }
        tk := IntToTypeKind(ASTSLen[ASTLeft[indexNode]]);
        recName := ASTIVal[ASTLeft[indexNode]];
        if (tk <> tyRecord) and (tk <> tyClass) then recName := REC_NONE;
      end
      else if (tk = tyPointer) and
              not (PasSourceNow and pcMovedOff and IsNodeArray(ASTLeft[indexNode])) then
      begin
        { `f()[i]` SPENDS A LEVEL exactly as `f()^` does. Handing back the seed
          unspent left `GetQ^[1]` a PChar. seedDepth is 0 for both cast openers,
          so SeedSpendOneLevel is `tk := seedTk; recName := seedRec` for them and
          this arm is unchanged there -- verified by the cast differential being
          byte-identical across the fix. }
        SeedSpendOneLevel(tk, recName, seedDepth,
                          seedTk, seedRec, seedBaseTk, seedBaseRec);
      end
      else if IsNodeArray(ASTLeft[indexNode]) then
      begin
        { The base is an ARRAY NODE, not a pointer -- `PR(raw)^.m[3]`,
          an array FIELD reached through the cast chain. The field
          builder above already left the ELEMENT kind in tk (UFldTk
          holds the element kind for an array field, defs.inc:4838), so
          the answer is the one already in hand and there is nothing to
          resolve. Falling into the `else` instead CLOBBERED it with
          tyUnknown: `WriteLn(PR(raw)^.m[3]:0:2)` printed
          4618441417868443648 -- the double's BIT PATTERN as an integer,
          format spec silently ignored -- while the identical `r.m[3]`
          and `pv^.m[3]` printed 6.00. Pre-dates the pinned compiler and
          is not ND-specific; found by probing the SIBLING arms of the
          N-D parse fix above rather than by any row of the matrix.
          bug-a-an-array-field-indexed-through-a-record-pointer-cast-loses-its-element-type }
      end
      else if TypeIsFrozenString(tk) or (tk = tyString) or (tk = tyAnsiString) then
      begin
        { …and the same clobber on the string face: `PR(raw)^.s[2]`
          printed 1869376613 (the bytes of "ello") where `r.s[2]` printed
          `e`. One index rule, stated once, exactly as
          ParseLValueAST states it. }
        tk := tyChar;
        recName := REC_NONE;
      end
      else
      begin
        tk := tyUnknown;
        recName := REC_NONE;
      end;
      ASTTk[indexNode] := StrValTk(tk);
      node := RowElemNode(indexNode, tk, recName);
      { `PR(p)^.handlers[i](args)`
        bug-p-a-call-through-an-array-element-behind-a-pointer-cast }
      if PasSourceNow and (CurTok.Kind = tkLParen) and ((tk = tyPointer) or (tk = tyRecord)) then
        CallProcValueSuffix(node, tk, PasNodeProcSig(node));
    end
    else { tkDot }
    begin
      { EVERY suffix that is not a `^` LEAVES THE CAST, so the alias
        seed below stops being the answer here and not only after a
        delegation. `PA(q)^.pi^` with `pi: ^Integer` was refused --
        `x := PA(q)^.pi^` "cannot assign record to Integer", the store
        face "cannot assign Integer to record" -- because the caret
        arm's restore fires on tyInteger/REC_NONE/0/0, which is BOTH
        the resolver's decline signature AND its true answer for a
        `^Integer` field, so it overwrote a correct answer with the
        cast's record. Refused on the pin too, in both faces, while
        `vpa^.pi^` off a plain variable is right throughout.
        The statement side's ParseCastTargetSuffix gated its copy of this
        restore on the same bit (`not delegated`) and this loop had the bit
        only for the delegating path, which is the one arm where `.name` is
        NOT a field. That routine is GONE -- 7927fe685 deleted it with the two
        statement-side cast-target arms, once the expression parser answered
        for both faces -- so the bit lives here now and nowhere else.
        refactor-p-one-lvalue-path-for-statements-and-expressions }
      pcMovedOff := True;
      { Not a field -> not this loop's job. See the twin note in the
        record-name cast above: the hand-rolled builder here can only
        make AN_FIELD, so a METHOD at the end of the chain silently
        evaluated to the receiver instead of being called
        (bug-pascal-record-cast-chain-drops-method-call). Hand the rest
        to the shared selector parser, which resolves methods,
        properties and default properties. }
      { ...and A `.` ON A VALUE THAT IS STILL A POINTER is the same
        answer for the same reason: `PRec(x).f` and `PPRec(pp)^.f` mean
        one more dereference (FPC/Delphi), and the hand-rolled builder
        below cannot make one -- it makes AN_FIELD and nothing else. So
        both applied the field offset to the POINTER VALUE: `PRec(x).b`
        printed 0 and `PPRec(pp)^.b` printed 0 beside a low half-address
        for `.a`, where fpc 3.2.2 prints 22 and 11. Silent, no
        diagnostic, and one spelling of two -- `PRec(x)^.f` and
        `PPRec(pp)^^.f` were right throughout, which is what says this
        is the loop and not the alias table.

        The shared walker has had the implicit-deref arm since
        bug-p-an-implicit-deref-over-an-explicit-caret-is-dropped, and
        it asks ResolveNodeRec, which counts the deref chain and gates
        on the declared depth -- so a HALF-dereferenced pointer is
        refused rather than resolved to the ultimate record, which is
        exactly how a wrong offset becomes a plausible value. Handing it
        the `.` is the fifth thing this loop has given up to the shared
        one and the argument is unchanged: not what the arm reaches, but
        whether it is the right arm at all.
        bug-p-a-cast-to-a-pointer-to-pointer-drops-the-implicit-second-deref
        bug-p-an-implicit-deref-over-a-typed-pointer-cast-is-dropped }
      if (tk = tyPointer) or
         ((recName >= REC_UCLASS_BASE) and
          (FindUField(recName - REC_UCLASS_BASE, GetTokenStr(TokPos)) < 0)) then
      begin
        node := ParseClassRecordSelectors(node, recName, tk);
        recName := REC_NONE;
        { ParseClassRecordSelectors' own loop is [tkDot, tkLBrack] with
          NO tkCaret in it, so Break'ing here left a following `^` in
          the token stream and nobody consumed it: `PTC(raw)^.GetP^` and
          `PTC(raw)^.Pp^` were refused outright with "expected ')'
          before '^'" while `pc^.GetP^` and `pc^.Pp^` -- the same chains
          off a plain variable -- compiled and printed 42, and fpc 3.2.2
          accepts all four. One opener of two, which is what says this is
          the cast arm and not the shape. Pre-dates the pinned compiler.
          Same defect and same fix as the record-name twin above, found
          by asking of each remaining hand-rolled walk not what it
          REACHES but whether it re-enters after delegating.
          refactor-p-three-hand-rolled-postfix-loops (fixed there, not filed separately) }
        if CurTok.Kind <> tkCaret then Break;
        Continue;
      end;
      { ...and a metaclass-typed field is a RECEIVER, not something to walk
        into either: `PPVmt(Self)^.__ClassRef.GetHashList(...)`. A
        `class of T` field records REC_NONE (the class lives in
        UFldPtrElemRec), so RecFieldRecId answers REC_NONE, the not-a-field
        guard above cannot fire, and the builder below made an AN_FIELD of
        the METHOD name -- `PRec(q)^.cr.Get(3)` evaluated to the class
        reference. Same silent wrong value, one spelling further out.
        NodeMetaclassCi is the shared five-spelling predicate;
        ParseMetaclassMemberTail is the shared member parser. }
      mcCi := NodeMetaclassCi(node);
      if mcCi >= 0 then
      begin
        Next;
        if CurTok.Kind <> tkIdent then Error('expected member name after .');
        fieldName := GetTokenStr(TokPos - 1);
        fieldNode := ParseMetaclassMemberTail(node, mcCi, tk, recName, mcFin);
        if fieldNode < 0 then
          Error('unknown member on a class reference: ' + fieldName);
        node := fieldNode;
        if mcFin then Break;
        if (CurTok.Kind = tkDot) and (recName >= REC_UCLASS_BASE) then
        begin
          node := ParseClassRecordSelectors(node, recName, tk);   { TKC(p).Create.Name }
          Break;
        end;
        Continue;
      end;
      { a number, a text: its helper's member. The field built below read
        `F()^.Count.ToString` as Count.
        bug-p-a-helper-method-behind-a-field-of-a-dereferenced-result-is-dropped }
      if (recName < REC_UCLASS_BASE) and PasSourceNow and
         not (tk in [tyUnknown, tyRecord, tyClass, tyVariant, tyPointer]) then
      begin
        fieldNode := TypeHelperOnValue(node, tk);
        if fieldNode < 0 then Error('a value of this type has no members');
        node := fieldNode;
        recName := REC_NONE;
        Continue;
      end;
      Next;
      if TClassCastOp(node, tk) then Break;
      if CurTok.Kind in [tkEOF, tkSemicolon, tkAssign, tkRBrack, tkRParen] then
        Error('expected field name after .');
      prevTok  := TokPos - 1;
      fieldName := '';
      for i := Tokens[prevTok].SOffset to Tokens[prevTok].SOffset + Tokens[prevTok].SLen - 1 do
        AppendChar(fieldName, TokChars[i]);
      fieldNode := AllocNode(AN_FIELD);
      ASTLeft[fieldNode] := node;
      ASTSOffset[fieldNode] := Tokens[prevTok].SOffset;
      ASTSLen[fieldNode]   := Tokens[prevTok].SLen;
      tk      := RecFieldType(recName, fieldName);
      recName := RecFieldRecId(recName, fieldName);
      ASTTk[fieldNode] := Ord(tk);
      Next;
      node := fieldNode;
      { `PR(p)^.handler(args)`: the arguments were read as a statement }
      if PasSourceNow and (CurTok.Kind = tkLParen) and ((tk = tyPointer) or (tk = tyRecord)) then
        CallProcValueSuffix(node, tk, PasNodeProcSig(node));
    end;
  end;
end;
