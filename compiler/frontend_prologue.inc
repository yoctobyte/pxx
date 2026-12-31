{ SPDX-License-Identifier: MPL-2.0 }

{ ===== One program-driver prologue and epilogue, instead of twelve copies =====

  Starting a program is a fixed checklist, and it is the SAME checklist for
  every language: allocate BSS_INITIAL_RSP -> entry stub -> the emitted
  AnsiString runtime -> div-by-zero stub -> signal runtime and --threadsafe I/O
  lock stubs -> System intrinsics -> (parse, lower) -> the finalizer runner body
  -> resolve forward calls. Twelve drivers performed it, and every one of them
  performed it by hand.

  The drift has a DIRECTION, which is what makes it worth deleting rather than
  auditing: a driver is missing whatever the Pascal driver gained most recently,
  because the Pascal driver is where new runtime support is written and the
  others are updated only when something breaks. So the count of missing steps
  grows with time, silently, and each one is found by a crash. Measured on the
  BASIC driver alone, six separate times:

    - --threadsafe I/O lock stubs   -> a call to code offset 0 (the ELF entry),
                                       which jumps back to main and hangs
    - the signal runtime            -> shipped with none at all
    - RegisterBuiltinTGuid/TObject  -> "unknown type: TGuid" reported inside a
                                       compiler builtin, against a program that
                                       mentions neither
    - the emitted AnsiString runtime-> the same offset-0 guard, one stub later
    - the shared ENTRY stub         -> thirteen bytes of x86-64 at the entry
                                       point of an aarch64 binary (SIGILL)
    - EmitFinalizerRunnerBody       -> a Halt-site call left pointing at nothing

  A driver that calls EmitProgramPrologue cannot forget a step, because there is
  no step for it to forget; and a new runtime stub family is added HERE and
  every frontend has it.

  Deliberately NOT a shared parser, lexer or parser helper -- see
  devdocs/dev/the-substrate-is-ast-and-ir-not-the-parser.md, which is about the
  SPEC-bearing code and still holds. This is emission, which is already
  language-neutral: EmitProgramEntryForTarget, EmitProgramRuntimeStubsForTarget,
  EmitAnsiStringRuntime and the Register* routines are shared today. What was
  duplicated is the CALL SEQUENCE and its guards.
  refactor-a-one-program-driver-prologue-for-every-frontend }

procedure EmitProgramPrologue(withHeapArena, wantAnsiRuntime, wantDiv0Stub: Boolean;
                              var jmpPatch: Integer);
{ Everything a program owes before its first statement is parsed.

  `withHeapArena` is the allocator model, not a preference: True mmaps the arena
  and publishes BSS_HEAP_PTR/BSS_HEAP_END (NilPy), False leaves the break to
  grow lazily in builtinheap (Pascal, C, and every skeleton).

  `wantAnsiRuntime` and `wantDiv0Stub` are the two steps a driver may legitimately
  skip, because both cost bytes in every binary that does not need them. A driver
  that cannot cheaply tell should pass True: the stubs sit behind the entry jump
  and are reached only by call, so an unnecessary one is dead weight and never a
  wrong answer. Both are x86-64-only INSIDE this routine rather than at each call
  site -- they are emitted machine code, and the other backends call the
  builtinheap helpers directly.

  The caller must call PatchProgramEntryJump(jmpPatch) once, at the point the
  main body begins. That is the half that cannot be shared, because only the
  driver knows where its body starts. }
begin
  { The System intrinsics go FIRST: they only touch the symbol table, and a unit
    pulled during the parse (builtinheap's TInterfacedObject/IInterface
    signatures NAME TGuid and TObject) must find them already registered. Both
    are idempotent -- they return early when the row exists. }
  RegisterBuiltinTGuid;
  RegisterBuiltinTMethod;
  RegisterBuiltinTObject;

  { ParamCount/ParamStr read argv through this slot, so it is allocated for every
    program whether or not it reads its arguments. Twelve drivers allocated it by
    hand, one line above the entry stub that is its only writer. }
  BSS_INITIAL_RSP := BSSSize; Inc(BSSSize, 8);

  { aarch64 and arm32 write a character or a number through this buffer. The
    Pascal driver reserves it itself; in every other program it stayed 0, the
    first byte of BSS, which is the main thread's block (BSS_TLS_MAIN). The
    space of a NilPy `print(a, b)` then broke slot 0 (the block's own address),
    the clone leg took the block for a foreign one, and all threads shared it. }
  if (BSS_INTBUF = 0) and ((TargetArch = TARGET_AARCH64) or (TargetArch = TARGET_ARM32)) then
  begin
    BSS_INTBUF := BSSSize; Inc(BSSSize, INTBUF_SIZE);
  end;

  { The arena model's four published slots, and they must be allocated BEFORE
    the entry stub because that is what writes BSS_HEAP_PTR/BSS_HEAP_END from
    the mmap it performs. Gated on withHeapArena rather than unconditional
    because that is the exact set of drivers that needs them TODAY and this is
    a de-duplication, not a behaviour change: the Pascal driver allocates the
    same four in its own BSS block (it grows the break lazily and passes False),
    and the nine skeleton/R/Z/BASIC drivers allocate none, which leaves all four
    at 0 -- aliased onto BSS offset 0 -- exactly as BSS_SIG_* was before
    EmitProgramRuntimeStubsForTarget took it over. That is the same shape of
    hazard and it is NOT demonstrated: no program reaching it has been
    constructed. Whoever converts the Pascal driver should make this
    unconditional and check those nine. }
  if withHeapArena then
  begin
    BSS_HEAP_PTR  := BSSSize; Inc(BSSSize, 8);
    BSS_HEAP_END  := BSSSize; Inc(BSSSize, 8);
    BSS_FREE_LIST := BSSSize; Inc(BSSSize, 8);
    BSS_HEAP_LOCK := BSSSize; Inc(BSSSize, 8);
    { BARE METAL: the arena is not mmapped, it IS BSS, so it has to be reserved
      here with the four slots that point INTO it -- before the entry stub, for
      the same reason they are. Costs nothing in the file (BSS is memsz-only, so
      `filesz` does not move); it costs SRAM, which CheckBareImageFitsSram is
      what bounds. Hosted targets leave it 0 and mmap as before.
      NOT THE IDF PROFILE, and it WAS until 2026-09-20. Under --platform=esp
      the pxx heap IS IDF's heap: builtinheap's PXX_ESP_IDF arm makes
      PXXAlloc/PXXFree calloc/free, and the native allocator -- the ONLY reader
      of HeapPtr/HeapEnd -- lives in the {$else} arm and is not compiled. So
      the arena was 64 KiB of BSS that the entry stub wrote two pointers into
      and nothing ever read again: 73.3% of a NilPy demo object's bss.
      PROVED by reachability, not by survival: HeapMmap is the arena-refill
      call, the only route to a HeapPtr read, and it is declared ABOVE the
      PXX_ESP_IDF split, so it is compiled on every profile and dead-strippable
      -- present under --no-dce, DROPPED under --dce.
      It was added here because bare-only left every NilPy program refused
      under IDF with "a heap arena needs mmap". That diagnosis was right about
      the symptom and wrong about the cure: IDF does not need an arena, it
      needs the mmap path not to fire, which is now what the two backend guards
      say. bug-a-the-nilpy-heap-arena-is-64-kib-of-dead-sram-on-the-esp-idf-profile }
    if EspBareBoot then
    begin
      BSS_HEAP_ARENA := BSSSize;
      Inc(BSSSize, SocNilPyArenaSize(TargetSoc));
    end;
  end;
  EmitProgramEntryForTarget(withHeapArena, jmpPatch);

  { FIRST of the stubs, ahead of the string runtime below and NOT with the other
    --threadsafe stubs in EmitProgramRuntimeStubsForTarget: EmitAnsiStringRuntime
    emits heap-lock acquires of its own, and an acquire emitted while
    HeapLockSlowAddr is still 0 takes the fallback path in EmitAcquireHeapLock --
    correct, but with no diagnosis. Ordering is the only thing that decides which
    acquires get one, so this goes as early as there is code to put it after. }
  if ThreadSafeMode and (TargetArch = TARGET_X86_64) then EmitHeapLockSlowStub;

  { Forwards first: the emitter references builtinheap bodies that unit has not
    parsed yet, so they must exist as rows before EmitAnsiStringRuntime runs. }
  if wantAnsiRuntime and (TargetArch = TARGET_X86_64) then
  begin
    RegisterEmittedStringRuntimeForwards;
    EmitAnsiStringRuntime;
  end;

  if wantDiv0Stub and (TargetArch = TARGET_X86_64) then EmitDiv0Stub;

  { THE finish-the-runtime step: signal runtime (restorer / dispatch / sethook /
    install; --no-signals opts out) plus the --threadsafe I/O lock stubs. }
  EmitProgramRuntimeStubsForTarget;
end;

procedure PullSoftFloatBeforeBuiltinHeap;
{ The one statement of "a no-FPU target that has an RTL pulls softfloat BEFORE
  builtinheap": that unit's float bodies compile against the __pxx_* kernels,
  so pulling it alone fails with `the soft-float kernel __pxx_l2d is not
  linked`. Hosted/IDF riscv32 and xtensa; bare stays on its own on-demand scan
  (no RTL, and ~54-64KB of flash a float-free MCU program must not pay).

  A routine and not a line because there are two doors onto builtinheap: this
  file's PullTargetRuntimeUnits and the NilPy driver, which pulls the unit
  itself. The NilPy copy never had the softfloat half, so every NilPy program
  for ESP-IDF died on that message once the arena wall in front of it was gone
  (bug-a-nilpy-on-cross-targets-four-remaining-walls, 2026-09-19).

  arm32 too, for the narrower reason ParseProgram's own condition gives: it has
  hardware VFP, but vcvt.s32.f64 is 32-bit, so a 64-bit Trunc/Round goes to
  __pxx_d2i64 -- and when that kernel is not linked the backend falls back to
  the 32-bit convert WITHOUT a word. ParseProgram pulled it for arm32 and this
  routine did not, so on arm32 a Nil Python `int(4107542400.0)` answered
  2147483647, and time.gmtime of any date past 2038 or before 1901 was clamped
  there. i386 and aarch64 were right: they convert in 64 bits inline.
  bug-a-arm32-nilpy-float-to-int-saturates-at-32-bits }
begin
  if ((((TargetArch = TARGET_RISCV32) or (TargetArch = TARGET_XTENSA)) and
       (not EspBareBoot)) or (TargetArch = TARGET_ARM32)) then
    ParseUsesUnitAmbient('softfloat');
end;

procedure PullKernelAbiUnit;
{ --os=freebsd: every kernel entry is routed to PXXFbsdSyscall, the in-program
  Linux-ABI translator (compiler/builtin/fbsdabi.pas). ParseProgram pulls it
  itself; this is the door for every other driver, called after the program's
  exit like the rest of this file's pulls. Without it a C or NilPy program
  stopped with "PXXFbsdSyscall not found". feature-port-freebsd-native }
begin
  if KernelTranslated then   { the --os refusals in compiler.pas bound the CPUs }
    ParseUsesUnitAmbient(KernelAbiUnit);
end;

procedure PullTargetRuntimeUnitsEx(needsHeapHere: Boolean);
{ Pull the units this TARGET's codegen calls into, for a driver whose language
  has no `uses` clause to say so.

  Some backends lower ordinary constructs onto routines that live in
  builtinheap -- riscv32 routes every ordinal write through PXXWriteDecW, and
  the aggregate-result epilogue lowers onto PXXMemMove on aarch64, arm32 and
  riscv32 -- and a frontend cannot see any of it. See
  TargetCodegenCallsHeapRuntime (emit.inc) for the two mechanisms and their
  measured target sets. A driver that skips this produces a working binary on
  the targets whose codegen happens to be inline and an internal-fault-shaped
  `compiler error: <routine> not found` on the rest.

  SOFTFLOAT FIRST, and it is not optional once builtinheap is in: those unit
  bodies contain float code and riscv32 has no FPU, so pulling the two units
  alone turns `PXXWriteDecW not found` into `the soft-float kernel __pxx_l2d is
  not linked` -- measured, not predicted. Same rule and order as cparser.inc's
  hosted branch, which is where it was already written down for one frontend.

  CALL IT AFTER THE PROGRAM'S EXIT, never before: the unit bodies must sit past
  the entry stub's exit_group so they are reached only by call and never fallen
  into. Every driver that calls this also calls EmitProgramPrologue, and this is
  deliberately NOT folded into that routine for exactly that reason -- the
  prologue runs before the entry stub and this must run after it.

  It exists because the block reached three identical copies and there are nine
  skeleton drivers. A minimal fix to a duplication bug adds a copy; this is the
  version that does not.
  bug-a-a-frontend-cannot-see-that-a-backend-calls-library-routines-it-never-mentions }
begin
  PullKernelAbiUnit;
  { THIRD MECHANISM, kept OUT of TargetCodegenCallsHeapRuntime on purpose: a
    REAL write lowers onto PXXWriteFloatNat/Fixed/Sci in builtinheap on every
    backend but x86-64, and i386 is the one target that predicate does not
    already cover. Folding i386 into it would make every Pascal program with a
    record pull builtinheap on i386 (pasparser_prog.inc asks it), which is a
    cost for something unrelated. Before: the Fortran and Algol skeletons were
    refused on i386 with `compiler error: float writer helper not found`.

    ONLY FOR A DRIVER THAT SAYS SO (needsHeapHere). The first version pulled
    on i386 for every skeleton driver, and a unit-free `10 PRINT "hello"` went
    from 4,224 to 265,824 bytes on i386 (BASIC, Ada, Rust, Zig, Erlang, LOLCODE
    and Whitespace alike) for a helper none of them calls. Fortran and Algol
    pass `TargetArch = TARGET_I386` (they write REALs); BASIC passes whether
    its source operates on strings; everyone else calls the plain form.
    bug-a-i386-has-no-float-writer-helper-so-three-frontends-cannot-print-a-real }
  if not (TargetCodegenCallsHeapRuntime or needsHeapHere) then Exit;
  PullSoftFloatBeforeBuiltinHeap;
  ParseUsesUnitAmbient('builtinheap');
  ParseUsesUnitAmbient('builtin');
end;

procedure PullTargetRuntimeUnits;
{ The common case: a driver whose programs write no REAL on i386. }
begin
  PullTargetRuntimeUnitsEx(False);
end;

procedure EmitProgramEpilogue;
{ Everything a program owes after its last statement is lowered.

  Two steps, and the second is the one that was missing everywhere. A Halt site
  emits a forward call to __pxx_run_finalizers whose body is registered lazily;
  EmitFinalizerRunnerBody supplies the body, and ApplyCallFixups is what aims
  the call at it. Only the Pascal, C and NilPy drivers ever called the second --
  DceRun's trailing ApplyCallFixups is the only one the rest could inherit, and
  it runs only under `--dce` AND x86-64 AND IsPascalFrontend, so a forward call
  in a skeleton frontend was resolved by nothing at all and kept its placeholder
  for the whole compile. That is why the placeholder had to be made a NOP on
  every non-x86-64 target rather than a branch. }
begin
  EmitFinalizerRunnerBody;
  ApplyCallFixups;
end;
