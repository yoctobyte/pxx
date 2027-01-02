{ SPDX-License-Identifier: MPL-2.0 }
{ ===== IR -> AArch64 machine code (cross target, minimal and growing) =====

  AArch64 (ARM64) target backend. Operates on fixed-width 32-bit instructions.
  Registers used: x0 for expression results, x1..x7 for arguments/temporaries. }

procedure IREmitNodeAarch64(node: Integer); forward;

procedure EmitLoadArgvPtrA64;
{ On entry x0 = argv index. Returns x0 = argv[index] C-string pointer. }
begin
  { BOUND THE INDEX AGAINST argc, which this used to skip entirely: the index
    was scaled and added to the argv base with no compare, so ParamStr(3) with
    no arguments read past argv's NULL terminator into envp and returned 62
    characters of an ENVIRONMENT string -- or segfaulted where that slot was
    unmapped. LO is the UNSIGNED compare, so a negative index is rejected by the
    same instruction, exactly as x86-64's `jb` does.

    Branch-free: neither LSL, ADD nor LDR touches the flags, so one CMP serves
    both CSELs. The index is neutralised BEFORE the load so the load itself
    stays inside the array (out of range reads argv[0], always mapped), and the
    loaded pointer is neutralised after so the caller gets nil. This is the ONE
    loader both the managed and the frozen path call, so both are fixed here.
    bug-a-argv-to-frozen-string-is-unchecked-on-four-untested-targets }
  EmitLoadGlobAddrA64(1, BSS_INITIAL_RSP);
  EmitI32($F9400021);                         { ldr x1, [x1] = initial sp }
  EmitI32($F9400022);                         { ldr x2, [x1] = argc }
  EmitI32($EB02001F);                         { cmp x0, x2 }
  EmitI32($9A9F3000);                         { csel x0, x0, xzr, lo (index) }
  EmitI32($D37DF000);                         { lsl x0, x0, #3 }
  EmitI32($91002021);                         { add x1, x1, #8 (argv base) }
  EmitI32($8B000020);                         { add x0, x1, x0 }
  EmitI32($F9400000);                         { ldr x0, [x0] }
  EmitI32($9A9F3000);                         { csel x0, x0, xzr, lo (pointer) }
end;

procedure EmitArgvToAnsiStringA64;
{ On entry x0 = argv index. Returns x0 = managed string handle. }
var loopStart, donePos, jmpPos, procIdx, nilPos: Integer;
begin
  EmitLoadArgvPtrA64;                         { x0 = src, nil when out of range }
  EmitI32($AA0003E1);                         { mov x1, x0 (src) }
  EmitI32($AA0003E3);                         { mov x3, x0 (scan) }
  EmitLoadImmA64(2, 0);                       { x2 = len }
  { a nil src must not enter the loop -- the first ldrb would fault }
  nilPos := CodeLen; EmitI32($B4000003);      { cbz x3, done }
  loopStart := CodeLen;
  EmitI32($39400064);                         { ldrb w4, [x3] }
  donePos := CodeLen; EmitI32($34000004);     { cbz w4, done }
  EmitI32($91000442);                         { add x2, x2, #1 }
  EmitI32($91000463);                         { add x3, x3, #1 }
  jmpPos := CodeLen; EmitI32($14000000);      { b loop }
  Patch32(donePos, $34000004 or (((CodeLen - donePos) div 4) and $7FFFF) shl 5);
  Patch32(jmpPos, $14000000 or (((loopStart - jmpPos) div 4) and $03FFFFFF));
  Patch32(nilPos, $B4000003 or (((CodeLen - nilPos) div 4) and $7FFFF) shl 5);
  EmitI32($AA0203E0);                         { mov x0, x2 (len) }
  procIdx := FindProc('PXXStrFromLit');
  if procIdx < 0 then Error('compiler error: PXXStrFromLit not found');
  EmitCallProc(procIdx);                           { x0 = managed handle }
end;

{ AAPCS64 defines only W0 for a 32-bit `int` return -- the upper half of X0 is
  unspecified -- while pxx's value model treats every result as full 64-bit. A
  negative int used INLINE (rather than stored to an int first, where the tyInt32
  load sign-extends anyway) therefore read as a large positive: `if f(a,b) != n`
  compared a raw X0 against a sign-extended local and took the wrong branch,
  silently, with no crash.

  A SHARED HELPER on purpose, called from BOTH cdecl arms below. The x86-64
  sibling of this fix was written inline at the direct arm and the indirect arm
  was missed for months (bug-c-crtl-pulled-fn-inline-signed-compare fixed one of
  two); one function that both call is the shape that cannot drift apart again.
  Placed here, above every caller -- an aarch64 helper declared after its first
  caller passed the fixedpoint and --tier quick and was caught only by the FPC
  seed canary.

  Measured 2026-09-01: aarch64 failed BOTH arms, arm32/i386/riscv32 neither
  (32-bit targets have no upper half to be undefined).
  Fixed on the fly 2026-09-01, no ticket; the x86-64 sibling's is
  bug-c-crtl-pulled-fn-inline-signed-compare and LOGBOOK.md carries the line. }
procedure EmitA64WidenSignedNarrowRet(rt: TTypeKind);
begin
  if TypeSigned(rt) and (TypeSlotSize(rt) = 4) then
    EmitI32($93407C00);            { sxtw x0, w0 }
end;

{ `adr x0, #delta' -- the label-address instruction behind GNU `&&label'.
  PC-relative over +/-1MB and therefore needs neither a relocation nor a
  literal pool: the code buffer is loaded contiguously, so (target - here) is
  the same number at build time and at run time. imm21 is a BYTE offset split
  low-2-bits-high-19, which is why immlo lands at bit 29 and not next to immhi. }
function EncodeAdrX0A64(delta: Integer): LongWord;
begin
  if (delta < -1048576) or (delta > 1048575) then
    Error('target aarch64: &&label is more than 1MB from its use -- adr cannot reach it');
  EncodeAdrX0A64 := $10000000
                    or (LongWord(delta and 3) shl 29)
                    or (LongWord((delta shr 2) and $7FFFF) shl 5);
end;


{ x[rd] := the address of a global (BSS or .data offset): `adrp xD, X` +
  `add xD, xD, :lo12:X`, PC-relative, so it reaches the global wherever the
  image is linked -- a kernel at 0xFFFFFFFF80000000 included. It was a 4-byte
  literal (`ldr wD, [pc+8]; b .+8; .word X`, ABS32), which cannot hold an
  address above 4 GiB. The fixup is EmitGlobRef's at the adrp with
  GlobFixHiLo set (riscv32's lui/addi pair is the same shape): the writers
  fill the page into the adrp and the low 12 bits into the add, or write
  ADR_PREL_PG_HI21 + ADD_ABS_LO12_NC. feature-aarch64-kernel-mode-codegen }
procedure EmitLoadGlobAddrA64(rd: Integer; offset: Integer);
var at: Integer;
begin
  at := CodeLen;
  EmitGlobRef(offset);                   { 4 placeholder bytes: the adrp }
  GlobFixHiLo[GlobFixCount - 1] := True;
  Code[at] := Byte(rd);                  { adrp xD, 0 }
  Code[at + 1] := 0; Code[at + 2] := 0; Code[at + 3] := $90;
  EmitI32($91000000 or (rd shl 5) or rd);   { add xD, xD, #0 }
end;

procedure IREmitLeaveExceptionFramesAarch64(count: Integer);
var i: Integer;
begin
  for i := 1 to count do
  begin
    if not EmitThreadSlotAddr(1, BSS_EXC_TOP) then EmitLoadGlobAddrA64(1, BSS_EXC_TOP);
    EmitI32($F94003E2);                                         { ldr x2, [sp] }
    EmitI32($F9000022);                                         { str x2, [x1] }
    EmitI32($910203FF);                                         { add sp, sp, #128 }
  end;
end;

procedure EmitHeapAllocLockedA64;
{ x0 = requested payload bytes. Returns payload pointer in x0. Delegates to the
  Pascal PXXAlloc(size, align=8).

  The HEAP allocator lock is not hand-emitted here — this path delegates to the
  Pascal allocator, which takes PXXHeapSpin under PXX_TS_SOFTLOCK. Corrected
  2026-08-30: this read "Threadsafe locking is x86-64-only", 212 lines above
  this file's OWN port of EmitIoLockStubs and its IR_ATOMIC lowering. aarch64
  supports --threadsafe; see the gate in compiler.pas (the ThreadSafeMode target
  check), which is the authority on the target list. }
var procIdx: Integer;
begin
  EmitLoadImmA64(1, 8);              { mov x1, #8 (align) }
  procIdx := FindProc('PXXAlloc');
  if procIdx < 0 then Error('compiler error: Alloc helper not found in builtin unit');
  EmitCallProc(procIdx);                 { x0 = pointer }
end;

procedure EmitHeapFreeLockedA64;
{ x0 = payload pointer. Delegates to PXXFree(p). nil ignored inside. }
var procIdx: Integer;
begin
  procIdx := FindProc('PXXFree');
  if procIdx < 0 then Error('compiler error: Free helper not found in builtin unit');
  EmitCallProc(procIdx);
end;

procedure EmitStrIncRefA64;
{ x0 = managed-string handle. Retain; x0 preserved. }
var procIdx: Integer;
begin
  EmitI32($F81F0FE0);             { str x0, [sp, #-16]! (save handle; x0 still arg) }
  procIdx := FindProc('PXXStrIncRef');
  if procIdx < 0 then Error('compiler error: PXXStrIncRef not found');
  EmitCallProc(procIdx);
  EmitI32($F84107E0);             { ldr x0, [sp], #16 (restore handle) }
end;

{ ---- static string literals, the aarch64 half ------------------------------
  Every pooled literal is preceded by a ready-made managed-string header
  (InternStr, emit.inc), so a literal that has to become an AnsiString already
  IS one and the address is the whole conversion — no PXXStrFromLit, no
  PXXAlloc, no copy of bytes that are already in the image, and no PXXFree when
  the reference dies. The x86-64 half carries the full note; this is the same
  pass through the same shared representation, which is the point of putting
  the header in the POOL rather than in a per-backend shim.

  One difference worth stating: x86-64 takes its reference with a four-byte
  `inc qword [rax-16]`, and this calls PXXStrIncRef instead. A hand-emitted
  aarch64 retain would have to reproduce the threadsafe arm too (LSE or an
  ldxr/stxr pair), and EmitStrIncRefA64 is the primitive that already gets that
  right. A call is still a fraction of what it replaces, and if it ever shows
  up in a profile the inline form is a separate, testable change.

  Decides AND emits, for the reason spelled out on the x86-64 twin: a caller
  that checks its own predicate can disagree with the emitter, and the way that
  fails here is a destination register never loaded — a wrong value, not a
  crash.
  bug-o-uforth-blocktest-runs-slower-under-pxx-than-under-cpython }
function EmitStaticLitHandleA64(node: Integer): Boolean;
var si: Integer;
begin
  EmitStaticLitHandleA64 := False;
  if OptLevel < 2 then Exit;
  if node < 0 then Exit;
  if IRKind[node] <> IR_CONST_STR then Exit;
  si := InternStr(GetTokenStrFromRaw(IRA[node], IRB[node]));
  if (Strs[si].Len = 0) and (not isNilPy) then
    EmitI32($AA1F03E0)                          { mov x0, xzr — Pascal '' is nil }
  else
  begin
    EmitLoadDataRefA64(0, Strs[si].Offset + 8); { x0 = the handle }
    { No EmitStrIncRefA64 here since 2026-08-30, and on this arch that deletes a
      whole CALL rather than four bytes — the one place the aarch64 port was
      measurably worse than x86-64. PXXStrDecRef now refuses to write a
      saturated block, so there is no decrement left for a retain to balance.
      One change or nothing: this and the builtinheap.pas guards move together. }
  end;
  EmitStaticLitHandleA64 := True;
end;

procedure EmitObjRetainA64;
{ x0 = class instance pointer. Retain; x0 preserved. PXXObjRetain no-ops on an
  instance that carries no refcount header, so a Pascal-created object is safe. }
var procIdx: Integer;
begin
  EmitI32($F81F0FE0);             { str x0, [sp, #-16]! }
  procIdx := FindProc('PXXObjRetain');
  if procIdx < 0 then Error('compiler error: PXXObjRetain not found');
  EmitCallProc(procIdx);
  EmitI32($F84107E0);             { ldr x0, [sp], #16 }
end;

procedure EmitObjReleaseA64;
{ x0 = class instance pointer (nil ok). Release; x0 CLOBBERED, like
  EmitStrDecRefA64 below and unlike EmitObjRetainA64 above — every caller here
  reloads from the saved slot address, and the Pascal callee carries the nil
  check, the PXX_OBJ_MAGIC population guard and the recursive finalizer hook. }
var procIdx: Integer;
begin
  procIdx := FindProc('PXXObjRelease');
  if procIdx < 0 then Error('compiler error: PXXObjRelease not found');
  EmitCallProc(procIdx);
end;

procedure EmitIntfRetainA64;
{ x0 = interface INSTANCE pointer (nil ok). x0 clobbered.

  Not EmitObjRetainA64 with a wider tag range: a boxed interface is refcounted
  through _AddRef/_Release in the IMT, and PXXObjRetain would be a SILENT no-op
  on a manual-lifetime Pascal instance (it fails the [p-8] population guard), so
  the refcount would simply never move. Measured on this target, 2026-09-09:
  with only the x86-64 arms in place, test_variant_holds_interface printed
  `destroyed=0` on the row where the last reference drops -- every other row
  identical to x86-64 and i386, and the object never freed.
  bug-p-a-variant-cannot-hold-an-interface }
var procIdx: Integer;
begin
  procIdx := FindProc('PXXIntfAddRefAny');
  if procIdx < 0 then Error('compiler error: PXXIntfAddRefAny not found');
  EmitCallProc(procIdx);
end;

procedure EmitIntfReleaseA64;
{ x0 = interface INSTANCE pointer (nil ok). x0 clobbered. See EmitIntfRetainA64. }
var procIdx: Integer;
begin
  procIdx := FindProc('PXXIntfReleaseAny');
  if procIdx < 0 then Error('compiler error: PXXIntfReleaseAny not found');
  EmitCallProc(procIdx);
end;

procedure EmitStrDecRefA64;
{ x0 = managed-string handle. x0 clobbered. }
var procIdx: Integer;
begin
  procIdx := FindProc('PXXStrDecRef');
  if procIdx < 0 then Error('compiler error: PXXStrDecRef not found');
  EmitCallProc(procIdx);
end;

procedure EmitSignalRuntimeA64;
{ Libc-free signal support, aarch64 Linux (feature-signal-handlers; the x86-64
  slice is b336). Same three stubs + 64-slot BSS hook table as x86-64, but the
  per-arch contract DIFFERS in two ways that make this its own port:

  - **No SA_RESTORER.** arm64 does not define __ARCH_HAS_SA_RESTORER, so the
    kernel struct sigaction is { handler(8), flags(8), mask(8) } — NO restorer
    field, and sa_mask sits at offset **16**, not 24 as on x86-64. The kernel
    supplies the sigreturn trampoline itself (it lands in x30), so `ret` out of
    the handler goes to it. Setting SA_RESTORER here would corrupt the mask.
  - **x30 must be saved across the hook call.** x86-64's return address is on
    the stack, so `call hook; ret` is naturally safe; on aarch64 `blr` clobbers
    x30 (= the kernel's trampoline address), so dispatch frames with stp/ldp.

  Clobbering callee-saved regs inside the handler is fine: the kernel restores
  the whole register file from the ucontext at rt_sigreturn.
  Syscalls: rt_sigaction=134, getpid=172, kill=129. Hex verified against
  aarch64-linux-gnu-as. }
var jmpOver, dispatchAt, adrAt, imm, cbzAt, bAt, altQFail, altKeep: Integer;
begin
  EmitI32($14000000); jmpOver := CodeLen - 4;   { b .end (patched below) }

  { --- dispatch (SA_SIGINFO ABI: w0 = sig, x1 = siginfo_t*, x2 = ucontext_t*) --- }
  SigDispatchAddr := CodeLen;
  dispatchAt := CodeLen;
  EmitI32($A9BF7BFD);   { stp  x29, x30, [sp, #-16]!   (x30 = kernel trampoline) }
  EmitI32($910003FD);   { mov  x29, sp }

  { Park si_code / si_addr / ucontext* while the kernel's argument registers are
    still live — the hook is a parameterless Pascal proc (that ABI is deliberately
    unchanged), so the slots are how it learns anything about the fault.

    siginfo_t is { si_signo(0), si_errno(4), si_code(8), union }, and the union is
    pointer-aligned, so on a 64-bit target si_addr sits at 16. si_code is a SIGNED
    int (SI_USER=0, SI_QUEUE=-1, SI_TKILL=-6...), hence ldrsw, not ldr w. x1 nil
    is defensive only (a handler installed without SA_SIGINFO by other means):
    two instructions to turn a would-be handler-time SIGSEGV into zeroed slots.
    All hex verified against aarch64-linux-gnu-as. }
  EmitI32($2A0003EA);   { mov  w10, w0         sig, zero-extended into x10 }
  EmitLoadGlobAddrA64(9, BSS_SIG_NUM);
  EmitI32($F900012A);   { str  x10, [x9] }
  EmitLoadGlobAddrA64(9, BSS_SIG_CTX);
  EmitI32($F9000122);   { str  x2, [x9]        ucontext* }
  EmitLoadGlobAddrA64(9, BSS_SIG_INFO);
  EmitI32($F9000121);   { str  x1, [x9]        siginfo*, for SA_SIGINFO C handlers }
  cbzAt := CodeLen;
  EmitI32($B4000001);   { cbz  x1, .nosi       (patched) }
  EmitI32($B980082A);   { ldrsw x10, [x1, #8]  si_code, sign-extended }
  EmitI32($F940082B);   { ldr  x11, [x1, #16]  si_addr }
  bAt := CodeLen;
  EmitI32($14000000);   { b    .st             (patched) }
  { .nosi }
  Patch32(cbzAt, $B4000001 or ((((CodeLen - cbzAt) div 4) and $7FFFF) shl 5));
  EmitI32($D280000A);   { mov  x10, #0 }
  EmitI32($D280000B);   { mov  x11, #0 }
  { .st }
  Patch32(bAt, $14000000 or (((CodeLen - bAt) div 4) and $03FFFFFF));
  EmitLoadGlobAddrA64(9, BSS_SIG_CODE);
  EmitI32($F900012A);   { str  x10, [x9] }
  EmitLoadGlobAddrA64(9, BSS_SIG_ADDR);
  EmitI32($F900012B);   { str  x11, [x9] }

  EmitI32($7100041F);   { cmp  w0, #1 }
  EmitI32($5400012B);   { b.lt .out  (+9 words — the glob load below is 2 words) }
  EmitI32($7101001F);   { cmp  w0, #64 }
  EmitI32($540000EC);   { b.gt .out  (+7 words) }
  EmitLoadGlobAddrA64(9, BSS_SIG_HOOKS);        { x9 = &hooks (2 words: adrp + add) }
  EmitI32($5100040A);   { sub  w10, w0, #1 }
  EmitI32($F86A792B);   { ldr  x11, [x9, x10, lsl #3] }
  EmitI32($B400008B);   { cbz  x11, .dfl  (+4 words) }
  EmitI32($D63F0160);   { blr  x11        (Pascal hook; returning resumes) }
  { .out }
  EmitI32($A8C17BFD);   { ldp  x29, x30, [sp], #16 }
  EmitI32($D65F03C0);   { ret  -> kernel trampoline -> rt_sigreturn }
  { .dfl: no hook — revert to SIG_DFL and re-raise, so an unhandled signal
    still terminates with proper killed-by-signal status. }
  EmitI32($2A0003F3);   { mov  w19, w0                 (sig; syscalls preserve x1-x30) }
  EmitLoadGlobAddrA64(9, BSS_SIG_SCRATCH);      { x9 = &scratch }
  EmitI32($D280000A);   { mov  x10, #0 }
  EmitI32($F900012A);   { str  x10, [x9]       handler = SIG_DFL }
  EmitI32($F900052A);   { str  x10, [x9, #8]   flags   = 0 }
  EmitI32($F900092A);   { str  x10, [x9, #16]  mask    = 0   (NO restorer slot) }
  EmitI32($2A1303E0);   { mov  w0, w19 }
  EmitI32($AA0903E1);   { mov  x1, x9 }
  EmitI32($D2800002);   { mov  x2, #0 }
  EmitI32($D2800103);   { mov  x3, #8 }
  EmitI32($D28010C8);   { mov  x8, #134        rt_sigaction }
  EmitSvcA64;   { svc  #0 }
  EmitI32($D2801588);   { mov  x8, #172        getpid }
  EmitSvcA64;   { svc  #0              x0 = pid }
  EmitI32($AA1303E1);   { mov  x1, x19         sig }
  EmitI32($D2801028);   { mov  x8, #129        kill }
  EmitSvcA64;   { svc  #0 }
  EmitI32($A8C17BFD);   { ldp  x29, x30, [sp], #16 }
  EmitI32($D65F03C0);   { ret }

  { --- sethook (w0 = sig, x1 = handler), falls through into install --- }
  SigSetHookAddr := CodeLen;
  EmitLoadGlobAddrA64(9, BSS_SIG_HOOKS);
  EmitI32($5100040A);   { sub  w10, w0, #1 }
  EmitI32($1200154A);   { and  w10, w10, #63   keep the store in-table }
  EmitI32($F82A7921);   { str  x1, [x9, x10, lsl #3] }

  { --- install (w0 = sig): sigaction{dispatch, SA_RESTART, mask=0} --- }
  SigInstallAddr := CodeLen;
  EmitI32($2A0003EC);   { mov  w12, w0         save sig }
  EmitLoadGlobAddrA64(9, BSS_SIG_SCRATCH);
  adrAt := CodeLen;
  imm := dispatchAt - adrAt;                    { adr x10, dispatch (PC-relative) }
  EmitI32($10000000 or ((imm and 3) shl 29) or ((((imm div 4)) and $7FFFF) shl 5) or 10);
  EmitI32($F900012A);   { str  x10, [x9]       handler = dispatch }
  { sigaltstack(2) FIRST, then SA_ONSTACK in the flags below — neither works
    alone. Without both, a stack-overflow SIGSEGV is unhandleable on this
    target: the fault happens BECAUSE there is no stack left, so the kernel
    cannot push a signal frame onto the faulting stack and kills the process
    outright. Measured before this: exit 139 with the hook never entered, on
    all four non-x86-64 hosted targets
    (bug-a-four-hosted-targets-install-signal-handlers-without-an-altstack).

    stack_t here is { ss_sp(8), ss_flags(4 + 4 pad), ss_size(8) }. x12 holds
    the signal number across the call — x0/x1 are the syscall's own arguments,
    and reloading it afterwards is cheaper than a second save.

    Re-registering on every install is deliberate, as on x86-64: sigaltstack is
    idempotent with the same values, and one syscall per SetSignalHandler beats
    carrying a "have we done this yet" flag. The registration is PER-THREAD, so
    a hook installed from a clone(2) thread still gets only the main thread's —
    the same known limit x86-64 carries. }
  { QUERY FIRST, as x86-64 and i386: register pxx's stack only when the
    thread has none (ss_flags SS_DISABLE, bit 1), so a C program's own
    sigaltstack survives a later sigaction().
    bug-a-the-signal-runtime-owns-the-alternate-stack-a-c-program-sets }
  EmitLoadGlobAddrA64(13, BSS_SIG_ALTSS);
  EmitI32($D2800000);   { mov  x0, #0          new = nil }
  EmitI32($AA0D03E1);   { mov  x1, x13         old = &ss }
  EmitI32($D2801088);   { mov  x8, #132        sigaltstack (query) }
  EmitSvcA64Leaf;
  altQFail := CodeLen;
  EmitI32($B5000000);   { cbnz x0, .reg        (patched) query failed: register anyway }
  EmitI32($B94009AA);   { ldr  w10, [x13, #8]  ss_flags }
  altKeep := CodeLen;
  EmitI32($3608000A);   { tbz  w10, #1, .keep  (patched) a stack is set: keep it }
  Patch32(altQFail, $B5000000 or ((((CodeLen - altQFail) div 4) and $7FFFF) shl 5));
  EmitLoadGlobAddrA64(13, BSS_SIG_ALTSS);
  EmitLoadGlobAddrA64(14, BSS_SIG_ALTSTK);
  EmitI32($F90001AE);   { str  x14, [x13]      ss_sp   = base of the buffer }
  EmitI32($D280000A);   { mov  x10, #0 }
  EmitI32($F90005AA);   { str  x10, [x13, #8]  ss_flags = 0 }
  EmitLoadImmA64(10, SIG_ALTSTACK_SIZE);
  EmitI32($F90009AA);   { str  x10, [x13, #16] ss_size }
  EmitI32($AA0D03E0);   { mov  x0, x13         new }
  EmitI32($D2800001);   { mov  x1, #0          old = nil }
  EmitI32($D2801088);   { mov  x8, #132        sigaltstack }
  EmitSvcA64Leaf;   { svc  #0 }
  Patch32(altKeep, $3608000A or ((((CodeLen - altKeep) div 4) and $3FFF) shl 5));
  EmitLoadGlobAddrA64(9, BSS_SIG_SCRATCH);
  EmitI32($52A2000B);   { movz w11, #$1000, lsl #16   SA_RESTART (NO SA_RESTORER on arm64) }
  EmitI32($7280008B);   { movk w11, #4               ...or SA_SIGINFO -> $10000004 }
  { orr w11, w11, #$08000000 — SA_ONSTACK, giving flags $18000004. Logical
    immediate, so the constant is a bitmask pattern rather than a literal: for a
    single set bit at position 27 in a 32-bit register, N=0, imms=0 (one bit)
    and immr=5 (rotate bit 0 right by 32-27). }
  EmitI32($3205016B);
  { SA_SIGINFO ($04) is what makes the kernel pass siginfo_t*/ucontext_t* in
    x1/x2 — without it the fault CAUSE is unknowable (si_code is the only
    carrier; see BSS_SIG_CODE). arm64 has no SA_RESTORER either way and the
    kernel supplies the trampoline, so unlike i386/arm32 there is no restorer to
    flip alongside it. }
  EmitI32($F900052B);   { str  x11, [x9, #8]   flags }
  EmitI32($D280000A);   { mov  x10, #0 }
  EmitI32($F900092A);   { str  x10, [x9, #16]  mask = 0 }
  EmitI32($2A0C03E0);   { mov  w0, w12 }
  EmitI32($AA0903E1);   { mov  x1, x9 }
  EmitI32($D2800002);   { mov  x2, #0 }
  EmitI32($D2800103);   { mov  x3, #8 }
  EmitI32($D28010C8);   { mov  x8, #134        rt_sigaction }
  EmitSvcA64Leaf;   { svc  #0 }
  EmitI32($D65F03C0);   { ret }

  Patch32(jmpOver, $14000000 or (((CodeLen - jmpOver) div 4) and $03FFFFFF));
end;

procedure EmitIoLockStubsA64;
{ --threadsafe statement-atomic console I/O, the aarch64 port of EmitIoLockStubs.
  Reentrant owner-tid spinlock: BSS_IO_OWNER = owning tid (0 = free), BSS_IO_DEPTH
  = the owner's nesting depth, so a write argument that itself writes cannot
  self-deadlock. gettid (svc 178) per I/O statement; the futex-free spinlock uses
  LL/SC (ldaxr/stlxr) for acquire/release ordering. Fronted by a branch so it is
  reached only via bl. x9=&owner, x13=&depth held across the gettid syscall (the
  aarch64 syscall ABI preserves x1-x30). Hex verified against aarch64-linux-gnu-as. }
var jmpOver: Integer;
begin
  EmitI32($14000000); jmpOver := CodeLen - 4;   { b .end (patched below) }
  IOLockAddr := CodeLen;
  EmitLoadGlobAddrA64(9, BSS_IO_OWNER);
  EmitLoadGlobAddrA64(13, BSS_IO_DEPTH);
  EmitI32($D2801648);   { mov  x8, #178          gettid }
  EmitSvcA64Leaf;   { svc  #0                x0 = tid }
  EmitI32($F940012A);   { ldr  x10, [x9]         current owner }
  EmitI32($EB00015F);   { cmp  x10, x0 }
  EmitI32($540000A0);   { b.eq bump  (+5, already ours) }
  EmitI32($C85FFD2B);   { ldaxr x11, [x9]        (spin) }
  EmitI32($B5FFFFEB);   { cbnz x11, spin  (-1, owned by other) }
  EmitI32($C80CFD20);   { stlxr w12, x0, [x9]    take with our tid }
  EmitI32($35FFFFAC);   { cbnz w12, spin  (-3, sc failed) }
  EmitI32($F94001AA);   { ldr  x10, [x13]        (bump) }
  EmitI32($9100054A);   { add  x10, x10, #1 }
  EmitI32($F90001AA);   { str  x10, [x13] }
  EmitI32($D65F03C0);   { ret }

  IOUnlockAddr := CodeLen;
  EmitLoadGlobAddrA64(9, BSS_IO_OWNER);
  EmitLoadGlobAddrA64(13, BSS_IO_DEPTH);
  EmitI32($F94001AA);   { ldr  x10, [x13] }
  EmitI32($D100054A);   { sub  x10, x10, #1 }
  EmitI32($F90001AA);   { str  x10, [x13] }
  EmitI32($B500004A);   { cbnz x10, keep  (+2, still nested) }
  EmitI32($F900013F);   { str  xzr, [x9]         release: owner := 0 }
  EmitI32($D65F03C0);   { ret  (keep) }

  Patch32(jmpOver, $14000000 or (((CodeLen - jmpOver) div 4) and $03FFFFFF));
end;

{ ===== FROZEN-STRING LENGTH PREFIX, aarch64 =====
  The width-aware trio, so the prefix size is decided by a KIND rather than
  spelled as a literal 8 at each site. Register numbers are parameters because
  this backend does not have x86-64's fixed rdi/rsi convention — the frozen
  paths here use x5/x6 in one arm and x0/x1 in another.

  The encodings differ only in the size field, and the byte forms are the W
  register: STRB/LDRB write and read 32-bit, and LDRB ZERO-EXTENDS into the
  full X register, which is what makes the loaded length safe to use directly
  as a 64-bit byte count. A sign-extending load here would be a length in the
  billions on any string longer than 127.
  feature-p-implement-the-real-tyshortstring-byte-prefix-layout }

procedure EmitStoreStrLenA64(lenReg, bufReg: Integer; dstTk: TTypeKind);
{ [x<bufReg>] := x<lenReg>, at dstTk's prefix width. Pass lenReg 31 for the
  zero register, which is how the empty-string arm writes a 0 length. }
begin
  if FrozenStrPrefixSize(dstTk) = 1 then
    EmitI32($39000000 or (bufReg shl 5) or lenReg)    { strb w<len>, [x<buf>] }
  else
    EmitI32($F9000000 or (bufReg shl 5) or lenReg);   { str  x<len>, [x<buf>] }
end;

procedure EmitLoadStrLenA64(lenReg, bufReg: Integer; srcTk: TTypeKind);
{ x<lenReg> := [x<bufReg>], at srcTk's prefix width, zero-extended. }
begin
  if FrozenStrPrefixSize(srcTk) = 1 then
    EmitI32($39400000 or (bufReg shl 5) or lenReg)    { ldrb w<len>, [x<buf>] }
  else
    EmitI32($F9400000 or (bufReg shl 5) or lenReg);   { ldr  x<len>, [x<buf>] }
end;

procedure EmitLeaStrDataA64(dstReg, srcReg: Integer; tk: TTypeKind);
{ x<dstReg> := x<srcReg> + tk's prefix size — the address of the first
  CHARACTER. The offset and the prefix width are ONE number; a site that adds 8
  after storing a 1-byte length puts the chars seven bytes too far in, which is
  why this shares FrozenStrPrefixSize with the length helpers rather than
  spelling the number itself. dstReg = srcReg steps a pointer in place. }
begin
  EmitI32($91000000 or (FrozenStrPrefixSize(tk) shl 10) or (srcReg shl 5) or dstReg);
end;

procedure EmitStoreCharAtStrDataA64(charReg, bufReg: Integer; tk: TTypeKind);
{ [x<bufReg> + prefix] := w<charReg> — the single character of a one-char
  string, written where tk says the chars begin. Shares its width with
  EmitStoreStrLenA64 by construction, which is the point: these two are the
  pair that has to agree, and spelling both as a literal 8 is what made them
  able to disagree. }
begin
  EmitI32($39000000 or (FrozenStrPrefixSize(tk) shl 10) or (bufReg shl 5) or charReg);
end;

procedure EmitAnsiStringFromNodeA64(valNode: Integer);
{ Build a managed AnsiString handle in x0 from a literal, char, inline string,
  or existing handle (retained unless a fresh concat/function result). }
var sVal: AnsiString; si, procIdx: Integer; tk: TTypeKind;
begin
  if IRKind[valNode] = IR_CONST_STR then
  begin
    if EmitStaticLitHandleA64(valNode) then Exit;
    sVal := GetTokenStrFromRaw(IRA[valNode], IRB[valNode]);
    si := InternStr(sVal);
    EmitLoadImmA64(0, Strs[si].Len);
    EmitLoadDataRefA64(1, Strs[si].Offset + 8);
    procIdx := FindProc('PXXStrFromLit');
    if procIdx < 0 then Error('compiler error: PXXStrFromLit not found');
    EmitCallProc(procIdx);
    Exit;
  end;
  tk := IntToTypeKind(IRTk[valNode]);
  if tk = tyChar then
  begin
    IREmitNodeAarch64(valNode);   { x0 = char code }
    EmitI32($F81F0FE0);           { str x0, [sp, #-16]! (byte at [sp]) }
    EmitLoadImmA64(0, 1);         { x0 = 1 }
    EmitI32($910003E1);           { add x1, sp, #0 }
    procIdx := FindProc('PXXStrFromLit');
    if procIdx < 0 then Error('compiler error: PXXStrFromLit not found');
    EmitCallProc(procIdx);
    EmitI32($910043FF);           { add sp, sp, #16 }
  end
  else if TypeIsFrozenString(tk) then
  begin
    IREmitNodeAarch64(valNode);   { x0 = inline string buffer }
    EmitI32($AA0003E2);           { mov x2, x0 }
    EmitLoadStrLenA64(0, 2, IRStrTkOf(valNode));   { x0 = len, at the source's width }
    EmitLeaStrDataA64(1, 2, IRStrTkOf(valNode));   { x1 = chars }
    procIdx := FindProc('PXXStrFromLit');
    if procIdx < 0 then Error('compiler error: PXXStrFromLit not found');
    EmitCallProc(procIdx);
  end
  else
  begin
    IREmitNodeAarch64(valNode);   { x0 = handle }
    if not IRNodeOwnsManagedStr(valNode) then
      EmitStrIncRefA64;
  end;
end;

{ Decompose an evaluated string operand value (in x[valueReg]) into
  (src in x[srcReg], len in x[lenReg]). tk selects managed-handle / inline /
  char. For char, charStackOff is the byte offset from sp. }
procedure EmitA64StringParts(valueReg, srcReg, lenReg: Integer; tk: TTypeKind;
                             charStackOff: Integer);
begin
  if tk = tyAnsiString then
  begin
    EmitI32($AA0003E0 or (valueReg shl 16) or srcReg); { mov src, value }
    EmitLoadImmA64(lenReg, 0);
    EmitI32($B4000040 or (valueReg) or (2 shl 5));     { cbz value, +8 }
    { ldur len, [value, #-8] }
    EmitI32($F85F8000 or (valueReg shl 5) or lenReg);
  end
  else if TypeIsFrozenString(tk) then
  begin
    { The length read and the data offset are ONE number — tk's prefix width.
      Callers must pass a kind resolved through IRStrTkOf, not IntToTypeKind of
      a node, or every frozen string looks 8 bytes wide here. }
    EmitLoadStrLenA64(lenReg, valueReg, tk);
    EmitI32($91000000 or (FrozenStrPrefixSize(tk) shl 10) or (valueReg shl 5) or srcReg); { add src, value, #pfx }
  end
  else
  begin
    EmitLoadImmA64(lenReg, 1);
    EmitI32($910003E0 or (charStackOff shl 10) or srcReg); { add src, sp, #off }
  end;
end;

procedure EmitA64CopyBytes(countReg, srcReg, dstReg: Integer);
{ Copy x[countReg] bytes from x[srcReg] to x[dstReg]. Uses w8 as scratch. }
var donePos, loopStart: Integer;
begin
  donePos := CodeLen;
  EmitI32($B4000000 or countReg);                 { cbz count, done (patched) }
  loopStart := CodeLen;
  EmitI32($39400008 or (srcReg shl 5));            { ldrb w8, [src] }
  EmitI32($39000008 or (dstReg shl 5));            { strb w8, [dst] }
  EmitI32($91000400 or (srcReg shl 5) or srcReg);  { add src, src, #1 }
  EmitI32($91000400 or (dstReg shl 5) or dstReg);  { add dst, dst, #1 }
  EmitI32($F1000400 or (countReg shl 5) or countReg); { subs count, count, #1 }
  EmitI32($54000001 or ((((loopStart - CodeLen) div 4) and $7FFFF) shl 5)); { b.ne loop }
  Patch32(donePos, $B4000000 or countReg or ((((CodeLen - donePos) div 4) and $7FFFF) shl 5));
end;

procedure EmitOvfCheckA64(skipBranchEnc: Integer);
{ {$Q+} overflow trap, aarch64 leg: emit the given SKIP branch (a b.cond /
  cbz encoding whose imm19 is patched here), then a call to PXXOverflow —
  taken only when the just-emitted flags/register report a wrapped result
  (feature-overflow-checks-cross-and-intrinsics). }
var pSkip, procIdx: Integer;
begin
  pSkip := CodeLen;
  EmitI32(skipBranchEnc);
  procIdx := FindProc('PXXOverflow');
  if procIdx < 0 then
    Error('{$Q+}: PXXOverflow runtime helper not found (builtinheap not loaded)');
  EmitCallProc(procIdx);
  Patch32(pSkip, skipBranchEnc or ((((CodeLen - pSkip) div 4) and $7FFFF) shl 5));
end;

procedure EmitDivZeroCheckA64;
{ Pre-divide zero check, aarch64 leg: divisor in x1. `cbnz x1, .ok` over a call
  to PXXDivZero, which never returns.

  aarch64's sdiv/udiv do not trap -- the ARM spec says a zero divisor yields 0 --
  so before this, `1 div 0` silently answered 0 while the same program on x86-64
  raised. Shaped like EmitOvfCheckA64 above (patch the skip branch's imm19 after
  the call is emitted); the policy is DivZeroCheckProc's, shared with every
  other backend.
  bug-a-the-div-by-zero-check-is-emitted-on-x86-64-only }
var pSkip, dzProc: Integer;
begin
  dzProc := DivZeroCheckProc;
  if dzProc < 0 then Exit;
  pSkip := CodeLen;
  EmitI32($B5000001);                       { cbnz x1, .ok  (imm19 patched below) }
  EmitCallProc(dzProc);
  Patch32(pSkip, $B5000001 or ((((CodeLen - pSkip) div 4) and $7FFFF) shl 5));
end;

procedure A64I128ToDouble(signed: Boolean); forward;   { ir_codegen_a64_i128.inc }
procedure A64I128OperandAsDouble(n: Integer); forward;

procedure EmitCvtIntToF64A64(dReg, xReg: Integer; srcTk: TTypeKind);
{ int -> double: scvtf for signed sources, ucvtf for unsigned 64-bit ones —
  scvtf converted a qword >= 2^63 to a negative double
  (bug-pascal-qword-to-double-signed). }
begin
  { an __int128 is in x0:x1; from any other register its high half is gone }
  if TypeIsInt128(srcTk) then
  begin
    if (xReg <> 0) or (dReg <> 0) then
      Error('__int128: this conversion to a floating type is not supported yet on aarch64 (feature-c-int128-what-is-left)');
    A64I128ToDouble(srcTk = tyInt128);          { double bits in x0 }
    EmitI32($9E670000);                         { fmov d0, x0 }
    Exit;
  end;
  if (srcTk = tyUInt64) or (srcTk = tyNativeUInt) then
    EmitI32($9E630000 or (xReg shl 5) or dReg)   { ucvtf d<d>, x<n> }
  else
    EmitI32($9E620000 or (xReg shl 5) or dReg);  { scvtf d<d>, x<n> }
end;

procedure EmitClampLenToStrCapA64(lenReg, cap: Integer);
{ Clamp x[lenReg] (a source string length about to be copied into a frozen
  inline buffer) to the destination capacity — truncating `string[N]`
  assignment; without it the copy overruns the slot
  (bug-pascal-shortstring-no-truncation-buffer-overrun). x10 scratch. }
begin
  if cap <= 0 then cap := DEFAULT_STR_CAP;
  EmitLoadImmA64(10, cap);
  EmitI32($EB0A001F or (lenReg shl 5));   { cmp x[len], x10 }
  EmitI32($5400004D);                     { b.le +2 (keep) }
  EmitI32($AA0A03E0 or lenReg);           { mov x[len], x10 }
end;

procedure EmitWriteCStrA64;
{ x0 = PChar (NUL-terminated) -> strlen + write to stdout. Mirrors x86-64
  EmitWriteCStr so write(PChar) prints the string, not the pointer value. }
begin
  EmitI32($AA0003E1);   { mov x1, x0 (buf) }
  EmitI32($AA1F03E2);   { mov x2, xzr (len) }
  { scan: }
  EmitI32($39400003);   { ldrb w3, [x0] }
  EmitI32($34000083);   { cbz w3, done (+4 instr) }
  EmitI32($91000400);   { add x0, x0, #1 }
  EmitI32($91000442);   { add x2, x2, #1 }
  EmitI32($17FFFFFC);   { b scan (-4 instr) }
  { done: }
  EmitI32($D2800000 + (CurWriteFd shl 5));   { mov x0, #fd }
  EmitI32($D2800808);   { mov x8, #64 (sys_write) }
  EmitSvcA64;   { svc #0 }
end;

{ Double BITS in x0 -> the runtime float writers, which carry the non-finite
  guards and (for Sci) the exact decimal expansion. These were three separate
  hand-written aarch64 routines duplicating the portable helpers; the Nat and
  Fixed pair still had the pre-guard normalise loops, so writeln(Inf:0:2) on
  aarch64 printed 92233720368547758.07 and NaN printed 0.00 — silent wrong
  numbers rather than a hang, which is the worse half of the same defect.
  Shimming them matches what arm32/i386/riscv32 already do.
  bug-a-writeln-nonfinite-float-aarch64-emitters-unchecked }
procedure EmitFloatCallWriterA64(const name: AnsiString; a1: Integer; a2: Integer; passArgs: Boolean);
{ Fixed takes (p, decimals, width), Sci takes (p, fracdigits, expdigits), Nat
  takes p alone. `passArgs` says which explicitly — it used to be inferred from
  `decs >= 0`, which held only while Nat and Sci both passed -1. }
var procIdx: Integer;
begin
  EmitI32($F81F0FE0);        { str x0, [sp, #-16]!  — the double bits }
  EmitI32($910003E0);        { mov x0, sp           — arg0 = &value   }
  if passArgs then
  begin
    EmitLoadImmA64(1, a1);   { arg1 }
    EmitLoadImmA64(2, a2);   { arg2 }
  end;
  procIdx := FindProc(name);
  if procIdx < 0 then Error('compiler error: float writer helper not found');
  EmitCallProc(procIdx);
  EmitI32($910043FF);        { add sp, sp, #16 }
end;

procedure EmitWriteFloatNatA64;
begin
  EmitFloatCallWriterA64('PXXWriteFloatNat', 0, 0, False);
end;

procedure EmitWriteFloatFixedA64(width, decimals: Integer);
begin
  EmitFloatCallWriterA64('PXXWriteFloatFixed', decimals, width, True);
end;

procedure EmitWriteFloatSciA64(fracdigits, expdigits: Integer);
{ Double BITS in x0 -> <' '|'-'>d.<frac>E<'+'|'-'><exp>, via PXXWriteFloatSci.

  Was ~180 lines of hand-written aarch64 carrying the same normalise-by-repeated-
  division loop as the x86-64 emitter, and wrong the same way: adrift from the
  16th digit, and the wrong EXPONENT for 1e200. Shimmed onto the runtime helper
  (bug-a-writeln-float-exponent-form-not-correctly-rounded), and as of
  2026-08-19 it also goes through the SHARED EmitFloatCallWriterA64 rather than
  repeating that helper's spill/call/restore inline — the duplication was
  invisible while the sci path passed no arguments and would have had to be
  fixed twice the moment it did. }
begin
  EmitFloatCallWriterA64('PXXWriteFloatSci', fracdigits, expdigits, True);
end;

procedure EmitVariantClearA64Ex(zeroSlot: Boolean);
{ x0 = variant slot address. Releases the managed payload and, when zeroSlot,
  resets the slot to VT_EMPTY. Preserves x0.

  zeroSlot=False is the ASSIGNMENT half — the Pascal twin is
  PXXVarReleasePayload (builtinheap.pas), whose header carries the full note. In
  short: a variant-to-variant store is retain(src) / release(dest) / copy 16
  bytes, and zeroing dest when dest IS src wiped the bytes the copy was about to
  read, so `v := v` came back Empty.
  bug-a-a-variant-assigned-to-itself-becomes-empty }
var pDone, pRel, pObj, pObj2, pSkip, pIntf, pSkip2: Integer;
begin
  { Managed payload = VT_STRING, or any tag in the promotable-int block (a promo
    too large for the inline tier rides in a variant as a managed AnsiString of
    its decimal). Nothing else uses a tag at or above VT_PROMO_BASE, so the
    upper bound is unnecessary here — one lower-bound compare covers the whole
    reserved block. Without this arm every promo-holding variant LEAKED. }
  EmitI32($F81F0FE0);                                           { str x0, [sp, #-16]! }
  EmitI32($F9400000);                                           { ldr x0, [x0] (tag) }
  EmitI32($F100181F);                                           { cmp x0, #6 (VT_STRING) }
  pRel := CodeLen;
  EmitI32($54000000);                                           { b.eq .rel }
  { The OBJECT tags are a RANGE (VT_OBJ_FIRST..VT_OBJ_LAST), released through
    the object blob because a refcounted object block shares the string header
    protocol but needs the [p-8] population guard and the recursive finalizer.
    Tags ABOVE the range fall through to the promo test and out, which is what
    they need: a classref / callable / builtin-type owns no heap block.
    Without this arm every object-holding variant slot LEAKED on this target,
    while x86-64 and i386 released it — measured on aarch64 under qemu once
    NilPy could build for it at all: storing `Inner(i)` into a variant field
    400k times went 10604 kB -> 31212 kB, and is flat with the arm.
    feature-nilpy-object-reclamation }
  EmitI32($F1001C1F);                                           { cmp x0, #7 (VT_OBJ_FIRST) }
  pObj2 := CodeLen;
  EmitI32($5400000B);                                           { b.lt .notobj }
  EmitI32($F100281F);                                           { cmp x0, #10 (VT_OBJ_LAST) }
  pObj := CodeLen;
  EmitI32($5400000D);                                           { b.le .objchk }
  { .notobj }
  Patch32(pObj2, $5400000B or (((CodeLen - pObj2) div 4) and $7FFFF) shl 5);
  { A BOXED INTERFACE gets its OWN equality test rather than an extension of the
    range above -- see EmitIntfRetainA64 for why widening the range is a silent
    leak rather than a crash. bug-p-a-variant-cannot-hold-an-interface }
  EmitI32($F100381F);                                           { cmp x0, #14 (VT_INTF_TAG) }
  pIntf := CodeLen;
  EmitI32($54000000);                                           { b.eq .intf }
  EmitI32($F140081F);                                           { cmp x0, #2, lsl #12 (8192) }
  pDone := CodeLen;
  EmitI32($5400000B);                                           { b.lt .done }
  Patch32(pRel, $54000000 or (((CodeLen - pRel) div 4) and $7FFFF) shl 5);
  EmitI32($F94003E0);                                           { ldr x0, [sp] (addr) }
  EmitI32($F9400400);                                           { ldr x0, [x0, #8] }
  EmitStrDecRefA64;
  pSkip := CodeLen;
  EmitI32($14000000);                                           { b .done }
  { .objchk }
  Patch32(pObj, $5400000D or (((CodeLen - pObj) div 4) and $7FFFF) shl 5);
  EmitI32($F94003E0);                                           { ldr x0, [sp] (addr) }
  EmitI32($F9400400);                                           { ldr x0, [x0, #8] }
  EmitObjReleaseA64;
  pSkip2 := CodeLen;
  EmitI32($14000000);                                           { b .done }
  { .intf }
  Patch32(pIntf, $54000000 or (((CodeLen - pIntf) div 4) and $7FFFF) shl 5);
  EmitI32($F94003E0);                                           { ldr x0, [sp] (addr) }
  EmitI32($F9400400);                                           { ldr x0, [x0, #8] }
  EmitIntfReleaseA64;
  { .done }
  Patch32(pDone, $5400000B or (((CodeLen - pDone) div 4) and $7FFFF) shl 5);
  Patch32(pSkip, $14000000 or (((CodeLen - pSkip) div 4) and $03FFFFFF));
  Patch32(pSkip2, $14000000 or (((CodeLen - pSkip2) div 4) and $03FFFFFF));
  if zeroSlot then
  begin
    EmitI32($F94003E0);                                         { ldr x0, [sp] }
    EmitI32($D2800001);                                         { movz x1, #0 }
    EmitI32($F9000001);                                         { str x1, [x0] }
    EmitI32($F9000401);                                         { str x1, [x0, #8] }
  end;
  EmitI32($F84107E0);                                           { ldr x0, [sp], #16 }
end;

procedure EmitVariantClearA64;
begin
  EmitVariantClearA64Ex(True);
end;

procedure EmitVariantReleasePayloadA64;
begin
  EmitVariantClearA64Ex(False);
end;

procedure EmitVariantRetainA64;
var pDone, pRel, pObj, pObj2, pSkip, pIntf, pSkip2: Integer;
begin
  { Same managed-payload test as EmitVariantClearA64, object arm included — see
    there. The two MUST agree: a slot that retains an object and does not
    release it is a leak, and the reverse is a use-after-free. }
  EmitI32($F81F0FE0);                                           { str x0, [sp, #-16]! }
  EmitI32($F9400000);                                           { ldr x0, [x0] (tag) }
  EmitI32($F100181F);                                           { cmp x0, #6 (VT_STRING) }
  pRel := CodeLen;
  EmitI32($54000000);                                           { b.eq .rel }
  EmitI32($F1001C1F);                                           { cmp x0, #7 (VT_OBJ_FIRST) }
  pObj2 := CodeLen;
  EmitI32($5400000B);                                           { b.lt .notobj }
  EmitI32($F100281F);                                           { cmp x0, #10 (VT_OBJ_LAST) }
  pObj := CodeLen;
  EmitI32($5400000D);                                           { b.le .objchk }
  { .notobj }
  Patch32(pObj2, $5400000B or (((CodeLen - pObj2) div 4) and $7FFFF) shl 5);
  { A BOXED INTERFACE gets its OWN equality test rather than an extension of the
    range above -- see EmitIntfRetainA64 for why widening the range is a silent
    leak rather than a crash. bug-p-a-variant-cannot-hold-an-interface }
  EmitI32($F100381F);                                           { cmp x0, #14 (VT_INTF_TAG) }
  pIntf := CodeLen;
  EmitI32($54000000);                                           { b.eq .intf }
  EmitI32($F140081F);                                           { cmp x0, #2, lsl #12 (8192) }
  pDone := CodeLen;
  EmitI32($5400000B);                                           { b.lt .done }
  Patch32(pRel, $54000000 or (((CodeLen - pRel) div 4) and $7FFFF) shl 5);
  EmitI32($F94003E0);                                           { ldr x0, [sp] }
  EmitI32($F9400400);                                           { ldr x0, [x0, #8] }
  EmitStrIncRefA64;
  pSkip := CodeLen;
  EmitI32($14000000);                                           { b .done }
  { .objchk }
  Patch32(pObj, $5400000D or (((CodeLen - pObj) div 4) and $7FFFF) shl 5);
  EmitI32($F94003E0);                                           { ldr x0, [sp] }
  EmitI32($F9400400);                                           { ldr x0, [x0, #8] }
  EmitObjRetainA64;
  pSkip2 := CodeLen;
  EmitI32($14000000);                                           { b .done }
  { .intf }
  Patch32(pIntf, $54000000 or (((CodeLen - pIntf) div 4) and $7FFFF) shl 5);
  EmitI32($F94003E0);                                           { ldr x0, [sp] }
  EmitI32($F9400400);                                           { ldr x0, [x0, #8] }
  EmitIntfRetainA64;
  { .done }
  Patch32(pDone, $5400000B or (((CodeLen - pDone) div 4) and $7FFFF) shl 5);
  Patch32(pSkip, $14000000 or (((CodeLen - pSkip) div 4) and $03FFFFFF));
  Patch32(pSkip2, $14000000 or (((CodeLen - pSkip2) div 4) and $03FFFFFF));
  EmitI32($F84107E0);                                           { ldr x0, [sp], #16 }
end;

{ ===== -O3 unified loop residency, aarch64 mirror (pxx internal ABI §5b) =====

  AAPCS64 already gives the whole design for free on this target: x19-x28 AND
  the low 64 bits of v8-v15 are callee-saved by every conforming callee —
  including dlsym'd C externs and indirect targets — so unlike x86-64 there is
  NO custom convention and NO extern/indirect boundary wrap. The two places
  the discipline still can't see through are shared with x86-64:

    - CoSwitch saves only the GPR callee-saved set per context (x19-x30 +
      exc-top on the switched stack) — the other context owns d8-d13 while we
      are suspended → save/restore the pool around IR_COSWITCH.
    - The exc setjmp buf carries x19-x30+sp but no V registers → snapshot the
      pool at try-entry, restore it on the landing pad, then refresh residents
      from their authoritative frame slots (int residents ARE in the buf and
      get rolled back to the try-entry snapshot → same refresh as x86-64).

  Pools: int x19..x24 (inline emitters that use x19-x21, e.g.
  EmitWriteFloatNatA64, push/pop them — resident-safe), float d8..d13
  (tyDouble only; scalar low-64 = the AAPCS-preserved half). Same tally,
  thresholds, eligibility and choke points as UnifiedResidencyAssign —
  EmitLoadVarA64 reads the register, EmitStoreVarA64 dual-writes + refreshes,
  EmitProcEpilog's aarch64 branch restores the caller's registers. }

{ x9 := x29 + off: one sub/add immediate for a frame slot within 4095 of
  x29, which is nearly all of them. }
procedure A64FrameAddr9(off: Integer);
begin
  if (off < 0) and (off >= -4095) then
    EmitI32($D10003A9 or (LongWord(-off) shl 10))      { sub x9, x29, #-off }
  else if (off >= 0) and (off <= 4095) then
    EmitI32($910003A9 or (LongWord(off) shl 10))       { add x9, x29, #off }
  else
  begin
    EmitLoadImmA64(9, off);
    EmitI32($8B0903A9);                                { add x9, x29, x9 }
  end;
end;

{ A slot ldur/stur reaches straight off x29: a signed 9-bit offset. }
function A64FrameImm9(off: Integer): Boolean;
begin
  A64FrameImm9 := (off >= -256) and (off <= 255);
end;

function A64Imm9Field(off: Integer): LongWord;
begin
  A64Imm9Field := (LongWord(off) and $1FF) shl 12;
end;

procedure FloatPoolSaveA64;
var k: Integer;
begin
  if not FxSaveOn then Exit;
  for k := 0 to FR_RESIDENT_MAX - 1 do
  begin
    A64FrameAddr9(FxSaveBase + 8 * k);
    EmitI32($FD000120 or (8 + k));       { str d(8+k), [x9] }
  end;
end;

procedure FloatPoolRestoreA64;
var k: Integer;
begin
  if not FxSaveOn then Exit;
  for k := 0 to FR_RESIDENT_MAX - 1 do
  begin
    A64FrameAddr9(FxSaveBase + 8 * k);
    EmitI32($FD400120 or (8 + k));       { ldr d(8+k), [x9] }
  end;
end;

{ Reload a resident int's frame slot into its x19..x24 cache with the canonical
  size/sign extension (de-list so EmitLoadVarA64 reads memory — the aarch64
  RegcallRefreshResident). Leaves x0 = the re-extended value, same as x86-64. }
procedure RegcallRefreshResidentA64(idx: Integer); forward;

procedure FloatResidencyRefreshAllA64;
var k: Integer;
begin
  for k := 0 to FrResidentCount - 1 do
  begin
    A64FrameAddr9(Syms[FrResidentSym[k]].Offset);
    EmitI32($FD400120 or (8 + k));       { ldr d(8+k), [x9] }
  end;
end;

procedure UnifiedResidencyAssignA64;
var k, j, t, best, bestCnt, lbl, si, nsyms: Integer;
    islot, fslot, saveOff, reg: Integer;
    Counts: array[0..MAX_LOOPSYM_SCAN - 1] of Integer;
    LCounts: array[0..MAX_LOOPSYM_SCAN - 1] of Integer;
    CSyms:  array[0..MAX_LOOPSYM_SCAN - 1] of Integer;
    seen: Boolean;
begin
  { Arch check FIRST: on x86-64 the x86 pass has already run and filled the
    resident arrays — this mirror must not touch them there. }
  if TargetArch <> TARGET_AARCH64 then Exit;
  FrResidentCount := 0;
  { Recomputed here rather than inherited. UnifiedResidencyAssign does set it
    for every target (it runs before its own arch check), so this is currently
    redundant -- but item 3's correctness on aarch64 would then depend on the
    x86-64 pass having run first, which is a coupling nothing states and a
    reordering would silently break. Same IR, same answer, one scan. }
  RcProcHasExc := False;
  for k := 0 to IRCount - 1 do
    if IRKind[k] = IR_EXC_ENTER then begin RcProcHasExc := True; Break; end;
  if OptLevel < 3 then Exit;
  if CurProc < 0 then Exit;
  if RcSuppressAssign then Exit;
  if CurProcIsGenerator or CurProcIsStackless then Exit;
  for k := 0 to IRCount - 1 do
    if IRKind[k] = IR_ASM then Exit;
  { Tally LOAD/STORE_SYM references inside backward-jump loop ranges — the
    same walk as the x86-64 pass. }
  nsyms := 0;
  for k := 0 to IRCount - 1 do
    if IRKind[k] = IR_JUMP then
    begin
      lbl := IRA[k];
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
  { PXXDBG=a.resid — the same tally dump the x86-64 pass carries, and it matters
    MORE here: residency decisions are invisible in the emitted bytes on every
    target, but on aarch64 a dev box typically has no disassembler for them at
    all, so this is not merely cheaper than reading the output — it is the only
    way to see what the pass decided. }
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
      WriteLn(' target=aarch64');
    end;
  { Ranked selection, per-class budgets: int x19..x24 (slot i -> x(19+i)),
    float d8..d13 (slot i -> d(8+i)). No regcall on aarch64, so the whole GPR
    pool is free. }
  islot := 0; fslot := 0;
  while (islot < 6) or (fslot < FR_RESIDENT_MAX) do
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
          if islot >= 6 then Continue;
          { The table bound, stated rather than implied. islot < 6 already caps
            the REGISTER pool (x19..x24), but the three RcResident* arrays are
            indexed by RcResidentCount, and when they were sized 0..3 nothing
            here said so -- slots 4 and 5 wrote past the end of all three, which
            is bug-a-aarch64-o3-segfaults-the-compiler-on-an-empty-program. }
          if RcResidentCount >= RC_RESIDENT_SLOTS then Continue;
          { Admission is by LOADS, and one is enough — ported from x86-64's
            UnifiedResidencyAssign (item 1 of feature-opt-o3-register-pressure,
            worth 1.9-2.1x there). Residency removes READS; a store dual-writes
            through a register move. The old test here was `Counts[k] <= 3` over
            loads AND stores, which ranked a store-heavy local above a
            load-bearing one and excluded a loop-carried accumulator at exactly
            3 accesses while registers sat idle. A loop-carried accumulator must
            never sit in the frame while a GPR is free. The bound that remains
            is the register pool, not a threshold. }
          if LCounts[k] < 1 then Continue;      { int: at least one loop LOAD }
          if not RegcallScalarType(Syms[si].TypeKind) then Continue;
          if ResidentRegOf(si) <> 0 then Continue;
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
      { save-iff-used: save the caller's d(8+fslot), init the cache from the
        authoritative frame slot. }
      FrResidentSaveOff[fslot] := saveOff;
      A64FrameAddr9(saveOff);
      EmitI32($FD000120 or (8 + fslot));            { str d(8+fslot), [x9] }
      A64FrameAddr9(Syms[si].Offset);
      EmitI32($FD400120 or (8 + fslot));            { ldr d(8+fslot), [x9] }
      FrResidentSym[fslot] := si;
      if PxxDbgEnabled('a.resid') then
        WriteLn('PXXDBG a.resid ASSIGN proc=', Procs[CurProc].Name,
                ' sym=', Syms[si].Name, ' reg=d', 8 + fslot, ' loads=', bestCnt);
      Inc(fslot);
      FrResidentCount := fslot;
    end
    else
    begin
      reg := 19 + islot;
      A64FrameAddr9(saveOff);
      EmitI32($F9000120 or reg);                    { str x(19+islot), [x9] }
      EmitLoadVarA64(si);                           { x0 = canonical frame value (not yet listed) }
      EmitI32($AA0003E0 or reg);                    { mov x(19+islot), x0 }
      RcResidentSym[RcResidentCount] := si;
      RcResidentReg[RcResidentCount] := reg;
      RcResidentSaveOff[RcResidentCount] := saveOff;
      { The pick, not just the tally. On x86-64 a disassembly is the fallback
        evidence that a register was actually claimed; on aarch64 a dev box
        usually has no disassembler for the output at all, so without this line
        there is NO way to tell an admitted local from a rejected one. }
      if PxxDbgEnabled('a.resid') then
        WriteLn('PXXDBG a.resid ASSIGN proc=', Procs[CurProc].Name,
                ' sym=', Syms[si].Name, ' reg=x', reg, ' loads=', bestCnt);
      Inc(RcResidentCount);
      Inc(islot);
    end;
  end;
end;

{ Reserve the 6-slot d8..d13 pool save area for every -O3 aarch64 non-asm body
  (mirror of FloatPoolBoundaryAssign; used only by the IR_COSWITCH wrap and
  the IR_EXC_ENTER snapshot on this target). }
procedure FloatPoolBoundaryAssignA64;
var k: Integer;
begin
  if TargetArch <> TARGET_AARCH64 then Exit;
  FxSaveOn := False;
  if CurProc < 0 then Exit;   { main body: no frame backing, nothing to protect — see FloatPoolBoundaryAssign }
  if OptLevel < 3 then Exit;
  if RcSuppressAssign then Exit;
  for k := 0 to IRCount - 1 do
    if IRKind[k] = IR_ASM then Exit;
  FrameSize := AlignTo(FrameSize + 8 * FR_RESIDENT_MAX, 8);
  FxSaveBase := -FrameSize;
  FxSaveOn := True;
end;

{ C `long double` on aarch64 is IEEE binary128 in a 16-byte, 16-aligned slot
  (AAPCS64; gcc and clang agree). Values still travel as double bits in a
  general register (precision is stage 2 of the ticket), so every memory and
  call boundary converts, the way x86-64 converts through the x87 (EmitX87*):
  A64EmitQ2D narrows the binary128 pattern in x10 (low) : x11 (high) to the
  double in x12, rounding to nearest-even, as __trunctfdf2 does, including
  subnormal results, overflow to infinity and NaN (quieted, top payload
  bits kept); A64EmitD2Q widens the double in x12 into x10:x11, exactly.
  Straight-line code with local branches only. They clobber x10..x15 and
  nothing else: expression state lives in x0/x1/x9 and on the stack, and
  x10..x15 are only held within a sequence of their own (inline asm pins its
  operands there, so a long double asm operand is refused). The algorithm
  was checked against exact rational arithmetic on 500,000 patterns before
  encoding: every double round-trips, and ties, the subnormal range and
  overflow round as the reference does.
  bug-c-long-double-is-8-bytes-in-pxx-and-16-in-gcc, stage 3 }
procedure A64EmitQ2D;
begin
  EmitI32($D370F96D);  { ubfx x13, x11, #48, #15 }
  EmitI32($9240BD6E);  { and x14, x11, #0xffffffffffff }
  EmitI32($D37CEDCE);  { lsl x14, x14, #4 }
  EmitI32($AA4AF1CE);  { orr x14, x14, x10, lsr #60 }
  EmitI32($D37CED4F);  { lsl x15, x10, #4 }
  EmitI32($D28FFFEC);  { mov x12, #0x7fff }
  EmitI32($EB0C01BF);  { cmp x13, x12 }
  EmitI32($540000E1);  { b.ne 0x38 <q2d+0x38> }
  EmitI32($AA0F01CF);  { orr x15, x14, x15 }
  EmitI32($D2EFFE0C);  { mov x12, #0x7ff0000000000000 }
  EmitI32($B400052F);  { cbz x15, 0xcc <q2d+0xcc> }
  EmitI32($AA0E018C);  { orr x12, x12, x14 }
  EmitI32($B24D018C);  { orr x12, x12, #0x8000000000000 }
  EmitI32($14000026);  { b 0xcc <q2d+0xcc> }
  EmitI32($D287800C);  { mov x12, #0x3c00 }
  EmitI32($CB0C01AD);  { sub x13, x13, x12 }
  EmitI32($F11FFDBF);  { cmp x13, #0x7ff }
  EmitI32($5400006B);  { b.lt 0x50 <q2d+0x50> }
  EmitI32($D2EFFE0C);  { mov x12, #0x7ff0000000000000 }
  EmitI32($14000020);  { b 0xcc <q2d+0xcc> }
  EmitI32($F10001BF);  { cmp x13, #0x0 }
  EmitI32($5400010D);  { b.le 0x74 <q2d+0x74> }
  EmitI32($AA0DD1CC);  { orr x12, x14, x13, lsl #52 }
  EmitI32($B6F8038F);  { tbz x15, #0x3f, 0xcc <q2d+0xcc> }
  EmitI32($D37FF9ED);  { lsl x13, x15, #1 }
  EmitI32($B500004D);  { cbnz x13, 0x6c <q2d+0x6c> }
  EmitI32($3600032C);  { tbz w12, #0x0, 0xcc <q2d+0xcc> }
  EmitI32($9100058C);  { add x12, x12, #0x1 }
  EmitI32($14000017);  { b 0xcc <q2d+0xcc> }
  EmitI32($CB0D03ED);  { neg x13, x13 }
  EmitI32($910005AD);  { add x13, x13, #0x1 }
  EmitI32($F100D5BF);  { cmp x13, #0x35 }
  EmitI32($5400024C);  { b.gt 0xc8 <q2d+0xc8> }
  EmitI32($B24C01CE);  { orr x14, x14, #0x10000000000000 }
  EmitI32($D375D1CE);  { lsl x14, x14, #11 }
  EmitI32($AA4FD5CE);  { orr x14, x14, x15, lsr #53 }
  EmitI32($D375D1EF);  { lsl x15, x15, #11 }
  EmitI32($910029AD);  { add x13, x13, #0xa }
  EmitI32($9ACD25CC);  { lsr x12, x14, x13 }
  EmitI32($CB0D03ED);  { neg x13, x13 }
  EmitI32($9ACD21CE);  { lsl x14, x14, x13 }
  EmitI32($AA0E01EF);  { orr x15, x15, x14 }
  EmitI32($360000CC);  { tbz w12, #0x0, 0xc0 <q2d+0xc0> }
  EmitI32($D341FD8C);  { lsr x12, x12, #1 }
  EmitI32($B500004F);  { cbnz x15, 0xb8 <q2d+0xb8> }
  EmitI32($360000CC);  { tbz w12, #0x0, 0xcc <q2d+0xcc> }
  EmitI32($9100058C);  { add x12, x12, #0x1 }
  EmitI32($14000004);  { b 0xcc <q2d+0xcc> }
  EmitI32($D341FD8C);  { lsr x12, x12, #1 }
  EmitI32($14000002);  { b 0xcc <q2d+0xcc> }
  EmitI32($D280000C);  { mov x12, #0x0 }
  EmitI32($9241016D);  { and x13, x11, #0x8000000000000000 }
  EmitI32($AA0D018C);  { orr x12, x12, x13 }
end;

procedure A64EmitD2Q;
begin
  EmitI32($D374F98D);  { ubfx x13, x12, #52, #11 }
  EmitI32($9240CD8E);  { and x14, x12, #0xfffffffffffff }
  EmitI32($F11FFDBF);  { cmp x13, #0x7ff }
  EmitI32($54000061);  { b.ne 0xec <q2dend+0x18> }
  EmitI32($D28FFFED);  { mov x13, #0x7fff }
  EmitI32($1400000C);  { b 0x118 <q2dend+0x44> }
  EmitI32($B500012D);  { cbnz x13, 0x110 <q2dend+0x3c> }
  EmitI32($B400014E);  { cbz x14, 0x118 <q2dend+0x44> }
  EmitI32($DAC011CF);  { clz x15, x14 }
  EmitI32($D1002DEF);  { sub x15, x15, #0xb }
  EmitI32($9ACF21CE);  { lsl x14, x14, x15 }
  EmitI32($9240CDCE);  { and x14, x14, #0xfffffffffffff }
  EmitI32($D287802D);  { mov x13, #0x3c01 }
  EmitI32($CB0F01AD);  { sub x13, x13, x15 }
  EmitI32($14000003);  { b 0x118 <q2dend+0x44> }
  EmitI32($D287800F);  { mov x15, #0x3c00 }
  EmitI32($8B0F01AD);  { add x13, x13, x15 }
  EmitI32($D3440DCA);  { lsl x10, x14, #60 }
  EmitI32($D344FDCB);  { lsr x11, x14, #4 }
  EmitI32($AA0DC16B);  { orr x11, x11, x13, lsl #48 }
  EmitI32($9241018D);  { and x13, x12, #0x8000000000000000 }
  EmitI32($AA0D016B);  { orr x11, x11, x13 }
end;

{ Load a symbol into ANY general register. `EmitLoadVarA64(idx)` is this with
  rd = 0 and is what almost everything wants; the destination parameter exists
  for the binop path, which needs the right operand in x1 while the left sits in
  x0 and must not get a duplicated loader to do it
  (devdocs/dev/normalise-dont-special-case.md — the duplicate is the arm that
  stays broken).

  rd may be anything except x9, which is this routine's one scratch register.
  That restriction is the whole reason the scratch was collapsed onto a single
  register first: while skGlobal used x1 and locals used x9, there was no value
  of rd that was safe for every symbol Kind, and the unsafe one was rd = 1 —
  exactly what the caller below wants, failing only on globals. }
procedure EmitLoadVarA64Dest(idx: Integer; rd: Integer);
var tk: TTypeKind; sz: Integer; sgn: Boolean; rreg: Integer;
begin
  if rd = 9 then
    Error('compiler error: EmitLoadVarA64Dest cannot target x9, its own scratch register');
  { -O3 unified residency: resident reads come from the register cache. The
    frame slot stays authoritative (stores dual-write); the cache holds the
    canonically extended value, exactly like a fresh frame load. }
  rreg := ResidentRegOf(idx);
  if rreg <> 0 then
  begin
    EmitI32($AA0003E0 or (rreg shl 16) or rd);   { mov x(rd), x19..x24 }
    Exit;
  end;
  if Syms[idx].TypeKind = tyDouble then
  begin
    rreg := FloatResidentXmmOf(idx);
    if rreg <> 0 then
    begin
      EmitI32($9E660000 or (rreg shl 5) or rd);  { fmov x(rd), d8..d13 (value model: bits in a gpr) }
      Exit;
    end;
  end;
  tk := Syms[idx].TypeKind;
  sz := TypeSlotSize(tk);
  sgn := TypeSigned(tk);
  { A dynamic array's slot holds a pointer-sized heap handle, not an element, so
    TypeSlotSize(elementType) — 4 for `array of Integer` — would load HALF the
    64-bit handle. EmitStoreVarA64 has carried this exact guard, with this exact
    comment, since `b := a` was fixed on the store side; the LOAD side was left
    without it and stayed invisible while nothing loaded a dyn-array handle
    through this helper. The scope-exit release does, and it segfaulted on a
    truncated pointer. The sibling arm of a double case, which
    devdocs/dev/normalise-dont-special-case.md says to grep for before closing
    the first half. bug-a-i386-and-aarch64-dynamic-array-assignment-has-no-store-arm }
  if Syms[idx].IsArray and (Syms[idx].ArrLen = -1) then
  begin
    sz := TARGET_PTR_SIZE;
    sgn := False;
    { nor is it converted as a Single: every routine with a local `array of
      Single` crashed on return
      bug-a-aarch64-a-local-array-of-single-crashes-on-return }
    tk := tyPointer;
  end;

  { ONE scratch register for the whole helper: x9.

    It used to be two, chosen by an invisible property of the symbol. The
    skGlobal arms materialised the address in x1, the by-ref-param arms
    dereferenced through x1, and the local/param arms used x9 — so WHICH
    register this helper destroyed depended on the symbol's Kind, which is the
    caller's least visible property. That is the blocker
    feature-opt-emitloadvara64-needs-a-destination-register-parameter was parked
    on: a destination-register parameter would self-clobber at rd=1 — the one
    value the aarch64 leaf-operand collapse wants — and only for globals, the
    arm least likely to appear in a quick test.

    x9 is safe as the single scratch because this helper ALREADY destroyed it
    unconditionally on its commonest path (every local, every parameter), so no
    caller can have been relying on it surviving. The change makes x9 dead in
    strictly more cases and x1 dead in strictly fewer. Checked at all 13 call
    sites: the only one holding a live x9 is the residency spill, which does its
    A64FrameAddr9 + str and is finished with x9 before it calls here.

    Collapsing the scratch collapsed the code with it. The address computation
    now happens once per Kind, and the sz/sgn load ladder — which existed in
    THREE copies differing only in their base register — exists once.
    devdocs/dev/normalise-dont-special-case.md: the duplicate is the arm that
    stays broken, and this one had already drifted (see the dyn-array guard
    above, added to the store side and forgotten on the load side). }

  { A local or a value parameter near x29: one ldur straight off the frame
    pointer, where the address used to be formed in x9 first (an immediate,
    an add, then the load). Same widths and extensions as the ladder below. }
  if (Syms[idx].Kind <> skGlobal) and
     not ((Syms[idx].Kind = skParam) and Syms[idx].IsRef) and
     not ((tk = tyExtended) and not Syms[idx].IsArray) and
     A64FrameImm9(Syms[idx].Offset) then
  begin
    if tk = tySingle then
    begin
      EmitI32($B84003A0 or A64Imm9Field(Syms[idx].Offset) or LongWord(rd));  { ldur w(rd), [x29, #off] }
      EmitI32($1E270000 or (rd shl 5));  { fmov s0, w(rd) }
      EmitI32($1E22C000);                { fcvt d0, s0 }
      EmitI32($9E660000 or rd);          { fmov x(rd), d0 }
      Exit;
    end;
    if sz = 1 then
    begin
      if sgn then EmitI32($388003A0 or A64Imm9Field(Syms[idx].Offset) or LongWord(rd))
      else EmitI32($384003A0 or A64Imm9Field(Syms[idx].Offset) or LongWord(rd));
    end
    else if sz = 2 then
    begin
      if sgn then EmitI32($788003A0 or A64Imm9Field(Syms[idx].Offset) or LongWord(rd))
      else EmitI32($784003A0 or A64Imm9Field(Syms[idx].Offset) or LongWord(rd));
    end
    else if sz = 4 then
    begin
      if sgn then EmitI32($B88003A0 or A64Imm9Field(Syms[idx].Offset) or LongWord(rd))
      else EmitI32($B84003A0 or A64Imm9Field(Syms[idx].Offset) or LongWord(rd));
    end
    else
      EmitI32($F84003A0 or A64Imm9Field(Syms[idx].Offset) or LongWord(rd));
    Exit;
  end;

  { x9 := the address to load from. }
  if Syms[idx].Kind = skGlobal then
  begin
    EmitLoadGlobAddrA64(9, Syms[idx].Offset);
  end
  else
  begin
    A64FrameAddr9(Syms[idx].Offset);
    if (Syms[idx].Kind = skParam) and Syms[idx].IsRef then
      EmitI32($F9400129);  { ldr x9, [x9] — follow the reference }
  end;

  { A Single is loaded as 4 bytes and widened to the double the value model
    carries in a general register; sz/sgn do not apply to it. s0/d0 are used as
    the conversion scratch and are clobbered — as they always were. }
  { A long double: its binary128 bytes narrowed to the double the value model
    carries (A64EmitQ2D, which uses x10..x15). }
  if (tk = tyExtended) and not Syms[idx].IsArray then
  begin
    if (rd >= 10) and (rd <= 15) then
      Error('target aarch64: a long double in x' + AIntToStr(rd) +
            ' (an inline asm operand) is not supported');
    EmitI32($A9402D2A);                { ldp x10, x11, [x9] }
    A64EmitQ2D;
    EmitI32($AA0C03E0 or rd);          { mov x(rd), x12 }
    Exit;
  end;

  if tk = tySingle then
  begin
    EmitI32($B9400120 or rd);          { ldr w(rd), [x9] }
    EmitI32($1E270000 or (rd shl 5));  { fmov s0, w(rd) }
    EmitI32($1E22C000);                { fcvt d0, s0 }
    EmitI32($9E660000 or rd);          { fmov x(rd), d0 }
    Exit;
  end;

  if sz = 1 then
  begin
    if sgn then EmitI32($39800120 or rd) else EmitI32($39400120 or rd);
  end
  else if sz = 2 then
  begin
    if sgn then EmitI32($79800120 or rd) else EmitI32($79400120 or rd);
  end
  else if sz = 4 then
  begin
    if sgn then EmitI32($B9800120 or rd) else EmitI32($B9400120 or rd);
  end
  else
    EmitI32($F9400120 or rd);
end;

procedure EmitLoadVarA64(idx: Integer);
begin
  EmitLoadVarA64Dest(idx, 0);
end;

procedure RegcallRefreshResidentA64(idx: Integer);
var k, rreg, saved: Integer;
begin
  rreg := 0; saved := -1;
  for k := 0 to RcResidentCount - 1 do
    if RcResidentSym[k] = idx then begin rreg := RcResidentReg[k]; saved := k; Break; end;
  if rreg = 0 then Exit;
  RcResidentSym[saved] := -1;              { de-list: force a frame load }
  EmitLoadVarA64(idx);                     { x0 = re-extended value from the frame slot }
  RcResidentSym[saved] := idx;             { re-list }
  EmitI32($AA0003E0 or rreg);              { mov x19..x24, x0 }
end;

{ -O3: refresh a resident's register cache from the value ALREADY IN X0, rather
  than re-reading the frame slot written one instruction ago.

  Straight port of x86-64's RegcallRefreshResidentFromRax, and it is the same
  argument: EmitStoreVarA64's dual-write stores x0's low `sz` bytes and then had
  to get the canonically extended value back into x19..x24 -- and did it by
  RELOADING the slot, which on aarch64 costs an immediate materialisation, an
  `add x9, x29, x9` and a load, all on the critical path of every store to a
  resident. Re-extending x0 yields the identical value by construction (the slot
  holds exactly those bytes), so the reload is pure latency.

  This is the residency mechanism working AGAINST itself: the pass exists to
  break the loop-carried store-forward chain through the frame slot, and the
  refresh was re-creating one per store.

  It is also a PREREQUISITE for item 3, not merely an optimisation beside it:
  once the dual-write is skipped the slot is stale, so a refresh that reads the
  slot would load garbage. aarch64 could not have taken item 3 without this.

  Extension encodings are the ones already used elsewhere in this file
  (sxtb/sxth/sxtw at :1340-1342, the `mov w9, w0` zero-extend at :1348) with the
  destination register changed, rather than derived fresh. }
procedure RegcallRefreshResidentFromX0A64(idx: Integer);
var tk: TTypeKind; sz: Integer; sgn: Boolean; rreg: Integer;
begin
  rreg := ResidentRegOf(idx);
  if rreg = 0 then Exit;
  tk := Syms[idx].TypeKind;
  if TypeIsFloat(tk) or ((Syms[idx].Kind = skParam) and Syms[idx].IsRef) then
  begin
    RegcallRefreshResidentA64(idx);   { not a plain scalar in x0 -- slow form }
    Exit;
  end;
  sz := TypeSlotSize(tk);
  sgn := TypeSigned(tk);
  if sz = 1 then
  begin
    if sgn then EmitI32($93401C00)      { sxtb x0, w0 }
    else EmitI32($53001C00);            { uxtb w0, w0 }
  end
  else if sz = 2 then
  begin
    if sgn then EmitI32($93403C00)      { sxth x0, w0 }
    else EmitI32($53003C00);            { uxth w0, w0 }
  end
  else if sz = 4 then
  begin
    if sgn then EmitI32($93407C00)      { sxtw x0, w0 }
    else EmitI32($2A0003E0);            { mov w0, w0 (zero-extends) }
  end;
  { sz = 8: x0 already holds the canonical value }
  EmitI32($AA0003E0 or rreg);           { mov x19..x24, x0 }
end;

{ aarch64 half of PXXDBG=a.poisonslot. Same contract as the x86-64 one, and
  deliberately gated on the SAME shared predicate (ResidentSlotIsDead), so the
  experiment poisons exactly the set item 3 stops writing on this target too.
  Writes exactly TypeSlotSize bytes -- a wider store would corrupt the neighbouring
  slot and manufacture the bug it is hunting. x1 is the scratch EmitStoreVarA64
  itself uses two lines below, which is the evidence it is free here. }
procedure PoisonResidentSlotA64(idx: Integer);
var sz: Integer;
begin
  if not PxxDbgEnabled('a.poisonslot') then Exit;
  if not ResidentSlotIsDead(idx) then Exit;
  sz := TypeSlotSize(Syms[idx].TypeKind);
  EmitLoadImmA64(9, Syms[idx].Offset);
  EmitI32($8B0903A9);                   { add x9, x29, x9 }
  EmitLoadImmA64(1, Integer($5EEDADAD));
  if sz = 1 then EmitI32($39000121)     { strb w1, [x9] }
  else if sz = 2 then EmitI32($79000121){ strh w1, [x9] }
  else if sz = 4 then EmitI32($B9000121){ str  w1, [x9] }
  else EmitI32($F9000121);              { str  x1, [x9] }
end;

{ -O3 W2 on aarch64 -- in-place ALU on a register-resident destination.

  Shares x86-64's predicate exactly (W2InPlaceEligible in symtab.inc, which is
  target-agnostic because ResidentRegOf is), and only the ENCODING differs. That
  is deliberate: one predicate means one definition of what is safe, and the
  aarch64 poison experiment then validates the same set the x86-64 one did.

  The win is LARGER here than on x86-64, for a reason that is worth recording
  because it is not about W2 at all: the aarch64 integer binop has no operand
  scheduling. It still emits the full push/eval/mov/pop dance --

      IREmitNodeAarch64(left) / str x0,[sp,#-16]! / IREmitNodeAarch64(right)
      / mov x1,x0 / ldr x0,[sp],#16 / add x0,x0,x1

  -- which x86-64 stopped doing at -O1 years ago (LeafSymRcxLoadable). So
  `s := s + j` with both operands resident costs about eight instructions
  including a stack round trip, and W2 replaces the whole staging with two:

      add x20, x20, x21 / sxtw x20, w20

  W2 does not FIX that gap, it bypasses it for the shapes it covers. Porting
  -O1's leaf-operand direct load to aarch64 is the real repair and is a separate,
  wider-blast-radius item (it would move -O1 and -O2 output): filed as its own
  work, not smuggled in here.

  Immediate form is restricted to tkPlus/tkMinus with a 12-bit magnitude, which
  is what `add/sub xd, xn, #imm12` encodes directly. AND/ORR/EOR immediates use
  aarch64's bitmask encoding, which is not a simple field, so those fall through
  to the general path rather than being approximated. }
{ aarch64 narrowing of the shared W2 predicate, and it exists because the first
  version of this port did NOT have it and was wrong.

  W2InPlaceEligible admits all five ops with a constant right operand, because
  x86-64 encodes every one of them as `81 /digit imm32`. aarch64 does not: only
  add/sub have a plain 12-bit immediate field, while and/orr/eor use the bitmask
  encoding, which is not a simple field. Emitting the shared predicate's verdict
  through this encoding turned `a := a and $00FFFFFF` into
  `add x20, x20, #(low 12 bits)` -- wrong operation AND a truncated operand.

  Caught by test_o3_resident_inplace at -O3, which is the program written for
  exactly this and the reason it covers all five ops rather than the two the
  benchmark exercises. The comment above claimed the restriction; nothing
  enforced it. A shared predicate is only shared where the two targets can
  actually express the same set -- narrow it on the side that cannot. }
function W2InPlaceEligibleA64(node: Integer): Boolean;
var v, rt, iv: Integer; op: TTokenKind;
begin
  W2InPlaceEligibleA64 := False;
  if not W2InPlaceEligible(node) then Exit;
  v := IRB[node];
  rt := IRB[v];
  if IRKind[rt] = IR_CONST_INT then
  begin
    op := IntToTokenKind(IRC[v]);
    if not ((op = tkPlus) or (op = tkMinus)) then Exit;
    iv := Integer(IRIVal[rt]);
    if (iv < -4095) or (iv > 4095) then Exit;
  end;
  W2InPlaceEligibleA64 := True;
end;

procedure EmitW2InPlaceA64(node: Integer);
var d, v, rt, r, q, sz, opc, iv: Integer; op: TTokenKind; sgn: Boolean;
begin
  d := IRA[node];
  v := IRB[node];
  rt := IRB[v];
  r := ResidentRegOf(d);
  op := IntToTokenKind(IRC[v]);

  if IRKind[rt] = IR_CONST_INT then
  begin
    iv := Integer(IRIVal[rt]);
    { A negative immediate is the same instruction with the opposite mnemonic;
      doing it here rather than refusing keeps `i := i - 1` on the fast path. }
    if ((op = tkPlus) and (iv < 0)) or ((op = tkMinus) and (iv > 0)) then
      EmitI32($D1000000 or (Abs(iv) shl 10) or (r shl 5) or r)   { sub xr, xr, #imm }
    else
      EmitI32($91000000 or (Abs(iv) shl 10) or (r shl 5) or r);  { add xr, xr, #imm }
  end
  else
  begin
    q := ResidentRegOf(IRA[rt]);
    opc := Integer($CA000000);                                     { eor }
    if op = tkPlus then opc := Integer($8B000000)                  { add }
    else if op = tkMinus then opc := Integer($CB000000)            { sub }
    else if op = tkAnd then opc := Integer($8A000000)              { and }
    else if op = tkOr then opc := Integer($AA000000);              { orr }
    EmitI32(opc or (q shl 16) or (r shl 5) or r);         { <op> xr, xr, xq }
  end;

  { Dual-write, unless item 3 has established that nothing can read the slot. }
  sz := TypeSlotSize(Syms[d].TypeKind);
  sgn := TypeSigned(Syms[d].TypeKind);
  if not ResidentSlotIsDead(d) then
  begin
    EmitLoadImmA64(9, Syms[d].Offset);
    EmitI32($8B0903A9);                                   { add x9, x29, x9 }
    if sz = 1 then EmitI32($39000120 or r)                { strb wr, [x9] }
    else if sz = 2 then EmitI32($79000120 or r)           { strh wr, [x9] }
    else if sz = 4 then EmitI32($B9000120 or r)           { str  wr, [x9] }
    else EmitI32($F9000120 or r);                         { str  xr, [x9] }
  end;

  { Re-extend in place -- the identical size/sign rule the refresh applies. }
  if sz = 1 then
  begin
    if sgn then EmitI32($93401C00 or (r shl 5) or r)      { sxtb xr, wr }
    else EmitI32($53001C00 or (r shl 5) or r);            { uxtb wr, wr }
  end
  else if sz = 2 then
  begin
    if sgn then EmitI32($93403C00 or (r shl 5) or r)      { sxth xr, wr }
    else EmitI32($53003C00 or (r shl 5) or r);            { uxth wr, wr }
  end
  else if sz = 4 then
  begin
    if sgn then EmitI32($93407C00 or (r shl 5) or r)      { sxtw xr, wr }
    else EmitI32($2A0003E0 or (r shl 16) or r);           { mov wr, wr (zero-extends) }
  end;

  { PXXDBG=a.w2 -- did it FIRE? There is no aarch64 disassembler on a typical dev
    box, and a pass that silently stops firing is invisible to every correctness
    check we own (this campaign's own central lesson: W2's first x86-64 build
    refused `i := i + 1` with every test still green). Without this line there is
    no instrument that can answer the question on this target. }
  if PxxDbgEnabled('a.w2') then
    WriteLn('PXXDBG a.w2 FIRE proc=', Procs[CurProc].Name,
            ' sym=', Syms[d].Name, ' op=', Ord(op),
            ' reg=x', r, ' slotdead=', ResidentSlotIsDead(d));
end;

procedure EmitStoreVarA64(idx: Integer);
var tk: TTypeKind; sz: Integer;
begin
  tk := Syms[idx].TypeKind;
  sz := TypeSlotSize(tk);
  { A dynamic array's slot holds a pointer-sized heap handle, not an element.
    TypeSlotSize(elementType) (e.g. 4 for `array of Integer`) would truncate the
    64-bit handle to 32 bits — `b := a` then stores a bad pointer and segfaults.
    Force a full pointer-width store. }
  if Syms[idx].IsArray and (Syms[idx].ArrLen = -1) then begin sz := TARGET_PTR_SIZE; tk := tyPointer; end;

  if tk = tySingle then
  begin
    EmitI32($9E670000);    { fmov d0, x0 }
    EmitI32($1E624000);    { fcvt s0, d0 }
    EmitI32($1E260000);    { fmov w0, s0 }
    if Syms[idx].Kind = skGlobal then
    begin
      EmitLoadGlobAddrA64(1, Syms[idx].Offset);
      EmitI32($B9000020);  { str w0, [x1] }
    end
    else if not ((Syms[idx].Kind = skParam) and Syms[idx].IsRef) and
            A64FrameImm9(Syms[idx].Offset) then
      EmitI32($B80003A0 or A64Imm9Field(Syms[idx].Offset))   { stur w0, [x29, #off] }
    else
    begin
      A64FrameAddr9(Syms[idx].Offset);
      if (Syms[idx].Kind = skParam) and Syms[idx].IsRef then
      begin
        EmitI32($F9400121);  { ldr x1, [x9] }
        EmitI32($B9000020);  { str w0, [x1] }
      end
      else
        EmitI32($B9000120);  { str w0, [x9] }
    end;
    Exit;
  end;

  { A long double: the double in x0 widened to its binary128 bytes
    (A64EmitD2Q, x10..x15). x0 keeps the value, as on every other arm. Never
    register-resident: residency takes 8-byte slots only. }
  if (tk = tyExtended) and not Syms[idx].IsArray then
  begin
    if Syms[idx].Kind = skGlobal then
    begin
      EmitLoadGlobAddrA64(9, Syms[idx].Offset);
    end
    else
    begin
      A64FrameAddr9(Syms[idx].Offset);
      if (Syms[idx].Kind = skParam) and Syms[idx].IsRef then
        EmitI32($F9400129);  { ldr x9, [x9] -- follow the reference }
    end;
    EmitI32($AA0003EC);    { mov x12, x0 }
    A64EmitD2Q;
    EmitI32($A9002D2A);    { stp x10, x11, [x9] }
    Exit;
  end;

  if Syms[idx].Kind = skGlobal then
  begin
    EmitLoadGlobAddrA64(1, Syms[idx].Offset);
    if sz = 1 then
      EmitI32($39000020)  { strb w0, [x1] }
    else if sz = 2 then
      EmitI32($79000020)  { strh w0, [x1] }
    else if sz = 4 then
      EmitI32($B9000020)  { str w0, [x1] }
    else
      EmitI32($F9000020); { str x0, [x1] }
  end
  else if ResidentSlotIsDead(idx) then
  begin
    { -O3 item 3: nothing can read this slot, so skip the whole dual-write --
      on aarch64 that is the immediate materialisation and the `add` as well as
      the store, three instructions rather than x86-64's one. The refresh below
      is unaffected: at OptLevel >= 3 it re-extends x0 and never reads memory,
      which is exactly why RegcallRefreshResidentFromX0A64 had to land first. }
  end
  else if not ((Syms[idx].Kind = skParam) and Syms[idx].IsRef) and
          A64FrameImm9(Syms[idx].Offset) then
  begin
    { a local or value parameter near x29: one stur }
    if sz = 1 then EmitI32($380003A0 or A64Imm9Field(Syms[idx].Offset))       { sturb w0 }
    else if sz = 2 then EmitI32($780003A0 or A64Imm9Field(Syms[idx].Offset))  { sturh w0 }
    else if sz = 4 then EmitI32($B80003A0 or A64Imm9Field(Syms[idx].Offset))  { stur w0 }
    else EmitI32($F80003A0 or A64Imm9Field(Syms[idx].Offset));                { stur x0 }
  end
  else
  begin
    A64FrameAddr9(Syms[idx].Offset);
    if (Syms[idx].Kind = skParam) and Syms[idx].IsRef then
    begin
      EmitI32($F9400121);  { ldr x1, [x9] }
      if sz = 1 then
        EmitI32($39000020)  { strb w0, [x1] }
      else if sz = 2 then
        EmitI32($79000020)  { strh w0, [x1] }
      else if sz = 4 then
        EmitI32($B9000020)  { str w0, [x1] }
      else
        EmitI32($F9000020); { str x0, [x1] }
    end
    else
    begin
      if sz = 1 then
        EmitI32($39000120)  { strb w0, [x9] }
      else if sz = 2 then
        EmitI32($79000120)  { strh w0, [x9] }
      else if sz = 4 then
        EmitI32($B9000120)  { str w0, [x9] }
      else
        EmitI32($F9000120); { str x0, [x9] }
    end;
  end;
  { -O3 unified residency dual-write: the frame slot (just written, and
    authoritative) also refreshes the register cache. Doubles copy the bits
    straight from x0; ints reload from the slot for the canonical size/sign
    extension. Globals/by-ref params are never resident. }
  if (Syms[idx].Kind <> skGlobal) and
     not ((Syms[idx].Kind = skParam) and Syms[idx].IsRef) then
  begin
    if (Syms[idx].TypeKind = tyDouble) and (FloatResidentXmmOf(idx) <> 0) then
      EmitI32($9E670000 or FloatResidentXmmOf(idx))     { fmov d8..d13, x0 }
    else if ResidentRegOf(idx) <> 0 then
    begin
      if OptLevel >= 3 then
        RegcallRefreshResidentFromX0A64(idx)   { same value, no store-to-load forward }
      else
        RegcallRefreshResidentA64(idx);
      PoisonResidentSlotA64(idx);
    end;
  end;
end;

procedure EmitLoadVarAddrA64(idx: Integer);
begin
  if Syms[idx].Kind = skGlobal then
  begin
    EmitLoadGlobAddrA64(0, Syms[idx].Offset);
  end
  else if (Syms[idx].Kind = skParam) and Syms[idx].IsRef then
  begin
    EmitLoadImmA64(9, Syms[idx].Offset);
    EmitI32($8B0903A9);  { add x9, x29, x9 }
    EmitI32($F9400120);  { ldr x0, [x9] }
  end
  else
  begin
    EmitLoadImmA64(0, Syms[idx].Offset);
    EmitI32($8B0003A0);  { add x0, x29, x0 }
  end;
end;

{ isUnsigned selects unsigned condition codes (lo/ls/hi/hs) for a magnitude
  compare of unsigned operands; without it `(size_t)x <= 0xFFFF...F` used the
  signed `le` and read the RHS as -1 (bug-aarch64-unsigned-compare, the lua
  luaM_limitN limit=-1 wall). eq/ne are sign-agnostic. }
{ Can evaluating this node write memory or run anything? An ALLOWLIST
  (anything not named answers False, i.e. "not pure"): constants, symbol
  loads, addresses, loads and integer arithmetic over them. Used to load a
  symbol right operand after the left one below -O3: with a pure left
  nothing in between can change it, so the order cannot show. A managed or
  128-bit value is not pure here (refcounts; x0:x1 hold an __int128). }
function A64PureNode(n, depth: Integer): Boolean;
var tk: TTypeKind;
begin
  Result := False;
  if (n < 0) or (n >= IRCount) or (depth > 8) then Exit;
  tk := IntToTypeKind(IRTk[n]);
  if (tk = tyAnsiString) or (tk = tyString) or TypeIsFrozenString(tk) or
     (tk = tyVariant) or TypeIsInt128(tk) then Exit;
  case IRKind[n] of
    IR_CONST_INT, IR_LOAD_SYM, IR_LEA:
      Result := True;
    IR_LOAD_MEM, IR_NEG, IR_NOT:
      Result := A64PureNode(IRA[n], depth + 1);
    IR_FIELD:
      Result := A64PureNode(IRA[n], depth + 1);
    IR_INDEX, IR_BINOP:
      Result := A64PureNode(IRA[n], depth + 1) and A64PureNode(IRB[n], depth + 1);
  end;
end;

var
  { where the last compare's `cset x0, c` was emitted, for IR_JUMP_IF_FALSE }
  A64LastCsetPos: Integer;

procedure EmitSetccA64Ex(opTk: Integer; isUnsigned: Boolean);
begin
  A64LastCsetPos := CodeLen;
  if opTk = Ord(tkEq) then EmitAsmA64('cset x0, eq')
  else if opTk = Ord(tkNeq) then EmitAsmA64('cset x0, ne')
  else if opTk = Ord(tkLt) then begin if isUnsigned then EmitAsmA64('cset x0, lo') else EmitAsmA64('cset x0, lt') end
  else if opTk = Ord(tkLe) then begin if isUnsigned then EmitAsmA64('cset x0, ls') else EmitAsmA64('cset x0, le') end
  else if opTk = Ord(tkGt) then begin if isUnsigned then EmitAsmA64('cset x0, hi') else EmitAsmA64('cset x0, gt') end
  else if opTk = Ord(tkGe) then begin if isUnsigned then EmitAsmA64('cset x0, hs') else EmitAsmA64('cset x0, ge') end
  else Error('target aarch64: unsupported compare operator');
end;

procedure EmitSetccA64(opTk: Integer);
begin
  EmitSetccA64Ex(opTk, False);
end;

procedure EmitSetccA64Float(opTk: Integer);
{ Float compare after `fcmp`: unordered (NaN operand) sets N=0 Z=0 C=1 V=1.
  IEEE wants every ordered relation FALSE for NaN and <> TRUE. The signed
  integer conditions `lt` (N<>V) and `le` (Z or N<>V) both fire on unordered,
  so use the FP-safe `mi` (N==1) for < and `ls` (C==0 or Z==1) for <=. eq/ne
  (Z-based) and gt/ge (N==V, both 0 on unordered) are already correct. }
begin
  A64LastCsetPos := CodeLen;
  if opTk = Ord(tkEq) then EmitAsmA64('cset x0, eq')
  else if opTk = Ord(tkNeq) then EmitAsmA64('cset x0, ne')
  else if opTk = Ord(tkLt) then EmitAsmA64('cset x0, mi')
  else if opTk = Ord(tkLe) then EmitAsmA64('cset x0, ls')
  else if opTk = Ord(tkGt) then EmitAsmA64('cset x0, gt')
  else if opTk = Ord(tkGe) then EmitAsmA64('cset x0, ge')
  else Error('target aarch64: unsupported float compare operator');
end;

{ How many IR_ARG nodes hang off this chain. Needed BEFORE the push loop runs,
  because the last-argument collapse below has to know which push to skip while
  it is still emitting them. }
function ArgChainLenA64(argNode: Integer): Integer;
var n: Integer;
begin
  n := 0;
  while argNode <> -1 do begin Inc(n); argNode := IRB[argNode]; end;
  ArgChainLenA64 := n;
end;

{ -O3 W1 last-argument collapse (aarch64), ported from x86-64's same pass.

  Arguments are evaluated left to right into x0 and each is pushed to a 16-byte
  temp; the pops then run in reverse into x0..x7. So the LAST argument is pushed
  LAST and popped FIRST, with NOTHING emitted in between -- the round trip is
  pure ceremony over a value already sitting in x0 where it was produced.

  `mov x(n-1), x0` replaces the str/ldr pair: two instructions and 32 bytes of
  stack traffic become one register move. And for a ONE-argument call not even
  that, because the destination register IS x0 -- both instructions vanish.

  Correct because the pair is adjacent: nothing can disturb x0 between them, and
  removing a MATCHED push/pop at the TOP of the temp stack leaves every deeper
  slot (earlier args, the hidden destination, an indirect callee) at exactly the
  offset it had. Deliberately NOT applied when the args spill past x0..x7: that
  path rebuilds an outgoing block from the temp slots by offset and needs every
  one of them to exist. }
function LastArgCollapseA64(nTotal: Integer): Boolean;
begin
  LastArgCollapseA64 := (OptLevel >= 3) and (nTotal >= 1) and (nTotal <= 8);
end;

procedure EmitLastArgMoveA64(nTotal: Integer);
begin
  if nTotal > 1 then
    EmitI32($AA0003E0 or (nTotal - 1));   { mov x(n-1), x0 }
end;

function EmitCallArgRegsA64(nArgs, nArgTotal, xtra1, xtra2: Integer): Integer;
{ AAPCS64 argument marshalling for the pxx INTERNAL convention, where every
  argument occupies 8 bytes in an x-register whatever its type.

  On entry the nArgs argument temps are already on the stack in 16-byte slots,
  arg0 deepest. `xtra1`/`xtra2` name registers to be loaded from the temps
  pushed BELOW arg0 -- xtra1 from the one immediately below, xtra2 from the next
  -- or -1 for none: an indirect call passes (16, 8) for callee and hidden
  destination, a virtual call (8, -1), a plain call (-1, -1).
  `nArgTotal` is whatever the site''s own push loop used for its -O3 last-argument
  collapse decision, or -1 where the site does not collapse.

  Returns the number of bytes the caller must drop AFTER the call: 0 on the
  <= 8 path, which pops and therefore restores sp itself.

  ONE MECHANISM, FOUR CALL KINDS. Passing arguments past x7 on the stack used to
  be the DIRECT call''s alone, and constructor, indirect and virtual calls each
  refused with an Error of their own -- one rule spelt four times, and three of
  the spellings did not have it. That is a missing mechanism wearing four names,
  not four bugs (normalise-dont-special-case.md).
  bug-a-aarch64-has-no-stack-argument-passing-for-five-of-six-call-kinds }
var i, nStack, blk, sz, wid, nx: Integer;
begin
  if nArgs <= 8 then
  begin
    { Pop each temp into its register, high index first, so x0 is restored LAST
      -- a virtual call''s VMT load reads Self out of x0 straight after. }
    for i := nArgs - 1 downto 0 do
      if LastArgCollapseA64(nArgTotal) and (i = nArgTotal - 1) then
        EmitLastArgMoveA64(nArgTotal)
      else
        EmitI32($F84107E0 + i);                       { ldr x[i], [sp], #16 }
    if xtra1 >= 0 then EmitI32($F84107E0 + xtra1);
    if xtra2 >= 0 then EmitI32($F84107E0 + xtra2);
    EmitCallArgRegsA64 := 0;
    Exit;
  end;
  { Args 0..7 in x0..x7, args 8.. in an outgoing block at sp. The temps are read
    by OFFSET rather than popped, because the block has to be built from them
    while they are all still live; everything is dropped in one add after the
    call. }
  if LastArgCollapseA64(nArgTotal) then
    Error('compiler error: aarch64 last-arg collapse is live on the stack-arg '
          + 'path, where every temp must exist (LastArgCollapseA64 caps at 8, '
          + 'so nArgs > nArgTotal here and one of the two is wrong)');
  nStack := nArgs - 8;
  blk := ((nStack * 8 + 15) div 16) * 16;             { 16-aligned block bytes }
  { Every temp read below is `ldr xN, [sp, #imm]`, whose scaled imm12 tops out
    at 32760 bytes. With 16 bytes per temp that is about 2040 arguments -- far
    past anything real, and a real limit rather than a decorative one. }
  if blk + (nArgs + 2) * 16 > 32760 then
    Error('target aarch64: call with ' + AIntToStr(nArgs) + ' arguments needs a '
          + 'temp block past the 32760-byte reach of a scaled LDR immediate');
  EmitI32($D10003FF or (blk shl 10));                 { sub sp, sp, #blk }
  for i := 8 to nArgs - 1 do
  begin
    sz  := blk + (nArgs - 1 - i) * 16;                { temp byte offset }
    wid := (i - 8) * 8;                               { outgoing byte offset }
    EmitI32($F94003E9 or ((sz div 8) shl 10));        { ldr x9, [sp, #sz] }
    EmitI32($F90003E9 or ((wid div 8) shl 10));       { str x9, [sp, #wid] }
  end;
  for i := 0 to 7 do
  begin
    sz := blk + (nArgs - 1 - i) * 16;
    EmitI32($F94003E0 or i or ((sz div 8) shl 10));   { ldr x[i], [sp, #sz] }
  end;
  nx := 0;
  if xtra1 >= 0 then
  begin
    sz := blk + nArgs * 16;
    EmitI32($F94003E0 or xtra1 or ((sz div 8) shl 10));
    nx := 1;
    if xtra2 >= 0 then
    begin
      sz := blk + (nArgs + 1) * 16;
      EmitI32($F94003E0 or xtra2 or ((sz div 8) shl 10));
      nx := 2;
    end;
  end;
  { The extras are 16-byte temps too, and forgetting them here leaks stack per
    call rather than faulting -- the quiet half, and the reason this returns a
    size instead of emitting the add itself. }
  EmitCallArgRegsA64 := blk + (nArgs + nx) * 16;
end;

{ -O3 W1 slice 10's aarch64 twin. Does the shift arm OPEN with a widen of the
  left operand? Both the pre-decision that SKIPS the left load and the emit site
  that must honour it call THIS function, so they cannot drift: a skip the widen
  site failed to honour would leave x0 never loaded at all -- a wrong value, not
  a crash. One condition, two readers.
  Returns 0 = no leading widen, 1 = sxtw (signed, native-width result),
  2 = `mov w0, w0` (zero-extend). Both flavours fuse; the x86-64 twin fused only
  the sign-extending one, which is a gap on that side, not a difference here.
  Deliberately NOT the `lsl` arm: its extend is TRAILING (it narrows the
  RESULT), so there is no load to fuse it with. }
function W1LeadingExtA64(node, left, op: Integer): Integer;
begin
  W1LeadingExtA64 := 0;
  if TypeSlotSize(IntToTypeKind(IRTk[left])) >= 8 then Exit;
  if op = Ord(tkShrLogical) then                             { logical `shr` }
  begin
    if (TypeSlotSize(IntToTypeKind(IRTk[node])) = 8) and
       TypeSigned(IntToTypeKind(IRTk[left])) then
      W1LeadingExtA64 := 1
    else
      W1LeadingExtA64 := 2;
  end
  else if op = Ord(tkShr) then                               { C `>>` }
    W1LeadingExtA64 := 1;
end;

{ -O3 W1 slice 10's aarch64 twin: can the left operand's load be skipped and
  carried by the widen? Returns its home register, or 0.
  `sxtw x0, wN` and `mov w0, wN` each read the low 32 bits of xN and write x0 --
  the read AND the extension in one instruction, where `mov x0, xN` plus the
  extension is two. Correct by construction: neither depends on what the upper
  half of xN holds, so unlike DELETING the extension this rests on no residency
  normalisation invariant.
  Exactly-4 is required: a 1- or 2-byte symbol's own load is a sxtb/sxth from
  the low 8/16 bits, which neither of these is. }
function W1ExtLeftEligibleA64(node, left, op: Integer): Integer;
begin
  W1ExtLeftEligibleA64 := 0;
  if OptLevel < 3 then Exit;
  if W1LeadingExtA64(node, left, op) = 0 then Exit;
  if not LeafSymRcxLoadable(left) then Exit;
  if TypeSlotSize(Syms[IRA[left]].TypeKind) <> 4 then Exit;
  W1ExtLeftEligibleA64 := ResidentRegOf(IRA[left]);
end;

{ Emit the leading widen of the left operand into x0, fusing the resident read
  into it when the load above was skipped. reg = 0 means the value is already
  staged in x0 and only the extension is emitted -- byte-identical to what these
  two sites emitted before the fold existed. }
procedure EmitWidenLeftA64(kind, reg: Integer);
begin
  { PXXDBG=a.w1exta64 -- did slice 10's aarch64 twin FIRE? reg<>0 is the fused
    form: the resident read and the widen are one instruction. reg=0 is the
    unfolded x0 path, which is the SAME encoding, so a disassembly cannot tell
    them apart and this is the only instrument that can. Same reason a.w2 has
    one. }
  if PxxDbgEnabled('a.w1exta64') then
    WriteLn('PXXDBG a.w1exta64 proc=', Procs[CurProc].Name,
            ' kind=', kind, ' reg=x', reg, ' fused=', reg <> 0);
  if kind = 1 then
    EmitI32($93407C00 or (reg shl 5))      { sxtw x0, w0|wN }
  else
    EmitI32($2A0003E0 or (reg shl 16));    { mov  w0, w0|wN }
end;

{ cmp Xn, Xm -- which on aarch64 IS `subs xzr, Xn, Xm`, so BOTH sources are
  free register fields. That is the whole reason -O3 W1 slices 5 and 7 collapse
  into one arm here where x86-64 needed two: neither operand has to be staged.
  0 means "the standing contract" -- x0 for the left, x1 for the right -- so the
  unfolded call emits exactly the $EB01001F this replaced. }
procedure EmitCmpRegsA64(lreg, rreg: Integer);
var rm: Integer;
begin
  { PXXDBG=a.w1cmpa64 -- slices 5 and 7 on aarch64, which collapse into this one
    arm. lreg<>0 means the left stayed home; rreg<>0 the right. 0/0 emits
    exactly the $EB01001F this replaced, so again the encoding alone cannot say
    whether the fold fired. }
  if PxxDbgEnabled('a.w1cmpa64') then
    WriteLn('PXXDBG a.w1cmpa64 proc=', Procs[CurProc].Name,
            ' lreg=x', lreg, ' rreg=x', rreg,
            ' folded=', (lreg <> 0) or (rreg <> 0));
  if rreg = 0 then rm := 1 else rm := rreg;
  EmitI32($EB00001F or (rm shl 16) or (lreg shl 5));
end;

{ `s := s + x` appended into s's own block rather than built fresh from both
  halves. Shared recogniser (IRIsSelfStrAppend, forwarded in compiler.pas); the
  right operand's unpacking is in the runtime, so this is an ordinary 2-argument
  call: x0 = address of s's slot, x1 = the handle or character code. }
procedure EmitAnsiStrAppendToSymA64(symIdx, rhs: Integer);
var procIdx: Integer;
begin
  IREmitNodeAarch64(rhs);                   { x0 = handle, or char code }
  EmitI32($AA0003E1);                       { mov x1, x0 (arg1) }
  if Syms[symIdx].Kind = skGlobal then
    EmitLoadGlobAddrA64(0, Syms[symIdx].Offset)
  else
  begin
    EmitLoadImmA64(9, Syms[symIdx].Offset);
    EmitI32($8B0903A0);                     { add x0, x29, x9 (arg0 = &slot) }
  end;
  if IntToTypeKind(IRTk[rhs]) = tyChar then
    procIdx := FindProc('PXXStrAppendChar')
  else
    procIdx := FindProc('PXXStrAppendStr');
  if procIdx < 0 then Error('compiler error: PXXStrAppendStr/Char not found in builtin unit');
  EmitCallProc(procIdx);
end;

{ Is ARGUMENT argIdx of a C-ABI aarch64 call floating-point class?

  Inside the declared parameter list the answer comes from the PARAMETER (so a
  by-ref float, which travels as a pointer, stays integer-class -- ABIA64ParamIsFp
  asks ABIParamSlotIsPointer for exactly that). Past it there IS no parameter, so
  the class has to come from the ARGUMENT's own type under C's default argument
  promotions. That is the shape arm32 has had all along (Arm32CdeclArgKind), and
  arm32 is the 32-bit target that gets a variadic double right.

  `selfCount` shifts argument index to parameter index, as everywhere else on
  this target. Below the parameter range is an injected Self: integer-class.
  bug-a-aarch64-passes-a-variadic-float-in-an-fp-register-so-glibc-reads-zero }
function A64CdeclArgIsFp(procIdx, argIdx, selfCount, argNode: Integer): Boolean;
var pi: Integer;
begin
  pi := argIdx - selfCount;
  if (pi >= 0) and (pi >= Procs[procIdx].ParamCount) and
     ProcVariadic[procIdx] and (argNode <> -1) then
    A64CdeclArgIsFp := TypeIsFloat(IntToTypeKind(IRTk[IRA[argNode]]))
  else
    A64CdeclArgIsFp := ABIA64ParamIsFp(procIdx, pi);
end;

{ Build the whole class vector for a C-ABI call: `argChain` is the IR argument
  chain (IRB[node]), walked in the same order the push loop walked it. One
  vector, then ONE ABIA64SlotWalk over it -- rather than a variadic arm that
  places by a different rule from the fixed arm. }
procedure A64BuildArgFpVec(procIdx, selfCount, argChain, nArgs: Integer;
                           var argFp: array of Boolean);
var i, an: Integer;
begin
  an := argChain;
  for i := 0 to nArgs - 1 do
  begin
    if i >= Length(argFp) then
      Error('target aarch64: argument index past the AAPCS64 class vector');
    argFp[i] := A64CdeclArgIsFp(procIdx, i, selfCount, an);
    if an <> -1 then an := IRB[an];
  end;
end;

{ The same vector, WIDE: how many registers of which bank each argument wants,
  how many bytes it occupies, and whether its slot holds a pointer to a copy.
  A variadic tail argument is a promoted scalar and has no parameter to
  classify, so it stays one register of eight bytes and only its BANK comes
  from the argument's own type -- which is the whole reason A64CdeclArgIsFp
  exists. bug-a-an-aggregate-argument-is-a-pointer-by-construction-on-aarch64 }
{ sp -= n (isSub) or sp += n for 0 <= n < 2^24: ADD/SUB take a 12-bit
  immediate, optionally shifted left by 12, so a C call's temps and stack
  block past 4095 bytes take a high and a low instruction.
  bug-ir-a-call-takes-at-most-128-arguments }
procedure A64SpAdjust(isSub: Boolean; n: Integer);
var op: Integer;
begin
  if isSub then op := $D10003FF else op := $910003FF;
  if (n shr 12) <> 0 then EmitI32(op or $400000 or (((n shr 12) and $FFF) shl 10));   { #hi, lsl #12 }
  if (n and $FFF) <> 0 then EmitI32(op or ((n and $FFF) shl 10));
end;

{ the per-call vectors IREmitNodeA64 hands the builder, grown to the call's
  argument count. bug-ir-a-call-takes-at-most-128-arguments }
procedure A64CallVecCap(need: Integer; var argFp, argInd, argAgg: TCallBoolArr;
                        var argRegs, argSize: TCallIntArr);
var n: Integer;
begin
  if Length(argFp) >= need then Exit;
  n := 32;
  while n < need do n := n * 2;
  SetLength(argFp, n); SetLength(argInd, n); SetLength(argAgg, n);
  SetLength(argRegs, n); SetLength(argSize, n);
end;

procedure A64BuildArgVecN(procIdx, selfCount, argChain, nArgs: Integer;
                          var argFp, argInd, argAgg: array of Boolean;
                          var argRegs, argSize: array of Integer);
var i, an, pi, dRegs, dSize, vaRec: Integer;
    dFp, dInd, dAgg, dOk, va128: Boolean;
begin
  an := argChain;
  A64ArgAlignCap(nArgs);
  for i := 0 to nArgs - 1 do
  begin
    if i >= Length(argFp) then
      Error('target aarch64: argument index past the AAPCS64 class vector');
    va128 := False;
    pi := i - selfCount;
    if (pi >= 0) and (pi >= Procs[procIdx].ParamCount) and
       ProcVariadic[procIdx] and (an <> -1) then
    begin
      { A VARIADIC TAIL ARGUMENT HAS NO PARAMETER, so its class comes from the
        argument's own type -- and for a STRUCT that type is not recoverable
        from the node, which is tagged tyPointer because it is the address of
        the private temp IRLowerCallArg made. The record identity travels on
        IRArgRecId for exactly this site. Without it the slot held the temp's
        ADDRESS where clang puts the aggregate's own bytes.

        AND THE VARIADIC RULE ON THIS TARGET IS THE FIXED RULE, UNCHANGED --
        HFAs INCLUDED. Measured against clang --target=aarch64-linux-gnu -O1 -S:
        `{double,double}` in a variadic tail still goes in d0,d1 on AArch64
        Linux. That is worth a sentence because the opposite is the widely-read
        belief -- Apple's variant DOES drop HFA treatment past the named
        parameters, and Apple's is the platform most of the written material is
        about. So this asks the same ABIA64ArgDesc the fixed parameters ask,
        rather than growing a second rule beside it.
        bug-a-c-the-variadic-struct-abi-is-still-a-pointer-on-aarch64-arm32-and-riscv32 }
      vaRec := IRArgRecId[IRA[an]];
      if vaRec > REC_NONE then
      begin
        ABIA64ArgDesc(tyRecord, False, False, vaRec,
                      dRegs, dSize, dFp, dInd, dAgg, dOk);
        if not dOk then
        begin
          dRegs := 1; dSize := 8; dFp := False; dInd := False; dAgg := False;
        end;
        argFp[i] := dFp; argRegs[i] := dRegs; argSize[i] := dSize;
        argInd[i] := dInd; argAgg[i] := dAgg;
      end
      else
      begin
        argFp[i] := TypeIsFloat(IntToTypeKind(IRTk[IRA[an]]));
        argRegs[i] := 1; argSize[i] := 8; argInd[i] := False; argAgg[i] := False;
        { a long double in the tail travels as it does named: one q register }
        if IntToTypeKind(IRTk[IRA[an]]) = tyExtended then argSize[i] := 16;
        { an __int128 as it does named: two x registers, the first even }
        if TypeIsInt128(IntToTypeKind(IRTk[IRA[an]])) then
        begin argRegs[i] := 2; argSize[i] := 16; argAgg[i] := True; va128 := True; end;
      end;
    end
    else
    begin
      ABIA64ArgDescOf(procIdx, pi, dRegs, dSize, dFp, dInd, dAgg);
      argFp[i] := dFp; argRegs[i] := dRegs; argSize[i] := dSize;
      argInd[i] := dInd; argAgg[i] := dAgg;
    end;
    A64ArgAlign16[i] := ABIA64ParamAlign16(procIdx, pi) or
                        (argFp[i] and (argSize[i] = 16) and not argAgg[i]) or
                        (((pi < 0) or (pi >= Procs[procIdx].ParamCount)) and argAgg[i] and
                         (vaRec >= REC_UCLASS_BASE) and (UClsAlign[vaRec - REC_UCLASS_BASE] >= 16));
    if va128 then A64ArgAlign16[i] := True;
    A64ArgPair[i] := va128 or ABIA64ParamIsInt128(procIdx, pi);
    if PxxDbgEnabled('a.a64argvec') then
      WriteLn('A64ARGVEC ', Procs[procIdx].Name, ' i=', i, ' pi=', pi,
              ' tk=', Ord(Procs[procIdx].Params[pi].TypeKind),
              ' isref=', Ord(Procs[procIdx].Params[pi].IsRef),
              ' recid=', ProcParamRecId[procIdx * MAX_PROC_PARAMS + pi],
              ' regs=', argRegs[i], ' size=', argSize[i],
              ' fp=', Ord(argFp[i]), ' agg=', Ord(argAgg[i]),
              ' ind=', Ord(argInd[i]));
    if an <> -1 then an := IRB[an];
  end;
end;

{ Does the value node val go to parameter pi as an __int128: by the parameter's
  type, or by its own in a variadic tail? }
function A64ArgIsI128(procIdx, pi, val: Integer): Boolean;
begin
  if (pi >= Procs[procIdx].ParamCount) and ProcVariadic[procIdx] then
    Result := TypeIsInt128(IntToTypeKind(IRTk[val])) and (IRArgRecId[val] <= REC_NONE)
  else
    Result := ABIA64ParamIsInt128(procIdx, pi);
end;

{ A C long double argument: an FP scalar sixteen bytes wide (ABIA64ArgDesc).
  Its temp holds double bits, as every float's does. }
function A64ArgIsQ(isFp, isAgg: Boolean; size: Integer): Boolean;
begin
  Result := isFp and (not isAgg) and (size = 16);
end;

{ x9's double widened to binary128 in q[lo] (low half d[lo], high v[lo].d[1]). }
procedure A64EmitX9ToQ(lo: Integer);
begin
  EmitI32($AA0903EC);                 { mov x12, x9 }
  A64EmitD2Q;
  EmitI32($9E670140 + lo);            { fmov d[lo], x10 }
  EmitI32($4E181D60 + lo);            { mov v[lo].d[1], x11 }
end;

{ x9's double widened to binary128 at [sp, #off] (off 16-aligned). }
{ A declared float parameter past v7 goes on the stack as a SINGLE in the
  slot's low four bytes (AAPCS64), as the register half narrows it with fcvt.
  x9 holds it as double bits (the value model); str x9 put the double there,
  and the callee, gcc's or pxx's own (`str w9` of the raw word), read the low
  half of a double: 9.5f arrived as 0. v16 is a scratch, the argument
  registers are loaded after this stack half. }
procedure A64EmitSingleToStack(off: Integer);
begin
  EmitI32($9E670130);                               { fmov d16, x9 }
  EmitI32($1E624210);                               { fcvt s16, d16 }
  EmitI32($BD0003F0 or ((off div 4) shl 10));       { str s16, [sp, #off] }
end;

procedure A64EmitX9ToQStack(off: Integer);
begin
  EmitI32($AA0903EC);                                  { mov x12, x9 }
  A64EmitD2Q;
  EmitI32($F90003EA or ((off div 8) shl 10));          { str x10, [sp, #off] }
  EmitI32($F90003EB or (((off div 8) + 1) shl 10));    { str x11, [sp, #off+8] }
end;

{ A long double result in q0 narrowed to the double bits in x0. }
procedure A64EmitQ0ToX0;
begin
  EmitI32($9E66000A);                 { fmov x10, d0 }
  EmitI32($4E183C0B);                 { mov x11, v0.d[1] }
  A64EmitQ2D;
  EmitI32($AA0C03E0);                 { mov x0, x12 }
end;

{ Load an AGGREGATE argument's own bytes into the registers AAPCS64 gave it,
  from x9 which holds its ADDRESS -- the argument temp carries a pointer, the
  same shape the SysV caller uses on x86-64 for the same reason: the aggregate
  is evaluated once, into memory, and the marshaller reads it from there.

  The element stride is DERIVED rather than passed. An HFA's size is exactly
  count * member size -- ABIA64RecordClass asserts that equality precisely so
  padding cannot masquerade as homogeneity -- so `size div nRegs` is 4 for a
  homogeneous single aggregate and 8 for a double one, and it is the load width
  as well as the stride. A GP aggregate is <= 16 bytes in one or two X
  registers, stride 8 by definition. The unsigned-offset immediate is scaled by
  the access size on this ISA, so the immediate is `k` in all three forms.
  bug-a-an-aggregate-argument-is-a-pointer-by-construction-on-aarch64 }
procedure A64EmitAggLoadRegs(nRegs, lo, size: Integer; isFp: Boolean);
var k, es: Integer;
begin
  if isFp and (nRegs > 0) then es := size div nRegs else es := 8;
  for k := 0 to nRegs - 1 do
    if not isFp then
      EmitI32($F9400120 + lo + k + (k shl 10))        { ldr x[lo+k], [x9, #k*8] }
    else if es = 4 then
      EmitI32($BD400120 + lo + k + (k shl 10))        { ldr s[lo+k], [x9, #k*4] }
    else if es = 16 then
      EmitI32($3DC00120 + lo + k + (k shl 10))        { ldr q[lo+k], [x9, #k*16] (long double HFA) }
    else
      EmitI32($FD400120 + lo + k + (k shl 10));       { ldr d[lo+k], [x9, #k*8] }
end;

{ ...and the stack half of the same thing: `size` bytes from [x9] to [sp,#off].
  The tail is copied by its own bytes (4, 2, 1) rather than by rounding the
  count up, because the source is the caller's own object and a doubleword read
  past a 12-byte HFA of singles is a read the program never asked for.
  bug-c-aarch64-a-struct-on-the-stack-loses-its-last-bytes }
procedure A64EmitAggToStack(size, off: Integer);
var k, n: Integer;
begin
  n := size div 8;
  for k := 0 to n - 1 do
  begin
    EmitI32($F940012A + (k shl 10));                     { ldr x10, [x9, #k*8] }
    EmitI32($F90003EA or (((off div 8) + k) shl 10));    { str x10, [sp, #off+k*8] }
  end;
  k := n * 8;
  if size - k >= 4 then
  begin
    EmitI32($B940012A + ((k div 4) shl 10));             { ldr w10, [x9, #k] }
    EmitI32($B90003EA or (((off + k) div 4) shl 10));    { str w10, [sp, #off+k] }
    k := k + 4;
  end;
  if size - k >= 2 then
  begin
    EmitI32($7940012A + ((k div 2) shl 10));             { ldrh w10, [x9, #k] }
    EmitI32($790003EA or (((off + k) div 2) shl 10));    { strh w10, [sp, #off+k] }
    k := k + 2;
  end;
  if size - k >= 1 then
  begin
    EmitI32($3940012A + (k shl 10));                     { ldrb w10, [x9, #k] }
    EmitI32($390003EA or ((off + k) shl 10));            { strb w10, [sp, #off+k] }
  end;
end;

procedure EmitFrozenSysPathA64(si: Integer);
{ x0 := a NUL-terminated path from the frozen (length-prefixed) string symbol
  si: its buffer address the way IR_LEA computes it, then NUL at data+len, then
  the DATA address. riscv32's EmitSysBuiltinRISCV32 shape. bug-a-three-targets-refuse-a-shortstring-sysopen-path-four-implement-it }
begin
  if ABIParamSlotHoldsValueAddr(si) and not Syms[si].IsRef then
  begin
    EmitLoadVarAddrA64(si);
    EmitI32($F9400000);                 { ldr x0, [x0] = caller's buffer }
  end
  else
    EmitLoadVarAddrA64(si);
  EmitLoadStrLenA64(1, 0, Syms[si].TypeKind);
  EmitLeaStrDataA64(2, 0, Syms[si].TypeKind);
  EmitI32($8B010041);                   { add x1, x2, x1 }
  EmitI32($3900003F);                   { strb wzr, [x1] }
  EmitI32($AA0203E0);                   { mov x0, x2 }
end;

{$include ir_codegen_a64_i128.inc}

{ After a C-ABI call whose record result came back in registers
  (ABIA64RegRet > 0): x9 holds the destination; store exactly the record's
  bytes there from x0/x1, or from s0..s3 / d0..d3 for an HFA, and leave x0 =
  the destination, as the x8 path does. x10 is the scratch for a partial
  GP word. bug-c-aarch64-returns-a-small-struct-through-x8-where-aapcs64-uses-x0-x1 }
procedure A64StoreRegRetToX9(procIdx: Integer);
var n, i, sz, o, r, s: Integer; isFp: Boolean; fpTk: TTypeKind;
begin
  n := ABIA64RegRet(procIdx, isFp, fpTk);
  if n <= 0 then Exit;
  if isFp then
  begin
    for i := 0 to n - 1 do
      if fpTk = tySingle then
        EmitI32($BD000120 or (i shl 10) or i)            { str s<i>, [x9, #4*i] }
      else if fpTk = tyExtended then
        EmitI32($3D800120 or (i shl 10) or i)            { str q<i>, [x9, #16*i] }
      else
        EmitI32($FD000120 or (i shl 10) or i);           { str d<i>, [x9, #8*i] }
  end
  else
  begin
    sz := RecSize(ProcRetRecId[procIdx]);
    for s := 0 to n - 1 do
    begin
      o := 8 * s;
      r := sz - o;
      if r <= 0 then Break;
      if r >= 8 then
        EmitI32($F9000120 or ((o div 8) shl 10) or s)    { str x<s>, [x9, #o] }
      else
      begin
        EmitI32($AA0003EA or (s shl 16));                { mov x10, x<s> }
        if r >= 4 then
        begin
          EmitI32($B900012A or ((o div 4) shl 10));      { str w10, [x9, #o] }
          EmitI32($D360FD4A);                            { lsr x10, x10, #32 }
          o := o + 4; r := r - 4;
        end;
        if r >= 2 then
        begin
          EmitI32($7900012A or ((o div 2) shl 10));      { strh w10, [x9, #o] }
          EmitI32($D350FD4A);                            { lsr x10, x10, #16 }
          o := o + 2; r := r - 2;
        end;
        if r >= 1 then
          EmitI32($3900012A or (o shl 10));              { strb w10, [x9, #o] }
      end;
    end;
  end;
  EmitI32($AA0903E0);                                    { mov x0, x9 }
end;

procedure IREmitNodeAarch64(node: Integer);
var
  valNode, si, left, right, op, procIdx, argNode, nArgs, i, sz, wid: Integer;
  asmBlk, asmK, asmQ: Integer; asmFixed: Boolean;   { IR_ASM: the C inline-asm binding block, and a cursor }
  pNilStr: Integer;   { cbz patch over the nil-handle write; NOT `wid`, which
                        this arm used to reuse as a code offset }
  scFrac, scExp: Integer;   { scientific-write format, from SciFormatFor }
  classIdx, elemSize, lo, hi, decs, specialId, jnsOff, jmpDone, j, itemNode, p1, p2, p3: Integer;
  { SPECIAL_IN's element bounds, at full width. lo/hi above are this routine's
    Integer scratch; aarch64 is a 64-bit target and EmitLoadImmA64 already takes
    an Int64, so the only thing narrowing a set element here was the explicit
    Integer() cast on the way in.
    bug-p-set-membership-item-constant-truncated-to-32-bits }
  setLo, setHi: Int64;
  pNilPos, pDonePos: Integer;
  srcFrozenTkA64: TTypeKind;  { frozen kind of a copy's SOURCE — its prefix width may differ from the dest's }
  memFrozenTkA64: TTypeKind;  { frozen kind of a store-through-a-pointer DESTINATION }
  cdeclDropA64: Integer;   { bytes the C-ABI call arm must drop after the call }
  cdeclBlkA64: Integer;    { AAPCS64 outgoing stack-argument block bytes }
  cdeclDestA64: Integer;
  a64RetFp: Boolean; a64RetTk: TTypeKind;   { ABIA64RegRet at a C-ABI call }   { 16 when the C-ABI arm carries a hidden aggregate destination, else 0 }
  a64Fp: Boolean;          { AAPCS64: this argument takes the FP bank }
  a64Ind: Boolean;         { AAPCS64: this argument's slot holds a POINTER to a caller copy }
  a64N, a64Sz: Integer;    { AAPCS64: registers it occupies, and its own size in bytes }
  argFpA64: TCallBoolArr;  { AAPCS64 per-ARGUMENT class vector (A64CallVecCap) }
  argIndA64, argAggA64: TCallBoolArr;
  argRegsA64, argSizeA64: TCallIntArr;
  a64ArgDef, a64ArgOff: TCallIntArr;   { direct C call: a constant argument's node (-1 = pushed); a pushed one's temp offset }
  a64Pushed, a64OffK: Integer;
  a64AllPure: Boolean;  { direct C call: every argument pure, so a symbol argument is deferred too }
  a64PureWalk: Integer;
  sVal: AnsiString;
  tk, lhsTk, rhsTk: TTypeKind;
  nArgTotal: Integer;   { -O3 W1 last-argument collapse (aarch64): args counted BEFORE the push loop }
  w1ExtLA64: Integer;   { -O3 W1 slice 10 (aarch64): 0 = left load emitted, else the resident reg the widen must read }
  a64IdxK: Integer;     { IR_INDEX: log2 of a power-of-two element size }
  a64AndK: Integer;     { `and` with a constant 2^k-1: k, its logical immediate; 0 = x1 holds the right }
  a64AddImm: Int64;     { unchecked + or - of a constant in -4095..4095: add/sub x0, #imm; -9999 = x1 holds the right }
  a64CmpImm: Int64;     { a compare with a constant in -4095..4095: cmp/cmn #imm; -9999 = x1 holds the right }
  w1CmpLA64, w1CmpRA64: Integer;   { -O3 W1 slices 5+7 (aarch64): 0 = the normal x0/x1 contract, else x19..x24 read in place }
  sgn, isComp, savedLValueWrite: Boolean;
begin
  if IRCallInWrite(node) then
  begin
    InLValueWrite := False;
    IREmitNodeAarch64(node);
    InLValueWrite := True;
    Exit;
  end;
  { A write to StdErr: point the runtime writers at fd 2 for this ONE node
    (PXXOutFd, builtinheap.pas), let the inline syscalls read CurWriteFd, emit
    the node as usual, then restore both. A stdout write never gets here, so its
    code is unchanged. bug-a-stderr-writes-reach-stdout-on-every-target-but-x86-64 }
  if (not WriteFdWrapped) and IRWriteNodeToStdErr(node) then
  begin
    WriteFdWrapped := True;
    CurWriteFd := 2;
    if FindProc('PXXOutToStdErr') >= 0 then EmitCallProc(FindProc('PXXOutToStdErr'));
    IREmitNodeAarch64(node);
    if FindProc('PXXOutToStdOut') >= 0 then EmitCallProc(FindProc('PXXOutToStdOut'));
    CurWriteFd := STDOUT;
    WriteFdWrapped := False;
    Exit;
  end;
  if node = -1 then Exit;
  { 128-bit integers live in x0:x1 and have their own arms (ir_codegen_a64_i128.inc);
    a 128-bit node no arm claims is refused, never emitted as one register.
    feature-c-int128-other-targets-float-and-narrow-modes }
  if A64I128Claims(node) then
  begin
    A64I128EmitNode(node);
    Exit;
  end;
  if A64I128Node(node) and (IRKind[node] <> IR_NOP) and (IRKind[node] <> IR_BLOCK) and
     (IRKind[node] <> IR_INDEX) and (IRKind[node] <> IR_FIELD) and (IRKind[node] <> IR_LEA) and
     { a call's 128-bit result arrives in x0:x1 (AAPCS64), already the model }
     (IRKind[node] <> IR_CALL) and (IRKind[node] <> IR_CALL_IND) and
     (IRKind[node] <> IR_DEFAULT_MEM) then
    Error('__int128: ' + IROpName(IRKind[node]) +
          ' of a 128-bit value is not supported yet on aarch64 (feature-c-int128-what-is-left)');
  case IRKind[node] of
    IR_NOP, IR_BLOCK: ;

    IR_ASM:
      if IRIVal[node] > 0 then
      begin
        { GNU C inline asm (casm_a64.inc): IRIVal is its binding block + 1.
          The words were encoded at parse time with every operand pinned to
          x10..x15. Here each input is loaded from its temporary into its
          register, the words are copied, and each output is stored back. The
          helpers use only x0, x1, x9 and d0, so a register loaded for one
          operand survives the next load. The procedure has no register
          residency: the residency passes skip any body with IR_ASM. }
        asmBlk := Integer(IRIVal[node]) - 1;
        for asmK := CAsmA64BlkFirst[asmBlk] to CAsmA64BlkFirst[asmBlk] + CAsmA64BlkIn[asmBlk] - 1 do
          EmitLoadVarA64Dest(CAsmA64BindSym[asmK], CAsmA64BindReg[asmK]);
        asmK := 0;
        while asmK < IRB[node] do
        begin
          { a global's literal (adrp/adr/ldr =, casm_a64.inc): the real
            EmitGlobRef, the same four bytes, so no label moves }
          asmFixed := False;
          for asmQ := 0 to AsmGlobFixCount - 1 do
            if AsmGlobFix[asmQ].AsmOff = IRA[node] + asmK then
            begin
              EmitGlobRef(AsmGlobFix[asmQ].BSSoff);
              asmFixed := True;
            end;
          if asmFixed then Inc(asmK, 4)
          else
          begin
            EmitB(AsmBytes[IRA[node] + asmK]);
            Inc(asmK);
          end;
        end;
        for asmK := CAsmA64BlkFirst[asmBlk] + CAsmA64BlkIn[asmBlk] to
                    CAsmA64BlkFirst[asmBlk] + CAsmA64BlkIn[asmBlk] + CAsmA64BlkOut[asmBlk] - 1 do
        begin
          EmitI32($AA0003E0 or (CAsmA64BindReg[asmK] shl 16));   { mov x0, x(reg) }
          EmitStoreVarA64(CAsmA64BindSym[asmK]);
        end;
      end
      else
      begin
        { A Pascal asm block: replay the parse-time-captured text lines
          (AsmParseBodyTextA64, asmenc.inc) through the aarch64 text engine.
          Emitting here, at final code positions, makes label fixups and
          @glob relocations natively correct. Labels are block-scoped. }
        AsmA64BlockBegin;
        for i := IRA[node] to IRA[node] + IRB[node] - 1 do
          AsmA64ProcessInlineLine(i);
        AsmA64BlockResolve;
      end;

    IR_CONST_INT:
      EmitLoadImmA64(0, IRIVal[node]);

    IR_LOAD_SYM:
      EmitLoadVarA64(IRA[node]);

    IR_STORE_SYM:
      begin
        si := IRA[node];
        if Syms[si].IsArray and (Syms[si].ArrLen = -1) then
        begin
          { Whole DYNAMIC-array assignment (`b := a`). This arm did not exist:
            the store aliased the handle with NO retain, so both names owned one
            reference. While nothing released a dyn array at scope exit that was
            a silent leak; the moment the epilogue does release, it is a DOUBLE
            FREE — measured as a SIGSEGV on the second call of a routine doing
            `b := a`, which is how this was found
            (bug-a-i386-and-aarch64-dynamic-array-assignment-has-no-store-arm).

            Mirrors arm32's arm, which mirrors x86-64: retain the new handle,
            publish it, release the old one. The release goes through
            PXXDynArrayRelease with the symbol's layout descriptor, so a
            managed-element array releases its elements too.

            MUST stay ahead of the tyAnsiString arm below: for an
            `array of string` the symbol's TypeKind IS tyAnsiString (it names
            the ELEMENT), so that arm would otherwise claim the array and hand
            the array's data pointer to the string releaser. }
          IREmitNodeAarch64(IRB[node]);       { x0 = new data pointer }
          { Move semantics: a fresh user-function result already carries the +1
            destined for this owner, so retaining again would leak one
            reference. Intrinsic results (IRA < 0) keep the conservative retain.
            Same discrimination as x86-64 and arm32. }
          if not IRNodeOwnsFreshCallResult(IRB[node]) then
          begin
            EmitI32($F81F0FE0);               { str x0, [sp,#-16]! (call clobbers x0) }
            procIdx := FindProc('PXXDynArrayIncRef');
            if procIdx < 0 then Error('compiler error: PXXDynArrayIncRef not found');
            EmitCallProc(procIdx);            { x0 already = arg0 }
            EmitI32($F84107E0);               { ldr x0, [sp], #16 }
          end;
          EmitI32($F81F0FE0);                 { str x0, [sp,#-16]! (push new) }
          { x1 = the slot's own ADDRESS. EmitLoadVarAddrA64 bakes in the by-ref
            deref, so a `var d: array of T` param yields &caller_slot — exactly
            what the publish below must write through. }
          EmitLoadVarAddrA64(si);             { x0 = slot address }
          EmitI32($AA0003E1);                 { mov x1, x0 }
          EmitI32($F9400020);                 { ldr x0, [x1] = old handle }
          EmitI32($F94003E2);                 { ldr x2, [sp] = new }
          EmitI32($F9000022);                 { str x2, [x1] — publish new }
          EmitLoadDataRefA64(1, GetOrAllocSymRTTI(si));   { x1 = desc }
          procIdx := FindProc('PXXDynArrayRelease');
          if procIdx < 0 then Error('compiler error: PXXDynArrayRelease not found');
          EmitCallProc(procIdx);              { release(old, desc) — nil-safe }
          EmitI32($F84107E0);                 { ldr x0, [sp], #16 (new = stmt value) }
          Exit;
        end;
        if Syms[si].TypeKind = tyAnsiString then
        begin
          valNode := IRB[node];
          { `s := s + x`: append in place; the helper does the whole slot update,
            so none of the retain/release below runs. tyString is recognised too
            but stays on the concat path -- it has no runtime wrapper yet. }
          if IRIsSelfStrAppend(si, valNode) and
             ((IntToTypeKind(IRTk[IRB[valNode]]) = tyAnsiString) or
              (IntToTypeKind(IRTk[IRB[valNode]]) = tyChar)) then
          begin
            EmitAnsiStrAppendToSymA64(si, IRB[valNode]);
            Exit;
          end;
          if (IRKind[valNode] = IR_CALL) and (IRA[valNode] = -Ord(tkArgStr)) then
          begin
            argNode := IRB[valNode];
            IREmitNodeAarch64(IRA[argNode]);    { x0 = argv index }
            EmitArgvToAnsiStringA64;            { x0 = new handle }
          end
          else
            EmitAnsiStringFromNodeA64(valNode); { x0 = new handle (retained) }
          if (Syms[si].Kind = skParam) and Syms[si].IsRef then
          begin
            EmitI32($F81F0FE0);                 { str x0, [sp, #-16]! (new) }
            EmitLoadImmA64(9, Syms[si].Offset);
            EmitI32($8B0903A9);                 { add x9, x29, x9 }
            EmitI32($F9400121);                 { ldr x1, [x9] caller slot addr }
            EmitI32($F9400020);                 { ldr x0, [x1] old }
            EmitI32($F94003E2);                 { ldr x2, [sp] new }
            EmitI32($F9000022);                 { str x2, [x1] }
            EmitStrDecRefA64;                   { release old (x0) }
            EmitI32($910043FF);                 { add sp, sp, #16 }
          end
          else
          begin
            EmitI32($F81F0FE0);                 { str x0, [sp, #-16]! (new) }
            EmitLoadVarA64(si);                 { x0 = old }
            EmitStrDecRefA64;                   { release old }
            EmitI32($F84107E0);                 { ldr x0, [sp], #16 (new) }
            EmitStoreVarA64(si);                { store new }
          end;
          Exit;
        end;
        if TypeIsFrozenString(Syms[si].TypeKind) and not Syms[si].IsArray then
        begin
          { Frozen inline-string assignment (s := <string>): copy [len:8][chars]
            from the source into s's buffer. Mirrors the x86-64 path; without it
            the scalar store below dropped the source ADDRESS into s's slot,
            clobbering its length prefix. }
          valNode := IRB[node];
          IREmitNodeAarch64(valNode);              { x0 = source addr (or char ordinal) }
          EmitI32($F81F0FE0);                      { str x0,[sp,#-16]! (push src) }
          if Syms[si].Kind = skParam then
          begin
            EmitLoadImmA64(9, Syms[si].Offset);
            EmitI32($8B0903A9);                    { add x9, x29, x9 }
            EmitI32($F9400120);                    { ldr x0, [x9] (forwarded buffer ptr) }
          end
          else
            EmitLoadVarAddrA64(si);                { x0 = global/local buffer addr }
          EmitI32($AA0003E6);                      { mov x6, x0 (dst) }
          EmitI32($F84107E5);                      { ldr x5, [sp],#16 (src) }
          if IntToTypeKind(IRTk[valNode]) = tyChar then
          begin
            { x5 = char ordinal -> [len=1][char] }
            EmitLoadImmA64(9, 1);
            EmitStoreStrLenA64(9, 6, Syms[si].TypeKind);      { [x6] := 1 }
            EmitStoreCharAtStrDataA64(5, 6, Syms[si].TypeKind);
          end
          else if IntToTypeKind(IRTk[valNode]) = tyAnsiString then
          begin
            { Managed source -> frozen sym (s := managedStr): x5 = handle
              (char pointer), length at [x5,#-8]; nil handle -> empty. The
              SOURCE side is the managed header and stays 8; only the frozen
              destination follows its kind. }
            pNilPos := CodeLen;
            EmitI32($B4000005);                    { cbz x5, empty (patched) }
            EmitI32($F85F80A9);                    { ldur x9, [x5,#-8] (len) }
            EmitClampLenToStrCapA64(9, SymStrCap[si]);
            EmitStoreStrLenA64(9, 6, Syms[si].TypeKind);
            EmitI32($AA0903E4);                    { mov x4, x9 (count) }
            EmitLeaStrDataA64(6, 6, Syms[si].TypeKind);
            EmitA64CopyBytes(4, 5, 6);
            pDonePos := CodeLen;
            EmitI32($14000000);                    { b done (patched) }
            Patch32(pNilPos, $B4000005 or ((((CodeLen - pNilPos) div 4) and $7FFFF) shl 5));
            EmitStoreStrLenA64(31, 6, Syms[si].TypeKind);  { empty: len := 0 }
            Patch32(pDonePos, $14000000 or (((CodeLen - pDonePos) div 4) and $3FFFFFF));
          end
          else
          begin
            { FROZEN -> FROZEN, and the two sides can have DIFFERENT prefix
              widths, so this is a conversion rather than a copy. The source
              width must come from IRFrozenKindOfAddr and NOT from
              IRTk[valNode], which the IR tags tyString generically for every
              frozen string — reading a 1-byte prefix as 8 gives a length in
              the billions. Measured on x86-64, where the identical mistake
              printed 255 blanks. }
            srcFrozenTkA64 := IRFrozenKindOfAddr(valNode);
            EmitLoadStrLenA64(9, 5, srcFrozenTkA64);   { x9 = source length }
            EmitClampLenToStrCapA64(9, SymStrCap[si]); { truncate to string[N] capacity }
            EmitStoreStrLenA64(9, 6, Syms[si].TypeKind);
            EmitI32($AA0903E4);                    { mov x4, x9 (count) }
            EmitLeaStrDataA64(5, 5, srcFrozenTkA64);    { src chars }
            EmitLeaStrDataA64(6, 6, Syms[si].TypeKind); { dst chars }
            EmitA64CopyBytes(4, 5, 6);
          end;
          Exit;
        end;
        { -O3 W2: `x := x <op> y` with x resident does the ALU on the resident
          register itself, which on aarch64 also bypasses the binop's push/pop
          operand staging entirely. Same predicate as x86-64. }
        if (OptLevel >= 3) and (not InLValueWrite) and W2InPlaceEligibleA64(node) then
        begin
          EmitW2InPlaceA64(node);
          Exit;
        end;
        IREmitNodeAarch64(IRB[node]);
        { {$Q+}: integer arithmetic runs at 64-bit register width, so a
          Q-tagged binop's own flags check never fires for a sub-64-bit
          destination — the wrap happens at this narrowing store. Re-extend
          the low width into x9 and trap on mismatch (mirrors the x86-64
          EmitOvfCheckNarrowX64; bug-a-qplus-misses-32bit-overflow). }
        if (IRB[node] >= 0) and (IRKind[IRB[node]] = IR_BINOP) and
           (IRIVal[IRB[node]] = 1) and
           KindIsWord(Syms[IRA[node]].TypeKind) and
           (not Syms[IRA[node]].IsArray) and
           (TypeSlotSize(Syms[IRA[node]].TypeKind) < 8) then
        begin
          if TypeSigned(Syms[IRA[node]].TypeKind) then
            case TypeSlotSize(Syms[IRA[node]].TypeKind) of
              1: EmitI32($93401C09);   { sxtb x9, w0 }
              2: EmitI32($93403C09);   { sxth x9, w0 }
            else EmitI32($93407C09);   { sxtw x9, w0 }
            end
          else
            case TypeSlotSize(Syms[IRA[node]].TypeKind) of
              1: EmitI32($53001C09);   { uxtb w9, w0 }
              2: EmitI32($53003C09);   { uxth w9, w0 }
            else EmitI32($2A0003E9);   { mov w9, w0 (zero-extends) }
            end;
          EmitI32($EB00013F);          { cmp x9, x0 }
          EmitOvfCheckA64($54000000);  { b.eq skip (in range) }
        end;
        if TypeIsFloat(Syms[IRA[node]].TypeKind) and
           not TypeIsFloat(IntToTypeKind(IRTk[IRB[node]])) then
        begin
          { int value into a float slot: convert (bits stay in x0) }
          EmitCvtIntToF64A64(0, 0, IntToTypeKind(IRTk[IRB[node]])); { s/ucvtf d0, x0 }
          EmitI32($9E660000);                     { fmov x0, d0 }
        end
        else if CProgramMode and (not TypeIsFloat(Syms[IRA[node]].TypeKind)) and
                TypeIsFloat(IntToTypeKind(IRTk[IRB[node]])) then
        begin
          { C double->int: float RHS (bits in x0) into an integer slot truncates
            (fcvtzs). Mirrors the x86-64/i386 cvttsd2si. }
          EmitI32($9E670000);                     { fmov d0, x0 }
          EmitI32($9E780000);                     { fcvtzs x0, d0 }
        end;
        EmitStoreVarA64(IRA[node]);
      end;

    IR_LEA:
      begin
        si := IRA[node];
        if Syms[si].IsArray and (Syms[si].ArrLen = -1) then
        begin
          { Dynamic array: slot holds the heap data pointer. Read position loads
            it (Length/indexing want the data ptr); WRITE position wants the
            SLOT's own address instead, so a SetLength target (or the outer
            level of a nested SetLength(a[i], n), which addresses the root
            symbol's own slot via a plain IR_LEA) can publish a new handle into
            it -- mirrors the x86-64/arm32 IR_LEA read/write gate. Previously
            this always loaded the handle regardless of InLValueWrite, so
            SetLength on the array itself wrote through the CURRENT (often nil)
            handle value instead of the slot, silently no-opping (or, one level
            down inside a nested array, computing a bogus small-integer
            "address" from a nil base plus an index stride and segfaulting on
            any index > 0) -- bug-nested-dynarray-cross-segfault. For a by-ref
            (var/out) named-dynarray param, EmitLoadVarAddrA64 already yields
            &caller_slot (it bakes in the by-ref deref), so the conditional ldr
            below reaches the data pointer on a read in both cases, and on a
            write leaves &caller_slot itself -- exactly what SetLength wants to
            publish through. v1: no COW either way. }
          EmitLoadVarAddrA64(si);               { x0 = slot address (&caller_slot if by-ref) }
          if not InLValueWrite then
            EmitI32($F9400000);                 { ldr x0, [x0] = data ptr }
        end
        else if (Syms[si].TypeKind = tyAnsiString) and not Syms[si].IsArray and
                not InLValueWrite then
        begin
          { Scalar managed string in read position: the slot holds the heap data
            pointer (handle); load it so Length / index / concat operate on the
            data, not the slot. Write position keeps the slot address (else
            branch) so a store can publish a new handle. A by-ref param keeps
            the forwarded caller slot address; Length / index add the final
            deref, mirroring i386. }
          EmitLoadVarAddrA64(si);               { x0 = slot address }
          if not ((Syms[si].Kind = skParam) and Syms[si].IsRef) then
            EmitI32($F9400000);                 { ldr x0, [x0] = handle }
        end
        else if ABIParamSlotHoldsValueAddr(si) then
        begin
          { By-ref, open-array, fixed-string, set, or Variant param: the slot holds a
            pointer the caller passed (the array data / buffer / forwarded slot),
            so load the pointer itself, not the slot address. Mirrors i386. }
          if Syms[si].IsRef then
            EmitLoadVarAddrA64(si)
          else
          begin
            EmitLoadVarAddrA64(si);
            EmitI32($F9400000);                 { ldr x0, [x0] = caller pointer }
          end;
        end
        else
          EmitLoadVarAddrA64(si);
      end;

    IR_SLOTADDR:
      begin
        { Raw slot address, unconditionally (defs.inc contract) — NOT
          EmitLoadVarAddrA64, whose by-ref auto-deref would hand back the
          caller's address for a var/const-record param; the stackless
          save/restore uses IR_SLOTADDR to write a by-ref param's own slot.
          Mirrors the x86-64/i386/arm32 raw-lea implementations. }
        if Syms[IRA[node]].Kind = skGlobal then
        begin
          EmitLoadGlobAddrA64(0, Syms[IRA[node]].Offset);
        end
        else
        begin
          EmitLoadImmA64(0, Syms[IRA[node]].Offset);
          EmitI32($8B0003A0);  { add x0, x29, x0 }
        end;
      end;

    IR_READLINE:
      begin
        procIdx := FindProc('PXXReadLine');
        if procIdx < 0 then Error('compiler error: PXXReadLine not found');
        EmitCallProc(procIdx);
      end;

    IR_READ_DISCARD:
      begin
        procIdx := FindProc('PXXReadDiscard');
        if procIdx < 0 then Error('compiler error: PXXReadDiscard not found');
        EmitCallProc(procIdx);
      end;

    IR_READ_VAR:
      begin
        { Parse one read/readln target from the shared line buffer via the
          portable builtin helpers (x86-64 keeps its asm path). A managed
          string wants its SLOT address — force lvalue-write mode. }
        tk := IntToTypeKind(IRTk[node]);
        if tk = tyAnsiString then
        begin
          savedLValueWrite := InLValueWrite;
          InLValueWrite := True;
          IREmitNodeAarch64(IRA[node]);   { x0 = slot address }
          InLValueWrite := savedLValueWrite;
          procIdx := FindProc('PXXReadVarStrM');
          if procIdx < 0 then Error('compiler error: PXXReadVarStrM not found');
          EmitCallProc(procIdx);
        end
        else if tk = tyChar then
        begin
          IREmitNodeAarch64(IRA[node]);   { x0 = target address }
          procIdx := FindProc('PXXReadVarChar');
          if procIdx < 0 then Error('compiler error: PXXReadVarChar not found');
          EmitCallProc(procIdx);
        end
        else if KindIsWord(tk) then
        begin
          IREmitNodeAarch64(IRA[node]);   { x0 = target address }
          EmitLoadImmA64(1, TypeSlotSize(tk));      { x1 = size }
          procIdx := FindProc('PXXReadVarInt');
          if procIdx < 0 then Error('compiler error: PXXReadVarInt not found');
          EmitCallProc(procIdx);
        end
        else
          Error('target aarch64: read/readln target type not supported');
      end;

    IR_SETLEN_STR:
      begin
        { SetLength(ansistring-lvalue, n) -> PXXStrSetLen(slotAddr, n). IRA =
          slot-address node, IRB = new length. Address-based, so a record/var-
          param field needs no symbol reconstruction. }
        IREmitNodeAarch64(IRA[node]);     { x0 = slot address }
        EmitI32($F81F0FE0);              { str x0, [sp, #-16]! }
        IREmitNodeAarch64(IRB[node]);     { x0 = n }
        EmitI32($AA0003E1);              { mov x1, x0 (n) }
        EmitI32($F84107E0);              { ldr x0, [sp], #16 (slotAddr) }
        procIdx := FindProc('PXXStrSetLen');
        if procIdx < 0 then Error('compiler error: PXXStrSetLen not found');
        EmitCallProc(procIdx);
      end;

    IR_SETLEN_DYN:
      begin
        { Nested / record-or-class-field SetLength via the portable
          PXXDynSetLen(slotAddr, n, desc). IRA = slot-address node, IRB = length;
          descriptor allocated from the node metadata. }
        savedLValueWrite := InLValueWrite;
        InLValueWrite := True;
        IREmitNodeAarch64(IRA[node]);     { x0 = slot addr }
        InLValueWrite := savedLValueWrite;
        EmitI32($F81F0FE0);               { str x0, [sp, #-16]! }
        IREmitNodeAarch64(IRB[node]);     { x0 = n }
        EmitI32($AA0003E1);               { mov x1, x0 (n) }
        EmitI32($F84107E0);               { ldr x0, [sp], #16 (slotAddr) }
        EmitLoadDataRefA64(2, GetOrAllocNodeDynDesc(node)); { x2 = desc }
        procIdx := FindProc('PXXDynSetLen');
        if procIdx < 0 then Error('compiler error: PXXDynSetLen not found');
        EmitCallProc(procIdx);
      end;

    IR_DYNUNIQUE:
      begin
        { Load this level's data pointer. IRA = slot-address node, so one deref,
          in read AND write mode alike — the nested copy-on-write is gone because
          a dynamic array is an FPC reference type at every depth. Full note in
          ir_codegen.inc's IR_DYNUNIQUE
          (bug-a-x86-64-dynarray-assignment-copies-instead-of-aliasing). }
        IREmitNodeAarch64(IRA[node]);     { x0 = slot addr }
        EmitI32($F9400000);               { ldr x0, [x0] = data pointer }
      end;

    IR_TLSBASE:
      { __pxxTlsBase: the block EmitTlsMainInstall or the clone leg put in
        tpidr_el0, recognised by its slot 0 holding its own address. When the
        register is NOT a pxx block (glibc's TCB, in a dynamic binary or on a
        thread glibc created), fall back to the main thread's block: one shared
        copy, which is what every thread-local was before this target had a
        block, and never a write into glibc's TCB. The ELF writer then refuses
        or warns (TlsBaseUsed, TlsStrictUsed). x9 is scratch. }
      if KernelLibc then
      begin
        { --os=openbsd --rtl-libc: tpidr_el0 is libc's TCB on every thread,
          and the pxx block is the PT_TLS right above it. }
        TlsBaseUsed := True;
        EmitI32($D53BD040);               { mrs  x0, tpidr_el0 }
        EmitI32($91000000 or (TLS_A64_LIBC_OFF shl 10));   { add x0, x0, #off }
      end
      else
      begin
        TlsBaseUsed := True;
        EmitI32($D53BD040);               { mrs  x0, tpidr_el0 }
        EmitI32($F9400009);               { ldr  x9, [x0] }
        EmitI32($EB09001F);               { cmp  x0, x9 }
        EmitI32($54000060);               { b.eq .own  (+3 words: over the 2-word adrp + add) }
        EmitLoadGlobAddrA64(0, BSS_TLS_MAIN);
                                          { .own: }
      end;

    IR_FRAME:
      { get_frame: x29 is the frame pointer (stp x29,x30,[sp,#-16]!; mov x29,sp). }
      EmitI32($AA1D03E0); { mov x0, x29 }

    IR_ALLOCA:
      begin
        { x0 = size -> round up to 16 -> grow the dynamic stack area -> x0 = hole.

          Unwinding is free here and it is why aarch64 was the cheap port: the
          prologue does `mov x29, sp` BEFORE `sub sp, sp, #frame`, the epilogue
          is `mov sp, x29`, and locals are addressed off x29 -- so a lowered sp
          costs nothing on the way out and disturbs no local.

          The rounding is not decoration. AArch64 faults on an sp-relative
          access whenever sp is not 16-aligned, and every temp in this backend
          is sp-relative, so an odd `alloca(1)` would take the whole body down
          at the next spill rather than at the alloca.

          Unwinding was never the exposure, though. Expression temps are
          `str x0,[sp,#-16]!` / `ldr x0,[sp],#16` pairs, so a value pushed
          before an alloca and popped after read the alloca'd hole -- the same
          defect x86-64 had, and NOT confined to the argument lists the C
          frontend used to lift allocas out of. So the hole is now carved at
          the bottom of the FIXED FRAME and the live region between sp and the
          alloca base is relocated down to make room, exactly as on x86-64.
          Full model, including what it deliberately does not cover, in the
          block comment above EmitSaveCallerRspX64 in ir_codegen.inc.
          bug-a-alloca-inside-a-call-argument-list-corrupts-the-restored-stack-pointer }
        IREmitNodeAarch64(IRA[node]);
        EmitI32($91003C00);   { add x0, x0, #15 }
        EmitI32($D344FC00);   { lsr x0, x0, #4  }
        EmitI32($D37CEC00);   { lsl x0, x0, #4  -> size rounded up to 16 }
        if A64AllocaBaseOff = 0 then
          Error('compiler error: IR_ALLOCA reached with no alloca base slot; '
              + 'IREmitMachineCodeAarch64''s body-entry scan did not see this node');
        EmitI32($CB2063FF);   { sub sp, sp, x0 }
        EmitLoadImmA64(9, A64AllocaBaseOff);
        EmitI32($8B0903A9);   { add x9, x29, x9   (&base) }
        EmitI32($F940012A);   { ldr x10, [x9]     (old base) }
        EmitI32($CB00014A);   { sub x10, x10, x0  (base -= size) }
        EmitI32($F900012A);   { str x10, [x9] }
        EmitI32($910003EB);   { mov x11, sp       (dst cursor) }
        EmitI32($8B2063EC);   { add x12, sp, x0   (src cursor = the old sp) }
        { x9 is free again from here -- it is this backend's transient scratch,
          never live across a subexpression, which is what lets the copy borrow
          it. x10..x12 are the same class; the residents live in x19..x24 and
          the value model keeps everything else on the stack, so nothing here
          needs saving and aarch64's lack of a red zone costs nothing.
          Fixed-size loop, so both displacements are constants rather than
          patches: b.hs skips 6 instructions forward, b goes 6 back. }
        EmitI32($EB0A017F);   { .L1: cmp x11, x10 }
        EmitI32($540000C2);   { b.hs .L2  (+6 instructions) }
        EmitI32($F9400189);   { ldr x9, [x12] }
        EmitI32($F9000169);   { str x9, [x11] }
        EmitI32($9100216B);   { add x11, x11, #8 }
        EmitI32($9100218C);   { add x12, x12, #8 }
        EmitI32($17FFFFFA);   { b .L1     (-6 instructions) }
        EmitI32($AA0A03E0);   { .L2: mov x0, x10  (the hole = the new base) }
      end;

    IR_MULHI:
      begin
        { Unsigned 64x64->128, high half. Same operand dance as an integer
          binop: a in x0, b in x1. }
        IREmitNodeAarch64(IRA[node]);
        EmitI32($F81F0FE0); { str x0, [sp, #-16]! (a) }
        IREmitNodeAarch64(IRB[node]);
        EmitI32($AA0003E1); { mov x1, x0 (b) }
        EmitI32($F84107E0); { ldr x0, [sp], #16 (a) }
        EmitI32($9BC17C00); { umulh x0, x0, x1 }
      end;

    IR_BINOP:
      begin
        left := IRA[node];
        right := IRB[node];
        op := IRC[node];
        tk := IntToTypeKind(IRTk[node]);

        if (tk = tyAnsiString) and (op = Ord(tkPlus)) then
        begin
          { a + b -> PXXStrConcat(lenA, srcA, srcB, lenB). Operands pushed as
            16-byte slots. }
          lhsTk := IRStrTkOf(left);
          rhsTk := IRStrTkOf(right);
          IREmitNodeAarch64(left);  EmitI32($F81F0FE0); { push lhs }
          IREmitNodeAarch64(right); EmitI32($F81F0FE0); { push rhs; [sp]=rhs,[sp+16]=lhs }
          EmitI32($F94003E0);                           { ldr x0, [sp] (rhs) }
          EmitA64StringParts(0, 1, 2, rhsTk, 0);        { x1=srcB, x2=lenB }
          EmitI32($F81F0FE1);                           { str x1, [sp,#-16]! (srcB) }
          EmitI32($F81F0FE2);                           { str x2, [sp,#-16]! (lenB) }
          { [sp]=lenB,[sp+16]=srcB,[sp+32]=rhs,[sp+48]=lhs }
          EmitI32($F9401BE0);                           { ldr x0, [sp,#48] (lhs) }
          EmitA64StringParts(0, 1, 2, lhsTk, 48);       { x1=srcA, x2=lenA }
          EmitI32($AA0203E0);                           { mov x0, x2 (lenA) }
          EmitI32($F9400BE2);                           { ldr x2, [sp,#16] (srcB) }
          EmitI32($F94003E3);                           { ldr x3, [sp] (lenB) }
          EmitI32($910083FF);                           { add sp, sp, #32 (drop temps) }
          procIdx := FindProc('PXXStrConcat');
          if procIdx < 0 then Error('compiler error: PXXStrConcat not found');
          EmitCallProc(procIdx);                             { x0 = result }
          EmitI32($F81F0FE0);                           { push result; [sp]=res,[sp+16]=rhs,[sp+32]=lhs }
          if (IntToTypeKind(IRTk[left]) = tyAnsiString) and IRNodeOwnsManagedStr(left) then
          begin
            EmitI32($F94013E0);                         { ldr x0, [sp,#32] (lhs) }
            EmitStrDecRefA64;
          end;
          if (IntToTypeKind(IRTk[right]) = tyAnsiString) and IRNodeOwnsManagedStr(right) then
          begin
            EmitI32($F9400BE0);                         { ldr x0, [sp,#16] (rhs) }
            EmitStrDecRefA64;
          end;
          EmitI32($F84107E0);                           { ldr x0, [sp], #16 (result) }
          EmitI32($910083FF);                           { add sp, sp, #32 (drop rhs,lhs) }
          Exit;
        end;

        if (tk = tyString) and (op = Ord(tkPlus)) then
        begin
          lhsTk := IRStrTkOf(left);
          rhsTk := IRStrTkOf(right);
          IREmitNodeAarch64(left);  EmitI32($F81F0FE0); { push lhs }
          IREmitNodeAarch64(right); EmitI32($F81F0FE0); { push rhs }

          EmitLoadImmA64(9, 272);
          EmitI32($CB2963FF);                           { sub sp, sp, x9 }
          EmitI32($910003E3);                           { mov x3, sp (buffer) }

          EmitI32($F94093E0);                           { x0 = lhs value [sp+288] }
          EmitA64StringParts(0, 5, 4, lhsTk, 288);      { x5=src, x4=len }
          EmitI32($AA0403E7);                           { mov x7, x4 (left len) }
          EmitI32($91002066);                           { add x6, x3, #8 (dst) }
          EmitA64CopyBytes(4, 5, 6);

          EmitI32($F9408BE0);                           { x0 = rhs value [sp+272] }
          EmitA64StringParts(0, 5, 4, rhsTk, 272);      { x5=src, x4=len }
          EmitI32($AA0403E9);                           { mov x9, x4 (right len) }
          EmitI32($91002066);                           { add x6, x3, #8 }
          EmitI32($8B0700C6);                           { add x6, x6, x7 }
          EmitA64CopyBytes(4, 5, 6);

          EmitI32($8B0900E7);                           { add x7, x7, x9 (total len) }
          j := CodeLen;
          EmitI32($F10400FF);                           { cmp x7, #256 }
          EmitI32($5400000D);                           { b.le cap_done }
          EmitLoadImmA64(7, 256);
          Patch32(j + 4, $5400000D or (((CodeLen - (j + 4)) div 4) and $7FFFF) shl 5);
          EmitI32($F9000067);                           { str x7, [x3] }
          EmitI32($AA1F03E0);                           { mov x0, xzr }
          EmitI32($B9000460);                           { str w0, [x3,#4] }
          EmitI32($AA0303E0);                           { mov x0, x3 }
          Exit;
        end;

        if ((op = Ord(tkEq)) or (op = Ord(tkNeq))) and
           (((IntToTypeKind(IRTk[left]) in [tyAnsiString, tyChar, tyPointer]) or TypeIsFrozenString(IntToTypeKind(IRTk[left]))) and
            ((IntToTypeKind(IRTk[right]) in [tyAnsiString, tyChar, tyPointer]) or TypeIsFrozenString(IntToTypeKind(IRTk[right])))) and
           (((IntToTypeKind(IRTk[left]) = tyAnsiString) or TypeIsFrozenString(IntToTypeKind(IRTk[left]))) or
            ((IntToTypeKind(IRTk[right]) = tyAnsiString) or TypeIsFrozenString(IntToTypeKind(IRTk[right])))) then
        begin
          { String/char equality via PXXStrEq(lenA, srcA, lenB, srcB). At least one
            operand is a string (managed handle or frozen inline); the other may be
            a frozen string, managed handle, or a single char. EmitA64StringParts
            decomposes each per its type. Without this, two frozen strings fell to
            the integer path below and compared buffer addresses (always unequal). }
          lhsTk := IRStrTkOf(left);
          rhsTk := IRStrTkOf(right);
          { A frozen string reached through a pointer deref / pointer field
            (`pstr^`, `rec.pstrField^`) is tagged tyPointer but its value is the
            buffer address — decode it as a frozen string (the condition above
            still requires the other side to be a genuine string, so a real
            pointer compare never lands here). Mirrors i386/x86-64. }
          if lhsTk = tyPointer then lhsTk := tyString;
          if rhsTk = tyPointer then rhsTk := tyString;
          IREmitNodeAarch64(left);  EmitI32($F81F0FE0); { push lhs }
          IREmitNodeAarch64(right); EmitI32($F81F0FE0); { push rhs }
          EmitI32($F94003E0);                           { ldr x0, [sp] (rhs) }
          EmitA64StringParts(0, 1, 2, rhsTk, 0);        { x1=srcB, x2=lenB }
          EmitI32($F81F0FE1);                           { str x1, [sp,#-16]! (srcB) }
          EmitI32($F81F0FE2);                           { str x2, [sp,#-16]! (lenB) }
          EmitI32($F9401BE0);                           { ldr x0, [sp,#48] (lhs) }
          EmitA64StringParts(0, 1, 2, lhsTk, 48);       { x1=srcA, x2=lenA }
          EmitI32($AA0203E0);                           { mov x0, x2 (lenA) }
          EmitI32($F9400BE3);                           { ldr x3, [sp,#16] (srcB) }
          EmitI32($F94003E2);                           { ldr x2, [sp] (lenB) }
          EmitI32($910083FF);                           { add sp, sp, #32 }
          procIdx := FindProc('PXXStrEq');
          if procIdx < 0 then Error('compiler error: PXXStrEq not found');
          EmitCallProc(procIdx);                             { x0 = 1/0 }
          if op = Ord(tkNeq) then
            EmitI32($D2400000);                         { eor x0, x0, #1 }
          EmitI32($F81F0FE0);                           { push result }
          if (IntToTypeKind(IRTk[left]) = tyAnsiString) and IRNodeOwnsManagedStr(left) then
          begin
            EmitI32($F94013E0);                         { ldr x0, [sp,#32] (lhs) }
            EmitStrDecRefA64;
          end;
          if (IntToTypeKind(IRTk[right]) = tyAnsiString) and IRNodeOwnsManagedStr(right) then
          begin
            EmitI32($F9400BE0);                         { ldr x0, [sp,#16] (rhs) }
            EmitStrDecRefA64;
          end;
          EmitI32($F84107E0);                           { ldr x0, [sp], #16 (result) }
          EmitI32($910083FF);                           { add sp, sp, #32 }
          Exit;
        end;

        if ((op = Ord(tkLt)) or (op = Ord(tkLe)) or (op = Ord(tkGt)) or (op = Ord(tkGe))) and
           ((IntToTypeKind(IRTk[left]) = tyAnsiString) or TypeIsFrozenString(IntToTypeKind(IRTk[left]))) and
           ((IntToTypeKind(IRTk[right]) = tyAnsiString) or TypeIsFrozenString(IntToTypeKind(IRTk[right]))) then
        begin
          { ORDERED string compare -> PXXStrCmp3 -> -1/0/1. This arm did not
            exist on ANY cross backend: only =/<> were special-cased, so `a < b`
            fell through to the integer compare below and compared the two heap
            HANDLES. `'zzz' < 'aaa'` then answered by allocation order — silent,
            wrong, and identically wrong on all four targets.
            bug-a-ordered-string-comparison-of-a-parameter-compares-handles-on-every-cross-target
            Gated exactly as x86-64 gates EmitAnsiStrCmp3Reg (both operands a
            managed or frozen string) — a Char operand is already wrapped into a
            string by the AN_BINOP lowering before it reaches any backend.
            Otherwise a byte-for-byte clone of the equality arm above. }
          lhsTk := IRStrTkOf(left);
          rhsTk := IRStrTkOf(right);
          IREmitNodeAarch64(left);  EmitI32($F81F0FE0); { push lhs }
          IREmitNodeAarch64(right); EmitI32($F81F0FE0); { push rhs }
          EmitI32($F94003E0);                           { ldr x0, [sp] (rhs) }
          EmitA64StringParts(0, 1, 2, rhsTk, 0);        { x1=srcB, x2=lenB }
          EmitI32($F81F0FE1);                           { str x1, [sp,#-16]! (srcB) }
          EmitI32($F81F0FE2);                           { str x2, [sp,#-16]! (lenB) }
          EmitI32($F9401BE0);                           { ldr x0, [sp,#48] (lhs) }
          EmitA64StringParts(0, 1, 2, lhsTk, 48);       { x1=srcA, x2=lenA }
          EmitI32($AA0203E0);                           { mov x0, x2 (lenA) }
          EmitI32($F9400BE3);                           { ldr x3, [sp,#16] (srcB) }
          EmitI32($F94003E2);                           { ldr x2, [sp] (lenB) }
          EmitI32($910083FF);                           { add sp, sp, #32 }
          procIdx := FindProc('PXXStrCmp3');
          if procIdx < 0 then Error('compiler error: PXXStrCmp3 not found');
          EmitCallProc(procIdx);                        { x0 = -1/0/1 }
          EmitAsmA64('cmp x0, #0');
          EmitSetccA64(op);                             { signed cset -> 0/1 }
          EmitI32($F81F0FE0);                           { push result }
          if (IntToTypeKind(IRTk[left]) = tyAnsiString) and IRNodeOwnsManagedStr(left) then
          begin
            EmitI32($F94013E0);                         { ldr x0, [sp,#32] (lhs) }
            EmitStrDecRefA64;
          end;
          if (IntToTypeKind(IRTk[right]) = tyAnsiString) and IRNodeOwnsManagedStr(right) then
          begin
            EmitI32($F9400BE0);                         { ldr x0, [sp,#16] (rhs) }
            EmitStrDecRefA64;
          end;
          EmitI32($F84107E0);                           { ldr x0, [sp], #16 (result) }
          EmitI32($910083FF);                           { add sp, sp, #32 }
          Exit;
        end;

        { IRValueKind, not IRTk: an IR_LEA/IR_FIELD/IR_INDEX operand is an
          ADDRESS whose IRTk names the type AT it, so `@V[0]` over an array of
          Double reported tyDouble and sent an address computation into the
          float path. See IRValueKind in ir.inc for the measurement. }
        lhsTk := IRValueKind(left);
        rhsTk := IRValueKind(right);
        if TypeIsFloat(lhsTk) or TypeIsFloat(rhsTk) or (op = Ord(tkSlash)) then
        begin
          { an __int128 side becomes double bits as it is evaluated, while
            x0:x1 still hold it (feature-c-int128-other-targets-float-and-narrow-modes) }
          A64I128OperandAsDouble(left);
          EmitI32($F81F0FE0); { str x0, [sp, #-16]! }
          A64I128OperandAsDouble(right);
          EmitI32($AA0003E1); { mov x1, x0 }
          EmitI32($F84107E0); { ldr x0, [sp], #16 }

          if not TypeIsFloat(lhsTk) and not TypeIsInt128(lhsTk) then
            EmitCvtIntToF64A64(0, 0, lhsTk)  { s/ucvtf d0, x0 }
          else
            EmitI32($9E670000); { fmov d0, x0 }

          if not TypeIsFloat(rhsTk) and not TypeIsInt128(rhsTk) then
            EmitCvtIntToF64A64(1, 1, rhsTk)  { s/ucvtf d1, x1 }
          else
            EmitI32($9E670021); { fmov d1, x1 }

          if op = Ord(tkPlus) then EmitI32($1E612800)        { fadd d0, d0, d1 }
          else if op = Ord(tkMinus) then EmitI32($1E613800)  { fsub d0, d0, d1 }
          else if op = Ord(tkStar) then EmitI32($1E610800)   { fmul d0, d0, d1 }
          else if op = Ord(tkSlash) then EmitI32($1E611800)  { fdiv d0, d0, d1 }
          else if (op = Ord(tkEq)) or (op = Ord(tkNeq)) or (op = Ord(tkLt)) or
                  (op = Ord(tkLe)) or (op = Ord(tkGt)) or (op = Ord(tkGe)) then
          begin
            EmitI32($1E612000); { fcmp d0, d1 }
            EmitSetccA64Float(op);
          end
          else
            Error('target aarch64: unsupported float binop');

          if not ((op = Ord(tkEq)) or (op = Ord(tkNeq)) or (op = Ord(tkLt)) or
                  (op = Ord(tkLe)) or (op = Ord(tkGt)) or (op = Ord(tkGe))) then
          begin
            EmitI32($9E660000); { fmov x0, d0 }
          end;
          Exit;
        end;

        { The result TAG does not choose the operation — the OPERANDS do. A frozen
          string value IS its address (ir.inc AN_DEREF), so `PString(NativeInt(
          pk[i]))^` arrives here as pointer arithmetic tagged tyString, and a
          gate that read only `tk` refused it. x86-64 has no gate at all; these
          three invented one, and it walled off the ENTIRE NilPy runtime on i386
          and arm32 — every .npy program, on every 32-bit cross target.
          bug-a-a-string-tagged-address-binop-walls-off-nilpy-on-three-targets }
        if not (KindIsWord(tk) or (tk = tyBoolean) or (tk = tyUnknown) or
                (BinopOperandIsMachineWord(lhsTk) and
                 BinopOperandIsMachineWord(rhsTk))) then
          Error('target aarch64: non-integer binop not yet supported: ' +
                TypeKindSpelling(tk) + ' (op token ' + AIntToStr(op) + ', operands ' +
                TypeKindSpelling(lhsTk) + ', ' + TypeKindSpelling(rhsTk) + ')' +
                CurProcNoteForError);
        { PXXDBG=a.a64binop -- REPORT ONLY, prices the -O1 leaf-operand port.
          x86-64 collapses this push/eval/mov/pop dance for a constant or a
          leaf-sym right operand; aarch64 has no such arm and pays all three
          extra instructions on EVERY integer binop. Classify what the right
          operands actually are before writing the arm. }
        if PxxDbgEnabled('a.a64binop') then
        begin
          if IRKind[right] = IR_CONST_INT then
            WriteLn('PXXDBG a.a64binop CONST')
          else if IRKind[right] = IR_LOAD_SYM then
          begin
            { Split the leaf-sym population by whether the OP is commutative.
              A commutative op does not care which register holds which
              operand, so it can be served by `mov x1,x0; load right->x0` --
              two instructions, no stack, and NO change to EmitLoadVarA64 or
              to any op arm. A non-commutative one would need reversed
              encodings per arm. }
            if (op = Ord(tkPlus)) or (op = Ord(tkStar)) or (op = Ord(tkAnd)) or
               (op = Ord(tkOr)) or (op = Ord(tkXor)) or
               (op = Ord(tkEq)) or (op = Ord(tkNeq)) then
              WriteLn('PXXDBG a.a64binop LEAFSYM_COMM')
            else
              WriteLn('PXXDBG a.a64binop LEAFSYM_NONCOMM');
          end
          else
            { Name the kind. "6% are OTHER" is not a finding — it is a number
              with no next step. What those operands ARE decides whether the
              remainder is worth a pass or is structurally uncollapsible
              (anything with a side effect, or that can observe the left
              operand, must stay behind the stack round trip). }
            WriteLn('PXXDBG a.a64binop OTHER ', IROpName(IRKind[right]));
        end;
        { -O3 leaf-operand direct load, aarch64 half of x86-64's -O1 arm.

          Every integer binop on this target paid the same four-instruction
          dance regardless of operand shape: push the left, evaluate the right
          into x0, move it to x1, pop the left back. x86-64 has collapsed this
          since -O1 for a constant or leaf-sym right operand; aarch64 had no
          such arm at all, so it paid two stack memory ops and a register
          shuffle on EVERY binop.

          A constant right operand has no side effects and cannot observe the
          left, so it can be materialised AFTER the left is in x0 — straight
          into x1, which is where the op arms below already expect it. The
          register contract downstream is IDENTICAL (x0 = left, x1 = right), so
          every op arm, the {$Q+} checked forms included, works unchanged. That
          is the whole reason this is a safe port rather than a rewrite: it
          changes how x1 is populated and nothing else.

          Measured before it was written (PXXDBG=a.a64binop): of the integer
          binops reaching this path, 77.7-80.9% have a CONST_INT right operand
          and a further 12.6-16.3% a leaf-sym one, across compiler.pas,
          mandelbrot, chess and jsondemo — 93.4-93.9% collapsible in total.

          The leaf-sym half is now done too, and it is the same trade for the
          same reason: a leaf symbol load has no side effects and cannot observe
          the left operand, so it can be issued AFTER the left is in x0 —
          straight into x1. It took two steps rather than one, because the
          obvious version was wrong:

            step 1  EmitLoadVarA64 used x1 as its scratch for globals and for
                    by-ref params, and x9 for locals. WHICH register it
                    destroyed depended on the symbol's Kind. A destination
                    parameter would therefore have self-clobbered at exactly
                    rd = 1 — the value wanted here — and only for globals, the
                    arm least likely to show up in a quick test. The scratch was
                    collapsed onto x9 alone first.
            step 2  the destination parameter, EmitLoadVarA64Dest.

          IR_LOAD_SYM lowers to precisely EmitLoadVarA64(IRA[node]) and nothing
          else, so this is a substitution rather than a reimplementation — there
          is no second loader to keep in step, which is the whole point of
          having done step 1. }
        { -O3 W1 slices 5 and 7, ported from x86-64 -- and aarch64 is where the
          concept was always cleaner, because `cmp` here IS `subs xzr, Xn, Xm`:
          BOTH source registers are free fields, so neither operand has to be
          staged anywhere. x86-64 needed two separate slices (5 for the left,
          7 for the right, the second with a memory form) to say what one
          encoding says here.

          A comparison has no destination, so a register-resident operand can be
          read where it lives and the `mov` that stages it into x0 or x1 simply
          disappears -- one instruction for a resident left, another for a
          resident right, both gone. This is the move DELETED, not a value
          recomputed: the resident register and the frame slot hold the same
          value by the residency contract, which is the same fact
          EmitLoadVarA64Dest's own resident arm already relies on.

          CmpFusible is the SHARED predicate, forward-declared in compiler.pas
          rather than re-stated here. That is deliberate and the precedent is
          two lines above it in that file: IRNodeOwnsManagedStr is forwarded for
          exactly this reason, after four cross backends each hand-rolled a
          narrower copy and every one of them was wrong. A second definition of
          "which comparisons reach the bare cmp" is the same bug waiting.

          Scope: only the const-right and leaf-sym-right arms fold. The
          push/pop arm below is EXCLUDED, and the reason is not the one it looks
          like -- this was measured, and the obvious answer was wrong.

          The obvious answer is "a left value that was never materialised cannot
          be pushed across an arbitrary right subtree". That is false: the cmp
          reads the home register, so the pushed x0 is dead and popping garbage
          into it harms nothing. Removing the guard on purpose left every test
          GREEN, which is what sent me to measure instead.

          Nor is it mutation. `a < f()` where f writes `a` would be a real
          reordering hazard -- reading the register at cmp time would see the
          NEW value -- except that a local reachable by a nested procedure or by
          a `var` parameter is marked ESCAPES by the residency assigner and is
          never given a register at all (measured both ways with
          PXXDBG=a.resid). So a resident left cannot be mutated by any right
          subtree, and the fold is correct in that arm too.

          The exclusion is about SIZE, and it is temporary. Folding there while
          still emitting the str/ldr pair saves one instruction and leaves two
          dead ones; done properly the whole staging goes -- the left is never
          materialised, so there is nothing to preserve across the right -- and
          that is three instructions, not one. Different shape, its own control
          pair, its own commit:
          feature-opt-o3-a64-fold-a-resident-compare-left-across-a-complex-right }
        w1CmpLA64 := 0;
        w1CmpRA64 := 0;
        w1ExtLA64 := 0;
        if (OptLevel >= 3) and CmpFusible(node) then
        begin
          { The right-operand restriction is GONE as of 2026-08-30: a resident
            left folds across an arbitrary right subtree too, and there the win
            is three instructions rather than one, because the staging the
            general arm below used to do disappears with it. See the note on
            that arm. }
          if LeafSymRcxLoadable(left) then
            w1CmpLA64 := ResidentRegOf(IRA[left]);
          if LeafSymRcxLoadable(right) then
            w1CmpRA64 := ResidentRegOf(IRA[right]);
        end
        else if (OptLevel >= 3) and
                ((IRKind[right] = IR_CONST_INT) or (IRKind[right] = IR_LOAD_SYM)) then
          { -O3 W1 slice 10's aarch64 twin: a 4-byte resident feeding a shift's
            LEADING widen needs no load of its own -- `sxtw x0, wN` (or
            `mov w0, wN`) is the read and the widen in one instruction. Safe to
            defer across the right operand's setup for the same reason the
            compare fold is: in these two arms the right is a constant or a leaf
            symbol, so nothing between here and the widen writes x0, and nothing
            can mutate the symbol out from under the deferred read. Restricted
            to those two arms because the general one below stages x0 through
            the stack, and there the deferred read has to move with it. }
          w1ExtLA64 := W1ExtLeftEligibleA64(node, left, op);

        { A constant right at EVERY level, not only -O3: it has no side
          effects and reads nothing, so loading it after the left is the same
          program. Below -O3 both fold registers are 0 and this is just
          `x0 = left; x1 = #k` -- the general arm spent five instructions on
          it (push x0, the constant into x0, mov x1, pop x0), the commonest
          sequence in Rainyday's aarch64 kernel. }
        a64AndK := 0;
        a64CmpImm := -9999;
        a64AddImm := -9999;
        if (IRKind[right] = IR_CONST_INT) then
        begin
          if (w1CmpLA64 = 0) and (w1ExtLA64 = 0) then
            IREmitNodeAarch64(left);            { x0 = left }
          { `x & 0xFFFFFFFF` and the like: a low mask is a logical immediate,
            so no x1 at all (and x0, x0, #2^k-1). }
          if (op = Ord(tkAnd)) and (IRIVal[right] > 0) and
             ((IRIVal[right] and (IRIVal[right] + 1)) = 0) then
          begin
            a64AndK := 0;
            while (a64AndK < 63) and (((IRIVal[right] shr a64AndK) and 1) = 1) do Inc(a64AndK);
          end
          else if ((op = Ord(tkEq)) or (op = Ord(tkNeq)) or (op = Ord(tkLt)) or
                   (op = Ord(tkLe)) or (op = Ord(tkGt)) or (op = Ord(tkGe))) and
                  (IRIVal[right] >= -4095) and (IRIVal[right] <= 4095) then
            a64CmpImm := IRIVal[right]          { cmp/cmn x0, #imm below: no x1 }
          else if ((op = Ord(tkPlus)) or (op = Ord(tkMinus))) and (IRIVal[node] <> 1) and
                  (w1CmpLA64 = 0) and (w1ExtLA64 = 0) and
                  (IRIVal[right] >= -4095) and (IRIVal[right] <= 4095) then
            a64AddImm := IRIVal[right]          { add/sub x0, x0, #imm below: no x1 }
          else
            EmitLoadImmA64(1, IRIVal[right]);   { x1 = right, no stack round trip }
        end
        { A symbol right: at every level when the left is pure (A64PureNode),
          since then nothing between the two loads can change it; -O3 takes
          it always (the residency rules above). }
        else if (IRKind[right] = IR_LOAD_SYM) and
                ((OptLevel >= 3) or A64PureNode(left, 0)) then
        begin
          if (w1CmpLA64 = 0) and (w1ExtLA64 = 0) then
            IREmitNodeAarch64(left);               { x0 = left }
          if w1CmpRA64 = 0 then
            EmitLoadVarA64Dest(IRA[right], 1);    { x1 = right, no stack round trip }
        end
        else
        begin
          { This arm USED to carry a note saying w1CmpLA64 could not be set
            here, and that a future edit widening the pre-decision would break
            exactly this spot. That edit is the one above, and this is the
            break, arriving as designed rather than as a bug. The note did its
            job; it is replaced rather than deleted so the next widening still
            lands somewhere that expects it.

            w1CmpRA64 genuinely cannot be set here -- it is only assigned when
            LeafSymRcxLoadable says the RIGHT is a leaf symbol, which takes the
            LOAD_SYM arm above. Left unasserted for the same reason as before: a
            guard that cannot fire is a claim nobody can check.

            With a resident left there is nothing to preserve across the right.
            The five instructions below exist ONLY to carry a value that never
            stopped living in x19..x24 -- the left is not materialised, so the
            str/ldr pair has no subject and the staging mov has no purpose. Three
            instructions go, one of them a stack round trip.

            Correct for the same two measured reasons as the narrower arms, plus
            one this arm is the first to reach: a right subtree CAN contain a
            store, so `a < (a = 5)` in C reads the register after the right ran
            rather than before. That expression modifies and reads `a` with no
            sequence point between, which is undefined in C -- gcc and pxx
            already disagree with the naive reading and agree with each other
            (both print r=0). No DEFINED program can observe the difference,
            because the only ways to mutate a local from inside a subexpression
            are an unsequenced store like that one, or a route through a nested
            procedure or a var/address-of parameter -- and the last two mark the
            symbol ESCAPES, which denies it a register in the first place. }
          if w1CmpLA64 <> 0 then
            IREmitNodeAarch64(right)              { x0 = right; the left stays home }
          else
          begin
            IREmitNodeAarch64(left);
            EmitI32($F81F0FE0); { str x0, [sp, #-16]! }
            IREmitNodeAarch64(right);
          end;
          EmitI32($AA0003E1); { mov x1, x0 }
          if w1CmpLA64 = 0 then
            EmitI32($F84107E0); { ldr x0, [sp], #16 }
        end;

        if ((op = Ord(tkPlus)) or (op = Ord(tkMinus))) and (a64AddImm <> -9999) then
        begin
          { x + k, x - k: one add/sub immediate, no x1. feature-aarch64-kernel-mode-codegen }
          if (op = Ord(tkMinus)) = (a64AddImm >= 0) then
            EmitI32($D1000000 or (LongWord(Abs(a64AddImm)) shl 10))   { sub x0, x0, #k }
          else
            EmitI32($91000000 or (LongWord(Abs(a64AddImm)) shl 10));  { add x0, x0, #k }
        end
        else if op = Ord(tkPlus) then
        begin
          if IRIVal[node] = 1 then
          begin
            { {$Q+}: flag-setting add, trap a wrapped result — b.vs signed,
              b.cs (carry = wrap) unsigned. Skip branches are the inverse. }
            EmitI32($AB010000);                            { adds x0, x0, x1 }
            if TypeSigned(IntToTypeKind(IRTk[node])) then
              EmitOvfCheckA64($54000007)                   { b.vc skip }
            else
              EmitOvfCheckA64($54000003);                  { b.cc skip }
          end
          else
            EmitI32($8B010000);                            { add x0, x0, x1 }
        end
        else if op = Ord(tkMinus) then
        begin
          if IRIVal[node] = 1 then
          begin
            EmitI32($EB010000);                            { subs x0, x0, x1 }
            if TypeSigned(IntToTypeKind(IRTk[node])) then
              EmitOvfCheckA64($54000007)                   { b.vc skip }
            else
              EmitOvfCheckA64($54000002);                  { b.cs skip (CC = borrow) }
          end
          else
            EmitI32($CB010000);                            { sub x0, x0, x1 }
        end
        else if op = Ord(tkStar) then
        begin
          if IRIVal[node] = 1 then
          begin
            if TypeSigned(IntToTypeKind(IRTk[node])) then
            begin
              { signed checked mul: high half must equal the sign-extension
                of the low half. }
              EmitI32($9B417C02);                          { smulh x2, x0, x1 }
              EmitI32($9B017C00);                          { mul x0, x0, x1 }
              EmitI32($EB80FC5F);                          { cmp x2, x0, asr #63 }
              EmitOvfCheckA64($54000000);                  { b.eq skip }
            end
            else
            begin
              { unsigned checked mul: any high-half bit = overflow. }
              EmitI32($9BC17C02);                          { umulh x2, x0, x1 }
              EmitI32($9B017C00);                          { mul x0, x0, x1 }
              EmitOvfCheckA64(Integer($B4000002));                  { cbz x2, skip }
            end;
          end
          else
            EmitI32($9B017C00);                            { mul x0, x0, x1 }
        end
        else if op = Ord(tkDiv) then
        begin
          EmitDivZeroCheckA64;
          { UDIV for an unsigned dividend, SDIV otherwise (matches the arm32 /
            riscv32 backends, which key off the dividend type). Emitting SDIV for
            an unsigned operand whose top bit is set (e.g. size_t ~0) treated it
            as -1, so `MAX_SIZET/24` came out 0 and lua's table-size guard tripped
            a bogus "table overflow" (bug-aarch64-unsigned-div). }
          if TypeDivideUnsigned(IntToTypeKind(IRTk[left]), IntToTypeKind(IRTk[right])) then EmitI32($9AC10800) { udiv x0, x0, x1 }
          else EmitI32($9AC10C00);                          { sdiv x0, x0, x1 }
        end
        else if op = Ord(tkMod) then
        begin
          EmitDivZeroCheckA64;
          if TypeDivideUnsigned(IntToTypeKind(IRTk[left]), IntToTypeKind(IRTk[right])) then EmitI32($9AC10802) { udiv x2, x0, x1 }
          else EmitI32($9AC10C02);                          { sdiv x2, x0, x1 }
          EmitI32($9B018040);  { msub x0, x2, x1, x0 }
        end
        else if (op = Ord(tkAnd)) and (a64AndK > 0) then
          EmitI32($92400000 or (LongWord(a64AndK - 1) shl 10))   { and x0, x0, #2^k-1 }
        else if op = Ord(tkAnd) then EmitI32($8A010000)    { and x0, x0, x1 }
        else if op = Ord(tkOr) then EmitI32($AA010000)     { orr x0, x0, x1 }
        else if op = Ord(tkXor) then EmitI32($CA010000)    { eor x0, x0, x1 }
        else if op = Ord(tkShl) then
        begin
          { --strict-fpc on a NARROW operand masks the count to 5 bits, which is
            what the 32-bit lslv does in hardware — see the x86-64 twin.
            bug-a-strict-fpc-does-not-reproduce-fpc-shift-widths }
          if StrictShiftWidth and (TypeSlotSize(IntToTypeKind(IRTk[IRA[node]])) < 8) and
             (TypeSlotSize(IntToTypeKind(IRTk[node])) < 8) then
            EmitI32($1AC12000)                             { lsl w0, w0, w1 }
          else
            EmitI32($9AC12000);                            { lsl x0, x0, x1 }
          { Wrap at the operand width: a <8-byte result shifted into bit 31 must
            read back as a 32-bit value (sign-extended for a signed operand,
            zero-extended for unsigned), not the wider 64-bit register content
            (bug-shl-signed-integer-width). 64-bit operands shift as-is. }
          { ...unless the frontend asked for a NATIVE-width result — see the
            x86-64 twin. bug-a-shr-on-a-32-bit-operand-does-not-promote-like-fpc }
          if (TypeSlotSize(IntToTypeKind(IRTk[IRA[node]])) < 8) and
             (TypeSlotSize(IntToTypeKind(IRTk[node])) < 8) then
          begin
            if ShlWrapsSigned(IntToTypeKind(IRTk[IRA[node]]), IntToTypeKind(IRTk[node])) then
              EmitI32($93407C00)                           { sxtw x0, w0 }
            else
              EmitI32($2A0003E0);                          { mov w0, w0 }
          end;
        end
        else if op = Ord(tkShrLogical) then
        begin
          { Logical shr on a <=32-bit operand: zero-extend (`mov w0, w0` clears the
            upper 32 of x0) so a sign-extended negative value's high bits don't
            leak into the 64-bit lsr (bug-shr-signed-integer-width). }
          if TypeSlotSize(IntToTypeKind(IRTk[IRA[node]])) < 8 then
          begin
            { a NATIVE-width result sign-extends a signed operand first — see
              the x86-64 twin }
            EmitWidenLeftA64(W1LeadingExtA64(node, left, op), w1ExtLA64);
          end;
          EmitI32($9AC12400);                              { lsr x0, x0, x1 }
        end
        else if op = Ord(tkShr) then
        begin
          { C signed >> (bug-c-signed-arith-shift-right): arithmetic shift.
            Mirrors the logical case above but sign-extends (`sxtw x0, w0`)
            instead of zero-extending for a <8-byte operand, and uses asrv
            instead of lsrv. }
          if TypeSlotSize(IntToTypeKind(IRTk[IRA[node]])) < 8 then
            EmitWidenLeftA64(W1LeadingExtA64(node, left, op), w1ExtLA64);
          EmitI32($9AC12800);                              { asr x0, x0, x1 }
        end
        else if (op = Ord(tkEq)) or (op = Ord(tkNeq)) or (op = Ord(tkLt)) or
                (op = Ord(tkLe)) or (op = Ord(tkGt)) or (op = Ord(tkGe)) then
        begin
          if a64CmpImm >= 0 then
            EmitI32($F100001F or (LongWord(a64CmpImm) shl 10) or (LongWord(w1CmpLA64) shl 5))    { cmp x0|xN, #imm }
          else if a64CmpImm > -9999 then
            EmitI32($B100001F or (LongWord(-a64CmpImm) shl 10) or (LongWord(w1CmpLA64) shl 5))   { cmn x0|xN, #-imm }
          else
            EmitCmpRegsA64(w1CmpLA64, w1CmpRA64);   { cmp x0|xN, x1|xM }
          { TypeCompareUnsigned, the SAME rule x86-64 and the fused-jump path
            use — not `unsigned(l) or unsigned(r)`, which this backend used to
            do. That version ignored integer promotion: an operand narrower than
            int promotes to SIGNED int, so `-1 < Byte(1)` is a signed compare and
            must be TRUE. Taking the unsigned answer made every
            signed-vs-narrow-unsigned comparison wrong on aarch64 and nowhere
            else, silently, in both frontends
            (bug-a-aarch64-signed-vs-unsigned-narrow-comparison-is-wrong).
            TypeCompareUnsigned still returns True for the case the old code was
            written for — a genuinely wide unsigned operand, e.g. size_t vs a
            64-bit constant (bug-aarch64-unsigned-compare, the lua case). }
          EmitSetccA64Ex(op,
            TypeCompareUnsigned(IntToTypeKind(IRTk[left]),
                                IntToTypeKind(IRTk[right])));
        end
        else if op = Ord(tkIn) then
        begin
          { Set membership: x0 = element, x1 = set address. Result (0/1) -> x0. }
          EmitI32($F103FC1F);                   { cmp x0, #255 }
          p1 := CodeLen; EmitI32($54000008);    { b.hi out-of-range (patched) }
          EmitI32($D343FC02);                   { lsr x2, x0, #3 (byte index) }
          EmitI32($8B020022);                   { add x2, x1, x2 }
          EmitI32($39400042);                   { ldrb w2, [x2] (set byte) }
          EmitI32($D28000E3);                   { mov x3, #7 }
          EmitI32($8A030000);                   { and x0, x0, x3 (bit index) }
          EmitI32($D2800023);                   { mov x3, #1 }
          EmitI32($9AC02063);                   { lsl x3, x3, x0 }
          EmitI32($EA03005F);                   { tst x2, x3 }
          EmitI32($9A9F07E0);                   { cset x0, ne }
          p2 := CodeLen; EmitI32($14000000);    { b done (patched) }
          Patch32(p1, $54000008 or ((((CodeLen - p1) div 4) and $7FFFF) shl 5));
          EmitI32($D2800000);                   { mov x0, #0 }
          Patch32(p2, $14000000 or (((CodeLen - p2) div 4) and $03FFFFFF));
        end
        else
          Error('target aarch64: binop operator not yet supported');
      end;

    IR_CALL:
      begin
        procIdx := IRA[node];
        if procIdx = -Ord(tkGetMem) then
        begin
          { GetMem / New / class instantiation. For a class: alloc, store the
            VMT pointer at offset 0, run the ctor, return Self in x0. AAPCS:
            push each arg to a 16-byte temp (Self deepest), pop into x0..x7. }
          classIdx := IRC[node];
          argNode := IRB[node];               { size arg }
          IREmitNodeAarch64(IRA[argNode]);    { size -> x0 }
          EmitHeapAllocLockedA64;             { x0 = payload pointer }
          if classIdx < REC_UCLASS_BASE then
            Exit;                             { plain GetMem: pointer in x0 }
          EmitLoadDataRefA64(9, UClsVMTOffset[classIdx - REC_UCLASS_BASE]); { x9 = VMT addr }
          EmitI32($F9000009);                 { str x9, [x0] (VMT pointer) }
          p1 := IRResolveCtorProc(node, classIdx);   { overload-resolved ctor }
          if p1 < 0 then
            Exit;                             { no ctor: instance pointer in x0 }
          EmitI32($F81F0FE0);                 { str x0, [sp,#-16]! (Self, deepest) }
          nArgs := 1;
          argNode := IRB[node];               { size arg }
          argNode := IRB[argNode];            { first explicit ctor arg }
          while argNode <> -1 do
          begin
            IREmitNodeAarch64(IRA[argNode]);
            EmitI32($F81F0FE0);               { str x0, [sp,#-16]! }
            Inc(nArgs);
            argNode := IRB[argNode];
          end;
          { -1 for nArgTotal: this loop pushes every argument unconditionally,
            so the -O3 last-argument collapse is NOT live here and the helper
            must not assume it is. }
          sz := EmitCallArgRegsA64(nArgs, -1, -1, -1);
          if sz = 0 then
          begin
            EmitI32($F81F0FE0);               { str x0, [sp,#-16]! (save Self) }
            EmitCallProc(p1);
            EmitI32($F84107E0);               { ldr x0, [sp], #16 (Self = result) }
          end
          else
          begin
            { THE ONE CALL KIND THAT DOES SOMETHING BETWEEN MARSHALLING AND THE
              CALL, and it cannot be the same something here. Saving Self with a
              push would move sp 16 bytes BELOW the outgoing argument block, and
              the callee reads argument 8 at [sp] on entry -- so it would read
              Self instead, silently, and only for calls with more than eight
              parameters. Measured: the ctor row of test_a64_stack_args printed
              1508537076 for 10936 while the other three kinds were already
              right. Self is arg0, its temp is still live until the add below,
              so reload it from there instead: arg0 sits at sz-16. }
            EmitCallProc(p1);
            EmitI32($F94003E0 or (((sz - 16) div 8) shl 10)); { ldr x0, [sp, #sz-16] }
            EmitI32($910003FF or (sz shl 10));  { add sp, sp, #sz (temps + block) }
          end;
          Exit;
        end;
        if procIdx = -Ord(tkFreeMem) then
        begin
          argNode := IRB[node];               { pointer arg }
          IREmitNodeAarch64(IRA[argNode]);    { p -> x0 }
          EmitHeapFreeLockedA64;
          Exit;
        end;
        if procIdx = -102 then
        begin
          { SetLength(arr, n) -> PXXDynSetLen(slotAddr, n, desc). SetLength on
            a managed AnsiString -> PXXStrSetLen(slotAddr, n). }
          argNode := IRB[node];               { arg1 = array/string lvalue }
          valNode := IRB[argNode];            { arg2 = new length }
          left := IRA[argNode];               { IR_LEA or IR_LOAD_SYM node }
          if (IRKind[left] = IR_LOAD_SYM) and
             (Syms[IRA[left]].TypeKind = tyAnsiString) then
          begin
            si := IRA[left];
            if (Syms[si].Kind = skParam) and Syms[si].IsRef then
            begin
              EmitLoadImmA64(9, Syms[si].Offset);
              EmitI32($8B0903A9);             { add x9, x29, x9 }
              EmitI32($F9400120);             { ldr x0, [x9] caller slot addr }
            end
            else
              EmitLoadVarAddrA64(si);         { x0 = slot address }
            EmitI32($F81F0FE0);               { str x0, [sp, #-16]! }
            IREmitNodeAarch64(IRA[valNode]);  { x0 = n }
            EmitI32($AA0003E1);               { mov x1, x0 (n) }
            EmitI32($F84107E0);               { ldr x0, [sp], #16 (slotAddr) }
            procIdx := FindProc('PXXStrSetLen');
            if procIdx < 0 then Error('compiler error: PXXStrSetLen not found');
            EmitCallProc(procIdx);
            Exit;
          end;
          if IRKind[left] <> IR_LEA then
            Error('target aarch64: SetLength expects an array variable');
          si := IRA[left];
          if not (Syms[si].IsArray and (Syms[si].ArrLen = -1)) then
            Error('target aarch64: SetLength only supports dynamic arrays yet');
          { x0 = slot address. For a by-ref (var/out) param EmitLoadVarAddrA64
            already yields &caller_slot, exactly what PXXDynSetLen needs to resize
            and publish the new handle back into the caller's slot. }
          EmitLoadVarAddrA64(si);             { x0 = slot address (&caller_slot if by-ref) }
          EmitI32($F81F0FE0);                 { str x0, [sp, #-16]! }
          IREmitNodeAarch64(IRA[valNode]);    { x0 = n }
          EmitI32($AA0003E1);                 { mov x1, x0 (n) }
          EmitI32($F84107E0);                 { ldr x0, [sp], #16 (slotAddr) }
          EmitLoadDataRefA64(2, GetOrAllocSymRTTI(si)); { x2 = desc }
          procIdx := FindProc('PXXDynSetLen');
          if procIdx < 0 then Error('compiler error: PXXDynSetLen not found');
          EmitCallProc(procIdx);
          Exit;
        end;
        if procIdx = -101 then
        begin
          { SetLength(s, n) on a frozen inline string: store n into the 8-byte
            length prefix at [buffer+0]. The buffer is the symbol slot for a
            local/global; for a string param the slot holds a pointer P to it.
            Mirrors x86-64 EmitStoreStrLen. }
          argNode := IRB[node];
          valNode := IRB[argNode];
          left := IRA[argNode];
          if not IRLeaOfFrozenVar(left) then
          begin
            { THE NON-SYMBOL SHAPES -- field, array element, `p^` deref -- arrive
              as an address node whose VALUE is the buffer; only the prefix
              WIDTH needs a source, and IRFrozenKindOfAddr answers it from the
              node. wasm32 has always done it this way and runs all three
              shapes today; the managed path does too via IR_SETLEN_STR.
              bug-a-setlength-is-refused-for-any-frozen-string-that-is-not-a-plain-symbol }
            if not IRNodeIsFrozenStrAddr(left) then
              Error('target aarch64: SetLength expects a string variable');
            IREmitNodeAarch64(left);             { x0 = buffer address }
            EmitI32($F81F0FE0);                  { str x0, [sp, #-16]! }
            IREmitNodeAarch64(IRA[valNode]);     { x0 = new length }
            EmitI32($F84107E1);                  { ldr x1, [sp], #16 (buffer addr) }
            EmitStoreStrLenA64(0, 1, IRFrozenKindOfAddr(left));
            Exit;
          end;
          si := IRA[left];
          EmitLoadVarAddrA64(si);              { x0 = buffer addr, or &slot for a BY-VALUE frozen-string param }
          { `not IsRef`, not `not IsArray`. EmitLoadVarAddrA64 ALREADY derefs a
            by-ref param (`ldr x0, [x9]`), so the extra load below is needed only
            when it did not — i.e. for a by-VALUE frozen-string param, whose slot
            holds the pointer P. With `not IsArray` the arm also fired for
            `var s: string[20]`, double-dereferencing: SIGSEGV, and it is the
            aarch64-only half of the same bug the four symtab.inc string helpers
            had. The condition is about what the HELPER just did, which is why
            phrasing it in terms of the symbol's shape was wrong twice over.

            abi-divergence: and that is also why it cannot call the oracle.
            ABIParamSlotHoldsValueAddr answers "does this param's slot hold the
            value's address?" — True for EVERY frozen-string param — but the
            helper one line up has already consumed that fact for the by-ref
            half. The oracle takes a symIdx and cannot see which emitter ran.
            Fixed and reviewed 2026-08-31,
            bug-a-aarch64-setlength-on-a-frozen-string-param-diverges-from-the-abi-oracle. }
          if (Syms[si].Kind = skParam) and TypeIsFrozenString(Syms[si].TypeKind) and
             not Syms[si].IsRef then
            EmitI32($F9400000);                { ldr x0, [x0] = P (by-value param slot holds the pointer) }
          EmitI32($F81F0FE0);                  { str x0, [sp, #-16]! (push buffer addr) }
          IREmitNodeAarch64(IRA[valNode]);     { x0 = new length }
          EmitI32($F84107E1);                  { ldr x1, [sp], #16 (buffer addr) }
          EmitStoreStrLenA64(0, 1, Syms[si].TypeKind);  { [x1] := x0, at the string's prefix width }
          Exit;
        end;
        if procIdx = -Ord(tkLength) then
        begin
          { Length(arr): IR_LEA auto-loaded the data pointer; count at [handle-8]. }
          argNode := IRB[node];
          valNode := IRA[argNode];
          if TypeIsFrozenString(IntToTypeKind(IRTk[valNode])) or
             ((IRKind[valNode] = IR_LEA) and
              TypeIsFrozenString(Syms[IRA[valNode]].TypeKind) and
              not Syms[IRA[valNode]].IsArray) or
             (((IRKind[valNode] = IR_LOAD_SYM) or (IRKind[valNode] = IR_LOAD_MEM)) and
              (IntToTypeKind(IRTk[valNode]) = tyPointer)) then
          begin
            { Frozen inline string: the length is the prefix at [buffer+0], read
              at the STRING'S OWN WIDTH. A frozen string reached through a
              pointer deref (`ps^`, `rec.pf^`) lowers to a bare pointer load
              whose value IS the buffer address; read the prefix there,
              mirroring x86-64's else catch-all.

              Reading this at a fixed 8 was the LAST thing wrong on aarch64
              under -dPXX_SHORTSTRING: every other row of
              test_shortstring_byte_prefix already matched FPC and `Length`
              answered 122511465736197 — 0x6F6C6C654805, which is the length
              byte 5 followed by the characters of 'hello'. The layout was
              right and only the reader was wide. }
            IREmitNodeAarch64(valNode);       { x0 = frozen buffer addr }
            { IRFrozenKindOfAddr and NOT IRStrTkOf: this arm deliberately
              accepts a POINTER-typed node (the `ps^` / `rec.pf^` deref shape in
              the guard above), and IRStrTkOf answers about the node's own kind
              first — for a tyPointer LEA it returns tyPointer and never
              consults the symbol. Measured: the guard matched with
              IRTk = 17 (tyPointer) on an IR_LEA whose symbol is the
              string[10], so the width came back 8 and Length answered
              0x6F6C6C654805. The address walker reads the SYMBOL, which is the
              only thing that knows the width here. }
            EmitLoadStrLenA64(0, 0, IRFrozenKindOfAddr(valNode));
            Exit;
          end;
          IREmitNodeAarch64(valNode);         { x0 = handle (or 0) }
          if (IRKind[valNode] = IR_INDEX) or (IRKind[valNode] = IR_FIELD) or
             ((IRKind[valNode] = IR_LEA) and (Syms[IRA[valNode]].Kind = skParam) and
              Syms[IRA[valNode]].IsRef and (Syms[IRA[valNode]].TypeKind = tyAnsiString) and
              not Syms[IRA[valNode]].IsArray) then
            EmitI32($F9400000);               { ldr x0, [x0] (deref slot to handle) }
          EmitI32($B4000040);                 { cbz x0, +8 (skip ldur) }
          EmitI32($F85F8000);                 { ldur x0, [x0, #-8] }
          Exit;
        end;
        if procIdx = -100 then
        begin
          { LoadFile(path, dst): read file into managed AnsiString dst. }
          argNode := IRB[node];
          left := IRA[argNode];               { path node }
          valNode := IRB[argNode];            { arg2 }
          right := IRA[valNode];              { dst node }
          if not ((IRKind[right] = IR_LOAD_SYM) and
                  (Syms[IRA[right]].TypeKind = tyAnsiString)) then
            Error('target aarch64: LoadFile expects a managed-string destination');
          si := IRA[right];
          IREmitNodeAarch64(left);             { x0 = path handle }
          procIdx := FindProc('PXXStrLoadFile');
          if procIdx < 0 then Error('compiler error: PXXStrLoadFile not found');
          EmitCallProc(procIdx);                    { x0 = new handle }
          EmitI32($F81F0FE0);                  { push new }
          EmitLoadVarA64(si);                  { x0 = old handle }
          EmitStrDecRefA64;
          EmitI32($F84107E0);                  { pop new }
          EmitStoreVarA64(si);
          Exit;
        end;
        if procIdx < 0 then
        begin
          specialId := -procIdx;
          if (specialId = Ord(tkOrd)) or (specialId = Ord(tkChr)) or
             (specialId = Ord(tkInteger_T)) or (specialId = Ord(tkLongWord_T)) or
             (specialId = Ord(tkChar_T)) or (specialId = Ord(tkBoolean_T)) or
             (specialId = Ord(tkString_T)) then
          begin
            { type-pun passthrough: evaluate the argument in place }
            argNode := IRB[node];
            IREmitNodeAarch64(IRA[argNode]);
            Exit;
          end;
          if specialId = Ord(tkArgCount) then
          begin
            EmitLoadGlobAddrA64(0, BSS_INITIAL_RSP);
            EmitI32($F9400000);                 { ldr x0, [x0] = initial sp }
            EmitI32($F9400000);                 { ldr x0, [x0] = argc }
            EmitI32($D1000400);                 { sub x0, x0, #1 }
            Exit;
          end
          else if specialId = Ord(tkArgStr) then
          begin
            argNode := IRB[node];
            if argNode = -1 then
              Error('target aarch64: ArgStr expects an index');
            IREmitNodeAarch64(IRA[argNode]);  { x0 = argv index }
            argNode := IRB[argNode];
            if argNode = -1 then
              Error('target aarch64: ParamStr expression must be assigned directly');
            valNode := IRA[argNode];
            { Managed-string dest (scalar `string` is tyAnsiString by default):
              build a heap AnsiString from argv[index] and publish it (release
              dst's old handle), mirroring the LoadFile path. The fixed/short
              inline-buffer path below is for a frozen string dest only. }
            if (IRKind[valNode] = IR_LOAD_SYM) and
               (Syms[IRA[valNode]].TypeKind = tyAnsiString) then
            begin
              si := IRA[valNode];
              EmitArgvToAnsiStringA64;          { x0 (index) -> x0 = new handle }
              EmitI32($F81F0FE0);               { str x0, [sp,#-16]! (push new) }
              EmitLoadVarA64(si);               { x0 = old handle }
              EmitStrDecRefA64;
              EmitI32($F84107E0);               { ldr x0, [sp],#16 (pop new) }
              EmitStoreVarA64(si);
              Exit;
            end;
            if IRKind[valNode] <> IR_LEA then
              Error('target aarch64: ArgStr expects a string variable');
            EmitLoadArgvPtrA64;               { x0 = src, nil when out of range }
            EmitI32($AA0003E5);               { mov x5, x0 (src) }
            EmitI32($AA0003E3);               { mov x3, x0 (scan) }
            EmitLoadImmA64(4, 0);             { x4 = len }
            { a nil src must not enter the loop -- the first ldrb would fault }
            p3 := CodeLen; EmitI32($B4000003); { cbz x3, done }
            p1 := CodeLen;
            EmitI32($39400066);               { ldrb w6, [x3] }
            p2 := CodeLen; EmitI32($34000006); { cbz w6, done }
            EmitI32($91000484);               { add x4, x4, #1 }
            EmitI32($91000463);               { add x3, x3, #1 }
            j := CodeLen; EmitI32($14000000); { b loop }
            Patch32(p2, $34000006 or (((CodeLen - p2) div 4) and $7FFFF) shl 5);
            Patch32(j, $14000000 or (((p1 - j) div 4) and $03FFFFFF));
            Patch32(p3, $B4000003 or (((CodeLen - p3) div 4) and $7FFFF) shl 5);
            { 255, not 256. FPC answers 255 for this program (ParamStr returns a
              ShortString) and so do x86-64, riscv32 and xtensa via
              FROZEN_CSTR_CAP; aarch64, arm32 and i386 each capped at 256 and
              were the only three that disagreed. Measured: Length(ParamStr(1))
              with a 300-byte argument printed 256 here, 255 on the other three. }
            EmitI32($F103FC9F);               { cmp x4, #FROZEN_CSTR_CAP }
            j := CodeLen; EmitI32($5400000D); { b.le cap_done }
            EmitLoadImmA64(4, FROZEN_CSTR_CAP);
            Patch32(j, $5400000D or (((CodeLen - j) div 4) and $7FFFF) shl 5);
            EmitLoadVarAddrA64(IRA[valNode]); { x0 = dst }
            EmitI32($F9000004);               { str x4, [x0] }
            EmitI32($B900041F);               { str wzr, [x0,#4] }
            EmitI32($91002006);               { add x6, x0, #8 }
            EmitA64CopyBytes(4, 5, 6);
            Exit;
          end;
          if specialId = 200 then
          begin
            { int(x): float/Variant -> integer }
            argNode := IRB[node];
            valNode := IRA[argNode];
            IREmitNodeAarch64(valNode); { result in x0 }
            if TypeIsFloat(IntToTypeKind(IRTk[valNode])) then
            begin
              EmitI32($9E670000);   { fmov d0, x0 }
              EmitI32($9EFA0000);   { fcvtzs x0, d0 }
            end
            else if IntToTypeKind(IRTk[valNode]) = tyVariant then
            begin
              { Variant: x0 is address of variant slot. }
              EmitI32($F9400001);   { ldr x1, [x0] (tag) }
              EmitI32($F100063F);   { cmp x1, #3 (VT_DOUBLE) }
              jnsOff := CodeLen;
              EmitI32($54000081);   { b.ne .not_double (patched) }
              EmitI32($F9400400);   { ldr x0, [x0, #8] (payload) }
              EmitI32($9E670000);   { fmov d0, x0 }
              EmitI32($9EFA0000);   { fcvtzs x0, d0 }
              jmpDone := CodeLen;
              EmitI32($14000000);   { b .done (patched) }
              { .not_double }
              Patch32(jnsOff, $54000081 or (((CodeLen - jnsOff) div 4) and $7FFFF) shl 5);
              EmitI32($F9400400);   { ldr x0, [x0, #8] (payload) }
              { .done }
              Patch32(jmpDone, $14000000 or (((CodeLen - jmpDone) div 4) and $03FFFFFF));
            end;
            Exit;
          end
          else if (specialId = 203) or (specialId = 204) or
                  (specialId = 205) or (specialId = 206) then
          begin
            { Float intrinsics: 203 Trunc, 204 Round, 205 Frac, 206 Int }
            argNode := IRB[node];
            valNode := IRA[argNode];
            IREmitNodeAarch64(valNode); { result in x0 }
            if TypeIsFloat(IntToTypeKind(IRTk[valNode])) then
            begin
              EmitI32($9E670000);   { fmov d0, x0 }
              if specialId = 203 then
              begin
                EmitI32($9E780000); { fcvtzs x0, d0 }
              end
              else if specialId = 204 then
              begin
                EmitI32($9E600000); { fcvtns x0, d0 }
              end
              else if specialId = 206 then
              begin
                { Int = the integral part, staying a double. fcvtzs/scvtf put a
                  64-bit INTEGER in the middle, so every |x| >= 2^63 saturated
                  to 9223372036854775808.0 and +Inf came back as that same
                  finite number (bug-a-int-of-a-large-double-saturates-to-32-bit-
                  on-i386-and-arm32 — its table stopped at 2^43, one range short
                  of aarch64's ceiling). frintz rounds toward zero in the float
                  domain: exact for every finite double, pass-through for
                  inf/NaN, signed zero for |x| < 1 (FPC prints -0 for Int(-0.5)). }
                EmitI32($1E65C000); { frintz d0, d0 }
                EmitI32($9E660000); { fmov x0, d0 }
              end
              else
              begin
                { 205 Frac = x - Int(x), both in the float domain (see 206). }
                EmitI32($1E65C001); { frintz d1, d0 }
                EmitI32($1E613800); { fsub d0, d0, d1 }
                EmitI32($9E660000); { fmov x0, d0 }
              end;
            end
            else
            begin
              { integer argument }
              if specialId = 205 then
              begin
                EmitLoadImmA64(0, 0); { Frac(int) = 0 }
              end
              else if specialId = 206 then
              begin
                { scvtf is SIGNED, so a QWord above 2^63 converted negative:
                  `(double)18446744073709551615ULL` was -1
                  (bug-c-int64-to-double-cast-truncates-on-32bit). aarch64 has
                  the unsigned form outright. A 32-bit unsigned source is already
                  zero-extended in x0, so scvtf is right for it. }
                if TypeIsInt128(IntToTypeKind(IRTk[valNode])) then
                  EmitCvtIntToF64A64(0, 0, IntToTypeKind(IRTk[valNode]))
                else if IntToTypeKind(IRTk[valNode]) = tyUInt64 then
                  EmitI32($9E630000)  { ucvtf d0, x0 }
                else
                  EmitI32($9E620000); { scvtf d0, x0 }
                EmitI32($9E660000); { fmov x0, d0 }
              end;
              { 203/204 Trunc/Round: x0 already holds it }
            end;
            Exit;
          end
          else if specialId = SPECIAL_IN then
          begin
            { x in [items]: constant single values or [lo..hi] ranges. }
            argNode := IRB[node];             { arg1 = test value }
            IREmitNodeAarch64(IRA[argNode]);  { x0 = test value }
            EmitI32($AA0003E1);               { mov x1, x0 }
            EmitLoadImmA64(4, 0);             { x4 = result accumulator }
            argNode := IRB[argNode];          { first set item }
            while argNode <> -1 do
            begin
              itemNode := IRA[argNode];
              if IRKind[itemNode] = IR_BLOCK then
              begin
                setLo := IRIVal[IRA[itemNode]];
                setHi := IRIVal[IRB[itemNode]];
                EmitLoadImmA64(2, setLo);
                EmitI32($EB02003F);           { cmp x1, x2 }
                p1 := CodeLen; EmitI32($5400000B); { b.lt skip }
                EmitLoadImmA64(2, setHi);
                EmitI32($EB02003F);           { cmp x1, x2 }
                p2 := CodeLen; EmitI32($5400000C); { b.gt skip }
                EmitLoadImmA64(4, 1);
                Patch32(p1, $5400000B or (((CodeLen - p1) div 4) and $7FFFF) shl 5);
                Patch32(p2, $5400000C or (((CodeLen - p2) div 4) and $7FFFF) shl 5);
              end
              else
              begin
                setLo := IRIVal[itemNode];
                EmitLoadImmA64(2, setLo);
                EmitI32($EB02003F);           { cmp x1, x2 }
                EmitSetccA64(Ord(tkEq));      { x0 = equal ? 1 : 0 }
                EmitI32($AA000084);           { orr x4, x4, x0 }
              end;
              argNode := IRB[argNode];
            end;
            EmitI32($AA0403E0);               { mov x0, x4 }
            Exit;
          end
          else if specialId = Ord(tkSysOpen) then
          begin
            { AArch64 has openat, not open: openat(AT_FDCWD, path, flags, 0). }
            argNode := IRB[node];
            valNode := IRA[argNode];
            if SysPathFrozenSym(argNode) >= 0 then
              EmitFrozenSysPathA64(SysPathFrozenSym(argNode))   { x0 = path }
            else
            begin
              if IntToTypeKind(IRTk[valNode]) <> tyAnsiString then
                Error('target aarch64: SysOpen expects a string path');
              IREmitNodeAarch64(valNode);      { x0 = path }
            end;
            EmitI32($F81F0FE0);                { push path }
            argNode := IRB[argNode];
            IREmitNodeAarch64(IRA[argNode]);   { x0 = flags }
            EmitI32($AA0003E2);                { mov x2, x0 }
            EmitI32($F84107E1);                { pop x1 path }
            EmitLoadImmA64(0, -100);           { AT_FDCWD }
            EmitLoadImmA64(3, 0);              { mode }
            EmitLoadImmA64(8, 56);             { __NR_openat }
            EmitSvcA64;                { svc #0 }
            Exit;
          end
          else if specialId = Ord(tkSysRead) then
          begin
            argNode := IRB[node];
            IREmitNodeAarch64(IRA[argNode]);   { fd }
            EmitI32($F81F0FE0);
            argNode := IRB[argNode];
            IREmitNodeAarch64(IRA[argNode]);   { buf }
            EmitI32($F81F0FE0);
            argNode := IRB[argNode];
            IREmitNodeAarch64(IRA[argNode]);   { count }
            EmitI32($AA0003E2);                { x2 = count }
            EmitI32($F84107E1);                { x1 = buf }
            EmitI32($F84107E0);                { x0 = fd }
            EmitLoadImmA64(8, 63);             { __NR_read }
            EmitSvcA64;
            Exit;
          end
          else if specialId = Ord(tkSyswrite) then
          begin
            argNode := IRB[node];
            IREmitNodeAarch64(IRA[argNode]);   { fd }
            EmitI32($F81F0FE0);
            argNode := IRB[argNode];
            IREmitNodeAarch64(IRA[argNode]);   { buf }
            EmitI32($F81F0FE0);
            argNode := IRB[argNode];
            IREmitNodeAarch64(IRA[argNode]);   { count }
            EmitI32($AA0003E2);                { x2 = count }
            EmitI32($F84107E1);                { x1 = buf }
            EmitI32($F84107E0);                { x0 = fd }
            EmitLoadImmA64(8, 64);             { __NR_write }
            EmitSvcA64;
            Exit;
          end
          else if specialId = Ord(tkSysClose) then
          begin
            argNode := IRB[node];
            IREmitNodeAarch64(IRA[argNode]);   { fd }
            EmitLoadImmA64(8, 57);             { __NR_close }
            EmitSvcA64;
            Exit;
          end
          else if specialId = Ord(tkSysFchmod) then
          begin
            argNode := IRB[node];
            IREmitNodeAarch64(IRA[argNode]);   { fd }
            EmitI32($F81F0FE0);
            argNode := IRB[argNode];
            IREmitNodeAarch64(IRA[argNode]);   { mode }
            EmitI32($AA0003E1);                { x1 = mode }
            EmitI32($F84107E0);                { x0 = fd }
            EmitLoadImmA64(8, 52);             { __NR_fchmod }
            EmitSvcA64;
            Exit;
          end
          else if specialId = 210 then
          begin
            { bare `Eof` (stdin) -> PXXStdinEof: Boolean (portable builtin,
              shares the peek byte with PXXReadLine). }
            procIdx := FindProc('PXXStdinEof');
            if procIdx < 0 then Error('compiler error: PXXStdinEof not found');
            EmitCallProc(procIdx);
            Exit;
          end
          else
            Error('target aarch64: builtin/special call not yet supported');
        end;
        { A bodied `cdecl` proc joins this path: it now has a genuine AAPCS64
          prologue (the ProcCdecl arm of EmitParamSpillsForTarget), so its
          direct call sites must marshal AAPCS too or the two disagree. Only the
          CALL INSTRUCTION differs -- an external goes through its GOT slot, a
          bodied proc through EmitCallProc. Sharing the marshalling rather than
          copying it is the whole point; the classification below is the proven
          one on this target.
          bug-a-the-cdecl-soundness-reject-still-has-its-argument-shaped-door-on-four-targets }
        if ProcExternal[procIdx] or CProcUsesCAbi(procIdx) then
        begin
          { External C call (AAPCS): integer/pointer args in x0..x7, FP args in
            v0..v7 (the two classes are allocated independently, mirroring the
            x86-64 SysV split), result in x0 / v0. The value model carries floats
            as double bits in a GPR, so a float arg is fmov'd into d[n] (single
            params then fcvt'd to s[n]); a single return is fcvt-widened back to
            double before bridging d0 -> x0. Args are pushed to 16-byte temp
            slots in order, then popped (reverse) into their target register; the
            per-arg register index is the count of preceding same-class params.
            The call goes through the external's GOT slot via EmitExternalCallA64. }
          argNode := IRB[node];
          nArgs := 0;
          cdeclDropA64 := 0;
          a64Pushed := 0;
          { every argument pure (no call, no store): a symbol argument can then
            be read at the end, straight into its register, as a constant is --
            nothing evaluated in between can change it.
            feature-aarch64-kernel-mode-codegen }
          a64AllPure := True;
          a64PureWalk := argNode;
          while (a64PureWalk <> -1) and a64AllPure do
          begin
            if not A64PureNode(IRA[a64PureWalk], 0) then a64AllPure := False;
            a64PureWalk := IRB[a64PureWalk];
          end;
          while argNode <> -1 do
          begin
            if Length(a64ArgDef) <= nArgs then
            begin
              SetLength(a64ArgDef, 2 * nArgs + 16);
              SetLength(a64ArgOff, 2 * nArgs + 16);
            end;
            a64ArgDef[nArgs] := -1;
            { An integer CONSTANT argument gets no temp: the register (or stack)
              half below materialises it in place. Only where the parameter is
              plainly integer-class (or the variadic tail, where an int constant
              is integer-class too), so the class walk cannot disagree. }
            if ((IRKind[IRA[argNode]] = IR_CONST_INT) or
                (a64AllPure and (IRKind[IRA[argNode]] = IR_LOAD_SYM) and
                 (IRA[IRA[argNode]] >= 0) and (IRA[IRA[argNode]] < SymCount) and
                 (not TypeIsFloat(Syms[IRA[IRA[argNode]]].TypeKind)) and
                 (Syms[IRA[IRA[argNode]]].TypeKind <> tyRecord) and
                 (not TypeIsInt128(Syms[IRA[IRA[argNode]]].TypeKind)))) and
               (not A64ArgIsI128(procIdx, nArgs, IRA[argNode])) and
               (not TypeIsFloat(IntToTypeKind(IRTk[IRA[argNode]]))) and
               ((nArgs >= Procs[procIdx].ParamCount) or
                ((not TypeIsFloat(Procs[procIdx].Params[nArgs].TypeKind)) and
                 (Procs[procIdx].Params[nArgs].TypeKind <> tyRecord) and
                 (Procs[procIdx].Params[nArgs].TypeKind <> tyExtended) and
                 (not TypeIsInt128(Procs[procIdx].Params[nArgs].TypeKind)))) then
              a64ArgDef[nArgs] := IRA[argNode]
            else if A64ArgIsI128(procIdx, nArgs, IRA[argNode]) then
            begin
              A64I128EmitValue(IRA[argNode]);    { x0:x1, widened to the parameter }
              A64I128Push;                       { the whole 16-byte temp }
              Inc(a64Pushed);
            end
            else
            begin
              IREmitNodeAarch64(IRA[argNode]);
              EmitI32($F81F0FE0);                { str x0, [sp, #-16]! (arg0 deepest) }
              Inc(a64Pushed);
            end;
            Inc(nArgs);
            argNode := IRB[argNode];
          end;
          { a pushed argument's temp: above every argument pushed after it }
          a64OffK := 0;
          for i := nArgs - 1 downto 0 do
            if a64ArgDef[i] < 0 then
            begin
              a64ArgOff[i] := a64OffK * 16;
              Inc(a64OffK);
            end;
          if (nArgs <> Procs[procIdx].ParamCount) and not ProcVariadic[procIdx] then
            Error('target aarch64: call to ' + Procs[procIdx].Name + ' passes ' + AIntToStr(nArgs)
                  + ' arguments, but it takes ' + AIntToStr(Procs[procIdx].ParamCount));
          { AAPCS64 placement, register and STACK halves, both from the shared
            oracle so the callee's prologue cannot disagree
            (EmitParamSpillsForTarget's ProcCdecl arm asks the same function).
            This arm used to REFUSE past eight of either bank, and the two
            refusals -- ParamCount > 8 and (lo > 8) or (hi > 8) -- are gone
            with it; a nine-int C function is ordinary code and lua's lcode.c
            has one.

            THE VARIADIC CALL TAKES THIS SAME PATH. It used to have an arm of
            its own that called EmitCallArgRegsA64 -- pxx's INTERNAL all-GP
            convention -- on the belief that AArch64-Linux passes the whole
            variadic tail in x0..x7. It does not: measured against the target's
            own glibc, a variadic double goes in the FP bank exactly as a named
            one does, and passing it in a GP register made `sprintf("%.2f",3.5)`
            print 0.00 AND shifted every argument after it. The only thing that
            differs is where each argument's CLASS comes from, which is now a
            vector built once, so there is one placement walk on this target
            rather than two rules that disagree past ParamCount.
            devdocs/dev/normalise-dont-special-case.md
            bug-a-aarch64-passes-a-variadic-float-in-an-fp-register-so-glibc-reads-zero

            The temps are read by OFFSET rather than popped, because the
            outgoing block has to be built while they are all still live: the
            same shape EmitCallArgRegsA64 uses for the internal convention,
            and for the same reason. Everything is dropped in one add after
            the call. Argument i's temp sits at sp + blk + (nArgs-1-i)*16
            once the block is reserved (arg0 was pushed deepest).
            bug-a-aarch64-has-no-stack-argument-passing-for-the-three-c-abi-call-kinds }
          { THE WIDE VECTOR, because an aggregate argument is not one slot. A
            by-value composite takes 1-2 X registers, 1-4 V registers as an HFA,
            or a POINTER to a caller copy over 16 bytes, and the argument temp
            holds its ADDRESS either way -- so the register half loads the
            bytes out of it and the stack half copies them. `argInd` marks the
            over-16 case, where the pointer IS the argument and today's
            one-word path is already right.
            bug-a-an-aggregate-argument-is-a-pointer-by-construction-on-aarch64 }
          A64CallVecCap(nArgs, argFpA64, argIndA64, argAggA64, argRegsA64, argSizeA64);
          A64BuildArgVecN(procIdx, 0, IRB[node], nArgs,
                          argFpA64, argIndA64, argAggA64, argRegsA64, argSizeA64);
          cdeclBlkA64 := ABIA64VecStackBytesN(argRegsA64, argSizeA64, argFpA64, nArgs);
          if cdeclBlkA64 + a64Pushed * 16 > 32760 then
            Error('target aarch64: cdecl call with ' + AIntToStr(nArgs) +
                  ' arguments needs a temp block past the 32760-byte reach of '
                  + 'a scaled LDR immediate');
          if cdeclBlkA64 > 0 then
            A64SpAdjust(True, cdeclBlkA64);               { sub sp, sp, #blk }
          { Stack half first: it only reads temps, so it cannot disturb an
            argument register that the register half has already loaded. }
          for i := 0 to nArgs - 1 do
          begin
            ABIA64VecWalkN(argRegsA64, argSizeA64, argFpA64, i, a64Fp, lo, hi);
            if hi >= 0 then
            begin
              if a64ArgDef[i] >= 0 then
              begin
                if a64Fp or argAggA64[i] or A64ArgIsQ(argFpA64[i], argAggA64[i], argSizeA64[i]) then
                  Error('compiler error: aarch64 deferred constant argument is not integer-class');
                if IRKind[a64ArgDef[i]] = IR_LOAD_SYM then
                begin
                  EmitLoadVarA64Dest(IRA[a64ArgDef[i]], 10);
                  EmitI32($F90003EA or ((hi div 8) shl 10));   { str x10, [sp, #off] }
                end
                else
                begin
                  EmitLoadImmA64(9, IRIVal[a64ArgDef[i]]);
                  EmitI32($F90003E9 or ((hi div 8) shl 10));   { str x9, [sp, #off] }
                end;
                Continue;
              end;
              sz := cdeclBlkA64 + a64ArgOff[i];
              A64ArgTempToX9(A64ArgPair[i], sz);   { x9 = the argument (its temp's address for an __int128) }
              if argAggA64[i] then
                A64EmitAggToStack(argSizeA64[i], hi)
              else if A64ArgIsQ(argFpA64[i], argAggA64[i], argSizeA64[i]) then
                A64EmitX9ToQStack(hi)
              else if a64Fp and (i < Procs[procIdx].ParamCount) and
                      (Procs[procIdx].Params[i].TypeKind = tySingle) then
                A64EmitSingleToStack(hi)
              else
                EmitI32($F90003E9 or ((hi div 8) shl 10));   { str x9, [sp, #off] }
            end;
          end;
          { Register half, high index first so x0 is written last. }
          for i := nArgs - 1 downto 0 do
          begin
            ABIA64VecWalkN(argRegsA64, argSizeA64, argFpA64, i, a64Fp, lo, hi);
            if hi >= 0 then Continue;
            if a64ArgDef[i] >= 0 then
            begin
              if a64Fp or argAggA64[i] or A64ArgIsQ(a64Fp, argAggA64[i], argSizeA64[i]) then
                Error('compiler error: aarch64 deferred constant argument is not integer-class');
              if IRKind[a64ArgDef[i]] = IR_LOAD_SYM then
                EmitLoadVarA64Dest(IRA[a64ArgDef[i]], lo)      { x[lo] = the symbol }
              else
                EmitLoadImmA64(lo, IRIVal[a64ArgDef[i]]);       { x[lo] = #k }
              Continue;
            end;
            sz := cdeclBlkA64 + a64ArgOff[i];
            { a plain integer argument straight into its register, not
              through x9 (ldr x9; mov x[lo], x9) }
            if (not A64ArgPair[i]) and (not argAggA64[i]) and
               (not a64Fp) and (not A64ArgIsQ(a64Fp, argAggA64[i], argSizeA64[i])) then
            begin
              EmitI32($F94003E0 or ((sz div 8) shl 10) or lo);   { ldr x[lo], [sp, #sz] }
              Continue;
            end;
            A64ArgTempToX9(A64ArgPair[i], sz);   { x9 = the argument (its temp's address for an __int128) }
            if argAggA64[i] then
            begin
              A64EmitAggLoadRegs(argRegsA64[i], lo, argSizeA64[i], a64Fp);
              Continue;
            end;
            if A64ArgIsQ(a64Fp, argAggA64[i], argSizeA64[i]) then
              A64EmitX9ToQ(lo)
            else if a64Fp then
            begin
              EmitI32($9E670120 + lo);           { fmov d[lo], x9 }
              { A single NARROWS only where a declared parameter says so; a
                variadic tail has no parameter and C promotes float to double
                there, so the tail is always a full d[n]. }
              if (i < Procs[procIdx].ParamCount) and
                 (Procs[procIdx].Params[i].TypeKind = tySingle) then
                EmitI32($1E624000 + (lo shl 5) + lo); { fcvt s[lo], d[lo] }
            end
            else
              EmitI32($AA0903E0 + lo);           { mov x[lo], x9 }
          end;
          cdeclDropA64 := cdeclBlkA64 + a64Pushed * 16;
          { AGGREGATE RESULT via the AAPCS indirect-result register x8, which the
            callee prologue reads whatever the convention. This arm never set it,
            and until the C-ABI gate flipped nothing returning a struct reached
            it -- crtl's `sin` is the first, its kernels returning a two-double
            crtl_dd by value, and `sin(2)` SEGFAULTED on all three of
            i386/arm32/aarch64 for the one cause.
            The destination is evaluated LAST, after the argument registers are
            loaded, which is why the GP bank is saved around it; on this arm
            the args are already in x0..x7 and v0..v7, so x9 (the marshalling
            scratch) and x8 are the only registers still free. (The sibling arm
            further down, which serves pxx's INTERNAL convention, evaluates the
            destination FIRST and pushes it, and therefore needs no save at
            all -- two spellings of one concept, and only this one pays.)
            bug-c-a-c-function-s-calling-convention-depends-on-the-target

            THE SAVE BELOW COVERS x0..x7 AND NOT v0..v7, AND THAT ASYMMETRY IS
            CORRECT -- it read as a gap for nineteen days because the sentence
            above describes IRC[node] as something it can never be. Settled
            2026-09-22 by reading the five sites that construct it: an
            ABIRetViaHiddenDestProc call's IRC is ALWAYS
            `IRAppend(IR_LEA, scratchSym, ...)` over a COMPILER-ALLOCATED
            scratch symbol (IRAppendCall inlines it; IRBuildHiddenDest returns
            it for the CALL_IND and VIRTUAL paths). It is never the user's
            destination expression -- `v[idx()] = mk(...)` returns into the
            scratch and the assignment is a separate copy afterwards -- so
            "a nested call inside it" is not a shape the IR can hold. An IR_LEA
            of a sym lowers here to integer address materialisation and touches
            no v register, which is why x0 (and x9) need saving and d0..d7 do
            not. Measured against an EXTERNAL of the reaching shape, not read:
            `extern struct D2 mk(double,double)` with `v[idx()]` as the
            destination emits this arm (differential on the stp: 1 with the
            call, 0 without, so it is REACHED and not merely present), the
            fmovs putting the arguments in d0/d1 sit just above the save
            window, and the window itself holds only ldr/add/mov -- the nested
            idx() call is hoisted well before them. A second destination shape
            (a float computation) emits the identical window. The 2026-09-03
            probe that filed the ticket used a BODIED C function, which takes
            the internal convention and never reaches this arm at all, so it
            established nothing about it either way.
            bug-a-aarch64-an-aggregate-result-s-destination-is-evaluated-with-the-fp-argument-bank-unsaved (rejected) }
          if ABIRetViaHiddenDestProc(procIdx) then
          begin
            EmitI32($A9BF07E0);              { stp x0, x1, [sp, #-16]! }
            EmitI32($A9BF0FE2);              { stp x2, x3, [sp, #-16]! }
            EmitI32($A9BF17E4);              { stp x4, x5, [sp, #-16]! }
            EmitI32($A9BF1FE6);              { stp x6, x7, [sp, #-16]! }
            IREmitNodeAarch64(IRC[node]);    { x0 = hidden destination }
            EmitI32($AA0003E8);              { mov x8, x0 }
            EmitI32($A8C11FE6);              { ldp x6, x7, [sp], #16 }
            EmitI32($A8C117E4);              { ldp x4, x5, [sp], #16 }
            EmitI32($A8C10FE2);              { ldp x2, x3, [sp], #16 }
            EmitI32($A8C107E0);              { ldp x0, x1, [sp], #16 }
          end;
          if ProcExternal[procIdx] then
            EmitExternalCallA64(RegisterExternal(procIdx))
          else
            EmitCallProc(procIdx);   { bodied cdecl proc: no GOT slot to go through }
          { The <= 8 path pops its temps and restores sp itself and returns 0;
            the stack-argument path reads them by OFFSET, because the outgoing
            block has to be built while they are all still live, and drops
            everything in one add here. }
          if cdeclDropA64 > 0 then
            A64SpAdjust(False, cdeclDropA64);              { add sp, sp, #drop }
          { AAPCS64 register-class record result (ABIA64RegRet): it came back
            in x0/x1 or v0..v3, not through x8. The destination is a
            compiler scratch (IR_LEA, see above), so evaluating it again has
            no effect but its address; the result registers are parked first. }
          if ABIRetViaHiddenDestProc(procIdx) and
             (ABIA64RegRet(procIdx, a64RetFp, a64RetTk) > 0) then
          begin
            { the d registers only when the result is in them: an ldp d
              zeroes the top half of its v register, which a kernel's
              integer-only code must not touch -- they are the interrupted
              program's (Rainyday: v0..v3 lost on /proc reads) }
            EmitI32($A9BF07E0);                  { stp x0, x1, [sp, #-16]! }
            if a64RetFp then
            begin
              EmitI32($ADBE07E0);                { stp q0, q1, [sp, #-64]! }
              EmitI32($AD010FE2);                { stp q2, q3, [sp, #32] }
            end;
            IREmitNodeAarch64(IRC[node]);        { x0 = destination }
            EmitI32($AA0003E9);                  { mov x9, x0 }
            if a64RetFp then
            begin
              EmitI32($AD410FE2);                { ldp q2, q3, [sp, #32] }
              EmitI32($ACC207E0);                { ldp q0, q1, [sp], #64 }
            end;
            EmitI32($A8C107E0);                  { ldp x0, x1, [sp], #16 }
            A64StoreRegRetToX9(procIdx);
          end
          else if ABIRetViaHiddenDestProc(procIdx) then
            { Through x8: the result is already at the destination, and the
              caller reads it from x0, which pxx's own callee sets to the
              destination -- AAPCS64 does not, and a clang callee left its
              first argument there (a 24-byte struct then copied from address
              70). x0 := the destination again. }
            IREmitNodeAarch64(IRC[node]);        { x0 = destination }
          if Procs[procIdx].RetType = tyExtended then
            A64EmitQ0ToX0
          else if TypeIsFloat(Procs[procIdx].RetType) then
          begin
            if Procs[procIdx].RetType = tySingle then
              EmitI32($1E22C000);                { fcvt d0, s0 (widen single result) }
            EmitI32($9E660000);                  { fmov x0, d0 (bridge to GPR bits) }
          end
          else
            EmitA64WidenSignedNarrowRet(Procs[procIdx].RetType);
          Exit;
        end;

        { Aggregate result: push the caller's hidden destination first (deepest
          temp) so arg evaluation can't disturb it; it is popped into x8 (the
          AAPCS indirect-result register) just before the call. }
        if ABIRetViaHiddenDestProc(procIdx) then
        begin
          IREmitNodeAarch64(IRC[node]);   { x0 = hidden destination }
          EmitI32($F81F0FE0);             { str x0, [sp, #-16]! }
        end;

        argNode := IRB[node];
        nArgs := 0;
        nArgTotal := ArgChainLenA64(argNode);
        while argNode <> -1 do
        begin
          { A frozen inline string (or a char) handed to a MANAGED string parameter has
            to become a heap handle first: the callee will treat the value as one and
            read its length at [handle-8]. Passing the raw buffer address instead made
            the callee read the 8 bytes BEFORE the buffer as a length -- a silent wrong
            answer at best, a segfault at worst (GetEnumValue's CompareText(sp^, name),
            where sp^ is an interned name in an RTTI blob). Literals already arrive
            converted from IRLowerCallArg and are tagged tyAnsiString, so they do not
            match here and cannot double-convert. Mirrors arm32/i386. }
          if (procIdx >= 0) and (nArgs < Procs[procIdx].ParamCount) and
             (Procs[procIdx].Params[nArgs].TypeKind = tyAnsiString) and
             (not Procs[procIdx].Params[nArgs].IsRef) and
             ((IntToTypeKind(IRTk[argNode]) = tyChar) or
              TypeIsFrozenString(IntToTypeKind(IRTk[argNode]))) then
            EmitAnsiStringFromNodeA64(IRA[argNode])
          else
            IREmitNodeAarch64(IRA[argNode]);
          if not (LastArgCollapseA64(nArgTotal) and (nArgs = nArgTotal - 1)) then
            EmitI32($F81F0FE0); { str x0, [sp, #-16]! (16-byte temp slot, arg0 deepest) }
          Inc(nArgs);
          argNode := IRB[argNode];
        end;
        { A variadic callee (e.g. lua's lua_pushfstring) legitimately receives
          more args than declared params. AAPCS-Linux passes variadic args in the
          same registers/stack as named ones, and the pxx value model carries
          every scalar (floats included) as bits in an x-register, so the generic
          push-all/pop-into-x[i] path below is already correct for them. Only the
          strict equality guard blocked it. }
        if (nArgs <> Procs[procIdx].ParamCount) and not ProcVariadic[procIdx] then
          Error('target aarch64: call argument count mismatch: ' + Procs[procIdx].Name);

        { AAPCS64: x0..x7 then an outgoing stack block, one helper for every
          call kind -- see EmitCallArgRegsA64. The hidden indirect-result
          pointer (x8) is the one extra temp, pushed before arg0 at the top of
          this case. }
        if ABIRetViaHiddenDestProc(procIdx) then
          sz := EmitCallArgRegsA64(nArgs, nArgTotal, 8, -1)
        else
          sz := EmitCallArgRegsA64(nArgs, nArgTotal, -1, -1);
        EmitCallProc(procIdx);
        if sz > 0 then
          EmitI32($910003FF or (sz shl 10));            { add sp, sp, #sz }
      end;

    IR_CALL_IND:
      begin
        procIdx := Integer(IRIVal[node]);                 { signature proc index }
        if CProcUsesCAbi(procIdx) then
        begin
          { AAPCS64 (cdecl) indirect call through a `cdecl` proc-type value — a
            dlsym'd C function. PASCAL-mode only: the C frontend marks every C
            fnptr signature ProcCdecl, but a pxx-COMPILED callee reached through
            one uses pxx's internal convention — C-mode indirect calls keep the
            internal path, or lua's dispatch and sqlite's VFS miscompile
            (tstate caught exactly that at b362). Mirrors the external-direct marshalling (int/ptr
            -> x0..x7, floats -> d0..d7, classes counted independently; single
            params narrowed, a single result widened; float result bridged back
            d0 -> x0 for the GPR value model), except the callee comes from a
            runtime value: pushed deepest, popped into x16, blr x16. Injected
            Self (i < IRC) and a variadic tail go in GP regs, mirroring the
            x86-64 cdecl shape (feature-cdecl-indirect-cross-targets). }
          { AN AGGREGATE RESULT NEEDS ITS HIDDEN DESTINATION, and this arm never
            set one up: x8 held whatever was already there and the callee's
            EmitAggregateDestStash prologue stored through it -- a SEGFAULT on
            any struct returned through a C function pointer, at ONE byte, not
            at some size boundary. x86-64's cdecl arm has carried exactly this
            since quickjs's JSValue ("without this the cdecl arm left r10
            garbage and every C intrinsic returning a struct through a fn-ptr
            table came back empty"), and riscv32 handles IRCallDest above the
            cdecl branch entirely. aarch64 and arm32 were the two arms that
            never got the sibling.

            x8 is pxx's INTERNAL destination register, deliberately, and not the
            external AAPCS64 indirect-result shape: the callee reached through a
            C function pointer is pxx-COMPILED, and its prologue has no idea how
            it was reached, so a different register here would be a second
            convention for one thing. True-AAPCS64 sret from an EXTERN (dlsym)
            target stays unmodelled -- the same caveat this arm already carries
            for its result.

            Pushed DEEPEST, below the callee word, and read back by OFFSET
            rather than popped: evaluating it late would clobber x0, which by
            then holds argument 0. That is the one thing x86-64 does differently,
            and only because rax is not an argument register there.
            bug-a-the-cdecl-indirect-call-arm-never-sets-up-the-hidden-aggregate-result-register-on-aarch64-and-arm32 }
          cdeclDestA64 := 0;
          if IRCallDest[node] >= 0 then
          begin
            IREmitNodeAarch64(IRCallDest[node]);     { x0 = hidden destination }
            EmitI32($F81F0FE0);                      { str x0, [sp, #-16]! (dest, deepest) }
            cdeclDestA64 := 16;
          end;
          IREmitNodeAarch64(IRA[node]);              { x0 = callee address }
          EmitI32($F81F0FE0);                        { str x0, [sp, #-16]! (callee) }
          argNode := IRB[node];
          nArgs := 0;
          while argNode <> -1 do
          begin
            if A64ArgIsI128(procIdx, nArgs - Integer(IRC[node]), IRA[argNode]) then
            begin
              A64I128EmitValue(IRA[argNode]);        { x0:x1, widened to the parameter }
              A64I128Push;
            end
            else
            begin
              IREmitNodeAarch64(IRA[argNode]);
              EmitI32($F81F0FE0);                    { str x0, [sp, #-16]! }
            end;
            Inc(nArgs);
            argNode := IRB[argNode];
          end;
          { AAPCS64 stack arguments, mirroring the DIRECT arm above. This used to
            refuse past eight; the refusal was the last of the four this ticket
            named and the only one left after the direct and variadic arms landed.

            The register walk this replaced was hand-rolled and register-only: it
            recomputed lo/hi with an inner j-loop per argument, which is an
            NGRN/NSRN walk with no NSAA. Growing an overflow area into it would
            have made a SECOND mechanism for one convention, so the walk moved
            into ABIA64CdeclArgSlot instead -- the same oracle the direct arm and
            the callee spill ask. Its `selfCount` argument exists for this call
            site: an injected Self shifts every parameter by one, and an index
            outside [0, ParamCount) is integer-class either way (below = Self,
            above = variadic tail).

            Temps are read by OFFSET rather than popped, because the outgoing
            block has to be built while they are all still live. Pushes go
            downward, and the callee was pushed FIRST, so once the block is
            reserved argument i sits at sp + blk + (nArgs-1-i)*16 and the callee
            at sp + blk + nArgs*16. Everything drops in one add after the call.
            bug-a-aarch64-has-no-stack-argument-passing-for-the-three-c-abi-call-kinds }
          { THE SAME WIDE VECTOR THE DIRECT ARM USES, and it is here for the
            reason the parent ticket names on x86-64 and i386: fixing the direct
            arm and not this one produces a gate that PASSES because the subject
            contains no call through a function pointer. Two arms, one
            description, one walk.
            bug-a-an-aggregate-argument-is-a-pointer-by-construction-on-aarch64 }
          A64CallVecCap(nArgs, argFpA64, argIndA64, argAggA64, argRegsA64, argSizeA64);
          A64BuildArgVecN(procIdx, Integer(IRC[node]), IRB[node], nArgs,
                          argFpA64, argIndA64, argAggA64, argRegsA64, argSizeA64);
          cdeclBlkA64 := ABIA64VecStackBytesN(argRegsA64, argSizeA64, argFpA64, nArgs);
          if cdeclBlkA64 + (nArgs + 1) * 16 + cdeclDestA64 > 32760 then
            Error('target aarch64: cdecl indirect call with ' + AIntToStr(nArgs) +
                  ' arguments needs a temp block past the 32760-byte reach of ' +
                  'a scaled LDR immediate');
          if cdeclBlkA64 > 0 then
            A64SpAdjust(True, cdeclBlkA64);               { sub sp, sp, #blk }
          { Stack half first: it only reads temps, so it cannot disturb an
            argument register the register half has already loaded. }
          for i := 0 to nArgs - 1 do
          begin
            ABIA64VecWalkN(argRegsA64, argSizeA64, argFpA64, i, a64Fp, lo, hi);
            if hi >= 0 then
            begin
              sz := cdeclBlkA64 + (nArgs - 1 - i) * 16;
              A64ArgTempToX9(A64ArgPair[i], sz);   { x9 = the argument (its temp's address for an __int128) }
              if argAggA64[i] then
                A64EmitAggToStack(argSizeA64[i], hi)
              else if a64Fp and (i - Integer(IRC[node]) >= 0) and
                      (i - Integer(IRC[node]) < Procs[procIdx].ParamCount) and
                      (Procs[procIdx].Params[i - Integer(IRC[node])].TypeKind = tySingle) then
                A64EmitSingleToStack(hi)
              else
                EmitI32($F90003E9 or ((hi div 8) shl 10));   { str x9, [sp, #off] }
            end;
          end;
          { Register half, high index first so x0 is written last. }
          for i := nArgs - 1 downto 0 do
          begin
            ABIA64VecWalkN(argRegsA64, argSizeA64, argFpA64, i, a64Fp, lo, hi);
            if hi >= 0 then Continue;
            sz := cdeclBlkA64 + (nArgs - 1 - i) * 16;
            { a plain integer argument straight into its register, not
              through x9 (ldr x9; mov x[lo], x9) }
            if (not A64ArgPair[i]) and (not argAggA64[i]) and
               (not a64Fp) and (not A64ArgIsQ(a64Fp, argAggA64[i], argSizeA64[i])) then
            begin
              EmitI32($F94003E0 or ((sz div 8) shl 10) or lo);   { ldr x[lo], [sp, #sz] }
              Continue;
            end;
            A64ArgTempToX9(A64ArgPair[i], sz);   { x9 = the argument (its temp's address for an __int128) }
            if argAggA64[i] then
            begin
              A64EmitAggLoadRegs(argRegsA64[i], lo, argSizeA64[i], a64Fp);
              Continue;
            end;
            if A64ArgIsQ(a64Fp, argAggA64[i], argSizeA64[i]) then
              A64EmitX9ToQ(lo)
            else if a64Fp then
            begin
              { by-REF float = pointer -> int bank; see the direct path above. }
              EmitI32($9E670120 + lo);                     { fmov d[lo], x9 }
              if (i - Integer(IRC[node]) >= 0) and
                 (i - Integer(IRC[node]) < Procs[procIdx].ParamCount) and
                 (Procs[procIdx].Params[i - Integer(IRC[node])].TypeKind = tySingle) then
                EmitI32($1E624000 + (lo shl 5) + lo);      { fcvt s[lo], d[lo] }
            end
            else
              EmitI32($AA0903E0 + lo);                     { mov x[lo], x9 }
          end;
          sz := cdeclBlkA64 + nArgs * 16;
          EmitI32($F94003F0 or ((sz div 8) shl 10));       { ldr x16, [sp, #sz] (callee) }
          { x8 last, after the argument registers are all loaded -- it is not one
            of them, but the load is by offset off a live block. }
          if cdeclDestA64 <> 0 then
          begin
            sz := cdeclBlkA64 + (nArgs + 1) * 16;
            EmitI32($F94003E8 or ((sz div 8) shl 10));     { ldr x8, [sp, #sz] (hidden dest) }
          end;
          EmitI32($D63F0200);                              { blr x16 }
          { A register-class record result (ABIA64RegRet): the destination is
            still parked in the deepest slot; store the registers there. }
          if (cdeclDestA64 <> 0) and (ABIA64RegRet(procIdx, a64RetFp, a64RetTk) > 0) then
          begin
            sz := cdeclBlkA64 + (nArgs + 1) * 16;
            EmitI32($F94003E9 or ((sz div 8) shl 10));     { ldr x9, [sp, #sz] (hidden dest) }
            A64StoreRegRetToX9(procIdx);
          end
          else if cdeclDestA64 <> 0 then
          begin
            { through x8: x0 := the destination (AAPCS64 does not return it) }
            sz := cdeclBlkA64 + (nArgs + 1) * 16;
            EmitI32($F94003E0 or ((sz div 8) shl 10));     { ldr x0, [sp, #sz] (hidden dest) }
          end;
          A64SpAdjust(False, cdeclBlkA64 + (nArgs + 1) * 16 + cdeclDestA64);   { add sp, sp, #drop }
          if Procs[procIdx].RetType = tyExtended then
            A64EmitQ0ToX0
          else if TypeIsFloat(Procs[procIdx].RetType) then
          begin
            if Procs[procIdx].RetType = tySingle then
              EmitI32($1E22C000);                    { fcvt d0, s0 (widen single) }
            EmitI32($9E660000);                      { fmov x0, d0 (bridge to GPR) }
          end
          else
            EmitA64WidenSignedNarrowRet(Procs[procIdx].RetType);
          Exit;
        end;
        { Indirect call through a proc-typed value. Push the callee address first
          (deepest temp slot) so arg evaluation can't disturb it, push args, pop
          args into x0..x7, pop the callee into x16, and `blr x16`. An
          aggregate / frozen-string result pushes its hidden caller-destination
          deeper still and pops it into x8 (the AAPCS indirect-result register)
          last, after the arg and callee pops. }
        if IRCallDest[node] >= 0 then
        begin
          IREmitNodeAarch64(IRCallDest[node]);       { x0 = hidden destination }
          EmitI32($F81F0FE0);                        { str x0, [sp, #-16]! (dest, deepest) }
        end;
        IREmitNodeAarch64(IRA[node]);                { x0 = callee address }
        EmitI32($F81F0FE0);                          { str x0, [sp, #-16]! (callee) }
        argNode := IRB[node];
        nArgs := 0;
        nArgTotal := ArgChainLenA64(argNode);
        while argNode <> -1 do
        begin
          IREmitNodeAarch64(IRA[argNode]);
          if not (LastArgCollapseA64(nArgTotal) and (nArgs = nArgTotal - 1)) then
            EmitI32($F81F0FE0);                      { str x0, [sp, #-16]! }
          Inc(nArgs);
          argNode := IRB[argNode];
        end;
        { The callee sits one temp below arg0 and the hidden destination one
          below that, which is exactly EmitCallArgRegsA64's xtra1/xtra2. }
        if IRCallDest[node] >= 0 then
          sz := EmitCallArgRegsA64(nArgs, nArgTotal, 16, 8)
        else
          sz := EmitCallArgRegsA64(nArgs, nArgTotal, 16, -1);
        EmitI32($D63F0200);                          { blr x16 }
        if sz > 0 then
          EmitI32($910003FF or (sz shl 10));         { add sp, sp, #sz }
      end;

    IR_VIRTUAL_CALL:
      begin
        { VMT dispatch. IRA=first arg, IRB=last arg, IRC=proc idx, IRIVal=slot.
          Push args to 16-byte temps (Self = param 0, deepest), pop into x0..x7,
          load the VMT pointer from [Self], call through [VMT + slot*8]. The data
          blob keeps 8-byte slots, so the scaled ldr reads the full address. }
        procIdx := IRC[node];
        j := Integer(IRIVal[node]);                  { VMT slot }
        if IRCallDest[node] >= 0 then
        begin
          { Aggregate / frozen-string result: hidden caller-destination pushed
            deepest, popped into x8 after the args (the pop can't disturb x0=Self,
            which the VMT load below needs). }
          IREmitNodeAarch64(IRCallDest[node]);       { x0 = hidden destination }
          EmitI32($F81F0FE0);                        { str x0, [sp, #-16]! (dest, deepest) }
        end;
        argNode := IRA[node];
        nArgs := 0;
        nArgTotal := ArgChainLenA64(argNode);
        while argNode <> -1 do
        begin
          IREmitNodeAarch64(IRA[argNode]);
          if not (LastArgCollapseA64(nArgTotal) and (nArgs = nArgTotal - 1)) then
            EmitI32($F81F0FE0);                      { str x0, [sp,#-16]! }
          Inc(nArgs);
          argNode := IRB[argNode];
        end;
        { The pops run high-index first, so x0 (Self) is restored LAST and the
          VMT load below still sees it. On the stack-arg path nothing is popped
          at all and x0 is loaded by offset, which is just as good -- and x9,
          the block-building scratch, is dead again before the VMT load. }
        if IRCallDest[node] >= 0 then
          sz := EmitCallArgRegsA64(nArgs, nArgTotal, 8, -1)
        else
          sz := EmitCallArgRegsA64(nArgs, nArgTotal, -1, -1);
        EmitI32($F9400009);                          { ldr x9, [x0] (VMT ptr) }
        EmitI32($F9400129 or (j shl 10));            { ldr x9, [x9, #slot*8] }
        EmitI32($D63F0120);                          { blr x9 }
        if sz > 0 then
          EmitI32($910003FF or (sz shl 10));         { add sp, sp, #sz }
      end;

    IR_COSWITCH:
      begin
        { __pxxcoswitch(pfrom, pto): pfrom -> x0, pto -> x1, bl CoSwitch. }
        argNode := IRA[node];                        { IR_ARG pfrom }
        IREmitNodeAarch64(IRA[argNode]);
        EmitI32($F81F0FE0);                          { str x0, [sp, #-16]! (push pfrom) }
        argNode := IRB[argNode];                     { IR_ARG pto }
        IREmitNodeAarch64(IRA[argNode]);
        EmitI32($AA0003E1);                          { mov x1, x0 (pto) }
        EmitI32($F84107E0);                          { ldr x0, [sp], #16 (pfrom) }
        { pxx internal ABI mirror: CoSwitch saves only the GPR callee-saved set
          per context — the other context owns d8..d13 while we are suspended.
          Save the pool to THIS frame's slots and restore on resume (execution
          continues right after the bl). No-op unless FxSaveOn (-O3). }
        FloatPoolSaveA64;
        IREmitCodeCall(CoSwitchAddr);                                          { bl CoSwitch }
        FloatPoolRestoreA64;
      end;

    IR_SET_SIGNAL:
      begin
        { SetSignalHandler(sig, handler): w0 = sig, x1 = handler -> sethook stub
          (stores the hook slot, falls through into the installer). }
        if NoSignals then
          Error('SetSignalHandler requires the signal runtime (built without it: --no-signals)');
        IREmitNodeAarch64(IRB[node]);                { x0 = handler address }
        EmitI32($F81F0FE0);                          { str x0, [sp, #-16]! }
        IREmitNodeAarch64(IRA[node]);                { x0 = signal number }
        EmitI32($F84107E1);                          { ldr x1, [sp], #16  (handler) }
        IREmitCodeCall(SigSetHookAddr);                                            { bl sethook }
      end;

    IR_LABELADDR:
      begin
        { &&label -> x0 = the label's runtime address. Same forward-fixup list
          as the branches; the patch loop recognises the placeholder by its
          top byte ($10), which no other fixup shape emits. }
        if LabelPositions[IRA[node]] <> -1 then
          EmitI32(EncodeAdrX0A64(LabelPositions[IRA[node]] - CodeLen))
        else
        begin
          if LabelFixupCount >= MAX_IR then Error('label fixup overflow');
          LabelFixupPos[LabelFixupCount] := CodeLen;
          LabelFixupTarget[LabelFixupCount] := IRA[node];
          Inc(LabelFixupCount);
          EmitI32($10000000);                        { adr x0, #0 (patched) }
        end;
      end;

    IR_PROCADDR:
      begin
        { @proc -> x0 = absolute code address, via a PC-relative load of an
          8-byte literal patched at finalize. }
        if ProcExternal[IRA[node]] then
        begin
          EmitExternalProcAddr(IRA[node]);           { x0 = resolved external fn ptr (GOT) }
          Exit;
        end;
        EmitI32($58000040);                          { ldr x0, [pc, #8] (literal below) }
        EmitI32($14000003);                          { b .+12 (skip 8-byte literal) }
        if ProcAddrFixCount >= MAX_CALLFIX then Error('proc addr fixup overflow');
        ProcAddrFix[ProcAddrFixCount].CodePos := CodeLen;
        ProcAddrFix[ProcAddrFixCount].ProcIdx := IRA[node];
        Inc(ProcAddrFixCount);
        EmitI32(0); EmitI32(0);                      { 8-byte literal (patched) }
      end;

    IR_CONST_STR:
      begin
        sVal := GetTokenStrFromRaw(IRA[node], IRB[node]);
        si := InternStr(sVal);
        EmitLoadDataRefA64(0, Strs[si].Offset);  { x0 = [len][data] struct addr }
      end;

    IR_CONST_DATA:
      { Absolute data address (sentinel-resolvable), see the x86-64 case. }
      EmitLoadDataRefA64(0, Integer(IRIVal[node]));

    IR_FIELD:
      begin
        IREmitNodeAarch64(IRA[node]);            { base address -> x0 }
        if Integer(IRIVal[node]) <> 0 then
        begin
          EmitLoadImmA64(9, IRIVal[node]);       { x9 = offset }
          EmitI32($8B090000);                    { add x0, x0, x9 }
        end;
      end;

    IR_INDEX:
      begin
        { base[index]: addr = base + (index - lo) * elemSize. For managed
          strings in write position, clone-if-shared before returning the byte
          address. Dynamic arrays use the handle loaded by IR_LEA. }
        left := IRA[node];
        IREmitNodeAarch64(left);                 { base -> x0 }
        if (InLValueWrite and (IRKind[left] = IR_LEA) and
            Syms[IRA[left]].IsArray and (Syms[IRA[left]].ArrLen = -1)) then
        begin
          { Indexing INTO a dynamic-array symbol during a write (`g[i] := x`,
            or the base level of a nested SetLength(a[i], n)): the write-mode
            IR_LEA branch (added for a SetLength target that IS the array
            symbol itself) leaves x0 one deref short of the data pointer --
            correct for THAT caller, but indexing always needs to read the
            array's own handle to use as a base; the real write happens at the
            computed element address further down. Deref once more (v1: no
            COW here either, matching the rest of this backend). }
          EmitI32($F9400000);                     { ldr x0, [x0] = data ptr }
        end
        else if IRIndexNeedsStrCOW(left, Integer(IRIVal[node])) then
        begin
          if InLValueWrite then
          begin
            procIdx := FindProc('PXXStrUnique');
            if procIdx < 0 then Error('compiler error: PXXStrUnique not found');
            EmitCallProc(procIdx);                    { x0 = unique handle }
          end
          else if (IRKind[left] = IR_LEA) and (Syms[IRA[left]].Kind = skParam) and
                  Syms[IRA[left]].IsRef then
            EmitI32($F9400000)                   { ldr x0, [x0] (&handle -> handle) }
          else if (IRKind[left] = IR_FIELD) or (IRKind[left] = IR_INDEX) then
            EmitI32($F9400000);                  { ldr x0, [x0] = handle }
        end;
        EmitI32($F81F0FE0);                      { str x0, [sp, #-16]! }
        { The INDEX expression is a READ even when the whole IR_INDEX is a write
          target (`b[Length(b)] := c`): left set, IR_LEA(b) inside the index
          kept the slot address and Length read garbage — the store landed
          wild. Same reset x86-64 has always done (b355). }
        savedLValueWrite := InLValueWrite;
        InLValueWrite := False;
        IREmitNodeAarch64(IRB[node]);            { index -> x0 }
        InLValueWrite := savedLValueWrite;
        if (Integer(IRC[node]) > 0) and (Integer(IRC[node]) <= 4095) then
          EmitI32($D1000000 or (LongWord(Integer(IRC[node])) shl 10))   { sub x0, x0, #lo }
        else if (Integer(IRC[node]) < 0) and (Integer(IRC[node]) >= -4095) then
          EmitI32($91000000 or (LongWord(-Integer(IRC[node])) shl 10))  { add x0, x0, #-lo }
        else if IRC[node] <> 0 then
        begin
          EmitLoadImmA64(9, IRC[node]);          { x9 = lo }
          EmitI32($CB090000);                    { sub x0, x0, x9 }
        end;
        if Integer(IRIVal[node]) <> 1 then
        begin
          { a power-of-two element size is a shift: lsl x0, x0, #k }
          a64IdxK := 0;
          while (a64IdxK < 31) and ((1 shl a64IdxK) < Integer(IRIVal[node])) do Inc(a64IdxK);
          if (Integer(IRIVal[node]) > 1) and ((1 shl a64IdxK) = Integer(IRIVal[node])) then
            EmitI32($D3400000 or (LongWord((64 - a64IdxK) and 63) shl 16) or (LongWord(63 - a64IdxK) shl 10))
          else
          begin
            EmitLoadImmA64(9, IRIVal[node]);     { x9 = elemSize }
            EmitI32($9B097C00);                  { mul x0, x0, x9 }
          end;
        end;
        EmitI32($F84107E1);                      { ldr x1, [sp], #16 (base) }
        EmitI32($8B010000);                      { add x0, x0, x1 }
      end;

    IR_LOAD_MEM:
      begin
        tk := IntToTypeKind(IRTk[node]);
        if tk = tySingle then
        begin
          IREmitNodeAarch64(IRA[node]); { address -> x0 }
          EmitI32($B9400000);  { ldr w0, [x0] }
          EmitI32($1E270000);  { fmov s0, w0 }
          EmitI32($1E22C000);  { fcvt d0, s0 }
          EmitI32($9E660000);  { fmov x0, d0 }
          Exit;
        end;
        if tk = tyExtended then
        begin
          { binary128 bytes narrowed to double bits (A64EmitQ2D) }
          IREmitNodeAarch64(IRA[node]); { address -> x0 }
          EmitI32($A9402C0A);  { ldp x10, x11, [x0] }
          A64EmitQ2D;
          EmitI32($AA0C03E0);  { mov x0, x12 }
          Exit;
        end;
        if tk = tyDouble then
        begin
          IREmitNodeAarch64(IRA[node]); { address -> x0 }
          EmitI32($F9400000);  { ldr x0, [x0] }
          Exit;
        end;
        
        IREmitNodeAarch64(IRA[node]); { address -> x0 }
        if (tk = tyString) or (tk = tyFixedString) or (tk = tyShortString) then
        begin
          { A frozen/inline-string value IS its buffer address. Deref'ing a
            pointer-to-frozen-string (e.g. typinfo NamePtr^) yields that address
            — a pointer-width load, not a TypeSlotSize(tyString)=8 load (which would
            be wrong on 32-bit). bug-cross-gate-masked-failures. }
          EmitI32($F9400000);          { ldr x0, [x0] (pointer width) }
          Exit;
        end;
        if not (KindIsWord(tk) or (tk = tyBoolean) or (tk = tyPointer) or
                (tk = tyChar) or (tk = tyUnknown) or
                (tk = tyAnsiString) or (tk = tyClass) or (tk = tyRecord)) then
          Error('target aarch64: load through pointer of this type not yet supported');
        { A small (<=8-byte) by-value record argument loads its packed bytes into
          x0 (TypeSlotSize(tyRecord)=8 -> the sz=8 ldr below), mirroring x86-64 — lets
          a record temporary cross as a by-value arg (bug-aarch64-arm32-record-
          temp-byvalue-arg). }
        sz := TypeSlotSize(tk);
        sgn := TypeSigned(tk);
        if sz = 1 then
        begin
          if sgn then EmitI32($39800000) else EmitI32($39400000); { ldrsb x0 (64-bit sign-ext) / ldrb w0, [x0] }
        end
        else if sz = 2 then
        begin
          if sgn then EmitI32($79800000) else EmitI32($79400000); { ldrsh x0 (64-bit sign-ext) / ldrh }
        end
        else if sz = 4 then
        begin
          if sgn then EmitI32($B9800000) else EmitI32($B9400000); { ldrsw/ldr w0 }
        end
        else
          EmitI32($F9400000); { ldr x0, [x0] }
      end;

    IR_STORE_DYN:
      begin
        { ARC-correct whole dyn-array store into a slot ADDRESS (record/class
          field or nested sub-array). Was x86-64 ONLY — `defs.inc` said so
          outright, and every other backend took the bare IR_STORE_MEM handle
          share instead, which does not retain.

          That is not a missing optimisation, it is a use-after-free waiting for
          a second owner to go away. Minimal repro, correct natively and a
          SIGSEGV on arm32/aarch64 (silent death on riscv32, and i386 refused to
          compile it at all):

              var m: array of array of Integer; r: array of Integer;
              SetLength(r, 3); r[0] := 7;
              SetLength(m, 2);
              m[0] := r;              { shares r's block WITHOUT retaining }
              SetLength(m, 3, 5);     { releases row 0 -> frees r's block }

          It is also what blocks the scope-exit release on these backends
          (bug-a-no-dyn-array-scope-exit-release-on-four-backends): releasing a
          local is only safe once every store that publishes a handle retains.

          Mirrors this backend's own IR_STORE_SYM dyn-array arm: retain the new
          handle (unless it is a fresh user-function result already carrying the
          +1), publish it into the slot, then element-aware release the old one
          through the node-derived descriptor. }
        IREmitNodeAarch64(IRB[node]);         { x0 = new handle }
        if not IRNodeOwnsFreshCallResult(IRB[node]) then
        begin
          EmitI32($F81F0FE0);                 { str x0, [sp,#-16]! }
          procIdx := FindProc('PXXDynArrayIncRef');
          if procIdx < 0 then Error('compiler error: PXXDynArrayIncRef not found');
          EmitCallProc(procIdx);
          EmitI32($F84107E0);                 { ldr x0, [sp], #16 }
        end;
        EmitI32($F81F0FE0);                   { str x0, [sp,#-16]! (push new) }
        IREmitNodeAarch64(IRA[node]);         { x0 = slot address }
        EmitI32($AA0003E1);                   { mov x1, x0 }
        EmitI32($F9400020);                   { ldr x0, [x1] = old handle }
        EmitI32($F94003E2);                   { ldr x2, [sp] = new }
        EmitI32($F9000022);                   { str x2, [x1] — publish new }
        EmitLoadDataRefA64(1, GetOrAllocNodeDynDesc(node));  { x1 = desc }
        procIdx := FindProc('PXXDynArrayRelease');
        if procIdx < 0 then Error('compiler error: PXXDynArrayRelease not found');
        EmitCallProc(procIdx);                { release(old, desc) — nil-safe }
        EmitI32($F84107E0);                   { ldr x0, [sp], #16 (new = value) }
      end;

    IR_STORE_MEM:
      begin
        tk := IntToTypeKind(IRTk[node]);
        if TypeIsFrozenString(tk) then
        begin
          { Frozen inline-string store through a pointer (PString(p)^ := s): copy
            the length prefix, then the `length` chars. Mirrors i386.

            The GUARD is TypeIsFrozenString and not `tk = tyString`, because a
            tyShortString destination is a frozen string too and would
            otherwise fall past this arm into the scalar store below — which
            drops the source ADDRESS into the slot rather than copying it.
            Widening the guard is a no-op for the kinds that reached here
            before, since tyString satisfies it. }
          valNode := IRB[node];
          memFrozenTkA64 := IRFrozenKindOfAddr(IRA[node]);
          srcFrozenTkA64 := IRStrTkOf(valNode);
          IREmitNodeAarch64(valNode);              { x0 = source string addr }
          EmitI32($F81F0FE0);                      { str x0, [sp,#-16]! (push src) }
          savedLValueWrite := InLValueWrite;
          InLValueWrite := True;
          IREmitNodeAarch64(IRA[node]);            { x0 = dest addr }
          InLValueWrite := savedLValueWrite;
          EmitI32($AA0003E6);                      { mov x6, x0 (dst) }
          EmitI32($F84107E5);                      { ldr x5, [sp],#16 (src) }
          if IntToTypeKind(IRTk[valNode]) = tyChar then
          begin
            { x5 = char ordinal -> [len=1][char]. The same sequence the
              IR_STORE_SYM arm above emits for `s := c`; x6/x5 already hold
              dest/char here. }
            EmitLoadImmA64(9, 1);
            EmitStoreStrLenA64(9, 6, memFrozenTkA64);
            EmitStoreCharAtStrDataA64(5, 6, memFrozenTkA64);
            Exit;
          end;
          if IntToTypeKind(IRTk[valNode]) = tyAnsiString then
          begin
            { Managed source -> frozen dest (r.s := managedStr): x5 = handle
              (char pointer), length at [x5,#-8]; nil handle -> empty. }
            pNilPos := CodeLen;
            EmitI32($B4000005);                    { cbz x5, empty (patched) }
            EmitI32($F85F80A9);                    { ldur x9, [x5,#-8] (len) }
            EmitClampLenToStrCapA64(9, Integer(IRIVal[node]));
            EmitStoreStrLenA64(9, 6, memFrozenTkA64);
            EmitI32($AA0903E4);                    { mov x4, x9 (count) }
            EmitLeaStrDataA64(6, 6, memFrozenTkA64);
            EmitA64CopyBytes(4, 5, 6);
            pDonePos := CodeLen;
            EmitI32($14000000);                    { b done (patched) }
            Patch32(pNilPos, $B4000005 or ((((CodeLen - pNilPos) div 4) and $7FFFF) shl 5));
            EmitStoreStrLenA64(31, 6, memFrozenTkA64);  { empty: len := 0 }
            Patch32(pDonePos, $14000000 or (((CodeLen - pDonePos) div 4) and $3FFFFFF));
            Exit;
          end;
          EmitLoadStrLenA64(9, 5, srcFrozenTkA64);
          EmitClampLenToStrCapA64(9, Integer(IRIVal[node])); { truncate to string[N] capacity }
          EmitStoreStrLenA64(9, 6, memFrozenTkA64);
          EmitI32($AA0903E4);                      { mov x4, x9 (count) }
          EmitLeaStrDataA64(5, 5, srcFrozenTkA64);  { src chars }
          EmitLeaStrDataA64(6, 6, memFrozenTkA64);  { dst chars }
          EmitA64CopyBytes(4, 5, 6);
          Exit;
        end;
        if tk = tyAnsiString then
        begin
          { Managed-string store through an address (field/slot): publish new,
            release old. }
          valNode := IRB[node];
          EmitAnsiStringFromNodeA64(valNode);   { x0 = new (retained) }
          EmitI32($F81F0FE0);                   { str x0, [sp, #-16]! (new) }
          savedLValueWrite := InLValueWrite;
          InLValueWrite := True;
          IREmitNodeAarch64(IRA[node]);         { x0 = slot address }
          InLValueWrite := savedLValueWrite;
          EmitI32($AA0003E1);                   { mov x1, x0 }
          EmitI32($F9400020);                   { ldr x0, [x1] old }
          EmitI32($F94003E2);                   { ldr x2, [sp] new }
          EmitI32($F9000022);                   { str x2, [x1] }
          EmitStrDecRefA64;                     { release old }
          EmitI32($910043FF);                   { add sp, sp, #16 }
          Exit;
        end;
        if tk = tySingle then
        begin
          A64I128OperandAsDouble(IRB[node]); { value -> x0 (an __int128 as double bits) }
          EmitI32($F81F0FE0);           { str x0, [sp, #-16]! }
          savedLValueWrite := InLValueWrite;
          InLValueWrite := True;
          IREmitNodeAarch64(IRA[node]); { address -> x0 }
          InLValueWrite := savedLValueWrite;
          EmitI32($F84107E1);           { ldr x1, [sp], #16 (value) }
          { An integer value into a Single slot must be int->double converted
            (scvtf) first; a float value is already double bits (fmov). Then
            narrow to single. Without the int case, `s.a := 10` reinterpreted the
            int as double bits -> ~0 (bug-single-field-element-in-aggregate). }
          if TypeIsFloat(IntToTypeKind(IRTk[IRB[node]])) or TypeIsInt128(IntToTypeKind(IRTk[IRB[node]])) then
            EmitI32($9E670020)          { fmov d0, x1 }
          else
            EmitCvtIntToF64A64(0, 1, IntToTypeKind(IRTk[IRB[node]])); { s/ucvtf d0, x1 }
          EmitI32($1E624000);           { fcvt s0, d0 }
          EmitI32($1E260001);           { fmov w1, s0 }
          EmitI32($B9000001);           { str w1, [x0] }
          Exit;
        end;
        if (tk = tyDouble) or (tk = tyExtended) then
        begin
          A64I128OperandAsDouble(IRB[node]); { value -> x0 (an __int128 as double bits) }
          EmitI32($F81F0FE0);           { str x0, [sp, #-16]! }
          savedLValueWrite := InLValueWrite;
          InLValueWrite := True;
          IREmitNodeAarch64(IRA[node]); { address -> x0 }
          InLValueWrite := savedLValueWrite;
          EmitI32($F84107E1);           { ldr x1, [sp], #16 (value) }
          { An integer value into a Double slot must be int->double converted
            (scvtf); a float value is already double bits. `d.a := 10` otherwise
            stored the raw integer (bug-single-field-element-in-aggregate). }
          if not TypeIsFloat(IntToTypeKind(IRTk[IRB[node]])) and
             not TypeIsInt128(IntToTypeKind(IRTk[IRB[node]])) then
          begin
            EmitCvtIntToF64A64(0, 1, IntToTypeKind(IRTk[IRB[node]])); { s/ucvtf d0, x1 }
            EmitI32($9E660001);         { fmov x1, d0 }
          end;
          if tk = tyExtended then
          begin
            { binary128 bytes (A64EmitD2Q) }
            EmitI32($AA0103EC);         { mov x12, x1 }
            A64EmitD2Q;
            EmitI32($A9002C0A);         { stp x10, x11, [x0] }
          end
          else
            EmitI32($F9000001);         { str x1, [x0] }
          Exit;
        end;
        if not (KindIsWord(tk) or (tk = tyBoolean) or (tk = tyPointer) or
                (tk = tyChar) or (tk = tyClass) or (tk = tyUnknown)) then
          Error('target aarch64: store through pointer of this type not yet supported');
        IREmitNodeAarch64(IRB[node]); { value -> x0 }
        EmitI32($F81F0FE0);           { str x0, [sp, #-16]! }
        savedLValueWrite := InLValueWrite;
        InLValueWrite := True;
        IREmitNodeAarch64(IRA[node]); { address -> x0 }
        InLValueWrite := savedLValueWrite;
        EmitI32($F84107E1);           { ldr x1, [sp], #16 (value) }
        { C double->int: a float RHS (bits in x1) into an integer field/element
          truncates (fcvtzs). Mirrors IR_STORE_SYM. }
        if CProgramMode and TypeIsFloat(IntToTypeKind(IRTk[IRB[node]])) then
        begin
          EmitI32($9E670020);         { fmov d0, x1 }
          EmitI32($9E780001);         { fcvtzs x1, d0 }
        end;
        sz := TypeSlotSize(tk);
        if sz = 1 then EmitI32($39000001)      { strb w1, [x0] }
        else if sz = 2 then EmitI32($79000001) { strh w1, [x0] }
        else if sz = 4 then EmitI32($B9000001) { str w1, [x0] }
        else EmitI32($F9000001);               { str x1, [x0] }
      end;

    IR_COPY_REC:
      begin
        { PXXMemMove(dest, src, count). }
        IREmitNodeAarch64(IRB[node]);          { x0 = src }
        EmitI32($F81F0FE0);                    { str x0, [sp, #-16]! }
        IREmitNodeAarch64(IRA[node]);          { x0 = dest }
        EmitI32($F84107E1);                    { ldr x1, [sp], #16 (src) }
        EmitLoadImmA64(2, IRIVal[node]);       { x2 = count }
        procIdx := FindProc('PXXMemMove');
        if procIdx < 0 then Error('compiler error: PXXMemMove not found');
        EmitCallProc(procIdx);
      end;

    IR_COPY_REC_MANAGED:
      begin
        { ARC record copy: retain src, release dest, then move. }
        IREmitNodeAarch64(IRB[node]);          { x0 = src }
        EmitI32($F81F0FE0);                    { str x0, [sp,#-16]! (src @ [sp+16]) }
        IREmitNodeAarch64(IRA[node]);          { x0 = dest }
        EmitI32($F81F0FE0);                    { str x0, [sp,#-16]! (dest @ [sp]) }
        { COM interface members: their own pass, source first (see the x86-64
          arm). bug-a-a-record-copy-does-not-retain-an-interface-field }
        if RecordHasComIntfFields(IRC[node]) then
        begin
          procIdx := FindProc('PXXRecordRetainIntf');
          if procIdx >= 0 then
          begin
            EmitI32($F9400BE0);                { ldr x0, [sp,#16] (src) }
            EmitLoadDataRefA64(1, -(RECORD_RTTI_DATAREF_BASE + (IRC[node] - REC_UCLASS_BASE)));
            EmitCallProc(procIdx);
          end;
          procIdx := FindProc('PXXRecordReleaseIntf');
          if procIdx >= 0 then
          begin
            EmitI32($F94003E0);                { ldr x0, [sp] (dest) }
            EmitLoadDataRefA64(1, -(RECORD_RTTI_DATAREF_BASE + (IRC[node] - REC_UCLASS_BASE)));
            EmitCallProc(procIdx);
          end;
        end;
        procIdx := FindProc('PXXRecordRetain');
        if procIdx < 0 then Error('compiler error: PXXRecordRetain not found');
        EmitI32($F9400BE0);                    { ldr x0, [sp,#16] (src) }
        EmitLoadDataRefA64(1, -(RECORD_RTTI_DATAREF_BASE + (IRC[node] - REC_UCLASS_BASE)));
        EmitCallProc(procIdx);
        procIdx := FindProc('PXXRecordRelease');
        if procIdx < 0 then Error('compiler error: PXXRecordRelease not found');
        EmitI32($F94003E0);                    { ldr x0, [sp] (dest) }
        EmitLoadDataRefA64(1, -(RECORD_RTTI_DATAREF_BASE + (IRC[node] - REC_UCLASS_BASE)));
        EmitCallProc(procIdx);
        procIdx := FindProc('PXXMemMove');
        if procIdx < 0 then Error('compiler error: PXXMemMove not found');
        EmitI32($F94003E0);                    { ldr x0, [sp] (dest) }
        EmitI32($F9400BE1);                    { ldr x1, [sp,#16] (src) }
        EmitLoadImmA64(2, IRIVal[node]);       { x2 = count }
        EmitCallProc(procIdx);
        EmitI32($910083FF);                    { add sp, sp, #32 }
      end;

    IR_DEFAULT_MEM:
      begin
        IREmitNodeAarch64(IRA[node]);          { x0 = dest }
        if (IRC[node] >= 0) and RecordHasManagedFields(IRC[node]) then
        begin
          EmitI32($F81F0FE0);                  { str x0, [sp,#-16]! (dest) }
          procIdx := FindProc('PXXRecordRelease');
          if procIdx < 0 then Error('compiler error: PXXRecordRelease not found');
          EmitI32($F94003E0);                  { ldr x0, [sp] (dest) }
          EmitLoadDataRefA64(1, -(RECORD_RTTI_DATAREF_BASE + (IRC[node] - REC_UCLASS_BASE)));
          EmitCallProc(procIdx);
          procIdx := FindHeapHelperOrRefuse('PXXMemZero', 'aarch64');
          EmitI32($F94003E0);                  { ldr x0, [sp] (dest) }
          EmitLoadImmA64(1, IRIVal[node]);     { x1 = count }
          EmitCallProc(procIdx);
          EmitI32($910043FF);                  { add sp, sp, #16 }
        end
        else
        begin
          { INLINE, as x86-64 and i386 do (rep stosb), not a PXXMemZero call:
            nothing pulls builtinheap for the demand, which is found here at
            codegen with no token behind it. A runtime set literal `[1, v]` on
            a program with no other heap need refused with `PXXMemZero not
            found` from 523833fde3 (test_set_runtime, T's standing set).
            x0 = dest, x1 = count; both are dead afterwards, as they are after
            the call this replaces. }
          EmitLoadImmA64(1, IRIVal[node]);     { x1 = count }
          EmitI32($B4000081);                  { cbz x1, .end (+16) }
          EmitI32($3800141F);                  { .loop: strb wzr, [x0], #1 }
          EmitI32($F1000421);                  { subs x1, x1, #1 }
          EmitI32($54FFFFC1);                  { b.ne .loop }
        end;
      end;

    IR_CLASSREF:
      EmitLoadDataRefA64(0, -(CLASSREF_DATAREF_BASE + IRA[node])); { x0 = class RTTI blob addr }

    IR_VMTADDR:
      EmitLoadDataRefA64(0, UClsVMTOffset[IRA[node]]); { x0 = class VMT addr (is/as identity) }

    IR_SET_LIT:
      EmitLoadDataRefA64(0, IRIVal[node]);   { x0 = set-literal blob addr }

    IR_SET_COPY:
      begin
        { Copy 32-byte set from src (IRB) to dest (IRA). }
        IREmitNodeAarch64(IRB[node]);            { x0 = source addr }
        EmitI32($F81F0FE0);                      { str x0, [sp,#-16]! }
        IREmitNodeAarch64(IRA[node]);            { x0 = dest addr }
        EmitI32($AA0003E6);                      { mov x6, x0 (dst) }
        EmitI32($F84107E5);                      { ldr x5, [sp],#16 (src) }
        EmitI32($D2800404);                      { mov x4, #32 }
        EmitA64CopyBytes(4, 5, 6);
      end;

    IR_SET_BINOP:
      begin
        { Set +/-/* over 4 qwords into the BSS scratch (IRIVal). }
        IREmitNodeAarch64(IRA[node]);            { x0 = lhs addr }
        EmitI32($F81F0FE0);                      { str x0, [sp,#-16]! }
        IREmitNodeAarch64(IRB[node]);            { x0 = rhs addr }
        EmitI32($AA0003E2);                      { mov x2, x0 (rhs) }
        EmitI32($F84107E1);                      { ldr x1, [sp],#16 (lhs) }
        EmitLoadGlobAddrA64(3, IRIVal[node]);
        for i := 0 to 3 do
        begin
          EmitI32($F9400024 or (i * 1024));      { ldr x4, [x1, #i*8] }
          EmitI32($F9400045 or (i * 1024));      { ldr x5, [x2, #i*8] }
          if IntToTokenKind(IRC[node]) = tkPlus then EmitI32($AA050084)   { orr x4,x4,x5 }
          else if IntToTokenKind(IRC[node]) = tkStar then EmitI32($8A050084) { and x4,x4,x5 }
          else if IntToTokenKind(IRC[node]) = tkMinus then EmitI32($8A250084) { bic x4,x4,x5 }
          else if IntToTokenKind(IRC[node]) = tkSymDiff then EmitI32($CA050084); { eor x4,x4,x5 (`><`) }
          EmitI32($F9000064 or (i * 1024));      { str x4, [x3, #i*8] }
        end;
        EmitI32($AA0303E0);                      { mov x0, x3 (result addr) }
      end;

    IR_SET_CMP:
      begin
        { Compare two 32-byte sets (4 qwords). x7 = differences, x9 = subset
          violations. }
        IREmitNodeAarch64(IRA[node]);            { x0 = lhs addr }
        EmitI32($F81F0FE0);                      { str x0, [sp,#-16]! }
        IREmitNodeAarch64(IRB[node]);            { x0 = rhs addr }
        EmitI32($AA0003E2);                      { mov x2, x0 (rhs) }
        EmitI32($F84107E1);                      { ldr x1, [sp],#16 (lhs) }
        EmitI32($D2800007);                      { mov x7, #0 (differences) }
        EmitI32($D2800009);                      { mov x9, #0 (violations) }
        for i := 0 to 3 do
        begin
          EmitI32($F9400024 or (i * 1024));      { ldr x4, [x1, #i*8] (lhs) }
          EmitI32($F9400045 or (i * 1024));      { ldr x5, [x2, #i*8] (rhs) }
          EmitI32($CA050086);                    { eor x6, x4, x5 }
          EmitI32($AA0600E7);                    { orr x7, x7, x6 }
          if (IRC[node] = Ord(tkLe)) or (IRC[node] = Ord(tkLt)) then
          begin
            EmitI32($8A250088);                  { bic x8, x4, x5 (lhs and not rhs) }
            EmitI32($AA080129);                  { orr x9, x9, x8 }
          end
          else if (IRC[node] = Ord(tkGe)) or (IRC[node] = Ord(tkGt)) then
          begin
            EmitI32($8A2400A8);                  { bic x8, x5, x4 (rhs and not lhs) }
            EmitI32($AA080129);                  { orr x9, x9, x8 }
          end;
        end;
        if IRC[node] = Ord(tkEq) then
        begin
          EmitI32($F10000FF);                    { cmp x7, #0 }
          EmitI32($9A9F17E0);                    { cset x0, eq }
        end
        else if IRC[node] = Ord(tkNeq) then
        begin
          EmitI32($F10000FF);                    { cmp x7, #0 }
          EmitI32($9A9F07E0);                    { cset x0, ne }
        end
        else if (IRC[node] = Ord(tkLe)) or (IRC[node] = Ord(tkGe)) then
        begin
          EmitI32($F100013F);                    { cmp x9, #0 }
          EmitI32($9A9F17E0);                    { cset x0, eq }
        end
        else { tkLt / tkGt: proper = subset AND unequal }
        begin
          EmitI32($F100013F);                    { cmp x9, #0 }
          EmitI32($9A9F17E0);                    { cset x0, eq }
          EmitI32($F10000FF);                    { cmp x7, #0 }
          EmitI32($9A9F07E1);                    { cset x1, ne }
          EmitI32($8A010000);                    { and x0, x0, x1 }
        end;
      end;

    IR_RTTI_REG:
      EmitLoadDataRefA64(0, -100);     { x0 = RTTI-registry addr (sentinel) }

    IR_RESOURCES:
      EmitLoadDataRefA64(0, -101);     { x0 = resource-table addr (sentinel) }

    IR_SYSCALL:
      begin
        { Raw syscall: args (nr, a0..a5) pushed left-to-right, then popped
          into x8 (number) and x0..x5. Result stays in x0. }
        argNode := IRA[node]; nArgs := 0;
        while argNode <> -1 do
        begin
          IREmitNodeAarch64(IRA[argNode]);
          EmitI32($F81F0FE0); { str x0, [sp, #-16]! }
          Inc(nArgs);
          argNode := IRB[argNode];
        end;
        for i := nArgs - 1 downto 0 do
          if i = 0 then
            EmitI32($F84107E8)          { ldr x8, [sp], #16 }
          else
            EmitI32($F84107E0 + i - 1); { ldr x[i-1], [sp], #16 }
        EmitSvcA64; { svc #0 }
      end;

    IR_CLONE:
      begin
        { __pxxclone(flags, childStack, entry, arg, ctidptr): evaluate the five
          args left-to-right onto the stack, pop into x0..x4 (the clone stub's
          input contract: x0=flags x1=childStack x2=entry x3=arg x4=ctidptr),
          then bl the bare clone+trampoline stub. Child tid stays in x0. Stub is
          emitted lazily the first time we reach here. }
        EnsureCloneStub;
        argNode := IRA[node]; nArgs := 0;
        while argNode <> -1 do
        begin
          IREmitNodeAarch64(IRA[argNode]);
          EmitI32($F81F0FE0);           { str x0, [sp, #-16]! }
          Inc(nArgs);
          argNode := IRB[argNode];
        end;
        for i := nArgs - 1 downto 0 do
          EmitI32($F84107E0 + i);       { ldr x[i], [sp], #16  (i=4..0) }
        IREmitCodeCall(CloneStubAddr);                                          { bl stub }
      end;

    IR_ATOMIC:
      begin
        { Atomic read-modify-write on addr^, returning the OLD value, via an
          LL/SC (ldaxr/stlxr) retry loop. Args pushed left-to-right; popped into
          x1=addr (+ x2=val/expected, x3=newval). Result (old) in x0. Encodings
          + branch offsets verified against aarch64-linux-gnu-as. }
        argNode := IRA[node]; nArgs := 0;
        while argNode <> -1 do
        begin
          IREmitNodeAarch64(IRA[argNode]);
          EmitI32($F81F0FE0);           { str x0, [sp, #-16]! }
          Inc(nArgs);
          argNode := IRB[argNode];
        end;
        case IRIVal[node] of
          ATOMIC_CAS:
            begin
              EmitI32($F84107E3);       { ldr x3, [sp], #16  newval }
              EmitI32($F84107E2);       { ldr x2, [sp], #16  expected }
              EmitI32($F84107E1);       { ldr x1, [sp], #16  addr }
              EmitI32($885FFC20);       { ldaxr w0, [x1]     old }
              EmitI32($6B02001F);       { cmp  w0, w2 }
              EmitI32($54000061);       { b.ne +3 (done) }
              EmitI32($8804FC23);       { stlxr w4, w3, [x1] }
              EmitI32($35FFFF84);       { cbnz w4, -4 (retry) }
            end;
          ATOMIC_CAS64:
            begin
              EmitI32($F84107E3);       { ldr x3, [sp], #16 }
              EmitI32($F84107E2);       { ldr x2, [sp], #16 }
              EmitI32($F84107E1);       { ldr x1, [sp], #16 }
              EmitI32($C85FFC20);       { ldaxr x0, [x1] }
              EmitI32($EB02001F);       { cmp  x0, x2 }
              EmitI32($54000061);       { b.ne +3 }
              EmitI32($C804FC23);       { stlxr w4, x3, [x1] }
              EmitI32($35FFFF84);       { cbnz w4, -4 }
            end;
          ATOMIC_ADD:
            begin
              EmitI32($F84107E2);       { ldr x2, [sp], #16  delta }
              EmitI32($F84107E1);       { ldr x1, [sp], #16  addr }
              EmitI32($885FFC20);       { ldaxr w0, [x1]     old }
              EmitI32($0B020004);       { add  w4, w0, w2 }
              EmitI32($8803FC24);       { stlxr w3, w4, [x1] }
              EmitI32($35FFFFA3);       { cbnz w3, -3 }
            end;
          ATOMIC_ADD64:
            begin
              EmitI32($F84107E2);       { ldr x2, [sp], #16 }
              EmitI32($F84107E1);       { ldr x1, [sp], #16 }
              EmitI32($C85FFC20);       { ldaxr x0, [x1] }
              EmitI32($8B020004);       { add  x4, x0, x2 }
              EmitI32($C803FC24);       { stlxr w3, x4, [x1] }
              EmitI32($35FFFFA3);       { cbnz w3, -3 }
            end;
          ATOMIC_XCHG64:
            begin
              EmitI32($F84107E2);       { ldr x2, [sp], #16  val }
              EmitI32($F84107E1);       { ldr x1, [sp], #16  addr }
              EmitI32($C85FFC20);       { ldaxr x0, [x1] }
              EmitI32($C803FC22);       { stlxr w3, x2, [x1] }
              EmitI32($35FFFFC3);       { cbnz w3, -2 }
            end;
          else { ATOMIC_XCHG }
            begin
              EmitI32($F84107E2);       { ldr x2, [sp], #16  val }
              EmitI32($F84107E1);       { ldr x1, [sp], #16  addr }
              EmitI32($885FFC20);       { ldaxr w0, [x1] }
              EmitI32($8803FC22);       { stlxr w3, w2, [x1] }
              EmitI32($35FFFFC3);       { cbnz w3, -2 }
            end;
        end;
        { SEQUENTIALLY CONSISTENT, as x86-64's lock prefix is: acquire/release
          exclusives plus a full barrier after the loop (gcc's __sync sequence
          is ldxr/stlxr + dmb ish; this is at least as strong). A plain
          ldxr/stxr pair is RELAXED: a lock built on it let the critical
          section's accesses move across the lock on real hardware.
          feature-c-sync-and-atomic-builtins }
        EmitI32($D5033BBF);             { dmb ish }
      end;

    IR_NEG:
      begin
        IREmitNodeAarch64(IRA[node]);
        if TypeIsFloat(IntToTypeKind(IRTk[node])) then
        begin
          EmitLoadImmA64(1, Int64($8000000000000000));
          EmitI32($CA010000); { eor x0, x0, x1 }
        end
        else
          EmitI32($CB0003E0); { neg x0, x0 }
      end;

    IR_NOT:
      begin
        IREmitNodeAarch64(IRA[node]);
        if KindIsWord(IntToTypeKind(IRTk[node])) and
           (IntToTypeKind(IRTk[node]) <> tyBoolean) then
        begin
          EmitI32($AA2003E0); { mvn x0, x0 }
        end
        else
        begin
          EmitI32($D2400000); { eor x0, x0, #1 }
        end;
      end;

    IR_WRITE:
      begin
        valNode := IRA[node];
        wid  := IRB[node];   { field width, 0 = none }
        decs := IRC[node];   { decimals, -1 = none }
        if IntToTypeKind(IRTk[node]) = tyVariant then
        begin
          IREmitNodeAarch64(valNode);              { x0 = slot addr }
          procIdx := FindProc(WriteVariantHelperName);
          if procIdx < 0 then Error('compiler error: ' + WriteVariantHelperName + ' not found');
          EmitCallProc(procIdx);
        end
        else if TypeIsFloat(IntToTypeKind(IRTk[node])) then
        begin
          IREmitNodeAarch64(valNode);
          if decs = -2 then EmitWriteFloatNatA64
          else if decs >= 0 then EmitWriteFloatFixedA64(wid, decs)
          else
          begin
            SciFormatFor(wid, IRTk[node], scFrac, scExp);
            EmitWriteFloatSciA64(scFrac, scExp);
          end;
        end
        else if decs = -3 then
        begin
          { write(PChar): runtime NUL-terminated C string (strlen + write). }
          IREmitNodeAarch64(valNode);
          EmitWriteCStrA64;
        end
        else if IRKind[valNode] = IR_CONST_STR then
        begin
          sVal := GetTokenStrFromRaw(IRA[valNode], IRB[valNode]);
          si := InternStr(sVal);
          if (wid > 0) and (wid > Strs[si].Len) then
          begin
            EnsureSpaces;
            EmitwriteSyscall(SpacesOffset, wid - Strs[si].Len);
          end;
          if Strs[si].Len > 0 then
            EmitwriteSyscall(Strs[si].Offset + 8, Strs[si].Len);
        end
        else
        begin
          tk := IntToTypeKind(IRTk[node]);
          if tk = tyChar then
          begin
            IREmitNodeAarch64(valNode);
            if wid > 1 then
            begin
              { Save x0 on stack to preserve character value }
              EmitI32($F81F0FE0); { str x0, [sp, #-16]! }
              EnsureSpaces;
              EmitwriteSyscall(SpacesOffset, wid - 1);
              EmitI32($F84107E0); { ldr x0, [sp], #16 }
            end;
            EmitwriteCharA64;
          end
          else if KindIsWord(tk) or (tk = tyUnknown) then
          begin
            IREmitNodeAarch64(valNode);
            if (tk <> tyUnknown) and not TypeSigned(tk) then
            begin
              if wid > 0 then
                EmitwriteUIntWA64(wid)
              else
                EmitwriteUIntA64;
            end
            else
            begin
              if wid > 0 then
                EmitwriteIntWA64(wid)
              else
                EmitwriteIntA64;
            end;
          end
          else if TypeIsFrozenString(tk) then
          begin
            { TypeIsFrozenString, not `tk = tyString`: a tyShortString operand
              would otherwise reach the catch-all Error below. }
            if wid > 0 then
            begin
              { A field width is a MINIMUM, and the pad is max(0, wid - len) --
                a RUNTIME quantity, because the length is. PXXWriteFrozenW owns
                that rule and riscv32 and wasm32 already call it, so this arm
                calls it rather than growing a second copy of the arithmetic;
                the second copy is the one that stays broken, and this arm IS
                that: it ignored the width entirely while the string-LITERAL
                arm above honoured it.
                bug-a-three-backends-drop-the-field-width-on-a-string-variable

                The helper reads the prefix ITSELF, so the string's width picks
                which helper rather than changing the call: PXXWriteFrozenBW is
                the one-byte sibling. Two procedures rather than a width
                argument because the caller knows it at compile time -- see
                PXXWriteFrozenBW's own comment. }
              IREmitNodeAarch64(valNode);          { x0 = struct addr }
              EmitLoadImmA64(1, wid);              { x1 = field width }
              if FrozenStrPrefixSize(IRStrTkOf(valNode)) = 1 then
                procIdx := FindProc('PXXWriteFrozenBW')
              else
                procIdx := FindProc('PXXWriteFrozenW');
              if procIdx < 0 then Error('compiler error: PXXWriteFrozen[B]W not found');
              EmitCallProc(procIdx);
            end
            else
            begin
              { write(1, buf+prefix, [buf]) for an inline [len][data] value. }
              IREmitNodeAarch64(valNode);            { x0 = struct addr }
              EmitLoadStrLenA64(2, 0, IRStrTkOf(valNode));   { x2 = len }
              EmitLeaStrDataA64(1, 0, IRStrTkOf(valNode));   { x1 = chars }
              EmitI32($D2800000 + (CurWriteFd shl 5));                    { movz x0, #fd }
              EmitI32($D2800808);                    { movz x8, #64 (write) }
              EmitSvcA64;                    { svc #0 }
            end;
          end
          else if tk = tyAnsiString then
          begin
            if wid > 0 then
            begin
              { Same rule, managed spelling. PXXWriteStrMW is nil-safe (a nil
                handle is an empty string and still gets its padding), so the
                cbz below has no counterpart here. }
              IREmitNodeAarch64(valNode);          { x0 = handle }
              EmitI32($F81F0FE0);                  { str x0, [sp, #-16]! (preserve) }
              EmitLoadImmA64(1, wid);              { x1 = field width }
              procIdx := FindProc('PXXWriteStrMW');
              if procIdx < 0 then Error('compiler error: PXXWriteStrMW not found');
              EmitCallProc(procIdx);
              EmitI32($F84107E0);                  { ldr x0, [sp], #16 (handle) }
              if IRNodeOwnsManagedStr(valNode) then  { owned: concat OR fresh call result, see x86-64 IR_WRITE }
                EmitStrDecRefA64;
            end
            else
            begin
              { write(1, data, [data-8]); nil handle -> skip. }
              IREmitNodeAarch64(valNode);            { x0 = handle }
              pNilStr := CodeLen;
              EmitI32($B4000000);                    { cbz x0, done (patched) }
              EmitI32($F81F0FE0);                    { str x0, [sp, #-16]! (preserve) }
              EmitI32($F85F8002);                    { ldur x2, [x0, #-8] (len) }
              EmitI32($AA0003E1);                    { mov x1, x0 (buf) }
              EmitI32($D2800000 + (CurWriteFd shl 5));                    { movz x0, #fd }
              EmitI32($D2800808);                    { movz x8, #64 (write) }
              EmitSvcA64;                    { svc #0 }
              EmitI32($F84107E0);                    { ldr x0, [sp], #16 (handle) }
              if IRNodeOwnsManagedStr(valNode) then  { owned: concat OR fresh call result, see x86-64 IR_WRITE }
                EmitStrDecRefA64;
              Patch32(pNilStr, $B4000000 or ((((CodeLen - pNilStr) div 4) and $7FFFF) shl 5));
            end;
          end
          else
            Error('target aarch64: write of this operand not yet supported');
        end;
      end;

    IR_WRITELN:
      EmitwriteSyscall(NEWLINE_OFFSET, 1);

    IR_TERMINATE:
      begin
        if IRIVal[node] = AN_HALT then
        begin
          if IRA[node] <> -1 then
          begin
            IREmitNodeAarch64(IRA[node]);   { x0 = the exit code }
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
      
    IR_VAR_STORE:
      begin
        tk := IntToTypeKind(IRC[node]);
        if tk = tyVariant then
        begin
          IREmitNodeAarch64(IRB[node]);                 { x0 = src addr }
          EmitVariantRetainA64;
          EmitI32($F81F0FE0);                           { str x0, [sp, #-16]! }
          IREmitNodeAarch64(IRA[node]);                 { x0 = dest addr }
          { ReleasePayload, not Clear: Clear zeroes the 16 slot bytes, and when src and
            dest alias that wipes what the copy below is about to read — `v := v`
            came back Empty. bug-a-a-variant-assigned-to-itself-becomes-empty }
          EmitVariantReleasePayloadA64;
          EmitI32($AA0003E1);                           { mov x1, x0 }
          EmitI32($F84107E0);                           { ldr x0, [sp], #16 }
          EmitI32($A9400C02);                           { ldp x2, x3, [x0] }
          EmitI32($A9000C22);                           { stp x2, x3, [x1] }
        end
        else
        begin
          { The shared mapping (ir.inc's VariantTagForTk), which every other
            backend already called. This copy is the one that proves the point:
            its tyClass arm was MISSING while x86-64 had it, so `v :=
            someObject` failed to build for aarch64 and no other target
            (examples/net/httpdemo.pas). }
          sz := VariantTagForTk(tk, 'Variant :=');
          { A CODE ADDRESS overrides the type-kind answer — defs.inc's
            VT_CALLABLE_TAG; the x86-64 arm carries the full note. }
          if IRSrcIsCallable(IRB[node]) then sz := VT_CALLABLE_TAG;

          if tk = tyString then
          begin
            if not EmitStaticLitHandleA64(IRB[node]) then
            begin
              IREmitNodeAarch64(IRB[node]);   { x0 = inline string buffer }
              EmitI32($AA0003E2);             { mov x2, x0 }
              EmitLoadStrLenA64(0, 2, IRStrTkOf(IRB[node]));
              EmitLeaStrDataA64(1, 2, IRStrTkOf(IRB[node]));
              procIdx := FindProc('PXXStrFromLit');
              if procIdx < 0 then Error('compiler error: PXXStrFromLit not found');
              EmitCallProc(procIdx);               { x0 = new AnsiString }
            end;
          end
          else if tk = tyAnsiString then
          begin
            IREmitNodeAarch64(IRB[node]);   { x0 = handle }
            { A CALL result / concat BINOP is already OWNED (+1) — retaining
              again leaked one handle per boxed call result (mirrors the
              x86-64 fix; bug-a-runtime-variant-heap-grows-unbounded). This
              was a hand-rolled copy listing direct IR_CALL only, so a boxed
              VIRTUAL or INDIRECT call result still leaked here after that
              fix; it asks the shared predicate now. }
            if not IRNodeOwnsManagedStr(IRB[node]) then
              EmitStrIncRefA64;
          end
          else if tk = tyClass then
          begin
            IREmitNodeAarch64(IRB[node]);   { x0 = instance pointer }
            { the slot takes its own reference — unless the source already OWNS
              its +1 (a call result, or a NilPy construction, which arrives here
              as a load of its conduit temp). This arm retained unconditionally,
              so every `v = f()` and every `o.w = C()` into a variant leaked one
              object. Same predicate as x86-64's; see IRNodeOwnsManagedObj. }
            if not IRNodeOwnsManagedObj(IRB[node]) then
              EmitObjRetainA64;
          end
          else
          begin
            IREmitNodeAarch64(IRB[node]);   { x0 = scalar value }
            if (tk = tyInteger) or (tk = tyInt8) or (tk = tyInt16) or (tk = tyInt32) then
              EmitI32($93407C00);           { sxtw x0, w0 }
          end;
          
          EmitI32($F81F0FE0);               { str x0, [sp, #-16]! }
          IREmitNodeAarch64(IRA[node]);     { x0 = dest addr }
          EmitVariantClearA64;
          EmitI32($F84107E1);               { ldr x1, [sp], #16 }
          EmitLoadImmA64(2, sz);
          EmitI32($F9000002);               { str x2, [x0] (tag) }
          EmitI32($F9000401);               { str x1, [x0, #8] (payload) }
          if tk = tyClass then
          begin
            { a nil object is None: VT_EMPTY, as x86-64's inline store does }
            EmitI32($B5000041);             { cbnz x1, +8 }
            EmitI32($F900001F);             { str xzr, [x0] (tag = VT_EMPTY) }
          end;
        end;
      end;

    IR_VAR_BOX:
      begin
        tk := IntToTypeKind(IRC[node]);
        { The shared mapping — see the store arm above. }
        sz := VariantTagForTk(tk, 'Variant operand');
        { see the IR_VAR_STORE arm above and defs.inc's VT_CALLABLE_TAG }
        if IRSrcIsCallable(IRB[node]) then sz := VT_CALLABLE_TAG;

        if tk = tyString then
        begin
          if not EmitStaticLitHandleA64(IRB[node]) then
          begin
            IREmitNodeAarch64(IRB[node]);   { x0 = inline string buffer }
            EmitI32($AA0003E2);             { mov x2, x0 }
            EmitLoadStrLenA64(0, 2, IRStrTkOf(IRB[node]));
            EmitLeaStrDataA64(1, 2, IRStrTkOf(IRB[node]));
            procIdx := FindProc('PXXStrFromLit');
            if procIdx < 0 then Error('compiler error: PXXStrFromLit not found');
            EmitCallProc(procIdx);               { x0 = new AnsiString }
          end;
        end
        else if tk = tyAnsiString then
        begin
          IREmitNodeAarch64(IRB[node]);   { x0 = handle }
          EmitStrIncRefA64;
        end
        else if tk = tyClass then
        begin
          IREmitNodeAarch64(IRB[node]);   { x0 = instance pointer }
          EmitObjRetainA64;
        end
        else
        begin
          IREmitNodeAarch64(IRB[node]);   { x0 = scalar value }
          if (tk = tyInteger) or (tk = tyInt8) or (tk = tyInt16) or (tk = tyInt32) then
            EmitI32($93407C00);           { sxtw x0, w0 }
        end;

        EmitI32($F81F0FE0);               { str x0, [sp, #-16]! }
        IREmitNodeAarch64(IRA[node]);     { x0 = temp addr }
        EmitVariantClearA64;
        EmitI32($F84107E1);               { ldr x1, [sp], #16 }
        EmitLoadImmA64(2, sz);
        EmitI32($F9000002);               { str x2, [x0] (tag) }
        EmitI32($F9000401);               { str x1, [x0, #8] (payload) }
        if tk = tyClass then
        begin
          EmitI32($B5000041);             { cbnz x1, +8 }
          EmitI32($F900001F);             { str xzr, [x0] (tag = VT_EMPTY) }
        end;
      end;

    IR_VAR_BINOP:
      begin
        isComp := IntToTypeKind(IRTk[node]) = tyBoolean;
        IREmitNodeAarch64(IRA[node]);                 { x0 = left addr }
        EmitI32($F81F0FE0);                           { str x0, [sp, #-16]! }
        IREmitNodeAarch64(IRB[node]);                 { x0 = right addr }
        EmitI32($AA0003E2);                           { mov x2, x0 (right) }
        EmitI32($F84107E1);                           { ldr x1, [sp], #16 (left) }
        
        if isComp then
          EmitLoadImmA64(0, 0)
        else
          EmitLoadGlobAddrA64(0, Integer(IRIVal[node]));
          
        EmitLoadImmA64(3, IRC[node]);
        if isComp then
          EmitLoadImmA64(4, 1)
        else
          EmitLoadImmA64(4, 0);
          
        { PASCAL selects PXXVarBinOpPas — the raw dispatch with FPC's string
          rule in front of it: `+` concatenates only when BOTH operands are
          stringy, and every other operator converts a stringy operand to a
          number instead of reading its payload raw (a VT_STRING's ANSISTRING
          HANDLE, so `v('15') - 3` answered a heap address). x86-64 hand-emits
          the same two halves in EmitVarBinOp.

          NilPy keeps the raw dispatch: Python's rules for these pairs differ
          in every case ('5' * 3 is '555'). Choosing WHICH helper to call is
          how the language reaches a shared runtime that cannot see
          PyProgramMode. Falls back to the raw one when no builtin unit is
          loaded, rather than failing to compile.
          bug-a-pxxvarbinop-carries-the-same-string-arithmetic-defect-as-x86-64-did }
        if PyProgramMode then
          procIdx := FindProc('PXXVarBinOp')
        else
        begin
          procIdx := FindProc('PXXVarBinOpPas');
          if procIdx < 0 then procIdx := FindProc('PXXVarBinOp');
        end;
        if procIdx < 0 then Error('compiler error: PXXVarBinOp not found');
        EmitCallProc(procIdx);
      end;

    else
      Error('target aarch64: IR op not yet supported: ' + IROpName(IRKind[node]));
  end;
end;

procedure IREmitMachineCodeAarch64;
var i, lblId, pos, targetOffset, f, si, classIdx, procIdx, excSkip, sz, k: Integer;
begin
  { Clear only this body's labels ([0, IRLabelCount) — see IREmitMachineCode). }
  for i := 0 to IRLabelCount - 1 do
    LabelPositions[i] := -1;
  LabelFixupCount := 0;

  { The ALLOCA BASE slot -- the aarch64 half of the x86-64 model documented
    above EmitSaveCallerRspX64 in ir_codegen.inc. Reserved only for a body that
    contains an IR_ALLOCA and written HERE, the one place sp is provably the
    bottom of the fixed frame: the prologue has run (`mov x29, sp` then the
    patched `sub sp, sp, #frame`), nothing is pushed, and no alloca has fired.

    aarch64 needs only this half. Its call sequence pushes each argument as a
    16-byte temp, reads them back at fixed offsets from sp, and drops the lot
    with `add sp, sp, #imm` -- all RELATIVE, so relocating the region preserves
    every one of them and there is no absolute sp anywhere for an alloca to
    invalidate. That is why there is no aarch64 counterpart to the x86-64
    saved-rsp delta. }
  A64AllocaBaseOff := 0;
  for i := 0 to IRCount - 1 do
    if (IRKind[i] = IR_ALLOCA) and (A64AllocaBaseOff = 0) then
    begin
      FrameSize := AlignTo(FrameSize + 8, 8);
      A64AllocaBaseOff := -FrameSize;
      EmitLoadImmA64(9, A64AllocaBaseOff);
      EmitI32($8B0903A9);    { add x9, x29, x9  (&base) }
      EmitI32($910003EA);    { mov x10, sp }
      EmitI32($F900012A);    { str x10, [x9] }
    end;

  { Nil-init hidden owning locals synthesised for materialised managed-string
    arguments (and the TVarRec array temp behind `array of const`). They are
    created during this body's IR lowering, after the parser's prologue
    zero-init pass, so they otherwise hold stale stack bytes — a conditional
    build / scope-exit cleanup would then read or DecRef garbage. skLocal only;
    main-program temps are skGlobal (BSS). Mirrors x86-64/i386/ARM32. }
  if CurProc >= 0 then
    for i := Procs[CurProc].ScopeBase to SymCount - 1 do
      if SymIsHiddenArgTemp[i] and (Syms[i].Kind = skLocal) then
      begin
        if (Syms[i].TypeKind = tyRecord) and not Syms[i].IsArray and
           (RecSize(SymTR[i].RecId) > TARGET_PTR_SIZE) then
        begin
          { Managed-record temp: zero the full record (PXXMemZero) so every
            managed field starts nil, not just the first pointer-sized slot. }
          EmitLoadImmA64(9, Syms[i].Offset);
          EmitI32($8B0903A0);    { add x0, x29, x9 (dest) }
          EmitLoadImmA64(1, RecSize(SymTR[i].RecId));   { x1 = count }
          procIdx := FindHeapHelperOrRefuse('PXXMemZero', 'aarch64');
          EmitCallProc(procIdx);
        end
        else if (not Syms[i].IsArray) and
                (TypeStorageSize(Syms[i].TypeKind, SymTR[i].RecId) > 8) and
                (TypeStorageSize(Syms[i].TypeKind, SymTR[i].RecId) <= 16) then
          { WIDER than a register: a 16-byte promo temp {tag, payload} is
            zero only through this prologue store (the negative wide literal
            `-2**70` lowers to `0 - x` over a FRESH temp), and one register's
            store left the payload as stack garbage. See the riscv32 walker. }
          EmitZeroLocalSlotForTarget(i, TypeStorageSize(Syms[i].TypeKind, SymTR[i].RecId))
        else
        begin
          EmitI32($D2800000);    { movz x0, #0 }
          EmitStoreVarA64(i);    { store 0 into the local slot }
        end;
      end;

  for i := 0 to IRCount - 1 do
  begin
    DbgRecordRow(i);   { DWARF -g line table }
    case IRKind[i] of
      IR_LABEL:
        begin
          lblId := Integer(IRIVal[i]);
          if (lblId >= 0) and (lblId < MAX_IR) then
            LabelPositions[lblId] := CodeLen;
        end;

      IR_JUMP_INDIRECT:
        begin
          IREmitNodeAarch64(IRA[i]);                 { x0 = target address }
          EmitI32($D61F0000);                        { br x0 }
        end;

      IR_JUMP:
        begin
          lblId := IRA[i];
          if LabelPositions[lblId] <> -1 then
            EmitAsmA64(['b %', LabelPositions[lblId] - CodeLen])
          else
          begin
            if LabelFixupCount >= MAX_IR then Error('label fixup overflow');
            LabelFixupPos[LabelFixupCount] := CodeLen;
            LabelFixupTarget[LabelFixupCount] := lblId;
            Inc(LabelFixupCount);
            EmitAsmA64('b 0');
          end;
        end;

      IR_JUMP_IF_FALSE:
        begin
          lblId := IRA[i];
          A64LastCsetPos := -1;
          IREmitNodeAarch64(IRB[i]); { condition -> x0 }
          { a 128-bit condition is true when EITHER half is non-zero }
          if A64I128Node(IRB[i]) then
            EmitI32($AA010000);      { orr x0, x0, x1 }
          { A compare as the whole condition ends in `cset x0, c`, which is
            csinc x0, xzr, xzr, !c: `cbz x0` after it is `b.!c`, with !c the
            cset's own condition field. The cset goes and the branch reads the
            flags (cset does not change them). Only when the condition node IS
            the compare and the cset is its last word, so nothing can branch
            to the point between them; float conditions are the FP-safe ones
            (EmitSetccA64Float), inverted the same way. }
          if (IRKind[IRB[i]] = IR_BINOP) and (A64LastCsetPos >= 0) and
             (A64LastCsetPos = CodeLen - 4) and
             (Code[CodeLen - 4] = $E0) and ((Code[CodeLen - 4 + 1] and $0F) = $07) and
             (Code[CodeLen - 4 + 2] = $9F) and (Code[CodeLen - 4 + 3] = $9A) then
          begin
            k := (Code[CodeLen - 4 + 1] shr 4) and $F;   { the cset's field: !c }
            Dec(CodeLen, 4);
            A64LastCsetPos := -1;
            if LabelPositions[lblId] <> -1 then
              EmitI32($54000000 or LongWord(k) or
                      ((LongWord((LabelPositions[lblId] - CodeLen) div 4) and $7FFFF) shl 5))
            else
            begin
              if LabelFixupCount >= MAX_IR then Error('label fixup overflow');
              LabelFixupPos[LabelFixupCount] := CodeLen;
              LabelFixupTarget[LabelFixupCount] := lblId;
              Inc(LabelFixupCount);
              EmitI32($54000000 or LongWord(k));                     { b.!c (patched) }
            end;
          end
          else if LabelPositions[lblId] <> -1 then
            EmitAsmA64(['cbz x0, %', LabelPositions[lblId] - CodeLen])
          else
          begin
            if LabelFixupCount >= MAX_IR then Error('label fixup overflow');
            LabelFixupPos[LabelFixupCount] := CodeLen;
            LabelFixupTarget[LabelFixupCount] := lblId;
            Inc(LabelFixupCount);
            EmitAsmA64('cbz x0, 0');
          end;
        end;

      IR_CALL:
        begin
          if IRIVal[i] = 1 then
            IREmitNodeAarch64(i);
        end;

      IR_CALL_IND:
        begin
          if IRStmtRoot[i] then
            IREmitNodeAarch64(i);
        end;

      IR_VIRTUAL_CALL:
        begin
          if IRStmtRoot[i] then
            IREmitNodeAarch64(i);
        end;

      IR_EXC_ENTER:
        begin
          lblId := IRA[i];
          { pxx internal ABI mirror: the exc setjmp buf carries x19-x30+sp but
            no V registers, and a raise longjmp skips the unwound frames'
            epilogues — snapshot the d8..d13 pool at try-entry (x29-relative,
            before sp moves) so the landing pad can restore it. }
          FloatPoolSaveA64;
          EmitI32($D10203FF);                                         { sub sp, sp, #128 }
          if not EmitThreadSlotAddr(1, BSS_EXC_TOP) then EmitLoadGlobAddrA64(1, BSS_EXC_TOP);
          EmitI32($F9400022);                                         { ldr x2, [x1] }
          EmitI32($F90003E2);                                         { str x2, [sp] }
          EmitI32($910003E2);                                         { mov x2, sp }
          EmitI32($F9000022);                                         { str x2, [x1] }
          EmitI32($910043E0);                                         { add x0, sp, #16 }
          IREmitCodeCall(ExcSetJmpAddr);                                          { bl ExcSetJmpAddr }
          if (RcResidentCount > 0) or FxSaveOn then
          begin
            { Landing refresh (mirror of the x86-64 IR_EXC_ENTER block): int
              residents were rolled back by the longjmp to their try-entry
              snapshot; the d8..d13 pool holds whatever the raise path left.
              Restore the pool from the try-entry snapshot, then refresh every
              resident from its authoritative frame slot. x0 is dead at the
              handler label (IR_EXC_MATCH reloads it). }
            excSkip := CodeLen; EmitI32($B4000000);                   { cbz x0, .normal (patched) }
            { PXXDBG=a.noexcrefresh -- the aarch64 half of the discriminator
              documented at the x86-64 IR_EXC_ENTER arm. Same three-way reading:
              latest value = registers survived, try-entry value = ExcLongJmp
              rolled x19..x24 back from the jmp_buf, $5EEDADAD (with
              a.poisonslot) = a reader other than this loop. }
            if not PxxDbgEnabled('a.noexcrefresh') then
              for f := 0 to RcResidentCount - 1 do
                RegcallRefreshResidentA64(RcResidentSym[f]);
            FloatPoolRestoreA64;
            FloatResidencyRefreshAllA64;
            if LabelPositions[lblId] <> -1 then
              EmitI32($14000000 or (((LabelPositions[lblId] - CodeLen) div 4) and $03ffffff)) { b handler }
            else
            begin
              if LabelFixupCount >= MAX_IR then Error('label fixup overflow');
              LabelFixupPos[LabelFixupCount] := CodeLen;
              LabelFixupTarget[LabelFixupCount] := lblId;
              Inc(LabelFixupCount);
              EmitI32($14000000);
            end;
            Patch32(excSkip, $B4000000 or ((((CodeLen - excSkip) div 4) and $7ffff) shl 5));
          end
          else
          if LabelPositions[lblId] <> -1 then
            EmitI32($B5000000 or ((((LabelPositions[lblId] - CodeLen) div 4) and $7ffff) shl 5)) { cbnz x0, label }
          else
          begin
            if LabelFixupCount >= MAX_IR then Error('label fixup overflow');
            LabelFixupPos[LabelFixupCount] := CodeLen;
            LabelFixupTarget[LabelFixupCount] := lblId;
            Inc(LabelFixupCount);
            EmitI32($B5000000);
          end;
        end;

      IR_EXC_LEAVE:
        begin
          IREmitLeaveExceptionFramesAarch64(IRA[i]);
        end;

      IR_RAISE:
        begin
          if IRA[i] <> -1 then
          begin
            IREmitNodeAarch64(IRA[i]);                                { result in x0 }
            if not EmitThreadSlotAddr(1, BSS_EXC_OBJ) then EmitLoadGlobAddrA64(1, BSS_EXC_OBJ);
            EmitI32($F9000020);                                       { str x0, [x1] }
            classIdx := Integer(IRIVal[i]);
            EmitLoadImmA64(0, classIdx);                              { x0 = classIdx }
            if not EmitThreadSlotAddr(1, BSS_EXC_CLS) then EmitLoadGlobAddrA64(1, BSS_EXC_CLS);
            EmitI32($F9000020);                                       { str x0, [x1] }
          end;
          IREmitCodeCall(ExcRaiseAddr);                                          { bl ExcRaiseAddr }
        end;

      IR_EXC_STORE:
        begin
          si := IRA[i];
          if not EmitThreadSlotAddr(1, IRExcStoreSlot(i)) then EmitLoadGlobAddrA64(1, IRExcStoreSlot(i));
          EmitI32($F9400020);                                         { ldr x0, [x1] }
          EmitStoreVarA64(si);
        end;

      IR_EXC_MATCH:
        begin
          lblId := IRA[i];
          if not EmitThreadSlotAddr(1, BSS_EXC_CLS) then EmitLoadGlobAddrA64(1, BSS_EXC_CLS);
          EmitI32($F9400020);                                         { ldr x0, [x1] }
          EmitLoadImmA64(1, Integer(IRIVal[i]));                      { x1 = expected }
          EmitI32($EB01001F);                                         { cmp x0, x1 (subs xzr, x0, x1) }
          if LabelPositions[lblId] <> -1 then
            EmitI32($54000001 or ((((LabelPositions[lblId] - CodeLen) div 4) and $7ffff) shl 5)) { b.ne label }
          else
          begin
            if LabelFixupCount >= MAX_IR then Error('label fixup overflow');
            LabelFixupPos[LabelFixupCount] := CodeLen;
            LabelFixupTarget[LabelFixupCount] := lblId;
            Inc(LabelFixupCount);
            EmitI32($54000001);
          end;
        end;

      IR_EXC_MATCH_HIT:
        begin
          lblId := IRA[i];
          if not EmitThreadSlotAddr(1, BSS_EXC_CLS) then EmitLoadGlobAddrA64(1, BSS_EXC_CLS);
          EmitI32($F9400020);                                         { ldr x0, [x1] }
          EmitLoadImmA64(1, Integer(IRIVal[i]));                      { x1 = expected }
          EmitI32($EB01001F);                                         { cmp x0, x1 (subs xzr, x0, x1) }
          if LabelPositions[lblId] <> -1 then
            EmitI32($54000000 or ((((LabelPositions[lblId] - CodeLen) div 4) and $7ffff) shl 5)) { b.eq label }
          else
          begin
            if LabelFixupCount >= MAX_IR then Error('label fixup overflow');
            LabelFixupPos[LabelFixupCount] := CodeLen;
            LabelFixupTarget[LabelFixupCount] := lblId;
            Inc(LabelFixupCount);
            EmitI32($54000000);
          end;
        end;

      IR_EXC_PARK:
        begin
          IREmitNodeAarch64(IRA[i]);                                  { result in x0 }
          if not EmitThreadSlotAddr(1, IRExcStoreSlot(i)) then EmitLoadGlobAddrA64(1, IRExcStoreSlot(i));
          EmitI32($F9000020);                                         { str x0, [x1] }
        end;

      IR_EXC_CLEAR:
        begin
          EmitI32($D2800000);                                         { movz x0, #0 }
          if not EmitThreadSlotAddr(1, BSS_EXC_OBJ) then EmitLoadGlobAddrA64(1, BSS_EXC_OBJ);
          EmitI32($F9000020);                                         { str x0, [x1] }
          if not EmitThreadSlotAddr(1, BSS_EXC_CLS) then EmitLoadGlobAddrA64(1, BSS_EXC_CLS);
          EmitI32($F9000020);                                         { str x0, [x1] }
          if not EmitThreadSlotAddr(1, BSS_EXC_ADDR) then EmitLoadGlobAddrA64(1, BSS_EXC_ADDR);
          EmitI32($F9000020);                                         { str x0, [x1] }
        end;

      IR_ZERO_SYM:
        begin
      { Nil-init a managed local so an early-exit / epilogue cleanup never
          DecRefs stale stack bytes. Scalars (and dyn-array handles) are one
          pointer; arrays of AnsiString / records-with-managed-fields zero the
          whole span through PXXMemZero. Mirrors the x86-64 and i386 arms —
          those two had it and the other three raised
          `IR op not yet supported: zero_sym`, which was the single wall behind
          34 of the 52 NilPy tests on arm32.
          bug-a-nilpy-on-cross-targets-four-remaining-walls }
          si := IRA[i];
          if (Syms[si].Kind = skLocal) and SymNeedsZeroing(si, sz) then
          begin
            if sz = TARGET_PTR_SIZE then
            begin
              EmitLoadImmA64(9, Syms[si].Offset);
              EmitI32($8B0903A9);                 { add x9, x29, x9 }
              EmitI32($D2800000);                 { movz x0, #0 }
              EmitI32($F9000120);                 { str x0, [x9]  (pointer width) }
            end
            else if sz > 0 then
            begin
              EmitLoadImmA64(9, Syms[si].Offset);
              EmitI32($8B0903A0);                 { add x0, x29, x9 (dest) }
              EmitLoadImmA64(1, sz);              { x1 = count }
              procIdx := FindHeapHelperOrRefuse('PXXMemZero', 'aarch64');
              EmitCallProc(procIdx);
            end;
          end;
        end;

      IR_STORE_SYM, IR_WRITE, IR_WRITELN:
        IREmitNodeAarch64(i);

      IR_IO_LOCK:
        IREmitCodeCall(IOLockAddr);                                            { bl io-lock stub }

      IR_IO_UNLOCK:
        IREmitCodeCall(IOUnlockAddr);                                          { bl io-unlock stub }

      else
        { A value node does nothing at statement level -- the parent that
          consumes it emits it, and emitting it here too runs its whole subtree
          TWICE. The list of value kinds used to be enumerated per backend, in
          five copies that drifted apart (8 of 24 kinds disagreed); it is now
          IRKindIsStatement in ir.inc, which is the x86-64 allowlist hoisted.
          x86-64 has no catch-all here and so never had this class of bug. }
        if IRKindIsStatement(IRKind[i]) then
          IREmitNodeAarch64(i);
    end;
  end;

  for f := 0 to LabelFixupCount - 1 do
  begin
    lblId := LabelFixupTarget[f];
    pos := LabelFixupPos[f];
    targetOffset := LabelPositions[lblId];
    if targetOffset = -1 then Error('Unresolved forward jump in AArch64 IR codegen');
    if Code[pos+3] = $10 then
      Patch32(pos, EncodeAdrX0A64(targetOffset - pos))   { adr x0, label }
    else if Code[pos+3] = $14 then
      Patch32(pos, $14000000 or (((targetOffset - pos) div 4) and $03ffffff))
    else if Code[pos+3] = $B4 then
      Patch32(pos, $B4000000 or (((targetOffset - pos) div 4) and $7ffff) shl 5)
    else if Code[pos+3] = $B5 then
      Patch32(pos, $B5000000 or (((targetOffset - pos) div 4) and $7ffff) shl 5 or (Code[pos] and $1f))
    else if Code[pos+3] = $54 then
      Patch32(pos, $54000000 or (((targetOffset - pos) div 4) and $7ffff) shl 5 or (Code[pos] and $1f))
    else
      Error('target aarch64: invalid instruction at label fixup');
  end;
end;
