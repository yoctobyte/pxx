{ ===== inline_expand.inc — inline routine expansion (feature-inline-routines) =

  Carved out of parser.inc, byte-for-byte, by
  refactor-a-carve-out-plexer-pparser-so-p-owns-its-own-files.

  **Owned by Track A** (language-agnostic core), not by a frontend — and by the
  work-tag Track O, since this is a codegen-cost pass. It operates on the AST
  after parsing, so it serves every frontend; it lived in the Pascal parser's
  file only because Pascal was the seed.

  Included from compiler.pas at exactly the point it used to occupy, so include
  ORDER is unchanged — that is what makes the carve-out provable by the
  self-host fixedpoint rather than by reading it.

  Contents: deciding whether a routine body is simple enough to retain for
  inlining (expression bodies, single-assignment statement bodies, and if/else
  arms that reduce to a ternary), cloning it into the inline region with
  parameters substituted, and the -d diagnostics for what was retained. }

{ ===== Inline routine expansion (feature-inline-routines) =====
  v1: a leaf function whose body is a single `Result := E` over scalar-by-value
  params, E a whitelist of int/ordinal literals + param/global/const idents +
  arithmetic/logical operators. E is retained in the reserved AST region with
  param idents rewritten to AN_INLINE_PARAM placeholders; a direct call site
  clones it back with the placeholders bound to fresh arg temps (ir.inc). All
  gated OptLevel>=2, so -O0/-O1 stay byte-identical. }

{ Scalar int/ptr/ordinal test (parser-local; RegcallScalarType lives in the later
  ir_codegen.inc). Matches the residency notion of a register-sized scalar. }
function InlineScalarTk(tk: TTypeKind): Boolean;
begin
  InlineScalarTk :=
    (tk = tyInteger) or (tk = tyBoolean) or (tk = tyChar) or
    ((tk >= tyInt8) and (tk <= tyNativeUInt)) or (tk = tyPointer) or
    { Float leaves land behind -O3 first, per the Track O charter, so -O2 stays
      byte-identical until this has promise and Track T's proof. tyExtended is
      deliberately NOT here: it is 10-byte x87 with its own load/store path,
      not an SSE2 register scalar like the other two.
      feature-opt-inline-float-and-record-returning-leaves }
    ((OptLevel >= 3) and ((tk = tySingle) or (tk = tyDouble)));
end;

{ Is this a RECORD result the inliner may expand? (record half of
  feature-opt-inline-float-and-record-returning-leaves.)

  Separate from InlineScalarTk deliberately: that predicate also governs
  PARAMS and LOCALS, and widening it to tyRecord would admit record params and
  record locals in the same stroke -- neither of which the splice has been
  shown to handle, and both of which change what gets copied at every call
  site. One axis at a time.

  Requires a USER record (rec id at or above REC_UCLASS_BASE; the builtin recs
  are the compiler's own descriptors and are not the subject here), a field
  count within the cap, and every field a scalar the expansion can already
  carry. A field that is itself a record, an array or a managed type declines
  the whole routine: the temp copy would need ARC or a nested layout walk. }
function InlineRecResultOk(recId: Integer): Boolean;
var ci, i, base, cnt: Integer;
begin
  InlineRecResultOk := False;
  if OptLevel < 3 then Exit;                 { records land behind -O3 first }
  if recId < REC_UCLASS_BASE then Exit;
  ci := recId - REC_UCLASS_BASE;
  if (ci < 0) or (ci >= MAX_UCLASS) then Exit;
  cnt := UClsFCount[ci];
  if (cnt <= 0) or (cnt > MAX_INLINE_REC_FIELDS) then Exit;
  base := UClsFBase[ci];
  for i := base to base + cnt - 1 do
  begin
    { UFldArrLen is an ELEMENT COUNT and reads 1 for a plain scalar field, so
      testing it against 0 rejected every record. Dimensionality is the question
      being asked: ndims = 0 is not an array, DynDepth > 0 is a dynamic one. }
    if UFldArrNDims[i] <> 0 then Exit;
    if UFldArrLen[i] < 0 then Exit;          { -1 also marks dynamic }
    if UFldDynDepth[i] <> 0 then Exit;
    if UFldRec_[i] <> REC_NONE then Exit;    { nested record/class field }
    if not InlineScalarTk(IntToTypeKind(UFldTk[i])) then Exit;
  end;
  InlineRecResultOk := True;
end;

{ 0-based field index of the AN_FIELD node's name within recId, or -1. }
function InlineRecFieldIndex(recId, fieldNode: Integer): Integer;
var ci, gi: Integer; nm: AnsiString;
begin
  InlineRecFieldIndex := -1;
  if recId < REC_UCLASS_BASE then Exit;
  ci := recId - REC_UCLASS_BASE;
  nm := GetASTIdentName(fieldNode);
  gi := FindUField(ci, nm);
  if gi < 0 then Exit;
  gi := gi - UClsFBase[ci];
  if (gi < 0) or (gi >= MAX_INLINE_REC_FIELDS) then Exit;
  InlineRecFieldIndex := gi;
end;

{ Param index of symIdx within procIdx's params, or -1. }
function InlineParamIndexOf(procIdx, symIdx: Integer): Integer;
var i: Integer;
begin
  InlineParamIndexOf := -1;
  for i := 0 to Procs[procIdx].ParamCount - 1 do
    if Procs[procIdx].Params[i].SymIdx = symIdx then
    begin InlineParamIndexOf := i; Exit; end;
end;

{ Is E built only from inline-safe nodes (literals, params, scalar globals/consts,
  arithmetic/logical operators)? Rejects calls, indexing, fields and managed
  types, and any ident that is not allowed. Float (tySingle/tyDouble) is
  accepted from -O3 only -- see InlineScalarTk and the AN_FLOAT_LIT arm. `allowLocals` additionally permits a scalar
  callee local (slice 2b). `retSym` (>=0) is the Result symbol whose READ is
  forbidden (Result may only be an assignment target, never read — avoids the
  uninitialised-Result hazard). }
function InlineExprSimple(node, procIdx: Integer; allowLocals: Boolean; retSym: Integer;
                          allowResRead: Boolean): Boolean;
var idx, cpi2, argN, argCnt: Integer;
begin
  InlineExprSimple := False;
  if node < 0 then begin InlineExprSimple := True; Exit; end;  { absent child = ok }
  case ASTKind[node] of
    AN_INT_LIT:
      InlineExprSimple := True;
    AN_FIELD:
      { A RECORD Result's own field, read back -- `Result.Lo := b - (Result.Hi - a)`
        is the shape of every double-double kernel, so declining it would decline
        the routines this axis exists for. Allowed only once THAT FIELD is
        definitely assigned, which is the per-field form of the existing
        uninitialised-Result guard: reading Result.Lo before writing it would
        splice in the caller temp's stack garbage.
        Reachable only for a record result -- RetResRecId is REC_NONE for every
        scalar body, so this arm returns False there exactly as the absent arm
        did before.
        feature-opt-inline-float-and-record-returning-leaves }
      begin
        if RetResRecId = REC_NONE then Exit;
        idx := ASTLeft[node];
        if (idx < 0) or (ASTKind[idx] <> AN_IDENT) then Exit;
        if ASTIVal[idx] <> retSym then Exit;
        cpi2 := InlineRecFieldIndex(RetResRecId, node);
        if cpi2 < 0 then Exit;
        if not RetResFieldDef[cpi2] then Exit;
        InlineExprSimple := True;
      end;
    AN_FLOAT_LIT:
      { A float leaf without float literals is the rare one: minimax kernels and
        Horner loops are made of coefficients, so rejecting this node rejected
        most of what admitting tySingle/tyDouble was for -- `Mix := a * 0.5`
        declined while `Sq := x * x` inlined. Gated with the type predicate so
        -O2 stays byte-identical.
        feature-opt-inline-float-and-record-returning-leaves }
      InlineExprSimple := OptLevel >= 3;
    AN_IDENT:
      begin
        idx := ASTIVal[node];
        if (idx < 0) or (idx >= SymCount) then Exit;
        if idx = retSym then
        begin
          { Result-read: slice 2c allows it (Clamp-style guards) — the
            definite-assignment walker (InlineStmtRhsLocalsWritten) separately
            requires an unconditional prior write, so -O0's stack-garbage
            Result is never observable. Shapes 1/2a/2b keep the ban. }
          if not allowResRead then Exit;
          if not InlineScalarTk(Syms[idx].TypeKind) then Exit;
          InlineExprSimple := True;
          Exit;
        end;
        if Syms[idx].IsArray then Exit;
        if not InlineScalarTk(Syms[idx].TypeKind) then Exit;
        { A THREADVAR IS skGlobal AND IS NOT A GLOBAL. Refused here, above the
          kind dispatch, because the answer must not depend on which arm below
          would have claimed it: a threadvar is skGlobal today and the refusal
          has to survive it being anything else.

          WHY THE RETENTION DOOR AND NOT THE EXPANSION ONE: retention CLONES the
          reference into the permanent inline region, and at this moment that
          reference is still a plain AN_IDENT -- ThreadVarRewriteRange runs from
          CompileAST, which pasparser_proc.inc calls AFTER TryRetainInlineBody.
          So the clone is a plain global read of a symbol whose storage is not
          where the program keeps it, and the probe said so in one word:
          `RETAIN F shape=1 params=0 readsGlobal`. Both of the bug's symptoms
          came from that one clone -- a body retained before the first sweep was
          then rewritten with an address node from the VOLATILE arena, which is
          recycled per statement, and the call site read a stale node and
          faulted; a body retained after it was never swept and read the unused
          BSS slot, i.e. zero, silently.

          THIS IS A DECLINE, NOT A GAP TO APOLOGISE FOR, and it is also not the
          end state: the rewritten form (AN_DEREF of AN_TLSBASE) is a plain
          base+constant load and is perfectly inlinable. Retaining it means
          rewriting BEFORE retention and allocating the address node in the
          inline reserve, which is a change to the ordering this subsystem is
          built on and wants its own measurement. Until then a threadvar read
          costs a real call, which is what it cost at -O0 and -O1 all along.
          bug-a-a-threadvar-in-a-units-implementation-section-silently-reads-zero }
        if SymTlsOffset[idx] >= 0 then Exit;
        if InlineParamIndexOf(procIdx, idx) >= 0 then
          InlineExprSimple := True
        else if Syms[idx].Kind = skGlobal then
        begin
          { Recorded for the PXXDBG=a.inline probe only. A global is MUTABLE, so
            it LOOKS like the same hazard the arguments have — but it is not:
            arguments are placeholders SUBSTITUTED at each use, while the body's
            own global read is cloned in place and lowered in the body's own
            order, so nothing can move it across the body's inner call. Measured
            both ways (`Result := Load + g` and `Result := g + Load`, where Load
            writes g) at -O0/-O2/-O3: identical. Left visible in the probe
            because it is the first thing anyone will suspect. }
          InlineRetentionSawGlobal := True;
          InlineExprSimple := True;
        end
        else if Syms[idx].Kind = skConst then
          InlineExprSimple := True
        else if allowLocals and (Syms[idx].Kind = skLocal) then
          InlineExprSimple := True;
      end;
    AN_BINOP, AN_NEG, AN_NOT:
      InlineExprSimple := InlineExprSimple(ASTLeft[node], procIdx, allowLocals, retSym, allowResRead) and
                          InlineExprSimple(ASTRight[node], procIdx, allowLocals, retSym, allowResRead);
    AN_CALL:
      begin
        { Non-leaf slice (-O3): a direct call to a plain internal scalar
          function is an acceptable expression element. The retained body's
          inner call stays a REAL call after the splice (InliningActive
          blocks re-inlining) — the win is the removed OUTER frame. The
          InlineRetentionSawCall flag makes the splice temp-capture every
          argument: a direct-substituted pure arg would otherwise be re-read
          AFTER the inner call's side effects. }
        if OptLevel < 3 then Exit;
        if ASTRight[node] <> -1 then Exit;         { plain call shape only }
        cpi2 := ASTIVal[node];
        if (cpi2 < 0) or (cpi2 >= ProcCount) then Exit;
        if ProcExternal[cpi2] or ProcCdecl[cpi2] or ProcVariadic[cpi2] then Exit;
        if ProcIsGenerator[cpi2] or ProcIsStackless[cpi2] then Exit;
        if not Procs[cpi2].IsFunc then Exit;
        if not InlineScalarTk(Procs[cpi2].RetType) then Exit;
        argN := ASTLeft[node]; argCnt := 0;
        while argN <> -1 do
        begin
          if ASTKind[argN] <> AN_ARG then Exit;
          { the call may change what it gets by reference, and a constant argument
            stands for the parameter at each of its other uses.
            bug-a-an-inlined-routine-keeps-a-constant-argument-its-body-changed-by-reference }
          if (argCnt < Procs[cpi2].ParamCount) and Procs[cpi2].Params[argCnt].IsRef then Exit;
          if not InlineExprSimple(ASTLeft[argN], procIdx, allowLocals, retSym, allowResRead) then Exit;
          argN := ASTRight[argN];
          Inc(argCnt);
        end;
        if argCnt <> Procs[cpi2].ParamCount then Exit;
        InlineRetentionSawCall := True;
        InlineExprSimple := True;
      end;
  end;
end;

{ PXXDBG=a.inline — one line per routine whose body is RETAINED for inline
  expansion, with the two properties that make the non-leaf slice dangerous.
  Exists because an -O3 inline miscompile is otherwise invisible: the only
  evidence is a wrong value in an unrelated routine, and bisecting by flipping
  `OptLevel < 3` gates tells you which SLICE but never which ROUTINE.
  `shape` is 1 (Result := E), 2 (if/else ternary), 3 (straight-line body) or
  4 (straight-line RECORD body, per-field definite assignment). }
procedure DbgInlineRetained(procIdx, shape: Integer);
begin
  if not PxxDbgEnabled('a.inline') then Exit;
  Write('PXXDBG a.inline RETAIN ', Procs[procIdx].Name, ' shape=', shape,
        ' params=', Procs[procIdx].ParamCount);
  if InlineRetentionSawCall then Write(' hasCall');
  if InlineRetentionSawGlobal then Write(' readsGlobal');
  WriteLn;
end;

{ REACH instrument, measurement only (PXXDBG=a.inlinedecline): which statement
  kind stopped a body that had already passed the locals and Result checks.
  Exists to answer "would supporting shape X reach any real code" with a count
  instead of an opinion -- the Track O charter forbids inferring value from an
  opportunity census, and this is the same trap one level down, so read it as an
  UPPER BOUND on new candidates and nothing more. A body counted here cleared
  the local/Result gates but may still fail a LATER check once its statement kind
  is accepted, so the true reach is <= this number, never > it. }
procedure DbgInlineDeclinedStmt(procIdx, stmtKind: Integer);
begin
  if not PxxDbgEnabled('a.inlinedecline') then Exit;
  Write('PXXDBG a.inlinedecline ', Procs[procIdx].Name, ' stmtkind=', stmtKind);
  if stmtKind = AN_WHILE then Write(' (while)')
  else if stmtKind = AN_FOR then Write(' (for)')
  else if stmtKind = AN_REPEAT then Write(' (repeat)')
  else if stmtKind = AN_CASE then Write(' (case)');
  WriteLn;
end;

{ Alloc a node in the reserved low inline AST region [0..INLINE_AST_RESERVE);
  -1 when that fixed reserve is full (the caller then declines to inline). }
function AllocInlineNode(kind: Integer): Integer;
begin
  if InlineASTNext >= INLINE_AST_RESERVE then begin AllocInlineNode := -1; Exit; end;
  EnsureASTCapacity(INLINE_AST_RESERVE);
  ASTKind[InlineASTNext]     := kind;
  ASTIVal[InlineASTNext]     := 0;
  ASTSOffset[InlineASTNext]  := 0;
  ASTSLen[InlineASTNext]     := 0;
  ASTLeft[InlineASTNext]     := -1;
  ASTRight[InlineASTNext]    := -1;
  ASTTk[InlineASTNext]       := 0;
  ASTLiftedVar[InlineASTNext] := -1;
  ASTLine[InlineASTNext]     := 0;
  ASTFile[InlineASTNext]     := 1;
  AllocInlineNode := InlineASTNext;
  Inc(InlineASTNext);
end;

{ Deep-copy E into the reserved region, rewriting each param ident into an
  AN_INLINE_PARAM placeholder (IVal = param index). -1 on overflow (caller bails). }
function RetLocalIndexOf(sym: Integer): Integer;
var j: Integer;
begin
  RetLocalIndexOf := -1;
  for j := 0 to RetLocalCnt - 1 do
    if RetLocalSym[j] = sym then begin RetLocalIndexOf := j; Exit; end;
end;

function CloneToInlineRegion(node, procIdx: Integer): Integer;
var r, pidx, lidx: Integer;
begin
  if node < 0 then begin CloneToInlineRegion := -1; Exit; end;
  if ASTKind[node] = AN_IDENT then
  begin
    pidx := InlineParamIndexOf(procIdx, ASTIVal[node]);
    if pidx >= 0 then
    begin
      r := AllocInlineNode(AN_INLINE_PARAM);
      if r < 0 then begin CloneToInlineRegion := -1; Exit; end;
      ASTIVal[r] := pidx;
      ASTTk[r]   := ASTTk[node];
      CloneToInlineRegion := r;
      Exit;
    end;
    { slice 2b: Result and local placeholders (Ret* context set by the caller). }
    if (RetResSym >= 0) and (ASTIVal[node] = RetResSym) then
    begin
      r := AllocInlineNode(AN_INLINE_RESULT);
      if r < 0 then begin CloneToInlineRegion := -1; Exit; end;
      ASTTk[r] := ASTTk[node];
      CloneToInlineRegion := r;
      Exit;
    end;
    lidx := RetLocalIndexOf(ASTIVal[node]);
    if lidx >= 0 then
    begin
      r := AllocInlineNode(AN_INLINE_LOCAL);
      if r < 0 then begin CloneToInlineRegion := -1; Exit; end;
      ASTIVal[r] := lidx;
      ASTTk[r]   := ASTTk[node];
      CloneToInlineRegion := r;
      Exit;
    end;
  end;
  r := AllocInlineNode(ASTKind[node]);
  if r < 0 then begin CloneToInlineRegion := -1; Exit; end;
  ASTIVal[r]    := ASTIVal[node];
  ASTSOffset[r] := ASTSOffset[node];
  ASTSLen[r]    := ASTSLen[node];
  ASTTk[r]      := ASTTk[node];
  { A payload slot is COPIED, never cloned -- ast_arena.inc's overload table. }
  if not ASTLeftIsChild(node) then
    ASTLeft[r] := ASTLeft[node]
  else if ASTLeft[node] >= 0 then
  begin
    ASTLeft[r] := CloneToInlineRegion(ASTLeft[node], procIdx);
    if ASTLeft[r] < 0 then begin CloneToInlineRegion := -1; Exit; end;
  end;
  if not ASTRightIsChild(node) then
    ASTRight[r] := ASTRight[node]
  else if ASTRight[node] >= 0 then
  begin
    ASTRight[r] := CloneToInlineRegion(ASTRight[node], procIdx);
    if ASTRight[r] < 0 then begin CloneToInlineRegion := -1; Exit; end;
  end;
  CloneToInlineRegion := r;
end;

{ Build a retained AN_TERNARY(cond ? thenE : elseE) in the inline region from
  three source expressions, rewriting param idents to placeholders. -1 on
  overflow. Used to inline an `if c then Result:=A else Result:=B` one-liner as a
  value-bearing conditional (slice 2a). }
function BuildInlineTernary(cond, thenE, elseE, procIdx, retTk: Integer): Integer;
var t, pair, cc, aa, bb: Integer;
begin
  BuildInlineTernary := -1;
  cc := CloneToInlineRegion(cond, procIdx);   if cc < 0 then Exit;
  aa := CloneToInlineRegion(thenE, procIdx);  if aa < 0 then Exit;
  bb := CloneToInlineRegion(elseE, procIdx);  if bb < 0 then Exit;
  pair := AllocInlineNode(AN_PAIR);           if pair < 0 then Exit;
  ASTLeft[pair] := aa; ASTRight[pair] := bb;
  t := AllocInlineNode(AN_TERNARY);           if t < 0 then Exit;
  ASTLeft[t] := cc; ASTRight[t] := pair; ASTTk[t] := retTk;
  BuildInlineTernary := t;
end;

{ Walk a shape-3 RHS expression; every callee-local read (RetLocal map) must
  already be marked written in InlineWrittenLocal, and a Result read requires
  InlineResultDef (slice 2c) — the DEFINITE (all-paths) assignment guard. }
function InlineStmtRhsLocalsWritten(node: Integer): Boolean;
var lidx: Integer;
begin
  InlineStmtRhsLocalsWritten := False;
  if node < 0 then begin InlineStmtRhsLocalsWritten := True; Exit; end;
  { A record Result's field read, answered PER FIELD and without recursing into
    the base ident. Recursing would reach the bare Result and demand
    InlineResultDef, which a field-wise body never sets -- so every kernel that
    reads back a field it just wrote (`Result.Lo := b - (Result.Hi - a)`, i.e.
    all of them) declined here even after the node-class guard accepted it.
    This mirrors the AN_FIELD arm in InlineExprSimple deliberately: the two
    guards answer different questions (node class vs read-before-write) and the
    scalar path already states its Result rule in both.
    feature-opt-inline-float-and-record-returning-leaves }
  if (ASTKind[node] = AN_FIELD) and (RetResRecId <> REC_NONE) and (RetResSym >= 0) then
  begin
    lidx := ASTLeft[node];
    if (lidx >= 0) and (ASTKind[lidx] = AN_IDENT) and (ASTIVal[lidx] = RetResSym) then
    begin
      lidx := InlineRecFieldIndex(RetResRecId, node);
      if (lidx < 0) or (not RetResFieldDef[lidx]) then Exit;
      InlineStmtRhsLocalsWritten := True;
      Exit;
    end;
  end;
  if ASTKind[node] = AN_IDENT then
  begin
    if (RetResSym >= 0) and (ASTIVal[node] = RetResSym) then
    begin
      if not InlineResultDef then Exit;
      InlineStmtRhsLocalsWritten := True;
      Exit;
    end;
    lidx := RetLocalIndexOf(ASTIVal[node]);
    if (lidx >= 0) and (not InlineWrittenLocal[lidx]) then Exit;
    InlineStmtRhsLocalsWritten := True;
    Exit;
  end;
  { -1 for a payload slot, and the node<0 base case answers True -- the
    identity for `and`, so a payload contributes nothing either way. }
  InlineStmtRhsLocalsWritten := InlineStmtRhsLocalsWritten(ASTChildLeft(node)) and
                                InlineStmtRhsLocalsWritten(ASTChildRight(node));
end;

{ Slice 2c: validate one if-arm — a single statement or an AN_SEQ chain of
  statements, each `local := E` / `Result := E` (E over the same simple-expr
  class, reads gated by definite-at-if-entry OR written-earlier-in-THIS-arm)
  or a NESTED if (recursing through InlineIfValidate with the same
  save/validate/merge dataflow). Mutates InlineWrittenLocal/InlineResultDef
  in place (the caller saved the entry state and merges/restores).
  False = the whole retention declines. }
function InlineArmValidate(armNode, procIdx, retSym: Integer): Boolean; forward;

function InlineIfValidate(ifNode, procIdx, retSym: Integer): Boolean;
var condN, pairN, thenA, elseA, j: Integer;
    savedW, thenW: array[0..MAX_INLINE_LOCALS-1] of Boolean;
    savedR, thenR: Boolean;
begin
  InlineIfValidate := False;
  condN := ASTLeft[ifNode];
  pairN := ASTRight[ifNode];
  if (pairN < 0) or (ASTKind[pairN] <> AN_PAIR) then Exit;
  thenA := ASTLeft[pairN];
  elseA := ASTRight[pairN];
  if thenA < 0 then Exit;
  if not InlineExprSimple(condN, procIdx, True, retSym, True) then Exit;
  if not InlineStmtRhsLocalsWritten(condN) then Exit;
  { entry state }
  for j := 0 to RetLocalCnt - 1 do savedW[j] := InlineWrittenLocal[j];
  savedR := InlineResultDef;
  { then-arm (reads may use entry-definite ∪ own earlier writes) }
  if not InlineArmValidate(thenA, procIdx, retSym) then Exit;
  for j := 0 to RetLocalCnt - 1 do thenW[j] := InlineWrittenLocal[j];
  thenR := InlineResultDef;
  { back to entry for the else-arm }
  for j := 0 to RetLocalCnt - 1 do InlineWrittenLocal[j] := savedW[j];
  InlineResultDef := savedR;
  if elseA >= 0 then
  begin
    if not InlineArmValidate(elseA, procIdx, retSym) then Exit;
    { merge: definite after the if = entry ∪ (then ∩ else) }
    for j := 0 to RetLocalCnt - 1 do
      InlineWrittenLocal[j] := savedW[j] or (thenW[j] and InlineWrittenLocal[j]);
    InlineResultDef := savedR or (thenR and InlineResultDef);
  end;
  { no else: definite stays the entry state (already restored) }
  InlineIfValidate := True;
end;

function InlineArmValidate(armNode, procIdx, retSym: Integer): Boolean;
var stmtN, lhsN, rhsN, lidx: Integer;
begin
  InlineArmValidate := False;
  { normalize: a bare assign, a nested if, or a chain }
  if armNode < 0 then Exit;
  if ASTKind[armNode] = AN_ASSIGN then
  begin
    lhsN := ASTLeft[armNode];
    rhsN := ASTRight[armNode];
    if (lhsN < 0) or (ASTKind[lhsN] <> AN_IDENT) then Exit;
    if not InlineExprSimple(rhsN, procIdx, True, retSym, True) then Exit;
    if not InlineStmtRhsLocalsWritten(rhsN) then Exit;
    if ASTIVal[lhsN] = retSym then
      InlineResultDef := True
    else
    begin
      lidx := RetLocalIndexOf(ASTIVal[lhsN]);
      if lidx < 0 then Exit;
      InlineWrittenLocal[lidx] := True;
    end;
    InlineArmValidate := True;
    Exit;
  end;
  if ASTKind[armNode] = AN_IF then
  begin
    InlineArmValidate := InlineIfValidate(armNode, procIdx, retSym);
    Exit;
  end;
  if ASTKind[armNode] <> AN_SEQ then Exit;
  stmtN := armNode;
  while stmtN <> -1 do
  begin
    if ASTKind[stmtN] <> AN_SEQ then Exit;
    if not InlineArmValidate(ASTLeft[stmtN], procIdx, retSym) then Exit;
    stmtN := ASTRight[stmtN];
  end;
  InlineArmValidate := True;
end;

{ Slice 2b (-O2) + 2c (-O3): retain a multi-statement body — an AN_SEQ chain
  where every statement is `local := E` / `Result := E`, or (2c, OptLevel>=3)
  an `if C then <assigns> [else <assigns>]` whose arms are single assigns or
  straight-line assign chains. E over params / scalar globals-consts /
  DEFINITELY-written locals / DEFINITELY-written Result (the Clamp shape).
  Definite = assigned on ALL paths: an arm's writes only survive the merge
  when BOTH arms (with an else present) performed them; Result must be
  definite at the end. All locals scalar ordinal. Retains the whole chain
  with param/local/Result idents rewritten to placeholders. }
{ A bare procedure-call STATEMENT in an inline body (-O3). The expression arm
  of InlineExprSimple already accepts a call in VALUE position; this is the same
  call in statement position, which the AN_SEQ walker rejected outright and which
  blocks 67 distinct functions across the example corpus + compiler.pas -- more
  than `for`, second only to `while`
  (feature-opt-inline-bodies-with-a-statement-level-call).

  WHY IT NEEDS NO NEW DATAFLOW, which is the whole reason it is cheaper than the
  loop slices: a statement call is straight-line and ALWAYS executes, so
  definite-assignment state passes through it unchanged. A loop body may run zero
  times and does not.

  NO EXPLICITLY BY-REF PARAMETER IS ALLOWED, and this is the guard that matters.
  A `var`/`out` argument lets the callee WRITE a caller local, which the retention
  dataflow models as untouched -- it would read as definitely-assigned when the
  callee had in fact assigned it, or worse, a local the analysis believes it owns
  would change under a placeholder. Rejecting the whole callee is conservative
  and cheap; nothing here tries to prove which argument aliases what.
  `const` is included in ProcParamExplicitByRef, so a const record param declines
  too. That costs reach and is the right trade until someone measures it.

  The callee's own side effects are ordered by InlineRetentionSawCall, which
  forces the splice to temp-capture EVERY argument -- the same rule non-leaf
  slice 1 established and fuzzed. }
function InlineStmtCallOk(callNode, procIdx, retSym: Integer): Boolean;
var cpi2, argN, argCnt, i: Integer;
begin
  InlineStmtCallOk := False;
  if OptLevel < 3 then Exit;
  if callNode < 0 then Exit;
  if ASTKind[callNode] <> AN_CALL then Exit;
  if ASTRight[callNode] <> -1 then Exit;        { plain call shape only }
  cpi2 := ASTIVal[callNode];
  if (cpi2 < 0) or (cpi2 >= ProcCount) then Exit;
  if ProcExternal[cpi2] or ProcCdecl[cpi2] or ProcVariadic[cpi2] then Exit;
  if ProcIsGenerator[cpi2] or ProcIsStackless[cpi2] then Exit;
  { A function called as a statement discards its result; that is fine for a
    scalar, but an aggregate return travels through a hidden destination pointer
    and is not worth the complexity here. }
  if Procs[cpi2].IsFunc and (not InlineScalarTk(Procs[cpi2].RetType)) then Exit;
  for i := 0 to Procs[cpi2].ParamCount - 1 do
    if ProcParamExplicitByRef[cpi2 * MAX_PROC_PARAMS + i] then Exit;
  argN := ASTLeft[callNode]; argCnt := 0;
  while argN <> -1 do
  begin
    if ASTKind[argN] <> AN_ARG then Exit;
    if not InlineExprSimple(ASTLeft[argN], procIdx, True, retSym, True) then Exit;
    argN := ASTRight[argN];
    Inc(argCnt);
  end;
  if argCnt <> Procs[cpi2].ParamCount then Exit;
  InlineRetentionSawCall := True;
  InlineStmtCallOk := True;
end;

procedure TryRetainInlineStmtBody(procIdx, bodyNode, retSym: Integer);
var i, j, seqN, stmtN, startNext, cloned: Integer;
begin
  if OptLevel < 2 then Exit;                 { -O2 (promoted from -O3 once proven) }
  { Enumerate scalar callee locals (excluding Result) → the Ret* placeholder map. }
  RetLocalCnt := 0;
  for i := Procs[procIdx].ScopeBase to SymCount - 1 do
  begin
    if Syms[i].Kind <> skLocal then Continue;
    if i = retSym then Continue;
    if Syms[i].IsArray then Exit;
    if not InlineScalarTk(Syms[i].TypeKind) then Exit;
    if RetLocalCnt >= MAX_INLINE_LOCALS then Exit;
    RetLocalSym[RetLocalCnt] := i;
    Inc(RetLocalCnt);
  end;
  RetResSym := retSym;
  { Validate the chain (definite-assignment dataflow). }
  for j := 0 to RetLocalCnt - 1 do InlineWrittenLocal[j] := False;
  InlineResultDef := False;
  seqN := bodyNode;
  while seqN <> -1 do
  begin
    if ASTKind[seqN] <> AN_SEQ then Exit;
    stmtN := ASTLeft[seqN];
    if stmtN < 0 then Exit;
    if ASTKind[stmtN] = AN_ASSIGN then
    begin
      { top-level assign: same checks as an arm statement, updates definite. }
      if not InlineArmValidate(stmtN, procIdx, retSym) then Exit;
    end
    else if ASTKind[stmtN] = AN_IF then
    begin
      if OptLevel < 3 then Exit;             { 2c lands behind -O3 first }
      if not InlineIfValidate(stmtN, procIdx, retSym) then Exit;
    end
    else if ASTKind[stmtN] = AN_CALL then
    begin
      if not InlineStmtCallOk(stmtN, procIdx, retSym) then
      begin
        DbgInlineDeclinedStmt(procIdx, ASTKind[stmtN]);
        Exit;
      end;
    end
    else
    begin
      DbgInlineDeclinedStmt(procIdx, ASTKind[stmtN]);
      Exit;
    end;
    seqN := ASTRight[seqN];
  end;
  if not InlineResultDef then Exit;          { Result assigned on ALL paths }
  { Retain the whole chain. }
  startNext := InlineASTNext;
  if InlineASTNext + 256 >= INLINE_AST_RESERVE then Exit;
  cloned := CloneToInlineRegion(bodyNode, procIdx);
  if cloned < 0 then begin InlineASTNext := startNext; Exit; end;
  if InlineASTNext - startNext > 256 then begin InlineASTNext := startNext; Exit; end;
  DbgInlineRetained(procIdx, 3);
  InlineBodyRoot[procIdx]   := cloned;
  InlineBodyIsStmt[procIdx] := True;
  InlineBodyHasCall[procIdx] := InlineRetentionSawCall;
  InlineParamCnt[procIdx]   := Procs[procIdx].ParamCount;
  InlineLocalCnt[procIdx]   := RetLocalCnt;
  for j := 0 to RetLocalCnt - 1 do
    InlineLocalTk[procIdx*MAX_INLINE_LOCALS + j] := Ord(Syms[RetLocalSym[j]].TypeKind);
end;

{ RECORD-result retention: a STRAIGHT-LINE chain whose statements are
  `Result.Field := E` or `local := E`, E over params / scalar globals-consts /
  written locals / already-written Result fields.

  Straight-line only, deliberately. A record inside an AN_IF would need
  InlineIfValidate's save/merge to carry a per-FIELD vector rather than one
  Boolean, and the kernels this axis exists for (DdFast2Sum, Dd2Sum, Dd2Prod)
  are all straight-line. Branching record bodies decline and stay real calls.

  EVERY field must be definite at the end. A field nobody wrote would leave the
  caller's record temp holding stack garbage in that field -- the same hazard as
  an unassigned scalar Result, one slot at a time, and it fails SILENTLY because
  the other fields look right.
  feature-opt-inline-float-and-record-returning-leaves }
procedure TryRetainInlineRecBody(procIdx, bodyNode, retSym: Integer);
var i, j, seqN, stmtN, lhs, rhs, fi, startNext, cloned: Integer;
begin
  if OptLevel < 3 then Exit;
  { Scalar callee locals (excluding Result) -> the placeholder map. }
  RetLocalCnt := 0;
  for i := Procs[procIdx].ScopeBase to SymCount - 1 do
  begin
    if Syms[i].Kind <> skLocal then Continue;
    if i = retSym then Continue;
    if Syms[i].IsArray then Exit;
    if not InlineScalarTk(Syms[i].TypeKind) then Exit;
    if RetLocalCnt >= MAX_INLINE_LOCALS then Exit;
    RetLocalSym[RetLocalCnt] := i;
    Inc(RetLocalCnt);
  end;
  RetResSym := retSym;
  for j := 0 to RetLocalCnt - 1 do InlineWrittenLocal[j] := False;
  for j := 0 to MAX_INLINE_REC_FIELDS - 1 do RetResFieldDef[j] := False;
  InlineResultDef := False;
  seqN := bodyNode;
  while seqN <> -1 do
  begin
    if ASTKind[seqN] <> AN_SEQ then Exit;
    stmtN := ASTLeft[seqN];
    if stmtN < 0 then Exit;
    if ASTKind[stmtN] <> AN_ASSIGN then Exit;   { straight-line assigns only }
    lhs := ASTLeft[stmtN];
    rhs := ASTRight[stmtN];
    if (lhs < 0) or (rhs < 0) then Exit;
    if not InlineExprSimple(rhs, procIdx, True, retSym, False) then Exit;
    if not InlineStmtRhsLocalsWritten(rhs) then Exit;
    if ASTKind[lhs] = AN_FIELD then
    begin
      { Result.Field := E }
      i := ASTLeft[lhs];
      if (i < 0) or (ASTKind[i] <> AN_IDENT) or (ASTIVal[i] <> retSym) then Exit;
      fi := InlineRecFieldIndex(RetResRecId, lhs);
      if fi < 0 then Exit;
      RetResFieldDef[fi] := True;
    end
    else if ASTKind[lhs] = AN_IDENT then
    begin
      { local := E. A bare `Result := E` declines: assigning the whole record
        is a different shape (a record COPY, not a field write) and nothing in
        the target set needs it. }
      j := RetLocalIndexOf(ASTIVal[lhs]);
      if j < 0 then Exit;
      InlineWrittenLocal[j] := True;
    end
    else Exit;
    seqN := ASTRight[seqN];
  end;
  { every field written, or the temp carries garbage in the rest }
  for j := 0 to RetResFieldCnt - 1 do
    if not RetResFieldDef[j] then Exit;
  startNext := InlineASTNext;
  if InlineASTNext + 256 >= INLINE_AST_RESERVE then Exit;
  cloned := CloneToInlineRegion(bodyNode, procIdx);
  if cloned < 0 then begin InlineASTNext := startNext; Exit; end;
  if InlineASTNext - startNext > 256 then begin InlineASTNext := startNext; Exit; end;
  DbgInlineRetained(procIdx, 4);
  InlineBodyRoot[procIdx]   := cloned;
  InlineBodyIsStmt[procIdx] := True;
  InlineBodyHasCall[procIdx] := InlineRetentionSawCall;
  InlineParamCnt[procIdx]   := Procs[procIdx].ParamCount;
  InlineLocalCnt[procIdx]   := RetLocalCnt;
  for j := 0 to RetLocalCnt - 1 do
    InlineLocalTk[procIdx*MAX_INLINE_LOCALS + j] := Ord(Syms[RetLocalSym[j]].TypeKind);
end;

{ If bodyNode is an inline-eligible function body, retain it. Handles: pure-
  expression `Result := E`, `if c then Result:=A else Result:=B` (AN_TERNARY),
  and (slice 2b, -O3) a straight-line multi-statement body. Called at the
  definition, after the body AST is parsed. OptLevel>=2 only. }
procedure TryRetainInlineBody(procIdx, bodyNode: Integer);
var seqNode, stmt, lhs, rhs, i, startNext, retSym: Integer;
    pair, thenA, elseA, condN, aE, bE: Integer;
begin
  if OptLevel < 2 then Exit;
  if procIdx < 0 then Exit;
  InlineRetentionSawCall := False;   { non-leaf slice: set by InlineExprSimple on any accepted AN_CALL }
  InlineRetentionSawGlobal := False; { ...and on any accepted GLOBAL read — diagnostic only, see InlineExprSimple }
  if not Procs[procIdx].IsFunc then Exit;
  if ProcExternal[procIdx] or ProcCdecl[procIdx] or ProcVariadic[procIdx] then Exit;
  if ProcIsGenerator[procIdx] or ProcIsStackless[procIdx] then Exit;
  if Procs[procIdx].ParamCount > 6 then Exit;
  { Result must be a scalar, or (record half, -O3) a small all-scalar record.
    RetResRecId is the flag the rest of the retention reads, and it is reset on
    EVERY entry: it is a global, and a stale record id left over from the
    previous routine would let a scalar body's AN_FIELD read validate against
    another record's layout. }
  RetResRecId := REC_NONE;
  RetResFieldCnt := 0;
  retSym := Procs[procIdx].RetSymIdx;
  if retSym < 0 then Exit;
  if (Syms[retSym].TypeKind = tyRecord) and (not Syms[retSym].IsArray) and
     InlineRecResultOk(SymTR[retSym].RecId) then
  begin
    RetResRecId := SymTR[retSym].RecId;
    RetResFieldCnt := UClsFCount[RetResRecId - REC_UCLASS_BASE];
  end
  else if not InlineScalarTk(Syms[retSym].TypeKind) then Exit;
  { Every param scalar, by value. }
  for i := 0 to Procs[procIdx].ParamCount - 1 do
  begin
    if Procs[procIdx].Params[i].IsRef or Procs[procIdx].Params[i].IsArray then Exit;
    if not InlineScalarTk(Procs[procIdx].Params[i].TypeKind) then Exit;
  end;
  { An `absolute` overlay anywhere in this routine's scope makes the body
    un-retainable, because retention REPLACES storage: params and locals become
    placeholders that the expansion re-materialises in the CALLER's frame, one
    fresh slot per symbol. Two symbols that shared one slot in the callee get two
    slots in the caller, and the alias -- the whole point of the declaration --
    is gone. Measured: `function F(v: Integer): Integer; var w: Byte absolute v;
    begin w := 5; F := v; end` inlined into two different globals, the write to
    `w` landing four bytes past the value that was then read back.

    Refused wholesale rather than per-shape: the overlay is invisible in the AST
    (it is a fact about the symbol table, not about any node), so every shape
    validator would have to learn the same check.
    bug-a-an-absolute-overlay-of-a-by-value-parameter-is-lost }
  for i := Procs[procIdx].ScopeBase to SymCount - 1 do
    { a Currency rounds what it takes, and the slots here carry no identity }
    if SymAbsAliased[i] or (Syms[i].TypeKind = tyCurrency) then Exit;
  if Procs[procIdx].RetType = tyCurrency then Exit;
  { Body shape: ParseBlockAST returns an AN_SEQ chain. Shapes 1 & 2a are a single
    statement (Right=-1); shape 3 (slice 2b, -O3) is a straight-line multi-
    statement chain. The Ret* context defaults to neutral so shapes 1/2a never
    emit local/Result placeholders. }
  if bodyNode < 0 then Exit;
  if ASTKind[bodyNode] <> AN_SEQ then Exit;
  if RetResRecId <> REC_NONE then
  begin
    { A record result has its own straight-line validator; the shape 1/2a/3
      dispatch below is written entirely around a scalar Result ident. }
    TryRetainInlineRecBody(procIdx, bodyNode, retSym);
    Exit;
  end;
  RetLocalCnt := 0;
  RetResSym := -1;
  seqNode := bodyNode;
  stmt := ASTLeft[seqNode];
  if stmt < 0 then Exit;

  if (ASTRight[seqNode] = -1) and (ASTKind[stmt] = AN_ASSIGN) then
  begin
    { Shape 1: `Result := E`. }
    lhs := ASTLeft[stmt];
    rhs := ASTRight[stmt];
    if (lhs < 0) or (ASTKind[lhs] <> AN_IDENT) or (ASTIVal[lhs] <> retSym) then Exit;
    { A NARROWING assignment cannot use this shape, because this shape RETAINS
      THE RHS AND DROPS THE ASSIGNMENT: it stores nothing, and the narrowing to
      the declared result type lived in that store. `function F(a: Int64):
      Integer; begin F := a; end` returned the full 64 bits at -O2 —
      F(4294967299) printed 4294967299 where FPC prints 3 — while the SAME
      function with any second statement was right, because that is shape 3,
      which allocates a properly typed Result temp and stores through it. So
      hand the narrowing cases to shape 3 rather than teaching this one to
      narrow: the store is the mechanism that already narrows correctly, and a
      second one would be the path that stays broken
      (devdocs/dev/normalise-dont-special-case.md).
      The cost is a temp store+load for these calls, which is exactly what
      correctness requires — the out-of-line body emits the same two.
      bug-a-function-result-assignment-does-not-narrow-to-the-result-type }
    if TypeIsOrdinal(Syms[retSym].TypeKind) and
       TypeIsOrdinal(IntToTypeKind(ASTTk[rhs])) and
       (TypeSlotSize(Syms[retSym].TypeKind) < TypeSlotSize(IntToTypeKind(ASTTk[rhs]))) then
    begin
      TryRetainInlineStmtBody(procIdx, bodyNode, retSym);
      Exit;
    end;
    { The FLOAT ARM of that same hazard, opened by admitting tySingle/tyDouble.
      The guard above tests TypeIsOrdinal on BOTH sides, so it cannot see a
      conversion INTO a float result -- and this shape drops the store that
      performs it. Measured at -O3 before this guard existed:
        function D2S(a: Double): Single; begin D2S := a; end
      returned the full Double (0.33333333333333331 for 1/3, where Single is
      0.33333334326744080), and I2S(16777217) returned 16777217 where Single
      rounds to 16777216. Both were right at -O0/-O2 and right out-of-line.
      Any RHS kind that is not ALREADY the result kind goes to shape 3, which
      allocates a properly typed Result temp and stores through it. Widening
      (Single -> Double) is safe either way and takes the same route rather
      than growing a second predicate to distinguish it
      (devdocs/dev/normalise-dont-special-case.md).
      feature-opt-inline-float-and-record-returning-leaves }
    if ((Syms[retSym].TypeKind = tySingle) or (Syms[retSym].TypeKind = tyDouble)) and
       (IntToTypeKind(ASTTk[rhs]) <> Syms[retSym].TypeKind) then
    begin
      TryRetainInlineStmtBody(procIdx, bodyNode, retSym);
      Exit;
    end;
    { ...AND THE SAME HOLE IN THE OTHER DIRECTION: a FLOAT rhs into an INTEGER
      result. The guard above is keyed on the RESULT being float, so it cannot
      see this one, and the comment it carries already states the rule this
      restores -- "any RHS kind that is not ALREADY the result kind goes to
      shape 3". The predicate was narrower than its own stated intent.

      Same mechanism, worse symptom. Dropping the store drops the CONVERSION,
      and float->int is not a widening: it moves the IEEE-754 payload.
      Measured 2026-09-16, `function RetInt(F: Double): Integer; begin
      Result := F; end` with `D := 4.7`:

        -O0/-O1/-O2   5          (correct, and correct out-of-line at -O3 too)
        -O3           -858993459 (0xCCCCCCCD -- the low half of 4.7's bits)

      The conversion lives in ir.inc's AN_ASSIGN arm, which wraps the RHS in the
      -204 Round intrinsic. Shape 1 retains only the RHS EXPRESSION and throws
      the assignment away, so there is no AN_ASSIGN left for that arm to fire
      on -- measured: zero inlined assignments with a float RHS reach it. Shape
      3 allocates a properly typed Result temp and stores through it, which is
      an AN_ASSIGN and does get the rewrite.

      Deliberately NOT a copy of the rounding rule. Routing to shape 3 is the
      same escape the float-result arm above takes, and it keeps the rule in the
      one place ir.inc's arm says it belongs: "two dozen places build an
      AN_ASSIGN and exactly one lowers it".

      Language-agnostic, like the arm above, and it is a DECLINE rather than a
      conversion -- it only gives up the expression shortcut for a shape whose
      store is load-bearing, so C's truncate rule and Python's rebind reach
      their own store paths instead of this one dropping the store for them.
      test_double_to_integer_lvalue_rounds.pas, the `function Result` row. }
    if TypeIsMachineInt(Syms[retSym].TypeKind) and
       TypeIsFloat(IntToTypeKind(ASTTk[rhs])) then
    begin
      TryRetainInlineStmtBody(procIdx, bodyNode, retSym);
      Exit;
    end;
    { between a Boolean and a sized one the assignment converts the VALUE }
    if (Syms[retSym].TypeKind = tyBoolean) <> (IntToTypeKind(ASTTk[rhs]) = tyBoolean) then Exit;
    if not InlineExprSimple(rhs, procIdx, False, retSym, False) then Exit;
    startNext := InlineASTNext;
    if InlineASTNext + 48 >= INLINE_AST_RESERVE then Exit;    { budget guard }
    i := CloneToInlineRegion(rhs, procIdx);
    if i < 0 then begin InlineASTNext := startNext; Exit; end;
    if InlineASTNext - startNext > 48 then begin InlineASTNext := startNext; Exit; end;
    DbgInlineRetained(procIdx, 1);
    InlineBodyRoot[procIdx] := i;
    InlineParamCnt[procIdx] := Procs[procIdx].ParamCount;
    InlineBodyHasCall[procIdx] := InlineRetentionSawCall;
  end
  else if (ASTRight[seqNode] = -1) and (ASTKind[stmt] = AN_IF) then
  begin
    { Shape 2a: `if C then Result:=A else Result:=B` -> AN_TERNARY(C?A:B). }
    condN := ASTLeft[stmt];
    pair := ASTRight[stmt];
    if (pair < 0) or (ASTKind[pair] <> AN_PAIR) then Exit;
    thenA := ASTLeft[pair];
    elseA := ASTRight[pair];
    if (thenA < 0) or (elseA < 0) then Exit;         { both arms present (has else) }
    if (ASTKind[thenA] <> AN_ASSIGN) or (ASTKind[elseA] <> AN_ASSIGN) then Exit;
    if (ASTKind[ASTLeft[thenA]] <> AN_IDENT) or (ASTIVal[ASTLeft[thenA]] <> retSym) then Exit;
    if (ASTKind[ASTLeft[elseA]] <> AN_IDENT) or (ASTIVal[ASTLeft[elseA]] <> retSym) then Exit;
    aE := ASTRight[thenA];
    bE := ASTRight[elseA];
    { each arm is an assignment to the result: no shortcut where that converts }
    if not (ScalarKindFits(Syms[retSym].TypeKind, IntToTypeKind(ASTTk[aE])) and
            ScalarKindFits(Syms[retSym].TypeKind, IntToTypeKind(ASTTk[bE]))) then Exit;
    if ((Syms[retSym].TypeKind = tyBoolean) <> (IntToTypeKind(ASTTk[aE]) = tyBoolean)) or
       ((Syms[retSym].TypeKind = tyBoolean) <> (IntToTypeKind(ASTTk[bE]) = tyBoolean)) then Exit;
    if not InlineExprSimple(condN, procIdx, False, retSym, False) then Exit;
    if not InlineExprSimple(aE, procIdx, False, retSym, False) then Exit;
    if not InlineExprSimple(bE, procIdx, False, retSym, False) then Exit;
    startNext := InlineASTNext;
    if InlineASTNext + 96 >= INLINE_AST_RESERVE then Exit;
    i := BuildInlineTernary(condN, aE, bE, procIdx, Ord(Syms[retSym].TypeKind));
    if i < 0 then begin InlineASTNext := startNext; Exit; end;
    if InlineASTNext - startNext > 96 then begin InlineASTNext := startNext; Exit; end;
    DbgInlineRetained(procIdx, 2);
    InlineBodyRoot[procIdx] := i;
    InlineParamCnt[procIdx] := Procs[procIdx].ParamCount;
    InlineBodyHasCall[procIdx] := InlineRetentionSawCall;
  end
  else
    TryRetainInlineStmtBody(procIdx, bodyNode, retSym);
end;
