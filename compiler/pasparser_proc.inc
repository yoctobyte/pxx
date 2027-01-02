{ ===== pasparser_proc.inc — Pascal frontend: routine parsing =================

  Carved out of pasparser_*.inc, byte-for-byte, by
  refactor-a-carve-out-plexer-pparser-so-p-owns-its-own-files.

  Owned by Track P (Pascal frontend). Included from compiler.pas at exactly the
  point it used to occupy, so include ORDER is unchanged — that is what makes
  the carve-out provable by the self-host fixedpoint rather than by reading it.

  Contents: the procedure/function parser — signatures, calling conventions,
  overload and method resolution, the prologue/epilogue, routine-local typed
  consts, and the Pass-2 body walk.

  DO NOT factor anything here into a shared helper with pyparser.inc/cparser.inc.
  What is shared between frontends is the AST and the IR, never the parser:
  devdocs/dev/the-substrate-is-ast-and-ir-not-the-parser.md }

{ Host soname discovery lives at the bottom of this file, next to the library
  table it replaced — but the `external 'lib.so'` parser near the top calls it.
  PXX resolves that itself; FPC does not, and the FPC seed canary is what caught
  it (bug-a-fpc-seed-drift-emitasmx64-forward is the same shape). }
function ResolveHostSoname(const unversioned: AnsiString): AnsiString; forward;
function CSonameForStem(const stem: AnsiString; var soname: AnsiString): Boolean; forward;
function LinkLibForSymbol(const sym: AnsiString): AnsiString; forward;

{ ===== Procedure/function parser ===== }

procedure CharInitLit(node, initTk: Integer);
{ `var c: Char = 'x'`: the literal of one character is the character }
begin
  if CProgramMode or (ASTSLen[node] <> 1) or
     not (IntToTypeKind(initTk) in [tyChar, tyWideChar]) then Exit;
  ASTIVal[node] := Ord(TokChars[ASTSOffset[node]]);
  ASTKind[node] := AN_INT_LIT;
  ASTSOffset[node] := 0;
  ASTSLen[node] := 0;
  ASTTk[node] := initTk;
end;

function InitTarget(symIdx, elemIdx, fOff, fLen, pStart, pCount, initTk: Integer): Integer;
{ The lvalue a recorded initialiser stores into: the symbol, its element, a
  field of that, and then the path's names and indexes. One builder for the
  globals' and the routine-local list, so the two cannot drift.
  bug-p-a-record-constant-refuses-an-array-field-in-a-nested-record-or-a-routine }

  procedure Index(var node: Integer; ix: Integer);
  var lit, sub: Integer;
  begin
    lit := AllocNode(AN_INT_LIT);
    ASTIVal[lit] := ix;
    ASTTk[lit] := Ord(tyInteger);
    sub := AllocNode(AN_INDEX);
    ASTLeft[sub] := node;
    ASTRight[sub] := lit;
    ASTTk[sub] := initTk;
    node := sub;
  end;

  procedure Field(var node: Integer; spanOff, spanLen: Integer);
  var sub: Integer;
  begin
    sub := AllocNode(AN_FIELD);
    ASTLeft[sub] := node;
    ASTSOffset[sub] := spanOff;
    ASTSLen[sub] := spanLen;
    ASTTk[sub] := initTk;
    node := sub;
  end;

var k, node: Integer;
begin
  node := AllocNode(AN_IDENT);
  ASTIVal[node] := symIdx;
  ASTTk[node] := Ord(Syms[symIdx].TypeKind);
  if (elemIdx <> PI_ELEM_NONE) and (elemIdx <> PI_ELEM_ADDRG) then Index(node, elemIdx);   { an index MAY be negative }
  if fOff < 0 then begin InitTarget := node; Exit; end;   { and no path: the writers of a plain target leave it unset }
  Field(node, fOff, fLen);
  for k := pStart to pStart + pCount - 1 do
    if PIPathLen[k] < 0 then Index(node, PIPathOff[k])
    else Field(node, PIPathOff[k], PIPathLen[k]);
  InitTarget := node;
end;

function RecParamGoesByAddress(rec: Integer): Boolean;
{ Is a by-value record parameter passed as the address of the caller's copy?
  The reasons are at the body path's use of this. }
begin
  RecParamGoesByAddress := (RecSize(rec) > 8) or RecordHasManagedFields(rec) or
    ((rec >= REC_UCLASS_BASE) and UClsIsInterface[rec - REC_UCLASS_BASE]);
end;

function ParamGoesByAddress(tk: TTypeKind; rec: Integer; isArr: Boolean): Boolean;
{ the same asked of a header's parameter }
begin
  ParamGoesByAddress := (tk = tyRecord) and (not isArr) and RecParamGoesByAddress(rec);
end;

procedure CompilePendingLocalInits;
{ Emit the recorded routine-local typed-const initializers as assignments, at the
  current code position (the routine prologue, after managed-local zero-init and
  before the body). Mirror of CompilePendingGlobalInits over the LocalInit list;
  the list is reset by the caller at routine entry. }
var i, identNode, valNode, idxLit, target, assignNode, initTk: Integer;
    innerAddr, pk: Integer;
begin
  { -O2 register-residency: suppress r14/r15 residency assignment for these
    per-initializer CompileAST calls. Each would otherwise re-emit the save+load
    (growing a fresh save slot) and desync the single epilogue restore, which then
    restores a param value over the caller's r14/r15. Residency is assigned once,
    at the main body, after these run. See bug-a-o2-miscompiles-disassembler. }
  RcSuppressAssign := True;
  for i := 0 to LocalInitCount - 1 do
  begin
    { Value kind, not storage kind — see the same line in
      CompilePendingGlobalInits for why a frozen string[N] element must be
      spelled tyString here. This is that bug's ROUTINE-LOCAL twin. }
    initTk := StrValTk(IntToTypeKind(LocalInitTk[i]));
    target := InitTarget(LocalInitSym[i], LocalInitElem[i], LocalInitFOff[i],
                         LocalInitFLen[i], LocalInitPStart[i], LocalInitPCount[i], initTk);

    if LocalInitKind[i] = 1 then
    begin
      valNode := AllocNode(AN_STR_LIT);
      ASTSOffset[valNode] := LocalInitVal[i];
      ASTSLen[valNode] := LocalInitValAux[i];
      ASTTk[valNode] := Ord(tyString);
      CharInitLit(valNode, initTk);
    end
    else if LocalInitKind[i] = 5 then
    begin
      { metaclass const init: class VMT address }
      valNode := AllocNode(AN_CLASSREF);
      ASTIVal[valNode] := LocalInitVal[i];
      ASTTk[valNode] := Ord(tyPointer);
    end
    else if LocalInitKind[i] = 2 then
    begin
      { `@proc` -- Val is the PROC index (same encoding as the global path's
        kind 2, deliberately: the two emitters must not drift). }
      valNode := AllocNode(AN_PROCADDR);
      ASTIVal[valNode] := LocalInitVal[i];
      ASTTk[valNode] := Ord(tyPointer);
    end
    else if LocalInitKind[i] = 9 then
    begin
      { SET element of a routine-local const array -- Val is the Data[] offset of
        the baked 32-byte mask (same encoding as the global path's kind 9,
        deliberately: the two emitters must not drift). }
      valNode := AllocNode(AN_SET_CONST_REF);
      ASTIVal[valNode] := LocalInitVal[i];
      ASTTk[valNode] := Ord(tySet);
    end
    else if LocalInitKind[i] = 10 then
      { Val IS AN AST NODE the declaration already parsed -- same encoding as the
        global path's kind 10, deliberately: the two emitters must not drift.
        Reached by a routine-local `var g: TGUID = ICom`, whose GUID node cannot
        be rebuilt from a constant the way kinds 1/2/4/5/9 can.

        THE `else` BELOW IS A SILENT CATCH-ALL AND THAT IS HOW THIS PRESENTED:
        an unrecognised kind becomes an AN_INT_LIT whose IVal is whatever Val
        held, so a node index was assigned into a TGuid record and the program
        SIGSEGV'd -- no diagnostic, and the compile said `ok`. A kind the global
        emitter knows and this one does not is not a missing feature here, it is
        a wrong value, so new kinds have to land in both. }
      valNode := LocalInitVal[i]
    else if LocalInitKind[i] = 4 then
    begin
      { `@var` -- Val is the SYM index; address-of that ident. }
      valNode := AllocNode(AN_IDENT);
      ASTIVal[valNode] := LocalInitVal[i];
      ASTTk[valNode] := Ord(Syms[LocalInitVal[i]].TypeKind);
      innerAddr := AllocNode(AN_ADDR);
      ASTLeft[innerAddr] := valNode;
      ASTTk[innerAddr] := Ord(tyPointer);
      valNode := innerAddr;
    end
    else
    begin
      valNode := AllocNode(AN_INT_LIT);
      ASTIVal[valNode] := LocalInitVal[i];
      ASTTk[valNode] := initTk;
    end;

    assignNode := AllocNode(AN_ASSIGN);
    ASTLeft[assignNode] := target;
    ASTRight[assignNode] := valNode;

    CompileAST(assignNode);
    ASTNodeCount := ASTArenaFloor;
  end;
  RcSuppressAssign := False;
  LocalInitCount := 0;
end;

{ FPC finalizes a MANAGED `out` parameter on entry — and only a managed one.
  Measured against fpc 3.2.2, `out v: Integer` and `out c: Char` behave exactly
  like `var` (the caller's value survives), `out s: ShortString` likewise (a
  shortstring is not managed), while `out` of an AnsiString, a dynamic array, an
  interface, a Variant or a managed record hands the callee an EMPTY value. That
  matters because a callee which assigns on only some paths otherwise returns the
  caller its own previous value, with no way to tell — the same silent
  stale-value shape as bug-a-a-failed-supports-left-the-out-interface-set.

  Emitted as an ordinary ASSIGNMENT of the empty value rather than as a new
  finalize-through-pointer emitter, which is the whole reason this is short: a
  managed assignment ALREADY releases the old value before storing the new one,
  and assigning through a by-ref parameter already stores into the CALLER. So
  "finalize on entry" is exactly `s := ''` / `d := nil` / `f := nil` written at
  the top of the body, and every backend gets it from paths it already has.
  (`d := nil` through a var param only started working in
  bug-a-a-whole-dynarray-assignment-to-a-var-parameter-is-discarded — this pass
  would have been silently inert on dynarrays before that.)

  Returns True when it emitted a clear. Variant and managed-record `out` params
  are NOT handled yet and are listed in the ticket: neither has an empty-value
  assignment to synthesise here (`v := Unassigned` renders as "None", not the
  empty FPC prints, and a record has no empty literal at all), so they need the
  finalize primitive this pass was written to avoid.
  bug-a-an-out-parameter-of-a-managed-type-is-not-cleared }
function OverloadsBySameTypes(const nm: AnsiString): Boolean;
{ Does a routine nm take one of the types that are the same as another here and
  not in fpc (UnicodeString, Extended)? }
var i, ai: Integer;
begin
  Result := True;
  i := 0;
  while i < TokCount do
  begin
    if NestIsRoutineDecl(i) and TokenCaseEqual(i + 1, nm) then
      while (i < TokCount) and (Tokens[i].Kind <> tkRParen) do
      begin
        if (Tokens[i].Kind = tkIdent) and
           (TokenCaseEqual(i, 'UnicodeString') or TokenCaseEqual(i, 'WideString') or
            TokenCaseEqual(i, 'RawByteString') or TokenCaseEqual(i, 'UTF8String') or
            TokenCaseEqual(i, 'ShortString') or TokenCaseEqual(i, 'PWideChar') or
            TokenCaseEqual(i, 'PUnicodeChar') or TokenCaseEqual(i, 'AnsiString') or
            TokenCaseEqual(i, 'Extended') or TokenCaseEqual(i, 'Currency') or
            TokenCaseEqual(i, 'Comp')) then Exit;
        { ...or a name of one's own for it }
        if (Tokens[i].Kind = tkIdent) and (Tokens[i - 1].Kind in [tkColon, tkOf]) then
        begin
          ai := FindTypeAlias(GetTokenStr(i));
          if ai >= 0 then
            if IntToTypeKind(AliasTk[ai]) in [tyAnsiString, tyString, tyDouble, tyInt64, tyPointer] then Exit;
        end;
        Inc(i);
      end;
    Inc(i);
  end;
  Result := False;
end;

procedure FillCapturedSlot(upSym, capSym, k, base: Integer);
{ The slot of capture capSym := entry base + k of the frame upSym points at. Entry 0 is
  the address of the parent's Self, whose slot takes the instance; a record's
  Self is its address already. }
var ov, node, asg: Integer;
begin
  ov := AllocVar('', tyPointer);
  Syms[ov].Offset := Syms[capSym].Offset;
  node := AllocNode(AN_INDEX);
  ASTLeft[node] := GenMakeIdent(upSym, tyPointer);
  ASTRight[node] := GenMakeIntLit(base + k);
  ASTTk[node] := Ord(tyPointer);
  if (k = 0) and not UClsIsRecord[Syms[capSym].RecName - REC_UCLASS_BASE] then
  begin
    asg := AllocNode(AN_DEREF);
    ASTLeft[asg] := node;
    ASTTk[asg] := Ord(tyPointer);
    node := asg;
  end;
  asg := AllocNode(AN_ASSIGN);
  ASTLeft[asg] := GenMakeIdent(ov, tyPointer);
  ASTRight[asg] := node;
  ASTTk[asg] := Ord(tyPointer);
  CompileAST(asg);
end;

function ClearManagedOutParam(symIdx: Integer): Boolean;
var identNode, valNode: Integer;
begin
  Result := False;
  if symIdx < 0 then Exit;
  identNode := AllocNode(AN_IDENT);
  ASTIVal[identNode] := symIdx;
  ASTTk[identNode] := Ord(Syms[symIdx].TypeKind);
  if Syms[symIdx].IsArray and (Syms[symIdx].ArrLen = -1) then
  begin
    { dynamic array -> nil: releases the caller's handle, stores nil }
    valNode := AllocNode(AN_INT_LIT);
    ASTIVal[valNode] := 0;
    ASTTk[valNode] := Ord(tyPointer);
  end
  else if (Syms[symIdx].TypeKind = tyAnsiString) and not Syms[symIdx].IsArray then
  begin
    valNode := AllocNode(AN_STR_LIT);
    ASTSOffset[valNode] := 0;
    ASTSLen[valNode] := 0;
    ASTTk[valNode] := Ord(tyString);
  end
  else if SymIsComInterface(symIdx) then
  begin
    { the slot is zeroed by the interface := nil arm, which releases the old
      reference first }
    valNode := AllocNode(AN_INT_LIT);
    ASTIVal[valNode] := 0;
    ASTTk[valNode] := Ord(tyPointer);
  end
  else if (Syms[symIdx].TypeKind = tyVariant) and not Syms[symIdx].IsArray then
  begin
    { Variant and managed record have no empty-value LITERAL to assign, which
      is why the assignment trick above stopped at three kinds. They go through
      the finalize primitive instead — the same AN_MANAGED_INIT node
      `Finalize(x)` builds, which by then knew both kinds. So this is still not
      a new emitter: it is the intrinsic the user can already write by hand,
      emitted at the head of the body.

      `Finalize`, not `Initialize`: an out param's incoming bytes ARE the
      caller's live references, and dropping them without releasing is the leak
      the ticket names. PXXVarClear reads the tag, releases what that tag says
      is a reference, and writes VT_EMPTY — idempotent, so a callee that also
      calls Finalize(v) itself decrements nothing the second time.
      feature-a-finalize-an-out-variant-and-managed-record }
    valNode := AllocNode(AN_MANAGED_INIT);
    ASTLeft[valNode] := identNode;
    ASTIVal[valNode] := 1;                { 1 = Finalize }
    CompileAST(valNode);
    Result := True;
    Exit;
  end
  else if (Syms[symIdx].TypeKind = tyRecord) and not Syms[symIdx].IsArray and
          RecordHasManagedFields(SymTR[symIdx].RecId) then
  begin
    { Managed record: PXXRecordFinalize releases each managed field and nils
      it, leaving the UNMANAGED members alone — which is FPC's `out` exactly.
      A record with no managed fields is deliberately not cleared: FPC does not
      finalize it either, so the caller's value survives, and zeroing it here
      would be a divergence in the other direction (the same trap the ordinal
      rows of the test guard against). }
    valNode := AllocNode(AN_MANAGED_INIT);
    ASTLeft[valNode] := identNode;
    ASTIVal[valNode] := 1;                { 1 = Finalize }
    CompileAST(valNode);
    Result := True;
    Exit;
  end
  else
    Exit;   { not managed, or a kind with no empty literal — see the note above }
  CompileAST(GenMakeAssign(identNode, valNode));
  Result := True;
end;

procedure PreScanSkipRoutineBody;
{ Declaration pre-scan helper (pass 1). On entry CurTok is the first token after a
  routine's header + directives (i.e. the start of its local-declaration part or
  its `begin`/`asm`). Consumes the local declarations and the body, including the
  trailing `;`, so the top-level decl walk can continue to the next declaration.
  Nested routines are skipped recursively so their own `begin..end` do not
  terminate the enclosing body early. Statement bodies never contain type
  declarations, so the begin/asm block is closed by a plain begin/case/try/asm
  vs end depth count. }
var depth: Integer;
begin
  { Local declaration part: advance to this routine's begin/asm, recursing into
    any nested routine (its keyword is the only begin/asm-bearing construct that
    can appear here). var/const/type/label tokens — including a local
    `record..end` — are passed over verbatim; only a nested routine introduces a
    begin we must not mistake for our own. }
  while not (CurTok.Kind in [tkBegin, tkAsm, tkEOF]) do
  begin
    { NestIsRoutineDecl, not a bare keyword test: a procedural TYPE
      (`type TP = procedure(l: LongInt);`, `var cb: procedure;`) starts with the
      same keyword and is NOT a nested routine. This walk used to take the
      keyword alone, skip the "signature", eat the `;` and then hunt for that
      phantom routine's `begin` — which found the ENCLOSING routine's, so the
      real body was consumed as the phantom's and the parse ran off the end of
      the program. Any routine-local procedural type did it; a local record or
      pointer type was fine. NestIsRoutineDecl already carries exactly this
      discrimination, and documents it; this was a second hand-written copy
      that omitted it. bug-a-a-routine-local-procedural-type-eats-the-body }
    if NestIsRoutineDecl(TokPos - 1) then
    begin
      Next;                       { proc/func keyword }
      { skip the signature up to the ';' at paren depth 0 }
      depth := 0;
      while (CurTok.Kind <> tkEOF) and
            not ((CurTok.Kind = tkSemicolon) and (depth = 0)) do
      begin
        if CurTok.Kind = tkLParen then Inc(depth)
        else if CurTok.Kind = tkRParen then Dec(depth);
        Next;
      end;
      Eat(tkSemicolon);
      { skip calling-convention / directive clauses }
      while ((CurTok.Kind = tkIdent) and
             (CaseEqual(CurTok.SVal, 'inline') or CaseEqual(CurTok.SVal, 'register') or
              CaseEqual(CurTok.SVal, 'cdecl') or CaseEqual(CurTok.SVal, 'assembler') or
              CaseEqual(CurTok.SVal, 'generator') or CaseEqual(CurTok.SVal, 'async') or
              CaseEqual(CurTok.SVal, 'stackful') or CaseEqual(CurTok.SVal, 'stackless') or
              CaseEqual(CurTok.SVal, 'iram') or CaseEqual(CurTok.SVal, 'interrupt') or
              CaseEqual(CurTok.SVal, 'flexcolumn') or
              CaseEqual(CurTok.SVal, 'deprecated') or CaseEqual(CurTok.SVal, 'platform') or
              CaseEqual(CurTok.SVal, 'experimental') or CaseEqual(CurTok.SVal, 'unimplemented') or
              CaseEqual(CurTok.SVal, 'library') or
              CaseEqual(CurTok.SVal, 'external') or
              CaseEqual(CurTok.SVal, 'weakexternal'))) or
            (CurTok.Kind = tkOverload) or IsCallConvDirectiveTok or
            IsInertRoutineDirectiveTok do
      begin
        if (CurTok.Kind = tkIdent) and (CaseEqual(CurTok.SVal, 'external') or
                                        CaseEqual(CurTok.SVal, 'weakexternal')) then
        begin
          { external clause has no body; consume to its terminating ';' }
          while (CurTok.Kind <> tkEOF) and (CurTok.Kind <> tkSemicolon) do Next;
        end
        else if (CurTok.Kind = tkIdent) and CaseEqual(CurTok.SVal, 'deprecated') and
                (Tokens[TokPos].Kind = tkString) then
        begin Next; Next; end   { consume 'deprecated' and its message string }
        else
          Next;
        Eat(tkSemicolon);
      end;
      if CurTok.Kind = tkForward then begin Next; Eat(tkSemicolon); end
      else
        PreScanSkipRoutineBody;   { nested routine body }
    end
    else
      Next;
  end;
  { Body: balanced begin/asm .. end (case/try open inner ends too). }
  if CurTok.Kind in [tkBegin, tkAsm] then
  begin
    depth := 1;
    Next;
    while (depth > 0) and (CurTok.Kind <> tkEOF) do
    begin
      if CurTok.Kind in [tkBegin, tkCase, tkTry, tkAsm, tkRecord] then Inc(depth)
      else if CurTok.Kind = tkEnd then Dec(depth);
      Next;
    end;
  end;
  Eat(tkSemicolon);
end;

{ FPC's `class operator Initialize/Finalize` are MANAGEMENT operators: the
  compiler invokes them at a variable's LIFETIME events, not at an expression.
  So they are woven into the routine's body rather than dispatched from a call
  site:

    Initialize(v0); Initialize(v1); ...
    try BODY finally Finalize(v0); Finalize(v1); ... end;

  A desugar, deliberately, and not an extension of the managed-local cleanup:
  that cleanup is six per-target emitters deep, while `try..finally` already
  covers every way a routine can leave — falling off the end, `Exit`, an
  exception — on every target, which is exactly the guarantee a Finalize needs.
  One shape, no backend edit, right on xtensa the day it is right on x86-64.

  Order is FPC 3.2.2's, measured rather than assumed: BOTH lists run in
  DECLARATION order — a routine with x.n=1 and y.n=2 prints `fin 1` then
  `fin 2`, not the reverse a stack discipline would suggest.

  Deliberately NOT covered, each measured against FPC first: a function's
  Result slot (FPC does not initialize one either), and the slot is not zeroed
  before Initialize runs (FPC hands over raw memory — an ordinary Integer field
  still held $5A5A5A5A, only the managed fields were nil).

  GLOBALS are covered, wrapped around the main body (WrapMainBodyManagementOps)
  — and here we deliberately go PAST FPC 3.2.2, which initializes a record-typed
  global and then never finalizes it. Delphi's managed records do finalize
  globals, a Finalize that never runs is a leak by construction, and the whole
  point of the operator is the pairing; so the divergence is one FPC line
  missing, not one of ours too many.

  What is NOT reached is refused rather than left silent: an ARRAY of a managed
  record, and any record or class that merely CONTAINS one in a field, both of
  which FPC handles through recursive RTTI and this per-symbol desugar does not.
  feature-pascal-management-operators-nested-and-array }

{ Does this record type itself declare a management operator? }
function RecHasScopeManagementOp(recId: Integer): Boolean;
{ INITIALIZE/FINALIZE ONLY -- the two operators this scope desugar has to
  synthesise code for, not "does this record have a management operator".
  Copy and AddRef are dispatched elsewhere (the assignment lowering and the
  by-value argument temp) and need nothing from this pass, so a record
  declaring only those is NOT a target here and must not be refused by it.

  Renamed from RecHasManagementOp 2026-09-06: the old name claimed all four
  and the refusal below quoted it back to the user as "a record with a
  management operator", which is a rule the compiler does not apply -- a
  Copy-only record satisfies that wording and compiles anyway. Measured, one
  operator at a time, on `var d: array of TR`: Copy only compiles, AddRef only
  compiles, Initialize only refuses, Finalize only refuses. That wording cost a
  real misreading: two sessions measured "an array of a record with Copy",
  reached opposite results because one record also declared Initialize, and
  spent a round trip on it. }
begin
  Result := (recId <> REC_NONE) and
            ((FindOpOverload(OPK_INITIALIZE, Ord(tyRecord), recId) >= 0) or
             (FindOpOverload(OPK_FINALIZE, Ord(tyRecord), recId) >= 0));
end;

{ ...and does it CONTAIN one, at any depth, in a field? The depth cap is the
  cheap guard against a record graph that refers back to itself. }
function RecContainsManagementOp(recId, depth: Integer): Boolean;
var ci, i, base, cnt, frec: Integer;
begin
  { Only user records/classes can hold one: the builtin descriptors are the
    compiler's own TProc/TSymbol/..., which no user operator can name. }
  Result := False;
  if (recId < REC_UCLASS_BASE) or (depth > 8) then Exit;
  ci := recId - REC_UCLASS_BASE;
  base := UClsFBase[ci];
  cnt := UClsFCount[ci];
  for i := 0 to cnt - 1 do
    if IntToTypeKind(UFldTk[base + i]) = tyRecord then
    begin
      { UFldTk carries the ELEMENT kind, so an `array of TFoo` field lands here
        too — also unsupported, also refused. }
      frec := UFldRec_[base + i];
      if RecHasScopeManagementOp(frec) or RecContainsManagementOp(frec, depth + 1) then
      begin
        Result := True;
        Exit;
      end;
    end;
end;

{ True iff a record FIELD is the shape the synthesised loop can iterate: one
  dimension, a FIXED extent recorded here, record ELEMENTS rather than
  dynamic-array handles. The field-table mirror of SymIsLoopableManagedArray,
  and it exists for the same reason that one does -- the refusal below and the
  emission in AppendManagedFieldOps must agree on the SAME predicate. A shape
  the refusal lets through and the walk skips is a declared Initialize that
  silently never runs, which is the defect this whole pass refuses rather than
  compiles.

  UFldTk carries the ELEMENT kind for an array field, so it is `tyRecord` for
  `array[0..1] of TFoo` exactly as it is for a plain `TFoo` field; UFldIsArray
  is the only thing that separates them.

  DIMENSIONALITY IS NOT A LIMIT HERE and it used to be. Storage is flat
  row-major, UFldArrLen is the FLAT element count (the product of the spans),
  and the walk visits elements in that order -- which is the order fpc runs them
  in. Measured 2026-09-07 against fpc 3.2.2: a 2-D field, a 3-D field with three
  non-zero low bounds, and a 2-D field whose element holds its own 1-D array
  field all match element for element. What the walk must get right is not the
  dimension count but the INDEX SPACE, and the two differ -- see the low-bound
  note in AppendManagedFieldOps. }
function FldIsLoopableManagedArray(fi: Integer): Boolean;
begin
  FldIsLoopableManagedArray :=
    UFldIsArray[fi] and (IntToTypeKind(UFldTk[fi]) = tyRecord) and
    (UFldArrLen[fi] > 0) and
    (UFldDynDepth[fi] = 0) and (UFldRec_[fi] <> REC_NONE);
end;

{ Why an array is out of the walk's reach.

  UMF_NDIMS IS GONE as of 2026-09-07: a multi-dimensional fixed array is walked
  flat now, measured against fpc 3.2.2 up to three dimensions with every low
  bound non-zero. Only the dynamic case is left as a real refusal.

  UMF_UNSIZED stays because the REFUSAL must be total even where the MESSAGE is
  speculative. The walk skips any array the predicate rejects, and a silent skip
  is the one outcome this pass exists to prevent, so the refusal is keyed on the
  predicate rather than on `DynDepth > 0` -- which means it can in principle fire
  for a fixed array whose recorded extent is not positive. I could not construct
  that shape and the message says so rather than inventing a cause for it. }
const
  UMF_DYN     = 1;   { `array of TFoo` -- extent is a runtime length }
  UMF_UNSIZED = 2;   { a fixed array whose recorded extent is not usable -- unconstructed }

{ The refusal text for one reason code, for an array SYMBOL (`what` = 'array')
  or an array FIELD (`what` = 'array field'). Spelled once so the four call
  sites cannot drift, and each arm names its OWN obstacle and its OWN follow-up
  ticket rather than a shared "not supported yet". }
function UnreachableManagedArrayMsg(why: Integer; what: String): String;
begin
  if why = UMF_DYN then
    UnreachableManagedArrayMsg :=
      'a DYNAMIC ' + what + ' holding a record that declares Initialize or '
      + 'Finalize is not managed yet: measured against fpc 3.2.2, those run '
      + 'inside SetLength as elements come and go, not at scope entry, so this '
      + 'desugar is the wrong place for them and a loop over Length() here '
      + 'would initialize nothing at all. A FIXED ' + what
      + ' of any dimensionality is iterated '
      + '(feature-p-dynamic-arrays-of-records-with-class-operators)'
  else
    UnreachableManagedArrayMsg :=
      'an ' + what + ' holding a record that declares Initialize or Finalize '
      + 'has no usable element count recorded, so this pass refuses it rather '
      + 'than skipping it silently. No source is known to reach this arm; if '
      + 'you have hit it, that source is the finding '
      + '(feature-pascal-management-operators-nested-and-array)';
end;

{ A CLASS field that takes part in object-lifetime management: a record (or a
  fixed array of one) that declares Initialize/Finalize itself or holds one at
  any depth. Answers the record id, else -1. Its operators run from the class
  layout descriptor (member kind 8) -- PXXClassInitialize after the VMT stamp,
  PXXClassFinalize after the Destroy chain -- never from the scope desugar.
  Also used for a FIELD OF SUCH A RECORD while flattening. feature-pascal-management-operators-on-a-class-field }
function FieldMgmtOpRec(fi: Integer): Integer;
var r: Integer;
begin
  Result := -1;
  if IntToTypeKind(UFldTk[fi]) <> tyRecord then Exit;
  if UFldIsArray[fi] and not FldIsLoopableManagedArray(fi) then Exit;
  r := UFldRec_[fi];
  if RecHasScopeManagementOp(r) or RecContainsManagementOp(r, 0) then Result := r;
end;

{ How many kind-8 members ONE instance of record r flattens to: one for r's
  own operators, then, per participating field, one member covering a whole
  leaf (a record that declares operators and holds none deeper, any array
  length, via the member's element count) or, for a record that holds more,
  its own flattening once per element. Must agree with rtti_emit.inc's
  MgmtEmitRec member for member. }
function RecMgmtFlatCount(r, depth: Integer): Integer;
var ci, i, fi, fr, n: Integer;
begin
  Result := 0;
  if (r < REC_UCLASS_BASE) or (depth > 8) then Exit;
  if RecHasScopeManagementOp(r) then Inc(Result);
  ci := r - REC_UCLASS_BASE;
  for i := 0 to UClsFCount[ci] - 1 do
  begin
    fi := UClsFBase[ci] + i;
    fr := FieldMgmtOpRec(fi);
    if fr < 0 then Continue;
    if UFldIsArray[fi] then n := UFldArrLen[fi] else n := 1;
    if RecContainsManagementOp(fr, 0) then
      Result := Result + n * RecMgmtFlatCount(fr, depth + 1)
    else
      Inc(Result);
  end;
end;

{ ...the same for a field of a CLASS (UFldOff_ is absolute there). }
function FieldMgmtFlatCount(fi: Integer): Integer;
var fr, n: Integer;
begin
  Result := 0;
  fr := FieldMgmtOpRec(fi);
  if fr < 0 then Exit;
  if UFldIsArray[fi] then n := UFldArrLen[fi] else n := 1;
  if RecContainsManagementOp(fr, 0) then
    Result := n * RecMgmtFlatCount(fr, 1)
  else
    Result := 1;
end;

{ How many kind-8 members the class `ci` carries, its parents' fields included
  (one flat descriptor covers the chain). 0 = construction needs no
  PXXClassInitialize. }
function ClassMgmtFieldCount(ci: Integer): Integer;
var c, i: Integer;
begin
  Result := 0;
  c := ci;
  while c >= 0 do
  begin
    for i := 0 to UClsFCount[c] - 1 do
      Result := Result + FieldMgmtFlatCount(UClsFBase[c] + i);
    c := UClsParent[c];
  end;
end;

{ Any class in the program with a kind-8 member: a metaclass construction
  (class known only at run time) calls PXXClassInitialize iff this holds. }
function AnyClassHasMgmtFields: Boolean;
var c: Integer;
begin
  Result := False;
  for c := 0 to UClsCount - 1 do
    if (not UClsIsRecord[c]) and (not UClsIsInterface[c]) and
       (ClassMgmtFieldCount(c) > 0) then
    begin
      Result := True;
      Exit;
    end;
end;

{ Does `recId` contain a managed field the FIELD WALK below cannot reach?

  The walk descends plain record-typed fields, and since 2026-09-07 it also
  iterates a FIXED ONE-DIMENSIONAL array field -- `arr: array[0..1] of TFoo`
  inside a record gets the same synthesised loop the array-of-record SYMBOL
  case gets. What is still out of reach is the array shape that has no bounds
  this pass can read: a DYNAMIC array field (its extent is a runtime length)
  and a MULTI-DIMENSIONAL one (the synthesised loop is 1-D). Those stay REFUSED
  rather than silently skipped, which is this pass's whole convention: a
  declared invariant that never runs is a plausible wrong value far from the
  cause.

  UFldTk carries the ELEMENT kind for an array field, so `tyRecord` alone does
  not separate an array field from a plain one; UFldIsArray is what does, and
  FldIsLoopableManagedArray is what says whether the walk can iterate it. That
  predicate is asked HERE and in AppendManagedFieldOps and nowhere else -- the
  two must not drift apart, because the disagreement is silent in exactly one
  direction. }
function RecContainsUnreachableManagedField(recId, depth: Integer;
                                           var why: Integer): Boolean;
var ci, i, fi, base, cnt, frec: Integer;
begin
  Result := False;
  if (recId < REC_UCLASS_BASE) or (depth > 8) then Exit;
  ci := recId - REC_UCLASS_BASE;
  base := UClsFBase[ci];
  cnt := UClsFCount[ci];
  for i := 0 to cnt - 1 do
  begin
    fi := base + i;
    if IntToTypeKind(UFldTk[fi]) = tyRecord then
    begin
      frec := UFldRec_[fi];
      if UFldIsArray[fi] and (not FldIsLoopableManagedArray(fi)) then
      begin
        if RecHasScopeManagementOp(frec) or RecContainsManagementOp(frec, depth + 1) then
        begin
          if UFldDynDepth[fi] > 0 then why := UMF_DYN else why := UMF_UNSIZED;
          Result := True;
          Exit;
        end;
      end
      else if RecContainsUnreachableManagedField(frec, depth + 1, why) then
      begin
        { A loopable array field is reachable at THIS level, but its ELEMENT is
          a record like any other and may itself hide an unreachable field --
          and so may a plain record field. One recursion serves both. }
        Result := True;
        Exit;
      end;
    end;
  end;
end;

{ The class shapes still refused: a DYNAMIC (or unsized) array of a
  management-operator record, as a class field or anywhere inside one -- its
  elements come and go with SetLength, not with the object. And a flattening
  past 4096 members, which would be descriptor bloat rather than a program.
  '' = nothing refused. Checked at a variable of the class type AND at every
  static construction, so a class reached only through an ancestor-typed
  variable is not let through. feature-pascal-management-operators-on-a-class-field }
function ClassMgmtFieldRefusal(ci: Integer): String;
var c, i, fi, r, why: Integer;
begin
  Result := '';
  c := ci;
  while c >= 0 do
  begin
    for i := 0 to UClsFCount[c] - 1 do
    begin
      fi := UClsFBase[c] + i;
      if IntToTypeKind(UFldTk[fi]) <> tyRecord then Continue;
      r := UFldRec_[fi];
      if not (RecHasScopeManagementOp(r) or RecContainsManagementOp(r, 0)) then Continue;
      if UFldIsArray[fi] and not FldIsLoopableManagedArray(fi) then
      begin
        if (UFldDynDepth[fi] > 0) or (UFldArrLen[fi] = -1) then
          Result := UnreachableManagedArrayMsg(UMF_DYN, 'class field')
        else
          Result := UnreachableManagedArrayMsg(UMF_UNSIZED, 'class field');
        Exit;
      end;
      if RecContainsUnreachableManagedField(r, 0, why) then
      begin
        Result := UnreachableManagedArrayMsg(why, 'array field');
        Exit;
      end;
    end;
    c := UClsParent[c];
  end;
  if ClassMgmtFieldCount(ci) > 4096 then
    Result := 'this class holds more than 4096 records with management operators '
      + '(fixed arrays included); its layout descriptor would carry one entry each, '
      + 'so it is refused rather than emitted (' + 'feature-pascal-management-operators-on-a-class-field' + ')';
end;

{ Append one management-operator call for `argNode` to a seq chain. The two
  copies this replaces differed only in which overload kind they asked for. }
procedure AppendManagedOpCall(opIdx, argNode: Integer; var head, tail: Integer);
var callNode, newSeq: Integer;
begin
  callNode := GenMakeCall6(opIdx, tyUnknown, argNode, -1, -1, -1, -1, -1);
  newSeq := GenMakeSeq(callNode, -1);
  if head = -1 then head := newSeq else ASTRight[tail] := newSeq;
  tail := newSeq;
end;

{ Mutually recursive with AppendManagedFieldOps: a record can hold an array of
  records, and each of those elements can hold a record, with no fixed
  alternation. The recursion terminates on the depth cap the field walk already
  carries. }
procedure AppendManagedArrayOps(baseNode, recId, opk, lo, hi: Integer;
                                postOrder: Boolean; var head, tail: Integer); forward;

{ Walk the managed fields of `recId` under `baseNode` and append their calls.

  ORDER IS MEASURED, NOT ASSUMED, and it is not the same in both directions.
  Against fpc 3.2.2, for a record that has its OWN operator and a managed field:

      init Foo   <- the FIELD                 Initialize: fields, then self
      init Bar   <- the containing record
      fin  Bar   <- the containing record     Finalize:   self, then fields
      fin  Foo   <- the FIELD

  So Initialize is POST-order and Finalize is PRE-order, the construct/destruct
  symmetry. Within one level it is declaration order FORWARD for both -- fpc
  does NOT reverse siblings, array elements or the locals of a scope on the way
  out, which is the part that looks wrong beside the nesting rule and was
  measured separately (`a`, `n.p`, `n.q`, `b` finalize 0,1,2,3).

  `baseNode` is CLONED at every use. It has to be: the same path appears once as
  a call argument and again as the base of the recursion, and CloneAST exists
  for exactly this ("a value node must appear in two places without the two
  occurrences aliasing one node"). Sharing it would put one node under two
  parents.

  A FIXED ONE-DIMENSIONAL array field is iterated by AppendManagedArrayOps
  under this field's own path -- the same loop the array-of-record SYMBOL case
  gets, with an AN_FIELD base instead of an AN_IDENT one. Its low bound comes
  from the FIELD table (UFldArrDimLo), not from the symbol table, and it is the
  SOURCE index: `f: array[2..3] of TFoo` runs 2..3, because the AN_INDEX node
  under an AN_FIELD base is lowered against the field's own RecFieldArrLo.
  ORDER measured against fpc 3.2.2, not assumed: the array field sits at the
  same place in the pre/post-order rule as a plain nested field, and its
  ELEMENTS run ASCENDING in both directions. For a record with its own operator
  and an `array[2..3] of TFoo` field, 3.2.2 gives `init Foo 2, init Foo 3, init
  Baz` and `fin Baz, fin Foo 2, fin Foo 3`.
  Dynamic and multi-dimensional array fields are still skipped here and refused
  by the caller -- see RecContainsUnreachableManagedField, which asks the same
  FldIsLoopableManagedArray predicate this walk does. }
procedure AppendManagedFieldOps(baseNode, recId, depth, opk: Integer;
                                postOrder: Boolean; var head, tail: Integer);
var ci, i, fi, base, cnt, frec, fldNode, opIdx, flo: Integer;
begin
  if (recId < REC_UCLASS_BASE) or (depth > 8) then Exit;
  ci := recId - REC_UCLASS_BASE;
  base := UClsFBase[ci];
  cnt := UClsFCount[ci];
  for i := 0 to cnt - 1 do
  begin
    fi := base + i;
    if (IntToTypeKind(UFldTk[fi]) = tyRecord) and
       (UFldRec_[fi] <> REC_NONE) and
       ((not UFldIsArray[fi]) or FldIsLoopableManagedArray(fi)) then
    begin
      frec := UFldRec_[fi];
      if RecHasScopeManagementOp(frec) or RecContainsManagementOp(frec, depth + 1) then
      begin
        fldNode := AllocNode(AN_FIELD);
        ASTLeft[fldNode] := CloneAST(baseNode);
        ASTSOffset[fldNode] := UFldNOff[fi];
        ASTSLen[fldNode] := UFldNLen[fi];
        ASTTk[fldNode] := Ord(tyRecord);
        if UFldIsArray[fi] then
        begin
          { An ARRAY field: one synthesised loop over its elements, whose body
            is the element's own operator plus the element's own field walk --
            AppendManagedArrayOps builds both, so the nesting rule inside an
            element is the same one that holds anywhere else. }
          { THE INDEX SPACE DIFFERS BY DIMENSION COUNT, and this is the one
            fact the multi-dimensional case turns on. MEASURED 2026-09-07, not
            derived: a synthesised single-subscript AN_INDEX over a 1-D field
            is lowered in SOURCE index space -- the field's own low bound is
            subtracted, so `array[2..3]` must be walked 2..3. Over an N-D field
            nothing is subtracted and the same node is read in FLAT space, so
            it must be walked 0..count-1. Walking an N-D field from its low
            bound writes one element PAST the array and leaves the first
            uninitialized: `array[1..2, 5..7]` printed `001234` against fpc's
            `012345` and finalized a sixth element holding the neighbouring
            scalar field.
            A single subscript written in SOURCE selects a whole ROW
            (BuildPartialNDRowIndex, measured: `b.f[2]` lands at element 3 of a
            2x3), but this node never goes through that parser path -- nothing
            fills NDInfo* or stamps ASTNDRowSubs for it -- which is why it is an
            element index at all. }
          if UFldArrNDims[fi] > 1 then flo := 0
          else flo := UFldArrDimLo[fi * MAX_ARR_DIMS];
          AppendManagedArrayOps(fldNode, frec, opk,
                                flo, flo + UFldArrLen[fi] - 1,
                                postOrder, head, tail);
        end
        else
        begin
          opIdx := FindOpOverload(opk, Ord(tyRecord), frec);
          if postOrder then
          begin
            AppendManagedFieldOps(fldNode, frec, depth + 1, opk, postOrder, head, tail);
            if opIdx >= 0 then AppendManagedOpCall(opIdx, CloneAST(fldNode), head, tail);
          end
          else
          begin
            if opIdx >= 0 then AppendManagedOpCall(opIdx, CloneAST(fldNode), head, tail);
            AppendManagedFieldOps(fldNode, frec, depth + 1, opk, postOrder, head, tail);
          end;
        end;
      end;
    end;
  end;
end;

{ Append one statement to a management-operator seq chain. }
procedure AppendManagedStmt(stmtNode: Integer; var head, tail: Integer);
var newSeq: Integer;
begin
  newSeq := GenMakeSeq(stmtNode, -1);
  if head = -1 then head := newSeq else ASTRight[tail] := newSeq;
  tail := newSeq;
end;

{ `k := lo; while k <= hi do begin <element ops>; k := k + 1 end` for a FIXED
  array of a managed record.

  A fixed array symbol keeps its bounds as `ConstVal` (the LOW bound -- see
  AllocArray, which stores it there) and `ArrLen`. The loop runs in SOURCE index
  space, not 0-based: the AN_INDEX node it builds is read exactly the way `a[3]`
  in the source is, so for `array[3..5] of TFoo` it must run 3..5.
  test_mgmt_operators_array covers a non-zero lower bound for that reason -- a
  0-based loop is right for the 0-based declaration and silently initializes the
  wrong three slots for the other one.

  ORDER: elements ASCENDING for both Initialize and Finalize. fpc does not
  reverse array elements on the way out; measured against 3.2.2, `init 0/1/2`
  then `fin 0/1/2`. That is the same forward rule that holds for sibling fields
  and for a scope's locals, and it is NOT the pre/post-order rule that holds
  ACROSS nesting levels -- which still applies WITHIN one element, so the body
  is built by the same AppendManagedFieldOps walk a plain record local gets.

  Built as an AN_WHILE with the increment at the BOTTOM of the body. The for-in
  desugars deliberately put theirs at the TOP because AN_WHILE's continue target
  is the condition test, so a `Continue` in a user body would skip a bottom
  increment and spin forever. That hazard cannot arise here: the body is
  synthesised operator calls and contains no user statement to `Continue` from. }
procedure AppendManagedArrayOpsTo(baseNode, recId, opk, lo, hiNode: Integer;
                                postOrder: Boolean; var head, tail: Integer);
var kSym, condN, idxN, incN, whileN, opIdx: Integer;
    bHead, bTail: Integer;
begin
  bHead := -1; bTail := -1;
  kSym := AllocVar('', tyInteger);
  idxN := AllocNode(AN_INDEX);
  { `baseNode` is the ARRAY-valued node -- an AN_IDENT for an array SYMBOL, an
    AN_FIELD for an array FIELD. It is cloned in because the caller keeps
    ownership of its own node; a shared one would sit under two parents, which
    is the aliasing CloneAST exists for. }
  ASTLeft[idxN]  := CloneAST(baseNode);
  ASTRight[idxN] := GenMakeIdent(kSym, tyInteger);
  ASTTk[idxN]    := Ord(tyRecord);
  opIdx := FindOpOverload(opk, Ord(tyRecord), recId);
  if postOrder then
  begin
    AppendManagedFieldOps(idxN, recId, 0, opk, postOrder, bHead, bTail);
    if opIdx >= 0 then AppendManagedOpCall(opIdx, CloneAST(idxN), bHead, bTail);
  end
  else
  begin
    if opIdx >= 0 then AppendManagedOpCall(opIdx, CloneAST(idxN), bHead, bTail);
    AppendManagedFieldOps(idxN, recId, 0, opk, postOrder, bHead, bTail);
  end;
  { No operator anywhere in the element: emit nothing at all rather than a loop
    whose body is empty, which would still cost hi-lo+1 iterations at runtime. }
  if bHead = -1 then Exit;
  incN := GenMakeAssign(GenMakeIdent(kSym, tyInteger),
                        GenMakeArith(Ord(tkPlus), GenMakeIdent(kSym, tyInteger),
                                     GenMakeIntLit(1)));
  AppendManagedStmt(incN, bHead, bTail);
  condN := GenMakeCmp(Ord(tkLe), GenMakeIdent(kSym, tyInteger), hiNode);
  whileN := AllocNode(AN_WHILE);
  ASTLeft[whileN]  := condN;
  ASTRight[whileN] := bHead;
  AppendManagedStmt(GenMakeAssign(GenMakeIdent(kSym, tyInteger),
                                  GenMakeIntLit(lo)), head, tail);
  AppendManagedStmt(whileN, head, tail);
end;

procedure AppendManagedArrayOps(baseNode, recId, opk, lo, hi: Integer;
                                postOrder: Boolean; var head, tail: Integer);
begin
  AppendManagedArrayOpsTo(baseNode, recId, opk, lo, GenMakeIntLit(hi), postOrder, head, tail);
end;

function RecRunsManagementOps(recId: Integer): Boolean;
begin
  Result := (recId >= REC_UCLASS_BASE) and
            (RecHasScopeManagementOp(recId) or RecContainsManagementOp(recId, 0));
end;

{ Initialize or Finalize cntNode (-1: one) records of type recId from addrNode
  on, as the explicit forms do: Initialize(x), New(p), InitializeArray(p, ..)
  and their opposites. fpc's order is the one of a local variable: the managed
  fields are made empty, then the operators run, the fields' before the
  record's own; Finalize goes the other way. Elements ascend in both.
  bug-p-explicit-initialize-and-new-skip-the-class-operators }
function BuildManagedPtrOps(addrNode, recId, cntNode: Integer; isFin: Boolean): Integer;
var pv, cv, head, tail, plain, cntUse, hi, why: Integer;
begin
  if RecContainsUnreachableManagedField(recId, 0, why) then
    Error(UnreachableManagedArrayMsg(why, 'array field'));
  head := -1; tail := -1;
  pv := AllocVar('', tyPointer);
  Syms[pv].PtrElemTk := tyRecord;
  Syms[pv].PtrElemRec := recId;
  AppendManagedStmt(GenMakeAssign(GenMakeIdent(pv, tyPointer), addrNode), head, tail);
  cntUse := -1; hi := GenMakeIntLit(0);
  if cntNode >= 0 then
  begin
    cv := AllocVar('', tyInteger);
    AppendManagedStmt(GenMakeAssign(GenMakeIdent(cv, tyInteger), cntNode), head, tail);
    cntUse := GenMakeIdent(cv, tyInteger);
    hi := GenMakeArith(Ord(tkMinus), GenMakeIdent(cv, tyInteger), GenMakeIntLit(1));
  end;
  plain := AllocNode(AN_MANAGED_INIT);
  ASTLeft[plain] := AllocNode(AN_INDEX);
  ASTLeft[ASTLeft[plain]] := GenMakeIdent(pv, tyPointer);
  ASTRight[ASTLeft[plain]] := GenMakeIntLit(0);
  ASTTk[ASTLeft[plain]] := Ord(tyRecord);
  ASTRight[plain] := cntUse;
  ASTIVal[plain] := Ord(isFin);
  if not isFin then AppendManagedStmt(plain, head, tail);
  if isFin then
    AppendManagedArrayOpsTo(GenMakeIdent(pv, tyPointer), recId, OPK_FINALIZE, 0, hi, False, head, tail)
  else
    AppendManagedArrayOpsTo(GenMakeIdent(pv, tyPointer), recId, OPK_INITIALIZE, 0, hi, True, head, tail);
  if isFin then AppendManagedStmt(plain, head, tail);
  Result := head;
end;

{ The records p^ holds, when their type runs operators: recId and the count
  (-1: one record, else a fixed array of them). }
function PointeeManagementOps(ptrNode: Integer; var recId, cntNode: Integer): Boolean;
var der, recName, derefRem, baseTk, baseRec, saCnt, saRec, saSz: Integer; tk, saTk: TTypeKind;
begin
  Result := False;
  cntNode := -1;
  der := AllocNode(AN_DEREF);
  ASTLeft[der] := CloneAST(ptrNode);
  tk := tyInteger; recName := REC_NONE;
  ResolveDerefShape(ASTLeft[der], tk, recName, derefRem, baseTk, baseRec);
  if derefRem > 0 then Exit;
  ASTSOffset[der] := derefRem;
  ASTSLen[der] := baseTk;
  if baseRec > 0 then ASTIVal[der] := baseRec;
  ASTTk[der] := StrValTk(tk);
  if FinalizeArrayInfo(der, saCnt, saTk, saRec, saSz) then
  begin
    if (saTk <> tyRecord) or HandleArrayElem(der, saRec) or not RecRunsManagementOps(saRec) then Exit;
    recId := saRec;
    cntNode := GenMakeIntLit(saCnt);
    Result := True;
    Exit;
  end;
  if (NodeDynDepth(der) > 0) or (tk <> tyRecord) then Exit;
  recId := ResolveNodeRec(der);
  Result := RecRunsManagementOps(recId);
end;

{ True iff an array symbol is the shape AppendManagedArrayOps can iterate: one
  dimension, a FIXED extent known here, and record ELEMENTS rather than
  dynamic-array handles. Spelled once because the refusal below and the emission
  below it must agree -- a shape the refusal lets through and the emission skips
  is a declared Initialize that silently never runs, which is the exact defect
  regression-test-core-test-mgmt-operators was written for. }
function SymIsLoopableManagedArray(idx: Integer): Boolean;
begin
  SymIsLoopableManagedArray :=
    Syms[idx].IsArray and (Syms[idx].TypeKind = tyRecord) and
    (Syms[idx].ArrLen > 0) and
    (SymElemDynDepth[idx] = 0) and (SymTR[idx].ElemRec <> REC_NONE);
end;

{ The record id a symbol's management operators would belong to.

  For a plain record variable that is `RecName` (mirrored as `SymTR[].RecId`).
  For an ARRAY of records it is `ElemRecName` — `RecName` is meaningless there,
  because only AllocVar/AllocParam ever write it.

  Split out because reading `RecId` for an array symbol was wrong in the way
  that hides: symbol slots are RECYCLED, so an array's `RecName` held whatever
  the previous occupant left behind, and for `var arr: array[0..1] of TFoo`
  inside a proc that was reliably TFoo itself. The refusal below therefore
  fired, correctly, for the wrong reason — until `4a3c88532` cleared the field
  on recycle and the refusal went silent, letting an array of a managed record
  compile with an Initialize that never runs. That commit did not cause this;
  it removed the accident this was standing on, and named the class in its own
  message: twenty more `RecName` reads guarded by `TypeKind = tyRecord`, which
  is not a guard at all for an array symbol, since that field carries the
  ELEMENT kind.
  regression-test-core-test-mgmt-operators
  bug-a-allocarray-leaves-recname-stale-on-a-recycled-symbol-slot }
function SymManagedRecId(idx: Integer): Integer;
begin
  if Syms[idx].IsArray then SymManagedRecId := SymTR[idx].ElemRec
  else SymManagedRecId := SymTR[idx].RecId;
end;

function WrapManagementOpsRange(loSym, hiSym, retSym: Integer; wantGlobal: Boolean;
                               bodyNode: Integer): Integer;
var i, ip, fp, headInit, tailInit, headFin, tailFin, tryNode: Integer;
    mrec, alo, umfWhy: Integer;
    isTarget: Boolean;
begin
  Result := bodyNode;
  headInit := -1; tailInit := -1; headFin := -1; tailFin := -1;
  { The predicate writes `why` only on the path that returns True. Seeding it
    keeps a stale reason from a previous symbol out of the next symbol's
    message -- the loop below runs once per symbol and reuses the variable. }
  umfWhy := UMF_DYN;
  for i := loSym to hiSym do
  begin
    if wantGlobal then isTarget := Syms[i].Kind = skGlobal
    else isTarget := Syms[i].Kind = skLocal;
    { Refuse the shapes the desugar cannot reach, rather than compile a variable
      whose declared invariant simply never runs. An array needs a loop and a
      nested field needs a path, both of which FPC gets free from recursive RTTI
      and this pass does not have. }
    mrec := SymManagedRecId(i);
    if isTarget and (mrec <> REC_NONE) and
       (Syms[i].TypeKind in [tyRecord, tyClass]) then
    begin
      { A fixed one-dimensional array of a managed record is a synthesised loop
        now; a DYNAMIC or MULTI-DIMENSIONAL one still is not, and the two are
        refused for DIFFERENT reasons that the shared message used to blur.
        A multi-dimensional array has a perfectly readable extent and needs
        nested loops. A dynamic one is not this pass's job at all: measured
        against fpc 3.2.2, Initialize runs inside SetLength on the elements
        that come into existence and Finalize inside it on the ones that stop,
        with only the survivors finalized at scope exit -- so a scope-entry
        loop over Length() initializes ZERO elements and never sees one created
        later. That half needs a record RTTI descriptor SetLength can consult
        (feature-p-dynamic-arrays-of-records-with-class-operators). }
      if Syms[i].IsArray and (not SymIsLoopableManagedArray(i)) and
         (RecHasScopeManagementOp(mrec) or RecContainsManagementOp(mrec, 0)) then
      begin
        { Which of the two it is, asked the same way the FIELD side asks it.
          A dynamic array carries ArrLen -1 (or an open-array parameter's 1000
          placeholder) and a nonzero element dyn depth; anything else that got
          here is multi-dimensional. }
        if (SymElemDynDepth[i] > 0) or (Syms[i].ArrLen < 0) then
          umfWhy := UMF_DYN
        else
          umfWhy := UMF_UNSIZED;
        Error(UnreachableManagedArrayMsg(umfWhy, 'array'));
      end;
      { ...and a loopable array whose ELEMENT hides a managed field behind an
        array field the walk cannot iterate keeps the refusal the element's own
        shape would get. }
      if SymIsLoopableManagedArray(i) and
         RecContainsUnreachableManagedField(mrec, 0, umfWhy) then
        Error(UnreachableManagedArrayMsg(umfWhy, 'array field'));
      { A CLASS field is not this pass's job: a class instance's lifetime is
        not scope-bound, so nothing is emitted here for it. Measured against
        fpc 3.2.2: the field's Initialize runs at construction, before the
        constructor body, and its Finalize at Free, after the Destroy chain.
        Those run from the class layout descriptor (member kind 8,
        PXXClassInitialize / PXXClassFinalize). What that does not cover --
        an operator record nested deeper inside a field, or a dynamic array
        of one -- is still refused, by the same predicate the descriptor
        writer uses. feature-pascal-management-operators-on-a-class-field }
      if (Syms[i].TypeKind = tyClass) and (mrec >= REC_UCLASS_BASE) and
         (ClassMgmtFieldRefusal(mrec - REC_UCLASS_BASE) <> '') then
        Error(ClassMgmtFieldRefusal(mrec - REC_UCLASS_BASE));
      { ...and a DYNAMIC or MULTI-DIMENSIONAL array field at any depth needs
        bounds this pass cannot read, exactly as the array SYMBOL above does,
        so it keeps the same refusal. A fixed 1-D one is iterated by the walk. }
      if (Syms[i].TypeKind = tyRecord) and (not Syms[i].IsArray) and
         RecContainsUnreachableManagedField(mrec, 0, umfWhy) then
        Error(UnreachableManagedArrayMsg(umfWhy, 'array field'));
    end;
    if isTarget and (i <> retSym) and SymIsLoopableManagedArray(i) then
    begin
      { Same index-space rule as the FIELD side, read from the symbol table
        instead: a 1-D array is walked in SOURCE space from Syms[].ConstVal
        (AllocArray stores the low bound there), an N-D one in FLAT space from
        0. Measured against fpc 3.2.2 on `array[1..2, 5..7] of TFoo`. }
      if SymArrNDims[i] > 1 then alo := 0 else alo := Syms[i].ConstVal;
      AppendManagedArrayOps(GenMakeIdent(i, tyRecord), SymTR[i].ElemRec,
                            OPK_INITIALIZE, alo, alo + Syms[i].ArrLen - 1, True,
                            headInit, tailInit);
      AppendManagedArrayOps(GenMakeIdent(i, tyRecord), SymTR[i].ElemRec,
                            OPK_FINALIZE, alo, alo + Syms[i].ArrLen - 1, False,
                            headFin, tailFin);
    end;
    if isTarget and (Syms[i].TypeKind = tyRecord) and
       (not Syms[i].IsArray) and (i <> retSym) and
       (SymTR[i].RecId <> REC_NONE) then
    begin
      { INITIALIZE IS POST-ORDER: every managed field, depth-first in
        declaration order, and THEN this record's own operator. FINALIZE is the
        mirror -- own operator first, then the fields. Measured against fpc
        3.2.2 rather than assumed; see AppendManagedFieldOps for the run. }
      AppendManagedFieldOps(GenMakeIdent(i, tyRecord), SymTR[i].RecId, 0,
                            OPK_INITIALIZE, True, headInit, tailInit);
      ip := FindOpOverload(OPK_INITIALIZE, Ord(tyRecord), SymTR[i].RecId);
      if ip >= 0 then
        AppendManagedOpCall(ip, GenMakeIdent(i, tyRecord), headInit, tailInit);
      fp := FindOpOverload(OPK_FINALIZE, Ord(tyRecord), SymTR[i].RecId);
      if fp >= 0 then
        AppendManagedOpCall(fp, GenMakeIdent(i, tyRecord), headFin, tailFin);
      AppendManagedFieldOps(GenMakeIdent(i, tyRecord), SymTR[i].RecId, 0,
                            OPK_FINALIZE, False, headFin, tailFin);
    end;
  end;
  if (headInit = -1) and (headFin = -1) then Exit;
  if headFin >= 0 then
  begin
    tryNode := AllocNode(AN_TRY_FINALLY);
    ASTLeft[tryNode] := bodyNode;
    ASTRight[tryNode] := headFin;
    Result := tryNode;
  end;
  if headInit >= 0 then
  begin
    ASTRight[tailInit] := GenMakeSeq(Result, -1);
    Result := headInit;
  end;
end;

{ A routine's own locals. }
{ Does the local `sym` ESCAPE anywhere under `node`? Its uses must all be
  harmless to the caller owning it: a store TO it, a field of it read or
  written (`r.FTls := h`), and handing it back (`Result := r`, `Exit(r)`).
  Anything else -- an argument, a method call on it (the method may keep Self),
  a store of it somewhere, a cast -- is an escape, and so is running out of
  budget. Conservative on purpose: an escape only keeps today's borrowed
  verdict, whose cost is a leak; it can never free a live object. }
function LocalUseEscapes(node, sym, retSym: Integer; var budget: Integer): Boolean;
var l, r, cp, a, k: Integer;
begin
  Result := False;
  if node < 0 then Exit;
  if budget <= 0 then begin Result := True; Exit; end;
  Dec(budget);
  if ASTKind[node] = AN_IDENT then
  begin
    Result := Integer(ASTIVal[node]) = sym;
    Exit;
  end;
  l := ASTLeft[node];
  r := ASTRight[node];
  if ASTKind[node] = AN_ASSIGN then
  begin
    if (l >= 0) and (ASTKind[l] = AN_IDENT) and (Integer(ASTIVal[l]) = sym) then
    begin
      Result := LocalUseEscapes(r, sym, retSym, budget);   { `r := f(r)` escapes }
      Exit;
    end;
    if (not LocalUseStrictExit) and
       (l >= 0) and (ASTKind[l] = AN_IDENT) and (Integer(ASTIVal[l]) = retSym) and
       (r >= 0) and (ASTKind[r] = AN_IDENT) and (Integer(ASTIVal[r]) = sym) then
      Exit;                                                  { Result := r }
  end;
  if (not LocalUseStrictExit) and
     (ASTKind[node] = AN_EXIT) and (l >= 0) and (ASTKind[l] = AN_IDENT) and
     (Integer(ASTIVal[l]) = sym) then
    Exit;                                                    { Exit(r) }
  { `r = nil`, `r <> other`: comparing the reference hands it nowhere }
  if (ASTKind[node] = AN_BINOP) and
     ((Integer(ASTIVal[node]) = Ord(tkEq)) or (Integer(ASTIVal[node]) = Ord(tkNeq))) and
     (((l >= 0) and (ASTKind[l] = AN_IDENT) and (Integer(ASTIVal[l]) = sym)) or
      ((r >= 0) and (ASTKind[r] = AN_IDENT) and (Integer(ASTIVal[r]) = sym))) then
  begin
    Result := ((l >= 0) and not ((ASTKind[l] = AN_IDENT) and (Integer(ASTIVal[l]) = sym)) and
               LocalUseEscapes(l, sym, retSym, budget)) or
              ((r >= 0) and not ((ASTKind[r] = AN_IDENT) and (Integer(ASTIVal[r]) = sym)) and
               LocalUseEscapes(r, sym, retSym, budget));
    Exit;
  end;
  { A STATIC call handed the local bare in a slot the callee keeps in
    (ProcParamStays) -- `r.append(x)`, whose slot 0 is Self: that argument
    does not carry r out, the others still may. Not a virtual call, where the
    override that runs may not be the one judged. }
  if ASTKind[node] = AN_CALL then
  begin
    cp := NodeCallProcIdx(node);
    if (cp >= 0) and (ProcParamStays[cp] <> 0) then
    begin
      a := l;
      k := 0;
      while (a >= 0) and (ASTKind[a] = AN_ARG) do
      begin
        if (k < 32) and ((ProcParamStays[cp] and (LongWord(1) shl k)) <> 0) and
           (ASTLeft[a] >= 0) and (ASTKind[ASTLeft[a]] = AN_IDENT) and
           (Integer(ASTIVal[ASTLeft[a]]) = sym) then
        else if LocalUseEscapes(ASTLeft[a], sym, retSym, budget) then
        begin
          Result := True;
          Exit;
        end;
        a := ASTRight[a];
        Inc(k);
      end;
      if a >= 0 then Result := LocalUseEscapes(a, sym, retSym, budget);
      Exit;
    end;
  end;
  if (ASTKind[node] = AN_FIELD) and (l >= 0) and (ASTKind[l] = AN_IDENT) and
     (Integer(ASTIVal[l]) = sym) then
  begin
    Result := LocalUseEscapes(ASTChildRight(node), sym, retSym, budget);
    Exit;                                                    { r.F }
  end;
  Result := LocalUseEscapes(ASTChildLeft(node), sym, retSym, budget) or
            LocalUseEscapes(ASTChildRight(node), sym, retSym, budget);
end;

function ResultExprIsFresh(n, bodyNode, retSym: Integer; allowLocal: Boolean): Boolean; forward;

{ Every store to the local `sym` under `node` is fresh; `stores` counts them. }
procedure ScanLocalStores(node, sym, bodyNode, retSym: Integer; var allFresh: Boolean;
  var stores, budget: Integer);
var l: Integer;
begin
  if node < 0 then Exit;
  if budget <= 0 then begin allFresh := False; Exit; end;
  Dec(budget);
  l := ASTLeft[node];
  if (ASTKind[node] = AN_ASSIGN) and (l >= 0) and (ASTKind[l] = AN_IDENT) and
     (Integer(ASTIVal[l]) = sym) then
  begin
    Inc(stores);
    if not ResultExprIsFresh(ASTRight[node], bodyNode, retSym, False) then allFresh := False;
    Exit;
  end;
  ScanLocalStores(ASTChildLeft(node), sym, bodyNode, retSym, allFresh, stores, budget);
  ScanLocalStores(ASTChildRight(node), sym, bodyNode, retSym, allFresh, stores, budget);
end;

{ Does this value hand the caller a reference it OWNS? A construction does --
  `X.Create` lowered to an allocation, and a construction through any other
  constructor (`X.Adopt(fd)`), which is an AN_METACLASS_NEW -- and so does a
  call to a function already classified fresh, and a LOCAL that only ever
  holds a fresh object and never escapes (`r := X.Create; r.F := 1;
  Result := r`), which is how a routine that sets a field up before returning
  it is written. Everything else -- Self, a parameter, a field, an element, a
  cast, a local that escapes or is also stored from a borrowed value -- may be
  borrowed.

  Until 2026-09-27 the last two read as borrowed, so NilPy took a second
  reference to every object such a routine returned and the object was never
  freed: ssl.wrap_socket (lib/rtl/platform/esp/mimic_ssl.pas) does both, and
  leaked one SSLSocket per https request, 37 B/request linear over 300 on the
  S3 under QEMU. Reported to the leak sweep before the fix. }
function ResultExprIsFresh(n, bodyNode, retSym: Integer; allowLocal: Boolean): Boolean;
var p, sym, stores, budget: Integer; allFresh: Boolean;
begin
  Result := False;
  if n < 0 then Exit;
  if IsNilLiteralNode(n) then begin Result := True; Exit; end;
  if (ASTKind[n] = AN_CALL) and (Integer(ASTIVal[n]) = -Ord(tkGetMem)) then
  begin
    Result := True;
    Exit;
  end;
  if ASTKind[n] = AN_METACLASS_NEW then begin Result := True; Exit; end;
  if allowLocal and (ASTKind[n] = AN_IDENT) then
  begin
    sym := Integer(ASTIVal[n]);
    if (sym < 0) or (sym >= SymCount) or (Syms[sym].Kind <> skLocal) or
       (Syms[sym].TypeKind <> tyClass) then Exit;
    allFresh := True;
    stores := 0;
    budget := 200000;
    ScanLocalStores(bodyNode, sym, bodyNode, retSym, allFresh, stores, budget);
    if (not allFresh) or (stores = 0) then Exit;
    budget := 200000;
    Result := not LocalUseEscapes(bodyNode, sym, retSym, budget);
    Exit;
  end;
  p := NodeCallProcIdx(n);
  if p >= 0 then Result := ProcResultFresh[p];
end;

{ Which parameter of procIdx this value is: its index, -2 for a parameter
  with no identifiable slot, -1 for anything that is not a parameter.
  ProcResultArgIdx also takes -3 (NoteResultArg): no parameter, but a field or
  global is returned -- a borrow of storage, not a pass-through of an argument,
  and everything that reads a non--1 verdict as a borrow reads -3 the same. }
function ResultExprParamIdx(procIdx, n: Integer): Integer;
var j, sym, cp, a, k: Integer;
begin
  Result := -1;
  if n < 0 then Exit;
  { THROUGH a call that itself hands back one of ITS arguments:
    `Result := PassThrough(Self)` returns Self as surely as `Result := Self`. }
  cp := NodeCallProcIdx(n);
  if cp >= 0 then
  begin
    if ProcResultArgIdx[cp] = -2 then begin Result := -2; Exit; end;
    if ProcResultArgIdx[cp] = -3 then begin Result := -3; Exit; end;
    if ProcResultArgIdx[cp] < 0 then Exit;
    a := ASTLeft[n];
    k := 0;
    while (a >= 0) and (k < ProcResultArgIdx[cp]) do
    begin
      a := ASTRight[a];
      Inc(k);
    end;
    if a < 0 then begin Result := -2; Exit; end;
    Result := ResultExprParamIdx(procIdx, ASTLeft[a]);
    Exit;
  end;
  if ASTKind[n] <> AN_IDENT then Exit;
  sym := Integer(ASTIVal[n]);
  if (sym < 0) or (sym >= SymCount) or (Syms[sym].Kind <> skParam) then Exit;
  Result := -2;
  for j := 0 to Procs[procIdx].ParamCount - 1 do
    if Procs[procIdx].Params[j].SymIdx = sym then
    begin
      Result := j;
      Exit;
    end;
end;

{ Is this value a LOAD of storage the callee's caller does not own -- a field
  (`Result := other`, `Result := FItems[i]`) or a class-typed global? Then the
  result is a borrow even though no parameter is returned. }
function ResultExprIsStoredLoad(n: Integer): Boolean;
var sym: Integer;
begin
  Result := False;
  if n < 0 then Exit;
  if ASTKind[n] = AN_FIELD then begin Result := True; Exit; end;
  if ASTKind[n] = AN_INDEX then
  begin
    Result := ResultExprIsStoredLoad(ASTLeft[n]);
    Exit;
  end;
  if ASTKind[n] <> AN_IDENT then Exit;
  sym := Integer(ASTIVal[n]);
  Result := (sym >= 0) and (sym < SymCount) and (Syms[sym].Kind = skGlobal) and
            (Syms[sym].TypeKind = tyClass);
end;

procedure NoteResultArg(procIdx, n: Integer; var argIdx: Integer);
var j: Integer;
begin
  if ResultExprIsStoredLoad(n) then j := -3
  else j := ResultExprParamIdx(procIdx, n);
  if j = -1 then Exit;
  if argIdx = -1 then argIdx := j
  else if argIdx <> j then argIdx := -2;
end;

procedure ScanResultStores(procIdx, node, retSym, bodyNode: Integer; var allFresh, allFoA, anyFresh: Boolean;
  var argIdx, budget: Integer);
begin
  if node < 0 then Exit;
  if budget <= 0 then begin allFresh := False; Exit; end;
  Dec(budget);
  if (ASTKind[node] = AN_ASSIGN) and (ASTLeft[node] >= 0) and
     (ASTKind[ASTLeft[node]] = AN_IDENT) and (ASTIVal[ASTLeft[node]] = retSym) then
  begin
    { what the routine itself returns is fresh if its other paths are: pylib's
      `if locked then Result := Self.copy` under --threadsafe }
    if (procIdx >= 0) and (NodeCallProcIdx(ASTRight[node]) = procIdx) then allFoA := False
    else if not ResultExprIsFresh(ASTRight[node], bodyNode, retSym, True) then
    begin
      allFresh := False;
      if ResultExprParamIdx(procIdx, ASTRight[node]) < 0 then allFoA := False;
    end
    else if not IsNilLiteralNode(ASTRight[node]) then anyFresh := True;
    NoteResultArg(procIdx, ASTRight[node], argIdx);
    Exit;
  end;
  if (ASTKind[node] = AN_EXIT) and (ASTLeft[node] >= 0) then
  begin
    if not ResultExprIsFresh(ASTLeft[node], bodyNode, retSym, True) then
    begin
      allFresh := False;
      if ResultExprParamIdx(procIdx, ASTLeft[node]) < 0 then allFoA := False;
    end
    else if not IsNilLiteralNode(ASTLeft[node]) then anyFresh := True;
    NoteResultArg(procIdx, ASTLeft[node], argIdx);
    Exit;
  end;
  ScanResultStores(procIdx, ASTChildLeft(node), retSym, bodyNode, allFresh, allFoA, anyFresh, argIdx, budget);
  ScanResultStores(procIdx, ASTChildRight(node), retSym, bodyNode, allFresh, allFoA, anyFresh, argIdx, budget);
end;

{ OWNED OR BORROWED, read off the body rather than declared. A Pascal callee
  does no return-retain, so its class result is +1 exactly when every value it
  returns was minted for the caller: `Result := TPyList.Create`, a call to a
  fresh function. `Result := Self` (TPyList.add), an element of a container
  field (TComponent.FindComponent, TJSONValue.GetItem -- borrowed is FPC's own
  contract there, so no "always owned" convention could hold) or a local reads
  as borrowed, and so does a body with ONE such path among fresh ones. Every
  unprovable case falls to borrowed, whose cost is today's leak; nothing
  borrowed can come out fresh, so the discard binder never frees a live object.
  Measured over lib/rtl + pylib at the time of writing: 107 methods with a
  class result, verdicts printed by PXXDBG=p.fresh. }
procedure ClassifyProcResultFresh(procIdx, bodyNode: Integer);
var allFresh, allFoA, anyFresh: Boolean; argIdx, budget: Integer;
begin
  ProcResultFresh[procIdx] := False;
  ProcResultArgIdx[procIdx] := -1;
  ProcResultFreshOrArg[procIdx] := False;
  if (not Procs[procIdx].IsFunc) or (Procs[procIdx].RetType <> tyClass) or
     (Procs[procIdx].RetSymIdx < 0) or (bodyNode < 0) then Exit;
  allFresh := True;
  allFoA := True;
  anyFresh := False;
  argIdx := -1;
  budget := 200000;
  ScanResultStores(procIdx, bodyNode, Procs[procIdx].RetSymIdx, bodyNode, allFresh, allFoA, anyFresh, argIdx, budget);
  if budget <= 0 then begin allFresh := False; allFoA := False; argIdx := -2; end;
  ProcResultFresh[procIdx] := allFresh;
  ProcResultArgIdx[procIdx] := argIdx;
  ProcResultFreshOrArg[procIdx] := allFoA and anyFresh and (not allFresh) and (argIdx >= 0);
  if PxxDbgWants('p.fresh', '*') then
  begin
    Write('PXXDBG p.fresh ', Procs[procIdx].Name, ' ', allFresh, ' arg=', argIdx);
    if ProcResultFreshOrArg[procIdx] then Write(' fresh-or-arg');
    WriteLn;
  end;
end;

{ Sets ProcParamStays: each class-typed VALUE parameter (Self included) whose
  body never lets it out in any way LocalUseEscapes sees, returning it
  included. A var/out parameter never qualifies -- the callee can store a new
  object into the caller's local. A routine with a nested routine is refused
  outright, since that body reaches the parameters through the frame and is
  not part of this one.
  A routine that calls itself (pylib's list routines do, with the object's lock
  held, under --threadsafe) is judged on the assumption that the call keeps
  what the routine keeps, again until the answer stands: a parameter that gets
  out some other way takes that assumption from the ones handed to its slot. }
procedure ClassifyParamStays(procIdx, bodyNode: Integer);
var sym, budget, k, j: Integer; bits, assumed: LongWord;
begin
  ProcParamStays[procIdx] := 0;
  if bodyNode < 0 then Exit;
  for k := procIdx + 1 to ProcCount - 1 do
    if ProcLexParent[k] = procIdx then Exit;
  bits := 0;
  for j := 0 to Procs[procIdx].ParamCount - 1 do
    if (j < 32) and (Procs[procIdx].Params[j].TypeKind = tyClass) and (not Procs[procIdx].Params[j].IsRef) then
      bits := bits or (LongWord(1) shl j);
  LocalUseStrictExit := True;
  repeat
    assumed := bits;
    ProcParamStays[procIdx] := assumed;
    bits := 0;
    for j := 0 to Procs[procIdx].ParamCount - 1 do
    begin
      if j >= 32 then Break;
      if (assumed and (LongWord(1) shl j)) = 0 then Continue;
      sym := Procs[procIdx].Params[j].SymIdx;
      if (sym < 0) or (sym >= SymCount) then Continue;
      budget := 200000;
      if (not LocalUseEscapes(bodyNode, sym, -1, budget)) and (budget > 0) then
        bits := bits or (LongWord(1) shl j);
    end;
  until bits = assumed;
  LocalUseStrictExit := False;
  ProcParamStays[procIdx] := bits;
  if PxxDbgWants('p.paramstays', Procs[procIdx].Name) then
    WriteLn('PXXDBG p.paramstays ', Procs[procIdx].Name, ' ', bits);
end;

{ FPC gives a call whose record result is not stored straight into a variable
  (an argument, a discarded call, a field read) a temp owned by the CALLING
  routine: Initialize at that routine's entry, Finalize at its exit, and the
  same temp on every trip of a loop, so the callee's Result starts as the
  previous trip's value. `x := Make` passes x itself. Measured against fpc
  3.2.2: pxx ran neither operator for the temp. A named local of the result's
  type is exactly what the wrap below already handles, so allocate one per
  call site here and let IR lowering use it as the hidden destination.
  bug-a-a-managed-record-function-result-runs-neither-initialize-nor-finalize }
procedure CollectManagedResultTemps(node: Integer; isAssignRhs: Boolean);
var p, r, t, savedRec, i, savedStmt: Integer;
begin
  if node < 0 then Exit;
  { ONE TEMP PER RECORD TYPE, REUSED ACROSS STATEMENTS, as FPC does (measured:
    two `Make` calls in two statements Initialize once and Finalize once). A
    temp is free again once the statement that last used it has been walked
    completely, so two calls in one expression keep two temps, and a value an
    enclosing statement still holds (`with Make do ...`) is not shared with
    the statements inside it. }
  if ASTKind[node] = AN_SEQ then
  begin
    savedStmt := CallRetCurStmt;
    if CallRetStmtCount >= Length(CallRetStmtOpen) then
      SetLength(CallRetStmtOpen, CallRetStmtCount * 2 + 64);
    CallRetCurStmt := CallRetStmtCount;
    CallRetStmtOpen[CallRetCurStmt] := True;
    Inc(CallRetStmtCount);
    CollectManagedResultTemps(ASTLeft[node], False);
    CallRetStmtOpen[CallRetCurStmt] := False;
    CallRetCurStmt := savedStmt;
    CollectManagedResultTemps(ASTRight[node], False);
    Exit;
  end;
  if (ASTKind[node] = AN_CALL) and (not isAssignRhs) and (ASTLiftedVar[node] < 0) then
  begin
    p := Integer(ASTIVal[node]);
    if (p >= 0) and (p < ProcCount) and (Procs[p].RetType = tyRecord) then
    begin
      r := ProcRetRecId[p];
      if RecHasScopeManagementOp(r) or RecContainsManagementOp(r, 0) then
      begin
        t := -1;
        for i := CallRetTmpCount - 1 downto 0 do
          if (CallRetTmpSym[i] >= 0) and (ProcRetRecId[CallRetTmpProc[i]] = r) and
             (CallRetTmpStmt[i] >= 0) and (CallRetTmpStmt[i] <> CallRetCurStmt) and
             (not CallRetStmtOpen[CallRetTmpStmt[i]]) then
          begin
            t := CallRetTmpSym[i];
            { this sym's earlier entries must not offer it again in this statement }
            CallRetTmpStmt[i] := CallRetCurStmt;
            Break;
          end;
        if t < 0 then
        begin
          savedRec := LastTypeRecId;
          LastTypeRecId := r;
          t := AllocVar('', tyRecord);
          LastTypeRecId := savedRec;
          Syms[t].RecName := r;
          SymSyncTypeRef(t);
        end;
        if CallRetTmpCount >= Length(CallRetTmpNode) then
        begin
          SetLength(CallRetTmpNode, CallRetTmpCount * 2 + 16);
          SetLength(CallRetTmpSym, CallRetTmpCount * 2 + 16);
          SetLength(CallRetTmpProc, CallRetTmpCount * 2 + 16);
          SetLength(CallRetTmpStmt, CallRetTmpCount * 2 + 16);
        end;
        CallRetTmpStmt[CallRetTmpCount] := CallRetCurStmt;
        CallRetTmpNode[CallRetTmpCount] := node;
        CallRetTmpSym[CallRetTmpCount] := t;
        CallRetTmpProc[CallRetTmpCount] := p;
        Inc(CallRetTmpCount);
      end;
    end;
  end;
  if (ASTKind[node] = AN_ASSIGN) and (ASTRight[node] >= 0) and
     (ASTKind[ASTRight[node]] = AN_CALL) then
  begin
    { `x := F`: FPC hands x itself to F as Result. pxx returns into a scratch
      and copies, so seed the scratch from x and F starts from x's old value.
      A plain name only (re-reading it has no side effect), and plain-field
      records only, as the callee's copy-in. }
    p := Integer(ASTIVal[ASTRight[node]]);
    if (ASTLeft[node] >= 0) and (ASTKind[ASTLeft[node]] = AN_IDENT) and
       (ASTLiftedVar[ASTRight[node]] < 0) and
       (p >= 0) and (p < ProcCount) and (Procs[p].RetType = tyRecord) and
       (RecHasScopeManagementOp(ProcRetRecId[p]) or
        RecContainsManagementOp(ProcRetRecId[p], 0)) and
       not RecordHasManagedFields(ProcRetRecId[p]) then
    begin
      if CallRetTmpCount >= Length(CallRetTmpNode) then
      begin
        SetLength(CallRetTmpNode, CallRetTmpCount * 2 + 16);
        SetLength(CallRetTmpSym, CallRetTmpCount * 2 + 16);
        SetLength(CallRetTmpProc, CallRetTmpCount * 2 + 16);
        SetLength(CallRetTmpStmt, CallRetTmpCount * 2 + 16);
      end;
      CallRetTmpStmt[CallRetTmpCount] := -1;
      CallRetTmpNode[CallRetTmpCount] := ASTRight[node];
      CallRetTmpSym[CallRetTmpCount] := -2 - ASTLeft[node];
      CallRetTmpProc[CallRetTmpCount] := p;
      Inc(CallRetTmpCount);
    end;
    CollectManagedResultTemps(ASTChildLeft(node), False);
    CollectManagedResultTemps(ASTRight[node], True);
    Exit;
  end;
  CollectManagedResultTemps(ASTChildLeft(node), False);
  CollectManagedResultTemps(ASTChildRight(node), False);
end;

{ The temp CollectManagedResultTemps gave this call node, else -1. Node indices
  are reused once a routine is lowered, so the callee is checked too. A value
  below -1 is not a temp: it is -2 - (the AST of x) for `x := F`. }
function ManagedResultTempOf(node: Integer): Integer;
var i: Integer;
begin
  Result := -1;
  for i := 0 to CallRetTmpCount - 1 do
    if (CallRetTmpNode[i] = node) and (ASTKind[node] = AN_CALL) and
       (Integer(ASTIVal[node]) = CallRetTmpProc[i]) then
    begin
      Result := CallRetTmpSym[i];
      Exit;
    end;
end;

function WrapManagementOps(procIdx, bodyNode: Integer): Integer;
begin
  CallRetTmpCount := 0;
  CallRetStmtCount := 0;
  CallRetCurStmt := -1;
  if procIdx >= 0 then CollectManagedResultTemps(bodyNode, False);
  if procIdx < 0 then Result := bodyNode
  else Result := WrapManagementOpsRange(Procs[procIdx].ScopeBase, SymCount - 1,
                                        Procs[procIdx].RetSymIdx, False, bodyNode);
end;

{ The program's GLOBALS, wrapped around the main body — same lifetime rule one
  scope up. Every skGlobal is in range, not just the program's own: a unit that
  declares a variable of such a record has the same claim on its Initialize, and
  the pass is one walk of the symbol table. }
function WrapMainBodyManagementOps(bodyNode: Integer): Integer;
begin
  CallRetTmpCount := 0;
  CallRetStmtCount := 0;
  CallRetCurStmt := -1;
  CollectManagedResultTemps(bodyNode, False);
  Result := WrapManagementOpsRange(0, SymCount - 1, -1, True, bodyNode);
end;

{ ESP (the IDF profile) has no kernel for the raise stub's hosted
  "Unhandled exception" write, so an uncaught exception used to park the program
  SILENTLY. Wrap the main body in a catch-all whose handler is the builtin
  PXXReportUnhandled: it prints the hosted text, then parks in the same busy
  loop the raise stub always parked in.
  Shared by the Pascal and NilPy drivers, so both frontends print the same line.
  Bare is left alone: it has no console writer that works on silicon (its UART
  byte stores are dropped there) and it is a test vehicle. A program that never
  pulled the exceptions unit has no reporter, and keeps the silent park. }
function WrapEspUnhandledReport(bodyNode: Integer): Integer;
var p, handler: Integer;
begin
  Result := bodyNode;
  if (TargetPlatform <> PLATFORM_ESP) or EspBareBoot or (not ExceptionUsed) then Exit;
  { By UNIT, not FindProc: `exceptions` is usually reached only through
    sysutils or pylib, so its routines are not visible from the program's scope
    and FindProc answers -1 for a unit that IS loaded. }
  p := FindCompiledUnit('exceptions');
  if p < 0 then Exit;
  p := FindProcInUnit('PXXReportUnhandled', p);
  if p < 0 then Exit;
  handler := AllocNode(AN_EXC_HANDLER);
  ASTIVal[handler] := -1;
  ASTSOffset[handler] := -1;
  ASTLeft[handler] := GenMakeSeq(GenMakeCall6(p, tyUnknown, -1, -1, -1, -1, -1, -1), -1);
  Result := AllocNode(AN_TRY_EXCEPT);
  ASTLeft[Result] := bodyNode;
  ASTRight[Result] := handler;
end;

function RoutineIsForwardAhead: Boolean;
{ does `forward` end the header at the cursor }
var i: Integer;
begin
  i := DeclHeaderEnd(TokPos - 1) + 1;
  while (i + 1 < TokCount) and (Tokens[i].Kind in [tkIdent, tkOverload, tkForward]) and (Tokens[i + 1].Kind = tkSemicolon) do
  begin
    if Tokens[i].Kind = tkForward then begin RoutineIsForwardAhead := True; Exit; end;
    i := i + 2;
  end;
  RoutineIsForwardAhead := False;
end;

procedure ParseSubroutine;
var
  pzi      : Integer;  { pFixedLen/pFixedLo entry-zero loop }
  nonGenCi : Integer;  { ordinary class sharing a generic template's name }
  wasDelphiGenHdr : Boolean;  { this `X.M` header was `X<T>.M` in the source; the mode-Delphi rewrite deleted the group. See GenMethImplSOff. }
  hdrArity : Integer;  { how many parameters that deleted group had, -1 if unrecorded. See GenMethImplNArgs. }
  isFunc   : Boolean;
  name     : AnsiString;
  pQualNm  : AnsiString;  { scratch for the qualified-prefix strip on a param type }
  retType  : TTypeKind;
  tk       : TTypeKind;
  pnames    : array[0..MAX_PROC_PARAMS-1] of AnsiString;
  hlpAi     : Integer;   { a helper target's ArrType row, when it has one }
  ptypes    : array[0..MAX_PROC_PARAMS-1] of TTypeKind;
  ptypesRec : array[0..MAX_PROC_PARAMS-1] of Integer;
  ptypesSetEnum : array[0..MAX_PROC_PARAMS-1] of Integer;  { `set of TEnum` param: element enum index, -1 otherwise }
  ptypesAlias : array[0..MAX_PROC_PARAMS-1] of Integer;  { the alias row this parameter was DECLARED THROUGH, -1 otherwise. Staged and persisted to ProcParamAliasIdx for the reason ptypesSetEnum's own twin gives: a caller cannot read it back off the param symbol. }
  { The REST of a set parameter's element identity, staged in the same window and
    for the same reason as ptypesStrCap below. ptypesSetEnum alone was captured
    for the CALLER's benefit (it lands in ProcParamSetEnumId, an argument-check
    column) and nothing ever stamped the parameter's own SYMBOL -- so inside the
    body a set parameter had SymSetEnumId = -1 and SymSetElemTk = 0, which is
    exactly `no element kind recorded`, and `for x in p` refused with
    `set iteration supports set of <enum>, set of Char or an ordinal set
    constructor` for all three element kinds. The metadata was there; the reader
    inside the body reads a DIFFERENT column, and that one was never written.
    bug-p-a-set-parameter-loses-its-element-kind-so-for-in-refuses-it }
  ptypesSetElemTk : array[0..MAX_PROC_PARAMS-1] of Integer;  { set param: element TTypeKind ordinal; 0 = not a set }
  ptypesSetElemLo : array[0..MAX_PROC_PARAMS-1] of Int64;    { …and the element subrange bounds, Hi < Lo = none }
  ptypesSetElemHi : array[0..MAX_PROC_PARAMS-1] of Int64;
  ptypesSub : array[0..MAX_PROC_PARAMS-1] of Integer;  { the alias row of a subrange type, else -1 }
  ptypesBnd : array[0..MAX_PROC_PARAMS-1] of Integer;  { ...of an array parameter, that of its elements }
  ptypesSem : array[0..MAX_PROC_PARAMS-1] of Integer;  { a param's SEMANTIC IDENTITY (the ELEMENT's, for an array param), SEM_NONE otherwise -- an enum type index, or the width of a sized boolean. Was ptypesEnum and held only the first; enum SemIds are numerically unchanged. Staged here and persisted at the three registration sites, for the reason ProcParamRecId's note gives: a caller cannot ask the param symbol }
  ptypesStrElemTk : array[0..MAX_PROC_PARAMS-1] of Integer;  { managed-string param: the ELEMENT width, Ord(tyChar) or Ord(tyWideChar); 0 = not a managed string. Staged here and persisted to ProcParamStrElemTk, for the reason ptypesSetEnum's twin gives: a caller cannot read it back off the param symbol. }
  { a pointer parameter's pointee: its ArrType row or -1, its string capacity.
    AllocParam runs behind the whole list, when LastType* is the last one's.
    bug-p-a-pointer-to-an-array-parameter-takes-the-last-parameters-shape }
  ptypesPtrArr, ptypesPtrStr, ptypesPtrLink : array[0..MAX_PROC_PARAMS-1] of Integer;
  retPtrArrAi, retPtrStrCap, retPtrLink, retTypeRec : Integer;
  ptypesStrCap : array[0..MAX_PROC_PARAMS-1] of Integer;  { frozen-string param: the declared capacity N of a `string[N]`, or of an open array's ELEMENT; 0 = not a frozen string. The FOURTH member of the return-channel family above, and the one that was missing: AllocParam read LastTypeStrCap itself, in the ALLOCATION loop, which runs after every parameter's type has been parsed -- so a `string[N]` param got whatever capacity the LAST parameter's type left behind. bug-p-a-string-n-element-loses-its-capacity-in-three-container-shapes }
  ptypesFileRecSize : array[0..MAX_PROC_PARAMS-1] of Integer;  { `file of T` param: T's width in bytes; 0 = not a file. Staged here for EXACTLY the reason ptypesStrCap above is: the allocation loop runs after every parameter's type has been parsed, so LastTypeFileRecSize describes the LAST one. feature-pascal-typed-and-untyped-files }
  ptypesFileElemTk : array[0..MAX_PROC_PARAMS-1] of Integer;   { …and T's kind, same window, same reason }
  ptypesPtrElemTk : array[0..MAX_PROC_PARAMS-1] of TTypeKind;
  ptypesPtrElemRec : array[0..MAX_PROC_PARAMS-1] of Integer;
  { The rest of a pointer PARAMETER's identity. Without these three a `^PChar`
    parameter arrived at the callee as depth 1 -- indistinguishable from a plain
    PChar -- so `p^` inside the body yielded the raw address instead of the
    string, while the identical GLOBAL printed fine. cparser's parameter table
    has carried the triple (pdepths/pbasetk/pbaserec) all along; Pascal's had
    the pointee alone. feature-a-typeref-migrate-consumers }
  ptypesPtrDepth : array[0..MAX_PROC_PARAMS-1] of Integer;
  ptypesPtrBaseTk : array[0..MAX_PROC_PARAMS-1] of Integer;
  ptypesPtrBaseRec : array[0..MAX_PROC_PARAMS-1] of Integer;
  ptypesProcSig : array[0..MAX_PROC_PARAMS-1] of Integer;  { proc-typed param: signature index, -1 otherwise }
  parr      : array[0..MAX_PROC_PARAMS-1] of Boolean;
  pbyref    : array[0..MAX_PROC_PARAMS-1] of Boolean;
  pconst    : array[0..MAX_PROC_PARAMS-1] of Boolean;  { param declared `const` (read-only by-ref) — lets a temporary bind to it }
  pout      : array[0..MAX_PROC_PARAMS-1] of Boolean;  { param declared `out` rather than `var`. The two are the same by-REFERENCE mechanism and pxx modelled them as one token arm for years, which is correct for every ordinal — FPC treats an `out Integer` exactly like a `var Integer`, measured. It is wrong for a MANAGED type: FPC finalizes an `out AnsiString`/dynarray/interface/Variant/managed-record on entry, so a callee that assigns on only some paths hands back the empty value rather than the caller's previous one. bug-a-an-out-parameter-of-a-managed-type-is-not-cleared }
  puntyped  : array[0..MAX_PROC_PARAMS-1] of Boolean;  { param declared untyped (var/const/out, no type) — matches any arg type, address passed }
  pdefault  : array[0..MAX_PROC_PARAMS-1] of Boolean;  { param has a default value (`b: Integer = 10`) }
  pdefaultval : array[0..MAX_PROC_PARAMS-1] of Int64;  { the constant-folded default ordinal }
  pdefaultisstr : array[0..MAX_PROC_PARAMS-1] of Boolean;  { ...or a string literal (`s: string = ''`) }
  pdefaultisfloat : array[0..MAX_PROC_PARAMS-1] of Boolean;  { ...or a FLOAT literal (`d: Double = 2.5`): pdefaultval holds its IEEE 754 bits }
  pdefaultisset : array[0..MAX_PROC_PARAMS-1] of Boolean;  { ...or a SET (`o: TOpts = []`): pdefaultval holds the baked mask's Data[] offset }
  pdefaultsoff : array[0..MAX_PROC_PARAMS-1] of Integer;
  pdefaultslen : array[0..MAX_PROC_PARAMS-1] of Integer;
  hasDefault : Boolean; defaultVal : Int64;
  defaultIsStr, defaultIsFloat : Boolean;
  defaultIsSet : Boolean; defaultSOff, defaultSLen : Integer;
  pNDims    : array[0..MAX_PROC_PARAMS-1] of Integer;
  pDynDepth : array[0..MAX_PROC_PARAMS-1] of Integer;  { named dynamic-array param: dyn nesting depth (>0), 0 = not a dyn-array param }
  pFixedLen : array[0..MAX_PROC_PARAMS-1] of Integer;
  pElemRowLen : array[0..MAX_PROC_PARAMS-1] of Integer; { open-array param `array of T`, T a named FIXED array: elements per row (0 = scalar element) }
  pElemRowLo  : array[0..MAX_PROC_PARAMS-1] of Integer; { the row's low bound }
  pArrAi      : array[0..MAX_PROC_PARAMS-1] of Integer; { the named array type + 1, else 0 }
  pElemRowAi  : array[0..MAX_PROC_PARAMS-1] of Integer; { a multi-dimensional row's array type + 1, else 0 }
  pElemDynDepth : array[0..MAX_PROC_PARAMS-1] of Integer; { open-array param `array of T`, T a named DYNAMIC array: the element's dyn depth (0 = element not dynamic) }
  pFixedLo : array[0..MAX_PROC_PARAMS-1] of Integer; { named fixed-array param's LOW BOUND — dropped before, so a[1] on a var 1..3 param indexed off by lo (silent neighbour write; found by the {$R+} arc) }  { named FIXED 1-D array param: its real element count (0 = unknown/open — keep AllocParam's placeholder) }
  pDimLo    : array[0..MAX_PROC_PARAMS * MAX_ARR_DIMS - 1] of Integer;
  pDimSpan  : array[0..MAX_PROC_PARAMS * MAX_ARR_DIMS - 1] of Integer;
  paramNDims, paramDynDepth, paramAi, pdi, paramFixedLen, paramFixedLo: Integer;
  paramElemRowLen, paramElemRowLo, paramElemRowAi, paramElemDynDepth: Integer;
  psLo, psSpan: array[0..MAX_ARR_DIMS-1] of Integer;
  nparams  : Integer;
  procIdx, helperPi, i, sz, retRecId, savedLastTypeRecId: Integer;
  retProcSig: Integer;
  zeroBytes : Integer;
  zfLoop, zfDone : Integer;
  retIsDynArr : Boolean; retElemTk : TTypeKind; retElemRec : Integer;
  retSetEnumId, retSetElemTk : Integer;   { `set of T` RESULT -- the sixth carrier; see defs.inc ProcRetSetEnumId }
  retFixedArrBytes : Integer;   { a FIXED-array result's byte size; 0 = not one }
  retArrAi : Integer;           { its ArrType index, so the Result slot can be shaped like the type; -1 = not one }
  retPtrElemTk, retPtrElemRec, retPtrAlias : Integer;
  retPtrStrElemTk : Integer;   { ...and that pointee's element width when it is a managed string }
  retStrElemTk : Integer;   { managed-string result: element width ord, 0 = not one }
  retStrCap    : Integer;   { frozen-string result: declared capacity N, 0 = none }
  retSem : Integer;   { enum-typed result: its enum index, else -1 }
  retSubAi : Integer; { subrange result: its alias row, else -1 }
  retPtrDepth, retPtrBaseTk, retPtrBaseRec : Integer;
  retDynDepth : Integer;   { `array of` levels of a dyn-array result }
  savedSC, savedFS, savedCurProc : Integer;
  savedGLC, savedGFC, savedGLB, j, savedVisVarSeq: Integer;
  cleanupJnePatch: Integer;
  savedCleanupFrameWanted, savedCleanupFrameLateArmed: Boolean;
  savedCleanupFrameLatePatch: Integer;
  patchPos : Integer;
  depth    : Integer;
  doneArgs, doneParam, isArr, isByRef, isConst, isOut, declOverload, declFlexColumn, isClassKeyword, isStaticMethod, declInline: Boolean;
  implNoSelf: Boolean;   { the `static` directive, read off the declaration }
  isClassCtorImpl, isClassDtorImpl: Boolean;   { `class constructor`/`class destructor` IMPLEMENTATION header -- see where they are set }
  isUntyped : Boolean;
  needsProcCleanupFrame, savedProcCleanupFrameActive, noImplicitFrame: Boolean;
  isAsmFunc: Boolean;
  preScanBody: Boolean;
  isGenerator, isStackless, isAsync: Boolean;
  isIram, isInterrupt: Boolean;
  sawIram, sawCdecl, sawRegister, sawStackful, sawReintroduce: Boolean;
  cdeclTok: Integer;   { the token of that cdecl }
  sawStdcall: Boolean;
  sawVarargs: Boolean;
  sawWeakExternal: Boolean;
  extOff, extLen: Integer;
  savedGenIsGen, savedGenSeen, savedGenStackless, savedProcIsAsync: Boolean;
  savedGenSelf, savedGenTry, savedGenStateCtr, savedGenSlotNext: Integer;
  genBodyAST, genStepAST, declElemTk: Integer;
  genSelfIdx, gpi: Integer;
  asmNode: Integer;
  startIdx, idx: Integer;
  tokKindOrd: Integer;
  methOwnerCi, methOwnerRec, methSNOff, methSNLen, mmi, slot, otherCi: Integer;
  savedBodyUnitIdx, tmplDeclUnit, savedSpecHost: Integer;   { a specialization's method body parses as its DECLARING unit — see below }
  gfUnit: Integer;      { the same, for a specialized generic ROUTINE's body }
  gfFound: Boolean;
  savedMIO: Integer;   { MethImplOwnerCi across this decl -- see defs.inc }
  inlineBodyNode: Integer;   { retained body root for inline expansion }
  ocSeq, ocAsg, ocLhs, ocLit: Integer;   { object ctor: Result := True on entry }
  pw, pnWords, wlo, whi: Integer;   { ARM32 word-based param spill (int64 = 2 words) }
  xtVReg, xtVReg2, xtInBias: Integer;  { xtensa: incoming param word -> register,
                                         and the frame bias of the stack args }
  methName: AnsiString;
  extLib: AnsiString;
  extSym: AnsiString;
  capAt: Integer;   { first staging row of a frame capture; MAX_PROC_PARAMS = none }
  hdrNameOff: Integer;   { where the header's name token has its text }
  liftUnitWas, liftHostWas: Integer;
  liftIdx, lcb: Integer;   { lambda-lift descriptor index / captured-param base }
  hdrStartSOff: Integer;   { require-forward: this header's source position }
begin
  { pFixedLen/pFixedLo are only written on the named-array param branch; the
    other branches leave stack garbage in the untouched slots, and the
    finalize loop reads them for EVERY param — a stale non-zero broke an
    open-array-of-record method param's low bound
    (test_record_method_open_array_b334). Zero them up front. }
  for pzi := 0 to MAX_PROC_PARAMS - 1 do
  begin
    pFixedLen[pzi] := 0;
    pFixedLo[pzi] := 0;
    pElemRowLen[pzi] := 0;
    pElemRowLo[pzi] := 0; pElemRowAi[pzi] := 0; pArrAi[pzi] := 0;
    pElemDynDepth[pzi] := 0;
  end;
  { require-forward: the header's SOffset (stable under pass-2 token edits,
    like CurBodyHdrTok) becomes the routine's visibility boundary when the
    strict flag gates lookups. Captured at entry, at the procedure/function
    keyword itself. }
  if (TokPos - 1 >= 0) and (TokPos - 1 < TokCount) then
    hdrStartSOff := Tokens[TokPos - 1].SOffset
  else
    hdrStartSOff := 0;
  { `{$PYSTAR}` on the line above this header. Matched on the TOKEN INDEX the
    directive recorded, which is exactly TokPos - 1 here — the same "captured at
    entry, at the procedure/function keyword itself" convention hdrStartSOff
    uses, and the reason the marker needs no proximity or line heuristic.
    Consumed by the RegisterProc this header is about to perform. }
  PasHdrPyStar := False;
  for pzi := 0 to PasPyStarCount - 1 do
    if PasPyStarTok[pzi] = TokPos - 1 then
    begin
      PasHdrPyStar := True;
      PasPyStarUsed[pzi] := True;
      Break;
    end;
  isClassKeyword := False;
  isAsmFunc := False;
  isGenerator := False;
  isStackless := False;
  isAsync := False;
  isIram := False;
  isInterrupt := False;
  GenericMethodBuffered := False;
  if CurTok.Kind = tkClass then
  begin
    isClassKeyword := True;
    Next;
  end;
  { `class constructor TC.Init` / `class destructor TC.Done`. The keyword after
    `class` is an IDENT here, not a token, and the Next below consumes it
    whatever it is -- so this is the only point at which the two spellings are
    still distinguishable, and without capturing it the body compiles into code
    nothing reaches. What makes it RUN is the registration at the end of this
    routine.
    bug-p-a-class-constructor-is-accepted-and-never-runs }
  isClassCtorImpl := isClassKeyword and (CurTok.Kind = tkIdent) and
                     CaseEqual(CurTok.SVal, 'constructor');
  isClassDtorImpl := isClassKeyword and (CurTok.Kind = tkIdent) and
                     CaseEqual(CurTok.SVal, 'destructor');
  isFunc := CurTok.Kind = tkFunction;
  Next;
  { Read/Write/Readln/Writeln lex as dedicated intrinsic tokens (paslexer.inc),
    so a plain tkIdent test refused `function Write(const Args: array of const)`
    at the DECLARATION -- `expected name`, before the name ever reached the
    symbol table. FPC accepts all four; they are intrinsics resolved by context
    at the CALL site, not reserved words, which is the premise
    pasparser_name.inc is already written around and the reason member- and
    method-name position have admitted them for a long time.

    THE DECLARATION AND THE CALL MOVE TOGETHER. Widening this test alone would
    give a routine that is declared and then silently never called, which is
    worse than today's refusal -- so the shadow test in pasparser_call.inc
    (IntrinsicNamesGlobalRoutineHere) and its two dispatch sites land in the
    same commit. Nothing existing changes behaviour: no unit can DECLARE such a
    routine today, so the predicate is False everywhere until someone writes one.
    bug-p-read-write-exit-and-halt-cannot-be-declared-as-user-routines }
  { `function Byte(a: ...)`: from here on the name is the routine }
  if IsRedeclarableTypeKeywordKind(CurTok.Kind) and (Tokens[TokPos].Kind <> tkDot) then
  begin
    DemoteTypeKeywordToIdent(TokPos - 1, CurTok.SVal);
    CurTok.Kind := tkIdent;
  end;
  if not IsMemberNameTok then Error('expected name');
  { CurTok.SVal, unchanged: paslexer.inc sets it for every WORD token, keywords
    included (`CurTok.SVal := s` right after `Keyword(s)`), so the four
    intrinsic kinds carry their text here. The "keyword tokens carry no SVal"
    note on the property-name sites is about the RAW Tokens[] array, which
    stores SOffset/SLen and no string at all -- a different structure, not a
    different rule for the same one. }
  hdrNameOff := Tokens[TokPos - 1].SOffset;
  name := CurTok.SVal; Next;

  { Check for ClassName.MethodName pattern }
  savedMIO := MethImplOwnerCi;
  { a routine lifted out of a method still names the types of its class
    bug-p-a-nested-routine-of-a-method-binds-another-classs-nested-type }
  if (LiftedScopeProc >= 0) and (MethImplOwnerCi < 0) then MethImplOwnerCi := LiftedScopeCi;
  methOwnerCi := -1;
  methOwnerRec := REC_NONE;
  methSNOff := 0; methSNLen := 0;
  if CurTok.Kind = tkDot then
  begin
    { ARITY FIRST, then the last same-named template. Two templates of one name
      differing only in parameter count are legal and rtl-generics leans on it:
      `TGStringComparer<T, THashFactory>` beside `TGStringComparer<T>`. Taking the
      last name match handed the two-parameter template's method bodies to the
      one-parameter one, which streamed them under a substitution binding only
      `T`. The header's arity is knowable here only because
      DelphiRewriteGenericUses records it when it deletes the `<...>` group; an
      unrecorded arity is objfpc and keeps the old last-match rule exactly.
      bug-p-a-generic-method-implementation-is-attributed-by-name-not-arity }
    hdrArity := -1;
    if TokPos >= 2 then
      for i := 0 to GenMethImplCount - 1 do
        if GenMethImplSOff[i] = Tokens[TokPos - 2].SOffset then
          hdrArity := GenMethImplNArgs[i];
    depth := -1;
    for i := 0 to TemplateCount - 1 do
      if CaseEqual(Templates[i].Name, name) then
        if (hdrArity < 0) or (TemplateNParams[i] = hdrArity) then
          depth := i;
    { A generic template and an ORDINARY class may share a name -- FPC's
      TDictionary alongside TDictionary<K,V>, and rtl-generics' THashService.
      The bare `X.M` header served by this branch is ALSO how the non-generic
      class's own method impl is written, so with both declared the header is
      ambiguous and matching on the name alone silently gave it to the template:
      the real class's body was buffered as generic-method tokens, never
      compiled, and surfaced far away as `unresolved forward: X.M`.

      Resolve it by asking which class actually DECLARES this method, rather
      than by the spelling -- the two are indistinguishable here by construction.
      In objfpc that is the whole story: the source spells both headers `X.M`
      and they really are indistinguishable.

      In mode Delphi it is NOT, and this comment used to claim otherwise -- "a
      `X<T>.M` header never reaches this branch (CurTok would be '<', not '.')".
      DelphiRewriteGenericUses deletes the `<T>` group before the parser gets
      here, so such a header arrives spelled `X.M` and lands squarely in this
      branch, where the FindUMeth test above then gives the template's body to
      the ordinary class. The wasDelphiGenHdr test below restores what the
      rewrite dropped; when no ordinary class of the name exists, FindUClass
      fails and the behaviour is exactly as before. }
    if depth >= 0 then
    begin
      { ...unless the header DID say `<T>` and the mode-Delphi rewrite deleted it
        (GenMethImplSOff, defs.inc). Then the source was never ambiguous and the
        template is the answer by construction -- asking which class declares the
        method would hand the template's body to the ordinary class, whose scope
        lacks the template's class vars, and every one of them would be reported
        undefined. The class-name token is Tokens[TokPos-2]: `Next` leaves CurTok
        holding Tokens[TokPos-1], which is the dot.
        bug-p-a-generic-methods-out-of-line-header-binds-to-a-same-named-non-generic-class }
      wasDelphiGenHdr := False;
      if TokPos >= 2 then
        for i := 0 to GenMethImplCount - 1 do
          if GenMethImplSOff[i] = Tokens[TokPos - 2].SOffset then
            wasDelphiGenHdr := True;
      if not wasDelphiGenHdr then
      begin
        { of this unit only: a used unit's class has its bodies there
          bug-p-a-generic-class-named-as-a-used-units-class-is-refused }
        nonGenCi := FindUClassInUnit(name, CurrentUnitIdx);
        if (nonGenCi >= 0) and (FindUMeth(nonGenCi, GetTokenStr(TokPos)) >= 0) then
          depth := -1;
      end;
    end;
    if depth >= 0 then
    begin
      { Start the captured range at the 'procedure'/'function' keyword (one
        token before the template name) so the specialized stream is a complete
        standalone subroutine the top-level loop can parse. A `class` method
        impl starts one token earlier so the prefix survives into the stream. }
      if isClassKeyword then
        BufferGenericMethod(depth, TokPos - 4)
      else
        BufferGenericMethod(depth, TokPos - 3);
      GenericMethodBuffered := True;
      Exit;
    end;
      { A `ClassName.MethodName` impl header always implements a class declared
        in THIS unit -- Pascal has no syntax for implementing another unit's
        method from outside it. So the lookup must prefer a same-unit class,
        which used to be defeated by the `Exception` shared-name exemption
        (bug-pascal-uses-order-breaks-pylib-exception): pylib and sysutils both
        declared `Exception`, and FindUClass's flat first-match (needed so
        `except Exception:` kept working regardless of
        uses order) was also catching this header, so whichever unit registered
        second had its OWN constructor bodies bound to the OTHER unit's class
        -- e.g. pylib's `Exception.Create` resolving fields against sysutils'
        `Exception` and reporting them undefined. FindUClassInUnit sidesteps
        the shared-name bypass entirely; only fall back to the flat search for
        the (non-existent in practice, but harmless) case of no local match. }
      methOwnerCi := FindUClassInUnit(name, CurrentUnitIdx);
      if methOwnerCi < 0 then methOwnerCi := FindUClass(name);
      if methOwnerCi >= 0 then
      begin
        methOwnerRec := REC_UCLASS_BASE + methOwnerCi;
        Next; { consume dot }
        if not IsMethodNameTok then Error('expected method name');
        methName := GetTokenStr(TokPos - 1);   { keyword-token names carry no SVal }
        methSNOff := Tokens[TokPos-1].SOffset;
        methSNLen := Tokens[TokPos-1].SLen;
        Next; { consume method name }
        { `function touter.tinner.Tag: string;` — every qualifier before the last
          names a nested TYPE, i.e. a SCOPE, not a member, so descend through it
          and keep reading. This parser took exactly one qualifier and stopped,
          which made the out-of-line implementation of a nested class's method a
          parse error even though declaring it inline, naming the type and
          constructing it all worked. Loops, because nesting does; mirrors the
          `TOuter.TInner.Create` walk on the expression path.
          bug-p-a-nested-class-method-implementation-takes-only-one-qualifier }
        while (CurTok.Kind = tkDot) and (FindNestedClassLikeCi(methOwnerCi, methName) >= 0) do
        begin
          methOwnerCi := FindNestedClassLikeCi(methOwnerCi, methName);
          methOwnerRec := REC_UCLASS_BASE + methOwnerCi;
          { The proc name is the ROW's registered name, not the source path we
            just walked. AddClassLikeType registers a nested type bare or
            qualified depending on whether the bare name was already taken, and
            the DECLARATION inside the class body names its methods after the
            row -- so composing `TOuter.TInner.GetIt` here from the tokens
            disagreed with the declared `TInner.GetIt` exactly when the row came
            out bare, and the two halves became two procs: one with a body and
            no callers, one with callers and no body. That is the whole of
            bug-p-a-nested-class-method-called-from-inside-its-generic-outer-is-unresolved
            -- a generic's nested type is re-materialised per specialization and
            registers bare against the template's own row, so it hit every time.
            Reading the row makes the two spellings agree by construction
            instead of by coincidence. }
          name := GetTokenStrFromRaw(UClsNOff[methOwnerCi], UClsNLen[methOwnerCi]);
          Next; { consume dot }
          if not IsMethodNameTok then Error('expected method name');
          methName := GetTokenStr(TokPos - 1);
          methSNOff := Tokens[TokPos-1].SOffset;
          methSNLen := Tokens[TokPos-1].SLen;
          Next; { consume method name }
        end;
        AppendChar(name, '.');
        i := 1;
        while i <= Length(methName) do begin AppendChar(name, methName[i]); Inc(i); end;
        { From here the header's own types (params, return) and then the body
          are the owner's scope: `function TOuter.Make: TInner` names the
          NESTED TInner, not whatever else in the unit got the bare name first. }
        MethImplOwnerCi := methOwnerCi;
      end;
  end;

  if DelphiMode then
  begin
    if (methOwnerCi < 0) and (InInterface or RoutineIsForwardAhead) then
    begin
      if not Pass2Active then NoteDeclHeader(name);
    end
    else FillDeclHeader(name);
  end;
  nparams := 0; retType := tyInteger; retRecId := REC_NONE; retProcSig := -1;
  { A local array is stack garbage until written, and the Self/capture insertion
    paths below fill some slots without going through the typed-param branch. }
  for i := 0 to MAX_PROC_PARAMS - 1 do ptypesSetEnum[i] := -1;
  for i := 0 to MAX_PROC_PARAMS - 1 do ptypesAlias[i] := -1;
  for i := 0 to MAX_PROC_PARAMS - 1 do ptypesSetElemTk[i] := 0;
  for i := 0 to MAX_PROC_PARAMS - 1 do begin ptypesSetElemLo[i] := 0; ptypesSetElemHi[i] := -1; end;
  for i := 0 to MAX_PROC_PARAMS - 1 do ptypesSem[i] := -1;
  for i := 0 to MAX_PROC_PARAMS - 1 do begin ptypesSub[i] := -1; ptypesBnd[i] := -1; end;
  for i := 0 to MAX_PROC_PARAMS - 1 do ptypesStrElemTk[i] := 0;
  retIsDynArr := False; retElemTk := tyUnknown; retElemRec := REC_NONE;
  retSetEnumId := -1; retSetElemTk := 0;
  retDynDepth := 0;
  retFixedArrBytes := 0; retArrAi := -1;
  retPtrElemTk := Ord(tyUnknown); retPtrElemRec := REC_NONE; retPtrAlias := -1;
  retPtrStrElemTk := 0;
  retStrElemTk := 0;
  retStrCap := 0;
  retSem := -1;
  retSubAi := -1;
  retPtrDepth := 0; retPtrBaseTk := Ord(tyUnknown); retPtrBaseRec := REC_NONE;

  { Lambda-lift: a nested routine lifted to top level (matched by its mangled
    name) gains its captured enclosing state as LEADING params here, with type
    metadata snapshotted at the capture site — no synthetic type tokens needed.
    Runs for both the forward decl and the real definition (both pass through
    here with the same mangled name), so their signatures match.

    LEADING, and it used to be trailing. A trailing capture occupies the slots
    an omitted DEFAULT parameter needs, and a nested routine may have both:

      procedure SetMode(const M: TModeSwitch; ...; UseOtherwise: Boolean = True);
      SetMode(msFpc, FPCModeSwitches, false, bsFPCMode);   { 4 of 6 written }

    became `SetMode(..., bsFPCMode, Self, Param)` -- six actuals against
    (own0..own5, Self, Param), so Self landed on `RemoveBoolSwitches` and the
    call was refused. Filling the defaults at the call site would mean copying
    each default's token run out of the header; putting the captures FIRST
    costs nothing, because the parameter loop below indexes off nparams and
    ordinary default filling then works on the tail where it already belongs.
    The actual lists spliced by ParseNestedRoutine go in at the head to match.
    bug-p-a-nested-routine-with-default-parameters-loses-them-to-its-captures }
  liftIdx := FindLiftDescAt(name, hdrNameOff);
  if liftIdx >= 0 then
  begin
    { a routine nested in a generic one of another unit belongs to that unit
      bug-p-a-nested-routine-of-a-generic-method-is-undefined-when-a-unit-specializes-it }
    liftUnitWas := CurrentUnitIdx;
    liftHostWas := SpecBodyHostUnitIdx;
    CurrentUnitIdx := LiftUnit[liftIdx];
    SpecBodyHostUnitIdx := LiftHost[liftIdx];
  end;
  capAt := MAX_PROC_PARAMS;
  if liftIdx >= 0 then
  begin
    { a routine whose address is taken gets the captures through the frame: they
      are staged at the end of the rows, as symbols but not parameters }
    if LiftEsc[liftIdx] then
    begin
      capAt := MAX_PROC_PARAMS - LiftCapCount[liftIdx] - Ord(LiftNeedSelf[liftIdx]);
      if capAt < 2 then Error('nested routine: too many captured variables');
      nparams := capAt;
    end;
    if LiftNeedSelf[liftIdx] then
    begin
      { MAX_PROC_PARAMS, not a smaller round number: the staging arrays and
        TProc.Params are both 32 wide, so 32 is the real bound and the literal
        16 refused half the space that exists.

        The message NAMES THE NUMBER, which is the other half of that bug. For
        as long as the bound was 16 the text read "too many params after
        capture" -- a limit asserted without a value, which the reader can only
        accept. Anyone who hit it counted their captures, got a number under
        what they would have guessed, and reshaped the routine instead of
        disbelieving the compiler; the code they wrote instead cannot be found
        from this side. Printing the cap and the count makes the claim
        CHECKABLE: a reader whose routine captures 17 things and is told the
        max is 32 has a contradiction in front of them, and a wrong bound
        becomes a bug report instead of a workaround. }
      if nparams >= MAX_PROC_PARAMS then
        Error('nested routine: too many params after capture (' +
              AIntToStr(nparams + 1) + ', max ' + AIntToStr(MAX_PROC_PARAMS) + ')');
      pnames[nparams] := '__nestself';
      ptypes[nparams] := tyClass;
      ptypesRec[nparams] := REC_UCLASS_BASE + LiftSelfCi[liftIdx];
      ptypesPtrElemTk[nparams] := tyUnknown; ptypesPtrElemRec[nparams] := REC_NONE;
      ptypesPtrDepth[nparams] := 0;
      ptypesPtrBaseTk[nparams] := Ord(tyUnknown);
      ptypesPtrBaseRec[nparams] := REC_NONE;
      ptypesProcSig[nparams] := -1;
      parr[nparams] := False; pbyref[nparams] := False; pconst[nparams] := False;
      ptypesPtrArr[nparams] := -1; ptypesPtrStr[nparams] := 0; ptypesPtrLink[nparams] := -1;
      ptypesStrCap[nparams] := 0;   { synthesized param: no declared capacity }
      pout[nparams] := False;
      pNDims[nparams] := 0; pDynDepth[nparams] := 0;
      pElemRowLen[nparams] := 0; pElemRowLo[nparams] := 0; pElemRowAi[nparams] := 0; pArrAi[nparams] := 0;
      pElemDynDepth[nparams] := 0;
      Inc(nparams);
    end;
    lcb := LiftCapStart[liftIdx];
    for i := 0 to LiftCapCount[liftIdx] - 1 do
    begin
      { names the number, for the reason at the sibling site above }
      if nparams >= MAX_PROC_PARAMS then
        Error('nested routine: too many params after capture (' +
              AIntToStr(nparams + 1) + ', max ' + AIntToStr(MAX_PROC_PARAMS) + ')');
      pnames[nparams] := LiftCapName[lcb + i];
      ptypes[nparams] := LiftCapTk[lcb + i];
      ptypesRec[nparams] := LiftCapRec[lcb + i];
      ptypesPtrElemTk[nparams] := LiftCapPtrTk[lcb + i];
      ptypesPtrElemRec[nparams] := LiftCapPtrRec[lcb + i];
      ptypesPtrDepth[nparams] := LiftCapPtrDepth[lcb + i];
      ptypesPtrBaseTk[nparams] := LiftCapPtrBaseTk[lcb + i];
      ptypesPtrBaseRec[nparams] := LiftCapPtrBaseRec[lcb + i];
      ptypesProcSig[nparams] := LiftCapProcSig[lcb + i];
      parr[nparams] := LiftCapArr[lcb + i];
      { bug-p-a-captured-subrange-variable-is-not-range-checked }
      ptypesBnd[nparams] := -2 - (lcb + i);
      ptypesPtrArr[nparams] := LiftCapPtrArr[lcb + i]; ptypesPtrStr[nparams] := 0; ptypesPtrLink[nparams] := LiftCapPtrLink[lcb + i];
      ptypesStrCap[nparams] := 0;   { a lifted capture carries no declared capacity }
      pbyref[nparams] := True;            { captured by reference }
      pconst[nparams] := False;
      pout[nparams] := False;
      pNDims[nparams] := LiftCapNDims[lcb + i];
      for pdi := 0 to pNDims[nparams] - 1 do
      begin
        pDimLo[nparams * MAX_ARR_DIMS + pdi] := LiftCapDimLo[(lcb + i) * MAX_ARR_DIMS + pdi];
        pDimSpan[nparams * MAX_ARR_DIMS + pdi] := LiftCapDimSpan[(lcb + i) * MAX_ARR_DIMS + pdi];
      end;
      pDynDepth[nparams] := LiftCapDyn[lcb + i];
      { A captured FIXED array becomes exactly the named-fixed-array `var` param
        the arm below already handles: without the extent it would keep
        AllocParam's open-array placeholder (ArrLen := 1000) and size a
        whole-array copy at 1000 elements, and without the low bound IR_INDEX
        would subtract 0 and put `g[1]` of an `array[1..3]` one slot high.
        ALWAYS written -- these staging rows are reused across routines, so 0
        has to clear a previous capture's shape. }
      pFixedLen[nparams] := LiftCapFixedLen[lcb + i];
      pFixedLo[nparams] := LiftCapFixedLo[lcb + i];
      pElemRowLen[nparams] := 0;
      pElemRowLo[nparams] := 0; pElemRowAi[nparams] := 0; pArrAi[nparams] := 0;
      pElemDynDepth[nparams] := 0;
      Inc(nparams);
    end;
    if LiftEsc[liftIdx] then
    begin
      pnames[0] := '__up';
      ptypes[0] := tyPointer;
      ptypesRec[0] := REC_NONE;
      ptypesPtrElemTk[0] := tyPointer; ptypesPtrElemRec[0] := REC_NONE;
      ptypesPtrDepth[0] := 2;
      ptypesPtrBaseTk[0] := Ord(tyUnknown); ptypesPtrBaseRec[0] := REC_NONE;
      ptypesProcSig[0] := -1;
      ptypesPtrArr[0] := -1; ptypesPtrStr[0] := 0; ptypesPtrLink[0] := -1;
      ptypesStrCap[0] := 0;
      parr[0] := False; pbyref[0] := False; pconst[0] := False; pout[0] := False;
      pNDims[0] := 0; pDynDepth[0] := 0; pFixedLen[0] := 0; pFixedLo[0] := 0;
      pElemRowLen[0] := 0; pElemRowLo[0] := 0; pElemRowAi[0] := 0; pArrAi[0] := 0;
      pElemDynDepth[0] := 0;
      nparams := 1;
    end;
  end;

  if CurTok.Kind = tkLParen then
  begin
    Next;
    doneArgs := False;
    while (CurTok.Kind <> tkRParen) and not doneArgs do
    begin
      isByRef := False;
      isConst := False;
      isOut := False;
      hasDefault := False; defaultVal := 0;
      defaultIsStr := False; defaultIsFloat := False; defaultIsSet := False;
      defaultSOff := 0; defaultSLen := 0;
      if (CurTok.Kind = tkVar) or
         ((CurTok.Kind = tkIdent) and CaseEqual(CurTok.SVal, 'out')) then
      begin
        isByRef := True;
        isOut := CurTok.Kind <> tkVar;   { `out` and `var` differ only for MANAGED types }
        Next;
      end
      else if IsConstParamTok then
      begin
        isConst := True;
        Next;
      end;
      startIdx := nparams;
      doneParam := False;
      while IsDeclNameTok and not doneParam do
      begin
        CheckParamCap(nparams);
        pnames[nparams] := CurTok.SVal; Inc(nparams); Next;
        if not Eat(tkComma) then doneParam := True;
        if CurTok.Kind = tkColon then doneParam := True;
      end;
      isUntyped := False;
      if CurTok.Kind <> tkColon then
      begin
        { Untyped parameter (`var x` / `const x` / `out x`, no type): an untyped
          by-reference param. The caller passes the address of any-typed lvalue;
          the callee reaches it via @x. Underpins Move/FillChar-style routines.
          A value param with no type is meaningless, so require var/const/out. }
        if not (isByRef or isConst) then
          Error('untyped parameter requires var, const, or out');
        isUntyped := True; isByRef := True;
        tk := tyPointer; isArr := False; paramNDims := 0; paramDynDepth := 0;
        paramElemRowLen := 0; paramElemRowLo := 0; paramElemRowAi := 0; paramElemDynDepth := 0;
        LastTypeRecId := REC_NONE; LastTypePointerElemTk := tyUnknown;
        LastTypePointerElemRec := REC_NONE; LastTypeProcSig := -1;
      end
      else
      begin
      Next;  { consume ':' }
      isArr := False;
      paramNDims := 0;
      paramDynDepth := 0;
      paramFixedLen := 0;
      paramFixedLo := 0;
      paramElemRowLen := 0;
      paramElemRowLo := 0; paramElemRowAi := 0;
      paramElemDynDepth := 0;
      tokKindOrd := Ord(CurTok.Kind);
      if DebugTrace then writeln('After colon, CurTok.Kind = ', tokKindOrd, ', CurTok.SVal = ', CurTok.SVal);
      paramAi := -1;
      { `p: TOwn.TArr` -- strip the OWNER before the probe, as the var section
        and the field parser do. Without it the parameter was recorded as the
        ELEMENT scalar and the body could not index it at all.
        bug-p-a-nested-array-type-is-refused-in-a-qualified-declaration }
      if CurTok.Kind = tkIdent then
      begin
        pQualNm := CurTok.SVal;
        if EatQualifiedArrayTypePrefix(pQualNm) then ;
      end;
      if CurTok.Kind = tkIdent then paramAi := FindArrayType(CurTok.SVal);
      if paramAi >= 0 then
      begin
        { Named fixed-array type param — pass like an open array (by the data
          pointer); the element type drives indexing, N-D dims drive flattening.
          (Previously ParseTypeKind didn't know the name was an array, so the
          param was scalar and indexing it read garbage.) }
        tk := IntToTypeKind(ArrTypeElemTk[paramAi]);
        { the element's identity: it was whatever the type before this one left,
          so WriteLn(q[1]) printed a name or a number }
        LastTypeSemId := ArrTypeElemEnumId[paramAi];
        LastTypeRecId := ArrTypeElemRec[paramAi];
        LoadPointeeFromArrType(paramAi);
        isArr := True;
        { Named dynamic-array type param (`TDynArr = array of T`): mark it a real
          dynamic array so SetLength routes to -102 and (when var/out) the
          by-ref-handle ABI applies. Distinct from a named *fixed* array, which
          stays an open-array fat-ptr param. }
        if ArrTypeIsDyn[paramAi] then
          paramDynDepth := ArrTypeDynDepth[paramAi];
        { A named dynamic array of fixed ROWS (`TDR = array of TRow`) carries
          its row to the param symbol exactly as the open-array spelling
          (`array of TRow`, the arm below) does: without it `p[i][j]` strode one
          element per row and read `0 1 2 1 2 10 ...` where fpc reads the rows.
          bug-p-a-fixed-array-of-dynamic-arrays-of-rows-loses-the-row }
        if ArrTypeIsDyn[paramAi] and (ArrTypeDynDepth[paramAi] = 1) and
           (ArrTypeElemRowLen[paramAi] > 0) then
        begin
          paramElemRowLen := ArrTypeElemRowLen[paramAi];
          paramElemRowLo  := ArrTypeElemRowLo[paramAi];
          paramElemRowAi  := ArrTypeElemRowAi[paramAi];
        end;
        if ArrTypeNDims[paramAi] >= 2 then
        begin
          paramNDims := ArrTypeNDims[paramAi];
          for pdi := 0 to paramNDims - 1 do
          begin
            psLo[pdi]   := ArrTypeDimLo[paramAi * MAX_ARR_DIMS + pdi];
            psSpan[pdi] := ArrTypeDimSpan[paramAi * MAX_ARR_DIMS + pdi];
          end;
        end;
        { Named FIXED array type param: remember how many elements it really has
          (Lo/Hi are the FLATTENED bounds, so this is the total for N-D too).
          AllocParam stamps ArrLen := 1000 on every array param — the open-array
          "length unknown" placeholder — and the whole-array assign path sizes
          its IR_COPY_REC from ArrLen. Without this, `r := tmp` where r is a
          `var r: TFixed` param copied 1000 elements over a 4-element array and
          smashed the caller's frame (bug-array-assign-to-var-param). A true
          open array (`array of T`) has no named type here and keeps the
          placeholder, which is correct: its length genuinely is not known. }
        if not ArrTypeIsDyn[paramAi] then
        begin
          paramFixedLen := ArrTypeHi[paramAi] - ArrTypeLo[paramAi] + 1;
          paramFixedLo := ArrTypeLo[paramAi];
          { ...and, when that fixed type's ELEMENT is a named dynamic array
            (`TFD = array[0..1] of TRow`), the pointer-sized handle slots — the
            same field the var declaration threads into SymElemDynDepth. }
          paramElemDynDepth := ArrTypeElemDynDepth[paramAi];
        end;
        { string[N] elements: N, for the capture of LastTypeStrCap below }
        LastTypeStrCap := ArrTypeElemStrCap[paramAi];
        Next;
      end
      else if CurTok.Kind = tkArray then
      begin
        Next;
        Expect(tkOf, 'of');
        tk := ParseOpenArrayElem;
        paramElemRowLen := LastOpenRowLen;
        paramElemRowLo := LastOpenRowLo;
        paramElemRowAi := LastOpenRowAi;
        paramElemDynDepth := LastOpenDyn;
        isArr := True;
      end
      else
      begin
        tk := ParseTypeKind;
        { `Pointer` itself: a pointee POSITIVELY absent, which tyUnknown in the
          pointee column is not (see FindProcOverloadRec). A method's
          declaration records the same through ParamSigAlias. }
        if (tk = tyPointer) and (LastTypePointerElemTk = tyUnknown) and
           (TokPos >= 2) and (Tokens[TokPos-2].Kind = tkIdent) and TokenCaseEqual(TokPos - 2, 'Pointer') then
          LastTypeAlias := ALIAS_UNTYPED_PTR;
      end;
      { Default value: `b: Integer = 10`. Constant-folded; supplied at a call that
        omits the (trailing) argument. A STRING literal default (`s: string = ''`)
        is not an ordinal — keep its text and rebuild an AN_STR_LIT at the call. }
      if CurTok.Kind = tkEq then
      begin
        Next;
        ParseParamDefaultValue(tk, Ord(LastTypePointerElemTk),
                               isArr and (paramDynDepth <= 0), defaultVal, defaultIsStr, defaultIsFloat,
                               defaultIsSet, defaultSOff, defaultSLen);
        hasDefault := True;
      end;
      end;  { close the typed (has-colon) branch }
      { A `const` record param is passed by reference (like FPC). Passing it by
        value truncates to a single qword, dropping all but the first field. }
      if isConst and ((tk = tyRecord) or (tk = tyVariant)) and not isArr then
        isByRef := True;
      for i := startIdx to nparams-1 do
      begin
        ptypes[i] := tk;
        puntyped[i] := isUntyped;
        ptypesRec[i] := LastTypeRecId;
        { …and the alias NAME the parameter was declared through. Unlike
          LastTypeSetEnumId below this one IS cleared for every kind (at the top
          of ParseTypeKindInner), so it needs no guard: -1 means the parameter
          was not written through a named alias.
          bug-p-a-distinct-type-declaration-is-parsed-but-is-not-distinct }
        ptypesAlias[i] := LastTypeAlias;
        if IsPascalFrontend and TypeIsMachineInt(tk) and (not isArr) and
           SemKindMatches(tk, LastTypeSemId) and (SemEnumOf(LastTypeSemId) >= 0) then
          ptypesAlias[i] := ALIAS_ENUM - SemEnumOf(LastTypeSemId);
        if IsPascalFrontend and ((tk = tyRecord) or (tk = tyPointer)) and (not isArr) and
           (LastTypeProcSig >= 0) then
          ptypesAlias[i] := ALIAS_PROC - LastTypeProcSig;
        { LastTypeSetEnumId is only meaningful when the type just parsed WAS a
          set — it is not cleared for other kinds. }
        if tk = tySet then ptypesSetEnum[i] := LastTypeSetEnumId
        else ptypesSetEnum[i] := -1;
        { …and the element KIND and BOUNDS under the same guard, because a
          `set of Char` and a `set of 1..9` carry no enum id and are just as
          much sets. Capturing only the enum arm is what left two of the three
          element kinds unrepresented on the parameter symbol. }
        if tk = tySet then
        begin
          ptypesSetElemTk[i] := LastTypeSetElemTk;
          ptypesSetElemLo[i] := LastTypeSetElemLo;
          ptypesSetElemHi[i] := LastTypeSetElemHi;
        end
        else
        begin
          ptypesSetElemTk[i] := 0;
          ptypesSetElemLo[i] := 0;
          ptypesSetElemHi[i] := -1;
        end;
        { ...and the same rule for a param's SEMANTIC IDENTITY: LastTypeSemId
          is only meaningful when the type just parsed actually HAS one, which
          is what SemKindMatches asks and what a bare `tk = tyInteger` could
          not. That spelling was exact while every carrier of an identity was
          integer-sized, and it stopped being so twice over: {$PACKENUM} narrows
          an enum, and a ByteBool param is tyInt8. `procedure P(b: ByteBool)`
          therefore lost the booleanness at the parameter list and `not b`
          inside the body complemented an integer.
          decide-how-a-type-carries-an-identity-its-kind-cannot-hold }
        if SemKindMatches(tk, LastTypeSemId) then ptypesSem[i] := LastTypeSemId
        else ptypesSem[i] := SEM_NONE;
        if isArr then ptypesSub[i] := -1 else ptypesSub[i] := ParamSubAlias(tk);
        ptypesBnd[i] := ParamSubAlias(tk);
        { ...and the same rule a third time for a managed string's ELEMENT
          WIDTH -- the window read and the normalisation are both stated where
          ParamStrElemOf is defined (symtab.inc), because ParseTypeSection's
          method rows have to capture the same fact the same way now that the
          width is part of an overload signature. }
        ptypesStrElemTk[i] := ParamStrElemOf(tk);
        { ...and a FOURTH time for the frozen-string CAPACITY, for exactly the
          reason the three notes above give. LastTypeStrCap is a return channel
          from the ParseTypeKind that just returned; capturing it here is the
          only window in which it describes THIS parameter. AllocParam reads it
          directly instead, from the allocation loop below -- which runs after
          every parameter has been parsed, so it reads the LAST one's capacity.
          Measured: `procedure P(var a: array of string[10]; t: LongInt)` gave
          a[] a stride of DEFAULT_STR_CAP+8 = 263 rather than 18, while the same
          parameter ALONE was correct, and `t: string[20]` gave it 20's stride.
          The following parameter's type decided the preceding one's layout. }
        ptypesPtrArr[i] := -1;
        ptypesPtrStr[i] := 0;
        ptypesPtrLink[i] := -1;
        if tk = tyPointer then
        begin
          ptypesPtrArr[i] := LastTypePointerElemArrAi;
          ptypesPtrStr[i] := LastTypePointerStrCap;
          ptypesPtrLink[i] := LastTypePointerElemAlias;
        end;
        if TypeIsFrozenString(tk) then ptypesStrCap[i] := LastTypeStrCap
        else ptypesStrCap[i] := 0;
        if tk = tyRecord then
        begin
          ptypesFileRecSize[i] := LastTypeFileRecSize;
          ptypesFileElemTk[i] := LastTypeFileElemTk;
        end
        else
        begin
          ptypesFileRecSize[i] := 0;
          ptypesFileElemTk[i] := 0;
        end;
        ptypesPtrElemTk[i] := LastTypePointerElemTk;
        ptypesPtrElemRec[i] := LastTypePointerElemRec;
        ptypesPtrDepth[i] := LastTypePointerDepth;
        ptypesPtrBaseTk[i] := LastTypePointerBaseTk;
        ptypesPtrBaseRec[i] := LastTypePointerBaseRec;
        ptypesProcSig[i] := LastTypeProcSig;
        parr[i] := isArr;
        pbyref[i] := isByRef;
        pconst[i] := isConst;
        pout[i] := isOut;
        { The open-array default refusal used to live HERE, after the value had
          been parsed and stored, and therefore guarded this parameter list and
          none of the other three. It is now inside ParseParamDefaultValue --
          the one function all four parsers call -- which also puts it AHEAD of
          the shape checks, so `array of string = ['x']` stops naming the string
          rule it was never breaking. `isArr` alone is the wrong half of the
          question and that is why the flag is computed at the call above rather
          than inside: isArr is true for an open array, a named FIXED array and a
          named DYNAMIC one alike, and the last of those legitimately takes
          `= nil`. bug-p-a-default-value-is-accepted-on-an-open-array-parameter }
        pdefault[i] := hasDefault;
        pdefaultval[i] := defaultVal;
        pdefaultisstr[i] := defaultIsStr;
        pdefaultisfloat[i] := defaultIsFloat;
        pdefaultisset[i] := defaultIsSet;
        pdefaultsoff[i] := defaultSOff;
        pdefaultslen[i] := defaultSLen;
        pNDims[i] := paramNDims;
        pDynDepth[i] := paramDynDepth;
        pFixedLen[i] := paramFixedLen;
        pFixedLo[i] := paramFixedLo;
        pElemRowLen[i] := paramElemRowLen;
        pElemRowLo[i] := paramElemRowLo; pElemRowAi[i] := paramElemRowAi; pArrAi[i] := paramAi + 1;
        pElemDynDepth[i] := paramElemDynDepth;
        for pdi := 0 to paramNDims - 1 do
        begin
          pDimLo[i * MAX_ARR_DIMS + pdi]   := psLo[pdi];
          pDimSpan[i * MAX_ARR_DIMS + pdi] := psSpan[pdi];
        end;
      end;
      if not Eat(tkSemicolon) then doneArgs := True;
    end;
    Expect(tkRParen, ')');
  end;

  if isFunc then
  begin
    Expect(tkColon, ':');
    { The whole return-type parse -- including the array shapes ParseTypeKind
      alone cannot see -- now lives in ParseFuncReturnTypeShape
      (pasparser_decl.inc), so the procedural-type SIGNATURE path shares it
      instead of going without. Lifted, not copied: this function has already
      produced four dropped fields, which root-cause-over-microfix.md calls a
      design flaw rather than a smell.
      bug-p-a-procedural-type-cannot-return-an-array-or-another-procedural-type }
    ParseFuncReturnTypeShape(retType, retIsDynArr, retDynDepth, retElemTk,
                             retElemRec, retFixedArrBytes, retArrAi,
                             retSem, retSetEnumId, retSetElemTk, retStrElemTk, retStrCap,
                             retRecId, retProcSig,
                             retPtrElemTk, retPtrStrElemTk, retPtrElemRec,
                             retPtrDepth, retPtrBaseTk, retPtrBaseRec, retPtrAlias);
    retSubAi := ParamSubAlias(retType);
  end;

  Eat(tkSemicolon);
  declOverload := False;
  declFlexColumn := False;
  declInline := False;
  sawIram := False; sawCdecl := False; sawRegister := False; sawStdcall := False;
  sawVarargs := False;
  sawWeakExternal := False;
  sawStackful := False; sawReintroduce := False;
  while ((CurTok.Kind = tkIdent) and
         (CaseEqual(CurTok.SVal, 'inline') or
          CaseEqual(CurTok.SVal, 'register') or
          CaseEqual(CurTok.SVal, 'cdecl') or
          CaseEqual(CurTok.SVal, 'assembler') or
          CaseEqual(CurTok.SVal, 'generator') or
          CaseEqual(CurTok.SVal, 'async') or
          CaseEqual(CurTok.SVal, 'stackful') or
          CaseEqual(CurTok.SVal, 'stackless') or
          CaseEqual(CurTok.SVal, 'iram') or
          CaseEqual(CurTok.SVal, 'interrupt') or
          CaseEqual(CurTok.SVal, 'flexcolumn') or
          CaseEqual(CurTok.SVal, 'static') or
          CaseEqual(CurTok.SVal, 'reintroduce') or
          CaseEqual(CurTok.SVal, 'deprecated') or
          CaseEqual(CurTok.SVal, 'platform') or
          CaseEqual(CurTok.SVal, 'experimental') or
          CaseEqual(CurTok.SVal, 'unimplemented') or
          CaseEqual(CurTok.SVal, 'library') or
          CaseEqual(CurTok.SVal, 'varargs'))) or
        (CurTok.Kind = tkOverload) or IsCallConvDirectiveTok or
        IsInertRoutineDirectiveTok do
  begin
    if CurTok.Kind = tkOverload then declOverload := True;
    if (CurTok.Kind = tkIdent) and CaseEqual(CurTok.SVal, 'flexcolumn') then declFlexColumn := True;
    if (CurTok.Kind = tkIdent) and CaseEqual(CurTok.SVal, 'assembler') then isAsmFunc := True;
    if (CurTok.Kind = tkIdent) and CaseEqual(CurTok.SVal, 'generator') then isGenerator := True;
    if (CurTok.Kind = tkIdent) and CaseEqual(CurTok.SVal, 'async') then isAsync := True;
    if (CurTok.Kind = tkIdent) and CaseEqual(CurTok.SVal, 'stackless') then isStackless := True;
    if (CurTok.Kind = tkIdent) and CaseEqual(CurTok.SVal, 'inline') then declInline := True;
    if (CurTok.Kind = tkIdent) and CaseEqual(CurTok.SVal, 'iram') then
    begin isIram := True; sawIram := True; end;
    if (CurTok.Kind = tkIdent) and CaseEqual(CurTok.SVal, 'cdecl') then
    begin
      sawCdecl := True;
      cdeclTok := TokPos - 1;
    end;
    if (CurTok.Kind = tkIdent) and CaseEqual(CurTok.SVal, 'stdcall') then sawStdcall := True;
    { `varargs` -- FPC's spelling for the trailing `...` of a C callee. NOT in
      IsInertRoutineDirectiveTok, whose comment names it as the first of the
      directives it refuses to swallow BECAUSE it changes how a call marshals;
      that refusal was correct while nothing could record the fact and it is
      what this now records. Accepted in both FPC orders: here, before the
      `external` clause (`cdecl; varargs; external 'c'`), and after it at the
      sibling site below (`external 'c'; varargs`). }
    if (CurTok.Kind = tkIdent) and CaseEqual(CurTok.SVal, 'varargs') then sawVarargs := True;
    if (CurTok.Kind = tkIdent) and CaseEqual(CurTok.SVal, 'register') then sawRegister := True;
    if (CurTok.Kind = tkIdent) and CaseEqual(CurTok.SVal, 'stackful') then sawStackful := True;
    if (CurTok.Kind = tkIdent) and CaseEqual(CurTok.SVal, 'reintroduce') then sawReintroduce := True;
    if (CurTok.Kind = tkIdent) and CaseEqual(CurTok.SVal, 'interrupt') then
    begin
      isInterrupt := True;
      isIram := True;   { interrupt handlers must also be IRAM-resident }
    end;
    { Hint directives (deprecated ['msg']/platform/experimental/…) are
      parse-and-ignore, like a routine modifier. `deprecated` takes an optional
      message string. `stackful` is the default strategy: accept as a no-op. }
    if (CurTok.Kind = tkIdent) and CaseEqual(CurTok.SVal, 'deprecated') and
       (Tokens[TokPos].Kind = tkString) then
      Next;   { consume 'deprecated'; the message string is eaten by the Next below }
    Next;
    Eat(tkSemicolon);
  end;
  { --warn-ignored-directives: say so when a directive was accepted and then
    dropped, and say WHY. Silent by default — these are all legal FPC source and
    warning unconditionally would fire on every ordinary unit. Hint directives
    (deprecated/platform/...) are deliberately excluded: they are meant to be
    inert until usage warnings exist. }
  if WarnIgnoredDirectives and not PreScanPass then
  begin
    if sawIram and (TargetArch <> TARGET_XTENSA) and (TargetArch <> TARGET_RISCV32) then
      Warn('directive ''iram'' ignored here: IRAM placement exists on the ESP ' +
           'targets (xtensa, riscv32) only; this target has no separate ' +
           'instruction RAM to place ' + name + ' in');
    { Asks TargetSelectsCdecl, the one list of targets where `cdecl` selects a
      C-convention prologue. This asked
      `<> TARGET_X86_64` and so told i386/aarch64/arm32 users the directive was
      "documentation only" -- where removing it makes the compiler refuse the
      program (the convention-mismatch check) and made v448 print 0.0.
      wasm32 and riscv64 have no C-convention arm, so the marker neither
      changes nor promises anything.
      feature-cdecl-bodied-sysv-prologue }
    if sawCdecl and not TargetSelectsCdecl then
      Warn('directive ''cdecl'' ignored here: this target has no C-convention ' +
           'prologue to select, so ' + name + ' keeps the compiler''s own ' +
           'convention (cdecl selects one on x86-64, aarch64, arm32, i386, riscv32 and xtensa)');
    if sawRegister then
      Warn('directive ''register'' ignored here: the calling convention is the ' +
           'target''s and is not selectable per routine');
    if sawStackful then
      Warn('directive ''stackful'' ignored here: it is the default strategy, ' +
           'so it selects nothing');
    if sawReintroduce then
      Warn('directive ''reintroduce'' ignored here: it only suppresses a ' +
           'hidden-method warning, which is not emitted');
    { `inline` is the one with real user value: ProcInline is written and never
      read, and the -O2 inliner decides purely on shape. Report only the causes
      that are knowable HERE, precisely — the body has not been parsed yet, so
      "your body is too complex" cannot be claimed without measuring it. }
    if declInline then
    begin
      if OptLevel < 2 then
        Warn('directive ''inline'' ignored here: inlining runs at -O2 and ' +
             'above, and this build is -O' + AIntToStr(OptLevel))
      else if not isFunc then
        Warn('directive ''inline'' ignored here: only a function with a scalar ' +
             'result is inlined, and ' + name + ' is a procedure')
      else if isAsmFunc or isGenerator or isAsync or isStackless then
        Warn('directive ''inline'' ignored here: an assembler/generator/async/' +
             'stackless routine is never inlined')
      else if nparams > 6 then
        Warn('directive ''inline'' ignored here: the inliner takes at most six ' +
             'by-value scalar parameters and ' + name + ' has ' +
             AIntToStr(nparams));
    end;
  end;
  { Delphi writes `asm` for the body without the word
    bug-p-an-asm-body-needs-the-word-assembler }
  if PasSourceNow and (CurTok.Kind = tkAsm) then isAsmFunc := True;
  if isGenerator and not isFunc then
    Error('generator must be a function (its result type is the yielded element type)');
  if isGenerator and isAsmFunc then
    Error('a routine cannot be both generator and assembler');
  if isAsync and isGenerator then
    Error('a routine cannot be both async and generator');
  if isAsync and isAsmFunc then
    Error('a routine cannot be both async and assembler');
  { `stackless` selects the state-machine backend; valid after `generator` or
    `async`, meaningless on its own. }
  if isStackless and not (isGenerator or isAsync) then
    Error('stackless directive is only valid on a generator or async routine');


  { External binding: `procedure foo(...); cdecl; external 'libname.so' [name 'sym'];`
    Marks the routine as a dynamically-linked import. Symbol defaults to the
    routine's own name (GTK symbols are valid lowercase identifiers); an
    optional `name 'sym'` clause overrides the emitted symbol.

    `weakexternal` is the same clause with one bit set: the symbol goes out
    STB_WEAK UND, so a loader that cannot resolve it zeroes the GOT slot instead
    of refusing to start the program, and `@f` reads nil. FPC's spelling, and
    FPC's contract -- the CALLER tests for nil; no test is inserted here. It was
    on IsInertRoutineDirectiveTok's deliberately-REFUSED list until 2026-09-14,
    with the right reason for that list (it changes linkage, so ignoring it
    would compile something other than what was written). Implementing it is
    what takes it off. feature-a-optional-imports-an-undefined-weak-dynamic-symbol }
  if (CurTok.Kind = tkIdent) and (CaseEqual(CurTok.SVal, 'external') or
                                  CaseEqual(CurTok.SVal, 'weakexternal')) and
     not (PasSourceNow and (methOwnerCi < 0) and BindPublicAlias(name)) then
  begin
    sawWeakExternal := CaseEqual(CurTok.SVal, 'weakexternal');
    Next;
    extLib := '';
    extSym := '';
    if CurTok.Kind = tkString then begin extLib := CurTok.SVal; Next; end
    else if PasSourceNow and (CurTok.Kind = tkIdent) and not CaseEqual(CurTok.SVal, 'name') and
            not CaseEqual(CurTok.SVal, 'index') and not CaseEqual(CurTok.SVal, 'delayed') then
    begin
      { `external LibName name 'x'` with a string constant
        bug-p-the-library-of-an-external-cannot-be-a-constant }
      if not TakeStrInitSpan(extOff, extLen) then Error('external: expected the name of a library');
      extLib := GetTokenStrFromRaw(extOff, extLen);
    end;
    { `external 'libfoo.so'` names a library the way source code always spells
      it — unversioned. The loader wants the versioned soname, and on a machine
      with only the runtime package installed the unversioned name does not
      exist at all. Ask the host; unchanged when it has no answer, and untouched
      for a spelling that is already versioned (feature-dynamic-soname-discovery). }
    if (Length(extLib) > 3) and (Copy(extLib, Length(extLib) - 2, 3) = '.so') then
      extLib := ResolveHostSoname(extLib)
    else if PasSourceNow and (TargetArch <> TARGET_WASM32) and (extLib <> '') and (Pos('.', extLib) = 0) and (Pos('/', extLib) = 0) then
      { `external 'c'`: the name a linker takes behind -l
        bug-p-external-c-asks-the-loader-for-a-library-named-c
        Not for wasm, where it names a module (`external 'wasm'` an instruction).
        bug-p-wasm32-external-module-name-becomes-a-shared-library }
    begin
      extSym := extLib;
      CSonameForStem(extSym, extLib);
      extSym := '';
    end;
    if (CurTok.Kind = tkIdent) and CaseEqual(CurTok.SVal, 'name') then
    begin
      Next;
      { `name 'sym'` sets the LINK symbol, NOT the Pascal routine identifier — the
        routine stays callable by its declared name (e.g. `c_dlopen ... name
        'dlopen'`). Previously this overwrote `name`, registering the proc under
        the link symbol and leaving the Pascal name undefined. }
      if PasSourceNow then
      begin
        if TakeStrInitSpan(extOff, extLen) then extSym := GetTokenStrFromRaw(extOff, extLen);
      end
      else if CurTok.Kind = tkString then begin extSym := CurTok.SVal; Next; end;
    end;
    { a DLL's ordinal and load time; an ELF library has neither }
    if PasSourceNow and (CurTok.Kind = tkIdent) and CaseEqual(CurTok.SVal, 'index') then
    begin
      Next; extOff := ConstEval;
    end;
    if PasSourceNow and (CurTok.Kind = tkIdent) and CaseEqual(CurTok.SVal, 'delayed') then Next;
    Eat(tkSemicolon);
    { `external libncurses; overload;` }
    while PasSourceNow and (CurTok.Kind = tkOverload) do begin Next; Eat(tkSemicolon); end;
    { The other legal order: `external 'c'; varargs;`. The directive loop above
      ran before the external clause, so this spelling arrives here. Both are in
      the wild -- FPC's own headers use each. }
    if (CurTok.Kind = tkIdent) and CaseEqual(CurTok.SVal, 'varargs') and
       (TokPos < TokCount) and (Tokens[TokPos].Kind = tkSemicolon) then
    begin
      sawVarargs := True;
      Next;
      Eat(tkSemicolon);
    end;
    SigArrOn := True;
    for i := 0 to nparams - 1 do
      if i < MAX_PROC_PARAMS then SigArrAi[i] := pArrAi[i];
    procIdx := FindProcOverloadRec(name, nparams, ptypes, ptypesRec, ptypesStrElemTk, ptypesPtrElemTk, ptypesPtrElemRec, parr, pbyref, ptypesAlias, pDynDepth, pElemDynDepth);
    if procIdx < 0 then
      procIdx := RegisterProc(name, isFunc, retType, nparams, pnames, ptypes);
    if sawVarargs then ProcVariadic[procIdx] := True;
    ProcRetRecId[procIdx] := retRecId;
      ProcRetProcSig[procIdx] := retProcSig;
    { Record the return-element metadata like the normal registration paths do —
      without this an external `function f(...): PAnsiChar` leaves ProcRetPtrElemTk
      at tyUnknown, so IsNodePChar can't tell f() returns a char pointer and
      `AnsiString(f(...))` silently mis-lowers (reads a bogus managed-string
      header). See bug-pascal-ansistring-cast-of-cdecl-call-result. }
    ProcRetIsDynArray[procIdx] := retIsDynArr;
    ProcRetDynDepth[procIdx] := retDynDepth;
  ProcRetFixedArrBytes[procIdx] := retFixedArrBytes;
  ProcRetArrAi[procIdx] := retArrAi;
    ProcRetElemTk[procIdx] := retElemTk;
    ProcRetSetEnumId[procIdx] := retSetEnumId;  ProcRetSetElemTk[procIdx] := retSetElemTk;
    ProcRetElemRec[procIdx] := retElemRec;
    ProcRetPtrElemTk[procIdx] := retPtrElemTk;
    ProcRetPtrAlias[procIdx] := retPtrAlias;
    ProcRetPtrElemStrTk[procIdx] := retPtrStrElemTk;
    ProcRetStrElemTk[procIdx] := retStrElemTk;
    ProcRetStrCap[procIdx] := retStrCap;
    ProcRetSemId[procIdx] := retSem;
    if retSubAi >= 0 then ProcRetSubAi[procIdx] := retSubAi;
    ProcRetPtrElemRec[procIdx] := retPtrElemRec;
    ProcRetPtrDepth[procIdx] := retPtrDepth;
    ProcRetPtrBaseTk[procIdx] := retPtrBaseTk;
    ProcRetPtrBaseRec[procIdx] := retPtrBaseRec;
    for i := 0 to nparams-1 do
    begin
      Procs[procIdx].Params[i].IsArray := parr[i];
      Procs[procIdx].Params[i].IsRef := pbyref[i];
      { THE DURABLE PARAM ROW. Read the canonical note at the body path's copy
        (search: THE DURABLE PARAM ROW -- canonical note) before editing any of
        the three copies; a column added to one of them and not the others is
        exactly the defect this block was widened to fix.

        This path wrote THREE of the ~20 columns and then Exits, ~750 lines
        before the body pass that fills the rest -- and an `external` routine
        has NO body pass, so the omissions were permanent rather than late.
        Measured 2026-08-30, two defects in OPPOSITE directions from the one
        omission set:

          procedure g(p: PInteger); external 'c' name 'abs';  g(someObject);
            was ACCEPTED, and called libc with an object pointer. FPC rejects
            it. PtrElemTk was never written, so the narrowing guard read the
            tyUnknown sentinel and failed OPEN.

          procedure g(a: Integer; b: Integer = 7); external 'c' name 'abs';
          g(1);  was REJECTED -- "candidates: g(Integer, Integer)". FPC accepts
            it. HasDefault was never written, so the same omission failed
            CLOSED. Counting the missing columns mattered more than fixing the
            one that was filed. }
      if i < MAX_PROC_PARAMS then
      begin
        ProcParamIsConst[procIdx * MAX_PROC_PARAMS + i] := pconst[i];
        ProcParamExplicitByRef[procIdx * MAX_PROC_PARAMS + i] := pbyref[i];
        ProcParamUntyped[procIdx * MAX_PROC_PARAMS + i] := puntyped[i];
        if pdefault[i] then
        begin
          ProcParamHasDefault[procIdx * MAX_PROC_PARAMS + i] := True;
          ProcParamDefaultVal[procIdx * MAX_PROC_PARAMS + i] := pdefaultval[i];
          ProcParamDefaultIsStr[procIdx * MAX_PROC_PARAMS + i] := pdefaultisstr[i];
          ProcParamDefaultIsFloat[procIdx * MAX_PROC_PARAMS + i] := pdefaultisfloat[i];
          ProcParamDefaultIsSet[procIdx * MAX_PROC_PARAMS + i] := pdefaultisset[i];
          ProcParamDefaultSOff[procIdx * MAX_PROC_PARAMS + i] := pdefaultsoff[i];
          ProcParamDefaultSLen[procIdx * MAX_PROC_PARAMS + i] := pdefaultslen[i];
        end;
        if pDynDepth[i] > 0 then ProcParamDynDepth[procIdx * MAX_PROC_PARAMS + i] := pDynDepth[i];
        ProcParamElemRowLen[procIdx * MAX_PROC_PARAMS + i] := pElemRowLen[i];
        ProcParamFixedArr[procIdx * MAX_PROC_PARAMS + i] := parr[i] and (pFixedLen[i] > 0) and (pDynDepth[i] = 0);
        if i < MAX_PROC_PARAMS then ProcParamArrAi[procIdx * MAX_PROC_PARAMS + i] := pArrAi[i];
        ProcParamElemRowLo[procIdx * MAX_PROC_PARAMS + i] := pElemRowLo[i];
        ProcParamElemDynDepth[procIdx * MAX_PROC_PARAMS + i] := pElemDynDepth[i];
        if (ptypes[i] = tyClass) or (ptypes[i] = tyRecord) then
          ProcParamRecId[procIdx * MAX_PROC_PARAMS + i] := ptypesRec[i];
        if ptypes[i] = tySet then
          begin ProcParamSetEnumId[procIdx * MAX_PROC_PARAMS + i] := ptypesSetEnum[i]; ProcParamSetElemTk[procIdx * MAX_PROC_PARAMS + i] := ptypesSetElemTk[i]; end;
          ProcParamAliasIdx[procIdx * MAX_PROC_PARAMS + i] := ptypesAlias[i];
          ProcParamSemId[procIdx * MAX_PROC_PARAMS + i] := ptypesSem[i];
          ProcParamSubAi[procIdx * MAX_PROC_PARAMS + i] := ptypesSub[i];
        if ptypes[i] = tyAnsiString then
          ProcParamStrElemTk[procIdx * MAX_PROC_PARAMS + i] := ptypesStrElemTk[i];
        { The capacity twin of the width above, and NOT under that `if`: the width
          question is about tyAnsiString and this one is about the FROZEN kinds, so
          guarding it on tyAnsiString would record nothing for every string[N]
          there is. Written flat and dedented so the scope is visible -- the line
          above it ends its own `if`, and this file already has one line (the
          AliasIdx write under the tySet test) that reads as guarded and is not.
          ptypesStrCap is 0 for anything that is not a frozen string, so the write
          is unconditional by construction. defs.inc says why the N cannot be read
          back off the param SYMBOL. }
        ProcParamStrCap[procIdx * MAX_PROC_PARAMS + i] := ptypesStrCap[i];
        if ptypes[i] = tyPointer then
        begin
          ProcParamPtrElemTk[procIdx * MAX_PROC_PARAMS + i] := Ord(ptypesPtrElemTk[i]);
          ProcParamPtrElemRec[procIdx * MAX_PROC_PARAMS + i] := ptypesPtrElemRec[i];
        end;
        ProcParamProcSig[procIdx * MAX_PROC_PARAMS + i] := ptypesProcSig[i];
      end;
    end;
    Procs[procIdx].BodyAddr := -1;
    ProcExternal[procIdx] := True;
    if sawCdecl then NoteCdeclConstRecs(procIdx, cdeclTok);
    SetCdeclRecParams(procIdx);
    { bug-p-an-external-routine-is-found-by-its-exact-case-only }
    ProcPasExtern[procIdx] := PasSourceNow;
    if sawWeakExternal then ProcWeakExternal[procIdx] := True;
    if declFlexColumn then ProcFlexColumn[procIdx] := True;
    ProcLibrary[procIdx] := InternStr(extLib);
    if extSym <> '' then ProcExtName[procIdx] := InternStr(extSym);
    if (extLib = '') and PasSourceNow and (LinkLibCount > 0) then
    begin
      if extSym = '' then extSym := name;
      ProcLibrary[procIdx] := InternStr(LinkLibForSymbol(extSym));
    end;
    MethImplOwnerCi := savedMIO;
    if liftIdx >= 0 then
    begin
      CurrentUnitIdx := liftUnitWas;
      SpecBodyHostUnitIdx := liftHostWas;
    end;
    Exit;
  end;

  { Inject implicit Self parameter at index 0 for methods (unless static) }
  isStaticMethod := False;
  implNoSelf := False;
  if methOwnerCi >= 0 then
  begin
    { overloads: match by the impl's explicit param count, not first-name }
    mmi := FindUMethArity(methOwnerCi, methName, nparams);
    { `Union(R)` beside `class function Union(const P: array of TPoint)`: the
      word `class` says which. bug-p-a-static-and-an-instance-overload-share-a-body }
    if (mmi >= 0) and (UMthIsStatic[mmi] <> isClassKeyword) then
      for i := UClsMBase[methOwnerCi] to UClsMBase[methOwnerCi] + UClsMCount[methOwnerCi] - 1 do
        if (UMthIsStatic[i] = isClassKeyword) and
           CaseEqual(GetTokenStrFromRaw(UMthNOff[i], UMthNLen[i]), methName) and
           ProcArityMatches(UMthProc_[i], nparams + Ord(not UMthNoSelf[i])) then
        begin
          mmi := i;
          Break;
        end;
    if mmi >= 0 then
    begin
      if UMthIsStatic[mmi] then
        isStaticMethod := True;
      { ...and the `static` DIRECTIVE, which is a different question from
        UMthIsStatic and is answered on the DECLARATION side. Reading it from
        the declaration rather than re-deriving it here is the whole point: the
        two sides of this pair have produced two bugs in one day by each
        deciding Self for themselves and agreeing on nothing.
        bug-p-a-static-class-functions-address-carries-a-hidden-self }
      implNoSelf := UMthNoSelf[mmi];
      { THE IMPLEMENTATION OF AN OLD-STYLE OBJECT'S CONSTRUCTOR is a Boolean
        function, as its declaration already says (ParseRecordMethodDecl): the
        header `constructor TObj.Init(...)` spells no result, so without this
        the body had no `Result`, `Fail` had nothing to clear, and the call
        returned whatever the register held. Read from the DECLARATION's row,
        the same rule implNoSelf follows just above. A Delphi record
        constructor is declared as a procedure and is untouched.
        feature-p-legacy-value-object-types }
      if UMthIsCtor[mmi] and UClsIsRecord[methOwnerCi] and (not isClassCtorImpl) and
         (UMthProc_[mmi] >= 0) and (Procs[UMthProc_[mmi]].RetType = tyBoolean) and
         Procs[UMthProc_[mmi]].IsFunc then
      begin
        isFunc := True;
        retType := tyBoolean;
      end;
    end;
  end;

  { Every method gets a Self at index 0 -- including a STATIC (class) method, whose
    Self is the CLASS, not an instance. FPC's idiom depends on it being the RUNTIME
    class: `class function TAssert.Suite: TTest; begin Result := TTestSuite.Create(Self)`
    must see Self = TMyTest when called as TMyTest.Suite, not TAssert. Passing the
    statically-known class instead would compile and silently build the wrong suite,
    so the class is passed as a real argument. A class Self is a bare CLASS REFERENCE
    (tyPointer -> tyClass, no rec id) -- the same shape a TClass variable has, so
    ClassName / InheritsFrom / passing it to a TClass param all work on it unchanged. }
  if (methOwnerCi >= 0) and (not implNoSelf) then
  begin
    CheckParamCap(nparams);   { Self takes a slot }
    for i := nparams downto 1 do
    begin
      pnames[i] := pnames[i-1];
      ptypes[i] := ptypes[i-1];
      ptypesRec[i] := ptypesRec[i-1];
      ptypesSetEnum[i] := ptypesSetEnum[i-1];
      ptypesAlias[i] := ptypesAlias[i-1];
      ptypesSetElemTk[i] := ptypesSetElemTk[i-1];
      ptypesSetElemLo[i] := ptypesSetElemLo[i-1];
      ptypesSetElemHi[i] := ptypesSetElemHi[i-1];
      ptypesSem[i] := ptypesSem[i-1];
      ptypesSub[i] := ptypesSub[i-1]; ptypesBnd[i] := ptypesBnd[i-1];
      ptypesStrElemTk[i] := ptypesStrElemTk[i-1];
      ptypesPtrArr[i] := ptypesPtrArr[i-1]; ptypesPtrStr[i] := ptypesPtrStr[i-1]; ptypesPtrLink[i] := ptypesPtrLink[i-1];
      ptypesStrCap[i] := ptypesStrCap[i-1];   { shifts like every other per-param column -- pconst's note above is about the one time this was forgotten }
      ptypesPtrElemTk[i] := ptypesPtrElemTk[i-1];
      ptypesPtrElemRec[i] := ptypesPtrElemRec[i-1];
      ptypesPtrDepth[i] := ptypesPtrDepth[i-1];
      ptypesPtrBaseTk[i] := ptypesPtrBaseTk[i-1];
      ptypesPtrBaseRec[i] := ptypesPtrBaseRec[i-1];
      ptypesProcSig[i] := ptypesProcSig[i-1];
      parr[i]   := parr[i-1];
      pbyref[i] := pbyref[i-1];
      { pconst shifts with the params like every other per-param array. It was
        the ONE omission here, so a method implementation's real `const`
        parameter was written into Self's (meaningless) slot and the parameter's
        own slot read stale data — ProcParamIsConst was misregistered for EVERY
        method impl with a const parameter, not just Variant ones.
        bug-a-const-variant-arg-expression-fails-outside-pyexprmode }
      pconst[i] := pconst[i-1];
      pout[i] := pout[i-1];   { shifts like pconst — see the note above it }
      { ...and so does UNTYPEDNESS -- the third of the same family and the last
        one still missing. It stayed invisible for as long as nothing asked a
        METHOD parameter whether it was untyped: the flag landed one slot LEFT
        of its parameter, so for `M(a: Integer; out b)` the typed `a` answered
        untyped and the untyped `b` answered typed. TWO defects in opposite
        directions out of the one omission, both measured on pin fe1e9c37d322
        as well as at HEAD, so both pre-date the work that found them:

          method   Integer(b) := 99   REFUSED, "cast-as-lvalue: the cast type
            must be the same size as the variable" -- but `b` IS untyped, and
            an untyped param has no declared width for the cast to disagree
            with, which is the whole reason that arm exists. The byte-identical
            FREE routine accepts it.
          method   Int64(a) := 99     ACCEPTED -- an 8-byte store into a 4-byte
            parameter slot, because `a` inherited b's untypedness. The
            byte-identical FREE routine correctly refuses it. That is the
            dangerous direction: a silent memory write, not a diagnostic.

        IsUntypedVarParamSym (pasparser_stmt.inc) matches the NAME at slot i
        against the FLAG at slot i, so a shift that moves one and not the other
        mislabels both ends at once.
        bug-p-the-self-shift-forgets-puntyped-so-a-method-param-is-mislabelled }
      puntyped[i] := puntyped[i-1];
      pNDims[i] := pNDims[i-1];
      pDynDepth[i] := pDynDepth[i-1];
      pElemRowLen[i] := pElemRowLen[i-1];
      pElemRowLo[i] := pElemRowLo[i-1]; pElemRowAi[i] := pElemRowAi[i-1]; pArrAi[i] := pArrAi[i-1];
      pElemDynDepth[i] := pElemDynDepth[i-1];
      { THE REST OF THE PER-PARAM FAMILY. Found by asking the CONCEPT -- "which
        arrays are indexed by parameter slot?" -- rather than by grepping the
        callers of any one of them, because a caller census can only return
        sites that already reached the helper. Enumerating the declared
        `array[0..MAX_PROC_PARAMS-1]` locals and differencing them against what
        this loop shifts named four more, on top of `puntyped`:

          pFixedLen / pFixedLo         a named fixed-array parameter's element
            count and LOW BOUND. Measured, and it is a silent out-of-bounds
            WRITE, not a diagnostic: for `W(n: Integer; var arr: array[1..3] of
            Integer)` the method assigning arr[1..3] produced `0 10 20` with the
            30 landing PAST THE END, where the byte-identical free routine and
            fpc 3.2.2 both give `10 20 30`. The lo lands on the Integer slot and
            the array slot reads an unset 0, so every index is off by lo.
          ptypesFileRecSize / ptypesFileElemTk   a `file of T` parameter's
            element width and kind, same shape.

        Each of these was staged into a per-param array for the reason the
        declarations give -- the allocation loop runs after every parameter is
        parsed, so the LastType* globals describe the last one -- which is
        exactly what makes the slot index load-bearing. }
      pFixedLen[i] := pFixedLen[i-1];
      pFixedLo[i] := pFixedLo[i-1];
      ptypesFileRecSize[i] := ptypesFileRecSize[i-1];
      ptypesFileElemTk[i] := ptypesFileElemTk[i-1];
      { The default-value arrays shift with the params. Leaving them unshifted
        wrote each default onto the PREVIOUS param's slot, so a method impl that
        repeats its defaults silently gave `M(a: Integer = 1; b: Integer = 2)`
        a=2 on a defaulted call (bug-pascal-method-default-param-self-shift). }
      pdefault[i] := pdefault[i-1];
      pdefaultval[i] := pdefaultval[i-1];
      pdefaultisstr[i] := pdefaultisstr[i-1];
      pdefaultisfloat[i] := pdefaultisfloat[i-1];
      pdefaultisset[i] := pdefaultisset[i-1];
      pdefaultsoff[i] := pdefaultsoff[i-1];
      pdefaultslen[i] := pdefaultslen[i-1];
      for pdi := 0 to MAX_ARR_DIMS - 1 do
      begin
        pDimLo[i * MAX_ARR_DIMS + pdi]   := pDimLo[(i-1) * MAX_ARR_DIMS + pdi];
        pDimSpan[i * MAX_ARR_DIMS + pdi] := pDimSpan[(i-1) * MAX_ARR_DIMS + pdi];
      end;
    end;
    pnames[0] := 'Self';
    { Self's own pointer columns. For a method with no parameters of its own the
      shift above never runs, so slot 0 still held whatever an earlier routine
      left there; AllocParam copies ptypesPtrArr into LastTypePointerElemArrAi and
      SetPtrElemArrayInfo indexed ArrType* with it -- a compiler segfault on a
      parameterless class function in a unit's implementation. }
    ptypesPtrArr[0] := -1; ptypesPtrStr[0] := 0; ptypesPtrLink[0] := -1;
    pconst[0] := False;   { Self is never a `const` parameter }
    pout[0] := False;     { ...nor an `out` one }
    puntyped[0] := False; { ...nor an untyped one: Self always has a type }
    if isStaticMethod and (methOwnerCi >= 0) and
       (UClsHelperTk[methOwnerCi] = Ord(tyClass)) then
    begin
      { a CLASS HELPER's `class function`: Self = the METACLASS, the same as an
        ordinary class method one arm below. Forked here to agree with the decl
        side (pasparser_decl.inc's Self-at-param-0 block); the two must match or
        the impl never binds — the b321 lesson. A TYPE or RECORD helper keeps
        the by-value target dummy, because neither target has a metaclass.
        bug-p-a-class-helpers-class-method-is-refused-by-the-record-metaclass-rule }
      ptypes[0] := tyPointer;
      ptypesRec[0] := REC_NONE;
      ptypesAlias[0] := -1;   { not the first parameter's, which moved up }
      ptypesSem[0] := SEM_NONE;
      ptypesSub[0] := -1; ptypesBnd[0] := -1;
      pbyref[0] := False;
    end
    else if isStaticMethod and (methOwnerCi >= 0) and (UClsHelperTk[methOwnerCi] >= 0) then
    begin
      { a HELPER's `class function ...; static;`: Self = the target BY VALUE
        (dummy; static bodies may not use Self) — must agree with the decl }
      ptypes[0] := IntToTypeKind(UClsHelperTk[methOwnerCi]);
      ptypesRec[0] := UClsHelperRec[methOwnerCi];
      ptypesAlias[0] := -1;   { not the first parameter's, which moved up }
      ptypesSem[0] := SEM_NONE;
      ptypesSub[0] := -1; ptypesBnd[0] := -1;
      if UClsHelperArrAi[methOwnerCi] > 0 then
      begin
        hlpAi := UClsHelperArrAi[methOwnerCi] - 1;
        ptypes[0] := IntToTypeKind(ArrTypeElemTk[hlpAi]);
        ptypesRec[0] := ArrTypeElemRec[hlpAi];
        ptypesAlias[0] := -1;   { not the first parameter's, which moved up }
        ptypesSem[0] := SEM_NONE;
        ptypesSub[0] := -1; ptypesBnd[0] := -1;
      end;
      pbyref[0] := False;
    end
    else if isStaticMethod then
    begin
      { class method: Self is the metaclass -- a class reference }
      ptypes[0] := tyPointer;
      ptypesRec[0] := REC_NONE;
      ptypesAlias[0] := -1;   { not the first parameter's, which moved up }
      ptypesSem[0] := SEM_NONE;
      ptypesSub[0] := -1; ptypesBnd[0] := -1;
      pbyref[0] := False;
    end
    else if (methOwnerCi >= 0) and (UClsHelperTk[methOwnerCi] >= 0) then
    begin
      { TYPE HELPER method impl: Self = the target type by reference — must
        agree with the decl side's registration or the impl never binds. A
        CLASS helper is the exception: the instance is already a pointer, so
        Self goes by value (same fork as the decl side). }
      ptypes[0] := IntToTypeKind(UClsHelperTk[methOwnerCi]);
      ptypesRec[0] := UClsHelperRec[methOwnerCi];
      ptypesAlias[0] := -1;   { not the first parameter's, which moved up }
      ptypesSem[0] := UClsHelperSem[methOwnerCi];
      ptypesSub[0] := -1; ptypesBnd[0] := -1;
      { …and the ARRAY target, which UClsHelperTk structurally cannot carry: see
        the matching fork on the decl side, which this must agree with. }
      if UClsHelperArrAi[methOwnerCi] > 0 then
      begin
        hlpAi := UClsHelperArrAi[methOwnerCi] - 1;
        ptypes[0] := IntToTypeKind(ArrTypeElemTk[hlpAi]);
        ptypesRec[0] := ArrTypeElemRec[hlpAi];
        ptypesAlias[0] := -1;   { not the first parameter's, which moved up }
        ptypesSem[0] := SEM_NONE;
        ptypesSub[0] := -1; ptypesBnd[0] := -1;
      end;
      pbyref[0] := ptypes[0] <> tyClass;
    end
    else if UClsIsRecord[methOwnerCi] then
    begin
      { An ADVANCED RECORD's method: Self is the RECORD, passed BY REFERENCE. Records are
        already carried by address in this IR, and a method must be able to mutate its
        receiver (`p.Offset(dx, dy)`), so by-ref is both natural and required — a
        by-value Self would mutate a copy and silently lose the write. }
      ptypes[0] := tyRecord;
      ptypesRec[0] := methOwnerRec;
      ptypesAlias[0] := -1;   { not the first parameter's, which moved up }
      ptypesSem[0] := SEM_NONE;
      ptypesSub[0] := -1; ptypesBnd[0] := -1;
      pbyref[0] := True;
    end
    else
    begin
      ptypes[0] := tyClass;
      ptypesRec[0] := REC_NONE;   { Self's RecName is wired to the owner class below }
      ptypesAlias[0] := -1;   { not the first parameter's, which moved up }
      ptypesSem[0] := SEM_NONE;
      ptypesSub[0] := -1; ptypesBnd[0] := -1;
      pbyref[0] := False;
    end;
    if isStaticMethod then
    begin
      { PtrElemTk = tyClass with no rec id IS the bare-class-reference shape. }
      ptypesPtrElemTk[0] := tyClass;
      ptypesPtrElemRec[0] := REC_NONE;
    end
    else
    begin
      ptypesPtrElemTk[0] := tyUnknown;
      ptypesPtrElemRec[0] := REC_NONE;
    end;
    { Self is a class reference, not a typed pointer: no depth to speak of. }
    ptypesPtrDepth[0] := 0;
    ptypesPtrBaseTk[0] := Ord(tyUnknown);
    ptypesPtrBaseRec[0] := REC_NONE;
    ptypesProcSig[0] := -1;
    parr[0]   := False;
    pNDims[0] := 0;
    pDynDepth[0] := 0;
    pElemRowLen[0] := 0;
    pElemRowLo[0] := 0; pElemRowAi[0] := 0; pArrAi[0] := 0;
    pElemDynDepth[0] := 0;
    pFixedLen[0] := 0;
    pFixedLo[0] := 0;
    { A HELPER WHOSE TARGET IS AN ARRAY: restore the shape the reset just
      cleared. This CANNOT live in the arm that chose ptypes[0], because the
      block above zeroes parr / pNDims / pDynDepth / pFixedLen for EVERY Self
      unconditionally -- the arm ran first and was silently undone. That is
      exactly what `Length needs a string, an array or a PChar, not LongInt`
      was saying once the element kind landed: the kind had taken and the
      array-ness had not, so a half-applied fix reads as a wrong element type
      rather than as a lost flag.
      Only THIS Self block needs it -- the second one in this procedure has no
      helper arm at all, so a restore there would be a guard that cannot fire.
      Fixed arrays are restored too: the ticket named only `array of T`, and a
      helper for `array[0..3] of T` fails identically. Measured, not assumed. }
    ptypesSetEnum[0] := -1;
    ptypesSetElemTk[0] := 0;
    if UClsHelperTk[methOwnerCi] = Ord(tySet) then
    begin
      ptypesSetEnum[0] := UClsHelperSetEn[methOwnerCi];
      ptypesSetElemTk[0] := UClsHelperSetTk[methOwnerCi];
      ptypesSetElemLo[0] := UClsHelperSetLo[methOwnerCi];
      ptypesSetElemHi[0] := UClsHelperSetHi[methOwnerCi];
    end;
    if (methOwnerCi >= 0) and (UClsHelperArrAi[methOwnerCi] > 0) then
    begin
      hlpAi := UClsHelperArrAi[methOwnerCi] - 1;
      parr[0] := True;
      pNDims[0] := ArrTypeNDims[hlpAi];
      if ArrTypeIsDyn[hlpAi] then
        pDynDepth[0] := ArrTypeDynDepth[hlpAi]
      else
      begin
        pFixedLen[0] := ArrTypeHi[hlpAi] - ArrTypeLo[hlpAi] + 1;
        pFixedLo[0] := ArrTypeLo[hlpAi];
      end;
    end;
    ptypesFileRecSize[0] := 0;
    ptypesFileElemTk[0] := 0;
    pdefault[0] := False;
    pdefaultval[0] := 0;
    pdefaultisstr[0] := False;
    pdefaultisfloat[0] := False;
    pdefaultisset[0] := False;
    pdefaultsoff[0] := 0;
    pdefaultslen[0] := 0;
    nparams := nparams + 1;
  end;
  { Stackless generator: rewrite the ABI to `function(__genself: Pointer): Boolean`.
    The declared params/result describe the produced SEQUENCE; the step function
    itself takes the heap-instance pointer and returns has-next. Declared params
    shift to 1..n and become persistent locals (restored from the instance each
    step); the declared (yielded) element type is remembered for for-in loop-var
    typing. }
  if isStackless then
  begin
    if methOwnerCi >= 0 then
      Error('stackless generator/async methods are not supported (v1)');
    if isAsync then
    begin
      { async stackless takes no declared params in v1 (the coroutine carries its
        own state in persistent locals); the spawn surface allocs the instance. }
      if nparams > 0 then
        Error('async stackless: parameters are not supported in v1');
      isFunc := True;     { a procedure becomes the function(self): Boolean step }
    end;
    declElemTk := Ord(retType);
    for i := nparams downto 1 do
    begin
      pnames[i] := pnames[i-1];
      ptypes[i] := ptypes[i-1];
      ptypesRec[i] := ptypesRec[i-1];
      ptypesSetEnum[i] := ptypesSetEnum[i-1];
      ptypesAlias[i] := ptypesAlias[i-1];
      ptypesSetElemTk[i] := ptypesSetElemTk[i-1];
      ptypesSetElemLo[i] := ptypesSetElemLo[i-1];
      ptypesSetElemHi[i] := ptypesSetElemHi[i-1];
      ptypesSem[i] := ptypesSem[i-1];
      ptypesSub[i] := ptypesSub[i-1]; ptypesBnd[i] := ptypesBnd[i-1];
      ptypesStrElemTk[i] := ptypesStrElemTk[i-1];
      ptypesPtrElemTk[i] := ptypesPtrElemTk[i-1];
      ptypesPtrElemRec[i] := ptypesPtrElemRec[i-1];
      ptypesPtrDepth[i] := ptypesPtrDepth[i-1];
      ptypesPtrBaseTk[i] := ptypesPtrBaseTk[i-1];
      ptypesPtrBaseRec[i] := ptypesPtrBaseRec[i-1];
      ptypesProcSig[i] := ptypesProcSig[i-1];
      parr[i]   := parr[i-1];
      pbyref[i] := pbyref[i-1];
      { pconst shifts with the params like every other per-param array. It was
        the ONE omission here, so a method implementation's real `const`
        parameter was written into Self's (meaningless) slot and the parameter's
        own slot read stale data — ProcParamIsConst was misregistered for EVERY
        method impl with a const parameter, not just Variant ones.
        bug-a-const-variant-arg-expression-fails-outside-pyexprmode }
      pconst[i] := pconst[i-1];
      pout[i] := pout[i-1];   { shifts like pconst — see the note above it }
      { ...and untypedness, for the reason spelled out at the twin above }
      puntyped[i] := puntyped[i-1];
      pNDims[i] := pNDims[i-1];
      pDynDepth[i] := pDynDepth[i-1];
      pElemRowLen[i] := pElemRowLen[i-1];
      pElemRowLo[i] := pElemRowLo[i-1]; pElemRowAi[i] := pElemRowAi[i-1]; pArrAi[i] := pArrAi[i-1];
      pElemDynDepth[i] := pElemDynDepth[i-1];
      { ...the same family, and at this site also the DEFAULTS and ptypesStrCap,
        which the twin loop above already shifts. The default arrays carry
        their own bug reference there (bug-pascal-method-default-param-self-shift);
        this is the sibling arm that fix did not reach. }
      pFixedLen[i] := pFixedLen[i-1];
      pFixedLo[i] := pFixedLo[i-1];
      ptypesFileRecSize[i] := ptypesFileRecSize[i-1];
      ptypesFileElemTk[i] := ptypesFileElemTk[i-1];
      ptypesPtrArr[i] := ptypesPtrArr[i-1]; ptypesPtrStr[i] := ptypesPtrStr[i-1]; ptypesPtrLink[i] := ptypesPtrLink[i-1];
      ptypesStrCap[i] := ptypesStrCap[i-1];
      pdefault[i] := pdefault[i-1];
      pdefaultval[i] := pdefaultval[i-1];
      pdefaultisstr[i] := pdefaultisstr[i-1];
      pdefaultisfloat[i] := pdefaultisfloat[i-1];
      pdefaultisset[i] := pdefaultisset[i-1];
      pdefaultsoff[i] := pdefaultsoff[i-1];
      pdefaultslen[i] := pdefaultslen[i-1];
      for pdi := 0 to MAX_ARR_DIMS - 1 do
      begin
        pDimLo[i * MAX_ARR_DIMS + pdi]   := pDimLo[(i-1) * MAX_ARR_DIMS + pdi];
        pDimSpan[i * MAX_ARR_DIMS + pdi] := pDimSpan[(i-1) * MAX_ARR_DIMS + pdi];
      end;
    end;
    pnames[0] := '__genself';
    pconst[0] := False;
    pout[0] := False;
    puntyped[0] := False; { ...nor an untyped one: Self always has a type }
    ptypes[0] := tyPointer;
    ptypesRec[0] := REC_NONE;
    ptypesAlias[0] := -1;   { not the first parameter's, which moved up }
    ptypesSem[0] := SEM_NONE;
    ptypesSub[0] := -1; ptypesBnd[0] := -1;
    ptypesPtrElemTk[0] := tyUnknown;
    ptypesPtrElemRec[0] := REC_NONE;
    ptypesPtrDepth[0] := 0;
    ptypesPtrBaseTk[0] := Ord(tyUnknown);
    ptypesPtrBaseRec[0] := REC_NONE;
    ptypesProcSig[0] := -1;
    parr[0]   := False;
    pbyref[0] := False;
    pNDims[0] := 0;
    pDynDepth[0] := 0;
    pElemRowLen[0] := 0;
    pElemRowLo[0] := 0; pElemRowAi[0] := 0; pArrAi[0] := 0;
    pElemDynDepth[0] := 0;
    pFixedLen[0] := 0;
    pFixedLo[0] := 0;
    ptypesFileRecSize[0] := 0;
    ptypesFileElemTk[0] := 0;
    ptypesPtrArr[0] := -1; ptypesPtrStr[0] := 0; ptypesPtrLink[0] := -1;
    ptypesStrCap[0] := 0;
    pdefaultisstr[0] := False;
    pdefaultisfloat[0] := False;
    pdefaultisset[0] := False;
    pdefaultsoff[0] := 0;
    pdefaultslen[0] := 0;
    nparams := nparams + 1;
    retType := tyBoolean;
  end;

  { (A routine named LoadFile used to have its body SKIPPED here and was never
    registered, a leftover from when the intrinsic had a source placeholder.
    Nothing declares one any more; a user's own LoadFile is an ordinary routine
    and wins over the intrinsic at the call, see the statement arm.
    bug-p-a-standalone-test-harness-with-string-consts-does-not-compile-under-pxx) }

  { Forward / interface declaration, or the declaration pre-scan pass. In all
    three cases the routine's signature is registered without emitting a body.
    During the pre-scan (PreScanPass) the body tokens are then skipped so the
    top-level walk continues; a method (methOwnerCi >= 0) is left to the body
    pass — it resolves through its class method table, not by name. }
  if (CurTok.Kind = tkForward) or InInterface or PreScanPass then
  begin
    preScanBody := PreScanPass and (CurTok.Kind <> tkForward);
    if CurTok.Kind = tkForward then
    begin
      Next; Eat(tkSemicolon);
      { `forward; overload;`: the directives in the other order }
      while (CurTok.Kind = tkOverload) and (TokPos < TokCount) and (Tokens[TokPos].Kind = tkSemicolon) do
      begin
        Next; Eat(tkSemicolon);
      end;
    end;
    if (not PreScanPass) or (methOwnerCi < 0) then
    begin
      if methOwnerCi >= 0 then SigNoSelf := Ord(implNoSelf);
      SigArrOn := True;
      for i := 0 to nparams - 1 do
        if i < MAX_PROC_PARAMS then SigArrAi[i] := pArrAi[i];
      procIdx := FindProcOverloadRec(name, nparams, ptypes, ptypesRec, ptypesStrElemTk, ptypesPtrElemTk, ptypesPtrElemRec, parr, pbyref, ptypesAlias, pDynDepth, pElemDynDepth);
      if procIdx < 0 then
      begin
        if StrictOverload and (FindProc(name) >= 0) and not DialectIsPxx then
        begin
          { --strict-overload polices code that is NOT written in the pxx dialect:
            the user's own program, and external units like Synapse or fgl. Our
            own RTL and builtins declare `{$MODE PXX}` and are exempt, because
            they use undirectived overloads by design (override/overload freely —
            a first-class feature) and a command-line flag has no business
            re-judging already-written library code.

            This used to read `CurrentUnitIdx < 0`, i.e. "the main program", which
            exempted EVERY unit — ours and Synapse's alike — and policed only the
            one file that is not FPC code. Backwards for a parity flag: Synapse IS
            what --strict-fpc exists to check. An UNMARKED unit is policed, so the
            flag cannot go quietly weaker as the tree grows. }
          if not declOverload then Error('overloaded routine requires overload directive');
          if HasNonOverloadProc(name) then Error('all overloaded routines require overload directive');
        end;
        procIdx := RegisterProc(name, isFunc, retType, nparams, pnames, ptypes);
        { require-forward visibility stamp: only MAIN-program top-level headers
          registered by the pre-scan (or an explicit `forward;`) get a source
          position. Interface sections, units, methods, builtins and nested
          routines keep 0 = always visible — FPC's four visibility rules.
          Appended-unit tokens sit at HIGHER SOffsets than the program's, so
          stamping them would wrongly hide uses-imported routines. }
        if (not InInterface) and (CurrentUnitIdx < 0) then
          ProcHdrTok[procIdx] := hdrStartSOff;
        ProcRetRecId[procIdx] := retRecId;
      ProcRetProcSig[procIdx] := retProcSig;
        ProcOverloadDirective[procIdx] := declOverload;
        Procs[procIdx].BodyAddr := -1;
        for i := 0 to nparams-1 do
        begin
          Procs[procIdx].Params[i].IsArray := parr[i];
          { a record that travels by address says so from its header on: a call
            above the body handed `nil` or a method pointer over as a value.
            bug-p-a-call-above-the-body-passes-a-method-pointer-by-value }
          Procs[procIdx].Params[i].IsRef := pbyref[i] or ParamGoesByAddress(ptypes[i], ptypesRec[i], parr[i]);
          { THE DURABLE PARAM ROW (copy 2 of 3 -- canonical note is at the body
            path's copy; search that phrase). Persist the param metadata the
            call-site lowering reads, so a call made BEFORE the body is parsed
            (e.g. a lifted nested routine, whose definition is deferred to top
            level) lowers identically to one after. Without ProcParamDynDepth a
            `var dyn-array` arg passes the handle value instead of &slot →
            SetLength corrupts memory. }
          if i < MAX_PROC_PARAMS then
          begin
            if pDynDepth[i] > 0 then ProcParamDynDepth[procIdx * MAX_PROC_PARAMS + i] := pDynDepth[i];
            ProcParamIsConst[procIdx * MAX_PROC_PARAMS + i] := pconst[i];
            ProcParamExplicitByRef[procIdx * MAX_PROC_PARAMS + i] := pbyref[i];
            ProcParamUntyped[procIdx * MAX_PROC_PARAMS + i] := puntyped[i];
            { Write-only-TRUE, adopted from the body path's copy, which carries
              the reason: a method or forward BODY repeats the parameter list
              WITHOUT the defaults (FPC style -- they live in the class or
              interface declaration), and a plain copy clears what the
              declaration recorded. This path copied plainly. }
            if pdefault[i] then
            begin
              ProcParamHasDefault[procIdx * MAX_PROC_PARAMS + i] := True;
              ProcParamDefaultVal[procIdx * MAX_PROC_PARAMS + i] := pdefaultval[i];
              ProcParamDefaultIsStr[procIdx * MAX_PROC_PARAMS + i] := pdefaultisstr[i];
              ProcParamDefaultIsFloat[procIdx * MAX_PROC_PARAMS + i] := pdefaultisfloat[i];
              ProcParamDefaultIsSet[procIdx * MAX_PROC_PARAMS + i] := pdefaultisset[i];
              ProcParamDefaultSOff[procIdx * MAX_PROC_PARAMS + i] := pdefaultsoff[i];
              ProcParamDefaultSLen[procIdx * MAX_PROC_PARAMS + i] := pdefaultslen[i];
            end;
            ProcParamElemRowLen[procIdx * MAX_PROC_PARAMS + i] := pElemRowLen[i];
            ProcParamFixedArr[procIdx * MAX_PROC_PARAMS + i] := parr[i] and (pFixedLen[i] > 0) and (pDynDepth[i] = 0);
            if i < MAX_PROC_PARAMS then ProcParamArrAi[procIdx * MAX_PROC_PARAMS + i] := pArrAi[i];
            ProcParamElemRowLo[procIdx * MAX_PROC_PARAMS + i] := pElemRowLo[i];
            ProcParamElemDynDepth[procIdx * MAX_PROC_PARAMS + i] := pElemDynDepth[i];
            if (ptypes[i] = tyClass) or (ptypes[i] = tyRecord) then
              ProcParamRecId[procIdx * MAX_PROC_PARAMS + i] := ptypesRec[i];
            if ptypes[i] = tySet then
              begin ProcParamSetEnumId[procIdx * MAX_PROC_PARAMS + i] := ptypesSetEnum[i]; ProcParamSetElemTk[procIdx * MAX_PROC_PARAMS + i] := ptypesSetElemTk[i]; end;
              ProcParamAliasIdx[procIdx * MAX_PROC_PARAMS + i] := ptypesAlias[i];
              ProcParamSemId[procIdx * MAX_PROC_PARAMS + i] := ptypesSem[i];
              ProcParamSubAi[procIdx * MAX_PROC_PARAMS + i] := ptypesSub[i];
            if ptypes[i] = tyAnsiString then
              ProcParamStrElemTk[procIdx * MAX_PROC_PARAMS + i] := ptypesStrElemTk[i];
            { The capacity twin of the width above, and NOT under that `if`: the width
              question is about tyAnsiString and this one is about the FROZEN kinds, so
              guarding it on tyAnsiString would record nothing for every string[N]
              there is. Written flat and dedented so the scope is visible -- the line
              above it ends its own `if`, and this file already has one line (the
              AliasIdx write under the tySet test) that reads as guarded and is not.
              ptypesStrCap is 0 for anything that is not a frozen string, so the write
              is unconditional by construction. defs.inc says why the N cannot be read
              back off the param SYMBOL. }
            ProcParamStrCap[procIdx * MAX_PROC_PARAMS + i] := ptypesStrCap[i];
            { The six columns this path did NOT write, the pointee among them.
              The ticket predicted this path was benign "because the body fills
              it in later" -- measured FALSE on 2026-08-30, because "later" is
              after any caller parsed in between:

                procedure g(p: PInteger); forward;
                procedure caller; begin g(someObject); end;   { parsed FIRST }
                procedure g(p: PInteger); begin end;

              compiled clean; FPC rejects it at the call. A forward declaration
              exists precisely so that something may be parsed between it and
              the body, so "the body fills it in later" is the one assumption
              this path may not make. }
            if ptypes[i] = tyPointer then
            begin
              ProcParamPtrElemTk[procIdx * MAX_PROC_PARAMS + i] := Ord(ptypesPtrElemTk[i]);
              ProcParamPtrElemRec[procIdx * MAX_PROC_PARAMS + i] := ptypesPtrElemRec[i];
            end;
            ProcParamProcSig[procIdx * MAX_PROC_PARAMS + i] := ptypesProcSig[i];
          end;
        end;
      end
      else if declOverload then
        ProcOverloadDirective[procIdx] := True;
      if declFlexColumn then ProcFlexColumn[procIdx] := True;
      ProcRetRecId[procIdx] := retRecId;
      ProcRetProcSig[procIdx] := retProcSig;
      ProcRetIsDynArray[procIdx] := retIsDynArr;
      ProcRetDynDepth[procIdx] := retDynDepth;
  ProcRetFixedArrBytes[procIdx] := retFixedArrBytes;
  ProcRetArrAi[procIdx] := retArrAi;
      ProcRetElemTk[procIdx] := retElemTk;
      ProcRetSetEnumId[procIdx] := retSetEnumId;  ProcRetSetElemTk[procIdx] := retSetElemTk;
      ProcRetElemRec[procIdx] := retElemRec;
      ProcRetPtrElemTk[procIdx] := retPtrElemTk;
      ProcRetPtrAlias[procIdx] := retPtrAlias;
      ProcRetPtrElemStrTk[procIdx] := retPtrStrElemTk;
      ProcRetStrElemTk[procIdx] := retStrElemTk;
      ProcRetStrCap[procIdx] := retStrCap;
      ProcRetSemId[procIdx] := retSem;
      if retSubAi >= 0 then ProcRetSubAi[procIdx] := retSubAi;
      ProcRetPtrElemRec[procIdx] := retPtrElemRec;
      ProcRetPtrDepth[procIdx] := retPtrDepth;
      ProcRetPtrBaseTk[procIdx] := retPtrBaseTk;
      ProcRetPtrBaseRec[procIdx] := retPtrBaseRec;
      if retIsDynArr then Procs[procIdx].RetType := tyPointer; { 8-byte heap handle ABI }
    end;
    { A call above the body has to know the convention: it put a Double in an
      integer register for a body that read xmm0.
      bug-p-a-cdecl-routine-called-above-its-body-gets-wrong-arguments }
    if sawCdecl and TargetSelectsCdecl and (methOwnerCi < 0) then
    begin
      ProcCdecl[procIdx] := True;
      NoteCdeclConstRecs(procIdx, cdeclTok);
      SetCdeclRecParams(procIdx);
    end;
    { EVERYTHING BELOW THIS EXIT IS SKIPPED IN THE PRE-SCAN, AND FOR A METHOD
      THAT INCLUDES THE CALLING-CONVENTION FLAGS. `sawCdecl` is read above, but
      ProcCdecl (and ProcIram, ProcIsInterrupt) are only ASSIGNED further down,
      on the body pass. So after declaration pass 1 a method still reads as
      non-cdecl -- not "unknown", but the wrong answer, silently.

      This is not a bug to fix by hoisting the assignment: the pre-scan
      deliberately registers a signature and nothing else. It is a fact anyone
      writing a pass-1 check has to know, because the failure mode does not
      look like one. Measured 2026-09-04: `exports` validation placed after
      pass 1 rejected EVERY exported routine as not-`cdecl`, including ones the
      object writer went on to export correctly under exactly the predicate the
      check was meant to agree with -- a check contradicting its own backend,
      with no crash and no diagnostic anywhere near the cause.
      Ask a routine's convention after pass 2, as ValidateExports does.
      feature-p-a-pascal-library-unit-does-not-parse }
    if preScanBody then
    begin
      if methOwnerCi < 0 then PreScanProc := procIdx;
      PreScanSkipRoutineBody;
    end;
    MethImplOwnerCi := savedMIO;
    if liftIdx >= 0 then
    begin
      CurrentUnitIdx := liftUnitWas;
      SpecBodyHostUnitIdx := liftHostWas;
    end;
    Exit;
  end;

  { Register or resolve }
  if methOwnerCi >= 0 then SigNoSelf := Ord(implNoSelf);
  SigArrOn := True;
  for i := 0 to nparams - 1 do
    if i < MAX_PROC_PARAMS then SigArrAi[i] := pArrAi[i];
  procIdx := FindProcOverloadRec(name, nparams, ptypes, ptypesRec, ptypesStrElemTk, ptypesPtrElemTk, ptypesPtrElemRec, parr, pbyref, ptypesAlias, pDynDepth, pElemDynDepth);
  if procIdx < 0 then
  begin
    if StrictOverload and (FindProc(name) >= 0) then
    begin
      if not declOverload then Error('overloaded routine requires overload directive');
      if HasNonOverloadProc(name) then Error('all overloaded routines require overload directive');
    end;
    procIdx := RegisterProc(name, isFunc, retType, nparams, pnames, ptypes);
    ProcOverloadDirective[procIdx] := declOverload;
  end
  else if declOverload then
    ProcOverloadDirective[procIdx] := True;
  if declFlexColumn then ProcFlexColumn[procIdx] := True;
  if implNoSelf then ProcNoSelf[procIdx] := True;
  ProcRetRecId[procIdx] := retRecId;
      ProcRetProcSig[procIdx] := retProcSig;
  ProcRetIsDynArray[procIdx] := retIsDynArr;
  ProcRetDynDepth[procIdx] := retDynDepth;
  ProcRetFixedArrBytes[procIdx] := retFixedArrBytes;
  ProcRetArrAi[procIdx] := retArrAi;
  ProcRetElemTk[procIdx] := retElemTk;
  ProcRetSetEnumId[procIdx] := retSetEnumId;  ProcRetSetElemTk[procIdx] := retSetElemTk;
  ProcRetElemRec[procIdx] := retElemRec;
  ProcRetPtrElemTk[procIdx] := retPtrElemTk;
  ProcRetPtrAlias[procIdx] := retPtrAlias;
  ProcRetPtrElemStrTk[procIdx] := retPtrStrElemTk;
  ProcRetStrElemTk[procIdx] := retStrElemTk;
  ProcRetStrCap[procIdx] := retStrCap;
  ProcRetSemId[procIdx] := retSem;
  if retSubAi >= 0 then ProcRetSubAi[procIdx] := retSubAi;
  ProcRetPtrElemRec[procIdx] := retPtrElemRec;
  ProcRetPtrDepth[procIdx] := retPtrDepth;
  ProcRetPtrBaseTk[procIdx] := retPtrBaseTk;
  ProcRetPtrBaseRec[procIdx] := retPtrBaseRec;
  ProcIsAsync[procIdx] := isAsync;
  ProcIsGenerator[procIdx] := isGenerator;
  ProcIsStackless[procIdx] := isStackless;
  { `cdecl;` on a BODIED proc SELECTS the convention on x86-64 rather than being
    documentation: the body gets a genuine SysV prologue (the ProcCdecl arm of
    EmitParamSpillsForTarget) and every direct call site already marshals SysV
    (ir_codegen.inc IR_CALL, `ProcExternal or ProcCdecl`), so the two agree and
    @-taking it as a `cdecl` function pointer is sound.
    feature-cdecl-bodied-sysv-prologue

    ONLY the targets that actually HAVE a C-convention prologue arm: x86-64,
    aarch64, arm32 and i386. This list grew one target at a time and the order
    mattered: the arm landed and was proven FIRST, and only then did that
    target join this condition. Setting the flag on a target with no arm would
    be actively wrong -- it would give that target no C prologue, and only make
    its direct calls marshal a convention its prologue does not read.

    RISCV32 and XTENSA joined when struct results and parameters started to
    follow C there (C32RecRet, ProcRecParamIsC); in all else their ordinary
    convention is the C one.
    Note aarch64 needed MORE than x86-64 did, so do not assume the next target
    is free either: x86-64's direct-call site already switched on
    `ProcExternal or ProcCdecl`, so its call side came matched for nothing,
    while aarch64 needed that switch added at ir_codegen_aarch64.inc's IR_CALL
    and needed a prologue arm written from the external path's classification
    (cparser.inc's aarch64 spill is POSITIONAL and was no use as a model).
    bug-a-the-cdecl-soundness-reject-still-has-its-argument-shaped-door-on-four-targets }
  if sawCdecl and TargetSelectsCdecl then
    if methOwnerCi < 0 then
    begin
      ProcCdecl[procIdx] := True;
      NoteCdeclConstRecs(procIdx, cdeclTok);
    end
    { a method's declaration decides (MarkCdeclMethod): calls are compiled from it }
    else if (not ProcCdecl[procIdx]) and not MethodKeepsOwnConvention(procIdx) then
      Error('the calling convention of ' + name + ' differs from its declaration: put cdecl there too');
  { set, never cleared: a forward declaration may carry it and the body not }
  { and its body takes SysV (ProcCdecl), which is what the adapter calls:
    pxx's internal convention does not put a float in xmm }
  if sawStdcall and (TargetKernel = KERNEL_WINDOWS) then
  begin
    ProcWinCb[procIdx] := True;
    if TargetSelectsCdecl then ProcCdecl[procIdx] := True;
  end;
  if isInterrupt and (TargetArch <> TARGET_RISCV32) and (TargetArch <> TARGET_XTENSA) then
    Error('interrupt directive: raw hardware-vector codegen implemented for riscv32 (esp32c3) and xtensa Call0 (esp32s3) only. Use `iram;` for an IDF-registered ISR.');
  if isInterrupt and (TargetArch = TARGET_XTENSA) and (XtensaABI = XTENSA_ABI_WINDOWED) then
    Error('interrupt directive on xtensa requires Call0 (build with --xtensa-abi=call0, or --esp-profile=bare). A windowed raw-vector ISR is out of scope by design: bare-metal cannot boot windowed, and under IDF you do not install a raw vector -- register a normal callback via esp_intr_alloc and mark it `iram;` (FreeRTOS spills the windows for you). See devdocs/progress/done/feature-esp32-isr-iram.');
  { `iram;` places the body in .iram1.text on ESP; on other targets (e.g. the
    x86-64 oracle build of a shared test) it is an accepted no-op. }
  ProcIram[procIdx] := isIram and ((TargetArch = TARGET_XTENSA) or (TargetArch = TARGET_RISCV32));
  ProcIsInterrupt[procIdx] := isInterrupt;
  if isStackless then
  begin
    ProcGenElemTk[procIdx] := IntToTypeKind(declElemTk);
    if IntToTypeKind(declElemTk) = tyRecord then
      ProcGenElemRec[procIdx] := retRecId
    else
      ProcGenElemRec[procIdx] := REC_NONE;
    ProcGenParamCnt[procIdx] := nparams - 1;   { exclude the injected __genself }
    { STACKLESS: bounded by the step call's width, not by CoAlloc's packing }
    if (nparams - 1) > SL_MAX_PARAMS then
      Error('stackless generator: at most ' + AIntToStr(SL_MAX_PARAMS)
            + ' parameters in v1');
  end
  else if isGenerator and (nparams > CO_MAX_PARAMS) then
    Error('generator: at most 4 parameters in v1');
  if retIsDynArr then Procs[procIdx].RetType := tyPointer; { 8-byte heap handle ABI }

  { REDEFINITION: a second body for a routine that already has one, declared in
    the SAME scope. Silently accepted until now, and the second body simply won
    -- except for calls placed BETWEEN the two, which bound to the first, so two
    identical call sites called different routines
    (bug-a-duplicate-definition-silently-accepted).

    It is a warning rather than an error deliberately: `write` grew a hardcoded
    version, then a builtin, and nothing ever rejected the leftover, so there may
    be duplicates in the tree that a hard error would turn into a broken build.
    Promote it once the tree is known clean (-Werror already promotes it).

    Both conditions matter and neither is optional:

      BodyAddr >= 0   -- the existing entry already has a BODY. A `forward`
                         declaration leaves it at -1, so forward+implementation
                         (the normal, legal pairing) does not warn.

      not CProcHasLocalDef -- the earlier body must not have come from the C
                         frontend. crtl deliberately overrides Pascal builtins
                         (malloc, memcpy, strtod, ...) with C versions of the
                         same name, which is design, not duplication.

      same ProcUnitIdx -- SHADOWING IS LEGAL AND MUST STAY SILENT. FPC accepts a
                         program routine shadowing a builtin or a used unit's,
                         and accepts two units exporting the same name (the last
                         `uses` wins). Only a duplicate within one scope is the
                         mistake; -1 is the main program, >= 0 a unit.

    Only reached when FindProcOverloadRec matched an IDENTICAL signature, so a
    genuine overload -- different parameter types -- never lands here. That is
    also why --strict-overload cannot catch this case: its check sits under
    `if procIdx < 0`, which a duplicate never satisfies. }
  { bug-p-a-second-routine-with-the-same-parameters-is-accepted }
  if (Procs[procIdx].BodyAddr >= 0) and PasSourceNow and (not PyExprMode) and (methOwnerCi < 0) and
     (liftIdx < 0) and (nparams = Procs[procIdx].ParamCount) and (ProcUnitIdx[procIdx] = CurrentUnitIdx) and
     (not ProcExternal[procIdx]) and CaseEqual(Procs[procIdx].Name, name) and
     not OverloadsBySameTypes(name) then
    Error('routine ' + name + ' has a body already: overloaded routines need different parameters');
  if (Procs[procIdx].BodyAddr >= 0) and (not CProcHasLocalDef[procIdx])
     and (ProcUnitIdx[procIdx] = CurrentUnitIdx) then
    Warn('duplicate definition of ''' + Procs[procIdx].Name
      + ''' with the same parameter types; the later body wins, but calls '
      + 'written between the two bind to the earlier one');

  SetProcBodyAddrHere(procIdx);
  if DebugTrace then writeln('PROC ', Procs[procIdx].Name, ' @', CodeLen);
  for i := 0 to nparams-1 do
  begin
    Procs[procIdx].Params[i].IsArray := parr[i];
    Procs[procIdx].Params[i].IsRef := pbyref[i];
    if i < MAX_PROC_PARAMS then
    begin
      ProcParamRecId[procIdx * MAX_PROC_PARAMS + i] := ptypesRec[i];
      ProcParamExplicitByRef[procIdx * MAX_PROC_PARAMS + i] := pbyref[i];
    end;
  end;
  if ProcCdecl[procIdx] and ((methOwnerCi < 0) or ProcCRecParams[procIdx]) then SetCdeclRecParams(procIdx);

  { Save scope }
  savedSC := SymCount;
  savedFS := FrameSize;
  LocalInitCount := 0;   { routine-local typed-const initializers, flushed in the prologue }
  savedGLC := GotoLabelCount;
  savedGFC := GotoFixupCount;
  savedProcCleanupFrameActive := ProcExceptionCleanupFrameActive;
  ProcExceptionCleanupFrameActive := False;
  { Same save/restore discipline as the flag above, and for the same reason: a
    nested proc's body is parsed and lowered DURING the outer proc's parse, so
    without this its late-gate answer would be read as the outer proc's. }
  savedCleanupFrameWanted := ProcCleanupFrameWanted;
  savedCleanupFrameLateArmed := ProcCleanupFrameLateArmed;
  savedCleanupFrameLatePatch := ProcCleanupFrameLatePatch;
  ProcCleanupFrameWanted := False;
  ProcCleanupFrameLateArmed := False;
  savedGLB := GotoLabelBase;
  GotoLabelBase := GotoLabelCount;   { this routine's labels start here; the
    enclosing scope's stay put. Resetting the COUNT to 0 restored the count on
    exit but not the slot CONTENTS, so a routine's labels overwrote the
    program's. }
  GotoFixupCount := 0;
  for j := GotoLabelBase to MAX_GOTO_LABELS - 1 do GotoLabelIRId[j] := -1;
  FrameSize := 0;
  CurProc := procIdx;
  if liftIdx >= 0 then
    if LiftMethCls[liftIdx] >= REC_UCLASS_BASE then CurMethClass := LiftMethCls[liftIdx];
  if declInline then ProcInline[procIdx] := True;
  { Decl-order gating: this body may only see globals declared before its header
    (TokPos is now in this routine's header). FindSym hides later globals. We key
    on the header token's SOffset (its immutable char-pool position, monotonic in
    lex/source order) rather than the token INDEX: pass-2 nested-routine excisions
    and generic inserts renumber token indices (and shift the DeclItem spans that
    drive this TokPos) but never move a token's SOffset, so a token-index horizon
    drifted out of sync with the globals' recorded positions and falsely hid a
    top-of-file global in a late include (bug-impl-prescan-late-include-var-section).
    SOffset is stable under those edits, so decl-order stays correct with no
    per-edit fixups. }
  savedVisVarSeq := CurBodyHdrTok;
  if TokPos < TokCount then CurBodyHdrTok := Tokens[TokPos].SOffset
  else CurBodyHdrTok := $7FFFFFFF;
  HideRankValid := False;
  Procs[procIdx].ScopeBase := SymCount;

  { Set method context before allocating params }
  if methOwnerCi >= 0 then
  begin
    { overloads: bind THIS signature's entry (the decl registered one proc per
      signature), falling back to the name match for a not-yet-declared method }
    mmi := FindUMethByProc(methOwnerCi, procIdx);
    if mmi < 0 then
    begin
      mmi := FindUMeth(methOwnerCi, methName);
      { ...but the name match is the FIRST entry with that name, so for an OVERLOADED
        method it is almost certainly a DIFFERENT overload -- and binding this body to it
        OVERWRITES that overload's proc. fpjson's TJSONArray declares Insert(Index) plus
        ten Insert(Index, ...) overloads; each two-arg body that failed the by-proc lookup
        landed on the one-arg entry and clobbered it, so `J.Insert(0)` could no longer find
        a one-argument Insert and the arity search fell through to a two-arg one --
        "expected ," at the closing paren.

        Only reuse a name match whose bound proc has THIS signature's arity; otherwise
        register a fresh entry rather than destroying someone else's. (An impl whose
        signature fails to match its declaration is the deeper defect -- that is what makes
        FindUMethByProc miss in the first place -- and is filed separately as
        bug-pascal-overload-impl-decl-signature-match.) }
      if (mmi >= 0) and (UMthProc_[mmi] >= 0) and
         (Procs[UMthProc_[mmi]].ParamCount <> Procs[procIdx].ParamCount) then
        mmi := -1;
    end;
    if mmi >= 0 then
    begin
      UMthProc_[mmi] := procIdx;
    end
    else
    begin
      AddUMeth(methOwnerCi, methSNOff, methSNLen, procIdx);
      mmi := UMthCount - 1;
    end;

    if not UMthIsStatic[mmi] then
      CurSelfClass := methOwnerRec;
    CurMethClass := methOwnerRec;

    { Inside a CLASS HELPER's method, Self IS the extended instance, so an
      unqualified name binds to the extended class's members — `Tag + '2'`
      inside TThingHelper.Tag2 reaches TThing.Tag (class-helper-inherited in
      fpc_diff_probe). CurSelfClass is the rec the bare-name lookups search, so
      it is the extended class here, not the helper row. A helper's own sibling
      member still resolves through the qualified `Self.X`, which the class
      helper redirect (ClassHelperRecFor) sends back to the helper. }
    { The same holds for a `record helper for` a USER RECORD: bare `X` inside
      TPointHelper.MoveBy is TPoint's X, and without this it answered
      "undefined variable (X)" while `Self.X` compiled. }
    if (methOwnerCi >= 0) and (not UMthIsStatic[mmi]) and
       ((UClsHelperTk[methOwnerCi] = Ord(tyClass)) or
        ((UClsHelperTk[methOwnerCi] = Ord(tyRecord)) and
         (UClsHelperRec[methOwnerCi] >= REC_UCLASS_BASE))) then
      CurSelfClass := UClsHelperRec[methOwnerCi];

    if UMthVirSlot[mmi] >= 0 then
    begin
      slot := UMthVirSlot[mmi];
      AddMethodFix(UClsVMTOffset[methOwnerCi] + slot * 8, VmtSlotTarget(methOwnerCi, slot, procIdx), MFK_VMT);

      { PROPAGATE INTO SUBCLASSES THAT INHERIT THIS SLOT -- AND ONLY THOSE.
        A subclass with no override of its own must get this body in its slot,
        which is what this loop is for. A subclass that DOES override must not,
        and the unconditional form overwrote it: the fixups are applied in the
        order they are recorded, so whichever body is parsed LAST wins the slot.
        With the base implemented after the override -- an ordering nothing in
        Pascal forbids and fpc compiles correctly -- the parent's body landed on
        top of the child's and the override became unreachable, including
        through a direct `TDer(o).Say`. Silent: no diagnostic, and the program
        runs and prints the base's answer.

        The question is not "is otherCi below methOwnerCi" but "is methOwnerCi
        the class otherCi actually INHERITS this slot from", which differs the
        moment anything sits in between: for A -> B -> C with B overriding, C
        takes B's body and not A's, so IsSubclassOf(C, A) is true and the
        propagation is still wrong.
        bug-p-an-override-implemented-before-its-base-loses-its-vmt-slot }
      for otherCi := 0 to UClsCount-1 do
      begin
        if IsSubclassOf(otherCi, methOwnerCi) and
           (DeclaringClassForSlot(otherCi, slot) = methOwnerCi) then
        begin
          AddMethodFix(UClsVMTOffset[otherCi] + slot * 8, VmtSlotTarget(otherCi, slot, procIdx), MFK_VMT);
        end;
      end;
    end;
  end;

  { Allocate param slots }
  { these two still describe the result type, for AllocVar('Result') below }
  retPtrArrAi := LastTypePointerElemArrAi; retPtrStrCap := LastTypePointerStrCap;
  retPtrLink := LastTypePointerElemAlias;
  retTypeRec := LastTypeRecId;
  if nparams > capAt then Error('nested routine: too many parameters and captured variables');
  for i := 0 to MAX_PROC_PARAMS-1 do
  if (i < nparams) or (i >= capAt) then
  begin
    LastTypePointerElemArrAi := ptypesPtrArr[i];
    LastTypePointerStrCap := ptypesPtrStr[i];
    LastTypePointerElemAlias := ptypesPtrLink[i];
    LastTypeRecId := ptypesRec[i];   { sizes the slot of a record: a method pointer before a TObject got 4 bytes }
    { its own bounds, not those of the type read last: that is the result's
      bug-p-a-parameter-has-the-bounds-of-the-functions-result }
    LastTypeIsSub := ptypesBnd[i] <> -1;
    if ptypesBnd[i] < -1 then     { a capture: those of the variable }
    begin
      LastTypeIsSub := LiftCapIsSub[-2 - ptypesBnd[i]];
      LastTypeSubLo := LiftCapSubLo[-2 - ptypesBnd[i]];
      LastTypeSubHi := LiftCapSubHi[-2 - ptypesBnd[i]];
    end
    else if LastTypeIsSub then
    begin
      LastTypeSubLo := AliasSubLo[ptypesBnd[i]];
      LastTypeSubHi := AliasSubHi[ptypesBnd[i]];
    end;
    if ProcRecParamIsC(procIdx, i) then LastTypeRecId := ptypesRec[i];   { it sizes the slot }
    idx := AllocParam(pnames[i], ptypes[i], pbyref[i] and not ProcRecParamIsC(procIdx, i), parr[i]);
    LastTypeIsSub := False;
    Procs[procIdx].Params[i].SymIdx := idx;
    { AllocParam set SymStrCap from LastTypeStrCap, which by now describes the
      LAST parameter parsed rather than this one. Overwrite it with the value
      captured in the parse loop, where the window was valid. Only when this
      parameter actually declared one: 0 means "not a frozen string" and must
      not overwrite anything AllocParam did for another kind. }
    if ptypesStrCap[i] > 0 then SymStrCap[idx] := ptypesStrCap[i];
    { Same overwrite, same window argument, for a `var f: TIntFile` parameter:
      without it the width on the parameter symbol is the last parameter's and
      `Read(f, r)` inside the body checks against the wrong element size. }
    if ptypesFileRecSize[i] > 0 then
    begin
      SymFileRecSize[idx] := ptypesFileRecSize[i];
      SymFileElemTk[idx] := ptypesFileElemTk[i];
    end;
    { A set param is a set-typed value inside the body — the same stamp the
      var-decl site makes (pasparser_decl.inc, the `VDTk = tySet` arm), so
      `for x in p` can find the element range there too. ptypesSetEnum was
      already captured but only ever went to ProcParamSetEnumId, which the
      CALLER reads to check arguments; nothing wrote the parameter's own symbol,
      and the for-in reader reads the symbol. All four columns, because
      `set of Char` and `set of 1..9` carry no enum id. }
    if ptypesSetElemTk[i] <> 0 then
    begin
      SymSetEnumId[idx] := ptypesSetEnum[i];
      SymSetElemTk[idx] := ptypesSetElemTk[i];
      SymSetElemLo[idx] := ptypesSetElemLo[i];
      SymSetElemHi[idx] := ptypesSetElemHi[i];
    end;
    { A param with an identity is a value with that identity INSIDE the body —
      the same stamp the var-decl sites make, so WriteLn(p) prints the member
      name there too and `not p` on a sized boolean is logical there too.
      SemEnumOf on the ELEMENT arm and not on the value arm, for the reason the
      var-decl sites give: SymElemEnumId has not been widened past enums, and a
      channel handed an identity from a family its readers do not know is how a
      set inherits its element's member names. }
    if SemKindMatches(ptypes[i], ptypesSem[i]) then
    begin
      if parr[i] then SymElemEnumId[idx] := ptypesSem[i]
      else SymSemId[idx] := ptypesSem[i];
    end;
    if (procIdx >= 0) and (i < MAX_PROC_PARAMS) then ProcParamIsConst[procIdx * MAX_PROC_PARAMS + i] := pconst[i];
    if (procIdx >= 0) and (i < MAX_PROC_PARAMS) then ProcParamExplicitByRef[procIdx * MAX_PROC_PARAMS + i] := pbyref[i];
    if (procIdx >= 0) and (i < MAX_PROC_PARAMS) then ProcParamUntyped[procIdx * MAX_PROC_PARAMS + i] := puntyped[i];
    { THE DURABLE PARAM ROW -- canonical note. The two other copies point here.

      Why the ProcParam* columns exist: a param SYMBOL is a local and its slot
      is RECYCLED across procs, so a CALLER doing overload matching or argument
      coercion cannot read a parameter's shape back off the symbol. It would not
      even read a stale value -- it reads whatever the next scope allocated
      there, and for the pointer column that is tyUnknown, the untyped-pointer
      sentinel, so the narrowing guard fails OPEN. defs.inc:2685 records the
      original reasoning at length.

      Why there are THREE copies and why that is the actual defect:
      ParseSubroutine registers params on three paths -- `external` (which then
      Exits), forward/interface, and this body pass where the param symbols are
      allocated. Each hand-copied its own overlapping-but-different subset.
      Measured 2026-08-30, BEFORE this widening: body wrote all ~20 columns,
      forward wrote 14, `external` wrote THREE. Three measured divergences from
      fpc 3.2.2 came out of that one asymmetry, in BOTH directions -- an
      external pointer param accepting a class (fails open), a forward pointer
      param accepting a class at a call parsed in between (fails open), and an
      external default argument being refused (fails closed). Counting the
      missing columns mattered more than fixing the one that was filed.

      All three copies are now complete, which closes the defects. The
      duplication itself is NOT closed: collapsing them into one nested
      PersistParamRow is written and blocked -- ParseSubroutine's ~21 staging
      arrays are fixed-size locals and the compiler refuses "capture of
      fixed-size array in a nested routine", while ParseSubroutine is
      re-entrant (pasparser_call.inc:272 calls it from an anonymous-method
      body) so they cannot become globals either. Both filed. UNTIL THAT LANDS:
      a column added here MUST be added to the other two copies. Search for
      "THE DURABLE PARAM ROW" to find them.

      Write-only-true: a method/forward body that repeats params WITHOUT the
      defaults (FPC style — defaults live in the class/interface decl) must not
      clear the decl's ProcParamHasDefault. RegisterProc initializes False. }
    if (procIdx >= 0) and (i < MAX_PROC_PARAMS) and pdefault[i] then ProcParamHasDefault[procIdx * MAX_PROC_PARAMS + i] := True;
    if (procIdx >= 0) and (i < MAX_PROC_PARAMS) and pdefault[i] then ProcParamDefaultVal[procIdx * MAX_PROC_PARAMS + i] := pdefaultval[i];
    if (procIdx >= 0) and (i < MAX_PROC_PARAMS) and pdefault[i] then ProcParamDefaultIsStr[procIdx * MAX_PROC_PARAMS + i] := pdefaultisstr[i];
    if (procIdx >= 0) and (i < MAX_PROC_PARAMS) and pdefault[i] then ProcParamDefaultIsFloat[procIdx * MAX_PROC_PARAMS + i] := pdefaultisfloat[i];
    if (procIdx >= 0) and (i < MAX_PROC_PARAMS) and pdefault[i] then ProcParamDefaultIsSet[procIdx * MAX_PROC_PARAMS + i] := pdefaultisset[i];
    if (procIdx >= 0) and (i < MAX_PROC_PARAMS) and pdefault[i] then ProcParamDefaultSOff[procIdx * MAX_PROC_PARAMS + i] := pdefaultsoff[i];
    if (procIdx >= 0) and (i < MAX_PROC_PARAMS) and pdefault[i] then ProcParamDefaultSLen[procIdx * MAX_PROC_PARAMS + i] := pdefaultslen[i];
    if pDynDepth[i] > 0 then
    begin
      { Named dynamic-array type param: a real dynamic array, NOT an open-array
        fat ptr. ArrLen = -1 routes SetLength to -102; SymDynDepth drives nested
        element typing. When var/out, the slot will hold &caller_slot (see the
        call-site lowering + the IsRef read-deref). }
      Syms[idx].ArrLen := -1;
      SymDynDepth[idx] := pDynDepth[i];
      if (procIdx >= 0) and (i < MAX_PROC_PARAMS) then ProcParamDynDepth[procIdx * MAX_PROC_PARAMS + i] := pDynDepth[i];
    end;
    if pNDims[i] >= 2 then
    begin
      SymArrNDims[idx] := pNDims[i];
      for pdi := 0 to pNDims[i] - 1 do
      begin
        SymArrDimLo[idx * MAX_ARR_DIMS + pdi]   := pDimLo[i * MAX_ARR_DIMS + pdi];
        SymArrDimSpan[idx * MAX_ARR_DIMS + pdi] := pDimSpan[i * MAX_ARR_DIMS + pdi];
      end;
    end;
    { Named FIXED 1-D array param: record its true element count, overriding
      AllocParam's open-array placeholder (ArrLen := 1000). The whole-array
      assign path sizes its IR_COPY_REC from ArrLen, so the placeholder made
      `r := tmp` (r a var param) copy 1000 elements over a 4-element array
      (bug-array-assign-to-var-param). Dyn-array params set ArrLen := -1 above
      and must not be touched. }
    { param sym SLOTS ARE REUSED across procs (see the RecName persistence
      note below) — an unwritten field keeps the previous proc's value, so
      the low bound must be RESET for every array param before the fixed
      override (a stale lo made an open-array-of-record method param index
      garbage — test_record_method_open_array_b334 caught it). }
    if parr[i] and (pDynDepth[i] = 0) then
      Syms[idx].ConstVal := 0;
    { open-array param with a fixed-array ROW element: stamp the row shape on
      the param sym (drives callee-side indexing/copy strides) and persist it
      on the proc (drives the call-site `[..]` ctor / static-array copy-in).
      Param sym slots are reused across procs, so ALWAYS write (0 clears). }
    SymDynElemRowLen[idx] := pElemRowLen[i];
    SymDynElemRowLo[idx]  := pElemRowLo[i];
    SymDynElemRowAi[idx]  := pElemRowAi[i];
    { open-array param whose ELEMENT is a named dynamic array: pointer-sized
      slots holding dyn handles. AllocParam cleared it, and param slots are
      reused across procs, so ALWAYS write (0 clears). }
    SymElemDynDepth[idx] := pElemDynDepth[i];
    if (procIdx >= 0) and (i < MAX_PROC_PARAMS) then
    begin
      ProcParamElemRowLen[procIdx * MAX_PROC_PARAMS + i] := pElemRowLen[i];
      ProcParamFixedArr[procIdx * MAX_PROC_PARAMS + i] := parr[i] and (pFixedLen[i] > 0) and (pDynDepth[i] = 0);
      if i < MAX_PROC_PARAMS then ProcParamArrAi[procIdx * MAX_PROC_PARAMS + i] := pArrAi[i];
      ProcParamElemRowLo[procIdx * MAX_PROC_PARAMS + i] := pElemRowLo[i];
      ProcParamElemDynDepth[procIdx * MAX_PROC_PARAMS + i] := pElemDynDepth[i];
      if ptypes[i] = tySet then
        begin ProcParamSetEnumId[procIdx * MAX_PROC_PARAMS + i] := ptypesSetEnum[i]; ProcParamSetElemTk[procIdx * MAX_PROC_PARAMS + i] := ptypesSetElemTk[i]; end;
        ProcParamAliasIdx[procIdx * MAX_PROC_PARAMS + i] := ptypesAlias[i];
        ProcParamSemId[procIdx * MAX_PROC_PARAMS + i] := ptypesSem[i];
        ProcParamSubAi[procIdx * MAX_PROC_PARAMS + i] := ptypesSub[i];
      if ptypes[i] = tyAnsiString then
        ProcParamStrElemTk[procIdx * MAX_PROC_PARAMS + i] := ptypesStrElemTk[i];
      { The capacity twin of the width above, and NOT under that `if`: the width
        question is about tyAnsiString and this one is about the FROZEN kinds, so
        guarding it on tyAnsiString would record nothing for every string[N]
        there is. Written flat and dedented so the scope is visible -- the line
        above it ends its own `if`, and this file already has one line (the
        AliasIdx write under the tySet test) that reads as guarded and is not.
        ptypesStrCap is 0 for anything that is not a frozen string, so the write
        is unconditional by construction. defs.inc says why the N cannot be read
        back off the param SYMBOL. }
      ProcParamStrCap[procIdx * MAX_PROC_PARAMS + i] := ptypesStrCap[i];
    end;
    { The SYMBOL needs the width too, for a different reader than the durable
      column above: that one answers a CALLER, this answers the callee's own
      body, where ASTStrElemTkOf resolves a string parameter through its
      AN_IDENT arm. AllocParam cannot do it -- it stamps ElemType := tk and has
      no valid LastTypeStrElemTk to read, because a param's type is parsed long
      before its symbol is allocated and the channel's window (defs.inc) closed
      with the ParseTypeKind that set it. The staged value is the only live copy
      here, which is what the staging array is for.

      NOT FOR AN ARRAY PARAM, and this is the whole subtlety: `ptypes[i]` for an
      array param is the ELEMENT kind, so `array of AnsiString` reaches this
      line with ptypes[i] = tyAnsiString exactly as a scalar string does -- and
      for an array, Syms[].ElemType legitimately IS the element kind
      (tyAnsiString), which every backend's dyn-array arm reads to pick an
      8-byte managed stride. Overwriting it with tyChar retyped the elements to
      a 1-byte char and the compiler stopped reproducing itself: MEASURED as a
      self-host fixedpoint failure (no convergence after 4 rounds), not
      predicted. An array of managed strings keeps its ELEMENTS' width in
      SymStrElemTk instead -- that is what 6b's carrier is for, and the same
      IsArray split defs.inc:2502 already documents. }
    if (ptypes[i] = tyAnsiString) and (not parr[i]) and (pDynDepth[i] = 0) then
      Syms[idx].ElemType := IntToTypeKind(ptypesStrElemTk[i]);
    { the symbol is made after the result's type was read, and took its record:
      `path.Length` in a function returning a class looked for a member of that
      class  bug-p-a-parameter-of-a-function-returning-a-class-has-no-helper-methods }
    if not parr[i] and (TypeIsOrdinal(ptypes[i]) or TypeIsFloat(ptypes[i]) or
       (ptypes[i] in [tyString, tyAnsiString, tyShortString, tyFixedString])) and
       (ptypes[i] <> tyPointer) then
      Syms[idx].RecName := REC_NONE;
    SymFixedArrParam[idx] := parr[i] and (pFixedLen[i] > 0) and (pDynDepth[i] = 0);
    if PasSourceNow and (ptypesBnd[i] < -1) then LoadCapShape(idx, -2 - ptypesBnd[i]);
    if (pFixedLen[i] > 0) and (pDynDepth[i] = 0) then
    begin
      Syms[idx].ArrLen := pFixedLen[i];
      { ...and its LOW BOUND: without it, IR_INDEX subtracted lo=0 and a[1]
        on a `var a: array[1..3]` param silently wrote the NEXT element
        (g[1] stayed 0, g[2] got the value — found by the {$R+} arc's probe;
        FPC writes 7 8, pxx wrote 0 7). }
      Syms[idx].ConstVal := pFixedLo[i];
    end;
    if parr[i] and (ptypes[i] = tyRecord) then
    begin
      { Open array of records (e.g. `array of const`): the slot holds a dyn-array
        data pointer; element type/record live in ElemType/ElemRecName, not a
        by-value RecName, and it must NOT be promoted to by-ref. }
      Syms[idx].ElemType := tyRecord;
      Syms[idx].ElemRecName := ptypesRec[i];
    end
    else if TypeIsPromoInt(ptypes[i]) then
    begin
      { A PROMOTABLE INT parameter is an AGGREGATE — {tag, payload}, 16 bytes on
        a 64-bit target — so it travels the same way a large record does: by
        reference, with the CALLER copying into a hidden temp first, which is
        what gives Pascal's value semantics over an address-passing ABI.

        Without this it was in no class at all: the caller passed the slot
        ADDRESS (an rvalue promo IS its slot address) while the callee's `lea n`
        addressed an unfilled 16-byte frame cell, so `@n` was a pointer to a
        pointer and `n + 0` read the caller's address as a TAG word and crashed
        in the runtime's heap branch
        (bug-a-promoint-parameter-cannot-be-used-at-all).

        tyPromoInt64 ONLY, not TypeIsPromoInt. On a 32-bit target `PromoInt` is
        the 8-byte tyPromoInt32, and there this promotion does NOT work: the
        by-ref indirection is not resolved the same way, so the runtime reads a
        garbage tag, `PromoShiftCount` returns a huge count and `n shr 4` on a
        parameter spins in BShr's doubling loop — a HANG, which is worse than
        the crash it replaced. Measured on i386; 64-bit is verified correct.
        Restricting the arm leaves 32-bit exactly as it was (promo parameters
        unusable, as on `pinned`) instead of changing one failure mode for a
        worse one. Tracked as
        bug-a-promoint-parameter-32bit-by-ref-indirection-hangs. }
      Syms[idx].IsRef := True;
      if (procIdx >= 0) and (i < MAX_PROC_PARAMS) then
        Procs[procIdx].Params[i].IsRef := True;
    end
    else if (ptypes[i] = tyClass) or (ptypes[i] = tyRecord) then
    begin
      Syms[idx].RecName := ptypesRec[i];
      { AN ARRAY PARAMETER'S RECORD IDENTITY IS ITS ELEMENT'S, AND IT LIVES IN
        ElemRecName. RecName is for a plain scalar/record-typed symbol --
        ResolveNodeRec opens by calling that distinction "a recurring landmine
        throughout this codebase", and its AN_INDEX/AN_IDENT arm reads
        ElemRecName and nothing else.

        `array of SomeRecord` never reaches here: the `parr and tyRecord` arm
        above catches it and writes ElemRecName correctly. `array of SomeClass`
        matched NO array arm, fell through to this scalar one, and had its
        element's class id written to RecName -- so ResolveNodeRec answered
        REC_NONE for A[i], the field lookup found nothing, and `.Ext` typed as
        tyInteger and printed a plausible wrong integer with no diagnostic
        (4265192 against fpc's 'cc'); `var`/open-array reached a different
        addressing path and read ~45KB of heap; and `A[0].ClassName` reported
        "no such member on this record/class", which points at the member and
        not at the array.

        Additive on purpose: the RecName write above is left in place because
        this arm is shared with scalar class parameters and nothing has
        established which readers consult it for the array case. The defect is
        the MISSING ElemRecName, not the extra RecName.
        bug-a-a-dynamic-array-of-class-loses-its-element-type-when-it-is-a-parameter }
      if parr[i] then
      begin
        Syms[idx].ElemType := ptypes[i];
        Syms[idx].ElemRecName := ptypesRec[i];
      end;
      { Persist the param's rec id: param sym slots are reused across procs, so
        overload matching / call-arg coercion cannot read it back from the sym. }
      if (procIdx >= 0) and (i < MAX_PROC_PARAMS) then ProcParamRecId[procIdx * MAX_PROC_PARAMS + i] := ptypesRec[i];
      { Records larger than a qword are passed by reference. A CORBA interface
        is forced by-ref at ANY width, which is what the explicit UClsIsInterface
        clause below is for.

        That clause used to be described as a 32-bit-only correction — an
        interface was a 16-byte fat pointer {IMT, instance}, so on 64-bit it
        already took the >8 path and the clause was called a no-op there. It is
        not one any more: an interface value is ONE MACHINE WORD on every
        target, so RecSize is 8 everywhere and this clause is now the ONLY
        reason an interface parameter is by-ref at all. The behaviour did not
        change; the reason it holds did. By-ref is still what the ARC arms need,
        because every one of them takes the slot's ADDRESS.

        A record with MANAGED FIELDS joins them at any size. A <=8-byte record
        travels INLINE in the param slot (see AllocParam) — a raw byte copy of
        the caller's handles with no retain, so the callee's copy BORROWS them.
        That is fine while the callee only reads, but a store into the parameter
        (`a := q`, ordinary by-value mutation) lowers to IR_COPY_REC_MANAGED,
        which RELEASES the destination's old fields — i.e. releases the CALLER's
        handles, which nobody retained. The caller's dynarray is freed under it
        and the next read gets a recycled block: silent wrong values, then a
        write-after-free segfault far away
        (bug-a-arm32-write-after-free-kills-four-lib-tests — ecdsa's
        `BigToBytes(a: TBigInt; ...)` does exactly `a := q`).

        By-ref puts them on the >8-byte path, which is already correct:
        IRLowerCallArg makes a private temp and fills it with
        IR_COPY_REC_MANAGED, so the copy OWNS its fields and the callee's
        stores release the temp's handles, never the caller's.

        Filed as arm32-only because the trigger is ptr-width dependent —
        `TBigInt` (Boolean + dynarray handle) is 16 bytes on 64-bit, so it was
        already by-ref there, but 8 bytes on 32-bit. The defect is not: a record
        that is <=8 bytes on x86-64 too (a lone dynarray or string field)
        corrupts identically. Measured on x86-64, arm32, aarch64 and riscv32. }
      if (ptypes[i] = tyRecord) and
         (RecParamGoesByAddress(ptypesRec[i]) or ProcRecParamIsArm32Addr(procIdx, i)) and
         not ProcRecParamIsC(procIdx, i) then
      begin
        Syms[idx].IsRef := True;
        Procs[procIdx].Params[i].IsRef := True;
      end;
    end;
    if ptypes[i] = tyPointer then
    begin
      SetSymPointerType(idx, ptypesPtrElemTk[i], ptypesPtrElemRec[i],
                        ptypesPtrDepth[i], ptypesPtrBaseTk[i],
                        ptypesPtrBaseRec[i]);
      { Persist the param's POINTEE, for the same reason the rec id below is
        persisted and stated in the same words: param sym slots are reused
        across procs, so a caller's overload matching cannot read it back from
        the sym. It does not read a stale value -- it reads whatever the next
        scope allocated there, which for this field is tyUnknown, the
        untyped-pointer sentinel, so the narrowing guard fails OPEN. }
      if (procIdx >= 0) and (i < MAX_PROC_PARAMS) then
      begin
        ProcParamPtrElemTk[procIdx * MAX_PROC_PARAMS + i] := Ord(ptypesPtrElemTk[i]);
        ProcParamPtrElemRec[procIdx * MAX_PROC_PARAMS + i] := ptypesPtrElemRec[i];
      end;
      if PxxDbgEnabled('p.ptrparam') then
        writeln('PXXDBG p.ptrparam REG proc=', Procs[procIdx].Name,
                ' i=', i, ' sym=', idx,
                ' elemtk=', Ord(ptypesPtrElemTk[i]),
                ' stored=', Ord(Syms[idx].PtrElemTk),
                ' durable=', ProcParamPtrElemTk[procIdx * MAX_PROC_PARAMS + i],
                { depth and ultimate base, because they are what the char-pointer
                  predicates actually consult: `PChar` and `^PChar` share a base
                  and differ ONLY in depth, so a probe that prints the immediate
                  pointee alone cannot tell them apart at the one place it is
                  read. Note a.symptr cannot cover this -- it fires from Alloc*,
                  BEFORE SetSymPointerType, so for a parameter it prints the
                  recycled slot's previous occupant rather than the shape just
                  recorded. feature-a-typeref-migrate-consumers }
                ' depth=', ptypesPtrDepth[i],
                ' basetk=', ptypesPtrBaseTk[i],
                ' baserec=', ptypesPtrBaseRec[i],
                ' symcount=', SymCount);
      if parr[i] then SymElemProcSig[idx] := ptypesProcSig[i]
      else SymProcSig[idx] := ptypesProcSig[i];
    end
    else if (ptypes[i] = tyRecord) and (ptypesProcSig[i] >= 0) then
      { method-pointer param ({Code,Data} record, `of object` type): callable —
        Compare(a, b) inside the body must see the signature (fgl QuickSort) }
      if parr[i] then SymElemProcSig[idx] := ptypesProcSig[i]
      else SymProcSig[idx] := ptypesProcSig[i];
    { Record the parameter's procedural signature on the PROC entry too, not only
      on the parameter's symbol. A param symbol is a local: RegisterProc leaves
      Params[].SymIdx = -1 and the symbol itself does not outlive the callee's
      scope, so a CALLER lowering `Takes(fp)` has no way back to it.
      A PARALLEL ARRAY, like ProcParamUntyped: TParam has no ProcSig field.
      Consumer: IRProcVarAutoCall's call-argument sink (Delphi-mode
      bare-procvar auto-call), which must pass `fp` untouched to a proc-typed
      parameter and CALL it for any other.
      bug-pascal-procvar-value-context-outside-assignment }
    ProcParamProcSig[procIdx * MAX_PROC_PARAMS + i] := ptypesProcSig[i];

    { feature-a-typeref-migrate-consumers: this per-param body has several
      independent mutation points above (ArrLen/SymDynDepth, ElemType/
      ElemRecName, RecName, PtrElemTk/PtrElemRec, SymProcSig) — resync once
      at the loop-body's single exit rather than after each. }
    SymSyncTypeRef(idx);
  end;
  LastTypePointerElemArrAi := retPtrArrAi; LastTypePointerStrCap := retPtrStrCap;
  LastTypePointerElemAlias := retPtrLink; LastTypeRecId := retTypeRec;
  { Wire Self's RecName so field lookups resolve against the owner class — or,
    in a HELPER's method, against the EXTENDED type, which is what Self really
    is there. Without the fork a class helper's `Self.Value` searched the helper
    row (which has no fields) and the extended class's members were unreachable
    through Self. Only when the target HAS a rec: a helper for a scalar
    (`type helper for Integer`) leaves Self pointing at the helper row as
    before, which is what its own member lookups want. }
  if (methOwnerCi >= 0) and not isStaticMethod then
  begin
    if (UClsHelperTk[methOwnerCi] >= 0) and
       (UClsHelperRec[methOwnerCi] <> REC_NONE) then
      Syms[Procs[procIdx].Params[0].SymIdx].RecName := UClsHelperRec[methOwnerCi]
    else
      Syms[Procs[procIdx].Params[0].SymIdx].RecName := methOwnerRec;
    SymSyncTypeRef(Procs[procIdx].Params[0].SymIdx);
  end;

  { Return value slot }
  if isFunc then
  begin
    savedLastTypeRecId := LastTypeRecId;
    if retType = tyRecord then
      LastTypeRecId := ProcRetRecId[procIdx];
    if retIsDynArr then
    begin
      { Result is a dynamic array: a pointer-sized local heap handle. Indexing,
        Length, and SetLength operate on it like any dyn-array local. }
      LastTypeRecId := retElemRec;
      { …at the declared NESTING, not a hardcoded 1. `function F: TMat` where
        `TMat = array of array of Integer` gave Result depth 1, so an outer
        element was read as a 4-byte Integer instead of an 8-byte handle:
        inside the function `Length(Result[1])` answered garbage and
        `Result[1] := row` wrote a truncated handle, which the caller then
        indexed into a SEGFAULT. Everything else about the value was fine — a
        nested dyn-array LOCAL works, and the caller received the right value in
        `Result := loc` — so the defect was exactly this symbol's shape.
        bug-p-a-nested-dynamic-array-result-crashes-however-it-is-reached }
      idx := ProcRetDynDepth[procIdx];
      if idx < 1 then idx := 1;
      { …and its fixed ROW, for `function F: TDR` with `TDR = array of TRow`:
        the same row a local of the type gets (AllocFromDeclTypeDesc), so
        `Result[1][0]` strides a row rather than one element.
        bug-p-a-fixed-array-of-dynamic-arrays-of-rows-loses-the-row }
      if (idx = 1) and (ProcRetArrAi[procIdx] >= 0) and
         ArrTypeIsDyn[ProcRetArrAi[procIdx]] and
         (ArrTypeElemRowLen[ProcRetArrAi[procIdx]] > 0) then
      begin
        LastTypeDynElemRowLen := ArrTypeElemRowLen[ProcRetArrAi[procIdx]];
        LastTypeDynElemRowLo  := ArrTypeElemRowLo[ProcRetArrAi[procIdx]];
        LastTypeDynElemRowAi  := ArrTypeElemRowAi[ProcRetArrAi[procIdx]];
      end;
      idx := AllocDynArray('Result', retElemTk, idx);
      if ProcRetArrAi[procIdx] >= 0 then
      begin
        SymStrCap[idx] := ArrTypeElemStrCap[ProcRetArrAi[procIdx]];
        SymElemProcSig[idx] := ArrTypeElemProcSig[ProcRetArrAi[procIdx]];
        if SemKindMatches(retElemTk, ArrTypeElemEnumId[ProcRetArrAi[procIdx]]) then
          SymElemEnumId[idx] := ArrTypeElemEnumId[ProcRetArrAi[procIdx]];
      end;
      Procs[procIdx].RetSymIdx := idx;
    end
    else if retType = tyString then
    begin
      { Frozen-string Result is a routine LOCAL (was a shared BSS global — not
        reentrant, bug-frozen-string-result-global). Returns via the hidden
        caller-destination ABI like records. Capacity LOCAL_STR_CAP (ShortString). }
      AllocVar('Result', retType);
      Procs[procIdx].RetSymIdx := SymCount - 1;
    end
    else if retArrAi >= 0 then
    begin
      { Result is a FIXED array. It must be allocated AS an array: AllocVar
        stamps IsArray=False/ArrLen=0/SymArrNDims=0 and reserves ONE ELEMENT
        (`Procs[].RetType` holds the element kind for `function F: TArr`), so
        `Result[i] := v` indexed off a 4-byte slot and wrote over the rest of
        the frame — `array[0..2]` survived on frame padding, `array[0..3]`
        reached the return address and SIGSEGVed, and an N-D result indexed
        with no dim spans at all (`1 2 3 4` read back as `1 3 3 4`).
        bug-a-nd-array-function-result-indexes-the-wrong-slot }
      { Params were parsed since the return type, so re-state the element's
        frozen-string width from the alias rather than trusting LastTypeStrCap. }
      if (retType = tyFixedString) or (retType = tyShortString) then
        LastTypeStrCap := ArrTypeElemStrCap[retArrAi];
        if ArrTypeStrElemTk[retArrAi] <> 0 then
          LastTypeStrElemTk := IntToTypeKind(ArrTypeStrElemTk[retArrAi]);
      LastTypeElemDynDepth := ArrTypeElemDynDepth[retArrAi];   { elements are dynamic arrays }
      idx := AllocArray('Result', retType, ArrTypeLo[retArrAi], ArrTypeHi[retArrAi]);
      if SemKindMatches(retType, ArrTypeElemEnumId[retArrAi]) then SymElemEnumId[idx] := ArrTypeElemEnumId[retArrAi];
      LastTypeElemDynDepth := 0;
      SymElemProcSig[idx] := ArrTypeElemProcSig[retArrAi];
      Syms[idx].Kind := skLocal;
      if ArrTypeNDims[retArrAi] >= 2 then
      begin
        SymArrNDims[idx] := ArrTypeNDims[retArrAi];
        for i := 0 to ArrTypeNDims[retArrAi] - 1 do
        begin
          SymArrDimLo[idx * MAX_ARR_DIMS + i]   := ArrTypeDimLo[retArrAi * MAX_ARR_DIMS + i];
          SymArrDimSpan[idx * MAX_ARR_DIMS + i] := ArrTypeDimSpan[retArrAi * MAX_ARR_DIMS + i];
        end;
      end;
      SymSyncTypeRef(idx);
      Procs[procIdx].RetSymIdx := idx;
      { Restate the returned byte count from the element's real SLOT size. The
        count above came from TypeSlotSize(elemTk), which is the whole-value size
        only for scalars: `array[0..2] of string[8]` copied 3*8 of a 3*(2+8)
        slot run and came back blank, and a record element copied one pointer's
        worth. Same elemSize rule as the whole-static-array copy in ir.inc. }
      if SymElemDynDepth[idx] > 0 then
        sz := TARGET_PTR_SIZE
      else if retType = tyRecord then
        sz := RecSize(Syms[idx].ElemRecName)
      else if TypeIsFrozenString(retType) then
        sz := FrozenStrSlotSize(retType, SymStrCap[idx])
      else
        sz := TypeSlotSize(retType);
      retFixedArrBytes := Syms[idx].ArrLen * sz;
      ProcRetFixedArrBytes[procIdx] := retFixedArrBytes;
      ProcRetArrAi[procIdx] := retArrAi;
    end
    else
    begin
      AllocVar('Result', retType);
      Procs[procIdx].RetSymIdx := SymCount - 1;
      Syms[SymCount-1].Kind := skLocal;
      { Furnish Result the way a DECLARED variable of the same type is furnished.
        pasparser_decl.inc's var path stamps `SymProcSig[idx] := LastTypeProcSig`
        for a tyRecord (method pointer) and for a tyPointer (plain procedural
        value); the result symbol is not declared, it is minted from the return
        KIND alone, so it carried -1 and looked like an ordinary record/pointer
        local. Every consumer that asks "is this lvalue a procedural value?" —
        the assignment arm that reaches for a parenless method reference, the
        statement-level and expression-level indirect-call arms — gates on
        `SymProcSig >= 0`, so `Result := s.Pick` was refused while
        `t := s.Pick; Result := t` on a local of the identical type compiled.
        The LHS spelling was a third axis nobody had furnished.
        bug-p-result-is-not-a-method-pointer-lvalue }
      if ((retType = tyRecord) or (retType = tyPointer)) and (retProcSig >= 0) then
      begin
        SymProcSig[SymCount-1] := retProcSig;
        SymSyncTypeRef(SymCount-1);
      end;
      { ...and its SEMANTIC IDENTITY, furnished from the row the return type
        already filled, for exactly the reason the paragraph above gives: Result
        is not DECLARED, it is minted from the return KIND alone, so every fact
        a declaration would have carried has to be restated here or it is lost.
        `function F: LongBool; begin Result := True; end` stored a plain 1 --
        the store is an ordinary assignment and ir.inc's AN_ASSIGN arm asks the
        DESTINATION's identity, which Result did not have. ProcRetSemId is
        already guarded by SemKindMatches at every site that writes it, so it
        needs no second guard here.
        decide-how-a-type-carries-an-identity-its-kind-cannot-hold }
      if ProcRetSemId[procIdx] <> SEM_NONE then
        SymSemId[SymCount-1] := ProcRetSemId[procIdx];
      { ...and the bounds of a subrange, not those of the type parsed last }
      SymIsSub[SymCount-1] := ProcRetSubAi[procIdx] >= 0;
      if SymIsSub[SymCount-1] then
      begin
        SymSubLo[SymCount-1] := AliasSubLo[ProcRetSubAi[procIdx]];
        SymSubHi[SymCount-1] := AliasSubHi[ProcRetSubAi[procIdx]];
      end;
    end;
    LastTypeRecId := savedLastTypeRecId;
    if not retIsDynArr and (RetViaHiddenDest(retType) or (retFixedArrBytes > 0)) then
    begin
      { …or a FIXED-ARRAY result, whose aggregate nature the kind cannot show }
      idx := AllocVar('', tyPointer);
      ProcAggregateDestSym[procIdx] := idx;
    end;
  end;

  { Generator body context: a `; generator;` routine is compiled as a stackful
    coroutine body (see lib/rtl/coroutine.pas). Allocate a hidden self-pointer
    local; the body prologue copies the instance ptr (handed off in rbx by
    CoSwitch) into it, then loads params from the instance. yield/finish use it.
    Save/restore any enclosing generator context for nested routine defs. }
  savedGenIsGen := CurProcIsGenerator;
  savedGenSelf  := CurGenSelfSym;
  savedGenSeen  := CurGenSeenYield;
  savedGenTry   := GenTryDepth;
  savedGenStackless := CurProcIsStackless;
  savedGenStateCtr  := CurGenStateCtr;
  savedGenSlotNext  := CurGenSlotNext;
  savedProcIsAsync  := CurProcIsAsync;
  CurProcIsAsync := isAsync;
  CurProcIsGenerator := isGenerator;
  CurProcIsStackless := isStackless;
  CurGenSelfSym := -1;
  CurGenSeenYield := False;
  GenTryDepth := 0;
  if isGenerator and not isStackless then
  begin
    { Stackful lowering: the body runs on a heap coroutine stack, swapped in by
      CoSwitch (x86-64 asm). The instance pointer arrives in the rbx slot. }
    if TargetArch <> TARGET_X86_64 then
      Error('generator: only the x86-64 target is supported for the stackful backend (use `stackless` for other targets)');
    EnableCoroutineRuntime;
    genSelfIdx := AllocVar('', tyPointer);   { hidden self pointer }
    CurGenSelfSym := genSelfIdx;
  end;

  { Prologue }
  patchPos := EmitProcPrologue;
  Procs[procIdx].FramePatch := patchPos;
  EmitAggregateDestStash(procIdx);

  { Spill the incoming params into their frame slots. The six per-arch arms
    that used to sit here — ~570 lines — are target machinery, not Pascal,
    and living in this driver is why NilPy and Rust each grew a raw-x86-64
    copy. refactor-a-the-missing-layer-between-frontends-and-backends }
  EmitParamSpillsForTarget(procIdx, nparams);

  if methOwnerCi >= 0 then AnonOuterMembers(methOwnerCi);
  { Optional var/const/type/label sections, in any order — `label` included,
    because ISO Pascal puts it FIRST and it used to be handled only by a
    separate loop further down, i.e. only when it came last.
    bug-a-a-label-section-must-come-last-in-a-routine }
  { `threadvar` inside a routine is refused BY NAME. FPC allows it at unit and
    program level only, and the fall-through diagnostic was `expected 'begin'
    before 'threadvar'` -- a complaint about the wrong token, and the exact
    message feature-p-threadvar-is-not-supported-at-any-scope was filed on. }
  if (CurTok.Kind = tkIdent) and CaseEqual(CurTok.SVal, 'threadvar') then
    Error('threadvar is not allowed inside a routine: it declares per-thread '
        + 'storage with the lifetime of the program, and a routine-local name has '
        + 'the lifetime of a call. Declare it at unit or program level (FPC''s rule '
        + 'too); a per-CALL copy is what an ordinary local already is.');
  { The declarations of a specialized body are its template's, as the body is
    (see savedBodyUnitIdx below): a constant declared for the specializing unit
    was private to that unit, and the body did not find it.
    bug-p-a-constant-of-a-generic-method-is-undefined-when-a-unit-specializes-it }
  savedBodyUnitIdx := CurrentUnitIdx;
  savedSpecHost    := SpecBodyHostUnitIdx;
  if PasSourceNow then
  begin
    if methOwnerCi >= 0 then
    begin
      tmplDeclUnit := SpecClassDeclUnit(methOwnerCi);
      gfFound := tmplDeclUnit >= 0;
    end
    else tmplDeclUnit := GFSpecBodyDeclUnit(name, gfFound);
    if gfFound then
    begin
      SpecBodyHostUnitIdx := CurrentUnitIdx;
      CurrentUnitIdx := tmplDeclUnit;
    end;
  end;
  while (CurTok.Kind in [tkVar, tkConst, tkType, tkProcedure, tkFunction]) or
        ((CurTok.Kind = tkIdent) and CaseEqual(CurTok.SVal, 'label')) do
    case CurTok.Kind of
      tkVar:   ParseVarSection;
      tkConst: ParseConstSection(-1, 0, False);
      tkType:  ParseTypeSection;
      tkProcedure, tkFunction: ParseNestedRoutine;
      tkIdent: ParseLabelSection;
    end;
  CurrentUnitIdx := savedBodyUnitIdx;
  SpecBodyHostUnitIdx := savedSpecHost;
  EmitManagedLocalsZeroInit(savedSC);
  RcSuppressAssign := True;
  for i := capAt to MAX_PROC_PARAMS - 1 do
    FillCapturedSlot(Procs[procIdx].Params[0].SymIdx, Procs[procIdx].Params[i].SymIdx,
                     i - capAt + 1 - Ord(LiftNeedSelf[liftIdx]), LiftFrameBase[liftIdx]);
  RcSuppressAssign := False;
  { Routine-local typed constants: now that storage is allocated and managed
    locals are nil'd, emit the recorded initializer assignments into the
    prologue (re-run on each call). }
  CompilePendingLocalInits;
  { ...and FINALIZE the managed `out` parameters, for the same reason and in the
    same place: the body must not be able to observe (or hand back) whatever the
    caller's variable happened to hold. Managed kinds only — an ordinal `out` is
    indistinguishable from `var` in FPC too. See ClearManagedOutParam.
    Each clear is its OWN CompileAST, so it runs under RcSuppressAssign exactly
    as CompilePendingLocalInits' do: otherwise it emits the -O2 r14/r15 residency
    save+load a first time, the body emits it again into a fresh slot, and the
    one epilogue restores the second slot -- which holds the PARAMETER. So
    `function F(A: LongInt; out R: TManagedRec)` handed A back to its caller in
    r14: `procedure W(depth: Integer); ... F(16, r); WriteLn(depth)` printed 16,
    and FindFirst(.., sr) inside a recursive directory walk stopped it at depth 1.
    bug-a-o2-miscompiles-disassembler is the same shape through the other door. }
  RcSuppressAssign := True;
  for i := 0 to nparams - 1 do
    if pout[i] and (i < MAX_PROC_PARAMS) then
      ClearManagedOutParam(Procs[procIdx].Params[i].SymIdx);
  RcSuppressAssign := False;
  { A `label` section that came after everything else — the decl loop above
    stops at the out-param clearing, so a trailing one still lands here. }
  while (CurTok.Kind = tkIdent) and CaseEqual(CurTok.SVal, 'label') do
    ParseLabelSection;

  { A proc holding managed locals that can be unwound PAST needs a landing pad
    of its own: neither its epilogue nor the eventual handler's frame runs, so
    without one the locals are never released. The gate used to read
    `TargetArch = TARGET_X86_64`, which is why an interface held across a raise
    leaked on every other target, silently — an unwind leak prints nothing.
    The sequence itself is each backend's own IR_EXC_ENTER, lifted into
    ir_codegen.inc; xtensa is the one target still without it. }
  { {$IMPLICITEXCEPTIONS OFF} at the body's first token: no implicit frame,
    early or late -- see ImplicitExcOffVal. }
  if PasSourceNow and (CurTok.Kind = tkAsm) then isAsmFunc := True;   { behind a var section }
  noImplicitFrame := (TokPos > 0) and (TokPos <= TokCount) and
                     ((TokNChecks[TokPos - 1] and TOKN_IMPLEXC_OFF) <> 0);
  needsProcCleanupFrame := TargetHasProcCleanupFrame and ExceptionUsed and
                           (not isAsmFunc) and (not noImplicitFrame) and
                           ProcHasManagedLocalCleanup(procIdx, -1);
  if needsProcCleanupFrame then
  begin
    EmitProcCleanupFrameEnterForTarget(cleanupJnePatch);
    ProcExceptionCleanupFrameActive := True;
  end;

  { Generator body prologue: this proc is entered not by a normal `call` but by
    CoSwitch `ret`ing into it, with the instance pointer handed off in rbx (the
    initial frame's rbx slot, set by CoAlloc). Copy it into the hidden self
    local, then load each declared param from the instance (the ABI param regs
    hold garbage since there was no real call). }
  if isGenerator and not isStackless then
  begin
    { mov [rbp+selfOff], rbx }
    EmitB($48); EmitB($89); EmitB($9D); EmitI32(Syms[CurGenSelfSym].Offset);
    { INHERIT THE RESUMER'S EXCEPTION CHAIN. CoAlloc seeds this context's saved
      exc_top with 0 (`fresh chain on this stack`) and CoSwitch restores it on
      the way in, so a `raise` in a stackful generator body walked an EMPTY
      chain, found no handler and killed the process — while the IDENTICAL
      source as `generator; stackless;` gives caught=3, and so does a plain
      procedure raising inside the same try. Three-way control in the ticket.

      The consumer's chain head is recoverable from the instance and needs no
      new intrinsic: CoNext calls CoSwitch with pfrom = &callerctx, so
      [self + CO_OFF_CALLERCTX] is the consumer's rsp at the switch, and
      CoSwitch pushes exc_top LAST (lowest address) before storing rsp — so
      [[self + CO_OFF_CALLERCTX]] is exactly the chain the consumer was running
      with. Linking to it at body entry makes the generator's chain an extension
      of its resumer's, which is what a `call` would have given it.

      THE ASSUMPTION THIS RESTS ON, stated rather than left implicit: the link
      is made ONCE, at first entry, so it is only valid while the resumer's
      frame outlives the coroutine. That holds because CoAlloc and CoNext are
      reached from exactly one place — the for-in desugar — so creation and
      every resume are the same frame, and the resume happens at the loop HEAD,
      outside any try the loop BODY pushes and pops. A first-class stackful
      generator resumed from a different dynamic context would need the link
      refreshed per resume; there is no such thing today and the day there is,
      this is the site.
      bug-a-an-exception-raised-in-a-stackful-generator-body-does-not-reach-the-for-in-handler
      No nil guard on callerctx: CoSwitch does `mov [pfrom], rsp` BEFORE the
      switch and CoNext passes pfrom = &callerctx, so it is written on the way
      in and cannot be 0 at body entry. A guard here would have to jump over
      EmitStatusSlotX64, whose length is not fixed (the threadsafe build takes a
      `gs:` prefix) — a hand-counted branch distance over a variable-length
      emitter is a worse hazard than the one it would be guarding. }
    EmitAsmX64(['mov rax, [rbx+%]', CO_OFF_CALLERCTX]);
    EmitAsmX64(['mov rax, [rax]']); { (consumer's saved exc_top) }
    EmitStatusSlotX64(0, BSS_EXC_TOP, True);                      { mov [EXC_TOP], rax }
    for i := 0 to nparams - 1 do
    begin
      gpi := Procs[procIdx].Params[i].SymIdx;
      sz := ParamSlotWordSize(gpi);
      { rax = self }
      EmitB($48); EmitB($8B); EmitB($85); EmitI32(Syms[CurGenSelfSym].Offset);
      { rax = [rax + CO_OFF_PARAMS + 8*i]  (instance stores each param as a qword) }
      EmitB($48); EmitB($8B); EmitB($80); EmitI32(CO_OFF_PARAMS + 8 * i);
      { Store only the param's own width into its frame slot — slots are packed by
        size, so a qword store would clobber the adjacent param slot. }
      if sz = 1 then
        begin EmitB($88); EmitB($85); end                  { mov [rbp+off], al }
      else if sz = 2 then
        begin EmitB($66); EmitB($89); EmitB($85); end       { mov [rbp+off], ax }
      else if sz = 4 then
        begin EmitB($89); EmitB($85); end                   { mov [rbp+off], eax }
      else
        begin EmitB($48); EmitB($89); EmitB($85); end;       { mov [rbp+off], rax }
      EmitI32(Syms[gpi].Offset);
    end;
  end;

  { Body }
  if isAsmFunc then
  begin
    { Whole-function asm body: 'asm ... end;'. Params already copied to their
      stack slots, so the asm can read/write them by name. The asm is
      responsible for leaving the result in rax (FPC accumulator convention),
      so the epilogue below must not reload Result. }
    Expect(tkAsm, 'asm');
    asmNode := ParseAsmStatementAST;
    CompileAST(asmNode);
    ASTNodeCount := ASTArenaFloor;
  end
  else if isStackless then
  begin
    { Stackless generator: parse the body to AST, verify yield placement, assign
      persistent instance slots, transform to a flat goto/label state machine,
      and compile that as the step function. No asm, no coroutine stack — runs on
      every target through the shared IR. }
    Expect(tkBegin, 'begin');
    genBodyAST := ParseBlockAST;
    Expect(tkEnd, 'end');
    Eat(tkSemicolon);
    if isAsync then
    begin
      if not SLHasYield(genBodyAST) then
        Error('async stackless routine has no await (cannot suspend)');
    end
    else if not CurGenSeenYield then
      Error('generator has no yield');
    SLCheckEligible(genBodyAST);
    AssignStacklessSlots(procIdx);
    genStepAST := BuildStacklessStep(genBodyAST, procIdx);
    ProcGenInstSize[procIdx] := SL_OFF_SLOTS + 8 * CurGenSlotNext;
    { ASK THE LANDING-PAD QUESTION AGAIN, exactly as the plain body below does.
      The old comment there said a generator body's frame "the prologue decision
      already covers" — measured 2026-09-04 and it does not, for the STACKLESS
      form. `raise Exception.Create(gmsg + Chr(65))` inside a
      `generator; stackless;` routine driven by `for x in Gen(1)` inside a try:

        raiser body                       live @2000  @8000   slope
        raise Create(gmsg)      no temp        1901    7815   0.986
        raise Create(gmsg+Chr)  temp           3608   14836   1.871
        Length(gmsg+Chr)=0      temp, no raise 1901    7815   0.986

      The third row is the parent ticket's discriminator and it says the same
      thing here: the SAME temp in the SAME routine is released on the normal
      path and not on the unwind path. The 0.986 baseline under all three rows
      is the generator INSTANCE, leaks with or without an exception, and is
      bug-nilpy-a-generator-instance-leaks-its-locals-and-argument-cells — a
      different leak that this arm does not touch and must not be credited with.

      Safe here for a reason the STACKFUL branch cannot borrow: a stackless step
      function is entered by an ordinary call and leaves by an ordinary return,
      so its frame is an ordinary frame and this pad is the same construct the
      plain body gets. The stackful branch is entered by CoSwitch `ret`ing into
      it and is deliberately NOT armed — and an exception raised in a stackful
      generator body does not reach the driving for-in's handler at all
      (measured the same day, filed separately), so there is no unwind path
      through that frame to give a pad to yet.
      bug-a-a-generator-body-raising-past-a-managed-temp-is-not-covered-by-the-unwind-landing-pad }
    if (not needsProcCleanupFrame) and TargetHasProcCleanupFrame and
       ExceptionUsed and (not isAsmFunc) and (not noImplicitFrame) then
      ProcCleanupFrameWanted := True;
    ProcCleanupFrameLateArmed := False;
    CompileAST(genStepAST);
    ProcCleanupFrameWanted := False;
    if ProcCleanupFrameLateArmed then
    begin
      needsProcCleanupFrame := True;
      cleanupJnePatch := ProcCleanupFrameLatePatch;
    end;
    ASTNodeCount := ASTArenaFloor;
  end
  else
  begin
    Expect(tkBegin, 'begin');
    { Split ParseBlock so the body AST can be retained for inline expansion
      (feature-inline-routines) before CompileAST emits + the pool resets. Only a
      non-method plain routine is a candidate; TryRetainInlineBody re-checks all
      eligibility and no-ops unless OptLevel>=2. Behaviour is otherwise identical
      to ParseBlock, so -O0/-O1 stay byte-identical. }
    { A METHOD OF A SPECIALIZATION IS A TEMPLATE BODY, copied here from another
      file, so it PARSES AS ITS DECLARING UNIT.

      A template's method bodies are buffered as tokens and streamed to each
      specialization, then re-parsed there — so by default they resolved their
      names in the SPECIALIZING scope. That gave them the declaring unit's
      INTERFACE (via the importer's `uses`) and the specializer's own
      declarations, which SHADOW, and never the declaring unit's implementation
      section: a unit template calling its own private helper ran the PROGRAM's
      same-named routine, and with no such routine the unit stopped compiling at
      all.

      Becoming the unit for the duration answers both halves at once. Its private
      names resolve on DeclVisibleSect's `declUnit = CurrentUnitIdx` path, and
      the PROGRAM's names stop being visible — which is correct rather than
      incidental: a unit cannot see a program's declarations, and this body is
      the unit's code no matter where its tokens were pasted.

      Making the unit merely VISIBLE was tried first and is not enough; the
      specializing scope's same-named routine still won, which is the silent
      wrong-binding half and the worse one.

      Saved and restored rather than assigned: a body can contain a nested
      routine that comes back through here.
      bug-p-a-generic-template-body-resolves-its-symbols-at-the-specialization-site }
    savedBodyUnitIdx := CurrentUnitIdx;
    savedSpecHost    := SpecBodyHostUnitIdx;
    { A specialized generic ROUTINE's body is the same thing as a
      specialization's METHOD body one arm down -- a template body copied here
      from another file -- and it never got this rule. Measured with
      PXXDBG=p.specunit: `DoTest_TTest` parsed at body-unit=-1, the PROGRAM,
      while the very same unit's ordinary methods carry body-unit=60.

      `gfFound` and not `gfUnit >= 0`: a generic routine declared by the MAIN
      PROGRAM records -1 legitimately, and that is the common case, so a bare
      sign test would read "no row" and "the program declared it" as one.
      bug-p-a-generic-template-body-is-resolved-in-the-specializers-scope-not-its-own }
    gfUnit := GFSpecBodyDeclUnit(name, gfFound);
    if gfFound and (methOwnerCi < 0) then
    begin
      SpecBodyHostUnitIdx := CurrentUnitIdx;
      CurrentUnitIdx := gfUnit;
    end;
    if methOwnerCi >= 0 then
    begin
      tmplDeclUnit := SpecClassDeclUnit(methOwnerCi);
      if tmplDeclUnit >= 0 then
      begin
        { Becoming the declaring unit is only half of the scope. The other half
          is where the specialization was WRITTEN, which is where its own
          synthesized rows were minted -- see ClassRowVisibleHere. }
        SpecBodyHostUnitIdx := CurrentUnitIdx;
        CurrentUnitIdx := tmplDeclUnit;
      end;
    end;
    { PXXDBG=p.specunit:* -- the routine's TWO unit identities, printed side by
      side for every specialized method body, with FindSym('Self') beside them
      as the readout that first disagreed.

      It exists because the defect it found is INVISIBLE to every other
      instrument: `undefined variable (Self)` names a token, not a scope, and
      the two units are both correct -- the parameters really were allocated in
      the specializing unit and the body really does belong to the declaring
      one. Nothing errors; a name simply stops resolving, and only printing the
      pair together says why.
      bug-p-a-cross-unit-specialized-method-cannot-see-its-own-parameters }
    if PxxDbgWants('p.specunit', '*') then
      WriteLn('PXXDBG p.specunit ', name, ' body-unit=', CurrentUnitIdx,
              ' spec-host=', SpecBodyHostUnitIdx,
              ' param-unit=', savedBodyUnitIdx,
              ' FindSym(Self)=', FindSym('Self'));
    inlineBodyNode := ParseBlockAST;
    { An old-style object constructor's Boolean result is True unless `Fail`
      runs: set it first, so a body that never mentions it answers True, as
      fpc does. feature-p-legacy-value-object-types }
    if CurProcIsObjectCtor and (inlineBodyNode >= 0) and
       ((ASTKind[inlineBodyNode] = AN_BLOCK) or (ASTKind[inlineBodyNode] = AN_SEQ)) and
       (FindSym('Result') >= 0) then
    begin
      ocSeq := AllocNode(AN_SEQ);
      ocAsg := AllocNode(AN_ASSIGN);
      ocLhs := AllocNode(AN_IDENT);
      ASTIVal[ocLhs] := FindSym('Result');
      ASTTk[ocLhs] := Ord(tyBoolean);
      ocLit := AllocNode(AN_BOOL_LIT);
      ASTIVal[ocLit] := 1;
      ASTTk[ocLit] := Ord(tyBoolean);
      ASTLeft[ocAsg] := ocLhs;
      ASTRight[ocAsg] := ocLit;
      ASTTk[ocAsg] := Ord(tyBoolean);
      ASTLeft[ocSeq] := ocAsg;
      { the body is a statement SEQ chain (or a BLOCK holding one): the
        assignment becomes its new head }
      if ASTKind[inlineBodyNode] = AN_BLOCK then
      begin
        ASTRight[ocSeq] := ASTLeft[inlineBodyNode];
        ASTLeft[inlineBodyNode] := ocSeq;
      end
      else
      begin
        ASTRight[ocSeq] := inlineBodyNode;
        inlineBodyNode := ocSeq;
      end;
    end;
    inlineBodyNode := WrapManagementOps(procIdx, inlineBodyNode);
    ClassifyProcResultFresh(procIdx, inlineBodyNode);
    ClassifyParamStays(procIdx, inlineBodyNode);
    CurrentUnitIdx := savedBodyUnitIdx;
    SpecBodyHostUnitIdx := savedSpecHost;
    if methOwnerCi < 0 then TryRetainInlineBody(procIdx, inlineBodyNode);
    { ASK THE LANDING-PAD QUESTION AGAIN, from inside CompileAST, once the
      hidden argument temps exist. Requested only when the prologue said NO -- a
      proc that already has its frame must not get a second one.
      An ASM body is still not re-asked: it emits its own code and mints no
      temps through lowering. A STACKLESS GENERATOR body now is — this comment
      used to say a generator's frame "the prologue decision already covers"
      and that was measured false on 2026-09-04; see the arm above. }
    if (not needsProcCleanupFrame) and TargetHasProcCleanupFrame and
       ExceptionUsed and (not isAsmFunc) and (not noImplicitFrame) then
      ProcCleanupFrameWanted := True;
    ProcCleanupFrameLateArmed := False;
    CompileAST(inlineBodyNode);
    ProcCleanupFrameWanted := False;
    if ProcCleanupFrameLateArmed then
    begin
      needsProcCleanupFrame := True;
      cleanupJnePatch := ProcCleanupFrameLatePatch;
    end;
    ASTNodeCount := ASTArenaFloor;
    Expect(tkEnd, 'end');
    Eat(tkSemicolon);
  end;

  { Generator body epilogue: falling off the end means exhaustion. Mark done and
    CoSwitch back to the consumer; this never returns (the consumer's CoNext
    sees done and stops, never resuming this stack). Emitted before the normal
    epilogue, which is therefore unreachable for a generator. Validation: a
    generator with no yield is almost certainly a mistake. }
  if isGenerator and not isStackless then
  begin
    if not CurGenSeenYield then
      Error('generator has no yield');
    EmitAsmX64(['mov rax, [rbp+%]', Syms[CurGenSelfSym].Offset]);
    EmitB($48); EmitB($C7); EmitB($80); EmitI32(CO_OFF_DONE); EmitI32(1);      { mov qword [rax+DONE], 1 }
    EmitAsmX64([
      'lea rdi, [rax+%]', CO_OFF_GENCTX,     { (from) }
      'lea rsi, [rax+%]', CO_OFF_CALLERCTX]); { (to) }
    IREmitCodeCall(CoSwitchAddr);
  end;

  if needsProcCleanupFrame then
    EmitProcCleanupLandingPadForTarget(cleanupJnePatch);

  { Verify all forward goto fixups were resolved }
  for i := GotoLabelBase to GotoLabelCount - 1 do
    if GotoLabelCodePos[i] = -1 then
    begin
      for j := 0 to GotoFixupCount - 1 do
        if TokSlicesMatch(GotoFixupNOff[j], GotoFixupNLen[j], GotoLabelNOff[i], GotoLabelNLen[i]) then
          Error('goto target label never placed: ' +
            GetTokenStrFromRaw(GotoLabelNOff[i], GotoLabelNLen[i]));
    end;

  { Epilogue. For assembler functions the asm body already set rax, so pass
    -1 to skip reloading Result (which would clobber the asm's return value). }
  if isAsmFunc then
    EmitProcEpilog(-1)
  else
    EmitProcEpilog(Procs[procIdx].RetSymIdx);
  ProcExceptionCleanupFrameActive := savedProcCleanupFrameActive;
  ProcCleanupFrameWanted := savedCleanupFrameWanted;
  ProcCleanupFrameLateArmed := savedCleanupFrameLateArmed;
  ProcCleanupFrameLatePatch := savedCleanupFrameLatePatch;

  { End of this proc's body bytes — the iram byte-range is [BodyAddr, ProcBodyEnd). }
  SetProcBodyEndHere(procIdx);

  { A `class constructor` RUNS -- once, automatically -- and this is where it is
    wired to something. It joins InitProcs[], the list a unit's `initialization`
    section joins, which pasparser_prog.inc calls in dependency order before the
    program body; a `class destructor` joins FiniProcs[], run in REVERSE order at
    exit. Registered from the IMPLEMENTATION header rather than the class body,
    for the same reason a unit's init section is: the list holds bodies, and the
    class body has none.

    FPC's rule is "before the class is first USED", which is finer than "before
    the program body". The two differ only for a use that happens inside an
    earlier entry of this same list, and the ordering there is already right:
    the class ctor's body is parsed in the implementation section, so it is
    registered BEFORE its own unit's `initialization` -- which is the one place
    a use could plausibly beat it. Measured against fpc 3.2.2: fpc also prints
    the class ctor's output before the program body's first line.
    bug-p-a-class-constructor-is-accepted-and-never-runs }
  if isClassCtorImpl and (procIdx >= 0) then
  begin
    AddUnitInitProc(procIdx);
  end
  else if isClassDtorImpl and (procIdx >= 0) then
  begin
    AddUnitFiniProc(procIdx);
  end;
  { DWARF -g: this proc is in the main source file iff we are still parsing main-
    file tokens (units lex past DbgMainTokEnd). Drives DW_TAG_subprogram emission.
    Snapshot its params+locals now, before the scope (Syms[]) is torn down. }
  ProcDbgMain[procIdx] := DbgTokIsDebuggable(TokPos);
  if DebugInfo and ProcDbgMain[procIdx] then DbgCaptureProcLocals(procIdx);

  { Patch frame size }
  if DebugTrace then writeln('FRAME ', Procs[procIdx].Name, ' = ', FrameSize);
  PatchProcPrologue(patchPos, FrameSize);

  { Oversized stack-frame diagnostic: this routine's locals total FrameSize bytes,
    all on the small fixed process stack. Warn (once, at the body end) when that
    exceeds the threshold — a fat frame risks a runtime stack overflow. }
  if (MaxStackFrameSize > 0) and (FrameSize > MaxStackFrameSize) then
    WarnStackFrame(CurTok.Line, Procs[procIdx].Name, FrameSize, MaxStackFrameSize);

  { Restore scope }
  SymRollbackTo(savedSC);
  FrameSize := savedFS;
  GotoLabelCount := savedGLC;
  GotoFixupCount := savedGFC;
  GotoLabelBase := savedGLB;
  CurProc   := -1;
  HideRankValid := False;
  CurBodyHdrTok := savedVisVarSeq;   { restore decl-order horizon (see all outside a body) }
  CurSelfClass := REC_NONE;
  CurMethClass := REC_NONE;
  MethImplOwnerCi := savedMIO;
  CurProcIsAsync := savedProcIsAsync;
  CurProcIsGenerator := savedGenIsGen;
  CurProcIsStackless := savedGenStackless;
  CurGenSelfSym := savedGenSelf;
  CurGenSeenYield := savedGenSeen;
  GenTryDepth := savedGenTry;
  CurGenStateCtr := savedGenStateCtr;
  CurGenSlotNext := savedGenSlotNext;
  if liftIdx >= 0 then
  begin
    CurrentUnitIdx := liftUnitWas;
    SpecBodyHostUnitIdx := liftHostWas;
  end;

  { Re-inject any nested routines declared in this routine's body so they parse
    next as top-level siblings (completing the forward decls left in place). }
  FlushPendingNestedProcs;
end;

function LowerCase(const s: AnsiString): AnsiString;
var
  i: Integer;
  res: AnsiString;
begin
  res := s;
  for i := 1 to Length(res) do
  begin
    if res[i] in ['A'..'Z'] then
      res[i] := Chr(Ord(res[i]) + 32);
  end;
  Result := res;
end;

procedure ParseUnit; forward;

procedure ConcatThree(const s1, s2, s3: AnsiString; var dst: AnsiString);
var
  i, len1, len2, len3: Integer;
begin
  len1 := Length(s1);
  len2 := Length(s2);
  len3 := Length(s3);
  SetLength(dst, len1 + len2 + len3);
  for i := 1 to len1 do
    dst[i] := s1[i];
  for i := 1 to len2 do
    dst[len1 + i] := s2[i];
  for i := 1 to len3 do
    dst[len1 + len2 + i] := s3[i];
end;

function CStemMatches(const a, b: AnsiString): Boolean;
begin
  Result := CaseEqual(a, b);
  if (not Result) and CaseEqual(a, 'lib' + b) then Result := True;
end;

function CSystemLibStemSelected(const stem: AnsiString): Boolean;
var i: Integer;
begin
  Result := False;
  if CUseSystemLibs then begin Result := True; Exit; end;
  for i := 0 to CSystemLibCount - 1 do
    if CStemMatches(CSystemLibs[i], stem) then begin Result := True; Exit; end;
end;

{ A C executable whose pthread_create is the HOST libc's (--system-libs, or
  =pthread), on a target where pxx keeps its own per-thread block beside
  glibc's (x86-64 gs, i386 fs). Its threads must be routed through palthread's
  __pxx_host_pthread_create, which installs that block, or every __thread is
  shared with the creator. The predefine (cpreproc.inc) and the unit pull
  (ParseCProgram) both ask this. bug-c-thread-local-storage-still-shares-one-copy-off-x86-64-and-a-warning-is-all-that-stands-there }
function CHostPthreadRoute: Boolean;
begin
  Result := ((TargetArch = TARGET_X86_64) or (TargetArch = TARGET_I386)) and
            TargetHasTlsBlock and CSystemLibStemSelected('pthread') and
            (not EmitObjMode) and (not EmitSharedMode) and
            (not FreestandingMode) and (not KernelLibc);
end;

procedure AddCSystemLibStem(const stem: AnsiString);
var i: Integer;
begin
  if Length(stem) = 0 then Exit;
  for i := 0 to CSystemLibCount - 1 do
    if CaseEqual(CSystemLibs[i], stem) then Exit;
  if CSystemLibCount >= MAX_C_INCLUDE_DIRS then Error('too many --system-libs entries');
  CSystemLibs[CSystemLibCount] := LowerCase(stem);
  Inc(CSystemLibCount);
end;

procedure AddCSystemLibSpec(const spec: AnsiString);
var i: Integer; stem: AnsiString;
begin
  stem := '';
  for i := 1 to Length(spec) do
  begin
    if spec[i] = ',' then
    begin
      AddCSystemLibStem(stem);
      stem := '';
    end
    else if not (spec[i] in [' ', #9]) then
      AppendChar(stem, spec[i]);
  end;
  AddCSystemLibStem(stem);
end;

function CGtkIncludeRoot: AnsiString;
{ The ONE place a GTK version becomes an include root. Paired with CGtkStem
  below and read by cpreproc.inc's BuildCSysIncludeDirs, so the headers and the
  soname are derived from the same variable and cannot disagree -- which is the
  hazard decide-which-gtk-a-bare-gtk-gtk-h-means names: GTK 3 headers against a
  GTK 2 library is what doing HALF this change produces.
  feature-a-gtk-version-selection-at-the-header-and-soname-layer }
begin
  if CGtkVersion = 2 then Result := '/usr/include/gtk-2.0/'
  else if CGtkVersion = 4 then Result := '/usr/include/gtk-4.0/'
  else Result := '/usr/include/gtk-3.0/';
end;

function CGtkStem: AnsiString;
{ ...and the matching library stem, which CHeaderSoname turns into a soname.
  GTK 2's stem is `gtk-x11-2.0' rather than `gtk-2': the library is
  libgtk-x11-2.0.so.0, so the stem is not derivable from the version number and
  a table is the honest way to say that. }
begin
  if CGtkVersion = 2 then Result := 'gtk-x11-2.0'
  else if CGtkVersion = 4 then Result := 'gtk-4'
  else Result := 'gtk-3';
end;

function CHeaderStem(const name: AnsiString; var stem: AnsiString): Boolean;
var lo: AnsiString;
begin
  lo := LowerCase(name);
  Result := True;
  stem := lo;
  if (lo = 'ctype') or (lo = 'errno') or (lo = 'locale') or
     (lo = 'math_ext') or (lo = 'setjmp') or (lo = 'signal') or
     (lo = 'stdio') or (lo = 'stdlib') or (lo = 'string') or
     (lo = 'unistd') or (lo = 'wchar') or (lo = 'wctype') or
     (lo = 'arpa/inet') or (lo = 'netinet/in') or
     (lo = 'sys/socket') or (lo = 'sys/types') or
     (lo = 'sys/_types') or (lo = 'sys/cdefs') or
     { the rest of what libc.so itself exports: with these left out,
       --system-libs=c took stdio from the host and time(), stat() and open()
       from crtl, whose own bridge is not there then
       bug-c-system-libs-c-takes-some-of-libc-from-crtl }
     (lo = 'time') or (lo = 'fcntl') or (lo = 'dirent') or (lo = 'poll') or
     (lo = 'pwd') or (lo = 'grp') or (lo = 'termios') or (lo = 'strings') or
     (lo = 'sys/stat') or (lo = 'sys/time') or (lo = 'sys/wait') or
     (lo = 'sys/mman') or (lo = 'sys/ioctl') or (lo = 'sys/select') or
     (lo = 'sys/uio') or (lo = 'sys/resource') or (lo = 'sys/utsname') then
    stem := 'c'
  else if (lo = 'math') or (lo = 'm') then
    stem := 'm'
  else if lo = 'gtk3_c' then
    { FOLLOWS THE SELECTOR, despite the `3' in the name, and that is deliberate.
      The C include list is FLAT AND GLOBAL -- there is no per-unit search path
      -- so one compilation has exactly one GTK's headers. Pinning this alias to
      GTK 3 while --gtk=2 moved the include root would hand it GTK 2's headers
      against libgtk-3.so.0, which is precisely the mismatch this feature exists
      to make unrepresentable. The flag wins and the two halves stay coherent.
      The name is a known wart, not an oversight: the ruling records that `gtk',
      `gtk3_c' and `gtk3' live in three different namespaces (two C aliases and
      a Pascal unit) and that renaming without fixing that just moves the
      confusion. }
    stem := CGtkStem
  else if lo = 'gtk' then
    { Selector-driven; GTK 3 by default, ruled 2026-08-31. `gtk` and `gtk3_c` now name the same library on
      purpose. NOTE these are not the parallel names they look like: `gtk` and
      `gtk3_c` are C-header ALIASES resolved here, while `gtk3` is a real Pascal
      unit (lib/pcl/gtk3.pas) that this map never sees -- so `uses gtk3` finds a
      source file, not an alias. Renaming without fixing that just moves the
      confusion; see decide-which-gtk-a-bare-gtk-gtk-h-means.
      The `gtk-x11-2.0` stem is intentionally LEFT in the soname map and the
      system-lib set below: nothing produces it from a `uses` clause any more, but
      it is still a valid stem to name explicitly, and deleting a mapping because
      one caller stopped using it is deleting code believed dead rather than
      verified dead -- and --gtk=2 now produces it again, so it is live. }
    stem := CGtkStem
  else if (lo = 'stddef') or (lo = 'stdint') or (lo = 'stdbool') or
          (lo = 'stdarg') or (lo = 'limits') or (lo = 'assert') then
    stem := 'c'
  else if Length(lo) = 0 then
    Result := False;
end;

{ ===== Host soname discovery =================================================

  A library name (`libz.so`) has to become the versioned DT_NEEDED name the
  loader will actually accept (`libz.so.1`). Until now that came from a
  hardcoded table of eight libraries, and everything else got the unversioned
  spelling, which links against the -dev symlink when it exists and fails on a
  machine that only has the runtime package.

  The self-hosted compiler has no execve, so pkg-config / `ldconfig -p` are out
  of reach. But the answer they would print is in /etc/ld.so.cache, which is a
  plain file: the loader's own name -> path index. Reading it needs no new
  capability and no host-specific configuration.

  Format (glibc's `cache_file_new`, the only one glibc has written for years):

    offset  size  field
    0       17    magic "glibc-ld.so.cache"   (not NUL-terminated)
    17      3     version "1.1"
    20      4     nlibs
    24      4     len_strings
    28      4     flags/padding
    32      4     extension_offset
    36      12    unused
    48      24*n  entries: int32 flags, uint32 key, uint32 value, uint32 osver,
                  uint64 hwcap  — key/value are FILE-relative string offsets

  `key` is the soname, `value` the resolved path. We want the key only: the
  compiler emits a DT_NEEDED name, it never opens the library.

  Every read is bounds-checked against the actual file length rather than
  trusting the header — this parses a file written by something else, and a
  compiler that segfaults on a truncated /etc/ld.so.cache would be a worse bug
  than the one this fixes. }

function LdCacheU32(off: Integer): Int64;
{ Little-endian u32 at 1-based `off`. Returns -1 when the read would run past
  the end, which every caller treats as "give up on the cache". }
begin
  LdCacheU32 := -1;
  if (off < 1) or (off + 3 > Length(LdCacheBody)) then Exit;
  LdCacheU32 := Int64(Ord(LdCacheBody[off])) +
                Int64(Ord(LdCacheBody[off + 1])) * 256 +
                Int64(Ord(LdCacheBody[off + 2])) * 65536 +
                Int64(Ord(LdCacheBody[off + 3])) * 16777216;
end;

procedure LdCacheLoad;
var pth: AnsiString;
begin
  if LdCacheLoaded then Exit;
  LdCacheLoaded := True;
  LdCacheBody := '';
  { NATIVE ONLY. The host's library set says nothing about a cross target's, and
    silently linking an aarch64 binary against this machine's soname list is the
    kind of wrong answer that shows up as a runtime loader error on a different
    machine. Same rule the C include-path defaults follow. }
  if TargetArch <> TARGET_X86_64 then Exit;
  { HOSTLESS TOO. --no-host-include says "compile as a target with nothing of
    the host's would": the host's library set is exactly as foreign to it as the
    host's headers. Without this, a --system-libs object (every rump unit) named
    the soname the host's cache gave for its header's stem -- libacl.so.1 for
    <sys/acl.h> here, nothing on Rainyday -- and rumpnic built on site differed
    from the same build on the host in those bytes.
    bug-c-no-host-include-still-reads-the-hosts-ld-so-cache }
  if NoHostInc or (PxxGetEnv('PXX_NO_HOST_INCLUDE') = '1') then Exit;
  pth := '/etc/ld.so.cache';
  LoadInput(pth, LdCacheBody);
end;

function LdCacheStringAt(off: Integer; var out_: AnsiString): Boolean;
{ The NUL-terminated string at 0-based FILE offset `off`. }
var i, j, n: Integer;
begin
  LdCacheStringAt := False;
  out_ := '';
  n := Length(LdCacheBody);
  i := off + 1;                       { 0-based file offset -> 1-based string }
  if (i < 1) or (i > n) then Exit;
  { Find the NUL, then ONE Copy. Appending a character at a time allocated per
    character, and every lookup reads every key: that was most of a C unit's
    compile once its headers asked per declaration (Rainyday 0050). }
  j := i;
  while (j <= n) and (LdCacheBody[j] <> Chr(0)) do Inc(j);
  out_ := Copy(LdCacheBody, i, j - i);
  LdCacheStringAt := j <= n;          { unterminated => the file is truncated }
end;

{ THE CACHE DECODED ONCE. The lookups below used to re-read every entry's key
  out of the file image on every call -- a string built per entry, plus a Copy
  and a LowerCase of its prefix -- and a C unit asks once per distinct header.
  NetBSD's rump units include hundreds of headers, and those scans were 40
  percent of their compile (Rainyday 0050). Each entry's key and path are
  decoded once; an exact-key chain and two prefix chains (through the first
  `.so.`, as spelled and lowered) answer the common questions without a scan.
  Chains run in CACHE ORDER, so "first in cache order" means what it meant.

  The truncation rules are the scans' own: the key scan stops at the first
  entry whose key cannot be read (LdIdxKeyStop), the path scan at the first
  entry whose key or path offset cannot be read (LdIdxPathStop), and an entry
  whose path string cannot be read is skipped (LdIdxValOk). }
var
  LdIdxBuilt: Boolean;
  LdIdxN, LdIdxKeyStop, LdIdxPathStop: Integer;
  LdIdxKey, LdIdxVal, LdIdxLo: array of AnsiString;
  LdIdxValOk: array of Boolean;
  LdIdxExactHead, LdIdxPreHead, LdIdxPreLoHead: array of Integer;
  LdIdxExactNext, LdIdxPreNext, LdIdxPreLoNext: array of Integer;

function LdIdxSoPrefix(const k: AnsiString): AnsiString;
{ `k` through its first `.so.`, or '' when it has none. }
var p: Integer;
begin
  p := Pos('.so.', k);
  if p = 0 then Result := '' else Result := Copy(k, 1, p + 3);
end;

procedure LdIdxChain(const k: AnsiString; i: Integer; var head, next: array of Integer);
var h: Integer;
begin
  h := StrHashOf(k) and (Length(head) - 1);
  next[i] := head[h];
  head[h] := i;
end;

procedure LdIdxBuild;
var nlibs, i, entOff, m: Integer;
    keyOff, valOff: Int64;
    k, v, pre: AnsiString;
    keyDone, pathDone: Boolean;
begin
  if LdIdxBuilt then Exit;
  LdIdxBuilt := True;
  LdIdxN := 0; LdIdxKeyStop := 0; LdIdxPathStop := 0;
  LdCacheLoad;
  if Length(LdCacheBody) < 48 then Exit;
  if Copy(LdCacheBody, 1, 17) <> 'glibc-ld.so.cache' then Exit;
  if Copy(LdCacheBody, 18, 3) <> '1.1' then Exit;
  nlibs := Integer(LdCacheU32(21));
  if (nlibs <= 0) or (48 + nlibs * 24 > Length(LdCacheBody)) then Exit;
  SetLength(LdIdxKey, nlibs); SetLength(LdIdxVal, nlibs);
  SetLength(LdIdxLo, nlibs); SetLength(LdIdxValOk, nlibs);
  keyDone := False; pathDone := False;
  for i := 0 to nlibs - 1 do
  begin
    entOff := 49 + i * 24;
    keyOff := LdCacheU32(entOff + 4);
    valOff := LdCacheU32(entOff + 8);
    if (keyOff < 0) or (valOff < 0) then pathDone := True;
    if (keyOff < 0) or not LdCacheStringAt(Integer(keyOff), k) then
    begin
      keyDone := True;
      pathDone := True;
    end;
    if keyDone then Break;
    LdIdxKey[i] := k;
    LdIdxLo[i] := LowerCase(k);
    LdIdxValOk[i] := (valOff >= 0) and LdCacheStringAt(Integer(valOff), v);
    if LdIdxValOk[i] then LdIdxVal[i] := v else LdIdxVal[i] := '';
    LdIdxKeyStop := i + 1;
    if not pathDone then LdIdxPathStop := i + 1;
  end;
  LdIdxN := LdIdxKeyStop;
  m := 64;
  while m < 2 * LdIdxN do m := m * 2;
  SetLength(LdIdxExactHead, m); SetLength(LdIdxPreHead, m); SetLength(LdIdxPreLoHead, m);
  for i := 0 to m - 1 do
  begin
    LdIdxExactHead[i] := -1; LdIdxPreHead[i] := -1; LdIdxPreLoHead[i] := -1;
  end;
  SetLength(LdIdxExactNext, LdIdxN + 1); SetLength(LdIdxPreNext, LdIdxN + 1);
  SetLength(LdIdxPreLoNext, LdIdxN + 1);
  { pushed in REVERSE, so every chain reads in cache order }
  for i := LdIdxN - 1 downto 0 do
  begin
    LdIdxPreNext[i] := -1; LdIdxPreLoNext[i] := -1; LdIdxExactNext[i] := -1;
    if i < LdIdxPathStop then LdIdxChain(LdIdxKey[i], i, LdIdxExactHead, LdIdxExactNext);
    pre := LdIdxSoPrefix(LdIdxKey[i]);
    if pre <> '' then LdIdxChain(pre, i, LdIdxPreHead, LdIdxPreNext);
    pre := LdIdxSoPrefix(LdIdxLo[i]);
    if pre <> '' then LdIdxChain(pre, i, LdIdxPreLoHead, LdIdxPreLoNext);
  end;
end;

function LdCacheFindSonameScan(const unversioned: AnsiString; var soname: AnsiString): Boolean;
{ `libz.so` -> `libz.so.1` when the host has one. Only a VERSIONED key counts:
  an exact `libz.so` hit is the -dev symlink, which is what we would have
  emitted anyway, so it is not an answer worth preferring over the table.

  CASE-INSENSITIVE SECOND PASS, AND IT IS A FALLBACK, NOT A RELAXATION. The
  stem we are handed comes from a header's FILE NAME, and a file name is not
  the library's name: `/usr/include/GL/gl.h` gives the stem `gl` while the
  library is `libGL.so.1`, because the capitals live in the DIRECTORY, which
  the resolver strips before anything gets here. So an exact lookup asks the
  host a question the host cannot answer, and the caller then emits `libgl.so`
  -- a name no loader will ever find, in a binary that compiles GREEN and dies
  at exec.

  An EXACT hit always wins: this scans the whole table and only returns a
  case-insensitive hit when no exact one was seen, so no answer that resolves
  today can change. That is the property that makes this safe to add rather
  than a policy to argue about.

  Measured 2026-09-10 on this box: 1417 distinct cache keys, of which 176 carry
  an uppercase letter (libGL, libGLU, libEGL, libFLAC, libICE, libLLVM,
  libOpenCL, libSDL2-2.0, ...), and ZERO pairs differ only by case -- so the
  fallback is unambiguous here and reaches a population two orders of magnitude
  larger than the one library the ticket was filed about. Where a host DOES
  hold two keys differing only in case and neither matches exactly, this takes
  the first in cache order. That is a guess, and it is strictly better than
  today's answer, which is a name that is not in the cache at all. }
var i, h: Integer;
    key, want, wantLo, ciHit: AnsiString;
begin
  LdCacheFindSonameScan := False;
  LdIdxBuild;
  if LdIdxN = 0 then Exit;
  want := unversioned + '.';          { the version suffix must be present }
  wantLo := LowerCase(want);
  ciHit := '';
  { THE INDEXED PATH, when `want` ends in its only `.so.`: a key starts with
    `want` exactly when its own first `.so.` ends there, so the prefix chain
    holds every candidate, in cache order. Anything else takes the scan. }
  if (Length(want) >= 4) and (Pos('.so.', want) = Length(want) - 3) then
  begin
    h := StrHashOf(want) and (Length(LdIdxPreHead) - 1);
    i := LdIdxPreHead[h];
    while i >= 0 do
    begin
      key := LdIdxKey[i];
      if (Length(key) > Length(want)) and (Copy(key, 1, Length(want)) = want) then
      begin
        soname := key;
        LdCacheFindSonameScan := True;
        Exit;                         { exact: nothing later can beat it }
      end;
      i := LdIdxPreNext[i];
    end;
    h := StrHashOf(wantLo) and (Length(LdIdxPreLoHead) - 1);
    i := LdIdxPreLoHead[h];
    while i >= 0 do
    begin
      if (Length(LdIdxKey[i]) > Length(want)) and (Copy(LdIdxLo[i], 1, Length(want)) = wantLo) then
      begin
        soname := LdIdxKey[i];
        LdCacheFindSonameScan := True;
        Exit;                         { the FIRST case-insensitive hit }
      end;
      i := LdIdxPreLoNext[i];
    end;
    Exit;
  end;
  for i := 0 to LdIdxKeyStop - 1 do
  begin
    key := LdIdxKey[i];
    if Length(key) > Length(want) then
    begin
      if Copy(key, 1, Length(want)) = want then
      begin
        soname := key;
        LdCacheFindSonameScan := True;
        Exit;                         { exact: nothing later can beat it }
      end;
      if (Length(ciHit) = 0) and (Copy(LdIdxLo[i], 1, Length(want)) = wantLo) then
        ciHit := key;
    end;
  end;
  { A truncated cache stops the decode rather than the answer, so a
    case-insensitive hit found before the truncation is still returned -- the
    alternative is discarding a correct answer because of a defect further
    down a file we did not write. }
  if Length(ciHit) > 0 then
  begin
    soname := ciHit;
    LdCacheFindSonameScan := True;
  end;
end;

function LdCacheFindSoname(const unversioned: AnsiString; var soname: AnsiString): Boolean; forward;

function ResolveHostSoname(const unversioned: AnsiString): AnsiString;
{ The one funnel: hand it the unversioned spelling, get back what the loader on
  this machine actually answers to, or the same string when it cannot be found.
  Callers do not branch on whether the library is "known" — that double case is
  precisely what the hardcoded table was. }
var found: AnsiString;
begin
  ResolveHostSoname := unversioned;
  if LdCacheFindSoname(unversioned, found) then ResolveHostSoname := found;
end;

function LdCacheHasKey(const soname: AnsiString): Boolean;
{ Is this EXACT name one the loader on this box can already resolve? Unlike
  LdCacheFindSoname this accepts an unversioned key too: `libz.so` being present
  as the -dev symlink is not the answer we PREFER, but it is an answer the
  loader will accept, so a binary naming it is not broken. }
var nlibs, i, entOff: Integer;
    keyOff: Int64;
    key: AnsiString;
begin
  LdCacheHasKey := False;
  LdCacheLoad;
  if Length(LdCacheBody) < 48 then Exit;
  if Copy(LdCacheBody, 1, 17) <> 'glibc-ld.so.cache' then Exit;
  if Copy(LdCacheBody, 18, 3) <> '1.1' then Exit;
  nlibs := Integer(LdCacheU32(21));
  if (nlibs <= 0) or (48 + nlibs * 24 > Length(LdCacheBody)) then Exit;
  for i := 0 to nlibs - 1 do
  begin
    entOff := 49 + i * 24;
    keyOff := LdCacheU32(entOff + 4);
    if keyOff < 0 then Exit;
    if not LdCacheStringAt(Integer(keyOff), key) then Exit;
    if key = soname then
    begin
      LdCacheHasKey := True;
      Exit;
    end;
  end;
end;

function LdCacheUsable: Boolean;
{ Can this box answer the question at all? FALSE when cross-compiling (the host's
  library set says nothing about a target's), when /etc/ld.so.cache is absent or
  unreadable, or when it is not the glibc 1.1 format. Every caller treats FALSE
  as "do not diagnose" -- an uninformed guard that fires is worse than one that
  stays quiet, because it refuses builds it knows nothing about. }
begin
  LdCacheUsable := False;
  LdCacheLoad;
  if Length(LdCacheBody) < 48 then Exit;
  if Copy(LdCacheBody, 1, 17) <> 'glibc-ld.so.cache' then Exit;
  if Copy(LdCacheBody, 18, 3) <> '1.1' then Exit;
  LdCacheUsable := Integer(LdCacheU32(21)) > 0;
end;

{ ===== Does this library ANSWER? =============================================

  Everything above answers "does this library EXIST", which is the guard
  RegisterExternal has today. It is not enough for the one thing that would
  make a header's DIRECTORY usable as the library key.

  The directory is by far the better key: measured 2026-09-10 over every .h in
  a /usr/include subdirectory on this box (7269 of them), the FILE stem
  resolves for 120 and the DIRECTORY resolves for 1472 more. `SDL2/SDL.h` is
  reduced to the stem `SDL` before anything gets here (GetFileBaseName, see
  ResolveUsesUnitSource), so the compiler synthesises `libsdl.so`, which no
  loader answers to.

  It cannot ship as a plain fallback, and the counterexample is measured rather
  than feared. `/usr/include/net/if.h` is a glibc header whose symbols are in
  libc; `libnet.so.9` is an unrelated packet-crafting library that IS installed
  here. A directory-derived guess there passes the exists check, links, loads,
  and dies on `undefined symbol` in a library the user never named -- trading a
  LOUD failure for a QUIET one, which is a regression even though the rule is
  right for every other directory on the box.

  So the guard is upgraded at the same choke point, from "does this library
  exist" to "does this library export the symbol we are about to import from
  it". That is a strictly stronger question, it needs no new capability -- a
  .so's .dynsym is the same kind of plain-file read the ld.so.cache parser
  already does -- and it is what makes the directory key safe rather than what
  makes it correct. Measured on the two rows that matter:
  libSDL2-2.0.so.0 exports SDL_Init / SDL_CreateWindow / SDL_GL_SwapWindow;
  libnet.so.9 exports ZERO of net/if.h's four (if_nametoindex is in libc).

  THE CACHE HOLDS MORE THAN ONE ARCHITECTURE UNDER ONE KEY, and this is the
  first code that ever opens the path beside a key, so it is the first code
  that can be wrong about it. Measured here: libSDL2-2.0.so.0, libGL.so.1,
  libEGL.so.1, libFLAC.so.14 and libnettle.so.8 each appear TWICE, once
  /usr/lib/x86_64-linux-gnu and once /usr/lib/i386-linux-gnu. Both twins export
  the symbol, so the dynsym check alone cannot separate them and would happily
  answer correctly about the wrong machine. The class byte is the only thing
  that does. }

function LdCacheNativePathForScan(const key: AnsiString; var libpath: AnsiString): Boolean;
{ The on-disk path for an EXACT cache key, of this machine's own architecture.

  A hardcoded /usr/lib/x86_64-linux-gnu/libc.so.6 would be a name standing in
  for the thing it names: multiarch layout is a distribution's choice, and on a
  box that puts it elsewhere the hardcoded string does not error — it simply
  reads as "libc does not export this", which is a wrong answer wearing the
  shape of a right one. The cache is the loader's own index; ask it.

  The class check is the same one and for the same reason: libc.so.6 has an
  i386 twin under this key on any multiarch box. }
var i, h: Integer;
begin
  LdCacheNativePathForScan := False;
  LdIdxBuild;
  if LdIdxN = 0 then Exit;
  h := StrHashOf(key) and (Length(LdIdxExactHead) - 1);
  i := LdIdxExactHead[h];
  while i >= 0 do
  begin
    if (LdIdxKey[i] = key) and LdIdxValOk[i] then
    begin
      ElfLoadMemo(LdIdxVal[i]);
      if ElfIsNative64(DynSymMemoBody) then
      begin
        libpath := LdIdxVal[i];
        LdCacheNativePathForScan := True;
        Exit;
      end;
    end;
    i := LdIdxExactNext[i];
  end;
end;

function LdCacheDirCandidateScan(const dirName: AnsiString;
                             var soname, libpath: AnsiString): Boolean;
{ The cache entry a header's DIRECTORY names, with the PATH beside it -- the
  field LdCacheFindSoname discards, because until now nothing opened the file.

  TWO PASSES, STRICT FIRST, AND THE ORDER IS WHAT MAKES THE SECOND ONE FREE.
  Pass 1 is exactly the existing rule, `lib<dir>.so.`. Pass 2 additionally
  allows a `-` where that rule demands the `.`, which is the only way to reach
  `libSDL2-2.0.so.0` -- no prefix rule spelled `SDL` or `SDL2` gets there, and
  it is the library the whole SDL chain is blocked on.

  Measured 2026-09-10 across all 110 header-bearing /usr/include
  subdirectories on this box. Pass 2 gains an answer for exactly TWO of them,
  SDL and SDL2, and CHANGES an answer for none -- so nothing that resolves
  today can move. Its cost is real but is bought off by the ordering: run
  unconditionally it would widen `xcb` from 1 candidate to 20 (libxcb-dri2,
  -glx, -randr, ...), harfbuzz from 1 to 5, cairo and pulse from 1 to 3,
  and 46 extra cache entries would become candidates box-wide. Every one of
  those directories is answered by pass 1, so running pass 2 only on a pass-1
  MISS leaves the true added cost at two libraries.

  Exact case beats case-insensitive within a pass, the same property
  LdCacheFindSoname states for itself. A key with no version (`libtcl8.6.so`,
  the -dev symlink) is not an answer in either pass: it is what we would have
  emitted anyway. }
var nlibs, i, entOff, pass: Integer;
    keyOff, valOff: Int64;
    key, val, want, wantLo, body: AnsiString;
    ok: Boolean;
    j: Integer;
begin
  LdCacheDirCandidateScan := False;
  if Length(dirName) = 0 then Exit;
  LdCacheLoad;
  if Length(LdCacheBody) < 48 then Exit;
  if Copy(LdCacheBody, 1, 17) <> 'glibc-ld.so.cache' then Exit;
  if Copy(LdCacheBody, 18, 3) <> '1.1' then Exit;
  nlibs := Integer(LdCacheU32(21));
  if (nlibs <= 0) or (48 + nlibs * 24 > Length(LdCacheBody)) then Exit;

  want := 'lib' + dirName;
  wantLo := LowerCase(want);
  for pass := 0 to 1 do
  begin
    for i := 0 to nlibs - 1 do
    begin
      entOff := 49 + i * 24;
      keyOff := LdCacheU32(entOff + 4);
      valOff := LdCacheU32(entOff + 8);
      if (keyOff < 0) or (valOff < 0) then Break;
      if not LdCacheStringAt(Integer(keyOff), key) then Break;
      if Length(key) <= Length(want) then Continue;
      if LowerCase(Copy(key, 1, Length(want))) <> wantLo then Continue;
      { pass 0: the existing rule. pass 1: a `-` where it wants the `.`. }
      if pass = 0 then
      begin
        if Copy(key, Length(want) + 1, 4) <> '.so.' then Continue;
      end
      else
      begin
        if key[Length(want) + 1] <> '-' then Continue;
        ok := False;
        for j := Length(want) + 1 to Length(key) - 3 do
          if Copy(key, j, 4) = '.so.' then ok := True;
        if not ok then Continue;      { unversioned: not an answer }
      end;
      if not LdCacheStringAt(Integer(valOff), val) then Continue;
      { THE CLASS BYTE, and it is load-bearing rather than defensive. The same
        key appears once per architecture on a multiarch box, both twins export
        the symbol, and this is the only thing that tells them apart. }
      ElfLoadMemo(val);
      if not ElfIsNative64(DynSymMemoBody) then Continue;
      { An EXACT-case hit ends the search. A case-insensitive one is recorded
        only if nothing is recorded yet -- FIRST in cache order, matching what
        LdCacheFindSoname does -- and an exact hit later in the pass still
        overwrites it. Without the guard the LAST case-insensitive entry would
        win, which on a multiarch box is the i386 row for keys whose twins
        differ, and that is the wrong answer arrived at silently. }
      if Copy(key, 1, Length(want)) = want then
      begin
        soname := key;
        libpath := val;
        LdCacheDirCandidateScan := True;
        Exit;
      end;
      if not LdCacheDirCandidateScan then
      begin
        soname := key;
        libpath := val;
        LdCacheDirCandidateScan := True;
      end;
    end;
    if LdCacheDirCandidateScan then Exit;  { pass 0 answered: never widen }
  end;
end;

{ ONE ANSWER PER QUESTION FOR THE WHOLE COMPILE. Each of the three lookups
  above walks every entry of /etc/ld.so.cache (about 1400 here, a string read
  and a compare each), the cache does not change while we run, and the answer
  depends only on the argument. A C unit asks per DECLARATION: NetBSD's rump
  headers asked thousands of times per file, which was most of a 6.6 s compile
  of if_wm-sized units (Rainyday 0050/0060). Keyed by a kind letter plus the
  argument; a hashed open-addressed table, doubled at half full. }
var
  LdMemoKeys, LdMemoA, LdMemoB: array of AnsiString;
  LdMemoOk: array of Boolean;
  LdMemoCount: Integer;
  LdMemoSlot: array of Integer;

function LdMemoFind(const k: AnsiString): Integer;
var h, m: Integer;
begin
  Result := -1;
  m := Length(LdMemoSlot);
  if m = 0 then Exit;
  h := StrHashOf(k) and (m - 1);
  while LdMemoSlot[h] >= 0 do
  begin
    if LdMemoKeys[LdMemoSlot[h]] = k then begin Result := LdMemoSlot[h]; Exit; end;
    h := (h + 1) and (m - 1);
  end;
end;

procedure LdMemoPlace(idx: Integer);
var h, m: Integer;
begin
  m := Length(LdMemoSlot);
  h := StrHashOf(LdMemoKeys[idx]) and (m - 1);
  while LdMemoSlot[h] >= 0 do h := (h + 1) and (m - 1);
  LdMemoSlot[h] := idx;
end;

procedure LdMemoAdd(const k: AnsiString; ok: Boolean; const a, b: AnsiString);
var i, m, e: Integer;
begin
  if LdMemoCount >= Length(LdMemoKeys) then
  begin
    m := 2 * Length(LdMemoKeys);
    if m < 32 then m := 32;
    SetLength(LdMemoKeys, m); SetLength(LdMemoA, m);
    SetLength(LdMemoB, m); SetLength(LdMemoOk, m);
  end;
  if 2 * (LdMemoCount + 1) > Length(LdMemoSlot) then
  begin
    m := 2 * Length(LdMemoSlot);
    if m < 64 then m := 64;
    SetLength(LdMemoSlot, m);
    for i := 0 to m - 1 do LdMemoSlot[i] := -1;
    for i := 0 to LdMemoCount - 1 do LdMemoPlace(i);
  end;
  e := LdMemoCount;
  LdMemoKeys[e] := k; LdMemoOk[e] := ok; LdMemoA[e] := a; LdMemoB[e] := b;
  Inc(LdMemoCount);
  LdMemoPlace(e);
end;

function LdCacheFindSoname(const unversioned: AnsiString; var soname: AnsiString): Boolean;
var e: Integer; r: AnsiString;
begin
  e := LdMemoFind('F' + unversioned);
  if e < 0 then
  begin
    r := '';
    LdMemoAdd('F' + unversioned, LdCacheFindSonameScan(unversioned, r), r, '');
    e := LdMemoCount - 1;
  end;
  Result := LdMemoOk[e];
  if Result then soname := LdMemoA[e];
end;

function LdCacheNativePathFor(const key: AnsiString; var libpath: AnsiString): Boolean;
var e: Integer; r: AnsiString;
begin
  e := LdMemoFind('N' + key);
  if e < 0 then
  begin
    r := '';
    LdMemoAdd('N' + key, LdCacheNativePathForScan(key, r), r, '');
    e := LdMemoCount - 1;
  end;
  Result := LdMemoOk[e];
  if Result then libpath := LdMemoA[e];
end;

function LdCacheDirCandidate(const dirName: AnsiString;
                             var soname, libpath: AnsiString): Boolean;
var e: Integer; a, b: AnsiString;
begin
  e := LdMemoFind('D' + dirName);
  if e < 0 then
  begin
    a := ''; b := '';
    LdMemoAdd('D' + dirName, LdCacheDirCandidateScan(dirName, a, b), a, b);
    e := LdMemoCount - 1;
  end;
  Result := LdMemoOk[e];
  if Result then begin soname := LdMemoA[e]; libpath := LdMemoB[e]; end;
end;

function CHeaderDirName(const path: AnsiString): AnsiString;
{ The immediate parent DIRECTORY of a resolved header path -- `SDL2` for
  /usr/include/SDL2/SDL.h -- which is the key the file name threw away.

  Not restricted to /usr/include, and that is deliberate rather than lax. A
  `-I` root can put a package's headers anywhere (this box alone has
  /usr/lib/x86_64-linux-gnu/... roots in the default list), so a path test
  would refuse the very layouts the feature is for. A directory that names
  nothing simply produces no cache candidate, and one that names a library by
  coincidence still has to EXPORT the symbol before anything is accepted --
  the guess is checked, not trusted. }
var i, lastSlash, prevSlash: Integer;
begin
  CHeaderDirName := '';
  lastSlash := 0; prevSlash := 0;
  for i := 1 to Length(path) do
    if path[i] = '/' then
    begin
      prevSlash := lastSlash;
      lastSlash := i;
    end;
  if (lastSlash = 0) or (prevSlash = 0) then Exit;   { no subdirectory to speak of }
  for i := prevSlash + 1 to lastSlash - 1 do
    AppendChar(CHeaderDirName, path[i]);
end;

procedure CNoteSynthLibIfMissing(const soname, header, hdrDir: AnsiString);
{ Remember a soname the compiler INVENTED from a header's file name and that
  this host cannot resolve. Consumed by RegisterExternal, which is the choke
  point where an external actually becomes a DT_NEEDED. See CSynthMissingLibs
  in defs.inc for why provenance decides membership.

  `hdrDir` is the header's own directory, carried along unresolved. It is NOT
  resolved here: an import whose symbols are never referenced emits no
  DT_NEEDED and needs no library at all, so opening .so files at import time
  would spend the I/O on programs that do not have the defect. RegisterExternal
  asks for it when, and only when, a symbol actually needs a library. }
var i: Integer;
begin
  if Length(soname) = 0 then Exit;
  if not LdCacheUsable then Exit;
  if LdCacheHasKey(soname) then Exit;
  for i := 0 to CSynthMissingCount - 1 do
    if CSynthMissingLibs[i] = soname then Exit;
  { Over the cap we simply stop recording: the consequence is a missing
    diagnostic, never a wrong one, which is the safe direction for a guard. }
  if CSynthMissingCount >= MAX_C_INCLUDE_DIRS then Exit;
  CSynthMissingLibs[CSynthMissingCount] := soname;
  CSynthMissingHdrs[CSynthMissingCount] := header;
  CSynthDirName[CSynthMissingCount] := hdrDir;
  CSynthDirLib[CSynthMissingCount] := '';
  CSynthDirPath[CSynthMissingCount] := '';
  CSynthDirState[CSynthMissingCount] := 0;
  Inc(CSynthMissingCount);
end;

function CSynthDirAnswersFor(const soname, sym: AnsiString;
                             var better: AnsiString): Boolean;
{ THE UPGRADE, and the whole ticket lives in this one function.

  `soname` is a name the compiler invented from a header's FILE name and that
  this host cannot resolve -- so the build as it stands dies at exec, and
  RegisterExternal is about to say so. Before it does: does the header's
  DIRECTORY name a library on this box that actually EXPORTS `sym`?

  Yes -> hand back that soname and let the import through. It is not a guess
  that happens to look right; it is the loader's own index saying this machine
  has a library, of the right architecture, that answers to this name and
  defines this symbol.

  No -> False, and the caller's diagnostic stands. `net/if.h` is the row that
  makes this necessary: `libnet.so.9` IS installed here and exports none of
  that header's symbols, so a directory rule without this check would link and
  die on `undefined symbol` -- a quiet failure where there was a loud one.

  The cache scan and the ELF class check are memoised per header (state 1/2);
  the per-symbol .dynsym query is not, because it is the actual question and
  each symbol deserves its own answer. Its file read is memoised instead. }
var i: Integer;
    cand, candPath: AnsiString;
begin
  CSynthDirAnswersFor := False;
  for i := 0 to CSynthMissingCount - 1 do
    if CSynthMissingLibs[i] = soname then
    begin
      if CSynthDirState[i] = 0 then
      begin
        if LdCacheDirCandidate(CSynthDirName[i], cand, candPath) then
        begin
          CSynthDirLib[i] := cand;
          CSynthDirPath[i] := candPath;
          CSynthDirState[i] := 1;
        end
        else
          CSynthDirState[i] := 2;
      end;
      if CSynthDirState[i] <> 1 then Exit;
      if ElfSoExportsSymbol(CSynthDirPath[i], sym) then
      begin
        better := CSynthDirLib[i];
        CSynthDirAnswersFor := True;
        Exit;
      end;
      { A SYMBOL THE HEADER'S OWN LIBRARY DOES NOT EXPORT IS NOT YET AN ERROR,
        and assuming otherwise is what a per-symbol reading of "does this
        library answer" gets wrong. System headers routinely RE-DECLARE libc's
        own functions: SDL_stdinc.h declares memcmp, and memcmp is libc's, so
        the first symbol `import SDL2/SDL.h` asks about is one libSDL2 has
        never exported and never should. Measured — it is the exact symbol this
        arm was written for.

        So ask the honest question about the SYMBOL rather than a stricter one
        about the library: which library on this box DEFINES it? The header's
        own when it exports it, libc or libm when they do. That is the same
        evidence standard one step wider, and it attributes memcmp to
        libc.so.6, which is both true and what the loader would resolve anyway.

        SCOPED to a header whose directory DID name a real library (state 1).
        Without that, a header naming no library at all keeps today's error,
        which is the right answer for it — this is not a general licence to
        satisfy any unresolved symbol out of libc. }
      if LdCacheNativePathFor('libc.so.6', candPath) and
         ElfSoExportsSymbol(candPath, sym) then
      begin
        better := 'libc.so.6';
        CSynthDirAnswersFor := True;
        Exit;
      end;
      if LdCacheNativePathFor('libm.so.6', candPath) and
         ElfSoExportsSymbol(candPath, sym) then
      begin
        better := 'libm.so.6';
        CSynthDirAnswersFor := True;
      end;
      Exit;
    end;
end;

function CSynthDirCandidateFor(const soname: AnsiString; var cand: AnsiString): Boolean;
{ Purely for the DIAGNOSTIC: was there a directory-derived library that simply
  did not answer? Naming it turns "no library answers to libsdl.so" into "and
  libnet.so.9, which your header's directory names, does not export it either",
  which is the difference between a dead end and a diagnosis. Never resolves
  anything itself -- only reports what CSynthDirAnswersFor already found. }
var i: Integer;
begin
  CSynthDirCandidateFor := False;
  for i := 0 to CSynthMissingCount - 1 do
    if CSynthMissingLibs[i] = soname then
    begin
      if CSynthDirState[i] = 1 then
      begin
        cand := CSynthDirLib[i];
        CSynthDirCandidateFor := True;
      end;
      Exit;
    end;
end;

function CSynthMissingHeaderFor(const soname: AnsiString; var header: AnsiString): Boolean;
var i: Integer;
begin
  CSynthMissingHeaderFor := False;
  for i := 0 to CSynthMissingCount - 1 do
    if CSynthMissingLibs[i] = soname then
    begin
      header := CSynthMissingHdrs[i];
      CSynthMissingHeaderFor := True;
      Exit;
    end;
end;

function LinkLibForSymbol(const sym: AnsiString): AnsiString;
{ The library of this source file's {$linklib} lines that exports sym; the last
  of them when none is known to (cross builds have no library to ask), and ''
  when the file names none. }
var i, src: Integer; so, path: AnsiString;
begin
  LinkLibForSymbol := '';
  src := PasSrcIdOfTok(TokPos - 1);
  for i := LinkLibCount - 1 downto 0 do
    if LinkLibSrc[i] = src then
    begin
      so := LinkLibName[i];
      if Pos('.so', so) > 0 then so := Copy(so, 1, Pos('.so', so) - 1);
      if (Length(so) > 3) and (Copy(so, 1, 3) = 'lib') then so := Copy(so, 4, Length(so) - 3);
      CSonameForStem(so, path);
      so := path;
      if LinkLibForSymbol = '' then LinkLibForSymbol := so;
      if LdCacheNativePathFor(so, path) and ElfSoExportsSymbol(path, sym) then
      begin
        LinkLibForSymbol := so;
        Exit;
      end;
    end;
end;

function CSonameForStem(const stem: AnsiString; var soname: AnsiString): Boolean;
var unver: AnsiString;
begin
  Result := True;
  { HOST FIRST, table second. The table is eight libraries' worth of guess about
    what a Linux box has; /etc/ld.so.cache is what this box actually has. Asking
    the host first is also what removes the double case — "known library" and
    "unknown library" stop being different code paths, so the next soname bump
    (libz.so.1 -> .2) needs no edit here at all. Falls through to the table when
    the cache is absent, unreadable, foreign, or cross-compiling. }
  ConcatThree('lib', LowerCase(stem), '.so', unver);
  if LdCacheFindSoname(unver, soname) then Exit;
  if CStemMatches(stem, 'c') then soname := 'libc.so.6'
  else if CStemMatches(stem, 'm') then soname := 'libm.so.6'
  else if CStemMatches(stem, 'pthread') then soname := 'libpthread.so.0'
  else if CStemMatches(stem, 'gtk-3') then soname := 'libgtk-3.so.0'
  else if CStemMatches(stem, 'gtk-4') then soname := 'libgtk-4.so.1'   { --gtk=4; the runtime lib ships even where the -dev headers do not }
  else if CStemMatches(stem, 'gtk-x11-2.0') then soname := 'libgtk-x11-2.0.so.0'
  else if CStemMatches(stem, 'dl') then soname := 'libdl.so.2'
  else if CStemMatches(stem, 'rt') then soname := 'librt.so.1'
  else if CStemMatches(stem, 'z') then soname := 'libz.so.1'
  { ...AND THE HEADER IS NOT NAMED `z.h`, WHICH IS WHY THE ROW ABOVE NEVER
    FIRED FOR IT. CStemMatches accepts `z` and `libz`; the stem of `zlib.h` is
    `zlib`, so `import zlib` derived `libzlib.so`, found nothing in the cache,
    and -- because zlib.h sits directly in /usr/include, where the directory
    rule has no library to offer -- was REFUSED at compile time. Measured
    2026-09-10 (frankuser): `import zlib` + `zlib.crc32` is a two-line repro
    needing no SDL2 and no window.
    THE STEM IS NOT THE LIBRARY NAME, and this table is where that keeps being
    assumed. `sqlite3.h` -> `libsqlite3.so` is the shape where the assumption
    happens to hold, and it holding is probably why the derivation survived --
    the first case anyone tried worked. A row per library is a point fix and is
    recorded as one on
    decide-c-should-a-libc-symbol-from-an-unresolvable-header-bind-to-libc,
    which now carries the measurement for the general answer: ask which library
    on this box EXPORTS the symbol. That resolves crc32 to libz and nothing
    else, out of 1439 native libraries. }
  else if CStemMatches(stem, 'zlib') then soname := 'libz.so.1'
  else if CStemMatches(stem, 'sqlite3') then soname := 'libsqlite3.so.0'
  else soname := unver;
end;

function CSonameForHeader(const name: AnsiString; var soname: AnsiString): Boolean;
var stem: AnsiString;
begin
  Result := CHeaderStem(name, stem);
  if Result then Result := CSonameForStem(stem, soname);
end;

function CHeaderDefaultSystem(const name: AnsiString): Boolean;
var stem: AnsiString;
begin
  Result := False;
  if not CHeaderStem(name, stem) then Exit;
  { pthread is NOT default-system: pxx ships a libc-free `<pthread.h>` + pthread.c
    shim over the PAL (lib/crtl, bridged via palpthread.pas), so `#include
    <pthread.h>` resolves to the project's own implementation like <stdio.h>/
    <math.h>. The real glibc libpthread is still available on demand via
    `--system-libs=pthread` (CSystemLibStemSelected below still honours it). }
  Result := CStemMatches(stem, 'gtk-3') or CStemMatches(stem, 'gtk-4') or
            CStemMatches(stem, 'gtk-x11-2.0') or CStemMatches(stem, 'dl') or
            CStemMatches(stem, 'rt') or CStemMatches(stem, 'z') or
            CStemMatches(stem, 'sqlite3');
end;

function CHeaderUsesSystemLib(const name: AnsiString): Boolean;
var stem: AnsiString;
begin
  { <stdarg.h> is COMPILER SUPPORT, not a library: its stdarg.c holds the
    __pxx_va_* helpers va_start/va_arg lower onto, which no system libc exports.
    Under --system-libs its impl was not pulled, so every variadic DEFINITION
    failed ("__pxx_va_start_impl is a pxx-internal runtime symbol and cannot be
    imported dynamically"). NetBSD's rump code builds with --system-libs.
    bug-c-builtin-va-list-needs-stdarg }
  if name = 'stdarg' then begin Result := False; Exit; end;
  Result := CUseSystemLibs or CHeaderDefaultSystem(name);
  if Result then Exit;
  if CHeaderStem(name, stem) then
    Result := CSystemLibStemSelected(stem);
end;

function CStemOfSoname(const soname: AnsiString): AnsiString;
{ `libz.so.1` -> `z`, `libgtk-x11-2.0.so.0` -> `gtk-x11-2.0`, `libc.so.6` -> `c`.
  Derived, not tabulated: this used to be a nine-line if-chain that listed the
  same sonames as CSonameForStem's table in the opposite direction, so any
  soname outside those nine — including every one the host cache can now supply,
  and every future version bump — answered "not selected" and silently ignored
  `--system-libs=<that lib>`. Deriving it is the only spelling that cannot drift
  from its sibling (devdocs/dev/normalise-dont-special-case.md). }
var i, cut: Integer;
    body: AnsiString;
begin
  body := soname;
  if (Length(body) > 3) and (Copy(body, 1, 3) = 'lib') then
    body := Copy(body, 4, Length(body) - 3);
  cut := 0;
  for i := 1 to Length(body) - 2 do
    if (body[i] = '.') and (body[i + 1] = 's') and (body[i + 2] = 'o') then
    begin
      cut := i;
      Break;
    end;
  if cut > 0 then body := Copy(body, 1, cut - 1);
  CStemOfSoname := body;
end;

function CSystemLibSelectedForSoname(const soname: AnsiString): Boolean;
begin
  Result := CUseSystemLibs;
  if Result then Exit;
  Result := CSystemLibStemSelected(CStemOfSoname(soname));
end;

procedure EnableExceptionRuntime;
begin
  if not ExceptionUsed then
  begin
    ExceptionUsed := True;
    BSS_EXC_TOP := BSSSize; Inc(BSSSize, 8);
    BSS_EXC_OBJ := BSSSize; Inc(BSSSize, 8);
    BSS_EXC_CLS := BSSSize; Inc(BSSSize, 8);
    BSS_EXC_ADDR := BSSSize; Inc(BSSSize, 8);
    EmitExceptionRuntime;
  end;
end;

procedure EnableCoroutineRuntime;
begin
  if not CoroutineUsed then
  begin
    CoroutineUsed := True;
    { CoSwitch saves/restores BSS_EXC_TOP, so the exception slot must exist even
      if the program itself has no try/except. }
    EnableExceptionRuntime;
    EmitCoroutineRuntime;
  end;
end;

{ Compiling a unit sets up and tears down PROC context of its own — CurProc,
  the frame size, the enclosing class. A NilPy `import` may appear inside a
  function body (Python allows one anywhere, and a `try: import x / except
  ImportError:` in a def is the standard optional-dependency idiom), so the
  compile can start while a proc body is half-emitted. Without this save the
  importing routine came back with the unit's leftovers: the def's own body
  never ran and the call returned whatever the last unit routine did — a
  `try: import math` in a def made every call return math's pi, silently
  (bug-nilpy-import-inside-def-clobbers-proc-context). }
procedure ParseUsesUnitBody(const name: AnsiString;
  diagLine: Integer; const diagSpell: AnsiString); forward;

{ The two HOST-HEADER probes of the unit resolver, in one place because they are
  now called from two positions: early for every non-NilPy frontend, and late
  for NilPy (after the .py/.npy library lookup and the mimic_ shim, so a Python
  stdlib name that also names a C header does not lose to the header).
  Two call sites, one body — a second copy is exactly how the two positions
  would drift.
  bug-nilpy-python-import-resolves-against-c-headers }
procedure PyTryHostHeader(const cName: AnsiString; var path: AnsiString;
                          var content: AnsiString;
                          var isCUnit, isCHeader: Boolean);
{$ifndef PXX_NO_CFRONT}
var k: Integer;
{$endif}
begin
  if Length(content) > 0 then Exit;
{$ifndef PXX_NO_CFRONT}
  { PXX'S OWN HEADERS FIRST, and this procedure's NAME is the reason they were
    not. It probes /usr/include, it is called `PyTryHostHeader', and it is the
    ONLY header probe the unit resolver has -- so a header crtl SHIPS was
    invisible to `import <name>' while the very same name reached crtl's copy
    from an ordinary C `#include <name.h>'. Measured 2026-09-02: crtl has a
    4924-byte <stdlib.h>, a `.c` file including <stdlib.h> got it, and
    `import stdlib` from a .npy got glibc's.

    That is not just the wrong header, it is a MIXED CHAIN, and the mixture is
    what actually broke: glibc's stdlib.h pulled glibc's
    bits/libc-header-start.h, which asked for <features.h> and got CRTL's --
    deliberately empty, so __GLIBC__ stays undefined for busybox's makedev --
    and glibc's chain came out with no __GNUC_PREREQ. The next host header to
    use one, bits/floatn.h, then met `0 (4, 3)' inside an #if, three hops
    downstream of the cause. Keeping one universe per chain is the fix; making
    the preprocessor tolerate the other universe's headers is not.

    CIncludeDirs is walked rather than the crtl anchors being spelled out here:
    it is the SAME list the C `<>` search uses, so the PXX_HOME / ExeDir /
    stable-layout anchors have exactly one home and a user's -I can supply a
    header for an import too. AddDefaultCIncludeDirs is idempotent and Exits
    under -nostdinc. }
  AddDefaultCIncludeDirs;
  k := 0;
  while (Length(content) = 0) and (k < CIncludeDirCount) do
  begin
    ConcatThree(CIncludeDirs[k], cName, '.h', path);
    LoadInput(path, content);
    Inc(k);
  end;
{$endif}
  if Length(content) = 0 then
  begin
    ConcatThree('/usr/include/', cName, '.h', path);
    LoadInput(path, content);
  end;
  if Length(content) = 0 then
  begin
    ConcatThree(CGtkIncludeRoot + 'gtk/', cName, '.h', path);
    LoadInput(path, content);
  end;
  if Length(content) > 0 then begin isCUnit := True; isCHeader := True; end;
end;

{ Does this `lib/rtl` unit SERVE the Python module of the same name — i.e. must
  a bare NilPy `import <name>` keep resolving to it?

  A bare NilPy import means PYTHON (decide-nilpy-imports-that-collide-with-a-
  pascal-rtl-unit, user 2026-08-19), so the .pas chain is closed to it — except
  for the units below, which ARE the Python module and are reached by that
  spelling on purpose. `classes`, `types` and `strings` are deliberately absent:
  they are ordinary Pascal units that happen to share a Python name, and
  `from classes import Foo` failing with a message about `Delete` inside a unit
  the program never mentioned is the bug this list exists to fix. A Pascal unit
  is still reachable from NilPy — with an explicit extension, `import
  'classes.pas' as c`.

  ADDING A UNIT TO THIS LIST IS PART OF WRITING ONE. When a new unit is written
  to serve a Python module, it does not resolve by bare name until its name is
  here, and the failure lands at the import of a unit that plainly exists — far
  from the omission that caused it.

  NOT ONLY lib/rtl, despite this function's name. `tkinter` is lib/pcl's, and it
  was missing from the first version of this list for no better reason than that
  the list was built by sweeping lib/rtl — which broke seven examples/tk jobs
  that had done nothing wrong. Where the unit lives is not the question this list
  answers; what it is FOR is.

  AND THE TEST IS PURPOSE, NOT INVENTORY. "Is there a Python module by this name"
  does not work: `tk` is a real PyPI package, and `tkinter` itself needs a distro
  package on most systems, so neither stdlib membership nor installability
  separates anything — anything can be published to PyPI. Ask instead whether the
  unit was WRITTEN TO BE that Python module; each unit's own header answers it.
  lib/pcl/tk.pas is the counterexample that makes this concrete: it is a Tcl/Tk
  embed, tkinter.pas is the Python module built on top of it, and listing `tk`
  would silently bind a program's `import tk` — legal, resolvable, wrong — to our
  binding instead of the package it installed.

  A CURATED LIST, and not a property read off the unit, because every derivable
  form of the question is wrong. The header prose is wrong in BOTH directions:
  `math`, `json` and `random` read as ordinary Pascal libraries and serve
  Python's modules, while `sysutils` names NilPy in its header and is a
  genuinely Pascal unit that must STOP resolving by bare name. Nor is "was it
  written for the NilPy frontend" answerable from the file. The intent is a
  fact about each unit, so it is recorded, not inferred — which is also why the
  list is worth more than the behaviour it selects.

  `collections` is the case that proves the point: its header describes a
  generic growable list and nothing else, yet it belongs here, because plain
  `import collections` is deliberately routed to the resolver so that a
  `collections.Sym` qualifier has a unit to resolve against — see
  PyImportRootPlainIsConsumedOnly, which says exactly that and is why
  `from collections import Counter` (consumed, never resolved) does not
  contradict it.

  The `mimic_*` shims are NOT here: they are Python modules by construction and
  the resolver reaches them through the prefix path, not through this list. }
{ Did this resolution land on a PASCAL source? Asked of the path a probe
  actually loaded, rather than of the eight scattered places one could come
  from — so an import that pinned another language discards the find on the
  evidence instead of on a predicate per probe site. }
function PathIsPascalSource(const p: AnsiString): Boolean;
var e: AnsiString; i, lastDot: Integer;
begin
  lastDot := 0;
  for i := 1 to Length(p) do
    if p[i] = '.' then lastDot := i;
  e := '';
  if lastDot > 0 then e := LowerCase(Copy(p, lastDot + 1, Length(p) - lastDot));
  Result := (e = 'pas') or (e = 'pp');
end;

function PyRtlUnitServesPython(const lo: AnsiString): Boolean;
begin
  { `pil` serves `from PIL import Image` -- the name is lowercased before it
    gets here, so PIL and pil are one entry. lib/rtl/pil.pas carries Pillow's
    Image surface over png.pas and image.pas.

    `png` AND `image` ARE DELIBERATELY NOT ON THIS LIST, and the ticket asked
    for both. Measured 2026-09-14: a bare `import png` today resolves to
    /usr/include/png.h and compiles green -- a silent wrong resolution, and the
    binary then fails at exec looking for a `libpng.so` nobody declared. Adding
    `png` here would swap that for a resolution to lib/rtl/png.pas, which has no
    Python surface at all: every entry point takes hashing.TByteArray, which
    NilPy has no spelling for. So the trade is a wrong answer for a useless one,
    and pil.pas is the Python face for both units. The host-header fallthrough
    is real and belongs to its own ticket
    (bug-n-a-bare-nilpy-import-falls-through-to-a-host-c-header-of-the-same-name-and-says-nothing),
    not to a half-fix here. }
  { `interrupts` earns the entry on the criterion this list's own png/image note
    states: lib/rtl/interrupts.pas carries a Python surface NilPy can speak --
    events() yields a class with named fields, on_event() takes a Variant
    callable, and the counters are plain Integer/Int64 -- rather than a Pascal
    one NilPy has no spelling for. Without it a bare `import interrupts` is
    refused outright ("is the Pascal unit ..., not a Python module"), which is
    the correct refusal for a unit that has no Python face and the wrong one
    for a unit whose whole ticket is that events reach Python
    (feature-s-interrupt-events-reach-python-outside-interrupt-context). }
  Result := (lo = 'ast') or (lo = 'atexit') or (lo = 'base64') or
            (lo = 'collections') or (lo = 'configparser') or (lo = 'html') or
            (lo = 'interrupts') or
            (lo = 'io') or (lo = 'json') or (lo = 'markdown') or
            (lo = 'math') or (lo = 'pathlib') or (lo = 'pil') or
            (lo = 'random') or
            (lo = 're') or (lo = 'subprocess') or (lo = 'tempfile') or
            (lo = 'tkinter') or (lo = 'zlib');
end;

{ The unit that answers for a Python module of ours. All of tkinter but its
  fonts is one unit, so `import tkinter.ttk` is that one under another name. }
function PyShimUnitName(const lo: AnsiString): AnsiString;
begin
  if (lo = 'tkinter_ttk') or (lo = 'tkinter_messagebox') or (lo = 'tkinter_filedialog') or
     (lo = 'tkinter_simpledialog') or (lo = 'tkinter_colorchooser') or
     (lo = 'tkinter_scrolledtext') or (lo = 'tkinter_constants') or
     (lo = 'tkinter_commondialog') or (lo = 'tkinter_dialog') then Result := 'tkinter'
  else Result := 'mimic_' + lo;
end;

{ `mypkg.core.bus` -> `mypkg/core/bus`. A dotted absolute import names a
  DIRECTORY PATH under a package root; the underscore-mangled unit name it also
  carries cannot be turned back into one (`a.b_c` and `a_b.c` mangle alike), so
  the path is built from the dotted spelling the frontend kept.
  feature-nilpy-dotted-imports-resolve-to-source-files }
function PyDottedToRelPath(const dotted: AnsiString): AnsiString;
var i: Integer;
begin
  Result := '';
  for i := 1 to Length(dotted) do
    if dotted[i] = '.' then Result := Result + '/'
    else Result := Result + dotted[i];
end;

{ The package-relative virtual path `__file__` should report for a Python module
  resolved to `path` — `mypkg/inner.py` inside a package, `inner.py` at top
  level. See CurUnitPyRel in defs.inc for why the unit NAME cannot answer this
  (dots are mangled to underscores, and unmangling is ambiguous).

  Relative to SourceFileDir, never the resolved path: only this fragment is
  emitted, so two builds of one tree from different directories produce
  identical bytes (bug-a-the-compilers-output-depends-on-argv0).

  A module found under a -Fu library root does not sit below SourceFileDir and
  has no meaningful package fragment, so it falls back to its basename — the
  behaviour every module had before 2026-09-22.

  The extension is FORCED to .py: a NilPy source is .npy on disk and Python code
  reading __file__ expects .py. `__init__` keeps its own name, so a package's
  own module reports `mypkg/__init__.py` as CPython does. }
function PyDunderFileRel(const path: AnsiString): AnsiString;
var dir, base: AnsiString; i, best: Integer;
begin
  dir := GetFilePath(path);
  base := GetFileBaseName(path);
  { a package under a -Fu root: from the root on, the deepest one that fits.
    Its modules' __name__ comes from here too. }
  best := 0;
  for i := 0 to PasUnitDirCount - 1 do
    if (Length(PasUnitDirs[i]) > best) and (Length(PasUnitDirs[i]) < Length(dir)) and
       (Copy(dir, 1, Length(PasUnitDirs[i])) = PasUnitDirs[i]) then best := Length(PasUnitDirs[i]);
  if (best > 0) and ((best > Length(SourceFileDir)) or
                     (Copy(dir, 1, Length(SourceFileDir)) <> SourceFileDir)) then
  begin
    Result := Copy(dir, best + 1, Length(dir) - best) + base + '.py';
    Exit;
  end;
  { Strip the main script's directory when the module sits below it. Compared as
    a literal prefix because both sides are built by this resolver from the same
    roots -- neither is user input and neither has been normalised away. }
  if (Length(SourceFileDir) > 0) and (Length(dir) >= Length(SourceFileDir)) then
  begin
    i := 1;
    while (i <= Length(SourceFileDir)) and (dir[i] = SourceFileDir[i]) do Inc(i);
    if i > Length(SourceFileDir) then
      dir := Copy(dir, Length(SourceFileDir) + 1, Length(dir) - Length(SourceFileDir))
    else
      dir := '';
  end
  else if Length(SourceFileDir) > 0 then
    dir := '';
  { An absolute leftover means the module came from somewhere else entirely (a
    -Fu root with no relation to the script's tree); emitting it would bake a
    build path into the binary, so drop to the basename. }
  if (Length(dir) > 0) and (dir[1] = '/') then dir := '';
  Result := dir + base + '.py';
end;

{ `__file__`, lowered once for every frontend that can parse a Python
  expression. pyparser.inc and pasparser_expr.inc carried byte-identical copies
  of this until 2026-09-22 (see the forward in frontend_forwards.inc).

  MAIN module -> pysys_file(), the resolved executable, so os.path.exists is
  True. IMPORTED module -> pysys_module_file(<rel>), which prepends the
  executable's directory to whatever literal it is handed and does nothing else,
  so a fragment with a separator in it already produces <exe_dir>/mypkg/inner.py
  with no runtime change. The freezer convention (PyInstaller/cx_Freeze).

  The fragment comes from CurUnitPyRel -- the resolved path made relative --
  NOT from the unit name, which is mangled and order-dependent. The fallback
  keeps the old spelling for any path that never set it. }
procedure PyEmitDunderFile;
var idx, node, valNode, argSeq: Integer; frag: AnsiString;
begin
  if CurrentUnitIdx >= 0 then
  begin
    idx := FindProc('pysys_module_file');
    if idx < 0 then
      Error('Nil Python: pylib (pysys_module_file) not loaded');
    frag := CurUnitPyRel;
    if Length(frag) = 0 then
      frag := LowerCase(Strs[CurrentUnitIdx].Text) + '.py';
    valNode := AllocNode(AN_STR_LIT);
    ASTSOffset[valNode] := StoredName(frag);
    { DERIVED from the string actually stored, never restated. Both old copies
      said `Length(Strs[CurrentUnitIdx].Text) + 3`, correct only because
      LowerCase preserves length -- a restated length that a package prefix
      would have falsified silently, in two places at once. }
    ASTSLen[valNode] := Length(frag);
    ASTTk[valNode] := Ord(tyString);
    argSeq := AllocNode(AN_ARG);
    ASTLeft[argSeq] := valNode;
    ASTRight[argSeq] := -1;
    node := AllocNode(AN_CALL);
    ASTIVal[node] := idx;
    ASTTk[node] := Ord(tyAnsiString);
    ASTLeft[node] := argSeq;
    CurASTNode := node; LastExprTk := tyAnsiString;
    Exit;
  end;
  node := AllocNode(AN_CALL);
  idx := FindProc('pysys_file');
  if idx < 0 then Error('Nil Python: pylib (pysys_file) not loaded');
  ASTIVal[node] := idx; ASTTk[node] := Ord(tyAnsiString); ASTLeft[node] := -1;
  CurASTNode := node; LastExprTk := tyAnsiString;
end;

{ The unit name a dotted path mangles to, lowercased — used to CHECK that a
  carried-over dotted spelling really belongs to the import being resolved. }
function PyDottedMangled(const dotted: AnsiString): AnsiString;
var i: Integer;
begin
  Result := '';
  for i := 1 to Length(dotted) do
    if dotted[i] = '.' then Result := Result + '_'
    else Result := Result + dotted[i];
  Result := LowerCase(Result);
end;

{ Load a PYTHON source: exactly LoadFile, except that a file which EXISTS
  and is EMPTY comes back as one newline instead of nothing. Every probe below
  reads "no content" as "no such file", which is right for a Pascal unit and
  wrong for Python, where a zero-byte `__init__.py` is the ordinary way to mark
  a directory as a package -- so `from .plat import _gl` and `from app.plat
  import _gl` both answered "no unit named plat" for a package that is there,
  and a one-line comment in the `__init__` made both work (lekkerzeilen's
  `from .platform import _gl`, where the Pascal RTL unit `platform` then took
  the blame in the diagnostic). One newline is an empty module to the lexer. }
procedure LoadPySource(const path: AnsiString; var dst: AnsiString);
var fd: Integer;
begin
  LoadInput(path, dst);
  if Length(dst) > 0 then Exit;
  fd := sysopen(path, 0);
  if fd >= 0 then
  begin
    sysclose(fd);
    dst := #10;
  end;
end;

{ One package root's worth of probes for a dotted module: the module file
  itself, then the package directory's `__init__`. `.py` before `.npy` at each
  step so a package written in plain Python wins over a stray same-named NilPy
  file, matching the flat sibling probe's order. }
procedure PyTryPackageSource(const root, relPath: AnsiString;
                             const wantModuleFile: Boolean;
                             var path: AnsiString; var content: AnsiString);
begin
  if Length(content) > 0 then Exit;
  if wantModuleFile then
  begin
    ConcatThree(root, relPath, '.py', path); LoadPySource(path, content);
    if Length(content) = 0 then
    begin
      ConcatThree(root, relPath, '.npy', path); LoadPySource(path, content);
    end;
  end;
  if Length(content) = 0 then
  begin
    ConcatThree(root, relPath, '/__init__.py', path); LoadPySource(path, content);
  end;
  if Length(content) = 0 then
  begin
    ConcatThree(root, relPath, '/__init__.npy', path); LoadPySource(path, content);
  end;
end;

{ The directory a relative import of LEVEL dots resolves against, starting from
  the importing file's own directory. Level 0 and 1 both mean "here" — `from
  .mod` is this package — and each dot beyond the first climbs one package.
  Returns '' when the climb would go above the root, so the caller simply finds
  nothing rather than resolving against something arbitrary.

  `dir` carries a trailing separator throughout the resolver, so a climb is:
  drop the trailing '/', then drop back to and including the previous '/'. }
function PyRelativeDir(const dir: AnsiString; level: Integer): AnsiString;
var i, climbs: Integer;
begin
  Result := dir;
  climbs := level - 1;
  while climbs > 0 do
  begin
    if Length(Result) = 0 then begin Result := ''; Exit; end;
    { drop the trailing separator }
    if Result[Length(Result)] = '/' then
      Result := Copy(Result, 1, Length(Result) - 1);
    { …then the last segment }
    i := Length(Result);
    while (i > 0) and (Result[i] <> '/') do Dec(i);
    if i <= 0 then begin Result := ''; Exit; end;
    Result := Copy(Result, 1, i);
    Dec(climbs);
  end;
end;

{ Does a `mimic_<name>` shim exist as a FILE? Asked before falling back to a
  host header for a NilPy import: the shim mapping itself runs later still, and
  by then the header would already have won. A file probe rather than a
  registry, because the shim is not loaded at this point — the question is only
  whether one is there to be loaded.

  A shim may be written in EITHER language, so all four spellings are one
  lookup rather than two mechanisms. Some Python modules cannot honestly be
  expressed in Pascal — `six` is entirely aliases (`text_type = str`), and "the
  `str` type object as a value" is not a thing a Pascal unit says — so those
  ship as `mimic_<name>.py` and the NilPy loader below picks them up. Asking
  only about `.pas` here made a `.py` shim invisible to THIS question alone: it
  loaded fine for a plain name, but any name that also names a host C header
  lost to the header, and the failure surfaced far away as `undefined variable`
  on the first attribute touched.
  feature-a-the-shim-slot-should-find-a-python-shaped-shim }
{ One root, all four spellings a shim may be written in. }
function PyMimicShimAt(const root, lo: AnsiString): Boolean;
var pfx, p, c: AnsiString;
begin
  Result := False;
  if Length(root) = 0 then Exit;
  ConcatThree(root, 'mimic_', '', pfx);
  ConcatThree(pfx, lo, '.pas', p); LoadInput(p, c);
  if Length(c) > 0 then begin Result := True; Exit; end;
  ConcatThree(pfx, lo, '.pp', p);  LoadInput(p, c);
  if Length(c) > 0 then begin Result := True; Exit; end;
  ConcatThree(pfx, lo, '.py', p);  LoadInput(p, c);
  if Length(c) > 0 then begin Result := True; Exit; end;
  ConcatThree(pfx, lo, '.npy', p); LoadInput(p, c);
  if Length(c) > 0 then begin Result := True; Exit; end;
end;

function PyMimicShimExists(const lo, rtldir, lcldir: AnsiString): Boolean;
var i: Integer;
begin
  Result := True;
  { The -Fu roots first, matching the loader: the shim mapping resolves through
    ParseUsesUnit, which probes PasUnitDirs for `mimic_<name>.py` like any other
    unit — so a shim CAN live in a -Fu root, and this question has to be able to
    see one or it answers "no shim" about a shim that will then load. }
  for i := 0 to PasUnitDirCount - 1 do
    if PyMimicShimAt(PasUnitDirs[i], lo) then Exit;
  { …then the ExeDir-anchored library roots the loader uses… }
  if PyMimicShimAt(lcldir, lo) then Exit;
  if PyMimicShimAt(rtldir, lo) then Exit;
  { …then the CWD-relative fallback, for the same reason the loader carries one:
    the STABLE binary lives two levels down, so its '../lib/rtl' does not exist
    and only the relative form finds the tree. }
  if PyMimicShimAt('lib/pcl/', lo) then Exit;
  if PyMimicShimAt('lib/rtl/', lo) then Exit;
  Result := False;
end;

{ Plain substring test. `needle` must already be lower-case; `hay` is expected to
  be a LowerCase()d copy, so the caller pays for the fold once across both probes
  rather than per character here. }
function SrcContains(const hay, needle: AnsiString): Boolean;
var i, j, n, m: Integer; ok: Boolean;
begin
  Result := False;
  n := Length(hay); m := Length(needle);
  if (m = 0) or (n < m) then Exit;
  for i := 1 to n - m + 1 do
  begin
    ok := True;
    for j := 1 to m do
      if hay[i + j - 1] <> needle[j] then begin ok := False; Break; end;
    if ok then begin Result := True; Exit; end;
  end;
end;

{ Does a line of `hay` consist of exactly `needle` and nothing else but blanks?
  `hay` is a LowerCase()d copy and `needle` is lower-case, as above. }
function SrcHasLoneLine(const hay, needle: AnsiString): Boolean;
var i, n, ls, le: Integer; ln: AnsiString;
begin
  Result := False;
  n := Length(hay);
  ls := 1;
  for i := 1 to n + 1 do
    if (i > n) or (hay[i] = #10) then
    begin
      le := i - 1;
      if (le >= ls) and (hay[le] = #13) then Dec(le);
      while (ls <= le) and ((hay[ls] = ' ') or (hay[ls] = #9)) do Inc(ls);
      while (le >= ls) and ((hay[le] = ' ') or (hay[le] = #9)) do Dec(le);
      ln := Copy(hay, ls, le - ls + 1);
      if ln = needle then begin Result := True; Exit; end;
      ls := i + 1;
    end;
end;

{ ---- A cpyext EXTENSION MODULE is a Python module, not a Pascal unit ----------
  `import <name>` from NilPy resolves to Python only, and a Pascal unit of that
  name is refused with the error further down. An extension module is not that
  rule's subject: it is a Python module whose body happens to be Pascal + C, so
  the bare import is ordinary CPython — every stdlib accelerator is reached that
  way — and the rule simply never applies to it.
  decide-nilpy-import-rule-vs-a-cpyext-extension-module, DECIDED 2026-08-20.

  Shape (b) of that decision: the unit RECORDS the fact, the compiler does not
  infer it. `{$PYEXTENSION}` is the record; the unit binding the cpyext runtime
  is the CHECK, so the directive pasted onto an ordinary Pascal unit does not
  quietly make it bare-importable.

  The decision named `PyInit_<name>` as the check and it does not hold — measured
  on the six units the implementation ticket requires green:
    hello_ext, argerr_ext, container_ext   PyInit_<name>            3
    cyadd_ext        PyInit_cyadd          the VENDORED module's symbol, adapted
    markupsafe_ext   PyInit__speedups        by the unit's host shim
    fmt_ext          none at all           a C-API consumer, not a module
  So `PyInit_<name>` verifies 3 of 6, and rewriting the other three to satisfy it
  would be fabricating evidence for a predicate. The check below is the nearest
  recorded fact that holds for all six and for no ordinary Pascal unit.

  Both tests are textual, over the unit source the resolver is already holding —
  the alternative was grepping the unit's C files, which is the compiler reading
  C to make a Pascal decision. A pre-lex scan cannot tell a directive from the
  same text inside a comment, so the directive must stand ALONE on its line: this
  file's own negative-test unit mentioned it in prose and was admitted as an
  extension module until the rule tightened. What remains matchable is a
  commented-out directive on a line of its own, which is a unit opting in in its
  own source either way. }
function PyUnitDeclaresExtensionModule(const src: AnsiString): Boolean;
var lc: AnsiString;
begin
  lc := LowerCase(src);
  Result := SrcHasLoneLine(lc, '{$pyextension}') and SrcContains(lc, 'pyruntime.c');
end;


procedure ParseUsesUnitAmbient(const name: AnsiString); forward;

function PasSysNameTok(i, lo: Integer): Integer;
{ 1 when token i is a name of the unit sysnames, 2 when it is a variable of
  textfile that FPC has in System, 0 otherwise. A field or method is neither,
  nor a name the file declares itself; the file starts at token lo.
  feature-p-more-of-the-system-unit-without-uses }
var hit: Boolean;
begin
  Result := 0;
  { Read( and ReadLn: see StdRedirSym }
  if (Tokens[i].Kind in [tkRead, tkReadln]) and (TargetPlatform <> PLATFORM_ESP) and (i > 0) and
     ((Tokens[i].Kind = tkReadln) or (Tokens[i + 1].Kind = tkLParen)) and
     (Tokens[i - 1].Kind in [tkSemicolon, tkBegin, tkThen, tkElse, tkDo, tkColon, tkRepeat, tkTry, tkFinally, tkExcept, tkOf]) then
  begin
    Result := 2;
    Exit;
  end;
  if Tokens[i].Kind <> tkIdent then Exit;
  if (i > 0) and (Tokens[i - 1].Kind = tkDot) then Exit;
  if (not StdRedirect) and (Tokens[i].SLen in [5, 6]) and (i > 1) and
     (TokenCaseEqual(i, 'input') or TokenCaseEqual(i, 'output')) and
     ((Tokens[i + 1].Kind = tkAssign) or
      ((Tokens[i - 1].Kind = tkLParen) and (Tokens[i - 2].Kind = tkIdent) and
       (TokenCaseEqual(i - 2, 'reset') or TokenCaseEqual(i - 2, 'rewrite') or TokenCaseEqual(i - 2, 'append') or
        TokenCaseEqual(i - 2, 'textrec') or TokenCaseEqual(i - 2, 'ttextrec')))) then
  begin
    if not PasCondNameDeclaredIn(GetTokenStr(i), 0, lo, TokCount) then
    begin
      StdRedirect := True;
      Result := 2;
      Exit;
    end;
  end;
  hit := ((Tokens[i].SLen = 7) and (TokenCaseEqual(i, 'textrec') or TokenCaseEqual(i, 'filerec'))) or
         ((Tokens[i].SLen = 8) and (TokenCaseEqual(i, 'filemode') or TokenCaseEqual(i, 'ttextrec') or
                                    TokenCaseEqual(i, 'inoutres') or
                                    TokenCaseEqual(i, 'tfilerec'))) or
         ((Tokens[i].SLen = 9) and TokenCaseEqual(i, 'erroutput')) or
         ((((Tokens[i].SLen = 4) and TokenCaseEqual(i, 'eoln')) or
           ((Tokens[i].SLen = 7) and TokenCaseEqual(i, 'seekeof')) or
           ((Tokens[i].SLen = 8) and TokenCaseEqual(i, 'seekeoln'))) and
          ((Tokens[i + 1].Kind <> tkLParen) or (Tokens[i + 2].Kind = tkRParen)));
  if hit then
  begin
    if not PasCondNameDeclaredIn(GetTokenStr(i), 0, lo, TokCount) then Result := 2;
    Exit;
  end;
  case Tokens[i].SLen of
    5: hit := TokenCaseEqual(i, 'pguid');
    6: hit := TokenCaseEqual(i, 'cp_acp');
    7: hit := TokenCaseEqual(i, 'cp_utf8') or
              TokenCaseEqual(i, 'cp_none') or
              TokenCaseEqual(i, 'fminput') or
              TokenCaseEqual(i, 'fminout') or
              TokenCaseEqual(i, 'pmethod') or
              TokenCaseEqual(i, 'pvarrec') or
              TokenCaseEqual(i, 'varnull') or
              TokenCaseEqual(i, 'vardate') or
              TokenCaseEqual(i, 'varbyte') or
              TokenCaseEqual(i, 'varword');
    8: hit := TokenCaseEqual(i, 'cp_utf16') or TokenCaseEqual(i, 'fmappend') or
              TokenCaseEqual(i, 'fmclosed') or
              TokenCaseEqual(i, 'fmoutput') or
              TokenCaseEqual(i, 'ucs2char') or
              TokenCaseEqual(i, 'boolean8') or
              TokenCaseEqual(i, 'sarint64') or
              TokenCaseEqual(i, 'varempty') or
              TokenCaseEqual(i, 'varerror') or
              TokenCaseEqual(i, 'varint64') or
              TokenCaseEqual(i, 'varqword') or
              TokenCaseEqual(i, 'vararray') or
              TokenCaseEqual(i, 'varbyref');
    9: hit := TokenCaseEqual(i, 'islibrary') or
              TokenCaseEqual(i, 'pucs2char') or
              TokenCaseEqual(i, 'isconsole') or
              TokenCaseEqual(i, 'varsingle') or
              TokenCaseEqual(i, 'vardouble') or
              TokenCaseEqual(i, 'varolestr') or
              TokenCaseEqual(i, 'varstring');
    10: hit := TokenCaseEqual(i, 'lfnsupport') or
               TokenCaseEqual(i, 'ucs4string') or
               TokenCaseEqual(i, 'sarlongint') or
               TokenCaseEqual(i, 'utf8toansi') or
               TokenCaseEqual(i, 'ansitoutf8') or
               TokenCaseEqual(i, 'varinteger') or
               TokenCaseEqual(i, 'varboolean') or
               TokenCaseEqual(i, 'varvariant') or
               TokenCaseEqual(i, 'varunknown') or
               TokenCaseEqual(i, 'varustring');
    11: hit := TokenCaseEqual(i, 'readbarrier') or
               TokenCaseEqual(i, 'sarshortint') or
               TokenCaseEqual(i, 'sarsmallint') or
               TokenCaseEqual(i, 'varsmallint') or
               TokenCaseEqual(i, 'varcurrency') or
               TokenCaseEqual(i, 'vardispatch') or
               TokenCaseEqual(i, 'varshortint') or
               TokenCaseEqual(i, 'varlongword') or
               TokenCaseEqual(i, 'vartypemask');
    12: hit := TokenCaseEqual(i, 'writebarrier');
    13: hit := TokenCaseEqual(i, 'ismultithread');
    16: hit := TokenCaseEqual(i, 'readwritebarrier');
    17: hit := TokenCaseEqual(i, 'stringelementsize');
    21: hit := TokenCaseEqual(i, 'filenamecasesensitive');
  end;
  if hit and not PasCondNameDeclaredIn(GetTokenStr(i), 0, lo, TokCount) then Result := 1;
end;

procedure ParseUsesUnitAt(const name: AnsiString;
  diagLine: Integer; const diagSpell: AnsiString); forward;

procedure ParseUsesUnit(const name: AnsiString);
{ The ordinary entry: no diagnostic origin, so every message reports CurTok
  exactly as before. ParseUsesUnitAt is the same routine for a caller that has
  already consumed the tokens it wants blamed. }
begin
  ParseUsesUnitAt(name, 0, '');
end;

procedure ParseUsesUnitAt(const name: AnsiString;
  diagLine: Integer; const diagSpell: AnsiString);
var savedProc, savedFrame, savedSelf, vsym: Integer;
begin
  savedProc := CurProc; savedFrame := FrameSize; savedSelf := CurSelfClass;
  CurProc := -1;
  ParseUsesUnitBody(name, diagLine, diagSpell);
  CurProc := savedProc; FrameSize := savedFrame; CurSelfClass := savedSelf;
  { RTL LAYOUT GUARD. This compiler's inline codegen assumes a runtime data
    layout (header size, refcount/magic offsets); the builtinheap it just linked
    IMPLEMENTS one. `pinned` keeps the two in step by freezing the RTL beside
    itself, but ./compiler/pascal26 resolves `uses builtinheap` from the LIVE
    tree — so after a layout change that seed builds a compiler that COMPILES
    CLEAN and whose product dumps core two generations later, reading as a
    codegen bug in whatever was touched. One line here instead
    (bug-a-self-host-seed-has-no-versioned-rtl).

    A MISSING constant is not a mismatch: an older frozen builtin (including the
    currently pinned one, until it is re-pinned) predates the stamp, and
    refusing those would break every build that uses them. Absent = unknown =
    allowed; only a present-and-different number is refused. }
  if LowerCase(name) = 'builtinheap' then
  begin
    vsym := FindSym('PXX_RTL_LAYOUT_VERSION');
    if (vsym >= 0) and (Syms[vsym].Kind = skConst) and
       (Syms[vsym].ConstVal <> PXX_RTL_LAYOUT_VERSION) then
      Error('RTL layout mismatch: this compiler emits code for layout version '
        + AIntToStr(PXX_RTL_LAYOUT_VERSION) + ' but the builtinheap it is '
        + 'linking implements version ' + AIntToStr(Syms[vsym].ConstVal)
        + '. The seed binary predates a runtime layout change, so it would '
        + 'build a compiler that compiles clean and then crashes. Reseed: '
        + '`make seed-from-stable` (or build from FPC) and retry');
  end;
end;

procedure ParseUsesUnitAmbient(const name: AnsiString);
{ Load a unit the COMPILER decided it needs — never one a source clause named.
  The unit is marked System-ambient, so --strict-uses does not report a name
  resolved through it as a leak: the program did not ask for the unit, so it
  cannot be leaking through it, which is the same argument that made
  builtin/builtinheap ambient. Nested loads are NOT ambient — a unit this one
  pulls in through its own `uses` is an ordinary edge. }
var saved: Boolean;
    savQ, savR, savStmtR, savI, savStmtI: Boolean;
    savN, savStmtN: Integer;
begin
  saved := UsesInjected;
  { A COMPILER-INJECTED runtime unit compiles under the COMPILER's default
    switches, never under whatever the user's source happened to leave on.
    These are lexer globals with exactly one reset (PasInitDefines, once per
    compilation), so before this they simply carried the user's last {$Q±} /
    {$R±} / {$I±} / {$NILCHECKS} state straight into builtin/*.pas.

    That is not a tidiness point, it produced a hard compile failure. A program
    ending with {$Q+} still on made softfloat.pas compile WITH overflow checks,
    and softfloat is pulled BEFORE builtinheap (pasparser_prog.inc), so the
    checks it emitted called a PXXOverflow that did not exist yet:

      pascal26:86: error: {$Q+}: PXXOverflow runtime helper not found
        in: ./compiler/builtin/softfloat.pas

    -- on arm32 and riscv32, the two targets that pull softfloat. The message
    blames "builtinheap not loaded" and that is a red herring: `uses sysutils`
    loads it and the error is unchanged, because the problem is ORDER, not
    absence. Moving {$Q-} above `end.` in the user program made both targets
    compile and trap correctly, which is what identified this.

    Reset to the DEFAULTS as a block rather than switch by switch: the rule is
    "a unit the program never asked for is not governed by the program's
    switches", and stating it once is what keeps the next switch from
    re-opening it. {$R+} leaks identically today and merely happens not to
    fail, which is the version of this bug nobody would have found.
    bug-a-q-plus-overflow-checking-has-no-runtime-helper-on-arm32-and-riscv32 }
  savQ := QChecksVal; savR := RChecksVal; savStmtR := StmtRChecks;
  savI := IChecksVal; savStmtI := StmtIChecks;
  savN := NChecksVal; savStmtN := StmtNChecks;
  QChecksVal := False;
  RChecksVal := False; StmtRChecks := False;
  IChecksVal := True;  StmtIChecks := False;
  NChecksVal := NILCHK_DEFAULT; StmtNChecks := NILCHK_DEFAULT;
  UsesInjected := True;
  ParseUsesUnit(name);
  UsesInjected := saved;
  QChecksVal := savQ; RChecksVal := savR; StmtRChecks := savStmtR;
  IChecksVal := savI; StmtIChecks := savStmtI;
  NChecksVal := savN; StmtNChecks := savStmtN;
end;

var TcDirFor, TcDirC, TcDirB, TcDirR, TcDirL, TcDirA: AnsiString; TcDirKnown: Boolean = False;

procedure ProbeToolchainDirs(var cdir, bdir, rtldir, lcldir, asmdir: AnsiString);
{ Where the compiler's own libraries live, resolved from the binary's location
  (ExeDir) so a unit resolves regardless of CWD. ExeDir is e.g. <root>/compiler/,
  so the RTL/PCL dirs are its siblings via '../lib/...'. Falls back to
  CWD-relative when the binary path carried no directory (run via a bare name).

  Extracted from ParseUsesUnit so `pxx --where` can print exactly what the search
  will use, probe and all, instead of a second guess at the same rule. }
var probeFile, probeContent, probePath, home: AnsiString;
begin
  { Tier 2: PXX_HOME — an explicit install root, for the layout the ExeDir rule
    cannot guess (binary on PATH somewhere unrelated to its libraries). It wins
    outright rather than merging with the ExeDir guess: a half-applied override
    is the failure mode nobody can read, and `pxx --where` prints each root with
    [MISSING] so a typo shows up as a typo. }
  home := PxxGetEnv('PXX_HOME');
  if Length(home) = 0 then
  begin
    { Tier 3: pxx.cfg's `home`. Same all-or-nothing rule, one tier lower — an
      env var is a deliberate act for this one run, a config file is standing
      policy, so the run-specific one wins. }
    PxxCfgLoad;
    home := PxxCfgHome;
  end;
  if Length(home) > 0 then
  begin
    if home[Length(home)] <> '/' then home := home + '/';
    ConcatThree(home, 'compiler/', '', cdir);
    ConcatThree(home, 'compiler/builtin/', '', bdir);
    ConcatThree(home, 'lib/rtl/', '', rtldir);
    ConcatThree(home, 'lib/pcl/', '', lcldir);
    ConcatThree(home, 'lib/asmcore/', '', asmdir);
    Exit;
  end;
  if ExeDir = '' then
  begin
    cdir := 'compiler/'; bdir := 'compiler/builtin/';
    rtldir := 'lib/rtl/'; lcldir := 'lib/pcl/'; asmdir := 'lib/asmcore/';
  end
  else
  begin
    cdir := ExeDir;
    ConcatThree(ExeDir, 'builtin/', '', bdir);   { ExeDir is <root>/compiler/ }
    ConcatThree(ExeDir, '../lib/rtl/', '', rtldir);
    ConcatThree(ExeDir, '../lib/pcl/', '', lcldir);
    ConcatThree(ExeDir, '../lib/asmcore/', '', asmdir);
    { '../lib' assumes the binary sits at <root>/compiler/. The STABLE binary
      does not — it lives at <root>/stable_linux_amd64/<profile>/, two levels
      down — so its '../lib/rtl' does not exist and every RTL unit missed. In
      the repo that went unnoticed because the CWD-relative fallbacks below
      rescue it; run the stable binary from any other directory and
      `uses SysUtils` silently resolved to nothing, then every symbol it should
      have supplied failed one by one, far from the cause
      (bug-a-uses-sysutils-silently-no-ops-when-the-rtl-is-not-on-the-search-path).

      Probe for a unit that is certainly there rather than guess a depth: if
      '../lib/rtl/sysutils.pas' does not load, re-anchor one level higher. Done
      once, so every rtldir/lcldir/asmdir use below is fixed at the same time. }
    ConcatThree(rtldir, 'sysutils', '.pas', probeFile);
    LoadFileCI(probeFile, probeContent);
    if Length(probeContent) = 0 then
    begin
      ConcatThree(ExeDir, '../../lib/rtl/', '', probePath);
      ConcatThree(probePath, 'sysutils', '.pas', probeFile);
      LoadFileCI(probeFile, probeContent);
      if Length(probeContent) > 0 then
      begin
        rtldir := probePath;
        ConcatThree(ExeDir, '../../lib/pcl/', '', lcldir);
        ConcatThree(ExeDir, '../../lib/asmcore/', '', asmdir);
      end;
    end;
    probeContent := '';
  end;
end;

{ The answer does not change in one run, and the probe reads a unit. }
procedure ResolveToolchainDirs(var cdir, bdir, rtldir, lcldir, asmdir: AnsiString);
begin
  if not TcDirKnown or (TcDirFor <> ExeDir) then
  begin
    ProbeToolchainDirs(TcDirC, TcDirB, TcDirR, TcDirL, TcDirA);
    TcDirFor := ExeDir;
    TcDirKnown := True;
  end;
  cdir := TcDirC; bdir := TcDirB; rtldir := TcDirR; lcldir := TcDirL; asmdir := TcDirA;
end;

{ THE UNIT SOURCE SEARCH CHAIN, AND IT IS ONE COPY ON PURPOSE.

  Given a `uses`/`import` name already lowered (`lo`) and its C spelling
  (`cName`), find the SOURCE TEXT for it -- returned in the global UnitContent,
  as before -- and say what language it turned out to be. Every stage that was
  inline in ParseUsesUnitBody is here in the same order, C and NilPy stages
  included, because THE ORDER IS THE ANSWER: a `.c` or `.h` beside the source
  (the SourceFileDir block) sets UnitContent and thereby BLOCKS the `-Fu` Pascal
  stage below it, which is deliberate --
  bug-a-a-c-include-path-captures-a-pascal-uses-and-emits-a-dynamic-import
  reordered the SEARCH-ROOT C probe behind the whole Pascal chain and left the
  source-directory one alone, because a `.c` next to the program you are
  compiling is an explicit local choice.

  SO A "PASCAL-ONLY" VERSION OF THIS IS NOT A NARROWER ANSWER, IT IS A DIFFERENT
  ONE. It reports a `.pas` in a search root that the compile never reads,
  whenever a `foo.c` sits beside the program -- a valid answer with no
  diagnostic anywhere, which is this repo's own "correct about something else".
  That is why the extraction moves EVERY stage rather than the stages one caller
  happens to want, and why a second copy is the thing to refuse rather than the
  shortcut to take.

  Extracted verbatim 2026-09-09: no reordering, no behaviour change, so that a
  caller which is not the parser can ask the same question and get the compile's
  own answer. The first such caller is `{$if declared(X)}`, evaluated during
  LexAll -- before any `uses` has been parsed -- which is why it cannot see a
  used unit's declarations at all today
  (bug-p-declared-cannot-see-a-used-units-declarations).

  WHAT STAYED BEHIND, and why it is not part of "resolve": the `mimic_` shim
  mapping immediately below the call. It does not find a source; it RECURSES
  into ParseUsesUnit and Exits its caller, so it is control flow rather than
  lookup. The span moved here has no Exit and no recursion, and its only escapes
  are two terminating Error() diagnostics, which raise from here exactly as they
  raised from there. }
procedure ResolveUsesUnitSource(const name, lo, cName: AnsiString;
  isPath, isAmbientLoad: Boolean;
  diagLine: Integer; const diagSpell: AnsiString;
  pasLookupOK, pyLookupOK: Boolean;
  const pyImportLang, pyDotted: AnsiString;
  pyDottedIsPath: Boolean; pyRelLevel: Integer;
  var path: AnsiString;
  var isCUnit, isCHeader, isPyUnit: Boolean;
  var emsg: AnsiString);
var
  i, lastSlash, lastDot, pyRootIdx: Integer;
  ext, basePath, probeContent, probePath, probeFile: AnsiString;
  cdir, bdir, rtldir, lcldir, asmdir: AnsiString;
  deferredCPath, deferredCContent, pasRefusedPath: AnsiString;
  deferredCIsHeader: Boolean;
  nsDir, nsName, nsProbe: AnsiString; nsIdx, nsFd: Integer; nsIsRegular: Boolean;   { namespace-package portions }
  relProbe: AnsiString;   { the relative probe's file path: lo, or the dotted path }
begin
  isCUnit := False;
  isCHeader := False;
  deferredCPath := '';
  deferredCContent := '';
  deferredCIsHeader := False;
  UnitContent := '';

  if isPath then
  begin
    { Path-form reference (uses './sub/unit' or '/abs/unit'): resolve relative
      to the directory of the file containing the directive (CurUnitDir);
      absolute paths are used as-is. Extension may be omitted (.pas then .pp
      inferred); an explicit .pas/.pp/.c/.h is honoured. The path is
      authoritative — no directory search chain, miss is an error. }
    lastSlash := 0; lastDot := 0;
    for i := 1 to Length(name) do
    begin
      if name[i] = '/' then lastSlash := i;
      if name[i] = '.' then lastDot := i;
    end;
    if name[1] = '/' then
      basePath := name
    else
      ConcatThree(CurUnitDir, name, '', basePath);
    NormalizePath(basePath);
    if lastDot > lastSlash then
    begin
      ext := '';
      for i := lastDot + 1 to Length(name) do AppendChar(ext, name[i]);
      ext := LowerCase(ext);
      if (Length(ext) = 1) and (ext[1] = 'c') then isCUnit := True;
      if (Length(ext) = 1) and (ext[1] = 'h') then
      begin
        isCUnit := True; isCHeader := True;
      end;
      path := basePath;
      if isCUnit then
        LoadInput(path, UnitContent)
      else
        LoadFileCI(path, UnitContent);
      { A RELATIVE `SDL2/SDL.h` THAT IS NOT BESIDE THE SOURCE FALLS BACK TO THE
        C INCLUDE PATH — the one spelling that reached a header in a
        subdirectory was the ABSOLUTE `/usr/include/SDL2/SDL.h`, which bakes a
        distribution's layout into the source. Every bare form misses by
        construction: a bare name is stripped to a basename before any probe
        runs, so `SDL2/SDL.h`, `SDL`, `from SDL2 import SDL` and `SDL2_SDL` all
        answer `no unit named ...` and no include root can help them.

        SOURCE DIRECTORY FIRST, and that is not incidental: a header sitting
        next to the program is an explicit local choice and must keep winning,
        which is the same ordering AddDefaultCIncludeDirs' own callers use. The
        search only runs once the authoritative path has genuinely missed, so
        no reference that resolves today can move.

        `.h` ONLY, and ABSOLUTE PATHS ARE UNTOUCHED. Extending this to `.pas`
        would put Pascal unit resolution on a C search path, which is the
        collision `bug-a-a-c-include-path-captures-a-pascal-uses-and-emits-a-
        dynamic-import` was filed for; an absolute path already names exactly
        one file and searching after it would be answering a question the user
        did not ask. Bare-name ordering (a Python stdlib name that also names a
        C header must reach the Python module first,
        test_nilpy_import_c_header_still_works.npy) is untouched too — that is
        the NON-path arm, which nothing here reaches.
        feature-n-a-c-header-import-cannot-name-a-header-in-a-subdirectory }
      if (Length(UnitContent) = 0) and isCHeader and (name[1] <> '/') then
      begin
{$ifndef PXX_NO_CFRONT}
        AddDefaultCIncludeDirs;
        i := 0;
        while (Length(UnitContent) = 0) and (i < CIncludeDirCount) do
        begin
          ConcatThree(CIncludeDirs[i], name, '', path);
          LoadInput(path, UnitContent);
          Inc(i);
        end;
{$endif}
        if Length(UnitContent) = 0 then
        begin
          ConcatThree('/usr/include/', name, '', path);
          LoadInput(path, UnitContent);
        end;
      end;
    end
    else
    begin
      ConcatThree(basePath, '.pas', '', path);
      LoadFileCI(path, UnitContent);
      if Length(UnitContent) = 0 then
      begin
        ConcatThree(basePath, '.pp', '', path);
        LoadFileCI(path, UnitContent);
      end;
      { A NilPy program importing a SIBLING MODULE: `from settings import get`
        must find settings.py next to the importer, the way Python looks in the
        script's own directory first. Only for a NilPy compilation — a Pascal
        `uses` must never start pulling Python in
        (feature-nilpy-py-module-loader). }
      if isNilPy and pyLookupOK and (Length(UnitContent) = 0) then
      begin
        ConcatThree(basePath, '.py', '', path);
        LoadPySource(path, UnitContent);
        if Length(UnitContent) = 0 then
        begin
          ConcatThree(basePath, '.npy', '', path);
          LoadPySource(path, UnitContent);
        end;
        if Length(UnitContent) > 0 then isPyUnit := True;
      end;
    end;
    if Length(UnitContent) = 0 then
    begin
      if diagLine > 0 then
      begin
        { The C author wrote `#include "x.pas"`, so say include and say it in
          their own spelling. ErrorAt also passes withContext=False, which drops
          the `near:` window -- and that window was printing the preprocessor's
          internal __pxx_pascal_unit marker, a token the author never wrote and
          cannot grep for. }
        ConcatThree('include: Pascal unit source not found: ', diagSpell, '', emsg);
        ErrorAt(diagLine, emsg);
      end;
      ConcatThree('uses: unit source not found: ', basePath, '', emsg);
      Error(emsg);
    end;
  end;

  { A NILPY import looks for a sibling MODULE first, which is Python's own rule:
    the importing script's directory comes before anything the implementation
    ships. `from settings import get` must bind to settings.py next to the
    program even though the search chain below would reach lib/rtl first.
    Restricted to .py/.npy and to a NilPy compilation, so no Pascal `uses`
    resolution changes and a name with no local module still falls through to
    the RTL — which is how `import re` keeps finding lib/rtl/re.pas.
    (feature-nilpy-py-module-loader; the shadowing question this settles for
    NilPy is bug-nilpy-stdlib-name-binds-pascal-unit.) }
  { CurUnitDir only, never SourceFileDir: the directory that matters is the one
    holding the file doing the importing. For the program that IS its own
    directory (compiler.pas seeds CurUnitDir with it), which is Python's rule;
    for a Pascal unit it is that unit's directory, so `lib/pcl/tkinter.pas`'s
    `uses tk` cannot be hijacked by a stray tk.npy sitting next to the user's
    script — which is exactly what happened the first time a build ran out of a
    directory full of old test files. }
  if isNilPy and pyLookupOK and (not isPath) and (Length(UnitContent) = 0) then
  begin
    { An empty CurUnitDir means the importer was named without a directory
      (`pascal26 main.py`), so the bare name IS the relative path — the sibling
      is in the working directory. }
    { PyTryPackageSource, not two hand-rolled LoadFiles: a sibling may be a
      package DIRECTORY as well as a flat file. `from .inner import IN` passes
      the bare `inner` (the relative form skips the dots), and probing only
      `<CurUnitDir>/inner.py` missed `<CurUnitDir>/inner/__init__.py` — so a
      relative subpackage import failed with "no unit named inner" while the
      absolute `from pkg.inner import IN` on the SAME directory resolved fine.
      The resolver was never missing the package concept; the relative spelling
      simply never reached the probe that already knew it.
      bug-a-a-python-module-s-identity-is-its-name-not-its-file (symptom 2).

      Scope is unchanged — still the importing file's own directory, Python's
      own first rule — so the `tk.npy` shadowing note above still holds: this
      adds the `__init__` spelling, not a new root. }
    { …and for `from ..mod` the search starts one package UP, not here. The
      relative form passes the bare name (the dots are stripped by the
      frontend), so without the LEVEL every relative import was looked up in the
      importing file's own directory — right for `.`, wrong for every `..`.
      html5lib reaches its parent that way throughout (`filters/lint.py`:
      `from ..constants import namespaces`), and it failed as "no unit named
      constants" while the absolute `from html5lib.constants import ...` on the
      same tree resolved fine.
      bug-a-package-and-sibling-module-resolution-is-the-corpus-wall }
    { `from .inner.leaf import val`: a relative import whose module part is
      itself DOTTED names a file under a subpackage, `<rel dir>/inner/leaf.py`.
      The bare name here is the MANGLED one (`inner_leaf`), which names no
      file, so the import failed with "no unit named inner_leaf" while
      `from .inner import X` and the absolute `from pkg.inner.leaf import val`
      both resolved. Only for a relative import: an absolute dotted path is
      resolved from the package roots below, never from the importer's own
      directory. }
    relProbe := lo;
    if (pyRelLevel >= 1) and pyDottedIsPath then
      relProbe := PyDottedToRelPath(pyDotted);
    { `import x` in a module of a PACKAGE is absolute: the file beside it is
      `.x` and not `x` (packaging/_manylinux.py asks for a top-level module of
      its own name). The program's directory answers instead. }
    if (pyRelLevel = 0) and (CurUnitDir <> SourceFileDir) and (CurUnitDir <> '') and
       (PySourceExists(CurUnitDir + '__init__.py') or PySourceExists(CurUnitDir + '__init__.npy')) then
      PyTryPackageSource(SourceFileDir, relProbe, True, path, UnitContent)
    else
    PyTryPackageSource(PyRelativeDir(CurUnitDir, pyRelLevel), relProbe, True,
                       path, UnitContent);
    { ...and the module's OWN spelling. `lo` is lowercased, and a Python module
      name is case-sensitive on disk: `from . import MyMod` probed mymod.py and
      failed with "no unit named mymod", while `import pkg.MyMod` (whose dotted
      path keeps its case) resolved the same file.
      bug-n-a-relative-import-lowercases-the-module-name-but-an-absolute-one-does-not }
    if (Length(UnitContent) = 0) and (pyRelLevel >= 1) and
       (not pyDottedIsPath) and (name <> lo) then
      PyTryPackageSource(PyRelativeDir(CurUnitDir, pyRelLevel), name, True,
                         path, UnitContent);
    { A NAMESPACE PACKAGE -- a package directory with no `__init__` -- can be
      split across several roots, and CPython finds a relative import's
      module in any PORTION of it: micropython-lib ships umqtt.robust and
      umqtt.simple as two separate `umqtt/` directories, and robust.py's
      `from . import simple` is found only because an install merges them.
      So on a miss, a relative import from such a package also probes
      `<root>/<package>/` under every -Fu root. A regular package (one with an
      `__init__`) has exactly one directory, so it never reaches this. }
    if (Length(UnitContent) = 0) and (pyRelLevel >= 1) then
    begin
      nsDir := PyRelativeDir(CurUnitDir, pyRelLevel);
      nsName := nsDir;
      if (Length(nsName) > 0) and (nsName[Length(nsName)] = '/') then
        nsName := Copy(nsName, 1, Length(nsName) - 1);
      nsIdx := Length(nsName);
      while (nsIdx > 0) and (nsName[nsIdx] <> '/') do Dec(nsIdx);
      nsName := Copy(nsName, nsIdx + 1, Length(nsName) - nsIdx);
      nsIsRegular := False;
      nsProbe := nsDir + '__init__.py';
      nsFd := sysopen(nsProbe, 0);
      if nsFd >= 0 then begin sysclose(nsFd); nsIsRegular := True; end;
      nsProbe := nsDir + '__init__.npy';
      nsFd := sysopen(nsProbe, 0);
      if nsFd >= 0 then begin sysclose(nsFd); nsIsRegular := True; end;
      if (Length(nsName) > 0) and (not nsIsRegular) then
      begin
        nsIdx := 0;
        while (Length(UnitContent) = 0) and (nsIdx < PasUnitDirCount) do
        begin
          PyTryPackageSource(PasUnitDirs[nsIdx] + nsName + '/', relProbe, True,
                             path, UnitContent);
          Inc(nsIdx);
        end;
      end;
    end;
    if Length(UnitContent) > 0 then isPyUnit := True;
  end;

  { A NILPY import that names a PACKAGE ON DISK. The sibling probe above is
    Python's first rule and only ever finds a FLAT module; a dotted path
    (`from mypkg.core.bus import Bus`) is a directory path under a package
    ROOT, and until this existed it had exactly one resolution — the
    `mimic_<mangled>` shim built to stand in for third-party libraries — so no
    multi-module package could be compiled from its own source at all
    (feature-nilpy-dotted-imports-resolve-to-source-files).

    SOURCE BEFORE SHIM, deliberately: the program's own tree wins over a
    bundled stand-in of the same dotted name, which is both Python's sys.path
    order (the script's directory first) and the spirit of
    own-language-first resolution. The shim mapping is untouched and still
    answers everything this misses, so `import reportlab.pdfgen` is unchanged.

    Roots, in order: the MAIN script's directory (Python's sys.path[0] — not
    CurUnitDir, because an ABSOLUTE dotted path is resolved from the package
    root no matter which submodule wrote it, which is what makes
    `mypkg/document/dom.py`'s own `from mypkg.core.bus import ...` resolve),
    then the working directory, then the -Fu roots.

    A SINGLE-SEGMENT name only probes the `<name>/__init__` package form here:
    `<name>.py` is already covered — by the sibling probe above and the library
    -root lookup far below — and re-trying it at THIS position would move a
    flat module ahead of the `.pas` chain and let a stray `re.py` shadow
    lib/rtl/re.pas (bug-nilpy-stdlib-name-binds-pascal-unit). A package
    DIRECTORY shadowing an RTL unit is Python's own answer and is the shape
    `from mypkg import Bus` needs. }
  if isNilPy and pyLookupOK and (not isPath) and (Length(UnitContent) = 0) and (pyDotted <> '') then
  begin
    probePath := PyDottedToRelPath(pyDotted);
    PyTryPackageSource(SourceFileDir, probePath, pyDottedIsPath,
                       path, UnitContent);
    PyTryPackageSource('', probePath, pyDottedIsPath, path, UnitContent);
    pyRootIdx := 0;
    while (Length(UnitContent) = 0) and (pyRootIdx < PasUnitDirCount) do
    begin
      PyTryPackageSource(PasUnitDirs[pyRootIdx], probePath, pyDottedIsPath,
                         path, UnitContent);
      Inc(pyRootIdx);
    end;
    if Length(UnitContent) > 0 then isPyUnit := True;
  end;

  { --mimic-fpc: pxx's own RTL SHADOWS every search root (the unit's own dir,
    -Fu, ...) for units pxx ships. The mode exists to compile external FPC
    source against pxx's RTL surface, and an FPC tree carries its own
    types/sysutils/classes right next to the unit being compiled — parsing
    those walls immediately (e.g. types.pp:136, advanced-record class
    operators). Units pxx does not ship (fgl, rtlconsts, ...) fall through
    unchanged. Non-mimic order is untouched (-Fu before RTL = the PAL supply
    mechanism); mimic is never set during self-build. }
  if MimicFpc and (not isPath) and (Length(UnitContent) = 0) then
  begin
    if ExeDir = '' then
      rtldir := 'lib/rtl/'
    else
    begin
      ConcatThree(ExeDir, '../lib/rtl/', '', rtldir);
      { same two-levels-down re-anchor as the main block below — see its note }
      ConcatThree(rtldir, 'sysutils', '.pas', probeFile);
      LoadFileCI(probeFile, probeContent);
      if Length(probeContent) = 0 then
      begin
        ConcatThree(ExeDir, '../../lib/rtl/', '', probePath);
        ConcatThree(probePath, 'sysutils', '.pas', probeFile);
        LoadFileCI(probeFile, probeContent);
        if Length(probeContent) > 0 then rtldir := probePath;
      end;
      probeContent := '';
    end;
    ConcatThree(rtldir, lo, '.pas', path);
    LoadFileCI(path, UnitContent);
    if Length(UnitContent) = 0 then
    begin
      ConcatThree(rtldir, lo, '.pp', path);
      LoadFileCI(path, UnitContent);
    end;
    { CWD-relative fallback, mirroring the tail block (self-host tests run a
      /tmp compiler copy with CWD at the repo root) }
    if (Length(UnitContent) = 0) and (ExeDir <> '') then
    begin
      ConcatThree('lib/rtl/', lo, '.pas', path);
      LoadFileCI(path, UnitContent);
    end;
  end;

  { The including UNIT's own directory first, Pascal-only (.pas/.pp). A unit's
    sibling `uses` should bind to the Pascal unit next to it, never to an
    unrelated C header of the same base name reachable via a -I include root —
    e.g. lib/rtl/pxxcio's `uses math` must find lib/rtl/math.pas, NOT a
    -Ilib/crtl/include/math.h. Restricted to .pas/.pp so a C `uses "foo.c"`
    still resolves through the normal chain. }
  if (Length(UnitContent) = 0) and (CurUnitDir <> '') and (CurUnitDir <> SourceFileDir) then
  begin
    ConcatThree(CurUnitDir, lo, '.pas', path);
    LoadFileCI(path, UnitContent);
    if Length(UnitContent) = 0 then
    begin
      ConcatThree(CurUnitDir, lo, '.pp', path);
      LoadFileCI(path, UnitContent);
    end;
  end;
  { The user's own source directory — for a unit the USER named, and only then.
    A compiler-INJECTED `uses` must never bind here: the program did not ask for
    builtinheap, so a file of that name sitting beside it is not an override, it
    is a collision, and the compiler would silently swap its own runtime for it.
    Measured 2026-09-02: an empty `unit builtinheap; interface implementation
    end.` next to a five-line hello program takes over, and a STALE but valid
    copy is the dangerous shape — it compiles, and every measurement afterwards
    reads as "my change to the RTL did nothing". That cost a session most of an
    afternoon; strace showed the openat and nothing else could.

    The .c/.h probes in this same group take the guard too, and not on
    principle: with only the Pascal probes guarded, a `builtinheap.c` of one
    line beside the same program still took over (`unresolved forward:
    PXXStrFromLit in lib/rtl/pxxcio.pas`). Every name reachable this way is an
    RTL unit the compiler injects -- builtinheap, builtin, math, textfile,
    pxxcio, softfloat, pylib, promocore, palthreadobj -- and `math` or
    `textfile` beside a user's program is not a far-fetched filename.

    Deliberately NOT extended to the -Fu roots below: an explicit -Fu override
    of an RTL unit is a supported mechanism and test/aintostr_units relies on it
    (its builtinheap.pas is a documented impostor whose whole job is to reach a
    compiler diagnostic). The difference is that -Fu is something the user
    typed and a file lying in a directory is not. }
  if (Length(UnitContent) = 0) and (not isAmbientLoad) then
  begin
    ConcatThree(SourceFileDir, lo, '.pas', path);
    LoadFileCI(path, UnitContent);
  end;
  if (Length(UnitContent) = 0) and (not isAmbientLoad) then
  begin
    ConcatThree(SourceFileDir, lo, '.pp', path);
    LoadFileCI(path, UnitContent);
  end;
  if (Length(UnitContent) = 0) and (not isAmbientLoad) then
  begin
    ConcatThree(SourceFileDir, cName, '.c', path);
    LoadInput(path, UnitContent);
    if Length(UnitContent) > 0 then isCUnit := True;
  end;
  if (Length(UnitContent) = 0) and (not isAmbientLoad) then
  begin
    ConcatThree(SourceFileDir, cName, '.h', path);
    LoadInput(path, UnitContent);
    if Length(UnitContent) > 0 then begin isCUnit := True; isCHeader := True; end;
  end;

  { User unit search roots (`-Fu<dir>` / `-I<dir>`), in flag order. Searched
    after the including file's own directory and before the compiler-anchored
    builtin/RTL/LCL dirs, so a project or per-platform dir (e.g.
    lib/rtl/platform/posix/) can supply or override a unit by name — the PAL
    backend-selection mechanism. Dirs carry a trailing '/' (AddPasUnitDir).

    A C CANDIDATE FOUND HERE IS HELD BACK, not taken. `-I<dir>` adds a root for
    BOTH `#include` and `uses` (compiler.pas, feature-dynamic-include-paths-
    config), so `-Ilib/crtl/include` put twenty-seven C headers on the Pascal
    unit path — three of which, math.h / netdb.h / strings.h, share a basename
    with an RTL unit. Taking the header here meant it beat lib/rtl/math.pas,
    which is searched further down, and the damage went two ways:

      * the loud one, when the header lacks the symbol: `uses strings` +
        `-Ilib/crtl/include` gives `undefined variable (StrPas)`, pointing at
        the use rather than at the flag;
      * the SILENT one, when the header HAS it: the reference binds, `ok:`
        prints, and the `uses` becomes a dynamic import — the binary carries a
        DT_NEEDED on `libstrings.so` and dies at load. Nothing in the build
        says so.

    So the rule is namespace ordering, not a special case for these three
    names: a Pascal unit ANYWHERE on the chain outranks a C header found in a
    search root. The header is still reachable — it is adopted below if the
    whole Pascal chain misses — which is what keeps a real FFI `uses <header>`
    working when no `.pas` of that name exists.

    NOT extended to the SourceFileDir probes above: a `.c`/`.h` sitting next to
    the program you are compiling is an explicit local choice, and the reported
    defect is about a root reached through a flag. Different question, left
    alone deliberately.
    bug-a-a-c-include-path-captures-a-pascal-uses-and-emits-a-dynamic-import }
  i := 0;
  while (Length(UnitContent) = 0) and (i < PasUnitDirCount) do
  begin
    ConcatThree(PasUnitDirs[i], lo, '.pas', path);
    LoadFileCI(path, UnitContent);
    if Length(UnitContent) = 0 then
    begin
      ConcatThree(PasUnitDirs[i], lo, '.pp', path);
      LoadFileCI(path, UnitContent);
    end;
    if (Length(UnitContent) = 0) and (Length(deferredCContent) = 0) then
    begin
      ConcatThree(PasUnitDirs[i], cName, '.c', path);
      LoadInput(path, deferredCContent);
      if Length(deferredCContent) > 0 then
      begin
        deferredCPath := path;
        deferredCIsHeader := False;
      end;
    end;
    if (Length(UnitContent) = 0) and (Length(deferredCContent) = 0) then
    begin
      ConcatThree(PasUnitDirs[i], cName, '.h', path);
      LoadInput(path, deferredCContent);
      if Length(deferredCContent) > 0 then
      begin
        deferredCPath := path;
        deferredCIsHeader := True;
      end;
    end;
    Inc(i);
  end;

  { Library directories, anchored to the compiler binary. ONE owner, because
    `pxx --where` has to report the same answer this search uses — a diagnostic
    that re-derives the paths is a diagnostic that goes stale silently.
    feature-toolchain-cli-ux }
  ResolveToolchainDirs(cdir, bdir, rtldir, lcldir, asmdir);

  if Length(UnitContent) = 0 then
  begin
    { If not found in base dir, try compiler's local directory or common locations }
    ConcatThree(cdir, lo, '.pas', path);
    LoadFileCI(path, UnitContent);
    if Length(UnitContent) = 0 then
    begin
      ConcatThree(cdir, lo, '.pp', path);
      LoadFileCI(path, UnitContent);
    end;
    if Length(UnitContent) = 0 then
    begin
      ConcatThree(cdir, cName, '.c', path);
      LoadInput(path, UnitContent);
      if Length(UnitContent) > 0 then isCUnit := True;
    end;
    if Length(UnitContent) = 0 then
    begin
      ConcatThree(cdir, cName, '.h', path);
      LoadInput(path, UnitContent);
      if Length(UnitContent) > 0 then begin isCUnit := True; isCHeader := True; end;
    end;
  end;

  if Length(UnitContent) = 0 then
  begin
    { Compiler-specific runtime units (builtin: the auto-included heap allocator
      and Str/Val/variant helpers). Not user RTL, so it lives with the compiler. }
    ConcatThree(bdir, lo, '.pas', path);
    LoadFileCI(path, UnitContent);
    if Length(UnitContent) = 0 then
    begin
      ConcatThree(bdir, lo, '.pp', path);
      LoadFileCI(path, UnitContent);
    end;
  end;

  if Length(UnitContent) = 0 then
  begin
    { RTL library units }
    ConcatThree(rtldir, lo, '.pas', path);
    LoadFileCI(path, UnitContent);
    if Length(UnitContent) = 0 then
    begin
      ConcatThree(rtldir, lo, '.pp', path);
      LoadFileCI(path, UnitContent);
    end;
    { A C candidate already held back from a search root OUTRANKS this one:
      the deferral reorders C behind Pascal, never behind other C. Without
      this guard `-Futest/gtk3stock`'s gtk3_c.h lost to lib/pcl/gtk3_c.h and
      the shadow was silently defeated — and the test that shadow exists for
      could not see it, because both headers now include the installed GTK
      surface and produce byte-identical output. Found with a `#error` poison
      probe, not by reading. }
    if (Length(UnitContent) = 0) and (Length(deferredCContent) = 0) then
    begin
      ConcatThree(rtldir, cName, '.h', path);
      LoadInput(path, UnitContent);
      if Length(UnitContent) > 0 then begin isCUnit := True; isCHeader := True; end;
    end;
  end;

  if Length(UnitContent) = 0 then
  begin
    { PCL widgetset units (.pas/.pp), plus C-header/C-source imports that live
      alongside them (e.g. lib/pcl/gtk3_c.h, the GTK binding pulled by gtk3.pas).
      The RTL dir already tries .h; mirror it here so a PCL unit can `uses` a
      sibling .h/.c with no explicit -Fu/-I. }
    ConcatThree(lcldir, lo, '.pas', path);
    LoadFileCI(path, UnitContent);
    if Length(UnitContent) = 0 then
    begin
      ConcatThree(lcldir, lo, '.pp', path);
      LoadFileCI(path, UnitContent);
    end;
    { A held-back search-root C candidate outranks these too — see the note at
      the RTL .h probe above. }
    if (Length(UnitContent) = 0) and (Length(deferredCContent) = 0) then
    begin
      ConcatThree(lcldir, cName, '.c', path);
      LoadInput(path, UnitContent);
      if Length(UnitContent) > 0 then isCUnit := True;
    end;
    if (Length(UnitContent) = 0) and (Length(deferredCContent) = 0) then
    begin
      ConcatThree(lcldir, cName, '.h', path);
      LoadInput(path, UnitContent);
      if Length(UnitContent) > 0 then begin isCUnit := True; isCHeader := True; end;
    end;
  end;

  if Length(UnitContent) = 0 then
  begin
    { lib/asmcore — the standalone multi-target instruction-encoder library
      (feature-asmcore-encoder-library). A built-in peer of RTL/PCL: any
      program can `uses asmcore_base, asmcore_x64` with no -Fu, same as the
      compiler's own .asm frontend / inline-asm branch encoding do. }
    ConcatThree(asmdir, lo, '.pas', path);
    LoadFileCI(path, UnitContent);
    if Length(UnitContent) = 0 then
    begin
      ConcatThree(asmdir, lo, '.pp', path);
      LoadFileCI(path, UnitContent);
    end;
  end;

  { CWD-relative fallback (only meaningful when ExeDir is set and differs from
    the repo root, e.g. the self-host tests run a /tmp copy of the compiler with
    CWD at the repo root where compiler/ + lib/ live). }
  if (Length(UnitContent) = 0) and (ExeDir <> '') then
  begin
    ConcatThree('compiler/', lo, '.pas', path);
    LoadFileCI(path, UnitContent);
    if Length(UnitContent) = 0 then begin ConcatThree('compiler/builtin/', lo, '.pas', path); LoadFileCI(path, UnitContent); end;
    if Length(UnitContent) = 0 then begin ConcatThree('lib/rtl/', lo, '.pas', path); LoadFileCI(path, UnitContent); end;
    if Length(UnitContent) = 0 then begin ConcatThree('lib/pcl/', lo, '.pas', path); LoadFileCI(path, UnitContent); end;
    if Length(UnitContent) = 0 then begin ConcatThree('lib/asmcore/', lo, '.pas', path); LoadFileCI(path, UnitContent); end;
    if Length(UnitContent) = 0 then begin ConcatThree('compiler/', lo, '.pp', path); LoadFileCI(path, UnitContent); end;
    if Length(UnitContent) = 0 then begin ConcatThree('lib/rtl/', lo, '.pp', path); LoadFileCI(path, UnitContent); end;
    if Length(UnitContent) = 0 then begin ConcatThree('lib/pcl/', lo, '.pp', path); LoadFileCI(path, UnitContent); end;
    if Length(UnitContent) = 0 then begin ConcatThree('lib/asmcore/', lo, '.pp', path); LoadFileCI(path, UnitContent); end;
    if (Length(UnitContent) = 0) and (Length(deferredCContent) = 0) then
    begin
      ConcatThree('lib/rtl/', cName, '.h', path); LoadInput(path, UnitContent);
      if Length(UnitContent) = 0 then begin ConcatThree('lib/pcl/', cName, '.h', path); LoadInput(path, UnitContent); end;
      if Length(UnitContent) = 0 then begin ConcatThree('compiler/', cName, '.h', path); LoadInput(path, UnitContent); end;
      if Length(UnitContent) > 0 then begin isCUnit := True; isCHeader := True; end;
    end;
    if (Length(UnitContent) = 0) and (Length(deferredCContent) = 0) then
    begin
      ConcatThree('compiler/', cName, '.c', path); LoadInput(path, UnitContent);
      if Length(UnitContent) > 0 then isCUnit := True;
    end;
  end;

  { The held-back C candidate from a `-I`/`-Fu` search root, adopted now that
    every Pascal probe has missed. This is the second half of the deferral
    above and the reason it is an ORDERING change rather than a removal: a real
    FFI `uses <header>` still resolves exactly as before whenever no `.pas` of
    that name exists anywhere on the chain, which is every case in the tree
    except math / netdb / strings.

    Placed after the CWD-relative fallback so no other C probe can be reordered
    by this. That was checked rather than assumed: the only `.h`/`.c` files the
    later blocks can reach are lib/pcl/gl_c.h, lib/pcl/gtk3_c.h and
    lib/rtl/math_ext.h, and none of them shares a basename with anything a
    search root is likely to carry. }
  { …except for a bare NIL PYTHON import, which takes it LATER, under the same
    rule as the host headers: after the .py/.npy probes and only when no
    mimic_ shim of that name exists. The installed ./pxx wrapper passes every
    lib/ directory as -Fu, lib/crtl/include among them, so `import time` bound
    lib/crtl/include/time.h here and never reached mimic_time: time.sleep was
    "no member sleep came of the qualifier time", and `import string` failed
    the same way through string.h. The bare compiler has no such root, which
    is why it only broke through the wrapper. An explicit header spelling
    (`import 'x.h'`, language c) has pyLookupOK False and is untouched.
    bug-n-an-installed-pxx-binds-import-time-to-a-c-header }
  if (Length(UnitContent) = 0) and (Length(deferredCContent) > 0) and
     not (isNilPy and pyLookupOK and (not isPath)) then
  begin
    UnitContent := deferredCContent;
    path := deferredCPath;
    isCUnit := True;
    isCHeader := deferredCIsHeader;
  end;

  { AN IMPORT THAT PINNED ANOTHER LANGUAGE does not get a Pascal source. Tested
    on the path a probe actually LOADED, once, rather than by guarding each of
    the eight .pas/.pp probes above: the question is what was resolved, and a
    predicate repeated at eight sites is eight chances for one of them to drift.
    Probes only read files, so dropping the content here is the same as never
    having run them.
    The carve-out: a unit that declares itself a cpyext EXTENSION MODULE is a
    Python module, so a bare NilPy import of it was never the refusal's subject
    — see PyUnitDeclaresExtensionModule above. }
  pasRefusedPath := '';
  if (Length(UnitContent) > 0) and (not pasLookupOK) and PathIsPascalSource(path) and
     not ((pyImportLang = 'py') and PyUnitDeclaresExtensionModule(UnitContent)) then
  begin
    if pyImportLang = 'py' then pasRefusedPath := path;
    UnitContent := '';
    path := '';
  end;

  { HOST HEADERS. `import <c-header>` is a DESIGNED NilPy feature — the
    wrapper-free NilPy-to-C arc that `import sqlite3` and `import stdlib`
    (test_nilpy_import_sqlite, test_nilpy_c_pointer) depend on — so this route
    stays. What was wrong is its POSITION: it ran before the .py/.npy library
    lookup and before the mimic_ shim, so a Python stdlib name that ALSO names
    a C header lost to the header. `import string` found /usr/include/string.h
    and the failure surfaced later as `undefined variable (ascii_lowercase)`,
    pointing at the attribute rather than at the import.
    For a NilPy import these probes therefore run LATER — see the second call
    below, after everything Python-shaped has had its turn. Every other
    frontend keeps the original order.
    bug-nilpy-python-import-resolves-against-c-headers }
  if (Length(UnitContent) = 0) and (not isNilPy) then
    PyTryHostHeader(cName, path, UnitContent, isCUnit, isCHeader);

  { A NilPy module SHIPPED IN A LIBRARY ROOT. The sibling probe far above is
    Python's own rule (the importing file's directory wins), but when it misses,
    the rest of the chain resolves UNITS — `.pas` / `.pp` / `.c` / `.h` — and
    never `.py`. So a NilPy module placed in `lib/**` was unreachable: the
    identical file imported fine as a sibling and failed from `lib/pcl/` with
    "no unit named ...". That is what blocks shipping any library written in
    NilPy (feature-nilpy-import-a-py-module-from-the-library-path).

    Deliberately LAST among the real lookups, and before the mimic_ shim
    mapping only:

      - after every `.pas` lookup, so no program that compiles today can change
        resolution — a NilPy library does not silently shadow a same-named
        Pascal unit, and replacing one is an explicit swap (delete the .pas).
        The ordering here carries more subtlety than it looks
        (bug-nilpy-stdlib-name-binds-pascal-unit);
      - before the shim, because a module we actually ship should beat a
        mimic_ substitution for the same name.

    The sibling-first rule above is untouched — it is load-bearing (see the
    `tk.npy` note there). }
  if (Length(UnitContent) = 0) and isNilPy and pyLookupOK and (not isPath) then
  begin
    pyRootIdx := 0;
    while (Length(UnitContent) = 0) and (pyRootIdx < PasUnitDirCount) do
    begin
      ConcatThree(PasUnitDirs[pyRootIdx], lo, '.py', path);
      LoadPySource(path, UnitContent);
      if Length(UnitContent) = 0 then
      begin
        ConcatThree(PasUnitDirs[pyRootIdx], lo, '.npy', path);
        LoadPySource(path, UnitContent);
      end;
      Inc(pyRootIdx);
    end;
    if Length(UnitContent) = 0 then
    begin
      ConcatThree(rtldir, lo, '.py', path);   LoadPySource(path, UnitContent);
    end;
    if Length(UnitContent) = 0 then
    begin
      ConcatThree(rtldir, lo, '.npy', path);  LoadPySource(path, UnitContent);
    end;
    if Length(UnitContent) = 0 then
    begin
      ConcatThree(lcldir, lo, '.py', path);   LoadPySource(path, UnitContent);
    end;
    if Length(UnitContent) = 0 then
    begin
      ConcatThree(lcldir, lo, '.npy', path);  LoadPySource(path, UnitContent);
    end;
    if Length(UnitContent) > 0 then isPyUnit := True;
  end;

  { …and NOW the host headers for a NilPy import — but only when no mimic_ shim
    of that name exists, since a shim we ship IS the Python module and must beat
    a same-named C header. `import string` reaches mimic_string, not string.h.

    THE EXAMPLE THAT USED TO STAND HERE HAS COME TRUE AND IS KEPT AS THE WORKED
    CASE. It read *"`import sqlite3` still reaches sqlite3.h (nothing ships a
    mimic_sqlite3)"*, and on 2026-09-11 lib/rtl/mimic_sqlite3.pas landed, so the
    shim now answers and the header does not. That is this rule DECIDING, not
    breaking: a Python program writing `import sqlite3` means CPython's DB-API,
    and a same-named header in /usr/include is an accident of this machine's
    include path. Two tests were written against the header route
    (test_nilpy_import_sqlite, test_nilpy_sqlite_crud — out-param return
    lifting, char* to managed string) and they went red on exactly this line.

    `--no-shims` IS THE DOOR THEY MOVED TO, and making it one is the clause
    below. The flag's own refusal says it *"refuses the mimic_ substitution"*,
    so resolving as if no shim existed is what it already claims to do; before
    this it fell out of the resolver early and refused the IMPORT, which turned
    "do not substitute" into "do not import" and left no spelling at all
    reaching a header a shim shadows.
    bug-n-no-shims-refuses-instead-of-resolving-what-the-shim-shadowed }
  { The -Fu/-I root's held-back C candidate first (see its deferral above):
    a search root the user or the wrapper named is more specific than the host
    include path, so it keeps its precedence over /usr/include -- it only lost
    its place ahead of the Python probes and the shim. }
  if (Length(UnitContent) = 0) and isNilPy and pyLookupOK and (not isPath) and
     (Length(deferredCContent) > 0) and
     (NoShims or (not PyMimicShimExists(lo, rtldir, lcldir))) then
  begin
    UnitContent := deferredCContent;
    path := deferredCPath;
    isCUnit := True;
    isCHeader := deferredCIsHeader;
  end;
  if (Length(UnitContent) = 0) and isNilPy and (pyImportLang <> 'pas') and
     (NoShims or (not PyMimicShimExists(lo, rtldir, lcldir))) then
    PyTryHostHeader(cName, path, UnitContent, isCUnit, isCHeader);
  { a name Python's library has, answered by a C header: say so, as the shim
    route does. The list is what CPython 3.14 and a glibc /usr/include share and
    lib/rtl does not serve. }
  if (Length(UnitContent) > 0) and isNilPy and pyLookupOK and (not isPath) and isCHeader and (not PyLexClosureMode) and
     (Pos(',' + lo + ',', ',curses,errno,fcntl,fnmatch,getopt,glob,grp,locale,lzma,math,'
          + 'pty,pwd,resource,sched,select,signal,spwd,syslog,termios,time,zlib,') > 0) then
  begin
    ConcatThree('note: import ', lo, ' is the C header ' + path + ', not a Python module', emsg);
    WriteLn(emsg);
  end;

  { THE COLLISION, NAMED. A bare import found a Pascal unit of that name and was
    refused it, and nothing Python-shaped answered either — so the honest
    failure says which unit it declined and how to ask for it on purpose,
    instead of "no unit named classes and no shim mimic_classes", which denies
    the existence of a file the resolver just read.

    After the .py/.npy and host-header probes and before the shim mapping: a
    mimic_ shim IS the Python module of that name, so if one exists it answers
    and there is no collision to report. }
  if (Length(UnitContent) = 0) and isNilPy and (pasRefusedPath <> '') and not SoftUnitResolve and
     (NoShims or (not PyMimicShimExists(lo, rtldir, lcldir))) then
  begin
    emsg := 'import: ' + lo + ' is the Pascal unit ' + pasRefusedPath +
            ', not a Python module — a bare NilPy import resolves to Python '
            + '(.py/.npy) only. To reach the Pascal unit, name it with its '
            + 'extension: import ''' + lo + '.pas'' as ' + lo;
    Error(emsg);
  end;

end;

function PasCondProbeLexUnit(const unm: AnsiString): Boolean;
{ Resolve one used unit by name and APPEND its tokens to the stream, lexed the
  way a probe lexes: quiet, from the command-line define and directive
  baseline, from an empty {$if} stack, includes spliced. False, with nothing
  appended, for a unit it cannot read as Pascal. The caller owns the rollback
  (`TokCount := <where it was>`).

  Split out of PasCondProbeUsedUnits so the set-constant question can lex the
  units a probed unit names, at the SAME depth -- see that routine's
  PCQ_SETCONST arm. Every discipline below was a measured failure first; that
  is why there is one copy of it. }
var rPath, rEmsg: AnsiString;
    rIsC, rIsH, rIsPy: Boolean;
    savedCondCount: Integer;
    savedQuiet: Boolean;
begin
  Result := False;
  UnitContent := '';
  rIsC := False; rIsH := False; rIsPy := False;
  rPath := ''; rEmsg := '';
  ResolveUsesUnitSource(unm, LowerCase(unm), unm, False, False, 0, '',
                        True, False, '', '', False, 0,
                        rPath, rIsC, rIsH, rIsPy, rEmsg);
  if (Length(UnitContent) = 0) or rIsC or rIsPy then Exit;
  { each unit is lexed from the COMMAND-LINE baseline, which is
    FPC's scoping rule for {$define} and the per-file directives --
    the same reset ParseUsesUnitBody performs before a real load. }
  PasResetDefinesToBaseline;
  PasResetDirectivesToBaseline;
  CurUnitDir := GetFilePath(rPath);
  Inc(ProbeDepth);
  { QUIET WHILE PROBING, for the reason the pre-pass is quiet: we
    are lexing this unit to LOOK AT ITS DECLARATIONS, and its own
    conditionals get evaluated on the way past with whatever the
    probe can see, which is less than the real compile will see.
    Without this, an unanswerable `{$if}` INSIDE the probed unit
    raises a hard error from inside the probe and takes the whole
    compile with it -- measured 2026-09-09 on FPC's globals.pas,
    where probing it for `bestreal` re-entered its own
    `{$if sizeof(bestreal)...}` one level down and died there
    rather than answering. The real lex of that unit, when it
    happens, evaluates the same directive with everything present
    and reports it properly if it still cannot. }
  savedQuiet := PasCondQuiet;
  PasCondQuiet := True;
  { AND THE PROBED UNIT LEXES FROM AN EMPTY {$if} STACK, which is
    the same discipline as the two baseline resets above and was
    the missing third. PasCondCount is per-FILE, and LexAppend runs
    the file to its EOF, where `PasCondCount > 0` is reported as
    `unterminated conditional directive`. Enter the probe from
    inside ANY conditional -- depth 1 is enough -- and that check
    fires on a perfectly balanced unit, because the count it sees
    is the outer file's plus the probed file's.

    THE PROBE ALSO RE-LEXES THE FILE IT IS CURRENTLY INSIDE, and
    that is what makes the arithmetic visible rather than academic:
    the walk scans the WHOLE token stream for `uses`, and when this
    unit is itself being lexed through LexAppend the stream already
    holds its PARENT's `uses <thisunit>`. So the probe resolves this
    very file and lexes it again from the outer count. Measured
    2026-09-09 on FPC's entfile.pas (2131 lines, 170 openers, 170
    {$endif}) and reduced to 14+5+3 lines; `{$if declared(X)}` has
    the same shape and had it first, so this is not new with the
    const/alias questions -- it is one conditional deep in ANY unit
    a used unit is probed from.
    bug-p-a-conditional-probe-launched-inside-a-conditional-unbalances-the-stack }
  savedCondCount := PasCondCount;
  PasCondCount := 0;
  { AND ITS INCLUDES ARE SPLICED FIRST, which is what this routine's
    own header says it does and what it did not do. LexAppend is the
    real lexer but it is not the whole front of it: a unit's `{$I}`
    directives are expanded by ExpandIncludes, which ParseUsesUnitBody
    calls before the real LexAppend of the same content and the probe
    did not. So a name declared in an .inc was invisible, and so was
    every name behind a define an .inc SETS: measured 2026-09-09,
    globtype.pas declares `PUint = qword` inside
    {$ifdef cpu64bitaddr}, and cpu64bitaddr is derived by
    fpcdefs.inc -- so the probe skipped the whole arm, `PUint` read
    as undeclared, and the two-hop walk
    TConstPtrUInt -> PUint -> qword stopped one hop short on the
    unit that 18 of FPC's 207 compiler units ask about. The
    header's own census is the size of it: 151 of 400 FPC unit
    interfaces (38%) contain an {$I}. }
  ExpandIncludes(UnitContent, GetFilePath(rPath), '');
  LexAppend(UnitContent);
  PasCondCount := savedCondCount;
  PasCondQuiet := savedQuiet;
  Dec(ProbeDepth);
  Result := True;
end;

function PasCondProbeLexUsesOf(lo, hi: Integer): Integer;
{ The second hop of a set-constant probe: lex every unit the INTERFACE in
  [lo, hi) names -- the `uses` clauses before `implementation`, which are the
  only units an interface constant's terms can come from. Returns how many it
  could not read. Path-form names are skipped for the reason
  PasCondProbeUsedUnits gives. }
var k, u, ci, unread: Integer;
    unm: AnsiString;
    isPathForm: Boolean;
begin
  unread := 0;
  k := lo;
  while k < hi do
  begin
    { `implementation` lexes as an identifier, not a keyword token }
    if (Tokens[k].Kind = tkIdent) and
       CaseEqual(PasCondTokText(k), 'implementation') then Break;
    if Tokens[k].Kind = tkUses then
    begin
      u := k + 1;
      while (u < hi) and (Tokens[u].Kind <> tkSemicolon) do
      begin
        if Tokens[u].Kind = tkIdent then
        begin
          unm := PasCondTokText(u);
          isPathForm := False;
          for ci := 1 to Length(unm) do
            if unm[ci] = '/' then isPathForm := True;
          if (not isPathForm) and (not PasCondProbeLexUnit(unm)) then
            Inc(unread);
        end;
        Inc(u);
      end;
      k := u;
    end;
    Inc(k);
  end;
  Result := unread;
end;

function PasCondProbeUsedUnitsNow(const nm: AnsiString;
                               arity, question: Integer): Boolean;
{ `{$if declared(X)}` WHERE X LIVES IN A USED UNIT.

  PasCondNameDeclared scans the token stream, and a used unit is not in it:
  LexAppend puts a unit's tokens there at PARSE time, while every conditional in
  the main file is decided during LexAll. So `declared()` answered False for a
  type the very same program then constructs -- and False is indistinguishable
  from a correct negative, which is the common case, so nothing looked wrong. A
  conditional that takes the wrong branch does not produce a wrong value; it
  produces a different program.

  WHY THIS LEXES THE UNIT INSTEAD OF SCANNING ITS TEXT. Measured over 400 real
  FPC unit sources: 151 interfaces (38%) contain an {$I} include and 94 (24%) a
  conditional, so the declarations are not all IN the file, and a text scan
  answers False for a name that lives in an .inc it never opened -- this
  ticket's own silent negative, one level down. lib/rtl is 0/111 on includes, so
  a fixture built from our own RTL cannot sample that at all. LexAppend handles
  includes and conditionals because it is the real lexer, and its own comment
  says it already runs re-entrantly.

  WHY IT ASKS ResolveUsesUnitSource RATHER THAN LOOKING FOR THE FILE ITSELF: the
  search chain has C stages in ordering-significant positions, so a Pascal-only
  copy would report a .pas the compile never reads. See that procedure's header.

  WHAT IT DOES NOT DO, stated rather than left to be discovered:
  * TRANSITIVE uses. Only the units named in this file are probed, not the units
    THEY name. FPC sees the transitive interface; we do not yet. The direction of
    the residual error is False-when-True, i.e. the same defect, narrowed.
  * ARITY. `declared(TDel)` where only `TDel<T>` exists answers True here and
    False under FPC. Untouched by this change and still open on the ticket.
  * A UNIT IT CANNOT READ. Counted and reported by the caller as a WARNING beside
    the False -- see PasCondNameDeclared. It cannot REFUSE: False is the correct
    answer for the case this operator was written for (a profile with no such
    unit), so refusing would regress every defensive declared() in a program
    with any uses clause at all.
  bug-p-declared-cannot-see-a-used-units-declarations

  THREE QUESTIONS THROUGH ONE WALK (2026-09-09). `question` selects the range
  predicate applied to the lexed unit: PCQ_DECLARED is the original, PCQ_CONSTINT
  asks what integer a source `const` equals and PCQ_TYPEALIAS what one token a
  `type A = B;` names. Generalised rather than copied: the WALK is the expensive
  and subtle half of this routine -- ResolveUsesUnitSource rather than a
  Pascal-only file search, the ProbeDepth guard that makes a legal `a uses b,
  b uses a` terminate, the per-unit reset to the command-line define baseline --
  and none of that differs by question, while a second copy of it would drift
  exactly the way this file's forwards each record. The answers that do not fit
  in a Boolean come back in PasCondProbeInt / PasCondProbeStr.
  bug-p-a-conditional-directive-cannot-read-a-constant-or-a-type-the-source-declares }
var k, u, savedTC, unreadable, savedCondCount, hi: Integer;
    savedQuiet: Boolean;
    unm, rPath, rEmsg: AnsiString;
    rIsC, rIsH, rIsPy, isPathForm: Boolean;
    ci: Integer;
begin
  Result := False;
  PasCondUnitsUnread := 0;
  { A probed unit's OWN conditionals must not probe -- `a uses b` and `b uses a`
    is legal and would not terminate. Conservative on purpose: at depth the
    answer falls back to what the stream already shows, which is this defect
    narrowed rather than a new one. }
  if ProbeDepth > 0 then Exit;
  unreadable := 0;
  { the last unit named wins, so from the end }
  k := TokCount - 1;
  while k >= PasLexFileStart do
  begin
    if Tokens[k].Kind = tkUses then
    begin
      u := k + 1;
      while (u < TokCount) and (Tokens[u].Kind <> tkSemicolon) do Inc(u);
      Dec(u);
      while u > k do
      begin
        if Tokens[u].Kind = tkIdent then
        begin
          unm := PasCondTokText(u);
          isPathForm := False;
          for ci := 1 to Length(unm) do
            if unm[ci] = '/' then isPathForm := True;
          { A path-form `uses './x'` reaches the resolver's isPath arm, which
            calls Error on a miss. An unresolvable one is the PARSER's
            diagnostic to raise, at the parser's line -- raising it here would
            move a real error to the preprocessor and blame a conditional. }
          if not isPathForm then
          begin
            savedTC := TokCount;
            if not PasCondProbeLexUnit(unm) then
              Inc(unreadable)
            else
            begin
              { only what the interface declares can be seen from here }
              hi := savedTC;
              while (hi < TokCount) and
                    not ((Tokens[hi].Kind = tkIdent) and (Tokens[hi - 1].Kind <> tkDot) and
                         CaseEqual(PasCondTokText(hi), 'implementation')) do Inc(hi);
              if question = PCQ_CONSTINT then
              begin
                if PasCondConstIntIn(nm, savedTC, hi, PasCondProbeInt) then
                  Result := True;
              end
              else if question = PCQ_TYPEALIAS then
              begin
                if PasCondTypeAliasIn(nm, savedTC, hi, PasCondProbeStr) then
                  Result := True;
              end
              else if question = PCQ_ENUMORD then
              begin
                if PasCondEnumOrdIn(nm, savedTC, hi, PasCondProbeInt) then
                  Result := True;
              end
              else if question = PCQ_SETCONST then
              begin
                if PasCondSetConstIn(nm, savedTC, hi, PasCondProbeSet, 0) then
                  Result := True
                { ONE MORE HOP, AND ONLY ONE, AND NOT A NESTED PROBE. The set is
                  declared in this unit but a TERM lives in a unit IT uses --
                  FPC's cpuinfo `supported_optimizerswitches =
                  genericlevel1optimizerswitches + ...` over globtype's sets,
                  asked from nld.pas:700. This unit's tokens are still in the
                  stream, so lex the units ITS interface names after them, at
                  this same depth (the ProbeDepth guard stays: nothing here
                  runs inside a probed unit's lexing), and resolve the set over
                  the union. Capped at this one hop: a term two units further
                  still declines, which is today's answer one level further
                  out, and FPC's cyclic uses graph cannot recurse through it.
                  bug-p-a-conditional-set-constant-whose-terms-live-two-units-away-declines }
                else if PasCondNameDeclaredIn(nm, 0, savedTC, hi) then
                begin
                  PasCondProbeLexUsesOf(savedTC, TokCount);
                  if PasCondSetConstIn(nm, savedTC, TokCount, PasCondProbeSet, 0) then
                    Result := True;
                end;
              end
              else if PasCondDeclVisible(nm, arity, savedTC, hi, False) then
                Result := True;
              TokCount := savedTC;
              if Result then
              begin
                PasCondUnitsUnread := 0;
                Exit;
              end;
            end;
          end;
        end;
        Dec(u);
      end;
    end;
    Dec(k);
  end;
  PasCondUnitsUnread := unreadable;
end;

const PCC_MAX = 64;
var PccKey: array[0..PCC_MAX - 1] of AnsiString;
    PccStr: array[0..PCC_MAX - 1] of AnsiString;
    PccInt: array[0..PCC_MAX - 1] of Int64;
    PccUnread: array[0..PCC_MAX - 1] of Integer;
    PccYes: array[0..PCC_MAX - 1] of Boolean;
    PccSet: array[0..PCC_MAX - 1, 0..31] of Byte;
    PccCount: Integer = 0;

function PasCondProbeUsedUnits(const nm: AnsiString;
                               arity, question: Integer): Boolean;
{ The probe reads every used unit, so its answers are kept: a unit that asks
  `$if datatype<>single` in an include it reads nine times took minutes. The
  answer depends on the question and on the units that are named so far.
  bug-p-a-conditional-reads-the-used-units-again-each-time }
var key: AnsiString; k, i, at: Integer; inUses: Boolean;
begin
  if ProbeDepth > 0 then
  begin
    PasCondProbeUsedUnits := PasCondProbeUsedUnitsNow(nm, arity, question);
    Exit;
  end;
  key := ULower(nm) + ' ' + AIntToStr(question) + ' ' + AIntToStr(arity);
  inUses := False;
  for k := PasLexFileStart to TokCount - 1 do
    if Tokens[k].Kind = tkUses then inUses := True
    else if inUses then
    begin
      if Tokens[k].Kind = tkSemicolon then inUses := False
      else key := key + ' ' + PasCondTokText(k);
    end;
  for i := 0 to PccCount - 1 do
    if (i < PCC_MAX) and (PccKey[i] = key) then
    begin
      PasCondProbeInt := PccInt[i];
      PasCondProbeStr := PccStr[i];
      for k := 0 to 31 do PasCondProbeSet[k] := PccSet[i][k];
      PasCondUnitsUnread := PccUnread[i];
      PasCondProbeUsedUnits := PccYes[i];
      Exit;
    end;
  Result := PasCondProbeUsedUnitsNow(nm, arity, question);
  at := PccCount mod PCC_MAX;
  PccKey[at] := key;
  PccInt[at] := PasCondProbeInt;
  PccStr[at] := PasCondProbeStr;
  for k := 0 to 31 do PccSet[at][k] := PasCondProbeSet[k];
  PccUnread[at] := PasCondUnitsUnread;
  PccYes[at] := Result;
  if PccCount < PCC_MAX then Inc(PccCount) else PccCount := PCC_MAX;
end;

function PasCondNameDeclaredInUses(const nm: AnsiString; arity: Integer): Boolean;
{ The original name and the original question, kept because it is what
  PasCondNameDeclared's header and its ticket both talk about. }
begin
  Result := PasCondProbeUsedUnits(nm, arity, PCQ_DECLARED);
end;


{ ===== The unit load stack, and parking an implementation section =====
  See the block comment on UnitLoadIdx in defs.inc for what this is for and why
  a snapshot rather than a re-load. These are the only readers of that state. }

function UnitLoadSlot(unitIdx: Integer): Integer;
{ Where `unitIdx` sits on the load stack, or -1 if it is not being loaded right
  now. A unit that has FINISHED loading is not on the stack, which is exactly
  the distinction the cycle test needs: "already compiled" and "still in
  progress" are the same answer from CompiledUnitKey and different answers
  here. }
var i: Integer;
begin
  UnitLoadSlot := -1;
  if unitIdx < 0 then Exit;
  for i := UnitLoadCount - 1 downto 0 do
    if UnitLoadIdx[i] = unitIdx then begin UnitLoadSlot := i; Exit; end;
end;

procedure UnitLoadPush(unitIdx: Integer);
{ Overflow DEGRADES rather than aborts: past the depth limit a unit is simply
  not tracked, so a cycle at that depth reports the old error instead of being
  deferred. A build that would otherwise succeed must not fail on a
  bookkeeping ceiling. }
begin
  if UnitLoadCount >= MAX_UNIT_LOAD_DEPTH then Exit;
  UnitLoadIdx[UnitLoadCount] := unitIdx;
  UnitLoadIfaceDone[UnitLoadCount] := False;
  Inc(UnitLoadCount);
end;

procedure UnitLoadPop(unitIdx: Integer);
{ Popping by IDENTITY, not blindly: UnitLoadPush declines past the ceiling, so
  a blind Dec would unbalance the stack for every unit above that depth and
  answer about the wrong unit afterwards -- silently, since the values are
  plausible unit indices either way. }
begin
  if (UnitLoadCount > 0) and (UnitLoadIdx[UnitLoadCount - 1] = unitIdx) then
    Dec(UnitLoadCount);
end;

procedure UnitLoadMarkIfaceDone(unitIdx: Integer);
{ Called at the `implementation` keyword: from here on, everything this unit's
  interface declares exists, so a parked implementation waiting on it can run. }
var k: Integer;
begin
  k := UnitLoadSlot(unitIdx);
  if k >= 0 then UnitLoadIfaceDone[k] := True;
end;

procedure DefImplSaveModes(slot: Integer);
{ The per-unit modes that outlive lexing. Booleans as 0/1; see the DEFIMPL_M_*
  constants for what each slot is. Everything NOT here is either restored by
  the replay's caller (TokPos, CurTok) or was consumed at lex time and cannot
  matter afterwards ({$define}, the conditional stack, NestedComments' effect
  on comment scanning -- NestedComments is carried anyway because it is one
  line in the {$mode} handler and scoping half a directive is how it leaked
  the last time). }
var b: Integer;
begin
  b := slot * DEFIMPL_MODE_STRIDE;
  DefImplMode[b + DEFIMPL_M_CASE]       := Ord(CaseSensitiveMode);
  DefImplMode[b + DEFIMPL_M_NESTED]     := Ord(NestedComments);
  DefImplMode[b + DEFIMPL_M_DELPHI]     := Ord(DelphiMode);
  DefImplMode[b + DEFIMPL_M_PACKREC]    := PackRecordsVal;
  DefImplMode[b + DEFIMPL_M_PACKENUM]   := PackEnumVal;
  DefImplMode[b + DEFIMPL_M_HMINUS]     := Ord(HMinusVal);
  DefImplMode[b + DEFIMPL_M_SCOPEDENUM] := Ord(ScopedEnumsVal);
  DefImplMode[b + DEFIMPL_M_QCHECKS]    := Ord(QChecksVal);
  DefImplMode[b + DEFIMPL_M_ASSERT]     := Ord(AssertionsVal);
  DefImplMode[b + DEFIMPL_M_RCHECKS]    := Ord(RChecksVal);
  DefImplMode[b + DEFIMPL_M_NCHECKS]    := NChecksVal;
  DefImplMode[b + DEFIMPL_M_ICHECKS]    := Ord(IChecksVal);
  DefImplMode[b + DEFIMPL_M_INTFCOM]    := Ord(InterfacesComMode);
end;

procedure DefImplRestoreModes(slot: Integer);
var b: Integer;
begin
  b := slot * DEFIMPL_MODE_STRIDE;
  CaseSensitiveMode := DefImplMode[b + DEFIMPL_M_CASE] <> 0;
  NestedComments    := DefImplMode[b + DEFIMPL_M_NESTED] <> 0;
  DelphiMode        := DefImplMode[b + DEFIMPL_M_DELPHI] <> 0;
  PackRecordsVal    := DefImplMode[b + DEFIMPL_M_PACKREC];
  PackEnumVal       := DefImplMode[b + DEFIMPL_M_PACKENUM];
  HMinusVal         := DefImplMode[b + DEFIMPL_M_HMINUS] <> 0;
  ScopedEnumsVal    := DefImplMode[b + DEFIMPL_M_SCOPEDENUM] <> 0;
  QChecksVal        := DefImplMode[b + DEFIMPL_M_QCHECKS] <> 0;
  AssertionsVal     := DefImplMode[b + DEFIMPL_M_ASSERT] <> 0;
  RChecksVal        := DefImplMode[b + DEFIMPL_M_RCHECKS] <> 0;
  NChecksVal        := DefImplMode[b + DEFIMPL_M_NCHECKS];
  IChecksVal        := DefImplMode[b + DEFIMPL_M_ICHECKS] <> 0;
  InterfacesComMode := DefImplMode[b + DEFIMPL_M_INTFCOM] <> 0;
end;

procedure SkipToUnitTerminator;
{ Walk to this unit's `end.` without parsing anything. `end` followed by `.` is
  the unit terminator and nothing else in the grammar spells that pair, which
  is the same test the implementation loop itself uses to stop.

  IT CANNOT WALK INTO ANOTHER UNIT'S TOKENS: LexAppend gives each unit ONE
  contiguous span, and a `uses` inside this unit appended its span AFTER this
  one entirely, so the first `end.` at or after here is ours. }
begin
  while CurTok.Kind <> tkEOF do
  begin
    if (CurTok.Kind = tkEnd) and (TokPos < TokCount)
       and (Tokens[TokPos].Kind = tkDot) then Exit;
    Next;
  end;
end;

function UnitIfaceUsesOf(const unm: AnsiString): AnsiString;
{ The units the interface of `unm` names, each lowercase and followed by a
  space, read from its text: a word scan that skips comments and strings and
  takes both sides of a conditional. '' for what is no Pascal unit. }
var rPath, rEmsg, s, w: AnsiString;
    rIsC, rIsH, rIsPy, inUses: Boolean;
    p, q: Integer;
begin
  Result := '';
  UnitContent := '';
  rIsC := False; rIsH := False; rIsPy := False;
  rPath := ''; rEmsg := '';
  ResolveUsesUnitSource(unm, LowerCase(unm), unm, False, False, 0, '',
                        True, False, '', '', False, 0,
                        rPath, rIsC, rIsH, rIsPy, rEmsg);
  s := UnitContent;
  UnitContent := '';
  if (Length(s) = 0) or rIsC or rIsPy then Exit;
  p := 1;
  inUses := False;
  while p <= Length(s) do
  begin
    if s[p] = '{' then
      while (p <= Length(s)) and (s[p] <> '}') do Inc(p)
    else if (s[p] = '(') and (p < Length(s)) and (s[p + 1] = '*') then
    begin
      Inc(p, 2);
      while (p < Length(s)) and not ((s[p] = '*') and (s[p + 1] = ')')) do Inc(p);
      Inc(p);
    end
    else if (s[p] = '/') and (p < Length(s)) and (s[p + 1] = '/') then
      while (p <= Length(s)) and (s[p] <> #10) do Inc(p)
    else if s[p] = '''' then
    begin
      Inc(p);
      while (p <= Length(s)) and (s[p] <> '''') do Inc(p);
    end
    else if s[p] = ';' then
    begin
      { the clause comes first in an interface }
      if inUses then Exit;
    end
    else if s[p] in ['A'..'Z', 'a'..'z', '_'] then
    begin
      q := p;
      while (q <= Length(s)) and (s[q] in ['A'..'Z', 'a'..'z', '_', '0'..'9', '.']) do Inc(q);
      w := LowerCase(Copy(s, p, q - p));
      p := q - 1;
      if inUses then
      begin
        if w <> 'in' then Result := Result + w + ' ';
      end
      else if w = 'uses' then inUses := True
      else if (w = 'implementation') or (w = 'type') or (w = 'const') or (w = 'var') or
              (w = 'procedure') or (w = 'function') then Exit;
    end;
    Inc(p);
  end;
end;

function UsesReachOpenUnit: Integer;
{ CurTok is the `uses` of an implementation section. A unit it names that is not
  loaded yet may itself need, in its INTERFACE, a unit whose interface is still
  being read: loading it now fails there. The outermost such unit, or -1. Only
  what would be loaded is followed; the direct case is ParseUsesUnitBody's.
  bug-p-a-unit-cycle-through-a-third-units-interface }
var todo, seen, w, savedContent: AnsiString;
    k, p, u, slot, best: Integer;
    anyOpen: Boolean;
begin
  Result := -1;
  anyOpen := False;
  for k := 0 to UnitLoadCount - 1 do
    if not UnitLoadIfaceDone[k] then anyOpen := True;
  if not anyOpen then Exit;
  todo := '';
  k := TokPos;
  while (k < TokCount) and (Tokens[k].Kind <> tkSemicolon) do
  begin
    if Tokens[k].Kind = tkIdent then
    begin
      w := LowerCase(GetTokenStrFromRaw(Tokens[k].SOffset, Tokens[k].SLen));
      { a dotted name is one unit }
      while (k + 2 < TokCount) and (Tokens[k + 1].Kind = tkDot) and (Tokens[k + 2].Kind = tkIdent) do
      begin
        Inc(k, 2);
        w := w + '.' + LowerCase(GetTokenStrFromRaw(Tokens[k].SOffset, Tokens[k].SLen));
      end;
      if (w <> 'in') and (FindCompiledUnit(w) < 0) then todo := todo + w + ' ';
    end;
    Inc(k);
  end;
  savedContent := UnitContent;
  seen := ' ' + todo;
  best := MAX_UNIT_LOAD_DEPTH;
  while todo <> '' do
  begin
    p := Pos(' ', todo);
    w := Copy(todo, 1, p - 1);
    Delete(todo, 1, p);
    w := UnitIfaceUsesOf(w);
    while w <> '' do
    begin
      p := Pos(' ', w);
      u := FindCompiledUnit(Copy(w, 1, p - 1));
      if u >= 0 then
      begin
        slot := UnitLoadSlot(u);
        if (slot >= 0) and (not UnitLoadIfaceDone[slot]) and (slot < best) then best := slot;
      end
      else if Pos(' ' + Copy(w, 1, p), seen) = 0 then
      begin
        seen := seen + Copy(w, 1, p);
        todo := todo + Copy(w, 1, p);
      end;
      Delete(w, 1, p);
    end;
  end;
  UnitContent := savedContent;
  if best < MAX_UNIT_LOAD_DEPTH then Result := UnitLoadIdx[best];
end;

procedure AddUnitInitProc(procIdx: Integer);
{ A parked unit's goes where the unit stood in the order, before the units that
  came after it: they may use it. }
var k, at: Integer;
begin
  if InitProcCount >= MAX_UNITS then Error('too many units with an initialization (MAX_UNITS)');
  at := InitProcCount;
  if (DefImplReplaying > 0) and (DefImplUnitIdx[DefImplReplaying - 1] = CurrentUnitIdx) and
     (DefImplInitAt[DefImplReplaying - 1] >= 0) then
  begin
    at := DefImplInitAt[DefImplReplaying - 1];
    for k := 0 to DefImplCount - 1 do
      if DefImplInitAt[k] >= at then Inc(DefImplInitAt[k]);
  end;
  for k := InitProcCount downto at + 1 do InitProcs[k] := InitProcs[k - 1];
  InitProcs[at] := procIdx;
  Inc(InitProcCount);
end;

procedure AddUnitFiniProc(procIdx: Integer);
var k, at: Integer;
begin
  if FiniProcCount >= MAX_UNITS then Error('too many units with a finalization (MAX_UNITS)');
  at := FiniProcCount;
  if (DefImplReplaying > 0) and (DefImplUnitIdx[DefImplReplaying - 1] = CurrentUnitIdx) and
     (DefImplFiniAt[DefImplReplaying - 1] >= 0) then
  begin
    at := DefImplFiniAt[DefImplReplaying - 1];
    for k := 0 to DefImplCount - 1 do
      if DefImplFiniAt[k] >= at then Inc(DefImplFiniAt[k]);
  end;
  for k := FiniProcCount downto at + 1 do FiniProcs[k] := FiniProcs[k - 1];
  FiniProcs[at] := procIdx;
  Inc(FiniProcCount);
end;

function DefImplPark(const uname: AnsiString; waitOn, pendPtrMark, rewindTok: Integer): Boolean;
{ Park the implementation section that starts at CurTok, to be replayed when
  `waitOn`'s interface completes. False means the table is full and the caller
  must carry on as before -- a ceiling degrades to today's diagnostic, it never
  fails a build that would otherwise work. }
var slot: Integer;
begin
  DefImplPark := False;
  if DefImplCount >= MAX_DEFERRED_IMPLS then Exit;
  slot := DefImplCount;
  DefImplUnitIdx[slot] := CurrentUnitIdx;
  DefImplWaitOn[slot]  := waitOn;
  { The pass-2 idiom, so a replay restores exactly what a body replay does:
    a token index re-entered with `TokPos := that; Next`. The caller supplies
    it -- see the rewind note at sectionStartTok for why it is the head of the
    section and not this token. }
  DefImplTokPos[slot]  := rewindTok;
  DefImplPendPtr[slot] := pendPtrMark;
  DefImplName[slot]    := uname;
  DefImplSrcBase[slot] := CurSrcBaseName;
  DefImplUnitDir[slot] := CurUnitDir;
  DefImplDone[slot]    := False;
  DefImplInitAt[slot]  := InitProcCount;
  DefImplFiniAt[slot]  := FiniProcCount;
  DefImplSaveModes(slot);
  Inc(DefImplCount);
  DefImplPark := True;
end;

{ MicroPython's MICRO-LIBRARY spelling: `import ustruct`, `utime`, `uos` ...
  are that port's names for the standard modules, still written by most
  published device drivers (bme280's `from ustruct import unpack`, ads1x15's
  `import utime as time`). MicroPython itself now treats them as aliases of
  the plain names, so do we. A FIXED table -- the list in MicroPython's own
  docs -- rather than "strip a leading u", so a real module whose name happens
  to start with u (`uuid`, `urllib`) is never touched. '' = not an alias. }
function MicroPythonUAlias(const lo: AnsiString): AnsiString;
begin
  Result := '';
  if (Length(lo) < 3) or (lo[1] <> 'u') then Exit;
  if (lo = 'uarray') or (lo = 'ubinascii') or (lo = 'ucollections') or
     (lo = 'uerrno') or (lo = 'uhashlib') or (lo = 'uheapq') or (lo = 'uio') or
     (lo = 'ujson') or (lo = 'uos') or (lo = 'urandom') or (lo = 'ure') or
     (lo = 'uselect') or (lo = 'usocket') or (lo = 'ussl') or
     (lo = 'ustruct') or (lo = 'usys') or (lo = 'uzlib') or
     (lo = 'uasyncio') or (lo = 'uplatform') then
    Result := Copy(lo, 2, Length(lo) - 1);
end;

procedure ParseUsesUnitBody(const name: AnsiString;
  diagLine: Integer; const diagSpell: AnsiString);
{ DIAGNOSTIC ORIGIN, supplied by a caller whose CurTok has already moved past
  the thing the user wrote. Zero means "there is none" and every message falls
  back to CurTok, which is right for a Pascal `uses` -- CurTok is still ON the
  unit name when the loader fails, so that path reported the correct line all
  along and is deliberately left alone.

  The C caller is the one that needs this. CParsePascalUnitMarker consumes the
  marker identifier, both string tokens and the semicolon BEFORE it calls, so
  by the time a miss is raised CurTok is the first token of the NEXT line and
  the error named a real, innocent line of the user's source. diagSpell is the
  author's own spelling (`nosuch.pas`), which the loader has by then rewritten
  into an absolute path with the extension stripped -- correct as input to the
  loader, wrong as output to a human.
  bug-c-a-missing-pascal-unit-diagnostic-points-at-the-wrong-line-and-leaks-an-internal-marker }
var
  uReal: AnsiString; uI, shimCUC: Integer;
  lo, cName, path: AnsiString;
  startPos, savedTokPos, strIdx, i, savedCurrentUnitIdx, savedCUC: Integer;
  aliasEdgeIdx: Integer;
  savedCurTokKind: TTokenKind;
  savedCurTokSVal: AnsiString;
  savedCurTokIVal: Int64;
  savedCurTokLine: Integer;
  savedSrcBase, savedUnitDir, savedCurrentCLibrary: AnsiString;
  savedUnitPyRel: AnsiString;
  savedUnitContent: AnsiString;
  cdir, bdir, rtldir, lcldir, asmdir, probeContent, probePath, probeFile: AnsiString;
  basePath, ext, emsg: AnsiString;
  lastSlash, lastDot: Integer;
  isCompiled, isCUnit, isCHeader, isPath, savedCaseMode, softMissOK: Boolean;
  { A C candidate found in a -I/-Fu search root, HELD BACK until the Pascal
    chain has had its turn. See the deferral note at the search-root loop. }
  deferredCPath, deferredCContent: AnsiString;
  deferredCIsHeader: Boolean;
  guardIdx: Integer;   { CompiledUnitKey — see the note at its assignment }
  gPath: AnsiString;   { …the normalised path a path-form reference keys on }
  realIdx: Integer;    { alias-resolved unit for the already-compiled edge }
  { True when the compiler INJECTED this `uses`, not the source. Captured at
    the ambience site below, because UsesInjected is cleared there and the
    file search that needs the answer runs several hundred lines later. }
  isAmbientLoad: Boolean;
  { The RESOLVED FILE key, and the already-compiled entry holding it — what
    makes one file one unit however it was spelled. }
  pyFileIdx, pyDupIdx: Integer;
  { leading-dot count of this relative import; see PyRelativeDir }
  pyRelLevel: Integer;
  compIdx: Integer;    { which CompiledUnit row answered guardIdx, or -1 }
  { Which language THIS import named, claimed from PyImportLang on entry: ''
    for anything that is not a NilPy import statement, 'py' for a bare one,
    'pas'/'c' for the explicit quoted spelling. See PyImportLang in defs.inc. }
  pyImportLang: AnsiString;
  pasLookupOK, pyLookupOK: Boolean;   { which chains this import may use }
  { The Pascal source a BARE NilPy import was refused, kept for the diagnostic:
    the name resolves, just not to a Python module, and saying so is the whole
    point of the rule. Empty when nothing was refused. }
  pasRefusedPath: AnsiString;
  isPyUnit, savedPyExprMode: Boolean;
  savedParsingThreadVar: Boolean;   { see the save below }
  { The dotted module path this import was written with, claimed from the global
    on entry so a nested unit parse cannot see a stale one. Empty unless it
    re-mangles to exactly the unit name that arrived. }
  pyDotted: AnsiString;
  pyDottedIsPath: Boolean;   { it has >1 segment, so it names a file under a root }
  pyRootIdx: Integer;   { NilPy .py/.npy search over the library roots — see below }
  savedNestedComments, savedDelphiMode, savedUnitImplCU: Boolean;
  unitAlias: AnsiString;   { pxxlib.cfg `unitalias` answer for a dotted name }
  manBody: AnsiString;     { scratch for the "manifest present but not consulted" note }
  manDotted: Boolean;      { the unresolved name has a dot, so a unitalias row could have answered it }
  manDi: Integer;
  unitNeedsText: Boolean;
  unitDirNeed, unitDirOwn, dirBit: Integer;
  unitNeedsRootMeth: Boolean;   { this unit calls .Equals/.GetHashCode/.ToString }
  unitNeedsSysStrLen: Boolean;  { …or System's StrLen (builtin) }
  unitNeedsMath: Boolean;       { …and sqrt/ln/exp/sin/cos/arctan/pi }
  unitNeedsFloatRec: Boolean;   { …and TDoubleRec/TSingleRec/TFloatSpecial }
  unitNeedsWide: Boolean;       { …and Utf8ToUnicode/UnicodeToUtf8 (builtinwide) }
  unitNeedsCritSect, unitNeedsSysNames: Boolean;
  unitNeedsThreads: Boolean;    { …and BeginThread/TThreadID/… }
  unitIsBuiltin: Boolean;       { resolved from compiler/builtin/ -- no guessed pulls }
  unitTnm: AnsiString;
  savedPasDefineCount, savedPasDefineCharLen, pdi: Integer;
  savedPackRecords, savedPackEnum, savedNChecks, savedMaxStackFrame: Integer;
  savedHMinus, savedScopedEnums, savedQChecks, savedAssertions: Boolean;
  savedRChecks, savedIChecks, savedInterfacesCom: Boolean;
  savedPasDefineActive: array[0..MAX_PAS_DEFINES-1] of Boolean;
  savedPasDefineHasValue: array[0..MAX_PAS_DEFINES-1] of Boolean;
  savedPasDefineValue: array[0..MAX_PAS_DEFINES-1] of Int64;
begin
  isPath := False;
  isPyUnit := False;
  for i := 1 to Length(name) do
    if name[i] = '/' then isPath := True;
  if isPath then
    lo := LowerCase(GetFileBaseName(name))
  else
    lo := LowerCase(name);
  if isPath then
    cName := GetFileBaseName(name)
  else
    cName := name;
  { Delphi dotted unit-scope names: `uses System.Classes` is `classes` when the
    importing unit's pxxlib.cfg says so. Applied HERE, before anything records
    an identity, so `System.Classes` and `Classes` dedupe as ONE compiled unit
    rather than two — which they are. A dotted name with no alias falls straight
    through to the existing chain and still fails with its own spelling in the
    message, so nothing about a plain misspelling changes.
    feature-p-resolve-delphi-dotted-unit-scope-names }
  if not isPath then
  begin
    unitAlias := PxxUnitAliasFor(CurUnitDir, lo);
    if Length(unitAlias) > 0 then
    begin
      lo := LowerCase(unitAlias);
      cName := unitAlias;
    end;
  end;
  { sysutils/baseunix/unix: FPC RTL units that PXX programs historically `uses`
    purely to satisfy FPC source while relying on builtins. Load a real
    lib/rtl/<name> source if one exists (the canonical home for the conversion
    helpers); otherwise the miss is a graceful no-op (today's behavior), not an
    error — see the not-found handler below. }
  softMissOK := (lo = 'sysutils') or (lo = 'baseunix') or (lo = 'unix');

  { Claim the dotted spelling of THIS import and clear the global immediately —
    the nested parse of whatever we resolve to must not inherit it. Kept only
    when it re-mangles to the unit name we were called with, which is what makes
    a value left behind by a consumed-and-ignored module path inert. }
  pyDotted := PyDottedImport;
  PyDottedImport := '';
  if PyDottedMangled(pyDotted) <> lo then pyDotted := '';
  { Same claim-and-clear for the relative LEVEL, and for the same reason: the
    nested parse of whatever this resolves to must not inherit it. }
  pyRelLevel := PyRelativeLevel;
  PyRelativeLevel := 0;
  { Same claim-and-clear for the LANGUAGE this import named, and for the same
    reason: what we resolve to is parsed with a clean slate, so a Pascal unit
    pulled in behind a NilPy import does not inherit Python's resolution rules. }
  pyImportLang := PyImportLang;
  PyImportLang := '';
  { WHICH CHAINS THIS IMPORT MAY USE. An explicit extension pins the language,
    so the other language's probes are closed rather than merely outranked — a
    `import 'classes.pas'` that fell through to a same-named .py would be a
    wrong answer, not a miss. Both default to open, so every non-NilPy `uses`
    and every bare import behaves exactly as before. }
  { A BARE NilPy import means PYTHON — .py/.npy, a mimic_ shim, or a C header
    the frontend has always reached — so the Pascal chain is closed to it,
    EXCEPT for the lib/rtl units that ARE the Python module of that name.
    `from classes import Foo` used to bind lib/rtl/classes.pas and fail with
    "no overload of Delete matches these arguments", naming a symbol inside a
    unit the program never mentioned, with no path back to the import.
    decide-nilpy-imports-that-collide-with-a-pascal-rtl-unit, user 2026-08-19.

    AND `--no-shims` LIFTS THIS SUBSTITUTION TOO, WHICH IS THE GENERAL FORM OF
    THE FLAG. There are TWO ours-first substitutions on a bare NilPy import, not
    one: a `mimic_<name>` shim, and a curated lib/rtl unit that IS the Python
    module of that name (PyRtlUnitServesPython, 17 entries). The flag bypassed
    only the first, so it meant "no shim" for the names a shim serves and "no
    shim, except that we substitute for this one by a different mechanism" for
    the seventeen on the list -- a distinction no caller can see from the flag's
    own wording, and one the flag's own refusal text does not make. It now means
    what it says: resolve this name as if we shipped nothing of our own for it.

    THE ASYMMETRY THAT MAKES IT LOAD-BEARING RATHER THAN TIDY, AND ITS CAUSE IS
    THE SAME GATE. `import 'zlib.h' as zlib` resolves and `import 'sqlite3.h'
    as sqlite3` answers `uses: unit source not found: sqlite3` -- with both
    headers sitting in /usr/include, 96829 and 645281 bytes, measured
    2026-09-11. The include root is NOT the discriminator and reading it as one
    is the wrong mechanism: the shim is. PyTryHostHeader's call site is gated on
    `NoShims or (not PyMimicShimExists(...))`, and an explicit extension pins the
    LANGUAGE without lifting that gate -- so for a name a shim shadows, the
    extension spelling closes the shim route (pyLookupOK is false for lang 'c')
    and the shim gate closes the header route, and the import reaches neither.
    lib/rtl/mimic_zlib.pas does not exist and lib/rtl/mimic_sqlite3.pas does,
    which is the whole of it: the same spelling works for one and not the other.
    So for a shimmed name there are exactly two doors to the host header -- an
    ABSOLUTE path (`import '/usr/include/sqlite3.h'`, verified) and this flag --
    and before this change the flag opened it for the shim half only. }
  pasLookupOK := (pyImportLang <> 'c') and
                 ((pyImportLang <> 'py') or
                  (PyRtlUnitServesPython(lo) and (not NoShims)));
  pyLookupOK := (pyImportLang <> 'pas') and (pyImportLang <> 'c');
  pyDottedIsPath := False;
  for i := 1 to Length(pyDotted) do
    if pyDotted[i] = '.' then pyDottedIsPath := True;

  { Check if already compiled }
  strIdx := InternStr(lo);
  { ...but a path-form C/H reference gets its OWN key space for that check.

    `lo` for `uses './hello_ext.c'` is the file's BASE NAME with the extension
    stripped — the very same key a bare `uses hello_ext` resolves to. So a unit
    named hello_ext that pulls in its own C companion `./hello_ext.c` hit the
    already-compiled guard against ITSELF (a unit registers its name before its
    uses clause is parsed), the C file was never loaded, and every function it
    defined survived only as an unresolved extern: a clean COMPILE and a
    `symbol lookup error` at run time, with no diagnostic anywhere
    (bug-c-uses-path-basename-collides-with-enclosing-unit-name).

    Nothing about the path syntax suggests it shares a namespace with unit
    names, and a C source is never importable by bare name the way a `.pas`
    unit is — so the two spaces have no reason to share keys. Keyed on the path
    TEXT, which also makes a genuine repeat of the same `uses './x.c'` still
    dedupe. `strIdx` itself is untouched: it still tags the symbols this load
    registers (CurrentUnitIdx below), so qualified access by base name is
    unchanged. }
  guardIdx := strIdx;
  aliasEdgeIdx := -1;
  if isPath then
  begin
    { The path a probe will actually open, derived the way the path branch below
      derives it — CurUnitDir-relative unless absolute, then NormalizePath — so
      `./r1/math.pas` and `r1/math.pas` are ONE identity rather than two, which
      the raw-text `@cpath:` key could not say. Extension-less spellings resolve
      to the same prefix and therefore still share a key; that is right, since
      the .pas/.pp probe order makes them the same file. }
    if name[1] = '/' then
      gPath := name
    else
      ConcatThree(CurUnitDir, name, '', gPath);
    NormalizePath(gPath);
    guardIdx := InternStr('@path:' + LowerCase(gPath));
  end;
  { Record the edge for EVERY `uses X` clause, even one that hits the
    already-compiled guard below — a warn/count pass over
    bug-pascal-uses-is-transitive wants every clause, not just first-loads,
    since visibility is per-importer, not per-load. }
  { An injected `math` has no edge: AmbientMathYields tells it from a written
    `uses math` by that. }
  if (not PyLexClosureMode) and not (UsesInjected and (name = 'math')) then
    RecordUsesEdge(CurrentUnitIdx, strIdx, InInterface);
  { ...and the RESOLVED edge, when the spelling is an alias for something else.
    The edge above points at the SPELLING (`codecs`, `xml.dom`), but visibility
    is per REAL unit and a shim's symbols live in `mimic_codecs`. Recording both
    here, at the one site every `uses` passes through, is what makes visibility
    correct by construction instead of by patches on the paths that happened to
    be reported: this used to be fixed at the already-compiled early exit alone,
    which is the arm the SECOND importer of a shim takes.

    A no-op on a first load — the shim branch below registers the alias and
    re-enters, so there is nothing to resolve yet and the recursion records the
    real edge on its own way in. It only fires once an alias for this spelling
    exists, which is exactly when the symbols live under another name.
    bug-a-a-shim-classes-are-invisible-when-two-modules-import-the-same-shim
    meta-a-lookups-that-ask-about-the-spelling-not-the-resolved-unit }
  aliasEdgeIdx := FindUnitOrAlias(Strs[strIdx].Text);
  if (aliasEdgeIdx >= 0) and (aliasEdgeIdx <> strIdx) and (not PyLexClosureMode) then
    RecordUsesEdge(CurrentUnitIdx, aliasEdgeIdx, InInterface);
  isAmbientLoad := UsesInjected or UnitIsAmbient(CurrentUnitIdx);
  if UsesInjected then
  begin
    MarkUnitAmbient(strIdx);
    { one level only for the FLAG: what this unit pulls in is an ordinary edge
      as far as the source is concerned. The wrapper restores it when the whole
      load returns. }
    UsesInjected := False;
  end
  else if UnitIsAmbient(CurrentUnitIdx) then
    { ...but ambience itself IS transitive, because the compiler's runtime is
      one namespace it injected and the user never asked for any of it. pylib
      `uses promocore`, and codegen emits calls to PXXPromoFromInt directly —
      no source in a NilPy program could have declared that dependency, which
      is exactly the argument that made pylib ambient in the first place. It
      only worked before because an interface-section `uses` re-exported
      everything; with that leak closed, the runtime graph has to say so
      itself. Roots stay compiler-injected, so no user unit can acquire
      ambience through this (bug-pascal-uses-non-transitivity-only-covers-routines-and-types). }
    MarkUnitAmbient(strIdx);
  isCompiled := False;
  compIdx := -1;
  for i := 0 to CompiledUnitCount - 1 do
  begin
    if CompiledUnitKey[i] = guardIdx then
    begin
      isCompiled := True;
      compIdx := i;
    end;
  end;
  { AND AN ALREADY-COMPILED *PASCAL* UNIT DOES NOT ANSWER A NILPY IMPORT WHOSE
    PASCAL DOOR IS CLOSED. Everything below decides which door a name takes;
    this exit runs BEFORE all of it, so for a unit the RTL happens to have
    pulled in already there is no door at all and no reordering can reach one.
    That is why `import platform` beside the program's own `platform.py` bound
    lib/rtl/platform.pas -- the PAL facade, named in the `uses` of 25 RTL units,
    baseunix and classes among them, so it is compiled in essentially every
    program before the program's own import is parsed.
    SEVENTEEN of the nineteen colliding names were already correct, because
    nothing pulls them in; the collision list is a count of NAMES and not of the
    symptom. `pasLookupOK` is the same predicate the chain below uses to refuse
    a Pascal file for this import, applied one step earlier so that refusing
    still leaves the Python probes something to do -- refusing AFTER them
    (`pasRefusedPath`) cannot, because they were all skipped on a non-empty
    UnitContent.
    Keyed on the compiled unit's own FILE, so a `.py` module already compiled
    under this name still short-circuits exactly as before; only Pascal source
    steps aside.
    bug-n-a-same-named-rtl-unit-shadows-both-a-relative-import-and-a-mimic-shim }
  if isCompiled and isNilPy and pyLookupOK and (not pasLookupOK) and
     (not isPath) and (compIdx >= 0) and (CompiledUnitFile[compIdx] >= 0) and
     PathIsPascalSource(KeyStrs[CompiledUnitFile[compIdx]]) then
    isCompiled := False;
  { ...and the other way round: `import http` was Python's (mimic_http) and has
    left its name here, with no file. The `uses http` of a Pascal unit of ours,
    behind `import urllib.request`, means http.pas beside it. }
  if isCompiled and isNilPy and (pyImportLang <> 'py') and pasLookupOK and (not isPath) and (compIdx >= 0) and (CurUnitDir <> '') then
    if (CompiledUnitFile[compIdx] < 0) and (aliasEdgeIdx >= 0) and (aliasEdgeIdx <> strIdx) then
    begin
      LoadFile(CurUnitDir + LowerCase(Strs[strIdx].Text) + '.pas', emsg);
      if emsg <> '' then isCompiled := False;
    end;
  { `import _manylinux` in packaging/_manylinux.py is absolute: the file beside
    it, itself here, is `._manylinux` and no answer }
  if isCompiled and NilPyUserCode and pyLookupOK and (pyRelLevel = 0) and (Pos('.', pyDotted) = 0) and
     (not isPath) and (compIdx >= 0) and (CompiledUnitFile[compIdx] >= 0) and
     (CurUnitDir <> SourceFileDir) and (CurUnitDir <> '') and
     (GetFilePath(KeyStrs[CompiledUnitFile[compIdx]]) = CurUnitDir) and
     (PySourceExists(CurUnitDir + '__init__.py') or PySourceExists(CurUnitDir + '__init__.npy')) then
  begin
    isCompiled := False;
    { ...unless the package's directory is a root of its own }
    for i := 0 to PasUnitDirCount - 1 do
      if PasUnitDirs[i] = CurUnitDir then isCompiled := True;
  end;
  { A shim whose alias went with a `try: from itertools import izip` that missed
    (UnitAliasRollback): the unit is here, its name is not }
  if isCompiled and isNilPy and pyLookupOK and (not isPath) and (not PyLexClosureMode) and (compIdx >= 0) then
    if (CompiledUnitFile[compIdx] < 0) and (UnitAliasCount < MAX_UNIT_ALIASES) then
    begin
      emsg := LowerCase(Strs[strIdx].Text);
      if UnitAliasRow(emsg) < 0 then
      begin
        aliasEdgeIdx := FindCompiledUnit(PyShimUnitName(emsg));
        if aliasEdgeIdx >= 0 then
        begin
          UnitAliasName[UnitAliasCount] := InternStr(emsg);
          UnitAliasReal[UnitAliasCount] := aliasEdgeIdx;
          Inc(UnitAliasCount);
          RecordUsesEdge(CurrentUnitIdx, aliasEdgeIdx, InInterface);
        end;
      end;
    end;
  if isCompiled then
  begin
    { The edge recorded above points at the SPELLING (`codecs`), but visibility
      is per REAL unit and a shim's symbols live in `mimic_codecs`. On the FIRST
      import that does not matter — the shim branch below re-enters through
      `ParseUsesUnit('mimic_' + lo)`, which records the real edge on the way in.
      A SECOND importer never gets there: `guardIdx` is the spelling, so it is
      already marked compiled and exits here, leaving that module with an edge
      to a name nothing is declared under.

      The symptom was silent and shape-dependent. `codecs.lookup(...)` kept
      working, because a qualified PROC names its unit and never consults the
      visibility-filtered scan; only the flat class lookup did, so
      `codecs.CodecInfo(...)` in the second module reported `undefined variable
      (CodecInfo)` while the line above it resolved fine. Whichever module
      imported the shim first was the one that worked, which is what says the
      missing thing is the EDGE and not the alias.

      Same defect, same fix, as the duplicate-.py arm below (search
      `pyDupIdx`), whose comment records it the first time round: an alias
      answers a QUALIFIER, it does not make a module's symbols VISIBLE.
      bug-a-a-shim-classes-are-invisible-when-two-modules-import-the-same-shim }
    { The alias-resolved edge this arm used to record is now recorded for EVERY
      `uses` at the single RecordUsesEdge site above, so the special case here
      is redundant. Verified by removing it: the shim-visibility test that this
      arm was written for stays green, as do the three later import tests.
      Kept as a comment rather than deleted silently, because "the second
      importer of a shim sees nothing" is a symptom worth being able to find
      from here. }

    { ===== The cycle test, and it is the ONLY thing this arm now decides =====
      "Already marked" and "still being loaded" are different facts and this
      guard can only see the first. If the unit we are being asked for is still
      ON THE LOAD STACK with an incomplete interface, and we are asking from
      inside an IMPLEMENTATION section, then this is the legal Pascal cycle --
      `unit A` interface uses `B`, `unit B` implementation uses `A` -- and A's
      declarations do not exist yet because A's interface has been read only as
      far as its own `uses B`. Say so, and let the implementation section park
      itself; the alternative is what happened before, which is a correct
      "already in hand" followed by `undefined variable` on everything A
      declares.

      INTERFACE-side cycles are deliberately NOT reported here: a cycle closed
      through two interfaces is illegal in FPC too and there is no order that
      satisfies it, so leaving it to fail as it does today is the honest
      answer rather than a deferral that can never be drained.
      bug-p-a-unit-cycle-closed-through-an-implementation-uses-cannot-see-the-other-interface }
    if InUnitImpl and (CurrentUnitIdx >= 0) and (CurrentUnitIdx <> strIdx) then
    begin
      i := UnitLoadSlot(strIdx);
      if (i >= 0) and (not UnitLoadIfaceDone[i]) then
      begin
        { ONE CLAUSE CAN NAME SEVERAL OPEN UNITS, and the one to wait for is the
          OUTERMOST -- the lowest slot, not the last entry read. Stack order is
          completion order reversed: an inner unit's whole ParseUnit, its
          `implementation` keyword included, finishes before the outer unit's
          interface resumes, so the lowest slot is the interface that completes
          LAST and therefore the only one that makes every name in this clause
          available.

          THIS IS A COST RULE, NOT A CORRECTNESS ONE, and the measurement said
          so against the comment that used to stand here. Waiting on the
          innermost is not wrong: the replay re-walks the clause from the head
          of the section, the outer unit is still open, and the section simply
          PARKS AGAIN -- on a candidate set that has shrunk by exactly the unit
          just drained on, so it converges in at most one hop per level. The
          three-unit fixture passes either way, which is how the claim got
          checked. What the wrong choice costs is a table SLOT per hop, and
          with 158 units of FPC's compiler in cycles that is the difference
          between one park per unit and a table that fills and silently
          degrades to the old diagnostic. }
        if (CycleWaitUnit < 0) or (i < UnitLoadSlot(CycleWaitUnit)) then
          CycleWaitUnit := strIdx;
      end;
    end;
    Exit;
  end;

  { Mark as compiled. Remembered so a SOFT miss (the fallback-import probe
    below) can take the mark back off: nothing was loaded, so a later import of
    the same name must search again rather than be skipped as done. }
  savedCUC := CompiledUnitCount;
  if CompiledUnitCount >= MAX_UNITS then Error('too many units (MAX_UNITS)');
  begin
    CompiledUnits[CompiledUnitCount] := strIdx;   { the NAME — what everyone else means }
    CompiledUnitKey[CompiledUnitCount] := guardIdx; { …the identity it dedupes on }
    CompiledUnitFile[CompiledUnitCount] := -1;  { filled in once resolved }
    Inc(CompiledUnitCount);
  end;

  savedCurrentCLibrary := CurrentCLibrary;
  CurrentCLibrary := '';
  { MicroPython's u-prefixed name for a standard module: import the plain
    module and alias the qualifier, so `import utime as time` and `from
    ustruct import unpack` bind to the one implementation, whatever `struct`
    reaches -- a real unit or its mimic_ -- and never a mimic_ustruct.
    BEFORE the source lookup, not after it: the lookup's host-header probe
    answers `utime` with /usr/include/utime.h (a POSIX utime(2) wrapper), and
    a Python program writing `import utime` means MicroPython's module. }
  if isNilPy and pyLookupOK and (not isPath) and (not softMissOK) and
     (MicroPythonUAlias(lo) <> '') then
  begin
    CurrentCLibrary := savedCurrentCLibrary;
    { the plain name is resolved as the SAME kind of import -- the language
      this one named was claimed and cleared above }
    PyImportLang := pyImportLang;
{$ifndef PXX_NO_NILPY}
    { The import-closure pre-pass only LEXES what an import reaches and must
      leave no trace (see IMPORT-CLOSURE LEXING below): lex the plain module,
      release the slot, record nothing. Treating it as the real import marked
      `utime` done, and the real import then skipped it. }
    if PyLexClosureMode then
    begin
      ParseUsesUnit(MicroPythonUAlias(lo));
      CompiledUnitCount := savedCUC;
      Exit;
    end;
{$endif}
    { OUR miss, not a leaked one: see the shim arm below }
    shimCUC := CompiledUnitCount;
    SoftUnitMissed := False;
    ParseUsesUnit(MicroPythonUAlias(lo));
    if SoftUnitMissed and (CompiledUnitCount > shimCUC) then
      SoftUnitMissed := False;
    if SoftUnitMissed then
      CompiledUnitCount := savedCUC
    else
    begin
      { Alias to where the plain name LANDED (`time` -> mimic_time), not to
        the plain name: `import utime as time` makes `time` an alias of
        `utime`, and utime -> time would then point back at itself. }
      uReal := MicroPythonUAlias(lo);
      for uI := UnitAliasCount - 1 downto 0 do
        if Strs[UnitAliasName[uI]].Text = uReal then
        begin
          uReal := Strs[UnitAliasReal[uI]].Text;
          Break;
        end;
      if UnitAliasCount < MAX_UNIT_ALIASES then
      begin
        UnitAliasName[UnitAliasCount] := InternStr(lo);
        UnitAliasReal[UnitAliasCount] := InternStr(uReal);
        Inc(UnitAliasCount);
      end
      else
        Error('too many unit aliases (raise MAX_UNIT_ALIASES)');
      ConcatThree('note: ', lo, ' -> ' + MicroPythonUAlias(lo) + ' (MicroPython name)', emsg);
      WriteLn(emsg);
    end;
    Exit;
  end;
  ResolveUsesUnitSource(name, lo, cName, isPath, isAmbientLoad, diagLine, diagSpell,
                        pasLookupOK, pyLookupOK, pyImportLang, pyDotted,
                        pyDottedIsPath, pyRelLevel, path, isCUnit, isCHeader,
                        isPyUnit, emsg);
  { WHERE the file is, not which search arm found it: `pyeval` names
    `promocore` in its own `uses`, and a nested uses resolves against the using
    unit's directory first -- which for a builtin IS compiler/builtin/, reached
    through the base-dir arm rather than the builtin-tier one. Both spell the
    directory from the same ResolveToolchainDirs answer. }
  if BuiltinDirCache = '' then
  begin
    ResolveToolchainDirs(cdir, bdir, rtldir, lcldir, asmdir);
    BuiltinDirCache := bdir;
  end;
  unitIsBuiltin := (Length(path) > 0) and (GetFilePath(path) = BuiltinDirCache);
  { PXXDBG a.units -- every unit this program resolves, and whether it is a
    builtin. test/nilpy_no_guessed_unit_in_a_plain_program.sh reads it: a
    plain NilPy program must not list `math` or `palthreadobj`. }
  if PxxDbgEnabled('a.units') and (Length(path) > 0) then
    WriteLn('PXXDBG a.units ', lo, ' builtin=', Ord(unitIsBuiltin), ' ', path);
{$ifndef PXX_NO_NILPY}
  { IMPORT-CLOSURE LEXING. PyLexImportClosure walks the import statements of
    the main program and of every module it reaches, through THIS resolver,
    so a module is looked up exactly as its real import will look it up --
    and asks for one thing: that a `.py` module be LEXED onto the token
    stream now. Parsed nothing, registered nowhere: the unit slot claimed
    above is released, no edge was recorded, and the real import claims the
    slot again later and finds the tokens already there (PyLexedRangeStart
    in the .py arm below). Why: the token-only pre-pass scanners
    (PyParamTypeFromSites) see only what has been lexed, and modules were
    lexed in import order, so which callers a def could see depended on who
    imported whom first -- math3d.py saw sim.py's call sites and never
    rig.py's. A module that does not resolve is not an error HERE: the real
    import reports it, or its guarded arm absorbs it (SoftUnitResolve is on).
    feature-n-lex-the-import-closure-before-parsing-so-call-site-typing-sees-every-caller }
  if PyLexClosureMode then
  begin
    CompiledUnitCount := savedCUC;
    CurrentCLibrary := savedCurrentCLibrary;
    if isPyUnit and (Length(UnitContent) > 0) then
      PyLexModuleForClosure(UnitContent, path)
    { ours, under its mimic_ name; PyLexModuleForClosure takes the ones that
      define enumerations }
    else if isNilPy and pyLookupOK and (not isPath) and (not softMissOK) and (not NoShims) and
            ((Length(UnitContent) = 0) or isCHeader) and (Copy(lo, 1, 6) <> 'mimic_') then
      ParseUsesUnit('mimic_' + lo);
    Exit;
  end;
{$endif}
  { NilPy SHIM MAPPING. A Python module we implement ourselves lives under OUR
    name — `mimic_<module>` — so no file in the tree carries an upstream package
    name and the tree says what each shim is. The mapping is consulted only
    after every ordinary lookup has failed, so a real unit of that name (lib/rtl
    /re.pas, a sibling .py) always wins and Pascal `uses` is untouched. A dotted
    package arrives here already mangled by the frontend, which is what makes
    `from reportlab.pdfgen import canvas` reach `mimic_reportlab_pdfgen` with no
    package-directory machinery. Reported, so a build says which shims it used.
    feature-nilpy-dotted-package-imports. }
  if (Length(UnitContent) = 0) and isNilPy and pyLookupOK and (not isPath) and
     (not softMissOK) and (Copy(lo, 1, 6) <> 'mimic_') then
  begin
    { Reached only when NOTHING ELSE answered — the host-header probe above now
      runs under --no-shims too, so a name a shim shadows is resolved the way it
      would be if the shim were absent. This refusal is therefore what the flag
      has always meant: no shim, and nothing else of that name either. }
    if NoShims then
    begin
      ConcatThree('import: no unit named ', lo,
                  ' (--no-shims refuses the mimic_ substitution, and nothing'
                  + ' else of that name resolved)', emsg);
      Error(emsg);
    end;
    CurrentCLibrary := savedCurrentCLibrary;
    { Record the substitution as a unit ALIAS as well, so a QUALIFIER still
      resolves: `import pkga.sub as ps` registered ps -> pkga_sub, and the
      symbols live in mimic_pkga_sub. FindCompiledUnitOrAlias chases the chain. }
    if UnitAliasCount < MAX_UNIT_ALIASES then
    begin
      UnitAliasName[UnitAliasCount] := InternStr(lo);
      UnitAliasReal[UnitAliasCount] := InternStr(PyShimUnitName(lo));
      Inc(UnitAliasCount);
    end
    else
      { silently dropping one is how `ttk` stopped resolving in a program with
        enough imports — the failure then lands at RUN time, far away }
      Error('too many unit aliases (raise MAX_UNIT_ALIASES)');
    { The one shim with a BUILD-MODE requirement, diagnosed here so a Python
      programmer is told about a Python import rather than about
      lib/rtl/palthread.pas. Without this the refusal still happens and still
      names the flag -- __pxxclone's own gate -- but it arrives pointing at a
      Pascal file the program never mentioned, three units below the line that
      caused it.

      This is a DIAGNOSTIC and not a which-shim-needs-which-mode table: it
      cannot turn the mode on, because the lock-implementation defines
      (PXX_TS_HARDLOCK / PXX_TS_SOFTLOCK) are applied before lexing and the
      lexer refuses `{$threadsafe on}` for exactly that reason. MEASURED here
      2026-09-20 rather than inherited from this comment: at the moment this
      line runs, builtinheap is already compiled and thirteen units are done,
      so the mode cannot be switched on from here. Making `import threading`
      imply the flag has to happen at OPTION time, and the shape of that is a
      fork with a cost table on it:
      feature-n-import-threading-should-imply-threadsafe.

      TWO refusals, because prescribing the flag is only useful where the flag
      EXISTS. On wasm32 the old single wording sent the user to --threadsafe
      and the driver then told them --threadsafe is x86-64/i386/aarch64/arm32
      only -- a dead end, advice and refusal in the same breath. The target
      question is asked of TargetHasThreadSafeLocks, which is the one place
      that list lives; do not spell it out again here. }
    { A whole program: compiled again with the flag, from the start. What was
      done up to here is lost, nothing was written yet. An object or a library
      meets code this compiler does not see, so its builder has to say it.
      Not for a module of our own library that asks `try: import threading`
      itself (http.cookiejar, socketserver): it means "if the program has
      threads". A guard further up, or one of the program's own, is no reason:
      the module exists, so CPython imports it. }
    if (lo = 'threading') and (not ThreadSafeMode) and TargetHasThreadSafeLocks and
       (not EmitObjMode) and (not EmitSharedMode) and
       not (SoftUnitResolve and (SoftNamesUnit = CurrentUnitIdx) and NilPyLibFile(PasSrcOfTok(TokPos - 1))) then
      PxxRestartWith('--threadsafe');
    { `try: import threading` with an `except ImportError:` has its answer for a
      program without threads }
    if (lo = 'threading') and SoftUnitResolve and
       not (TargetHasThreadSafeLocks and ThreadSafeMode) then
    begin
      SoftUnitMissed := True;
      CompiledUnitCount := savedCUC;
      Exit;
    end;
    if (lo = 'threading') and (not TargetHasThreadSafeLocks) then
      Error('import threading is not available on this target: the heap, ARC '
            + 'and console-I/O locks a Python thread needs are not implemented '
            + 'here, and --threadsafe is refused on this target too (it is '
            + 'x86-64/i386/aarch64/arm32 only).');
    if (lo = 'threading') and (not ThreadSafeMode) then
      Error('import threading requires --threadsafe: a Python thread allocates '
            + 'on its first statement and the default heap, ARC and console-I/O '
            + 'runtime are not thread-safe. Rebuild with --threadsafe.');
    { A SHIM THAT COMPILED MAY HAVE SOFT-MISSED ON ITS OWN GUARDED IMPORTS, AND
      SoftUnitMissed IS A GLOBAL. Read as ours, it rolled CompiledUnitCount
      back past every unit the shim had pulled in, so the next import compiled
      them a second time: a mimic_ .py with `import socket` and a guarded
      `import ssl` died on `duplicate class name Exception` in sysutils. Our
      own miss leaves the count where it was (the nested call takes its mark
      back off); a unit that compiled raised it. The same shape as
      PyParseImportUnitAs's fix, whose comment has the history. }
    shimCUC := CompiledUnitCount;
    SoftUnitMissed := False;
    ParseUsesUnit(PyShimUnitName(lo));
    if SoftUnitMissed and (CompiledUnitCount > shimCUC) then
      SoftUnitMissed := False;
    if SoftUnitMissed then
      { the shim was not there either: this import is a soft miss too, and the
        name must go back to unresolved so the fallback branch can bind it }
      CompiledUnitCount := savedCUC
    else
    begin
      { say which shim answered — a build should state what it substituted }
      NoteShim(lo, PyShimUnitName(lo));
    end;
    Exit;
  end;

  { `try: from .cyaml import *`, and cyaml begins with `from yaml._yaml import
    CParser`, a C module that is not here: cyaml is not there either }
  if SoftUnitResolve and isNilPy and (Length(UnitContent) > 0) then
    if PyOwnImportMissing(path, UnitContent) then UnitContent := '';

  if Length(UnitContent) = 0 then
  begin
    { sysutils/baseunix/unix with no source on the path: pass as a no-op so
      builtin-only FPC code keeps compiling (the historical behavior). }
    if softMissOK then
    begin
      { The no-op is load-bearing for FPC compat — code that says `uses SysUtils`
        but only touches builtins must keep compiling — but it must not be
        SILENT. When it fires, the `uses` clause simply vanishes and every symbol
        it should have supplied fails one at a time, far from the cause, with a
        message that accuses the program: `undefined variable (Format)` and
        nothing anywhere naming sysutils.
        bug-a-uses-sysutils-silently-no-ops-when-the-rtl-is-not-on-the-search-path }
      Warn('uses ' + lo + ': no unit source on the search path; continuing with '
           + 'builtins only — symbols it would supply will report as undefined');
      CurrentCLibrary := savedCurrentCLibrary;
      Exit;
    end;
    { Probing the imports of a `try:` guarded by `except ImportError:` — report
      the miss to the caller instead of failing the compile, and leave no trace
      that this name was looked at. }
    if SoftUnitResolve then
    begin
      SoftUnitMissed := True;
      CompiledUnitCount := savedCUC;
      CurrentCLibrary := savedCurrentCLibrary;
      Exit;
    end;
    if Copy(lo, 1, 6) = 'mimic_' then
      { reached through the shim mapping above: name the module the source
        actually wrote, not our internal spelling }
      ConcatThree('import: no unit named ', Copy(lo, 7, Length(lo) - 6),
                  ' and no shim ' + lo, emsg)
    else
    begin
      ConcatThree('uses: unit source not found: ', lo, '', emsg);
      { A DOTTED name that did not resolve, with a pxxlib.cfg sitting in the
        INVOCATION directory. PxxLibFindManifest deliberately stops before the
        cwd -- a manifest is a property of where the SOURCE lives -- and a
        source named by a BARE FILENAME has dir='' and so gets no manifest at
        all. Both that and a genuinely absent unit print this same line, so the
        natural next step is to doubt the feature rather than the invocation;
        that cost a session an hour once. The resolver is correct that the unit
        is not there and says nothing about the table it never read, which is
        this repo's own "correct about something else".
        THE SCOPING RULE IS NOT CHANGED HERE. This adds a note and nothing else:
        widening the walk to the cwd would reintroduce exactly the hazard the
        rule exists to stop (a stray cfg in the invocation directory silently
        redefining somebody's build). }
      manDotted := False;
      for manDi := 1 to Length(lo) do
        if lo[manDi] = '.' then manDotted := True;
      if manDotted and PxxReadSmallFile('pxxlib.cfg', manBody) then
        emsg := emsg + ' -- note: there IS a pxxlib.cfg in the current directory'
              + ' and it was NOT consulted. A manifest applies to the directory'
              + ' the SOURCE lives in, and the walk deliberately stops before the'
              + ' invocation directory, so a source compiled as a bare filename'
              + ' gets none. If this unit lives here, name it by a path that'
              + ' includes its directory (or add -Fu for it) so its unitalias'
              + ' rows apply.';
    end;
    if diagLine > 0 then
    begin
      ConcatThree('include: Pascal unit source not found: ', diagSpell, '', emsg);
      ErrorAt(diagLine, emsg);
    end;
    Error(emsg);
  end;

  { A PYTHON MODULE'S IDENTITY IS ITS FILE, not the spelling that reached it.
    CompiledUnits is keyed on the unit NAME, and the two ways to import one
    module arrive under two different names: `from .sub import X` passes the
    bare `sub` (the relative form deliberately skips the dots — NilPy's unit
    scope is flat), while `from pkg.sub import X` passes the mangled `pkg_sub`.
    Two keys, no dedupe, so the file was compiled TWICE:

      - its module body RAN twice, where CPython guarantees once. Import-time
        registry population is exactly this shape — `codecs.register(...)`, what
        webencodings does — so the duplicate is silent and cumulative;
      - every class in it existed as two distinct copies, and an object built by
        one fails `isinstance` against the other.

    Measured, and it is why the value-based test would never have caught it: the
    repro printed the RIGHT answer (`5 5`) while running the body twice. The
    defect is in how many times something happened.

    So: once resolution has picked a FILE, ask whether that file is already
    compiled under some other name. If it is, this spelling is a second name for
    one module — register it as a unit ALIAS (the mechanism the shim mapping
    already uses; FindCompiledUnitOrAlias chases the chain, so `pkg.sub.X` still
    resolves) and do not parse it again.

    GENERALISED 2026-08-20 from the `.py` arm to every load that resolved to a
    file — decide-one-answer-to-have-i-already-compiled-this-unit, option B. The
    question "is this the same translation unit?" had three answers (the NAME
    key, the `@cpath:` key space, this one), two of which are the same question;
    a key space per surprise is what
    devdocs/dev/root-cause-over-microfix.md says to stop repeating.

    Keyed on the resolved path TEXT, which is now NormalizePath'd for a path form
    at the guard above, so `./x` and `x` are one identity. Two roots reaching one
    file by genuinely different routes (a symlink, two -Fu roots onto one tree)
    still slip through: this compares strings, not inodes.

    THE SENTINEL: CompiledUnitFile is -1 for every entry not resolved to a file
    and -1 = -1, so an unguarded comparison makes every unresolved unit identical
    to every other and the second ambient/builtin unit is skipped as already
    compiled. It passes the whole suite and surfaces far away as a builtin that
    silently did not load. Hence `>= 0` below, and it is the reason this must not
    be split across commits.
    bug-a-a-python-module-s-identity-is-its-name-not-its-file (symptom 1). }
  if Length(path) > 0 then
  begin
    pyFileIdx := InternKey(path);   { a KEY, not an emitted string — see KeyStrs }
    pyDupIdx := -1;
    for i := 0 to CompiledUnitCount - 1 do
      if (CompiledUnitFile[i] >= 0) and (CompiledUnitFile[i] = pyFileIdx) then
        pyDupIdx := i;
    if pyDupIdx >= 0 then
    begin
      { …but only when the two spellings are two NAMES. The same path written
        twice (`uses './x.c'` and `uses 'x.c'`) resolves to one name too, and
        aliasing a name to itself is a wasted slot in a table small enough to
        run out — MAX_UNIT_ALIASES exhaustion is an Error, not a degradation. }
      if CompiledUnits[pyDupIdx] <> strIdx then
      begin
        { what was bound to this spelling while its file was not known yet
          (`import pkg.util as util` in a module pkg/__init__ imports) means the
          file's unit. Left alone, util -> pkg_util -> util would be a circle. }
        for i := 0 to UnitAliasCount - 1 do
          if UnitAliasReal[i] = strIdx then UnitAliasReal[i] := CompiledUnits[pyDupIdx];
        if UnitAliasCount < MAX_UNIT_ALIASES then
        begin
          UnitAliasName[UnitAliasCount] := strIdx;
          UnitAliasReal[UnitAliasCount] := CompiledUnits[pyDupIdx];
          Inc(UnitAliasCount);
        end
        else
          Error('too many unit aliases (raise MAX_UNIT_ALIASES)');
      end;
      { The alias answers a QUALIFIER; it does not make the module's symbols
        VISIBLE. Visibility is per uses-edge (symtab.inc:799) and the edge
        recorded on entry points at the SPELLING (`pkg_sub`), while the symbols
        are registered under the name the file was first compiled as (`sub`) —
        so without this, `from pkg.sub import C` left C unresolvable and
        isinstance reported "unknown type". Measured both ways round: whichever
        spelling lost the race was the one that broke, which is what says the
        missing thing is the edge and not the alias. }
      RecordUsesEdge(CurrentUnitIdx, CompiledUnits[pyDupIdx], InInterface);
      CurrentCLibrary := savedCurrentCLibrary;
      Exit;
    end;
    { Not a duplicate — record the file against the entry claimed above, so the
      NEXT spelling of it finds this one. }
    if (savedCUC >= 0) and (savedCUC < CompiledUnitCount) then
      CompiledUnitFile[savedCUC] := pyFileIdx;
  end;

  if isPyUnit then
  begin
{$ifdef PXX_NO_NILPY}
    { A Pascal unit may `use` a `.py` MODULE, which is the one place the Pascal
      parser reaches into the NilPy frontend for something other than an
      expression hook. Refused BY NAME rather than by a parse failure, the same
      shape every other omitted frontend uses.
      feature-a-build-a-reduced-compiler-by-selecting-frontends-and-targets }
    Error('uses ' + lo + ': this compiler was built without the NilPy frontend (built with PXX_NO_NILPY); rebuild without that define to import a .py module');
    Exit;
{$else}
    { A `.py` module: lex it onto the end of the token stream, parse it as this
      unit, then put the importer's own position back — the same shape the C and
      Pascal branches below use. }
    savedTokPos := TokPos;
    savedCurTokKind := CurTok.Kind;
    savedCurTokSVal := CurTok.SVal;
    savedCurTokIVal := CurTok.IVal;
    savedCurTokLine := CurTok.Line;
    savedUnitDir := CurUnitDir;
    CurUnitDir := GetFilePath(path);
    { The virtual path __file__ reports for THIS module, computed here because
      `path` is the only unambiguous source and it is in scope only here. See
      CurUnitPyRel in defs.inc. }
    savedUnitPyRel := CurUnitPyRel;
    CurUnitPyRel := PyDunderFileRel(path);
    savedCurrentUnitIdx := CurrentUnitIdx;
    CurrentUnitIdx := strIdx;
    PyUnitMods := PyUnitMods + '|' + AIntToStr(strIdx) + '=' + PyModuleNameOfUnit + '|';
    { A `.py` MODULE has no interface/implementation split, so nothing it
      declares is section-private -- but the ENCLOSING scope may be a Pascal
      unit's implementation section, and InUnitImpl is global. Cleared here for
      the same reason the C branch below clears it. }
    savedUnitImplCU := InUnitImpl;
    InUnitImpl := False;

    { Lexed already, when the import closure reached this file first
      (PyLexImportClosure): parse from where its tokens sit. }
    startPos := PyLexedRangeStart(path);
    if startPos < 0 then
    begin
      startPos := PyLexAppend(UnitContent, path);
      { -g: give the module its own .debug_line file entry, so a breakpoint
        inside it resolves and its frames show real lines instead of the line-0
        treatment every appended source otherwise gets. Registered BEFORE the
        parse: AllocNode consults the range as it builds the module's nodes.
        Not repeated for a closure-lexed module: the closure marked it in
        stream order, and DbgFileOfTok assumes the marks ascend. }
      DbgMarkTokFile(startPos, DbgFileId(path));
      PyEnumLateUses(startPos);
    end
    else if PxxDbgEnabled('n.closure') then
      WriteLn('PXXDBG n.closure import ', path, ' reuses tokens from ', startPos);
    TokPos := startPos;
    Next;
    ParsePyUnit(lo);

    CurrentUnitIdx := savedCurrentUnitIdx;
    InUnitImpl := savedUnitImplCU;
    CurUnitDir := savedUnitDir;
    CurUnitPyRel := savedUnitPyRel;
    TokPos := savedTokPos;
    CurTok.Kind := savedCurTokKind;
    CurTok.SVal := savedCurTokSVal;
    CurTok.IVal := savedCurTokIVal;
    CurTok.Line := savedCurTokLine;
    Exit;
{$endif}
  end;

  if isCUnit then
  begin
    if isCHeader then
    begin
      { Map the header/unit name to the DT_NEEDED soname the system ships.
        Versioned sonames (not the unversioned dev symlink lib<name>.so) so
        the emitted ELF loads against the runtime libraries present on a
        stock system without -dev packages. Dynamic ld.so.cache probing is a
        later refinement; the registry covers the FFI targets in use and marks
        non-emulated integrations (GTK, sqlite, zlib, pthread, dl) as external
        by default. }
      if not CSonameForHeader(cName, CurrentCLibrary) then
        ConcatThree('lib', LowerCase(cName), '.so', CurrentCLibrary);
      { The name above is DERIVED FROM A FILE NAME and may well not exist. Note
        it if this host cannot resolve it; RegisterExternal turns that into a
        diagnostic if — and only if — a symbol from it is actually referenced.

        The header's own DIRECTORY rides along, because for a header in a
        subdirectory it is the far better key: `SDL2/SDL.h` is reduced to the
        stem `SDL` above, so the name this synthesises is `libsdl.so` while the
        library is libSDL2-2.0.so.0. Recorded, not resolved — see
        CSynthDirAnswersFor, which asks only when a symbol actually needs an
        answer and requires the candidate to EXPORT it. }
      CNoteSynthLibIfMissing(CurrentCLibrary, cName, CHeaderDirName(path));
    end;
    savedTokPos := TokPos;
    savedCurTokKind := CurTok.Kind;
    savedCurTokSVal := CurTok.SVal;
    savedCurTokIVal := CurTok.IVal;
    savedCurTokLine := CurTok.Line;

    { pxx's own C headers belong on the `<>` search path here too. Only the
      C-PROGRAM path registered them, so a `.c` pulled from a Pascal or NilPy
      program resolved `#include <stdarg.h>` to the HOST header — whose va_list
      is __builtin_va_list, which pxx cannot lower, so every variadic C file
      failed with the va_list local reported as an undeclared identifier.
      bug-cfront-unit-globals-unregistered. }
    AddDefaultCIncludeDirs;

    { …and so does the C RUNTIME BRIDGE. A C translation unit lowers `malloc`
      onto pxxcio's `__pxx_malloc` and `write` onto `__pxx_write` whatever
      pulled it in, but only the C-PROGRAM path (cparser.inc's entry stub)
      marked those units ambient. A `.c` reached through a Pascal unit's uses
      clause therefore had no visibility edge to them, so under --strict-uses
      the lowering found no bodied proc, left the name a real external, and the
      program died at LOAD with `undefined symbol: __pxx_malloc`.

      Ambient for exactly the reason builtin/builtinheap/pylib already are:
      these hold the runtime helpers CODEGEN emits calls to, and no source
      clause could have declared them — the C TU has no uses clause at all.
      Same guard as the C-program pull, and idempotent, so an enclosing unit
      that already says `uses pxxcio` (lib/pcl's reportlab shims do) is
      unaffected.

      Exactly the shape of the AddDefaultCIncludeDirs fix directly above, which
      had the same cause: something the C-PROGRAM path registered and the
      pulled-from-a-unit path did not.
      bug-pascal-uses-is-transitive }
    if (not NoDefaultRtl) and (not TargetIsEspClass) then
    begin
      { UnitContent is a GLOBAL holding the C source we are about to
        preprocess, and a nested unit load overwrites it with ITS source. The
        first cut of this pull left that unsaved, so from here on the compiler
        preprocessed pxxcio.pas as if it were the C file: every declaration in
        the real header vanished and `uses <someheader>` reported the header's
        own functions as undefined variables, with no diagnostic pointing
        anywhere near the cause (regression from 63d1d0de9, caught by
        examples/life's GTK binding). }
      savedUnitContent := UnitContent;
      ParseUsesUnitAmbient('builtinheap');
      ParseUsesUnitAmbient('pxxcio');
      UnitContent := savedUnitContent;
    end;
{$ifdef PXX_NO_CFRONT}
    Error('this compiler was built without the C frontend (PXX_NO_CFRONT), '
          + 'so it cannot load the C source ' + path);
    startPos := 0;
{$else}
    CPHeaderImport := isCHeader;
    CPreprocess(UnitContent, GetFilePath(path));
    CAddHostedBuiltins(UnitContent);
    CPHeaderImport := False;

    { Append preprocessed tokens using C Lexer }
    startPos := CLexAppend(UnitContent);
{$endif}

    TokPos := startPos;
    Next;

    { C symbols are case-sensitive: force the mode so their proc names match
      exactly (the link symbol is exact), independent of the host's setting.
      Restored after so it does not leak into the including unit. }
    savedCaseMode := CaseSensitiveMode;
    savedCurrentUnitIdx := CurrentUnitIdx;
    CurrentUnitIdx := strIdx;
    { C HAS NO INTERFACE/IMPLEMENTATION SECTION, so no C declaration is ever
      section-private -- and its linkage is FLAT across translation units on
      purpose (VisibilityAllows' UnitIsCTranslationUnit arm). InUnitImpl is a
      global, though, so a `uses './x.c'` written in a Pascal unit's
      implementation section would otherwise stamp every C symbol private and
      make `Twice(21)` undefined in the unit that pulled it. Measured: 3 corpus
      sources, test_c_unit_pulled_via_pascal_unit among them. }
    savedUnitImplCU := InUnitImpl;
    InUnitImpl := False;
    { A .c SOURCE joins the program's flat C external-linkage namespace — see
      CTUnitIdx (defs.inc). A .h does not: a header pulled through `uses` names
      a foreign library's exports, which stay real externals.
      bug-c-sibling-translation-units-cannot-see-each-other }
    if not isCHeader then MarkUnitCTranslationUnit(strIdx);
    CaseSensitiveMode := True;
    CHeaderMode := isCHeader;
    ParseCUnit;
    { Surface object-like integer #define macros (e.g. SQLITE_ROW) as constants,
      still under the header's case-sensitive mode and unit index. }
    RegisterCMacroConsts;
    CaseSensitiveMode := savedCaseMode;
    CurrentUnitIdx := savedCurrentUnitIdx;
    InUnitImpl := savedUnitImplCU;

    TokPos := savedTokPos;
    CurTok.Kind := savedCurTokKind;
    CurTok.SVal := savedCurTokSVal;
    CurTok.IVal := savedCurTokIVal;
    CurTok.Line := savedCurTokLine;
    CurrentCLibrary := savedCurrentCLibrary;
  end
  else
  begin
    savedTokPos := TokPos;
    savedCurTokKind := CurTok.Kind;
    savedCurTokSVal := CurTok.SVal;
    savedCurTokIVal := CurTok.IVal;
    savedCurTokLine := CurTok.Line;
    { A unit's own CASESENSITIVE directive (processed during LexAppend below)
      applies to that unit only — saved here, restored after ParseUnit, so it
      does not leak into the including file. A unit with no directive inherits
      the caller's mode. Same per-unit scoping for the comment-nesting flag:
      a unit's {$MODE DELPHI} / {$NESTEDCOMMENTS OFF} must not change how
      LATER units' comments lex (Synapse's jedi.inc sets MODE DELPHI and
      every lib/rtl unit lexed after it broke on nested-brace doc comments —
      bug-unit-mode-directives-leak).

      DelphiMode moves with NestedComments and always has to: ONE line in
      lexer.inc's {$mode} handler sets both, so scoping one and not the other
      leaves half a directive leaking. It leaked for months without being
      noticed, because every mode a unit actually declared happened to set
      DelphiMode to its default value — until {$MODE PXX} was added to 136
      lib/rtl units, and from then on any `uses` of the RTL silently turned
      {$mode delphi} OFF for the rest of the program.
      bug-a-a-units-mode-directive-turns-delphi-mode-off-for-the-program }
    savedCaseMode := CaseSensitiveMode;
    savedNestedComments := NestedComments;
    savedDelphiMode := DelphiMode;
    { A PASCAL unit is parsed with PASCAL expression rules, whoever pulled it
      in. NilPy turns on Python's and/or/not precedence for its own body, and a
      `.py` MODULE that imports a Pascal unit (settings.py -> configparser)
      reached this branch with the flag still on: `(c >= 'A') and (c <= 'Z')`
      then failed on `and`. Restored below with the rest of the per-unit modes. }
    savedPyExprMode := PyExprMode;
    { A used unit is not inside our `threadvar` section, whatever we are in the
      middle of. A TYPE in a threadvar declaration can pull a unit in on demand,
      and without this every plain `var` in that unit would be allocated a TLS
      slot and silently become per-thread. Nothing would have reported it: the
      declarations parse, the slots exist, and the values are simply not shared
      any more. ParseThreadVarSection holds the caller's half of this pair. }
    savedParsingThreadVar := ParsingThreadVar;
    ParsingThreadVar := False;
    PyExprMode := False;
    { fresh per-unit default: FPC lexes each unit under its OWN mode — an
      includer's {$MODE DELPHI} (NestedComments off) must not change how this
      unit's comments nest. The unit's own MODE/NESTEDCOMMENTS directives
      still apply to it, and the caller's state is restored below. }
    NestedComments := True;
    savedCurrentUnitIdx := CurrentUnitIdx;
    CurrentUnitIdx := strIdx;
    { CurrentUnitIdx now names the unit being set up, so the ambient pulls and
      root-method rows below must not inherit the ENCLOSING unit's
      implementation-section flag. ParseUnit sets its own; restored beside
      CurrentUnitIdx at the bottom. }
    savedUnitImplCU := InUnitImpl;
    InUnitImpl := False;
    { A PASCAL unit reached through a NilPy plain `import` is qualified-only —
      `import math` binds the name `math`, not the module's contents. Marked
      here, in the Pascal branch alone: a `.py` module import and every Pascal
      `uses` never reach this line with the flag set.
      bug-nilpy-import-leaks-the-units-names-into-the-python-namespace }
    if PyImportPending then MarkUnitQualifiedOnly(strIdx);

    { Pascal `{$define}` is scoped to the UNIT that writes it (like FPC/Delphi
      and like a C translation unit) — save the define table now and restore
      it once this unit is fully lexed AND parsed, below. Snapshotting here
      (before ExpandIncludes) rather than resetting anything means a nested
      `{$i}` still inherits the INCLUDING unit's ambient defines, which is the
      one case top-down visibility is correct for
      (bug-pascal-defines-leak-across-units): without this, `{$define}` in one
      unit stayed visible in every unit parsed afterward, so `{$ifdef}`
      compiled different code depending on `uses` ORDER, silently. Command-
      line/target-seeded defines (PasInitDefines, called once before any unit
      parses) are untouched by this — they are added before the first save and
      so survive every restore, same as an FPC/Delphi unit inherits its `-d`
      defines. Only Active/HasValue/Value + Count/CharLen are saved, matching
      ExpandIncludes' own save/restore shape below: PasDefineNameOff/NameLen
      are write-once per slot and only ever read up to Count, so rolling Count
      back is enough to also undo any NEW names this unit's own {$define}s
      registered. }
    savedPasDefineCount := PasDefineCount;
    savedPasDefineCharLen := PasDefineCharLen;
    for pdi := 0 to MAX_PAS_DEFINES - 1 do
    begin
      savedPasDefineActive[pdi] := PasDefineActive[pdi];
      savedPasDefineHasValue[pdi] := PasDefineHasValue[pdi];
      savedPasDefineValue[pdi] := PasDefineValue[pdi];
    end;
    { ...and then RESET to the baseline, which is the half that was missing. The
      save above kept a child's {$define} from escaping UPWARD; it did nothing
      about the parent's reaching DOWN, and FPC scopes {$define} to the unit
      that writes it. Measured: `{$define LEAKED}` in ua, tested by ub which ua
      uses -- fpc printed `not-defined`, pxx printed `LEAKED-IS-DEFINED`.
      bug-p-a-units-define-leaks-into-the-units-it-uses. Before the manifest
      below, so a unit's own pxxlib.cfg still lands on top. {$CLAIM} survives
      by construction: it is not a row in this table.

      THE ROOT SOURCE IS A DELIBERATE EXCEPTION and it is not FPC's rule.
      Descending from the MAIN program or main unit (CurrentUnitIdx < 0) folds
      its defines into the baseline instead of discarding them, because pxx's
      own RTL is CONFIGURED that way: `{$undef PXX_MANAGED_STRING}` on line 1 of
      a program selects the frozen-string model, and compiler/builtin/*.pas --
      units the compiler appends, that the user never wrote -- read it. Cutting
      that turned test_frozen_string_reentrant.pas into `call to a runtime stub
      that was never emitted` inside builtinheap.pas, which is what a
      configuration define silently losing its effect looks like from the far
      end. The defect this ticket is about is UNIT-to-unit, where `uses` ORDER
      becomes semantically significant; the root is one source, its directives
      are lexically ordered, and nothing about it is order-dependent. The
      general cross-unit mechanism, for anyone who wants one, is {$CLAIM}. }
    if savedCurrentUnitIdx < 0 then PasSnapshotDefineBaseline;
    PasResetDefinesToBaseline;
    { THE SAME LEAK, IN EVERY OTHER PER-FILE DIRECTIVE, and the record-layout
      one is the worst of them because it is an ABI: `{$PACKRECORDS 1}` in ua
      made ub's `record a: Byte; b: LongInt` five bytes where fpc builds eight,
      in a unit that never asked, with no {$ifdef} involved. `{$R+}` and `{$Q+}`
      made the child RAISE range and overflow errors fpc does not raise, and
      `{$ASSERTIONS OFF}` silenced the child's Assert against pxx's own default.
      All measured; see PasSnapshotDirectiveBaseline for the table.

      NO ROOT EXCEPTION HERE, unlike the defines above, and the reason the
      defines carry one does not transfer. That exception rests on "the root is
      one source, its directives are lexically ordered, and nothing about it is
      order-dependent" -- which is FALSE for this half, because the main file is
      LEXED IN FULL before the parser ever reaches its `uses`. So what a root
      snapshot folded in was not the state at the `uses`; it was the state at
      END OF FILE. Measured 2026-09-09, both directions, against fpc:

        main program, {$ASSERTIONS ON} written AFTER the final `end.`
          pxx --no-assertions  used unit's Assert FIRES     fpc: silent
        main program, {$C-} written AFTER the final `end.`
          pxx default          used unit's Assert SILENT    fpc -Sa: fires

      Text past `end.` that fpc never compiles at all was deciding a used
      unit's runtime behaviour, and {$PACKRECORDS 1} in the same position is
      the same bug as a RECORD LAYOUT. Nothing selects RTL behaviour through
      one of these eleven the way {$undef PXX_MANAGED_STRING} selects the
      string model through a define, so the exception bought nothing and cost
      that. The defines fork above is untouched -- it has its own positive
      control (test_frozen_string_reentrant.pas) and its own reason.
      feature-p-assertions-switch-and-strict-default }
    savedPackRecords := PackRecordsVal;
    savedPackEnum := PackEnumVal;
    savedHMinus := HMinusVal;
    savedScopedEnums := ScopedEnumsVal;
    savedQChecks := QChecksVal;
    savedAssertions := AssertionsVal;
    savedRChecks := RChecksVal;
    savedNChecks := NChecksVal;
    savedIChecks := IChecksVal;
    savedInterfacesCom := InterfacesComMode;
    savedMaxStackFrame := MaxStackFrameSize;
    PasResetDirectivesToBaseline;

    { …and the per-library MANIFEST goes on top of that snapshot: the nearest
      pxxlib.cfg at or above this unit's own directory supplies its defines,
      undefs and dialect mode (defs.inc has the design note). It needs no
      restore of its own — the save above and the mode saves further up already
      cover everything it can touch, which is the whole reason it is applied
      HERE and not at the search-path tier.

      Scoped to the unit's own directory rather than the caller's, so a library
      unit and our own code each compile under their own profile and sibling
      libraries never see each other's defines. That is also what makes the
      PasApplyMimicDefines landmine ("NEVER call during a self-build") structural
      rather than remembered: a manifest under a library tree cannot reach
      compiler/**. feature-dynamic-include-paths-config }
    PxxLibApply(GetFilePath(path));

    { The unit names itself, so its own line markers are right and a diagnostic
      inside it can say which file it is in. This passed '' until 2026-08-21, to
      keep the unit out of the DWARF line table (the RTL would swamp it) — that
      is now arranged by LexMarkDbgLines instead, because suppressing the
      markers also suppressed correct LINE NUMBERS for every include the unit
      pulls. bug-a-a-parse-error-in-a-used-unit-reports-a-line-in-no-file }
    ExpandIncludes(UnitContent, GetFilePath(path), path);

    { This unit's name resolves the `*` in its own $R *.lfm (processed during
      LexAppend below). Restored after, so a nested `uses` doesn't leak its base. }
    savedSrcBase := CurSrcBaseName;
    CurSrcBaseName := lo;

    { Nested path-form `uses` inside this unit resolve relative to the unit's
      own directory. Restored after, like CurSrcBaseName. }
    savedUnitDir := CurUnitDir;
    CurUnitDir := GetFilePath(path);

    { Append tokens to global Token stream }
    startPos := LexAppend(UnitContent);
    DesugarAnonymousRoutines(startPos);
    i := startPos;
    unitNeedsText := False;
    unitDirNeed := 0;
    unitDirOwn := 0;
    unitNeedsRootMeth := False;
    unitNeedsSysStrLen := False;
    unitNeedsMath := False;
    unitNeedsFloatRec := False;
    unitNeedsWide := False;
    unitNeedsThreads := False;
    unitNeedsCritSect := False;
    unitNeedsSysNames := False;
    while i < TokCount do
    begin
      if Tokens[i].Kind in [tkTry, tkRaise] then EnableExceptionRuntime;
      { A unit (e.g. coroutine.pas) using the low-level __pxxcoswitch intrinsic
        needs the CoSwitch stub emitted before its body compiles. }
      if (Tokens[i].Kind = tkIdent) and TokenCaseEqual(i, '__pxxcoswitch') then
        EnableCoroutineRuntime;
      { A unit that references the Text file type needs the implicit textfile RTL
        too — the program-level pre-scan only sees the program's own tokens, so a
        unit using `var f: Text; Assign(f,...)` (the idiomatic FPC form, no
        explicit `uses textfile`) would otherwise hit `undefined variable
        (Assign)` (bug-textfile-primitives-not-ambient-in-units). }
      if (Tokens[i].Kind = tkIdent) and
         ((Tokens[i].SLen >= 4) and (Tokens[i].SLen <= 8)) then
        if TokenCaseEqual(i, 'text') or TokenCaseEqual(i, 'textfile') or
           TokenCaseEqual(i, 'ioresult') or
           { `file of T` / untyped `file` — FileRec lives in the same unit }
           TokenCaseEqual(i, 'file') then
          unitNeedsText := True
        else
        begin
          { A unit with its own routine of the name means that one: the ESP
            backend declares libc's mkdir, and textfile cannot load from inside
            the platform units it is built on.
            regression-c-object-for-esp-loads-textfile-too-early }
          dirBit := 0;
          if TokenCaseEqual(i, 'getdir') then dirBit := 1
          else if TokenCaseEqual(i, 'chdir') then dirBit := 2
          else if TokenCaseEqual(i, 'mkdir') then dirBit := 4
          else if TokenCaseEqual(i, 'rmdir') then dirBit := 8;
          if (dirBit <> 0) and (i > startPos) and
             (Tokens[i - 1].Kind in [tkFunction, tkProcedure]) then
            unitDirOwn := unitDirOwn or dirBit
          else
            unitDirNeed := unitDirNeed or dirBit;
        end;
      { ...and the TObject ROOT METHODS, for exactly the reason above. `o.Equals(x)`
        / `.GetHashCode` / `.ToString` resolve through rows EnsureTObjectRootMethods
        mints only when the `builtin` unit's default bodies are visible, and the
        program-level pre-scan that pulls that unit sees only the PROGRAM's tokens.
        So the same call compiled in a program and failed with `"Equals": no such
        member on this record/class` in a UNIT — rtl-generics' Generics.Defaults
        hits it at TEquals.&Class, and any unit with a `constref L: TObject` helper
        does. Dot-preceded, exactly as the program-level trigger is, so a class that
        merely DECLARES a ToString does not drag 42 KB in. }
      if (Tokens[i].Kind = tkIdent) and (i > startPos) and (Tokens[i - 1].Kind = tkDot) and
         (RootVMTSlotCount > 0) and
         (TokenCaseEqual(i, 'equals') or TokenCaseEqual(i, 'gethashcode')
          or TokenCaseEqual(i, 'tostring')) and
         { ...but a QUALIFIED IMPLEMENTATION HEADER is dot-preceded too, and it is
           a definition, not a call: `function TJSONValue.ToString(...)` in
           lib/rtl/json.pas fired this and pulled `builtin` + the root-method rows
           into every NilPy program that imports json — which then SEGFAULTED on a
           second parse (test_nilpy_json_reparse_heap) and dropped a line from
           test_nilpy_json_module. Walk back past `<TypeName> .` and refuse the
           four routine keywords, `class`/`static` prefix included.
           regression-test-core-test-nilpy-json-module }
         (not ((i >= startPos + 3) and (Tokens[i - 2].Kind = tkIdent) and
               ((Tokens[i - 3].Kind = tkFunction) or (Tokens[i - 3].Kind = tkProcedure)))) then
        unitNeedsRootMeth := True;
      { …and System's StrLen and Align, which FPC widestr.pas:377 and
        machoutils.pas:505 call with no `uses`. feature-b-align-in-the-system-surface
        A routine's own header (sysutils declares one) is not a call.
        feature-b-strlen-in-the-system-surface }
      if (Tokens[i].Kind = tkIdent) and (i + 1 < TokCount) and
         (Tokens[i + 1].Kind = tkLParen) and
         (TokenCaseEqual(i, 'strlen') or TokenCaseEqual(i, 'align')) and
         not ((i > startPos) and ((Tokens[i - 1].Kind = tkFunction) or
                                  (Tokens[i - 1].Kind = tkProcedure))) then
        unitNeedsSysStrLen := True;
      { …and the elementary MATH functions, and the low-level THREAD API, for
        exactly the same reason: FPC declares both in the System unit, so a
        portable unit calls sqrt/ln/BeginThread with no `uses` line at all,
        while pxx keeps them in `math` / `palthreadobj`. The program-level
        pre-scan (ParseProgram) sees only the PROGRAM's tokens, so `sqrt(x)`
        compiled fine in a program and was `undefined variable (sqrt)` in a
        unit — which is where FPC's own cutils.pas stops.
        bug-p-the-system-math-and-thread-surfaces-are-not-ambient-in-units.
        Same triggers as the program-level scan, comments and all: a following
        '(' for the functions (so `var ln: Integer` does not drag 35KB in),
        bare for the paramless `pi`. A self-pull is harmless — this unit is
        already in CompiledUnits by now, so `math` scanning its own sqrt calls
        no-ops rather than recursing. }
      if (Tokens[i].Kind = tkIdent) and
         (Tokens[i].SLen >= 2) and (Tokens[i].SLen <= 6) then
      begin
        unitTnm := GetTokenStr(i);
        if (CaseEqual(unitTnm, 'sqrt') or CaseEqual(unitTnm, 'exp') or
            CaseEqual(unitTnm, 'ln') or CaseEqual(unitTnm, 'sin') or
            CaseEqual(unitTnm, 'cos') or CaseEqual(unitTnm, 'arctan')) and
           (i + 1 < TokCount) and (Tokens[i + 1].Kind = tkLParen) then
          unitNeedsMath := True;
        if CaseEqual(unitTnm, 'pi') then unitNeedsMath := True;
      end;
      { FPC's System float views, NAMED (a type, so no '(' rule): x86_64/
        cpuinfo.pas writes `bestrealrec = TDoubleRec` with only globtype in
        its uses. feature-b-rtl-has-no-tdoublerec }
      if (Tokens[i].Kind = tkIdent) and
         (Tokens[i].SLen >= 10) and (Tokens[i].SLen <= 21) then  { 21 = DefaultSystemCodePage }
      begin
        unitTnm := GetTokenStr(i);
        if CaseEqual(unitTnm, 'TDoubleRec') or CaseEqual(unitTnm, 'TSingleRec') or
           CaseEqual(unitTnm, 'TFloatSpecial') then
          unitNeedsFloatRec := True;
        { fpc's system-unit raw-buffer transcoders, which live in builtinwide:
          FPC widestr.pas:229 calls Utf8ToUnicode with no `uses`.
          feature-b-utf8tounicode-and-unicodetoutf8-in-the-system-surface }
        if CaseEqual(unitTnm, 'Utf8ToUnicode') or CaseEqual(unitTnm, 'UnicodeToUtf8') or
           CaseEqual(unitTnm, 'Utf8CodePointLen') or CaseEqual(unitTnm, 'DefaultSystemCodePage') or
           CaseEqual(unitTnm, 'SetCodePage') or CaseEqual(unitTnm, 'StringCodePage') then
          unitNeedsWide := True;
      end;
      { NO CLAUSE HERE FOR THE SYSTEM NAMES THAT LIVE IN `builtin`, AND THAT IS
        A MEASUREMENT RATHER THAN AN OVERSIGHT. One was written on 2026-09-09
        alongside the six names moved into compiler/builtin/builtin.pas
        (AllocMem, DynArraySize, SetString, sLineBreak, UTF8Decode, UTF8Encode)
        and it was DEAD CODE: disabling it changed nothing, because ANY `uses`
        clause already pulls `builtin` (the tkUses arm), and a unit is only ever
        compiled because a program `uses` it -- pxx refuses a standalone unit
        outright ("this file is a unit, not a program"). So by the time any unit
        is parsed, `builtin` is in scope.

        THE MATH CLAUSE ABOVE IS NOT IN THAT POSITION AND THE DIFFERENCE IS THE
        UNIT, NOT THE NAMES: it pulls `math`, which no `uses` clause pulls for
        you. Measured both ways at 470240dd0eb5 with
        test_unit_ambient_system_surface: with the builtin pull disabled the
        fixture still compiles and prints every row; with the MATH pull disabled
        it is refused at `pi`. Two clauses that looked like one class, and only
        one of them had ever been able to fail.
        task-b-nineteen-sysutils-names-that-fpc-keeps-in-system }
      case PasSysNameTok(i, startPos) of
        1: unitNeedsSysNames := True;
        2: unitNeedsText := True;
      end;
      if (Tokens[i].Kind = tkIdent) and (Tokens[i].SLen = 19) then
        if TokenCaseEqual(i, 'TRTLCriticalSection') or TokenCaseEqual(i, 'PRTLCriticalSection') then
          unitNeedsCritSect := True;
      if ThreadSafeMode and (Tokens[i].Kind = tkIdent) and
         (Tokens[i].SLen >= 9) and (Tokens[i].SLen <= 22) then
      begin
        unitTnm := GetTokenStr(i);
        if (CaseEqual(unitTnm, 'BeginThread') or CaseEqual(unitTnm, 'EndThread') or
            CaseEqual(unitTnm, 'WaitForThreadTerminate') or
            CaseEqual(unitTnm, 'CloseThread')) and
           (i + 1 < TokCount) and (Tokens[i + 1].Kind = tkLParen) then
          unitNeedsThreads := True;
        if CaseEqual(unitTnm, 'TThreadID') or CaseEqual(unitTnm, 'TThreadFunc') then
          unitNeedsThreads := True;
      end;
      Inc(i);
    end;

    { The rows can only be minted once `builtin` is in — and, unlike the program
      path (which mints them at the end of pass 1), a unit's bodies parse right
      after this, so it happens here. Idempotent. }
    if unitNeedsSysStrLen and (not unitIsBuiltin) and (not NoDefaultRtl) and
       (not TargetIsEspClass) then
      ParseUsesUnitAmbient('builtin');
    if unitNeedsRootMeth and (not NoDefaultRtl) and (not TargetIsEspClass) then
    begin
      ParseUsesUnitAmbient('builtin');
      EnsureTObjectRootMethodsEx(False);   { NOT Destroy — see the note on that routine }
    end;

    { Load the implicit textfile surface (builtin first, for its numeric write
      dispatch) before parsing the unit body, so the unit's Assign/Reset/Rewrite/
      Close resolve. Same gating as the program-level default surface; idempotent
      via the CompiledUnits guard, so an explicit `uses textfile` is harmless. }
    if (unitDirNeed and not unitDirOwn) <> 0 then unitNeedsText := True;
    if unitNeedsText and (not NoDefaultRtl) and (not TargetIsEspClass) then
    begin
      ParseUsesUnitAmbient('builtin');
      ParseUsesUnitAmbient('textfile');
    end;

    { Same gating and same idempotence as the textfile pull above -- and NEVER
      for a unit from compiler/builtin/. These two pulls are a GUESS from bare
      tokens, there for portable FPC units that call System's sqrt/pi with no
      `uses`; our own runtime units state their dependencies. A builtin is
      compiled into every program, so a guess fired by one of ITS tokens loads
      the unit into every program: PromoCmpDbl's `var pi` (cafc739cbf) pulled
      `math` into every NilPy program, whose float Max/Min then answered
      `max(1.5, 2)` as 2.0, and a user `e = getattr(...)` met a unit `e`.
      Closed by WHERE the unit came from, not by name, so the next local called
      ln, exp or TThreadID in a builtin is covered too.
      bug-a-a-builtin-local-name-pulls-a-unit-into-every-program }
    if unitNeedsMath and (not unitIsBuiltin) and (not NoDefaultRtl) and
       (not TargetIsEspClass) then
      ParseUsesUnitAmbient('math');
    if unitNeedsThreads and (not unitIsBuiltin) and (not NoDefaultRtl) and
       (not TargetIsEspClass) then
      ParseUsesUnitAmbient('palthreadobj');
    if unitNeedsCritSect and (not unitIsBuiltin) and (not NoDefaultRtl) then
      ParseUsesUnitAmbient('critsect');
    if unitNeedsSysNames and (not unitIsBuiltin) and (not NoDefaultRtl) then
    begin
      if not TargetIsEspClass then ParseUsesUnitAmbient('builtin');
      ParseUsesUnitAmbient('sysnames');
    end;
    if unitNeedsFloatRec and (not unitIsBuiltin) and (not NoDefaultRtl) then
      ParseUsesUnitAmbient('floatrec');
    { builtinheap first, which builtinwide uses; never on a bare ESP boot, for
      the reason the program-level pull gives }
    if unitNeedsWide and (not unitIsBuiltin) and (not NoDefaultRtl) and
       (not EspBareBoot) then
    begin
      ParseUsesUnitAmbient('builtinheap');
      ParseUsesUnitAmbient('builtinwide');
    end;

    { Point parser to first token of the unit }
    TokPos := startPos;
    Next;

    { Parse the unit }
    ParseUnit;

    { Undo every {$define}/{$undef} this unit made — see the save above. }
    PasDefineCount := savedPasDefineCount;
    PasDefineCharLen := savedPasDefineCharLen;
    for pdi := 0 to MAX_PAS_DEFINES - 1 do
    begin
      PasDefineActive[pdi] := savedPasDefineActive[pdi];
      PasDefineHasValue[pdi] := savedPasDefineHasValue[pdi];
      PasDefineValue[pdi] := savedPasDefineValue[pdi];
    end;

    { Restore parser position }
    TokPos := savedTokPos;
    CurTok.Kind := savedCurTokKind;
    CurTok.SVal := savedCurTokSVal;
    CurTok.IVal := savedCurTokIVal;
    CurTok.Line := savedCurTokLine;
    CurSrcBaseName := savedSrcBase;
    CurUnitDir := savedUnitDir;
    CaseSensitiveMode := savedCaseMode;
    NestedComments := savedNestedComments;
    DelphiMode := savedDelphiMode;
    PackRecordsVal := savedPackRecords;
    PackEnumVal := savedPackEnum;
    HMinusVal := savedHMinus;
    ScopedEnumsVal := savedScopedEnums;
    QChecksVal := savedQChecks;
    AssertionsVal := savedAssertions;
    RChecksVal := savedRChecks;
    NChecksVal := savedNChecks;
    IChecksVal := savedIChecks;
    InterfacesComMode := savedInterfacesCom;
    MaxStackFrameSize := savedMaxStackFrame;
    PyExprMode := savedPyExprMode;
    ParsingThreadVar := savedParsingThreadVar;
    CurrentUnitIdx := savedCurrentUnitIdx;
    InUnitImpl := savedUnitImplCU;
    CurrentCLibrary := savedCurrentCLibrary;
  end;
end;

procedure ParseUsesEntry;
{ One `uses` entry: a (possibly dotted/quoted) unit name with an optional
  `as <alias>` suffix. The alias gives a valid-identifier handle for a quoted
  unit whose real name is not a Pascal identifier (`uses 'wayland-client' as
  wayland;`) or that clashes with a keyword (`uses 'string' as cstrings;`), so
  `wayland.Sym` / `cstrings.strlen` qualifiers parse. Symbol lookup is flat, so
  the alias only needs to be a findable compiled-unit name (FindCompiledUnit) —
  registering it there is enough for ConsumeUnitQualifier to accept the prefix.
  See feature-uses-alias-as. }
var uname, alias, realLo: AnsiString; aStrIdx, realStrIdx, i: Integer; isPath: Boolean;
    inPath, inLo: AnsiString;
begin
  uname := ReadDottedUsesName;
  if CurTok.Kind = tkIn then
  begin
    { `uses mymod in 'mymod.pas';` -- the Delphi/FPC spelling for naming a
      unit's source file, and the one every real .dpr uses. It is a
      WITHIN-LANGUAGE file selector: it says where a Pascal unit lives, not
      what language it is, so it is not an alternative to the quoted-path form
      and does not carry that form's cross-language reach.

      The two spellings differ in what they BIND, which is the whole reason
      this is not just the alias machinery with a different keyword:

        uses mymod in 'mymod.pas'   binds `mymod`, the unit's own declared name
        uses './mymod.pas' as m     binds `m`, an alias

      So the file is loaded through the ordinary path form (that is the half
      that already works), and then the DECLARED name is wired to it. When the
      file's basename already equals the declared name -- the overwhelmingly
      common case, and the only one FPC projects generate -- the two names
      intern to the same slot and the alias row below is skipped as a no-op.
      When they differ, both names resolve. Binding the basename as well is
      more permissive than FPC, which is not a defect (CLAUDE.md: us accepting
      what FPC rejects is not a defect) and is what falls out of reusing one
      loader instead of growing a second.
      feature-p-uses-a-unit-in-an-explicit-file }
    Next;                          { consume `in` }
    if CurTok.Kind <> tkString then
      Error('expected a quoted file name after `in` in a uses clause, as in '
            + '`uses ' + uname + ' in ''' + LowerCase(uname) + '.pas'';`');
    inPath := CurTok.SVal;
    Next;                          { consume the file name }
    { A BARE FILE NAME IS THE WHOLE POINT, and it is what every generated .dpr
      writes: `uses Unit1 in 'Unit1.pas'`. FPC resolves it against the
      directory of the file holding the clause, and `./` means exactly that
      here -- the loader's relative paths are taken against CurUnitDir, which
      is SourceFileDir for the program and the unit's own directory for a
      nested one. Without the prefix the loader treats the string as a UNIT
      NAME with a dot in it and reports `unit source not found: mymod.pas`,
      which was the ticket's measured symptom one step further in.

      Only when there is no separator at all: an author who wrote `in
      'sub/other.pas'` already has a path, and prefixing it would be wrong for
      an absolute one. A BACKSLASH is deliberately NOT treated as a separator
      -- Delphi sources write `in '..\shared\Foo.pas'` and pxx's existing
      quoted-path form does not accept that either, so it is one question about
      Windows path spelling across both spellings rather than something to
      answer twice, differently, here. }
    isPath := False;
    for i := 1 to Length(inPath) do if inPath[i] = '/' then isPath := True;
    if not isPath then inPath := './' + inPath;
    ParseUsesUnit(inPath);
    { Wire the declared name to whatever the loader registered the file as.
      Same normalisation ParseUsesEntry's `as` arm uses, and for the same
      reason: a path-form load tags its symbols with the file's BASENAME. }
    inLo := LowerCase(GetFileBaseName(inPath));
    aStrIdx := InternStr(LowerCase(uname));
    realStrIdx := InternStr(inLo);
    if (UnitAliasCount < MAX_UNIT_ALIASES) and (aStrIdx <> realStrIdx) then
    begin
      UnitAliasName[UnitAliasCount] := aStrIdx;
      UnitAliasReal[UnitAliasCount] := realStrIdx;
      Inc(UnitAliasCount);
    end;
    Exit;                          { `in` and `as` do not combine }
  end;
  ParseUsesUnit(uname);
  if (CurTok.Kind = tkIdent) and CaseEqual(CurTok.SVal, 'as') then
  begin
    Next;                          { consume `as` }
    if CurTok.Kind <> tkIdent then
      Error('expected an identifier after `as` in a uses clause');
    alias := CurTok.SVal;
    Next;                          { consume the alias identifier }
    { Map the alias to the REAL unit's Strs[] index — the same normalisation
      ParseUsesUnit used to tag the unit's symbols (basename for a path). }
    isPath := False;
    for i := 1 to Length(uname) do if uname[i] = '/' then isPath := True;
    if isPath then realLo := LowerCase(GetFileBaseName(uname)) else realLo := LowerCase(uname);
    realStrIdx := InternStr(realLo);
    aStrIdx := InternStr(LowerCase(alias));
    if (UnitAliasCount < MAX_UNIT_ALIASES) and (aStrIdx <> realStrIdx) then
    begin
      UnitAliasName[UnitAliasCount] := aStrIdx;
      UnitAliasReal[UnitAliasCount] := realStrIdx;
      Inc(UnitAliasCount);
    end;
  end;
end;

{ `uses a, b, c;` -- one shape, three sites (program decl part, unit interface,
  unit implementation), which is why it is a procedure: the Delphi-generics
  desugar below has to run at the END of every one of them, and a fourth copy is
  how the third site would have been the one that stayed broken. }
procedure MergeQualifiedArrayTypes;
{ `x: someunit.TArr`: a type position looks an array type up by one name. The
  three tokens become that one, `someunit.TArr`, a row of indirection to the
  unit's own. bug-p-a-unit-qualified-array-type-loses-its-array }
var i, u, r, src: Integer; nm: AnsiString;
begin
  if (not PasSourceNow) or (ArrTypeCount = 0) then Exit;
  i := TokPos;
  while i < TokCount - 3 do
  begin
    if (Tokens[i].Kind = tkIdent) and (Tokens[i + 1].Kind = tkDot) and (Tokens[i + 2].Kind = tkIdent) and
       ((Tokens[i - 1].Kind in [tkColon, tkEq, tkOf, tkCaret, tkLParen]) or (Tokens[i + 3].Kind = tkLParen)) then
    begin
      u := UnitQualifierAhead(i);
      src := -1;
      if u >= 0 then
      begin
        nm := GetTokenStrFromRaw(Tokens[i + 2].SOffset, Tokens[i + 2].SLen);
        for r := 0 to ArrTypeCount - 1 do
          if (ArrTypeUnitIdx[r] = u) and (ArrTypeOwnerCi[r] < 0) and (ArrTypeOwnerProc[r] < 0) and
             (not ArrTypeDeclImpl[r]) and CaseEqual(ArrTypeName[r], nm) then begin src := r; Break; end;
      end;
      if src >= 0 then
      begin
        nm := GetTokenStrFromRaw(Tokens[i].SOffset, Tokens[i].SLen) + '.' + nm;
        r := ArrTypeCount - 1;
        while (r >= 0) and not ((ArrTypeUnitIdx[r] = CurrentUnitIdx) and CaseEqual(ArrTypeName[r], nm)) do Dec(r);
        if r < 0 then
        begin
          ArrTypeName[ArrTypeCount] := nm;
          ArrTypeAliasOf[ArrTypeCount] := src;
          ArrTypeUnitIdx[ArrTypeCount] := CurrentUnitIdx;
          ArrTypeDeclImpl[ArrTypeCount] := DeclInImplNow;
          ArrTypeOwnerProc[ArrTypeCount] := -1;
          ArrTypeOwnerCi[ArrTypeCount] := -1;
          Inc(ArrTypeCount);
        end;
        Tokens[i].SOffset := TokCharsAppend(nm);
        Tokens[i].SLen := Length(nm);
        RemoveTokens(i + 1, 2);
      end;
    end;
    Inc(i);
  end;
end;

procedure ParseUsesClause;
var doneUses, savedPreScan: Boolean;
begin
  Next;   { consume `uses` }
  doneUses := False;
  while (CurTok.Kind in [tkIdent, tkString]) and not doneUses do
  begin
    ParseUsesEntry;
    if not Eat(tkComma) then doneUses := True;
  end;
  Eat(tkSemicolon);
  MergeQualifiedArrayTypes;
  { Every template the clause just imported is registered now, and every use of
    one lies ahead of this point. See DesugarImportedDelphiGenericUses. }
  DesugarImportedDelphiGenericUses;
  { The generic-ROUTINE half of the same problem, at the same point and for the
    same reason -- a `specialize F<C>(...)` on a routine the clause just
    imported. Two mechanisms because the two are specialized differently (a
    class desugars to an alias declaration, a routine to an emitted body), but
    they answer one question -- "what did this clause just make visible" -- so
    they belong at one site rather than at two the next change can desynchronise.

  PreScanPass is cleared across it because this one EMITS: the sweep splices
    the specialized routine and calls ParseSubroutine, which under a pre-scan
    would register the signature and skip the body. Same save/clear/restore the
    program decl loop already does around ParseGenericFunctionDef. }
  savedPreScan := PreScanPass;
  PreScanPass := False;
  SpecializeImportedGenericFuncUses;
  { And the generic METHOD half, third at the same site for the same reason. It
    only RENAMES -- the members were emitted when the unit's class body was
    parsed -- so it needs no PreScanPass dance, but it must run inside the
    cleared window anyway: the routine sweep above can splice a body whose own
    tokens contain a method use. }
  SpecializeImportedGenericMethodUses;
  PreScanPass := savedPreScan;
end;

{ Compile a unit's `initialization` section into a synthesized parameterless
  proc and register it in InitProcs[]. The dialect has no real init execution,
  so ParseUnit used to drop these tokens; this emits a normal proc body that the
  program entry calls (in dependency order) before `main begin`. Precondition:
  the `initialization` keyword has been consumed; statements run until `end` or
  `finalization`. Leaves the parser positioned at that terminator. }
procedure ParseInitializationSection(const uname: AnsiString; isFini: Boolean);
var
  procIdx, savedSC, savedFS, savedGLC, savedGFC, savedGLB, j, patchPos: Integer;
  seqNode, lastSeq, stmtNode: Integer;
  dummyNames: array[0..0] of AnsiString;
  dummyTypes: array[0..0] of TTypeKind;
begin
  if isFini then
    procIdx := RegisterProc('__fini_' + uname, False, tyInteger, 0, dummyNames, dummyTypes)
  else
    procIdx := RegisterProc('__init_' + uname, False, tyInteger, 0, dummyNames, dummyTypes);
  SetProcBodyAddrHere(procIdx);

  savedSC := SymCount; savedFS := FrameSize;
  LocalInitCount := 0;   { routine-local typed-const initializers, flushed in the prologue }
  savedGLC := GotoLabelCount; savedGFC := GotoFixupCount;
  savedGLB := GotoLabelBase;
  GotoLabelBase := GotoLabelCount;   { see the other body parser above }
  GotoFixupCount := 0;
  for j := GotoLabelBase to MAX_GOTO_LABELS - 1 do GotoLabelIRId[j] := -1;
  FrameSize := 0;
  CurProc := procIdx;
  Procs[procIdx].ScopeBase := SymCount;

  patchPos := EmitProcPrologue;
  Procs[procIdx].FramePatch := patchPos;
  if (TargetArch = TARGET_XTENSA) and (XtensaABI = XTENSA_ABI_WINDOWED) then
  begin
    xtensa_addi(reg_xtensa_a7, reg_xtensa_a15, -XT_FP_BIAS);   { see XT_FP_BIAS }
    XtFpBias := XT_FP_BIAS;
  end;

  { Optional local var/const/type sections (rare in init, but harmless). }
  while CurTok.Kind in [tkVar, tkConst, tkType] do
    case CurTok.Kind of
      tkVar:   ParseVarSection;
      tkConst: ParseConstSection(-1, 0, False);
      tkType:  ParseTypeSection;
    end;
  for j := savedSC to SymCount - 1 do
    if (Syms[j].Kind = skLocal) and Syms[j].IsArray and (Syms[j].ArrLen = -1) then
    begin
      EmitB($48); EmitB($C7); EmitB($85); EmitI32(Syms[j].Offset); EmitI32(0);
    end;
  CompilePendingLocalInits;   { routine-local typed-const init assignments }

  { Statements until `end` or `finalization` (an identifier, not a token). }
  seqNode := AllocNode(AN_SEQ);
  lastSeq := seqNode;
  while not (CurTok.Kind in [tkEnd, tkEOF]) and
        not ((CurTok.Kind = tkIdent) and CaseEqual(CurTok.SVal, 'finalization')) do
  begin
    stmtNode := ParseStatementAST;
    Eat(tkSemicolon);
    if ASTLeft[lastSeq] = -1 then
      ASTLeft[lastSeq] := stmtNode
    else
    begin
      ASTRight[lastSeq] := AllocNode(AN_SEQ);
      lastSeq := ASTRight[lastSeq];
      ASTLeft[lastSeq] := stmtNode;
    end;
  end;
  CompileAST(seqNode);
  ASTNodeCount := ASTArenaFloor;

  EmitProcEpilog(-1);
  PatchProcPrologue(patchPos, FrameSize);
  { the body's extent: without it DCE took the section's code for code no
    body owns, whose calls are roots, and could drop no unit finalization
    even where nothing runs it (DceComputeLive). feature-i386-objects-drop-unreferenced-class-slots }
  SetProcBodyEndHere(procIdx);

  SymRollbackTo(savedSC); FrameSize := savedFS;
  GotoLabelCount := savedGLC; GotoFixupCount := savedGFC;
  GotoLabelBase := savedGLB;
  CurProc := -1;

  if isFini then
  begin
    AddUnitFiniProc(procIdx);
  end
  else AddUnitInitProc(procIdx);
end;

{ Emit the __pxx_run_finalizers body: the registered unit finalizers in
  REVERSE init order, behind a run-once BSS guard (so a Halt inside a
  finalizer cannot recurse). Emitted after the main body — every unit's
  __fini_ proc exists by then; Halt sites called the shell forward and
  ApplyCallFixups resolves them. Runs (as a no-op shell) even when no unit
  has a finalization section, iff some Halt site registered the shell.
  Called before ApplyCallFixups by every frontend driver. }
procedure EmitFinalizerRunnerBody;
var
  procIdx, j, patchPos, savedSC, savedFS: Integer;
  identN, litN, condN, asgN, callN, seqN, lastSeq, pairN, ifN, argN: Integer;
begin
  if (FiniRunnerProc < 0) and (FiniProcCount = 0) then Exit;
  procIdx := GetFiniRunnerProc;
  FiniGuardSym := AllocVar('__pxx_fini_done', tyInteger);  { CurProc<0: BSS, zeroed }

  SetProcBodyAddrHere(procIdx);
  savedSC := SymCount; savedFS := FrameSize;
  FrameSize := 0;
  CurProc := procIdx;
  Procs[procIdx].ScopeBase := SymCount;
  patchPos := EmitProcPrologue;
  Procs[procIdx].FramePatch := patchPos;
  if (TargetArch = TARGET_XTENSA) and (XtensaABI = XTENSA_ABI_WINDOWED) then
  begin
    xtensa_addi(reg_xtensa_a7, reg_xtensa_a15, -XT_FP_BIAS);   { see XT_FP_BIAS }
    XtFpBias := XT_FP_BIAS;
  end;

  { if __pxx_fini_done = 0 then begin
      __pxx_fini_done := 1; __fini_<N-1>; ...; __fini_<0> end }
  identN := AllocNode(AN_IDENT);
  ASTIVal[identN] := FiniGuardSym; ASTTk[identN] := Ord(tyInteger);
  litN := AllocNode(AN_INT_LIT);
  ASTIVal[litN] := 0; ASTTk[litN] := Ord(tyInteger);
  condN := AllocNode(AN_BINOP);
  ASTIVal[condN] := Ord(tkEq);
  ASTLeft[condN] := identN; ASTRight[condN] := litN;
  ASTTk[condN] := Ord(tyBoolean);

  identN := AllocNode(AN_IDENT);
  ASTIVal[identN] := FiniGuardSym; ASTTk[identN] := Ord(tyInteger);
  litN := AllocNode(AN_INT_LIT);
  ASTIVal[litN] := 1; ASTTk[litN] := Ord(tyInteger);
  asgN := AllocNode(AN_ASSIGN);
  ASTLeft[asgN] := identN; ASTRight[asgN] := litN;

  seqN := AllocNode(AN_SEQ);
  ASTLeft[seqN] := asgN;
  lastSeq := seqN;
  for j := FiniProcCount - 1 downto 0 do
  begin
    callN := AllocNode(AN_CALL);
    ASTIVal[callN] := FiniProcs[j];
    ASTTk[callN] := Ord(tyInteger);
    ASTRight[lastSeq] := AllocNode(AN_SEQ);
    lastSeq := ASTRight[lastSeq];
    ASTLeft[lastSeq] := callN;
  end;
  { LAST, after every finalization (one may printf): flush libc's stdio when
    this executable imports from libc. A PXX program exits by syscall, never
    through libc's exit(), so libc's buffers -- all of printf's output when
    stdout is a pipe or a file -- were dropped and the program exited 0. An
    object or a shared library is exited by its host, whose libc flushes. }
  if (not EmitObjMode) and (not EmitSharedMode) and ProgramImportsFromLibc then
  begin
    EnsureLibcFflushProc;
    litN := AllocNode(AN_INT_LIT);
    ASTIVal[litN] := 0; ASTTk[litN] := Ord(tyPointer);
    argN := AllocNode(AN_ARG);
    ASTLeft[argN] := litN; ASTRight[argN] := -1;
    callN := AllocNode(AN_CALL);
    ASTIVal[callN] := LibcFflushProcIdx;
    ASTTk[callN] := Ord(tyInteger);
    ASTLeft[callN] := argN;
    ASTRight[lastSeq] := AllocNode(AN_SEQ);
    lastSeq := ASTRight[lastSeq];
    ASTLeft[lastSeq] := callN;
  end;

  pairN := AllocNode(AN_PAIR);
  ASTLeft[pairN] := seqN; ASTRight[pairN] := -1;
  ifN := AllocNode(AN_IF);
  ASTLeft[ifN] := condN; ASTRight[ifN] := pairN;
  { the ExitProc chain first, and outside the guard: a Halt in one of them
    comes back here and goes on with the next }
  j := FindProc('__pxxRunExitProcs');
  if j >= 0 then
  begin
    callN := AllocNode(AN_CALL);
    ASTIVal[callN] := j;
    seqN := AllocNode(AN_SEQ);
    ASTLeft[seqN] := callN;
    ASTRight[seqN] := AllocNode(AN_SEQ);
    ASTLeft[ASTRight[seqN]] := ifN;
    ifN := seqN;
  end;
  CompileAST(ifN);
  ASTNodeCount := ASTArenaFloor;

  EmitProcEpilog(-1);
  PatchProcPrologue(patchPos, FrameSize);
  SetProcBodyEndHere(procIdx);   { its extent, as a unit section's (DCE) }
  SymRollbackTo(savedSC); FrameSize := savedFS;
  CurProc := -1;
end;

procedure SkipDeclHeaderToSemicolon;
{ Consume one bodiless declaration HEADER -- everything from the current token
  through the `;` that ends it, plus any trailing directives. Interface sections
  only: the implementation forms have bodies and go to their own parsers.

  Two callers, and they were one routine's worth of logic from the start:
    `operator <op> (params): T;`     -- ParseOperatorDef handles the impl form
    `generic function F<T>(p): T;`   -- ParseGenericFunctionDef handles the impl form
  Paren depth is tracked because a multi-argument header spells its arguments
  `(a: Double; b: TCx)`, with a semicolon INSIDE the parens that does not end
  the declaration.

  Named for what it does rather than for its first caller: the operator-only
  name is what made a second caller look like it needed a second routine.
  bug-p-a-generic-function-cannot-be-declared-in-a-unit }
var depth: Integer;
begin
  Next;   { the keyword that opened the declaration }
  depth := 0;
  while CurTok.Kind <> tkEOF do
  begin
    if CurTok.Kind = tkLParen then Inc(depth)
    else if CurTok.Kind = tkRParen then Dec(depth)
    else if (CurTok.Kind = tkSemicolon) and (depth <= 0) then
    begin
      Next;
      Break;
    end;
    Next;
  end;
  { `; inline;` / `; overload;` and the hint directives may follow the header }
  while (CurTok.Kind = tkOverload) or
        ((CurTok.Kind = tkIdent) and
         (CaseEqual(CurTok.SVal, 'inline') or CaseEqual(CurTok.SVal, 'deprecated') or
          CaseEqual(CurTok.SVal, 'platform') or CaseEqual(CurTok.SVal, 'experimental'))) do
  begin
    Next;
    if CurTok.Kind = tkString then Next;   { deprecated 'message' }
    Eat(tkSemicolon);
  end;
end;

procedure UnitSectionStrayToken(const sect: AnsiString);
{ A token that starts no declaration, at the top level of a unit's interface or
  implementation section.

  This used to be `Next` -- skip it and carry on. A PROGRAM's declaration
  section rejected the same token, so the two paths through one concept disagreed
  and the unit one lost. The damage is not the missing diagnostic: a MISTYPED
  SECTION HEADER (`cosnt K = 5;`) had the whole declaration thrown away, and the
  only complaint was `undefined variable (K)` at the use site, in another file.
  Had nothing used K, the unit compiled clean with a declaration missing --
  which quietly voids every "it compiled" signal the corpus ladder rests on.

  Measured before turning this on: across test/ and lib/rtl the skip path fired
  1949 times and every event was a piece of an operator DECLARATION header, now
  consumed as a unit by SkipDeclHeaderToSemicolon. Nothing else relied on it, and
  the implementation section's copy of this never fired at all.
  bug-p-stray-tokens-in-a-unit-declaration-section-are-silently-skipped }
begin
  Error('unexpected token in a unit ' + sect
        + ' section: it starts no declaration (a mistyped section header?)');
end;

{ Is item ii of unit uname's implementation parked, to be compiled by
  LazyDrain if the program turns out to need it? A method is not: its class's
  tables name it. Nor is what dce.inc looks up by its name. }
function LazyPark(const uname: AnsiString; ii: Integer): Boolean;
var p, n, br: Integer; scalar: Boolean;
begin
  Result := False;
  if not LazyBodies then Exit;
  p := DeclItemProc[ii];
  if (p < 0) or (DeclItemOwnerProc[ii] >= 0) then Exit;
  if not (CaseEqual(uname, 'pylib') or CaseEqual(uname, 'pyeval') or
          CaseEqual(uname, 'promocore') or CaseEqual(uname, 'pypal')) then Exit;
  if CaseEqual(Procs[p].Name, 'PyCallKey1Lite') or CaseEqual(Procs[p].Name, 'pyvar_callv0Lite') then Exit;
  { What a CALL of it has to know is read off the body: whether the object it
    returns is the caller's, and whether it keeps one it is handed
    (ClassifyProcResultFresh, ClassifyParamStays). Without the first, `xs *= 2`
    freed the list it had just answered. And a short one may be put in line
    where it is called (TryRetainInlineBody). }
  if Procs[p].IsFunc and (Procs[p].RetType = tyClass) then Exit;
  scalar := Procs[p].IsFunc and (Procs[p].ParamCount <= 6) and InlineScalarTk(Procs[p].RetType);
  for n := 0 to Procs[p].ParamCount - 1 do
  begin
    if (Procs[p].Params[n].TypeKind = tyClass) and not Procs[p].Params[n].IsRef then Exit;
    if Procs[p].Params[n].IsRef or not InlineScalarTk(Procs[p].Params[n].TypeKind) then scalar := False;
  end;
  if scalar and (DeclItemEnd[ii] - DeclItemStart[ii] < 120) then Exit;
  { a `const x: T = v` of its own is stored as the program starts, by code that
    is compiled before the parked bodies are }
  br := 0;
  for n := DeclItemStart[ii] to DeclItemEnd[ii] - 1 do
    if Tokens[n].Kind = tkLParen then Inc(br)
    else if Tokens[n].Kind = tkRParen then Dec(br)
    else if (br = 0) and (Tokens[n].Kind = tkConst) then Exit;
  if (LazyUnits = 0) or (LazyUnitIdx[LazyUnits - 1] <> CurrentUnitIdx) then
  begin
    if LazyUnits >= LAZY_UNIT_MAX - 1 then Exit;   { the last row is the drain's own }
    LazyUnitIdx[LazyUnits] := CurrentUnitIdx;
    LazyUnitSrc[LazyUnits] := CurSrcBaseName;
    LazyUnitDir[LazyUnits] := CurUnitDir;
    DefImplSaveModes(MAX_DEFERRED_IMPLS + LazyUnits);
    Inc(LazyUnits);
  end;
  if LazyCount >= Length(LazyTok) then
  begin
    n := Length(LazyTok) * 2 + 1024;
    SetLength(LazyTok, n);
    SetLength(LazyProc, n);
    SetLength(LazyOfUnit, n);
  end;
  LazyTok[LazyCount] := DeclItemStart[ii];
  LazyProc[LazyCount] := p;
  LazyOfUnit[LazyCount] := LazyUnits - 1;
  Inc(LazyCount);
  Result := True;
end;

function ParseUnitImplSection(const uname: AnsiString; pendPtrMark: Integer): Boolean;
{ A unit's IMPLEMENTATION section, from wherever CurTok stands to its `end.`
  (which it leaves unconsumed, for the caller to Expect).

  IT IS A SEPARATE ROUTINE FOR ONE REASON: it has to be enterable TWICE, at two
  different token positions, in the same compile. The first entry is the
  ordinary one from ParseUnit. The second is the replay of a section that
  parked itself because its `uses` closed a cycle through another unit's
  interface -- see DrainDeferredImpls and the block comment in defs.inc. The
  loop below never knew where the section started, only where it ends, so
  re-entry at an arbitrary token needed no change to it.

  RETURNS True IF IT PARKED, which is not the same as failing: the section was
  read as far as its `uses` clause and nothing after it. The caller must then
  skip its DrainPendingPtrTargets, because the `^T` targets this section
  supplies have not been parsed yet -- the replay drains them, against the mark
  it is handed here.
  bug-p-a-unit-cycle-closed-through-an-implementation-uses-cannot-see-the-other-interface }
var
  doneImp, savedPass2Active, parked: Boolean;
  viaThird: Integer;
  savedBase, afterImpTok, ii, savedPass2BodyTok, sectionStartTok: Integer;
  savedCycleWait: Integer;
begin
  ParseUnitImplSection := False;
  { CycleWaitUnit IS A GLOBAL AND THIS ROUTINE RE-ENTERS ITSELF, so it has to be
    saved and restored like Pass2Active below. A `uses` clause here loads each
    named unit in turn, and loading one runs ITS implementation section through
    this same routine -- which clears CycleWaitUnit for its own clause. A unit
    named AFTER the one that closes the cycle therefore wiped the pending wait
    on the way past, the park never fired, and the section carried on into the
    pre-fix `undefined variable` on everything the other interface declares.

    ORDER-DEPENDENT, WHICH IS WHY FIVE REDUCTIONS MISSED IT: with the cycle unit
    LAST in the clause nothing follows it to do the clearing and the same four
    units compile. Measured 2026-09-11 on FPC's comphook.pas, whose
    implementation reads `uses cutils, systems, globals, comptty` -- `globals`
    closes the cycle and `comptty` (which has an implementation `uses` of its
    own) clears it one unit later. Probe at the park site: `cycleWait=-1` for
    comphook, immediately after `CYCSITE unit=comptty`.
    bug-p-a-unit-cycle-closed-through-an-implementation-uses-cannot-see-the-other-interface }
  savedCycleWait := CycleWaitUnit;
  { WHERE A PARK REWINDS TO, and it is the head of the section rather than the
    token after the `uses` clause. Restarting past the clause looks cheaper --
    no re-walked imports, no duplicate edge in the leak table -- and it is
    wrong in the one direction that is silent: anything declared BEFORE the
    clause has been recorded in DeclItem* by then, the park discards those
    entries with `DeclItemCount := savedBase`, and the replay starting after
    the clause never records them again. The bodies would simply not be
    emitted, with no diagnostic anywhere. Rewinding to the head can only
    produce a DUPLICATE, which is loud. FPC requires the clause to come first
    so neither case should arise -- which is exactly the reasoning that makes
    a silent failure mode worth not choosing.

    The replay is not a second park either: it runs only after the unit it was
    waiting on has completed its interface, so the clause it re-walks answers
    differently the second time. A third unit still open parks again, on that
    one, which is correct. }
  sectionStartTok := TokPos - 1;
  InInterface := False;
  { Everything registered from here to the unit's `end.` -- both the pre-scan
    below and the pass-2 body replay -- is private to this unit
    (bug-p-a-units-implementation-section-is-visible-to-its-importers). }
  InUnitImpl := True;

  { ===== Implementation pre-scan (pass 1) =====
    Same whole-section forward visibility as the program body, but scoped to this
    unit's implementation: an impl-private helper may be called before it is
    defined (and mutual recursion needs no `forward`). The unit's interface
    routines were already registered above, so this only adds the impl-only ones.
    Subroutine spans are recorded in a region of the shared DeclItem arrays based
    at the caller's DeclItemCount, so nested `uses` (which recurse into ParseUnit)
    stack cleanly and the enclosing program's spans are preserved. }
  savedBase := DeclItemCount;
  PreScanPass := True;
  doneImp := False;
  while (CurTok.Kind <> tkEOF) and not doneImp do
  begin
    if CurTok.Kind = tkEnd then
    begin
      { `end.` terminates the unit. Any OTHER top-level `end` in an
        implementation section is a routine body that closed one `end` too few
        -- the section has no other legitimate `end` -- and until 2026-09-04 a
        bare `Next` swallowed it, absorbing the evidence.

        THE CLASS WAS ASYMMETRIC, WHICH IS WHY ONLY HALF OF IT WAS EVER SEEN.
        One `end` too MANY lands the loop on the bare `.` and
        UnitSectionStrayToken errors -- but AT EOF, so the position is the
        file's last line rather than the defect's (measured on
        generics.collections.pas across three truncations: 4165 lines -> error
        at 4165, 4161 -> 4161, 2489 -> 2489). One too FEW produced no
        diagnostic at all and the unit compiled.

        Turned into an error only after the census its sibling
        (bug-p-stray-tokens-in-a-unit-declaration-section-are-silently-skipped)
        proved necessary: that arm's skip fired 1949 times across test/ and
        lib/rtl, every event a piece of an `operator` header, so erroring first
        would have stopped every operator-declaring RTL unit from compiling.
        This arm fires ZERO times across 2571 corpus sources under
        PXXDBG=p.strayend -- and the probe is proven live, not merely quiet: a
        unit with a spare top-level `end` reports one event, and compiled clean
        with no diagnostic before this.
        bug-p-a-stray-end-at-unit-implementation-top-level-is-silently-skipped }
      if (TokPos < TokCount) and (Tokens[TokPos].Kind = tkDot) then
        doneImp := True
      else
        Error('unexpected `end` at the top level of unit ' + uname
              + '''s implementation section: a routine body above it is short '
              + 'one `end`, and only `end.` ends the unit');
    end
    else
    begin
      case CurTok.Kind of
        tkUses:
        begin
          { THE PARKING SITE. CycleWaitUnit is cleared first so a stale answer
            from an earlier clause cannot park this one; ParseUsesUnitBody sets
            it only for an implementation-side cycle. }
          viaThird := UsesReachOpenUnit;
          CycleWaitUnit := viaThird;
          if viaThird < 0 then ParseUsesClause;
          if CycleWaitUnit >= 0 then
          begin
            { The rest of this section cannot be read yet -- the unit we are
              waiting on has not finished declaring what this section is about
              to reference. Park it AT THIS TOKEN (past the `uses` clause, so
              the replay does not re-record its edges), walk to `end.` so our
              caller's Expect(end)/Expect(dot) still balance, and hand back
              True: the caller must NOT drain its pending `^T` targets, because
              the declarations that supply them have not been parsed. }
            parked := DefImplPark(uname, CycleWaitUnit, pendPtrMark, sectionStartTok);
            CycleWaitUnit := -1;
            if parked and (viaThird >= 0) then
            begin
              { what it uses is still to come, and starts before it }
              DefImplInitAt[DefImplCount - 1] := -1;
              DefImplFiniAt[DefImplCount - 1] := -1;
            end;
            if (not parked) and (viaThird >= 0) then ParseUsesClause;
            if parked then
            begin
              SkipToUnitTerminator;
              DeclItemCount := savedBase;
              PreScanPass := False;
              ParseUnitImplSection := True;
              CycleWaitUnit := savedCycleWait;
              Exit;
            end;
          end;
        end;
        tkVar:      ParseVarSection;
        tkConst:    ParseConstSection(-1, 0, False);
        tkType:     ParseTypeSection;
        tkClass,
        tkProcedure,
        tkFunction:
        if IsGenericRoutineHeaderAhead then
          { The mode-Delphi generic-routine DEFINITION, in a unit's
            implementation -- same arm as `generic` below, reached without a
            keyword. feature-p-generic-routines-in-a-class-body-and-in-delphi-spelling }
          begin PreScanPass := False; ParseGenericFunctionDef; PreScanPass := True; end
        else if (CurTok.Kind = tkClass) and (Tokens[TokPos].Kind = tkIdent) and
                TokenCaseEqual(TokPos, 'operator') then
          { `class operator TPt.+ (...)`: emits its body in place, as in a program.
            bug-p-a-class-operators-body-is-refused-in-a-unit }
          begin PreScanPass := False; ParseOperatorDef; PreScanPass := True; end
        else
        begin
          if DeclItemCount >= MAX_DECL_ITEMS then Error('too many implementation declarations');
          DeclItemStart[DeclItemCount] := TokPos - 1;
          DeclItemOwnerProc[DeclItemCount] := -1;
          PreScanProc := -1;
          ParseSubroutine;
          DeclItemProc[DeclItemCount] := PreScanProc;
          if not GenericMethodBuffered then
          begin
            DeclItemEnd[DeclItemCount] := TokPos - 1;
            Inc(DeclItemCount);
          end;
        end;
        tkBegin:
        begin
          { Classic Turbo-Pascal `begin ... end.` unit initialization — same
            emission as `initialization` (it was parsed, accepted, and silently
            dropped: bug-unit-init-begin-form-not-executed). The body's closing
            `end.` doubles as the unit terminator; ParseInitializationSection
            stops AT that `end`, which the tkEnd/tkDot check above then sees. }
          Next;                       { consume 'begin' }
          PreScanPass := False;
          ParseInitializationSection(uname, False);
          PreScanPass := True;
        end;
        tkIdent:
          { constructor/destructor are identifiers in this dialect, not tokens;
            their method bodies live in the unit implementation just like
            procedure/function bodies. }
          if CaseEqual(CurTok.SVal, 'constructor') or CaseEqual(CurTok.SVal, 'destructor') then
          begin
            if DeclItemCount >= MAX_DECL_ITEMS then Error('too many implementation declarations');
            DeclItemStart[DeclItemCount] := TokPos - 1;
            DeclItemOwnerProc[DeclItemCount] := -1;
            DeclItemProc[DeclItemCount] := -1;
            ParseSubroutine;
            if not GenericMethodBuffered then
            begin
              DeclItemEnd[DeclItemCount] := TokPos - 1;
              Inc(DeclItemCount);
            end;
          end
          else if CaseEqual(CurTok.SVal, 'initialization') then
          begin
            { initialization emits its body in place; run it in full (not
              body-deferred) — all routines above are already registered. }
            Next;                       { consume 'initialization' }
            PreScanPass := False;
            ParseInitializationSection(uname, False);
            PreScanPass := True;
          end
          else if CaseEqual(CurTok.SVal, 'finalization') then
          begin
            { finalization emits its body in place, registered into FiniProcs;
              the exit chain runs them in reverse init order
              (bug-unit-finalization-not-executed). }
            Next;                       { consume 'finalization' }
            PreScanPass := False;
            ParseInitializationSection(uname, True);
            PreScanPass := True;
          end
          else if CaseEqual(CurTok.SVal, 'operator') then
          begin
            { operator defs rewrite the token stream and emit their body in
              place, like the top-level decl loop. Without this dispatch the
              `else Next` below silently skipped the whole definition, so no
              overload was registered and `a + b` on records fell through to
              a scalar binop (bug-unit-operator-def-silently-skipped). }
            PreScanPass := False;
            ParseOperatorDef;
            PreScanPass := True;
          end
          else if CaseEqual(CurTok.SVal, 'generic') then
          begin
            { `generic function F<T>(a: T): T; begin ... end;` -- the DEFINITION.
              Like an operator def it buffers its own tokens and specializes
              them in place, so it is parsed in full during the pre-scan rather
              than body-deferred.

              This is the third copy of the top-level declaration dispatcher
              (program decls, unit interface, unit implementation) and the arms
              had drifted: `generic` was handled at PROGRAM level only, so the
              identical declaration compiled in a program and was rejected in a
              unit. FPC 3.2.2 accepts both.
              bug-p-a-generic-function-cannot-be-declared-in-a-unit }
            PreScanPass := False;
            ParseGenericFunctionDef;
            PreScanPass := True;
          end
          else if CaseEqual(CurTok.SVal, 'threadvar') then
            ParseThreadVarSection
          else if CaseEqual(CurTok.SVal, 'resourcestring') then
            ParseConstSection(-1, 0, True)    { real storage: see the section parser }
          else
            UnitSectionStrayToken('implementation')
        else
          if PasSourceNow and (CurTok.Kind = tkProperty) then ParseUnitPropertySection
          else UnitSectionStrayToken('implementation');
      end;
    end;
  end;
  PreScanPass := False;
  { The unit's half of the same flush ParseProgram does -- see
    FlushPendingFuncSpecializations. Before afterImpTok is read, so the token it
    records is the one after the splice. }
  FlushPendingFuncSpecializations;
  afterImpTok := TokPos - 1;   { the unit's terminating `end` }

  { ===== Body pass (pass 2) =====
    Replay the recorded impl subroutines to emit their bodies, now that the whole
    implementation is visible. }
  savedPass2Active := Pass2Active;
  savedPass2BodyTok := Pass2BodyTok;
  Pass2BodyTok := afterImpTok;
  Pass2Active  := True;
  ii := savedBase;
  while ii < DeclItemCount do   { not a fixed `for`: a lifted nested routine appends fresh items mid-loop }
  begin
    if LazyPark(uname, ii) then begin Inc(ii); Continue; end;
    TokPos := DeclItemStart[ii];
    LiftedScopeCi := DeclItemOwnerCi[ii];
    LiftedScopeProc := DeclItemOwnerProc[ii];   { see the twin loop in ParseProgram }
    Next;
    ParseSubroutine;
    LiftedScopeProc := -1;
    Inc(ii);
  end;
  afterImpTok := Pass2BodyTok;   { kept in sync with pass-2 token edits }
  Pass2Active  := savedPass2Active;
  Pass2BodyTok := savedPass2BodyTok;
  CycleWaitUnit := savedCycleWait;
  TokPos := afterImpTok;
  Next;
  DeclItemCount := savedBase;
end;

procedure DrainDeferredImpls(unitIdx: Integer);
{ Replay every implementation section parked waiting on `unitIdx`, whose
  interface has just completed.

  CALLED AT THE `implementation` KEYWORD, which is the narrowest point that
  restores FPC's order: every interface complete before any implementation is
  parsed. Draining later (at the program's `uses`, say) would also work for
  visibility and would move every cyclic unit's initialization section past
  units that do not participate in the cycle; draining here keeps the
  implementation order the source already had.

  A REPLAY MAY PARK AGAIN, on a third unit whose interface is still open, and
  that is why the slot is marked done BEFORE the call rather than after: a
  fresh park appends a new slot with the new dependency, and the loop below --
  which re-reads DefImplCount each turn, deliberately, because the table grows
  under it -- will not spin on the old one. }
var
  k, savedReplaying: Integer;
  savedTokPos, savedUnitIdx, savedPendPtrDummy: Integer;
  savedCurTokKind: TTokenKind;
  savedCurTokSVal: AnsiString;
  savedCurTokIVal: Int64;
  savedCurTokLine: Integer;
  savedSrcBase, savedUnitDir: AnsiString;
  savedIface, savedImpl, savedPreScan: Boolean;
  savedCase, savedNested, savedDelphi: Boolean;
  savedPackRec, savedPackEnum, savedNCh: Integer;
  savedHMin, savedScoped, savedQCh, savedAssert, savedRCh, savedICh, savedIntf: Boolean;
begin
  if unitIdx < 0 then Exit;
  k := 0;
  while k < DefImplCount do
  begin
    if (not DefImplDone[k]) and (DefImplWaitOn[k] = unitIdx) then
    begin
      DefImplDone[k] := True;

      savedTokPos := TokPos;
      savedCurTokKind := CurTok.Kind;
      savedCurTokSVal := CurTok.SVal;
      savedCurTokIVal := CurTok.IVal;
      savedCurTokLine := CurTok.Line;
      savedUnitIdx := CurrentUnitIdx;
      savedSrcBase := CurSrcBaseName;
      savedUnitDir := CurUnitDir;
      savedIface := InInterface;
      savedImpl := InUnitImpl;
      savedPreScan := PreScanPass;
      savedCase := CaseSensitiveMode;
      savedNested := NestedComments;
      savedDelphi := DelphiMode;
      savedPackRec := PackRecordsVal;
      savedPackEnum := PackEnumVal;
      savedHMin := HMinusVal;
      savedScoped := ScopedEnumsVal;
      savedQCh := QChecksVal;
      savedAssert := AssertionsVal;
      savedRCh := RChecksVal;
      savedNCh := NChecksVal;
      savedICh := IChecksVal;
      savedIntf := InterfacesComMode;

      CurrentUnitIdx := DefImplUnitIdx[k];
      CurSrcBaseName := DefImplSrcBase[k];
      CurUnitDir := DefImplUnitDir[k];
      DefImplRestoreModes(k);
      TokPos := DefImplTokPos[k];
      Next;

      savedReplaying := DefImplReplaying;
      DefImplReplaying := k + 1;
      savedPendPtrDummy := DefImplPendPtr[k];
      if not ParseUnitImplSection(DefImplName[k], savedPendPtrDummy) then
        { the twin of ParseUnit's own call: the parked section's `^T` mark
          travelled with it, and this is where it finally gets answered }
        DrainPendingPtrTargets(savedPendPtrDummy);
      DefImplReplaying := savedReplaying;

      InterfacesComMode := savedIntf;
      IChecksVal := savedICh;
      NChecksVal := savedNCh;
      RChecksVal := savedRCh;
      AssertionsVal := savedAssert;
      QChecksVal := savedQCh;
      ScopedEnumsVal := savedScoped;
      HMinusVal := savedHMin;
      PackEnumVal := savedPackEnum;
      PackRecordsVal := savedPackRec;
      DelphiMode := savedDelphi;
      NestedComments := savedNested;
      CaseSensitiveMode := savedCase;
      PreScanPass := savedPreScan;
      InUnitImpl := savedImpl;
      InInterface := savedIface;
      CurUnitDir := savedUnitDir;
      CurSrcBaseName := savedSrcBase;
      CurrentUnitIdx := savedUnitIdx;
      TokPos := savedTokPos;
      CurTok.Kind := savedCurTokKind;
      CurTok.SVal := savedCurTokSVal;
      CurTok.IVal := savedCurTokIVal;
      CurTok.Line := savedCurTokLine;

      { The table grew or a slot was marked; rescan from the start so a section
        parked BY this replay on the same unit is not skipped. }
      k := 0;
    end
    else
      Inc(k);
  end;

  { COMPACT WHEN NOTHING IS OUTSTANDING. Slots are never reused otherwise, so
    the table would count every park a compile ever took rather than the ones
    live at once -- and a full table does not fail loudly, it declines to park
    and hands the unit back the original error. Resetting only when every slot
    is done keeps the never-replayed guard in compiler.pas honest: it has
    nothing left to report at that moment by construction. }
  if DefImplCount > 0 then
  begin
    for k := 0 to DefImplCount - 1 do
      if not DefImplDone[k] then Exit;
    DefImplCount := 0;
  end;
end;

{ The parked row of a runtime routine, or -1 }
function LazyRowOf(const nm: AnsiString): Integer;
var i: Integer;
begin
  Result := -1;
  for i := 0 to LazyCount - 1 do
    if (LazyProc[i] >= 0) and CaseEqual(Procs[LazyProc[i]].Name, nm) then Result := i;
end;

{ Compile the parked bodies that something names: a call, or a routine whose
  address is taken, and then what those bodies name. Rows firstProc.. of Procs
  and firstSym.. of Syms are the program's own. The runtime was read before
  them, so they lose their names here: a Python `def copy` is not what
  `Copy(s, 1, 2)` in pylib means. }
procedure LazyDrain(firstProc, firstSym: Integer);
var
  rowOf: array of Integer;
  pName, sName: array of AnsiString;
  mark, full0, full1, inits: Integer; held: Boolean;
  i, p, u, ii, calls, addrs, nProc, nSym, savedTokPos, savedUnitIdx, savedBase, savedP2Tok: Integer;
  savedKind: TTokenKind; savedSVal: AnsiString; savedIVal: Int64; savedLine: Integer;
  savedSrc, savedDir: AnsiString;
  savedIface, savedImpl, savedExpr, savedProg, savedP2: Boolean;
begin
  if isNilPy then PyDynNamesSettle;
  if LazyCount = 0 then Exit;
  nProc := ProcCount;
  nSym := SymCount;
  SetLength(rowOf, nProc);
  for i := 0 to nProc - 1 do rowOf[i] := -1;
  for i := 0 to LazyCount - 1 do rowOf[LazyProc[i]] := i;
  SetLength(pName, nProc);
  SetLength(sName, nSym);
  for i := firstProc to nProc - 1 do begin pName[i] := Procs[i].Name; Procs[i].Name := ''; end;
  for i := firstSym to nSym - 1 do begin sName[i] := Syms[i].Name; Syms[i].Name := ''; end;
  savedTokPos := TokPos;
  savedKind := CurTok.Kind;
  savedSVal := CurTok.SVal;
  savedIVal := CurTok.IVal;
  savedLine := CurTok.Line;
  savedUnitIdx := CurrentUnitIdx;
  savedSrc := CurSrcBaseName;
  savedDir := CurUnitDir;
  savedIface := InInterface;
  savedImpl := InUnitImpl;
  savedExpr := PyExprMode;
  savedProg := PyProgramMode;
  savedP2 := Pass2Active;
  savedP2Tok := Pass2BodyTok;
  DefImplSaveModes(MAX_DEFERRED_IMPLS + LAZY_UNIT_MAX - 1);
  InInterface := False;
  InUnitImpl := True;
  PyExprMode := False;
  PyProgramMode := False;
  Pass2Active := True;
  mark := LazyRowOf('PyEvalDispatchMark');
  full0 := LazyRowOf('PyCallKey1');
  full1 := LazyRowOf('pyvar_callv0');
  if mark >= 0 then mark := LazyProc[mark];
  if full0 >= 0 then full0 := LazyProc[full0];
  if full1 >= 0 then full1 := LazyProc[full1];
  held := mark >= 0;
  inits := PendingInitCount;
  calls := 0;
  addrs := 0;
  while True do
  begin
    if calls < CallFixCount then begin p := CallFix[calls].ProcIdx; Inc(calls); end
    else if addrs < ProcAddrFixCount then
    begin
      p := ProcAddrFix[addrs].ProcIdx;
      Inc(addrs);
      { DceCondRoots' rule: these two addresses are for callable values }
      if held and ((p = full0) or (p = full1)) then Continue;
    end
    else if held and (rowOf[mark] < 0) then
    begin
      { one can be made: go over the addresses again }
      held := False;
      addrs := 0;
      Continue;
    end
    else Break;
    if (p < 0) or (p >= nProc) then Continue;
    i := rowOf[p];
    if i < 0 then Continue;
    if PxxDbgEnabled('n.lazy') then writeln(StdErr, 'lazy: ', Procs[p].Name);
    rowOf[p] := -1;
    LazyProc[i] := -1;
    u := LazyOfUnit[i];
    CurrentUnitIdx := LazyUnitIdx[u];
    CurSrcBaseName := LazyUnitSrc[u];
    CurUnitDir := LazyUnitDir[u];
    DefImplRestoreModes(MAX_DEFERRED_IMPLS + u);
    { the routine, and those nested in it, which are appended as items }
    savedBase := DeclItemCount;
    TokPos := LazyTok[i];
    Next;
    ParseSubroutine;
    ii := savedBase;
    while ii < DeclItemCount do
    begin
      TokPos := DeclItemStart[ii];
      LiftedScopeCi := DeclItemOwnerCi[ii];
      LiftedScopeProc := DeclItemOwnerProc[ii];
      Next;
      ParseSubroutine;
      LiftedScopeProc := -1;
      Inc(ii);
    end;
    DeclItemCount := savedBase;
  end;
  if PendingInitCount <> inits then
    Error('internal: a runtime body compiled on demand has a value to store at the start of the program (see LazyPark)');
  { nothing makes one: the short forms take their place }
  if held then
    for i := 0 to ProcAddrFixCount - 1 do
    begin
      p := ProcAddrFix[i].ProcIdx;
      if ((p <> full0) and (p <> full1)) or (rowOf[p] < 0) then Continue;
      if p = full0 then ii := FindProc('PyCallKey1Lite') else ii := FindProc('pyvar_callv0Lite');
      ProcAddrFix[i].ProcIdx := ii;
      if DceReport then
        writeln(StdErr, 'dce: re-aimed @', Procs[p].Name, ' at ', Procs[ii].Name, ' (no callable value is made)');
    end;
  DefImplRestoreModes(MAX_DEFERRED_IMPLS + LAZY_UNIT_MAX - 1);
  Pass2Active := savedP2;
  Pass2BodyTok := savedP2Tok;
  PyProgramMode := savedProg;
  PyExprMode := savedExpr;
  InUnitImpl := savedImpl;
  InInterface := savedIface;
  CurUnitDir := savedDir;
  CurSrcBaseName := savedSrc;
  CurrentUnitIdx := savedUnitIdx;
  TokPos := savedTokPos;
  CurTok.Kind := savedKind;
  CurTok.SVal := savedSVal;
  CurTok.IVal := savedIVal;
  CurTok.Line := savedLine;
  for i := firstProc to nProc - 1 do Procs[i].Name := pName[i];
  for i := firstSym to nSym - 1 do Syms[i].Name := sName[i];
  LazyCount := 0;
end;

procedure ParseUnit;
var
  uname: AnsiString;
  savedInterface, savedUnitImpl, savedPreScan, implDeferred: Boolean;
  savedPendPtr: Integer;   { this unit's mark in the deferred `^T` list }
  myUnitIdx: Integer;      { …and its slot on the load stack, popped by identity }
begin
  savedPendPtr := PendPtrCount;
  { CurrentUnitIdx was set to this unit by the loader before it called us, so
    it is the identity to push. See defs.inc's UnitLoadIdx block. }
  myUnitIdx := CurrentUnitIdx;
  UnitLoadPush(myUnitIdx);
  { A used unit parses in its own normal (single-pass) mode: its interface is
    already forward-visible, so the enclosing program's pre-scan must not leak in
    and make ParseSubroutine skip the unit's bodies. }
  savedPreScan := PreScanPass;
  PreScanPass := False;
  Expect(tkUnit, 'unit');
  if CurTok.Kind <> tkIdent then Error('expected unit name');
  uname := ReadDottedUsesName;   { accept dotted `unit Posix.SysSocket;` headers }
  SetLength(UnitDeclIdx, Length(UnitDeclIdx) + 1);
  SetLength(UnitDeclName, Length(UnitDeclIdx));
  UnitDeclIdx[High(UnitDeclIdx)] := myUnitIdx;
  UnitDeclName[High(UnitDeclName)] := uname;
  { `unit X deprecated 'use Y instead';` -- FPC and Delphi both accept a hint
    directive on the unit declaration, and a DEPRECATED unit is exactly the kind
    a real codebase keeps around for compatibility, so refusing it means the
    unit cannot be compiled at all. Synapse's ssl_openssl.pas ends with one.
    Same soft-identifier run every other declaration site already skips; the
    directive is advisory, so parse-and-ignore is the whole behaviour.
    compat-pascal-unit-deprecated-hint-directive }
  SkipHintDirectives;
  Expect(tkSemicolon, ';');

  if CurTok.Kind <> tkIdent then Error('expected interface section');
  if not CaseEqual(CurTok.SVal, 'interface') then
    Error('expected interface section');
  Next;

  savedInterface := InInterface;
  savedUnitImpl := InUnitImpl;
  InInterface := True;
  { An enclosing unit may be mid-implementation when its `uses` recursed in
    here; this unit's INTERFACE is not private to it. Restored below with
    InInterface. }
  InUnitImpl := False;

  while (CurTok.Kind <> tkEOF) and not ((CurTok.Kind = tkIdent) and CaseEqual(CurTok.SVal, 'implementation')) do
  begin
    case CurTok.Kind of
      tkUses:     ParseUsesClause;
      tkVar:      ParseVarSection;
      tkConst:    ParseConstSection(-1, 0, False);
      tkType:     ParseTypeSection;
      tkClass,
      tkProcedure,
      tkFunction:
        if IsGenericRoutineHeaderAhead then
          { `function Add<T>(...);` in the INTERFACE -- the mode-Delphi spelling
            of the `generic` arm below, and a header with no body for the same
            reason. Consumed as a unit; the template is registered from the
            implementation side.
            feature-p-generic-routines-in-a-class-body-and-in-delphi-spelling }
          SkipDeclHeaderToSemicolon
        else
          ParseSubroutine;
      tkIdent:
        { `resourcestring` sections (FPC rtlconsts et al) register as plain
          string constants — pxx has no resource tables; the format-arg
          machinery lives in whoever consumes the string. }
        if CaseEqual(CurTok.SVal, 'threadvar') then ParseThreadVarSection
        else if CaseEqual(CurTok.SVal, 'resourcestring') then ParseConstSection(-1, 0, True)
        else if CaseEqual(CurTok.SVal, 'operator') then
          { An operator DECLARATION in the interface: a header with no body, and
            it REGISTERS. It used to be consumed and discarded, on the stated
            assumption that the implementation section's definition registers it
            "before any importer's body" -- true for every straight `uses`, and
            false under a CIRCULAR implementation-`uses`, where the second unit
            is compiled while the first one's implementation is still pending.
            The type resolved and only the operator was missing, so `c := a + b`
            in the other unit failed with `no operator overload found for record
            operands` (toperator1/2/3).

            ParseOperatorDef handles a bodiless header the same way this loop's
            tkFunction arm does -- it rewrites the header to a `function` and
            lets ParseSubroutine make a FORWARD -- which only became possible
            once the synthesised name became a scheme rather than a counter, so
            the header and the definition are one proc rather than two. See the
            name comment in ParseOperatorDef; registration is idempotent for the
            same reason.
            bug-p-an-operator-declared-in-a-unit-interface-is-not-registered-until-its-body-is-parsed }
          ParseOperatorDef
        else if CaseEqual(CurTok.SVal, 'generic') then
          { `generic function F<T>(a: T): T;` in the INTERFACE: a header with no
            body, exactly like the operator declaration above. The template is
            registered from the IMPLEMENTATION section's definition (which is
            parsed before any importer's body), so the header carries nothing
            this side needs -- consume it as a unit.

            Without this arm the header fell to UnitSectionStrayToken and the
            unit would not compile at all, while FPC 3.2.2 accepts it and runs.
            bug-p-a-generic-function-cannot-be-declared-in-a-unit }
          SkipDeclHeaderToSemicolon
        else
          UnitSectionStrayToken('interface')
      else
        if PasSourceNow and (CurTok.Kind = tkProperty) then ParseUnitPropertySection
        else UnitSectionStrayToken('interface');
    end;
  end;

  if CurTok.Kind = tkEOF then Error('expected implementation section');
  Next; { Skip 'implementation' }

  { ===== THIS UNIT'S INTERFACE IS COMPLETE AS OF THIS TOKEN =====
    Which is the whole event another unit's parked implementation was waiting
    for. Marked before the drain, so a section that asks about US while it
    replays gets the true answer. }
  UnitLoadMarkIfaceDone(myUnitIdx);
  DrainDeferredImpls(myUnitIdx);

  implDeferred := ParseUnitImplSection(uname, savedPendPtr);

  InInterface := savedInterface;
  InUnitImpl := savedUnitImpl;
  PreScanPass := savedPreScan;

  { Every `^T` this unit parked and nobody supplied. HERE, not at the program's
    end: a type declared in a unit reached only transitively is not visible from
    the program's scope, so the once-at-the-end version refused palsync's
    ordinary `PMutex = ^TMutex;` the moment it was reached through syncobjs
    rather than directly (393fe0184, reverted d11b8a1a9). Down to the mark taken
    on entry, so nested `uses` -- this procedure recurses -- each answer for
    their own rows in their own scope. }
  { …unless this unit PARKED its implementation: the declarations that answer
    these `^T` are in the section that has not been read yet, and the replay
    drains them against the same mark. Draining here would resolve nothing and
    would move the mark, so the replay would find an empty list. }
  if not implDeferred then
    DrainPendingPtrTargets(savedPendPtr);

  UnitLoadPop(myUnitIdx);

  Expect(tkEnd, 'end');
  Expect(tkDot, '.');
end;
