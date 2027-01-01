{ SPDX-License-Identifier: MPL-2.0 }
{ ===== IR -> ARM32 machine code (cross target, minimal and growing) =====

  ARM32 (ARMv7-A) target backend. Operates on fixed-width 32-bit instructions.
  Registers used: r0 for expression results, r1..r3 for arguments/temporaries. }

procedure IREmitLeaveExceptionFramesArm32(count: Integer);
var i: Integer;
begin
  for i := 1 to count do
  begin
    EmitI32($E59D2000);                                         { ldr r2, [sp] }
    EmitStatusSlotAddr(1, BSS_EXC_TOP);
    EmitI32($E5812000);                                         { str r2, [r1] }
    EmitI32($E28DD030);                                         { add sp, sp, #48 }
  end;
end;

{ ===== FROZEN-STRING LENGTH PREFIX, arm32 =====
  Declared at the TOP of the file, above every use, because PXX prescans
  headers and FPC is single-pass: helpers added next to their first caller
  build fine here and fail the FPC seed canary. That happened on aarch64 —
  `make compiler/pascal26` and --tier quick both passed while it was broken.

  arm32 is 32-bit, so the WIDE prefix is TWO stores: the low word and an
  explicit zero high word. That is the asymmetry the other backends do not
  have, and it is why the store helper needs a scratch register to hold the
  zero — ARM has no zero register.
  feature-p-implement-the-real-tyshortstring-byte-prefix-layout }

procedure EmitStoreStrLenArm32(lenReg, bufReg, zeroReg: Integer; dstTk: TTypeKind);
{ [r<bufReg>] := r<lenReg>, at dstTk's prefix width. The 8-byte form writes the
  low word then a zero high word and CLOBBERS r<zeroReg> to do it; the 1-byte
  form writes one byte and leaves the scratch alone. }
begin
  if FrozenStrPrefixSize(dstTk) = 1 then
    EmitI32($E5C00000 or (bufReg shl 16) or (lenReg shl 12))       { strb len, [buf] }
  else
  begin
    EmitI32($E5800000 or (bufReg shl 16) or (lenReg shl 12));      { str  len, [buf] }
    EmitLoadImmArm32(zeroReg, 0);
    EmitI32($E5800004 or (bufReg shl 16) or (zeroReg shl 12));     { str  0, [buf,#4] }
  end;
end;

procedure EmitLoadStrLenArm32(lenReg, bufReg: Integer; srcTk: TTypeKind);
{ r<lenReg> := [r<bufReg>], at srcTk's prefix width. LDRB zero-extends, which
  is what makes the result safe as a byte count; the wide form reads only the
  low word, as every existing reader here already did (lengths are < 4GB). }
begin
  if FrozenStrPrefixSize(srcTk) = 1 then
    EmitI32($E5D00000 or (bufReg shl 16) or (lenReg shl 12))       { ldrb len, [buf] }
  else
    EmitI32($E5900000 or (bufReg shl 16) or (lenReg shl 12));      { ldr  len, [buf] }
end;

procedure EmitLeaStrDataArm32(dstReg, srcReg: Integer; tk: TTypeKind);
{ r<dstReg> := r<srcReg> + tk's prefix size — the first CHARACTER's address. }
begin
  EmitI32($E2800000 or (srcReg shl 16) or (dstReg shl 12) or FrozenStrPrefixSize(tk));
end;

procedure EmitStoreCharAtStrDataArm32(charReg, bufReg: Integer; tk: TTypeKind);
{ [r<bufReg> + prefix] := r<charReg> as a byte — the one character of a
  one-char string, at the offset tk's own length prefix implies. }
begin
  EmitI32($E5C00000 or (bufReg shl 16) or (charReg shl 12) or FrozenStrPrefixSize(tk));
end;

procedure EmitLoadVarArm32(idx: Integer);
var tk: TTypeKind; sz: Integer; sgn: Boolean;
begin
  tk := Syms[idx].TypeKind;
  sz := TypeSlotSize(tk);
  { A dynamic array's slot holds a pointer-sized heap handle, not an element.
    TypeSlotSize(elementType) sizes the ELEMENT, so a byte-sized element gives a
    ONE-BYTE access to a pointer slot: the store zeroes only the low byte and
    leaves three stale ones, and the load reads a truncated handle. Force a
    full pointer-width access. Twin of the guard in EmitStoreVarA64 -- aarch64
    got this and arm32/riscv32/xtensa did not, which is what
    bug-a-no-cross-target-can-build-the-compiler-itself turned out to be. }
  if Syms[idx].IsArray and (Syms[idx].ArrLen = -1) then sz := TARGET_PTR_SIZE;
  sgn := TypeSigned(tk);

  if Syms[idx].Kind = skGlobal then
  begin
    EmitI32($E59F1000);  { ldr r1, [pc] }
    EmitI32($EA000000);  { b .+8 }
    EmitGlobRef(Syms[idx].Offset);
    if sz = 1 then
    begin
      if sgn then EmitI32($E1D100D0) else EmitI32($E5D10000);
    end
    else if sz = 2 then
    begin
      if sgn then EmitI32($E1D100F0) else EmitI32($E1D100B0);
    end
    else
      EmitI32($E5910000);
  end
  else
  begin
    EmitLoadImmArm32(9, Syms[idx].Offset);
    EmitI32($E08B9009);  { add r9, fp, r9 }
    if (Syms[idx].Kind = skParam) and Syms[idx].IsRef then
    begin
      EmitI32($E5991000);  { ldr r1, [r9] }
      if sz = 1 then
      begin
        if sgn then EmitI32($E1D100D0) else EmitI32($E5D10000);
      end
      else if sz = 2 then
      begin
        if sgn then EmitI32($E1D100F0) else EmitI32($E1D100B0);
      end
      else
        EmitI32($E5910000);
    end
    else
    begin
      if sz = 1 then
      begin
        if sgn then EmitI32($E1D900D0) else EmitI32($E5D90000);
      end
      else if sz = 2 then
      begin
        if sgn then EmitI32($E1D900F0) else EmitI32($E1D900B0);
      end
      else
        EmitI32($E5990000);
    end;
  end;
end;

procedure EmitStoreVarArm32(idx: Integer);
var tk: TTypeKind; sz: Integer;
begin
  tk := Syms[idx].TypeKind;
  sz := TypeSlotSize(tk);
  { A dynamic array's slot holds a pointer-sized heap handle, not an element.
    TypeSlotSize(elementType) sizes the ELEMENT, so a byte-sized element gives a
    ONE-BYTE access to a pointer slot: the store zeroes only the low byte and
    leaves three stale ones, and the load reads a truncated handle. Force a
    full pointer-width access. Twin of the guard in EmitStoreVarA64 -- aarch64
    got this and arm32/riscv32/xtensa did not, which is what
    bug-a-no-cross-target-can-build-the-compiler-itself turned out to be. }
  if Syms[idx].IsArray and (Syms[idx].ArrLen = -1) then sz := TARGET_PTR_SIZE;

  if Syms[idx].Kind = skGlobal then
  begin
    EmitI32($E59F1000);  { ldr r1, [pc] }
    EmitI32($EA000000);  { b .+8 }
    EmitGlobRef(Syms[idx].Offset);
    if sz = 1 then
      EmitI32($E5C10000)  { strb r0, [r1] }
    else if sz = 2 then
      EmitI32($E1C100B0)  { strh r0, [r1] }
    else
      EmitI32($E5810000); { str r0, [r1] }
  end
  else
  begin
    EmitLoadImmArm32(9, Syms[idx].Offset);
    EmitI32($E08B9009);  { add r9, fp, r9 }
    if (Syms[idx].Kind = skParam) and Syms[idx].IsRef then
    begin
      EmitI32($E5991000);  { ldr r1, [r9] }
      if sz = 1 then
        EmitI32($E5C10000)  { strb r0, [r1] }
      else if sz = 2 then
        EmitI32($E1C100B0)  { strh r0, [r1] }
      else
        EmitI32($E5810000); { str r0, [r1] }
    end
    else
    begin
      if sz = 1 then
        EmitI32($E5C90000)  { strb r0, [r9] }
      else if sz = 2 then
        EmitI32($E1C900B0)  { strh r0, [r9] }
      else
        EmitI32($E5890000); { str r0, [r9] }
    end;
  end;
end;

procedure EmitLoadVarAddrArm32(idx: Integer);
begin
  if Syms[idx].Kind = skGlobal then
  begin
    EmitI32($E59F0000);  { ldr r0, [pc] }
    EmitI32($EA000000);  { b .+8 }
    EmitGlobRef(Syms[idx].Offset);
  end
  else if ABIParamSlotHoldsValueAddr(idx) then
  begin
    { By-ref, open-array, fixed-string, set, or Variant param: the slot holds a pointer
      the caller passed (the array data / buffer / forwarded slot), so load the
      pointer itself, not the slot address. Mirrors i386 EmitLoadVarAddr386. }
    EmitLoadImmArm32(9, Syms[idx].Offset);
    EmitI32($E08B9009);  { add r9, fp, r9 }
    EmitI32($E5990000);  { ldr r0, [r9] }
  end
  else
  begin
    EmitLoadImmArm32(0, Syms[idx].Offset);
    EmitI32($E08B0000);  { add r0, fp, r0 }
  end;
end;

procedure EmitSetccArm32(opTk: Integer; signed: Boolean);
begin
  EmitAsmArm32('mov r0, #0');
  if opTk = Ord(tkEq) then EmitAsmArm32('moveq r0, #1')
  else if opTk = Ord(tkNeq) then EmitAsmArm32('movne r0, #1')
  else if signed then
  begin
    if opTk = Ord(tkLt) then EmitAsmArm32('movlt r0, #1')
    else if opTk = Ord(tkLe) then EmitAsmArm32('movle r0, #1')
    else if opTk = Ord(tkGt) then EmitAsmArm32('movgt r0, #1')
    else if opTk = Ord(tkGe) then EmitAsmArm32('movge r0, #1')
    else Error('target arm32: unsupported compare operator');
  end
  else
  begin
    { unsigned ordered compares: lo/ls/hi/hs (Cardinal/LongWord, C unsigned int) }
    if opTk = Ord(tkLt) then EmitAsmArm32('movlo r0, #1')
    else if opTk = Ord(tkLe) then EmitAsmArm32('movls r0, #1')
    else if opTk = Ord(tkGt) then EmitAsmArm32('movhi r0, #1')
    else if opTk = Ord(tkGe) then EmitAsmArm32('movhs r0, #1')
    else Error('target arm32: unsupported compare operator');
  end;
end;

procedure EmitSetccArm32Float(opTk: Integer);
{ VFP compare after `vcmp.f64` + `vmrs APSR_nzcv`: unordered (NaN operand) sets
  N=0 Z=0 C=1 V=1. IEEE wants every ordered relation FALSE for NaN and <> TRUE.
  Signed `lt` (N<>V) and `le` (Z or N<>V) both fire on unordered, so use the
  FP-safe `mi` (N==1) for < and `ls` (C==0 or Z==1) for <=. eq/ne (Z-based) and
  gt/ge (N==V, 0 on unordered) are already correct. }
begin
  EmitAsmArm32('mov r0, #0');
  if opTk = Ord(tkEq) then EmitAsmArm32('moveq r0, #1')
  else if opTk = Ord(tkNeq) then EmitAsmArm32('movne r0, #1')
  else if opTk = Ord(tkLt) then EmitAsmArm32('movmi r0, #1')
  else if opTk = Ord(tkLe) then EmitAsmArm32('movls r0, #1')
  else if opTk = Ord(tkGt) then EmitAsmArm32('movgt r0, #1')
  else if opTk = Ord(tkGe) then EmitAsmArm32('movge r0, #1')
  else Error('target arm32: unsupported float compare operator');
end;

procedure EmitHeapAllocLockedArm32;
{ r0 = requested payload bytes. Returns payload pointer in r0. }
var procIdx: Integer;
begin
  EmitI32($E92D000E);             { push {r1,r2,r3} }
  EmitI32($E3A01008);             { mov r1, #8 (alignment) }
  procIdx := FindProc('PXXAlloc');
  if procIdx < 0 then Error('compiler error: Alloc helper not found in builtin unit');
  EmitCallProc(procIdx);
  EmitI32($E8BD000E);             { pop {r1,r2,r3} }
end;

procedure EmitHeapFreeLockedArm32;
{ r0 = payload pointer. nil is ignored inside PXXFree. }
var procIdx: Integer;
begin
  EmitI32($E92D000E);             { push {r1,r2,r3} }
  procIdx := FindProc('PXXFree');
  if procIdx < 0 then Error('compiler error: Free helper not found in builtin unit');
  EmitCallProc(procIdx);
  EmitI32($E8BD000E);             { pop {r1,r2,r3} }
end;

procedure Arm32FloatResult(procIdx: Integer);
{ A float result comes back as bits in r0(:r1); the value model wants it in d0.
  Asked behind direct, virtual and indirect calls alike.
  bug-p-a-double-result-of-an-indirect-or-virtual-call-is-garbage-on-32-bit }
begin
  if Procs[procIdx].RetType = tySingle then
  begin
    EmitI32($EE000A10);                     { vmov s0, r0 }
    EmitI32($EEB70AC0);                     { vcvt.f64.f32 d0, s0 }
  end
  else if TypeIsFloat(Procs[procIdx].RetType) then
    EmitI32($EC410B10);                     { vmov d0, r0, r1 (double result) }
end;

procedure IREmitNodeArm32(node: Integer); forward;

procedure EmitStrIncRefArm32;
{ r0 = managed-string handle. Preserve r0-r3 for expression callers. }
var procIdx: Integer;
begin
  EmitI32($E92D000F);             { push {r0,r1,r2,r3} }
  procIdx := FindProc('PXXStrIncRef');
  if procIdx < 0 then Error('compiler error: PXXStrIncRef not found');
  EmitCallProc(procIdx);
  EmitI32($E8BD000F);             { pop {r0,r1,r2,r3} }
end;

procedure EmitObjRetainArm32;
{ r0 = class instance pointer. Retain; r0-r3 preserved for expression callers,
  exactly like EmitStrIncRefArm32 above. PXXObjRetain no-ops on an instance that
  carries no refcount header, so a Pascal-created object is safe. }
var procIdx: Integer;
begin
  EmitI32($E92D000F);             { push {r0,r1,r2,r3} }
  procIdx := FindProc('PXXObjRetain');
  if procIdx < 0 then Error('compiler error: PXXObjRetain not found');
  EmitCallProc(procIdx);
  EmitI32($E8BD000F);             { pop {r0,r1,r2,r3} }
end;

procedure EmitStrDecRefArm32;
{ r0 = managed-string handle. r0 is clobbered. }
var procIdx: Integer;
begin
  EmitI32($E92D000E);             { push {r1,r2,r3} }
  procIdx := FindProc('PXXStrDecRef');
  if procIdx < 0 then Error('compiler error: PXXStrDecRef not found');
  EmitCallProc(procIdx);
  EmitI32($E8BD000E);             { pop {r1,r2,r3} }
end;

procedure EmitLoadDataRefArm32(rd, dataOff: Integer);
begin
  EmitI32($E59F0000 or (rd shl 12));  { ldr rd, [pc] }
  EmitI32($EA000000);                 { b .+8 }
  EmitDataRef(dataOff);
end;

procedure EmitSignalRuntimeArm32;
{ Libc-free signal support, arm32 (EABI) Linux. Unlike aarch64/riscv32 (b370),
  arm32 follows the x86-64 shape in one respect and diverges in two others:

  - **It DOES have sa_restorer.** arm defines __ARCH_HAS_SA_RESTORER, so the
    kernel struct sigaction is { handler(4), flags(4), restorer(4), mask(8) }:
    **restorer at +8 and mask at +12** (aarch64/riscv have no restorer and put
    the mask at 16/8). We supply a restorer stub (rt_sigreturn = 173) and set
    SA_RESTORER, exactly as x86-64 does.
  - **r7 is CALLEE-SAVED (AAPCS) but is the syscall-number register.** install
    and sethook are called from ordinary Pascal code, so they must frame r7 —
    push {r7, lr} / pop {r7, pc}. (dispatch is kernel-entered, so it may
    clobber freely; the kernel restores the register file at sigreturn.)
  - lr is clobbered by `blx`, so dispatch frames it (push {r4, lr}).

  Syscalls (EABI): rt_sigaction=174, rt_sigreturn=173, getpid=20, kill=37.
  Handler ABI: r0 = signal number. Hex verified against arm-linux-gnueabi-as. }
var altQFail, altKeep: Integer;
    jmpOver, dispatchAt, restorerAt, bOut1, bOut2, bDfl, outAt, jOut, movPos,
    bNoSi, bSt: Integer;

  procedure BrArm32(patchPos, targetPos, condBits: Integer);
  begin   { cond|101|L=0|imm24 ; offset = (target - (pc+8)) / 4 }
    Patch32(patchPos, condBits or ((((targetPos - patchPos - 8) div 4)) and $FFFFFF));
  end;

begin
  jmpOver := CodeLen; EmitI32($EA000000);   { b .end (patched below) }

  { --- restorer (SA_RESTORER target) ---
    **rt_sigreturn (173), NOT sigreturn (119)** — and the two are coupled to the
    SA_SIGINFO flag set in install below, not to which sigaction syscall put the
    handler there. ARM has TWO signal-frame shapes and the kernel picks by
    SA_SIGINFO: without it, setup_frame() builds a plain `struct sigframe` whose
    restorer must call sys_sigreturn; WITH it, setup_rt_frame() builds an rt
    frame and only sys_rt_sigreturn can unwind it. Restore the wrong shape and
    the kernel hands back a garbage context (observed at b371, before
    SA_SIGINFO: pc=sp=lr=0, instant SIGSEGV). So this constant and the flags
    word below must always change TOGETHER. x86-64 sidesteps the whole question
    (no legacy frame at all); aarch64/riscv32 have no restorer to get wrong. }
  restorerAt := CodeLen;
  SigRestorerAddr := restorerAt;
  EmitI32($E3A070AD);   { mov r7, #173   rt_sigreturn (pairs with SA_SIGINFO) }
  EmitI32($EF000000);   { svc #0 }

  { --- dispatch (SA_SIGINFO ABI: r0 = sig, r1 = siginfo_t*, r2 = ucontext_t*) --- }
  SigDispatchAddr := CodeLen;
  dispatchAt := CodeLen;
  EmitI32($E92D4010);   { push {r4, lr}   (lr = restorer) }

  { Park si_code / si_addr / ucontext* while the kernel's argument registers are
    still live — the hook is a parameterless Pascal proc (unchanged ABI), so the
    slots are how it learns anything about the fault.

    siginfo_t is { si_signo(0), si_errno(4), si_code(8), union }; the union is
    pointer-aligned, so on ILP32 the preamble is NOT padded and si_addr is at
    **12**, not 16 as on the 64-bit targets. __pxxSigCode is typed Integer (the
    field's true width), so one word is the whole value — no sign word to
    synthesize the way an Int64 slot would have needed. r1 nil is defensive
    only. Hex verified against arm-linux-gnueabi-as. }
  EmitI32($E59FC000); EmitI32($EA000000); EmitGlobRef(BSS_SIG_NUM);   { ip = &num slot }
  EmitI32($E58C0000);   { str r0, [ip]      sig }
  EmitI32($E59FC000); EmitI32($EA000000); EmitGlobRef(BSS_SIG_CTX);   { ip = &ctx slot }
  EmitI32($E58C2000);   { str r2, [ip]      ucontext* }
  EmitI32($E59FC000); EmitI32($EA000000); EmitGlobRef(BSS_SIG_INFO);  { ip = &info slot }
  EmitI32($E58C1000);   { str r1, [ip]      siginfo*, for SA_SIGINFO C handlers }
  EmitI32($E3510000);   { cmp r1, #0 }
  bNoSi := CodeLen; EmitI32($0A000000);        { beq .nosi (patched) }
  EmitI32($E5912008);   { ldr r2, [r1, #8]   si_code }
  EmitI32($E591300C);   { ldr r3, [r1, #12]  si_addr (ILP32 offset) }
  bSt := CodeLen; EmitI32($EA000000);          { b .st (patched) }
  { .nosi }
  BrArm32(bNoSi, CodeLen, $0A000000);
  EmitI32($E3A02000);   { mov r2, #0 }
  EmitI32($E3A03000);   { mov r3, #0 }
  { .st }
  BrArm32(bSt, CodeLen, Integer($EA000000));
  EmitI32($E59FC000); EmitI32($EA000000); EmitGlobRef(BSS_SIG_CODE);
  EmitI32($E58C2000);   { str r2, [ip] }
  EmitI32($E59FC000); EmitI32($EA000000); EmitGlobRef(BSS_SIG_ADDR);
  EmitI32($E58C3000);   { str r3, [ip] }

  EmitI32($E3500001);   { cmp r0, #1 }
  bOut1 := CodeLen; EmitI32($BA000000);        { blt .out (patched) }
  EmitI32($E3500040);   { cmp r0, #64 }
  bOut2 := CodeLen; EmitI32($CA000000);        { bgt .out (patched) }
  EmitI32($E59FC000);   { ldr ip, [pc] }
  EmitI32($EA000000);   { b .+8 }
  EmitGlobRef(BSS_SIG_HOOKS);                  { ip = &hooks }
  EmitI32($E2402001);   { sub r2, r0, #1 }
  EmitI32($E79C3182);   { ldr r3, [ip, r2, lsl #3] }
  EmitI32($E3530000);   { cmp r3, #0 }
  bDfl := CodeLen; EmitI32($0A000000);         { beq .dfl (patched) }
  EmitI32($E12FFF33);   { blx r3   (Pascal hook; returning resumes) }
  { .out }
  outAt := CodeLen;
  EmitI32($E8BD8010);   { pop {r4, pc}  -> restorer -> rt_sigreturn }
  BrArm32(bOut1, outAt, Integer($BA000000));
  BrArm32(bOut2, outAt, Integer($CA000000));
  { .dfl: no hook — revert to SIG_DFL and re-raise. }
  BrArm32(bDfl, CodeLen, $0A000000);
  EmitI32($E1A04000);   { mov r4, r0        (sig; r4 was pushed) }
  EmitI32($E59FC000); EmitI32($EA000000); EmitGlobRef(BSS_SIG_SCRATCH);   { ip = &scratch }
  EmitI32($E3A02000);   { mov r2, #0 }
  EmitI32($E58C2000);   { str r2, [ip]      handler  = SIG_DFL }
  EmitI32($E58C2004);   { str r2, [ip, #4]  flags    = 0 }
  EmitI32($E58C2008);   { str r2, [ip, #8]  restorer = 0 }
  EmitI32($E58C200C);   { str r2, [ip, #12] mask lo  (arm32: mask at +12) }
  EmitI32($E58C2010);   { str r2, [ip, #16] mask hi }
  EmitI32($E1A00004);   { mov r0, r4 }
  EmitI32($E1A0100C);   { mov r1, ip }
  EmitI32($E3A02000);   { mov r2, #0 }
  EmitI32($E3A03008);   { mov r3, #8 }
  EmitI32($E3A070AE);   { mov r7, #174      rt_sigaction }
  EmitI32($EF000000);   { svc #0 }
  EmitI32($E3A07014);   { mov r7, #20       getpid }
  EmitI32($EF000000);   { svc #0            r0 = pid }
  EmitI32($E1A01004);   { mov r1, r4        sig }
  EmitI32($E3A07025);   { mov r7, #37       kill }
  EmitI32($EF000000);   { svc #0 }
  jOut := CodeLen; EmitI32($EA000000);
  BrArm32(jOut, outAt, Integer($EA000000));             { -> shared epilogue }

  { --- sethook (r0 = sig, r1 = handler), falls through into install --- }
  SigSetHookAddr := CodeLen;
  EmitI32($E59FC000); EmitI32($EA000000); EmitGlobRef(BSS_SIG_HOOKS);
  EmitI32($E2402001);   { sub r2, r0, #1 }
  EmitI32($E202203F);   { and r2, r2, #63   keep the store in-table }
  EmitI32($E78C1182);   { str r1, [ip, r2, lsl #3] }

  { --- install (r0 = sig) --- }
  SigInstallAddr := CodeLen;
  EmitI32($E92D4080);   { push {r7, lr}     r7 is callee-saved AND the syscall reg }
  EmitI32($E1A03000);   { mov r3, r0        save sig }
  { sigaltstack(2) FIRST, then SA_ONSTACK in the flags below — neither works
    alone. Without both, a stack-overflow SIGSEGV is unhandleable: the fault
    happens BECAUSE there is no stack left, so the kernel cannot push a signal
    frame onto the faulting stack and kills the process outright. Measured
    before this: exit 139 with the hook never entered
    (bug-a-four-hosted-targets-install-signal-handlers-without-an-altstack).

    stack_t on a 32-bit target is { ss_sp(4), ss_flags(4), ss_size(4) } — half
    the width of the 64-bit layout, which is why this cannot share code with
    aarch64's. sigaltstack is EABI syscall 186. r3 holds the signal number
    across the call and r7 is already framed by the push above; ip is reloaded
    with &scratch afterwards, so clobbering it here is free. }
  { QUERY FIRST, as x86-64, i386 and aarch64: register pxx's stack only when
    the thread has none (ss_flags SS_DISABLE, bit 1), so a C program's own
    sigaltstack survives a later sigaction().
    bug-a-the-signal-runtime-owns-the-alternate-stack-a-c-program-sets }
  EmitI32($E59FC000); EmitI32($EA000000); EmitGlobRef(BSS_SIG_ALTSS);      { ip = &ss }
  EmitI32($E3A00000);   { mov r0, #0        new = nil }
  EmitI32($E1A0100C);   { mov r1, ip        old = &ss }
  EmitI32($E3A070BA);   { mov r7, #186      sigaltstack (query) }
  EmitI32($EF000000);   { svc #0 }
  EmitI32($E3500000);   { cmp r0, #0 }
  altQFail := CodeLen;
  EmitI32($1A000000);   { bne .reg          (patched) query failed: register anyway }
  EmitI32($E59C1004);   { ldr r1, [ip, #4]  ss_flags }
  EmitI32($E3110002);   { tst r1, #2        SS_DISABLE? }
  altKeep := CodeLen;
  EmitI32($0A000000);   { beq .keep         (patched) a stack is set: keep it }
  Patch32(altQFail, $1A000000 or (((CodeLen - altQFail - 8) div 4) and $FFFFFF));
  EmitI32($E59FC000); EmitI32($EA000000); EmitGlobRef(BSS_SIG_ALTSS);      { ip = &ss }
  EmitI32($E59F1000); EmitI32($EA000000); EmitGlobRef(BSS_SIG_ALTSTK);     { r1 = base }
  EmitI32($E58C1000);   { str r1, [ip]      ss_sp }
  EmitI32($E3A01000);   { mov r1, #0 }
  EmitI32($E58C1004);   { str r1, [ip, #4]  ss_flags = 0 }
  EmitI32($E3A01C80);   { mov r1, #$8000    ss_size = SIG_ALTSTACK_SIZE (32768) }
  EmitI32($E58C1008);   { str r1, [ip, #8]  ss_size }
  EmitI32($E1A0000C);   { mov r0, ip        new }
  EmitI32($E3A01000);   { mov r1, #0        old = nil }
  EmitI32($E3A070BA);   { mov r7, #186      sigaltstack }
  EmitI32($EF000000);   { svc #0 }
  Patch32(altKeep, $0A000000 or (((CodeLen - altKeep - 8) div 4) and $FFFFFF));
  EmitI32($E59FC000); EmitI32($EA000000); EmitGlobRef(BSS_SIG_SCRATCH);   { ip = &scratch }
  { handler = &dispatch, PC-relative (position independent) }
  movPos := CodeLen; EmitI32($E1A0200F);       { mov r2, pc   (r2 = movPos + 8) }
  EmitI32($E59F0000); EmitI32($EA000000);      { ldr r0, [pc]; b .+8 }
  EmitI32(dispatchAt - (movPos + 8));          { .word delta }
  EmitI32($E0800002);   { add r0, r0, r2 }
  EmitI32($E58C0000);   { str r0, [ip]      handler = dispatch }
  EmitI32($E3A00305);   { mov r0, #$14000000  SA_RESTORER|SA_RESTART }
  EmitI32($E3800004);   { orr r0, r0, #4      ...or SA_SIGINFO -> $14000004 }
  EmitI32($E3800408);   { orr r0, r0, #$08000000  ...or SA_ONSTACK -> $1C000004 }
  { SA_SIGINFO ($04) is what makes the kernel pass siginfo_t*/ucontext_t* in
    r1/r2 — without it the fault CAUSE is unknowable (si_code is the only
    carrier; see BSS_SIG_CODE). It is ALSO what selects the rt signal frame, so
    it is inseparable from the restorer's rt_sigreturn above: never set one
    without the other. }
  EmitI32($E58C0004);   { str r0, [ip, #4]  flags }
  { restorer = &restorer stub, PC-relative }
  movPos := CodeLen; EmitI32($E1A0200F);       { mov r2, pc }
  EmitI32($E59F0000); EmitI32($EA000000);
  EmitI32(restorerAt - (movPos + 8));
  EmitI32($E0800002);   { add r0, r0, r2 }
  EmitI32($E58C0008);   { str r0, [ip, #8]  restorer }
  EmitI32($E3A00000);   { mov r0, #0 }
  EmitI32($E58C000C);   { str r0, [ip, #12] mask lo }
  EmitI32($E58C0010);   { str r0, [ip, #16] mask hi }
  EmitI32($E1A00003);   { mov r0, r3        sig }
  EmitI32($E1A0100C);   { mov r1, ip        act }
  EmitI32($E3A02000);   { mov r2, #0 }
  EmitI32($E3A03008);   { mov r3, #8 }
  EmitI32($E3A070AE);   { mov r7, #174      rt_sigaction }
  EmitI32($EF000000);   { svc #0 }
  EmitI32($E8BD8080);   { pop {r7, pc} }

  Patch32(jmpOver, $EA000000 or ((((CodeLen - jmpOver - 8) div 4)) and $FFFFFF));
end;

procedure EmitIoLockStubsArm32;
{ --threadsafe statement-atomic console I/O, the arm32 port of EmitIoLockStubs.
  Reentrant owner-tid spinlock: BSS_IO_OWNER = owning tid (0 = free), BSS_IO_DEPTH
  = nesting depth (so a write-arg that itself writes cannot self-deadlock). gettid
  (svc 224) per I/O statement; LL/SC (ldrex/strex) spinlock with an explicit dmb
  ish barrier (ARM has no implicit acquire/release on ldrex/strex). Fronted by a
  branch so it is reached only via bl. r9=&owner, r10=&depth held across the
  gettid syscall (the EABI syscall preserves r4-r12). Hex verified vs clang. }
var jmpOver: Integer;
begin
  EmitI32($EA000000); jmpOver := CodeLen - 4;   { b .end (patched below) }
  IOLockAddr := CodeLen;
  EmitI32($E59F9000); EmitI32($EA000000); EmitGlobRef(BSS_IO_OWNER);   { ldr r9,[pc]; b; &owner }
  EmitI32($E59FA000); EmitI32($EA000000); EmitGlobRef(BSS_IO_DEPTH);   { ldr r10,[pc]; b; &depth }
  EmitI32($E3A070E0);   { mov r7, #224        gettid }
  EmitI32($EF000000);   { svc 0               r0 = tid }
  EmitI32($E5991000);   { ldr r1, [r9]        owner }
  EmitI32($E1510000);   { cmp r1, r0 }
  EmitI32($0A000006);   { beq bump  (+6, already ours) }
  EmitI32($E1991F9F);   { ldrex r1, [r9]      (spin) }
  EmitI32($E3510000);   { cmp r1, #0 }
  EmitI32($1AFFFFFC);   { bne spin  (-3, owned by other) }
  EmitI32($E1892F90);   { strex r2, r0, [r9]  take with our tid }
  EmitI32($E3520000);   { cmp r2, #0 }
  EmitI32($1AFFFFF9);   { bne spin  (-6, sc failed) }
  EmitI32($F57FF05B);   { dmb ish }
  EmitI32($E59A1000);   { ldr r1, [r10]       (bump) }
  EmitI32($E2811001);   { add r1, r1, #1 }
  EmitI32($E58A1000);   { str r1, [r10] }
  EmitI32($E12FFF1E);   { bx lr }

  IOUnlockAddr := CodeLen;
  EmitI32($E59F9000); EmitI32($EA000000); EmitGlobRef(BSS_IO_OWNER);   { ldr r9,[pc]; b; &owner }
  EmitI32($E59FA000); EmitI32($EA000000); EmitGlobRef(BSS_IO_DEPTH);   { ldr r10,[pc]; b; &depth }
  EmitI32($F57FF05B);   { dmb ish }
  EmitI32($E59A1000);   { ldr r1, [r10] }
  EmitI32($E2411001);   { sub r1, r1, #1 }
  EmitI32($E58A1000);   { str r1, [r10] }
  EmitI32($E3510000);   { cmp r1, #0 }
  EmitI32($1A000001);   { bne keep  (+1, still nested) }
  EmitI32($E3A02000);   { mov r2, #0 }
  EmitI32($E5892000);   { str r2, [r9]        release: owner := 0 }
  EmitI32($E12FFF1E);   { bx lr  (keep) }

  Patch32(jmpOver, $EA000000 or ((((CodeLen - jmpOver) div 4) - 2) and $00FFFFFF));
end;

{ ===== 64-bit (Int64/UInt64) value model: r0:r1 = lo:hi register pair =====
  Unlike the low-word fat-slot model for ordinary ordinals, true 8-byte values
  live in r0(low):r1(high) while in flight, are loaded/stored as two words, and
  have their own arithmetic/shift/compare sequences below. Mirrors the i386
  edx:eax model (ir_codegen386.inc). Producers of a 64-bit-typed node leave
  r0:r1; consumers needing only 32 bits keep r0 (correct truncation). }

function Is64BitArm32(tk: TTypeKind): Boolean;
begin
  Result := (tk = tyInt64) or (tk = tyUInt64);
end;

function Arm32AddrIsRagged(addrNode: Integer): Boolean;
{ The same bit xtensa reads, and it is set by the FRONTEND half of the fix
  (IRFieldRaggedBit in symtab.inc), so it is target-agnostic: it says this
  address came from a field of a record whose own offsets are not naturally
  aligned. arm32 only needs it for the VFP arms -- its integer loads and
  stores are plain `ldr`/`str`, which ARMv7 absorbs. }
begin
  Arm32AddrIsRagged := (addrNode >= 0) and (IRKind[addrNode] = IR_FIELD) and
                       (IRC[addrNode] = 1);
end;

function Arm32FloatAddrUnknown(addrNode: Integer): Boolean;
{ vldr and vstr fault at an address that is no multiple of four. What a pointer
  or a by-reference parameter points at may be a part of a packed record: a
  Variant in one faulted in every routine that got it. Variables, elements of
  dynamic arrays and fields of objects are aligned. C is not asked: a pointer
  of its own is aligned by the language.
  bug-a-a-double-at-an-odd-address-behind-a-pointer-faults-on-arm32 }
var n, si: Integer;
begin
  Arm32FloatAddrUnknown := Arm32AddrIsRagged(addrNode);
  if CProgramMode or (addrNode < 0) then Exit;
  n := addrNode;
  while (IRKind[n] = IR_FIELD) or (IRKind[n] = IR_INDEX) or (IRKind[n] = IR_BINOP) do
  begin
    if Arm32AddrIsRagged(n) then begin Arm32FloatAddrUnknown := True; Exit; end;
    n := IRA[n];
    if n < 0 then Exit;
  end;
  if (IRKind[n] = IR_LEA) or (IRKind[n] = IR_LOAD_SYM) then
  begin
    si := IRA[n];
    if (si < 0) or (si >= SymCount) then Exit;
    if Syms[si].Kind = skParam then
      Arm32FloatAddrUnknown := Syms[si].IsRef or ABIParamSlotHoldsValueAddr(si) or
                               (Syms[si].TypeKind = tyPointer)
    else
      Arm32FloatAddrUnknown := (IRKind[n] = IR_LOAD_SYM) and not Syms[si].IsArray and
                               (Syms[si].TypeKind <> tyClass);
  end
  else
    Arm32FloatAddrUnknown := IntToTypeKind(IRTk[n]) <> tyClass;
end;

{ Low-32 demand, riscv32's (d236b0481d) and xtensa's (a433449a66) ported.
  Pascal integer arithmetic is typed Int64, so `q := i * j` over Integers ran
  the r0:r1 pair path -- umull plus two cross multiplies and two adds -- and
  the store kept r0 only. A store to an integer of at most 4 bytes says so
  (Arm32Low32Demand, read and cleared at the top of IREmitNodeArm32, so it
  reaches exactly the next node), and a binop under it takes the 32-bit arm
  when that yields the same low word: + - * and or xor of word operands.
  Never under {$Q+} (IRIVal = 1): its check reads the high word.
  bug-o-every-integer-multiply-emits-four-multiplies-on-the-32-bit-backends-and-one-is-enough }
var
  Arm32Low32Demand: Boolean;

function Arm32NarrowBinop(node: Integer): Boolean;
var op: Integer; tk, lk, rk: TTypeKind;
begin
  Result := False;
  if IRIVal[node] = 1 then Exit;
  tk := IntToTypeKind(IRTk[node]);
  if not ((tk = tyInt64) or (tk = tyUInt64)) then Exit;
  op := IRC[node];
  if not ((op = Ord(tkPlus)) or (op = Ord(tkMinus)) or (op = Ord(tkStar)) or
          (op = Ord(tkAnd)) or (op = Ord(tkOr)) or (op = Ord(tkXor))) then Exit;
  lk := IRValueKind(IRA[node]);
  rk := IRValueKind(IRB[node]);
  { a pointer or class operand is one word as well, and so is a constant }
  Result := (TypeIsMachineInt(lk) or (lk = tyPointer) or (lk = tyClass) or
             (IRKind[IRA[node]] = IR_CONST_INT)) and
            (TypeIsMachineInt(rk) or (rk = tyPointer) or (rk = tyClass) or
             (IRKind[IRB[node]] = IR_CONST_INT));
end;

procedure EmitLoadVar64Arm32(idx: Integer);
{ Load an 8-byte slot into r0:r1 (lo:hi). r9 is the address scratch. }
begin
  if Syms[idx].Kind = skGlobal then
  begin
    EmitI32($E59F9000);  { ldr r9, [pc] }
    EmitI32($EA000000);  { b .+8 }
    EmitGlobRef(Syms[idx].Offset);
  end
  else
  begin
    EmitLoadImmArm32(9, Syms[idx].Offset);
    EmitI32($E08B9009);  { add r9, fp, r9 }
    if (Syms[idx].Kind = skParam) and Syms[idx].IsRef then
      EmitI32($E5999000);  { ldr r9, [r9] (forwarded slot addr) }
  end;
  EmitI32($E5990000);  { ldr r0, [r9] (lo) }
  EmitI32($E5991004);  { ldr r1, [r9, #4] (hi) }
end;

procedure EmitStoreVar64Arm32(idx: Integer);
{ Store r0:r1 (lo:hi) into an 8-byte slot. r9 is the address scratch. }
begin
  if Syms[idx].Kind = skGlobal then
  begin
    EmitI32($E59F9000);  { ldr r9, [pc] }
    EmitI32($EA000000);  { b .+8 }
    EmitGlobRef(Syms[idx].Offset);
  end
  else
  begin
    EmitLoadImmArm32(9, Syms[idx].Offset);
    EmitI32($E08B9009);  { add r9, fp, r9 }
    if (Syms[idx].Kind = skParam) and Syms[idx].IsRef then
      EmitI32($E5999000);  { ldr r9, [r9] }
  end;
  EmitI32($E5890000);  { str r0, [r9] (lo) }
  EmitI32($E5891004);  { str r1, [r9, #4] (hi) }
end;

procedure EmitNode64Arm32(node: Integer);
{ Emit node; guarantee its full 64-bit value sits in r0:r1. A 32-bit source is
  widened: sign-extend (signed) or zero-extend (unsigned) into r1. }
var ntk: TTypeKind;
begin
  IREmitNodeArm32(node);
  ntk := IntToTypeKind(IRTk[node]);
  if not Is64BitArm32(ntk) then
  begin
    if TypeSigned(ntk) then
      EmitI32($E1A01FC0)   { mov r1, r0, asr #31 }
    else
      EmitI32($E3A01000);  { mov r1, #0 }
  end;
end;

procedure EmitDivZeroCheckArm32(divisorInR1Only: Boolean);
{ Pre-divide zero check, arm32 leg. The 32-bit form tests r1 (the divisor); the
  64-bit form tests r0:r1 together, which is the software long-division core's
  entry convention -- r2 is free there, the core loads it one instruction later.
  Branches over a call to PXXDivZero, which never returns.

  arm32's sdiv/udiv do not trap (the ARM spec yields 0), and the software
  64-bit core just ran its loop, so before this `1 div 0` silently answered -1
  or 0 depending on which path it took. Shaped like EmitOvfCheckArm32 above.
  bug-a-the-div-by-zero-check-is-emitted-on-x86-64-only }
var pSkip, dzProc: Integer;
begin
  dzProc := DivZeroCheckProc;
  if dzProc < 0 then Exit;
  if divisorInR1Only then
    EmitI32($E3510000)                       { cmp r1, #0 }
  else
    EmitI32($E1902001);                      { orrs r2, r0, r1  (zero iff both halves are) }
  pSkip := CodeLen;
  EmitI32($1A000000);                        { bne .ok  (imm24 patched below) }
  EmitCallProc(dzProc);
  Patch32(pSkip, $1A000000 or ((((CodeLen - pSkip - 8) div 4)) and $00FFFFFF));
end;

procedure EmitUDivMod64Arm32(wantMod: Boolean);
{ Unsigned 64-bit divide. Pre: [sp]=N.lo, [sp+4]=N.hi (dividend); divisor in
  r0:r1. Restoring binary long division, 64 iterations MSB-first. Post: the
  8-byte dividend is popped; quotient (or remainder when wantMod) in r0:r1.
  Clobbers r2..r6, r9. }
var loopOff, skip1, jaOff, skip2: Integer;
begin
  { One guard covers BOTH 64-bit cores: the signed one negates the divisor and
    then calls this, and a zero divisor is still zero after negation. }
  EmitDivZeroCheckArm32(False);
  EmitI32($E59D2000);  { ldr r2, [sp]    (NQ.lo) }
  EmitI32($E59D3004);  { ldr r3, [sp, #4] (NQ.hi) }
  EmitI32($E3A04000);  { mov r4, #0  (R.lo) }
  EmitI32($E3A05000);  { mov r5, #0  (R.hi) }
  EmitI32($E3A06040);  { mov r6, #64 (count) }
  loopOff := CodeLen;
  EmitI32($E1B02082);  { lsls r2, r2, #1 }
  EmitI32($E0B33003);  { adcs r3, r3, r3 }
  EmitI32($E0B44004);  { adcs r4, r4, r4 }
  EmitI32($E0A55005);  { adc  r5, r5, r5 }
  EmitI32($E1550001);  { cmp r5, r1  (R.hi vs D.hi) }
  skip1 := CodeLen; EmitI32($3A000000);  { bcc .skip (R.hi < D.hi) }
  jaOff := CodeLen;  EmitI32($8A000000);  { bhi .sub (R.hi > D.hi) }
  EmitI32($E1540000);  { cmp r4, r0  (R.lo vs D.lo) }
  skip2 := CodeLen; EmitI32($3A000000);  { bcc .skip }
  Patch32(jaOff, $8A000000 or ((((CodeLen - jaOff) div 4) - 2) and $00ffffff));  { .sub: }
  EmitI32($E0544000);  { subs r4, r4, r0 }
  EmitI32($E0C55001);  { sbc  r5, r5, r1 }
  EmitI32($E3822001);  { orr  r2, r2, #1 (quotient bit) }
  Patch32(skip1, $3A000000 or ((((CodeLen - skip1) div 4) - 2) and $00ffffff));  { .skip: }
  Patch32(skip2, $3A000000 or ((((CodeLen - skip2) div 4) - 2) and $00ffffff));
  EmitI32($E2566001);  { subs r6, r6, #1 }
  EmitI32($1A000000 or ((((loopOff - CodeLen) div 4) - 2) and $00ffffff));  { bne .loop }
  EmitI32($E28DD008);  { add sp, sp, #8 (pop dividend) }
  if wantMod then
  begin
    EmitI32($E1A00004);  { mov r0, r4 }
    EmitI32($E1A01005);  { mov r1, r5 }
  end
  else
  begin
    EmitI32($E1A00002);  { mov r0, r2 }
    EmitI32($E1A01003);  { mov r1, r3 }
  end;
end;

procedure EmitIDivMod64Arm32(wantMod: Boolean);
{ Signed 64-bit divide/mod, same calling convention as the unsigned core.
  Truncated division: quotient sign = dividend xor divisor, remainder takes the
  dividend's sign. Operands are made non-negative in place, the unsigned core
  runs, then the result sign is applied. Sign flags live in r7 across the core
  (the core does not touch r7). }
var dpos, npos, doneOff: Integer;
begin
  EmitI32($E3A07000);  { mov r7, #0 (flags) }
  EmitI32($E3510000);  { cmp r1, #0 (divisor sign) }
  dpos := CodeLen; EmitI32($5A000000);  { bpl .dpos }
  EmitI32($E2700000);  { rsbs r0, r0, #0 }
  EmitI32($E2E11000);  { rsc  r1, r1, #0 (abs divisor) }
  EmitI32($E2277001);  { eor  r7, r7, #1 (negate quotient) }
  Patch32(dpos, $5A000000 or ((((CodeLen - dpos) div 4) - 2) and $00ffffff));  { .dpos: }
  EmitI32($E59D2000);  { ldr r2, [sp]    (N.lo) }
  EmitI32($E59D3004);  { ldr r3, [sp, #4] (N.hi) }
  EmitI32($E3530000);  { cmp r3, #0 (dividend sign) }
  npos := CodeLen; EmitI32($5A000000);  { bpl .npos }
  EmitI32($E2722000);  { rsbs r2, r2, #0 }
  EmitI32($E2E33000);  { rsc  r3, r3, #0 (abs dividend) }
  EmitI32($E58D2000);  { str r2, [sp] }
  EmitI32($E58D3004);  { str r3, [sp, #4] }
  EmitI32($E2277001);  { eor r7, r7, #1 (flip quotient negate) }
  EmitI32($E3877002);  { orr r7, r7, #2 (negate remainder) }
  Patch32(npos, $5A000000 or ((((CodeLen - npos) div 4) - 2) and $00ffffff));  { .npos: }
  EmitUDivMod64Arm32(wantMod);  { result in r0:r1 }
  if wantMod then
    EmitI32($E3170002)   { tst r7, #2 }
  else
    EmitI32($E3170001);  { tst r7, #1 }
  doneOff := CodeLen; EmitI32($0A000000);  { beq .done }
  EmitI32($E2700000);  { rsbs r0, r0, #0 }
  EmitI32($E2E11000);  { rsc  r1, r1, #0 (apply sign) }
  Patch32(doneOff, $0A000000 or ((((CodeLen - doneOff) div 4) - 2) and $00ffffff));  { .done: }
end;

procedure EmitOvfCheckArm32(skipCondBranch: Integer);
{ {$Q+} overflow trap, arm32 leg: emit the given conditional SKIP branch
  (a b<cond> encoding, imm24 patched here) around a PXXOverflow call —
  taken only when the just-set flags report a wrapped 64-bit result
  (feature-overflow-checks-cross-and-intrinsics). }
var pSkip, procIdx: Integer;
begin
  pSkip := CodeLen;
  EmitI32(skipCondBranch);
  procIdx := FindProc('PXXOverflow');
  if procIdx < 0 then
    Error('{$Q+}: PXXOverflow runtime helper not found (builtinheap not loaded)');
  EmitCallProc(procIdx);
  Patch32(pSkip, skipCondBranch or ((((CodeLen - pSkip - 8) div 4)) and $00FFFFFF));
end;

procedure EmitBinop64Arm32(left, right, op: Integer; signedOp: Boolean;
  qchk, qchkUns: Boolean);
{ Evaluate (left OP right) as a 64-bit operation. left is spilled to the stack
  ([sp]=lo, [sp+4]=hi); right is materialised into r0:r1. Arithmetic/bit ops
  leave the 64-bit result in r0:r1; comparisons leave 0/1 in r0. }
begin
  EmitNode64Arm32(left);
  EmitI32($E92D0003);   { push {r0, r1} (left lo, hi) }
  EmitNode64Arm32(right);  { right -> r0:r1 }

  if (op = Ord(tkDiv)) or (op = Ord(tkMod)) then
  begin
    if signedOp then EmitIDivMod64Arm32(op = Ord(tkMod))
    else EmitUDivMod64Arm32(op = Ord(tkMod));
    Exit;
  end;

  if (op = Ord(tkShl)) or (op = Ord(tkShrLogical)) or (op = Ord(tkShr)) then
  begin
    { shift count in r0 (right.lo); value = left popped into r2:r3. }
    EmitI32($E8BD000C);  { pop {r2, r3} (value lo, hi) }
    { A <8-byte LEFT operand reaches this pair path SIGN-EXTENDED by the
      64-bit promotion, but Pascal `shr`/`shl` operate at the OPERAND's
      width: `longint($80000000) shr 9` is a 32-bit LOGICAL shift, not a
      64-bit shift of the sign-extended pair. Mirror the x86-64 fix
      (bug-shl-signed-integer-width): zero the hi word before a logical shr;
      re-derive the narrow result after a shl. Found by the first
      --wide --cross pasmith run (seed 60). }
    if (op = Ord(tkShrLogical)) and (TypeSlotSize(IntToTypeKind(IRTk[left])) < 8) then
      EmitI32($E3A03000); { mov r3, #0 (32-bit operand: zero-extend) }
    EmitI32($E250C020);  { subs r12, r0, #32 (n-32) }
    if op = Ord(tkShl) then
    begin
      { n>=32: hi = lo << (n-32); lo = 0 }
      EmitI32($51A01C12);  { lslpl r1, r2, r12 }
      EmitI32($53A00000);  { movpl r0, #0 }
      { n<32: hi = (hi<<n)|(lo>>(32-n)); lo = lo<<n }
      EmitI32($4260C020);  { rsbmi r12, r0, #32 }
      EmitI32($41A01013);  { lslmi r1, r3, r0 }
      EmitI32($41811C32);  { orrmi r1, r1, r2, lsr r12 }
      EmitI32($41A00012);  { lslmi r0, r2, r0 }
      if TypeSlotSize(IntToTypeKind(IRTk[left])) < 8 then
      begin
        { narrow operand: result = low 32 bits, sign/zero-extended
          (longint(1) shl 31 = -2147483648, matching FPC and x86-64). }
        if TypeSigned(IntToTypeKind(IRTk[left])) then
          EmitI32($E1A01FC0)  { asr r1, r0, #31 (sign-extend) }
        else
          EmitI32($E3A01000); { mov r1, #0 (zero-extend) }
      end;
    end
    else if op = Ord(tkShr) then   { not signedOp: an unsigned COUNT is no reason to shift in zeros }
    begin
      { C signed '>>' — arithmetic. n>=32: lo = hi>>a(n-32); hi = sign(hi) }
      EmitI32($51A00C53);  { asrpl r0, r3, r12 }
      EmitI32($51A01FC3);  { asrpl r1, r3, #31 (sign-fill hi) }
      { n<32: lo = (lo>>n)|(hi<<(32-n)); hi = hi>>a n }
      EmitI32($4260C020);  { rsbmi r12, r0, #32 }
      EmitI32($41A04C13);  { lslmi r4, r3, r12 (hi<<(32-n)) }
      EmitI32($41A01053);  { asrmi r1, r3, r0  (hi>>a n) }
      EmitI32($41A00032);  { lsrmi r0, r2, r0  (lo>>n, logical for lo bits) }
      EmitI32($41800004);  { orrmi r0, r0, r4 }
    end
    else
    begin
      { Pascal 'shr' (tkIdent) or C unsigned '>>' — logical.
        n>=32: lo = hi>>(n-32); hi = 0 }
      EmitI32($51A00C33);  { lsrpl r0, r3, r12 }
      EmitI32($53A01000);  { movpl r1, #0 }
      { n<32: lo = (lo>>n)|(hi<<(32-n)); hi = hi>>n }
      EmitI32($4260C020);  { rsbmi r12, r0, #32 }
      EmitI32($41A04C13);  { lslmi r4, r3, r12 (hi<<(32-n)) }
      EmitI32($41A01033);  { lsrmi r1, r3, r0  (hi>>n) }
      EmitI32($41A00032);  { lsrmi r0, r2, r0  (lo>>n) }
      EmitI32($41800004);  { orrmi r0, r0, r4 }
    end;
    Exit;
  end;

  EmitI32($E8BD000C);  { pop {r2, r3} (left lo, hi) }

  if op = Ord(tkPlus) then
  begin
    EmitI32($E0920000);  { adds r0, r2, r0 }
    if qchk then
    begin
      { {$Q+}: flag-setting hi-word adc; trap on V (signed) / C set (unsigned
        wrap). Checked MUL is not ported to the 32-bit pairs yet. }
      EmitI32($E0B31001);                        { adcs r1, r3, r1 }
      if qchkUns then EmitOvfCheckArm32($3A000000)  { bcc skip }
      else EmitOvfCheckArm32($7A000000);            { bvc skip }
    end
    else
      EmitI32($E0A31001);  { adc  r1, r3, r1 }
  end
  else if op = Ord(tkMinus) then
  begin
    EmitI32($E0520000);  { subs r0, r2, r0 }
    if qchk then
    begin
      EmitI32($E0D31001);                        { sbcs r1, r3, r1 }
      if qchkUns then EmitOvfCheckArm32($2A000000)  { bcs skip (CC = borrow) }
      else EmitOvfCheckArm32($7A000000);            { bvc skip }
    end
    else
      EmitI32($E0C31001);  { sbc  r1, r3, r1 }
  end
  else if op = Ord(tkStar) then
  begin
    if qchk and qchkUns then
    begin
      { {$Q+} unsigned checked mul: verdict in r4 BEFORE the product (the
        block below clobbers r1/r3) — both hi words non-zero, either cross
        product's high half non-zero, or the result-hi sum carries. Signed
        checked mul stays deferred on the 32-bit pairs. }
      EmitI32($E3A04000);  { mov r4, #0 }
      EmitI32($E3530000);  { cmp r3, #0 (a_hi) }
      EmitI32($13510000);  { cmpne r1, #0 (b_hi) }
      EmitI32($13A04001);  { movne r4, #1 (both non-zero) }
      EmitI32($E08C5192);  { umull r5, r12, r2, r1 (Alo*Bhi) }
      EmitI32($E35C0000);  { cmp r12, #0 }
      EmitI32($13844001);  { orrne r4, r4, #1 }
      EmitI32($E08C5093);  { umull r5, r12, r3, r0 (Ahi*Blo) }
      EmitI32($E35C0000);  { cmp r12, #0 }
      EmitI32($13844001);  { orrne r4, r4, #1 }
      EmitI32($E08C5092);  { umull r5, r12, r2, r0 (Alo*Blo; r12 = high) }
      EmitI32($E0050192);  { mul r5, r2, r1 (lo(Alo*Bhi)) }
      EmitI32($E09CC005);  { adds r12, r12, r5 }
      EmitI32($23844001);  { orrcs r4, r4, #1 (carry out of result-hi) }
      EmitI32($E0050093);  { mul r5, r3, r0 (lo(Ahi*Blo)) }
      EmitI32($E09CC005);  { adds r12, r12, r5 }
      EmitI32($23844001);  { orrcs r4, r4, #1 }
    end;
    { A=left(r2:r3), B=right(r0:r1). low 64 of A*B. }
    EmitI32($E0010192);  { mul r1, r2, r1  (Alo*Bhi) }
    EmitI32($E0030093);  { mul r3, r3, r0  (Ahi*Blo) }
    EmitI32($E0811003);  { add r1, r1, r3  (cross) }
    EmitI32($E08C3092);  { umull r3, r12, r2, r0 (Alo*Blo) }
    EmitI32($E08C1001);  { add r1, r12, r1 (hi += high(Alo*Blo)) }
    EmitI32($E1A00003);  { mov r0, r3 (lo) }
    if qchk and qchkUns then
    begin
      EmitI32($E3540000);  { cmp r4, #0 }
      EmitOvfCheckArm32($0A000000);  { beq skip (no overflow) }
    end;
  end
  else if op = Ord(tkAnd) then
  begin
    EmitI32($E0020000);  { and r0, r2, r0 }
    EmitI32($E0031001);  { and r1, r3, r1 }
  end
  else if op = Ord(tkOr) then
  begin
    EmitI32($E1820000);  { orr r0, r2, r0 }
    EmitI32($E1831001);  { orr r1, r3, r1 }
  end
  else if op = Ord(tkXor) then
  begin
    EmitI32($E0220000);  { eor r0, r2, r0 }
    EmitI32($E0231001);  { eor r1, r3, r1 }
  end
  else if (op = Ord(tkEq)) or (op = Ord(tkNeq)) then
  begin
    EmitI32($E0222000);  { eor r2, r2, r0 (lo diff) }
    EmitI32($E0233001);  { eor r3, r3, r1 (hi diff) }
    EmitI32($E1822003);  { orr r2, r2, r3 (0 iff equal) }
    EmitI32($E3520000);  { cmp r2, #0 }
    EmitI32($E3A00000);  { mov r0, #0 }
    if op = Ord(tkEq) then EmitI32($03A00001)   { moveq r0, #1 }
    else EmitI32($13A00001);                     { movne r0, #1 }
  end
  else if (op = Ord(tkLt)) or (op = Ord(tkLe)) or
          (op = Ord(tkGt)) or (op = Ord(tkGe)) then
  begin
    { Avoid relying on Z (sbcs sets Z from the high word only). lt/ge subtract
      left-right; gt/le subtract right-left, so the result uses only the
      Z-free conditions lt/lo (for lt,gt) or ge/hs (for le,ge). }
    if (op = Ord(tkLt)) or (op = Ord(tkGe)) then
    begin
      EmitI32($E0522000);  { subs r2, r2, r0 (left.lo-right.lo) }
      EmitI32($E0D33001);  { sbcs r3, r3, r1 (left.hi-right.hi) }
    end
    else
    begin
      EmitI32($E0500002);  { subs r0, r0, r2 (right.lo-left.lo) }
      EmitI32($E0D11003);  { sbcs r1, r1, r3 (right.hi-left.hi) }
    end;
    EmitI32($E3A00000);  { mov r0, #0 }
    if (op = Ord(tkLt)) or (op = Ord(tkGt)) then
    begin
      if signedOp then EmitI32($B3A00001)   { movlt r0, #1 }
      else EmitI32($33A00001);               { movlo r0, #1 }
    end
    else
    begin
      if signedOp then EmitI32($A3A00001)   { movge r0, #1 }
      else EmitI32($23A00001);               { movhs r0, #1 }
    end;
  end
  else
    Error('target arm32: 64-bit binop operator not yet supported');
end;

procedure EmitwriteUInt64Arm32;
{ r0:r1 = unsigned 64-bit value -> decimal on stdout. Repeated divide-by-10 via
  a 64-iteration bit loop; digits grow downward from the INTBUF tail. }
var digitLoop, bitLoop, noSub: Integer;
begin
  EmitI32($E3A08000);  { mov r8, #0 (digit count) }
  EmitI32($E59F5000);  { ldr r5, [pc] }
  EmitI32($EA000000);  { b .+8 }
  EmitGlobRef(BSS_INTBUF + INTBUF_SIZE);
  digitLoop := CodeLen;
  EmitI32($E3A02000);  { mov r2, #0 (remainder) }
  EmitI32($E3A03040);  { mov r3, #64 (bit count) }
  bitLoop := CodeLen;
  EmitI32($E1B00080);  { lsls r0, r0, #1 }
  EmitI32($E0B11001);  { adcs r1, r1, r1 }
  EmitI32($E0A22002);  { adc  r2, r2, r2 }
  EmitI32($E352000A);  { cmp r2, #10 }
  noSub := CodeLen; EmitI32($3A000000);  { blo .nosub }
  EmitI32($E242200A);  { sub r2, r2, #10 }
  EmitI32($E3800001);  { orr r0, r0, #1 }
  Patch32(noSub, $3A000000 or ((((CodeLen - noSub) div 4) - 2) and $00ffffff));  { .nosub: }
  EmitI32($E2533001);  { subs r3, r3, #1 }
  EmitI32($1A000000 or ((((bitLoop - CodeLen) div 4) - 2) and $00ffffff));  { bne .bitLoop }
  EmitI32($E2822030);  { add r2, r2, #48 (ascii) }
  EmitI32($E2455001);  { sub r5, r5, #1 }
  EmitI32($E5C52000);  { strb r2, [r5] }
  EmitI32($E2888001);  { add r8, r8, #1 }
  EmitI32($E1903001);  { orrs r3, r0, r1 (quotient == 0 ?) }
  EmitI32($1A000000 or ((((digitLoop - CodeLen) div 4) - 2) and $00ffffff));  { bne .digitLoop }
  EmitI32($E1A02008);  { mov r2, r8 (len) }
  EmitI32($E1A01005);  { mov r1, r5 (buf) }
  EmitI32($E3A00000 + CurWriteFd);  { mov r0, #fd }
  EmitI32($E3A07004);  { mov r7, #4 (write) }
  EmitI32($EF000000);  { svc #0 }
end;

procedure EmitwriteInt64Arm32;
{ r0:r1 = signed 64-bit value -> decimal on stdout. }
var posOff: Integer;
begin
  EmitI32($E3510000);  { cmp r1, #0 }
  posOff := CodeLen; EmitI32($5A000000);  { bpl .positive }
  EmitI32($E2700000);  { rsbs r0, r0, #0 }
  EmitI32($E2E11000);  { rsc  r1, r1, #0 (negate) }
  EmitI32($E92D0003);  { push {r0, r1} }
  EmitwriteSyscallArm32(MINUS_OFFSET, 1);
  EmitI32($E8BD0003);  { pop {r0, r1} }
  Patch32(posOff, $5A000000 or ((((CodeLen - posOff) div 4) - 2) and $00ffffff));  { .positive: }
  EmitwriteUInt64Arm32;
end;


procedure EmitLoadArgvPtrArm32;
{ On entry r0 = argv index. Returns r0 = argv[index] C-string pointer. }
begin
  { BOUND THE INDEX AGAINST argc, which this used to skip entirely: the index
    was scaled and added to the argv base with no compare, so ParamStr(3) with
    no arguments read past argv's NULL terminator into envp and returned 62
    characters of an ENVIRONMENT string -- or segfaulted where that slot was
    unmapped. The compare is UNSIGNED (CS/CC, not GE/LT) so a negative index is
    rejected by the same instruction, exactly as x86-64's `jb` does.

    Predicated rather than branched: ARM's conditional execution expresses
    "in range: index it; out of range: nil" without a forward patch, and this
    is the ONE loader both the managed and the frozen path call, so both are
    fixed here. Out of range yields nil, which PXXStrFromLit's caller and the
    frozen copy below both already have to handle.
    bug-a-argv-to-frozen-string-is-unchecked-on-four-untested-targets }
  EmitI32($E59F1000);                 { ldr r1, [pc] }
  EmitI32($EA000000);                 { b .+8 }
  EmitGlobRef(BSS_INITIAL_RSP);
  EmitI32($E5911000);                 { ldr r1, [r1] = initial sp }
  EmitI32($E5912000);                 { ldr r2, [r1] = argc }
  EmitI32($E1500002);                 { cmp r0, r2 (unsigned) }
  EmitI32($31A00100);                 { lslcc r0, r0, #2 }
  EmitI32($32811004);                 { addcc r1, r1, #4 (argv base) }
  EmitI32($30810000);                 { addcc r0, r1, r0 }
  EmitI32($35900000);                 { ldrcc r0, [r0] = argv[index] }
  EmitI32($23A00000);                 { movcs r0, #0 (out of range -> nil) }
end;

procedure EmitArgvToAnsiStringArm32;
{ On entry r0 = argv index. Returns r0 = managed string handle. }
var procIdx, loopStart, donePos, nilPos: Integer;
begin
  EmitLoadArgvPtrArm32;               { r0 = src, nil when out of range }
  EmitI32($E1A01000);                 { mov r1, r0 (src) }
  EmitI32($E3A02000);                 { mov r2, #0 (len) }
  { a nil src must not enter the loop -- the first ldrb would fault }
  EmitI32($E3510000);                 { cmp r1, #0 }
  nilPos := CodeLen;
  EmitI32($0A000000);                 { beq done }
  loopStart := CodeLen;
  EmitI32($E7D13002);                 { ldrb r3, [r1, r2] }
  EmitI32($E3530000);                 { cmp r3, #0 }
  donePos := CodeLen;
  EmitI32($0A000000);                 { beq done }
  EmitI32($E2822001);                 { add r2, r2, #1 }
  EmitI32($EA000000 or ((((loopStart - CodeLen) div 4) - 2) and $00ffffff));
  Patch32(donePos, $0A000000 or ((((CodeLen - donePos) div 4) - 2) and $00ffffff));
  Patch32(nilPos, $0A000000 or ((((CodeLen - nilPos) div 4) - 2) and $00ffffff));
  EmitI32($E1A00002);                 { mov r0, r2 (len) }
  procIdx := FindProc('PXXStrFromLit');
  if procIdx < 0 then Error('compiler error: PXXStrFromLit not found');
  EmitCallProc(procIdx);                   { r0 = managed handle }
end;

procedure EmitArgvToFixedStringArm32(dstIdx: Integer);
{ On entry r0 = argv index. Copy argv[index] into fixed string dstIdx. }
var loopStart, donePos, capDone, nilPos: Integer;
begin
  EmitLoadArgvPtrArm32;               { r0 = src, nil when out of range }
  EmitI32($E1A05000);                 { mov r5, r0 (src) }
  EmitI32($E3A04000);                 { mov r4, #0 (len) }
  { a nil src must not enter the loop -- the first ldrb would fault }
  EmitI32($E3550000);                 { cmp r5, #0 }
  nilPos := CodeLen;
  EmitI32($0A000000);                 { beq done }
  loopStart := CodeLen;
  EmitI32($E7D58004);                 { ldrb r8, [r5, r4] }
  EmitI32($E3580000);                 { cmp r8, #0 }
  donePos := CodeLen;
  EmitI32($0A000000);                 { beq done }
  EmitI32($E2844001);                 { add r4, r4, #1 }
  EmitI32($EA000000 or ((((loopStart - CodeLen) div 4) - 2) and $00ffffff));
  Patch32(donePos, $0A000000 or ((((CodeLen - donePos) div 4) - 2) and $00ffffff));
  Patch32(nilPos, $0A000000 or ((((CodeLen - nilPos) div 4) - 2) and $00ffffff));
  { 255, not 256. FPC answers 255 for this program (ParamStr returns a
    ShortString) and so do x86-64, riscv32 and xtensa via FROZEN_CSTR_CAP;
    arm32, aarch64 and i386 each capped at 256 and were the only three that
    disagreed. Measured, not read: `Length(ParamStr(1))` with a 300-byte
    argument printed 256 here and 255 on the other three. }
  EmitI32($E35400FF);                 { cmp r4, #FROZEN_CSTR_CAP }
  capDone := CodeLen;
  EmitI32($DA000000);                 { ble cap_done }
  EmitLoadImmArm32(4, FROZEN_CSTR_CAP);
  Patch32(capDone, $DA000000 or ((((CodeLen - capDone) div 4) - 2) and $00ffffff));
  EmitLoadVarAddrArm32(dstIdx);       { r0 = dst }
  EmitI32($E5804000);                 { str r4, [r0] }
  EmitI32($E3A01000);                 { mov r1, #0 }
  EmitI32($E5801004);                 { str r1, [r0, #4] }
  EmitI32($E2806008);                 { add r6, r0, #8 }
  EmitArm32CopyBytes(4, 5, 6);
end;

{ ---- Float support (VFP). Value model: float-typed IR nodes leave their
  value in d0 (a second channel besides r0); spills use vpush/vpop. Float ->
  text goes through the portable builtinheap helpers (PXXWriteFloat*). ---- }

procedure EmitIntToD0Arm32Tk(srcTk: TTypeKind);
{ integer value -> d0, by source type. 32-bit signed via VFP vcvt.f64.s32;
  unsigned 32-bit via vcvt.f64.u32; a 64-BIT source (r0:r1 pair) routes
  through the softfloat __pxx_l2d / __pxx_ul2d kernels — the 32-bit vcvt
  consumed only r0, so `d := int64var` silently dropped the high word
  (bug-cross-32bit-int64-to-double-low-word). Falls back to the 32-bit
  signed path when softfloat is absent (minimal no-builtin programs). }
var procIdx: Integer;
begin
  if (srcTk = tyInt64) or (srcTk = tyUInt64) then
  begin
    if srcTk = tyUInt64 then procIdx := FindProc('__pxx_ul2d')
    else procIdx := FindProc('__pxx_l2d');
    if procIdx >= 0 then
    begin
      EmitCallProc(procIdx);            { r0:r1 = Int64 arg -> r0:r1 = double bits }
      EmitI32($EC410B10);               { vmov d0, r0, r1 }
      Exit;
    end;
  end;
  if (srcTk = tyUInt32) or (srcTk = tyNativeUInt) then
  begin
    { unsigned 32-bit: vcvt.f64.u32 — the signed form read cardinal >= 2^31
      as negative. }
    EmitI32($EE000A10);  { vmov s0, r0 }
    EmitI32($EEB80B40);  { vcvt.f64.u32 d0, s0 }
    Exit;
  end;
  EmitI32($EE000A10);  { vmov s0, r0 }
  EmitI32($EEB80BC0);  { vcvt.f64.s32 d0, s0 }
end;

procedure EmitIntToD0Arm32;
{ signed r0 -> d0 }
begin
  EmitIntToD0Arm32Tk(tyInteger);
end;

procedure EmitWriteCStrArm32;
{ r0 = PChar (NUL-terminated) -> strlen + write to stdout. Mirrors x86-64
  EmitWriteCStr so write(PChar) prints the string, not the pointer value. }
begin
  EmitI32($E1A01000);   { mov r1, r0 (buf) }
  EmitI32($E3A02000);   { mov r2, #0 (len) }
  { scan: }
  EmitI32($E5D03000);   { ldrb r3, [r0] }
  EmitI32($E3530000);   { cmp r3, #0 }
  EmitI32($0A000002);   { beq done }
  EmitI32($E2800001);   { add r0, r0, #1 }
  EmitI32($E2822001);   { add r2, r2, #1 }
  EmitI32($EAFFFFF9);   { b scan }
  { done: }
  EmitI32($E3A00000 + CurWriteFd);   { mov r0, #fd }
  EmitI32($E3A07004);   { mov r7, #4 (sys_write) }
  EmitI32($EF000000);   { svc #0 }
end;

procedure EmitFloatCallWriterArm32(const name: AnsiString; a1: Integer; a2: Integer; passArgs: Boolean);
{ d0 = value. Spill to a stack slot, pass its address (plus decimals and the
  field WIDTH for the fixed writer) to the builtinheap float writer. }
var procIdx: Integer;
begin
  EmitI32($ED2D0B02);            { vpush {d0} }
  EmitI32($E1A0000D);            { mov r0, sp (slot addr) }
  { Fixed takes (p, decimals, width), Sci now takes (p, fracdigits, expdigits),
    Nat takes p alone. `passArgs` says which explicitly — inferring it from
    `decs >= 0` worked only while Nat and Sci were both called with -1. }
  if passArgs then
  begin
    EmitLoadImmArm32(1, a1);     { r1 = arg1 }
    EmitLoadImmArm32(2, a2);     { r2 = arg2 }
  end;
  procIdx := FindProc(name);
  if procIdx < 0 then Error('compiler error: float writer helper not found');
  EmitCallProc(procIdx);
  EmitI32($E28DD008);            { add sp, sp, #8 (drop slot) }
end;

procedure EmitVarHelperCallArm32(const name: AnsiString);
{ r0 = variant slot address; r0-r3 preserved. }
var procIdx: Integer;
begin
  EmitI32($E92D000F);            { push {r0-r3} }
  procIdx := FindProc(name);
  if procIdx < 0 then Error('compiler error: variant helper not found');
  EmitCallProc(procIdx);
  EmitI32($E8BD000F);            { pop {r0-r3} }
end;

procedure EmitVariantFillArm32(tag: Integer; payloadTk: TTypeKind);
{ r0 = variant slot address; payload on the stack: vpush'd d0 for a double, a
  pushed {r0,r1} pair for an Int64/UInt64 (so [sp] is the lo word), else a
  pushed 4-byte word. Clears the old value, stores tag + payload, leaves the
  slot address in r0.

  The high word is chosen from the payload's TYPE, not from the tag — see the
  i386 twin EmitVariantFill386 for the full note. In short: an Int64 payload
  never had a high half to store here, so `v := l` with l: Int64 = 5000000000
  stored 705032704 and with l = -12 stored 4294967284; and tyNativeInt maps to
  VT_INT64, so a negative NativeInt was zero-filled into its unsigned reading.
  bug-a-an-int64-assigned-to-a-variant-truncates-to-32-bits-on-i386-and-arm32 }
begin
  EmitVarHelperCallArm32('PXXVarClear');
  EmitLoadImmArm32(1, tag);
  EmitI32($E5801000);                  { str r1, [r0] }
  EmitI32($E3A01000);                  { mov r1, #0 }
  EmitI32($E5801004);                  { str r1, [r0, #4] }
  if TypeIsFloat(payloadTk) then
  begin
    EmitI32($ECBD0B02);                { vpop {d0} }
    EmitI32($EC521B10);                { vmov r1, r2, d0; the slot may lie in a packed record }
    EmitI32($E5801008);                { str r1, [r0, #8] }
    EmitI32($E580200C);                { str r2, [r0, #12] }
  end
  else if Is64BitArm32(payloadTk) then
  begin
    EmitI32($E8BD0006);                { pop {r1, r2} (lo, hi) }
    EmitI32($E5801008);                { str r1, [r0, #8] }
    EmitI32($E580200C);                { str r2, [r0, #12] }
  end
  else
  begin
    EmitI32($E8BD0002);                { pop {r1} (payload) }
    EmitI32($E5801008);                { str r1, [r0, #8] }
    if TypeSigned(payloadTk) then
    begin
      EmitI32($E1A02FC1);              { asr r2, r1, #31 (sign) }
      EmitI32($E580200C);              { str r2, [r0, #12] }
    end
    else
    begin
      EmitI32($E3A02000);              { mov r2, #0 }
      EmitI32($E580200C);              { str r2, [r0, #12] }
    end;
  end;
  { A nil CLASS payload is Python's None: retag VT_EMPTY, as x86-64's inline
    fill does (PXXVarNilObjIsNone). The slot address survives the call. }
  if payloadTk = tyClass then EmitVarHelperCallArm32('PXXVarNilObjIsNone');
end;

procedure EmitLoadVariantAddrArm32(node: Integer);
{ Address of a variant slot for value-position variant nodes. }
begin
  { A POINTER-typed symbol (a NilPy nonlocal cell pointer) is not itself a
    variant slot: its VALUE is the slot's address. Taking the symbol's own
    address copied 16 bytes of stack out of a 4-byte pointer slot, so an
    untyped parameter held in a cell read back empty on every 32-bit target.
    x86-64's var_store never came here (it asks IREmitNode). Twin in each
    32-bit backend's EmitLoadVariantAddr*; test/test_nilpy_lifted_closure_slots_on_32bit. }
  if (IRKind[node] = IR_LOAD_SYM) and (Syms[IRA[node]].TypeKind = tyPointer) then
    IREmitNodeArm32(node)
  else if IRKind[node] = IR_LOAD_SYM then
    EmitLoadVarAddrArm32(IRA[node])
  else if IRKind[node] = IR_LOAD_MEM then
    IREmitNodeArm32(IRA[node])
  else
    IREmitNodeArm32(node);
end;

procedure EmitAnsiStringFromNodeArm32(valNode: Integer);
{ Build a managed AnsiString handle in r0 from a char, inline string, literal,
  or existing AnsiString-like expression. Existing handles are retained unless
  they are fresh owners produced by concat/user function results. }
var sVal: AnsiString; si, procIdx: Integer; tk: TTypeKind;
begin
  if IRKind[valNode] = IR_CONST_STR then
  begin
    sVal := GetTokenStrFromRaw(IRA[valNode], IRB[valNode]);
    si := InternStr(sVal);
    { The twin of EmitStaticLitHandle in ir_codegen.inc — read THAT for why a
    literal needs no allocation and, load-bearingly, why it needs NO RETAIN. The
    short version: emit.inc writes a full saturated header for every literal on
    every target, and this backend calls PXXStrDecRef, which has always refused to
    write an MSTR_STATIC_RC block. The reasoning is not repeated here on purpose;
    four more copies of it would go stale one at a time.
    perf-a-every-string-literal-assignment-heap-copies-on-i386-arm32-riscv32-and-xtensa }
    if (OptLevel >= 2) and ((Strs[si].Len > 0) or isNilPy) then
    begin
      EmitLoadDataRefArm32(0, Strs[si].Offset + 8);   { r0 = the handle }
      Exit;
    end;
    if (OptLevel >= 2) and (Strs[si].Len = 0) then
    begin
      EmitLoadImmArm32(0, 0);                         { Pascal '' is nil }
      Exit;
    end;
    EmitLoadImmArm32(0, Strs[si].Len);
    EmitLoadDataRefArm32(1, Strs[si].Offset + 8);
    procIdx := FindProc('PXXStrFromLit');
    if procIdx < 0 then Error('compiler error: PXXStrFromLit not found');
    EmitCallProc(procIdx);
    Exit;
  end;

  tk := IntToTypeKind(IRTk[valNode]);
  if tk = tyChar then
  begin
    IREmitNodeArm32(valNode);       { r0 = char code }
    EmitI32($E92D0001);             { push {r0}; byte lives at [sp] }
    EmitI32($E3A00001);             { mov r0, #1 }
    EmitI32($E28D1000);             { add r1, sp, #0 }
    procIdx := FindProc('PXXStrFromLit');
    if procIdx < 0 then Error('compiler error: PXXStrFromLit not found');
    EmitCallProc(procIdx);
    EmitI32($E28DD004);             { add sp, sp, #4 }
  end
  else if TypeIsFrozenString(tk) then
  begin
    IREmitNodeArm32(valNode);       { r0 = inline string buffer }
    EmitI32($E1A02000);             { mov r2, r0 }
    EmitLoadStrLenArm32(0, 2, IRStrTkOf(valNode));   { r0 = len }
    EmitLeaStrDataArm32(1, 2, IRStrTkOf(valNode));   { r1 = chars }
    procIdx := FindProc('PXXStrFromLit');
    if procIdx < 0 then Error('compiler error: PXXStrFromLit not found');
    EmitCallProc(procIdx);
  end
  else
  begin
    IREmitNodeArm32(valNode);       { r0 = handle }
    if not IRNodeOwnsManagedStr(valNode) then
      EmitStrIncRefArm32;
  end;
end;

procedure EmitArm32StringParts(valueReg, srcReg, lenReg: Integer; tk: TTypeKind;
                               charStackOff: Integer);
{ Convert an evaluated string operand into (src,len). For tyChar, valueReg is
  the pushed word value and charStackOff points to that byte on the stack. }
var jmpPos: Integer;
begin
  if tk = tyAnsiString then
  begin
    EmitI32($E1A00000 or (srcReg shl 12) or valueReg); { mov src, value }
    EmitLoadImmArm32(lenReg, 0);
    EmitI32($E3500000 or (valueReg shl 16));           { cmp value, #0 }
    jmpPos := CodeLen;
    EmitI32($0A000000);                                { beq done }
    EmitI32($E5100008 or (valueReg shl 16) or (lenReg shl 12)); { ldr len, [value,#-8] }
    Patch32(jmpPos, $0A000000 or ((((CodeLen - jmpPos) div 4) - 2) and $00ffffff));
  end
  else if TypeIsFrozenString(tk) then
  begin
    { The length read and the data offset are ONE number — tk's prefix width.
      Callers must pass a kind resolved through IRStrTkOf/IRFrozenKindOfAddr,
      not IntToTypeKind of a node, or every frozen string looks 8 wide here. }
    EmitLoadStrLenArm32(lenReg, valueReg, tk);
    EmitLeaStrDataArm32(srcReg, valueReg, tk);
  end
  else
  begin
    EmitLoadImmArm32(lenReg, 1);
    if (charStackOff >= 0) and (charStackOff <= 255) then
      EmitI32($E28D0000 or (srcReg shl 12) or charStackOff)     { add src, sp, #off }
    else
    begin
      EmitLoadImmArm32(srcReg, charStackOff);
      EmitI32($E08D0000 or (srcReg shl 12) or srcReg);          { add src, sp, src }
    end;
  end;
end;

procedure EmitClampLenToStrCapArm32(lenReg, cap: Integer);
{ Clamp r[lenReg] (source string length about to be copied into a frozen
  inline buffer) to the destination capacity — truncating `string[N]`
  assignment (bug-pascal-shortstring-no-truncation-buffer-overrun). r9 scratch. }
begin
  if cap <= 0 then cap := DEFAULT_STR_CAP;
  EmitLoadImmArm32(9, cap);
  EmitI32($E1500009 or (lenReg shl 16));  { cmp len, r9 }
  EmitI32($C1A00009 or (lenReg shl 12));  { movgt len, r9 }
end;

procedure EmitArm32CopyBytes(countReg, srcReg, dstReg: Integer);
var donePos, loopStart: Integer;
begin
  EmitI32($E3500000 or (countReg shl 16)); { cmp count, #0 }
  donePos := CodeLen;
  EmitI32($0A000000);                      { beq done }
  loopStart := CodeLen;
  EmitI32($E5D08000 or (srcReg shl 16));   { ldrb r8, [src] }
  EmitI32($E5C08000 or (dstReg shl 16));   { strb r8, [dst] }
  EmitI32($E2800001 or (srcReg shl 16) or (srcReg shl 12)); { add src, src, #1 }
  EmitI32($E2800001 or (dstReg shl 16) or (dstReg shl 12)); { add dst, dst, #1 }
  EmitI32($E2500001 or (countReg shl 16) or (countReg shl 12)); { subs count, count, #1 }
  EmitI32($1A000000 or ((((loopStart - CodeLen) div 4) - 2) and $00ffffff));
  Patch32(donePos, $0A000000 or ((((CodeLen - donePos) div 4) - 2) and $00ffffff));
end;

{ `s := s + x` appended into s's own block rather than built fresh from both
  halves. Shared recogniser (IRIsSelfStrAppend, forwarded in compiler.pas), and
  the right operand's unpacking is in the runtime, so this is an ordinary
  2-argument call: r0 = address of s's slot, r1 = the handle or character code.
  r9 is the scratch EmitLoadImmArm32 uses and does not touch r1. }
procedure EmitAnsiStrAppendToSymArm32(symIdx, rhs: Integer);
var procIdx: Integer;
begin
  IREmitNodeArm32(rhs);                     { r0 = handle, or char code }
  EmitI32($E1A01000);                       { mov r1, r0 (arg1) }
  if Syms[symIdx].Kind = skGlobal then
  begin
    EmitI32($E59F0000);                     { ldr r0, [pc] }
    EmitI32($EA000000);                     { b .+8 }
    EmitGlobRef(Syms[symIdx].Offset);
  end
  else
  begin
    EmitLoadImmArm32(9, Syms[symIdx].Offset);
    EmitI32($E08B0009);                     { add r0, fp, r9 (arg0 = &slot) }
  end;
  if IntToTypeKind(IRTk[rhs]) = tyChar then
    procIdx := FindProc('PXXStrAppendChar')
  else
    procIdx := FindProc('PXXStrAppendStr');
  if procIdx < 0 then Error('compiler error: PXXStrAppendStr/Char not found in builtin unit');
  EmitCallProc(procIdx);
end;

{ The slot class of cdecl argument `argIdx` of `procIdx`, for the AAPCS32
  block layout. ONE function because pass 1 (sizing) and pass 2 (storing) walk
  the same argument list and any disagreement between them silently shifts every
  later argument -- the failure mode the by-ref-float predicate produced on three
  other targets.

  A NAMED param answers from its declaration, with a by-ref or open-array param
  classified as a POINTER (one word, no 8-byte alignment demand) whatever its
  declared type: sizing `var d: Double` as an 8-byte double desynchronised every
  later param and SEGFAULTED --
  bug-a-a-by-ref-float-param-through-a-cdecl-fnptr-is-classified-sse.

  A VARIADIC TAIL argument has no declaration to ask, so it answers from the
  actual argument under C's default argument promotions: a float widens to
  double, anything narrower than int arrives as int. }
function Arm32CdeclArgKind(procIdx, argIdx, argNode: Integer): TTypeKind;
begin
  if (procIdx >= 0) and (argIdx < Procs[procIdx].ParamCount) then
  begin
    Result := Procs[procIdx].Params[argIdx].TypeKind;
    if ABIParamSlotIsPointer(Procs[procIdx].Params[argIdx].TypeKind,
                             Procs[procIdx].Params[argIdx].IsRef,
                             Procs[procIdx].Params[argIdx].IsArray) then
      Result := tyInteger;
  end
  else
  begin
    Result := IntToTypeKind(IRTk[IRA[argNode]]);
    if TypeIsFloat(Result) then Result := tyDouble
    else if not ((Result = tyInt64) or (Result = tyUInt64)) then Result := tyInteger;
  end;
end;

procedure EmitFrozenSysPathArm32(si: Integer);
{ r0 := a NUL-terminated path from the frozen string symbol si: its buffer
  address as IR_LEA computes it here, NUL at data+len, then the DATA address.
  bug-a-three-targets-refuse-a-shortstring-sysopen-path-four-implement-it }
begin
  EmitLoadVarAddrArm32(si);
  EmitLoadStrLenArm32(1, 0, Syms[si].TypeKind);
  EmitLeaStrDataArm32(2, 0, Syms[si].TypeKind);
  EmitI32($E0821001);                   { add r1, r2, r1 }
  EmitI32($E3A03000);                   { mov r3, #0 }
  EmitI32($E5C13000);                   { strb r3, [r1] }
  EmitI32($E1A00002);                   { mov r0, r2 }
end;

{ sp -= n (isSub) or sp += n, for n in 0..4095: an ARM modified immediate is
  eight bits rotated, so a block past 255 bytes takes a low and a high part.
  bug-ir-a-call-takes-at-most-128-arguments }
procedure Arm32SpAdjust(isSub: Boolean; n: Integer);
var op: Integer;
begin
  if n > 4095 then
  begin
    { a large struct by value }
    EmitLoadImmArm32(9, n);
    if isSub then EmitI32($E04DD009) else EmitI32($E08DD009);   { sub/add sp, sp, r9 }
    Exit;
  end;
  if isSub then op := $E24DD000 else op := $E28DD000;
  if (n and $FF) <> 0 then EmitI32(op or (n and $FF));
  if (n and $F00) <> 0 then EmitI32(op or $C00 or ((n shr 8) and $F));   { #imm8 ror 24 = imm8 << 8 }
end;

procedure Arm32MemOff(op, off: Integer);
{ op is a word ldr/str with an immediate offset of 0: at any offset, through
  r9 where the twelve bits do not reach }
begin
  if off <= 4095 then EmitI32(op or off)
  else
  begin
    EmitLoadImmArm32(9, off);
    EmitI32(op or $02000009);
  end;
end;

function Arm32RecByValue(procIdx, i, argNode: Integer): Boolean;
{ Argument i travels as a struct's own words: every struct of the variadic
  tail, and one for a by-value parameter of a C routine. IRLowerCallArg made
  the copy and stamped its record on the address. }
begin
  Result := IRArgRecId[IRA[argNode]] > REC_NONE;
  if Result and (procIdx >= 0) and (i < Procs[procIdx].ParamCount) then
    Result := (Procs[procIdx].Params[i].TypeKind = tyRecord) and
              (not Procs[procIdx].Params[i].IsRef) and (not Procs[procIdx].Params[i].IsArray);
end;

procedure Arm32CRetStore(procIdx: Integer);
{ r1 = the struct of at most 4 bytes a C routine returned (C32RecRet), r0 =
  the caller's destination: store it there, byte for byte }
var pos, sz, al: Integer;
begin
  sz := RecSize(ProcRetRecId[procIdx]);
  al := UClsAlign[ProcRetRecId[procIdx] - REC_UCLASS_BASE];
  if (al >= 4) and (sz = 4) then
  begin
    EmitI32($E5801000);                             { str r1, [r0] }
    Exit;
  end;
  pos := 0;
  while pos < sz do
    if (al >= 2) and (sz - pos >= 2) then
    begin
      EmitI32($E1C010B0 or pos);                    { strh r1, [r0, #pos] }
      EmitI32($E1A01821);                           { lsr r1, r1, #16 }
      Inc(pos, 2);
    end
    else
    begin
      EmitI32($E5C01000 or pos);                    { strb r1, [r0, #pos] }
      EmitI32($E1A01421);                           { lsr r1, r1, #8 }
      Inc(pos);
    end;
end;

procedure IREmitNodeArm32(node: Integer);
var
  valNode, si, left, right, op, procIdx, argNode, nArgs, i, j, wid, sz: Integer;
  scFrac, scExp: Integer;   { scientific-write format, from SciFormatFor }
  argCls: Integer;   { Arg32Class of the argument being marshalled (A32_*) }
  classIdx, elemSize, lo, nBlock: Integer;
  blk: Integer;      { AAPCS32 cdecl argument-block size, 8-byte aligned }
  vaBytes, vaAlign, vaWords, vaK: Integer;  { AAPCS32 variadic tail slot, per ABIA32VaArgDesc }
  vaByVal: Boolean;
  vaRevM, vaRevP, vaRevO1, vaRevO2: Integer;
  itemNode, hi, p1, p2: Integer;
  lhsTk, rhsTk: TTypeKind;
  memFrozenTkArm32: TTypeKind;  { frozen kind of a store-through-a-pointer DESTINATION }
  sVal: AnsiString;
  tk: TTypeKind;
  sgn, savedLValueWrite: Boolean;
  low32Dem: Boolean;   { the consumer keeps only r0 (Arm32Low32Demand) }
  narrow32: Boolean;   { Arm32NarrowBinop, when low32Dem }
begin
  if IRCallInWrite(node) then
  begin
    InLValueWrite := False;
    IREmitNodeArm32(node);
    InLValueWrite := True;
    Exit;
  end;
  low32Dem := Arm32Low32Demand;
  Arm32Low32Demand := False;
  { A write to StdErr: point the runtime writers at fd 2 for this ONE node
    (PXXOutFd, builtinheap.pas), let the inline syscalls read CurWriteFd, emit
    the node as usual, then restore both. A stdout write never gets here, so its
    code is unchanged. bug-a-stderr-writes-reach-stdout-on-every-target-but-x86-64 }
  if (not WriteFdWrapped) and IRWriteNodeToStdErr(node) then
  begin
    WriteFdWrapped := True;
    CurWriteFd := 2;
    if FindProc('PXXOutToStdErr') >= 0 then EmitCallProc(FindProc('PXXOutToStdErr'));
    IREmitNodeArm32(node);
    if FindProc('PXXOutToStdOut') >= 0 then EmitCallProc(FindProc('PXXOutToStdOut'));
    CurWriteFd := STDOUT;
    WriteFdWrapped := False;
    Exit;
  end;
  if node = -1 then Exit;
  case IRKind[node] of
    IR_NOP, IR_BLOCK: ;

    IR_ASM:
      begin
        { Inline asm block: replay the parse-time-captured text lines
          (AsmParseBodyTextArm32, asmenc.inc) through the arm32 text engine.
          Emitting here, at final code positions, makes label fixups and
          @glob relocations natively correct. Labels are block-scoped. }
        AsmArm32BlockBegin;
        for i := IRA[node] to IRA[node] + IRB[node] - 1 do
          AsmArm32ProcessInlineLine(i);
        AsmArm32BlockResolve;
      end;

    IR_CONST_INT:
      begin
        if TypeIsFloat(IntToTypeKind(IRTk[node])) then
        begin
          { Float literal: raw double bits -> d0 via r0:r1. }
          EmitI32($E59F0004);                                  { ldr r0, [pc, #4] (lo) }
          EmitI32($E59F1004);                                  { ldr r1, [pc, #4] (hi) }
          EmitI32($EA000001);                                  { b past the data }
          EmitI32(Integer(IRIVal[node] and $FFFFFFFF));
          EmitI32(Integer(IRIVal[node] shr 32));
          EmitI32($EC410B10);                                  { vmov d0, r0, r1 }
          Exit;
        end;
        if Is64BitArm32(IntToTypeKind(IRTk[node])) then
        begin
          { Full 64-bit literal -> r0:r1 (lo:hi). }
          EmitLoadImmArm32(0, Integer(IRIVal[node] and $FFFFFFFF));
          EmitLoadImmArm32(1, Integer(IRIVal[node] shr 32));
          Exit;
        end;
        EmitLoadImmArm32(0, Low32(IRIVal[node]));
      end;

    IR_CONST_STR:
      begin
        sVal := GetTokenStrFromRaw(IRA[node], IRB[node]);
        si := InternStr(sVal);
        EmitLoadDataRefArm32(0, Strs[si].Offset);
      end;

    IR_CONST_DATA:
      { Absolute data address (sentinel-resolvable), see the x86-64 case. }
      EmitLoadDataRefArm32(0, Integer(IRIVal[node]));

    IR_TLSBASE:
      { __pxxTlsBase: TPIDRURO, set by EmitTlsMainInstall or the clone leg
        through the set_tls syscall, with the same main-block fallback as the
        aarch64 case. r12 is scratch. }
      begin
        TlsBaseUsed := True;
        EmitI32($EE1D0F70);               { mrc p15, 0, r0, c13, c0, 3 }
        EmitI32($E590C000);               { ldr r12, [r0] }
        EmitI32($E150000C);               { cmp r0, r12 }
        EmitI32($0A000002);               { beq .own  (past the fallback) }
        EmitI32($E59F0000);               { ldr r0, [pc] }
        EmitI32($EA000000);               { b   .+8 }
        EmitGlobRef(BSS_TLS_MAIN);
                                          { .own: }
      end;

    IR_FRAME:
      { get_frame: fp (r11) is the frame pointer (push {fp,lr}; mov fp, sp). }
      EmitI32($E1A0000B); { mov r0, fp }

    IR_ALLOCA:
      begin
        { Dynamic stack allocation. Same model as x86-64, aarch64 and riscv32,
          stated in full in the block comment above EmitSaveCallerRspX64 in
          ir_codegen.inc: one frame word holds where the expression stack
          STARTS, an alloca lowers sp by the 16-rounded size, relocates
          everything between sp and that base down by the same amount, and
          returns the gap that opens under the base.

          The relocation is what makes this correct mid-expression: arm32's
          temps are `push {rN}` / `pop {rN}` pairs, so a value pushed before an
          alloca and popped after would otherwise read the alloca'd hole.

          NO saved-sp delta, like aarch64 and riscv32 and unlike i386: the
          AAPCS32 outgoing block is all relative (sub sp,#blk / add sp,#blk-16)
          and parks no pointer, so there is no absolute sp for an alloca to
          invalidate. Rounding to 16 also keeps the 8-byte sp alignment AAPCS32
          requires at a public interface.
          feature-a-port-alloca-to-i386-arm32-and-riscv32 }
        IREmitNodeArm32(IRA[node]);
        EmitI32($E280000F);   { add r0, r0, #15 }
        EmitI32($E3C0000F);   { bic r0, r0, #15  -> size rounded up to 16 }
        if Arm32AllocaBaseOff = 0 then
          Error('compiler error: IR_ALLOCA reached with no alloca base slot; '
              + 'IREmitMachineCodeArm32''s body-entry scan did not see this node');
        EmitI32($E04DD000);   { sub sp, sp, r0 }
        EmitLoadImmArm32(9, Arm32AllocaBaseOff);
        EmitI32($E08B9009);   { add r9, fp, r9   (&base) }
        EmitI32($E5991000);   { ldr r1, [r9]     (old base) }
        EmitI32($E0411000);   { sub r1, r1, r0   (base -= size) }
        EmitI32($E5891000);   { str r1, [r9] }
        EmitI32($E1A0200D);   { mov r2, sp       (dst cursor) }
        EmitI32($E08D3000);   { add r3, sp, r0   (src cursor = the old sp) }
        { r1..r3 and r9 are free here: the operand was just evaluated into r0
          and this backend's value model keeps everything else on the stack, so
          nothing needs saving. r9 is the established address scratch.
          Fixed-size loop, so the displacements are constants rather than
          patches -- ARM branch offsets are (target - (pc + 8)) / 4, so bhs
          skips +4 words forward and b goes -8 words back. }
        EmitI32($E1520001);   { .L1: cmp r2, r1 }
        EmitI32($2A000004);   { bhs .L2 }
        EmitI32($E5939000);   { ldr r9, [r3] }
        EmitI32($E5829000);   { str r9, [r2] }
        EmitI32($E2822004);   { add r2, r2, #4 }
        EmitI32($E2833004);   { add r3, r3, #4 }
        EmitI32($EAFFFFF8);   { b .L1 }
        EmitI32($E1A00001);   { .L2: mov r0, r1  (the hole = the new base) }
      end;

    IR_LOAD_SYM:
      begin
        si := IRA[node];
        tk := Syms[si].TypeKind;
        if TypeIsFloat(tk) then
        begin
          { Float load -> d0 (Single widened to double). Address -> r1. }
          if Syms[si].Kind = skGlobal then
          begin
            EmitI32($E59F1000);  { ldr r1, [pc] }
            EmitI32($EA000000);  { b .+8 }
            EmitGlobRef(Syms[si].Offset);
          end
          else
          begin
            EmitLoadImmArm32(9, Syms[si].Offset);
            EmitI32($E08B1009);  { add r1, fp, r9 }
            if (Syms[si].Kind = skParam) and Syms[si].IsRef then
              EmitI32($E5911000); { ldr r1, [r1] }
          end;
          if (Syms[si].Kind = skParam) and Syms[si].IsRef and not CProgramMode then
          begin
            { see Arm32FloatAddrUnknown }
            if tk = tySingle then
            begin
              EmitI32($E5911000);  { ldr r1, [r1] }
              EmitI32($EE001A10);  { vmov s0, r1 }
              EmitI32($EEB70AC0);  { vcvt.f64.f32 d0, s0 }
            end
            else
            begin
              EmitI32($E5910000);  { ldr r0, [r1] }
              EmitI32($E5911004);  { ldr r1, [r1, #4] }
              EmitI32($EC410B10);  { vmov d0, r0, r1 }
            end;
            Exit;
          end;
          if tk = tySingle then
          begin
            EmitI32($ED910A00);  { vldr s0, [r1] }
            EmitI32($EEB70AC0);  { vcvt.f64.f32 d0, s0 }
          end
          else
            EmitI32($ED910B00);  { vldr d0, [r1] }
          Exit;
        end;
        if tk = tyVariant then
        begin
          EmitLoadVariantAddrArm32(node);
          Exit;
        end;
        if Is64BitArm32(tk) or
           ((tk = tyRecord) and not Syms[si].IsArray and
            (RecSize(SymTR[si].RecId) > 4) and (RecSize(SymTR[si].RecId) <= 8)) then
        begin
          { A 5-8 byte record VALUE (e.g. a by-value call argument load, or a
            whole-record read) needs both words -- EmitLoadVar64Arm32 is type-
            agnostic (raw 8-byte load, already by-ref-aware), so it works
            unchanged for a record the same way it does for Int64/UInt64.
            Without this, `tk = tyRecord` fell through to the 1-word
            EmitLoadVarArm32 below, silently dropping the record's high 4
            bytes for any record over 4 bytes
            (bug-arm32-record-byvalue-over-4-bytes-abi-gap). }
          EmitLoadVar64Arm32(si);
          Exit;
        end;
        EmitLoadVarArm32(si);
      end;

    IR_STORE_SYM:
      begin
        si := IRA[node];
        if Syms[si].IsArray and (Syms[si].ArrLen = -1) then
        begin
          { Whole DYNAMIC-array assignment (`b := a`). This arm did not exist:
            the store fell through to the scalar path, which published the
            wrong one of IR_LEA's two read/write results, so `Length(b)`
            dereferenced garbage and segfaulted
            (bug-a-arm32-dynamic-array-assignment-has-no-store-arm — it took
            lib_zlib and, through it, lib_png).

            Mirrors the x86-64 arm exactly: retain the new handle, publish it,
            release the old one. Element-aware release goes through
            PXXDynArrayRelease with the symbol's layout descriptor, so a
            managed-element array releases its elements too. The dynarray
            header is a fixed 16 bytes on every target (PXXAlloc(16 + n*elSize)),
            so the RTL helpers need no 32-bit variant — this calls them rather
            than open-coding the refcount arithmetic.

            MUST stay ahead of the tyAnsiString arm below: for an
            `array of string` the symbol's TypeKind IS tyAnsiString (it names
            the ELEMENT), so that arm would otherwise claim the array. }
          IREmitNodeArm32(IRB[node]);        { r0 = new data pointer }
          { Move semantics: a fresh user-function result already carries the +1
            destined for this owner, so retaining again would leak one
            reference. Intrinsic results (IRA < 0) keep the conservative
            retain. Same discrimination as x86-64. }
          if not IRNodeOwnsFreshCallResult(IRB[node]) then
          begin
            EmitI32($E92D0001);              { push {r0} — the call clobbers it }
            procIdx := FindProc('PXXDynArrayIncRef');
            if procIdx < 0 then Error('compiler error: PXXDynArrayIncRef not found');
            EmitCallProc(procIdx);           { r0 already = arg0 }
            EmitI32($E8BD0001);              { pop {r0} }
          end;
          EmitI32($E92D0001);                { push {r0} new }
          { r2 = the slot's own ADDRESS (global / frame local / by-ref param) }
          if Syms[si].Kind = skGlobal then
          begin
            EmitI32($E59F2000); EmitI32($EA000000); EmitGlobRef(Syms[si].Offset);
          end
          else
          begin
            EmitLoadImmArm32(2, Syms[si].Offset);
            EmitI32($E08B2002);              { add r2, fp, r2 }
            if (Syms[si].Kind = skParam) and Syms[si].IsRef then
              EmitI32($E5922000);            { ldr r2, [r2] = &caller_slot }
          end;
          EmitI32($E5920000);                { ldr r0, [r2] = old handle }
          EmitI32($E92D0001);                { push {r0} old }
          EmitI32($E59D1004);                { ldr r1, [sp,#4] = new }
          EmitI32($E5821000);                { str r1, [r2] — publish new }
          EmitI32($E8BD0001);                { pop {r0} old }
          { PXXDynArrayRelease(old, desc) — nil-safe in the RTL }
          EmitLoadDataRefArm32(1, GetOrAllocSymRTTI(si));
          procIdx := FindProc('PXXDynArrayRelease');
          if procIdx < 0 then Error('compiler error: PXXDynArrayRelease not found');
          EmitCallProc(procIdx);
          EmitI32($E8BD0001);                { pop {r0} new — the statement value }
          Exit;
        end;
        if Syms[si].TypeKind = tyAnsiString then
        begin
          valNode := IRB[node];
          { `s := s + x`: append in place. The helper does the whole slot update,
            so none of the retain/release below runs. tyString is recognised too
            but stays on the concat path -- it has no runtime wrapper yet. }
          if IRIsSelfStrAppend(si, valNode) and
             ((IntToTypeKind(IRTk[IRB[valNode]]) = tyAnsiString) or
              (IntToTypeKind(IRTk[IRB[valNode]]) = tyChar)) then
          begin
            EmitAnsiStrAppendToSymArm32(si, IRB[valNode]);
            Exit;
          end;
          if (IRKind[valNode] = IR_CALL) and (IRA[valNode] = -Ord(tkArgStr)) then
          begin
            argNode := IRB[valNode];
            IREmitNodeArm32(IRA[argNode]);            { r0 = argv index }
            EmitArgvToAnsiStringArm32;                { r0 = new handle }
          end
          else
            EmitAnsiStringFromNodeArm32(valNode);     { r0 = new handle }
          if (Syms[si].Kind = skParam) and Syms[si].IsRef then
          begin
            EmitI32($E92D0001);                       { push {r0} new }
            EmitLoadImmArm32(9, Syms[si].Offset);
            EmitI32($E08B9009);                       { add r9, fp, r9 }
            EmitI32($E5991000);                       { ldr r1, [r9] slot addr }
            EmitI32($E5910000);                       { ldr r0, [r1] old }
            EmitI32($E59D2000);                       { ldr r2, [sp] new }
            EmitI32($E5812000);                       { str r2, [r1] }
            EmitStrDecRefArm32;
            EmitI32($E28DD004);                       { add sp, sp, #4 }
          end
          else
          begin
            EmitI32($E92D0001);                       { push {r0} new }
            EmitLoadVarArm32(si);                     { r0 = old }
            EmitStrDecRefArm32;
            EmitI32($E8BD0001);                       { pop {r0} new }
            EmitStoreVarArm32(si);
          end;
          Exit;
        end;
        if TypeIsFrozenString(Syms[si].TypeKind) and not Syms[si].IsArray then
        begin
          { Frozen inline-string assignment (s := <string>): copy [len:8][chars]
            from the source into s's buffer (r6=dst, r5=src, r4=count). Without
            this the scalar store below dropped the source address into s. }
          valNode := IRB[node];
          IREmitNodeArm32(valNode);                   { r0 = source addr (or char) }
          EmitI32($E92D0001);                         { push {r0} }
          if Syms[si].Kind = skGlobal then
          begin
            EmitI32($E59F6000);                       { ldr r6, [pc] }
            EmitI32($EA000000);                       { b .+8 }
            EmitGlobRef(Syms[si].Offset);
          end
          else if Syms[si].Kind = skParam then
          begin
            EmitLoadImmArm32(9, Syms[si].Offset);
            EmitI32($E08B9009);                       { add r9, fp, r9 }
            EmitI32($E5996000);                       { ldr r6, [r9] (forwarded ptr) }
          end
          else
          begin
            EmitLoadImmArm32(9, Syms[si].Offset);
            EmitI32($E08B6009);                       { add r6, fp, r9 (local buffer) }
          end;
          EmitI32($E8BD0020);                         { pop {r5} (src/char) }
          if IntToTypeKind(IRTk[valNode]) = tyChar then
          begin
            { r5 = char ordinal -> [len=1][char] }
            EmitLoadImmArm32(9, 1);
            EmitStoreStrLenArm32(9, 6, 9, Syms[si].TypeKind);
            EmitStoreCharAtStrDataArm32(5, 6, Syms[si].TypeKind);
            Exit;
          end;
          { (src,len) via the nil-safe normalizer: frozen source -> len=[r5],
            src=r5+8; managed source -> len=[r5,#-8], src=r5 (nil -> len 0).
            Previously a managed source misread its char data as the length. }
          EmitArm32StringParts(5, 5, 4, IRStrTkOf(valNode), -1);
          EmitClampLenToStrCapArm32(4, SymStrCap[si]); { truncate to string[N] capacity }
          EmitStoreStrLenArm32(4, 6, 9, Syms[si].TypeKind);
          EmitLeaStrDataArm32(6, 6, Syms[si].TypeKind);
          EmitArm32CopyBytes(4, 5, 6);
          Exit;
        end;
        tk := Syms[si].TypeKind;
        if TypeIsFloat(tk) then
        begin
          IREmitNodeArm32(IRB[node]);                 { value -> d0 (or r0) }
          if not TypeIsFloat(IntToTypeKind(IRTk[IRB[node]])) then
            EmitIntToD0Arm32Tk(IntToTypeKind(IRTk[IRB[node]]));
          if tk = tySingle then
            EmitI32($EEB70BC0);                       { vcvt.f32.f64 s0, d0 }
          if Syms[si].Kind = skGlobal then
          begin
            EmitI32($E59F1000);  { ldr r1, [pc] }
            EmitI32($EA000000);  { b .+8 }
            EmitGlobRef(Syms[si].Offset);
          end
          else
          begin
            EmitLoadImmArm32(9, Syms[si].Offset);
            EmitI32($E08B1009);  { add r1, fp, r9 }
            if (Syms[si].Kind = skParam) and Syms[si].IsRef then
              EmitI32($E5911000); { ldr r1, [r1] }
          end;
          if (Syms[si].Kind = skParam) and Syms[si].IsRef and not CProgramMode then
          begin
            { see Arm32FloatAddrUnknown }
            if tk = tySingle then
            begin
              EmitI32($EE102A10);  { vmov r2, s0 }
              EmitI32($E5812000);  { str r2, [r1] }
            end
            else
            begin
              EmitI32($EC532B10);  { vmov r2, r3, d0 }
              EmitI32($E5812000);  { str r2, [r1] }
              EmitI32($E5813004);  { str r3, [r1, #4] }
            end;
            Exit;
          end;
          if tk = tySingle then
            EmitI32($ED810A00)   { vstr s0, [r1] }
          else
            EmitI32($ED810B00);  { vstr d0, [r1] }
          Exit;
        end;
        if TypeIsFrozenString(tk) and not Syms[si].IsArray and
           (IRKind[IRB[node]] = IR_CALL) and (IRA[IRB[node]] = -Ord(tkArgStr)) then
        begin
          argNode := IRB[IRB[node]];
          IREmitNodeArm32(IRA[argNode]);              { r0 = argv index }
          EmitArgvToFixedStringArm32(si);
          Exit;
        end;
        if TypeIsFrozenString(tk) and not Syms[si].IsArray and
           (IntToTypeKind(IRTk[IRB[node]]) in [tyString, tyAnsiString]) then
        begin
          { Legacy inline string struct ([len:8][data]) assignment: copy the
            whole struct into the slot, not just a pointer (mirrors the x86-64
            len-field + rep-movsb store). The source — a string literal or a
            tyString-returning call result — leaves the struct's address in r0. }
          IREmitNodeArm32(IRB[node]);                  { r0 = source struct addr }
          EmitI32($E1A05000);                          { mov r5, r0 (src) }
          EmitLoadVarAddrArm32(si);                    { r0 = dest slot address }
          EmitI32($E1A06000);                          { mov r6, r0 (dst) }
          EmitI32($E5954000);                          { ldr r4, [r5] (len low word) }
          EmitI32($E2844008);                          { add r4, r4, #8 (len field + data) }
          EmitArm32CopyBytes(4, 5, 6);
          Exit;
        end;
        if Is64BitArm32(tk) then
        begin
          EmitNode64Arm32(IRB[node]);
          EmitStoreVar64Arm32(IRA[node]);
          Exit;
        end;
        { a store to an integer of at most 4 bytes keeps only r0 }
        Arm32Low32Demand := TypeIsMachineInt(tk) and (not Syms[IRA[node]].IsArray) and
                            (TypeSlotSize(tk) <= 4);
        IREmitNodeArm32(IRB[node]);
        { C double->int: a float RHS (in d0) stored to an integer slot truncates
          via VFP vcvt.s32.f64 (arm32 `long` is 32-bit, so 32-bit convert suffices)
          instead of storing raw bits from r0. Mirrors x86-64/i386/aarch64. }
        if CProgramMode and (not TypeIsFloat(tk)) and
           TypeIsFloat(IntToTypeKind(IRTk[IRB[node]])) then
        begin
          EmitI32($EEBD0BC0);                       { vcvt.s32.f64 s0, d0 (trunc) }
          EmitI32($EE100A10);                       { vmov r0, s0 }
        end;
        { {$Q+}: a Q-tagged binop feeding a NARROWER slot wraps at this store —
          Pascal Q+ arithmetic is widened to Int64 by the frontend, so the
          value here is the r0(lo):r1(hi) pair and the destination (4/2/1
          bytes) truncates it. Re-extend the destination width and trap when
          it differs from the full pair (ILP32 leg of the x86-64 narrow-store
          check; bug-qplus-narrow-32bit-backends). }
        if (IRB[node] >= 0) and (IRKind[IRB[node]] = IR_BINOP) and
           (IRIVal[IRB[node]] = 1) and TypeIsOrdinal(tk) and
           (not Syms[IRA[node]].IsArray) and (TypeSlotSize(tk) < 8) and
           (Is64BitArm32(IntToTypeKind(IRTk[IRB[node]])) or (TypeSlotSize(tk) < 4)) then
        begin
          if TypeSigned(tk) then
          begin
            case TypeSlotSize(tk) of
              1: EmitI32($E6AF2070);  { sxtb r2, r0 }
              2: EmitI32($E6BF2070);  { sxth r2, r0 }
            else EmitI32($E1A02000);  { mov r2, r0 }
            end;
            EmitI32($E0222000);       { eor r2, r2, r0 (lo diff) }
            if Is64BitArm32(IntToTypeKind(IRTk[IRB[node]])) then
            begin
              EmitI32($E1A03FC0);     { mov r3, r0 asr #31 (expected hi) }
              EmitI32($E0233001);     { eor r3, r3, r1 (hi diff) }
              EmitI32($E1822003);     { orr r2, r2, r3 }
            end;
          end
          else
          begin
            case TypeSlotSize(tk) of
              1: EmitI32($E6EF2070);  { uxtb r2, r0 }
              2: EmitI32($E6FF2070);  { uxth r2, r0 }
            else EmitI32($E1A02000);  { mov r2, r0 }
            end;
            EmitI32($E0222000);       { eor r2, r2, r0 (lo diff) }
            if Is64BitArm32(IntToTypeKind(IRTk[IRB[node]])) then
              EmitI32($E1822001);     { orr r2, r2, r1 (hi must be 0) }
          end;
          EmitI32($E3520000);         { cmp r2, #0 }
          EmitOvfCheckArm32($0A000000);  { b.eq skip (in range) }
        end;
        EmitStoreVarArm32(IRA[node]);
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
            it -- mirrors the x86-64 IR_LEA read/write gate immediately below
            for scalar AnsiString. Previously this always loaded the handle
            regardless of InLValueWrite, so SetLength on the array itself wrote
            through the CURRENT (often nil) handle value instead of the slot,
            silently no-opping (or, one level down inside a nested array,
            computing a bogus small-integer "address" from a nil base plus an
            index stride and segfaulting on any index > 0) --
            bug-nested-dynarray-cross-segfault. v1: no COW either way. }
          if Syms[si].Kind = skGlobal then
          begin
            EmitI32($E59F0000); EmitI32($EA000000); EmitGlobRef(Syms[si].Offset); { r0 = slot addr }
            if not InLValueWrite then
              EmitI32($E5900000);  { ldr r0, [r0] = handle }
          end
          else
          begin
            EmitLoadImmArm32(0, Syms[si].Offset);
            EmitI32($E08B0000);  { add r0, fp, r0 = local slot addr }
            if (Syms[si].Kind = skParam) and Syms[si].IsRef then
            begin
              { by-ref (var/out) named-dynarray param: the local slot holds
                &caller_slot; load it (needed either way -- SetLength wants to
                publish through it, Length/indexing want to deref it once
                more). }
              EmitI32($E5900000);  { ldr r0, [r0] = &caller_slot }
              if not InLValueWrite then
                EmitI32($E5900000);  { ldr r0, [r0] = data ptr }
            end
            else if not InLValueWrite then
              EmitI32($E5900000);  { ldr r0, [r0] = handle }
            { else: r0 already holds &local_slot -- exactly what a write wants. }
          end;
        end
        else if (Syms[si].TypeKind = tyAnsiString) and not Syms[si].IsArray and
                not InLValueWrite then
        begin
          { Scalar managed string in read position: the slot holds the heap data
            pointer (handle); load it so Length / index / concat operate on the
            data, not the slot. Write position keeps the slot address (else
            branch) so a store can publish a new handle. Mirrors the x86-64
            IR_LEA read/write gate. }
          if Syms[si].Kind = skGlobal then
          begin
            EmitI32($E59F0000); EmitI32($EA000000); EmitGlobRef(Syms[si].Offset);
            EmitI32($E5900000);  { ldr r0, [r0] = handle }
          end
          else
          begin
            EmitLoadImmArm32(0, Syms[si].Offset);
            EmitI32($E08B0000);  { add r0, fp, r0 = slot addr }
            EmitI32($E5900000);  { ldr r0, [r0] = handle }
          end;
        end
        else
          EmitLoadVarAddrArm32(si);
      end;

    IR_SLOTADDR:
      begin
        si := IRA[node];
        if Syms[si].Kind = skGlobal then
        begin
          EmitI32($E59F0000);  { ldr r0, [pc] }
          EmitI32($EA000000);  { b .+8 }
          EmitGlobRef(Syms[si].Offset);
        end
        else
        begin
          EmitLoadImmArm32(0, Syms[si].Offset);
          EmitI32($E08B0000);  { add r0, fp, r0 }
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
          IREmitNodeArm32(IRA[node]);  { r0 = slot address }
          InLValueWrite := savedLValueWrite;
          procIdx := FindProc('PXXReadVarStrM');
          if procIdx < 0 then Error('compiler error: PXXReadVarStrM not found');
          EmitCallProc(procIdx);
        end
        else if tk = tyChar then
        begin
          IREmitNodeArm32(IRA[node]);  { r0 = target address }
          procIdx := FindProc('PXXReadVarChar');
          if procIdx < 0 then Error('compiler error: PXXReadVarChar not found');
          EmitCallProc(procIdx);
        end
        else if TypeIsOrdinal(tk) then
        begin
          IREmitNodeArm32(IRA[node]);  { r0 = target address }
          EmitLoadImmArm32(1, TypeSlotSize(tk));   { r1 = size }
          procIdx := FindProc('PXXReadVarInt');
          if procIdx < 0 then Error('compiler error: PXXReadVarInt not found');
          EmitCallProc(procIdx);
        end
        else
          Error('target arm32: read/readln target type not supported');
      end;

    IR_SETLEN_STR:
      begin
        { SetLength(ansistring-lvalue, n) -> PXXStrSetLen(slotAddr, n). IRA =
          slot-address node, IRB = new length. Address-based, so a record/var-
          param field needs no symbol reconstruction. }
        IREmitNodeArm32(IRA[node]);    { r0 = slot address }
        EmitI32($E92D0001);            { push {r0} slotAddr }
        IREmitNodeArm32(IRB[node]);    { r0 = n }
        EmitI32($E92D0001);            { push {r0} n }
        EmitI32($E8BD0002);            { pop {r1} (n) }
        EmitI32($E8BD0001);            { pop {r0} (slotAddr) }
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
        IREmitNodeArm32(IRA[node]);    { r0 = slot addr }
        InLValueWrite := savedLValueWrite;
        EmitI32($E92D0001);            { push {r0} slotAddr }
        IREmitNodeArm32(IRB[node]);    { r0 = n }
        EmitI32($E92D0001);            { push {r0} n }
        EmitI32($E8BD0002);            { pop {r1} (n) }
        EmitI32($E8BD0001);            { pop {r0} (slotAddr) }
        EmitLoadDataRefArm32(2, GetOrAllocNodeDynDesc(node)); { r2 = desc }
        procIdx := FindProc('PXXDynSetLen');
        if procIdx < 0 then Error('compiler error: PXXDynSetLen not found');
        EmitCallProc(procIdx);
      end;

    IR_DYNUNIQUE:
      begin
        { Load this level's data pointer. IRA = slot-address node, so one deref,
          in read AND write mode alike — see the IR_DYNUNIQUE note in
          ir_codegen.inc for why the nested copy-on-write is gone (dynamic arrays
          are FPC reference types at every depth,
          bug-a-x86-64-dynarray-assignment-copies-instead-of-aliasing).

          arm32 mattered here even though that ticket is about x86-64: the
          ELEMENT-write COW lived only in the x86-64 backend, so the flat case
          `b := a; b[0] := 77` was already right on every cross target — but this
          NESTED clone is per-backend, and arm32 still detached `b[0][0] := 77`
          from `a[0][0]` after x86-64 was fixed. Measured, not assumed: i386 and
          aarch64 came out correct and arm32 did not. }
        IREmitNodeArm32(IRA[node]);    { r0 = slot addr }
        EmitI32($E5900000);            { ldr r0, [r0] = data pointer }
      end;

    IR_BINOP:
      begin
        left := IRA[node];
        right := IRB[node];
        op := IRC[node];
        tk := IntToTypeKind(IRTk[node]);

        if (tk = tyAnsiString) and (op = Ord(tkPlus)) then
        begin
          lhsTk := IRStrTkOf(left);
          rhsTk := IRStrTkOf(right);
          IREmitNodeArm32(left);  EmitI32($E92D0001); { push lhs }
          IREmitNodeArm32(right); EmitI32($E92D0001); { push rhs }

          EmitI32($E59D0000);                         { r0 = rhs value }
          EmitArm32StringParts(0, 1, 2, rhsTk, 0);    { r1=srcB, r2=lenB }
          EmitI32($E92D0006);                         { push {r1,r2} }
          EmitI32($E59D000C);                         { r0 = lhs value }
          EmitArm32StringParts(0, 1, 2, lhsTk, 12);   { r1=srcA, r2=lenA }
          EmitI32($E1A00002);                         { mov r0, r2 (lenA) }
          EmitI32($E59D2000);                         { r2 = srcB }
          EmitI32($E59D3004);                         { r3 = lenB }
          EmitI32($E28DD008);                         { add sp, sp, #8 }
          procIdx := FindProc('PXXStrConcat');
          if procIdx < 0 then Error('compiler error: PXXStrConcat not found');
          EmitCallProc(procIdx);                           { r0 = result }

          EmitI32($E92D0001);                         { push result }
          if (IntToTypeKind(IRTk[left]) = tyAnsiString) and IRNodeOwnsManagedStr(left) then
          begin
            EmitI32($E59D0008);                       { lhs }
            EmitStrDecRefArm32;
          end;
          if (IntToTypeKind(IRTk[right]) = tyAnsiString) and IRNodeOwnsManagedStr(right) then
          begin
            EmitI32($E59D0004);                       { rhs }
            EmitStrDecRefArm32;
          end;
          EmitI32($E8BD0001);                         { pop result }
          EmitI32($E28DD008);                         { drop rhs,lhs }
          Exit;
        end;

        if (tk = tyString) and (op = Ord(tkPlus)) then
        begin
          lhsTk := IRStrTkOf(left);
          rhsTk := IRStrTkOf(right);
          IREmitNodeArm32(left);  EmitI32($E92D0001); { push lhs }
          IREmitNodeArm32(right); EmitI32($E92D0001); { push rhs }

          EmitLoadImmArm32(9, 272);
          EmitI32($E04DD009);                         { sub sp, sp, r9 }
          EmitI32($E1A0300D);                         { mov r3, sp (buffer) }

          EmitI32($E59D0114);                         { r0 = lhs value [sp+276] }
          EmitArm32StringParts(0, 5, 4, lhsTk, 276);  { r5=src, r4=len }
          EmitI32($E1A07004);                         { mov r7, r4 (left len) }
          EmitI32($E2836008);                         { add r6, r3, #8 (dst) }
          EmitArm32CopyBytes(4, 5, 6);

          EmitI32($E59D0110);                         { r0 = rhs value [sp+272] }
          EmitArm32StringParts(0, 5, 4, rhsTk, 272);  { r5=src, r4=len }
          EmitI32($E1A09004);                         { mov r9, r4 (right len) }
          EmitI32($E2836008);                         { add r6, r3, #8 }
          EmitI32($E0866007);                         { add r6, r6, r7 }
          EmitArm32CopyBytes(4, 5, 6);

          EmitI32($E0877009);                         { add r7, r7, r9 (total len) }
          EmitI32($E3570C01);                         { cmp r7, #256 }
          j := CodeLen;
          EmitI32($DA000000);                         { ble cap_done }
          EmitLoadImmArm32(7, 256);
          Patch32(j, $DA000000 or ((((CodeLen - j) div 4) - 2) and $00ffffff));
          EmitI32($E5837000);                         { str r7, [r3] }
          EmitI32($E3A00000);                         { mov r0, #0 }
          EmitI32($E5830004);                         { str r0, [r3,#4] }
          EmitI32($E1A00003);                         { mov r0, r3 }
          Exit;
        end;

        if ((op = Ord(tkEq)) or (op = Ord(tkNeq))) and
           (((IntToTypeKind(IRTk[left]) = tyAnsiString) or TypeIsFrozenString(IntToTypeKind(IRTk[left]))) or
            ((IntToTypeKind(IRTk[right]) = tyAnsiString) or TypeIsFrozenString(IntToTypeKind(IRTk[right])))) and
           (((IntToTypeKind(IRTk[left]) in [tyAnsiString, tyChar, tyPointer]) or TypeIsFrozenString(IntToTypeKind(IRTk[left]))) and
            ((IntToTypeKind(IRTk[right]) in [tyAnsiString, tyChar, tyPointer]) or TypeIsFrozenString(IntToTypeKind(IRTk[right])))) then
        begin
          lhsTk := IRStrTkOf(left);
          rhsTk := IRStrTkOf(right);
          { A frozen-string operand reached through a pointer deref or a pointer
            field (`pstr^`, `rec.pstrField^`) is tagged tyPointer, but its value is
            the buffer address — decode it as a frozen string. The condition above
            still requires the other side to be a genuine string, so a real
            pointer/integer compare never lands here. Mirrors i386/x86-64, which
            tolerate the tyPointer tag in their string-equality path. }
          if lhsTk = tyPointer then lhsTk := tyString;
          if rhsTk = tyPointer then rhsTk := tyString;
          IREmitNodeArm32(left);  EmitI32($E92D0001); { push lhs }
          IREmitNodeArm32(right); EmitI32($E92D0001); { push rhs }

          EmitI32($E59D0000);                         { r0 = rhs value }
          EmitArm32StringParts(0, 1, 2, rhsTk, 0);    { r1=srcB, r2=lenB }
          EmitI32($E92D0006);                         { push {r1,r2} }
          EmitI32($E59D000C);                         { r0 = lhs value }
          EmitArm32StringParts(0, 1, 2, lhsTk, 12);   { r1=srcA, r2=lenA }
          EmitI32($E1A00002);                         { mov r0, r2 (lenA) }
          EmitI32($E59D3000);                         { r3 = srcB }
          EmitI32($E59D2004);                         { r2 = lenB }
          EmitI32($E28DD008);                         { add sp, sp, #8 }
          procIdx := FindProc('PXXStrEq');
          if procIdx < 0 then Error('compiler error: PXXStrEq not found');
          EmitCallProc(procIdx);
          if op = Ord(tkNeq) then
            EmitI32($E2200001);                       { eor r0, r0, #1 }

          EmitI32($E92D0001);                         { push result }
          if (IntToTypeKind(IRTk[left]) = tyAnsiString) and IRNodeOwnsManagedStr(left) then
          begin
            EmitI32($E59D0008);                       { lhs }
            EmitStrDecRefArm32;
          end;
          if (IntToTypeKind(IRTk[right]) = tyAnsiString) and IRNodeOwnsManagedStr(right) then
          begin
            EmitI32($E59D0004);                       { rhs }
            EmitStrDecRefArm32;
          end;
          EmitI32($E8BD0001);                         { pop result }
          EmitI32($E28DD008);                         { drop rhs,lhs }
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
            managed or frozen string); a Char operand is wrapped into a string
            by the AN_BINOP lowering before it reaches any backend. Otherwise a
            byte-for-byte clone of the equality arm above. }
          lhsTk := IRStrTkOf(left);
          rhsTk := IRStrTkOf(right);
          IREmitNodeArm32(left);  EmitI32($E92D0001); { push lhs }
          IREmitNodeArm32(right); EmitI32($E92D0001); { push rhs }

          EmitI32($E59D0000);                         { r0 = rhs value }
          EmitArm32StringParts(0, 1, 2, rhsTk, 0);    { r1=srcB, r2=lenB }
          EmitI32($E92D0006);                         { push {r1,r2} }
          EmitI32($E59D000C);                         { r0 = lhs value }
          EmitArm32StringParts(0, 1, 2, lhsTk, 12);   { r1=srcA, r2=lenA }
          EmitI32($E1A00002);                         { mov r0, r2 (lenA) }
          EmitI32($E59D3000);                         { r3 = srcB }
          EmitI32($E59D2004);                         { r2 = lenB }
          EmitI32($E28DD008);                         { add sp, sp, #8 }
          procIdx := FindProc('PXXStrCmp3');
          if procIdx < 0 then Error('compiler error: PXXStrCmp3 not found');
          EmitCallProc(procIdx);                      { r0 = -1/0/1 }
          EmitAsmArm32('cmp r0, #0');
          EmitSetccArm32(op, True);                   { signed -> 0/1 }

          EmitI32($E92D0001);                         { push result }
          if (IntToTypeKind(IRTk[left]) = tyAnsiString) and IRNodeOwnsManagedStr(left) then
          begin
            EmitI32($E59D0008);                       { lhs }
            EmitStrDecRefArm32;
          end;
          if (IntToTypeKind(IRTk[right]) = tyAnsiString) and IRNodeOwnsManagedStr(right) then
          begin
            EmitI32($E59D0004);                       { rhs }
            EmitStrDecRefArm32;
          end;
          EmitI32($E8BD0001);                         { pop result }
          EmitI32($E28DD008);                         { drop rhs,lhs }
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
          IREmitNodeArm32(left);
          if not TypeIsFloat(lhsTk) then EmitIntToD0Arm32Tk(lhsTk);
          EmitI32($ED2D0B02);                    { vpush {d0} }
          IREmitNodeArm32(right);
          if not TypeIsFloat(rhsTk) then EmitIntToD0Arm32Tk(rhsTk);
          EmitI32($EEB01B40);                    { vmov.f64 d1, d0 }
          EmitI32($ECBD0B02);                    { vpop {d0} (left) }

          if op = Ord(tkPlus) then EmitI32($EE300B01)        { vadd.f64 d0, d0, d1 }
          else if op = Ord(tkMinus) then EmitI32($EE300B41)  { vsub.f64 d0, d0, d1 }
          else if op = Ord(tkStar) then EmitI32($EE200B01)   { vmul.f64 d0, d0, d1 }
          else if op = Ord(tkSlash) then EmitI32($EE800B01)  { vdiv.f64 d0, d0, d1 }
          else if (op = Ord(tkEq)) or (op = Ord(tkNeq)) or (op = Ord(tkLt)) or
                  (op = Ord(tkLe)) or (op = Ord(tkGt)) or (op = Ord(tkGe)) then
          begin
            EmitI32($EEB40B41);                  { vcmp.f64 d0, d1 }
            EmitI32($EEF1FA10);                  { vmrs APSR_nzcv, fpscr }
            EmitSetccArm32Float(op);             { NaN-correct: mi/ls for </<= }
          end
          else
            Error('target arm32: unsupported float binop');
          Exit;
        end;

        { 64-bit (Int64/UInt64) ops use the dedicated r0:r1 path. A comparison
          carries a Boolean result tk, so key off the operands too. }
        { `in` is NOT 64-bit arithmetic: its result is Boolean and its right
          operand is a SET ADDRESS. Routing it here on a 64-bit LEFT operand
          reached the 64-bit emitter, which has no tkIn arm and raised
          "64-bit binop operator not yet supported" -- `q in s` with an Int64 q
          failed to COMPILE on all four 32-bit backends. Handled below instead,
          where the element is narrowed safely first.
          bug-a-set-membership-truncates-the-test-value-on-32-bit-backends }
        narrow32 := low32Dem and Arm32NarrowBinop(node);
        if (not narrow32) and (op <> Ord(tkIn)) and
           (Is64BitArm32(tk) or Is64BitArm32(lhsTk) or Is64BitArm32(rhsTk)) then
        begin
          EmitBinop64Arm32(left, right, op,
            not TypeBinop64Unsigned(op, lhsTk, rhsTk),
            (IRIVal[node] = 1) and ((op = Ord(tkPlus)) or (op = Ord(tkMinus)) or (op = Ord(tkStar))),
            not TypeSigned(IntToTypeKind(IRTk[node])));
          Exit;
        end;

        { The result TAG does not choose the operation — the OPERANDS do. A frozen
          string value IS its address (ir.inc AN_DEREF), so `PString(NativeInt(
          pk[i]))^` arrives here as pointer arithmetic tagged tyString, and a
          gate that read only `tk` refused it. x86-64 has no gate at all; these
          three invented one, and it walled off the ENTIRE NilPy runtime on i386
          and arm32 — every .npy program, on every 32-bit cross target.
          bug-a-a-string-tagged-address-binop-walls-off-nilpy-on-three-targets }
        if not (TypeIsOrdinal(tk) or (tk = tyBoolean) or (tk = tyUnknown) or
                (BinopOperandIsMachineWord(lhsTk) and
                 BinopOperandIsMachineWord(rhsTk))) then
          Error('target arm32: non-integer binop not yet supported: ' +
                TypeKindSpelling(tk) + ' (op token ' + AIntToStr(op) + ', operands ' +
                TypeKindSpelling(lhsTk) + ', ' + TypeKindSpelling(rhsTk) + ')' +
                CurProcNoteForError);
        Arm32Low32Demand := narrow32;
        IREmitNodeArm32(left);
        { 64-bit element into `in`: a set holds only 0..255, so any nonzero high
          word -- $FFFFFFFF for a negative included -- is out of range. Saturate
          to 256 and let the EXISTING unsigned `cmp r0,#255 / bhi` decide, rather
          than adding a second range check that could disagree with the first.
          Before the push: the high word is r1 and the right operand clobbers it. }
        if (op = Ord(tkIn)) and Is64BitArm32(lhsTk) then
        begin
          EmitI32($E3510000);                { cmp r1, #0 }
          EmitI32($13A00C01);                { movne r0, #256 }
        end;
        EmitI32($E92D0001); { push {r0} }
        Arm32Low32Demand := narrow32;
        IREmitNodeArm32(right);
        EmitI32($E1A01000); { mov r1, r0 }
        EmitI32($E8BD0001); { pop {r0} }

        if op = Ord(tkPlus) then
        begin
          { {$Q+}: on ILP32 the 32-bit op IS the full width — flag-setting form
            plus a trap: V for signed, C for unsigned. Sub-32-bit destinations
            are exact here and range-checked at the narrowing store
            (bug-qplus-narrow-32bit-backends). }
          if IRIVal[node] = 1 then
          begin
            EmitI32($E0900001);                            { adds r0, r0, r1 }
            if TypeSigned(IntToTypeKind(IRTk[node])) then
              EmitOvfCheckArm32($7A000000)                 { b.vc skip }
            else
              EmitOvfCheckArm32($3A000000);                { b.cc skip }
          end
          else
            EmitI32($E0800001);                            { add r0, r0, r1 }
        end
        else if op = Ord(tkMinus) then
        begin
          if IRIVal[node] = 1 then
          begin
            EmitI32($E0500001);                            { subs r0, r0, r1 }
            if TypeSigned(IntToTypeKind(IRTk[node])) then
              EmitOvfCheckArm32($7A000000)                 { b.vc skip }
            else
              EmitOvfCheckArm32($2A000000);                { b.cs skip (no borrow) }
          end
          else
            EmitI32($E0400001);                            { sub r0, r0, r1 }
        end
        else if op = Ord(tkStar) then
        begin
          if (IRIVal[node] = 1) and TypeSigned(IntToTypeKind(IRTk[node])) then
          begin
            { signed checked mul: 64-bit product, trap unless the high word is
              the sign extension of the low. Unsigned checked mul stays
              deferred, like the 64-bit pair path records. }
            EmitI32($E0C32190);                            { smull r2, r3, r0, r1 }
            EmitI32($E1530FC2);                            { cmp r3, r2 asr #31 }
            EmitOvfCheckArm32($0A000000);                  { b.eq skip (in range) }
            EmitI32($E1A00002);                            { mov r0, r2 }
          end
          else
            EmitI32($E0000091);                            { mul r0, r1, r0 }
        end
        else if op = Ord(tkDiv) then
        begin
          EmitDivZeroCheckArm32(True);
          { unsigned dividend (Cardinal/LongWord, C unsigned int) -> udiv (bit21) }
          if TypeDivideUnsigned(lhsTk, rhsTk) then EmitI32($E730F110)   { udiv r0, r0, r1 }
          else EmitI32($E710F110);                               { sdiv r0, r0, r1 }
        end
        else if op = Ord(tkMod) then
        begin
          EmitDivZeroCheckArm32(True);
          if TypeDivideUnsigned(lhsTk, rhsTk) then EmitI32($E732F110)   { udiv r2, r0, r1 }
          else EmitI32($E712F110);                               { sdiv r2, r0, r1 }
          EmitI32($E0020192);  { mul r2, r2, r1 }
          EmitI32($E0400002);  { sub r0, r0, r2 }
        end
        else if op = Ord(tkAnd) then EmitI32($E0000001)    { and r0, r0, r1 }
        else if op = Ord(tkOr) then EmitI32($E1800001)     { orr r0, r0, r1 }
        else if op = Ord(tkXor) then EmitI32($E0200001)    { eor r0, r0, r1 }
        else if op = Ord(tkShl) then EmitI32($E1A00110)    { lsl r0, r0, r1 }
        else if op = Ord(tkShrLogical) then EmitI32($E1A00130)  { lsr r0, r0, r1 }
        else if op = Ord(tkShr) then EmitI32($E1A00150)    { C signed >> (bug-c-signed-arith-shift-right); asr r0, r0, r1 }
        else if (op = Ord(tkEq)) or (op = Ord(tkNeq)) or (op = Ord(tkLt)) or
                (op = Ord(tkLe)) or (op = Ord(tkGt)) or (op = Ord(tkGe)) then
        begin
          EmitI32($E1500001); { cmp r0, r1 }
          EmitSetccArm32(op, not TypeCompareUnsigned(lhsTk, rhsTk));
        end
        else if op = Ord(tkIn) then
        begin
          { Set membership: r0 = element, r1 = set address. Result (0/1) -> r0. }
          EmitI32($E35000FF);                   { cmp r0, #255 }
          p1 := CodeLen; EmitI32($8A000000);    { bhi out-of-range (patched) }
          EmitI32($E1A021A0);                   { lsr r2, r0, #3 (byte index) }
          EmitI32($E7D12002);                   { ldrb r2, [r1, r2] (set byte) }
          EmitI32($E2003007);                   { and r3, r0, #7 (bit index) }
          EmitI32($E3A00001);                   { mov r0, #1 }
          EmitI32($E1A00310);                   { lsl r0, r0, r3 }
          EmitI32($E1120000);                   { tst r2, r0 }
          EmitI32($13A00001);                   { movne r0, #1 }
          EmitI32($03A00000);                   { moveq r0, #0 }
          p2 := CodeLen; EmitI32($EA000000);    { b done (patched) }
          Patch32(p1, $8A000000 or (((CodeLen - p1 - 8) div 4) and $00FFFFFF));
          EmitI32($E3A00000);                   { mov r0, #0 }
          Patch32(p2, $EA000000 or (((CodeLen - p2 - 8) div 4) and $00FFFFFF));
        end
        else
          Error('target arm32: binop operator not yet supported');
      end;

    IR_CALL:
      begin
        procIdx := IRA[node];
        if procIdx = -Ord(tkGetMem) then
        begin
          { GetMem / New / class instantiation. For a class: alloc, store the
            VMT pointer at offset 0, run the ctor, return Self in r0. AAPCS:
            word-push each arg (Self deepest), load r0..r3, drop the block. }
          classIdx := IRC[node];
          argNode := IRB[node];          { size arg }
          IREmitNodeArm32(IRA[argNode]); { size -> r0 }
          EmitHeapAllocLockedArm32;      { r0 = payload pointer }
          if classIdx < REC_UCLASS_BASE then
            Exit;                        { plain GetMem: pointer in r0 }
          EmitLoadDataRefArm32(9, UClsVMTOffset[classIdx - REC_UCLASS_BASE]); { r9 = VMT addr }
          EmitI32($E5809000);            { str r9, [r0] (VMT pointer) }
          p1 := IRResolveCtorProc(node, classIdx);   { overload-resolved ctor }
          if p1 < 0 then
            Exit;                        { no ctor: instance pointer in r0 }
          EmitI32($E92D0001);            { push {r0} (Self = word 0, deepest) }
          nArgs := 1;                    { total arg WORDS }
          j := 1;                        { PARAMETER index; Self is 0 }
          argNode := IRB[node];          { size arg }
          argNode := IRB[argNode];       { first explicit ctor arg }
          while argNode <> -1 do
          begin
            { The constructor ladder was the FIFTH copy of this decision and the
              one nobody updated: it pushed exactly one word per argument, so an
              Int64 or a 5..8 byte record constructor parameter lost its high
              word and every parameter after it shifted. MEASURED before this
              arm existed: `TC64.Create(70000, 1, 2, 3, 4)` with
              `a: Int64` answered 4295039530 for 71234 -- the high word read back
              as the neighbouring slot. It asks Arg32Class now, like the direct,
              virtual and indirect ladders above it.
              bug-a-the-constructor-argument-ladder-is-the-copy-that-never-learned-argument-classes }
            argCls := Arg32Class(p1, j, IntToTypeKind(IRTk[IRA[argNode]]));
            if argCls = A32_SET then argCls := A32_WORD;   { arm32 passes a set by address }
            if (argCls = A32_RECORD) or (argCls = A32_PAIR64) then
            begin
              if argCls = A32_PAIR64 then EmitNode64Arm32(IRA[argNode])
              else IREmitNodeArm32(IRA[argNode]);          { r0=lo, r1=hi }
              EmitI32($E92D0001);        { push {r0} (lo) }
              EmitI32($E92D0002);        { push {r1} (hi) }
            end
            else if argCls = A32_DOUBLE then
            begin
              IREmitNodeArm32(IRA[argNode]);               { d0 }
              if not TypeIsFloat(IntToTypeKind(IRTk[IRA[argNode]])) then
                EmitIntToD0Arm32Tk(IntToTypeKind(IRTk[IRA[argNode]]));
              EmitI32($EC510B10);                          { vmov r0, r1, d0 }
              EmitI32($E92D0001); EmitI32($E92D0002);      { push lo, hi }
            end
            else if argCls = A32_SINGLE then
            begin
              IREmitNodeArm32(IRA[argNode]);               { d0 }
              if not TypeIsFloat(IntToTypeKind(IRTk[IRA[argNode]])) then
                EmitIntToD0Arm32Tk(IntToTypeKind(IRTk[IRA[argNode]]));
              EmitI32($EEB70BC0);                          { vcvt.f32.f64 s0, d0 }
              EmitI32($EE100A10);                          { vmov r0, s0 }
              EmitI32($E92D0001);                          { push {r0} }
            end
            else
            begin
              IREmitNodeArm32(IRA[argNode]);
              EmitI32($E92D0001);        { push {r0} }
            end;
            Inc(nArgs, Arg32Words(argCls, p1, j));
            Inc(j);
            argNode := IRB[argNode];
          end;
          if nArgs <= 4 then
          begin
            for i := 0 to nArgs - 1 do
              EmitI32($E59D0000 or (i shl 12) or ((nArgs - 1 - i) * 4)); { ldr r[i], [sp, #off] }
            EmitLoadImmArm32(9, nArgs * 4);
            EmitI32($E08DD009);          { add sp, sp, r9 (drop pushed words) }
            EmitI32($E92D0001);          { push {r0} (save Self) }
            EmitCallProc(p1);
            EmitI32($E8BD0001);          { pop {r0} (Self = constructor result) }
          end
          else
          begin
            { More than four words: r0-r3 take the first four and words 4..n-1
              STAY on the stack across the call, because they are the callee's
              incoming stack arguments. Exactly the j>4 arm the direct, virtual
              and indirect ladders in this file already use, and the pushes above
              produced the identical layout (Self deepest, arg k at
              [sp+(nArgs-1-k)*4]), so nothing about the block has to change --
              only the decision not to drop it early.

              This refused outright before, on every constructor of five or more
              parameter words, and arm32 was the only target that did:
              `TWide.Create(1,2,3,4,5,6)` builds and answers 123456 on x86-64,
              i386, aarch64 and riscv32.

              Self is NOT re-pushed here. The <= 4 arm saves it because it has
              already dropped the block; this arm still has it, at the deepest
              slot, so it is reloaded from there after the call and the block is
              dropped once. One fewer push and no second copy to keep in step.
              bug-a-arm32-refuses-a-constructor-with-more-than-four-parameter-words }
            for i := 0 to 3 do
              EmitI32($E59D0000 or (i shl 12) or ((nArgs - 1 - i) * 4)); { ldr r[i], [sp, #off] }
            EmitCallProc(p1);
            EmitI32($E59D0000 or ((nArgs - 1) * 4));  { ldr r0, [sp, #(nArgs-1)*4] (Self) }
            EmitLoadImmArm32(9, nArgs * 4);
            EmitI32($E08DD009);          { add sp, sp, r9 (drop the whole block) }
          end;
          Exit;
        end;
        if procIdx = -Ord(tkFreeMem) then
        begin
          argNode := IRB[node];          { pointer arg }
          IREmitNodeArm32(IRA[argNode]); { p -> r0 }
          EmitHeapFreeLockedArm32;
          Exit;
        end;
        if procIdx = -102 then
        begin
          { SetLength(arr, n) -> PXXDynSetLen(slotAddr, n, desc); SetLength on a
            managed AnsiString -> PXXStrSetLen(slotAddr, n). }
          argNode := IRB[node];          { arg1 = array/string lvalue }
          valNode := IRB[argNode];       { arg2 = new length }
          left := IRA[argNode];          { IR_LEA or IR_LOAD_SYM node }
          if (IRKind[left] = IR_LOAD_SYM) and
             (Syms[IRA[left]].TypeKind = tyAnsiString) then
          begin
            { Managed-string SetLength via the portable runtime helper. Load the
              handle slot's address into r0 (a by-ref param slot holds the
              caller's slot address — deref once). }
            si := IRA[left];
            if (Syms[si].Kind = skParam) and Syms[si].IsRef then
            begin
              EmitLoadImmArm32(0, Syms[si].Offset);
              EmitI32($E08B0000);        { add r0, fp, r0 (param slot addr) }
              EmitI32($E5900000);        { ldr r0, [r0] (caller slot addr) }
            end
            else if Syms[si].Kind = skGlobal then
            begin
              EmitI32($E59F0000); EmitI32($EA000000); EmitGlobRef(Syms[si].Offset);
            end
            else
            begin
              EmitLoadImmArm32(0, Syms[si].Offset);
              EmitI32($E08B0000);        { add r0, fp, r0 }
            end;
            EmitI32($E92D0001);          { push {r0} slotAddr }
            IREmitNodeArm32(IRA[valNode]); { r0 = n }
            EmitI32($E92D0001);          { push {r0} n }
            EmitI32($E8BD0002);          { pop {r1} (n) }
            EmitI32($E8BD0001);          { pop {r0} (slotAddr) }
            procIdx := FindProc('PXXStrSetLen');
            if procIdx < 0 then Error('compiler error: PXXStrSetLen not found');
            EmitCallProc(procIdx);
            Exit;
          end;
          if IRKind[left] <> IR_LEA then
            Error('target arm32: SetLength expects an array variable');
          si := IRA[left];
          if not (Syms[si].IsArray and (Syms[si].ArrLen = -1)) then
            Error('target arm32: SetLength only supports dynamic arrays yet');
          { slot address -> r0, push. For a by-ref (var/out) param the slot holds
            &caller_slot, so deref to it; PXXDynSetLen resizes and publishes the
            new handle into caller_slot. }
          if Syms[si].Kind = skGlobal then
          begin
            EmitI32($E59F0000); EmitI32($EA000000); EmitGlobRef(Syms[si].Offset);
          end
          else
          begin
            EmitLoadImmArm32(0, Syms[si].Offset);
            EmitI32($E08B0000);          { add r0, fp, r0 }
          end;
          if (Syms[si].Kind = skParam) and Syms[si].IsRef then
            EmitI32($E5900000);          { ldr r0, [r0] = &caller_slot }
          EmitI32($E92D0001);            { push {r0} slotAddr }
          IREmitNodeArm32(IRA[valNode]); { r0 = n }
          EmitI32($E92D0001);            { push {r0} n }
          EmitI32($E8BD0002);            { pop {r1} (n) }
          EmitI32($E8BD0001);            { pop {r0} (slotAddr) }
          EmitLoadDataRefArm32(2, GetOrAllocSymRTTI(si)); { r2 = desc }
          procIdx := FindProc('PXXDynSetLen');
          if procIdx < 0 then Error('compiler error: PXXDynSetLen not found');
          EmitCallProc(procIdx);
          Exit;
        end;
        if procIdx = -101 then
        begin
          { SetLength(s, n) on a frozen inline string: store n into the 8-byte
            length prefix at [buffer+0] (hi dword = 0, length < 4GB). The buffer
            address comes straight from EmitLoadVarAddrArm32 (which already loads
            the pointer P for a string param). Mirrors x86-64 EmitStoreStrLen. }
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
              Error('target arm32: SetLength expects a string variable');
            IREmitNodeArm32(left);         { r0 = buffer address }
            EmitI32($E92D0001);            { push {r0} buffer addr }
            IREmitNodeArm32(IRA[valNode]); { r0 = new length }
            EmitI32($E8BD0002);            { pop {r1} buffer addr }
            EmitStoreStrLenArm32(0, 1, 2, IRFrozenKindOfAddr(left));
            Exit;
          end;
          si := IRA[left];
          EmitLoadVarAddrArm32(si);    { r0 = buffer addr }
          EmitI32($E92D0001);          { push {r0} buffer addr }
          IREmitNodeArm32(IRA[valNode]); { r0 = new length }
          EmitI32($E8BD0002);          { pop {r1} buffer addr }
          EmitStoreStrLenArm32(0, 1, 2, Syms[si].TypeKind);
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

              IRFrozenKindOfAddr and NOT IRStrTkOf, because this arm knowingly
              accepts a POINTER-typed node and IRStrTkOf answers about the
              node's own kind first — for a tyPointer LEA it returns tyPointer
              and never consults the symbol. Measured on aarch64, where that
              made Length answer the length byte followed by the characters. }
            IREmitNodeArm32(valNode);    { r0 = frozen buffer addr }
            EmitLoadStrLenArm32(0, 0, IRFrozenKindOfAddr(valNode));
            Exit;
          end;
          IREmitNodeArm32(valNode);      { r0 = handle (or 0) }
          if (IRKind[valNode] = IR_INDEX) or (IRKind[valNode] = IR_FIELD) or
             ((IRKind[valNode] = IR_LEA) and (Syms[IRA[valNode]].Kind = skParam) and
              Syms[IRA[valNode]].IsRef and (Syms[IRA[valNode]].TypeKind = tyAnsiString) and
              not Syms[IRA[valNode]].IsArray) then
            EmitI32($E5900000);          { ldr r0, [r0] (deref slot/&handle to handle) }
          EmitI32($E3500000);            { cmp r0, #0 }
          EmitI32($0A000000);            { beq +1 (skip ldr) }
          EmitI32($E5100008);            { ldr r0, [r0, #-8] }
          Exit;
        end;
        if procIdx = -100 then
        begin
          { LoadFile(path, dst): read the whole file named by `path` into the
            managed-string `dst` via the portable PXXStrLoadFile helper, then
            publish the new handle (releasing dst's old one). Managed dst only —
            compiler.pas reads into AnsiString. }
          argNode := IRB[node];
          left := IRA[argNode];          { val1 = path node }
          valNode := IRB[argNode];       { arg2 }
          right := IRA[valNode];         { val2 = dst node }
          if not ((IRKind[right] = IR_LOAD_SYM) and
                  (Syms[IRA[right]].TypeKind = tyAnsiString)) then
            Error('target arm32: LoadFile expects a managed-string destination');
          si := IRA[right];              { dst sym }
          IREmitNodeArm32(left);         { r0 = path handle = nul-terminated C string }
          procIdx := FindProc('PXXStrLoadFile');
          if procIdx < 0 then Error('compiler error: PXXStrLoadFile not found');
          EmitCallProc(procIdx);              { r0 = new managed handle (refcount 1) }
          EmitI32($E92D0001);            { push {r0} new }
          EmitLoadVarArm32(si);          { r0 = dst old handle }
          EmitStrDecRefArm32;
          EmitI32($E8BD0001);            { pop {r0} new }
          EmitStoreVarArm32(si);
          Exit;
        end;
        if procIdx < 0 then
        begin
          j := -procIdx;
          if (j = Ord(tkOrd)) or (j = Ord(tkChr)) or
             (j = Ord(tkInteger_T)) or (j = Ord(tkLongWord_T)) or
             (j = Ord(tkChar_T)) or (j = Ord(tkBoolean_T)) or
             (j = Ord(tkString_T)) then
          begin
            { type-pun passthrough: evaluate the argument in place }
            argNode := IRB[node];
            IREmitNodeArm32(IRA[argNode]);
            Exit;
          end;
          if j = 200 then
          begin
            { int(x): float/Variant -> integer }
            argNode := IRB[node];
            valNode := IRA[argNode];
            if IntToTypeKind(IRTk[valNode]) = tyVariant then
            begin
              EmitLoadVariantAddrArm32(valNode);    { r0 = slot addr }
              EmitI32($E5901000);                   { ldr r1, [r0] (tag low) }
              EmitI32($E3510003);                   { cmp r1, #3 (VT_DOUBLE) }
              i := CodeLen;
              EmitI32($1A000000);                   { bne .not_double }
              EmitI32($E5901008);                   { ldr r1, [r0, #8] }
              EmitI32($E590000C);                   { ldr r0, [r0, #12] }
              EmitI32($EC401B10);                   { vmov d0, r1, r0 }
              EmitI32($EEBD0BC0);                   { vcvt.s32.f64 s0, d0 }
              EmitI32($EE100A10);                   { vmov r0, s0 }
              lo := CodeLen;
              EmitI32($EA000000);                   { b .done }
              Patch32(i, $1A000000 or ((((CodeLen - i) div 4) - 2) and $00ffffff));
              EmitI32($E5900008);                   { ldr r0, [r0, #8] (payload low) }
              Patch32(lo, $EA000000 or ((((CodeLen - lo) div 4) - 2) and $00ffffff));
              Exit;
            end;
            IREmitNodeArm32(valNode);
            if TypeIsFloat(IntToTypeKind(IRTk[valNode])) then
            begin
              EmitI32($EEBD0BC0);                   { vcvt.s32.f64 s0, d0 (trunc) }
              EmitI32($EE100A10);                   { vmov r0, s0 }
            end;
            Exit;
          end
          else if (j = 203) or (j = 204) or (j = 205) or (j = 206) then
          begin
            { Float intrinsics: 203 Trunc, 204 Round, 205 Frac, 206 Int }
            argNode := IRB[node];
            valNode := IRA[argNode];
            IREmitNodeArm32(valNode);
            if TypeIsFloat(IntToTypeKind(IRTk[valNode])) then
            begin
              if j = 204 then procIdx := FindProc('__pxx_d2i64_rne')
              else procIdx := FindProc('__pxx_d2i64');
              if ((j = 203) or (j = 204)) and Is64BitArm32(IntToTypeKind(IRTk[node])) and
                 (procIdx >= 0) then
              begin
                { 64-bit result: VFP vcvt.s32.f64 is 32-bit only and saturates at
                  2^31, so an Int64 cast of a large double (e.g. sqlite's %f
                  double->u64) came out wrong. Route through the soft-float 64-bit
                  kernel. arm32 carries the value as double in d0. (Falls back to
                  the 32-bit VFP path below when softfloat is absent — e.g. a
                  minimal program with no builtin/heap that never pulled it.) }
                EmitI32($EC510B10);                 { vmov r0, r1, d0 (double bits -> Int64 arg) }
                EmitCallProc(procIdx);              { r0:r1 = Int64 result }
                Exit;
              end;
              if j = 203 then
              begin
                { An UNSIGNED 32-bit result converts unsigned: vcvt.s32 saturates
                  at 2^31, so `(unsigned)3.0e9` was 2147483647 where C gives
                  3000000000 (in range for unsigned, so defined behaviour). }
                if (not Is64BitArm32(IntToTypeKind(IRTk[node]))) and
                   TypeIsOrdinal(IntToTypeKind(IRTk[node])) and
                   (not TypeSigned(IntToTypeKind(IRTk[node]))) then
                  EmitI32($EEBC0BC0)                { vcvt.u32.f64 s0, d0 (round-zero) }
                else
                  EmitI32($EEBD0BC0);               { vcvt.s32.f64 s0, d0 (round-zero) }
                EmitI32($EE100A10);                 { vmov r0, s0 }
                if Is64BitArm32(IntToTypeKind(IRTk[node])) then
                  EmitI32($E1A01FC0);               { mov r1, r0, asr #31 (widen to Int64) }
              end
              else if j = 204 then
              begin
                EmitI32($EEBD0B40);                 { vcvtr.s32.f64 s0, d0 (FPSCR RN = half-even) }
                EmitI32($EE100A10);                 { vmov r0, s0 }
                if Is64BitArm32(IntToTypeKind(IRTk[node])) then
                  EmitI32($E1A01FC0);               { mov r1, r0, asr #31 (widen to Int64) }
              end
              else if (j = 205) or (j = 206) then
              begin
                { Frac / Int are FLOAT-domain operations: remove the fraction,
                  stay a double. VFPv2/v3 has no round-to-integral instruction
                  (vrintz is ARMv8), so the old lowering detoured through
                  vcvt.s32.f64 — a 32-bit integer, which saturated every
                  |x| >= 2^31 to 2147483647.0 and made Sin(1e20) NaN
                  (bug-a-int-of-a-large-double-saturates-to-32-bit-on-i386-and-arm32).
                  The soft-float kernel is pure bit manipulation on the double
                  (clear the fractional mantissa bits per the exponent), exact
                  for every finite value and pass-through for inf/NaN — the same
                  one riscv32 and xtensa already call, which is why they were
                  the correct targets. The VFP path stays as the fallback for a
                  minimal program that never linked softfloat, where the old
                  2^31 ceiling is still better than an unresolved call. }
                if j = 205 then procIdx := FindProc('__pxx_dfrac')
                else procIdx := FindProc('__pxx_dint');
                if procIdx >= 0 then
                begin
                  EmitI32($EC510B10);               { vmov r0, r1, d0 (double bits) }
                  EmitCallProc(procIdx);            { r0:r1 = result bits }
                  EmitI32($EC410B10);               { vmov d0, r0, r1 }
                end
                else if j = 205 then
                begin
                  { Frac = x - trunc(x). Scratch s8 (in d4): s0 aliases the
                    low half of d0, converting into it would corrupt x. }
                  EmitI32($EEBD4BC0);               { vcvt.s32.f64 s8, d0 }
                  EmitI32($EEB81BC4);               { vcvt.f64.s32 d1, s8 }
                  EmitI32($EE300B41);               { vsub.f64 d0, d0, d1 }
                end
                else
                begin
                  EmitI32($EEBD0BC0);               { vcvt.s32.f64 s0, d0 }
                  EmitI32($EEB80BC0);               { vcvt.f64.s32 d0, s0 }
                end;
              end;
            end
            else
            begin
              { integer argument }
              if j = 205 then
              begin
                EmitLoadImmArm32(0, 0);
                EmitLoadImmArm32(1, 0);
                EmitI32($EC410B10);                 { vmov d0, r0, r1 = 0.0 }
              end
              else if j = 206 then
                { Int(integer) -> double. The typeless wrapper hardcodes
                  tyInteger, so a 64-bit source dropped r1 and a Cardinal >= 2^31
                  read negative — `(double)9007199254740991ULL` was -1
                  (bug-c-int64-to-double-cast-truncates-on-32bit). Pass the real
                  source type; EmitIntToD0Arm32Tk already routes 64-bit through
                  __pxx_l2d / __pxx_ul2d and unsigned-32 through vcvt.f64.u32. }
                EmitIntToD0Arm32Tk(IntToTypeKind(IRTk[valNode]))
              { 203/204: r0 already holds the value -- but the RESULT is 64-bit
                and a 32-bit source never set r1, so `round(7)` printed
                582096337806295047 (7 under a garbage high word). Widen by the
                SOURCE's signedness, as i386 does with cdq; a 64-bit source
                already fills r0:r1.
                bug-a-arm32-round-or-trunc-of-a-32-bit-int-leaves-the-high-word-garbage }
              else if Is64BitArm32(IntToTypeKind(IRTk[node])) and
                      (not Is64BitArm32(IntToTypeKind(IRTk[valNode]))) then
              begin
                if TypeSigned(IntToTypeKind(IRTk[valNode])) then
                  EmitI32($E1A01FC0)                { mov r1, r0, asr #31 }
                else
                  EmitI32($E3A01000);               { mov r1, #0 }
              end;
            end;
            Exit;
          end
          else if j = Ord(tkArgCount) then
          begin
            { ArgCount/ParamCount = argc - 1. Initial sp points at argc. }
            EmitI32($E59F0000);             { ldr r0, [pc] }
            EmitI32($EA000000);             { b .+8 }
            EmitGlobRef(BSS_INITIAL_RSP);
            EmitI32($E5900000);             { ldr r0, [r0] = initial sp }
            EmitI32($E5900000);             { ldr r0, [r0] = argc }
            EmitI32($E2400001);             { sub r0, r0, #1 }
            Exit;
          end
          else if j = Ord(tkArgStr) then
          begin
            { ArgStr(index, strVar): fixed-string statement form. ParamStr
              expression assignments are handled by IR_STORE_SYM. }
            argNode := IRB[node];
            if argNode = -1 then
              Error('target arm32: ArgStr expects an index');
            IREmitNodeArm32(IRA[argNode]);  { r0 = argv index }
            argNode := IRB[argNode];
            if argNode = -1 then
              Error('target arm32: ParamStr expression must be assigned directly');
            valNode := IRA[argNode];
            { Managed-string dest (scalar `string` is tyAnsiString by default):
              build a heap AnsiString from argv[index] and publish it (release
              dst's old handle), mirroring LoadFile. The fixed-buffer emitter
              below is for a frozen string dest only. }
            if (IRKind[valNode] = IR_LOAD_SYM) and
               (Syms[IRA[valNode]].TypeKind = tyAnsiString) then
            begin
              si := IRA[valNode];
              EmitArgvToAnsiStringArm32;     { r0 (index) -> r0 = new handle }
              EmitI32($E92D0001);            { push {r0} new }
              EmitLoadVarArm32(si);          { r0 = old handle }
              EmitStrDecRefArm32;
              EmitI32($E8BD0001);            { pop {r0} new }
              EmitStoreVarArm32(si);
              Exit;
            end;
            if IRKind[valNode] <> IR_LEA then
              Error('target arm32: ArgStr expects a string variable');
            EmitArgvToFixedStringArm32(IRA[valNode]);
            Exit;
          end
          else if j = SPECIAL_IN then
          begin
            { x in [items]: items are constant single values or [lo..hi] ranges
              (IR_BLOCK, lo in IRA, hi in IRB). Accumulate membership in r4 using
              conditional execution — no shared true-label jump table needed. }
            argNode := IRB[node];          { arg1 = the test value (IR_ARG) }
            IREmitNodeArm32(IRA[argNode]);  { r0 = test value (r0:r1 if 64-bit) }
            { A 64-bit element against 32-bit constants. x86-64 compares with a
              REX.W `cmp` against a sign-extended imm32 and is right for free;
              every cmp below is 32 bits, so the high word went unread and
              `q in [1,2,3]` answered TRUE for q = 2^32+1. A value that does not
              FIT in a signed 32-bit int cannot equal any of the constants, so
              compute that once and AND it in at the end. Parked on the stack,
              not in a register: r2 and r4 are both live inside the item loop.
              Must precede the `mov r1, r0` below, which overwrites the high word. }
            if Is64BitArm32(IntToTypeKind(IRTk[IRA[argNode]])) then
            begin
              EmitI32($E1A02FC0);          { mov r2, r0, asr #31 (sign-extend lo) }
              EmitI32($E1520001);          { cmp r2, r1 }
              EmitI32($03A02001);          { moveq r2, #1  (representable) }
              EmitI32($13A02000);          { movne r2, #0 }
              EmitI32($E92D0004);          { push {r2} }
            end;
            EmitI32($E1A01000);            { mov r1, r0 (test value) }
            EmitI32($E3A04000);            { mov r4, #0 (result accumulator) }
            argNode := IRB[argNode];       { first set item }
            while argNode <> -1 do
            begin
              itemNode := IRA[argNode];
              if IRKind[itemNode] = IR_BLOCK then
              begin
                lo := Integer(IRIVal[IRA[itemNode]]);
                hi := Integer(IRIVal[IRB[itemNode]]);
                EmitLoadImmArm32(2, lo);
                EmitI32($E1510002);        { cmp r1, r2 }
                p1 := CodeLen; EmitI32($BA000000);   { blt skip (below lo) }
                EmitLoadImmArm32(2, hi);
                EmitI32($E1510002);        { cmp r1, r2 }
                p2 := CodeLen; EmitI32($CA000000);   { bgt skip (above hi) }
                EmitI32($E3A04001);        { mov r4, #1 (in range) }
                Patch32(p1, $BA000000 or ((((CodeLen - p1) div 4) - 2) and $00ffffff));
                Patch32(p2, $CA000000 or ((((CodeLen - p2) div 4) - 2) and $00ffffff));
              end
              else
              begin
                lo := Integer(IRIVal[itemNode]);
                EmitLoadImmArm32(2, lo);
                EmitI32($E1510002);        { cmp r1, r2 }
                EmitI32($03A04001);        { moveq r4, #1 }
              end;
              argNode := IRB[argNode];
            end;
            EmitI32($E1A00004);            { mov r0, r4 (result) }
            if Is64BitArm32(IntToTypeKind(IRTk[IRA[IRB[node]]])) then
            begin
              EmitI32($E8BD0004);          { pop {r2} (the fits flag) }
              EmitI32($E0000002);          { and r0, r0, r2 }
            end;
            Exit;
          end
          else if j = Ord(tkSysOpen) then
          begin
            { ARM EABI open(path, flags, mode): r7=5, r0=path, r1=flags,
              r2=mode. Managed AnsiString handles are nul-terminated paths. }
            argNode := IRB[node];
            valNode := IRA[argNode];
            if SysPathFrozenSym(argNode) >= 0 then
              EmitFrozenSysPathArm32(SysPathFrozenSym(argNode))   { r0 = path }
            else
            begin
              if IntToTypeKind(IRTk[valNode]) <> tyAnsiString then
                Error('target arm32: SysOpen expects a string path');
              IREmitNodeArm32(valNode);     { r0 = path handle }
            end;
            EmitI32($E92D0001);             { push {r0} path }
            argNode := IRB[argNode];
            IREmitNodeArm32(IRA[argNode]);  { r0 = flags }
            EmitI32($E1A01000);             { mov r1, r0 }
            EmitI32($E8BD0001);             { pop {r0} path }
            EmitI32($E3A02000);             { mov r2, #0 }
            EmitI32($E3A07005);             { mov r7, #5 (__NR_open) }
            EmitI32($EF000000);             { svc #0 }
            Exit;
          end
          else if j = Ord(tkSysRead) then
          begin
            { read(fd, buf, count): r7=3, r0=fd, r1=buf, r2=count. }
            argNode := IRB[node];
            IREmitNodeArm32(IRA[argNode]);  { r0 = fd }
            EmitI32($E92D0001);             { push {r0} fd }
            argNode := IRB[argNode];
            IREmitNodeArm32(IRA[argNode]);  { r0 = buf address }
            EmitI32($E92D0001);             { push {r0} buf }
            argNode := IRB[argNode];
            IREmitNodeArm32(IRA[argNode]);  { r0 = count }
            EmitI32($E1A02000);             { mov r2, r0 }
            EmitI32($E8BD0002);             { pop {r1} buf }
            EmitI32($E8BD0001);             { pop {r0} fd }
            EmitI32($E3A07003);             { mov r7, #3 (__NR_read) }
            EmitI32($EF000000);             { svc #0 }
            Exit;
          end
          else if j = Ord(tkSyswrite) then
          begin
            { write(fd, buf, count): r7=4, r0=fd, r1=buf, r2=count. }
            argNode := IRB[node];
            IREmitNodeArm32(IRA[argNode]);  { r0 = fd }
            EmitI32($E92D0001);             { push {r0} fd }
            argNode := IRB[argNode];
            IREmitNodeArm32(IRA[argNode]);  { r0 = buf address }
            EmitI32($E92D0001);             { push {r0} buf }
            argNode := IRB[argNode];
            IREmitNodeArm32(IRA[argNode]);  { r0 = count }
            EmitI32($E1A02000);             { mov r2, r0 }
            EmitI32($E8BD0002);             { pop {r1} buf }
            EmitI32($E8BD0001);             { pop {r0} fd }
            EmitI32($E3A07004);             { mov r7, #4 (__NR_write) }
            EmitI32($EF000000);             { svc #0 }
            Exit;
          end
          else if j = Ord(tkSysClose) then
          begin
            { close(fd): r7=6, r0=fd. }
            argNode := IRB[node];
            IREmitNodeArm32(IRA[argNode]);  { r0 = fd }
            EmitI32($E3A07006);             { mov r7, #6 (__NR_close) }
            EmitI32($EF000000);             { svc #0 }
            Exit;
          end
          else if j = Ord(tkSysFchmod) then
          begin
            { fchmod(fd, mode): r7=94, r0=fd, r1=mode. }
            argNode := IRB[node];
            IREmitNodeArm32(IRA[argNode]);  { r0 = fd }
            EmitI32($E92D0001);             { push {r0} fd }
            argNode := IRB[argNode];
            IREmitNodeArm32(IRA[argNode]);  { r0 = mode }
            EmitI32($E1A01000);             { mov r1, r0 }
            EmitI32($E8BD0001);             { pop {r0} fd }
            EmitI32($E3A0705E);             { mov r7, #94 (__NR_fchmod) }
            EmitI32($EF000000);             { svc #0 }
            Exit;
          end
          else if j = 210 then
          begin
            { bare `Eof` (stdin) -> PXXStdinEof: Boolean (portable builtin,
              shares the peek byte with PXXReadLine). }
            procIdx := FindProc('PXXStdinEof');
            if procIdx < 0 then Error('compiler error: PXXStdinEof not found');
            EmitCallProc(procIdx);
            Exit;
          end
          else
            Error('target arm32: builtin/special call not yet supported');
        end;
        { A bodied `cdecl` proc joins this path: it now has a genuine AAPCS
          soft-float prologue (the ProcCdecl arm of EmitParamSpillsForTarget),
          so its direct call sites must marshal AAPCS too. Only the CALL
          INSTRUCTION differs -- an external goes through its GOT slot, a bodied
          proc through EmitCallProc.

          PASCAL MODE ONLY, and omitting that broke lua and four C-conformance
          shards on aarch64. The C frontend marks EVERY C function ProcCdecl,
          and a C-defined function is NOT ProcExternal -- so `or ProcCdecl`
          dragged every C function in a C program onto this path, where it
          inherited the <=8 parameter refusal AND an AAPCS marshalling its
          prologue does not match: cparser.inc's aarch64 spill is POSITIONAL.
          x86-64 is unaffected by the same expression because cparser's x86-64
          spill really is SysV. In Pascal mode ProcCdecl implies this target has
          the prologue arm, which is what makes the path safe here.
          bug-a-the-cdecl-soundness-reject-still-has-its-argument-shaped-door-on-four-targets }
        if ProcExternal[procIdx] or CProcUsesCAbi(procIdx) then
        begin
          { External C call (armel / base AAPCS soft-float): the cross sysroot is
            armel (gnueabi, ld-linux.so.3), so FP and 64-bit values pass in the
            CORE registers r0..r3, not VFP. Build a contiguous argument block in a
            16-byte stack temp using AAPCS placement rules — 4 bytes for
            int/single/pointer, 8 bytes (8-byte aligned) for double/extended and
            Int64/UInt64 — then load words 0..3 into r0..r3. The value model keeps
            floats as doubles in d0, so a single arg is fcvt'd to s0 and a double
            stored from d0; results come back in r0 (int/single) or r0:r1
            (double/Int64) and are bridged back to the value model. The call goes
            through the external's GOT slot via EmitExternalCallArm32.

            PAST 16 BYTES the block spills to the STACK, ascending: the whole
            block is built in a stack temp of `blk` bytes, r0..r3 are loaded from
            its first four words, and then sp is raised by exactly 16 so that
            block offset 16 -- the first stack argument -- IS the sp the callee
            sees. The callee reads it back at [fp + 8 + (k-4)*4]
            (EmitParamSpillsForTarget's ProcCdecl arm); ascending on both sides,
            which is the AAPCS32 order and the OPPOSITE of the positional path
            below. bug-a-arm32-cdecl-has-no-aapcs-stack-argument-area }
          { Pass 1: compute the AAPCS block size. Walks the ACTUAL arguments, not
            the declared params, so a variadic tail is sized too -- pass 2 walks
            the same list and the two must agree offset for offset. }
          sz := 0;   { running block offset }
          if C32RecRet(procIdx) < 0 then sz := 4;   { a C struct result's pointer }
          argNode := IRB[node];
          i := 0;
          while argNode <> -1 do
          begin
            { A STRUCT IN THE VARIADIC TAIL TRAVELS BY VALUE on AAPCS32 --
              ceil(size/4) words of its OWN bytes, 8-byte aligned when the
              record is, and with NO indirect class however large it gets. It
              may SPLIT across the r0..r3 window into the stack part of this
              same block, which needs no code because the block is one ascending
              byte range and only the r0..r3 load divides it. Sized from
              ABIA32VaArgDesc, the same oracle cparser's __builtin_va_arg asks
              for what the slot holds -- two halves that answer separately drift.
              bug-a-c-the-variadic-struct-abi-is-still-a-pointer-on-aarch64-arm32-and-riscv32 }
            if Arm32RecByValue(procIdx, i, argNode) then
            begin
              ABIA32VaArgDesc(IRArgRecId[IRA[argNode]], 4, vaBytes, vaAlign, vaByVal);
              if (vaAlign > 4) and ((sz and 4) <> 0) then Inc(sz, 4);
              Inc(sz, ((vaBytes + 3) div 4) * 4);
              Inc(i);
              argNode := IRB[argNode];
              Continue;
            end;
            tk := Arm32CdeclArgKind(procIdx, i, argNode);
            if (tk = tyDouble) or (tk = tyExtended) or (tk = tyInt64) or (tk = tyUInt64) then
            begin
              if (sz and 4) <> 0 then Inc(sz, 4);   { 8-byte align }
              Inc(sz, 8);
            end
            else
              Inc(sz, 4);
            Inc(i);
            argNode := IRB[argNode];
          end;
          { blk keeps sp 8-byte aligned at the call, as AAPCS32 requires at a
            public interface, and is never smaller than the 16-byte register
            window the store loop below writes into unconditionally. }
          blk := ((sz + 7) div 8) * 8;
          if blk < 16 then blk := 16;
          { past 1020 a VFP value goes through core registers, since vstr's
            offset stops there; past 4095 every offset does (Arm32MemOff) }
          Arm32SpAdjust(True, blk);                 { sub sp, sp, #blk }
          { Pass 2: evaluate each arg and store its word(s) at the block offset. }
          argNode := IRB[node];
          nArgs := 0;
          j := 0;   { running block offset }
          if C32RecRet(procIdx) < 0 then
          begin
            IREmitNodeArm32(IRC[node]);             { r0 = the struct result's destination }
            EmitI32($E58D0000);                     { str r0, [sp]: argument word 0 }
            j := 4;
          end;
          while argNode <> -1 do
          begin
            { The by-value aggregate arm. It MUST reach the same alignment
              and size decisions pass 1 reached, or every later argument lands
              at the wrong block offset -- which is why both passes ask
              ABIA32VaArgDesc instead of each deciding. IRLowerCallArg already
              made the private temp, so r0 is its address; r1 carries one word
              at a time, and nothing else in this sequence holds it yet. }
            if Arm32RecByValue(procIdx, nArgs, argNode) then
            begin
              ABIA32VaArgDesc(IRArgRecId[IRA[argNode]], 4, vaBytes, vaAlign, vaByVal);
              if (vaAlign > 4) and ((j and 4) <> 0) then Inc(j, 4);
              IREmitNodeArm32(IRA[argNode]);        { r0 = record address }
              vaWords := (vaBytes + 3) div 4;
              for vaK := 0 to vaWords - 1 do
              begin
                Arm32MemOff($E5901000, (vaK * 4));       { ldr r1, [r0, #k*4] }
                Arm32MemOff($E58D1000, (j + vaK * 4));   { str r1, [sp, #j+k*4] }
              end;
              Inc(j, vaWords * 4);
              Inc(nArgs);
              argNode := IRB[argNode];
              Continue;
            end;
            tk := Arm32CdeclArgKind(procIdx, nArgs, argNode);
            if (tk = tyDouble) or (tk = tyExtended) then
            begin
              if (j and 4) <> 0 then Inc(j, 4);
              IREmitNodeArm32(IRA[argNode]);        { d0 = double }
              if j <= 1016 then
                EmitI32($ED8D0B00 or (j shr 2))     { vstr d0, [sp, #j] }
              else
              begin
                EmitI32($EC510B10);                 { vmov r0, r1, d0 }
                Arm32MemOff($E58D0000, j);            { str r0, [sp, #j] }
                Arm32MemOff($E58D1000, (j + 4));      { str r1, [sp, #j+4] }
              end;
              Inc(j, 8);
            end
            else if (tk = tyInt64) or (tk = tyUInt64) then
            begin
              if (j and 4) <> 0 then Inc(j, 4);
              EmitNode64Arm32(IRA[argNode]);        { r0=lo, r1=hi }
              Arm32MemOff($E58D0000, j);              { str r0, [sp, #j] }
              Arm32MemOff($E58D1000, (j + 4));        { str r1, [sp, #j+4] }
              Inc(j, 8);
            end
            else if tk = tySingle then
            begin
              IREmitNodeArm32(IRA[argNode]);        { d0 = double }
              EmitI32($EEB70BC0);                   { vcvt.f32.f64 s0, d0 }
              if j <= 1020 then
                EmitI32($ED8D0A00 or (j shr 2))     { vstr s0, [sp, #j] }
              else
              begin
                EmitI32($EE100A10);                 { vmov r0, s0 }
                Arm32MemOff($E58D0000, j);            { str r0, [sp, #j] }
              end;
              Inc(j, 4);
            end
            else
            begin
              IREmitNodeArm32(IRA[argNode]);        { r0 = arg }
              Arm32MemOff($E58D0000, j);              { str r0, [sp, #j] }
              Inc(j, 4);
            end;
            Inc(nArgs);
            argNode := IRB[argNode];
          end;
          { A variadic callee legitimately gets more arguments than it declares;
            under AAPCS32 base (armel soft-float) the tail is placed by exactly
            the same rules as a named argument, so nothing else changes. }
          if (nArgs < Procs[procIdx].ParamCount) or
             ((nArgs > Procs[procIdx].ParamCount) and not ProcVariadic[procIdx]) then
            Error('target arm32: call to ' + Procs[procIdx].Name + ' passes ' + AIntToStr(nArgs)
                  + ' arguments, but it takes ' + AIntToStr(Procs[procIdx].ParamCount));
          { Load r0..r3 from the block (one word each; padding words are
            harmless). BOUNDED AT FOUR: without the bound an over-16-byte block
            walked on into r4, a callee-SAVED register, and the old `sz > 16`
            refusal was the only thing keeping i under 4. }
          i := 0;
          while ((i * 4) < sz) and (i < 4) do
          begin
            EmitI32($E59D0000 or (i shl 12) or (i * 4)); { ldr r[i], [sp, #i*4] }
            Inc(i);
          end;
          { Raise sp by exactly the register window, so the stack arguments the
            block already holds at offsets 16.. become [sp+0].. at the call. }
          { AGGREGATE RESULT: the callee prologue takes the hidden destination
            from r12 (ip) whatever the convention, and this arm never set it --
            see the i386 twin. r12 is free: the argument words are already in
            r0..r3 and nothing else in this sequence uses ip.
            bug-c-a-c-function-s-calling-convention-depends-on-the-target

            NO FP-BANK QUESTION HERE, unlike the aarch64 twin, and for TWO
            independent reasons -- recorded because the aarch64 arm carried a
            ticket for nineteen days asking why its save covers the GP bank
            only, and the obvious next move is to ask the same of this one.
            (1) pxx marshals arm32 arguments as WORDS in r0..r3 under the base
            AAPCS, doubles included -- measured 2026-09-22, a double argument
            arrives via `ldr r0,[sp]`/`ldr r1,[sp,#4]` and a double RESULT
            comes back through `vmov d0, r0, r1`, so no argument is ever live
            in a d register across this window and `push {r0-r3}` covers all of
            them. (2) IRC[node] on an ABIRetViaHiddenDestProc call is set at
            exactly five sites in ir.inc and every one sets it to an IR_LEA
            over a COMPILER-ALLOCATED scratch sym -- never the user's
            destination expression, which is copied separately afterwards -- so
            the window can hold no call and no FP touch on any target. Reason
            (2) is target-independent; reason (1) is not.
            bug-a-aarch64-an-aggregate-result-s-destination-is-evaluated-with-the-fp-argument-bank-unsaved (rejected) }
          if ABIRetViaHiddenDestProc(procIdx) and (C32RecRet(procIdx) = 0) then
          begin
            EmitI32($E92D000F);                     { push {r0-r3} (args) }
            IREmitNodeArm32(IRC[node]);             { r0 = hidden destination }
            EmitI32($E1A0C000);                     { mov r12, r0 }
            EmitI32($E8BD000F);                     { pop {r0-r3} }
          end;
          EmitI32($E28DD010);                       { add sp, sp, #16 }
          if ProcExternal[procIdx] then
            EmitExternalCallArm32(RegisterExternal(procIdx), ABIRetViaHiddenDestProc(procIdx))
          else
            EmitCallProc(procIdx);   { bodied cdecl proc: no GOT slot }
          if blk > 16 then
            Arm32SpAdjust(False, blk - 16);         { add sp, sp, #blk-16 }
          if C32RecRet(procIdx) <> 0 then
          begin
            { the value of the call is the destination's address }
            if C32RecRet(procIdx) > 0 then                        { push r0..: the struct }
              EmitI32($E92D0000 or ((1 shl C32RecRet(procIdx)) - 1));
            IREmitNodeArm32(IRC[node]);
            if C32RecRet(procIdx) = 2 then
            begin
              EmitI32($E8BD0006);                   { pop  r1, r2 }
              EmitI32($E5801000);                   { str  r1, [r0]; stm needs alignment }
              EmitI32($E5802004);                   { str  r2, [r0, #4] }
            end
            else if C32RecRet(procIdx) = 4 then
            begin
              EmitI32($E8BD100E);                   { pop  r1, r2, r3, r12 }
              EmitI32($E5801000);                   { str  r1, [r0]; stm needs alignment }
              EmitI32($E5802004);                   { str  r2, [r0, #4] }
              EmitI32($E5803008);                   { str  r3, [r0, #8] }
              EmitI32($E580C00C);                   { str  r12, [r0, #12] }
            end
            else if C32RecRet(procIdx) > 0 then
            begin
              EmitI32($E8BD0002);                   { pop {r1} }
              Arm32CRetStore(procIdx);
            end;
            Exit;
          end;
          if Procs[procIdx].RetType = tySingle then
          begin
            EmitI32($EE000A10);                     { vmov s0, r0 }
            EmitI32($EEB70AC0);                     { vcvt.f64.f32 d0, s0 }
          end
          else if TypeIsFloat(Procs[procIdx].RetType) then
            EmitI32($EC410B10);                     { vmov d0, r0, r1 (double result) }
          Exit;
        end;

        { Aggregate result: push the caller's hidden destination first (deepest
          word) so arg evaluation can't disturb it; it is loaded into r12 (ip,
          a scratch reg) just before the call. }
        if ABIRetViaHiddenDestProc(procIdx) then
        begin
          IREmitNodeArm32(IRC[node]);   { r0 = hidden destination }
          EmitI32($E92D0001);           { push {r0} }
        end;

        { Word-based argument passing: each scalar arg is one machine word, an
          Int64/UInt64 by-value arg is two (lo then hi, lo at the lower word
          index). j counts total words. Words are pushed in index order so word
          k sits at [sp + (j-1-k)*4]; words 0..3 load into r0..r3, the rest stay
          on the stack for the callee. Mirrors the pasparser_*.inc spill loop. }
        argNode := IRB[node];
        nArgs := 0;
        j := 0;
        while argNode <> -1 do
        begin
          if (procIdx >= 0) and (nArgs < Procs[procIdx].ParamCount) and
             (Procs[procIdx].Params[nArgs].TypeKind = tyAnsiString) and
             ((IntToTypeKind(IRTk[argNode]) = tyChar) or
              TypeIsFrozenString(IntToTypeKind(IRTk[argNode]))) then
          begin
            EmitAnsiStringFromNodeArm32(IRA[argNode]);
            EmitI32($E92D0001); { push {r0} }
            Inc(j, 1);
          end
          else if (procIdx >= 0) and (nArgs < Procs[procIdx].ParamCount) and
                  ((Procs[procIdx].Params[nArgs].TypeKind = tyInt64) or
                   (Procs[procIdx].Params[nArgs].TypeKind = tyUInt64)) and
                  (not Procs[procIdx].Params[nArgs].IsRef) and
                  (not Procs[procIdx].Params[nArgs].IsArray) then
          begin
            { By-value Int64: pass the full 64 bits as two words (lo then hi).
              A by-ref/open-array Int64 param is just a pointer (falls through). }
            EmitNode64Arm32(IRA[argNode]);  { r0=lo, r1=hi }
            EmitI32($E92D0001); { push {r0} (lo = word j) }
            EmitI32($E92D0002); { push {r1} (hi = word j+1) }
            Inc(j, 2);
          end
          else if (procIdx >= 0) and (nArgs >= Procs[procIdx].ParamCount) and
                  (IntToTypeKind(IRTk[IRA[argNode]]) in [tyInt64, tyUInt64]) then
          begin
            { Variadic tail int64/uint64: two words lo:hi, matching the callee
              reg-save + __pxx_va_arg_cross32's 8-byte step (else the high word
              was dropped, shifting every later variadic arg). }
            EmitNode64Arm32(IRA[argNode]);  { r0=lo, r1=hi }
            EmitI32($E92D0001); EmitI32($E92D0002);
            Inc(j, 2);
          end
          else if (procIdx >= 0) and (nArgs >= Procs[procIdx].ParamCount) and
                  (IntToTypeKind(IRTk[IRA[argNode]]) = tyDouble) then
          begin
            { Variadic tail double: two words from d0. }
            IREmitNodeArm32(IRA[argNode]);  { d0 }
            EmitI32($EC510B10);             { vmov r0, r1, d0 }
            EmitI32($E92D0001); EmitI32($E92D0002);
            Inc(j, 2);
          end
          else if (procIdx >= 0) and (nArgs < Procs[procIdx].ParamCount) and
                  (nArgs < MAX_PROC_PARAMS) and
                  (Procs[procIdx].Params[nArgs].TypeKind = tyRecord) and
                  (not Procs[procIdx].Params[nArgs].IsRef) and
                  (not Procs[procIdx].Params[nArgs].IsArray) and
                  (RecSize(ProcParamRecId[procIdx * MAX_PROC_PARAMS + nArgs]) > 4) and
                  (RecSize(ProcParamRecId[procIdx * MAX_PROC_PARAMS + nArgs]) <= 8) then
          begin
            { By-value record over 4 bytes (up to 8): pass both words, mirroring
              Int64 above. IREmitNodeArm32 already yields r0:r1 for a 5-8 byte
              record value (IR_LOAD_SYM was widened to match); without this
              branch the record fell to the generic 1-word case below and
              silently dropped its high word for every plain-value record over
              4 bytes (bug-arm32-record-byvalue-over-4-bytes-abi-gap). }
            IREmitNodeArm32(IRA[argNode]);  { r0=lo, r1=hi }
            EmitI32($E92D0001); { push {r0} (lo = word j) }
            EmitI32($E92D0002); { push {r1} (hi = word j+1) }
            Inc(j, 2);
          end
          else if (procIdx >= 0) and (nArgs < Procs[procIdx].ParamCount) and
                  TypeIsFloat(Procs[procIdx].Params[nArgs].TypeKind) and
                  (not Procs[procIdx].Params[nArgs].IsRef) and
                  (not Procs[procIdx].Params[nArgs].IsArray) then
          begin
            { By-value float param: evaluate the arg into d0 (widen an int arg),
              then move d0 -> r0:r1 and push as words. A Double is two words; a
              Single narrows to s0 -> r0, one word. See feature-cross-float-returns. }
            IREmitNodeArm32(IRA[argNode]);
            if not TypeIsFloat(IntToTypeKind(IRTk[IRA[argNode]])) then
              EmitIntToD0Arm32Tk(IntToTypeKind(IRTk[IRA[argNode]]));
            if Procs[procIdx].Params[nArgs].TypeKind = tySingle then
            begin
              EmitI32($EEB70BC0);  { vcvt.f32.f64 s0, d0 }
              EmitI32($EE100A10);  { vmov r0, s0 }
              EmitI32($E92D0001);  { push {r0} (word j) }
              Inc(j, 1);
            end
            else
            begin
              EmitI32($EC510B10);  { vmov r0, r1, d0 (r0=lo, r1=hi) }
              EmitI32($E92D0001);  { push {r0} (lo = word j) }
              EmitI32($E92D0002);  { push {r1} (hi = word j+1) }
              Inc(j, 2);
            end;
          end
          else
          begin
            IREmitNodeArm32(IRA[argNode]);
            EmitI32($E92D0001); { push {r0} }
            Inc(j, 1);
          end;
          Inc(nArgs);
          argNode := IRB[argNode];
        end;
        { Variadic callee: more args than declared params is legitimate (AAPCS
          passes them like named args; the arg-word count `j` already reflects
          the actual args pushed, so the register/stack marshalling below is
          correct). Only strict equality blocked it. }
        if (nArgs <> Procs[procIdx].ParamCount) and not ProcVariadic[procIdx] then
          Error('target arm32: call argument count mismatch: ' + Procs[procIdx].Name);

        { Variadic stack tail (words 4..j-1) was pushed in index order, so it lands
          REVERSED in memory (word j-1 lowest = [fp+8], word 4 highest). The callee
          reads variadic args with a FORWARD va_arg walk from [fp+8], so reverse the
          (j-4) low words in place. The four register words (high offsets) and any
          hidden-dest word (at [sp+j*4]) are untouched. A variadic fn's named params
          are the register words, so only the variadic tail is reordered. }
        if ProcVariadic[procIdx] and (j > 5) then
        begin
          vaRevM := j - 4;
          for vaRevP := 0 to (vaRevM div 2) - 1 do
          begin
            vaRevO1 := vaRevP * 4;
            vaRevO2 := (vaRevM - 1 - vaRevP) * 4;
            EmitI32($E59D9000 or vaRevO1);   { ldr r9,  [sp, #o1] }
            EmitI32($E59DC000 or vaRevO2);   { ldr r12, [sp, #o2] }
            EmitI32($E58DC000 or vaRevO1);   { str r12, [sp, #o1] }
            EmitI32($E58D9000 or vaRevO2);   { str r9,  [sp, #o2] }
          end;
        end;

        for i := 0 to j - 1 do
          if i < 4 then
            EmitI32($E59D0000 or (i shl 12) or ((j - 1 - i) * 4)); { ldr r[i], [sp, #off] }

        if ABIRetViaHiddenDestProc(procIdx) then
        begin
          { Hidden dest is the deepest word, at [sp + j*4]; load it into r12.
            The callee prologue stashes r12 (EmitAggregateDestStash) and returns
            the dest pointer in r0. The ldr immediate offset is 12-bit. }
          if j * 4 >= 4096 then
            Error('target arm32: too many aggregate-call argument words');
          EmitI32($E59DC000 or (j * 4));  { ldr r12, [sp, #j*4] (hidden dest) }
          if j <= 4 then
          begin
            { All args fit in r0-r3: drop the arg words + dest before the call. }
            EmitLoadImmArm32(9, (j + 1) * 4);
            EmitI32($E08DD009);           { add sp, sp, r9 (drop args + dest) }
            EmitCallProc(procIdx);
          end
          else
          begin
            { j>4: words 0-3 are in r0-r3, words 4..j-1 are stack arguments the
              callee reads at [fp + 8 + (pnWords-1-k)*4]. Keep them on the stack
              across the call (sp still points at word j-1), then drop args+dest.
              The hidden dest sits at [sp + j*4], above word 0, so the callee's
              stack-param reads never touch it. Mirrors the non-aggregate j>4
              path below. }
            EmitCallProc(procIdx);
            EmitLoadImmArm32(9, (j + 1) * 4);
            EmitI32($E08DD009);           { add sp, sp, r9 (drop args + dest) }
          end;
        end
        else
        begin
          if (j > 0) and (j <= 4) then
          begin
            EmitLoadImmArm32(9, j * 4);
            EmitI32($E08DD009); { add sp, sp, r9 (no stack words; drop all) }
          end;

          EmitCallProc(procIdx);
          if j > 4 then
          begin
            EmitLoadImmArm32(9, j * 4);
            EmitI32($E08DD009); { add sp, sp, r9 (drop all pushed words) }
          end;
          Arm32FloatResult(procIdx);
        end;
      end;

    IR_CALL_IND:
      begin
        procIdx := Integer(IRIVal[node]);                 { signature proc index }
        if CProcUsesCAbi(procIdx) then
        begin
          { armel (cdecl) indirect call through a `cdecl` proc-type value — a
            dlsym'd C function. PASCAL-mode only: the C frontend marks every C
            fnptr signature ProcCdecl, but a pxx-COMPILED callee reached through
            one uses pxx's internal convention — C-mode indirect calls keep the
            internal path, or lua's dispatch and sqlite's VFS miscompile
            (tstate caught exactly that at b362). Mirrors the external-direct marshalling: build a
            contiguous AAPCS argument block in a 16-byte stack temp (4 bytes for
            int/single/pointer, 8-byte-aligned 8 bytes for double/Int64), load
            words 0..3 into r0..r3. The callee is a runtime value: pushed below
            the block, popped into r12, blx r12. A variadic tail is classified
            by the arg's own IR type (floats promoted to double). Injected
            method-pointer Self is not supported here (C fnptrs have none).
            (feature-cdecl-indirect-cross-targets; x86-64 shape c461fce.) }
          if Integer(IRC[node]) > 0 then
            Error('target arm32: cdecl method pointer not supported');
          { Pass 1: size the AAPCS block, exactly as the direct arm does and
            through the SAME classifier -- this arm used to carry its own copy of
            the tail rules, which differed (a variadic Int64 was one word here and
            two there). One function, both arms.
            The callee address rides in an 8-byte slot ABOVE the block rather than
            in a `push`/`pop` pair, because sp has to be the stack-argument
            pointer at the `blx` and still be 8-byte aligned; a bare pushed word
            is 4 and breaks both. bug-a-arm32-cdecl-has-no-aapcs-stack-argument-area }
          sz := 0;
          if (C32RecRet(procIdx) <> 0) and (IRCallDest[node] < 0) then
            Error('compiler error: an arm32 call through a pointer returns a struct without a destination');
          if C32RecRet(procIdx) < 0 then sz := 4;   { a C struct result's pointer }
          argNode := IRB[node];
          i := 0;
          while argNode <> -1 do
          begin
            { A STRUCT IN THE VARIADIC TAIL TRAVELS BY VALUE on AAPCS32 --
              ceil(size/4) words of its OWN bytes, 8-byte aligned when the
              record is, and with NO indirect class however large it gets. It
              may SPLIT across the r0..r3 window into the stack part of this
              same block, which needs no code because the block is one ascending
              byte range and only the r0..r3 load divides it. Sized from
              ABIA32VaArgDesc, the same oracle cparser's __builtin_va_arg asks
              for what the slot holds -- two halves that answer separately drift.
              bug-a-c-the-variadic-struct-abi-is-still-a-pointer-on-aarch64-arm32-and-riscv32 }
            if Arm32RecByValue(procIdx, i, argNode) then
            begin
              ABIA32VaArgDesc(IRArgRecId[IRA[argNode]], 4, vaBytes, vaAlign, vaByVal);
              if (vaAlign > 4) and ((sz and 4) <> 0) then Inc(sz, 4);
              Inc(sz, ((vaBytes + 3) div 4) * 4);
              Inc(i);
              argNode := IRB[argNode];
              Continue;
            end;
            tk := Arm32CdeclArgKind(procIdx, i, argNode);
            if (tk = tyDouble) or (tk = tyExtended) or (tk = tyInt64) or (tk = tyUInt64) then
            begin
              if (sz and 4) <> 0 then Inc(sz, 4);
              Inc(sz, 8);
            end
            else
              Inc(sz, 4);
            Inc(i);
            argNode := IRB[argNode];
          end;
          blk := ((sz + 7) div 8) * 8;
          if blk < 16 then blk := 16;
          IREmitNodeArm32(IRA[node]);               { r0 = callee address }
          Arm32SpAdjust(True, blk + 8);             { sub sp, sp, #blk+8 }
          Arm32MemOff($E58D0000, blk);                { str r0, [sp, #blk] (callee) }
          { AN AGGREGATE RESULT NEEDS ITS HIDDEN DESTINATION, and this arm never
            set one up: r12 held whatever was already there and the callee's
            EmitAggregateDestStash prologue stored through it -- a SEGFAULT on
            any struct returned through a C function pointer, at ONE byte, not
            at some size boundary. x86-64's cdecl arm has carried the same thing
            since quickjs's JSValue and riscv32 handles IRCallDest above the
            cdecl branch entirely; arm32 and aarch64 were the two that never got
            the sibling.
            bug-a-the-cdecl-indirect-call-arm-never-sets-up-the-hidden-aggregate-result-register-on-aarch64-and-arm32

            IT COSTS NO STACK. The callee already rides in an EIGHT-byte slot
            above the block -- eight for the alignment the `blx` needs, four
            actually used -- so the destination goes in the pad at [sp, #blk+4]
            and every drop below is arithmetically unchanged.

            Evaluated AFTER the callee store because it returns in r0 as well;
            reading it off the frame pointer after sp has moved is what the
            argument emission below already does. }
          if IRCallDest[node] >= 0 then
          begin
            IREmitNodeArm32(IRCallDest[node]);      { r0 = hidden destination }
            Arm32MemOff($E58D0000, (blk + 4));        { str r0, [sp, #blk+4] (dest, in the pad) }
            if C32RecRet(procIdx) < 0 then
              EmitI32($E58D0000);                   { str r0, [sp]: argument word 0 }
          end;
          argNode := IRB[node];
          nArgs := 0;
          j := 0;   { running block offset }
          if C32RecRet(procIdx) < 0 then j := 4;    { the destination, stored above }
          while argNode <> -1 do
          begin
            { The by-value aggregate arm. It MUST reach the same alignment
              and size decisions pass 1 reached, or every later argument lands
              at the wrong block offset -- which is why both passes ask
              ABIA32VaArgDesc instead of each deciding. IRLowerCallArg already
              made the private temp, so r0 is its address; r1 carries one word
              at a time, and nothing else in this sequence holds it yet. }
            if Arm32RecByValue(procIdx, nArgs, argNode) then
            begin
              ABIA32VaArgDesc(IRArgRecId[IRA[argNode]], 4, vaBytes, vaAlign, vaByVal);
              if (vaAlign > 4) and ((j and 4) <> 0) then Inc(j, 4);
              IREmitNodeArm32(IRA[argNode]);        { r0 = record address }
              vaWords := (vaBytes + 3) div 4;
              for vaK := 0 to vaWords - 1 do
              begin
                Arm32MemOff($E5901000, (vaK * 4));       { ldr r1, [r0, #k*4] }
                Arm32MemOff($E58D1000, (j + vaK * 4));   { str r1, [sp, #j+k*4] }
              end;
              Inc(j, vaWords * 4);
              Inc(nArgs);
              argNode := IRB[argNode];
              Continue;
            end;
            tk := Arm32CdeclArgKind(procIdx, nArgs, argNode);
            if (tk = tyDouble) or (tk = tyExtended) then
            begin
              if (j and 4) <> 0 then Inc(j, 4);
              IREmitNodeArm32(IRA[argNode]);        { d0 = double }
              if j <= 1016 then
                EmitI32($ED8D0B00 or (j shr 2))     { vstr d0, [sp, #j] }
              else
              begin
                EmitI32($EC510B10);                 { vmov r0, r1, d0 }
                Arm32MemOff($E58D0000, j);            { str r0, [sp, #j] }
                Arm32MemOff($E58D1000, (j + 4));      { str r1, [sp, #j+4] }
              end;
              Inc(j, 8);
            end
            else if (tk = tyInt64) or (tk = tyUInt64) then
            begin
              if (j and 4) <> 0 then Inc(j, 4);
              EmitNode64Arm32(IRA[argNode]);        { r0=lo, r1=hi }
              Arm32MemOff($E58D0000, j);              { str r0, [sp, #j] }
              Arm32MemOff($E58D1000, (j + 4));        { str r1, [sp, #j+4] }
              Inc(j, 8);
            end
            else if tk = tySingle then
            begin
              IREmitNodeArm32(IRA[argNode]);        { d0 = double }
              EmitI32($EEB70BC0);                   { vcvt.f32.f64 s0, d0 }
              if j <= 1020 then
                EmitI32($ED8D0A00 or (j shr 2))     { vstr s0, [sp, #j] }
              else
              begin
                EmitI32($EE100A10);                 { vmov r0, s0 }
                Arm32MemOff($E58D0000, j);            { str r0, [sp, #j] }
              end;
              Inc(j, 4);
            end
            else
            begin
              IREmitNodeArm32(IRA[argNode]);        { r0 = arg }
              Arm32MemOff($E58D0000, j);              { str r0, [sp, #j] }
              Inc(j, 4);
            end;
            Inc(nArgs);
            argNode := IRB[argNode];
          end;
          { Bounded at four: past r3 the next `ldr r[i]` would write r4, which is
            callee-SAVED, and the old block-size refusal was the only thing that
            kept i under 4. }
          i := 0;
          while ((i * 4) < j) and (i < 4) do
          begin
            EmitI32($E59D0000 or (i shl 12) or (i * 4)); { ldr r[i], [sp, #i*4] }
            Inc(i);
          end;
          { WITH A HIDDEN DESTINATION THE CALLEE MOVES OFF r12, because r12 is
            where pxx's internal convention puts the destination and the
            pxx-compiled callee reads it there. r9 is the register the INTERNAL
            indirect arm below already uses for a callee, so this borrows an
            existing convention rather than inventing a third one. Without a
            destination the sequence is byte-identical to what it always was --
            the green path does not move. }
          if (IRCallDest[node] >= 0) and (C32RecRet(procIdx) = 0) then
          begin
            Arm32MemOff($E59D9000, blk);              { ldr r9,  [sp, #blk]   (callee) }
            Arm32MemOff($E59DC000, (blk + 4));        { ldr r12, [sp, #blk+4] (hidden dest) }
            EmitI32($E28DD010);                     { add sp, sp, #16 -> stack args }
            EmitI32($E12FFF39);                     { blx r9 }
          end
          else
          begin
            Arm32MemOff($E59DC000, blk);              { ldr r12, [sp, #blk] (callee) }
            EmitI32($E28DD010);                     { add sp, sp, #16 -> stack args }
            EmitI32($E12FFF3C);                     { blx r12 }
          end;
          if C32RecRet(procIdx) > 1 then
          begin
            Arm32MemOff($E59DC000, blk + 4 - 16);   { ldr r12, [sp, #blk-12]: the destination }
            EmitI32($E88C0000 or ((1 shl C32RecRet(procIdx)) - 1));   { stm r12, r0.. }
            EmitI32($E1A0000C);                     { mov r0, r12 }
          end
          else if C32RecRet(procIdx) <> 0 then
          begin
            EmitI32($E1A01000);                     { mov r1, r0 }
            Arm32MemOff($E59D0000, blk + 4 - 16);   { ldr r0, [sp, #blk-12]: the destination }
            if C32RecRet(procIdx) > 0 then Arm32CRetStore(procIdx);
          end;
          Arm32SpAdjust(False, blk + 8 - 16);       { add sp, sp, #blk-8 (drop block) }
          if Procs[procIdx].RetType = tySingle then
          begin
            EmitI32($EE000A10);                     { vmov s0, r0 }
            EmitI32($EEB70AC0);                     { vcvt.f64.f32 d0, s0 }
          end
          else if TypeIsFloat(Procs[procIdx].RetType) then
            EmitI32($EC410B10);                     { vmov d0, r0, r1 (double result) }
          Exit;
        end;
        { Indirect call through a proc-typed value. Word-based args (<=4 words,
          one per scalar/pointer arg). Push the callee first (deepest), push args,
          load r0..r3 from the arg slots, load the callee into r9, drop the whole
          block, then `blx r9`. (Int64-by-value / managed args via a proc pointer
          are not handled in v1.) An aggregate / frozen-string result pushes its
          hidden caller-destination deeper still (below the callee) and loads it
          into r12 just before the call, like the direct-call path. }
        if IRCallDest[node] >= 0 then
        begin
          IREmitNodeArm32(IRCallDest[node]);         { r0 = hidden destination }
          EmitI32($E92D0001);                        { push {r0} (dest, deepest) }
        end;
        IREmitNodeArm32(IRA[node]);                  { r0 = callee address }
        EmitI32($E92D0001);                          { push {r0} (callee) }
        argNode := IRB[node];
        j := 0;
        nArgs := -Integer(IRC[node]);   { PARAM index; -1 = a method pointer's Self }
        while argNode <> -1 do
        begin
          { The class decision is Arg32Class, shared with the direct and virtual
            paths. This ladder used to hand-roll its own Int64/Double tests — two
            of the five classes — so every class it did not name silently became
            one word: a by-value RECORD of 5..8 bytes lost its second word, and a
            Single was pushed as whatever r0 held. Naming the classifier is what
            makes an unhandled class impossible rather than quiet.
            bug-a-an-8-byte-by-value-record-loses-its-second-word-through-virtual-and-indirect-calls-on-every-32-bit-backend }
          argCls := Arg32Class(procIdx, nArgs, IntToTypeKind(IRTk[IRA[argNode]]));
          { arm32 passes a by-value SET by ADDRESS on every path — see the virtual
            ladder's note. The helper decides the class; the backend keeps its ABI. }
          if argCls = A32_SET then argCls := A32_WORD;
          if argCls = A32_RECORD then
          begin
            { The record's VALUE in r0:r1, pushed lo then hi — the Int64 emission
              below, and what arm32's direct and virtual paths both do. }
            IREmitNodeArm32(IRA[argNode]);             { r0=lo, r1=hi }
            EmitI32($E92D0001);                        { push {r0} (lo) }
            EmitI32($E92D0002);                        { push {r1} (hi) }
          end
          else if argCls = A32_PAIR64 then
          begin
            { 64-bit by-value param = two words (lo then hi), as the direct call
              does — sqlite's VFS xRead/xWrite take an sqlite_int64 offset; pushing
              it as one word shifts every following arg word in the callee. }
            EmitNode64Arm32(IRA[argNode]);             { r0=lo, r1=hi }
            EmitI32($E92D0001);                        { push {r0} (lo) }
            EmitI32($E92D0002);                        { push {r1} (hi) }
          end
          else if argCls = A32_DOUBLE then
          begin
            IREmitNodeArm32(IRA[argNode]);             { d0 }
            if not TypeIsFloat(IntToTypeKind(IRTk[IRA[argNode]])) then EmitIntToD0Arm32Tk(IntToTypeKind(IRTk[IRA[argNode]]));
            EmitI32($EC510B10);                        { vmov r0, r1, d0 }
            EmitI32($E92D0001); EmitI32($E92D0002);    { push lo, hi }
          end
          else if argCls = A32_SINGLE then
          begin
            IREmitNodeArm32(IRA[argNode]);             { d0 }
            if not TypeIsFloat(IntToTypeKind(IRTk[IRA[argNode]])) then
              EmitIntToD0Arm32Tk(IntToTypeKind(IRTk[IRA[argNode]]));
            EmitI32($EEB70BC0);                        { vcvt.f32.f64 s0, d0 }
            EmitI32($EE100A10);                        { vmov r0, s0 }
            EmitI32($E92D0001);                        { push {r0} }
          end
          else
          begin
            IREmitNodeArm32(IRA[argNode]);
            EmitI32($E92D0001);                        { push {r0} }
          end;
          Inc(j, Arg32Words(argCls, procIdx, nArgs));
          Inc(nArgs);
          argNode := IRB[argNode];
        end;
        { Block words above the args: callee at [sp+j*4], hidden dest (when
          present) one word deeper at [sp+(j+1)*4]. }
        if IRCallDest[node] >= 0 then nBlock := j + 2 else nBlock := j + 1;
        if (j + 1) * 4 >= 4096 then
          Error('target arm32: too many indirect-call argument words');
        if j <= 4 then
        begin
          for i := 0 to j - 1 do
            EmitI32($E59D0000 or (i shl 12) or ((j - 1 - i) * 4)); { ldr r[i], [sp, #off] }
          EmitI32($E59D9000 or (j * 4));             { ldr r9, [sp, #j*4] (callee) }
          if IRCallDest[node] >= 0 then
            EmitI32($E59DC000 or ((j + 1) * 4));     { ldr r12, [sp, #(j+1)*4] (hidden dest) }
          EmitLoadImmArm32(8, nBlock * 4);
          EmitI32($E08DD008);                        { add sp, sp, r8 (drop args + callee [+ dest]) }
          EmitI32($E12FFF39);                        { blx r9 }
        end
        else
        begin
          { j>4: words 0-3 -> r0-r3, words 4..j-1 stay on the stack across the
            call (the callee reads them at [fp+8+(pnWords-1-k)*4], same reversed
            layout as the direct/virtual j>4 paths). Callee pointer sits above the
            arg block at [sp+j*4]; drop args+callee after the call returns. }
          for i := 0 to 3 do
            EmitI32($E59D0000 or (i shl 12) or ((j - 1 - i) * 4)); { ldr r[i], [sp, #off] }
          EmitI32($E59D9000 or (j * 4));             { ldr r9, [sp, #j*4] (callee) }
          if IRCallDest[node] >= 0 then
            EmitI32($E59DC000 or ((j + 1) * 4));     { ldr r12, [sp, #(j+1)*4] (hidden dest) }
          EmitI32($E12FFF39);                        { blx r9 }
          EmitLoadImmArm32(8, nBlock * 4);
          EmitI32($E08DD008);                        { add sp, sp, r8 (drop args + callee [+ dest]) }
        end;
        if procIdx >= 0 then Arm32FloatResult(procIdx);
      end;

    IR_VIRTUAL_CALL:
      begin
        { VMT dispatch. IRA=first arg, IRB=last arg, IRC=proc idx, IRIVal=slot.
          Word-push args (Self = param 0, deepest), load r0..r3, drop the block,
          load the VMT pointer from [Self], call through [VMT + slot*8]. The data
          blob keeps 8-byte slots; the 32-bit address is in the low word. An
          aggregate / frozen-string result pushes its hidden caller-destination
          below the args and loads it into r12 just before the dispatch. }
        procIdx := IRC[node];
        j := Integer(IRIVal[node]);                  { VMT slot }
        if IRCallDest[node] >= 0 then
        begin
          IREmitNodeArm32(IRCallDest[node]);         { r0 = hidden destination }
          EmitI32($E92D0001);                        { push {r0} (dest, deepest) }
        end;
        argNode := IRA[node];
        nArgs := 0;                                  { PARAM index }
        wid := 0;                                    { total arg WORDS — NOT `j`,
                                                       which holds the VMT slot }
        while argNode <> -1 do
        begin
          { A by-value 64-bit param is TWO words, lo then hi — exactly what the
            direct and indirect call paths above already do. This loop used to
            push one word per arg unconditionally, so the high half of an Int64
            argument was simply dropped and the callee read garbage for it.
            Invisible unless the RESULT was also 64-bit: with an Integer result
            the garbage high half was truncated away on the way back, which is
            why the bug needed BOTH halves to be 64-bit before anything showed
            (bug-a-virtual-method-int64-in-and-out-32bit). It reached
            TStream.Position, whose Seek is virtual with exactly this signature.

            Params[0] is Self, and nArgs counts from there, matching the direct
            path's indexing. The ladder is deliberately a mirror of the direct
            path's. The class decision is now Arg32Class in symtab.inc, shared
            with the direct and indirect paths and with i386/riscv32 — the
            duplicated ladders are what let these drift
            (feature-a-unify-32bit-call-argument-marshalling). Only the emission
            below is arm32-specific. }
          argCls := Arg32Class(procIdx, nArgs, IntToTypeKind(IRTk[IRA[argNode]]));
          { arm32 passes a by-value SET by ADDRESS on every path, caller and
            callee agreeing, which is why it was the one backend the virtual-set
            bug did not hit. Keep that convention rather than adopting i386's
            inline 8-word copy: the shared helper decides the CLASS, each backend
            still owns its ABI. }
          if argCls = A32_SET then argCls := A32_WORD;
          if argCls = A32_RECORD then
          begin
            { By-value record of 5..8 bytes: the VALUE in r0:r1, pushed lo then
              hi -- the Int64 emission below, and exactly what arm32's DIRECT
              path already does (IREmitNodeArm32 yields the pair for one; see
              bug-arm32-record-byvalue-over-4-bytes-abi-gap, which fixed the
              direct path alone). This is NOT the set arm's convention: arm32
              passes a by-value SET by address on every path, which is why the
              set bug missed this backend and this one did not.
              bug-a-an-8-byte-by-value-record-loses-its-second-word-through-virtual-and-indirect-calls-on-every-32-bit-backend }
            IREmitNodeArm32(IRA[argNode]);             { r0=lo, r1=hi }
            EmitI32($E92D0001);                        { push {r0} (lo) }
            EmitI32($E92D0002);                        { push {r1} (hi) }
          end
          else if argCls = A32_PAIR64 then
          begin
            EmitNode64Arm32(IRA[argNode]);             { r0=lo, r1=hi }
            EmitI32($E92D0001);                        { push {r0} (lo) }
            EmitI32($E92D0002);                        { push {r1} (hi) }
          end
          else if argCls = A32_DOUBLE then
          begin
            IREmitNodeArm32(IRA[argNode]);             { d0 }
            if not TypeIsFloat(IntToTypeKind(IRTk[IRA[argNode]])) then
              EmitIntToD0Arm32Tk(IntToTypeKind(IRTk[IRA[argNode]]));
            EmitI32($EC510B10);                        { vmov r0, r1, d0 }
            EmitI32($E92D0001); EmitI32($E92D0002);    { push lo, hi }
          end
          else if argCls = A32_SINGLE then
          begin
            { The virtual path had no Single case: the value sits in d0 as a
              DOUBLE and was pushed as one word of whatever r0 held, so
              `o.VSgl(1, 6.0, 9)` gave 109 instead of 169. Narrow to single
              first — the same thing the direct path does. }
            IREmitNodeArm32(IRA[argNode]);             { d0 }
            if not TypeIsFloat(IntToTypeKind(IRTk[IRA[argNode]])) then
              EmitIntToD0Arm32Tk(IntToTypeKind(IRTk[IRA[argNode]]));
            EmitI32($EEB70BC0);                        { vcvt.f32.f64 s0, d0 }
            EmitI32($EE100A10);                        { vmov r0, s0 }
            EmitI32($E92D0001);                        { push {r0} }
          end
          else
          begin
            IREmitNodeArm32(IRA[argNode]);
            EmitI32($E92D0001);                        { push {r0} }
          end;
          Inc(wid, Arg32Words(argCls, procIdx, nArgs));
          Inc(nArgs);
          argNode := IRB[argNode];
        end;
        nArgs := wid;                                { the code below counts WORDS }
        if IRCallDest[node] >= 0 then nBlock := nArgs + 1 else nBlock := nArgs;
        if nArgs * 4 >= 4096 then
          Error('target arm32: too many virtual-call argument words');
        if nArgs <= 4 then
        begin
          for i := 0 to nArgs - 1 do
            EmitI32($E59D0000 or (i shl 12) or ((nArgs - 1 - i) * 4)); { ldr r[i], [sp, #off] }
          if IRCallDest[node] >= 0 then
            EmitI32($E59DC000 or (nArgs * 4));       { ldr r12, [sp, #nArgs*4] (hidden dest) }
          EmitLoadImmArm32(8, nBlock * 4);
          EmitI32($E08DD008);                        { add sp, sp, r8 (drop pushed words) }
          EmitI32($E5909000);                        { ldr r9, [r0] (VMT ptr) }
          EmitI32($E5999000 or (j * 8));             { ldr r9, [r9, #slot*8] }
          EmitI32($E12FFF39);                        { blx r9 }
        end
        else
        begin
          { nArgs > 4: words 0-3 go to r0-r3, words 4..nArgs-1 stay on the
            stack across the call — the callee reads them at
            [fp + 8 + (pnWords-1-k)*4], exactly like the direct-call j>4 path
            above. Drop the whole block after the call returns. }
          for i := 0 to 3 do
            EmitI32($E59D0000 or (i shl 12) or ((nArgs - 1 - i) * 4)); { ldr r[i], [sp, #off] }
          if IRCallDest[node] >= 0 then
            EmitI32($E59DC000 or (nArgs * 4));       { ldr r12, [sp, #nArgs*4] (hidden dest) }
          EmitI32($E5909000);                        { ldr r9, [r0] (VMT ptr) }
          EmitI32($E5999000 or (j * 8));             { ldr r9, [r9, #slot*8] }
          EmitI32($E12FFF39);                        { blx r9 }
          EmitLoadImmArm32(8, nBlock * 4);
          EmitI32($E08DD008);                        { add sp, sp, r8 (drop args [+ dest]) }
        end;
        if procIdx >= 0 then Arm32FloatResult(procIdx);
      end;

    IR_COSWITCH:
      begin
        { __pxxcoswitch(pfrom, pto): pfrom -> r0, pto -> r1, bl CoSwitch. }
        argNode := IRA[node];                        { IR_ARG pfrom }
        IREmitNodeArm32(IRA[argNode]);               { r0 = pfrom }
        EmitI32($E52D0004);                          { push {r0} (str r0,[sp,#-4]!) }
        argNode := IRB[argNode];                     { IR_ARG pto }
        IREmitNodeArm32(IRA[argNode]);               { r0 = pto }
        EmitI32($E1A01000);                          { mov r1, r0 (pto) }
        EmitI32($E49D0004);                          { pop {r0} (ldr r0,[sp],#4) }
        IREmitCodeCall(CoSwitchAddr);                                                { bl CoSwitch }
      end;

    IR_SET_SIGNAL:
      begin
        { SetSignalHandler(sig, handler): r0 = sig, r1 = handler -> sethook stub. }
        if NoSignals then
          Error('SetSignalHandler requires the signal runtime (built without it: --no-signals)');
        IREmitNodeArm32(IRB[node]);                  { r0 = handler address }
        EmitI32($E92D0001);                          { push {r0} }
        IREmitNodeArm32(IRA[node]);                  { r0 = signal number }
        EmitI32($E8BD0002);                          { pop {r1}   (handler) }
        IREmitCodeCall(SigSetHookAddr);                                               { bl sethook }
      end;

    IR_LABELADDR:
      begin
        { &&label -> r0 = the label's runtime address, PC-relative and with no
          relocation, so it works in an executable and in an object alike.
          ARM has no single instruction that reaches an arbitrary PC-relative
          address -- `add rd, pc, #imm' takes only an 8-bit rotated immediate --
          so the delta rides in a literal and is added to PC:

            A+0   ldr r0, [pc, #0]     ; PC reads A+8, which is the literal
            A+4   b   .+8              ; jump over it, to A+12
            A+8   .word delta          ; patched: target - (A+20)
            A+12  add r0, pc, r0       ; PC reads A+20, so r0 = target

          The two +8s are ARM's pipeline offset and they are NOT the same one:
          the load's is what makes [pc,#0] name A+8, the add's is what the
          delta is measured from. }
        EmitI32($E59F0000);                          { ldr r0, [pc, #0] }
        EmitI32($EA000000);                          { b .+8 }
        if LabelAddrFixCount >= MAX_IR then Error('label address fixup overflow');
        LabelAddrFixPos[LabelAddrFixCount] := CodeLen;
        LabelAddrFixTarget[LabelAddrFixCount] := IRA[node];
        Inc(LabelAddrFixCount);
        EmitI32(0);                                  { delta (patched below) }
        EmitI32($E08F0000);                          { add r0, pc, r0 }
      end;

    IR_PROCADDR:
      begin
        { @proc -> r0 = absolute code address, via a PC-relative load of a 4-byte
          literal patched at finalize. }
        if ProcExternal[IRA[node]] then
        begin
          EmitExternalProcAddr(IRA[node]);           { r0 = resolved external fn ptr (GOT) }
          Exit;
        end;
        EmitI32($E59F0000);                          { ldr r0, [pc] (literal below) }
        EmitI32($EA000000);                          { b .+8 (skip the 4-byte literal) }
        if ProcAddrFixCount >= MAX_CALLFIX then Error('proc addr fixup overflow');
        ProcAddrFix[ProcAddrFixCount].CodePos := CodeLen;
        ProcAddrFix[ProcAddrFixCount].ProcIdx := IRA[node];
        Inc(ProcAddrFixCount);
        EmitI32(0);                                  { 4-byte literal (patched) }
      end;

    IR_FIELD:
      begin
        IREmitNodeArm32(IRA[node]); { base address -> r0 }
        if Integer(IRIVal[node]) <> 0 then
        begin
          EmitLoadImmArm32(1, Integer(IRIVal[node]));
          EmitI32($E0800001);       { add r0, r0, r1 }
        end;
      end;

    IR_INDEX:
      begin
        left := IRA[node];
        right := IRB[node];
        lo := IRC[node];
        elemSize := Integer(IRIVal[node]);
        IREmitNodeArm32(left);      { base address -> r0 }
        if (InLValueWrite and (IRKind[left] = IR_LEA) and
            Syms[IRA[left]].IsArray and (Syms[IRA[left]].ArrLen = -1)) then
        begin
          { Indexing INTO a dynamic-array symbol during a write (`g[i] := x`,
            or the base level of a nested SetLength(a[i], n)): the write-mode
            IR_LEA branch above (added for a SetLength target that IS the
            array symbol itself) leaves r0 one deref short of the data
            pointer -- correct for THAT caller, but indexing always needs to
            read the array's own handle to use as a base; the real write
            happens at the computed element address further down, not to the
            array's handle slot. Deref once more to reach it -- no COW, which
            is now the rule on EVERY backend rather than this one lagging.
            This comment used to say x86-64 reached the same data pointer via a
            COW-aware PXXDynArrayUnique call; that stopped being true when
            decide-dynamic-array-value-vs-reference-semantics settled dynamic
            arrays as REFERENCE types and the clone was deleted at every depth
            (bug-a-x86-64-dynarray-assignment-copies-instead-of-aliasing). The
            emitter and its runtime half are gone; a bare deref is the whole
            story here and on x86-64 alike. SetLength still detaches. }
          EmitI32($E5900000);  { ldr r0, [r0] = data ptr }
        end
        else if IRIndexNeedsStrCOW(left, elemSize) then
        begin
          { Managed string in write position: clone-if-shared so the index write
            does not mutate a buffer still aliased by another handle. r0 holds the
            slot address (write-mode IR_LEA); PXXStrUnique publishes a unique
            handle into the slot and returns it. Read position just loads the
            handle. Mirrors i386 IR_INDEX. }
          if InLValueWrite then
          begin
            procIdx := FindProc('PXXStrUnique');
            if procIdx < 0 then Error('compiler error: PXXStrUnique not found');
            EmitCallProc(procIdx);       { r0 (slot addr) -> r0 unique handle }
          end
          else if (IRKind[left] = IR_LEA) and (Syms[IRA[left]].Kind = skParam) and
                  Syms[IRA[left]].IsRef then
            EmitI32($E5900000)      { ldr r0, [r0] (&handle -> handle) }
          else if (IRKind[left] = IR_FIELD) or (IRKind[left] = IR_INDEX) then
            EmitI32($E5900000);     { ldr r0, [r0] = handle }
        end;
        EmitI32($E92D0001);         { push {r0} }
        { The INDEX expression is a READ even when the whole IR_INDEX is a
          write target: `b[Length(b)] := c` must read b's handle inside
          Length, not its slot address. Left set, IR_LEA(b) kept the slot
          addr, Length read [slot-8] garbage, and the store landed wild —
          silently lost on small offsets, SIGSEGV on big ones
          (bug-arm32-chacha20poly1305-segfault). x86-64 has had this reset
          from the start; the other backends never got it. }
        savedLValueWrite := InLValueWrite;
        InLValueWrite := False;
        IREmitNodeArm32(right);     { index -> r0 }
        InLValueWrite := savedLValueWrite;
        if lo <> 0 then
        begin
          EmitLoadImmArm32(1, lo);
          EmitI32($E0400001);       { sub r0, r0, r1 }
        end;
        if elemSize = 8 then
          EmitI32($E1A00180)        { lsl r0, r0, #3 }
        else if elemSize = 4 then
          EmitI32($E1A00100)        { lsl r0, r0, #2 }
        else if elemSize = 2 then
          EmitI32($E1A00080)        { lsl r0, r0, #1 }
        else if elemSize <> 1 then
        begin
          EmitLoadImmArm32(1, elemSize);
          EmitI32($E0000091);       { mul r0, r1, r0 }
        end;
        EmitI32($E8BD0002);         { pop {r1} = base }
        EmitI32($E0800001);         { add r0, r0, r1 }
      end;

    IR_LOAD_MEM:
      begin
        IREmitNodeArm32(IRA[node]); { address -> r0 }
        tk := IntToTypeKind(IRTk[node]);
        if TypeIsFloat(tk) then
        begin
          { A FLOAT FIELD OF A PACKED RECORD CANNOT GO THROUGH vldr. The VFP
            load requires a word-aligned address and BUS-ERRORS otherwise, so a
            `packed record` with a Double at an odd offset faulted here exactly
            as it did on xtensa -- arm32's INTEGER paths already survive it,
            because they are two plain `ldr`s and ARMv7 absorbs a misaligned
            word load, which is why only the float row failed and why the
            original ticket recorded arm32 as unaffected.

            The route out is the integer file: load the words with the same
            `ldr`s the Int64 arm uses, then move them into d0/s0. Nothing here
            is a wider alignment claim -- it is the SAME two loads that were
            already correct one arm over.
            bug-a-xtensa-unaligned-packed-record-field-access-faults }
          if Arm32FloatAddrUnknown(IRA[node]) then
          begin
            if tk = tySingle then
            begin
              EmitI32($E5901000);  { ldr r1, [r0] }
              EmitI32($EE001A10);  { vmov s0, r1 }
              EmitI32($EEB70AC0);  { vcvt.f64.f32 d0, s0 }
            end
            else
            begin
              EmitI32($E5901004);  { ldr r1, [r0, #4]  (hi first; r0 is the addr) }
              EmitI32($E5900000);  { ldr r0, [r0]      (lo) }
              EmitI32($EC410B10);  { vmov d0, r0, r1 }
            end;
            Exit;
          end;
          if tk = tySingle then
          begin
            EmitI32($ED900A00);  { vldr s0, [r0] }
            EmitI32($EEB70AC0);  { vcvt.f64.f32 d0, s0 }
          end
          else
            EmitI32($ED900B00);  { vldr d0, [r0] }
          Exit;
        end;
        if (tk = tyString) or (tk = tyFixedString) or (tk = tyShortString) then
        begin
          { A frozen/inline-string value IS its buffer address. Deref'ing a
            pointer-to-frozen-string (typinfo NamePtr^) yields that address — a
            pointer-width (4-byte) load, not the TypeSlotSize(tyString)=8 path.
            bug-cross-gate-masked-failures. }
          EmitI32($E5900000);          { ldr r0, [r0] (pointer width) }
          Exit;
        end;
        if not (TypeIsOrdinal(tk) or (tk = tyBoolean) or (tk = tyPointer) or
                (tk = tyChar) or (tk = tyUnknown) or
                (tk = tyAnsiString) or (tk = tyClass) or (tk = tyRecord)) then
          Error('target arm32: load through pointer of this type not yet supported');
        sz := TypeSlotSize(tk);
        sgn := TypeSigned(tk);
        if sz = 1 then
        begin
          if sgn then EmitI32($E1D000D0) else EmitI32($E5D00000); { ldrsb/ldrb r0, [r0] }
        end
        else if sz = 2 then
        begin
          if sgn then EmitI32($E1D000F0) else EmitI32($E1D000B0); { ldrsh/ldrh r0, [r0] }
        end
        else if Is64BitArm32(tk) or (tk = tyRecord) then
        begin
          { A record VALUE loaded through memory only ever means a <=8-byte
            by-value record (IRLowerCallArg wraps a record-returning call /
            operator result in IR_LOAD_MEM; >8-byte records go by pointer).
            Load both words like Int64 — the old 1-word record load handed a
            bignum operator chain (`a * b + a`) a TBigInt whose dynarray handle
            word was stale garbage and lib_bignum_ops crashed on arm32 too
            (bug-riscv32-byval-record-param-one-word; completes the v137
            record-param widening). Harmless for a <=4-byte record: r1 is
            scratch. }
          EmitI32($E5901004);  { ldr r1, [r0, #4] (hi first, r0 is the addr) }
          EmitI32($E5900000);  { ldr r0, [r0]     (lo) }
        end
        else
          EmitI32($E5900000); { ldr r0, [r0] (4-byte) }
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
        IREmitNodeArm32(IRB[node]);           { r0 = new handle }
        if not IRNodeOwnsFreshCallResult(IRB[node]) then
        begin
          EmitI32($E92D0001);                 { push {r0} }
          procIdx := FindProc('PXXDynArrayIncRef');
          if procIdx < 0 then Error('compiler error: PXXDynArrayIncRef not found');
          EmitCallProc(procIdx);
          EmitI32($E8BD0001);                 { pop {r0} }
        end;
        EmitI32($E92D0001);                   { push {r0} new }
        IREmitNodeArm32(IRA[node]);           { r0 = slot address }
        EmitI32($E1A02000);                   { mov r2, r0 }
        EmitI32($E5920000);                   { ldr r0, [r2] = old handle }
        EmitI32($E59D1000);                   { ldr r1, [sp] = new }
        EmitI32($E5821000);                   { str r1, [r2] — publish new }
        EmitLoadDataRefArm32(1, GetOrAllocNodeDynDesc(node));  { r1 = desc }
        procIdx := FindProc('PXXDynArrayRelease');
        if procIdx < 0 then Error('compiler error: PXXDynArrayRelease not found');
        EmitCallProc(procIdx);                { release(old, desc) — nil-safe }
        EmitI32($E8BD0001);                   { pop {r0} new (statement value) }
      end;

    IR_STORE_MEM:
      begin
        tk := IntToTypeKind(IRTk[node]);
        if TypeIsFrozenString(tk) then
        begin
          { Frozen inline-string store through a pointer (PString(p)^ := s): copy
            the length prefix, then the `length` chars. Mirrors i386.

            TypeIsFrozenString rather than `tk = tyString`, so a tyShortString
            destination does not fall past this arm into the scalar store below
            — which drops the source ADDRESS into the slot. No-op for the kinds
            that reached here before. }
          valNode := IRB[node];
          memFrozenTkArm32 := IRFrozenKindOfAddr(IRA[node]);
          IREmitNodeArm32(valNode);                { r0 = source string addr }
          EmitI32($E92D0001);                      { push {r0} (src) }
          savedLValueWrite := InLValueWrite;
          InLValueWrite := True;
          IREmitNodeArm32(IRA[node]);              { r0 = dest addr }
          InLValueWrite := savedLValueWrite;
          EmitI32($E1A06000);                      { mov r6, r0 (dst) }
          EmitI32($E8BD0020);                      { pop {r5} (src) }
          if IntToTypeKind(IRTk[valNode]) = tyChar then
          begin
            { r5 = char ordinal -> [len=1][char]. The same sequence the
              IR_STORE_SYM arm above emits for `s := c`; r6/r5 already hold
              dest/char here. }
            EmitLoadImmArm32(9, 1);
            EmitStoreStrLenArm32(9, 6, 9, memFrozenTkArm32);
            EmitStoreCharAtStrDataArm32(5, 6, memFrozenTkArm32);
            Exit;
          end;
          { (src,len) via the nil-safe normalizer: frozen or managed source
            (managed previously misread its char data as the length). }
          EmitArm32StringParts(5, 5, 4, IRStrTkOf(valNode), -1);
          EmitClampLenToStrCapArm32(4, Integer(IRIVal[node])); { truncate to string[N] capacity }
          EmitStoreStrLenArm32(4, 6, 9, memFrozenTkArm32);
          EmitLeaStrDataArm32(6, 6, memFrozenTkArm32);
          EmitArm32CopyBytes(4, 5, 6);
          Exit;
        end;
        if tk = tyAnsiString then
        begin
          valNode := IRB[node];
          EmitAnsiStringFromNodeArm32(valNode); { r0 = new }
          EmitI32($E92D0001);                   { push {r0} new }
          savedLValueWrite := InLValueWrite;
          InLValueWrite := True;
          IREmitNodeArm32(IRA[node]);           { r0 = slot address }
          InLValueWrite := savedLValueWrite;
          EmitI32($E1A01000);                   { mov r1, r0 }
          EmitI32($E5910000);                   { ldr r0, [r1] old }
          EmitI32($E59D2000);                   { ldr r2, [sp] new }
          EmitI32($E5812000);                   { str r2, [r1] }
          EmitStrDecRefArm32;
          EmitI32($E28DD004);                   { add sp, sp, #4 }
          Exit;
        end;
        if TypeIsFloat(tk) then
        begin
          IREmitNodeArm32(IRB[node]);               { value -> d0 (or r0) }
          if not TypeIsFloat(IntToTypeKind(IRTk[IRB[node]])) then
            EmitIntToD0Arm32Tk(IntToTypeKind(IRTk[IRB[node]]));
          EmitI32($ED2D0B02);                       { vpush {d0} }
          savedLValueWrite := InLValueWrite;
          InLValueWrite := True;
          IREmitNodeArm32(IRA[node]);               { address -> r0 }
          InLValueWrite := savedLValueWrite;
          EmitI32($ECBD0B02);                       { vpop {d0} }
          if Arm32FloatAddrUnknown(IRA[node]) then
          begin
            { the store twin of the ragged float LOAD above; vstr has the same
              alignment requirement vldr does }
            if tk = tySingle then
            begin
              EmitI32($EEB70BC0);                   { vcvt.f32.f64 s0, d0 }
              EmitI32($EE101A10);                   { vmov r1, s0 }
              EmitI32($E5801000);                   { str r1, [r0] }
            end
            else
            begin
              EmitI32($EC521B10);                   { vmov r1, r2, d0 }
              EmitI32($E5801000);                   { str r1, [r0] }
              EmitI32($E5802004);                   { str r2, [r0, #4] }
            end;
            Exit;
          end;
          if tk = tySingle then
          begin
            EmitI32($EEB70BC0);                     { vcvt.f32.f64 s0, d0 }
            EmitI32($ED800A00);                     { vstr s0, [r0] }
          end
          else
            EmitI32($ED800B00);                     { vstr d0, [r0] }
          Exit;
        end;
        if not (TypeIsOrdinal(tk) or (tk = tyBoolean) or (tk = tyPointer) or
                (tk = tyChar) or (tk = tyClass) or (tk = tyUnknown)) then
          Error('target arm32: store through pointer of this type not yet supported');
        if Is64BitArm32(tk) then
        begin
          EmitNode64Arm32(IRB[node]);  { value -> r0:r1 }
          EmitI32($E92D0003);          { push {r0, r1} }
          savedLValueWrite := InLValueWrite;
          InLValueWrite := True;
          IREmitNodeArm32(IRA[node]);  { address -> r0 }
          InLValueWrite := savedLValueWrite;
          EmitI32($E8BD0006);          { pop {r1, r2} (value lo, hi) }
          EmitI32($E5801000);          { str r1, [r0] }
          EmitI32($E5802004);          { str r2, [r0, #4] }
          Exit;
        end;
        IREmitNodeArm32(IRB[node]); { value -> r0 (or d0 if float) }
        { C double->int: a float RHS (in d0) into an integer field/element
          truncates (VFP vcvt.s32.f64) before the store. Mirrors IR_STORE_SYM. }
        if CProgramMode and (not TypeIsFloat(tk)) and
           TypeIsFloat(IntToTypeKind(IRTk[IRB[node]])) then
        begin
          EmitI32($EEBD0BC0);       { vcvt.s32.f64 s0, d0 (trunc) }
          EmitI32($EE100A10);       { vmov r0, s0 }
        end;
        EmitI32($E92D0001);         { push {r0} }
        savedLValueWrite := InLValueWrite;
        InLValueWrite := True;
        IREmitNodeArm32(IRA[node]); { address -> r0 }
        InLValueWrite := savedLValueWrite;
        EmitI32($E8BD0002);         { pop {r1} (value) }
        sz := TypeSlotSize(tk);
        if sz = 1 then EmitI32($E5C01000)      { strb r1, [r0] }
        else if sz = 2 then EmitI32($E1C010B0) { strh r1, [r0] }
        else EmitI32($E5801000);               { str r1, [r0] }
      end;

    IR_COPY_REC:
      begin
        { PXXMemMove(dest, src, count). }
        IREmitNodeArm32(IRB[node]);          { r0 = src }
        EmitI32($E92D0001);                  { push {r0} }
        IREmitNodeArm32(IRA[node]);          { r0 = dest }
        EmitI32($E8BD0002);                  { pop {r1} (src) }
        EmitLoadImmArm32(2, IRIVal[node]);   { r2 = count }
        procIdx := FindProc('PXXMemMove');
        if procIdx < 0 then Error('compiler error: PXXMemMove not found');
        EmitCallProc(procIdx);
      end;

    IR_COPY_REC_MANAGED:
      begin
        { ARC record copy: retain src, release dest, then move. }
        IREmitNodeArm32(IRB[node]);          { r0 = src }
        EmitI32($E92D0001);                  { push {r0} src at [sp+4] later }
        IREmitNodeArm32(IRA[node]);          { r0 = dest }
        EmitI32($E92D0001);                  { push {r0} dest at [sp] }
        { COM interface members: their own pass, source first (see the x86-64
          arm). bug-a-a-record-copy-does-not-retain-an-interface-field }
        if RecordHasComIntfFields(IRC[node]) then
        begin
          procIdx := FindProc('PXXRecordRetainIntf');
          if procIdx >= 0 then
          begin
            EmitI32($E59D0004);              { ldr r0, [sp, #4] (src) }
            EmitLoadDataRefArm32(1, -(RECORD_RTTI_DATAREF_BASE + (IRC[node] - REC_UCLASS_BASE)));
            EmitCallProc(procIdx);
          end;
          procIdx := FindProc('PXXRecordReleaseIntf');
          if procIdx >= 0 then
          begin
            EmitI32($E59D0000);              { ldr r0, [sp] (dest) }
            EmitLoadDataRefArm32(1, -(RECORD_RTTI_DATAREF_BASE + (IRC[node] - REC_UCLASS_BASE)));
            EmitCallProc(procIdx);
          end;
        end;
        procIdx := FindProc('PXXRecordRetain');
        if procIdx < 0 then Error('compiler error: PXXRecordRetain not found');
        EmitI32($E59D0004);                  { ldr r0, [sp, #4] (src) }
        EmitLoadDataRefArm32(1, -(RECORD_RTTI_DATAREF_BASE + (IRC[node] - REC_UCLASS_BASE)));
        EmitCallProc(procIdx);
        procIdx := FindProc('PXXRecordRelease');
        if procIdx < 0 then Error('compiler error: PXXRecordRelease not found');
        EmitI32($E59D0000);                  { ldr r0, [sp] (dest) }
        EmitLoadDataRefArm32(1, -(RECORD_RTTI_DATAREF_BASE + (IRC[node] - REC_UCLASS_BASE)));
        EmitCallProc(procIdx);
        procIdx := FindProc('PXXMemMove');
        if procIdx < 0 then Error('compiler error: PXXMemMove not found');
        EmitI32($E59D0000);                  { ldr r0, [sp] (dest) }
        EmitI32($E59D1004);                  { ldr r1, [sp, #4] (src) }
        EmitLoadImmArm32(2, IRIVal[node]);   { r2 = count }
        EmitCallProc(procIdx);
        EmitI32($E28DD008);                  { add sp, sp, #8 }
      end;

    IR_DEFAULT_MEM:
      begin
        IREmitNodeArm32(IRA[node]);          { r0 = dest }
        if (IRC[node] >= 0) and RecordHasManagedFields(IRC[node]) then
        begin
          EmitI32($E92D0001);                { push {r0} dest }
          procIdx := FindProc('PXXRecordRelease');
          if procIdx < 0 then Error('compiler error: PXXRecordRelease not found');
          EmitI32($E59D0000);                { ldr r0, [sp] (dest) }
          EmitLoadDataRefArm32(1, -(RECORD_RTTI_DATAREF_BASE + (IRC[node] - REC_UCLASS_BASE)));
          EmitCallProc(procIdx);
          procIdx := FindHeapHelperOrRefuse('PXXMemZero', 'arm32');
          EmitI32($E59D0000);                { ldr r0, [sp] (dest) }
          EmitLoadImmArm32(1, IRIVal[node]); { r1 = count }
          EmitCallProc(procIdx);
          EmitI32($E28DD004);                { add sp, sp, #4 }
        end
        else
        begin
          { INLINE, as x86-64 and i386 do -- see the aarch64 arm. r0 = dest,
            r1 = count, r2 scratch; all dead afterwards, as after a call. }
          EmitLoadImmArm32(1, IRIVal[node]); { r1 = count }
          EmitI32($E3A02000);                { mov r2, #0 }
          EmitI32($E3510000);                { cmp r1, #0 }
          EmitI32($0A000002);                { beq .end }
          EmitI32($E4C02001);                { .loop: strb r2, [r0], #1 }
          EmitI32($E2511001);                { subs r1, r1, #1 }
          EmitI32($1AFFFFFC);                { bne .loop }
        end;
      end;

    IR_CLASSREF:
      EmitLoadDataRefArm32(0, -(CLASSREF_DATAREF_BASE + IRA[node])); { r0 = class RTTI blob addr }

    IR_VMTADDR:
      EmitLoadDataRefArm32(0, UClsVMTOffset[IRA[node]]); { r0 = class VMT addr (is/as identity) }

    IR_SET_LIT:
      EmitLoadDataRefArm32(0, IRIVal[node]);   { r0 = set-literal blob addr }

    IR_SET_COPY:
      begin
        { Copy 32-byte set from src (IRB) to dest (IRA). }
        IREmitNodeArm32(IRB[node]);              { r0 = source addr }
        EmitI32($E92D0001);                      { push {r0} }
        IREmitNodeArm32(IRA[node]);              { r0 = dest addr }
        EmitI32($E1A06000);                      { mov r6, r0 (dst) }
        EmitI32($E8BD0020);                      { pop {r5} (src) }
        EmitLoadImmArm32(4, 32);                 { r4 = 32 }
        EmitArm32CopyBytes(4, 5, 6);
      end;

    IR_SET_BINOP:
      begin
        { Set +/-/* over 8 dwords into the BSS scratch (IRIVal). }
        IREmitNodeArm32(IRA[node]);              { r0 = lhs addr }
        EmitI32($E92D0001);                      { push {r0} }
        IREmitNodeArm32(IRB[node]);              { r0 = rhs addr }
        EmitI32($E1A02000);                      { mov r2, r0 (rhs) }
        EmitI32($E8BD0002);                      { pop {r1} (lhs) }
        EmitI32($E59F3000);                      { ldr r3, [pc] (scratch addr) }
        EmitI32($EA000000);                      { b .+8 }
        EmitGlobRef(IRIVal[node]);
        for i := 0 to 7 do
        begin
          EmitI32($E5914000 or (i * 4));         { ldr r4, [r1, #i*4] }
          EmitI32($E5925000 or (i * 4));         { ldr r5, [r2, #i*4] }
          if IntToTokenKind(IRC[node]) = tkPlus then EmitI32($E1844005)   { orr r4,r4,r5 }
          else if IntToTokenKind(IRC[node]) = tkStar then EmitI32($E0044005) { and r4,r4,r5 }
          else if IntToTokenKind(IRC[node]) = tkMinus then EmitI32($E1C44005) { bic r4,r4,r5 }
          else if IntToTokenKind(IRC[node]) = tkSymDiff then EmitI32($E0244005); { eor r4,r4,r5 (`><`) }
          EmitI32($E5834000 or (i * 4));         { str r4, [r3, #i*4] }
        end;
        EmitI32($E1A00003);                      { mov r0, r3 (result addr) }
      end;

    IR_SET_CMP:
      begin
        { Compare two 32-byte sets (8 dwords). r6 = differences, r7 = subset
          violations. }
        IREmitNodeArm32(IRA[node]);              { r0 = lhs addr }
        EmitI32($E92D0001);                      { push {r0} }
        IREmitNodeArm32(IRB[node]);              { r0 = rhs addr }
        EmitI32($E1A02000);                      { mov r2, r0 (rhs) }
        EmitI32($E8BD0002);                      { pop {r1} (lhs) }
        EmitI32($E3A06000);                      { mov r6, #0 (differences) }
        EmitI32($E3A07000);                      { mov r7, #0 (violations) }
        for i := 0 to 7 do
        begin
          EmitI32($E5914000 or (i * 4));         { ldr r4, [r1, #i*4] (lhs) }
          EmitI32($E5925000 or (i * 4));         { ldr r5, [r2, #i*4] (rhs) }
          EmitI32($E0248005);                    { eor r8, r4, r5 }
          EmitI32($E1866008);                    { orr r6, r6, r8 }
          if (IRC[node] = Ord(tkLe)) or (IRC[node] = Ord(tkLt)) then
          begin
            EmitI32($E1C48005);                  { bic r8, r4, r5 (lhs and not rhs) }
            EmitI32($E1877008);                  { orr r7, r7, r8 }
          end
          else if (IRC[node] = Ord(tkGe)) or (IRC[node] = Ord(tkGt)) then
          begin
            EmitI32($E1C58004);                  { bic r8, r5, r4 (rhs and not lhs) }
            EmitI32($E1877008);                  { orr r7, r7, r8 }
          end;
        end;
        if IRC[node] = Ord(tkEq) then
        begin
          EmitI32($E3560000);                    { cmp r6, #0 }
          EmitI32($03A00001);                    { moveq r0, #1 }
          EmitI32($13A00000);                    { movne r0, #0 }
        end
        else if IRC[node] = Ord(tkNeq) then
        begin
          EmitI32($E3560000);                    { cmp r6, #0 }
          EmitI32($13A00001);                    { movne r0, #1 }
          EmitI32($03A00000);                    { moveq r0, #0 }
        end
        else if (IRC[node] = Ord(tkLe)) or (IRC[node] = Ord(tkGe)) then
        begin
          EmitI32($E3570000);                    { cmp r7, #0 }
          EmitI32($03A00001);                    { moveq r0, #1 }
          EmitI32($13A00000);                    { movne r0, #0 }
        end
        else { tkLt / tkGt: proper = subset AND unequal }
        begin
          EmitI32($E3570000);                    { cmp r7, #0 }
          EmitI32($03A00001);                    { moveq r0, #1 }
          EmitI32($13A00000);                    { movne r0, #0 }
          EmitI32($E3560000);                    { cmp r6, #0 }
          EmitI32($13A03001);                    { movne r3, #1 }
          EmitI32($03A03000);                    { moveq r3, #0 }
          EmitI32($E0000003);                    { and r0, r0, r3 }
        end;
      end;

    IR_RTTI_REG:
      EmitLoadDataRefArm32(0, -100);   { r0 = RTTI-registry addr (sentinel) }

    IR_RESOURCES:
      EmitLoadDataRefArm32(0, -101);   { r0 = resource-table addr (sentinel) }

    IR_SYSCALL:
      begin
        { Raw syscall (EABI): args (nr, a0..a5) pushed left-to-right, then
          popped into r7 (number) and r0..r5. Result stays in r0. }
        argNode := IRA[node]; nArgs := 0;
        while argNode <> -1 do
        begin
          IREmitNodeArm32(IRA[argNode]);
          EmitI32($E92D0001); { push {r0} }
          Inc(nArgs);
          argNode := IRB[argNode];
        end;
        for i := nArgs - 1 downto 0 do
          if i = 0 then
            EmitI32($E8BD0080)                  { pop {r7} }
          else
            EmitI32($E8BD0000 or (1 shl (i - 1))); { pop {r[i-1]} }
        EmitI32($EF000000); { svc 0 }
        { The kernel returns a 32-bit value in r0, but the node is typed Int64
          (results are signed: a negative is -errno). Sign-extend into the high
          word so `result < 0` and other full-64-bit uses are correct — without
          this, a -errno return reads as a large positive Int64. }
        EmitI32($E1A01FC0); { mov r1, r0, asr #31 }
      end;

    IR_CLONE:
      begin
        { __pxxclone(flags, childStack, entry, arg, ctidptr): evaluate the five
          args left-to-right, pop into r0..r4 (the clone stub's input contract:
          r0=flags r1=childStack r2=entry r3=arg r4=ctidptr), then bl the bare
          clone+trampoline stub. Child tid stays in r0. }
        EnsureCloneStub;
        argNode := IRA[node]; nArgs := 0;
        while argNode <> -1 do
        begin
          IREmitNodeArm32(IRA[argNode]);
          EmitI32($E92D0001);           { push {r0} }
          Inc(nArgs);
          argNode := IRB[argNode];
        end;
        for i := nArgs - 1 downto 0 do
          EmitI32($E8BD0000 or (1 shl i));   { pop {r[i]}  (i=4..0) }
        IREmitCodeCall(CloneStubAddr);                                               { bl stub }
      end;

    IR_ATOMIC:
      begin
        { Atomic read-modify-write on addr^, returning the OLD value, via an
          LL/SC (ldrex/strex) retry loop between two dmb ish, gcc's ARMv7
          __sync sequence: sequentially consistent (ARM has no
          implicit barrier on ldrex/strex, unlike aarch64's ldaxr/stlxr or x86
          TSO). Args popped into r1=addr (+ r2=val/expected, r3=newval). Result
          (old) in r0. The 64-bit variants need ldrexd/strexd register pairs —
          rejected, exactly like i386. Hex verified against clang -march=armv7-a. }
        if (IRIVal[node] = ATOMIC_XCHG64) or (IRIVal[node] = ATOMIC_CAS64) or
           (IRIVal[node] = ATOMIC_ADD64) then
          Error('target arm32: __pxxatomic_*64 not supported (32-bit target)');
        argNode := IRA[node]; nArgs := 0;
        while argNode <> -1 do
        begin
          IREmitNodeArm32(IRA[argNode]);
          EmitI32($E92D0001);           { push {r0} }
          Inc(nArgs);
          argNode := IRB[argNode];
        end;
        case IRIVal[node] of
          ATOMIC_CAS:
            begin
              EmitI32($E8BD0008);       { pop {r3}  newval }
              EmitI32($E8BD0004);       { pop {r2}  expected }
              EmitI32($E8BD0002);       { pop {r1}  addr }
              EmitI32($F57FF05B);       { dmb ish  (before: earlier accesses stay before) }
              EmitI32($E1910F9F);       { ldrex r0, [r1]   old }
              EmitI32($E1500002);       { cmp r0, r2 }
              EmitI32($1A000002);       { bne done (+2) }
              EmitI32($E1814F93);       { strex r4, r3, [r1] }
              EmitI32($E3540000);       { cmp r4, #0 }
              EmitI32($1AFFFFF9);       { bne loop (-7) }
              EmitI32($F57FF05B);       { dmb ish  (done) }
            end;
          ATOMIC_ADD:
            begin
              EmitI32($E8BD0004);       { pop {r2}  delta }
              EmitI32($E8BD0002);       { pop {r1}  addr }
              EmitI32($F57FF05B);       { dmb ish  (before: earlier accesses stay before) }
              EmitI32($E1910F9F);       { ldrex r0, [r1]   old }
              EmitI32($E0804002);       { add r4, r0, r2 }
              EmitI32($E1813F94);       { strex r3, r4, [r1] }
              EmitI32($E3530000);       { cmp r3, #0 }
              EmitI32($1AFFFFFA);       { bne loop (-6) }
              EmitI32($F57FF05B);       { dmb ish }
            end;
          else { ATOMIC_XCHG }
            begin
              EmitI32($E8BD0004);       { pop {r2}  val }
              EmitI32($E8BD0002);       { pop {r1}  addr }
              EmitI32($F57FF05B);       { dmb ish  (before: earlier accesses stay before) }
              EmitI32($E1910F9F);       { ldrex r0, [r1] }
              EmitI32($E1813F92);       { strex r3, r2, [r1] }
              EmitI32($E3530000);       { cmp r3, #0 }
              EmitI32($1AFFFFFB);       { bne loop (-5) }
              EmitI32($F57FF05B);       { dmb ish }
            end;
        end;
        { The old value is a 32-bit word in r0, but the intrinsic is typed Int64
          (r0:r1). Sign-extend into the high word so the full-64-bit result is
          correct — mirrors IR_SYSCALL's `mov r1, r0, asr #31`. }
        EmitI32($E1A01FC0);             { mov r1, r0, asr #31 }
      end;

    IR_NEG:
      begin
        tk := IntToTypeKind(IRTk[node]);
        if TypeIsFloat(tk) then
        begin
          IREmitNodeArm32(IRA[node]);
          EmitI32($EEB10B40);  { vneg.f64 d0, d0 }
        end
        else if Is64BitArm32(tk) then
        begin
          EmitNode64Arm32(IRA[node]);  { value -> r0:r1 }
          EmitI32($E2700000);  { rsbs r0, r0, #0 }
          EmitI32($E2E11000);  { rsc  r1, r1, #0 (negate 64-bit) }
        end
        else
        begin
          IREmitNodeArm32(IRA[node]);
          EmitI32($E2600000); { rsb r0, r0, #0 }
        end;
      end;

    IR_NOT:
      begin
        if Is64BitArm32(IntToTypeKind(IRTk[node])) then
        begin
          { 64-bit value in the r0:r1 pair: complement BOTH words. `mvn r0,r0`
            alone left the high word (r1) intact, so `not x` for an Int64 read as
            a 32-bit-wide complement (e.g. -6 printed as 4294967290). Mirrors the
            i386 eax:edx pair.

            Through EmitNode64Arm32, not IREmitNodeArm32, exactly as IR_NEG's
            64-bit arm does: the OPERAND may be narrower than the result, and
            plain emission then leaves r1 holding whatever was there before.
            `not High(Cardinal)` -- a 32-bit-tagged constant under a 64-bit NOT
            -- printed -578716232904081408 instead of -4294967296, on arm32
            alone (x86-64, i386, aarch64 and riscv32 all widen implicitly).
            The narrower operand became reachable when constant `not` started
            being typed by its folded value; the gap was always here. }
          EmitNode64Arm32(IRA[node]);  { value -> r0:r1, widened if narrower }
          EmitI32($E1E00000); { mvn r0, r0 }
          EmitI32($E1E01001); { mvn r1, r1 }
        end
        else
        begin
          IREmitNodeArm32(IRA[node]);
          if TypeIsOrdinal(IntToTypeKind(IRTk[node])) and
             (IntToTypeKind(IRTk[node]) <> tyBoolean) then
            EmitI32($E1E00000)   { mvn r0, r0 }
          else
            EmitI32($E2200001);  { eor r0, r0, #1 }
        end;
      end;

    IR_WRITE:
      begin
        valNode := IRA[node];
        wid  := IRB[node];   { field width, 0 = none }
        if IRKind[valNode] = IR_CONST_STR then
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
          if IRC[node] = -3 then
          begin
            { write(PChar): runtime NUL-terminated C string (strlen + write). }
            IREmitNodeArm32(valNode);
            EmitWriteCStrArm32;
          end
          else if tk = tyVariant then
          begin
            EmitLoadVariantAddrArm32(valNode);    { r0 = slot addr }
            procIdx := FindProc(WriteVariantHelperName);
            if procIdx < 0 then Error('compiler error: ' + WriteVariantHelperName + ' not found');
            EmitCallProc(procIdx);
          end
          else if TypeIsFloat(tk) then
          begin
            IREmitNodeArm32(valNode);             { value -> d0 }
            j := IRC[node];                       { decimals }
            if j = -2 then EmitFloatCallWriterArm32('PXXWriteFloatNat', 0, 0, False)
            else if j >= 0 then EmitFloatCallWriterArm32('PXXWriteFloatFixed', j, wid, True)
            else
            begin
              SciFormatFor(wid, Ord(tk), scFrac, scExp);
              EmitFloatCallWriterArm32('PXXWriteFloatSci', scFrac, scExp, True);
            end;
          end
          else if tk = tyChar then
          begin
            IREmitNodeArm32(valNode);
            if wid > 1 then
            begin
              { Save r0 on stack to preserve character value }
              EmitI32($E92D0001); { push {r0} }
              EnsureSpaces;
              EmitwriteSyscall(SpacesOffset, wid - 1);
              EmitI32($E8BD0001); { pop {r0} }
            end;
            EmitwriteCharArm32;
          end
          else if Is64BitArm32(tk) then
          begin
            EmitNode64Arm32(valNode);   { r0:r1 = value }
            if wid > 0 then
            begin
              { A FIELD WIDTH on a 64-bit value. The inline writers below take
                no width, so `WriteLn(anInt64:12)` simply dropped it and
                printed unpadded — while a 32-bit Integer with the same width
                padded correctly in the same statement, on this same target.
                Routed through builtinheap's PXXWriteDecW, which already
                computes `padding = width - digits - sign` and is INT_MIN-safe,
                and which riscv32 — the third 32-bit target — has used for
                every width write all along. r0:r1 = value, r2 = unsigned?,
                r3 = width.
                bug-a-32bit-targets-ignore-the-field-width-writing-an-int64 }
              if tk = tyUInt64 then EmitLoadImmArm32(2, 1)
              else EmitLoadImmArm32(2, 0);
              EmitLoadImmArm32(3, wid);
              procIdx := FindProc('PXXWriteDecW');
              if procIdx < 0 then Error('compiler error: PXXWriteDecW not found');
              EmitCallProc(procIdx);
            end
            else if tk = tyUInt64 then EmitwriteUInt64Arm32
            else EmitwriteInt64Arm32;
          end
          else if TypeIsOrdinal(tk) or (tk = tyUnknown) then
          begin
            IREmitNodeArm32(valNode);
            if (tk <> tyUnknown) and not TypeSigned(tk) then
            begin
              if wid > 0 then
                EmitwriteUIntWArm32(wid)
              else
                EmitwriteUIntArm32;
            end
            else
            begin
              if wid > 0 then
                EmitwriteIntWArm32(wid)
              else
                EmitwriteIntArm32;
            end;
          end
          else if tk = tyAnsiString then
          begin
            if wid > 0 then
            begin
              { A field width is a MINIMUM and the pad is max(0, wid - len) --
                RUNTIME, because the length is. PXXWriteStrMW owns that rule,
                is nil-safe, and riscv32 and wasm32 already call it. This arm
                had no copy of the arithmetic at all: it dropped the width
                while the string-LITERAL arm above honoured it.
                bug-a-three-backends-drop-the-field-width-on-a-string-variable
                push {r0,r1} rather than {r0} because this preserve now spans a
                CALL, and AAPCS wants the 8-byte alignment the old syscall did
                not care about. }
              IREmitNodeArm32(valNode);            { r0 = handle }
              EmitI32($E92D0003);                  { push {r0, r1} }
              EmitLoadImmArm32(1, wid);            { r1 = field width }
              procIdx := FindProc('PXXWriteStrMW');
              if procIdx < 0 then Error('compiler error: PXXWriteStrMW not found');
              EmitCallProc(procIdx);
              EmitI32($E8BD0003);                  { pop {r0, r1} handle }
              if IRNodeOwnsManagedStr(valNode) then  { owned: concat OR fresh call result, see x86-64 IR_WRITE }
                EmitStrDecRefArm32;
            end
            else
            begin
              IREmitNodeArm32(valNode);            { r0 = handle }
              EmitI32($E3500000);                  { cmp r0, #0 }
              j := CodeLen;
              EmitI32($0A000000);                  { beq done }
              EmitI32($E92D0001);                  { push {r0} }
              EmitI32($E5102008);                  { ldr r2, [r0, #-8] }
              EmitI32($E1A01000);                  { mov r1, r0 }
              EmitI32($E3A00000 + CurWriteFd);                  { mov r0, #fd }
              EmitI32($E3A07004);                  { mov r7, #4 }
              EmitI32($EF000000);                  { svc #0 }
              EmitI32($E8BD0001);                  { pop {r0} handle }
              if IRNodeOwnsManagedStr(valNode) then  { owned: concat OR fresh call result, see x86-64 IR_WRITE }
                EmitStrDecRefArm32;
              Patch32(j, $0A000000 or ((((CodeLen - j) div 4) - 2) and $00ffffff));
            end;
          end
          else if TypeIsFrozenString(tk) then
          begin
            { TypeIsFrozenString, not `tk = tyString`: a tyShortString operand
              would otherwise reach the catch-all Error below. }
            if wid > 0 then
            begin
              { Frozen spelling of the same rule -- see the tyAnsiString arm.
                The runtime helper reads the prefix itself, so the WIDTH picks
                which helper: PXXWriteFrozenBW is the one-byte sibling. }
              IREmitNodeArm32(valNode);            { r0 = [len][data] }
              EmitLoadImmArm32(1, wid);            { r1 = field width }
              if FrozenStrPrefixSize(IRStrTkOf(valNode)) = 1 then
                procIdx := FindProc('PXXWriteFrozenBW')
              else
                procIdx := FindProc('PXXWriteFrozenW');
              if procIdx < 0 then Error('compiler error: PXXWriteFrozen[B]W not found');
              EmitCallProc(procIdx);
            end
            else
            begin
              IREmitNodeArm32(valNode);            { r0 = [len][data] }
              EmitLoadStrLenArm32(2, 0, IRStrTkOf(valNode));   { r2 = len }
              EmitLeaStrDataArm32(1, 0, IRStrTkOf(valNode));   { r1 = chars }
              EmitI32($E3A00000 + CurWriteFd);                  { mov r0, #fd }
              EmitI32($E3A07004);                  { mov r7, #4 }
              EmitI32($EF000000);                  { svc #0 }
            end;
          end
          else
            Error('target arm32: write of this operand not yet supported');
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
            IREmitNodeArm32(IRA[node]);   { r0 = the exit code }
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
        { IRA = dest addr, IRB = value/src addr, IRC = source TTypeKind ord. }
        tk := IntToTypeKind(IRC[node]);
        if tk = tyVariant then
        begin
          { ARC-correct 16-byte variant-to-variant copy. }
          EmitLoadVariantAddrArm32(IRB[node]);   { r0 = src addr }
          EmitVarHelperCallArm32('PXXVarRetain');
          EmitI32($E92D0001);                    { push {r0} (src) }
          IREmitNodeArm32(IRA[node]);            { r0 = dest addr }
          { ReleasePayload, not Clear: Clear zeroes the 16 slot bytes, and
            when src and dest alias that wipes what the copy below is about to
            read — `v := v` came back Empty.
            bug-a-a-variant-assigned-to-itself-becomes-empty }
          EmitVarHelperCallArm32('PXXVarReleasePayload');
          EmitI32($E8BD0002);                    { pop {r1} (src) }
          EmitI32($E5912000);                    { ldr r2, [r1] }
          EmitI32($E5802000);                    { str r2, [r0] }
          EmitI32($E5912004);                    { ldr r2, [r1, #4] }
          EmitI32($E5802004);                    { str r2, [r0, #4] }
          EmitI32($E5912008);                    { ldr r2, [r1, #8] }
          EmitI32($E5802008);                    { str r2, [r0, #8] }
          EmitI32($E591200C);                    { ldr r2, [r1, #12] }
          EmitI32($E580200C);                    { str r2, [r0, #12] }
        end
        else
        begin
          j := VariantTagForTk(tk, 'Variant :=');
          { A CODE ADDRESS overrides the type-kind answer -- defs.inc's
            VT_CALLABLE_TAG; the x86-64 arm carries the full note. arm32 was
            the one backend without this line, so `w.native = bump` into a
            variant field stored the address as an INT: `callable(w.native)`
            was False and calling it raised "object is not callable".
            bug-a-arm32-a-def-stored-into-a-variant-field-is-tagged-int }
          if IRSrcIsCallable(IRB[node]) then j := VT_CALLABLE_TAG;
          if (tk = tyString) or (tk = tyAnsiString) then
          begin
            if tk = tyString then
              EmitAnsiStringFromNodeArm32(IRB[node])  { r0 = new handle (owned) }
            else
            begin
              IREmitNodeArm32(IRB[node]);             { r0 = handle }
              { A CALL result / concat BINOP is already OWNED (+1) — retaining
                again leaked one handle per boxed call result (mirrors the
                x86-64 fix; bug-a-runtime-variant-heap-grows-unbounded). This
                was a hand-rolled copy listing direct IR_CALL only, so a boxed
                VIRTUAL or INDIRECT call result still leaked here after that
                fix; it asks the shared predicate now. }
              if not IRNodeOwnsManagedStr(IRB[node]) then
                EmitStrIncRefArm32;
            end;
            EmitI32($E92D0001);                       { push {r0} (payload) }
          end
          else if tk = tyClass then
          begin
            IREmitNodeArm32(IRB[node]);               { r0 = instance pointer }
            { The slot takes its own reference — unless the source already OWNS
              its +1 (a call result, or a NilPy construction, which arrives here
              as a load of its conduit temp). arm32 had NO object arm at all, so
              the slot held a pointer it had not paid for and the slot's own
              clear dropped the local's only reference: two variant slots
              borrowing one local segfaulted on the second read.
              THIS RETAIN AND THE tyClass ARM IN
              EmitManagedLocalCleanupForTarget MOVE TOGETHER — either alone
              turns a bounded leak into a use-after-free.
              bug-a-cross-backends-neither-retain-into-a-variant-nor-release-a-class-local-and-the-two-must-move-together }
            if not IRNodeOwnsManagedObj(IRB[node]) then
              EmitObjRetainArm32;
            EmitI32($E92D0001);                       { push {r0} (payload) }
          end
          else
          begin
            { An Int64 payload must reach the slot WHOLE: EmitNode64Arm32 is the
              one routine that guarantees the full value in r0:r1 (widening a
              narrow source in place), and `push {r0, r1}` puts the lo word at
              [sp], which is the order the fill reads.
              bug-a-an-int64-assigned-to-a-variant-truncates-to-32-bits-on-i386-and-arm32 }
            if TypeIsFloat(tk) then
            begin
              IREmitNodeArm32(IRB[node]);             { double -> d0 }
              EmitI32($ED2D0B02);                     { vpush {d0} }
            end
            else if Is64BitArm32(tk) then
            begin
              EmitNode64Arm32(IRB[node]);             { full value -> r0:r1 }
              EmitI32($E92D0003);                     { push {r0, r1} (lo, hi) }
            end
            else
            begin
              IREmitNodeArm32(IRB[node]);             { scalar -> r0 }
              EmitI32($E92D0001);                     { push {r0} }
            end;
          end;
          IREmitNodeArm32(IRA[node]);                 { r0 = dest addr }
          EmitVariantFillArm32(j, tk);
        end;
      end;

    IR_VAR_BOX:
      begin
        { Box a scalar into a temp variant (IRA = temp addr); addr -> r0. }
        tk := IntToTypeKind(IRC[node]);
        j := VariantTagForTk(tk, 'Variant operand');
        { see the IR_VAR_STORE arm above and defs.inc's VT_CALLABLE_TAG }
        if IRSrcIsCallable(IRB[node]) then j := VT_CALLABLE_TAG;
        if (tk = tyString) or (tk = tyAnsiString) then
        begin
          if tk = tyString then
            EmitAnsiStringFromNodeArm32(IRB[node])
          else
          begin
            IREmitNodeArm32(IRB[node]);
            EmitStrIncRefArm32;
          end;
          EmitI32($E92D0001);                         { push {r0} (payload) }
        end
        else if tk = tyClass then
        begin
          IREmitNodeArm32(IRB[node]);                 { r0 = instance pointer }
          { The temp variant takes its own reference; same predicate as the
            IR_VAR_STORE arm above. x86-64's IR_VAR_BOX retains UNCONDITIONALLY
            here (for tyAnsiString as well as tyClass) — that difference is
            older than this change and is not created by it; riscv32 and xtensa
            already ask the predicate in both paths, because their two paths
            share one payload emitter. }
          if not IRNodeOwnsManagedObj(IRB[node]) then
            EmitObjRetainArm32;
          EmitI32($E92D0001);                         { push {r0} (payload) }
        end
        else
        begin
          { same 64-bit rule as the IR_VAR_STORE arm above }
          if TypeIsFloat(tk) then
          begin
            IREmitNodeArm32(IRB[node]);
            EmitI32($ED2D0B02);                       { vpush {d0} }
          end
          else if Is64BitArm32(tk) then
          begin
            EmitNode64Arm32(IRB[node]);               { full value -> r0:r1 }
            EmitI32($E92D0003);                       { push {r0, r1} (lo, hi) }
          end
          else
          begin
            IREmitNodeArm32(IRB[node]);
            EmitI32($E92D0001);                       { push {r0} }
          end;
        end;
        IREmitNodeArm32(IRA[node]);                   { r0 = temp addr }
        EmitVariantFillArm32(j, tk);                  { leaves addr in r0 }
      end;

    IR_VAR_BINOP:
      begin
        { PXXVarBinOp(dest, left, right, opTk, isCompare): args r0-r3 plus
          the 5th argument on the stack at [sp]. }
        sgn := IntToTypeKind(IRTk[node]) = tyBoolean;
        IREmitNodeArm32(IRA[node]);                   { r0 = left addr }
        EmitI32($E92D0001);                           { push {r0} }
        IREmitNodeArm32(IRB[node]);                   { r0 = right addr }
        EmitI32($E1A02000);                           { mov r2, r0 (right) }
        EmitI32($E8BD0002);                           { pop {r1} (left) }
        if sgn then
          EmitI32($E3A00000)                          { mov r0, #0 (dest unused) }
        else
        begin
          EmitI32($E59F0000);                         { ldr r0, [pc] }
          EmitI32($EA000000);                         { b .+8 }
          EmitGlobRef(Integer(IRIVal[node]));         { dest temp }
        end;
        EmitLoadImmArm32(3, IRC[node]);               { r3 = opTk }
        if sgn then
          EmitLoadImmArm32(9, 1)
        else
          EmitLoadImmArm32(9, 0);
        EmitI32($E92D0200);                           { push {r9} (isCompare, 5th arg) }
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
        EmitI32($E28DD004);                           { add sp, sp, #4 }
      end;

    else
      Error('target arm32: IR op not yet supported: ' + IROpName(IRKind[node]));
  end;
end;

procedure IREmitMachineCodeArm32;
var i, lblId, pos, targetOffset, f, si, classIdx, sz, procIdx: Integer;
    tk: TTypeKind;
    LabelFixupCount: Integer;
begin
  { Clear only this body's labels ([0, IRLabelCount) — see IREmitMachineCode). }
  for i := 0 to IRLabelCount - 1 do
    LabelPositions[i] := -1;
  LabelFixupCount := 0;
  LabelAddrFixCount := 0;

  { Carve this body's alloca base slot and record where the expression stack
    starts. One word, only when the body actually contains an IR_ALLOCA, so a
    body without one is byte-identical to before. FrameSize is still mutable
    here and the prologue reads it afterwards -- the same hook the aarch64 and
    riscv32 arms use. Locals sit at NEGATIVE offsets from fp on every target
    (ast_syminfer sets Offset := -FrameSize). }
  Arm32AllocaBaseOff := 0;
  for i := 0 to IRCount - 1 do
    if (IRKind[i] = IR_ALLOCA) and (Arm32AllocaBaseOff = 0) then
    begin
      FrameSize := AlignTo(FrameSize + 4, 4);
      Arm32AllocaBaseOff := -FrameSize;
      EmitLoadImmArm32(9, Arm32AllocaBaseOff);
      EmitI32($E08B9009);   { add r9, fp, r9 }
      EmitI32($E589D000);   { str sp, [r9] }
    end;

  { Nil-init hidden owning locals synthesised for materialised managed-string
    arguments. They are created during this body's IR lowering, after the
    parser's prologue zero-init pass, so they would otherwise hold stale stack
    bytes; an early-exit / epilogue cleanup would then DecRef garbage and
    segfault. Main-program temps are skGlobal (BSS, already zeroed); only
    skLocal needs it. Mirrors the x86-64 path in IREmitMachineCode. }
  if CurProc >= 0 then
    for i := Procs[CurProc].ScopeBase to SymCount - 1 do
      if SymIsHiddenArgTemp[i] and (Syms[i].Kind = skLocal) then
      begin
        if (Syms[i].TypeKind = tyRecord) and not Syms[i].IsArray and
           (RecSize(SymTR[i].RecId) > TARGET_PTR_SIZE) then
        begin
          { Managed-record temp: zero the full record (PXXMemZero) so every
            managed field starts nil, not just the first pointer-sized slot. }
          EmitLoadImmArm32(0, Syms[i].Offset);
          EmitI32($E08B0000);    { add r0, fp, r0 (dest) }
          EmitLoadImmArm32(1, RecSize(SymTR[i].RecId));   { r1 = count }
          procIdx := FindHeapHelperOrRefuse('PXXMemZero', 'arm32');
          EmitCallProc(procIdx);
        end
        else if (not Syms[i].IsArray) and
                (TypeStorageSize(Syms[i].TypeKind, SymTR[i].RecId) > 4) and
                (TypeStorageSize(Syms[i].TypeKind, SymTR[i].RecId) <= 16) then
          { WIDER than a register: a 16-byte promo temp {tag, payload} is
            zero only through this prologue store (the negative wide literal
            `-2**70` lowers to `0 - x` over a FRESH temp), and one register's
            store left the payload as stack garbage. See the riscv32 walker. }
          EmitZeroLocalSlotForTarget(i, TypeStorageSize(Syms[i].TypeKind, SymTR[i].RecId))
        else
        begin
          EmitI32($E3A00000);    { mov r0, #0 }
          EmitStoreVarArm32(i);  { str r0, [fp+off] }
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
          IREmitNodeArm32(IRA[i]);                   { r0 = target address }
          EmitI32($E12FFF10);                        { bx r0 }
        end;

      IR_JUMP:
        begin
          lblId := IRA[i];
          if LabelPositions[lblId] <> -1 then
            EmitAsmArm32(['b %', LabelPositions[lblId] - CodeLen])
          else
          begin
            if LabelFixupCount >= MAX_IR then Error('label fixup overflow');
            LabelFixupPos[LabelFixupCount] := CodeLen;
            LabelFixupTarget[LabelFixupCount] := lblId;
            Inc(LabelFixupCount);
            EmitAsmArm32('b 8');
          end;
        end;

      IR_JUMP_IF_FALSE:
        begin
          lblId := IRA[i];
          IREmitNodeArm32(IRB[i]); { condition -> r0 (r1:r0 if 64-bit) }
          { A 64-bit condition is r1:r0, so `cmp r0, #0` ignores the HIGH half and a
            nonzero value whose low word is zero tested as FALSE
            (bug-32bit-truthiness-high-half). `orrs` ORs both halves and sets the
            flags, so Z is set iff the whole 64-bit value is zero. }
          if Is64BitArm32(IntToTypeKind(IRTk[IRB[i]])) then
            EmitI32($E1900001)   { orrs r0, r0, r1 — raw: the text emitter has no `orrs` }
          else
            EmitAsmArm32('cmp r0, #0');
          if LabelPositions[lblId] <> -1 then
            EmitAsmArm32(['beq %', LabelPositions[lblId] - CodeLen])
          else
          begin
            if LabelFixupCount >= MAX_IR then Error('label fixup overflow');
            LabelFixupPos[LabelFixupCount] := CodeLen;
            LabelFixupTarget[LabelFixupCount] := lblId;
            Inc(LabelFixupCount);
            EmitAsmArm32('beq 8');
          end;
        end;

      IR_CALL:
        begin
          if IRIVal[i] = 1 then
            IREmitNodeArm32(i);
        end;

      IR_CALL_IND:
        begin
          if IRStmtRoot[i] then
            IREmitNodeArm32(i);
        end;

      IR_VIRTUAL_CALL:
        begin
          if IRStmtRoot[i] then
            IREmitNodeArm32(i);
        end;

      IR_EXC_ENTER:
        begin
          lblId := IRA[i];
          EmitI32($E24DD030);                                         { sub sp, sp, #48 }
          EmitStatusSlotAddr(1, BSS_EXC_TOP);
          EmitI32($E5912000);                                         { ldr r2, [r1] }
          EmitI32($E58D2000);                                         { str r2, [sp] }
          EmitI32($E1A0200D);                                         { mov r2, sp }
          EmitI32($E5812000);                                         { str r2, [r1] }
          EmitI32($E28D0008);                                         { add r0, sp, #8 }
          IREmitCodeCall(ExcSetJmpAddr);                                                { bl ExcSetJmpAddr }
          EmitI32($E3500000);                                         { cmp r0, #0 }
          if LabelPositions[lblId] <> -1 then
            EmitI32($1A000000 or ((((LabelPositions[lblId] - CodeLen) div 4) - 2) and $00ffffff)) { bne label }
          else
          begin
            if LabelFixupCount >= MAX_IR then Error('label fixup overflow');
            LabelFixupPos[LabelFixupCount] := CodeLen;
            LabelFixupTarget[LabelFixupCount] := lblId;
            Inc(LabelFixupCount);
            EmitI32($1A000000);
          end;
        end;

      IR_EXC_LEAVE:
        begin
          IREmitLeaveExceptionFramesArm32(IRA[i]);
        end;

      IR_RAISE:
        begin
          if IRA[i] <> -1 then
          begin
            IREmitNodeArm32(IRA[i]);                                  { result in r0 }
            EmitStatusSlotAddr(1, BSS_EXC_OBJ);
            EmitI32($E5810000);                                       { str r0, [r1] }
            classIdx := Integer(IRIVal[i]);
            EmitLoadImmArm32(0, classIdx);                            { r0 = classIdx }
            EmitStatusSlotAddr(1, BSS_EXC_CLS);
            EmitI32($E5810000);                                       { str r0, [r1] }
          end;
          IREmitCodeCall(ExcRaiseAddr);                                                 { bl ExcRaiseAddr }
        end;

      IR_EXC_STORE:
        begin
          si := IRA[i];
          tk := Syms[si].TypeKind;
          sz := TypeSlotSize(tk);
          EmitStatusSlotAddr(1, IRExcStoreSlot(i));
          EmitI32($E5910000);                                         { ldr r0, [r1] }
          EmitStoreVarArm32(si);
        end;

      IR_EXC_MATCH:
        begin
          lblId := IRA[i];
          EmitStatusSlotAddr(1, BSS_EXC_CLS);
          EmitI32($E5910000);                                         { ldr r0, [r1] }
          EmitLoadImmArm32(1, Integer(IRIVal[i]));                    { r1 = expected }
          EmitI32($E1500001);                                         { cmp r0, r1 }
          if LabelPositions[lblId] <> -1 then
            EmitI32($1A000000 or ((((LabelPositions[lblId] - CodeLen) div 4) - 2) and $00ffffff)) { bne label }
          else
          begin
            if LabelFixupCount >= MAX_IR then Error('label fixup overflow');
            LabelFixupPos[LabelFixupCount] := CodeLen;
            LabelFixupTarget[LabelFixupCount] := lblId;
            Inc(LabelFixupCount);
            EmitI32($1A000000);
          end;
        end;

      IR_EXC_MATCH_HIT:
        begin
          lblId := IRA[i];
          EmitStatusSlotAddr(1, BSS_EXC_CLS);
          EmitI32($E5910000);                                         { ldr r0, [r1] }
          EmitLoadImmArm32(1, Integer(IRIVal[i]));                    { r1 = expected }
          EmitI32($E1500001);                                         { cmp r0, r1 }
          if LabelPositions[lblId] <> -1 then
            EmitI32($0A000000 or ((((LabelPositions[lblId] - CodeLen) div 4) - 2) and $00ffffff)) { beq label }
          else
          begin
            if LabelFixupCount >= MAX_IR then Error('label fixup overflow');
            LabelFixupPos[LabelFixupCount] := CodeLen;
            LabelFixupTarget[LabelFixupCount] := lblId;
            Inc(LabelFixupCount);
            EmitI32($0A000000);
          end;
        end;

      IR_EXC_PARK:
        begin
          IREmitNodeArm32(IRA[i]);                                    { result in r0 }
          EmitStatusSlotAddr(1, IRExcStoreSlot(i));
          EmitI32($E5810000);                                         { str r0, [r1] }
        end;

      IR_EXC_CLEAR:
        begin
          EmitI32($E3A00000);                                         { mov r0, #0 }
          EmitStatusSlotAddr(1, BSS_EXC_OBJ);
          EmitI32($E5810000);                                         { str r0, [r1] }
          EmitStatusSlotAddr(1, BSS_EXC_CLS);
          EmitI32($E5810000);                                         { str r0, [r1] }
          EmitStatusSlotAddr(1, BSS_EXC_ADDR);
          EmitI32($E5810000);                                         { str r0, [r1] }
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
              EmitLoadImmArm32(9, Syms[si].Offset);
              EmitI32($E08B9009);                 { add r9, fp, r9 }
              EmitI32($E3A00000);                 { mov r0, #0 }
              EmitI32($E5890000);                 { str r0, [r9]  (pointer width) }
            end
            else if sz > 0 then
            begin
              EmitLoadImmArm32(0, Syms[si].Offset);
              EmitI32($E08B0000);                 { add r0, fp, r0 (dest) }
              EmitLoadImmArm32(1, sz);            { r1 = count }
              procIdx := FindHeapHelperOrRefuse('PXXMemZero', 'arm32');
              EmitI32($E92D000C);                 { push {r2,r3} }
              EmitCallProc(procIdx);
              EmitI32($E8BD000C);                 { pop {r2,r3} }
            end;
          end;
        end;

      IR_STORE_SYM, IR_WRITE, IR_WRITELN:
        IREmitNodeArm32(i);

      IR_IO_LOCK:
        IREmitCodeCall(IOLockAddr);                                                   { bl io-lock }

      IR_IO_UNLOCK:
        IREmitCodeCall(IOUnlockAddr);                                                 { bl io-unlock }

      else
        { A value node does nothing at statement level -- the parent that
          consumes it emits it, and emitting it here too runs its whole subtree
          TWICE. The list of value kinds used to be enumerated per backend, in
          five copies that drifted apart (8 of 24 kinds disagreed); it is now
          IRKindIsStatement in ir.inc, which is the x86-64 allowlist hoisted.
          x86-64 has no catch-all here and so never had this class of bug. }
        if IRKindIsStatement(IRKind[i]) then
          IREmitNodeArm32(i);
    end;
  end;

  for f := 0 to LabelFixupCount - 1 do
  begin
    lblId := LabelFixupTarget[f];
    pos := LabelFixupPos[f];
    targetOffset := LabelPositions[lblId];
    if targetOffset = -1 then Error('Unresolved forward jump in ARM32 IR codegen');
    if Code[pos+3] = $EA then
      Patch32(pos, $EA000000 or ((((targetOffset - pos) div 4) - 2) and $00ffffff))
    else if Code[pos+3] = $0A then
      Patch32(pos, $0A000000 or ((((targetOffset - pos) div 4) - 2) and $00ffffff))
    else if Code[pos+3] = $1A then
      Patch32(pos, $1A000000 or ((((targetOffset - pos) div 4) - 2) and $00ffffff))
    else
      Error('target arm32: invalid instruction at label fixup');
  end;

  { The &&label deltas. Their own loop, because the word being patched carries
    no opcode for the loop above to recognise. See LabelAddrFix* in defs.inc. }
  for f := 0 to LabelAddrFixCount - 1 do
  begin
    lblId := LabelAddrFixTarget[f];
    pos := LabelAddrFixPos[f];
    targetOffset := LabelPositions[lblId];
    if targetOffset = -1 then Error('Unresolved &&label in ARM32 IR codegen');
    { pos is the literal's own offset; the `add r0, pc, r0' four bytes later
      reads PC as pos+4+8. }
    Patch32(pos, targetOffset - (pos + 12));
  end;
end;
