{ ===== pasparser_prog.inc — Pascal frontend: program/unit driver =============

  Carved out of pasparser_*.inc, byte-for-byte, by
  refactor-a-carve-out-plexer-pparser-so-p-owns-its-own-files.

  Owned by Track P (Pascal frontend). Textually included from pasparser.inc at
  exactly the point it used to occupy, so include ORDER is unchanged — that is
  what makes the carve-out provable by the self-host fixedpoint rather than by
  reading it.

  Contents: ParseProgram and the drivers around it — the emitted-runtime forward
  registration, the main body, unit init/finalization ordering, the goto-fixup
  verification, and the final ApplyCallFixups.

  DO NOT factor anything here into a shared helper with pyparser.inc/cparser.inc.
  What is shared between frontends is the AST and the IR, never the parser:
  devdocs/dev/the-substrate-is-ast-and-ir-not-the-parser.md }

{ ===== Program ===== }

procedure RegisterEmittedStringRuntimeForwards;
{ Forward-declare exactly the builtinheap procs that EmitAnsiStringRuntime's own
  machine code CALLS, so the shims can be emitted BEFORE builtinheap is parsed.

  The ordering is not a preference: the emitted runtime sits right after the
  entry stub and is reached by a direct relative `call`, so every site that
  calls it must be compiled after it — which includes the pulled RTL units
  themselves. Emitting it after the pull is therefore too late, and pre-declaring
  is the price. `ParseUsesUnit` fills the bodies in.

  ONE copy, shared by the drivers that need it. It exists because there were
  two hand-rolled copies (Pascal's ParseProgram and NilPy's) and the C driver
  had NONE — so a Pascal unit `#include`d from C compiled a call to
  AnsiStrFromLiteralAddr while that address was still 0, i.e. a call to the ELF
  entry point (bug-a-c-driver-omits-rtl-stubs-for-an-imported-pascal-unit).
  ParseProgram still registers a much larger, target-conditional SUPERSET
  inline (variants, interface ARC, the float writers, the xtensa divide
  helpers); this is the minimum the emitter itself needs, and adding a call to
  the emitted runtime is what makes a driver need it. }
var i: Integer; savedUnitIdx: Integer;
    dummyNames: array[0..3] of AnsiString;
    dummyTypes: array[0..3] of TTypeKind;
begin
  savedUnitIdx := CurrentUnitIdx;
  CurrentUnitIdx := InternStr('builtinheap');
  dummyNames[0] := 'size';    dummyTypes[0] := tyNativeInt;
  dummyNames[1] := 'align';   dummyTypes[1] := tyInteger;
  i := RegisterProc('PXXAlloc', True, tyPointer, 2, dummyNames, dummyTypes);
  dummyNames[0] := 'p';       dummyTypes[0] := tyPointer;
  i := RegisterProc('PXXFree', False, tyPointer, 1, dummyNames, dummyTypes);
  { the emitted obj blobs call these (feature-nilpy-object-reclamation) }
  i := RegisterProc('PXXObjRetain', False, tyPointer, 1, dummyNames, dummyTypes);
  i := RegisterProc('PXXObjRelease', False, tyPointer, 1, dummyNames, dummyTypes);
  { And the emitted INTERFACE blobs call these, for the same reason and in the
    same place. They were registered only in ParseProgram's superset at first,
    which is the exact mistake this routine's header describes: the blobs are
    emitted by EmitAnsiStringRuntime for EVERY driver, so a NilPy program --
    which cannot contain an interface and never asks for one -- died at
    `compiler error: PXXIntfAddRefAny not registered before EmitAnsiStringRuntime`
    before compiling a line of its own. Caught by gate.sh quick's NilPy canary.
    Gated exactly as ParseProgram gates them: the bodies are {$ifndef PXX_ESP}
    in builtinheap, and no ESP backend emits these blobs either.
    bug-p-a-variant-cannot-hold-an-interface }
  if (TargetArch <> TARGET_XTENSA) and (TargetArch <> TARGET_RISCV32) then
  begin
    i := RegisterProc('PXXIntfAddRefAny', True, tyNativeInt, 1, dummyNames, dummyTypes);
    i := RegisterProc('PXXIntfReleaseAny', True, tyNativeInt, 1, dummyNames, dummyTypes);
  end;
  dummyNames[0] := 'p';       dummyTypes[0] := tyPointer;
  dummyNames[1] := 'newSize'; dummyTypes[1] := tyNativeInt;
  dummyNames[2] := 'align';   dummyTypes[2] := tyInteger;
  i := RegisterProc('PXXRealloc', True, tyPointer, 3, dummyNames, dummyTypes);
  dummyNames[0] := 'len';     dummyTypes[0] := tyNativeInt;
  dummyNames[1] := 'src';     dummyTypes[1] := tyPointer;
  i := RegisterProc('PXXStrFromLit', True, tyPointer, 2, dummyNames, dummyTypes);
  dummyNames[0] := 'lenA';    dummyTypes[0] := tyNativeInt;
  dummyNames[1] := 'srcA';    dummyTypes[1] := tyPointer;
  dummyNames[2] := 'srcB';    dummyTypes[2] := tyPointer;
  dummyNames[3] := 'lenB';    dummyTypes[3] := tyNativeInt;
  i := RegisterProc('PXXStrConcat', True, tyPointer, 4, dummyNames, dummyTypes);
  dummyNames[0] := 'pairs';   dummyTypes[0] := tyPointer;
  dummyNames[1] := 'count';   dummyTypes[1] := tyNativeInt;
  i := RegisterProc('PXXStrConcatN', True, tyPointer, 2, dummyNames, dummyTypes);
  dummyNames[0] := 'strSlot'; dummyTypes[0] := tyPointer;
  dummyNames[1] := 'srcB';    dummyTypes[1] := tyPointer;
  dummyNames[2] := 'lenB';    dummyTypes[2] := tyNativeInt;
  i := RegisterProc('PXXStrAppend', False, tyPointer, 3, dummyNames, dummyTypes);
  dummyNames[0] := 'strSlot'; dummyTypes[0] := tyPointer;
  dummyNames[1] := 'srcH';    dummyTypes[1] := tyPointer;
  i := RegisterProc('PXXStrAppendStr', False, tyPointer, 2, dummyNames, dummyTypes);
  dummyNames[1] := 'chCode';  dummyTypes[1] := tyNativeInt;
  i := RegisterProc('PXXStrAppendChar', False, tyPointer, 2, dummyNames, dummyTypes);
  dummyNames[0] := 'dest';    dummyTypes[0] := tyPointer;
  dummyNames[1] := 'right';   dummyTypes[1] := tyPointer;
  i := RegisterProc('PXXVarStrAppend', True, tyInt64, 2, dummyNames, dummyTypes);
  dummyNames[0] := 'path';    dummyTypes[0] := tyPointer;
  i := RegisterProc('PXXStrLoadFile', True, tyPointer, 1, dummyNames, dummyTypes);
  CurrentUnitIdx := savedUnitIdx;
end;

procedure DetectPascalRuntimeNeeds(var needsHeap, needsAnsiRuntime, needsDivStub: Boolean);
{ Conservative pre-scan for optional emitted runtime support. Imported units
  are treated as opaque: keep the support bundle if uses is present. }
var i, j, depth: Integer; name: AnsiString;
begin
  needsHeap := False;
  { THE ROUTINE IS `PasInitDefines` AND IT IS SPELLED THAT WAY ON PURPOSE.
    Three comments in this tree -- this one, builtinheap.pas and bparser.inc --
    called it `PasApplyDefaults` until 2026-09-22, and there has never been a
    procedure by that name anywhere in compiler/. They cited each other, and a
    dozen tickets cited them, so a grep for the name returned nine confident
    hits and no code. Found by frankz-e5 reading a commit of mine that had just
    added the third. This file's own name-is-not-the-thing rule with the thing
    missing outright: a search matches prose about a routine as readily as the
    routine, and here there was only prose.

    A PHANTOM NAME IS NOT A DEGRADED NAME, WHICH IS WHY IT SURVIVES. An
    80%-accurate name is worse than a 0%-accurate one because the part you
    sample confirms it -- but an inaccurate name eventually MEETS a case it
    describes wrongly, and the mismatch is the correction. A name with no
    referent never meets anything. There is no ground truth anywhere in the
    loop, every reader finds corroboration, and each new citation raises
    apparent confidence without adding evidence, because the sources are each
    other. That is an indefinite equilibrium, not slow decay.

    DISCHARGE, one command at the one moment it is cheap:
    `grep -rn 'procedure <Name>'`, NEVER `grep -rn <Name>`. The bare form
    returns the prose and reads as confirmation -- which is the entire failure.
    Here the discriminating form returns exactly one line, paslexer.inc:923.

    AND DO NOT EXPECT A GREP FOR THE DEAD NAME TO RETURN ZERO. It returns ONE:
    this note, which quotes it deliberately so a reader who meets the old name
    elsewhere lands here. The commit that made this fix claimed `returns 0` in
    its own verification line and was wrong, precisely BECAUSE the fix works
    this way. Say "returns only the correction note". frankz-e5 hit the same
    shape the same day on a ghost sha, where the correction quoting the dead id
    made `progress.sh check` re-report the fix as the defect -- so expect one
    rather than zero whenever a repair is PROSE rather than deletion. }
  { EVIDENCE, not the define. PasInitDefines (paslexer.inc:923) defines
    PXX_MANAGED_STRING unconditionally, so asking PasDefineExists here answered
    True for EVERY program ever compiled, and the whole AnsiString bundle --
    plus the heap unit
    it drags in through needsHeap below -- was emitted into sources that never
    name a string. Measured 2026-09-22 at fda77c48b8ee: x86-64 hello-world
    25016 -> 4472 bytes (-82.1%), and xtensa --esp-profile=bare 860 -> 58 bytes
    of code with procs 88 -> 0.

    THE FAILURE DIRECTION IS SAFE, AND THAT IS WHAT MAKES AN EVIDENCE SCAN
    TRACTABLE HERE: under-detecting cannot produce a wrong binary, only a
    compile error. Two independent guards enforce it, which is why this is not
    resting on one measurement. On x86-64 the stub address stays 0 and
    IREmitCodeCall refuses by name ("call to a runtime stub that was never
    emitted"); on the five cross targets the builtin unit is simply absent and
    the symbol lookup refuses ("PXXStrDecRef not found", "PXXStrConcat",
    "PXXStrEq", "PXXWriteStrMW"). Measured over six string shapes x six
    targets: 36 of 36 refused, 0 built. Measured over nine string-valued
    builtin expressions naming no type: 3 constant-folded and agreed with the
    oracle, 6 refused, 0 silently wrong.

    So a name missing from this scan is a BUILD BREAK, never a miscompile --
    loud, attributable, and fixed by adding the name. Over-detecting costs
    only size. Every name below was verified to need the bundle by building it
    against a needsAnsiRuntime := False compiler and watching it refuse; do the
    same before deleting one. }
  needsAnsiRuntime := False;
  { div-by-zero abort stub (feature-opt-div0-stub-on-use): only integer
    `div`/`mod` sites can branch to it, and only when no builtinheap
    PXXDivZero is in the program — a unit-bearing program (tkUses => heap)
    always has PXXDivZero, so the stub matters exactly for unit-free sources,
    whose division must appear as a div/mod TOKEN in this scan. `/` yields a
    float in Pascal — no integer-div check. Division-free programs skip the
    stub and its 37-byte message. }
  needsDivStub := False;
  i := 0;
  while i < TokCount do
  begin
    if Tokens[i].Kind in [tkUses, tkArray, tkClass] then
      needsHeap := True;
    { A RECORD, on the four targets whose aggregate epilogue lowers a whole-
      record copy onto builtinheap's PXXMemMove -- see
      TargetCodegenCallsHeapRuntime (emit.inc), which owns that target set and
      names both mechanisms. tkArray and tkClass are already in the line above
      and record was simply missing; it is gated where they are not because
      x86-64 and i386 copy a record inline and pay nothing.

      THE REPORTED TRIGGER WAS A FUNCTION RETURNING A RECORD BY VALUE AND THAT
      IS ONE SHAPE OF FOUR. frankh-c0 reduced it to that and proposed matching
      the construct -- collect `<ident> = record` names, then match
      `function ... : <that ident>`. Varying the shape first is what stopped a
      precise rule from being written for a quarter of the defect. Measured
      2026-09-22, riscv32 --platform=posix, one row each: `r := q` whole-record
      assignment BREAKS, a record PARAMETER by value BREAKS, a record FUNCTION
      RESULT breaks, `r := K` from a typed const BREAKS. Field-only use
      (`r.a := 7`) is the single shape that builds, so the thing that needs the
      unit is any record used as a VALUE, which no token-level rule can
      separate from a record declaration without becoming a parser.

      `object` IS CAUGHT BY NAME AND NOT BY KIND, and that is not a stylistic
      choice: it lexes as an ordinary tkIdent (pasparser_generic.inc asks
      `DGenIdentIs(j, ''object'')` everywhere), so a kind-only test misses
      `TB = object ... end` entirely -- measured, same four shapes, same break.
      Exactly the trap the `string`/tkString_T paragraph below describes, in a
      second keyword. `packed record` needs nothing extra: the tkRecord is
      still there.

      OVER-DETECTION IS NOT FREE and it is the reason this arm is worth
      re-reading rather than widening -- but the bare-ESP figure this paragraph
      carried for one hour is retired. Written as: on --esp-profile=bare
      pulling builtinheap costs a 65,536 B EspArena, so a bare program that
      DECLARES a record and only touches its fields pays ~16% of the chip's
      SRAM. True at binary 81bf5f94fb6f. 04e20af2c drops that arena when DCE
      proves HeapMmap dead, and the same program at 8c22736b1a7d is
      bss 652 -> 1,288 B, with and without --dce -- a difference of 65,536
      exactly. So over-detection here costs ~636 B now, not ~66 KB, and the
      x86-64 size is what this arm's gate is actually protecting. Under-detection is a build break and
      over-detection is that arena, so neither direction is free here and the
      real repair is feature-a-pull-builtinheap-on-demand-instead-of-predicting
      -it, which reacts to the emitted call instead of guessing from tokens.
      Do NOT add a bare-ESP exclusion the way the write/writeln arm below has
      one: writeln emits NOTHING on that profile, so there is no helper to
      resolve, whereas a record copy there emits a real PXXMemMove call and
      frankh-c0 measured it refusing on esp32c3 and esp32s3.

      SECOND FRONTEND, SAME CLASS, AND THE FIRST ONE IS ALREADY IN done/:
      bug-a-cfront-riscv32-byval-record-result-pxxmemmove -- C to riscv32, a
      by-value record result emitting PXXMemMove with no builtinheap injected,
      2026-07-20, p70, and it rooted an 18-job regression cascade. Two
      frontends, two unrelated causes, one shape. So the thing to check when a
      driver learns to decide builtinheap for itself is not this arm but the
      question underneath it, and the answer belongs one layer down:
      feature-a-pull-builtinheap-on-demand-instead-of-predicting-it. }
    if ((Tokens[i].Kind = tkRecord) or
        ((Tokens[i].Kind = tkIdent) and TokenCaseEqual(i, 'object'))) and
       TargetCodegenCallsHeapRuntime then
      needsHeap := True;
    { `string` is a KEYWORD here, not an identifier: paslexer.inc maps it to
      tkString_T, so the CaseEqual arm below could never have seen it and the
      name-based catch alone would silently miss every `var s: string`. The
      ident spelling is matched there as well, because that 6-char keyword
      table only recognises `string` and `String` -- an all-caps STRING lexes
      as tkIdent and Pascal is case-insensitive. Catching both closes the gap
      for this scan without touching the lexer. }
    if Tokens[i].Kind = tkString_T then
      needsAnsiRuntime := True;
    { System's writable ExitCode and ErrorAddr are DECLARED in builtinheap,
      whose interface names resolve bare -- but only in a program that pulls
      the unit. `exitcode := 0` or `erroraddr := nil` alone, the erroru.pp
      idiom in a unit-free program, was `undefined variable`. Naming either
      pulls it. feature-b-erroraddr-is-missing-from-system }
    if (Tokens[i].Kind = tkIdent) and
       (TokenCaseEqual(i, 'exitcode') or TokenCaseEqual(i, 'erroraddr')) then
      needsHeap := True;
    { write/writeln route through the builtinheap formatters on riscv32 and
      xtensa -- PXXWriteNL for a bare newline, PXXWriteDecW for an integer --
      so the statement's own token pulls the unit there. FOURTH instance in
      this routine of what the float, readln and frozen-field-width paragraphs
      below all describe: THE DEPENDENCY WAS MOVED AND THIS IS WHERE IT HAS TO
      BE PAID. It only surfaced now because needsAnsiRuntime was unconditional
      and forced needsHeap through the tail of this routine, so these two
      targets have been riding on a flag that had nothing to do with writing.

      Measured 2026-09-22, `WriteLn('lit')` and `WriteLn(i)` against a
      needsAnsiRuntime := False compiler, all seven targets: x86-64, i386,
      arm32, aarch64 and wasm32 build and run; riscv32 and xtensa refuse with
      "PXXWriteNL not found" / "PXXWriteDecW not found". A program with no I/O
      at all builds on all seven, which is the row that keeps this narrow.

      EXCEPT ON THE BARE ESP PROFILE, WHERE write/writeln EMIT NOTHING AT ALL
      -- pasparser_stmt.inc warns about exactly that ("there is no console")
      and then emits no call, so there is no helper to resolve and forcing the
      unit here would cost the whole prize on the one target that needs it
      most. Measured: bare xtensa hello-world stays at code=860B procs=88 with
      this arm unguarded, against code=58B procs=0 with it guarded.

      wasm32 JOINED 2026-09-24: its write arm lowers onto the same builtinheap
      family (WasmWriteHelper), so it has the riscv32 dependency. The
      "wasm32 builds and runs" row above was riding on something else pulling
      the unit, and by v423 nothing did: `writeln(6*7)` emitted `main` as
      `unreachable` and trapped (frankd-a3). }
    if (Tokens[i].Kind in [tkwrite, tkwriteln]) and
       ((TargetArch = TARGET_RISCV32) or (TargetArch = TARGET_XTENSA) or
        (TargetArch = TARGET_WASM32)) and
       (not ((TargetPlatform = PLATFORM_ESP) and EspBareBoot)) then
      needsHeap := True;
    { A `:w` / `:w:d` FORMAT SPEC on any target. `writeln(r.a:0:0)` lowers to
      PXXWriteFloatFixed, which lives in builtinheap, and the width form
      reaches the padding writers the same way -- none of which the arm above
      sees, because it is target-gated and this is not about the target.
      Measured 2026-09-22: test/test_cross_aggregate_stackargs.pas died at its
      line 57 with `unresolved forward: PXXWriteFloatFixed`, and it is a
      writeln of THREE `:0:0` fields with no float literal and no `/` anywhere
      in the file -- so neither the tkFloat nor the tkSlash arm below can see
      it. The colon must be at the argument list's OWN depth: a nested call's
      colon belongs to that call, and a `case` label or a type annotation
      inside the parens would otherwise read as a format spec. }
    if (Tokens[i].Kind in [tkwrite, tkwriteln]) and (i + 1 < TokCount) and
       (Tokens[i + 1].Kind = tkLParen) then
    begin
      j := i + 1; depth := 0;
      while j < TokCount do
      begin
        if Tokens[j].Kind = tkLParen then Inc(depth)
        else if Tokens[j].Kind = tkRParen then
        begin
          Dec(depth);
          if depth <= 0 then Break;
        end
        else if (Tokens[j].Kind = tkColon) and (depth = 1) then
        begin
          needsHeap := True;
          Break;
        end;
        Inc(j);
      end;
    end;
    { {$Q+} OVERFLOW CHECKS, which are not a token at all -- the switch is
      lexically scoped and recorded per token in TokQChecks, read at BINOP
      creation. An arithmetic BINOP under it emits a call to builtinheap's
      PXXOverflow, so the unit has to be there. Measured 2026-09-22:
      test_qplus_narrowing_store.pas and test_qplus_survives_ambient_units.pas
      both died with `{$Q+}: PXXOverflow runtime helper not found (builtinheap
      not loaded)` -- and the second is a test NAMED for surviving ambient
      units, i.e. a guard already written against this class, catching it.

      {$R+} IS NOT A SIBLING AND I CHECKED RATHER THAN PAIRING THEM: a range
      check is emitted inline and needs no helper. `{$R+}` with `b: Byte;
      i: Integer; b := i` builds at 38 procs. My first R probe used
      `array[0..3]` and reported 149 -- tkArray forces the heap on its own, so
      the setup had destroyed the thing under test and the row would have
      justified a trigger that does nothing.

      CORRECTED 2026-09-24: {$R+} IS A SIBLING. It BUILDS without the unit
      because both range-check emitters (IRWrapChkBounds, NDChkIdx) fell
      through to a silent passthrough when PXXRangeChkI64 was absent, so
      `b := i` at 38 procs built, ran, and stored 44 for 300 with no trap. A
      build row is not a run row. It surfaced as
      test_a_lifted_nested_routine_keeps_its_token_channels going red, bisected
      to this change. Same trigger as {$Q+}, and the emitters now refuse
      instead of passing through. }
    if (i < Length(TokQChecks)) and TokQChecks[i] then
      needsHeap := True;
    if (i < Length(TokRChecks)) and TokRChecks[i] then
      needsHeap := True;
    { `for ch in 'abc'` -- a string LITERAL as a for-in iterable. The lowering
      parks it in a hidden AnsiString temp and stores through
      AnsiStrReleaseAddr, so it needs the string runtime while the program
      mentions no string type at all. From 523833fde3 it refused with `call to
      a runtime stub that was never emitted` (fpc-testsuite tforin17.pp,
      T's conformance shard 3). A string CONST and a set literal already
      build; only this shape was missing. }
    if (i >= 3) and (Tokens[i].Kind = tkString) and (Tokens[i - 1].Kind = tkIn) and
       (Tokens[i - 3].Kind = tkFor) then
      needsAnsiRuntime := True;
    { `div` / `mod` OFF x86-64. Every backend's pre-divide zero check calls
      builtinheap's PXXDivZero (DivZeroCheckProc); x86-64 alone has a
      unit-free fallback stub, and elsewhere a missing helper means NO CHECK
      -- a divide by zero printed 0 and carried on, on aarch64, from
      523833fde3 until test-core's divzero4 rows caught it on 2026-09-24. The
      same silent-passthrough shape as {$R+} above, so the same answer. }
    if ((Tokens[i].Kind = tkDiv) or (Tokens[i].Kind = tkMod)) and
       (TargetArch <> TARGET_X86_64) and not NoDivCheck and
       (TargetPlatform <> PLATFORM_ESP) then   { ESP: 0, no helper -- DivZeroYieldsZero }
      needsHeap := True;
    { A PROCEDURAL TYPE -- `= procedure`, `: function`, `procedure of object`
      in a type or var position. A call through one carries the default-on
      nil check (IRWrapNilChk), which calls builtinheap's PXXNilRef and passes
      through in silence when the unit is absent. Unlike the two arms above,
      that passthrough changes no working program's output. A nil call still
      dies, but as a jump to address 0 (SIGSEGV, no frame) instead of runtime
      error 216. So the emitter stays lax and the evidence goes here:
      test_nil_check_procvar exited 139 from 523833fde3 until 2026-09-24.
      Keyed on the DECLARATION, so a procedural type imported from a unit that
      pulls nothing is not covered. --no-nil-check turns it off; a
      {$NILCHECKS ON} under --no-nil-check is not seen here. }
    if ((Tokens[i].Kind = tkProcedure) or (Tokens[i].Kind = tkFunction)) and
       (i > 0) and ((Tokens[i - 1].Kind = tkEq) or (Tokens[i - 1].Kind = tkColon)) and
       not NoNilCheck then
      needsHeap := True;
    { A string LITERAL is not evidence on its own -- `WriteLn('Hello')` is the
      program this whole change exists to shrink, and it needs nothing. A
      literal standing next to a concat or a comparison IS evidence: measured,
      `WriteLn('ab' + 'cd')` refuses without the bundle while WriteLn of a bare
      literal builds and runs. So the test is the OPERATOR beside the literal,
      never the literal itself. }
    if (Tokens[i].Kind = tkString) and
       (((i > 0) and (Tokens[i - 1].Kind in
           [tkPlus, tkEq, tkNeq, tkLt, tkLe, tkGt, tkGe])) or
        ((i + 1 < TokCount) and (Tokens[i + 1].Kind in
           [tkPlus, tkEq, tkNeq, tkLt, tkLe, tkGt, tkGe]))) then
      needsAnsiRuntime := True;
    if (Tokens[i].Kind = tkDiv) or (Tokens[i].Kind = tkMod) then
      needsDivStub := True;
    { read/readln/Eof reach stdin through the ONE shared line buffer that lives
      in builtinheap -- PXXLineEnsure, PXXReadLine, PXXReadVar*, PXXStdinEof --
      so the statement's own token pulls the unit. Third instance in this
      routine of the same thing the float and frozen-field-width paragraphs
      below describe: THE DEPENDENCY WAS MOVED AND THIS IS WHERE IT HAS TO BE
      PAID.

      It was cross-target-only until 2026-09-18. x86-64 emitted a self-contained
      reader over its own fixed 4096-byte BSS buffer and needed nothing; it now
      shares the demand-allocated one, because the two spellings had drifted to
      different capacities on the same program and the same input. Under
      -uPXX_MANAGED_STRING nothing else pulls the block in, so `readln(i)` in a
      frozen build stopped compiling with "compiler error: PXXLineEnsure not
      found in builtin unit". Measured against the PINNED compiler: x86-64 built
      and ran it, and the five cross targets already failed with "PXXReadLine
      not found" -- so this closes a regression on one target and a hole that
      predates it on five. }
    if (Tokens[i].Kind = tkRead) or (Tokens[i].Kind = tkReadln) then
      needsHeap := True;
    { an exception nobody handles ends through PXXUnhandledExit, which runs the
      finalizations. The tokens are those that emit the exception stubs: a try,
      a raise, a for-in, `operator Finalize` }
    if TargetPlatform <> PLATFORM_ESP then
    begin
      if Tokens[i].Kind in [tkTry, tkRaise] then needsHeap := True;
      if (Tokens[i].Kind = tkIdent) and (i > 0) and (Tokens[i - 1].Kind = tkIdent) and
         TokenCaseEqual(i, 'finalize') and TokenCaseEqual(i - 1, 'operator') then
        needsHeap := True;
      if Tokens[i].Kind = tkFor then
      begin
        j := i + 1;
        while (j < TokCount) and
              not (Tokens[j].Kind in [tkDo, tkSemicolon, tkEOF]) do
        begin
          if Tokens[j].Kind = tkIn then begin needsHeap := True; Break; end;
          Inc(j);
        end;
      end;
    end;
    { EVERY target writes floats through the builtinheap Pascal helpers
      (PXXWriteFloat*), so any float-producing token pulls the unit.
      tkSlash counts: integer / integer yields a float.

      This used to name only the 32-bit cross targets, because x86-64 and
      aarch64 had self-contained hand-written emitters. They no longer do —
      both now shim onto PXXWriteFloatSci/Nat/Fixed so there is ONE correctly
      rounded formatter instead of four
      (bug-a-writeln-float-exponent-form-not-correctly-rounded,
      bug-a-writeln-nonfinite-float-aarch64-emitters-unchecked). A program that
      writes a float but needs no heap — the Algol and Fortran skeletons are
      exactly that — then failed with "compiler error: PXXWriteFloatSci not
      found", because the whole registration block lives under `needHeapUnit`.
      Shimming moved the dependency; this is where it has to be paid. }
    if Tokens[i].Kind in [tkFloat, tkSlash, tkReal_T, tkSingle_T, tkDouble_T, tkExtended_T] then
      needsHeap := True;
    { A FROZEN STRING WRITTEN WITH A FIELD WIDTH pulls the unit too, for exactly
      the reason the float paragraph above gives — the dependency was moved and
      this is where it has to be paid.

      Five of the seven backends hand `write(s:9)` to PXXWriteFrozenW rather
      than emitting the padding themselves, because the pad is max(0, wid-len)
      and the length is a RUNTIME quantity; only x86-64 emits it inline. So on
      those five the helper must be present, and it lives in the block under
      needHeapUnit. Under -uPXX_MANAGED_STRING nothing else pulls that block in,
      and `WriteLn(s:9)` for `s: string[10]` failed to build with "compiler
      error: PXXWriteFrozenW not found". Confirmed pre-existing against the
      PINNED compiler, so this is not fallout from the byte-prefix work — it is
      a build combination nothing wired, found by adding a nonzero-field-width
      row to the phase-2 tests.

      The scan is narrow deliberately. A bare tkColon is in every var
      declaration and would pull the heap unit into every program on five
      targets; the field width is a colon INSIDE a write's argument list, so
      that is what this looks for.
      feature-p-implement-the-real-tyshortstring-byte-prefix-layout }
    if (Tokens[i].Kind in [tkwrite, tkwriteln]) and
       (TargetArch <> TARGET_X86_64) then
    begin
      j := i + 1;
      depth := 0;
      while j < TokCount do
      begin
        if Tokens[j].Kind = tkLParen then Inc(depth)
        else if Tokens[j].Kind = tkRParen then
        begin
          Dec(depth);
          if depth <= 0 then Break;
        end
        else if (Tokens[j].Kind = tkColon) and (depth >= 1) then
        begin
          needsHeap := True;
          Break;
        end
        else if (depth = 0) and (Tokens[j].Kind <> tkLParen) then Break;
        Inc(j);
      end;
    end;
    if Tokens[i].Kind = tkUses then
      needsAnsiRuntime := True;
    if Tokens[i].Kind = tkIdent then
    begin
      name := GetTokenStr(i);
      { The managed-string type NAMES, taken from BuiltinScalarTypeKind in
        pasparser_lval.inc -- that function is the authority on which spelling
        yields tyAnsiString/tyVariant, and this list is its shadow. Every one
        was measured to refuse against a needsAnsiRuntime := False compiler,
        including ShortString and string[N]: a frozen string still reaches the
        bundle for its concat and write helpers, so there is no win in trying
        to tell frozen from managed here and the scan does not try. }
      if CaseEqual(name, 'AnsiString') or CaseEqual(name, 'Variant') or
         CaseEqual(name, 'string') or CaseEqual(name, 'ShortString') or
         CaseEqual(name, 'UnicodeString') or CaseEqual(name, 'WideString') or
         CaseEqual(name, 'UTF8String') or CaseEqual(name, 'RawByteString') or
         CaseEqual(name, 'OleVariant') then
        needsAnsiRuntime := True;
      { String-VALUED intrinsics that name no type. `Copy('abc',1,2)` in a
        program with no string declaration is otherwise invisible to this
        scan -- measured refusing, as did Pos, Concat and UpCase. Length, Chr
        and Ord are deliberately absent: measured constant-folding to the same
        answer as the oracle with no bundle present, so listing them would buy
        nothing but size. }
      { PromoInt's runtime, promocore, is written in ordinary Pascal OVER
        MANAGED STRINGS -- ParseProgram's own `if needsPromoInt` block says so
        in those words while setting only needHeapUnit. It must be detected
        HERE, in the pre-scan, and not at that block: needHeapUnit is computed
        from this routine's answers, and the helper-registration block and
        EmitAnsiStringRuntime both run BEFORE ParseProgram learns about
        PromoInt. Setting it late gets builtinheap emitted with its string
        helpers unregistered, which is a second, later refusal rather than a
        fix -- measured 2026-09-22, both arms, on
        test/test_promoint_bitwise.pas: builtinheap.pas:5979 "stub that was
        never emitted" when set nowhere, "PXXStrFromLit helper not found in
        builtin unit" when set at the ParseProgram site. }
      if CaseEqual(name, 'PromoInt') or CaseEqual(name, 'PromoInt64') or
         CaseEqual(name, 'PromoInt32') then
        needsAnsiRuntime := True;
      if CaseEqual(name, 'Copy') or CaseEqual(name, 'Pos') or
         CaseEqual(name, 'Concat') or CaseEqual(name, 'UpCase') or
         CaseEqual(name, 'LowerCase') or CaseEqual(name, 'UpperCase') or
         CaseEqual(name, 'Delete') or CaseEqual(name, 'Insert') or
         CaseEqual(name, 'Str') or CaseEqual(name, 'Val') or
         CaseEqual(name, 'WriteStr') or
         CaseEqual(name, 'StringOfChar') or CaseEqual(name, 'SetString') or
         CaseEqual(name, 'IntToStr') or CaseEqual(name, 'FloatToStr') or
         CaseEqual(name, 'Format') or CaseEqual(name, 'Trim') or
         CaseEqual(name, 'Space') then
        needsAnsiRuntime := True;
      if ((TargetArch = TARGET_I386) or (TargetArch = TARGET_ARM32) or
          (TargetArch = TARGET_XTENSA) or (TargetArch = TARGET_RISCV32)) and
         (CaseEqual(name, 'Single') or CaseEqual(name, 'Double') or
          CaseEqual(name, 'Real') or CaseEqual(name, 'Extended')) then
        needsHeap := True;
      { Eof with no read in the program still needs PXXStdinEof / the buffer
        state it reads. Conservative by design, like the rest of this scan: a
        file Eof(f) pulls the unit too, and a unit-bearing program has it
        already. }
      if CaseEqual(name, 'Eof') then
        needsHeap := True;
      if CaseEqual(name, 'New') or CaseEqual(name, 'Dispose') or
         CaseEqual(name, 'ReallocMem') or CaseEqual(name, 'SetLength') or
         { getmem/freemem are soft keywords (plain idents) now — match by name
           like New/Dispose, replacing the old tkGetMem/tkFreeMem kind check. }
         CaseEqual(name, 'GetMem') or CaseEqual(name, 'FreeMem') then
        needsHeap := True;
    end;
    Inc(i);
  end;
  { THE TWO FLAGS ARE ONE FLAG, IN BOTH DIRECTIONS, AND THE SECOND DIRECTION IS
    NOT SYMMETRY FOR ITS OWN SAKE -- builtinheap's OWN BODY calls the string
    stubs, so emitting that unit without the AnsiString runtime leaves a call
    to address 0 inside code the compiler appended itself. Measured 2026-09-22:
    test/test_promoint_bitwise.pas declares PromoInt, which loads promocore,
    which pulls builtinheap; with only the first implication the build died at
    builtinheap.pas:5979 -- a Variant helper in a unit the programmer never
    wrote and cannot see. The gate caught it in the quick tier, which is the
    failure direction this change was designed to have.

    Coupling costs nothing this change was trying to win: a program that needs
    the heap unit ALREADY paid for the bundle under the old unconditional
    behaviour, and the programs the prize comes from -- hello-world, bare ESP
    code -- need NEITHER flag and are measured at procs=0. }
  if needsAnsiRuntime then needsHeap := True;
  if needsHeap then needsAnsiRuntime := True;
end;

procedure FixupTVarRecLayout;
{ builtinheap declares TVarRec with three sequential fields; here we overlap
  VAnsiString onto the value union (VInteger's offset) and right-size the record
  to a pointer-sized tag plus one pointer-sized value slot — exactly FPC's
  system.TVarRec (SizeOf 16 on x86-64, 8 on i386). Records the resolved id in
  TVarRecId for the `array of const` parser/lowering paths. }
var ci, fi: Integer;
begin
  TVarRecId := REC_NONE;
  ci := FindUClass('TVarRec');
  if ci < 0 then Exit;
  TVarRecId := REC_UCLASS_BASE + ci;
  { Overlap every value-union field onto the single pointer-sized value slot at
    offset TARGET_PTR_SIZE (field 0 = VType stays at offset 0). VInteger already
    lands there from the sequential layout; VAnsiString/VBoolean/VChar/VPointer/
    VPChar/VInt64/VExtended are forced onto it so `array of const` element reads
    by tag all hit the same slot — exactly FPC's variant TVarRec. }
  for fi := UClsFBase[ci] + 1 to UClsFBase[ci] + UClsFCount[ci] - 1 do
    UFldOff_[fi] := TARGET_PTR_SIZE;
  UClsSize_[ci] := 2 * TARGET_PTR_SIZE;
  UClsAlign[ci] := TARGET_PTR_SIZE;
end;

function CTlsArrayInitTarget(asn: Integer): Boolean;
{ Does this C initialiser store into a `__thread` ARRAY? The target's root
  identifier, under the element and field steps an initialiser path builds.
  Such a store is compiled a second time with TlsArrToImage set.
  feature-c-thread-local-arrays }
var n: Integer;
begin
  Result := False;
  if (not CProgramMode) or (BSS_TLS_IMAGE < 0) or (asn < 0) then Exit;
  if ASTKind[asn] <> AN_ASSIGN then Exit;
  n := ASTLeft[asn];
  while (n >= 0) and ((ASTKind[n] = AN_INDEX) or (ASTKind[n] = AN_FIELD)) do
    n := ASTLeft[n];
  if (n < 0) or (ASTKind[n] <> AN_IDENT) then Exit;
  n := ASTIVal[n];
  Result := CTlsReachedByAddress(n);
end;

procedure CompilePendingGlobalInits;
{ Emit the recorded constant global-var initializers as assignments, at the
  current code position (just before `main begin`). }
var i, valNode, idxLit, target, assignNode, lenVal, innerAddr: Integer;
    initTk, pk, i2: Integer;
begin
  { Each entry once; a C `__thread` ARRAY's entries twice -- the second time
    with TlsArrToImage set, so the same store lands in the init image that
    every new thread's block is copied from (the scalar arm at the bottom
    copies one value instead; an array's element target has too many shapes
    to copy that way). feature-c-thread-local-arrays }
  for i2 := 0 to 2 * PendingInitCount - 1 do
  begin
    i := i2 div 2;
    TlsArrToImage := Odd(i2);
    if TlsArrToImage and not ((BSS_TLS_IMAGE >= 0)
         and CTlsReachedByAddress(PendingInitSym[i])) then
      Continue;
    { The recorded Tk is the DECLARED storage kind; every target built below is
      an EXPRESSION, so it must carry the value kind the resolver would have
      given the same `a[0] := 'aa'` written by hand — StrValTk, which folds
      tyFixedString/tyShortString onto tyString. Without it a frozen-string
      element kept its storage spelling, IR_STORE_MEM's frozen arm (which tests
      `tk = tyString`) did not fire, and the store fell through to the generic
      8-byte path that wrote the source HANDLE into the slot: a const array of
      string[N] read back as pointer garbage, with no diagnostic.
      bug-a-a-typed-const-array-of-string-n-is-never-initialised }
    initTk := StrValTk(IntToTypeKind(PendingInitTk[i]));
    target := InitTarget(PendingInitSym[i], PendingInitElem[i], PendingInitFOff[i],
                         PendingInitFLen[i], PendingInitPStart[i], PendingInitPCount[i], initTk);

    if PendingInitElem[i] = PI_ELEM_ADDRG then
    begin
      { Address-of-global pointer init: `T *p = &g;` or `T *p = &arr[N];`.
        Emit `p := @g` (AN_ADDR of target sym) or `p := @g + byte_offset`
        (ValAux carries the byte offset; 0 = plain &g). }
      valNode := AllocNode(AN_IDENT);
      ASTIVal[valNode] := PendingInitVal[i];
      ASTTk[valNode] := Ord(Syms[PendingInitVal[i]].TypeKind);
      innerAddr := AllocNode(AN_ADDR);
      ASTLeft[innerAddr] := valNode;
      ASTTk[innerAddr] := Ord(tyPointer);
      valNode := innerAddr;
      if PendingInitValAux[i] <> 0 then
      begin
        { &arr[offset]: add constant byte offset to array base pointer }
        idxLit := AllocNode(AN_INT_LIT);
        ASTIVal[idxLit] := PendingInitValAux[i];
        ASTTk[idxLit] := Ord(tyInt64);
        innerAddr := AllocNode(AN_BINOP);
        ASTIVal[innerAddr] := Ord(tkPlus);
        ASTLeft[innerAddr] := valNode;
        ASTRight[innerAddr] := idxLit;
        ASTTk[innerAddr] := Ord(tyPointer);
        { the offset is already BYTES, so say so: in C `&g + 1` steps sizeof g,
          and this add counted on the old one-byte step of every `&` -- once
          `&g` pointed at the whole array, `int *q = &g[1][0];` at file scope
          on `int g[2][3]` landed 12 * 24 bytes in. ASTSLen on a C pointer add
          is the pre-scaled marker (CNodeIsDecayedRow); inert in Pascal.
          bug-c-the-address-of-an-array-has-no-pointer-to-array-type }
        ASTSLen[innerAddr] := 1;
        valNode := innerAddr;
      end;
      { the target is the pointer sym itself (InitTarget adds no index for
        PI_ELEM_ADDRG), the value is the address }
    end
    else if PendingInitFOff[i] = -4 then
    begin
      { C pointer-array element initialized to the address of a named global
        (a `char[]` array name decaying to `char*`, or `&g`). Value index in
        PendingInitVal is the target sym; emit `arr[ei] := @g`. The array
        element target was already built above (Elem >= 0 => AN_INDEX). }
      valNode := AllocNode(AN_IDENT);
      ASTIVal[valNode] := PendingInitVal[i];
      ASTTk[valNode] := Ord(Syms[PendingInitVal[i]].TypeKind);
      innerAddr := AllocNode(AN_ADDR);
      ASTLeft[innerAddr] := valNode;
      ASTTk[innerAddr] := Ord(tyPointer);
      valNode := innerAddr;
    end
    else if (PendingInitFOff[i] = -3) or (PendingInitKind[i] = 1) then
    begin
      { C pointer-array string initializer, e.g. char-star array from strings.
        PendingInitVal/FLen carry the raw token-string span; assignment lowering
        applies the C string-literal-to-char-pointer +8 adjustment. }
      valNode := AllocNode(AN_STR_LIT);
      ASTSOffset[valNode] := PendingInitVal[i];
      if PendingInitFOff[i] = -3 then lenVal := PendingInitFLen[i]
      else lenVal := PendingInitValAux[i];
      ASTSLen[valNode] := lenVal;
      ASTTk[valNode] := Ord(tyString);
      if PendingInitKind[i] = 1 then CharInitLit(valNode, initTk);
    end
    else if PendingInitKind[i] = 2 then
    begin
      valNode := AllocNode(AN_PROCADDR);
      ASTIVal[valNode] := PendingInitVal[i];
      ASTTk[valNode] := Ord(tyPointer);
      { a C static initializer holding a POISONED routine's address
        (`void (*gp)(void) = f;`): a call through it would run the body
        without its dropped inline asm }
      if (PendingInitVal[i] >= 0) and (PendingInitVal[i] < Length(ProcAsmPoison)) and
         (ProcAsmPoison[PendingInitVal[i]] <> '') then
        Error('cannot take the address of ' + Procs[PendingInitVal[i]].Name +
              ' in a static initializer: ' + ProcAsmPoison[PendingInitVal[i]]);
    end
    else if PendingInitKind[i] = 8 then
    begin
      { CLASS-REFERENCE element (an array of metaclasses initialised with class names).
        Val is the class INDEX; AN_CLASSREF yields its RTTI blob address, resolved after
        EmitRTTI through the per-class data-ref sentinel. }
      valNode := AllocNode(AN_CLASSREF);
      ASTIVal[valNode] := PendingInitVal[i];
      ASTTk[valNode] := Ord(tyPointer);
    end
    else if PendingInitKind[i] = 4 then
    begin
      valNode := AllocNode(AN_IDENT);
      ASTIVal[valNode] := PendingInitVal[i];
      ASTTk[valNode] := Ord(Syms[PendingInitVal[i]].TypeKind);
      innerAddr := AllocNode(AN_ADDR);
      ASTLeft[innerAddr] := valNode;
      ASTTk[innerAddr] := Ord(tyPointer);
      valNode := innerAddr;
    end
    else if PendingInitKind[i] = 3 then
    begin
      valNode := AllocNode(AN_FLOAT_LIT);
      ASTIVal[valNode] := PendingInitVal[i];
      ASTTk[valNode] := initTk;
    end
    else if PendingInitKind[i] = 5 then
    begin
      { metaclass const init: class VMT address }
      valNode := AllocNode(AN_CLASSREF);
      ASTIVal[valNode] := PendingInitVal[i];
      ASTTk[valNode] := Ord(tyPointer);
    end
    else if PendingInitKind[i] = 10 then
    begin
      { The value is an AST the DECLARATION already parsed -- see kind 10 in
        defs.inc. Nothing to rebuild: the node is handed straight to the
        AN_ASSIGN below, and for a dynamic-array initialiser it is the same
        bracket/paren element list a statement `v := [...]` builds, so both
        spellings meet the one retag in ir.inc's AN_ASSIGN rather than growing
        a second lowering here. }
      valNode := PendingInitVal[i];
    end
    else if PendingInitKind[i] = 9 then
    begin
      { SET element of a const array: Val is the Data[] offset of the 32-byte mask
        BakeSetConst folded at declaration time, exactly as a named set constant's
        use resolves. Same encoding as the local path's kind 9, deliberately --
        the two emitters must not drift. }
      valNode := AllocNode(AN_SET_CONST_REF);
      ASTIVal[valNode] := PendingInitVal[i];
      ASTTk[valNode] := Ord(tySet);
    end
    else
    begin
      valNode := AllocNode(AN_INT_LIT);
      ASTIVal[valNode] := PendingInitVal[i];
      ASTTk[valNode] := initTk;
      { A RECORD-typed slot reaching the scalar-literal path means the source
        wrote a scalar where a record lives, and `nil` is the only one the
        record-constant parser accepts there: a method-pointer field (the
        16-byte {Code,Data} record) or an interface field. Tagged tyRecord the
        literal 0 is an ADDRESS to copy 16 bytes from, so `const R: TRec = (n:
        4; ev: nil)` segfaulted in startup code before main ran -- and the
        record's OTHER fields never got initialised either, so the failure did
        not look like it was about `ev`. Tagged tyPointer it is the same node a
        written `ev := nil` builds, and AN_ASSIGN's tyRecord arm zeroes the
        field's full width. bug-a-nil-is-not-accepted-as-a-method-pointer-argument }
      if (initTk = Ord(tyRecord)) and (PendingInitVal[i] = 0) then
        ASTTk[valNode] := Ord(tyPointer);
    end;

    assignNode := AllocNode(AN_ASSIGN);
    ASTLeft[assignNode] := target;
    ASTRight[assignNode] := valNode;

    { A C global placed in .data takes its value as bytes, not as code (no
      thread-local is ever placed, so the TLS copy below has nothing to do). }
    if CTryBakeGlobalInit(assignNode) then
    begin
      ASTNodeCount := ASTArenaFloor;
      Continue;
    end;
    CompileAST(assignNode);
    ASTNodeCount := ASTArenaFloor;

    { A THREAD-LOCAL's initialiser reached only the MAIN thread's block above.
      Copy the value just stored into the init image as well:
      `(slot 13)^[offset] := sym`. Every new block starts as a copy of the
      image (TLS_SLOT_INIT_IMAGE), so this is what hands the value to other
      threads. Built from nodes the lowering already handles: AN_TLSBASE plus
      an offset, AN_DEREF, and a byte-offset pointer AN_BINOP. The value side
      is the symbol itself, which ThreadVarRewriteRange turns into a read of
      the main block, so it is the value that was just stored, whatever its
      initialiser kind.
      bug-c-an-initialised-thread-local-reads-zero-in-every-thread-but-main }
    if (BSS_TLS_IMAGE >= 0) and (SymTlsOffset[PendingInitSym[i]] >= 0)
       and not CTlsReachedByAddress(PendingInitSym[i]) then
    begin
      innerAddr := AllocNode(AN_TLSBASE);
      ASTTk[innerAddr] := Ord(tyPointer);
      ASTIVal[innerAddr] := 8 * TLS_SLOT_INIT_IMAGE;
      valNode := AllocNode(AN_DEREF);
      ASTLeft[valNode] := innerAddr;
      ASTTk[valNode] := Ord(tyPointer);
      ASTNilChk[valNode] := 0;
      idxLit := AllocNode(AN_INT_LIT);
      ASTIVal[idxLit] := SymTlsOffset[PendingInitSym[i]] - TLS_USER_FIRST_OFF;
      ASTTk[idxLit] := Ord(tyInt64);
      innerAddr := AllocNode(AN_BINOP);
      ASTIVal[innerAddr] := Ord(tkPlus);
      ASTLeft[innerAddr] := valNode;
      ASTRight[innerAddr] := idxLit;
      ASTTk[innerAddr] := Ord(tyPointer);
      target := AllocNode(AN_DEREF);
      ASTLeft[target] := innerAddr;
      ASTTk[target] := Ord(Syms[PendingInitSym[i]].TypeKind);
      ASTNilChk[target] := 0;
      valNode := AllocNode(AN_IDENT);
      ASTIVal[valNode] := PendingInitSym[i];
      ASTTk[valNode] := Ord(Syms[PendingInitSym[i]].TypeKind);
      assignNode := AllocNode(AN_ASSIGN);
      ASTLeft[assignNode] := target;
      ASTRight[assignNode] := valNode;
      CompileAST(assignNode);
      ASTNodeCount := ASTArenaFloor;
    end;
  end;
  TlsArrToImage := False;
end;

procedure ApplyPublicAliases;
{ The calls and addresses of a routine that BindPublicAlias tied to another
  become that other's, before anything asks what is reached. }
var b, i, p, q: Integer;
begin
  for b := 0 to PubBindCount - 1 do
  begin
    p := -1;
    q := -1;
    for i := 0 to ProcCount - 1 do
      if (Procs[i].BodyAddr < 0) and (ProcUnitIdx[i] = PubBindUnit[b]) and CaseEqual(Procs[i].Name, PubBindName[b]) then p := i
      else if (Procs[i].BodyAddr >= 0) and CaseEqual(Procs[i].Name, PubBindTarget[b]) then q := i;
    if (p < 0) or (q < 0) then continue;
    for i := 0 to CallFixCount - 1 do
      if CallFix[i].ProcIdx = p then CallFix[i].ProcIdx := q;
    for i := 0 to ProcAddrFixCount - 1 do
      if ProcAddrFix[i].ProcIdx = p then ProcAddrFix[i].ProcIdx := q;
  end;
end;

procedure RegisterBuiltinTGuid;
{ System.TGuid — pxx has no System unit, so mint the record unconditionally
  (cheap: one UCls row) so interface GUID constants and any explicit TGuid
  use resolve. Layout = FPC's: D1:LongWord, D2/D3:Word, D4:array[0..7] of Byte
  (16 bytes). feature-embed-pascal-script's IUnknown_Guid shape. }
var ci: Integer;
begin
  if FindUClass('TGuid') >= 0 then Exit;
  ci := AddUClass(TokCharsAppend('TGuid'), 5);
  LastTypeProcSig := -1;   { AddUField records it; no type was parsed yet, so it is still 0 }
  UClsIsRecord[ci] := True;
  AddUField(ci, TokCharsAppend('D1'), 2, 0, Ord(tyUInt32), REC_NONE);
  AddUField(ci, TokCharsAppend('D2'), 2, 4, Ord(tyUInt16), REC_NONE);
  AddUField(ci, TokCharsAppend('D3'), 2, 6, Ord(tyUInt16), REC_NONE);
  AddUField(ci, TokCharsAppend('D4'), 2, 8, Ord(tyUInt8), REC_NONE);
  UFldIsArray[UFldCount-1] := True;
  UFldArrLen[UFldCount-1] := 8;
  { the second variant of FPC's record: the names of RFC 4122
    bug-p-tguid-has-no-time-fields }
  AddUField(ci, TokCharsAppend('time_low'), 8, 0, Ord(tyUInt32), REC_NONE);
  AddUField(ci, TokCharsAppend('time_mid'), 8, 4, Ord(tyUInt16), REC_NONE);
  AddUField(ci, TokCharsAppend('time_hi_and_version'), 19, 6, Ord(tyUInt16), REC_NONE);
  AddUField(ci, TokCharsAppend('clock_seq_hi_and_reserved'), 25, 8, Ord(tyUInt8), REC_NONE);
  AddUField(ci, TokCharsAppend('clock_seq_low'), 13, 9, Ord(tyUInt8), REC_NONE);
  AddUField(ci, TokCharsAppend('node'), 4, 10, Ord(tyUInt8), REC_NONE);
  UFldIsArray[UFldCount-1] := True;
  UFldArrLen[UFldCount-1] := 6;
  UClsSize_[ci] := 16;
  UClsAlign[ci] := 4;
end;

procedure RegisterBuiltinTMethod;
{ System.TMethod — the two words a `procedure of object` value already IS, named.
  FPC/Delphi declare it in `system`, so real code uses it with no `uses` at all:
  to compare two event handlers, to detach one, or to build a method pointer
  from a raw address. pxx has no System unit, so mint the row here beside TGuid
  and TObject.

  SIZE IS A RELATION, NOT A CONSTANT: two pointers, so 16 on x86-64/aarch64 and
  8 on i386/arm32/riscv32/xtensa. Writing 16 is the exact defect
  bug-a-method-pointer-record-is-hard-sized-16-bytes-on-32-bit-targets records,
  and it is invisible on the host every gate runs on. The Data offset is
  TARGET_PTR_SIZE, which is what ir.inc's method-pointer stores already write.

  Idempotent like its two neighbours, and a program (or sysutils/typinfo, which
  both declare their own identical TMethod) redeclaring it is tolerated the same
  way a redeclared TGuid is: FindUClass returns the first row and the layouts
  agree. feature-p-tmethod-record-for-method-pointers }
var ci: Integer;
begin
  if FindUClass('TMethod') >= 0 then Exit;
  ci := AddUClass(TokCharsAppend('TMethod'), 7);
  LastTypeProcSig := -1;   { AddUField records it; no type was parsed yet, so it is still 0 }
  UClsIsRecord[ci] := True;
  AddUField(ci, TokCharsAppend('Code'), 4, 0, Ord(tyPointer), REC_NONE);
  AddUField(ci, TokCharsAppend('Data'), 4, TARGET_PTR_SIZE, Ord(tyPointer), REC_NONE);
  UClsSize_[ci] := 2 * TARGET_PTR_SIZE;
  UClsAlign[ci] := TARGET_PTR_SIZE;
end;

procedure RegisterBuiltinTObject;
{ System.TObject as a minimal instantiable class (var o: TObject;
  o := TObject.Create). Zero fields, no user methods — the VMT-pointer slot
  at offset 0 (size = one pointer). Auto-Create (fieldless-class path) and the
  builtin obj.Free desugar serve construction/destruction; RTTI-backed methods
  (ClassName/GetHashCode/...) are a separate ticket. Kept an IMPLICIT parent
  for every other class (the `class(TObject)` guard checks by name), so this
  adds a usable row without relocating any VMT. feature-pascal-builtin-tobject-class. }
var ci, i, vmtN, vmtStart: Integer;
begin
  if FindUClass('TObject') >= 0 then Exit;
  ci := AddUClass(TokCharsAppend('TObject'), 7);
  UClsIsRecord[ci] := False;
  UClsSize_[ci] := TARGET_PTR_SIZE;   { VMT pointer slot at offset 0 }
  UClsAlign[ci] := TARGET_PTR_SIZE;
  { A real (empty) VMT + RTTI-backlink word + LAYOUT-backlink word, the same
    shape every DECLARED class gets. Without it UClsVMTOffset stayed -1 and the
    ctor's VMT stamp wrote a garbage data reference into [instance+0] — so
    anything reading an instance's class identity (`o is T`'s runtime blob walk,
    ClassName) walked wild memory for a plain TObject.Create instance. One
    padding slot, never dispatched (the root has no virtuals until an override
    materialises one). }
  { 8-ALIGNED: the backlink words and every VMT slot are pointers, and the
    ESP32-S3 (and every strict-alignment target) faults on an unaligned
    pointer load. TObject's VMT sat at Data offset 42 on every target.
    bug-a-vmt-placed-at-an-unaligned-data-offset }
  while (DataLen and 7) <> 0 do begin DataEnsure(1); Data[DataLen] := 0; Inc(DataLen); end;
  vmtStart := DataLen;
  for i := 0 to 15 do
  begin
    DataEnsure(1);
    Data[DataLen] := 0;
    Inc(DataLen);
  end;
  UClsVMTOffset[ci] := DataLen;
  { The root virtuals' reserved slots, same count every DECLARED class gets, so
    TObject's own table is the base of the layout rather than an exception to
    it. Still at least one word when nothing is reserved (--compact-classes),
    which is the padding slot this always had.
    feature-a-tobject-root-method-vmt-slots. }
  UClsVirtCount[ci] := RootVMTSlotCount;
  vmtN := RootVMTSlotCount;
  if vmtN < 1 then vmtN := 1;
  for i := 0 to vmtN * 8 - 1 do
  begin
    DataEnsure(1);
    Data[DataLen] := 0;
    Inc(DataLen);
  end;
  RttiRoMark(vmtStart, DataLen);
  Inc(DataMapVmt, DataLen - vmtStart);   { a.datamap -- outside the guard; see rtti_emit.inc }
end;

{ Give TObject's row its four root METHODS, so a receiver statically typed
  TObject resolves `o.Equals(x)` / `o.GetHashCode` / `o.ToString` through the
  ordinary member lookup and dispatches VIRTUALLY through the fixed slot — which
  is the entire point of reserving the slots.

  LAZY, and it has to be: the bodies are ordinary Pascal in the builtin unit, so
  the procs do not exist until that unit is loaded, which happens after the
  token pre-scan. Called once from ParseProgram right after the ambient units
  are in. When the builtin unit is NOT linked the rows are simply not added, and
  `o.Equals(x)` is the ordinary "no such member" compile error — a refusal, not
  a nil dispatch. `Destroy` is deliberately not among them: `Free` calls Destroy
  only for a class that declares one, and a direct `TObject.Destroy` has never
  been a member here. }
procedure AddTObjectRootMethod(ci, slot: Integer; const nm, helper: AnsiString);
var pi, mi: Integer;
begin
  pi := FindProc(helper);
  if pi < 0 then Exit;   { builtin not linked — see the note above }
  AddUMeth(ci, TokCharsAppend(nm), Length(nm), pi);
  mi := UMthCount - 1;
  UMthVirSlot[mi] := slot;
  { TObject's own VMT was emitted long before these rows existed (it is minted
    in RegisterBuiltinTObject, at startup), so nothing else will ever fill its
    slots — the decl-time fill loop only runs for a class the PARSER declares. }
  if UClsVMTOffset[ci] >= 0 then
  begin
    AddMethodFix(UClsVMTOffset[ci] + slot * 8, pi, MFK_VMT);
  end;
end;

{ …minus Destroy. The per-unit pre-scan in pasparser_proc.inc calls this one:
  its trigger is a dot-preceded Equals/GetHashCode/ToString, Destroy has nothing
  to do with that, and minting a Destroy ROW mid-parse of a unit — before that
  unit's own classes are declared, where the program-level caller runs at the
  END of pass 1 with every class already in — is measured to corrupt the
  program. With `lib/rtl/json.pas` triggering the scan,
  test_nilpy_json_reparse_heap SEGFAULTED and test_nilpy_json_module dropped an
  output line; disabling ONLY the Destroy registration made both pass with the
  trigger still firing, which is what identifies this half rather than the
  `builtin` pull (that half was eliminated the same way, separately).

  WHY an early Destroy row corrupts is still not understood, and that is the
  open half of bug-a-minting-tobject-root-methods-from-a-unit-corrupts-the-heap.
  This split removes the only way to reach it — the program path mints Destroy
  after all classes are parsed — rather than explaining it. }
procedure EnsureTObjectRootMethodsEx(withDestroy: Boolean);
var ci, n: Integer;
begin
  n := RootVMTSlotCount;
  if n <= 0 then Exit;
  ci := FindUClass('TObject');
  if ci < 0 then Exit;
  { Destroy is registered SEPARATELY from the other three: its body lives in
    builtinHEAP (pulled by tkClass, i.e. by every class program) while theirs
    live in `builtin` (pulled only by an explicit .Equals/.ToString), so a
    program can legitimately have one and not the other. Sharing the Equals
    idempotency guard below would have made Destroy's row depend on whether the
    program happened to mention ToString.
    bug-p-free-through-base-reference-skips-destroy }
  if withDestroy and (ROOT_VMT_DESTROY < n) and (FindUMeth(ci, 'Destroy') < 0) then
    AddTObjectRootMethod(ci, ROOT_VMT_DESTROY, 'Destroy', '__pxxTObjectDestroy');
  if FindUMeth(ci, 'Equals') >= 0 then Exit;   { idempotent }
  if ROOT_VMT_EQUALS < n then
    AddTObjectRootMethod(ci, ROOT_VMT_EQUALS, 'Equals', '__pxxTObjectEquals');
  if ROOT_VMT_GETHASHCODE < n then
    AddTObjectRootMethod(ci, ROOT_VMT_GETHASHCODE, 'GetHashCode', '__pxxTObjectGetHashCode');
  if ROOT_VMT_TOSTRING < n then
    AddTObjectRootMethod(ci, ROOT_VMT_TOSTRING, 'ToString', '__pxxTObjectToString');
end;

procedure EnsureTObjectRootMethods;
begin
  EnsureTObjectRootMethodsEx(True);
end;

{ Fill every class's UNRESOLVED reserved root slots with the default bodies.
  Deferred to the end of compilation on purpose: a class's VMT is emitted when
  the class is declared, and at that moment the builtin unit may not have been
  parsed, so the default procs do not exist yet. MethodFixups are applied at
  link time, so recording them late is fine — the DataPos is already reserved.

  A slot the class (or an ancestor) DOES resolve is left alone: ResolveVMTSlotProc
  already wired it. }
procedure FillRootVMTSlotDefault(ci, slot: Integer; const helper: AnsiString);
var hp: Integer;
begin
  if UClsVMTOffset[ci] < 0 then Exit;
  if ResolveVMTSlotProc(ci, slot) >= 0 then Exit;
  hp := FindProc(helper);
  if hp < 0 then Exit;
  AddMethodFix(UClsVMTOffset[ci] + slot * 8, VmtSlotTarget(ci, slot, hp), MFK_VMT);
end;

procedure FillRootVMTSlotDefaults;
var ci, n: Integer;
begin
  n := RootVMTSlotCount;
  if n <= 0 then Exit;
  for ci := 0 to UClsCount - 1 do
  begin
    if UClsIsRecord[ci] or UClsIsInterface[ci] then Continue;
    if UClsVirtCount[ci] < n then Continue;
    if ROOT_VMT_EQUALS < n then
      FillRootVMTSlotDefault(ci, ROOT_VMT_EQUALS, '__pxxTObjectEquals');
    if ROOT_VMT_GETHASHCODE < n then
      FillRootVMTSlotDefault(ci, ROOT_VMT_GETHASHCODE, '__pxxTObjectGetHashCode');
    if ROOT_VMT_TOSTRING < n then
      FillRootVMTSlotDefault(ci, ROOT_VMT_TOSTRING, '__pxxTObjectToString');
    { ROOT_VMT_DESTROY used to be left nil deliberately, on the reasoning that
      Free dispatched Destroy only for a class that DECLARED one, so slot 0 was
      unreachable. That reasoning was the bug: deciding from the receiver's
      STATIC class meant `b.Free` through a `TBase` reference ran no destructor
      at all when TBase declared none — the descendant's Destroy, and every
      managed field it released, silently skipped. Filling the slot with the
      empty default makes Free an ordinary virtual dispatch, which lands on the
      override. bug-p-free-through-base-reference-skips-destroy }
    if ROOT_VMT_DESTROY < n then
      FillRootVMTSlotDefault(ci, ROOT_VMT_DESTROY, '__pxxTObjectDestroy');
  end;
end;

{ The Pascal .so's DT_INIT and DT_FINI bodies, and the RET that turns the
  program body into something a loader may call.

  A shared library has no ELF entry point by design -- the loader is told about
  initialisers through the dynamic section instead. It was not being told, so
  the global initialisers, the unit initialization sections and the program body
  were all compiled into the image with nothing able to reach them, and every
  piece of pre-main state stayed unset. Measured: a .so whose body does
  `Flag := 4242` exported a GetFlag that returned 0.

  WHY A THUNK AND NOT `DT_INIT = code offset 0`. Offset 0 already holds the
  program entry stub and jumping there does run the body -- but the loader CALLS
  DT_INIT under the ordinary C ABI, and the program body was compiled on the
  standing assumption that it never returns. The register discipline that needs
  is in EmitSharedThunkPrologue/Epilogue (symtab.inc), shared with the C
  frontend, which has the same obligation and a different body.

  FINALISATION IS THE SAME GAP AND THE SAME FIX: there was no DT_FINI either, so
  a library's finalization sections never ran. The fini thunk is the
  finalization runner and a ret; PXXExitProcess is deliberately NOT used here,
  since a library that terminates the host process at unload is worse than one
  that leaks.
  bug-a-c-a-shared-library-never-runs-its-initialisation }
procedure EmitInitFiniThunks;
var callSite, spSlot, bPos: Integer;
begin
  { AARCH64 HAS NO RETURN ADDRESS ON THE STACK. The x86 thunk calls offset 0
    and the body's fall-through `ret` pops the address that call pushed. On
    aarch64 the return address is x30, which every `bl` in the body
    overwrites. So the thunk stores its sp (its saved frame: x29/x30 and the
    callee-saved registers, EmitSharedThunkPrologue) in a BSS slot and
    branches to offset 0; where the body falls off, sp comes back from the slot
    and the thunk epilogue runs, returning to the loader through the x30 it
    saved. The branch is recorded (link 0: a `b`) so --dce re-aims it.
    bug-a-an-aarch64-emit-obj-object-never-runs-its-initialisation }
  if TargetArch = TARGET_AARCH64 then
  begin
    spSlot := BSSSize; Inc(BSSSize, 8);
    EmitI32($18000050);          { ldr w16, [pc+8] }
    EmitI32($14000002);          { b   [pc+8] }
    EmitGlobRef(spSlot);
    EmitI32($F9400210);          { ldr x16, [x16] }
    EmitI32($9100021F);          { mov sp, x16 }
    EmitSharedThunkEpilogue;

    InitThunkOff := CodeLen;
    EmitSharedThunkPrologue;
    EmitI32($18000050);          { ldr w16, [pc+8] }
    EmitI32($14000002);          { b   [pc+8] }
    EmitGlobRef(spSlot);
    EmitI32($910003F1);          { mov x17, sp }
    EmitI32($F9000211);          { str x17, [x16] }
    bPos := CodeLen;
    RecordCodeRefAtLink(bPos, 0, 0);
    EmitI32($14000000 or (((0 - bPos) div 4) and $3FFFFFF));   { b <code offset 0> }

    FiniThunkOff := CodeLen;
    EmitSharedThunkPrologue;
    if (FiniProcCount > 0) or (FiniRunnerProc >= 0) then
      EmitCallProc(GetFiniRunnerProc);
    EmitSharedThunkEpilogue;
    Exit;
  end;

  { The program body falls into here. Return to the loader instead of exiting. }
  EmitAsmX64(['ret']);

  InitThunkOff := CodeLen;
  EmitSharedThunkPrologue;
  EmitB($E8);                                     { call <code offset 0> }
  { RECORD IT. This displacement is hand-computed against a fixed target rather
    than routed through CallFix, because its callee is the program body at
    offset 0 and no Procs[] row names that. A rel32 nobody recorded is correct
    exactly until something ahead of it moves -- and under --emit-obj --dce
    something does: the pass compacts ~90KB out of the middle, this site slides
    down with it, the displacement does not, and the loader calls into whatever
    now sits at the old distance. Measured: SIGSEGV before main. }
  RecordCodeRef(0);
  callSite := CodeLen;
  EmitI32(0 - (callSite + 4));
  EmitSharedThunkEpilogue;

  FiniThunkOff := CodeLen;
  EmitSharedThunkPrologue;
  if (FiniProcCount > 0) or (FiniRunnerProc >= 0) then
    EmitCallProc(GetFiniRunnerProc);
  EmitSharedThunkEpilogue;
end;

{ ===== `library` / `exports` =====
  feature-p-a-pascal-library-unit-does-not-parse. `library` is `program` with a
  declared export surface; the object writer already exports exactly the
  C-convention routines (ObjProcIsExported = ProcCdecl and not ProcCStaticLink),
  so `exports` is a second, DECLARATIVE spelling of what `cdecl` on the
  definition says today — not a new capability. It earns its keep by being
  CHECKED: a name that is not a routine, or a routine the writer would silently
  leave out of the surface, is an error here rather than a missing symbol at
  someone else's link step. }

procedure ParseExportsClause;
{ `exports Name [, Name…];`, collected and resolved later — see the ExportName
  note in defs.inc for why this cannot validate as it reads. }
var nm: AnsiString; ln: Integer;
begin
  if not IsLibrary then
    Error('`exports` is only meaningful in a `library`: a program has no export ' +
          'surface, and pxx has no standalone-unit output for one to belong to');
  Next;
  while True do
  begin
    if CurTok.Kind = tkEOF then Error('expected a routine name after `exports`');
    nm := CurTok.SVal;
    ln := CurTok.Line;
    Next;
    { `exports Foo name 'bar';` and `exports Foo index 3;` are FPC spellings that
      RENAME or ordinal-number the exported symbol. Diagnosed, never ignored:
      quietly dropping the rename writes a library whose symbol is not the one
      the source asked for, which is the same class of silent-wrong artifact the
      cdecl check below exists to prevent. }
    if (CurTok.Kind = tkIdent) and CaseEqual(CurTok.SVal, 'name') then
      Error('`exports … name ''…''` (renaming an exported symbol) is not supported yet — ' +
            'the symbol is emitted under the routine''s own name, so rename the routine');
    if (CurTok.Kind = tkIdent) and CaseEqual(CurTok.SVal, 'index') then
      Error('`exports … index N` (export by ordinal) is not supported — ' +
            'ELF has no ordinal table; export by name');
    if ExportCount >= MAX_EXPORTS then Error('too many names in `exports` clauses');
    ExportName[ExportCount] := nm;
    ExportLine[ExportCount] := ln;
    Inc(ExportCount);
    if CurTok.Kind = tkComma then Next else Break;
  end;
  if not Eat(tkSemicolon) then Error('expected `;` after the exports clause');
end;

{ Is routine pi's calling convention the C one, so a C caller marshals what
  its body reads? `cdecl` answers it where the target HAS two conventions
  (x86-64, i386, aarch64, arm32 -- ProcCdecl). riscv32 has ONE: after the psABI
  stack-order fix its ordinary convention IS C at every width, which is why the
  parser deliberately never sets ProcCdecl there (pasparser_proc.inc) -- and
  why reading the flag alone refused a correctly declared `cdecl` export on
  riscv32, --emit-obj included, which is how a Pascal callback reaches IDF C
  code on esp32c3. xtensa is not claimed (see ValidateExports).
  decide-may-exports-name-a-routine-that-is-not-cdecl }
function ProcConventionIsC(pi: Integer): Boolean;
begin
  ProcConventionIsC := ProcCdecl[pi] or (TargetArch = TARGET_RISCV32);
end;

procedure ValidateExports;
{ Run after the BODY pass, which is later than it first looks like it needs to
  be. Pass 1 registers every signature, so an `exports` clause may sit above the
  routines it names — as FPC's do — but pass 1 does NOT set ProcCdecl: the
  pre-scan arm of ParseSubroutine exits before the calling-convention directives
  are applied, so `cdecl` is only recorded when the body is parsed. Validating
  after pass 1 therefore reported every exported routine as "not cdecl",
  including ones the object writer went on to export correctly — a check that
  contradicted the writer it was supposed to agree with. Measured. }
var i, pi: Integer;
begin
  { A --shared build off x86-64 is refused whatever it exports, and saying so
    comes first: wasm32 selects no C convention at all, so every export read
    "not `cdecl`" on a routine declared cdecl -- a wrong reason for a right
    refusal. }
  if ExportCount > 0 then RefuseSharedOffX86_64;
  for i := 0 to ExportCount - 1 do
  begin
    pi := FindProc(ExportName[i]);
    if pi < 0 then
      ErrorAt(ExportLine[i], 'exports `' + ExportName[i] +
              '`, which is not a routine declared in this library')
    else if ProcExternal[pi] then
      ErrorAt(ExportLine[i], 'exports `' + ExportName[i] +
              '`, which is declared `external` — it is imported, not defined here, ' +
              'so there is no body to export')
    { The fork the ticket names, answered at the REJECT arm — see
      decide-may-exports-name-a-routine-that-is-not-cdecl. FPC exports a
      non-cdecl routine under its own convention; for pxx that means a foreign
      caller marshals SysV into a callee reading the internal convention, with
      nothing to diagnose it. Rejecting is also the only arm that can be relaxed
      later without breaking a program that compiles today. }
    else if (not ProcConventionIsC(pi)) and (TargetArch = TARGET_XTENSA) then
      ErrorAt(ExportLine[i], 'exports `' + ExportName[i] +
              '`: pxx does not export routines for C callers on xtensa. Its ' +
              'convention agrees with C for word-sized arguments but is not ' +
              'verified for 64-bit argument alignment or record results, and ' +
              '`cdecl` selects nothing on this target')
    else if not ProcConventionIsC(pi) then
      ErrorAt(ExportLine[i], 'exports `' + ExportName[i] +
              '`, which is not `cdecl`: it would be callable and wrong from outside ' +
              'pxx, because the caller marshals the C convention and the body reads ' +
              'pxx''s internal one. Declare it `cdecl` to export it')
    else if ProcCStaticLink[pi] then
      ErrorAt(ExportLine[i], 'exports `' + ExportName[i] +
              '`, which is `static`: C gives it internal linkage, so the name means ' +
              'nothing outside this translation unit');
  end;
end;

procedure ParseProgram;
var jmpPatch, i, j, wdDepth: Integer; needsPromoInt: Boolean;
    needsWide: Boolean;   { program can reach the UTF-16 runtime — see the token scan }
    needsEntropy: Boolean; { program names a hardware-entropy intrinsic — builtinentropy }
    doneDecls, hasExceptions, needsBuiltin, needsSysGenerics,
    needsHeap, needsAnsiRuntime, needsDivStub, needHeapUnit, hasCoroutine, needsTextfile: Boolean;
    usesMath, needsMath: Boolean;
    needsFloatRec: Boolean;   { names TDoubleRec/TSingleRec/TFloatSpecial }
    needsSoftFloat, needsWasiFile: Boolean;
    needsEspAssert: Boolean;
    needsStrFmt: Boolean;
    rdSeen, enSeen: Boolean;
    needsThreads: Boolean;
    needsCritSect, needsSysNames: Boolean;
    usesTextfile: Boolean; tnm: AnsiString;
    savedUnitIdx, afterDeclTok: Integer;
    exitPi: Integer;   { PXXExitProcess — the main-body epilogue, see the end of this routine }
    dummyNames: array[0..7] of AnsiString;
    dummyTypes: array[0..7] of TTypeKind;
begin
  PendingInitCount := 0;
  PIPathCount := 0;
  ArrTypeCount := 0;
  PendPtrCount := 0;   { deferred `^T` pointee names; reset with the rest of the type tables }
  StrConstCount := 0;
  SetConstCount := 0;
  ClassConstCount := 0;
  ResetDeclScopeSentinels;
  NestedTypeCount      := 0;
  ParsingClassConstVis := 0;
  { Decl-order gating defaults: no body active (a high sentinel means "see all"
    outside a routine body — main body + pre-scan), strict by default. }
  CurBodyHdrTok    := $7FFFFFFF;
  DeclOrderStrict  := not LaxDeclOrder;   { strict by default; --lax-decl-order / {$DECLORDER OFF} opts out }
  { The `program Name;` header is OPTIONAL, matching FPC (and Turbo Pascal
    back to 1.0, where the heading was decorative) — a source that opens
    directly with uses/type/var/const/begin/... is a valid program
    (bug-pascal-headerless-program; 111 FPC-conformance tests hit this).
    A file that opens with `unit` is a unit compiled as a program: pxx is a
    whole-program compiler with no .ppu model, so say that plainly instead
    of "expected program". }
  if CurTok.Kind = tkUnit then
    Error('this file is a unit, not a program — compile a program that uses it (pxx has no standalone-unit output)');
  { `library Name;` parses exactly like `program Name;` — same declaration
    section, same `begin … end.` body (its initialisation), and the same entry
    at .text+0, which is NOT exported. What it adds is `exports`, and the flag
    is what makes `exports` outside a library an error rather than a no-op.
    feature-p-a-pascal-library-unit-does-not-parse }
  { `library` is CONTEXTUAL, not a keyword — matched on the identifier here and
    nowhere else. It was a keyword for one commit and that was wrong: `library`
    is also an FPC HINT DIRECTIVE (`type T<X> = class end library;`, beside
    deprecated/platform/experimental/unimplemented), so reserving it broke
    test_hint_directive_on_a_generic_type, which had compiled for months. Caught
    by a 2165-source sweep against the pin, not by the gate. `exports` is
    contextual for the same reason one level down — Delphi lets you name a
    variable that — and both now match the way `resourcestring` and `label`
    already do in this very loop. }
  IsLibrary   := (CurTok.Kind = tkIdent) and CaseEqual(CurTok.SVal, 'library');
  ExportCount := 0;
  if (CurTok.Kind = tkProgram) or IsLibrary then
  begin
    Next;
    if CurTok.Kind = tkEOF then Error('expected program name');
    { The name can be any identifier (even a keyword), and it can be DOTTED --
      `program testrunner.rtlgenerics;`, `library my.lib;` -- the same
      ident('.'ident)* a unit header and a `uses` entry take, so the three read
      one way. rtl-generics' test runner opens with one. }
    DbgProgName := ReadDottedUsesName;  { -g: names the main-body subprogram }
    if CurTok.Kind = tkLParen then
      begin Next; while CurTok.Kind <> tkRParen do Next; Next; end;
    Eat(tkSemicolon);
  end
  else
    DbgProgName := 'program';    { headerless: anonymous main subprogram for -g }

  { Reserve BSS[0..7] for initial rsp (argv access) }
  BSS_INITIAL_RSP := BSSSize; Inc(BSSSize, 8);
  BSS_HEAP_PTR    := BSSSize; Inc(BSSSize, 8);
  BSS_HEAP_END    := BSSSize; Inc(BSSSize, 8);
  BSS_FREE_LIST   := BSSSize; Inc(BSSSize, 8);
  BSS_HEAP_LOCK   := BSSSize; Inc(BSSSize, 8);
  { The readln line buffer, its cursor and the Eof pushback byte USED to be six
    driver-owned bss slots here — 4096 of them a buffer — reserved in every
    Pascal program on every target, including the five backends that never
    emitted a reference to any of them and ESP, whose PAL refuses fd 0 outright.
    They were the x86-64 asm reader's private state. That reader is gone and
    the state lives in builtinheap where it always did for everyone else
    (PXXLineBuf / PXXLinePos / PXXPeekByte), so there is one spelling and
    nothing to keep in step.
    refactor-a-x86-64-hand-rolls-the-readln-parser-that-five-backends-share }
  BSS_INTBUF      := BSSSize; Inc(BSSSize, INTBUF_SIZE);
  { BSS_IO_OWNER / BSS_IO_DEPTH are NOT allocated here any more: they belong to
    EmitIoLockStubsForTarget, alongside the stubs that are their only reader.
    Allocating them here meant every non-Pascal driver left both at 0 — i.e.
    aliased onto the same eight bytes — which is a second, independent way for
    --threadsafe to break (bug-a-threadsafe-segfaults-on-every-nilpy-program). }
  EnsureSignalBss;   { the BSS_SIG_* block — allocated here to keep this driver's
                       layout; idempotent, and every other frontend gets it from
                       EmitProgramRuntimeStubsForTarget instead }
  ExceptionUsed := False;
  CoroutineUsed := False;
  CloneStubAddr := 0;        { 0 = clone+trampoline stub not yet emitted (lazy) }
  hasExceptions := False;
  hasCoroutine := False;
  needsBuiltin := False;
  needsSysGenerics := False;
  needsTextfile := False;
  usesMath := False;
  needsMath := False;
  needsFloatRec := False;
  needsSoftFloat := False;
  needsWasiFile := False;
  needsEspAssert := False;
  needsStrFmt := False;
  rdSeen := False; enSeen := False;
  needsThreads := False;
  needsCritSect := False;
  { bug-p-critical-sections-need-a-unit: they are System's in fpc }
  if not NoDefaultRtl then
    for i := 0 to TokCount - 1 do
      if (Tokens[i].Kind = tkIdent) and (Tokens[i].SLen = 19) and
         (TokenCaseEqual(i, 'TRTLCriticalSection') or TokenCaseEqual(i, 'PRTLCriticalSection')) then
      begin needsCritSect := True; Break; end;
  needsSysNames := False;
  if not NoDefaultRtl then
    for i := 0 to TokCount - 1 do
      case PasSysNameTok(i, 0) of
        1: begin needsSysNames := True; if not TargetIsEspClass then needsBuiltin := True; end;
        2: if not TargetIsEspClass then begin needsTextfile := True; needsBuiltin := True; end;
      end;
  needsPromoInt := False;
  needsWide := False;
  needsEntropy := False;
  { Default standard surface: textfile (classic Text/Assign/Reset/WriteLn) is
    loaded by default on every non-ESP program, so `var f: Text` resolves
    uniformly in programs, units, methods, and nested scopes — no token-scan
    special case. Its numeric write dispatch formats through builtin's
    StrInt/StrFloat, so builtin is pulled in too. ESP backends (xtensa/riscv32)
    cannot compile either unit yet, so they stay opt-in via explicit `uses`. }
  { Source opt-out: a program defining PXX_NODEFAULTRTL (the compiler itself does)
    suppresses the default surface the same as the --no-default-rtl flag. The
    define travels with the source, so every self-build path — bootstrap,
    cross-bootstrap, stabilize, manual — opts out without per-site Makefile flags. }
  if PasDefineExists('PXX_NODEFAULTRTL') then NoDefaultRtl := True;
  RegisterBuiltinTGuid;
  RegisterBuiltinTMethod;
  RegisterBuiltinTObject;
  { Only pull the implicit textfile surface when the source actually references
    the file type. Scanning the already-lexed token stream up front for a bare
    `Text`/`TextFile`/`IOResult` identifier (any position — var/param/field/
    return/method, so more robust than the old `: Text` positional scan) skips
    the ~0.19s textfile+builtin load for the common file-less program (plain
    writeln to stdout uses builtins, not the textfile RTL). A length pre-check
    avoids building a string for every token. An explicit `uses textfile` still
    loads it regardless (handled in the token loop below). }
  if (not NoDefaultRtl) and (not TargetIsEspClass) then
  begin
    usesTextfile := False;
    for i := 0 to TokCount - 1 do
      if (Tokens[i].Kind = tkIdent) and
         ((Tokens[i].SLen >= 4) and (Tokens[i].SLen <= 8)) then
      begin
        tnm := GetTokenStr(i);
        if CaseEqual(tnm, 'text') or CaseEqual(tnm, 'textfile') or CaseEqual(tnm, 'ioresult') or
           { ReadStr reads through a Text opened on the string }
           CaseEqual(tnm, 'readstr') or
           CaseEqual(tnm, 'getdir') or CaseEqual(tnm, 'chdir') or
           CaseEqual(tnm, 'mkdir') or CaseEqual(tnm, 'rmdir') or
           { `file of T` / untyped `file`: FileRec and its whole surface live in
             the same unit as Text, so the same scan pulls them. A VARIABLE
             named `file` pulls it needlessly — a size cost on a program that
             cannot have meant anything else by the word, and the same trade
             the `pi` row below already takes. }
           CaseEqual(tnm, 'file') or
           { Flush(f)/Flush(output): FPC System surface, lives in textfile
             (which also declares the standard Input/Output files). }
           CaseEqual(tnm, 'flush') or
           { the standard files by name: `WriteLn(Output, x)` / `ReadLn(Input, x)`
             are standard Pascal and were refused as an undefined variable
             unless something else pulled the unit. StdErr is NOT here: bare
             it is the builtin fd-2 constant, and pulling the unit for it would
             route every StdErr write through the Text RTL for no reason. }
           CaseEqual(tnm, 'output') or CaseEqual(tnm, 'input') then
        begin usesTextfile := True; Break; end;
      end;
    if usesTextfile then
    begin
      needsBuiltin := True;
      needsTextfile := True;
    end;
  end;
  { FPC declares the elementary math functions in the System unit, so
    `writeln(sqrt(16.0))` compiles with no `uses` at all. We keep them in the
    `math` unit — 618 lines of correctly-rounded numerics (Sqrt alone carries a
    Dekker two-product correction step) that has no business being duplicated
    into builtin. So instead of redeclaring them, pull `math` in on demand the
    same way `textfile` is pulled for Text/IOResult/Flush: scan the token stream
    for a bare use of one of the System-surface names and add the unit.
    A user routine of the same name still shadows at the call site, exactly as
    with the textfile names. }
  if (not NoDefaultRtl) and (not TargetIsEspClass) then
  begin
    { Require a following '(' — these are all functions, and `ln` in
      particular is a plausible variable name (a line number). Without the
      check, `var ln: Integer` would silently pull 35KB of math into a program
      that never calls it. }
    for i := 0 to TokCount - 1 do
      if (Tokens[i].Kind = tkIdent) and
         (Tokens[i].SLen >= 2) and (Tokens[i].SLen <= 6) then
      begin
        tnm := GetTokenStr(i);
        if (CaseEqual(tnm, 'sqrt') or CaseEqual(tnm, 'exp') or
            CaseEqual(tnm, 'ln') or CaseEqual(tnm, 'sin') or
            CaseEqual(tnm, 'cos') or CaseEqual(tnm, 'arctan')) and
           (i + 1 < TokCount) and (Tokens[i + 1].Kind = tkLParen) then
        begin usesMath := True; Break; end;
        { Pi is the exception to the '(' rule: FPC's System declares it too, and
          it is PARAMLESS, so it is written bare. Nothing distinguishes it from
          a variable named `pi` at this stage, so a program with one pays ~35KB
          of unreferenced math. That is a size cost, not a correctness one — the
          variable still shadows the unit's function
          (bug-p-program-function-does-not-shadow-used-unit). }
        if CaseEqual(tnm, 'pi') then
        begin usesMath := True; Break; end;
      end;
    if usesMath then needsMath := True;
  end;
  { FPC's System float views (TDoubleRec & co., mathh.inc) live in floatrec:
    pulled when the program NAMES one, the same way `math` is pulled for sqrt.
    Not size-gated by target: it is a few small methods, and only a program
    that names the type pays for it. feature-b-rtl-has-no-tdoublerec }
  if not NoDefaultRtl then
    for i := 0 to TokCount - 1 do
      if (Tokens[i].Kind = tkIdent) and
         (Tokens[i].SLen >= 10) and (Tokens[i].SLen <= 13) then
      begin
        tnm := GetTokenStr(i);
        if CaseEqual(tnm, 'TDoubleRec') or CaseEqual(tnm, 'TSingleRec') or
           CaseEqual(tnm, 'TFloatSpecial') then
        begin needsFloatRec := True; Break; end;
      end;
  { The UTF-16 runtime is its own unit for the reason `math` is: builtinheap has
    no dead-code elimination, so four unreachable transcoders were 13 KB of
    every bare ESP image. Pull builtinwide only when the program can actually
    reach it (feature-unicodestring-model step 7a).

    TWO TRIGGERS, and the second is the one that would be missed. A program that
    NAMES the type is the obvious half. The other is a DIRECT call to one of the
    four by name -- test/test_widestring_transcode.pas does exactly that,
    because it was written before the type existed, and a predicate that catches
    only the type name passes every test that USES widestring and breaks the one
    test that tests the runtime.

    No '(' requirement, unlike math's: these names are not plausible variables
    the way `ln` is, so the false-positive that rule exists to prevent cannot
    arise. A false POSITIVE here costs 4 KB in a program that mentioned the
    word; a false negative is a link failure. }
  { THE SCAN SEES THE PROGRAM'S TOKENS AND NOTHING ELSE. Used units are parsed
    later, so a unit that names `widestring` while the program does not sets off
    no trigger -- and under PXX_WIDE_PAYLOAD that is a hard compiler error, not
    the link failure the note below anticipates:

      {$define PXX_WIDE_PAYLOAD}
      program p; uses SysUtils; begin WriteLn(1); end.
      => compiler error: UTF-16 width conversion needs builtinwide

    lib/rtl/sysutils.pas has widestring functions; adding `var w: WideString` to
    the PROGRAM makes the identical build succeed, which is what identified the
    scope as the cause. IRStrWidthConv's comment calls this unreachable through
    a normal compile -- true before the define existed, false now, and corrected
    there.

    Without the define it genuinely cannot happen: widestring IS ansistring, so
    dstWide = srcWide and no conversion is ever synthesised. The define gates
    its own blocker, which is why this survived unmet -- and it blocks the
    define's own blast-radius measurement
    (chore-a-decide-whether-widestring-can-come-out-from-behind-pxx-wide-payload
    step 1: force the define on and build lib/**, which cannot even start).

    So under the define, pull unconditionally. That is the same trade the note
    below already makes, at a setting where it is not close: a false positive
    costs 4 KB in a non-default opt-in build, and the alternative is scanning
    every used unit's source before parsing it. }
  if (not NoDefaultRtl) and PasDefineExists('PXX_WIDE_PAYLOAD') then
    needsWide := True;
  if (not NoDefaultRtl) and (not needsWide) then
    for i := 0 to TokCount - 1 do
      if Tokens[i].Kind = tkIdent then
      begin
        tnm := GetTokenStr(i);
        { `pwidechar` is a THIRD trigger and it is a type name like the first two.
          It was missing because nothing used to synthesise a transcode for it:
          a string literal bound to a PWideChar was emitted NARROW and landed on
          the length prefix, so no helper was ever called and the absent trigger
          could not be observed. Fixing that binding makes PXXWideFromStr
          reachable from a program that names only PWideChar -- and without this
          the fix turns a silently-wrong program into `compiler error: UTF-16
          width conversion needs builtinwide`, which is the link-failure half the
          note above calls the expensive direction.
          `widechar` is NOT here BY ITSELF: a WideChar VALUE needs
          __pxxWideCharToUTF8 from the ordinary builtin unit, not builtinwide,
          and adding it would pull 4 KB into every program that declares one.
          `^WideChar` IS here, and it is the same trigger as `pwidechar` written
          the other way -- one type, two spellings, and a scan that sees only one
          of them makes the compiler's answer depend on how the program spelled
          its pointer. Measured 2026-09-09: with only the alias spelling, `var p:
          ^WideChar; Length(p)` compiled to a wild number before the Length fix
          and to `PWideChar->widestring conversion needs builtinwide` after it --
          a legal program fpc accepts, refused on a spelling. The preceding token
          is what separates the two, so a plain `c: WideChar` still pulls nothing
          and the 4 KB argument above is untouched.
          bug-p-a-string-literal-bound-to-a-pwidechar-is-emitted-narrow,
          bug-p-length-of-any-pwidechar-reads-a-managed-length-header }
        if CaseEqual(tnm, 'widestring') or CaseEqual(tnm, 'unicodestring') or
           IsPWideCharTypeName(tnm) or
           (CaseEqual(tnm, 'widechar') and (i > 0) and (Tokens[i - 1].Kind = tkCaret)) or
           CaseEqual(tnm, 'pxxwidealloc') or CaseEqual(tnm, 'pxxwideconcat') or
           CaseEqual(tnm, 'pxxwidefromutf8') or CaseEqual(tnm, 'pxxutf8fromwide') or
           { fpc's system-unit raw-buffer transcoders live in builtinwide too
             (feature-b-utf8tounicode-and-unicodetoutf8-in-the-system-surface) }
           CaseEqual(tnm, 'utf8tounicode') or CaseEqual(tnm, 'unicodetoutf8') or
           CaseEqual(tnm, 'utf8codepointlen') or CaseEqual(tnm, 'defaultsystemcodepage') or
           { ...and so do SetCodePage / StringCodePage (feature-p-setcodepage-and-stringcodepage) }
           CaseEqual(tnm, 'setcodepage') or CaseEqual(tnm, 'stringcodepage') then
        begin needsWide := True; Break; end;
      end;
  { `TArray<T>` — FPC declares it in the SYSTEM unit, so it is ambient there and
    a program that names it carries no `uses` at all. pxx has no
    lib/rtl/system.pas; compiler/builtin/sysgenerics.pas is the stand-in and
    this is the door it comes through.

    THE POPULATION THAT NEEDS IT IS THE ONE THAT COULD NOT REACH IT. TArray has
    lived in lib/rtl/sysutils.pas, whose own comment claimed the SysUtils home
    "covers every real consumer" on the strength of all seven rtl-generics files
    naming TArray<> also using SysUtils — true, checked, and INVERTED in the
    other corpus: of the six fpc-testsuite files naming TArray<>, zero use
    SysUtils (trtti12, trtti16, tarray12, tarray18, tarrconstr5,
    ttbitconverter). Structural, not luck — see sysgenerics.pas.

    SysUtils keeps its declaration, because this scan sees THE PROGRAM'S TOKENS
    AND NOTHING ELSE (builtinwide's note above records the same limit): a unit
    naming TArray while the program does not triggers nothing here.

    A false positive costs a six-line unit with no code in it, so no '(' rule
    and no ESP gate — unlike `math`, whose `pi` is a plausible variable, and
    unlike builtin, which ESP cannot compile at all. A program declaring its own
    `TArray` still wins: its declaration is parsed after the injection and
    shadows the template. Guarded by NoDefaultRtl like every other injection, so
    the compiler's own PXX_NODEFAULTRTL self-build never reaches for it. }
  if (not NoDefaultRtl) then
    for i := 0 to TokCount - 1 do
      if (Tokens[i].Kind = tkIdent) and TokenCaseEqual(i, 'tarray') then
      begin needsSysGenerics := True; Break; end;
  { ESP-class targets (xtensa always, riscv32 under --esp-profile=bare) have no
    FPU codegen at all: every float op lowers to a __pxx_* soft-float kernel that
    lives in the `softfloat` unit. Hosted riscv32/arm32 pull that unit
    unconditionally in the epilogue below; ESP-class was left out entirely, so a
    bare program with a float in it died at CODEGEN with
    `compiler error: softfloat repack helper not found (uses softfloat?)` — an
    internal-fault-shaped diagnostic for an ordinary program, and the very thing
    docs/targets/esp32.md tells people to build.
    (bug-a-esp32c3-bare-profile-cannot-find-the-softfloat-repack-helper — filed as
    an esp32c3+bare quirk; it is neither esp32c3-specific nor riscv-specific.)

    Pulled ON DEMAND rather than unconditionally, exactly like `math` and
    `textfile` above and for the same reason: softfloat costs ~64KB of code on
    riscv32 and ~54KB on xtensa, which is real money in a flash image, and the
    typical MCU program has no float in it at all. The signal is any token that
    can only mean float — a real literal, one of the four float type keywords, or
    `/` (Pascal's `/` is always real division; integer division is `div`).

    A miss is still recoverable: an explicit `uses softfloat` works and is what
    the codegen diagnostic now names. }
  if TargetIsEspClass and (not NoDefaultRtl) then
  begin
    for i := 0 to TokCount - 1 do
      if (Tokens[i].Kind = tkFloat) or (Tokens[i].Kind = tkSlash) or
         (Tokens[i].Kind = tkReal_T) or (Tokens[i].Kind = tkSingle_T) or
         (Tokens[i].Kind = tkDouble_T) or (Tokens[i].Kind = tkExtended_T) then
      begin needsSoftFloat := True; Break; end;
  end;
  { ESP-class BARE: `Assert(`, on demand, and this is the ONLY thing that makes
    an assertion compile on this profile at all.

    The parser's soft-alias for a bare `Assert(` (pasparser_stmt.inc) fires only
    when `FindProc('__pxxAssert') >= 0`, and bare pulls no `builtin` -- so the
    alias did not fire, the name reached the ordinary identifier path, and a
    five-line program with one assertion answered `undefined variable (Assert)`
    on both chips. No program containing an assertion could be built for bare
    metal. It compiled on every IDF profile and on every hosted target, so this
    was the PROFILE and not the ISA.
    bug-a-assert-is-undefined-on-the-esp-bare-profile

    EspBareBoot and not TargetIsEspClass: the IDF profiles reach `builtin` and
    already have `__pxxAssert`, so widening this guard would inject a second
    declaration of the same name into a program that has one.

    A following '(' is REQUIRED, like the `math` scan above and unlike the
    softfloat one, and for the reason that scan gives: `assert` is a plausible
    variable name, and without the check `var assert: Boolean` would pull a unit
    the program cannot use. A user's own `Assert` still wins either way -- the
    alias tests FindProc/FindSym first -- so a false positive here costs a small
    unit and never a wrong binding. }
  if EspBareBoot and (not NoDefaultRtl) then
  begin
    for i := 0 to TokCount - 1 do
      if (Tokens[i].Kind = tkIdent) and (Tokens[i].SLen = 6) and
         (i + 1 < TokCount) and (Tokens[i + 1].Kind = tkLParen) and
         TokenCaseEqual(i, 'assert') then
      begin needsEspAssert := True; Break; end;
  end;
  { wasm32: the sys* file intrinsics have no instruction to lower to on this
    target and reach WASI through compiler/builtin/wasibackend.pas instead --
    pulled here, on demand, so that a wasm module which never touches a file
    does not import the preopen functions. See the injection site below.

    A NAME scan, like the LoadFile one below it. This used to be a RANGE test
    over the token enum -- `Kind >= tkSysOpen` and `<= tkSysFchmod` -- which
    depended on the five staying adjacent AND on the lexer still emitting those
    kinds. It stopped doing the second the moment the five became soft keywords
    (bug-p-sysopen-intrinsic-shadows-a-user-function-name): every token is
    tkIdent now, the range matches nothing, and the failure is SILENT -- a wasm
    module that calls SysOpen simply never imports the preopens and traps at
    run time on a host function that was never declared. Nothing in the quick
    tier compiles for wasm32, so this is exactly the shape the fixedpoint
    cannot see.

    Over-pulling is the safe direction and is what the LoadFile arm already
    accepts: a user routine named SysClose, followed by `(`, pulls a unit the
    module does not need. The alternative -- resolving the shadow here -- means
    a symbol table that does not exist yet at token-scan time. }
  if TargetArch = TARGET_WASM32 then
  begin
    for i := 0 to TokCount - 1 do
    begin
      if (Tokens[i].Kind = tkIdent) and
         (i + 1 < TokCount) and (Tokens[i + 1].Kind = tkLParen) and
         (((Tokens[i].SLen = 7) and (TokenCaseEqual(i, 'SysOpen') or
                                     TokenCaseEqual(i, 'SysRead'))) or
          ((Tokens[i].SLen = 8) and (TokenCaseEqual(i, 'SysWrite') or
                                     TokenCaseEqual(i, 'SysClose'))) or
          ((Tokens[i].SLen = 9) and TokenCaseEqual(i, 'SysFchmod'))) then
      begin needsWasiFile := True; Break; end;
      { LoadFile is a builtin spelled as an identifier, not a token, so it needs
        the `math`-style name scan. Require the '(' for the same reason `math`
        does -- a variable named `loadfile` must not pull a unit. }
      if (Tokens[i].Kind = tkIdent) and (Tokens[i].SLen = 8) and
         (i + 1 < TokCount) and (Tokens[i + 1].Kind = tkLParen) and
         TokenCaseEqual(i, 'LoadFile') then
      begin needsWasiFile := True; Break; end;
    end;
  end;
  { FPC's LOW-LEVEL thread API lives in the System unit, so portable sources call
    BeginThread / EndThread / WaitForThreadTerminate / CloseThread and declare a
    `TThreadID` with no uses line at all (their `cthreads` only picks the thread
    MANAGER). pxx keeps them in palthreadobj — a real unit with a slot registry,
    a mutex and TThread itself, which has no business being duplicated into
    builtin — so this pulls the unit on demand, exactly as `math` is pulled for
    sqrt/ln and `textfile` for Text/IOResult. A user routine of the same name
    still shadows at the call site.

    Gated on THREADSAFE, and that is not a convenience: palthread refuses
    __pxxclone without it, so an unconditional pull would turn any program that
    merely CONTAINS the token `BeginThread(` into a compile error about a
    runtime it never asked for. Without threadsafe the names stay unknown, which
    is the honest answer — a non-threadsafe build cannot start a thread.
    compat-pascal-thread-api-surface-differs-from-fpc (the uses-clause wart it
    left open) }
  if ThreadSafeMode and (not NoDefaultRtl) and (not TargetIsEspClass) then
  begin
    for i := 0 to TokCount - 1 do
      if (Tokens[i].Kind = tkIdent) and
         (Tokens[i].SLen >= 9) and (Tokens[i].SLen <= 22) then
      begin
        tnm := GetTokenStr(i);
        { The routines: require a following '(' for the same reason `math` does. }
        if (CaseEqual(tnm, 'BeginThread') or CaseEqual(tnm, 'EndThread') or
            CaseEqual(tnm, 'WaitForThreadTerminate') or
            CaseEqual(tnm, 'CloseThread')) and
           (i + 1 < TokCount) and (Tokens[i + 1].Kind = tkLParen) then
        begin needsThreads := True; Break; end;
        { The TYPES are written bare — `var h: TThreadID` — and both names are
          distinctive enough that a bare match cannot plausibly be anything
          else. }
        if CaseEqual(tnm, 'TThreadID') or CaseEqual(tnm, 'TThreadFunc') then
        begin needsThreads := True; Break; end;
        { FPC's RTLEvent family lives beside BeginThread in palthreadobj: the
          type bare, the routines by name (each is distinctive).
          feature-b-the-rtlevent-family-is-absent-from-the-threading-rtl }
        if CaseEqual(tnm, 'PRTLEvent') or CaseEqual(tnm, 'RTLEventCreate') or
           CaseEqual(tnm, 'RTLEventDestroy') or CaseEqual(tnm, 'RTLEventSetEvent') or
           CaseEqual(tnm, 'RTLEventResetEvent') or CaseEqual(tnm, 'RTLEventWaitFor') then
        begin needsThreads := True; Break; end;
      end;
  end;
  DetectPascalRuntimeNeeds(needsHeap, needsAnsiRuntime, needsDivStub);
  { Full builtin (Str/Val/Variant) is pulled only for AnsiString/exception
    programs and on demand for Str/Val (token loop below). The heap allocator
    and managed-string helpers live in the separate `builtinheap` unit so a
    heap-only program does not drag in the conversion routines (which need
    features not yet on every target). }
  { Plain AnsiString needs only builtinheap (allocator + PXXStr*), not the full
    builtin conversions. Variant/Str/Val/uses pull builtin in the token loop. }
  { ANY AMBIENT RTL UNIT PULLS THE STRING RUNTIME WITH IT, and that has to be
    decided HERE. Those units -- textfile, math, palthreadobj, builtinwide --
    are ordinary Pascal written over managed strings, so emitting one without
    EmitAnsiStringRuntime leaves a call to address 0 inside code the programmer
    never wrote. Measured 2026-09-22: test_external_proc_addr_callable.pas died
    at lib/rtl/textfile.pas:1344 on exactly that.

    It is THIS line and not the emission site because the ordering is fixed and
    tight: these four flags are set by the token loop above (1103-1380), this
    line computes needHeapUnit, the helper-REGISTRATION block runs immediately
    below it, and EmitAnsiStringRuntime runs later still. A flag decided after
    this line -- needsPromoInt, needsEntropy, the later needsBuiltin rows --
    cannot be repaired here and has to be caught as EVIDENCE in
    DetectPascalRuntimeNeeds instead, which is why PromoInt is a name in that
    scan rather than a clause in this one.

    This costs nothing the change was trying to win: a program pulling any of
    these already paid for the bundle under the old unconditional behaviour,
    and the programs the prize comes from pull NO unit at all (procs=0). }
  if needsTextfile or needsMath or needsThreads or needsWide or needsCritSect or needsSysNames then
    needsAnsiRuntime := True;
  needHeapUnit := needsHeap or needsAnsiRuntime or ComInterfaceUsed;

  { REGISTRATION IS UNCONDITIONAL AND THE EMISSION IS NOT -- they used to share
    needHeapUnit and they cannot, because EmitAnsiStringRuntime references
    these signatures and its condition (see its call site) depends on ambient
    flags that are still False up here. Gating registration on needHeapUnit
    made the broad emission fail with "PXXIntfAddRefAny not registered before
    EmitAnsiStringRuntime" instead of building.

    Registering a signature is not emitting a body: it adds symbol-table
    entries for a unit that may never be compiled, and nothing references them
    unless the emission below runs. MEASURED, not assumed -- x86-64
    hello-world builds and runs either way and costs 4472 -> 4520 bytes, 48
    bytes against a 20,544-byte saving. That 1% is the price of the ordering
    and it is paid here rather than by moving this ~150-line block below the
    token loop, which is the tidier fix and a bigger one. }
  if True then
  begin
    savedUnitIdx := CurrentUnitIdx;
    CurrentUnitIdx := InternStr('builtinheap');

    dummyNames[0] := 'size';  dummyTypes[0] := tyNativeInt;
    dummyNames[1] := 'align'; dummyTypes[1] := tyInteger;
    i := RegisterProc('PXXAlloc', True, tyPointer, 2, dummyNames, dummyTypes);

    dummyNames[0] := 'p';     dummyTypes[0] := tyPointer;
    i := RegisterProc('PXXFree', False, tyPointer, 1, dummyNames, dummyTypes);

    dummyNames[0] := 'p';     dummyTypes[0] := tyPointer;
    dummyNames[1] := 'newSize'; dummyTypes[1] := tyNativeInt;
    dummyNames[2] := 'align'; dummyTypes[2] := tyInteger;
    i := RegisterProc('PXXRealloc', True, tyPointer, 3, dummyNames, dummyTypes);

  { Managed-string ARC helpers are target-independent (allocator-backed), so
    register them on every target including ESP. }
  dummyNames[0] := 'len';   dummyTypes[0] := tyNativeInt;
  dummyNames[1] := 'src';   dummyTypes[1] := tyPointer;
  i := RegisterProc('PXXStrFromLit', True, tyPointer, 2, dummyNames, dummyTypes);

  { PChar('') / PChar(emptyAnsiString) must not be nil: substitutes a static #0
    byte for a nil managed handle (FPC-compat, prevents nil-deref at C calls). }
  dummyNames[0] := 'p';     dummyTypes[0] := tyPointer;
  i := RegisterProc('PXXPCharOf', True, tyPointer, 1, dummyNames, dummyTypes);

  { Generic dynamic-array Copy support helpers (clamp count + raw byte copy). }
  dummyNames[0] := 'srcData'; dummyTypes[0] := tyPointer;
  dummyNames[1] := 'index';   dummyTypes[1] := tyNativeInt;
  dummyNames[2] := 'count';   dummyTypes[2] := tyNativeInt;
  i := RegisterProc('PXXClampLen', True, tyNativeInt, 3, dummyNames, dummyTypes);

  dummyNames[0] := 'dest';  dummyTypes[0] := tyPointer;
  dummyNames[1] := 'src';   dummyTypes[1] := tyPointer;
  dummyNames[2] := 'n';     dummyTypes[2] := tyNativeInt;
  i := RegisterProc('PXXMemCopy', True, tyPointer, 3, dummyNames, dummyTypes);

  dummyNames[0] := 'lenA';  dummyTypes[0] := tyNativeInt;
  dummyNames[1] := 'srcA';  dummyTypes[1] := tyPointer;
  dummyNames[2] := 'srcB';  dummyTypes[2] := tyPointer;
  dummyNames[3] := 'lenB';  dummyTypes[3] := tyNativeInt;
  i := RegisterProc('PXXStrConcat', True, tyPointer, 4, dummyNames, dummyTypes);
  dummyNames[0] := 'pairs';   dummyTypes[0] := tyPointer;
  dummyNames[1] := 'count';   dummyTypes[1] := tyNativeInt;
  i := RegisterProc('PXXStrConcatN', True, tyPointer, 2, dummyNames, dummyTypes);

  dummyNames[0] := 'strSlot'; dummyTypes[0] := tyPointer;
  dummyNames[1] := 'srcB';    dummyTypes[1] := tyPointer;
  dummyNames[2] := 'lenB';    dummyTypes[2] := tyNativeInt;
  i := RegisterProc('PXXStrAppend', False, tyPointer, 3, dummyNames, dummyTypes);
  dummyNames[0] := 'strSlot'; dummyTypes[0] := tyPointer;
  dummyNames[1] := 'srcH';    dummyTypes[1] := tyPointer;
  i := RegisterProc('PXXStrAppendStr', False, tyPointer, 2, dummyNames, dummyTypes);
  dummyNames[1] := 'chCode';  dummyTypes[1] := tyNativeInt;
  i := RegisterProc('PXXStrAppendChar', False, tyPointer, 2, dummyNames, dummyTypes);

  dummyNames[0] := 'p';     dummyTypes[0] := tyPointer;
  i := RegisterProc('PXXStrIncRef', False, tyPointer, 1, dummyNames, dummyTypes);
  i := RegisterProc('PXXStrDecRef', False, tyPointer, 1, dummyNames, dummyTypes);
  { COM/ARC interface ARC helpers: not on ESP (indirect IMT dispatch the ESP
    backends can't lower; bodies are {$ifndef PXX_ESP}-guarded in builtinheap). }
  if (TargetArch <> TARGET_XTENSA) and (TargetArch <> TARGET_RISCV32) then
  begin
    { All four take the interface ID as their last argument: an interface value is
      a bare instance pointer now, so the IMT (and with it the _AddRef/_Release
      slots) is resolved from the instance's RTTI blob by id at run time. }
    dummyNames[0] := 'inst';    dummyTypes[0] := tyPointer;
    dummyNames[1] := 'ifaceId'; dummyTypes[1] := tyNativeInt;
    i := RegisterProc('PXXIntfIMTOf', True, tyPointer, 2, dummyNames, dummyTypes);
    dummyNames[0] := 'p';       dummyTypes[0] := tyPointer;
    dummyNames[1] := 'ifaceId'; dummyTypes[1] := tyNativeInt;
    i := RegisterProc('PXXIntfAddRef', True, tyNativeInt, 2, dummyNames, dummyTypes);
    i := RegisterProc('PXXIntfRelease', True, tyNativeInt, 2, dummyNames, dummyTypes);
    dummyNames[0] := 'inst';    dummyTypes[0] := tyPointer;
    dummyNames[1] := 'ifaceId'; dummyTypes[1] := tyNativeInt;
    i := RegisterProc('PXXIntfAddRefRaw', True, tyNativeInt, 2, dummyNames, dummyTypes);
    dummyNames[0] := 'dest';    dummyTypes[0] := tyPointer;
    dummyNames[1] := 'src';     dummyTypes[1] := tyPointer;
    dummyNames[2] := 'ifaceId'; dummyTypes[2] := tyNativeInt;
    i := RegisterProc('PXXIntfAssign', False, tyPointer, 3, dummyNames, dummyTypes);
    { The id-LESS pair, for a caller that holds only the instance -- a variant
      slot is {tag, payload} and has nowhere to put an interface id. They find a
      REFCOUNTED IMT from the instance alone and refuse (nil / 0) when the class
      implements none, which is why they are separate entry points rather than
      a sentinel id. bug-p-a-variant-cannot-hold-an-interface }
    dummyNames[0] := 'inst';    dummyTypes[0] := tyPointer;
    i := RegisterProc('PXXIntfComIMTOf', True, tyPointer, 1, dummyNames, dummyTypes);
    i := RegisterProc('PXXIntfAddRefAny', True, tyNativeInt, 1, dummyNames, dummyTypes);
    i := RegisterProc('PXXIntfReleaseAny', True, tyNativeInt, 1, dummyNames, dummyTypes);
    { `v := ifc`. Registered under the same gate as the pair it calls, so on ESP
      the name is absent and ir.inc's lowering arm declines rather than emitting
      a call to nothing -- the program then gets the pre-existing refusal, which
      is the honest answer where the ARC helpers cannot be lowered at all. }
    dummyNames[0] := 'v';       dummyTypes[0] := tyPointer;
    dummyNames[1] := 'inst';    dummyTypes[1] := tyPointer;
    i := RegisterProc('PXXVarSetIntf', False, tyPointer, 2, dummyNames, dummyTypes);
    dummyNames[0] := 'dest';    dummyTypes[0] := tyPointer;
    dummyNames[1] := 'v';       dummyTypes[1] := tyPointer;
    i := RegisterProc('PXXIntfFromVariant', False, tyPointer, 2, dummyNames, dummyTypes);
  end;
  dummyNames[0] := 'strSlot'; dummyTypes[0] := tyPointer;
  i := RegisterProc('PXXStrUnique', True, tyPointer, 1, dummyNames, dummyTypes);
  dummyNames[0] := 'strSlot'; dummyTypes[0] := tyPointer;
  dummyNames[1] := 'newLen';  dummyTypes[1] := tyNativeInt;
  i := RegisterProc('PXXStrSetLen', False, tyPointer, 2, dummyNames, dummyTypes);

  dummyNames[0] := 'lenA';  dummyTypes[0] := tyNativeInt;
  dummyNames[1] := 'srcA';  dummyTypes[1] := tyPointer;
  dummyNames[2] := 'lenB';  dummyTypes[2] := tyNativeInt;
  dummyNames[3] := 'srcB';  dummyTypes[3] := tyPointer;
  i := RegisterProc('PXXStrEq', True, tyInt64, 4, dummyNames, dummyTypes);

  { Xtensa software integer-divide helpers: only when targeting an LX6 part
    (--xtensa-cpu=lx6). The stated reason -- "so LX7 images stay lean and keep
    their native quos/rems" -- does not hold: no xtensa target emits quos/rems
    at all, and this registration is not observable in the object even with the
    flag set (measured 2026-09-28; the symbol is absent either way).
    bug-a-xtensa-cpu-lx6-is-a-no-op-and-its-premise-is-wrong }
  if (TargetArch = TARGET_XTENSA) and XtensaSoftDivide then
  begin
    dummyNames[0] := 'n'; dummyTypes[0] := tyUInt32;
    dummyNames[1] := 'd'; dummyTypes[1] := tyUInt32;
    i := RegisterProc('__pxx_udivsi3', True, tyUInt32, 2, dummyNames, dummyTypes);
    dummyNames[0] := 'a'; dummyTypes[0] := tyInteger;
    dummyNames[1] := 'b'; dummyTypes[1] := tyInteger;
    i := RegisterProc('__pxx_divsi3', True, tyInteger, 2, dummyNames, dummyTypes);
    i := RegisterProc('__pxx_modsi3', True, tyInteger, 2, dummyNames, dummyTypes);
    dummyNames[0] := 'n'; dummyTypes[0] := tyUInt32;
    dummyNames[1] := 'd'; dummyTypes[1] := tyUInt32;
    i := RegisterProc('__pxx_umodsi3', True, tyUInt32, 2, dummyNames, dummyTypes);
  end;

  { File load, variant and float-format helpers are not on ESP yet. }
  if (TargetArch <> TARGET_XTENSA) and (TargetArch <> TARGET_RISCV32) then
  begin
    dummyNames[0] := 'path';  dummyTypes[0] := tyPointer;
    i := RegisterProc('PXXStrLoadFile', True, tyPointer, 1, dummyNames, dummyTypes);

    dummyNames[0] := 'dest';      dummyTypes[0] := tyPointer;
    dummyNames[1] := 'left';      dummyTypes[1] := tyPointer;
    dummyNames[2] := 'right';     dummyTypes[2] := tyPointer;
    dummyNames[3] := 'opTk';      dummyTypes[3] := tyNativeInt;
    dummyNames[4] := 'isCompare'; dummyTypes[4] := tyNativeInt;
    i := RegisterProc('PXXVarBinOp', True, tyInt64, 5, dummyNames, dummyTypes);

    dummyNames[0] := 'dest';      dummyTypes[0] := tyPointer;
    dummyNames[1] := 'right';     dummyTypes[1] := tyPointer;
    i := RegisterProc('PXXVarStrAppend', True, tyInt64, 2, dummyNames, dummyTypes);

    dummyNames[0] := 'v';         dummyTypes[0] := tyPointer;
    i := RegisterProc('PXXVarClear', False, tyPointer, 1, dummyNames, dummyTypes);
    i := RegisterProc('PXXVarRetain', False, tyPointer, 1, dummyNames, dummyTypes);
    { object retain/release: the emitted obj blobs call these (population-tag
      guard + finalizer hook live in the Pascal bodies) — registered here so
      EmitAnsiStringRuntime can reference them before builtinheap parses
      (feature-nilpy-object-reclamation) }
    dummyNames[0] := 'p';         dummyTypes[0] := tyPointer;
    i := RegisterProc('PXXObjRetain', False, tyPointer, 1, dummyNames, dummyTypes);
    i := RegisterProc('PXXObjRelease', False, tyPointer, 1, dummyNames, dummyTypes);
    i := RegisterProc('PXXWriteVariant', False, tyPointer, 1, dummyNames, dummyTypes);
    i := RegisterProc('PXXWriteVariantPy', False, tyPointer, 1, dummyNames, dummyTypes);

    dummyNames[0] := 'p';         dummyTypes[0] := tyPointer;
    i := RegisterProc('PXXWriteFloatNat', False, tyPointer, 1, dummyNames, dummyTypes);
    dummyNames[1] := 'decimals';  dummyTypes[1] := tyNativeInt;
    dummyNames[2] := 'width';     dummyTypes[2] := tyNativeInt;
    i := RegisterProc('PXXWriteFloatFixed', False, tyPointer, 3, dummyNames, dummyTypes);
    { Sci takes (p, fracdigits, expdigits) — the SAME three-slot shape as Fixed.
      It was registered with one parameter until 2026-08-19, which is the other
      half of why write(d:W) could not narrow the mantissa: even had the emitter
      passed a width, the pre-registration here declared no slot to receive it. }
    dummyNames[1] := 'fracdigits'; dummyTypes[1] := tyNativeInt;
    dummyNames[2] := 'expdigits';  dummyTypes[2] := tyNativeInt;
    i := RegisterProc('PXXWriteFloatSci', False, tyPointer, 3, dummyNames, dummyTypes);
  end;
    { the exception stubs are emitted before the unit is read }
    if TargetPlatform <> PLATFORM_ESP then
      i := RegisterProc('PXXUnhandledExit', False, tyPointer, 0, dummyNames, dummyTypes);

    CurrentUnitIdx := savedUnitIdx;
  end;
  for i := 0 to MAX_GOTO_LABELS - 1 do GotoLabelIRId[i] := -1;
  i := 0;
  while i < TokCount do
  begin
    if Tokens[i].Kind in [tkTry, tkRaise] then hasExceptions := True;
    { `class operator Finalize` desugars to a try..finally around the routine
      body (WrapManagementOps), and the exception runtime's stubs are emitted
      HERE, from a token pre-scan, long before that body is parsed. A program
      whose only try is one the compiler synthesised therefore called a stub at
      code offset 0. Trigger on the declaration itself, which is the same
      evidence the desugar will act on.
      feature-pascal-class-management-operators }
    if (Tokens[i].Kind = tkIdent) and TokenCaseEqual(i, 'finalize') and
       (i > 0) and (Tokens[i - 1].Kind = tkIdent) and
       TokenCaseEqual(i - 1, 'operator') then
      hasExceptions := True;
    { THE SIBLING OF THE ARM ABOVE, and it had two instances, one of them years
      old. `for X in ...` desugars to a try/finally whenever the source owns
      something to release: the class-enumerator form wraps its enumerator's
      `Free` (ParseForInEnumeratorAST / ParseForInOpEnumeratorAST) and, since
      bug-a-a-generator-instance-is-not-freed-when-an-exception-escapes-the-for-in,
      the generator form wraps SlFree / CoFree. Same failure as the Finalize
      case: the stubs are emitted HERE from a token pre-scan, long before the
      statement is parsed, and EmitExceptionRuntime writes CODE -- calling
      EnableExceptionRuntime from the desugar instead lands stub bytes inside
      the body already being emitted, which builds cleanly and segfaults. So the
      trigger has to be the token evidence, exactly as it is above.

      Deliberately the whole `for .. in` shape rather than only the two forms
      that wrap. A pre-scan cannot tell which source a for-in has -- that needs
      the symbol table -- and the two wrapping forms are not distinguishable
      from `for c in s` by tokens. The cost is the exception stubs in a program
      that has a for-in and no `try`; narrowing it needs a post-parse emission
      point, not a better guess here. }
    if Tokens[i].Kind = tkFor then
    begin
      j := i + 1;
      while (j < TokCount) and (Tokens[j].Kind <> tkDo) and
            (Tokens[j].Kind <> tkSemicolon) and (Tokens[j].Kind <> tkEOF) do
      begin
        if Tokens[j].Kind = tkIn then begin hasExceptions := True; Break; end;
        Inc(j);
      end;
    end;
    { A program naming the promotable-int type pulls its runtime (and, through
      it, bignum). Nothing else references those entry points, so a Pascal or C
      program that never names the type keeps them unreachable and DCE drops
      them — the "no size growth" half of the feature's own gate. }
    if (Tokens[i].Kind = tkIdent) and
       (TokenCaseEqual(i, 'promoint') or TokenCaseEqual(i, 'promoint64')
        or TokenCaseEqual(i, 'promoint32')) then
      begin needsPromoInt := True; PromoIntNamed := True; end;
    { The coroutine context-switch stub must be emitted before the main body
      (it is reached only by `call`), so detect any use of the low-level
      __pxxcoswitch intrinsic up front. }
    if (Tokens[i].Kind = tkIdent) and TokenCaseEqual(i, '__pxxcoswitch') then
      hasCoroutine := True;
    { Pull in the builtin unit (Str/Val backing) only if the program calls
      Str(...) or Val(...) — name immediately followed by '(', so plain
      variables/params named str/val don't drag it in. No DCE, so this keeps it
      out of programs that never use them. }
    { The full `builtin` unit (Str/Val/Variant) uses frozen-string concat, which
      the ESP backends (xtensa/riscv32) cannot lower, so it is never pulled there
      — a program that genuinely needs Str/Val on ESP fails at the call site
      instead of dragging in an uncompilable unit.

      SCOPE OF THAT CLAIM, MEASURED 2026-09-24, because it reads as covering
      every body in the unit and does not. The five NON-FLOAT Str formatters
      have been split out to `strfmt` and they lower on both ESP backends: the
      literal-plus-managed concats they actually perform (`' ' + r`,
      `'-' + digits`, `Chr(...) + digits`), the indexed store `r[1] := c` and
      the QWord digit loop all compile AND boot under Espressif qemu on esp32c3
      and esp32s3, with UART bytes equal to the x86-64 oracle
      (test/test_esp_bare_str.pas). So whatever this sentence is true of, it is
      not true of those five, and it was the reason `Str` was refused for EVERY
      type on bare rather than only for floats.

      WHAT IS NOT MEASURED, and is why the sentence stays rather than being
      rewritten: nobody has established that `uses builtin` as a WHOLE compiles
      on bare. Variant and Val were not part of the split and were not tried.
      Treat the claim as live for the rest of the unit and retired for the five.
      feature-a-non-float-str-on-the-bare-esp-profile,
      feature-bare-esp-supports-uses-builtin }
    if (Tokens[i].Kind = tkIdent) and (i + 1 < TokCount) and
       (Tokens[i + 1].Kind = tkLParen) and
       (TokenCaseEqual(i, 'str') or TokenCaseEqual(i, 'val')) and
       (not TargetIsEspClass) then
      needsBuiltin := True;
    { ...and the NON-FLOAT half of that on the bare ESP profile, which links no
      `builtin` at all, so `Str` was refused for EVERY type there -- integers
      included, not just floats. The five non-float formatters now live in
      `strfmt`, which is bare-safe; `StrFloat` stays in `builtin` because it
      needs PxxSciDigits17 and therefore softfloat, so a float Str on bare still
      fails at the call site rather than dragging ~54-64 KB of flash in.

      `str` ONLY, never `val`: Val's body is still in `builtin`, so pulling
      strfmt for a Val-only program would cost a unit and resolve nothing.

      A following '(' is REQUIRED, for the reason the `assert` scan below gives:
      `str` is an extremely plausible variable name, and a user's own `Str` still
      wins because the lowering tests FindProc/FindSym first -- so a false
      positive costs a small unit and never a wrong binding.
      feature-a-non-float-str-on-the-bare-esp-profile }
    if (Tokens[i].Kind = tkIdent) and (i + 1 < TokCount) and
       (Tokens[i + 1].Kind = tkLParen) and
       TokenCaseEqual(i, 'str') and
       EspBareBoot and (not NoDefaultRtl) then
      needsStrFmt := True;
    { `ReadLn(e)` on an enum reads its member name with strfmt's ReadEnumName.
      The type is not known here, so: a read with an argument, in a program that
      declares an enum (`= (name,`) or uses a unit that may. }
    if (not TargetIsEspClass) and (not NoDefaultRtl) then
    begin
      if (Tokens[i].Kind = tkReadln) and (i + 1 < TokCount) and
         (Tokens[i + 1].Kind = tkLParen) then rdSeen := True;
      if (Tokens[i].Kind = tkUses) or
         ((Tokens[i].Kind = tkEq) and (i + 3 < TokCount) and
          (Tokens[i + 1].Kind = tkLParen) and (Tokens[i + 2].Kind = tkIdent) and
          (Tokens[i + 3].Kind in [tkComma, tkRParen, tkEq, tkAssign])) then enSeen := True;
      if rdSeen and enSeen then needsStrFmt := True;
    end;
    { `x.Equals(...)` / `x.GetHashCode` / `x.ToString` pulls the builtin unit:
      the TObject root methods' default bodies (__pxxTObject*) live there, and
      EnsureTObjectRootMethods only registers the rows when it can see the procs.
      Dot-preceded on purpose — a class of your own that merely DECLARES a
      ToString should not drag 42 KB in. feature-a-tobject-root-method-vmt-slots }
    if (Tokens[i].Kind = tkIdent) and (i > 0) and (Tokens[i - 1].Kind = tkDot) and
       (RootVMTSlotCount > 0) and (not TargetIsEspClass) and
       (TokenCaseEqual(i, 'equals') or TokenCaseEqual(i, 'gethashcode')
        or TokenCaseEqual(i, 'tostring')) then
      needsBuiltin := True;
    { A VARIANT anywhere in the program pulls the builtin unit, because assigning
      a variant to a scalar lowers to VariantToInt64/Double/Bool/Char/Str and
      IRLowerVariantAsScalar hard-Errors when FindProc cannot see one. The unit
      used to arrive only as a side effect of some OTHER feature (a string
      variable pulled it, a Double did not), so on cross targets whether a
      program built at all was decided by an unrelated declaration:
      `out_ := someVariant` failed with "variant unbox: VariantToInt64 builtin
      not loaded" on i386/aarch64/arm32 while x86-64 compiled it
      (bug-a-variant-unbox-wrong-on-32bit-and-unavailable-cross). Same ESP
      exclusions as the Str/Val pull above — those targets cannot compile the
      unit, and there a variant program fails at the call site instead. }
    if (Tokens[i].Kind = tkIdent) and TokenCaseEqual(i, 'currency') and (not TargetIsEspClass) then
      needsBuiltin := True;   { PXXCurRound }
    if (Tokens[i].Kind = tkIdent) and TokenCaseEqual(i, 'variant') and
       (not TargetIsEspClass) then
      needsBuiltin := True;
    { Bare `Copy(...)` on a string lowers to the __pxxStrCopy substring helper in
      the builtin unit (see ParseFactor). Pull the unit so the helper resolves;
      the string-vs-dynarray decision is made at the call site, so a dynarray-only
      Copy just leaves the extra helper unused. ESP can't compile builtin. }
    if (Tokens[i].Kind = tkIdent) and (i + 1 < TokCount) and
       (Tokens[i + 1].Kind = tkLParen) and TokenCaseEqual(i, 'copy') and
       (not TargetIsEspClass) then
      needsBuiltin := True;
    { WideChar / UCS4Char / UnicodeChar: pulled on ANY mention, because each is
      a declarable TYPE and the conversion helpers (__pxxWideCharToUTF8 and the
      pair form, __pxxUCS4ToUTF8) are needed wherever such a value reaches a
      string context — which is not only at a cast.

      WideChar used to be pulled ONLY for a `widechar(` CAST, on the reasoning
      spelled out for UCS4Char right here: "unlike WideChar it is a declarable
      TYPE". That reasoning was simply wrong — `var w: WideChar` is as ordinary
      as `var c: UCS4Char` — and the consequence was a HARD COMPILE ERROR on
      code FPC accepts:

          var w: WideChar; s: AnsiString;
          begin w := 'A'; s := w; end.
          -> "WideChar->string conversion: __pxxWideCharToUTF8 helper not loaded"

      and it failed only when the program contained no `WideChar(` cast
      anywhere, which is why it survived: every test that exercised the
      conversion happened to write the cast. Found by a WideChar-source x
      string-context differential against FPC
      (refactor-centralize-managed-string-pchar-conversion).

      The cost is a builtin unit pulled by a program that merely NAMES the type
      and never converts — the same cost this arm already accepted for
      UCS4Char, and the same failure mode as not pulling it is a build abort.

      WIDESTRING AND UNICODESTRING ARE HERE FOR THE THIRD WIDENING OF THE SAME
      PREDICATE, and the pattern is worth naming because it will happen again.
      The list started as `widechar(` — a CAST, the only way to make such a
      value at the time. It grew to the type NAMES when a `var w: WideChar`
      turned out to be a second producer. It grows now because INDEXING a
      UTF-16 string is a third: `w[i]` on a WideString is a WideChar value and
      reaches Write and concat through the same helper, in a program that need
      never write the word `widechar` at all. Measured, not predicted —
      test_widestring_lowering aborted with the exact message quoted above the
      moment the index started being typed properly.

      The general shape: a needs-predicate enumerates the SYNTAX that produces
      a value, and every new producer silently invalidates it. The failure is
      loud here (a build abort, not a wrong answer), which is the only reason
      this one is cheap to find. bug-p-a-wide-string-element-is-typed-tychar }
    if (Tokens[i].Kind = tkIdent) and
       (TokenCaseEqual(i, 'widechar') or TokenCaseEqual(i, 'ucs4char') or
        TokenCaseEqual(i, 'unicodechar') or
        TokenCaseEqual(i, 'widestring') or
        TokenCaseEqual(i, 'unicodestring')) and
       (not TargetIsEspClass) then
      needsBuiltin := True;
    { The hardware-entropy intrinsics (__pxxCpuHasHwRandom / __pxxHwRandom64)
      live in builtinentropy, NOT in builtin, and this arm carries NO
      TargetIsEspClass guard — which is the fix, not an oversight.

      They used to live in `builtin` and this arm was guarded, because
      `builtin.pas` cannot be compiled on a bare ESP boot. The guard therefore
      turned "answer False and route to tier 2" into `undefined variable
      (__pxxCpuHasHwRandom)`, and lib/rtl/random.pas did not build at all on
      bare xtensa or bare riscv32. The correct answer already existed in the
      non-x86-64 body; the only thing wrong was the vehicle carrying it.

      builtinentropy uses NOTHING — no heap, no strings, no builtinheap — so it
      is pullable on a bare boot. If it ever gains a dependency this guard-free
      arm becomes unsafe again; see that unit's header.

      Bare-name match: the probe takes no arguments, so it is normally written
      without parentheses.
      feature-a-rdrand-cpuid-compiler-builtins
      bug-a-the-hw-entropy-intrinsics-are-unreachable-on-every-esp-target }
    if (Tokens[i].Kind = tkIdent) and
       (TokenCaseEqual(i, '__pxxcpuhashwrandom') or
        TokenCaseEqual(i, '__pxxhwrandom64')) then
      needsEntropy := True;
    { `obj.MethodAddress(name)` / `obj.MethodName(addr)` lower to __pxxMethodAddress /
      __pxxMethodName in the builtin unit (see ParseLValueAST) — FPC has them on
      TObject in System, so they must work with no `uses`. A class with a method of
      that name shadows at the call site, leaving the helpers unused. }
    if (Tokens[i].Kind = tkIdent) and (i + 1 < TokCount) and
       (Tokens[i + 1].Kind = tkLParen) and
       (TokenCaseEqual(i, 'methodaddress') or TokenCaseEqual(i, 'methodname') or
        { Supports(obj, IFoo, Intf) lowers to the same __pxxGetInterface — the
          two-argument form does not, but an unused helper is dropped anyway. }
        TokenCaseEqual(i, 'supports') or
        TokenCaseEqual(i, 'getinterface')) and (not TargetIsEspClass) then
      needsBuiltin := True;
    { `x.ClassName` lowers to __pxxClassName (+ __pxxRttiOf for an instance) — see
      GenMakeClassNameCall. Unlike the helpers above it takes NO arguments, so it is
      normally written with no '(' and must be matched on the bare name. A class with
      a member of that name shadows at the call site, leaving the helpers unused. }
    if (Tokens[i].Kind = tkIdent) and
       (TokenCaseEqual(i, 'classname') or TokenCaseEqual(i, 'inheritsfrom') or
        TokenCaseEqual(i, 'classparent') or
        TokenCaseEqual(i, 'instancesize') or TokenCaseEqual(i, 'classnameis') or
        { `unitname` and `classinfo` are the same bare-name shape and BOTH were
          missing from this list. classinfo is new; unitname landed 2026-08-25
          without its trigger, and the gap is real rather than theoretical:
          measured 2026-09-09 by removing ONLY the `unitname` term and
          rebuilding, `program un; type TFoo = class end; begin
          WriteLn(TFoo.UnitName) end.` is refused with `class method not found
          (UnitName)` -- the same wrong-shaped diagnostic a missing helper
          always produces here, naming the MEMBER when what is absent is the
          unit. It survived because its own test `uses` a helper unit and every
          other UnitName caller in the tree writes ClassName too, so the
          trigger was always pulled by a neighbour. }
        TokenCaseEqual(i, 'unitname') or TokenCaseEqual(i, 'classinfo') or
        { `E is <class-reference VALUE>` lowers to __pxxInheritsFrom (see ParseExpr).
          Whether the right-hand side is a class NAME (compile-time, no helper) or a
          TClass value (runtime, helper) is not knowable from the tokens, so the
          soft-keyword `is` pulls the unit. An unused helper is dropped by the linker
          path anyway; a missing one would silently disable the operator. }
        TokenCaseEqual(i, 'is')) and (not TargetIsEspClass) then
      needsBuiltin := True;
    { A write/writeln with a VARIABLE field width pre-formats through
      StrInt/StrFloat/StrChar/StrStrW/StrBool, which live in the builtin unit —
      so a program with no `uses` clause failed with `StrInt not loaded`,
      naming a routine the user never wrote. Pull the unit when a ':' inside a
      write argument list is followed by something other than an integer
      literal; a LITERAL width formats inline in codegen and needs nothing.
      bug-a-a-variable-field-width-is-refused-for-strings-and-needs-an-rtl-unit }
    if ((Tokens[i].Kind = tkwrite) or (Tokens[i].Kind = tkwriteln)) and
       (i + 1 < TokCount) and (Tokens[i + 1].Kind = tkLParen) and
       (not TargetIsEspClass) then
    begin
      wdDepth := 0;
      j := i + 1;
      while j < TokCount do
      begin
        if Tokens[j].Kind = tkLParen then Inc(wdDepth)
        else if Tokens[j].Kind = tkRParen then
        begin
          Dec(wdDepth);
          if wdDepth = 0 then Break;
        end
        else if (Tokens[j].Kind = tkColon) and (wdDepth = 1) and
                (j + 1 < TokCount) and (Tokens[j + 1].Kind <> tkInteger) then
          needsBuiltin := True;
        Inc(j);
      end;
    end;
    { Bare `Delete(...)` / `Insert(...)` on a string lower to __pxxStrDelete /
      __pxxStrInsert in the builtin unit (see ParseStatementAST). Pull the unit so
      the helpers resolve; a user routine of the same name shadows at the call
      site, leaving the helpers unused. ESP can't compile builtin. }
    if (Tokens[i].Kind = tkIdent) and (i + 1 < TokCount) and
       (Tokens[i + 1].Kind = tkLParen) and
       (TokenCaseEqual(i, 'delete') or TokenCaseEqual(i, 'insert')) and
       (not TargetIsEspClass) then
      needsBuiltin := True;
    { `InterLocked*(...)` resolve to the wrappers in the builtin unit — FPC
      declares them in `system`, so real FPC source calls them with NO uses
      line and must still compile (bug-a-interlocked-family-needs-a-uses-clause-
      unlike-fpc). Prefix-matched so the *64 peers come along. A user routine or
      `uses palatomic` shadows at the call site, leaving these unused. }
    if (Tokens[i].Kind = tkIdent) and (i + 1 < TokCount) and
       (Tokens[i + 1].Kind = tkLParen) and
       (Length(GetTokenStr(i)) >= 11) and
       CaseEqual(Copy(GetTokenStr(i), 1, 11), 'InterLocked') and
       (not TargetIsEspClass) then
      needsBuiltin := True;
    { `StrLen(...)` / `Align(...)`: FPC's System StrLen and Align live in the
      builtin unit (sysutils' own StrLen shadows it). Not when the token is a routine's own header -- a
      program declaring its own StrLen needs nothing pulled.
      feature-b-strlen-in-the-system-surface }
    if (Tokens[i].Kind = tkIdent) and (i + 1 < TokCount) and
       (Tokens[i + 1].Kind = tkLParen) and
       (TokenCaseEqual(i, 'strlen') or TokenCaseEqual(i, 'align')) and
       not ((i > 0) and ((Tokens[i - 1].Kind = tkFunction) or
                         (Tokens[i - 1].Kind = tkProcedure))) and
       (not TargetIsEspClass) then
      needsBuiltin := True;
    { Bare `Abs(...)` / `Sqr(...)` lower to the __pxxAbs*/__pxxSqr* helpers in the
      builtin unit (see ParseFactor). Pull the unit so they resolve; a user
      routine of the same name shadows. ESP can't compile builtin. }
    if (Tokens[i].Kind = tkIdent) and (i + 1 < TokCount) and
       (Tokens[i + 1].Kind = tkLParen) and
       (TokenCaseEqual(i, 'abs') or TokenCaseEqual(i, 'sqr')) and
       (not TargetIsEspClass) then
      needsBuiltin := True;
    { Bare `UpCase(...)` / `Pos(...)` lower to __pxxUpCase / __pxxPos in the
      builtin unit (see ParseFactor); pull it so they resolve. ESP can't. }
    if (Tokens[i].Kind = tkIdent) and (i + 1 < TokCount) and
       (Tokens[i + 1].Kind = tkLParen) and
       (TokenCaseEqual(i, 'upcase') or TokenCaseEqual(i, 'lowercase') or TokenCaseEqual(i, 'pos') or
        TokenCaseEqual(i, 'roldword') or TokenCaseEqual(i, 'rordword') or
        TokenCaseEqual(i, 'rolqword') or TokenCaseEqual(i, 'rorqword') or
        { the __pxxSwap* helpers behind SwapEndian/BEtoN/NtoBE }
        TokenCaseEqual(i, 'swapendian') or TokenCaseEqual(i, 'beton') or
        TokenCaseEqual(i, 'ntobe')) and
       (not TargetIsEspClass) then
      needsBuiltin := True;
    { Bare `Move(...)` / `FillChar(...)`: System memory primitives live in the
      builtin unit (FPC keeps them in System, no `uses` needed). Pull the unit
      so they resolve; a user routine of the same name shadows at the call
      site. ESP can't compile builtin. }
    if (Tokens[i].Kind = tkIdent) and (i + 1 < TokCount) and
       (Tokens[i + 1].Kind = tkLParen) and
       (TokenCaseEqual(i, 'assert') or
        TokenCaseEqual(i, 'move') or TokenCaseEqual(i, 'fillchar') or
        TokenCaseEqual(i, 'fillbyte') or TokenCaseEqual(i, 'filldword') or
        TokenCaseEqual(i, 'fillword') or TokenCaseEqual(i, 'fillqword') or
        TokenCaseEqual(i, 'comparebyte') or TokenCaseEqual(i, 'comparechar') or
        { The rest of the Index/Compare family, at the widths FPC's System
          declares them. `comparebyte` was here alone and the other six were
          NOT, which is a half-wired door: the declarations existed in
          builtin.pas and the names still answered `undefined variable`,
          because nothing dragged the unit in. It hides especially well --
          any program that also calls one of the names ALREADY on this list
          pulls the unit and makes the missing ones resolve for free, so a
          test exercising the whole family at once passes while every one of
          these six is unreachable on its own. `TFPList.IndexOf`
          (fpc cclasses.pas:885) picks IndexDWord or IndexQWord by pointer
          width under a {$if}, so both arms must resolve for either to
          compile. test_p_index_and_compare_family.pas deliberately names
          none of the pre-existing entries, so reverting this hunk fails it. }
        TokenCaseEqual(i, 'indexbyte') or TokenCaseEqual(i, 'indexword') or
        TokenCaseEqual(i, 'indexdword') or TokenCaseEqual(i, 'indexqword') or
        TokenCaseEqual(i, 'compareword') or TokenCaseEqual(i, 'comparedword') or
        { …and Prefetch, which is a System memory primitive of the same family:
          FPC declares it in systemh.inc as an internproc and its own compiler
          sources call it bare. Ours is a real (empty) procedure, so the unit has
          to be present for the name to resolve at all -- a builtin that is
          declared and never dragged in is `undefined variable`, which is what
          this scan exists to prevent. Call-shaped, so a variable named
          `prefetch` does not pull the unit in. }
        TokenCaseEqual(i, 'prefetch')) and
       (not TargetIsEspClass) then
      needsBuiltin := True;
    { FPC System surface living in builtin as plain Pascal: the PRNG
      (Random/Randomize/RandSeed) plus HexStr/RunError/UniqueString. Call-shaped
      names require the '(' (a variable named random must not drag the unit
      in); randseed/randomize are legitimately bare (RandSeed := 17;
      Randomize;). A user declaration of the same name shadows at the use
      site, leaving the unit's version unused. ESP can't compile builtin. }
    if (Tokens[i].Kind = tkIdent) and
       (((i + 1 < TokCount) and (Tokens[i + 1].Kind = tkLParen) and
         (TokenCaseEqual(i, 'random') or TokenCaseEqual(i, 'hexstr') or
          TokenCaseEqual(i, 'octstr') or TokenCaseEqual(i, 'binstr') or
          { FPC System bit scan — one name per width, so eight names. Only the
            call form: `bsfbyte` is not a plausible variable, but the '(' rule
            is the one every other name here follows. }
          TokenCaseEqual(i, 'bsfbyte') or TokenCaseEqual(i, 'bsrbyte') or
          TokenCaseEqual(i, 'bsfword') or TokenCaseEqual(i, 'bsrword') or
          TokenCaseEqual(i, 'bsfdword') or TokenCaseEqual(i, 'bsrdword') or
          TokenCaseEqual(i, 'bsfqword') or TokenCaseEqual(i, 'bsrqword') or
          { FPC System names we had only in SysUtils, so a no-uses program could
            not reach them at all -- task-b-nineteen-sysutils-names-that-fpc-keeps-in-system.
            Declared in builtin and MOVED out of sysutils, so there is one copy;
            any `uses` clause already pulls this unit, which is why existing
            code is unaffected. }
          TokenCaseEqual(i, 'dynarraysize') or
          TokenCaseEqual(i, 'allocmem') or TokenCaseEqual(i, 'setstring') or
          TokenCaseEqual(i, 'utf8decode') or TokenCaseEqual(i, 'utf8encode') or
          TokenCaseEqual(i, 'runerror') or TokenCaseEqual(i, 'uniquestring') or
          { ...and StringOfChar, declared in builtin with its sysutils copy
            KEPT for the pinned lib/rtl build (see its declaration). }
          TokenCaseEqual(i, 'stringofchar') or
          TokenCaseEqual(i, 'rolbyte') or TokenCaseEqual(i, 'rorbyte') or
          TokenCaseEqual(i, 'rolword') or TokenCaseEqual(i, 'rorword') or
          TokenCaseEqual(i, 'popcnt') or TokenCaseEqual(i, 'indexchar') or
          TokenCaseEqual(i, 'getmemory') or TokenCaseEqual(i, 'freememory') or
          TokenCaseEqual(i, 'strpas') or TokenCaseEqual(i, 'space') or
          TokenCaseEqual(i, 'lo') or TokenCaseEqual(i, 'hi') or
          TokenCaseEqual(i, 'swap'))) or
        { sLineBreak is the one BARE name of that group: FPC declares it as a
          const and our spelling is a paramless function, so it is written
          without parentheses and the call-shaped rule cannot see it. Same
          exception randseed/randomize already are. }
        TokenCaseEqual(i, 'slinebreak') or TokenCaseEqual(i, 'exitproc') or
        TokenCaseEqual(i, 'directoryseparator') or TokenCaseEqual(i, 'pathseparator') or
        TokenCaseEqual(i, 'stdinputhandle') or TokenCaseEqual(i, 'stdoutputhandle') or
        TokenCaseEqual(i, 'stderrorhandle') or TokenCaseEqual(i, 'unusedhandle') or
        TokenCaseEqual(i, 'randseed') or TokenCaseEqual(i, 'randomize') or
        { the bare 0..1 `Random`, as an operand: not a declaration of the name
          or a store into it. A variable so named costs the unit, no more. }
        (TokenCaseEqual(i, 'random') and (i > 0) and (i + 1 < TokCount) and
         (Tokens[i - 1].Kind in [tkAssign, tkLParen, tkPlus, tkMinus, tkStar, tkSlash,
                                 tkLt, tkGt, tkLe, tkGe, tkComma]) and
         not (Tokens[i + 1].Kind in [tkColon, tkDot, tkLBrack]))) and
       (not TargetIsEspClass) then
      needsBuiltin := True;
    { Variant use needs VariantToStr (in builtin) for variant writes — on
      x86-64. Cross targets serve variants from builtinheap (PXXVar* helpers)
      and cannot compile the full builtin unit yet. }
    if (Tokens[i].Kind = tkIdent) and TokenCaseEqual(i, 'Variant') and
       (TargetArch = TARGET_X86_64) then
      needsBuiltin := True;
    if (Tokens[i].Kind = tkUses) and (not TargetIsEspClass) then
      needsBuiltin := True;
    { A PChar/PAnsiChar in scope may be converted to string — implicitly in a
      `string` assignment or string-param call, or explicitly via string(pc).
      Both lower to the PCharToString helper (in builtin). Pull the unit so the
      helper resolves in a standalone program. Gated by `not NoDefaultRtl` so the
      compiler's own PXX_NODEFAULTRTL self-build (uses PChar heavily, ships its own
      builtins) never drags in builtin.pas. ESP can't compile builtin. }
    if (not NoDefaultRtl) and (Tokens[i].Kind = tkIdent) and
       (TokenCaseEqual(i, 'pchar') or TokenCaseEqual(i, 'pansichar')) and
       (not TargetIsEspClass) then
      needsBuiltin := True;
    { …and the same rule for a static `array of Char`, which IS a string in both
      directions and lowers to __pxxCharArrayToStr / __pxxStrToCharArray (also
      in builtin). Keyed on the token PAIR `of` + `char` so it fires for
      `array[0..7] of Char` and `array of Char` and nothing else — `char` alone
      appears in almost every program and would drag builtin.pas into all of
      them. bug-p-a-char-array-is-not-a-string-in-any-direction }
    if (not NoDefaultRtl) and (Tokens[i].Kind = tkOf) and (i + 1 < TokCount) and
       (Tokens[i + 1].Kind = tkChar_T) and (not TargetIsEspClass) then
      needsBuiltin := True;
    Inc(i);
  end;

  { The entry stub: save the initial sp, then jump to the main body. Its six
    per-arch arms used to be spelled out right here, in the Pascal driver only
    — which is why every other frontend open-coded the x86-64 one and nothing
    else, and a NilPy arm32 binary began with x86-64 bytes. Same move as
    EmitIoLockStubsForTarget below, for the same reason.
    False = no mmap heap arena: the Pascal model grows the break lazily in
    builtinheap. bug-a-nilpy-on-cross-targets-four-remaining-walls }
  EmitProgramEntryForTarget(False, jmpPatch);
  { The emitted AnsiString runtime is x86-64 machine code; i386 string IR ops
    call the builtinheap Pascal helpers directly instead, so skip the shim
    emission there (its AnsiStr*Addr labels stay 0 and are never referenced). }
  { The heap lock's contended path and its deadlock diagnosis. BEFORE the
    AnsiString runtime below, which emits five heap-lock acquires of its own;
    an acquire emitted while HeapLockSlowAddr is 0 takes the undiagnosed
    fallback. See EmitHeapLockSlowStub on why this is a per-driver call. }
  if ThreadSafeMode and (TargetArch = TARGET_X86_64) then EmitHeapLockSlowStub;
  { EVERY AMBIENT UNIT, NOT JUST needsAnsiRuntime. This is the one site that
    can ask the whole question: every ambient-unit flag is settled by here
    (the latest, needsEntropy, at ~1770), while needHeapUnit is computed far
    above and cannot see the late ones. Those units -- textfile, builtinwide,
    builtin, promocore, math, palthreadobj -- are Pascal written over managed
    strings, so pulling one without this call leaves a call to address 0
    inside code the programmer never wrote.

    Measured 2026-09-22, each refusing at lib/rtl/textfile.pas:1344 before
    this list existed: `var p: PChar`, `var c: WideChar`, `var s: set of Char`,
    and test_external_proc_addr_callable.pas. The trigger is never the string
    type the scan looks for -- it is a unit arriving behind it -- which is why
    the answer is a flag set here and not more names in the pre-scan. }
  if (needsAnsiRuntime or needHeapUnit or needsBuiltin or needsTextfile or
      needsMath or needsThreads or needsWide or needsCritSect or needsSysNames or needsPromoInt or needsEntropy)
     and (TargetArch = TARGET_X86_64) then EmitAnsiStringRuntime;
  { Integer div-by-zero abort stub (Runtime error 200): referenced by div/mod
    sites that have no builtinheap PXXDivZero to call. Emitted only when the
    pre-scan saw a div/mod token (feature-opt-div0-stub-on-use) — division-free
    programs carry neither the stub nor its message string. The STUB stays
    x86-64 only: it is emitted machine code, and the other backends now emit the
    check too but call builtinheap's PXXDivZero directly, skipping the check
    when that unit is absent rather than calling a stub they cannot emit
    (bug-a-the-div-by-zero-check-is-emitted-on-x86-64-only). }
  { needsHeap keeps the stub: builtinheap's OWN div sites compile before its
    PXXDivZero is registered (FindProc misses mid-unit) and fall back to the
    stub. C mode likewise (C tokens carry no tkDiv; C '%'/'/' emit checks).
    The trim targets exactly the unit-free division-free Pascal program. }
  if (TargetArch = TARGET_X86_64) and (needsDivStub or needsHeap or CProgramMode) then
    EmitDiv0Stub;
  { The one "finish the runtime" step: signal runtime (restorer / dispatch /
    sethook / install stubs; --no-signals opts out) plus the --threadsafe I/O
    lock stubs. Both used to be spelled out here, in the Pascal driver only,
    which is precisely why the other eight frontends shipped without either. }
  EmitProgramRuntimeStubsForTarget;
  { --fpc-float-errors decoder stub (feature-float-exception-mask-control):
    emitted next to the signal runtime because it IS a signal hook. }
  if FpcFloatErrors then
  begin
    if TargetArch <> TARGET_X86_64 then
      Error('--fpc-float-errors is x86-64 only: the float-exception mask has no '
            + 'portable mechanism (feature-float-exception-mask-control)');
    if NoSignals then
      Error('--fpc-float-errors needs the signal runtime; it is the SIGFPE hook '
            + 'that turns the trap into a runtime error (drop --no-signals)');
    EmitFpcFloatErrStub;
  end;
  { --fpc-mem-errors decoder stub: same placement and same reason — it IS a
    signal hook. bug-a-a-memory-fault-is-a-raw-sigsegv-not-runtime-error-216 }
  if FpcMemErrors then
  begin
    if TargetArch <> TARGET_X86_64 then
      Error('--fpc-mem-errors is x86-64 only so far: the si_code/si_addr parking '
            + 'the decoder reads is the SA_SIGINFO dispatch, which the other '
            + 'signal runtimes shape differently');
    if NoSignals then
      Error('--fpc-mem-errors needs the signal runtime; it is the SIGSEGV/SIGBUS '
            + 'hook that turns the fault into a runtime error (drop --no-signals)');
    EmitFpcMemErrStub;
  end;
  if hasExceptions then EnableExceptionRuntime;
  if hasCoroutine then EnableCoroutineRuntime;

  { Compile the runtime units before user declarations, so their proc bodies
    land in the proc region after the entry jump and are resolvable. builtinheap
    (allocator + PXXStr*) first, then the Str/Val/Variant conversions. }
  { The ESP-class targets have no FPU codegen: every float op lowers to the
    __pxx_* soft-float kernels. Pull the softfloat unit implicitly (like
    builtinheap) so hosted riscv32 programs with floats (sysutils pulls float
    code) do not each need a manual `uses softfloat`. FIRST — the builtinheap/
    builtin float bodies compile against the kernels. }
  { arm32 has hardware VFP, but its double->int convert is 32-bit only; a 64-bit
    Trunc/Round of a large double routes to the soft-float __pxx_d2i64 kernel
    (mirrors the C-frontend pull in cparser), so arm32 pulls softfloat too. }
  { No-FPU targets that DO have an RTL pull softfloat wholesale: every float op
    is a __pxx_* kernel and the RTL's own bodies (builtinheap's variant/float
    formatting, builtin's conversions) compile against them, so on-demand is not
    enough — the demand comes from the UNIT, not from the user's tokens.
    xtensa under the IDF profile joined this set on 2026-08-27: it was absent
    entirely, because the predicate predated xtensa having a non-bare profile at
    all. arm32 is here for a narrower reason — hardware VFP, but its double->int
    convert is 32-bit only, so a 64-bit Trunc/Round routes to __pxx_d2i64.
    ESP-class BARE stays on the token scan below: no RTL, and softfloat is
    ~54-64KB of flash that a float-free MCU program must not pay.
    feature-a-complete-the-builtin-unit-on-the-esp-class-targets }
  if (((((TargetArch = TARGET_RISCV32) or (TargetArch = TARGET_XTENSA)) and (not EspBareBoot)) or
       (TargetArch = TARGET_ARM32)) and
      (needHeapUnit or needsBuiltin)) or
     { ESP-class bare: on demand, from the token scan above — see there. }
     needsSoftFloat then
    ParseUsesUnitAmbient('softfloat');
  { `Assert` on the ESP-class BARE profile — see the token scan above for why
    this exists and why it is gated on EspBareBoot rather than TargetIsEspClass.
    ON DEMAND, so a bare program with no assertion in it pays nothing; the unit
    is one procedure over AnsiString + WriteLn + Halt, all of which bare already
    has. TARGET-GATED and never ambient, for the reason the wasibackend
    injection below records: an ambient unit is parsed by every compiler on
    every target, the older pinned one included. }
  if needsEspAssert then ParseUsesUnitAmbient('espassert');
  { The promotable-int runtime is written in ordinary Pascal over managed
    strings and bignum, so it needs the heap allocator and the Str/Val
    conversions regardless of what the user program itself uses. }
  if needsPromoInt then
  begin
    needHeapUnit := True;
    needsBuiltin := True;
  end;
  { …and the SAME IS TRUE OF `builtin`, for the same reason and one flag over.
    The block above is `needsPromoInt`; this is its sibling, and the sibling is
    the one that stayed broken — which is what normalise-dont-special-case.md
    means by fixing one arm of a double case. compiler/builtin/builtin.pas is
    ordinary Pascal over managed strings (its float formatting assigns string
    literals: `digs := '00000000000000000'` beside PxxSciDigits17), so pulling
    it without builtinheap leaves PXXStrFromLit forward-declared and never
    defined.

    IT MUST BE HERE AND NOT A NAME IN THE PRE-SCAN. The registration block far
    above says in its own words that "a flag decided after this line -- the
    later needsBuiltin rows -- cannot be repaired here and has to be caught as
    EVIDENCE in DetectPascalRuntimeNeeds instead". That is true of needHeapUnit
    AT THAT LINE and it is not the only place the question can be asked: by
    HERE every needsBuiltin row has run, so the flag is simply known, exactly
    as needsPromoInt is known immediately above.

    MEASURED 2026-09-22 (frankb-8e), against the evidence-scan compiler and on
    the TYPES whose only crime is being declarable. Each built a binary before
    the scan landed, each refused after it, each builds again with this line:

      var v: WideChar   -> unresolved forward: PXXStrFromLit (builtin.pas)
      var v: PChar      -> unresolved forward: PXXStrFromLit (builtin.pas)
      var v: UCS4Char   -> unresolved forward: PXXStrFromLit (builtin.pas)

    NOT the textfile.pas:1344 family the clause at the emission site already
    covers -- a different unit, a different symbol, and it survives that fix.
    The control that says so is `var v: PWideChar`, `var f: Text` and
    `var v: PromoInt`, which build at 158 / 592 / 689 procs either way: those
    reach builtinheap by a route this line does not touch.

    AND IT IS ONE CONDITION AND NOT THREE, WHICH IS THE WHOLE POINT. I wrote
    `if needsBuiltin then` first, and then did what normalise-dont-special-case
    asks and grepped for the sibling before closing. There were two more, both
    named in the registration block's own comment as flags decided too late for
    it, and both failing the same way for the same reason:

      if __pxxHwRandom64(v)      -> unresolved forward: PXXStrFromLit (builtinentropy)
      Assert, --esp-profile=bare -> unresolved forward: PXXStrDecRef  (espassert, xtensa AND riscv32)

    A DIFFERENT SYMBOL IN THE THIRD CASE, which is why a grep for the symbol
    would have found two of three and read as complete.

    NEGATIVE CONTROL, RUN RATHER THAN ASSERTED: narrowing this back to
    `if needsBuiltin then` and rebuilding makes the entropy row and BOTH
    espassert rows fail again with the symbols above, while `var v: WideChar`
    keeps building at 592 procs -- so the two extra arms are each load-bearing
    on their own and are not padding. The narrowed build reproduced the earlier
    needsBuiltin-only binary sha EXACTLY (e36d1600de4c) and restoring
    reproduced 8b2a3da93d27, so the control measured the same tree and not
    merely a similar one.

    A NOTE ON THE ENTROPY PROBE, because the first one lied in the safe
    direction: `v := __pxxhwrandom64` is not a valid program -- the intrinsic
    is `function __pxxHwRandom64(var v: UInt64): Boolean`. The bad spelling
    still set needsEntropy (the trigger is a TOKEN match, which is why the
    defect showed at all) and still reproduced PXXStrFromLit, but after the fix
    it failed with `undefined variable` instead of building, which would have
    read as the fix not working. Both spellings are recorded so the next reader
    does not re-derive that. The invariant is not
    about any symbol: an ambient unit that is Pascal over managed strings needs
    builtinheap's bodies, full stop. So this deliberately mirrors the emission
    condition below, because the two questions are the same question asked of
    the same set, and letting them drift apart is how this got three arms in
    the first place.

    THE ONE FLAG THE TWO LISTS DO NOT SHARE IS needsEspAssert, AND THAT
    ASYMMETRY IS CORRECT RATHER THAN AN OVERSIGHT -- I checked the emission
    list rather than assuming it matched, having just been caught asserting
    exactly such a supporting clause unmeasured. The emission is guarded by
    `TargetArch = TARGET_X86_64`; espassert is pulled only under EspBareBoot,
    i.e. xtensa/riscv32, so it can never be the flag that decides the x86-64
    emission. It has to be HERE because the unit pull has no such guard, and
    the measured failure is on both ESP targets.

    FOUR OF THE NINE FLAGS ARE REDUNDANT TODAY AND ARE KEPT ON PURPOSE.
    needsTextfile/needsMath/needsThreads/needsWide already force
    needsAnsiRuntime ~600 lines up, and needsAnsiRuntime already forces
    needHeapUnit on the line right after that, so today only needsBuiltin,
    needsPromoInt, needsEntropy and needsEspAssert can change this outcome.
    They are spelled out anyway because the redundancy is a property of those
    two EARLIER lines, not of this invariant: the moment someone narrows the
    1410 clause -- which is exactly the kind of tightening this ticket's whole
    direction invites -- the four stop being redundant, silently, and the
    failure lands here. Do not prune them back to the load-bearing four
    without checking what 1410 still does.

    IF YOU ADD AN AMBIENT UNIT, ADD ITS FLAG TO BOTH LINES unless it is
    target-gated away from one of them, and say which. The failure is
    loud (a build abort naming a PXXStr* symbol, never a wrong answer), which
    is the only reason this class is cheap to find. }
  if needsAnsiRuntime or needsBuiltin or needsTextfile or needsMath or
     needsThreads or needsWide or needsCritSect or needsSysNames or needsPromoInt or needsEntropy or
     needsEspAssert or needsStrFmt then
    needHeapUnit := True;
  if needHeapUnit then ParseUsesUnitAmbient('builtinheap');
  { …and the UTF-16 runtime on top of it, only when the token scan above found a
    program that can reach it. AFTER builtinheap, which it uses. Never on a bare
    ESP boot: its allocator is a 64 KiB static arena, which is not a plausible
    UTF-16 host, and that is the same trade builtinheap makes for its
    mmap-dependent bodies. feature-unicodestring-model }
  if needsWide and (not EspBareBoot) then ParseUsesUnitAmbient('builtinwide');
  { No EspBareBoot condition, deliberately: bare ESP is the profile this unit
    exists to reach. bug-a-the-hw-entropy-intrinsics-are-unreachable-on-every-esp-target }
  if needsEntropy then ParseUsesUnitAmbient('builtinentropy');
  { The WASI file core, on wasm32 ONLY. `sysopen`/`sysread`/`syswrite` are
    intrinsics that every native backend emits as a raw `syscall` instruction
    inline — which is precisely why a program using them needs no RTL. wasm has
    no syscall instruction, so the wasm backend emits a CALL instead, and this
    is the unit it calls. See compiler/builtin/wasibackend.pas for why the
    logic lives in builtin/ and not in the PAL.

    TARGET-GATED, never ambient. builtinheap above is injected for every
    program on every target, by every compiler INCLUDING the older pinned one
    other lanes build with; a wasm-only unit made ambient the same way would be
    parsed by all of them, and a construct one of them could not read would
    break targets that have nothing to do with wasm. Same shape as
    `if cWantsSoftFloat then ParseUsesUnitAmbient('softfloat')`
    (cparser.inc:9778). Idempotent via the CompiledUnits guard, so an explicit
    `uses wasibackend` is harmless.

    ON DEMAND within that gate, from the token scan above, for the same reason
    `math` and `softfloat` are: the unit's preopen scan calls fd_prestat_get /
    fd_prestat_dir_name, and a wasm import is STATIC -- present in the module
    whether or not it is ever reached. Injecting unconditionally therefore made
    every wasm32 module, including one that touches no file at all, refuse to
    instantiate on a host that had not wired those two functions up. Measured:
    it broke 20 of the slices in test/wasm, each with `LinkError: function
    import requires a callable`. Demand here is exact rather than heuristic --
    an intrinsic is a TOKEN, so its presence is not a guess the way `pi` or a
    `/` is -- and no library unit calls the sys* family (only the compiler's own
    PxxEnvLoad and elfwriter do), so a miss through a unit is not reachable. }
  if needsWasiFile then ParseUsesUnitAmbient('wasibackend');
  { --os=freebsd: the Linux-ABI translator every kernel entry is routed to.
    Target-gated like wasibackend, for the same reason: an ambient unit would
    be parsed by every lane's pinned compiler. feature-port-freebsd-native }
  if KernelTranslated then   { the --os refusals in compiler.pas bound the CPUs }
    ParseUsesUnitAmbient(KernelAbiUnit);
  { BEFORE `builtin`, which `uses` it. Pulled for needsBuiltin as well as for
    the bare flag, so the formatters are always a DIRECT program-level unit on
    every target rather than reached transitively through builtin -- the parser's
    Str lowering resolves them by FindProc, and I did not want the non-bare path
    to depend on whether a used unit's interface re-exports. That is measurable
    and it is measured (the containment control compiles every non-float Str arm
    on x86-64 and compares against the pre-split binary), but making it
    structural costs nothing and removes the question. }
  if needsBuiltin or needsStrFmt then ParseUsesUnitAmbient('strfmt');
  if needsBuiltin then ParseUsesUnitAmbient('builtin');
  { …and the System-unit GENERIC types, on the same terms. Injected AFTER
    builtin so a program that needs both keeps the existing order. }
  if needsSysGenerics then
  begin
    ParseUsesUnitAmbient('sysgenerics');
    { AND THE DESUGAR, WHICH IS WHAT AN AMBIENT LOAD DOES NOT GET FOR FREE.
      Registering the template is only half of importing one: a USE of it --
      Delphi's bare `TArray<T>` and objfpc's inline `specialize TArray<T>` alike
      -- is rewritten into an alias declaration by DelphiRewriteGenericUses, and
      the sweep that runs it over an IMPORTED template is called from the end of
      ParseUsesClause, which an ambient injection never enters.

      MEASURED, because the failure looks nothing like the cause: with the
      injection alone, a probe here printed `tmplcount=1 find=0` -- the template
      registered and NAMEABLE -- while the same compile then answered `unknown
      type: TArray` two lines later. An explicit `uses sysgenerics` worked, which
      is what isolated the missing call rather than the missing template. }
    DesugarImportedDelphiGenericUses;
  end;
  { the TYPE is spelled PromoInt; the UNIT implementing it is promocore — see
    the note at the top of compiler/builtin/promocore.pas for why they differ }
  if needsPromoInt then ParseUsesUnitAmbient('promocore');
  { Implicit text-file unit (classic `Text`/Assign/Reset/... surface), loaded
    like an explicit `uses textfile` would be — before user declarations, so the
    Text record + its procedures resolve and proc-local `var f: Text` gets normal
    managed-field zero-init. }
  if needsTextfile then ParseUsesUnitAmbient('textfile');
  if needsMath then ParseUsesUnitAmbient('math');
  if needsFloatRec then ParseUsesUnitAmbient('floatrec');
  if needsThreads then ParseUsesUnitAmbient('palthreadobj');
  if needsCritSect then ParseUsesUnitAmbient('critsect');
  if needsSysNames then ParseUsesUnitAmbient('sysnames');
  FixupTVarRecLayout;
  DbgGlobalScopeBase := SymCount;  { -g: program globals are declared past here }

  { ===== Declaration pre-scan (pass 1) =====
    Walk the program's top-level declarations registering every routine's header
    (signature), and parsing types/consts/vars/uses for real, but SKIPPING the
    routine bodies — recording each subroutine's token span. After this pass the
    whole section is visible, so a routine may call any other regardless of
    source order and mutual recursion needs no `forward`. Generic/operator/
    specialize/label declarations are handled in full here (not body-deferred);
    they keep their existing source-order visibility. }
  PreScanPass := True;
  DeclItemCount := 0;
  LiftedScopeProc := -1;   { 0 is a real proc index; never leave this to BSS }
  doneDecls := False;
  NoteProgramStart;
  while not doneDecls do
    case CurTok.Kind of
      tkUses:
      begin
        ProgOwnSym := 0;
        ParseUsesClause;
        NoteProgramStart;
      end;
      tkVar:      ParseVarSection;
      tkConst:    ParseConstSection(-1, 0, False);
      tkType:     ParseTypeSection;
      tkClass,
      tkProcedure,
      tkFunction:
      if IsGenericRoutineHeaderAhead then
        { `function Add<T>(...)` -- the mode-Delphi spelling of the `generic`
          arm further down. Same parser, same pre-scan clearing, and it is here
          rather than in the tkIdent arm only because the Delphi surface has no
          keyword to dispatch on.
          feature-p-generic-routines-in-a-class-body-and-in-delphi-spelling }
        begin PreScanPass := False; ParseGenericFunctionDef; PreScanPass := True; end
      else if (CurTok.Kind = tkClass) and (TokPos < TokCount) and
         (Tokens[TokPos].Kind = tkIdent) and TokenCaseEqual(TokPos, 'operator') then
      begin
        { `class operator TPt.+ (const a, b: TPt): TPt;` — an advanced-record operator
          DEFINITION. Like a plain `operator` definition it emits its body in place and
          rewrites the token stream, so it is parsed in full during the pre-scan rather than
          body-deferred (bug-unit-operator-def-silently-skipped). }
        PreScanPass := False;
        ParseOperatorDef;
        PreScanPass := True;
      end
      else
      begin
        if DeclItemCount >= MAX_DECL_ITEMS then Error('too many top-level declarations');
        DeclItemStart[DeclItemCount] := TokPos - 1;
        DeclItemOwnerProc[DeclItemCount] := -1;
        ParseSubroutine;
        if not GenericMethodBuffered then
        begin
          DeclItemEnd[DeclItemCount] := TokPos - 1;
          Inc(DeclItemCount);
        end;
      end;
      tkIdent:
        { generic / specialize / operator definitions emit their body in place
          (and rewrite the token stream), so they are parsed in full during the
          pre-scan pass — not body-deferred — by clearing PreScanPass around
          them. They are not recorded for the body pass. }
        if CaseEqual(CurTok.SVal, 'generic') then
        begin PreScanPass := False; ParseGenericFunctionDef; PreScanPass := True; end
        else if CaseEqual(CurTok.SVal, 'specialize') then
        begin PreScanPass := False; ParseTopLevelSpecialize; PreScanPass := True; end
        else if CaseEqual(CurTok.SVal, 'operator') then
        begin PreScanPass := False; ParseOperatorDef; PreScanPass := True; end
        else if CaseEqual(CurTok.SVal, 'constructor') or CaseEqual(CurTok.SVal, 'destructor') then
        begin
          if DeclItemCount >= MAX_DECL_ITEMS then Error('too many top-level declarations');
          DeclItemStart[DeclItemCount] := TokPos - 1;
          DeclItemOwnerProc[DeclItemCount] := -1;
          ParseSubroutine;
          if not GenericMethodBuffered then
          begin
            DeclItemEnd[DeclItemCount] := TokPos - 1;
            Inc(DeclItemCount);
          end;
        end
        else if CaseEqual(CurTok.SVal, 'threadvar') then
          { a section keyword the lexer has no token for, exactly like
            `resourcestring` and `label` below it. Program and unit level only --
            see ParseThreadVarSection.
            feature-p-threadvar-is-not-supported-at-any-scope }
          ParseThreadVarSection
        else if CaseEqual(CurTok.SVal, 'resourcestring') then
          ParseConstSection(-1, 0, True)   { real storage: see the section parser }
        else if CaseEqual(CurTok.SVal, 'label') then
          ParseLabelSection
        else if CaseEqual(CurTok.SVal, 'exports') then
          ParseExportsClause
        else
          doneDecls := True;
      else
        doneDecls := True;
    end;
  PreScanPass := False;
  { The root methods' bodies come from the `builtin` unit, so TObject's rows can
    only be minted once every `uses` has been processed — which is the end of
    pass 1, not the ambient-unit block above. Before pass 2, so a body's
    `o.Equals(x)` on a static TObject sees the member.
    feature-a-tobject-root-method-vmt-slots }
  EnsureTObjectRootMethods;
  { Every generic-ROUTINE specialization body queued during pass 1, spliced HERE
    rather than at the template's own position -- this is the first token at
    which every top-level type of the program is declared, which is exactly what
    the concrete body needs and what the old splice position could not give it.
    Before afterDeclTok is read, so the `begin` this records is the one after the
    splice. See FlushPendingFuncSpecializations.
    bug-p-an-imported-generic-routine-is-spliced-before-the-programs-own-type-section }
  FlushPendingFuncSpecializations;
  afterDeclTok := TokPos - 1;   { the program-body `begin` (re-read after pass 2) }

  { ===== Body pass (pass 2) =====
    Re-parse each recorded subroutine, now with the whole section visible, to emit
    its body (the header pass left it as a forward; this completes it). Spans are
    replayed in source order so body code lands in its original relative order. }
  Pass2BodyTok := afterDeclTok;
  Pass2Active  := True;
  i := 0;
  while i < DeclItemCount do   { not a fixed `for`: a lifted nested routine appends fresh items mid-loop }
  begin
    TokPos := DeclItemStart[i];
    { A lifted nested routine's HEADER is read here with CurProc = -1, so the
      scope it was written in has to be handed to the walkers explicitly or its
      parameter types resolve globally. Cleared straight after: it must not
      outlive the one item it belongs to. }
    LiftedScopeCi := DeclItemOwnerCi[i];
    LiftedScopeProc := DeclItemOwnerProc[i];
    Next;
    ParseSubroutine;
    LiftedScopeProc := -1;
    Inc(i);
  end;
  Pass2Active := False;
  ValidateExports;   { after pass 2, not after pass 1 — see the routine }
  TokPos := Pass2BodyTok;
  Next;

  { Patch jmp to point here (start of main body) }
  PatchProgramEntryJump(jmpPatch);

  { The VECBASE write is the first thing the main body does, so an exception
    the program itself raises is handled. The TABLE it points at is appended
    after DCE (compiler.pas), because only then is its address final.

    Only the Pascal driver calls this, and that is correct rather than the
    ninth-copy mistake EmitIoLockStubsForTarget documents: `interrupt;` is a
    Pascal directive, so no other frontend can set ProcIsInterrupt and there is
    nothing for them to install. The day one of them gains the directive is the
    day it needs this line. }
  EmitBareVectorInstallForTarget;

  { Default signal install (SIGINT/SIGTERM) — six arch arms, lifted into
    EmitDefaultSignalInstallForTarget so the other frontends get it too.
    bug-a-only-the-pascal-driver-emits-the-signal-runtime }
  EmitDefaultSignalInstallForTarget;
  { --fpc-float-errors: hook SIGFPE, then UNMASK what FPC unmasks. In that
    order — the hook must be installed before the first trap can fire, and the
    mask write is the thing that makes traps possible at all.

    The mask value is FPC's own, measured with GetExceptionMask under FPC 3.x
    rather than assumed: masked = {exDenormalized, exUnderflow, exPrecision}
    = bits 1|4|5 = 50, i.e. invalid / zero-divide / overflow UNMASKED. }
  { --fpc-mem-errors: hook SIGSEGV and SIGBUS. SigSetHook falls through into
    SigInstall, so one call per signal both records the hook and registers the
    dispatch handler — and the dispatch handler is what parks si_code/si_addr
    the decoder reads. }
  if FpcMemErrors then
  begin
    EmitAsmX64(['mov edi, 11']);                      { SIGSEGV }
    EmitCodeAbsToRdx(FpcMemErrStubAddr);
    EmitAsmX64(['mov rsi, rdx']);
    IREmitCodeCall(SigSetHookAddr);
    EmitAsmX64(['mov edi, 7']);                       { SIGBUS }
    EmitCodeAbsToRdx(FpcMemErrStubAddr);
    EmitAsmX64(['mov rsi, rdx']);
    IREmitCodeCall(SigSetHookAddr);
  end;
  if FpcFloatErrors then
  begin
    EmitAsmX64(['mov edi, 8']);                       { SIGFPE }
    EmitCodeAbsToRdx(FpcFloatErrStubAddr);
    EmitAsmX64(['mov rsi, rdx']);
    IREmitCodeCall(SigSetHookAddr);
    { Raw bytes, like IR_FPU_MASK's emitter: the text assembler has no
      stmxcsr/ldmxcsr. 50 shl 7 = $1900 = the FPC mask in MXCSR position. }
    EmitB($0F); EmitB($AE); EmitB($5C); EmitB($24); EmitB($F8);   { stmxcsr [rsp-8] }
    EmitAsmX64(['mov eax, [rsp-8]']);
    EmitB($25); EmitB($7F); EmitB($E0); EmitB($FF); EmitB($FF);   { and eax, ~$1F80 }
    EmitB($0D); EmitB($00); EmitB($19); EmitB($00); EmitB($00);   { or eax, $1900 }
    EmitAsmX64(['mov [rsp-8], eax']);
    EmitB($0F); EmitB($AE); EmitB($54); EmitB($24); EmitB($F8);   { ldmxcsr [rsp-8] }
  end;

  { Constant global/class initializers FIRST — before any user code runs.

    They are CONSTANTS: a `const` array's contents cannot depend on anything a unit's
    initialization section does, but the reverse is emphatically not true. fpjson's
    initialization section reads a class const (`FElementSep := ElementSeps[FCompressedJSON]`)
    and, with the old order, read it while it was still all zeros — so every JSON document it
    formatted came out with no separators, no braces and no colons. Silently: the structure
    was right, the punctuation was simply absent.

    Emitting the initializers first is also just what the words mean. A constant that does not
    hold its value until after the program has started running is not a constant. }
  CompilePendingGlobalInits;

  { ...then unit initialization sections, in dependency order (a used unit is fully parsed —
    and its init proc registered — before the using unit). This is where e.g. the LCL `Forms`
    unit creates Application. }
  for i := 0 to InitProcCount - 1 do
    EmitCallProc(InitProcs[i]);
  { wasm32 drops those bytes: its `main` calls the body's chunks, so it is told
    WHERE the calls belong -- after the global initialisers' chunks, before the
    first statement's -- and WasmEmitMainWrapper makes them there. }
  if TargetArch = TARGET_WASM32 then
  begin
    WasmUnitInitSet := True;
    WasmUnitInitAt := WasmMainChunkCount;
  end;

  { A LIBRARY'S STATEMENT PART IS OPTIONAL, AND A PROGRAM'S IS NOT. Measured
    against fpc 3.2.2, not assumed from symmetry: `library l; ... exports F;
    end.` compiles, and `program p; end.` is REFUSED. A library with nothing to
    initialise is the common shape — the export surface is the point of the
    file — so demanding `begin end.` was an acceptance gap, never a wrong
    answer, and `docs/reference/objects.md` had to tell readers to write it.

    Guarded on IsLibrary rather than on "no begin follows", which would have
    silently accepted the program form fpc rejects. The `end.` below is
    unchanged: it terminates the file either way.
    compat-p-a-library-still-requires-a-begin-end-main-body }
  if IsLibrary and (CurTok.Kind <> tkBegin) then
  begin
    DbgMainBodyStart := CodeLen;
    DbgMainBodyEnd := CodeLen;   { -g: an empty main subprogram, not a missing one }
  end
  else
  begin
    { `end.` where the main block should start: the program's own block was
      already eaten as a ROUTINE's body. The usual cause is a header with no
      body (`procedure A;` without `forward;`, or a header an edit left behind):
      what follows parses as A's nested routines, then the main block as A's
      body. Say so, because `expected 'begin' before '.'` sends the reader to
      the last line, and an error inside the swallowed routines can point at
      a file the reader never wrote.
      bug-p-a-bodiless-procedure-declaration-is-accepted-and-swallows-the-next-routine }
    if (CurTok.Kind = tkDot) and (TokPos >= 2) and (Tokens[TokPos - 2].Kind = tkEnd) then
      Error('expected the main program''s begin, but this end. closes a routine''s body: ' +
            'a routine declared with no body (missing forward;, or a duplicated header) ' +
            'took the routines after it as nested ones and the main block as its own body');
    Expect(tkBegin, 'begin');
    DbgMainBodyStart := CodeLen;   { -g: program-body code range → main subprogram }
    ParseBlock;
    DbgMainBodyEnd := CodeLen;
  end;
  { -g: snapshot the program's own global vars (skGlobal past the runtime units)
    as children of the main-body subprogram. }
  if DebugInfo then
    for i := DbgGlobalScopeBase to SymCount - 1 do
      if Syms[i].Kind = skGlobal then DbgRecordVar(-1, i, True);
  Expect(tkEnd, 'end');
  Eat(tkDot);

  { ...and every `^T` whose T the PtrElemDepth hatch let through unresolved and
    that no unit already claimed. From 0: each used unit drained its own rows at
    its own `end.` (see DrainPendingPtrTargets), so what is left here is the
    program's, asked in the program's scope -- which is the only scope that can
    answer for them. }
  DrainPendingPtrTargets(0);

  { Verify all forward goto fixups were resolved }
  for i := GotoLabelBase to GotoLabelCount - 1 do
    if GotoLabelCodePos[i] = -1 then
    begin
      for j := 0 to GotoFixupCount - 1 do
        if TokSlicesMatch(GotoFixupNOff[j], GotoFixupNLen[j], GotoLabelNOff[i], GotoLabelNLen[i]) then
          Error('goto target label never placed: ' +
            GetTokenStrFromRaw(GotoLabelNOff[i], GotoLabelNLen[i]));
    end;

  EmitMainBodyIntfTempRelease;
  { Falling off the end of main is FPC's `Halt(ExitCode)`: run the unit
    finalization sections in REVERSE init order, then exit with whatever
    ExitCode holds AFTER them — a finalization is allowed to change it, and
    that is the whole erroru.pp idiom.

    Routed through the Pascal PXXExitProcess (`Halt(ExitCode)`) rather than a
    raw exit-syscall emission, because "terminate with the value of a global"
    would otherwise need a new emitter in each of six backends, while
    terminating with a computed VALUE is something the AN_HALT lowering already
    does on all of them. PXXExitProcess's own Halt calls the finalization
    runner, so the explicit call here would be redundant — it stays only for
    the build that has no builtinheap, where PXXExitProcess does not exist.
    The runner's run-once guard makes whichever path arrives first the only
    one. feature-pascal-exitcode-finalization-halt }
  { A LIBRARY-SHAPED OUTPUT TAKES THE LIBRARY TERMINAL, and an object is one.

    The `else` arm ends the program body with PXXExitProcess. That is right for
    a program and catastrophic for an object whose body is CALLED from
    .init_array: loading the host would terminate it during initialisation. The
    thunk emitter puts a `ret` where the body falls off instead -- the same
    discipline --shared already needed, for the same reason.

    TARGET-GATED, and this is not optional: the thunk prologue is raw machine
    code. --shared is x86-64-only so the call site never needed a guard;
    --emit-obj also accepts i386, xtensa and riscv32. x86-64 and i386 have a
    prologue and a writer that emits .init_array; xtensa and riscv32 have
    neither, and an ungated call site splices x86-64 bytes into their objects.

    The gate names the same set EmitSharedThunkPrologue implements, and that
    function REFUSES anything outside it rather than falling through -- so the
    two cannot drift apart silently, only loudly.
    bug-a-c-an-emit-obj-object-linked-into-a-non-pxx-program-never-runs-its-initialisers
    bug-a-an-i386-emit-obj-object-still-never-runs-its-initialisers }
  if EmitSharedMode or (EmitObjMode and
       ((TargetArch = TARGET_X86_64) or (TargetArch = TARGET_I386) or
        (TargetArch = TARGET_AARCH64))) then
    EmitInitFiniThunks
  else
  begin
    exitPi := FindProc('PXXExitProcess');
    if exitPi >= 0 then
      EmitCallProc(exitPi)
    else if (FiniProcCount > 0) or (FiniRunnerProc >= 0) then
      EmitCallProc(GetFiniRunnerProc);
    { wasm32 drops both calls above; its `main` runs the finalizers itself
      after the last chunk (WasmEmitMainWrapper). }
    if (TargetArch = TARGET_WASM32) and
       ((FiniProcCount > 0) or (FiniRunnerProc >= 0)) then
    begin
      WasmFiniRunner := GetFiniRunnerProc;
      WasmFiniRunnerSet := True;
    end;
    EmitIdfTaskEndCall;   { ESP-IDF, when PXXExitProcess is absent }
    EmitExit(0);   { unreachable once PXXExitProcess is in — it does not return }
  end;
  EmitFinalizerRunnerBody;
  FillRootVMTSlotDefaults;
  ApplyPublicAliases;
  ApplyCallFixups;
end;
