{ SPDX-License-Identifier: MPL-2.0 }
{ ===== Reachability-gated dead-code elimination ==============================

  `writeln('hello')` emitted 113 routines and 58 KB of code, of which the
  program can reach a handful: a `uses` pulls in a whole unit body, so every
  program pays for the float writer, the variant engine, the dynamic-array
  runtime and the record RTTI helpers whether or not it ever mentions a real, a
  variant, a dynamic array or a record. This pass drops the bodies nothing can
  reach.

  WHY IT IS A POST-PASS AND NOT LAZY EMISSION. The compiler emits a routine's
  code the moment it parses it -- `Procs[i].BodyAddr := CodeLen` sits at the
  prologue -- so at the point where you would want to decide "skip this body"
  nothing yet knows who calls it. The alternative (buffer every unit body's
  tokens and compile on demand, the way generics are instantiated) means
  replaying parser state per routine, per frontend. Compacting afterwards is one
  language-agnostic pass over tables that already exist.

  WHAT MAKES IT SAFE. Moving a body invalidates every PC-relative reference that
  crosses the gap, and a stale rel32 does not crash -- it calls into the middle
  of whatever slid up into the hole. So the pass runs only when every such
  reference is enumerable, and the compiler was changed to make them so:

    * EmitCallProc records EVERY internal direct call in CallFix, not just the
      forward ones it used to (RecordInternalCall). That table is BOTH the call
      graph this pass walks and the set of call sites it re-patches.
    * The references that name a code OFFSET rather than a proc (the ~50
      runtime stubs) record a CodeRef. RecordCodeRef, in emit.inc.

      THIS BULLET NAMED TWO PRODUCERS -- IREmitCodeCall and the program entry's
      jump -- until 2026-09-22, and there were FIVE. The three it did not name
      recorded nothing, and one of them was live: EmitCodeAbsToRdx materialises
      a code address as `call +0 / pop rdx / add rdx, imm32`, so the delta is an
      emit-time constant the pass never re-aimed and whose target it never
      protected. That is what returned rc 139 instead of FPC's 208/216 from the
      --fpc-float-errors and --fpc-mem-errors runtimes and refused the
      --dce-at-default-O2 promotion twice. Its i386 twin EmitCodeAbsToEax386 and
      two raw xtensa sites in exception_emit.inc were the other three.

      THE LIST IS THE HAZARD, not the omission. A bullet that enumerates the
      producers reads as the definition of the set, so a reader checking whether
      a new emitter needs a CodeRef finds two names, does not find their own, and
      concludes correctly from a list that was never complete. The property is
      "does this emit a displacement or an absolute address naming another point
      in .text", and the answer is not a list -- which is why the anchored x86
      slot below exists rather than a sixth name here.
    * Everything else that is PC-relative is INTRA-body (IR labels, loop and
      goto fixups, exception landing pads, inline-asm locals). A body moves as a
      unit, so those distances are preserved untouched.
    * @proc addresses (ProcAddrFix) and VMT/RTTI method slots (MethodFixups) are
      resolved from BodyAddr at write time, and both are ROOTS, because an
      address that is taken can be called from anywhere.

      "FOLLOW THE MOVE FOR FREE" IS TRUE ONLY WHERE THE REFERENCE IS ABSOLUTE,
      and this line said it unconditionally until 2026-09-21. It is false for
      the 32-bit REL OBJECT path: SHT_REL has no addend field, so i386 writes
      @proc as R_386_PC32 against the .TEXT SECTION symbol and the proc's own
      offset lives in the IN-PLACE ADDEND, as `BodyAddr + PicDelta`. BodyAddr
      is remapped below, PicDelta is read from a PARALLEL ARRAY, and the
      compaction loop dropped that array -- so the site inherited another
      entry's delta and the addend named a point 0x20D past the real body. The
      objects linked cleanly and the program died before main.

      The sentence was not merely wrong, it was load-bearing: it is the reason
      this table reads as needing no attention. Anything resolved from BodyAddr
      through a parallel array is NOT free, and the parallel arrays are the
      thing to check.

  A range that holds a CodeRef TARGET is never dropped, whoever emitted it. That
  one rule is what keeps this honest against a stub kind nobody remembered to
  list: an unreferenced stub costs its bytes, a wrongly dropped one costs a
  jump into hyperspace.

  The pass REFUSES rather than guesses. Two bodies sharing a start address (the
  C frontend aliases one), a body that never recorded its end, an output mode
  whose writer carries its own code-offset tables (-c, --shared), a target whose
  references are not rel32: all of them turn the pass off and, under
  --dce-report, say why.

  feature-emission-size-dce }

function DceBodyEnd(slot: Integer): Integer;
{ Code[] offset just past the body in DceOrder[slot] -- or its START when the
  body never recorded an end, which reads as "zero bytes I am sure about" and
  makes everything after it look like the always-live gap. Conservative on
  purpose: an unknown extent must not be guessed at. }
var p, q: Integer;
begin
  p := DceOrder[slot];
  Result := ProcBodyEnd[p];
  if (Result <= Procs[p].BodyAddr) or (Result > DceLimit[slot]) then
    Result := Procs[p].BodyAddr;
  { riscv32 RVC: removing a body must move what follows by a multiple of 4, or
    the inline literal words behind it lose their alignment. A body that ends
    2 mod 4 owns the c.nop SetProcBodyAddrHere put after it; with anything
    else there its extent is unknown. }
  if (TargetArch = TARGET_RISCV32) and RvcOn and ((Result mod 4) <> 0) then
  begin
    if (Result + 2 <= DceLimit[slot]) and (Result + 2 <= CodeLen) and
       (Code[Result] = $01) and (Code[Result + 1] = $00) then
      Result := Result + 2
    else
      Result := Procs[p].BodyAddr;
  end;
  { xtensa: the frontends record a body's end just BEFORE its closing RETW
    (retw.n, or the 3-byte form), and the next body's 4-alignment pads
    with 3-byte NOPs after it. A dropped body therefore left its RETW and
    the padding behind as orphans in the always-live gap: ~2.4 KB of
    `retw.n; nop; nop` per busybox object. The RETW is reached only by the
    body's own jumps, so it is the body's; it is claimed together with the
    NOPs ONLY when they bring the end exactly to a 4-aligned offset within
    the slot's limit (the compaction moves what follows by a multiple of 4,
    keeping L32R literals aligned) -- otherwise nothing changes.
    feature-xtensa-dce-drops-a-dead-bodys-closing-retw-and-padding }
  if (TargetArch = TARGET_XTENSA) and (Result > Procs[p].BodyAddr) and
     ((Result mod 4) <> 0) then
  begin
    q := Result;
    if (q + 2 <= DceLimit[slot]) and (q + 2 <= CodeLen) and
       (Code[q] = $1D) and (Code[q + 1] = $F0) then
      q := q + 2
    else if (q + 3 <= DceLimit[slot]) and (q + 3 <= CodeLen) and
       (Code[q] = $90) and (Code[q + 1] = $00) and (Code[q + 2] = $00) then
      q := q + 3;
    while ((q mod 4) <> 0) and (q + 3 <= DceLimit[slot]) and (q + 3 <= CodeLen) and
          (Code[q] = $F0) and (Code[q + 1] = $20) and (Code[q + 2] = $00) do
      q := q + 3;
    if (q mod 4) = 0 then Result := q;
  end;
end;

function DceOwnerOf(pos: Integer): Integer;
{ The proc whose body holds code offset `pos`, or -1 when `pos` is in none of
  them -- the entry stub, the runtime stubs, the main body. -1 means ALWAYS
  LIVE: a call from there is a root, because that code is never dropped. }
var lo, hi, mid, slot: Integer;
begin
  Result := -1;
  slot := -1;
  lo := 0; hi := DceOrderCount - 1;
  while lo <= hi do
  begin
    mid := (lo + hi) div 2;
    if Procs[DceOrder[mid]].BodyAddr <= pos then
      begin slot := mid; lo := mid + 1; end
    else
      hi := mid - 1;
  end;
  if slot < 0 then Exit;
  if pos < DceBodyEnd(slot) then Result := DceOrder[slot];
end;

procedure DceMark(p: Integer);
{ DceWhyNow/DceViaNow are read HERE rather than passed, because this is called
  from a dozen root loops and the reachability walk, and widening the signature
  would touch every one of them for a field only --dce-why reads. The pair is
  set once per loop; the FIRST mark wins, which is what makes the record a
  chain rather than a last-writer. }
begin
  if (p < 0) or (p >= ProcCount) then Exit;
  if DceLive[p] then Exit;
  DceLive[p] := True;
  DceWhy[p] := DceWhyNow;
  DceVia[p] := DceViaNow;
  DceWork[DceWorkCount] := p;
  Inc(DceWorkCount);
end;

function DceWhyName(code: Integer): AnsiString;
begin
  case code of
    { STILL 'vmt/rtti slot' UNTIL THE FIELD IS READABLE, AND THAT IS
      CORRECTNESS, NOT CAUTION. Until a pin carries the Kind field, the case in
      DceRun cannot read it, so every one of the five mechanisms below still
      lands in THIS bucket -- an RTTI method entry included. Renaming it to
      'vmt dispatch slot' now would make the label narrower than what it
      counts, which is the one thing the split exists to stop. The rename and
      test/test_dce_why_root_report.expected move together in the stage-2
      commit; see the two-stage note in symtab.inc. }
    DCE_WHY_VMT:      DceWhyName := 'vmt/rtti slot';
    DCE_WHY_IMT:      DceWhyName := 'interface method table slot';
    DCE_WHY_RTTIPROP: DceWhyName := 'rtti published property accessor';
    DCE_WHY_RTTIMETH: DceWhyName := 'rtti method table (reflected by name)';
    DCE_WHY_PYSIG:    DceWhyName := 'nilpy signature word (per-proc)';
    DCE_WHY_PROCADDR: DceWhyName := '@proc taken in unowned code';
    DCE_WHY_IRAM:     DceWhyName := 'iram call fixup';
    DCE_WHY_VECTOR:   DceWhyName := 'interrupt; -- entered by hardware';
    DCE_WHY_INIT:     DceWhyName := 'unit initialization';
    DCE_WHY_ENTRY:    DceWhyName := 'entry stub call';
    DCE_WHY_FINI:     DceWhyName := 'unit finalization';
    DCE_WHY_FINIRUN:  DceWhyName := 'finalizer runner';
    DCE_WHY_EXPORT:   DceWhyName := 'exported (--emit-obj)';
    DCE_WHY_STUB:     DceWhyName := 'holds a stub target';
    DCE_WHY_FREECODE: DceWhyName := 'called from unowned code';
    DCE_WHY_CALL:     DceWhyName := 'called by';
    DCE_WHY_PAEDGE:   DceWhyName := '@proc taken in a live body';
  else DceWhyName := 'unset';
  end;
end;

function DceAddStubTarget(t: Integer): Boolean;
{ Dedup into DceStubTgt. False = table full, which turns the pass off. }
var i: Integer;
begin
  Result := True;
  i := 0;
  while i < DceStubCount do
  begin
    if DceStubTgt[i] = t then Exit;
    Inc(i);
  end;
  if DceStubCount >= MAX_DCE_STUBS then begin Result := False; Exit; end;
  DceStubTgt[DceStubCount] := t;
  Inc(DceStubCount);
end;

function DceRangeHoldsStub(a, b: Integer): Boolean;
{ "Does [a,b) hold a stub target that something OUTSIDE [a,b) can reach?" --
  which is the question this root was always asking and not the one it asked
  until 2026-09-22. It used to answer on GEOMETRY alone: any stub target
  landing inside a body rooted that body.

  THE SELF-REFERENCE IS THE COMMON CASE ON TWO TARGETS AND IT ROOTED 39.6% OF A
  LIVE IMAGE. A managed-local SWEEP THUNK is placed by
  EmitProcScopeExitCleanupForTarget after a body's second return, inside that
  body, and is called from that same body and from nowhere else -- so on
  riscv32 and call0 xtensa every body with >= SWEEP_THUNK_MIN_SLOTS releasable
  slots and two returns pinned ITSELF, permanently, whether or not anything
  reached it. Measured on the nilpy-c3 demo: riscv32 had 143 stub targets of
  which 139 landed inside a body, rooting 819,480 B across 128 bodies, against
  windowed xtensa's zero -- and the asymmetry is an ABI consequence
  (TargetHasSweepThunk is false when sp is constant and a0 is live), not a pass
  running blind. bug-a-riscv32-dce-keeps-135-more-bodies-than-xtensa-on-one-program

  WHY DROPPING THE SELF-REFERENCE IS SOUND, and the argument is local rather
  than about reachability: the thunk lives INSIDE [a,b). If the body is live it
  is not removed, so the thunk's bytes survive with it and DceRun re-aims the
  call through DceNewOff like any other CodeRef. If the body is dead then its
  only caller is dead, so the thunk is dead too. Neither arm needs this root.

  A TARGET WITH NO CodeRef AT ALL STILL ROOTS, and that is not a fallback --
  it is the init/fini thunks, which are registered as stub targets precisely
  because no edge points at them and they fall inside the removable range of
  whatever proc precedes them. "No reference" cannot mean "no external
  reference" here, so they are answered True explicitly rather than by
  reaching the end of a loop.

  NEITHER OF THE TWO ARMS THAT ANSWER *True* IS EXERCISED BY ANY PROGRAM IN
  THIS TREE, AND THAT IS SAID HERE RATHER THAN LEFT TO BE DISCOVERED. Measured
  2026-09-22 by replacing this whole function with `Result := False` -- the most
  aggressive version possible -- and rebuilding: `--dce --emit-obj
  test/test_emit_obj.pas` and `examples/esp32/nilpy-c3` on riscv32 and on
  windowed xtensa all come out BYTE-IDENTICAL to this version, and all pass the
  three-table closure check below. So in this tree every in-body stub target is
  a sweep thunk reached only from its own body, and both True arms are
  answering a case that does not currently arise.

  THAT BOUNDS THE RISK RATHER THAN LEAVING IT OPEN, which is why the arms stay.
  This predicate roots a STRICT SUPERSET of what `Result := False` roots, and
  `Result := False` already violates no closure invariant on anything that can
  be built here. So this version cannot be less safe than a version already
  measured safe, and the arms cost nothing but the scan.

  They are kept and not deleted because deleting code believed dead is still
  deleting code that was not proven dead: a target whose references cannot be
  enumerated cannot be judged by WHERE its references are, so True is the only
  answer this function can honestly give for one, and the init/fini thunks are
  the documented reason DceAddStubTarget is called for them at all. Whoever
  builds a fixture that reaches either arm should replace this paragraph with
  the measurement. }
var i, j, t: Integer;
    sawRef: Boolean;
begin
  Result := False;
  i := 0;
  while i < DceStubCount do
  begin
    t := DceStubTgt[i];
    if (t >= a) and (t < b) then
    begin
      sawRef := False;
      j := 0;
      while j < CodeRefCount do
      begin
        if CodeRefTarget[j] = t then
        begin
          sawRef := True;
          if (CodeRefPos[j] < a) or (CodeRefPos[j] >= b) then
            begin Result := True; Exit; end;
        end;
        Inc(j);
      end;
      { reached only by code inside this very range, or by nothing at all }
      if not sawRef then begin Result := True; Exit; end;
    end;
    Inc(i);
  end;
end;

function DceRangesBefore(pos: Integer): Integer;
{ How many removed ranges start before `pos`. They are ascending and disjoint,
  and this is asked for every relocation, so it is a binary search. }
var lo, hi, m: Integer;
begin
  lo := 0;
  hi := DceRemCount;
  while lo < hi do
  begin
    m := (lo + hi) div 2;
    if DceRemStart[m] < pos then lo := m + 1 else hi := m;
  end;
  Result := lo;
end;

function DceNewOff(pos: Integer): Integer;
{ Where `pos` lands after the removed ranges are squeezed out; inside one it
  clamps to that range's start. }
var i, e: Integer;
begin
  Result := pos;
  i := DceRangesBefore(pos) - 1;
  if i < 0 then Exit;
  e := DceRemEnd[i];
  if pos < e then e := pos;
  Result := pos - DceRemDrop[i] - (e - DceRemStart[i]);
end;

function DceIsRemoved(pos: Integer): Boolean;
var i: Integer;
begin
  i := DceRangesBefore(pos + 1) - 1;
  Result := (i >= 0) and (pos < DceRemEnd[i]);
end;

{ The tail a dropped body leaves when its span is rounded down to
  DceCodeAlign (x86 with an aligned file-scope asm label): it stays, filled
  with int3, and the fixups inside it are dead with the body -- a call there
  may name another dropped body. }
var
  DceTailStart, DceTailEnd: array of Integer;
  DceTailCount: Integer;

function DceIsGone(pos: Integer): Boolean;
var i: Integer;
begin
  Result := DceIsRemoved(pos);
  if Result then Exit;
  for i := 0 to DceTailCount - 1 do
    if (pos >= DceTailStart[i]) and (pos < DceTailEnd[i]) then
    begin
      Result := True;
      Exit;
    end;
end;

function DceCollectBodies(var why: AnsiString): Boolean;
{ Fill DceOrder (bodied procs, sorted by BodyAddr) and DceLimit (the next body's
  start). False = refuse, with `why` set. }
var i, j, g, t, n: Integer;
begin
  Result := False;
  DceOrderCount := 0;
  i := 0;
  while i < ProcCount do
  begin
    if Procs[i].BodyAddr >= 0 then
    begin
      DceOrder[DceOrderCount] := i;
      Inc(DceOrderCount);
    end;
    Inc(i);
  end;
  n := DceOrderCount;
  { Shell sort by BodyAddr: ProcCount is thousands, and an insertion sort over
    the compiler's own 3038 routines is 4.6M comparisons for no reason. }
  g := 1;
  while g < n div 3 do g := g * 3 + 1;
  while g >= 1 do
  begin
    i := g;
    while i < n do
    begin
      t := DceOrder[i];
      j := i;
      while (j >= g) and (Procs[DceOrder[j - g]].BodyAddr > Procs[t].BodyAddr) do
      begin
        DceOrder[j] := DceOrder[j - g];
        j := j - g;
      end;
      DceOrder[j] := t;
      Inc(i);
    end;
    g := g div 3;
  end;
  { Two routines at one address is the C frontend's bound-method alias. It is
    not hard to support -- both would have to die together -- but supporting it
    blind is how a pass like this gets its first silent miscompile. }
  i := 1;
  while i < n do
  begin
    if Procs[DceOrder[i]].BodyAddr = Procs[DceOrder[i - 1]].BodyAddr then
    begin
      why := 'two routines share one body address (' +
             Procs[DceOrder[i - 1]].Name + ' / ' + Procs[DceOrder[i]].Name + ')';
      Exit;
    end;
    Inc(i);
  end;
  i := 0;
  while i < n do
  begin
    if i + 1 < n then DceLimit[i] := Procs[DceOrder[i + 1]].BodyAddr
    else DceLimit[i] := CodeLen;
    Inc(i);
  end;
  Result := True;
end;

function DceCodeAlign: Integer;
{ The alignment a code offset must keep for this target's branch encodings to
  stay valid when DCE slides everything after a hole downwards. 1 means "no
  constraint", which is the x86 family; 4 is every fixed-width ISA here, and on
  xtensa it is load-bearing rather than free -- see the rounding in DceRun. }
begin
  if (TargetArch = TARGET_X86_64) or (TargetArch = TARGET_I386) then
  begin
    { x86 code needs none -- unless file-scope asm aligned a label }
    Result := 1;
    if CFsaCodeAlign > 1 then Result := CFsaCodeAlign;
  end
  else
    Result := 4;
end;

procedure DceReportLine(const s: AnsiString);
begin
  if DceReport then writeln(StdErr, 'dce: ', s);
end;

procedure DceWhyChain(p: Integer; var line: AnsiString);
{ p's first root and the hops back to it: `PyHostCall <- CallBuiltin <- ... <-
  [@proc taken]`. Bounded at 8 hops because a chain is for reading, and a
  cycle here would be a bug in the mark order rather than in the program. }
var hops, v: Integer; sep: AnsiString;
begin
  line := '';
  hops := 0;
  v := p;
  { `<- X` is "X calls it"; `<- @X` is "X takes its address". Two different
    claims, and the second is the weaker one -- an address taken is not a call
    made -- so the chain has to spell which hop is which or it reads as a call
    graph it is not. }
  while (hops < 8) and (v >= 0) and (DceVia[v] >= 0)
        and ((DceWhy[v] = DCE_WHY_CALL) or (DceWhy[v] = DCE_WHY_PAEDGE)) do
  begin
    if DceWhy[v] = DCE_WHY_PAEDGE then sep := ' <- @' else sep := ' <- ';
    v := DceVia[v];
    line := line + sep + Procs[v].Name;
    Inc(hops);
  end;
  if (v >= 0) and (DceVia[v] >= 0)
     and ((DceWhy[v] = DCE_WHY_CALL) or (DceWhy[v] = DCE_WHY_PAEDGE)) then
    line := line + ' <- ...'
  else if v >= 0 then
    line := line + ' <- [' + DceWhyName(DceWhy[v]) + ']';
end;

procedure DceReportWhy(liveB: Integer);
{ WHAT THIS ANSWERS AND WHAT IT DOES NOT. It answers "what kept this body in
  the image", which had no instrument at all -- `--dce-report` says which
  bodies DIED. It does NOT answer "can the program reach this", and the two
  are different questions: a root is a conservative claim (an address in a
  table can be called from anywhere), so a body can be LIVE here and
  unreachable in every run. Anything quoting this report has to keep those
  words apart, or it will read as having decided a question it cannot see.

  The reason recorded is the FIRST that reached a body. A body reachable four
  ways shows one, and which one is a property of the mark order. }
var i, slot, sz, big, bigIdx, shown: Integer;
    perWhy: array[0..DCE_WHY_MAX] of Integer;
    perWhyN: array[0..DCE_WHY_MAX] of Integer;
    whyLost, whyLostN: Integer;
    seen: array of Boolean;
    chain: AnsiString;
begin
  for i := 0 to DCE_WHY_MAX do begin perWhy[i] := 0; perWhyN[i] := 0; end;
  whyLost := 0; whyLostN := 0;
  SetLength(seen, ProcCount);
  for i := 0 to ProcCount - 1 do seen[i] := False;
  slot := 0;
  while slot < DceOrderCount do
  begin
    i := DceOrder[slot];
    sz := DceBodyEnd(slot) - Procs[i].BodyAddr;
    if DceLive[i] and (sz > 0) then
    begin
      if (DceWhy[i] >= 0) and (DceWhy[i] <= DCE_WHY_MAX) then
      begin
        perWhy[DceWhy[i]] := perWhy[DceWhy[i]] + sz;
        perWhyN[DceWhy[i]] := perWhyN[DceWhy[i]] + 1;
      end
      else
      begin
        { A code this table does not know. The old spelling DROPPED it; this
          one has to say so, because a missing row is indistinguishable from a
          reason that never fired. }
        whyLost := whyLost + sz; Inc(whyLostN);
      end;
    end;
    Inc(slot);
  end;
  writeln(StdErr, 'dce-why: live bytes by FIRST reason (live is not reachable;',
          ' a root is a conservative claim)');
  for i := 0 to DCE_WHY_MAX do
    if perWhyN[i] > 0 then
      writeln(StdErr, 'dce-why:   ', perWhy[i], 'B  ', perWhyN[i], ' bodies  ',
              DceWhyName(i));
  if whyLostN > 0 then
    writeln(StdErr, 'dce-why:   ', whyLost, 'B  ', whyLostN,
            ' bodies  UNNAMED REASON CODE -- raise DCE_WHY_MAX in defs.inc');
  writeln(StdErr, 'dce-why: total live ', liveB, 'B');
  { --dce-why=<substr>: every live body whose name matches, with its chain.
    Substring and case-insensitive, because a method reads as `TDerived.Tag`
    here and nobody remembers which. }
  if DceWhyFilter <> '' then
  begin
    slot := 0;
    while slot < DceOrderCount do
    begin
      i := DceOrder[slot];
      sz := DceBodyEnd(slot) - Procs[i].BodyAddr;
      if Pos(LowerCase(DceWhyFilter), LowerCase(Procs[i].Name)) > 0 then
      begin
        if DceLive[i] then
        begin
          DceWhyChain(i, chain);
          writeln(StdErr, 'dce-why:   [match] ', sz, 'B  ', Procs[i].Name, chain);
        end
        else
          { A matched name that is DEAD is the answer to a different question
            and it must not look like silence: a filter printing nothing reads
            as "no such body", which is what an inlined or renamed routine
            looks like too. }
          writeln(StdErr, 'dce-why:   [match] ', sz, 'B  ', Procs[i].Name, ' <- DROPPED');
      end;
      Inc(slot);
    end;
  end;
  { WHO TAKES EACH @proc ADDRESS. An @proc is an UNCONDITIONAL root -- the
    argument is that an address in a table can be called from anywhere -- and
    the owner of the taking SITE is what says whether that argument applies
    here or whether the address is only ever taken by code this same pass is
    about to delete. That is a question the pass can answer and the report
    could not, so it prints it: `[unowned]` means an entry stub or the main
    body, a name means a body, and a name that is itself DROPPED is an @proc
    root installed by dead code. }
  for i := 0 to ProcAddrFixCount - 1 do
  begin
    slot := DceOwnerOf(ProcAddrFix[i].CodePos);
    if slot < 0 then
      writeln(StdErr, 'dce-why:   @proc ', Procs[ProcAddrFix[i].ProcIdx].Name,
              ' taken in [unowned code]')
    else if DceLive[slot] then
      writeln(StdErr, 'dce-why:   @proc ', Procs[ProcAddrFix[i].ProcIdx].Name,
              ' taken in ', Procs[slot].Name)
    else
      writeln(StdErr, 'dce-why:   @proc ', Procs[ProcAddrFix[i].ProcIdx].Name,
              ' taken in ', Procs[slot].Name, ' [DROPPED]');
  end;
  { WHERE THE STUB TARGETS LAND, because `holds a stub target` is the one root
    kind that is about ADDRESSES rather than about a table, and it is the one
    that dominates a NilPy image. A target inside a body pins that body and
    everything it calls; a target between bodies pins nothing. }
  shown := 0;
  for i := 0 to DceStubCount - 1 do
  begin
    slot := DceOwnerOf(DceStubTgt[i]);
    if slot >= 0 then
    begin
      if shown < 12 then
        writeln(StdErr, 'dce-why:   stub target ', DceStubTgt[i], ' is INSIDE ',
                Procs[slot].Name, ' (+', DceStubTgt[i] - Procs[slot].BodyAddr, ')');
      Inc(shown);
    end;
  end;
  writeln(StdErr, 'dce-why: stub targets ', DceStubCount, ', of which ', shown,
          ' land inside a body (each pins that body and its callees)');
  { The 20 biggest live bodies, each with its chain back to a root. Selection
    is an O(n*20) scan rather than a sort: n is thousands and this runs once,
    behind a flag, and a sort here would need another array the size of
    DceOrder. }
  shown := 0;
  while shown < 20 do
  begin
    big := 0; bigIdx := -1;
    slot := 0;
    while slot < DceOrderCount do
    begin
      i := DceOrder[slot];
      sz := DceBodyEnd(slot) - Procs[i].BodyAddr;
      if DceLive[i] and not seen[i] and (sz > big) then
      begin big := sz; bigIdx := i; end;
      Inc(slot);
    end;
    if bigIdx < 0 then Break;
    seen[bigIdx] := True;
    DceWhyChain(bigIdx, chain);
    writeln(StdErr, 'dce-why:   ', big, 'B  ', Procs[bigIdx].Name, chain);
    Inc(shown);
  end;
end;

procedure DceReachReport;
{ --dce-reach-from=<name>: the bodies reachable from one named body by DIRECT
  calls, walked FORWARD. Called once the edge list is built and before the
  reachability walk; it only READS DceEdgeHead/DceEdgeTo, so it does not
  disturb the pass.

  WHY THIS EXISTS RATHER THAN --dce-why. Every other query here runs BACKWARD:
  from a live body up DceVia to the root that kept it. That answers "why is
  this in the image" and cannot answer "what can this one call". The ISR
  restriction needs the second question, and the first one gives a confidently
  useless answer to it -- `--dce-why=PXXAlloc` reports the allocator live for
  `x = 1`, because PXXStrLoadFile is called from unowned code and is a root.
  Measured 2026-09-21 across six programs and both frontends: identical chain
  every time, naming nothing from the subject.

  IT PRINTS A SET AND REFUSES TO PRINT A VERDICT. CallFix holds internal DIRECT
  calls; an indirect call is not an edge here, because DCE handles those by
  making the site a conservative ROOT -- correct for keeping bodies, silent for
  a forward walk. So "PXXAlloc is not in this set" means NO DIRECT PATH, and
  anything that upgrades that to "cannot allocate" has to establish separately
  that the body makes no indirect call. Printing a reachable SET rather than
  yes/no is what keeps that in front of the reader.

  A NAME THAT DOES NOT RESOLVE IS A LOUD REFUSAL, NOT AN EMPTY SET. An empty
  set is exactly what "reaches nothing, therefore safe" looks like, so a typo
  would read as the strongest possible pass. That is this tree's own
  collision-with-the-default class, and here the default is the answer the
  caller most wants to hear.

  MEASURED LIMIT, 2026-09-21, AND IT IS WHY THIS IS NOT YET A SAFETY GUARD.
  A body that provably allocates can report ZERO reachable bodies. Hosted
  x86-64, -O0, a three-line program:

      function Leaf(x: Integer): Integer;
      begin g := g + 'x'; Leaf := x + 1; end;     { g is a global AnsiString }

      --dce-reach-from=Leaf   ->  0 bodies
      --dce-why=PXXStrAppend  ->  PXXStrAppend <- [called from unowned code]

  The concat's call site is attributed to NO proc body, so it is a root rather
  than an edge out of Leaf, and the forward walk from Leaf is empty. Mid->Leaf
  in the same program IS found, so the walk itself is sound -- verified against
  a -O0/-O2 pair where -O2 legitimately removes the edge by inlining.

  SO THE POLARITY IS CURRENTLY WRONG FOR THE ISR QUESTION: the allocating body
  is the one that reads clean. Do not build a refusal on this until the
  unowned-site question is settled -- it is the third instrument in one day to
  answer honestly about a different thing, and the second on this exact
  question.

  SETTLED SAME DAY, AND THE ZERO-WIDTH-BODY CANDIDATE IS REFUTED. Give Leaf a
  real call beside the concat and the walk finds it:

      function Leaf(x: Integer): Integer;
      begin g := g + 'x'; Leaf := Pure(x) + 1; end;

      --dce-reach-from=Leaf   ->  1 body: Pure

  So Leaf owns a range and ProcBodyEnd IS recorded. What is missing is one HOP:

      Leaf  --CodeRef-->  stub (unowned region)  --CallFix-->  PXXStrAppend

  The concat lowers to a runtime stub reached by a CodeRef, which names a code
  OFFSET and not a proc, so it is not an edge in this graph at all; the stub's
  own call to PXXStrAppend IS a CallFix entry, but its site is in unowned code
  and therefore a ROOT. Both halves of the path exist and the join does not.

  CLOSED, in the over-approximating direction, by modelling unowned code as ONE
  node (see the block in the body). Not one node per stub: DceStubTgt holds
  entry offsets and no extents, and inventing extents would be a guess inside a
  reachability answer. Merging them can produce a false YES and never a false
  NO, which is the direction a safety question wants, and those rows are
  printed as [via unowned code] so a reader can see which half of an answer is
  the approximation.

  MEASURED, frankb-8e's five-body table, reproduced here with the build
  asserted (its first run printed four clean zeros that were four BUILD
  FAILURES -- this failure mode renders as the answer you are looking for):

      body          before          after
      PlainOnly     1    no         1    no      <- must NOT move, and does not
      UsesNew       8    YES        8    YES
      UsesSetLen   25    YES       25    YES
      UsesCopy      2    no        53    YES     <- was wrong
      UsesConcat    1    no        53    YES     <- was wrong

  THE SHAPE 8e FOUND AND THE REASON IT IS NOT A GENERAL PROPERTY: object
  creation and dynamic-array growth already recorded their edges; STRING
  operations did not. So this was never "synthesised helper calls are
  invisible" -- it was one lowering path whose call sites belong to no body.
  PlainOnly staying at 1 is what shows the merge did not collapse into
  everything-reaches-everything; it is the control that makes the other four
  rows worth reading. }
var root, p, q, a, b, i, n, seen, viaN, addrN, unresN: Integer;
    vis: array of Boolean;
    viaStub: array of Boolean;   { reached only THROUGH unowned code }
    viaAddr: array of Boolean;   { reached only because a body took its ADDRESS }
    hasStubEdge: array of Boolean;
    unowned: array of Integer;
    work: array of Integer;
    wc, unownedN: Integer;
    pulledStub, pulledAddr: Boolean;
begin
  if DceReachFrom = '' then Exit;
  root := FindProc(DceReachFrom);
  if (root < 0) or (root >= ProcCount) then
  begin
    WriteLn(StdErr, 'dce-reach: NO BODY NAMED ', DceReachFrom,
                    ' -- refusing rather than printing an empty set,');
    WriteLn(StdErr, 'dce-reach: because an empty set reads as "reaches nothing, therefore safe".');
    Exit;
  end;
  SetLength(vis, ProcCount + 1);
  SetLength(viaStub, ProcCount + 1);
  SetLength(viaAddr, ProcCount + 1);
  SetLength(hasStubEdge, ProcCount + 1);
  SetLength(work, ProcCount + 1);
  SetLength(unowned, CallFixCount + 1);
  i := 0;
  while i <= ProcCount do
  begin
    vis[i] := False; viaStub[i] := False; viaAddr[i] := False;
    hasStubEdge[i] := False; Inc(i);
  end;

  { THE UNOWNED-CODE NODE. A CodeRef names a code OFFSET, not a proc, so a call
    into a runtime stub is not an edge in this graph -- and the stub's own calls
    ARE CallFix entries whose sites belong to no body, so they are roots. Both
    halves of the path exist and the join does not, which is why a body doing
    `g := g + 'x'` reached nothing at all.

    Modelled as ONE node rather than one per stub, because DceStubTgt holds
    entry offsets and no extents, and inventing extents would be a guess inside
    a reachability answer. Merging them OVER-approximates: a body that calls any
    stub appears to reach everything any stub calls, so THE MERGE can produce a
    false YES and never a false NO, and the rows it adds are marked so a reader
    can see which part of an answer is the approximation.

    THAT SOUNDNESS IS THE MERGE'S, NOT THE TOOL'S, AND THE DIFFERENCE IS THE
    WHOLE POINT (frankb-8e, 2026-09-21). Collapsing unowned code to one node can
    only ADD reachability, so it cannot manufacture a NO relative to the
    previous behaviour. A reader hears "never a false NO" as a property of the
    ANSWER. It is not one. The tool still returns a clean, confident NO for a
    body that installs an allocating routine in a dispatch slot, because the
    root `@Foo` creates is GLOBAL and is not an edge out of the body that
    created it -- so a forward walk from that very body walks clean. Measured,
    hosted, -O0, with the build asserted:

        function Allocs(x: Integer): Integer;
        begin g := g + 'x'; Allocs := x + 1; end;
        function TakesAddr(x: Integer): Integer;
        begin hook := @Allocs; TakesAddr := x + 1; end;   { calls nothing }

        --dce-reach-from=TakesAddr  ->  0 bodies, PXXAlloc: no    <- FALSE NO
        --dce-reach-from=Allocs     ->            PXXAlloc: YES   <- control

    THE @proc HALF OF THAT IS NOW CLOSED, and the same probe is its control:

        --dce-reach-from=TakesAddr  before:  0 bodies, PXXAlloc no
                                    after:  37 bodies, PXXAlloc YES
                                            Allocs  [via @proc taken]

    A body that takes an address gets an edge to what it took the address of,
    because a pointer's value has to come from somewhere and this is the
    conservative reading of "this body can cause that to run". The five-body
    table is unchanged by it -- PlainOnly still 1/no -- which is what says the
    new edge fires on the address and not on everything.

    STILL OPEN, AND A NO IS STILL NOT A SAFETY CLAIM: a body reached through a
    VMT/RTTI dispatch slot. MethodFixups has no owning body -- a vtable slot is
    DATA, written at image-write time -- so there is no site to attribute and
    no edge to add here. That is a different shape from @proc and it is not
    closed by this. frankb-8e has a live instance: a Python method body sitting
    in a Pascal vtable slot, entered by a virtual call from Pascal, with no edge
    anywhere expressing the crossing
    (bug-nilpy-a-python-override-of-a-virtual-pascal-method-segfaults-...). }
  unownedN := 0;
  i := 0;
  while i < CallFixCount do
  begin
    if (DceCallOwner[i] < 0) and (CallFix[i].ProcIdx >= 0)
       and (CallFix[i].ProcIdx < ProcCount) then
    begin
      unowned[unownedN] := CallFix[i].ProcIdx;
      Inc(unownedN);
    end;
    Inc(i);
  end;
  i := 0;
  while i < CodeRefCount do
  begin
    q := DceOwnerOf(CodeRefPos[i]);
    if (q >= 0) and (q < ProcCount) then hasStubEdge[q] := True;
    Inc(i);
  end;
  wc := 0;
  vis[root] := True;
  work[wc] := root; Inc(wc);
  seen := 0;
  WriteLn(StdErr, 'dce-reach: which bodies can ', DceReachFrom,
                  ' (proc ', root, ') reach by DIRECT calls?');
  WriteLn(StdErr, 'dce-reach:   an indirect call is NOT an edge here, so absence is',
                  ' "no direct path", not "cannot reach"');
  pulledStub := False;
  pulledAddr := False;
  while wc > 0 do
  begin
    Dec(wc);
    p := work[wc];
    if p = 0 then a := 0 else a := DceEdgeHead[p - 1];
    b := DceEdgeHead[p];
    i := a;
    while i < b do
    begin
      q := DceEdgeTo[i];
      if (q >= 0) and (q < ProcCount) and not vis[q] then
      begin
        vis[q] := True;
        viaStub[q] := viaStub[p];
        viaAddr[q] := viaAddr[p];
        work[wc] := q; Inc(wc);
      end;
      Inc(i);
    end;
    { ...and a body that TAKES AN ADDRESS may reach what it took the address
      of. The root @Foo creates is GLOBAL and is not an edge out of the body
      that created it, so without this a body doing `hook := @Allocs;` and
      nothing else walks clean and returns a confident NO -- measured, and it
      is the false-NO channel frankb-8e named. A pointer's value has to come
      from somewhere, so treating the taking site as an edge is the
      conservative reading of "this body can cause that to run". }
    i := 0;
    while i < ProcAddrFixCount do
    begin
      if DceProcAddrOwner[i] = p then
      begin
        q := ProcAddrFix[i].ProcIdx;
        if (q >= 0) and (q < ProcCount) and not vis[q] then
        begin
          pulledAddr := True;
          vis[q] := True;
          viaAddr[q] := True;
          work[wc] := q; Inc(wc);
        end;
      end;
      Inc(i);
    end;
    { ...and if this body calls into unowned code at all, it may reach whatever
      unowned code calls. Marked, because it is the approximate half. }
    if hasStubEdge[p] then
    begin
      pulledStub := True;
      i := 0;
      while i < unownedN do
      begin
        q := unowned[i];
        if not vis[q] then
        begin
          vis[q] := True;
          viaStub[q] := True;
          work[wc] := q; Inc(wc);
        end;
        Inc(i);
      end;
    end;
  end;
  n := 0; viaN := 0; addrN := 0;
  i := 0;
  while i < ProcCount do
  begin
    if vis[i] and (i <> root) then
    begin
      Inc(n);
      if viaAddr[i] then
      begin
        Inc(addrN);
        WriteLn(StdErr, 'dce-reach:   ', Procs[i].Name, '   [via @proc taken]');
      end
      else if viaStub[i] then
      begin
        Inc(viaN);
        WriteLn(StdErr, 'dce-reach:   ', Procs[i].Name, '   [via unowned code]');
      end
      else
        WriteLn(StdErr, 'dce-reach:   ', Procs[i].Name);
    end;
    Inc(i);
  end;
  seen := n;
  { Each category named separately. An earlier version folded the @proc rows
    into the unowned-code count and printed "N only via unowned code" for a set
    that contained neither -- a summary line contradicting the rows above it,
    which is the caption-ahead-of-the-data shape this tree keeps paying for. }
  WriteLn(StdErr, 'dce-reach: ', seen, ' bodies reachable from ', DceReachFrom,
                  ' (', seen - viaN - addrN, ' by direct calls, ', viaN,
                  ' via unowned code, ', addrN, ' via @proc taken)');
  if pulledStub then
    WriteLn(StdErr, 'dce-reach:   NOTE the [via unowned code] rows are an',
                    ' OVER-approximation: all stubs are one node');
  if pulledAddr then
    WriteLn(StdErr, 'dce-reach:   NOTE a body here TAKES AN ADDRESS; the',
                    ' [via @proc taken] rows are what that may reach');

  { --- unresolved calls: the reason a NO may not be a safety claim --------- }
  { A body containing IR_VIRTUAL_CALL or IR_CALL_IND calls something this
    compiler cannot name. A vtable slot is DATA written at image-write time, so
    unlike @proc there is no site to attribute and no edge to add -- the walk
    cannot be completed, only declared incomplete. Reported per body, because
    "which body" is what a caller needs in order to fix it.

    The validity flag is checked FIRST and on its own line. Without it this
    block would print "0 bodies make an unresolved call" in any build where the
    scan was never armed, which is the most reassuring possible way to say
    nothing was measured. }
  if not ProcBodyUnresolvedValid then
    WriteLn(StdErr, 'dce-reach: unresolved-call scan NOT ARMED -- this says',
                    ' NOTHING about virtual or indirect calls')
  else
  begin
    unresN := 0;
    i := 0;
    while i < ProcCount do
    begin
      if (vis[i] or (i = root)) and (i < Length(ProcBodyUnresolvedCall))
         and ProcBodyUnresolvedCall[i] then
      begin
        Inc(unresN);
        WriteLn(StdErr, 'dce-reach:   UNRESOLVED CALL in ', Procs[i].Name,
                        ' -- virtual or through a value');
      end;
      Inc(i);
    end;
    if unresN = 0 then
      WriteLn(StdErr, 'dce-reach: no unresolved calls in this set')
    else
      WriteLn(StdErr, 'dce-reach: ', unresN, ' bodies in this set make an',
                      ' UNRESOLVED call -- the walk is incomplete and a NO',
                      ' here is not a safety claim');
  end;
end;

{ ===== --dce on wasm32 =====

  NOTHING BELOW THIS POINT IN DceRun APPLIES HERE, and the refusal that used to
  sit in its gate named the wrong reason. It said "wasm32 references functions
  by INDEX, not by displacement", which is true about wasm and is not what was
  stopping the pass. The index problem was already solved by this backend, for
  an unrelated reason: WasmIndexOfSlot (wasmenc.inc) is the SINGLE place a slot
  becomes a function index, because an import is registered lazily and so the
  bias is not final while bodies are being emitted. Renumbering is therefore a
  map lookup in one function, where every ELF target had to grow a
  displacement re-encode at every call site.

  What actually blocked it was the root set. ir_codegen_wasm32.inc exports
  EVERY routine so the test harness can reach bodies by name -- 141 of 141 on a
  Pascal hello world -- so every function was a root and a correctly wired pass
  would have walked the whole module and reported nothing dead. Under --dce the
  blanket export is NOT a root; the roots are the program body, the synthesised
  entry, the element segment and the usual graph-level roots below, and an
  export naming a body that does not survive is dropped with it. A body no root
  reaches is one no caller and no host can reach either.

  SLOTS, NOT PROC INDICES, and that is not a shortcut. Three of the four
  WasmAddFunc sites are synthetic -- the `main$N` program-body chunks, the
  Pascal `main`/`_start` wrapper and the C `_start` -- so they have no entry in
  Procs[] at all and DceLive, which is sized by ProcCount, cannot represent
  them. Those three are exactly the entry points, i.e. exactly the roots, so a
  proc-keyed walk would start from nothing. The slot graph is also the more
  precise one: dce.inc's two documented approximations, DCE_WHY_FREECODE and
  the merged unowned-code node in the report, both exist because a call site
  can fall outside every body's byte range, and on wasm every instruction is
  inside a function.

  The cost of that choice, stated rather than discovered later: --dce-why's
  proc-keyed chain does not work on this target, because the walk does not
  populate DceWhy/DceVia. --dce-report says what was dropped. }
procedure WasmDceRun;
var
  live    : array of Boolean;
  work    : array of Integer;
  workN, i, s, p, n, liveN, deadN: Integer;
  liveB, deadB, newN: Integer;

  { NAMED DISTINCTIVELY, and not for style. tools/forwardlint.py -- the
    FPC-seed hazard lint, which check_forwards.sh runs and which exists because
    pxx resolves across a unit while FPC resolves in source order -- collects
    every `procedure NAME` in the include chain INCLUDING NESTED ONES, with no
    notion of scope, and then flags any earlier textual use of that identifier
    whether it is a call or not. These two were `Mark` and `MarkProc` for one
    build, and `mark` is a local variable in pyparser.inc 38k lines earlier, so
    the lint reported a forward-reference violation that cannot exist: a nested
    routine is not visible outside its parent. A generic name on a nested
    routine is what makes that collide. }
  procedure WasmDceMark(slot: Integer);
  begin
    if (slot < 0) or (slot >= WasmFuncCount) then Exit;
    if live[slot] then Exit;
    live[slot] := True;
    work[workN] := slot;
    Inc(workN);
  end;

  procedure WasmDceMarkProc(pi: Integer);
  begin
    if (pi < 0) or (pi >= ProcCount) then Exit;
    WasmDceMark(WasmProcSlot[pi]);
  end;

begin
  WasmDceActive := False;
  if not DceEnabled then Exit;
  if TargetArch <> TARGET_WASM32 then Exit;
  if DebugInfo then begin DceReportLine('off: -g line/frame tables carry code offsets'); Exit; end;
  if EmitSharedMode then begin DceReportLine('off: --shared'); Exit; end;
  if WasmFuncCount = 0 then Exit;

  n := WasmFuncCount;
  SetLength(live, n);
  SetLength(work, n);
  for i := 0 to n - 1 do live[i] := False;
  workN := 0;

  { --- roots ------------------------------------------------------------- }

  { the program body. Emitted as one or more `main$N` chunks; the `main` a host
    calls is synthesised from these. }
  for i := 0 to WasmMainChunkCount - 1 do WasmDceMark(WasmMainChunk[i]);

  { the synthesised entry, whichever frontend produced it. Matched by EXPORT
    NAME rather than by remembering a slot, because the Pascal wrapper and the
    C entry are two different emitters and only one of them runs. }
  for i := 0 to WasmExpCount - 1 do
    if (WasmExpKind[i] = WEK_FUNC) and
       ((WasmExpName[i] = '_start') or (WasmExpName[i] = 'main')) then
      WasmDceMark(WasmExpIdx[i]);

  { every element-segment entry: address-taken, so reachable by call_indirect,
    which names a TYPE and not a function. This is the whole of the indirect
    call graph in one root set, and it is why a virtual method survives without
    this pass understanding dispatch. }
  for i := 0 to WasmTabCount - 1 do WasmDceMark(WasmTabElem[i]);

  { the graph-level roots dce.inc installs on every target. A VMT slot holds a
    table index here, so MethodFixups is already covered by the element segment
    above -- marked anyway, because "already covered" is a claim about
    WasmFinishMemory that this pass would rather not depend on. }
  for i := 0 to MethodFixCount - 1 do WasmDceMarkProc(MethodFixups[i].ProcIdx);
  for i := 0 to InitProcCount - 1 do WasmDceMarkProc(InitProcs[i]);
  for i := 0 to FiniProcCount - 1 do WasmDceMarkProc(FiniProcs[i]);
  WasmDceMarkProc(FiniRunnerProc);
  if ExceptionUsed then WasmDceMarkProc(FindProc('PXXUnhandledExit'));
  for i := 0 to EntryRootCount - 1 do WasmDceMarkProc(EntryRootProc[i]);
  for p := 0 to ProcCount - 1 do
    if ProcIsInterrupt[p] then WasmDceMarkProc(p);

  { --- reachability ------------------------------------------------------ }
  { One edge kind and one sweep. Every call to a defined function is recorded
    with its OWNER, by construction, at the moment the body was flushed -- so
    there is no address attribution here and no fixpoint over a second edge
    kind: an address taken on wasm is an element-segment entry, and those are
    roots above rather than edges. }
  while workN > 0 do
  begin
    Dec(workN);
    s := work[workN];
    for i := 0 to WasmCallRelLen - 1 do
      if WasmCallRelOwner[i] = s then WasmDceMark(WasmCallRelSlot[i]);
  end;

  { --- the surviving numbering ------------------------------------------- }
  { Ascending, so survivors keep their relative order and the function and code
    sections stay positionally parallel by walking the same way. }
  newN := 0;
  liveN := 0; deadN := 0; liveB := 0; deadB := 0;
  for i := 0 to n - 1 do
    if live[i] then
    begin
      WasmSlotNew[i] := newN; Inc(newN);
      Inc(liveN); liveB := liveB + WasmFuncCodeLen[i];
    end
    else
    begin
      WasmSlotNew[i] := -1;
      Inc(deadN); deadB := deadB + WasmFuncCodeLen[i];
    end;

  if deadN = 0 then
  begin
    DceReportLine('wasm32: ' + AIntToStr(liveN) + ' functions, none dead');
    Exit;
  end;
  WasmDceActive := True;
  DceReportLine('wasm32: functions ' + AIntToStr(n) + ' -> ' + AIntToStr(liveN) +
                ' (dropped ' + AIntToStr(deadN) + ')');
  DceReportLine('wasm32: body bytes ' + AIntToStr(liveB + deadB) + ' -> ' +
                AIntToStr(liveB));
end;

{ --- CLASS SLOTS ARE ROOTS ONLY WHILE A CLASS CAN EXIST --------------------
  A VMT / IMT / RTTI method slot is a root because a virtual call can reach it
  from anywhere -- but only through an INSTANCE or a class reference, and
  either one starts with code (or a data pointer) naming the class's tables:
  a constructor call loads the VMT, `is`/`as`/`on E: X` compare against it, an
  interface assignment captures an IMT, TypeInfo names the RTTI header. A
  program that never does any of those still carried every slot of every RTL
  class as a root: TInterfacedObject's _Release alone pinned ~11 KB of
  interface and finalizer runtime in a class-free ESP firmware.

  THE QUESTION IS ASKED PER CLASS. The class tables are nodes of the same
  reachability walk: a class is live once live code names its header, VMT or an
  IMT of its own (Fixups, GlobFix into the data part), once the tables of a live
  class point at it (its parent, a property's type), or once any data outside
  the RTTI does. Only then are the method slots in its tables roots. TypeInfo's
  headers and the class registry are nodes too: naming one makes every class it
  lists live. What cannot be laid to one class -- a slot or a pointer elsewhere
  in the RTTI -- counts as soon as any class is live. A NilPy signature record
  is a node of its own: it keeps its def once live code, or the method table of
  a live class, names it. Until 2026-12-25 every def of every imported module
  stayed, and with it all that they call.
  It was one question for the whole program until 2026-12-24, so a single
  Exception kept every method of every class of every unit used.
  feature-a-dce-drops-the-methods-of-a-class-nothing-names

  Every ELF target: code gets a data address only through Fixups and GlobFix,
  whatever instructions carry it (checked for aarch64 and arm32 2026-12-24). }
var
  DceWithholdClassSlots: Boolean;
  DceCostPass: Boolean;   { the --dce-cost pass is marking, not the real one }
  { Data[] ranges of the class tables, ascending. Node < UClsCount is that
    class; DceNodeReg, DceNodeLoose and one node per TypeInfo header, from
    DceNodeTi on, and one per NilPy signature record from DceNodeSig on, follow.
    Hard: a range code can
    name (the property and method arrays are only reached through a header). }
  DceRgS, DceRgE, DceRgNode: array of Integer;
  DceRgHard: array of Boolean;
  DceRgCount: Integer;
  DceNodeTi, DceNodeReg, DceNodeLoose, DceNodeSig, DceNodeCount: Integer;
  DceNodeLive: array of Boolean;
  { a class table named by code (owner = the body, or -1) }
  DceClsRefOwner, DceClsRefNode: array of Integer;
  DceClsRefCount: Integer;
  { ...and by data in another table: From points at To }
  DceClsEdgeFrom, DceClsEdgeTo: array of Integer;
  DceClsEdgeCount: Integer;
  DceSlotNode: array of Integer;   { MethodFixups[i]'s table }
  DceNodeNew: Boolean;             { a node came alive since its slots were last marked }

procedure DceRangeAdd(a, b, node: Integer; hard: Boolean);
begin
  if b <= a then Exit;
  if DceRgCount >= Length(DceRgS) then
  begin
    SetLength(DceRgS, 2 * DceRgCount + 64);
    SetLength(DceRgE, 2 * DceRgCount + 64);
    SetLength(DceRgNode, 2 * DceRgCount + 64);
    SetLength(DceRgHard, 2 * DceRgCount + 64);
  end;
  DceRgS[DceRgCount] := a;
  DceRgE[DceRgCount] := b;
  DceRgNode[DceRgCount] := node;
  DceRgHard[DceRgCount] := hard;
  Inc(DceRgCount);
end;

procedure DceRangeSort;
{ by start; a shell sort -- a few thousand rows, mostly ascending already }
var gap, i, j, a, b, n: Integer; h: Boolean;
begin
  gap := DceRgCount div 2;
  while gap > 0 do
  begin
    for i := gap to DceRgCount - 1 do
    begin
      a := DceRgS[i]; b := DceRgE[i]; n := DceRgNode[i]; h := DceRgHard[i];
      j := i;
      while j >= gap do
      begin
        if DceRgS[j - gap] <= a then Break;
        DceRgS[j] := DceRgS[j - gap]; DceRgE[j] := DceRgE[j - gap];
        DceRgNode[j] := DceRgNode[j - gap]; DceRgHard[j] := DceRgHard[j - gap];
        j := j - gap;
      end;
      DceRgS[j] := a; DceRgE[j] := b; DceRgNode[j] := n; DceRgHard[j] := h;
    end;
    gap := gap div 2;
  end;
end;

function DceRangeOf(x: Integer): Integer;
{ the row of the range x is in, or -1 }
var lo, hi, m: Integer;
begin
  Result := -1;
  lo := 0;
  hi := DceRgCount - 1;
  while lo <= hi do
  begin
    m := (lo + hi) div 2;
    if DceRgS[m] <= x then begin Result := m; lo := m + 1; end
    else hi := m - 1;
  end;
  if Result >= 0 then
    if x >= DceRgE[Result] then Result := -1;
end;

function DceInRtti(x: Integer): Boolean;
var k: Integer;
begin
  Result := True;
  if (x >= RttiSpanS) and (x < RttiSpanE) then Exit;
  if (x >= TiSpanS) and (x < TiSpanE) then Exit;
  Result := False;
  for k := 0 to RttiAllCount - 1 do
    if (x >= RttiAllS[k]) and (x < RttiAllE[k]) then begin Result := True; Exit; end;
end;

{ The ESP-family object WRITERS, not the ESP platform: hosted xtensa/riscv32
  objects (busybox per TU on Gibux, --platform=posix) go through the same two
  writers and the same reference tables. Rooting there kept TInterfacedObject's
  slots and the whole release chain behind them, ~14 KB in every C object
  (17,936 B of text for an empty TU, ~3.3 MB over busybox's 182).
  feature-xtensa-posix-objects-drop-unreferenced-class-slots }
function DceClassSlotsWithholdable: Boolean;
begin
  { i386 objects too: GRUB i386-pc's kernel carried TInterfacedObject's slots
    and the release chain behind them in every C object (~17 KB each), and
    the kernel came to 796 KB of text against gcc's 27 KB, which is over the
    0x68000 a BIOS core may occupy. x86-64 C objects carried the same 13 KB
    (GRUB x86_64-efi, every module). Both writers read MethodFixups after the
    compaction below, so a withheld slot stays 0 there as it does here.
    feature-i386-objects-drop-unreferenced-class-slots }
  Result := (TargetArch = TARGET_RISCV32) or (TargetArch = TARGET_XTENSA) or
            (TargetArch = TARGET_I386) or (TargetArch = TARGET_X86_64) or
            (TargetArch = TARGET_AARCH64) or (TargetArch = TARGET_ARM32);
end;

procedure DceClsRefAdd(owner, node: Integer);
begin
  if DceClsRefCount >= Length(DceClsRefOwner) then
  begin
    SetLength(DceClsRefOwner, 2 * DceClsRefCount + 256);
    SetLength(DceClsRefNode, 2 * DceClsRefCount + 256);
  end;
  DceClsRefOwner[DceClsRefCount] := owner;
  DceClsRefNode[DceClsRefCount] := node;
  Inc(DceClsRefCount);
end;

procedure DceClsCodeRef(codePos, dataOff: Integer);
{ code at codePos names Data[dataOff] }
var target, kind, r, k, owner: Integer; why: AnsiString;
begin
  owner := DceOwnerOf(codePos);
  case ResolveDataRefSentinel(dataOff, target, kind, why) of
    DATAREF_UNRESOLVED:
    begin
      for k := 0 to DceNodeCount - 1 do DceClsRefAdd(owner, k);
      Exit;
    end;
    DATAREF_DROP: Exit;
  end;
  r := DceRangeOf(target);
  if r >= 0 then
    if DceRgHard[r] then DceClsRefAdd(owner, DceRgNode[r]);
end;

procedure DceClsDataRef(dataPos, target: Integer);
{ the pointer at Data[dataPos] is to Data[target] }
var r, src: Integer;
begin
  r := DceRangeOf(target);
  if r < 0 then Exit;
  if not DceRgHard[r] then Exit;
  src := DceRangeOf(dataPos);
  if src >= 0 then src := DceRgNode[src]
  else if DceInRtti(dataPos) then src := DceNodeLoose
  else begin DceClsRefAdd(-1, DceRgNode[r]); Exit; end;
  if src = DceRgNode[r] then Exit;
  if DceClsEdgeCount >= Length(DceClsEdgeFrom) then
  begin
    SetLength(DceClsEdgeFrom, 2 * DceClsEdgeCount + 256);
    SetLength(DceClsEdgeTo, 2 * DceClsEdgeCount + 256);
  end;
  DceClsEdgeFrom[DceClsEdgeCount] := src;
  DceClsEdgeTo[DceClsEdgeCount] := DceRgNode[r];
  Inc(DceClsEdgeCount);
end;

function DceNodeName(node: Integer): AnsiString;
begin
  if node < UClsCount then Result := GetTokenStrFromRaw(UClsNOff[node], UClsNLen[node])
  else if node >= DceNodeSig then Result := '(signature of ' + Procs[node - DceNodeSig].Name + ')'
  else if node >= DceNodeTi then Result := '(TypeInfo ' + AIntToStr(node - DceNodeTi) + ')'
  else if node = DceNodeReg then Result := '(registry)'
  else Result := '(shared RTTI)';
end;

procedure DceClassSetup;
{ the ranges, references and edges, once per run; DceMarkAll walks them }
var i, k, n, last: Integer;
begin
  DceRgCount := 0;
  DceClsRefCount := 0;
  DceClsEdgeCount := 0;
  DceNodeReg := UClsCount;
  DceNodeLoose := UClsCount + 1;
  DceNodeTi := UClsCount + 2;
  DceNodeSig := DceNodeTi + TypeInfoReqCount;
  DceNodeCount := DceNodeSig + ProcCount;
  SetLength(DceNodeLive, DceNodeCount);
  last := RttiBodiesEnd;
  for k := UClsCount - 1 downto 0 do
  begin
    { a RECORD's RTTI is how a managed record is finalized; it makes no
      instance of any class }
    if UClsIsRecord[k] then Continue;
    if UClsVMTOffset[k] >= 0 then
    begin
      n := UClsVirtCount[k];
      if n < 1 then n := 1;
      i := 16;                                                          { layout/RTTI backlinks }
      i := i + 8 * ClassExtWords(k);
      DceRangeAdd(UClsVMTOffset[k] - i, UClsVMTOffset[k] + 8 * n, k, True);
    end;
    if UClsRTTIOff[k] >= 0 then
    begin
      DceRangeAdd(UClsRTTIOff[k], UClsRTTIOff[k] + RTTI_CLS_SIZE, k, True);
      if UClsRttiBodyS[k] >= 0 then
      begin
        DceRangeAdd(UClsRttiBodyS[k], last, k, False);
        last := UClsRttiBodyS[k];
      end;
    end;
  end;
  for k := 0 to IMTCount - 1 do
    DceRangeAdd(IMTOff[k], IMTOff[k] + 8 * UClsMCount[IMTIntf[k]] + 8, IMTClass[k], True);
  { a header and its type data end where the next header starts }
  last := TiSpanE;
  if TiSpanE > TiSpanS then
    for k := TypeInfoReqCount - 1 downto 0 do
      if TypeInfoReqOff[k] >= 0 then
      begin
        DceRangeAdd(TypeInfoReqOff[k], last, DceNodeTi + k, True);
        last := TypeInfoReqOff[k];
      end;
  if RTTIRegistryOff >= 0 then
    DceRangeAdd(RTTIRegistryOff, RTTIRegistryOff + 8 + 16 * RTTIRegistryCount, DceNodeReg, True);
  for k := 0 to ProcCount - 1 do
    if ProcSigOff[k] >= 0 then
      DceRangeAdd(ProcSigOff[k], ProcSigOff[k] + PYSIG_SIZE, DceNodeSig + k, True);
  DceRangeSort;
  if PxxDbgEnabled('a.dceranges') then
    for i := 0 to DceRgCount - 1 do
      WriteLn('PXXDBG a.dceranges ', DceRgS[i], '..', DceRgE[i], ' ', DceNodeName(DceRgNode[i]), ' ', DceRgHard[i]);
  for i := 0 to FixCount - 1 do
    DceClsCodeRef(Fixups[i].CodePos, Fixups[i].DataOff);
  for i := 0 to GlobFixCount - 1 do
    if SymOffIsData(GlobFix[i].BSSoff) then
      DceClsCodeRef(GlobFix[i].CodePos, SymOffDataPart(GlobFix[i].BSSoff));
  for i := 0 to DataPtrFixCount - 1 do
    DceClsDataRef(DataPtrFix[i].DataPos, DataPtrFix[i].TargetOff);
  for i := 0 to DataRelFixCount - 1 do
    DceClsDataRef(DataRelFixPos[i], DataRelFixTarget[i]);
  SetLength(DceSlotNode, MethodFixCount + 1);
  for i := 0 to MethodFixCount - 1 do
  begin
    k := DceRangeOf(MethodFixups[i].DataPos);
    if k >= 0 then DceSlotNode[i] := DceRgNode[k]
    else DceSlotNode[i] := DceNodeLoose;
  end;
end;

procedure DceNodeMark(node: Integer);
{ the tables that point on from it follow in DceClassRoots }
begin
  if DceNodeLive[node] then Exit;
  DceNodeLive[node] := True;
  if node < DceNodeSig then DceNodeLive[DceNodeLoose] := True;
  DceNodeNew := True;
end;

function DceCostNames(p: Integer): Boolean;
{ does --dce-cost=<substr> name this method? }
begin
  Result := (DceCostFilter <> '') and
            (Pos(LowerCase(DceCostFilter), LowerCase(Procs[p].Name)) > 0);
end;

function DceClassRoots: Boolean;
{ One pass over the class references, run when the walk has stopped: the
  classes live code now names, and their method slots. True if it marked
  anything (the walk must then continue). }
var i, w: Integer; again: Boolean;
begin
  Result := False;
  for i := 0 to DceClsRefCount - 1 do
    if not DceNodeLive[DceClsRefNode[i]] then
    begin
      if DceClsRefOwner[i] >= 0 then
        if not DceLive[DceClsRefOwner[i]] then Continue;
      if PxxDbgEnabled('a.dceclass') then
      begin
        Write('PXXDBG a.dceclass ', DceNodeName(DceClsRefNode[i]));
        if DceClsRefOwner[i] >= 0 then WriteLn(' named in ', Procs[DceClsRefOwner[i]].Name)
        else WriteLn(' named outside every body');
      end;
      DceNodeMark(DceClsRefNode[i]);
    end;
  if not DceNodeNew then Exit;
  DceNodeNew := False;
  repeat
    again := False;
    for i := 0 to DceClsEdgeCount - 1 do
      if DceNodeLive[DceClsEdgeFrom[i]] and not DceNodeLive[DceClsEdgeTo[i]] then
      begin
        DceNodeLive[DceClsEdgeTo[i]] := True;
        again := True;
        if PxxDbgEnabled('a.dceclass') then
          WriteLn('PXXDBG a.dceclass ', DceNodeName(DceClsEdgeTo[i]), ' pointed at by ', DceNodeName(DceClsEdgeFrom[i]));
      end;
  until not again;
  DceWhyNow := DCE_WHY_VMT;
  DceViaNow := -1;
  for i := 0 to MethodFixCount - 1 do
    if DceNodeLive[DceSlotNode[i]] then
    begin
      w := MethodFixups[i].ProcIdx;
      if DceCostPass and DceCostNames(w) then Continue;
      if DceSlotNode[i] >= DceNodeSig then DceWhyNow := DCE_WHY_PYSIG else DceWhyNow := DCE_WHY_VMT;
      if not DceLive[w] then begin DceMark(w); Result := True; end;
    end;
end;

{ CONDITIONAL ROOTS: an address taken in unowned code that keeps a body only
  if a WITNESS body is live, and is re-aimed at a small stand-in if not.

  The one use: NilPy's callable dispatch. pyeval's initialization installs
  @PyCallKey1 / @pyvar_callv0 into pylib's call hooks, and through them the
  whole generic call machinery (PyHostCall, PyDynMethL, the keyword and star
  binders) was live in every NilPy program: 314 KB of the rfid firmware's
  951 KB of riscv32 code, in a program that makes no callable value at all.
  The hooks only matter once one exists, and every routine that makes one takes
  @PyEvalDispatchMark (pylib.pas, beside its comment). So:
    - the witness live, or the target live anyway: the site keeps the target;
    - otherwise the site is re-aimed at PyCallKey1Lite / pyvar_callv0Lite.
  The decision is taken only when the rest of the walk has stopped, and undone
  if marking a Lite body makes the witness live after all, so it is final only
  at the fixpoint. Any of the five names missing (a Pascal program, a profile
  without pyeval): no conditional roots, the old rule.
  feature-nilpy-esp-code-size-blocks-dual-slot-ota }
function DceProcByName(const nm: AnsiString): Integer;
var i, hit: Integer;
begin
  hit := -1;
  i := 0;
  while i < ProcCount do
  begin
    if (Procs[i].BodyAddr >= 0) and (Procs[i].Name = nm) then
    begin
      if hit >= 0 then begin DceProcByName := -1; Exit; end;   { ambiguous: no rule }
      hit := i;
    end;
    Inc(i);
  end;
  DceProcByName := hit;
end;

procedure DceCondSetup;
begin
  DceCondN := 0;
  DceCondMark := DceProcByName('PyEvalDispatchMark');
  DceCondFull[0] := DceProcByName('PyCallKey1');
  DceCondLite[0] := DceProcByName('PyCallKey1Lite');
  DceCondFull[1] := DceProcByName('pyvar_callv0');
  DceCondLite[1] := DceProcByName('pyvar_callv0Lite');
  if (DceCondMark >= 0) and (DceCondFull[0] >= 0) and (DceCondLite[0] >= 0) and
     (DceCondFull[1] >= 0) and (DceCondLite[1] >= 0) then
    DceCondN := 2;
end;

function DceCondIndex(p: Integer): Integer;
var k: Integer;
begin
  DceCondIndex := -1;
  k := 0;
  while k < DceCondN do
  begin
    if DceCondFull[k] = p then begin DceCondIndex := k; Exit; end;
    Inc(k);
  end;
end;

{ One pass over the conditional sites, run when the walk has stopped. True if
  it marked anything (the walk must then continue). }
function DceCondRoots: Boolean;
var i, k, full: Integer;
begin
  DceCondRoots := False;
  DceWhyNow := DCE_WHY_PROCADDR;
  DceViaNow := -1;
  i := 0;
  while i < ProcAddrFixCount do
  begin
    if DceProcAddrLite[i] <> -1 then
    begin
      full := ProcAddrFix[i].ProcIdx;
      k := DceCondIndex(full);
      if DceLive[full] then
        DceProcAddrLite[i] := -1
      else if DceLive[DceCondMark] then
      begin
        DceProcAddrLite[i] := -1;
        DceMark(full);
        DceCondRoots := True;
      end
      else if DceProcAddrLite[i] = -2 then
      begin
        DceProcAddrLite[i] := DceCondLite[k];
        if not DceLive[DceCondLite[k]] then
        begin
          DceMark(DceCondLite[k]);
          DceCondRoots := True;
        end;
      end;
    end;
    Inc(i);
  end;
end;

procedure DceMarkAll(suppressVmt: Boolean);
{ Install the roots and run the reachability fixpoint. Leaves the answer in
  DceLive/DceWhy/DceVia and touches NOTHING that is emitted.

  EXTRACTED FROM DceRun 2026-09-22 (frankb-8e) SO IT CAN BE RUN TWICE. It was
  inline in the middle of a 730-line procedure, which is the only thing that
  made the differential below hard; the code itself was already re-runnable and
  is unchanged apart from the two marked spots. Three properties make a second
  run correct, and all three were here before this move:
    * it RESETS everything it uses -- DceLive/DceWhy/DceVia in the first loop,
      DceWorkCount, DceViaNow, and DceEdgeHead before the counting sort -- so
      there is no saved state to restore;
    * DceMark only ever SETS (it returns early if already live), so withholding
      a root can only shrink the live set, never move a body between reasons
      in a way that invents one;
    * nothing it reads is mutated by DceRun until the removable-ranges phase,
      which is why this must be called BEFORE that and never after.
  The real pass must therefore be the LAST call, because DceLive is what the
  ranges phase consumes.

  COST: a second call roughly doubles the pass. DceRangeHoldsStub is
  O(stubs x coderefs) per body and DceOwnerOf is a binary search per fixup, and
  both are recomputed. That is why the second run happens only under
  --dce-cost and never by default. }
var i, j, p, owner, a, b, slot: Integer; progressed: Boolean;
begin
  { --- roots ------------------------------------------------------------- }
  i := 0;
  while i < ProcCount do
  begin
    DceLive[i] := False; DceWhy[i] := DCE_WHY_UNSET; DceVia[i] := -1;
    Inc(i);
  end;
  DceNodeNew := False;
  DceCostPass := suppressVmt;
  if DceWithholdClassSlots then
    for i := 0 to DceNodeCount - 1 do DceNodeLive[i] := False;
  DceWorkCount := 0;
  DceViaNow := -1;   { every loop below installs a ROOT; only the walk sets a via }
  { An address in a VMT / RTTI / interface table can be called from anywhere --
    one marking rule, and it is unchanged. What is no longer one thing is the
    REASON REPORTED: the array carries MFK_* per fixup now, because this loop
    was the place five unrelated mechanisms became one row in --dce-why. See
    the DCE_WHY_IMT..DCE_WHY_PYSIG block in defs.inc for why that matters to
    the unreferenced-class question. DceWhyNow is set PER FIXUP inside the
    loop, not once before it. }
  i := 0;
  while i < MethodFixCount do
  begin
    { THE ONE SUPPRESSIBLE ROOT, and it is suppressible only for MEASUREMENT.
      --dce-cost=<substr> runs this whole routine twice: once with the VMT/RTTI
      slots of the named methods withheld, then once for real. The difference
      between the two live totals is what those slots actually cost, which is
      NOT what a subtree sum would say -- a body reachable both from a slot and
      from somewhere else is in the subtree and costs nothing. }
    DceWhyNow := DCE_WHY_VMT;   {STAGE2}
    if DceWithholdClassSlots then
      { a root only once live code names the class: DceClassRoots }
    else if suppressVmt and DceCostNames(MethodFixups[i].ProcIdx) then
      { withheld for this measurement pass }
    else
      DceMark(MethodFixups[i].ProcIdx);
    Inc(i);
  end;
  { @proc: the same argument, BUT ONLY WHERE THE TAKING SITE IS NOT IN A BODY.
    "an address in a table can be called from anywhere" is true of an address
    that is actually WRITTEN somewhere; an `@proc` sitting in a body this same
    pass is about to delete writes nothing, because the code that would store
    it never runs. Rooting on it unconditionally is a claim about the SOURCE
    when the pass has the answer about the IMAGE.
    Measured 2026-09-20 on examples/esp32/nilpy-c3: the ONE site taking
    @PyBodyTramp is inside EvalPyStmts, which DCE itself drops -- and that
    single root was holding the whole runtime eval() tree live in a program
    that never calls eval.
    So an @proc inside a body is an EDGE (owner -> target), resolved in the
    fixpoint below; only an @proc in code no body owns is a root here.
    SOUNDNESS, and it rests on one thing: a body kept because something jumps
    INTO it is marked live above, so its `@proc` sites have a live owner and
    still root their targets. Without that loop this would leave a retained
    body holding the address of a removed one. }
  SetLength(DceProcAddrOwner, ProcAddrFixCount + 1);
  SetLength(DceProcAddrLite, ProcAddrFixCount + 1);
  DceCondSetup;
  DceWhyNow := DCE_WHY_PROCADDR;
  i := 0;
  while i < ProcAddrFixCount do
  begin
    owner := DceOwnerOf(ProcAddrFix[i].CodePos);
    DceProcAddrOwner[i] := owner;
    DceProcAddrLite[i] := -1;
    { pyeval's hook installs are in its initialization section, which is a body
      of its own and always a root }
    if (owner < 0) or (Copy(Procs[owner].Name, 1, 7) = '__init_') then
      if DceCondIndex(ProcAddrFix[i].ProcIdx) >= 0 then
        DceProcAddrLite[i] := -2;   { decided by DceCondRoots at the fixpoint }
    if (owner < 0) and (DceProcAddrLite[i] = -1) then
      DceMark(ProcAddrFix[i].ProcIdx);
    Inc(i);
  end;
  { A function a C initialiser baked into .data points at (CStaticDataMode):
    the slot is written, unconditionally, so this is a root like a VMT slot. }
  i := 0;
  while i < CDRCount do
  begin
    if (CDRKind[i] = CDR_PROC) and (AsmSecGlobAt(CDRPos[i]) < 0) then DceMark(CDRTarget[i]);
    Inc(i);
  end;
  DceWhyNow := DCE_WHY_IRAM;
  i := 0;
  while i < IramCallFixCount do begin DceMark(IramCallFix[i].ProcIdx); Inc(i); end;
  { An `interrupt;` body is a ROOT: hardware enters it through a vector table
    and no call edge or @proc leads to it. Until the compiler emitted that
    table a program had to write `@MyIsr` itself to install one, so every such
    body was reachable as DCE_WHY_PROCADDR and this root was never needed --
    the gap existed and was masked by the very awkwardness the table removes.
    The first program that simply declared one and took a trap would otherwise
    have had its handler deleted and its vector pointed at the hole. }
  DceWhyNow := DCE_WHY_VECTOR;
  i := 0;
  while i < ProcCount do
  begin
    if (i < Length(ProcIsInterrupt)) and ProcIsInterrupt[i] then DceMark(i);
    Inc(i);
  end;
  DceWhyNow := DCE_WHY_INIT;
  i := 0;
  while i < InitProcCount do begin DceMark(InitProcs[i]); Inc(i); end;
  { an entry stub's hand-patched call -- the C frontend's `main`, and its
    pre-main initializer shell. See RecordEntryRoot for why a CallFix edge
    cannot exist for these. }
  DceWhyNow := DCE_WHY_ENTRY;
  i := 0;
  while i < EntryRootCount do begin DceMark(EntryRootProc[i]); Inc(i); end;
  { NOTHING RUNS FINALIZERS IN A FREESTANDING OBJECT WITHOUT A main: its fini
    thunk does not call the runner (cparser.inc, finiRunner) and there is no
    entry stub to. Rooting them kept pxxcio's exit path -- __pxx_atexit_run
    and PXXNilRef, ~700 B -- in every such object; GRUB i386-pc's kernel has
    28 of them and a hard size limit. feature-i386-objects-drop-unreferenced-class-slots
    A main does not change that: a freestanding main is a function like any
    other (Linux's 16-bit setup calls its own from header.S), and nothing in
    its body calls the runner without an edge DCE sees. }
  if not (EmitObjMode and FreestandingMode and (FiniThunkOff < 0) and
          (EntryRootCount = 0)) then
  begin
    DceWhyNow := DCE_WHY_FINI;
    i := 0;
    while i < FiniProcCount do begin DceMark(FiniProcs[i]); Inc(i); end;
    DceWhyNow := DCE_WHY_FINIRUN;
    DceMark(FiniRunnerProc);
  end;
  { AN OBJECT'S CALLERS ARE NOT IN THE OBJECT. Everything this object exports is
    reachable by definition -- that is what exporting means -- and no edge inside
    the image says so. Without this loop the pass is correct and useless: it
    would root an --emit-obj object at its initialisers and drop every cdecl
    routine the object was built to provide.

    ObjProcIsExported is the object writer's own predicate, deliberately, so the
    root set and the GLOBAL symbol block cannot disagree about who is visible.
    They must not: a proc dropped here gets BodyAddr := -1, ObjProcIsDefined
    reads that, and the symbol quietly stops being emitted -- a link that fails
    on `undefined reference` if you are lucky and resolves to another object's
    copy if you are not. }
  { A dynamic executable's exports (PlanDynamicExports, elfwriter.inc): a
    definition a DT_NEEDED library names is called FROM the library, so no
    edge in the image reaches it. bug-c-a-dynamic-executable-does-not-export-
    what-its-shared-libraries-reference }
  PlanDynamicExportsForDce;
  if DynExportCount > 0 then
  begin
    DceWhyNow := DCE_WHY_EXPORT;
    for j := 0 to DynExportCount - 1 do DceMark(DynExportProc[j]);
  end;
  if EmitObjMode then
  begin
    DceWhyNow := DCE_WHY_EXPORT;
    i := 0;
    while i < ProcCount do
    begin
      { ...except the Pascal runtime's weak copies: exported so that the
        linker can keep ONE, not because anything outside calls them. A
        helper this object never reaches is not this object's to provide
        (ObjProcIsBuiltinRtl; toybox's objects went 15 MB -> 52 MB rooted). }
      { ...and crtl's weak `__pxx_` helpers (stdarg.c's __pxx_va_arg_*,
        8.5 KB): pxx's own calls, never a C API, so an object that calls one
        reaches its copy through that call. Rooted, every i386 object of
        Linux's 16-bit setup carried them past its 32 KB limit. i386 only,
        and never under --shared-runtime: the runtime that --link builds and
        caches must export every helper, and its units call
        __pxx_builtin_clz32 and the rest across objects (a census row and
        c_shared_runtime_main lost 23 of them when this applied everywhere). }
      if ObjProcIsDefined(i) and ObjProcIsExported(i) and
         not ObjProcIsBuiltinRtl(i) and
         not ((TargetArch = TARGET_I386) and (not SharedRuntime) and
              (Copy(Procs[i].Name, 1, 6) = '__pxx_') and
              (i < Length(ProcObjRuntimeCopy)) and ProcObjRuntimeCopy[i]) then DceMark(i);
      Inc(i);
    end;
    { ...and a C function that said __attribute__((used)): nothing here calls
      it, something outside finds it by its symbol (GRUB's grub_mod_init). }
    for j := 0 to CUsedProcCount - 1 do
      if ObjProcIsDefined(CUsedProcs[j]) then DceMark(CUsedProcs[j]);
    { ...and the target of a C alias (`__attribute__((alias("t")))`, or
      file-scope asm `a = t`): the alias is exported, its body is t's, and t
      may be `static` with no caller of its own -- dhcpcd's setproctitle_impl,
      which this pass dropped and the writer then refused as undefined.
      bug-c-the-alias-attribute-was-ignored }
    for j := 0 to CFsaAliasCount - 1 do
    begin
      i := 0;
      while i < ProcCount do
      begin
        if (Procs[i].Name = CFsaAliasTarget[j]) and ObjProcIsDefined(i) then DceMark(i);
        Inc(i);
      end;
    end;
  end;
  { A BODY THAT HOLDS A STUB TARGET IS A ROOT, NOT MERELY A BODY THAT SURVIVES.
    The range loop below already refuses to drop one -- something jumps into
    the middle of it, so its bytes have to stay -- and until 2026-09-19 that
    was the whole rule. It is half of one: code that stays in the image and
    can be entered is code that RUNS, so the calls it makes are live edges. A
    body kept that way but never marked kept its call sites through the
    compaction (they are not inside a removed range) while their callees were
    dropped for want of an edge, and ApplyCallFixups said `unresolved forward:
    PyUserObjGetattrTry` -- pylib's two `hasattr` helpers, both kept for a stub
    target, both calling a body nothing else reaches.

    Marking it here rather than keeping it there is what closes the gap,
    because a decision taken AFTER the fixpoint cannot feed the fixpoint. The
    keep branch below stays as a second line: it is unreachable for anything
    this loop marks, and it is what would catch a stub target this loop's
    range arithmetic did not see.

    NOT riscv32's bug, though riscv32 IDF is where it was found: nothing in
    either half is target-specific. What differs per target is only WHICH
    bodies end up kept-but-dead, so the same program builds on x86-64 and
    xtensa and refuses here.
    bug-a-dce-drops-a-called-body-on-the-riscv32-idf-profile }
  DceWhyNow := DCE_WHY_STUB;
  slot := 0;
  while slot < DceOrderCount do
  begin
    p := DceOrder[slot];
    a := Procs[p].BodyAddr;
    b := DceBodyEnd(slot);
    if (b > a) and DceRangeHoldsStub(a, b) then DceMark(p);
    Inc(slot);
  end;

  { a call from code that is never dropped -- the entry stub, the runtime stubs,
    the main body -- is a root by definition }
  DceWhyNow := DCE_WHY_FREECODE;
  i := 0;
  while i < CallFixCount do
  begin
    owner := DceOwnerOf(CallFix[i].CodePos);
    DceCallOwner[i] := owner;
    if owner < 0 then DceMark(CallFix[i].ProcIdx);
    Inc(i);
  end;

  { --- edges: counting-sort CallFix by owning proc ------------------------ }
  i := 0;
  while i <= ProcCount do begin DceEdgeHead[i] := 0; Inc(i); end;
  i := 0;
  while i < CallFixCount do
  begin
    if DceCallOwner[i] >= 0 then
      DceEdgeHead[DceCallOwner[i]] := DceEdgeHead[DceCallOwner[i]] + 1;
    Inc(i);
  end;
  a := 0;
  i := 0;
  while i <= ProcCount do
  begin
    b := DceEdgeHead[i];
    DceEdgeHead[i] := a;
    a := a + b;
    Inc(i);
  end;
  i := 0;
  while i < CallFixCount do
  begin
    owner := DceCallOwner[i];
    if owner >= 0 then
    begin
      DceEdgeTo[DceEdgeHead[owner]] := CallFix[i].ProcIdx;
      DceEdgeHead[owner] := DceEdgeHead[owner] + 1;
    end;
    Inc(i);
  end;
  { DceEdgeHead[p] now points PAST p's edges, i.e. it is p's end and
    DceEdgeHead[p-1] is its start -- the standard counting-sort shift, read
    backwards instead of shifting the array. }

  if not suppressVmt then DceReachReport;

  { --- reachability ------------------------------------------------------- }
  { Two edge kinds, so two nested loops: the call walk drains its worklist,
    then the @proc sweep asks whether any address-taking site has BECOME owned
    by a live body, and anything it marks feeds the walk again. It terminates
    because both only ever mark, never unmark, and there are finitely many
    bodies. In practice it is two or three sweeps. }
  repeat
    DceWhyNow := DCE_WHY_CALL;
    while DceWorkCount > 0 do
    begin
      Dec(DceWorkCount);
      p := DceWork[DceWorkCount];
      if p = 0 then a := 0 else a := DceEdgeHead[p - 1];
      b := DceEdgeHead[p];
      i := a;
      DceViaNow := p;   { whoever this walk reaches was reached BY p }
      while i < b do begin DceMark(DceEdgeTo[i]); Inc(i); end;
    end;
    progressed := False;
    DceWhyNow := DCE_WHY_PAEDGE;
    i := 0;
    while i < ProcAddrFixCount do
    begin
      owner := DceProcAddrOwner[i];
      if (owner >= 0) and (DceProcAddrLite[i] = -1) and DceLive[owner] and
         not DceLive[ProcAddrFix[i].ProcIdx] then
      begin
        DceViaNow := owner;
        DceMark(ProcAddrFix[i].ProcIdx);
        progressed := True;
      end;
      Inc(i);
    end;
    if (not progressed) and (DceCondN > 0) then progressed := DceCondRoots;
    if (not progressed) and DceWithholdClassSlots then progressed := DceClassRoots;
  until not progressed;
end;

procedure DceCutCalls(const fromName, toName: AnsiString; seen: Boolean; const why: AnsiString; nop: Integer);
{ Re-aim the calls to toName made from inside fromName ('' = from anywhere)
  at nop, unless `seen` says the arm holding them can be selected. }
var i, src, tgt, n: Integer;
begin
  if seen then Exit;
  tgt := FindProc(toName);
  if tgt < 0 then Exit;
  src := -1;
  if fromName <> '' then
  begin
    src := FindProc(fromName);
    if (src < 0) or (Procs[src].BodyAddr < 0) then Exit;
  end;
  n := 0;
  for i := 0 to CallFixCount - 1 do
    if (CallFix[i].ProcIdx = tgt) and
       ((src < 0) or (DceOwnerOf(CallFix[i].CodePos) = src)) then
    begin
      CallFix[i].ProcIdx := nop;
      { AND FORGET THE BODY IT WAS AIMED AT. A call to a body already emitted
        (a BACKWARD call) records that body's address in CallFixTarget, and
        ApplyCallFixups prefers it to the proc row -- so re-aiming ProcIdx
        alone left the site on the dropped callee's old address, which after
        the compaction is whatever body follows it. PXXClassFinalize's cut
        call to PXXClassMgmtRun (defined just above it) became a call to
        PXXClassFinalize ITSELF: every Free of a class with a managed field
        recursed until the stack ran out, on ESP32-C3 hardware and under QEMU
        (json.loads, from the rfid project). The older cuts all pointed
        forward and never had a target recorded.
        bug-a-a-dce-cut-backward-call-keeps-its-old-target-and-recurses-on-esp }
      CallFixTarget[i] := -1;
      Inc(n);
    end;
  if n > 0 then
  begin
    if fromName = '' then
      DceReportLine('cut: ' + AIntToStr(n) + ' calls to ' + toName + ' -- ' + why)
    else
      DceReportLine('cut: ' + fromName + ' -> ' + toName + ' (' + AIntToStr(n) + ') -- ' + why);
  end;
end;

procedure DceCutDeadKindArms;
{ A DISPATCH ARM NO DESCRIPTOR CAN SELECT IS A CALL THAT NEVER RUNS.
  PXXRecordRelease and PXXRecordRetain walk a layout descriptor and switch on
  each member's kind; the kind is DATA, so to this pass every arm's call is an
  unconditional edge. The variant arm (kind 5, PXXVarClear/PXXVarRetain) and
  the NilPy object arm (kind 6, PXXObjRelease) hold the variant runtime, the
  NilPy object runtime and through them most of the interface runtime -- about
  6 KB of riscv32 .text in a program that has no variant, no NilPy object and
  no interface member anywhere. PXXRecordRetainIntf/ReleaseIntf do nothing at
  all without a kind-4 member, so every call to them goes.

  Every member kind is written by the two descriptor writers in rtti_emit.inc,
  which record it in DescKindSeen; no descriptor is built at run time. The cut
  call sites are re-aimed at PXXDceNoCall, an empty runtime procedure, BEFORE
  the marking, so the edges the fixpoint sees are the ones the image keeps.
  A call to the same targets from anywhere else still roots them.

  Gated with the class slots (DceClassSlotsWithholdable): the reasoning is not
  target-specific, but this is where it was measured. }
var nop: Integer;
begin
  if not DceClassSlotsWithholdable then Exit;
  nop := FindProc('PXXDceNoCall');
  if (nop < 0) or (Procs[nop].BodyAddr < 0) then Exit;
  DceCutCalls('PXXRecordRelease', 'PXXObjRelease', DescKindSeen[6], 'no member descriptor has kind 6', nop);
  DceCutCalls('PXXRecordRelease', 'PXXVarClear', DescKindSeen[5], 'no member descriptor has kind 5', nop);
  DceCutCalls('PXXRecordRetain', 'PXXVarRetain', DescKindSeen[5], 'no member descriptor has kind 5', nop);
  DceCutCalls('', 'PXXRecordReleaseIntf', DescKindSeen[4], 'no member descriptor has kind 4', nop);
  DceCutCalls('', 'PXXRecordRetainIntf', DescKindSeen[4], 'no member descriptor has kind 4', nop);
  { kind 8: PXXClassFinalize's management-operator walk, ~0.9 KB of riscv32
    .text in every program that has a class and no such field.
    feature-pascal-management-operators-on-a-class-field }
  DceCutCalls('PXXClassFinalize', 'PXXClassMgmtRun', DescKindSeen[8], 'no member descriptor has kind 8', nop);
  { the container element walks: baseKind comes only from ManagedElemKind }
  DceCutCalls('PXXDynArrayReleaseDepth', 'PXXVarClear', ElemKindSeen[6], 'no element kind 6', nop);
  DceCutCalls('PXXDynArrayReleaseDepth', 'PXXIntfRelease', ElemKindSeen[4], 'no element kind 4', nop);
  DceCutCalls('PXXArrayReleaseImmediate', 'PXXVarReleasePayload', ElemKindSeen[6], 'no element kind 6', nop);
  DceCutCalls('PXXArrayReleaseImmediate', 'PXXIntfRelease', ElemKindSeen[4], 'no element kind 4', nop);
  DceCutCalls('PXXDynArrayRetainImmediate', 'PXXVarRetain', ElemKindSeen[6], 'no element kind 6', nop);
  DceCutCalls('PXXDynArrayRetainImmediate', 'PXXIntfAddRef', ElemKindSeen[4], 'no element kind 4', nop);
  { NilPy's call through a value, one form per parameter count: 14 KB }
  DceCutCalls('PyBoundCallStarSig', 'PyBoundCallWide', PySigWideSeen, 'no function has nine parameters', nop);
end;

{ ---- i386 C: shrink a LIVE body (I386ShrinkBody) -------------------------

  The removed-range machinery above squeezes out dead bodies and remaps every
  recorded code position. The same ranges can sit INSIDE a live body, as long
  as every branch that crosses one is re-aimed -- and the branches inside a
  body are exactly what nothing records (they were resolved in place). So a
  conservative decoder walks the body first: it must understand every
  instruction (anything else leaves the body alone), it reports which
  registers each one names, and it finds every relative branch. Then:

  - a callee-saved register (ebx, esi, edi) that nothing in the body names
    loses its store in the prologue and its reload in every epilogue (the
    psABI only asks that it be preserved, and an untouched one is);
  - the prologue's `sub esp, imm32` becomes `sub esp, imm8` when it fits;
  - a `jmp rel32` / `jcc rel32` whose target is in reach of a rel8 before
    anything moves (and so after) becomes the rel8 form;
  - every relative branch inside the body is re-aimed once all the ranges
    are known (I386SbPatchBranches), before the bytes move.

  What leaves a body alone: an inline asm clobber of ebx/esi/edi (it leaves no
  trace in the bytes), a label's address (computed goto), any PC-relative
  fixup in it (a PIC anchor's delta would cross a range), a branch out of it
  that no table records, an indirect jump, or one instruction the decoder
  does not know. Recorded fixups (CallFix, CodeRef, ...) stay DceRun's: their
  displacement is re-computed from the remapped positions as before. }

var
  I386SbFixed: array of Boolean;     { bytes a recorded fixup will rewrite }
  I386SbFixedOk: Boolean;
  I386SbBrSrc, I386SbBrPos, I386SbBrSize, I386SbBrTgt: array of Integer;
  I386SbBrShort: array of Boolean;
  I386SbBrCount: Integer;
  I386SbSaved, I386SbBodies: Integer;

procedure I386SbMarkFixed(pos: Integer);
var k: Integer;
begin
  for k := pos to pos + 3 do
    if (k >= 0) and (k < Length(I386SbFixed)) then I386SbFixed[k] := True;
end;

procedure I386SbBuildFixed;
var i: Integer;
begin
  I386SbFixedOk := True;
  SetLength(I386SbFixed, CodeLen + 8);
  for i := 0 to CodeLen + 7 do I386SbFixed[i] := False;
  for i := 0 to CallFixCount - 1 do I386SbMarkFixed(CallFix[i].CodePos);
  for i := 0 to CodeRefCount - 1 do I386SbMarkFixed(CodeRefPos[i]);
  for i := 0 to IramCallFixCount - 1 do I386SbMarkFixed(IramCallFix[i].CodePos);
  for i := 0 to DynCallCount - 1 do I386SbMarkFixed(DynCallCodePos[i]);
  for i := 0 to LibcSyscallCallCount - 1 do I386SbMarkFixed(LibcSyscallCallPos[i]);
  for i := 0 to ProcAddrFixCount - 1 do I386SbMarkFixed(ProcAddrFix[i].CodePos);
  for i := 0 to FixCount - 1 do I386SbMarkFixed(Fixups[i].CodePos);
  for i := 0 to GlobFixCount - 1 do I386SbMarkFixed(GlobFix[i].CodePos);
end;

function I386SbPcRelIn(a, b: Integer): Boolean;
{ a PC-relative fixup inside [a, b): its anchor delta would cross a range }
var i: Integer;
begin
  Result := True;
  for i := 0 to GlobFixCount - 1 do
    if (GlobFix[i].CodePos >= a) and (GlobFix[i].CodePos < b) and GlobFixPCRel[i] then Exit;
  for i := 0 to FixCount - 1 do
    if (Fixups[i].CodePos >= a) and (Fixups[i].CodePos < b) and FixupPCRel[i] then Exit;
  for i := 0 to ProcAddrFixCount - 1 do
    if (ProcAddrFix[i].CodePos >= a) and (ProcAddrFix[i].CodePos < b) and ProcAddrPCRel[i] then Exit;
  for i := 0 to DynCallCount - 1 do
    if (DynCallCodePos[i] >= a) and (DynCallCodePos[i] < b) and DynCallPCRel[i] then Exit;
  for i := 0 to CallFixCount - 1 do
    if (CallFix[i].CodePos >= a) and (CallFix[i].CodePos < b) and (CallFixAnchor[i] >= 0) then Exit;
  for i := 0 to CodeRefCount - 1 do
    if (CodeRefPos[i] >= a) and (CodeRefPos[i] < b) and (CodeRefAnchor[i] >= 0) then Exit;
  Result := False;
end;

function I386SbGroupOk(pos, lim, op: Integer; var l0, l1, l2: Integer): Boolean;
{ The three-instruction store (op $89) or reload (op $8B) group at pos:
  ebx, esi, edi against [ebp+disp]. Their lengths, or False. }
var k, len, mm, jp, js, mr: Integer;
begin
  Result := False;
  l0 := 0; l1 := 0; l2 := 0;
  for k := 0 to 2 do
  begin
    if I386SbB(pos, lim) <> op then Exit;
    mr := I386SbB(pos + 1, lim);
    if mr < 0 then Exit;
    if (mr and 7) <> 5 then Exit;
    if ((mr shr 6) <> 1) and ((mr shr 6) <> 2) then Exit;
    if k = 0 then begin if ((mr shr 3) and 7) <> 3 then Exit; end
    else if k = 1 then begin if ((mr shr 3) and 7) <> 6 then Exit; end
    else if ((mr shr 3) and 7) <> 7 then Exit;
    mm := 0;
    if not I386SbInsn(pos, lim, len, mm, jp, js) then Exit;
    if k = 0 then l0 := len else if k = 1 then l1 := len else l2 := len;
    pos := pos + len;
  end;
  Result := True;
end;

procedure I386SbAddRange(s, e: Integer; var gotB: Integer);
begin
  if e <= s then Exit;
  if DceRemCount >= Length(DceRemStart) then
  begin
    SetLength(DceRemStart, 2 * DceRemCount + 64);
    SetLength(DceRemEnd, 2 * DceRemCount + 64);
    SetLength(DceRemDrop, 2 * DceRemCount + 64);
  end;
  DceRemStart[DceRemCount] := s;
  DceRemEnd[DceRemCount] := e;
  DceRemDrop[DceRemCount] := gotB;
  Inc(DceRemCount);
  gotB := gotB + (e - s);
  I386SbSaved := I386SbSaved + (e - s);
end;

procedure I386SbWhy(p: Integer; const why: AnsiString);
begin
  if PxxDbgEnabled('i386.shrink') then
    writeln(StdErr, 'i386.shrink: ', Procs[p].Name, ': ', why);
end;

function I386RlD8(p: Integer): Integer;
begin
  Result := Code[p];
  if Result > 127 then Result := Result - 256;
end;

function I386RlRegForm(pos, lim: Integer; var mr, w: Integer): Boolean;
{ The instruction at pos has a ModRM at mr whose memory operand can become a
  register (mod 11) with the same meaning, w = the operand's width in bytes.
  False for everything else, which then counts as an access of unknown size:
  lea, x87, SSE, bt with a register bit offset (a memory operand reaches
  past the dword, a register wraps), lock, rep, segment and size overrides. }
var q, op, op2, rg: Integer;
    o16: Boolean;
begin
  Result := False;
  w := 4;
  q := pos;
  o16 := False;
  while (q < lim) and (Code[q] = $66) do begin o16 := True; Inc(q); end;
  if q >= lim then Exit;
  op := Code[q];
  if o16 then w := 2;
  if op = $0F then
  begin
    if q + 2 >= lim then Exit;
    op2 := Code[q + 1];
    if mr <> q + 2 then Exit;
    if op2 = $AF then Result := True
    else if (op2 >= $40) and (op2 <= $4F) then Result := True
    else if (op2 >= $90) and (op2 <= $9F) then begin w := 1; Result := True; end
    else if (op2 = $B6) or (op2 = $BE) then begin w := 1; Result := True; end
    else if (op2 = $B7) or (op2 = $BF) then begin w := 2; Result := True; end
    else if (op2 = $BC) or (op2 = $BD) then Result := True
    else if (op2 = $A4) or (op2 = $A5) or (op2 = $AC) or (op2 = $AD) then Result := True
    else if op2 = $BA then Result := ((Code[mr] shr 3) and 7) >= 4;
    Exit;
  end;
  if mr <> q + 1 then Exit;
  rg := (Code[mr] shr 3) and 7;
  if (op <= $3F) and ((op and 7) <= 3) then
  begin
    if (op and 1) = 0 then w := 1;
    Result := True;
  end
  else if (op >= $84) and (op <= $8B) then
  begin
    if (op and 1) = 0 then w := 1;
    Result := True;
  end
  else if (op = $80) or (op = $81) or (op = $83) then
  begin
    if op = $80 then w := 1;
    Result := True;
  end
  else if (op = $C0) or (op = $C1) or ((op >= $D0) and (op <= $D3)) then
  begin
    if (op = $C0) or (op = $D0) or (op = $D2) then w := 1;
    Result := True;
  end
  else if ((op = $C6) or (op = $C7)) and (rg = 0) then
  begin
    if op = $C6 then w := 1;
    Result := True;
  end
  else if (op = $F6) or (op = $F7) then
  begin
    if op = $F6 then w := 1;
    Result := rg <> 1;
  end
  else if op = $FE then begin w := 1; Result := rg <= 1; end
  else if op = $FF then Result := (rg <= 2) or (rg = 4) or (rg = 6)
  else if (op = $8F) and (rg = 0) then Result := True
  else if (op = $69) or (op = $6B) then Result := True;
end;

procedure I386RlPromote(p, a, b, stEnd, nRest: Integer; var m: Integer; var rs, re: array of Integer; var nr: Integer);
{ REGISTER HOMES FOR LOCALS. The frame slots I386RlNote found in the IR,
  checked against the finished bytes of the body: every instruction that
  touches the slot names it as [ebp+d] at exactly its offset, with a width no
  larger than the slot, through a form whose register version means the same
  (I386RlRegForm). Anything else that overlaps the slot -- an access of
  another width, an indexed or unknown form -- keeps it in memory. The slots
  that pass take ebx, esi and edi as far as the body leaves them unused (m),
  the most-accessed first; a slot read or written a byte at a time needs
  ebx (bl), the only one with a byte form. Each access then gets ModRM
  11/reg/R and loses its displacement, a removal range like any other; the
  register is added to m, so the prologue's save and the epilogue's restore
  of it stay. A local in a register keeps its value for the whole body: its
  first access is a store or the program reads an indeterminate value, and
  ebx/esi/edi survive every call. }
const MAXC = 64;
var
  coff, csz, ccnt, creg: array[0..MAXC - 1] of Integer;
  cbyte, cbad: array[0..MAXC - 1] of Boolean;
  nc, i, k, pos, len, mm, jp, js, mr, md, rm, sib, disp, w, wa, best, r, n, cost: Integer;
  known, idx: Boolean;
  freeR: array[0..2] of Integer;
begin
  if PxxDbgEnabled('i386.noreg') then Exit;
  nc := 0;
  for i := 0 to I386RlCount - 1 do
    if (I386RlProc[i] = p) and (nc < MAXC) then
    begin
      coff[nc] := I386RlOff[i]; csz[nc] := I386RlSize[i];
      ccnt[nc] := 0; creg[nc] := -1; cbyte[nc] := False; cbad[nc] := False;
      Inc(nc);
    end;
  if nc = 0 then Exit;
  pos := a;
  while pos < b do
  begin
    mm := 0;
    I386SbLastMr := -1;
    if not I386SbInsn(pos, b, len, mm, jp, js) then Exit;
    mr := I386SbLastMr;
    if (mr >= pos) and (mr < pos + len) then
    begin
      for k := pos to mr - 1 do
        if Code[k] = $67 then Exit;
      md := Code[mr] shr 6;
      rm := Code[mr] and 7;
      idx := False; disp := 0;
      if (md = 1) or (md = 2) then
      begin
        if rm = 4 then
        begin
          sib := Code[mr + 1];
          if (sib and 7) = 5 then
          begin
            idx := True;
            if md = 1 then disp := I386RlD8(mr + 2) else disp := I386SbRead32(mr + 2);
          end
          else rm := -1;
        end
        else if rm = 5 then
        begin
          if md = 1 then disp := I386RlD8(mr + 1) else disp := I386SbRead32(mr + 1);
        end
        else rm := -1;
        if rm >= 0 then
        begin
          known := (not idx) and I386RlRegForm(pos, pos + len, mr, w);
          if known then wa := w else wa := 16;
          for i := 0 to nc - 1 do
            if (disp < coff[i] + csz[i]) and (coff[i] < disp + wa) then
            begin
              if known and (disp = coff[i]) and (w <= csz[i]) and (pos >= stEnd) then
              begin
                { the bytes a register operand saves: the displacement, a
                  disp32 counted as the disp16 -m16 makes of it ([bp+d]) }
                if md = 1 then ccnt[i] := ccnt[i] + 1 else ccnt[i] := ccnt[i] + 2;
                if w = 1 then cbyte[i] := True;
              end
              else cbad[i] := True;
            end;
        end;
      end;
    end;
    pos := pos + len;
  end;
  if pos <> b then Exit;   { out of step: leave every local in its slot }
  { the registers, the most-accessed slots first, each only where it pays
    for the save in the prologue and the restore in every epilogue, priced
    as -m16 writes them (66 89 76 f0). One price for both encodings, so a
    -m16 object holds the same instructions as the plain one (m16cmp). }
  cost := 4 * (1 + nRest);
  n := 0;
  if (m and 64) = 0 then begin freeR[n] := 6; Inc(n); end;
  if (m and 128) = 0 then begin freeR[n] := 7; Inc(n); end;
  if (m and 8) = 0 then begin freeR[n] := 3; Inc(n); end;
  while n > 0 do
  begin
    best := -1;
    for i := 0 to nc - 1 do
      if (not cbad[i]) and (creg[i] < 0) and (ccnt[i] > cost) then
        if (best < 0) or (ccnt[i] > ccnt[best]) then best := i;
    if best < 0 then Break;
    r := -1;
    for k := 0 to n - 1 do
      if (r < 0) and ((not cbyte[best]) or (freeR[k] = 3)) then r := k;
    if r < 0 then begin cbad[best] := True; Continue; end;
    creg[best] := freeR[r];
    m := m or (1 shl freeR[r]);
    for k := r to n - 2 do freeR[k] := freeR[k + 1];
    Dec(n);
    if PxxDbgEnabled('i386.regloc') then
      writeln(StdErr, 'i386.regloc: ', Procs[p].Name, ': [ebp', coff[best], '] -> reg ', creg[best],
              ', saves ', ccnt[best], ' against ', cost);
  end;
  { rewrite }
  pos := a;
  while pos < b do
  begin
    mm := 0;
    I386SbLastMr := -1;
    if not I386SbInsn(pos, b, len, mm, jp, js) then
      ErrorNoPos('internal: i386 register locals: the second walk lost its way at ' + AIntToStr(pos));
    mr := I386SbLastMr;
    if (mr >= pos) and (mr < pos + len) then
    begin
      md := Code[mr] shr 6;
      rm := Code[mr] and 7;
      if ((md = 1) or (md = 2)) and (rm = 5) then
      begin
        if md = 1 then disp := I386RlD8(mr + 1) else disp := I386SbRead32(mr + 1);
        for i := 0 to nc - 1 do
          if (creg[i] >= 0) and (disp = coff[i]) then
          begin
            if nr >= Length(rs) then
              ErrorNoPos('internal: i386 register locals: out of removal rows');
            Code[mr] := $C0 or (Code[mr] and $38) or creg[i];
            rs[nr] := mr + 1;
            if md = 1 then re[nr] := mr + 2 else re[nr] := mr + 5;
            Inc(nr);
          end;
      end;
    end;
    pos := pos + len;
  end;
end;

procedure I386ShrinkBody(p, a, b: Integer; var gotB: Integer);
const MAXR = 64;
var
  i, k, pos, len, mm, m, jp, js, disp, tgt, subPos, stPos, imm, nRest, br0, nr, t: Integer;
  rest: array[0..MAXR - 1] of Integer;
  rl0, rl1, rl2: array[0..MAXR - 1] of Integer;
  s0, s1, s2, x0, x1, x2: Integer;
  rs, re: array of Integer;
  lim: Integer;
  skip, ok: Boolean;
  bit: array[0..2] of Integer;
  rlPos, rlLen: array[0..255] of Integer;   { reloads of the slot just stored }
  nRl, prevPos, prevLen, q: Integer;
begin
  if TargetArch <> TARGET_I386 then Exit;
  if not IsCFrontend then begin I386SbWhy(p, 'not a C program'); Exit; end;
  if p < Length(I386CsKeep) then
    if I386CsKeep[p] then begin I386SbWhy(p, 'kept (asm clobber or label address)'); Exit; end;
  if DceCodeAlign > 1 then begin I386SbWhy(p, 'aligned code'); Exit; end;
  subPos := -1; stPos := -1; nRest := 0;
  for i := 0 to I386CsRecCount - 1 do
    if (I386CsRecProc[i] = p) and (I386CsRecPos[i] >= a) and (I386CsRecPos[i] < b) then
    begin
      if I386CsRecKind[i] = 0 then subPos := I386CsRecPos[i]
      else if I386CsRecKind[i] = 1 then stPos := I386CsRecPos[i]
      else
      begin
        if nRest >= MAXR then Exit;
        rest[nRest] := I386CsRecPos[i];
        Inc(nRest);
      end;
    end;
  if (stPos < 0) or (subPos < 0) then begin I386SbWhy(p, 'no prologue record'); Exit; end;
  if not I386SbGroupOk(stPos, b, $89, s0, s1, s2) then begin I386SbWhy(p, 'store group'); Exit; end;
  for k := 0 to nRest - 1 do
  begin
    if not I386SbGroupOk(rest[k], b, $8B, x0, x1, x2) then begin I386SbWhy(p, 'reload group'); Exit; end;
    rl0[k] := x0; rl1[k] := x1; rl2[k] := x2;
  end;
  if (I386SbB(subPos, b) <> $81) or (I386SbB(subPos + 1, b) <> $EC) then Exit;
  if I386SbPcRelIn(a, b) then begin I386SbWhy(p, 'pc-relative fixup'); Exit; end;
  if not I386SbFixedOk then I386SbBuildFixed;

  { walk the body }
  br0 := I386SbBrCount;
  m := 0;
  pos := a;
  nRl := 0; prevPos := -1; prevLen := 0;
  while pos < b do
  begin
    mm := 0;
    if not I386SbInsn(pos, b, len, mm, jp, js) then
    begin
      I386SbWhy(p, 'not understood at +' + AIntToStr(pos - a) + ': ' + AIntToStr(Code[pos]));
      I386SbBrCount := br0; Exit;
    end;
    skip := (pos >= stPos) and (pos < stPos + s0 + s1 + s2);
    for k := 0 to nRest - 1 do
      if (pos >= rest[k]) and (pos < rest[k] + rl0[k] + rl1[k] + rl2[k]) then skip := True;
    if not skip then m := m or mm;
    { `mov [ebp+d], eax` then `mov eax, [ebp+d]`: the load reads back what
      eax still holds. It goes unless a branch lands on it (checked below). }
    if (not skip) and (prevPos >= 0) and (len = prevLen) and (nRl < 256) and
       (Code[prevPos] = $89) and (Code[pos] = $8B) and
       ((Code[pos + 1] = $45) or (Code[pos + 1] = $85)) and
       (Code[prevPos + 1] = Code[pos + 1]) then
    begin
      ok := True;
      for q := 2 to len - 1 do
        if Code[prevPos + q] <> Code[pos + q] then ok := False;
      if ok then begin rlPos[nRl] := pos; rlLen[nRl] := len; Inc(nRl); end;
    end;
    if skip then prevPos := -1 else begin prevPos := pos; prevLen := len; end;
    if jp >= 0 then
    begin
      { a recorded fixup is DceRun's to re-aim }
      if not I386SbFixed[jp] then
      begin
        if js = 1 then
        begin
          disp := Code[jp];
          if disp > 127 then disp := disp - 256;
        end
        else
        begin
          disp := I386SbRead32(jp);
        end;
        tgt := jp + js + disp;
        if (tgt < a) or (tgt >= b) then   { an unrecorded way out }
        begin
          I386SbWhy(p, 'unrecorded branch out at +' + AIntToStr(pos - a));
          I386SbBrCount := br0; Exit;
        end;
        if I386SbBrCount >= Length(I386SbBrSrc) then
        begin
          SetLength(I386SbBrSrc, 2 * I386SbBrCount + 256);
          SetLength(I386SbBrPos, 2 * I386SbBrCount + 256);
          SetLength(I386SbBrSize, 2 * I386SbBrCount + 256);
          SetLength(I386SbBrTgt, 2 * I386SbBrCount + 256);
          SetLength(I386SbBrShort, 2 * I386SbBrCount + 256);
        end;
        I386SbBrSrc[I386SbBrCount] := pos;
        I386SbBrPos[I386SbBrCount] := jp;
        I386SbBrSize[I386SbBrCount] := js;
        I386SbBrTgt[I386SbBrCount] := tgt;
        I386SbBrShort[I386SbBrCount] := False;
        Inc(I386SbBrCount);
      end;
    end;
    pos := pos + len;
  end;
  if pos <> b then begin I386SbWhy(p, 'ran past the end'); I386SbBrCount := br0; Exit; end;

  { the ranges, in order: they are disjoint (whole instructions, or the tail
    of one), so a sort by start is all they need }
  nr := 0;
  { a register home's access is at least three bytes; the rest as limited below
    bug-c-i386-a-large-function-with-register-locals-is-refused }
  SetLength(rs, (b - a) div 3 + 3 * MAXR + 1040);
  SetLength(re, Length(rs));
  { Before any byte changes: it decodes the body again. After the `sub esp`
    below, its three dead bytes read as instructions, the walk was out of step
    for a while, and the accesses in that stretch kept the frame slot while
    the others took the register: a loop counter never reached its test
    (strtof crashed). bug-c-i386-a-register-local-is-half-in-its-frame-slot }
  if OptLevel >= 1 then I386RlPromote(p, a, b, stPos + s0 + s1 + s2, nRest, m, rs, re, nr);
  lim := nr + 3 * MAXR;
  imm := I386SbRead32(subPos + 2);
  if (imm >= 0) and (imm <= 127) then
  begin
    Code[subPos] := $83;
    Code[subPos + 2] := Byte(imm);
    rs[nr] := subPos + 3; re[nr] := subPos + 6; Inc(nr);
  end;
  bit[0] := 8; bit[1] := 64; bit[2] := 128;
  for i := 0 to nRl - 1 do
    if OptLevel >= 1 then
    begin
      ok := True;
      for k := br0 to I386SbBrCount - 1 do
        if I386SbBrTgt[k] = rlPos[i] then ok := False;
      for k := 0 to nr - 1 do      { a register home already rewrote it }
        if (rs[k] < rlPos[i] + rlLen[i]) and (re[k] > rlPos[i]) then ok := False;
      if ok and (nr < lim + 512) then
      begin
        rs[nr] := rlPos[i]; re[nr] := rlPos[i] + rlLen[i]; Inc(nr);
      end;
    end;
  if (m and bit[0]) = 0 then begin rs[nr] := stPos; re[nr] := stPos + s0; Inc(nr); end;
  if (m and bit[1]) = 0 then begin rs[nr] := stPos + s0; re[nr] := stPos + s0 + s1; Inc(nr); end;
  if (m and bit[2]) = 0 then begin rs[nr] := stPos + s0 + s1; re[nr] := stPos + s0 + s1 + s2; Inc(nr); end;
  for k := 0 to nRest - 1 do
  begin
    if (m and bit[0]) = 0 then begin rs[nr] := rest[k]; re[nr] := rest[k] + rl0[k]; Inc(nr); end;
    if (m and bit[1]) = 0 then begin rs[nr] := rest[k] + rl0[k]; re[nr] := rest[k] + rl0[k] + rl1[k]; Inc(nr); end;
    if (m and bit[2]) = 0 then begin rs[nr] := rest[k] + rl0[k] + rl1[k]; re[nr] := rest[k] + rl0[k] + rl1[k] + rl2[k]; Inc(nr); end;
  end;
  { rel32 -> rel8 where it reaches before anything moves; moving only brings
    a branch and its target closer }
  for i := br0 to I386SbBrCount - 1 do
  begin
    pos := I386SbBrSrc[i];
    ok := False;
    if (Code[pos] = $E9) and (I386SbBrPos[i] = pos + 1) then ok := True;
    if (Code[pos] = $0F) and (I386SbBrPos[i] = pos + 2) then ok := True;
    tgt := I386SbBrTgt[i] - (pos + 2);
    if ok and (tgt >= -128) and (tgt <= 127) and (nr < lim + 1024) then
    begin
      I386SbBrShort[i] := True;
      if Code[pos] = $E9 then begin rs[nr] := pos + 2; re[nr] := pos + 5; end
      else begin rs[nr] := pos + 2; re[nr] := pos + 6; end;
      Inc(nr);
    end;
  end;
  { insertion sort: a few dozen rows }
  for i := 1 to nr - 1 do
  begin
    k := i;
    while k > 0 do
    begin
      if rs[k - 1] <= rs[k] then Break;
      t := rs[k]; rs[k] := rs[k - 1]; rs[k - 1] := t;
      t := re[k]; re[k] := re[k - 1]; re[k - 1] := t;
      Dec(k);
    end;
  end;
  for i := 0 to nr - 1 do I386SbAddRange(rs[i], re[i], gotB);
  if nr > 0 then Inc(I386SbBodies);
end;

procedure I386SbPatchBranches;
{ Every branch I386ShrinkBody found inside a body, re-aimed in the old
  coordinates before the bytes move: the new displacement is the distance
  between where its target and its end land. }
var i, src, e, nt, d: Integer;
begin
  for i := 0 to I386SbBrCount - 1 do
  begin
    src := I386SbBrSrc[i];
    if I386SbBrShort[i] then e := src + 2
    else e := I386SbBrPos[i] + I386SbBrSize[i];
    nt := DceNewOff(I386SbBrTgt[i]);
    d := nt - DceNewOff(e);
    if I386SbBrShort[i] then
    begin
      if Code[src] = $E9 then Code[src] := $EB
      else Code[src] := $70 + (Code[src + 1] and $0F);
      if (d < -128) or (d > 127) then
        ErrorNoPos('internal: i386 shrink: a shortened branch at ' + AIntToStr(src) + ' does not reach: target '
                   + AIntToStr(I386SbBrTgt[i]) + ' -> ' + AIntToStr(nt) + ', end ' + AIntToStr(e) + ' -> '
                   + AIntToStr(DceNewOff(e)) + ', op ' + AIntToStr(Code[src]) + ' ' + AIntToStr(Code[src + 1]));
      Code[src + 1] := Byte(d and $FF);
    end
    else if I386SbBrSize[i] = 1 then
    begin
      if (d < -128) or (d > 127) then
        ErrorNoPos('internal: i386 shrink: a rel8 branch at ' + AIntToStr(src) + ' does not reach');
      Code[I386SbBrPos[i]] := Byte(d and $FF);
    end
    else
    begin
      Code[I386SbBrPos[i]] := Byte(d and $FF);
      Code[I386SbBrPos[i] + 1] := Byte((d shr 8) and $FF);
      Code[I386SbBrPos[i] + 2] := Byte((d shr 16) and $FF);
      Code[I386SbBrPos[i] + 3] := Byte((d shr 24) and $FF);
    end;
  end;
end;

procedure DceRun;
var i, j, p, owner, a, b, slot, liveN, deadN, liveB, deadB, gotB, k, q: Integer;
    why: AnsiString; src, dst: Integer; progressed: Boolean;
begin
  { Before the option test, not after: every `Exit` below this line leaves
    DceLive allocated and all-False, which reads as "everything is dead". }
  DceLiveValid := False;
  if not DceEnabled then Exit;
  why := '';
  { WHICH REFERENCE SHAPES PatchCodeRefSlot AND ApplyCallFixups CAN RE-AIM.
    This used to read "x86-64's rel32 call/jmp", which was the truth about the
    ONE line below the CodeRef loop, not about the pass; see PatchCodeRefSlot
    (ir_codegen.inc) for the 2026-09-18 measurement that separated them.

    A target qualifies when two things hold, and both are about the EMITTER, not
    about this file: every code->code reference it emits is recorded (CallFix for
    a call to a proc, CodeRef for a call or jump to a fixed code offset), and the
    slot each one sits in can be re-encoded in place. Reach is not a third
    condition -- DCE only REMOVES bytes, so |target - site| never grows and a
    branch form that encoded before still encodes after.

    XTENSA IS NO LONGER REFUSED AND THIS COMMENT SAID IT WAS until 2026-09-19 --
    stale prose sitting three lines above a refusal list that does not contain
    it, which is the shape that gets believed because the code below is correct
    and nobody re-reads the paragraph. What it describes is real and was DONE:
    the slot needs both a delta ANCHOR and a per-site FORM (call0 vs call8,
    chosen by the callee's own return instruction), and both columns exist now.
    WASM32 IS NO LONGER REFUSED EITHER, and this gate is now empty of targets.
    It ran the pass at module-write time instead of here, because writeWasm
    adds functions AND roots after this point -- see WasmDceRun above for the
    ordering and for why its refusal's stated reason ("references functions by
    INDEX") was true about wasm and was not what blocked it. }
  if TargetArch = TARGET_WASM32 then
    { handled by WasmDceRun, from writeWasm, where the index space closes }
    Exit
  { --shared only. `-c` used to be refused beside it on the premise that an
    object "carries its own code-offset relocations"; it does, and every table
    those relocations are built from -- Fixups, GlobFix, CallFix, ProcAddrFix,
    DynCall, IramCallFix, CodeRef and Procs[].BodyAddr -- is one this pass
    already compacts and re-patches below, because an ET_EXEC image reads the
    same tables. IramCallFix WAS MISSING FROM THIS LIST UNTIL 2026-09-22 and
    from the pass entirely, and the sentence claims completeness, so it read as
    the evidence for the very decision it was wrong about; the compaction loop
    below now exists and carries what that cost. An enumeration that asserts
    "every table" is a census, and this one omitted a member. The
    half that was genuinely missing was not a relocation at all: it was the ROOT
    SET. An executable is rooted at its entry point, and an object's callers are
    outside it, so rooting an object the same way drops its entire reason to
    exist. That root now exists (see the export loop below), so the refusal has
    nothing left to refuse. --shared keeps it: its exported surface goes through
    a .dynsym and a GOT this pass has never been read against, and turning both
    on from one measurement would leave the failing one unidentified. }
  else if EmitSharedMode then why := '--shared: .dynsym/GOT surface is unmeasured against this pass'
  else if DebugInfo then why := '-g line/frame tables carry code offsets'
  else if (not IsPascalFrontend) and (not IsCFrontend) and
          (not IsNilPyFrontend) then
    why := 'only the Pascal, C and NilPy frontends are wired up so far'
  else if AsmEntryOff <> 0 then why := 'the .asm frontend overrides the entry point';
  if why <> '' then begin DceReportLine('off: ' + why); Exit; end;

  if not DceCollectBodies(why) then begin DceReportLine('off: ' + why); Exit; end;

  { Every code offset something reaches without naming a proc. }
  DceStubCount := 0;
  i := 0;
  while i < CodeRefCount do
  begin
    if not DceAddStubTarget(CodeRefTarget[i]) then
    begin
      DceReportLine('off: more than MAX_DCE_STUBS distinct stub targets');
      Exit;
    end;
    Inc(i);
  end;
  { THE INIT/FINI THUNKS ARE CODE NO PROC OWNS, and under --emit-obj they are
    the object's entry points -- the loader calls them through .init_array /
    .fini_array. They are NOT a clean tail: measured on test_emit_obj, the init
    thunk sits at 0x1aae4 and __pxx_run_finalizers' body at 0x1ab28, so both
    thunks fall INSIDE the removable range of whatever proc precedes them.
    Registering them as stub targets is the existing mechanism for exactly this
    -- a range that holds one is kept whole -- and it is why the thunks survive
    a pass that has no edge pointing at them.

    The fini thunk's own call to the finalizer runner needs no edge either:
    FiniRunnerProc is already an explicit root above. Reaching it through
    DceOwnerOf would attribute it to the proc whose range it happens to land in,
    which is a different proc on every program. }
  if InitThunkOff >= 0 then
    if not DceAddStubTarget(InitThunkOff) then
    begin DceReportLine('off: no stub slot for the init thunk'); Exit; end;
  if FiniThunkOff >= 0 then
    if not DceAddStubTarget(FiniThunkOff) then
    begin DceReportLine('off: no stub slot for the fini thunk'); Exit; end;

  { The two graph tables are sized to THIS image's call sites, not to a cap --
    they are the only place the pass allocates anything big. }
  SetLength(DceCallOwner, CallFixCount + 1);
  SetLength(DceEdgeTo, CallFixCount + 1);

  DceCutDeadKindArms;

  { Both passes by the one rule: the measuring pass kept every class slot while
    the real one keeps a live class's only, and the difference came out negative.
    bug-a-dce-cost-reports-a-negative-cost-since-class-slots-are-withheld }
  DceWithholdClassSlots := DceClassSlotsWithholdable;
  if DceWithholdClassSlots then DceClassSetup;

  { --- roots and reachability, once or twice -------------------------------
    The suppressed pass FIRST and the real pass LAST, because the ranges phase
    below consumes DceLive and must see the real answer. }
  if DceCostFilter <> '' then
  begin
    DceMarkAll(True);
    DceCostBytes := 0; DceCostBodies := 0;
    slot := 0;
    while slot < DceOrderCount do
    begin
      p := DceOrder[slot];
      a := Procs[p].BodyAddr;
      b := DceBodyEnd(slot);
      { `b > a` IS NOT A TIDINESS GUARD -- IT IS WHAT MAKES THE TWO COUNTS
        COMPARABLE. The ranges phase below counts liveN under exactly this
        condition, so an EMPTY body is live there and not counted. Without the
        same test here the withheld run reported MORE live bodies than the real
        one and the subtraction printed `-4 bodies`. Caught by the `main`
        control, which is the one case where the byte answer is 0 and the body
        column therefore has nothing to hide behind: bytes agreed exactly
        (833392 = 833392, empty bodies contribute nothing) while the counts
        disagreed by four. Fixed by making the PREDICATE identical rather than
        by adjusting the subtraction, because the number is only meaningful
        against the one it is subtracted from. }
      if (b > a) and DceLive[p] then
      begin
        DceCostBytes := DceCostBytes + (b - a);
        Inc(DceCostBodies);
      end;
      Inc(slot);
    end;
  end;
  DceMarkAll(False);

  { Marking is complete and DceLive is now authoritative -- set here rather
    than at the end of the procedure, because everything below only REMOVES
    bytes and re-patches, and a reader that runs after DceRun wants to know
    that liveness was computed, not that the removal phase finished. }
  DceLiveValid := True;

  { Conditional roots decided Lite: aim those sites at it (see DceCondRoots). }
  i := 0;
  while i < ProcAddrFixCount do
  begin
    if DceProcAddrLite[i] >= 0 then
    begin
      DceReportLine('re-aimed @' + Procs[ProcAddrFix[i].ProcIdx].Name + ' at '
                    + Procs[DceProcAddrLite[i]].Name + ' (no callable value is made)');
      ProcAddrFix[i].ProcIdx := DceProcAddrLite[i];
    end;
    Inc(i);
  end;

  { --- removable ranges --------------------------------------------------- }
  DceRemCount := 0;
  DceTailCount := 0;
  liveN := 0; deadN := 0; liveB := 0; deadB := 0; gotB := 0;
  I386SbBrCount := 0; I386SbFixedOk := False; I386SbSaved := 0; I386SbBodies := 0;
  slot := 0;
  while slot < DceOrderCount do
  begin
    p := DceOrder[slot];
    a := Procs[p].BodyAddr;
    b := DceBodyEnd(slot);
    if b > a then
    begin
      if DceLive[p] then
      begin
        Inc(liveN); liveB := liveB + (b - a);
        I386ShrinkBody(p, a, b, gotB);
      end
      else
      begin
        Inc(deadN); deadB := deadB + (b - a);
        if PxxDbgEnabled('a.dead') then
          writeln(StdErr, 'dead ', b - a, ' ', ProcUnitIdx[p], ' ', Procs[p].Name);
        if DceRangeHoldsStub(a, b) then
          DceReportLine('kept (holds a stub target): ' + Procs[p].Name)
        else
        begin
          { KEEP THE REMOVED SPAN A MULTIPLE OF THE TARGET'S CODE ALIGNMENT.
            Everything after a hole slides down by exactly its size, so a hole
            whose size is not a multiple of 4 re-aligns every later body -- and
            xtensa's CALL0/CALL8 encode a WORD offset and require a 4-aligned
            TARGET. Measured 2026-09-18, the first xtensa --dce build: `target
            2462 is not 4-aligned`, from the encoder's own assert, on `hello`.

            This has never bitten the other targets and could not have: x86-64
            and i386 have no alignment requirement at all, and on riscv32,
            arm32 and aarch64 every instruction is 4 bytes, so a body's extent
            is already a multiple of 4 and the rounding below is a no-op. Xtensa
            is the one ISA here with 2- and 3-byte instructions, so it is the
            one where a body's SIZE is an arbitrary number.

            The cost is up to 3 dead bytes left behind per dropped body, which
            is the honest price of not moving what follows. Rounding the END
            down rather than the START up because `a` is the body's first byte
            and is already correctly aligned; only the tail is negotiable. }
          if DceCodeAlign > 1 then
          begin
            k := a + ((b - a) div DceCodeAlign) * DceCodeAlign;
            if (k < b) and ((TargetArch = TARGET_X86_64) or (TargetArch = TARGET_I386)) then
            begin
              if DceTailCount >= Length(DceTailStart) then
              begin
                SetLength(DceTailStart, DceTailCount * 2 + 16);
                SetLength(DceTailEnd, DceTailCount * 2 + 16);
              end;
              DceTailStart[DceTailCount] := k;
              DceTailEnd[DceTailCount] := b;
              Inc(DceTailCount);
              for q := k to b - 1 do Code[q] := $CC;
            end;
            b := k;
          end;
          if b > a then
          begin
            { sized for one range per body, and I386ShrinkBody adds more }
            if DceRemCount >= Length(DceRemStart) then
            begin
              SetLength(DceRemStart, 2 * DceRemCount + 64);
              SetLength(DceRemEnd, 2 * DceRemCount + 64);
              SetLength(DceRemDrop, 2 * DceRemCount + 64);
            end;
            DceRemStart[DceRemCount] := a;
            DceRemEnd[DceRemCount] := b;
            DceRemDrop[DceRemCount] := gotB;
            Inc(DceRemCount);
            gotB := gotB + (b - a);
          end;
        end;
      end;
    end;
    Inc(slot);
  end;

  if DceReport then
  begin
    writeln(StdErr, 'dce: bodies ', DceOrderCount, '  live ', liveN, ' (', liveB,
            'B)  dead ', deadN, ' (', deadB, 'B)  dropping ', DceRemCount, ' (', gotB, 'B)');
    writeln(StdErr, 'dce: code ', CodeLen, 'B -> ', CodeLen - gotB, 'B');
    if DceCostFilter <> '' then
    begin
      { THE DIFFERENTIAL, AND IT IS REPORTED AS ONE. Both totals are printed,
        not just the delta, because a delta alone cannot be checked: the reader
        needs to see that the withheld run is SMALLER and by how much, and a
        cost of 0 is a real and useful answer (the slot's whole reach is held
        by something else) that would otherwise look like the flag not working.
        The wording says WOULD STOP BEING LIVE rather than "would be saved" --
        removing the slot is a separate decision this instrument does not make
        and cannot justify on its own. }
      writeln(StdErr, 'dce-cost: "', DceCostFilter, '" vmt/rtti slot(s) withheld: ',
              'live ', DceCostBodies, ' (', DceCostBytes, 'B) vs ',
              liveN, ' (', liveB, 'B)');
      writeln(StdErr, 'dce-cost: ', liveB - DceCostBytes, 'B in ',
              liveN - DceCostBodies, ' bodies would stop being live');
    end;
    if DceWhyReport then DceReportWhy(liveB);
  end;
  if DceReport and (I386SbBodies > 0) then
    writeln(StdErr, 'dce: i386 live bodies shrunk ', I386SbBodies, ' (', I386SbSaved, 'B)');
  if DceRemCount = 0 then Exit;
  { the ranges must be ascending and disjoint, or every remapped position is
    wrong: refuse rather than write such an image }
  for i := 1 to DceRemCount - 1 do
    if DceRemStart[i] < DceRemEnd[i - 1] then
      ErrorNoPos('internal: dce: removed ranges overlap or are out of order at ' + AIntToStr(DceRemStart[i]));
  if I386SbBrCount > 0 then I386SbPatchBranches;

  { --- drop the bytes ----------------------------------------------------- }
  dst := DceRemStart[0];
  i := 0;
  while i < DceRemCount do
  begin
    src := DceRemEnd[i];
    if i + 1 < DceRemCount then b := DceRemStart[i + 1] else b := CodeLen;
    while src < b do
    begin
      Code[dst] := Code[src];
      Inc(dst); Inc(src);
    end;
    Inc(i);
  end;

  { THE LIVE SET MUST BE CLOSED UNDER THE CALL GRAPH, AND ONLY WASM CHECKED IT.
    wasmenc.inc refuses with "the live set is not closed under the call graph"
    when a surviving site names a dropped slot; every other target just wrote
    the displacement and shipped. That asymmetry is an accident of wasm needing
    a slot INDEX -- it cannot express a call to a dropped body, so it noticed --
    while an ELF target can express one perfectly well and it means "jump into
    whatever slid up into the hole".

    THIS IS THE ONE FAILURE SHAPE THE PASS CAN PRODUCE AND NO TEST CAN SEE
    CHEAPLY, which is why it is asserted rather than tested: a wrongly dropped
    body is invisible to every program that does not happen to call it, so a
    green suite is evidence about the suite's coverage and not about the pass.
    Added 2026-09-22 while changing DceRangeHoldsStub, precisely because a
    116-program riscv32 differential came back clean and a positive control
    then showed the root under test fired for NONE of them -- the population
    could not contain the subject. An invariant checked on every build does not
    have that problem.

    A surviving CALL SITE naming a body whose bytes were removed is the
    violation. Sites inside removed ranges are not violations -- they went with
    the code -- which is what the enclosing test already establishes.

    THREE TABLES, NOT ONE, because a body is reachable three ways and checking
    only calls would have left this guard blind to the very change it was added
    beside. CallFix is a direct call; ProcAddrFix is an address TAKEN, which can
    be called from anywhere later; CodeRef names a code OFFSET, and that is the
    one DceRangeHoldsStub decides the fate of -- so a mistake in THAT predicate
    lands in the CodeRef arm and in no other. Checking only CallFix would have
    given this guard a clean bill of health on exactly the change it was
    written to police.

    ALL THREE FAIL SILENTLY RATHER THAN LOUDLY if they survive pointing into a
    hole, because DceNewOff CLAMPS a position inside a removed range to that
    range's start: the reference does not become invalid, it becomes a
    confident reference to whatever slid up. }
  i := 0;
  while i < CallFixCount do
  begin
    if (not DceIsGone(CallFix[i].CodePos))
       and (CallFix[i].ProcIdx >= 0) and (CallFix[i].ProcIdx < ProcCount)
       and (Procs[CallFix[i].ProcIdx].BodyAddr > 0)
       and DceIsRemoved(Procs[CallFix[i].ProcIdx].BodyAddr) then
      Error('compiler error: --dce dropped the body of '
            + Procs[CallFix[i].ProcIdx].Name
            + ' and a surviving call site at code offset '
            + AIntToStr(CallFix[i].CodePos)
            + ' still calls it -- the live set is not closed under the call '
            + 'graph. This is the pass reaching a wrong answer, not a bad '
            + 'input: re-check whatever root or reachability edge was changed '
            + 'last.');
    Inc(i);
  end;
  i := 0;
  while i < ProcAddrFixCount do
  begin
    if (not DceIsGone(ProcAddrFix[i].CodePos))
       and (ProcAddrFix[i].ProcIdx >= 0) and (ProcAddrFix[i].ProcIdx < ProcCount)
       and (Procs[ProcAddrFix[i].ProcIdx].BodyAddr > 0)
       and DceIsRemoved(Procs[ProcAddrFix[i].ProcIdx].BodyAddr) then
      Error('compiler error: --dce dropped the body of '
            + Procs[ProcAddrFix[i].ProcIdx].Name
            + ' and its address is still TAKEN at code offset '
            + AIntToStr(ProcAddrFix[i].CodePos)
            + ' -- the live set is not closed under the call graph. An address '
            + 'that is taken can be called from anywhere, so this is a root '
            + 'that was not applied.');
    Inc(i);
  end;
  i := 0;
  while i < CodeRefCount do
  begin
    if (not DceIsGone(CodeRefPos[i]))
       and DceIsRemoved(CodeRefTarget[i]) then
      Error('compiler error: --dce removed the code at offset '
            + AIntToStr(CodeRefTarget[i])
            + ' and a surviving reference at offset '
            + AIntToStr(CodeRefPos[i])
            + ' still names it -- the live set is not closed. A range holding '
            + 'a stub target must never be dropped while anything outside it '
            + 'refers to that target; see DceRangeHoldsStub.');
    Inc(i);
  end;


  { --- everything that names a code offset -------------------------------- }
  i := 0;
  while i < DceOrderCount do
  begin
    p := DceOrder[i];
    if DceIsRemoved(Procs[p].BodyAddr) then
    begin
      { -1 is "no body": if reachability was wrong and something still calls it,
        ApplyCallFixups says so by name instead of jumping into the hole. }
      Procs[p].BodyAddr := -1;
      ProcBodyEnd[p] := -1;
    end
    else
    begin
      ProcBodyEnd[p] := DceNewOff(ProcBodyEnd[p]);
      Procs[p].BodyAddr := DceNewOff(Procs[p].BodyAddr);
    end;
    Inc(i);
  end;

  { a class slot whose method was dropped (DceWithholdClassSlots) stays 0 --
    nil -- in every writer: its fixup goes, the slot is never dispatched }
  j := 0;
  i := 0;
  if not DceClassSlotsWithholdable then j := MethodFixCount;
  while (i < MethodFixCount) and DceClassSlotsWithholdable do
  begin
    if Procs[MethodFixups[i].ProcIdx].BodyAddr >= 0 then
    begin
      MethodFixups[j] := MethodFixups[i];
      Inc(j);
    end;
    Inc(i);
  end;
  MethodFixCount := j;

  j := 0;
  i := 0;
  while i < FixCount do
  begin
    if not DceIsGone(Fixups[i].CodePos) then
    begin
      Fixups[j].CodePos := DceNewOff(Fixups[i].CodePos);
      Fixups[j].DataOff := Fixups[i].DataOff;
      { The PARALLEL arrays move too. They are parallel BY INDEX, so compacting
        the record without them hands every surviving site the flags of whoever
        used to sit at its new index -- see the block comment above GlobFix. }
      FixupPCRel[j] := FixupPCRel[i];
      FixupHiLo[j] := FixupHiLo[i];
      FixupPicDelta[j] := FixupPicDelta[i];
      Inc(j);
    end;
    Inc(i);
  end;
  FixCount := j;

  j := 0;
  i := 0;
  while i < GlobFixCount do
  begin
    if not DceIsGone(GlobFix[i].CodePos) then
    begin
      GlobFix[j].CodePos := DceNewOff(GlobFix[i].CodePos);
      GlobFix[j].BSSoff := GlobFix[i].BSSoff;
      { CARRY THE PARALLEL ARRAYS. GlobFixPCRel/Trail/PicDelta are parallel to
        GlobFix BY INDEX -- deliberately outside TGlobFix, because TFixup and
        TGlobFix are bootstrap records whose size the compiler asserts about
        itself. Compacting the record alone leaves site j wearing the flags of
        whatever entry used to occupy index j.

        What that cost, measured 2026-09-01 on a five-line program with no
        threads: EmitReleaseHeapLock emits `mov dword [@glob], 0` -- C7 /0 with
        an imm32 TRAILING the disp32, so its Trail is 4 and the rip correction
        must be -(4+4). Inheriting a Trail of 0 makes the correction -4 and the
        release stores four bytes PAST the lock word. 11 acquires, 6 releases:
        every one of the five sites DCE moved wrote to lock+4, the lock was
        never cleared, and the program spun forever in the acquire loop with a
        single thread alive. No crash and no diagnostic.

        That is the SAME failure EmitGlobRef's header already describes at
        length, from the day the addend was assumed to be uniformly -4. The
        emitter derives it per opcode now and is right; this pass threw the
        answer away afterwards. Anything added parallel to these tables has to
        be added here too. }
      GlobFixPCRel[j] := GlobFixPCRel[i];
      GlobFixHiLo[j] := GlobFixHiLo[i];
      GlobFixLoStore[j] := GlobFixLoStore[i];
      GlobFixTrail[j] := GlobFixTrail[i];
      GlobFixBase[j] := GlobFixBase[i];
      GlobFixTls[j] := GlobFixTls[i];
      GlobFixPicDelta[j] := GlobFixPicDelta[i];
      Inc(j);
    end;
    Inc(i);
  end;
  GlobFixCount := j;

  j := 0;
  i := 0;
  while i < CallFixCount do
  begin
    if not DceIsGone(CallFix[i].CodePos) then
    begin
      CallFix[j].CodePos := DceNewOff(CallFix[i].CodePos);
      CallFix[j].ProcIdx := CallFix[i].ProcIdx;
      { the snapshot is a CODE OFFSET, so it moves with the code exactly like
        the site does. -1 (a genuine forward reference) stays -1 —
        ApplyCallFixups resolves those through the already-remapped proc row. }
      if CallFixTarget[i] < 0 then
        CallFixTarget[j] := -1
      else
        CallFixTarget[j] := DceNewOff(CallFixTarget[i]);
      { CallFixAnchor IS PARALLEL TO CallFix BY INDEX, and this loop used to
        drop it -- the same shape as the GlobFix/GlobFixPCRel bug that
        test_dce_threadsafe_heaplock.pas exists for, in the table next door.
        Every site that moved would have worn the anchor of whoever previously
        sat at its new index.

        It is a CODE OFFSET, so it moves with the code exactly like the site
        does; -1 means "not a reserved long call" and stays -1. INERT TODAY and
        fixed anyway: xtensa is the only target that sets an anchor and dce.inc
        still refuses xtensa, so nothing can reach this yet. It is fixed now
        rather than as part of that arm because a latent parallel-array drop is
        invisible until the day it is not, and whoever lifts the xtensa gate
        should not have to find this underneath the work they came to do. }
      if CallFixAnchor[i] < 0 then
        CallFixAnchor[j] := CallFixAnchor[i]    { -1, or a marker such as CALLFIX_RV32_PAIR }
      else
        CallFixAnchor[j] := DceNewOff(CallFixAnchor[i]);
      Inc(j);
    end;
    Inc(i);
  end;
  CallFixCount := j;

  { IramCallFix, and it is the FIFTH instance of this family's one omission --
    found 2026-09-22 by grepping dce.inc for the sibling after the pass made
    GNU ld segfault. Until this loop existed, `IramCallFix` appeared EXACTLY
    ONCE in this file: the DceMark at the top, which roots an iram callee. The
    array was marked and never compacted, so every entry kept its PRE-removal
    CodePos.

    What that costs is not a wrong value, it is a MALFORMED OBJECT. elfwriter
    splits these entries by `CodePosToIramOff(CodePos)`: >= 0 goes to
    .rela.iram1.text with the remapped offset, < 0 goes to .rela.text with the
    CodePos verbatim. A stale CodePos misses the iram map, so the entry falls
    into the .rela.text arm and is written at an offset from the OLD layout.
    Measured on test/esp_obj_rodata_iram.pas, riscv32, --emit-obj --platform=esp:
    two .rela.text entries at 0x3fd68 and 0x3fe74 against a .text of 0x8788 --
    both inside the pre-DCE 0x3ff70 -- and the .rela.iram1.text entry that
    should have relocated the PXXStrDecRef call at iram offset 0x50 simply
    absent. GNU ld applies the first out-of-range entry and dies:
    `collect2: fatal error: ld terminated with signal 11`.

    THE SIZE FIELD AGREES WITH THE CONTENT, so nothing downstream can notice:
    the writer counts these entries with the same predicate it later writes
    them with (elfwriter.inc, relaIramCount/relaTextCount), so the section
    header is honest about a set of relocations that is wrong.
    bug-a-dce-under-emit-obj-emits-an-esp-iram-object-that-segfaults-the-linker }
  j := 0;
  i := 0;
  while i < IramCallFixCount do
  begin
    if not DceIsGone(IramCallFix[i].CodePos) then
    begin
      IramCallFix[j].CodePos := DceNewOff(IramCallFix[i].CodePos);
      IramCallFix[j].ProcIdx := IramCallFix[i].ProcIdx;
      Inc(j);
    end;
    Inc(i);
  end;
  IramCallFixCount := j;

  j := 0;
  i := 0;
  while i < ProcAddrFixCount do
  begin
    if not DceIsGone(ProcAddrFix[i].CodePos) then
    begin
      ProcAddrFix[j].CodePos := DceNewOff(ProcAddrFix[i].CodePos);
      ProcAddrFix[j].ProcIdx := ProcAddrFix[i].ProcIdx;
      { CARRY THE PARALLEL ARRAYS -- the GlobFix loop above says why, and this
        loop is the third and fourth instance of the same omission rather than
        a new one. ProcAddrPCRel/ProcAddrPicDelta are parallel to ProcAddrFix
        BY INDEX (defs.inc), so compacting the record alone leaves site j
        wearing the flags of whatever entry used to occupy index j.

        What that cost, measured 2026-09-21: `--dce --emit-obj --target=i386`
        on the two-object callback-table pair. i386 emits @proc as a
        PC-relative R_386_PC32 against the .TEXT SECTION symbol, so the proc's
        own offset lives in the IN-PLACE ADDEND, written here as
        `BodyAddr + PicDelta`. With the wrong PicDelta the addend named a point
        0x20D past the real body: `fp_t Handler = dbl;` initialised Handler to
        mid-function, and the first call through it jumped one byte past a
        `pop %ecx`, leaving ecx=0 and storing through a null base. The objects
        LINKED CLEANLY and the program died before printing anything.

        x86-64 could not see it: RELA names the proc's OWN symbol with addend
        0, so the value is layout-independent and no in-place addend exists to
        go stale. The exe path could not see it either -- it resolves from
        BodyAddr at write time, which this pass does remap. Only the 32-bit
        REL object path reads these two arrays. }
      ProcAddrPCRel[j] := ProcAddrPCRel[i];
      ProcAddrPicDelta[j] := ProcAddrPicDelta[i];
      Inc(j);
    end;
    Inc(i);
  end;
  ProcAddrFixCount := j;

  j := 0;
  i := 0;
  while i < DynCallCount do
  begin
    if not DceIsGone(DynCallCodePos[i]) then
    begin
      DynCallCodePos[j] := DceNewOff(DynCallCodePos[i]);
      DynCallIsCall[j] := DynCallIsCall[i];
      DynCallExtIdx[j] := DynCallExtIdx[i];
      { SAME OMISSION AS ProcAddrFix BELOW, found by grepping for the sibling
        rather than by a failing test -- defs.inc states outright that
        ProcAddrPCRel/PicDelta carry "the same meaning as
        DynCallPCRel/DynCallPicDelta", and both loops dropped both arrays while
        the Fixups and GlobFix loops beside them carry theirs.

        NOT REPRODUCED: the @proc twin has a fixture and this one does not. It
        is fixed here because the tables are parallel by index by construction
        and the omission is the defect whether or not a program reaches it
        today -- the reachable shape is a 32-bit REL object whose DCE pass drops
        an entry BEFORE a surviving PC-relative extern call, which is the same
        arrangement that made the @proc case fire. Left unasserted rather than
        claimed as covered. }
      DynCallPCRel[j] := DynCallPCRel[i];
      DynCallDirect[j] := DynCallDirect[i];
      DynCallPicDelta[j] := DynCallPicDelta[i];
      Inc(j);
    end;
    Inc(i);
  end;
  DynCallCount := j;

  { --rtl-libc's syscall sites: rel32 calls patched to the shared thunk by
    EmitLibcSyscallThunk, which runs AFTER this pass. Omitted from the remap
    until 2026-11-12, so every site behind a dropped body was patched at its
    pre-compaction offset -- writing a rel32 into whatever had slid there --
    while the real site kept `call +0` and fell through into the next routine.
    Measured on hello-world: 30 recorded sites up to offset 32205 in a 15984-byte
    image, 17 live `e8 00000000` left, SIGSEGV on the first WriteLn.
    feature-port-libc-family-openbsd-netbsd-minix }
  j := 0;
  i := 0;
  while i < LibcSyscallCallCount do
  begin
    if not DceIsGone(LibcSyscallCallPos[i]) then
    begin
      LibcSyscallCallPos[j] := DceNewOff(LibcSyscallCallPos[i]);
      Inc(j);
    end;
    Inc(i);
  end;
  LibcSyscallCallCount := j;

  j := 0;
  i := 0;
  while i < CodeRefCount do
  begin
    if not DceIsGone(CodeRefPos[i]) then
    begin
      CodeRefPos[j] := DceNewOff(CodeRefPos[i]);
      CodeRefTarget[j] := DceNewOff(CodeRefTarget[i]);
      CodeRefLink[j] := CodeRefLink[i];
      { A CODE OFFSET, so it moves with the code exactly like the site does.
        The two negative states are forms, not offsets, and stay as they are. }
      if CodeRefAnchor[i] < 0 then
        CodeRefAnchor[j] := CodeRefAnchor[i]
      else
        CodeRefAnchor[j] := DceNewOff(CodeRefAnchor[i]);
      Inc(j);
    end;
    Inc(i);
  end;
  CodeRefCount := j;

  DbgMainBodyStart := DceNewOff(DbgMainBodyStart);
  DbgMainBodyEnd := DceNewOff(DbgMainBodyEnd);
  { The object/so writers state these as `.text + <offset>` in .rela.init_array
    and .rela.fini_array, and as DT_INIT / DT_FINI. They are raw code offsets
    held outside every fixup table, which is what "-c / --shared carry their own
    code-offset relocations" was pointing at. Kept alive as stub targets above,
    so DceNewOff always has a real answer for them. }
  if InitThunkOff >= 0 then InitThunkOff := DceNewOff(InitThunkOff);
  if FiniThunkOff >= 0 then FiniThunkOff := DceNewOff(FiniThunkOff);
  CodeLen := CodeLen - gotB;

  { --- and re-patch what moved ------------------------------------------- }
  ApplyCallFixups;
  i := 0;
  while i < CodeRefCount do
  begin
    { PER-TARGET, and this line was the whole of `target is not x86-64`. It read
      `Patch32(CodeRefPos[i], CodeRefTarget[i] - (CodeRefPos[i] + 4))` -- a raw
      rel32 -- while the slot on every other target is an encoded branch WORD.
      PatchCodeRefSlot (ir_codegen.inc) is the arm set PatchProgramEntryJump has
      always had for the same slot; see its header for the riscv32 measurement
      that found this, and for why xtensa is still refused above. }
    PatchCodeRefSlot(CodeRefPos[i], CodeRefTarget[i], CodeRefLink[i],
                     CodeRefAnchor[i]);
    Inc(i);
  end;
end;

{ ---- i386 -m16: the code re-encoded as gas .code16gcc encodes it ----------

  gcc -m16 is 32-bit code run in real mode: the assembler puts 0x66 on every
  instruction with a 32-bit operand and 0x67 on every one with a 32-bit
  address, and drops the 0x66 a 16-bit operand had. pxx emits 32-bit code;
  this pass turns the finished .text into that form, after DCE, so that
  Linux's 16-bit setup can be built by pxx. The same rules hold for the
  inline asm, which gas also assembles under .code16gcc.

  Branches inside the code are re-aimed: a near jmp/jcc becomes rel16, a
  short one widens when it no longer reaches, and calls keep rel32 behind
  0x66 (a 32-bit return address, which `66 C3` pops). Every recorded code
  position moves through one map: what DCE re-aims, the PIC deltas, the
  calls and coderefs re-patched at the end. An instruction the decoder does
  not know, an SSE one, or a branch into the middle of an instruction is an
  error, not a guess. feature-i386-m16-re-encoding }

var
  M16Map: array of Integer;     { old code position -> new; [CodeLen] is the new length }

procedure I386M16Encode;
var
  nI, i, k, p, len, m, jpos, jsize, q, b, b2, opAt, mrAt, d, tgt, oldEnd, newLen, pass: Integer;
  had66, changed: Boolean;
  iStart, iLen, iOp, iAdd66, iRm66, iAdd67, iRel, iTgt, iNew, iNewLen, iRelAt, iBp, iMr, iFuse: array of Integer;
  noBp, noEnter: Boolean;
  insAt: array of Integer;      { old position -> instruction index, -1 = inside one }
  isRec: array of Boolean;      { old position holds a recorded field start }
  isAbs: array of Boolean;      { ...an absolute data address (Fixups, GlobFix) }
  noAbs: Boolean;
  nc: array of Byte;
  w: Integer;

  procedure Fail(const why: AnsiString; at: Integer);
  begin
    ErrorNoPos('-m16: ' + why + ' at code offset ' + AIntToStr(at));
  end;

  procedure MarkRec(pos: Integer);
  begin
    if (pos >= 0) and (pos < CodeLen) then isRec[pos] := True;
  end;

  function NewOf(pos: Integer): Integer;
  begin
    if pos < 0 then Result := pos
    else if pos >= CodeLen then Result := M16Map[CodeLen] + (pos - CodeLen)
    else Result := M16Map[pos];
  end;

  function InsLen(j: Integer): Integer;
  { the new length of instruction j under its current rel form }
  begin
    Result := iLen[j] + iAdd66[j] + iAdd67[j] - iRm66[j];
    if (iBp[j] = 2) or (iBp[j] = 3) then Result := Result - 2;   { disp32 -> disp16 }
    if iFuse[j] > 0 then Result := 5              { push ebp; mov ebp, esp; sub esp, n -> 66 C8 n 00 }
    else if iFuse[j] < 0 then Result := 0;        { ...the two it absorbed }
    case iRel[j] of
      2: Result := Result - 2;                    { E9 rel32 -> E9 rel16 }
      3: Result := Result - 2;                    { 0F 8x rel32 -> rel16 }
      5: Result := Result + 1;                    { EB rel8 -> E9 rel16 }
      6: Result := Result + 2;                    { 7x rel8 -> 0F 8x rel16 }
    end;
  end;

begin
  if TargetArch <> TARGET_I386 then ErrorNoPos('-m16 is an i386 option (--target=i386)');
  if DebugInfo then ErrorNoPos('-m16 does not take -g yet: the line table would need the map too');
  if CodeLen <= 0 then Exit;
  SetLength(isRec, CodeLen + 1);
  SetLength(isAbs, CodeLen + 1);
  SetLength(insAt, CodeLen + 1);
  for p := 0 to CodeLen do begin isRec[p] := False; isAbs[p] := False; insAt[p] := -1; end;
  for i := 0 to FixCount - 1 do
    if (not FixupPCRel[i]) and (Fixups[i].CodePos >= 0) and (Fixups[i].CodePos < CodeLen) then
      isAbs[Fixups[i].CodePos] := True;
  for i := 0 to GlobFixCount - 1 do
    if (not GlobFixPCRel[i]) and (GlobFix[i].CodePos >= 0) and (GlobFix[i].CodePos < CodeLen) then
      isAbs[GlobFix[i].CodePos] := True;
  for i := 0 to FixCount - 1 do MarkRec(Fixups[i].CodePos);
  for i := 0 to GlobFixCount - 1 do MarkRec(GlobFix[i].CodePos);
  for i := 0 to CallFixCount - 1 do MarkRec(CallFix[i].CodePos);
  for i := 0 to ProcAddrFixCount - 1 do MarkRec(ProcAddrFix[i].CodePos);
  for i := 0 to DynCallCount - 1 do MarkRec(DynCallCodePos[i]);
  for i := 0 to LibcSyscallCallCount - 1 do MarkRec(LibcSyscallCallPos[i]);
  for i := 0 to CodeRefCount - 1 do MarkRec(CodeRefPos[i]);

  { decode }
  w := 1024;
  SetLength(iStart, w); SetLength(iLen, w); SetLength(iOp, w); SetLength(iAdd66, w);
  SetLength(iRm66, w); SetLength(iAdd67, w); SetLength(iRel, w); SetLength(iTgt, w);
  SetLength(iNew, w); SetLength(iNewLen, w); SetLength(iRelAt, w); SetLength(iBp, w); SetLength(iMr, w);
  SetLength(iFuse, w);
  { [ebp+d] as [bp+d]: no 0x67, and a disp16 for a disp32. The same address
    while ebp's high word is zero, which holds where every frame pointer is
    a copy of esp and the stack lives in one 64 KiB segment, as real-mode
    code's does (Linux's header.S: movzwl %dx, %esp). An address outside the
    segment faults either way. }
  noBp := PxxDbgEnabled('i386.m16.no-bp');
  { THE FRAME AS ONE `enter`. push ebp; mov ebp, esp; sub esp, n (9 bytes
    here) is `66 C8 n 00` (5): with the stack in one 64 KiB segment (see
    [bp+d] above) enter's 16-bit stack pointer arithmetic gives the same
    ebp and esp. Not where a branch lands inside the three. }
  noEnter := PxxDbgEnabled('i386.m16.no-enter');
  { AN ABSOLUTE ADDRESS AS A disp16. [disp32] with a data relocation is
    [disp16] (ModRM rm 110, or moffs16 for A0-A3), no 0x67, and the object
    names R_386_16: what gas does for .code16gcc. The link refuses a symbol
    past 64 KiB, which real-mode data cannot be anyway. }
  noAbs := PxxDbgEnabled('i386.m16.no-abs16');
  nI := 0;
  p := 0;
  while p < CodeLen do
  begin
    m := 0;
    if not I386SbInsn(p, CodeLen, len, m, jpos, jsize) then
    begin
      { the shrinker's decoder refuses FF /3, /5 /7 (far calls and jumps it
        does not follow); their length is the opcode and the ModRM }
      q := p;
      while (q < CodeLen) and ((Code[q] = $66) or (Code[q] = $26) or (Code[q] = $2E) or (Code[q] = $36) or
            (Code[q] = $3E) or (Code[q] = $64) or (Code[q] = $65)) do Inc(q);
      len := -1;
      if (q + 1 < CodeLen) and (Code[q] = $FF) then
      begin
        k := I386SbModRM(q + 1, CodeLen, False, False, m);
        if k > 0 then len := q + 1 + k - p;
      end;
      if len <= 0 then
        Fail('an instruction the re-encoder does not know (byte ' + AIntToStr(Code[p]) + ')', p);
    end;
    if len <= 0 then Fail('an empty instruction', p);
    if nI >= w then
    begin
      w := w * 2;
      SetLength(iStart, w); SetLength(iLen, w); SetLength(iOp, w); SetLength(iAdd66, w);
      SetLength(iRm66, w); SetLength(iAdd67, w); SetLength(iRel, w); SetLength(iTgt, w);
      SetLength(iNew, w); SetLength(iNewLen, w); SetLength(iRelAt, w); SetLength(iBp, w); SetLength(iMr, w);
      SetLength(iFuse, w);
    end;
    { prefixes }
    q := p; had66 := False;
    while (q < p + len) and ((Code[q] = $66) or (Code[q] = $67) or (Code[q] = $F2) or (Code[q] = $F3) or
          (Code[q] = $F0) or (Code[q] = $2E) or (Code[q] = $36) or (Code[q] = $3E) or (Code[q] = $26) or
          (Code[q] = $64) or (Code[q] = $65)) do
    begin
      if Code[q] = $66 then had66 := True;
      if Code[q] = $67 then Fail('an address-size prefix in 32-bit code', p);
      Inc(q);
    end;
    opAt := q;
    b := Code[q];
    iStart[nI] := p; iLen[nI] := len; iOp[nI] := opAt;
    iAdd66[nI] := 0; iRm66[nI] := 0; iAdd67[nI] := 0; iRel[nI] := 0; iTgt[nI] := -1; iRelAt[nI] := -1;
    iBp[nI] := 0; iMr[nI] := -1; iFuse[nI] := 0;
    mrAt := -1;
    if b = $0F then
    begin
      b2 := Code[q + 1];
      if M16Sse0F(b2) and not ((b2 = $1E) or (b2 = $1F) or (b2 = $18)) then
        Fail('an SSE/MMX instruction has no 16-bit form here', p);
      if M16ModRM0F(b2) then mrAt := q + 2;
      if (b2 >= $80) and (b2 <= $8F) then
      begin
        iRelAt[nI] := q + 2;
        iTgt[nI] := p + len + I386SbRead32(q + 2);
        if isRec[q + 2] then begin iRel[nI] := 4; iAdd66[nI] := 1; end   { relocated: 66 0F 8x rel32 }
        else iRel[nI] := 3;
      end
      else if (b2 >= $90) and (b2 <= $9F) then
        { setcc: a byte }
      else if ((b2 >= $20) and (b2 <= $23)) or (b2 = $0B) or (b2 = $A2) or (b2 = $31) or
              (b2 = $1E) or (b2 = $1F) or (b2 = $18) or (b2 = $00) or (b2 = $B0) or (b2 = $C0) then
        { no operand size }
      else if (b2 = $01) and (mrAt >= 0) and ((((Code[mrAt] shr 3) and 7) = 4) or (((Code[mrAt] shr 3) and 7) = 6)) then
        { smsw / lmsw: 16-bit }
      else if had66 then iRm66[nI] := 1
      else iAdd66[nI] := 1;
    end
    else
    begin
      if M16ModRM1(b) then mrAt := q + 1;
      if b = $E9 then
      begin
        iRelAt[nI] := q + 1;
        iTgt[nI] := p + len + I386SbRead32(q + 1);
        if isRec[q + 1] then begin iRel[nI] := 4; iAdd66[nI] := 1; end
        else iRel[nI] := 2;
      end
      else if b = $E8 then
      begin
        iAdd66[nI] := 1;                                   { calll: a 32-bit return address }
        iRelAt[nI] := q + 1;
        if not isRec[q + 1] then
        begin
          iRel[nI] := 7;                                   { an in-code call: re-aimed here }
          iTgt[nI] := p + len + I386SbRead32(q + 1);
        end;
      end
      else if (b = $EB) or ((b >= $70) and (b <= $7F)) then
      begin
        iRelAt[nI] := q + 1;
        d := Code[q + 1];
        if d > 127 then d := d - 256;
        iTgt[nI] := p + len + d;
        iRel[nI] := 1;
      end
      else if (b >= $E0) and (b <= $E3) then
        Fail('loop/jecxz: a short branch that cannot widen', p)
      else if (b = $8E) and had66 then iRm66[nI] := 1        { mov sreg, r16: no 66 in 16-bit code }
      else if M16ByteOp1(b) then
        { a byte or no operand size }
      else if had66 then iRm66[nI] := 1
      else iAdd66[nI] := 1;
      { implicit memory: moffs, string ops, xlat }
      if ((b >= $A0) and (b <= $A7)) or ((b >= $AA) and (b <= $AF)) or ((b >= $6C) and (b <= $6F)) or (b = $D7) then
        iAdd67[nI] := 1;
    end;
    if (mrAt >= 0) and (mrAt < p + len) and ((Code[mrAt] shr 6) <> 3) then iAdd67[nI] := 1;
    if (not noBp) and (iAdd67[nI] = 1) and (mrAt >= 0) and (mrAt < p + len) and ((Code[mrAt] and 7) = 5) and
       (iRel[nI] = 0) then
    begin
      if (Code[mrAt] shr 6) = 1 then begin iBp[nI] := 1; iAdd67[nI] := 0; iMr[nI] := mrAt; end
      else if ((Code[mrAt] shr 6) = 2) and (mrAt + 4 < p + len) and not isRec[mrAt + 1] then
      begin
        d := I386SbRead32(mrAt + 1);
        if (d >= -32768) and (d <= 32767) then begin iBp[nI] := 2; iAdd67[nI] := 0; iMr[nI] := mrAt; end;
      end;
    end;
    if (not noAbs) and (iAdd67[nI] = 1) and (iRel[nI] = 0) and (mrAt >= 0) and (mrAt + 4 < p + len) and
       ((Code[mrAt] shr 6) = 0) and ((Code[mrAt] and 7) = 5) and isAbs[mrAt + 1] then
      begin iBp[nI] := 2; iAdd67[nI] := 0; iMr[nI] := mrAt; end            { [disp32] -> [disp16] }
    else if (not noAbs) and (iAdd67[nI] = 1) and (mrAt < 0) and (b >= $A0) and (b <= $A3) and
       (q + 4 < p + len) and isAbs[q + 1] then
      begin iBp[nI] := 3; iAdd67[nI] := 0; iMr[nI] := q; end;              { moffs32 -> moffs16 }
    insAt[p] := nI;
    Inc(nI);
    p := p + len;
  end;

  { the frames to fuse }
  if not noEnter then
    for i := 0 to nI - 3 do
      if (iLen[i] = 1) and (Code[iStart[i]] = $55) and (iLen[i + 1] = 2) and (Code[iStart[i + 1]] = $89) and
         (Code[iStart[i + 1] + 1] = $E5) and (iFuse[i] = 0) then
      begin
        p := iStart[i + 2]; d := -1;
        if (iLen[i + 2] = 3) and (Code[p] = $83) and (Code[p + 1] = $EC) and (Code[p + 2] < $80) then d := Code[p + 2]
        else if (iLen[i + 2] = 6) and (Code[p] = $81) and (Code[p + 1] = $EC) then d := I386SbRead32(p + 2);
        if (d > 0) and (d < 65536) and (not isRec[iStart[i + 1]]) and (not isRec[p]) then
        begin
          iFuse[i] := d; iFuse[i + 1] := -1; iFuse[i + 2] := -1;
        end;
      end;
  for i := 0 to nI - 1 do
    if ((iRel[i] = 1) or (iRel[i] = 2) or (iRel[i] = 3) or (iRel[i] = 7)) and
       (iTgt[i] >= 0) and (iTgt[i] < CodeLen) and (insAt[iTgt[i]] >= 0) then
      if iFuse[insAt[iTgt[i]]] < 0 then
      begin
        k := insAt[iTgt[i]];
        while iFuse[k] < 0 do Dec(k);
        iFuse[k] := 0; iFuse[k + 1] := 0; iFuse[k + 2] := 0;
      end;

  { every in-code branch lands on an instruction start (or the very end) }
  for i := 0 to nI - 1 do
    if (iRel[i] = 1) or (iRel[i] = 2) or (iRel[i] = 3) or (iRel[i] = 7) then
    begin
      tgt := iTgt[i];
      if (tgt < 0) or (tgt > CodeLen) or ((tgt < CodeLen) and (insAt[tgt] < 0)) then
        Fail('a branch into the middle of an instruction or outside the code', iStart[i]);
    end;

  { layout, to a fixed point: a short branch that stops reaching widens }
  pass := 0;
  repeat
    Inc(pass);
    changed := False;
    newLen := 0;
    for i := 0 to nI - 1 do
    begin
      iNew[i] := newLen;
      iNewLen[i] := InsLen(i);
      newLen := newLen + iNewLen[i];
    end;
    for i := 0 to nI - 1 do
      if iRel[i] = 1 then
      begin
        tgt := iTgt[i];
        if tgt = CodeLen then d := newLen else d := iNew[insAt[tgt]];
        d := d - (iNew[i] + iNewLen[i]);
        if (d < -128) or (d > 127) then
        begin
          if Code[iOp[i]] = $EB then iRel[i] := 5 else iRel[i] := 6;
          changed := True;
        end;
      end;
    if pass > 64 then Fail('the branch layout does not settle', 0);
  until not changed;

  { the map: each old byte to where it lands }
  SetLength(M16Map, CodeLen + 1);
  for i := 0 to nI - 1 do
  begin
    oldEnd := iStart[i] + iLen[i];
    { prefixes go first, then any 66/67 added; the opcode and what follows keep their order }
    k := iNew[i] + iNewLen[i] - (oldEnd - iOp[i]);
    case iRel[i] of
      2, 3: k := k + 2;
      5: k := k - 1;
      6: k := k - 2;
    end;
    for p := iStart[i] to iOp[i] - 1 do M16Map[p] := iNew[i];
    for p := iOp[i] to oldEnd - 1 do M16Map[p] := k + (p - iOp[i]);
    if iFuse[i] <> 0 then
      for p := iStart[i] to oldEnd - 1 do M16Map[p] := iNew[i];
    if (iBp[i] = 2) or (iBp[i] = 3) then
    begin
      { up to the disp16, two bytes later than the tail's offset says (the
        tail is two shorter); the two high disp bytes are gone and map to
        where the tail starts }
      for p := iOp[i] to iMr[i] + 2 do M16Map[p] := k + 2 + (p - iOp[i]);
      M16Map[iMr[i] + 3] := k + (iMr[i] + 5 - iOp[i]);
      M16Map[iMr[i] + 4] := k + (iMr[i] + 5 - iOp[i]);
    end;
    { an instruction's start -- a body, a branch target -- is its new start,
      ahead of the prefixes put in front; a recorded field is never there }
    M16Map[iStart[i]] := iNew[i];
  end;
  M16Map[CodeLen] := newLen;

  { the new bytes }
  SetLength(nc, newLen + 16);
  for i := 0 to nI - 1 do
  begin
    q := iNew[i];
    if iFuse[i] <> 0 then
    begin
      if iFuse[i] > 0 then
      begin
        nc[q] := $66; nc[q + 1] := $C8; nc[q + 2] := Byte(iFuse[i] and $FF);
        nc[q + 3] := Byte((iFuse[i] shr 8) and $FF); nc[q + 4] := 0;
        q := q + 5;
      end;
      if q <> iNew[i] + iNewLen[i] then Fail('internal: a fused frame', iStart[i]);
      Continue;
    end;
    if iAdd66[i] = 1 then begin nc[q] := $66; Inc(q); end;
    if iAdd67[i] = 1 then begin nc[q] := $67; Inc(q); end;
    for p := iStart[i] to iOp[i] - 1 do
      if not ((Code[p] = $66) and (iRm66[i] = 1)) then begin nc[q] := Code[p]; Inc(q); end;
    b := Code[iOp[i]];
    case iRel[i] of
      2, 5:
        begin
          tgt := iTgt[i];
          if tgt = CodeLen then d := newLen else d := iNew[insAt[tgt]];
          d := d - (q + 3);
          nc[q] := $E9; nc[q + 1] := Byte(d and $FF); nc[q + 2] := Byte((d shr 8) and $FF);
          q := q + 3;
        end;
      3, 6:
        begin
          tgt := iTgt[i];
          if tgt = CodeLen then d := newLen else d := iNew[insAt[tgt]];
          d := d - (q + 4);
          nc[q] := $0F;
          if iRel[i] = 3 then nc[q + 1] := Code[iOp[i] + 1] else nc[q + 1] := Byte($80 + (b - $70));
          nc[q + 2] := Byte(d and $FF); nc[q + 3] := Byte((d shr 8) and $FF);
          q := q + 4;
        end;
      1:
        begin
          tgt := iTgt[i];
          if tgt = CodeLen then d := newLen else d := iNew[insAt[tgt]];
          d := d - (q + 2);
          nc[q] := Byte(b); nc[q + 1] := Byte(d and $FF);
          q := q + 2;
        end;
    else
      begin
        if iBp[i] = 3 then
        begin
          nc[q] := Code[iOp[i]]; nc[q + 1] := Code[iOp[i] + 1]; nc[q + 2] := Code[iOp[i] + 2];
          q := q + 3;
        end
        else if iBp[i] > 0 then
        begin
          for p := iOp[i] to iMr[i] - 1 do begin nc[q] := Code[p]; Inc(q); end;
          nc[q] := Byte((Code[iMr[i]] and $F8) or 6); Inc(q);      { rm 110: [bp+disp] }
          nc[q] := Code[iMr[i] + 1]; Inc(q);
          if iBp[i] = 2 then
          begin
            nc[q] := Code[iMr[i] + 2]; Inc(q);
            for p := iMr[i] + 5 to iStart[i] + iLen[i] - 1 do begin nc[q] := Code[p]; Inc(q); end;
          end
          else
            for p := iMr[i] + 2 to iStart[i] + iLen[i] - 1 do begin nc[q] := Code[p]; Inc(q); end;
        end
        else
        for p := iOp[i] to iStart[i] + iLen[i] - 1 do begin nc[q] := Code[p]; Inc(q); end;
        if iRel[i] = 7 then
        begin
          tgt := iTgt[i];
          if tgt = CodeLen then d := newLen else d := iNew[insAt[tgt]];
          d := d - q;
          nc[q - 4] := Byte(d and $FF); nc[q - 3] := Byte((d shr 8) and $FF);
          nc[q - 2] := Byte((d shr 16) and $FF); nc[q - 1] := Byte((d shr 24) and $FF);
        end;
      end;
    end;
    if q <> iNew[i] + iNewLen[i] then
      Fail('internal: an instruction re-encoded to ' + AIntToStr(q - iNew[i]) + ' bytes, planned ' +
           AIntToStr(iNewLen[i]), iStart[i]);
  end;

  SetLength(M16Abs16, newLen + 8);
  for p := 0 to newLen + 7 do M16Abs16[p] := False;
  for i := 0 to nI - 1 do
    if (iBp[i] = 3) or ((iBp[i] = 2) and ((Code[iMr[i]] shr 6) = 0)) then
      M16Abs16[M16Map[iMr[i] + 1]] := True;

  { every recorded position moves; a PIC delta is field minus anchor, both moved }
  for i := 0 to FixCount - 1 do
  begin
    if FixupPCRel[i] then
      FixupPicDelta[i] := NewOf(Fixups[i].CodePos) - NewOf(Fixups[i].CodePos - FixupPicDelta[i]);
    Fixups[i].CodePos := NewOf(Fixups[i].CodePos);
  end;
  for i := 0 to GlobFixCount - 1 do
  begin
    if GlobFixPCRel[i] then
      GlobFixPicDelta[i] := NewOf(GlobFix[i].CodePos) - NewOf(GlobFix[i].CodePos - GlobFixPicDelta[i]);
    GlobFix[i].CodePos := NewOf(GlobFix[i].CodePos);
  end;
  for i := 0 to CallFixCount - 1 do
  begin
    CallFix[i].CodePos := NewOf(CallFix[i].CodePos);
    if (i < Length(CallFixTarget)) and (CallFixTarget[i] >= 0) then CallFixTarget[i] := NewOf(CallFixTarget[i]);
  end;
  for i := 0 to ProcAddrFixCount - 1 do
  begin
    if ProcAddrPCRel[i] then
      ProcAddrPicDelta[i] := NewOf(ProcAddrFix[i].CodePos) - NewOf(ProcAddrFix[i].CodePos - ProcAddrPicDelta[i]);
    ProcAddrFix[i].CodePos := NewOf(ProcAddrFix[i].CodePos);
  end;
  for i := 0 to DynCallCount - 1 do
  begin
    if DynCallPCRel[i] then
      DynCallPicDelta[i] := NewOf(DynCallCodePos[i]) - NewOf(DynCallCodePos[i] - DynCallPicDelta[i]);
    DynCallCodePos[i] := NewOf(DynCallCodePos[i]);
  end;
  for i := 0 to LibcSyscallCallCount - 1 do LibcSyscallCallPos[i] := NewOf(LibcSyscallCallPos[i]);
  for i := 0 to CodeRefCount - 1 do
  begin
    CodeRefPos[i] := NewOf(CodeRefPos[i]);
    CodeRefTarget[i] := NewOf(CodeRefTarget[i]);
    if CodeRefAnchor[i] >= 0 then CodeRefAnchor[i] := NewOf(CodeRefAnchor[i]);
  end;
  for i := 0 to ProcCount - 1 do
    if Procs[i].BodyAddr >= 0 then
    begin
      if (Procs[i].BodyAddr < CodeLen) and (insAt[Procs[i].BodyAddr] < 0) then
        Fail('a body that starts inside an instruction (' + Procs[i].Name + ')', Procs[i].BodyAddr);
      Procs[i].BodyAddr := NewOf(Procs[i].BodyAddr);
      if (i < Length(ProcBodyEnd)) and (ProcBodyEnd[i] >= 0) then ProcBodyEnd[i] := NewOf(ProcBodyEnd[i]);
    end;
  DbgMainBodyStart := NewOf(DbgMainBodyStart);
  DbgMainBodyEnd := NewOf(DbgMainBodyEnd);
  if InitThunkOff >= 0 then InitThunkOff := NewOf(InitThunkOff);
  if FiniThunkOff >= 0 then FiniThunkOff := NewOf(FiniThunkOff);

  while CodeCapacity < newLen do GrowCode;
  for p := 0 to newLen - 1 do Code[p] := nc[p];
  if PxxDbgEnabled('i386.m16') then
    writeln(StdErr, 'i386.m16: ', nI, ' instructions, code ', CodeLen, ' -> ', newLen, ' bytes');
  CodeLen := newLen;

  ApplyCallFixups;
  for i := 0 to CodeRefCount - 1 do
    PatchCodeRefSlot(CodeRefPos[i], CodeRefTarget[i], CodeRefLink[i], CodeRefAnchor[i]);
end;

procedure DropEspArenaIfAllocatorDead;
{ The bare-ESP static heap arena is 64 KiB of SRAM. If DCE has proved its only
  reader dead, punch it out of BSS rather than reserving it for nobody.

  THE PREDICATE IS ONE PROC AND IT IS THE TRUE REFERENT, NOT A PROXY FOR ONE.
  `EspArena` is referenced from exactly one place in the tree --
  builtinheap.pas:1306, inside HeapMmap -- and `EspArenaUsed` only from 1301 and
  1305 in the same function. So "can anything read the arena" is exactly "is
  HeapMmap live", with no enumeration of allocator entry points to go stale.
  Measured 2026-09-22: `grep -n EspArena compiler/builtin/*.pas lib/rtl/*.pas`
  returns those three code lines and nothing else. Re-run it before adding a
  second reader; a new one silently invalidates this whole routine, and the
  failure it would produce is a live reference into a dropped region -- which
  BssRemap refuses loudly rather than resolving to a neighbour.

  It is the same predicate bug-a-the-nilpy-heap-arena-is-64-kib-of-dead-sram-
  on-the-esp-idf-profile used for the NilPy arena, and for the same stated
  reason: HeapMmap is the arena-refill call and the only route to a HeapPtr
  read. Two arenas, two seats, one predicate, arrived at independently.

  GATED ON DceLiveValid AND THAT IS NOT BELT-AND-BRACES. If DceLive was never
  computed, every entry reads as "not live" -- so the predicate comes out TRUE
  for every program and drops an arena the program is about to use. The guard
  is the difference between a size win and a heap based at a dropped address.
  --no-dce keeping the arena is also the positive control for this routine: it
  must still measure 66,812 B on the frozen-string witness.

  IT WAS GATED ON DceEnabled UNTIL 2026-09-23 AND THAT WAS THE WRONG FLAG, for
  a reason the paragraph above had exactly backwards. It claimed DceLive is "an
  unallocated dynamic array" when the pass does not run, which would at least
  make the `procIdx >= Length(DceLive)` test below fire. It is not: symtab.inc
  SetLengths it beside every other per-proc array, so after an opt-out it is
  allocated, correctly sized and ALL FALSE. The length test can therefore never
  fire, and the array's content is maximally misleading rather than obviously
  absent.

  And DceEnabled is the OPTION, not the outcome. DceRun opts out at RUNTIME for
  six further reasons -- `-g`, `--shared`, an unwired frontend, an .asm entry
  override -- with the option still True. `-g` on a bare ESP profile is the
  measured case: DCE turned itself off because "line/frame tables carry code
  offsets", so HeapMmap's body was still emitted, and this predicate read the
  all-False array, concluded its only reader was dead, and punched out the
  64 KiB arena that body still references. BssRemap then refused the live
  reference -- doing its job, and naming this predicate as the culprit, which
  is exactly what its own header promised it would do.
  bug-s-dwarf-g-on-a-bare-esp-profile-drops-the-heap-arena-it-still-references }
var procIdx, arenaIdx, usedIdx, heapUnit: Integer;
begin
  BssDropOff := 0;
  BssDropLen := 0;
  if not EspBareBoot then Exit;
  { DceLiveValid, NOT DceEnabled -- the outcome, not the option. See the header. }
  if not DceLiveValid then Exit;

  procIdx := FindProc('HeapMmap');
  { No builtinheap in this build -- there is no arena to drop. Common: a bare
    program that never pulls the unit pays nothing here already. }
  if procIdx < 0 then Exit;
  if (procIdx >= Length(DceLive)) or DceLive[procIdx] then Exit;

  heapUnit := InternStr('builtinheap');
  arenaIdx := FindSymInUnit('EspArena', heapUnit);
  { HeapMmap exists, so builtinheap is linked, so under PXX_ESP its arena must
    be too -- they are in one unit under one {$ifdef}. Absent means the unit's
    shape changed under this routine, and continuing would leave the predicate
    silently doing nothing. Say so. }
  if arenaIdx < 0 then
    ErrorNoPos('internal: HeapMmap is linked on a bare ESP profile but EspArena is not -- '
               + 'builtinheap''s PXX_ESP arm changed shape; see DropEspArenaIfAllocatorDead');

  BssDropOff := Syms[arenaIdx].Offset;
  BssDropLen := SymAllocSize[arenaIdx];

  { EspArenaUsed is declared immediately after the arena and is dead for the
    same reason, but it is four bytes and folding it in would make the hole
    depend on declaration adjacency. Left alone deliberately: the hole is ONE
    named object, so a later reader can check it against SymAllocSize. }
  usedIdx := FindSymInUnit('EspArenaUsed', heapUnit);
  if usedIdx < 0 then ;   { not required; the arena alone is the win }

  { Everything above the hole shifts down by BssDropLen, so the shift must
    preserve 8-alignment or an aarch64/riscv64 8-byte access above it faults.
    HEAP_ARENA's every tier is a multiple of 8 and the array is Int64-celled,
    so this holds -- assert it rather than trust it, because the tiers are
    user-selectable with -dPXX_ESP_HEAP_*. }
  if (BssDropLen mod 8) <> 0 then
    ErrorNoPos('internal: EspArena size ' + AIntToStr(BssDropLen) +
               ' is not a multiple of 8; dropping it would misalign every BSS object above it');
  if (BssDropOff mod 8) <> 0 then
    ErrorNoPos('internal: EspArena offset ' + AIntToStr(BssDropOff) + ' is not 8-aligned');

  Dec(BSSSize, BssDropLen);
  if DceReport then
    writeln('dce: esp arena dropped -- ', BssDropLen, 'B at bss+', BssDropOff,
            ' (HeapMmap is dead, so nothing can read it)');
end;
