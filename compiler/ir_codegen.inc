{ SPDX-License-Identifier: MPL-2.0 }
{ ===== Experimental IR Machine Code Generator ===== }

procedure IREmitNode(node: Integer); forward;
function ConstFitsSlotOf(valNode, idx: Integer): Boolean; forward;

{ The register an address operand already lives in: a register-resident
  8-byte local or param (r12..r15) loaded unchanged, so `p->f` can read
  [r12+f] instead of `mov rax, r12; mov rax, [rax+f]`, and `p->f = v` can
  store [r12+f] without parking v on the stack while the address is made.
  3,921 such loads and 2,365 such stores in the -O3 Rainyday kernel.
  0 = none. Evaluation order is unchanged: the value is computed first and
  the register is read after it, as the reload it replaces was. }
function X64ResidentAddrReg(addrNode: Integer): Integer;
var sy: Integer;
begin
  X64ResidentAddrReg := 0;
  if (addrNode < 0) or (IRKind[addrNode] <> IR_LOAD_SYM) then Exit;
  sy := IRA[addrNode];
  if (sy < 0) or (sy >= SymCount) then Exit;
  if TypeIsFloat(Syms[sy].TypeKind) then Exit;
  if TypeSlotSize(Syms[sy].TypeKind) <> 8 then Exit;
  X64ResidentAddrReg := ResidentRegOf(sy);
end;

function X64RegName64(r: Integer): AnsiString;
begin
  case r of
    12: X64RegName64 := 'r12';
    13: X64RegName64 := 'r13';
    14: X64RegName64 := 'r14';
    15: X64RegName64 := 'r15';
  else X64RegName64 := 'rax';
  end;
end;

{ SysV AL (the vector-register count) is read only by a VARIADIC callee's
  prologue. It was set before every C call: 13,822 times in Rainyday's pc
  kernel, 27 KB. gcc sets it only for a variadic or unprototyped callee; so
  does this. A zero-parameter declaration keeps it: pxx does not tell `f()`
  (no prototype, may be variadic where it is defined) from `f(void)`. More
  arguments than declared parameters keeps it too (a K&R-style call). }
function X64CallNeedsAl(procIdx, nArgs: Integer): Boolean;
begin
  X64CallNeedsAl := True;
  if (procIdx < 0) or (procIdx >= Length(ProcVariadic)) then Exit;
  if ProcVariadic[procIdx] then Exit;
  if Procs[procIdx].ParamCount = 0 then Exit;
  if nArgs > Procs[procIdx].ParamCount then Exit;
  X64CallNeedsAl := False;
end;

procedure IREmitCodeCall(addr: Integer);
{ Direct call to a runtime stub, by CODE OFFSET.

  Offset 0 is never a valid target and the check is not paranoia: offset 0 is
  the ELF ENTRY POINT (the header occupies the bytes before it), and the entry
  stub ends by JUMPING to main rather than returning. So `call 0` builds a
  perfect infinite loop — main re-enters the entry, which re-mmaps the heap
  arena and jumps back to main, pushing 8 bytes of return address each time
  until the 8 MB stack is gone. The crash then lands in whatever ordinary code
  happened to touch the stack next, with a garbage backtrace and no hint that a
  stub address was the cause.

  That is exactly how `--threadsafe` shipped broken on every NilPy program:
  IOLockAddr stayed 0 because only the Pascal driver emitted the stubs
  (bug-a-threadsafe-segfaults-on-every-nilpy-program). Every one of the ~50
  callers passes a `*Addr` stub variable, none legitimately 0, so one guard
  here turns that whole failure class from a silent runtime hang into a
  compiler error naming the cause. }
begin
  if addr = 0 then
    Error('compiler error: call to a runtime stub that was never emitted '
          + '(code offset 0 is the ELF entry point). A frontend driver is '
          + 'missing its stub-emission call for the current flags/target.');
  { PER TARGET, AND RECORDED ON ALL OF THEM. This used to be the x86 encoding
    alone, with arm32 and aarch64 hand-writing the same `bl` at eleven sites
    each and recording nothing -- which is what kept DCE off those targets, not
    any missing arm. 2026-09-18: the identical finding as riscv32, i386 and
    xtensa. A stub call is a code->code reference and the pass that moves code
    has to be told about it; the ONLY place that can be reliably true is the one
    routine every caller already goes through. }
{$ifndef PXX_NO_ARM32}
  if TargetArch = TARGET_ARM32 then
  begin
    RecordCodeRefAtLink(CodeLen, addr, 1);   { 1 = this slot LINKS: bl, not b }
    EmitI32($EB000000 or ((((addr - CodeLen) div 4) - 2) and $00ffffff));
    Exit;
  end;
{$endif}
{$ifndef PXX_NO_AARCH64}
  if TargetArch = TARGET_AARCH64 then
  begin
    { No -2: arm32's PC reads 8 ahead of the instruction and aarch64's does not,
      so the same-looking displacement is DIFFERENT arithmetic -- the note
      EmitSweepThunkCall leaves about copying the wrong neighbouring line. }
    RecordCodeRefAtLink(CodeLen, addr, 1);   { 1 = this slot LINKS: bl, not b }
    EmitI32($94000000 or (((addr - CodeLen) div 4) and $03ffffff));
    Exit;
  end;
{$endif}
  { THE TAIL IS x86, AND IT IS NOW SAID OUT LOUD RATHER THAN BEING THE
    FALL-THROUGH. Before 2026-09-22 riscv32 and xtensa reached this line and
    got `E8 rel32` -- x86 bytes, on a target that has no such instruction,
    silently. Nothing reaches it from those two today (every caller is a
    `*Addr` stub and the stub emitters that have one are x86/arm arms), so this
    is a REFUSAL rather than a fix: the shape is safe because of where the
    callers happen to sit, which is not a property anybody is maintaining.

    NOT A BORN-RED GUARD: verified by building a riscv32 and an xtensa image
    with exceptions, threads and signals on before landing it, which is the
    population that owns the ~50 `*Addr` callers. Both targets already HAVE the
    right helper -- EmitRiscv32CallToCode and EmitXtensaCallToCode /
    EmitXtensaCall8ToCode -- so whoever trips this message has a one-line
    answer beside it rather than a puzzle. }
  if (TargetArch = TARGET_RISCV32) or (TargetArch = TARGET_XTENSA) then
    Error('compiler error: IREmitCodeCall reached its x86 tail on '
          + 'riscv32/xtensa, which would emit an E8 rel32 on a target that '
          + 'has no such instruction. Use EmitRiscv32CallToCode(reg_ra, addr) '
          + 'or EmitXtensaCallToCode(addr) -- EmitXtensaCall8ToCode for a stub '
          + 'that ends in RETW.');
  EmitB($E8);
  { The displacement is finished here and correct until something moves. It is
    recorded because DCE moves things -- see RecordCodeRef. }
  RecordCodeRef(addr);
  EmitI32(addr - (CodeLen + 4));
end;

procedure EmitAcquireHeapLock;
{ Test-and-test-and-set with a PAUSE backoff, not a bare `lock xchg` loop.

  The difference is not the uncontended path — that is one atomic either way —
  it is what a WAITER costs everyone else. A plain xchg loop performs an atomic
  read-modify-write on every spin, and each one takes the lock's cache line
  exclusive, so N waiters bounce a line that the HOLDER also needs in order to
  finish and release. The waiters therefore slow down the very work they are
  waiting for, which is why the cost grows faster than the thread count.

  So: spin on an ordinary LOAD (shared line, no bus traffic, no interference)
  and only attempt the atomic when the lock actually looks free. PAUSE is the
  spin-wait hint — it throttles the loop and yields the pipeline to a
  hyperthread sibling.

  Measured on this benchmark (400k GetMem/FreeMem pairs total, SPLIT across the
  threads, so a perfectly scaling allocator would keep wall time FLAT). Median
  of 3 runs, 12-core box with Track T's watcher also running, so treat the
  absolute values as noisy and the ratio as the result:

      threads      1     2     4     8
      xchg loop   66ms 100ms 132ms 171ms
      TTAS+pause  60ms  74ms  90ms 122ms
                        -26%  -32%  -29%

  Single-thread cost is unchanged (the uncontended path is one atomic either
  way; the 66-vs-60 gap is run-to-run noise, not a win to claim). It does NOT
  make the allocator scale — the lock is still global and one thread allocates
  at a time; that needs per-thread arenas.

  THE TLS CLAUSE HERE WAS HALF STALE, and the surviving half is the one that
  matters, so it is corrected rather than deleted — "why has nobody done this"
  is the question the next reader arrives with, and the honest answer is not
  "nobody got to it".

  It said per-thread arenas need "real TLS, which this runtime does not have
  yet". TLS landed 2026-08-20 (feature-a-thread-local-storage-via-clone-settls)
  and `compiler/defs.inc` carries the slot convention — TLS_SLOT_SELF, _TID,
  _STACK_LO, _STACK_HI, _SIG_* — with free slots reserved.

  Reachable from Pascal, so `builtinheap.pas` can use it: `__pxxTlsBase` is a
  compiler intrinsic (`pasparser_expr.inc`, AN_TLSBASE) returning the calling
  thread's TLS block, and it compiles and runs inside parallel workers today.
  `grep -rn TLS_SLOT compiler/builtin/ lib/rtl/` finds nothing only because
  NOTHING USES IT YET — which is not the same fact and is the one worth
  recording, since the first reading sends you looking for an accessor that is
  already here.

  Slot budget: read it from defs.inc (the TLS_SLOT_* map), not from here. At
  the 2026-11-21 renumbering every slot 0..16 was taken and the magazine's
  64-slot TAIL starts at TLS_SLOT_HEAP_MAG = TLS_SLOT_FIRST_FREE = 17, which
  made the map 1160 bytes (it was 1152 with 16 named slots) -- stack the
  thread already owns. Both numbers in
  this paragraph were one lower when it was written; a slot count in prose is a
  census with an owner elsewhere, and it goes stale the next time someone takes
  a slot -- as 1152 did, and then 1160: TlsBlockSize is that map PLUS
  TlsUserBytes of `threadvar` storage, and the map's own extent is
  TLS_USER_FIRST_OFF.

  THE REAL CONSTRAINT IS THE TARGET SET. Since 2026-09-24 aarch64 and arm32
  install a block too (TargetHasTlsBlock), but ONLY IN A STATIC BINARY: their
  one thread register belongs to glibc whenever the loader brings it in. i386
  has none yet. So per-thread arenas built on this would need a fallback for
  exactly the dynamic programs, and i386 stays on the global lock. That is the thing to decide before starting, not a missing
  accessor. feature-a-reentrant-heap-lock-and-per-thread-arenas.

  What this blob still is: the part of the cliff that was pure contention
  overhead rather than serialisation.

  One thing that HAS changed under it since these numbers were taken, and it
  moves the baseline any future measurement must beat — the retain and release
  blobs no longer take this lock at all. A refcount update is one `lock inc` or
  `lock dec` and touches no allocator state, so the lock now covers allocation
  and freeing only (274a9da6c). The 400k-GetMem/FreeMem-pair table below was
  always an allocator benchmark and so is unaffected, but a whole-program
  measurement taken before that change was measuring both. }
var jzPatch, callStart: Integer;
begin
  if not ThreadSafeMode then Exit;
  { REENTRANT PATH, and it is the normal one since 2026-09-06: a 5-byte call to
    the owner+depth stub, which contains today's TTAS fast path unchanged and
    only adds the "is it already mine" test in front of it. Out of line because
    the identity check needs registers and this is emitted in the MIDDLE of
    retain/release sequences, not at a statement boundary like the I/O lock.
    feature-a-make-the-heap-lock-reentrant }
  if HeapLockAddr <> 0 then
  begin
    IREmitCodeCall(HeapLockAddr);
    Exit;
  end;
  { NO STUB, NO DIAGNOSIS, AND NO REENTRANCY -- the old unbounded loop,
    unchanged. Reachable when the acquire is emitted before the prologue got to
    EmitHeapLockSlowStub, and the alternative is calling address 0. Falling back
    is the whole reason the stub address is tested rather than assumed: the
    div-zero stub's own comment records what "the address stayed 0" cost the
    last time. }
  if HeapLockSlowAddr = 0 then
  begin
    EmitAsmX64([
      'push rax',
    '.spin:',
      'mov eax, 1',
      'lock xchg [@glob], eax',  BSS_HEAP_LOCK,
      'test eax, eax',
      'jz .got',
    '.wait:',
      'pause',
      'mov eax, [@glob]', BSS_HEAP_LOCK,
      'test eax, eax',
      'jnz .wait',
      'jmp .spin',
    '.got:',
      'pop rax'
    ]);
    Exit;
  end;
  { The fast path, BYTE-IDENTICAL to the loop above: push/mov/xchg/test, then a
    branch over one thing. What changed is what it branches over -- a 5-byte
    call to the contended path instead of an unbounded wait loop -- so every
    number measured on the uncontended path still stands. }
  EmitAsmX64([
    'push rax',
    'mov eax, 1',
    'lock xchg [@glob], eax', BSS_HEAP_LOCK,
    'test eax, eax'
  ]);
  EmitB($74); jzPatch := CodeLen; EmitB(0);   { jz over the call }
  callStart := CodeLen;
  IREmitCodeCall(HeapLockSlowAddr);
  if CodeLen - callStart <> 5 then
    Error('compiler error: the heap-lock slow-path call must be exactly 5 bytes');
  { PATCHED, not hand-counted. `jnz +10' over a store that grew to 7 bytes is
    exactly how the I/O unlock landed one byte past its `ret' (see the note at
    IOUnlockAddr), and that one at least had a comment. }
  PatchRel8(jzPatch);
  EmitAsmX64(['pop rax']);
end;

procedure EmitReleaseHeapLock;
{ Paired with EmitAcquireHeapLock, and it must know about depth for the same
  reason the acquire does: an inner release that stored 0 to the lock word would
  hand the heap to another thread while the OUTER frame is still walking it. }
begin
  if not ThreadSafeMode then Exit;
  if HeapUnlockAddr <> 0 then
  begin
    IREmitCodeCall(HeapUnlockAddr);
    Exit;
  end;
  { The ownerless fallback, matching the acquire's own fallback above: no depth
    exists on that path, so the store is the whole release. }
  EmitAsmX64(['mov dword [@glob], 0', BSS_HEAP_LOCK]);
end;

function HeapMagazineEnabled: Boolean;
{ May the two allocator call sites carry a call-free, heap-lock-free fast path?

  It was called "lock-free thread-local" until 2026-09-01. It is neither, and
  neither half of the name was harmless: the take is now an atomic xchg, and
  the block it reaches is thread-local only for threads pxx created --
  EmitHeapMagTakeGuard has the measurement. What the name should convey is what
  it still buys, which is skipping the global heap spinlock and the call to
  PXXAlloc, not the absence of any atomic at all.

  WHY THE FAST PATH IS HERE AND NOT INSIDE PXXAlloc, which is the shape anyone
  would reach for first and which DEADLOCKS. On x86-64 the heap lock is emitted
  by the compiler AROUND the call (EmitAcquireHeapLock at the tkGetMem and
  tkFreeMem sites); PXXAlloc does not take it. It is also called from the
  managed string and dynarray emitters, which are ALREADY holding the lock
  across the call. A lock taken inside PXXAlloc would therefore be re-acquired
  by its own holder, and this lock is not reentrant -- so the obvious placement
  needs the reentrancy half that the owner parked on 2026-08-21. Putting the
  fast path at the two call sites and nowhere else keeps reentrancy parked and
  unneeded: every managed-string site keeps today's lock, today's ordering and
  today's code, and PXXAlloc is untouched.

  Confined to --threadsafe, because that is the only build that HAS a heap lock
  to skip. A default build emits none (EmitAcquireHeapLock opens with
  `if ThreadSafeMode`), so nothing here can move the default build's allocator.

  x86-64 only. The magazine lives in the TLS block, and `gs:[0]` is how this
  runtime reaches it. aarch64 and arm32 have had a block since 2026-09-24, but
  only in a static binary (TargetHasTlsBlock), and i386 has none. So the other
  three keep the global lock and the negative scaling measured in
  feature-a-reentrant-heap-lock-and-per-thread-arenas; porting the magazine is
  a separate change.

  TlsMainInstalled for the reason StatusSlotTlsIndex gives at length: with
  --emit-obj/--shared nothing installed a base and `gs:` does not return 0, it
  FAULTS. Decided at emission; no runtime branch exists downstream.

  THE TWO INSTRUMENT DEFINES TURN IT OFF, and that is not caution. Both
  -dPXX_HEAP_DEBUG and -dPXX_ALLOC_CENSUS instrument PXXAlloc/PXXFree, which
  the fast path does not call. Leaving it on would make the quarantine miss
  most frees and the census under-count most allocations -- and neither would
  ERROR, they would print a smaller, plausible number. An instrument that
  quietly stops seeing the traffic is worse than one that is off.

  -dPXX_NO_HEAP_MAG is the A/B switch: same source, same flags, magazine off.
  It exists so that "the fast path is what moved the number" is a measurement
  rather than an inference, and so a suspected miscompile has a one-flag
  bisect. }
begin
  HeapMagazineEnabled :=
    ThreadSafeMode and (TargetArch = TARGET_X86_64) and TlsMainInstalled and
    (not PasDefineExists('PXX_HEAP_DEBUG')) and
    (not PasDefineExists('PXX_ALLOC_CENSUS')) and
    (not PasDefineExists('PXX_NO_HEAP_MAG'));
end;

procedure EmitHeapMagTlsBase;
{ rdx = this thread's TLS block, through the self-pointer at slot 0 that
  IR_TLSBASE reads. Not EmitAsmX64: the text assembler has no segment override,
  and this is the same five bytes IR_TLSBASE and EmitIoOwner already emit. }
begin
  EmitTlsSelfLoad(2);
end;

procedure EmitHeapMagTakeGuard;
{ rdx = TLS base. Takes the magazine's busy guard ATOMICALLY and leaves the
  PREVIOUS value in rdi: zero means this thread now owns the magazine, nonzero
  means somebody else does and the caller must take the locked path.

  `xchg r64, m64` asserts LOCK implicitly -- no prefix byte is needed and none
  is emitted. The release at the far end stays a plain store: x86-64 is TSO, so
  a store is already a release, and only the TAKE needed to become atomic.

  WHY AN ATOMIC GUARD IN A FAST PATH THAT WAS BUILT TO AVOID ONE. The magazine
  is reached through `gs:[0]`, and the premise was that gs names a block this
  thread owns, so a plain load/store guard was enough against the only re-entry
  that could exist -- a signal handler on this same thread. That premise is
  false for any thread pxx did not create. Measured 2026-09-01 on
  test/test_multithreading.pas, which makes its workers with libc
  pthread_create rather than __pxxclone: gdb reports gs_base = 0x411f98 for ALL
  FIVE threads, which is BSS_TLS_MAIN -- the main thread's block. The clone stub
  in thread_emit.inc is what carves and installs a per-thread block, and a
  foreign thread never runs it, so it simply INHERITS the creator's gs. Four
  workers therefore shared one magazine with no mutual exclusion of any kind.

  What that produced: 18 SIGSEGV in 100 runs, against 0 in 100 with
  -dPXX_NO_HEAP_MAG. The crash is inside PXXAlloc's global bin pop
  (`FreeBins[bin] := PWord(cur)^`) reading a head of 0x8 -- a magazine COUNT
  where a pointer belongs, which is what a torn head/count pair leaves behind.
  Not a regression: the PINNED v399 compiler builds a byte-identical program
  and crashes at the same rate, so this has been live since the magazine
  landed.

  This does not make the magazine thread-local again; it makes a SHARED one
  correct. Blocks may now migrate between threads, which a heap allows, and a
  loser goes to the global locked path rather than spinning -- so there is no
  new way to block. Giving foreign threads a real per-thread block is the
  better answer and it is a design question, not a bug fix: see
  bug-a-a-foreign-thread-shares-the-main-thread-s-heap-magazine. }
begin
  EmitAsmX64(['xchg rdi, [rdx+%]', HEAP_MAG_BUSYOFF]);
end;

procedure EmitHeapMagAllocTry(var pDone: Integer);
{ rax = the REQUESTED size on entry (not yet rounded).

  On a HIT: rax = a zeroed payload of that size, popped from this thread's
  magazine with no lock and no call, and control jumps to a rel32 whose patch
  position is returned in pDone -- the caller emits the ordinary locked path
  and then patches pDone to just past it.

  On a MISS: falls through with rax UNCHANGED, so the locked path that follows
  sees exactly what it would have seen. Every miss test happens before anything
  writes rax, which is what makes "unchanged" a property of the code rather
  than a promise.

  The class index does not exist as a value. The head lives at
  `roundedSize + HEAP_MAG_HDISP` and the count at `roundedSize + HEAP_MAG_NDISP`
  -- see defs.inc -- so the whole bin computation is one `add`.

  The next link lives in the payload's first word, exactly where PXXFree parks
  it, so the two halves spell the list the same way. It is 8 bytes and the
  smallest cached block is 8, so it always fits.

  Registers: rcx, rdx, rdi and r8 are saved and restored on BOTH exits. They
  are not scratch here -- EmitHeapAllocLocked pushes the same family around its
  own call precisely because the surrounding expression may be holding values
  in them. }
begin
  AsmScopeBegin;
  EmitAsmX64([
    'push rcx', 'push rdx', 'push rdi', 'push r8',
    { rounded = (size + 7) and not 7, spelled as a shift pair so no negative
      immediate is involved. A size of 0 or a negative one rounds to 0 or to a
      huge unsigned value and is refused by the two bounds below. }
    'lea rcx, [rax+7]',
    'shr rcx, 3',
    'shl rcx, 3',
    'cmp rcx, 8' ]);
  EmitAsmX64(['jb missplain']);
  EmitAsmX64(['cmp rcx, %', HEAP_MAG_MAX]);
  EmitAsmX64(['ja missplain']);
  EmitHeapMagTlsBase;                                          { rdx = TLS block }
  { OWNERSHIP GUARD -- see TLS_SLOT_HEAP_MAGBUSY and EmitHeapMagTakeGuard. It
    guards against a signal handler on this thread AND against another thread
    that inherited this gs base; the second is why the take is an xchg and not
    a load-test-store. rdi = 1 first, so the xchg both reads the old value and
    writes the taken one. }
  EmitAsmX64(['mov edi, 1']);
  EmitHeapMagTakeGuard;                                        { rdi = previous }
  EmitAsmX64(['test rdi, rdi']);
  EmitAsmX64(['jnz missplain']);
  EmitAsmX64([
    'add rdx, rcx',                                            { head at [rdx+HDISP] }
    'mov r8, [rdx+%]', HEAP_MAG_HDISP,
    'test r8, r8' ]);
  EmitAsmX64(['jz missguarded']);
  EmitAsmX64([
    'mov rdi, [r8]',                                           { next }
    'mov [rdx+%], rdi', HEAP_MAG_HDISP,
    'dec qword [rdx+%]', HEAP_MAG_NDISP,
    { Guard released HERE, before the zeroing: the list is already consistent
      and the fill touches nothing the guard protects. rcx is restored to the
      base first because `rep stosb` below destroys it. }
    'sub rdx, rcx',
    'mov qword [rdx+%], %', HEAP_MAG_BUSYOFF, 0,
    { PXXAlloc guarantees zeroed memory on every one of its paths and callers
      rely on it -- managed headers, dynarray slots, instance fields. This arm
      must reproduce that guarantee, not inherit it. The link word this pop
      just read is inside the span, so zeroing also erases it. }
    'mov rdi, r8',
    'push r8',
    'xor eax, eax',
    'rep stosb',
    'pop rax',
    'pop r8', 'pop rdi', 'pop rdx', 'pop rcx' ]);
  EmitB($E9); pDone := CodeLen; EmitI32(0);                   { jmp .done }
  { .missguarded: the guard is SET and the class was empty -- release it, then
    fall into the plain miss. Two miss labels rather than one because a miss
    taken before the guard was set must not clear a guard it does not own. }
  EmitAsmX64(['missguarded:']);
  EmitAsmX64(['sub rdx, rcx', 'mov qword [rdx+%], %', HEAP_MAG_BUSYOFF, 0]);
  EmitAsmX64(['missplain:']);
  EmitAsmX64(['pop r8', 'pop rdi', 'pop rdx', 'pop rcx']);
  AsmScopeEnd;
end;

procedure EmitHeapMagFreeTry(var pDone: Integer);
{ rax = the payload pointer being freed. HIT: pushed onto this thread's
  magazine, no lock, no call, jump to pDone. MISS: falls through with rax
  unchanged, so the locked path frees exactly what it was given.

  A nil pointer takes the HIT exit rather than the miss exit. PXXFree ignores
  nil, so skipping it is the same behaviour and one branch cheaper -- and the
  header read below would fault on it, which is why the test cannot wait for
  the size check.

  The size comes from the block's own header at [p-8], the same word PXXFree
  reads to pick its bin, so the two halves cannot disagree about which class a
  block belongs to.

  THE COUNT IS CHECKED FIRST and it is the retention bound, not an
  optimisation: past HEAP_MAG_DEPTH the block goes to the global allocator
  where any thread can reach it. Without that, a thread that only ever frees a
  class parks blocks forever while the thread that allocates them always
  misses. }
var pNil, pTaken: Integer;
begin
  AsmScopeBegin;
  EmitAsmX64(['push rcx', 'push rdx', 'push rdi', 'test rax, rax']);
  EmitB($0F); EmitB($84); pNil := CodeLen; EmitI32(0);        { jz  .taken }
  EmitAsmX64([
    'mov rcx, [rax-8]',
    'cmp rcx, 8' ]);
  EmitAsmX64(['jb missplain']);
  EmitAsmX64(['cmp rcx, %', HEAP_MAG_MAX]);
  EmitAsmX64(['ja missplain']);
  EmitHeapMagTlsBase;                                          { rdx = TLS block }
  EmitAsmX64(['mov edi, 1']);
  EmitHeapMagTakeGuard;                                        { ownership guard }
  EmitAsmX64(['test rdi, rdi']);
  EmitAsmX64(['jnz missplain']);
  EmitAsmX64([
    'add rdx, rcx',
    'mov rdi, [rdx+%]', HEAP_MAG_NDISP,                        { how many parked }
    'cmp rdi, %', HEAP_MAG_DEPTH ]);
  EmitAsmX64(['jae missguarded']);      { jae .missguarded (class full) }
  EmitAsmX64([
    'mov rdi, [rdx+%]', HEAP_MAG_HDISP,
    'mov [rax], rdi',                                          { p^.next = head }
    'mov [rdx+%], rax', HEAP_MAG_HDISP,
    'inc qword [rdx+%]', HEAP_MAG_NDISP,
    'sub rdx, rcx',
    'mov qword [rdx+%], %', HEAP_MAG_BUSYOFF, 0 ]);
  pTaken := CodeLen;
  Patch32(pNil, pTaken - (pNil + 4));
  EmitAsmX64(['pop rdi', 'pop rdx', 'pop rcx']);
  EmitB($E9); pDone := CodeLen; EmitI32(0);                   { jmp .done }
  EmitAsmX64(['missguarded:']);
  EmitAsmX64(['sub rdx, rcx', 'mov qword [rdx+%], %', HEAP_MAG_BUSYOFF, 0]);
  EmitAsmX64(['missplain:']);
  EmitAsmX64(['pop rdi', 'pop rdx', 'pop rcx']);
  AsmScopeEnd;
end;

procedure EmitScaleByElem(reg: Integer; es: Integer);
{ reg := reg * es, for reg 0 = rax and 1 = rcx only. A shift when es is a power
  of two, `imul r64, r64, imm32` otherwise -- three bytes plus an immediate, and
  it needs no scratch register, which is the whole reason it is here: the
  SetLength fast paths hold n in rdx and the old length in rcx at the moment
  they need to scale, so the `mov rcx, imm / imul rax, rcx` idiom the allocate
  path uses would clobber a live value. }
var k: Integer;
begin
  if es = 1 then Exit;
  k := 0;
  while (k < 32) and ((1 shl k) < es) do Inc(k);
  if (1 shl k) = es then
  begin
    EmitAsmX64(['shl %r64, %', reg, k]);
  end
  else
  begin
    EmitAsmX64(['imul %r64, %r64, %', reg, reg, es]);
  end;
end;

procedure EmitHeapAllocLocked;
{ rax = requested payload bytes. Returns payload pointer in rax. Caller holds
  the heap lock when threading is enabled. }
var procIdx: Integer;
begin
  EmitAsmX64([
    'push rsi', 'push rdi', 'push rcx', 'push rdx',
    'push r8', 'push r9', 'push r10', 'push r11',
    'mov rdi, rax',      { size }
    'mov rsi, %', 8       { alignment }
  ]);
  procIdx := FindProc('PXXAlloc');
  if procIdx < 0 then Error('compiler error: Alloc helper not found in builtin unit');
  EmitCallProc(procIdx);                               { rax = returned pointer }
  EmitAsmX64([
    'pop r11', 'pop r10', 'pop r9', 'pop r8',
    'pop rdx', 'pop rcx', 'pop rdi', 'pop rsi'
  ]);
end;

procedure EmitHeapFreeLocked;
{ rax = payload pointer from EmitHeapAllocLocked/GetMem. Caller holds the heap
  lock when threading is enabled. nil is ignored. }
var procIdx: Integer;
begin
  EmitAsmX64([
    'push rsi', 'push rdi', 'push rcx', 'push rdx',
    'push r8', 'push r9', 'push r10', 'push r11',
    'mov rdi, rax'   { pointer }
  ]);
  procIdx := FindProc('PXXFree');
  if procIdx < 0 then Error('compiler error: Free helper not found in builtin unit');
  EmitCallProc(procIdx);
  EmitAsmX64([
    'pop r11', 'pop r10', 'pop r9', 'pop r8',
    'pop rdx', 'pop rcx', 'pop rdi', 'pop rsi'
  ]);
end;

procedure EmitDynArrayRetainLocked;
{ rax = dynamic-array data pointer. Preserve rax.

  The increment is ATOMIC under --threadsafe and the name is now half a lie: a
  caller may hold the heap lock, but the retain BLOB no longer takes it, so this
  can run concurrently with an unlocked `lock inc` on the same word. A plain
  `inc` racing an atomic one loses updates in the direction that FREES a live
  block. See the retain blob for the full argument. }
var incOp: AnsiString;
begin
  if ThreadSafeMode then incOp := 'lock inc qword [rax-16]'
  else incOp := 'inc qword [rax-16]';
  EmitAsmX64([
    'test rax, rax',
    'jz .done',
    incOp,
  '.done:'
  ]);
end;

procedure EmitDynArrayRetain;
{ rax = dynamic-array data pointer. Preserve rax. }
begin
  EmitAcquireHeapLock;
  EmitDynArrayRetainLocked;
  EmitReleaseHeapLock;
end;

procedure EmitAnsiStrRetainLocked;
{ rax = managed-string data pointer, possibly nil. Preserve rax. Caller holds
  the heap lock when threading is enabled.

  The MSTR_STATIC_RC guard is the same one PXXStrIncRef carries: a static
  literal block must never be WRITTEN, not merely never freed, because a store
  dirties a page shared with code (1600x under qemu) and defeats ever placing
  the literal pool in a non-writable segment. It must move together with the
  guard in the release blob and with builtinheap.pas's pair — suppressing one
  direction only is what lets a static block's count drift.

  BOTH TESTS STAY HERE even though AnsiStrRetainAddr now makes the same two
  decisions before taking the lock. They are not redundant: this procedure has
  two OTHER callers (the SetLength element-retain loops), and both reach it with
  `mov rax, [rdi]` — an array element, which is nil for an unset AnsiString and
  a saturated static block for an element holding a literal. Stripping the tests
  in favour of the blob's copy would put an `inc qword [rax-16]` on a nil
  pointer in ordinary SetLength code. On the blob's own path the second test is
  a compare and a predicted branch, and only on the path that already paid for
  the lock. }
var incOp: AnsiString;
begin
  { ATOMIC under --threadsafe. The retain blob no longer holds the heap lock
    while incrementing, so this procedure's two SetLength callers -- which DO
    hold it -- would otherwise be doing a plain read-modify-write against a
    concurrent `lock inc` on the same word. The lost update is the dangerous
    direction: an increment that vanishes frees a block someone still holds. }
  if ThreadSafeMode then incOp := 'lock inc qword [rax-16]'
  else incOp := 'inc qword [rax-16]';
  EmitAsmX64([
    'test rax, rax',
    'jz .done',
    'cmp qword [rax-16], %', MSTR_STATIC_RC,
    'jae .done',
    incOp,
  '.done:'
  ]);
end;

procedure EmitDynArrayReleaseLocked;
{ rax = dynamic-array data pointer. Decrement its refcount and return the
  allocator payload to the free list at zero. Caller holds the heap lock when
  threading is enabled.

  jz/jnz targets are patched manually (not via EmitAsmX64's `.label` form)
  because they jump past EmitHeapFreeLocked's EmitCallProc -- a label can only
  be resolved within the SAME EmitAsmX64 call that defines it (its
  label/forward-jump table resets at the start of every call), and a proc call
  can't be expressed as an asmtext line. The straight-line instructions
  themselves are still readable text, not raw opcodes. }
begin
  AsmScopeBegin;
  EmitAsmX64(['test rax, rax']);
  EmitAsmX64(['jz short done']);
  if ThreadSafeMode then EmitAsmX64(['lock dec qword [rax-16]'])
  else EmitAsmX64(['dec qword [rax-16]']);
  EmitAsmX64(['jnz short done']);
  { the refcount is at [rax-16] but the BLOCK BASE is 24 back — the kind word
    sits below the refcount (devdocs/dev/managed-block-header.md). These were
    the same address before that word existed. }
  EmitAsmX64(['sub rax, 24']);
  EmitHeapFreeLocked;
  EmitAsmX64(['done:']);
  AsmScopeEnd;
end;

procedure EmitAnsiStrReleaseLocked;
{ rax = managed-string data pointer. Caller holds the heap lock when threading
  is enabled. See EmitDynArrayReleaseLocked for why the jumps are manually
  patched rather than via EmitAsmX64 labels.

  The MSTR_STATIC_RC guard is EmitAnsiStrRetainLocked's twin and the release
  blob's. Its two callers are the SetLength resize and SetLength(s, 0), and the
  old block there is whatever the string held -- a literal as often as not.
  Without it `SetLength(a, 3)` on `a := 'abcdef'` decremented the literal's
  count: silent while the pool was writable, and one step below the threshold
  every other guard tests, so the block was live-counted from then on. The
  read-only data segment turned it into a SIGSEGV, which is how it was found.
  feature-a-there-is-no-read-only-load-segment-so-nothing-can-be-flash-resident }
begin
  AsmScopeBegin;
  EmitAsmX64(['test rax, rax']);
  EmitAsmX64(['jz short done']);
  EmitAsmX64(['cmp qword [rax-16], %', MSTR_STATIC_RC]);
  EmitAsmX64(['jae short done']);       { jae done: a static block }
  if ThreadSafeMode then EmitAsmX64(['lock dec qword [rax-16]'])
  else EmitAsmX64(['dec qword [rax-16]']);
  EmitAsmX64(['jnz short done']);
  { the refcount is at [rax-16] but the BLOCK BASE is 24 back — the kind word
    sits below the refcount (devdocs/dev/managed-block-header.md). These were
    the same address before that word existed. }
  EmitAsmX64(['sub rax, 24']);
  EmitHeapFreeLocked;
  EmitAsmX64(['done:']);
  AsmScopeEnd;
end;

{ The runtime retain entry point for a single element of kind 5 or 6, by name.
  Both x86-64 SetLength lowerings need it and neither can express the promo
  tag test inline, so the pair lives here rather than being spelled twice.
  Kinds 1/3/4 are NOT routed through this: they have established inline
  sequences (incref, record walk, PXXIntfAddRef) that this would slow down for
  no gain. }
function PromoOrVarRetainProc(mek: Integer): AnsiString;
begin
  if mek = 5 then PromoOrVarRetainProc := 'PXXPromoRetainOne'
  else PromoOrVarRetainProc := 'PXXVarRetain';
end;

procedure EmitManagedRecordRetain(recId: Integer);
var procIdx: Integer;
begin
  if recId < REC_UCLASS_BASE then Exit;
  if not RecordHasManagedFields(recId) then Exit;
  procIdx := FindProc('PXXRecordRetain');
  if procIdx < 0 then Error('compiler error: PXXRecordRetain not found');

  EmitAsmX64([
    'mov rdi, rbx',
    'mov rsi, @data', -(RECORD_RTTI_DATAREF_BASE + (recId - REC_UCLASS_BASE))  { desc }
  ]);
  EmitCallProc(procIdx);
end;

procedure EmitManagedRecordIntfWalk(recId: Integer; const helper: AnsiString);
{ rbx = record address. The COM-interface half of a record's ARC walk, which
  MUST be emitted with the heap lock NOT held: PXXIntfRelease runs the object's
  destructor chain and a self-locking FreeMem, so under the lock it would hang
  rather than leak. Same split PXXClassFinalize uses for a class instance.
  bug-a-a-record-copy-does-not-retain-an-interface-field }
var procIdx: Integer;
begin
  if recId < REC_UCLASS_BASE then Exit;
  if not RecordHasComIntfFields(recId) then Exit;
  procIdx := FindProc(helper);
  if procIdx < 0 then Exit;   { no builtinheap in this build — nothing to walk }

  EmitAsmX64([
    'mov rdi, rbx',
    'mov rsi, @data', -(RECORD_RTTI_DATAREF_BASE + (recId - REC_UCLASS_BASE))  { desc }
  ]);
  EmitCallProc(procIdx);
end;

procedure EmitManagedRecordReleaseLocked(recId: Integer);
var procIdx: Integer;
begin
  if recId < REC_UCLASS_BASE then Exit;
  if not RecordHasManagedFields(recId) then Exit;
  procIdx := FindProc('PXXRecordRelease');
  if procIdx < 0 then Error('compiler error: PXXRecordRelease not found');

  EmitAsmX64([
    'mov rdi, rbx',
    'mov rsi, @data', -(RECORD_RTTI_DATAREF_BASE + (recId - REC_UCLASS_BASE))  { desc }
  ]);
  EmitCallProc(procIdx);
end;

function GetOrAllocSymRTTI(symIdx: Integer): Integer;
var anonIdx, depth, baseKind, elSize, i: Integer;
begin
  if SymRTTIOff[symIdx] >= 0 then
  begin
    Result := SymRTTIOff[symIdx];
    Exit;
  end;

  if AnonDynArrayCount >= 8192 then Error('too many anonymous dynamic arrays');
  anonIdx := AnonDynArrayCount;
  AnonDynArrayOff[anonIdx] := DataLen;
  AnonDynArrayDepth[anonIdx] := SymTR[symIdx].DynDepth;
  AnonDynArrayBaseTk[anonIdx] := Ord(IntToTypeKind(SymTR[symIdx].ElemTk));
  AnonDynArrayBaseRec[anonIdx] := SymTR[symIdx].ElemRec;

  depth := SymTR[symIdx].DynDepth;
  { LOCKED variant: every consumer of a dyn-array descriptor on x86-64 walks it
    with the codegen heap lock held. }
  baseKind := ManagedElemKindLocked(SymTR[symIdx].ElemTk, SymTR[symIdx].ElemRec);

  if depth > 1 then
    elSize := TARGET_PTR_SIZE
  else
  begin
    if (baseKind = 1) or (baseKind = 4) then
      { string handle or COM interface reference — one pointer either way }
      elSize := TARGET_PTR_SIZE
    else if baseKind = 3 then
      elSize := UClsSize_[SymTR[symIdx].ElemRec - REC_UCLASS_BASE]
    else if TypeIsFrozenString(IntToTypeKind(SymTR[symIdx].ElemTk)) and
            (SymStrCap[symIdx] > 0) then
      { A FROZEN STRING IS THE ONE ELEMENT KIND TypeStorageSize CANNOT ANSWER --
        it reports a pointer width for a slot that is prefix + capacity, rounded
        to the prefix's alignment. This descriptor is what PXXDynSetLen
        ALLOCATES with, while the index path strides by DynElemSize, which has
        always asked FrozenStrSlotSize. The two disagreed, so every row of
        `array of array of string[10]` was allocated short and the last element
        of each row was written past the end of its own block.

        It has been wrong since the descriptor existed and it went VISIBLE when
        the slot gained alignment padding: at 18 bytes strided against 16
        allocated the overrun was 6 bytes and landed in the allocator's rounding
        slack, so the values row passed. At 24 against 16 the overrun is 24 and
        lands in the NEXT row. A latent under-allocation whose only symptom was
        that it had not been noticed yet.
        bug-a-storing-into-an-element-of-an-array-of-frozen-strings-bus-errors-on-xtensa }
      elSize := FrozenStrSlotSize(IntToTypeKind(SymTR[symIdx].ElemTk),
                                  SymStrCap[symIdx])
    else
      elSize := TypeStorageSize(IntToTypeKind(SymTR[symIdx].ElemTk),
                                SymTR[symIdx].ElemRec);
    { fixed-array ROW element (`array of T`, T a named fixed array): stride =
      whole row (bug-pascal-openarray-of-array-param-marshal). baseKind 0 only —
      managed row elements are rejected at parse. }
    if SymDynElemRowLen[symIdx] > 0 then
      elSize := elSize * SymDynElemRowLen[symIdx];
  end;
  AnonDynArrayElSize[anonIdx] := elSize;

  for i := 0 to 19 do
  begin
    DataEnsure(1);
    Data[DataLen] := 0;
    Inc(DataLen);
  end;

  SymRTTIOff[symIdx] := AnonDynArrayOff[anonIdx];
  RttiRoMark(AnonDynArrayOff[anonIdx], DataLen);   { never written at run time: RTTI for placement, so a record layout it points at can go to flash too. feature-a-a-table-filled-at-startup-is-sram-that-could-have-been-flash }
  Inc(AnonDynArrayCount);
  Result := SymRTTIOff[symIdx];
end;

{ ELEMENT SIZE FOR AN IR_SETLEN_DYN TARGET -- one answer, because there were
  two and they disagreed. The portable path (GetOrAllocNodeDynDesc, used by
  every cross backend) and x86-64's INLINE IR_SETLEN_DYN arm each derived the
  stride from the node, and only the portable one knew that a frozen string's
  slot is prefix + capacity rather than a pointer width. x86-64 therefore
  allocated 8 bytes per element for an `array of array of string[10]` whose
  index path strides by 24, and the last element of every row was written past
  the end of its own block.

  The overrun was 6 bytes and landed in the allocator's rounding slack while the
  slot was 18 bytes; it became 24 bytes -- into the next row -- when the slot
  gained its alignment padding. A latent under-allocation whose only symptom was
  that nothing had stepped on it yet.

  This is the third copy of one decision (DynElemSize in ir.inc is the first,
  for the INDEX path); collapsing all three wants the descriptor machinery
  reworked and is not this fix.
  bug-a-storing-into-an-element-of-an-array-of-frozen-strings-bus-errors-on-xtensa }
function SetLenDynElemSize(depth, baseTk, baseRec, symIdx, nodeCap: Integer): Integer;
{ Per-element stride for a SetLength/whole-store on a dynamic array. TWO
  capacity carriers, because a frozen string's stride is NOT a function of its
  kind and the two rootings record it in different places: a SYMBOL root has
  SymStrCap, a FIELD- or NESTED-rooted target has none and must be handed the
  capacity on the IR node (IRSetLenBaseCap, written at the three non-symbol
  lowering sites in ir.inc).

  The node carrier used to be absent and the field arm fell through to the
  kind-only answer -- a pointer width. That was the SMALLER half of a matched
  pair of wrongs: the STORE path (DynElemSize, via NodeDynBaseStrCap) had the
  same hole at declaration time, so both halves under-strode together and
  malloc granularity absorbed the overrun. Fixing only the declaration made it
  FATAL rather than merely wrong -- `SetLength(r.row, 1); r.row[0] := <26
  chars>` over `array of string[20]` then stored 28 bytes into an 8-byte
  element and the NEXT allocation took the SIGSEGV, a crash whose cause is two
  statements earlier. Measured 2026-09-03 on x86-64 in the default mode.
  So this arm is not free to stay kind-only once the declaration is honest.
  bug-a-a-frozen-dynamic-array-field-records-a-junk-element-capacity }
var slElemCap: Integer;
begin
  slElemCap := 0;
  if symIdx >= 0 then slElemCap := SymStrCap[symIdx] else slElemCap := nodeCap;
  if depth > 1 then
    Result := TARGET_PTR_SIZE
  else if IntToTypeKind(baseTk) = tyRecord then
    Result := RecSize(baseRec)
  else if TypeIsFrozenString(IntToTypeKind(baseTk)) and (slElemCap > 0) then
    Result := FrozenStrSlotSize(IntToTypeKind(baseTk), slElemCap)
  else
    { Still reachable and still deliberate: a dyn array returned by a CALL has
      no capacity carrier at all (ProcRet* records the element KIND only), so
      NodeDynBaseStrCap leaves 0 and 0 routes here rather than inventing a
      width. The answer is wrong for a frozen element and it is the answer that
      was always given; narrowing it needs a carrier on the return, not a guess
      here. }
    Result := TypeStorageSize(IntToTypeKind(baseTk), baseRec);
end;

{ Descriptor for an IR_SETLEN_DYN target. Symbol root -> reuse the symbol's
  descriptor; field/nested root -> allocate an anonymous 20-byte descriptor from
  the metadata carried on the node (IRC = depth, IRTk = base type, IRSetLenBaseRec
  = base record). Target-independent: shared by all backends. rtti_emit.inc fills
  in the populated descriptor using TARGET_PTR_SIZE. }
function GetOrAllocNodeDynDesc(node: Integer): Integer;
var anonIdx, depth, baseKind, elSize, i, symIdx, baseTk, baseRec: Integer;
begin
  symIdx := Integer(IRIVal[node]);
  if symIdx >= 0 then
  begin
    { Symbol root. Reusing the SYMBOL's descriptor is only correct when the
      target IS the whole symbol; for a NESTED target (`SetLength(m[0], n)` on
      an `array of array of Integer`) the row has the same base element type but
      ONE FEWER DIMENSION, and the symbol's descriptor says depth 2 with an
      8-byte pointer stride.

      Handing that to PXXDynSetLen made it allocate 5*8 instead of 5*4, copy
      past the end of the old row, and then release the old block as if its
      INTEGERS were sub-array pointers — `PXXDynArrayReleaseDepth(Pointer(7))`,
      i.e. a dereference of address 7. Measured: correct on x86-64, SIGSEGV on
      arm32 and aarch64, silent death on riscv32.

      x86-64 was immune only because its IR_SETLEN_DYN is inline code that
      derives depth and stride from the node itself and never consults this
      function — a per-target divergence that hid a shared-IR bug, which is the
      failure mode devdocs/dev/ir-as-substrate.md is about.
      bug-a-named-dynarray-alias-element-crashes-on-every-cross-target }
    if IRC[node] = SymTR[symIdx].DynDepth then
    begin
      Result := GetOrAllocSymRTTI(symIdx);
      Exit;
    end;
    depth := IRC[node];
    baseTk := SymTR[symIdx].ElemTk;    { the ULTIMATE element type — depth-independent }
    baseRec := SymTR[symIdx].ElemRec;
  end
  else
  begin
    depth := IRC[node];
    baseTk := IRTk[node];
    baseRec := IRSetLenBaseRec[node];
  end;

  if AnonDynArrayCount >= 8192 then Error('too many anonymous dynamic arrays');
  anonIdx := AnonDynArrayCount;
  AnonDynArrayOff[anonIdx] := DataLen;
  AnonDynArrayDepth[anonIdx] := depth;
  AnonDynArrayBaseTk[anonIdx] := baseTk;
  AnonDynArrayBaseRec[anonIdx] := baseRec;

  baseKind := ManagedElemKindLocked(baseTk, baseRec);   { locked walk — see the note in GetOrAllocSymRTTI }

  if (depth = 1) and ((baseKind = 1) or (baseKind = 4)) then
    { string handle or COM interface reference -- one pointer either way }
    elSize := TARGET_PTR_SIZE
  else if (depth = 1) and (baseKind = 3) then
    elSize := UClsSize_[baseRec - REC_UCLASS_BASE]
  else
    elSize := SetLenDynElemSize(depth, baseTk, baseRec, symIdx, IRSetLenBaseCap[node]);
  AnonDynArrayElSize[anonIdx] := elSize;

  for i := 0 to 19 do
  begin
    DataEnsure(1);
    Data[DataLen] := 0;
    Inc(DataLen);
  end;
  RttiRoMark(AnonDynArrayOff[anonIdx], DataLen);   { never written at run time: RTTI for placement, so a record layout it points at can go to flash too. feature-a-a-table-filled-at-startup-is-sram-that-could-have-been-flash }
  Inc(AnonDynArrayCount);
  Result := AnonDynArrayOff[anonIdx];
end;

{ Descriptor for an IR_DYNUNIQUE node. The node already carries the resolved
  element metadata (IRB = depth, IRTk = base type, IRC = base record,
  IRIVal = element size); allocate an anonymous 20-byte descriptor from it.
  Target-independent. }
function GetOrAllocDynUniqueDesc(node: Integer): Integer;
var anonIdx, i: Integer;
begin
  if AnonDynArrayCount >= 8192 then Error('too many anonymous dynamic arrays');
  anonIdx := AnonDynArrayCount;
  AnonDynArrayOff[anonIdx] := DataLen;
  AnonDynArrayDepth[anonIdx] := IRB[node];
  AnonDynArrayBaseTk[anonIdx] := IRTk[node];
  AnonDynArrayBaseRec[anonIdx] := IRC[node];
  AnonDynArrayElSize[anonIdx] := Integer(IRIVal[node]);
  for i := 0 to 19 do
  begin
    DataEnsure(1);
    Data[DataLen] := 0;
    Inc(DataLen);
  end;
  RttiRoMark(AnonDynArrayOff[anonIdx], DataLen);   { never written at run time: RTTI for placement, so a record layout it points at can go to flash too. feature-a-a-table-filled-at-startup-is-sram-that-could-have-been-flash }
  Inc(AnonDynArrayCount);
  Result := AnonDynArrayOff[anonIdx];
end;

procedure EmitDynArrayReleaseLockedForSym(symIdx: Integer);
var procIdx: Integer;
begin
  procIdx := FindProc('PXXDynArrayRelease');
  if procIdx < 0 then Error('compiler error: PXXDynArrayRelease not found');

  EmitAsmX64(['mov rdi, rax', 'mov rsi, @data', GetOrAllocSymRTTI(symIdx)]);
  EmitCallProc(procIdx);
end;

procedure EmitDynArrayReleaseForSym(symIdx: Integer);
begin
  EmitAcquireHeapLock;
  EmitDynArrayReleaseLockedForSym(symIdx);
  EmitReleaseHeapLock;
end;

procedure EmitDynArrayReleaseLockedForNode(node: Integer);
{ rax = dynamic-array data pointer. Element-aware release using a descriptor
  derived from the node's own metadata (IRC = depth, IRTk = base type,
  IRSetLenBaseRec = base record), for a non-symbol target such as a record/class
  field. Caller holds the heap lock when threading is enabled. }
var procIdx: Integer;
begin
  procIdx := FindProc('PXXDynArrayRelease');
  if procIdx < 0 then Error('compiler error: PXXDynArrayRelease not found');
  EmitAsmX64(['mov rdi, rax', 'mov rsi, @data', GetOrAllocNodeDynDesc(node)]);
  EmitCallProc(procIdx);
end;

procedure EmitDynArrayReleaseForNode(node: Integer);
begin
  EmitAcquireHeapLock;
  EmitDynArrayReleaseLockedForNode(node);
  EmitReleaseHeapLock;
end;

procedure EmitBytesCmpStubs;
{ Two leaf routines for the string comparisons: rcx bytes at rsi against as many
  at rdi, the answer in the flags as `repe cmpsb` leaves them (Z when all are
  equal; for BytesOrder also the unsigned order of the first two that differ).
  They clobber rax, rcx, and BytesOrder rsi and rdi, all dead at every caller.
  The string instruction costs some 27 ns to start, whatever the length: three
  `if op = 'xx'` tests took longer than the rest of a small routine. }
begin
  BytesEqAddr := CodeLen;
  AsmScopeBegin;
  EmitAsmX64([
    'cmp rcx, 8',
    'jb short small',
    'more:',                       { from the end down, eight at a time }
    'mov rax, [rsi+rcx-8]',
    'cmp rax, [rdi+rcx-8]',
    'jne short out',
    'sub rcx, 8',
    'cmp rcx, 8',
    'ja short more',
    'mov rax, [rsi]',              { the first eight, seen in part already }
    'cmp rax, [rdi]',
    'out:',
    'ret',
    'small:',
    'test rcx, 4',
    'jz short two',
    'mov eax, [rsi]',
    'cmp eax, [rdi]',
    'jne short out',
    'mov eax, [rsi+rcx-4]',
    'cmp eax, [rdi+rcx-4]',
    'ret',
    'two:',
    'test rcx, rcx',
    'jz short out',
    'mov al, [rsi]',
    'cmp al, [rdi]',
    'jne short out',
    'mov al, [rsi+rcx-1]',
    'cmp al, [rdi+rcx-1]',
    'jne short out',
    'shr rcx, 1',                  { the middle one of one, two or three }
    'mov al, [rsi+rcx]',
    'cmp al, [rdi+rcx]',
    'ret']);
  AsmScopeEnd;
  BytesOrderAddr := CodeLen;
  AsmScopeBegin;
  EmitAsmX64([
    'more:',
    'cmp rcx, 8',
    'jb short small',
    'mov rax, [rsi]',
    'cmp rax, [rdi]',
    'jne short diff',
    'add rsi, 8',
    'add rdi, 8',
    'sub rcx, 8',
    'jmp short more',
    'diff:',
    'mov rcx, [rdi]']);
  EmitB($48); EmitB($0F); EmitB($C8);              { bswap rax }
  EmitB($48); EmitB($0F); EmitB($C9);              { bswap rcx }
  EmitAsmX64([
    'cmp rax, rcx',
    'out:',
    'ret',
    'small:',
    'test rcx, rcx',
    'jz short out',
    'mov al, [rsi]',
    'cmp al, [rdi]',
    'jne short out',
    'add rsi, 1',
    'add rdi, 1',
    'sub rcx, 1',
    'jmp short small']);
  AsmScopeEnd;
end;

procedure EmitAnsiStrFromLiteral;
var procIdx: Integer;
begin
  AnsiStrFromLiteralAddr := CodeLen;
  { Shim: keep the historical blob contract (rdi = len, rsi = src, every GPR
    except rax preserved) but delegate the body to the Pascal helper in
    builtin.pas. rdi/rsi are already the internal call convention's first two
    argument registers, so no marshalling is needed. The callee may clobber
    any caller-visible scratch register, hence the full save set (mirrors
    EmitHeapAllocLocked). The lock wraps the whole call in threadsafe mode. }
  EmitAsmX64([
    'push rbx', 'push rcx', 'push rdx', 'push rsi', 'push rdi',
    'push r8', 'push r9', 'push r10', 'push r11'
  ]);

  EmitAcquireHeapLock;
  procIdx := FindProc('PXXStrFromLit');
  if procIdx < 0 then Error('compiler error: PXXStrFromLit helper not found in builtin unit');
  EmitCallProc(procIdx);       { rax = managed string pointer (or nil) }
  EmitReleaseHeapLock;

  EmitAsmX64([
    'pop r11', 'pop r10', 'pop r9', 'pop r8',
    'pop rdi', 'pop rsi', 'pop rdx', 'pop rcx', 'pop rbx',
    'ret'
  ]);
  EmitBytesCmpStubs;
end;

procedure EmitCodeAbsToRdx(targetOff: Integer);
{ rdx := absolute runtime address of code offset targetOff, via the call/pop
  trick (position-independent). Clobbers rdx only.

  THE DELTA IS A CODE->CODE REFERENCE AND IS RECORDED AS ONE. It was not until
  2026-09-22, and that is what refused the `--dce`-at-default-`-O2` promotion
  twice: the imm32 is fixed at emit time, so with no CodeRef the pass neither
  protects the target's bytes nor re-aims the delta when it compacts the gap.
  Only a site with a droppable body BETWEEN the pop and the target breaks,
  which is why three of the five survived and read as "installed-only handlers
  are fine". Measured at HEAD: `--fpc-float-errors` div0 gave rc 139 where 208
  is owed and `--fpc-mem-errors` nilread gave 139 for 216, both correct under
  `--no-dce`, and the four deltas in the two binaries were BYTE-IDENTICAL while
  the code around them had moved.

  The slot's shape is `target - anchor` with the anchor the address the `call`
  pushed -- the SAME shape as xtensa's long form, which is why PatchCodeRefSlot
  re-aims it with the arm that was already there rather than a new one.

  THE ADD IS HAND-EMITTED RATHER THAN ASKED OF EmitAsmX64, and the reason is
  the patch and not the bytes: a slot whose WIDTH is chosen by an assembler
  that may pick an imm8 form is not a slot, and a 4-byte Patch32 over a 3-byte
  instruction corrupts whatever follows it, silently. Measured, the text
  assembler does emit `48 81 C2 imm32` here for every delta in the tree, so
  this is byte-identical to what it produced -- but that is a fact about today's
  assembler, and this site now depends on it being a fact. `48 81 C2 id` is
  REX.W + 81 /0 with mod=11 rm=rdx. The i386 twin EmitCodeAbsToEax386 has
  hand-emitted for the same reason all along. }
var anchor: Integer;
begin
  EmitB($E8); EmitI32(0);                             { call +0 (pushes next-insn addr) }
  anchor := CodeLen;                                  { what the call pushed = pop's own addr }
  EmitAsmX64(['pop rdx']);
  EmitB($48); EmitB($81); EmitB($C2);                 { add rdx, imm32 }
  RecordCodeRefFull(CodeLen, targetOff, 0, anchor);   { linkReg 0: this slot does not link }
  EmitI32(targetOff - anchor);
end;

procedure EmitSigGroupBaseX64(useR8: Boolean);
{ rax (or r8) := the address of the four parked signal fields for THIS thread.

  A SPECIALIZATION OF EmitStatusSlotX64, NOT A SECOND MECHANISM -- it asks the
  same StatusSlotTlsIndex the single-slot accessor does, so there is exactly one
  place that decides per-thread vs process-wide. It exists for the two sites
  that need the base to SURVIVE a load: the dispatch stub writes four fields in
  a row, and the --fpc-mem-errors decoder reads one, BRANCHES, then reads
  another from inside the same label-bearing block. Everywhere else -- one slot,
  no surviving base -- uses EmitStatusSlotX64 and is one instruction.

  Every site downstream addresses a field as base + (BSS_SIG_x - BSS_SIG_CODE),
  which is why EnsureSignalBss allocates the four contiguously in the SAME ORDER
  as TLS_SLOT_SIG_CODE.._NUM and asserts it: one offset expression, correct in
  both modes, so the mode is invisible. Clobbers only the destination.

  rax and r8 are the only destinations, and their modrm byte is the same ($04)
  because r8 and 7 = 0. }
var t: Integer;
begin
  t := StatusSlotTlsIndex(BSS_SIG_CODE);
  if t >= 0 then
  begin
    { mov <dst>, gs:[0] -- the block's own address, the self-pointer convention
      IR_TLSBASE reads. The BASE is needed here, not a slot, so this is the one
      place that still pays the extra load. }
    if useR8 then EmitTlsSelfLoad(8) else EmitTlsSelfLoad(0);
    if useR8 then EmitAsmX64(['add r8, %', 8 * t])
    else EmitAsmX64(['add rax, %', 8 * t]);
  end
  else
  begin
    if useR8 then EmitAsmX64(['mov r8, @glob', BSS_SIG_CODE])
    else EmitAsmX64(['mov rax, @glob', BSS_SIG_CODE]);
  end;
end;

procedure EmitSignalRuntime;
{ Default-on signal support, x86-64 Linux (feature-signal-handlers, first
  slice; --no-signals opts out). Three stubs + a 64-slot hook table in BSS:

  - restorer: SA_RESTORER target, plain rt_sigreturn (x86-64 has no kernel
    auto-restorer for rt_sigaction handlers).
  - dispatch: the installed handler for every signal we manage. Kernel plain
    handler ABI (edi = signal number). A registered hook proc is called
    (parameterless Pascal proc; runs in signal context — the kernel restores
    the full interrupted register file on rt_sigreturn, so no saving here);
    with no hook the signal is reverted to its default disposition and
    re-raised, so an unhandled SIGINT/SIGTERM still terminates with proper
    killed-by-signal status.
  - sethook/install: SetSignalHandler entry (edi = sig, rsi = handler; store
    the hook slot, fall through) and the plain installer (edi = sig; build
    struct sigaction {dispatch, SA_RESTORER|SA_RESTART, restorer, 0} in BSS
    scratch, rt_sigaction). SA_RESTART keeps interrupted blocking syscalls
    transparent to programs whose hook returns.

  The program entry installs dispatch for SIGINT(2) and SIGTERM(15). Hooks for
  any other signal 1..64 install on the first SetSignalHandler call. }
begin
  { The alt stack's storage (BSS_SIG_ALTSTK / _ALTSS) moved OUT of this emitter
    on 2026-08-21, when the other four hosted targets started registering one
    too — allocating it in ONE arch's emitter is exactly how it read 0, aliased
    onto BSS[0], in every other. It went to EnsureSignalBss then and to its own
    EnsureSignalAltStack at `16ebf18ce` (2026-09-18), so that it is reserved iff
    a runtime is emitted; this sentence named EnsureSignalBss until 2026-09-22,
    which sent anyone grepping for the allocation to a function that no longer
    performs it. The constant's own comment in defs.inc carried the identical
    stale referent and was found only by grepping for SIG_ALTSTACK_SIZE — two
    spellings of one claim, neither reachable from the other.

    BSS_SIG_NUM used to be allocated HERE too, on the reasoning that x86-64 was
    its only writer. That reasoning expired the moment a second target parked the
    number, and it expired the same way the alt stack's did: a slot allocated by
    ONE arch's emitter is 0 on every other, i.e. aliased onto BSS[0]. It now
    lives in EnsureSignalBss with the other four dispatch-parked slots. }

  { --- restorer --- }
  SigRestorerAddr := CodeLen;
  { syscall_raw, NOT syscall: rt_sigreturn restores the whole context from the
    signal frame at a fixed offset from rsp, so it must be the bare instruction
    even under --rtl-libc, where every other kernel entry becomes a call into
    the libc thunk. Routing it through the thunk is a SIGSEGV on the first
    signal delivered, in a build whose hello-world, div0 path and syscall count
    all look perfect. }
  EmitAsmX64(['mov rax, 15', 'syscall_raw']);      { rt_sigreturn }

  { --- dispatch (SA_SIGINFO ABI: edi = sig, rsi = siginfo_t*, rdx = ucontext_t*) --- }
  SigDispatchAddr := CodeLen;
  { Park si_code / si_addr / ucontext* BEFORE anything else, while the kernel's
    argument registers are still live — the hook is a parameterless Pascal proc
    (that ABI is deliberately unchanged, so every existing SetSignalHandler user
    keeps working), so slots are how it learns anything about the fault.

    siginfo_t on x86-64: si_signo(0), si_errno(4), si_code(8), then the union at
    16 — si_addr for the fault signals. si_code is a signed int, so sign-extend:
    the SI_* kernel codes are NEGATIVE (SI_USER=0, SI_QUEUE=-1, SI_TIMER=-2...)
    and a zero-extended load would answer 4294967294 for SI_TIMER.

    rsi may be nil in principle (a handler installed without SA_SIGINFO by other
    means); the null check costs two bytes and turns a would-be handler-time
    SIGSEGV into a zeroed slot. }
  { r8 = where THIS THREAD's four fields live. The stores below are then
    identical whether that is the TLS block or the process-wide group, which is
    the whole point of allocating the two in the same order. r8 is free here:
    the kernel enters a handler with only edi/rsi/rdx meaningful. }
  EmitSigGroupBaseX64(True);
  EmitAsmX64([
    'mov eax, edi',                                   { the signal number... }
    'mov [r8+%], rax', BSS_SIG_NUM - BSS_SIG_CODE,    { ...zero-extended; valid for every }
    'mov [r8+%], rdx', BSS_SIG_CTX - BSS_SIG_CODE,    { signal, unlike si_code/si_addr }
    'mov [r8+%], rsi', BSS_SIG_INFO - BSS_SIG_CODE,   { siginfo_t* itself, for SA_SIGINFO C handlers }
    'test rsi, rsi',
    'jz .nosi',
    'mov eax, [rsi+8]',                               { si_code (32-bit, zero-extended) }
    'shl rax, 32',                                 { ...sign-extend it: the mini-assembler }
    'sar rax, 32',                                 { has no movsxd, and shl/sar is exact }
    'mov [r8+0], rax',                             { BSS_SIG_CODE is the group's first field }
    'mov rax, [rsi+16]',                              { si_addr }
    'mov [r8+%], rax', BSS_SIG_ADDR - BSS_SIG_CODE,
    'jmp .go',
    '.nosi:',
    'xor eax, eax',
    'mov [r8+0], rax',
    'mov [r8+%], rax', BSS_SIG_ADDR - BSS_SIG_CODE,
    '.go:'
  ]);
  EmitAsmX64([
    'cmp edi, 1',
    'jb .out',
    'cmp edi, 64',
    'ja .out',
    'mov rax, @glob', BSS_SIG_HOOKS,
    'mov edx, edi',
    'sub rdx, 1',
    'add rdx, rdx',                                   { *8: slot offset }
    'add rdx, rdx',
    'add rdx, rdx',
    'add rax, rdx',
    'mov rax, [rax]',
    'test rax, rax',
    'jz .dfl',
    'call rax',                                       { user hook; returning resumes the program }
    '.out:',
    'ret',                                            { -> restorer -> rt_sigreturn }
    '.dfl:',
    { no hook: revert to default disposition and re-raise. The signal is
      blocked during this handler, so the re-raised one is delivered (with
      default = terminate) right after rt_sigreturn unblocks it. }
    'mov rcx, @glob', BSS_SIG_SCRATCH,
    'xor edx, edx',
    'mov [rcx], rdx',                                 { handler = SIG_DFL }
    'mov [rcx+24], rdx'                               { mask = 0 }
  ]);
  EmitAsmX64(['mov edx, 0x04000000',                { flags = SA_RESTORER }
    'mov [rcx+8], rdx']);
  EmitCodeAbsToRdx(SigRestorerAddr);
  EmitAsmX64([
    'mov [rcx+16], rdx',                              { restorer }
    'mov rsi, rcx',
    'xor edx, edx',
    'mov r10, 8',                                  { sigsetsize }
    'mov rax, 13',                                 { rt_sigaction(sig, act, nil, 8) }
    'syscall',
    'mov esi, edi',                                   { kill(getpid(), sig) }
    'mov rax, 39',                                 { getpid }
    'syscall',
    'mov rdi, rax',
    'mov rax, 62',                                 { kill }
    'syscall',
    'ret'
  ]);

  { --- sethook (edi = sig, rsi = handler), falls through into install --- }
  SigSetHookAddr := CodeLen;
  EmitAsmX64([
    'mov rcx, @glob', BSS_SIG_HOOKS,
    'mov edx, edi',
    'sub rdx, 1',
    'and rdx, 63',                                 { keep the store in-table; dispatch bounds-checks reads, the kernel rejects a bad sig below }
    'add rdx, rdx',
    'add rdx, rdx',
    'add rdx, rdx',
    'add rcx, rdx',
    'mov [rcx], rsi'
  ]);

  { --- install (edi = sig) --- }
  SigInstallAddr := CodeLen;
  { sigaltstack FIRST. Without it a stack-overflow SIGSEGV is unhandleable: the
    fault happens because there is no stack left, so pushing a signal frame onto
    the faulting stack faults again and the kernel kills the process outright —
    measured, exit 139 with the hook never entered. SA_ONSTACK below is the
    other half; neither works alone.

    Every install asks the kernel (one query) rather than keeping a "have we
    done this yet" flag, and registers only when the thread has none: see
    below. Note the stack is
    PER-THREAD — a hook installed from a clone(2) thread gets the main thread's
    registration only, which is item 2 of this ticket and not addressed here.

    rdi carries the signal number into the rt_sigaction below, so it is parked
    in r8 across the call rather than reloaded. }
  { ONLY WHEN THE THREAD HAS NONE. A C program that set its own alternate
    stack (sigaltstack, then sigaction with SA_ONSTACK) had it replaced by
    this one at the install, so its handler ran on pxx's stack and its
    ucontext's uc_stack named pxx's (Rainyday's altstacktest). So the
    current one is read back first (into the same stack_t) and pxx's is
    registered only if ss_flags has SS_DISABLE (2). A Pascal program has
    none of its own, so its first install registers as before.
    bug-a-the-signal-runtime-owns-the-alternate-stack-a-c-program-sets }
  EmitAsmX64([
    'mov r8, rdi',
    'xor edi, edi',                                   { new = nil }
    'mov rsi, @glob', BSS_SIG_ALTSS,                  { old = &ss }
    'mov rax, 131',                                { sigaltstack (query) }
    'syscall',
    'mov rcx, @glob', BSS_SIG_ALTSS,
    'test rax, rax',
    'jnz .sigaltreg',                                 { query failed: register anyway }
    'test byte [rcx+8], 2',                           { SS_DISABLE? }
    'jz .sigaltkeep',                                 { a stack is set: keep it }
    '.sigaltreg:',
    'mov rdx, @glob', BSS_SIG_ALTSTK,
    'mov [rcx], rdx',                                 { ss_sp = base of the buffer }
    'xor edx, edx',
    'mov [rcx+8], rdx',                               { ss_flags = 0 }
    'mov rdx, %', SIG_ALTSTACK_SIZE,
    'mov [rcx+16], rdx',                              { ss_size }
    'mov rdi, rcx',
    'xor esi, esi',                                   { old = nil }
    'mov rax, 131',                                { sigaltstack }
    'syscall',
    '.sigaltkeep:',
    'mov rdi, r8'
  ]);
  EmitAsmX64(['mov rcx, @glob', BSS_SIG_SCRATCH]);
  EmitCodeAbsToRdx(SigDispatchAddr);
  EmitAsmX64(['mov [rcx], rdx']);                     { handler = dispatch }
  EmitAsmX64(['mov edx, 0x1C000004',                { flags = SA_RESTORER or SA_RESTART or SA_SIGINFO or SA_ONSTACK }
    'mov [rcx+8], rdx']);
  { SA_SIGINFO ($04) is what makes the kernel pass siginfo_t*/ucontext_t* in
    rsi/rdx — without it the fault CAUSE is unknowable (si_code is the only
    carrier; see BSS_SIG_CODE). x86-64 keeps SA_RESTORER + rt_sigreturn either
    way, which is why this slice is x86-64-only: i386 and arm32 pick the signal
    FRAME SHAPE by SA_SIGINFO rather than by which syscall installed the
    handler, so setting it there without flipping their restorers from
    sigreturn(119) to rt_sigreturn(173) restores a garbage context (pc=sp=lr=0,
    instant SIGSEGV — observed at b371). Their install sites are untouched
    here. }
  EmitCodeAbsToRdx(SigRestorerAddr);
  EmitAsmX64([
    'mov [rcx+16], rdx',                              { restorer }
    'xor edx, edx',
    'mov [rcx+24], rdx',                              { mask = 0 }
    'mov rsi, rcx',
    'xor edx, edx',
    'mov r10, 8',
    'mov rax, 13',                                 { rt_sigaction(sig, act, nil, 8) }
    'syscall',
    'ret'
  ]);
end;

procedure EmitIoLockStubs;
{ --threadsafe statement-atomic console I/O (feature-threadsafe-io-serialization).
  Reentrant owner-tid spinlock: BSS_IO_OWNER holds the owning thread id (0 =
  free), BSS_IO_DEPTH the owner's nesting depth — so a write argument calling a
  function that itself writes cannot self-deadlock. The owner tid comes from the
  thread's TLS block when the block is provably its own, and from a gettid
  syscall otherwise -- see the acquire path;
  x86 total-store-order gives the store-release /
  cmpxchg-acquire semantics for free. Clobbers rax/rcx/rsi/r11 — called only at
  statement boundaries, where no evaluation registers are live. }
var spinStart: Integer;
begin
  AsmScopeBegin;
  IOLockAddr := CodeLen;
  { ---- the owner tid, from TLS when the block is provably ours ----
    This used to be an unconditional gettid SYSCALL PER I/O STATEMENT: measured
    at 43% of a 400k-Writeln run, one third of all syscalls. The cached tid in
    slot TLS_SLOT_TID replaces it -- but ONLY behind the stack-bounds check,
    because the thread pointer is inherited across clone and a thread we did not
    create (glibc pthread_create; test_multithreading has done exactly this for
    months) reads the block of whoever created it. Taking that thread's tid
    would answer "the lock is already mine" for a lock this thread does not
    hold: silent loss of mutual exclusion, in the primitive whose entire job is
    mutual exclusion. No content check catches it -- inheritance reproduces the
    block byte for byte -- so the test is the one thing inheritance cannot fake,
    the reader's own rsp against the bounds the block's owner recorded.
    A miss (a foreign thread, a handler on the sigaltstack, or bounds nobody
    filled) falls through to gettid: correct, just not faster.
    feature-a-io-lock-owner-from-tls-not-gettid }
  if TlsMainInstalled then
  begin
    { mov rsi, gs:[0] -- the block, through the self-pointer convention
      IR_TLSBASE reads. Guarded by TlsMainInstalled and not by a runtime test:
      with --emit-obj/--shared there is no ELF entry, nothing installed a base,
      and this load would take address 0 rather than return one. }
    EmitTlsSelfLoad(6);
    EmitAsmX64([
      'mov rcx, rsp',
      'cmp rcx, [rsi+%]', 8 * TLS_SLOT_STACK_LO,
      'jb .iogettid',
      'cmp rcx, [rsi+%]', 8 * TLS_SLOT_STACK_HI,
      'jae .iogettid',                 { HI = 0 (bounds unset) always lands here }
      'mov rsi, [rsi+%]', 8 * TLS_SLOT_TID,
      'jmp .iohaveowner',
      '.iogettid:',
      'mov eax, 186',               { gettid }
      'syscall',
      'mov rsi, rax',
      '.iohaveowner:'
    ]);
  end
  else
    EmitAsmX64([
      'mov eax, 186',               { gettid }
      'syscall',
      'mov rsi, rax'
    ]);
  EmitAsmX64(['cmp [@glob], rsi', BSS_IO_OWNER]);
  { `je` over the whole spin block, PATCHED rather than hand-counted. It was
    'je +19' with an assertion that the block is exactly 19 bytes, and that
    assertion fired the moment EmitGlobRef started emitting rip-relative
    operands: the cmpxchg below loses its SIB byte, so the block is 18. A
    hand-counted displacement over a block containing a global reference is a
    length assumption about the ENCODER, and this one was at least honest
    enough to assert -- the sibling in EmitIoUnlock was not. }
  EmitAsmX64(['jz short ioLockJePatch']);
  spinStart := CodeLen;
  EmitAsmX64(['xor eax, eax', 'mov rcx, rsi']);
  { lock cmpxchg [BSS_IO_OWNER], rcx — expect 0 (free), take with our tid.
    Raw bytes: no cmpxchg in the text-assembler table yet. }
  EmitB($F0); EmitB($48); EmitB($0F); EmitB($B1); EmitB($0C); EmitB($25); EmitGlobRef(BSS_IO_OWNER);
  EmitAsmX64(['je +2']);               { got it -> depth bump }
  EmitB($EB); EmitRel8(spinStart);     { jmp back to the spin retry }
  EmitAsmX64(['ioLockJePatch:']);            { ...and now the forward je knows the size }
  EmitAsmX64([
    'inc qword [@glob]', BSS_IO_DEPTH,
    'ret'
  ]);

  IOUnlockAddr := CodeLen;
  EmitAsmX64(['dec qword [@glob]', BSS_IO_DEPTH]);
  { Was 'jnz +10' over a clear hand-counted as 10 bytes: `xor ecx, ecx` (2) plus
    an absolute-operand store (8). The store is 7 bytes once EmitGlobRef emits
    the rip-relative form, so +10 would have landed one byte PAST the `ret`,
    inside whatever follows. Nothing asserted it -- the spin block above at
    least had a size check, this had a comment. Patched, so the question does
    not arise again. }
  EmitAsmX64(['jnz short ioUnlockJnzPatch']);
  EmitAsmX64([
    'xor ecx, ecx',
    'mov [@glob], rcx', BSS_IO_OWNER   { release: plain store is a release on x86 }
  ]);
  EmitAsmX64(['ioUnlockJnzPatch:']);
  EmitAsmX64(['ret']);
  AsmScopeEnd;
end;

procedure EnsureSignalBss;
{ The signal runtime's STORAGE, allocated next to the only code that reads it —
  the lesson EmitIoLockStubsForTarget records one function below ("Splitting the
  two is what turned the first fix into a second bug"). Only the Pascal driver
  ever allocated these, so in every other frontend BSS_SIG_HOOKS / _CODE / _ADDR
  / _CTX were 0, i.e. all aliased onto the same eight bytes.

  Allocated even under --no-signals: the signal-info builtins still lower to
  these slots (ir.inc, IRC 2/3/4), and a 0 offset there would read BSS[0].
  Idempotent, so a driver may call it early and the runtime emitter late. }
begin
  if SigBssAllocated then Exit;
  SigBssAllocated := True;
  { The handler table and the dispatch scratch are read ONLY by the per-arch
    signal runtime emitters, which run only under TargetHasSignalRuntime, and
    every signal-install builtin is refused by the parser under the same
    predicate. Where it is false -- every ESP build, wasm32 -- they were 544
    bytes of BSS nothing touched, and on ESP BSS is SRAM, in EVERY object of a
    multi-object kernel. -1 is not an offset, so a stray reader faults loudly
    in review rather than aliasing BSS[0]. The four parked fields below stay:
    the signal-info builtins lower to them on every target.
    bug-esp-every-freestanding-object-carries-544-bytes-of-signal-bss }
  if TargetHasSignalRuntime then
  begin
    BSS_SIG_HOOKS   := BSSSize; Inc(BSSSize, 64 * 8);
    BSS_SIG_SCRATCH := BSSSize; Inc(BSSSize, 32);
  end
  else
  begin
    BSS_SIG_HOOKS   := -1;
    BSS_SIG_SCRATCH := -1;
  end;
  BSS_SIG_CODE    := BSSSize; Inc(BSSSize, 8);
  BSS_SIG_ADDR    := BSSSize; Inc(BSSSize, 8);
  BSS_SIG_CTX     := BSSSize; Inc(BSSSize, 8);
  { The signal NUMBER. Moved here from x86-64's EmitSignalRuntime on 2026-08-31,
    when the other four hosted targets started parking it — the third time this
    exact move has been needed (BSS_SIG_HOOKS/_CODE/_ADDR/_CTX out of the Pascal
    driver, then _ALTSTK/_ALTSS out of x86-64's emitter, now this). Allocating a
    slot beside its first writer rather than beside ALL its writers is the bug;
    "x86-64 is still its only target" is a fact with an expiry date, and the
    comment saying so was true when written and wrong by the time it mattered. }
  BSS_SIG_NUM     := BSSSize; Inc(BSSSize, 8);
  { The kernel's siginfo_t pointer, for a C handler installed with SA_SIGINFO
    (crtl's sigaction): it reads si_status and si_pid, which no field above
    carries. feature-a-crtl-sigaction-cannot-honour-sa-siginfo }
  BSS_SIG_INFO    := BSSSize; Inc(BSSSize, 8);
  { THE FIVE MUST STAY CONTIGUOUS, IN THIS ORDER, AND THE TLS FIVE WITH THEM.
    Every writer and reader addresses them as a group base plus (BSS_SIG_x -
    BSS_SIG_CODE), so that one offset expression is correct whether the base
    is this group or the matching TLS slots (TLS_SLOT_SIG_CODE..._INFO).
    Insert an allocation between them, or move one TLS slot and not the
    others, and the offsets silently address the wrong field -- no error, a
    wrong VALUE, in a handler. Cheap to assert, so asserted -- both halves:
    the TLS half went unchecked until the 2026-11-21 renumbering. }
  if (BSS_SIG_ADDR - BSS_SIG_CODE <> 8) or (BSS_SIG_CTX - BSS_SIG_CODE <> 16) or
     (BSS_SIG_NUM - BSS_SIG_CODE <> 24) or (BSS_SIG_INFO - BSS_SIG_CODE <> 32) or
     (8 * (TLS_SLOT_SIG_ADDR - TLS_SLOT_SIG_CODE) <> BSS_SIG_ADDR - BSS_SIG_CODE) or
     (8 * (TLS_SLOT_SIG_CTX - TLS_SLOT_SIG_CODE) <> BSS_SIG_CTX - BSS_SIG_CODE) or
     (8 * (TLS_SLOT_SIG_NUM - TLS_SLOT_SIG_CODE) <> BSS_SIG_NUM - BSS_SIG_CODE) or
     (8 * (TLS_SLOT_SIG_INFO - TLS_SLOT_SIG_CODE) <> BSS_SIG_INFO - BSS_SIG_CODE) then
    Error('compiler error: the five parked signal fields must be allocated ' +
          'contiguously as CODE, ADDR, CTX, NUM, INFO, in BSS and in the TLS ' +
          'slot map alike -- see TLS_SLOT_SIG_CODE');
  { The signal ALT STACK and its stack_t descriptor. Allocated HERE, for every
    target, rather than inside x86-64's EmitSignalRuntime where they used to
    live — which is the exact bug the rest of this function exists to prevent:
    a slot allocated by one arch's emitter reads 0 on every other arch, i.e.
    aliased onto BSS[0], so the first target to write it would corrupt whatever
    lives there. That was harmless only as long as x86-64 was the sole user of
    SA_ONSTACK; the other four hosted targets now register an alt stack too
    (bug-a-four-hosted-targets-install-signal-handlers-without-an-altstack).

    24 bytes covers stack_t on both widths: { ss_sp, ss_flags, ss_size } is
    8+4(+4 pad)+8 on the 64-bit targets and 4+4+4 on the 32-bit ones.

    SPLIT OUT OF THIS FUNCTION 2026-09-18 -- see EnsureSignalAltStack below.
    It used to be allocated here, unconditionally, justified as "zero-filled
    BSS with no file cost". That is true of a hosted target and FALSE wherever
    BSS is SRAM, which is every ESP build. }
end;

procedure EnsureSignalAltStack;
{ The 32 KB alt stack and its stack_t, reserved ONLY where a handler can
  actually be installed. Separate from EnsureSignalBss because the two have
  different conditions, and collapsing them cost 32,768 bytes of every image.

  WHY THE SLOTS ABOVE STAY UNCONDITIONAL AND THIS DOES NOT. The slots are
  READ by the signal-info builtins (ir.inc, IRC 2/3/4) whether or not a
  handler is ever installed, and a 0 offset there would address BSS[0]. That
  argument is sound and it covers 56 bytes. Nothing addresses the alt stack
  except the runtime that installs it, so where no runtime is emitted the
  reservation has no reader at all.

  Measured 2026-09-18, x86-64 hello world at its 195-byte code floor: bss was
  41,800 bytes of which 32,768 -- 78% -- was this one constant, with
  --no-signals passed and --dce on. On an ESP32-C3 that is 8% of the chip's
  SRAM for a facility the program opted out of.
  bug-a-the-signal-alt-stack-is-32768-bytes-of-unconditional-bss

  THE CONDITION IS THE DISPATCHER'S, NOT A NEW ONE. EmitSignalRuntimeForTarget
  calls this exactly where it is about to emit a runtime -- past
  `if NoSignals then Exit` and under TargetHasSignalRuntime, which is THE
  predicate the five signal sites share. Reserved iff emitted, one place, so a
  new backend cannot forget it the way the old per-arch allocation was
  forgotten four separate times (the history in EnsureSignalBss above).

  Idempotent, like its sibling. }
begin
  if SigAltStackAllocated then Exit;
  SigAltStackAllocated := True;
  BSS_SIG_ALTSTK  := BSSSize; Inc(BSSSize, SIG_ALTSTACK_SIZE);
  BSS_SIG_ALTSS   := BSSSize; Inc(BSSSize, 24);
end;

function TargetHasSignalRuntime: Boolean;
{ Can this build install a POSIX signal handler at all? THE one predicate the
  five signal sites share -- the two dispatchers below and the three parser
  refusals (pasparser_expr.inc, pyparser.inc) -- so they cannot drift apart the
  way they had by 2026-08-30.

  IT ASKS THE PLATFORM, NEVER THE ARCH, and that is the whole content of
  ruling-the-xtensa-signal-exclusion-is-keyed-on-arch-and-the-premise-expired:
  the old xtensa exclusion said "FreeRTOS is not a Unix", which is a fact about
  the PLATFORM that was written as a test on the ARCH back when the two were the
  same thing for xtensa. The hosted profile separated them.

  BUT `not EspBareBoot` IS NOT THAT AXIS ON XTENSA, and the ruling's step 3 got
  this wrong by copying riscv32's spelling rather than its meaning. DerivePlatform
  (compiler.pas:243) reads `if EspBareBoot or (TargetArch = TARGET_XTENSA) then
  TargetPlatform := PLATFORM_ESP` -- xtensa defaults to ESP, so an ordinary
  `--target=xtensa --platform=esp` IDF build has EspBareBoot FALSE. Gating on
  `not EspBareBoot` there would emit a Linux-syscall signal runtime for ESP-IDF
  and CALL its installer at startup. For riscv32 the two spellings coincide
  (bare -> ESP, else POSIX), which is exactly why copying the spelling looked
  safe. TargetPlatform is the axis; EspBareBoot is one input to it, kept here
  only for the pathological `--esp-profile=bare --platform=posix`.

  XTENSA CARRIES A SECOND CONDITION and it is an ABI fact, not a platform one:
  EmitSignalRuntimeXtensa is Call0-only. The signal STUB is the windowed thing
  here, not the unwind: it is entered by the kernel with the call4 convention
  and its own dead-code note records four registers that were read wrong. (Do
  NOT read the old cross-reference to TargetHasProcCleanupFrame here -- that one
  stopped being Call0-only on 2026-09-04, when windowed got the spill-chain
  longjmp. The two conditions had the same shape and were never the same fact.)
  So windowed hosted xtensa still has no signal runtime and must still refuse. Call0 is the default ABI (compiler.pas:862), so this serves the
  default path.

  NoSignals is deliberately NOT folded in. It is an orthogonal user switch with
  its own diagnostic at every call site ("built with --no-signals"), and folding
  it here would replace that message with this one. }
begin
  Result := False;
  if EspBareBoot or (TargetPlatform = PLATFORM_ESP) then Exit;
  { wasm32 has no OS to deliver a signal, and this line was missing until
    2026-09-04, so the predicate answered TRUE for it. Nothing looked wrong:
    EmitSignalRuntimeForTarget's wasm32 arm is deliberately empty, so no runtime
    was emitted either way, and a Pascal program that never mentions signals
    could not tell. What it cost was measured the day crtl's signal bridge
    landed -- PXX_HAS_SIGNALS is derived from this predicate, so pxxcio.pas took
    the LIVE arm of `__pxx_c_signal` on wasm32, emitted IR_SET_SIGNAL, and the
    backend refused the body: 55 sources in the corpus census gained a wasm32
    gap in one commit, from a change that was correct everywhere it looked.

    THE EMPTY DISPATCH ARM IS NOT A SECOND ANSWER TO THIS QUESTION. It is the
    right shape for "emit no runtime" and says nothing about "can this build
    install a handler" -- and because the two agreed by accident on every target
    that had ever asked, the disagreement was invisible until a third consumer
    (the define) asked the predicate directly. A centralised condition has to
    ANSWER for every population that asks it, not just for the ones it was
    written from. } 
  if TargetArch = TARGET_WASM32 then Exit;
  if TargetArch = TARGET_XTENSA then
    Result := (XtensaABI = XTENSA_ABI_CALL0)
  else
    Result := True;
end;

procedure EmitSignalRuntimeForTarget;
{ THE one place that decides which signal runtime a build needs — the sibling of
  EmitIoLockStubsForTarget below, and added for the same reason: the per-arch
  choice used to be spelled out in the Pascal driver (pasparser_*.inc), which is both
  how a backend name leaked into a shared file and how a per-arch decision ends
  up made in one frontend only.

  Every frontend driver reaches this through EmitProgramRuntimeStubsForTarget
  below — do not call it directly, and do not add a tenth private copy.
  (Until 2026-08-21 only the Pascal driver called it, so every other frontend
  shipped with no signal runtime at all: the same gap the I/O lock had, filed
  and fixed as bug-a-only-the-pascal-driver-emits-the-signal-runtime.)

  The two dual-role targets ask TargetHasSignalRuntime rather than testing an
  arch: riscv32 and xtensa are each BOTH an ESP target and a hosted one, and the
  question "is there an OS to deliver a signal" is about the platform. xtensa was
  absent here entirely until 2026-08-30 -- the exclusion was keyed on the arch and
  its premise had expired
  (ruling-the-xtensa-signal-exclusion-is-keyed-on-arch-and-the-premise-expired). }
begin
  EnsureSignalBss;
  if NoSignals then Exit;
  { The 32 KB alt stack, reserved only from here -- past --no-signals and only
    where a handler can exist. Every arm below either emits a runtime or is
    guarded by this same predicate, so "reserved" and "emitted" cannot drift.
    bug-a-the-signal-alt-stack-is-32768-bytes-of-unconditional-bss }
  if TargetHasSignalRuntime then EnsureSignalAltStack;
  if      TargetArch = TARGET_X86_64  then EmitSignalRuntime
{$ifndef PXX_NO_AARCH64}
  else if TargetArch = TARGET_AARCH64 then EmitSignalRuntimeA64
{$endif}
{$ifndef PXX_NO_ARM32}
  else if TargetArch = TARGET_ARM32   then EmitSignalRuntimeArm32
{$endif}
{$ifndef PXX_NO_I386}
  else if TargetArch = TARGET_I386    then EmitSignalRuntime386
{$endif}
  else if TargetArch = TARGET_RISCV32 then
  begin
    if TargetHasSignalRuntime then EmitSignalRuntimeRISCV32;
  end
  else if TargetArch = TARGET_XTENSA then
  begin
    if TargetHasSignalRuntime then EmitSignalRuntimeXtensa;
  end
  else if TargetArch = TARGET_WASM32 then
  begin
    { No signal runtime: a wasm module has no OS to deliver a signal. Written as
      a PRESENT arm with an empty body rather than left to fall through, because
      that is already how this chain spells "this target has no signals" — the
      two ESP arms above are present-but-conditionally-empty via
      TargetHasSignalRuntime. An absent arm and a deliberately empty one are
      indistinguishable from any probe that only compiles the targets that do
      have one. refactor-a-target-dispatch-chains-fail-open }
  end
  else
    Error('compiler error: no signal-runtime decision for target '
          + TargetArchName(TargetArch));
end;

procedure EmitDefaultSignalInstallForTarget;
{ Install the default-managed signals at PROGRAM START. The stubs alone are
  inert: this is the call that makes Ctrl-C graceful. Per-arch because the
  call sequence is, and it lived in the Pascal driver next to the stub choice —
  so the other frontends had neither half.
  bug-a-only-the-pascal-driver-emits-the-signal-runtime }
begin
  { Install the default-managed signals (SIGINT, SIGTERM) at program start —
    graceful Ctrl-C / termination via the dispatch stub (no hook registered =
    redefault + re-raise, so unhandled signals still kill with proper
    killed-by-signal status). }
  if (TargetArch = TARGET_X86_64) and not NoSignals then
  begin
    EmitAsmX64(['mov edi, 2']);   IREmitCodeCall(SigInstallAddr);   { SIGINT }
    EmitAsmX64(['mov edi, 15']);  IREmitCodeCall(SigInstallAddr);   { SIGTERM }
  end;
  if (TargetArch = TARGET_I386) and not NoSignals then
  begin
    EmitB($B8); EmitI32(2);                                            { mov eax, 2 (SIGINT) }
    IREmitCodeCall(SigInstallAddr);
    EmitB($B8); EmitI32(15);                                           { mov eax, 15 (SIGTERM) }
    IREmitCodeCall(SigInstallAddr);
  end;
  if (TargetArch = TARGET_ARM32) and not NoSignals then
  begin
    EmitLoadImmArm32(0, 2);                                            { SIGINT }
    IREmitCodeCall(SigInstallAddr);                                                { bl install }
    EmitLoadImmArm32(0, 15);                                           { SIGTERM }
    IREmitCodeCall(SigInstallAddr);
  end;
  if (TargetArch = TARGET_RISCV32) and not NoSignals and TargetHasSignalRuntime then
  begin
    rv32_addi(reg_a0, reg_zero, 2);                                    { SIGINT }
    EmitRiscv32CallToCode(reg_ra, SigInstallAddr);
    rv32_addi(reg_a0, reg_zero, 15);                                   { SIGTERM }
    EmitRiscv32CallToCode(reg_ra, SigInstallAddr);
  end;
  if (TargetArch = TARGET_XTENSA) and not NoSignals and TargetHasSignalRuntime then
  begin
    { EmitXtensaCallToCode, not xtensa_call0: the installer sits behind the whole
      runtime blob and a program's entry stub may be further from it than call0's
      512 KiB reach -- the same choice the proc-cleanup frame documents. It
      clobbers a0/a9/a10 and preserves a2, which is the argument register here.
      Nothing has returned into a0 yet at program start. }
    xtensa_movi(reg_xtensa_a2, 2);                                     { SIGINT }
    EmitXtensaCallToCode(SigInstallAddr);
    xtensa_movi(reg_xtensa_a2, 15);                                    { SIGTERM }
    EmitXtensaCallToCode(SigInstallAddr);
  end;
  if (TargetArch = TARGET_AARCH64) and not NoSignals then
  begin
    EmitLoadImmA64(0, 2);                                              { SIGINT }
    IREmitCodeCall(SigInstallAddr);
    EmitLoadImmA64(0, 15);                                             { SIGTERM }
    IREmitCodeCall(SigInstallAddr);
  end;
end;

procedure EmitProgramRuntimeStubsForTarget;
{ THE one "finish the runtime" step every frontend driver must call, once, after
  its entry stub and before user code. Add a new per-target runtime stub HERE,
  never in a driver.

  It exists because the drivers kept diverging one stub at a time: the I/O lock
  was spelled out in the Pascal driver and eight frontends shipped without it
  (bug-a-threadsafe-segfaults-on-every-nilpy-program); the fix moved the per-arch
  CHOICE into EmitIoLockStubsForTarget but left every driver to remember the
  CALL, so when the signal runtime got the same treatment it kept the same hole
  (bug-a-only-the-pascal-driver-emits-the-signal-runtime). Two mechanisms serving
  one concept is the smell devdocs/dev/root-cause-over-microfix.md names; this is
  the single step that replaces them. }
begin
  EmitSignalRuntimeForTarget;
  EmitIoLockStubsForTarget;
  EmitRv32LeaveStub;
end;

function SourceMentionsKeyword(const kw: AnsiString): Boolean;
{ Does `Source` contain kw as a whole word, case-insensitively? Used only by
  ApplyTlsUserBytesOption, whose header explains why a TEXT scan rather than a
  token scan and why every mistake here is paid in bytes.

  The word boundary is an economy, not a safety property: without it `houses`
  would match `uses` and reserve an area the program cannot use. It cannot hide
  a real keyword, because a Pascal keyword is always delimited by characters
  that are not identifier characters. One pass, no lowercased copy of the
  source -- compiler.pas is seven megabytes of it. }
var i, j, n, m: Integer; c, k: Char; ok: Boolean;
begin
  Result := False;
  n := Length(Source);
  m := Length(kw);
  if (m = 0) or (n < m) then Exit;
  for i := 1 to n - m + 1 do
  begin
    ok := True;
    for j := 0 to m - 1 do
    begin
      c := Source[i + j];
      if (c >= 'A') and (c <= 'Z') then c := Chr(Ord(c) + 32);
      k := kw[j + 1];
      if c <> k then begin ok := False; Break; end;
    end;
    if not ok then Continue;
    if i > 1 then
    begin
      c := Source[i - 1];
      if ((c >= 'a') and (c <= 'z')) or ((c >= 'A') and (c <= 'Z')) or
         ((c >= '0') and (c <= '9')) or (c = '_') then Continue;
    end;
    if i + m <= n then
    begin
      c := Source[i + m];
      if ((c >= 'a') and (c <= 'z')) or ((c >= 'A') and (c <= 'Z')) or
         ((c >= '0') and (c <= '9')) or (c = '_') then Continue;
    end;
    Result := True;
    Exit;
  end;
end;

procedure ApplyTlsUserBytesOption;
{ Fix the size of the source-declared `threadvar` area, ONCE, from the command
  line, before anything that bakes it in runs.

    -dPXX_TLS_USER_0     0 bytes -- a program with no threadvar pays nothing
    -dPXX_TLS_USER_1K    1024
    -dPXX_TLS_USER_2K    2048
    (default)            3072, TLS_USER_BYTES_DEFAULT, unchanged
    -dPXX_TLS_USER_4K    4096
    -dPXX_TLS_USER_8K    8192
    -dPXX_TLS_USER_16K   16384

  WHY A KNOB IS SOUND HERE AND GROWING THE BLOCK DURING A COMPILE IS NOT.
  __pxxTlsBlockSize folds to an integer literal at its use site
  (pasparser_expr.inc), and EmitTlsMainInstall bakes TlsBlockSize into the main
  thread's BSS reservation and into the clone stub's carve before ParseProgram
  has seen one declaration. Both are captures of a value at a moment. A capture
  is safe exactly when the value cannot move afterwards -- so the constraint is
  DO NOT LET THE SIZE VARY DURING A COMPILE, and it is not "do not change the
  size". argv is parsed before any of this, so a `-d` cannot violate it; a
  scheme that grew the area as `threadvar`s were parsed would, and that is the
  route this one exists instead of.

  Measured 2026-09-18 at both ends before it was made adjustable: at 0 bytes
  test_atomic_counter still prints 800000/800000 over four threads, and a
  program that outgrows the area is REFUSED at compile by the cap in
  pasparser_decl.inc -- at 3072 the 385th scalar threadvar, at 0 the first. The
  failure direction is loud at every setting, which is what makes shipping the
  lever safe.

  QUANTISED TO POWERS OF TWO for the same reason the ESP heap arena is: a
  define carries no value usable in an expression, so an arbitrary byte count
  would mean a new command-line option and a parser change. A per-thread
  variable area is not tuned to the byte, and the diagnostic names the rung to
  raise to. }
var explicit: Boolean;
begin
  TlsUserBytes := TLS_USER_BYTES_DEFAULT;
  explicit := True;
  if      PasDefineExists('PXX_TLS_USER_0')   then TlsUserBytes := 0
  else if PasDefineExists('PXX_TLS_USER_1K')  then TlsUserBytes := 1024
  else if PasDefineExists('PXX_TLS_USER_2K')  then TlsUserBytes := 2048
  else if PasDefineExists('PXX_TLS_USER_4K')  then TlsUserBytes := 4096
  else if PasDefineExists('PXX_TLS_USER_8K')  then TlsUserBytes := 8192
  else if PasDefineExists('PXX_TLS_USER_16K') then TlsUserBytes := 16384
  else explicit := False;

  { ROUTE A, the half that needs no flag: a Pascal program whose source mentions
    neither `threadvar` nor `uses` cannot reach the threadvar allocator, so it
    gets none of the area. An explicit rung always WINS -- a program whose
    thread-locals live somewhere this scan cannot see must have a way to ask.

    BEFORE YOU TRY TO MAKE THIS CLEVERER: what bounds this scan is an ORDERING,
    not a predicate, and that is the thing that reads as a design smell to
    anyone who has not traced it. It cannot ask a better question because at
    this point there is nothing better to ask -- and the ordering is not
    incidental either: the size has to be a LITERAL at its use site, so it must
    be final before anything is lexed. A cleverer scan is not the improvement
    here; moving the decision is, and that is a different change with its own
    measurement. (Raised by frankb-56 2026-09-19, after proposing exactly the
    cleverer scan.)

    WHY THE TEXT AND NOT THE TOKENS, which is the thing to know before moving
    this. The token array is EMPTY here: compiler.pas clears TokCount well above
    and every frontend lexes inside its own branch BELOW this call. It cannot be
    moved down, either -- EmitTlsMainInstall bakes TlsBlockSize into the BSS
    reservation and into two immediates, and __pxxTlsBlockSize folds to a
    literal, so the size has to be final before anything is emitted. What IS
    available is `Source`, and by this point it is the main file WITH ITS
    INCLUDES ALREADY EXPANDED (compiler.pas: ExpandIncludes,
    both under IsPascalFrontend) -- which is why this is restricted to the Pascal
    frontend and is not merely caution. A C program's `#include`s are expanded
    LATER, so a `__thread` in a header would be invisible here; NilPy resolves
    its imports later still. Those frontends keep the full area.

    EVERY WAY THIS SCAN CAN BE WRONG COSTS BYTES, NOT CORRECTNESS, and that is
    deliberate. The word in a comment or a string, or an identifier this misreads
    as the keyword, reserves the area that would have been reserved anyway. The
    one direction that could refuse a valid program -- missing a real `threadvar`
    -- cannot happen for the main source, because `threadvar` occurs literally
    wherever one is declared, and is covered for units by the `uses` test.

    IT RESTS ON ONE MEASURED FACT: no unit a program gets without asking
    declares a threadvar, but for palsync under --threadsafe (see the
    end of this routine) (counted 2026-09-19; sockets.pas says in its own words
    that there is none in this dialect). A `uses`-free program still pulls
    builtinheap ambiently, so if that ever stops being true this is wrong. It
    FAILS LOUDLY if it does -- the cap in pasparser_decl.inc refuses the
    declaration and names the flag to raise, so the unit-free fixture in the
    Makefile turns red on the next build rather than shipping a wrong size.
    feature-a-the-threadvar-area-is-3072-bytes-of-bss-in-every-program-that-has-no-threadvar }
  if (not explicit) and IsPascalFrontend and
     (not SourceMentionsKeyword('threadvar')) and
     (not SourceMentionsKeyword('uses')) then
    TlsUserBytes := 0;

  { BASIC, ON THE PASCAL ARM'S PRECEDENT AND NOT ON NILPY'S. Added 2026-09-22
    (frankb-8e) after measuring the three things the ticket said had to be
    established first, in its own order. The ticket's standing warning was
    `Do not write the arm from the analogy` -- the NilPy arm was written from a
    sound argument and retired the same day by a route it had never considered
    -- so every clause below is a measurement at 7ed7bc249672, not a read.

    1. CAN A BASIC PROGRAM REACH A C UNIT? YES, and it is not hypothetical:
       test/test_basic_comprehensive.bas already says `USES my_c_lib`. That is
       the exposure that retired NilPy's arm, so this is where it had to stop
       if it was going to stop anywhere.

    2. SO WHY IS THIS SAFE WHERE NILPY'S WAS NOT? Because the two differ in
       the POPULATION, not in the failure mode, and that is the whole finding.
       NilPy reaches C units AMBIENTLY through -Fu and every C unit declares a
       __thread errno, so a zero-byte area refused EVERY mixed build -- the
       arm was unusable, not unsafe. BASIC has exactly ONE door to a unit of
       any language, `USES` during the parse (bparser.inc's BSourceUsesAUnit
       says so in its own words), and this arm is OFF the moment the source
       says it. A .bas with no `USES` cannot reach a C unit at all.

    3. AND THE FAILURE IS LOUD IF CLAUSE 2 IS EVER WRONG. Measured: a .bas
       doing `USES tl_lib` where tl_lib.c declares `__thread int tl_counter`,
       compiled at -dPXX_TLS_USER_0, gives
       `error: __thread tl_counter: the per-thread variable area is full
       (0 bytes)`, naming the file, the line, the declaration and the flag,
       exit 1. 402d61e0d made that a hard ERROR; the NilPy comment below still
       describes it as a WARNING, which was true when that comment was written
       and is what its own RETIRED block records. So the worst case here is an
       acceptance regression carrying its own remedy, never a silent collision
       of per-thread state -- and it is unreachable anyway while `USES` gates
       the arm.

    NO THREAD-LOCAL SCAN FOR BASIC, DELIBERATELY. The Pascal arm scans for
    `threadvar` because Pascal can spell one; BASIC cannot, in any spelling, so
    a scan for it is a guard that cannot fail and would print PASS forever.
    `uses` is the only honest predicate, which is the same conclusion
    BSourceUsesAUnit reached for builtinheap by a different route.

    SOURCE IS COMPLETE HERE FOR BASIC even though ExpandIncludes does not run
    for it (compiler.pas guards both pre-passes on IsPascalFrontend): BASIC has
    no include directive at all, so the .bas text IS the whole program. That is
    the property the C and NilPy frontends lack, and it is why they stay out
    rather than caution -- a C header's __thread and a NilPy import both arrive
    after this point.

    MEASURED, unit-free `10 PRINT "hello"`: bss 37,632 -> 34,560, a flat
    -3,072, and it still prints `hello`. test_basic_comprehensive.bas (USES a
    Pascal unit AND a C unit) is the negative control and it is unaffected --
    it keeps the full area by this arm's own condition, and its 21 lines of
    output are byte-identical either way.
    feature-a-the-threadvar-area-is-3072-bytes-of-bss-in-every-program-that-has-no-threadvar }
  if (not explicit) and isBasic and
     (not SourceMentionsKeyword('uses')) then
    TlsUserBytes := 0;

  { --emit-obj: NO AREA AT ALL, whatever was asked. Nothing installs a main
    block in an object (TLSREFUSE_NOINSTALL: the entry is the host's crt), so
    every threadvar and `__thread` is already refused or degraded and the area
    can never be used. Sized anyway, it was not merely waste: the clone leg
    (`mov r12, gs:[8*TLS_SLOT_INIT_IMAGE]`) and palthread's PxxPthreadStart
    both read the creator's init image through gs when the area is nonzero,
    and the creator's gs is 0 -- every thread a --threadsafe object created
    segfaulted before its entry ran, by either route. Objects only: a
    --shared library may run inside a pxx host whose threads DO use the area.
    bug-a-an-object-s-crtl-definition-captured-the-runtime-s-own-libc-import }
  if EmitObjMode and not EmitSharedMode then
    TlsUserBytes := 0;

  { *** RETIRED 2026-09-19. THERE IS NO NILPY ARM. Everything in this block is
    HISTORY, including its claim that the C allocator arm WARNS -- 402d61e0d
    made that a hard ERROR, measured again 2026-09-22 from BASIC. The full
    retraction is the block immediately below; it used to sit only there, two
    paragraphs under the sentence it retracts, and this banner exists because
    a comment is read by PREFIX: a reader scans until they have what they came
    for, exactly as they scan a ticket summary, and this one hands them the
    stale sentence first. Moved to the top on frankz-e5's read, 2026-09-22 --
    the same append-vs-lead failure we had both just corrected in summaries,
    in a source comment, where there is no append-only body to move history
    into. So the history goes SECOND, under a line saying it is history. ***

    NILPY, WITH NO TEXT SCAN AT ALL, because there is nothing for one to find:
    the language has no thread-local declaration, so no NilPy source can declare
    one however it is spelled. What a NilPy program CAN do is drag in Pascal RTL
    units, and that is the whole risk -- `isNilPy` is true for the entire
    compilation including those units, so this is NOT the same claim as "this
    compilation cannot declare a threadvar".

    It is nevertheless safe, and the reason is MEASURED rather than argued: a
    threadvar in a unit a NilPy program imports reaches the PASCAL allocator,
    which ERRORS. Measured 2026-09-19 with a NilPy program importing a .pas unit
    that declares one, at -dPXX_TLS_USER_0: `error: threadvar counter: the
    per-thread variable area is full (0 bytes)`, naming the unit, the line and
    the flag that fixes it, exit 1. So the worst case is a refusal that tells
    the user what to pass -- an ACCEPTANCE regression, loud -- and never a
    silent collision of per-thread state, which is what this guard was written
    in fear of. Today the population it could refuse is EMPTY: no unit under
    lib/ or compiler/builtin/ declares a threadvar. test_tlsnonenp26 is the
    guard on that, the same way test_tlsnone26 is for Pascal.

    WHY C IS NOT HERE, and it is not caution either. C HAS `__thread`, its
    `#include`s are expanded LATER than this point so a scan could not see a
    header's declaration, and -- the deciding measurement -- the C arm of the
    allocator WARNS instead of erroring: `__thread counter: ... this declaration
    therefore gets ONE copy shared by every thread`. The program still compiles
    and still runs, correctly single-threaded and wrong under threads. A hard
    refusal naming a flag is a fine failure; a warning that silently converts a
    thread-local into a shared global is not, so C keeps the full area and the
    3,072 bytes with it.
    feature-a-the-threadvar-area-is-3072-bytes-of-bss-in-every-program-that-has-no-threadvar }
  { RETIRED 2026-09-19 (frankB), and the premise that retired it is stated two
    paragraphs up in this same block: "C keeps the full area ... the C arm of
    the allocator WARNS instead of erroring". That was measured and true when
    6a87b7f89 was written. 402d61e0d made the AREAFULL reason a hard ERROR the
    same day -- correctly, because a __thread that silently becomes one shared
    copy is a data race that survives a green build -- and c5ae069c5 then made
    errno `__thread`, so EVERY C unit now declares one.

    The safety argument above reasons entirely about a threadvar in a PASCAL
    unit a NilPy program imports, and that leg still holds: the population is
    empty and the failure is a loud refusal naming the flag. What it never
    considered is a C unit, which a NilPy program reaches through -Fu, and
    which now declares a thread-local unconditionally via errno.h. Measured:
    every mixed NilPy+C build refused at HEAD -- the six cpyext rows, plus
    test_nilpy_qualifier_vs_cproc, which is not in that batch and is the tell
    that the population is "mixed build", not "cpyext".

    NOT REPAIRED BY LETTING THE C ARM DEGRADE HERE. That would hand a NilPy
    program one errno shared across every thread, which is precisely the race
    c5ae069c5 was written to remove -- trading a loud refusal for the silent
    wrong answer, in the one configuration nobody would re-measure.

    The 3,072 bytes are real and are the price. A NilPy program's code segment
    is ~1.35 MB, so this is ~0.2% of it, and the Pascal arm above is untouched
    because its includes ARE already expanded at this point, which is what
    makes its scan sound and this one unfixable by the same trick.
    feature-a-the-threadvar-area-is-3072-bytes-of-bss-in-every-program-that-has-no-threadvar }

  { DERIVED, never a second spelling. }
  { --threadsafe brings palsync, whose PalSelf is a threadvar: the smallest rung
    bug-a-a-threadsafe-program-without-uses-is-refused }
  { ...but not in an object: nothing sets up gs there, and a new thread would
    read its creator's block through it.
    regression-c-a-threadsafe-object-crashes-in-pthread-create }
  if (not explicit) and (TlsUserBytes = 0) and (not EmitObjMode) and
     PasDefineExists('PXX_THREADSAFE') then TlsUserBytes := 1024;
  TlsBlockSize := TLS_USER_FIRST_OFF + TlsUserBytes;
end;

procedure EmitTlsInitImageAlloc;
{ The thread-local INIT IMAGE: TlsUserBytes of BSS laid out like a block's user
  area. Initialiser stores write it (CompilePendingGlobalInits) and every new
  block copies it (the clone legs, PxxPthreadStart). See TLS_SLOT_INIT_IMAGE.
  None when the user area is empty, and then slot 13 stays 0 and nothing
  copies. Untouched BSS pages cost no memory. }
begin
  BSS_TLS_IMAGE := -1;   { -1, NOT 0: offset 0 is a real BSS address, and on x86-64 the image IS the first allocation }
  if TlsUserBytes <= 0 then Exit;
  BSSSize := (BSSSize + 15) and (not 15);
  BSS_TLS_IMAGE := BSSSize; Inc(BSSSize, TlsUserBytes);
end;

{ r9 = the main thread's block. Normally the BSS reservation; under
  --os=openbsd --rtl-libc the block ld.so placed below fs (the executable's
  PT_TLS), found from libc's thread pointer: fs:0 is libc's TCB self-pointer,
  i.e. the fs base, and the block is TlsLibcSpan below it. }
procedure EmitTlsMainR9;
begin
  if KernelLibc then
  begin
    EmitB($64); EmitB($4C); EmitB($8B); EmitB($0C); EmitB($25); EmitI32(0);   { mov r9, fs:[0] }
    EmitAsmX64(['sub r9, %', TlsLibcSpan]);
  end
  else if TlsViaTeb then
    EmitTlsSelfLoad(9)                       { the loader's block for this thread }
  else
    EmitAsmX64(['mov r9, @glob', BSS_TLS_MAIN]);
end;

procedure EmitTlsMainInstall;
{ The MAIN thread's TLS block. Cloned threads get theirs from the clone stub
  (thread_emit.inc); the main thread passes through no stub, and a static pxx
  binary starts with `fs` base 0, so without this __pxxTlsBase FAULTS there.

  Emitted at code offset 0 -- the ELF entry point -- so it runs before anything
  else, on every frontend, from ONE call site in compiler.pas. That is the whole
  reason it lives here rather than in the drivers: each frontend emits its own
  entry sequence (and only Pascal's puts anything in it), so a per-driver call
  would be the ninth-copy shape that produced
  bug-a-threadsafe-segfaults-on-every-nilpy-program. The driver's own `jmp` over
  its stub region is emitted straight after and still ends up as the first
  branch, so nothing about the stub layout changes.

  Storage allocated HERE, next to the only code that uses it -- the BSS_IO_OWNER
  lesson, which has now bitten twice. BSS is zero-filled, so only the
  self-pointer needs writing.

  GS, NOT FS. glibc and musl put THEIR thread pointer in fs, and a pxx program
  may link them (`external 'libc.so.6'`). Setting fs here destroys glibc's TLS
  for the main thread: errno, the stack-protector canary at fs:0x28, locale,
  stdio. Measured, not reasoned -- the fs version of this code segfaulted a
  four-line program calling printf/malloc/strerror, which `pinned` runs fine,
  and no test in the quick tier links glibc so nothing caught it. gs is unused
  by userspace on x86-64 Linux, so the two thread pointers coexist. }
var pSkip: Integer;
begin
  if not TargetHasTlsBlock then Exit;
  { --emit-obj / --shared have no ELF entry point: the linker or the host program
    supplies one, so code at offset 0 is never reached and the block would never
    be installed. Say so with a flag rather than emitting dead bytes and hoping,
    because the consumers cannot test for it at RUNTIME -- `mov rax, fs:[0]`
    faults on an fs base of 0 and, worse, inside a glibc host it succeeds and
    returns glibc's TCB. }
  { --os=nt --shared: a DLL's TLS block is the loader's too, one per thread
    from the DLL's own TLS directory, and zeroed. There is no entry code to
    fill its slots, so they stay 0: no tid and no stack bounds (the I/O lock
    then asks gettid), no self-pointer (TlsViaTeb never reads it). The flag
    is what makes pewriter write that TLS directory. }
  if EmitSharedMode and TlsViaTeb then
  begin
    TlsMainInstalled := True;
    BSS_TLS_MAIN := BSSSize; Inc(BSSSize, TlsBlockSize + 16);
    Exit;
  end;
  if EmitObjMode or EmitSharedMode then Exit;
  if (TargetArch = TARGET_AARCH64) or (TargetArch = TARGET_ARM32) then
  begin
    { ONE thread register, and glibc owns it in a dynamic binary. The loader
      has set it before this runs, and a static binary starts with it at 0.
      So install only when it reads 0; TargetHasTlsBlock has the rest. The
      block's slot 0 is its own address, the same convention as x86-64, and
      the clone leg uses it to tell a pxx block from glibc's TCB.
      Only the self-pointer is written. The TID and stack-bound slots feed the
      x86-64 I/O-lock fast path and nothing reads them here; zero is their
      documented "unset" value. }
    TlsMainInstalled := True;
    ExcSlotsPerThread := ThreadSafeMode and not KernelLibc;
    BSSSize := (BSSSize + 15) and (not 15);
    BSS_TLS_MAIN := BSSSize; Inc(BSSSize, TlsBlockSize);
    EmitTlsInitImageAlloc;
    if (TargetArch = TARGET_AARCH64) and KernelLibc then
    begin
      { --os=openbsd --rtl-libc: ld.so set tpidr_el0 to libc's TCB and put
        this thread's block (PT_TLS, zero-filled) right above it. Make it a
        pxx block: slot 0 = self, slot 13 = the init image. BSS_TLS_MAIN
        stays allocated (and unused) so the layout matches the other builds. }
      EmitI32($D53BD049);                       { mrs  x9, tpidr_el0 }
      EmitI32($91000000 or (TLS_A64_LIBC_OFF shl 10) or (9 shl 5) or 9);   { add x9, x9, #off }
      EmitI32($F9000129);                       { str  x9, [x9]    (slot 0 = self) }
      if BSS_TLS_IMAGE >= 0 then
      begin
        EmitI32($1800004A);                     { ldr  w10, [pc+8] }
        EmitI32($14000002);                     { b    [pc+8] }
        EmitGlobRef(BSS_TLS_IMAGE);
        EmitI32($F9000000 or ((TLS_SLOT_INIT_IMAGE) shl 10) or (9 shl 5) or 10);  { str x10, [x9, #8*slot] }
      end;
    end
    else if TargetArch = TARGET_AARCH64 then
    begin
      { slot 13 = the init image, BEFORE the dynamic-binary skip: in a dynamic
        binary this block is the fallback every thread-local read lands on,
        and the initialiser stores reach the image through it. }
      if BSS_TLS_IMAGE >= 0 then
      begin
        EmitI32($18000049);                     { ldr  w9, [pc+8] }
        EmitI32($14000002);                     { b    [pc+8] }
        EmitGlobRef(BSS_TLS_MAIN);
        EmitI32($1800004A);                     { ldr  w10, [pc+8] }
        EmitI32($14000002);                     { b    [pc+8] }
        EmitGlobRef(BSS_TLS_IMAGE);
        EmitI32($F9000000 or ((TLS_SLOT_INIT_IMAGE) shl 10) or (9 shl 5) or 10);  { str x10, [x9, #8*slot] }
      end;
      EmitI32($D53BD049);                       { mrs  x9, tpidr_el0 }
      pSkip := CodeLen; EmitI32($B5000009);     { cbnz x9, .skip (patched) }
      EmitI32($18000049);                       { ldr  w9, [pc+8] }
      EmitI32($14000002);                       { b    [pc+8] }
      EmitGlobRef(BSS_TLS_MAIN);
      EmitI32($F9000129);                       { str  x9, [x9]    (slot 0 = self) }
      EmitI32($D51BD049);                       { msr  tpidr_el0, x9 }
      Patch32(pSkip, $B5000009 or ((((CodeLen - pSkip) div 4) and $7FFFF) shl 5));
    end
    else
    begin
      if BSS_TLS_IMAGE >= 0 then
      begin
        EmitI32($E59F0000);                     { ldr  r0, [pc] }
        EmitI32($EA000000);                     { b    .+8 }
        EmitGlobRef(BSS_TLS_MAIN);
        EmitI32($E59F1000);                     { ldr  r1, [pc] }
        EmitI32($EA000000);                     { b    .+8 }
        EmitGlobRef(BSS_TLS_IMAGE);
        EmitI32($E5801000 or (8 * TLS_SLOT_INIT_IMAGE));   { str  r1, [r0, #8*slot] }
      end;
      EmitI32($EE1D9F70);                       { mrc  p15, 0, r9, c13, c0, 3  (TPIDRURO) }
      EmitI32($E3590000);                       { cmp  r9, #0 }
      pSkip := CodeLen; EmitI32($1A000000);     { bne  .skip (patched) }
      EmitI32($E59F0000);                       { ldr  r0, [pc] }
      EmitI32($EA000000);                       { b    .+8 }
      EmitGlobRef(BSS_TLS_MAIN);
      EmitI32($E5800000);                       { str  r0, [r0]    (slot 0 = self) }
      EmitLoadImmArm32(7, $F0005);              { r7 = __ARM_NR_set_tls }
      EmitI32($EF000000);                       { svc  0 }
      Patch32(pSkip, $1A000000 or ((((CodeLen - pSkip) div 4) - 2) and $00FFFFFF));
    end;
    Exit;
  end;
  if TargetArch = TARGET_I386 then
  begin
    { i386: the block goes in FS, through a GDT TLS entry. glibc on i386 keeps
      its TCB in gs, so fs is free and, as on x86-64, the block is installed in
      a dynamic binary too. set_thread_area(entry_number = -1) picks a free
      entry and writes its number back into the user_desc; fs then selects it
      as (entry shl 3) or 3. The number goes in TLS_SLOT_FS_ENTRY for
      PxxPthreadStart, which cannot read fs. user_desc: entry_number,
      base_addr, limit = $FFFFF in pages (4 GiB), flags $51 = seg_32bit |
      limit_in_pages | useable. If the syscall fails fs stays 0 and the first
      thread-local read faults, rather than reading someone else's block.
      ebx and ecx are saved: the entry code after this reads nothing from
      them today, and this sequence should not be the reason it cannot. }
    TlsMainInstalled := True;
    ExcSlotsPerThread := ThreadSafeMode and (TargetKernel <> KERNEL_MINIX);
    EmitTlsInitImageAlloc;
    BSSSize := (BSSSize + 15) and (not 15);
    BSS_TLS_MAIN := BSSSize; Inc(BSSSize, TlsBlockSize);
    EmitB($53);                                         { push ebx }
    EmitB($51);                                         { push ecx }
    EmitB($B9); EmitGlobRef(BSS_TLS_MAIN);              { mov ecx, block }
    EmitB($89); EmitB($09);                             { mov [ecx], ecx  (slot 0 = self) }
    if BSS_TLS_IMAGE >= 0 then
    begin
      EmitB($C7); EmitB($81); EmitI32(8 * TLS_SLOT_INIT_IMAGE);
        EmitGlobRef(BSS_TLS_IMAGE);                     { mov dword [ecx+8*slot], image }
    end;
    if TargetKernel = KERNEL_MINIX then
    begin
      { No segment to point at it: __pxxTlsBase is this block's address
        (ir_codegen386's IR_TLSBASE), and --threadsafe is refused. }
      EmitB($59);                                       { pop ecx }
      EmitB($5B);                                       { pop ebx }
      Exit;
    end;
    EmitB($83); EmitB($EC); EmitB($10);                 { sub esp, 16  (user_desc) }
    EmitB($C7); EmitB($04); EmitB($24); EmitI32(-1);    { mov dword [esp], -1  (entry_number) }
    EmitB($89); EmitB($4C); EmitB($24); EmitB($04);     { mov [esp+4], ecx     (base_addr) }
    EmitB($C7); EmitB($44); EmitB($24); EmitB($08); EmitI32($FFFFF);  { limit }
    EmitB($C7); EmitB($44); EmitB($24); EmitB($0C); EmitI32($51);     { flags }
    EmitB($89); EmitB($E3);                             { mov ebx, esp }
    EmitB($B8); EmitI32(243);                           { mov eax, 243 (set_thread_area) }
    EmitInt80;                             { int 0x80 }
    EmitB($85); EmitB($C0);                             { test eax, eax }
    EmitB($75); pSkip := CodeLen; EmitB(0);             { jnz .skip }
    EmitB($8B); EmitB($04); EmitB($24);                 { mov eax, [esp]  (the entry it chose) }
    EmitB($89); EmitB($81); EmitI32(8 * TLS_SLOT_FS_ENTRY);  { mov [ecx+8*slot], eax }
    EmitB($C1); EmitB($E0); EmitB($03);                 { shl eax, 3 }
    EmitB($83); EmitB($C8); EmitB($03);                 { or eax, 3  (GDT, RPL 3) }
    EmitB($8E); EmitB($E0);                             { mov fs, eax }
    PatchRel8(pSkip);                                   { .skip: }
    EmitB($83); EmitB($C4); EmitB($10);                 { add esp, 16 }
    EmitB($59);                                         { pop ecx }
    EmitB($5B);                                         { pop ebx }
    Exit;
  end;
  TlsMainInstalled := True;
  EmitTlsInitImageAlloc;
  { The block, plus 16 bytes past its end used ONCE, here, as the `struct
    rlimit` getrlimit writes into. Past the end rather than in a slot, because
    the slot map is an ABI other code reads and this scratch is not part of it. }
  BSS_TLS_MAIN := BSSSize; Inc(BSSSize, TlsBlockSize + 16);
  EmitAsmX64([
    { hi = the stack pointer at process entry. Every later frame is BELOW it, so
      it is a conservative high bound and needs no rounding. Captured first:
      everything after this clobbers registers, not rsp. }
    'mov r8, rsp']);
  EmitTlsMainR9;
  EmitAsmX64([
    { getrlimit(RLIMIT_STACK, &scratch) -- the KERNEL's own statement of how far
      down the main stack may grow, which is also how far down it guarantees
      nothing else is mapped (mmap_base is placed below that gap). Deriving the
      span from it beats picking a constant, and a failure needs no branch: the
      scratch is BSS, so rlim_cur reads 0, the span is 0, and the bounds test
      can never pass. }
    'lea rsi, [r9+%]', TlsBlockSize,
    'mov edi, 3',                           { RLIMIT_STACK }
    'mov eax, 97',                          { getrlimit }
    'syscall',
    'mov rcx, [r9+%]', TlsBlockSize,         { rlim_cur }
    { Clamp to 64 MiB. Not a safety margin on the limit itself -- it is the one
      case the kernel's gap does NOT cover: for an rlimit above ~5/6 of the
      address space the gap is capped below it, and RLIM_INFINITY would make
      hi-span wrap. Both then land the low bound in territory that may be
      mapped. A main stack deeper than 64 MiB simply misses and pays gettid. }
    'mov r10, %', 64 * 1024 * 1024,
    'cmp rcx, r10',
    'jbe .tlsspan',
    'mov rcx, r10',
    '.tlsspan:',
    'mov r10, r8',
    'sub r10, rcx',                            { lo = hi - span }
    { The tid, once per process instead of once per I/O statement. }
    'mov eax, 186',                         { gettid }
    'syscall',
    'mov [r9], r9',                            { slot 0 = self }
    'mov [r9+%], rax', 8 * TLS_SLOT_TID,
    'mov [r9+%], r10', 8 * TLS_SLOT_STACK_LO,
    'mov [r9+%], r8', 8 * TLS_SLOT_STACK_HI   { HI LAST -- see the slot map }
  ]);
  if not KernelLibc then                     { there, ld.so already put the block under fs }
    EmitAsmX64([
      'mov rsi, r9',
      'mov edi, 0x1001',                       { ARCH_SET_GS -- NOT fs, see below }
      'mov eax, 158',                         { arch_prctl }
      'syscall'
    ]);
  { The owner marker (TLS_SLOT_OWNER_FS): this thread's fs base, which is 0 in
    a static binary and libc's thread pointer in a dynamic one. syscall keeps
    r9. Not under --os=windows (no arch_prctl) or KernelLibc (fs IS the block),
    nor any translated --os: there the slot stays 0, "no owner, no check",
    as ExcAdoptAddr is not emitted there either (exception_emit.inc). }
  if (not KernelLibc) and (not TlsViaTeb) and (not KernelTranslated) then
    EmitAsmX64([
      'lea rsi, [r9+%]', 8 * TLS_SLOT_OWNER_FS,
      'mov edi, 0x1003',                       { ARCH_GET_FS }
      'mov eax, 158',
      'syscall'
    ]);
  if BSS_TLS_IMAGE >= 0 then
  begin
    EmitTlsMainR9;
    EmitAsmX64([
      'mov rax, @glob', BSS_TLS_IMAGE,
      'mov [r9+%], rax', 8 * TLS_SLOT_INIT_IMAGE
    ]);
  end;
end;

procedure EmitZeroLocalSlotForTarget(symIdx, nbytes: Integer);
{ Zero `nbytes` of a LOCAL's frame slot, on any target. Prologue-time nil-init
  for a slot the IR never sees — today NilPy's Variant locals, which must start
  tagged-empty so the first read does not interpret stack garbage as a variant.

  A sibling of IR_ZERO_SYM rather than a caller of it: that one is an IR node
  handled inside each backend's statement switch, and this runs while the
  prologue is being written. Small counts; the caller is expected to know the
  slot size.

  4-BYTE SLOTS ARE REAL. The 64-bit arms used to store whole 8-byte words and
  nothing else, so `nbytes = 4` emitted NOTHING at all -- silently, since
  `4 div 8` is 0. That is exactly the size of a C `int` result slot, and a local
  of that size is 4-aligned with the NEXT local four bytes above it, so rounding
  up to 8 would have been worse than emitting nothing: it would zero a
  neighbour. Both 64-bit arms now finish with a 4-byte store when one is due.
  refactor-a-the-missing-layer-between-frontends-and-backends,
  bug-c-main-without-return-exits-with-stack-garbage

  EXACT ON i386, riscv32 AND xtensa, sub-word tail included: their prologue
  hidden-temp walkers zero every temp through here, and a word store over a
  one-byte Boolean temp wiped the bool parameter right above it (every bool
  argument printed False on the C3; xtensa's s32i on the odd slot SIGBUSed).
  The same walkers used to store ONE word into a 16-byte promo temp too,
  leaving its payload as stack garbage. }
var k, off, rvBase: Integer;
begin
  if nbytes <= 0 then Exit;
  off := Syms[symIdx].Offset;
  if TargetArch = TARGET_I386 then
  begin
    for k := 0 to (nbytes div 4) - 1 do
      begin EmitB($C7); EmitB($85); EmitI32(off + k * 4); EmitI32(0); end;
    k := (nbytes div 4) * 4;
    if (nbytes mod 4) >= 2 then
    begin
      EmitB($66); EmitB($C7); EmitB($85); EmitI32(off + k); EmitB(0); EmitB(0);  { mov word [ebp+off], 0 }
      k := k + 2;
    end;
    if (nbytes mod 2) = 1 then
      begin EmitB($C6); EmitB($85); EmitI32(off + k); EmitB(0); end;          { mov byte [ebp+off], 0 }
  end
  else if TargetArch = TARGET_ARM32 then
  begin
    EmitLoadImmArm32(9, off);
    EmitI32($E08B9009);                       { add r9, fp, r9 }
    EmitI32($E3A00000);                       { mov r0, #0 }
    { post-indexed: a record past 4 KB is beyond the offset field }
    for k := 0 to (nbytes div 4) - 1 do
      EmitI32($E4890004);                     { str r0, [r9], #4 }
    for k := 1 to nbytes mod 4 do
      EmitI32($E4C90001);                     { strb r0, [r9], #1 }
  end
  else if TargetArch = TARGET_AARCH64 then
  begin
    EmitLoadImmA64(9, off);
    EmitI32($8B0903A9);                       { add x9, x29, x9 }
    EmitI32($D2800000);                       { movz x0, #0 }
    for k := 0 to (nbytes div 8) - 1 do
      EmitI32($F8008520);                     { str x0, [x9], #8 }
    if (nbytes mod 8) >= 4 then
      EmitI32($B8004520);                     { str w0, [x9], #4 }
    for k := 1 to nbytes mod 4 do
      EmitI32($38001520);                     { strb w0, [x9], #1 }
  end
  else if TargetArch = TARGET_RISCV32 then
  begin
    { A frame slot whose every byte is within s0's 12-bit reach is stored
      through s0 directly; only a far slot (or a global) takes its address
      into t0 first. One addi per local, at every function entry. }
    rvBase := reg_s0;
    off := Syms[symIdx].Offset;
    if (Syms[symIdx].Kind = skGlobal) or (off < -2048) or (off + nbytes > 2047) then
    begin
      EmitSlotAddrRISCV32(reg_t0, symIdx);
      rvBase := reg_t0;
      off := 0;
    end;
    for k := 0 to (nbytes div 4) - 1 do
      rv32_sw(reg_zero, rvBase, off + k * 4);
    k := (nbytes div 4) * 4;
    if (nbytes mod 4) >= 2 then
      begin rv32_sh(reg_zero, rvBase, off + k); k := k + 2; end;
    if (nbytes mod 2) = 1 then
      rv32_sb(reg_zero, rvBase, off + k);
  end
  else if TargetArch = TARGET_XTENSA then
  begin
    { riscv32's arm one register file over, with the one difference that
      matters: xtensa has NO zero register, so the constant is materialised
      into a scratch first. a8 carries the slot address and a9 the zero --
      the documented scratch pair, and neither is an argument register, which
      is load-bearing because this runs INSIDE a prologue with the incoming
      arguments still live in a2..a7.

      4-byte steps like every 32-bit arm above, for the reason this routine's
      header gives: a 4-byte local is 4-aligned with the next local right above
      it, so rounding a count up to 8 zeroes a neighbour.
      bug-cfront-no-entry-stub-for-xtensa }
    EmitSlotAddrXtensa(reg_xtensa_a8, symIdx);
    EmitLoadConstXtensa(reg_xtensa_a9, 0);
    for k := 0 to (nbytes div 4) - 1 do
      xtensa_s32i(reg_xtensa_a9, reg_xtensa_a8, k * 4);
    k := (nbytes div 4) * 4;
    if (nbytes mod 4) >= 2 then
      begin xtensa_s16i(reg_xtensa_a9, reg_xtensa_a8, k); k := k + 2; end;
    if (nbytes mod 2) = 1 then
      xtensa_s8i(reg_xtensa_a9, reg_xtensa_a8, k);
  end
  else
  begin
    for k := 0 to (nbytes div 8) - 1 do
      begin EmitB($48); EmitB($C7); EmitB($85); EmitI32(off + k * 8); EmitI32(0); end;
    if (nbytes mod 8) >= 4 then
      begin EmitB($C7); EmitB($85); EmitI32(off + (nbytes div 8) * 8); EmitI32(0); end;  { mov dword [rbp+off], 0 }
    { ...and the last one to three bytes of a packed record: a string in them
      was released as it was found
      bug-p-the-last-bytes-of-a-packed-record-temporary-are-not-cleared }
    for k := (nbytes div 4) * 4 to nbytes - 1 do
      begin EmitB($C6); EmitB($85); EmitI32(off + k); EmitB(0); end;          { mov byte [rbp+off], 0 }
  end;
end;

{ SysV: an argument passed in memory whose alignment is 16 -- an __int128, or
  a struct with one inside -- sits at a 16-byte aligned slot. The caller pads
  (a slotArg -1 pad slot) and the callee skips the same 8 bytes.
  feature-c-int128-other-targets-float-and-narrow-modes }
function SysVMemArgAlign16(tk: TTypeKind; rec: Integer; isRef, isArr: Boolean): Boolean;
begin
  Result := False;
  if isRef or isArr then Exit;
  if TypeIsInt128(tk) or (tk = tyExtended) then
    Result := True
  else if (tk = tyRecord) and (rec >= REC_UCLASS_BASE) then
    Result := UClsAlign[rec - REC_UCLASS_BASE] >= 16;
end;

{ The alignment of such an argument's place, 16 and more; 0 when it is the
  usual 8. A 32-byte vector, or a struct declared aligned (64), sits at a
  multiple of that; it was put at a multiple of 16, where gcc's code did not
  look for it }
function SysVMemArgAlign(tk: TTypeKind; rec: Integer; isRef, isArr: Boolean): Integer;
begin
  Result := 0;
  if not SysVMemArgAlign16(tk, rec, isRef, isArr) then Exit;
  Result := 16;
  if (tk = tyRecord) and (UClsAlign[rec - REC_UCLASS_BASE] > 16) then Result := UClsAlign[rec - REC_UCLASS_BASE];
end;

{ x86-64, a variadic C function: the registers its named parameters take
  (ProcNamedGP, ProcNamedFP, where va_arg starts in the save area) and the
  bytes they take on the stack (the result, where the overflow area starts).
  The count was one integer register for every parameter that is no float,
  so after a named struct va_arg read the struct's own bytes. The same walk
  as the parameter spills }
function X64NamedArgsLayout(procIdx: Integer): Integer;
var i, idx, intIdx, sseIdx, nSlots, r0, r1, c0, c1, al: Integer; isMem, s0, s1, agg: Boolean;
begin
  Result := 0;
  intIdx := 0; sseIdx := 0;
  if ABIX64SysVRet(procIdx, c0, c1) = 0 then intIdx := 1;
  for i := 0 to Procs[procIdx].ParamCount - 1 do
  begin
    idx := Procs[procIdx].Params[i].SymIdx;
    ABISysVArgPlace(Syms[idx].TypeKind, Syms[idx].IsRef, Syms[idx].IsArray, Syms[idx].RecName, intIdx, sseIdx,
                    nSlots, isMem, s0, s1, r0, r1, agg);
    if isMem then
    begin
      al := 0;
      if agg then al := SysVMemArgAlign(Syms[idx].TypeKind, Syms[idx].RecName, Syms[idx].IsRef, Syms[idx].IsArray);
      if al > 0 then Result := AlignTo(Result, al);
      Result := Result + nSlots * 8;
    end
    else
    begin
      if r0 < 0 then Result := Result + 8;
      if (nSlots > 1) and (r1 < 0) then Result := Result + 8;
    end;
  end;
  if intIdx > 6 then intIdx := 6;
  if sseIdx > 8 then sseIdx := 8;
  ProcNamedGP[procIdx] := intIdx;
  ProcNamedFP[procIdx] := sseIdx;
end;

{ mov rax, the parameter eightbyte at entry's [rbp+off]. Under the alignment
  stub (CEmitFrameAlignStub) that is in the stub's frame, whose rbp the body
  has saved at [rbp]. }
procedure X64LoadStackParam(off: Integer);
begin
  if CFrameAlign > 0 then
  begin
    EmitB($48); EmitB($8B); EmitB($45); EmitB(0);    { mov rax, [rbp] }
    EmitB($48); EmitB($8B); EmitB($80); EmitI32(off); { mov rax, [rax+off] }
  end
  else EmitAsmX64(['mov rax, [rbp+%]', off]);
end;

{ The displacement of an [rbp+disp] operand whose ModRM byte (mod=10, disp32)
  was just emitted: one byte, with the ModRM turned to mod=01, when the offset
  fits in -128..127, else the four. The parameter spills wrote every
  displacement as disp32: 6,715 of them in Rainyday's pc kernel had a one-byte
  offset, 3 bytes each. }
{ A 4-byte int param X64ArgRegIntact can copy: int and unsigned only, whose
  canonical 64-bit form (EmitLoadVar) is movsxd / a zero-extending mov. }
function X64ArgIntactInt32(idx: Integer): Boolean;
begin
  X64ArgIntactInt32 := (ParamSlotWordSize(idx) = 4) and
    ((Syms[idx].TypeKind = tyInt32) or (Syms[idx].TypeKind = tyUInt32) or
     (Syms[idx].TypeKind = tyInteger));
end;

procedure X64FinishRbpDisp(off: Integer);
begin
  if (off >= -128) and (off <= 127) and ((Code[CodeLen - 1] and $C7) = $85) then
  begin
    Code[CodeLen - 1] := Code[CodeLen - 1] - $40;
    EmitB(Byte(off and $FF));
  end
  else
    EmitI32(off);
end;

{ A `float` argument past the eight SSE registers, about to be pushed: it is a
  double in rax, and C passes a float in the low 4 bytes of the slot. It went
  as a double, which pxx's own callee expected and nobody else's did.
  bug-c-a-float-argument-on-the-stack-travels-as-a-double }
procedure X64NarrowStackFloat(procIdx, k: Integer);
begin
  if (k < 0) or (k >= Procs[procIdx].ParamCount) then Exit;
  if (Procs[procIdx].Params[k].TypeKind <> tySingle) or Procs[procIdx].Params[k].IsRef or
     Procs[procIdx].Params[k].IsArray then Exit;
  EmitAsmX64([
    'movq xmm0, rax',
    'cvtsd2ss xmm0, xmm0',
    'movq rax, xmm0']);
end;

procedure Arm32LoadInWord(w: Integer);
{ r0 := incoming argument word w >= 4 of an AAPCS routine }
begin
  if 8 + (w - 4) * 4 <= 4095 then
    EmitI32($E59B0000 or (8 + (w - 4) * 4))          { ldr r0, [fp, #off] }
  else
  begin
    EmitLoadImmArm32(0, 8 + (w - 4) * 4);
    EmitI32($E79B0000);                              { ldr r0, [fp, r0] }
  end;
end;

procedure EmitParamSpillsForTarget(procIdx, nparams: Integer);
{ abi-oracle-reviewed: this routine asks the SLOT WIDTH / register-class
  question ("is this param one 4-byte stack slot, an 8-byte one, an SSE
  register?"), which abi.inc's oracle does not answer -- its question is the
  different one of whether a param's slot holds the ADDRESS of the value. Where
  THAT question comes up here it is delegated correctly (ABIParamSlotIsPointer,
  three call sites below). Reviewed 2026-08-31 under
  bug-a-the-abi-oracle-invariant-is-enforced-by-a-grep-that-cannot-fire; the
  17 type-kind tests in here are deliberate and are not a ninth copy of the
  convention. }
{ Spill the incoming parameters of `procIdx` into their frame slots, in
  whatever convention THIS target's IR_CALL arg placement uses. Purely target
  machinery: it reads only the registered param table (Procs[].Params) and the
  symbol table, never anything language-specific.

  It lived inside the PASCAL driver (pasparser_proc.inc, ~570 lines of arch
  arms), which is why every other frontend that needed it grew a private copy:
  NilPy's PyEmitParamSpills, Rust's REmitParamRegSpill (which Zig calls). Those
  copies are raw x86-64, so a NilPy or Rust program built for a cross target
  spliced x86-64 bytes into the middle of the ARM/RISC-V instruction stream —
  a 3-byte `mov rax, rdi` shifted every following instruction 2 bytes out of
  alignment and the program SIGILLed with no output.

  This is the layer refactor-a-the-missing-layer-between-frontends-and-backends
  asks for, and the same dispatcher shape as EmitIoLockStubsForTarget /
  EmitSignalRuntimeForTarget / EmitProgramEntryForTarget. The Pascal driver's
  local parr/pbyref/ptypes arrays were replaced by the equivalent
  Procs[procIdx].Params[] fields, which the driver mirrors them into. }
var i, j, k, idx, sz, pw, pnWords, whi, xtInBias, xtVReg, xtVReg2: Integer;
    rvBase, rvOff: Integer;  { the riscv32 arm's spill base: s0 + slot, or t0 = slot }
    intIdx, sseIdx, stackOff: Integer;   { SysV arg classification, cdecl arm }
    retC0, retC1: Integer;               { ABIX64SysVRet's eightbyte classes }
    a64Fp: Boolean;                      { AAPCS64 cdecl arm: this param is FP-bank }
    a64Ind, a64Agg: Boolean;             { ...a pointer to a caller copy / its own bytes }
    a64NRegs, a64Size, a64K, a64ES: Integer;
    isEight: Boolean;                    { AAPCS soft-float 8-byte by-value param }
    wlo, whiEnd: Integer;                { i386 arg-offset walk bounds }
    sIdx, nSlotsForParam, dstOff: Integer;  { x86-64 cdecl: slots OF one param }
    plR0, plR1, slotReg: Integer;           { ABISysVArgPlace: bank index per slot }
    plMem, plS0, plS1, slotSse, plAgg: Boolean;
    xtSetW, xtSetWords: Integer;            { xtensa: by-value set, word walk }
begin
  if TargetArch = TARGET_I386 then
  begin
    { i386 internal convention: the caller evaluated and pushed args left to
      right (leftmost ends up deepest), so param i of n sits at
      [ebp + 8 + (n-1-i)*4]. Copy each into its frame slot; the caller cleans
      the arg area after the call. Ordinal by-value params only for now. }
    { A stackless step function is called with the instance pointer ONLY, at
      [ebp+8] (see the IR_CALL arm in ir_codegen386.inc); its declared params
      are restored from the instance, so there is nothing else on the stack to
      spill and nothing to count past `__genself`.
      bug-a-i386-a-stackless-generator-called-through-a-cursor-reads-its-instance-from-the-wrong-slot }
    if ProcIsStackless[procIdx] and (nparams > 1) then nparams := 1;
    { regparm words the prologue stored into these slots (I386ParamsToFrame) }
    if (procIdx >= 0) and (procIdx < Length(I386PInFrame)) and I386PInFrame[procIdx] then nparams := 0;
    for i := 0 to nparams-1 do
    begin
      idx := Procs[procIdx].Params[i].SymIdx;
      { Ordinals and pointer-sized handles (pointer/string/class) are passed as
        one 4-byte stack slot. 8-byte ordinals (Int64) use the low dword only,
        consistent with the rest of the i386 backend's fat-slot model. }
      { A by-ref param (var/const aggregate) is a pointer-sized handle whatever
        its declared type, and the caller pushes the argument's address; the
        4-byte copy below moves that pointer into the slot. tyVariant is passed
        the same way (pointer to the 16-byte value). By-value set params are
        copied as their full 32-byte value. Reject remaining true aggregate
        payloads such as records. }
      { TypeIsFrozenString, not the bare `tyString` in the set below: a frozen
        string PARAMETER's slot holds a pointer P to the buffer whatever the
        frozen kind, so the 4-byte copy is right for all three. The set listed
        only the legacy overloaded tyString, so a by-value `string[20]`
        (tyFixedString) or ShortString param was REFUSED on i386 while the
        identical `string` one was accepted -- the same un-widened predicate
        that made SetLength on such a parameter corrupt its own slot on x86-64
        (the four symtab.inc string helpers) and double-deref on aarch64. Three
        sites, one narrow test; TypeIsFrozenString exists to be the one answer. }
      { A by-value RECORD is now supported: i386 cdecl passes it as its own
        bytes in the stack argument area, ceil(RecSize/4) slots, and the copy
        below moves them into the frame slot. Gated on a KNOWN size -- an
        unsized record still refuses rather than being counted as 4 bytes and
        shifting every parameter after it. }
      { NO LONGER GATED ON ProcCdecl. It was, and the gate was right for as long
        as it lasted: the INTERNAL i386 caller pushed a small record's ADDRESS,
        so accepting the parameter here would have been a silent caller/callee
        disagreement about what the slot contains rather than a build error.
        The caller half now pushes the record's two dwords (ir_codegen386.inc,
        the A32_RECORD arm of the direct ladder, plus the indirect and virtual
        ones), so both sides say the same thing and the refusal has nothing left
        to protect. An unsized record still refuses on either convention -- it
        would be counted as 4 bytes and shift every parameter after it.
        feature-a-i386-refuses-a-by-value-record-parameter-on-the-internal-convention-so-lib-rtl-image-does-not-build }
      if (not Syms[idx].IsRef) and (not Syms[idx].IsArray) and
         (Syms[idx].TypeKind = tyRecord) and (RecSize(Syms[idx].RecName) <= 0) then
        Error('target i386: by-value record parameter of unknown size');
      if (not Syms[idx].IsRef) and (not Syms[idx].IsArray) and
         not (TypeIsOrdinal(Syms[idx].TypeKind) or
              TypeIsFloat(Syms[idx].TypeKind) or
              TypeIsFrozenString(Syms[idx].TypeKind) or
              (Syms[idx].TypeKind = tyRecord) or
              (Syms[idx].TypeKind in [tyString, tyAnsiString, tyPointer, tyClass, tyVariant, tySet])) then
        Error('target i386: only ordinal/pointer parameters supported yet');
      { THE WHOLE i386 cdecl DIFFERENCE IS THE DIRECTION OF THIS WALK.
        pxx's internal convention pushes arguments LEFT TO RIGHT, so the
        leftmost ends up deepest and param i sits above every param AFTER it.
        cdecl puts arg0 at the LOWEST address, so param i sits above every param
        BEFORE it. Same widths, same stores, opposite direction -- which is why
        this is a bounds flip and not a second arm.

        i386's divergence is therefore ARGUMENT ORDER, and it is visible with no
        floats at all: f(1,2,3) returning a*100+b*10+c gave 321 instead of 123
        before this. Neither the register-bank case that discriminates x86-64
        and aarch64 nor the 8-byte alignment case that discriminates arm32 would
        have found it -- and both of those PASS on i386, so reusing either would
        have reported this target already green.
        bug-a-the-cdecl-soundness-reject-still-has-its-argument-shaped-door-on-four-targets }
      if ProcCdecl[procIdx] then
      begin wlo := 0; whiEnd := i - 1; end
      else
      begin wlo := i + 1; whiEnd := nparams - 1; end;
      { a C struct result's hidden pointer is the first stack word: params start past it }
      if I386SretOnStack(procIdx) then sz := 4 else sz := 0;
      for j := wlo to whiEnd do
      begin
        { An OPEN ARRAY is a HANDLE: one 4-byte slot, whatever its element type.
          This walk used to widen it to 8 when the element was Int64/Double, to
          match a caller that pushed 8 — and both halves were wrong. The
          callee's own slot is pointer-sized (ParamSize and AllocParam both read
          ABIParamSlotIsPointer, which answers isArray first), so the widened
          walk shifted every EARLIER param's [ebp+disp] by four bytes and the
          8-byte spill below wrote the second dword over its neighbour. That is
          why `H1(b: Int64; const a: array of Double)` came back with b's high
          dword set, and why `array of Double` faulted outright. Ask the oracle
          here exactly as the caller now does in ir_codegen386.inc's IR_CALL.
          bug-a-an-open-array-of-double-segfaults-on-i386 }
        { The by-value RECORD arm comes FIRST, because ABIParamSlotIsPointer
          answers True for every tyRecord and would count this as one 4-byte
          slot. Same ordering ParamValueSize uses, and for the same reason: the
          pointer oracle is the answer only once the by-value case is ruled out.
          bug-a-c-a-by-value-struct-parameter-is-passed-as-a-pointer-to-every-c-abi-callee }
        if (Procs[procIdx].Params[j].TypeKind = tyRecord) and
           (not Procs[procIdx].Params[j].IsRef) and
           (not Procs[procIdx].Params[j].IsArray) then
          { Ungated with the refusal above: on the internal convention a record
            of 5..8 bytes now occupies two slots here too, and counting it as
            one would shift every parameter on the far side of it. }
          Inc(sz, ((RecSize(ProcParamRecId[procIdx * MAX_PROC_PARAMS + j]) + 3) div 4) * 4)
        else if ABIParamSlotIsPointer(Procs[procIdx].Params[j].TypeKind,
                                 Procs[procIdx].Params[j].IsRef,
                                 Procs[procIdx].Params[j].IsArray) then
          Inc(sz, 4)
        else if Procs[procIdx].Params[j].TypeKind = tyExtended then
          Inc(sz, 12)                                { C long double: x87 80-bit, 12-byte slot }
        else if Procs[procIdx].Params[j].TypeKind = tyDouble then
          Inc(sz, 8)
        else if Procs[procIdx].Params[j].TypeKind = tySingle then
          Inc(sz, 4)
        else if (Procs[procIdx].Params[j].TypeKind = tyInt64) or (Procs[procIdx].Params[j].TypeKind = tyUInt64) then
          Inc(sz, 8)                                 { 64-bit by-value param }
        else if Procs[procIdx].Params[j].TypeKind = tySet then
          Inc(sz, TypeSlotSize(tySet))                    { 32-byte by-value set }
        else
          Inc(sz, 4);
      end;
      if (not Syms[idx].IsRef) and (not Syms[idx].IsArray) and
         (Syms[idx].TypeKind = tyRecord) then
      begin
        { By-value record: copy its whole stack argument into the frame slot,
          a dword at a time. The slot is ParamValueSize-rounded to 4, so the
          last partial dword of an odd-sized struct writes into its own
          padding. }
        for j := 0 to ((RecSize(Syms[idx].RecName) + 3) div 4) - 1 do
        begin
          EmitB($8B); EmitFrameDisp386($85, 8 + sz + j * 4);        { mov eax, [ebp+disp] }
          EmitB($89); EmitFrameDisp386($85, Syms[idx].Offset + j * 4);
        end;
      end
      else if (not Syms[idx].IsRef) and (not Syms[idx].IsArray) and
         (Syms[idx].TypeKind = tySet) then
      begin
        for j := 0 to (TypeSlotSize(tySet) div 4) - 1 do
        begin
          EmitB($8B); EmitFrameDisp386($85, 8 + sz + j * 4);      { mov eax, [ebp+disp] }
          EmitB($89); EmitFrameDisp386($85, Syms[idx].Offset + j * 4);
        end;
      end
      else if (Syms[idx].TypeKind = tyExtended) and
              (not ABIParamSlotIsPointer(Syms[idx].TypeKind, Syms[idx].IsRef,
                                         Syms[idx].IsArray)) then
      begin
        { By-value C long double: its 12 bytes of x87 80-bit, three dwords.
          bug-c-long-double-is-8-bytes-in-pxx-and-16-in-gcc }
        for j := 0 to 2 do
        begin
          EmitB($8B); EmitFrameDisp386($85, 8 + sz + j * 4);      { mov eax, [ebp+disp] }
          EmitB($89); EmitFrameDisp386($85, Syms[idx].Offset + j * 4);
        end;
      end
      else if (Syms[idx].TypeKind = tyDouble) and
              (not ABIParamSlotIsPointer(Syms[idx].TypeKind, Syms[idx].IsRef,
                                         Syms[idx].IsArray)) then
      begin
        { By-VALUE double only. A `var/out d: Double` is a pointer in one
          4-byte slot (the sz walk above already counts it as one, via
          Procs[procIdx].Params[j].IsRef), so the 8-byte copy here wrote past the slot — with the
          param at [ebp-4] the second dword landed on [ebp+0], the SAVED EBP.
          It falls through to the generic 4-byte handle copy below.
          `const a: array of Double` is the same trap wearing the element type:
          its slot is a 4-byte HANDLE, so it is excluded here too, by the same
          oracle the width walk above asks. }
        EmitB($8B); EmitFrameDisp386($85, 8 + sz);     { mov eax, [ebp+disp] }
        EmitB($89); EmitFrameDisp386($85, Syms[idx].Offset);
        EmitB($8B); EmitFrameDisp386($85, 12 + sz);    { mov eax, [ebp+disp+4] }
        EmitB($89); EmitFrameDisp386($85, Syms[idx].Offset + 4);
      end
      else if (not Syms[idx].IsRef) and (not Syms[idx].IsArray) and
              ((Syms[idx].TypeKind = tyInt64) or (Syms[idx].TypeKind = tyUInt64)) then
      begin
        { Int64/UInt64 by-value param: the caller pushes both dwords (8-byte arg
          slot), so copy the full 64-bit value into the frame slot. }
        EmitB($8B); EmitFrameDisp386($85, 8 + sz);     { mov eax, [ebp+disp] }
        EmitB($89); EmitFrameDisp386($85, Syms[idx].Offset);            { mov [off], eax }
        EmitB($8B); EmitFrameDisp386($85, 12 + sz);    { mov eax, [ebp+disp+4] }
        EmitB($89); EmitFrameDisp386($85, Syms[idx].Offset + 4);        { mov [off+4], eax }
      end
      else if CProgramMode and ProcCdecl[procIdx] and (not ProcVariadic[procIdx]) and
              (not Syms[idx].IsRef) and (not Syms[idx].IsArray) and
              (TypeIsOrdinal(Syms[idx].TypeKind) or (Syms[idx].TypeKind = tyPointer)) and
              (TypeSlotSize(Syms[idx].TypeKind) = 4) then
        { A C int or pointer LIVES in its argument slot, as gcc's does: the
          callee owns the cdecl argument area, so the parameter is [ebp+8+sz]
          itself and there is nothing to copy (a load and a store a parameter,
          and every read of it went to the copy). Its frame slot stays
          allocated, unused. Not variadic: va_start walks the argument area
          from the named parameters. }
        Syms[idx].Offset := 8 + sz
      else
      begin
        EmitB($8B); EmitFrameDisp386($85, 8 + sz);     { mov eax, [ebp+disp] }
        { Store at the param's type width: frame slots are packed by size, so a
          1-byte char/boolean sits adjacent to the next slot. A blanket 4-byte
          store would clobber that neighbour (e.g. a var-param pointer next to a
          Char arg). By-ref/array/handle params are always 4-byte. }
        if (not Syms[idx].IsRef) and (not Syms[idx].IsArray) and
           not (Syms[idx].TypeKind in [tyString, tyAnsiString, tyPointer, tyClass, tyVariant]) and
           (TypeSlotSize(Syms[idx].TypeKind) = 1) then
          begin EmitB($88); EmitB($85); EmitI32(Syms[idx].Offset); end          { mov [ebp+off], al }
        else if (not Syms[idx].IsRef) and (not Syms[idx].IsArray) and
           not (Syms[idx].TypeKind in [tyString, tyAnsiString, tyPointer, tyClass, tyVariant]) and
           (TypeSlotSize(Syms[idx].TypeKind) = 2) then
          begin EmitB($66); EmitB($89); EmitFrameDisp386($85, Syms[idx].Offset); end { mov [ebp+off], ax }
        else
          begin EmitB($89); EmitFrameDisp386($85, Syms[idx].Offset); end;          { mov [ebp+off], eax }
      end;
    end;
  end
  else if TargetArch = TARGET_AARCH64 then
  begin
    if ProcCdecl[procIdx] then
    begin
      { GENUINE AAPCS64 prologue for a proc that declared the C convention.
        int/pointer params take x0..x7 and float params take d0..d7, with the
        two banks counted INDEPENDENTLY -- the same split SysV uses, so
        f(i1,d1,i2,d2) receives i1,i2 in x0,x1 and d1,d2 in d0,d1, not
        positionally in x0..x3.
        bug-a-the-cdecl-soundness-reject-still-has-its-argument-shaped-door-on-four-targets

        The positional arm below is what a bodied proc got before, and it is
        still right for every non-cdecl proc: pxx's internal aarch64 convention
        IS positional, and the direct-call path matches it. The two arms are not
        a preference, they are two different ABIs.

        MIRRORED FROM ir_codegen_aarch64.inc's external-call marshalling, which
        is the proven AAPCS classification on this target (it is how pxx calls
        libc with float args). NOT mirrored from cparser.inc's aarch64 spill --
        that one is POSITIONAL and says so ("mirrors the Pascal aarch64 spill"),
        so unlike the x86-64 case there was no C-frontend AAPCS prologue to
        copy. Caller and callee must agree; the caller is the authority here.

        A by-REF param is a POINTER and belongs to the INT bank whatever its
        declared type. Getting that wrong on x86-64 was a segfault, not a wrong
        number (bug-a-a-by-ref-float-param-through-a-cdecl-fnptr-is-classified-sse).

        A by-value SINGLE arrives as a RAW single in s[n]: the caller does
        `fmov d[hi], x9` then `fcvt s[hi], d[hi]`. So the callee stores it with
        `str s[n]` and does NOT convert. A DOUBLE arrives in d[n] and is stored
        with `str d[n]` -- the positional arm below stores from x[i] instead,
        because there a double arrives as bits in a GPR.

        PAST EIGHT OF A BANK the argument arrives on the STACK, and the offset
        comes from ABIA64CdeclArgSlot -- the same oracle the caller asks, so the
        two cannot disagree. This used to be an outright refusal on both sides,
        which was honest but wrong the moment a C function always used the C ABI:
        a nine-int C function is ordinary code (lua's lcode.c has one) and it
        stopped compiling.
        The incoming stack block sits at [x29 + 16 + off] after the prologue's
        `stp x29,x30,[sp,#-16]!`, exactly where the positional arm below reads
        its own stack words -- same anchor, different offsets, because the two
        conventions place arguments differently.
        bug-a-aarch64-has-no-stack-argument-passing-for-the-three-c-abi-call-kinds }
      for i := 0 to nparams-1 do
      begin
        idx := Procs[procIdx].Params[i].SymIdx;
        sz := ParamSlotWordSize(idx);
        ABIA64CdeclArgSlotN(procIdx, i, 0, a64Fp, intIdx, stackOff,
                            a64NRegs, a64Size, a64Ind, a64Agg);
        A64FrameAddr8(Syms[idx].Offset);          { x8 := slot addr }
        if stackOff >= 0 then
        begin
          { Stack-passed: read the incoming doubleword into x9, then store it at
            this param's own width. A float on the stack is bits in memory, so
            there is no bank distinction to make here -- only the store width. }
          EmitLoadImmA64(10, 16 + stackOff);
          if CFrameAlign > 0 then
          begin
            { under the alignment stub (CEmitFrameAlignStub) the caller's
              words are above the stub's frame, whose x29 is at [x29] }
            EmitI32($F94003B1);                   { ldr x17, [x29] }
            EmitI32($8B0A022A);                   { add x10, x17, x10 }
          end
          else
            EmitI32($8B0A03AA);                   { add x10, x29, x10 }
          { a long double on the stack is its 16 binary128 bytes: a copy too }
          if a64Agg or (a64Fp and (a64Size = 16)) then
          begin
            { An AGGREGATE that did not fit its bank arrives whole, in its own
              bytes, and the slot is the same size -- so this is a copy, not a
              load. The tail is copied by its own bytes rather than rounding the
              count up, because the source is the caller's outgoing block and a
              doubleword read past a 12-byte HFA of singles reads a byte the
              program never passed. }
            for a64K := 0 to (a64Size div 8) - 1 do
            begin
              EmitI32($F9400149 or (a64K shl 10));            { ldr x9, [x10,#k*8] }
              EmitI32($F9000109 or (a64K shl 10));            { str x9, [x8, #k*8] }
            end;
            a64K := (a64Size div 8) * 8;
            if a64Size - a64K >= 4 then
            begin
              EmitI32($B9400149 or ((a64K div 4) shl 10));    { ldr w9, [x10,#k] }
              EmitI32($B9000109 or ((a64K div 4) shl 10));    { str w9, [x8, #k] }
              a64K := a64K + 4;
            end;
            if a64Size - a64K >= 2 then
            begin
              EmitI32($79400149 or ((a64K div 2) shl 10));    { ldrh w9, [x10,#k] }
              EmitI32($79000109 or ((a64K div 2) shl 10));    { strh w9, [x8, #k] }
              a64K := a64K + 2;
            end;
            if a64Size - a64K >= 1 then
            begin
              EmitI32($39400149 or (a64K shl 10));            { ldrb w9, [x10,#k] }
              EmitI32($39000109 or (a64K shl 10));            { strb w9, [x8, #k] }
            end;
          end
          else
          begin
            EmitI32($F9400149);                   { ldr x9, [x10] }
            if (Syms[idx].TypeKind = tySingle) and (not Syms[idx].IsRef) and
               (not Syms[idx].IsArray) then
              EmitI32($B9000109)                    { str w9, [x8] (raw single) }
            else if sz = 1 then EmitI32($39000109)  { strb w9, [x8] }
            else if sz = 2 then EmitI32($79000109)  { strh w9, [x8] }
            else if sz = 4 then EmitI32($B9000109)  { str  w9, [x8] }
            else EmitI32($F9000109);                { str  x9, [x8] }
          end;
        end
        else if a64Agg then
        begin
          { THE CALLEE'S HALF OF THE SAME DECISION, and it has to be the same
            decision: the caller loaded these registers out of the aggregate's
            bytes and the callee writes them back into its own slot, in the same
            order, at the same stride. A stride derived differently on the two
            sides is a call that type-checks and desynchronises.
            bug-a-an-aggregate-argument-is-a-pointer-by-construction-on-aarch64 }
          if a64Fp and (a64NRegs > 0) then a64ES := a64Size div a64NRegs
          else a64ES := 8;
          for a64K := 0 to a64NRegs - 1 do
            if not a64Fp then
              EmitI32($F9000100 + intIdx + a64K + (a64K shl 10))  { str x[n+k],[x8,#k*8] }
            else if a64ES = 16 then
              EmitI32($3D800100 + intIdx + a64K + (a64K shl 10))  { str q[n+k],[x8,#k*16] (long double HFA) }
            else if a64ES = 4 then
              EmitI32($BD000100 + intIdx + a64K + (a64K shl 10))  { str s[n+k],[x8,#k*4] }
            else
              EmitI32($FD000100 + intIdx + a64K + (a64K shl 10)); { str d[n+k],[x8,#k*8] }
        end
        else if a64Fp then
        begin
          if a64Size = 16 then
            EmitI32($3D800100 + intIdx)           { str q[n], [x8] (long double: binary128) }
          else if Syms[idx].TypeKind = tySingle then
            EmitI32($BD000100 + intIdx)           { str s[n], [x8] }
          else
            EmitI32($FD000100 + intIdx);          { str d[n], [x8] }
        end
        else
        begin
          if sz = 1 then EmitI32($39000100 + intIdx)        { strb w[n], [x8] }
          else if sz = 2 then EmitI32($79000100 + intIdx)   { strh w[n], [x8] }
          else if sz = 4 then EmitI32($B9000100 + intIdx)   { str w[n], [x8] }
          else EmitI32($F9000100 + intIdx);                 { str x[n], [x8] }
        end;
      end;
    end
    else
    for i := 0 to nparams-1 do
    begin
      idx := Procs[procIdx].Params[i].SymIdx;
      sz := ParamSlotWordSize(idx);
      if i < 8 then
      begin
        A64FrameAddr8(Syms[idx].Offset);   { x8 := the param's slot }
        if (Syms[idx].TypeKind = tySingle) and
           (not Syms[idx].IsRef) and (not Syms[idx].IsArray) then
        begin
          { Single by-value: x[i] holds the value as DOUBLE bits (value model);
            narrow to single before the 4-byte slot store. }
          EmitI32($9E670000 + (i shl 5));  { fmov d0, x[i] }
          EmitI32($1E624000);              { fcvt s0, d0 }
          EmitI32($BD000100);              { str s0, [x8] }
        end
        { Store parameter register i (x0..x7) into [x8] }
        else if sz = 1 then
          EmitI32($39000100 + i)
        else if sz = 2 then
          EmitI32($79000100 + i)
        else if sz = 4 then
          EmitI32($B9000100 + i)
        else
          EmitI32($F9000100 + i);
      end
      else
      begin
        { Stack-passed param (AAPCS): the caller left args 8.. in an outgoing
          block; after the prologue `stp x29,x30,[sp,#-16]!` the incoming block
          sits at [x29 + 16 + (i-8)*8]. Copy it into this param's local slot. }
        EmitLoadImmA64(9, 16 + (i - 8) * 8);
        if CFrameAlign > 0 then
        begin
          EmitI32($F94003B1);            { ldr x17, [x29]: the alignment stub's frame }
          EmitI32($8B090228);            { add x8, x17, x9  -> &incoming arg }
        end
        else
          EmitI32($8B0903A8);            { add x8, x29, x9  -> &incoming arg }
        EmitI32($F9400109);              { ldr x9, [x8]     -> arg value }
        A64FrameAddr8(Syms[idx].Offset);  { x8 := &local slot }
        if (Syms[idx].TypeKind = tySingle) and
           (not Syms[idx].IsRef) and (not Syms[idx].IsArray) then
        begin
          { Single by-value: the caller's slot holds DOUBLE bits (value model),
            as in the register half above }
          EmitI32($9E670120);            { fmov d0, x9 }
          EmitI32($1E624000);            { fcvt s0, d0 }
          EmitI32($BD000100);            { str s0, [x8] }
        end
        else if sz = 1 then
          EmitI32($39000109)            { strb w9, [x8] }
        else if sz = 2 then
          EmitI32($79000109)            { strh w9, [x8] }
        else if sz = 4 then
          EmitI32($B9000109)            { str w9, [x8] }
        else
          EmitI32($F9000109);           { str x9, [x8] }
      end;
    end;
  end
  else if TargetArch = TARGET_ARM32 then
  begin
    if ProcCdecl[procIdx] then
    begin
      { AAPCS soft-float (armel/gnueabi) prologue. THERE IS NO FLOAT BANK HERE
        -- the cross sysroot is armel, so doubles and singles travel in the CORE
        registers r0..r3 like everything else. The x86-64 and aarch64 arms split
        arguments into two independent register banks; that structure simply
        does not exist on this target, and copying it would be wrong.

        What DOES exist is an alignment rule, and it is the whole difference
        between this arm and the positional one below: an 8-byte BY-VALUE param
        (Int64/UInt64/Double/Extended) must start at an 8-byte-aligned offset,
        i.e. an EVEN word index, so `f(a: Integer; b: Double)` puts a in r0 and
        b in r2:r3 and SKIPS r1. The positional convention packs b into r1:r2.

        MEASURED, because the obvious test does not find this. `f(a: Double;
        b: Integer)` already printed the right answer on arm32 before this arm
        existed -- soft-float placement happens to coincide with positional when
        the double comes first. It is `f(a: Integer; b: Double)` that diverges,
        and it printed 7 where 9 was correct, the double arriving as zero. Reusing
        the aarch64 discriminating case here would have reported a false green.
        bug-a-the-cdecl-soundness-reject-still-has-its-argument-shaped-door-on-four-targets

        A by-REF or open-array param is a POINTER: one word, no alignment
        demand, whatever its declared type. Sizing it as an 8-byte double is
        what makes `var d: Double` segfault, and it is the same predicate that
        was wrong on x86-64 and aarch64
        (bug-a-a-by-ref-float-param-through-a-cdecl-fnptr-is-classified-sse).

        WORDS 4.. ARRIVE ON THE STACK, ASCENDING: word k sits at
        [fp + 8 + (k-4)*4]. fp+8 is the caller's sp at the call -- the same
        anchor the positional arm below uses -- but the DIRECTION is the
        opposite one. The positional convention pushes words in index order, so
        its lowest-index stack word ends up at the HIGHEST address and it reads
        [fp + 8 + (pnWords-1-k)*4]. AAPCS32 counts UP from the first stack word.
        Copying the positional formula here would agree with pxx's own caller
        and disagree with every real C toolchain -- which is exactly
        bug-a-riscv32-passes-stack-arguments-in-reverse-psabi-order, and it was
        invisible there for the same reason: pxx->pxx is self-consistent under
        either order.
        There is no arm32 gcc on this box, so the oracle used instead is
        GLIBC ITSELF -- an external variadic call into the armel sysroot's
        snprintf with more than four words of arguments, which no pxx-side
        convention can flatter. bug-a-arm32-cdecl-has-no-aapcs-stack-argument-area

        An 8-byte by-value param never straddles r3 and the stack: the even-word
        alignment bump moves it to word 4, so a stack 8-byte always starts at an
        even word index and therefore at an 8-byte-aligned offset from fp+8. }
      pnWords := 0;
      for i := 0 to nparams-1 do
      begin
        isEight := ((Procs[procIdx].Params[i].TypeKind = tyInt64) or
                    (Procs[procIdx].Params[i].TypeKind = tyUInt64) or
                    (Procs[procIdx].Params[i].TypeKind = tyDouble) or
                    (Procs[procIdx].Params[i].TypeKind = tyExtended)) and
                   (not ABIParamSlotIsPointer(Procs[procIdx].Params[i].TypeKind,
                                              Procs[procIdx].Params[i].IsRef,
                                              Procs[procIdx].Params[i].IsArray));
        if isEight then
        begin
          if (pnWords and 1) <> 0 then Inc(pnWords);   { 8-byte align }
          Inc(pnWords, 2);
        end
        else
          Inc(pnWords, 1);
      end;
      pw := 0;
      if C32RecRet(procIdx) < 0 then pw := 1;   { a struct result's pointer (EmitAggregateDestStash) }
      for i := 0 to nparams-1 do
      begin
        idx := Procs[procIdx].Params[i].SymIdx;
        if (Syms[idx].TypeKind = tyRecord) and (not Syms[idx].IsRef) and (not Syms[idx].IsArray) then
        begin
          { a struct by value: its own words, split between r0..r3 and the
            stack where it falls; an 8-aligned one starts at an even word }
          if C32RecAlign8(Syms[idx].RecName) and ((pw and 1) <> 0) then Inc(pw);
          EmitLoadImmArm32(9, Syms[idx].Offset);
          EmitI32($E08B9009);                                    { add r9, fp, r9 }
          for sz := 0 to C32RecWords(Syms[idx].RecName) - 1 do
          begin
            if pw < 4 then EmitI32($E4890004 or (pw shl 12))     { str r[pw], [r9], #4 }
            else
            begin
              Arm32LoadInWord(pw);
              EmitI32($E4890004);                                { str r0, [r9], #4 }
            end;
            Inc(pw);
          end;
          Continue;
        end;
        sz := ParamSlotWordSize(idx);
        isEight := ((Syms[idx].TypeKind = tyInt64) or (Syms[idx].TypeKind = tyUInt64) or
                    (Syms[idx].TypeKind = tyDouble) or (Syms[idx].TypeKind = tyExtended)) and
                   (not ABIParamSlotIsPointer(Syms[idx].TypeKind, Syms[idx].IsRef,
                                              Syms[idx].IsArray));
        if isEight and ((pw and 1) <> 0) then Inc(pw);   { skip the odd word }
        EmitLoadImmArm32(9, Syms[idx].Offset);
        EmitI32($E08B9009);                              { add r9, fp, r9 }
        if isEight then
        begin
          { r0 is free as scratch for the stack half: words 0..3 have already
            been spilled by the time pw reaches 4, and the loop only grows pw. }
          if pw < 4 then EmitI32($E5890000 or (pw shl 12))       { str r[pw], [r9] }
          else begin Arm32LoadInWord(pw); EmitI32($E5890000); end;
          whi := pw + 1;
          if whi < 4 then EmitI32($E5890004 or (whi shl 12))     { str r[pw+1], [r9,#4] }
          else begin Arm32LoadInWord(whi); EmitI32($E5890004); end;
          Inc(pw, 2);
        end
        else
        begin
          if pw < 4 then
          begin
            if sz = 1 then EmitI32($E5C90000 or (pw shl 12))       { strb r[pw], [r9] }
            else if sz = 2 then EmitI32($E1C900B0 or (pw shl 12))  { strh r[pw], [r9] }
            else EmitI32($E5890000 or (pw shl 12));                { str  r[pw], [r9] }
          end
          else
          begin
            Arm32LoadInWord(pw);              { ldr r0, [fp, #off] }
            if sz = 1 then EmitI32($E5C90000)                      { strb r0, [r9] }
            else if sz = 2 then EmitI32($E1C900B0)                 { strh r0, [r9] }
            else EmitI32($E5890000);                               { str  r0, [r9] }
          end;
          Inc(pw, 1);
        end;
      end;
    end
    else
    begin
    { Word-based spill: each scalar param is one machine word, an Int64/UInt64
      param is two (lo then hi). Word k arrives in r[k] when k<4, else on the
      stack at [fp + 8 + (pnWords-1-k)*4] (the caller pushed words in index
      order, leaving the lowest-index stack word at the highest address; see
      ir_codegen_arm32.inc IR_CALL). }
    { A by-ref or open-array Int64 param is a single pointer word, not a 64-bit
      value, so only count/spill it as two words when passed by value. A
      by-value record over 4 bytes (up to 8) is likewise two words -- mirrors
      the matching widening in ir_codegen_arm32.inc's IR_CALL arg-push loop
      (bug-arm32-record-byvalue-over-4-bytes-abi-gap); without it this loop
      counted such a param as one word while the caller (once fixed) pushes
      two, desyncing every later param's stack offset. }
    pnWords := 0;
    for i := 0 to nparams-1 do
      if ((Procs[procIdx].Params[i].TypeKind = tyInt64) or
          (Procs[procIdx].Params[i].TypeKind = tyUInt64) or
          (Procs[procIdx].Params[i].TypeKind = tyDouble) or
          (Procs[procIdx].Params[i].TypeKind = tyExtended)) and
         (not Procs[procIdx].Params[i].IsRef) and (not Procs[procIdx].Params[i].IsArray) then
        Inc(pnWords, 2)   { by-value 8-byte param (Int64/Double): two words }
      else if (Procs[procIdx].Params[i].TypeKind = tyRecord) and
              (not Procs[procIdx].Params[i].IsRef) and (not Procs[procIdx].Params[i].IsArray) and
              (i < MAX_PROC_PARAMS) and
              (RecSize(ProcParamRecId[procIdx * MAX_PROC_PARAMS + i]) > 4) and
              (RecSize(ProcParamRecId[procIdx * MAX_PROC_PARAMS + i]) <= 8) then
        Inc(pnWords, 2)   { by-value 5-8 byte record: two words }
      else Inc(pnWords, 1);
    pw := 0;
    for i := 0 to nparams-1 do
    begin
      idx := Procs[procIdx].Params[i].SymIdx;
      sz := ParamSlotWordSize(idx);
      EmitLoadImmArm32(9, Syms[idx].Offset);
      EmitI32($E08B9009);   { add r9, fp, r9 (slot addr) }
      if (((Syms[idx].TypeKind = tyInt64) or (Syms[idx].TypeKind = tyUInt64) or
           (Syms[idx].TypeKind = tyDouble) or (Syms[idx].TypeKind = tyExtended)) and
          (not Syms[idx].IsRef) and (not Syms[idx].IsArray)) or
         ((Syms[idx].TypeKind = tyRecord) and not Syms[idx].IsRef and not Syms[idx].IsArray and
          (RecSize(Syms[idx].RecName) > 4) and (RecSize(Syms[idx].RecName) <= 8)) then
      begin
        { lo = word pw -> [r9]; hi = word pw+1 -> [r9, #4] }
        if pw < 4 then EmitI32($E5890000 or (pw shl 12))
        else begin EmitI32($E59B0000 or (8 + (pnWords-1-pw)*4)); EmitI32($E5890000); end;
        whi := pw + 1;
        if whi < 4 then EmitI32($E5890004 or (whi shl 12))
        else begin EmitI32($E59B0000 or (8 + (pnWords-1-whi)*4)); EmitI32($E5890004); end;
        Inc(pw, 2);
      end
      else
      begin
        if pw < 4 then
        begin
          if sz = 1 then EmitI32($E5C90000 or (pw shl 12))  { strb r[pw], [r9] }
          else if sz = 2 then EmitI32($E1C900B0 or (pw shl 12))
          else EmitI32($E5890000 or (pw shl 12));            { str r[pw], [r9] }
        end
        else
        begin
          EmitI32($E59B0000 or (8 + (pnWords - 1 - pw) * 4)); { ldr r0, [fp, #off] }
          if sz = 1 then EmitI32($E5C90000)
          else if sz = 2 then EmitI32($E1C900B0)
          else EmitI32($E5890000);
        end;
        Inc(pw, 1);
      end;
    end;
    end;
  end
  else if TargetArch = TARGET_RISCV32 then
  begin
    { RV32 word-based convention: args arrive in a0..a7 (word k in a[k]); each
      scalar param is one word, a by-value Int64/UInt64 is two (lo then hi).
      Words 8+ stay on the CALLER's stack (it keeps the whole pushed word
      block live across the call when the total exceeds 8) in RISC-V psABI
      order: word k>=8 sits at [entry_sp + (k-8)*4] = [s0 + 16 + (k-8)*4]
      after the ra/s0 prologue, counting UP from the first stack word. The
      call side (ir_codegen_riscv32.inc, all three of IR_CALL, IR_CALL_IND
      and IR_VIRTUAL_CALL) puts the tail into that order via
      EmitStackTailToPsABIOrderRISCV32.

      This USED to read [entry_sp + (pnWords-1-k)*4] -- descending -- on both
      sides, so pxx->pxx agreed and every internal probe passed while a real C
      toolchain disagreed at ten or more words.
      bug-a-riscv32-passes-stack-arguments-in-reverse-psabi-order }
    pnWords := 0;
    for i := 0 to nparams-1 do
      if ((Procs[procIdx].Params[i].TypeKind = tyInt64) or
          (Procs[procIdx].Params[i].TypeKind = tyUInt64) or
          (Procs[procIdx].Params[i].TypeKind = tyDouble)) and
         (not Procs[procIdx].Params[i].IsRef) and (not Procs[procIdx].Params[i].IsArray) then
        Inc(pnWords, 2)
      { A by-value 5-8 byte record is two words, matching the caller's arg
        push (ir_codegen_riscv32.inc) — without this the spill counted one
        word and every later param's stack offset desynced. Mirrors arm32
        v137 (bug-riscv32-byval-record-param-one-word). }
      else if (Procs[procIdx].Params[i].TypeKind = tyRecord) and
              (not Procs[procIdx].Params[i].IsRef) and
              (not Procs[procIdx].Params[i].IsArray) and
              (i < MAX_PROC_PARAMS) and
              (RecSize(ProcParamRecId[procIdx * MAX_PROC_PARAMS + i]) > 4) and
              (RecSize(ProcParamRecId[procIdx * MAX_PROC_PARAMS + i]) <= 8) then
        Inc(pnWords, 2)
      else if (Procs[procIdx].Params[i].TypeKind = tySet) and
         (not Procs[procIdx].Params[i].IsRef) and (not Procs[procIdx].Params[i].IsArray) then
        Inc(pnWords, 8)   { by-value 32-byte set: 8 words inline (mirrors i386) }
      else
        Inc(pnWords, 1);
    pw := 0;
    if C32RecRet(procIdx) < 0 then pw := 1;   { a C struct result's pointer is word 0 }
    for i := 0 to nparams-1 do
    begin
      idx := Procs[procIdx].Params[i].SymIdx;
      sz := ParamSlotWordSize(idx);
      { through s0 directly when the whole slot (a by-value set is the
        widest, 32 bytes) is within its 12-bit reach; t0 only for a far one }
      rvBase := reg_s0;
      rvOff := Syms[idx].Offset;
      if (rvOff < -2048) or (rvOff + 32 > 2047) then
      begin
        EmitFrameAddrRISCV32(reg_t0, rvOff);
        rvBase := reg_t0;
        rvOff := 0;
      end;
      if (Syms[idx].TypeKind = tySet) and
         (not Syms[idx].IsRef) and (not Syms[idx].IsArray) then
      begin
        { by-value set: rebuild all 8 words in the 32-byte param slot; word
          pw+w comes from a[pw+w] or, past a7, from the caller-kept stack
          block (same formula as the scalar stack-arg path). }
        for sz := 0 to 7 do
        begin
          if pw + sz < 8 then
            rv32_sw(reg_a0 + pw + sz, rvBase, rvOff + sz * 4)
          else
          begin
            rv32_lw(reg_t1, reg_s0, 16 + ((pw + sz) - 8) * 4);
            rv32_sw(reg_t1, rvBase, rvOff + sz * 4);
          end;
        end;
        Inc(pw, 8);
      end
      else if (((Syms[idx].TypeKind = tyInt64) or (Syms[idx].TypeKind = tyUInt64) or
          (Syms[idx].TypeKind = tyDouble)) and
         (not Syms[idx].IsRef) and (not Syms[idx].IsArray)) or
         { by-value 5-8 byte record: two words inline in the slot, same as
           Int64 — the slot is sized to hold the whole record (parser's
           ParamSize) and the caller pushes both words. Mirrors arm32 v137. }
         ((Syms[idx].TypeKind = tyRecord) and
          (not Syms[idx].IsRef) and (not Syms[idx].IsArray) and
          (RecSize(Syms[idx].RecName) > 4) and (RecSize(Syms[idx].RecName) <= 8)) then
      begin
        { a double/int64 wholly on the stack starts 8-aligned
          (Rv32PadStackPair); a 5-8 byte record keeps its word }
        if ((Syms[idx].TypeKind <> tyRecord) or
            (ProcRecParamIsC(procIdx, i) and C32RecAlign8(Syms[idx].RecName))) and
           (pw >= 9) and ((pw and 1) = 1) then
          Inc(pw);
        if pw < 8 then
          rv32_sw(reg_a0 + pw, rvBase, rvOff)                       { lo (word pw) }
        else
        begin
          rv32_lw(reg_t1, reg_s0, 16 + (pw - 8) * 4);
          rv32_sw(reg_t1, rvBase, rvOff);
        end;
        if pw + 1 < 8 then
          rv32_sw(reg_a0 + pw + 1, rvBase, rvOff + 4)                   { hi (word pw+1) }
        else
        begin
          rv32_lw(reg_t1, reg_s0, 16 + ((pw + 1) - 8) * 4);
          rv32_sw(reg_t1, rvBase, rvOff + 4);
        end;
        Inc(pw, 2);
      end
      else
      begin
        if pw < 8 then
        begin
          if sz = 1 then rv32_sb(reg_a0 + pw, rvBase, rvOff)
          else if sz = 2 then rv32_sh(reg_a0 + pw, rvBase, rvOff)
          else rv32_sw(reg_a0 + pw, rvBase, rvOff);
        end
        else
        begin
          rv32_lw(reg_t1, reg_s0, 16 + (pw - 8) * 4);
          if sz = 1 then rv32_sb(reg_t1, rvBase, rvOff)
          else if sz = 2 then rv32_sh(reg_t1, rvBase, rvOff)
          else rv32_sw(reg_t1, rvBase, rvOff);
        end;
        Inc(pw, 1);
      end;
    end;
  end
  else if TargetArch = TARGET_XTENSA then
  begin
    { Call0 ABI word-based convention: args arrive in a2..a7 (word k in a[2+k]);
      each scalar param is one word, a by-value Int64/UInt64 is two (lo then hi).
      The call side (ir_codegen_xtensa.inc IR_CALL) pushes the matching word
      layout. Words 6 and up did not fit the register set: the caller left them
      in its own frame at its sp+0, sp+4, ... which — a15 being the frame base
      recorded before locals were reserved — this callee reads back at
      a15 + xtInBias + (pw-6)*4. The bias is the distance a15 sits BELOW the
      caller's sp: the `entry` frame on windowed, the a0/a15 save area on Call0.
      Same layout xtensa gcc uses, so IDF can call in and be called out of. }
    pw := 0;
    { Windowed carries the hidden aggregate-result pointer as the implicit
      FIRST argument word (EmitAggregateDestStash already spilled it), so the
      declared parameters start at word 1. Call0 uses a8 and does not shift.
      The shift asks the CALLER's question (ir_codegen_xtensa.inc IR_CALL:
      ABIRetViaHiddenDestProc), not whether this body allocated a slot to
      stash the pointer in. A NilPy __init__ has a hidden-dest RetType and no
      dest slot (isCtor skips $pyresult), so the caller sent word 0 = the
      scratch dest and this loop read it as `self`: every field __init__
      stored went into the caller's scratch and every S3 object came back
      zeroed. Every other target carries the pointer in a NON-argument
      register (r10, ecx, x8, r12, t1), which is why only windowed xtensa
      could see the two predicates disagree. }
    if (XtensaABI = XTENSA_ABI_WINDOWED) and ABIRetViaHiddenDestProc(procIdx) then
      pw := 1;
    if C32RecRet(procIdx) > 0 then pw := 0        { a C struct result in registers }
    else if C32RecRet(procIdx) < 0 then pw := 1;  { its pointer is word 0 under Call0 too }
    if XtensaABI = XTENSA_ABI_WINDOWED then
      xtInBias := 32                       { entry sp, 32 in the prologue }
    else
      xtInBias := 16;                      { addi sp, sp, -16 (a0/a15 saved) }
    for i := 0 to nparams-1 do
    begin
      idx := Procs[procIdx].Params[i].SymIdx;
      sz := ParamSlotWordSize(idx);
      if XtensaABI = XTENSA_ABI_WINDOWED then
      begin
        { a15, not EmitFrameAddrXtensa's a7: a7 still holds incoming word 5
          here. Past addi's -128..127 the offset goes through a8 itself --
          seventeen Variant-sized NilPy params (16 bytes each) reach it, where
          seventeen Pascal Integers do not. EmitLoadConstXtensa touches
          nothing but its destination. }
        if (Syms[idx].Offset >= -128) and (Syms[idx].Offset <= 127) then
          xtensa_addi(reg_xtensa_a8, reg_xtensa_a15, Syms[idx].Offset)
        else
        begin
          EmitLoadConstXtensa(reg_xtensa_a8, Syms[idx].Offset);
          xtensa_add(reg_xtensa_a8, reg_xtensa_a15, reg_xtensa_a8);
        end;
      end
      else
        EmitFrameAddrXtensa(reg_xtensa_a8, Syms[idx].Offset);
      if ParamIsCRec32(procIdx, i) then
      begin
        { a struct by value, in its own words (XtRecPad) }
        Inc(pw, XtRecPad(Syms[idx].RecName, pw));
        for sz := 0 to C32RecWords(Syms[idx].RecName) - 1 do
        begin
          if pw < 6 then xtVReg := reg_xtensa_a2 + pw
          else
          begin
            XtL32iFar(reg_xtensa_a10, reg_xtensa_a15, xtInBias + (pw - 6) * 4);
            xtVReg := reg_xtensa_a10;
          end;
          XtS32iFar(xtVReg, reg_xtensa_a8, sz * 4, reg_xtensa_a9);
          Inc(pw);
        end;
        Continue;
      end;
      { Where word pw arrived. a10 is scratch here (it is the callee's own
        first OUTGOING argument register, dead until this proc makes a call). }
      if pw < 6 then
        xtVReg := reg_xtensa_a2 + pw
      else
      begin
        { An `interrupt;` handler's prologue saves 48 extra bytes first, so its
          a15 sits at a different bias — it takes no parameters, and a stack
          argument there would silently read the wrong slot. }
        if ProcIsInterrupt[procIdx] then
          Error('target xtensa: an interrupt handler cannot take stack arguments');
        XtL32iFar(reg_xtensa_a10, reg_xtensa_a15, xtInBias + (pw - 6) * 4);
        xtVReg := reg_xtensa_a10;
      end;
      if (Syms[idx].TypeKind = tySet) and
         (not Syms[idx].IsRef) and (not Syms[idx].IsArray) then
      begin
        { A BY-VALUE SET IS EIGHT WORDS AND THIS LOOP COUNTED IT AS ONE.

          The call side (ir_codegen_xtensa.inc's tySet arm) pushes all eight
          words of the 32-byte mask inline, mirroring i386 and riscv32. This
          spill had no set arm at all, so it fell to the one-word default: it
          stored word 0 into the parameter's 32-byte slot, left the other 28
          bytes as whatever the frame held, and advanced pw by ONE.

          Two symptoms, and the quiet one is the dangerous half:

            `procedure F(s: TS)` with s = [1,2,40,100,200,255] printed
            `1 2 | count=2` against the oracle's `1 2 40 100 200 255 |
            count=6`. Everything above bit 31 was gone. A probe with only low
            members reads CORRECT -- word 0 is the word that does arrive -- so
            the natural small test cannot see this, and the natural small test
            is what a fresh zeroed frame makes pass for the rest of the mask.

            Every parameter AFTER the set read 0, because pw was seven words
            behind for the whole remainder of the signature. That is the loud
            one, and it is the one that gets reported.

          The word count is `TypeSlotSize(tySet) div 4` on BOTH sides rather
          than a literal 8, because the two must agree and a literal in two
          files is how they stop agreeing. arm32 and riscv32 record the same
          lesson for the 5-8 byte record (three places counting one width, and
          fixing two of three turns data loss into active corruption).

          No even-word alignment skip: the caller's set arm does not emit one
          either, and this convention is INTERNAL -- the two sides must agree
          with each other rather than with gcc, which is the same argument the
          record arm below makes for SHARING the 64-bit alignment branch. }
        xtSetWords := TypeSlotSize(tySet) div 4;
        for xtSetW := 0 to xtSetWords - 1 do
        begin
          if pw + xtSetW < 6 then
            xtVReg2 := reg_xtensa_a2 + pw + xtSetW
          else
          begin
            if ProcIsInterrupt[procIdx] then
              Error('target xtensa: an interrupt handler cannot take stack arguments');
            XtL32iFar(reg_xtensa_a10, reg_xtensa_a15,
                        xtInBias + (pw + xtSetW - 6) * 4);
            xtVReg2 := reg_xtensa_a10;
          end;
          xtensa_s32i(xtVReg2, reg_xtensa_a8, xtSetW * 4);
        end;
        Inc(pw, xtSetWords);
      end
      else if ((Syms[idx].TypeKind = tyInt64) or (Syms[idx].TypeKind = tyUInt64) or
          (Syms[idx].TypeKind = tyDouble) or
          ((Syms[idx].TypeKind = tyRecord) and
           (RecSize(Syms[idx].RecName) > 4) and
           (RecSize(Syms[idx].RecName) <= 8))) and
         (not Syms[idx].IsRef) and (not Syms[idx].IsArray) then
      begin
        { A 5-8 byte by-value RECORD is spilled by this same two-word path, and
          it is the third of three spots that each counted 4 bytes where the
          type is 8 — the other two are IR_LOAD_SYM and the by-value call-arg
          push loop, both in ir_codegen_xtensa.inc. All three must land
          together: arm32 recorded for the identical defect that fixing the
          word count without the slot "turned the data loss into active
          corruption", and that is exactly what a two-of-three state measures
          as — the caller pushes two words, this spill consumed one and did
          Inc(pw, 1), so every parameter AFTER the record shifted by a word and
          the rows changed value instead of becoming correct.
          bug-a-a-by-value-wide-record-on-xtensa-renders-a-live-address

          The width is asked as RecSize(Syms[idx].RecName), NOT as `sz`. `sz` is
          ParamSlotWordSize(idx), and ParamSize answers the SLOT-LAYOUT question through
          ABIParamSlotIsPointer, which holds tyRecord unconditionally -- so `sz`
          is TARGET_PTR_SIZE (4 here) for every record regardless of its real
          width, and a `sz > 4` guard is dead code that compiles, self-hosts and
          silently never fires. It was written that way first and measured as a
          byte-identical repro. AllocParam does not have the bug because it asks
          RecSize(LastTypeRecId) directly; ParamSize and AllocParam therefore
          disagree about a 5-8 byte by-value record on a 32-bit target, which is
          filed separately rather than changed here.

          arm32 and riscv32 already spell it RecSize(Syms[idx].RecName) in this
          same procedure, a few dozen lines up -- this arm is the third copy of
          a rule two backends had, so it is written to match them exactly rather
          than to be independently clever. The even-word alignment rule below
          then applies to it as to an Int64, and the caller's record arm calls
          XtensaPadTo64Xtensa for exactly that reason -- it did not at first,
          and the two-of-three state that produced is described above.

          The 64-bit ALIGNMENT skip below is deliberately shared. A record is
          not a C `long long` and xtensa's C ABI would not align an 8-byte
          struct to an even word — but this convention is INTERNAL (the arm is
          guarded to non-external callees on the call side), and the two sides
          must agree with each other, not with gcc. Sharing the branch is what
          guarantees they do; a separate record branch here would be a fourth
          place to count words, which is how this bug got three.

          The xtensa C ABI starts a 64-bit argument at an EVEN word index, so an
          odd index skips one word — the caller's XtensaPadTo64Xtensa emits that
          same skip, and both sides must apply the rule or neither. Without it
          here, a routine CALLED FROM C read the parameter one register early:
          gcc puts f(int, long long)'s second argument in a4:a5, this spill read
          a3:a4 (measured against xtensa-esp32s3-elf-gcc, both ABIs).
          bug-a-pxx-callee-uses-internal-abi-for-64bit-params-called-from-c }
        if (pw and 1) = 1 then
        begin
          Inc(pw);
          if pw < 6 then
            xtVReg := reg_xtensa_a2 + pw
          else
          begin
            if ProcIsInterrupt[procIdx] then
              Error('target xtensa: an interrupt handler cannot take stack arguments');
            XtL32iFar(reg_xtensa_a10, reg_xtensa_a15, xtInBias + (pw - 6) * 4);
            xtVReg := reg_xtensa_a10;
          end;
        end;
        xtensa_s32i(xtVReg, reg_xtensa_a8, 0);                 { lo (word pw) }
        if pw + 1 < 6 then
          xtVReg2 := reg_xtensa_a2 + pw + 1
        else
        begin
          { The pair may straddle the boundary: lo in the last register, hi in
            the first stack slot. }
          XtL32iFar(reg_xtensa_a10, reg_xtensa_a15, xtInBias + (pw + 1 - 6) * 4);
          xtVReg2 := reg_xtensa_a10;
        end;
        xtensa_s32i(xtVReg2, reg_xtensa_a8, 4);                { hi (word pw+1) }
        Inc(pw, 2);
      end
      else
      begin
        if sz = 1 then xtensa_s8i(xtVReg, reg_xtensa_a8, 0)
        else if sz = 2 then xtensa_s16i(xtVReg, reg_xtensa_a8, 0)
        else xtensa_s32i(xtVReg, reg_xtensa_a8, 0);
        Inc(pw, 1);
      end;
    end;
    if XtensaABI = XTENSA_ABI_WINDOWED then
    begin
      xtensa_addi(reg_xtensa_a7, reg_xtensa_a15, -XT_FP_BIAS);
      XtFpBias := XT_FP_BIAS;
    end;
  end
  else
  if ProcCdecl[procIdx] and (TargetArch = TARGET_X86_64) then
  begin
    { GENUINE SysV prologue for a proc whose declaration selected the C
      convention. Integer and SSE classes have INDEPENDENT register counts
      (int/ptr -> rdi,rsi,rdx,rcx,r8,r9; float/double -> xmm0..xmm7); anything
      past either bank spills to 8-byte stack slots from [rbp+16] upward, in
      left-to-right order across both classes.
      feature-cdecl-bodied-sysv-prologue

      WHY THIS ARM HAS TO EXIST. Without it a bodied `cdecl` proc received the
      INTERNAL convention (every param in a GP register by position, >6
      all-stack) while every cdecl CALL site marshalled true SysV, and the two
      coincide only for <=6 integer/pointer params. ir.inc rejects the unsound
      binding -- but only in the ASSIGNMENT shape, so `Take(@MyCb)` walked past
      it and silently printed 4261032 where 9 was correct
      (bug-a-a-cdecl-procaddr-passed-as-an-argument-escapes-the-sysv-soundness-reject).

      A by-value SINGLE arrives as a RAW single in its xmm register, not as
      double bits: the caller narrows with `cvtsd2ss xmm[n],xmm[n]` before the
      call, so the callee stores it with movss and does NOT convert. That pairing
      is the one the C frontend has been running on for its whole life. The
      LANDMINE comment on the internal arm below applies here too -- this is a
      second place x86-64 decides where tySingle gets narrowed.

      THE DUPLICATE IS GONE -- this is now the ONLY SysV classification.
      cparser.inc used to carry a second full copy, because the C frontend
      needed a SysV prologue before this shared layer existed, and this comment
      used to warn "do not fix one of these two without the other" and point at
      cparser.inc:11282. Both halves of that are now false and the second was
      the more dangerous: the line had drifted onto unrelated va_arg code, so
      the citation sent a reader to a real line that was not the thing it named.
      refactor-a-collapse-the-c-frontend-sysv-prologue-copy did the collapse
      (it is in done/); cparser.inc's block is now a comment explaining what it
      used to hold, ending in a bare call to EmitParamSpillsForTarget. Its
      dispatch stays correct by construction: this arm is taken only for
      ProcCdecl[procIdx], which is False for a C declaration bound to a Pascal
      routine, and that case must keep the Pascal prologue.
      So edit here and only here. }
    X64ArgIntactCount := 0;
    intIdx := 0;
    { SysV MEMORY-class record result: rdi is the hidden destination, so the
      declared integer arguments start at rsi (ABIX64SysVRet). }
    if ABIX64SysVRet(procIdx, retC0, retC1) = 0 then intIdx := 1;
    sseIdx := 0;
    stackOff := 16;
    { PARAM vs SLOT on the CALLEE side, the mirror of the caller split in the
      SysV arms of IREmitNode. This walk advanced intIdx/sseIdx exactly once per
      PARAMETER, which is the same conflation: a by-value aggregate arrives in 0,
      1 or 2 registers and this could only ever consume one.

      The caller needed slot ARRAYS because it pushes right-to-left and pops
      left-to-right. This side walks parameters in order and consumes registers
      in order, so the seam it needs is just an inner loop over the slots of one
      parameter -- and at one iteration that is byte-identical AND semantically
      identical, the early Continue included: a Continue in a one-trip inner loop
      ends the same iteration it would have ended before.

      dstOff is where step 2 puts the second eightbyte. Today sIdx is always 0,
      so it is exactly Syms[idx].Offset and not a byte moves.
      Step 1 of
      bug-a-c-a-by-value-struct-parameter-is-passed-as-a-pointer-to-every-c-abi-callee. }
    for i := 0 to nparams-1 do
    begin
      idx := Procs[procIdx].Params[i].SymIdx;
      sz := ParamSlotWordSize(idx);
      { STEP 2. The oracle answers both questions this loop used to answer for
        itself: how many slots the parameter occupies, and which bank each one
        arrives in. It also ADVANCES intIdx/sseIdx, so the per-slot code below
        no longer increments them -- there is one bank accountant now, and it
        is the same one the caller uses. }
      ABISysVArgPlace(Syms[idx].TypeKind, Syms[idx].IsRef, Syms[idx].IsArray,
                      Syms[idx].RecName, intIdx, sseIdx,
                      nSlotsForParam, plMem, plS0, plS1, plR0, plR1, plAgg);
      { An aggregate slot is a whole eightbyte whatever the record's size: the
        frame slot is rounded up to a multiple of 8 (ParamValueSize), so storing
        8 bytes for a 3-byte struct writes into that struct's own padding. }
      if plAgg then sz := 8;
      { SysV: an __int128 in memory sits at a 16-byte aligned slot. rbp+16 is
        the caller's 16-aligned rsp, so an odd eightbyte position skips one,
        the mirror of the caller's pad slot in IREmitNode's C call arms.
        feature-c-int128-other-targets-float-and-narrow-modes }
      if plMem and plAgg and
         SysVMemArgAlign16(Syms[idx].TypeKind, Syms[idx].RecName, Syms[idx].IsRef, Syms[idx].IsArray) then
        stackOff := 16 + AlignTo(stackOff - 16,
          SysVMemArgAlign(Syms[idx].TypeKind, Syms[idx].RecName, Syms[idx].IsRef, Syms[idx].IsArray));
      for sIdx := 0 to nSlotsForParam - 1 do
      begin
        if sIdx = 0 then begin slotSse := plS0; slotReg := plR0; end
        else begin slotSse := plS1; slotReg := plR1; end;
        if plMem then begin slotSse := False; slotReg := -1; end;
        dstOff := Syms[idx].Offset + sIdx * 8;
        if slotSse then
        begin
          if slotReg >= 16 then
          begin
            { the upper half of a vector's xmm register: stored with the
              lower one, as a 16-byte load of two 8-byte stores stalls }
            Continue;
          end;
          if (slotReg >= 0) and (sIdx = 0) and (nSlotsForParam = 2) and plS1 and (plR1 = 16 + slotReg) then
          begin
            EmitB($0F); EmitB($11); EmitB($85 + slotReg * 8);   { movups [rbp+off], xmm[n] }
            X64FinishRbpDisp(dstOff);
            Continue;
          end;
          if slotReg >= 0 then
          begin
            if Syms[idx].TypeKind = tySingle then EmitB($F3) else EmitB($F2);
            EmitB($0F); EmitB($11);                    { movss/movsd [rbp+off], xmm[n] }
            case slotReg of
              0: EmitB($85);  1: EmitB($8D);  2: EmitB($95);  3: EmitB($9D);
              4: EmitB($A5);  5: EmitB($AD);  6: EmitB($B5);  7: EmitB($BD);
            end;
            X64FinishRbpDisp(dstOff);
            Continue;
          end;
          { 9th+ float: a Single is the low 4 bytes of its slot (psABI;
            X64NarrowStackFloat is the caller's half) }
          X64LoadStackParam(stackOff);
          Inc(stackOff, 8);
          if (Syms[idx].TypeKind = tySingle) and (nSlotsForParam = 1) and (not plAgg) then
          begin
            EmitB($89); EmitB($85); X64FinishRbpDisp(dstOff);   { mov [rbp+off], eax }
            Continue;
          end;
          EmitAsmX64(['mov [rbp+%], rax', dstOff]);
          Continue;
        end;

        if slotReg < 0 then
        begin
          X64LoadStackParam(stackOff);
          Inc(stackOff, 8);
          if sz = 1 then begin EmitB($88); EmitB($85); end          { mov [rbp+off], al }
          else if sz = 2 then begin EmitB($66); EmitB($89); EmitB($85); end
          else if sz = 4 then begin EmitB($89); EmitB($85); end
          else begin EmitB($48); EmitB($89); EmitB($85); end;
          X64FinishRbpDisp(dstOff);
          Continue;
        end;

        { an 8-byte integer param stays in its argument register too:
          X64ArgIntactSym/Reg, for the residency init }
        if ((sz = 8) or X64ArgIntactInt32(idx)) and (nSlotsForParam = 1) and (not plAgg) and
           (not Syms[idx].IsRef) and (not Syms[idx].IsArray) and
           (X64ArgIntactCount < 6) then
        begin
          X64ArgIntactSym[X64ArgIntactCount] := idx;
          case slotReg of
            0: X64ArgIntactReg[X64ArgIntactCount] := 7;   { rdi }
            1: X64ArgIntactReg[X64ArgIntactCount] := 6;   { rsi }
            2: X64ArgIntactReg[X64ArgIntactCount] := 2;   { rdx }
            3: X64ArgIntactReg[X64ArgIntactCount] := 1;   { rcx }
            4: X64ArgIntactReg[X64ArgIntactCount] := 8;   { r8 }
          else X64ArgIntactReg[X64ArgIntactCount] := 9;   { r9 }
          end;
          Inc(X64ArgIntactCount);
        end;
        if slotReg < 4 then
        begin
          if sz = 1 then
          begin
            { slotReg, NOT intIdx: the oracle has already advanced the bank
              counter past this slot, so intIdx here named the NEXT argument's
              register. dil/sil need the REX prefix to be addressable at all --
              without it $88 /r with reg=6 is `mov %dh`, the high byte of rdx.
              It assembles, it runs, and it writes the wrong byte from the wrong
              register. This was the one reader of intIdx left behind by the
              conversion; it survived because it is a nested `if` rather than a
              branch condition or a case selector. }
            if (slotReg = 0) or (slotReg = 1) then EmitB($40);  { REX for dil, sil }
            EmitB($88);
          end
          else if sz = 2 then begin EmitB($66); EmitB($89); end
          else if sz = 4 then EmitB($89)
          else begin EmitB($48); EmitB($89); end;
          case slotReg of
            0: EmitB($BD);   { rdi }
            1: EmitB($B5);   { rsi }
            2: EmitB($95);   { rdx }
            3: EmitB($8D);   { rcx }
          end;
          X64FinishRbpDisp(dstOff);
        end
        else if slotReg = 4 then
        begin
          if sz = 1 then begin EmitB($44); EmitB($88); EmitB($85); end
          else if sz = 2 then begin EmitB($66); EmitB($44); EmitB($89); EmitB($85); end
          else if sz = 4 then begin EmitB($44); EmitB($89); EmitB($85); end
          else begin EmitB($4C); EmitB($89); EmitB($85); end;
          X64FinishRbpDisp(dstOff);
        end
        else
        begin
          if sz = 1 then begin EmitB($44); EmitB($88); EmitB($8D); end
          else if sz = 2 then begin EmitB($66); EmitB($44); EmitB($89); EmitB($8D); end
          else if sz = 4 then begin EmitB($44); EmitB($89); EmitB($8D); end
          else begin EmitB($4C); EmitB($89); EmitB($8D); end;
          X64FinishRbpDisp(dstOff);
        end;
      end;
    end;
    X64ArgIntactAt := CodeLen;   { nothing below has touched rdi..r9 yet }
  end
  else
  if nparams > 6 then
  begin
    { All-stack internal convention for procs with more than 6 parameters
      (bug-many-param-call-corruption: the register convention silently
      shifted arguments). The caller pushed every arg left to right and
      cleans up after the call, so param i of n sits at
      [rbp + 16 + (n-1-i)*8]. Copy each into its frame slot. }
    for i := 0 to nparams-1 do
    begin
      idx := Procs[procIdx].Params[i].SymIdx;
      sz := ParamSlotWordSize(idx);
      EmitAsmX64(['mov rax, [rbp+%]', 16 + (nparams - 1 - i) * 8]);
      if (Syms[idx].TypeKind = tySingle) and
         (not Syms[idx].IsRef) and (not Syms[idx].IsArray) then
      begin
        { Single by-value: rax holds double bits; narrow to single before store. }
        EmitAsmX64([
          'movq xmm0, rax',
          'cvtsd2ss xmm0, xmm0']);
        EmitAsmX64(['movss [rbp+%], xmm0', Syms[idx].Offset]);
        Continue;
      end;
      if sz = 1 then
      begin
        EmitB($88); EmitB($85);                   { mov [rbp+off], al }
      end
      else if sz = 2 then
      begin
        EmitB($66); EmitB($89); EmitB($85);       { mov [rbp+off], ax }
      end
      else if sz = 4 then
      begin
        EmitB($89); EmitB($85);                   { mov [rbp+off], eax }
      end
      else
      begin
        EmitB($48); EmitB($89); EmitB($85);       { mov [rbp+off], rax }
      end;
      EmitI32(Syms[idx].Offset);
    end;
  end
  else
  { Copy params from registers to stack: mov [rbp+off], rdi/rsi/rdx/rcx/r8/r9 }
  begin
  X64ArgIntactCount := 0;
  for i := 0 to nparams-1 do
  begin
    idx := Procs[procIdx].Params[i].SymIdx;
    sz := ParamSlotWordSize(idx);
    if (Syms[idx].TypeKind = tySingle) and
       (not Syms[idx].IsRef) and (not Syms[idx].IsArray) then
    begin
      { Single by-value param: the arg register holds the value as DOUBLE bits
        (the IR float value model). Narrow to single before the 4-byte slot
        store, else the low dword of the double bits is garbage.
        LANDMINE — the tySingle narrow point is NOT uniform across targets: x86-64
        and aarch64 narrow HERE in the CALLEE prologue (caller pushes double bits
        in a GPR); i386 and arm32 narrow in the CALLER before the 4-byte push
        (ir_codegen386.inc / ir_codegen_arm32.inc). Looks innocent and local, but
        a float-ABI change must touch the matching site on every target — see
        devdocs/progress/done/feature-single-first-class.md. }
      case i of
        0: begin EmitAsmX64(['mov rax, rdi']); end;
        1: begin EmitAsmX64(['mov rax, rsi']); end;
        2: begin EmitAsmX64(['mov rax, rdx']); end;
        3: begin EmitAsmX64(['mov rax, rcx']); end;
        4: begin EmitAsmX64(['mov rax, r8']); end;
        5: begin EmitAsmX64(['mov rax, r9']); end;
      end;
      EmitAsmX64([
        'movq xmm0, rax',
        'cvtsd2ss xmm0, xmm0']);
      EmitAsmX64(['movss [rbp+%], xmm0', Syms[idx].Offset]);
      Continue;
    end;
    { an 8-byte integer param stays in its argument register too
      (X64ArgIntactSym/Reg, for the residency init) }
    if ((sz = 8) or X64ArgIntactInt32(idx)) and (i < 6) and (not Syms[idx].IsRef) and (not Syms[idx].IsArray) and
       (not TypeIsFloat(Syms[idx].TypeKind)) and (X64ArgIntactCount < 6) then
    begin
      X64ArgIntactSym[X64ArgIntactCount] := idx;
      case i of
        0: X64ArgIntactReg[X64ArgIntactCount] := 7;   { rdi }
        1: X64ArgIntactReg[X64ArgIntactCount] := 6;   { rsi }
        2: X64ArgIntactReg[X64ArgIntactCount] := 2;   { rdx }
        3: X64ArgIntactReg[X64ArgIntactCount] := 1;   { rcx }
        4: X64ArgIntactReg[X64ArgIntactCount] := 8;   { r8 }
      else X64ArgIntactReg[X64ArgIntactCount] := 9;   { r9 }
      end;
      Inc(X64ArgIntactCount);
    end;
    if i < 4 then
    begin
      if sz = 1 then
      begin
        if (i = 0) or (i = 1) then EmitB($40); { REX prefix for dil, sil }
        EmitB($88);
      end
      else if sz = 2 then
      begin
        EmitB($66); EmitB($89);
      end
      else if sz = 4 then
      begin
        EmitB($89);
      end
      else
      begin
        EmitB($48); EmitB($89);
      end;

      case i of
        0: EmitB($BD);   { rdi }
        1: EmitB($B5);   { rsi }
        2: EmitB($95);   { rdx }
        3: EmitB($8D);   { rcx }
      end;
      X64FinishRbpDisp(Syms[idx].Offset);
    end
    else if i = 4 then
    begin
      if sz = 1 then
      begin
        EmitB($44); EmitB($88); EmitB($85);
      end
      else if sz = 2 then
      begin
        EmitB($66); EmitB($44); EmitB($89); EmitB($85);
      end
      else if sz = 4 then
      begin
        EmitB($44); EmitB($89); EmitB($85);
      end
      else
      begin
        EmitB($4C); EmitB($89); EmitB($85);
      end;
      X64FinishRbpDisp(Syms[idx].Offset);
    end
    else if i = 5 then
    begin
      if sz = 1 then
      begin
        EmitB($44); EmitB($88); EmitB($8D);
      end
      else if sz = 2 then
      begin
        EmitB($66); EmitB($44); EmitB($89); EmitB($8D);
      end
      else if sz = 4 then
      begin
        EmitB($44); EmitB($89); EmitB($8D);
      end
      else
      begin
        EmitB($4C); EmitB($89); EmitB($8D);
      end;
      X64FinishRbpDisp(Syms[idx].Offset);
    end;
  end;
  X64ArgIntactAt := CodeLen;   { nothing below has touched rdi..r9 yet }
  end;
end;

procedure EmitBareHeapArenaInit;
{ Publish BSS_HEAP_PTR/BSS_HEAP_END for a BARE-METAL arena -- the same two
  stores the hosted path performs after EmitMmapArena, minus the syscall.

  ONE routine for both ISAs on purpose. This was two Errors in two branches
  saying the same thing in two spellings ("which bare metal has not" on xtensa,
  "which this profile has not" on riscv32), which is precisely the shape
  devdocs/dev/normalise-dont-special-case.md is about: a second path that stays
  broken because nobody greps for the sibling. The branch below is register
  names and store mnemonics; the DECISION lives here once.

  NO NEW RELOCATION KIND, and that is the whole reason this is cheap. The stub
  is emitted during codegen, long before the ELF writer knows bssBase -- but
  EmitGlobRef(off) already records a fixup the writer patches with
  bssBase + off. So:
      EmitGlobRef(BSS_HEAP_ARENA)              -> &arena
      EmitGlobRef(BSS_HEAP_ARENA + arenaSize)  -> &arena + arenaSize
  The end pointer needs no add instruction at all, which also sidesteps both
  ISAs' 12-bit immediate limit (the arena is far larger than either can encode).
  Safe against the .data encoding: DATA_SYM_BIAS is $20000000 and the whole SRAM
  region is measured in hundreds of KB, so these offsets cannot be mistaken for
  data-resident ones by SymOffIsData.

  Bare metal only. Registers are scratch at this point: the Call0 ABI is
  mandatory for bare xtensa (compiler.pas refuses windowed), so there is no
  register window to preserve, and on riscv32 nothing has run yet. }
var arenaEnd: Integer;
begin
  arenaEnd := BSS_HEAP_ARENA + SocNilPyArenaSize(TargetSoc);
  if TargetArch = TARGET_XTENSA then
  begin
    EmitLoadGlobAddrXtensa(reg_xtensa_a8, BSS_HEAP_ARENA);   { a8 = &arena }
    EmitLoadGlobAddrXtensa(reg_xtensa_a9, BSS_HEAP_PTR);
    xtensa_s32i(reg_xtensa_a8, reg_xtensa_a9, 0);
    EmitLoadGlobAddrXtensa(reg_xtensa_a8, arenaEnd);         { a8 = &arena+size }
    EmitLoadGlobAddrXtensa(reg_xtensa_a9, BSS_HEAP_END);
    xtensa_s32i(reg_xtensa_a8, reg_xtensa_a9, 0);
  end
  else if TargetArch = TARGET_RISCV32 then
  begin
    EmitLoadGlobAddrRISCV32(reg_t0, BSS_HEAP_ARENA);         { t0 = &arena }
    EmitLoadGlobAddrRISCV32(reg_t1, BSS_HEAP_PTR);
    rv32_sw(reg_t0, reg_t1, 0);
    EmitLoadGlobAddrRISCV32(reg_t0, arenaEnd);               { t0 = &arena+size }
    EmitLoadGlobAddrRISCV32(reg_t1, BSS_HEAP_END);
    rv32_sw(reg_t0, reg_t1, 0);
  end;
end;

procedure EmitProgramEntryForTarget(withHeapArena: Boolean; var jmpPatch: Integer);
{ THE one place that emits a program's entry stub. Every frontend driver calls
  this; none of them may spell out the per-arch choice itself.

  It does three things, in this order:
    1. save the kernel-provided initial stack pointer to BSS_INITIAL_RSP, which
       is what ParamCount/ParamStr read argv from;
    2. when `withHeapArena`, mmap the heap arena and publish it as
       BSS_HEAP_PTR / BSS_HEAP_END (the NilPy driver's allocator model — the
       Pascal driver grows the break lazily instead and passes False);
    3. emit a patchable jump to the main body, leaving the operand's offset in
       `jmpPatch` for the caller to fix up.

  Same reason EmitIoLockStubsForTarget exists, and the third time this exact
  shape has bitten. The per-arch entry stub lived inline in the PASCAL driver
  (ParseProgram) with six real arms; the other eight drivers each open-coded the
  x86-64 one and nothing else. A NilPy program therefore built for arm32 as an
  ELF with `Machine: ARM` whose first instruction was `mov %rsp, 0x82b5060` —
  x86-64 bytes, SIGILL on the first instruction, and no diagnostic anywhere.
  bug-a-nilpy-on-cross-targets-four-remaining-walls }
var
  xtEntryPc, xtEntryTgt: Integer;   { xtensa reach-independent entry jump }
begin
  if TargetArch = TARGET_I386 then
  begin
    { mov [BSS_INITIAL_RSP], esp -- see EmitMovGlobEsp32 for why this one
      instruction cannot go through the generic store conversion. }
    EmitMovGlobEsp32(BSS_INITIAL_RSP);
    if TargetKernel = KERNEL_MINIX then
    begin
      { Tell the translator where the initial stack is (envp for
        /proc/self/environ). Clobbers eax and ebx only, which nothing reads. }
      EmitB($89); EmitB($E3);                    { mov ebx, esp }
      EmitB($B8); EmitI32(MX_PXX_INITSP);        { mov eax, MX_PXX_INITSP }
      EmitInt80;                                 { call the thunk }
    end;
    if withHeapArena then
    begin
      EmitMmapArena(HEAP_ARENA_SIZE);          { -> eax = base }
      EmitMovGlobAcc($A3, BSS_HEAP_PTR);   { mov [BSS_HEAP_PTR], eax }
      EmitB($05); EmitI32(HEAP_ARENA_SIZE);    { add eax, ARENA }
      EmitMovGlobAcc($A3, BSS_HEAP_END);   { mov [BSS_HEAP_END], eax }
    end;
    EmitB($E9); jmpPatch := CodeLen; EmitI32(0);
    Exit;
  end;
  if TargetArch = TARGET_ARM32 then
  begin
    EmitI32($E59F1000);  { ldr r1, [pc] }
    EmitI32($EA000000);  { b .+8 }
    EmitGlobRef(BSS_INITIAL_RSP);
    EmitI32($E581D000);  { str sp, [r1] }
    if withHeapArena then
    begin
      EmitMmapArena(HEAP_ARENA_SIZE);          { -> r0 = base }
      EmitI32($E59F1000); EmitI32($EA000000);  { ldr r1,[pc]; b .+8 }
      EmitGlobRef(BSS_HEAP_PTR);
      EmitI32($E5810000);                      { str r0, [r1] }
      EmitLoadImmArm32(2, HEAP_ARENA_SIZE);
      EmitI32($E0802002);                      { add r2, r0, r2 }
      EmitI32($E59F1000); EmitI32($EA000000);  { ldr r1,[pc]; b .+8 }
      EmitGlobRef(BSS_HEAP_END);
      EmitI32($E5812000);                      { str r2, [r1] }
    end;
    jmpPatch := CodeLen;
    EmitI32($EA000000);
    Exit;
  end;
  if TargetArch = TARGET_AARCH64 then
  begin
    EmitI32($18000041);  { ldr w1, [pc+8] }
    EmitI32($14000002);  { b [pc+8] }
    EmitGlobRef(BSS_INITIAL_RSP);
    EmitI32($910003E0);  { mov x0, sp }
    EmitI32($F9000020);  { str x0, [x1] }
    if withHeapArena then
    begin
      EmitMmapArena(HEAP_ARENA_SIZE);          { -> x0 = base }
      EmitI32($18000041); EmitI32($14000002);  { ldr w1,[pc+8]; b [pc+8] }
      EmitGlobRef(BSS_HEAP_PTR);
      EmitI32($F9000020);                      { str x0, [x1] }
      EmitLoadImmA64(2, HEAP_ARENA_SIZE);
      EmitI32($8B020002);                      { add x2, x0, x2 }
      EmitI32($18000041); EmitI32($14000002);  { ldr w1,[pc+8]; b [pc+8] }
      EmitGlobRef(BSS_HEAP_END);
      EmitI32($F9000022);                      { str x2, [x1] }
    end;
    jmpPatch := CodeLen;
    EmitI32($14000000);
    Exit;
  end;
  if TargetArch = TARGET_XTENSA then
  begin
    { Bare metal reserves the arena in BSS (EmitBareHeapArenaInit) and needs no
      mmap at all. What is still refused is the HOSTED arm: EmitMmapArena has no
      xtensa encoding, so there is nothing to call. Scoped with `not EspBareBoot`
      rather than left unconditional because the old message fired on BOTH and
      told a hosted build it was bare metal. }
    { PLATFORM_ESP excluded too: under IDF the heap IS IDF's heap (calloc/free),
      so there is no arena to reserve AND no mmap to want. It used to reserve
      one purely to keep this message quiet, which cost 64 KiB of SRAM that
      nothing read. Hosted riscv32 needs none either; see its arm below. }
    { HOSTED xtensa needs no arena either, and this refused it until
      2026-09-28. Nothing on xtensa reads BSS_HEAP_PTR/BSS_HEAP_END (the only
      reader is the x86-64 inline allocator in symtab.inc): xtensa allocates
      through builtinheap's HeapMmap, whose xtensa arm (mmap2 = 80, flags $802)
      was measured under qemu-xtensa. Measured, not reasoned: an arena whose
      mmap FAILED (base = -ENOMEM, seen in qemu -strace) ran every Nil Python
      row correctly, which it could not have if anything touched the arena.
      So the refusal kept hosted Nil Python off xtensa for nothing, and a
      mapping here would be 256 MiB that nothing reads. }
    { Bare-metal (Call0 only): no kernel set up a stack, so establish sp at the
      top of SRAM before entering main. EmitLoadConstXtensa drops a literal
      island for the 32-bit address. Must run before any call. }
    if EspBareBoot then
    begin
      { The ESP32-S3 is dual-core, and under `qemu -kernel` (no ROM/bootloader
        to park the APP core) BOTH cores execute this entry. Two cores racing
        through one stack/BSS double-faulted into the empty ROM vector region
        — total UART silence (bug-esp32s3-bare-boot-no-uart-output). Core 0's
        PRID is $CDCD (Espressif convention); spin every other core here. }
      xtensa_rsr_prid(reg_xtensa_a8);
      EmitLoadConstXtensa(reg_xtensa_a9, $CDCD);
      xtensa_beq(reg_xtensa_a8, reg_xtensa_a9, 6);  { core 0: skip the park }
      xtensa_j(0);                                  { any other core: spin }
      { INITIALISE PS, WHICH NO BARE IMAGE HAS EVER DONE. At reset PS.EXCM is
        SET, and EXCM=1 means every exception is a DOUBLE exception: it routes
        to VECBASE+0x3C0 instead of the User vector at 0x340, saves the PC in
        DEPC instead of EPC1, and must be returned from with RFDE rather than
        RFE. The `interrupt;` epilogue emits RFE and its handlers read EPC1, so
        against an uninitialised PS the whole path is returning from the wrong
        KIND of exception using the wrong register. Measured on esp32s3: EPC1
        read back as 0 and the RFE jumped to address 0.

        $2F = INTLEVEL 15, EXCM 0, UM 1. INTLEVEL stays at its reset value 15
        because bare sets up no interrupt controller and nothing should be able
        to fire; the ONLY bit this changes is EXCM. UM=1 selects the User
        exception vector, which is where ESP-IDF's own linker script puts a
        dispatcher, so a raw table built from the documented offsets lands
        where those offsets say it does.

        NOT A BEHAVIOUR CHANGE FOR A PROGRAM THAT INSTALLS NO VECTOR: VECBASE
        still points at whatever reset left, so an exception was fatal before
        and is fatal now -- it just reaches a different fatal address. What it
        changes is that a program which DOES install a table gets the exception
        kind its handler was written for. }
      EmitLoadConstXtensa(reg_xtensa_a8, $2F);
      xtensa_wsr(SR_PS, reg_xtensa_a8);
      xtensa_rsync;
      { TASK top, not ESP_BARE_STACK_TOP: the top 1 KiB is the raw-ISR stack
        (defs.inc). Same carve as the riscv32 arm and forced for the same
        reason -- this constant is emitted before the body is parsed, so
        "does this program contain an `interrupt;` body" is still undecided
        here and the region cannot be made conditional without patching the
        entry stub after the fact. }
      EmitLoadConstXtensa(reg_xtensa_sp, ESP_BARE_TASK_STACK_TOP);
      { AFTER sp is established: these are ordinary loads and stores, but they
        belong with the rest of the bare-metal setup and before anything can
        allocate. }
      if withHeapArena then EmitBareHeapArenaInit;
    end;
    { Hosted (qemu-xtensa user mode): save the kernel-provided initial sp, which
      points at argc, so ParamCount/ParamStr/ArgStr can find argv -- the same
      thing every other hosted target's stub does, and xtensa was the one that
      never did, which is why builtin -55 had no arm it could honestly have.

      POSITION IS THE WHOLE CORRECTNESS ARGUMENT and it is why this sits here
      rather than beside the CPENABLE/ATOMCTL block below:
        * AFTER the bare-metal branch, which OVERWRITES sp with the SRAM top --
          reading it before that would be reading the kernel's sp on a path that
          has no kernel, and reading it after would save the synthetic one.
        * BEFORE the windowed `entry` below, which rotates the register window
          and moves sp. Saved after it, this stores a frame pointer and every
          ParamStr indexes off the wrong base.
      Skipped entirely on bare metal: there is no argc there, and a zeroed
      BSS_INITIAL_RSP is what the -55 arm's own PLATFORM_ESP branch keys on.

      a8 is scratch and safe pre-`entry` (no caller window to preserve at
      process entry). }
    if not EspBareBoot then
    begin
      EmitLoadGlobAddrXtensa(reg_xtensa_a8, BSS_INITIAL_RSP);
      xtensa_s32i(reg_xtensa_sp, reg_xtensa_a8, 0);
    end;
    if XtensaABI = XTENSA_ABI_WINDOWED then
    begin
      { app_main: program-level vars are globals (BSS), so no stack locals --
        but the body still uses the constant-sp expression stack, so reserve
        the spill region up front (no patchable addi on this path). }
      xtensa_entry(reg_xtensa_sp, 32 + XT_EXPR_REGION + XT_OUTARG_REGION);
      { SEED THIS FRAME'S OWN SAVE AREA, because there is no caller to have
        written it. [sp-16] holds the CALLER's a0-a3 and every frame in the
        program gets one for free -- except this one: the process entry runs in
        the ROOT window and reaches its frame through a bare `entry`, never
        through a CALL8, so nothing ever fills the block below it and the word
        at [sp-12] that should be the caller's stack pointer is whatever the
        kernel left there.

        Harmless until something WALKS the chain. The windowed unwind does:
        ExcSetJmp reads [sp-12] to find the frame's caller and then reads that
        caller's frame, so a `try` in the MAIN PROGRAM BODY dereferenced
        garbage and SIGSEGV'd while the identical `try` one procedure down
        worked. Reproduced outside the compiler in 30 instructions and fixed by
        exactly these four stores before any of this was written --
        devdocs/dev/xtensa-windowed-longjmp-probe.py, lj8root_yes (139) against
        lj8seed_yes (50).

        The pre-`entry` sp is the honest value for [sp-12]: it IS where this
        frame's caller's stack pointer would be if it had one, and it makes
        [that - 32] land inside this frame, which is mapped and owned. }
      xtensa_movi(reg_xtensa_a9, 32 + XT_EXPR_REGION + XT_OUTARG_REGION);
      xtensa_add(reg_xtensa_a9, reg_xtensa_sp, reg_xtensa_a9);
      xtensa_addi(reg_xtensa_a8, reg_xtensa_sp, -16);
      xtensa_s32i(reg_xtensa_a0, reg_xtensa_a8, 0);
      xtensa_s32i(reg_xtensa_a9, reg_xtensa_a8, 4);
      xtensa_s32i(reg_xtensa_a2, reg_xtensa_a8, 8);
      xtensa_s32i(reg_xtensa_a3, reg_xtensa_a8, 12);
      xtensa_addi(reg_xtensa_a7, reg_xtensa_sp, -XT_FP_BIAS);
      XtFpBias := XT_FP_BIAS;
      XtOutargRegion := XT_OUTARG_REGION;
      XtSpillDepth := XtOutargRegion;
      XtSpillMax := XtSpillDepth;
      XtExcSlotOwner := -2;
    end;
    { Same shape as CPENABLE below, for the same reason: bare metal leaves
      ATOMCTL at its reset value 0, and 0 means "raise an exception" for EVERY
      memory class, so the first S32C1I traps into the ROM vector loop before
      the program prints anything. 0x2A = "internal operation" for all three
      classes (write-back / write-through / bypass), which is the one value
      that works whichever class the part files internal SRAM under — measured:
      under qemu -M esp32s3 only the write-back field is consulted, so 0x28
      (the value that leaves it 0) still faults while 0x01 already suffices.
      ESP-IDF never writes ATOMCTL, so this is a bare-boot need only; an IDF
      image is entered by IDF's own startup and we emit no entry there.
      bug-s-xtensa-atomics-s32c1i-faults-on-esp32s3 }
    if EspBareBoot and SocHasAtomicISA(TargetSoc) then
    begin
      EmitLoadConstXtensa(reg_xtensa_a8, $2A);
      xtensa_wsr_atomctl(reg_xtensa_a8);
      xtensa_rsync;
    end;
    { Enable the FP coprocessor before any add.s/mul.s (bare metal leaves CPENABLE
      clear -> FP would trap). Enable all CPs (harmless: no context switching). }
    if XtensaHasFpu then
    begin
      EmitLoadConstXtensa(reg_xtensa_a8, $FF);
      xtensa_wsr_cpenable(reg_xtensa_a8);
      xtensa_rsync;
    end;
    { Xtensa entry stub: jump to main body.

      The main body sits past EVERY unit body -- skipping them is what this
      jump is for -- so its distance grows with the whole program's unit code,
      while xtensa's `j` reaches only +-128 KiB. That is narrower than a
      realistic image: an ESP-IDF esp32s3 build put the main body 262591 bytes
      out, 2x the reach. Every other backend has room (aarch64 b +-128 MiB,
      arm32 +-32 MiB, riscv32 JAL +-1 MiB, x86-64 rel32), so xtensa is the only
      target whose ENTRY branch is the binding constraint.

      BARE TAKES THE LONG FORM TOO. It kept the 3-byte `j` on the argument
      that bare images are tens of KB and cannot approach 128 KiB -- true of
      the IMAGE, false of this jump, which is patched BEFORE DCE drops the
      unused unit bodies it skips. A bare esp32s3 program with an unused
      Double and an AnsiString concat measured 131401 bytes here and was
      refused ("j displacement ... outside the encodable range") while its
      final image is a few KB. The long form costs ~15 bytes.

      Otherwise emit a reach-independent jump. It needs the runtime PC, and
      xtensa has no instruction that yields it -- but CALL0 leaves the address
      of the instruction AFTER itself in a0, which is one. So: save a0 (the
      windowed return address app_main still needs to `retw` through), take the
      PC, add a code-internal delta, and `jx`.

      The delta is `mainOffset - anchorOffset`: both are .text offsets, so it is
      a pure compile-time constant and needs NO relocation in either the linked
      or the --emit-obj path. That is the whole reason this shape was chosen
      over an absolute address in the literal, which would have needed a new
      "address of a code offset" fixup threaded through the ELF writer's four
      ProcAddrFix sites. bug-a-xtensa-entry-jump-cannot-reach-a-main-body-past-128kb }
    { ESP-IDF: publish the BSS arena reserved in frontend_prologue.inc. It
      writes only a8/a9, which this stub already overwrites below. Not on
      bare, which never took this path before the long form reached it. }
    if (not EspBareBoot) and withHeapArena and (BSS_HEAP_ARENA > 0) then
      EmitBareHeapArenaInit;
    xtensa_mov(reg_xtensa_a9, reg_xtensa_a0);   { save the return address }
    { call0 to the next 4-aligned offset. CALL0 targets must be 4-aligned (the
      encoder now asserts it), so pad the gap with bytes that are never
      executed -- the call0 jumps over them. }
    xtEntryPc := CodeLen + 3;                   { what a0 will hold }
    xtEntryTgt := ((xtEntryPc + 3) div 4) * 4;
    xtensa_call0(xtEntryTgt - CodeLen);
    while CodeLen < xtEntryTgt do EmitB(0);
    XtEntryPcAnchor := xtEntryPc;
    xtensa_mov(reg_xtensa_a8, reg_xtensa_a0);   { a8 := anchor PC }
    xtensa_mov(reg_xtensa_a0, reg_xtensa_a9);   { restore the return address }
    XtensaEmitLitHeader;
    jmpPatch := CodeLen;
    EmitI32(0);                                 { delta, patched below }
    xtensa_l32r(reg_xtensa_a10, $FFFF);
    xtensa_add(reg_xtensa_a8, reg_xtensa_a8, reg_xtensa_a10);
    { Leave no live value in an ARGUMENT register. Under the windowed ABI the
      outgoing-argument registers depend on the call flavour -- call4 passes in
      a6..a9, call8 in a10..a15 -- so a9 and a10 are both argument slots, and
      whatever this stub leaves there is what the main body's first call hands
      its callee for any argument the caller does not itself set. }
    xtensa_movi(reg_xtensa_a9, 0);
    xtensa_movi(reg_xtensa_a10, 0);
    xtensa_jx(reg_xtensa_a8);
    Exit;
  end;
  if TargetArch = TARGET_RISCV32 then
  begin
    { PLATFORM_ESP needs no arena: under IDF the heap IS IDF's heap
      (calloc/free). It used to reserve one purely to keep a refusal quiet,
      which cost 64 KiB of SRAM that nothing read.

      HOSTED riscv32 needs none either. It refused every Nil Python program
      ("not supported on hosted riscv32 Linux yet") until 2026-09-28, for the
      reason the xtensa arm above gives: nothing on riscv32 reads
      BSS_HEAP_PTR/BSS_HEAP_END (the only reader is the x86-64 inline allocator
      in symtab.inc). riscv32 allocates through builtinheap's HeapMmap, whose
      riscv32 arm is the generic mmap (222). Bare metal still publishes its BSS
      arena below. }
    { ESP-IDF: publish the BSS arena reserved in frontend_prologue.inc. t0/t1
      are caller-saved and nothing has run yet, same as the bare arm below. }
    if withHeapArena and (not EspBareBoot) and (BSS_HEAP_ARENA > 0) then
      EmitBareHeapArenaInit;
    { Bare-metal: no kernel set up a stack, so establish sp at the top of SRAM
      (grows down toward the image) before entering main. lui+addi covers any
      low bits in the stack-top constant.

      TASK top, not ESP_BARE_STACK_TOP: the top 1 KiB is the raw-ISR stack
      (defs.inc, ESP_BARE_ISR_STACK_SIZE), so an `interrupt;` handler does not
      run on the interrupted code's stack. The carve is unconditional because
      this stub is emitted before the body is parsed and therefore before
      anyone knows whether the program has a handler at all -- the reasoning
      and the alternative are at the constant.

      NOTE THE LOW BITS NOW MATTER AND DID NOT BEFORE. ESP_BARE_STACK_TOP is
      $403C0000, whose low 12 bits are zero, so the `and $FFF` term was 0 and
      the `+ $800` rounding in the lui was inert. The task top is $403BFC00,
      whose low 12 bits are $C00 -- which addi sign-extends to -1024, and the
      rounding is exactly what makes that come out right ($403C0000 - 1024).
      The formula was always correct; it was never previously exercised. }
    if EspBareBoot then
    begin
      EmitI32((((ESP_BARE_TASK_STACK_TOP + $800) shr 12) shl 12) or (2 shl 7) or $37); { lui sp,hi }
      EmitI32(((ESP_BARE_TASK_STACK_TOP and $FFF) shl 20) or (2 shl 15) or (2 shl 7) or $13); { addi sp,sp,lo }
      if withHeapArena then EmitBareHeapArenaInit;
    end;
    { Hosted: save the kernel-provided initial sp (points at argc) for
      ParamCount/ParamStr, like the other hosted targets. }
    if not EspBareBoot then
    begin
      RvAlignLiteral;
      rv32_auipc(reg_t1, 0);
      rv32_jal(reg_zero, 8);
      EmitGlobRef(BSS_INITIAL_RSP);
      rv32_lw(reg_t1, reg_t1, 8);       { t1 = &BSS_INITIAL_RSP }
      rv32_sw(reg_sp, reg_t1, 0);
    end;
    { RISC-V entry stub: jump to main body. TWO words, not one: this is the
      longest forward reference in the whole image -- from offset ~0 to the main
      body past every proc body -- so it is the first jump to exceed JAL's 1 MB
      and the last one that can afford a reach test, because its target does not
      exist yet. `pascal26 --target=riscv32 compiler/compiler.pas` asked it for
      20089124. The slot is patched to `jal` + `nop` when the distance fits, so
      every program that does not need the width still executes one instruction.
      bug-a-riscv32-cannot-reach-a-far-call-so-the-compiler-will-not-link }
    jmpPatch := CodeLen;
    EmitI32($0000006F);
    EmitI32($00000013);                         { addi x0, x0, 0 }
    Exit;
  end;
  { x86-64: save rsp then jmp to main body.
    mov [bss_initial_rsp], rsp: 48 89 24 25 <GlobRef(0)> }
  EmitAsmX64(['mov [@glob], rsp', BSS_INITIAL_RSP]);
  if withHeapArena then
  begin
    EmitMmapArena(HEAP_ARENA_SIZE);                            { -> rax = base }
    EmitAsmX64(['mov [@glob], rax', BSS_HEAP_PTR]);
    EmitB($48); EmitB($89); EmitB($C2);                        { mov rdx, rax }
    EmitB($48); EmitB($81); EmitB($C2); EmitI32(HEAP_ARENA_SIZE);
    EmitAsmX64(['mov [@glob], rdx', BSS_HEAP_END]);
  end;
  EmitB($E9); jmpPatch := CodeLen; EmitI32(0);
end;

procedure PatchCodeRefSlot(pos, target, linkReg, anchor: Integer);
{ Re-aim ONE recorded code->code reference at `target`, in the slot's own
  encoding. Extracted from PatchProgramEntryJump because DCE needs the identical
  arm set and had its own copy of only the x86-64 one -- `Patch32(pos, target -
  (pos + 4))`, a raw rel32.

  THAT COPY IS WHAT THE `target is not x86-64` GATE WAS ABOUT, and the gate's
  one-line reason was exactly right. Measured 2026-09-18 on riscv32 with the
  gate lifted and nothing else changed: the entry jump's slot came out as
  `000080dc` where the working binary has `5394006f` -- opcode 0x6f, a JAL. DCE
  had written the new displacement 32988 as a plain little-endian word over a
  bit-scattered JAL encoding, so the program executed two blocks (auipc / j over
  the literal / lw / sw of the initial sp) and then ran into `c.lbu a5,1(s1)`
  followed by an illegal instruction. SIGSEGV at si_addr=0x1, before any
  syscall. The same class as the ARM SIGILL in PatchProgramEntryJump's own
  header note, four years of encoding apart and the same cause: a raw byte
  offset written over a branch WORD.

  So the arms below are not new work -- every one of them already existed a few
  lines down. What was missing was DCE reaching them.

  XTENSA TAKES ITS ANCHOR FROM THE SLOT, NOT FROM THE GLOBAL, and that is what
  retired the hazard block this header carried on 2026-09-18. It used to read
  XtEntryPcAnchor directly, which is captured once before the pass runs while
  DCE moves code -- a delta measured from a stale anchor. Recording the anchor
  per slot fixes it by construction: DceRun compacts CodeRefAnchor with
  DceNewOff alongside the position it belongs to, so there is no global left to
  go stale. Measured: an xtensa --platform=posix image built with --dce runs
  under qemu-xtensa, which is the evidence that block asked for. }
begin
  { ARM32/AARCH64: THE LINK BIT IS THE WHOLE DIFFERENCE BETWEEN B AND BL, and
    getting it from linkReg is not a convenience -- these two arms were written
    for the entry JUMP and patched B unconditionally. The moment stub CALLS
    started coming through here (2026-09-18) that silently rewrote every one of
    them as a branch, so the callee returned to whatever lr last held: measured,
    arm32 `hello` installed SIGINT successfully and then took SIGSEGV at
    si_addr=NULL, eleven basic blocks in and nowhere near the patch site.

    `linkReg = 0` means "this slot does not link", which is what reg_zero means
    on riscv32 and what B-not-BL means here -- the same column, the same
    question, and the entry jump is the only caller that answers no. }
  if TargetArch = TARGET_ARM32 then
  begin
    if linkReg <> 0 then
      Patch32(pos, $EB000000 or ((((target - pos) div 4) - 2) and $00ffffff))
    else
      Patch32(pos, $EA000000 or ((((target - pos) div 4) - 2) and $00ffffff));
  end
  else if TargetArch = TARGET_AARCH64 then
  begin
    { No -2 on either form: arm32's PC reads 8 ahead of the instruction and
      aarch64's does not. }
    if linkReg <> 0 then
      Patch32(pos, $94000000 or (((target - pos) div 4) and $03ffffff))
    else
      Patch32(pos, $14000000 or (((target - pos) div 4) and $03ffffff));
  end
  else if TargetArch = TARGET_XTENSA then
  begin
    if anchor >= 0 then
      { A long slot: the whole displacement lives in a literal, measured from
        the anchor PC that CALL0 left in a0. Re-aiming is the literal alone --
        the instructions around it do not encode the target at all, which is
        why the call0/call8 distinction does not reach this far. }
      Patch32(pos, target - anchor)
    else if anchor = CODEREF_ANCHOR_J then
      Patch24(pos, EncodeXtensaJ(target - pos))
    else if anchor = CODEREF_ANCHOR_CALL0 then
      Patch24(pos, EncodeXtensaCall0(pos, target))
    else if anchor = CODEREF_ANCHOR_CALL8 then
      Patch24(pos, EncodeXtensaCall8(pos, target))
    else
      { NOT a default, and not reachable by any slot this tree emits. A slot
        recorded without a form would otherwise be re-encoded as a `j`, and for
        a CALL site that means the callee returns to whatever a0 last held --
        wrong, silent, and nowhere near here. Whoever adds an xtensa code->code
        slot gets this message instead of that. }
      Error('compiler error: an xtensa code-ref slot at code offset '
            + AIntToStr(pos) + ' was recorded with no form (CodeRefAnchor = -1). '
            + 'Record it with its anchor PC for the long form, or '
            + 'CODEREF_ANCHOR_J for a short j.');
  end
  else if TargetArch = TARGET_RISCV32 then
  begin
    if anchor = CODEREF_ANCHOR_RV32_JAL then
      Patch32(pos, EncodeRISCVJAL(linkReg, target - pos))   { one word: EmitRv32LeaveStub }
    else
      PatchRv32LinkSlot(pos, target, linkReg);
  end
  else if anchor >= 0 then
    { x86-64/i386 ANCHORED slot: not a rel32 in a call/jmp but the imm32 of an
      `add reg, delta` following the call/pop trick, so the displacement is
      measured from the address the CALL PUSHED and not from the end of the
      slot. EmitCodeAbsToRdx and EmitCodeAbsToEax386 are the only emitters, and
      the shape is xtensa's long form one architecture over -- the anchor moves
      when the pass compacts, exactly like the site, and DceRun already remaps
      both with DceNewOff. Recorded 2026-09-22; before that these deltas were
      not recorded at all and went stale in place.

      The test is `anchor >= 0` and not a target check because that is what the
      column MEANS: every other x86 slot records -1 and falls through to the
      rel32 below. The three negative sentinels are xtensa forms and cannot
      reach here -- that arm returns above. }
    Patch32(pos, target - anchor)
  else
    Patch32(pos, target - (pos + 4));
end;

procedure PatchProgramEntryJump(jmpPatch: Integer);
{ The other half of EmitProgramEntryForTarget: fix its patchable jump up to the
  main body, which starts at the current CodeLen. Same per-arch encoding, and it
  lived in the same one driver — a caller that emitted the shared stub but kept
  its own x86-64 `Patch32(jmpPatch, CodeLen - (jmpPatch + 4))` wrote a raw byte
  offset over an ARM branch word and produced a fresh SIGILL four instructions
  later. The two halves belong together.
  bug-a-nilpy-on-cross-targets-four-remaining-walls }
var xtAnchor: Integer;
begin
  { The one code->code reference that is not a call: recorded so DCE can move
    the main body up over the dead unit bodies this jump exists to skip.
    Recorded for every target -- only x86-64 consumes it today, and a table that
    is only filled in on the target that reads it is the one that breaks when a
    second target starts reading it. feature-emission-size-dce }
  { The arms live in PatchCodeRefSlot above, because DCE re-aims this very slot
    and needs the same encodings. Xtensa's long form is a 4-byte LITERAL holding
    a delta from the PC anchor rather than a `j` to re-encode; that is in there
    too. }
  { The anchor travels WITH the slot from here on, so nothing downstream reads
    XtEntryPcAnchor and nothing can read it stale. On xtensa it is either the
    CALL0 anchor PC (the long form, bare included since 2026-09-25) or
    CODEREF_ANCHOR_J (a short `j`, which the entry no longer emits); every
    other target ignores it. }
  if TargetArch = TARGET_XTENSA then
  begin
    if XtEntryPcAnchor >= 0 then xtAnchor := XtEntryPcAnchor
    else xtAnchor := CODEREF_ANCHOR_J;
  end
  else
    xtAnchor := -1;
  RecordCodeRefFull(jmpPatch, CodeLen, 0, xtAnchor);
  PatchCodeRefSlot(jmpPatch, CodeLen, 0, xtAnchor);   { a jump: no link register }
end;

function BareInterruptProcIdx: Integer;
{ The one `interrupt;` routine a bare image installs into its vector, or -1.

  ONE LEVEL-1 VECTOR MEANS ONE LEVEL-1 HANDLER, and that is a property of the
  hardware rather than a limit this compiler chose: xtensa has a single
  UserExceptionVector slot and riscv32 a single mtvec. So the binding needs no
  syntax -- a program that declares an `interrupt;` routine has said which one
  it means, because there can only be one.

  TWO IS A DIAGNOSTIC, NOT A FIRST-WINS PICK. Silently installing whichever
  came first would give the other routine a body that is emitted, reachable by
  address, and never entered -- exactly the "complete and unreachable" shape
  that let three defects sit in the xtensa interrupt path until the first time
  it executed. If a future revision wants several handlers dispatched by
  EXCCAUSE, or a level above 1, it plugs in HERE, and the error text is what
  tells its author where. }
var i: Integer;
begin
  Result := -1;
  for i := 0 to ProcCount-1 do
    if (i < Length(ProcIsInterrupt)) and ProcIsInterrupt[i]
       and (Procs[i].BodyAddr >= 0) then
    begin
      if Result >= 0 then
        ErrorNoPos('two routines are declared `interrupt;` (' + Procs[Result].Name
          + ' and ' + Procs[i].Name + ') and the hardware has ONE level-1 '
          + 'vector, so the compiler cannot tell which one to install. Keep a '
          + 'single `interrupt;` routine and dispatch from inside it.');
      Result := i;
    end;
end;

procedure EmitBareVectorInstallRISCV32;
{ riscv32's half of the same job, and it is a DIFFERENT job despite the shared
  call site -- mtvec holds a HANDLER ADDRESS where VECBASE holds a TABLE BASE.
  So there is no table, no 1 KiB alignment, no `j` displacement and nothing to
  emit after DCE: the whole feature is "put the handler's address in mtvec".

  AND THE DATA-WORD INDIRECTION THE XTENSA SIDE NEEDS IS NOT NEEDED HERE, which
  is worth stating because the two routines sit next to each other and the
  xtensa one's comment argues hard for that mechanism. The difference is not
  the ISA, it is WHAT IS BEING POINTED AT: a proc address already has a
  recorded, DCE-compacted reference shape (ProcAddrFix), because `@proc` has
  always had to survive this pass. A table emitted after DCE has no such
  record, which is the only reason it needed one invented.

  So this calls the SAME ROUTINE `@MyIsr` does -- EmitProcAddrLiteralRISCV32,
  which IR_PROCADDR was refactored onto in the same commit. It was first
  written here as its own copy of those seven lines, which is precisely the
  "two spellings of one concept" this tree keeps getting bitten by: both
  correct on the day, drifting the moment someone fixes the one their bug
  reproduced through. There is one spelling now and no way to fix half of it.

  MODE BITS: mtvec[1:0] SELECT THE MODE, so the handler body must be 4-aligned
  or the hardware reads a Vectored (1) or reserved (2/3) mode out of an address
  that was only ever meant to be an address. Nothing aligns Procs[].BodyAddr --
  it is a bare CodeLen -- so the writer asserts it rather than this code
  masking the bits off, which would silently install a DIFFERENT address.

  A program that wants a different vector writes mtvec itself afterwards: like
  the xtensa side, this is a default and not a lock. }
begin
  if BareIsrProcIdx < 0 then Exit;
  EmitProcAddrLiteralRISCV32(BareIsrProcIdx);  { a0 = handler address }
  rv32_csrrw(reg_zero, CSR_MTVEC, reg_a0);     { csrw mtvec, a0 -- Direct mode }
end;

procedure EmitBareVectorInstallForTarget;
{ Point VECBASE at the table this image will carry. Emitted at the top of the
  main body, where "does this image declare an `interrupt;` routine" is decided
  but the table's ADDRESS is not -- DCE has not run yet and will move code out
  from under any offset taken here.

  SO THE TWO HALVES ARE JOINED THROUGH A DATA WORD, not a code offset. Data
  does not move under DCE, the writer patches the word once the final layout
  exists (elfwriter.inc), and the code below simply loads whatever is in it.
  The alternative -- recording a code position and compacting it alongside
  DCE's own tables -- would put a second thing in every future reader's way for
  no gain.

  a8/a9 are the documented address/scratch temps and nothing in the main body
  has run yet. A program that wants a different table is free to write VECBASE
  itself afterwards: this is a default, not a lock. }
begin
  if not EspBareBoot then Exit;
  BareIsrProcIdx := BareInterruptProcIdx;  { errors here if two are declared }
  if TargetArch = TARGET_RISCV32 then
  begin
    EmitBareVectorInstallRISCV32;
    Exit;
  end;
  if TargetArch <> TARGET_XTENSA then Exit;
  if BareIsrProcIdx < 0 then Exit;         { no handler: no table, no cost }
  { l32i wants a 4-aligned address and DataLen is byte-granular here. }
  while (DataLen mod 4) <> 0 do
  begin
    DataEnsure(1);
    Data[DataLen] := 0;
    Inc(DataLen);
  end;
  BareVecBaseDataOff := DataLen;
  EmitDataWord32Zx(0);                     { patched with the table VA }
  EmitLoadDataRefXtensa(reg_xtensa_a9, BareVecBaseDataOff);
  xtensa_l32i(reg_xtensa_a8, reg_xtensa_a9, 0);
  xtensa_wsr(SR_VECBASE, reg_xtensa_a8);
  xtensa_rsync;
end;

procedure EmitBareVectorTableAfterDce;
{ The xtensa exception vector table, appended to the code section AFTER DCE.

  WHY AFTER, and it is the only thing that decides where this can live: the
  table must be 1 KiB-aligned in the FINAL image, and DCE removes bytes ahead
  of it. Padding computed while parsing aligns the table to a layout that no
  longer exists by the time VECBASE is written -- and a misaligned VECBASE is
  not a refused build, it is a table at a DIFFERENT address, silently, because
  the hardware discards the low bits. Emitted last, nothing moves again and the
  offset is final by construction. The assert in elfwriter.inc is the guard
  that says so out loud if any of that ever stops being true.

  NOTHING EXECUTES THIS. It sits past the end of the main body and is reached
  only by the hardware, through VECBASE.

  NO FIXUP FOR THE HANDLER EITHER: the stub is a `j`, which is PC-relative, so
  the operand is a difference of two final code offsets. Procs[].BodyAddr is
  post-DCE here, which is exactly why this runs where it does. }
var isr: Integer;
begin
  if (not EspBareBoot) or (TargetArch <> TARGET_XTENSA) then Exit;
  isr := BareInterruptProcIdx;
  if isr < 0 then Exit;
  { Align the table's VIRTUAL address. The load base is aligned far past this,
    so aligning (header size + code offset) is the same statement about the VA
    and needs nothing the writer knows. }
  while ((ESP_CODE_OFFSET32 + CodeLen) mod ESP_BARE_VEC_ALIGN) <> 0 do EmitB(0);
  BareVecTableAt := CodeLen;
  while CodeLen < BareVecTableAt + ESP_BARE_VEC_USER do EmitB(0);
  { target = PC + offset, so this is a plain difference of code offsets }
  xtensa_j(Procs[isr].BodyAddr - CodeLen);
  while CodeLen < BareVecTableAt + ESP_BARE_VEC_TABLE_SIZE do EmitB(0);
end;

procedure EmitIoLockStubsForTarget;
{ THE one place that decides which I/O-lock stubs a build needs. Every frontend
  driver calls this; none of them may spell out the per-arch choice itself.

  It exists because the per-arch choice used to live inline in ParseProgram —
  the PASCAL driver — and the other eight drivers (NilPy, C, Rust, Zig, and the
  rest) simply never emitted the stubs. IOLockAddr then stayed 0, and every
  `--threadsafe` program from those frontends whose I/O lowered through
  AN_WRITE called code offset 0 and hung until the stack ran out. It shipped
  that way, in the pin, because no gate anywhere runs `--threadsafe` on a
  non-Pascal source (bug-a-threadsafe-segfaults-on-every-nilpy-program).

  This is the second time this shape has bitten: the same "driver forgot a stub,
  address stayed 0" hole was fixed for Div0StubAddr by COPYING the line into
  each driver, which is what left it free to drift again here. So the fix is a
  single call, not a ninth copy. The complementary half is the addr=0 guard in
  IREmitCodeCall above, which catches any future sibling at compile time. }
begin
  if not ThreadSafeMode then Exit;
  { The lock's STORAGE is allocated here too, next to the only code that uses
    it. Splitting the two is what turned the first fix into a second bug: after
    the stubs started being emitted for every frontend, NilPy still hung —
    because BSS_IO_OWNER and BSS_IO_DEPTH were also allocated only by the Pascal
    driver, so both stayed 0 and the owner and the depth counter were THE SAME
    EIGHT BYTES. `inc [depth]` then scribbled on the owner tid, no thread could
    ever win the cmpxchg, and the acquire stub spun forever. A lock whose two
    fields alias is not a lock. }
  BSS_IO_OWNER := BSSSize; Inc(BSSSize, 8);
  BSS_IO_DEPTH := BSSSize; Inc(BSSSize, 8);
  if      TargetArch = TARGET_X86_64  then EmitIoLockStubs
{$ifndef PXX_NO_I386}
  else if TargetArch = TARGET_I386    then EmitIoLockStubs386
{$endif}
{$ifndef PXX_NO_AARCH64}
  else if TargetArch = TARGET_AARCH64 then EmitIoLockStubsA64
{$endif}
{$ifndef PXX_NO_ARM32}
  else if TargetArch = TARGET_ARM32   then EmitIoLockStubsArm32;
{$endif}
  { riscv32/xtensa deliberately absent: --threadsafe atomics are not ported
    there, and the AN_WRITE lowering does not emit IR_IO_LOCK for them either
    (see the arch test at the emission site in ir.inc), so there is nothing to
    call and a stub would be dead bytes. }
end;

procedure EmitHeapLockSlowStub;
{ The --threadsafe heap lock's CONTENDED path, out of line, and the place a
  deadlock gets a name instead of hanging forever.

  WHAT WAS WRONG. EmitAcquireHeapLock is a plain TTAS spinlock with no owner and
  no depth. A signal delivered while the interrupted flow holds it runs a handler
  that spins on a lock only the interrupted flow can release -- and that flow is
  not running. Measured (bug-a-the-threadsafe-allocator-is-not-async-signal-safe):
  a handler that keeps its blocks in a ring and frees the batch when it wraps
  hangs at a 20s timeout WITH NO OUTPUT AT ALL, which is the worst of the
  available outcomes. This does not fix that -- fixing it is options 1 and 2 on
  that ticket and both are large -- it converts the hang into a diagnosis, which
  is the slice that ticket recommends first.

  WHAT THE COUNTER MEASURES, corrected by the measurement. It RESETS on every
  observation of a free lock, so it is not elapsed time and it does not count
  contention: a lock being taken and released reads 0 between holders no matter
  how many threads want it. What it counts is how long the HOLDER has been off
  the CPU. Forever is the deadlock. A scheduler quantum is ordinary preemption,
  and that is the false positive the limit has to clear -- 12 threads in a bare
  GetMem/FreeMem loop with the magazine off falsely diagnose at 2^18, so the
  margin is against a long STALL, not against heavy traffic. The numbers and the
  box are in HEAP_LOCK_SPIN_LIMIT's comment in defs.inc.

  THE FAST PATH DID NOT CHANGE. The acquire site still emits push/mov/xchg/test/
  jz/pop and the jz still skips exactly one instruction-sized thing -- it used to
  skip a wait loop, it now skips a 5-byte call. Uncontended allocation is
  byte-identical, which is the property that lets the numbers in
  EmitAcquireHeapLock stand.

  CONTRACT: entered with the caller`s rax already pushed, so rax is free; rcx is
  saved and restored here because the caller does not. Returns with the lock
  HELD. Never returns on the diagnosis path.

  Exit code 212 is NOT an FPC runtime error number and is not meant to look like
  one -- FPC has no code for this because FPC does not have this heap manager.
  The message is the diagnosis; the code is just something distinctive to see in
  a harness.

  FOUR CALL SITES, exactly like EmitDiv0Stub and for the same reason: the shared
  EmitProgramPrologue covers nine frontends, and the Pascal, C and NilPy drivers
  each roll their own prologue and must call this by hand. Every one of them must
  call it BEFORE its EmitAnsiStringRuntime, which emits five acquires of its own.
  A driver that forgets gets the fallback loop in EmitAcquireHeapLock -- correct,
  silent, and with no diagnosis -- which is the same shape of hole that
  bug-a-only-the-pascal-driver-emits-the-signal-runtime closed once already.
  Idempotent, so a driver may call it defensively.

  NOT planted lazily at the first acquire, which would need no driver change at
  all: acquires are emitted inside proc bodies, DCE drops proc bodies, and the
  stub would go with the first body that turned out to be dead. }
var si: Integer;
begin
  if not ThreadSafeMode then Exit;
  if TargetArch <> TARGET_X86_64 then Exit;
  if HeapLockSlowAddr <> 0 then Exit;   { already planted for this program }
  si := InternStr('Runtime error 212: the heap lock was never released.' + Chr(10) +
                  'The usual cause is a signal handler that allocates while the ' +
                  'interrupted flow held it; --threadsafe is not async-signal-safe ' +
                  '(bug-a-the-threadsafe-allocator-is-not-async-signal-safe).' + Chr(10));
  HeapLockSlowAddr := CodeLen;
  EmitAsmX64([
    'push rcx',
    'mov ecx, %', HEAP_LOCK_SPIN_LIMIT,
  '.wait:',
    'pause',
    'mov eax, [@glob]', BSS_HEAP_LOCK,
    'test eax, eax',
    'jz .try',
    'dec ecx',
    'jnz .wait',
    'jmp .dead',
  '.try:',
    'mov eax, 1',
    'lock xchg [@glob], eax', BSS_HEAP_LOCK,
    'test eax, eax',
    'jnz .reset',
    'pop rcx',
    'ret',
  '.reset:',
    { lost the race to another waiter -- that is ORDINARY contention and the
      budget starts again, which is the whole reason this is not a timeout. }
    'mov ecx, %', HEAP_LOCK_SPIN_LIMIT,
    'jmp .wait',
  '.dead:',
    'mov rax, 1',                        { sys_write }
    'mov rdi, 2',                        { stderr, not stdout: this is a diagnosis }
    'mov rsi, @data', Strs[si].Offset + 8,
    'mov rdx, %', Strs[si].Len,
    'syscall',
    'mov rax, 231',                      { sys_exit_group }
    'mov rdi, 212',
    'syscall'
  ]);
  { The reentrant layer goes on top of this one and shares its diagnosis; one
    plant, so a driver that calls this gets both and cannot get half. }
  EmitHeapLockStubs;
end;

procedure EmitHeapLockStubs;
{ THE REENTRANT LAYER OVER THE HEAP LOCK — owner plus depth, so the same thread
  may take it again instead of hanging on itself.

  Why it exists: `PXXClassFinalizeManaged` runs under this lock, reaches a kind-6
  (class-instance) member, releases it, and `PyObjFinalize -> PXXClassFinalize`
  calls `PXXClassFinalizeManaged` again. One instance, one thread, no
  contention, Runtime error 212. The owner ruled arm (a) of
  decide-a-how-should-the-nilpy-managed-finalize-re-enter-the-heap-lock.

  A DEPTH COUNTER AT THE CALLER IS NOT A SUBSTITUTE, and that is measured rather
  than assumed: the nested `PXXClassFinalize` runs its kind-4 pass, whose
  `FreeMem` takes the lock at a DIFFERENT codegen site, so no single caller can
  see the nesting. It has to live in the primitive.

  BUILT ON TOP OF THE EXISTING WORD, NOT INSTEAD OF IT. `BSS_HEAP_LOCK` is still
  the mutual-exclusion word and `HeapLockSlowAddr` is still the contended path
  with its spin budget and its exit-212 diagnosis — both untouched. What is new
  is `BSS_HEAP_OWNER` / `BSS_HEAP_DEPTH` around them, so the whole deadlock
  DIAGNOSIS survives for the case that is still a real deadlock (a foreign
  thread, a signal handler) while the case that never was one stops hanging.

  THAT SENTENCE WAS HALF TRUE WHEN WRITTEN AND IS ENFORCED NOW. It held for the
  foreign thread, whose gettid genuinely differs. It did NOT hold for the signal
  handler, which runs on the thread it interrupted and so presented the very tid
  the owner check was looking for: the handler was GRANTED the lock and the
  diagnosis never fired at all. Measured 2026-09-16 -- the deadlock probe hung to
  the harness timeout (rc=124, no message) and exited 212 correctly only under
  -dPXX_NO_REENTRANT_HEAPLOCK. The sigaltstack test in the acquire below is what
  makes the handler half true; see the comment on the owner compare.

  THE OWNER TID, AND THE CHECK THAT MAKES READING IT SAFE. Copied deliberately
  from EmitIoLockStubs rather than reinvented: read the cached tid from
  TLS_SLOT_TID, but ONLY when the reader's own rsp lies inside the
  TLS_SLOT_STACK_LO/_HI bounds that block's owner recorded; otherwise fall back
  to a gettid syscall.

  The bounds are not an optimisation and they are not a cheaper way to get the
  id. `gs:[0]` is INHERITED across clone, so a thread this program did not
  create — glibc pthread_create, which test/test_multithreading.pas has used for
  months — reads the block of whoever created it and would take that thread's
  tid as its own. Here that is not a stale value: it is the answer "the lock is
  already mine" for a lock this thread does not hold, i.e. silent loss of mutual
  exclusion inside the primitive whose entire job is mutual exclusion. No
  CONTENT check can catch it, because inheritance reproduces the block byte for
  byte. Recording the tid harder at thread start does not help and is already
  done (TLS_SLOT_TID): a foreign thread has no thread-start of OURS at which to
  record anything. THE STACK-BOUNDS CHECK IS THE ONLY WAY TO DETECT THAT THE
  RECORDED ID IS NOT YOURS.

  A miss is FAIL-SAFE IN THE RIGHT DIRECTION: gettid answers correctly, just
  slower, so a foreign thread is never granted false ownership. (A miss is also
  the exact moment we know this thread has no block of its own, which is where
  minting one would go if foreign-thread TLS is ever worth having. Not here.)

  CLOBBERS NOTHING: rax/rcx/rsi/r11 are saved and restored, because unlike the
  I/O lock this is NOT called at statement boundaries — the acquire sites sit in
  the middle of retain/release sequences with live values in rax.

  Cost note for whoever measures: -dPXX_ALLOC_CENSUS and -dPXX_HEAP_DEBUG both
  turn the heap magazine OFF, so under either instrument EVERY allocation takes
  this lock and pays the identity check. That is a measurement-speed cost, not a
  shipped one. }
var jePatch, callStart: Integer;
    asyncPatch, bumpPatch: Integer;
begin
  if HeapLockAddr <> 0 then Exit;
  if not ThreadSafeMode then Exit;
  if TargetArch <> TARGET_X86_64 then Exit;
  BSS_HEAP_OWNER := BSSSize; Inc(BSSSize, 8);
  BSS_HEAP_DEPTH := BSSSize; Inc(BSSSize, 8);

  if PasDefineExists('PXX_NO_REENTRANT_HEAPLOCK') then Exit;   { A/B probe }

  { The alt-stack bounds are read below to tell ASYNC re-entry from SYNC. This is
    idempotent and every driver reaches it anyway (EmitProgramRuntimeStubsForTarget
    calls it unconditionally, before its NoSignals exit); calling it here only
    fixes the ORDER, so the bounds are allocated before this stub reads them
    rather than after.

    AND THE THING THE NAME PROMISED MOVED OUT FROM UNDER IT. Until 2026-09-18
    EnsureSignalBss allocated BSS_SIG_ALTSTK/_ALTSS too, so the call above really
    did guarantee the bounds. `16ebf18ce` split them into EnsureSignalAltStack to
    stop reserving 32 KB in images that can never install a handler -- a correct
    fix -- and this call site kept its spelling and its comment while silently
    losing its guarantee. BSS_SIG_ALTSTK was then 0 here, the `<> 0` guard below
    was false, the async refusal WAS NEVER EMITTED, and a signal handler went
    back to being granted the lock on a bare tid match: exactly the defect the
    sigaltstack test had closed two days earlier, restored without touching a
    line of this function. Measured 2026-09-21 in the emitted bytes -- the grant
    path read `cmp [owner],rsi / jne .acquire / jmp .bump` with no bounds test
    between them -- and in an interleaved A/B, 8 of 8 hangs at HEAD against 8 of
    8 correct diagnoses under -dPXX_NO_REENTRANT_HEAPLOCK.

    THE PREDICATE IS COPIED FROM EmitSignalRuntimeForTarget AND MUST STAY EQUAL
    TO IT. That is what makes this free: a program satisfying it gets the alt
    stack from there anyway, so this only moves the allocation EARLIER, ahead of
    the prologue that reads it. Nothing satisfying it pays a byte more, and a
    --no-signals or signal-less target still reserves nothing. }
  EnsureSignalBss;
  if (not NoSignals) and TargetHasSignalRuntime then EnsureSignalAltStack;

  { A GUARD, BECAUSE THE ONLY SYMPTOM OF GETTING THIS WRONG IS SILENCE. The miss
    above cost nothing at build time, emitted a working program, passed the
    self-host fixedpoint, and showed up only as a threading test that hung
    intermittently three days later. A build-time refusal is the one instrument
    that fails loudly. Positive control: delete the EnsureSignalAltStack call
    above and this fires (verified 2026-09-21). }
  if (BSS_SIG_ALTSTK = 0) and (not NoSignals) and TargetHasSignalRuntime then
    Error('compiler error: the reentrant heap lock needs BSS_SIG_ALTSTK to tell an ' +
          'async re-entry from a sync one, and it is unallocated at prologue time -- ' +
          'whatever allocates the alt stack must run before EmitHeapLockStubs');

  HeapLockAddr := CodeLen;
  EmitAsmX64(['push rax', 'push rcx', 'push rsi', 'push r11']);
  if TlsMainInstalled then
  begin
    { mov rsi, gs:[0] — the block, through the self-pointer convention
      IR_TLSBASE reads. Guarded by TlsMainInstalled and not by a runtime test:
      with --emit-obj/--shared nothing installed a base and this load takes
      address 0 rather than returning one. }
    EmitTlsSelfLoad(6);
    EmitAsmX64([
      'mov rcx, rsp',
      'cmp rcx, [rsi+%]', 8 * TLS_SLOT_STACK_LO,
      'jb .hlgettid',
      'cmp rcx, [rsi+%]', 8 * TLS_SLOT_STACK_HI,
      'jae .hlgettid',                 { HI = 0 (bounds unset) always lands here }
      'mov rsi, [rsi+%]', 8 * TLS_SLOT_TID,
      'jmp .hlhaveowner',
      '.hlgettid:',
      'mov eax, 186',               { gettid }
      'syscall',
      'mov rsi, rax',
      '.hlhaveowner:'
    ]);
  end
  else
    EmitAsmX64([
      'mov eax, 186',               { gettid }
      'syscall',
      'mov rsi, rax'
    ]);

  { Already ours? Then this MAY be re-entry -- but only the SYNCHRONOUS kind.

    A SIGNAL HANDLER RUNS ON THE THREAD IT INTERRUPTED, so it presents the same
    tid and used to match here, and matching here GRANTS it the lock: depth 1->2,
    return, and the handler allocates inside a heap the interrupted flow left
    half-updated. That is not re-entry, it is the async-signal-safety bug this
    lock's own diagnosis exists to NAME (option 3 of
    bug-a-the-threadsafe-allocator-is-not-async-signal-safe), and granting it
    defeated the diagnosis completely: measured 2026-09-16, the deadlock probe
    HANGS to the harness timeout (rc=124, no message) with this layer on and
    exits 212 with the message under -dPXX_NO_REENTRANT_HEAPLOCK. The comment on
    EmitHeapLockSlowStub claiming the diagnosis "survives for a foreign thread or
    a signal handler" was true of the foreign thread and false of the handler.

    THE STACK-BOUNDS CHECK ABOVE DOES NOT COVER THIS and cannot: a handler's rsp
    is off its thread's own stack, so it takes the .hlgettid arm -- and gettid
    answers with the SAME tid, which is the right answer to the wrong question.
    That fallback was designed against a FOREIGN THREAD, where gettid genuinely
    differs. Here both arms agree and both are wrong.

    So ask the question that actually separates them, and ask it statelessly:
    every hook is installed with SA_ONSTACK (flags $1C000004, EmitSignalRuntime),
    so a handler runs ON THE SIGALTSTACK and nothing else does. rsp inside those
    bounds == this is an interrupt, not a call. No counter to increment, and
    therefore none to leak if a handler unwinds abnormally -- which a depth
    counter in the dispatch stub would, permanently misdiagnosing every later
    legitimate re-entry.

    Refusing the grant does NOT hard-code a verdict: it falls into the ordinary
    acquire below, which is what makes this correct in BOTH directions. A handler
    that interrupted a flow NOT holding the lock finds the word free, takes it
    properly and releases it -- the common case, still working. One that
    interrupted a flow holding it spins on a word that cannot be released and
    trips the existing budget into Runtime error 212.

    RESIDUAL, and it is not closed here: sigaltstack is PER-THREAD and only the
    installing thread registers one (item 2 of the same ticket), so a handler
    taken on a clone(2) thread runs on that thread's OWN stack, passes the bounds
    check, and is still granted. This restores the diagnosis for the thread that
    installed the hook, which is what the test covers and what every current
    caller does. }
  EmitAsmX64(['cmp [@glob], rsi', BSS_HEAP_OWNER]);
  EmitB($75); jePatch := CodeLen; EmitB(0);          { jne -> .acquire }

  asyncPatch := -1;
  if BSS_SIG_ALTSTK <> 0 then
  begin
    { BSS_SIG_ALTSS is allocated IMMEDIATELY after the alt stack, so its address
      is the buffer's upper bound and no immediate has to be materialised. That
      is a layout coupling, so it is asserted rather than trusted -- a guard that
      fails loudly at build time if EnsureSignalBss is ever reordered. }
    if BSS_SIG_ALTSS <> BSS_SIG_ALTSTK + SIG_ALTSTACK_SIZE then
      Error('compiler error: the heap lock reads BSS_SIG_ALTSS as the sigaltstack upper bound, so EnsureSignalBss must keep it immediately after BSS_SIG_ALTSTK');
    EmitAsmX64(['mov rcx, rsp', 'mov rax, @glob', BSS_SIG_ALTSTK, 'cmp rcx, rax']);
    AsmScopeBegin;
    EmitAsmX64(['jb short sync']);    { jb  -> .sync, below the alt stack }
    EmitAsmX64(['mov rax, @glob', BSS_SIG_ALTSS, 'cmp rcx, rax']);
    EmitAsmX64(['jae short sync']);    { jae -> .sync, above it }
    { fallthrough: rsp is INSIDE the alt stack -- a handler. Refuse the grant. }
    EmitB($EB); asyncPatch := CodeLen; EmitB(0);     { jmp -> .acquire }
    EmitAsmX64(['sync:']);
    AsmScopeEnd;
  end;
  { .sync -- a genuine synchronous re-entry: bump the depth and return WITHOUT
    touching the lock word. }
  EmitB($EB); bumpPatch := CodeLen; EmitB(0);        { jmp -> .bump }

  { .acquire -- reached when the lock is not ours at all, AND when it is ours but
    the asker is a signal handler. }
  PatchRel8(jePatch);
  if asyncPatch >= 0 then PatchRel8(asyncPatch);

  { Not ours: today's acquire, byte for byte — the TTAS fast path and the 5-byte
    call to the contended stub, so every number measured on it still stands. }
  EmitAsmX64([
    'mov eax, 1',
    'lock xchg [@glob], eax', BSS_HEAP_LOCK,
    'test eax, eax'
  ]);
  AsmScopeBegin;
  EmitAsmX64(['jz short over']);          { jz over the call }
  callStart := CodeLen;
  IREmitCodeCall(HeapLockSlowAddr);
  if CodeLen - callStart <> 5 then
    Error('compiler error: the heap-lock slow-path call must be exactly 5 bytes');
  EmitAsmX64(['over:']);
  AsmScopeEnd;
  { We hold it now, so we are the owner. Depth is 0 here — the releaser zeroed
    it — and the bump below makes it 1. }
  EmitAsmX64(['mov [@glob], rsi', BSS_HEAP_OWNER]);
  { .bump }
  PatchRel8(bumpPatch);
  EmitAsmX64([
    'inc qword [@glob]', BSS_HEAP_DEPTH,
    'pop r11', 'pop rsi', 'pop rcx', 'pop rax',
    'ret'
  ]);

  HeapUnlockAddr := CodeLen;
  EmitAsmX64(['push rcx', 'dec qword [@glob]', BSS_HEAP_DEPTH]);
  AsmScopeBegin;
  EmitAsmX64(['jnz short nested']);   { jnz -> still nested }
  { Outermost release. Owner first, then the lock word: a thread that observes
    the lock free must not then read a stale owner and believe it holds it. }
  EmitAsmX64([
    'xor ecx, ecx',
    'mov [@glob], rcx', BSS_HEAP_OWNER,
    'mov dword [@glob], 0', BSS_HEAP_LOCK
  ]);
  EmitAsmX64(['nested:']);
  AsmScopeEnd;
  EmitAsmX64(['pop rcx', 'ret']);
end;


procedure EmitDiv0Stub;
{ Shared integer-div-by-zero abort stub: write the FPC-style runtime error to
  stdout (FPC prints runtime errors to output) and exit_group(200). Pure
  syscalls, no unit dependency — the fallback target for programs that do not
  pull builtinheap (whose PXXDivZero adds the raise-hook upgrade path). Emitted
  unconditionally on x86-64, right after the entry stub. }
var si: Integer;
begin
  Div0StubAddr := CodeLen;
  si := InternStr('Runtime error 200 (division by zero)' + Chr(10));
  EmitAsmX64([
    'mov rax, 1',                        { sys_write }
    'mov rdi, 1',                        { stdout }
    'mov rsi, @data', Strs[si].Offset + 8,  { message bytes }
    'mov rdx, %', Strs[si].Len,
    'syscall',
    'mov rax, 231',                      { sys_exit_group }
    'mov rdi, 200',
    'syscall'
  ]);
end;

procedure EmitFpcFloatErrStub;
{ --fpc-float-errors: the SIGFPE hook that turns a hardware float trap into an
  FPC-style runtime error (feature-float-exception-mask-control, slice 2).

  Installed as an ordinary signal hook (parameterless, called by the dispatch
  stub), so it reads the parked si_code out of BSS_SIG_CODE — the only carrier
  of WHICH exception fired, since Linux hands a handler a clean FP state and the
  MXCSR status flags read 0x00 there.

  The numbers are FPC's, MEASURED against FPC 3.x on this box rather than read
  off a table: 1.0/0.0 -> 208, 0.0/0.0 -> 207, 1e308*10 -> 205.

  It never returns, and must not: returning would re-run the faulting
  instruction with the kernel-restored (still unmasked) MXCSR, forever. Pure
  syscalls, no unit dependency, like the div-zero stub above.

  SIGFPE also carries the INTEGER faults, so they are decoded here too rather
  than left to print a float message: FPE_INTDIV -> 200 (what the div-zero
  check already prints when it is on) and FPE_INTOVF -> 215, which is how
  `Low(Int64) div -1` reaches a diagnosis instead of an uncatchable kill.

  An si_code this decoder does not know exits 255 with a message that says so.
  Inventing a plausible FPC code for it would be the silent wrong answer this
  dialect refuses — FPE_FLTRES (inexact) HAS no FPC runtime error.

  One EmitAsmX64 call, deliberately: its label table is per-call, so every arm
  and the shared .print tail must be in the same one. }
var m3, m4, m5, m7, m1, m2, m6, mx: AnsiString;
    s3, s4, s5, s7, s1, s2, s6, sx: Integer;
begin
  FpcFloatErrStubAddr := CodeLen;
  m3 := 'Runtime error 208 (division by zero)' + Chr(10);
  m4 := 'Runtime error 205 (floating point overflow)' + Chr(10);
  m5 := 'Runtime error 206 (floating point underflow)' + Chr(10);
  m7 := 'Runtime error 207 (invalid floating point operation)' + Chr(10);
  m1 := 'Runtime error 200 (division by zero)' + Chr(10);
  m2 := 'Runtime error 215 (arithmetic overflow)' + Chr(10);
  m6 := 'Runtime error 255 (inexact float result, which has no FPC code)' + Chr(10);
  mx := 'Runtime error 255 (SIGFPE with an si_code this runtime does not know)' + Chr(10);
  s3 := InternStr(m3); s4 := InternStr(m4); s5 := InternStr(m5); s7 := InternStr(m7);
  s1 := InternStr(m1); s2 := InternStr(m2); s6 := InternStr(m6); sx := InternStr(mx);
  { r8 = this thread's parked fields (TLS block or the process-wide group), so
    the si_code this stub decodes belongs to the fault THIS thread took. r8 is
    free through the whole stub and survives the write syscalls below, which
    clobber only rcx and r11. }
  EmitSigGroupBaseX64(True);
  EmitAsmX64([
    'mov rax, [r8+0]',                   { BSS_SIG_CODE = the group's first field }
    'cmp rax, 3',                        { FPE_FLTDIV }
    'jne .n3',
    'mov rsi, @data', Strs[s3].Offset + 8,
    'mov rdx, %', Strs[s3].Len,
    'mov rbx, 208',
    'jmp .print',
    '.n3:',
    'cmp rax, 4',                        { FPE_FLTOVF }
    'jne .n4',
    'mov rsi, @data', Strs[s4].Offset + 8,
    'mov rdx, %', Strs[s4].Len,
    'mov rbx, 205',
    'jmp .print',
    '.n4:',
    'cmp rax, 5',                        { FPE_FLTUND }
    'jne .n5',
    'mov rsi, @data', Strs[s5].Offset + 8,
    'mov rdx, %', Strs[s5].Len,
    'mov rbx, 206',
    'jmp .print',
    '.n5:',
    'cmp rax, 7',                        { FPE_FLTINV }
    'jne .n7',
    'mov rsi, @data', Strs[s7].Offset + 8,
    'mov rdx, %', Strs[s7].Len,
    'mov rbx, 207',
    'jmp .print',
    '.n7:',
    'cmp rax, 1',                        { FPE_INTDIV }
    'jne .n1',
    'mov rsi, @data', Strs[s1].Offset + 8,
    'mov rdx, %', Strs[s1].Len,
    'mov rbx, 200',
    'jmp .print',
    '.n1:',
    'cmp rax, 2',                        { FPE_INTOVF }
    'jne .n2',
    'mov rsi, @data', Strs[s2].Offset + 8,
    'mov rdx, %', Strs[s2].Len,
    'mov rbx, 215',
    'jmp .print',
    '.n2:',
    'cmp rax, 6',                        { FPE_FLTRES — no FPC code exists }
    'jne .nx',
    'mov rsi, @data', Strs[s6].Offset + 8,
    'mov rdx, %', Strs[s6].Len,
    'mov rbx, 255',
    'jmp .print',
    '.nx:',
    'mov rsi, @data', Strs[sx].Offset + 8,
    'mov rdx, %', Strs[sx].Len,
    'mov rbx, 255',
    '.print:',
    'mov rax, 1',                        { sys_write }
    'mov rdi, 1',                        { stdout, where every runtime error here goes }
    'syscall',
    'mov rax, 231',                      { sys_exit_group }
    'mov rdi, rbx',                         { NOT rcx: syscall clobbers rcx and r11 }
    'syscall'
  ]);
end;

procedure EmitFpcMemErrStub;
{ --fpc-mem-errors: the SIGSEGV/SIGBUS hook that turns a memory fault into
  FPC's runtime error 216 instead of a silent kernel kill.

  Every memory fault there is — a nil read, a nil write, a call through a nil
  procvar, a virtual method on a nil object, a wild array store — killed a pxx
  binary with a bare `Segmentation fault` and exit 139: no message, no exit-code
  convention, nothing a user or a script could act on. FPC prints
  `Runtime error 216` and exits 216. Division by zero was already right (200,
  with a better message than FPC's); memory faults were the gap, and they are
  the most common runtime fault there is.
  bug-a-a-memory-fault-is-a-raw-sigsegv-not-runtime-error-216

  Shape copied from EmitFpcFloatErrStub above: an ordinary parameterless signal
  hook, so it reads the parked signal number out of BSS_SIG_NUM and the si_code
  out of BSS_SIG_CODE — which is the only carrier of WHICH fault occurred. Pure
  syscalls, no unit dependency.

  It never returns, and must not: returning would resume the faulting
  instruction, which faults again, forever.

  SIGBUS gets its own line because it is a genuinely different fault (a
  misaligned or unmapped-file access, not an unmapped address) and printing
  "access violation" for it would be the plausible-wrong-answer this dialect
  refuses. FPC numbers both 216.

  KNOWN GAP, stated rather than hidden: a STACK OVERFLOW arrives here as an
  ordinary SEGV_MAPERR on the guard page and reports 216, where FPC reports 202.
  Telling them apart means comparing si_addr against the stack region, and the
  handler only runs at all because of the alt stack — see
  bug-a-stack-overflow-fault-to-raise-loops-forever-without-an-sp-reset, which
  is where that belongs.

  One EmitAsmX64 call, deliberately: its label table is per-call, so every arm
  and the shared .print tail must be in the same one. }
var mMap, mAcc, mSeg, mBus: AnsiString;
    sMap, sAcc, sSeg, sBus: Integer;
begin
  FpcMemErrStubAddr := CodeLen;
  mMap := 'Runtime error 216 (access violation: address not mapped)' + Chr(10);
  mAcc := 'Runtime error 216 (access violation: invalid permissions)' + Chr(10);
  mSeg := 'Runtime error 216 (access violation)' + Chr(10);
  mBus := 'Runtime error 216 (bus error: misaligned or invalid memory access)' + Chr(10);
  sMap := InternStr(mMap); sAcc := InternStr(mAcc);
  sSeg := InternStr(mSeg); sBus := InternStr(mBus);
  { r8 = this thread's parked fields; see EmitFpcFloatErrStub. This stub reads
    TWO of them with a branch in between, which is exactly why the base lives in
    a register that survives the load rather than being re-fetched. }
  EmitSigGroupBaseX64(True);
  EmitAsmX64([
    'mov rax, [r8+%]', BSS_SIG_NUM - BSS_SIG_CODE,
    'cmp rax, 7',                        { SIGBUS }
    'jne .segv',
    'mov rsi, @data', Strs[sBus].Offset + 8,
    'mov rdx, %', Strs[sBus].Len,
    'jmp .print',
    '.segv:',
    'mov rax, [r8+0]',                   { BSS_SIG_CODE }
    'cmp rax, 1',                        { SEGV_MAPERR }
    'jne .n1',
    'mov rsi, @data', Strs[sMap].Offset + 8,
    'mov rdx, %', Strs[sMap].Len,
    'jmp .print',
    '.n1:',
    'cmp rax, 2',                        { SEGV_ACCERR }
    'jne .n2',
    'mov rsi, @data', Strs[sAcc].Offset + 8,
    'mov rdx, %', Strs[sAcc].Len,
    'jmp .print',
    '.n2:',
    'mov rsi, @data', Strs[sSeg].Offset + 8,
    'mov rdx, %', Strs[sSeg].Len,
    '.print:',
    'mov rax, 1',                        { sys_write }
    'mov rdi, 1',                        { stdout, where every runtime error here goes }
    'syscall',
    'mov rax, 231',                      { sys_exit_group }
    'mov rdi, 216',                      { FPC's number for a memory fault }
    'syscall'
  ]);
end;

procedure EmitPyBitFloatErrStub;
{ Shared NilPy bitwise-on-float TypeError abort stub: a bitwise operator
  (& | ^ << >>) with a float variant operand raises TypeError in Python rather
  than truncating to int. Write the message to stdout and exit_group(219) — the
  same print+Halt convention pylib's PyTypeError uses (NilPy runtime type errors
  abort, they are not catchable). Pure syscalls, no unit dependency. Emitted on
  the NilPy x86-64 emit path only; EmitVarBinOp's bitwise-double arm calls it.
  See bug-nilpy-bitwise-on-float-variant-truncates. }
var si: Integer;
begin
  PyBitFloatErrStubAddr := CodeLen;
  si := InternStr('TypeError: unsupported operand type(s) for bitwise operator: ''float''' + Chr(10));
  EmitAsmX64([
    'mov rax, 1',                        { sys_write }
    'mov rdi, 1',                        { stdout }
    'mov rsi, @data', Strs[si].Offset + 8,  { message bytes }
    'mov rdx, %', Strs[si].Len,
    'syscall',
    'mov rax, 231',                      { sys_exit_group }
    'mov rdi, 219',
    'syscall'
  ]);
end;

procedure EmitDivZeroCheckX64;
{ Pre-divide zero check for integer div/mod (divisor in rcx): 2 instructions on
  the fall-through path next to a ~20+-cycle idiv. Calls PXXDivZero (message +
  Halt(200), hook-upgradable to a raised exception) when builtinheap is in the
  program, else the unit-free Div0StubAddr — both never return. Both call forms
  are exactly 5 bytes (E8 rel32), matching the jnz +5. Opt-out: --no-div-check. }
var procIdx, callStart: Integer;
begin
  if NoDivCheck then Exit;
  EmitAsmX64([
    'test rcx, rcx',
    'jnz +5'          { over the call below — must stay exactly 5 bytes }
  ]);
  callStart := CodeLen;
  procIdx := FindProc('PXXDivZero');
  if procIdx >= 0 then
    EmitCallProc(procIdx)
  else
  begin
    { Safety net for feature-opt-div0-stub-on-use: a div site with neither
      PXXDivZero nor an emitted stub means the pre-scan missed a division
      (e.g. a synthesized token) — fail loudly, never call address 0. }
    if Div0StubAddr = 0 then
      Error('compiler error: div-zero stub not emitted but a div site needs it');
    IREmitCodeCall(Div0StubAddr);
  end;
  if CodeLen - callStart <> 5 then
    Error('compiler error: div-zero check call must be exactly 5 bytes (jnz +5 would land mid-instruction)');
end;

function ConstPow2Shift(v: Int64; var k: Integer): Boolean;
{ True when v is a positive power of two 2^k with 0 <= k <= 31, and k is that
  exponent. The 31 ceiling is not arbitrary: every constant the div/mod
  strength reduction below needs -- the mask 2^k-1 and the clear-mask -(2^k) --
  must fit a SIGN-EXTENDED imm32, which they do exactly up to k = 31. A wider
  divisor keeps the general idiv path rather than growing a movabs form for a
  case that does not occur (feature-opt-o3-register-pressure, slice: constant
  divisor). }
var i: Integer;
begin
  Result := False;
  k := 0;
  if v <= 0 then Exit;
  for i := 0 to 31 do
    if v = (Int64(1) shl i) then
    begin
      k := i;
      Result := True;
      Exit;
    end;
end;

{ rax = rax div d, or mod d, for a constant d that is not 0, 1, -1 or the
  least Int64 (Hacker's Delight 10-1 and 10-2: the smallest multiplier and
  shift that are exact for every dividend). Clobbers rcx and rdx, as div does. }
procedure EmitDivByConstX64(d: Int64; isUnsigned, wantMod: Boolean);
var ud, anc, q1, r1, q2, r2, delta, m, top: QWord; p: Integer; add: Boolean;
begin
  top := QWord(1) shl 63;
  p := 63;
  add := False;
  if isUnsigned then
  begin
    ud := QWord(d);
    anc := QWord(-1) - (QWord(0) - ud) mod ud;
    q1 := top div anc; r1 := top - q1 * anc;
    q2 := (top - 1) div ud; r2 := (top - 1) - q2 * ud;
    repeat
      Inc(p);
      if r1 >= anc - r1 then begin q1 := q1 * 2 + 1; r1 := r1 * 2 - anc; end
      else begin q1 := q1 * 2; r1 := r1 * 2; end;
      if r2 + 1 >= ud - r2 then
      begin
        if q2 >= top - 1 then add := True;
        q2 := q2 * 2 + 1; r2 := r2 * 2 + 1 - ud;
      end
      else
      begin
        if q2 >= top then add := True;
        q2 := q2 * 2; r2 := r2 * 2 + 1;
      end;
      delta := ud - 1 - r2;
    until (p >= 128) or not ((q1 < delta) or ((q1 = delta) and (r1 = 0)));
    m := q2 + 1;
  end
  else
  begin
    if d < 0 then ud := QWord(0) - QWord(d) else ud := QWord(d);
    anc := top;
    if d < 0 then anc := anc + 1;
    anc := anc - 1 - anc mod ud;
    q1 := top div anc; r1 := top - q1 * anc;
    q2 := top div ud; r2 := top - q2 * ud;
    repeat
      Inc(p);
      q1 := q1 * 2; r1 := r1 * 2;
      if r1 >= anc then begin q1 := q1 + 1; r1 := r1 - anc; end;
      q2 := q2 * 2; r2 := r2 * 2;
      if r2 >= ud then begin q2 := q2 + 1; r2 := r2 - ud; end;
      delta := ud - r2;
    until not ((q1 < delta) or ((q1 = delta) and (r1 = 0)));
    m := q2 + 1;
    if d < 0 then m := QWord(0) - m;
  end;
  p := p - 64;
  EmitAsmX64(['mov rcx, rax']);
  EmitB($48); EmitB($B8); EmitI64(Int64(m));             { mov rax, m }
  if isUnsigned then
  begin
    EmitAsmX64(['mul rcx']);
    if add then
    begin
      EmitAsmX64(['mov rax, rcx', 'sub rax, rdx', 'shr rax, 1', 'add rax, rdx']);
      if p > 1 then EmitAsmX64(['shr rax, %', p - 1]);
    end
    else
    begin
      EmitAsmX64(['mov rax, rdx']);
      if p > 0 then EmitAsmX64(['shr rax, %', p]);
    end;
  end
  else
  begin
    EmitB($48); EmitB($F7); EmitB($E9);                  { imul rcx }
    EmitAsmX64(['mov rax, rdx']);
    if (d > 0) and (Int64(m) < 0) then EmitAsmX64(['add rax, rcx'])
    else if (d < 0) and (Int64(m) > 0) then EmitAsmX64(['sub rax, rcx']);
    if p > 0 then EmitAsmX64(['sar rax, %', p]);
    EmitAsmX64(['mov rdx, rax']);
    EmitAsmX64(['shr rdx, %', 63]);
    EmitAsmX64(['add rax, rdx']);                        { towards zero }
  end;
  if wantMod then
  begin
    if (d >= -2147483648) and (d <= 2147483647) then
      begin EmitB($48); EmitB($69); EmitB($C0); EmitI32(Integer(d)); end   { imul rax, rax, d }
    else
    begin
      EmitB($48); EmitB($BA); EmitI64(d);                { mov rdx, d }
      EmitAsmX64(['imul rax, rdx']);
    end;
    EmitAsmX64(['sub rcx, rax', 'mov rax, rcx']);
  end;
end;

function IsConstVal(n: Integer; v: Int64): Boolean;
begin
  IsConstVal := (n >= 0) and (IRKind[n] = IR_CONST_INT) and (IRIVal[n] = v);
end;

function NarrowCastFold(node: Integer; var srcNode, bytes: Integer;
                        var isSigned: Boolean): Boolean;
{ Recognise the IR shape a NARROWING ORDINAL CAST lowers to and hand back the
  operand plus the width, so the backend can emit ONE instruction instead of
  the three binops and three materialised constants the shape spells out.

  IRLowerAST expands `Integer(x)` / `Byte(x)` / `ShortInt(x)` etc. into
  target-agnostic IR: mask to the width, then for a signed target re-derive the
  sign with the two's-complement identity (v xor signbit) - signbit. That is
  the right thing to LOWER -- it needs no new IR op and every backend gets it
  -- but taken literally on x86-64 the signed 32-bit form costs 39 bytes and
  six uops (three of the constants do not fit a sign-extended imm32, so each
  one is a 10-byte movabs) where `movsxd rax, eax` costs three bytes and one.

  Matched shapes, where W is 1, 2 or 4 bytes:
    unsigned:  BINOP(and, X, 2^(8W) - 1)
    signed:    BINOP(-, BINOP(xor, BINOP(and, X, 2^(8W)-1), S), S)   S = 2^(8W-1)

  Value-identical by construction, so a user who hand-writes `x and $FF` gets
  the same single instruction and the same answer. }
var maskNode, xorNode, andNode: Integer;
    w: Integer;
begin
  NarrowCastFold := False;
  srcNode := -1; bytes := 0; isSigned := False;
  if (node < 0) or (IRKind[node] <> IR_BINOP) then Exit;

  { signed form: (AND xor S) - S }
  if IntToTokenKind(IRC[node]) = tkMinus then
  begin
    xorNode := IRA[node];
    maskNode := IRB[node];
    if (xorNode < 0) or (maskNode < 0) then Exit;
    if IRKind[maskNode] <> IR_CONST_INT then Exit;
    if (IRKind[xorNode] <> IR_BINOP) or (IntToTokenKind(IRC[xorNode]) <> tkXor) then Exit;
    if not IsConstVal(IRB[xorNode], IRIVal[maskNode]) then Exit;
    andNode := IRA[xorNode];
    if (andNode < 0) or (IRKind[andNode] <> IR_BINOP) or
       (IntToTokenKind(IRC[andNode]) <> tkAnd) then Exit;
    for w := 0 to 2 do
    begin
      bytes := 1 shl w;
      if IsConstVal(IRB[andNode], (Int64(1) shl (bytes * 8)) - 1) and
         (IRIVal[maskNode] = (Int64(1) shl (bytes * 8 - 1))) then
      begin
        srcNode := IRA[andNode];
        isSigned := True;
        NarrowCastFold := True;
        Exit;
      end;
    end;
    bytes := 0;
    Exit;
  end;

  { unsigned form: a plain mask to a byte/word/dword }
  if IntToTokenKind(IRC[node]) = tkAnd then
    for w := 0 to 2 do
    begin
      bytes := 1 shl w;
      if IsConstVal(IRB[node], (Int64(1) shl (bytes * 8)) - 1) then
      begin
        srcNode := IRA[node];
        isSigned := False;
        NarrowCastFold := True;
        Exit;
      end;
    end;
  bytes := 0;
end;

{ -O1 pass 4 (compare-into-branch fusion) eligibility: an IR_BINOP condition
  feeding IR_JUMP_IF_FALSE can skip setcc/movzx/test and branch straight off
  the compare flags — but ONLY when the comparison would take the plain
  integer `cmp rax, rcx` path. Exclude float (either operand -> ucomisd path),
  AnsiString/String (dedicated compare helpers), and Variant. What remains is
  the integer/pointer/char/boolean/enum ordinal compare that lowers to a bare
  cmp + setcc — exactly the flags an inverted jcc can consume.

  Hoisted above IREmitNode so the value-producing compare fold can ask the
  same question: `x = k` as an rvalue and `if x = k` differ only in what
  consumes the flags, and having ONE predicate decide both is the point. }
const
  { W1CmpRightInPlace's verdict. Declared here rather than in defs.inc: they are
    private to this pass and defs.inc is shared ground under A's no-concurrent-
    edit rule. }
  W1CMP_NONE = 0;
  W1CMP_REG  = 1;
  W1CMP_MEM  = 2;
  W1CMP_M32  = 3;   { -O3 W1 slice 8: 4-byte both sides -> 32-bit cmp, no REX.W }

{ -O3 W1 slice 7: can a fused compare read its RIGHT operand IN PLACE instead of
  loading it into rcx first?

  `EmitLoadVarRcx` + `cmp rax, rcx` is two instructions where x86 can often do
  one, and unlike the register-pressure work this needs NO register — it
  sidesteps the pressure problem rather than competing with it. It is also
  PER-ITERATION in a loop condition, not per-entry, which is what makes it worth
  more than the init-temp elision.

  Returns W1CMP_NONE / W1CMP_REG (reg set) / W1CMP_MEM (memOff set).

  ONLY 8-byte frame locals and params, and that restriction is the whole safety
  argument rather than a convenience. For an 8-byte symbol the load
  EmitLoadVarRcx emits is a plain `mov rcx,[rbp+off]` with no extension to
  reproduce, so `cmp rN,[rbp+off]` is identical instruction-for-instruction.
  A 4-byte symbol is loaded with `movsxd`, and folding THAT would mean emitting a
  32-bit compare and assuming the left operand's register holds a properly
  sign-extended value — an invariant that is true almost always and whose failure
  is a silently wrong comparison, which in a loop condition is a wrong iteration
  count. That is the exact class of defect
  bug-a-for-loop-limit-is-evaluated-after-the-control-variable-is-assigned was,
  and it is not worth 4 bytes. A byte scan of an -O3-built compiler says the safe
  half is also the bigger one: 2580 8-byte load-then-compare sites against 1271
  4-byte signed ones, which is the opposite of what I assumed before measuring.

  skGlobal is excluded: its load is a different addressing mode (absolute/RIP),
  so folding it is a separate proof, not this one.

  LeafSymRcxLoadable is reused for the operand screening it already does —
  arrays, floats, strings, frozen strings and by-ref params are all out there,
  and a by-ref param matters here specifically because its slot holds a POINTER,
  so folding its address would compare the wrong thing. }
{ PXXDBG=a.w1cmp32 -- slice 8's decline reasons, not just its firings.

  A pass that prints only when it fires cannot report finding nothing, so a
  slice that never runs and a slice that runs everywhere read identically from
  the outside. Slice 8 was written, self-hosted clean, and changed the target
  loop by zero bytes; without this probe the next step would have been a guess
  about which guard rejected it. Every exit prints, FIRE32 included. }
procedure W1CmpDecline(const reason: AnsiString; idx, lt, rt: Integer);
begin
  if not PxxDbgEnabled('a.w1cmp32') then Exit;
  Write('PXXDBG a.w1cmp32 ', reason, ' lt=', lt, ' rt=', rt);
  if CurProc >= 0 then Write(' proc=', Procs[CurProc].Name);
  WriteLn(' sym=', Syms[idx].Name, ' kind=', Ord(Syms[idx].Kind),
          ' tk=', Ord(Syms[idx].TypeKind));
end;

{ -O3 W1 slice 8: the 4-byte arm, and why it needs NO sign-extension invariant.

  Slice 7 folded 8-byte operands only. The obvious widening -- fold a 4-byte slot
  with the same 64-bit `cmp` -- is wrong twice over: it reads eight bytes from a
  four-byte slot, and it assumes the left register is properly sign-extended.
  That second assumption is the dangerous one, because its failure mode is a
  silently wrong comparison (a wrong loop bound), not a crash.

  A 32-BIT compare removes the assumption instead of proving it. `cmp r12d,
  DWORD PTR [rbp+off]` reads exactly four bytes of the slot and exactly the low
  half of the register, so whatever is in the upper half is irrelevant BY
  CONSTRUCTION. For two operands of the same 4-byte type, the 32-bit comparison
  is equivalent to the 64-bit comparison of their extended forms under every
  predicate, signed and unsigned alike -- and the jcc/setcc predicate is chosen
  from the IR types further down, unchanged by the operand width.

  Both sides must be leaf symbols of the SAME TypeKind, and the same IR type.
  Identical types is stronger than necessary and deliberately so: it makes the
  predicate's signedness match by construction rather than by a case analysis of
  mixed-width promotion, which is where this would otherwise get subtle. }
function W1CmpRightInPlace(node, leftNode: Integer; var reg: Integer; var memOff: Integer): Integer;
var idx, lidx: Integer;
begin
  W1CmpRightInPlace := W1CMP_NONE;
  reg := 0; memOff := 0;
  if OptLevel < 3 then Exit;
  if not LeafSymRcxLoadable(node) then Exit;
  idx := IRA[node];
  reg := ResidentRegOf(idx);
  if reg <> 0 then begin W1CmpRightInPlace := W1CMP_REG; Exit; end;
  if not ((Syms[idx].Kind = skLocal) or (Syms[idx].Kind = skParam)) then Exit;
  if TypeSlotSize(Syms[idx].TypeKind) = 8 then
  begin
    memOff := Syms[idx].Offset;
    W1CmpRightInPlace := W1CMP_MEM;
    Exit;
  end;
  if TypeSlotSize(Syms[idx].TypeKind) <> 4 then
    begin W1CmpDecline('size', idx, -1, -1); Exit; end;
  if leftNode < 0 then begin W1CmpDecline('noleft', idx, -1, -1); Exit; end;
  if IRKind[leftNode] <> IR_LOAD_SYM then
    begin W1CmpDecline('leftnotsym', idx, -1, -1); Exit; end;
  lidx := IRA[leftNode];
  if not LeafSymRcxLoadable(leftNode) then
    begin W1CmpDecline('leftnotleaf', idx, -1, -1); Exit; end;
  if Syms[lidx].TypeKind <> Syms[idx].TypeKind then
    begin W1CmpDecline('typekind', idx, -1, -1); Exit; end;
  { NOT also gated on IRTk equality, and the reason is worth stating because the
    guard was there first and looked prudent. Measured with a.w1cmp32: the left
    node's IRTk is frequently 0 -- unset, not different -- so the guard rejected
    on missing metadata rather than on a mismatch, and it rejected exactly the
    for-loop limit compare this arm exists for.

    It is also not load-bearing. The predicate below is computed from IRTk and
    is UNCHANGED by this fold; only the operand width changes. Sign- and
    zero-extension from 32 to 64 bits are both strictly monotonic maps, under
    signed AND unsigned ordering alike (sign-extension sends everything >= 2^31
    above everything < 2^31, preserving unsigned order). Both operands here have
    the same TypeKind, so both are extended by the same map -- therefore the
    32-bit comparison of the low halves agrees with the 64-bit comparison of the
    extended values under EVERY predicate. The fold preserves whatever semantics
    the existing code had, correct or not; it cannot introduce a disagreement.
    That is why identical TypeKind is the real guard and IRTk was noise. }
  memOff := Syms[idx].Offset;
  W1CmpDecline('FIRE32', idx, IRTk[leftNode], IRTk[node]);
  W1CmpRightInPlace := W1CMP_M32;
end;

{ `cmp <left>, <right>` with both operands in registers. Opcode 3B puts the LEFT
  in the reg field and the right in r/m, the same way EmitCmpLeftRcx does — so
  these two agree by construction rather than by coincidence. }
procedure EmitCmpLeftReg(lreg, rreg: Integer);
begin
  EmitAsmX64(['cmp %r64, %r64', lreg, rreg]);
end;

{ `cmp <left>, [rbp+off]` — mod=10 rm=101 is rbp+disp32, so the ModRM base is $85
  and the left register rides the reg field exactly as above. }
procedure EmitCmpLeftMemRbp(lreg, off: Integer);
begin
  EmitAsmX64(['cmp %r64, [rbp+%]', lreg, off]);
end;

{ `cmp <left32>, DWORD PTR [rbp+off]` -- opcode 3B with NO REX.W, so the compare
  is 32-bit and reads only the low half of the left register. REX.R appears only
  to reach r8d..r15d. Sibling of EmitCmpLeftMemRbp; the ModRM byte is identical
  (mod=10 rm=101 is rbp+disp32) and only the REX differs, which is the entire
  point -- dropping W is what makes the operand width 32. }
procedure EmitCmpLeftMemRbp32(lreg, off: Integer);
begin
  EmitAsmX64(['cmp %r32, [rbp+%]', lreg, off]);
end;

{ -O3 W1 slice 10: does the shift arm OPEN with a `cdqe` on the left operand?
  That leading widen is the one place in the binop emitter where a resident
  4-byte read fuses -- `mov rax, rN` + `cdqe` (5 bytes, 2 instructions) is
  `movsxd rax, rNd` (3 bytes, 1). Both the pre-decision that SKIPS the left
  load and the emit site that replaces the cdqe call THIS function, so they
  cannot drift apart: a skip the widen site then failed to honour would leave
  rax never loaded at all, which is a silently wrong value rather than a
  crash. One condition, two readers.
  Deliberately NOT the trailing re-sign in the same arm (that one narrows the
  RESULT, and its `size(node) < 8` is disjoint from this `= 8`), and not
  `shl`, which has no leading widen. }
{ Which LEADING widen does a shift's narrow left operand need?
    0 = none   1 = sign-extend (cdqe)   2 = zero-extend (mov eax, eax)
  Deliberately shaped like aarch64's W1LeadingExtA64, which has answered with
  both flavours since it was written. This side answered only the signed one
  until 2026-08-30, and slice 10 therefore fused only that arm -- see
  feature-opt-o3-fuse-the-resident-read-into-the-zero-extend-too-x86-64 for how
  the asymmetry stayed invisible: the unsigned rows of slice 10's own test are
  controls asserting the fold does NOT claim this site, and a control proving
  "does not fire here" reads identically whether not-firing is right or is a
  missed opportunity. }
function W1LeadingWidenKind(node, left: Integer; op: TTokenKind): Integer;
begin
  W1LeadingWidenKind := 0;
  if TypeSlotSize(IntToTypeKind(IRTk[left])) >= 8 then Exit;
  if op = tkShrLogical then                                   { logical `shr` }
  begin
    if (TypeSlotSize(IntToTypeKind(IRTk[node])) = 8) and
       TypeSigned(IntToTypeKind(IRTk[left])) then
      W1LeadingWidenKind := 1
    else
      W1LeadingWidenKind := 2;
  end
  else if op = tkShr then                                     { C `>>` }
    W1LeadingWidenKind := 1;
end;

{ The signed answer alone, for the three sites that ask exactly that question.
  Kept as its own name rather than inlined at the call sites: `= 1` reads as a
  magic number and this reads as the thing it means. }
function W1LeadingCdqe(node, left: Integer; op: TTokenKind): Boolean;
begin
  W1LeadingCdqe := W1LeadingWidenKind(node, left, op) = 1;
end;

{ -O3 W1 slice 10: can the left operand's load be skipped and carried by the
  widen? Returns its home register, or 0 for "emit the load normally".
  WHY NOT the tempting version -- just DELETE the cdqe. It is provably a no-op
  today, because every write to a 4-byte resident re-normalises the register
  (the residency init and each store emit their own movsxd). That is an
  elision resting on an invariant maintained in another file, whose failure
  mode is a silently wrong value; slice 8 refused the same shape. `movsxd rax,
  rNd` sign-extends the low 32 bits BY CONSTRUCTION and is correct whatever
  the upper half holds, for the same instruction count.
  Exactly-4 is required: a 1- or 2-byte symbol's own load is a movsx from the
  low 8/16 bits, which movsxd is not. }
function W1WidenLeftEligible(node, left: Integer; op: TTokenKind): Integer;
begin
  W1WidenLeftEligible := 0;
  if OptLevel < 3 then Exit;
  { BOTH flavours since 2026-08-30. `mov eax, rNd` zero-extends into the full
    64-bit register by construction, exactly as `mov rax, rN` + `mov eax, eax`
    did in two instructions -- and for the same reason movsxd was chosen over
    deleting the cdqe: it is correct whatever the register's upper half holds,
    so it rests on no invariant maintained in another file. }
  if W1LeadingWidenKind(node, left, op) = 0 then Exit;
  if not LeafSymRcxLoadable(left) then Exit;
  { Exactly-4: a 1- or 2-byte symbol's own load is a movsx/movzx from the low
    8/16 bits, which neither movsxd nor a 32-bit mov reproduces. }
  if TypeSlotSize(Syms[IRA[left]].TypeKind) <> 4 then Exit;
  W1WidenLeftEligible := ResidentRegOf(IRA[left]);
end;

{ mov eax, rNd -- 89 /r with mod=11, reg=N (source), rm=000 (eax). The 32-bit
  destination form zero-extends into rax by construction. REX.R only for r8-r15;
  no REX.W, which is the point. }
procedure EmitMovEaxRegD(reg: Integer);
begin
  EmitAsmX64(['mov eax, %r32', reg]);
end;

{ movsxd rax, rNd -- REX.W[+B] 63 /r with mod=11, reg=000 (rax), rm=N. }
procedure EmitMovsxdRaxReg(reg: Integer);
begin
  EmitAsmX64(['movsxd rax, %r32', reg]);
end;

procedure EmitJccToLabelX64(cc: Integer; lblId: Integer);
{ 0F cc rel32 to an IR label: backward = resolved now, forward = fixup. }
begin
  EmitB($0F); EmitB(cc);
  if LabelPositions[lblId] <> -1 then
    EmitI32(LabelPositions[lblId] - (CodeLen + 4))
  else
  begin
    if LabelFixupCount >= MAX_IR then Error('label fixup overflow');
    LabelFixupPos[LabelFixupCount] := CodeLen;
    LabelFixupTarget[LabelFixupCount] := lblId;
    Inc(LabelFixupCount);
    EmitI32(0);
  end;
end;

function IRIsCompareOp(node: Integer): Boolean;
var op: Integer;
begin
  IRIsCompareOp := False;
  if (node < 0) or (IRKind[node] <> IR_BINOP) then Exit;
  op := IRC[node];
  IRIsCompareOp := (op = Ord(tkEq)) or (op = Ord(tkNeq)) or (op = Ord(tkLt)) or
                   (op = Ord(tkLe)) or (op = Ord(tkGt)) or (op = Ord(tkGe));
end;

{ The condition IR_JUMP_IF_FALSE really branches on. C lowers a loop's back
  edge and `!(a < b)` as `(a < b) == 0`, and a cast to bool as `(...) != 0`,
  around a compare whose own value is already 0 or 1. Peel those layers: `== 0`
  flips the sense (jumpIfTrue), `!= 0` keeps it. The compare left inside then
  fuses into the branch like any other, instead of setcc/movzx/cmp 0/jcc.
  Every user of the IR_JUMP_IF_FALSE operand that mirrors its emission
  (IRStmtFirstEvaluated, CalleeScratchAssign) peels through this same function.
  -O1 and up, like the fusion itself. }
function JifPeel(cond: Integer; var jumpIfTrue: Boolean): Integer;
begin
  jumpIfTrue := False;
  if OptLevel >= 1 then
    while (IRKind[cond] = IR_BINOP) and
          ((IRC[cond] = Ord(tkEq)) or (IRC[cond] = Ord(tkNeq))) and
          (IRB[cond] >= 0) and (IRKind[IRB[cond]] = IR_CONST_INT) and
          (IRIVal[IRB[cond]] = 0) and IRIsCompareOp(IRA[cond]) and
          not TypeIsInt128(IntToTypeKind(IRTk[IRB[cond]])) do
    begin
      if IRC[cond] = Ord(tkEq) then jumpIfTrue := not jumpIfTrue;
      cond := IRA[cond];
    end;
  JifPeel := cond;
end;

function CmpFusible(node: Integer): Boolean;
var opTk: Integer; lt, rt: TTypeKind;
begin
  CmpFusible := False;
  opTk := IRC[node];
  if not ((opTk = Ord(tkEq)) or (opTk = Ord(tkNeq)) or (opTk = Ord(tkLt)) or
          (opTk = Ord(tkLe)) or (opTk = Ord(tkGt)) or (opTk = Ord(tkGe))) then Exit;
  lt := IntToTypeKind(IRTk[IRA[node]]);
  rt := IntToTypeKind(IRTk[IRB[node]]);
  if TypeIsFloat(lt) or TypeIsFloat(rt) then Exit;
  { TypeIsFrozenString, not `= tyString`. The bare equality was complete while
    tyString was the only inline string kind; under -dPXX_SHORTSTRING a
    tyShortString operand passed this exclusion and got FUSED into a scalar
    `cmp` + `setcc`, so `r.f = r.g` compared the two field ADDRESSES as integers
    and answered FALSE for two identical strings. -O0 was correct and -O1/-O2
    were not, which is the tell that an OPTIMISER predicate and not the compare
    arm was the one that had not been widened.
    bug-a-comparing-a-frozen-record-field-to-a-literal-crashes-or-answers-false }
  if (lt = tyAnsiString) or TypeIsFrozenString(lt) or
     (rt = tyAnsiString) or TypeIsFrozenString(rt) then Exit;
  if (lt = tyVariant) or (rt = tyVariant) then Exit;
  { a 128-bit compare needs both halves (ir_codegen_i128.inc) }
  if TypeIsInt128(lt) or TypeIsInt128(rt) then Exit;
  if CProgramMode and ((lt = tyExtended) or (rt = tyExtended)) then Exit;   { ir_codegen_x80.inc }
  CmpFusible := True;
end;

procedure EmitObjBlobBody(const procName: AnsiString);
{ Body of an object retain/release blob: preserve every caller-clobbered GP
  reg, rdi := rax (the object), call the named Pascal proc, restore, ret. }
var procIdx: Integer;
begin
  EmitAsmX64(['push rax', 'push rcx', 'push rdx', 'push rsi', 'push rdi']);
  EmitAsmX64([
    'push r8',
    'push r9',
    'push r10',
    'push r11']);
  EmitAsmX64(['mov rdi, rax']);
  procIdx := FindProc(procName);
  if procIdx < 0 then Error('compiler error: ' + procName + ' not registered before EmitAnsiStringRuntime');
  ObjBlobBodyEmitting := True;                     { EmitCallProc: call it directly }
  EmitCallProc(procIdx);
  ObjBlobBodyEmitting := False;
  EmitAsmX64([
    'pop r11',
    'pop r10',
    'pop r9',
    'pop r8']);
  EmitAsmX64(['pop rdi', 'pop rsi', 'pop rdx', 'pop rcx', 'pop rax', 'ret']);
end;

{ The COMMON case of an object retain or release, in front of the wrapper:
  a live, plainly-headered object whose count does not reach zero. That is a
  range check, a magic compare and one (lock) inc/dec -- the wrapper spent nine
  pushes, nine pops and a call into PXXObjRetain/PXXObjRelease to do the same,
  and the pair was ~10% of both TSP and lekkerzeilen.

  The checks are PXXObjRetain's own, in its order: nil and a misaligned
  pointer are not ours and end here, as the Pascal routine Exits; anything
  else it would look at more closely -- outside [HeapLow+24, HeapHigh), or a
  magic that is none of the four (a poisoned block) -- falls into the full wrapper below, unchanged. A release that takes the count
  to ZERO puts it back and falls through too: this thread held the last
  reference, so nothing can touch the block in between, and the Pascal routine
  then does the decrement, the finaliser and the free exactly as before.

  Off under -dPXX_OBJTRACE and -dPXX_HEAP_DEBUG, whose instrumentation lives in
  the Pascal routines, and when builtinheap's bounds cannot be found. }
procedure EmitObjRefFastPath(isRelease: Boolean);
begin
  if PasDefineExists('PXX_OBJTRACE') or PasDefineExists('PXX_HEAP_DEBUG') then Exit;
  if ObjFastN > High(ObjFastStart) then Exit;
  ObjFastStart[ObjFastN] := CodeLen;
  EmitAsmX64(['test rax, rax']);
  AsmScopeBegin;
  EmitAsmX64(['jz short done']);
  EmitAsmX64(['test al, 7']);
  EmitAsmX64(['jnz short done']);
  { HeapHigh and HeapLow: placeholder offsets, see PatchObjRefFastPaths }
  EmitAsmX64(['cmp rax, [@glob]', 0]);
  ObjFastFixIdx[ObjFastFixN] := GlobFixCount - 1;
  ObjFastFixIsHi[ObjFastFixN] := True;
  Inc(ObjFastFixN);
  EmitAsmX64(['jge short slow']);
  EmitAsmX64(['lea rax, [rax-24]']);
  EmitAsmX64(['cmp rax, [@glob]', 0]);
  ObjFastFixIdx[ObjFastFixN] := GlobFixCount - 1;
  ObjFastFixIsHi[ObjFastFixN] := False;
  Inc(ObjFastFixN);
  EmitAsmX64(['lea rax, [rax+24]']);               { lea leaves the flags }
  EmitAsmX64(['jl short slow']);
  { All four magics: PXXObjRetain increments each of them the same way, and a
    release that does not reach zero is the same decrement. RAW/RAW2/DONE
    differ only in what PXXObjRelease's finaliser does at zero, which stays on
    the slow path. Measured on lekkerzeilen, where the slow path was the hottest
    stub bucket. }
  EmitAsmX64(['cmp qword [rax-8], 0x505942F1']);  { PXX_OBJ_MAGIC }
  EmitAsmX64(['jz short hit']);
  EmitAsmX64(['cmp qword [rax-8], 0x505942F9']);  { PXX_OBJ_MAGIC_RAW }
  EmitAsmX64(['jz short hit']);
  EmitAsmX64(['cmp qword [rax-8], 0x505942E1']);  { PXX_OBJ_MAGIC_RAW2 }
  EmitAsmX64(['jz short hit']);
  EmitAsmX64(['cmp qword [rax-8], 0x505942D1']);  { PXX_OBJ_MAGIC_DONE }
  EmitAsmX64(['jnz short slow']);
  EmitAsmX64(['hit:']);
  if not isRelease then
  begin
    if ThreadSafeMode then EmitAsmX64(['lock inc qword [rax-16]'])
    else EmitAsmX64(['inc qword [rax-16]']);
    EmitAsmX64(['done:']);   { one arm or the other defines it }
    EmitAsmX64(['ret']);
  end
  else
  begin
    if ThreadSafeMode then EmitAsmX64(['lock dec qword [rax-16]'])
    else EmitAsmX64(['dec qword [rax-16]']);
    EmitAsmX64(['jz short last']);
    EmitAsmX64(['done:']);   { one arm or the other defines it }
    EmitAsmX64(['ret']); { ret: still live }
    EmitAsmX64(['last:']);
    { the last reference: undo, and let PXXObjRelease finalise and free }
    if ThreadSafeMode then EmitAsmX64(['lock inc qword [rax-16]'])
    else EmitAsmX64(['inc qword [rax-16]']);
  end;
  EmitAsmX64(['slow:']);
  AsmScopeEnd;
  ObjFastSlow[ObjFastN] := CodeLen;
  Inc(ObjFastN);
end;

{ Fill in the HeapLow/HeapHigh references EmitObjRefFastPath left as
  placeholders -- builtinheap is parsed after the blobs are emitted. Before DCE,
  which renumbers GlobFix. A plain scan: by now the unit's scope is closed and
  its implementation globals are off the hash chains. If the unit is not in the
  program the fast paths are turned into a jump to their slow path, so the
  placeholders are never executed. }
procedure PatchObjRefFastPaths;
var i, heapUnit, loIdx, hiIdx, rel: Integer;
begin
  if ObjFastN = 0 then Exit;
  heapUnit := InternStr('builtinheap');
  loIdx := -1; hiIdx := -1;
  for i := 0 to SymCount - 1 do
    if (Syms[i].Kind = skGlobal) and (SymUnitIdx[i] = heapUnit) then
    begin
      if Syms[i].Name = 'HeapLow' then loIdx := i
      else if Syms[i].Name = 'HeapHigh' then hiIdx := i;
    end;
  if (loIdx >= 0) and (hiIdx >= 0) then
  begin
    for i := 0 to ObjFastFixN - 1 do
      if ObjFastFixIsHi[i] then GlobFix[ObjFastFixIdx[i]].BSSoff := Syms[hiIdx].Offset
      else GlobFix[ObjFastFixIdx[i]].BSSoff := Syms[loIdx].Offset;
  end
  else
    for i := 0 to ObjFastN - 1 do
    begin
      rel := ObjFastSlow[i] - (ObjFastStart[i] + 2);
      Code[ObjFastStart[i]] := $EB;                { jmp short slow }
      Code[ObjFastStart[i] + 1] := Byte(rel and $FF);
    end;
end;

procedure EmitAnsiStringRuntime;
var
    pConcatNil, pConcatDone, pFail, pLfDone: Integer;
begin
  AsmScopeBegin;
  EmitAnsiStrFromLiteral;

  { Retain blob. The nil test and the MSTR_STATIC_RC guard are decided BEFORE
    the heap lock is acquired, because neither of them needs it and both of
    them end in doing nothing.

    That ordering is the whole point rather than a tidy-up. Under --threadsafe
    EmitAcquireHeapLock is a `lock xchg` on ONE global word, so twelve workers
    copying the same shared literal handle serialise on that word even though
    every one of them is about to discover it has nothing to do. Measured on
    bug-a-a-shared-ansistring-handle-in-a-parallel-loop-is-11x-slower.

    Reading [rax-16] outside the lock is sound for the ONE thing it decides,
    and this is the same argument PXXStrIncRef already makes for its own
    lock-free read of the same word: a saturated block's count is immutable, and
    a real block cannot reach 2^30, so the comparison cannot change its answer
    under us. A real block then takes the lock and does the increment under it
    exactly as before. }
  AnsiStrRetainAddr := CodeLen;
  { ONLY under --threadsafe, and that condition is doing real work rather than
    being cautious. The tests below duplicate the ones inside
    EmitAnsiStrRetainLocked — which has to keep its own copy for its two
    SetLength callers — so they buy something only when there is a lock to be
    skipped. With ThreadSafeMode off, EmitAcquireHeapLock emits nothing, the
    duplicate would be pure cost on the default build, and emitting it anyway
    measured as a possible ~1.5% self-compile regression against a ~1.2% noise
    floor: not resolvable, and not worth carrying to find out. Gated, the
    DEFAULT build is byte-identical to before this change. }
  if ThreadSafeMode then
  begin
    { NO HEAP LOCK ON THIS PATH AT ALL. A retain never frees and never touches
      allocator state -- it is one read-modify-write on one word -- so `lock
      inc` is the whole of what it needs, and taking a GLOBAL spinlock to
      perform an operation the CPU already makes atomic is what serialised
      twelve workers behind one lock word.

      Hoisting the nil/static tests above the lock fixed the shared-LITERAL
      case because those blocks exit before the acquire; a shared HEAP handle
      has nothing to exit on and still queued. That is the residual this
      removes (bug-a-a-shared-ansistring-handle-in-a-parallel-loop-is-11x-slower).

      WHAT THE LOCK WAS ACTUALLY BUYING, checked rather than assumed: only
      mutual exclusion between refcount writers, because it never covered the
      refcount READERS. PXXStrUnique's COW decision (`rc := PWord(oldHandle -
      16)^; if rc <= 1`, builtinheap.pas:3371) is a plain unlocked load.
      So the lock was not serialising rc against COW before this change
      and does not stop doing so after it. Every writer becoming atomic is
      therefore a strict improvement over a lock that half the participants
      never took. }
    EmitAsmX64(['test rax, rax']);
    EmitAsmX64(['jz short done']);
    EmitAsmX64(['cmp qword [rax-16], %', MSTR_STATIC_RC]);
    EmitAsmX64(['jae short done']);
    EmitAsmX64(['lock inc qword [rax-16]']);
    EmitAsmX64(['done:']);
  end
  else
    { Unchanged, and byte-identical: with ThreadSafeMode off both lock helpers
      emitted nothing, so the old three-call sequence WAS this one call. }
    EmitAnsiStrRetainLocked;
  EmitAsmX64(['ret']);

  { Release blob: the FAST path (nil, or a refcount that stays above zero) does
    no register traffic at all. It used to unconditionally push rax/rcx/rdx/
    rsi/rdi and pop them again -- ten stack operations to guard a decrement --
    and four of those five were saved a SECOND time by EmitHeapFreeLocked on
    the only path that can clobber them. A sampling profile of the compiler
    compiling a one-line NilPy file put ~11% of the whole run on those pushes
    and pops; the retain blob two lines up was already written this way.

    So: only rax is saved, and only across the free. Nothing on the fast path
    touches a caller register (`test` and `dec` write flags, which the old form
    did not restore either), and EmitHeapFreeLocked already preserves rsi/rdi/
    rcx/rdx/r8-r11 around the call itself. Both lock helpers preserve rax, so
    the lock still spans the whole body exactly as before. }
  { Nil and saturated-static are decided BEFORE the lock, for the reason given
    on the retain blob above: neither needs it, both end in doing nothing, and
    taking a global `lock xchg` to discover that is what made a shared literal
    handle 11x slower under `parallel for`.

    NOTE THE TWO DIFFERENT LANDING SITES BELOW. `pRelNil` and `pRelStatic` never
    acquired the lock, so they must jump PAST EmitReleaseHeapLock; `pRelLive`
    is inside the critical section and must jump to just BEFORE it. Collapsing
    them onto one label would either release a lock never taken or leak one. }
  AnsiStrReleaseAddr := CodeLen;
  EmitAsmX64(['test rax, rax']);
  EmitAsmX64(['jz short done_unlocked']);
  { Saturated static literal: no write, and no free to consider. Same guard as
    PXXStrDecRef, which every OTHER backend reaches and this blob used to
    bypass — see the retain blob above for why the WRITE is what matters. }
  EmitAsmX64(['cmp qword [rax-16], %', MSTR_STATIC_RC]);
  EmitAsmX64(['jae short done_unlocked']);
  { THE DECREMENT RUNS UNLOCKED. It is already a `lock dec` under
    --threadsafe, so the spinlock was serialising an operation the CPU had
    made atomic -- pure contention for every release that does NOT free, which
    is every release but the last. The lock now covers only the free, which is
    the only part that touches allocator state.

    Safe because rc reaching zero means this thread holds the LAST reference:
    no other thread can be inside a retain or a release of this block, so
    nothing can resurrect it between the decrement and the acquire. That is the
    ordinary atomic-refcount discipline, and it is why the acquire can sit
    after the branch rather than before it.

    This also collapses the three landing sites the old shape needed. Every
    exit below is now OUTSIDE the critical section, so nil, saturated-static
    and still-live all jump to the same place, and the note that used to warn
    about releasing a lock never taken no longer has a case to describe. }
  if ThreadSafeMode then EmitAsmX64(['lock dec qword [rax-16]'])
  else EmitAsmX64(['dec qword [rax-16]']);
  EmitAsmX64(['jnz short done_unlocked']);      { jnz done — lock never taken }
  EmitAcquireHeapLock;
  { the refcount is at [rax-16] but the BLOCK BASE is 24 back — the kind word
    sits below the refcount (devdocs/dev/managed-block-header.md). }
  EmitAsmX64(['push rax']);
  EmitAsmX64(['sub rax, 24']);
  EmitHeapFreeLocked;
  EmitAsmX64(['pop rax']);
  EmitReleaseHeapLock;
  EmitAsmX64(['done_unlocked:']);                             { never took it }
                            { never took it }
                              { never took it either, now }
  EmitAsmX64(['ret']);

  { Object retain/release blobs (feature-nilpy-object-reclamation): thin
    reg-preserving wrappers over the Pascal PXXObjRetain/PXXObjRelease, which
    carry the population-tag guard (so unheadered Pascal instances no-op) and
    the recursive finalizer hook. rax = object pointer (nil ok). The wrapper
    saves ALL caller-clobbered GP regs because the callee is arbitrary compiled
    Pascal (the finalizer can run container teardown). }
  ObjRetainBlobAddr := CodeLen;
  EmitObjRefFastPath(False);
  EmitObjBlobBody('PXXObjRetain');
  ObjReleaseBlobAddr := CodeLen;
  EmitObjRefFastPath(True);
  EmitObjBlobBody('PXXObjRelease');

  { The same wrapper shape over the INTERFACE pair. A boxed interface
    (VT_INTF_TAG) is refcounted through `_Release` in the IMT, NOT through the
    heap-block protocol the object blobs use -- and PXXObjRelease would be a
    SILENT no-op on one, because a manual-lifetime Pascal instance fails the
    [p-8] population guard. Same argument shape (rax = the instance), so the
    same wrapper serves. bug-p-a-variant-cannot-hold-an-interface }
  IntfRetainBlobAddr := CodeLen;
  EmitObjBlobBody('PXXIntfAddRefAny');
  IntfReleaseBlobAddr := CodeLen;
  EmitObjBlobBody('PXXIntfReleaseAny');

  AnsiStrUniqueAddr := CodeLen;
  EmitAsmX64(['push rbx', 'push rcx', 'push rdx', 'push rsi', 'push rdi']);

  EmitAsmX64([
    'mov rbx, rax',   { rbx = variable address }
    'mov rdi, [rbx]', { rdi = string pointer }
    'test rdi, rdi'
  ]);
  EmitAsmX64(['jz short done_nil']);

  EmitAsmX64([
    'mov rcx, [rdi-16]', { rcx = refcount }
    'cmp rcx, 1'
  ]);
  EmitAsmX64(['jbe short done_keep']);

  { Clone path }
  EmitAsmX64([
    'mov rsi, [rdi-8]', { rsi = length }
    'mov rdx, rsi',
    'mov rsi, rdi',
    'mov rdi, rdx'
  ]);
  IREmitCodeCall(AnsiStrFromLiteralAddr);          { rax = new string pointer }

  EmitAsmX64(['push rax', 'mov rax, rsi']);        { push new string; rax = old string }
  IREmitCodeCall(AnsiStrReleaseAddr);
  EmitAsmX64(['pop rax']);                         { pop rax (new string) }

  EmitAsmX64(['mov [rbx], rax']);
  { Now rax contains the new string pointer }
  EmitAsmX64(['jmp short done2']);

  { done_nil path }
  EmitAsmX64(['done_nil:']);
  EmitAsmX64(['xor eax, eax']);
  EmitAsmX64(['jmp short done2']);

  { done_keep path }
  EmitAsmX64(['done_keep:']);
  EmitAsmX64(['mov rax, rdi']);

  { done }
  EmitAsmX64(['done2:']);
  { FORGET the cached ASCII answer, exactly as the Pascal PXXStrUnique does at
    both of its exits. The caller is about to WRITE bytes through the handle we
    are returning, so a stamped answer stops being true — and the clone path is
    no better, because AnsiStrFromLiteral stamps the flag from the OLD bytes.

    PXXStrUnique's own comment calls itself "the single choke point for byte
    mutation, which is what makes the cache sound". It is that on i386 / arm32 /
    aarch64 / riscv32 / xtensa, which all `FindProc('PXXStrUnique')`. It was
    never that on x86-64, which reaches this hand-emitted blob instead and for
    two months returned a writable buffer still advertising the old verdict. So
    `s := 'abc'; s[1] := Chr(200)` left the block claiming ASCII, and NilPy then
    indexed a multi-byte string at BYTE offsets and answered a broken character
    (regression-test-core-test-nilpy-str-ascii-cache).

    rax is the handle at every exit including done_nil, where it is 0 — hence
    the test. Meta is at [handle-24] (PXX_HDR_META = 0 from the block base, and
    PXX_HDR_SIZE = 24); PXX_ASCII_CACHE_BITS clears ASCII and ASCII_KNOWN
    and, being sign-extended, leaves the reserved upper half alone. }
  EmitAsmX64(['test rax, rax']);
  EmitAsmX64(['jz short skip']);
  EmitB($48); EmitB($81); EmitB($60); EmitB($E8); { and qword [rax-24], imm32 }
  EmitI32(not PXX_ASCII_CACHE_BITS);
  EmitAsmX64(['skip:']);
  EmitAsmX64(['pop rdi', 'pop rsi', 'pop rdx', 'pop rcx', 'pop rbx', 'ret']);

  { rsi/lhs data, rdi/lhs length, rdx/rhs data, rcx/rhs length -> rax/string }
  { Shim → PXXStrConcat(lenA, srcA, srcB, lenB). Caller already placed the
    args in rdi/rsi/rdx/rcx (the internal call convention's first four), so
    the body just saves scratch, takes the heap lock, and delegates. }
  AnsiStrConcatAddr := CodeLen;
  EmitAsmX64([
    'push rbx', 'push rcx', 'push rdx', 'push rsi', 'push rdi',
    'push r8', 'push r9', 'push r10', 'push r11'
  ]);

  EmitAcquireHeapLock;
  pConcatNil := FindProc('PXXStrConcat');
  if pConcatNil < 0 then Error('compiler error: PXXStrConcat helper not found in builtin unit');
  EmitCallProc(pConcatNil);  { rax = result data pointer (or nil) }
  EmitReleaseHeapLock;

  EmitAsmX64([
    'pop r11', 'pop r10', 'pop r9', 'pop r8',
    'pop rdi', 'pop rsi', 'pop rdx', 'pop rcx', 'pop rbx',
    'ret'
  ]);

  { rdi/slot address, rsi/rhs data, rdx/rhs length -> appended in place.
    Shim → PXXStrAppend(strSlot, srcB, lenB). The append REPLACES the concat
    for `s := s + x` where the destination IS the left operand: the runtime
    grows the block with spare capacity and writes into it, so an accumulation
    loop is amortised O(1) per append instead of copying the whole
    accumulation every time. Locking mirrors the concat shim — the inner
    PXXAlloc needs the heap lock. }
  AnsiStrAppendAddr := CodeLen;
  EmitAsmX64([
    'push rbx', 'push rcx', 'push rdx', 'push rsi', 'push rdi',
    'push r8', 'push r9', 'push r10', 'push r11'
  ]);
  EmitAcquireHeapLock;
  pConcatNil := FindProc('PXXStrAppend');
  if pConcatNil < 0 then Error('compiler error: PXXStrAppend helper not found in builtin unit');
  EmitCallProc(pConcatNil);
  EmitReleaseHeapLock;
  EmitAsmX64([
    'pop r11', 'pop r10', 'pop r9', 'pop r8',
    'pop rdi', 'pop rsi', 'pop rdx', 'pop rcx', 'pop rbx',
    'ret'
  ]);

  { rdi/dest variant slot, rsi/right variant slot -> rax = 1 if appended.
    Shim → PXXVarStrAppend(dest, right). Answers 0 for anything that is not
    string-into-string or char-into-string, and the caller then runs the
    ordinary PXXVarBinOp path — so this adds a fast case and changes no
    semantics. Locking as for the concat shim. }
  VarStrAppendAddr := CodeLen;
  EmitAsmX64([
    'push rbx', 'push rcx', 'push rdx', 'push rsi', 'push rdi',
    'push r8', 'push r9', 'push r10', 'push r11'
  ]);
  EmitAcquireHeapLock;
  pConcatNil := FindProc('PXXVarStrAppend');
  if pConcatNil < 0 then Error('compiler error: PXXVarStrAppend helper not found in builtin unit');
  EmitCallProc(pConcatNil);
  EmitReleaseHeapLock;
  EmitAsmX64([
    'pop r11', 'pop r10', 'pop r9', 'pop r8',
    'pop rdi', 'pop rsi', 'pop rdx', 'pop rcx', 'pop rbx',
    'ret'
  ]);

  { Shim → PXXStrLoadFile(path). Caller passes the path data pointer in rdi
    (param 0). Save scratch, take the heap lock for the inner PXXAlloc, call. }
  AnsiStrLoadFileAddr := CodeLen;
  EmitAsmX64([
    'push rbx', 'push rcx', 'push rdx', 'push rsi', 'push rdi',
    'push r8', 'push r9', 'push r10', 'push r11'
  ]);

  EmitAcquireHeapLock;
  pFail := FindProc('PXXStrLoadFile');
  if pFail < 0 then Error('compiler error: PXXStrLoadFile helper not found in builtin unit');
  EmitCallProc(pFail);    { rax = managed string pointer (or nil) }
  EmitReleaseHeapLock;

  EmitAsmX64([
    'pop r11', 'pop r10', 'pop r9', 'pop r8',
    'pop rdi', 'pop rsi', 'pop rdx', 'pop rcx', 'pop rbx',
    'ret'
  ]);

  { Last: the variant clear/retain blobs call AnsiStrRelease/Retain and the
    object blobs, whose addresses are set above. See EmitVariantBlobs. }
  EmitVariantBlobs;
  AsmScopeEnd;
end;

procedure EmitLoadManagedHandleRdi(symIdx: Integer);
{ Load a managed-string variable's handle (data pointer) into rdi. }
begin
  if Syms[symIdx].Kind = skGlobal then
    EmitAsmX64(['mov rdi, [@glob]', Syms[symIdx].Offset])
  else
  begin
    EmitAsmX64(['mov rdi, [rbp+%]', Syms[symIdx].Offset]);
    if (Syms[symIdx].Kind = skParam) and Syms[symIdx].IsRef then
      EmitAsmX64(['mov rdi, [rdi]']);
  end;
end;

procedure EmitPublishManagedString(dstIdx: Integer);
{ rax = a fresh managed string (refcount already 1). Publish it into the dst
  variable, releasing dst's old handle. Handles global, local, and IsRef-param
  destinations (the IsRef case derefs the slot to reach the caller's handle). }
begin
  EmitAsmX64(['push rax']);                         { push rax (new) }
  if (Syms[dstIdx].Kind = skParam) and Syms[dstIdx].IsRef then
  begin
    EmitAsmX64([
      'mov rcx, [rbp+%]', Syms[dstIdx].Offset,       { rcx = caller slot addr }
      'mov rax, [rcx]',                              { old }
      'push rax',
      'mov rax, [rsp+8]',                             { new }
      'mov [rcx], rax',
      'pop rax'                                       { old }
    ]);
    IREmitCodeCall(AnsiStrReleaseAddr);
    EmitAsmX64(['pop rax']);                          { new (discard) }
  end
  else
  begin
    if Syms[dstIdx].Kind = skGlobal then
      EmitAsmX64(['mov rax, [@glob]', Syms[dstIdx].Offset])   { old }
    else
      EmitAsmX64(['mov rax, [rbp+%]', Syms[dstIdx].Offset]); { old }
    EmitAsmX64(['push rax', 'mov rax, [rsp+8]']);      { push old; rax = new }
    if Syms[dstIdx].Kind = skGlobal then
      EmitAsmX64(['mov [@glob], rax', Syms[dstIdx].Offset])
    else
      EmitAsmX64(['mov [rbp+%], rax', Syms[dstIdx].Offset]); { new }
    EmitAsmX64(['pop rax']);                           { old }
    IREmitCodeCall(AnsiStrReleaseAddr);
    EmitAsmX64(['pop rax']);                           { new (discard) }
  end;
end;

procedure EmitLoadFileManaged(pathIdx, dstIdx: Integer);
{ Managed LoadFile: load the file via AnsiStrLoadFile, then publish the new
  managed string into dst (releasing dst's old handle). }
begin
  EmitLoadManagedHandleRdi(pathIdx);
  IREmitCodeCall(AnsiStrLoadFileAddr);             { rax = new managed string }
  EmitPublishManagedString(dstIdx);
end;

{ LoadFile into a destination that is an ARRAY ELEMENT or a RECORD FIELD rather
  than a plain variable — `LoadFile(path, CPrepInclude[depth])`.

  EmitPublishManagedString above takes a SYMBOL index, so it can reach a global,
  a local or an IsRef param and nothing else. That was the whole of the
  restriction behind `LoadFile expects string variables in IR codegen`: an
  ordinary `procedure F(var s: AnsiString)` accepts `arr[1]` and always has, so
  the language was never the limit — only this intrinsic's destination shapes
  were. IR_INDEX and IR_FIELD both yield the ADDRESS of the handle slot (the
  same property the Length arm at ~8424 already relies on), so publishing to an
  address is all that is missing.

  Left as its own procedure rather than folded into EmitPublishManagedString:
  that routine is on the shared managed-string publish path, and this is one
  intrinsic's lowering.

  NOTE the evaluation order — the destination's address is computed BEFORE the
  path is loaded, because the address has to survive the call to AnsiStrLoadFile
  and the stack is the only place it can wait. Both existing arms load the path
  first. No caller today has a destination whose index expression has side
  effects; a future one that does would see them in the other order.
  bug-a-c-preprocessor-include-buffers-are-sixteen-globals-not-an-array }
procedure EmitLoadFileManagedAt(pathIdx, dstNode: Integer);
begin
  IREmitNode(dstNode);                { rax = address of the handle slot }
  EmitAsmX64(['push rax']);           { it must outlive the call below }
  EmitLoadManagedHandleRdi(pathIdx);
  IREmitCodeCall(AnsiStrLoadFileAddr);              { rax = new managed string }
  EmitAsmX64([
    'pop rcx',                        { rcx = the slot address, again }
    'push rax',                       { new }
    'mov rax, [rcx]',                 { old }
    'push rax',
    'mov rax, [rsp+8]',               { new }
    'mov [rcx], rax',
    'pop rax'                         { old }
  ]);
  IREmitCodeCall(AnsiStrReleaseAddr);
  EmitAsmX64(['pop rax']);            { new (discard) }
end;

procedure EmitArgvToStringManaged(dstIdx: Integer);
{ On entry rax = argv index. Build a managed string from argv[index] (a C
  string) and publish it into dst (releasing dst's old handle). Managed
  counterpart of EmitArgvToString. }
begin
  AsmScopeBegin;
  { Bounds check: out-of-range index (>= argc, or negative) publishes nil (empty
    string) instead of dereferencing a bad argv slot. argc is at [initial_rsp]. }
  EmitAsmX64([
    'mov rcx, [@glob]', BSS_INITIAL_RSP,   { mov rcx, [initial_rsp] }
    'mov rcx, [rcx]',                    { rcx = argc }
    'cmp rax, rcx'
  ]);
  EmitAsmX64(['jb short in_range']);
  EmitAsmX64(['xor rax, rax']);                     { nil handle }
  EmitPublishManagedString(dstIdx);                  { dst := '' }
  EmitAsmX64(['jmp short done']);
  EmitAsmX64(['in_range:']);
  EmitAsmX64([
    'shl rax, 3',
    'mov rcx, [@glob]', BSS_INITIAL_RSP,
    'add rcx, 8',
    'add rax, rcx',
    'mov rax, [rax]',   { argv[index] }
    'mov rsi, rax'       { src }
  ]);
  { strlen(rsi) -> rcx. NOT mechanically portable: the inline loop below uses
    [rsi+rcx] (SIB base+index register addressing, a form EmitAsmX64's memory
    operand grammar doesn't support -- [base+disp]/[base+%] only) and hardcoded
    (non-Patch-tracked) short jump deltas whose values depend on the loop
    body's exact byte length, so it must stay raw EmitB unchanged. }
  EmitAsmX64(['xor rcx, rcx']);
  EmitAsmX64([
  '.scan:',
    'cmp byte [rsi+rcx], 0',
    'je short .found',
    'inc rcx',
    'jmp short .scan',
  '.found:']);
  EmitAsmX64(['mov rdi, rcx']);                     { length }
  IREmitCodeCall(AnsiStrFromLiteralAddr);           { rax = new managed string }
  EmitPublishManagedString(dstIdx);
  EmitAsmX64(['done:']);
  AsmScopeEnd;
end;

procedure EmitVariantClearBody(zeroSlot: Boolean);
{ rax = address of a 16-byte variant slot. Release a managed payload and, when
  zeroSlot, reset the slot to VT_EMPTY. Preserves the slot address in rax. The
  jne target is patched manually (not via EmitAsmX64's `.label` form) because it
  jumps past IREmitCodeCall -- see EmitDynArrayReleaseLocked.

  zeroSlot=False is the ASSIGNMENT half — the Pascal twin is
  PXXVarReleasePayload (builtinheap.pas), whose header carries the full note.
  In short: a variant-to-variant store is retain(src) / release(dest) / copy 16
  bytes, and zeroing dest when dest IS src wiped the bytes the copy was about to
  read, so `v := v` came back Empty. The zeroing was never wanted here — the
  copy overwrites those bytes on the next instruction.
  bug-a-a-variant-assigned-to-itself-becomes-empty }
begin
  AsmScopeBegin;
  { Every tag below VT_STRING (empty, null, the numbers, boolean) owns nothing,
    and they are nearly every slot this blob sees: a NilPy method's scope exit
    clears every variant temp it has, most still empty because only one path
    ran -- ~95 of them in lekkerzeilen's TiledGrid.at. One unsigned compare
    sends those straight to the zeroing instead of down the whole tag chain. }
  EmitAsmX64(['cmp qword [rax], %', VT_STRING]);
  EmitAsmX64(['jb fast']);
  { Managed payload = VT_STRING, or ANY tag in the promotable-int block: a promo
    too large for the inline tier rides in a variant as a managed AnsiString of
    its decimal. Without this arm every such variant LEAKED. The block is
    contiguous so this stays a range test in six hand-written emitters. }
  EmitAsmX64(['push rax', 'mov rcx, [rax]', 'cmp rcx, %', VT_STRING]);
  EmitAsmX64(['jz release']);
  { VT_OBJECT / VT_BOUNDMETHOD: a refcounted object block shares the string
    header protocol exactly (rc at [p-16], free base = p-16), so the SAME
    release blob serves — guarded by the [p-8] population tag so a
    manual-lifetime Pascal instance in a variant is left alone
    (feature-nilpy-object-reclamation slice 2). }
  { The object tags are a RANGE (VT_OBJ_FIRST..VT_OBJ_LAST), not four equality
    tests — see defs.inc for why one list beats four. Tags above the range
    (classref / callable / builtin-type) fall through to the promo test and out,
    which is exactly what they need: none of them owns a heap block. }
  EmitAsmX64(['cmp rcx, %', VT_OBJ_FIRST]);
  EmitAsmX64(['jl notobj']);
  EmitAsmX64(['cmp rcx, %', VT_OBJ_LAST]);
  EmitAsmX64(['jle objchk']);
  EmitAsmX64(['notobj:']);                 { notobj: }
  { A BOXED INTERFACE gets its OWN equality test rather than an extension of the
    range above: widening the range would route it to PXXObjRelease/Retain,
    which no-op on a manual-lifetime instance, so the refcount would simply
    never move -- no crash, no wrong value, only RSS. See VT_INTF_TAG in
    defs.inc; it is refcounted through _Release/_AddRef in the IMT. }
  EmitAsmX64(['cmp rcx, %', VT_INTF_TAG]);
  EmitAsmX64(['jz intf']);
  EmitAsmX64(['cmp rcx, %', VT_PROMO_BASE]);
  EmitAsmX64(['jl done']);
  EmitAsmX64(['cmp rcx, %', VT_PROMO_LAST]);
  EmitAsmX64(['jg done']);
  EmitAsmX64(['release:']);
  EmitAsmX64(['mov rax, [rax+8]']);
  IREmitCodeCall(AnsiStrReleaseAddr);
  EmitAsmX64(['jmp done']);
  { objchk: release via the object blob — the Pascal callee carries the nil
    check, the population-tag guard AND the recursive finalizer hook }
  EmitAsmX64(['objchk:']);
  EmitAsmX64(['mov rax, [rax+8]']);
  IREmitCodeCall(ObjReleaseBlobAddr);
  EmitAsmX64(['jmp done']);
  EmitAsmX64(['intf:']);                 { intf: }
  EmitAsmX64(['mov rax, [rax+8]']);
  IREmitCodeCall(IntfReleaseBlobAddr);
  EmitAsmX64(['done:']);
  EmitAsmX64(['pop rax']);
  EmitAsmX64(['fast:']);                 { fast: rax untouched }
  if zeroSlot then
    EmitAsmX64([
      'mov qword [rax], %', VT_EMPTY,
      'mov qword [rax+8], 0'
    ]);
  AsmScopeEnd;
end;

{ "is this indexed base a managed string, so an lvalue write to it needs
  copy-on-write" — the ONE spelling of that rule. It was spelled independently
  in all SEVEN backends, and the duplication had already gone wrong in the way
  duplication does: six spelled the stride test `(elemSize = 1)`, aarch64
  spelled it `(Integer(IRIVal[node]) = 1)` because it never hoisted the local,
  so a grep for the common spelling returned SIX files and silently omitted the
  seventh. A miss under a filter and a real absence look identical.

  The copies had also drifted on SUBSTANCE, not only on spelling: this arm (the
  x86-64 one) tested `symIdx >= 0` before reading `Syms[symIdx]`, and the other
  six indexed `Syms[IRA[left]]` with no such guard. The guard is kept here, so
  unifying can only ever remove a read of `Syms[-1]`, never add one — it is the
  strictly safer of the two forms, which is what makes this a safe merge rather
  than a vote.

  Stride 8 is excluded on purpose: that is an `array of AnsiString`, whose IRTk
  is tyAnsiString because the ELEMENT is a string, not the base. Strides 1 and 2
  are the byte string and the UTF-16 string, and both need COW.
  refactor-a-the-managed-string-index-cow-rule-is-spelled-seven-times }
function IRIndexNeedsStrCOW(base, elemSize: Integer): Boolean;
var
  symIdx: Integer;
begin
  IRIndexNeedsStrCOW := False;
  if base < 0 then Exit;
  if IRKind[base] = IR_LEA then
  begin
    symIdx := IRA[base];
    IRIndexNeedsStrCOW := (symIdx >= 0) and not Syms[symIdx].IsArray and
                          (Syms[symIdx].TypeKind = tyAnsiString);
  end
  else if (IRKind[base] = IR_FIELD) or (IRKind[base] = IR_INDEX) then
    IRIndexNeedsStrCOW := (IRTk[base] = Ord(tyAnsiString)) and
                          ((elemSize = 1) or (elemSize = 2));
end;

{ Is this node a call to USER code whose result therefore arrives already
  owning its +1 — so a slot receiving it MOVES rather than retains? A call is a
  call whether it is direct, virtual or indirect; only the intrinsics (IR_CALL
  with IRA < 0) are excluded, because a compiler-generated helper does not run
  the `Result := X` retain that creates the ownership.

  This is DATATYPE-FREE on purpose. It was three separate copies of the same
  three arms — the string predicate, the object predicate, and thirteen inline
  dyn-array guards across seven backends — and the dyn-array copies listed
  IR_CALL alone, so `a := fp(i)` through a function pointer retained a second
  time and freed nothing at all: 1871 allocs / 0 frees, against 1871/1869 for
  the identical direct call
  (bug-a-an-indirect-call-returning-a-dynamic-array-leaks-every-allocation-on-every-backend).
  The dyn-array sites deliberately do NOT call IRNodeOwnsManagedStr even though
  it would answer correctly today: the name would be a lie and the next arm
  added for strings would silently move dyn arrays too. }
function IRNodeOwnsFreshCallResult(n: Integer): Boolean;
begin
  IRNodeOwnsFreshCallResult := (n >= 0) and
    (((IRKind[n] = IR_CALL) and (IRA[n] >= 0)) or
     (IRKind[n] = IR_VIRTUAL_CALL) or (IRKind[n] = IR_CALL_IND));
end;

{ Does this IR node produce a managed string that is ALREADY owned (+1) by
  whoever receives it, so storing it MOVES rather than retains? A concat result
  is, and so is any fresh call result. Three stores carried this discrimination
  and all three listed IR_CALL only, so a METHOD's freshly built string was
  retained a second time and leaked ~32 bytes per call while the identical plain
  def was flat (bug-nilpy-method-returning-a-fresh-string-leaks). The call arms
  now live in IRNodeOwnsFreshCallResult, so the next call kind is added in one
  place for strings, objects and dynamic arrays at once. }
function IRNodeOwnsManagedStr(n: Integer): Boolean;
begin
  IRNodeOwnsManagedStr := (n >= 0) and
    (((IRKind[n] = IR_BINOP) and (IntToTypeKind(IRTk[n]) = tyAnsiString)) or
     IRNodeOwnsFreshCallResult(n));
end;

{ A Pascal function that returns an object it keeps in a field, an array or a
  global (ProcResultArgIdx = -3, see NoteResultArg) lends it: nobody counted a
  reference for the caller. Assigning such a result to a name read that verdict
  already; boxing it did not, so `f(re.compile("a"))` and `[re.compile("a")]`
  each released a reference of the pattern cache's, and the second or third one
  freed a pattern still in the cache. }
function IRCallLendsStoredObj(n: Integer): Boolean;
begin
  Result := (IRKind[n] = IR_CALL) and (IRA[n] >= 0) and (IRA[n] < ProcCount) and
            (ProcResultArgIdx[IRA[n]] = -3) and (ProcUnitIdx[IRA[n]] >= 0) and
            (not UnitIsPyModule(ProcUnitIdx[IRA[n]]));
end;

{ The object twin of IRNodeOwnsManagedStr, and it needs one case that one does
  not. A NilPy construction is lowered through a CONDUIT local (`inst :=
  PXXObjAlloc(size)`, VMT stamp, ctor call, then a LOAD_SYM as the expression's
  value), so by the time a variant store asks, the IR_CALL is gone and the node
  in hand is a load. The conduit is flagged at the one place it is minted
  (SymIsCtorResultTemp, ir.inc), which is why this can answer at all.

  ONE predicate, forwarded in compiler.pas, for the same reason its string twin
  is: x86-64, aarch64 and i386 each carry an inline object arm in IR_VAR_STORE,
  and they had three different answers — x86-64 listed the three call kinds,
  aarch64 listed none of them, i386 retained unconditionally. Every one of them
  double-retained a construction, and i386 double-retained an ordinary call
  result too. feature-nilpy-object-reclamation }
function IRNodeOwnsManagedObj(n: Integer): Boolean;
begin
  IRNodeOwnsManagedObj := (n >= 0) and
    ((IRNodeOwnsFreshCallResult(n) and not IRCallLendsStoredObj(n)) or
     ((IRKind[n] = IR_LOAD_SYM) and (IRA[n] >= 0) and
      (IRA[n] < Length(SymIsCtorResultTemp)) and SymIsCtorResultTemp[IRA[n]]));
end;

{ RETRACTED 2026-09-15 -- IRVariantCallResultIsOwned, the fourth wrong
  predicate in this family, is GONE and the retain below is unconditional
  again. It read the DISPATCH (IR_VIRTUAL_CALL) and moved the result; it
  segfaults a ten-line program.

    class Box:
        def __init__(self, v): self.q = v
        def g(self):           return self.q
    def r(h):
        t = h.g()              # h unannotated -> Variant -> virtual call
        return 1
    h2 = Box([50, 60, 70])
    for i in range(6):
        r(h2)
        print(h2.q)            # [] on the 3rd pass, then SIGSEGV

  -dPXX_OBJTRACE on two calls, the same source under both binaries, is what
  settled it. The list is the 32-byte object; the Box is the 24-byte one:

    cfee5d6255237332   list  R->4 R->5  r->4 r->3   net  0   BALANCED
    (retain)           box   R->2 R->3  r->2        net +1

    c304147cdebded94   list  R->4       r->3 r->2   net -1   FREED at call 3
    (move)             box   R->2 R->3  r->2        net +1

  So the caller's retain was NECESSARY -- the variant carried out of a virtual
  call is BORROWED, exactly like the def half the table in the old comment
  called borrowed -- and removing it does not touch the surplus +1 at all. The
  leak is on the RECEIVER: two retains and one release per call, on the hidden
  Variant temp the call site copies `h` into (__py_vt_N in the IR dump). That
  is where the next attempt goes; it is not this store.

  WHY THE FIXTURE PASSED, AND THIS IS THE PART WORTH KEEPING: RSS CANNOT TELL
  A REPAIRED LEAK FROM A PREMATURE FREE. Both give back memory and both read
  as "0 bytes per call". All fourteen rows went green on a change that frees
  live objects, because not one of them READ the receiver's attribute again
  after the calls. A lifetime fixture measuring only RSS is half an
  instrument; the other half is a value assertion on something the calls were
  supposed to leave alone. The rows are there now.

  bug-n-a-method-result-that-rides-the-variant-carrier-leaks-a-reference-per-call }

procedure EmitObjRetainRaxGuarded;
{ rax = object pointer (or nil). Retain via the object blob; the Pascal callee
  carries the nil check and the population-tag guard, so a manual-lifetime
  Pascal instance is left alone. Preserves rax. }
begin
  IREmitCodeCall(ObjRetainBlobAddr);
end;

procedure EmitVariantRetainBody;
{ rax = address of a variant slot. Retain a managed payload. Preserves rax.
  See EmitVariantClearBody for why the jne target is patched manually. }
begin
  AsmScopeBegin;
  { Same managed-payload test as EmitVariantClearBody — see there, including the
    object-tag arm, its population-tag guard and the below-VT_STRING fast exit. }
  EmitAsmX64(['cmp qword [rax], %', VT_STRING]);
  EmitAsmX64(['jb fast']);
  EmitAsmX64(['push rax', 'mov rcx, [rax]', 'cmp rcx, %', VT_STRING]);
  EmitAsmX64(['jz retain']);
  { The object tags are a RANGE (VT_OBJ_FIRST..VT_OBJ_LAST), not four equality
    tests — see defs.inc for why one list beats four. Tags above the range
    (classref / callable / builtin-type) fall through to the promo test and out,
    which is exactly what they need: none of them owns a heap block. }
  EmitAsmX64(['cmp rcx, %', VT_OBJ_FIRST]);
  EmitAsmX64(['jl notobj']);
  EmitAsmX64(['cmp rcx, %', VT_OBJ_LAST]);
  EmitAsmX64(['jle objchk']);
  EmitAsmX64(['notobj:']);                 { notobj: }
  { A BOXED INTERFACE gets its OWN equality test rather than an extension of the
    range above: widening the range would route it to PXXObjRelease/Retain,
    which no-op on a manual-lifetime instance, so the refcount would simply
    never move -- no crash, no wrong value, only RSS. See VT_INTF_TAG in
    defs.inc; it is refcounted through _Release/_AddRef in the IMT. }
  EmitAsmX64(['cmp rcx, %', VT_INTF_TAG]);
  EmitAsmX64(['jz intf']);
  EmitAsmX64(['cmp rcx, %', VT_PROMO_BASE]);
  EmitAsmX64(['jl done']);
  EmitAsmX64(['cmp rcx, %', VT_PROMO_LAST]);
  EmitAsmX64(['jg done']);
  EmitAsmX64(['retain:']);
  EmitAsmX64(['mov rax, [rax+8]']);
  IREmitCodeCall(AnsiStrRetainAddr);
  EmitAsmX64(['jmp done']);
  { objchk: retain via the object blob — the Pascal callee carries the nil
    check and the population-tag guard }
  EmitAsmX64(['objchk:']);
  EmitAsmX64(['mov rax, [rax+8]']);
  IREmitCodeCall(ObjRetainBlobAddr);
  EmitAsmX64(['jmp done']);
  EmitAsmX64(['intf:']);                 { intf: }
  EmitAsmX64(['mov rax, [rax+8]']);
  IREmitCodeCall(IntfRetainBlobAddr);
  EmitAsmX64(['done:']);
  EmitAsmX64(['pop rax']);
  EmitAsmX64(['fast:']);                 { fast: }
  AsmScopeEnd;
end;

{ The variant clear/retain pair, emitted ONCE as callable blobs, exactly like
  the ansistring pair above it and the object pair next to that.

  Why: EmitVariantClear used to splice its ~96-byte body in at every site. On a
  ZERO-BYTE .npy that is 9,859 sites -- ~946 KB, i.e. ~42% of the whole 2.23 MB
  output -- and, because the body is written through the readable text
  assembler, 138,026 of the compiler's 139,657 AsmTextLine calls, each of which
  re-parses instruction text and issues ~36 CaseEqual. One inline helper was
  ~99% of the text assembler's entire traffic.

  This is the `normalise-dont-special-case` sibling case, not a new idea: four
  managed-payload helpers, two already out of line (AnsiStrRetain/Release,
  ObjRetain/Release), two left inline. The bodies are unchanged and stay
  position-independent -- every jump in them is patched CodeLen-relative within
  the body -- so moving them behind a `call` is a placement change, not a
  semantic one. The blobs sit at the tail of EmitAnsiStringRuntime, which makes
  them exactly as conditional as the status quo: the bodies call
  AnsiStrReleaseAddr and ObjReleaseBlobAddr, so any program that could reach
  them already ran that emitter, and IREmitCodeCall's addr=0 guard turns a
  missed one into a compiler error rather than a jump to the ELF entry point. }
procedure EmitVariantBlobs;
begin
  VariantClearBlobAddr := CodeLen;
  EmitVariantClearBody(True);
  EmitAsmX64(['ret']);
  { The same body without the zeroing, for the assignment path — see
    EmitVariantClearBody's header. A third blob rather than a flag at the call
    site because these are position-independent code blobs, and one more of
    them costs ~96 bytes of image ONCE against a branch at every variant
    store. }
  VariantRelPayloadBlobAddr := CodeLen;
  EmitVariantClearBody(False);
  EmitAsmX64(['ret']);
  VariantRetainBlobAddr := CodeLen;
  EmitVariantRetainBody;
  EmitAsmX64(['ret']);
end;

{ `cmp qword [rax], 6 / jb` over the blob call: a SCALAR
  variant (tag below 6 -- empty, int, float, bool) has no payload to retain or
  release, and that is the blobs' own first test. Taken at the call site it
  costs 6 bytes and saves a call and a return on every scalar; NOT for the
  clear blob, which zeroes the slot whatever the tag. Measured 2026-10-10: the
  retain and release blobs were ~4.5% of That Space Program's STS-1 run. }
procedure EmitVariantBlobCallUnlessScalar(blobAddr: Integer);
begin
  AsmScopeBegin;
  EmitAsmX64(['cmp qword [rax], 6']);
  EmitAsmX64(['jb short past']);               { jb past the call }
  IREmitCodeCall(blobAddr);
  EmitAsmX64(['past:']);
  AsmScopeEnd;
end;

procedure EmitVariantClear;
{ rax = address of a 16-byte variant slot. Preserves rax; clobbers rcx and
  flags, exactly as the inline body did. }
begin
  IREmitCodeCall(VariantClearBlobAddr);
end;

{ EmitVariantClear with the SCALAR case inline: a tag below 6 owns nothing,
  so the slot is zeroed here and only a managed payload calls the blob. For
  the hot clear sites (IR_CALL's PXXVarClear, which re-prepares the hidden
  destination of every variant-returning call): the blob's entry test and its
  zeroing exit were ~3% of TSP, nearly all of it on floats and ints. }
procedure EmitVariantClearScalarInline;
begin
  AsmScopeBegin;
  EmitAsmX64(['cmp qword [rax], 6']);
  EmitAsmX64(['jae short slow']);
  EmitAsmX64([
    'mov qword [rax], 0',
    'mov qword [rax+8], 0']);
  EmitAsmX64(['jmp short done']);
  EmitAsmX64(['slow:']);
  IREmitCodeCall(VariantClearBlobAddr);
  EmitAsmX64(['done:']);
  AsmScopeEnd;
end;

procedure EmitVariantReleasePayload;
{ rax = address of a variant slot. Releases the managed payload and leaves the
  16 slot bytes ALONE — for the variant-to-variant assignment path, whose copy
  overwrites them immediately. Preserves rax; clobbers rcx and flags.
  bug-a-a-variant-assigned-to-itself-becomes-empty }
begin
  EmitVariantBlobCallUnlessScalar(VariantRelPayloadBlobAddr);
end;

procedure EmitVariantRetain;
{ rax = address of a variant slot. Preserves rax; clobbers rcx and flags. }
begin
  EmitVariantBlobCallUnlessScalar(VariantRetainBlobAddr);
end;

procedure EmitAnsiStrFromInlineStringTk(srcTk: TTypeKind);
{ rax = inline string address ([len][chars]). Returns a managed string ptr.
  srcTk decides the LENGTH PREFIX WIDTH, and therefore also where the chars
  start — the two travel together and reading them at different widths is the
  failure below.

  Measured 2026-09-02 under `-dPXX_SHORTSTRING`: `b := s` for `b: string`
  (managed) and `s: string[10]` read the 1-byte prefix as an 8-byte word, so
  rdi became a length in the billions and the program died in
  AnsiStrFromLiteral with `out of memory (heap arena mmap failed)`. That is the
  wrong-NARROW direction ir.inc's IRFrozenKindOfAddr comment warns about,
  reached from the other side: the SOURCE is narrow and the reader is wide.
  feature-p-implement-the-real-tyshortstring-byte-prefix-layout }
begin
  if FrozenStrPrefixSize(srcTk) = 1 then
    EmitAsmX64(['movzx rdi, byte [rax]', 'lea rsi, [rax+1]'])
  else
    EmitAsmX64(['mov rdi, [rax]', 'lea rsi, [rax+8]']);
  IREmitCodeCall(AnsiStrFromLiteralAddr);
end;

{ ---- static string literals: an address where there used to be a call -------
  Every pooled literal is now preceded by a ready-made managed-string header
  (InternStr, emit.inc), so a literal that has to become an AnsiString ALREADY
  IS one: no PXXStrFromLit, no PXXAlloc, no copy of bytes that are already in
  the image, and no PXXFree when the last reference dies — the block's refcount
  is born saturated (MSTR_STATIC_RC) and no PXXStrDecRef can drive it to zero.
  PXXStrFromLit was 9.28% of uforth's profile and the allocator around it most
  of another 19%.

  Why one function DECIDES and EMITS, instead of a predicate the caller checks:
  the caller then cannot mispredict it. A predicate and an emitter are two
  readers of one condition, and when they disagree here the destination
  register is simply never loaded — a wrong VALUE, not a crash. This returns
  False having emitted nothing, and the caller's `else` is the only other path.

  The empty string is the one shape that is not just an address. A Pascal
  AnsiString collapses '' to nil (PXXStrFromLit's `len <= 0` arm); a NilPy str
  does not, deliberately (decide-nilpy-none-str-representation). So the Pascal
  arm loads zero and the NilPy arm loads the real zero-length block — the same
  split the runtime makes, made here instead.

  At -O2 AND ABOVE, on both backends, since 440c822e6 promoted it from -O3.
  This paragraph said "behind -O3 for now ... -O2 keeps calling the runtime"
  for as long as that was false; the gate below is `OptLevel < 2`, so the pass
  fires at the DEFAULT level and only -O0/-O1 still call the runtime. The
  REPRESENTATION is emitted unconditionally either way (the header costs 24
  bytes per literal, and a pool that changed shape with the optimisation level
  would be two layouts to keep sound); only its USE is gated.
  bug-o-uforth-blocktest-runs-slower-under-pxx-than-under-cpython }
function EmitStaticLitHandle(node: Integer): Boolean;
var si: Integer;
begin
  EmitStaticLitHandle := False;
  if OptLevel < 2 then Exit;
  if node < 0 then Exit;
  if IRKind[node] <> IR_CONST_STR then Exit;
  si := InternStr(GetTokenStrFromRaw(IRA[node], IRB[node]));
  if (Strs[si].Len = 0) and (not isNilPy) then
    EmitAsmX64(['xor eax, eax'])
  else
  begin
    EmitAsmX64(['mov rax, @data', Strs[si].Offset + 8]);   { the handle: Offset is the length prefix, data follows }
    { NO RETAIN, since 2026-08-31 — the same shape aarch64 has had since
      2026-08-30, and for the same reason. This used to emit `inc qword
      [rax-16]` to compensate for the release blob's UNGUARDED `dec`: handing
      back a static block to a call site that takes ownership and later
      releases would otherwise walk the static refcount down by one per
      store/overwrite cycle. That compensation is gone because its cause is:
      the release blob now carries the MSTR_STATIC_RC guard and refuses to
      write a saturated block, exactly as PXXStrDecRef always did on the five
      backends that call the routine instead.

      So the pair is balanced by both sides doing NOTHING rather than by an
      increment cancelling a decrement — which also stops 9,307 sites in a
      self-compiled compiler from dirtying the literal pool's pages.
      One change or nothing: this, the two blobs above, and builtinheap.pas's
      PXXStrIncRef/PXXStrDecRef guards move together. }
  end;
  EmitStaticLitHandle := True;
end;

function EmitStaticCharHandle(node: Integer): Boolean;
{ A constant CHAR made into an AnsiString (`s := 'x'`, a 'x' argument to a
  string parameter): the parser types a one-char literal as tyChar, an
  IR_CONST_INT, so EmitStaticLitHandle never sees it and the conversion used to
  call PXXStrFromLit -- a heap block per evaluation for a string that never
  changes. Intern the one-char string and hand out its static block, under the
  same -O2 gate and the same no-retain rule as EmitStaticLitHandle. Emits
  nothing and returns False for anything else, so the caller's runtime arm
  stays the only other path. A caller that already ran IREmitNode leaves its
  dead `mov rax, imm` standing (see EmitAnsiStrFromInlineStringOf). }
var si: Integer;
begin
  EmitStaticCharHandle := False;
  if OptLevel < 2 then Exit;
  if node < 0 then Exit;
  if IRKind[node] <> IR_CONST_INT then Exit;
  if IntToTypeKind(IRTk[node]) <> tyChar then Exit;
  if (IRIVal[node] < 0) or (IRIVal[node] > 255) then Exit;
  si := InternStr(Chr(Integer(IRIVal[node])));
  EmitAsmX64(['mov rax, @data', Strs[si].Offset + 8]);
  EmitStaticCharHandle := True;
end;

procedure EmitAnsiStrFromInlineStringOf(node: Integer);
{ EmitAnsiStrFromInlineStringTk, but told WHICH NODE produced the address in
  rax rather than which kind, so it can both take a literal's static block and
  work out the source's prefix width itself. There is deliberately NO kind-less
  spelling left: every caller now states a width or hands over a node to derive
  one from, because the silent 8-byte default is exactly what made a shortstring
  source read a length in the billions.
  so a literal can take its static block and never reach the runtime. The dead
  `mov rax, imm64` the caller already emitted for the literal is left standing:
  overwriting it costs one instruction against a call, an allocation and a
  copy, and restructuring eight call sites to hoist the test above IREmitNode
  is where a wrong value would come from. }
begin
  if EmitStaticLitHandle(node) then Exit;
  EmitAnsiStrFromInlineStringTk(IRFrozenKindOfAddr(node));
end;

{ Is this store the accumulation shape `s := s + x`, where the destination IS
  the concat's left operand? Then the result can be appended into s's own block
  instead of built fresh from both halves — which is the difference between an
  append loop being O(n) and O(n^2) (bug-o-uforth-blocktest-runs-slower-under-
  pxx-than-under-cpython). The runtime half is PXXStrAppend.

  The guards, each for a reason:
  - LEFT must be exactly a load of the SAME symbol. `s := t + x` must not touch
    t, and `s := (s + a) + b` has a BINOP on the left, not a load.
  - by-ref params are out: the slot holds the caller's address, not a handle.
  - the RHS must be ScratchSafeSubtree, i.e. PROVABLY side-effect free. Append
    evaluates the right operand BEFORE reading the destination, where concat
    reads the destination first. For `s := s + f()` with an f that assigns to
    s, those two orders give different answers, so anything that can call
    stays on the concat path. }
function IRIsSelfStrAppend(symIdx, valueNode: Integer): Boolean;
var rhsTk: TTypeKind;
begin
  IRIsSelfStrAppend := False;
  if valueNode < 0 then Exit;
  if IRKind[valueNode] <> IR_BINOP then Exit;
  if IntToTokenKind(IRC[valueNode]) <> tkPlus then Exit;
  if IntToTypeKind(IRTk[valueNode]) <> tyAnsiString then Exit;
  if IRKind[IRA[valueNode]] <> IR_LOAD_SYM then Exit;
  if IRA[IRA[valueNode]] <> symIdx then Exit;
  if (Syms[symIdx].Kind = skParam) and Syms[symIdx].IsRef then Exit;
  if not ScratchSafeSubtree(IRB[valueNode]) then Exit;
  rhsTk := IRStrTkOf(IRB[valueNode]);
  IRIsSelfStrAppend := (rhsTk = tyAnsiString) or TypeIsFrozenString(rhsTk) or
                       (rhsTk = tyChar);
end;

{ The variant twin of IRIsSelfStrAppend: a store of `v + x` into the very slot
  `v` names. This is the shape Nil-Python actually produces — a loop-carried
  `s` infers tyVariant, so `s = s + c` never reaches the tyAnsiString store
  above and paid a whole-accumulation copy per iteration.

  Both addresses must be a plain IR_LEA of the SAME symbol: that makes them
  side-effect free, so the fallback may re-emit them, and it is what proves the
  destination and the left operand are one slot rather than two that happen to
  hold equal values.

  No ScratchSafeSubtree guard is needed here, unlike the typed case: IR_VAR_BINOP
  takes two ADDRESSES of already-populated slots, so the general path reads the
  destination after the right operand has been evaluated too. The append keeps
  that order rather than changing it. }
function IRIsSelfVarStrAppend(node: Integer): Boolean;
var binop: Integer;
begin
  IRIsSelfVarStrAppend := False;
  binop := IRB[node];
  if binop < 0 then Exit;
  if IRKind[binop] <> IR_VAR_BINOP then Exit;
  if IntToTokenKind(IRC[binop]) <> tkPlus then Exit;
  if IntToTypeKind(IRTk[binop]) <> tyVariant then Exit;
  if IRKind[IRA[node]] <> IR_LEA then Exit;
  if IRKind[IRA[binop]] <> IR_LEA then Exit;
  IRIsSelfVarStrAppend := IRA[IRA[node]] = IRA[IRA[binop]];
end;

{ Emit `s := s + rhs` as an in-place append. Leaves the slot owning whatever
  handle PXXStrAppend published — it grows the block in place when s is the
  sole owner, and otherwise copies and releases the old handle itself. So the
  caller must NOT run the usual retain-new / release-old dance around this. }
procedure EmitAnsiStrAppendToSym(symIdx, rhs: Integer);
var rhsTk: TTypeKind;
begin
  { IRStrTkOf, for the reason spelled out at the concat arm in IREmitNode: a
    frozen operand is tagged tyString generically, and tyString means an
    8-byte prefix. `m := m + s` for a byte-prefixed s read eight bytes of
    [len][chars] as the append length and died in the allocator
    ("out of memory (heap arena mmap failed)"), which is the SECOND symptom
    recorded on
    bug-a-string-concat-segfaults-on-x86-64-under-the-byte-prefix-mode. }
  rhsTk := IRStrTkOf(rhs);
  IREmitNode(rhs);
  EmitAsmX64(['push rax']); { push rhs value }
  if rhsTk = tyAnsiString then
  begin
    EmitAsmX64([
      'mov rsi, [rsp]',
      'xor edx, edx',
      'test rsi, rsi',
      'jz short .nil',                              { nil -> len 0 }
      'mov rdx, [rsi-8]',
    '.nil:']);
  end
  else if TypeIsFrozenString(rhsTk) then
  begin
    EmitAsmX64(['mov rsi, [rsp]']);
    if FrozenStrPrefixSize(rhsTk) = 1 then
    begin
      EmitAsmX64(['movzx rdx, byte [rsi]']);
    end
    else
    begin
      EmitAsmX64(['mov rdx, [rsi]']);
    end;
    EmitAsmX64(['add rsi, %', FrozenStrPrefixSize(rhsTk)]);
  end
  else
  begin
    { a char: its code is the pushed word, so the byte to copy is at [rsp] }
    EmitAsmX64([
      'lea rsi, [rsp]',
      'mov edx, 1']);
  end;
  if Syms[symIdx].Kind = skGlobal then
    begin EmitAsmX64(['lea rdi, [@glob]', Syms[symIdx].Offset]); end
  else
    begin EmitAsmX64(['lea rdi, [rbp+%]', Syms[symIdx].Offset]); end;
  IREmitCodeCall(AnsiStrAppendAddr);
  EmitAsmX64(['pop rcx']); { — drop the rhs }
end;

procedure IREmitLeaveExceptionFrames(count: Integer);
var i: Integer;
begin
  { symtab.inc's EmitLeaveExceptionFrameX64 IS this, once. It was duplicated
    here until 2026-08-31, and the duplicate is what broke NilPy when the chain
    head went per-thread: this copy was converted and that one was not. }
  for i := 1 to count do
    EmitLeaveExceptionFrameX64;
end;

procedure EmitOvfCheckX64(uns: Boolean);
{ {$Q+} overflow trap: branch to PXXOverflow when the flags of the JUST-emitted
  add/sub/imul/mul report a wrapped result — CF for unsigned ops, OF for
  signed. PXXOverflow prints Runtime error 215 / raises EIntOverflow via the
  sysutils hook (feature-pascal-overflow-checks-q-plus). }
var pSkip, procIdx: Integer;
begin
  if uns then EmitB($73)                 { jnc skip }
  else EmitB($71);                       { jno skip }
  pSkip := CodeLen; EmitB(0);
  procIdx := FindProc('PXXOverflow');
  if procIdx < 0 then
    Error('{$Q+}: PXXOverflow runtime helper not found (builtinheap not loaded)');
  EmitCallProc(procIdx);
  PatchRel8(pSkip);
end;

procedure EmitOvfCheckNarrowX64(tk: TTypeKind);
{ {$Q+} overflow trap for a result type NARROWER than 64 bits. The binop was
  computed at 64-bit register width on sign/zero-extended operands, so rax
  holds the mathematically exact result and the 64-bit OF/CF never fire for a
  32-bit wrap (bug-a-qplus-misses-32bit-overflow). The check is therefore a
  range test: re-extend the result's low width and trap when it differs from
  the full value. rcx (the consumed right operand) is the scratch. }
var pSkip, procIdx: Integer;
begin
  if TypeSigned(tk) then
    case TypeSlotSize(tk) of
      1: begin EmitAsmX64(['movsx rcx, al']); end;
      2: begin EmitAsmX64(['movsx rcx, ax']); end;
    else begin EmitAsmX64(['movsxd rcx, eax']); end;
    end
  else
    case TypeSlotSize(tk) of
      1: begin EmitAsmX64(['movzx rcx, al']); end;
      2: begin EmitAsmX64(['movzx rcx, ax']); end;
    else begin EmitAsmX64(['mov ecx, eax']); end; { (zero-extends) }
    end;
  EmitAsmX64(['cmp rcx, rax']);
  EmitB($74);                            { je skip (in range) }
  pSkip := CodeLen; EmitB(0);
  procIdx := FindProc('PXXOverflow');
  if procIdx < 0 then
    Error('{$Q+}: PXXOverflow runtime helper not found (builtinheap not loaded)');
  EmitCallProc(procIdx);
  PatchRel8(pSkip);
end;

procedure I128ToDouble(xmm: Integer; signed: Boolean); forward;   { ir_codegen_i128.inc }
function I128MixedFloat(node: Integer): Boolean; forward;
procedure I128OperandAsDouble(n: Integer); forward;
function X80Claims(node: Integer): Boolean; forward;   { ir_codegen_x80.inc }
function X80Produces(n: Integer): Boolean; forward;
procedure X80ToI128; forward;
procedure X80EmitNode(node: Integer); forward;
procedure X80EmitValue(n: Integer); forward;
procedure X80PushArg(n: Integer); forward;
procedure X80TakeSt0(node: Integer); forward;

procedure EmitCvtSi2SdOrU64(xmm, reg: Integer; srcTk: TTypeKind);
{ cvtsi2sd xmm<xmm>, r<reg> (reg: 0=rax, 1=rcx) — with the unsigned fixup when
  the SOURCE type is unsigned 64-bit: cvtsi2sd is a SIGNED conversion, so a
  qword >= 2^63 converted to a negative double (tint642's testqwordtypecast,
  bug-pascal-qword-to-double-signed). Fixup = round-to-odd halve, convert,
  double: shr 1 or'd with bit0 keeps correct IEEE rounding. The unsigned-big
  path destroys the source register and r11 — the source is consumed by the
  conversion at every call site, and r11 is free in this backend. }
begin
  { converting from one register would use the low half: refused until a
    correctly rounded 128-bit conversion exists (gcc's __floattidf).
    feature-c-int128-and-attribute-mode }
  { an __int128 is in rdx:rax; from rcx alone its high half is gone }
  if TypeIsInt128(srcTk) then
  begin
    if reg <> 0 then
      Error('__int128: this conversion to a floating type is not supported yet (feature-c-int128-other-targets-float-and-narrow-modes)');
    I128ToDouble(xmm, srcTk = tyInt128);
    Exit;
  end;
  AsmScopeBegin;
  if (srcTk = tyUInt64) or (srcTk = tyNativeUInt) then
  begin
    EmitAsmX64(['test %r64, %r64', reg, reg,
                'jns short small',
                'mov r11, %r64', reg,
                'and r11, 1',
                'shr %r64, 1', reg,
                'or %r64, r11', reg,
                'cvtsi2sd %xmm, %r64', xmm, reg,
                'addsd %xmm, %xmm', xmm, xmm,
                'jmp short done',
                'small:',
                'cvtsi2sd %xmm, %r64', xmm, reg,
                'done:']);
  end
  else
    EmitAsmX64(['cvtsi2sd %xmm, %r64', xmm, reg]);
  AsmScopeEnd;
end;

{ ===== FROZEN-STRING LENGTH PREFIX, x86-64 =====
  Three one-liners so the WIDTH is decided by a kind rather than spelled as a
  literal 8 at each site. rdi is the destination buffer and rsi the source, by
  the convention every caller here already uses.
  feature-p-implement-the-real-tyshortstring-byte-prefix-layout }


procedure EmitStoreRcxAsStrLen(dstTk: TTypeKind);
{ [rdi] := rcx, at dstTk's prefix width. The byte form writes cl. }
begin
  if FrozenStrPrefixSize(dstTk) = 1 then
    begin EmitAsmX64(['mov [rdi], cl']); end
  else
    begin EmitAsmX64(['mov [rdi], rcx']); end;
end;

procedure EmitLoadRcxStrLenFromRsi(srcTk: TTypeKind);
{ rcx := [rsi], at srcTk's prefix width. ZERO-EXTENDING for the byte form --
  callers use rcx as a full 64-bit rep-movsb count, so a stale upper half is a
  length in the billions rather than a slightly wrong number. }
begin
  if FrozenStrPrefixSize(srcTk) = 1 then
    begin EmitAsmX64(['movzx rcx, byte [rsi]']); end
  else
    begin EmitAsmX64(['mov rcx, [rsi]']); end;
end;

procedure EmitZeroStrLen(dstTk: TTypeKind);
{ [rdi] := 0, at dstTk's prefix width — the empty-string case. }
begin
  if FrozenStrPrefixSize(dstTk) = 1 then
    begin EmitAsmX64(['mov byte [rdi], 0']); end
  else
    begin EmitAsmX64(['mov qword [rdi], 0']); end;
end;

procedure EmitClampRcxToStrCap(cap: Integer);
{ rcx = source string length about to be copied into a frozen inline buffer.
  Clamp it to the destination's capacity — a `string[N]` (or plain frozen
  `string`, cap DEFAULT_STR_CAP) TRUNCATES an oversized source; without the
  clamp the copy runs past the slot and corrupts the neighbouring variable
  (bug-pascal-shortstring-no-truncation-buffer-overrun). }
begin
  if cap <= 0 then cap := DEFAULT_STR_CAP;
  EmitAsmX64([
    'cmp rcx, %', cap,
    'jle short .keep',                               { len <= cap: keep }
    'mov rcx, %', cap,
  '.keep:']);
end;

procedure IREmitStoreCharAsString(dstTk: TTypeKind);
{ rdi = destination string buffer, rsi = char ordinal. Writes a 1-char string
  directly into the destination, so a tyChar value can be assigned to a string
  slot. No allocation — the target buffer already exists.

  dstTk decides the LENGTH PREFIX WIDTH, and therefore also where the character
  goes: [len:8=1][char at +8] for tyString/tyFixedString, [len:1=1][char at +1]
  for tyShortString. It has to be a parameter rather than a constant because
  this is one of the eight arms the phase-1 audit found writing the 8-byte
  length word as a literal, none of which called any sizing oracle -- which is
  why "grep the sizing oracles" scopes this feature short by all eight.
  feature-p-implement-the-real-tyshortstring-byte-prefix-layout }
begin
  if FrozenStrPrefixSize(dstTk) = 1 then
    EmitAsmX64([
      'mov byte [rdi], 1',
      'mov byte [rdi+1], sil'
    ])
  else
    EmitAsmX64([
      'mov qword [rdi], 1',
      'mov byte [rdi+8], sil'
    ]);
end;

procedure EmitLoadVariantAddress(node: Integer);
var symIdx, addressNode: Integer;
begin
  if IRKind[node] = IR_LOAD_SYM then
  begin
    symIdx := IRA[node];
    if Syms[symIdx].Kind = skGlobal then
      EmitAsmX64(['lea rax, [@glob]', Syms[symIdx].Offset])
    else if (Syms[symIdx].Kind = skParam) and Syms[symIdx].IsRef then
      EmitAsmX64(['mov rax, [rbp+%]', Syms[symIdx].Offset])
    else
      EmitAsmX64(['lea rax, [rbp+%]', Syms[symIdx].Offset]);
  end
  else if IRKind[node] = IR_LOAD_MEM then
  begin
    addressNode := IRA[node];
    IREmitNode(addressNode);
  end
  else
  begin
    IREmitNode(node);
  end;
end;

{ x86's cvttsd2si/cvtsd2si write the "integer indefinite" value, INT64_MIN, when
  the source does not fit — for a huge positive, a huge negative and a NaN
  alike. So Trunc(1e30), Trunc(-1e30) and Trunc(0/0) all came back
  -9223372036854775808: an out-of-range magnitude became a legal-looking number,
  and a caller narrowing that to Integer got 0 (its low 32 bits), so a range
  guard like `if Trunc(x) > limit` PASSED.

  aarch64, arm32 and riscv32 already produce the IEEE 754-2008 answer, because
  fcvtzs and the softfloat kernels saturate: +overflow -> High(Int64),
  -overflow -> Low(Int64), NaN -> 0. Three targets agreeing is the specification
  here, and the policy for this whole family was settled in
  decide-may-uses-math-cost-the-heap-and-exception-runtime: pxx keeps IEEE
  masked semantics and saturates, FPC's EInvalidOp goes behind an opt-in flag.
  So the work is making x86 agree with ARM, not inventing behaviour.

  Checking the RESULT rather than pre-checking the float RANGE is what makes
  this cheap: one integer compare and a not-taken branch on every in-range
  conversion. The equivalent range guard in Floor64 measured +53%.
  INT64_MIN is also the correct answer for a source that really is
  -9223372036854775808.0, and the fixup recomputes exactly that for it, so the
  false positive costs a few instructions and changes nothing.
  bug-a-trunc-and-round-of-an-out-of-range-double-return-int64-min-silently }
procedure EmitF2ISaturateX64;
begin
  AsmScopeBegin;
  EmitAsmX64(['mov rdx, %', Int64($8000000000000000)]);  { INT64_MIN }
  EmitAsmX64(['cmp rax, rdx']);
  EmitAsmX64(['jnz short done']);
  EmitAsmX64([
    'xor eax, eax',                        { (NaN -> 0) }
    'ucomisd xmm0, xmm0']);
  EmitAsmX64(['jp short done']);                  { jp .done  (NaN) }
  EmitAsmX64([
    'xorpd xmm1, xmm1',
    'comisd xmm0, xmm1']);
  EmitAsmX64(['mov rax, %', Int64($7FFFFFFFFFFFFFFF)]);  { INT64_MAX }
  EmitAsmX64(['ja short done']);                   { ja .done  (source > 0) }
  EmitAsmX64(['mov rax, %', Int64($8000000000000000)]);  { INT64_MIN }
  EmitAsmX64(['done:']);
  AsmScopeEnd;
end;

procedure EmitTruncToIntegralX64;
{ rax = double BITS in, double BITS out: the integral part, rounded toward
  zero, staying in the float domain. `Int(x)` is defined for every finite
  double, so no integer type may appear in the lowering — the old
  `cvttsd2si rax` + `cvtsi2sd` round trip saturated everything |x| >= 2^63 to
  INT64_MIN's double and turned +Inf into a large negative number
  (bug-a-int-of-a-large-double-saturates-to-32-bit-on-i386-and-arm32, whose
  table only reached 2^43 and so read x86-64 as correct).

  Pure bit manipulation, the same rule __pxx_dint implements for the softfloat
  targets: clear the fractional mantissa bits selected by the exponent. That
  makes inf/NaN pass through untouched, |x| >= 2^52 unchanged (already
  integral), and |x| < 1 a signed zero — which is what FPC prints for
  Int(-0.5), namely -0. Clobbers rcx and rdx. }
begin
  AsmScopeBegin;
  EmitAsmX64([
    'mov rcx, rax',
    'shr rcx, 52',
    'and ecx, 0x7FF',                    { (biased exponent) }
    'cmp ecx, 2047']);
  EmitAsmX64(['jz short done']);        { je .done   (inf / NaN) }
  EmitAsmX64(['cmp ecx, 1023']);
  EmitAsmX64(['jb short lt1']);         { jb .lt1    (|x| < 1) }
  EmitAsmX64(['cmp ecx, 1075']);
  EmitAsmX64(['jae short done']);       { jae .done  (already integral) }
  EmitAsmX64([
    'mov edx, 1075',
    'sub edx, ecx',                        { (fracbits, 1..52) }
    'mov ecx, edx',
    'shr rax, cl',
    'shl rax, cl']);
  EmitAsmX64(['jmp short done']);
  EmitAsmX64(['lt1:']);      { .lt1: keep the sign bit only }
  EmitAsmX64([
    'shr rax, 63',
    'shl rax, 63']);
  EmitAsmX64(['done:']);
  AsmScopeEnd;
end;

procedure EmitWriteVariant;
{ On entry rax = address of a 16-byte variant slot: [tag:8][payload:8].
  Reads the tag and dispatches to the matching scalar writer. Clobbers the
  caller-saved set like the other write helpers; balances its own stack. }
var
    pEnd4, trueOff, falseOff: Integer;
    noneOff, objOff: Integer;
begin
  AsmScopeBegin;
  EmitAsmX64(['push rax', 'mov rax, [rax]']);  { [rsp]=addr; rax=tag }

  EmitAsmX64(['cmp rax, %', VT_INT]);
  EmitAsmX64(['jz pInt']);
  EmitAsmX64(['cmp rax, %', VT_INT64]);
  EmitAsmX64(['jz pInt']);
  EmitAsmX64(['cmp rax, %', VT_QWORD]);
  EmitAsmX64(['jz pUInt']);
  EmitAsmX64(['cmp rax, %', VT_NULL]);
  EmitAsmX64(['jz pNull']);
  EmitAsmX64(['cmp rax, %', VT_BOOL]);
  EmitAsmX64(['jz pBool']);
  EmitAsmX64(['cmp rax, %', VT_DOUBLE]);
  EmitAsmX64(['jz pDbl']);
  EmitAsmX64(['cmp rax, %', VT_CHAR]);
  EmitAsmX64(['jz pChar']);
  EmitAsmX64(['cmp rax, %', VT_STRING]);
  EmitAsmX64(['jz pStr']);
  { A promotable int too big for the inline tier rides in the variant as a
    managed AnsiString of its exact decimal, so it PRINTS through the string
    branch. The promo tags were reserved as a contiguous block precisely so
    every such site stays a range test rather than a growing switch — see
    EmitVariantClear, which does the same. }
  EmitAsmX64(['cmp rax, %', VT_PROMO_BASE]);
  EmitAsmX64(['jl skip']);
  EmitAsmX64(['cmp rax, %', VT_PROMO_LAST]);
  EmitAsmX64(['jle pStr']);    { jle -> string }
  EmitAsmX64(['skip:']);
  EmitAsmX64(['cmp rax, %', VT_EMPTY]);
  EmitAsmX64(['jz pNone']);
  EmitAsmX64(['cmp rax, %', VT_OBJECT]);
  EmitAsmX64(['jz pObj']);
  EmitAsmX64(['jmp Lend']);   { default: nothing }

  { integer: payload as signed int64 }
  EmitAsmX64(['pInt:']);
  EmitAsmX64(['mov rax, [rsp]', 'mov rax, [rax+8]']);   { addr; payload }
  EmitwriteInt;
  EmitAsmX64(['jmp Lend']);

  { VT_NULL: writeln(Null) prints '' (pxx converts Null quietly; FPC
    raises). PXXWriteVariant has the one arm; call it for this tag.
    feature-a-a-variant-has-no-null-tag }
  EmitAsmX64(['pNull:']);
  EmitAsmX64(['mov rdi, [rsp]']);
  EmitCallProc(FindProc('PXXWriteVariant'));
  EmitAsmX64(['jmp Lend']);

  { VT_QWORD: the same payload, unsigned. bug-a-a-wide-unsigned-literal-boxed-into-a-variant-stores-the-wrapped-value }
  EmitAsmX64(['pUInt:']);
  EmitAsmX64(['mov rax, [rsp]', 'mov rax, [rax+8]']);
  EmitwriteUInt;
  EmitAsmX64(['jmp Lend']);

  { bool: 0/1 -> False/True (Python spelling — the .npy print path; a Pascal
    writeln of a Variant-held bool matches FPC's True/False rendering) }
  DataEnsure(9);   { 'True' + 'False', written a byte at a time below }
  trueOff := DataLen;
  Data[DataLen] := Ord('T'); Inc(DataLen);
  Data[DataLen] := Ord('r'); Inc(DataLen);
  Data[DataLen] := Ord('u'); Inc(DataLen);
  Data[DataLen] := Ord('e'); Inc(DataLen);
  falseOff := DataLen;
  Data[DataLen] := Ord('F'); Inc(DataLen);
  Data[DataLen] := Ord('a'); Inc(DataLen);
  Data[DataLen] := Ord('l'); Inc(DataLen);
  Data[DataLen] := Ord('s'); Inc(DataLen);
  Data[DataLen] := Ord('e'); Inc(DataLen);
  EmitAsmX64(['pBool:']);
  EmitAsmX64(['mov rax, [rsp]', 'mov rax, [rax+8]', 'test rax, rax']);
  EmitAsmX64(['jz pBoolF']);  { jz -> False }
  EmitAsmX64(['mov rsi, @data', trueOff]);           { mov rsi, &'True' }
  EmitAsmX64(['mov rdx, 4']);
  MovRaxImm(SYS_WRITE); MovRdiImm(CurWriteFd); EmitSyscall;
  EmitB($E9); pEnd4 := CodeLen; EmitI32(0);
  EmitAsmX64(['pBoolF:']);
  EmitAsmX64(['mov rsi, @data', falseOff]);          { mov rsi, &'False' }
  EmitAsmX64(['mov rdx, 5']);
  MovRaxImm(SYS_WRITE); MovRdiImm(CurWriteFd); EmitSyscall;
  Patch32(pEnd4, CodeLen - (pEnd4 + 4));
  EmitB($E9); pEnd4 := CodeLen; EmitI32(0);

  { double: payload bits -> xmm0 }
  EmitAsmX64(['pDbl:']);
  EmitAsmX64(['mov rax, [rsp]', 'mov rax, [rax+8]', 'movq xmm0, rax']);
  EmitWriteFloatNat;
  EmitAsmX64(['jmp Lend']);

  { char: payload low byte }
  EmitAsmX64(['pChar:']);
  EmitAsmX64(['mov rax, [rsp]', 'movzx eax, byte [rax+8]']);
  EmitwriteChar;
  EmitAsmX64(['jmp Lend']);

  { managed string: payload points after the refcount/length header }
  EmitAsmX64(['pStr:']);
  EmitAsmX64([
    'mov rax, [rsp]',
    'mov rax, [rax+8]',
    'test rax, rax'
  ]);
  EmitAsmX64(['jz Lend']);
  EmitAsmX64(['mov rsi, rax', 'mov rdx, [rax-8]']);
  MovRaxImm(SYS_WRITE); MovRdiImm(CurWriteFd); EmitSyscall;

  EmitAsmX64(['jmp Lend']);

  { empty slot: Python spells it None — an unassigned variant used to print
    NOTHING, so `print(d.get(missing))` produced a blank line where CPython
    prints None (feature-nilpy-none-variant).

    PASCAL spells it nothing at all, so the write is skipped entirely there:
    fpc 3.2.2 prints the empty string for `WriteLn(v)` with v Unassigned (and
    raises for Null, which pxx does not distinguish -- one tag serves both).
    Printing None in a .pas program was NilPy's word leaking into Pascal
    output, and it was x86-64 ONLY: PXXWriteVariant, which every other target
    calls, already declines this arm for exactly this reason.
    bug-a-a-null-variant-renders-as-none-in-pascal }
  EmitAsmX64(['pNone:']);
  if PyProgramMode then
  begin
    DataEnsure(4);   { 'None' }
    noneOff := DataLen;
    Data[DataLen] := Ord('N'); Inc(DataLen);
    Data[DataLen] := Ord('o'); Inc(DataLen);
    Data[DataLen] := Ord('n'); Inc(DataLen);
    Data[DataLen] := Ord('e'); Inc(DataLen);
    EmitAsmX64(['mov rsi, @data', noneOff]);
    EmitAsmX64(['mov rdx, 4']);
    MovRaxImm(SYS_WRITE); MovRdiImm(CurWriteFd); EmitSyscall;
  end;
  EmitAsmX64(['jmp Lend']);

  { object slot: CPython prints `<__main__.C object at 0x…>`, whose address
    cannot be diffed against an oracle — but a BLANK line is worse than a
    visible placeholder for anyone debugging. }
  DataEnsure(8);   { '<object>' }
  objOff := DataLen;
  Data[DataLen] := Ord('<'); Inc(DataLen);
  Data[DataLen] := Ord('o'); Inc(DataLen);
  Data[DataLen] := Ord('b'); Inc(DataLen);
  Data[DataLen] := Ord('j'); Inc(DataLen);
  Data[DataLen] := Ord('e'); Inc(DataLen);
  Data[DataLen] := Ord('c'); Inc(DataLen);
  Data[DataLen] := Ord('t'); Inc(DataLen);
  Data[DataLen] := Ord('>'); Inc(DataLen);
  EmitAsmX64(['pObj:']);
  EmitAsmX64(['mov rsi, @data', objOff]);
  EmitAsmX64(['mov rdx, 8']);
  MovRaxImm(SYS_WRITE); MovRdiImm(CurWriteFd); EmitSyscall;

  { Lend }
  EmitAsmX64(['Lend:']);
  Patch32(pEnd4, CodeLen - (pEnd4 + 4));
  EmitAsmX64(['add rsp, 8']);   { discard addr }
  AsmScopeEnd;
end;

procedure EmitSetcc(opTk: Integer; signed: Boolean);
{ Flags already set (cmp / comisd). Emit setcc al + movzx eax,al -> rax = 0/1.
  signed=True for integer cmp; False (unsigned/comisd) for double comisd. }
var mnem: AnsiString;
begin
  if signed then
  begin
    if      opTk = Ord(tkLt)  then mnem := 'setl al'
    else if opTk = Ord(tkLe)  then mnem := 'setle al'
    else if opTk = Ord(tkGt)  then mnem := 'setg al'
    else if opTk = Ord(tkGe)  then mnem := 'setge al'
    else if opTk = Ord(tkEq)  then mnem := 'sete al'
    else if opTk = Ord(tkNeq) then mnem := 'setne al'
    else begin Error('Variant compare: unsupported operator'); mnem := ''; end;
  end
  else
  begin
    if      opTk = Ord(tkLt)  then mnem := 'setb al'
    else if opTk = Ord(tkLe)  then mnem := 'setbe al'
    else if opTk = Ord(tkGt)  then mnem := 'seta al'
    else if opTk = Ord(tkGe)  then mnem := 'setae al'
    else if opTk = Ord(tkEq)  then mnem := 'sete al'
    else if opTk = Ord(tkNeq) then mnem := 'setne al'
    else begin Error('Variant compare: unsupported operator'); mnem := ''; end;
  end;
  EmitAsmX64([mnem, 'movzx eax, al']);
end;

procedure EmitSetccFloat(opTk: Integer);
{ setcc after comisd/ucomisd, NaN-correct. comisd sets ZF=PF=CF=1 when unordered
  (a NaN operand); IEEE wants every ordered relation FALSE and <> TRUE. Plain
  unsigned setcc reads only ZF/CF: sete/setb/setbe -> 1, setne -> 0 on NaN. Fold
  in PF (parity=unordered) for ==,!=,<,<=; seta/setae (Gt/Ge, CF=0) are already 0
  on unordered. cl is a free scratch at both float callers (i386 float binop,
  Variant double compare). No form here takes a REX, so the bytes are the
  same in 32- and 64-bit code. }
begin
  if opTk = Ord(tkEq) then
    EmitAsmX64(['sete al', 'setnp cl', 'and al, cl'])
  else if opTk = Ord(tkNeq) then
    EmitAsmX64(['setne al', 'setp cl', 'or al, cl'])
  else if opTk = Ord(tkLt) then
    EmitAsmX64(['setb al', 'setnp cl', 'and al, cl'])
  else if opTk = Ord(tkLe) then
    EmitAsmX64(['setbe al', 'setnp cl', 'and al, cl'])
  else if opTk = Ord(tkGt) then
    begin EmitAsmX64(['seta al']); end
  else if opTk = Ord(tkGe) then
    begin EmitAsmX64(['setae al']); end
  else Error('float compare: unsupported operator');
  EmitAsmX64(['movzx eax, al']);
end;

procedure EmitVarNumCoercePair(vcProc: Integer);
{ rdi = left variant addr, rsi = right variant addr: run BOTH through
  PXXVarNumCoerce and leave the (possibly coerced) addresses back in rdi/rsi.

  The helper returns its argument untouched for every non-stringy tag, so it is
  safe to call on both operands unconditionally -- the CALLER decides WHEN the
  coercion applies, and the two callers disagree, which is why this is a shared
  routine and not inline code at one of them:

    * arithmetic calls it on the numeric path, after the string-vs-string
      dispatch, so `'5' + '3'` still concatenates;
    * comparison calls it BEFORE that dispatch and only when exactly one side is
      stringy, because a stringy pair is a real string comparison.

  One emission, two policies. Writing it twice is how EmitVarBinOp and
  PXXVarBinOpPas drifted apart in the first place. }
begin
  if not VarCoerceScratchSet then
  begin
    BSSSize := AlignTo(BSSSize, 8);
    VarCoerceScratchOff := BSSSize;
    Inc(BSSSize, 48);          { [0]=coerced left, [16]=coerced right, [32]/[40]=saved addrs }
    VarCoerceScratchSet := True;
  end;
  EmitAsmX64(['mov [@glob], rdi', VarCoerceScratchOff + 32]);
  EmitAsmX64(['mov [@glob], rsi', VarCoerceScratchOff + 40]);
  EmitAsmX64(['mov rsi, @glob', VarCoerceScratchOff]);       { dst = scratch A; rdi = left }
  EmitCallProc(vcProc);
  EmitAsmX64(['mov [@glob], rax', VarCoerceScratchOff + 32]);
  EmitAsmX64(['mov rax, @glob', VarCoerceScratchOff + 40, 'mov rdi, [rax]']);
  EmitAsmX64(['mov rsi, @glob', VarCoerceScratchOff + 16]);  { dst = scratch B }
  EmitCallProc(vcProc);
  EmitAsmX64(['mov rsi, rax']);
  EmitAsmX64(['mov rax, @glob', VarCoerceScratchOff + 32, 'mov rdi, [rax]']);
end;

procedure EmitVarBinOp(opTk, resultOff: Integer; isCompare: Boolean);
{ rdi = left variant addr, rsi = right variant addr. Closed double-dispatch:
  both integer-class -> integer op (preserves int); any VT_DOUBLE -> double op.
  isCompare -> Boolean 0/1 in rax; else Variant result at BSS[resultOff], addr in rax. }
var pForceDbl: Integer;
    pIsStr1, pIsStr2, pNumericPath: Integer;
    pLeftStrOk, pNumericPath2, vcProc: Integer;
    pasPlus: Boolean;
    pNoneDone: Integer;
    pNullB, pNullDone: Integer;
    pNvCmpDone, nvProc: Integer;
    pDoneStr1, pDoneStr2, pDoneStr3: Integer;
begin
  AsmScopeBegin;
  pIsStr1 := -1; pIsStr2 := -1;
  pNumericPath := -1;
  pLeftStrOk := -1; pNumericPath2 := -1;
  { Pascal's `+` concatenates only when BOTH operands are stringy; with one
    stringy and one numeric it CONVERTS and adds (`'5' + 3` is 8, FPC 3.2.2
    measured). The either-side test below is Python's rule and is kept for
    NilPy, which reaches this emitter with PyProgramMode on. }
  pasPlus := (not isCompare) and (opTk = Ord(tkPlus)) and (not PyProgramMode);
  pDoneStr1 := -1; pDoneStr2 := -1; pDoneStr3 := -1;
  pNoneDone := -1;
  pNullDone := -1;
  pNvCmpDone := -1;

  { --- PASCAL: a comparison with a no-value operand (VT_EMPTY or VT_NULL) ---
    PXXVarNoValueCmp: Unassigned < Null < any value, each equal only to itself.
    The same helper PXXVarBinOpPas calls on the other five targets, so the
    ordering is one implementation. NilPy keeps the None arm below.
    feature-a-a-variant-has-no-null-tag }
  if isCompare and (not PyProgramMode) then
  begin
    nvProc := FindProc('PXXVarNoValueCmp');
    if nvProc >= 0 then
    begin
      EmitAsmX64([
        'mov rax, [rdi]',
        'test rax, rax']);
      EmitAsmX64(['jz L_nvc']);
      EmitAsmX64(['cmp rax, %', VT_NULL]);
      EmitAsmX64(['jz L_nvc']);
      EmitAsmX64([
        'mov rax, [rsi]',
        'test rax, rax']);
      EmitAsmX64(['jz L_nvc']);
      EmitAsmX64(['cmp rax, %', VT_NULL]);
      EmitAsmX64(['jnz L_nvc_no']);
      EmitAsmX64(['L_nvc:']);
      EmitAsmX64(['mov rdx, %', opTk]);
      EmitCallProc(nvProc);                                   { rax = 0/1 }
      EmitB($E9); pNvCmpDone := CodeLen; EmitI32(0);          { jmp L_all_done }
      EmitAsmX64(['L_nvc_no:']);
    end;
  end;

  { --- None (VT_EMPTY) equality, ahead of every other dispatch ---
    Python's None equals None and NOTHING else. Both the string and the numeric
    arms below read the PAYLOAD, and a None slot's payload is 0, so `x == 0`
    with x None answered True and every falsy number "equalled" None — the
    0-sentinel showing through where it is the answer, and the exact failure the
    sentinel was meant to avoid: `if x == None` fired for a legitimate zero
    (bug-nilpy-none-equals-zero-is-true). Tags settle it without touching a
    payload. }
  if isCompare and ((opTk = Ord(tkEq)) or (opTk = Ord(tkNeq))) then
  begin
    EmitAsmX64([
      'mov rax, [rdi]',
      'mov rcx, [rsi]',
      'test rax, rax']);
    EmitAsmX64(['jz L_none']);
    EmitAsmX64(['test rcx, rcx']);
    EmitAsmX64(['jz L_none']);
    EmitAsmX64(['jmp L_not_none']);
    { L_none: one side is None — equal only when the other is None too }
    EmitAsmX64(['L_none:']);
    EmitAsmX64([
      'cmp rax, rcx',
      'sete al',
      'movzx rax, al']);
    if opTk = Ord(tkNeq) then
    begin
      EmitAsmX64(['xor rax, 1']);
    end;
    EmitB($E9); pNoneDone := CodeLen; EmitI32(0);             { jmp L_all_done }
    { L_not_none: }
    EmitAsmX64(['L_not_none:']);
  end;

  { --- NULL PROPAGATION, ahead of the string dispatch and the coercion ---
    FPC's rule, inherited from OLE and shared with SQL: an ARITHMETIC operator
    with a Null operand yields Null. pxx read VT_EMPTY's payload as 0 and
    carried on, so `Null + 5` was 5 and `Null * 5` was 0 -- a missing value
    silently became a real one, which is the single failure mode Null exists to
    prevent, and every database-shaped program is exposed: a Null column summed
    into a total contributed 0 and the total looked plausible.

    Before the string dispatch because `Null + 'x'` is Null too, and before the
    coercion because a Null is not stringy, so PXXVarNumCoerce would hand it
    back untouched and the numeric dispatch would read the 0 payload.

    Comparison is deliberately excluded and must stay so -- FPC answers False
    for `Null = 5` and True for `Null <> 5`, which the None-equality arm above
    already does.

    VT_EMPTY spells both `Null` and `Unassigned` here, and one tag is enough:
    measured against fpc 3.2.2, `Unassigned + 5` is not 5 either, it is
    Unassigned. FPC propagates both, each as itself. NilPy is excluded at emit
    time -- `None + 5` is a TypeError there, not a value.
    bug-a-null-does-not-propagate-through-variant-arithmetic }
  { VT_NULL joins VT_EMPTY here, and the result is PXXVarNoValueOp's: Unassigned
    wins, else Null, with FPC's three-valued `and`/`or` -- one implementation,
    shared with PXXVarBinOpPas. feature-a-a-variant-has-no-null-tag }
  if (not isCompare) and (not PyProgramMode) and (FindProc('PXXVarNoValueOp') >= 0) then
  begin
    EmitAsmX64([
      'mov rax,[rdi]',
      'test rax,rax']);
    EmitAsmX64(['jz L_null']);
    EmitAsmX64(['cmp rax, %', VT_NULL]);
    EmitAsmX64(['jz L_null']);
    EmitAsmX64([
      'mov rax,[rsi]',
      'test rax,rax']);
    EmitAsmX64(['jz L_null']);
    EmitAsmX64(['cmp rax, %', VT_NULL]);
    EmitAsmX64(['jnz L_not_null']);
    { L_null: result := PXXVarNoValueOp(result slot, left, right, opTk) }
    EmitAsmX64(['L_null:']);
    EmitAsmX64(['mov rdx, rsi', 'mov rsi, rdi']);
    EmitAsmX64(['lea rdi,[@glob]', resultOff]);
    EmitAsmX64(['mov rcx, %', opTk]);
    EmitCallProc(FindProc('PXXVarNoValueOp'));              { rax = result slot }
    EmitB($E9); pNullDone := CodeLen; EmitI32(0);             { jmp L_all_done }
    { L_not_null: }
    EmitAsmX64(['L_not_null:']);
  end;

  { COMPARISON coerces a stringy operand too, by the same rule as arithmetic --
    and it has to happen HERE, before the string dispatch below, because that
    dispatch takes its string arm as soon as EITHER side is stringy and then
    answers "different tags -> not equal". `v(1) = v('1')` answered FALSE where
    FPC answers TRUE: a silent wrong boolean, and the safe-looking one, so a
    filter over variants that arrived from text matched nothing.

    Only when EXACTLY ONE side is stringy -- a RUNTIME property of the tags, so
    the decision is an emitted guard rather than a compile-time one. Both
    stringy is a genuine string comparison ('ab' < 'ac') and must reach the
    dispatch; neither stringy is already numeric. Exactly one is FPC's
    convert-the-text case, and when the text does not parse PXXVarNumCoerce
    raises -- also FPC's answer for `v('ab') = v(2)`. Refusing to compare
    incomparables is a real answer; silently saying "not equal" was not.

    PXXVarBinOpPas (the other five targets) carries the identical rule in Pascal.
    The two implementations have drifted once already; keep them in step.
    bug-a-a-variant-comparison-does-not-coerce-a-stringy-operand }
  if isCompare and (not PyProgramMode) then
  begin
    vcProc := FindProc('PXXVarNumCoerce');
    if vcProc >= 0 then
    begin
      { al := lTag is stringy; cl := rTag is stringy; skip unless they differ.
        `tag - VT_CHAR <= 1` unsigned covers VT_CHAR(5) and VT_STRING(6). }
      EmitAsmX64([
        'mov rax,[rdi]',
        'sub rax, %', VT_CHAR,
        'cmp rax, 1',
        'setbe al',
        'movzx rax, al',
        'mov rcx,[rsi]',
        'sub rcx, %', VT_CHAR,
        'cmp rcx, 1',
        'setbe cl',
        'movzx rcx, cl',
        'cmp rax, rcx']);
      AsmScopeBegin;
      EmitAsmX64(['jz l_no_coerce']);
      EmitVarNumCoercePair(vcProc);
      { L_no_coerce: }
      EmitAsmX64(['l_no_coerce:']);
      AsmScopeEnd;
    end;
  end;

  if isCompare or (opTk = Ord(tkPlus)) then
  begin
    { --- String check --- }
    EmitAsmX64([
      'mov rax, [rdi]',
      'cmp rax, %', VT_STRING]);
    if pasPlus then
    begin
      { Pascal `+`: a NON-stringy left operand settles it — this is not a
        concat, so go straight to the numeric path (which coerces the other
        side if IT is stringy). }
      EmitB($0F); EmitB($84); pLeftStrOk := CodeLen; EmitI32(0);     { je L_left_stringy }
      EmitAsmX64(['cmp rax, %', VT_CHAR]);
      EmitB($0F); EmitB($85); pNumericPath2 := CodeLen; EmitI32(0);  { jne L_numeric_path }
      Patch32(pLeftStrOk, CodeLen - (pLeftStrOk + 4));               { L_left_stringy }
    end
    else
    begin
      EmitB($0F); EmitB($84); pIsStr1 := CodeLen; EmitI32(0);   { je L_is_str_op }
      EmitAsmX64(['cmp rax, %', VT_CHAR]);
      EmitB($0F); EmitB($84); pIsStr2 := CodeLen; EmitI32(0);   { je L_is_str_op }
    end;

    EmitAsmX64([
      'mov rax, [rsi]',
      'cmp rax, %', VT_STRING]);
    AsmScopeBegin;
    EmitAsmX64(['jz l_is_str_op']);
    EmitAsmX64(['cmp rax, %', VT_CHAR]);
    EmitAsmX64(['jz l_is_str_op']);

    { If we reach here, neither side is stringy -> go to numeric path }
    EmitB($E9); pNumericPath := CodeLen; EmitI32(0);          { jmp L_numeric_path }

    { L_is_str_op }
    if pIsStr1 >= 0 then Patch32(pIsStr1, CodeLen - (pIsStr1 + 4));
    if pIsStr2 >= 0 then Patch32(pIsStr2, CodeLen - (pIsStr2 + 4));
    EmitAsmX64(['l_is_str_op:']);
    AsmScopeEnd;

    if isCompare then
    begin
      { Compare tags first }
      EmitAsmX64([
        'mov rax, [rdi]',
        'mov rcx, [rsi]']);
      
      EmitAsmX64(['cmp rax, %', VT_CHAR]);
      EmitAsmX64(['jz short pLhsOk']);
      EmitAsmX64(['cmp rax, %', VT_STRING]);
      EmitAsmX64(['jnz L_diff_tags']);
      
      { L_lhs_ok }
      EmitAsmX64(['pLhsOk:']);
      EmitAsmX64(['cmp rcx, %', VT_CHAR]);
      EmitAsmX64(['jz short pRhsOk']);
      EmitAsmX64(['cmp rcx, %', VT_STRING]);
      EmitAsmX64(['jnz L_diff_tags']);
      
      { L_rhs_ok }
      EmitAsmX64(['pRhsOk:']);

      { Extract LHS details from rdi }
      EmitAsmX64([
        'push rsi',
        'mov rax, [rdi]',
        'cmp rax, %', VT_STRING]);
      EmitAsmX64(['jz short pLhsStrCmp']);
      EmitAsmX64(['cmp rax, %', VT_CHAR]);
      EmitAsmX64(['jz short pLhsCharCmp']);
      
      EmitAsmX64([
        'xor esi, esi',
        'xor edx, edx']);
      EmitAsmX64(['jmp short pLhsDoneCmp']);
      
      EmitAsmX64(['pLhsCharCmp:']);
      EmitAsmX64(['lea rsi, [rdi+8]']);
      EmitAsmX64(['mov rdx, 1']);
      EmitAsmX64(['jmp short pLhsDoneCmp']);
      
      EmitAsmX64(['pLhsStrCmp:']);
      EmitAsmX64(['mov rsi, [rdi+8]']);
      EmitAsmX64(['test rsi, rsi']);
      EmitAsmX64(['jz short pLhsNilCmp']);
      EmitAsmX64(['mov rdx, [rsi-8]']);
      EmitAsmX64(['jmp short pLhsDoneCmp']);
      EmitAsmX64(['pLhsNilCmp:']);
      EmitAsmX64([
        'xor esi, esi',
        'xor edx, edx']);
      
      EmitAsmX64(['pLhsDoneCmp:']);

      { Pop RHS Variant address to r8 }
      EmitAsmX64(['pop r8']);

      { Extract RHS details from r8 }
      EmitAsmX64([
        'mov eax, [r8]',
        'cmp rax, %', VT_STRING]);
      EmitAsmX64(['jz short pRhsStrCmp']);
      EmitAsmX64(['cmp rax, %', VT_CHAR]);
      EmitAsmX64(['jz short pRhsCharCmp']);
      
      EmitAsmX64([
        'xor edi, edi',
        'xor r9d, r9d']);
      EmitAsmX64(['jmp short pRhsDoneCmp']);
      
      EmitAsmX64(['pRhsCharCmp:']);
      EmitAsmX64(['lea rdi, [r8+8]']);
      EmitB($41); EmitB($C7); EmitB($C1); EmitI32(1);           { mov r9d, 1 }
      EmitAsmX64(['jmp short pRhsDoneCmp']);
      
      EmitAsmX64(['pRhsStrCmp:']);
      EmitAsmX64(['mov rdi, [r8+8]']);
      EmitAsmX64(['test rdi, rdi']);
      EmitAsmX64(['jz short pRhsNilCmp']);
      EmitAsmX64(['mov r9, [rdi-8]']);
      EmitAsmX64(['jmp short pRhsDoneCmp']);
      EmitAsmX64(['pRhsNilCmp:']);
      EmitAsmX64([
        'xor edi, edi',
        'xor r9d, r9d']);
      
      EmitAsmX64(['pRhsDoneCmp:']);

      { Compare }
      EmitAsmX64([
        'mov rcx, rdx',
        'cmp rdx, r9',
        'jbe short .min',
        'mov rcx, r9',
      '.min:',
        'test rcx, rcx',
        'jz short varCmpTail']);
      EmitBytesOrder;
      EmitAsmX64([
        'je short varCmpTail',
        'jmp short varCmpOut',
      'varCmpTail:',
        'cmp rdx, r9',
      'varCmpOut:']);
      EmitSetcc(opTk, False);
      EmitB($E9); pDoneStr2 := CodeLen; EmitI32(0);             { jmp L_done_str }

      { L_diff_tags }
      EmitAsmX64(['L_diff_tags:']);
      if opTk = Ord(tkNeq) then
        MovRaxImm(1)
      else
        MovRaxImm(0);
      EmitB($E9); pDoneStr1 := CodeLen; EmitI32(0);             { jmp L_done_str }
    end
    else
    begin
      { LHS string/char details from rdi -> r8 (data), r9 (len) }
      EmitAsmX64([
        'mov rax, [rdi]',
        'cmp rax, %', VT_STRING]);
      EmitAsmX64(['jz short pLhsStrConcat']);
      EmitAsmX64(['cmp rax, %', VT_CHAR]);
      EmitAsmX64(['jz short pLhsCharConcat']);
      
      EmitAsmX64([
        'xor r8, r8',
        'xor r9, r9']);
      EmitAsmX64(['jmp short pLhsDoneConcat']);
      
      EmitAsmX64(['pLhsCharConcat:']);
      EmitAsmX64(['lea r8, [rdi+8]']);
      EmitAsmX64(['mov r9, 1']);
      EmitAsmX64(['jmp short pLhsDoneConcat']);
      
      EmitAsmX64(['pLhsStrConcat:']);
      EmitAsmX64(['mov rax, [rdi+8]']);
      EmitAsmX64(['test rax, rax']);
      EmitAsmX64(['jz short pLhsNilConcat']);
      EmitAsmX64(['mov rcx, [rax-8]']);
      EmitAsmX64([
        'mov r8, rax',
        'mov r9, rcx']);
      EmitAsmX64(['jmp short pLhsDoneConcat']);
      
      EmitAsmX64(['pLhsNilConcat:']);
      EmitAsmX64([
        'xor r8, r8',
        'xor r9, r9']);
      
      EmitAsmX64(['pLhsDoneConcat:']);

      { RHS string/char details from rsi -> r10 (data), r11 (len) }
      EmitAsmX64([
        'mov rax, [rsi]',
        'cmp rax, %', VT_STRING]);
      EmitAsmX64(['jz short pRhsStrConcat']);
      EmitAsmX64(['cmp rax, %', VT_CHAR]);
      EmitAsmX64(['jz short pRhsCharConcat']);
      
      EmitAsmX64([
        'xor r10, r10',
        'xor r11, r11']);
      EmitAsmX64(['jmp short pRhsDoneConcat']);
      
      EmitAsmX64(['pRhsCharConcat:']);
      EmitAsmX64(['lea r10, [rsi+8]']);
      EmitAsmX64(['mov r11, 1']);
      EmitAsmX64(['jmp short pRhsDoneConcat']);
      
      EmitAsmX64(['pRhsStrConcat:']);
      EmitAsmX64(['mov rax, [rsi+8]']);
      EmitAsmX64(['test rax, rax']);
      EmitAsmX64(['jz short pRhsNilConcat']);
      EmitAsmX64(['mov rcx, [rax-8]']);
      EmitAsmX64([
        'mov r10, rax',
        'mov r11, rcx']);
      EmitAsmX64(['jmp short pRhsDoneConcat']);
      
      EmitAsmX64(['pRhsNilConcat:']);
      EmitAsmX64([
        'xor r10, r10',
        'xor r11, r11']);

      EmitAsmX64(['pRhsDoneConcat:']);

      EmitAsmX64([
        'mov rsi, r8',
        'mov rdi, r9',
        'mov rdx, r10',
        'mov rcx, r11']);
      IREmitCodeCall(AnsiStrConcatAddr);

      EmitAsmX64(['push rax']);
      EmitAsmX64(['lea rax,[@glob]', resultOff]);
      EmitVariantClear;
      EmitAsmX64(['pop rcx']);
      EmitAsmX64([
        'mov qword [rax],%', VT_STRING,
        'mov [rax+8],rcx']);

      EmitB($E9); pDoneStr3 := CodeLen; EmitI32(0);             { jmp L_done_str }
    end;

  { L_numeric_path }
  if pNumericPath >= 0 then
    Patch32(pNumericPath, CodeLen - (pNumericPath + 4));
  if pNumericPath2 >= 0 then
    Patch32(pNumericPath2, CodeLen - (pNumericPath2 + 4));
  end;

  { A stringy operand is CONVERTED to a number before the numeric dispatch below
    reads its payload -- see EmitVarNumCoercePair. Comparison has its own,
    guarded, call to the same helper further up (it has to run before the
    string-vs-string dispatch, which this one deliberately sits after so that
    `'5' + '3'` still reaches the concat arm).

    NilPy is excluded at EMIT time (PyProgramMode): Python's rules for these
    pairs are different in every case ('5' * 3 is '555', '5' + 3 is a
    TypeError), and its own lowering handles them before this emitter sees
    them. Skipped when the helper is absent -- a program that pulls no builtin
    unit keeps the old behaviour rather than failing to compile.
    bug-p-variant-arithmetic-on-a-string-reads-the-payload-as-a-number }
  if (not isCompare) and (not PyProgramMode) then
  begin
    vcProc := -1;
    if not (TTokenKind(opTk) in [tkPlus, tkMinus, tkStar, tkSlash]) then vcProc := FindProc('PXXVarIntCoerce');
    if vcProc < 0 then vcProc := FindProc('PXXVarNumCoerce');
    if vcProc >= 0 then EmitVarNumCoercePair(vcProc);
  end;

  { '/' is real division: always Double, like Pascal — skip the integer path. }
  pForceDbl := -1;
  if (not isCompare) and (opTk = Ord(tkSlash)) then
  begin
    EmitB($E9); pForceDbl := CodeLen; EmitI32(0);          { jmp Ldouble }
  end;
  EmitAsmX64([
    'mov rax,[rdi]',                       { (lTag) }
    'cmp rax, %', VT_DOUBLE]);
  EmitAsmX64(['jz Ldouble']);
  EmitAsmX64(['mov rax,[rsi]']); { (rTag) }
  EmitAsmX64(['cmp rax, %', VT_DOUBLE]);
  EmitAsmX64(['jz Ldouble']);

  { both integer-class }
  EmitAsmX64([
    'mov rax,[rdi+8]',
    'mov rcx,[rsi+8]']);
  if isCompare then
  begin
    EmitAsmX64(['cmp rax,rcx']);
    EmitSetcc(opTk, True);
  end
  else
  begin
    { div/mod need the SAME pre-divide zero check an ordinary integer divide
      gets -- the divisor is already in rcx, which is exactly what
      EmitDivZeroCheckX64 expects. Without it a variant `1 div 0` reached a raw
      idiv and died on SIGFPE with a core dump: uncatchable, no message, while
      the identical program on plain Integers raised EDivByZero and its `except`
      ran. FPC raises for both.
      bug-a-a-variant-div-by-zero-sigfpes-or-answers-garbage }
    if (opTk = Ord(tkDiv)) or (opTk = Ord(tkMod)) then
      EmitDivZeroCheckX64;
    if      opTk = Ord(tkPlus)  then begin EmitAsmX64(['add rax, rcx']); end
    else if opTk = Ord(tkMinus) then begin EmitAsmX64(['sub rax, rcx']); end
    else if opTk = Ord(tkStar)  then begin EmitAsmX64(['imul rax,rcx']); end
    else if opTk = Ord(tkDiv)   then begin EmitAsmX64(['cqo', 'idiv rcx']); end   { quotient in rax }
    else if opTk = Ord(tkMod)   then begin EmitAsmX64(['cqo', 'idiv rcx', 'mov rax, rdx']); end   { the remainder }
    else if opTk = Ord(tkSlash) then { dead code: '/' is force-jumped to the double path above }
    { Bitwise ops on variant ints. Python leans on these for machine-word
      masking (`v & 0xFFFFFFFFFFFFFFFF` normalising a cell to 64 bits), and a
      soft-typed stack means the operand is a variant, not a static int.
      The shift count is already in rcx, so cl is the low byte. `shr` is
      LOGICAL under Pascal (shr) and ARITHMETIC under NilPy (sar): Python's >>
      on a negative int sign-extends, Pascal's `shr` does not, and a Variant
      must answer what the same operator answers on a static operand of the
      same language. Split on PyProgramMode, the same seam `pasPlus` above
      uses. A float operand never reaches here — it is diverted to the double
      path above, where a bitwise op is correctly rejected, as in Python.
      bug-a-variant-shr-is-arithmetic-where-static-shr-is-logical }
    else if opTk = Ord(tkAnd)   then begin EmitAsmX64(['and rax, rcx']); end
    else if opTk = Ord(tkOr)    then begin EmitAsmX64(['or rax, rcx']); end
    else if opTk = Ord(tkXor)   then begin EmitAsmX64(['xor rax, rcx']); end
    else if opTk = Ord(tkShl)   then begin EmitAsmX64(['shl rax, cl']); end
    else if opTk = Ord(tkShr)   then
    begin
      EmitB($48); EmitB($D3);
      if PyProgramMode then EmitB($F8) else EmitB($E8);   { sar / shr  rax,cl }
    end
    else Error('Variant arithmetic: unsupported operator (string pending)');
    { too large for 64 bits: a Double, as in FPC (the other targets:
      PXXVarBinOpPas). bug-p-variant-integer-arithmetic-wraps }
    if (not PyProgramMode) and (TTokenKind(opTk) in [tkPlus, tkMinus, tkStar]) then
      EmitAsmX64(['jo Ldouble']);
    EmitAsmX64(['lea rdx,[@glob]', resultOff]);
    if (not PyProgramMode) and
       ((opTk = Ord(tkAnd)) or (opTk = Ord(tkOr)) or (opTk = Ord(tkXor))) then
    begin
      { two Booleans under and/or/xor stay a Boolean, as in FPC (the other
        targets: PXXVarBinOpPas). bug-p-boolean-operators-on-variants-answer-numbers }
      EmitAsmX64(['mov rcx,rax']);
      EmitAsmX64(['mov rax,[rdi]']);
      EmitAsmX64(['cmp rax, %', VT_BOOL]);
      EmitAsmX64(['jnz short Lvbint']);
      EmitAsmX64(['mov rax,[rsi]']);
      EmitAsmX64(['cmp rax, %', VT_BOOL]);
      EmitAsmX64(['jnz short Lvbint']);
      EmitAsmX64(['mov qword [rdx],%', VT_BOOL]);
      EmitAsmX64(['and rcx, 1']);           { True went in as -1 }
      EmitAsmX64(['jmp short Lvbset']);
      EmitAsmX64(['Lvbint:']);
      EmitAsmX64(['mov qword [rdx],%', VT_INT64]);
      EmitAsmX64(['Lvbset:']);
      EmitAsmX64(['mov [rdx+8],rcx']);
    end
    else
    EmitAsmX64([
      'mov qword [rdx],%', VT_INT64,
      'mov [rdx+8],rax']);
    EmitAsmX64(['mov rax,rdx']);
  end;
  EmitAsmX64(['jmp Ldone']);

  { Ldouble: load both operands into xmm0/xmm1 }
  EmitAsmX64(['Ldouble:']);
  if pForceDbl >= 0 then Patch32(pForceDbl, CodeLen - (pForceDbl + 4));
  EmitAsmX64(['mov rax,[rdi]']);
  EmitAsmX64(['cmp rax, %', VT_DOUBLE]);
  EmitAsmX64(['jnz short Lli']);
  EmitAsmX64(['movsd xmm0,[rdi+8]']);
  EmitAsmX64(['jmp short Lldone']);
  EmitAsmX64(['Lli:']);
  EmitAsmX64(['cvtsi2sd xmm0, qword [rdi+8]']);
  EmitAsmX64(['Lldone:']);
  EmitAsmX64(['mov rax,[rsi]']);
  EmitAsmX64(['cmp rax, %', VT_DOUBLE]);
  EmitAsmX64(['jnz short Lri']);
  EmitAsmX64(['movsd xmm1,[rsi+8]']);
  EmitAsmX64(['jmp short pRd']);
  EmitAsmX64(['Lri:']);
  EmitAsmX64(['cvtsi2sd xmm1, qword [rsi+8]']);
  EmitAsmX64(['pRd:']);
  if isCompare then
  begin
    EmitAsmX64(['comisd xmm0,xmm1']);
    EmitSetccFloat(opTk);
  end
  else if (opTk = Ord(tkDiv)) or (opTk = Ord(tkMod)) or
          (opTk = Ord(tkAnd)) or (opTk = Ord(tkOr)) or (opTk = Ord(tkXor)) or
          (opTk = Ord(tkShl)) or (opTk = Ord(tkShr)) then
  begin
    { A BITWISE op (& | ^ << >>) reached the double path, so one operand is a
      float variant. Python raises TypeError for `1.5 & 2` rather than
      truncating; under NilPy, do the same via the shared abort stub (message +
      exit_group(219), the print+Halt convention pylib's PyTypeError uses — these
      runtime type errors abort, not catchable). The stub never returns.
      div/mod keep Pascal truncation semantics below (a deliberate deviation,
      not this bug). Non-NilPy Variant code keeps the old truncation for every
      op. bug-nilpy-bitwise-on-float-variant-truncates. }
    if isNilPy and ((opTk = Ord(tkAnd)) or (opTk = Ord(tkOr)) or
                    (opTk = Ord(tkXor)) or (opTk = Ord(tkShl)) or
                    (opTk = Ord(tkShr))) then
    begin
      IREmitCodeCall(PyBitFloatErrStubAddr);
      { never returns; the truncation below is skipped }
    end
    else
    begin
    { div/mod and the BITWISE ops are integer operators: make both double
      operands integral, apply, store VT_INT64.
      The two differ in HOW: div/mod TRUNCATE (Pascal's rule for those
      operators), while a bitwise op ROUNDS, because FPC rounds a float variant
      before a bitwise op — `v(1.5) and v(10)` is 2 there, and truncating
      answered 0. cvtsd2si ($2D) rounds under the default MXCSR mode, which is
      round-half-to-even, the same rule FPC's Round uses. The runtime twin
      (VarBitwiseInt in builtinheap.pas, used by every other target) makes the
      same split with Round vs Trunc.
      bug-a-not-on-an-integer-variant-answers-a-boolean }
    if (opTk = Ord(tkDiv)) or (opTk = Ord(tkMod)) then
    begin
      EmitAsmX64([
        'cvttsd2si rax, xmm0',
        'cvttsd2si rcx, xmm1']);
    end
    else
    begin
      EmitAsmX64(['cvtsd2si rax, xmm0']);
      EmitAsmX64(['cvtsd2si rcx, xmm1']);
    end;
    if      opTk = Ord(tkAnd) then begin EmitAsmX64(['and rax,rcx']); end
    else if opTk = Ord(tkOr)  then begin EmitAsmX64(['or rax, rcx']); end
    else if opTk = Ord(tkXor) then begin EmitAsmX64(['xor rax,rcx']); end
    else if opTk = Ord(tkShl) then begin EmitAsmX64(['shl rax,cl']); end
    else if opTk = Ord(tkShr) then
    begin
      EmitB($48); EmitB($D3);
      if PyProgramMode then EmitB($F8) else EmitB($E8);   { sar / shr rax,cl }
    end
    else begin
    { The double arm has its OWN idiv and needs the same guard as the integer
      one -- `v(1.5) div v(0.0)` truncates to 1 div 0 and SIGFPE'd here after
      the integer path was already fixed. Divisor is in rcx by then, which is
      what EmitDivZeroCheckX64 expects.
      bug-a-a-variant-div-by-zero-sigfpes-or-answers-garbage }
    EmitDivZeroCheckX64;
    EmitAsmX64(['cqo', 'idiv rcx']);
    if opTk = Ord(tkMod) then begin EmitAsmX64(['mov rax,rdx']); end; { (remainder) }
    end;
    EmitAsmX64(['lea rdx,[@glob]', resultOff]);
    EmitAsmX64([
      'mov qword [rdx],%', VT_INT64,
      'mov [rdx+8],rax']);
    EmitAsmX64(['mov rax,rdx']);
    end;   { close the NilPy-bitwise-raise vs truncate split }
  end
  else
  begin
    if      opTk = Ord(tkPlus)  then begin EmitAsmX64(['addsd xmm0, xmm1']); end { addsd }
    else if opTk = Ord(tkMinus) then begin EmitAsmX64(['subsd xmm0, xmm1']); end { subsd }
    else if opTk = Ord(tkStar)  then begin EmitAsmX64(['mulsd xmm0, xmm1']); end { mulsd }
    else if opTk = Ord(tkSlash) then begin EmitAsmX64(['divsd xmm0, xmm1']); end { divsd ('/' real division) }
    else Error('Variant arithmetic: unsupported operator');
    EmitAsmX64(['movq rax,xmm0']);
    EmitAsmX64(['lea rdx,[@glob]', resultOff]);
    EmitAsmX64([
      'mov qword [rdx],%', VT_DOUBLE,
      'mov [rdx+8],rax']);
    EmitAsmX64(['mov rax,rdx']);
  end;

  { Ldone: }
  EmitAsmX64(['Ldone:']);

  { L_done_str: }
  if isCompare or (opTk = Ord(tkPlus)) then
  begin
    if isCompare then
    begin
      Patch32(pDoneStr1, CodeLen - (pDoneStr1 + 4));
      Patch32(pDoneStr2, CodeLen - (pDoneStr2 + 4));
    end
    else
    begin
      Patch32(pDoneStr3, CodeLen - (pDoneStr3 + 4));
    end;
  end;

  { L_all_done — the None-equality arm above jumps straight here }
  if pNoneDone >= 0 then Patch32(pNoneDone, CodeLen - (pNoneDone + 4));
  if pNullDone >= 0 then Patch32(pNullDone, CodeLen - (pNullDone + 4));
  if pNvCmpDone >= 0 then Patch32(pNvCmpDone, CodeLen - (pNvCmpDone + 4));
  AsmScopeEnd;
end;

procedure EmitWriteCStr;
{ rax = pointer to NUL-terminated chars (a PChar). Compute its length and write
  it to stdout. x86-64 only — the targets that lack a hosted write syscall never
  reach a write path. Fully expressed through the EmitAsmX64 text assembler,
  including the strlen scan loop (back/forward label jumps). }
begin
  EmitAsmX64(['mov rsi, rax',        { rsi = buffer (kept for the write) }
              'xor rcx, rcx',        { rcx = length }
              'scan:',
              'cmp byte [rax], 0',   { rax = scan cursor, starts at buffer }
              'je done',
              'inc rax',
              'inc rcx',
              'jmp scan',
              'done:',
              'mov rdx, rcx',        { rdx = count }
              'mov rax, %', SYS_WRITE,
              'mov rdi, %', STDOUT,
              'syscall']);
end;

{ -O3 in-tree XMM fusion (x86-64, feature-opt-float-intree-xmm-fusion).
  The IR value model carries a double as its raw bits in rax, so each float
  IR_BINOP normally round-trips both operands through GPRs and the stack:
  movq xmm<-rax, op, movq rax<-xmm, per node. For a pure float arithmetic
  subtree that is call-free, we instead evaluate the whole tree directly into
  xmm2..xmm6, keeping intermediates resident (no push/pop / movq transit), and
  bridge to rax only once at the root. Arithmetic runs in double exactly as the
  scalar path does, so results are bit-identical — this is a transfer-count win
  only. Guarded by OptLevel>=3 (so -O0/-O2 stay byte-identical for self-host);
  promote to -O2 per-pass after the full gate. }
function FloatArithNode(node: Integer): Boolean;
var op: TTokenKind;
begin
  FloatArithNode := False;
  if node < 0 then Exit;
  if IRKind[node] <> IR_BINOP then Exit;
  if not TypeIsFloat(IntToTypeKind(IRTk[node])) then Exit;
  op := IntToTokenKind(IRC[node]);
  FloatArithNode := (op = tkPlus) or (op = tkMinus) or (op = tkStar) or (op = tkSlash);
end;

{ Top xmm index a subtree needs when its result targets xmm<dst>. A float-arith
  binop puts its left in xmm<dst> and its right in xmm<dst+1>, so register
  pressure grows only down right spines; a leaf occupies just xmm<dst>. }
function FloatTreeMaxReg(node, dst: Integer): Integer;
var l, r: Integer;
begin
  if FloatArithNode(node) then
  begin
    l := FloatTreeMaxReg(IRA[node], dst);
    r := FloatTreeMaxReg(IRB[node], dst + 1);
    if l >= r then FloatTreeMaxReg := l else FloatTreeMaxReg := r;
  end
  else
    FloatTreeMaxReg := dst;
end;

{ Eligible: root is a float-arith binop, the whole subtree is side-effect- and
  call-free (caller-saved xmm2..xmm6 must survive across every leaf's emission),
  and register need fits xmm2..xmm6 (dst<=5 so the deepest op's xmm<dst+1><=6). }
function FloatTreeFits(node: Integer): Boolean;
begin
  FloatTreeFits := FloatArithNode(node) and ScratchSafeSubtree(node)
                   and (FloatTreeMaxReg(node, 2) <= 6);
end;

{ The xmm8..13 register holding a float tree LEAF, or 0 when the leaf is not a
  load of a resident Double. The fused tree reads such a leaf straight from its
  resident register: EmitLoadVar would put it in xmm0 first and the tree would
  then copy xmm0 on, and those two moves per operand sat on the loop-carried
  dependency path. Measured 2026-09-25 by hand-editing mandelbrot's -O3 loop,
  the copy chains alone were -O3's largest remaining gap to fpc -O2 (2.1x ->
  about 1.4x). feature-opt-double-code-is-2-to-4x-fpc-and-o3-already-halves-it }
function FloatResidentLeafXmm(node: Integer): Integer;
begin
  FloatResidentLeafXmm := 0;
  if node < 0 then Exit;
  if IRKind[node] <> IR_LOAD_SYM then Exit;
  if Syms[IRA[node]].IsArray then Exit;
  if not ((Syms[IRA[node]].Kind = skLocal) or (Syms[IRA[node]].Kind = skParam)) then Exit;
  FloatResidentLeafXmm := FloatResidentXmmOf(IRA[node]);
end;

procedure EmitFloatTree(node, dst: Integer);
var op: TTokenKind; idx, rx: Integer;
begin
  if FloatArithNode(node) then
  begin
    EmitFloatTree(IRA[node], dst);      { left  -> xmm<dst>   }
    rx := FloatResidentLeafXmm(IRB[node]);
    if rx = 0 then
      EmitFloatTree(IRB[node], dst + 1);  { right -> xmm<dst+1> }
    op := IntToTokenKind(IRC[node]);
    { the right operand: the resident register, else xmm<dst+1> }
    if rx = 0 then rx := dst + 1;
    case op of
      tkPlus:  EmitAsmX64(['addsd %xmm, %xmm', dst, rx]);
      tkMinus: EmitAsmX64(['subsd %xmm, %xmm', dst, rx]);
      tkStar:  EmitAsmX64(['mulsd %xmm, %xmm', dst, rx]);
      tkSlash: EmitAsmX64(['divsd %xmm, %xmm', dst, rx]);
    end;
    Exit;
  end;

  { leaf }
  rx := FloatResidentLeafXmm(node);
  if rx <> 0 then
  begin
    EmitAsmX64(['movaps %xmm, %xmm', dst, rx]);           { xmm<dst> := resident }
  end
  else if (IRKind[node] = IR_LOAD_SYM) and (not Syms[IRA[node]].IsArray) and
     TypeIsFloat(Syms[IRA[node]].TypeKind) and
     ((Syms[IRA[node]].Kind = skLocal) or (Syms[IRA[node]].Kind = skParam) or
      (Syms[IRA[node]].Kind = skGlobal)) then
  begin
    idx := IRA[node];
    EmitLoadVar(idx);                                   { float sym -> xmm0 }
    EmitAsmX64(['movaps %xmm, xmm0', dst]);
  end
  else if TypeIsFloat(IntToTypeKind(IRTk[node])) then
  begin
    IREmitNode(node);                                   { float value bits -> rax }
    EmitAsmX64(['movq %xmm, rax', dst]);
  end
  else
  begin
    IREmitNode(node);                                   { integer value -> rax }
    EmitCvtSi2SdOrU64(dst, 0, IntToTypeKind(IRTk[node]));{ cvtsi2sd xmm<dst>, rax (u64-aware) }
  end;
end;

{ -O3 regcall phase 3 (caller-side, feature-callconv-register-args): an
  internal-call argument whose emission is a side-effect-free rax/xmm0-only
  leaf can be loaded DIRECTLY into its SysV argument register — when EVERY
  argument of the call qualifies, the whole push/pop round-trip disappears
  (eval left-to-right, `mov <argreg>, rax` after each; a leaf's emission
  never touches an argument register, so earlier loads survive). Any
  non-leaf argument anywhere in the call falls the whole call back to the
  proven push/pop path: leaves are order-invisible (no side effects), but a
  call-bearing sibling could write a variable a deferred/early leaf reads,
  so mixing orders is only safe when nothing in the list has effects.
  Excluded: args needing the tyAnsiString conversion helpers (they emit
  calls), fixed-array syms (address semantics), tyVariant (oversized). }
function CallArgDirectLoadable(n: Integer): Boolean;
var si: Integer; tk: TTypeKind;
begin
  CallArgDirectLoadable := False;
  if n < 0 then Exit;
  case IRKind[n] of
    IR_CONST_INT, IR_CONST_STR, IR_CONST_DATA, IR_PROCADDR:
      CallArgDirectLoadable := True;
    IR_LOAD_SYM:
      begin
        si := IRA[n];
        if si < 0 then Exit;
        tk := Syms[si].TypeKind;
        if Syms[si].IsArray then
          { a dynarray handle load is a plain pointer read; fixed arrays
            (address / copy semantics) stay on the general path }
          CallArgDirectLoadable := Syms[si].ArrLen = -1
        else
          CallArgDirectLoadable :=
            TypeIsOrdinal(tk) or TypeIsFloat(tk) or
            (tk = tyPointer) or (tk = tyClass) or
            (tk = tyAnsiString) or (tk = tyString);
      end;
  end;
end;

{ Slice 2: may this argument's evaluation be DEFERRED until after the complex
  siblings ran? True for immutable leaves (consts, proc addrs) and for loads
  of locals/by-value params whose address is never taken in this body — no
  pointer to them exists, so no call a sibling makes can write them (a nested-
  routine capture would surface as an IR_LEA at its call sites). Globals and
  by-ref derefs stay position-ordered: any call can write those. }
function ArgSymAddrClean(si: Integer): Boolean;
var k: Integer; taken: Boolean;
begin
  for k := 0 to PaScanCount - 1 do
    if PaScanSym[k] = si then
    begin
      ArgSymAddrClean := not PaScanTaken[k];
      Exit;
    end;
  { cache full: the safe answer, without the body scan it would discard
    (a scan per argument of every call in a big function was most of a
    gimple-match compile) }
  if PaScanCount >= 64 then begin ArgSymAddrClean := False; Exit; end;
  taken := SymSlotEscapes(si);
  PaScanSym[PaScanCount] := si;
  PaScanTaken[PaScanCount] := taken;
  Inc(PaScanCount);
  ArgSymAddrClean := not taken;
end;

function CallArgDeferrable(n: Integer): Boolean;
var si: Integer;
begin
  CallArgDeferrable := False;
  if not CallArgDirectLoadable(n) then Exit;
  case IRKind[n] of
    IR_CONST_INT, IR_CONST_STR, IR_CONST_DATA, IR_PROCADDR:
      CallArgDeferrable := True;
    IR_LOAD_SYM:
      begin
        si := IRA[n];
        if ((Syms[si].Kind = skLocal) or
            ((Syms[si].Kind = skParam) and not Syms[si].IsRef)) then
          CallArgDeferrable := ArgSymAddrClean(si);
      end;
  end;
end;

{ A C call's register argument that loads straight into its SysV register,
  with no `rax; push; ... pop <reg>` round trip: an integer constant, a C
  string literal's address (IR_CONST_DATA), a
  plain scalar local or by-value parameter whose address is never taken
  (ArgSymAddrClean: no sibling argument's call can write it), or the address
  of a plain local. Such an argument has no side effects and reads nothing a
  sibling can change, so it is loaded after the others are popped, and C
  leaves the order of argument evaluation unspecified. Its load touches only
  its own register. A body that mentions `volatile` keeps the old order.
  feature-c-toybox-size-gap-literal-headers-call-realign-no-regalloc }
function CArgRegDirect(n: Integer): Boolean;
var si, sz: Integer; tk: TTypeKind;
begin
  Result := False;
  if (n < 0) or (not CBodyCompiling) or (TargetKernel = KERNEL_WINDOWS) then Exit;
  case IRKind[n] of
    IR_CONST_INT:
      Result := True;
    IR_CONST_DATA:
      Result := IRIVal[n] >= 0;   { a C string literal; not a dataref sentinel }
    IR_LOAD_SYM:
      begin
        si := IRA[n];
        if (si < 0) or Syms[si].IsArray or CBodyMentionsVolatile then Exit;
        if not ((Syms[si].Kind = skLocal) or
                ((Syms[si].Kind = skParam) and not Syms[si].IsRef)) then Exit;
        tk := Syms[si].TypeKind;
        if not (TypeIsOrdinal(tk) or (tk = tyPointer)) or TypeIsFloat(tk) or
           TypeIsInt128(tk) then Exit;
        sz := TypeSlotSize(tk);
        if not ((sz = 1) or (sz = 2) or (sz = 4) or (sz = 8)) then Exit;
        Result := ArgSymAddrClean(si);
      end;
    IR_LEA:
      begin
        si := IRA[n];
        if (si < 0) or (Syms[si].Kind <> skLocal) then Exit;
        if Syms[si].IsArray and (Syms[si].ArrLen = -1) then Exit;
        if (Syms[si].TypeKind = tyAnsiString) and not Syms[si].IsArray then Exit;
        if ABIParamSlotHoldsValueAddr(si) then Exit;
        Result := True;
      end;
  end;
end;

{ A pointer that CArgRegDirectLoad loads exactly as IREmitNode would: a plain
  (non-array) 8-byte pointer local or by-value parameter of a C body. }
function X64PlainPtrSym(si: Integer): Boolean;
begin
  X64PlainPtrSym := (si >= 0) and (not Syms[si].IsArray) and
    (Syms[si].TypeKind = tyPointer) and (TypeSlotSize(tyPointer) = 8) and
    ((Syms[si].Kind = skLocal) or ((Syms[si].Kind = skParam) and not Syms[si].IsRef));
end;

{ Load a CArgRegDirect argument into register `reg` (encoder numbering), the
  same 64-bit value IREmitNode would leave in rax: MovRaxImm's forms for a
  constant, EmitLoadVar's extension for a load, IR_LEA's lea for an address. }
procedure CArgRegDirectLoad(n, reg: Integer);
var si, sz, rreg: Integer; tk: TTypeKind; v: Int64;
begin
  case IRKind[n] of
    IR_CONST_INT:
      begin
        v := IRIVal[n];
        if v = 0 then EmitAsmX64(['xor %r32, %r32', reg, reg])
        else if (v > 0) and (v <= $FFFFFFFF) then EmitAsmX64(['mov %r32, %', reg, v])
        else if (v >= -2147483648) and (v <= 2147483647) then EmitAsmX64(['mov %r64, %', reg, v])
        else
        begin
          if reg >= 8 then EmitB($49) else EmitB($48);
          EmitB($B8 + (reg and 7)); EmitI64(v);               { movabs reg, imm64 }
        end;
      end;
    IR_LOAD_SYM:
      begin
        si := IRA[n];
        rreg := ResidentRegOf(si);
        if rreg <> 0 then
        begin
          EmitAsmX64(['mov %r64, %r64', reg, rreg]);
          Exit;
        end;
        tk := Syms[si].TypeKind;
        sz := TypeSlotSize(tk);
        if sz = 1 then
        begin
          if TypeSigned(tk) then EmitAsmX64(['movsx %r64, byte [rbp+%]', reg, Syms[si].Offset])
          else EmitAsmX64(['movzx %r64, byte [rbp+%]', reg, Syms[si].Offset]);
        end
        else if sz = 2 then
        begin
          if TypeSigned(tk) then EmitAsmX64(['movsx %r64, word [rbp+%]', reg, Syms[si].Offset])
          else EmitAsmX64(['movzx %r64, word [rbp+%]', reg, Syms[si].Offset]);
        end
        else if sz = 4 then
        begin
          if TypeSigned(tk) then EmitAsmX64(['movsxd %r64, dword [rbp+%]', reg, Syms[si].Offset])
          else EmitAsmX64(['mov %r32, dword [rbp+%]', reg, Syms[si].Offset]);
        end
        else
          EmitAsmX64(['mov %r64, qword [rbp+%]', reg, Syms[si].Offset]);
      end;
    IR_LEA:
      EmitAsmX64(['lea %r64, [rbp+%]', reg, Syms[IRA[n]].Offset]);
    IR_CONST_DATA:
      { a C string literal's address, as IR_CONST_DATA's own `mov rax, @data` }
      case reg of
        0: EmitAsmX64(['mov rax, @data', Integer(IRIVal[n])]);
        1: EmitAsmX64(['mov rcx, @data', Integer(IRIVal[n])]);
        2: EmitAsmX64(['mov rdx, @data', Integer(IRIVal[n])]);
        6: EmitAsmX64(['mov rsi, @data', Integer(IRIVal[n])]);
        7: EmitAsmX64(['mov rdi, @data', Integer(IRIVal[n])]);
        8: EmitAsmX64(['mov r8, @data', Integer(IRIVal[n])]);
        9: EmitAsmX64(['mov r9, @data', Integer(IRIVal[n])]);
      else Error('compiler error: CArgRegDirectLoad: no data-address form for register ' + AIntToStr(reg));
      end;
  end;
end;

{ ---- Owned managed-string operands of a COMPARISON ------------------------

  A string comparison consumes its operands and produces a Boolean, so an
  operand that arrived OWNED (a call result at rc=1, or a nested concat's temp)
  dies here and nobody else will release it. Concat has asked this since
  bug-a-a-string-function-result-in-a-concat-leaks-on-every-cross-target; the
  comparison arms never did, so `if F(x) = 'lit'` leaked F's result on every
  evaluation -- 40 bytes an iteration, unbounded, with every answer correct
  (bug-a-a-string-function-result-in-a-comparison-leaks-on-x86-64).

  Note which way round that pair sits. There, the predicate was right on x86-64
  and missing from the four cross backends. Here it is right on the four cross
  backends and missing from x86-64. One predicate, three site kinds, five
  backends: the answer is hand-copied into fifteen places, and the repo has now
  been wrong at BOTH ends of that matrix. These two helpers exist so x86-64's
  three sites share one copy instead of three; the fifteen-way duplication
  across backends is the part still standing, and it is the ticket's open
  question, not something this fix closes.

  Contract: rax = LHS, rcx = RHS on entry to every string-comparison emitter,
  and all three of them (EmitStrCmpReg, EmitAnsiStrCmpReg, EmitAnsiStrCmp3Reg)
  are stack-neutral and never reference rsp -- so the operands keep their slots
  across the comparison. Emitted only when something is actually owned, so code
  for the ordinary borrow-vs-literal case is unchanged. }

function IRStrCmpOwnsOperand(n: Integer): Boolean;
begin
  IRStrCmpOwnsOperand := (IntToTypeKind(IRTk[n]) = tyAnsiString) and
                         IRNodeOwnsManagedStr(n);
end;

function IRStrCmpNeedsRelease(left, right: Integer): Boolean;
begin
  IRStrCmpNeedsRelease := IRStrCmpOwnsOperand(left) or IRStrCmpOwnsOperand(right);
end;

procedure IREmitStrCmpSaveOperands;
begin
  EmitAsmX64(['sub rsp, 16']);
  EmitAsmX64(['mov [rsp+8], rax']);
  EmitB($48); EmitB($89); EmitB($4C); EmitB($24); EmitB($00);  { mov [rsp], rcx }
end;

procedure IREmitStrCmpReleaseOperands(left, right: Integer);
begin
  EmitAsmX64(['push rax']); { push cmp result }
  if IRStrCmpOwnsOperand(left) then
  begin
    EmitAsmX64(['mov rax, [rsp+16]']);
    IREmitCodeCall(AnsiStrReleaseAddr);
  end;
  if IRStrCmpOwnsOperand(right) then
  begin
    EmitAsmX64(['mov rax, [rsp+8]']);
    IREmitCodeCall(AnsiStrReleaseAddr);
  end;
  EmitAsmX64(['pop rax']); { pop cmp result }
  EmitAsmX64(['add rsp, 16']);
end;


{ ===== alloca and the rsp-relative value model (x86-64) =====

  IR_ALLOCA lowers rsp by a run-time amount, and everything the value model
  parks on the stack sits ABOVE rsp at an offset that knows nothing about it: a
  BINOP left operand between its `push` and its `pop`, an outgoing stack
  argument, and a call sequence's saved-rsp slot. So an alloca reached with
  anything already pushed hands the pop somebody else's bytes. The C frontend
  used to lift allocas out of ARGUMENT LISTS to dodge this; that covered one
  shape of many -- `a + (long)(alloca(32) != 0)` has no call in it at all and
  returned the alloca'd hole rather than `a` -- and the lift is now deleted,
  because this arrangement makes an alloca legal wherever an expression is.

  The arrangement, and it removes the frontend's obligation rather than adding
  a second hoist to it: a body containing an IR_ALLOCA reserves one frame
  qword, the ALLOCA BASE, holding the address where its expression stack starts
  -- rsp at every point where nothing is pushed. It is written at body entry
  and lowered by each alloca.

  An alloca then carves its hole at the BOTTOM OF THE FIXED FRAME rather than
  at rsp. It lowers rsp by the 16-rounded size, RELOCATES the live expression
  stack -- everything between rsp and the base -- down by that same amount, and
  returns the gap that opens up just beneath the base. The region moves as a
  unit, so every rsp-relative offset into it is preserved and no push, pop or
  fixed-offset argument slot has to know an alloca happened. Successive allocas
  stack downward under the frame; `leave` unwinds all of them at once.

  Relocation cannot fix a saved ABSOLUTE rsp, whose bytes move while its value
  does not, and an expression contains exactly one: the caller's rsp that a
  call sequence parks below its outgoing argument area. So in an alloca-bearing
  body those sites save `rsp - base` and restore `base + delta` instead. The
  base moves by exactly what the relocation moved, so the delta is invariant.
  EmitSaveCallerRspX64 / EmitLoadSavedRspX64 / EmitRestoreCallerRspX64 are that
  pair, and they are why an alloca inside an argument list is now correct
  WITHOUT the hoist.

  What is deliberately NOT covered: a fixed scratch area a STATEMENT opens with
  its own `sub rsp, imm` and then addresses through a saved absolute pointer --
  IR_EXC_ENTER's exception frame (whose head is published to BSS_EXC_TOP) and
  the shortstring concat buffer. Relocation moves those bytes and leaves the
  pointer behind. Neither is reachable with an alloca today: both are Pascal
  constructs and IR_ALLOCA is produced only by the C frontend, which has no
  try/except and no shortstrings. A frontend that gains both must revisit this.

  Bodies with no IR_ALLOCA keep X64AllocaBaseOff = 0 and emit byte-identical
  code to before -- which is every Pascal body, so the self-host fixedpoint
  cannot see this change and is not evidence about it. The C repros are.
  bug-a-alloca-inside-a-call-argument-list-corrupts-the-restored-stack-pointer }

{ A call in a body whose depth is known (X64DepthOn, asmtext.inc): the pad
  that makes rsp 16-aligned at the call once `argBytes` of stack arguments
  are pushed, 0 or 8, emitted as one `push rax`. }
function X64CallPadKnown(argBytes: Integer): Integer;
begin
  Result := (16 - ((X64KnownDepth + argBytes) and 15)) and 15;
  if Result = 8 then EmitAsmX64(['push rax']);
end;

{ Just before the call instruction: the count must say aligned. A count that
  got lost inside the arguments cannot be repaired here (the arguments are
  already pushed), so it is a compiler error with the way around it named.
  PXXDBG=x.rspcheck also checks at run time. }
procedure X64CallCheckKnown;
begin
  if (X64KnownDepth < 0) or ((X64KnownDepth and 15) <> 0) then
    Error('x86-64 code generator: lost the stack depth inside a call''s arguments (depth '
          + AIntToStr(X64KnownDepth) + '); PXXDBG=x.realign compiles without the count');
  if X64RspCheck then
  begin
    EmitB($40); EmitB($F6); EmitB($C4); EmitB($0F);    { test spl, 15 }
    EmitB($74); EmitB($02);                            { jz +2 }
    EmitB($0F); EmitB($0B);                            { ud2 }
  end;
end;

{ -fstack-protector-strong's `call __stack_chk_fail` in the epilogue of a
  body whose depth is counted (EmitProcEpilog, symtab.inc). The epilogue is
  reached only between statement rows, which all start at the 16-aligned
  base, and what runs before the check (result moves, callee-saved restores)
  is balanced. So rsp is aligned there and the call is the bare `call` gcc
  emits: no realignment around it, and no `xor eax, eax`, because
  __stack_chk_fail(void) is not variadic and never returns. 20 bytes less in
  each protected function. In a body without the count (no other call, or an
  alloca) rsp is not known to be aligned, and the call is preceded by a bare
  `and rsp, -16`: nothing needs the old rsp back, because the callee never
  returns (and if a handler did, `leave` takes rsp from rbp). 16 bytes less
  there. An internal __stack_chk_fail (defined in the same unit) and Windows
  (its calls need shadow space) answer False and keep EmitCallProc's call. PXXDBG=x.rspcheck checks the
  counted case too.
  feature-c-toybox-size-gap-literal-headers-call-realign-no-regalloc }
function X64EmitEpilogNoreturnCall(procIdx: Integer): Boolean;
begin
  Result := False;
  if (TargetArch <> TARGET_X86_64) or (TargetKernel = KERNEL_WINDOWS) or
     (not ProcExternal[procIdx]) then Exit;
  if X64DepthOn or CSspAligned then
  begin
    { CSspAligned: the fall-through epilogue after the body, emitted once
      the count has stopped (cparser.inc), still between rows }
    if X64RspCheck then
    begin
      X64KnownDepth := 0;
      X64CallCheckKnown;
    end;
  end
  else
    EmitAsmX64(['and rsp, -16']);
  EmitExternalIndirectCall(RegisterExternal(procIdx));
  Result := True;
end;

{ After the call: drop the pad and the stack arguments. }
procedure X64CallDropKnown(bytes: Integer);
begin
  if bytes = 8 then EmitAsmX64(['pop r11'])
  else if bytes > 0 then EmitAsmX64(['add rsp, %', bytes]);
end;

procedure EmitSaveCallerRspX64(align: Integer);
{ Park the caller's rsp below the outgoing argument area, then align. }
begin
  EmitAsmX64(['mov r11, rsp']);
  if X64AllocaBaseOff <> 0 then
  begin
    EmitAsmX64(['sub r11, [rbp+%]', X64AllocaBaseOff]);
  end;
  EmitAsmX64(['and rsp, %', -align]);
  EmitAsmX64(['push r11']);
end;

procedure EmitLoadSavedRspX64(off: Integer);
{ r11 = the caller's rsp, read back from the slot `off` bytes above rsp. }
begin
  EmitAsmX64(['mov r11, [rsp+%]', off]);
  if X64AllocaBaseOff <> 0 then
  begin
    EmitAsmX64(['add r11, [rbp+%]', X64AllocaBaseOff]);
  end;
end;

procedure EmitRestoreCallerRspX64(off: Integer);
begin
  if X64AllocaBaseOff = 0 then
  begin
    EmitAsmX64(['mov rsp, [rsp+%]', off]);
    Exit;
  end;
  EmitLoadSavedRspX64(off);
  EmitAsmX64(['mov rsp, r11']);
end;

procedure EmitPadSpacesFromRax;
{ rax = pad count. Writes that many spaces to CurWriteFd, nothing at all when
  the count is <= 0. Clobbers rax, rdx, rsi, rdi; touches no other register.

  A LOOP, not one syscall, because the spaces buffer is SPACES_SIZE (40) bytes
  and the count is a field width the PROGRAM chose. Every arm used to emit
  `write(fd, spaces, count)` unbounded, so `WriteLn(s:300)` for a one-character
  string put 259 bytes of whatever follows the buffer on stdout -- 518 bytes of
  process memory across two lines, measured against FPC on 2026-09-02, with the
  right LENGTH and the wrong CONTENT, which is why nothing counting characters
  ever saw it.

  One copy for all three x86-64 arms. The other four backends route padding
  through PXXWritePad, which writes a byte at a time and cannot over-read; the
  three inline copies here are how this arm drifted from that one, and the
  field-width construct produced three separate defects in one day from exactly
  that duplication.
  bug-a-three-backends-drop-the-field-width-on-a-string-variable }
var pLoop: Integer;
begin
  AsmScopeBegin;
  EnsureSpaces;
  EmitAsmX64(['test rax, rax']);
  EmitAsmX64(['jle short done']);
  pLoop := CodeLen;
  EmitAsmX64([
    'mov rdx, rax',
    'cmp rdx, %', SPACES_SIZE]);
  EmitAsmX64(['jbe short chunk_ok']);
  MovRdxImm(SPACES_SIZE);
  EmitAsmX64(['chunk_ok:']);                                     { chunk_ok: }
  EmitAsmX64([
    'push rax',                            { (remaining) }
    'push rdx']);                          { (this chunk) }
  EmitAsmX64(['mov rsi, @data', SpacesOffset]);       { mov rsi, spaces }
  MovRaxImm(SYS_WRITE); MovRdiImm(CurWriteFd); EmitSyscall;
  EmitAsmX64([
    'pop rdx',
    'pop rax',
    'sub rax, rdx']);
  EmitB($7F); EmitRel8(pLoop);                             { jg loop }
  EmitAsmX64(['done:']);                                        { done: }
  AsmScopeEnd;
end;

{ The SSE opcode byte for a NilPy variant arithmetic helper whose float-with-
  float case IR_CALL inlines (addsd $58, subsd $5C, mulsd $59), or 0. The
  augmented forms are included: for two floats `x += y` is `x + y`. Matched by
  NAME, not by a FindProc index: pylib declares each helper twice (interface
  and implementation), and a call site holds whichever entry it resolved. }
function X64VarFloatArithOp(procIdx: Integer): Integer;
var n: AnsiString;
begin
  Result := 0;
  if (procIdx < 0) or (procIdx >= ProcCount) then Exit;
  if (Length(Procs[procIdx].Name) < 7) or (Length(Procs[procIdx].Name) > 11) then Exit;
  n := Procs[procIdx].Name;
  if (n = 'pyadd_v') or (n = 'pyaugadd_v') or (n = 'pyselfadd_v') then Result := $58
  else if (n = 'pysub_v') or (n = 'pyaugsub_v') then Result := $5C
  else if n = 'pymul_v' then Result := $59
  else if n = 'pytruediv_v' then Result := $5E;   { divsd; a zero divisor takes the call }
end;

{ Which promotable-int helper IR_CALL inlines the INLINE-TIER case of, or 0:
  1 AddInt, 2 SubInt, 3 MulInt, 4 FromInt, 5 Clear, 6 ToInt64Wrap,
  7 ToVariant. Every
  NilPy `int` local is a promo slot (tag word, payload word), so `row = j * n
  + i` was three calls whose first test always answered "inline, no
  overflow". By NAME, for the reason X64VarFloatArithOp gives. }
function X64PromoInlineKind(procIdx: Integer): Integer;
var n: AnsiString;
begin
  Result := 0;
  if NilPyNativeInt then Exit;       { a slot is the number itself }
  if (procIdx < 0) or (procIdx >= ProcCount) then Exit;
  if (Length(Procs[procIdx].Name) < 12) or (Length(Procs[procIdx].Name) > 19) then Exit;
  n := Procs[procIdx].Name;
  if n = 'PXXPromoAddInt' then Result := 1
  else if n = 'PXXPromoSubInt' then Result := 2
  else if n = 'PXXPromoMulInt' then Result := 3
  else if n = 'PXXPromoFromInt' then Result := 4
  else if n = 'PXXPromoClear' then Result := 5
  else if n = 'PXXPromoToInt64Wrap' then Result := 6
  else if n = 'PXXPromoToIndex' then Result := 6       { the same first branch }
  else if n = 'PXXPromoToVariant' then Result := 7;
end;

{ The inline tier of those helpers, at the call: rdi = the first argument
  (dst, or the operand for ToInt64Wrap), rsi = the second, rdx = the third.
  Each arm is the helper's own first branch on a 64-bit target --
    Add/Sub/MulInt  a and dst both INLINE (tag 0): payload op b, and the CPU's
                    overflow flag is the helper's overflow test (MulInt's
                    `r div b = x` and its Low(Int64) * -1 guards included);
                    an overflow spills to a bignum, so it calls.
    FromInt         dst INLINE: the payload is v.
    Clear           dst not HEAP: zero both words (no string to release).
    ToInt64Wrap     a INLINE: the payload.
    ToVariant       src INLINE and the destination VARIANT a scalar (tag
                    below 6, nothing to release): VT_INT64 and the payload.
  -- and everything else calls. Returns the `jmp done` rel8 to patch after
  the call. }
function EmitPromoInline(kind: Integer): Integer;
begin
  AsmScopeBegin;
  if kind <= 3 then
  begin
    EmitAsmX64(['cmp qword [rsi], 0']);
    EmitAsmX64(['jne short slow']);
    EmitAsmX64(['cmp qword [rdi], 0']);
    EmitAsmX64(['jne short slow']);
    EmitAsmX64(['mov rax, [rsi+8]']);
    if kind = 1 then begin EmitAsmX64(['add rax, rdx']); end
    else if kind = 2 then begin EmitAsmX64(['sub rax, rdx']); end
    else begin EmitAsmX64(['imul rax, rdx']); end;
    EmitAsmX64(['jo short slow']);
    EmitAsmX64(['mov [rdi+8], rax']);
  end
  else if kind = 4 then
  begin
    EmitAsmX64(['cmp qword [rdi], 0']);
    EmitAsmX64(['jne short slow']);
    EmitAsmX64(['mov [rdi+8], rsi']);
  end
  else if kind = 5 then
  begin
    EmitAsmX64(['cmp qword [rdi], 1']);
    EmitAsmX64(['je short slow']); { (HEAP) }
    EmitAsmX64([
      'xor eax, eax',
      'mov [rdi], rax']);
    EmitAsmX64(['mov [rdi+8], rax']);
  end
  else if kind = 7 then
  begin
    EmitAsmX64(['cmp qword [rsi], 0']);
    EmitAsmX64(['jne short slow']);
    EmitAsmX64(['cmp qword [rdi], 6']);
    EmitAsmX64(['jae short slow']);
    EmitAsmX64(['mov rax, [rsi+8]']);
    EmitAsmX64(['mov qword [rdi], 2']);
    EmitAsmX64(['mov [rdi+8], rax']);
  end
  else
  begin
    EmitAsmX64(['cmp qword [rdi], 0']);
    EmitAsmX64(['jne short slow']);
    EmitAsmX64(['mov rax, [rdi+8]']);
  end;
  EmitB($EB); Result := CodeLen; EmitB(0);               { jmp done }
  EmitAsmX64(['slow:']);
  AsmScopeEnd;
end;

{ pyvar_getitem's own fast path, inline at the call: rdi = &v, rsi = &key,
  r10 = the hidden destination. Taken only when the receiver is EXACTLY a
  TPyList (its VMT, so no subclass), the key is int-tagged (1, 2) and in
  [0, FLen) as an unsigned compare (a negative index goes to the call, which
  wraps it), the element is a scalar (tag 0..4) and the destination holds one
  too -- then the two words are copied, which is what PyVarSlotSet does for
  that pair. Everything else calls the helper. The helper ran spill-heavy at
  ~6% of TSP's profile for exactly this case. Returns the `jmp done` rel8 to
  patch after the call, or -1 when TPyList's layout cannot be read here. }
function EmitVarGetItemInline: Integer;
var ci, fLen, fItems, fKind: Integer;
begin
  Result := -1;
  if ThreadSafeMode then Exit;     { the element of another thread: the method locks }
  ci := FindUClass('TPyList');
  if ci < 0 then Exit;
  fLen := FindUField(ci, 'FLen');
  fItems := FindUField(ci, 'FItems');
  if (fLen < 0) or (fItems < 0) then Exit;
  if (UFldOff_[fLen] < 0) or (UFldOff_[fLen] > 127) or
     (UFldOff_[fItems] < 0) or (UFldOff_[fItems] > 127) then Exit;
  AsmScopeBegin;
  EmitAsmX64(['cmp qword [rdi], 7']);
  EmitAsmX64(['jne short slow']);
  EmitAsmX64([
    'mov rax, [rsi]',
    'dec rax',
    'cmp rax, 1']);
  EmitAsmX64(['ja short slow']); { tag not 1..2 }
  EmitAsmX64(['mov rcx, [rdi+8]']);
  EmitAsmX64(['test rcx, rcx']);
  EmitAsmX64(['jz short slow']);
  EmitAsmX64(['mov rdx, [rcx]']); { -- the VMT }
  EmitAsmX64(['mov rax, @data', UClsVMTOffset[ci]]);      { mov rax, TPyList's VMT }
  EmitAsmX64(['cmp rdx, rax']);
  EmitAsmX64(['jne short slow']);
  { a set and a dict's view are a TPyList too, and take no index }
  fKind := FindUField(ci, 'FKind');
  if (fKind >= 0) and (UFldOff_[fKind] >= 0) and (UFldOff_[fKind] <= 127) then
  begin
    EmitAsmX64(['cmp dword [rcx+%], 1', Byte(UFldOff_[fKind])]);
    EmitAsmX64(['ja short slow']);
  end;
  EmitAsmX64([
    'mov rax, [rsi+8]',
    'movsxd rdx, dword [rcx+%]', Byte(UFldOff_[fLen])]);
  EmitAsmX64(['cmp rax, rdx']);
  EmitAsmX64(['jae short slow']); { (negative too) }
  EmitAsmX64(['shl rax, 4']);
  EmitAsmX64(['add rax, [rcx+%]', Byte(UFldOff_[fItems])]);
  EmitAsmX64(['cmp qword [rax], 4']);
  EmitAsmX64(['ja short slow']); { element holds a reference }
  EmitAsmX64(['cmp qword [r10], 4']);
  EmitAsmX64(['ja short slow']); { destination does }
  EmitAsmX64([
    'mov rdx, [rax]',
    'mov [r10], rdx']);
  EmitAsmX64([
    'mov rdx, [rax+8]',
    'mov [r10+8], rdx']);
  EmitAsmX64(['mov rax, r10']);
  EmitB($EB); Result := CodeLen; EmitB(0);                     { jmp done }
  EmitAsmX64(['slow:']);
  AsmScopeEnd;
end;

{ TPyList.at(i) -- what `xs[i]` on a list-typed name lowers to -- inline at
  the call: rdi = Self, esi = i, r10 = the Result slot. An in-range index to
  a scalar element (tag <= 4) copies the 16 bytes exactly as the method's own
  first arm does; a nil Self, an index needing PyListFix (negative or out of
  range) or an element holding a reference calls the method. No class check:
  `at` is static, so a subclass instance runs this same body anyway.
  Returns the done-jump's rel8 position, or -1 when nothing was emitted. }
function EmitListAtInline(procIdx: Integer): Integer;
var ci, fLen, fItems: Integer;
begin
  Result := -1;
  if ThreadSafeMode then Exit;     { the element of another thread: the method locks }
  if (procIdx < 0) or (Length(Procs[procIdx].Name) <> 10) or
     (Procs[procIdx].Name <> 'TPyList.at') then Exit;
  if (not ABIRetViaHiddenDestProc(procIdx)) or (Procs[procIdx].ParamCount <> 2) then Exit;
  ci := FindUClass('TPyList');
  if ci < 0 then Exit;
  fLen := FindUField(ci, 'FLen');
  fItems := FindUField(ci, 'FItems');
  if (fLen < 0) or (fItems < 0) then Exit;
  if (UFldOff_[fLen] < 0) or (UFldOff_[fLen] > 127) or
     (UFldOff_[fItems] < 0) or (UFldOff_[fItems] > 127) then Exit;
  AsmScopeBegin;
  EmitAsmX64(['test rdi, rdi']);
  EmitAsmX64(['jz short slow']);
  EmitAsmX64(['movsxd rax, esi']);
  EmitAsmX64(['movsxd rdx, dword [rdi+%]', Byte(UFldOff_[fLen])]);
  EmitAsmX64(['cmp rax, rdx']);
  EmitAsmX64(['jae short slow']); { (negative too) }
  EmitAsmX64(['shl rax, 4']);
  EmitAsmX64(['add rax, [rdi+%]', Byte(UFldOff_[fItems])]);
  EmitAsmX64(['cmp qword [rax], 4']);
  EmitAsmX64(['ja short slow']); { element holds a reference }
  EmitAsmX64([
    'mov rdx, [rax]',
    'mov [r10], rdx']);
  EmitAsmX64([
    'mov rdx, [rax+8]',
    'mov [r10+8], rdx']);
  EmitAsmX64(['mov rax, r10']);
  EmitB($EB); Result := CodeLen; EmitB(0);                     { jmp done }
  EmitAsmX64(['slow:']);
  AsmScopeEnd;
end;

{ The four variant ORDERING helpers, float with float, inline: the SETcc
  second byte, negative when the operands are compared the other way round.
  Every form tests "bigger than" (seta / setae) with the larger side as the
  destination, because an UNORDERED compare sets CF: `a < b` is `b > a`, and
  with a NaN either way both answer False, as Python's do. }
function X64VarFloatCmpOp(procIdx: Integer): Integer;
var n: AnsiString;
begin
  Result := 0;
  if (procIdx < 0) or (procIdx >= ProcCount) then Exit;
  if Length(Procs[procIdx].Name) <> 6 then Exit;
  n := Procs[procIdx].Name;
  if n = 'pygt_v' then Result := $97            { a > b:  seta  }
  else if n = 'pyge_v' then Result := $93       { a >= b: setae }
  else if n = 'pylt_v' then Result := -$97      { b > a }
  else if n = 'pyle_v' then Result := -$93;     { b >= a }
end;

{ The call itself, for an indirect call through an __attribute__((ms_abi))
  pointer (ProcMsAbi) off Windows: EFI firmware entry points, which GRUB
  declares that way. The SysV marshalling ran as for any cdecl pointer --
  integer args in rdi rsi rdx rcx r8 r9, the rest pushed, rsp 16-aligned,
  callee in r11 -- and this turns it into the Microsoft x64 frame at the call:
  32 bytes of shadow space, args 5 and 6 above it, and the pushed args 7.. are
  already where Win64 wants them, at [rsp+48] once 48 bytes are reserved.
  rdi/rsi/xmm6-15 are callee-saved there, so nothing more needs keeping.
  Floating and by-value aggregate arguments, and aggregate results, take a
  different shape in Win64 and are refused rather than passed wrong. }
procedure EmitMsAbiCallR11(n: Integer; const sse, agg: array of Boolean; aggRet: Boolean);
var i: Integer;
begin
  for i := 0 to n - 1 do
    if sse[i] or agg[i] then
      Error('C: a call through an ms_abi function pointer with a floating-point or '
        + 'by-value struct argument is not supported yet (integer and pointer arguments are)');
  if aggRet then
    Error('C: a call through an ms_abi function pointer returning a struct is not supported yet');
  EmitAsmX64(['sub rsp, 48']);
  EmitAsmX64(['mov [rsp+32], r8']);
  EmitAsmX64(['mov [rsp+40], r9']);
  EmitAsmX64(['mov r9, rcx']);
  EmitAsmX64(['mov r8, rdx']);
  EmitAsmX64(['mov rdx, rsi']);
  EmitAsmX64(['mov rcx, rdi']);
  EmitIndirectCallR11;
  EmitAsmX64(['add rsp, 48']);
end;

{ --os=nt: rax holds the address of a by-value record's private copy; a
  Win64 call wants its bytes when it is 1, 2, 4 or 8 long (k), and the
  address as it is otherwise (k = -1). k = 0 is an ordinary slot. }
procedure EmitWinRecLoad(k, valNode: Integer);
begin
  { A record that fits a register may already arrive as its VALUE (a plain
    load of the variable); only an address -- the private copy -- is read. }
  if (k > 0) and (IntToTypeKind(IRTk[valNode]) <> tyPointer) then Exit;
  case k of
    1: EmitAsmX64(['movzx eax, byte [rax]']);
    2: EmitAsmX64(['movzx eax, word [rax]']);
    4: EmitAsmX64(['mov eax, [rax]']);
    8: EmitAsmX64(['mov rax, [rax]']);
  end;
end;

{$I ir_codegen_i128.inc}
{$I ir_codegen_x80.inc}

{ After a call whose record result came back in registers (ABIX64SysVRet > 0):
  store the eightbytes at the destination and answer its address in rax, which
  is what pxx's own convention leaves there, so every consumer downstream is
  unchanged. rax/rdx are parked in r11/rcx first, because evaluating the
  destination clobbers rax; that evaluation is an address computation and
  touches no xmm register.

  EACH EIGHTBYTE AT ITS OWN WIDTH, and the last one is only what is left of the
  record (sz). A whole-register store wrote 8 bytes for a 4-byte struct: the
  hidden temp is sized to the record, so the high half of rax landed on the
  next local -- csmith's `func_1();` (a discarded struct U0 { uint32_t }
  result) turned main's print_hash_value into 32767, but only when a 4-byte
  local sat next to the temp. The upper bytes of a returned register are
  undefined in SysV, so they must not be stored at all.
  bug-c-a-struct-returned-in-registers-is-stored-at-register-width }
{ One GP eightbyte's leading `w` bytes (1, 2, 4 or 8) at [rax+off], from r11
  (first GP eightbyte) or rcx (second). Every line literal, so the gate's static
  assembler pass can read each one. }
procedure IREmitSysVGpPiece(second: Boolean; w, off: Integer);
begin
  if not second then
    case w of
      8: EmitAsmX64(['mov [rax+%], r11', off]);
      4: EmitAsmX64(['mov [rax+%], r11d', off]);
      2: EmitAsmX64(['mov [rax+%], r11w', off]);
      1: EmitAsmX64(['mov [rax+%], r11b', off]);
    end
  else
    case w of
      8: EmitAsmX64(['mov [rax+%], rcx', off]);
      4: EmitAsmX64(['mov [rax+%], ecx', off]);
      2: EmitAsmX64(['mov [rax+%], cx', off]);
      1: EmitAsmX64(['mov [rax+%], cl', off]);
    end;
end;

{ ...and the shift that brings the next piece down to the low bytes. }
procedure IREmitSysVGpShift(second: Boolean; bits: Integer);
begin
  if not second then
  begin
    if bits = 32 then EmitAsmX64(['shr r11, 32']) else EmitAsmX64(['shr r11, 16']);
  end
  else
  begin
    if bits = 32 then EmitAsmX64(['shr rcx, 32']) else EmitAsmX64(['shr rcx, 16']);
  end;
end;

procedure IREmitSysVRetStore(destNode, n, c0, c1, sz: Integer);
var i, gp, xm, c, bytes, off: Integer;
begin
  if c0 = SYSV_CLS_X87 then
  begin
    IREmitNode(destNode);                       { rax = destination }
    EmitB($DB); EmitB($38);                                  { fstp tbyte [rax] }
    if n = 2 then begin EmitB($DB); EmitB($78); EmitB($10); end;   { fstp tbyte [rax+16] }
    Exit;
  end;
  EmitAsmX64(['mov r11, rax', 'mov rcx, rdx']);
  IREmitNode(destNode);                         { rax = destination }
  gp := 0; xm := 0;
  for i := 0 to n - 1 do
  begin
    if i = 0 then c := c0 else c := c1;
    bytes := sz - 8 * i;
    if bytes > 8 then bytes := 8;
    if c = SYSV_CLS_SSEUP then
      begin end                                   { stored with the lower half }
    else if (i = 0) and (n = 2) and (c1 = SYSV_CLS_SSEUP) then
      begin EmitB($0F); EmitB($11); EmitB($00); Inc(xm); end   { movups [rax], xmm0 }
    else if c = SYSV_CLS_SSE then
    begin
      if bytes <= 4 then
        EmitAsmX64(['movss [rax+%], %xmm', 8 * i, xm])
      else
        EmitAsmX64(['movsd [rax+%], %xmm', 8 * i, xm]);
      Inc(xm);
    end
    else
    begin
      off := 8 * i;
      if bytes >= 8 then
        IREmitSysVGpPiece(gp > 0, 8, off)
      else
      begin
        { 1..7 bytes: 4, then 2, then 1, shifting the register down after each }
        if bytes >= 4 then
        begin
          IREmitSysVGpPiece(gp > 0, 4, off);
          Inc(off, 4); Dec(bytes, 4);
          if bytes > 0 then IREmitSysVGpShift(gp > 0, 32);
        end;
        if bytes >= 2 then
        begin
          IREmitSysVGpPiece(gp > 0, 2, off);
          Inc(off, 2); Dec(bytes, 2);
          if bytes > 0 then IREmitSysVGpShift(gp > 0, 16);
        end;
        if bytes >= 1 then
          IREmitSysVGpPiece(gp > 0, 1, off);
      end;
      Inc(gp);
    end;
  end;
end;

{ IREmitNode's call arrays are dynamic: a fixed [0..127] in every frame of
  that recursive routine capped a call at 128 arguments (libxkbcommon's tests
  pass up to 353 to a variadic function) and cost about 10 KB of stack per
  nesting level. Grown here on demand; a frame that lowers no call keeps
  them nil. bug-ir-a-call-takes-at-most-128-arguments }
function X64CallCapLen(need: Integer): Integer;
begin
  Result := 32;
  while Result < need do Result := Result * 2;
end;

procedure X64CallArgsCap(need: Integer; var argIsSse: TCallBoolArr; var argNodeArr: TCallIntArr);
var n: Integer;
begin
  if Length(argNodeArr) >= need then Exit;
  n := X64CallCapLen(need);
  SetLength(argIsSse, n);
  SetLength(argNodeArr, n);
end;

procedure X64CallSlotsCap(need: Integer;
  var slotArg, slotRegIdx, slotSrcOff, winRecLoad: TCallIntArr;
  var slotIsSse, slotIsStack, slotIsAgg, slotI128, slotExt, slotDirect: TCallBoolArr);
var n: Integer;
begin
  if Length(slotArg) >= need then Exit;
  n := X64CallCapLen(need);
  SetLength(slotArg, n); SetLength(slotRegIdx, n); SetLength(slotSrcOff, n);
  SetLength(winRecLoad, n);
  SetLength(slotIsSse, n); SetLength(slotIsStack, n); SetLength(slotIsAgg, n);
  SetLength(slotI128, n); SetLength(slotExt, n); SetLength(slotDirect, n);
end;

{ pop the upper half of xmm[n]: a 16-byte vector argument's second eightbyte }
procedure X64PopXmmHigh(n: Integer);
begin
  EmitB($66); EmitB($0F); EmitB($16); EmitB($04 + n * 8); EmitB($24);   { movhpd xmm[n], [rsp] }
  EmitAsmX64(['pop rax']);
end;

{ does address node n name a 16-byte GNU vector variable? }
function X64VecAddr(n: Integer): Boolean;
var s: Integer;
begin
  Result := False;
  if (n < 0) or (IRKind[n] <> IR_LEA) or CGccGeneralRegs then Exit;
  s := IRA[n];
  Result := (s >= 0) and (s < SymCount) and (Syms[s].TypeKind = tyRecord) and not Syms[s].IsArray and
            (CVecFind(SymTR[s].RecId) >= 0);
end;

{ copy n bytes, a constant, from [rsi] to [rdi]. `rep movsb` costs tens of
  cycles to start, so a short copy is word moves through rcx; a vector goes
  whole through xmm15, which no resident uses, since a 16-byte load of two
  8-byte stores stalls. rsi and rdi are not advanced: no caller uses them }
procedure X64CopyFixed(n: Int64; vec: Boolean);
var o, k: Integer;
begin
  if n <= 0 then Exit;
  if n > 64 then
  begin
    EmitB($48); EmitB($B9); EmitI64(n);           { movabs rcx, byte count }
    EmitAsmX64(['rep movsb']);
    Exit;
  end;
  o := 0; k := Integer(n);
  while vec and (k - o >= 16) do
  begin
    EmitB($44); EmitB($0F); EmitB($10); EmitB($7E); EmitB(o);   { movups xmm15, [rsi+o] }
    EmitB($44); EmitB($0F); EmitB($11); EmitB($7F); EmitB(o);   { movups [rdi+o], xmm15 }
    Inc(o, 16);
  end;
  while k - o >= 8 do
  begin
    EmitAsmX64(['mov rcx, [rsi+%]', o, 'mov [rdi+%], rcx', o]);
    Inc(o, 8);
  end;
  if k - o >= 4 then begin EmitAsmX64(['mov ecx, [rsi+%]', o, 'mov [rdi+%], ecx', o]); Inc(o, 4); end;
  if k - o >= 2 then begin EmitAsmX64(['mov cx, [rsi+%]', o, 'mov [rdi+%], cx', o]); Inc(o, 2); end;
  if k - o >= 1 then EmitAsmX64(['mov cl, [rsi+%]', o, 'mov [rdi+%], cl', o]);
end;

{ Vector values cached in registers. Every vector operation writes its result
  to memory, and the register that held it goes on standing for that local
  until something else may have changed either: any operation outside the
  short list in X64VecKeeps drops the whole cache. A load after a store of
  the same local, which is what a chain of intrinsics is made of, costs no
  memory round trip then. xmm2..xmm7: argument and scratch registers, never
  live across a statement, xmm0 and xmm1 being the float code's.
  A temporary the front end made (CVecTmpStamp) is written before it is read on
  every path, and all its uses are ahead of its store in the text, so its
  store waits (X64VcDirty): it happens when the register is given up while a
  use is left, and never otherwise. A local whose address goes nowhere but
  into these operations (not X64VcEsc) survives a store through a pointer }
const
  X64VC_FIRST = 2; X64VC_LAST = 7; X64VC_MAX = 16;
var
  X64VcN: Integer = 0;
  X64VcSym: array[0..15] of Integer;
  X64VcReg: array[0..15] of Integer;
  X64VcNext: Integer = 2;
  X64VcDirty: array[0..15] of Boolean;
  X64VcRefs: array of Integer;
  X64VcUses: array of Integer;          { by symbol: reads by vector operations not emitted yet }
  X64VcEsc: array of Boolean;    { by symbol: used in any other way }

{ the vector local address node n names, -1 for any other }
function X64VecLocal(n: Integer): Integer;
begin
  Result := -1;
  if X64VecAddr(n) and (Syms[IRA[n]].Kind = skLocal) and (CVecBytes[CVecFind(SymTR[IRA[n]].RecId)] = 16) then
    Result := IRA[n];
end;

{ does emitting node n leave memory and xmm2..xmm7 alone? }
function X64VecKeeps(n: Integer): Boolean;
var tk: TTypeKind;
begin
  Result := False;
  case IRKind[n] of
    IR_LEA:
      Result := (IRA[n] >= 0) and (Syms[IRA[n]].Kind = skLocal);
    IR_CONST_INT:
      Result := True;
    IR_LOAD_SYM, IR_LOAD_MEM, IR_BINOP, IR_STORE_SYM:
    begin
      tk := IntToTypeKind(IRTk[n]);
      Result := (TypeSlotSize(tk) <= 8) and (IsIntTypeKind(tk) or (tk = tyPointer));
      if Result and ((IRKind[n] = IR_LOAD_SYM) or (IRKind[n] = IR_STORE_SYM)) then
        Result := (IRA[n] >= 0) and (Syms[IRA[n]].Kind = skLocal) and not Syms[IRA[n]].IsArray and
                  (IsIntTypeKind(Syms[IRA[n]].TypeKind) or (Syms[IRA[n]].TypeKind = tyPointer));
      { a comparison of floats is an integer too }
      if Result and (IRKind[n] = IR_BINOP) then
      begin
        tk := IntToTypeKind(IRTk[IRA[n]]);
        Result := IsIntTypeKind(tk) or (tk = tyPointer);
      end;
    end;
  end;
end;

{ is node n one whose 16-byte vector operands go through the cache? }
function X64VcOperation(n: Integer): Boolean;
begin
  Result := ((IRKind[n] = IR_BLOCK_MEM) and (IRIVal[n] >= VEC_OP_FLAG)) or
            ((IRKind[n] = IR_COPY_REC) and (IRIVal[n] = 16) and
             ((X64VecLocal(IRA[n]) >= 0) or (X64VecLocal(IRB[n]) >= 0)));
end;

{ the uses of every vector local in the body about to be emitted }
procedure X64VcScan;
var i, s: Integer; hasAsm: Boolean;

  procedure Used(n: Integer; isRead: Boolean);
  begin
    s := X64VecLocal(n);
    if s < 0 then Exit;
    if isRead then Inc(X64VcUses[s]);
    X64VcRefs[s] := X64VcRefs[s] - 1;
  end;

begin
  X64VcN := 0;
  if CGccGeneralRegs or (CVecN = 0) then Exit;
  hasAsm := False;
  if Length(X64VcUses) < SymCount then
  begin
    SetLength(X64VcUses, SymCount + 256); SetLength(X64VcEsc, SymCount + 256); SetLength(X64VcRefs, SymCount + 256);
  end;
  for i := 0 to SymCount - 1 do begin X64VcUses[i] := 0; X64VcEsc[i] := False; X64VcRefs[i] := 0; end;
  for i := 0 to IRCount - 1 do
    case IRKind[i] of
      IR_LEA: if (IRA[i] >= 0) and (IRA[i] < SymCount) then Inc(X64VcRefs[IRA[i]]);
      IR_LOAD_SYM, IR_STORE_SYM, IR_ZERO_SYM, IR_SLOTADDR:
        if (IRA[i] >= 0) and (IRA[i] < SymCount) then X64VcEsc[IRA[i]] := True;
      IR_ASM: hasAsm := True;
    end;
  for i := 0 to IRCount - 1 do
    if X64VcOperation(i) then
    begin
      Used(IRA[i], False);
      if (IRKind[i] = IR_COPY_REC) or ((IRIVal[i] and VEC_OP_FORM) <> VEC_OP_MOVD) then
      begin
        Used(IRB[i], True);
        if (IRKind[i] = IR_BLOCK_MEM) and (IRC[i] <> IRB[i]) then Used(IRC[i], True);
      end;
    end;
  { an operand of inline assembly names its symbol in the text }
  for i := 0 to SymCount - 1 do if hasAsm or (X64VcRefs[i] <> 0) then X64VcEsc[i] := True;
end;

{ the slot of vector local s, for a load ($10) or a store ($11) of register r }
procedure X64VcSlot(op, r, s: Integer);
begin
  EmitB($0F); EmitB(op); EmitB($85 + r * 8);           { movups xmmR, [rbp+off] / the reverse }
  EmitI32(Syms[s].Offset);
end;

{ row i leaves the cache: its store, when one is owed }
procedure X64VcWriteBack(i: Integer);
begin
  if X64VcDirty[i] and (X64VcEsc[X64VcSym[i]] or (X64VcUses[X64VcSym[i]] > 0)) then
    X64VcSlot($11, X64VcReg[i], X64VcSym[i]);
  X64VcDirty[i] := False;
end;

{ a temporary, by CVecVar's mark: not a user's local, whose uses may come
  before its store in a loop }
function X64VcTemp(s: Integer): Boolean;
begin
  Result := (s < Length(CVecTmpStamp)) and (CVecTmpStamp[s] = CurProc + 1) and not X64VcEsc[s];
end;

{ drop every row, or (kept) only those a store through a pointer can change }
procedure X64VcFlush(kept: Boolean);
var i, k: Integer;
begin
  k := 0;
  for i := 0 to X64VcN - 1 do
    if kept and not X64VcEsc[X64VcSym[i]] then
    begin
      X64VcSym[k] := X64VcSym[i]; X64VcReg[k] := X64VcReg[i]; X64VcDirty[k] := X64VcDirty[i];
      Inc(k);
    end
    else X64VcWriteBack(i);
  X64VcN := k;
end;

procedure X64VcForget(sym: Integer);
var i, k: Integer;
begin
  k := 0;
  for i := 0 to X64VcN - 1 do
    if X64VcSym[i] <> sym then
    begin
      X64VcSym[k] := X64VcSym[i]; X64VcReg[k] := X64VcReg[i]; X64VcDirty[k] := X64VcDirty[i];
      Inc(k);
    end;
  X64VcN := k;
end;

procedure X64VcSet(sym, reg: Integer);
begin
  X64VcForget(sym);
  if X64VcN >= X64VC_MAX then X64VcFlush(False);
  X64VcSym[X64VcN] := sym; X64VcReg[X64VcN] := reg; X64VcDirty[X64VcN] := False;
  Inc(X64VcN);
end;

{ a register to make a value in, none of a and b: a free one, else the next }
function X64VcAlloc(a, b: Integer): Integer;
var i, r, k: Integer; used: Boolean;
begin
  { a temporary nothing reads any more frees its register }
  i := 0;
  while i < X64VcN do
    if X64VcTemp(X64VcSym[i]) and (X64VcUses[X64VcSym[i]] = 0) then
      X64VcForget(X64VcSym[i])
    else Inc(i);
  for r := X64VC_FIRST to X64VC_LAST do
  begin
    used := (r = a) or (r = b);
    for i := 0 to X64VcN - 1 do if X64VcReg[i] = r then used := True;
    if not used then begin Result := r; Exit; end;
  end;
  repeat
    r := X64VcNext;
    Inc(X64VcNext);
    if X64VcNext > X64VC_LAST then X64VcNext := X64VC_FIRST;
  until (r <> a) and (r <> b);
  k := 0;
  for i := 0 to X64VcN - 1 do
    if X64VcReg[i] <> r then
    begin
      X64VcSym[k] := X64VcSym[i]; X64VcReg[k] := X64VcReg[i]; X64VcDirty[k] := X64VcDirty[i];
      Inc(k);
    end
    else X64VcWriteBack(i);
  X64VcN := k;
  Result := r;
end;

{ the vector at address node n, in a register that must not be changed; keep:
  a register to leave alone }
function X64VcLoad(n, keep: Integer): Integer;
var i, s: Integer;
begin
  s := X64VecLocal(n);
  if s >= 0 then
  begin
    if X64VcUses[s] > 0 then Dec(X64VcUses[s]);
    for i := 0 to X64VcN - 1 do
      if X64VcSym[i] = s then begin Result := X64VcReg[i]; Exit; end;
  end;
  if (s >= 0) and not ABIParamSlotHoldsValueAddr(s) then
  begin
    Result := X64VcAlloc(keep, -1);
    X64VcSlot($10, Result, s);
  end
  else
  begin
    IREmitNode(n);
    Result := X64VcAlloc(keep, -1);
    EmitB($0F); EmitB($10); EmitB($00 + Result * 8);   { movups xmmR, [rax] }
  end;
  if s >= 0 then X64VcSet(s, Result);
end;

{ store register r at the vector local's address node n, and remember it }
procedure X64VcStore(n, r: Integer);
var s: Integer;
begin
  s := X64VecLocal(n);
  if (s >= 0) and not ABIParamSlotHoldsValueAddr(s) then
  begin
    X64VcSet(s, r);
    if X64VcTemp(s) then X64VcDirty[X64VcN - 1] := True
    else X64VcSlot($11, r, s);
    Exit;
  end;
  IREmitNode(n);
  EmitB($0F); EmitB($11); EmitB($00 + r * 8);          { movups [rax], xmmR }
  if s >= 0 then X64VcSet(s, r);
end;

{ an instruction with a general register as its result, stored in the local
  that address node dest names. ptest's result is a flag: the immediate is the
  setcc that reads it }
procedure X64EmitVecToInt(op, ra, rb, dest: Integer);
var wide: Boolean; b: Integer;
begin
  if (dest < 0) or (IRKind[dest] <> IR_LEA) or (Syms[IRA[dest]].Kind <> skLocal) then
    Error('internal: a vector instruction''s integer result needs a local');
  wide := (op and VEC_OP_WIDE) <> 0;
  b := op and $FF;
  case (op shr 8) and 3 of
    0: EmitB($66);
    1: EmitB($F2);
    2: EmitB($F3);
  end;
  if wide then EmitB($48);
  EmitB($0F);
  case (op shr 10) and 3 of
    1: EmitB($38);
    2: EmitB($3A);
  end;
  EmitB(b);
  if ((op shr 10) and 3 = 1) and (b = $17) then
  begin
    EmitB($C0 + ra * 8 + rb);                                     { ptest xmmA, xmmB }
    EmitB($0F); EmitB((op shr 16) and $FF); EmitB($C0);           { setcc al }
    EmitB($0F); EmitB($B6); EmitB($C0);                           { movzx eax, al }
  end
  else if (b = $7E) or ((op shr 10) and 3 = 2) then EmitB($C0 + ra * 8)   { movd, pextr: the xmm is ModRM.reg }
  else EmitB($C0 + ra);
  if (b = $C5) or ((op shr 10) and 3 = 2) then EmitB((op shr 16) and $FF);
  if wide then EmitB($48);
  EmitB($89); EmitB($85); EmitI32(Syms[IRA[dest]].Offset);        { mov [rbp+off], eax / rax }
end;

procedure X64EmitVecOp(node: Integer);
var op, form, ra, rb, rd: Integer;
begin
  op := Integer(IRIVal[node]);
  form := op and VEC_OP_FORM;
  if form = VEC_OP_MOVD then
  begin
    IREmitNode(IRB[node]);
    rd := X64VcAlloc(-1, -1);
    if (op and $FF) = $5A then
    begin
      { into a zeroed register: the conversion writes 32 bits and keeps the rest }
      EmitB($66); EmitB($4C); EmitB($0F); EmitB($6E); EmitB($F8);         { movq xmm15, rax }
      EmitB($0F); EmitB($57); EmitB($C0 + rd * 9);                        { xorps xmmD, xmmD }
      EmitB($F2); EmitB($41); EmitB($0F); EmitB($5A); EmitB($C7 + rd * 8); { cvtsd2ss xmmD, xmm15 }
    end
    else begin
      EmitB($66);
      if (op and $300) <> 0 then EmitB($48);
      EmitB($0F); EmitB($6E); EmitB($C0 + rd * 8);     { movd / movq xmmD, eax / rax }
    end;
    X64VcStore(IRA[node], rd);
    Exit;
  end;
  ra := X64VcLoad(IRB[node], -1);
  rb := ra;
  if IRC[node] <> IRB[node] then rb := X64VcLoad(IRC[node], ra);
  if form = VEC_OP_TOINT then begin X64EmitVecToInt(op, ra, rb, IRA[node]); Exit; end;
  rd := X64VcAlloc(ra, rb);
  if form <> VEC_OP_UN then
    begin EmitB($0F); EmitB($28); EmitB($C0 + rd * 8 + ra); end;   { movaps xmmD, xmmA }
  case (op shr 8) and 3 of
    0: EmitB($66);
    1: EmitB($F2);
    2: EmitB($F3);
  end;
  EmitB($0F);
  case (op shr 10) and 3 of
    1: EmitB($38);
    2: EmitB($3A);
  end;
  EmitB(op and $FF);
  case form of
    VEC_OP_BIN, VEC_OP_BINIMM: EmitB($C0 + rd * 8 + rb);
    VEC_OP_UN: EmitB($C0 + rd * 8 + ra);
    VEC_OP_SHIFT: EmitB($C0 + ((op shr 24) and 7) * 8 + rd);
  end;
  if (form = VEC_OP_SHIFT) or (form = VEC_OP_BINIMM) or ((form = VEC_OP_UN) and ((op and $C00) <> $400) and ((op and VEC_OP_NOIMM) = 0)) then
    EmitB((op shr 16) and $FF);
  X64VcStore(IRA[node], rd);
end;

{ a copy with a vector local at one end, through the cache; False: not one }
function X64EmitVecCopy(node: Integer): Boolean;
var r, i, s: Integer;
begin
  Result := False;
  if (IRKind[node] <> IR_COPY_REC) or (IRIVal[node] <> 16) then Exit;
  if X64VecLocal(IRA[node]) >= 0 then
  begin
    r := X64VcLoad(IRB[node], -1);
    X64VcStore(IRA[node], r);
    Result := True;
    Exit;
  end;
  s := X64VecLocal(IRB[node]);
  if s < 0 then Exit;
  r := -1;
  IREmitNode(IRA[node]);                               { rax = dest, which may drop the cache }
  for i := 0 to X64VcN - 1 do if X64VcSym[i] = s then r := X64VcReg[i];
  if r >= 0 then begin if X64VcUses[s] > 0 then Dec(X64VcUses[s]); end
  else
  begin
    EmitAsmX64(['mov rdi, rax']);
    r := X64VcLoad(IRB[node], -1);
    EmitAsmX64(['mov rax, rdi']);
  end;
  EmitB($0F); EmitB($11); EmitB($00 + r * 8);          { movups [rax], xmmR }
  X64VcFlush(True);                                    { it may point into a cached local }
  Result := True;
end;

procedure IREmitNodeBody(node: Integer);
var left, right, valNode, symIdx, si, pNil, rx, sx, foldDisp: Integer;
    resBase: Integer; bs: AnsiString;   { X64ResidentAddrReg: a resident pointer used as the base }
    wrFrozenPfx: Integer;   { length-prefix width of the frozen string being written }
    chrCmpPfx: Integer;     { length-prefix width of the frozen string in a Char<->String comparison }
    srcFrozenTk: TTypeKind; { frozen kind of a copy's SOURCE — its prefix width may differ from the dest's }
    memFrozenTk: TTypeKind; { frozen kind of a store-through-an-address DESTINATION }
    scFrac, scExp: Integer;   { scientific-write format, from SciFormatFor }
    allocaLoop: Integer;  { IR_ALLOCA's relocation loop: back edge, and the forward rel8 out of it }
    op: TTokenKind;
    cmpUnsigned, isAnsiStr, savedLValueWrite, skipLastArg, skipAllArgs: Boolean;
    pVarFastOp, pVarFastDone, pVarSlow3, pVarCmpOp: Integer;   { X64VarFloatArithOp's and X64VarFloatCmpOp's inline arms }
    pVarIntDone: Integer;   { ...and the int arm beside the float one }
    sVal: AnsiString;
    tk, lhsTk, rhsTk: TTypeKind;
    size: Integer;
    isSigned: Boolean;
    baseAddr, indexNode, lo, elemSize, offset, addressNode, valueNode: Integer;
    { SPECIAL_IN's element bounds. Int64 and SEPARATE from lo/elemSize above on
      purpose: those two are this routine's shared Integer scratch (elemSize is
      a real element size at three other sites), so widening them would reach
      far past the set path. Set elements are values, not sizes.
      bug-p-set-membership-item-constant-truncated-to-32-bits }
    setLo, setHi: Int64;
    argNode, pathIdx, procIdx, specialId, classIdx, slot, cpi, i, anonIdx, lastOrd: Integer;
    searchTop, pJzBump, pJaeTake, pJmpDone, pJbeNoGrow, pFreeNil: Integer;
    pAppendDone: Integer; moved: Boolean;
    pAnsiPadEnd: Integer;   { rel8 placeholder: jump past the nil-handle pad arm }
    pMagDone: Integer;   { the heap-magazine fast path's jump over the locked path; -1 = no fast path emitted }
    w1RightReg: Integer;   { -O3 W1: 0 = the normal rcx contract, else r12..r15 }
    shiftImmCnt: Integer;  { -O1 W1: >= 0 = a constant shift count NOT materialised into rcx }
    w1LeftReg: Integer;    { -O3 W1 slice 5: 0 = left is in rax, else r12..r15 read in place }
    w1WidenLeftReg: Integer;  { -O3 W1 slice 10: 0 = left load emitted, else the resident reg the widen must read }
    w1CmpRightKind, w1CmpRightReg, w1CmpRightOff: Integer;  { -O3 W1 slice 7 }
    strCmpRel: Boolean;    { this comparison releases an owned string operand }
    pAnsiAlloc, pAnsiShared, pAnsiTooSmall, pAnsiNoZeroGrow, pAnsiFastDone: Integer;
    pAnsiUseNeededNil, pAnsiUseNeededSmall, pAnsiMinDone, pAnsiCapDone: Integer;
    pDynZero, pDynNoOld, pDynKeepCopy, pDynNoRetain, pDynNoRetainCount: Integer;
    pDynFastNil, pDynFastShared, pDynFastShrink, pDynFastBig, pDynFastDone: Integer;
    pDynCapNil, pDynCapSmall, pDynCapDone: Integer;
    slDynFast: Boolean;    { the in-place dynarray grow path was emitted }
    slNoStrZero: Boolean;  { NilPy managed string: SetLength(s,0) keeps a real block }
    slDepth, slElemSize, slRetainTop, pSlRetainDone, slBaseRec, slMek, slProcIdx: Integer;
    slBaseTk: TTypeKind;
    wid, decs: Integer;
    pow2k: Integer;           { div/mod-by-power-of-two strength reduction }
    ncSrc, ncBytes: Integer;  { narrowing-cast fold }
    ncSigned: Boolean;
    arg1Node, arg2Node, arg3Node, val1Node, val2Node: Integer;
    itemNode, trueCount: Integer;
    trueJumps: array[0..127] of Integer;
    raiseClass: Integer;
    intIdx, sseIdx, nArgs, mStack, padBytes, extIdx, restoreOff, vaPopN: Integer;
    depthKnown: Boolean;   { this call pads by the counted depth (X64DepthOn) }
    argAl, callAl: Integer;   { the alignment a stack argument needs, and the most any of this call's does }
    depthBefore: Integer;  { the count before an old-style realignment, which puts rsp back exactly }
    argIsSse: TCallBoolArr;
    argNodeArr: TCallIntArr;
    { ARGUMENT vs ABI SLOT. `argIsSse`/`argNodeArr` above are indexed by
      ARGUMENT; the `slot*` arrays here are indexed by ABI SLOT, and slotArg[k]
      names the argument feeding slot k. slotArg is the IDENTITY today, because
      every argument occupies exactly one slot under the current convention --
      and that identity is precisely why a by-value aggregate cannot be passed
      correctly: SysV needs an argument to occupy 0, 1 or 2 register slots, or
      ceil(size/8) stack slots for MEMORY, which is not expressible while the two
      concepts share one index.
      Step 1 of
      bug-a-c-a-by-value-struct-parameter-is-passed-as-a-pointer-to-every-c-abi-callee,
      and deliberately INERT -- proven by byte-identical emitted images
      (tools/argslot_inertness.sh), not by a passing suite.
      argIsStack[] and argRegIdx[] were deleted rather than left beside these:
      after the conversion they were declarations with no readers (grep-verified,
      not assumed), and a stale parallel array is what the next reader updates. }
    nSlots, slotIdx: Integer;
    slotArg: TCallIntArr;
    slotIsSse: TCallBoolArr;
    slotIsStack: TCallBoolArr;
    slotRegIdx: TCallIntArr;
    { STEP 2. slotIsAgg[k] marks a slot carrying one EIGHTBYTE of a by-value
      aggregate, and slotSrcOff[k] says which one -- its byte offset inside the
      record. Together they are what makes slotArg non-injective: two slots can
      name the same argument and differ only here. }
    slotIsAgg: TCallBoolArr;
    slotSrcOff: TCallIntArr;
    { a slot of an __int128 argument: an aggregate's placement, but its value
      comes from rdx:rax, not from an address (ir_codegen_i128.inc) }
    slotI128: TCallBoolArr;
    slotExt: TCallBoolArr;   { a long double MEMORY arg: fill the 16-byte slot with 80 bits }
    { --os=nt: a by-value record to a DLL. 0 = an ordinary slot; 1, 2, 4, 8 =
      load that many bytes of the record into the slot (Win64 passes such a
      record as an integer); -1 = pass the address of the private copy
      (every other size). }
    winRecLoad: TCallIntArr;
    { a C register argument loaded straight into its register after the
      others are popped (CArgRegDirect) }
    slotDirect: TCallBoolArr;
    { --os=nt: the size of a record/array result from a DLL (0 = not one):
      1/2/4/8 come back in rax, a larger one through a hidden pointer in the
      FIRST argument slot (rcx), which shifts every argument by one. }
    winRetBytes: Integer;
    sysvRet, retC0, retC1: Integer;      { ABIX64SysVRet for this call's target }
    aggIsRef, aggIsArr: Boolean;
    aggRec, sysvSlots, aggK, aggPj: Integer;
    aggTk: TTypeKind;
    apR0, apR1: Integer;
    apMem, apS0, apS1, apAgg: Boolean;
begin
  { A write to StdErr: point the runtime writers at fd 2 for this ONE node
    (PXXOutFd, builtinheap.pas), let the inline syscalls read CurWriteFd, emit
    the node as usual, then restore both. A stdout write never gets here, so its
    code is unchanged. bug-a-stderr-writes-reach-stdout-on-every-target-but-x86-64 }
  if (not WriteFdWrapped) and IRWriteNodeToStdErr(node) then
  begin
    WriteFdWrapped := True;
    CurWriteFd := 2;
    if FindProc('PXXOutToStdErr') >= 0 then EmitCallProc(FindProc('PXXOutToStdErr'));
    IREmitNode(node);
    if FindProc('PXXOutToStdOut') >= 0 then EmitCallProc(FindProc('PXXOutToStdOut'));
    CurWriteFd := STDOUT;
    WriteFdWrapped := False;
    Exit;
  end;
  if node = -1 then Exit;

  { 128-bit integers live in rdx:rax and have their own arms; a 128-bit node
    no arm claims is refused, never emitted as one register.
    feature-c-int128-and-attribute-mode }
  if I128Claims(node) then
  begin
    I128EmitNode(node);
    Exit;
  end;
  { C long double at 80 bits. feature-c-long-double-arithmetic-is-a-doubles }
  if X80Claims(node) then
  begin
    X80EmitNode(node);
    Exit;
  end;
  { IR_INDEX / IR_FIELD / IR_LEA carry the ELEMENT's type but yield its ADDRESS }
  if I128Node(node) and (IRKind[node] <> IR_NOP) and (IRKind[node] <> IR_BLOCK) and
     (IRKind[node] <> IR_INDEX) and (IRKind[node] <> IR_FIELD) and (IRKind[node] <> IR_LEA) and
     { a call's 128-bit result arrives in rdx:rax (SysV), already the model }
     (IRKind[node] <> IR_CALL) and (IRKind[node] <> IR_CALL_IND) and
     { zeroing by byte count; the element type is not read }
     (IRKind[node] <> IR_DEFAULT_MEM) then
    Error('__int128: ' + IROpName(IRKind[node]) +
          ' of a 128-bit value is not supported yet (feature-c-int128-and-attribute-mode)');

  case IRKind[node] of
    IR_NOP, IR_BLOCK:
      begin end;
      
    IR_CONST_INT:
      begin
        MovRaxImm(IRIVal[node]);
      end;
      
    IR_CONST_STR:
      begin
        { Intern the string literal and load it }
        sVal := GetTokenStrFromRaw(IRA[node], IRB[node]);
        si := InternStr(sVal);
        EmitAsmX64(['mov rax, @data', Strs[si].Offset]);
      end;

    IR_CONST_DATA:
      begin
        { Absolute data address; IRIVal may be a negative dataref sentinel
          (record-desc/classref), resolved by the pre-link fixup pass. }
        EmitAsmX64(['mov rax, @data', Integer(IRIVal[node])]);
      end;

    IR_IO_LOCK:
      IREmitCodeCall(IOLockAddr);

    IR_IO_UNLOCK:
      IREmitCodeCall(IOUnlockAddr);

    IR_SET_SIGNAL:
      begin
        { SetSignalHandler(sig, handler): edi = sig, rsi = handler ->
          SigSetHook stub (store hook slot, fall through into the installer). }
        if NoSignals then
          Error('SetSignalHandler requires the signal runtime (built without it: --no-signals)');
        IREmitNode(IRB[node]);                  { rax = handler address }
        EmitAsmX64('push rax');
        IREmitNode(IRA[node]);                  { rax = signal number }
        EmitAsmX64(['mov rdi, rax', 'pop rsi']);
        IREmitCodeCall(SigSetHookAddr);
      end;

    IR_LABELADDR:
      begin
        { GNU `&&label` -> the label's code address as a value.

          `lea rax, [rip + disp32]` -- 48 8D 05 disp32 -- for the same reason
          IR_PROCADDR below uses one rather than a 64-bit immediate: an absolute
          code address in .text is an R_X86_64_64 that forces DT_TEXTREL and
          keeps the object out of a clean PIE.

          THE SAME FIXUP AS A FORWARD JUMP, and that is not a convenience, it is
          why this construct needs no relocation at all: LabelPositions holds an
          ABSOLUTE offset into the one module-wide code buffer, and a
          RIP-relative displacement is target - (here + 4) -- exactly the
          arithmetic IR_JUMP does. A backward reference resolves now, a forward
          one joins the same fixup list and is patched by the same pass. }
        EmitB($48); EmitB($8D); EmitB($05);
        if LabelPositions[IRA[node]] <> -1 then
          EmitI32(LabelPositions[IRA[node]] - (CodeLen + 4))
        else
        begin
          if LabelFixupCount >= MAX_IR then Error('label fixup overflow');
          LabelFixupPos[LabelFixupCount] := CodeLen;
          LabelFixupTarget[LabelFixupCount] := IRA[node];
          Inc(LabelFixupCount);
          EmitI32(0);
        end;
      end;

    IR_PROCADDR:
      begin
        { @proc -> load a function-pointer value. Internal routines use a
          finalized code-address fixup; imported routines load from the dynamic
          GOT on supported targets. }
        if ProcExternal[IRA[node]] then
        begin
          EmitExternalProcAddr(IRA[node]);
          Exit;
        end;
        { `lea rax, [rip+disp32]` (7 bytes), not `mov rax, imm64` (10). A code
          address held as a 64-bit IMMEDIATE is an absolute R_X86_64_64 in
          .text, which is the one thing that keeps an object out of a clean PIE
          -- ld will take it, but only by creating DT_TEXTREL, and `-z text`
          refuses it outright. This was the LAST such site after
          feature-a-x86-64-object-output-is-position-dependent, and it survived
          that ticket's measurement because test_emit_obj.pas takes no @proc:
          the census was of a population that could not contain it, for the
          second time in one piece of work.
          The field is 4 bytes now, so the writers patch it PC-relatively --
          both exec loops and writeELFRelX64General, all keyed on TargetArch,
          which is sound here because this is the only x86-64 emitter feeding
          ProcAddrFix (i386 has its own in ir_codegen386.inc, aarch64/arm32/
          xtensa store an 8-byte literal and keep PatchAddr8). }
        EmitB($48); EmitB($8D); EmitB($05); { lea rax, [rip+disp32] }
        if ProcAddrFixCount >= MAX_CALLFIX then Error('proc addr fixup overflow');
        ProcAddrFix[ProcAddrFixCount].CodePos := CodeLen;
        ProcAddrFix[ProcAddrFixCount].ProcIdx := IRA[node];
        Inc(ProcAddrFixCount);
        EmitI32(0);
      end;

    IR_CLASSREF:
      begin
        { metaclass value → mov rax, <address of class ci's RTTI blob>.
          UClsRTTIOff is only known after EmitRTTI (runs post-parse), so emit a
          per-class sentinel data-ref patched to the real offset in compiler.pas
          (mirrors the -100 RTTI-registry / -101 resource-table sentinels). }
        EmitAsmX64(['mov rax, @data', -(CLASSREF_DATAREF_BASE + IRA[node])]);
      end;

    IR_VMTADDR:
      { rax = address of class ci's VMT (the per-class identity stored at
        [instance+0]). VMT offsets are final at codegen (emitted during parse),
        so the data-ref is direct — same as instance construction. }
      begin EmitAsmX64(['mov rax, @data', UClsVMTOffset[IRA[node]]]); end;

    IR_SET_LIT:
      begin
        EmitAsmX64(['mov rax, @data', IRIVal[node]]);
      end;
      
    IR_ASM:
      { Blit the buffered bytes 1:1, except at a recorded global-var operand
        fixup: AsmParseOperand/EncModRMAbs couldn't call EmitGlobRef at parse
        time (AsmBytes offsets aren't final code positions), so they left a
        4-byte zero placeholder and a (AsmOff, BSSoff) entry in AsmGlobFix.
        Here CodeLen is finally correct, so call the real EmitGlobRef instead
        of copying those 4 placeholder bytes literally. }
      AsmBlitBuffered(IRA[node], IRB[node]);

    IR_RTTI_REG:
      begin
        EmitAsmX64(['mov rax, @data', -100]);
      end;

    IR_RESOURCES:
      begin
        EmitAsmX64(['mov rax, @data', -101]);
      end;

    IR_SYSCALL:
      begin
        { Raw syscall: args (nr, a0..a5) evaluated left-to-right onto the
          stack, then popped into rax, rdi, rsi, rdx, r10, r8, r9 (Linux
          x86-64 syscall convention). Result stays in rax. }
        argNode := IRA[node]; nArgs := 0;
        while argNode <> -1 do
        begin
          IREmitNode(IRA[argNode]);
          EmitAsmX64(['push rax']);
          Inc(nArgs);
          argNode := IRB[argNode];
        end;
        { The libc lowering is NOT here. Every caller of EmitSyscall sets up
          this same raw convention, so converting at that one choke point covers
          all 43 sites instead of this one, and keeps ONE copy of the sequence
          rather than a second that has to be kept in step.
          normalise-dont-special-case. feature-port-rtl-over-libc }
        for i := nArgs - 1 downto 0 do
          case i of
            0: EmitAsmX64(['pop rax']);
            1: EmitAsmX64(['pop rdi']);
            2: EmitAsmX64(['pop rsi']);
            3: EmitAsmX64(['pop rdx']);
            4: begin EmitAsmX64(['pop r10']); end;
            5: begin EmitAsmX64(['pop r8']); end;
            6: begin EmitAsmX64(['pop r9']); end;
          end;
        EmitSyscall;
      end;

    IR_COSWITCH:
      begin
        { __pxxcoswitch(pfrom, pto): evaluate both pointer args left-to-right
          onto the stack, pop into rdi (pfrom) / rsi (pto), then call the bare
          CoSwitch stub. }
        argNode := IRA[node];
        IREmitNode(IRA[argNode]);  EmitAsmX64(['push rax']); { pfrom -> push rax }
        argNode := IRB[argNode];
        IREmitNode(IRA[argNode]);  EmitAsmX64(['push rax']); { pto   -> push rax }
        EmitAsmX64(['pop rsi']); { = pto }
        EmitAsmX64(['pop rdi']); { = pfrom }
        { pxx internal ABI: CoSwitch saves only the GPR callee-saved set on the
          switched stack — the other context's code owns xmm8..13 while we are
          suspended. Save the pool to THIS frame's slots before switching and
          restore when this context is resumed (execution continues right after
          the CoSwitch call), so residents of every frame up-stack survive the
          excursion. No-op unless FxSaveOn (-O3 x86-64). }
        FloatPoolSave;
        IREmitCodeCall(CoSwitchAddr);
        FloatPoolRestore;
      end;

    IR_CLONE:
      begin
        { __pxxclone(flags, childStack, entry, arg, ctidptr): evaluate the five
          args left-to-right onto the stack, pop into the SysV arg regs
          rdi/rsi/rdx/rcx/r8 (the stub's input contract), then call the bare
          clone+trampoline stub. Result (child tid) stays in rax. The stub is
          emitted lazily (jmp-over) the first time we get here. }
        EnsureCloneStub;
        argNode := IRA[node]; nArgs := 0;
        while argNode <> -1 do
        begin
          IREmitNode(IRA[argNode]);
          EmitAsmX64(['push rax']);
          Inc(nArgs);
          argNode := IRB[argNode];
        end;
        for i := nArgs - 1 downto 0 do
          case i of
            0: EmitAsmX64(['pop rdi']); { (flags) }
            1: EmitAsmX64(['pop rsi']); { (childStack) }
            2: EmitAsmX64(['pop rdx']); { (entry) }
            3: EmitAsmX64(['pop rcx']); { (arg) }
            4: begin EmitAsmX64(['pop r8']); end; { (ctidptr) }
          end;
        IREmitCodeCall(CloneStubAddr);
      end;

    IR_TLSBASE:
      { __pxxTlsBase. The segment BASE is not readable as a register (rdgsbase
        needs CR4.FSGSBASE, which is not guaranteed), so read the self-pointer
        the installer parked at offset 0 -- the same trick glibc and musl use.
        GS because fs belongs to libc; see EmitTlsMainInstall. }
      begin
        { a negative ival names a C `__thread` symbol in an object (ELF TLS) }
        if IRIVal[node] < 0 then EmitElfTlsAddr(Integer(-IRIVal[node] - 1))
        else if IRIVal[node] = 2 then EmitTlsVarBase   { a variable's base, see TlsVarByLibc }
        else if TlsViaTeb then EmitTlsSelfLoad(0)
        else EmitAsmX64(['mov rax, gs:[%]', 0]);
      end;

    IR_FRAME:
      { get_frame: the current frame pointer. Every pxx prologue does
        `push rbp; mov rbp, rsp`, so rbp IS this function's frame and [rbp] the
        caller's. }
      begin
        EmitAsmX64(['mov rax, rbp']);
      end;

    IR_MULHI:
      begin
        { Unsigned 64x64->128; keep the high half. `mul r64` is fixed-operand:
          rax * rcx -> rdx:rax, so rdx is the result and rax the discarded low
          half. }
        IREmitNode(IRA[node]);
        EmitAsmX64(['push rax']); { (a) }
        IREmitNode(IRB[node]);
        EmitAsmX64([
          'mov rcx, rax',                        { (b) }
          'pop rax']);                           { (a) }
        EmitAsmX64(['mul rcx']); { mul rcx -> rdx:rax }
        EmitAsmX64(['mov rax, rdx']); { (high half) }
      end;

    IR_ATOMIC:
      begin
        { 32-bit atomic read-modify-write on addr^. Args evaluated left-to-right
          onto the stack; addr -> rcx, operands -> eax (+ edx for CAS). Old value
          returned in eax (auto zero-extends to rax). }
        argNode := IRA[node]; nArgs := 0;
        while argNode <> -1 do
        begin
          IREmitNode(IRA[argNode]);
          EmitAsmX64(['push rax']);
          Inc(nArgs);
          argNode := IRB[argNode];
        end;
        case IRIVal[node] of
          ATOMIC_CAS:
            begin
              { stack (top..bottom): newval, expected, addr }
              EmitAsmX64([
                'pop rdx',                             { (newval) }
                'pop rax',                             { (expected) }
                'pop rcx']);                           { (addr) }
              EmitAsmX64(['lock cmpxchg [rcx], edx']);
            end;                          { eax = old *addr }
          ATOMIC_ADD:
            begin
              { stack: delta, addr }
              EmitAsmX64([
                'pop rax',                             { (delta) }
                'pop rcx']);                           { (addr) }
              EmitAsmX64(['lock xadd [rcx], eax']);
            end;                          { eax = old *addr }
          ATOMIC_CAS64:
            begin
              { 64-bit CAS: same shape, REX.W-wide }
              EmitAsmX64([
                'pop rdx',                             { (newval) }
                'pop rax',                             { (expected) }
                'pop rcx']);                           { (addr) }
              EmitAsmX64(['lock cmpxchg [rcx], rdx']);
            end;                          { rax = old *addr }
          ATOMIC_ADD64:
            begin
              EmitAsmX64([
                'pop rax',                             { (delta) }
                'pop rcx']);                           { (addr) }
              EmitAsmX64(['lock xadd [rcx], rax']);
            end;                          { rax = old *addr }
          ATOMIC_XCHG64:
            begin
              EmitAsmX64([
                'pop rax',                             { (val) }
                'pop rcx',                             { (addr) }
                'xchg [rcx], rax']);                   { (implicitly locked) }
            end;                          { rax = old *addr }
          else { ATOMIC_XCHG }
            begin
              { stack: val, addr }
              EmitAsmX64([
                'pop rax',                             { (val) }
                'pop rcx',                             { (addr) }
                'xchg [rcx], eax']);                   { (implicitly locked) }
            end;                          { eax = old *addr }
        end;
      end;

    IR_YIELD:
      begin
        { Evaluate the yielded value into rax, store it into the instance's
          current slot, then CoSwitch back to the consumer. IRIVal = the
          generator's hidden self-pointer local sym idx. }
        IREmitNode(IRA[node]);                    { rax = value }
        { rcx = self }
        EmitAsmX64([
          'mov rcx, [rbp+%]', Syms[IRIVal[node]].Offset,
          'mov [rcx+%], rax', CO_OFF_CURRENT,
          'lea rdi, [rcx+%]', CO_OFF_GENCTX,     { (from) }
          'lea rsi, [rcx+%]', CO_OFF_CALLERCTX]); { (to) }
        { pxx internal ABI: pool save/restore around the switch — see the
          IR_COSWITCH comment. }
        FloatPoolSave;
        IREmitCodeCall(CoSwitchAddr);
        FloatPoolRestore;
      end;

    IR_CALL_IND:
      begin
        cpi := IRIVal[node];                       { signature proc index }
        nArgs := Procs[cpi].ParamCount + IRC[node]; { + injected Self for method ptr }
        if (cpi >= 0) and ProcCdecl[cpi] then
        begin
          { System V (cdecl) indirect call through a `cdecl` proc-type value:
            integer/pointer args -> rdi,rsi,rdx,rcx,r8,r9; floating args ->
            xmm0..xmm7 (classes counted independently); callee through r11; the
            stack 16-byte-aligned at the call (libc SSE code requires it). Stack
            spill (>6 int / >8 float), by-value structs and varargs are not
            modelled yet. Lets a dlsym'd C function with float args call right. }
          intIdx := 0; sseIdx := 0;
          sysvRet := ABIX64SysVRet(cpi, retC0, retC1);
          if (sysvRet = 0) and (IRCallDest[node] >= 0) then intIdx := 1;
          argNode := IRB[node]; i := 0;
          while argNode <> -1 do
          begin
            X64CallArgsCap(i + 1, argIsSse, argNodeArr);
            argNodeArr[i] := IRA[argNode];
            { Self (i < IRC, injected for a method ptr) is a pointer -> int class.
              A variadic arg (index past the declared params) has no Params[] slot,
              so classify it by its own IR type — reading Params[] there would be
              out of bounds. C default-argument-promotion carries variadic floats
              as double, so no single-precision narrowing applies to them. }
            { A by-REF param is a POINTER whatever its declared type -> int
              class. Without this, `var d: Double` went through xmm while the
              callee read a pointer from a GP register and the program
              SEGFAULTED. This is the INDIRECT path, which is the one a
              function-pointer call actually takes; the direct IR_CALL path
              carries the same correction.
              bug-a-a-by-ref-float-param-through-a-cdecl-fnptr-is-classified-sse }
            if (i >= IRC[node]) and ((i - IRC[node]) < Procs[cpi].ParamCount) then
              argIsSse[i] := TypeIsFloat(Procs[cpi].Params[i - IRC[node]].TypeKind) and
                             (not Procs[cpi].Params[i - IRC[node]].IsRef)
            else
              argIsSse[i] := (i >= IRC[node]) and TypeIsFloat(IntToTypeKind(IRTk[argNodeArr[i]]));
            argNode := IRB[argNode]; Inc(i);
          end;
          { Actual argument count — for a variadic callee this exceeds
            ParamCount+IRC (the extra `...` args), so use the walked count, not
            the declared-parameter count, or the trailing args are dropped. }
          nArgs := i;
          { Register/stack split, the two classes counted independently — same
            scheme as the direct C call above; args past rdi..r9 / xmm0..7
            spill to the outgoing stack area (quickjs's 8-arg fn pointers). }
          { Slot assignment, the INDIRECT sibling of the direct arm's loop. Note
            the division the direct arm makes in one pass: argIsSse[i] above is a
            property of the ARGUMENT (which class its type belongs to), while
            slotIsSse/slotRegIdx/slotIsStack describe the SLOTS it occupies. One
            each today; that is the convention, not SysV.
            Converted together with the direct arm rather than after it: a change
            applied to one of these two and not the other is exactly how the
            32-bit-return widening sat half-applied for months, in these same two
            arms. }
          mStack := 0; nSlots := 0; callAl := 16;
          for i := 0 to nArgs - 1 do
          begin
            { The SIGNATURE's view, shifted by the injected Self the way
              argIsSse above is. Below the range is Self (a pointer, INTEGER);
              above it is a variadic tail, already promoted, classified by its
              own node type. Neither can be an aggregate, so neither carries a
              record id. }
            aggPj := i - IRC[node];
            if (aggPj >= 0) and (aggPj < Procs[cpi].ParamCount) then
            begin
              aggTk := Procs[cpi].Params[aggPj].TypeKind;
              aggIsRef := Procs[cpi].Params[aggPj].IsRef;
              aggIsArr := Procs[cpi].Params[aggPj].IsArray;
              aggRec := ProcParamRecId[cpi * MAX_PROC_PARAMS + aggPj];
            end
            else
            begin
              if aggPj < 0 then aggTk := tyPointer
              else aggTk := IntToTypeKind(IRTk[argNodeArr[i]]);
              aggIsRef := False; aggIsArr := False; aggRec := REC_NONE;
              { ...except that a struct in the tail is one: its record travels
                on the value node, as in the direct arm.
                bug-c-a-struct-in-the-variadic-tail-of-an-indirect-call-is-passed-as-a-pointer }
              if (aggPj >= 0) and (IRArgRecId[argNodeArr[i]] > REC_NONE) then
              begin
                aggRec := IRArgRecId[argNodeArr[i]];
                aggTk := tyRecord;
              end;
            end;
            ABISysVArgPlace(aggTk, aggIsRef, aggIsArr, aggRec, intIdx, sseIdx,
                            sysvSlots, apMem, apS0, apS1, apR0, apR1, apAgg);
            { A MEMORY-class aggregate takes ONE slot, however big it is. The
              stack loop below already pushes every eightbyte of an aggregate from
              its highest slot (slotSrcOff says how many), so the per-eightbyte
              slots only ever counted toward the slot bound. A 2400-byte struct
              (libcrux's MlKemPrivateKey, dropbear's mlkem768.c) needs 300 and
              was refused. One slot, mStack advanced by the full eightbyte count:
              the same pushes in the same order, so the bytes do not change. }
            { SysV: an __int128 in memory sits at a 16-byte aligned slot. The
              stack area starts 16-aligned, so an odd eightbyte position gets
              a pad slot first (slotArg -1: `sub rsp, 8` in the push loop).
              gcc and pxx disagreed on every stack-passed __int128 before.
              feature-c-int128-other-targets-float-and-narrow-modes }
            argAl := 0;
            if apMem and apAgg then argAl := SysVMemArgAlign(aggTk, aggRec, aggIsRef, aggIsArr);
            if argAl > callAl then callAl := argAl;
            while (argAl > 0) and ((mStack * 8) mod argAl <> 0) do
            begin
              X64CallSlotsCap(nSlots + 1, slotArg, slotRegIdx, slotSrcOff, winRecLoad, slotIsSse, slotIsStack, slotIsAgg, slotI128, slotExt, slotDirect);
              slotArg[nSlots] := -1;
              slotIsAgg[nSlots] := False;
              slotI128[nSlots] := False;
              slotExt[nSlots] := False;
              slotSrcOff[nSlots] := 0;
              slotIsSse[nSlots] := False;
              slotIsStack[nSlots] := True;
              Inc(mStack);
              Inc(nSlots);
            end;
            if apMem and apAgg and (sysvSlots > 1) then
            begin
              X64CallSlotsCap(nSlots + 1, slotArg, slotRegIdx, slotSrcOff, winRecLoad, slotIsSse, slotIsStack, slotIsAgg, slotI128, slotExt, slotDirect);
              slotArg[nSlots] := i;
              slotIsAgg[nSlots] := True;
              slotI128[nSlots] := TypeIsInt128(aggTk) and (not aggIsRef) and (not aggIsArr);
              slotExt[nSlots] := (aggTk = tyExtended) and (not aggIsRef) and (not aggIsArr);
              slotSrcOff[nSlots] := (sysvSlots - 1) * 8;
              slotIsSse[nSlots] := False;
              slotIsStack[nSlots] := True;
              mStack := mStack + sysvSlots;
              Inc(nSlots);
            end
            else
            for aggK := 0 to sysvSlots - 1 do
            begin
              X64CallSlotsCap(nSlots + 1, slotArg, slotRegIdx, slotSrcOff, winRecLoad, slotIsSse, slotIsStack, slotIsAgg, slotI128, slotExt, slotDirect);
              slotArg[nSlots] := i;
              slotIsAgg[nSlots] := apAgg;
              slotI128[nSlots] := apAgg and TypeIsInt128(aggTk) and (not aggIsRef) and (not aggIsArr);
              slotExt[nSlots] := apAgg and (aggTk = tyExtended) and (not aggIsRef) and (not aggIsArr);
              slotSrcOff[nSlots] := aggK * 8;
              if apMem then
              begin
                slotIsSse[nSlots] := False;
                slotIsStack[nSlots] := True;
                Inc(mStack);
              end
              else
              begin
                if aggK = 0 then
                begin slotIsSse[nSlots] := apS0; slotRegIdx[nSlots] := apR0; end
                else
                begin slotIsSse[nSlots] := apS1; slotRegIdx[nSlots] := apR1; end;
                slotIsStack[nSlots] := slotRegIdx[nSlots] < 0;
                if slotIsStack[nSlots] then Inc(mStack);
              end;
              Inc(nSlots);
            end;
          end;
          IREmitNode(IRA[node]); EmitAsmX64(['push rax']); { push callee; P = &this slot }
          { Align + reserve, saving P (= rsp, pointing at the callee slot) below
            the arg area: after `push r11` rsp = aligned-8, so the saved-P slot
            plus mStack 8-byte args needs 8 more pad when mStack is even for the
            call-site 16-alignment. }
          { A counted depth (X64DepthOn): pad by it, and find the callee at
            [rsp + args + pad] at the call. A callee that returns twice
            (setjmp through this pointer, the reason for IRCallRspSlot) is
            fine here too: nothing is read back from the stack after the
            call, `add rsp, N` from the rsp longjmp restores is exact. }
          depthKnown := X64DepthOn and (X64KnownDepth >= 0) and (callAl <= 16);   { known modulo 16 only }
          depthBefore := X64KnownDepth;
          if depthKnown then
            padBytes := X64CallPadKnown(mStack * 8)
          else
          begin
          EmitSaveCallerRspX64(callAl);             { r11 = P ; and rsp, -16 ; push r11 }
          if IRCallRspSlot[node] >= 0 then
            EmitAsmX64(['mov [rbp+%], r11', Syms[IRCallRspSlot[node]].Offset]);
          if callAl > 16 then
          begin
            padBytes := (callAl - (8 + mStack * 8) mod callAl) mod callAl;
            if padBytes > 0 then EmitAsmX64(['sub rsp, %', padBytes]);
          end
          else if (mStack and 1) = 0 then
          begin
            padBytes := 8;
            EmitAsmX64(['sub rsp, 8']);
          end
          else
            padBytes := 0;
          end;
          { Stack args, right-to-left (leftmost ends at the lowest address, at
            rsp when the call happens — SysV). }
          for slotIdx := nSlots - 1 downto 0 do
            if slotIsStack[slotIdx] then
            begin
              i := slotArg[slotIdx];
              if i < 0 then begin EmitAsmX64(['sub rsp, 8']); Continue; end;   { the __int128 pad slot }
              if slotIsAgg[slotIdx] then
              begin
                { Evaluated ONCE, at the argument's highest slot, eightbytes
                  pushed high->low -- the direct arm's rule, in the arm that
                  needs it for the same reason. }
                if (slotIdx < nSlots - 1) and (slotArg[slotIdx + 1] = i) then Continue;
                if slotExt[slotIdx] then
                begin
                  X80PushArg(argNodeArr[i]);
                  Continue;
                end;
                if slotI128[slotIdx] then
                begin
                  I128EmitValue(argNodeArr[i]);
                  EmitAsmX64(['push rdx', 'push rax']);
                  Continue;
                end;
                IREmitNode(argNodeArr[i]);
                aggK := slotSrcOff[slotIdx] div 8;
                while aggK >= 0 do
                begin
                  if aggK = 0 then begin EmitAsmX64(['push qword [rax]']); end
                  else begin EmitAsmX64(['push qword [rax+%]', aggK * 8]); end;
                  Dec(aggK);
                end;
                Continue;
              end;
              IREmitNode(argNodeArr[i]);
              if (i >= IRC[node]) and ((i - IRC[node]) < Procs[cpi].ParamCount) then
                X64NarrowStackFloat(cpi, i - IRC[node]);
              EmitAsmX64(['push rax']); { push arg }
            end;
          { Register args: push right-to-left, pop left-to-right into the ABI
            registers. slotArg is no longer injective -- an aggregate owns two
            slots -- so "each arg evaluated once" is now enforced HERE rather
            than inherited from the convention, exactly as in the direct arm. }
          for slotIdx := nSlots - 1 downto 0 do
            if not slotIsStack[slotIdx] then
            begin
              i := slotArg[slotIdx];
              if slotIsAgg[slotIdx] then
              begin
                if (slotIdx < nSlots - 1) and (slotArg[slotIdx + 1] = i) then Continue;
                if slotExt[slotIdx] then
                begin
                  X80PushArg(argNodeArr[i]);
                  Continue;
                end;
                if slotI128[slotIdx] then
                begin
                  I128EmitValue(argNodeArr[i]);
                  EmitAsmX64(['push rdx', 'push rax']);
                  Continue;
                end;
                IREmitNode(argNodeArr[i]);
                aggK := slotSrcOff[slotIdx] div 8;
                while aggK >= 0 do
                begin
                  if aggK = 0 then begin EmitAsmX64(['push qword [rax]']); end
                  else begin EmitAsmX64(['push qword [rax+%]', aggK * 8]); end;
                  Dec(aggK);
                end;
                Continue;
              end;
              IREmitNode(argNodeArr[i]);
              EmitAsmX64(['push rax']); { push arg }
            end;
          for slotIdx := 0 to nSlots - 1 do
            if not slotIsStack[slotIdx] then
            begin
              i := slotArg[slotIdx];
              if slotIsSse[slotIdx] and (slotRegIdx[slotIdx] >= 16) then
                X64PopXmmHigh(slotRegIdx[slotIdx] - 16)
              else if slotIsSse[slotIdx] then
              begin
                EmitAsmX64(['pop rax']);
                EmitAsmX64(['movq %xmm, rax', slotRegIdx[slotIdx]]);
                if (i >= IRC[node]) and ((i - IRC[node]) < Procs[cpi].ParamCount) and
                   (Procs[cpi].Params[i - IRC[node]].TypeKind = tySingle) then
                  EmitAsmX64(['cvtsd2ss %xmm, %xmm', slotRegIdx[slotIdx], slotRegIdx[slotIdx]]);
              end
              else
                case slotRegIdx[slotIdx] of
                  0: EmitAsmX64(['pop rdi']);
                  1: EmitAsmX64(['pop rsi']);
                  2: EmitAsmX64(['pop rdx']);
                  3: EmitAsmX64(['pop rcx']);
                  4: begin EmitAsmX64(['pop r8']); end;
                  5: begin EmitAsmX64(['pop r9']); end;
                end;
            end;
          if IRCallDest[node] >= 0 then
          begin
            { Aggregate (e.g. quickjs's 16-byte JSValue) result: pxx bodies
              return aggregates through a hidden caller-destination in r10
              (RetViaHiddenDest — the callee prologue stashes it, the epilogue
              fills it). The internal indirect arm below already passes it;
              without this the cdecl arm left r10 garbage and every C intrinsic
              returning a struct through a fn-pointer table came back empty.
              True-SysV rax:rdx struct returns from EXTERN (dlsym) targets stay
              unmodelled, same caveat as the direct C-call path. Evaluated
              after the register pops (clobbers rax), before the vararg count. }
            IREmitNode(IRCallDest[node]);
            EmitAsmX64(['mov r10, rax']);
            if sysvRet = 0 then EmitAsmX64(['mov rdi, rax']);   { SysV MEMORY }
          end;
          { mov eax, #vector-regs (vararg ABI); `xor eax, eax` (2 bytes, not 5)
            for 0. Nothing between here and the call reads the flags. }
          if not X64CallNeedsAl(cpi, nArgs - IRC[node]) then
          else if sseIdx = 0 then EmitAsmX64(['xor eax, eax'])
          else EmitAsmX64(['mov eax, %', sseIdx]);
          { Callee: the saved-P slot sits above the pad + stack args. }
          if depthKnown then
            EmitAsmX64(['mov r11, [rsp+%]', mStack * 8 + padBytes])   { = callee }
          else
          begin
          EmitLoadSavedRspX64(mStack * 8 + padBytes);   { r11 = P }
          EmitAsmX64(['mov r11, [r11]']); { = callee }
          end;
          { pxx internal ABI: cdecl target runs under SysV (all XMM volatile) —
            save the callee-saved xmm8..13 pool around the call. --os=nt asks
            where the pointer points first (EmitWinCheckedIndirectCall). }
          if WinIndirectChecked then
          begin
            WinCallDestFirst := False;
            WinCallNote(nSlots, slotIsSse, slotIsStack, slotIsAgg, slotRegIdx);
            EmitWinCheckedIndirectCall(sseIdx);
          end
          else
          begin
          FloatPoolSave;
          if depthKnown then X64CallCheckKnown;
          if ProcMsAbi[cpi] and (TargetKernel <> KERNEL_WINDOWS) then
            EmitMsAbiCallR11(nSlots, slotIsSse, slotIsAgg, IRCallDest[node] >= 0)
          else
          EmitIndirectCallR11;
          FloatPoolRestore;
          end;
          if depthKnown then
            X64CallDropKnown(mStack * 8 + padBytes + 8)   { pad, arguments and the callee slot }
          else
          begin
          if IRCallRspSlot[node] >= 0 then
          begin
            { from the frame: a second return (setjmp) finds it intact }
            EmitAsmX64(['mov r11, [rbp+%]', Syms[IRCallRspSlot[node]].Offset]);
            if X64AllocaBaseOff <> 0 then
              EmitAsmX64(['add r11, [rbp+%]', X64AllocaBaseOff]);
            EmitAsmX64(['mov rsp, r11']);
          end
          else
            EmitRestoreCallerRspX64(mStack * 8 + padBytes);
          { rsp is back where the save found it: so is the count (a
            returns-twice body still counts its other calls) }
          X64KnownDepth := depthBefore;
          EmitAsmX64(['add rsp, 8']); { (pop callee) }
          end;
          if (sysvRet > 0) and (IRCallDest[node] >= 0) then
            IREmitSysVRetStore(IRCallDest[node], sysvRet, retC0, retC1,
                               RecSize(ProcRetRecId[cpi]));
          if Procs[cpi].RetType = tyExtended then
            X80TakeSt0(node)
          else
          if TypeIsFloat(Procs[cpi].RetType) then
          begin
            if Procs[cpi].RetType = tySingle then
              begin EmitAsmX64(['cvtss2sd xmm0,xmm0']); end;
            EmitAsmX64(['movq rax, xmm0']);
          end
          else if TypeSigned(Procs[cpi].RetType) and
                  (TypeSlotSize(Procs[cpi].RetType) = 4) then
          begin
            { THE SIBLING of the direct-call cdqe above (search this file for
              bug-c-crtl-pulled-fn-inline-signed-compare): SysV defines only EAX
              for a 32-bit `int` return, the upper half of RAX is undefined, and
              the value model treats every result as full 64-bit. The direct arm
              was fixed; this one was not, so the same negative return read as a
              large positive whenever it was USED INLINE rather than stored to an
              int first -- `if f("abc","abd") != dl` compared a raw RAX against a
              movslq'd local and took the wrong branch, silently, with no crash.

              UNCONDITIONAL here, where the direct arm asks ProcExternal first,
              because `cpi` is the proc-TYPE signature and not the callee: an
              indirect call cannot know whether it lands on a C extern or on a
              pxx body compiled cdecl. That costs nothing -- a pxx body already
              leaves a sign-extended RAX, and cdqe on an already-extended value
              is idempotent. The guard that matters is the 4-byte SIGNED one,
              which is exact for either producer.

              Fixed on the fly 2026-09-01, no ticket; the sibling's is
              bug-c-crtl-pulled-fn-inline-signed-compare and LOGBOOK.md carries the
              line. }
            EmitAsmX64(['cdqe']); { cdqe: sign-extend eax -> rax }
          end;
        end
        else
        begin
          { Internal Pascal convention (all args in integer registers, <=6).
            Evaluate the callee first and keep it deepest on the stack so arg
            evaluation cannot clobber it; pop args into the ABI registers, then
            pop the callee into r11 and call. }
          if nArgs > 6 then
          begin
            { ALL-STACK convention, the mirror of the >6 DIRECT call: callee
              pushed deepest, args left-to-right on top (arg0 deepest of the
              args — the layout the callee's >6 prologue reads); the callee
              address is retrieved from below the args, and the caller pops
              args + callee after. Reached only by the bound-compiled-fn
              bridge (pyboundfn_call_ptr's 7+-arg fan-out); ordinary indirect
              calls stay on the register arm below. }
            IREmitNode(IRA[node]); EmitAsmX64(['push rax']); { push callee addr (deepest) }
            argNode := IRB[node];
            while argNode <> -1 do
            begin
              IREmitNode(IRA[argNode]);
              EmitAsmX64(['push rax']); { push arg }
              argNode := IRB[argNode];
            end;
            if IRCallDest[node] >= 0 then
            begin
              { the hidden result destination, as in the register arm below:
                without it the callee wrote its result through whatever r10 held }
              IREmitNode(IRCallDest[node]);
              EmitAsmX64(['mov r10, rax']);
            end;
            EmitAsmX64(['mov r11, qword [rsp+%]', nArgs * 8]); { mov r11, [rsp + nArgs*8] = callee }
            EmitIndirectCallR11;
            EmitAsmX64(['add rsp, %', (nArgs + 1) * 8]); { add rsp: args + callee }
          end
          else
          begin
          IREmitNode(IRA[node]); EmitAsmX64(['push rax']); { = callee addr }
          { -O2 (promoted from -O3 2026-07-11): the last arg's push/pop pair is back-to-back — keep it in rax
            and mov it into its register (same as the direct-call collapse). }
          skipLastArg := (OptLevel >= 2) and (nArgs >= 1);
          argNode := IRB[node];
          while argNode <> -1 do
          begin
            IREmitNode(IRA[argNode]);
            if not (skipLastArg and (IRB[argNode] = -1)) then
              EmitAsmX64(['push rax']);
            argNode := IRB[argNode];
          end;
          if skipLastArg then
            case nArgs - 1 of
              0: begin EmitAsmX64(['mov rdi, rax']); end;
              1: begin EmitAsmX64(['mov rsi, rax']); end;
              2: begin EmitAsmX64(['mov rdx, rax']); end;
              3: begin EmitAsmX64(['mov rcx, rax']); end;
              4: begin EmitAsmX64(['mov r8, rax']); end;
              5: begin EmitAsmX64(['mov r9, rax']); end;
            end;
          for i := nArgs - 1 - Ord(skipLastArg) downto 0 do
            case i of
              0: EmitAsmX64(['pop rdi']);
              1: EmitAsmX64(['pop rsi']);
              2: EmitAsmX64(['pop rdx']);
              3: EmitAsmX64(['pop rcx']);
              4: begin EmitAsmX64(['pop r8']); end;
              5: begin EmitAsmX64(['pop r9']); end;
            end;
          if IRCallDest[node] >= 0 then
          begin
            { aggregate / frozen-string result via the hidden dest in r10 }
            IREmitNode(IRCallDest[node]);
            EmitAsmX64(['mov r10, rax']);
          end;
          EmitAsmX64(['pop r11']); { = callee }
          { pxx internal ABI: an indirect target can't be proven to honor the
            xmm8..13 callee-saved convention (a proc-typed value may hold an
            @extern) — save the pool around the call. No-op unless FxSaveOn. }
          FloatPoolSave;
          EmitIndirectCallR11;
          FloatPoolRestore;
          end;
        end;
      end;

    IR_LOAD_SYM:
      begin
        { -O3 store->reload elimination: the statement immediately before this
          one stored this very symbol and nothing at all was emitted in
          between, so rax still holds the value — only the width fixup is left.
          Set by IRMarkRedundantReloads; False below -O3, except C at -O2.

          The CodeLen test is not belt-and-braces, it is the SECOND HALF of the
          premise. The mark is made by IRFirstEvaluated, a hand-maintained mirror
          of the operand-order guard chain below, and the mirror does not know
          about every arm — W1 slice 9 evaluates the RIGHT operand first and was
          added to the emitter only. `ReloadRaxCodeLen` is CodeLen at the start
          of this statement, so `CodeLen = ReloadRaxCodeLen` says "nothing has
          been emitted yet in this statement", which is the mark's own claim,
          verified where it is used instead of predicted where it is made. }
        if IRLoadRedundant[node] and (CodeLen = ReloadRaxCodeLen) then
        begin
          EmitReExtendRax(IRA[node]);
          Exit;
        end;
        { PXXDBG=a.reload:* prints the MARKS; this prints the marks the emitter
          then DECLINED, which is the only visible cost of the check and the
          number to watch if the mirror drifts further. A decline is not a bug —
          it is the pass correctly refusing a stale prediction. }
        if IRLoadRedundant[node] and PxxDbgWants('a.reload', '*') then
          WriteLn('PXXDBG a.reload DECLINED node ', node, ' sym ',
                  Syms[IRA[node]].Name, ' (', CodeLen - ReloadRaxCodeLen,
                  ' bytes already emitted this statement)');
        EmitLoadVar(IRA[node]);
        { EmitLoadVar leaves floats in xmm0, but the IR value model carries
          floats as double bits in rax. Bridge xmm0 -> rax. }
        if TypeIsFloat(Syms[IRA[node]].TypeKind) then
          begin EmitAsmX64(['movq rax, xmm0']); end;
      end;
      
    IR_STORE_SYM:
      begin
        symIdx := IRA[node];
        if Syms[symIdx].IsArray and (Syms[symIdx].ArrLen = -1) then
        begin
          IREmitNode(IRB[node]);                   { rax = new data pointer }
          { Move semantics: a fresh user-function result already carries the +1
            destined for this owner (it was retained by the callee's
            `Result := X` and excluded from the callee's scope-exit release), so
            retaining again here would leak one reference. Intrinsic results
            (IRA < 0) keep the conservative retain. }
          if not IRNodeOwnsFreshCallResult(IRB[node]) then
            EmitDynArrayRetain;
          EmitAsmX64(['push rax']); { push new data pointer }
          if (Syms[symIdx].Kind = skParam) and Syms[symIdx].IsRef then
          begin
            { A by-ref (var/out) dynarray param: the frame slot holds the ADDRESS
              of the caller's handle, not the handle. Reading and writing
              [rbp+off] directly — what the arms below do — therefore released
              the caller's slot ADDRESS as if it were a heap block and published
              the new handle over the callee's copy of the pointer, so every
              whole-array assignment to a `var`/`out` dynarray parameter was
              silently discarded: `d := e`, `d := nil`, `d := Copy(e)`,
              `d := F()`, `out` as well as `var`, and from a nested routine too.
              `SetLength(d, n)` and `d[0] := x` always worked (both go through
              IR_LEA, which has had the by-ref arm all along), which is what made
              dynarrays through `var` look like they worked.

              x86-64 ONLY: i386, aarch64, arm32 and riscv32 were all measured
              CORRECT here before this fix, so the IR shape was never the
              problem and must not be changed to route around this — the same
              deref belongs here, exactly as EmitPublishManagedString has carried
              it for the AnsiString case in this very file.
              bug-a-a-whole-dynarray-assignment-to-a-var-parameter-is-discarded }
            EmitAsmX64([
              'mov rcx, [rbp+%]', Syms[symIdx].Offset,   { rcx = &caller_slot }
              'mov rax, [rcx]',                          { rax = old handle }
              'push rax',                                { [rsp]=old, [rsp+8]=new }
              'mov rax, [rsp+8]',                        { rax = new }
              'mov [rcx], rax',                          { publish into the CALLER }
              'pop rax'                                  { rax = old; [rsp]=new }
            ]);
          end
          else
          begin
            if Syms[symIdx].Kind = skGlobal then
              begin EmitAsmX64(['mov rax, [@glob]', Syms[symIdx].Offset]); end
            else
              begin EmitAsmX64(['mov rax, qword [rbp+%]', Syms[symIdx].Offset]); end;
            EmitAsmX64(['push rax']); { push old data pointer }
            EmitAsmX64(['mov rax, [rsp+8]']);
            if Syms[symIdx].Kind = skGlobal then
              begin EmitAsmX64(['mov [@glob], rax', Syms[symIdx].Offset]); end
            else
              begin EmitAsmX64(['mov qword [rbp+%], rax', Syms[symIdx].Offset]); end;
            EmitAsmX64(['pop rax']); { = old data pointer }
          end;
          EmitDynArrayReleaseForSym(symIdx);
          EmitAsmX64(['pop rax']); { = new data pointer }
        end
        else if Syms[symIdx].TypeKind = tyAnsiString then
        begin
          valueNode := IRB[node];
          if IRIsSelfStrAppend(symIdx, valueNode) then
            { `s := s + x`: append into s's own block. PXXStrAppend performs the
              whole slot update, so none of the retain/release paths below run. }
            EmitAnsiStrAppendToSym(symIdx, IRB[valueNode])
          else if (IRKind[valueNode] = IR_CALL) and (IRA[valueNode] = -Ord(tkArgStr)) then
          begin
            { managed ParamStr/ArgStr: build a managed string from argv[i] and
              publish into dst. The value-build path below would otherwise emit the
              1-arg ArgStr call, whose codegen expects the 2-arg statement form. }
            argNode := IRB[valueNode];
            IREmitNode(IRA[argNode]);   { rax = argv index }
            EmitArgvToStringManaged(symIdx);
          end
          else
          begin
          if IRKind[valueNode] = IR_CONST_STR then
          begin
            if not EmitStaticLitHandle(valueNode) then
            begin
              sVal := GetTokenStrFromRaw(IRA[valueNode], IRB[valueNode]);
              si := InternStr(sVal);
              EmitAsmX64(['mov rsi, @data', Strs[si].Offset + 8]);
              EmitB($48); EmitB($BF); EmitI64(Strs[si].Len);
              IREmitCodeCall(AnsiStrFromLiteralAddr);
            end;
          end
          else
          begin
            IREmitNode(valueNode);
            if IntToTypeKind(IRTk[valueNode]) = tyChar then
            begin
              if not EmitStaticCharHandle(valueNode) then
              begin
                EmitAsmX64([
                  'push rax',                            { (char code) }
                  'mov rsi, rsp',
                  'mov rdi, 1']);
                IREmitCodeCall(AnsiStrFromLiteralAddr);
                EmitAsmX64(['pop rcx']); { (restore stack) }
              end;
            end
            else if TypeIsFrozenString(IntToTypeKind(IRTk[valueNode])) then
            begin
              { Any frozen inline string source (tyString, or a tyFixedString
                reached e.g. through a pointer deref `p^` that escapes the
                StrValTk value-kind normalisation) materialises into a managed
                handle. Without this a tyFixedString source fell through to the
                bogus retain path and stored an empty/garbage handle. }
              EmitAnsiStrFromInlineStringTk(IRFrozenKindOfAddr(valueNode));
            end
            else if not IRNodeOwnsManagedStr(valueNode) then
            begin
              { A concat result (BINOP) or a fresh user-function result (IR_CALL,
                IRA >= 0) is already refcount 1 for this owner — move it instead
                of retaining, otherwise the handle leaks one reference. }
              IREmitCodeCall(AnsiStrRetainAddr);
            end;
          end;
          EmitAsmX64(['push rax']); { push new pointer }
          if (Syms[symIdx].Kind = skParam) and Syms[symIdx].IsRef then
          begin
            { by-ref (var/out) managed string: the param slot holds the ADDRESS
              of the caller's handle slot. Release the old handle there, publish
              the new one into the caller's slot — not the local param copy. }
            EmitAsmX64(['mov rcx, [rbp+%]', Syms[symIdx].Offset]); { = caller slot addr }
            EmitAsmX64(['mov rax, [rcx]']); { = old }
            EmitAsmX64(['push rax']); { push old pointer }
            EmitAsmX64(['mov rax, [rsp+8]']); { = new }
            EmitAsmX64(['mov [rcx], rax']);
            EmitAsmX64(['pop rax']); { = old pointer }
            IREmitCodeCall(AnsiStrReleaseAddr);
            EmitAsmX64(['pop rax']); { = new pointer }
          end
          else
          begin
            if Syms[symIdx].Kind = skGlobal then
              begin EmitAsmX64(['mov rax, [@glob]', Syms[symIdx].Offset]); end
            else
              begin EmitAsmX64(['mov rax, qword [rbp+%]', Syms[symIdx].Offset]); end;
            EmitAsmX64(['push rax']); { push old pointer }
            EmitAsmX64(['mov rax, [rsp+8]']);
            if Syms[symIdx].Kind = skGlobal then
              begin EmitAsmX64(['mov [@glob], rax', Syms[symIdx].Offset]); end
            else
              begin EmitAsmX64(['mov qword [rbp+%], rax', Syms[symIdx].Offset]); end;
            EmitAsmX64(['pop rax']); { = old pointer }
            IREmitCodeCall(AnsiStrReleaseAddr);
            EmitAsmX64(['pop rax']); { = new pointer }
          end;
          end;
        end
        else if TypeIsFrozenString(Syms[symIdx].TypeKind) and not Syms[symIdx].IsArray then
        begin
          valueNode := IRB[node];
          if (IRKind[valueNode] = IR_CALL) and (IRA[valueNode] = -Ord(tkArgStr)) then
          begin
            argNode := IRB[valueNode];
            IREmitNode(IRA[argNode]); { rax = argv index }
            EmitArgvToString(symIdx);
          end
          else
          begin
            IREmitNode(valueNode); { rax = source string address (or char ordinal) }
            EmitAsmX64(['push rax']); { push source }
            if Syms[symIdx].Kind = skGlobal then
            begin
              EmitAsmX64(['lea rax, [@glob]', Syms[symIdx].Offset]);
            end
            else if Syms[symIdx].Kind = skParam then
            begin
              EmitAsmX64(['mov rax, qword [rbp+%]', Syms[symIdx].Offset]);
            end
            else
            begin
              EmitAsmX64(['lea rax, [rbp+%]', Syms[symIdx].Offset]);
            end;
            EmitAsmX64([
              'mov rdi, rax',
              'pop rsi']);
            if IntToTypeKind(IRTk[valueNode]) = tyChar then
              IREmitStoreCharAsString(Syms[symIdx].TypeKind)  { rsi = char ordinal -> [len=1][char] }
            else if IntToTypeKind(IRTk[valueNode]) = tyAnsiString then
            begin
              { Managed source -> frozen inline dest (e.g. fx: string[N] := managedStr):
                rsi = handle (char pointer), length at [rsi-8]. Materialise into the
                inline [len][chars] buffer at rdi. nil handle -> empty string. }
              EmitAsmX64(['test rsi, rsi']);
              AsmScopeBegin;
              EmitAsmX64(['jz short empty']);
              EmitAsmX64(['mov rcx, [rsi-8]']); { = len }
              EmitClampRcxToStrCap(SymStrCap[symIdx]);          { truncate to string[N] capacity }
              EmitStoreRcxAsStrLen(Syms[symIdx].TypeKind);      { [rdi] := len, at the DEST's width }
              EmitAsmX64(['add rdi, %', FrozenStrPrefixSize(Syms[symIdx].TypeKind)]); { (dest chars) }
              EmitAsmX64(['rep movsb']);                           { rsi already at chars }
              EmitAsmX64(['jmp short done']);
              EmitAsmX64(['empty:']);         { empty: }
              EmitZeroStrLen(Syms[symIdx].TypeKind);            { [rdi] := 0, at the DEST's width }
              EmitAsmX64(['done:']);       { done: }
              AsmScopeEnd;
            end
            else
            begin
              { FROZEN -> FROZEN, and once tyShortString exists THE TWO SIDES CAN
                HAVE DIFFERENT PREFIX WIDTHS -- a copy becomes a CONVERSION.
                The source width comes from the value's kind (a string LITERAL
                stays tyString and keeps its 8-byte prefix permanently, so
                `s := 'hello'` into a shortstring is 8 -> 1 and is the common
                case, not an exotic one); the destination width from the
                symbol's. Reading with the wrong one gives a length in the
                billions; writing with the wrong one puts the chars at the
                wrong offset.

                THE SOURCE WIDTH IS NOT `IRTk[valueNode]`, WHICH IS WHAT THIS
                ARM READ UNTIL IT WAS MEASURED. The IR tags a frozen string's
                value node tyString GENERICALLY -- that is the whole reason
                IRFrozenKindOfAddr exists -- so the node's own kind answers 8
                for a shortstring source and the arm read 8 bytes of [len][chars]
                as a length. Measured 2026-09-02 under
                `-uPXX_MANAGED_STRING -dPXX_SHORTSTRING`: `b := s` for
                `b: string; s: string[10] = 'world'` printed length 255 (the
                huge length clamped to the dest cap) and 255 blanks.
                It read correctly in the WIDE->narrow direction only because
                tyString is also the fallback, i.e. the bug was invisible in
                exactly the direction the phase-2 test covered. }
              srcFrozenTk := IRFrozenKindOfAddr(valueNode);
              EmitLoadRcxStrLenFromRsi(srcFrozenTk);
              EmitClampRcxToStrCap(SymStrCap[symIdx]); { truncate to string[N] capacity }
              EmitStoreRcxAsStrLen(Syms[symIdx].TypeKind);
              EmitAsmX64(['add rsi, %', FrozenStrPrefixSize(srcFrozenTk)]);
              EmitAsmX64(['add rdi, %', FrozenStrPrefixSize(Syms[symIdx].TypeKind)]);
              EmitAsmX64(['rep movsb']);
            end;
          end;
        end
        else
        begin
          { -O3 W2: `x := x <op> y` with x register-resident does the ALU on the
            resident register itself, deleting the two reg-reg moves that
            bracket it -- and that bracket is the loop-carried recurrence when x
            is an accumulator. See W2InPlaceEligible in symtab.inc for why rax
            may be left dead here and why the frame slot stays authoritative. }
          if (OptLevel >= 3) and (not InLValueWrite) and W2InPlaceEligible(node) then
          begin
            EmitW2InPlace(node);
            Exit;
          end;
          { -O3: a store into a resident Double whose frame slot is dead
            (FloatResidentSlotIsDead) writes the resident register straight
            from the fused tree's xmm2, or from the source resident for a plain
            copy, instead of xmm2 -> rax -> xmm0 -> resident. rax still gets
            the value, as the general path leaves it. Same copy-chain finding as
            FloatResidentLeafXmm. }
          if (OptLevel >= 3) and (not InLValueWrite) and
             FloatResidentSlotIsDead(symIdx) and
             TypeIsFloat(IntToTypeKind(IRTk[IRB[node]])) and
             (FloatTreeFits(IRB[node]) or (FloatResidentLeafXmm(IRB[node]) <> 0)) then
          begin
            rx := FloatResidentXmmOf(symIdx);
            if FloatTreeFits(IRB[node]) then
            begin
              EmitFloatTree(IRB[node], 2);
              EmitAsmX64(['movaps %xmm, xmm2', rx]);          { resident := xmm2 }
              EmitAsmX64(['movq rax, xmm2']);
            end
            else
            begin
              sx := FloatResidentLeafXmm(IRB[node]);
              EmitAsmX64(['movaps %xmm, %xmm', rx, sx,      { resident := source }
                          'movq rax, %xmm', sx]);
            end;
            PoisonFloatResidentSlot(symIdx);
            Exit;
          end;
          IREmitNode(IRB[node]);
          { {$Q+}: integer arithmetic runs at 64-bit register width by design,
            so a Q-tagged binop's own flags check is exact and never fires for
            a sub-64-bit destination — the silent wrap happens HERE, when the
            64-bit value narrows into the slot. Range-check the value against
            the destination width before storing
            (bug-a-qplus-misses-32bit-overflow). }
          if (IRB[node] >= 0) and (IRKind[IRB[node]] = IR_BINOP) and
             (IRIVal[IRB[node]] = 1) and
             TypeIsOrdinal(Syms[symIdx].TypeKind) and
             (not Syms[symIdx].IsArray) and
             (TypeSlotSize(Syms[symIdx].TypeKind) < 8) then
            EmitOvfCheckNarrowX64(Syms[symIdx].TypeKind);
          { IR carries floats as double bits in rax; EmitStoreVar reads xmm0.
            A float-typed RHS is bit-copied (movq); an integer-typed RHS into a
            float slot is converted (cvtsi2sd) — `d := 1` / `d := n`. Branching on
            the VALUE node's type (not just the dest) keeps already-float RHS
            unchanged, avoiding the over-broad `+0.0` coercion that broke
            self-fixedpoint before. See feature-int-to-float-assign. }
          if TypeIsFloat(Syms[IRA[node]].TypeKind) then
          begin
            if TypeIsFloat(IntToTypeKind(IRTk[IRB[node]])) then
              begin EmitAsmX64(['movq xmm0, rax']); end
            else
              EmitCvtSi2SdOrU64(0, 0, IntToTypeKind(IRTk[IRB[node]])); { cvtsi2sd xmm0, rax (u64-aware) }
          end
          else if CProgramMode and TypeIsFloat(IntToTypeKind(IRTk[IRB[node]]))
                  and (IRKind[IRB[node]] <> IR_LEA) then
          begin
            { C double->int conversion: a float RHS into an integer slot truncates
              (cvttsd2si), not a bit-copy of the double bits. C-mode only.
              Exclude IR_LEA: an address node is sometimes tagged with its
              element type (e.g. tySingle for `float *`), but the value in rax is
              a POINTER, not double bits — truncating it corrupts the pointer
              (crashed sqlite3AtoF: `float`-elem LEA stored into a pointer var). }
            EmitAsmX64([
              'movq xmm0, rax',
              'cvttsd2si rax, xmm0']);
          end;
          if (RetStoreWatch >= 0) and (IRA[node] = RetStoreWatch) then
          begin
            RetStoreWatch := -1;
            RetStoreConstFits := ConstFitsSlotOf(IRB[node], IRA[node]) or
              { `return g(x);` of an external int call into an int Result:
                the value node IS the call and its cdqe is the last
                instruction, so rax is what the reload would give }
              ((IRKind[IRB[node]] = IR_CALL) and (X64CallCdqeEnd = CodeLen) and
               TypeSigned(Syms[IRA[node]].TypeKind) and (TypeSlotSize(Syms[IRA[node]].TypeKind) = 4));
            RetStoreStart := CodeLen;
            EmitStoreVar(IRA[node]);
            RetStoreEnd := CodeLen;
          end
          else
            EmitStoreVar(IRA[node]);
        end;
      end;

    IR_LEA:
      begin
        symIdx := IRA[node];
        if CWeakDataViaGot(symIdx) then
          EmitWeakDataGotAddr(symIdx)   { bug-c-weak-data-references-bind-locally-and-skip-the-got }
        else if Syms[symIdx].Kind = skGlobal then
        begin
          { Dynamic array slot holds a heap data pointer; load it (mov), not its
             address (lea), so indexing/Length operate on the heap block. A
             scalar AnsiString slot is likewise a heap pointer. But a *static*
             array of AnsiString is laid out inline: its symbol address is the
             array base, so it must use a plain lea (else branch). }
          if (Syms[symIdx].IsArray and (Syms[symIdx].ArrLen = -1)) or
             ((Syms[symIdx].TypeKind = tyAnsiString) and not Syms[symIdx].IsArray) then
          begin
            if InLValueWrite then
              begin EmitAsmX64(['lea rax, [@glob]', Syms[symIdx].Offset]); end
            else
              begin EmitAsmX64(['mov rax, [@glob]', Syms[symIdx].Offset]); end;
          end
          else
            begin EmitAsmX64(['lea rax, [@glob]', Syms[symIdx].Offset]); end;
        end
        else
        begin
          if (Syms[symIdx].IsArray and (Syms[symIdx].ArrLen = -1)) or
             ((Syms[symIdx].TypeKind = tyAnsiString) and not Syms[symIdx].IsArray) or
             ABIParamSlotHoldsValueAddr(symIdx) then
          begin
            if (Syms[symIdx].Kind = skParam) and Syms[symIdx].IsRef and
               Syms[symIdx].IsArray and (Syms[symIdx].ArrLen = -1) then
            begin
              { by-ref (var/out) named-dynamic-array param: the slot holds the
                ADDRESS of the caller's handle slot. Load it once → &caller_slot
                (what COW/SetLength want, a write); on a read deref once more to
                reach the data pointer (what Length/indexing want). }
              EmitAsmX64(['mov rax, [rbp+%]', Syms[symIdx].Offset]); { = &caller_slot }
              if not InLValueWrite then
                begin EmitAsmX64(['mov rax, [rax]']); end; { = data ptr }
            end
            { abi-divergence: NOT a re-derivation -- this whole block is
              already inside `if ... ABIParamSlotHoldsValueAddr(symIdx) then`.
              The oracle has answered "the slot holds an address"; these arms
              only refine HOW MANY dereferences follow, which is a question it
              does not model. Reviewed 2026-08-31,
              bug-a-the-abi-oracle-invariant-is-enforced-by-a-grep-that-cannot-fire. }
            else if InLValueWrite and (Syms[symIdx].Kind = skParam) and Syms[symIdx].IsRef and
               (Syms[symIdx].TypeKind = tyAnsiString) and not Syms[symIdx].IsArray then
              { by-ref (var/out) managed string write: the param slot holds the
                ADDRESS of the caller's handle slot; load it so AnsiStrUnique/COW
                operate on the caller's handle in place, not the local param copy.
                (The read path is unchanged — handled via EmitLoadVar elsewhere.) }
              begin EmitAsmX64(['mov rax, qword [rbp+%]', Syms[symIdx].Offset]); end
            else if InLValueWrite and
               (((Syms[symIdx].TypeKind = tyAnsiString) and not Syms[symIdx].IsArray) or
                (Syms[symIdx].IsArray and (Syms[symIdx].ArrLen = -1))) then
              { lea rax,[rbp+off]: address of a genuinely LOCAL slot (scalar
                AnsiString var, or a local dynamic array's handle slot -- both
                need their own address, not a dereference). Excluding IsArray
                from the TypeKind=tyAnsiString disjunct matters because an
                array symbol's TypeKind holds its ELEMENT type: without the
                guard, a var/out array-of-AnsiString PARAMETER (element type
                tyAnsiString, but IsArray -- its slot holds a FORWARDED
                pointer, not the data itself) wrongly matched here and got the
                address of its own local param slot instead of a dereference,
                silently discarding every write on return and reading/
                releasing whatever garbage the "old value" load found at that
                address (bug-var-array-of-ansistring-param-loses-writes).
                Mirrors the same not-IsArray guard already used two branches
                up (the scalar var/out AnsiString write path). }
              begin EmitAsmX64(['lea rax, [rbp+%]', Syms[symIdx].Offset]); end
            else
              begin EmitAsmX64(['mov rax, qword [rbp+%]', Syms[symIdx].Offset]); end;
          end
          else
          begin
            EmitAsmX64(['lea rax, [rbp+%]', Syms[symIdx].Offset]);
          end;
        end;
      end;

    IR_DYNDATA:
      begin
        { Load the data pointer stored in a dyn-array slot (always a load, never
          a lea — used as the base of nested-array indexing regardless of
          InLValueWrite). }
        symIdx := IRA[node];
        if Syms[symIdx].Kind = skGlobal then
          begin EmitAsmX64(['mov rax, [@glob]', Syms[symIdx].Offset]); end
        else
          begin EmitAsmX64(['mov rax, qword [rbp+%]', Syms[symIdx].Offset]); end;
      end;

    IR_ZERO_SYM:
      begin
        symIdx := IRA[node];
        if (Syms[symIdx].Kind = skLocal) and SymNeedsZeroing(symIdx, size) then
        begin
          if size = TARGET_PTR_SIZE then
          begin
            EmitAsmX64(['mov qword [rbp+%], 0', Syms[symIdx].Offset]);
          end
          else if (size <= 64) and ((size and 7) = 0) then
          begin
            { Whole words: plain stores, as EmitZeroFrameSlot does. }
            i := 0;
            while i < size do
            begin
              EmitAsmX64(['mov qword [rbp+%], 0', Syms[symIdx].Offset + i]); { mov qword [rbp+off+q], 0 }
              i := i + 8;
            end;
          end
          else if size > 0 then
          begin
            EmitAsmX64(['lea rdi, [rbp+%]', Syms[symIdx].Offset]);
            EmitAsmX64([
              'xor rax, rax',
              'mov rcx, %', size]);
            EmitAsmX64(['rep stosb']);
          end;
          { The zeroing wrote the frame slot directly — re-sync a resident
            register cache (loop-residency locals can hit this mid-body). }
          if ResidentRegOf(symIdx) <> 0 then
            RegcallRefreshResident(symIdx);
          if FloatResidentXmmOf(symIdx) <> 0 then
          begin
            EmitAsmX64(['movsd %xmm, [rbp+%]', FloatResidentXmmOf(symIdx), Syms[symIdx].Offset]);
          end;
        end;
      end;

    IR_DEFAULT_MEM:
      begin
        IREmitNode(IRA[node]);                  { rax = destination address }
        if (IRC[node] >= 0) and RecordHasManagedFields(IRC[node]) then
        begin
          EmitAsmX64(['push rax']); { preserve destination }
          EmitAcquireHeapLock;
          EmitAsmX64(['mov rbx, [rsp]']);
          EmitManagedRecordReleaseLocked(IRC[node]);
          EmitReleaseHeapLock;
          EmitAsmX64(['pop rdi']); { = destination }
        end
        else
          begin EmitAsmX64(['mov rdi, rax']); end;
        EmitAsmX64(['xor rax, rax']);
        EmitB($48); EmitB($B9); EmitI64(IRIVal[node]);   { movabs rcx, byte count }
        EmitAsmX64(['rep stosb']);
      end;

    IR_SLOTADDR:
      begin
        { Address of a variable's slot, unconditionally (plain lea). Unlike
          IR_LEA this never auto-loads a dyn-array/AnsiString handle, so it is a
          safe base for IR_DYNUNIQUE in both read and write mode. }
        symIdx := IRA[node];
        if Syms[symIdx].Kind = skGlobal then
          begin EmitAsmX64(['lea rax, [@glob]', Syms[symIdx].Offset]); end
        else
          begin EmitAsmX64(['lea rax, [rbp+%]', Syms[symIdx].Offset]); end;
      end;

    IR_DYNUNIQUE:
      begin
        { Load this level's array data pointer. IRA gives the address of the slot
          holding the handle, so the node is one deref, in read AND write mode
          alike. Recursion up the chain happens naturally: IRA is itself an
          IR_DYNUNIQUE / element address.

          The name is now historical. This node used to implement NESTED
          copy-on-write: on a write it cloned the level when shared and published
          the unique handle back into the slot, "so a write through one alias
          never mutates another at any depth". That invariant was the deliberate
          x86-64 design, and it is the opposite of FPC/Delphi, where a dynamic
          array is a REFERENCE type all the way down — `b := a; b[0][0] := 77`
          leaves `a[0][0] = 77`. decide-dynamic-array-value-vs-reference-semantics
          settled on matching FPC, so the clone is gone at every depth rather
          than made conditional
          (bug-a-x86-64-dynarray-assignment-copies-instead-of-aliasing).

          SetLength still detaches, matching FPC: it goes through IR_SETLEN_DYN,
          which always allocates a fresh block and never consulted the refcount.

          Left as a node rather than folded into its callers: it is emitted by
          four backends and carries element metadata other paths read, so
          deleting it would renumber IR ops for a cosmetic gain. }
        IREmitNode(IRA[node]);                  { rax = slot address }
        EmitAsmX64(['mov rax, [rax]']); { = data pointer }
      end;

    IR_INDEX:
      begin
        baseAddr := IRA[node];
        indexNode := IRB[node];
        lo := IRC[node];
        elemSize := Integer(IRIVal[node]);

        IREmitNode(baseAddr);

        { COW check for managed STRINGS only -- the rule itself lives in
          IRIndexNeedsStrCOW, which all seven backends ask. Dynamic arrays have
          NO copy-on-write here, deliberately: they follow FPC reference
          semantics, and their clone was deleted when that was decided
          (decide-dynamic-array-value-vs-reference-semantics, landed as
          bug-a-x86-64-dynarray-assignment-copies-instead-of-aliasing; see
          IR_DYNUNIQUE, whose name is historical). This comment used to say
          "strings and dynamic arrays" after the array arm was gone.
          bug-a-a-comment-claims-a-cow-check-for-dynamic-arrays-that-was-deleted }
        isAnsiStr := IRIndexNeedsStrCOW(baseAddr, elemSize);

        if isAnsiStr and InLValueWrite then
        begin
          IREmitCodeCall(AnsiStrUniqueAddr);
        end
        else if isAnsiStr and ((IRKind[baseAddr] = IR_FIELD) or (IRKind[baseAddr] = IR_INDEX)) then
        begin
          { IR_FIELD/IR_INDEX yields the address of the managed-string slot. Reads
            need the heap data pointer stored in that slot; writes above
            deliberately pass the slot address to AnsiStrUnique. }
          EmitAsmX64(['mov rax,[rax]']);
        end
        else if isAnsiStr and (IRKind[baseAddr] = IR_LEA) and
                (Syms[IRA[baseAddr]].Kind = skParam) and Syms[IRA[baseAddr]].IsRef then
        begin
          { by-ref managed string read: IR_LEA yields the forwarded slot address;
            deref to the handle so indexing uses the data pointer, not the slot.
            (Writes were handled above: AnsiStrUnique wants the slot address.) }
          EmitAsmX64(['mov rax,[rax]']);
        end;
        { Root dynamic array being written through: IR_LEA left the SLOT address
          in rax (its write branch above), so deref once to reach the heap data
          pointer that indexing needs.

          This used to call EmitDynArrayUnique, which did the same deref but
          CLONED the block first when the refcount was above one — copy-on-write.
          That made `b := a` a copy rather than an alias on x86-64 and ONLY on
          x86-64: this is the one call site in the tree, so i386 / arm32 /
          aarch64 / riscv32 all aliased like FPC while the flagship target did
          not. Writes through either name were invisible to the other, silently
          (bug-a-x86-64-dynarray-assignment-copies-instead-of-aliasing).

          Dynamic arrays are REFERENCE types in FPC/Delphi — `b := a` aliases and
          only `Copy` detaches — and that is the direction
          decide-dynamic-array-value-vs-reference-semantics settled on. So the
          clone is gone rather than made conditional; there is no shape in which
          an element write should detach.

          SetLength is unaffected and still detaches, which matches FPC too: it
          goes through IR_SETLEN_DYN, which always allocates a fresh block ("No
          COW") and never consulted the refcount. }
        if InLValueWrite and (IRKind[baseAddr] = IR_LEA) then
        begin
          symIdx := IRA[baseAddr];
          if (symIdx >= 0) and Syms[symIdx].IsArray and
             (Syms[symIdx].ArrLen = -1) then
            begin EmitAsmX64(['mov rax, [rax]']); end;
        end;

        { -O2 W1 (promoted from -O3 2026-07-11): a leaf index skips the push-base / eval-index / pop dance.
          Constant index folds the whole element offset into one `add rax,disp`
          (or nothing for element 0); a side-effect-free scalar sym loads
          straight into rcx and scales there, leaving the base in rax untouched.
          Semantics identical: the InLValueWrite reset around the index
          evaluation is irrelevant for a const/plain-load index. }
        if (OptLevel >= 2) and (IRKind[indexNode] = IR_CONST_INT) and (elemSize > 0) and
           ((IRIVal[indexNode] - lo) * elemSize >= -2147483648) and
           ((IRIVal[indexNode] - lo) * elemSize <= 2147483647) then
        begin
          if (IRIVal[indexNode] - lo) * elemSize <> 0 then
          begin
            EmitAsmX64(['add rax, %', Integer((IRIVal[indexNode] - lo) * elemSize)]);
          end;
        end
        else if (OptLevel >= 2) and LeafSymRcxLoadable(indexNode) then
        begin
          EmitLoadVarRcx(IRA[indexNode]);
          if lo <> 0 then
          begin
            EmitAsmX64(['sub rcx, %', lo]);
          end;
          { a 2/4/8-byte element: one `lea rax, [rax+rcx*S]` (4 bytes) where
            shl/imul + add took 7.
            feature-c-toybox-size-gap-literal-headers-call-realign-no-regalloc }
          if (elemSize = 2) or (elemSize = 4) or (elemSize = 8) then
          begin
            EmitB($48); EmitB($8D); EmitB($04);
            case elemSize of
              2: EmitB($48);    { SIB: scale 2, index rcx, base rax }
              4: EmitB($88);
            else EmitB($C8);
            end;
          end
          else
          begin
            if elemSize > 1 then
              EmitAsmX64(['imul rcx, rcx, %', elemSize]);
            EmitAsmX64(['add rax, rcx']);
          end;
        end
        else
        begin
        EmitAsmX64(['push rax']);

        savedLValueWrite := InLValueWrite;
        InLValueWrite := False;
        IREmitNode(indexNode); { rax = index }
        InLValueWrite := savedLValueWrite;
        if lo <> 0 then
        begin
          EmitAsmX64(['sub rax, %', lo]);
        end;

        if (elemSize = 2) or (elemSize = 4) or (elemSize = 8) then
        begin
          EmitAsmX64(['pop rcx']); { -- base address }
          EmitB($48); EmitB($8D); EmitB($04);   { lea rax, [rcx+rax*S] }
          case elemSize of
            2: EmitB($41);    { SIB: scale 2, index rax, base rcx }
            4: EmitB($81);
          else EmitB($C1);
          end;
        end
        else
        begin
          if elemSize > 1 then
          begin
            EmitAsmX64([
              'mov rcx, %', elemSize,
              'imul rax, rcx']);
          end;
          EmitAsmX64(['pop rcx']); { -- base address }
          EmitAsmX64(['add rax, rcx']);
        end;
        end;
      end;

    IR_FIELD:
      begin
        baseAddr := IRA[node];
        offset := Integer(IRIVal[node]);
        
        IREmitNode(baseAddr);
        { a field at offset 0 is its record's address: no `add rax, 0`
          (3058 of them in the Rainyday pc kernel, 4 bytes each).
          feature-c-toybox-size-gap-literal-headers-call-realign-no-regalloc }
        if offset <> 0 then
          EmitAsmX64(['add rax, %', offset]);
      end;

    IR_LOAD_MEM:
      begin
        addressNode := IRA[node];
        { An IR_FIELD address folds into the load's displacement: `mov rax,
          [rax+ofs]` instead of `add rax, ofs` then `mov rax, [rax]` -- one
          instruction, and one link fewer in the address's dependency chain.
          Every load below names [rax+foldDisp]; the assembler picks no, an
          8-bit or a 32-bit displacement. Not at -O0, whose bytes are the 1:1
          gate. }
        foldDisp := 0;
        if (OptLevel >= 1) and (IRKind[addressNode] = IR_FIELD) then
        begin
          foldDisp := Integer(IRIVal[addressNode]);
          addressNode := IRA[addressNode];
        end;
        tk := IntToTypeKind(IRTk[node]);
        size := TypeSlotSize(tk);
        isSigned := TypeSigned(tk);
        { a resident pointer is the base itself (X64ResidentAddrReg) }
        resBase := 0;
        if (OptLevel >= 2) and (tk <> tySingle) and (tk <> tyExtended) then
          resBase := X64ResidentAddrReg(addressNode);
        if resBase <> 0 then
        begin
          bs := X64RegName64(resBase);
          if size = 1 then
          begin
            if isSigned then EmitAsmX64(['movsx rax, byte [%r64+%]', resBase, foldDisp])
            else EmitAsmX64(['movzx rax, byte [%r64+%]', resBase, foldDisp]);
          end
          else if size = 2 then
          begin
            if isSigned then EmitAsmX64(['movsx rax, word [%r64+%]', resBase, foldDisp])
            else EmitAsmX64(['movzx rax, word [%r64+%]', resBase, foldDisp]);
          end
          else if size = 4 then
          begin
            if isSigned then EmitAsmX64(['movsxd rax, dword [%r64+%]', resBase, foldDisp])
            else EmitAsmX64(['mov eax, [%r64+%]', resBase, foldDisp]);
          end
          else
            EmitAsmX64(['mov rax, [%r64+%]', resBase, foldDisp]);
          if PxxDbgWants('a.resbase', '*') then WriteLn(StdErr, 'PXXDBG a.resbase load ', bs);
          Exit;
        end;
        IREmitNode(addressNode);

        { A Single field/element is a 4-byte float; the IR value model carries
          floats as DOUBLE bits, so load the 4-byte single and widen (cvtss2sd),
          mirroring the per-variable Single load. Without this the raw 4-byte load
          treats single bits as the low dword of a double = garbage
          (bug-single-field-element-in-aggregate). }
        if tk = tySingle then
        begin
          EmitAsmX64(['movd xmm0, [rax+%]', foldDisp]);
          EmitAsmX64([
            'cvtss2sd xmm0, xmm0',
            'movq rax, xmm0']);
          Exit;
        end;
        { a long double field/element/pointee: 80 bits in memory, double bits
          in the value (bug-c-long-double-is-8-bytes-in-pxx-and-16-in-gcc) }
        if tk = tyExtended then
        begin
          EmitX87LoadExtRaxDisp(foldDisp);
          Exit;
        end;

        if size = 1 then
        begin
          if isSigned then
          begin
            EmitAsmX64(['movsx rax, byte [rax+%]', foldDisp]);
          end
          else
          begin
            EmitAsmX64(['movzx rax, byte [rax+%]', foldDisp]);
          end;
        end
        else if size = 2 then
        begin
          if isSigned then
          begin
            EmitAsmX64(['movsx rax, word [rax+%]', foldDisp]);
          end
          else
          begin
            EmitAsmX64(['movzx rax, word [rax+%]', foldDisp]);
          end;
        end
        else if size = 4 then
        begin
          if isSigned then
          begin
            EmitAsmX64(['movsxd rax, dword [rax+%]', foldDisp]);
          end
          else
          begin
            EmitAsmX64(['mov eax, [rax+%]', foldDisp]);
          end;
        end
        else
        begin
          EmitAsmX64(['mov rax, [rax+%]', foldDisp]);
        end;
      end;

    IR_STORE_DYN:
      begin
        { ARC-correct whole dyn-array store into a slot ADDRESS (record/class
          field or nested sub-array). Mirrors the IR_STORE_SYM IDENT path: retain
          the new handle (unless it is a fresh function result already carrying
          +1), publish it into the slot, then element-aware release the old
          handle. The new handle is kept on the stack across the release call,
          which (like IR_STORE_SYM's release) leaves [rsp] intact. }
        valueNode := IRB[node];
        IREmitNode(valueNode);                       { rax = new data pointer }
        if not IRNodeOwnsFreshCallResult(valueNode) then
          EmitDynArrayRetain;
        EmitAsmX64(['push rax']); { push new }
        IREmitNode(IRA[node]);                       { rax = slot address }
        EmitAsmX64(['push rax']); { push slot; [rsp+8]=new }
        EmitAsmX64(['mov rax, [rax]']); { (old) }
        EmitAsmX64(['push rax']); { push old; [rsp+8]=slot,[rsp+16]=new }
        EmitAsmX64([
          'mov rax,[rsp+16]',                    { (new) }
          'mov rcx,[rsp+8]']);                   { (slot) }
        EmitAsmX64([
          'mov [rcx], rax',                      { (slot := new) }
          'pop rax']);                           { (old); [rsp]=slot,[rsp+8]=new }
        EmitDynArrayReleaseForNode(node);            { release old (preserves [rsp]) }
        EmitAsmX64([
          'pop rcx',                             { (discard slot) }
          'pop rax']);                           { (new = result) }
      end;
    IR_STORE_MEM:
      begin
        addressNode := IRA[node];
        valueNode := IRB[node];

        tk := IntToTypeKind(IRTk[node]);
        size := TypeSlotSize(tk);

        if TypeIsFrozenString(tk) then
        begin
          { TypeIsFrozenString, not `tk = tyString`, so a tyShortString
            destination cannot fall past this arm into the scalar store below.

            THE DESTINATION KIND COMES FROM THE ADDRESS NODE. It used to read
            `Syms[symIdx].TypeKind`, and symIdx is a STALE LOCAL left over from
            another arm — it has nothing to do with this store's destination.
            That was latent before a second width existed, because every frozen
            kind answered 8; with tyShortString it wrote the length at the
            narrow width and the character at the wide offset, so
            `p^ := c` for `p: ^string[10]` left [1,0,0,0,0,0,0] and printed a
            blank. Found by franks-ab on four backends at once; the cross ones
            were fixed by teaching IRFrozenKindOfAddr the pointer route, and
            x86-64 needed this as well because it never asked the walker. }
          memFrozenTk := IRFrozenKindOfAddr(addressNode);
          IREmitNode(valueNode); { rax = source string address (or char ordinal) }
          EmitAsmX64(['push rax']); { push source }

          savedLValueWrite := InLValueWrite;
          InLValueWrite := True;
          IREmitNode(addressNode); { rax = destination address }
          InLValueWrite := savedLValueWrite;

          EmitAsmX64([
            'mov rdi, rax',
            'pop rsi']);
          if IntToTypeKind(IRTk[valueNode]) = tyChar then
            IREmitStoreCharAsString(memFrozenTk)  { rsi = char ordinal -> [len=1][char] }
          else if IntToTypeKind(IRTk[valueNode]) = tyAnsiString then
          begin
            { Managed source -> frozen field/deref dest (r.s := managedStr):
              rsi = handle (char pointer), length at [rsi-8]. Mirrors the
              IR_STORE_SYM managed->frozen path. nil handle -> empty string. }
            EmitAsmX64(['test rsi, rsi']);
            AsmScopeBegin;
            EmitAsmX64(['jz short empty']);
            EmitAsmX64(['mov rcx, [rsi-8]']); { = len }
            EmitClampRcxToStrCap(Integer(IRIVal[node]));      { truncate to string[N] capacity }
            EmitStoreRcxAsStrLen(memFrozenTk);
            EmitB($48); EmitB($83); EmitB($C7);
            EmitB(FrozenStrPrefixSize(memFrozenTk));          { add rdi, dest prefix }
            EmitAsmX64(['rep movsb']);                           { rsi already at chars }
            EmitAsmX64(['jmp short done']);
            EmitAsmX64(['empty:']);         { empty: }
            EmitZeroStrLen(memFrozenTk);
            EmitAsmX64(['done:']);       { done: }
            AsmScopeEnd;
          end
          else
          begin
            { Frozen -> frozen through an address: a CONVERSION, since the two
              sides may differ in width. Same shape as the IR_STORE_SYM arm. }
            srcFrozenTk := IRFrozenKindOfAddr(valueNode);
            EmitLoadRcxStrLenFromRsi(srcFrozenTk);
            EmitClampRcxToStrCap(Integer(IRIVal[node])); { truncate to string[N] capacity }
            EmitStoreRcxAsStrLen(memFrozenTk);
            EmitB($48); EmitB($83); EmitB($C6);
            EmitB(FrozenStrPrefixSize(srcFrozenTk));   { add rsi, src prefix }
            EmitB($48); EmitB($83); EmitB($C7);
            EmitB(FrozenStrPrefixSize(memFrozenTk));   { add rdi, dst prefix }
            EmitAsmX64(['rep movsb']);
          end;
        end
        else if tk = tyAnsiString then
        begin
          if IRKind[valueNode] = IR_CONST_STR then
          begin
            if not EmitStaticLitHandle(valueNode) then
            begin
              sVal := GetTokenStrFromRaw(IRA[valueNode], IRB[valueNode]);
              si := InternStr(sVal);
              EmitAsmX64(['mov rsi, @data', Strs[si].Offset + 8]);
              EmitB($48); EmitB($BF); EmitI64(Strs[si].Len);
              IREmitCodeCall(AnsiStrFromLiteralAddr);
            end;
          end
          else
          begin
            IREmitNode(valueNode);
            if IntToTypeKind(IRTk[valueNode]) = tyChar then
            begin
              if not EmitStaticCharHandle(valueNode) then
              begin
                EmitAsmX64([
                  'push rax',                            { (char code) }
                  'mov rsi, rsp',
                  'mov rdi, 1']);
                IREmitCodeCall(AnsiStrFromLiteralAddr);
                EmitAsmX64(['pop rcx']); { (restore stack) }
              end;
            end
            else if TypeIsFrozenString(IntToTypeKind(IRTk[valueNode])) then
            begin
              { Any frozen inline string source (tyString, or a tyFixedString
                reached e.g. through a pointer deref `p^` that escapes the
                StrValTk value-kind normalisation) materialises into a managed
                handle. Without this a tyFixedString source fell through to the
                bogus retain path and stored an empty/garbage handle. }
              EmitAnsiStrFromInlineStringTk(IRFrozenKindOfAddr(valueNode));
            end
            else if not IRNodeOwnsManagedStr(valueNode) then
            begin
              { A concat result (BINOP) or a fresh user-function result (IR_CALL,
                IRA >= 0) is already refcount 1 for this owner — move it instead
                of retaining, otherwise the handle leaks one reference. }
              IREmitCodeCall(AnsiStrRetainAddr);
            end;
          end;
          EmitAsmX64(['push rax']); { (new string) }
          
          savedLValueWrite := InLValueWrite;
          InLValueWrite := True;
          IREmitNode(addressNode); { rax = destination address }
          InLValueWrite := savedLValueWrite;
          
          EmitAsmX64([
            'mov rdi, rax',
            'mov rsi, [rdi]',
            'mov rax, [rsp]',
            'mov [rdi], rax']);
          
          EmitAsmX64(['mov rax, rsi']);
          IREmitCodeCall(AnsiStrReleaseAddr);
          EmitAsmX64(['pop rax']); { (new string) }
        end
        else
        begin
          { VALUE FIRST, destination address second. MUST MOVE TOGETHER WITH
            IRStmtFirstEvaluated's IR_STORE_MEM arm, which marks a reload in
            this value expression redundant precisely because nothing is
            emitted before it. }
          IREmitNode(valueNode);
          { an __int128 into a float slot converts now, while rdx:rax hold it
            (feature-c-int128-other-targets-float-and-narrow-modes) }
          if TypeIsFloat(IntToTypeKind(IRTk[node])) and TypeIsInt128(IntToTypeKind(IRTk[valueNode])) then
          begin
            I128ToDouble(0, IntToTypeKind(IRTk[valueNode]) = tyInt128);
            EmitAsmX64(['movq rax, xmm0']);
          end;
          { An IR_FIELD destination folds into the store's displacement, as in
            IR_LOAD_MEM: `mov [rax+ofs], rcx`, no `add rax, ofs`. }
          foldDisp := 0;
          if (OptLevel >= 1) and (IRKind[addressNode] = IR_FIELD) then
          begin
            foldDisp := Integer(IRIVal[addressNode]);
            addressNode := IRA[addressNode];
          end;
          { a resident pointer base and an integer value that needs no
            conversion: store rax straight through the register, no push/pop
            and no address in rax (X64ResidentAddrReg) }
          resBase := 0;
          if (OptLevel >= 2) and (not TypeIsFloat(tk)) and
             (not TypeIsFloat(IntToTypeKind(IRTk[valueNode]))) and
             (not TypeIsInt128(IntToTypeKind(IRTk[valueNode]))) and
             (not TypeIsInt128(tk)) and (size in [1, 2, 4, 8]) then
            resBase := X64ResidentAddrReg(addressNode);
          if resBase <> 0 then
          begin
            bs := X64RegName64(resBase);
            if size = 1 then EmitAsmX64(['mov [%r64+%], al', resBase, foldDisp])
            else if size = 2 then EmitAsmX64(['mov [%r64+%], ax', resBase, foldDisp])
            else if size = 4 then EmitAsmX64(['mov [%r64+%], eax', resBase, foldDisp])
            else EmitAsmX64(['mov [%r64+%], rax', resBase, foldDisp]);
            if PxxDbgWants('a.resbase', '*') then WriteLn(StdErr, 'PXXDBG a.resbase store ', bs);
            Exit;
          end;
          { `p->f = v;` with p a plain C pointer local or by-value parameter:
            load p into rcx and store rax through it, not `push rax; mov rax,
            p; pop rcx; mov [rax+f], rcx`. Same order (value, then the one load
            of p), so a value that changes p reads as before.
            feature-c-toybox-size-gap-literal-headers-call-realign-no-regalloc }
          if (OptLevel >= 1) and CBodyCompiling and (IRKind[addressNode] = IR_LOAD_SYM) and
             (not TypeIsFloat(tk)) and (not TypeIsFloat(IntToTypeKind(IRTk[valueNode]))) and
             (not TypeIsInt128(IntToTypeKind(IRTk[valueNode]))) and
             (not TypeIsInt128(tk)) and (size in [1, 2, 4, 8]) and
             X64PlainPtrSym(IRA[addressNode]) then
          begin
            CArgRegDirectLoad(addressNode, 1);
            if size = 1 then EmitAsmX64(['mov [rcx+%], al', foldDisp])
            else if size = 2 then EmitAsmX64(['mov [rcx+%], ax', foldDisp])
            else if size = 4 then EmitAsmX64(['mov [rcx+%], eax', foldDisp])
            else EmitAsmX64(['mov [rcx+%], rax', foldDisp]);
            Exit;
          end;
          EmitAsmX64(['push rax']); { -- value }
          savedLValueWrite := InLValueWrite;
          InLValueWrite := True;
          IREmitNode(addressNode); { rax = address }
          InLValueWrite := savedLValueWrite;

          EmitAsmX64(['pop rcx']); { -- value }

          { Integer value stored into a float field/element: convert (cvtsi2sd)
            rather than bit-copy. A float-typed value is already double-bits and
            falls through unchanged. Mirrors the IR_STORE_SYM path. See
            feature-int-to-float-assign. }
          if TypeIsFloat(tk) and not TypeIsFloat(IntToTypeKind(IRTk[valueNode])) and
             not TypeIsInt128(IntToTypeKind(IRTk[valueNode])) then
          begin
            EmitCvtSi2SdOrU64(1, 1, IntToTypeKind(IRTk[valueNode])); { cvtsi2sd xmm1, rcx (u64-aware) }
            EmitAsmX64(['movq rcx, xmm1']);
          end;

          { C double->int conversion: a float value stored into an integer
            field/element must TRUNCATE (cvttsd2si), not bit-copy the double bits.
            C-mode only (Pascal rejects implicit float->int at parse). }
          if CProgramMode and (not TypeIsFloat(tk)) and
             TypeIsFloat(IntToTypeKind(IRTk[valueNode])) and
             (IRKind[valueNode] <> IR_LEA) then
          begin
            EmitAsmX64([
              'movq xmm1, rcx',
              'cvttsd2si rcx, xmm1']);
          end;

          { A Single field/element is a 4-byte float slot; the value in rcx is
            DOUBLE bits, so narrow to single (cvtsd2ss) before the 4-byte store —
            else the low dword of the double is stored = garbage. Mirrors the
            per-variable Single store (bug-single-field-element-in-aggregate). }
          if tk = tySingle then
          begin
            EmitAsmX64([
              'movq xmm1, rcx',
              'cvtsd2ss xmm1, xmm1']);
            EmitAsmX64(['movd ecx, xmm1']);
          end;

          if tk = tyExtended then
            EmitX87StoreExtRaxDispFromRcx(foldDisp)
          else if size = 1 then
        begin
          EmitAsmX64(['mov [rax+%], cl', foldDisp]);
        end
        else if size = 2 then
        begin
          EmitAsmX64(['mov [rax+%], cx', foldDisp]);
        end
        else if size = 4 then
        begin
          EmitAsmX64(['mov [rax+%], ecx', foldDisp]);
        end
        else
        begin
          EmitAsmX64(['mov [rax+%], rcx', foldDisp]);
        end;
        end;
      end;
      
    IR_BINOP:
      begin
        left := IRA[node];
        right := IRB[node];
        op := IntToTokenKind(IRC[node]);
        { W1 slice 4 state, per BINOP and per recursion level (IREmitNode is
          recursive, so a local cannot leak into a nested binop). 0 = the right
          operand is in rcx, which is every path but the one below. }
        w1RightReg := 0;
        shiftImmCnt := -1;
        w1LeftReg := 0;
        w1WidenLeftReg := 0;
        w1CmpRightKind := W1CMP_NONE; w1CmpRightReg := 0; w1CmpRightOff := 0;

        { PXXDBG=a.w1left -- REPORT ONLY, prices the LEFT half of the operand
          funnel. W1 slice 4 killed `mov rcx, rN` on the RIGHT; the left still
          funnels through rax (`mov rax, rN` before every use) because the ALU
          forms write their result to rax, so a resident left operand cannot
          simply stay put. The exception is an op with NO destination -- a
          compare -- which can read the home register directly. Classify the
          population by op before writing any arm, because "the funnel is 1.21%"
          does not say which arms could actually drop the move.

          Buckets are what is ACTIONABLE, not what is syntactic:
            CMP     -- no destination, so the home register can be read in
                       place: `cmp rN, rcx`. The move is deletable outright.
            MULIMM  -- `imul rax, rN, imm` is a three-operand form, so this one
                       is deletable too, by encoding rather than by omission.
            ALU     -- add/sub/and/or/xor write rax, so a resident left CANNOT
                       stay put; `lea` could serve the commutative subset but
                       does not set flags. Counted to price that separately.
            SHIFT   -- the count is the moving part, already done in slice 1. }
        if PxxDbgEnabled('a.w1left') and (IRKind[left] = IR_LOAD_SYM) and
           (ResidentRegOf(IRA[left]) <> 0) then
        begin
          if (op = tkEq) or (op = tkNeq) or (op = tkLt) or
             (op = tkLe) or (op = tkGt) or (op = tkGe) then
            WriteLn('PXXDBG a.w1left CMP')
          else if (op = tkStar) and (IRKind[right] = IR_CONST_INT) then
            WriteLn('PXXDBG a.w1left MULIMM')
          else if (op = tkPlus) or (op = tkMinus) or (op = tkAnd) or
                  (op = tkOr) or (op = tkXor) then
            WriteLn('PXXDBG a.w1left ALU')
          else if (op = tkShrLogical) or (op = tkShr) or (op = tkShl) then
            WriteLn('PXXDBG a.w1left SHIFT')
          else
            WriteLn('PXXDBG a.w1left OTHER');
        end;

        { -O3 in-tree XMM fusion: a call-free float arithmetic tree evaluates
          straight into xmm2..xmm6 and bridges to the rax value model once. }
        if (OptLevel >= 3) and (not InLValueWrite) and FloatTreeFits(node) then
        begin
          EmitFloatTree(node, 2);
          EmitAsmX64(['movq rax, xmm2']);
          Exit;
        end;

        { -O2 cmp-immediate, value-producing form. The branch form is folded in
          IREmitMachineCode's IR_JUMP_IF_FALSE arm; this is the same fold for a
          comparison whose result is a VALUE — which is where a short-circuit
          `and`/`or` puts every operand, so `if (c >= 'A') and (c <= 'Z')` paid
          `mov rcx, imm32` twice per character with the branch fold alone.
          CmpFusible is the shared predicate: it is exactly the set that lowers
          to a bare `cmp` + setcc. }
        if (OptLevel >= 2) and (IRKind[right] = IR_CONST_INT) and
           (IRIVal[right] >= -2147483648) and (IRIVal[right] <= 2147483647) and
           CmpFusible(node) then
        begin
          { -O3 W1 slice 5: a RESIDENT left operand needs no `mov rax, rN` here
            either. CmpFusible has already excluded float/string/variant and the
            right is a constant, so this arm lowers to a bare cmp + setcc with
            NO alternative path below it -- which is why the eligibility test is
            just "left is a resident leaf sym" and needs no type whitelist of
            its own, unlike the register form further down. }
          if (OptLevel >= 3) and (IRKind[left] = IR_LOAD_SYM) then
            w1LeftReg := ResidentRegOf(IRA[left]);
          if w1LeftReg = 0 then IREmitNode(left);
          EmitCmpLeftImm32(w1LeftReg, Integer(IRIVal[right]));       { cmp rax|rN, imm32 }
          if TypeCompareUnsigned(IntToTypeKind(IRTk[left]), IntToTypeKind(IRTk[right])) then
            case op of
              tkEq:  begin EmitAsmX64(['sete al']); end;
              tkNeq: begin EmitAsmX64(['setne al']); end;
              tkLt:  begin EmitAsmX64(['setb al']); end;
              tkLe:  begin EmitAsmX64(['setbe al']); end;
              tkGt:  begin EmitAsmX64(['seta al']); end;
              tkGe:  begin EmitAsmX64(['setae al']); end;
            end
          else
            case op of
              tkEq:  begin EmitAsmX64(['sete al']); end;
              tkNeq: begin EmitAsmX64(['setne al']); end;
              tkLt:  begin EmitAsmX64(['setl al']); end;
              tkLe:  begin EmitAsmX64(['setle al']); end;
              tkGt:  begin EmitAsmX64(['setg al']); end;
              tkGe:  begin EmitAsmX64(['setge al']); end;
            end;
          EmitAsmX64(['movzx rax, al']);
          Exit;
        end;

        { -O2 narrowing-cast fold: the three-binop, three-constant shape a
          narrowing ordinal cast lowers to collapses to one movsx/movzx.
          See NarrowCastFold for the shapes and why they are value-identical. }
        if (OptLevel >= 2) and
           (not TypeIsFloat(IntToTypeKind(IRTk[node]))) and
           NarrowCastFold(node, ncSrc, ncBytes, ncSigned) then
        begin
          IREmitNode(ncSrc);
          if ncSigned and (ncBytes = 4) and (IRKind[ncSrc] = IR_CALL) and
             (X64CallCdqeEnd = CodeLen) then
            { `(int)` of an external int call: the call just sign-extended
              eax (its cdqe is the last instruction), so a second movsxd is
              3 bytes for nothing (`return g(x);` in every int function).
              feature-c-toybox-size-gap-literal-headers-call-realign-no-regalloc }
          else if ncSigned then
            case ncBytes of
              1: begin EmitAsmX64(['movsx rax, al']); end
            else
              if ncBytes = 2 then
                begin EmitAsmX64(['movsx rax, ax']); end
              else
                begin EmitAsmX64(['movsxd rax, eax']); end;
            end
          else
            case ncBytes of
              1: begin EmitAsmX64(['movzx rax, al']); end
            else
              if ncBytes = 2 then
                begin EmitAsmX64(['movzx rax, ax']); end
              else
                begin EmitAsmX64(['mov eax, eax']); end; { (zero-extends) }
            end;
          Exit;
        end;

        { -O2 constant-divisor strength reduction: `x div 2^k` / `x mod 2^k`
          become shifts and masks instead of a ~25-40 cycle idiv preceded by a
          zero-check on a constant that is provably non-zero.

          Why this is the first thing measured here: a sampling profile of the
          compiler compiling a one-line NilPy file put 8.7% of the WHOLE run on
          the two instructions following the two idivs in the heap allocator's
          `((size + 7) div 8) * 8` and `Integer(size div 8) - 1`, and a third
          idiv in PXXFree took another 3.5%. The divisor is the literal 8 at
          every one of those sites.

          Semantics are Pascal's, i.e. C99's: `div` truncates toward zero and
          `mod` takes the sign of the DIVIDEND. A bare `sar` floors, which is
          wrong for a negative dividend, so the signed form biases first:
          add (2^k - 1) when the value is negative, which `sar 63; shr 64-k`
          produces branchlessly, then shift. Signed mod subtracts the truncated
          quotient scaled back up -- `t and -(2^k)` clears the low k bits, which
          is (t sar k) shl k. Unsigned needs neither: `shr` and `and` are exact.

          Operands arrive sign/zero-extended to the full 64-bit register (the
          same contract the idiv path relies on), so 64-bit shifts are correct
          for every narrower type and the store narrows the result as before. }
        if (OptLevel >= 2) and (IRKind[right] = IR_CONST_INT) and
           ((op = tkDiv) or (op = tkMod)) and
           (not TypeIsFloat(IntToTypeKind(IRTk[node]))) and
           (IntToTypeKind(IRTk[node]) <> tyAnsiString) and
           ConstPow2Shift(IRIVal[right], pow2k) then
        begin
          IREmitNode(left);                              { rax = dividend }
          cmpUnsigned := TypeDivideUnsigned(IntToTypeKind(IRTk[left]),
                                            IntToTypeKind(IRTk[right]));
          if op = tkDiv then
          begin
            if pow2k > 0 then
            begin
              if cmpUnsigned then
                begin EmitAsmX64(['shr rax, %', pow2k]); end
              else
              begin
                EmitAsmX64([
                  'mov rcx, rax',
                  'sar rcx, 63']);
                EmitAsmX64(['shr rcx, %', 64 - pow2k]); { shr rcx, 64-k }
                EmitAsmX64([
                  'add rax, rcx',
                  'sar rax, %', pow2k]);
              end;
            end;
            { k = 0 is `div 1`: the dividend IS the quotient, emit nothing. }
          end
          else
          begin
            if pow2k = 0 then
              begin EmitAsmX64(['xor rax, rax']); end { (x mod 1) }
            else if cmpUnsigned then
              begin EmitB($48); EmitB($25); EmitI32(Integer((Int64(1) shl pow2k) - 1)); end  { and rax, 2^k-1 }
            else
            begin
              EmitAsmX64([
                'mov rcx, rax',
                'sar rcx, 63']);
              EmitAsmX64(['shr rcx, %', 64 - pow2k]); { shr rcx, 64-k }
              EmitAsmX64(['add rcx, rax']);
              EmitB($48); EmitB($81); EmitB($E1); EmitI32(Integer(-(Int64(1) shl pow2k))); { and rcx, -(2^k) }
              EmitAsmX64(['sub rax, rcx']);
            end;
          end;
          Exit;
        end;

        { -O2: any other constant divisor is a multiplication by its rounded
          reciprocal: `div` of 64 bits takes 26 to 90 cycles, `mul` three. The
          operands and the answer are the 64-bit ones of the idiv path.
          perf-x86-64-constant-division-is-a-div-instruction }
        if (OptLevel >= 2) and (IRKind[right] = IR_CONST_INT) and
           ((op = tkDiv) or (op = tkMod)) and
           (not TypeIsFloat(IntToTypeKind(IRTk[node]))) and
           (IntToTypeKind(IRTk[node]) <> tyAnsiString) and
           (IRIVal[right] <> 0) and (IRIVal[right] <> 1) and (IRIVal[right] <> -1) and
           (IRIVal[right] <> Low(Int64)) then
        begin
          IREmitNode(left);                              { rax = dividend }
          EmitDivByConstX64(IRIVal[right],
            TypeDivideUnsigned(IntToTypeKind(IRTk[left]), IntToTypeKind(IRTk[right])), op = tkMod);
          Exit;
        end;

        { -O1 imm-fold: a constant right operand of an arith/logic op whose value
          fits imm32 folds straight into the instruction's immediate, dropping
          pass 1's separate `mov rcx, imm` — `mov rcx,k; add rax,rcx` becomes
          `add rax, k`. All these forms sign-extend imm32 to 64 bits, identical
          to the mov+op they replace, so no width fixup is needed. Excludes
          float / EVERY STRING result (concat + ucomisd paths), comparisons
          (cmp/fusion path), div/mod (no imm form) and shifts (width fixup).

          tyAnsiString WAS THE ONLY STRING KIND EXCLUDED, and there are two:
          a concat also results in a FROZEN tyString, which is what
          `-uPXX_MANAGED_STRING` makes `s + 'q'` produce. A one-character
          literal lowers to IR_CONST_INT, so this arm claimed it and emitted
          `lea rax,[s]; add rax,$71` -- the string's address plus Ord('q') --
          then Exited past the concat arms entirely. `u := s + 'q'` printed an
          empty string at -O1 and above and was CORRECT at -O0, which is the
          tell that says optimiser rather than codegen. A Char VARIABLE was
          always fine (not IR_CONST_INT) and so was a two-character literal
          (not an ordinal at all), so only the one-char literal spelling was
          wrong. The exclusion follows the CONCEPT -- a string-typed result is
          never integer arithmetic -- rather than naming one of its kinds.
          bug-a-a-one-char-string-literal-in-a-frozen-concat-folds-to-integer-addition }
        if (OptLevel >= 1) and (IRKind[right] = IR_CONST_INT) and
           (IRIVal[right] >= -2147483648) and (IRIVal[right] <= 2147483647) and
           not TypeIsFloat(IntToTypeKind(IRTk[node])) and
           (IntToTypeKind(IRTk[node]) <> tyAnsiString) and
           not TypeIsFrozenString(IntToTypeKind(IRTk[node])) and
           (IRIVal[node] = 0) and  { {$Q+}-checked ops take the general path below }
           ((op = tkPlus) or (op = tkMinus) or (op = tkStar) or
            (op = tkAnd) or (op = tkOr) or (op = tkXor)) then
        begin
          { -O3 W1 slice 6: `imul` is the ONE form here with a three-operand
            encoding, so a resident left operand can be its source while rax
            stays its destination and the `mov rax, rN` goes away. The other
            five arms are short accumulator encodings that read and write rax,
            so a resident left has to be moved and this does not help them.
            Census (PXXDBG=a.w1left): MULIMM is 422 sites in compiler.pas, the
            second deletable bucket after CMP. }
          if (OptLevel >= 3) and (op = tkStar) and (IRKind[left] = IR_LOAD_SYM) then
            w1LeftReg := ResidentRegOf(IRA[left]);
          if w1LeftReg = 0 then IREmitNode(left);   { rax = left }
          { `x + 0` (a no-op decay, an index 0), `x - 0`, `x | 0`, `x ^ 0`:
            the value is x, so no instruction. Nothing reads the flags of
            these: a branch tests its own compare. }
          case op of
            tkPlus:  begin if IRIVal[right] <> 0 then EmitAsmX64(['add rax, %', IRIVal[right]]); end;
            tkMinus: begin if IRIVal[right] <> 0 then EmitAsmX64(['sub rax, %', IRIVal[right]]); end;
            tkAnd:   begin EmitAsmX64(['and rax, %', IRIVal[right]]); end;
            tkOr:    begin if IRIVal[right] <> 0 then EmitAsmX64(['or rax, %', IRIVal[right]]); end;
            tkXor:   begin if IRIVal[right] <> 0 then EmitAsmX64(['xor rax, %', IRIVal[right]]); end;
            tkStar:  EmitImulRaxLeftImm32(w1LeftReg, IRIVal[right]);                       { imul rax, rax|rN, imm32 }
          end;
          Exit;
        end;

        { An __int128 meeting a float: each side becomes double bits here
          (I128OperandAsDouble), and the float arm below takes an __int128
          side as already converted. The leaf shortcuts would load one half.
          feature-c-int128-other-targets-float-and-narrow-modes }
        if I128MixedFloat(node) then
        begin
          I128OperandAsDouble(left);
          EmitAsmX64(['push rax']);
          I128OperandAsDouble(right);
          EmitAsmX64(['mov rcx, rax', 'pop rax']);
        end
        else
        if (OptLevel >= 1) and (IRKind[right] = IR_CONST_INT) then
        begin
          { -O1 leaf-operand direct load: a constant right operand goes
            straight into rcx — the push/eval/mov/pop dance (2 stack ops + a
            reg shuffle per constant operand) collapses to one mov. Register
            contract downstream is IDENTICAL: rax = left value, rcx = right
            value; the constant's evaluation has no side effects. }
          { -O3 W1 slice 5: a RESIDENT left operand feeding a COMPARE does not
            need `mov rax, rN` at all -- cmp has no destination, so the op arm
            can read the home register in place. Skipping the load here is what
            deletes the move; W1CmpLeftEligible is a WHITELIST of operand types,
            so a compare that could reach one of the string/char arms below (all
            of which expect rax loaded) is never eligible. The right operand in
            both of these arms is a constant or a plain load, so nothing between
            here and the cmp can mutate the left symbol out from under us. }
          if (OptLevel >= 3) and W1CmpLeftEligible(node, left, right) then
            w1LeftReg := ResidentRegOf(IRA[left])
          else
          begin
            { -O3 W1 slice 10: a 4-byte resident left feeding a shift's LEADING
              cdqe needs no load of its own -- `movsxd rax, rNd` at the widen
              site IS the read and the widen, one instruction instead of two.
              Safe to defer across the right operand's setup: in both of these
              arms the right is a constant (no code, or `mov rcx, imm`) or a
              leaf sym (EmitLoadVarRcx, which writes rcx and nothing else), so
              nothing between here and the widen touches rax, and nothing can
              mutate the symbol out from under the deferred read. }
            w1WidenLeftReg := W1WidenLeftEligible(node, left, op);
            if w1WidenLeftReg = 0 then IREmitNode(left);
          end;
          { A SHIFT by a constant count does not want the count in rcx at all —
            x86 has an immediate form. The imm-fold arm above deliberately
            excludes shifts because they carry width fixups it does not
            reproduce, so this does not fold the whole op: it drops ONLY the
            `mov rcx, k`, leaves every width fixup exactly where it is, and the
            arms below emit `shr rax, k` instead of `shr rax, cl`.

            Measured before writing: `acc := acc + j - (i shr 1)` at -O3 emitted
            `mov rcx,1 / cdqe / shr rax,cl` in a 22-instruction loop body — the
            cdqe is real (native-width promotion), the mov is not.
            feature-opt-o3-register-pressure W1.
            Gated to -O3 even though the arm around it is -O1, per the campaign
            rule: new work lands at -O3 and is promoted to -O2 per pass after
            the full gate. That also buys the cleanest possible verification —
            -O0/-O1/-O2 must come out BYTE-IDENTICAL and only -O3 may differ. }
          if (OptLevel >= 3) and
             ((op = tkShrLogical) or (op = tkShr) or (op = tkShl)) and
             (IRIVal[right] >= 0) and (IRIVal[right] <= 63) then
            shiftImmCnt := Integer(IRIVal[right])
          else if (IRIVal[right] >= -2147483648) and (IRIVal[right] <= 2147483647) then
          begin
            EmitAsmX64(['mov rcx, %', Integer(IRIVal[right])]); { (sign-extended) }
          end
          else
          begin
            EmitB($48); EmitB($B9); EmitI64(IRIVal[right]);                      { movabs rcx, imm64 }
          end;
        end
        else if (OptLevel >= 1) and LeafSymRcxLoadable(right) then
        begin
          { -O1 pass 2 leaf-sym operand direct load: a side-effect-free scalar
            local/param/global right operand loads straight into rcx after the
            left value is in rax — the push/eval/mov/pop dance collapses to one
            load. Register contract downstream is IDENTICAL: rax = left, rcx =
            right. A plain load has no side effects, so evaluating it after the
            left is order-safe; loading directly into rcx (not rax then mov)
            avoids clobbering the left value in rax. }
          { -O3 W1 slice 5: a RESIDENT left operand feeding a COMPARE does not
            need `mov rax, rN` at all -- cmp has no destination, so the op arm
            can read the home register in place. Skipping the load here is what
            deletes the move; W1CmpLeftEligible is a WHITELIST of operand types,
            so a compare that could reach one of the string/char arms below (all
            of which expect rax loaded) is never eligible. The right operand in
            both of these arms is a constant or a plain load, so nothing between
            here and the cmp can mutate the left symbol out from under us. }
          if (OptLevel >= 3) and W1CmpLeftEligible(node, left, right) then
            w1LeftReg := ResidentRegOf(IRA[left])
          else
          begin
            { -O3 W1 slice 10: a 4-byte resident left feeding a shift's LEADING
              cdqe needs no load of its own -- `movsxd rax, rNd` at the widen
              site IS the read and the widen, one instruction instead of two.
              Safe to defer across the right operand's setup: in both of these
              arms the right is a constant (no code, or `mov rcx, imm`) or a
              leaf sym (EmitLoadVarRcx, which writes rcx and nothing else), so
              nothing between here and the widen touches rax, and nothing can
              mutate the symbol out from under the deferred read. }
            w1WidenLeftReg := W1WidenLeftEligible(node, left, op);
            if w1WidenLeftReg = 0 then IREmitNode(left);
          end;
          { -O3 W1 slice 4: if that right operand is REGISTER-RESIDENT, the load
            EmitLoadVarRcx would emit is `mov rcx, r12..r15` — a move whose only
            purpose is to satisfy the rcx contract. The ALU can read r12..r15
            directly, so skip the move and tell the op arm which register to
            encode. This is the move DELETED, not a value recomputed: the
            resident register and the frame slot hold the same value by the
            residency contract, which is the same fact EmitLoadVarRcx's own
            resident arm relies on.
            Gated to the plain integer ops that read rcx as `<op> rax, rcx` and
            nothing else — the string/set/float arms below run their own
            multi-register sequences and keep the normal contract. }
          if (OptLevel >= 3) and W1AluRightEligible(node, left, right) then
            w1RightReg := ResidentRegOf(IRA[right])
          else
          begin
            { -O3 W1 slice 7, the value-producing twin of the branch fold. Same
              opportunity, same predicate: a compare can address its right
              operand in place. Wired here as well because fixing one arm of a
              double case and leaving the sibling is how the sibling stays
              broken -- normalise-dont-special-case. CmpFusible is required
              because only that set reaches the bare `cmp` below; everything
              else keeps the rcx contract. }
            w1CmpRightKind := W1CmpRightInPlace(right, left, w1CmpRightReg, w1CmpRightOff);
            if (w1CmpRightKind = W1CMP_NONE) or not CmpFusible(node) then
            begin
              w1CmpRightKind := W1CMP_NONE;
              EmitLoadVarRcx(IRA[right]);
            end;
          end;
        end
        else if (OptLevel >= 2) and (not InLValueWrite) and
                ((IRKind[left] = IR_CONST_INT) or
                 (LeafSymRcxLoadable(left) and ScratchSafeSubtree(right))) then
        begin
          { -O2 W1 mirror (promoted from -O3 2026-07-11): a LEAF left operand is loaded AFTER the complex right
            evaluates, killing the push/eval/mov/pop dance from the other side
            (2 stack ops + a shuffle collapse to one load). Register contract
            downstream is IDENTICAL: rax = left, rcx = right. Reorder legality:
            a constant left cannot observe anything, so the right may even
            contain calls; a leaf-sym left could be MUTATED by right side
            effects (g - f(x) where f writes g), so the sym form additionally
            requires a proven side-effect-free right (ScratchSafeSubtree). }
          IREmitNode(right);
          EmitAsmX64(['mov rcx, rax']);
          if IRKind[left] = IR_CONST_INT then
            MovRaxImm(IRIVal[left])
          else
            EmitLoadVar(IRA[left]);
        end
        else if (OptLevel >= 3) and (not InLValueWrite) and
                (ScratchDepth < 2) and
                ScratchSafeSubtree(right) and ScratchSafeSubtree(left) then
        begin
          { -O3 W1 slice 9: BOTH subtrees proven pure -> park the RIGHT value in
            the scratch register instead of the left, and the restore move
            disappears. The scratch arm below parks left, evaluates right, then
            needs THREE moves (park, rcx, restore); parking right needs TWO
            (park, then rcx straight from the scratch reg) because the left
            value is produced last and is already in rax where it belongs.

            Reorder legality: both subtrees are ScratchSafeSubtree, so neither
            has an observable effect and neither can read what the other writes
            -- evaluation order is unobservable. The arm below cannot do this
            with only `ScratchSafeSubtree(right)`, because a left with side
            effects must not be moved after a right that could read them.

            WHY NOT the obvious version -- right into rcx, then left into rax,
            for one move instead of two. Because ScratchSafeSubtree does NOT
            promise rcx is untouched: its whitelist explicitly admits emissions
            that use rax/rcx/rdx (a nested BINOP loads its own right operand
            into rcx). Emitting left after setting rcx would clobber it. That
            version is only safe for a LEAF left -- which is exactly the case
            the -O2 mirror above already takes. So this arm is the both-complex
            remainder, and it is worth one instruction, not two. }
          IREmitNode(right);
          if ScratchDepth = 0 then
            begin EmitAsmX64(['mov r8, rax']); end
          else
            begin EmitAsmX64(['mov r9, rax']); end;
          Inc(ScratchDepth);
          IREmitNode(left);
          Dec(ScratchDepth);
          if ScratchDepth = 0 then
            begin EmitAsmX64(['mov rcx, r8']); end
          else
            begin EmitAsmX64(['mov rcx, r9']); end;
        end
        else if (OptLevel >= 3) and (not InLValueWrite) and
                (ScratchDepth < 2) and ScratchSafeSubtree(right) then
        begin
          { -O3 W1 scratch: both operands complex, but the right subtree is
            proven not to touch r8/r9 (and call-free) — park the left value in
            a scratch register across the right's evaluation instead of the
            stack. Same instruction count as push/pop, but reg-reg movs are
            rename-eliminated while push/pop are real memory ops. Depth-nested
            binops use r9, then fall back to push/pop (ScratchDepth guard). }
          IREmitNode(left);
          if ScratchDepth = 0 then
            begin EmitAsmX64(['mov r8, rax']); end
          else
            begin EmitAsmX64(['mov r9, rax']); end;
          Inc(ScratchDepth);
          IREmitNode(right);
          Dec(ScratchDepth);
          EmitAsmX64(['mov rcx, rax']);
          if ScratchDepth = 0 then
            begin EmitAsmX64(['mov rax, r8']); end
          else
            begin EmitAsmX64(['mov rax, r9']); end;
        end
        else if (OptLevel >= 3) and (not InLValueWrite) and
                CsScratchOn and (CsDepth < 2) then
        begin
          { -O3 W1 callee-saved scratch: the right subtree contains calls (or
            other r8-r11 hazards), but r12/r13 survive any call — the body
            saved the caller's values at entry (CalleeScratchAssign) and the
            epilogue restores them on every return, so within a statement they
            are free scratch. Value subtrees cannot contain IR_ASM (asm is a
            statement), and every runtime path (pxx bodies, helper blobs,
            CoSwitch, the setjmp buf) preserves r12/r13. }
          IREmitNode(left);
          if CsDepth = 0 then
            begin EmitAsmX64(['mov r12, rax']); end
          else
            begin EmitAsmX64(['mov r13, rax']); end;
          Inc(CsDepth);
          IREmitNode(right);
          Dec(CsDepth);
          EmitAsmX64(['mov rcx, rax']);
          if CsDepth = 0 then
            begin EmitAsmX64(['mov rax, r12']); end
          else
            begin EmitAsmX64(['mov rax, r13']); end;
        end
        else
        begin
          IREmitNode(left);
          EmitAsmX64(['push rax']);

          IREmitNode(right);
          EmitAsmX64([
            'mov rcx, rax',
            'pop rax']);
        end;
        
        if (IntToTypeKind(IRTk[node]) = tyAnsiString) and (op = tkPlus) then
        begin
          { IRStrTkOf, not IntToTypeKind: the IR tags every frozen string
            tyString generically, so a tyShortString operand answered neither
            `= tyAnsiString` nor `= tyString` below and fell into the bare CHAR
            arm -- a whole string concatenated as one character, with rdx
            pointing at a stack slot instead of at string data. That is the
            SIGSEGV in
            bug-a-string-concat-segfaults-on-x86-64-under-the-byte-prefix-mode
            (rdx = $626102 at the fault: the length byte 2 followed by 'ab',
            i.e. a byte-prefixed string read as a wide word). x86-64 only,
            because it is the only backend that prepares the operands inline;
            the others hand PXXStrConcat lengths their own helpers computed. }
          lhsTk := IRStrTkOf(left);
          rhsTk := IRStrTkOf(right);
          EmitAsmX64(['push rax']); { push lhs value }
          EmitAsmX64(['push rcx']); { push rhs value }

          if rhsTk = tyAnsiString then
          begin
            EmitAsmX64([
              'mov rdx, [rsp]',
              'xor ecx, ecx',
              'test rdx, rdx',
              'jz short .nil',
              'mov rcx, [rdx-8]',
            '.nil:']);
          end
          else if TypeIsFrozenString(rhsTk) then
          begin
            EmitAsmX64(['mov rdx, [rsp]']);
            if FrozenStrPrefixSize(rhsTk) = 1 then
            begin
              EmitAsmX64(['movzx rcx, byte [rdx]']);
            end
            else
            begin
              EmitAsmX64(['mov rcx, [rdx]']);
            end;
            EmitAsmX64(['add rdx, %', FrozenStrPrefixSize(rhsTk)]);
          end
          else
          begin
            EmitAsmX64([
              'lea rdx, [rsp]',
              'mov ecx, 1']);
          end;

          if lhsTk = tyAnsiString then
          begin
            EmitAsmX64(['mov rsi, [rsp+8]']);
            EmitAsmX64([
              'xor edi, edi',
              'test rsi, rsi',
              'jz short .nil',
              'mov rdi, [rsi-8]',
            '.nil:']);
          end
          else if TypeIsFrozenString(lhsTk) then
          begin
            EmitAsmX64(['mov rsi, [rsp+8]']);
            if FrozenStrPrefixSize(lhsTk) = 1 then
            begin
              EmitAsmX64(['movzx rdi, byte [rsi]']);
            end
            else
            begin
              EmitAsmX64(['mov rdi, [rsi]']);
            end;
            EmitAsmX64(['add rsi, %', FrozenStrPrefixSize(lhsTk)]);
          end
          else
          begin
            EmitAsmX64(['lea rsi, [rsp+8]']);
            EmitAsmX64(['mov edi, 1']);
          end;

          IREmitCodeCall(AnsiStrConcatAddr);
          EmitAsmX64(['push rax']); { preserve concat result while releasing owned children }
          { An OWNED operand dies with the concat: a nested concat's temp — and
            equally a CALL result, which arrives at rc=1 by the function-result
            convention. Without the call arm every `"x" + f()` leaked f's
            result once per evaluation (uforth's wrapper build, ~3 strings per
            PYTHON-word exec). Lvalues are borrows and stay.

            Asked through IRNodeOwnsManagedStr rather than spelled out here: this
            was the FIFTH hand-written copy of that predicate, and the four in
            the cross backends listed IR_BINOP only — so the exact leak this
            comment describes was still live on i386, arm32, aarch64 and
            riscv32, at ~320 bytes per evaluation
            (bug-a-a-string-function-result-in-a-concat-leaks-on-every-cross-target). }
          if (IntToTypeKind(IRTk[left]) = tyAnsiString) and IRNodeOwnsManagedStr(left) then
          begin
            EmitAsmX64(['mov rax, [rsp+16]']);
            IREmitCodeCall(AnsiStrReleaseAddr);
          end;
          if (IntToTypeKind(IRTk[right]) = tyAnsiString) and IRNodeOwnsManagedStr(right) then
          begin
            EmitAsmX64(['mov rax, [rsp+8]']);
            IREmitCodeCall(AnsiStrReleaseAddr);
          end;
          EmitAsmX64(['pop rax']); { pop concat result }
          EmitAsmX64(['add rsp, 16']);
        end
        else if (IntToTypeKind(IRTk[node]) = tyString) and (op = tkPlus) then
        begin
          { IRStrTkOf for the OPERANDS, and the literal 8s below split into
            operand-side (the kind's prefix) and temp-side (always 8).

            REACHABLE, and it segfaults: `-uPXX_MANAGED_STRING
            -dPXX_SHORTSTRING` makes bare `string` frozen AND `string[N]`
            byte-prefixed, and `u := s + t` over three `string[10]`s then
            lands here rather than on the managed arm above. Read a 1-byte
            prefix as an 8-byte word and the copy length is in the billions.
            The corner is exactly the one test_shortstring_mixed_widths
            already documents as "the corner no default build visits".

            The TEMP keeps its 8-byte prefix deliberately: the result is an
            IR_BINOP node tagged tyString, IRFrozenKindOfAddr answers tyString
            for it, and every downstream reader therefore expects 8. Only the
            operand reads follow the operand's own width. }
          lhsTk := IRStrTkOf(left);
          rhsTk := IRStrTkOf(right);

          AsmScopeBegin;
          EmitAsmX64(['mov r10, rcx']);
          EmitAsmX64(['sub rsp, 272']);
          EmitAsmX64(['mov r11, rsp']);

          if TypeIsFrozenString(lhsTk) then
          begin
            if FrozenStrPrefixSize(lhsTk) = 1 then
            begin
              EmitAsmX64(['movzx r8, byte [rax]']);
            end
            else
            begin
              EmitAsmX64(['mov r8, [rax]']);
            end;
            EmitAsmX64(['lea rsi, [rax+%]', FrozenStrPrefixSize(lhsTk)]);
            EmitAsmX64(['lea rdi, [r11+8]']);
            EmitAsmX64([
              'mov rcx, r8',
              'lcopy:',
              'test rcx, rcx',
              'jz short ldone',
              'mov dl, byte [rsi]',
              'mov byte [rdi], dl',
              'inc rsi',
              'inc rdi',
              'dec rcx',
              'jmp short lcopy',
              'ldone:']);
          end
          else
          begin
            EmitAsmX64(['mov r8, 1']);
            EmitAsmX64(['mov byte [r11+8], al']);
          end;

          if TypeIsFrozenString(rhsTk) then
          begin
            if FrozenStrPrefixSize(rhsTk) = 1 then
            begin
              EmitAsmX64(['movzx r9, byte [r10]']);
            end
            else
            begin
              EmitAsmX64(['mov r9, [r10]']);
            end;
            EmitAsmX64(['lea rsi, [r10+%]', FrozenStrPrefixSize(rhsTk)]);
            EmitAsmX64(['lea rdi, [r11+8]']);
            EmitAsmX64(['add rdi, r8']);
            EmitAsmX64([
              'mov rdx, r9',
              'rcopy:',
              'test rdx, rdx',
              'jz short rdone',
              'mov al, byte [rsi]',
              'mov byte [rdi], al',
              'inc rsi',
              'inc rdi',
              'dec rdx',
              'jmp short rcopy',
              'rdone:']);
          end
          else
          begin
            EmitAsmX64(['mov r9, 1']);
            EmitAsmX64(['lea rdi, [r11+8]']);
            EmitAsmX64(['add rdi, r8']);
            EmitAsmX64(['mov byte [rdi], r10b']);
          end;

          EmitAsmX64([
            'lea rax, [r8+r9*1]',
            'cmp rax, 256',
            'jle short lenok',
            'mov rax, 256',          { cap at the 256 bytes the frame buffer holds }
            'lenok:',
            'mov qword [r11], rax',
            'mov rax, r11']);
          AsmScopeEnd;
        end
        else
        begin
          { IRValueKind, not IRTk: an IR_LEA/IR_FIELD/IR_INDEX operand is an
            ADDRESS whose IRTk names the type AT it, so `@V[0]` over an array of
            Double reported tyDouble and sent an address computation into the
            float path. See IRValueKind in ir.inc for the measurement. }
          lhsTk := IRValueKind(left);
          rhsTk := IRValueKind(right);
          if (lhsTk = tySingle) or (lhsTk = tyDouble) or (lhsTk = tyExtended) or
             (rhsTk = tySingle) or (rhsTk = tyDouble) or (rhsTk = tyExtended) or
             (op = tkSlash) then
          begin
            if not TypeIsFloat(lhsTk) and not TypeIsInt128(lhsTk) then
              EmitCvtSi2SdOrU64(1, 0, lhsTk)  { cvtsi2sd xmm1, rax (u64-aware) }
            else
              begin EmitAsmX64(['movq xmm1, rax']); end;

            if not TypeIsFloat(rhsTk) and not TypeIsInt128(rhsTk) then
              EmitCvtSi2SdOrU64(0, 1, rhsTk)  { cvtsi2sd xmm0, rcx (u64-aware) }
            else
              begin EmitAsmX64(['movq xmm0, rcx']); end;

            case op of
              tkPlus:  begin EmitAsmX64(['addsd xmm0, xmm1']); end;
              tkMinus:
                begin
                  EmitAsmX64([
                    'subsd xmm1, xmm0',
                    'movsd xmm0, xmm1']);
                end;
              tkStar:  begin EmitAsmX64(['mulsd xmm0, xmm1']); end;
              tkSlash:
                begin
                  EmitAsmX64([
                    'divsd xmm1, xmm0',
                    'movsd xmm0, xmm1']);
                end;
              tkEq, tkNeq, tkLt, tkLe, tkGt, tkGe:
                if node = FloatCmpFlagsNode then
                begin
                  { compare-into-branch: IR_JUMP_IF_FALSE emits the jcc on these
                    flags. < and <= compare right against left so the branch
                    reads CF/ZF alone (ja/jae are false on unordered, as IEEE
                    wants), the same reason seta/setae need no PF below. }
                  if (op = tkLt) or (op = tkLe) then
                    EmitAsmX64(['ucomisd xmm0, xmm1'])
                  else
                    EmitAsmX64(['ucomisd xmm1, xmm0']);
                  FloatCmpFlagsSwapped := (op = tkLt) or (op = tkLe);
                  FloatCmpFlagsDone := True;
                  FloatCmpFlagsNode := -1;
                end
                else
                begin
                  EmitAsmX64(['ucomisd xmm1, xmm0']);
                  { ucomisd sets ZF=PF=CF=1 when either operand is NaN (unordered).
                    IEEE requires every ordered comparison FALSE for NaN (and != TRUE).
                    Plain setcc reads only ZF/CF and would misreport NaN: sete/setb/
                    setbe -> 1, setne -> 0. Fold in PF (parity = unordered) for
                    ==,!=,<,<=. seta/setae (Gt/Ge, CF=0 based) are already 0 on
                    unordered, so they need no PF guard. cl is a free scratch here. }
                  case op of
                    tkEq:                                                { al <- ZF & !PF }
                      begin
                        EmitAsmX64([
                          'sete al',
                          'setnp cl',
                          'and al, cl']);
                      end;
                    tkNeq:                                               { al <- !ZF | PF }
                      begin
                        EmitAsmX64([
                          'setne al',
                          'setp cl',
                          'or al, cl']);
                      end;
                    tkLt:                                                { al <- CF & !PF }
                      begin
                        EmitAsmX64([
                          'setb al',
                          'setnp cl',
                          'and al, cl']);
                      end;
                    tkLe:                                                { al <- (CF|ZF) & !PF }
                      begin
                        EmitAsmX64([
                          'setbe al',
                          'setnp cl',
                          'and al, cl']);
                      end;
                    tkGt:  begin EmitAsmX64(['seta al']); end;
                    tkGe:  begin EmitAsmX64(['setae al']); end;
                  end;
                  EmitAsmX64(['movzx rax, al']);
                end;
            end;

            if not ((op = tkEq) or (op = tkNeq) or (op = tkLt) or (op = tkLe) or (op = tkGt) or (op = tkGe)) then
            begin
              EmitAsmX64(['movq rax, xmm0']);
            end;
          end
          else
          begin
            cmpUnsigned := TypeCompareUnsigned(IntToTypeKind(IRTk[left]), IntToTypeKind(IRTk[right]));

          case op of
          tkPlus:
            begin
              EmitAluRaxRight($01, w1RightReg);                      { add rax, rcx|r12..r15 }
              if IRIVal[node] = 1 then                               { {$Q+}: trap a wrapped result }
              begin
                { sub-64-bit result: the 64-bit flags never fire for a narrow
                  wrap — range-test the exact 64-bit result instead. }
                if TypeSlotSize(IntToTypeKind(IRTk[node])) < 8 then
                  EmitOvfCheckNarrowX64(IntToTypeKind(IRTk[node]))
                else
                  EmitOvfCheckX64(not TypeSigned(IntToTypeKind(IRTk[node])));
              end;
            end;
          tkMinus:
            begin
              EmitAluRaxRight($29, w1RightReg);                      { sub rax, rcx|r12..r15 }
              if IRIVal[node] = 1 then
              begin
                if TypeSlotSize(IntToTypeKind(IRTk[node])) < 8 then
                  EmitOvfCheckNarrowX64(IntToTypeKind(IRTk[node]))
                else
                  EmitOvfCheckX64(not TypeSigned(IntToTypeKind(IRTk[node])));
              end;
            end;
          tkStar:
            begin
              if IRIVal[node] = 1 then
              begin
                if TypeSlotSize(IntToTypeKind(IRTk[node])) < 8 then
                begin
                  { narrow checked mul: both operands are <= 32-bit extended,
                    so imul's low-64 result is bit-exact for the range test
                    (a wrap past 2^63 still leaves the same low-64 bits mul
                    would produce). }
                  EmitAsmX64(['imul rax, rcx']);
                  EmitOvfCheckNarrowX64(IntToTypeKind(IRTk[node]));
                end
                else if TypeSigned(IntToTypeKind(IRTk[node])) then
                begin
                  EmitAsmX64(['imul rax, rcx']);
                  EmitOvfCheckX64(False);                            { OF = signed overflow }
                end
                else
                begin
                  { unsigned checked mul: `mul rcx` sets CF/OF when the
                    128-bit product's high half is non-zero. Clobbers rdx. }
                  EmitAsmX64(['mul rcx']);
                  EmitOvfCheckX64(True);
                end;
              end
              else
              begin
                EmitAsmX64(['imul rax, rcx']);
              end;
            end;
          
          { -O2: a divisor that is a non-zero CONSTANT cannot be zero, so the
            two-instruction pre-divide guard is dead code at every such site
            (`div 10` in every number formatter, `div 3`, ...). The power-of-two
            case never reaches here — it was strength-reduced above. }
          tkDiv:
            begin
              if not ((OptLevel >= 2) and (IRKind[right] = IR_CONST_INT) and
                      (IRIVal[right] <> 0)) then
                EmitDivZeroCheckX64;
              if TypeDivideUnsigned(IntToTypeKind(IRTk[left]), IntToTypeKind(IRTk[right])) then
                begin EmitB($48); EmitB($31); EmitB($D2); EmitB($48); EmitB($F7); EmitB($F1); end
              else
                begin EmitB($48); EmitB($99); EmitB($48); EmitB($F7); EmitB($F9); end;
            end;
          tkMod:
            begin
              if not ((OptLevel >= 2) and (IRKind[right] = IR_CONST_INT) and
                      (IRIVal[right] <> 0)) then
                EmitDivZeroCheckX64;
              if TypeDivideUnsigned(IntToTypeKind(IRTk[left]), IntToTypeKind(IRTk[right])) then
                begin EmitB($48); EmitB($31); EmitB($D2); EmitB($48); EmitB($F7); EmitB($F1); end
              else
                begin EmitB($48); EmitB($99); EmitB($48); EmitB($F7); EmitB($F9); end;
              EmitAsmX64(['mov rax, rdx']);
            end;
          tkAnd:   EmitAluRaxRight($21, w1RightReg);   { and rax, rcx|r12..r15 }
          tkOr:    EmitAluRaxRight($09, w1RightReg);   { or  rax, rcx|r12..r15 }
          tkXor:   EmitAluRaxRight($31, w1RightReg);   { xor rax, rcx|r12..r15 }
          { Logical `shr` on a <=32-bit operand: the value is sign-extended in rax,
            so a 64-bit shr leaks the sign bits down (bug-shr-signed-integer-width:
            Integer(-8) shr 1 gave a 64-bit result). Zero-extend the operand to 32
            bits first (`mov eax, eax` clears the upper half of rax) so the logical
            shift brings in zeros; genuine 64-bit operands shift as-is. `shl` has
            the analogous 32-bit-wrap gap (Integer(1) shl 31 should be
            -2147483648) but can't be fixed by an operand-width check until the
            Int64/UInt64 typecast propagates an 8-byte IRTk — otherwise
            `UInt64(1) shl 40` (IRTk understated to 32-bit) would wrongly truncate
            to 0. See bug-shl-signed-integer-width. }
          tkShrLogical:
            begin
              if TypeSlotSize(IntToTypeKind(IRTk[left])) < 8 then
              begin
                { A Pascal shift runs at NATIVE width, so a narrow SIGNED
                  operand is sign-extended first and the logical shift then sees
                  the real 64-bit two's complement — `-a shr 1` (a: Integer) is
                  9223372036854775804, not the 32-bit pattern's 2147483644. The
                  frontend says so by tagging the RESULT 8 bytes; a narrow
                  result (C, and any dialect that keeps the operand's width)
                  still zero-extends, which is this emitter's original job.
                  bug-a-shr-on-a-32-bit-operand-does-not-promote-like-fpc }
                if W1LeadingCdqe(node, left, op) then
                begin
                  { -O3 W1 slice 10: when the left load was skipped above, the
                    read and the widen collapse into one movsxd. }
                  if w1WidenLeftReg <> 0 then
                    EmitMovsxdRaxReg(w1WidenLeftReg)          { movsxd rax, rNd }
                  else
                    begin EmitAsmX64(['cdqe']); end { (sign-extend) }
                end
                else if w1WidenLeftReg <> 0 then
                  EmitMovEaxRegD(w1WidenLeftReg)              { mov eax, rNd — read AND zero-extend }
                else
                  begin EmitAsmX64(['mov eax, eax']); end; { (zero-extend) }
              end;
              EmitShiftRax($E8, True, shiftImmCnt);          { shr rax, cl|imm }
              { A NARROW result of a SIGNED operand keeps the operand's type, so
                the 32-bit answer must be read back as signed — that is what FPC
                does (`LongInt shr n` is a LongInt). Only a count of ZERO can
                show it: any count >= 1 clears bit 31, so the sign-extend is a
                no-op there. `Integer(-16) shr 0` under --strict-fpc answered
                4294967280 instead of -16 for exactly that reason.
                bug-a-strict-fpc-shr-by-zero-drops-the-sign }
              if (TypeSlotSize(IntToTypeKind(IRTk[left])) < 8) and
                 (TypeSlotSize(IntToTypeKind(IRTk[node])) < 8) and
                 TypeSigned(IntToTypeKind(IRTk[left])) then
                begin EmitAsmX64(['cdqe']); end;
            end;
          { C signed `>>` (bug-c-signed-arith-shift-right): arithmetic shift,
            sign-extending. Mirrors the logical `shr` case above but with a
            sign-extend (`cdqe`) instead of a zero-extend for a <8-byte
            operand, and `sar` instead of `shr` (ModRM /7 vs /5). }
          tkShr:
            begin
              if W1LeadingCdqe(node, left, op) then
              begin
                if w1WidenLeftReg <> 0 then                   { -O3 W1 slice 10 }
                  EmitMovsxdRaxReg(w1WidenLeftReg)            { movsxd rax, rNd }
                else
                  begin EmitAsmX64(['cdqe']); end; { (sign-extend) }
              end;
              EmitShiftRax($F8, True, shiftImmCnt);          { sar rax, cl|imm }
            end;
          { `shl` in a 64-bit register on a <8-byte operand leaves a value shifted
            into bit 31 looking positive (1 shl 31 read 2147483648, not
            -2147483648). Re-derive the narrow result from the low 32 bits: cdqe
            sign-extends for a signed operand, `mov eax,eax` zero-extends for an
            unsigned one. 64-bit operands (incl. UInt64(...) casts, now tagged
            8-byte by ir.inc) shift as-is. See bug-shl-signed-integer-width. }
          tkShl:
            begin
              { --strict-fpc on a NARROW operand: FPC masks the shift count to 5
                bits (its `8 shl 40` is 2048, not 0 and not 2^43), which is
                exactly what the 32-bit shift does in hardware — so drop REX.W
                rather than emit an explicit mask. The narrowing below then
                applies as usual.
                bug-a-strict-fpc-does-not-reproduce-fpc-shift-widths }
              if StrictShiftWidth and (TypeSlotSize(IntToTypeKind(IRTk[left])) < 8) and
                 (TypeSlotSize(IntToTypeKind(IRTk[node])) < 8) then
                EmitShiftRax($E0, False, shiftImmCnt)          { shl eax, cl|imm }
              else
                EmitShiftRax($E0, True, shiftImmCnt);          { shl rax, cl|imm }
              { ...unless the frontend asked for a NATIVE-width result, in which
                case there is nothing to wrap back to: `1 shl 40` is 2^40 and
                `1 shl 31` is 2147483648. Pascal-only — C's `<<` keeps its
                declared-width wrap, and says so by tagging the result narrow.
                bug-a-shr-on-a-32-bit-operand-does-not-promote-like-fpc }
              if (TypeSlotSize(IntToTypeKind(IRTk[left])) < 8) and
                 (TypeSlotSize(IntToTypeKind(IRTk[node])) < 8) then
              begin
                if ShlWrapsSigned(IntToTypeKind(IRTk[left]), IntToTypeKind(IRTk[node])) then
                  begin EmitAsmX64(['cdqe']); end
                else
                  begin EmitAsmX64(['mov eax, eax']); end;
              end;
            end;

          tkIn:
            begin
              { rax = element value (LHS), rcx = set address (RHS) }
              EmitAsmX64(['cmp rax, 255']);
              AsmScopeBegin;
              EmitAsmX64(['ja out_of_range']);
              
              EmitAsmX64([
                'mov rdx, rax',
                'shr rdx, 3',
                'mov r8, rax',
                'and r8, 7']);
              
              EmitAsmX64(['movzx rdx, byte [rcx+rdx]']);
              
              MovRaxImm(1);
              EmitAsmX64([
                'mov rcx, r8',
                'shl rax, cl',
                'test rax, rdx',
                'setnz al',
                'movzx rax, al']);
              EmitAsmX64(['jmp exit']);
              
              EmitAsmX64(['out_of_range:']);
              MovRaxImm(0);
              EmitAsmX64(['exit:']);
              AsmScopeEnd;
            end;
          
          tkEq, tkNeq, tkLt, tkLe, tkGt, tkGe:
            begin
              if ((op = tkEq) or (op = tkNeq)) and
                 ((IntToTypeKind(IRTk[left]) = tyAnsiString) or
                  (IntToTypeKind(IRTk[right]) = tyAnsiString)) then
              begin
                { IRStrTkOf, matching the ORDERING branch below and the
                  frozen-only branch after it. This block asked IRTk, and a
                  frozen operand is tagged tyString generically -- so
                  EmitAnsiStrCmpReg was told 8 for a string[N] whose prefix is
                  ONE byte and read the length byte plus seven characters as a
                  length. `frozenVar = ansiVar` was FALSE for equal contents
                  under -dPXX_SHORTSTRING, on x86-64, since the layout landed.
                  The Char arms below are unaffected: IRStrTkOf returns tyChar
                  for a Char node and tyAnsiString for a managed one, resolving
                  only the frozen kinds this block was getting wrong.
                  bug-a-a-frozen-string-compared-to-an-ansistring-is-false-under-the-flag-on-x86-64 }
                lhsTk := IRStrTkOf(left);
                rhsTk := IRStrTkOf(right);
                { Saved around the WHOLE block, not around the emitter call:
                  the two char arms below compare inline and never reach
                  EmitAnsiStrCmpReg, so `F(x) = 'c'` leaks through exactly the
                  same hole if only the else-arm is covered. }
                strCmpRel := IRStrCmpNeedsRelease(left, right);
                if strCmpRel then IREmitStrCmpSaveOperands;
                if (lhsTk = tyAnsiString) and (rhsTk = tyChar) then
                begin
                  EmitAsmX64(['push rcx']);
                  EmitAsmX64(['test rax, rax']);
                  AsmScopeBegin;
                  EmitAsmX64(['jz not_equal']);
                  EmitAsmX64(['mov rcx, [rax-8]']);
                  EmitAsmX64(['cmp rcx, 1']);
                  EmitAsmX64(['jnz not_equal']);
                  EmitAsmX64([
                    'movzx rcx, byte [rax]',
                    'pop rax',
                    'cmp rcx, rax']);
                  if op = tkEq then begin EmitAsmX64(['sete al']); end
                  else begin EmitAsmX64(['setne al']); end;
                  EmitAsmX64(['movzx rax, al']);
                  EmitAsmX64(['jmp end']);
                  
                  EmitAsmX64(['not_equal:']);
                  EmitAsmX64(['pop rcx']);
                  if op = tkNeq then MovRaxImm(1) else MovRaxImm(0);
                  EmitAsmX64(['end:']);
                  AsmScopeEnd;
                end
                else if (lhsTk = tyChar) and (rhsTk = tyAnsiString) then
                begin
                  EmitAsmX64(['push rax']);
                  EmitAsmX64(['test rcx, rcx']);
                  AsmScopeBegin;
                  EmitAsmX64(['jz not_equal']);
                  EmitAsmX64(['mov rax, [rcx-8]']);
                  EmitAsmX64(['cmp rax, 1']);
                  EmitAsmX64(['jnz not_equal']);
                  EmitAsmX64([
                    'movzx rax, byte [rcx]',
                    'pop rdx',
                    'cmp rax, rdx']);
                  if op = tkEq then begin EmitAsmX64(['sete al']); end
                  else begin EmitAsmX64(['setne al']); end;
                  EmitAsmX64(['movzx rax, al']);
                  EmitAsmX64(['jmp end']);
                  
                  EmitAsmX64(['not_equal:']);
                  EmitAsmX64(['pop rdx']);
                  if op = tkNeq then MovRaxImm(1) else MovRaxImm(0);
                  EmitAsmX64(['end:']);
                  AsmScopeEnd;
                end
                else
                  EmitAnsiStrCmpReg(op = tkEq, lhsTk, rhsTk);
                if strCmpRel then IREmitStrCmpReleaseOperands(left, right);
              end
              else if ((op = tkEq) or (op = tkNeq)) and
                  (TypeIsFrozenString(IntToTypeKind(IRTk[left])) or
                   TypeIsFrozenString(IntToTypeKind(IRTk[right]))) then
              begin
                { No release pair here, and it is a proof rather than an
                  oversight: this is the ELSE-IF after the tyAnsiString block,
                  so neither side can be tyAnsiString, and a tyString is a
                  frozen buffer that owns nothing. IRStrCmpNeedsRelease would
                  be constantly False. If that guard above ever widens, this
                  block needs the save/release pair the other two have. }
                { IRStrTkOf, NOT IntToTypeKind, and the two Char arms below
                  test TypeIsFrozenString rather than `= tyString`. `= tyString`
                  is a test for the GENERIC tag, not for membership: a variable's
                  IR_LEA carries the legacy tyString, but an ARRAY ELEMENT and a
                  RECORD FIELD are tagged with their real frozen kind, so both
                  arms missed them and the comparison fell through to
                  EmitStrCmpReg -- which takes the Char's ORDINAL as a string
                  ADDRESS and dereferences it. SIGSEGV.

                  `a[0] = 'X'` for `a: array[0..1] of string[8]` crashes on the
                  PINNED compiler in DEFAULT mode, so this is not a flip defect;
                  the flip only widens it, because it re-tags every `string[N]`
                  field as tyShortString and hands the same arms a shape they
                  already could not match. }
                lhsTk := IRStrTkOf(left);
                rhsTk := IRStrTkOf(right);
                if TypeIsFrozenString(lhsTk) and (rhsTk = tyChar) then
                begin
                  { String = Char: rax = string struct, rcx = char ordinal.
                    Equal iff len=1 and the single byte matches.

                    THE PREFIX WIDTH IS A QUANTITY, NOT THE CONSTANT 8. Both
                    Char arms read `mov rcx, [rax]` and `byte [rax+8]`, which
                    is a byte-prefixed string's length byte plus seven bytes of
                    its characters -- never 1, so `'a' = s` and `s = 'a'` were
                    BOTH False under -dPXX_SHORTSTRING while the test that
                    watches them asserts only that the two directions AGREE.
                    They agreed, wrongly, on every row. FPC 3.2.2 says True.
                    x86-64 only, and for the same reason the concat arm above
                    was: it is the only backend that reads the operand inline
                    instead of handing a helper a length it computed itself. }
                  chrCmpPfx := FrozenStrPrefixSize(IRStrTkOf(left));
                  EmitAsmX64(['push rcx']);
                  if chrCmpPfx = 1 then
                  begin
                    EmitAsmX64(['movzx rcx, byte [rax]']);
                  end
                  else
                  begin
                    EmitAsmX64(['mov rcx, [rax]']);
                  end;
                  EmitAsmX64(['cmp rcx, 1']);
                  AsmScopeBegin;
                  EmitAsmX64(['jnz not_equal']);
                  EmitAsmX64(['movzx rcx, byte [rax+%]', chrCmpPfx]);
                  EmitAsmX64([
                    'pop rax',
                    'cmp rcx, rax']);
                  if op = tkEq then begin EmitAsmX64(['sete al']); end
                  else begin EmitAsmX64(['setne al']); end;
                  EmitAsmX64(['movzx rax, al']);
                  EmitAsmX64(['jmp end']);
                  EmitAsmX64(['not_equal:']);
                  EmitAsmX64(['pop rcx']);
                  if op = tkNeq then MovRaxImm(1) else MovRaxImm(0);
                  EmitAsmX64(['end:']);
                  AsmScopeEnd;
                end
                else if (lhsTk = tyChar) and TypeIsFrozenString(rhsTk) then
                begin
                  { Char = String: rax = char ordinal, rcx = string struct.
                    Same prefix-width fix as the sibling arm above; this is the
                    direction the test names, and it was wrong identically. }
                  chrCmpPfx := FrozenStrPrefixSize(IRStrTkOf(right));
                  EmitAsmX64(['push rax']);
                  if chrCmpPfx = 1 then
                  begin
                    EmitAsmX64(['movzx rax, byte [rcx]']);
                  end
                  else
                  begin
                    EmitAsmX64(['mov rax, [rcx]']);
                  end;
                  EmitAsmX64(['cmp rax, 1']);
                  AsmScopeBegin;
                  EmitAsmX64(['jnz not_equal']);
                  EmitAsmX64(['movzx rax, byte [rcx+%]', chrCmpPfx]);
                  EmitAsmX64([
                    'pop rdx',
                    'cmp rax, rdx']);
                  if op = tkEq then begin EmitAsmX64(['sete al']); end
                  else begin EmitAsmX64(['setne al']); end;
                  EmitAsmX64(['movzx rax, al']);
                  EmitAsmX64(['jmp end']);
                  EmitAsmX64(['not_equal:']);
                  EmitAsmX64(['pop rdx']);
                  if op = tkNeq then MovRaxImm(1) else MovRaxImm(0);
                  EmitAsmX64(['end:']);
                  AsmScopeEnd;
                end
                else
                  { The two sides can differ in width — see EmitStrCmpReg. The
                    kinds come from IRStrTkOf, not IRTk, because the IR tags
                    every frozen string tyString generically. }
                  EmitStrCmpReg(op = tkEq, IRStrTkOf(left), IRStrTkOf(right));
              end
              else if ((op = tkLt) or (op = tkLe) or (op = tkGt) or (op = tkGe)) and
                  ((IntToTypeKind(IRTk[left]) = tyAnsiString) or
                   TypeIsFrozenString(IntToTypeKind(IRTk[left]))) and
                  ((IntToTypeKind(IRTk[right]) = tyAnsiString) or
                   TypeIsFrozenString(IntToTypeKind(IRTk[right]))) then
              begin
                strCmpRel := IRStrCmpNeedsRelease(left, right);
                if strCmpRel then IREmitStrCmpSaveOperands;
                { IRStrTkOf, matching the equality call site above: the IR tags
                  every frozen string tyString generically. }
                EmitAnsiStrCmp3Reg(op, IRStrTkOf(left), IRStrTkOf(right));
                if strCmpRel then IREmitStrCmpReleaseOperands(left, right);
              end
              else
              begin
                if w1CmpRightKind = W1CMP_REG then
                  EmitCmpLeftReg(w1LeftReg, w1CmpRightReg)      { cmp rax|rN, rM }
                else if w1CmpRightKind = W1CMP_MEM then
                  EmitCmpLeftMemRbp(w1LeftReg, w1CmpRightOff)   { cmp rax|rN, [rbp+off] }
                else if w1CmpRightKind = W1CMP_M32 then
                  EmitCmpLeftMemRbp32(w1LeftReg, w1CmpRightOff) { cmp eax|rNd, [rbp+off] }
                else
                  EmitCmpLeftRcx(w1LeftReg);                    { cmp rax|rN, rcx }
                if cmpUnsigned then
                begin
                  case op of
                    tkEq:  begin EmitAsmX64(['sete al']); end;
                    tkNeq: begin EmitAsmX64(['setne al']); end;
                    tkLt:  begin EmitAsmX64(['setb al']); end;
                    tkLe:  begin EmitAsmX64(['setbe al']); end;
                    tkGt:  begin EmitAsmX64(['seta al']); end;
                    tkGe:  begin EmitAsmX64(['setae al']); end;
                  end;
                end
                else
                begin
                  case op of
                    tkEq:  begin EmitAsmX64(['sete al']); end;
                    tkNeq: begin EmitAsmX64(['setne al']); end;
                    tkLt:  begin EmitAsmX64(['setl al']); end;
                    tkLe:  begin EmitAsmX64(['setle al']); end;
                    tkGt:  begin EmitAsmX64(['setg al']); end;
                    tkGe:  begin EmitAsmX64(['setge al']); end;
                  end;
                end;
                EmitAsmX64(['movzx rax, al']);
              end;
            end;
        else
          { NAME THE OPERATOR. This message used to say only "Unsupported
            operator", and the node's source line is whatever the frontend
            attributed -- in a Rust unity build that was `pub struct Board`,
            three items past the actual `b >> i`. A reader with a wrong line
            and no operator reasonably concluded it was not a shift at all, and
            wrote that dismissal into the ticket. The ordinal is enough to
            settle it in one grep of defs.inc's TTokenKind.
            regression-test-core-test-rust-module-items }
          Error('Unsupported operator in IR codegen: token kind ordinal '
              + IRVerifyIntStr(Ord(op)));
        end;
        end;
        end;
      end;
      
    IR_NEG:
      begin
        IREmitNode(IRA[node]);
        if TypeIsFloat(IntToTypeKind(IRTk[node])) then
          { Float value lives as double bits in rax; flip the sign bit. }
          begin EmitB($48); EmitB($0F); EmitB($BA); EmitB($F8); EmitB($3F); end { btc rax, 63 }
        else
          begin EmitAsmX64(['neg rax']); end;
      end;
      
    IR_ALLOCA:
      begin
        { rax = size -> 16-align -> carve the hole under the FIXED FRAME,
          relocating the live expression stack down to make room -> rax = hole.

          Nothing here addresses anything at a fixed offset from an rsp this op
          moves, which is the whole point: the region between rsp and the
          alloca base moves as a unit, so the offsets into it are preserved.
          Full model, and the one case it does not cover, in the block comment
          above EmitSaveCallerRspX64.

          The rounding is not decoration -- `and rsp, -16` in a call sequence
          assumes rsp's 16-alignment is invariant across argument evaluation,
          and an odd alloca(1) would break that for the CALL rather than here. }
        IREmitNode(IRA[node]);
        EmitAsmX64([
          'add rax, 15',
          'and rax, -16']);
        if X64AllocaBaseOff = 0 then
          Error('compiler error: IR_ALLOCA reached with no alloca base slot; '
              + 'IREmitMachineCode''s body-entry scan did not see this node');
        EmitAsmX64(['sub rsp, rax']);
        { rdx/r10/r11 park in three FRAME slots just above the alloca base
          (reserved with it at body entry) for the duration -- saving them is
          what lets this run without knowing which registers the value model
          has live. They used to borrow the red zone below rsp, which a kernel
          does not have (an interrupt arrives on the same stack; gcc builds
          Rainyday with -mno-red-zone), so --freestanding refused alloca/VLA.
          rbp-relative slots do not move with rsp. }
        EmitAsmX64(['mov [rbp+%], rdx', X64AllocaBaseOff + 8]);
        EmitAsmX64(['mov [rbp+%], r10', X64AllocaBaseOff + 16]);
        EmitAsmX64(['mov [rbp+%], r11', X64AllocaBaseOff + 24]);
        EmitAsmX64(['mov r11, [rbp+%]', X64AllocaBaseOff]);
        EmitAsmX64([
          'mov rdx, rsp',                        { (dst cursor) }
          'mov r10, rsp',
          'add r10, rax',                        { (src cursor = the old rsp) }
          'sub r11, rax']);                      { (base -= size) }
        EmitAsmX64(['mov [rbp+%], r11', X64AllocaBaseOff]);
        { Copy the live region down by `size`, low address first -- dst is
          always below src, so ascending is the safe direction. Length is
          base - rsp, which is ZERO for an alloca at statement level; the loop
          exists for the ones that are not, which is the bug. }
        allocaLoop := CodeLen;
        EmitAsmX64(['cmp rdx, r11']);
        AsmScopeBegin;
        EmitAsmX64(['jae short done']);
        EmitAsmX64([
          'mov rax, [r10]',
          'mov [rdx], rax',
          'add rdx, 8',
          'add r10, 8']);
        EmitB($EB); EmitRel8(allocaLoop);                { jmp loop }
        EmitAsmX64(['done:']);
        AsmScopeEnd;
        EmitAsmX64(['mov rax, r11']); { (the hole = the new base) }
        EmitAsmX64(['mov r11, [rbp+%]', X64AllocaBaseOff + 24]);
        EmitAsmX64(['mov r10, [rbp+%]', X64AllocaBaseOff + 16]);
        EmitAsmX64(['mov rdx, [rbp+%]', X64AllocaBaseOff + 8]);
      end;

    IR_FPU_MASK:
      begin
        { Float-exception mask, through MXCSR bits 7..12 (IM DM ZM OM UM PM).
          That order IS FPC's TFPUException order, so the neutral 6-bit value
          this op trades in is just those bits shifted down by 7 — no table.
          [rsp-8] is the red zone; the fenv stubs above use it the same way.
          The operand is evaluated BEFORE the stmxcsr, not after: it is an
          arbitrary expression that may CALL, and a call writes below rsp —
          straight through the red-zone word the mask would have been sitting
          in. }
        if FreestandingMode then
          Error('--freestanding: the floating-point exception mask is not available -- '
              + 'a kernel touches no SSE state, and this code uses the red zone below rsp');
        if IRC[node] = 1 then
        begin
          { SET: rax = new mask (0..63) -> splice into MXCSR, return the old. }
          IREmitNode(IRA[node]);
          EmitAsmX64([
            'stmxcsr [rsp-8]',
            'mov ecx, [rsp-8]',
            'mov edx, ecx',                        { (old) }
            'and eax, 63',
            'shl eax, 7']);
          EmitAsmX64([
            'and ecx, ~0x1F80',
            'or ecx, eax',
            'mov [rsp-8], ecx',
            'ldmxcsr [rsp-8]',
            'mov eax, edx']);
        end
        else
        begin
          { GET: the current word is the answer. }
          EmitAsmX64([
            'stmxcsr [rsp-8]',
            'mov eax, [rsp-8]']);
        end;
        EmitAsmX64([
          'shr eax, 7',
          'and eax, 63']);
      end;

    IR_NOT:
      begin
        IREmitNode(IRA[node]);
        if TypeIsOrdinal(IntToTypeKind(IRTk[node])) and (IntToTypeKind(IRTk[node]) <> tyBoolean) then
        begin
          EmitAsmX64(['not rax']);
        end
        else
        begin
          EmitAsmX64(['xor rax, 1']);
        end;
      end;

    IR_WRITE:
      begin
        valNode := IRA[node];
        wid  := IRB[node];   { field width, 0 = none }
        decs := IRC[node];   { decimals, -1 = none }
        CurWriteFd := IRIVal[node]; if CurWriteFd = 0 then CurWriteFd := STDOUT;  { target fd (2 = StdErr) }
        if IntToTypeKind(IRTk[node]) = tyVariant then
        begin
          { valNode lowers to the variant slot address; dispatch on the tag. }
          IREmitNode(valNode);
          EmitWriteVariant;
        end
        else if TypeIsFloat(IntToTypeKind(IRTk[node])) then
        begin
          IREmitNode(valNode);                                        { double bits -> rax }
          EmitAsmX64(['movq xmm0, rax']);
          if decs = -2 then EmitWriteFloatNat
          else if decs >= 0 then EmitWriteFloatFixed(wid, decs)
          else
          begin
            SciFormatFor(wid, IRTk[node], scFrac, scExp);
            EmitWriteFloatSci(scFrac, scExp);
          end;
        end
        else if decs = -3 then
        begin
          { write(PChar): runtime NUL-terminated C string. }
          IREmitNode(valNode);
          EmitWriteCStr;
        end
        else if IRKind[valNode] = IR_CONST_STR then
        begin
          sVal := GetTokenStrFromRaw(IRA[valNode], IRB[valNode]);
          si := InternStr(sVal);
          if (wid > 0) and (wid > Strs[si].Len) then
          begin
            EnsureSpaces;
            EmitAsmX64(['mov rsi, @data', SpacesOffset]);
            MovRdxImm(wid - Strs[si].Len);
            MovRaxImm(SYS_WRITE); MovRdiImm(CurWriteFd); EmitSyscall;
          end;
          if Strs[si].Len > 0 then
            EmitwriteSyscall(Strs[si].Offset + 8, Strs[si].Len);
        end
        else if ((IRKind[valNode] = IR_LOAD_SYM) or (IRKind[valNode] = IR_LEA)) and
                (IntToTypeKind(IRTk[valNode]) = tyString) then
        begin
          symIdx := IRA[valNode];
          if wid > 0 then
          begin
            { Runtime string width: pad with max(0, wid - len) spaces. }
            EmitLoadStrLen(symIdx);              { rcx = len }
            MovRaxImm(wid);
            EmitAsmX64(['sub rax, rcx']);
            EmitPadSpacesFromRax;
          end;
          EmitwriteStrVar(symIdx);
        end
        else if IntToTypeKind(IRTk[node]) = tyAnsiString then
        begin
          IREmitNode(valNode);
          EmitAsmX64(['test rax, rax']);
          EmitB($74); pNil := CodeLen; EmitB(0);          { jz nil_handle }
          EmitAsmX64(['push rax']); { preserve managed expression (handle) }
          if wid > 0 then
          begin
            { Field width: pad with max(0, wid - len) spaces before the string.
              rax = handle, length at [rax-8]. Mirrors the runtime tyString path. }
            EmitAsmX64(['mov rcx, [rax-8]']); { = len }
            MovRaxImm(wid);
            EmitAsmX64(['sub rax, rcx']);
            EmitPadSpacesFromRax;
          end;
          EmitAsmX64(['mov rax, [rsp]']); { = handle (reload; syscall clobbered rax) }
          EmitAsmX64(['mov rsi, rax']);
          EmitAsmX64(['mov rdx, [rax-8]']);
          MovRaxImm(SYS_WRITE); MovRdiImm(CurWriteFd); EmitSyscall;
          EmitAsmX64(['pop rax']); { restore managed expression }
          { An OWNED handle -- a concat, or any fresh call result -- is this
            write's to release. Listing IR_BINOP alone leaked one block per
            `WriteLn(F(x))`, and NilPy's print lowers every promotable int,
            float and container through such a call (PXXPromoToStr, pystr_of,
            the repr builders), so every print of one leaked; the stores
            already ask IRNodeOwnsManagedStr for exactly this. }
          if IRNodeOwnsManagedStr(valNode) then
            IREmitCodeCall(AnsiStrReleaseAddr);
          if wid > 0 then
          begin
            { A NIL handle is the EMPTY string, and an empty string still gets
              its padding -- FPC prints four spaces for `WriteLn('[', e:4, ']')`
              and x86-64 printed nothing, because the nil test above jumped over
              the pad as well as the write. It was the only target that did:
              PXXWriteStrMW, which the other four call, pads first and reads the
              length second. Measured 2026-09-02. }
            EmitB($EB); pAnsiPadEnd := CodeLen; EmitB(0);   { jmp past the nil arm }
            PatchRel8(pNil);                                { nil_handle: }
            MovRaxImm(wid);
            EmitPadSpacesFromRax;
            PatchRel8(pAnsiPadEnd);
          end
          else
            PatchRel8(pNil);
        end
        else if TypeIsFrozenString(IntToTypeKind(IRTk[node])) then
        begin
          { String-valued expression (e.g. a function returning String):
            the value is the address of a [len][chars] struct in rax.
            TypeIsFrozenString, not `= tyString`: a CALL carries its result's
            STORAGE kind (Procs[].RetType), and only a symbol read is passed
            through StrValTk's value-kind normalisation. So a `function
            P: shortstring` reached here as tyShortString, fell through to the
            integer arm below and printed the struct POINTER — `writeln(P)`
            printed 4304016 where FPC prints `ab`. Widening the predicate is
            what TypeIsFrozenString exists for (see its own note in symtab.inc).
            bug-p-a-shortstring-function-result-prints-as-a-pointer }
          IREmitNode(valNode);
          wrFrozenPfx := FrozenStrPrefixSize(IRFrozenKindOfAddr(valNode));
          if wid > 0 then
          begin
            { Field width: pad with max(0, wid - len) spaces first. Every OTHER
              write arm already did — the symbol-read tyString path, the
              tyAnsiString path, even the Char path — so `writeln(s:5)` padded
              for a shortstring VARIABLE and not for a frozen-string VALUE.
              rax = struct address, length at [rax]. Same shape as the
              tyAnsiString arm above; rax is preserved across the pad syscall
              on the stack, since the syscall clobbers it. }
            EmitAsmX64(['push rax']); { (the struct) }
            if wrFrozenPfx = 1 then
              begin EmitAsmX64(['movzx rcx, byte [rax]']); end
            else
              begin EmitAsmX64(['mov rcx, [rax]']); end; { = len }
            MovRaxImm(wid);
            EmitAsmX64(['sub rax, rcx']);
            EmitPadSpacesFromRax;
            EmitAsmX64(['pop rax']);
          end;
          { The prefix width decides BOTH the count and where the chars start:
            rdx is the byte count read from the prefix, rsi the data address.
            Getting one right and the other wrong prints the correct number of
            bytes from the wrong place, which is the silent shape. }
          EmitAsmX64(['mov rsi, rax']);
          if wrFrozenPfx = 1 then
            begin EmitAsmX64(['movzx rdx, byte [rax]']); end
          else
            begin EmitAsmX64(['mov rdx, [rax]']); end;
          EmitAsmX64(['add rsi, %', wrFrozenPfx]);
          MovRaxImm(SYS_WRITE); MovRdiImm(CurWriteFd); EmitSyscall;
        end
        else
        begin
          IREmitNode(valNode);
          if IntToTypeKind(IRTk[node]) = tyChar then
          begin
            { Field width on a CHAR: `write(c:5)` / `write('a':3)` — a
              one-character literal IS a Char. x86-64 was the ONLY backend that
              dropped it: aarch64, arm32, i386 and riscv32 all pad, and FPC
              pads, so the default target was the odd one out and the output was
              silently unaligned. Pad to wid-1 spaces first, preserving the
              character across the syscall (which clobbers rax).
              bug-a-x86-64-write-ignores-a-field-width-on-a-char }
            if wid > 1 then
            begin
              EmitAsmX64(['push rax']); { (the char) }
              EnsureSpaces;
              EmitAsmX64(['mov rsi, @data', SpacesOffset]); { mov rsi, spaces }
              MovRdxImm(wid - 1);
              MovRaxImm(SYS_WRITE); MovRdiImm(CurWriteFd); EmitSyscall;
              EmitAsmX64(['pop rax']);
            end;
            EmitwriteChar;
          end
          else if not TypeSigned(IntToTypeKind(IRTk[node])) then
          begin
            if wid > 0 then EmitwriteUIntW(wid) else EmitwriteUInt;
          end
          else
          begin
            if wid > 0 then EmitwriteIntW(wid) else EmitwriteInt;
          end;
        end;
      end;
      
    IR_CALL:
      begin
        procIdx := IRA[node];
        if (procIdx >= 0) and (TargetArch = TARGET_X86_64) and
           (TargetKernel <> KERNEL_WINDOWS) and ProcMsAbi[procIdx] then
          Error('C: a direct call to __attribute__((ms_abi)) function ' + Procs[procIdx].Name
            + ' is not supported yet (its address, as an EFI protocol member, is)');
        if procIdx >= 0 then
        begin
          { PXXClassFinalizeManaged is an ordinary call. It ran under the heap
            lock while nothing below it locked for itself; PXXAlloc and PXXFree
            have their own lock since 2026-09-14 and the counts are atomic. Held,
            the lock was around every __del__ of a field's object: a __del__ that
            waits for a list (pylib.PyListEnter) whose owner waits for the heap. }
          { PXXVarClear(@slot) -> the variant-clear BLOB. IR builds this call
            to re-prepare the hidden-destination temp of EVERY variant-returning
            call (IRAppendCall), so it runs once per variant operation: in a
            NilPy loop of `a + (b - a) * 0.5` that is three per line. Through
            the Pascal routine it cost two frames (PXXVarClear, then
            PXXVarReleasePayload) to find that a float needs nothing released;
            the blob is the same tag-range test and zeroing in a dozen
            instructions, and is what every inline clear site already calls.
            Measured on a variant-arithmetic loop: ~15% of samples inclusive
            were these two frames. }
          if (VariantClearBlobAddr <> 0) and (Length(Procs[procIdx].Name) = 11) and
             (Procs[procIdx].Name = 'PXXVarClear') and (IRB[node] >= 0) and
             (IRB[IRB[node]] < 0) then
          begin
            IREmitNode(IRA[IRB[node]]);                 { rax = @slot }
            EmitVariantClearScalarInline;
            Exit;
          end;

          if ProcExternal[procIdx] or ProcCdecl[procIdx] then
          begin
            { C call — SysV AMD64 ABI. Integer/pointer args fill
              rdi,rsi,rdx,rcx,r8,r9; floating args fill xmm0..xmm7 (the two
              classes are counted independently); further args of each class
              spill to the stack, pushed right-to-left so the leftmost stack
              arg lies at the lowest address. Floats are carried as bits in
              rax. Internal Pascal calls use the all-integer path below. }
            argNode := IRB[node]; nArgs := 0;
            while argNode <> -1 do
            begin
              X64CallArgsCap(nArgs + 1, argIsSse, argNodeArr);
              argNodeArr[nArgs] := IRA[argNode]; Inc(nArgs);
              argNode := IRB[argNode];
            end;
            intIdx := 0; sseIdx := 0; mStack := 0; nSlots := 0; callAl := 16;
            winRetBytes := 0;
            { SysV record result (ABIX64SysVRet): MEMORY takes rdi for the
              destination, so the arguments start at rsi. }
            sysvRet := ABIX64SysVRet(procIdx, retC0, retC1);
            if sysvRet = 0 then intIdx := 1;
            if (TargetKernel = KERNEL_WINDOWS) and ProcExternal[procIdx] and
               ABIRetViaHiddenDestProc(procIdx) then
            begin
              if Procs[procIdx].RetType = tyRecord then winRetBytes := RecSize(ProcRetRecId[procIdx])
              else winRetBytes := ProcRetFixedArrBytes[procIdx];
              { a large result's pointer is argument 0: SysV's rdi, which the
                adapter moves to rcx }
              if not (winRetBytes in [1, 2, 4, 8]) then intIdx := 1;
            end;
            { ONE SLOT PER ARGUMENT is established here rather than assumed
              downstream: each iteration appends exactly one slot, so nSlots =
              nArgs on exit. That equality is the current CONVENTION, not SysV.
              The emit loops below iterate SLOTS, so giving an argument more of
              them is a change here and nowhere else. }
            for i := 0 to nArgs - 1 do
            begin
              if i < Procs[procIdx].ParamCount then
                tk := Procs[procIdx].Params[i].TypeKind
              else
                tk := IntToTypeKind(IRTk[argNodeArr[i]]);
              { A by-REF param is a POINTER whatever its declared type, so SysV
                puts it in the INTEGER class. Classifying it by its declared
                TypeKind sent `var d: Double` through xmm while the callee read
                a pointer from a GP register, and the program SEGFAULTED --
                measured on both the pre- and post-SysV-prologue binaries, so
                this is older than either. The non-cdecl fnptr path with the
                same signature prints the right answer, which is what makes it
                this classification and not by-ref params generally.
                Only the REGISTER-CLASS decision is corrected here; `tk` itself
                is left alone, because the two sites below that recompute it use
                it for variant/narrowing decisions a by-ref param does not reach.
                IsArray deliberately NOT included: an array param measured
                correct on both binaries, so its TypeKind is not reaching this
                as a float, and widening the condition on a guess would break a
                working path.
                bug-a-a-by-ref-float-param-through-a-cdecl-fnptr-is-classified-sse }
              { The signature's own view of the argument. Beyond ParamCount is a
                variadic tail: no parameter to ask, and C default promotion has
                already widened it, so it is a plain scalar of its node's type. }
              if i < Procs[procIdx].ParamCount then
              begin
                aggIsRef := Procs[procIdx].Params[i].IsRef;
                aggIsArr := Procs[procIdx].Params[i].IsArray;
                aggRec := ProcParamRecId[procIdx * MAX_PROC_PARAMS + i];
              end
              else
              begin
                aggIsRef := False; aggIsArr := False;
                { ...unless the argument is a STRUCT, which the comment above is
                  wrong about: C default promotion does not flatten an aggregate,
                  and there is no parameter to ask. IRLowerCallArg made the
                  private temp and stamped its record identity on the value node
                  precisely because this is the one place it cannot be recovered
                  from the callee. With it, a variadic aggregate takes the same
                  ABISysVArgPlace classification and the same eightbyte
                  expansion a fixed one does; without it the slot held the
                  temp's ADDRESS, and gcc put the aggregate's bytes there.
                  bug-a-c-a-struct-through-the-variadic-tail-is-passed-as-a-pointer }
                aggRec := IRArgRecId[argNodeArr[i]];
                if aggRec > REC_NONE then tk := tyRecord else aggRec := REC_NONE;
              end;
              { --os=nt, a record BY VALUE to a DLL: the Microsoft x64 rule,
                not SysV's. A record of 1, 2, 4 or 8 bytes travels as an
                INTEGER in the argument's slot (also an all-float one, which
                SysV would put in xmm); any other size is a POINTER to a copy
                the caller owns, and the argument value here already is the
                address of the private copy IRLowerCallArg made. Either way it
                is one integer slot, so the call stays describable and
                WinCallNote hands it to the ordinary Microsoft adapter.
                feature-port-windows-pe }
              if (TargetKernel = KERNEL_WINDOWS) and ProcExternal[procIdx] and
                 (tk = tyRecord) and (not aggIsRef) and (not aggIsArr) and
                 (aggRec > REC_NONE) then
              begin
                X64CallSlotsCap(nSlots + 1, slotArg, slotRegIdx, slotSrcOff, winRecLoad, slotIsSse, slotIsStack, slotIsAgg, slotI128, slotExt, slotDirect);
                slotArg[nSlots] := i;
                slotIsAgg[nSlots] := False;
                slotI128[nSlots] := False;
                slotExt[nSlots] := False;
                slotSrcOff[nSlots] := 0;
                slotIsSse[nSlots] := False;
                case RecSize(aggRec) of
                  1, 2, 4, 8: winRecLoad[nSlots] := RecSize(aggRec);
                else
                  winRecLoad[nSlots] := -1;
                end;
                if intIdx < 6 then
                begin
                  slotRegIdx[nSlots] := intIdx;
                  Inc(intIdx);
                  slotIsStack[nSlots] := False;
                end
                else
                begin
                  slotRegIdx[nSlots] := -1;
                  slotIsStack[nSlots] := True;
                  Inc(mStack);
                end;
                Inc(nSlots);
                Continue;
              end;
              ABISysVArgPlace(tk, aggIsRef, aggIsArr, aggRec, intIdx, sseIdx,
                              sysvSlots, apMem, apS0, apS1, apR0, apR1, apAgg);
              { A MEMORY-class aggregate takes ONE slot, however big it is. The
                stack loop below already pushes every eightbyte of an aggregate from
                its highest slot (slotSrcOff says how many), so the per-eightbyte
                slots only ever counted toward the slot bound. A 2400-byte struct
                (libcrux's MlKemPrivateKey, dropbear's mlkem768.c) needs 300 and
                was refused. One slot, mStack advanced by the full eightbyte count:
                the same pushes in the same order, so the bytes do not change. }
              { SysV: an __int128 in memory sits at a 16-byte aligned slot; an
                odd eightbyte position gets a pad slot first (slotArg -1). As
                in the indirect arm. feature-c-int128-other-targets-float-and-narrow-modes }
              argAl := 0;
              if apMem and apAgg then argAl := SysVMemArgAlign(tk, aggRec, aggIsRef, aggIsArr);
              if argAl > callAl then callAl := argAl;
              while (argAl > 0) and ((mStack * 8) mod argAl <> 0) do
              begin
                X64CallSlotsCap(nSlots + 1, slotArg, slotRegIdx, slotSrcOff, winRecLoad, slotIsSse, slotIsStack, slotIsAgg, slotI128, slotExt, slotDirect);
                slotArg[nSlots] := -1;
                slotIsAgg[nSlots] := False;
                slotI128[nSlots] := False;
                slotExt[nSlots] := False;
                winRecLoad[nSlots] := 0;
                slotSrcOff[nSlots] := 0;
                slotIsSse[nSlots] := False;
                slotIsStack[nSlots] := True;
                Inc(mStack);
                Inc(nSlots);
              end;
              if apMem and apAgg and (sysvSlots > 1) then
              begin
                X64CallSlotsCap(nSlots + 1, slotArg, slotRegIdx, slotSrcOff, winRecLoad, slotIsSse, slotIsStack, slotIsAgg, slotI128, slotExt, slotDirect);
                slotArg[nSlots] := i;
                slotIsAgg[nSlots] := True;
                slotI128[nSlots] := TypeIsInt128(tk) and (not aggIsRef) and (not aggIsArr);
                slotExt[nSlots] := (tk = tyExtended) and (not aggIsRef) and (not aggIsArr);
                winRecLoad[nSlots] := 0;
                slotSrcOff[nSlots] := (sysvSlots - 1) * 8;
                slotIsSse[nSlots] := False;
                slotIsStack[nSlots] := True;
                mStack := mStack + sysvSlots;
                Inc(nSlots);
              end
              else
              for aggK := 0 to sysvSlots - 1 do
              begin
                X64CallSlotsCap(nSlots + 1, slotArg, slotRegIdx, slotSrcOff, winRecLoad, slotIsSse, slotIsStack, slotIsAgg, slotI128, slotExt, slotDirect);
                slotArg[nSlots] := i;
                slotIsAgg[nSlots] := apAgg;
                slotI128[nSlots] := apAgg and TypeIsInt128(tk) and (not aggIsRef) and (not aggIsArr);
                slotExt[nSlots] := apAgg and (tk = tyExtended) and (not aggIsRef) and (not aggIsArr);
                winRecLoad[nSlots] := 0;
                slotSrcOff[nSlots] := aggK * 8;
                if apMem then
                begin
                  slotIsSse[nSlots] := False;
                  slotIsStack[nSlots] := True;
                  Inc(mStack);
                end
                else
                begin
                  if aggK = 0 then
                  begin slotIsSse[nSlots] := apS0; slotRegIdx[nSlots] := apR0; end
                  else
                  begin slotIsSse[nSlots] := apS1; slotRegIdx[nSlots] := apR1; end;
                  slotIsStack[nSlots] := slotRegIdx[nSlots] < 0;
                  if slotIsStack[nSlots] then Inc(mStack);
                end;
                Inc(nSlots);
              end;
            end;
            { Align the stack and reserve the outgoing stack-arg area in one
              self-contained sequence (EmitCallProc's realign path cannot be
              used here — it would move rsp away from the stack args). Save the
              caller's rsp below the arg area so it survives the call (r11 is
              caller-saved, so spill it to the stack rather than trust it).
                mov r11, rsp ; and rsp, -16 ; push r11
              leaves rsp = aligned-8. At the call rsp must be 16-aligned, so
              with the saved-rsp slot plus mStack 8-byte args we pad by 8 when
              mStack is even. }
            { A body that knows its depth pads by what it knows instead
              (X64DepthOn, asmtext.inc). }
            depthKnown := X64DepthOn and (X64KnownDepth >= 0) and (callAl <= 16);   { known modulo 16 only }
            depthBefore := X64KnownDepth;
            if depthKnown then
              padBytes := X64CallPadKnown(mStack * 8)
            else
            begin
            EmitSaveCallerRspX64(callAl);
            if callAl > 16 then
            begin
              padBytes := (callAl - (8 + mStack * 8) mod callAl) mod callAl;
              if padBytes > 0 then EmitAsmX64(['sub rsp, %', padBytes]);
            end
            else if (mStack and 1) = 0 then
            begin
              padBytes := 8;
              EmitAsmX64(['sub rsp, 8']);
            end
            else
              padBytes := 0;
            end;
            { Stack args, right-to-left (leftmost ends at the lowest address).
              Iterates SLOTS; `i` is the argument the slot carries. While slotArg
              is the identity this walks arguments in the same order and emits
              the same bytes. }
            for slotIdx := nSlots - 1 downto 0 do
              if slotIsStack[slotIdx] then
              begin
                i := slotArg[slotIdx];
                if i < 0 then begin EmitAsmX64(['sub rsp, 8']); Continue; end;   { the __int128 pad slot }
                { A MEMORY aggregate, or a register-classified one the banks were
                  too full to take: its eightbytes ARE the stack argument, pushed
                  high->low so eightbyte 0 ends at the lowest address. Evaluated
                  once at the argument's highest slot, exactly as in the register
                  loop below -- the same rule, because it is the same hazard. }
                if slotIsAgg[slotIdx] then
                begin
                  if (slotIdx < nSlots - 1) and (slotArg[slotIdx + 1] = i) then Continue;
                  if slotExt[slotIdx] then
                  begin
                    X80PushArg(argNodeArr[i]);
                    Continue;
                  end;
                  if slotI128[slotIdx] then
                  begin
                    I128EmitValue(argNodeArr[i]);
                    EmitAsmX64(['push rdx', 'push rax']);
                    Continue;
                  end;
                  IREmitNode(argNodeArr[i]);          { rax = the record's address }
                  aggK := slotSrcOff[slotIdx] div 8;
                  while aggK >= 0 do
                  begin
                    if aggK = 0 then begin EmitAsmX64(['push [rax]']); end
                    else begin EmitAsmX64(['push [rax+%]', aggK * 8]); end;
                    Dec(aggK);
                  end;
                  Continue;
                end;
                if i < Procs[procIdx].ParamCount then
                  tk := Procs[procIdx].Params[i].TypeKind
                else
                  tk := IntToTypeKind(IRTk[argNodeArr[i]]);
                if (IntToTypeKind(IRTk[argNodeArr[i]]) = tyVariant) and
                   (TypeIsOrdinal(tk) or TypeIsFloat(tk)) then
                begin
                  EmitLoadVariantAddress(argNodeArr[i]);
                  EmitAsmX64(['mov rax, [rax+8]']);
                end
                else
                  IREmitNode(argNodeArr[i]);
                EmitWinRecLoad(winRecLoad[slotIdx], argNodeArr[i]);
                { C: a float value passed to an integer parameter (dest is an int
                  slot, not SSE) truncates double->int (cvttsd2si). Variadic floats
                  land in SSE (slotIsSse) and stay double, so this skips them. }
                if CProgramMode and (not slotIsSse[slotIdx]) and
                   TypeIsFloat(IntToTypeKind(IRTk[argNodeArr[i]])) and
                   (IRKind[argNodeArr[i]] <> IR_LEA) then
                begin
                  EmitAsmX64([
                    'movq xmm0, rax',
                    'cvttsd2si rax, xmm0']);
                end;
                X64NarrowStackFloat(procIdx, i);
                EmitAsmX64(['push rax']);
              end;
            { Register args: push right-to-left, then pop left-to-right into the
              target registers.
              "EACH ARG EVALUATED ONCE" IS A PROPERTY OF slotArg BEING INJECTIVE,
              not of this loop -- it evaluates once per SLOT. The moment an
              argument occupies two slots (step 2) this must evaluate the argument
              once and split the result, or side effects inside it happen twice.
              Stated because the loop looks unchanged and is not. }
            for slotIdx := 0 to nSlots - 1 do
              slotDirect[slotIdx] := (not slotIsStack[slotIdx]) and (not slotIsAgg[slotIdx]) and
                                     (not slotIsSse[slotIdx]) and (winRecLoad[slotIdx] = 0) and
                                     (slotRegIdx[slotIdx] >= 0) and (slotRegIdx[slotIdx] <= 5) and
                                     CArgRegDirect(argNodeArr[slotArg[slotIdx]]);
            for slotIdx := nSlots - 1 downto 0 do
              if not slotIsStack[slotIdx] and not slotDirect[slotIdx] then
              begin
                i := slotArg[slotIdx];
                { STEP 2, and the answer to the warning this loop carries above:
                  an aggregate is evaluated ONCE, at its HIGHEST slot, and its
                  eightbytes are pushed high->low -- exactly the order and count
                  the remaining iterations for this argument would have produced,
                  which is why they are then skipped rather than emitted. Doing
                  it per slot would evaluate the argument twice and run any side
                  effect inside it twice with it. }
                if slotIsAgg[slotIdx] then
                begin
                  if (slotIdx < nSlots - 1) and (slotArg[slotIdx + 1] = i) then Continue;
                  if slotExt[slotIdx] then
                  begin
                    X80PushArg(argNodeArr[i]);
                    Continue;
                  end;
                  if slotI128[slotIdx] then
                  begin
                    I128EmitValue(argNodeArr[i]);
                    EmitAsmX64(['push rdx', 'push rax']);
                    Continue;
                  end;
                  IREmitNode(argNodeArr[i]);          { rax = the record's address }
                  aggK := slotSrcOff[slotIdx] div 8;
                  while aggK >= 0 do
                  begin
                    if aggK = 0 then begin EmitAsmX64(['push [rax]']); end
                    else begin EmitAsmX64(['push [rax+%]', aggK * 8]); end;
                    Dec(aggK);
                  end;
                  Continue;
                end;
                if i < Procs[procIdx].ParamCount then
                  tk := Procs[procIdx].Params[i].TypeKind
                else
                  tk := IntToTypeKind(IRTk[argNodeArr[i]]);
                if (IntToTypeKind(IRTk[argNodeArr[i]]) = tyVariant) and
                   (TypeIsOrdinal(tk) or TypeIsFloat(tk)) then
                begin
                  EmitLoadVariantAddress(argNodeArr[i]);
                  EmitAsmX64(['mov rax, [rax+8]']);
                end
                else
                  IREmitNode(argNodeArr[i]);
                EmitWinRecLoad(winRecLoad[slotIdx], argNodeArr[i]);
                { C float->integer-parameter truncation (see the stack-arg loop). }
                if CProgramMode and (not slotIsSse[slotIdx]) and
                   TypeIsFloat(IntToTypeKind(IRTk[argNodeArr[i]])) and
                   (IRKind[argNodeArr[i]] <> IR_LEA) then
                begin
                  EmitAsmX64([
                    'movq xmm0, rax',
                    'cvttsd2si rax, xmm0']);
                end;
                EmitAsmX64(['push rax']);
              end;
            for slotIdx := 0 to nSlots - 1 do
              if not slotIsStack[slotIdx] and not slotDirect[slotIdx] then
              begin
                i := slotArg[slotIdx];
                if i < Procs[procIdx].ParamCount then
                  tk := Procs[procIdx].Params[i].TypeKind
                else
                  tk := IntToTypeKind(IRTk[argNodeArr[i]]);
                if slotIsSse[slotIdx] and (slotRegIdx[slotIdx] >= 16) then
                  X64PopXmmHigh(slotRegIdx[slotIdx] - 16)
                else if slotIsSse[slotIdx] then
                begin
                  EmitAsmX64(['pop rax']);
                  EmitAsmX64(['movq %xmm, rax', slotRegIdx[slotIdx]]);
                  { Narrow to single ONLY for a named `float` parameter. A single
                    passed through `...` undergoes C default argument promotion to
                    double, so a variadic arg (i >= ParamCount) must stay double —
                    narrowing it made printf("%f", floatvar) round wrong. }
                  if (i < Procs[procIdx].ParamCount) and (tk = tySingle) then
                  begin
                    EmitAsmX64(['cvtsd2ss %xmm, %xmm', slotRegIdx[slotIdx], slotRegIdx[slotIdx]]);
                  end;
                end
                else
                  case slotRegIdx[slotIdx] of
                    0: EmitAsmX64(['pop rdi']);
                    1: EmitAsmX64(['pop rsi']);
                    2: EmitAsmX64(['pop rdx']);
                    3: EmitAsmX64(['pop rcx']);
                    4: begin EmitAsmX64(['pop r8']); end;
                    5: begin EmitAsmX64(['pop r9']); end;
                  end;
              end;
            { The direct ones last: each load touches only its own register. }
            for slotIdx := 0 to nSlots - 1 do
              if slotDirect[slotIdx] then
                case slotRegIdx[slotIdx] of
                  0: CArgRegDirectLoad(argNodeArr[slotArg[slotIdx]], 7);   { rdi }
                  1: CArgRegDirectLoad(argNodeArr[slotArg[slotIdx]], 6);   { rsi }
                  2: CArgRegDirectLoad(argNodeArr[slotArg[slotIdx]], 2);   { rdx }
                  3: CArgRegDirectLoad(argNodeArr[slotArg[slotIdx]], 1);   { rcx }
                  4: CArgRegDirectLoad(argNodeArr[slotArg[slotIdx]], 8);   { r8 }
                  5: CArgRegDirectLoad(argNodeArr[slotArg[slotIdx]], 9);   { r9 }
                end;
            { C function returning an aggregate (struct/union by value): pass
              the caller's hidden destination in r10, matching the pxx
              indirect-result convention its prologue stashes (EmitAggregateDestStash)
              and epilogue fills. This holds for EXTERNAL calls too: under
              --emit-obj a function defined in another pxx object is
              ProcExternal and called through the GOT, and its body still reads
              r10. Skipping r10 there crashed Gibux (procfs -> fs_ipath).
              test/c_struct_return_across_objects_*.c. A gcc-compiled callee
              ignores r10 (a scratch register in SysV); true SysV sret (rdi,
              and rax:rdx for 16 bytes or less) is still not modelled.
              Evaluate the dest into r10 before AL is set and the call is made;
              arg registers are already loaded above. }
            if ABIRetViaHiddenDestProc(procIdx) then
            begin
              IREmitNode(IRC[node]);                  { rax = hidden destination }
              EmitAsmX64(['mov r10, rax']);
              { --os=nt: a large result's destination is the Microsoft hidden
                first argument (rdi here, rcx after the adapter); a DLL then
                answers it in rax, which is what the caller reads below. }
              if (winRetBytes > 0) and not (winRetBytes in [1, 2, 4, 8]) then
                EmitAsmX64(['mov rdi, rax']);
              { SysV MEMORY: the destination is the hidden first argument. r10
                stays set too; a SysV callee ignores it. }
              if sysvRet = 0 then EmitAsmX64(['mov rdi, rax']);
            end;
            { Variadic ABI: AL = number of vector registers used. Set
              unconditionally (0 for all-integer calls) so variadic callees
              such as printf read the correct count. `xor eax, eax` for 0: 2
              bytes, not 5, before 10935 calls in the Rainyday pc kernel, and
              nothing between here and the call reads the flags. }
            if not X64CallNeedsAl(procIdx, nArgs) then
            else if sseIdx = 0 then EmitAsmX64(['xor eax, eax'])
            else EmitAsmX64(['mov eax, %', sseIdx]);
            if depthKnown then X64CallCheckKnown;
            if ProcExternal[procIdx] then
            begin
              extIdx := RegisterExternal(procIdx);
              WinCallDestFirst := (winRetBytes > 0) and not (winRetBytes in [1, 2, 4, 8]);
              WinCallNote(nSlots, slotIsSse, slotIsStack, slotIsAgg, slotRegIdx);
              EmitExternalIndirectCall(extIdx);
            end
            else
              EmitCallProc(procIdx);
            { Restore the caller's rsp from the saved slot, which sits
              padBytes + mStack*8 above the current (post-call) rsp. }
            restoreOff := padBytes + mStack * 8;
            if depthKnown then X64CallDropKnown(restoreOff)
            else
            begin
              EmitRestoreCallerRspX64(restoreOff);
              X64KnownDepth := depthBefore;   { rsp is back where the save found it }
            end;
            { --os=nt: a 1/2/4/8-byte result came back as the bytes in rax.
              Store them at the destination (an IR_LEA, so evaluating it again
              is free of effects) and answer its address, as pxx's own
              convention does. }
            if winRetBytes in [1, 2, 4, 8] then
            begin
              if IRKind[IRC[node]] <> IR_LEA then
                Error('--os=nt: a record result from a DLL needs a plain destination here');
              EmitAsmX64(['mov r11, rax']);
              IREmitNode(IRC[node]);
              case winRetBytes of
                1: EmitAsmX64(['mov [rax], r11b']);
                2: EmitAsmX64(['mov [rax], r11w']);
                4: EmitAsmX64(['mov [rax], r11d']);
              else
                EmitAsmX64(['mov [rax], r11']);
              end;
            end;
            if sysvRet > 0 then IREmitSysVRetStore(IRC[node], sysvRet, retC0, retC1,
                                                   RecSize(ProcRetRecId[procIdx]));
            if Procs[procIdx].RetType = tyExtended then
              X80TakeSt0(node)
            else
            if TypeIsFloat(Procs[procIdx].RetType) then
            begin
              { float/double returned in xmm0; the value model carries doubles,
                so widen a single (C `float`) result before bridging to rax. }
              if Procs[procIdx].RetType = tySingle then
                begin EmitAsmX64(['cvtss2sd xmm0, xmm0']); end;
              EmitAsmX64(['movq rax, xmm0']);
            end
            else if ProcExternal[procIdx] and TypeSigned(Procs[procIdx].RetType) and
                    (TypeSlotSize(Procs[procIdx].RetType) = 4) and
                    { a statement call (IRIVal = 1) is emitted for effect only:
                      nothing reads its rax, so no extension }
                    (IRIVal[node] <> 1) then
            begin
              { SysV: a 32-bit `int` return only defines EAX; the upper 32 bits of
                RAX are undefined. The value model treats results as full 64-bit,
                so a negative int (e.g. getaddrinfo's -2) used directly in a signed
                64-bit compare read as a large positive without this sign-extend.
                Stored-to-int first, the tyInt32 load already sign-extends — this
                fixes the INLINE case (bug-c-crtl-pulled-fn-inline-signed-compare).
                Only external calls need it: an internal pxx body leaves full RAX. }
              EmitAsmX64(['cdqe']); { cdqe: sign-extend eax -> rax }
              X64CallCdqeEnd := CodeLen;
            end;
          end
          else
          begin
            { Internal Pascal call: all args in integer registers by index. }
            { -O2 (promoted from -O3 2026-07-11): the LAST argument's push/pop collapses — the register pops
              run immediately after its evaluation, so it can stay in rax and
              take a single `mov <its reg>, rax` (nothing between the last
              eval and the pop loop emits code that touches rax; the hidden
              aggregate-dest eval happens after the pops). Non-variadic
              <=6-param register convention only. }
            skipLastArg := (OptLevel >= 2) and (procIdx >= 0) and
                           (not ProcVariadic[procIdx]) and
                           (Procs[procIdx].ParamCount >= 1) and
                           (Procs[procIdx].ParamCount <= 6);
            { -O3 regcall phase 3 (slices 1+2): DEFERRABLE arguments (immutable
              leaves + loads of addr-clean locals/params, CallArgDeferrable)
              skip the push/pop round-trip. Non-deferrable ("ordered") args —
              complex subtrees, globals, by-ref derefs, conversion cases —
              evaluate in source order with their values parked on the stack
              (Pascal left-to-right effects hold); the LAST ordered arg stays
              in rax and moves straight to its register; the rest pop off in
              reverse; then the deferred leaves load directly (their emission
              is rax/xmm0-only, so the already-loaded registers survive, and
              an addr-clean sym cannot have been written by the ordered args'
              calls). All-deferrable = slice 1 (zero stack traffic);
              none-deferrable = exactly the old push/pop + last-arg collapse. }
            skipAllArgs := False;
            lastOrd := -1;
            if (OptLevel >= 3) and skipLastArg then
            begin
              argNode := IRB[node]; nArgs := 0;
              while (argNode <> -1) and (nArgs < Procs[procIdx].ParamCount) do
              begin
                X64CallArgsCap(nArgs + 1, argIsSse, argNodeArr);
                argNodeArr[nArgs] := argNode; Inc(nArgs);
                argNode := IRB[argNode];
              end;
              if (argNode = -1) and (nArgs = Procs[procIdx].ParamCount) then
              begin
                skipAllArgs := True;
                { NOTE, because the name says otherwise: in THIS arm argIsSse[]
                  does not mean "SSE class". It is reused as scratch for "this
                  argument is DEFERRABLE" (-O3 regcall). The SysV arms above no
                  longer touch it -- they carry slotIsSse[], indexed by slot --
                  so the two meanings can no longer collide at a call site, but
                  the NAME still lies here and a reader arriving from the cdecl
                  arms will read it wrong. Flagged as text rather than renamed:
                  the rename is a different change from the argument/slot split
                  and would bury that diff. }
                for i := 0 to nArgs - 1 do
                begin
                  argIsSse[i] := CallArgDeferrable(IRA[argNodeArr[i]]) and
                                 (not ((Procs[procIdx].Params[i].TypeKind = tyAnsiString) and
                                       (TypeIsFrozenString(IntToTypeKind(IRTk[argNodeArr[i]])) or
                                        (IntToTypeKind(IRTk[argNodeArr[i]]) = tyChar))));
                  if not argIsSse[i] then lastOrd := i;
                end;
              end;
            end;
            if skipAllArgs then
            begin
              { ordered args: source order; push all but the last }
              for i := 0 to nArgs - 1 do
                if not argIsSse[i] then
                begin
                  IREmitNode(IRA[argNodeArr[i]]);
                  if Procs[procIdx].Params[i].TypeKind = tyAnsiString then
                  begin
                    { TypeIsFrozenString, not `= tyString` -- see the note at the
                      ordered-args conversion below; this arm and the
                      deferrability test above it must stay in step. }
                    if TypeIsFrozenString(IntToTypeKind(IRTk[argNodeArr[i]])) then
                      EmitAnsiStrFromInlineStringOf(IRA[argNodeArr[i]])
                    else if IntToTypeKind(IRTk[argNodeArr[i]]) = tyChar then
                    begin
                      if not EmitStaticCharHandle(IRA[argNodeArr[i]]) then
                      begin
                        EmitAsmX64([
                          'push rax',                            { (char code) }
                          'mov rsi, rsp',
                          'mov rdi, 1']);
                        IREmitCodeCall(AnsiStrFromLiteralAddr);
                        EmitAsmX64(['pop rcx']); { (restore stack) }
                      end;
                    end;
                  end;
                  if i <> lastOrd then EmitAsmX64(['push rax']);
                end;
              if lastOrd >= 0 then
                case lastOrd of
                  0: begin EmitAsmX64(['mov rdi, rax']); end;
                  1: begin EmitAsmX64(['mov rsi, rax']); end;
                  2: begin EmitAsmX64(['mov rdx, rax']); end;
                  3: begin EmitAsmX64(['mov rcx, rax']); end;
                  4: begin EmitAsmX64(['mov r8, rax']); end;
                  5: begin EmitAsmX64(['mov r9, rax']); end;
                end;
              for i := nArgs - 1 downto 0 do
                if (not argIsSse[i]) and (i <> lastOrd) then
                  case i of
                    0: EmitAsmX64(['pop rdi']);
                    1: EmitAsmX64(['pop rsi']);
                    2: EmitAsmX64(['pop rdx']);
                    3: EmitAsmX64(['pop rcx']);
                    4: begin EmitAsmX64(['pop r8']); end;
                    5: begin EmitAsmX64(['pop r9']); end;
                  end;
              { deferred leaves: rax/xmm0-only emissions, loaded last }
              for i := 0 to nArgs - 1 do
                if argIsSse[i] then
                begin
                  IREmitNode(IRA[argNodeArr[i]]);
                  case i of
                    0: begin EmitAsmX64(['mov rdi, rax']); end;
                    1: begin EmitAsmX64(['mov rsi, rax']); end;
                    2: begin EmitAsmX64(['mov rdx, rax']); end;
                    3: begin EmitAsmX64(['mov rcx, rax']); end;
                    4: begin EmitAsmX64(['mov r8, rax']); end;
                    5: begin EmitAsmX64(['mov r9, rax']); end;
                  end;
                end;
            end
            else
            begin
            argNode := IRB[node];
            i := 0;
            while argNode <> -1 do
            begin
              IREmitNode(IRA[argNode]); { -> rax }
              if (procIdx >= 0) and (i < Procs[procIdx].ParamCount) then
              begin
                if Procs[procIdx].Params[i].TypeKind = tyAnsiString then
                begin
                  { TypeIsFrozenString, NOT `= tyString`. x86-64 was the only
                    backend left spelling this narrowly -- i386, arm32, aarch64,
                    riscv32 and xtensa all ask the predicate. A frozen operand
                    is tagged tyString only where the walker had a symbol to
                    normalise through StrValTk; a RECORD FIELD or array-element
                    load keeps its storage kind, so under -dPXX_SHORTSTRING the
                    conversion was SKIPPED and the raw [len][chars] buffer
                    address went to the callee as a managed handle. It does not
                    crash -- the callee reads its length from [handle-8], which
                    is whatever sits before the field: `Pos('el', r.f)` answered
                    2 (searching from the length byte) and
                    `Pos('el', arr[1].f)` answered 0, both silently.

                    Cannot fail in the DEFAULT mode: there a frozen operand IS
                    tyString, so the narrow test and the predicate agree.

                    FIVE SITES in this file, all the same question -- ordered
                    args and their deferrability test above, this one, the
                    constructor path, and the method/indirect path. Widen them
                    together or the one left behind is the arm that stays broken.
                    bug-a-i386-copy-and-pos-segfault-under-the-byte-prefix-mode }
                  if TypeIsFrozenString(IntToTypeKind(IRTk[argNode])) then
                    EmitAnsiStrFromInlineStringOf(IRA[argNode])
                  else if IntToTypeKind(IRTk[argNode]) = tyChar then
                  begin
                    if not EmitStaticCharHandle(IRA[argNode]) then
                    begin
                      EmitAsmX64([
                        'push rax',                            { (char code) }
                        'mov rsi, rsp',
                        'mov rdi, 1']);
                      IREmitCodeCall(AnsiStrFromLiteralAddr);
                      EmitAsmX64(['pop rcx']); { (restore stack) }
                    end;
                  end;
                end;
              end;
              if not (skipLastArg and (IRB[argNode] = -1)) then
                EmitAsmX64(['push rax']); { (last arg stays in rax at -O3) }
              argNode := IRB[argNode];
              Inc(i);
            end;
            nArgs := i;   { args actually pushed (== ParamCount unless variadic) }
            end;
            { A variadic callee receives MORE args than declared params; pop all
              of them (up to 6) into SysV registers so its register-save prologue
              captures every variadic arg. nArgs == ParamCount for every
              non-variadic call, so Pascal / non-variadic codegen is unchanged. }
            if (procIdx >= 0) and ProcVariadic[procIdx] then
            begin
              vaPopN := nArgs; if vaPopN > 6 then vaPopN := 6;
              for i := vaPopN - 1 downto 0 do
                case i of
                  0: EmitAsmX64(['pop rdi']);
                  1: EmitAsmX64(['pop rsi']);
                  2: EmitAsmX64(['pop rdx']);
                  3: EmitAsmX64(['pop rcx']);
                  4: begin EmitAsmX64(['pop r8']); end;
                  5: begin EmitAsmX64(['pop r9']); end;
                end;
            end
            { More than 6 params: all-stack internal convention — leave the
              left-to-right pushes in place for the callee (which reads
              [rbp+16+(n-1-i)*8]) and clean up after the call. The register
              pop loop below has no case arm past r9, so it used to pop the
              wrong (topmost) args into the registers and leak the rest
              (bug-many-param-call-corruption). }
            else if (not skipAllArgs) and (Procs[procIdx].ParamCount <= 6) then
            begin
              if skipLastArg then
                case Procs[procIdx].ParamCount - 1 of
                  0: begin EmitAsmX64(['mov rdi, rax']); end;
                  1: begin EmitAsmX64(['mov rsi, rax']); end;
                  2: begin EmitAsmX64(['mov rdx, rax']); end;
                  3: begin EmitAsmX64(['mov rcx, rax']); end;
                  4: begin EmitAsmX64(['mov r8, rax']); end;
                  5: begin EmitAsmX64(['mov r9, rax']); end;
                end;
              for i := Procs[procIdx].ParamCount - 1 - Ord(skipLastArg) downto 0 do
                case i of
                  0: EmitAsmX64(['pop rdi']);
                  1: EmitAsmX64(['pop rsi']);
                  2: EmitAsmX64(['pop rdx']);
                  3: EmitAsmX64(['pop rcx']);
                  4: begin EmitAsmX64(['pop r8']); end;
                  5: begin EmitAsmX64(['pop r9']); end;
                end;
            end;
            if ABIRetViaHiddenDestProc(procIdx) then
            begin
              IREmitNode(IRC[node]);                   { rax = hidden destination }
              EmitAsmX64(['mov r10, rax']);
            end;
            pVarFastOp := X64VarFloatArithOp(procIdx);
            pVarFastDone := -1;
            if pVarFastOp <> 0 then
            begin
              { NilPy variant arithmetic, float with float, INLINE: rdi = &a,
                rsi = &b, r10 = the hidden destination. The helper's own first
                test is exactly this one (PyVarNumFast), so the inline arm
                gives the same answer for the same tags -- it only skips two
                calls, which were most of the cost of `x * 0.5` on a variant
                (lekkerzeilen's vector math is all of this shape). Any other
                tag pair, ints included (they need the overflow test), takes
                the call. Patched, not hand-counted. }
              EmitAsmX64(['cmp qword [rdi], 3']);
              AsmScopeBegin;
              EmitAsmX64(['jnz short int']);    { jne int arm (or slow) }
              EmitAsmX64(['cmp qword [rsi], 3']);
              EmitAsmX64(['jnz short slow2']);
              pVarSlow3 := -1;
              if pVarFastOp = $5E then
              begin
                { true division: a zero (or NaN) divisor takes the call, which
                  raises ZeroDivisionError / answers as it always did }
                EmitAsmX64(['xorpd xmm1, xmm1']);
                EmitAsmX64(['ucomisd xmm1, [rsi+8]']);
                EmitB($74); pVarSlow3 := CodeLen; EmitB(0);               { je slow (also unordered) }
              end;
              EmitAsmX64(['movsd xmm0, [rdi+8]']);
              EmitB($F2); EmitB($0F); EmitB(pVarFastOp); EmitB($46); EmitB($08); { addsd/subsd/mulsd/divsd xmm0, [rsi+8] }
              EmitAsmX64(['mov qword [r10], 3']);
              EmitAsmX64(['movsd [r10+8], xmm0']);
              EmitAsmX64(['mov rax, r10']);
              EmitB($EB); pVarFastDone := CodeLen; EmitB(0); { jmp done }
              EmitAsmX64(['int:']);
              { ...and INT with INT for `+ - *`: both tags 1..2 (VT_INT,
                VT_INT64), the op with the CPU's own overflow flag -- which is
                PyVarNumFast's overflow answer for all three, Low(Int64) * -1
                included -- and a VT_INT64 result, as the helper writes. An
                overflow (it promotes), a bool or any other tag takes the
                call. True division of ints is a float and always calls. }
              pVarIntDone := -1;
              if pVarFastOp <> $5E then
              begin
                EmitAsmX64([
                  'mov rax, [rdi]',
                  'dec rax',
                  'cmp rax, 1']);
                EmitAsmX64(['ja short slow']);
                EmitAsmX64([
                  'mov rax, [rsi]',
                  'dec rax',
                  'cmp rax, 1']);
                EmitAsmX64(['ja short slow']);
                EmitAsmX64(['mov rax, [rdi+8]']);
                if pVarFastOp = $58 then
                begin
                  EmitAsmX64(['add rax, [rsi+8]']);
                end
                else if pVarFastOp = $5C then
                begin
                  EmitAsmX64(['sub rax, [rsi+8]']);
                end
                else
                begin
                  EmitAsmX64(['imul rax, [rsi+8]']);
                end;
                EmitAsmX64(['jo short slow']);
                EmitAsmX64(['mov qword [r10], 2']);
                EmitAsmX64(['mov [r10+8], rax']);
                EmitAsmX64(['mov rax, r10']);
                EmitB($EB); pVarIntDone := CodeLen; EmitB(0);  { jmp done }
                EmitAsmX64(['slow:']);
              end;
              EmitAsmX64(['slow2:']);
              AsmScopeEnd;
              if pVarSlow3 >= 0 then PatchRel8(pVarSlow3);
            end
            else
              pVarIntDone := -1;
            if (Length(Procs[procIdx].Name) = 13) and (Procs[procIdx].Name = 'pyvar_getitem') and
               ABIRetViaHiddenDestProc(procIdx) and (Procs[procIdx].ParamCount = 2) then
              pVarFastDone := EmitVarGetItemInline;
            if pVarFastDone < 0 then
              pVarFastDone := EmitListAtInline(procIdx);
            if (pVarFastDone < 0) and (X64PromoInlineKind(procIdx) > 0) then
              pVarFastDone := EmitPromoInline(X64PromoInlineKind(procIdx));
            pVarCmpOp := X64VarFloatCmpOp(procIdx);
            if pVarCmpOp <> 0 then
            begin
              { ...and the ordering helpers the same way: rdi = &a, rsi = &b,
                a Boolean back in eax. PyVarCmpFast's float arm, inline. }
              EmitAsmX64(['cmp qword [rdi], 3']);
              AsmScopeBegin;
              EmitAsmX64(['jnz short slow']);
              EmitAsmX64(['cmp qword [rsi], 3']);
              EmitAsmX64(['jnz short slow2']);
              if pVarCmpOp > 0 then
              begin
                EmitAsmX64([
                  'movsd xmm0, [rdi+8]',
                  'ucomisd xmm0, [rsi+8]']);
              end
              else
              begin
                EmitAsmX64([
                  'movsd xmm0, [rsi+8]',
                  'ucomisd xmm0, [rdi+8]']);
              end;
              EmitB($0F); EmitB(Byte(Abs(pVarCmpOp))); EmitB($C0);   { seta/setae al }
              EmitAsmX64(['movzx eax, al']);
              EmitB($EB); pVarFastDone := CodeLen; EmitB(0);         { jmp done }
              EmitAsmX64(['slow:']);
              { ...and INT with INT (tags 1..2 both sides): a signed compare of
                the payloads, as PyVarCmpFast's int arm answers. Bools, mixed
                operands and everything else call the helper. }
              EmitAsmX64([
                'mov rax, [rdi]',
                'dec rax',
                'cmp rax, 1']);
              EmitAsmX64(['ja short slow2']);
              EmitAsmX64([
                'mov rax, [rsi]',
                'dec rax',
                'cmp rax, 1']);
              EmitAsmX64(['ja short slow2']);
              EmitAsmX64([
                'mov rax, [rdi+8]',
                'cmp rax, [rsi+8]']);
              EmitB($0F);
              if pVarCmpOp = $97 then EmitB($9F)          { a > b:  setg }
              else if pVarCmpOp = $93 then EmitB($9D)     { a >= b: setge }
              else if pVarCmpOp = -$97 then EmitB($9C)    { a < b:  setl }
              else EmitB($9E);                            { a <= b: setle }
              EmitB($C0);
              EmitAsmX64(['movzx eax, al']);
              EmitB($EB); pVarIntDone := CodeLen; EmitB(0);  { jmp done }
              EmitAsmX64(['slow2:']);
              AsmScopeEnd;
            end;
            EmitCallProc(procIdx);   { PXXObjRetain/Release: EmitCallProc routes them through the blob }
            if pVarFastDone >= 0 then PatchRel8(pVarFastDone);
            if pVarIntDone >= 0 then PatchRel8(pVarIntDone);
            if (procIdx >= 0) and ProcVariadic[procIdx] then
            begin
              if nArgs > 6 then
              begin
                EmitB($48); EmitB($81); EmitB($C4);   { add rsp, (nArgs-6)*8 }
                EmitI32((nArgs - 6) * 8);
                X64DepthAdd(-(nArgs - 6) * 8);
              end;
            end
            else if Procs[procIdx].ParamCount > 6 then
            begin
              EmitB($48); EmitB($81); EmitB($C4);     { add rsp, n*8 }
              EmitI32(Procs[procIdx].ParamCount * 8);
              X64DepthAdd(-Procs[procIdx].ParamCount * 8);
            end;
          end;
        end
        else if procIdx = -Ord(tkGetMem) then
        begin
          { GetMem or class instantiation. Evaluate size -> rax, then Alloc.

            THE SIZE IS EVALUATED BEFORE THE LOCK, not inside it. It used to be
            inside, which bought nothing (the argument is a pure value as far as
            the heap is concerned) and cost two things: the critical section
            spanned an arbitrary expression, and an argument that itself
            allocated would re-enter a non-reentrant lock and hang. The
            magazine fast path also needs the size in hand before deciding
            whether a lock is needed at all. EmitAcquireHeapLock preserves rax
            (it pushes and pops it around the spin), so the value survives. }
          argNode := IRB[node]; { size arg }
          IREmitNode(IRA[argNode]); { size -> rax }
          pMagDone := -1;
          if HeapMagazineEnabled then EmitHeapMagAllocTry(pMagDone);
          EmitAcquireHeapLock;
          EmitHeapAllocLocked;      { rax = payload pointer }
          EmitReleaseHeapLock;
          if pMagDone >= 0 then Patch32(pMagDone, CodeLen - (pMagDone + 4));

          { Put instance pointer in rdi }
          EmitAsmX64(['mov rdi, rax']);
          
          { Initialize VMT pointer at offset 0 }
          classIdx := IRC[node];
          if classIdx >= REC_UCLASS_BASE then
          begin
            EmitAsmX64(['mov rax, @data', UClsVMTOffset[classIdx - REC_UCLASS_BASE]]); { mov rax, VMT_addr }
            EmitAsmX64(['mov [rdi], rax']);
            
            { Find constructor 'Create' of this class }
            cpi := IRResolveCtorProc(node, classIdx);
            if cpi >= 0 then
            begin
              
              { Push Self first }
              EmitAsmX64(['push rdi']);
              
              { Push explicit constructor arguments. Param 0 is the implicit
                Self, so explicit args map to constructor params 1,2,... A frozen
                tyString / tyChar literal passed to a tyAnsiString param must be
                converted to a managed string the same way the normal internal
                call path does (lines below); the bespoke push loop used to omit
                this, so a base ctor invoked directly received a raw frozen
                pointer and read garbage (bug-ctor-managed-string-arg). }
              argNode := IRB[node]; { size arg }
              argNode := IRB[argNode]; { first explicit constructor arg }
              i := 1;
              while argNode <> -1 do
              begin
                IREmitNode(IRA[argNode]); { evaluates arg -> rax }
                if (i < Procs[cpi].ParamCount) and
                   (Procs[cpi].Params[i].TypeKind = tyAnsiString) then
                begin
                  { TypeIsFrozenString -- see the ordered-args note above. }
                  if TypeIsFrozenString(IntToTypeKind(IRTk[argNode])) then
                    EmitAnsiStrFromInlineStringOf(IRA[argNode])
                  else if IntToTypeKind(IRTk[argNode]) = tyChar then
                  begin
                    if not EmitStaticCharHandle(IRA[argNode]) then
                    begin
                      EmitAsmX64([
                        'push rax',                            { (char code) }
                        'mov rsi, rsp',
                        'mov rdi, 1']);
                      IREmitCodeCall(AnsiStrFromLiteralAddr);
                      EmitAsmX64(['pop rcx']); { (restore stack) }
                    end;
                  end;
                end;
                EmitAsmX64(['push rax']);
                argNode := IRB[argNode];
                Inc(i);
              end;
              
              { Pop args into SysV ABI registers. More than 6 params: leave
                the pushes in place (all-stack convention; Self was pushed
                first = leftmost) and clean up after the call. }
              if Procs[cpi].ParamCount <= 6 then
                for i := Procs[cpi].ParamCount-1 downto 0 do
                  case i of
                    0: EmitAsmX64(['pop rdi']);
                    1: EmitAsmX64(['pop rsi']);
                    2: EmitAsmX64(['pop rdx']);
                    3: EmitAsmX64(['pop rcx']);
                    4: begin EmitAsmX64(['pop r8']); end;
                    5: begin EmitAsmX64(['pop r9']); end;
                  end;

              if Procs[cpi].ParamCount > 6 then
              begin
                { Self (param 0, deepest slot) doubles as the saved result:
                  the callee only reads the arg slots, so it is still intact
                  after the call. }
                EmitCallProc(cpi);
                EmitB($48); EmitB($8B); EmitB($84); EmitB($24); { mov rax, [rsp+disp] }
                EmitI32((Procs[cpi].ParamCount - 1) * 8);
                EmitB($48); EmitB($81); EmitB($C4);             { add rsp, n*8 }
                EmitI32(Procs[cpi].ParamCount * 8);
                X64DepthAdd(-Procs[cpi].ParamCount * 8);
              end
              else
              begin
                { Save Self across the call and return it as the constructor's
                  result (rax). Without this rax holds the constructor body's
                  garbage return, so `obj := T.Create` stores a bad pointer and a
                  later virtual call dereferences a wild VMT. rdi (= Self, arg0) is
                  unchanged by the push, so the callee still receives it. }
                EmitAsmX64(['push rdi']);
                EmitCallProc(cpi);
                EmitAsmX64(['pop rax']);
              end;
            end
            else
            begin
              { No constructor defined, just return the instance pointer in rax }
              EmitAsmX64(['mov rax, rdi']);
            end;
          end
          else
          begin
            { Plain GetMem: return the payload pointer in rax }
            EmitAsmX64(['mov rax, rdi']);
          end;
        end
        else if procIdx = -Ord(tkFreeMem) then
        begin
          { FreeMem(p): hand the payload back to the pure-Pascal allocator's
            Free, matching GetMem -> Alloc. nil is ignored inside Free. (Was a
            direct push onto the compiler's own BSS_FREE_LIST, which mismatched
            the mmap pool that Alloc now serves.) }
          { Pointer evaluated before the lock, for the reasons the GetMem site
            above gives. }
          argNode := IRB[node]; { pointer arg }
          IREmitNode(IRA[argNode]); { p -> rax }
          pMagDone := -1;
          if HeapMagazineEnabled then EmitHeapMagFreeTry(pMagDone);
          EmitAcquireHeapLock;
          EmitHeapFreeLocked;       { Free(rax) }
          EmitReleaseHeapLock;
          if pMagDone >= 0 then Patch32(pMagDone, CodeLen - (pMagDone + 4));
        end
        else if procIdx = -103 then
        begin
          { ReallocMem(oldp, newsize) }
          EmitAcquireHeapLock;
          EmitAsmX64(['push rbx']);
          argNode := IRB[node];           { arg0 = oldp }
          IREmitNode(IRA[argNode]);       { rax = oldp }
          EmitAsmX64(['push rax']); { (oldp) }
          argNode := IRB[argNode];        { arg1 = newsize }
          IREmitNode(IRA[argNode]);       { rax = newsize }

          EmitAsmX64([
            'mov rsi, rax',                        { (newsize) }
            'pop rdi',                             { (oldp) }
            'mov rdx, 8']);                     { (align) }

          procIdx := FindProc('PXXRealloc');
          if procIdx < 0 then Error('compiler error: Realloc helper not found in builtin unit');
          EmitCallProc(procIdx);                               { rax = new pointer }

          EmitAsmX64(['pop rbx']);
          EmitReleaseHeapLock;
        end
        else
        begin
          { Special/built-in calls }
          specialId := -procIdx;
          if specialId = Ord(tkLength) then
          begin
            arg1Node := IRB[node];
            val1Node := IRA[arg1Node];
            { An `array of AnsiString` param/var carries the ELEMENT type in the
              sym's TypeKind, so a bare string-type test routes it to the string
              branch — which reads Length(a[0]) instead of the element count
              (bug-open-array-param-length-high-zero). An IR_LEA of an ARRAY sym
              is never a plain managed string; send it to the array branch below. }
            if ((IntToTypeKind(IRTk[val1Node]) = tyAnsiString) or
               ((IRKind[val1Node] = IR_LEA) and (Syms[IRA[val1Node]].TypeKind = tyAnsiString))) and
               not ((IRKind[val1Node] = IR_LEA) and Syms[IRA[val1Node]].IsArray) then
             begin
               IREmitNode(val1Node);                          { rax = data ptr (or 0) }
               if (IRKind[val1Node] = IR_LEA) and
                  (Syms[IRA[val1Node]].Kind = skParam) and Syms[IRA[val1Node]].IsRef then
                 { by-ref managed string: IR_LEA yields the forwarded slot address
                   (&handle); deref once to reach the handle before reading [-8]. }
                 begin EmitAsmX64(['mov rax, [rax]']); end;
               if (IRKind[val1Node] = IR_FIELD) or (IRKind[val1Node] = IR_INDEX) then
                 { Managed string field or array element: yields the address of the
                   handle slot; deref once to reach the handle. }
                 begin EmitAsmX64(['mov rax, [rax]']); end;
               EmitAsmX64(['test rax, rax']);
               AsmScopeBegin;
               EmitAsmX64(['jz short done']);
               EmitAsmX64(['mov rax, [rax-8]']);
               EmitAsmX64(['done:']);
               AsmScopeEnd;
             end
             else if (IRKind[val1Node] = IR_LEA) and Syms[IRA[val1Node]].IsArray
                and ((Syms[IRA[val1Node]].ArrLen = -1) or
                     (Syms[IRA[val1Node]].Kind = skParam)) then
             begin
               { Dynamic-array variable (ArrLen=-1) or an `array of T` parameter.
                 In both cases the slot holds the heap data pointer whose header
                 word at [P-8] is the element count. }
               IREmitNode(val1Node);                          { rax = data ptr (or 0) }
               EmitAsmX64(['test rax, rax']);
               AsmScopeBegin;
               EmitAsmX64(['jz short done']);     { jz done (rax already 0) }
               EmitAsmX64(['mov rax, [rax-8]']);
               EmitAsmX64(['done:']);
               AsmScopeEnd;
             end
             else if ((IRKind[val1Node] = IR_INDEX) or (IRKind[val1Node] = IR_FIELD)) and
                     (IntToTypeKind(IRTk[val1Node]) = tyPointer) then
             begin
               { Length of a dynamic-array handle held in a slot: a nested
                 sub-array element (IR_INDEX) or a record/class field (IR_FIELD).
                 val1Node is the ADDRESS of the handle slot; load the handle,
                 then read its header length word. }
               IREmitNode(val1Node);                          { rax = &handle }
               EmitAsmX64(['mov rax, [rax]']); { = data ptr }
               EmitAsmX64(['test rax, rax']);
               AsmScopeBegin;
               EmitAsmX64(['jz short done']);
               EmitAsmX64(['mov rax, [rax-8]']);
               EmitAsmX64(['done:']);
               AsmScopeEnd;
             end
            else
            begin
              { FROZEN INLINE STRING: the length is the prefix at [addr], and its
                WIDTH follows the kind -- 8 bytes for tyString/tyFixedString, one
                zero-extended byte for tyShortString. }
              IREmitNode(val1Node); { evaluates address -> rax }
              if FrozenStrPrefixSize(IRFrozenKindOfAddr(val1Node)) = 1 then
                begin EmitAsmX64(['movzx rax, byte [rax]']); end
              else
                begin EmitAsmX64(['mov rax, [rax]']); end;
            end;
          end
          else if specialId = 210 then
          begin
            { Eof (standard input), no args -> Boolean in rax. The portable
              builtin, exactly as the other five backends call it -- it shares
              the pushback byte with PXXReadLine, and sharing that state is the
              whole reason there is one reader. movzx because a Pascal Boolean
              result is one byte and every consumer here tests the full
              register; the deleted asm zeroed rax by construction. }
            procIdx := FindProc('PXXStdinEof');
            if procIdx < 0 then Error('compiler error: PXXStdinEof not found in builtin unit');
            EmitCallProc(procIdx);
            EmitAsmX64(['movzx rax, al']);
          end
          else if (specialId = Ord(tkOrd)) or (specialId = Ord(tkChr)) or
                  (specialId = Ord(tkInteger_T)) or (specialId = Ord(tkLongWord_T)) or
                  (specialId = Ord(tkChar_T)) or (specialId = Ord(tkBoolean_T)) or
                  (specialId = Ord(tkString_T)) then
          begin
            arg1Node := IRB[node];
            IREmitNode(IRA[arg1Node]);
          end
          else if specialId = 200 then
          begin
            { int(x): float/Variant -> integer }
            arg1Node := IRB[node];
            val1Node := IRA[arg1Node];
            IREmitNode(val1Node); { evaluates arg -> rax }
            if TypeIsFloat(IntToTypeKind(IRTk[val1Node])) then
            begin
              EmitAsmX64([
                'movq xmm0, rax',
                'cvttsd2si rax, xmm0']);
            end
            else if IntToTypeKind(IRTk[val1Node]) = tyVariant then
            begin
              EmitAsmX64([
                'push rbx',
                'mov rbx, rax',
                'mov rax, [rbx]',                      { ; tag }
                'cmp rax, %', VT_DOUBLE]);
              AsmScopeBegin;
              EmitAsmX64(['jnz short not_double']);
              EmitAsmX64(['mov rax, [rbx+8]']); { payload }
              EmitAsmX64([
                'movq xmm0, rax',
                'cvttsd2si rax, xmm0']);
              EmitAsmX64(['jmp short done']);
              { .not_double: }
              EmitAsmX64(['not_double:']);
              EmitAsmX64(['mov rax, [rbx+8]']); { payload }
              { .done: }
              EmitAsmX64(['done:']);
              AsmScopeEnd;
              EmitAsmX64(['pop rbx']);
            end;
          end
          else if (specialId = 203) or (specialId = 204) or
                  (specialId = 205) or (specialId = 206) then
          begin
            { Float intrinsics: 203 Trunc(->Int64,toward zero), 204 Round(->Int64,
              nearest-even), 205 Frac(->Double), 206 Int(->Double, integer part). }
            arg1Node := IRB[node];
            val1Node := IRA[arg1Node];
            IREmitNode(val1Node);                                        { arg -> rax }
            if IntToTypeKind(IRTk[val1Node]) = tyVariant then
            begin
              { A VARIANT operand: rax holds the 16-byte slot's ADDRESS, not a
                number, and the float path below converted that address —
                `round(r * 255)` on an inferred parameter printed a stack
                address. Unbox to the double bits first (an int-tagged payload
                is already the integer part, so it converts the same way the
                integer branch below would). Same sequence int() (200) uses. }
              EmitAsmX64([
                'push rbx',
                'mov rbx, rax',
                'mov rax, [rbx]',                      { ; tag }
                'cmp rax, %', VT_DOUBLE]);
              AsmScopeBegin;
              EmitAsmX64(['jnz short not_double']);
              EmitAsmX64(['mov rax, [rbx+8]']); { payload }
              EmitAsmX64(['jmp short done']);
              { .not_double: an integer payload -> its double bits }
              EmitAsmX64(['not_double:']);
              EmitAsmX64(['mov rax, [rbx+8]']);
              EmitAsmX64([
                'cvtsi2sd xmm0, rax',
                'movq rax, xmm0']);
              { .done: }
              EmitAsmX64(['done:']);
              AsmScopeEnd;
              EmitAsmX64(['pop rbx']);
            end;
            if TypeIsFloat(IntToTypeKind(IRTk[val1Node])) or
               (IntToTypeKind(IRTk[val1Node]) = tyVariant) then
            begin
              EmitAsmX64(['movq xmm0, rax']);
              if specialId = 203 then
              begin
                EmitAsmX64(['cvttsd2si rax, xmm0']);
                EmitF2ISaturateX64;
              end
              else if specialId = 204 then
              begin
                EmitAsmX64(['cvtsd2si rax, xmm0']);
                EmitF2ISaturateX64;
              end
              else if specialId = 206 then
              begin
                EmitTruncToIntegralX64;                                               { rax = Int(x) bits }
              end
              else
              begin   { 205 Frac = x - Int(x), both in the float domain }
                EmitAsmX64(['push rax']); { (x bits) }
                EmitTruncToIntegralX64;                                               { rax = Int(x) bits }
                EmitAsmX64([
                  'movq xmm1, rax',
                  'pop rax',                             { (x) }
                  'movq xmm0, rax',
                  'subsd xmm0, xmm1',
                  'movq rax, xmm0']);
              end;
            end
            else
            begin   { integer argument }
              if TypeIsInt128(IntToTypeKind(IRTk[val1Node])) then
                Error('__int128: conversion to a floating type is not supported yet (feature-c-int128-and-attribute-mode)');
              if specialId = 205 then
              begin EmitAsmX64(['xor rax,rax']); end { (Frac(int)=0) }
              else if specialId = 206 then
              begin
                { cvtsi2sd is SIGNED and x86-64 has no unsigned 64->double, so a
                  QWord above 2^63 converted negative: `(double)18446744073709551615ULL`
                  was -1 (bug-c-int64-to-double-cast-truncates-on-32bit — the
                  x86-64 corner the ticket's 2^53-1 case could not reach). Halve
                  the odd-bit-preserving way, convert, double back — the standard
                  sequence, exact for every input. }
                if IntToTypeKind(IRTk[val1Node]) = tyUInt64 then
                begin
                  EmitAsmX64(['test rax, rax']);
                  AsmScopeBegin;
                  EmitAsmX64(['js short neg']);
                  EmitAsmX64(['cvtsi2sd xmm0, rax']);
                  EmitAsmX64(['jmp short done']);
                  EmitAsmX64(['neg:']);         { .neg: }
                  EmitAsmX64([
                    'mov rcx, rax',
                    'shr rax, 1',
                    'and ecx, 1',                          { (keep the odd bit) }
                    'or rax, rcx',
                    'cvtsi2sd xmm0, rax',
                    'addsd xmm0, xmm0']);
                  EmitAsmX64(['done:']);       { .done: }
                  AsmScopeEnd;
                end
                else
                  begin EmitAsmX64(['cvtsi2sd xmm0, rax']); end;
                EmitAsmX64(['movq rax, xmm0']); { (Int(int) as double) }
              end;
              { 203/204 Trunc/Round of an integer: rax already holds it }
            end;
          end
          else if specialId = Ord(tkArgCount) then
          begin
            EmitAsmX64(['mov rax, [@glob]', BSS_INITIAL_RSP]);
            EmitAsmX64(['mov rax, qword [rax]']);
            EmitAsmX64(['dec rax']);
          end
          else if specialId = 100 then
          begin
            arg1Node := IRB[node];
            arg2Node := IRB[arg1Node];
            val1Node := IRA[arg1Node];
            val2Node := IRA[arg2Node];
            if (IRKind[val1Node] = IR_LEA) and (IRKind[val2Node] = IR_LEA) then
              EmitLoadFile(IRA[val1Node], IRA[val2Node])
            else if (IRKind[val2Node] = IR_LOAD_SYM) and
                    (Syms[IRA[val2Node]].TypeKind = tyAnsiString) then
              EmitLoadFileManaged(IRA[val1Node], IRA[val2Node])
            else if (IRKind[val2Node] = IR_LOAD_MEM) and
                    ((IRKind[IRA[val2Node]] = IR_INDEX) or
                     (IRKind[IRA[val2Node]] = IR_FIELD)) then
              { An array element or a record field. The destination arrives
                wrapped in an IR_LOAD_MEM because the frontend lowers this
                argument as a VALUE expression — a plain variable arrives as
                IR_LOAD_SYM for the same reason, which is why the arm above
                tests that rather than IR_LEA. Reach through the load to the
                IR_INDEX/IR_FIELD underneath, which is the slot ADDRESS, and
                publish to it. }
              EmitLoadFileManagedAt(IRA[val1Node], IRA[val2Node])
            else
              Error('LoadFile expects a string variable, array element or field '
                    + 'in IR codegen');
          end
          else if specialId = 101 then
          begin
            arg1Node := IRB[node];
            arg2Node := IRB[arg1Node];
            val1Node := IRA[arg1Node];
            if IRLeaOfFrozenVar(val1Node) then
            begin
              IREmitNode(IRA[arg2Node]);
              EmitStoreStrLen(IRA[val1Node]);
            end
            else if IRNodeIsFrozenStrAddr(val1Node) then
            begin
              { THE NON-SYMBOL SHAPES. A record field, an array element and a `p^`
              deref all arrive as an address node whose VALUE is the buffer, so
              the address needs no symbol at all -- only the prefix WIDTH does,
              and IRFrozenKindOfAddr answers that from the node. wasm32 has
              always done it this way (WasmStrTypeOf + a plain value emit) and
              compiles and RUNS all three shapes today; the managed AnsiString
              path does too, through IR_SETLEN_STR. This arm is the frozen half
              catching up with both, not new machinery.
              bug-a-setlength-is-refused-for-any-frozen-string-that-is-not-a-plain-symbol }
              IREmitNode(val1Node);            { rax = buffer address }
              EmitAsmX64(['push rax']);
              IREmitNode(IRA[arg2Node]);       { rax = new length }
              EmitAsmX64(['pop rcx']); { = buffer address }
              EmitStoreStrLenAt(IRFrozenKindOfAddr(val1Node));
            end
            else
              { NAMES THE SHAPE IT REFUSED, because the bare sentence did not.
                Three different candidate fixes for
                bug-p-setlength-over-a-string-cast-of-a-pointer-slot-has-no-lowering
                produced this message byte for byte, so it discriminated nothing
                and each attempt had to be reasoned about instead of read. With
                the shape in it the answer was immediate: `load_sym, tk=17` --
                the pointer's VALUE, correctly lowered, carrying no evidence
                that it addressed a string. A refusal that names the position
                and never the reason is the same defect this session met in the
                parser's `class method not found`. }
              Error('SetLength expects a string variable in IR codegen'
                    + ' (target node is ' + IROpName(IRKind[val1Node])
                    + ', tk=' + AIntToStr(IRTk[val1Node]) + ')');
          end
          else if specialId = 102 then
          begin
            { Scalar dynamic-array SetLength. The allocator payload contains
              [refcount:8][length:8][data...]. Allocate-copy-free so growing
              and shrinking preserve min(old,new) elements. }
            arg1Node := IRB[node];
            arg2Node := IRB[arg1Node];
            val1Node := IRA[arg1Node];
            if (IRKind[val1Node] <> IR_LEA) and
               not ((IRKind[val1Node] = IR_LOAD_SYM) and
                    (Syms[IRA[val1Node]].TypeKind = tyAnsiString)) then
              Error('SetLength expects an array variable in IR codegen');
            symIdx := IRA[val1Node];
            if (IntToTypeKind(SymTR[symIdx].ElemTk) = tyString) and
               (Syms[symIdx].TypeKind <> tyAnsiString) then
              Error('SetLength: dynamic array of record/string not yet supported');
            elemSize := TypeStorageSize(IntToTypeKind(SymTR[symIdx].ElemTk), SymTR[symIdx].ElemRec);
            { string[N]: prefix and N, as the index path strides. Its kind alone
              answered 8 bytes, and the last elements ran past the block.
              bug-a-setlength-of-an-array-of-string-n-allocates-8-bytes-per-element }
            if TypeIsFrozenString(IntToTypeKind(SymTR[symIdx].ElemTk)) and (SymStrCap[symIdx] > 0) then
              elemSize := FrozenStrSlotSize(IntToTypeKind(SymTR[symIdx].ElemTk), SymStrCap[symIdx]);
            { fixed-array ROW element (`array of T`): stride = whole row }
            if SymDynElemRowLen[symIdx] > 0 then
              elemSize := elemSize * SymDynElemRowLen[symIdx];
            if (Syms[symIdx].TypeKind = tyAnsiString) and not Syms[symIdx].IsArray then
              elemSize := 1;

            IREmitNode(IRA[arg2Node]);      { rax = n }
            EmitAsmX64(['push rax']); { push n }
            EmitAcquireHeapLock;
            if Syms[symIdx].Kind = skGlobal then
              begin EmitAsmX64(['mov rsi, [@glob]', Syms[symIdx].Offset]); end
            else if (Syms[symIdx].Kind = skParam) and Syms[symIdx].IsRef then
              begin
                { by-ref (var/out) param: the slot holds the ADDRESS of the
                  caller's handle/data-pointer slot; deref to reach the old data
                  pointer, and (below) publish the new one into the caller's slot. }
                EmitAsmX64(['mov rsi, [rbp+%]', Syms[symIdx].Offset]); { = caller slot addr }
                EmitAsmX64(['mov rsi, [rsi]']); { = old data ptr }
              end
            else
              begin EmitAsmX64(['mov rsi, qword [rbp+%]', Syms[symIdx].Offset]); end;
            EmitAsmX64(['push rsi']); { push old data pointer }
            { NilPy managed string: SetLength(s, 0) must publish a REAL
              zero-length block, not nil, so `is None` can tell None from ""
              (bug-nilpy-empty-str-and-none-are-the-same-value). This is the
              THIRD collapse site and the only one that is not in builtinheap:
              x86-64 alone inlines the symbol-target resize instead of calling
              PXXStrSetLen (every other backend routes IR_SETLEN_STR through
              the helper), so the two {$ifdef PXX_NILPY_STR} arms there do not
              reach it. pylib's `SetLength(Result, outLen)` in pystr_replace_n
              and pystr_join is exactly this shape, which is why those two were
              the last rows still answering `is None` True.
              Dynamic arrays are NOT affected: an empty dynarray stays nil. }
            slNoStrZero := isNilPy and (Syms[symIdx].TypeKind = tyAnsiString)
                           and not Syms[symIdx].IsArray;
            if not slNoStrZero then
            begin
              EmitAsmX64(['mov rax, [rsp+8]']); { = n }
              EmitAsmX64(['test rax, rax']);
              EmitB($0F); EmitB($84); pDynZero := CodeLen; EmitI32(0);
            end;

            { ---- GROW A UNIQUE DYNARRAY IN PLACE ----------------------------
              The sibling of the in-place ansistring resize below, and it exists
              for the same reason: allocate-copy-free makes `SetLength(a, n+1)`
              in a loop O(n^2) in copies AND leaves every intermediate block
              behind as garbage the allocator cannot hand back (the large free
              list is first-fit on `size >= request`, so a freed 2^k block can
              never serve the next 2^(k+1) request). That is what made
              feature-dynamic-compiler-tables measure BSS 246.8 MB -> 75.9 MB
              and max RSS UP ~10%: the tables shrank and their discarded
              geometric series did not.

              Taken only when ALL of: the old block exists, it is UNIQUE
              (rc = 1), the request GROWS (n >= oldLen) and the request fits the
              allocator's size word at [data-32]. Element managed-ness does NOT
              enter the test, and that is deliberate rather than an oversight:
              on the slow path every SURVIVING element is retained and then the
              whole old block is released, so a survivor nets exactly zero --
              which is what doing nothing at all also produces. Only a SHRINK
              drops elements, and a shrink is refused here.

              Zeroing the new tail is mandatory and not merely tidy: PXXAlloc's
              zero-init contract covers the bytes it was ASKED for, and the
              large first-fit path hands back an oversized block with its
              ORIGINAL size word and only `size` bytes zeroed -- so the capacity
              this path grows into is precisely the span nothing zeroed.
              feature-opt-dynarray-grows-in-place }
            slDynFast := not ((Syms[symIdx].TypeKind = tyAnsiString) and
                              not Syms[symIdx].IsArray);
            if slDynFast then
            begin
              EmitAsmX64(['mov rsi, [rsp]']); { = old data }
              EmitAsmX64(['test rsi, rsi']);
              EmitB($0F); EmitB($84); pDynFastNil := CodeLen; EmitI32(0); { jz alloc }
              EmitAsmX64(['cmp qword [rsi-16], 1']);
              EmitB($0F); EmitB($85); pDynFastShared := CodeLen; EmitI32(0); { jne alloc }
              EmitAsmX64(['mov rdx, [rsp+8]']); { = n }
              EmitAsmX64(['mov rcx, [rsi-8]']); { = old len }
              EmitAsmX64(['cmp rdx, rcx']);
              EmitB($0F); EmitB($82); pDynFastShrink := CodeLen; EmitI32(0); { jb alloc (shrink drops elements) }
              EmitAsmX64(['mov rax, rdx']);
              EmitScaleByElem(0, elemSize);                             { rax := n * elemSize }
              EmitAsmX64(['add rax, 24']); { = needed payload }
              EmitAsmX64(['cmp rax, [rsi-32]']); { = capacity }
              EmitB($0F); EmitB($87); pDynFastBig := CodeLen; EmitI32(0); { ja alloc }

              EmitScaleByElem(1, elemSize);                             { rcx := oldLen * elemSize }
              EmitAsmX64(['sub rax, 24']); { = n bytes }
              EmitAsmX64(['sub rax, rcx']); { = tail bytes }
              EmitAsmX64(['lea rdi, [rsi+rcx]']); { = old end }
              EmitAsmX64([
                'mov rcx, rax',
                'xor eax, eax']);
              EmitAsmX64(['rep stosb']);
              EmitAsmX64(['mov [rsi-8], rdx']); { = new length }
              EmitAsmX64(['pop rax']); { = data (unchanged) }
              EmitAsmX64(['pop rcx']); { = n }
              EmitB($E9); pDynFastDone := CodeLen; EmitI32(0);            { jmp release-lock }

              Patch32(pDynFastNil, CodeLen - (pDynFastNil + 4));
              Patch32(pDynFastShared, CodeLen - (pDynFastShared + 4));
              Patch32(pDynFastShrink, CodeLen - (pDynFastShrink + 4));
              Patch32(pDynFastBig, CodeLen - (pDynFastBig + 4));
              EmitAsmX64(['mov rax, [rsp+8]']); { = n }
            end;

            if (Syms[symIdx].TypeKind = tyAnsiString) and not Syms[symIdx].IsArray then
            begin
              { Managed strings use the allocator payload size at [data-32] as
                capacity. Resize unique buffers in place when the request fits;
                otherwise allocate with geometric headroom so AppendChar is
                amortized. The visible length remains n. }
              EmitAsmX64(['mov rsi, [rsp]']); { = old data }
              EmitAsmX64(['test rsi, rsi']);
              EmitB($0F); EmitB($84); pAnsiAlloc := CodeLen; EmitI32(0); { jz alloc }
              EmitAsmX64(['cmp qword [rsi-16], 1']);
              EmitB($0F); EmitB($85); pAnsiShared := CodeLen; EmitI32(0); { jne alloc }
              EmitAsmX64(['mov rax, [rsp+8]']); { = n }
              EmitAsmX64(['add rax, 25']); { = needed payload (24 header + nul) }
              EmitAsmX64(['cmp rax, [rsi-32]']); { = capacity payload (allocator's size word, pushed back by the kind qword) }
              EmitB($0F); EmitB($87); pAnsiTooSmall := CodeLen; EmitI32(0); { ja alloc }

              EmitAsmX64(['mov rcx, [rsi-8]']); { = old len }
              EmitAsmX64(['mov rdx, [rsp+8]']); { = n }
              EmitAsmX64(['cmp rdx, rcx']);
              EmitB($0F); EmitB($86); pAnsiNoZeroGrow := CodeLen; EmitI32(0); { jbe no_zero }
              EmitAsmX64(['lea rdi, [rsi+rcx]']);
              EmitAsmX64(['mov rcx, rdx']);
              EmitAsmX64(['sub rcx, [rsi-8]']);
              EmitAsmX64(['xor eax, eax']);
              EmitAsmX64(['rep stosb']);
              Patch32(pAnsiNoZeroGrow, CodeLen - (pAnsiNoZeroGrow + 4));
              EmitAsmX64(['mov rdx, [rsp+8]']); { = n }
              EmitAsmX64(['mov [rsi-8], rdx']);
              { INVALIDATE the cached ASCII answer: this branch resizes the block
                IN PLACE and the bytes between the old and new length were
                written by nobody, so whatever the meta word claimed about them
                is stale. Clearing both bits returns it to "not looked yet"
                (PXX_FLAG_ASCII_KNOWN $1000 | PXX_FLAG_ASCII $0400), so the next
                query rescans instead of trusting a claim made about different
                bytes. The alloc branch below needs no equivalent — it builds a
                fresh block through PXXHdrInit, which stamps LEGACY.

                Latent until NilPy strings stopped collapsing: `Result := ''`
                used to publish NIL, so a SetLength after it always took the
                alloc branch and got a clean header. With a real zero-length
                block the in-place branch is reachable, and pystr_repeat --
                `Result := ''; SetLength(Result, total)` -- inherited "ASCII,
                known" from when the block was EMPTY. `"é" * 3` then answered
                isascii()=True and len()=6 (bytes) instead of 3 (characters),
                because the character path keys on exactly that flag.
                regression: test_nilpy_str_ascii_cache. }
              EmitB($48); EmitB($81); EmitB($66); EmitB($E8);           { and qword [rsi-24], ... }
              EmitB($FF); EmitB($EB); EmitB($FF); EmitB($FF);           { ...NOT (ASCII_KNOWN or ASCII) }
              EmitAsmX64(['mov byte [rsi+rdx], 0']);
              EmitAsmX64(['pop rax']); { = old data }
              EmitAsmX64(['pop rcx']); { = n }
              EmitB($E9); pAnsiFastDone := CodeLen; EmitI32(0);         { jmp done/release-lock }

              Patch32(pAnsiAlloc, CodeLen - (pAnsiAlloc + 4));
              Patch32(pAnsiShared, CodeLen - (pAnsiShared + 4));
              Patch32(pAnsiTooSmall, CodeLen - (pAnsiTooSmall + 4));
              EmitAsmX64(['mov rsi, [rsp]']); { = old data }
              EmitAsmX64(['mov rax, [rsp+8]']); { = n }
              EmitAsmX64(['add rax, 25']); { = needed payload (24 header + nul) }
              EmitAsmX64(['test rsi, rsi']);
              EmitB($0F); EmitB($84); pAnsiUseNeededNil := CodeLen; EmitI32(0); { jz use needed }
              EmitAsmX64(['mov rcx, [rsi-8]']); { = old length (NOT [rsi-32] block cap: a short string that reused an oversized freed block via first-fit would otherwise double the block size each grow -> 4M,8M,16M... OOM) }
              EmitAsmX64([
                'add rcx, rcx',                        { (geometric headroom from the LENGTH, decoupled from block size) }
                'cmp rcx, rax']);
              EmitB($0F); EmitB($82); pAnsiUseNeededSmall := CodeLen; EmitI32(0); { jb use needed }
              EmitAsmX64(['mov rax, rcx']);
              EmitB($E9); pAnsiCapDone := CodeLen; EmitI32(0);          { jmp cap_done }
              Patch32(pAnsiUseNeededNil, CodeLen - (pAnsiUseNeededNil + 4));
              Patch32(pAnsiUseNeededSmall, CodeLen - (pAnsiUseNeededSmall + 4));
              EmitAsmX64(['cmp rax, 32']);
              EmitB($0F); EmitB($83); pAnsiMinDone := CodeLen; EmitI32(0); { jae cap_done }
              EmitAsmX64(['mov eax, 32']);
              Patch32(pAnsiMinDone, CodeLen - (pAnsiMinDone + 4));
              Patch32(pAnsiCapDone, CodeLen - (pAnsiCapDone + 4));
            end
            else if elemSize = 8 then
              begin EmitAsmX64(['shl rax, 3']); end
            else if elemSize > 1 then
              begin
                EmitAsmX64([
                  'mov rcx, %', elemSize,
                  'imul rax, rcx']);
              end;
            if not ((Syms[symIdx].TypeKind = tyAnsiString) and not Syms[symIdx].IsArray) then
              begin EmitAsmX64(['add rax, 24']); end; { (header: kind+rc+len) }
            if slDynFast then
            begin
              { GEOMETRIC HEADROOM, and it is what makes the in-place path above
                reachable more than once: without it every grow asks for exactly
                what it needs, the block is exactly full, and the next grow
                misses the capacity test. Allocate max(needed, 2*oldBytes + 24)
                and store the EXACT length -- Length() reads [data-8], never the
                block.

                THE DOUBLING COMES OFF THE LENGTH, NOT OFF [rsi-32]. Taking it
                off the block size compounds: the large free list is first-fit
                on `size >= request` and does NOT rewrite the size word, so a
                small array that reused an oversized freed block would double
                that block's size on every grow -- 4M, 8M, 16M, OOM. That is
                not hypothetical; it is the bug the ansistring arm below carries
                the same warning about, found there first.

                An array grown from NIL takes no headroom (oldLen = 0), so a
                one-shot `SetLength(a, big)` still allocates exactly big. }
              EmitAsmX64(['mov rsi, [rsp]']); { = old data }
              EmitAsmX64(['test rsi, rsi']);
              EmitB($0F); EmitB($84); pDynCapNil := CodeLen; EmitI32(0);  { jz cap_done }
              EmitAsmX64(['mov rcx, [rsi-8]']); { = old len }
              EmitScaleByElem(1, elemSize);                             { rcx := oldLen * elemSize }
              EmitAsmX64([
                'add rcx, rcx',
                'add rcx, 24',
                'cmp rcx, rax']);
              EmitB($0F); EmitB($82); pDynCapSmall := CodeLen; EmitI32(0); { jb cap_done }
              EmitAsmX64(['mov rax, rcx']);
              Patch32(pDynCapNil, CodeLen - (pDynCapNil + 4));
              Patch32(pDynCapSmall, CodeLen - (pDynCapSmall + 4));
            end;
            EmitHeapAllocLocked;            { rax = allocator payload / array base }
            EmitAsmX64(['mov rcx, [rsp+8]']); { = n }
            EmitAsmX64([
              'mov qword [rax], 0',               { (kind: untagged, phase 1) }
              'mov qword [rax+8], 1']);           { (refcount) }
            EmitAsmX64([
              'mov [rax+16], rcx',                   { (length) }
              'lea rdi, [rax+24]']);                 { (new data) }
            EmitAsmX64(['push rdi']); { push new data pointer }

            { NO ZERO-FILL HERE, DELIBERATELY -- the new slots are ALREADY zero.
              EmitHeapAllocLocked calls PXXAlloc, whose contract is a zeroed
              payload on every path (bin reuse and the large free list zero
              explicitly, bump is virgin mmap memory, the ESP/libc profiles get
              it from calloc), and the request just above spans the 24-byte
              header AND the data. A `rep stosb` over the data therefore zeroed
              bytes PXXAlloc had just zeroed -- and on `Copy(arr)` a THIRD time,
              because the `rep movsb` below overwrites the prefix again.

              THIS IS THE X86-64 SITE AND IT IS NOT PXXDynSetLen. That routine
              is the CROSS backends' SetLength; x86-64 lowers SetLength inline
              here and never calls it, which is why removing the redundant pass
              from PXXDynSetLen measures 1.00x on this host at every size
              (feature-opt-heap-per-thread-cache, frankA's retraction) while
              removing it HERE is worth 1.2-1.3x on the same benchmark. Same
              redundancy, two implementations, and only one of them runs.

              The in-place ansistring grow further up keeps ITS `rep stosb`:
              nothing was allocated on that path, so nothing zeroed the bytes
              between the old and the new length. Only the post-allocation fill
              is redundant. feature-opt-heap-per-thread-cache }

            EmitAsmX64(['mov rdi, [rsp]']); { = new data }
            EmitAsmX64(['mov rsi, [rsp+8]']); { = old data }
            EmitAsmX64(['test rsi, rsi']);
            EmitB($0F); EmitB($84); pDynNoOld := CodeLen; EmitI32(0);
            EmitAsmX64(['mov rcx, [rsi-8]']); { = old length }
            EmitAsmX64(['mov rdx, [rsp+16]']); { = n }
            EmitAsmX64(['cmp rcx, rdx']);
            EmitB($0F); EmitB($86); pDynKeepCopy := CodeLen; EmitI32(0); { jbe copy_size }
            EmitAsmX64(['mov rcx, rdx']);
            Patch32(pDynKeepCopy, CodeLen - (pDynKeepCopy + 4));
            if elemSize = 8 then
              begin EmitAsmX64(['shl rcx, 3']); end
            else if elemSize > 1 then
              begin
                EmitAsmX64(['mov rax, %', elemSize]);
                EmitAsmX64(['imul rcx, rax']);
              end;
            EmitAsmX64(['rep movsb']);
            Patch32(pDynNoOld, CodeLen - (pDynNoOld + 4));
            slMek := ManagedElemKindLocked(SymTR[symIdx].ElemTk, SymTR[symIdx].ElemRec);
            if Syms[symIdx].IsArray and (slMek <> 0) then
            begin
              { The copied array prefix owns its own references. }
              EmitAsmX64(['mov rdi, [rsp]']); { = new data }
              EmitAsmX64(['mov rsi, [rsp+8]']); { = old data }
              EmitAsmX64(['test rsi, rsi']);
              EmitB($0F); EmitB($84); pDynNoRetain := CodeLen; EmitI32(0);
              EmitAsmX64(['mov rcx, [rsi-8]']); { = old length }
              EmitAsmX64(['mov rdx, [rsp+16]']); { = n }
              EmitAsmX64(['cmp rcx, rdx']);
              EmitB($0F); EmitB($86); pDynKeepCopy := CodeLen; EmitI32(0);
              EmitAsmX64(['mov rcx, rdx']);
              Patch32(pDynKeepCopy, CodeLen - (pDynKeepCopy + 4));
              EmitAsmX64(['test rcx, rcx']);
              EmitB($0F); EmitB($84); pDynNoRetainCount := CodeLen; EmitI32(0);
              pDynKeepCopy := CodeLen;
              if slMek = 1 then
              begin
                EmitAsmX64(['mov rax, [rdi]']);
                EmitAnsiStrRetainLocked;
              end
              else if slMek = 4 then
              begin
                { COM interface element: _AddRef every SURVIVOR, so that the
                  blanket release of the old block below nets out to exactly the
                  elements SetLength dropped. Only reachable when the heap lock
                  is a no-op — ManagedElemKindLocked refuses kind 4 otherwise. }
                EmitAsmX64([
                  'push rcx',
                  'push rdi']);
                EmitAsmX64(['mov rsi, %', ManagedElemRef(SymTR[symIdx].ElemTk, SymTR[symIdx].ElemRec)]);
                slProcIdx := FindProc('PXXIntfAddRef');
                if slProcIdx < 0 then Error('compiler error: PXXIntfAddRef not found');
                EmitCallProc(slProcIdx);
                EmitAsmX64([
                  'pop rdi',
                  'pop rcx']);
              end
              else if (slMek = 5) or (slMek = 6) then
              begin
                { The sibling of the SetLength arm's kinds 5/6 case; see the
                  reasoning there. This site additionally had the STRIDE wrong
                  for them (below) -- latent only because the record walk it
                  emitted was inert for REC_NONE, so adding the arms without the
                  stride would have walked every other element. }
                EmitAsmX64([
                  'push rcx',
                  'push rdi']);
                slProcIdx := FindProc(PromoOrVarRetainProc(slMek));
                if slProcIdx < 0 then
                  Error('compiler error: ' + PromoOrVarRetainProc(slMek) + ' not found');
                EmitCallProc(slProcIdx);                                { arg0 = rdi }
                EmitAsmX64([
                  'pop rdi',
                  'pop rcx']);
              end
              else
              begin
                EmitAsmX64([
                  'push rcx',
                  'push rdi',
                  'mov rbx, rdi']);
                { ...and the element's interface members, for the same reason
                  the sibling SetLength arm gives: the blanket release below
                  walks them, so a survivor that was not retained is destroyed.
                  bug-a-array-of-records-with-interface-fields-leaks-the-interfaces }
                EmitManagedRecordIntfWalk(SymTR[symIdx].ElemRec, 'PXXRecordRetainIntf');
                EmitManagedRecordRetain(SymTR[symIdx].ElemRec);
                EmitAsmX64([
                  'pop rdi',
                  'pop rcx']);
              end;
              EmitB($48); EmitB($81); EmitB($C7);
              { Kinds 5/6 are NOT 8 bytes, and the width tracks the PROMO
                WIDTH rather than the target word size: TypeSlotSize says
                tyPromoInt32 = 8, tyPromoInt64 = 16, tyVariant = 16. So the old
                `else 8` was ACCIDENTALLY RIGHT for tyPromoInt32 — which is the
                shape anyone reaches for first when testing "an array of
                promotable int", and is very likely why a wrong stride sat here
                unnoticed. Test with tyPromoInt64 or Variant, where it moves.
                The width comes from ManagedElemRef (the compiler's own
                TypeSlotSize); the ALLOCATION uses TypeStorageSize, which
                defers to TypeSlotSize for every non-record kind, so the two
                agree by construction. The old `else 8` was
                harmless while the else arm emitted an inert record walk; it
                stops being harmless the moment kinds 5/6 retain anything. }
              if slMek = 3 then EmitI32(RecSize(SymTR[symIdx].ElemRec))
              else if (slMek = 5) or (slMek = 6) then
                EmitI32(ManagedElemRef(SymTR[symIdx].ElemTk, SymTR[symIdx].ElemRec))
              else EmitI32(8);                                         { add rdi, element size }
              EmitAsmX64(['dec rcx']);
              EmitB($0F); EmitB($85); EmitI32(pDynKeepCopy - (CodeLen + 4));
              Patch32(pDynNoRetainCount, CodeLen - (pDynNoRetainCount + 4));
              Patch32(pDynNoRetain, CodeLen - (pDynNoRetain + 4));
            end;
            if (Syms[symIdx].TypeKind = tyAnsiString) and not Syms[symIdx].IsArray then
            begin
              EmitAsmX64(['mov rdi, [rsp]']);
              EmitAsmX64(['mov rcx, [rsp+16]']);
              EmitAsmX64(['mov byte [rdi+rcx], 0']);
            end;

            EmitAsmX64(['pop rax']); { = new data pointer }
            EmitAsmX64(['pop rsi']); { = old data pointer }
            EmitAsmX64(['pop rcx']); { = n }
            if Syms[symIdx].Kind = skGlobal then
              begin EmitAsmX64(['mov [@glob], rax', Syms[symIdx].Offset]); end
            else if (Syms[symIdx].Kind = skParam) and Syms[symIdx].IsRef then
              begin
                EmitAsmX64(['mov rcx, [rbp+%]', Syms[symIdx].Offset]); { = caller slot addr }
                EmitAsmX64(['mov [rcx], rax']); { (new ptr -> caller slot) }
              end
            else
              begin EmitAsmX64(['mov qword [rbp+%], rax', Syms[symIdx].Offset]); end;
            EmitAsmX64(['mov rax, rsi']);
            if (Syms[symIdx].TypeKind = tyAnsiString) and not Syms[symIdx].IsArray then
              EmitAnsiStrReleaseLocked
            else
              EmitDynArrayReleaseLockedForSym(symIdx);
            EmitB($E9); pJmpDone := CodeLen; EmitI32(0);

            { SetLength(a, 0): publish nil and release the old allocation.
              Skipped entirely when the zero branch above was not emitted --
              nothing jumps here then, and the preceding `jmp done` already
              carries the fall-through. }
            if not slNoStrZero then
            begin
              Patch32(pDynZero, CodeLen - (pDynZero + 4));
              EmitAsmX64(['pop rsi']); { = old data pointer }
              EmitAsmX64(['pop rcx']); { = n }
              EmitAsmX64(['xor eax, eax']);
              if Syms[symIdx].Kind = skGlobal then
                begin EmitAsmX64(['mov [@glob], rax', Syms[symIdx].Offset]); end
              else if (Syms[symIdx].Kind = skParam) and Syms[symIdx].IsRef then
                begin
                  EmitAsmX64(['mov rcx, [rbp+%]', Syms[symIdx].Offset]); { = caller slot addr }
                  EmitAsmX64(['mov [rcx], rax']); { (nil -> caller slot) }
                end
              else
                begin EmitAsmX64(['mov qword [rbp+%], rax', Syms[symIdx].Offset]); end;
              EmitAsmX64(['mov rax, rsi']);
              if (Syms[symIdx].TypeKind = tyAnsiString) and not Syms[symIdx].IsArray then
                EmitAnsiStrReleaseLocked
              else
                EmitDynArrayReleaseLockedForSym(symIdx);
            end;   { of `if not slNoStrZero` }

            Patch32(pJmpDone, CodeLen - (pJmpDone + 4));
            if (Syms[symIdx].TypeKind = tyAnsiString) and not Syms[symIdx].IsArray then
              Patch32(pAnsiFastDone, CodeLen - (pAnsiFastDone + 4));
            if slDynFast then
              Patch32(pDynFastDone, CodeLen - (pDynFastDone + 4));
            EmitReleaseHeapLock;
          end
          else if specialId = SPECIAL_IN then
          begin
            arg1Node := IRB[node];
            IREmitNode(IRA[arg1Node]);
            EmitAsmX64(['mov rcx, rax']);

            trueCount := 0;
            argNode := IRB[arg1Node];
            while argNode <> -1 do
            begin
              itemNode := IRA[argNode];
              if IRKind[itemNode] = IR_BLOCK then
              begin
                { lo..hi of a range, read at FULL width. These used to be the
                  routine's Integer scratch `lo`/`elemSize` behind an explicit
                  Integer() cast -- and `elemSize` held a range's high bound,
                  not a size, which is why nothing about the name suggested a
                  64-bit value belonged in it. }
                setLo := IRIVal[IRA[itemNode]];
                setHi := IRIVal[IRB[itemNode]];
                CmpRcxImm(setLo);
                AsmScopeBegin;
                EmitAsmX64(['jl next']);
                CmpRcxImm(setHi);
                EmitB($0F); EmitB($8E);
                if trueCount >= 128 then Error('set expression too large');
                trueJumps[trueCount] := CodeLen; Inc(trueCount);
                EmitI32(0);
                EmitAsmX64(['next:']);
                AsmScopeEnd;
              end
              else
              begin
                setLo := IRIVal[itemNode];
                CmpRcxImm(setLo);
                EmitB($0F); EmitB($84);
                if trueCount >= 128 then Error('set expression too large');
                trueJumps[trueCount] := CodeLen; Inc(trueCount);
                EmitI32(0);
              end;
              argNode := IRB[argNode];
            end;

            MovRaxImm(0);
            AsmScopeBegin;
            EmitAsmX64(['jmp done']);
            for i := 0 to trueCount - 1 do
              Patch32(trueJumps[i], CodeLen - (trueJumps[i] + 4));
            MovRaxImm(1);
            EmitAsmX64(['done:']);
            AsmScopeEnd;
          end
          else if specialId = Ord(tkSysOpen) then
          begin
            arg1Node := IRB[node];
            arg2Node := IRB[arg1Node];
            
            val1Node := IRA[arg1Node];
            val2Node := IRA[arg2Node];
            
            if (IRKind[val1Node] = IR_LOAD_SYM) or (IRKind[val1Node] = IR_LEA) then
              symIdx := IRA[val1Node]
            else
              symIdx := -1;

            if (symIdx >= 0) and (Syms[symIdx].TypeKind = tyAnsiString) and
               not Syms[symIdx].IsArray then
              { managed string: the handle is the nul-terminated path; load it. }
              EmitLoadManagedHandleRdi(symIdx)
            else
            begin
              EmitTerminateString(symIdx);
              EmitLeaStrDataRdi(symIdx);
            end;

            IREmitNode(val2Node); { Evaluates flags -> rax }
            EmitAsmX64(['mov rsi, rax']);
            MovRaxImm(0); EmitAsmX64(['mov rdx, rax']);
            MovRaxImm(SYS_OPEN); EmitSyscall;
          end
          else if specialId = Ord(tkSysRead) then
          begin
            arg1Node := IRB[node];
            arg2Node := IRB[arg1Node];
            arg3Node := IRB[arg2Node];
            
            IREmitNode(IRA[arg1Node]);
            EmitAsmX64(['mov rdi, rax']);
            
            IREmitNode(IRA[arg2Node]); { evaluates address -> rax }
            EmitAsmX64(['mov rsi, rax']);
            
            IREmitNode(IRA[arg3Node]);
            EmitAsmX64(['mov rdx, rax']);
            
            MovRaxImm(SYS_READ); EmitSyscall;
          end
          else if specialId = Ord(tkSyswrite) then
          begin
            arg1Node := IRB[node];
            arg2Node := IRB[arg1Node];
            arg3Node := IRB[arg2Node];
            
            IREmitNode(IRA[arg1Node]);
            EmitAsmX64(['mov rdi, rax']);
            
            IREmitNode(IRA[arg2Node]); { evaluates address -> rax }
            EmitAsmX64(['mov rsi, rax']);
            
            IREmitNode(IRA[arg3Node]);
            EmitAsmX64(['mov rdx, rax']);
            
            MovRaxImm(1); EmitSyscall;
          end
          else if specialId = Ord(tkSysClose) then
          begin
            arg1Node := IRB[node];
            IREmitNode(IRA[arg1Node]);
            EmitAsmX64(['mov rdi, rax']);
            MovRaxImm(SYS_CLOSE); EmitSyscall;
          end
          else if specialId = Ord(tkArgStr) then
          begin
            { ArgStr(index, strVar): copy argv[index] into the string variable.
              arg1 = index expr, arg2 = string var (lowers to IR_LEA). }
            arg1Node := IRB[node];
            arg2Node := IRB[arg1Node];
            val2Node := IRA[arg2Node];
            if (IRKind[val2Node] = IR_LEA) or (IRKind[val2Node] = IR_LOAD_SYM) then
              symIdx := IRA[val2Node]
            else
              Error('ArgStr expects a string variable in IR codegen');
            IREmitNode(IRA[arg1Node]);   { rax = index }
            { A managed-string destination takes the heap-building path; a frozen
              fixed/short string takes the inline-buffer path. Scalar `string` is
              tyAnsiString in managed mode, so this is the common case. }
            if Syms[symIdx].TypeKind = tyAnsiString then
              EmitArgvToStringManaged(symIdx)
            else
              EmitArgvToString(symIdx);
          end
          else if specialId = Ord(tkSysFchmod) then
          begin
            arg1Node := IRB[node];
            arg2Node := IRB[arg1Node];
            IREmitNode(IRA[arg1Node]);
            EmitAsmX64(['mov rdi, rax']);
            IREmitNode(IRA[arg2Node]);
            EmitAsmX64(['mov rsi, rax']);
            MovRaxImm(91); EmitSyscall;
          end;
        end;
      end;
      
    IR_WRITELN:
      begin
        CurWriteFd := IRIVal[node]; if CurWriteFd = 0 then CurWriteFd := STDOUT;  { newline to the same fd }
        EmitwriteSyscall(NEWLINE_OFFSET, 1);
      end;

    { ===== read/readln: the portable builtin, on every backend =====

      x86-64 hand-rolled this for a long time -- ~285 lines emitting a line
      reader, an Eof peek and a five-arm value parser over its own BSS buffer --
      while i386, aarch64, arm32, riscv32 and xtensa all lowered the same three
      IR ops onto PXXReadLine / PXXReadVar* / PXXReadDiscard in builtinheap.
      Two spellings of one behaviour, and they DRIFTED, three times:

        - the buffer cap, 4095 against 4096 on the same program and input;
        - read(c: Char) and the #10 that ends a line (both wrong, differently);
        - a frozen-string target under -uPXX_MANAGED_STRING -- the builtin gets
          it right on i386 and riscv32, and the asm called an AnsiString stub
          that a frozen build never emits, so x86-64 could not compile it.

      The census that justified deleting this is in the ticket: eight fixtures,
      five targets, fifteen target shapes, byte-identical output. The two
      parsers demonstrably agreed, so this is a de-duplication and not a
      rewrite -- and the third drift above means it is also a fix.
      refactor-a-x86-64-hand-rolls-the-readln-parser-that-five-backends-share }

    IR_READLINE:
      begin
        procIdx := FindProc('PXXReadLine');
        if procIdx < 0 then Error('compiler error: PXXReadLine not found in builtin unit');
        EmitCallProc(procIdx);
      end;

    IR_READ_DISCARD:
      begin
        procIdx := FindProc('PXXReadDiscard');
        if procIdx < 0 then Error('compiler error: PXXReadDiscard not found in builtin unit');
        EmitCallProc(procIdx);
      end;

    IR_READ_VAR:
      begin
        { A managed-string target needs its SLOT address (&handle), not the
          loaded handle value: an AnsiString lea defaults to loading the handle
          in read context, so force lvalue-write mode to get the slot address
          for PXXReadVarStrM's publish. Same three arms and the same reason as
          ir_codegen386.inc's; only the argument registers differ. }
        tk := IntToTypeKind(IRTk[node]);
        if tk = tyAnsiString then
        begin
          savedLValueWrite := InLValueWrite;
          InLValueWrite := True;
          IREmitNode(IRA[node]);   { rax = slot address }
          InLValueWrite := savedLValueWrite;
          EmitAsmX64(['mov rdi, rax']);
          procIdx := FindProc('PXXReadVarStrM');
          if procIdx < 0 then Error('compiler error: PXXReadVarStrM not found in builtin unit');
          EmitCallProc(procIdx);
        end
        else if tk = tyChar then
        begin
          IREmitNode(IRA[node]);   { rax = target address }
          EmitAsmX64(['mov rdi, rax']);
          procIdx := FindProc('PXXReadVarChar');
          if procIdx < 0 then Error('compiler error: PXXReadVarChar not found in builtin unit');
          EmitCallProc(procIdx);
        end
        else if TypeIsOrdinal(tk) then
        begin
          IREmitNode(IRA[node]);   { rax = target address }
          EmitAsmX64(['mov rdi, rax', 'mov rsi, %', TypeSlotSize(tk)]);
          procIdx := FindProc('PXXReadVarInt');
          if procIdx < 0 then Error('compiler error: PXXReadVarInt not found in builtin unit');
          EmitCallProc(procIdx);
        end
        else
          Error('target x86-64: read/readln target type not supported');
      end;

    IR_VAR_STORE:
      begin
        { Box a scalar (or copy a whole variant) into a 16-byte variant slot.
          IRA = dest addr, IRB = value/src addr, IRC = source TTypeKind ord. }
        tk := IntToTypeKind(IRC[node]);
        if tk = tyVariant then
        begin
          pAppendDone := -1;
          if IRIsSelfVarStrAppend(node) then
          begin
            { `v := v + x` on the same slot: try the in-place append first. It
              answers 0 for anything that is not a string append, and then the
              general path below runs exactly as it always did. }
            IREmitNode(IRB[IRB[node]]);          { rax = right slot addr }
            EmitAsmX64(['push rax']); { push right }
            IREmitNode(IRA[node]);               { rax = dest slot addr }
            EmitAsmX64([
              'mov rdi, rax',
              'pop rsi']);
            IREmitCodeCall(VarStrAppendAddr);
            EmitAsmX64(['test rax, rax']);
            { rel32: the skipped block is a call sequence plus retain/clear and
              comfortably outruns a rel8 displacement. }
            EmitB($0F); EmitB($85); pAppendDone := CodeLen; EmitI32(0); { jnz done }
          end;
          { ARC-correct 16-byte variant-to-variant copy. Retain before release
            keeps the payload alive when src and dest alias; ReleasePayload
            rather than Clear keeps the BYTES alive, which is the half the
            comment here used to claim and the code did not do — Clear zeroed
            the slot the copy below was about to read, so `v := v` came back
            Empty. bug-a-a-variant-assigned-to-itself-becomes-empty }
          IREmitNode(IRB[node]);                 { rax = src addr }
          { UNCONDITIONAL, and see the retraction above IRNodeOwnsManagedObj's
            neighbour for the objtrace that put it back: a variant arriving
            from a virtual call is BORROWED, so moving it here frees an object
            the receiver still points at.
            The one exception: what pylib's arithmetic hands back is the
            caller's own, in a temp of this call. The slot takes it over, and
            the temp does not keep a string from growing in place. }
          moved := (IRKind[IRB[node]] = IR_CALL) and (X64VarFloatArithOp(IRA[IRB[node]]) <> 0);
          if not moved then EmitVariantRetain;
          EmitAsmX64(['push rax']);
          IREmitNode(IRA[node]);                 { rax = dest addr }
          EmitVariantReleasePayload;
          EmitAsmX64([
            'mov rdi, rax',
            'pop rsi']);
          { two word moves, not `mov rcx,16 / rep movsb`: the string op's
            start-up cost is most of a 16-byte copy }
          EmitAsmX64([
            'mov rcx, [rsi]',
            'mov [rdi], rcx']);
          EmitAsmX64([
            'mov rcx, [rsi+8]',
            'mov [rdi+8], rcx']);
          if moved then EmitAsmX64(['mov qword [rsi], 0']);
          if pAppendDone >= 0 then
            Patch32(pAppendDone, CodeLen - (pAppendDone + 4));
        end
        else
        begin
          { select VType tag from the source scalar kind. VariantTagForTk
            (ir.inc) is the one home; this arm carried a verbatim copy of its
            case until 2026-09-09, and so did IR_VAR_BOX below and both aarch64
            twins. Five copies of one mapping is how the enumeration grows a
            hole in exactly one of them -- both surviving `tyClass` comments
            recorded precisely that, each naming the target where `v :=
            someObject` failed to build and nowhere else. }
          size := VariantTagForTk(tk, 'Variant :=');
          { A CODE ADDRESS overrides the type-kind answer — see defs.inc's
            VT_CALLABLE_TAG. tyPointer said VT_INT64, the same tag an integer
            wears, so a def stored in a container was indistinguishable from a
            number and the callee guard could refuse neither. }
          if IRSrcIsCallable(IRB[node]) then size := VT_CALLABLE_TAG;
          IREmitNode(IRB[node]);                 { rax = scalar value (float: double bits) }
          if tk = tyString then
            EmitAnsiStrFromInlineStringOf(IRB[node])
          else if tk = tyAnsiString then
          begin
            { An lvalue source shares its handle -> retain. A CALL result or a
              concat BINOP is already OWNED (+1, ownership transfers) — the
              unconditional retain leaked one handle per boxed call result
              (`v = f()` into a variant in a loop; uforth's PYTHON-word path).
              Same discrimination IR_STORE_SYM applies
              (bug-a-runtime-variant-heap-grows-unbounded). }
            if not IRNodeOwnsManagedStr(IRB[node]) then
              IREmitCodeCall(AnsiStrRetainAddr);
          end
          else if tk = tyClass then
          begin
            { Boxing an object: the variant slot takes its own +1 (guarded by
              the [p-8] population tag; unheadered Pascal instances no-op) —
              UNLESS the source already OWNS its +1, which is the same
              discrimination the tyAnsiString arm above applies through the same
              shape of predicate. Asked through IRNodeOwnsManagedObj rather than
              spelled out here: this arm used to list the three CALL kinds, and
              a NilPy construction is not any of them by the time it arrives —
              the conduit spill has turned it into a LOAD_SYM
              (feature-nilpy-object-reclamation slice 4). }
            if not IRNodeOwnsManagedObj(IRB[node]) then
              EmitObjRetainRaxGuarded;
          end
          else if (tk = tyInteger) or (tk = tyInt8) or (tk = tyInt16) or (tk = tyInt32) then
          begin EmitAsmX64(['cdqe']); end; { cdqe: sign-extend eax -> rax }
          EmitAsmX64(['push rax']); { (payload) }
          IREmitNode(IRA[node]);                 { rax = dest addr }
          { both words are stored below, so only the old PAYLOAD needs
            releasing -- and a scalar has none }
          EmitVariantReleasePayload;
          EmitAsmX64([
            'mov rdi, rax',
            'pop rcx',                             { (payload) }
            'mov qword [rdi], %', size]);
          { A NIL class pointer is Python's None, and must box as VT_EMPTY —
            not as VT_OBJECT with a 0 payload. The tag was stored
            unconditionally, so `f() if c else None` where f() returns None
            produced a variant that is not VT_EMPTY: `w is None` answered FALSE,
            the None guard on the next line was ENTERED, and the line after
            dereferenced null. Silent wrong value first, segfault second — and
            it is what crashed uforth at uforth.py:840.
            The skipped store is exactly 7 bytes, so the jump is a fixed short
            one and needs no patching.
            bug-nilpy-conditional-expression-loses-none-identity }
          if tk = tyClass then
          begin
            EmitAsmX64([
              'test rcx, rcx',
              'jne short .set',
              'mov qword [rdi], %', VT_EMPTY,
            '.set:']);
          end;
          EmitAsmX64(['mov [rdi+8], rcx']);
        end;
      end;

    IR_VAR_BOX:
      begin
        { Box a scalar into a temp variant (IRA=temp addr), return addr in rax. }
        tk := IntToTypeKind(IRC[node]);
        { The shared mapping — see the IR_VAR_STORE arm above. The tyClass note
          that lived here moved to VariantTagForTk with it: storing a tuple or a
          list into a variant (`self._pdf_font = (name, size)`, ordinary Python)
          failed with "this scalar type not yet supported" until that arm
          existed. }
        size := VariantTagForTk(tk, 'Variant operand');
        { see the IR_VAR_STORE arm above and defs.inc's VT_CALLABLE_TAG }
        if IRSrcIsCallable(IRB[node]) then size := VT_CALLABLE_TAG;
        IREmitNode(IRB[node]);                 { rax = scalar value }
        if tk = tyString then
          EmitAnsiStrFromInlineStringOf(IRB[node])
        else if tk = tyAnsiString then
          IREmitCodeCall(AnsiStrRetainAddr)
        else if tk = tyClass then
          IREmitCodeCall(ObjRetainBlobAddr)
        else if (tk = tyInteger) or (tk = tyInt8) or (tk = tyInt16) or (tk = tyInt32) then
        begin EmitAsmX64(['cdqe']); end;
        EmitAsmX64(['push rax']); { push payload }
        IREmitNode(IRA[node]);                 { rax = temp addr }
        EmitVariantReleasePayload;             { both words are stored below }
        EmitAsmX64([
          'mov rdi, rax',
          'pop rcx',
          'mov qword [rdi], %', size]);
        { A NIL class pointer is Python's None, and must box as VT_EMPTY —
          not as VT_OBJECT with a 0 payload. The tag was stored
          unconditionally, so `f() if c else None` where f() returns None
          produced a variant that is not VT_EMPTY: `w is None` answered FALSE,
          the None guard on the next line was ENTERED, and the line after
          dereferenced null. Silent wrong value first, segfault second — and
          it is what crashed uforth at uforth.py:840.
          The skipped store is exactly 7 bytes, so the jump is a fixed short
          one and needs no patching.
          bug-nilpy-conditional-expression-loses-none-identity }
        if tk = tyClass then
        begin
          EmitAsmX64([
            'test rcx, rcx',
            'jne short .set',
            'mov qword [rdi], %', VT_EMPTY,
          '.set:']);
        end;
        EmitAsmX64(['mov [rdi+8], rcx']);
        EmitAsmX64(['mov rax, rdi']); { (return addr) }
      end;

    IR_VAR_BINOP:
      begin
        IREmitNode(IRA[node]);                 { rax = left addr }
        EmitAsmX64(['push rax']); { push left }
        IREmitNode(IRB[node]);                 { rax = right addr }
        EmitAsmX64([
          'mov rsi, rax',                        { (right) }
          'pop rdi']);                           { (left) }
        EmitVarBinOp(IRC[node], Integer(IRIVal[node]), IntToTypeKind(IRTk[node]) = tyBoolean);
      end;

    IR_COPY_REC:
      if not X64EmitVecCopy(node) then
      begin
        { full-record copy: rep movsb IRIVal bytes from src (IRB) to dest (IRA) }
        IREmitNode(IRB[node]);                 { rax = source address }
        EmitAsmX64(['push rax']); { push rsi-source }
        IREmitNode(IRA[node]);                 { rax = dest address }
        EmitAsmX64([
          'mov rdi, rax',
          'pop rsi']);
        X64CopyFixed(IRIVal[node], X64VecAddr(IRA[node]) or X64VecAddr(IRB[node]));
      end;

    IR_BLOCK_MEM:
      if IRIVal[node] >= VEC_OP_FLAG then X64EmitVecOp(node)
      else begin
        { __pxxblockmove(dest, src, n) / __pxxblockfill(dest, n, byteval), inline.
          IRA = dest, IRB = count, IRC = src (move) or fill byte; IRIVal picks.

          The same `rep movsb` IR_COPY_REC uses for a record assignment, with the
          count coming from a register instead of a constant -- which is the only
          reason this op exists. Worth the arm: 200 MB through `rep movsb` is 15 ms
          on this box against 78 ms for a four-way-unrolled 8-byte Pascal loop.

          dest stays parked on the stack across the copy because `rep` advances
          rdi, and the op's value is dest (memcpy's return, so it can be written
          as an expression statement).

          A 32-bit count is sign-extended first: it lands in rcx, where FPC's
          `Count: Integer` holding -1 would otherwise ask for four billion bytes.
          The explicit test then makes count <= 0 copy nothing, matching the
          Pascal Move/FillChar it stands in for. }
        IREmitNode(IRA[node]);                 { rax = dest }
        EmitAsmX64(['push rax']); { -- dest stays here }
        IREmitNode(IRC[node]);                 { rax = src, or the fill byte }
        EmitAsmX64(['push rax']);
        IREmitNode(IRB[node]);                 { rax = byte count }
        if TypeSlotSize(IntToTypeKind(IRTk[IRB[node]])) <= 4 then
          begin EmitAsmX64(['movsxd rax, eax']); end;
        EmitAsmX64([
          'mov rcx, rax',
          'pop rsi',                             { (src / value) }
          'mov rdi, [rsp]',                      { (dest) }
          'test rcx, rcx']);
        if IRIVal[node] = 0 then
          EmitAsmX64([
            'jle short .none',
            'rep movsb',
          '.none:'])
        else
          EmitAsmX64([
            'jle short .none',
            'mov rax, rsi',                    { al = fill byte }
            'rep stosb',
          '.none:']);
        EmitAsmX64(['pop rax']);               { dest (the op's value) }
      end;

    IR_COPY_REC_MANAGED:
      begin
        { ARC-correct whole-record copy. Retain the source's managed fields,
          release the destination's old ones, then bulk-copy. Retaining before
          releasing makes self-assignment and shared fields safe. dest/src are
          parked on the stack so the retain/release helpers may clobber freely. }
        IREmitNode(IRB[node]);                 { rax = source address }
        EmitAsmX64(['push rax']); { push src      [rsp+16 below] }
        IREmitNode(IRA[node]);                 { rax = dest address }
        EmitAsmX64(['push rax']); { push dest     [rsp+8 below] }
        EmitAsmX64(['push rbx']); { [rsp] }

        { Interface members FIRST, with no lock held (see
          EmitManagedRecordIntfWalk). Retain the source before releasing the
          destination so `a := a` nets zero instead of destroying the value. }
        EmitAsmX64(['mov rbx, [rsp+16]']); { = src }
        EmitManagedRecordIntfWalk(IRC[node], 'PXXRecordRetainIntf');
        EmitAsmX64(['mov rbx, [rsp+8]']); { = dest }
        EmitManagedRecordIntfWalk(IRC[node], 'PXXRecordReleaseIntf');

        EmitAcquireHeapLock;
        EmitAsmX64(['mov rbx, [rsp+16]']); { = src }
        EmitManagedRecordRetain(IRC[node]);
        EmitAsmX64(['mov rbx, [rsp+8]']); { = dest }
        EmitManagedRecordReleaseLocked(IRC[node]);
        EmitReleaseHeapLock;

        EmitAsmX64(['pop rbx']);
        EmitAsmX64(['pop rdi']); { = dest }
        EmitAsmX64(['pop rsi']); { = src }
        X64CopyFixed(IRIVal[node], False);        { src -> dest }
      end;

    IR_SETLEN_STR:
      begin
        { SetLength(ansistring-lvalue, n) -> PXXStrSetLen(slotAddr, n). IRA =
          target slot-ADDRESS node, IRB = new length. Address-based, so a record/
          var-param field needs no symbol reconstruction. }
        IREmitNode(IRA[node]);                  { rax = slot address }
        EmitAsmX64(['push rax']);
        IREmitNode(IRB[node]);                  { rax = n }
        EmitAsmX64([
          'mov rsi, rax',                        { (n) }
          'pop rdi']);                           { (slot addr) }
        procIdx := FindProc('PXXStrSetLen');
        if procIdx < 0 then Error('compiler error: PXXStrSetLen not found');
        EmitCallProc(procIdx);
      end;

    IR_SETLEN_DYN:
      begin
        { Nested SetLength on a target slot ADDRESS. Allocate a new
          [refcount:8][length:8][data] block of `count` elements, zero it, copy
          min(old,new) elements, retain copied sub-array handles or managed leaf
          values, then
          publish into the slot and recursively release the old block. No COW. }
        slDepth := IRC[node];
        symIdx := Integer(IRIVal[node]);
        { Element metadata comes from the root symbol for a symbol target, or
          from the node (IRTk = base type, IRSetLenBaseRec = base record) for a
          non-symbol target such as a record/class field. }
        if symIdx >= 0 then
        begin
          slBaseTk := IntToTypeKind(SymTR[symIdx].ElemTk);
          slBaseRec := SymTR[symIdx].ElemRec;
        end
        else
        begin
          slBaseTk := IntToTypeKind(IRTk[node]);
          slBaseRec := IRSetLenBaseRec[node];
        end;
        { ONE answer with the portable path, see SetLenDynElemSize. This arm
          used to spell its own `TypeSlotSize(slBaseTk)`, which is a pointer
          width for a frozen string -- so x86-64 allocated 8 bytes per element
          for a row the index path strides by 24. }
        slElemSize := SetLenDynElemSize(slDepth, Ord(slBaseTk), slBaseRec, symIdx,
                                        IRSetLenBaseCap[node]);

        if AnonDynArrayCount >= 8192 then Error('too many anonymous dynamic arrays');
        anonIdx := AnonDynArrayCount;
        AnonDynArrayOff[anonIdx] := DataLen;
        AnonDynArrayDepth[anonIdx] := slDepth;
        AnonDynArrayBaseTk[anonIdx] := Ord(slBaseTk);
        AnonDynArrayBaseRec[anonIdx] := slBaseRec;
        AnonDynArrayElSize[anonIdx] := slElemSize;
        for i := 0 to 19 do
        begin
          DataEnsure(1);
          Data[DataLen] := 0;
          Inc(DataLen);
        end;
        RttiRoMark(AnonDynArrayOff[anonIdx], DataLen);   { see the first such mark }
        Inc(AnonDynArrayCount);

        savedLValueWrite := InLValueWrite; InLValueWrite := True;
        IREmitNode(IRA[node]);                                 { rax = &slot }
        InLValueWrite := savedLValueWrite;
        EmitAsmX64(['push rax']); { push &slot }

        IREmitNode(IRB[node]);                                 { rax = n }
        EmitAsmX64(['push rax']); { push n }

        EmitAcquireHeapLock;

        EmitAsmX64(['mov rax, [rsp+8]']); { = &slot }
        EmitAsmX64(['mov rsi, [rax]']); { = old data ptr }
        EmitAsmX64(['push rsi']); { push old }

        EmitAsmX64(['mov rax, [rsp+8]']); { = n }
        EmitAsmX64(['test rax,rax']);
        EmitB($0F); EmitB($84); pDynZero := CodeLen; EmitI32(0); { jz zero }

        { The nested/field twin of the in-place grow in the symbol-target arm
          above; the argument for every guard is written out there and is the
          same one here. This site reaches `SetLength(rec.arr, n)` and
          `SetLength(a[i], n)`, which the symbol arm never sees -- and a
          two-dimensional table grown a row at a time is exactly the shape that
          makes allocate-always visible.
          Stack here is [rsp]=old, [rsp+8]=n, [rsp+16]=&slot, and the RESULT of
          this node is the data pointer, which the fast path leaves unchanged.
          feature-opt-dynarray-grows-in-place }
        EmitAsmX64(['mov rsi, [rsp]']); { = old data }
        EmitAsmX64(['test rsi,rsi']);
        EmitB($0F); EmitB($84); pDynFastNil := CodeLen; EmitI32(0); { jz alloc }
        EmitAsmX64(['cmp qword [rsi-16],1']);
        EmitB($0F); EmitB($85); pDynFastShared := CodeLen; EmitI32(0); { jne alloc }
        EmitAsmX64(['mov rdx, [rsp+8]']); { = n }
        EmitAsmX64(['mov rcx, [rsi-8]']); { = old len }
        EmitAsmX64(['cmp rdx,rcx']);
        EmitB($0F); EmitB($82); pDynFastShrink := CodeLen; EmitI32(0); { jb alloc }
        EmitAsmX64(['mov rax,rdx']);
        EmitScaleByElem(0, slElemSize);                             { rax := n * elemSize }
        EmitAsmX64(['add rax, 24']); { = needed payload }
        EmitAsmX64(['cmp rax, [rsi-32]']); { = capacity }
        EmitB($0F); EmitB($87); pDynFastBig := CodeLen; EmitI32(0); { ja alloc }

        EmitScaleByElem(1, slElemSize);                             { rcx := oldLen * elemSize }
        EmitAsmX64(['sub rax, 24']); { = n bytes }
        EmitAsmX64(['sub rax, rcx']); { = tail bytes }
        EmitAsmX64(['lea rdi, [rsi+rcx]']); { = old end }
        EmitAsmX64([
          'mov rcx,rax',
          'xor eax,eax']);
        EmitAsmX64(['rep stosb']);
        EmitAsmX64(['mov [rsi-8], rdx']); { = new length }
        EmitAsmX64([
          'mov rax,rsi',                         { (result = data) }
          'add rsp,24']);
        EmitB($E9); pDynFastDone := CodeLen; EmitI32(0);            { jmp release-lock }

        Patch32(pDynFastNil, CodeLen - (pDynFastNil + 4));
        Patch32(pDynFastShared, CodeLen - (pDynFastShared + 4));
        Patch32(pDynFastShrink, CodeLen - (pDynFastShrink + 4));
        Patch32(pDynFastBig, CodeLen - (pDynFastBig + 4));
        EmitAsmX64(['mov rax, [rsp+8]']); { = n }

        { size = n*elemSize + 24 }
        if slElemSize = 8 then
          begin EmitAsmX64(['shl rax, 3']); end
        else
          begin
            EmitAsmX64(['mov rcx, %', slElemSize]);
            EmitAsmX64(['imul rax, rcx']);
          end;
        EmitAsmX64(['add rax,24']); { (header: kind+rc+len) }
        { Geometric headroom off the LENGTH -- see the symbol-target arm for why
          it must not come off [rsi-32]. Without it the in-place path above is
          reachable at most once per array. }
        EmitAsmX64(['mov rsi, [rsp]']); { = old data }
        EmitAsmX64(['test rsi,rsi']);
        EmitB($0F); EmitB($84); pDynCapNil := CodeLen; EmitI32(0);  { jz cap_done }
        EmitAsmX64(['mov rcx, [rsi-8]']); { = old len }
        EmitScaleByElem(1, slElemSize);                             { rcx := oldLen * elemSize }
        EmitAsmX64([
          'add rcx,rcx',
          'add rcx,24',
          'cmp rcx,rax']);
        EmitB($0F); EmitB($82); pDynCapSmall := CodeLen; EmitI32(0); { jb cap_done }
        EmitAsmX64(['mov rax,rcx']);
        Patch32(pDynCapNil, CodeLen - (pDynCapNil + 4));
        Patch32(pDynCapSmall, CodeLen - (pDynCapSmall + 4));
        EmitHeapAllocLocked;                                   { rax = block base }
        EmitAsmX64(['mov rcx, [rsp+8]']); { = n }
        EmitAsmX64([
          'mov qword [rax],0',                { (kind: untagged, phase 1) }
          'mov qword [rax+8],1']);            { (refcount) }
        EmitAsmX64([
          'mov [rax+16],rcx',                    { (length) }
          'lea rdi,[rax+24]']);                  { (new data) }
        EmitAsmX64(['push rdi']); { push new data }

        { zero new data: rcx = n * elemSize bytes }
        EmitAsmX64(['mov rcx, [rsp+16]']); { = n }
        if slElemSize = 8 then
          begin EmitAsmX64(['shl rcx, 3']); end
        else
          begin
            EmitAsmX64(['mov rax, %', slElemSize]);
            EmitAsmX64(['imul rcx, rax']);
          end;
        EmitAsmX64(['mov rdi, [rsp]']); { = new data }
        EmitAsmX64(['xor eax,eax']);
        EmitAsmX64(['rep stosb']);

        { copy old prefix: min(oldlen, n) elements }
        EmitAsmX64(['mov rsi, [rsp+8]']); { = old }
        EmitAsmX64(['test rsi,rsi']);
        EmitB($0F); EmitB($84); pDynNoOld := CodeLen; EmitI32(0);
        EmitAsmX64(['mov rcx, [rsi-8]']); { = old len }
        EmitAsmX64(['mov rdx, [rsp+16]']); { = n }
        EmitAsmX64(['cmp rcx,rdx']);
        EmitB($0F); EmitB($86); pDynKeepCopy := CodeLen; EmitI32(0); { jbe c1 }
        EmitAsmX64(['mov rcx,rdx']);
        Patch32(pDynKeepCopy, CodeLen - (pDynKeepCopy + 4));
        EmitAsmX64(['mov rdi, [rsp]']); { = new data }
        if slElemSize = 8 then
          begin EmitAsmX64(['shl rcx, 3']); end
        else
          begin
            EmitAsmX64(['mov rax, %', slElemSize]);
            EmitAsmX64(['imul rcx, rax']);
          end;
        EmitAsmX64(['rep movsb']);
        Patch32(pDynNoOld, CodeLen - (pDynNoOld + 4));

        { Retain copied sub-array handles or managed leaf values. }
        slMek := ManagedElemKindLocked(Ord(slBaseTk), slBaseRec);   { this whole sequence runs under the heap lock }
        if (slDepth > 1) or (slMek <> 0) then
        begin
          EmitAsmX64(['mov rsi, [rsp+8]']); { = old }
          EmitAsmX64(['test rsi,rsi']);
          EmitB($0F); EmitB($84); pSlRetainDone := CodeLen; EmitI32(0);
          EmitAsmX64(['mov rcx, [rsi-8]']); { = old len }
          EmitAsmX64(['mov rdx, [rsp+16]']); { = n }
          EmitAsmX64(['cmp rcx,rdx']);
          EmitB($0F); EmitB($86); pDynKeepCopy := CodeLen; EmitI32(0);
          EmitAsmX64(['mov rcx,rdx']);
          Patch32(pDynKeepCopy, CodeLen - (pDynKeepCopy + 4));
          EmitAsmX64(['test rcx,rcx']);
          EmitB($0F); EmitB($84); pDynKeepCopy := CodeLen; EmitI32(0);
          EmitAsmX64(['mov rdi, [rsp]']); { = new data }
          slRetainTop := CodeLen;
          if slDepth > 1 then
          begin
            EmitAsmX64(['mov rax,[rdi]']);
            EmitDynArrayRetainLocked;
          end
          else if slMek = 1 then
          begin
            EmitAsmX64(['mov rax,[rdi]']);
            EmitAnsiStrRetainLocked;
          end
          else if slMek = 4 then
          begin
            { COM interface element (kind 4). _AddRef every SURVIVING element;
              the whole old block is released below, so a survivor nets zero and
              a dropped tail element nets one release — which is what makes
              SetLength shrink destroy exactly the elements it drops.
              bug-a-setlength-shrink-does-not-release-dropped-interface-elements }
            EmitAsmX64([
              'push rcx',
              'push rdi',
              'mov rdi,rdi']);                       { (slot addr = arg0) }
            EmitAsmX64(['mov rsi, %', ManagedElemRef(Ord(slBaseTk), slBaseRec)]);
            slProcIdx := FindProc('PXXIntfAddRef');
            if slProcIdx < 0 then Error('compiler error: PXXIntfAddRef not found');
            EmitCallProc(slProcIdx);
            EmitAsmX64([
              'pop rdi',
              'pop rcx']);
          end
          else if (slMek = 5) or (slMek = 6) then
          begin
            { Kinds 5 (promo int) and 6 (Variant). They used to fall into the
              RECORD else below, whose EmitManagedRecordRetain returns at once
              for `recId < REC_UCLASS_BASE` -- and their recId IS REC_NONE, so
              they were retained by nothing while the release emitted after this
              loop (PXXDynArrayRelease) has real kind 5 and 6 arms. The
              asymmetry stayed invisible only because the descriptor wrote
              baseTypeRef = 0 for these kinds, so the release half declined too
              on its `elSize > 0` guard: balanced, and leaky. Emitting the real
              stride without these arms wakes the release alone and turns the
              leak into a double free, which is how it was found (9cb079528,
              reverted a584e8fef). The two halves must land together.
              bug-a-x86-64-inline-setlength-never-retains-promo-or-variant-elements }
            EmitAsmX64([
              'push rcx',
              'push rdi']);
            slProcIdx := FindProc(PromoOrVarRetainProc(slMek));
            if slProcIdx < 0 then
              Error('compiler error: ' + PromoOrVarRetainProc(slMek) + ' not found');
            EmitCallProc(slProcIdx);                            { arg0 = rdi = &element }
            EmitAsmX64([
              'pop rdi',
              'pop rcx']);
          end
          else
          begin
            EmitAsmX64([
              'push rcx',
              'push rdi',
              'mov rbx,rdi']);
            { A record element's own interface members retain too, or the
              release of the whole old block below (which DOES walk them)
              over-releases every survivor — measured as a shrink destroying 4
              of 4 instead of the 2 it dropped, then a dangling read.
              bug-a-array-of-records-with-interface-fields-leaks-the-interfaces }
            EmitManagedRecordIntfWalk(slBaseRec, 'PXXRecordRetainIntf');
            EmitManagedRecordRetain(slBaseRec);
            EmitAsmX64([
              'pop rdi',
              'pop rcx']);
          end;
          EmitB($48); EmitB($81); EmitB($C7);
          EmitI32(slElemSize);                                 { add rdi,element size }
          EmitAsmX64(['dec rcx']);
          EmitB($0F); EmitB($85); EmitI32(slRetainTop - (CodeLen + 4));
          Patch32(pDynKeepCopy, CodeLen - (pDynKeepCopy + 4));
          Patch32(pSlRetainDone, CodeLen - (pSlRetainDone + 4));
        end;

        { publish new data into the slot, release old block, result = new data }
        EmitAsmX64(['mov rcx, [rsp+24]']); { = &slot }
        EmitAsmX64(['mov rax, [rsp]']); { = new data }
        EmitAsmX64(['mov [rcx],rax']);
        EmitAsmX64(['mov rax, [rsp+8]']); { = old }
        EmitAsmX64(['mov rdi, rax']);
        EmitAsmX64(['mov rsi, @data', AnonDynArrayOff[anonIdx]]); { mov rsi, desc }
        procIdx := FindProc('PXXDynArrayRelease');
        if procIdx < 0 then Error('compiler error: PXXDynArrayRelease not found');
        EmitCallProc(procIdx);
        EmitAsmX64(['mov rax, [rsp]']); { = new data (result) }
        EmitAsmX64(['add rsp,32']);
        EmitB($E9); pJmpDone := CodeLen; EmitI32(0);           { jmp done }

        { zero case (n == 0): publish nil, release old }
        Patch32(pDynZero, CodeLen - (pDynZero + 4));
        EmitAsmX64(['mov rcx, [rsp+16]']); { = &slot }
        EmitAsmX64([
          'xor eax,eax',
          'mov [rcx],rax']);                     { (nil) }
        EmitAsmX64(['mov rax, [rsp]']); { = old }
        EmitAsmX64(['mov rdi, rax']);
        EmitAsmX64(['mov rsi, @data', AnonDynArrayOff[anonIdx]]); { mov rsi, desc }
        procIdx := FindProc('PXXDynArrayRelease');
        if procIdx < 0 then Error('compiler error: PXXDynArrayRelease not found');
        EmitCallProc(procIdx);
        EmitAsmX64(['add rsp,24']);

        Patch32(pJmpDone, CodeLen - (pJmpDone + 4));
        Patch32(pDynFastDone, CodeLen - (pDynFastDone + 4));
        EmitReleaseHeapLock;
      end;

    IR_SET_COPY:
      begin
        IREmitNode(IRB[node]);                 { rax = source address }
        EmitAsmX64(['push rax']);
        IREmitNode(IRA[node]);                 { rax = dest address }
        EmitAsmX64([
          'mov rdi, rax',
          'pop rsi']);
        X64CopyFixed(32, False);
      end;

    IR_SET_BINOP:
      begin
        IREmitNode(IRA[node]);                 { lhs address }
        EmitAsmX64(['push rax']);
        IREmitNode(IRB[node]);                 { rhs address }
        EmitAsmX64(['mov rsi, rax']);
        EmitAsmX64(['pop rdx']); { = lhs }
        EmitAsmX64(['lea rdi, [@glob]', IRIVal[node]]); { lea rdi, scratch }
        for i := 0 to 3 do
        begin
          EmitAsmX64([
            'mov rax, [rdx+%]', i * 8,
            'mov rcx, [rsi+%]', i * 8]);
          case IntToTokenKind(IRC[node]) of
            tkPlus: EmitB($48); { prefix for or below }
            tkStar: EmitB($48); { prefix for and below }
            tkSymDiff: EmitB($48); { prefix for xor below }
            tkMinus:
              begin
                EmitAsmX64([
                  'not rcx',
                  'and rax, rcx']);
              end;
          end;
          if IntToTokenKind(IRC[node]) = tkPlus then
            begin EmitAsmX64(['or eax, ecx']); end { or rax, rcx }
          else if IntToTokenKind(IRC[node]) = tkStar then
            begin EmitAsmX64(['and eax, ecx']); end { and rax, rcx }
          else if IntToTokenKind(IRC[node]) = tkSymDiff then
            begin EmitAsmX64(['xor eax, ecx']); end; { xor rax, rcx  (`><`) }
          EmitAsmX64(['mov [rdi+%], rax', i * 8]);
        end;
        EmitAsmX64(['lea rax, [@glob]', IRIVal[node]]); { lea rax, scratch }
      end;

    IR_SET_CMP:
      begin
        IREmitNode(IRA[node]);                 { lhs address }
        EmitAsmX64(['push rax']);
        IREmitNode(IRB[node]);                 { rhs address }
        EmitAsmX64(['mov rsi, rax']);
        EmitAsmX64(['pop rdx']); { = lhs }
        EmitAsmX64(['xor r8, r8']); { xor r8, r8: subset violations }
        EmitAsmX64(['xor r9, r9']); { xor r9, r9: differences }
        for i := 0 to 3 do
        begin
          EmitAsmX64([
            'mov rax, [rdx+%]', i * 8,
            'mov rcx, [rsi+%]', i * 8]);
          EmitAsmX64([
            'mov r10, rax',
            'xor r10, rcx',
            'or r9, r10']);
          if (IRC[node] = Ord(tkLe)) or (IRC[node] = Ord(tkLt)) then
          begin
            EmitAsmX64([
              'mov r10, rcx',
              'not r10',
              'and rax, r10',
              'or r8, rax']);
          end
          else if (IRC[node] = Ord(tkGe)) or (IRC[node] = Ord(tkGt)) then
          begin
            EmitAsmX64([
              'mov r10, rax',
              'not r10',
              'and rcx, r10',
              'or r8, rcx']);
          end;
        end;
        if IRC[node] = Ord(tkEq) then
        begin
          EmitAsmX64([
            'test r9, r9',
            'sete al']);
        end
        else if IRC[node] = Ord(tkNeq) then
        begin
          EmitAsmX64([
            'test r9, r9',
            'setne al']);
        end
        else
        begin
          EmitAsmX64([
            'test r8, r8',
            'sete al']);
          if (IRC[node] = Ord(tkLt)) or (IRC[node] = Ord(tkGt)) then
          begin
            EmitAsmX64([
              'test r9, r9',
              'setne cl',
              'and al, cl']);
          end;
        end;
        EmitAsmX64(['movzx rax, al']);
      end;

    IR_EXC_LEAVE:
      begin
        IREmitLeaveExceptionFrames(IRA[node]);
      end;

    IR_RAISE:
      begin
        if IRA[node] <> -1 then
        begin
          IREmitNode(IRA[node]);
          EmitStatusSlotX64(0, BSS_EXC_OBJ, True);
          raiseClass := Integer(IRIVal[node]);
          MovRaxImm(raiseClass);
          EmitStatusSlotX64(0, BSS_EXC_CLS, True);
        end;
        IREmitCodeCall(ExcRaiseAddr);
      end;

    IR_EXC_STORE:
      begin
        { One accessor, both families: the signal fields AND the exception
          object/raise-site this op also serves are per-thread when there is a
          block, absolute when there is not, and the site cannot tell which. }
        EmitStatusSlotX64(0, IRExcStoreSlot(node), False);
        EmitStoreVar(IRA[node]);
      end;

    IR_EXC_PARK:
      begin
        IREmitNode(IRA[node]);
        EmitStatusSlotX64(0, IRExcStoreSlot(node), True);
      end;

    IR_EXC_CLEAR:
      begin
        MovRaxImm(0);
        EmitStatusSlotX64(0, BSS_EXC_OBJ, True);
        EmitStatusSlotX64(0, BSS_EXC_CLS, True);
        EmitStatusSlotX64(0, BSS_EXC_ADDR, True);
      end;

    IR_TERMINATE:
      begin
        if IRIVal[node] = AN_HALT then
        begin
          if IRA[node] <> -1 then
          begin
            IREmitNode(IRA[node]);   { rax = the exit code }
            EmitExitReg;
          end
          else
            EmitExit(0);
        end
        else
        begin
          if CurProc >= 0 then
            EmitProcEpilog(Procs[CurProc].RetSymIdx)
          else
            EmitExit(0);
        end;
      end;
    IR_VIRTUAL_CALL:
      begin
        { IRA=first arg, IRB=last arg, IRC=proc idx, IRIVal=VMT slot }
        procIdx := IRC[node];
        slot := Integer(IRIVal[node]);
        skipLastArg := (OptLevel >= 2) and (Procs[procIdx].ParamCount >= 1) and
                       (Procs[procIdx].ParamCount <= 6);
        argNode := IRA[node];
        pathIdx := 0;
        while argNode <> -1 do
        begin
          IREmitNode(IRA[argNode]); { evaluates arg -> rax }
          { Managed-string param: convert an inline-string literal / char arg to a
            managed AnsiString, exactly as the direct IR_CALL path does. Without
            this the callee reads a raw rodata literal as a managed handle and the
            length is garbage. See bug-mixed-signature-vmt-misdispatch. }
          if (pathIdx < Procs[procIdx].ParamCount) and
             (Procs[procIdx].Params[pathIdx].TypeKind = tyAnsiString) then
          begin
            { TypeIsFrozenString -- see the ordered-args note above. }
            if TypeIsFrozenString(IntToTypeKind(IRTk[argNode])) then
              EmitAnsiStrFromInlineStringOf(IRA[argNode])
            else if IntToTypeKind(IRTk[argNode]) = tyChar then
            begin
              if not EmitStaticCharHandle(IRA[argNode]) then
              begin
                EmitAsmX64([
                  'push rax',                            { (char code) }
                  'mov rsi, rsp',
                  'mov rdi, 1']);
                IREmitCodeCall(AnsiStrFromLiteralAddr);
                EmitAsmX64(['pop rcx']); { (restore stack) }
              end;
            end;
          end;
          { -O2 (promoted from -O3 2026-07-11): last arg's push/pop pair collapses to one mov (same as the
            direct-call transform); register-convention dispatch only. }
          if not (skipLastArg and (IRB[argNode] = -1)) then
            EmitAsmX64(['push rax']);
          argNode := IRB[argNode];
          Inc(pathIdx);
        end;
        if Procs[procIdx].ParamCount <= 6 then
        begin
          if skipLastArg then
            case Procs[procIdx].ParamCount - 1 of
              0: begin EmitAsmX64(['mov rdi, rax']); end;
              1: begin EmitAsmX64(['mov rsi, rax']); end;
              2: begin EmitAsmX64(['mov rdx, rax']); end;
              3: begin EmitAsmX64(['mov rcx, rax']); end;
              4: begin EmitAsmX64(['mov r8, rax']); end;
              5: begin EmitAsmX64(['mov r9, rax']); end;
            end;
          for i := Procs[procIdx].ParamCount - 1 - Ord(skipLastArg) downto 0 do
            case i of
              0: EmitAsmX64(['pop rdi']); { (Self) }
              1: EmitAsmX64(['pop rsi']);
              2: EmitAsmX64(['pop rdx']);
              3: EmitAsmX64(['pop rcx']);
              4: begin EmitAsmX64(['pop r8']); end;
              5: begin EmitAsmX64(['pop r9']); end;
            end;
        end
        else
        begin
          { All-stack convention: Self (param 0) is the deepest pushed slot;
            fetch it for the VMT load, args stay on the stack for the callee. }
          EmitB($48); EmitB($8B); EmitB($BC); EmitB($24); { mov rdi, [rsp+disp] }
          EmitI32((Procs[procIdx].ParamCount - 1) * 8);
        end;
        { Aggregate / frozen-string result: load the hidden caller-destination into
          r10 (the pxx indirect-result reg) before dispatch. The dest IR_LEA only
          uses rax, so the arg registers stay intact. }
        if IRCallDest[node] >= 0 then
        begin
          IREmitNode(IRCallDest[node]);
          EmitAsmX64(['mov r10, rax']);
        end;
        { Virtual Method Table dispatch }
        EmitAsmX64(['mov rax, [rdi]']); { -- load VMT pointer }
        EmitB($FF); EmitB($90); EmitI32(slot * 8); { call [rax + slot*8] }
        if Procs[procIdx].ParamCount > 6 then
        begin
          EmitB($48); EmitB($81); EmitB($C4);             { add rsp, n*8 }
          EmitI32(Procs[procIdx].ParamCount * 8);
          X64DepthAdd(-Procs[procIdx].ParamCount * 8);
        end;
      end;

  else
  begin
    writeln('Unsupported linear node in IR codegen! Kind=', IRKind[node], ' node=', node,
            ' IRA=', IRA[node], ' IRB=', IRB[node], ' IRC=', IRC[node], ' IRIVal=', IRIVal[node]);
    Error('Unsupported linear node in IR codegen');
  end;
  end;
end;

{ ===== -O3 store->reload elimination (feature-opt-accumulator-value-tracker) =====

  The win is ordinary:

      x := a + b;    { mov [rbp+xoff], rax }
      y := x * 2;    { mov rax, [rbp+xoff]  <- rax already holds it }

  The reason it could not be taken before is that a "rax currently holds symbol
  S" fact has to be invalidated the instant ANYTHING writes rax, and rax is
  written from hundreds of scattered raw EmitB sites across this file with no
  choke point. Routing every one of them through an accumulator primitive was
  ruled out: it is the exact EmitB-rewrite campaign standing policy forbids
  (every converted block shifts the emitted bytes — pure reseed risk for no
  behavioural gain), and doing it INCOMPLETELY is a silent miscompile.

  So the decision is made HERE, at the IR level, before codegen, and the
  emitter is handed a single bit. The invariant is deliberately stronger than
  the optimisation needs:

    A LOAD MAY BE MARKED REDUNDANT ONLY WHEN NOTHING AT ALL IS EMITTED BETWEEN
    THE STORE AND IT.

  Not "nothing that writes rax" — nothing. That is checkable by reading one
  basic block instead of by trusting every emitter site.

  Conservative by construction: anything IRFirstEvaluated is unsure about is
  simply not marked, which costs a missed optimisation and nothing else. }

procedure IREmitNode(node: Integer);
{ Every IR node's code, plus one ABI duty on the way out. The SysV x86-64
  psABI defines only the LOW bits of a narrow return value: a _Bool comes back
  in %al, a char in %al, a short in %ax, and the rest of %rax is whatever the
  callee left there. gcc and g++ do leave garbage (a setcc into %al over an
  older value), and pxx compares the whole register, so `if (f ())` on a
  gcc-compiled _Bool f took the wrong branch. cc1 linked from pxx and g++
  objects turned `subq $8, %rsp` into `addq $-8` that way (mode_signbit_p).
  Extend the result of every C call with a 1- or 2-byte return type; a
  pxx-compiled callee's value is already extended, so this costs one
  instruction and changes nothing for it.
  bug-c-a-narrow-return-value-is-not-extended-after-a-call }
var retTk: TTypeKind;
begin
  if IRCallInWrite(node) then
  begin
    InLValueWrite := False;
    IREmitNode(node);
    InLValueWrite := True;
    Exit;
  end;
  if (X64VcN > 0) and (node >= 0) and not X64VecKeeps(node) and not X64VcOperation(node) then X64VcFlush(False);
  IREmitNodeBody(node);
  if (node >= 0) and CProgramMode and (TargetArch = TARGET_X86_64) and
     ((IRKind[node] = IR_CALL) or (IRKind[node] = IR_CALL_IND) or
      (IRKind[node] = IR_VIRTUAL_CALL)) then
  begin
    { a direct call's node may carry the PROMOTED type; the callee's
      declared return type is the one the ABI narrowed }
    retTk := IntToTypeKind(IRTk[node]);
    if (IRKind[node] = IR_CALL) and (IRA[node] >= 0) and (IRA[node] < ProcCount) then
      retTk := Procs[IRA[node]].RetType;
    case retTk of
      tyBoolean, tyBool8, tyChar, tyUInt8: EmitAsmX64(['movzx eax, al']);
      tyInt8: EmitAsmX64(['movsx rax, al']);
      tyUInt16: EmitAsmX64(['movzx eax, ax']);
      tyInt16: EmitAsmX64(['movsx rax, ax']);
    end;
  end;
end;

{ Is node k a TOP-LEVEL statement — i.e. does IREmitMachineCode's own case
  statement act on it? Everything else at top level is a subexpression node the
  loop walks past without emitting a byte, which is what makes the "nothing in
  between" test a scan over indices rather than over emitted code. Mirrors that
  case's label list exactly; the three call kinds carry their own
  statement-position flag (a call whose value is CONSUMED is emitted through its
  parent, not here). }
function IRTopLevelStmt(k: Integer): Boolean;
begin
  IRTopLevelStmt := False;
  case IRKind[k] of
    IR_LABEL, IR_JUMP, IR_JUMP_IF_FALSE,
    IR_EXC_ENTER, IR_EXC_MATCH, IR_EXC_MATCH_HIT,
    IR_STORE_SYM, IR_STORE_MEM, IR_STORE_DYN, IR_WRITE, IR_WRITELN,
    IR_READLINE, IR_READ_VAR, IR_READ_DISCARD, IR_COPY_REC, IR_COPY_REC_MANAGED,
    IR_SET_COPY, IR_VAR_STORE,
    IR_SETLEN_DYN, IR_SETLEN_STR, IR_DEFAULT_MEM, IR_ZERO_SYM,
    IR_EXC_LEAVE, IR_RAISE, IR_EXC_STORE, IR_EXC_PARK, IR_EXC_CLEAR, IR_TERMINATE,
    IR_COSWITCH, IR_YIELD, IR_SET_SIGNAL, IR_IO_LOCK, IR_IO_UNLOCK,
    IR_ASM:
      IRTopLevelStmt := True;
    IR_CALL:
      IRTopLevelStmt := IRIVal[k] = 1;
    IR_VIRTUAL_CALL, IR_CALL_IND, IR_BLOCK_MEM:
      IRTopLevelStmt := IRStmtRoot[k];
  end;
end;

{ Which sym slots may participate at all: a plain scalar whose store is the
  generic `IREmitNode(value); EmitStoreVar(sym)` arm and whose load is the
  generic size/sign-extending one. The first four tests are LeafSymRcxLoadable's
  (no float, no string, no array, no by-ref param) — the -O1 operand loader
  draws the same line for the same reason — restated over a SYM INDEX because
  this predicate is asked about a store destination as well as about a load.
  On top of them:
    * ordinal or pointer ONLY — a record / set / class / variant destination
      takes one of IR_STORE_SYM's earlier arms, which do not end with rax
      holding the stored value;
    * NOT register-resident. This exclusion once had two reasons and only the
      second survives, so read it as the second one:
        (a) STALE since `e7c0d1d2a`: "the resident dual-write refreshes through
            EmitLoadVar and so clobbers rax". The refresh now re-extends from
            rax itself, so rax does still hold the stored value. Not a reason.
        (b) THE reason: a resident load is ALREADY a reg-reg move
            (`mov %r13,%rax`), so eliminating it removes a register move, not a
            memory access. Measured 2026-08-28 by dropping this line and
            rebuilding: on a boolean-heavy loop — the `(c >= 'A') and
            (c <= 'Z')` shape this pass was aimed at — it removed **6
            instructions out of 13,483**, every one of them a reg-reg move.
            The W1 sizing in the same ticket measured that class at ~0 (deleting
            6 of 17 such moves from a hot loop body moved the clock 1.4%).
            So this is not "we cannot", it is "there is nothing there". }
{ An IR_CONST_INT whose value lies inside the (size, signedness) range of
  symbol idx's slot: EmitReExtendRax would leave rax unchanged after it. }
function ConstFitsSlotOf(valNode, idx: Integer): Boolean;
var tk: TTypeKind; sz: Integer; v: Int64;
begin
  ConstFitsSlotOf := False;
  if (valNode < 0) or (IRKind[valNode] <> IR_CONST_INT) then Exit;
  tk := Syms[idx].TypeKind;
  sz := TypeSlotSize(tk);
  v := IRIVal[valNode];
  if sz >= 8 then ConstFitsSlotOf := True
  else if TypeSigned(tk) then
    ConstFitsSlotOf := (v >= -(Int64(1) shl (8 * sz - 1))) and (v < (Int64(1) shl (8 * sz - 1)))
  else
    ConstFitsSlotOf := (v >= 0) and (v < (Int64(1) shl (8 * sz)));
end;

function ReloadElimSym(idx: Integer): Boolean;
var tk: TTypeKind;
begin
  ReloadElimSym := False;
  if Syms[idx].IsArray then Exit;
  tk := Syms[idx].TypeKind;
  if TypeIsFloat(tk) then Exit;
  if (tk = tyString) or (tk = tyAnsiString) then Exit;
  if TypeIsFrozenString(tk) then Exit;
  if not (TypeIsOrdinal(tk) or (tk = tyPointer)) then Exit;
  if (Syms[idx].Kind = skParam) and Syms[idx].IsRef then Exit;
  if not ((Syms[idx].Kind = skLocal) or (Syms[idx].Kind = skParam) or
          (Syms[idx].Kind = skGlobal)) then Exit;
  if ResidentRegOf(idx) <> 0 then Exit;
  { C: never a global. pxx reads `volatile` and drops it, so a volatile
    global -- a flag an interrupt handler or another CPU also writes --
    looks like any other, and C requires it re-read. A local cannot change
    between two adjacent instructions except through an escaped address,
    which is the same volatile question in a far narrower form; setjmp has
    a call in between, which ends the run. }
  if CProgramMode and (Syms[idx].Kind = skGlobal) then Exit;
  { ...and nothing in a C body that mentions `volatile` at all (cparser
    ParseCSubroutine sets the flag): a volatile local is re-read too. }
  if CProgramMode and CBodyMentionsVolatile then Exit;
  ReloadElimSym := True;
end;

{ The node IREmitNode would emit FIRST for this value tree, or -1 for "cannot
  say". A MIRROR of IREmitNode's recursion order, and the whole correctness
  question lives here — `y := 5 * x` after `x := a + b` must NOT skip the
  reload, because at -O0/-O1 the const left leaf is evaluated first and
  MovRaxImm(5) has already clobbered rax by the time IR_LOAD_SYM(x) runs.

  IREmitNode's IR_BINOP arm picks its operand order from a guard CHAIN, so this
  mirrors the chain rather than guessing:
    * -O3 in-tree XMM fusion  -> unknown (EmitFloatTree owns the order);
    * -O1 imm-fold / const-right / leaf-sym-right -> LEFT first;
    * -O2 W1 mirror (leaf LEFT, complex right) -> RIGHT first, but only when
      `not InLValueWrite`, which is a RUNTIME flag this pass cannot see, so the
      honest answer is unknown;
    * every remaining arm (-O3 scratch, -O3 callee-saved scratch, push/pop)
      -> LEFT first.

  MUST MOVE TOGETHER WITH IREmitNode's IR_BINOP ARM. If they ever disagree the
  cost is a missed mark in one direction and a WRONG VALUE in the other, so the
  negative test (test_opt_reload_const_left.pas) is in the suite permanently. }
function IRFirstEvaluated(node: Integer): Integer;
var left, right: Integer;
begin
  IRFirstEvaluated := -1;
  if node < 0 then Exit;
  case IRKind[node] of
    IR_LOAD_SYM, IR_CONST_INT, IR_CONST_STR, IR_CONST_DATA:
      IRFirstEvaluated := node;
    IR_BINOP:
      begin
        left := IRA[node];
        right := IRB[node];
        if (OptLevel >= 3) and FloatTreeFits(node) then Exit;
        if (OptLevel >= 1) and (IRKind[right] = IR_CONST_INT) then
          IRFirstEvaluated := IRFirstEvaluated(left)
        else if (OptLevel >= 1) and LeafSymRcxLoadable(right) then
          IRFirstEvaluated := IRFirstEvaluated(left)
        else if (OptLevel >= 2) and
                ((IRKind[left] = IR_CONST_INT) or
                 (LeafSymRcxLoadable(left) and ScratchSafeSubtree(right))) then
          Exit   { the W1 mirror MAY reorder to right-first — cannot say }
        else
          IRFirstEvaluated := IRFirstEvaluated(left);
      end;
  end;
end;

{ The node the TOP-LEVEL statement `stmt` would emit first, or -1 for "cannot
  say". IRFirstEvaluated answers that for a value TREE; this answers it for a
  statement, which is a second dispatch — IREmitMachineCode's own case arm
  decides what runs before the value expression is reached, and for a fused
  compare that is a different guard chain from IR_BINOP's.

  MUST MOVE TOGETHER WITH IREmitMachineCode's arms for the kinds listed here.
  Unknown is always safe: it costs a missed mark and nothing else. }
function IRStmtFirstEvaluated(stmt: Integer): Integer;
var cond, cLeft, cRight: Integer; jitDummy: Boolean;
    stk: TTypeKind;
begin
  IRStmtFirstEvaluated := -1;
  if stmt < 0 then Exit;
  case IRKind[stmt] of
    IR_STORE_SYM:
      { The destination decides whether the VALUE is the first thing evaluated:
        a record/set/managed destination takes an earlier arm that emits a
        destination address (or a release-of-old) before the value is reached.
        ReloadElimSym is exactly the set that does not. }
      if ReloadElimSym(IRA[stmt]) then
        IRStmtFirstEvaluated := IRFirstEvaluated(IRB[stmt]);
    IR_STORE_MEM:
      begin
        { `p^ := ...`, `a[i] := ...`, `r.f := ...`. The generic arm evaluates the
          VALUE first and only then the destination address (it pushes the value
          and computes the address into rax), so the value expression is reached
          with nothing emitted before it — the same property IR_STORE_SYM has.
          The two managed arms above it are excluded: tyString and tyAnsiString
          both run retain/release machinery of their own. }
        stk := IntToTypeKind(IRTk[stmt]);
        if (stk <> tyString) and (stk <> tyAnsiString) and
           (TypeIsOrdinal(stk) or (stk = tyPointer)) then
          IRStmtFirstEvaluated := IRFirstEvaluated(IRB[stmt]);
      end;
    IR_JUMP_IF_FALSE:
      begin
        cond := JifPeel(IRB[stmt], jitDummy);
        if (OptLevel >= 1) and (TargetArch <> TARGET_I386) and
           (IRKind[cond] = IR_BINOP) and CmpFusible(cond) then
        begin
          { the compare-into-branch fusion has its OWN operand-order chain,
            parallel to IR_BINOP's but not the same one — no imm-fold arm, and
            the -O3 scratch arms both evaluate LEFT first. Only the -O2 W1
            mirror reorders, and its `not InLValueWrite` guard is the same
            runtime flag IRFirstEvaluated cannot see, so it answers unknown for
            the same reason. }
          cLeft := IRA[cond];
          cRight := IRB[cond];
          if IRKind[cRight] = IR_CONST_INT then
            IRStmtFirstEvaluated := IRFirstEvaluated(cLeft)
          else if LeafSymRcxLoadable(cRight) then
            IRStmtFirstEvaluated := IRFirstEvaluated(cLeft)
          else if (OptLevel >= 2) and
                  ((IRKind[cLeft] = IR_CONST_INT) or
                   (LeafSymRcxLoadable(cLeft) and ScratchSafeSubtree(cRight))) then
            Exit
          else
            IRStmtFirstEvaluated := IRFirstEvaluated(cLeft);
        end
        else
          IRStmtFirstEvaluated := IRFirstEvaluated(cond);
      end;
  end;
end;

{ Per body: mark every reload that the statement immediately before it already
  left in rax. x86-64 only and -O3 only (a new pass lands on the free tier and
  promotes per-pass after the full gate); -g forces -O0, so the DWARF line
  table never sees a statement whose first instruction vanished. }
procedure IRMarkRedundantReloads;
var i, j, f, sym: Integer;
begin
  { C at -O2 too: a C store to a local followed by a statement that reads
    it first is the commonest pair in C bodies (`x = f(); if (x) ...`).
    feature-c-toybox-size-gap-literal-headers-call-realign-no-regalloc }
  if (OptLevel < 3) and not ((OptLevel >= 2) and CProgramMode) then Exit;
  if TargetArch <> TARGET_X86_64 then Exit;
  { PXXDBG=a.reload:* — what this pass actually marked, per body. A
    differential that passes because the pass never RAN asserts nothing, so
    the firing count is what the suite checks rather than assembly text. }
  for i := 0 to IRCount - 1 do
  begin
    if IRKind[i] <> IR_STORE_SYM then Continue;
    if not IRTopLevelStmt(i) then Continue;
    { the store's own destination must be one whose generic arm ends with the
      stored value in rax }
    sym := IRA[i];
    if not ReloadElimSym(sym) then Continue;
    { the next thing the top-level loop ACTS on. Its kind decides whether the
      value expression is the first thing it emits — IRStmtFirstEvaluated
      answers that for the kinds it knows (a plain scalar store, a conditional
      branch) and -1 for every other, so a label, a jump, a call, a write or an
      exception boundary ends the run because then something IS emitted in
      between. }
    j := i + 1;
    while (j < IRCount) and not IRTopLevelStmt(j) do Inc(j);
    if j >= IRCount then Continue;
    f := IRStmtFirstEvaluated(j);
    if f < 0 then Continue;
    if IRKind[f] <> IR_LOAD_SYM then Continue;
    if IRA[f] <> sym then Continue;
    IRLoadRedundant[f] := True;
    if PxxDbgWants('a.reload', '*') then
      WriteLn('PXXDBG a.reload marked node ', f, ' sym ', sym, ' ', Syms[sym].Name);
  end;
end;

{ C `return e;` lowers to `Result := e` and an IR_TERMINATE whose epilogue
  reloads Result into rax, which the store has just written from rax. When the
  store is the statement right before that IR_TERMINATE, its value is still in
  rax when the epilogue starts; EmitProcEpilog drops the store and re-extends
  rax (EmitReExtendRax) in place of the reload, provided it emitted nothing
  else first (CodeLen = RetStoreEnd). C only: no C code reads the Result slot.
  A local, non-resident ordinal/pointer slot (ReloadElimSym), so the store is
  plain [rbp+disp] bytes with no fixup to cut back. }
function RetStoreWatchFor(i: Integer): Integer;
var j, sym: Integer;
begin
  RetStoreWatchFor := -1;
  if (OptLevel < 2) or not CProgramMode or (TargetArch <> TARGET_X86_64) then Exit;
  if CurProc < 0 then Exit;
  if not IRTopLevelStmt(i) then Exit;
  sym := IRA[i];
  if sym <> Procs[CurProc].RetSymIdx then Exit;
  if Syms[sym].Kind <> skLocal then Exit;
  if not ReloadElimSym(sym) then Exit;
  j := i + 1;
  while (j < IRCount) and not IRTopLevelStmt(j) do Inc(j);
  if j >= IRCount then Exit;
  if (IRKind[j] <> IR_TERMINATE) or (IRIVal[j] = AN_HALT) then Exit;
  RetStoreWatchFor := sym;
end;

procedure IREmitMachineCode;
var i, lblId, pos, targetOffset, f, procIdx, excSkip, lastNoFallEnd: Integer;
    condNode, cLeft, cRight: Integer;
    cOp: TTokenKind;
    cmpUns, fused, cmpImmOk, jumpIfTrue, testAnd: Boolean;
    w1JccLeftReg: Integer;   { -O3 W1 slice 5: 0 = cLeft is in rax, else r12..r15 }
    w1JccRightKind, w1JccRightReg, w1JccRightOff: Integer;  { -O3 W1 slice 7 }
begin
  CurWriteFd := STDOUT;   { default write target; IR_WRITE/IR_WRITELN override per-statement (fd 2 for StdErr) }
  { DWARF -g: per-body line-row state, reset before any backend runs (each backend
    calls DbgRecordRow in its statement loop). }
  DwarfLastLine := 0;
  DwarfProcFirstRow := True;
  { -1 is "no statement has begun", so a redundant-load mark reached from
    anything emitted before the statement loop (a prologue path) is declined
    rather than trusted on the previous body's leftover value. }
  ReloadRaxCodeLen := -1;
{$ifndef PXX_NO_I386}
  if TargetArch = TARGET_I386 then
  begin
    IREmitMachineCode386;
    Exit;
  end;
{$endif}
{$ifndef PXX_NO_ARM32}
  if TargetArch = TARGET_ARM32 then
  begin
    IREmitMachineCodeArm32;
    Exit;
  end;
{$endif}
{$ifndef PXX_NO_AARCH64}
  if TargetArch = TARGET_AARCH64 then
  begin
    IREmitMachineCodeAarch64;
    Exit;
  end;
{$endif}
  if TargetArch = TARGET_RISCV32 then
  begin
    IREmitMachineCodeRISCV32;
    Exit;
  end;
  if TargetArch = TARGET_XTENSA then
  begin
    IREmitMachineCodeXtensa;
    Exit;
  end;
  if TargetArch = TARGET_WASM32 then
  begin
    { The Exit matters as much as the call. This chain FALLS THROUGH to the
      x86-64 emitter below, so a 7th target without an Exit here gets x86-64
      machine code appended to its own — the loudest possible wrong answer and
      the quietest possible failure. The registration skeleton put an Error
      here for exactly that reason; replacing an Error with a call means the
      Exit is now load-bearing rather than implied.
      feature-a-wasm32-target-registration-skeleton }
    IREmitMachineCodeWasm32;
    Exit;
  end;
  { Clear only the labels this body actually allocated. IRReset zeroes
    IRLabelCount per body and IRNewLabel hands out ids in [0, IRLabelCount),
    so every label id emitted or jumped-to in this body is < IRLabelCount;
    entries >= IRLabelCount are never read. Clearing the full MAX_IR (131072)
    array per body wrote ~1MB and thrashed cache for ~1766 bodies per
    self-compile — this shrinks it to the handful of labels per body with
    byte-identical output. }
  for i := 0 to IRLabelCount - 1 do
    LabelPositions[i] := -1;
  lastNoFallEnd := -1;
  LabelFixupCount := 0;
  RetStoreWatch := -1; RetStoreStart := -1; RetStoreEnd := -1;
  FloatCmpFlagsNode := -1;   { no float compare-into-branch request pending (node 0 is a real node) }
  ScratchDepth := 0;   { -O3 W1 scratch registers all free at body start (balanced Inc/Dec, but never trust a prior body's aborted state) }

  { The ALLOCA BASE slot, reserved only for a body that contains an IR_ALLOCA
    and written HERE because here is the one place rsp is provably the bottom
    of the fixed frame: the parser's prologue has run, nothing is pushed, and
    no alloca has fired yet. The frame grows by one qword and PatchProcPrologue
    -- which runs after this whole body is emitted -- reserves it.

    A body with no alloca keeps X64AllocaBaseOff = 0 and emits nothing at all,
    so its code is byte-identical to before the slot existed. That is every
    Pascal body, which is exactly why the self-host fixedpoint says nothing
    about this change either way. Model: the block comment above
    EmitSaveCallerRspX64. }
  X64AllocaBaseOff := 0;
  for i := 0 to IRCount - 1 do
    if (IRKind[i] = IR_ALLOCA) and (X64AllocaBaseOff = 0) then
    begin
      { the base, then three qwords above it where IR_ALLOCA parks rdx, r10
        and r11 while it moves the live expression stack (frame slots, not
        the red zone: a kernel has none) }
      FrameSize := AlignTo(FrameSize + 32, 8);
      X64AllocaBaseOff := -FrameSize;
      EmitB($48); EmitB($89); EmitB($A5); EmitI32(X64AllocaBaseOff);  { mov [rbp+base], rsp }
    end;

  { ONE ALIGNMENT FOR THE WHOLE C BODY instead of one per call: from here
    rsp is a 16-aligned base and the assembler counts what is pushed below
    it (X64DepthAdd, asmtext.inc). `leave` restores rsp from rbp, so the
    epilogue does not care. Only where the call arms read it: a C body
    (CBodyCompiling), with no alloca (that moves the base), that makes a call
    (a leaf needs no alignment), and not for Windows (its adapters keep their
    own realignment). }
  X64DepthOn := False;
  X64KnownDepth := -1;
  if CBodyCompiling and (TargetKernel <> KERNEL_WINDOWS) and (X64AllocaBaseOff = 0) and
     not PxxDbgEnabled('x.realign') then
  begin
    for i := 0 to IRCount - 1 do
      if (IRKind[i] = IR_CALL) or (IRKind[i] = IR_CALL_IND) or (IRKind[i] = IR_VIRTUAL_CALL) then
        X64DepthOn := True;
    if X64DepthOn then
    begin
      EmitAsmX64(['and rsp, -16']);
      X64KnownDepth := 0;
      X64RspCheck := PxxDbgEnabled('x.rspcheck');
      X64DepthDbg := PxxDbgEnabled('x.depth');
    end;
  end;

  { Nil-init hidden owning locals synthesised for materialised managed-string
    arguments. They are created during this body's IR lowering, after the
    parser's prologue zero-init pass, so they would otherwise hold stale stack
    bytes and the first store's release-of-old would free garbage. Main-program
    temps are skGlobal (BSS, already zeroed), so only in-proc skLocal needs it. }
  { PXXDBG a.htemp -- every symbol this walk iterates, with the three fields
    that decide whether it gets its prologue zero. Added chasing a promo temp
    that IS flagged at its mint site (ir.inc IRPromoTempSlot, the only AllocVar
    of a promo type) and still reached the epilogue's PXXPromoClear holding
    stale stack bytes. }
  if PxxDbgEnabled('a.htemp') and (CurProc >= 0) then
  begin
    { Print the WALK'S OWN BOUNDS first, then a window that deliberately starts
      BELOW ScopeBase. Iterating only the walk's range cannot distinguish "the
      symbol is present and its flag is False" from "the symbol is outside the
      range and was never visited" -- the two candidate causes predict exactly
      those two different rows, and a probe drawn from the walk's own range
      returns whichever one you were already looking at. `in=` is the
      discriminator. (franks-5b caught this in the probe before it was built.) }
    WriteLn('PXXDBG a.htemp RANGE proc=', Procs[CurProc].Name,
            ' scopebase=', Procs[CurProc].ScopeBase,
            ' symcount=', SymCount);
    for i := 0 to SymCount - 1 do
      if i >= Procs[CurProc].ScopeBase - 24 then
      WriteLn('PXXDBG a.htemp sym=', i,
              ' in=', Ord(i >= Procs[CurProc].ScopeBase),
              ' name=[', Syms[i].Name, ']',
              ' tk=', Ord(Syms[i].TypeKind),
              ' kind=', Ord(Syms[i].Kind),
              ' htemp=', Ord(SymIsHiddenArgTemp[i]),
              ' off=', Syms[i].Offset);
  end;
  if CurProc >= 0 then
    for i := Procs[CurProc].ScopeBase to SymCount - 1 do
      if SymIsHiddenArgTemp[i] and (Syms[i].Kind = skLocal) then
      begin
        if (Syms[i].TypeKind = tyRecord) and not Syms[i].IsArray and
           (RecSize(SymTR[i].RecId) > TARGET_PTR_SIZE) then
        begin
          { Managed-record temp (e.g. a hidden aggregate-result dest): zero the
            full record so every managed field starts nil, not just the first
            qword. }
          EmitZeroLocalSlotForTarget(i, RecSize(SymTR[i].RecId));
          if PxxDbgEnabled('a.htemp') then
            WriteLn('PXXDBG a.htemp STORE sym=', i, ' off=', Syms[i].Offset,
                    ' form=record');
        end
        else if (not Syms[i].IsArray) and
                (TypeStorageSize(Syms[i].TypeKind, SymTR[i].RecId) < 8) then
        begin
          { A NARROW temp (a print() argument that is a plain Integer) sits
            4-aligned with its neighbour four bytes above, and a qword store
            zeroed the neighbour: a def returning a Variant got its hidden
            result pointer's low half wiped by `print(1)` and SIGSEGVed in the
            epilogue's copy-out (`def d(): print(1); return None`, pre-existing,
            made common when a def that falls off the end began returning None).
            Zero exactly the slot, as EmitZeroLocalSlotForTarget's own note
            warns. }
          EmitZeroLocalSlotForTarget(i, TypeStorageSize(Syms[i].TypeKind, SymTR[i].RecId));
          if PxxDbgEnabled('a.htemp') then
            WriteLn('PXXDBG a.htemp STORE sym=', i, ' off=', Syms[i].Offset,
                    ' form=narrow');
        end
        else if (not Syms[i].IsArray) and
                (TypeStorageSize(Syms[i].TypeKind, SymTR[i].RecId) > 8) and
                (TypeStorageSize(Syms[i].TypeKind, SymTR[i].RecId) <= 16) then
          { WIDER than a register: a 16-byte promo temp {tag, payload} is
            zero only through this prologue store (the negative wide literal
            `-2**70` lowers to `0 - x` over a FRESH temp), and one register's
            store left the payload as stack garbage. See the riscv32 walker. }
        begin
          EmitZeroLocalSlotForTarget(i, TypeStorageSize(Syms[i].TypeKind, SymTR[i].RecId));
          if PxxDbgEnabled('a.htemp') then
            WriteLn('PXXDBG a.htemp STORE sym=', i, ' off=', Syms[i].Offset,
                    ' form=wide');
        end
        else
        begin
          EmitAsmX64(['mov qword [rbp+%], 0', Syms[i].Offset]);
          { Reported from INSIDE the walk, so the table answers "was a store
            emitted for this symbol" directly instead of by inference from the
            flag. The pre-walk enumeration above can say a row was VISITED and
            still-flagged; only this line can say a store came out. Without it,
            "no store anywhere" is indistinguishable from a probe that never
            prints stores -- and the row that proves it can is the OTHER promo
            temp in the same frame, which does get zeroed. (franks-5b: the
            outcome `in=1 htemp=1` is a third mechanism neither candidate
            predicts, and it reads as the recycling row unless the flag and the
            store are both on the line.) }
          if PxxDbgEnabled('a.htemp') then
            WriteLn('PXXDBG a.htemp STORE sym=', i, ' off=', Syms[i].Offset,
                    ' form=qword');
        end;
      end;

  { Safety net for lowering temps the flag missed: an UNNAMED managed skLocal
    (str-method-chain / ternary result, etc.) whose init lives on a branch a run
    may skip would otherwise be freed uninitialised at the epilogue (decq on
    stale stack bytes -> SIGSEGV, or a corrupted value). Nil it here. Scoped to
    UNNAMED (Name='') UNFLAGGED AnsiString/Variant temps: the compiler's own
    hidden temps are all flagged (handled above), so it emits nothing extra here
    and the self-host fixedpoint stays byte-identical. Only what the optimizer
    minted: the pass before it did the others (IRTempsZeroedTo). }
  if CurProc >= 0 then
    for i := Procs[CurProc].ScopeBase to SymCount - 1 do
      if (i >= IRTempsZeroedTo) and (Syms[i].Kind = skLocal) and (Syms[i].Name = '') and
         not Syms[i].IsArray and not SymIsHiddenArgTemp[i] then
      begin
        if Syms[i].TypeKind = tyAnsiString then
          EmitAsmX64(['mov qword [rbp+%], 0', Syms[i].Offset])
        else if Syms[i].TypeKind = tyVariant then
        begin
          EmitAsmX64(['mov qword [rbp+%], 0', Syms[i].Offset]);
          EmitAsmX64(['mov qword [rbp+%], 0', Syms[i].Offset + 8]);
        end;
      end;

  X64VcScan;
  for i := 0 to IRCount - 1 do
  begin
    { a label is reached from elsewhere too; a condition may be a float compare }
    if (X64VcN > 0) and ((IRKind[i] = IR_LABEL) or (IRKind[i] = IR_JUMP_IF_FALSE) or (IRKind[i] = IR_JUMP)) then X64VcFlush(False);
    DbgRecordRow(i);   { DWARF -g line table }
    if X64DepthOn then X64KnownDepth := 0;   { a statement row starts at the base }
    { CodeLen as this statement begins — the redundant-load arm compares against
      it to confirm the load really is the first thing emitted here. }
    ReloadRaxCodeLen := CodeLen;
    if IRKind[i] <> IR_TERMINATE then
      RetStoreEnd := -1;   { only the statement right before the return's epilogue may leave it set }
    if IRKind[i] = IR_STORE_SYM then RetStoreWatch := RetStoreWatchFor(i);
    case IRKind[i] of
      IR_LABEL:
        begin
          lblId := Integer(IRIVal[i]);
          if (lblId >= 0) and (lblId < MAX_IR) then
            LabelPositions[lblId] := CodeLen;
          X64ReExtEnd := -1;      { a jump lands here: see EmitReExtendRax }
          X64CallCdqeEnd := -1;
        end;

      IR_JUMP_INDIRECT:
        begin
          { `goto *expr': evaluate the address into rax, then `jmp rax` (FF E0).
            No fixup and no label -- which is the half that makes the
            reachability walk in ir.inc load-bearing, since nothing here records
            where control went. }
          IREmitNode(IRA[i]);
          if CRetpoline then
          begin
            { jmp [rip+slot], which the object writer makes a direct jmp }
            EmitB($FF); EmitB($25);
            EmitRetpolineSlot('__x86_indirect_thunk_rax');
          end
          else
          begin
            EmitB($FF); EmitB($E0);
          end;
        end;

      IR_JUMP:
        begin
          lblId := IRA[i];
          if LabelPositions[lblId] <> -1 then
          begin
            EmitB($E9);
            EmitI32(LabelPositions[lblId] - (CodeLen + 4));
          end
          else
          begin
            EmitB($E9);
            if LabelFixupCount >= MAX_IR then Error('label fixup overflow');
            LabelFixupPos[LabelFixupCount] := CodeLen;
            LabelFixupTarget[LabelFixupCount] := lblId;
            Inc(LabelFixupCount);
            EmitI32(0);
          end;
        end;

      IR_JUMP_IF_FALSE:
        begin
          lblId := IRA[i];
          condNode := JifPeel(IRB[i], jumpIfTrue);
          fused := False;
          if (OptLevel >= 1) and (TargetArch <> TARGET_I386) and
             (IRKind[condNode] = IR_BINOP) and CmpFusible(condNode) then
          begin
            { -O1 compare-into-branch fusion (x86-64): evaluate the comparison's
              operands into rax/rcx exactly as IR_BINOP would (reusing the -O1
              leaf-const / leaf-sym direct-load forms), emit the bare `cmp`, then
              jump to the label on the INVERTED condition (branch taken when the
              comparison is FALSE). Drops the setcc/movzx/test the generic path
              would emit before the jz.

              MUST MOVE TOGETHER WITH IRStmtFirstEvaluated's IR_JUMP_IF_FALSE
              arm — it mirrors THIS chain (not IR_BINOP's) to decide whether a
              reload in the condition is redundant. }
            cLeft := IRA[condNode];
            cRight := IRB[condNode];
            { -O2 cmp-immediate: `cmp rax, imm32` exists, so a constant right
              operand needs no register at all. The `mov rcx, imm32` this
              replaces sign-extends its immediate to 64 bits exactly as opcode
              3D does, so signed and unsigned comparisons both keep their
              meaning. A compiler compares against a literal constantly -- token
              kinds, character ranges, array bounds -- and CaseEqual's inner
              loop alone paid it four times per character. }
            cmpImmOk := (OptLevel >= 2) and (IRKind[cRight] = IR_CONST_INT) and
                        (IRIVal[cRight] >= -2147483648) and
                        (IRIVal[cRight] <= 2147483647);
            { -O3 W1 slice 5, branch twin of the value form above. Same guard
              (CmpFusible on condNode), same reasoning: this whole block lowers
              to a bare cmp + jcc, so a resident left can be read in place. Set
              only for the two arms that reach the cmp with the left still
              untouched -- the push/pop arm below evaluates cRight between, and
              cRight there may contain calls that mutate the left symbol. }
            w1JccLeftReg := 0;
            w1JccRightKind := W1CMP_NONE; w1JccRightReg := 0; w1JccRightOff := 0;
            if (OptLevel >= 3) and (IRKind[cLeft] = IR_LOAD_SYM) and
               (cmpImmOk or LeafSymRcxLoadable(cRight)) then
              w1JccLeftReg := ResidentRegOf(IRA[cLeft]);
            { `(x & m) == 0` / `!= 0`, m a constant in [0, 2^31): `test rax, m`
              on x sets ZF exactly as `and rax, m; cmp rax, 0` does, so the and
              and the compare are one instruction (a kernel's flag tests:
              `if (f->flags & X)`, Rainyday 0158). }
            testAnd := cmpImmOk and (w1JccLeftReg = 0) and (IRIVal[cRight] = 0) and
                       ((IRC[condNode] = Ord(tkEq)) or (IRC[condNode] = Ord(tkNeq))) and
                       (IRKind[cLeft] = IR_BINOP) and (IRC[cLeft] = Ord(tkAnd)) and
                       (IRB[cLeft] >= 0) and (IRKind[IRB[cLeft]] = IR_CONST_INT) and
                       (IRIVal[IRB[cLeft]] >= 0) and (IRIVal[IRB[cLeft]] <= 2147483647) and
                       not TypeIsInt128(IntToTypeKind(IRTk[cLeft])) and
                       not TypeIsInt128(IntToTypeKind(IRTk[IRA[cLeft]]));
            if testAnd then
              IREmitNode(IRA[cLeft])
            else if cmpImmOk then
            begin
              if w1JccLeftReg = 0 then IREmitNode(cLeft);
            end
            else if IRKind[cRight] = IR_CONST_INT then
            begin
              IREmitNode(cLeft);
              if (IRIVal[cRight] >= -2147483648) and (IRIVal[cRight] <= 2147483647) then
                begin EmitB($48); EmitB($C7); EmitB($C1); EmitI32(Integer(IRIVal[cRight])); end
              else
                begin EmitB($48); EmitB($B9); EmitI64(IRIVal[cRight]); end;
            end
            else if LeafSymRcxLoadable(cRight) then
            begin
              if w1JccLeftReg = 0 then IREmitNode(cLeft);
              { -O3 W1 slice 7: read the right operand in place where the cmp can
                address it, instead of staging it through rcx. }
              w1JccRightKind := W1CmpRightInPlace(cRight, cLeft, w1JccRightReg, w1JccRightOff);
              if w1JccRightKind = W1CMP_NONE then EmitLoadVarRcx(IRA[cRight]);
            end
            else if (OptLevel >= 2) and (not InLValueWrite) and
                    ((IRKind[cLeft] = IR_CONST_INT) or
                     (LeafSymRcxLoadable(cLeft) and ScratchSafeSubtree(cRight))) then
            begin
              { -O2 W1 mirror on the fused-compare operands (promoted from -O3 2026-07-11) — same legality
                argument as the IR_BINOP site (const left reorders freely;
                leaf-sym left needs a side-effect-free right). }
              IREmitNode(cRight);
              EmitB($48); EmitB($89); EmitB($C1);                  { mov rcx, rax }
              if IRKind[cLeft] = IR_CONST_INT then
                MovRaxImm(IRIVal[cLeft])
              else
                EmitLoadVar(IRA[cLeft]);
            end
            else if (OptLevel >= 3) and (not InLValueWrite) and
                    (ScratchDepth < 2) and ScratchSafeSubtree(cRight) then
            begin
              { -O3 W1 scratch on the fused-compare operands. }
              IREmitNode(cLeft);
              if ScratchDepth = 0 then
                begin EmitB($49); EmitB($89); EmitB($C0); end      { mov r8, rax }
              else
                begin EmitB($49); EmitB($89); EmitB($C1); end;     { mov r9, rax }
              Inc(ScratchDepth);
              IREmitNode(cRight);
              Dec(ScratchDepth);
              EmitB($48); EmitB($89); EmitB($C1);                  { mov rcx, rax }
              if ScratchDepth = 0 then
                begin EmitB($4C); EmitB($89); EmitB($C0); end      { mov rax, r8 }
              else
                begin EmitB($4C); EmitB($89); EmitB($C8); end;     { mov rax, r9 }
            end
            else if (OptLevel >= 3) and (not InLValueWrite) and
                    CsScratchOn and (CsDepth < 2) then
            begin
              { -O3 W1 callee-saved scratch on the fused-compare operands. }
              IREmitNode(cLeft);
              if CsDepth = 0 then
                begin EmitB($49); EmitB($89); EmitB($C4); end      { mov r12, rax }
              else
                begin EmitB($49); EmitB($89); EmitB($C5); end;     { mov r13, rax }
              Inc(CsDepth);
              IREmitNode(cRight);
              Dec(CsDepth);
              EmitB($48); EmitB($89); EmitB($C1);                  { mov rcx, rax }
              if CsDepth = 0 then
                begin EmitB($4C); EmitB($89); EmitB($E0); end      { mov rax, r12 }
              else
                begin EmitB($4C); EmitB($89); EmitB($E8); end;     { mov rax, r13 }
            end
            else
            begin
              IREmitNode(cLeft); EmitB($50); X64DepthAdd(8);       { push rax }
              IREmitNode(cRight); EmitB($48); EmitB($89); EmitB($C1); EmitB($58); { mov rcx,rax; pop rax }
              X64DepthAdd(-8);
            end;
            if testAnd then
              begin EmitB($48); EmitB($A9); EmitI32(Integer(IRIVal[IRB[cLeft]])); end  { test rax, imm32 }
            else if cmpImmOk then
              EmitCmpLeftImm32(w1JccLeftReg, Integer(IRIVal[cRight]))  { cmp rax|rN, imm32 }
            else if w1JccRightKind = W1CMP_REG then
              EmitCmpLeftReg(w1JccLeftReg, w1JccRightReg)              { cmp rax|rN, rM }
            else if w1JccRightKind = W1CMP_MEM then
              EmitCmpLeftMemRbp(w1JccLeftReg, w1JccRightOff)           { cmp rax|rN, [rbp+off] }
            else if w1JccRightKind = W1CMP_M32 then
              EmitCmpLeftMemRbp32(w1JccLeftReg, w1JccRightOff)         { cmp eax|rNd, [rbp+off] }
            else
              EmitCmpLeftRcx(w1JccLeftReg);                            { cmp rax|rN, rcx }
            cmpUns := TypeCompareUnsigned(IntToTypeKind(IRTk[cLeft]), IntToTypeKind(IRTk[cRight]));
            cOp := IntToTokenKind(IRC[condNode]);
            EmitB($0F);   { two-byte jcc, inverted (jump when comparison is FALSE) }
            if jumpIfTrue then
            begin
              { peeled `(cmp) == 0`: jump when the comparison is TRUE }
              if cmpUns then
                case cOp of
                  tkEq:  EmitB($84);   { je  }
                  tkNeq: EmitB($85);   { jne }
                  tkLt:  EmitB($82);   { jb  }
                  tkLe:  EmitB($86);   { jbe }
                  tkGt:  EmitB($87);   { ja  }
                  tkGe:  EmitB($83);   { jae }
                end
              else
                case cOp of
                  tkEq:  EmitB($84);   { je  }
                  tkNeq: EmitB($85);   { jne }
                  tkLt:  EmitB($8C);   { jl  }
                  tkLe:  EmitB($8E);   { jle }
                  tkGt:  EmitB($8F);   { jg  }
                  tkGe:  EmitB($8D);   { jge }
                end;
            end
            else if cmpUns then
              case cOp of
                tkEq:  EmitB($85);   { == false -> jne }
                tkNeq: EmitB($84);   { != false -> je  }
                tkLt:  EmitB($83);   { <  false -> jae }
                tkLe:  EmitB($87);   { <= false -> ja  }
                tkGt:  EmitB($86);   { >  false -> jbe }
                tkGe:  EmitB($82);   { >= false -> jb  }
              end
            else
              case cOp of
                tkEq:  EmitB($85);   { == false -> jne }
                tkNeq: EmitB($84);   { != false -> je  }
                tkLt:  EmitB($8D);   { <  false -> jge }
                tkLe:  EmitB($8F);   { <= false -> jg  }
                tkGt:  EmitB($8E);   { >  false -> jle }
                tkGe:  EmitB($8C);   { >= false -> jl  }
              end;
            if LabelPositions[lblId] <> -1 then
              EmitI32(LabelPositions[lblId] - (CodeLen + 4))
            else
            begin
              if LabelFixupCount >= MAX_IR then Error('label fixup overflow');
              LabelFixupPos[LabelFixupCount] := CodeLen;
              LabelFixupTarget[LabelFixupCount] := lblId;
              Inc(LabelFixupCount);
              EmitI32(0);
            end;
            fused := True;
          end;
          if (not fused) and (OptLevel >= 1) and (TargetArch = TARGET_X86_64) and
             (IRKind[condNode] = IR_BINOP) and
             ((IRC[condNode] = Ord(tkEq)) or (IRC[condNode] = Ord(tkNeq)) or
              (IRC[condNode] = Ord(tkLt)) or (IRC[condNode] = Ord(tkLe)) or
              (IRC[condNode] = Ord(tkGt)) or (IRC[condNode] = Ord(tkGe))) then
          begin
            { float compare-into-branch: ask IR_BINOP's float arm to stop at
              ucomisd and branch on the flags, instead of setcc/setnp/and/
              movzx/test/jz. Any other arm that lowers this node ignores the
              request (FloatCmpFlagsDone stays False) and rax holds the 0/1
              result as before. Branch taken when the comparison is FALSE:
                ==  ZF=0 or PF=1           jne L; jp L
                !=  ZF=1 and PF=0          jp over; je L
                <,<= (operands swapped)    jbe L / jb L
                >, >=                      jbe L / jb L
              (unordered sets ZF=PF=CF=1, so jbe/jb take it: false, as IEEE
              wants for every relation but !=.) }
            FloatCmpFlagsDone := False;
            FloatCmpFlagsNode := condNode;
            IREmitNode(condNode);
            FloatCmpFlagsNode := -1;
            if FloatCmpFlagsDone then
            begin
              FloatCmpFlagsDone := False;
              cOp := IntToTokenKind(IRC[condNode]);
              { jumpIfTrue (a peeled `(cmp) == 0`): == and != trade their
                two forms, and ja/jae replace jbe/jb (false on unordered). }
              if ((cOp = tkEq) and not jumpIfTrue) or ((cOp = tkNeq) and jumpIfTrue) then
              begin
                { jump when NOT equal-and-ordered }
                EmitJccToLabelX64($85, lblId);                      { jne L }
                EmitJccToLabelX64($8A, lblId);                      { jp L }
              end
              else if (cOp = tkEq) or (cOp = tkNeq) then
              begin
                { jump when equal-and-ordered }
                EmitB($7A); pos := CodeLen; EmitB(0);               { jp over the je }
                EmitJccToLabelX64($84, lblId);                      { je L }
                PatchRel8(pos);
              end
              else if jumpIfTrue then
              begin
                if (cOp = tkLt) or (cOp = tkGt) then
                  EmitJccToLabelX64($87, lblId)                     { ja L }
                else
                  EmitJccToLabelX64($83, lblId);                    { jae L }
              end
              else if (cOp = tkLt) or (cOp = tkGt) then
                EmitJccToLabelX64($86, lblId)                       { jbe L }
              else
                EmitJccToLabelX64($82, lblId);                      { jb L }
              { the firing count is what test-core checks: a correctness row
                passes just as well when the fusion never ran }
              if PxxDbgWants('a.fcmpbr', '*') then
                WriteLn(StdErr, 'PXXDBG a.fcmpbr fused in ', Procs[CurProc].Name);
              fused := True;
            end
            else
            begin
              if TypeIsInt128(IntToTypeKind(IRTk[condNode])) then
                begin EmitAsmX64(['or rax, rdx']); end;
              EmitAsmX64(['test rax, rax']);
              if jumpIfTrue then
                EmitJccToLabelX64($85, lblId)                       { jnz L }
              else
                EmitJccToLabelX64($84, lblId);                      { jz L }
              fused := True;
            end;
          end;
          if not fused then
          begin
            IREmitNode(condNode); { evaluate condition -> rax }
            { a 128-bit condition is true when EITHER half is non-zero }
            if TypeIsInt128(IntToTypeKind(IRTk[condNode])) then
              begin EmitAsmX64(['or rax, rdx']); end;
            EmitAsmX64(['test rax, rax']);
            if jumpIfTrue then
              EmitJccToLabelX64($85, lblId)   { jnz: a peeled `(cmp) == 0` }
            else if LabelPositions[lblId] <> -1 then
            begin
              EmitB($0F); EmitB($84); { jz 32-bit rel }
              EmitI32(LabelPositions[lblId] - (CodeLen + 4));
            end
            else
            begin
              EmitB($0F); EmitB($84);
              if LabelFixupCount >= MAX_IR then Error('label fixup overflow');
              LabelFixupPos[LabelFixupCount] := CodeLen;
              LabelFixupTarget[LabelFixupCount] := lblId;
              Inc(LabelFixupCount);
              EmitI32(0);
            end;
          end;
        end;

      IR_EXC_ENTER:
        begin
          lblId := IRA[i];
          { pxx internal ABI: a raise longjmp skips the epilogues of every
            unwound frame, losing their save-iff-used xmm8..13 restores — the
            registers arrive at the landing pad holding whatever the raise
            path left. Snapshot the pool at try-entry (the values every frame
            up-stack expects back) so the landing pad can restore it. The GPR
            residents need no snapshot: r12-r15 are in the setjmp buf. }
          { Does this thread own the gs block? Owner 0 = no libc thread
            pointer to compare against (a static binary, a clone-stub thread),
            so no check. See ExcAdoptAddr. }
          if ExceptionUsed and (ExcAdoptAddr > 0) then  { 0 = never emitted: offset 0 is the entry point }
          begin
            EmitAsmX64([
              'mov rax, gs:[%]', 8 * TLS_SLOT_OWNER_FS,
              'test rax, rax']);
            EmitB($0F); EmitB($84); excSkip := CodeLen; EmitI32(0);   { jz: no owner recorded }
            EmitAsmX64(['cmp rax, fs:[0]']);
            EmitB($0F); EmitB($84); pos := CodeLen; EmitI32(0);       { je: this thread owns it }
            IREmitCodeCall(ExcAdoptAddr);
            Patch32(excSkip, CodeLen - (excSkip + 4));
            Patch32(pos, CodeLen - (pos + 4));
          end;
          FloatPoolSave;
          EmitAsmX64(['sub rsp, %', EXC_FRAME_SIZE]);
          EmitStatusSlotX64(0, BSS_EXC_TOP, False);
          { push, pop: touch where the call of setjmp pushes. A stack that is full
            there faults now, before the unfilled frame is on the chain. }
          EmitAsmX64(['mov [rsp], rax', 'push rax', 'pop rax', 'mov rax, rsp']);
          EmitStatusSlotX64(0, BSS_EXC_TOP, True);
          EmitAsmX64(['lea rdi, [rsp+%]', EXC_JMP_OFFSET]);
          IREmitCodeCall(ExcSetJmpAddr);
          EmitAsmX64(['test eax, eax']);
          if (RcResidentCount > 0) or FxSaveOn then
          begin
            { Resident register caches (r14/r15 regcall residency) are ROLLED
              BACK by the raise longjmp to their try-entry snapshot, while the
              frame slots — the authoritative store — keep any value stored
              inside the protected block. Route the exception landing through
              an inline refresh (reload each resident register from its frame
              slot) before entering the handler, so handler reads never see the
              stale snapshot (bug-a-o2-resident-param-stale-after-longjmp).
              The xmm8..13 pool is restored from the try-entry snapshot (an
              extern-call wrap inside the try may have rewritten the slots,
              but ancestor-owned values are invariant and own residents are
              refreshed from their authoritative frame slots right after).
              rax is dead at the handler label (IR_EXC_MATCH reloads it). }
            EmitB($0F); EmitB($84); excSkip := CodeLen; EmitI32(0);   { jz over the refresh (normal path) }
            { PXXDBG=a.noexcrefresh -- DISCRIMINATOR, diagnostic only. Suppresses
              this refresh so that the three mechanisms which could explain "a
              resident's frame slot is read on the unwind path" produce three
              DIFFERENT values in the handler, instead of one correct one:

                handler sees the LATEST value    -> the registers survived the
                  raise; the refresh is dead code and the exception gate on
                  ResidentSlotIsDead can be deleted outright
                handler sees the TRY-ENTRY value -> ExcLongJmp rolled the
                  register back from the jmp_buf; the refresh is load-bearing
                  and the slot must stay current for anything written inside
                  the protected region
                handler sees $5EEDADAD           -> combined with a.poisonslot:
                  some OTHER reader of the slot exists, and it is not this loop

              Written down because a correctness suite cannot tell "the slot is
              never read" from "the slot is read and happens to hold the right
              value" -- which is why item 3 needed poisoning rather than tests.
              A characterisation that names the reader but not the discriminator
              gets re-derived wrongly by the next holder. }
            if not PxxDbgEnabled('a.noexcrefresh') then
              for f := 0 to RcResidentCount - 1 do
                RegcallRefreshResident(RcResidentSym[f]);
            FloatPoolRestore;
            FloatResidencyRefreshAll;
            if LabelPositions[lblId] <> -1 then
            begin
              EmitB($E9);                                             { jmp handler }
              EmitI32(LabelPositions[lblId] - (CodeLen + 4));
            end
            else
            begin
              EmitB($E9);
              if LabelFixupCount >= MAX_IR then Error('label fixup overflow');
              LabelFixupPos[LabelFixupCount] := CodeLen;
              LabelFixupTarget[LabelFixupCount] := lblId;
              Inc(LabelFixupCount);
              EmitI32(0);
            end;
            Patch32(excSkip, CodeLen - (excSkip + 4));
          end
          else
          if LabelPositions[lblId] <> -1 then
          begin
            EmitB($0F); EmitB($85);
            EmitI32(LabelPositions[lblId] - (CodeLen + 4));
          end
          else
          begin
            EmitB($0F); EmitB($85);
            if LabelFixupCount >= MAX_IR then Error('label fixup overflow');
            LabelFixupPos[LabelFixupCount] := CodeLen;
            LabelFixupTarget[LabelFixupCount] := lblId;
            Inc(LabelFixupCount);
            EmitI32(0);
          end;
        end;

      IR_EXC_MATCH:
        begin
          lblId := IRA[i];
          EmitStatusSlotX64(0, BSS_EXC_CLS, False);
          EmitAsmX64(['cmp rax, %', Integer(IRIVal[i])]);
          if LabelPositions[lblId] <> -1 then
          begin
            EmitB($0F); EmitB($85);
            EmitI32(LabelPositions[lblId] - (CodeLen + 4));
          end
          else
          begin
            EmitB($0F); EmitB($85);
            if LabelFixupCount >= MAX_IR then Error('label fixup overflow');
            LabelFixupPos[LabelFixupCount] := CodeLen;
            LabelFixupTarget[LabelFixupCount] := lblId;
            Inc(LabelFixupCount);
            EmitI32(0);
          end;
        end;

      IR_EXC_MATCH_HIT:
        begin
          lblId := IRA[i];
          EmitStatusSlotX64(0, BSS_EXC_CLS, False);
          EmitAsmX64(['cmp rax, %', Integer(IRIVal[i])]);
          if LabelPositions[lblId] <> -1 then
          begin
            EmitB($0F); EmitB($84);
            EmitI32(LabelPositions[lblId] - (CodeLen + 4));
          end
          else
          begin
            EmitB($0F); EmitB($84);
            if LabelFixupCount >= MAX_IR then Error('label fixup overflow');
            LabelFixupPos[LabelFixupCount] := CodeLen;
            LabelFixupTarget[LabelFixupCount] := lblId;
            Inc(LabelFixupCount);
            EmitI32(0);
          end;
        end;

      IR_CALL:
        begin
          if IRIVal[i] = 1 then
            IREmitNode(i);
        end;

      IR_BLOCK_MEM:
        if IRStmtRoot[i] then IREmitNode(i);

      IR_VIRTUAL_CALL:
        begin
          { Statement-level virtual (procedure) call — result discarded. }
          if IRStmtRoot[i] then
            IREmitNode(i);
        end;

      IR_CALL_IND:
        begin
          { Statement-level indirect (proc-var) call — result discarded. }
          if IRStmtRoot[i] then
            IREmitNode(i);
        end;

      IR_STORE_SYM, IR_STORE_MEM, IR_STORE_DYN, IR_WRITE, IR_WRITELN,
      IR_READLINE, IR_READ_VAR, IR_READ_DISCARD, IR_COPY_REC, IR_COPY_REC_MANAGED, IR_SET_COPY, IR_VAR_STORE,
      IR_SETLEN_DYN, IR_SETLEN_STR, IR_DEFAULT_MEM, IR_ZERO_SYM,
      IR_EXC_LEAVE, IR_RAISE, IR_EXC_STORE, IR_EXC_PARK, IR_EXC_CLEAR, IR_TERMINATE,
      IR_COSWITCH, IR_YIELD, IR_SET_SIGNAL, IR_IO_LOCK, IR_IO_UNLOCK,
      IR_ASM:
        begin
          IREmitNode(i);
        end;
    end;
    { the end of a statement that never falls through: a return's epilogue or
      an unconditional jump. Any later emission or label moves CodeLen or
      claims this spot, which the check after the loop sees. }
    if ((IRKind[i] = IR_TERMINATE) and (IRIVal[i] <> AN_HALT)) or (IRKind[i] = IR_JUMP) then
      lastNoFallEnd := CodeLen;
  end;

  X64BodyEndDeadAt := -1;
  if lastNoFallEnd = CodeLen then
  begin
    X64BodyEndDeadAt := CodeLen;
    for f := 0 to IRCount - 1 do
      if (IRKind[f] = IR_LABEL) and (IRIVal[f] >= 0) and (IRIVal[f] < MAX_IR) and
         (LabelPositions[Integer(IRIVal[f])] = CodeLen) then
      begin
        X64BodyEndDeadAt := -1;
        Break;
      end;
  end;

  { Patch forward jumps }
  for f := 0 to LabelFixupCount - 1 do
  begin
    lblId := LabelFixupTarget[f];
    pos := LabelFixupPos[f];
    targetOffset := LabelPositions[lblId];
    if targetOffset = -1 then Error('Unresolved forward jump in IR codegen');
    Patch32(pos, targetOffset - (pos + 4));
  end;
end;

{ Phase-0 opportunity probe for feature-callconv-register-args. Runs over the
  freshly-lowered IR of one body (CurProc) and tallies register-residency
  eligibility. Pure measurement — no codegen effect. A param is eligible when it
  is a scalar int/ptr, passed by value (not IsRef), not an array/aggregate, and
  its address is never taken in this body (no IR_LEA / IR_SLOTADDR references its
  SymIdx). Address-taken scalar rejects are counted separately so we know how
  many the later addr-taken pass would need to keep in-frame. }
function RegcallScalarType(tk: TTypeKind): Boolean;
begin
  RegcallScalarType :=
    (tk = tyInteger) or (tk = tyBoolean) or (tk = tyChar) or (tk = tyClass) or
    ((tk >= tyInt8) and (tk <= tyNativeUInt)) or (tk = tyPointer);
end;

procedure RegcallMeasureBody;
var pi, k, sy, eligibleHere: Integer;
    addrTaken: Boolean;
begin
  if Procs[CurProc].ParamCount <= 0 then Exit;
  Inc(RegcallProcsWithParams);
  eligibleHere := 0;
  for pi := 0 to Procs[CurProc].ParamCount - 1 do
  begin
    Inc(RegcallTotalParams);
    sy := Procs[CurProc].Params[pi].SymIdx;
    if Procs[CurProc].Params[pi].IsRef then Continue;
    if Procs[CurProc].Params[pi].IsArray then Continue;
    if not RegcallScalarType(Procs[CurProc].Params[pi].TypeKind) then Continue;
    if SymSlotEscapes(sy) then
      Inc(RegcallAddrTaken)
    else
    begin
      Inc(RegcallEligibleParams);
      Inc(eligibleHere);
      { reload/spill traffic this param would no longer touch memory for }
      for k := 0 to IRCount - 1 do
        if ((IRKind[k] = IR_LOAD_SYM) or (IRKind[k] = IR_STORE_SYM)) and (IRA[k] = sy) then
          Inc(RegcallEligibleUses);
    end;
  end;
  if eligibleHere > 2 then Inc(RegcallCapped2, 2) else Inc(RegcallCapped2, eligibleHere);
  if eligibleHere > 5 then Inc(RegcallCapped5, 5) else Inc(RegcallCapped5, eligibleHere);
end;

{ Phase-1 register calling convention (feature-callconv-register-args), -O2 x86-64:
  assign up to 2 eligible scalar-by-value params of CurProc to callee-saved
  r14/r15 and emit the body-entry residency setup (save caller reg -> reserved
  frame slot; load the param value from its frame slot with canonical extension
  into the register). Eligibility = scalar int/ptr, not IsRef/IsArray, address
  never taken in the body (no IR_LEA/IR_SLOTADDR on its SymIdx), and no inline asm
  in the body (asm could clobber r14/r15). The frame slot stays authoritative
  (early prologue spill wrote it; stores dual-write it), so this is a pure read
  cache. Runs after IRVerify (IR complete) and before IROptimize, so it lands at
  the body's start; -O0/-O1 and non-x86-64 leave RcResidentCount at 0. }
{ Is `sy` loaded or stored inside a loop: between a label and a later jump
  (IR_JUMP, or IR_JUMP_IF_FALSE -- a do-while's back edge) that goes to it? }
{ label id -> its first IR position in the function being compiled, -1 when
  none; entries are set and cleared within one RegcallSymUsedInLoop call }
var RegcallLblPos: array of Integer;

{ Linear: it searched from the start for each jump's label and then walked
  the range, quadratic in the function, and gcc's generated gimple-match
  functions spent 83% of a 190 s compile here. Same answer: a jump's label is
  the first label with its id, only a label BEFORE the jump makes a loop,
  and the range runs from the label to the jump, both included. }
function RegcallSymUsedInLoop(sy: Integer): Boolean;
var k, t, id, old, depth: Integer; maxId: Int64; inLoop: array of Integer;
begin
  RegcallSymUsedInLoop := False;
  maxId := -1;
  for k := 0 to IRCount - 1 do
    if (IRKind[k] = IR_LABEL) and (IRIVal[k] > maxId) then maxId := IRIVal[k];
  if maxId < 0 then Exit;   { no label, no loop }
  if maxId >= 64 * 1024 * 1024 then
  begin
    { label ids this large do not occur; the quadratic search stays correct }
    for k := 0 to IRCount - 1 do
      if (IRKind[k] = IR_JUMP) or (IRKind[k] = IR_JUMP_IF_FALSE) then
      begin
        t := -1;
        for id := 0 to k - 1 do
          if (IRKind[id] = IR_LABEL) and (IRIVal[id] = IRA[k]) then begin t := id; Break; end;
        if t < 0 then Continue;
        for id := t to k do
          if ((IRKind[id] = IR_LOAD_SYM) or (IRKind[id] = IR_STORE_SYM)) and (IRA[id] = sy) then
          begin
            RegcallSymUsedInLoop := True;
            Exit;
          end;
      end;
    Exit;
  end;
  if Length(RegcallLblPos) <= maxId then
  begin
    old := Length(RegcallLblPos);
    SetLength(RegcallLblPos, maxId + 1);
    for k := old to maxId do RegcallLblPos[k] := -1;
  end;
  for k := 0 to IRCount - 1 do
    if (IRKind[k] = IR_LABEL) and (IRIVal[k] >= 0) and (RegcallLblPos[IRIVal[k]] < 0) then
      RegcallLblPos[IRIVal[k]] := k;
  { +1 where a loop range starts, -1 just past where it ends }
  SetLength(inLoop, IRCount + 1);
  for k := 0 to IRCount do inLoop[k] := 0;
  for k := 0 to IRCount - 1 do
    if (IRKind[k] = IR_JUMP) or (IRKind[k] = IR_JUMP_IF_FALSE) then
    begin
      id := IRA[k];
      if (id < 0) or (id > maxId) then Continue;
      t := RegcallLblPos[id];
      if (t < 0) or (t >= k) then Continue;
      Inc(inLoop[t]);
      Dec(inLoop[k + 1]);
    end;
  for k := 0 to IRCount - 1 do
    if (IRKind[k] = IR_LABEL) and (IRIVal[k] >= 0) then RegcallLblPos[IRIVal[k]] := -1;
  depth := 0;
  for k := 0 to IRCount - 1 do
  begin
    depth := depth + inLoop[k];
    if (depth > 0) and ((IRKind[k] = IR_LOAD_SYM) or (IRKind[k] = IR_STORE_SYM)) and (IRA[k] = sy) then
    begin
      RegcallSymUsedInLoop := True;
      Exit;
    end;
  end;
end;

{ The argument register still holding param sy (X64ArgIntactSym), or -1:
  only at the code position the SysV spills ended, so nothing has run since. }
procedure X64EmitArgCopy(dst, sy, argReg: Integer);
begin
  if Syms[sy].TypeKind = tyUInt32 then
    EmitAsmX64(['mov %r32, %r32', dst, argReg])     { zero-extends, as mov eax, [slot] }
  else if X64ArgIntactInt32(sy) then
    EmitAsmX64(['movsxd %r64, %r32', dst, argReg])  { as movsxd rax, [slot] }
  else
    EmitAsmX64(['mov %r64, %r64', dst, argReg]);
end;

function X64ArgRegIntact(sy: Integer): Integer;
var k: Integer;
begin
  X64ArgRegIntact := -1;
  if (X64ArgIntactAt < 0) or (X64ArgIntactAt <> CodeLen) then Exit;
  for k := 0 to X64ArgIntactCount - 1 do
    if X64ArgIntactSym[k] = sy then begin X64ArgRegIntact := X64ArgIntactReg[k]; Exit; end;
end;

procedure RegcallAssignResidency;
var pi, k, sy, nextReg, saveOff: Integer;
    addrTaken: Boolean;
    argIntact: Boolean; argReg: Integer;
begin
  RcResidentCount := 0;
  if OptLevel < 2 then Exit;
  if CurProc < 0 then Exit;
  { A C body that says `volatile`: a resident register is a read cache, and
    longjmp restores it to its value at setjmp, so a volatile modified in
    between read back stale (the frame slot had the new value). C requires
    the new one. bug-c-volatile-is-dropped-by-the-lexer }
  if CProgramMode and CBodyMentionsVolatile then Exit;
  { Skip during local typed-const initializer emission: these run as separate
    CompileAST calls BEFORE the main body, and re-emitting the save+load per
    initializer desyncs the single epilogue restore (it would end up restoring a
    param value, not the caller's r14/r15). Residency is assigned once, at the
    main body, with count left at 0 here so the initializers read params from the
    frame. See bug-a-o2-miscompiles-disassembler. }
  if RcSuppressAssign then Exit;
  if TargetArch <> TARGET_X86_64 then Exit;
  { Generators/stackless routines load params from the coroutine instance, not the
    plain register-spill frame model — skip residency for them. }
  if CurProcIsGenerator or CurProcIsStackless then Exit;
  { Inline asm in the body could use r14/r15 as scratch — bail out for the whole proc. }
  for k := 0 to IRCount - 1 do
    if IRKind[k] = IR_ASM then Exit;
  nextReg := 14;
  for pi := 0 to Procs[CurProc].ParamCount - 1 do
  begin
    if RcResidentCount >= 2 then Break;        { r14/r15: the -O2 param POOL, well inside RC_RESIDENT_SLOTS }
    sy := Procs[CurProc].Params[pi].SymIdx;
    if Procs[CurProc].Params[pi].IsRef then Continue;
    if Procs[CurProc].Params[pi].IsArray then Continue;
    if not RegcallScalarType(Procs[CurProc].Params[pi].TypeKind) then Continue;
    addrTaken := SymSlotEscapes(sy);
    if addrTaken then Continue;
    { Only a param a LOOP reads or writes. Residency costs a save, a load and a
      restore, ~15 bytes, and buys 1 byte per use (`mov rax, r14` against
      `mov rax, [rbp-x]`); a plain L1 reload measured free (the regcall
      phase-2 rejection), so outside a loop it was pure size. A three-line
      forwarder paid 26 bytes for it; 6,141 kernel functions restored r14/r15
      (Rainyday pc). PXXDBG=a.rcloop names each param it turns away. }
    if not RegcallSymUsedInLoop(sy) then
    begin
      if PxxDbgWants('a.rcloop', '*') then
        WriteLn(StdErr, 'PXXDBG a.rcloop no-loop ', Procs[CurProc].Name, ' ', Syms[sy].Name);
      Continue;
    end;
    { Reserve a frame slot for the caller's r14/r15 and save it. }
    FrameSize := AlignTo(FrameSize + 8, 8);
    saveOff := -FrameSize;
    argIntact := X64ArgIntactAt = CodeLen;
    if nextReg = 14 then begin EmitAsmX64(['mov [rbp+%], r14', saveOff]); end
    else begin EmitAsmX64(['mov [rbp+%], r15', saveOff]); end;
    if argIntact then X64ArgIntactAt := CodeLen;   { a frame store: rdi..r9 untouched }
    { Load the param value (frame -> rax, canonical extension) BEFORE listing it
      resident, so EmitLoadVar reads the frame slot rather than the register.
      An 8-byte param whose argument register is still intact (nothing ran
      since the spills) is copied from there instead: 3 bytes, not 7. }
    argReg := X64ArgRegIntact(sy);
    if argReg >= 0 then
      X64EmitArgCopy(nextReg, sy, argReg)
    else
    begin
      EmitLoadVar(sy);
      if nextReg = 14 then begin EmitAsmX64(['mov r14, rax']); end
      else begin EmitAsmX64(['mov r15, rax']); end;
    end;
    if argIntact then X64ArgIntactAt := CodeLen;   { rax and r14/r15 only }
    if PxxDbgWants('a.argcopy', '*') then
      WriteLn(StdErr, 'PXXDBG a.argcopy ', Ord(argReg >= 0), ' ', Procs[CurProc].Name, ' ', Syms[sy].Name);
    RcResidentSym[RcResidentCount] := sy;
    RcResidentReg[RcResidentCount] := nextReg;
    RcResidentSaveOff[RcResidentCount] := saveOff;
    Inc(RcResidentCount);
    nextReg := 15;
  end;
end;

{ -O3 W1 callee-saved scratch (x86-64): decide per MAIN body whether to reserve
  r12/r13 as cross-call operand scratch. Runs from CompileAST right after
  RegcallAssignResidency, under the same discipline (see the r14/r15 residency
  re-emit lesson, bug-a-o2-miscompiles-disassembler): suppressed during local
  typed-const initializer emissions so the one-time save + the single epilogue
  restore stay paired. Emits the two frame-slot saves immediately (code lands
  between the prologue/residency saves and the body). Enabled only when the IR
  actually contains a BINOP whose right operand would take the push/pop path
  with a call-bearing subtree — otherwise the body pays nothing. Bodies with
  inline asm bail entirely: user asm may use r12/r13 across statements. }
function CsWouldFire(right: Integer): Boolean;
begin
  CsWouldFire := (IRKind[right] <> IR_CONST_INT) and
                 (not LeafSymRcxLoadable(right)) and
                 (not ScratchSafeSubtree(right));
end;

{ -O3 W2/W3: UNIFIED loop residency — int AND float in one pass (the
  feature-opt-pxx-internal-abi-unified-residency design). Per main body, one
  tally over backward-jump loop ranges ranks scalar locals/params by access
  count; each pick is assigned a free register OF ITS CLASS:

    GPR pool: r12..r15 minus the slots regcall param residency (-O2) already
      claimed — so up to 4 int residents in a body without register params
      (was: fixed r12/r13, max 2). Threshold stays > 3 loop accesses (the
      registers are scarce and the loop-carried store-forward chain is the
      payoff; plain L1 reloads measured as free — the regcall phase-2
      rejection). rbx stays out: it is baked-in scratch across the emitters
      (EmitwriteIntW's div, inline heap-alloc, float-to-str).
    XMM pool: xmm8..xmm13 (pxx internal ABI §5b, callee-saved save-iff-used),
      tyDouble only — a tySingle cache would hold the unrounded double and
      diverge from a frame reload's narrow-then-widen roundtrip. Any loop
      access (count > 0) qualifies: 6 slots, and even a loop-invariant read
      wins from residency.

  Same choke points as regcall residency: EmitLoadVar/EmitLoadVarRcx read the
  register, EmitStoreVar dual-writes + refreshes, EmitProcEpilog restores the
  caller's registers, the IR_EXC_ENTER landing refresh covers the longjmp
  rollback, and the §5b boundary wraps cover extern/indirect/coswitch sites
  for the XMM class. Inline-asm bodies bail (user asm owns its registers).
  Mutually exclusive with the W1 r12/r13 callee scratch: CalleeScratchAssign
  bails when residency claimed the registers (int picks fill lowest-first, so
  any int resident occupies r12). }
{ Is `idx` written anywhere inside a try-protected span of this body?

  This is the axis the -O3 item-3 gate actually turns on, and it is finer than
  the RcProcHasExc gate that stands today. That gate is ENFORCED IN symtab.inc,
  not here: `ResidentSlotIsDead` and `FloatResidentSlotIsDead` each open with
  `if RcProcHasExc then Exit`. This file only sets the flag (UnifiedResidencyAssign
  below) and prints it (the a.resid probe), so a grep confined to ir_codegen.inc
  finds a variable that is assigned and displayed and never tested -- the exact
  shape of a gate someone forgot to wire. It was read that way once; hence this
  sentence. NOTE this function itself is instrumentation for now: the a.resid
  WriteLn is its only consumer. That is not a hole, because the coarse gate is
  strictly STRONGER -- it refuses the whole body, this would refuse only symbols
  written inside the span -- so wiring it can only ever relax, never tighten. A raise longjmps back to the try's
  ExcSetJmp, which restores r12-r15 (aarch64 x19-x28) from the jmp_buf — so a
  resident register is ROLLED BACK to its value at try-entry. If the symbol was
  written inside the protected region, that rolled-back register is stale and
  the frame slot is the only surviving copy: the slot must stay current and the
  landing-pad refresh is load-bearing. If it was written only OUTSIDE, the
  try-entry value IS the current value, the register is already right, and the
  refresh is a no-op. Measured, not argued — PXXDBG=a.noexcrefresh moves exactly
  the written-inside symbols and leaves the written-outside ones alone, within a
  single body (see test_o3_resident_exc's MIX case).

  The span runs from IR_EXC_ENTER to the IR_LABEL it names as its handler, NOT
  to the IR_EXC_LEAVE that closes the protected block. That looks like slop and
  is load-bearing in two places:

    - try/finally lowers its finally body TWICE, once on the normal path after
      IR_EXC_LEAVE and once after the handler label. Ending the span at the
      LEAVE would cover neither copy, and the second copy runs after the
      rollback has already happened.
    - a nested try's whole ENTER..LABEL span lies inside its parent's, so an
      inner HANDLER's stores are correctly seen as inside the outer region.

  Over-approximating is the safe direction: it keeps a dual-write that was not
  strictly needed. Under-approximating loses a value silently, on the unwind
  path, which no test that does not raise can see. Do not "tighten" this to the
  IR_EXC_LEAVE.

  Index ranges work because IRAppend is called in lowering order: the ENTER is
  appended before the protected body is lowered and the handler label after, so
  every node created while lowering that body falls in between. }
function SymWrittenInProtectedSpan(idx: Integer): Boolean;
var e, h, k, lbl: Integer;
begin
  SymWrittenInProtectedSpan := False;
  for e := 0 to IRCount - 1 do
    if IRKind[e] = IR_EXC_ENTER then
    begin
      lbl := IRA[e];
      h := IRCount;                          { unterminated span -> to end of body }
      for k := e + 1 to IRCount - 1 do
        if (IRKind[k] = IR_LABEL) and (Integer(IRIVal[k]) = lbl) then
        begin h := k; Break; end;
      for k := e + 1 to h - 1 do
        if ((IRKind[k] = IR_STORE_SYM) or (IRKind[k] = IR_ZERO_SYM) or
            (IRKind[k] = IR_EXC_STORE)) and (IRA[k] = idx) then
        begin
          SymWrittenInProtectedSpan := True;
          Exit;
        end;
    end;
end;

{ Is the first access to `sy` in this body's IR a store? Then a C local
  needs no entry load into its register: any read that could run before that
  store reads an uninitialised object, indeterminate in the slot and in the
  register alike. The -O3 Rainyday kernel loaded 2,192 residents at entry,
  7 bytes each, mostly locals declared without a value. C bodies only: a
  Pascal local may rely on the prologue's zeroing. }
function ResidentFirstAccessIsStore(sy: Integer): Boolean;
var k: Integer;
begin
  ResidentFirstAccessIsStore := False;
  if not CProgramMode then Exit;
  if CompilingPascalCode then Exit;
  if Syms[sy].Kind <> skLocal then Exit;
  for k := 0 to IRCount - 1 do
    if (IRA[k] = sy) and ((IRKind[k] = IR_LOAD_SYM) or (IRKind[k] = IR_STORE_SYM) or
                          (IRKind[k] = IR_LEA) or (IRKind[k] = IR_SLOTADDR) or
                          (IRKind[k] = IR_ZERO_SYM)) then
    begin
      ResidentFirstAccessIsStore := IRKind[k] = IR_STORE_SYM;
      Exit;
    end;
end;

procedure UnifiedResidencyAssign;
var k, j, t, best, bestCnt, lbl, si, nsyms: Integer;
    argIntact: Boolean; argReg: Integer;
    islot, fslot, nFree, reg, saveOff: Integer;
    FreeGpr: array[0..3] of Integer;
    Counts: array[0..MAX_LOOPSYM_SCAN - 1] of Integer;
    LCounts: array[0..MAX_LOOPSYM_SCAN - 1] of Integer;
    CSyms:  array[0..MAX_LOOPSYM_SCAN - 1] of Integer;
    seen: Boolean;
begin
  FrResidentCount := 0;
  { Before any early exit: the exception landing pad refreshes residents FROM
    their frame slots, so it is the one slot reader that residency cannot see
    through. Anything that stops keeping the slot current must refuse a body
    that has one -- and the two things that do are in symtab.inc, not here:
    ResidentSlotIsDead and FloatResidentSlotIsDead. Conservative default is True. }
  RcProcHasExc := False;
  for k := 0 to IRCount - 1 do
    if IRKind[k] = IR_EXC_ENTER then begin RcProcHasExc := True; Break; end;
  if OptLevel < 3 then Exit;
  if CurProc < 0 then Exit;
  if CProgramMode and CBodyMentionsVolatile then Exit;   { as RegcallAssignResidency: longjmp }
  if RcSuppressAssign then Exit;
  if TargetArch <> TARGET_X86_64 then Exit;
  if CurProcIsGenerator or CurProcIsStackless then Exit;
  for k := 0 to IRCount - 1 do
    if IRKind[k] = IR_ASM then Exit;
  { Free GPR slots: r12..r15 minus regcall-claimed (RegcallAssignResidency ran
    first and may hold params in r14/r15). }
  nFree := 0;
  for reg := 12 to 15 do
  begin
    seen := False;
    for k := 0 to RcResidentCount - 1 do
      if RcResidentReg[k] = reg then seen := True;
    if not seen then begin FreeGpr[nFree] := reg; Inc(nFree); end;
  end;
  { Tally LOAD/STORE_SYM references that sit inside at least one loop range
    (IR_JUMP to an earlier IR_LABEL). Two nested passes over the flat IR:
    outer finds backward jumps, inner credits the accesses in the range. }
  nsyms := 0;
  for k := 0 to IRCount - 1 do
    if IRKind[k] = IR_JUMP then
    begin
      lbl := IRA[k];
      { find the matching earlier label }
      t := -1;
      for j := 0 to k - 1 do
        if (IRKind[j] = IR_LABEL) and (IRIVal[j] = lbl) then begin t := j; Break; end;
      if t < 0 then Continue;
      for j := t to k do
        if (IRKind[j] = IR_LOAD_SYM) or (IRKind[j] = IR_STORE_SYM) then
        begin
          si := IRA[j];
          if si < 0 then Continue;
          seen := False;
          for best := 0 to nsyms - 1 do
            if CSyms[best] = si then
            begin
              Inc(Counts[best]);
              if IRKind[j] = IR_LOAD_SYM then Inc(LCounts[best]);
              seen := True; Break;
            end;
          if (not seen) and (nsyms < MAX_LOOPSYM_SCAN) then
          begin
            CSyms[nsyms] := si; Counts[nsyms] := 1;
            if IRKind[j] = IR_LOAD_SYM then LCounts[nsyms] := 1
            else LCounts[nsyms] := 0;
            Inc(nsyms);
          end;
        end;
    end;
  if nsyms = 0 then Exit;
  { PXXDBG=a.resid — the tally this pass ranks on, before any pick is made.
    The eligibility thresholds below are the whole subject of the -O3
    register-pressure work, and they are invisible in the emitted bytes: a
    local that just missed the cut and one that was never a candidate emit
    identical frame traffic. Print the counts rather than inferring them from
    a disassembly. }
  if PxxDbgEnabled('a.resid') then
    for k := 0 to nsyms - 1 do
    begin
      si := CSyms[k];
      Write('PXXDBG a.resid TALLY proc=', Procs[CurProc].Name,
            ' sym=', Syms[si].Name, ' count=', Counts[k],
            ' loads=', LCounts[k],
            ' type=', Syms[si].TypeKind, ' kind=', Syms[si].Kind);
      if Syms[si].IsArray then Write(' array');
      if SymSlotEscapes(si) then Write(' escapes');
      WriteLn(' freegpr=', nFree);
    end;
  { Ranked selection: repeatedly take the sym with the most loop LOADS whose
    class still has a free register. Within a class the descending order fills
    the lowest register first (r12 before r13, xmm8 before xmm9).
    The rank is LOADS, not accesses, for both classes: residency removes READS,
    while a store dual-writes through a register move and is close to free. So a
    store-heavy resident buys almost nothing and a load-heavy one is the whole
    payoff. Ranking floats on loads was measured against ranking them on total
    accesses (mandelbrot, whose kernel is entirely float): indistinguishable, so
    this takes the simpler rule rather than a per-class split no measurement
    asks for. }
  islot := 0; fslot := 0;
  while (islot < nFree) or (fslot < FR_RESIDENT_MAX) do
  begin
    best := -1; bestCnt := 0;
    for k := 0 to nsyms - 1 do
      if LCounts[k] > bestCnt then
      begin
        si := CSyms[k];
        if Syms[si].IsArray then Continue;
        if not ((Syms[si].Kind = skLocal) or
                ((Syms[si].Kind = skParam) and not Syms[si].IsRef)) then Continue;
        if Syms[si].TypeKind = tyDouble then
        begin
          if fslot >= FR_RESIDENT_MAX then Continue;
        end
        else
        begin
          if islot >= nFree then Continue;
          { Admission is by LOADS, and one is enough. Residency removes READS —
            EmitStoreVar dual-writes, so the frame slot stays authoritative and
            a store costs one extra register move, which is free (it is
            eliminated at rename). The old test was `Counts[k] <= 3` over loads
            AND stores, which ranked a store-heavy local above a load-bearing
            one and, on the ticket's own three-local benchmark, excluded the
            accumulator at exactly 3 accesses while THREE registers sat idle.
            A loop-carried accumulator must never sit in the frame while a GPR
            is free. Measured 1.63x for that one local, 3.10x for the body.
            The bound that remains is the register pool, not a threshold. }
          if LCounts[k] < 1 then Continue;      { int: at least one loop LOAD }
          if not RegcallScalarType(Syms[si].TypeKind) then Continue;
          if ResidentRegOf(si) <> 0 then Continue;
          if RcResidentCount >= RC_RESIDENT_SLOTS then Continue;   { the TABLE bound }
        end;
        if SymSlotEscapes(si) then Continue;
        best := k; bestCnt := LCounts[k];   { same scale the loop above tests }
      end;
    if best < 0 then Break;
    si := CSyms[best];
    Counts[best] := 0;
    LCounts[best] := 0;
    FrameSize := AlignTo(FrameSize + 8, 8);
    saveOff := -FrameSize;
    if Syms[si].TypeKind = tyDouble then
    begin
      { pxx internal ABI, save-iff-used: this body claims xmm(8+fslot), so save
        the caller's register to a reserved frame slot; EmitProcEpilog restores
        it on every return path (same contract as the GPR save below). }
      FrResidentSaveOff[fslot] := saveOff;
      EmitAsmX64(['movsd [rbp+%], %xmm', saveOff, 8 + fslot]);     { save the caller's xmm(8+fslot) }
      { Init the cache from the frame slot (params were spilled by the prologue;
        an uninitialized local is garbage in BOTH places — consistently). }
      EmitAsmX64(['movsd %xmm, [rbp+%]', 8 + fslot, Syms[si].Offset]);
      FrResidentSym[fslot] := si;
      if PxxDbgEnabled('a.resid') then
        WriteLn('PXXDBG a.resid ASSIGN proc=', Procs[CurProc].Name,
                ' sym=', Syms[si].Name, ' reg=xmm', 8 + fslot, ' loads=', bestCnt);
      Inc(fslot);
      FrResidentCount := fslot;
    end
    else
    begin
      reg := FreeGpr[islot];
      argIntact := X64ArgIntactAt = CodeLen;
      EmitAsmX64(['mov [rbp+%], %r64', saveOff, reg]);    { save the caller's r12..r15 }
      if argIntact then X64ArgIntactAt := CodeLen;          { a frame store: rdi..r9 untouched }
      if not ResidentFirstAccessIsStore(si) then
      begin
        argReg := X64ArgRegIntact(si);
        if argReg >= 0 then
          X64EmitArgCopy(reg, si, argReg)                   { the param's own argument register }
        else
        begin
          EmitLoadVar(si);                                  { rax = canonical frame value (register not yet listed) }
          EmitAsmX64(['mov %r64, rax', reg]);
        end;
      end
      else if PxxDbgWants('a.resinit', '*') then
        WriteLn(StdErr, 'PXXDBG a.resinit skip ', Procs[CurProc].Name, ' ', Syms[si].Name);
      if argIntact then X64ArgIntactAt := CodeLen;          { rax and r12..r15 only: rdi..r9 untouched }
      RcResidentSym[RcResidentCount] := si;
      RcResidentReg[RcResidentCount] := reg;
      RcResidentSaveOff[RcResidentCount] := saveOff;
      Inc(RcResidentCount);
      Inc(islot);
      if PxxDbgEnabled('a.resid') then
        WriteLn('PXXDBG a.resid ASSIGN proc=', Procs[CurProc].Name,
                ' sym=', Syms[si].Name, ' reg=r', reg, ' loads=', bestCnt,
                ' exc=', Ord(RcProcHasExc),
                ' excwr=', Ord(SymWrittenInProtectedSpan(si)));
    end;
  end;
end;

{ pxx internal ABI (§5b): reserve this body's 6-slot xmm8..13 pool save area.
  Reserved for EVERY -O3 x86-64 non-asm body (48 frame bytes, zero
  instructions) rather than detecting boundary nodes: emission-level extern
  calls exist with no dedicated IR node (runtime-helper wrappers), so IR
  detection would under-approximate. The wraps themselves (FloatPoolSave /
  FloatPoolRestore) emit only at actual boundary sites. Inline-asm bodies are
  excluded: user asm owns its own register discipline and asmfront's extern
  calls run without a reserved area. }
procedure FloatPoolBoundaryAssign;
var k: Integer;
begin
  FxSaveOn := False;
  { Main program body: statements compile as separate CompileAST calls with no
    per-body frame patch backing late FrameSize growth — a reserved slot there
    writes wild below rbp (test_frozen_string_reentrant -O3 SIGSEGV). Correct
    to skip entirely: main is the call-stack ROOT, so no frame above it can
    hold residents, and main itself never gets residents (CurProc<0 exits the
    assign pass) — there is nothing for a boundary wrap to protect. }
  if CurProc < 0 then Exit;
  if OptLevel < 3 then Exit;
  if RcSuppressAssign then Exit;
  if TargetArch <> TARGET_X86_64 then Exit;
  { --freestanding code has no floats (asmtext refuses an xmm instruction in
    it), so nothing sits in the pool for a wrap to protect -- and the wrap's
    own movq to xmm8..13 is what that refusal then caught: an -O3 kernel
    did not build at all ("float/double arithmetic is not supported" on
    platform.pas's PalDrainPending, an indirect call). Same predicate as the
    refusal, so the appended builtin units keep their wraps. }
  if AsmFreestandingRefusesSSE then Exit;
  for k := 0 to IRCount - 1 do
    if IRKind[k] = IR_ASM then Exit;
  FrameSize := AlignTo(FrameSize + 8 * FR_RESIDENT_MAX, 8);
  FxSaveBase := -FrameSize;
  FxSaveOn := True;
end;

procedure CalleeScratchAssign;
var k: Integer; found, jitDummy: Boolean;
begin
  CsScratchOn := False;
  CsDepth := 0;
  if OptLevel < 3 then Exit;
  if CurProc < 0 then Exit;
  if RcSuppressAssign then Exit;
  if TargetArch <> TARGET_X86_64 then Exit;
  if CurProcIsGenerator or CurProcIsStackless then Exit;
  { r12/r13 already claimed by loop residency for this body — the registers
    are not free scratch there. }
  for k := 0 to RcResidentCount - 1 do
    if RcResidentReg[k] < 14 then Exit;
  for k := 0 to IRCount - 1 do
    if IRKind[k] = IR_ASM then Exit;
  found := False;
  for k := 0 to IRCount - 1 do
    if (IRKind[k] = IR_BINOP) and CsWouldFire(IRB[k]) then
    begin found := True; Break; end;
  if not found then
    for k := 0 to IRCount - 1 do
      if (IRKind[k] = IR_JUMP_IF_FALSE) and (IRKind[JifPeel(IRB[k], jitDummy)] = IR_BINOP) and
         CmpFusible(JifPeel(IRB[k], jitDummy)) and CsWouldFire(IRB[JifPeel(IRB[k], jitDummy)]) then
      begin found := True; Break; end;
  if not found then Exit;
  FrameSize := AlignTo(FrameSize + 8, 8);
  CsSaveOff12 := -FrameSize;
  FrameSize := AlignTo(FrameSize + 8, 8);
  CsSaveOff13 := -FrameSize;
  EmitAsmX64([
    'mov [rbp+%], r12', CsSaveOff12,
    'mov [rbp+%], r13', CsSaveOff13]);
  CsScratchOn := True;
end;

{ Phase-0 opportunity probe for feature-inline-routines / auto-inline. Records the
  current body's size + leaf/early-exit/addr-taken-param facts, and counts direct
  internal call sites per target proc. Pure measurement. }
{ Does this body make a call whose target cannot be named? IR_VIRTUAL_CALL
  goes through a vtable slot and IR_CALL_IND through a value; neither yields an
  edge any call graph here can hold, so a forward walk from this body is
  incomplete and must say so rather than return a confident NO.

  A SEPARATE SCAN rather than two lines inside InlineMeasureBody, which already
  visits every node and already tests both opcodes. That loop runs only under
  --measure-inline, so a flag set there would be False in every ordinary build;
  and it tallies InlineCallSites, which feeds inlining, so enabling it to serve
  a query would let the query change the program under measurement. See
  ProcBodyUnresolvedCall in defs.inc. }
procedure RecordUnresolvedCalls;
var k: Integer;
begin
  if (CurProc < 0) or (CurProc >= Length(ProcBodyUnresolvedCall)) then Exit;
  ProcBodyUnresolvedCall[CurProc] := False;
  for k := 0 to IRCount - 1 do
    if (IRKind[k] = IR_VIRTUAL_CALL) or (IRKind[k] = IR_CALL_IND) then
    begin
      ProcBodyUnresolvedCall[CurProc] := True;
      Exit;
    end;
end;

procedure InlineMeasureBody;
var k, pi, sy, tgt: Integer;
begin
  ProcBodyCompiled[CurProc] := True;
  ProcBodyIRNodes[CurProc] := IRCount;
  ProcBodyMakesCall[CurProc] := False;
  ProcBodyEarlyExit[CurProc] := False;
  ProcBodyAddrTakenParam[CurProc] := False;
  for k := 0 to IRCount - 1 do
  begin
    if (IRKind[k] = IR_CALL) or (IRKind[k] = IR_VIRTUAL_CALL) or (IRKind[k] = IR_CALL_IND) then
      ProcBodyMakesCall[CurProc] := True;
    if (IRKind[k] = IR_TERMINATE) and (IRIVal[k] <> AN_HALT) then
      ProcBodyEarlyExit[CurProc] := True;
    { direct internal call site → tally against the target proc }
    if (IRKind[k] = IR_CALL) and (IRA[k] >= 0) and (IRA[k] < ProcCount) then
    begin
      tgt := IRA[k];
      if not (ProcExternal[tgt] or ProcCdecl[tgt]) then
        Inc(InlineCallSites[tgt]);
    end;
  end;
  { addr-taken param: any IR_LEA/IR_SLOTADDR on one of this proc's param syms }
  for pi := 0 to Procs[CurProc].ParamCount - 1 do
  begin
    sy := Procs[CurProc].Params[pi].SymIdx;
    if SymSlotEscapes(sy) then ProcBodyAddrTakenParam[CurProc] := True;
  end;
end;

{ Report the inline opportunity. `eligible@N` = leaf (makes no call), single-exit,
  no addr-taken param, not external/cdecl/variadic/generator/stackless, body <= N
  IR nodes. `sites@N` sums the direct call sites that target such procs — the
  calls auto-inline would replace with a spliced body. Reported at 3 size budgets. }
procedure InlineMeasureSummary;
var p, totalSites: Integer;
    eStrict, sStrict, eNoExit, sNoExit, eNoAddr, sNoAddr, eLoose, sLoose: Integer;
    baseOk: Boolean;
begin
  totalSites := 0;
  eStrict := 0; sStrict := 0; eNoExit := 0; sNoExit := 0;
  eNoAddr := 0; sNoAddr := 0; eLoose := 0; sLoose := 0;
  for p := 0 to ProcCount - 1 do
  begin
    totalSites := totalSites + InlineCallSites[p];
    if not ProcBodyCompiled[p] then Continue;
    if ProcBodyIRNodes[p] > 12 then Continue;         { fixed @12 budget for the breakdown }
    if ProcBodyMakesCall[p] then Continue;            { leaf only (all variants) }
    baseOk := (not ProcExternal[p]) and (not ProcCdecl[p]) and (not ProcVariadic[p]) and
              (not ProcIsGenerator[p]) and (not ProcIsStackless[p]);
    if not baseOk then Continue;
    { strict: also single-exit AND no addr-taken param }
    if (not ProcBodyEarlyExit[p]) and (not ProcBodyAddrTakenParam[p]) then
      begin Inc(eStrict); sStrict := sStrict + InlineCallSites[p]; end;
    { relax early-exit only (keep no-addr-taken) }
    if (not ProcBodyAddrTakenParam[p]) then
      begin Inc(eNoExit); sNoExit := sNoExit + InlineCallSites[p]; end;
    { relax addr-taken only (keep single-exit) }
    if (not ProcBodyEarlyExit[p]) then
      begin Inc(eNoAddr); sNoAddr := sNoAddr + InlineCallSites[p]; end;
    { loose: leaf + size + base only }
    Inc(eLoose); sLoose := sLoose + InlineCallSites[p];
  end;
  writeln(StdErr, 'INLINE-MEASURE: procs=', ProcCount, ' total-direct-call-sites=', totalSites, ' (budget @12 IR nodes, leaf-only)');
  writeln(StdErr, 'INLINE-MEASURE: strict(single-exit+no-addr) procs=', eStrict, ' sites=', sStrict);
  writeln(StdErr, 'INLINE-MEASURE: relax-early-exit           procs=', eNoExit, ' sites=', sNoExit);
  writeln(StdErr, 'INLINE-MEASURE: relax-addr-taken           procs=', eNoAddr, ' sites=', sNoAddr);
  writeln(StdErr, 'INLINE-MEASURE: loose(leaf+size only)      procs=', eLoose, ' sites=', sLoose);
end;

{ PXXDBG=a.ast:<proc> — the routine's AST as a tree, before lowering.

  STRUCTURAL, not pretty-printed: kind and type-kind are numbers. There are 127
  AN_ constants and no name table for them; adding one would be a second list to
  keep in step with the constants, which is the drift PXXDBG=help was
  deliberately designed out of. A number that is always right beats a name that
  silently goes stale — read the AN_ constants in defs.inc alongside. }
procedure AstDumpTree(node, depth: Integer);
var i: Integer; pad: AnsiString;
begin
  if node < 0 then Exit;
  pad := '';
  for i := 1 to depth do pad := pad + '  ';
  WriteLn('PXXDBG a.ast ', pad, '#', node,
          ' kind=', ASTKind[node], ' tk=', ASTTk[node],
          ' ival=', ASTIVal[node], ' line=', ASTLine[node], ':', ASTFile[node]);
  if depth > 40 then Exit;             { a malformed tree must not hang the dump }
  { The dump must show the TREE, not the payload read as one -- an AN_ASM
    would otherwise print an unrelated subtree as its own children. }
  AstDumpTree(ASTChildLeft(node), depth + 1);
  AstDumpTree(ASTChildRight(node), depth + 1);
end;

procedure ThreadVarRewriteRange;
{ Turn every reference to a `threadvar` into a dereference of its address inside
  the calling thread's TLS block, IN PLACE, before anything lowers it.

  WHY A REWRITE AND NOT AN ADDRESSING MODE. The census in
  feature-p-threadvar-is-not-supported-at-any-scope counted the four candidate
  doors and none of them is one: ~80 AllocNode(AN_IDENT) sites in the Pascal
  frontend, 449 IR_LOAD_SYM/IR_STORE_SYM/IR_LEA appends in ir.inc, 42
  EmitGlobRef calls in this file alone times seven backends, and 175 `Kind =
  skGlobal` tests tree-wide. A rule spelled at any of those fails by an ABSENT
  COPY -- the site nobody edits keeps building a plain global reference, and on
  the skGlobal route it is worse than that, because those sites are written `if
  Kind = skGlobal then <absolute> else <rbp-relative>` and a fourth kind lands
  in the `else` as a LOCAL. A plausible wrong address in the current frame.

  So the door is the one place that exists: the node is rewritten into a shape
  the compiler already handles everywhere. AN_DEREF is a first-class lvalue --
  assignment, `@`, a var parameter, a field, an index all already route their
  address through IRLowerAddress's AN_DEREF arm -- so nothing downstream needs
  to know the word "threadvar" at all. That is the same argument
  normalise-dont-special-case.md makes: reach the construct through a shape that
  already works instead of growing a second path that will stay broken.

  IN PLACE, so every parent's pointer to this node stays valid and no parent
  fixup exists to get wrong. Only four slots change; Line/File are deliberately
  KEPT, so a diagnostic about the reference still points at the source the user
  wrote rather than at a node the compiler invented.

  THE WATERMARK IS THE ARENA FLOOR, AND "NODES ARE ONLY EVER APPENDED" IS FALSE.
  That was the first version of this routine and it was wrong in a way worth
  recording, because it looked right and it failed on ONE statement: the AST
  arena is ROLLED BACK per statement (`ASTNodeCount := ASTArenaFloor`, twelve
  sites), so node INDICES ARE REUSED. A plain high-water mark therefore skips
  any statement whose tree is SMALLER than the previous one's -- and after a
  `uses palthread`, whose unit bodies had pushed the count high, the very first
  statement of the main body was exactly that. `mine := 7` compiled as a store
  to the symbol's unused BSS slot, the next statement was rewritten correctly,
  and the program printed 0 then 8. Measured 2026-09-09: `dummy := 1` in front
  of it made it pass, which is the tell -- a defect that moves when you add an
  unrelated line is about node numbering, not about the feature.

  So the range is [ASTArenaFloor .. ASTNodeCount), plus whatever of the
  PERMANENT region below the floor has not been swept yet. Nodes below the floor
  are never recycled, so one sweep of them is enough and the watermark carries
  that progress; nodes at or above it are volatile and are swept every time. The
  `min` with the floor covers a floor that MOVES UP (declaration-time nodes
  become permanent -- pasparser_decl.inc raises it) and, defensively, one that
  moves down, which only the NilPy frontend does.

  FREE WHEN THE PROGRAM DECLARES NONE, which is every program that existed
  before this feature: TlsUserUsed is 0 and the routine returns on the first
  line. }
var i, sym, addrNode: Integer;
begin
  if (TlsUserUsed = 0) and not ElfTlsUsed then Exit;
  if ThreadVarRewriteHigh > ASTArenaFloor then ThreadVarRewriteHigh := ASTArenaFloor;
  { THE INLINE RESERVE IS NOT THIS ROUTINE'S TO TOUCH, and leaving it out is a
    correctness rule rather than a saving. [0..INLINE_AST_RESERVE) holds the
    inliner's RETAINED bodies, which are PERMANENT; the address node this
    routine mints comes from AllocNode, which allocates in the per-body region
    ABOVE the floor -- volatile, rolled back per statement, index recycled. A
    permanent parent pointing at a recycled child is a plausible wrong address,
    and that is the shape the call site faulted on. ThreadVarRewriteHigh starts
    at 0, so without this clamp the FIRST call swept the whole reserve.

    What keeps the reserve free of threadvar references is the other half of
    the same fix, at the door that puts things there: InlineExprSimple refuses
    to retain a body that reads a threadvar. The two fail differently on
    purpose -- if that guard ever develops a hole, the reference stays a plain
    global read and the value is wrong, which a fixture can see; before, it
    became a dangling parent, which only a fault could show and only sometimes.
    bug-a-a-threadvar-in-a-units-implementation-section-silently-reads-zero }
  if ThreadVarRewriteHigh < INLINE_AST_RESERVE then
    ThreadVarRewriteHigh := INLINE_AST_RESERVE;
  i := ThreadVarRewriteHigh;
  while i < ASTNodeCount do
  begin
    if ASTKind[i] = AN_IDENT then
    begin
      sym := ASTIVal[i];
      { a C array keeps its symbol; IRAppend redirects its address }
      if (sym >= 0) and (sym < SymCount) and
         (((SymTlsOffset[sym] >= 0) and not CTlsReachedByAddress(sym)) or
          (SymElfTls[sym] and not CElfTlsByAddress(sym))) then
      begin
        addrNode := AllocNode(AN_TLSBASE);
        ASTTk[addrNode]   := Ord(tyPointer);
        if SymElfTls[sym] then
        begin
          { the symbol rides in ASTSLen, which lowers to IR_TLSBASE's ival }
          ASTIVal[addrNode] := 0;
          ASTSLen[addrNode] := -(sym + 1);
        end
        else
        begin
          ASTIVal[addrNode] := SymTlsOffset[sym];
          if TlsVarByLibc then ASTSLen[addrNode] := 2;
        end;
        ASTLine[addrNode] := ASTLine[i];
        ASTFile[addrNode] := ASTFile[i];
        ASTKind[i]  := AN_DEREF;
        ASTLeft[i]  := addrNode;
        { ASTRight IS DELIBERATELY NOT TOUCHED, and the reason is an instrument
          rather than an opinion: test/ast_slot_writes.expected -- the census
          tools/ast_slot_overloads.py keeps -- records every write to ASTLeft /
          ASTRight per node kind across the whole compiler, and it has NO
          `AN_IDENT Right` line at all. An AN_IDENT's Right is therefore always
          AllocNode's -1 already, so clearing it would add nothing except a bare
          integer literal written into a slot the overload table calls a CHILD,
          which is the exact shape that census's second arm exists to flag. If a
          future path ever does write Right on an AN_IDENT, the census reports
          it as a new line and this comment is what connects the two. }
        { the symbol index has no meaning on an AN_DEREF, and -1 is what every
          reader of ASTIVal that is not guarded by kind treats as "none" }
        ASTIVal[i]  := -1;
        { the address is base+constant and can never be nil, so the {$NILCHECKS}
          site class this node now belongs to has nothing to test. Cleared rather
          than left at whatever StmtNChecks was when the IDENT was born: that
          value described a pointer the user wrote, and this is not one. }
        ASTNilChk[i] := 0;
      end;
    end;
    Inc(i);
  end;
  { ...only the PERMANENT progress is kept. Banking ASTNodeCount here is the bug
    described above: the volatile tail is gone by the next call. }
  ThreadVarRewriteHigh := ASTArenaFloor;
  if ThreadVarRewriteHigh < INLINE_AST_RESERVE then
    ThreadVarRewriteHigh := INLINE_AST_RESERVE;
end;

procedure IREmitOwnedParamRetain(sym: Integer);
var procIdx, first, seq: Integer;
begin
  if Syms[sym].IsArray then procIdx := FindProc('PXXDynArrayIncRef')
  else procIdx := FindProc('PXXStrIncRef');
  if procIdx < 0 then
    Error('compiler error: by-value managed parameter `' + Syms[sym].Name
          + '` needs PXXStrIncRef/PXXDynArrayIncRef (builtinheap not loaded)');
  { The handle is read THROUGH THE SLOT'S ADDRESS, not by IR_LOAD_SYM: i386
    refuses a load of an array symbol outright ("arrays not yet supported"),
    and a slot address plus a pointer-sized load is a shape every backend
    lowers for every kind. }
  first := IRAppend(IR_ARG,
             IRAppend(IR_LOAD_MEM,
               IRAppend(IR_SLOTADDR, sym, -1, -1, 0, Ord(tyPointer)),
               -1, -1, 0, Ord(tyPointer)),
             -1, -1, 0, Ord(tyPointer));
  seq := IRAppendCall(procIdx, first, -1, Ord(tyUnknown));
  IRIVal[seq] := 1;   { statement: emit for effect }
end;

procedure CompileAST(node: Integer);
var iZeroTmp, iZeroC0, iZeroC1, k: Integer;
begin
  { Once a diagnostic has been RECOVERED, stop lowering. The claim that "nothing
    poisoned can reach codegen" rested on the driver's ErrCount halt, and that
    halt is after ParseProgram -- but bodies are lowered AS THEY ARE PARSED, so
    a poisoned symbol reached IR lowering long before it. `SetLength(NoVar, 3)`
    died on the FATAL `SetLength expects a string variable in IR codegen`,
    reported at the routine's `end` line, and took the rest of the file's
    diagnostics with it: fpc listed six names, pxx listed three and that.

    Skipping is safe and is the whole fix, because the compile has already
    failed -- the driver halts on ErrCount before any output, so there is
    nothing this emission could still be for. And when ErrCount is 0 this is not
    reached at all, so the self-host fixedpoint is untouched by construction.
    feature-a-error-does-not-halt-so-a-parse-can-be-speculative }
  if ErrCount > 0 then Exit;
  if (CurProc >= 0) and PxxDbgWants('a.ast', Procs[CurProc].Name) then
  begin
    WriteLn('PXXDBG a.ast ', Procs[CurProc].Name);
    AstDumpTree(node, 0);
  end;
  { BEFORE IRReset, and before anything asks this tree a question: every
    `threadvar` reference becomes a dereference of its per-thread address here,
    so no consumer below ever meets a threadvar SYMBOL. See the routine. }
  ThreadVarRewriteRange;
  PyShareRewrite(node);      { Nil Python --threadsafe: variables several threads have }
  IRReset;
  { ENTRY HALF OF OWNED VALUE PARAMS: take the callee's reference first thing,
    so copy-on-write sees the caller's reference as a second one and a rebind
    has something of its own to release. The exit half is the scope-exit sweep
    (SymReleasedAtScopeExit). See SymOwnedValueParam for the bug this closes.
    A missing helper is REFUSED, never skipped: the sweep would still release,
    and an unmatched release frees the caller's value. }
  if CurProc >= 0 then
    for iZeroTmp := 0 to Procs[CurProc].ParamCount - 1 do
      if SymOwnedValueParam(Procs[CurProc].Params[iZeroTmp].SymIdx) then
        IREmitOwnedParamRetain(Procs[CurProc].Params[iZeroTmp].SymIdx);
  { A RESULT RECORD WITH Initialize/Finalize STARTS AS THE CALLER'S DESTINATION.
    FPC's Result aliases the caller's slot, which the caller initialised (a
    per-call-site temp, see CollectManagedResultTemps) or which is the assigned
    variable itself, so `Result.id` reads 0 or x's old value before the body
    writes it. pxx's Result is a local copied out at return; copying the
    destination IN at entry gives the body the same starting value. A raw copy
    on purpose: the copy-out is raw too, so ownership just passes through, and
    FPC runs no Copy/AddRef here either. NOT for a record with ARC fields: a
    raw duplicate of the destination's string or interface would be released
    twice, so that shape keeps its fresh local.
    bug-a-a-managed-record-function-result-runs-neither-initialize-nor-finalize }
  if (CurProc >= 0) and (ProcAggregateDestSym[CurProc] >= 0) and
     (ABIX64SysVRet(CurProc, iZeroC0, iZeroC1) <= 0) and
     (Procs[CurProc].RetType = tyRecord) and (Procs[CurProc].RetSymIdx >= 0) and
     (RecHasScopeManagementOp(ProcRetRecId[CurProc]) or
      RecContainsManagementOp(ProcRetRecId[CurProc], 0)) and
     not RecordHasManagedFields(ProcRetRecId[CurProc]) then
    IRAppend(IR_COPY_REC,
      IRAppend(IR_LEA, Procs[CurProc].RetSymIdx, -1, -1, 0, Ord(tyPointer)),
      IRAppend(IR_LOAD_SYM, ProcAggregateDestSym[CurProc], -1, -1, 0, Ord(tyPointer)),
      -1, RecSize(ProcRetRecId[CurProc]), Ord(tyRecord));
  IRLowerAST(node);
  { THE LANDING-PAD GATE, ASKED WHERE IT CAN SEE THE ANSWER. IRLowerAST has just
    minted this body's hidden argument temps as Syms[] entries, and no machine
    code for the body has been emitted yet -- the two conditions the question
    needs, and neither holds in the prologue where it used to be asked. See
    ProcCleanupFrameWanted in defs.inc for the leak this closes. }
  if ProcCleanupFrameWanted then
  begin
    ProcCleanupFrameWanted := False;
    if (CurProc >= 0) and ProcHasManagedLocalCleanup(CurProc, -1) then
    begin
      EmitProcCleanupFrameEnterForTarget(ProcCleanupFrameLatePatch);
      ProcExceptionCleanupFrameActive := True;
      ProcCleanupFrameLateArmed := True;
    end;
  end;
  { Nil the HIDDEN MANAGED LOCALS this body's parse/lowering minted — the
    `as`-cast interface temp from IRMaterializeIntfCast, the for-in container
    temp ParseForInNodeAST materialises for `for x in obj.Items`, and every other
    unnamed local created after the prologue's EmitManagedLocalsZeroInit already
    ran. They miss that pass, yet every managed kind's store arm and the
    scope-exit cleanup RELEASE them — so an unwritten (or first-written) slot is
    released as if the stale stack bytes under it were a live handle.

    This used to be scoped to COM interfaces, on the reasoning that a single
    pointer is a cheap store. That scoping is exactly what left the for-in
    container temp out: its very first IR_STORE_SYM releases the "old" handle,
    and when the frame garbage there was a live heap pointer the block's
    refcount was decremented by a name that never owned it. It presented as an
    aarch64-only wrong ANSWER (test_forin_member_access printing 41 for 30+12)
    because only that target's frame layout happened to leave a live pointer in
    the slot — with a stack-dirtying routine in front of the call, every target
    reproduces it. Same shape, and the same red herring, as
    bug-a-a-local-array-of-interfaces-is-not-zero-initialised.

    ManagedLocalZeroBytes is the shared answer to "which kinds, how far" — one
    table, not a per-caller subset.

    A SymIsHiddenArgTemp temp is skipped: the per-backend walker at the head of
    each IREmitMachineCode still owns those, and doing them here too doubled
    every such store — 112 KB on the compiler's own code, ~1.2%, for no change
    in behaviour. Folding those six copies into this pass instead was tried and
    reverted (see 3dfc53cbb); until that is measured properly, the flagged half
    keeps its proven owner and this pass covers the half nobody had.

    No watermark, matching the two passes it sits beside: an unnamed temp does
    not outlive the statement that minted it, so re-scanning from ScopeBase is
    both safe and what they already do.
    bug-a-a-for-in-container-temp-is-not-zero-initialised }
  if CurProc >= 0 then
    for iZeroTmp := Procs[CurProc].ScopeBase to SymCount - 1 do
      if (Syms[iZeroTmp].Kind = skLocal) and (Syms[iZeroTmp].Name = '') and
         not SymIsHiddenArgTemp[iZeroTmp] then
        EmitZeroFrameSlot(Syms[iZeroTmp].Offset, ManagedLocalZeroBytes(iZeroTmp));
  IRTempsZeroedTo := SymCount;
  { NilPy: nil every tyClass local this proc has minted since the last
    statement (named comprehension targets, hidden desugar temps, handler
    binders — all created after the prologue zero-init pass). Same placement
    trick as the COM-temp pass above: the stores land at the head of this
    statement's code, so a release inside the statement (or at scope exit)
    never reads stale stack bytes. Watermarked so a local is nil'd exactly
    once — re-zeroing would wipe values across statements
    (feature-nilpy-object-reclamation slice 4). }
  if NilPyUserCode and (CurProc >= 0) then
  begin
    if PyZeroedProc <> CurProc then
    begin
      PyZeroedProc := CurProc;
      PyZeroedUpTo := Procs[CurProc].ScopeBase;
      if PyPrologueBase <> Procs[CurProc].ScopeBase then PyPrologueTo := 0;
    end;
    for iZeroTmp := PyZeroedUpTo to SymCount - 1 do
      { a flagged temp is zeroed by the backend's walker, an unnamed one just
        above when the shared table has its kind: a def had each Variant temp
        zeroed three times }
      if (Syms[iZeroTmp].Kind = skLocal) and
         (not Syms[iZeroTmp].IsArray) and (not Syms[iZeroTmp].IsRef) and (not SymIsHiddenArgTemp[iZeroTmp]) and
         (((Syms[iZeroTmp].Name <> '') and (iZeroTmp >= PyPrologueTo)) or (ManagedLocalZeroBytes(iZeroTmp) = 0)) then
      begin
        if Syms[iZeroTmp].TypeKind = tyClass then
          EmitZeroFrameSlot(Syms[iZeroTmp].Offset, TARGET_PTR_SIZE)
        else if Syms[iZeroTmp].TypeKind = tyAnsiString then
          { A managed STRING local minted after the prologue has exactly the
            same hazard as the class and variant ones below, and was the one
            kind this pass did not cover. `for ch in s` over a string local
            inside a def mints both `ch` and the desugar's hidden `__py_c`, and
            the loop's first store released whatever the frame happened to
            hold — the same `decq -0x10(%rax)` the variant note below records.
            It only bit when the frame layout put those slots on non-zero
            bytes, which is why adding any other local made it disappear
            (bug-nilpy-printing-the-loop-var-of-a-str-local-in-a-function-segfaults). }
          EmitZeroFrameSlot(Syms[iZeroTmp].Offset, TARGET_PTR_SIZE)
        else if Syms[iZeroTmp].TypeKind = tyVariant then
          { A VARIANT temp minted during LOWERING has the same hazard as the
            class locals above, and PyInitVariantLocals only ran at the
            prologue: a temp created inside a branch the run skips is never
            assigned, and the scope-exit clear then reads its stale bytes as a
            live tag+payload. Observed as `decq -0x10(%rax)` with rax = 80 —
            a page margin released as if it were an object — when
            songformatter's renderer took the branch that materialises one.
            16 bytes: the tag AND the payload, or the clear reads a live tag
            over a stale pointer. }
          EmitZeroFrameSlot(Syms[iZeroTmp].Offset, 16)
        else if TypeIsPromoInt(Syms[iZeroTmp].TypeKind) then
          { A PROMOTABLE INT temp is {tag, payload} exactly like a variant,
            and its first store clears the old contents -- PXXPromoClear
            releases a heap-tier tag's payload. A NAMED one minted while
            lowering (`low, high = 1, len(marks) - 1` mints __py_unp_N) is
            covered by neither the unnamed-temp pass above nor the prologue,
            so it held stack garbage, and lekkerzeilen's `_upper` crashed in
            PXXPromoSubInt as soon as an unrelated change in a caller left a
            heap-looking tag on the stack under it. }
          EmitZeroFrameSlot(Syms[iZeroTmp].Offset, ManagedLocalZeroBytes(iZeroTmp));
      end;
    PyZeroedUpTo := SymCount;
  end;
  IRVerify;
  if MeasureRegcall and (CurProc >= 0) then RegcallMeasureBody;
  if MeasureInline and (CurProc >= 0) then InlineMeasureBody;
  if ProcBodyUnresolvedValid and (CurProc >= 0) then RecordUnresolvedCalls;
  RegcallAssignResidency;
  { -O1+ shared-IR optimization pipeline (see ir.inc / IROptimize). Gated here
    so -O0 emits the raw lowering byte-identically; runs after IRVerify (on
    validated IR) and before IRDump so `--dump-ir` shows the optimized form. }
  if OptLevel >= 1 then IROptimize;
  { After IROptimize so the fire-scan sees the final IR (inline splices can add
    call-bearing BINOPs); still before IREmitMachineCode so the r12/r13 saves
    land ahead of the body code. }
  PaScanCount := 0;   { per-body addr-taken verdict cache (regcall phase 3) }
  UnifiedResidencyAssign;
{$ifndef PXX_NO_AARCH64}
  { --freestanding on aarch64 is -mgeneral-regs-only, as on x86-64: the FP/SIMD
    registers hold the interrupted program's state, and a kernel links no
    soft-float. The x86 refusal reads the SSE text asmtext emits; this
    backend emits words (and keeps literal pools in .text), so the same
    question is asked of the IR instead -- a float-typed node in the user's
    own code is refused, with the same predicate (the appended builtin units
    stay exempt, -msse2's CGccHardFloat asks for float on purpose). Integer
    code here uses no FP/SIMD register at all, measured: struct copies,
    zeroing loops and returns of a 72-byte struct.
    feature-aarch64-kernel-mode-codegen (item 2) }
  if (TargetArch = TARGET_AARCH64) and AsmFreestandingRefusesSSE then
    for k := 0 to IRCount - 1 do
      if (IRKind[k] <> IR_ASM) and
         ((IRTk[k] = Ord(tySingle)) or (IRTk[k] = Ord(tyDouble)) or (IRTk[k] = Ord(tyExtended))) then
        Error('--freestanding: float/double arithmetic is not supported -- it needs the '
            + 'FP/SIMD registers, which kernel code must leave alone (gcc: -mgeneral-regs-only)');
  UnifiedResidencyAssignA64;
{$endif}
  FloatPoolBoundaryAssign;
{$ifndef PXX_NO_AARCH64}
  FloatPoolBoundaryAssignA64;
{$endif}
  CalleeScratchAssign;
  { Last, because it MIRRORS the emitter's operand order and the residency
    passes above are what decide part of it: a resident sym is excluded, and
    CsScratchOn/ScratchDepth pick BINOP arms the mirror has to agree with. }
  IRMarkRedundantReloads;
  { PXXDBG=a.ir:<proc> — the IR of ONE routine, no rebuild and no wading through
    every body in the program. IRDump already runs per body with CurProc in
    scope, so this is a condition rather than a refactor.

    The program's MAIN BODY has no CurProc and answers to the name `main`, so
    `a.ir:*` covers every body --dump-ir does and `a.ir:main` selects it. Until
    2026-11-19 the gate required CurProc >= 0, `a.ir:*` silently skipped the
    main body while this comment called it --dump-ir, and a program with only a
    main body printed nothing at all. Every match is counted; compiler.pas says
    so when a topic matched no body, so "no match" is no longer the same output
    as "bad flag". bug-a-pxxdbg-a-ir-star-silently-skips-a-program-main-body }
  if DumpIR then
    IRDump
  else if ((CurProc >= 0) and PxxDbgWants('a.ir', Procs[CurProc].Name)) or
          ((CurProc < 0) and PxxDbgWants('a.ir', 'main')) then
  begin
    if CurProc >= 0 then
      WriteLn('PXXDBG a.ir ', Procs[CurProc].Name)
    else
      WriteLn('PXXDBG a.ir main (program body)');
    Inc(PxxDbgIrDumps);
    IRDump;
  end;
  IREmitMachineCode;
end;

{ ===== Scope-exit release of a proc's managed locals, on every target =====

  One procedure with six arms, called from all six of EmitProcEpilog's target
  branches — it used to be six blocks INSIDE those branches, plus the x86-64
  EmitManagedLocalCleanup, and that shape is why the arms drifted: a new managed
  kind was added to whichever branch the reporter's target happened to be, and
  the other five learned about it only when someone diffed them. The dyn-array
  arm reached four backends that way; the static-array-of-string arm reached
  three. Bringing the call sites together does not merge the arms (each is raw
  machine code for its own ABI) but it does put them where a reader sees all six
  at once, and it gives the exception-unwind path ONE thing to call.

  x86-64's arm is EmitManagedLocalCleanup in symtab.inc, unmoved: it is the only
  one that is already a standalone procedure, because the x86-64 proc cleanup
  frame has always needed to call it from two places. }
procedure EmitManagedLocalCleanupForTarget(retSymIdx: Integer);
var i, procIdx, mek: Integer;
    act, a1, a2, a3: Integer;   { the ONE classification -- ScopeExitReleaseAction, symtab.inc }
    jzPatch: Integer;           { the inline nil test's forward branch, per arm }
begin
  { The release-side twin of EmitZeroFrameSlot's arm, and named here for the
    same reason: this chain's final `end` is an unnamed fall-through, and an
    unnamed fall-through is indistinguishable from an unconsidered one. It is
    already a no-op for wasm32 — unlike the zero-init chain, which fell into a
    real x86-64 arm — so this changes nothing and says something.

    wasm32 releases its own managed locals in WasmEmitManagedLocals(release),
    emitted into its own epilogue, because this target writes no Code[] and
    never calls EmitProcEpilog. bug-a-emitzeroframeslot-has-no-wasm32-arm }
  if TargetArch = TARGET_WASM32 then Exit;
  if TargetArch = TARGET_X86_64 then
  begin
    EmitManagedLocalCleanup(retSymIdx);
    Exit;
  end;
  { The stackless-generator skip lives in StacklessPersistentSlotSym (symtab.inc)
    and is applied PER SYMBOL on each arm's loop below, not as a blanket exit
    here. It was a blanket exit for one commit — f891bbe8e, which is what closed
    the "a managed local that survives a yield is released at every yield" hole
    on these five arms — and that version also threw out the step function's
    hidden temps, which are not live state and DO need releasing. The predicate
    says which is which, using the answer AssignStacklessSlots already computed.
    wasm32 exits above and releases in WasmEmitManagedLocals instead; that path
    is UNCHECKED for both halves of this and is named in the tickets. }
{$ifndef PXX_NO_I386}
  if TargetArch = TARGET_I386 then
  begin

    { Release local managed variables before returning }
    if CurProc >= 0 then
    begin
      for i := Procs[CurProc].ScopeBase to SymCount - 1 do
       if not SymSkipScopeExitRelease(i) then
      begin
        if SymReleasedAtScopeExit(i) and (i <> retSymIdx) then
        begin
          act := ScopeExitReleaseAction(i, a1, a2, a3);
          if act = SXR_INTF then
          begin
            { COM/ARC interface local: _Release the held reference (nil-safe). }
            EmitB($8D); EmitB($85); EmitI32(Syms[i].Offset);  { lea eax, [ebp+off] }
            EmitB($50);                                        { push eax   (arg1 = slot) }
            EmitB($B8); EmitI32(SymTR[i].RecId - REC_UCLASS_BASE);  { mov eax, ifaceId }
            EmitB($50);                                        { push eax   (arg2 = id) }
            procIdx := FindProc('PXXIntfRelease');
            if procIdx < 0 then Error('compiler error: PXXIntfRelease not found');
            EmitCallProc(procIdx);
            EmitB($81); EmitB($C4); EmitI32(8);                { add esp, 8 }
          end
          else if act = SXR_ARRIMM then
          begin
          { STATIC array with MANAGED ELEMENTS: release EVERY element at scope
            exit. Without this arm an `array[0..N] of string` either fell into
            the scalar arm below and released element 0 ONLY (i386/arm32, like
            x86-64 did), or was skipped entirely (riscv32) — leaking silently
            and linearly either way. N-D arrays are stored flat, so ArrLen is
            the right count.
            bug-a-local-static-array-of-string-never-released-at-scope-exit }
            procIdx := FindProc('PXXArrayReleaseImmediate');
            if procIdx < 0 then Error('compiler error: PXXArrayReleaseImmediate not found');
            EmitB($8D); EmitB($85); EmitI32(Syms[i].Offset);   { lea eax, [ebp+off] }
            EmitB($50);                                        { push arg0 = &arr }
            EmitB($68); EmitI32(a1);               { push arg1 = count }
            mek := a2;
            EmitB($68); EmitI32(mek);                          { push arg2 = baseKind }
            if mek = 3 then
            begin
              EmitPushDataAddr(-(RECORD_RTTI_DATAREF_BASE + a3));
            end
            else
            begin  { kinds 1/4/5/6: immediate — 0, the interface id, or the
                     element stride. Said "kinds 1/4" until 2026-09-01; the
                     sibling of this arm in symtab.inc carries the measurement. }
              EmitB($68); EmitI32(a3);
            end;
            EmitCallProc(procIdx);
            EmitB($81); EmitB($C4); EmitI32(16);               { add esp, 16 }
          end
          else if act = SXR_STR then
          begin
            { A SCALAR AnsiString local. `not IsArray` is load-bearing: an
              array's TypeKind IS its element kind, so without it a local
              `array of string` was claimed here and its DATA POINTER handed to
              the string releaser — the x86-64 bug
              bug-a-local-dynamic-array-of-string-is-released-as-a-string-handle,
              which i386 and arm32 shared. }
            EmitB($8B); EmitB($85); EmitI32(Syms[i].Offset);   { mov eax, [ebp+off] }
            { INLINE NIL TEST — the i386 twin of EmitManagedLocalCleanup's,
              landed second by the one-backend-per-commit method. Same reason:
              the sweep releases every managed local at every scope exit
              whether or not the path touched it, and 79% of the per-slot cost
              is reaching a callee that immediately finds nil. Measured on
              x86-64 at 4.367 -> 1.886 ns/slot/call (56.8%); NOT re-measured
              here, because every i386 binary in this tree runs under qemu and
              a qemu timing is not a statement about the hardware.

              WHAT IS DIFFERENT FROM x86-64, and it is why this is not a copy:
              the argument goes on the STACK, so the branch skips a push, the
              call AND the stack adjust — twelve bytes rather than five — and
              the test therefore costs 4 bytes per site here against 5 there.
              PatchRel8 measures the real span, so the number is never written
              down; CheckRel8 turns a span that outgrows a signed byte into a
              compile-time refusal rather than a jump into the middle of an
              instruction, which is the failure that file exists for.
              perf-a-every-return-releases-every-managed-local-even-the-untouched-ones }
            EmitB($85); EmitB($C0);                            { test eax, eax }
            EmitB($74); jzPatch := CodeLen; EmitB(0);           { je over the release }
            EmitB($50);                                        { push eax }
            procIdx := FindProc('PXXStrDecRef');
            if procIdx < 0 then Error('compiler error: PXXStrDecRef not found');
            EmitCallProc(procIdx);
            { add esp, 4 }
            EmitB($81); EmitB($C4); EmitI32(4);
            PatchRel8(jzPatch);
          end
          else if act = SXR_VAR then
          begin
            { Variant local: clear (releases any managed payload). arg0 = address.
              i386 had no variant, promotable-int or record arm at all, so each
              was a silent leak per call on this target alone.
              bug-a-scope-exit-release-matrix-has-four-holes-left-on-i386-and-arm32 }
            procIdx := FindProc('PXXVarClear');
            if procIdx < 0 then Error('compiler error: PXXVarClear not found');
            EmitB($8D); EmitB($85); EmitI32(Syms[i].Offset);  { lea eax, [ebp+off] }
            EmitB($50);                                        { push arg0 = &v }
            EmitCallProc(procIdx);
            EmitB($81); EmitB($C4); EmitI32(4);                { add esp, 4 }
          end
          else if act = SXR_OBJ then
          begin
            { NilPy-user class local: drop the binding's reference at scope exit — the
              trigger that actually reclaims (feature-nilpy-object-reclamation
              slice 4). The Pascal callee carries the nil check and the
              population-tag guard, so a Pascal-created instance held here is
              left alone.

              THIS ARM AND THE PXXObjRetain IN THE VARIANT-BOXING STORE MOVE
              TOGETHER. Alone, it drops the local's reference while a variant
              slot holds the object without ever having retained it, and the
              next read through that slot is a use-after-free; the retain alone
              is a bounded leak. All five cross arms lacked it, so only x86-64
              (EmitManagedLocalCleanup, symtab.inc) reclaimed at all.

              The stackless-generator guard this arm needed is now at the
              TOP of this procedure, where it covers every kind rather than
              only this one — see the note beside it.
              bug-a-cross-backends-neither-retain-into-a-variant-nor-release-a-class-local-and-the-two-must-move-together }
            procIdx := FindProc('PXXObjRelease');
            if procIdx >= 0 then
            begin
              EmitB($8B); EmitB($85); EmitI32(Syms[i].Offset);  { mov eax, [ebp+off] }
              EmitB($50);                                        { push arg0 = instance }
              EmitCallProc(procIdx);
              EmitB($81); EmitB($C4); EmitI32(4);                { add esp, 4 }
            end;
          end
          else if act = SXR_PROMO then
          begin
            { Promotable-int local/temp: release a heap-tier payload at scope
              exit (bug-a-runtime-variant-heap-grows-unbounded). }
            procIdx := FindProc('PXXPromoClear');
            if procIdx >= 0 then
            begin
              EmitB($8D); EmitB($85); EmitI32(Syms[i].Offset); { lea eax, [ebp+off] }
              EmitB($50);                                       { push arg0 = &slot }
              EmitCallProc(procIdx);
              EmitB($81); EmitB($C4); EmitI32(4);               { add esp, 4 }
            end;
          end
          else if act = SXR_RECORD then
          begin
            { Record-with-managed-fields local: release each managed field via
              the portable helper. arg0 = record address, arg1 = descriptor.
              COM interface members go through their own pass first — see
              PXXRecordReleaseIntf's note; this target takes no codegen heap
              lock, so the split here is about keeping ONE membership rule for
              the descriptor, not about deadlock. }
            if RecordHasComIntfFields(SymTR[i].RecId) then
            begin
              procIdx := FindProc('PXXRecordReleaseIntf');
              if procIdx >= 0 then
              begin
                EmitB($8D); EmitB($85); EmitI32(Syms[i].Offset);  { lea eax, [ebp+off] }
                EmitB($50);                                        { push arg0 = &rec }
                EmitPushDataAddr(-(RECORD_RTTI_DATAREF_BASE + (SymTR[i].RecId - REC_UCLASS_BASE)));
                EmitCallProc(procIdx);
                EmitB($81); EmitB($C4); EmitI32(8);                { add esp, 8 }
              end;
            end;
            procIdx := FindProc('PXXRecordRelease');
            if procIdx < 0 then Error('compiler error: PXXRecordRelease not found');
            EmitB($8D); EmitB($85); EmitI32(Syms[i].Offset);  { lea eax, [ebp+off] }
            EmitB($50);                                        { push arg0 = &rec }
            EmitPushDataAddr(-(RECORD_RTTI_DATAREF_BASE + (SymTR[i].RecId - REC_UCLASS_BASE)));
            EmitCallProc(procIdx);
            EmitB($81); EmitB($C4); EmitI32(8);                { add esp, 8 }
          end
          else if act = SXR_DYNARR then
          begin
            { LOCAL DYNAMIC ARRAY: element-aware release of the block at scope
            exit. Only x86-64 had this arm; the other four leaked the whole
            allocation on every call — silently, because a leak prints nothing
            and cross-target tests assert printed output.

            Landing it took three attempts, and the reason is the rule: a
            scope-exit release is safe only when EVERY store that can publish a
            handle into this local RETAINS it. There are two such stores, not
            one — `b := a` (IR_STORE_SYM) and `obj.f := a` / a nested target
            (IR_STORE_DYN) — and IR_STORE_DYN was x86-64-only until
            bug-a-named-dynarray-alias-element-crashes-on-every-cross-target
            implemented it here. Releasing before that landed turned a silent
            leak into a double free (measured: aarch64 SIGSEGV, and
            test_dynarray_managed_field_reassign printing 1 0 0 0 0 0).

            UNLOCKED on purpose: EmitAcquireHeapLock is the x86-64 codegen BSS
            spinlock and does not exist on these backends, so there is nothing
            to hold and ManagedElemKindLocked's --threadsafe refusal (which
            exists to avoid re-entering that lock through _Release -> Destroy ->
            FreeMem) does not apply.

            xtensa deliberately still has NO arm: it is the one target that
            keeps the non-retaining IR_STORE_MEM share path, so the retain half
            is genuinely absent there.
            bug-a-no-dyn-array-scope-exit-release-on-four-backends }
            procIdx := FindProc('PXXDynArrayRelease');
            if procIdx < 0 then Error('compiler error: PXXDynArrayRelease not found');
            EmitB($8B); EmitB($85); EmitI32(Syms[i].Offset);  { mov eax, [ebp+off] }
            EmitB($50);                                       { push arg0 = data }
            EmitPushDataAddr(GetOrAllocSymRTTI(i));          { push arg1 = desc }
            EmitCallProc(procIdx);
            EmitB($81); EmitB($C4); EmitI32(8);               { add esp, 8 }
          end;
        end;
      end;
    end;
    Exit;
  end;
{$endif}
{$ifndef PXX_NO_ARM32}
  if TargetArch = TARGET_ARM32 then
  begin

    { Release local managed variables before returning. }
    if CurProc >= 0 then
    begin
      for i := Procs[CurProc].ScopeBase to SymCount - 1 do
       if not SymSkipScopeExitRelease(i) then
      begin
        act := ScopeExitReleaseAction(i, a1, a2, a3);
        if SymReleasedAtScopeExit(i) and (i <> retSymIdx) and
           (act = SXR_INTF) then
        begin
          { COM/ARC interface local: _Release the held reference (nil-safe). }
          EmitLoadVarAddrArm32(i);                     { r0 = interface slot address }
          EmitI32($E92D000E);                          { push {r1,r2,r3} }
          EmitLoadImmArm32(1, SymTR[i].RecId - REC_UCLASS_BASE);   { r1 = interface id }
          procIdx := FindProc('PXXIntfRelease');
          if procIdx < 0 then Error('compiler error: PXXIntfRelease not found');
          EmitCallProc(procIdx);
          EmitI32($E8BD000E);                          { pop {r1,r2,r3} }
        end
        else if SymReleasedAtScopeExit(i) and (i <> retSymIdx) and
                (act = SXR_ARRIMM) then
        begin
          { STATIC array with MANAGED ELEMENTS: release EVERY element at scope
            exit. Without this arm an `array[0..N] of string` either fell into
            the scalar arm below and released element 0 ONLY (i386/arm32, like
            x86-64 did), or was skipped entirely (riscv32) — leaking silently
            and linearly either way. N-D arrays are stored flat, so ArrLen is
            the right count.
            bug-a-local-static-array-of-string-never-released-at-scope-exit }
          procIdx := FindProc('PXXArrayReleaseImmediate');
          if procIdx < 0 then Error('compiler error: PXXArrayReleaseImmediate not found');
          EmitLoadImmArm32(0, Syms[i].Offset);
          EmitI32($E08B0000);                          { add r0, fp, r0 = &arr }
          EmitLoadImmArm32(1, a1);         { r1 = count }
          mek := a2;
          EmitLoadImmArm32(2, mek);                    { r2 = baseKind }
          if mek = 3 then
            EmitLoadDataRefArm32(3,
              -(RECORD_RTTI_DATAREF_BASE + a3))
          else  { kinds 1/4: immediate — 0, or the interface id }
            EmitLoadImmArm32(3, a3);
          EmitCallProc(procIdx);
        end
        else if SymReleasedAtScopeExit(i) and (i <> retSymIdx) and
                (act = SXR_STR) then
        begin
          { `not IsArray`: see the i386 arm — arm32 shared that bug. }
          EmitLoadVarArm32(i);                         { r0 = handle }
          { INLINE NIL TEST — third arm. See EmitManagedLocalCleanup
            (symtab.inc) for why: 79% of the per-slot sweep cost is reaching a
            callee whose first act is this same test. Measured on x86-64 at
            4.367 -> 1.886 ns/slot/call; not re-measured here, because arm32
            runs under qemu in this tree and a qemu timing is about the
            emulator's dispatch.

            CLOBBERING THE FLAGS IS FREE HERE AND THE REASON IS THE ABI, not
            an inspection of the surrounding code: the sequence this branches
            over CONTAINS A CALL, and AAPCS does not preserve the condition
            flags across one. So anything that could be damaged by the `cmp`
            is already damaged on the path that does not take the branch --
            which means it cannot have been live. Same argument as the x86-64
            arm's `test`, under System V.

            THE SPAN IS NOT HAND-COUNTED. It is three instructions today
            (push / bl / pop) but EmitCallProc is free to emit a literal-pool
            form for a far target, and a hardcoded `beq +2` would then land
            inside the sequence it was meant to skip. The displacement
            expression is PatchCodeRefSlot's own arm32 one, character for
            character, so there is ONE spelling of this architecture's
            PC-reads-8-ahead arithmetic in the tree rather than a second that
            drifts. }
          EmitI32($E3500000);                          { cmp r0, #0 }
          jzPatch := CodeLen; EmitI32(0);              { beq over the release }
          EmitI32($E92D000E);                          { push {r1,r2,r3} }
          procIdx := FindProc('PXXStrDecRef');
          if procIdx < 0 then Error('compiler error: PXXStrDecRef not found');
          EmitCallProc(procIdx);
          EmitI32($E8BD000E);                          { pop {r1,r2,r3} }
          Patch32(jzPatch,
                  $0A000000 or ((((CodeLen - jzPatch) div 4) - 2) and $00ffffff));
        end
        else if SymReleasedAtScopeExit(i) and (i <> retSymIdx) and
                (act = SXR_VAR) then
        begin
          { `not IsArray`: an array's TypeKind IS its element kind, so
            `array[0..N] of Variant` was claimed here and cleared element ZERO.
            i386, aarch64, xtensa and riscv32 already carried this guard; arm32
            and x86-64 did not. The array belongs to the general element walk
            above (kind 6). }
          { Variant local: clear (releases any managed payload). r0 = address. }
          EmitLoadVarAddrArm32(i);                     { r0 = variant address }
          EmitI32($E92D000E);                          { push {r1,r2,r3} }
          procIdx := FindProc('PXXVarClear');
          if procIdx < 0 then Error('compiler error: PXXVarClear not found');
          EmitCallProc(procIdx);
          EmitI32($E8BD000E);                          { pop {r1,r2,r3} }
        end
        else if SymReleasedAtScopeExit(i) and (i <> retSymIdx) and
                (act = SXR_OBJ) then
        begin
          { NilPy-user class local: drop the binding's reference at scope exit — the
            trigger that actually reclaims (feature-nilpy-object-reclamation
            slice 4). The Pascal callee carries the nil check and the
            population-tag guard, so a Pascal-created instance held here is
            left alone.

            THIS ARM AND THE PXXObjRetain IN THE VARIANT-BOXING STORE MOVE
            TOGETHER. Alone, it drops the local's reference while a variant
            slot holds the object without ever having retained it, and the
            next read through that slot is a use-after-free; the retain alone
            is a bounded leak. All five cross arms lacked it, so only x86-64
            (EmitManagedLocalCleanup, symtab.inc) reclaimed at all.

            The stackless-generator guard this arm needed is now at the TOP
            of this procedure, where it covers every kind rather than only
            this one — see the note beside it.
            bug-a-cross-backends-neither-retain-into-a-variant-nor-release-a-class-local-and-the-two-must-move-together }
          procIdx := FindProc('PXXObjRelease');
          if procIdx >= 0 then
          begin
            EmitLoadVarAddrArm32(i);                   { r0 = slot address }
            EmitI32($E5900000);                        { ldr r0, [r0] = instance }
            EmitI32($E92D000E);                        { push {r1,r2,r3} }
            EmitCallProc(procIdx);
            EmitI32($E8BD000E);                        { pop {r1,r2,r3} }
          end;
        end
        else if SymReleasedAtScopeExit(i) and (i <> retSymIdx) and
                (act = SXR_PROMO) then
        begin
          { Promotable-int local/temp: release a heap-tier payload at scope exit
            (bug-a-runtime-variant-heap-grows-unbounded). arm32 was the last
            target without this arm once riscv32 got its four.
            bug-a-scope-exit-release-matrix-has-four-holes-left-on-i386-and-arm32 }
          procIdx := FindProc('PXXPromoClear');
          if procIdx >= 0 then
          begin
            EmitLoadVarAddrArm32(i);                   { r0 = slot address }
            EmitI32($E92D000E);                        { push {r1,r2,r3} }
            EmitCallProc(procIdx);
            EmitI32($E8BD000E);                        { pop {r1,r2,r3} }
          end;
        end
        else if SymReleasedAtScopeExit(i) and (i <> retSymIdx) and
                (act = SXR_RECORD) then
        begin
          { Record-with-managed-fields local: release each managed field via the
            portable helper. r0 = record address, r1 = layout descriptor.
            COM interface members first, through their own pass. }
          if RecordHasComIntfFields(SymTR[i].RecId) then
          begin
            procIdx := FindProc('PXXRecordReleaseIntf');
            if procIdx >= 0 then
            begin
              EmitLoadVarAddrArm32(i);
              EmitLoadDataRefArm32(1,
                -(RECORD_RTTI_DATAREF_BASE + (SymTR[i].RecId - REC_UCLASS_BASE)));
              EmitI32($E92D000C);                      { push {r2,r3} }
              EmitCallProc(procIdx);
              EmitI32($E8BD000C);                      { pop {r2,r3} }
            end;
          end;
          EmitLoadVarAddrArm32(i);                     { r0 = record address }
          EmitLoadDataRefArm32(1,
            -(RECORD_RTTI_DATAREF_BASE + (SymTR[i].RecId - REC_UCLASS_BASE)));
          EmitI32($E92D000C);                          { push {r2,r3} }
          procIdx := FindProc('PXXRecordRelease');
          if procIdx < 0 then Error('compiler error: PXXRecordRelease not found');
          EmitCallProc(procIdx);
          EmitI32($E8BD000C);                          { pop {r2,r3} }
        end
        else if SymReleasedAtScopeExit(i) and (i <> retSymIdx) and
                (act = SXR_DYNARR) then
        begin
          { LOCAL DYNAMIC ARRAY: element-aware release of the block at scope
            exit. Only x86-64 had this arm; the other four leaked the whole
            allocation on every call — silently, because a leak prints nothing
            and cross-target tests assert printed output.

            Landing it took three attempts, and the reason is the rule: a
            scope-exit release is safe only when EVERY store that can publish a
            handle into this local RETAINS it. There are two such stores, not
            one — `b := a` (IR_STORE_SYM) and `obj.f := a` / a nested target
            (IR_STORE_DYN) — and IR_STORE_DYN was x86-64-only until
            bug-a-named-dynarray-alias-element-crashes-on-every-cross-target
            implemented it here. Releasing before that landed turned a silent
            leak into a double free (measured: aarch64 SIGSEGV, and
            test_dynarray_managed_field_reassign printing 1 0 0 0 0 0).

            UNLOCKED on purpose: EmitAcquireHeapLock is the x86-64 codegen BSS
            spinlock and does not exist on these backends, so there is nothing
            to hold and ManagedElemKindLocked's --threadsafe refusal (which
            exists to avoid re-entering that lock through _Release -> Destroy ->
            FreeMem) does not apply.

            xtensa deliberately still has NO arm: it is the one target that
            keeps the non-retaining IR_STORE_MEM share path, so the retain half
            is genuinely absent there.
            bug-a-no-dyn-array-scope-exit-release-on-four-backends }
          procIdx := FindProc('PXXDynArrayRelease');
          if procIdx < 0 then Error('compiler error: PXXDynArrayRelease not found');
          { Loaded at POINTER width by hand rather than through
            EmitLoadVarArm32, which sizes by TypeSlotSize(Syms[].TypeKind) — and an
            array's TypeKind is its ELEMENT kind, so `array of Char` would come
            back through an ldrb with the handle's top three bytes gone. That is
            the same truncation EmitLoadVarA64 had. }
          EmitLoadImmArm32(9, Syms[i].Offset);
          EmitI32($E08B9009);                          { add r9, fp, r9 }
          EmitI32($E5990000);                          { ldr r0, [r9] = handle }
          EmitLoadDataRefArm32(1, GetOrAllocSymRTTI(i));  { r1 = desc }
          EmitI32($E92D000C);                          { push {r2,r3} }
          EmitCallProc(procIdx);
          EmitI32($E8BD000C);                          { pop {r2,r3} }
        end;
      end;
    end;
    Exit;
  end;
{$endif}
{$ifndef PXX_NO_AARCH64}
  if TargetArch = TARGET_AARCH64 then
  begin

    { Release local managed variables before returning (mirrors the arm32 arm
      set: COM interface, AnsiString, Variant, record-with-managed-fields).
      Must precede the result load: each call clobbers x0. }
    if CurProc >= 0 then
      for i := Procs[CurProc].ScopeBase to SymCount - 1 do
       if not SymSkipScopeExitRelease(i) then
      begin
        act := ScopeExitReleaseAction(i, a1, a2, a3);
        if SymReleasedAtScopeExit(i) and (i <> retSymIdx) and
           (act = SXR_INTF) then
        begin
          EmitLoadImmA64(9, Syms[i].Offset);
          EmitI32($8B0903A0);  { add x0, x29, x9  (x0 = interface slot address) }
          EmitLoadImmA64(1, SymTR[i].RecId - REC_UCLASS_BASE);   { x1 = interface id }
          procIdx := FindProc('PXXIntfRelease');
          if procIdx < 0 then Error('compiler error: PXXIntfRelease not found');
          EmitCallProc(procIdx);
        end
        else if SymReleasedAtScopeExit(i) and (i <> retSymIdx) and
                (act = SXR_ARRIMM) then
        begin
          { STATIC array with MANAGED ELEMENTS — every arm here guards
            `not IsArray`, so an array of strings/managed records was simply
            SKIPPED and leaked every element at scope exit. Same gap and same
            fix as the x86-64 EmitManagedLocalCleanup arm; N-D arrays are flat
            so ArrLen is the right count.
            bug-a-local-static-array-of-string-never-released-at-scope-exit }
          EmitLoadImmA64(9, Syms[i].Offset);
          EmitI32($8B0903A0);                      { add x0, x29, x9 = &arr }
          EmitLoadImmA64(1, a1);       { x1 = count }
          mek := a2;
          EmitLoadImmA64(2, mek);                  { x2 = baseKind }
          if mek = 3 then
            EmitLoadDataRefA64(3,
              -(RECORD_RTTI_DATAREF_BASE + a3))
          else  { kinds 1/4: immediate — 0, or the interface id }
            EmitLoadImmA64(3, a3);
          procIdx := FindProc('PXXArrayReleaseImmediate');
          if procIdx < 0 then Error('compiler error: PXXArrayReleaseImmediate not found');
          EmitCallProc(procIdx);
        end
        else if SymReleasedAtScopeExit(i) and (i <> retSymIdx) and
                (act = SXR_STR) then
        begin
          EmitLoadVarA64(i);                       { x0 = handle }
          { Inline nil test, ungated, at the release call site. The callee's
            first act is a nil test, so the full call/ret was paid to ask a
            question the caller can answer -- measured on x86-64 at 79% of the
            per-slot cost. perf-a-every-return-releases-every-managed-local

            AARCH64 IS THE ONE ARM THAT NEEDS NO FLAGS ARGUMENT. CBZ tests and
            branches in one instruction without touching NZCV, so the AAPCS
            reasoning the arm32 arm needs -- the skipped sequence contains a
            call, so the flags cannot have been live -- does not arise here,
            and this arm is 4 bytes per site against arm32's 8.

            The span is not hand-counted: EmitCallProc may emit a far form. }
          jzPatch := CodeLen; EmitI32($B4000000);  { cbz x0, past the release }
          procIdx := FindProc('PXXStrDecRef');
          if procIdx < 0 then Error('compiler error: PXXStrDecRef not found');
          EmitCallProc(procIdx);
          Patch32(jzPatch,
                  $B4000000 or ((((CodeLen - jzPatch) div 4) and $7ffff) shl 5));
        end
        else if SymReleasedAtScopeExit(i) and (i <> retSymIdx) and
                (act = SXR_VAR) then
        begin
          { Variant local: clear (releases any managed payload). x0 = address. }
          EmitLoadImmA64(9, Syms[i].Offset);
          EmitI32($8B0903A0);  { add x0, x29, x9  (x0 = variant address) }
          procIdx := FindProc('PXXVarClear');
          if procIdx < 0 then Error('compiler error: PXXVarClear not found');
          EmitCallProc(procIdx);
        end
        else if SymReleasedAtScopeExit(i) and (i <> retSymIdx) and
                (act = SXR_OBJ) then
        begin
          { NilPy-user class local: drop the binding's reference at scope exit — the
            trigger that actually reclaims (feature-nilpy-object-reclamation
            slice 4). The Pascal callee carries the nil check and the
            population-tag guard, so a Pascal-created instance held here is
            left alone.

            THIS ARM AND THE PXXObjRetain IN THE VARIANT-BOXING STORE MOVE
            TOGETHER. Alone, it drops the local's reference while a variant
            slot holds the object without ever having retained it, and the
            next read through that slot is a use-after-free; the retain alone
            is a bounded leak. All five cross arms lacked it, so only x86-64
            (EmitManagedLocalCleanup, symtab.inc) reclaimed at all.

            The stackless-generator guard this arm needed is now at the TOP
            of this procedure, where it covers every kind rather than only
            this one — see the note beside it.
            bug-a-cross-backends-neither-retain-into-a-variant-nor-release-a-class-local-and-the-two-must-move-together }
          procIdx := FindProc('PXXObjRelease');
          if procIdx >= 0 then
          begin
            EmitLoadImmA64(9, Syms[i].Offset);
            EmitI32($8B0903A0);  { add x0, x29, x9  (x0 = slot address) }
            EmitI32($F9400000);  { ldr x0, [x0]     (x0 = instance) }
            EmitCallProc(procIdx);
          end;
        end
        else if SymReleasedAtScopeExit(i) and (i <> retSymIdx) and
                (act = SXR_PROMO) then
        begin
          { Promotable-int local/temp: release a heap-tier payload at scope
            exit (mirrors the x86-64 EmitManagedLocalCleanup arm; see
            bug-a-runtime-variant-heap-grows-unbounded). }
          procIdx := FindProc('PXXPromoClear');
          if procIdx >= 0 then
          begin
            EmitLoadImmA64(9, Syms[i].Offset);
            EmitI32($8B0903A0);  { add x0, x29, x9  (x0 = slot address) }
            EmitCallProc(procIdx);
          end;
        end
        else if SymReleasedAtScopeExit(i) and (i <> retSymIdx) and
                (act = SXR_RECORD) then
        begin
          { Record-with-managed-fields local: release each managed field via the
            portable helper. x0 = record address, x1 = layout descriptor.
            COM interface members first, through their own pass. }
          if RecordHasComIntfFields(SymTR[i].RecId) then
          begin
            procIdx := FindProc('PXXRecordReleaseIntf');
            if procIdx >= 0 then
            begin
              EmitLoadImmA64(9, Syms[i].Offset);
              EmitI32($8B0903A0);  { add x0, x29, x9 }
              EmitLoadDataRefA64(1,
                -(RECORD_RTTI_DATAREF_BASE + (SymTR[i].RecId - REC_UCLASS_BASE)));
              EmitCallProc(procIdx);
            end;
          end;
          EmitLoadImmA64(9, Syms[i].Offset);
          EmitI32($8B0903A0);  { add x0, x29, x9  (x0 = record address) }
          EmitLoadDataRefA64(1,
            -(RECORD_RTTI_DATAREF_BASE + (SymTR[i].RecId - REC_UCLASS_BASE)));
          procIdx := FindProc('PXXRecordRelease');
          if procIdx < 0 then Error('compiler error: PXXRecordRelease not found');
          EmitCallProc(procIdx);
        end
        else if SymReleasedAtScopeExit(i) and (i <> retSymIdx) and
                (act = SXR_DYNARR) then
        begin
          { LOCAL DYNAMIC ARRAY: element-aware release of the block at scope
            exit. Only x86-64 had this arm; the other four leaked the whole
            allocation on every call — silently, because a leak prints nothing
            and cross-target tests assert printed output.

            Landing it took three attempts, and the reason is the rule: a
            scope-exit release is safe only when EVERY store that can publish a
            handle into this local RETAINS it. There are two such stores, not
            one — `b := a` (IR_STORE_SYM) and `obj.f := a` / a nested target
            (IR_STORE_DYN) — and IR_STORE_DYN was x86-64-only until
            bug-a-named-dynarray-alias-element-crashes-on-every-cross-target
            implemented it here. Releasing before that landed turned a silent
            leak into a double free (measured: aarch64 SIGSEGV, and
            test_dynarray_managed_field_reassign printing 1 0 0 0 0 0).

            UNLOCKED on purpose: EmitAcquireHeapLock is the x86-64 codegen BSS
            spinlock and does not exist on these backends, so there is nothing
            to hold and ManagedElemKindLocked's --threadsafe refusal (which
            exists to avoid re-entering that lock through _Release -> Destroy ->
            FreeMem) does not apply.

            xtensa deliberately still has NO arm: it is the one target that
            keeps the non-retaining IR_STORE_MEM share path, so the retain half
            is genuinely absent there.
            bug-a-no-dyn-array-scope-exit-release-on-four-backends }
          procIdx := FindProc('PXXDynArrayRelease');
          if procIdx < 0 then Error('compiler error: PXXDynArrayRelease not found');
          EmitLoadVarA64(i);                       { x0 = handle (ptr-width) }
          EmitLoadDataRefA64(1, GetOrAllocSymRTTI(i));   { x1 = desc }
          EmitCallProc(procIdx);
        end;
      end;
    Exit;
  end;
{$endif}
  if TargetArch = TARGET_XTENSA then
  begin

    { Release local managed values before returning (ARC scope exit). Must
      precede the result load: each helper call clobbers a2. The returned Result
      is skipped (ownership transfers to the caller).

      SIX OF SEVEN MANAGED KINDS, and until now it was one. This arm released a
      scalar AnsiString and nothing else, so a COM-interface local, a static
      array of string, a Variant, a promotable int, and a record with managed
      fields each leaked on every call on xtensa alone — silently, because a
      leak prints nothing and the cross-target differential asserts printed
      output. The other five backends have carried these arms for weeks; this is
      a port of riscv32's chain below, kind for kind, not a new design.
      bug-a-xtensa-scope-exit-releases-one-of-seven-managed-kinds

      The SEVENTH — a local dynamic array — is deliberately still absent, and
      that is the same call riscv32's own arm records: a scope-exit release is
      safe only once EVERY store that can publish a handle into the local
      retains it, and xtensa is still the one target that takes the
      non-retaining IR_STORE_MEM share path for `obj.f := a`. Adding the release
      half alone converts a silent leak into a double free, which is how it was
      measured on aarch64. It lands with IR_STORE_DYN, on
      feature-a-xtensa-implements-31-ir-ops-where-riscv32-implements-45. }
    if CurProc >= 0 then
      for i := Procs[CurProc].ScopeBase to SymCount - 1 do
       if not SymSkipScopeExitRelease(i) then
       begin
        act := ScopeExitReleaseAction(i, a1, a2, a3);
        if SymReleasedAtScopeExit(i) and (i <> retSymIdx) and
           (act = SXR_INTF) then
        begin
          { COM/ARC interface local: _Release the held reference (nil-safe). }
          procIdx := FindProc('PXXIntfRelease');
          if procIdx < 0 then Error('compiler error: PXXIntfRelease not found');
          EmitSlotAddrXtensa(XtensaArgRegN(0), i);       { arg0 = slot address }
          EmitLoadConstXtensa(XtensaArgRegN(1), SymTR[i].RecId - REC_UCLASS_BASE);
          EmitCallProc(procIdx);
        end
        else if SymReleasedAtScopeExit(i) and (i <> retSymIdx) and
                (act = SXR_ARRIMM) then
        begin
          { STATIC array with MANAGED ELEMENTS: release EVERY element. N-D
            arrays are stored flat, so ArrLen is the right count. }
          procIdx := FindProc('PXXArrayReleaseImmediate');
          if procIdx < 0 then Error('compiler error: PXXArrayReleaseImmediate not found');
          EmitSlotAddrXtensa(XtensaArgRegN(0), i);       { arg0 = &arr }
          EmitLoadConstXtensa(XtensaArgRegN(1), a1);
          mek := a2;
          EmitLoadConstXtensa(XtensaArgRegN(2), mek);
          if mek = 3 then
            EmitLoadDataRefXtensa(XtensaArgRegN(3),
              -(RECORD_RTTI_DATAREF_BASE + a3))
          else  { kinds 1/4: immediate — 0, or the interface id }
            EmitLoadConstXtensa(XtensaArgRegN(3),
              a3);
          EmitCallProc(procIdx);
        end
        else if SymReleasedAtScopeExit(i) and (i <> retSymIdx) and
                (act = SXR_STR) then
        begin
          { A SCALAR AnsiString local. `not IsArray` is load-bearing: an array's
            TypeKind IS its element kind, so without it a local `array of
            string` would hand its DATA POINTER to the string releaser. }
          EmitLoadVarXtensa(i);                  { a2 = handle }
          { Inline nil test, ungated, at the release call site. a2 is the right
            register in BOTH ABIs: Call0 passes arg0 there, and the windowed
            arm moves it to a10 AFTER this branch, so the test is on the value
            either way and the branch skips the move as well as the call.

            BEQZ needs no scratch and no flags -- xtensa has no condition
            codes, like aarch64 and riscv32. 3 bytes per site, the cheapest of
            the six. Priced first, as an ESP target must be: 5 sites in a
            10,140 B --esp-profile=bare image, 0.15%, against the 5.90
            sites/1000 B of compiler.pas where the ungated decision was taken.
            That 5 is COUNTED WITH THE DISASSEMBLER, not derived from a code=
            delta: this target's instructions are 2 or 3 bytes, so inserting
            a probe moves alignment padding and the byte delta does not divide
            by the width. The probe's own answer here was 6.

            VERIFIED BY RUNNING IT, not only by reading the bytes:
            tools/esp_run_bare.sh boots a bare image under Espressif qemu on
            both chips, and test_esp_bare_string_locals.pas agrees with its
            x86-64 oracle there. This comment said "nothing here can run
            xtensa" until the run was tried -- it is the assumption that keeps
            a target verified by inspection when it need not be.
            perf-a-every-return-releases-every-managed-local }
          jzPatch := CodeLen; EmitB(0); EmitB(0); EmitB(0);  { beqz a2, past }
          procIdx := FindProc('PXXStrDecRef');
          if procIdx < 0 then Error('compiler error: PXXStrDecRef not found');
          if XtensaABI = XTENSA_ABI_WINDOWED then
            xtensa_mov(reg_xtensa_a10, reg_xtensa_a2);
          EmitCallProc(procIdx);
          Patch24(jzPatch,
                  EncodeXtensaBEQZ(reg_xtensa_a2, CodeLen - jzPatch));
        end
        else if SymReleasedAtScopeExit(i) and (i <> retSymIdx) and
                (act = SXR_VAR) then
        begin
          { Variant local: clear (releases any managed payload). arg0 = address. }
          procIdx := FindProc('PXXVarClear');
          if procIdx < 0 then Error('compiler error: PXXVarClear not found');
          EmitSlotAddrXtensa(XtensaArgRegN(0), i);
          EmitCallProc(procIdx);
        end
        else if SymReleasedAtScopeExit(i) and (i <> retSymIdx) and
                (act = SXR_OBJ) then
        begin
          { NilPy-user class local: drop the binding's reference at scope exit — the
            trigger that actually reclaims (feature-nilpy-object-reclamation
            slice 4). The Pascal callee carries the nil check and the
            population-tag guard, so a Pascal-created instance held here is
            left alone.

            THIS ARM AND THE PXXObjRetain IN THE VARIANT-BOXING STORE MOVE
            TOGETHER. Alone, it drops the local's reference while a variant
            slot holds the object without ever having retained it, and the
            next read through that slot is a use-after-free; the retain alone
            is a bounded leak. All five cross arms lacked it, so only x86-64
            (EmitManagedLocalCleanup, symtab.inc) reclaimed at all.

            The stackless-generator guard this arm needed is now at the TOP
            of this procedure, where it covers every kind rather than only
            this one — see the note beside it.
            bug-a-cross-backends-neither-retain-into-a-variant-nor-release-a-class-local-and-the-two-must-move-together }
          procIdx := FindProc('PXXObjRelease');
          if procIdx >= 0 then
          begin
            EmitSlotAddrXtensa(XtensaArgRegN(0), i);
            xtensa_l32i(XtensaArgRegN(0), XtensaArgRegN(0), 0);   { arg0 = instance }
            EmitCallProc(procIdx);
          end;
        end
        else if SymReleasedAtScopeExit(i) and (i <> retSymIdx) and
                (act = SXR_PROMO) then
        begin
          { Promotable-int local/temp: release a heap-tier payload at scope exit
            (bug-a-runtime-variant-heap-grows-unbounded). Absent on profiles
            built without promocore, where FindProc simply answers -1. }
          procIdx := FindProc('PXXPromoClear');
          if procIdx >= 0 then
          begin
            EmitSlotAddrXtensa(XtensaArgRegN(0), i);
            EmitCallProc(procIdx);
          end;
        end
        else if SymReleasedAtScopeExit(i) and (i <> retSymIdx) and
                (act = SXR_RECORD) then
        begin
          { Record-with-managed-fields local: release each managed field via the
            portable helper. arg0 = record address, arg1 = layout descriptor.
            COM interface members first, through their own pass (absent on the
            ESP profile, where FindProc simply answers -1). }
          if RecordHasComIntfFields(SymTR[i].RecId) then
          begin
            procIdx := FindProc('PXXRecordReleaseIntf');
            if procIdx >= 0 then
            begin
              EmitSlotAddrXtensa(XtensaArgRegN(0), i);
              EmitLoadDataRefXtensa(XtensaArgRegN(1),
                -(RECORD_RTTI_DATAREF_BASE + (SymTR[i].RecId - REC_UCLASS_BASE)));
              EmitCallProc(procIdx);
            end;
          end;
          procIdx := FindProc('PXXRecordRelease');
          if procIdx < 0 then Error('compiler error: PXXRecordRelease not found');
          EmitSlotAddrXtensa(XtensaArgRegN(0), i);
          EmitLoadDataRefXtensa(XtensaArgRegN(1),
            -(RECORD_RTTI_DATAREF_BASE + (SymTR[i].RecId - REC_UCLASS_BASE)));
          EmitCallProc(procIdx);
        end
        else if SymReleasedAtScopeExit(i) and (i <> retSymIdx) and
                (act = SXR_DYNARR) then
        begin
          { LOCAL DYNAMIC ARRAY — the seventh kind, and it was held back one
            commit rather than skipped. The rule (riscv32's arm below states it
            at length): a scope-exit release is safe only once EVERY store that
            can publish a handle into this local RETAINS it, and there are two —
            `b := a` (IR_STORE_SYM) and `obj.f := a` / a nested target
            (IR_STORE_DYN). Xtensa had NEITHER until
            feature-a-xtensa-implements-31-ir-ops-where-riscv32-implements-45,
            and releasing before the retains land turns a silent leak into a
            double free (measured as a SIGSEGV on aarch64 when it was tried
            there). Both arms exist now, so this one is safe.

            UNLOCKED on purpose, as on the other cross backends:
            EmitAcquireHeapLock is the x86-64 codegen BSS spinlock and does not
            exist here, so ManagedElemKindLocked's --threadsafe refusal has
            nothing to protect.
            bug-a-no-dyn-array-scope-exit-release-on-four-backends }
          procIdx := FindProc('PXXDynArrayRelease');
          if procIdx < 0 then Error('compiler error: PXXDynArrayRelease not found');
          { Pointer-width load by hand: EmitLoadVarXtensa sizes by the symbol's
            TypeKind, which for an array is its ELEMENT kind. }
          EmitSlotAddrXtensa(XtensaArgRegN(0), i);
          xtensa_l32i(XtensaArgRegN(0), XtensaArgRegN(0), 0);   { arg0 = handle }
          EmitLoadDataRefXtensa(XtensaArgRegN(1), GetOrAllocSymRTTI(i));
          EmitCallProc(procIdx);
        end;
       end;
    Exit;
  end;
  if TargetArch = TARGET_RISCV32 then
  begin

    { Release local managed strings before returning (ARC scope-exit DecRef).
      Must precede the result load: each DecRef call clobbers a0. The returned
      Result handle is skipped (ownership transfers to the caller). On ESP the
      plain frame-slot strings go first, a window at a time. }
    Rv32ReleaseStringLocalsMasked(retSymIdx);
    Rv32ClearVariantLocalsMasked(retSymIdx);
    if CurProc >= 0 then
      for i := Procs[CurProc].ScopeBase to SymCount - 1 do
       if not SymSkipScopeExitRelease(i) then
       begin
        act := ScopeExitReleaseAction(i, a1, a2, a3);
        if SymReleasedAtScopeExit(i) and (i <> retSymIdx) and
           (act = SXR_INTF) then
        begin
          { COM/ARC interface local: _Release the held reference (nil-safe).
            riscv32 was the only target without this arm, which is why it
            answered `freed=1` where every other target said 3, across seven
            interface tests — a by-value interface parameter, an as-cast temp
            and a call-result temp are all locals in a slot nothing walked.
            bug-a-riscv32-drops-interface-releases-in-six-shapes }
          EmitSlotAddrRISCV32(reg_a0, i);        { a0 = interface slot address }
          EmitLoadImmRISCV32(reg_a1, SymTR[i].RecId - REC_UCLASS_BASE);
          procIdx := FindProc('PXXIntfRelease');
          if procIdx < 0 then Error('compiler error: PXXIntfRelease not found');
          EmitCallProc(procIdx);
        end
        else if SymReleasedAtScopeExit(i) and (i <> retSymIdx) and
                (act = SXR_ARRIMM) then
        begin
          { STATIC array with MANAGED ELEMENTS: release EVERY element at scope
            exit, as the other four backends do. This arm was held back while
            riscv32's indexed char write left array-element handles malformed
            (walking them segfaulted); that is fixed
            (bug-a-riscv32-setlength-on-string-array-element-loses-length), so
            riscv32 joins the rest.
            bug-a-local-static-array-of-string-never-released-at-scope-exit }
          procIdx := FindProc('PXXArrayReleaseImmediate');
          if procIdx < 0 then Error('compiler error: PXXArrayReleaseImmediate not found');
          EmitSlotAddrRISCV32(reg_a0, i);        { a0 = &arr }
          EmitLoadImmRISCV32(reg_a1, a1);
          mek := a2;
          EmitLoadImmRISCV32(reg_a2, mek);
          if mek = 3 then
            EmitLoadDataRefRISCV32(reg_a3,
              -(RECORD_RTTI_DATAREF_BASE + a3))
          else  { kinds 1/4: immediate — 0, or the interface id }
            EmitLoadImmRISCV32(reg_a3, a3);
          EmitCallProc(procIdx);
        end
        else if SymReleasedAtScopeExit(i) and (i <> retSymIdx) and
                (act = SXR_STR) and not Rv32MaskReleased[i] then
        begin
          EmitLoadVarRISCV32(i);                 { a0 = handle }
          { Inline nil test, ungated, at the release call site. Like aarch64's
            CBZ this is one instruction and touches no flags -- RISC-V compares
            and branches in the same instruction and has no condition codes at
            all, so there is nothing to clobber and no ABI argument to make.

            PRICED BEFORE IT WAS WRITTEN, because this is an ESP target where
            image size is tracked: 5 sites in a 12,400 B --esp-profile=bare
            image, 0.16%, against a compiler.pas density of 5.90 sites per
            1000 B where the ungated decision was already taken. A bare image
            is 15x less site-dense because the bare RTL contributes almost
            none. perf-a-every-return-releases-every-managed-local

            The span is not hand-counted and the encoder is not re-spelled:
            EncodeRISCVBEQ carries RISCVRelCheck(-4096..4094), so a call that
            outgrows a B-type immediate is a compile-time REFUSAL rather than
            a truncated offset landing inside unrelated code -- which is the
            failure IR_JUMP_IF_FALSE's own comment records (chess perft counted
            164 before it stopped using a lone beq for a long span).

            NOT ON ESP (2026-10-14). The 0.16% above was a bare image; the IDF
            thermostat app has 467 of these sites, 1,868 B of .text (1.7%), and
            PXXStrDecRef tests nil itself. Measured under qemu without the
            test: the CSV-row bench executed the same instruction count, and
            QueryParam executed +0.016%. On ESP, flash outranks those cycles. }
          if TargetPlatform = PLATFORM_ESP then
            jzPatch := -1
          else
          begin
            jzPatch := CodeLen; EmitI32(0);        { beq a0, x0, past the call }
          end;
          procIdx := FindProc('PXXStrDecRef');
          if procIdx < 0 then Error('compiler error: PXXStrDecRef not found');
          EmitCallProc(procIdx);
          if jzPatch >= 0 then
            Patch32(jzPatch,
                    EncodeRISCVBEQ(reg_a0, reg_zero, CodeLen - jzPatch));
        end
        else if SymReleasedAtScopeExit(i) and (i <> retSymIdx) and
                (act = SXR_VAR) and not Rv32MaskReleased[i] then
        begin
          { Variant local: clear (releases any managed payload). a0 = address. }
          EmitSlotAddrRISCV32(reg_a0, i);
          procIdx := FindProc('PXXVarClear');
          if procIdx < 0 then Error('compiler error: PXXVarClear not found');
          EmitCallProc(procIdx);
        end
        else if SymReleasedAtScopeExit(i) and (i <> retSymIdx) and
                (act = SXR_OBJ) then
        begin
          { NilPy-user class local: drop the binding's reference at scope exit — the
            trigger that actually reclaims (feature-nilpy-object-reclamation
            slice 4). The Pascal callee carries the nil check and the
            population-tag guard, so a Pascal-created instance held here is
            left alone.

            THIS ARM AND THE PXXObjRetain IN THE VARIANT-BOXING STORE MOVE
            TOGETHER. Alone, it drops the local's reference while a variant
            slot holds the object without ever having retained it, and the
            next read through that slot is a use-after-free; the retain alone
            is a bounded leak. All five cross arms lacked it, so only x86-64
            (EmitManagedLocalCleanup, symtab.inc) reclaimed at all.

            The stackless-generator guard this arm needed is now at the TOP
            of this procedure, where it covers every kind rather than only
            this one — see the note beside it.
            bug-a-cross-backends-neither-retain-into-a-variant-nor-release-a-class-local-and-the-two-must-move-together }
          procIdx := FindProc('PXXObjRelease');
          if procIdx >= 0 then
          begin
            EmitSlotAddrRISCV32(reg_a0, i);
            rv32_lw(reg_a0, reg_a0, 0);                { a0 = instance }
            EmitCallProc(procIdx);
          end;
        end
        else if SymReleasedAtScopeExit(i) and (i <> retSymIdx) and
                (act = SXR_PROMO) then
        begin
          { Promotable-int local/temp: release a heap-tier payload at scope exit
            (bug-a-runtime-variant-heap-grows-unbounded). }
          procIdx := FindProc('PXXPromoClear');
          if procIdx >= 0 then
          begin
            EmitSlotAddrRISCV32(reg_a0, i);
            EmitCallProc(procIdx);
          end;
        end
        else if SymReleasedAtScopeExit(i) and (i <> retSymIdx) and
                (act = SXR_RECORD) then
        begin
          { Record-with-managed-fields local: release each managed field via the
            portable helper. a0 = record address, a1 = layout descriptor.
            COM interface members first, through their own pass (absent on the
            ESP profile, where FindProc simply answers -1). }
          if RecordHasComIntfFields(SymTR[i].RecId) then
          begin
            procIdx := FindProc('PXXRecordReleaseIntf');
            if procIdx >= 0 then
            begin
              EmitSlotAddrRISCV32(reg_a0, i);
              EmitLoadDataRefRISCV32(reg_a1,
                -(RECORD_RTTI_DATAREF_BASE + (SymTR[i].RecId - REC_UCLASS_BASE)));
              EmitCallProc(procIdx);
            end;
          end;
          EmitSlotAddrRISCV32(reg_a0, i);
          EmitLoadDataRefRISCV32(reg_a1,
            -(RECORD_RTTI_DATAREF_BASE + (SymTR[i].RecId - REC_UCLASS_BASE)));
          procIdx := FindProc('PXXRecordRelease');
          if procIdx < 0 then Error('compiler error: PXXRecordRelease not found');
          EmitCallProc(procIdx);
        end
        else if SymReleasedAtScopeExit(i) and (i <> retSymIdx) and
                (act = SXR_DYNARR) then
        begin
          { LOCAL DYNAMIC ARRAY: element-aware release of the block at scope
            exit. Only x86-64 had this arm; the other four leaked the whole
            allocation on every call — silently, because a leak prints nothing
            and cross-target tests assert printed output.

            Landing it took three attempts, and the reason is the rule: a
            scope-exit release is safe only when EVERY store that can publish a
            handle into this local RETAINS it. There are two such stores, not
            one — `b := a` (IR_STORE_SYM) and `obj.f := a` / a nested target
            (IR_STORE_DYN) — and IR_STORE_DYN was x86-64-only until
            bug-a-named-dynarray-alias-element-crashes-on-every-cross-target
            implemented it here. Releasing before that landed turned a silent
            leak into a double free (measured: aarch64 SIGSEGV, and
            test_dynarray_managed_field_reassign printing 1 0 0 0 0 0).

            UNLOCKED on purpose: EmitAcquireHeapLock is the x86-64 codegen BSS
            spinlock and does not exist on these backends, so there is nothing
            to hold and ManagedElemKindLocked's --threadsafe refusal (which
            exists to avoid re-entering that lock through _Release -> Destroy ->
            FreeMem) does not apply.

            xtensa deliberately still has NO arm: it is the one target that
            keeps the non-retaining IR_STORE_MEM share path, so the retain half
            is genuinely absent there.
            bug-a-no-dyn-array-scope-exit-release-on-four-backends }
          procIdx := FindProc('PXXDynArrayRelease');
          if procIdx < 0 then Error('compiler error: PXXDynArrayRelease not found');
          { Pointer-width load by hand: EmitLoadVarRISCV32 sizes by the
            symbol's TypeKind, which for an array is its ELEMENT kind. }
          EmitSlotAddrRISCV32(reg_a0, i);        { a0 = &slot }
          rv32_lw(reg_a0, reg_a0, 0);            { a0 = handle }
          EmitLoadDataRefRISCV32(reg_a1, GetOrAllocSymRTTI(i));   { a1 = desc }
          EmitCallProc(procIdx);
        end;
       end;
    Exit;
  end;
end;

{ ===== The proc-level exception cleanup frame, on every hosted target =====

  A proc that holds managed locals and can be unwound PAST — the exception was
  raised below it and caught above it, so neither its epilogue nor the handler's
  frame ever runs — needs somewhere to release those locals. The mechanism is a
  setjmp landing pad of its own: chain a frame onto BSS_EXC_TOP at proc entry,
  and when a raise longjmps into it, unchain, release the locals, and re-raise
  so the search continues at the next frame out.

  x86-64 has had this since exceptions landed. The other five did not, and the
  gate `needsProcCleanupFrame` said so in one clause — `TargetArch =
  TARGET_X86_64` — so an interface held across a raise leaked on every cross
  target, silently: an unwind leak prints nothing.

  Nothing here is new machinery. Every target already emits this exact sequence
  for a `try` block (its IR_EXC_ENTER arm) and already has a leave helper
  (IREmitLeaveExceptionFrames*), because a `try` frame and a proc cleanup frame
  are the same frame with different landing pads. What follows is those two
  pieces called from the proc driver instead of from the statement lowering.

  xtensa is in under CALL0 ONLY, and the ABI is the whole of the condition. Its
  exception runtime does not exist under the windowed ABI at all -- IR_EXC_ENTER
  and IR_RAISE both refuse there, because a longjmp-style unwind needs the
  register windows spilled first and bare-metal has no handler for that -- so
  under windowed this predicate stays false and a proc keeps leaking its managed
  locals on an unwind, as it always has.

  The OTHER half of xtensa's old exclusion is gone and this comment used to
  assert it: "its managed-local arm handles AnsiString alone" was true until
  e1d7977a2 took EmitManagedLocalCleanupForTarget's xtensa block from one
  managed kind to six and 3a1c1dc73 added the seventh. The landing pad a cleanup
  frame needs is that block, and it has been complete for a while.
  bug-a-managed-locals-leak-on-an-unwind-on-wasm32-and-xtensa }

function TargetHasProcCleanupFrame: Boolean;
{ THIS ASKS WHETHER THE FRONTEND EMITS THE CLEANUP FRAME, NOT WHETHER THE TARGET
  HAS ONE. The two questions had the same answer for every target until
  2026-09-01 and the name still says the second.

  wasm32 answers False here and HAS a proc cleanup frame
  (WasmEmitProcCleanupEnter / WasmEmitProcCleanupPad, ir_codegen_wasm32.inc). It
  cannot use this path: EmitProcCleanupFrameEnterForTarget writes machine bytes
  into Code[] at PARSE time and hands back a position for
  EmitProcCleanupFramePatchLanding to fill with a relative branch, and wasm32
  writes no Code[], patches nothing, and works from IR at codegen time -- its
  pad is a basic block number, not an address. So it builds the same frame out
  of its own handler-frame machinery, which it already had.

  Read this predicate as "goes through the parse-time hook". Reading it as "does
  not leak on an unwind" is wrong for wasm32 and would be the expensive kind of
  wrong, because an unwind leak prints nothing.

  xtensa under the WINDOWED ABI answered False until 2026-09-04, when it got the
  spill-chain longjmp (exception_emit.inc) and joined the list. }
begin
  Result := (TargetArch = TARGET_X86_64) or (TargetArch = TARGET_I386) or
            (TargetArch = TARGET_ARM32) or (TargetArch = TARGET_AARCH64) or
            (TargetArch = TARGET_RISCV32) or (TargetArch = TARGET_XTENSA);
end;

procedure EmitProcCleanupFrameLeaveForTarget;
{ Unchain: BSS_EXC_TOP := [sp], then pop the frame. Reuses each backend's
  IR_EXC_LEAVE helper with count=1 so the proc path and the try path cannot
  drift apart. }
begin
  if TargetArch = TARGET_X86_64 then EmitLeaveExceptionFrameX64
{$ifndef PXX_NO_I386}
  else if TargetArch = TARGET_I386 then IREmitLeaveExceptionFrames386(1)
{$endif}
{$ifndef PXX_NO_ARM32}
  else if TargetArch = TARGET_ARM32 then IREmitLeaveExceptionFramesArm32(1)
{$endif}
{$ifndef PXX_NO_AARCH64}
  else if TargetArch = TARGET_AARCH64 then IREmitLeaveExceptionFramesAarch64(1)
{$endif}
  else if TargetArch = TARGET_RISCV32 then IREmitLeaveExceptionFramesRISCV32(1)
  else if TargetArch = TARGET_XTENSA then IREmitLeaveExceptionFramesXtensa(1)
  else Error('compiler error: no proc exception cleanup frame for this target');
end;

function XtensaCleanupLandingIsLong: Boolean;
{ The entry branch to a proc's landing pad spans the WHOLE BODY, and it is
  emitted before the body exists and patched after it, so it cannot be widened
  in place and IREmitMachineCodeXtensa's relaxation never sees it. xtensa's `j`
  reaches +-128 KiB, and a real body passed that: the NilPy runtime's largest
  procedure in pyeval.pas is 152,807 bytes, which refused every NilPy program
  on ESP32-S3 under ESP-IDF.

  So the width is decided up front, per profile, exactly as the entry stub
  decides it (EmitProgramEntryForTarget): BARE keeps the 3-byte `j` -- its
  images are SRAM-bounded at tens of KB and byte-identity canaries cover them --
  and everything else takes the reach-independent long jump. The long form sits
  on the EXCEPTIONAL edge only: the normal return's beq skips it, so the cost
  is flash bytes per cleanup frame, never time on the path that runs.
  bug-a-xtensa-an-exception-landing-pad-cannot-reach-past-128-kib }
begin
  Result := (TargetArch = TARGET_XTENSA) and not EspBareBoot;
end;

procedure EmitProcCleanupFrameEnterForTarget(var landPatch: Integer);
{ Push + chain the frame and setjmp into it. Returns in landPatch the position
  of the not-taken-on-entry branch, to be resolved by
  EmitProcCleanupFramePatchLanding once the landing pad's address is known. }
var skipPos, anchorPc: Integer;
begin
  if TargetArch = TARGET_X86_64 then
  begin
    EmitAsmX64(['sub rsp, %', EXC_FRAME_SIZE]);
    EmitStatusSlotX64(0, BSS_EXC_TOP, False);
    EmitAsmX64([
      'mov [rsp], rax',
      'push rax', 'pop rax',         { a full stack faults here: see IR_EXC_ENTER }
      'mov rax, rsp']);
    EmitStatusSlotX64(0, BSS_EXC_TOP, True);
    EmitAsmX64(['lea rdi, [rsp+%]', EXC_JMP_OFFSET]);
    IREmitCodeCall(ExcSetJmpAddr);
    EmitAsmX64(['test eax, eax']);
    EmitB($0F); EmitB($85); landPatch := CodeLen; EmitI32(0);    { jne landing }
    Exit;
  end;
{$ifndef PXX_NO_I386}
  if TargetArch = TARGET_I386 then
  begin
    { Before the body, so before its anchor: the slot still named the PREVIOUS
      body's, and an object's first cleanup frame loaded through whatever the
      stack held. Every routine with a temporary string crashed in a program
      that uses exceptions.
      bug-a-an-i386-object-crashes-in-a-routine-with-a-cleanup-frame }
    if EmitObjMode and (CurProc >= 0) then
    begin
      EmitPicAnchorSlot386;
      X386PicParked := True;
    end;
    EmitB($83); EmitB($EC); EmitB(EXC_FRAME_SIZE_386);           { sub esp, 32 }
    EmitMovGlobAcc($A1, BSS_EXC_TOP);                        { mov eax, [EXC_TOP] }
    EmitB($89); EmitB($04); EmitB($24);                          { mov [esp], eax }
    EmitB($50); EmitB($58);                                      { push eax; pop eax }
    EmitB($89); EmitB($E0);                                      { mov eax, esp }
    EmitMovGlobAcc($A3, BSS_EXC_TOP);                        { mov [EXC_TOP], eax }
    EmitB($8D); EmitB($44); EmitB($24); EmitB(EXC_JMP_OFFSET_386);
    IREmitCodeCall(ExcSetJmpAddr);
    EmitB($85); EmitB($C0);                                      { test eax, eax }
    EmitB($0F); EmitB($85); landPatch := CodeLen; EmitI32(0);    { jne landing }
    Exit;
  end;
{$endif}
{$ifndef PXX_NO_ARM32}
  if TargetArch = TARGET_ARM32 then
  begin
    EmitI32($E24DD030);                                          { sub sp, sp, #48 }
    EmitStatusSlotAddr(1, BSS_EXC_TOP);
    EmitI32($E5912000);                                          { ldr r2, [r1] }
    EmitI32($E58D2000);                                          { str r2, [sp] }
    EmitI32($E1A0200D);                                          { mov r2, sp }
    EmitI32($E5812000);                                          { str r2, [r1] }
    EmitI32($E28D0008);                                          { add r0, sp, #8 }
    IREmitCodeCall(ExcSetJmpAddr);
    EmitI32($E3500000);                                          { cmp r0, #0 }
    landPatch := CodeLen; EmitI32($1A000000);                    { bne landing }
    Exit;
  end;
{$endif}
{$ifndef PXX_NO_AARCH64}
  if TargetArch = TARGET_AARCH64 then
  begin
    EmitI32($D10203FF);                                          { sub sp, sp, #128 }
    EmitStatusSlotAddr(1, BSS_EXC_TOP);
    EmitI32($F9400022);                                          { ldr x2, [x1] }
    EmitI32($F90003E2);                                          { str x2, [sp] }
    EmitI32($910003E2);                                          { mov x2, sp }
    EmitI32($F9000022);                                          { str x2, [x1] }
    EmitI32($910043E0);                                          { add x0, sp, #16 }
    IREmitCodeCall(ExcSetJmpAddr);
    landPatch := CodeLen; EmitI32($B5000000);                    { cbnz x0, landing }
    Exit;
  end;
{$endif}
  if TargetArch = TARGET_RISCV32 then
  begin
    rv32_addi(reg_sp, reg_sp, -EXC_FRAME_SIZE_RV32);
    EmitLoadGlobAddrRISCV32(reg_t1, BSS_EXC_TOP);
    rv32_lw(reg_t2, reg_t1, 0);
    rv32_sw(reg_t2, reg_sp, 0);
    rv32_sw(reg_sp, reg_t1, 0);
    rv32_addi(reg_a0, reg_sp, EXC_JMP_OFFSET_RV32);
    EmitRiscv32CallToCode(reg_ra, ExcSetJmpAddr);
    { beq skips the jal on the NORMAL return (a0 = 0); the jal is the taken
      edge, so the landing pad can sit arbitrarily far away. }
    rv32_beq(reg_a0, reg_zero, 8);
    landPatch := CodeLen; EmitI32(EncodeRISCVJAL(reg_zero, 0));
    Exit;
  end;
  if TargetArch = TARGET_XTENSA then
  begin
    { Byte-for-byte the IR_EXC_ENTER arm in ir_codegen_xtensa.inc, which is the
      point: a try frame and a proc cleanup frame are the same frame, so the two
      cannot drift if the second is a transcription of the first. The one
      difference is the landing pad it branches to. }
    EmitXtensaExcFrameEnterW(0);
    { beq skips the j on the NORMAL return (result = 0); the j is the taken edge,
      so the landing pad may sit anywhere within J's reach. Offset 6 clears the
      three-byte j that follows. The register the result arrives in is the ABI's
      choice, not ours: CALL8 delivers the callee's a2 as the caller's a10. }
    if XtensaABI = XTENSA_ABI_WINDOWED then
    begin
      xtensa_addi(reg_xtensa_a10, reg_xtensa_a5, EXC_JMP_OFFSET_XTW);
      EmitXtensaCall8ToCode(ExcSetJmpAddr);
      xtensa_movi(reg_xtensa_a4, 0);
      xtensa_beq(reg_xtensa_a10, reg_xtensa_a4, 6);
    end
    else
    begin
      xtensa_addi(reg_xtensa_a2, reg_xtensa_sp, EXC_JMP_OFFSET_XT);
      { EmitXtensaCallToCode, not xtensa_call0: the helper may be more than
        512 KiB behind us, and this is the call form that survives that. }
      EmitXtensaCallToCode(ExcSetJmpAddr);
      xtensa_movi(reg_xtensa_a4, 0);
      xtensa_beq(reg_xtensa_a2, reg_xtensa_a4, 6);
    end;
    if XtensaCleanupLandingIsLong then
    begin
      { The beq above was emitted aiming past a 3-byte j; re-aim it past the
        long jump instead. The literal carries the ANCHOR until the pad lands --
        EmitProcCleanupFramePatchLanding reads it back and overwrites it with
        the delta, so landPatch alone is enough to finish the job. }
      skipPos := CodeLen - 3;
      EmitXtensaLongJumpSlot(landPatch, anchorPc);
      Patch32(landPatch, anchorPc);
      if XtensaABI = XTENSA_ABI_WINDOWED then
        XtensaPatchSkipOver(skipPos, 1, reg_xtensa_a10, reg_xtensa_a4)
      else
        XtensaPatchSkipOver(skipPos, 1, reg_xtensa_a2, reg_xtensa_a4);
      Exit;
    end;
    landPatch := CodeLen; xtensa_j(4);
    Exit;
  end;
  Error('compiler error: no proc exception cleanup frame for this target');
end;

procedure CheckProcCleanupBranchRange(delta, limit: Integer);
{ The ENTRY branch spans a WHOLE PROC BODY, and the fixed-width encodings below
  mask the displacement rather than trapping — a body past the limit would
  silently branch somewhere else. (The SKIP branch spans only the pad, or a
  sweep thunk: EmitProcCleanupLandingPadForTarget emits it after the body. Its
  checks are the cheap half of the same guard, not a second whole-body span.) x86-64 and i386 use
  rel32 and cannot reach it; aarch64's cbnz (+-1 MB) and riscv32's jal (+-1 MB)
  can in principle, so say so instead of emitting a wrong branch. The IR_EXC_ENTER
  arms these were lifted from carry the same hazard unguarded; that is worth the
  same check, and is noted on
  bug-a-exception-unwind-releases-one-interface-too-few-on-every-cross-target. }
begin
  if (delta > limit) or (delta < -limit) then
    Error('proc exception cleanup frame: body too large for the landing-pad '
          + 'branch on this target (' + AIntToStr(delta) + ' bytes)');
end;

procedure EmitProcCleanupFramePatchLanding(landPatch: Integer);
{ Resolve the entry branch to land HERE. }
var anchorPc: Integer;
begin
  if (TargetArch = TARGET_X86_64) or (TargetArch = TARGET_I386) then
    Patch32(landPatch, CodeLen - (landPatch + 4))
  else if TargetArch = TARGET_ARM32 then
  begin
    CheckProcCleanupBranchRange(CodeLen - landPatch, 33554432);
    Patch32(landPatch, $1A000000 or ((((CodeLen - landPatch) div 4) - 2) and $00ffffff));
  end
  else if TargetArch = TARGET_AARCH64 then
  begin
    CheckProcCleanupBranchRange(CodeLen - landPatch, 1048576);
    Patch32(landPatch, $B5000000 or ((((CodeLen - landPatch) div 4) and $7ffff) shl 5));
  end
  else if TargetArch = TARGET_RISCV32 then
  begin
    CheckProcCleanupBranchRange(CodeLen - landPatch, 1048576);
    Patch32(landPatch, EncodeRISCVJAL(reg_zero, CodeLen - landPatch));
  end
  else if TargetArch = TARGET_XTENSA then
  begin
    { J's imm18 is a BYTE offset, so the reach is +-128 KiB -- four times
      tighter than the aarch64/riscv32 limits above, and the reason this arm
      states its own number instead of copying theirs. }
    if XtensaCleanupLandingIsLong then
    begin
      { landPatch is the long jump's literal, parked holding its anchor PC. }
      anchorPc := Code[landPatch] or (Code[landPatch+1] shl 8) or
                  (Code[landPatch+2] shl 16) or (Code[landPatch+3] shl 24);
      Patch32(landPatch, CodeLen - anchorPc);
      Exit;
    end;
    CheckProcCleanupBranchRange(CodeLen - landPatch, 131072);
    Patch24(landPatch, EncodeXtensaJ(CodeLen - landPatch));
  end
  else
    Error('compiler error: no proc exception cleanup frame for this target');
end;

procedure EmitProcCleanupFrameSkipForTarget(var skipPatch: Integer);
{ Unconditional jump over the landing pad, taken by the normal control flow
  that falls out of the body. }
begin
  if (TargetArch = TARGET_X86_64) or (TargetArch = TARGET_I386) then
    begin EmitB($E9); skipPatch := CodeLen; EmitI32(0); end
  else if TargetArch = TARGET_ARM32 then
    begin skipPatch := CodeLen; EmitI32($EA000000); end
  else if TargetArch = TARGET_AARCH64 then
    begin skipPatch := CodeLen; EmitI32($14000000); end
  else if TargetArch = TARGET_RISCV32 then
    begin skipPatch := CodeLen; EmitI32(EncodeRISCVJAL(reg_zero, 0)); end
  else if TargetArch = TARGET_XTENSA then
    begin skipPatch := CodeLen; xtensa_j(4); end
  else
    Error('compiler error: no proc exception cleanup frame for this target');
end;

procedure EmitProcCleanupFramePatchSkip(skipPatch: Integer);
begin
  if (TargetArch = TARGET_X86_64) or (TargetArch = TARGET_I386) then
    Patch32(skipPatch, CodeLen - (skipPatch + 4))
  else if TargetArch = TARGET_ARM32 then
    Patch32(skipPatch, $EA000000 or ((((CodeLen - skipPatch) div 4) - 2) and $00ffffff))
  else if TargetArch = TARGET_AARCH64 then
    Patch32(skipPatch, $14000000 or (((CodeLen - skipPatch) div 4) and $03ffffff))
  else if TargetArch = TARGET_RISCV32 then
  begin
    CheckProcCleanupBranchRange(CodeLen - skipPatch, 1048576);
    Patch32(skipPatch, EncodeRISCVJAL(reg_zero, CodeLen - skipPatch));
  end
  else if TargetArch = TARGET_XTENSA then
  begin
    CheckProcCleanupBranchRange(CodeLen - skipPatch, 131072);
    Patch24(skipPatch, EncodeXtensaJ(CodeLen - skipPatch));
  end
  else
    Error('compiler error: no proc exception cleanup frame for this target');
end;

procedure EmitProcCleanupFrameReRaiseForTarget;
{ Continue the unwind at the next frame out. BSS_EXC_OBJ / BSS_EXC_CLS still
  hold the in-flight exception, so this is a bare re-entry into the raise path
  and never returns. }
begin
  if TargetArch = TARGET_X86_64 then IREmitCodeCall(ExcRaiseAddr)
{$ifndef PXX_NO_I386}
  else if TargetArch = TARGET_I386 then
    IREmitCodeCall(ExcRaiseAddr)
{$endif}
{$ifndef PXX_NO_ARM32}
  else if TargetArch = TARGET_ARM32 then
    IREmitCodeCall(ExcRaiseAddr)
{$endif}
{$ifndef PXX_NO_AARCH64}
  else if TargetArch = TARGET_AARCH64 then
    IREmitCodeCall(ExcRaiseAddr)
{$endif}
  else if TargetArch = TARGET_RISCV32 then
    EmitRiscv32CallToCode(reg_ra, ExcRaiseAddr)
  else if TargetArch = TARGET_XTENSA then
    if XtensaABI = XTENSA_ABI_WINDOWED then
      EmitXtensaCall8ToCode(ExcRaiseAddr)
    else
      EmitXtensaCallToCode(ExcRaiseAddr)
  else
    Error('compiler error: no proc exception cleanup frame for this target');
end;

procedure EmitProcCleanupLandingPadForTarget(landPatch: Integer);
{ The whole tail: jump over the pad, place the pad, unchain, release every
  managed local, re-raise. Emitted once, after the body and before the ordinary
  epilogue. }
var skipPatch: Integer;
begin
  EmitProcCleanupFrameSkipForTarget(skipPatch);
  EmitProcCleanupFramePatchLanding(landPatch);
  { Xtensa windowed, per-body frame-pointer bias (XtChooseFpBias): the cleanup
    frame's setjmp runs in the PROLOGUE, before the body moves a7, so a raise
    lands here with the prologue's a7 restored from the jmpbuf while
    everything emitted from here on addresses slots at the moved bias. Move
    it again. A try inside the body needs nothing: its setjmp runs after the
    move and the jmpbuf holds the moved value. }
  if (TargetArch = TARGET_XTENSA) and (XtensaABI = XTENSA_ABI_WINDOWED) and
     (XtFpBias <> XT_FP_BIAS) then
  begin
    if (XT_FP_BIAS - XtFpBias >= -128) and (XT_FP_BIAS - XtFpBias <= 127) then
      xtensa_addi(reg_xtensa_a7, reg_xtensa_a7, XT_FP_BIAS - XtFpBias)
    else
      xtensa_addmi(reg_xtensa_a7, reg_xtensa_a7, XT_FP_BIAS - XtFpBias);
  end;
  EmitProcCleanupFrameLeaveForTarget;
  InUnwindCleanupPad := True;
  EmitManagedLocalCleanupForTarget(-1);
  InUnwindCleanupPad := False;
  EmitProcCleanupFrameReRaiseForTarget;
  EmitProcCleanupFramePatchSkip(skipPatch);
end;

function ManagedSweepSlotCount(retSymIdx: Integer): Integer;
{ How many slots the scope-exit sweep would actually RELEASE for this return.
  Not how many locals there are -- SXR_NONE slots emit nothing, so counting
  symbols would size the thunk against work it never does.

  This function exists only because the seven per-target copies of the sweep
  were folded onto ONE classification first: it asks ScopeExitReleaseAction the
  same question the emitter asks, so the count cannot drift from what is
  emitted. Against the old seven-copy code there was no single predicate to ask,
  and this would have been an eighth copy of the skip logic. }
var i, n, a1, a2, a3: Integer;
begin
  n := 0;
  if CurProc >= 0 then
    for i := Procs[CurProc].ScopeBase to SymCount - 1 do
      if (not SymSkipScopeExitRelease(i)) and
         SymReleasedAtScopeExit(i) and (i <> retSymIdx) and
         (ScopeExitReleaseAction(i, a1, a2, a3) <> SXR_NONE) then
        Inc(n);
  ManagedSweepSlotCount := n;
end;

const
  { Below this many releasable slots the sweep is smaller than the thunk that
    would replace it. The thunk costs jmp(5) + sub(4) + add(4) + ret(1) = 14
    bytes once, plus call(5) per return; inlining costs the sweep's own S bytes
    per return. For the first return that can use it (the second overall) the
    trade is S > 5*2 + 14, i.e. about 24 bytes, and one released slot is a lea
    or a mov plus a call, so roughly 12 to 20. Three is the first count that
    clears 24 bytes at the WORST case of two returns; every further return is
    pure saving.

    THIS NUMBER IS DERIVED FROM INSTRUCTION ENCODING SIZES, NOT SWEPT. What is
    measured is the OUTCOME at this setting (-31.9% on the compiler's own
    artefact); the threshold's own sensitivity is untested, and 2 or 4 may well
    be better. Do not quote 3 as an optimum -- it is a conservative floor
    chosen so the change cannot lose bytes on the smallest body it fires on. }
  SWEEP_THUNK_MIN_SLOTS = 3;

procedure EmitSweepThunkStackAdjust(opening: Boolean);
{ Restore the mod-16 residue the INLINE sweep would have seen, because a call
  has already pushed a return address and the sweep makes calls of its own.

  THE CONSTANT DIFFERS PER TARGET AND MUST NOT BE COPIED BETWEEN THEM: the push
  is 8 bytes on x86-64 and 4 on i386, so the compensation is 8 and 12
  respectively. EmitSharedThunkPrologue (symtab.inc) carries the same warning
  about the same arithmetic -- "same reasoning as the x86-64 arm, different
  arithmetic -- do not copy the constant" -- and it is right, so this is the
  second place that sentence is load-bearing.

  FOR ONE COMMIT THIS CONSTANT HAD NO GUARD, AND THAT WAS FOUND BY BUILDING IT
  WRONG RATHER THAN BY REVIEW. Emitting the x86-64 value (8) on i386 misaligns
  every call the sweep makes, and test_managed_sweep_thunk still printed
  `SWEEPTHUNK OK ok=80000 caught=5000` with an identical allocation census,
  natively on i386, exceptions included. Nothing in the corpus could reach it:
  the sweep's callees are pxx-internal release stubs, no arm of either backend
  emits a MEMORY-OPERAND movaps/movdqa (the x86-64 hits are register-to-register
  and have no alignment requirement), and the EXTERNAL call path re-aligns for
  itself (`and esp,-16`) instead of trusting what it was handed.

  IT IS GUARDED NOW: test_sweep_thunk_preserves_stack_alignment.pas reaches this
  through the one path that runs USER code inside the sweep -- an interface
  local's release goes SXR_INTF -> PXXIntfRelease -> _Release -> Destroy -- and
  reads the alignment by taking the address of a local, no inline asm. It
  compares min against max over every return in ONE body, which covers both arms
  because a body's first return is inline and the rest call the thunk. Change
  either constant and it fails: 4 against 12 on x86-64, 8 against 12 on i386.

  So the adjustment stays for a measured reason and no longer merely a
  contractual one, and it was never inert: symtab.inc:16362 records the fault
  mode for GTK/GLib callees using aligned SSE, and a released interface's
  _Release can call out to exactly that.

  ARM32 IS NOT A DIFFERENT CONSTANT, IT IS A DIFFERENT INSTRUCTION, and the
  reason is the link register. x86 CALL pushes the return address to the stack,
  so the sweep's own calls cannot destroy it. arm32 BL puts it in lr, and the
  sweep calls out on every releasable slot (EmitCallProc, a BL) -- so the FIRST
  release inside the thunk would overwrite the thunk's own return address. The
  save is mandatory for correctness, not for alignment.

  It is 16 bytes and not 8, and that is this arm's whole subtlety. `push {fp,
  lr}` would save lr in 8 bytes and satisfy AAPCS, which requires 8-byte
  alignment at public interfaces -- but it FLIPS the mod-16 residue, and a
  body's first return is always inline while the rest call the thunk, so the two
  paths would see stacks that differ mod 16. Pushing r4 and r5 alongside costs
  nothing (both callee-saved, both restored unchanged) and keeps the residue the
  inline sweep saw, which is the invariant every arm of this function holds. The
  alignment guard asserts min = max of the destructor frame's `and 15` across
  every return in ONE body, so an 8-byte save fails it -- correctly.

  AND THE LINK-REGISTER SAVE ITSELF IS GUARDED, WHICH I FIRST CLAIMED IT WAS
  NOT. Landing this arm I wrote that nothing in the corpus could catch a missing
  lr save, reasoning that the thunk would "simply return to garbage" -- and I
  wrote it in the same commit that carefully separated what was measured from
  what was only read. It was the unmeasured half and it was wrong. Built it that
  way on purpose afterwards, keeping the 16-byte adjustment and dropping only
  the register list (`sub sp,sp,#16` / `add sp,sp,#16`), so the alignment stays
  right and ONLY lr is clobbered:

    test_managed_sweep_thunk   arm32   SIGSEGV (rc=139)
    the alignment guard        arm32   SIGSEGV (rc=139)

  Both rows, loudly. The sweep's first BL overwrites the thunk's return address
  before the thunk can use it, so `bx lr` jumps into the release stub's caller
  and the process dies immediately rather than quietly. This defect class is
  covered on every target that reaches the sweep through a link register, which
  is the remaining three. }
begin
  if TargetArch = TARGET_X86_64 then
  begin
    EmitB($48); EmitB($83);
    if opening then EmitB($EC) else EmitB($C4);
    EmitB($08);                                          { sub/add rsp, 8 }
    if opening then X64DepthAdd(8) else X64DepthAdd(-8);
  end
{$ifndef PXX_NO_ARM32}
  else if TargetArch = TARGET_ARM32 then
  begin
    if opening then EmitI32($E92D4830)                   { push {r4,r5,fp,lr} }
    else            EmitI32($E8BD4830);                  { pop  {r4,r5,fp,lr} }
  end
{$endif}
{$ifndef PXX_NO_AARCH64}
  else if TargetArch = TARGET_AARCH64 then
  begin
    { Same reasoning as arm32 -- BL writes x30 and the sweep BLs on every
      releasable slot -- but the size needs no argument here: AArch64 requires
      sp 16-byte aligned at all times, and stp/ldp of a register PAIR is 16
      bytes exactly. The arm32 arm had to reach 16 by adding r4/r5 to a save
      that only needed lr; this one cannot be written wrong in that direction. }
    if opening then EmitI32($A9BF7BFD)                   { stp x29,x30,[sp,#-16]! }
    else            EmitI32($A8C17BFD);                  { ldp x29,x30,[sp],#16 }
  end
{$endif}
{$ifndef PXX_NO_I386}
  else if TargetArch = TARGET_I386 then
  begin
    EmitB($83);
    if opening then EmitB($EC) else EmitB($C4);
    EmitB($0C);                                          { sub/add esp, 12 }
  end
{$endif}
  else if TargetArch = TARGET_RISCV32 then
  begin
    { Third link-register target, and the FIRST one where the save and the
      alignment are two separate decisions that happen to agree. jal writes ra
      and the sweep jals on every releasable slot (EmitCallProc's riscv32 arm
      ends in `jalr ra, t0, 0`), so ra must be spilled -- same correctness
      argument as arm32 and aarch64.

      The SIZE is 16 for the ordinary reason: the RISC-V calling convention
      requires sp 16-byte aligned, so the residue the inline sweep saw is
      preserved only by a multiple of 16, and 16 is the smallest. ra needs 4
      of those bytes; the other 12 are padding this arm does not name a use
      for. Writing 4 or 8 here would satisfy `sw ra` and misalign sp, and
      neither the arm32 nor the aarch64 arm can tell you that -- arm32 reached
      16 by ADDING registers it did not need, aarch64 got 16 free from stp.
      Do not read this constant off either of them.

      Offset 12 rather than 0 matches the riscv32 prologue at symtab.inc
      (`addi sp,sp,-16; sw ra,12(sp); sw s0,8(sp)`), which is the shape a
      RISC-V unwinder or a human reading a disassembly expects to see. }
    if opening then
      begin rv32_addi(reg_sp, reg_sp, -16); rv32_sw(reg_ra, reg_sp, 12); end
    else
      begin rv32_lw(reg_ra, reg_sp, 12); rv32_addi(reg_sp, reg_sp, 16); end;
  end
  else if TargetArch = TARGET_XTENSA then
  begin
    { Call0 ONLY -- TargetHasSweepThunk refuses windowed, and the reason is
      there rather than here because it is a reason not to have an arm at all.

      Call0's `call0` writes a0, the sweep call0s on every releasable slot, and
      the ordinary prologue has already spilled a0 to its own frame, so a0 is
      dead through the body and live only for the duration of this thunk --
      exactly arm32's lr and riscv32's ra. 16 bytes for the ABI's stack
      alignment, a0 in 4 of them, same split as riscv32; offset 12 matches the
      Call0 prologue's own a0 slot so a disassembly reads the same way in both
      places. }
    if opening then
      begin
        xtensa_addi(reg_xtensa_sp, reg_xtensa_sp, -16);
        xtensa_s32i(reg_xtensa_a0, reg_xtensa_sp, 12);
      end
    else
      begin
        xtensa_l32i(reg_xtensa_a0, reg_xtensa_sp, 12);
        xtensa_addi(reg_xtensa_sp, reg_xtensa_sp, 16);
      end;
  end
  else
    { NAMED, because it was an unnamed fall-through emitting the i386 encoding
      and that was correct only by accident of who gates the caller. Adding a
      target to TargetHasSweepThunk and forgetting THIS arm would have emitted
      `83 EC 0C` -- i386 bytes -- into an aarch64, riscv32 or xtensa body,
      silently. Three more ports are queued behind this function, so the arm
      that does not exist yet must refuse rather than inherit i386's.
      EmitManagedLocalCleanupForTarget makes the same point about its own final
      `end`: an unnamed fall-through is indistinguishable from an unconsidered
      one. }
    Error('compiler error: no sweep-thunk stack adjustment for this target '
          + '(TargetHasSweepThunk admitted a target this function does not '
          + 'have an arm for)');
end;

procedure EmitSweepThunkCall(addr: Integer);
{ CALL the out-of-line sweep at a code offset in THIS body. Not IREmitCodeCall:
  that one is for runtime stubs, records a code ref for DCE and refuses offset
  0. This target is inside the procedure being emitted and moves with it. }
begin
  if (TargetArch = TARGET_X86_64) or (TargetArch = TARGET_I386) then
    begin EmitB($E8); EmitI32(addr - (CodeLen + 4)); end
{$ifndef PXX_NO_ARM32}
  else if TargetArch = TARGET_ARM32 then
    EmitI32($EB000000 or ((((addr - CodeLen) div 4) - 2) and $00ffffff))
{$endif}
{$ifndef PXX_NO_AARCH64}
  else if TargetArch = TARGET_AARCH64 then
    { No -2: arm32's PC reads 8 ahead of the instruction and aarch64's does not,
      so the same-looking displacement is a DIFFERENT arithmetic. Copied from
      ir_codegen_aarch64.inc:4128's bl CoSwitch rather than from the arm32 line
      three above, which is the line it would be natural to copy. }
    EmitI32($94000000 or (((addr - CodeLen) div 4) and $03ffffff))
{$endif}
  else if TargetArch = TARGET_RISCV32 then
    { Not a hand-rolled jal like the three above. riscv32's J-immediate reaches
      +-1 MiB and its own encoder already owns that decision -- Riscv32JalReaches
      picks jal, and falls back to auipc/jalr through reg_t0 when it does not
      reach. A body big enough to need the fallback is exactly the body most
      likely to have the many-return shape that earns a thunk, so open-coding
      `jal` here would have been a range bug that only fires on large code.
      reg_t0 is the same scratch every riscv32 call site already clobbers. }
    EmitRiscv32CallToCode(reg_ra, addr)
  else if TargetArch = TARGET_XTENSA then
    { Call0 only (TargetHasSweepThunk refuses windowed). Its own encoder owns
      the reach decision, as riscv32's does: EmitXtensaCallToCode picks call0
      when XtensaCallReaches and a long call otherwise. The long form scratches
      a9/a10, which are free at a return point -- the result load has not
      happened yet, and the inline sweep already reaches the same helpers
      through the same path. }
    EmitXtensaCallToCode(addr)
  else
    Error('compiler error: no sweep-thunk call encoding for this target');
end;

procedure EmitSweepThunkReturn;
{ Return from the thunk to the return site that called it. }
begin
  if (TargetArch = TARGET_X86_64) or (TargetArch = TARGET_I386) then
    EmitB($C3)                                           { ret }
{$ifndef PXX_NO_ARM32}
  else if TargetArch = TARGET_ARM32 then
    EmitI32($E12FFF1E)                                   { bx lr }
{$endif}
{$ifndef PXX_NO_AARCH64}
  else if TargetArch = TARGET_AARCH64 then
    EmitI32($D65F03C0)                                   { ret (via x30) }
{$endif}
  else if TargetArch = TARGET_RISCV32 then
    rv32_jalr(reg_zero, reg_ra, 0)                       { ret = jalr x0, ra, 0 }
  else if TargetArch = TARGET_XTENSA then
    xtensa_ret                                           { ret (jx a0) -- NOT retw }
  else
    Error('compiler error: no sweep-thunk return encoding for this target');
end;

function TargetHasSweepThunk: Boolean;
{ The targets whose jump/call/return encodings the thunk can spell. The rest
  reach the sweep the old way until each gets its own commit.

  arm32 needed no new jump: EmitProcCleanupFrameSkipForTarget and its patch
  sibling already emit a per-target unconditional branch for the landing pad,
  and the thunk wants exactly that operation. Reusing them rather than growing
  a second jump-over is the point of normalise-dont-special-case -- the second
  path is the one that stays broken.

  XTENSA IS ADMITTED FOR Call0 AND REFUSED FOR WINDOWED, and that is a property
  of the ABI rather than of the target -- which is why the condition reads
  XtensaABI and not TargetArch alone. Two independent walls, either one enough:

    Windowed keeps sp CONSTANT for the whole body on purpose. The caller's
    register-window spill area lives at [sp-16], so `entry` sets sp once and
    `retw` returns without restoring it (symtab.inc says so at the prologue and
    again at the epilogue). A thunk that adjusts sp desyncs that area; a thunk
    that does not adjust sp has nowhere to spill the return address.

    And there is no return address to spill INTO a register either. Windowed's
    a0 is the live return address of the current window, maintained by
    entry/retw and never written by the body, because every windowed call in
    this backend is a `call8`. Entering a thunk with `call0` would overwrite it.
    Entering with `call8` would rotate the window, so the thunk would not see
    the a7 frame pointer the sweep addresses every slot through -- and giving
    the thunk its own `entry`/`retw` makes it a real function with a real frame,
    which is a different change with a different correctness argument.

  So windowed keeps the inline sweep, correctly and not merely for now. Said
  here rather than in EmitSweepThunkStackAdjust, because it is a reason not to
  have an arm at all rather than a reason for one arm's constants. }
begin
  TargetHasSweepThunk :=
    (TargetArch = TARGET_X86_64) or (TargetArch = TARGET_I386)
{$ifndef PXX_NO_ARM32}
    or (TargetArch = TARGET_ARM32)
{$endif}
{$ifndef PXX_NO_AARCH64}
    or (TargetArch = TARGET_AARCH64)
{$endif}
    or (TargetArch = TARGET_RISCV32)
    or ((TargetArch = TARGET_XTENSA) and (XtensaABI <> XTENSA_ABI_WINDOWED))
    ;
end;

function SweepThunkEntryHere: Integer;
{ Pad to the target's CALL-ENTRY alignment, then read CodeLen -- one operation,
  in that order, because reading CodeLen first records the address the padding
  is about to move.

  Deliberately the same shape as SetProcBodyAddrHere (symtab.inc), which exists
  because twenty sites had to pad a proc entry on xtensa and only three did.
  This is the twenty-first such site and it arrived exactly as that comment
  predicted -- CALL0 encodes a WORD offset, xtensa has 3-byte instructions, so a
  thunk placed at whatever CodeLen happened to be is 4-aligned three times in
  four. It is NOT a silent bug: EncodeXtensaCall0 refuses rather than
  truncating, and it refused on the first build of this arm with
  `call0 target 215783 is not 4-aligned`. The guard that made a whole frontend
  unbuildable for xtensa is the guard that caught this in one compile.

  No-op on every other target. }
begin
  if TargetArch = TARGET_XTENSA then
    while (CodeLen mod 4) <> 0 do xtensa_nop;
  SweepThunkEntryHere := CodeLen;
end;

function ProcSweepThunkUsable(p: Integer; retSymIdx: Integer): Boolean;
{ The recorded thunk belongs to the body being emitted RIGHT NOW, and was built
  for this same retSymIdx. Both halves matter -- see the array declarations. }
begin
  ProcSweepThunkUsable :=
    (p >= 0) and (ProcSweepThunkAddr[p] <> 0) and
    (ProcSweepThunkAddr[p] >= Procs[p].BodyAddr) and
    (ProcSweepThunkRetSym[p] = retSymIdx);
end;

procedure EmitProcScopeExitCleanupForTarget(retSymIdx: Integer);
{ The NORMAL-return half: unchain the cleanup frame (if this proc has one),
  then release the managed locals. One call for all six epilogue branches.

  On the targets TargetHasSweepThunk admits, the release half is emitted out of
  line and CALLed once a body is known to have more than one return -- see
  ProcSweepThunkAddr. Everything per-target about that lives in the four
  helpers above (jump-over, stack adjust, call, return), so this procedure is
  target-independent and stays that way as ports land. The frame unchain stays
  inline: it is two instructions and it must run before the sweep on every
  path, including the ones that do not use the thunk.

  WHY A CALL AND NOT A JUMP, given the exception landing pad next door reaches
  its copy of this sweep by jumping. The pad never comes back -- it re-raises.
  A normal return does, and each return then runs a DIFFERENT epilogue tail
  (the result load differs per target and per retSymIdx), so a shared block has
  to return to its caller. That is also why the thunk pays a stack adjust:
  a call has already moved the stack pointer, and the sweep makes calls of its
  own -- EmitSweepThunkStackAdjust, whose constant is per-target. }
var skipPatch, thunkAt: Integer;
begin
  if ProcExceptionCleanupFrameActive then EmitProcCleanupFrameLeaveForTarget;

  if (not TargetHasSweepThunk) or (CurProc < 0) then
  begin
    EmitManagedLocalCleanupForTarget(retSymIdx);
    Exit;
  end;

  { Already have one for this body and this result symbol: just call it. }
  if ProcSweepThunkUsable(CurProc, retSymIdx) then
  begin
    EmitSweepThunkCall(ProcSweepThunkAddr[CurProc]);
    Exit;
  end;

  { Too small to be worth a call, or this is the body's FIRST return and we do
    not yet know there will be another. Emit inline, exactly as before. }
  if (ManagedSweepSlotCount(retSymIdx) < SWEEP_THUNK_MIN_SLOTS) or
     (ProcSweepFirstRet[CurProc] = 0) or
     (ProcSweepFirstRet[CurProc] < Procs[CurProc].BodyAddr) then
  begin
    ProcSweepFirstRet[CurProc] := CodeLen;
    if ProcSweepFirstRet[CurProc] = 0 then ProcSweepFirstRet[CurProc] := 1;  { 0 is the "none" sentinel }
    EmitManagedLocalCleanupForTarget(retSymIdx);
    Exit;
  end;

  { Second return with a sweep worth sharing: place the thunk out of line here,
    jumped over by the fall-through, then call it. Every later return in this
    body takes the branch at the top. The jump/pad/patch shape is the one
    EmitProcCleanupLandingPadForTarget already uses. }
  EmitProcCleanupFrameSkipForTarget(skipPatch);          { jmp over the thunk }
  thunkAt := SweepThunkEntryHere;                        { pads, THEN reads }
  EmitSweepThunkStackAdjust(True);
  EmitManagedLocalCleanupForTarget(retSymIdx);
  EmitSweepThunkStackAdjust(False);
  EmitSweepThunkReturn;
  EmitProcCleanupFramePatchSkip(skipPatch);

  ProcSweepThunkAddr[CurProc] := thunkAt;
  ProcSweepThunkRetSym[CurProc] := retSymIdx;
  EmitSweepThunkCall(thunkAt);
end;
