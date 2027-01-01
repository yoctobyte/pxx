{ SPDX-License-Identifier: MPL-2.0 }
{ ===== IR -> RISC-V 32-bit machine code (cross target) ===== }

procedure EmitLoadImmRISCV32(rd: Integer; v: Int32);
var
  lo, hi: Integer;
begin
  if (v >= -2048) and (v <= 2047) then
  begin
    rv32_addi(rd, reg_zero, v);
  end
  else
  begin
    lo := v and $FFF;
    hi := v - lo;
    if (v and $800) <> 0 then
      { addi sign-extends its 12-bit field, so lui must carry the borrow back.
        For v near INT32_MAX that carry lands ON $80000000, which is not an
        Int32 -- but it IS the bit pattern lui wants, since lui takes the upper
        20 bits of a 32-bit word and has no notion of sign. Low32 says so. }
      hi := Low32(Int64(hi) + $1000);
    rv32_lui(rd, hi);
    if lo <> 0 then
      rv32_addi(rd, rd, lo);
  end;
end;

function FitsImm12RISCV32(v: Integer): Boolean;
begin
  Result := (v >= -2048) and (v <= 2047);
end;

{ rd = rd + v for any v; tmp is written when v is past addi's 12 bits, which
  rv32_addi does not check: an array whose low bound was past +-2047 was
  addressed 4 KB blocks away from its storage, over whatever was there
  bug-a-riscv32-an-array-with-a-large-low-bound-is-addressed-wrongly }
procedure EmitAddImmRISCV32(rd, tmp, v: Integer);
begin
  if v = 0 then Exit;
  if FitsImm12RISCV32(v) then
    rv32_addi(rd, rd, v)
  else
  begin
    EmitLoadImmRISCV32(tmp, v);
    rv32_add(rd, rd, tmp);
  end;
end;

procedure EmitFrameAddrRISCV32(rd: Integer; off: Integer);
{ rd = s0 + off. One addi when the offset fits addi's signed 12 bits, which is
  every slot in a frame under 2 KiB; the li+add pair it replaces cost two
  instructions on every local access, ~13% of a measured ESP32-C3 image. }
begin
  if FitsImm12RISCV32(off) then
    rv32_addi(rd, reg_s0, off)
  else
  begin
    EmitLoadImmRISCV32(rd, off);
    rv32_add(rd, reg_s0, rd);
  end;
end;

{ The placeholder EmitDataRef/EmitGlobRef just wrote becomes the lui; the
  fixup keeps its CodePos and is flagged as a pair. }
procedure RvLuiOverPlaceholder(rd: Integer);
var w: Cardinal;
begin
  w := (Cardinal(rd and 31) shl 7) or $37;            { lui rd, 0 }
  Code[CodeLen - 4] := Byte(w and $FF);
  Code[CodeLen - 3] := Byte((w shr 8) and $FF);
  Code[CodeLen - 2] := Byte((w shr 16) and $FF);
  Code[CodeLen - 1] := Byte((w shr 24) and $FF);
end;

procedure RvHiLoFinish(rd: Integer);
begin
  RvLuiOverPlaceholder(rd);
  rv32_addi(rd, rd, 0);
end;

procedure EmitLoadDataRefRISCV32(rd: Integer; dataOff: Integer);
begin
  if RvHiLoRefs then
  begin
    EmitDataRef(dataOff);
    FixupHiLo[FixCount - 1] := True;
    RvHiLoFinish(rd);
    Exit;
  end;
  { Load 32-bit literal at PC-relative offset }
  RvAlignLiteral;
  rv32_auipc(rd, 0);
  rv32_jal(reg_zero, 8);
  EmitDataRef(dataOff);
  rv32_lw(rd, rd, 8);
end;

procedure EmitLoadGlobAddrRISCV32(rd: Integer; bssOff: Integer);
{ Same inline-literal trick, but the 32-bit slot is a BSS absolute address
  patched by the ELF writer. }
begin
  if RvHiLoRefs then
  begin
    EmitGlobRef(bssOff);
    GlobFixHiLo[GlobFixCount - 1] := True;
    RvHiLoFinish(rd);
    Exit;
  end;
  RvAlignLiteral;
  rv32_auipc(rd, 0);
  rv32_jal(reg_zero, 8);
  EmitGlobRef(bssOff);
  rv32_lw(rd, rd, 8);
end;

procedure EmitSignalRuntimeRISCV32;
{ Libc-free signal support, riscv32 Linux (feature-signal-handlers; x86-64 =
  b336, aarch64 = b370). riscv follows the SAME contract as arm64, not x86-64:

  - **No SA_RESTORER.** riscv does not define __ARCH_HAS_SA_RESTORER, so the
    kernel struct sigaction is { handler, flags, mask } — no restorer field.
    On ILP32 that means handler@0, flags@4, **mask@8** (16 bytes total). The
    kernel points ra at its own vdso rt_sigreturn trampoline, so `ret` out of
    the handler reaches it.
  - **ra must be framed across the hook call** (jalr clobbers it), exactly as
    aarch64 frames x30.

  Clobbering callee-saved regs in the handler is safe: the kernel restores the
  whole register file from the ucontext at rt_sigreturn.
  Syscalls (generic table, same as arm64): rt_sigaction=134, getpid=172,
  kill=129; sigsetsize = 8. Handler ABI: a0 = signal number. }
var jmpOver, dispatchAt, bOut1, bDfl, jOut, outAt, adrDelta, bNoSi, jSt, altQFail, altKeep: Integer;
begin
  jmpOver := CodeLen; rv32_jal(reg_zero, 8);      { b .end (patched below) }

  { --- dispatch (SA_SIGINFO ABI: a0 = sig, a1 = siginfo_t*, a2 = ucontext_t*) --- }
  SigDispatchAddr := CodeLen;
  dispatchAt := CodeLen;
  rv32_addi(reg_sp, reg_sp, -16);
  rv32_sw(reg_ra, reg_sp, 12);                    { ra = kernel trampoline }
  rv32_sw(reg_s0, reg_sp, 8);                     { s0 holds the sig across syscalls }

  { Park si_code / si_addr / ucontext* while the kernel's argument registers are
    still live — the hook is a parameterless Pascal proc (unchanged ABI), so the
    slots are how it learns anything about the fault.

    siginfo_t is { si_signo(0), si_errno(4), si_code(8), union }. The union is
    pointer-aligned, so on ILP32 the preamble is NOT padded and si_addr sits at
    **12**, not 16 as on the 64-bit targets. si_code is read as one word and
    __pxxSigCode is typed Integer (32-bit signed, the field's true width), so
    unlike x86-64 there is no sign word to synthesize — which is exactly why the
    intrinsic was retyped before this target landed. a1 nil is defensive only. }
  EmitLoadGlobAddrRISCV32(reg_t1, BSS_SIG_NUM);
  rv32_sw(reg_a0, reg_t1, 0);
  EmitLoadGlobAddrRISCV32(reg_t1, BSS_SIG_CTX);
  rv32_sw(reg_a2, reg_t1, 0);
  EmitLoadGlobAddrRISCV32(reg_t1, BSS_SIG_INFO);
  rv32_sw(reg_a1, reg_t1, 0);                     { siginfo*, for SA_SIGINFO C handlers }
  bNoSi := CodeLen; rv32_beq(reg_a1, reg_zero, 0);  { -> .nosi (patched) }
  rv32_lw(reg_t0, reg_a1, 8);                     { si_code }
  rv32_lw(reg_t2, reg_a1, 12);                    { si_addr (ILP32 offset) }
  jSt := CodeLen; rv32_jal(reg_zero, 0);          { -> .st (patched) }
  { .nosi }
  Patch32(bNoSi, EncodeRISCVBEQ(reg_a1, reg_zero, CodeLen - bNoSi));
  rv32_addi(reg_t0, reg_zero, 0);
  rv32_addi(reg_t2, reg_zero, 0);
  { .st }
  Patch32(jSt, EncodeRISCVJAL(reg_zero, CodeLen - jSt));
  EmitLoadGlobAddrRISCV32(reg_t1, BSS_SIG_CODE);
  rv32_sw(reg_t0, reg_t1, 0);
  EmitLoadGlobAddrRISCV32(reg_t1, BSS_SIG_ADDR);
  rv32_sw(reg_t2, reg_t1, 0);

  { bounds: (unsigned)(sig-1) < 64 }
  rv32_addi(reg_t2, reg_a0, -1);
  rv32_sltiu(reg_t0, reg_t2, 64);
  bOut1 := CodeLen; rv32_beq(reg_t0, reg_zero, 0); { out of range -> .out (patched) }
  rv32_slli(reg_t2, reg_t2, 3);                   { *8: slot stride (table is 64*8 on every target) }
  EmitLoadGlobAddrRISCV32(reg_t1, BSS_SIG_HOOKS);
  rv32_add(reg_t1, reg_t1, reg_t2);
  rv32_lw(reg_t0, reg_t1, 0);                     { t0 = hook }
  bDfl := CodeLen; rv32_beq(reg_t0, reg_zero, 0);  { no hook -> .dfl (patched) }
  rv32_jalr(reg_ra, reg_t0, 0);                   { call the Pascal hook; returning resumes }
  { .out }
  outAt := CodeLen;
  Patch32(bOut1, EncodeRISCVBEQ(reg_t0, reg_zero, outAt - bOut1));
  rv32_lw(reg_ra, reg_sp, 12);
  rv32_lw(reg_s0, reg_sp, 8);
  rv32_addi(reg_sp, reg_sp, 16);
  rv32_jalr(reg_zero, reg_ra, 0);                 { ret -> vdso trampoline -> rt_sigreturn }
  { .dfl: no hook — revert to SIG_DFL and re-raise, so an unhandled signal
    still terminates with proper killed-by-signal status. }
  Patch32(bDfl, EncodeRISCVBEQ(reg_t0, reg_zero, CodeLen - bDfl));
  rv32_addi(reg_s0, reg_a0, 0);                   { s0 = sig }
  EmitLoadGlobAddrRISCV32(reg_t1, BSS_SIG_SCRATCH);
  rv32_sw(reg_zero, reg_t1, 0);                   { handler = SIG_DFL }
  rv32_sw(reg_zero, reg_t1, 4);                   { flags   = 0 }
  rv32_sw(reg_zero, reg_t1, 8);                   { mask lo (NO restorer slot on riscv) }
  rv32_sw(reg_zero, reg_t1, 12);                  { mask hi }
  rv32_addi(reg_a0, reg_s0, 0);                   { a0 = sig }
  rv32_addi(reg_a1, reg_t1, 0);                   { a1 = act }
  rv32_addi(reg_a2, reg_zero, 0);                 { a2 = oldact }
  rv32_addi(reg_a3, reg_zero, 8);                 { a3 = sigsetsize }
  rv32_addi(reg_a7, reg_zero, 134);               { rt_sigaction }
  EmitI32($00000073);                             { ecall }
  rv32_addi(reg_a7, reg_zero, 172);               { getpid }
  EmitI32($00000073);                             { ecall -> a0 = pid }
  rv32_addi(reg_a1, reg_s0, 0);                   { a1 = sig }
  rv32_addi(reg_a7, reg_zero, 129);               { kill }
  EmitI32($00000073);                             { ecall }
  jOut := CodeLen; rv32_jal(reg_zero, 0);
  Patch32(jOut, EncodeRISCVJAL(reg_zero, outAt - jOut));   { .dfl tail -> the shared epilogue }

  { --- sethook (a0 = sig, a1 = handler), falls through into install --- }
  SigSetHookAddr := CodeLen;
  rv32_addi(reg_t2, reg_a0, -1);
  rv32_andi(reg_t2, reg_t2, 63);                  { keep the store in-table }
  rv32_slli(reg_t2, reg_t2, 3);
  EmitLoadGlobAddrRISCV32(reg_t1, BSS_SIG_HOOKS);
  rv32_add(reg_t1, reg_t1, reg_t2);
  rv32_sw(reg_a1, reg_t1, 0);

  { --- install (a0 = sig): sigaction{dispatch, SA_RESTART, mask=0} --- }
  SigInstallAddr := CodeLen;
  rv32_addi(reg_t2, reg_a0, 0);                   { t2 = sig (syscalls clobber a0) }
  { sigaltstack(2) FIRST, then SA_ONSTACK in the flags below — neither works
    alone. Without both, a stack-overflow SIGSEGV is unhandleable: the fault
    happens BECAUSE there is no stack left, so the kernel cannot push a signal
    frame onto the faulting stack and kills the process outright. Measured
    before this: exit 139 with the hook never entered
    (bug-a-four-hosted-targets-install-signal-handlers-without-an-altstack).

    stack_t here is { ss_sp(4), ss_flags(4), ss_size(4) }. riscv shares the
    GENERIC syscall table with arm64, so sigaltstack is 132 — not i386/arm32's
    186. Only a0 changes across an ecall, so t2 (the signal number) and t3
    survive it. Hosted only: this stub is not emitted under --esp-profile=bare,
    where there is no OS to deliver a signal at all. }
  { QUERY FIRST, as the other hosted targets: register pxx's stack only when
    the thread has none (ss_flags SS_DISABLE, bit 1), so a C program's own
    sigaltstack survives a later sigaction().
    bug-a-the-signal-runtime-owns-the-alternate-stack-a-c-program-sets }
  EmitLoadGlobAddrRISCV32(reg_t3, BSS_SIG_ALTSS);
  rv32_addi(reg_a0, reg_zero, 0);                 { a0 = new = nil }
  rv32_addi(reg_a1, reg_t3, 0);                   { a1 = old = &ss }
  rv32_addi(reg_a7, reg_zero, 132);               { sigaltstack (query) }
  EmitI32($00000073);                             { ecall }
  altQFail := CodeLen; rv32_bne(reg_a0, reg_zero, 0);   { query failed: register (patched) }
  rv32_lw(reg_t4, reg_t3, 4);                     { ss_flags }
  rv32_andi(reg_t4, reg_t4, 2);                   { SS_DISABLE? }
  altKeep := CodeLen; rv32_beq(reg_t4, reg_zero, 0);    { a stack is set: keep it (patched) }
  Patch32(altQFail, EncodeRISCVBNE(reg_a0, reg_zero, CodeLen - altQFail));
  EmitLoadGlobAddrRISCV32(reg_t3, BSS_SIG_ALTSS);
  EmitLoadGlobAddrRISCV32(reg_t4, BSS_SIG_ALTSTK);
  rv32_sw(reg_t4, reg_t3, 0);                     { ss_sp = base of the buffer }
  rv32_sw(reg_zero, reg_t3, 4);                   { ss_flags = 0 }
  EmitLoadImmRISCV32(reg_t4, SIG_ALTSTACK_SIZE);
  rv32_sw(reg_t4, reg_t3, 8);                     { ss_size }
  rv32_addi(reg_a0, reg_t3, 0);                   { a0 = new }
  rv32_addi(reg_a1, reg_zero, 0);                 { a1 = old = nil }
  rv32_addi(reg_a7, reg_zero, 132);               { sigaltstack }
  EmitI32($00000073);                             { ecall }
  Patch32(altKeep, EncodeRISCVBEQ(reg_t4, reg_zero, CodeLen - altKeep));
  EmitLoadGlobAddrRISCV32(reg_t1, BSS_SIG_SCRATCH);
  { t0 = absolute address of dispatch, PC-relative (auipc+addi) }
  rv32_auipc(reg_t0, 0);
  adrDelta := dispatchAt - (CodeLen - 4);         { auipc leaves t0 = its own PC }
  if (adrDelta < -2048) or (adrDelta > 2047) then
    Error('compiler error: signal dispatch stub out of addi range (riscv32)');
  rv32_addi(reg_t0, reg_t0, adrDelta);
  rv32_sw(reg_t0, reg_t1, 0);                     { handler = dispatch }
  { rv32_lui takes the VALUE with its low 12 bits clear (EmitUType masks with
    $FFFFF000), not the 20-bit field. This line used to pass $18000 under a
    comment saying "lui imm = val>>12", which loaded $00018000: riscv32 never
    set SA_RESTART or SA_ONSTACK, the handler ran on the faulting stack, and a
    stack overflow killed the process -- blamed on qemu for three months.
    Measured by reading the action back: flags $00018004.
    bug-a-riscv32-sa-onstack-has-no-effect-under-qemu }
  rv32_lui(reg_t0, $18000000);                    { SA_RESTART|SA_ONSTACK }
  rv32_addi(reg_t0, reg_t0, 4);                   { ...or SA_SIGINFO -> $18000004 }
  { SA_SIGINFO ($04) is what makes the kernel pass siginfo_t*/ucontext_t* in
    a1/a2 — without it the fault CAUSE is unknowable (si_code is the only
    carrier; see BSS_SIG_CODE). Like arm64 and unlike i386/arm32, riscv has no
    SA_RESTORER and the kernel picks the frame itself, so there is no restorer
    to flip alongside this flag. }
  rv32_sw(reg_t0, reg_t1, 4);                     { flags }
  rv32_sw(reg_zero, reg_t1, 8);                   { mask lo }
  rv32_sw(reg_zero, reg_t1, 12);                  { mask hi }
  rv32_addi(reg_a0, reg_t2, 0);                   { a0 = sig }
  rv32_addi(reg_a1, reg_t1, 0);                   { a1 = act }
  rv32_addi(reg_a2, reg_zero, 0);
  rv32_addi(reg_a3, reg_zero, 8);
  rv32_addi(reg_a7, reg_zero, 134);               { rt_sigaction }
  EmitI32($00000073);                             { ecall }
  rv32_jalr(reg_zero, reg_ra, 0);                 { ret }

  Patch32(jmpOver, EncodeRISCVJAL(reg_zero, CodeLen - jmpOver));
end;

procedure IREmitLeaveExceptionFramesRISCV32(count: Integer);
var i: Integer;
begin
  for i := 1 to count do
  begin
    rv32_lw(reg_t2, reg_sp, 0);                   { prev EXC_TOP }
    EmitLoadGlobAddrRISCV32(reg_t1, BSS_EXC_TOP);
    rv32_sw(reg_t2, reg_t1, 0);
    rv32_addi(reg_sp, reg_sp, EXC_FRAME_SIZE_RV32);
  end;
end;

procedure EmitSizedLoadAtRISCV32(rd, rs, off: Integer; sz: Integer; sgn: Boolean);
{ off must fit the signed 12-bit field; callers check with FitsImm12RISCV32 }
begin
  if sz = 1 then
  begin
    if sgn then rv32_lb(rd, rs, off) else rv32_lbu(rd, rs, off);
  end
  else if sz = 2 then
  begin
    if sgn then rv32_lh(rd, rs, off) else rv32_lhu(rd, rs, off);
  end
  else
    rv32_lw(rd, rs, off);
end;

procedure EmitSizedStoreAtRISCV32(rs2, rs1, off: Integer; sz: Integer);
begin
  if sz = 1 then
    rv32_sb(rs2, rs1, off)
  else if sz = 2 then
    rv32_sh(rs2, rs1, off)
  else
    rv32_sw(rs2, rs1, off);
end;

{ A global of at most one word, loaded or stored with %lo folded into the
  access: `lui t0, %hi(x); lw a0, %lo(x)(t0)` -- 8 bytes where the address
  pair plus the access is 12. Not for two-word values: %lo(x+4) under
  %hi(x) is wrong when the +4 carries into bit 12. }
procedure RvGlobLoadHiLo(rd, bssOff, sz: Integer; sgn: Boolean);
begin
  Inc(RvcHoldDepth);   { the access carries the LO12 relocation: 4 bytes }
  EmitGlobRef(bssOff);
  GlobFixHiLo[GlobFixCount - 1] := True;
  RvLuiOverPlaceholder(reg_t0);
  EmitSizedLoadAtRISCV32(rd, reg_t0, 0, sz, sgn);
  Dec(RvcHoldDepth);
end;

procedure RvGlobStoreHiLo(rs, bssOff, sz: Integer);
begin
  Inc(RvcHoldDepth);   { the access carries the LO12 relocation: 4 bytes }
  EmitGlobRef(bssOff);
  GlobFixHiLo[GlobFixCount - 1] := True;
  GlobFixLoStore[GlobFixCount - 1] := True;
  RvLuiOverPlaceholder(reg_t0);
  EmitSizedStoreAtRISCV32(rs, reg_t0, 0, sz);
  Dec(RvcHoldDepth);
end;


procedure EmitSizedLoadRISCV32(rd, rs: Integer; sz: Integer; sgn: Boolean);
begin
  EmitSizedLoadAtRISCV32(rd, rs, 0, sz, sgn);
end;

procedure EmitSizedStoreRISCV32(rs2, rs1: Integer; sz: Integer);
begin
  EmitSizedStoreAtRISCV32(rs2, rs1, 0, sz);
end;

function Is64BitRISCV32(tk: TTypeKind): Boolean; forward;

function LeafLoadSymFoldsRISCV32(idx: Integer): Boolean;
{ An IR_LOAD_SYM that takes EmitLoadVarRISCV32's one-instruction off(s0) path:
  a by-value frame local of at most one word. Its load writes the destination
  register and nothing else -- no t0, no stack -- which is what lets a binop
  skip spilling its left operand around it. Mirrors IR_LOAD_SYM's dispatch. }
var tk: TTypeKind;
begin
  Result := False;
  if (idx < 0) or (Syms[idx].Kind = skGlobal) then Exit;
  if (Syms[idx].Kind = skParam) and Syms[idx].IsRef then Exit;
  tk := Syms[idx].TypeKind;
  if (tk = tyVariant) or Is64BitRISCV32(tk) then Exit;
  if (tk = tyRecord) and not Syms[idx].IsArray and
     (RecSize(Syms[idx].RecName) > 4) and (RecSize(Syms[idx].RecName) <= 8) then Exit;
  Result := FitsImm12RISCV32(Syms[idx].Offset);
end;

procedure EmitLoadVarToRegRISCV32(rd, idx: Integer);
{ EmitLoadVarRISCV32's off(s0) arm into any register; only for a symbol
  LeafLoadSymFoldsRISCV32 accepts. }
var tk: TTypeKind; sz: Integer;
begin
  tk := Syms[idx].TypeKind;
  sz := TypeSlotSize(tk);
  if Syms[idx].IsArray and (Syms[idx].ArrLen = -1) then sz := TARGET_PTR_SIZE;
  EmitSizedLoadAtRISCV32(rd, reg_s0, Syms[idx].Offset, sz, TypeSigned(tk));
end;

procedure EmitLoadVarRISCV32(idx: Integer);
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
    if RvHiLoRefs and (sz <= 4) then
      RvGlobLoadHiLo(reg_a0, Syms[idx].Offset, sz, sgn)
    else
    begin
      EmitLoadGlobAddrRISCV32(reg_t0, Syms[idx].Offset);
      EmitSizedLoadRISCV32(reg_a0, reg_t0, sz, sgn);
    end;
  end
  else
  begin
    { Local variable offset relative to frame pointer s0. A slot within reach
      of the 12-bit field is addressed as off(s0) directly: one instruction
      for a plain local, two for a var param (load the pointer, then through
      it), against three and four through a materialised address. }
    if FitsImm12RISCV32(Syms[idx].Offset) then
    begin
      if (Syms[idx].Kind = skParam) and Syms[idx].IsRef then
      begin
        rv32_lw(reg_t0, reg_s0, Syms[idx].Offset);
        EmitSizedLoadRISCV32(reg_a0, reg_t0, sz, sgn);
      end
      else
        EmitSizedLoadAtRISCV32(reg_a0, reg_s0, Syms[idx].Offset, sz, sgn);
      Exit;
    end;
    EmitFrameAddrRISCV32(reg_t0, Syms[idx].Offset);
    if (Syms[idx].Kind = skParam) and Syms[idx].IsRef then
      rv32_lw(reg_t0, reg_t0, 0);
    EmitSizedLoadRISCV32(reg_a0, reg_t0, sz, sgn);
  end;
end;

procedure EmitStoreVarRISCV32(idx: Integer);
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
    if RvHiLoRefs and (sz <= 4) then
      RvGlobStoreHiLo(reg_a0, Syms[idx].Offset, sz)
    else
    begin
      EmitLoadGlobAddrRISCV32(reg_t0, Syms[idx].Offset);
      EmitSizedStoreRISCV32(reg_a0, reg_t0, sz);
    end;
  end
  else
  begin
    { the same off(s0) fold as EmitLoadVarRISCV32 }
    if FitsImm12RISCV32(Syms[idx].Offset) then
    begin
      if (Syms[idx].Kind = skParam) and Syms[idx].IsRef then
      begin
        rv32_lw(reg_t0, reg_s0, Syms[idx].Offset);
        EmitSizedStoreRISCV32(reg_a0, reg_t0, sz);
      end
      else
        EmitSizedStoreAtRISCV32(reg_a0, reg_s0, Syms[idx].Offset, sz);
      Exit;
    end;
    EmitFrameAddrRISCV32(reg_t0, Syms[idx].Offset);
    if (Syms[idx].Kind = skParam) and Syms[idx].IsRef then
      rv32_lw(reg_t0, reg_t0, 0);
    EmitSizedStoreRISCV32(reg_a0, reg_t0, sz);
  end;
end;

{ ===== FROZEN-STRING LENGTH PREFIX, riscv32 =====
  The width-aware quartet, so the prefix size is decided by a KIND rather than
  spelled as a literal 8 at each site. Same shape as arm32's and aarch64's, and
  it is the ARM32 one this follows: riscv32 is 32-bit, so the WIDE prefix is
  TWO stores -- the low word and an explicit zero high word -- exactly as
  EmitFrozenStoreRISCV32 already wrote it by hand. A copyist working from the
  aarch64 helper would emit ONE store here and leave the high word holding
  whatever the slot had, which on a reused frame is a length in the billions.

  Where riscv32 is SIMPLER than arm32: it has a zero register, so the wide
  store needs no scratch register to hold the zero and no caller has to reserve
  one. That is why this quartet's store takes no zeroReg parameter and arm32's
  does.

  The byte forms use LBU and SB. LBU ZERO-EXTENDS (funct3=4), which is what
  makes a loaded length safe to use directly as a byte count; LB would
  sign-extend and turn any string longer than 127 into a negative count.
  feature-p-implement-the-real-tyshortstring-byte-prefix-layout }

procedure EmitStoreStrLenRISCV32(lenReg, bufReg: Integer; dstTk: TTypeKind);
{ [r<bufReg>] := r<lenReg>, at dstTk's prefix width. Pass reg_zero as lenReg to
  write a 0 length, which is how the empty-string arms do it. }
begin
  if FrozenStrPrefixSize(dstTk) = 1 then
    rv32_sb(lenReg, bufReg, 0)
  else
  begin
    rv32_sw(lenReg, bufReg, 0);
    rv32_sw(reg_zero, bufReg, 4);        { the high half of the 8-byte word }
  end;
end;

procedure EmitLoadStrLenRISCV32(lenReg, bufReg: Integer; srcTk: TTypeKind);
{ r<lenReg> := [r<bufReg>], at srcTk's prefix width, zero-extended. The wide
  form reads only the LOW word, as every existing reader in this backend
  already did -- a 32-bit target cannot hold a length that needs the high one. }
begin
  if FrozenStrPrefixSize(srcTk) = 1 then
    rv32_lbu(lenReg, bufReg, 0)
  else
    rv32_lw(lenReg, bufReg, 0);
end;

procedure EmitLeaStrDataRISCV32(dstReg, srcReg: Integer; tk: TTypeKind);
{ r<dstReg> := r<srcReg> + tk's prefix size -- the address of the first
  CHARACTER. The offset and the prefix width are ONE number; a site that adds 8
  after storing a 1-byte length puts the chars seven bytes too far in, which is
  why this shares FrozenStrPrefixSize with the length helpers rather than
  spelling the number itself. dstReg = srcReg steps a pointer in place. }
begin
  rv32_addi(dstReg, srcReg, FrozenStrPrefixSize(tk));
end;

procedure EmitStoreCharAtStrDataRISCV32(charReg, bufReg: Integer; tk: TTypeKind);
{ [r<bufReg> + prefix] := r<charReg> as a byte -- the single character of a
  one-char string, written where tk says the chars begin. Shares its width with
  EmitStoreStrLenRISCV32 by construction, which is the point: these two are the
  pair that has to agree. }
begin
  rv32_sb(charReg, bufReg, FrozenStrPrefixSize(tk));
end;

procedure EmitStrOperandRISCV32(operandTk: TTypeKind; slotOff, lenReg, srcReg: Integer);
{ Decompose a string-valued operand sitting at [sp+slotOff] into (len -> lenReg,
  src -> srcReg) for PXXStrConcat / PXXStrEq. A handle gives len [h-8] (nil->0)
  + src h; a frozen tyString gives len [buf] + src buf+8; a char gives len 1 +
  src &slot. lenReg/srcReg must differ from each other and from sp. }
begin
  rv32_lw(srcReg, reg_sp, slotOff);          { operand value }
  if operandTk = tyAnsiString then
  begin
    rv32_addi(lenReg, reg_zero, 0);
    rv32_beq(srcReg, reg_zero, 8);           { nil -> len 0 }
    rv32_lw(lenReg, srcReg, -8);
  end
  else if TypeIsFrozenString(operandTk) then
  begin
    { The length read and the data offset are ONE number -- operandTk's prefix
      width. Callers must pass a kind resolved through IRStrTkOf, not
      IntToTypeKind of a node, or every frozen string looks 8 bytes wide here. }
    EmitLoadStrLenRISCV32(lenReg, srcReg, operandTk);
    EmitLeaStrDataRISCV32(srcReg, srcReg, operandTk);
  end
  else
  begin
    rv32_addi(srcReg, reg_sp, slotOff);      { src = &slot (char) }
    rv32_addi(lenReg, reg_zero, 1);
  end;
end;

procedure EmitCopyBytesRISCV32(dstReg, srcReg, cntReg: Integer);
{ Copy cntReg bytes from srcReg to dstReg. No `rep movsb` here, so it is an explicit
  byte loop; all three registers are ADVANCED/consumed, and t0 is the scratch byte.
  Offsets are hard-coded because the body is a fixed 7 instructions — see the map. }
begin
  { +0  } rv32_beq(cntReg, reg_zero, 28);      { cnt = 0 -> done (past the jal) }
  { +4  } rv32_lbu(reg_t0, srcReg, 0);
  { +8  } rv32_sb(reg_t0, dstReg, 0);
  { +12 } rv32_addi(srcReg, srcReg, 1);
  { +16 } rv32_addi(dstReg, dstReg, 1);
  { +20 } rv32_addi(cntReg, cntReg, -1);
  { +24 } rv32_jal(reg_zero, -24);             { back to the beq }
  { +28   done }
end;

procedure IREmitNodeRISCV32(node: Integer); forward;

procedure EmitAnsiStringFromNodeRISCV32(valNode: Integer);
{ Materialise a MANAGED string handle in a0 from a value that is NOT one — a char, or a
  frozen inline buffer. Needed at a call ARGUMENT: handing a `string[N]` straight to a
  `const s: string` parameter passed the raw BUFFER address as if it were a heap handle,
  and the callee then read the 8 bytes BEFORE the buffer as its length. Mirrors the
  aarch64/arm32/i386 arg path; riscv32 never had one. }
var procIdx, j: Integer;
begin
  procIdx := FindProc('PXXStrFromLit');
  if procIdx < 0 then Error('compiler error: PXXStrFromLit not found');
  j := -1;
  if (IRKind[valNode] = IR_CONST_STR) and (OptLevel >= 2) then
    j := InternStr(GetTokenStrFromRaw(IRA[valNode], IRB[valNode]));
  if (j >= 0) and ((Strs[j].Len > 0) or isNilPy) then
    { A LITERAL is already a managed string (saturated header, no retain) --
      the static handle, as IR_STORE_SYM and xtensa's twin of this routine
      use. The copy below is an owned +1 that nothing releases after the call,
      so each literal handed to an AnsiString parameter leaked one block.
      bug-a-a-failed-int-conversion-leaks-per-iteration-on-i386-and-xtensa }
    EmitLoadDataRefRISCV32(reg_a0, Strs[j].Offset + 8)
  else if j >= 0 then
    rv32_addi(reg_a0, reg_zero, 0)               { Pascal '' is nil }
  else if IntToTypeKind(IRTk[valNode]) = tyChar then
  begin
    IREmitNodeRISCV32(valNode);                  { a0 = char code }
    rv32_addi(reg_sp, reg_sp, -8); rv32_sw(reg_a0, reg_sp, 0);
    rv32_addi(reg_a1, reg_sp, 0);                { arg1 = &char }
    rv32_addi(reg_a0, reg_zero, 1);              { arg0 = len 1 }
    EmitCallProc(procIdx);
    rv32_addi(reg_sp, reg_sp, 8);
  end
  else
  begin
    IREmitNodeRISCV32(valNode);                  { a0 = frozen buffer }
    EmitLoadStrLenRISCV32(reg_a2, reg_a0, IRStrTkOf(valNode));   { len = [buf] }
    EmitLeaStrDataRISCV32(reg_a1, reg_a0, IRStrTkOf(valNode));   { arg1 = chars }
    rv32_addi(reg_a0, reg_a2, 0);                { arg0 = len }
    EmitCallProc(procIdx);
  end;
end;

procedure EmitSlotAddrRISCV32(rd, si: Integer);
{ rd = address of the variable's storage slot (global abs / frame-relative). }
begin
  if Syms[si].Kind = skGlobal then
    EmitLoadGlobAddrRISCV32(rd, Syms[si].Offset)
  else
  begin
    EmitFrameAddrRISCV32(rd, Syms[si].Offset);
  end;
end;

procedure EmitHeapAllocLockedRISCV32;
{ a0 = requested payload bytes -> a0 = payload pointer. PXXAlloc(size, align=8). }
var procIdx: Integer;
begin
  procIdx := FindProc('PXXAlloc');
  if procIdx < 0 then Error('compiler error: Alloc helper not found in builtin unit');
  rv32_addi(reg_a1, reg_zero, 8);   { a1 = align (a0 = size already) }
  EmitCallProc(procIdx);                 { result in a0 }
end;

procedure EmitHeapFreeLockedRISCV32;
{ a0 = payload pointer -> PXXFree(p). nil ignored inside. }
var procIdx: Integer;
begin
  procIdx := FindProc('PXXFree');
  if procIdx < 0 then Error('compiler error: Free helper not found in builtin unit');
  EmitCallProc(procIdx);
end;

procedure EmitFrozenStoreRISCV32(si, valNode: Integer);
{ Store a string value into a FROZEN inline buffer (`string[N]` / shortstring): the slot
  holds [len:8][chars]. Ported from the x86-64 arm — riscv32 had no frozen store at all,
  so `f := 'hello'` left the buffer untouched and every later read saw length 0.

  Three source shapes, as everywhere else: a char ordinal, a MANAGED handle (length at
  [h-8], chars at h, nil = empty), or another frozen/literal buffer (length at [b], chars
  at b+8). The length is clamped to the slot capacity (truncating string[N] semantics). }
var srcTk, srcFrozenTk: TTypeKind; cap: Integer;
begin
  IREmitNodeRISCV32(valNode);                  { a0 = source }
  rv32_addi(reg_t2, reg_a0, 0);                { t2 = src }
  EmitSlotAddrRISCV32(reg_t1, si);             { t1 = dst buffer }
  { ...or, for a `var`/`out` string[N] PARAMETER, the cell holding the CALLER's
    buffer address: `s := 'changed'` inside `procedure P(var s: TStr20)` wrote
    over the pointer in the callee's own frame, so the caller kept 'orig' and
    the next read of s went through a clobbered pointer (riscv32 only; the
    other backends' by-ref arms already follow the cell).
    bug-a-riscv32-a-frozen-string-store-to-a-var-parameter-misses-the-caller
    A by-value one holds the address of the caller's copy just the same.
    bug-a-a-store-to-a-by-value-short-string-parameter-crashes-on-riscv32 }
  if ABIParamSlotHoldsValueAddr(si) then
    rv32_lw(reg_t1, reg_t1, 0);                { t1 = &caller buffer }
  srcTk := IntToTypeKind(IRTk[valNode]);

  if srcTk = tyChar then
  begin
    rv32_addi(reg_t0, reg_zero, 1);
    EmitStoreStrLenRISCV32(reg_t0, reg_t1, Syms[si].TypeKind);   { len = 1 }
    EmitStoreCharAtStrDataRISCV32(reg_t2, reg_t1, Syms[si].TypeKind);
    Exit;
  end;

  if srcTk = tyAnsiString then
  begin
    { nil handle -> empty string, else len := [src-8] and chars start AT src. }
    rv32_addi(reg_t3, reg_zero, 0);            { t3 = len, default 0 }
    rv32_beq(reg_t2, reg_zero, 8);             { nil -> keep len 0 }
    rv32_lw(reg_t3, reg_t2, -8);
  end
  else
  begin
    { FROZEN -> FROZEN, and the two sides can have DIFFERENT prefix widths, so
      this is a conversion rather than a copy. The source width must come from
      IRFrozenKindOfAddr and NOT from IRTk[valNode], which the IR tags tyString
      generically for every frozen string -- reading a 1-byte prefix as a word
      gives a length in the billions. Measured on x86-64, where the identical
      mistake printed 255 blanks. }
    srcFrozenTk := IRFrozenKindOfAddr(valNode);
    EmitLoadStrLenRISCV32(reg_t3, reg_t2, srcFrozenTk);   { len = [src] }
    EmitLeaStrDataRISCV32(reg_t2, reg_t2, srcFrozenTk);   { src chars }
  end;

  { Truncating `string[N]` assignment: clamp the length to the slot capacity
    before publishing/copying — without this the copy overruns the buffer
    (bug-pascal-shortstring-no-truncation-buffer-overrun). }
  cap := SymStrCap[si];
  if cap <= 0 then cap := DEFAULT_STR_CAP;
  rv32_addi(reg_t0, reg_zero, cap);            { t0 = cap }
  rv32_slt(reg_t4, reg_t0, reg_t3);            { t4 = cap < len }
  rv32_beq(reg_t4, reg_zero, 8);               { cap >= len -> keep }
  rv32_addi(reg_t3, reg_t0, 0);                { len = cap }

  EmitStoreStrLenRISCV32(reg_t3, reg_t1, Syms[si].TypeKind);   { publish the length }
  EmitLeaStrDataRISCV32(reg_t1, reg_t1, Syms[si].TypeKind);    { dst chars }
  EmitCopyBytesRISCV32(reg_t1, reg_t2, reg_t3);
end;


{ ===== 64-bit (Int64/UInt64) value model: a0:a1 = lo:hi register pair =====
  True 8-byte values live in a0(low):a1(high) in flight, are loaded/stored as two
  words, and have their own arithmetic/shift/compare sequences (RISC-V has no
  condition flags, so carry/borrow are synthesised with sltu). Mirrors the arm32
  r0:r1 / i386 edx:eax models. A 32-bit source widens into a1 (sign/zero-ext);
  consumers needing only 32 bits keep a0. Scratch: t0:t1 = popped left operand,
  t2..t6 = temporaries. 64-bit div/mod is intentionally not provided yet (the
  soft-float kernels avoid the div operator); it errors until added. }

function Is64BitRISCV32(tk: TTypeKind): Boolean;
begin
  { Double occupies an a0:a1 register pair / 8-byte slot, same storage shape as
    Int64 — so the value-model paths (const/load/store) treat it as 64-bit.
    Arithmetic is dispatched separately (IsFloatRISCV32, checked first). }
  Result := (tk = tyInt64) or (tk = tyUInt64) or (tk = tyDouble) or (tk = tyExtended);
end;

{ A C long double (tyExtended) is IEEE binary128 in memory and a double in the
  value model: a0:a1 like a double, converted at every memory boundary by
  softfloat's __pxx_q2d_ld / __pxx_d2q_st (EmitQ2DRISCV32 / EmitD2QRISCV32).
  Precision is double's until stage 2.
  bug-c-long-double-is-8-bytes-in-pxx-and-16-in-gcc }
function IsFloatRISCV32(tk: TTypeKind): Boolean;
begin
  Result := (tk = tySingle) or (tk = tyDouble) or (tk = tyExtended);
end;

function IsDoubleLikeRISCV32(tk: TTypeKind): Boolean;
begin
  Result := (tk = tyDouble) or (tk = tyExtended);
end;

{ --- Low-32 demand -----------------------------------------------------------
  Pascal integer arithmetic is typed at 64 bits (Integer + Integer is an Int64
  node; decide-shift-operator-promotion-width), so on this 32-bit backend a
  plain `z := z + 1` over Integers ran the a0:a1 pair path: sign-extend both
  operands, add with carry, keep the low word at the store. The language rule
  stays. What changes is that a consumer which keeps only the LOW 32 bits -- a
  store to a 4-byte-or-narrower integer, or (EmitLow32RISCV32) an address, a
  field or index base, an index, a value stored through memory into at most 4
  bytes -- says so, and the binop under it then
  takes the 32-bit arm when that gives the same low word:
    + - * and or xor  always (the low word of the result depends only on the
                      low words of the operands), and the demand passes down
                      to their operands for the same reason;
    div mod           only when both operands are 32-bit by TYPE and agree on
                      signedness -- the 64-bit quotient of two sign-extended
                      (or two zero-extended) words is then exactly the 32-bit
                      one, INT_MIN div -1 included once truncated. `LongWord
                      div Integer` divides signed in Int64 and stays there.
  Never under {$Q+} (IRIVal = 1): its check reads the high word.
  Rv32Low32Demand is read and cleared at the top of IREmitNodeRISCV32, so it
  reaches exactly the node emitted next and nothing below it. }
var
  Rv32Low32Demand: Boolean;
  { A call returning a C long double: IREmitNodeRISCV32's entry reserves the
    16-byte result area and sets this; the IR_CALL / IR_CALL_IND arm reads and
    clears it before evaluating any argument, and passes the area's address as
    argument word 0 (psABI: a binary128 result is returned through a hidden
    pointer in a0, as gcc does). }
  Rv32LdRetPending: Boolean;

{ Does call node `node` return a C long double (binary128 through a hidden
  pointer)? Only C produces tyExtended on riscv32: Pascal's Extended is a
  double there. }
function Rv32CallRetsLd(node: Integer): Boolean;
var p: Integer;
begin
  Result := False;
  if IRKind[node] = IR_CALL then
  begin
    p := IRA[node];
    Result := (p >= 0) and (Procs[p].RetType = tyExtended);
  end
  else if IRKind[node] = IR_CALL_IND then
  begin
    p := Integer(IRIVal[node]);
    if p >= 0 then Result := Procs[p].RetType = tyExtended
    else Result := IRTk[node] = Ord(tyExtended);
  end;
end;

{ Emit a node whose consumer keeps only a0: an address (load/store target,
  field or index base), an array index, or a value stored into at most 4
  bytes. Pointer arithmetic written through Int64 -- `PByte(Int64(p) + k)^`,
  all over the RTL's heap and string code -- is then one add instead of the
  ~7-instruction pair add and its zero-extension. }
procedure EmitLow32RISCV32(node: Integer);
begin
  Rv32Low32Demand := True;
  IREmitNodeRISCV32(node);
end;

{ A managed-string `+` node: its value is a fresh handle this code owns. }
function Rv32IsStrConcat(n: Integer): Boolean;
begin
  Rv32IsStrConcat := (n >= 0) and (IRKind[n] = IR_BINOP) and
    (IntToTypeKind(IRTk[n]) = tyAnsiString) and (IRC[n] = Ord(tkPlus));
end;

function Rv32Exact32(n: Integer; uns: Boolean): Boolean;
{ Node n's value is reproduced by sign- (uns = False) or zero- (uns = True)
  extending its 32-bit register: a constant in range, or a value whose type is
  an integer, character or boolean of at most 4 bytes. }
var tk: TTypeKind; v: Int64;
begin
  Result := False;
  if n < 0 then Exit;
  tk := IRValueKind(n);
  if IRKind[n] = IR_CONST_INT then
  begin
    if IsFloatRISCV32(tk) or IsFloatRISCV32(IntToTypeKind(IRTk[n])) then Exit;
    v := IRIVal[n];
    { An UNSIGNED 64-bit constant holds its bit pattern: -3 here is 2^64-3,
      which no 32-bit register reproduces. Read as signed it passed the range
      test, so `18446744073709551613UL < 0` compared -3 < 0 and was TRUE
      (csmith seed 1130101). bug-r-a-uint64-constant-above-2-63-narrows-to-a-negative-32-bit-compare }
    if (v < 0) and (TypeSlotSize(IntToTypeKind(IRTk[n])) = 8) and
       not TypeSigned(IntToTypeKind(IRTk[n])) then Exit;
    if uns then Result := (v >= 0) and (v <= $FFFFFFFF)
    else Result := (v >= -2147483648) and (v <= 2147483647);
    Exit;
  end;
  { Char, Boolean and their wide/C kinds are unsigned and at most 4 bytes,
    and a load zero-extends them (lbu/lhu/lw) -- the 64-bit compare path pairs
    them with a zero high word. TypeIsMachineInt leaves them out for overload
    ranking, which is not this question; most of the compares this arm exists
    for are `s[i] = ' '`. }
  if tk in [tyChar, tyBoolean, tyBool8, tyWideChar] then
  begin
    Result := True;
    Exit;
  end;
  { A pointer or class reference is one word, and the 64-bit path pairs it
    with a zero high word too: `p = nil` was the ~10-instruction pair compare
    (83 sites on the thermostat, most of them the RTL's nil tests). }
  if (tk = tyUCS4Char) or (tk = tyPointer) or (tk = tyClass) then
  begin
    Result := uns;
    Exit;
  end;
  if not TypeIsMachineInt(tk) then Exit;
  if TypeSlotSize(tk) > 4 then Exit;
  if uns then Result := not TypeSigned(tk)
  else Result := TypeSigned(tk) or (TypeSlotSize(tk) < 4);
end;

function Rv32WordOperand(n: Integer; k: TTypeKind): Boolean;
{ n's low word is computed by the 32-bit arm: an integer, a pointer or class
  reference, or a constant. }
begin
  Result := TypeIsMachineInt(k) or (k = tyPointer) or (k = tyClass) or
            (IRKind[n] = IR_CONST_INT);
end;

function Rv32NarrowBinop(node: Integer): Integer;
{ 0 = keep the 64-bit path; 1 = the generic 32-bit arm (+ - * and or xor);
  2 = 32-bit signed div/mod; 3 = 32-bit unsigned div/mod. }
var op: Integer; tk, lk, rk: TTypeKind;
begin
  Result := 0;
  if IRIVal[node] = 1 then Exit;
  tk := IntToTypeKind(IRTk[node]);
  if not ((tk = tyInt64) or (tk = tyUInt64)) then Exit;
  lk := IRValueKind(IRA[node]);
  rk := IRValueKind(IRB[node]);
  if IsFloatRISCV32(lk) or IsFloatRISCV32(rk) then Exit;
  op := IRC[node];
  if (op = Ord(tkPlus)) or (op = Ord(tkMinus)) or (op = Ord(tkStar)) or
     (op = Ord(tkAnd)) or (op = Ord(tkOr)) or (op = Ord(tkXor)) then
  begin
    { a pointer or class operand is one word as well: `Int64(p) + k` is how
      the RTL spells pointer arithmetic, and its low word is p's low word plus
      k's, whatever the high words }
    if Rv32WordOperand(IRA[node], lk) and Rv32WordOperand(IRB[node], rk) then
      Result := 1;
    Exit;
  end;
  if not ((TypeIsMachineInt(lk) or (IRKind[IRA[node]] = IR_CONST_INT)) and
          (TypeIsMachineInt(rk) or (IRKind[IRB[node]] = IR_CONST_INT))) then Exit;
  if (op = Ord(tkDiv)) or (op = Ord(tkMod)) then
  begin
    { an unsigned division of two sign-extended values is not a 32-bit one
      bug-c-riscv32-an-int-against-an-unsigned-64-bit-constant-is-signed }
    if Rv32Exact32(IRA[node], False) and Rv32Exact32(IRB[node], False) and
       not TypeDivideUnsigned(IntToTypeKind(IRTk[IRA[node]]), IntToTypeKind(IRTk[IRB[node]])) then Result := 2
    else if Rv32Exact32(IRA[node], True) and Rv32Exact32(IRB[node], True) then Result := 3;
  end;
end;

procedure EmitLoadConst64RISCV32(v: Int64);
begin
  EmitLoadImmRISCV32(reg_a0, Integer(v and $FFFFFFFF));
  EmitLoadImmRISCV32(reg_a1, Integer((v shr 32) and $FFFFFFFF));
end;

procedure EmitSlotAddr64RISCV32(rd, idx: Integer);
{ rd = address of an 8-byte slot (global abs / frame-relative; ref forwarded). }
begin
  if Syms[idx].Kind = skGlobal then
    EmitLoadGlobAddrRISCV32(rd, Syms[idx].Offset)
  else
  begin
    EmitFrameAddrRISCV32(rd, Syms[idx].Offset);
    if (Syms[idx].Kind = skParam) and Syms[idx].IsRef then
      rv32_lw(rd, rd, 0);
  end;
end;

function FrameSlot64FoldsRISCV32(idx: Integer): Boolean;
{ A by-value local whose two words both sit within off(s0) reach. Never a
  long double: its slot holds binary128, not the value's two words. }
begin
  Result := (Syms[idx].TypeKind <> tyExtended) and (Syms[idx].Kind <> skGlobal) and
            not ((Syms[idx].Kind = skParam) and Syms[idx].IsRef) and
            FitsImm12RISCV32(Syms[idx].Offset) and
            FitsImm12RISCV32(Syms[idx].Offset + 4);
end;

{ a0 = the address of a long double's 16 bytes -> a0:a1 = its double value }
procedure EmitQ2DRISCV32;
var pi: Integer;
begin
  pi := FindProc('__pxx_q2d_ld');
  if pi < 0 then Error(SoftFloatMissing('__pxx_q2d_ld'));
  EmitCallProc(pi);
end;

{ a0:a1 = a double, a2 = the address of 16 bytes -> the binary128 there }
procedure EmitD2QRISCV32;
var pi: Integer;
begin
  pi := FindProc('__pxx_d2q_st');
  if pi < 0 then Error(SoftFloatMissing('__pxx_d2q_st'));
  EmitCallProc(pi);
end;

procedure EmitLoadVar64RISCV32(idx: Integer);
begin
  if Syms[idx].TypeKind = tyExtended then
  begin
    EmitSlotAddr64RISCV32(reg_a0, idx);
    EmitQ2DRISCV32;
    Exit;
  end;
  if FrameSlot64FoldsRISCV32(idx) then
  begin
    rv32_lw(reg_a0, reg_s0, Syms[idx].Offset);
    rv32_lw(reg_a1, reg_s0, Syms[idx].Offset + 4);
    Exit;
  end;
  EmitSlotAddr64RISCV32(reg_t0, idx);
  rv32_lw(reg_a0, reg_t0, 0);   { lo }
  rv32_lw(reg_a1, reg_t0, 4);   { hi }
end;

procedure EmitStoreVar64RISCV32(idx: Integer);
begin
  if Syms[idx].TypeKind = tyExtended then
  begin
    EmitSlotAddr64RISCV32(reg_a2, idx);
    EmitD2QRISCV32;
    Exit;
  end;
  if FrameSlot64FoldsRISCV32(idx) then
  begin
    rv32_sw(reg_a0, reg_s0, Syms[idx].Offset);
    rv32_sw(reg_a1, reg_s0, Syms[idx].Offset + 4);
    Exit;
  end;
  EmitSlotAddr64RISCV32(reg_t0, idx);  { value in a0:a1; addr in t0 }
  rv32_sw(reg_a0, reg_t0, 0);   { lo }
  rv32_sw(reg_a1, reg_t0, 4);   { hi }
end;

function Rv32ConstIntValue(n: Integer; var v: Int64): Boolean; forward;
function Rv32AddrRunsNothing(n, depth: Integer): Boolean; forward;

procedure Rv32LoadSlotWord(rd, si: Integer);
{ rd = the word in the variable's slot: one lw off(s0) for a frame slot in
  reach, else the slot address and a load through it. }
begin
  if (Syms[si].Kind <> skGlobal) and FitsImm12RISCV32(Syms[si].Offset) then
    rv32_lw(rd, reg_s0, Syms[si].Offset)
  else
  begin
    EmitSlotAddrRISCV32(rd, si);
    rv32_lw(rd, rd, 0);
  end;
end;

function Rv32FrameAddrBase(addr: Integer; var off: Integer): Boolean;
{ The address node is a frame slot's own address (IR_LEA as Rv32LeafArgOk
  takes it for a var argument), or a pointer/integer frame local's value,
  optionally plus a constant (unchecked +) or a constant field offset: one
  instruction off s0, with the constant left in off for the access. Its
  emission (Rv32EmitFrameAddrBase) writes rd and nothing else. }
var si: Integer; tk: TTypeKind; k: Int64;
begin
  Result := False;
  off := 0;
  if (IRKind[addr] = IR_FIELD) then
  begin
    off := Integer(IRIVal[addr]);
    addr := IRA[addr];
  end
  else if (IRKind[addr] = IR_BINOP) and (IRC[addr] = Ord(tkPlus)) and
          (IRIVal[addr] = 0) and Rv32ConstIntValue(IRB[addr], k) then
  begin
    if (k < -2048) or (k > 2047) then Exit;
    off := Integer(k);
    addr := IRA[addr];
  end;
  if not FitsImm12RISCV32(off) then Exit;
  if IRKind[addr] = IR_LEA then
  begin
    si := IRA[addr];
    if not ((Syms[si].Kind = skLocal) or
            ((Syms[si].Kind = skParam) and not Syms[si].IsRef)) then Exit;
    if Syms[si].IsArray or (Syms[si].TypeKind = tyAnsiString) or
       (Syms[si].TypeKind = tyVariant) or TypeIsFrozenString(Syms[si].TypeKind) then Exit;
    if ABIParamSlotHoldsValueAddr(si) then Exit;
    Result := FitsImm12RISCV32(Syms[si].Offset);
  end
  else if IRKind[addr] = IR_LOAD_SYM then
  begin
    si := IRA[addr];
    if (si < 0) or (Syms[si].Kind = skGlobal) or Syms[si].IsArray then Exit;
    if (Syms[si].Kind = skParam) and Syms[si].IsRef then Exit;
    tk := Syms[si].TypeKind;
    { the low word is the address: a pointer, or an integer of 4 or 8 bytes }
    if not ((tk = tyPointer) or (tk = tyClass) or
            ((tk <> tyDouble) and TypeIsMachineInt(tk) and (TypeSlotSize(tk) >= 4))) then Exit;
    Result := FitsImm12RISCV32(Syms[si].Offset);
  end;
end;

procedure Rv32EmitFrameAddrBase(rd, addr: Integer);
{ rd = the base Rv32FrameAddrBase accepted (the constant is the caller's) }
begin
  if (IRKind[addr] = IR_FIELD) or (IRKind[addr] = IR_BINOP) then addr := IRA[addr];
  if IRKind[addr] = IR_LEA then
    EmitFrameAddrRISCV32(rd, Syms[IRA[addr]].Offset)
  else
    rv32_lw(rd, reg_s0, Syms[IRA[addr]].Offset);
end;

procedure Rv32EmitAddrOff(addr: Integer; var off: Integer);
{ a0 + off = the address node `addr` computes. A record field at a constant
  offset leaves the offset for the load/store to carry (both words of a
  64-bit access stay in imm12), instead of adding it into a0. }
begin
  off := 0;
  if (IRKind[addr] = IR_FIELD) and FitsImm12RISCV32(Integer(IRIVal[addr])) and
     FitsImm12RISCV32(Integer(IRIVal[addr]) + 4) then
  begin
    EmitLow32RISCV32(IRA[addr]);
    off := Integer(IRIVal[addr]);
  end
  else
    EmitLow32RISCV32(addr);
end;

procedure EmitNode64RISCV32(node: Integer);
{ Emit node; guarantee its full 64-bit value sits in a0:a1, widening a 32-bit
  source (sign-extend signed, zero-extend unsigned) into a1. A constant's
  high word is known, so it is loaded (c.li) rather than computed (srai). }
var ntk: TTypeKind; v: Int64;
begin
  IREmitNodeRISCV32(node);
  ntk := IntToTypeKind(IRTk[node]);
  if not Is64BitRISCV32(ntk) then
  begin
    if TypeSigned(ntk) and Rv32ConstIntValue(node, v) then
    begin
      if Low32(v) < 0 then EmitLoadImmRISCV32(reg_a1, -1)
      else EmitLoadImmRISCV32(reg_a1, 0);
    end
    else if TypeSigned(ntk) then
      rv32_srai(reg_a1, reg_a0, 31)
    else
      rv32_addi(reg_a1, reg_zero, 0);
  end;
end;

function Rv32DivisorIsNonzeroConst(right: Integer; wide: Boolean): Boolean;
{ A divisor that is an integer constant other than zero needs no zero check:
  `x div 10`, `a mod 100`. The 32-bit forms divide by its low word (a1), the
  64-bit form by the whole value (a0:a1). }
begin
  Result := False;
  if IRKind[right] <> IR_CONST_INT then Exit;
  if wide then Result := IRIVal[right] <> 0
  else Result := Low32(IRIVal[right]) <> 0;
end;

procedure EmitDivZeroCheckRV32(divisorInA1Only: Boolean);
{ Pre-divide zero check, riscv32 leg. The 32-bit form tests a1 (the divisor);
  the 64-bit form ORs a0:a1 into t6, which is the software long-division core's
  entry convention (that core clobbers t0..t6, so t6 is free here). Branches
  over a call to PXXDivZero, which never returns.

  RISC-V defines division by zero as producing an all-ones quotient and the
  dividend as the remainder -- no trap -- so before this `1 div 0` silently
  answered -1 and `17 mod 0` answered 17. Shaped like EmitOvfCheckRISCV32 above.
  bug-a-the-div-by-zero-check-is-emitted-on-x86-64-only }
var pSkip, dzProc, testReg: Integer;
begin
  if DivZeroYieldsZero then
  begin
    { ESP: divisor zero -> dividend := 0, divisor := 1, fall into the divide.
      32-bit: a0 / a1. 64-bit core: t0:t1 / a0:a1 (a signed caller has already
      taken signs; 0 negated is 0). }
    if divisorInA1Only then
    begin
      rv32_bne(reg_a1, reg_zero, 12);
      rv32_addi(reg_a0, reg_zero, 0);
      rv32_addi(reg_a1, reg_zero, 1);
    end
    else
    begin
      rv32_or(reg_t6, reg_a0, reg_a1);
      rv32_bne(reg_t6, reg_zero, 20);
      rv32_addi(reg_t0, reg_zero, 0);
      rv32_addi(reg_t1, reg_zero, 0);
      rv32_addi(reg_a0, reg_zero, 1);
      rv32_addi(reg_a1, reg_zero, 0);
    end;
    Exit;
  end;
  dzProc := DivZeroCheckProc;
  if dzProc < 0 then Exit;
  if divisorInA1Only then
    testReg := reg_a1
  else
  begin
    rv32_or(reg_t6, reg_a0, reg_a1);       { zero iff both halves are }
    testReg := reg_t6;
  end;
  pSkip := CodeLen;
  rv32_bne(testReg, reg_zero, 0);          { -> .ok (patched below) }
  EmitCallProc(dzProc);
  Patch32(pSkip, EncodeRISCVBNE(testReg, reg_zero, CodeLen - pSkip));
end;

{ pxx's own out-of-line 64-bit divide, which builtinheap.pas defines on the
  IDF profile (PXX_IDF_STDIO), or -1 where it is absent -- linux, bare -- and
  the inline cores below run instead. Never libgcc's __divdi3 family: pxx
  does not depend on libgcc. }
function Rv32DivHelperProc(signedOp: Boolean): Integer;
begin
  if signedOp then Result := FindProc('PXXIDivMod64')
  else Result := FindProc('PXXUDivMod64');
end;

procedure EmitUDivMod64RISCV32(wantMod: Boolean);
{ Unsigned 64-bit divide. Pre: dividend in t0:t1 (lo:hi), divisor in a0:a1.
  Restoring binary long division, 64 iterations MSB-first: the dividend doubles
  as the quotient register (t0:t1), the remainder builds in t2:t3. Post: result
  (quotient, or remainder when wantMod) in a0:a1. Clobbers t0..t6. }
begin
  { One guard covers BOTH 64-bit cores: the signed one negates the divisor and
    then calls this, and a zero divisor is still zero after negation. }
  EmitDivZeroCheckRV32(False);
  EmitAsmRv32([
    'addi t2, zero, 0',     { R.lo = 0 }
    'addi t3, zero, 0',     { R.hi = 0 }
    'addi t4, zero, 64',    { count }
    '.loop:',
    { shift {R.hi:R.lo:NQ.hi:NQ.lo} left by 1, MSB first }
    'srli t5, t0, 31',      { NQ.lo top bit }
    'add t0, t0, t0',       { NQ.lo <<= 1 }
    'srli t6, t1, 31',      { NQ.hi top bit }
    'add t1, t1, t1',       { NQ.hi <<= 1 }
    'or t1, t1, t5',        { NQ.hi |= old NQ.lo top }
    'srli t5, t2, 31',      { R.lo top bit }
    'add t2, t2, t2',       { R.lo <<= 1 }
    'or t2, t2, t6',        { R.lo |= old NQ.hi top }
    'add t3, t3, t3',       { R.hi <<= 1 }
    'or t3, t3, t5',        { R.hi |= old R.lo top }
    { if R (t3:t2) >= divisor (a1:a0) unsigned: subtract, set quotient bit }
    'bltu t3, a1, .nosub',  { R.hi < D.hi }
    'bne t3, a1, .sub',     { R.hi > D.hi }
    'bltu t2, a0, .nosub',  { R.hi == D.hi and R.lo < D.lo }
    '.sub:',
    'sltu t5, t2, a0',      { borrow }
    'sub t2, t2, a0',       { R.lo -= D.lo }
    'sub t3, t3, a1',       { R.hi -= D.hi }
    'sub t3, t3, t5',       { R.hi -= borrow }
    'ori t0, t0, 1',        { quotient bit }
    '.nosub:',
    'addi t4, t4, -1',
    'bne t4, zero, .loop'
  ]);
  if wantMod then
  begin
    rv32_addi(reg_a0, reg_t2, 0);
    rv32_addi(reg_a1, reg_t3, 0);
  end
  else
  begin
    rv32_addi(reg_a0, reg_t0, 0);
    rv32_addi(reg_a1, reg_t1, 0);
  end;
end;

procedure EmitIDivMod64RISCV32(wantMod: Boolean);
{ Signed 64-bit divide/mod. Truncated: quotient sign = dividend xor divisor,
  remainder takes the dividend's sign. Operands made non-negative in place, the
  unsigned core runs, then the sign is applied. Flags live in a3 (the core does
  not touch a3). Pre/post same regs as the unsigned core. }
begin
  EmitAsmRv32([
    'addi a3, zero, 0',     { flags: bit0 negate-quotient, bit1 negate-remainder }
    { divisor sign }
    'bge a1, zero, .dpos',
    'sltu t6, zero, a0',    { borrow for negate }
    'sub a0, zero, a0',
    'sub a1, zero, a1',
    'sub a1, a1, t6',       { a0:a1 = -divisor }
    'xori a3, a3, 1',
    '.dpos:',
    { dividend sign }
    'bge t1, zero, .npos',
    'sltu t6, zero, t0',
    'sub t0, zero, t0',
    'sub t1, zero, t1',
    'sub t1, t1, t6',       { t0:t1 = -dividend }
    'xori a3, a3, 1',
    'ori a3, a3, 2',
    '.npos:'
  ]);
  EmitUDivMod64RISCV32(wantMod);   { result in a0:a1; a3 preserved }
  if wantMod then
    EmitAsmRv32(['andi t5, a3, 2'])
  else
    EmitAsmRv32(['andi t5, a3, 1']);
  EmitAsmRv32([
    'beq t5, zero, .done',
    'sltu t6, zero, a0',
    'sub a0, zero, a0',
    'sub a1, zero, a1',
    'sub a1, a1, t6',       { apply sign }
    '.done:'
  ]);
end;

{ INLINE ZERO / COPY of n bytes (n a compile-time constant) for an image with
  no RTL underneath -- a bare boot or a freestanding object (EspBareBoot) has
  no PXXMemZero / PXXMemMove, and a struct assignment, a struct returned by
  value or `struct x = {0}` must not need one. The riscv32 port of
  XtensaInlineMem. dest in a0, src in a1 (copy). Clobbers a0, a1, t3..t6 only,
  a subset of what the helper call it replaces clobbers. Words when n is a
  multiple of 4 AND both pointers are 4-aligned at run time (the C3 faults on
  a misaligned lw/sw, and a struct of chars may sit anywhere); bytes
  otherwise. Forward copy: C struct assignment has no partial overlap.
  bug-c-struct-copy-and-zero-in-a-freestanding-riscv32-object }
procedure Rv32InlineMem(n: Integer; isCopy: Boolean);
var pAlign, pSkip: Integer;
  procedure RvMemLoop(step: Integer);
  var top: Integer;
  begin
    { t3 = end = a0 + n; do { ...; a0 += step } while a0 <> t3 }
    EmitLoadImmRISCV32(reg_t5, n);
    rv32_add(reg_t3, reg_a0, reg_t5);
    top := CodeLen;
    if isCopy then
    begin
      if step = 4 then rv32_lw(reg_t4, reg_a1, 0) else rv32_lbu(reg_t4, reg_a1, 0);
      rv32_addi(reg_a1, reg_a1, step);
      if step = 4 then rv32_sw(reg_t4, reg_a0, 0) else rv32_sb(reg_t4, reg_a0, 0);
    end
    else if step = 4 then rv32_sw(reg_zero, reg_a0, 0)
    else rv32_sb(reg_zero, reg_a0, 0);
    rv32_addi(reg_a0, reg_a0, step);
    rv32_bne(reg_a0, reg_t3, top - CodeLen);
  end;
begin
  if n <= 0 then Exit;
  if (n and 3) <> 0 then begin RvMemLoop(1); Exit; end;
  { t6 = (dest | src) & 3; nonzero -> the byte loop }
  if isCopy then rv32_or(reg_t6, reg_a0, reg_a1)
  else rv32_addi(reg_t6, reg_a0, 0);
  rv32_andi(reg_t6, reg_t6, 3);
  pAlign := CodeLen;
  rv32_bne(reg_t6, reg_zero, 0);                        { -> bytes, patched }
  RvMemLoop(4);
  pSkip := CodeLen;
  rv32_jal(reg_zero, 0);                                { -> done, patched }
  Patch32(pAlign, EncodeRISCVBNE(reg_t6, reg_zero, CodeLen - pAlign));
  RvMemLoop(1);
  Patch32(pSkip, EncodeRISCVJAL(reg_zero, CodeLen - pSkip));
end;

{ Does a DIRECT call to procIdx pass the hidden aggregate-result destination
  (in t1)? An external does too: it may be another pxx object, whose body
  reads t1 like any local one (EmitAggregateDestStash) and otherwise stores
  its result through whatever t1 held; a gcc-built routine ignores t1. (Xtensa
  asks for a freestanding object: there the destination takes an argument
  register.) The push, the call and the pop below all ask this, so they agree.
  bug-c-struct-copy-and-zero-in-a-freestanding-riscv32-object
  bug-c-a-struct-result-between-pxx-objects-on-arm32-and-riscv32 }
function Rv32CallHasHiddenDest(procIdx: Integer): Boolean;
begin
  Result := (procIdx >= 0) and ABIRetViaHiddenDestProc(procIdx);
end;

procedure Rv32CRetFinish(procIdx: Integer);
{ After a call of a routine whose struct result follows the C ABI (C32RecRet):
  t1 = the caller's destination. A result in a0:a1 is stored there, byte for
  byte -- the destination may be a 3-byte struct inside another -- and the
  value of the call is the destination's address, as for every other
  aggregate. }
var pos, sz, al, step, r: Integer;
begin
  if C32RecRet(procIdx) > 0 then
  begin
    sz := RecSize(ProcRetRecId[procIdx]);
    al := UClsAlign[ProcRetRecId[procIdx] - REC_UCLASS_BASE];
    pos := 0;
    while pos < sz do
    begin
      r := reg_a0 + pos div 4;
      if (al >= 4) and (sz - pos >= 4) and ((pos and 3) = 0) then
      begin step := 4; rv32_sw(r, reg_t1, pos); end
      else if (al >= 2) and (sz - pos >= 2) then
      begin step := 2; rv32_sh(r, reg_t1, pos); end
      else
      begin step := 1; rv32_sb(r, reg_t1, pos); end;
      Inc(pos, step);
      if (pos < sz) and ((pos and 3) <> 0) then rv32_srli(r, r, step * 8);
    end;
  end;
  rv32_addi(reg_a0, reg_t1, 0);
end;

procedure EmitOvfTrapRISCV32;
{ {$Q+} overflow trap, riscv32 leg: t3 = 1 means the just-computed pair op
  wrapped — branch around a PXXOverflow call otherwise (the branch is
  re-encoded once the call length is known;
  feature-overflow-checks-cross-and-intrinsics). }
var pSkip, procIdx: Integer;
begin
  pSkip := CodeLen;
  rv32_beq(reg_t3, reg_zero, 0);           { patched below }
  procIdx := FindProc('PXXOverflow');
  if procIdx < 0 then
    Error('{$Q+}: PXXOverflow runtime helper not found (builtinheap not loaded)');
  EmitCallProc(procIdx);
  Patch32(pSkip, EncodeRISCVBEQ(reg_t3, reg_zero, CodeLen - pSkip));
end;

function Rv32IsZeroConst(node: Integer): Boolean;
begin
  Result := (IRKind[node] = IR_CONST_INT) and (IRIVal[node] = 0) and
            not IsFloatRISCV32(IntToTypeKind(IRTk[node]));
end;

function IRLeafWritesOnlyA0A1RISCV32(node: Integer): Boolean;
{ IREmitNodeRISCV32 / EmitNode64RISCV32 of this node writes a0/a1 and nothing
  else: an integer constant, or a by-value frame local reached as off(s0)
  (one word, or both words of a 64-bit slot). Anything else may use t0..t6 or
  the stack, so a caller holding a value in a temp must spill around it. }
var si: Integer; tk: TTypeKind;
begin
  Result := False;
  if IRKind[node] = IR_CONST_INT then
  begin
    Result := True;
    Exit;
  end;
  if IRKind[node] <> IR_LOAD_SYM then Exit;
  si := IRA[node];
  if LeafLoadSymFoldsRISCV32(si) then
  begin
    Result := True;
    Exit;
  end;
  tk := Syms[si].TypeKind;
  Result := Is64BitRISCV32(tk) and FrameSlot64FoldsRISCV32(si);
end;

type TRv32SlowBranches = array[0..3] of record at, r1, r2: Integer; end;

procedure EmitDiv64FastPathRISCV32(right: Integer; wantMod, signedOp: Boolean;
  var slowAt: TRv32SlowBranches; var nSlow: Integer; var pDone: Integer);
{ A 64-bit div/mod whose operands both fit 32 bits -- nearly every one in
  practice (IntToStr's digit loop, seconds-per-day splits) -- is one
  div/divu or rem/remu, inline. Pre: dividend t0:t1, divisor a0:a1, already
  through the zero check, so the divisor is not zero. Post: the result in
  a0:a1 and a jump to .done (pDone, patched by the caller), or a fall into
  the slow path with t0:t1 / a0:a1 untouched. Signed fits means the high word
  is the low word's sign; a divisor of -1 also goes slow, because
  Low(LongInt) div -1 overflows 32 bits. A constant divisor in range needs
  no test at run time. Before this, every such divide called the out-of-line
  helper: ~10% slower CSV output on the thermostat brain than libgcc's
  __divdi3, which has the same shortcut. }
var dv: Int64; divisorKnown: Boolean; i: Integer;

  procedure SlowIfNe(r1, r2: Integer);
  begin
    slowAt[nSlow].at := CodeLen;
    slowAt[nSlow].r1 := r1;
    slowAt[nSlow].r2 := r2;
    rv32_bne(r1, r2, 0);
    Inc(nSlow);
  end;

begin
  divisorKnown := False;
  if IRKind[right] = IR_CONST_INT then
  begin
    dv := IRIVal[right];
    if signedOp then divisorKnown := (dv >= 1) and (dv <= High(LongInt))
    else divisorKnown := (dv >= 1) and (dv <= High(LongWord));
  end;
  if signedOp then
  begin
    rv32_srai(reg_t5, reg_t0, 31);
    SlowIfNe(reg_t5, reg_t1);
    if not divisorKnown then
    begin
      rv32_srai(reg_t5, reg_a0, 31);
      SlowIfNe(reg_t5, reg_a1);
      rv32_addi(reg_t5, reg_a0, 1);
      rv32_sltiu(reg_t5, reg_t5, 1);       { 1 iff the divisor is -1 }
      SlowIfNe(reg_t5, reg_zero);
    end;
    if wantMod then rv32_rem(reg_a0, reg_t0, reg_a0)
    else rv32_div(reg_a0, reg_t0, reg_a0);
    rv32_srai(reg_a1, reg_a0, 31);
  end
  else
  begin
    if divisorKnown then SlowIfNe(reg_t1, reg_zero)
    else
    begin
      rv32_or(reg_t5, reg_t1, reg_a1);
      SlowIfNe(reg_t5, reg_zero);
    end;
    if wantMod then rv32_remu(reg_a0, reg_t0, reg_a0)
    else rv32_divu(reg_a0, reg_t0, reg_a0);
    rv32_addi(reg_a1, reg_zero, 0);
  end;
  pDone := CodeLen;
  rv32_jal(reg_zero, 0);                   { -> .done (patched by the caller) }
  for i := 0 to nSlow - 1 do
    Patch32(slowAt[i].at, EncodeRISCVBNE(slowAt[i].r1, slowAt[i].r2,
      CodeLen - slowAt[i].at));
end;

procedure EmitBinop64RISCV32(left, right, op: Integer; signedOp: Boolean;
  qchk, qchkUns: Boolean);
{ (left OP right) as a 64-bit op. left spilled to the stack, right -> a0:a1, left
  popped into t0:t1. Arithmetic/bit ops leave a0:a1; comparisons leave 0/1 in a0. }
var procIdx, nSlow, pDone: Integer; slowAt: TRv32SlowBranches; k: Int64;
    rtk: TTypeKind; kc: Boolean; klo, khi: Integer;

  procedure WordOp(r: Integer; c: Integer);
  { r := r op c, one word of an and/or/xor with a constant; nothing when c
    is op's identity, a constant when it is op's absorbing value. }
  begin
    if op = Ord(tkAnd) then
    begin
      if c = -1 then Exit;
      if c = 0 then rv32_addi(r, reg_zero, 0)
      else if FitsImm12RISCV32(c) then rv32_andi(r, r, c)
      else begin EmitLoadImmRISCV32(reg_t3, c); rv32_and(r, r, reg_t3); end;
    end
    else if op = Ord(tkOr) then
    begin
      if c = 0 then Exit;
      if c = -1 then rv32_addi(r, reg_zero, -1)
      else if FitsImm12RISCV32(c) then rv32_ori(r, r, c)
      else begin EmitLoadImmRISCV32(reg_t3, c); rv32_or(r, r, reg_t3); end;
    end
    else
    begin
      if c = 0 then Exit;
      if FitsImm12RISCV32(c) then rv32_xori(r, r, c)
      else begin EmitLoadImmRISCV32(reg_t3, c); rv32_xor(r, r, reg_t3); end;
    end;
  end;

  procedure WordDiff(dst, r: Integer; c: Integer);
  { dst := r xor c, zero iff the word equals c; dst is r itself when c = 0 }
  begin
    if c = 0 then begin if dst <> r then rv32_addi(dst, r, 0); end
    else if FitsImm12RISCV32(c) then rv32_xori(dst, r, c)
    else begin EmitLoadImmRISCV32(dst, c); rv32_xor(dst, r, dst); end;
  end;

begin
  { A constant right operand, unchecked, as the 64-bit value
    EmitNode64RISCV32 would leave in a0:a1 for it: a narrower constant is
    widened by its own type's signedness. }
  kc := False;
  if not qchk and Rv32ConstIntValue(right, k) then
  begin
    kc := True;
    rtk := IntToTypeKind(IRTk[right]);
    if not Is64BitRISCV32(rtk) then
    begin
      if TypeSigned(rtk) then k := Low32(k)
      else k := Int64(Low32(k)) and $FFFFFFFF;
    end;
    klo := Low32(k);
    khi := Low32(k shr 32);
  end;

  { left +/- a constant that fits addi's 12 bits: done in place.
    The low word adds the sign-extended immediate; its carry out is
    (result <u addend), and sltiu sign-extends the same immediate to exactly
    that addend, for a negative one too. The high word adds the carry, and
    the immediate's own high word (-1) when it is negative. }
  if kc and ((op = Ord(tkPlus)) or (op = Ord(tkMinus))) then
  begin
    if op = Ord(tkMinus) then k := -k;
    if (k >= -2048) and (k <= 2047) then
    begin
      EmitNode64RISCV32(left);
      if k <> 0 then
      begin
        rv32_addi(reg_a0, reg_a0, Integer(k));
        rv32_sltiu(reg_t3, reg_a0, Integer(k));    { carry out of the low word }
        rv32_add(reg_a1, reg_a1, reg_t3);
        if k < 0 then rv32_addi(reg_a1, reg_a1, -1);
      end;
      Exit;
    end;
    if op = Ord(tkMinus) then kc := False;     { not commutative: general path }
  end;

  { left and/or/xor a constant: word by word in place; `and $FFFF...` is
    nothing at all, a zero high mask one li. }
  if kc and ((op = Ord(tkAnd)) or (op = Ord(tkOr)) or (op = Ord(tkXor))) then
  begin
    EmitNode64RISCV32(left);
    WordOp(reg_a0, klo);
    WordOp(reg_a1, khi);
    Exit;
  end;

  { left shifted by a constant: the count is known, so the shift is the fixed
    word sequence for that count, in place on a0:a1. The general path below
    loads the count and runs the variable sequence (two branches, ~18
    instructions), which was every `x shr 11` and every inlined Sar of a
    real app's Int64 sensor math (remote_thermostat BmpTemp: 6 such). Same
    semantics as that path: count and 63, a narrow logical shr zeroes the
    high word first, a narrow shl re-extends its low 32 bits after. }
  if kc and ((op = Ord(tkShl)) or (op = Ord(tkShr)) or (op = Ord(tkShrLogical))) then
  begin
    EmitNode64RISCV32(left);
    klo := klo and 63;
    if op = Ord(tkShl) then
    begin
      if klo >= 32 then
      begin
        rv32_slli(reg_a1, reg_a0, klo - 32);
        rv32_addi(reg_a0, reg_zero, 0);
      end
      else if klo > 0 then
      begin
        rv32_srli(reg_t4, reg_a0, 32 - klo);
        rv32_slli(reg_a1, reg_a1, klo);
        rv32_or(reg_a1, reg_a1, reg_t4);
        rv32_slli(reg_a0, reg_a0, klo);
      end;
      if TypeSlotSize(IntToTypeKind(IRTk[left])) < 8 then
      begin
        if TypeSigned(IntToTypeKind(IRTk[left])) then
          rv32_srai(reg_a1, reg_a0, 31)
        else
          rv32_addi(reg_a1, reg_zero, 0);
      end;
    end
    else if op = Ord(tkShrLogical) then
    begin
      if (op = Ord(tkShrLogical)) and (TypeSlotSize(IntToTypeKind(IRTk[left])) < 8) then
        rv32_addi(reg_a1, reg_zero, 0);
      if klo >= 32 then
      begin
        rv32_srli(reg_a0, reg_a1, klo - 32);
        rv32_addi(reg_a1, reg_zero, 0);
      end
      else if klo > 0 then
      begin
        rv32_slli(reg_t4, reg_a1, 32 - klo);
        rv32_srli(reg_a0, reg_a0, klo);
        rv32_or(reg_a0, reg_a0, reg_t4);
        rv32_srli(reg_a1, reg_a1, klo);
      end;
    end
    else
    begin
      if klo >= 32 then
      begin
        rv32_srai(reg_a0, reg_a1, klo - 32);
        rv32_srai(reg_a1, reg_a1, 31);
      end
      else if klo > 0 then
      begin
        rv32_slli(reg_t4, reg_a1, 32 - klo);
        rv32_srli(reg_a0, reg_a0, klo);
        rv32_or(reg_a0, reg_a0, reg_t4);
        rv32_srai(reg_a1, reg_a1, klo);
      end;
    end;
    Exit;
  end;

  { left = / <> a constant: each word's difference, or-ed, tested for zero.
    `x = 0` is or + seqz. }
  if kc and ((op = Ord(tkEq)) or (op = Ord(tkNeq))) then
  begin
    EmitNode64RISCV32(left);
    if k = 0 then rv32_or(reg_t3, reg_a0, reg_a1)
    else
    begin
      WordDiff(reg_t3, reg_a0, klo);
      WordDiff(reg_t4, reg_a1, khi);
      rv32_or(reg_t3, reg_t3, reg_t4);
    end;
    if op = Ord(tkEq) then rv32_sltiu(reg_a0, reg_t3, 1)
    else rv32_sltu(reg_a0, reg_zero, reg_t3);
    Exit;
  end;

  { signed left < 0 / >= 0 is the sign bit }
  if kc and (k = 0) and signedOp and ((op = Ord(tkLt)) or (op = Ord(tkGe))) then
  begin
    EmitNode64RISCV32(left);
    rv32_srli(reg_a0, reg_a1, 31);
    if op = Ord(tkGe) then rv32_xori(reg_a0, reg_a0, 1);
    Exit;
  end;

  { Any other constant right operand of a commutative op, or of a compare
    (mirrored): the constant loads straight into t0:t1 as the LEFT operand
    and the value stays in a0:a1 -- no move of left, no push. }
  if kc and ((op = Ord(tkPlus)) or (op = Ord(tkStar)) or
     (op = Ord(tkLt)) or (op = Ord(tkGe)) or (op = Ord(tkGt)) or (op = Ord(tkLe))) then
  begin
    EmitNode64RISCV32(left);
    EmitLoadImmRISCV32(reg_t0, klo);
    EmitLoadImmRISCV32(reg_t1, khi);
    if op = Ord(tkLt) then op := Ord(tkGt)
    else if op = Ord(tkGt) then op := Ord(tkLt)
    else if op = Ord(tkLe) then op := Ord(tkGe)
    else if op = Ord(tkGe) then op := Ord(tkLe);
  end
  else
  begin
  EmitNode64RISCV32(left);
  if IRLeafWritesOnlyA0A1RISCV32(right) then
  begin
    { right cannot touch t0:t1, so left waits there instead of on the stack:
      two moves against six instructions of push and pop }
    rv32_addi(reg_t0, reg_a0, 0);
    rv32_addi(reg_t1, reg_a1, 0);
    EmitNode64RISCV32(right);
  end
  else
  begin
    rv32_addi(reg_sp, reg_sp, -8);
    rv32_sw(reg_a0, reg_sp, 0);
    rv32_sw(reg_a1, reg_sp, 4);
    EmitNode64RISCV32(right);             { right -> a0:a1 }
    rv32_lw(reg_t0, reg_sp, 0);           { left.lo (dividend.lo) }
    rv32_lw(reg_t1, reg_sp, 4);           { left.hi }
    rv32_addi(reg_sp, reg_sp, 8);
  end;
  end;

  if (op = Ord(tkDiv)) or (op = Ord(tkMod)) then
  begin
    { dividend in t0:t1, divisor in a0:a1 }
    if not Rv32DivisorIsNonzeroConst(right, True) then EmitDivZeroCheckRV32(False);
    nSlow := 0;
    EmitDiv64FastPathRISCV32(right, op = Ord(tkMod), signedOp, slowAt, nSlow, pDone);
    procIdx := Rv32DivHelperProc(signedOp);
    if procIdx >= 0 then
    begin
      { one call to the shared helper instead of the inline long division:
        a in a0:a1, b in a2:a3, wantMod in a4. }
      rv32_addi(reg_a2, reg_a0, 0);
      rv32_addi(reg_a3, reg_a1, 0);
      rv32_addi(reg_a0, reg_t0, 0);
      rv32_addi(reg_a1, reg_t1, 0);
      if op = Ord(tkMod) then rv32_addi(reg_a4, reg_zero, 1)
      else rv32_addi(reg_a4, reg_zero, 0);
      EmitCallProc(procIdx);              { a0:a1 = result }
    end
    else if signedOp then EmitIDivMod64RISCV32(op = Ord(tkMod))
    else EmitUDivMod64RISCV32(op = Ord(tkMod));
    Patch32(pDone, EncodeRISCVJAL(reg_zero, CodeLen - pDone));
  end
  else if op = Ord(tkPlus) then
  begin
    if qchk then rv32_addi(reg_t6, reg_a1, 0);  { save b_hi (clobbered below) }
    rv32_add(reg_t2, reg_t0, reg_a0);   { lo = t0 + a0 }
    rv32_sltu(reg_t3, reg_t2, reg_t0);  { carry }
    rv32_add(reg_a1, reg_t1, reg_a1);   { hi = t1 + a1 }
    rv32_add(reg_a1, reg_a1, reg_t3);   { hi += carry }
    rv32_addi(reg_a0, reg_t2, 0);
    if qchk then
    begin
      { {$Q+}: no flags on RISC-V — derive the 64-bit verdict into t3.
        Unsigned: wrapped iff result < left. Signed: operand signs equal
        and result sign differs. Checked MUL is not ported here yet. }
      if qchkUns then
      begin
        rv32_sltu(reg_t3, reg_a1, reg_t1);   { r_hi < a_hi }
        rv32_xor(reg_t4, reg_a1, reg_t1);
        rv32_sltiu(reg_t4, reg_t4, 1);       { hi equal }
        rv32_sltu(reg_t5, reg_a0, reg_t0);   { r_lo < a_lo }
        rv32_and(reg_t4, reg_t4, reg_t5);
        rv32_or(reg_t3, reg_t3, reg_t4);
      end
      else
      begin
        rv32_xor(reg_t3, reg_t1, reg_a1);    { a_hi ^ r_hi }
        rv32_xor(reg_t4, reg_t6, reg_a1);    { b_hi ^ r_hi }
        rv32_and(reg_t3, reg_t3, reg_t4);
        rv32_srli(reg_t3, reg_t3, 31);
      end;
      EmitOvfTrapRISCV32;
    end;
  end
  else if op = Ord(tkMinus) then
  begin
    if qchk then
    begin
      if qchkUns then
      begin
        { unsigned borrow iff left < right, computed before anything moves }
        rv32_sltu(reg_t6, reg_t1, reg_a1);   { a_hi < b_hi }
        rv32_xor(reg_t4, reg_t1, reg_a1);
        rv32_sltiu(reg_t4, reg_t4, 1);
        rv32_sltu(reg_t5, reg_t0, reg_a0);
        rv32_and(reg_t4, reg_t4, reg_t5);
        rv32_or(reg_t6, reg_t6, reg_t4);     { t6 = borrow verdict }
      end
      else
        rv32_addi(reg_t6, reg_a1, 0);        { save b_hi }
    end;
    rv32_sltu(reg_t3, reg_t0, reg_a0);  { borrow }
    rv32_sub(reg_t2, reg_t0, reg_a0);   { lo }
    rv32_sub(reg_a1, reg_t1, reg_a1);   { hi }
    rv32_sub(reg_a1, reg_a1, reg_t3);   { hi -= borrow }
    rv32_addi(reg_a0, reg_t2, 0);
    if qchk then
    begin
      if qchkUns then
        rv32_addi(reg_t3, reg_t6, 0)
      else
      begin
        rv32_xor(reg_t3, reg_t1, reg_t6);    { a_hi ^ b_hi }
        rv32_xor(reg_t4, reg_t1, reg_a1);    { a_hi ^ r_hi }
        rv32_and(reg_t3, reg_t3, reg_t4);
        rv32_srli(reg_t3, reg_t3, 31);
      end;
      EmitOvfTrapRISCV32;
    end;
  end
  else if op = Ord(tkStar) then
  begin
    if qchk and qchkUns then
    begin
      { {$Q+} unsigned checked mul: the 128-bit product's high 64 bits are
        non-zero iff BOTH hi words non-zero, either cross-product's high
        half non-zero, or the result-hi sum carries out. Verdict built in
        t6 BEFORE the product (operands still intact); signed checked mul
        stays deferred on the 32-bit pairs. }
      rv32_sltu(reg_t2, reg_zero, reg_t1);   { a_hi <> 0 }
      rv32_sltu(reg_t3, reg_zero, reg_a1);   { b_hi <> 0 }
      rv32_and(reg_t6, reg_t2, reg_t3);
      rv32_mulhu(reg_t2, reg_t0, reg_a1);    { high(Alo*Bhi) }
      rv32_sltu(reg_t2, reg_zero, reg_t2);
      rv32_or(reg_t6, reg_t6, reg_t2);
      rv32_mulhu(reg_t2, reg_t1, reg_a0);    { high(Ahi*Blo) }
      rv32_sltu(reg_t2, reg_zero, reg_t2);
      rv32_or(reg_t6, reg_t6, reg_t2);
      rv32_mulhu(reg_t2, reg_t0, reg_a0);    { m = high(Alo*Blo) }
      rv32_mul(reg_t3, reg_t0, reg_a1);      { x = low(Alo*Bhi) }
      rv32_add(reg_t4, reg_t2, reg_t3);      { m + x }
      rv32_sltu(reg_t5, reg_t4, reg_t2);     { carry1 }
      rv32_or(reg_t6, reg_t6, reg_t5);
      rv32_mul(reg_t3, reg_t1, reg_a0);      { y = low(Ahi*Blo) }
      rv32_add(reg_t4, reg_t4, reg_t3);      { + y }
      rv32_sltu(reg_t5, reg_t4, reg_t3);     { carry2 }
      rv32_or(reg_t6, reg_t6, reg_t5);
    end;
    { low 64 of (t1:t0) * (a1:a0) }
    rv32_mul(reg_t2, reg_t0, reg_a0);    { lo = low(Alo*Blo) }
    rv32_mulhu(reg_t3, reg_t0, reg_a0);  { high(Alo*Blo) }
    rv32_mul(reg_t4, reg_t0, reg_a1);    { low(Alo*Bhi) }
    rv32_mul(reg_t5, reg_t1, reg_a0);    { low(Ahi*Blo) }
    rv32_add(reg_a1, reg_t3, reg_t4);
    rv32_add(reg_a1, reg_a1, reg_t5);
    rv32_addi(reg_a0, reg_t2, 0);
    if qchk and qchkUns then
    begin
      rv32_addi(reg_t3, reg_t6, 0);
      EmitOvfTrapRISCV32;
    end;
  end
  else if op = Ord(tkAnd) then
  begin
    rv32_and(reg_a0, reg_t0, reg_a0);
    rv32_and(reg_a1, reg_t1, reg_a1);
  end
  else if op = Ord(tkOr) then
  begin
    rv32_or(reg_a0, reg_t0, reg_a0);
    rv32_or(reg_a1, reg_t1, reg_a1);
  end
  else if op = Ord(tkXor) then
  begin
    rv32_xor(reg_a0, reg_t0, reg_a0);
    rv32_xor(reg_a1, reg_t1, reg_a1);
  end
  else if op = Ord(tkShl) then
  begin
    { count = a0 (& 63); value = t0:t1 -> a0:a1 }
    EmitAsmRv32([
      'andi t5, a0, 63',
      'addi t2, zero, 32',
      'bgeu t5, t2, .big',
      'beq t5, zero, .zero',
      'sub t3, t2, t5',      { 32 - n }
      'srl t4, t0, t3',      { lo >> (32-n) }
      'sll a1, t1, t5',      { hi << n }
      'or a1, a1, t4',
      'sll a0, t0, t5',      { lo << n }
      'j .end',
      '.big:',
      'sub t3, t5, t2',      { n - 32 }
      'sll a1, t0, t3',      { lo << (n-32) }
      'addi a0, zero, 0',
      'j .end',
      '.zero:',
      'addi a0, t0, 0',
      'addi a1, t1, 0',
      '.end:'
    ]);
    if TypeSlotSize(IntToTypeKind(IRTk[left])) < 8 then
    begin
      { <8-byte operand: Pascal shl operates at the OPERAND's width — result
        is the low 32 bits, sign/zero-extended (mirrors x86-64/arm32/i386,
        bug-shl-signed-integer-width / pasmith --wide --cross seed 60). }
      if TypeSigned(IntToTypeKind(IRTk[left])) then
        rv32_srai(reg_a1, reg_a0, 31)
      else
        rv32_addi(reg_a1, reg_zero, 0);
    end;
  end
  else if op = Ord(tkShrLogical) then
  { Pascal 'shr' or C's '>>' of an unsigned value: logical on Int64/UInt64.
    tkShr is always the arithmetic one; signedOp is no guide here, it is also
    false for a signed value shifted by an unsigned COUNT.
    bug-c-a-signed-shift-by-an-unsigned-count-loses-the-sign }
  begin
    { <8-byte operand reaches here SIGN-EXTENDED by the 64-bit promotion, but
      Pascal shr is a 32-bit LOGICAL shift at the operand's width: zero the
      hi word first (longint($80000000) shr 9 = 4194304, not -4194304). }
    if (op = Ord(tkShrLogical)) and (TypeSlotSize(IntToTypeKind(IRTk[left])) < 8) then
      rv32_addi(reg_t1, reg_zero, 0);
    EmitAsmRv32([
      'andi t5, a0, 63',
      'addi t2, zero, 32',
      'bgeu t5, t2, .big',
      'beq t5, zero, .zero',
      'sub t3, t2, t5',      { 32 - n }
      'sll t4, t1, t3',      { hi << (32-n) }
      'srl a0, t0, t5',      { lo >> n }
      'or a0, a0, t4',
      'srl a1, t1, t5',      { hi >> n }
      'j .end',
      '.big:',
      'sub t3, t5, t2',      { n - 32 }
      'srl a0, t1, t3',      { hi >> (n-32) }
      'addi a1, zero, 0',
      'j .end',
      '.zero:',
      'addi a0, t0, 0',
      'addi a1, t1, 0',
      '.end:'
    ]);
  end
  else if op = Ord(tkShr) then   { C signed '>>': arithmetic (sign-propagating) }
  begin
    EmitAsmRv32([
      'andi t5, a0, 63',
      'addi t2, zero, 32',
      'bgeu t5, t2, .big',
      'beq t5, zero, .zero',
      'sub t3, t2, t5',      { 32 - n }
      'sll t4, t1, t3',      { hi << (32-n) }
      'srl a0, t0, t5',      { lo >> n (logical for lo) }
      'or a0, a0, t4',
      'sra a1, t1, t5',      { hi >>a n (arithmetic) }
      'j .end',
      '.big:',
      'sub t3, t5, t2',      { n - 32 }
      'sra a0, t1, t3',      { hi >>a (n-32) }
      'srai a1, t1, 31',     { sign-fill high word }
      'j .end',
      '.zero:',
      'addi a0, t0, 0',
      'addi a1, t1, 0',
      '.end:'
    ]);
  end
  else if (op = Ord(tkEq)) or (op = Ord(tkNeq)) then
  begin
    rv32_xor(reg_t3, reg_t0, reg_a0);
    rv32_xor(reg_t4, reg_t1, reg_a1);
    rv32_or(reg_t3, reg_t3, reg_t4);
    rv32_sltu(reg_t3, reg_zero, reg_t3);   { t3 = (a <> b) }
    if op = Ord(tkEq) then rv32_xori(reg_a0, reg_t3, 1)
    else rv32_addi(reg_a0, reg_t3, 0);
  end
  else if (op = Ord(tkLt)) or (op = Ord(tkGe)) then
  begin
    { a0 = (left < right): hi compare (signed/unsigned) then unsigned lo tiebreak }
    if signedOp then rv32_slt(reg_t3, reg_t1, reg_a1)
    else rv32_sltu(reg_t3, reg_t1, reg_a1);
    rv32_sltu(reg_t4, reg_t0, reg_a0);
    rv32_xor(reg_t5, reg_t1, reg_a1);
    rv32_sltu(reg_t5, reg_zero, reg_t5);
    rv32_xori(reg_t5, reg_t5, 1);          { hi equal }
    rv32_and(reg_t4, reg_t5, reg_t4);
    rv32_or(reg_a0, reg_t3, reg_t4);
    if op = Ord(tkGe) then rv32_xori(reg_a0, reg_a0, 1);   { ge = not lt }
  end
  else if (op = Ord(tkGt)) or (op = Ord(tkLe)) then
  begin
    { a0 = (left > right) = (right < left) }
    if signedOp then rv32_slt(reg_t3, reg_a1, reg_t1)
    else rv32_sltu(reg_t3, reg_a1, reg_t1);
    rv32_sltu(reg_t4, reg_a0, reg_t0);
    rv32_xor(reg_t5, reg_t1, reg_a1);
    rv32_sltu(reg_t5, reg_zero, reg_t5);
    rv32_xori(reg_t5, reg_t5, 1);
    rv32_and(reg_t4, reg_t5, reg_t4);
    rv32_or(reg_a0, reg_t3, reg_t4);
    if op = Ord(tkLe) then rv32_xori(reg_a0, reg_a0, 1);   { le = not gt }
  end
  else
    Error('target riscv32: 64-bit binop operator not yet supported');
end;

procedure EmitFloatConvRISCV32(srcTk, dstTk: TTypeKind);
{ Value already in a0 (single) or a0:a1 (double). Repack in place to dstTk.
  Both kinds are float here. }
var procIdx: Integer;
begin
  if srcTk = tyExtended then srcTk := tyDouble;   { the same value in a0:a1 }
  if dstTk = tyExtended then dstTk := tyDouble;
  if srcTk = dstTk then Exit;
  if (srcTk = tySingle) and (dstTk = tyDouble) then
    procIdx := FindProc('__pxx_s2d')          { a0 -> a0:a1 }
  else if (srcTk = tyDouble) and (dstTk = tySingle) then
    procIdx := FindProc('__pxx_d2s')          { a0:a1 -> a0 }
  else
  begin
    Error('target riscv32: unsupported float-to-float conversion');
    Exit;
  end;
  if procIdx < 0 then Error(SoftFloatMissing('__pxx_s2d/__pxx_d2s'));
  EmitCallProc(procIdx);
end;

procedure EmitFloatOperandRISCV32(node: Integer; wantTk: TTypeKind);
{ Emit node and leave its value coerced to wantTk (a float kind) in a0 / a0:a1.
  Source may be a float (repacked) or a 32-bit integer (i2s/i2d). }
var ntk: TTypeKind; procIdx: Integer;
begin
  ntk := IntToTypeKind(IRTk[node]);
  if IsFloatRISCV32(ntk) then
  begin
    if IsDoubleLikeRISCV32(ntk) then EmitNode64RISCV32(node) else IREmitNodeRISCV32(node);
    EmitFloatConvRISCV32(ntk, wantTk);
  end
  else
  begin
    if (ntk = tyInt64) or (ntk = tyUInt64) then
    begin
      EmitNode64RISCV32(node);                 { a0:a1 = 64-bit int }
      if ntk = tyUInt64 then procIdx := FindProc('__pxx_ul2d')
      else procIdx := FindProc('__pxx_l2d');
      if procIdx < 0 then Error(SoftFloatMissing('__pxx_l2d'));
      EmitCallProc(procIdx);                   { a0:a1 = double bits }
      EmitFloatConvRISCV32(tyDouble, wantTk);
      Exit;
    end;
    if (ntk = tyUInt32) or (ntk = tyNativeUInt) then
    begin
      { UNSIGNED 32-bit: __pxx_i2s/i2d read a0 as SIGNED, so a Cardinal >= 2^31
        converted negative — `(double)4294967295u` was -1
        (bug-c-int64-to-double-cast-truncates-on-32bit). Zero-extend into the
        64-bit pair and reuse the proven unsigned kernel rather than adding a
        u2d; a1 must be cleared AFTER the node emits (it may clobber a1). }
      IREmitNodeRISCV32(node);                 { a0 = value }
      rv32_addi(reg_a1, reg_zero, 0);          { a1 = 0 (zero-extend) }
      procIdx := FindProc('__pxx_ul2d');
      if procIdx < 0 then Error(SoftFloatMissing('__pxx_ul2d'));
      EmitCallProc(procIdx);                   { a0:a1 = double bits }
      EmitFloatConvRISCV32(tyDouble, wantTk);
      Exit;
    end;
    IREmitNodeRISCV32(node);                   { a0 = 32-bit int }
    if wantTk = tySingle then procIdx := FindProc('__pxx_i2s')
    else procIdx := FindProc('__pxx_i2d');
    if procIdx < 0 then Error(SoftFloatMissing('__pxx_i2s/__pxx_i2d'));
    EmitCallProc(procIdx);
  end;
end;

function Rv32CodeWord(pos: Integer): Int64;
{ the emitted instruction word at pos, unsigned }
begin
  Result := Int64(Code[pos]) or (Int64(Code[pos + 1]) shl 8) or
            (Int64(Code[pos + 2]) shl 16) or (Int64(Code[pos + 3]) shl 24);
end;

function Rv32RetractArgPushes(w: Integer): Boolean;
{ Undo the last argument's push when it is the last thing emitted: the final
  w pairs must read exactly `addi sp,sp,-4 / sw a<j>,0(sp)` for j = 0..w-1,
  i.e. word j of the value pushed from a<j>, which is how every one- and
  two-word argument arm ends. Anything else (a set or a by-value aggregate
  pushed from t1, a padding word, three or more words) is left alone. On
  success the bytes are dropped and word j is still live in a<j>.

  Safe to drop because the pairs carry no fixup -- they are register and sp
  arithmetic only -- and nothing records a code offset inside them. }
var j, pos, st, ln, h: Integer;
begin
  Result := False;
  if (w < 1) or (w > 2) then Exit;
  if RvcOn then
  begin
    { --rv32-rvc: either pair member may be the 16-bit form, so the bytes
      alone cannot say where an instruction starts; the encoder's ring of
      recent instructions does. }
    pos := CodeLen;
    for j := w - 1 downto 0 do
    begin
      if not RvRecentInsn(2 * (w - 1 - j), st, ln) then Exit;                { sw a<j>,0(sp) }
      if ln = 2 then
      begin
        h := Code[st] or (Code[st + 1] shl 8);
        if h <> $C02A + 4 * j then Exit;                                         { c.swsp a<j>,0 }
      end
      else if Rv32CodeWord(st) <> ((Int64(reg_a0 + j) shl 20) or $12023) then Exit;
      if not RvRecentInsn(2 * (w - 1 - j) + 1, st, ln) then Exit;            { addi sp,sp,-4 }
      if ln = 2 then
      begin
        h := Code[st] or (Code[st + 1] shl 8);
        if h <> $1171 then Exit;                                                 { c.addi sp,-4 }
      end
      else if Rv32CodeWord(st) <> $FFC10113 then Exit;
      pos := st;
    end;
    CodeLen := pos;
    RvForgetFrom(pos);
    Result := True;
    Exit;
  end;
  if CodeLen < 8 * w then Exit;
  pos := CodeLen - 8 * w;
  for j := 0 to w - 1 do
  begin
    if Rv32CodeWord(pos + 8 * j) <> $FFC10113 then Exit;                     { addi sp,sp,-4 }
    if Rv32CodeWord(pos + 8 * j + 4) <> ((Int64(reg_a0 + j) shl 20) or $12023) then Exit;  { sw a<j>,0(sp) }
  end;
  CodeLen := pos;
  Result := True;
end;

function Rv32SameLow32(n: Integer): Integer;
{ A node whose low 32 bits already ARE n's value, or -1: n is
  `(x xor 2^31) - 2^31` (a sign-extension from 32 bits, which is how a cast to
  a 32-bit signed type arrives) or `x and $FFFFFFFF`, over any number of
  either. On a 32-bit register both are the value itself, and a cast like
  `NativeInt(7)` cost five instructions on a constant the fold refused, since
  the xor's intermediate overflows the type. }
var l, r: Integer;
  function IsK(c: Integer; k: Int64): Boolean;
  begin
    Result := (IRKind[c] = IR_CONST_INT) and (IRIVal[c] = k);
  end;
begin
  Result := -1;
  while (n >= 0) and (IRKind[n] = IR_BINOP) and (IRIVal[n] = 0) do
  begin
    l := IRA[n]; r := IRB[n];
    if (IRC[n] = Ord(tkMinus)) and IsK(r, 2147483648) and (IRKind[l] = IR_BINOP) and
       (IRIVal[l] = 0) and (IRC[l] = Ord(tkXor)) and IsK(IRB[l], 2147483648) then
      n := IRA[l]
    else if (IRC[n] = Ord(tkAnd)) and (IsK(r, 4294967295) or IsK(r, -1)) then
      n := l
    else Break;
    Result := n;
  end;
end;

function Rv32ConstIntValue(n: Integer; var v: Int64): Boolean;
{ The value of an integer constant, or of a + - * and or xor over two of them
  (nested), when it is exactly representable in the node's own type -- so the
  fold cannot change a value the code computes today, whatever width a
  consumer reads it at. A result that would wrap, an overflow-checked op
  ({$Q+}), and every other operator are left to run.

  Named constants make these: `8 or PXX_ALLOC_NOZERO`, `SECS * 1000 * 1000`.
  On riscv32 a 64-bit one costs a dozen instructions through t0:t1, and the
  IDF runtime is written in Int64 throughout. }
const
  BIG = Int64(1) shl 62;
  HALF = Int64(1) shl 31;
var a, b, r: Int64; op: Integer; tk: TTypeKind;
begin
  Result := False;
  if n < 0 then Exit;
  tk := IntToTypeKind(IRTk[n]);
  if not (Ord(tk) in [1, 7..16]) then Exit;
  if IRKind[n] = IR_CONST_INT then
  begin
    v := IRIVal[n];
    Result := (tk <> tyUInt64) or (v >= 0);
    Exit;
  end;
  if (IRKind[n] = IR_NOT) or (IRKind[n] = IR_NEG) then
  begin
    { `not 7` in `(n + 7) and not 7`: bitwise not / negation of an integer
      constant. A result outside the node's type (not of an unsigned
      constant) fails the range check below and is left to run. }
    if not Rv32ConstIntValue(IRA[n], a) then Exit;
    if IRKind[n] = IR_NOT then r := not a
    else
    begin
      if (a >= BIG) or (a <= -BIG) then Exit;
      r := -a;
    end;
  end
  else if (TypeSlotSize(tk) = 4) and (Rv32SameLow32(n) >= 0) then
  begin
    { a sign-extension or mask from 32 bits of a constant: its low word }
    if not Rv32ConstIntValue(Rv32SameLow32(n), a) then Exit;
    if TypeSigned(tk) then r := Low32(a)
    else r := Int64(Low32(a)) and $FFFFFFFF;
  end
  else
  begin
  if IRKind[n] <> IR_BINOP then Exit;
  if IRIVal[n] <> 0 then Exit;
  op := IRC[n];
  if not ((op = Ord(tkPlus)) or (op = Ord(tkMinus)) or (op = Ord(tkStar)) or
          (op = Ord(tkAnd)) or (op = Ord(tkOr)) or (op = Ord(tkXor))) then Exit;
  if not Rv32ConstIntValue(IRA[n], a) then Exit;
  if not Rv32ConstIntValue(IRB[n], b) then Exit;
  if (op = Ord(tkPlus)) or (op = Ord(tkMinus)) then
  begin
    if (a >= BIG) or (a <= -BIG) or (b >= BIG) or (b <= -BIG) then Exit;
    if op = Ord(tkPlus) then r := a + b else r := a - b;
  end
  else if op = Ord(tkStar) then
  begin
    if (a >= HALF) or (a <= -HALF) or (b >= HALF) or (b <= -HALF) then Exit;
    r := a * b;
  end
  else if op = Ord(tkAnd) then r := a and b
  else if op = Ord(tkOr) then r := a or b
  else r := a xor b;
  end;
  case Ord(tk) of
    7:  if (r < -128) or (r > 127) then Exit;
    8:  if (r < 0) or (r > 255) then Exit;
    9:  if (r < -32768) or (r > 32767) then Exit;
    10: if (r < 0) or (r > 65535) then Exit;
    1, 11, 15: if (r < -HALF) or (r >= HALF) then Exit;
    12, 16: if (r < 0) or (r >= 2 * HALF) then Exit;
    14: if r < 0 then Exit;
  end;
  v := r;
  Result := True;
end;

function Rv32LeafArgOk(procIdx, paramIdx, argNode: Integer): Boolean;
{ The argument at IR_ARG argNode is one word that the generic arm of the
  direct call would push unchanged, and whose value one instruction off s0
  (or an li) produces without touching any other register:
  - a constant or an off(s0) local bound to a plain by-value word parameter
    -- no float, 64-bit, set, record, string or variant on either side, so no
    arm above the generic one would claim it and no conversion inside it
    would apply;
  - a frame local's AnsiString handle bound to a by-value or const AnsiString
    parameter: the generic arm pushes the handle exactly as loaded (only a
    char or frozen-string argument is converted there);
  - the address of a frame local bound to a var/out parameter, when IR_LEA
    yields that address itself (not an array, a string, a variant, or a
    parameter slot that holds a pointer). }
var v, si: Integer; atk, vtk, ptk: TTypeKind; cv: Int64;
  function PlainWord(tk: TTypeKind): Boolean;
  begin
    Result := not (IsFloatRISCV32(tk) or Is64BitRISCV32(tk) or (tk = tySet) or
                   (tk = tyRecord) or (tk = tyAnsiString) or (tk = tyVariant) or
                   (tk = tyChar) or TypeIsFrozenString(tk));
  end;
begin
  Result := False;
  if (procIdx < 0) or (paramIdx >= Procs[procIdx].ParamCount) then Exit;
  if Procs[procIdx].Params[paramIdx].IsArray then Exit;
  v := IRA[argNode];
  if Procs[procIdx].Params[paramIdx].IsRef then
  begin
    if IRKind[v] <> IR_LEA then Exit;
    si := IRA[v];
    if not ((Syms[si].Kind = skLocal) or
            ((Syms[si].Kind = skParam) and not Syms[si].IsRef)) then Exit;
    if Syms[si].IsArray or (Syms[si].TypeKind = tyAnsiString) or
       (Syms[si].TypeKind = tyVariant) or TypeIsFrozenString(Syms[si].TypeKind) then Exit;
    if ABIParamSlotHoldsValueAddr(si) then Exit;
    Result := FitsImm12RISCV32(Syms[si].Offset);
    Exit;
  end;
  ptk := Procs[procIdx].Params[paramIdx].TypeKind;
  atk := IntToTypeKind(IRTk[argNode]);
  vtk := IntToTypeKind(IRTk[v]);
  if ptk = tyAnsiString then
  begin
    if ProcExternal[procIdx] or (atk <> tyAnsiString) or (vtk <> tyAnsiString) then Exit;
    if IRKind[v] <> IR_LOAD_SYM then Exit;
    si := IRA[v];
    Result := LeafLoadSymFoldsRISCV32(si) and (Syms[si].TypeKind = tyAnsiString) and
      not Syms[si].IsArray;
    Exit;
  end;
  if not PlainWord(ptk) then Exit;
  { a constant, or constants folded, is its low word whatever its own width
    or its wrapper's: the arm is chosen by the PARAMETER's type, and the
    generic one pushes a0 -- the low word -- after emitting it }
  if Rv32ConstIntValue(v, cv) then begin Result := True; Exit; end;
  if not (PlainWord(atk) and PlainWord(vtk)) then Exit;
  if IRKind[v] = IR_CONST_INT then Result := True
  else if IRKind[v] = IR_LOAD_SYM then
    Result := LeafLoadSymFoldsRISCV32(IRA[v]) and PlainWord(Syms[IRA[v]].TypeKind);
end;

function Rv32TrailingLeafArgs(procIdx, paramIdx, argNode: Integer): Integer;
{ How many arguments from argNode to the end of the list, when every one of
  them is Rv32LeafArgOk; 0 otherwise. }
var n: Integer;
begin
  Result := 0;
  n := 0;
  while argNode <> -1 do
  begin
    if not Rv32LeafArgOk(procIdx, paramIdx + n, argNode) then Exit;
    Inc(n);
    argNode := IRB[argNode];
  end;
  Result := n;
end;

function Rv32PureLastWordArg(procIdx, paramIdx, argNode: Integer): Boolean;
{ The LAST argument, one plain word (the shapes Rv32LeafArgOk's PlainWord
  admits, by value) whose evaluation only loads and computes
  (Rv32AddrRunsNothing). The leaf arguments before it are frame locals and
  constants it cannot change, so it may be evaluated first, straight into its
  own register, and the leaves loaded after -- where they were pushed and
  popped around it. }
var v: Integer; ptk, atk, vtk: TTypeKind;
  function PlainWord(tk: TTypeKind): Boolean;
  begin
    Result := not (IsFloatRISCV32(tk) or Is64BitRISCV32(tk) or (tk = tySet) or
                   (tk = tyRecord) or (tk = tyAnsiString) or (tk = tyVariant) or
                   (tk = tyChar) or TypeIsFrozenString(tk));
  end;
begin
  Result := False;
  if (argNode < 0) or (IRB[argNode] <> -1) then Exit;
  if (procIdx < 0) or (paramIdx >= Procs[procIdx].ParamCount) then Exit;
  if Procs[procIdx].Params[paramIdx].IsArray or Procs[procIdx].Params[paramIdx].IsRef then Exit;
  v := IRA[argNode];
  ptk := Procs[procIdx].Params[paramIdx].TypeKind;
  atk := IntToTypeKind(IRTk[argNode]);
  vtk := IntToTypeKind(IRTk[v]);
  if not (PlainWord(ptk) and PlainWord(atk) and PlainWord(vtk)) then Exit;
  Result := Rv32AddrRunsNothing(v, 0);
end;

procedure Rv32EmitLeafArg(rd, v: Integer);
{ a Rv32LeafArgOk value straight into rd }
var cv: Int64;
begin
  if Rv32ConstIntValue(v, cv) then
    EmitLoadImmRISCV32(rd, Low32(cv))
  else if IRKind[v] = IR_CONST_INT then           { Boolean, pointer: not folded kinds }
    EmitLoadImmRISCV32(rd, Low32(IRIVal[v]))
  else if IRKind[v] = IR_LEA then
    EmitFrameAddrRISCV32(rd, Syms[IRA[v]].Offset)
  else
    EmitLoadVarToRegRISCV32(rd, IRA[v]);
end;

{ A 2 x XLEN scalar (double, int64) wholly on the STACK starts at an 8-byte
  aligned slot: the psABI aligns a stack argument to the greater of its type's
  alignment and XLEN. Argument word k >= 8 sits at [entry_sp + (k-8)*4], so an
  odd k past the register words gets one padding word first. A scalar split
  between a7 and the stack is not padded (it starts at word 7), and neither is
  one in registers -- the even-register rule is a VARIADIC one, applied by the
  variadic arm. gcc put `h2(int, double x5, int k)`'s k four bytes past where
  pxx did, and every argument after a padded slot was read from the wrong
  word. The callee spills (cparser.inc, ir_codegen.inc) skip the same word.
  bug-a-riscv32-stack-doubles-are-not-8-byte-aligned }
procedure Rv32PadStackPair(var nWords: Integer);
begin
  if (nWords >= 9) and ((nWords and 1) = 1) then
  begin
    rv32_addi(reg_sp, reg_sp, -4); rv32_sw(reg_zero, reg_sp, 0);
    Inc(nWords);
  end;
end;

{ A C callee built by gcc or clang finds an 8-byte aligned variadic argument by
  rounding its ADDRESS up to 8, so sp must be 16-aligned at the call, as the
  psABI says. pxx pushes words and calls with sp at any multiple of 4 (its own
  va_arg counts offsets and never minded): a `long long` or `double` in the tail
  of a call to IDF's esp_log_write could read one word off. True when this call's
  tail (the arguments from firstIdx on, counted from the parameter list) has one.
  bug-c-riscv32-variadic-calls-leave-sp-unaligned-for-a-gcc-callee }
function Rv32TailWantsAlignedSp(procIdx, firstIdx, argNode: Integer): Boolean;
var i, r, bytes, align: Integer; byVal: Boolean;
begin
  Result := False;
  if procIdx < 0 then Exit;
  i := firstIdx;
  while argNode <> -1 do
  begin
    if i >= Procs[procIdx].ParamCount then
    begin
      r := IRArgRecId[IRA[argNode]];
      if (r > REC_NONE) or Is64BitRISCV32(IntToTypeKind(IRTk[IRA[argNode]])) then
      begin
        ABIRV32VaArgDesc(r, 8, bytes, align, byVal);
        if align > 4 then begin Result := True; Exit; end;
      end;
    end;
    Inc(i);
    argNode := IRB[argNode];
  end;
end;

{ Around such a call: a 16-aligned area below sp with a copy of the `tail` stack
  words and the old sp in its last word. Returns the area's size, which the
  matching Rv32AlignedSpLeave takes. Uses t2 and t3 only (t0 and t1 hold the
  callee and the hidden destination). }
function Rv32AlignedSpEnter(tail: Integer): Integer;
var w: Integer;
begin
  if tail < 0 then tail := 0;
  Result := ((tail * 4 + 4 + 15) div 16) * 16;
  rv32_addi(reg_t2, reg_sp, 0);
  rv32_addi(reg_sp, reg_sp, -Result);
  rv32_andi(reg_sp, reg_sp, -16);
  for w := 0 to tail - 1 do
  begin
    rv32_lw(reg_t3, reg_t2, w * 4);
    rv32_sw(reg_t3, reg_sp, w * 4);
  end;
  rv32_sw(reg_t2, reg_sp, Result - 4);
end;

procedure Rv32AlignedSpLeave(area: Integer);
begin
  if area > 0 then rv32_lw(reg_sp, reg_sp, area - 4);
end;

function Rv32PushCRecArg(procIdx, paramIdx, argNode: Integer; var nWords: Integer): Boolean;
{ A C struct parameter passed by value: IRLowerCallArg made the copy and
  stamped its record on the address; push the struct's own words. False for
  every other argument (a Pascal record of at most 8 bytes is a VALUE). }
var rec, w: Integer;
begin
  Result := False;
  if (procIdx < 0) or (paramIdx < 0) or (paramIdx >= Procs[procIdx].ParamCount) then Exit;
  rec := IRArgRecId[IRA[argNode]];
  if (rec <= REC_NONE) or (Procs[procIdx].Params[paramIdx].TypeKind <> tyRecord) or
     Procs[procIdx].Params[paramIdx].IsRef or Procs[procIdx].Params[paramIdx].IsArray then Exit;
  IREmitNodeRISCV32(IRA[argNode]);                  { a0 = record address }
  if C32RecAlign8(rec) then Rv32PadStackPair(nWords);
  for w := 0 to C32RecWords(rec) - 1 do
  begin
    rv32_lw(reg_t1, reg_a0, w * 4);
    rv32_addi(reg_sp, reg_sp, -4); rv32_sw(reg_t1, reg_sp, 0);
    Inc(nWords);
  end;
  Result := True;
end;

procedure EmitCallArgWordsRISCV32(procIdx, paramIdx, argNode: Integer; var nWords: Integer);
{ Emit one call argument and push its words, advancing the running WORD count.
  Shared by the direct, indirect and virtual call paths — each of them used to
  carry its own copy of this ladder and they drifted apart: the indirect path had
  no ladder at all ("scalar word args only"), so an Int64, a Double or a
  by-value set through a proc-var was pushed as ONE word of whatever a0 held and
  every following argument's slot shifted with it
  (feature-a-unify-32bit-call-argument-marshalling).

  The CLASS decision is Arg32Class in symtab.inc, shared with i386 and arm32;
  what lives here is only riscv32's emission. Words go lo-then-hi, matching the
  callee's spill. }
var cls, i, vaBytes, vaAlign: Integer; vaByVal: Boolean;
begin
  { The variadic tail's records and 64-bit scalars, as the direct path passes
    them (ABIRV32VaArgDesc, which va_arg asks too): an even first word for an
    8-byte aligned one, a small record by value, a larger one by pointer.
    bug-c-a-struct-in-the-variadic-tail-of-an-indirect-call-is-passed-as-a-pointer }
  if (procIdx >= 0) and ProcVariadic[procIdx] and (paramIdx >= Procs[procIdx].ParamCount) and
     ((IRArgRecId[IRA[argNode]] > REC_NONE) or
      Is64BitRISCV32(IntToTypeKind(IRTk[IRA[argNode]]))) then
  begin
    ABIRV32VaArgDesc(IRArgRecId[IRA[argNode]], 8, vaBytes, vaAlign, vaByVal);
    if (vaAlign > 4) and ((nWords and 1) <> 0) then
    begin
      rv32_addi(reg_sp, reg_sp, -4); rv32_sw(reg_zero, reg_sp, 0);
      Inc(nWords);
    end;
    if IRArgRecId[IRA[argNode]] <= REC_NONE then
    begin
      EmitNode64RISCV32(IRA[argNode]);                { a0=lo, a1=hi }
      rv32_addi(reg_sp, reg_sp, -4); rv32_sw(reg_a0, reg_sp, 0);
      rv32_addi(reg_sp, reg_sp, -4); rv32_sw(reg_a1, reg_sp, 0);
      Inc(nWords, 2);
      Exit;
    end;
    IREmitNodeRISCV32(IRA[argNode]);                  { a0 = record address }
    if vaByVal then
      for i := 0 to (vaBytes + 3) div 4 - 1 do
      begin
        rv32_lw(reg_t1, reg_a0, i * 4);
        rv32_addi(reg_sp, reg_sp, -4); rv32_sw(reg_t1, reg_sp, 0);
        Inc(nWords);
      end
    else
    begin
      rv32_addi(reg_sp, reg_sp, -4); rv32_sw(reg_a0, reg_sp, 0);
      Inc(nWords);
    end;
    Exit;
  end;
  if Rv32PushCRecArg(procIdx, paramIdx, argNode, nWords) then Exit;
  cls := Arg32Class(procIdx, paramIdx, IntToTypeKind(IRTk[IRA[argNode]]));
  if cls = A32_RECORD then
  begin
    { By-value record of 5..8 bytes: the VALUE, not the address. IREmitNode
      yields a0:a1 for one (IR_LOAD_SYM was widened for exactly this), so this
      is the Int64 emission -- lo then hi -- and it is character for character
      what the DIRECT path a few hundred lines down already does. Copied from
      there deliberately rather than reinvented from the set arm below, whose
      address-copy shape is the wrong one here and would have pushed the first
      two words of the record's ADDRESS.

      Before this arm a record classified as A32_WORD and ONE word was pushed,
      so an 8-byte record's second word was whatever the stack held. The direct
      path was right and only these two shapes were wrong, which is why nothing
      caught it.
      bug-a-an-8-byte-by-value-record-loses-its-second-word-through-virtual-and-indirect-calls-on-every-32-bit-backend }
    IREmitNodeRISCV32(IRA[argNode]);                { a0=lo, a1=hi }
    rv32_addi(reg_sp, reg_sp, -4); rv32_sw(reg_a0, reg_sp, 0);  { lo }
    rv32_addi(reg_sp, reg_sp, -4); rv32_sw(reg_a1, reg_sp, 0);  { hi }
  end
  else if cls = A32_SET then
  begin
    { By-value set: a0 is the 32-byte set's ADDRESS; push all 8 words inline so
      the callee's spill can rebuild it. One address word left the callee reading
      its own slot as set bytes — `CountSet([eA,eC,eD])` answered 0 here where
      FPC says 3. }
    IREmitNodeRISCV32(IRA[argNode]);                { a0 = set address }
    for i := 0 to 7 do
    begin
      rv32_lw(reg_t1, reg_a0, i * 4);
      rv32_addi(reg_sp, reg_sp, -4); rv32_sw(reg_t1, reg_sp, 0);
    end;
  end
  else if cls = A32_PAIR64 then
  begin
    EmitNode64RISCV32(IRA[argNode]);                { a0=lo, a1=hi }
    Rv32PadStackPair(nWords);
    rv32_addi(reg_sp, reg_sp, -4); rv32_sw(reg_a0, reg_sp, 0);  { lo }
    rv32_addi(reg_sp, reg_sp, -4); rv32_sw(reg_a1, reg_sp, 0);  { hi }
  end
  else if cls = A32_DOUBLE then
  begin
    EmitFloatOperandRISCV32(IRA[argNode], tyDouble);
    Rv32PadStackPair(nWords);
    rv32_addi(reg_sp, reg_sp, -4); rv32_sw(reg_a0, reg_sp, 0);  { lo }
    rv32_addi(reg_sp, reg_sp, -4); rv32_sw(reg_a1, reg_sp, 0);  { hi }
  end
  else if cls = A32_SINGLE then
  begin
    EmitFloatOperandRISCV32(IRA[argNode], tySingle);
    rv32_addi(reg_sp, reg_sp, -4); rv32_sw(reg_a0, reg_sp, 0);
  end
  else
  begin
    IREmitNodeRISCV32(IRA[argNode]);
    rv32_addi(reg_sp, reg_sp, -4); rv32_sw(reg_a0, reg_sp, 0);
  end;
  nWords := nWords + Arg32Words(cls, procIdx, paramIdx);
end;

procedure EmitStackTailToPsABIOrderRISCV32(nArgs: Integer);
{ Put the overflow argument words into RISC-V psABI order: the FIRST stack word
  (index 8) at [sp+0], counting UP.

  Arguments are pushed in index order, each push moving sp down 4, so word k
  lands at [sp + (nArgs-1-k)*4] -- the block is ordered with the LAST word
  lowest. For the eight register words that is invisible (they are loaded into
  a0..a7 by offset and the order never reaches the callee). For words 8+ it is
  the ABI, and descending is not what the psABI says.

  Measured against riscv32-esp-elf-gcc 15.2.0 (-mabi=ilp32), ten int params,
  read from both sides:

    gcc caller places      word8 -> 0(sp)   word9 -> 4(sp)
    gcc callee reads       word8 -> 0(sp)   word9 -> 4(sp)
    pxx before this fix    word8 -> +4      word9 -> +0

  Reversing the low (nArgs-8) words in place puts word 8+j at [sp + j*4]: the
  slot at j*4 held word (nArgs-1-j), and after the swap it holds what sat at
  (elemSize-1-j)*4, which is word 8+j. The eight register words keep their high
  offsets and any hidden-dest/callee word (pushed deepest, above the block) is
  untouched, so nothing else shifts.

  THIS CODE IS NOT NEW -- it was the VARIADIC tail reversal, applied only when
  ProcVariadic was set, because a va_arg walk reads forward from overflow and
  therefore needed the psABI order. That path was right and the ordinary path
  was wrong; the gate is gone rather than a second case added, and variadic
  calls emit exactly what they emitted before.

  NINE WORDS IS A NO-OP AND PROVES NOTHING: with one overflow word elemSize=1,
  there is nothing to swap, and (9-1-8)*4 = 0 means the old descending formula
  already agreed with the psABI. Any check of this must use TEN or more words.
  bug-a-riscv32-passes-stack-arguments-in-reverse-psabi-order }
var i, lo, hi, elemSize: Integer;
begin
  if nArgs <= 9 then Exit;
  elemSize := nArgs - 8;
  for i := 0 to (elemSize div 2) - 1 do
  begin
    lo := i * 4;
    hi := (elemSize - 1 - i) * 4;
    rv32_lw(reg_t1, reg_sp, lo);
    rv32_lw(reg_t2, reg_sp, hi);
    rv32_sw(reg_t2, reg_sp, lo);
    rv32_sw(reg_t1, reg_sp, hi);
  end;
end;

procedure EmitFloatBinopRISCV32(node: Integer);
{ Float arithmetic + comparison via the soft-float kernels. Result of an
  arithmetic op lands in a0 (single) / a0:a1 (double); a comparison lands as a
  Boolean 0/1 in a0 (NaN-correct mapping of the kernel's -1/0/1/2 code). }
var left, right, op, procIdx: Integer; ltk, rtk: TTypeKind; isDouble: Boolean; nm: AnsiString;
begin
  left := IRA[node]; right := IRB[node]; op := IRC[node];
  ltk := IntToTypeKind(IRTk[left]); rtk := IntToTypeKind(IRTk[right]);
  { ...and the RESULT type decides when the operands do not: an ordinal/ordinal
    `/` assigned to a Double is computed at double depth, because that is the
    depth the program asked for (user, 2026-08-11,
    decide-esp-single-depth-division-into-a-declared-double). Comparisons are
    unaffected — their result is tyBoolean, so the operand rule still decides. }
  isDouble := IsDoubleLikeRISCV32(ltk) or IsDoubleLikeRISCV32(rtk) or
             IsDoubleLikeRISCV32(IntToTypeKind(IRTk[node]));

  if isDouble then
  begin
    EmitFloatOperandRISCV32(left, tyDouble);
    rv32_addi(reg_sp, reg_sp, -8); rv32_sw(reg_a0, reg_sp, 0); rv32_sw(reg_a1, reg_sp, 4);
    EmitFloatOperandRISCV32(right, tyDouble);
    rv32_addi(reg_a2, reg_a0, 0); rv32_addi(reg_a3, reg_a1, 0);          { a2:a3 = right }
    rv32_lw(reg_a0, reg_sp, 0); rv32_lw(reg_a1, reg_sp, 4); rv32_addi(reg_sp, reg_sp, 8); { a0:a1 = left }
    nm := '__pxx_d';
  end
  else
  begin
    EmitFloatOperandRISCV32(left, tySingle);
    rv32_addi(reg_sp, reg_sp, -4); rv32_sw(reg_a0, reg_sp, 0);
    EmitFloatOperandRISCV32(right, tySingle);
    rv32_addi(reg_a1, reg_a0, 0);                                        { a1 = right }
    rv32_lw(reg_a0, reg_sp, 0); rv32_addi(reg_sp, reg_sp, 4);            { a0 = left }
    nm := '__pxx_s';
  end;

  if op = Ord(tkPlus) then nm := nm + 'add'
  else if op = Ord(tkMinus) then nm := nm + 'sub'
  else if op = Ord(tkStar) then nm := nm + 'mul'
  else if op = Ord(tkSlash) then nm := nm + 'div'
  else if (op = Ord(tkEq)) or (op = Ord(tkNeq)) or (op = Ord(tkLt)) or
          (op = Ord(tkGt)) or (op = Ord(tkLe)) or (op = Ord(tkGe)) then nm := nm + 'cmp'
  else begin Error('target riscv32: unsupported float operator'); Exit; end;

  procIdx := FindProc(nm);
  if procIdx < 0 then Error(SoftFloatMissing(nm));
  EmitCallProc(procIdx);

  { comparison kernels return -1/0/1, or 2 for NaN (unordered). }
  if op = Ord(tkEq) then rv32_sltiu(reg_a0, reg_a0, 1)             { ==0 }
  else if op = Ord(tkNeq) then rv32_sltu(reg_a0, reg_zero, reg_a0) { <>0 }
  else if op = Ord(tkLt) then rv32_slti(reg_a0, reg_a0, 0)         { ==-1 }
  else if op = Ord(tkLe) then rv32_slti(reg_a0, reg_a0, 1)         { in {-1,0} }
  else if op = Ord(tkGt) then begin rv32_xori(reg_a0, reg_a0, 1); rv32_sltiu(reg_a0, reg_a0, 1); end { ==1 }
  else if op = Ord(tkGe) then rv32_sltiu(reg_a0, reg_a0, 2);       { in {0,1} }
end;

{ ---- Variant support (bug-a-riscv32-codegen-has-no-variant-support) --------
  riscv32 had NO arm for IR_VAR_STORE / IR_VAR_BOX / IR_VAR_BINOP, so
  `var v: Variant; v := 1;` did not compile at all — which also means every
  earlier ticket describing riscv32 as one of the targets whose variant binops
  "route through PXXVarBinOpPas" was describing a path nothing could reach.

  Modelled on the arm32 arms (the 32-bit peer with the same 16-byte layout:
  tag at +0, a zero word at +4, an 8-byte payload at +8), not on aarch64's,
  whose variant has an 8-byte payload in one register.

  Payloads reach the fill on the STACK — which is also how riscv32 passes call
  arguments here — with the lo word at [sp] and the hi word at [sp+4]. Every
  push is 8 bytes wide even for a 4-byte payload, so the fill's shape does not
  depend on the payload size and sp stays 8-aligned. }

procedure EmitStrIncRefRISCV32;
{ a0 = managed-string handle. a0-a3 preserved for expression callers. }
var procIdx: Integer;
begin
  rv32_addi(reg_sp, reg_sp, -16);
  rv32_sw(reg_a0, reg_sp, 0);  rv32_sw(reg_a1, reg_sp, 4);
  rv32_sw(reg_a2, reg_sp, 8);  rv32_sw(reg_a3, reg_sp, 12);
  procIdx := FindProc('PXXStrIncRef');
  if procIdx < 0 then Error('compiler error: PXXStrIncRef not found');
  EmitCallProc(procIdx);
  rv32_lw(reg_a0, reg_sp, 0);  rv32_lw(reg_a1, reg_sp, 4);
  rv32_lw(reg_a2, reg_sp, 8);  rv32_lw(reg_a3, reg_sp, 12);
  rv32_addi(reg_sp, reg_sp, 16);
end;

procedure EmitObjRetainRISCV32;
{ a0 = class instance pointer. Retain; a0-a3 preserved, exactly like
  EmitStrIncRefRISCV32 above. PXXObjRetain no-ops on an instance that carries no
  refcount header, so a Pascal-created object is safe. }
var procIdx: Integer;
begin
  rv32_addi(reg_sp, reg_sp, -16);
  rv32_sw(reg_a0, reg_sp, 0);  rv32_sw(reg_a1, reg_sp, 4);
  rv32_sw(reg_a2, reg_sp, 8);  rv32_sw(reg_a3, reg_sp, 12);
  procIdx := FindProc('PXXObjRetain');
  if procIdx < 0 then Error('compiler error: PXXObjRetain not found');
  EmitCallProc(procIdx);
  rv32_lw(reg_a0, reg_sp, 0);  rv32_lw(reg_a1, reg_sp, 4);
  rv32_lw(reg_a2, reg_sp, 8);  rv32_lw(reg_a3, reg_sp, 12);
  rv32_addi(reg_sp, reg_sp, 16);
end;

procedure EmitVarHelperCallRISCV32(const name: AnsiString);
{ a0 = variant slot address (the helper's only argument). a0-a3 preserved. }
var procIdx: Integer;
begin
  rv32_addi(reg_sp, reg_sp, -16);
  rv32_sw(reg_a0, reg_sp, 0);  rv32_sw(reg_a1, reg_sp, 4);
  rv32_sw(reg_a2, reg_sp, 8);  rv32_sw(reg_a3, reg_sp, 12);
  procIdx := FindProc(name);
  if procIdx < 0 then Error('compiler error: variant helper ' + name + ' not found');
  EmitCallProc(procIdx);
  rv32_lw(reg_a0, reg_sp, 0);  rv32_lw(reg_a1, reg_sp, 4);
  rv32_lw(reg_a2, reg_sp, 8);  rv32_lw(reg_a3, reg_sp, 12);
  rv32_addi(reg_sp, reg_sp, 16);
end;

procedure EmitVariantPayloadRISCV32(valNode: Integer; tk: TTypeKind);
{ Emit the payload for a boxing store and leave it pushed as 8 bytes,
  lo at [sp] and hi at [sp+4]. }
begin
  if (tk = tyString) or (tk = tyAnsiString) then
  begin
    if tk = tyString then
      EmitAnsiStringFromNodeRISCV32(valNode)     { a0 = new handle (owned) }
    else
    begin
      IREmitNodeRISCV32(valNode);                { a0 = handle }
      { A CALL result / concat BINOP is already OWNED (+1) — retaining again
        leaks one handle per boxed call result. Same test as every other
        backend's; bug-a-runtime-variant-heap-grows-unbounded. }
      if not IRNodeOwnsManagedStr(valNode) then
        EmitStrIncRefRISCV32;
    end;
    rv32_addi(reg_sp, reg_sp, -8);
    rv32_sw(reg_a0, reg_sp, 0);
  end
  else if tk = tyClass then
  begin
    IREmitNodeRISCV32(valNode);                  { a0 = instance pointer }
    { The slot takes its own reference — unless the source already OWNS its +1
      (a call result, or a NilPy construction arriving as a load of its conduit
      temp). riscv32 had NO object arm at all, so the slot held a pointer it had
      not paid for and its own clear dropped the local's only reference.
      THIS RETAIN AND THE tyClass ARM IN EmitManagedLocalCleanupForTarget MOVE
      TOGETHER — either alone turns a bounded leak into a use-after-free.
      bug-a-cross-backends-neither-retain-into-a-variant-nor-release-a-class-local-and-the-two-must-move-together }
    if not IRNodeOwnsManagedObj(valNode) then
      EmitObjRetainRISCV32;
    rv32_addi(reg_sp, reg_sp, -8);
    rv32_sw(reg_a0, reg_sp, 0);
  end
  else if TypeIsFloat(tk) then
  begin
    { VT_DOUBLE's payload is 8 bytes of IEEE-754 DOUBLE bits whatever the
      source width, and riscv32 has no FPU — EmitFloatOperandRISCV32 is the one
      routine that both widens a Single and materialises an integer source, and
      it leaves the bits in a0:a1. }
    EmitFloatOperandRISCV32(valNode, tyDouble);
    rv32_addi(reg_sp, reg_sp, -8);
    rv32_sw(reg_a0, reg_sp, 0); rv32_sw(reg_a1, reg_sp, 4);
  end
  else if Is64BitRISCV32(tk) then
  begin
    { An Int64 payload must reach the slot WHOLE: EmitNode64RISCV32 is the one
      routine that guarantees the full value in a0:a1, widening a narrow source
      in place. The 32-bit twins got this wrong once —
      bug-a-an-int64-assigned-to-a-variant-truncates-to-32-bits-on-i386-and-arm32. }
    EmitNode64RISCV32(valNode);
    rv32_addi(reg_sp, reg_sp, -8);
    rv32_sw(reg_a0, reg_sp, 0); rv32_sw(reg_a1, reg_sp, 4);
  end
  else
  begin
    IREmitNodeRISCV32(valNode);                  { a0 = scalar }
    rv32_addi(reg_sp, reg_sp, -8);
    rv32_sw(reg_a0, reg_sp, 0);
  end;
end;

procedure EmitVariantFillRISCV32(tag: Integer; payloadTk: TTypeKind);
{ a0 = variant slot address, payload pushed by EmitVariantPayloadRISCV32.
  Clears the old value, stores tag + payload, pops, leaves the slot addr in a0.

  The HIGH word is chosen from the payload's TYPE, not from the tag: a 4-byte
  signed payload sign-extends and an unsigned one zero-fills, because
  tyNativeInt maps to VT_INT64 and a negative NativeInt zero-filled reads as a
  huge unsigned. See EmitVariantFillArm32 for the incident. }
begin
  EmitVarHelperCallRISCV32('PXXVarClear');
  EmitLoadImmRISCV32(reg_t1, tag);
  rv32_sw(reg_t1, reg_a0, 0);
  rv32_sw(reg_zero, reg_a0, 4);
  if TypeIsFloat(payloadTk) or Is64BitRISCV32(payloadTk) then
  begin
    rv32_lw(reg_t1, reg_sp, 0); rv32_lw(reg_t2, reg_sp, 4);
    rv32_sw(reg_t1, reg_a0, 8); rv32_sw(reg_t2, reg_a0, 12);
  end
  else
  begin
    rv32_lw(reg_t1, reg_sp, 0);
    rv32_sw(reg_t1, reg_a0, 8);
    if TypeSigned(payloadTk) then rv32_srai(reg_t2, reg_t1, 31)
    else rv32_addi(reg_t2, reg_zero, 0);
    rv32_sw(reg_t2, reg_a0, 12);
  end;
  rv32_addi(reg_sp, reg_sp, 8);
  { A nil CLASS payload is Python's None: retag VT_EMPTY, as x86-64's inline
    fill does (PXXVarNilObjIsNone). The slot address survives the call. }
  if payloadTk = tyClass then EmitVarHelperCallRISCV32('PXXVarNilObjIsNone');
end;

procedure EmitLoadVariantAddrRISCV32(node: Integer);
{ a0 = address of a variant slot for a value-position variant node. }
begin
  { A POINTER-typed symbol (a NilPy nonlocal cell pointer) is not itself a
    variant slot: its VALUE is the slot's address. Taking the symbol's own
    address copied 16 bytes of stack out of a 4-byte pointer slot, so an
    untyped parameter held in a cell read back empty on every 32-bit target.
    x86-64's var_store never came here (it asks IREmitNode). Twin in each
    32-bit backend's EmitLoadVariantAddr*; test/test_nilpy_lifted_closure_slots_on_32bit. }
  if (IRKind[node] = IR_LOAD_SYM) and (Syms[IRA[node]].TypeKind = tyPointer) then
    IREmitNodeRISCV32(node)
  else if IRKind[node] = IR_LOAD_SYM then
    EmitSlotAddrRISCV32(reg_a0, IRA[node])
  else if IRKind[node] = IR_LOAD_MEM then
    IREmitNodeRISCV32(IRA[node])
  else
    IREmitNodeRISCV32(node);
end;

procedure EmitSysBuiltinRISCV32(node, sysNr, nArgs, nZeroTail: Integer; atFdCwd, pathIsArg0: Boolean);
{ The SysOpen/SysRead/SysWrite/SysClose/SysFchmod family: evaluate the builtin's
  arguments and issue one raw syscall. Twin of EmitSysBuiltinXtensa, landed in
  the same pass and deliberately the same shape.

  ONE routine, not five sequences. arm32 open-codes all five (~90 lines of svc
  blocks) and that is what this does not copy -- the five differ only in a
  number and an arity (devdocs/dev/normalise-dont-special-case.md).

  Args are pushed in order and then read back at sp-relative offsets, which is
  the marshalling the IR_SYSCALL arm in this file already uses; a7 = number,
  a0..a5 = arguments, result in a0.

  `atFdCwd` prepends AT_FDCWD and `nZeroTail` appends zero words, which is how
  SysOpen reaches openat(2) -- rv32 is asm-generic and has NO plain open. }
var argNode, i, total, pathSym: Integer;
begin
  total := 0;
  if atFdCwd then
  begin
    EmitLoadImmRISCV32(reg_a0, -100);                { AT_FDCWD }
    rv32_addi(reg_sp, reg_sp, -4); rv32_sw(reg_a0, reg_sp, 0);
    Inc(total);
  end;
  argNode := IRB[node];
  i := 0;
  while (argNode <> -1) and (i < nArgs) do
  begin
    pathSym := -1;
    if pathIsArg0 and (i = 0) then pathSym := SysPathFrozenSym(argNode);
    if pathSym >= 0 then
    begin
      { A LENGTH-PREFIXED path. Take the buffer address from the SYMBOL rather
        than from the generic value evaluation -- the same choice x86-64 makes,
        and the reason is that what a generic load leaves in a register for a
        frozen string is a per-backend convention, while the slot address is
        not. Then NUL-terminate at data+len and pass the DATA pointer, so the
        kernel never sees the length byte as the first path character.

        The prefix width comes from FrozenStrPrefixSize by way of these two
        helpers, so this site adds no sixth place for a layout change to miss. }
      EmitSlotAddrRISCV32(reg_a0, pathSym);
      { a PARAMETER's slot holds the caller's buffer address: load it (see
        the xtensa twin). }
      if ABIParamSlotHoldsValueAddr(pathSym) then
        rv32_lw(reg_a0, reg_a0, 0);
      EmitLoadStrLenRISCV32(reg_a1, reg_a0, Syms[pathSym].TypeKind);
      EmitLeaStrDataRISCV32(reg_a2, reg_a0, Syms[pathSym].TypeKind);
      rv32_add(reg_a1, reg_a2, reg_a1);
      rv32_sb(reg_zero, reg_a1, 0);
      rv32_addi(reg_a0, reg_a2, 0);
    end
    else
      IREmitNodeRISCV32(IRA[argNode]);
    rv32_addi(reg_sp, reg_sp, -4); rv32_sw(reg_a0, reg_sp, 0);
    Inc(total); Inc(i);
    argNode := IRB[argNode];
  end;
  if i < nArgs then
    Error('target riscv32: a syscall builtin was reached with fewer arguments '
          + 'than its arity -- the parser should have rejected this call');
  for i := 1 to nZeroTail do
  begin
    EmitLoadImmRISCV32(reg_a0, 0);
    rv32_addi(reg_sp, reg_sp, -4); rv32_sw(reg_a0, reg_sp, 0);
    Inc(total);
  end;
  if total > 6 then
    Error('target riscv32: a syscall builtin needs more than six argument words');
  { Argument k sits at sp + (total-1-k)*4 -- pushed first is deepest. Read them
    all BEFORE moving sp, so no offset has to account for a partial pop. }
  for i := 0 to total - 1 do
    rv32_lw(reg_a0 + i, reg_sp, (total - 1 - i) * 4);
  rv32_addi(reg_sp, reg_sp, total * 4);
  EmitLoadImmRISCV32(reg_a7, sysNr);
  EmitI32($00000073);                                { ecall }
end;

{ `s := s + x` appended into s's own block rather than built fresh from both
  halves. Shared recogniser (IRIsSelfStrAppend, forwarded in compiler.pas); the
  right operand's unpacking is in the runtime, so this is an ordinary 2-argument
  call: a0 = address of s's slot, a1 = the handle or character code. The value
  moves to a1 FIRST -- EmitSlotAddrRISCV32 writes a0 and would clobber it. }
procedure EmitAnsiStrAppendToSymRISCV32(symIdx, rhs: Integer);
var procIdx: Integer;
begin
  IREmitNodeRISCV32(rhs);                   { a0 = handle, or char code }
  rv32_addi(reg_a1, reg_a0, 0);             { a1 = arg1 }
  EmitSlotAddrRISCV32(reg_a0, symIdx);      { a0 = arg0 = &slot }
  if IntToTypeKind(IRTk[rhs]) = tyChar then
    procIdx := FindProc('PXXStrAppendChar')
  else
    procIdx := FindProc('PXXStrAppendStr');
  if procIdx < 0 then Error('compiler error: PXXStrAppendStr/Char not found in builtin unit');
  EmitCallProc(procIdx);
end;

procedure EmitProcAddrLiteralRISCV32(procIdx: Integer);
{ a0 = the absolute code address of procIdx, as a PC-relative inline literal
  the ELF writer patches to entry+BodyAddr (the same shape as the iram
  cross-section call literal). Recorded in ProcAddrFix, which is one of the
  tables DCE compacts and re-patches -- which is what makes this survive a pass
  that moves every body in the image.

  THE ONE SPELLING, ON PURPOSE. Two callers want it: `@proc` (IR_PROCADDR,
  below) and the bare-metal mtvec install (EmitBareVectorInstallRISCV32 in
  ir_codegen.inc), and the install was briefly written as its own copy of these
  seven lines. That is the shape this repo keeps getting bitten by -- two
  spellings of one concept, both correct on the day, drifting the moment
  someone fixes only the one their bug reproduced through. Whoever changes how
  a proc address is materialised on riscv32 must be unable to fix half of it. }
begin
  if ProcAddrFixCount >= MAX_CALLFIX then Error('proc addr fixup overflow');
  RvAlignLiteral;
  rv32_auipc(reg_a0, 0);            { a0 = PC of this auipc }
  rv32_jal(reg_zero, 8);            { skip the 4-byte literal }
  ProcAddrFix[ProcAddrFixCount].CodePos := CodeLen;
  ProcAddrFix[ProcAddrFixCount].ProcIdx := procIdx;
  Inc(ProcAddrFixCount);
  EmitI32(0);                       { literal: absolute proc addr (patched) }
  rv32_lw(reg_a0, reg_a0, 8);       { a0 = [auipc_pc + 8] = literal }
end;

function Rv32AddrRunsNothing(n, depth: Integer): Boolean;
{ Evaluating address node n only loads and computes: no call, so no frame
  local can change while it runs. A WHITELIST -- an unknown kind answers
  False -- unlike IRAddrMayCall, whose unknown kinds answer "no call". A
  string binop is a call, and so is a string index in write position (copy
  on write, IRIndexNeedsStrCOW). }
begin
  Result := False;
  if (n < 0) or (n >= IRCount) or (depth > 12) then Exit;
  case IRKind[n] of
    IR_CONST_INT, IR_LEA, IR_SLOTADDR, IR_LOAD_SYM, IR_FRAME:
      Result := True;
    IR_LOAD_MEM, IR_NEG, IR_NOT, IR_FIELD:
      Result := Rv32AddrRunsNothing(IRA[n], depth + 1);
    IR_INDEX:
      Result := not IRIndexNeedsStrCOW(IRA[n], Integer(IRIVal[n])) and
                Rv32AddrRunsNothing(IRA[n], depth + 1) and
                Rv32AddrRunsNothing(IRB[n], depth + 1);
    IR_BINOP:
      Result := TypeIsMachineInt(IntToTypeKind(IRTk[n])) and
                (IRC[n] <> Ord(tkDiv)) and (IRC[n] <> Ord(tkMod)) and
                Rv32AddrRunsNothing(IRA[n], depth + 1) and
                Rv32AddrRunsNothing(IRB[n], depth + 1);
  end;
end;

procedure EmitScaleIndexRISCV32(r, elemSize: Integer);
{ r := r * elemSize for an array index: a shift for 2/4/8 (one slli, where it
  was li + sll), a multiply through t0 otherwise. r may be a0 or a1; t0 is the
  only other register written. }
begin
  if elemSize = 8 then rv32_slli(r, r, 3)
  else if elemSize = 4 then rv32_slli(r, r, 2)
  else if elemSize = 2 then rv32_slli(r, r, 1)
  else if elemSize <> 1 then
  begin
    EmitLoadImmRISCV32(reg_t0, elemSize);
    rv32_mul(r, r, reg_t0);
  end;
end;

procedure EmitReleaseStrOperandsRISCV32(left, right: Integer);
{ After a two-operand string call (concat, =, ordered compare) whose operands
  sit at [sp]=rhs, [sp+4]=lhs: release each operand that is a fresh managed
  temporary, keeping the call's result in a0, then drop both slots. Most
  operands are plain variables, and then a0 is never touched: the push and
  pop of the result around no release at all were 4 instructions for nothing,
  at every such call. }
var procIdx: Integer; relL, relR: Boolean;
begin
  relL := (IntToTypeKind(IRTk[left]) = tyAnsiString) and IRNodeOwnsManagedStr(left);
  relR := (IntToTypeKind(IRTk[right]) = tyAnsiString) and IRNodeOwnsManagedStr(right);
  if relL or relR then
  begin
    rv32_addi(reg_sp, reg_sp, -4); rv32_sw(reg_a0, reg_sp, 0);  { push result; [sp+4]=rhs,[sp+8]=lhs }
    procIdx := FindProc('PXXStrDecRef');
    if relL then
    begin
      rv32_lw(reg_a0, reg_sp, 8);
      EmitCallProc(procIdx);
    end;
    if relR then
    begin
      rv32_lw(reg_a0, reg_sp, 4);
      EmitCallProc(procIdx);
    end;
    rv32_lw(reg_a0, reg_sp, 0); rv32_addi(reg_sp, reg_sp, 4);   { pop result }
  end;
  rv32_addi(reg_sp, reg_sp, 8);                                 { drop rhs, lhs }
end;

procedure IREmitNodeRISCV32(node: Integer);
var
  left, right, op, si, procIdx, nArgs, i, lo, elemSize, sz, argNode, valNode, j: Integer;
  itemNode, hi: Integer;   { `x in [consts]` — SPECIAL_IN's item walk }
  ctorP, ctorPj: Integer;  { class-instantiation: the ctor proc, and the running
                             PARAMETER index (Self is 0) — `j` carries the class
                             and then the ctor, so it cannot also count params }
  scFrac, scExp: Integer;   { scientific-write format, from SciFormatFor }
  tk: TTypeKind;
  srcFrozenTk: TTypeKind;   { frozen kind of a copy's SOURCE -- its prefix width may differ from the dest's }
  memFrozenTk: TTypeKind;   { frozen kind of a store-through-a-pointer DESTINATION }
  sgn, savedLVW: Boolean;
  vaRecRV, vaBytes, vaAlign, vaWords, vaK: Integer;  { RV32 variadic tail slot, per ABIRV32VaArgDesc }
  spAlign: Boolean; spArea: Integer;   { a call made with a 16-aligned sp (Rv32TailWantsAlignedSp) }
  lastArgWords, keptWords: Integer;  { direct call: words before the last argument, and the words left on the stack }
  leafArg, leafI, leafN: Integer;   { direct call: the trailing constant/local arguments loaded straight into a-registers }
  leafStop: Integer;                 { the pure last argument emitted before them, or -1 }
  vaByVal: Boolean;
  sVal: AnsiString;
  low32Dem: Boolean;   { the consumer keeps only a0 (Rv32Low32Demand) }
  chain: array of Integer;  { a flattened `a + b + c ...` (Rv32IsStrConcat) }
  ci, ck: Integer;
  narrow: Integer;     { Rv32NarrowBinop, when low32Dem }
  cmp32: Integer;      { 1/2 = a signed/unsigned compare done in 32 bits (Rv32Exact32) }
  imm: Integer;        { a `+`/`-` constant folded into one addi }
  leafVal: Boolean;    { STORE_MEM: the value loads straight into a1 }
  fv: Int64;           { a binop of constants, folded (Rv32ConstIntValue) }
  ldRet: Boolean;      { IR_CALL_IND: this call returns a long double (Rv32LdRetPending) }
begin
  if IRCallInWrite(node) then
  begin
    InLValueWrite := False;
    IREmitNodeRISCV32(node);
    InLValueWrite := True;
    Exit;
  end;
  low32Dem := Rv32Low32Demand;
  Rv32Low32Demand := False;
  narrow := 0;
  { A call returning a C long double: the result area is reserved here, the
    call arm passes its address as word 0 (Rv32LdRetPending), and the value
    comes back the way every other long double value is held -- a double in
    a0:a1, through the q->d kernel. }
  if (not Rv32LdRetPending) and Rv32CallRetsLd(node) then
  begin
    rv32_addi(reg_sp, reg_sp, -16);
    Rv32LdRetPending := True;
    IREmitNodeRISCV32(node);
    if Rv32LdRetPending then
      Error('compiler error: a riscv32 call returning long double did not ' +
            'take its result area (a call arm exited before its argument words)');
    rv32_addi(reg_a0, reg_sp, 0);
    EmitQ2DRISCV32;
    rv32_addi(reg_sp, reg_sp, 16);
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
    IREmitNodeRISCV32(node);
    if FindProc('PXXOutToStdOut') >= 0 then EmitCallProc(FindProc('PXXOutToStdOut'));
    CurWriteFd := STDOUT;
    WriteFdWrapped := False;
    Exit;
  end;
  case IRKind[node] of
    IR_CONST_INT:
      { A float constant's IVal is the DOUBLE bit pattern whatever its tk says
        (defs.inc, AN_FLOAT_LIT) -- so a tySingle const has to be NARROWED here,
        not truncated. Low32 of a double pattern is the low mantissa half, which
        is why `float v = 0.1f` read back as -0.000000000 once C started typing
        an f-suffixed literal as single (bug-c-the-f-suffix-on-a-float-literal-
        is-ignored). x86-64 and aarch64 never needed this -- their value model
        carries a single as double bits -- and arm32 loads the whole pattern
        into d0 and converts on the way out; riscv32 is soft-float ILP32 and
        carries a single as its own 32 bits in a0 (see the tySingle arm of the
        Trunc/Round lowering), so the narrowing has to be explicit. }
      if IntToTypeKind(IRTk[node]) = tySingle then
        EmitLoadImmRISCV32(reg_a0, DoubleBitsToSingleBits(IRIVal[node]))
      else if Is64BitRISCV32(IntToTypeKind(IRTk[node])) then
        EmitLoadConst64RISCV32(IRIVal[node])
      else
        EmitLoadImmRISCV32(reg_a0, Low32(IRIVal[node]));

    IR_CONST_STR:
      begin
        sVal := GetTokenStrFromRaw(IRA[node], IRB[node]);
        si := InternStr(sVal);
        EmitLoadDataRefRISCV32(reg_a0, Strs[si].Offset);
      end;

    IR_CONST_DATA:
      { Absolute data address (sentinel-resolvable), see the x86-64 case. }
      EmitLoadDataRefRISCV32(reg_a0, Integer(IRIVal[node]));

    IR_CLASSREF:
      { metaclass value -> a0 = address of class ci's RTTI blob. Same per-class
        sentinel data-ref the other backends use (patched after EmitRTTI). }
      EmitLoadDataRefRISCV32(reg_a0, -(CLASSREF_DATAREF_BASE + IRA[node]));

    IR_VMTADDR:
      { a0 = address of class ci's VMT (the identity stored at [instance+0]).
        Offsets are final at codegen, so the data-ref is direct. }
      EmitLoadDataRefRISCV32(reg_a0, UClsVMTOffset[IRA[node]]);

    IR_FRAME:
      { get_frame: s0 is the frame pointer. NOTE it points at the BOTTOM of the
        frame here, so the saved caller fp and the return address are at +8/+12,
        not +0/+4 -- see FramePrevFpOffset / FrameRetAddrOffset in ir.inc. }
      rv32_addi(reg_a0, reg_s0, 0);   { mv a0, s0 }

    IR_ALLOCA:
      begin
        { Dynamic stack allocation. Same model as x86-64 and aarch64, and the
          full statement of it is the block comment above EmitSaveCallerRspX64
          in ir_codegen.inc: one frame word holds where the expression stack
          STARTS, an alloca lowers sp by the 16-rounded size, relocates
          everything between sp and that base down by the same amount, and
          returns the gap that opens under the base.

          The relocation is what makes this correct in the middle of an
          expression. riscv32's temps are `addi sp,sp,-4` / `lw` / `addi sp,sp,4`
          pairs, so a value pushed BEFORE an alloca and popped after would
          otherwise read the alloca'd hole.

          riscv32 needs NO saved-sp delta, unlike x86-64 and i386. It never
          aligns sp (no `and sp,-16` anywhere in this backend), so the amount sp
          moves is always a compile-time constant and every restore is already a
          relative addi -- there is no absolute sp parked anywhere for an alloca
          to invalidate. That is the aarch64 situation, and it is why only i386
          needs the delta treatment.
          feature-a-port-alloca-to-i386-arm32-and-riscv32 }
        IREmitNodeRISCV32(IRA[node]);
        rv32_addi(reg_a0, reg_a0, 15);
        rv32_andi(reg_a0, reg_a0, -16);       { size rounded up to 16 }
        if RV32AllocaBaseOff = 0 then
          Error('compiler error: IR_ALLOCA reached with no alloca base slot; '
              + 'IREmitMachineCodeRISCV32''s body-entry scan did not see this node');
        rv32_sub(reg_sp, reg_sp, reg_a0);     { sp -= size }
        EmitFrameAddrRISCV32(reg_t0, RV32AllocaBaseOff);     { t0 = &base }
        rv32_lw(reg_t1, reg_t0, 0);           { t1 = old base }
        rv32_sub(reg_t1, reg_t1, reg_a0);     { t1 = new base }
        rv32_sw(reg_t1, reg_t0, 0);
        rv32_addi(reg_t2, reg_sp, 0);         { t2 = dst cursor = new sp }
        rv32_add(reg_t3, reg_sp, reg_a0);     { t3 = src cursor = the old sp }
        { t0 is free again from here and becomes the copy temp -- t0..t3 are
          this backend's transient scratch, never live across a subexpression.
          The region is a whole number of 4-byte words (every temp push is
          addi sp,sp,-4), so the dst cursor lands EXACTLY on the new base and a
          `beq` terminator is sufficient; there is no unsigned branch helper
          here and none is needed. Testing at the top also makes a zero-length
          region copy nothing. Fixed-size loop, so both displacements are
          constants: beq skips 6 instructions forward, jal goes 5 back. }
        rv32_beq(reg_t2, reg_t1, 24);         { .L1: if dst = base, done }
        rv32_lw(reg_t0, reg_t3, 0);
        rv32_sw(reg_t0, reg_t2, 0);
        rv32_addi(reg_t2, reg_t2, 4);
        rv32_addi(reg_t3, reg_t3, 4);
        rv32_jal(reg_zero, -20);              { back to .L1 }
        rv32_addi(reg_a0, reg_t1, 0);         { .L2: a0 = the hole = new base }
      end;

    IR_ASM:
      begin
        { Inline asm block: replay the parse-time-captured text lines
          (AsmParseBodyTextRv32, asmenc.inc) through the rv32 text engine.
          Emitting here, at final code positions, makes label fixups and
          @glob relocations natively correct — no AsmBytes-offset rebase
          like the x86-64 path needs. Labels are scoped to the block. }
        AsmRv32BlockBegin;
        for i := IRA[node] to IRA[node] + IRB[node] - 1 do
          AsmRv32ProcessInlineLine(i);
        AsmRv32BlockResolve;
      end;

    IR_LABELADDR:
      begin
        { &&label -> a0 = the label's runtime address, PC-relative over the full
          +/-2GB with no relocation and no literal: `auipc' puts PC+hi20<<12 in
          a0 and `addi' adds the signed low 12. Both words are placeholders and
          both are rewritten by the &&label patch loop, because the split
          depends on the target and neither half is meaningful alone. }
        if LabelAddrFixCount >= MAX_IR then Error('label address fixup overflow');
        LabelAddrFixPos[LabelAddrFixCount] := CodeLen;
        LabelAddrFixTarget[LabelAddrFixCount] := IRA[node];
        Inc(LabelAddrFixCount);
        rv32_auipc(reg_a0, 0);           { patched: hi20 of (target - here) }
        rv32_addi(reg_a0, reg_a0, 0);    { patched: lo12 of the same }
      end;

    IR_PROCADDR:
      begin
        { @proc -> a0 = the routine's absolute code address. Load a PC-relative
          inline literal word that the ELF writer patches to entry+BodyAddr
          (same shape as the iram cross-section call literal). Needed for raw ISR
          install (mtvec) and @isr -> esp_intr_alloc. }
        if ProcExternal[IRA[node]] then
        begin
          EmitExternalProcAddr(IRA[node]);   { a0 = resolved external fn addr }
          Exit;
        end;
        EmitProcAddrLiteralRISCV32(IRA[node]);
      end;

    IR_LOAD_SYM:
      { A VARIANT in value position yields its slot ADDRESS, not a load: the
        slot is 16 bytes and every consumer (the write helper, PXXVarBinOp, a
        variant-to-variant store) takes a pointer. Same rule as arm32/i386.
        bug-a-riscv32-codegen-has-no-variant-support }
      if Syms[IRA[node]].TypeKind = tyVariant then
        EmitSlotAddrRISCV32(reg_a0, IRA[node])
      else if Is64BitRISCV32(Syms[IRA[node]].TypeKind) or
         ((Syms[IRA[node]].TypeKind = tyRecord) and not Syms[IRA[node]].IsArray and
          (RecSize(Syms[IRA[node]].RecName) > 4) and
          (RecSize(Syms[IRA[node]].RecName) <= 8)) then
        { A 5-8 byte record VALUE (a by-value call argument load) needs both
          words — EmitLoadVar64RISCV32 is type-agnostic (raw 8-byte load), so
          it works for a record the same way it does for Int64. Without this,
          tyRecord fell to the 1-word load and silently dropped the high 4
          bytes (bug-riscv32-byval-record-param-one-word; mirrors arm32 v137). }
        EmitLoadVar64RISCV32(IRA[node])
      else
        EmitLoadVarRISCV32(IRA[node]);

    IR_STORE_SYM:
      begin
        si := IRA[node];
        if Syms[si].IsArray and (Syms[si].ArrLen = -1) then
        begin
          { Whole DYNAMIC-array assignment (`b := a`) — this arm did not exist,
            so the store fell through to the scalar path and published the wrong
            one of IR_LEA's read/write results; `Length(b)` then dereferenced
            garbage (bug-a-arm32-dynamic-array-assignment-has-no-store-arm; the
            arm32 backend had the identical gap).

            Retain the new handle, publish it, release the old one — element
            aware via the symbol's layout descriptor. Must precede the
            tyAnsiString arm: for `array of string` the symbol's TypeKind names
            the ELEMENT and would wrongly claim the array. }
          IREmitNodeRISCV32(IRB[node]);                { a0 = new data pointer }
          { Move semantics: a fresh user-function result already carries the +1
            for this owner; intrinsics (IRA < 0) keep the conservative retain. }
          if not IRNodeOwnsFreshCallResult(IRB[node]) then
          begin
            rv32_addi(reg_sp, reg_sp, -4); rv32_sw(reg_a0, reg_sp, 0);
            procIdx := FindProc('PXXDynArrayIncRef');
            if procIdx < 0 then Error('compiler error: PXXDynArrayIncRef not found');
            EmitCallProc(procIdx);                     { a0 already = arg0 }
            rv32_lw(reg_a0, reg_sp, 0); rv32_addi(reg_sp, reg_sp, 4);
          end;
          rv32_addi(reg_sp, reg_sp, -4); rv32_sw(reg_a0, reg_sp, 0);  { push new }
          if (Syms[si].Kind = skParam) and Syms[si].IsRef then
          begin
            EmitSlotAddrRISCV32(reg_a2, si);
            rv32_lw(reg_a2, reg_a2, 0);                { a2 = &caller_slot }
          end
          else
            EmitSlotAddrRISCV32(reg_a2, si);           { a2 = slot address }
          rv32_lw(reg_a0, reg_a2, 0);                  { a0 = old handle }
          rv32_lw(reg_a1, reg_sp, 0);                  { a1 = new }
          rv32_sw(reg_a1, reg_a2, 0);                  { publish new }
          EmitLoadDataRefRISCV32(reg_a1, GetOrAllocSymRTTI(si));      { a1 = desc }
          procIdx := FindProc('PXXDynArrayRelease');
          if procIdx < 0 then Error('compiler error: PXXDynArrayRelease not found');
          EmitCallProc(procIdx);                       { release(old, desc) }
          rv32_lw(reg_a0, reg_sp, 0); rv32_addi(reg_sp, reg_sp, 4);   { pop new }
          Exit;
        end;
        if TypeIsFrozenString(Syms[si].TypeKind) and not Syms[si].IsArray then
        begin
          { `f := 'hello'` where f is string[N]: riscv32 had NO frozen store, so the
            buffer was never written and every later read saw length 0. }
          EmitFrozenStoreRISCV32(si, IRB[node]);
          Exit;
        end;
        if Syms[si].TypeKind = tyAnsiString then
        begin
          { Managed-string assignment: build the new handle in a0, then publish
            into the slot (DecRef old). Mirrors i386. }
          valNode := IRB[node];
          { `s := s + x`: append in place; the helper does the whole slot update,
            so none of the retain/release below runs. tyString is recognised too
            but stays on the concat path -- it has no runtime wrapper yet. }
          if IRIsSelfStrAppend(si, valNode) and
             ((IntToTypeKind(IRTk[IRB[valNode]]) = tyAnsiString) or
              (IntToTypeKind(IRTk[IRB[valNode]]) = tyChar)) then
          begin
            EmitAnsiStrAppendToSymRISCV32(si, IRB[valNode]);
            Exit;
          end;
          if IRKind[valNode] = IR_CONST_STR then
          begin
            sVal := GetTokenStrFromRaw(IRA[valNode], IRB[valNode]);
            j := InternStr(sVal);
            { The twin of EmitStaticLitHandle in ir_codegen.inc — read THAT for why a
            literal needs no allocation and, load-bearingly, why it needs NO RETAIN. The
            short version: emit.inc writes a full saturated header for every literal on
            every target, and this backend calls PXXStrDecRef, which has always refused to
            write an MSTR_STATIC_RC block. The reasoning is not repeated here on purpose;
            four more copies of it would go stale one at a time.
            perf-a-every-string-literal-assignment-heap-copies-on-i386-arm32-riscv32-and-xtensa }
            if (OptLevel >= 2) and ((Strs[j].Len > 0) or isNilPy) then
              EmitLoadDataRefRISCV32(reg_a0, Strs[j].Offset + 8)   { a0 = the handle }
            else if (OptLevel >= 2) and (Strs[j].Len = 0) then
              rv32_addi(reg_a0, reg_zero, 0)                        { Pascal '' is nil }
            else
            begin
              EmitLoadImmRISCV32(reg_a0, Strs[j].Len);             { arg0 = len }
              EmitLoadDataRefRISCV32(reg_a1, Strs[j].Offset + 8);  { arg1 = chars }
              procIdx := FindProc('PXXStrFromLit'); if procIdx < 0 then Error('compiler error: PXXStrFromLit not found');
              EmitCallProc(procIdx);                                { a0 = handle }
            end;
          end
          else if IntToTypeKind(IRTk[valNode]) = tyChar then
          begin
            IREmitNodeRISCV32(valNode);                       { a0 = char code }
            rv32_addi(reg_sp, reg_sp, -8); rv32_sw(reg_a0, reg_sp, 0); { [sp] = char }
            rv32_addi(reg_a1, reg_sp, 0);                     { arg1 = &char }
            rv32_addi(reg_a0, reg_zero, 1);                   { arg0 = len 1 }
            procIdx := FindProc('PXXStrFromLit'); EmitCallProc(procIdx);
            rv32_addi(reg_sp, reg_sp, 8);
          end
          else if TypeIsFrozenString(IntToTypeKind(IRTk[valNode])) then
          begin
            IREmitNodeRISCV32(valNode);                       { a0 = inline buffer addr }
            EmitLoadStrLenRISCV32(reg_a2, reg_a0, IRStrTkOf(valNode));   { len = [buf] }
            EmitLeaStrDataRISCV32(reg_a1, reg_a0, IRStrTkOf(valNode));   { arg1 = chars }
            rv32_addi(reg_a0, reg_a2, 0);                     { arg0 = len }
            procIdx := FindProc('PXXStrFromLit'); EmitCallProc(procIdx);
          end
          else
          begin
            IREmitNodeRISCV32(valNode);                       { a0 = source handle }
            { A fresh result (concat / user-call) already carries its +1; a plain
              copy of another handle must IncRef. }
            if not IRNodeOwnsManagedStr(valNode) then
            begin
              if (IRKind[valNode] = IR_LOAD_SYM) and LeafLoadSymFoldsRISCV32(IRA[valNode]) then
              begin
                { the IncRef cannot change the local, so read it again rather
                  than keep the handle on the stack across the call }
                procIdx := FindProc('PXXStrIncRef'); EmitCallProc(procIdx);
                EmitLoadVarToRegRISCV32(reg_a0, IRA[valNode]);
              end
              else
              begin
                rv32_addi(reg_sp, reg_sp, -4); rv32_sw(reg_a0, reg_sp, 0); { save handle }
                procIdx := FindProc('PXXStrIncRef'); EmitCallProc(procIdx);          { a0 = p }
                rv32_lw(reg_a0, reg_sp, 0); rv32_addi(reg_sp, reg_sp, 4);  { restore handle }
              end;
            end;
          end;
          { Publish: store new, DecRef old. New already holds its own +1, so
            storing it BEFORE the release is safe even when new = old (the
            count cannot reach zero), and a string release runs no user code.
            Neither arm needs the new handle after the call, so it is not kept
            on the stack -- the frame-local arm is lw/sw/mv/call, where the
            release-first order took seven instructions. }
          procIdx := FindProc('PXXStrAssign');
          if procIdx >= 0 then
          begin
            { one call with the slot address: two instructions a site where
              the inline load/store/move/call took four or more }
            if (Syms[si].Kind = skParam) and Syms[si].IsRef then
              Rv32LoadSlotWord(reg_a1, si)                               { a1 = caller slot addr }
            else
              EmitSlotAddrRISCV32(reg_a1, si);                           { a1 = &slot }
            EmitCallProc(procIdx);
          end
          else if (Syms[si].Kind = skParam) and Syms[si].IsRef then
          begin
            if FitsImm12RISCV32(Syms[si].Offset) then
              rv32_lw(reg_t0, reg_s0, Syms[si].Offset)                   { t0 = caller slot addr }
            else
            begin
              EmitLoadImmRISCV32(reg_t0, Syms[si].Offset);
              rv32_add(reg_t0, reg_s0, reg_t0);
              rv32_lw(reg_t0, reg_t0, 0);
            end;
            rv32_lw(reg_a1, reg_t0, 0);                                  { a1 = old }
            rv32_sw(reg_a0, reg_t0, 0);                                  { [slot] := new }
            rv32_addi(reg_a0, reg_a1, 0);                                { a0 = old }
            procIdx := FindProc('PXXStrDecRef'); EmitCallProc(procIdx);
          end
          else if LeafLoadSymFoldsRISCV32(si) then
          begin
            EmitLoadVarToRegRISCV32(reg_a1, si);                         { a1 = old }
            EmitStoreVarRISCV32(si);                                     { slot := new, one sw }
            rv32_addi(reg_a0, reg_a1, 0);                                { a0 = old }
            procIdx := FindProc('PXXStrDecRef'); EmitCallProc(procIdx);
          end
          else
          begin
            { a global, or a local past imm12: the same order through the slot
              address in t0, which nothing between here and the call touches }
            EmitSlotAddrRISCV32(reg_t0, si);
            rv32_lw(reg_a1, reg_t0, 0);                                  { a1 = old }
            rv32_sw(reg_a0, reg_t0, 0);                                  { [slot] := new }
            rv32_addi(reg_a0, reg_a1, 0);                                { a0 = old }
            procIdx := FindProc('PXXStrDecRef'); EmitCallProc(procIdx);
          end;
          Exit;
        end;
        { Float destination: coerce the RHS to the slot's float width (i2s/i2d/
          s2d/d2s as needed) before storing. Must precede the Is64Bit branch —
          a Double slot is Is64Bit but a non-double RHS needs conversion, not a
          raw 64-bit move. }
        if IsFloatRISCV32(Syms[IRA[node]].TypeKind) then
        begin
          EmitFloatOperandRISCV32(IRB[node], Syms[IRA[node]].TypeKind);
          if IsDoubleLikeRISCV32(Syms[IRA[node]].TypeKind) then
            EmitStoreVar64RISCV32(IRA[node])
          else
            EmitStoreVarRISCV32(IRA[node]);
          Exit;
        end;
        { C double->int: a float RHS into an integer slot truncates via the
          softfloat kernel (riscv32 has no hardware FP in the value model), not a
          raw bit-copy. __pxx_d2i64 is non-saturating; the low word is the 32-bit
          result. Mirrors the x86-64/i386/aarch64/arm32 cvttsd2si. }
        if CProgramMode and (not IsFloatRISCV32(Syms[IRA[node]].TypeKind)) and
           TypeIsFloat(IntToTypeKind(IRTk[IRB[node]])) then
        begin
          { EmitFloatOperand, not EmitNode64: a SINGLE RHS is one word of single
            bits, which __pxx_d2i64 read as a double -- `int w = floatvar` was 0. }
          EmitFloatOperandRISCV32(IRB[node], tyDouble);     { a0:a1 = double bits }
          procIdx := FindProc('__pxx_d2i64');
          if procIdx < 0 then Error(SoftFloatMissing('__pxx_d2i64'));
          EmitCallProc(procIdx);                            { a0:a1 = truncated int64 }
          if Is64BitRISCV32(Syms[IRA[node]].TypeKind) then
            EmitStoreVar64RISCV32(IRA[node])
          else
            EmitStoreVarRISCV32(IRA[node]);
          Exit;
        end;
        if Is64BitRISCV32(Syms[IRA[node]].TypeKind) then
        begin
          EmitNode64RISCV32(IRB[node]);
          EmitStoreVar64RISCV32(IRA[node]);
        end
        else
        begin
          { a store to an integer of at most 4 bytes keeps only a0 }
          Rv32Low32Demand := TypeIsMachineInt(Syms[IRA[node]].TypeKind) and
                             (not Syms[IRA[node]].IsArray) and
                             (TypeSlotSize(Syms[IRA[node]].TypeKind) <= 4);
          IREmitNodeRISCV32(IRB[node]);
          { {$Q+}: a Q-tagged binop feeding a NARROWER slot wraps at this
            store — Pascal Q+ arithmetic is widened to Int64 by the frontend,
            so the value here is the a0(lo):a1(hi) pair and the destination
            (4/2/1 bytes) truncates it. Re-extend the destination width and
            trap when it differs from the full pair (ILP32 leg of the x86-64
            narrow-store check; bug-qplus-narrow-32bit-backends). }
          if (IRB[node] >= 0) and (IRKind[IRB[node]] = IR_BINOP) and
             (IRIVal[IRB[node]] = 1) and
             TypeIsOrdinal(Syms[IRA[node]].TypeKind) and
             (not Syms[IRA[node]].IsArray) and
             (TypeSlotSize(Syms[IRA[node]].TypeKind) < 8) and
             (Is64BitRISCV32(IntToTypeKind(IRTk[IRB[node]])) or
              (TypeSlotSize(Syms[IRA[node]].TypeKind) < 4)) then
          begin
            if TypeSigned(Syms[IRA[node]].TypeKind) then
            begin
              case TypeSlotSize(Syms[IRA[node]].TypeKind) of
                1: begin
                     rv32_slli(reg_t4, reg_a0, 24);
                     rv32_srai(reg_t4, reg_t4, 24);   { sign-extend low byte }
                   end;
                2: begin
                     rv32_slli(reg_t4, reg_a0, 16);
                     rv32_srai(reg_t4, reg_t4, 16);   { sign-extend low half }
                   end;
              else rv32_addi(reg_t4, reg_a0, 0);      { full low word }
              end;
              rv32_xor(reg_t3, reg_t4, reg_a0);       { lo diff }
              if Is64BitRISCV32(IntToTypeKind(IRTk[IRB[node]])) then
              begin
                rv32_srai(reg_t4, reg_a0, 31);        { expected hi = sign fill }
                rv32_xor(reg_t4, reg_t4, reg_a1);     { hi diff }
                rv32_or(reg_t3, reg_t3, reg_t4);
              end;
            end
            else
            begin
              case TypeSlotSize(Syms[IRA[node]].TypeKind) of
                1: begin
                     rv32_slli(reg_t4, reg_a0, 24);
                     rv32_srli(reg_t4, reg_t4, 24);   { zero-extend low byte }
                   end;
                2: begin
                     rv32_slli(reg_t4, reg_a0, 16);
                     rv32_srli(reg_t4, reg_t4, 16);   { zero-extend low half }
                   end;
              else rv32_addi(reg_t4, reg_a0, 0);      { full low word }
              end;
              rv32_xor(reg_t3, reg_t4, reg_a0);       { lo diff }
              if Is64BitRISCV32(IntToTypeKind(IRTk[IRB[node]])) then
                rv32_or(reg_t3, reg_t3, reg_a1);      { hi must be 0 }
            end;
            EmitOvfTrapRISCV32;                       { trap when t3 <> 0 }
          end;
          EmitStoreVarRISCV32(IRA[node]);
        end;
      end;

    IR_LEA:
      begin
        si := IRA[node];
        { Every arm below that reads the slot's word does it through
          Rv32LoadSlotWord (one lw off(s0) for a frame slot); the address
          itself is only formed when nothing is loaded from it. }
        { Slot holds a heap data pointer (handle) loaded in read/index position:
          a local dynamic array, or an open-array value param (caller passed the
          handle). SetLength keeps the slot address by computing it directly.
          (No COW / by-ref open arrays yet.)

          Deliberately NOT gated on InLValueWrite the way arm32's twin is: on
          this backend an indexed WRITE (`a[3] := 42`) also arrives here with
          InLValueWrite set and needs the DATA pointer, so gating it segfaults
          every element store. IR_SETLEN_DYN takes the slot address from
          EmitDynSetLenSlotAddrRISCV32 instead — see that routine. }
        if (Syms[si].IsArray and (Syms[si].ArrLen = -1)) or
           ((Syms[si].Kind = skParam) and Syms[si].IsArray and not Syms[si].IsRef) then
        begin
          Rv32LoadSlotWord(reg_a0, si);
        { BY-REF (var/out) DYNAMIC-ARRAY PARAM: the frame slot holds
          &caller_slot, so the load above lands on the CALLER'S SLOT and not on
          the data pointer. One more deref. arm32 has carried both loads since
          it was written ("load it (needed either way -- SetLength wants to
          publish through it, Length/indexing want to deref it once more)");
          riscv32 and xtensa each had one.

          MEASURED 2026-09-02, and it is a READ bug before it is a write bug:
          `procedure P(var a: TIntArray)` reading `Length(a)` returned 0 and
          `a[1]` returned 0 on riscv32 and xtensa, where x86-64, i386, arm32 and
          aarch64 all return 4 and 99. Value and const params were correct on
          every target, which is what kept it hidden -- those slots really do
          hold the handle.

          Writing was worse than wrong: `a[3] := 21` through a var param stored
          through the caller's SLOT ADDRESS as if it were the data pointer, so
          it wrote into the caller's stack and the caller's own array was left
          untouched. examples/sat/satdemo.pas died on the next read (SIGSEGV on
          riscv32, SIGBUS on xtensa) and examples/fm the same way.
          bug-a-riscv32-and-xtensa-read-a-var-dynamic-array-param-one-deref-short }
          if (Syms[si].Kind = skParam) and Syms[si].IsRef and
             Syms[si].IsArray and (Syms[si].ArrLen = -1) then
            rv32_lw(reg_a0, reg_a0, 0);
        end
        { Scalar managed string: read position needs the heap handle; write
          position keeps the slot address so the store can publish a new handle.
          A by-ref param's slot already holds the forwarded caller slot addr. }
        { abi-divergence: this arm depends on InLValueWrite, and
          ABIParamSlotHoldsValueAddr takes only a symIdx -- the oracle cannot
          see lvalue-write context, so this question is genuinely outside the
          table rather than a ninth copy of it. The oracle IS consulted, as the
          final arm of this same chain. Reviewed 2026-08-31,
          bug-a-the-abi-oracle-invariant-is-enforced-by-a-grep-that-cannot-fire. }
        else if (Syms[si].TypeKind = tyAnsiString) and not Syms[si].IsArray and
                not InLValueWrite and
                not ((Syms[si].Kind = skParam) and Syms[si].IsRef) then
          Rv32LoadSlotWord(reg_a0, si)
        { Scalar var/out param: the slot holds the forwarded caller address, so
          its lvalue address is [slot], not &slot. Without this deref, taking the
          address of a var param (e.g. forwarding `var op` into another routine's
          `var p`, or `@op`) yields the local slot — the inner write never reaches
          the caller (feature-riscv32-var-param-forwarding). The load/store paths
          and the 64-bit slot-addr emitter already deref; this brings IR_LEA's
          32-bit scalar path in line. Arrays/strings keep their handling above. }
        { By-ref FIXED array or frozen-string param: the slot holds a pointer
          the caller passed (the array data / buffer / forwarded slot), so load
          the pointer itself, not the slot address. Mirrors the i386/x86-64
          catch-all. Without it, `procedure W(var r: TI)` indexed WRITES landed
          on the parameter slot itself — silently lost for 32-bit elements,
          wild for 64-bit ones (bug-riscv32-p256field-coredump). }
        else if ABIParamSlotHoldsValueAddr(si) then
          Rv32LoadSlotWord(reg_a0, si)
        else
          EmitSlotAddrRISCV32(reg_a0, si);
      end;

    IR_SLOTADDR:
      EmitSlotAddrRISCV32(reg_a0, IRA[node]);   { always the slot address }

    IR_FIELD:
      begin
        EmitLow32RISCV32(IRA[node]);
        if FitsImm12RISCV32(Integer(IRIVal[node])) then
        begin
          if Integer(IRIVal[node]) <> 0 then
            rv32_addi(reg_a0, reg_a0, Integer(IRIVal[node]));
        end
        else
        begin
          EmitLoadImmRISCV32(reg_a1, Integer(IRIVal[node]));
          rv32_add(reg_a0, reg_a0, reg_a1);
        end;
      end;

    IR_INDEX:
      begin
        left := IRA[node];
        right := IRB[node];
        lo := IRC[node];
        elemSize := Integer(IRIVal[node]);

        EmitLow32RISCV32(left);              { base: handle (read) / slot addr (write) }
        { Managed-string index: read position already has the handle (IR_LEA
          loaded it); write position holds the slot address -> clone-if-shared
          via PXXStrUnique to get a writable handle (COW). }
        { Two shapes reach here, and only the first was handled: a SCALAR
          managed string (IR_LEA), and a managed string that is itself a FIELD
          or an ARRAY ELEMENT (IR_FIELD / IR_INDEX, stride 1 or 2) —
          `a[i][1] := 'x'` on an `array[0..N] of string`. For the second, a0
          held the element's SLOT ADDRESS and neither the COW call nor the
          deref ran, so the character store landed in the handle slot itself:
          the string's length read back 0 and the handle was left malformed
          (which then segfaulted when scope-exit tried to release it).
          Mirrors the arm32 arm exactly.
          bug-a-riscv32-setlength-on-string-array-element-loses-length }
        if IRIndexNeedsStrCOW(left, elemSize) then
        begin
          if InLValueWrite then
          begin
            procIdx := FindProc('PXXStrUnique');
            if procIdx < 0 then Error('compiler error: PXXStrUnique not found');
            EmitCallProc(procIdx);                 { a0 = unique handle }
          end
          else if (IRKind[left] = IR_LEA) and (Syms[IRA[left]].Kind = skParam) and
                  Syms[IRA[left]].IsRef then
            rv32_lw(reg_a0, reg_a0, 0)             { &handle -> handle }
          else if (IRKind[left] = IR_FIELD) or (IRKind[left] = IR_INDEX) then
            rv32_lw(reg_a0, reg_a0, 0);            { slot -> handle }
        end;
        { A constant index is a byte offset known now, and a frame-local index
          loads straight into a1 (its load touches nothing else): neither needs
          the base spilled around it. Only a computed index does. }
        if IRKind[right] = IR_CONST_INT then
        begin
          imm := Low32((Int64(Low32(IRIVal[right])) - lo) * elemSize);
          if FitsImm12RISCV32(imm) then
          begin
            if imm <> 0 then rv32_addi(reg_a0, reg_a0, imm);
          end
          else
          begin
            EmitLoadImmRISCV32(reg_a1, imm);
            rv32_add(reg_a0, reg_a0, reg_a1);
          end;
          Exit;
        end;
        if (IRKind[right] = IR_LOAD_SYM) and LeafLoadSymFoldsRISCV32(IRA[right]) then
        begin
          EmitLoadVarToRegRISCV32(reg_a1, IRA[right]);
          EmitAddImmRISCV32(reg_a1, reg_t0, -lo);
          EmitScaleIndexRISCV32(reg_a1, elemSize);
          rv32_add(reg_a0, reg_a0, reg_a1);
          Exit;
        end;
        rv32_addi(reg_sp, reg_sp, -4);
        rv32_sw(reg_a0, reg_sp, 0);

        { The INDEX expression is a READ even when the whole IR_INDEX is a write
          target (`b[Length(b)] := c`): left set, IR_LEA(b) inside the index
          kept the slot address and Length read garbage — the store landed
          wild. Same reset x86-64 has always done (b355). }
        savedLVW := InLValueWrite;
        InLValueWrite := False;
        EmitLow32RISCV32(right);
        InLValueWrite := savedLVW;
        EmitAddImmRISCV32(reg_a0, reg_t0, -lo);
        EmitScaleIndexRISCV32(reg_a0, elemSize);

        rv32_lw(reg_a1, reg_sp, 0);
        rv32_addi(reg_sp, reg_sp, 4);
        rv32_add(reg_a0, reg_a0, reg_a1);
      end;

    IR_LOAD_MEM:
      begin
        Rv32EmitAddrOff(IRA[node], imm);       { a0 + imm = the address }
        tk := IntToTypeKind(IRTk[node]);
        sz := TypeSlotSize(tk);
        sgn := TypeSigned(tk);
        if tk = tyExtended then
        begin
          if imm <> 0 then rv32_addi(reg_a0, reg_a0, imm);
          EmitQ2DRISCV32;                       { binary128 at a0 -> double a0:a1 }
        end
        else if sz = 1 then
        begin
          if sgn then rv32_lb(reg_a0, reg_a0, imm) else rv32_lbu(reg_a0, reg_a0, imm);
        end
        else if sz = 2 then
        begin
          if sgn then rv32_lh(reg_a0, reg_a0, imm) else rv32_lhu(reg_a0, reg_a0, imm);
        end
        else if (sz = 8) and Is64BitRISCV32(tk) then
        begin
          { 64-bit load through memory (Int64/Double array element / field):
            two words into a0:a1. Was a single lw — the high word was stale. }
          rv32_lw(reg_a1, reg_a0, imm + 4);
          rv32_lw(reg_a0, reg_a0, imm);
        end
        else if tk = tyRecord then
        begin
          { A record VALUE loaded through memory only ever means a <=8-byte
            by-value record (IRLowerCallArg wraps a record-returning call /
            operator result in IR_LOAD_MEM; >8-byte records go by pointer).
            Load both words — one word passed the temp's first 4 bytes only,
            so a bignum operator chain (`a * b + a`) handed `+` a TBigInt
            whose dynarray handle word was stale garbage
            (bug-riscv32-byval-record-param-one-word). }
          rv32_lw(reg_a1, reg_a0, imm + 4);
          rv32_lw(reg_a0, reg_a0, imm);
        end
        else
          rv32_lw(reg_a0, reg_a0, imm);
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
        IREmitNodeRISCV32(IRB[node]);         { a0 = new handle }
        if not IRNodeOwnsFreshCallResult(IRB[node]) then
        begin
          rv32_addi(reg_sp, reg_sp, -4); rv32_sw(reg_a0, reg_sp, 0);
          procIdx := FindProc('PXXDynArrayIncRef');
          if procIdx < 0 then Error('compiler error: PXXDynArrayIncRef not found');
          EmitCallProc(procIdx);
          rv32_lw(reg_a0, reg_sp, 0); rv32_addi(reg_sp, reg_sp, 4);
        end;
        rv32_addi(reg_sp, reg_sp, -4); rv32_sw(reg_a0, reg_sp, 0);  { push new }
        EmitLow32RISCV32(IRA[node]);         { a0 = slot address }
        rv32_addi(reg_a2, reg_a0, 0);   { mv a2, a0 }              { a2 = slot }
        rv32_lw(reg_a0, reg_a2, 0);           { a0 = old handle }
        rv32_lw(reg_a1, reg_sp, 0);           { a1 = new }
        rv32_sw(reg_a1, reg_a2, 0);           { publish new }
        EmitLoadDataRefRISCV32(reg_a1, GetOrAllocNodeDynDesc(node));  { a1 = desc }
        procIdx := FindProc('PXXDynArrayRelease');
        if procIdx < 0 then Error('compiler error: PXXDynArrayRelease not found');
        EmitCallProc(procIdx);                { release(old, desc) — nil-safe }
        rv32_lw(reg_a0, reg_sp, 0); rv32_addi(reg_sp, reg_sp, 4);   { pop new }
      end;

    IR_STORE_MEM:
      begin
        tk := IntToTypeKind(IRTk[node]);
        sz := TypeSlotSize(tk);
        if TypeIsFrozenString(tk) then
        begin
          { Frozen inline-string store through an address (string[N] record
            field / deref): copy [len][chars] with the length clamped to the
            destination capacity (IR ival; truncating string[N] semantics).
            Mirrors EmitFrozenStoreRISCV32's three source shapes. Without this
            the generic word store below dropped the source ADDRESS into the
            field (bug-pascal-shortstring-no-truncation-buffer-overrun).

            The GUARD is TypeIsFrozenString and not `tk = tyString`, because a
            tyShortString destination is a frozen string too and would otherwise
            fall past this arm into the scalar store below -- which drops the
            source ADDRESS into the slot rather than copying it. Widening is a
            no-op for the kinds that reached here before, since tyString
            satisfies it. }
          valNode := IRB[node];
          memFrozenTk := IRFrozenKindOfAddr(IRA[node]);
          srcFrozenTk := IRStrTkOf(valNode);
          IREmitNodeRISCV32(valNode);                { a0 = source (or char) }
          rv32_addi(reg_sp, reg_sp, -4);
          rv32_sw(reg_a0, reg_sp, 0);                { spill source }
          savedLVW := InLValueWrite;
          InLValueWrite := True;
          EmitLow32RISCV32(IRA[node]);              { a0 = dest addr }
          InLValueWrite := savedLVW;
          rv32_lw(reg_t2, reg_sp, 0);                { t2 = src }
          rv32_addi(reg_sp, reg_sp, 4);
          rv32_addi(reg_t1, reg_a0, 0);              { t1 = dst buffer }
          if IntToTypeKind(IRTk[valNode]) = tyChar then
          begin
            rv32_addi(reg_t0, reg_zero, 1);
            EmitStoreStrLenRISCV32(reg_t0, reg_t1, memFrozenTk);   { len = 1 }
            EmitStoreCharAtStrDataRISCV32(reg_t2, reg_t1, memFrozenTk);
            Exit;
          end;
          if IntToTypeKind(IRTk[valNode]) = tyAnsiString then
          begin
            { nil handle -> empty, else len := [src-8], chars AT src }
            rv32_addi(reg_t3, reg_zero, 0);          { t3 = len, default 0 }
            rv32_beq(reg_t2, reg_zero, 8);           { nil -> keep len 0 }
            rv32_lw(reg_t3, reg_t2, -8)
          end
          else
          begin
            { Source and destination widths are INDEPENDENT here -- see the
              same arm in EmitFrozenStoreRISCV32. }
            EmitLoadStrLenRISCV32(reg_t3, reg_t2, srcFrozenTk);   { len = [src] }
            EmitLeaStrDataRISCV32(reg_t2, reg_t2, srcFrozenTk);   { src chars }
          end;
          i := Integer(IRIVal[node]);                { dest capacity }
          if i <= 0 then i := DEFAULT_STR_CAP;
          EmitLoadImmRISCV32(reg_t0, i);             { t0 = cap }
          rv32_slt(reg_t4, reg_t0, reg_t3);          { t4 = cap < len }
          rv32_beq(reg_t4, reg_zero, 8);             { cap >= len -> keep }
          rv32_addi(reg_t3, reg_t0, 0);              { len = cap }
          EmitStoreStrLenRISCV32(reg_t3, reg_t1, memFrozenTk);   { publish the length }
          EmitLeaStrDataRISCV32(reg_t1, reg_t1, memFrozenTk);    { dst chars }
          EmitCopyBytesRISCV32(reg_t1, reg_t2, reg_t3);
          Exit;
        end;
        { Float destination: coerce the RHS to the target float width (i2d/l2d/
          i2s/s2d/d2s) before storing. Must precede the Is64Bit branch — a Double
          target is Is64Bit but an integer RHS needs int->double conversion, not a
          raw 64-bit bit-copy. Mirrors the IR_STORE_SYM float path. Without this,
          `*(double*)p = intval` stored the raw integer bits as a denormal (e.g.
          sqlite3AtoF's `*pResult = s` for an integer-valued real hung FpDecode). }
        if IsFloatRISCV32(tk) then
        begin
          EmitFloatOperandRISCV32(IRB[node], tk);   { a0(single) / a0:a1(double) }
          if tk = tyExtended then
          begin
            rv32_addi(reg_sp, reg_sp, -8);
            rv32_sw(reg_a0, reg_sp, 0);
            rv32_sw(reg_a1, reg_sp, 4);
            savedLVW := InLValueWrite;
            InLValueWrite := True;
            EmitLow32RISCV32(IRA[node]);
            InLValueWrite := savedLVW;
            rv32_addi(reg_a2, reg_a0, 0);           { a2 = where the 16 bytes go }
            rv32_lw(reg_a0, reg_sp, 0);
            rv32_lw(reg_a1, reg_sp, 4);
            rv32_addi(reg_sp, reg_sp, 8);
            EmitD2QRISCV32;
          end
          else if tk = tyDouble then
          begin
            rv32_addi(reg_sp, reg_sp, -8);
            rv32_sw(reg_a0, reg_sp, 0);
            rv32_sw(reg_a1, reg_sp, 4);
            savedLVW := InLValueWrite;
            InLValueWrite := True;
            EmitLow32RISCV32(IRA[node]);
            InLValueWrite := savedLVW;
            rv32_lw(reg_a1, reg_sp, 0);
            rv32_lw(reg_t1, reg_sp, 4);
            rv32_addi(reg_sp, reg_sp, 8);
            rv32_sw(reg_a1, reg_a0, 0);
            rv32_sw(reg_t1, reg_a0, 4);
          end
          else
          begin
            rv32_addi(reg_sp, reg_sp, -4);
            rv32_sw(reg_a0, reg_sp, 0);
            savedLVW := InLValueWrite;
            InLValueWrite := True;
            EmitLow32RISCV32(IRA[node]);
            InLValueWrite := savedLVW;
            rv32_lw(reg_a1, reg_sp, 0);
            rv32_addi(reg_sp, reg_sp, 4);
            rv32_sw(reg_a1, reg_a0, 0);
          end;
          Exit;
        end;
        if (sz = 8) and Is64BitRISCV32(tk) then
        begin
          { 64-bit store through memory: spill both value words across the
            address evaluation, then store the pair. Was single-word (the
            high word of an Int64/Double field/element store was dropped). }
          EmitNode64RISCV32(IRB[node]);              { a0:a1 = value }
          rv32_addi(reg_sp, reg_sp, -8);
          rv32_sw(reg_a0, reg_sp, 0);
          rv32_sw(reg_a1, reg_sp, 4);
          savedLVW := InLValueWrite;
          InLValueWrite := True;
          Rv32EmitAddrOff(IRA[node], imm);          { a0 + imm = dest addr }
          InLValueWrite := savedLVW;
          rv32_lw(reg_a1, reg_sp, 0);
          rv32_lw(reg_t1, reg_sp, 4);
          rv32_addi(reg_sp, reg_sp, 8);
          rv32_sw(reg_a1, reg_a0, imm);
          rv32_sw(reg_t1, reg_a0, imm + 4);
          Exit;
        end;
        { C double->int: a float RHS into an integer field/element evaluates the
          double (a0:a1) and truncates via softfloat __pxx_d2i64 before the store.
          Mirrors IR_STORE_SYM. }
        if CProgramMode and (not IsFloatRISCV32(tk)) and
           TypeIsFloat(IntToTypeKind(IRTk[IRB[node]])) then
        begin
          EmitFloatOperandRISCV32(IRB[node], tyDouble);   { a0:a1 = double; widens a single }
          procIdx := FindProc('__pxx_d2i64');
          if procIdx < 0 then Error(SoftFloatMissing('__pxx_d2i64'));
          EmitCallProc(procIdx);                    { a0 = truncated int (low word) }
          rv32_addi(reg_sp, reg_sp, -4);
          rv32_sw(reg_a0, reg_sp, 0);
          savedLVW := InLValueWrite;
          InLValueWrite := True;
          EmitLow32RISCV32(IRA[node]);
          InLValueWrite := savedLVW;
          rv32_lw(reg_a1, reg_sp, 0);
          rv32_addi(reg_sp, reg_sp, 4);
          if sz = 1 then rv32_sb(reg_a1, reg_a0, 0)
          else if sz = 2 then rv32_sh(reg_a1, reg_a0, 0)
          else rv32_sw(reg_a1, reg_a0, 0);
          Exit;
        end;
        if tk = tyAnsiString then
        begin
          { MANAGED-STRING store through an ADDRESS (a class/record FIELD, an array
            element, a deref). IR_STORE_SYM has had this since managed strings landed;
            IR_STORE_MEM never got it, so a store through an address just wrote the raw
            source word into the slot.

            For a value that ALREADY is a handle (a concat result, a function result, a
            copy of another string) the raw word happens to be right, which is why
            `F := 'a' + n` and `s := 'lit'; F := s` both worked and hid this. A FROZEN
            LITERAL is not a handle -- it is the address of inline data -- so
            `F := 'lit'` stored a pointer to the literal into a managed slot and the
            field read back EMPTY. Silent, no crash. Same shape as i386's IR_STORE_MEM,
            which has always had this branch.

            Build the new handle in a0 exactly as IR_STORE_SYM does, then publish it
            through the slot address: store new, DecRef old. }
          valNode := IRB[node];
          if IRKind[valNode] = IR_CONST_STR then
          begin
            sVal := GetTokenStrFromRaw(IRA[valNode], IRB[valNode]);
            j := InternStr(sVal);
            { The static-literal handle, same as IR_STORE_SYM above — see the
              note there, and EmitStaticLitHandle in ir_codegen.inc for why
              there is no retain. }
            if (OptLevel >= 2) and ((Strs[j].Len > 0) or isNilPy) then
              EmitLoadDataRefRISCV32(reg_a0, Strs[j].Offset + 8)  { a0 = the handle }
            else if (OptLevel >= 2) and (Strs[j].Len = 0) then
              rv32_addi(reg_a0, reg_zero, 0)                      { Pascal '' is nil }
            else
            begin
              EmitLoadImmRISCV32(reg_a0, Strs[j].Len);            { arg0 = len }
              EmitLoadDataRefRISCV32(reg_a1, Strs[j].Offset + 8); { arg1 = chars }
              procIdx := FindProc('PXXStrFromLit');
              if procIdx < 0 then Error('compiler error: PXXStrFromLit not found');
              EmitCallProc(procIdx);                              { a0 = handle }
            end;
          end
          else if IntToTypeKind(IRTk[valNode]) = tyChar then
          begin
            IREmitNodeRISCV32(valNode);                         { a0 = char code }
            rv32_addi(reg_sp, reg_sp, -8); rv32_sw(reg_a0, reg_sp, 0);
            rv32_addi(reg_a1, reg_sp, 0);                       { arg1 = &char }
            rv32_addi(reg_a0, reg_zero, 1);                     { arg0 = len 1 }
            procIdx := FindProc('PXXStrFromLit');
            if procIdx < 0 then Error('compiler error: PXXStrFromLit not found');
            EmitCallProc(procIdx);
            rv32_addi(reg_sp, reg_sp, 8);
          end
          else if TypeIsFrozenString(IntToTypeKind(IRTk[valNode])) then
          begin
            IREmitNodeRISCV32(valNode);                         { a0 = inline buffer addr }
            EmitLoadStrLenRISCV32(reg_a2, reg_a0, IRStrTkOf(valNode));   { len = [buf] }
            EmitLeaStrDataRISCV32(reg_a1, reg_a0, IRStrTkOf(valNode));   { arg1 = chars }
            rv32_addi(reg_a0, reg_a2, 0);                       { arg0 = len }
            procIdx := FindProc('PXXStrFromLit');
            if procIdx < 0 then Error('compiler error: PXXStrFromLit not found');
            EmitCallProc(procIdx);
          end
          else
          begin
            IREmitNodeRISCV32(valNode);                         { a0 = source handle }
            { a fresh result (concat / user call) already carries its +1; a plain copy
              of another handle must IncRef }
            if not IRNodeOwnsManagedStr(valNode) then
            begin
              rv32_addi(reg_sp, reg_sp, -4); rv32_sw(reg_a0, reg_sp, 0);
              procIdx := FindProc('PXXStrIncRef');
              if procIdx < 0 then Error('compiler error: PXXStrIncRef not found');
              EmitCallProc(procIdx);
              rv32_lw(reg_a0, reg_sp, 0); rv32_addi(reg_sp, reg_sp, 4);
            end;
          end;

          { publish through the slot ADDRESS: [slot] := new, then DecRef the old }
          rv32_addi(reg_sp, reg_sp, -4); rv32_sw(reg_a0, reg_sp, 0);   { push new }
          savedLVW := InLValueWrite;
          InLValueWrite := True;
          EmitLow32RISCV32(IRA[node]);                                { a0 = slot address }
          InLValueWrite := savedLVW;
          rv32_addi(reg_t0, reg_a0, 0);                                { t0 = slot addr }
          rv32_lw(reg_a1, reg_t0, 0);                                  { a1 = old handle }
          rv32_lw(reg_a0, reg_sp, 0);                                  { a0 = new handle }
          rv32_sw(reg_a0, reg_t0, 0);                                  { [slot] := new }
          rv32_addi(reg_a0, reg_a1, 0);                                { a0 = old }
          procIdx := FindProc('PXXStrDecRef');
          if procIdx < 0 then Error('compiler error: PXXStrDecRef not found');
          EmitCallProc(procIdx);
          rv32_addi(reg_sp, reg_sp, 4);                                { drop the pushed new }
          Exit;
        end;

        valNode := IRB[node];
        if IRKind[valNode] = IR_CONST_INT then
          leafVal := not IsFloatRISCV32(IntToTypeKind(IRTk[valNode]))
        else if Rv32ConstIntValue(valNode, fv) then
          leafVal := True
        else
          leafVal := (IRKind[valNode] = IR_LOAD_SYM) and
                     LeafLoadSymFoldsRISCV32(IRA[valNode]) and
                     (Rv32Exact32(valNode, False) or Rv32Exact32(valNode, True)) and
                     Rv32AddrRunsNothing(IRA[node], 0);
        if leafVal then
        begin
          { The value is a constant, or an integer frame local the address
            cannot change (nothing in it runs): compute the address first and
            load the value straight into a1, with no spill around it. }
          savedLVW := InLValueWrite;
          InLValueWrite := True;
          Rv32EmitAddrOff(IRA[node], imm);
          InLValueWrite := savedLVW;
          if IRKind[valNode] = IR_CONST_INT then
            EmitLoadImmRISCV32(reg_a1, Low32(IRIVal[valNode]))
          else if IRKind[valNode] <> IR_LOAD_SYM then
            EmitLoadImmRISCV32(reg_a1, Low32(fv))          { folded: binop, not, neg, cast }
          else
            EmitLoadVarToRegRISCV32(reg_a1, IRA[valNode]);
        end
        else if Rv32FrameAddrBase(IRA[node], imm) then
        begin
          { the address is one load or addi off s0 (plus a constant): the
            value stays in a0 and the address goes to a1 after it, in the
            same order as below, with no spill }
          EmitLow32RISCV32(valNode);
          Rv32EmitFrameAddrBase(reg_a1, IRA[node]);
          if sz = 1 then rv32_sb(reg_a0, reg_a1, imm)
          else if sz = 2 then rv32_sh(reg_a0, reg_a1, imm)
          else rv32_sw(reg_a0, reg_a1, imm);
          Exit;
        end
        else
        begin
          EmitLow32RISCV32(valNode);
          rv32_addi(reg_sp, reg_sp, -4);
          rv32_sw(reg_a0, reg_sp, 0);

          savedLVW := InLValueWrite;
          InLValueWrite := True;
          Rv32EmitAddrOff(IRA[node], imm);
          InLValueWrite := savedLVW;
          rv32_lw(reg_a1, reg_sp, 0);
          rv32_addi(reg_sp, reg_sp, 4);
        end;

        if sz = 1 then
          rv32_sb(reg_a1, reg_a0, imm)
        else if sz = 2 then
          rv32_sh(reg_a1, reg_a0, imm)
        else
          rv32_sw(reg_a1, reg_a0, imm);
      end;

    IR_BINOP:
      begin
        left := IRA[node];
        right := IRB[node];
        op := IRC[node];

        if Rv32ConstIntValue(node, fv) then
        begin
          EmitLoadImmRISCV32(reg_a0, Low32(fv));
          if Is64BitRISCV32(IntToTypeKind(IRTk[node])) then
            EmitLoadImmRISCV32(reg_a1, Low32(fv shr 32));
          Exit;
        end;

        { a 32-bit result that is its operand's own low word (a cast to a
          32-bit type, a mask with $FFFFFFFF): just the operand }
        if (TypeSlotSize(IntToTypeKind(IRTk[node])) = 4) and
           TypeIsMachineInt(IntToTypeKind(IRTk[node])) and (Rv32SameLow32(node) >= 0) then
        begin
          EmitLow32RISCV32(Rv32SameLow32(node));
          Exit;
        end;

        if (IntToTypeKind(IRTk[node]) = tyAnsiString) and (op = Ord(tkPlus)) then
        begin
          { A CHAIN: `a + b + c` is ((a + b) + c), and concatenating pairwise
            copied the whole left side once per term -- 570 us for
            `x := 'abc' + x + ',' + 'def'` with a 700-byte x on a C3. So a chain
            is flattened (at most 64 terms; a longer left side is one term that
            is itself a chain), every term is evaluated left to right and kept
            on the stack, and PXXStrConcatN sums the lengths and copies each
            term once into an exact-size block. Exact, not with room: a result
            stored in a long-lived string would otherwise keep the spare
            capacity for its whole life (measured ~800 B of retained heap on
            the remote-thermostat brain).
            Stack after the terms: term j at [sp + 8k + 4(k-1-j)], below them
            k (len, src) pairs, pair j at [sp + 8j]. }
          if Rv32IsStrConcat(left) then
          begin
            ck := 2;                                 { node's right term + the leftmost }
            ci := left;
            while Rv32IsStrConcat(ci) and (ck < 64) do begin Inc(ck); ci := IRA[ci]; end;
            SetLength(chain, ck);
            chain[0] := ci;
            ci := node;
            for ck := Length(chain) - 1 downto 1 do
            begin
              chain[ck] := IRB[ci];
              ci := IRA[ci];
            end;
            ck := Length(chain);
            for ci := 0 to ck - 1 do
            begin
              IREmitNodeRISCV32(chain[ci]);
              rv32_addi(reg_sp, reg_sp, -4); rv32_sw(reg_a0, reg_sp, 0);
            end;
            rv32_addi(reg_sp, reg_sp, -8 * ck);
            for ci := 0 to ck - 1 do
            begin
              EmitStrOperandRISCV32(IRStrTkOf(chain[ci]), 8 * ck + 4 * (ck - 1 - ci), reg_t1, reg_t2);
              rv32_sw(reg_t1, reg_sp, 8 * ci);
              rv32_sw(reg_t2, reg_sp, 8 * ci + 4);
            end;
            rv32_addi(reg_a0, reg_sp, 0);
            rv32_addi(reg_a1, reg_zero, ck);
            procIdx := FindProc('PXXStrConcatN');
            if procIdx < 0 then Error('compiler error: PXXStrConcatN not found');
            EmitCallProc(procIdx);
            rv32_sw(reg_a0, reg_sp, 0);              { the result, over pair 0 }
            for ci := 0 to ck - 1 do
              if (IntToTypeKind(IRTk[chain[ci]]) = tyAnsiString) and IRNodeOwnsManagedStr(chain[ci]) then
              begin
                rv32_lw(reg_a0, reg_sp, 8 * ck + 4 * (ck - 1 - ci));
                procIdx := FindProc('PXXStrDecRef'); EmitCallProc(procIdx);
              end;
            rv32_lw(reg_a0, reg_sp, 0);
            rv32_addi(reg_sp, reg_sp, 12 * ck);
            Exit;
          end;
          { Managed-string concat -> PXXStrConcat(lenA, srcA, srcB, lenB). Each
            operand is a handle (len [h-8], 0 if nil), a frozen tyString (len
            [buf], src buf+8), or a char (len 1, src &slot). Operands pushed:
            [sp]=rhs, [sp+4]=lhs. }
          IREmitNodeRISCV32(left);  rv32_addi(reg_sp, reg_sp, -4); rv32_sw(reg_a0, reg_sp, 0);
          IREmitNodeRISCV32(right); rv32_addi(reg_sp, reg_sp, -4); rv32_sw(reg_a0, reg_sp, 0);
          EmitStrOperandRISCV32(IRStrTkOf(right), 0, reg_t1, reg_t2);  { lenB, srcB }
          EmitStrOperandRISCV32(IRStrTkOf(left),  4, reg_a0, reg_a1);  { lenA, srcA }
          rv32_addi(reg_a2, reg_t2, 0);    { a2 = srcB }
          rv32_addi(reg_a3, reg_t1, 0);    { a3 = lenB }
          procIdx := FindProc('PXXStrConcat');
          if procIdx < 0 then Error('compiler error: PXXStrConcat not found');
          EmitCallProc(procIdx);                { a0 = result handle }
          { release fresh tyAnsiString BINOP operands (nested concat temporaries) }
          EmitReleaseStrOperandsRISCV32(left, right);  { and drop rhs, lhs }
          Exit;
        end;

        if ((op = Ord(tkEq)) or (op = Ord(tkNeq))) and
           ((IntToTypeKind(IRTk[left]) = tyAnsiString) or (IntToTypeKind(IRTk[right]) = tyAnsiString) or
            TypeIsFrozenString(IntToTypeKind(IRTk[left])) or TypeIsFrozenString(IntToTypeKind(IRTk[right]))) then
        begin
          { String equality (managed handle, frozen buffer, or char operands —
            EmitStrOperandRISCV32 normalizes each) -> PXXStrEq -> 1/0.
            Was gated on tyAnsiString only, so frozen = frozen (e.g.
            ParamStr(1) = '--selftest') compared ADDRESSES. }
          IREmitNodeRISCV32(left);  rv32_addi(reg_sp, reg_sp, -4); rv32_sw(reg_a0, reg_sp, 0);
          IREmitNodeRISCV32(right); rv32_addi(reg_sp, reg_sp, -4); rv32_sw(reg_a0, reg_sp, 0);
          EmitStrOperandRISCV32(IRStrTkOf(right), 0, reg_t1, reg_t2);  { lenB, srcB }
          EmitStrOperandRISCV32(IRStrTkOf(left),  4, reg_a0, reg_a1);  { lenA, srcA }
          rv32_addi(reg_a2, reg_t1, 0);    { a2 = lenB }
          rv32_addi(reg_a3, reg_t2, 0);    { a3 = srcB }
          procIdx := FindProc('PXXStrEq');
          if procIdx < 0 then Error('compiler error: PXXStrEq not found');
          EmitCallProc(procIdx);                { a0 = 1/0 }
          { release fresh operand temporaries }
          EmitReleaseStrOperandsRISCV32(left, right);  { and drop rhs, lhs }
          if op = Ord(tkNeq) then rv32_xori(reg_a0, reg_a0, 1);
          Exit;
        end;

        if ((op = Ord(tkLt)) or (op = Ord(tkLe)) or (op = Ord(tkGt)) or (op = Ord(tkGe))) and
           ((IntToTypeKind(IRTk[left]) = tyAnsiString) or (IntToTypeKind(IRTk[right]) = tyAnsiString) or
            TypeIsFrozenString(IntToTypeKind(IRTk[left])) or TypeIsFrozenString(IntToTypeKind(IRTk[right]))) then
        begin
          { ORDERED string compare -> PXXStrCmp3 -> -1/0/1. This arm did not
            exist on ANY cross backend: only =/<> were special-cased, so `a < b`
            fell through to the integer compare below and compared the two heap
            HANDLES. `'zzz' < 'aaa'` then answered by allocation order — silent,
            wrong, and on all four targets.
            bug-a-ordered-string-comparison-of-a-parameter-compares-handles-on-every-cross-target
            Deliberately a byte-for-byte clone of the equality arm above (same
            operand normalisation, same temporary release) with only the callee
            and the result tail changed. }
          IREmitNodeRISCV32(left);  rv32_addi(reg_sp, reg_sp, -4); rv32_sw(reg_a0, reg_sp, 0);
          IREmitNodeRISCV32(right); rv32_addi(reg_sp, reg_sp, -4); rv32_sw(reg_a0, reg_sp, 0);
          EmitStrOperandRISCV32(IRStrTkOf(right), 0, reg_t1, reg_t2);  { lenB, srcB }
          EmitStrOperandRISCV32(IRStrTkOf(left),  4, reg_a0, reg_a1);  { lenA, srcA }
          rv32_addi(reg_a2, reg_t1, 0);    { a2 = lenB }
          rv32_addi(reg_a3, reg_t2, 0);    { a3 = srcB }
          procIdx := FindProc('PXXStrCmp3');
          if procIdx < 0 then Error('compiler error: PXXStrCmp3 not found');
          EmitCallProc(procIdx);                { a0 = -1/0/1 }
          EmitReleaseStrOperandsRISCV32(left, right);  { and drop rhs, lhs }
          { -1/0/1 -> 0/1, the same tail the soft-float compare uses }
          if op = Ord(tkLt) then rv32_slti(reg_a0, reg_a0, 0)
          else if op = Ord(tkLe) then rv32_slti(reg_a0, reg_a0, 1)
          else if op = Ord(tkGt) then begin rv32_xori(reg_a0, reg_a0, 1); rv32_sltiu(reg_a0, reg_a0, 1); end
          else rv32_sltiu(reg_a0, reg_a0, 2);   { tkGe: in {0,1} }
          Exit;
        end;

        { Float arithmetic/compare via the soft-float kernels. MUST precede the
          64-bit check below — Double is now Is64Bit (a0:a1 storage shape) but its
          arithmetic is soft-float, not integer. Key off the operands: a compare
          carries a Boolean result tk. }
        { IRValueKind on the OPERANDS, not IRTk: an IR_LEA/IR_FIELD/IR_INDEX
          operand is an ADDRESS whose IRTk names the type AT it, so `@V[0]`
          over an array of Double reported tyDouble and sent a pure address
          computation in here -- arriving with `and`, which no soft-float
          kernel implements. See IRValueKind in ir.inc for the measurement. }
        if IsFloatRISCV32(IntToTypeKind(IRTk[node])) or
           IsFloatRISCV32(IRValueKind(left)) or
           IsFloatRISCV32(IRValueKind(right)) then
        begin
          EmitFloatBinopRISCV32(node);
          Exit;
        end;

        { 64-bit (Int64/UInt64) ops use the dedicated a0:a1 path. A comparison
          carries a Boolean result tk, so key off the operands too. }
        { `in` is NOT 64-bit arithmetic: its result is Boolean and its right
          operand is a SET ADDRESS. Routing it here on a 64-bit LEFT operand
          reached the 64-bit emitter, which has no tkIn arm and raised
          "64-bit binop operator not yet supported" -- `q in s` with an Int64 q
          failed to COMPILE on all four 32-bit backends. Handled below instead,
          where the element is narrowed safely first.
          bug-a-set-membership-truncates-the-test-value-on-32-bit-backends }
        if low32Dem then narrow := Rv32NarrowBinop(node);
        if narrow >= 2 then
        begin
          { 32-bit div/mod of two 32-bit operands (see Rv32NarrowBinop) }
          IREmitNodeRISCV32(left);
          if (IRKind[right] = IR_LOAD_SYM) and LeafLoadSymFoldsRISCV32(IRA[right]) then
            EmitLoadVarToRegRISCV32(reg_a1, IRA[right])
          else if IRKind[right] = IR_CONST_INT then
            EmitLoadImmRISCV32(reg_a1, Low32(IRIVal[right]))
          else
          begin
            rv32_addi(reg_sp, reg_sp, -4);
            rv32_sw(reg_a0, reg_sp, 0);
            IREmitNodeRISCV32(right);
            rv32_addi(reg_a1, reg_a0, 0);
            rv32_lw(reg_a0, reg_sp, 0);
            rv32_addi(reg_sp, reg_sp, 4);
          end;
          if not Rv32DivisorIsNonzeroConst(right, False) then EmitDivZeroCheckRV32(True);
          if op = Ord(tkDiv) then
          begin
            if narrow = 3 then rv32_divu(reg_a0, reg_a0, reg_a1) else rv32_div(reg_a0, reg_a0, reg_a1);
          end
          else
          begin
            if narrow = 3 then rv32_remu(reg_a0, reg_a0, reg_a1) else rv32_rem(reg_a0, reg_a0, reg_a1);
          end;
          Exit;
        end;

        { A COMPARISON of two values that are 32-bit by type (or constants in
          range) has the same answer in 32 bits as in 64, provided both are
          extended the same way: signed both, or unsigned both. Integer
          arithmetic is typed Int64, so `i < n - 1` stays 64-bit -- n - 1 is
          not 32-bit by type -- but `i < n`, `c = 0`, `w <> v` do not need the
          ~10-instruction pair compare. The signedness is decided HERE, not by
          the 32-bit arm's TypeCompareUnsigned, which would call a LongWord
          against an Int64-typed constant signed. }
        cmp32 := 0;
        if (narrow = 0) and
           ((op = Ord(tkEq)) or (op = Ord(tkNeq)) or (op = Ord(tkLt)) or
            (op = Ord(tkGt)) or (op = Ord(tkLe)) or (op = Ord(tkGe))) and
           not IsFloatRISCV32(IRValueKind(left)) and not IsFloatRISCV32(IRValueKind(right)) then
        begin
          if Rv32Exact32(left, False) and Rv32Exact32(right, False) then cmp32 := 1
          else if Rv32Exact32(left, True) and Rv32Exact32(right, True) then cmp32 := 2;
          { `a > 5ull` of an int is an unsigned compare of two sign-extended
            values, which their low words answer as well -- unsigned
            bug-c-riscv32-an-int-against-an-unsigned-64-bit-constant-is-signed }
          if (cmp32 = 1) and
             (Is64BitRISCV32(IntToTypeKind(IRTk[left])) or Is64BitRISCV32(IntToTypeKind(IRTk[right]))) and
             TypeBinop64Unsigned(op, IntToTypeKind(IRTk[left]), IntToTypeKind(IRTk[right])) then
            cmp32 := 2;
        end;

        if (narrow = 0) and (cmp32 = 0) and (op <> Ord(tkIn)) and
           (Is64BitRISCV32(IntToTypeKind(IRTk[node])) or
            Is64BitRISCV32(IntToTypeKind(IRTk[left])) or
            Is64BitRISCV32(IntToTypeKind(IRTk[right]))) then
        begin
          EmitBinop64RISCV32(left, right, op,
            not TypeBinop64Unsigned(op, IntToTypeKind(IRTk[left]), IntToTypeKind(IRTk[right])),
            (IRIVal[node] = 1) and ((op = Ord(tkPlus)) or (op = Ord(tkMinus)) or (op = Ord(tkStar))),
            not TypeSigned(IntToTypeKind(IRTk[node])));
          Exit;
        end;

        if (op = Ord(tkPlus)) and TypeIsFrozenString(IntToTypeKind(IRTk[node])) then
          Error('target riscv32: frozen tyString concat unsupported; only literal+literal folds (combine nested string literals)');

        Rv32Low32Demand := narrow = 1;
        IREmitNodeRISCV32(left);
        { 64-bit element into `in`: a set holds only 0..255, so any nonzero high
          word -- $FFFFFFFF for a negative included -- is out of range. Saturate
          to 256 and let the EXISTING unsigned in-range test decide it. Before
          the spill: a1 is the high word and the right operand overwrites it. }
        if (op = Ord(tkIn)) and Is64BitRISCV32(IntToTypeKind(IRTk[left])) then
        begin
          rv32_beq(reg_a1, reg_zero, 8);        { high = 0 -> keep the value }
          rv32_addi(reg_a0, reg_zero, 256);     { else saturate out of range }
        end;
        { `+`/`-` of a small constant is one addi, and of 0 nothing at all --
          `Int64(p)` reaches here as p + 0 and `Int64(p) - 8` as a sub.
          Integer and pointer results only, never under {$Q+}. }
        if ((op = Ord(tkPlus)) or (op = Ord(tkMinus))) and
           (IRKind[right] = IR_CONST_INT) and (IRIVal[node] <> 1) and
           ((narrow = 1) or
            ((cmp32 = 0) and
             (TypeIsMachineInt(IntToTypeKind(IRTk[node])) or
              (IntToTypeKind(IRTk[node]) = tyPointer)) and
             not Is64BitRISCV32(IntToTypeKind(IRTk[node])) and
             not Is64BitRISCV32(IntToTypeKind(IRTk[right])))) then
        begin
          imm := Integer(Low32(IRIVal[right]));
          if op = Ord(tkMinus) then imm := -imm;
          if (imm >= -2048) and (imm <= 2047) then
          begin
            if imm <> 0 then rv32_addi(reg_a0, reg_a0, imm);
            Exit;
          end;
        end;
        { right straight into a1 when it is a constant or an off(s0) local:
          neither can disturb a0, so left needs no spill }
        if (IRKind[right] = IR_CONST_INT) and
           ((narrow = 1) or (cmp32 <> 0) or not Is64BitRISCV32(IntToTypeKind(IRTk[right]))) then
        begin
          if IntToTypeKind(IRTk[right]) = tySingle then
            EmitLoadImmRISCV32(reg_a1, DoubleBitsToSingleBits(IRIVal[right]))
          else
            EmitLoadImmRISCV32(reg_a1, Low32(IRIVal[right]));
        end
        else if (IRKind[right] = IR_LOAD_SYM) and LeafLoadSymFoldsRISCV32(IRA[right]) then
          EmitLoadVarToRegRISCV32(reg_a1, IRA[right])
        else
        begin
          rv32_addi(reg_sp, reg_sp, -4);
          rv32_sw(reg_a0, reg_sp, 0);

          Rv32Low32Demand := narrow = 1;
          IREmitNodeRISCV32(right);
          rv32_addi(reg_a1, reg_a0, 0);

          rv32_lw(reg_a0, reg_sp, 0);
          rv32_addi(reg_sp, reg_sp, 4);
        end;

        if op = Ord(tkPlus) then
        begin
          { {$Q+}: on ILP32 the 32-bit op IS the full width, so the verdict is
            computed here (no flags on RISC-V: slt/sltu comparisons into t3,
            EmitOvfTrapRISCV32 traps on t3<>0). Sub-32-bit destinations are
            exact here and range-checked at the narrowing store
            (bug-qplus-narrow-32bit-backends). }
          if IRIVal[node] = 1 then
          begin
            rv32_addi(reg_t0, reg_a0, 0);           { t0 = left }
            rv32_add(reg_a0, reg_a0, reg_a1);
            if TypeSigned(IntToTypeKind(IRTk[node])) then
            begin
              rv32_slt(reg_t3, reg_a0, reg_t0);     { result < left }
              rv32_slt(reg_t4, reg_a1, reg_zero);   { right < 0 }
              rv32_xor(reg_t3, reg_t3, reg_t4);     { differ = signed overflow }
            end
            else
              rv32_sltu(reg_t3, reg_a0, reg_t0);    { carry out = overflow }
            EmitOvfTrapRISCV32;
          end
          else
            rv32_add(reg_a0, reg_a0, reg_a1);
        end
        else if op = Ord(tkMinus) then
        begin
          if IRIVal[node] = 1 then
          begin
            rv32_addi(reg_t0, reg_a0, 0);           { t0 = left }
            rv32_sub(reg_a0, reg_a0, reg_a1);
            if TypeSigned(IntToTypeKind(IRTk[node])) then
            begin
              rv32_slt(reg_t3, reg_a0, reg_t0);     { result < left }
              rv32_slt(reg_t4, reg_zero, reg_a1);   { right > 0 }
              rv32_xor(reg_t3, reg_t3, reg_t4);     { differ = signed overflow }
            end
            else
              rv32_sltu(reg_t3, reg_t0, reg_a1);    { left < right = borrow }
            EmitOvfTrapRISCV32;
          end
          else
            rv32_sub(reg_a0, reg_a0, reg_a1);
        end
        else if op = Ord(tkStar) then
        begin
          if (IRIVal[node] = 1) and TypeSigned(IntToTypeKind(IRTk[node])) then
          begin
            { signed checked mul: trap unless mulh equals the sign extension
              of the low product. Unsigned checked mul stays deferred, like
              the 64-bit pair path records. }
            rv32_mulh(reg_t0, reg_a0, reg_a1);      { t0 = high 32 of product }
            rv32_mul(reg_a0, reg_a0, reg_a1);       { a0 = low 32 }
            rv32_srai(reg_t4, reg_a0, 31);          { t4 = sign fill of low }
            rv32_xor(reg_t3, reg_t0, reg_t4);       { nonzero = overflow }
            EmitOvfTrapRISCV32;
          end
          else
            rv32_mul(reg_a0, reg_a0, reg_a1);
        end
        else if op = Ord(tkDiv) then
        begin
          if not Rv32DivisorIsNonzeroConst(right, False) then EmitDivZeroCheckRV32(True);
          { unsigned dividend (Cardinal/LongWord, C unsigned int) -> divu }
          if TypeDivideUnsigned(IntToTypeKind(IRTk[left]), IntToTypeKind(IRTk[right])) then rv32_divu(reg_a0, reg_a0, reg_a1)
          else rv32_div(reg_a0, reg_a0, reg_a1);
        end
        else if op = Ord(tkMod) then
        begin
          if not Rv32DivisorIsNonzeroConst(right, False) then EmitDivZeroCheckRV32(True);
          if TypeDivideUnsigned(IntToTypeKind(IRTk[left]), IntToTypeKind(IRTk[right])) then rv32_remu(reg_a0, reg_a0, reg_a1)
          else rv32_rem(reg_a0, reg_a0, reg_a1);
        end
        else if op = Ord(tkAnd) then rv32_and(reg_a0, reg_a0, reg_a1)
        else if op = Ord(tkOr) then rv32_or(reg_a0, reg_a0, reg_a1)
        else if op = Ord(tkXor) then rv32_xor(reg_a0, reg_a0, reg_a1)
        else if op = Ord(tkShl) then rv32_sll(reg_a0, reg_a0, reg_a1)
        else if op = Ord(tkShrLogical) then rv32_srl(reg_a0, reg_a0, reg_a1) { logical shr }
        else if op = Ord(tkShr) then rv32_sra(reg_a0, reg_a0, reg_a1)  { C signed >> (bug-c-signed-arith-shift-right) }
        else if op = Ord(tkEq) then
        begin
          if not Rv32IsZeroConst(right) then rv32_sub(reg_a0, reg_a0, reg_a1);
          rv32_sltiu(reg_a0, reg_a0, 1);          { seqz }
        end
        else if op = Ord(tkNeq) then
        begin
          if not Rv32IsZeroConst(right) then rv32_sub(reg_a0, reg_a0, reg_a1);
          rv32_sltu(reg_a0, reg_zero, reg_a0);    { snez }
        end
        else if (op = Ord(tkLt)) or (op = Ord(tkGt)) or
                (op = Ord(tkLe)) or (op = Ord(tkGe)) then
        begin
          { Unsigned operands (Cardinal/LongWord, C unsigned int) use sltu, not
            slt — was hardcoded signed, so an inline `LongWord > 0` / C
            `(a-10u) > 0` compared signed. }
          sgn := not TypeCompareUnsigned(IntToTypeKind(IRTk[left]), IntToTypeKind(IRTk[right]));
          if cmp32 = 1 then sgn := True
          else if cmp32 = 2 then sgn := False;
          if op = Ord(tkLt) then
          begin
            if sgn then rv32_slt(reg_a0, reg_a0, reg_a1)
            else rv32_sltu(reg_a0, reg_a0, reg_a1);
          end
          else if op = Ord(tkGt) then
          begin
            if sgn then rv32_slt(reg_a0, reg_a1, reg_a0)
            else rv32_sltu(reg_a0, reg_a1, reg_a0);
          end
          else if op = Ord(tkLe) then
          begin
            if sgn then rv32_slt(reg_a0, reg_a1, reg_a0)
            else rv32_sltu(reg_a0, reg_a1, reg_a0);
            rv32_xori(reg_a0, reg_a0, 1);
          end
          else { tkGe }
          begin
            if sgn then rv32_slt(reg_a0, reg_a0, reg_a1)
            else rv32_sltu(reg_a0, reg_a0, reg_a1);
            rv32_xori(reg_a0, reg_a0, 1);
          end;
        end
        else if op = Ord(tkIn) then
        begin
          { Set membership: a0 = element, a1 = set address. Branch-free:
            in-range flag (elem < 256) gates both the byte offset (so an
            out-of-range element never derefs past the 32-byte set) and the
            result bit. Result 0/1 -> a0. }
          rv32_sltiu(reg_t2, reg_a0, 256);        { t2 = in-range (0/1) }
          rv32_sub(reg_t0, reg_zero, reg_t2);     { t0 = 0 or 0xFFFFFFFF mask }
          rv32_srli(reg_t1, reg_a0, 3);           { byte index }
          rv32_and(reg_t1, reg_t1, reg_t0);       { clamp to 0 when out of range }
          rv32_add(reg_t1, reg_a1, reg_t1);
          rv32_lbu(reg_t1, reg_t1, 0);            { set byte }
          rv32_andi(reg_t0, reg_a0, 7);           { bit index }
          rv32_srl(reg_t1, reg_t1, reg_t0);
          rv32_andi(reg_t1, reg_t1, 1);
          rv32_and(reg_a0, reg_t1, reg_t2);
        end
        else
        begin
          ErrorIdent := 'op ' + MangleSuffix(op);
          Error('target riscv32: unsupported binary operator');
        end;
      end;

    IR_CALL:
      begin
        procIdx := IRA[node];
        if procIdx = -Ord(tkGetMem) then
        begin
          { GetMem / New / class instantiation. For a class: alloc, store the
            VMT pointer at offset 0, run the ctor, return Self in a0 (mirrors
            the arm32 shape at rv32 word width). }
          j := IRC[node];                     { class idx (or < base) }
          argNode := IRB[node];               { size arg }
          IREmitNodeRISCV32(IRA[argNode]);    { size -> a0 }
          EmitHeapAllocLockedRISCV32;         { a0 = payload pointer }
          if j < REC_UCLASS_BASE then
            Exit;                             { plain GetMem }
          EmitLoadDataRefRISCV32(reg_t1, UClsVMTOffset[j - REC_UCLASS_BASE]);
          rv32_sw(reg_t1, reg_a0, 0);         { [Self] = VMT }
          j := IRResolveCtorProc(node, j);      { overload-resolved ctor PROC }
          if j < 0 then
            Exit;                             { no ctor: instance in a0 }
          ctorP := j;
          rv32_addi(reg_sp, reg_sp, -4); rv32_sw(reg_a0, reg_sp, 0);  { Self, deepest }
          nArgs := 1;                         { WORDS }
          ctorPj := 1;                        { parameter index; Self is 0 }
          argNode := IRB[node];               { size arg }
          argNode := IRB[argNode];            { first explicit ctor arg }
          while argNode <> -1 do
          begin
            { EmitCallArgWordsRISCV32 is the ladder the direct, indirect and
              virtual paths already share; the constructor was the FOURTH path
              and it carried none -- one word per argument, whatever its class.
              So an Int64 or a 5..8 byte record constructor parameter lost its
              high word and shifted every parameter after it. Measured:
              `TC64.Create(70000, 1, 2, 3, 4)` with `a: Int64`.
              bug-a-the-constructor-argument-ladder-is-the-copy-that-never-learned-argument-classes }
            EmitCallArgWordsRISCV32(ctorP, ctorPj, argNode, nArgs);
            Inc(ctorPj);
            argNode := IRB[argNode];
          end;
          if nArgs <= 8 then
          begin
            for i := 0 to nArgs - 1 do
              rv32_lw(reg_a0 + i, reg_sp, (nArgs - 1 - i) * 4);
            rv32_lw(reg_t1, reg_sp, (nArgs - 1) * 4);            { Self again }
            rv32_addi(reg_sp, reg_sp, nArgs * 4);
            rv32_addi(reg_sp, reg_sp, -4); rv32_sw(reg_t1, reg_sp, 0);  { save Self }
            EmitCallProc(ctorP);
            rv32_lw(reg_a0, reg_sp, 0); rv32_addi(reg_sp, reg_sp, 4);   { Self }
          end
          else
          begin
            { Over eight words this refused outright. The direct path's answer
              is right here too: reorder the tail into psABI order, load a0..a7
              from their (high) slots, and keep the WHOLE block live across the
              call, since words 8+ ARE the callee's incoming stack arguments.
              Self stays word 0 at the top of the block -- the reorder only
              touches the tail -- so it is reloaded from there afterwards and
              the block is dropped once, with no separate save.
              bug-a-arm32-refuses-a-constructor-with-more-than-four-parameter-words }
            EmitStackTailToPsABIOrderRISCV32(nArgs);
            for i := 0 to 7 do
              rv32_lw(reg_a0 + i, reg_sp, (nArgs - 1 - i) * 4);
            EmitCallProc(ctorP);
            rv32_lw(reg_a0, reg_sp, (nArgs - 1) * 4);            { Self }
            rv32_addi(reg_sp, reg_sp, nArgs * 4);
          end;
          Exit;
        end;
        if procIdx = -Ord(tkFreeMem) then
        begin
          argNode := IRB[node];               { pointer arg }
          IREmitNodeRISCV32(IRA[argNode]);    { p -> a0 }
          EmitHeapFreeLockedRISCV32;
          Exit;
        end;
        if procIdx = -102 then
        begin
          { SetLength(arr, n) -> PXXDynSetLen(slotAddr, n, desc). SetLength on a
            managed AnsiString -> PXXStrSetLen(slotAddr, n). }
          argNode := IRB[node];               { arg1 = array/string lvalue }
          valNode := IRB[argNode];            { arg2 = new length }
          left := IRA[argNode];
          if (IRKind[left] = IR_LOAD_SYM) and
             (Syms[IRA[left]].TypeKind = tyAnsiString) then
          begin
            si := IRA[left];
            if (Syms[si].Kind = skParam) and Syms[si].IsRef then
            begin
              EmitFrameAddrRISCV32(reg_a0, Syms[si].Offset);
              rv32_lw(reg_a0, reg_a0, 0);      { a0 = caller slot addr }
            end
            else
              EmitSlotAddrRISCV32(reg_a0, si); { a0 = slot address }
            rv32_addi(reg_sp, reg_sp, -4); rv32_sw(reg_a0, reg_sp, 0);  { push slot }
            IREmitNodeRISCV32(IRA[valNode]);   { a0 = n }
            rv32_addi(reg_a1, reg_a0, 0);      { a1 = n }
            rv32_lw(reg_a0, reg_sp, 0); rv32_addi(reg_sp, reg_sp, 4);   { pop slot -> a0 }
            procIdx := FindProc('PXXStrSetLen');
            if procIdx < 0 then Error('compiler error: PXXStrSetLen not found');
            EmitCallProc(procIdx);
            Exit;
          end;
          if IRKind[left] <> IR_LEA then
            Error('target riscv32: SetLength expects an array variable');
          si := IRA[left];
          if not (Syms[si].IsArray and (Syms[si].ArrLen = -1)) then
            Error('target riscv32: SetLength only supports dynamic arrays yet');
          if (Syms[si].Kind = skParam) and Syms[si].IsRef then
          begin
            { var-array param: the frame slot holds the CALLER's slot address }
            EmitSlotAddrRISCV32(reg_a0, si);
            rv32_lw(reg_a0, reg_a0, 0);
          end
          else
            EmitSlotAddrRISCV32(reg_a0, si);  { a0 = slot address (not the handle) }
          rv32_addi(reg_sp, reg_sp, -4); rv32_sw(reg_a0, reg_sp, 0);  { push slot }
          IREmitNodeRISCV32(IRA[valNode]);    { a0 = n }
          rv32_addi(reg_a1, reg_a0, 0);       { a1 = n }
          rv32_lw(reg_a0, reg_sp, 0); rv32_addi(reg_sp, reg_sp, 4);   { pop slot -> a0 }
          EmitLoadDataRefRISCV32(reg_a2, GetOrAllocSymRTTI(si));      { a2 = desc }
          procIdx := FindProc('PXXDynSetLen');
          if procIdx < 0 then Error('compiler error: PXXDynSetLen not found');
          EmitCallProc(procIdx);
          Exit;
        end;
        if procIdx = -101 then
        begin
          { SetLength(s, n) on a FROZEN inline string: store n into the
            length prefix at [buffer+0], at the string's OWN prefix width.
            Mirrors the x86-64 / aarch64 / arm32 arms; it was simply never
            written here, so `SetLength(s, 3)` on a `string[10]` reached the
            generic builtin refusal at the bottom of this dispatch and came out
            as "standard builtin calls not supported in bare-metal stage 1
            (builtin id 101)" -- a message about bare metal for a construct that
            has nothing to do with bare metal, on a hosted target, which is why
            it read as a platform limit rather than a missing arm.

            -102 (dynamic array / managed AnsiString) has always been here; only
            the frozen sibling was absent. Pos and Copy on the same type both
            compiled, which is what said "one missing arm" rather than "no
            frozen support".

            The width comes from the SYMBOL, so the byte-prefix mode gets `sb`
            and the wide mode `sw` + a zero high word -- EmitStoreStrLenRISCV32
            owns that choice, and asking it here is what keeps this arm correct
            under both modes without knowing which is on.
            bug-a-setlength-on-a-frozen-string-is-unsupported-on-riscv32 }
          argNode := IRB[node];
          valNode := IRB[argNode];
          left := IRA[argNode];
          { THE LEA REQUIREMENT IS GONE, and this arm needed the least for it:
            it already took the buffer address by EMITTING the node, and used
            the symbol for one thing only -- the prefix WIDTH. A field, an array
            element and a `p^` deref are address nodes whose value is the
            buffer, so they were always emittable here; only the width had no
            source, and IRFrozenKindOfAddr is it. The LEA case still reads the
            symbol so its behaviour is byte-identical.
            bug-a-setlength-is-refused-for-any-frozen-string-that-is-not-a-plain-symbol }
          if (not IRLeaOfFrozenVar(left)) and
             not IRNodeIsFrozenStrAddr(left) then
            Error('target riscv32: SetLength expects a string variable');
          IREmitNodeRISCV32(left);                                    { a0 = buffer addr }
          rv32_addi(reg_sp, reg_sp, -4); rv32_sw(reg_a0, reg_sp, 0);  { push buffer }
          IREmitNodeRISCV32(IRA[valNode]);                            { a0 = new length }
          rv32_lw(reg_a1, reg_sp, 0); rv32_addi(reg_sp, reg_sp, 4);   { pop -> a1 }
          if IRLeaOfFrozenVar(left) then
            EmitStoreStrLenRISCV32(reg_a0, reg_a1, Syms[IRA[left]].TypeKind)
          else
            EmitStoreStrLenRISCV32(reg_a0, reg_a1, IRFrozenKindOfAddr(left));
          Exit;
        end;
        if procIdx = -Ord(tkLength) then
        begin
          argNode := IRB[node];
          valNode := IRA[argNode];
          { A FROZEN inline string keeps its length in the buffer's own prefix ([buf+0]),
            not in a heap header at [handle-8]. Reading it the managed way gave whatever
            sat 8 bytes before the buffer — in practice 0, so Length(f) was always 0.

            The frozen operand does not arrive tagged: `f` lowers to an IR_LEA of its
            symbol (the buffer ADDRESS), and `pf^` to a bare pointer load whose value IS
            the buffer. Same predicate aarch64 uses. }
          if TypeIsFrozenString(IntToTypeKind(IRTk[valNode])) or
             ((IRKind[valNode] = IR_LEA) and
              TypeIsFrozenString(Syms[IRA[valNode]].TypeKind) and
              not Syms[IRA[valNode]].IsArray) or
             (((IRKind[valNode] = IR_LOAD_SYM) or (IRKind[valNode] = IR_LOAD_MEM)) and
              (IntToTypeKind(IRTk[valNode]) = tyPointer)) then
          begin
            IREmitNodeRISCV32(valNode);       { a0 = frozen buffer addr }
            { IRFrozenKindOfAddr and NOT IRStrTkOf: this arm deliberately
              accepts a POINTER-typed node (the `ps^` / `rec.pf^` deref shape in
              the guard above), and IRStrTkOf answers about the node's own kind
              FIRST -- for a tyPointer LEA it returns tyPointer and never
              consults the symbol, so the width comes back 8. That was the last
              bug on aarch64 under the flag: Length answered 0x6F6C6C654805,
              the length byte followed by the characters of 'hello'. The
              address walker reads the SYMBOL, which is the only thing that
              knows the width here. }
            EmitLoadStrLenRISCV32(reg_a0, reg_a0, IRFrozenKindOfAddr(valNode));
            Exit;
          end;
          { Length(arr) / Length(managed): a0 = handle; count at [handle-8], nil -> 0. }
          IREmitNodeRISCV32(IRA[argNode]);    { a0 = handle (or 0) }
          { A record/class FIELD or array ELEMENT holding a managed handle
            yields the SLOT ADDRESS, not the handle — deref once first, else
            the count read [slotaddr-8] garbage (Length(rec.dynfield) was 0 or
            wild on riscv32; aarch64 has the same step). Also a by-ref managed
            string param (forwarded caller slot). }
          if (IRKind[valNode] = IR_INDEX) or (IRKind[valNode] = IR_FIELD) or
             ((IRKind[valNode] = IR_LEA) and (Syms[IRA[valNode]].Kind = skParam) and
              Syms[IRA[valNode]].IsRef and (Syms[IRA[valNode]].TypeKind = tyAnsiString) and
              not Syms[IRA[valNode]].IsArray) then
            rv32_lw(reg_a0, reg_a0, 0);
          rv32_beq(reg_a0, reg_zero, 8);      { if nil, skip the load (result 0) }
          rv32_lw(reg_a0, reg_a0, -8);
          Exit;
        end;
        if procIdx = -100 then
        begin
          { LoadFile(path, dst): read the whole file named by `path` into the
            managed-string `dst` through the portable PXXStrLoadFile helper,
            then publish the new handle and release dst's old one. Managed dst
            only. The file I/O is entirely in the helper -- what a backend owns
            here is the refcount dance, which is why this is a call and not a
            syscall, and it is the same publish-then-DecRef order IR_STORE_SYM
            uses a thousand lines up rather than a second spelling of it.

            Landed WITH the riscv32/xtensa arms of PXXSysOpenRO/PXXSysLseek/
            PXXSysClose, never before them: those three had arms for four
            targets and none for these two, and their {$else} returns -1, so
            this arm on its own compiles a LoadFile that hands back an empty
            string in place of a diagnostic. }
          argNode := IRB[node];
          left := IRA[argNode];            { arg1 = path }
          valNode := IRB[argNode];
          right := IRA[valNode];           { arg2 = dst }
          if not ((IRKind[right] = IR_LOAD_SYM) and
                  (Syms[IRA[right]].TypeKind = tyAnsiString)) then
            Error('target riscv32: LoadFile expects a managed-string destination');
          si := IRA[right];
          IREmitNodeRISCV32(left);         { a0 = path handle (nul-terminated) }
          procIdx := FindProc('PXXStrLoadFile');
          if procIdx < 0 then Error('compiler error: PXXStrLoadFile not found');
          EmitCallProc(procIdx);           { a0 = new handle (refcount 1) }
          rv32_addi(reg_sp, reg_sp, -4); rv32_sw(reg_a0, reg_sp, 0);   { push new }
          EmitLoadVarRISCV32(si);          { a0 = dst's OLD handle }
          procIdx := FindProc('PXXStrDecRef');
          if procIdx < 0 then Error('compiler error: PXXStrDecRef not found');
          EmitCallProc(procIdx);
          rv32_lw(reg_a0, reg_sp, 0); rv32_addi(reg_sp, reg_sp, 4);    { pop new }
          EmitStoreVarRISCV32(si);
          Exit;
        end;
        if procIdx < 0 then
        begin
          { Type-pun passthroughs: Ord/Chr/Integer()/LongWord() are identity on
            the value already in a0 (char/int share the register model). }
          if (procIdx = -Ord(tkOrd)) or (procIdx = -Ord(tkChr)) or
             (procIdx = -Ord(tkInteger_T)) or (procIdx = -Ord(tkLongWord_T)) or
             (procIdx = -Ord(tkChar_T)) or (procIdx = -Ord(tkBoolean_T)) or
             (procIdx = -Ord(tkString_T)) then
          begin
            argNode := IRB[node];
            { a result of at most one word keeps only the argument's low word:
              `Chr(Ord('0') + d)` adds in 32 bits instead of 64 }
            if (TypeSlotSize(IntToTypeKind(IRTk[node])) <= 4) and
               (TypeIsMachineInt(IntToTypeKind(IRTk[node])) or
                (IntToTypeKind(IRTk[node]) in [tyChar, tyBoolean, tyBool8, tyWideChar])) then
              EmitLow32RISCV32(IRA[argNode])
            else
              IREmitNodeRISCV32(IRA[argNode]);
            Exit;
          end;
          if (procIdx = -203) or (procIdx = -204) then
          begin
            { Trunc (-203, toward zero) / Round (-204, nearest-even) -> Int64.
              Promote to double and use the 64-bit kernel for BOTH float widths.
              The 32-bit d2i/s2i saturate at 2^31 (breaks a double->u64 cast,
              e.g. sqlite %f); d2i64 returns the Int64 in a0:a1 directly, so no
              sign-extend follows. The double arm was already routed this way --
              the SINGLE arm was not, and Trunc(Single 1.0e15) returned
              2147483647 against the oracle's 999999986991104. There is no
              __pxx_s2i64, so promoting is the fix, as arm32 already does; that
              also collapses the two float arms into one. Found by varying the
              operand width while fixing the same defect on xtensa, which had it
              on both arms. }
            argNode := IRB[node];
            tk := IntToTypeKind(IRTk[IRA[argNode]]);
            if TypeIsFloat(tk) then
            begin
              EmitFloatOperandRISCV32(IRA[argNode], tyDouble);   { a0:a1 = double }
              if procIdx = -204 then sVal := '__pxx_d2i64_rne' else sVal := '__pxx_d2i64';
              procIdx := FindProc(sVal);
              if procIdx < 0 then Error(SoftFloatMissing(sVal));
              EmitCallProc(procIdx);              { a0:a1 = full Int64 result }
              Exit;
            end;
            IREmitNodeRISCV32(IRA[argNode]);       { Trunc/Round of an integer is identity }
            rv32_srai(reg_a1, reg_a0, 31);         { sign-extend to Int64 a0:a1 }
            Exit;
          end;
          if (procIdx = -205) or (procIdx = -206) then
          begin
            { Frac (-205) / Int (-206) -> float (node tk is tyDouble). Promote the
              arg to double, then call the fractional / integer-part kernel. }
            argNode := IRB[node];
            EmitFloatOperandRISCV32(IRA[argNode], tyDouble);   { a0:a1 = double }
            if procIdx = -205 then sVal := '__pxx_dfrac' else sVal := '__pxx_dint';
            procIdx := FindProc(sVal);
            if procIdx < 0 then Error(SoftFloatMissing(sVal));
            EmitCallProc(procIdx);                  { a0:a1 = double result }
            { The kernels always yield a DOUBLE, but this node's type is whatever
              the cast asked for — a C `(float)x` lowers to Int(x) with a tySingle
              result. Without this narrowing the caller read double bits as a
              single: `(float)4294967296LL` was 0 on riscv32 (every other target
              was right). }
            if IntToTypeKind(IRTk[node]) = tySingle then
              EmitFloatConvRISCV32(tyDouble, tySingle);
            Exit;
          end;
          if procIdx = -Ord(tkArgCount) then
          begin
            { ParamCount = argc - 1; initial sp (saved by the entry stub)
              points at argc.

              Under --platform=esp there is no argc: the IDF entry stub saved
              FreeRTOS's task sp and bare saves nothing, so the load below read
              an arbitrary stack word as the count -- a plausible wrong value.
              0, as xtensa has answered there since it had the arm. }
            if TargetPlatform = PLATFORM_ESP then
            begin
              rv32_addi(reg_a0, reg_zero, 0);
              Exit;
            end;
            EmitLoadGlobAddrRISCV32(reg_t1, BSS_INITIAL_RSP);
            rv32_lw(reg_t1, reg_t1, 0);
            rv32_lw(reg_a0, reg_t1, 0);
            rv32_addi(reg_a0, reg_a0, -1);
            Exit;
          end;
          if procIdx = -Ord(tkArgStr) then
          begin
            { ArgStr(index, strVar) — the 2-arg statement form (ParamStr(i)
              expressions desugar to this with a hidden frozen temp). Fetch
              argv[index], then fill the dest: frozen -> PXXCStrToFrozen;
              managed -> PXXStrFromLit + PXXStrPublish. }
            argNode := IRB[node];
            if argNode = -1 then
              Error('target riscv32: ArgStr expects an index');
            IREmitNodeRISCV32(IRA[argNode]);          { a0 = index }
            argNode := IRB[argNode];
            if argNode = -1 then
              Error('target riscv32: ArgStr expects a destination string');
            valNode := IRA[argNode];
            { BOUND THE INDEX AGAINST argc. It used to be scaled and added to the
              argv base with no comparison at all, on the strength of a comment
              saying "Pascal callers pass 0..ParamCount" -- which the language
              does not require and FPC does not assume: ParamStr(3) with no
              arguments is legal and answers ''. Measured before this line
              existed: it read PAST argv's NULL terminator into envp and
              returned 62 characters of an ENVIRONMENT string, or segfaulted
              where that slot was unmapped. x86-64's EmitArgvToString has had
              the compare since its own fix; five backends did not.

              Branch-free, because a mask is shorter than a branch here and the
              index has to be neutralised TWICE: once so the load itself stays
              inside the array (out of range reads argv[0], always mapped), and
              once on the loaded pointer so the caller gets nil.
              PXXCStrToFrozen turns nil into '' and the managed arm below tests
              it, so the whole contract falls out of these four instructions.
              bug-a-argv-to-frozen-string-is-unchecked-on-four-untested-targets }
            if TargetPlatform = PLATFORM_ESP then
              { No argv (see ParamCount): every index is out of range, so nil,
                which the dest arms below turn into ''. Same answer as xtensa. }
              rv32_addi(reg_a0, reg_zero, 0)
            else
            begin
              EmitLoadGlobAddrRISCV32(reg_t1, BSS_INITIAL_RSP);
              rv32_lw(reg_t1, reg_t1, 0);               { initial sp }
              rv32_lw(reg_t2, reg_t1, 0);               { argc }
              rv32_sltu(reg_t2, reg_a0, reg_t2);        { 1 when 0 <= index < argc }
              rv32_sub(reg_t2, reg_zero, reg_t2);       { -1 in range, 0 out }
              rv32_and(reg_a0, reg_a0, reg_t2);         { out of range -> index 0 }
              rv32_slli(reg_a0, reg_a0, 2);
              rv32_addi(reg_t1, reg_t1, 4);             { argv base }
              rv32_add(reg_a0, reg_t1, reg_a0);
              rv32_lw(reg_a0, reg_a0, 0);               { argv[index] }
              rv32_and(reg_a0, reg_a0, reg_t2);         { out of range -> nil }
            end;
            if (IRKind[valNode] = IR_LOAD_SYM) and
               (Syms[IRA[valNode]].TypeKind = tyAnsiString) then
            begin
              { managed dest: handle = FromLit(strlen(src), src); publish.
                A nil src (index out of range) must not enter the strlen loop --
                the first lbu would fault. Masking the loop's own guard is
                enough: with a1 = 0 the beq below is never reached, so skip
                straight past by testing src first. }
              rv32_addi(reg_a1, reg_a0, 0);           { a1 = src }
              rv32_addi(reg_a2, reg_zero, 0);         { len }
              j := CodeLen;                           { patched: skip strlen when src = nil }
              rv32_beq(reg_a1, reg_zero, 0);
              i := CodeLen;                           { strlen loop }
              rv32_add(reg_t0, reg_a1, reg_a2);
              rv32_lbu(reg_t0, reg_t0, 0);
              rv32_beq(reg_t0, reg_zero, 12);
              rv32_addi(reg_a2, reg_a2, 1);
              EmitI32(EncodeRISCVJAL(reg_zero, i - CodeLen));
              Patch32(j, EncodeRISCVBranch(0, reg_a1, reg_zero, CodeLen - j));
              rv32_addi(reg_a0, reg_a2, 0);           { a0 = len (a1 = src) }
              i := FindProc('PXXStrFromLit');
              if i < 0 then Error('compiler error: PXXStrFromLit not found');
              EmitCallProc(i);                        { a0 = handle }
              rv32_addi(reg_a1, reg_a0, 0);           { a1 = handle }
              EmitSlotAddrRISCV32(reg_a0, IRA[valNode]);
              i := FindProc('PXXStrPublish');
              if i < 0 then Error('compiler error: PXXStrPublish not found');
              EmitCallProc(i);
            end
            else
            begin
              { frozen dest: buffer address then byte copy. Emitting the dest
                lvalue may clobber a-regs, so park src on the stack. }
              rv32_addi(reg_sp, reg_sp, -4); rv32_sw(reg_a0, reg_sp, 0);
              IREmitNodeRISCV32(valNode);             { a0 = dest buffer addr }
              rv32_lw(reg_a1, reg_sp, 0); rv32_addi(reg_sp, reg_sp, 4);  { a1 = src }
              i := FindProc('PXXCStrToFrozen');
              if i < 0 then Error('compiler error: PXXCStrToFrozen not found');
              EmitCallProc(i);
            end;
            Exit;
          end;
          if procIdx = -210 then
          begin
            { bare `Eof` (stdin) -> PXXStdinEof: Boolean (portable builtin,
              shares the peek byte with PXXReadLine). Hosted only. }
            procIdx := FindProc('PXXStdinEof');
            if procIdx < 0 then Error('compiler error: PXXStdinEof not found');
            EmitCallProc(procIdx);
            Exit;
          end;
          if procIdx = -SPECIAL_IN then
          begin
            { `x in [items]` where EVERY item is constant. The second shape `in`
              arrives in: a set literal containing any RUNTIME element routes
              through ParseSetLiteralAST and becomes an ordinary AN_BINOP tkIn,
              while an all-constant literal never becomes a set at all — the
              parser emits an AN_CALL with -SPECIAL_IN and the backend compares
              inline. ir_codegen.inc, aarch64, arm32 and i386 carried this arm;
              riscv32 and xtensa did not, and both were found in the same pass
              rather than one being left for the next lane
              (devdocs/dev/normalise-dont-special-case.md — grep for the sibling
              BEFORE closing the first arm, which includes the sibling BACKEND).

              arm32's model accumulates with conditional execution and xtensa's
              has to branch, but riscv has `slt`, so this arm is branchless: no
              labels, no forward patching, one straight run of ALU ops. Same
              rule, each backend's own idiom — which is what normalising a
              construct across targets is supposed to look like. }
            argNode := IRB[node];             { arg1 = the test value (IR_ARG) }
            IREmitNodeRISCV32(IRA[argNode]);  { a0 = test value (a0:a1 if 64-bit) }
            { A 64-bit element against 32-bit constants -- see the i386 and arm32
              arms. A value that does not FIT in a signed 32-bit int cannot equal
              any of them, so compute that flag once and AND it into the result.
              Parked on the stack because a2..a5 are all live in the item loop. }
            if Is64BitRISCV32(IntToTypeKind(IRTk[IRA[argNode]])) then
            begin
              rv32_srai(reg_a4, reg_a0, 31);    { a4 = sign-extension of lo }
              rv32_xor(reg_a4, reg_a4, reg_a1); { 0 iff it matches the high word }
              rv32_sltiu(reg_a4, reg_a4, 1);    { a4 = representable }
              rv32_addi(reg_sp, reg_sp, -4);
              rv32_sw(reg_a4, reg_sp, 0);
            end;
            rv32_addi(reg_a2, reg_a0, 0);     { a2 = x }
            rv32_addi(reg_a3, reg_zero, 0);   { a3 = membership accumulator }
            argNode := IRB[argNode];          { first set item }
            while argNode <> -1 do
            begin
              itemNode := IRA[argNode];
              if IRKind[itemNode] = IR_BLOCK then
              begin
                { [lo..hi]  ->  (x >= lo) and (x <= hi) }
                lo := Integer(IRIVal[IRA[itemNode]]);
                hi := Integer(IRIVal[IRB[itemNode]]);
                EmitLoadImmRISCV32(reg_a4, lo);
                rv32_slt(reg_a4, reg_a2, reg_a4);   { a4 = x < lo }
                rv32_xori(reg_a4, reg_a4, 1);       { a4 = x >= lo }
                EmitLoadImmRISCV32(reg_a5, hi);
                rv32_slt(reg_a5, reg_a5, reg_a2);   { a5 = hi < x }
                rv32_xori(reg_a5, reg_a5, 1);       { a5 = x <= hi }
                rv32_and(reg_a4, reg_a4, reg_a5);
              end
              else
              begin
                if IRKind[itemNode] <> IR_CONST_INT then
                  Error('target riscv32: `in [..]` reached the constant-only path '
                        + 'with a non-constant element; a runtime element must '
                        + 'lower to a set binop (ParseSetMembershipAST)');
                lo := Integer(IRIVal[itemNode]);
                EmitLoadImmRISCV32(reg_a4, lo);
                rv32_xor(reg_a4, reg_a2, reg_a4);   { 0 iff equal }
                rv32_sltiu(reg_a4, reg_a4, 1);      { a4 = x = v }
              end;
              rv32_or(reg_a3, reg_a3, reg_a4);
              argNode := IRB[argNode];
            end;
            rv32_addi(reg_a0, reg_a3, 0);     { a0 = result }
            if Is64BitRISCV32(IntToTypeKind(IRTk[IRA[IRB[node]]])) then
            begin
              rv32_lw(reg_a4, reg_sp, 0);
              rv32_addi(reg_sp, reg_sp, 4);
              rv32_and(reg_a0, reg_a0, reg_a4);
            end;
            Exit;
          end;
          { The SysOpen/SysRead/SysWrite/SysClose/SysFchmod family. rv32 linux is
            the asm-generic table: read=63, write=64, close=57, fchmod=52,
            openat=56. There is NO plain open in that table, so SysOpen lowers
            to openat(AT_FDCWD, path, flags, 0) -- which is also the shape the
            xtensa twin uses, so the two backends landed in this pass share one
            spelling rather than two.

            mode is 0 because the public builtin takes no mode argument; the
            family's own test creates with mode 0 and then chmods through
            SysFchmod, which is why SysFchmod is in the family at all.

            This backend has no bare-metal/hosted split on this path: unlike
            xtensa's IR_SYSCALL there is no PLATFORM_ESP arm here to mirror. }
          if (procIdx = -Ord(tkSysOpen)) or (procIdx = -Ord(tkSysRead)) or
             (procIdx = -Ord(tkSyswrite)) or (procIdx = -Ord(tkSysClose)) or
             (procIdx = -Ord(tkSysFchmod)) then
          begin
            if procIdx = -Ord(tkSysOpen) then
              EmitSysBuiltinRISCV32(node, 56, 2, 1, True, True)   { openat(AT_FDCWD,path,flags,0) }
            else if procIdx = -Ord(tkSysRead) then
              EmitSysBuiltinRISCV32(node, 63, 3, 0, False, False)  { read(fd,buf,count) }
            else if procIdx = -Ord(tkSyswrite) then
              EmitSysBuiltinRISCV32(node, 64, 3, 0, False, False)  { write(fd,buf,count) }
            else if procIdx = -Ord(tkSysClose) then
              EmitSysBuiltinRISCV32(node, 57, 1, 0, False, False)  { close(fd) }
            else
              EmitSysBuiltinRISCV32(node, 52, 2, 0, False, False); { fchmod(fd,mode) }
            Exit;
          end;
          begin
            ErrorIdent := 'builtin id ' + MangleSuffix(-procIdx);
            Error('target riscv32: standard builtin calls not supported in bare-metal stage 1');
          end;
        end;

        { Word-based argument passing (matches the callee spill in pasparser_*.inc):
          each scalar arg is one word, a by-value Int64/UInt64 is two (lo then
          hi). nArgs counts WORDS here; word k is pushed in index order so it
          lands at [sp + (nWords-1-k)*4], then loads into a[k] (<=8 words).
          Past eight words EmitStackTailToPsABIOrderRISCV32 puts the tail into
          psABI order before the call. }
        { Aggregate (record) result: push the caller's hidden destination first
          (deepest), so it survives arg evaluation; loaded into t1 just before the
          call. riscv has no dedicated indirect-result register, so t1 (a
          caller-saved temp) carries it; the callee prologue reads t1 first. }
        if Rv32CallHasHiddenDest(procIdx) then
        begin
          IREmitNodeRISCV32(IRC[node]);                  { a0 = hidden dest addr }
          rv32_addi(reg_sp, reg_sp, -4); rv32_sw(reg_a0, reg_sp, 0);
        end;
        argNode := IRB[node];
        spAlign := (procIdx >= 0) and ProcExternal[procIdx] and Rv32TailWantsAlignedSp(procIdx, 0, argNode);
        nArgs := 0;     { word count }
        i := 0;         { argument index }
        lastArgWords := 0;
        leafArg := -1;
        leafStop := -1;
        if Rv32LdRetPending then
        begin
          { the long double result area sits at sp (the entry reserved it) }
          Rv32LdRetPending := False;
          rv32_addi(reg_a0, reg_sp, 0);
          rv32_addi(reg_sp, reg_sp, -4); rv32_sw(reg_a0, reg_sp, 0);
          nArgs := 1;
          lastArgWords := 1;
        end;
        if C32RecRet(procIdx) < 0 then
        begin
          { a C struct result: the destination is argument word 0 as well }
          rv32_lw(reg_a0, reg_sp, 0);
          rv32_addi(reg_sp, reg_sp, -4); rv32_sw(reg_a0, reg_sp, 0);
          nArgs := 1;
          lastArgWords := 1;
        end;
        while argNode <> -1 do
        begin
          { the rest of the list is constants and off(s0) locals: they cannot
            change anything, so they wait and load directly into their a-registers }
          leafN := Rv32TrailingLeafArgs(procIdx, i, argNode);
          if (leafN > 0) and (nArgs + leafN <= 8) then
          begin
            leafArg := argNode;
            leafI := i;
            Break;
          end;
          { leaves followed by one last word that only loads and computes
            (`F(n, p^.len)`): that one first, into its register, then the
            leaves -- no push and pop of each leaf around it }
          leafN := 0;
          j := argNode;
          while (j <> -1) and Rv32LeafArgOk(procIdx, i + leafN, j) do
          begin
            Inc(leafN);
            j := IRB[j];
          end;
          if (leafN > 0) and (nArgs + leafN + 1 <= 8) and
             Rv32PureLastWordArg(procIdx, i + leafN, j) then
          begin
            IREmitNodeRISCV32(IRA[j]);
            rv32_addi(reg_a0 + nArgs + leafN, reg_a0, 0);
            leafArg := argNode;
            leafI := i;
            leafStop := j;
            Break;
          end;
          lastArgWords := nArgs;
          if Rv32PushCRecArg(procIdx, i, argNode, nArgs) then
          else if (procIdx >= 0) and
             (i < Procs[procIdx].ParamCount) and
             IsFloatRISCV32(Procs[procIdx].Params[i].TypeKind) and
             (Procs[procIdx].Params[i].TypeKind <> tyExtended) and
             (not Procs[procIdx].Params[i].IsRef) and
             (not Procs[procIdx].Params[i].IsArray) then
          begin
            { Float param: coerce the arg to the param's float width, then push
              one word (single) or two words lo:hi (double).
              EXTERNAL callees take this path too. They used to be excluded, so
              a `double` parameter of a C function got ONE word and the callee
              read whatever was left in the next register — see the Int64 case
              below for the incident that found it. ILP32 passes a 2x XLEN
              scalar in consecutive argument registers (the even-pair rule is a
              STACK rule, not a register one), which is exactly this layout. }
            EmitFloatOperandRISCV32(IRA[argNode], Procs[procIdx].Params[i].TypeKind);
            if Procs[procIdx].Params[i].TypeKind = tyDouble then
            begin
              Rv32PadStackPair(nArgs);
              rv32_addi(reg_sp, reg_sp, -4); rv32_sw(reg_a0, reg_sp, 0);  { lo }
              rv32_addi(reg_sp, reg_sp, -4); rv32_sw(reg_a1, reg_sp, 0);  { hi }
              Inc(nArgs, 2);
            end
            else
            begin
              rv32_addi(reg_sp, reg_sp, -4); rv32_sw(reg_a0, reg_sp, 0);
              Inc(nArgs, 1);
            end;
          end
          else if (procIdx >= 0) and (not ProcExternal[procIdx]) and
             (i < Procs[procIdx].ParamCount) and
             (Procs[procIdx].Params[i].TypeKind = tySet) and
             (not Procs[procIdx].Params[i].IsRef) and
             (not Procs[procIdx].Params[i].IsArray) then
          begin
            { Set by-value param: the arg value is the 32-byte set's ADDRESS —
              push all 8 words inline (mirrors i386) so the callee spill can
              rebuild the full set in its 32-byte param slot. One address word
              would leave the callee reading its own slot as set bytes. }
            IREmitNodeRISCV32(IRA[argNode]);        { a0 = set address }
            for j := 0 to 7 do
            begin
              rv32_lw(reg_t1, reg_a0, j * 4);
              rv32_addi(reg_sp, reg_sp, -4); rv32_sw(reg_t1, reg_sp, 0);
            end;
            Inc(nArgs, 8);
          end
          else if (procIdx >= 0) and
             (i < Procs[procIdx].ParamCount) and
             ((Procs[procIdx].Params[i].TypeKind = tyInt64) or
              (Procs[procIdx].Params[i].TypeKind = tyUInt64)) and
             (not Procs[procIdx].Params[i].IsRef) and
             (not Procs[procIdx].Params[i].IsArray) then
          begin
            { EXTERNAL callees included — excluding them meant a 64-bit
              parameter of a C function received only its LOW word while the
              high word register kept whatever the last call left there. Found
              via esp_timer_start_periodic(handle, 100000): the SDK computed an
              alarm 145000 years out and the callback never fired, and the
              outcome flipped with unrelated code because that decided the stale
              register's value (bug-esp-timer-callback-never-dispatched). }
            EmitNode64RISCV32(IRA[argNode]);        { a0=lo, a1=hi }
            Rv32PadStackPair(nArgs);
            rv32_addi(reg_sp, reg_sp, -4); rv32_sw(reg_a0, reg_sp, 0);  { lo, word nArgs }
            rv32_addi(reg_sp, reg_sp, -4); rv32_sw(reg_a1, reg_sp, 0);  { hi, word nArgs+1 }
            Inc(nArgs, 2);
          end
          else if (procIdx >= 0) and (not ProcExternal[procIdx]) and
             (i < Procs[procIdx].ParamCount) and (i < MAX_PROC_PARAMS) and
             (Procs[procIdx].Params[i].TypeKind = tyRecord) and
             (not Procs[procIdx].Params[i].IsRef) and
             (not Procs[procIdx].Params[i].IsArray) and
             (RecSize(ProcParamRecId[procIdx * MAX_PROC_PARAMS + i]) > 4) and
             (RecSize(ProcParamRecId[procIdx * MAX_PROC_PARAMS + i]) <= 8) then
          begin
            { By-value record over 4 bytes (up to 8): pass both words, mirroring
              Int64 above (IR_LOAD_SYM is widened to yield a0:a1 for a 5-8 byte
              record). Fell to the generic 1-word case before, silently
              truncating the record to its first word — an 8-byte TBigInt-style
              managed record lost its dynarray handle and the callee crashed
              (bug-riscv32-byval-record-param-one-word). Mirrors arm32 v137. }
            IREmitNodeRISCV32(IRA[argNode]);        { a0=lo, a1=hi }
            rv32_addi(reg_sp, reg_sp, -4); rv32_sw(reg_a0, reg_sp, 0);  { lo, word nArgs }
            rv32_addi(reg_sp, reg_sp, -4); rv32_sw(reg_a1, reg_sp, 0);  { hi, word nArgs+1 }
            Inc(nArgs, 2);
          end
          else if (procIdx >= 0) and (i >= Procs[procIdx].ParamCount) and
             ((IRArgRecId[IRA[argNode]] > REC_NONE) or
              Is64BitRISCV32(IntToTypeKind(IRTk[IRA[argNode]]))) then
          begin
            { VARIADIC TAIL, for the two shapes whose slot is not one plain word.
              It asks ABIRV32VaArgDesc rather than deciding anything itself,
              because cparser's __builtin_va_arg asks the SAME oracle to decide
              what the slot HOLDS. Two halves that answer separately drift, and
              a caller and a callee that disagree about a slot's contents do not
              produce a wrong value -- they dereference an integer. That is the
              aarch64 third of this ticket restated on a second target.

              EVEN-WORD ALIGNMENT, which pxx applied nowhere on riscv32. An
              8-byte-aligned slot starts on an even register (a0 is even), so
              clang puts `v(1, 2.5, 77)`'s double in a2:a3 and the 77 in a4 --
              pxx packed it into a1:a2 and put 77 in a3. It is wrong for a
              double and an int64 exactly as much as for a record, so this arm
              no longer decides alignment from whether the argument is 64-bit.
              A padding word enters the pushed sequence; words 8+ spill to the
              stack in that same sequence, so one rule covers both.

              A RECORD THAT FITS IN 2 x XLEN TRAVELS BY VALUE. Larger, it stays
              a pointer to the caller's copy -- which is what riscv32 actually
              wants, so three of the four shapes were already right and only the
              small one was broken. The table is in ABIRV32VaArgDesc.

              The `not ProcExternal` gate this arm used to carry is gone. It
              made the calling convention depend on whether the linker resolved
              the callee, and an EXTERNAL variadic callee is exactly the case
              this ticket is about -- a pxx-to-pxx call is self-consistent
              whatever it does. Its effect was that a double handed to an
              external variadic function was passed as ONE word.
              bug-a-c-the-variadic-struct-abi-is-still-a-pointer-on-aarch64-arm32-and-riscv32 }
            vaRecRV := IRArgRecId[IRA[argNode]];
            ABIRV32VaArgDesc(vaRecRV, 8, vaBytes, vaAlign, vaByVal);
            if (vaAlign > 4) and ((nArgs and 1) <> 0) then
            begin
              rv32_addi(reg_sp, reg_sp, -4); rv32_sw(reg_zero, reg_sp, 0);
              Inc(nArgs, 1);
            end;
            if (vaRecRV > REC_NONE) and vaByVal then
            begin
              { The aggregate's OWN bytes, ceil(size/4) words. IRLowerCallArg
                already made the private temp, so a0 is its address. Word 0 is
                pushed first and lands at the HIGHEST address, which is where
                the a-register load below reads the lowest-numbered register
                from -- the same low-word-first order the int64 push uses. }
              IREmitNodeRISCV32(IRA[argNode]);        { a0 = record address }
              vaWords := (vaBytes + 3) div 4;
              for vaK := 0 to vaWords - 1 do
              begin
                rv32_lw(reg_t1, reg_a0, vaK * 4);
                rv32_addi(reg_sp, reg_sp, -4); rv32_sw(reg_t1, reg_sp, 0);
              end;
              Inc(nArgs, vaWords);
            end
            else if vaRecRV > REC_NONE then
            begin
              { Over 2 x XLEN: one word holding the POINTER to the caller's copy.
                Unchanged behaviour, written out here rather than left to the
                generic arm so the alignment decision above is made once for
                every tail argument instead of in two places. }
              IREmitNodeRISCV32(IRA[argNode]);
              rv32_addi(reg_sp, reg_sp, -4); rv32_sw(reg_a0, reg_sp, 0);
              Inc(nArgs, 1);
            end
            else
            begin
              { 64-bit scalar (int64/uint64/double): two words lo:hi, matching
                the callee reg-save and __pxx_va_arg_cross32's 8-byte step.
                Without this the high word was dropped and every later variadic
                arg shifted by one word. }
              EmitNode64RISCV32(IRA[argNode]);        { a0=lo, a1=hi }
              rv32_addi(reg_sp, reg_sp, -4); rv32_sw(reg_a0, reg_sp, 0);
              rv32_addi(reg_sp, reg_sp, -4); rv32_sw(reg_a1, reg_sp, 0);
              Inc(nArgs, 2);
            end;
          end
          else
          begin
            { A frozen buffer (or a char) handed to a MANAGED string parameter has to be
              materialised into a real heap handle first — otherwise the callee takes the
              buffer address for a handle and reads its "length" from the 8 bytes before
              it. Args already converted by IRLowerCallArg are tagged tyAnsiString, so
              they do not match here and cannot double-convert. Mirrors aarch64. }
            if (procIdx >= 0) and (nArgs < Procs[procIdx].ParamCount) and
               (Procs[procIdx].Params[nArgs].TypeKind = tyAnsiString) and
               (not Procs[procIdx].Params[nArgs].IsRef) and
               ((IntToTypeKind(IRTk[argNode]) = tyChar) or
                TypeIsFrozenString(IntToTypeKind(IRTk[argNode]))) then
              EmitAnsiStringFromNodeRISCV32(IRA[argNode])
            else
              IREmitNodeRISCV32(IRA[argNode]);
            { External C call: a Pascal string literal is stored as an 8-byte
              length prefix + NUL-terminated chars; pass the char data so the
              callee sees a const char*. }
            { ...and only while the VALUE is still the literal. The C frontend
              lowers a literal to const_str+prefix itself (a char*, tk pointer)
              but the IR_ARG wrapper keeps tyString, so keying on the wrapper
              alone skipped the prefix TWICE: esp_rom_printf("ROM %d %d\n")
              received "d\n". }
            if ProcExternal[procIdx] and TypeIsFrozenString(IntToTypeKind(IRTk[argNode])) and
               TypeIsFrozenString(IntToTypeKind(IRTk[IRA[argNode]])) then
              { IRA[argNode], not argNode -- an IR_ARG node is tagged tyString
                generically, so IRStrTkOf(argNode) always answers the 8-byte
                default and the char pointer handed to the C callee pointed
                seven bytes past the first character. The sibling of the i386
                call-argument fix; xtensa already had it right.
                bug-a-i386-copy-and-pos-segfault-under-the-byte-prefix-mode }
              EmitLeaStrDataRISCV32(reg_a0, reg_a0, IRStrTkOf(IRA[argNode]));
            rv32_addi(reg_sp, reg_sp, -4);
            rv32_sw(reg_a0, reg_sp, 0);
            Inc(nArgs, 1);
          end;
          Inc(i);
          argNode := IRB[argNode];
        end;

        if nArgs > 8 then
        begin
          { Words 8+ pass on the stack in psABI order -- word 8 at the call's
            [sp+0], counting up (EmitStackTailToPsABIOrderRISCV32). The WHOLE
            pushed block stays live across the call; a0..a7 load from their
            (high) slots and everything is freed after return. The eight
            register words sitting above the overflow tail are the caller's
            business and are not read by the callee, so leaving them there
            costs stack, not correctness. }
          EmitStackTailToPsABIOrderRISCV32(nArgs);
          for i := 0 to 7 do
            rv32_lw(reg_a0 + i, reg_sp, (nArgs - 1 - i) * 4);
          if Rv32CallHasHiddenDest(procIdx) then
          begin
            rv32_lw(reg_t1, reg_sp, nArgs * 4);        { hidden dest (deepest) }
            spArea := 0;
            if spAlign then spArea := Rv32AlignedSpEnter(nArgs - 8);
            EmitCallProc(procIdx);
            Rv32AlignedSpLeave(spArea);
            if C32RecRet(procIdx) <> 0 then
            begin
              rv32_lw(reg_t1, reg_sp, nArgs * 4);
              Rv32CRetFinish(procIdx);
            end;
            rv32_addi(reg_sp, reg_sp, (nArgs + 1) * 4);
          end
          else
          begin
            spArea := 0;
            if spAlign then spArea := Rv32AlignedSpEnter(nArgs - 8);
            EmitCallProc(procIdx);
            Rv32AlignedSpLeave(spArea);
            rv32_addi(reg_sp, reg_sp, nArgs * 4);
          end;
          Exit;
        end;

        { The LAST argument's words are still in a0(:a1) when its push ends,
          so when the push is the final thing emitted it is retracted and the
          value moved to its argument register; only the earlier words are
          reloaded from the stack. }
        keptWords := nArgs;
        if Rv32RetractArgPushes(nArgs - lastArgWords) then
        begin
          keptWords := lastArgWords;
          for i := nArgs - 1 downto keptWords do
            if reg_a0 + i <> reg_a0 + (i - keptWords) then
              rv32_addi(reg_a0 + i, reg_a0 + (i - keptWords), 0);
        end;
        for i := 0 to keptWords - 1 do
          rv32_lw(reg_a0 + i, reg_sp, (keptWords - 1 - i) * 4);

        if Rv32CallHasHiddenDest(procIdx) and (C32RecRet(procIdx) = 0) then
        begin
          rv32_lw(reg_t1, reg_sp, keptWords * 4);          { hidden dest (pushed deepest) }
          rv32_addi(reg_sp, reg_sp, (keptWords + 1) * 4);  { free args + hidden dest }
        end
        else if keptWords > 0 then
          rv32_addi(reg_sp, reg_sp, keptWords * 4);

        argNode := leafArg;
        j := nArgs;
        while (argNode <> -1) and (argNode <> leafStop) do
        begin
          Rv32EmitLeafArg(reg_a0 + j, IRA[argNode]);
          Inc(j);
          argNode := IRB[argNode];
        end;

        spArea := 0;
        if spAlign then spArea := Rv32AlignedSpEnter(0);
        EmitCallProc(procIdx);
        Rv32AlignedSpLeave(spArea);
        if C32RecRet(procIdx) <> 0 then
        begin
          rv32_lw(reg_t1, reg_sp, 0);                      { the destination stayed below the arguments }
          rv32_addi(reg_sp, reg_sp, 4);
          Rv32CRetFinish(procIdx);
        end;
      end;

    IR_RTTI_REG:
      { a0 = the RTTI-registry address, through the -100 data-ref sentinel the
        linker fills in. Mirrors aarch64 and xtensa; x86-64 emits the same
        sentinel by hand.

        Two lines, and without them `lib/rtl/typinfo.pas` ITSELF would not
        compile — so any riscv32 program that so much as USES typinfo, directly
        or through streaming, LFM or `class of`, died at
        "unsupported node in IR codegen: rtti_reg" before reaching its own code.
        bug-a-rtti-reg-and-resources-are-missing-on-riscv32 }
      EmitLoadDataRefRISCV32(reg_a0, -100);

    IR_RESOURCES:
      { a0 = the resource-table address (-101 sentinel). Same arm, same gap. }
      EmitLoadDataRefRISCV32(reg_a0, -101);

    IR_SYSCALL:
      begin
        { Raw linux syscall (hosted qemu-user): args (nr, a0..a5) pushed, then
          popped into a7 (number) and a0..a5. 32-bit result in a0,
          sign-extended into a0:a1 (Int64 result; negative = -errno).

          Under --platform=esp there is no kernel, and an `ecall` there is not
          -ENOSYS, it is a Guru Meditation ("Environment call from M-mode").
          xtensa has answered -ENOSYS (-38, PAL_ERR_UNSUPPORTED) on that profile
          since cf72dd641 -- see its IR_SYSCALL arm for the reasoning -- and this
          backend never got the arm: measured 2026-09-19, every NilPy program on
          an ESP32-C3 under IDF rebooted forever in PXXEntropy64, which pylib's
          initialization calls to seed `random` and which falls back correctly
          on a failed getrandom. Args are still emitted (side effects), values
          discarded. bug-a-nilpy-on-cross-targets-four-remaining-walls }
        if TargetPlatform = PLATFORM_ESP then
        begin
          argNode := IRA[node];
          while argNode <> -1 do
          begin
            IREmitNodeRISCV32(IRA[argNode]);
            argNode := IRB[argNode];
          end;
          rv32_addi(reg_a0, reg_zero, -38);
          rv32_srai(reg_a1, reg_a0, 31);
          Exit;
        end;
        argNode := IRA[node]; nArgs := 0;
        while argNode <> -1 do
        begin
          IREmitNodeRISCV32(IRA[argNode]);
          rv32_addi(reg_sp, reg_sp, -4); rv32_sw(reg_a0, reg_sp, 0);
          Inc(nArgs);
          argNode := IRB[argNode];
        end;
        rv32_lw(reg_a7, reg_sp, (nArgs - 1) * 4);          { syscall number }
        for i := 1 to nArgs - 1 do
          rv32_lw(reg_a0 + i - 1, reg_sp, (nArgs - 1 - i) * 4);
        rv32_addi(reg_sp, reg_sp, nArgs * 4);
        EmitI32($00000073);                                { ecall }
        rv32_srai(reg_a1, reg_a0, 31);
      end;

    IR_WRITE, IR_WRITELN:
      begin
        if (TargetPlatform = PLATFORM_ESP) and EspBareBoot then
        begin
          { BARE ESP: write/writeln emits nothing. UART output is explicit MMIO
            in user code (test_esp_bare.pas).

            THE IDF PROFILE PRINTS NOW (2026-09-19), through the hosted helper
            path below: builtinheap's PXXSysWrite/PXXSysRead have a PXX_IDF_STDIO
            arm that calls newlib's write/read, which IDF's VFS services on the
            console UART, so the helpers no longer reach a kernel by `ecall`,
            and the one inline syscall below routes through PXXSysWrite on ESP.
            That removes the reason the IDF profile was silenced (the history
            below). What forced it: a Python `print` lowers to IR_WRITE, so a
            NilPy application on an ESP32-C3 ran to completion and printed
            nothing. bug-a-nilpy-on-cross-targets-four-remaining-walls

            ASKED AS `EspBareBoot` UNTIL 2026-09-18, AND THAT WAS THE WRONG
            QUESTION -- the same wrong question ir_codegen.inc:1374 already
            ruled on for the SIGNAL runtime: "TargetPlatform is the axis;
            EspBareBoot is one input to it". For riscv32 the two spellings
            coincide (bare -> ESP, else POSIX), which is exactly why nobody
            noticed; for xtensa they do not, and the xtensa arm has asked
            TargetPlatform all along. So the two backends disagreed on the IDF
            profile and NEITHER arm contains the word "writeln", which is why
            no grep for the feature ever brought the two files together --
            this repo's "the sibling is usually a SPELLING, not a shape".

            What it cost: a riscv32 --platform=esp build EMITTED the hosted
            arm, whose helpers reach the kernel by `ecall`. Measured
            2026-09-18: the IDF object carried 32 ecalls against the bare
            object's 2, and `write` is not an external (nm -u lists only
            calloc and free), so on a chip that traps to IDF's machine-mode
            handler instead of printing. A compile-time warning beats a
            machine-mode trap that is very hard to read on hardware.
            bug-a-writeln-diverges-between-the-two-esp-backends-on-the-idf-profile }
        end
        else if IRKind[node] = IR_WRITELN then
        begin
          procIdx := FindProc('PXXWriteNL');
          if procIdx < 0 then Error('compiler error: PXXWriteNL not found');
          EmitCallProc(procIdx);
        end
        else
        begin
          { Hosted: route every write argument through the portable
            buffer-based builtin helpers (PXXWrite*W in builtinheap.pas) —
            no inline write codegen on this backend.
            See bug-riscv32-hosted-writeln-hello-hangs. }
          valNode := IRA[node];
          j := IRB[node];                    { field width, 0 = none }
          if IRKind[valNode] = IR_CONST_STR then
          begin
            sVal := GetTokenStrFromRaw(IRA[valNode], IRB[valNode]);
            si := InternStr(sVal);
            if (j > 0) and (j > Strs[si].Len) then
            begin
              EmitLoadImmRISCV32(reg_a0, j - Strs[si].Len);
              procIdx := FindProc('PXXWritePad');
              if procIdx < 0 then Error('compiler error: PXXWritePad not found');
              EmitCallProc(procIdx);
            end;
            if Strs[si].Len > 0 then
            begin
              { write(fd, data+8, len) — inline syscall, no helper needed;
                under IDF there is no kernel, so the same three arguments go
                to PXXSysWrite, whose IDF arm calls newlib's write. }
              EmitLoadImmRISCV32(reg_a0, CurWriteFd);
              EmitLoadDataRefRISCV32(reg_a1, Strs[si].Offset + 8);
              EmitLoadImmRISCV32(reg_a2, Strs[si].Len);
              if TargetPlatform = PLATFORM_ESP then
              begin
                procIdx := FindProc('PXXSysWrite');
                if procIdx < 0 then Error('compiler error: PXXSysWrite not found');
                EmitCallProc(procIdx);
              end
              else
              begin
                EmitLoadImmRISCV32(reg_a7, 64);        { __NR_write }
                EmitI32($00000073);                    { ecall }
              end;
            end;
          end
          else
          begin
            tk := IntToTypeKind(IRTk[node]);
            if IRC[node] = -3 then
            begin
              { write(PChar): NUL-terminated C string }
              IREmitNodeRISCV32(valNode);
              procIdx := FindProc('PXXWriteCStr');
              if procIdx < 0 then Error('compiler error: PXXWriteCStr not found');
              EmitCallProc(procIdx);
            end
            else if tk = tyVariant then
            begin
              { The runtime picks the format from the slot's tag, so a variant
                write is one call with the slot ADDRESS — no width form, exactly
                as on arm32/i386.
                bug-a-riscv32-codegen-has-no-variant-support }
              EmitLoadVariantAddrRISCV32(valNode);      { a0 = slot addr }
              procIdx := FindProc(WriteVariantHelperName);
              if procIdx < 0 then Error('compiler error: ' + WriteVariantHelperName + ' not found');
              EmitCallProc(procIdx);
            end
            else if TypeIsFloat(tk) then
            begin
              { a0:a1 = double bits; pass their stack address to the portable
                float writers (which format via write()-free helpers here). }
              EmitFloatOperandRISCV32(valNode, tyDouble);
              rv32_addi(reg_sp, reg_sp, -8);
              rv32_sw(reg_a0, reg_sp, 0);
              rv32_sw(reg_a1, reg_sp, 4);
              rv32_addi(reg_a0, reg_sp, 0);            { a0 = &double }
              i := IRC[node];                          { decimals }
              if i >= 0 then
              begin
                EmitLoadImmRISCV32(reg_a1, i);
                EmitLoadImmRISCV32(reg_a2, j);         { a2 = field width }
                procIdx := FindProc('PXXWriteFloatFixed');
              end
              else if i = -2 then
                procIdx := FindProc('PXXWriteFloatNat')
              else
              begin
                { Sci now takes (fracdigits, expdigits) in the same two argument
                  registers the fixed form uses for (decimals, width). }
                SciFormatFor(j, Ord(tk), scFrac, scExp);
                EmitLoadImmRISCV32(reg_a1, scFrac);
                EmitLoadImmRISCV32(reg_a2, scExp);
                procIdx := FindProc('PXXWriteFloatSci');
              end;
              if procIdx < 0 then Error('compiler error: float writer not found');
              EmitCallProc(procIdx);
              rv32_addi(reg_sp, reg_sp, 8);
            end
            else if tk = tyChar then
            begin
              IREmitNodeRISCV32(valNode);
              EmitLoadImmRISCV32(reg_a1, j);
              procIdx := FindProc('PXXWriteCharW');
              if procIdx < 0 then Error('compiler error: PXXWriteCharW not found');
              EmitCallProc(procIdx);
            end
            else if tk = tyBoolean then
            begin
              IREmitNodeRISCV32(valNode);
              EmitLoadImmRISCV32(reg_a1, j);
              procIdx := FindProc('PXXWriteBoolW');
              if procIdx < 0 then Error('compiler error: PXXWriteBoolW not found');
              EmitCallProc(procIdx);
            end
            else if tk = tyAnsiString then
            begin
              IREmitNodeRISCV32(valNode);              { a0 = handle }
              EmitLoadImmRISCV32(reg_a1, j);
              { An OWNED handle (concat, fresh call result) is released by the
                write, or every print of one leaks a block -- see x86-64 IR_WRITE. }
              if IRNodeOwnsManagedStr(valNode) then
                procIdx := FindProc('PXXWriteStrMWOwned')
              else
                procIdx := FindProc('PXXWriteStrMW');
              if procIdx < 0 then Error('compiler error: PXXWriteStrMW[Owned] not found');
              EmitCallProc(procIdx);
            end
            else if TypeIsFrozenString(tk) then
            begin
              { PXXWriteFrozenW IS SHARED RUNTIME and hardcodes a machine-word
                prefix, so a shortstring needs its one-byte twin. The field
                width's pad is max(0, wid - len), a RUNTIME quantity, which is
                why the helper reads the prefix at all -- and why at width 0 it
                is never called and the hole hid. arm32 found this on aarch64,
                a backend already called complete. }
              IREmitNodeRISCV32(valNode);              { a0 = buffer addr }
              EmitLoadImmRISCV32(reg_a1, j);
              if FrozenStrPrefixSize(IRStrTkOf(valNode)) = 1 then
                procIdx := FindProc('PXXWriteFrozenBW')
              else
                procIdx := FindProc('PXXWriteFrozenW');
              if procIdx < 0 then Error('compiler error: PXXWriteFrozen[B]W not found');
              EmitCallProc(procIdx);
            end
            else if Is64BitRISCV32(tk) or TypeIsOrdinal(tk) or (tk = tyUnknown) then
            begin
              { PXXWriteDecW(v: Int64; uns, wid) — v = a0:a1 (2 words) }
              if Is64BitRISCV32(tk) then
                EmitNode64RISCV32(valNode)             { a0:a1 = value }
              else
              begin
                IREmitNodeRISCV32(valNode);
                if (tk <> tyUnknown) and not TypeSigned(tk) then
                  EmitLoadImmRISCV32(reg_a1, 0)        { zero-extend }
                else
                  rv32_srai(reg_a1, reg_a0, 31);       { sign-extend }
              end;
              if (tk <> tyUnknown) and not TypeSigned(tk) then
                EmitLoadImmRISCV32(reg_a2, 1)
              else
                EmitLoadImmRISCV32(reg_a2, 0);
              EmitLoadImmRISCV32(reg_a3, j);
              procIdx := FindProc('PXXWriteDecW');
              if procIdx < 0 then Error('compiler error: PXXWriteDecW not found');
              EmitCallProc(procIdx);
            end
            else
              Error('target riscv32: write of this type not supported (hosted)');
          end;
        end;
      end;

    IR_TERMINATE:
      begin
        if IRIVal[node] = AN_HALT then
        begin
          { Halt(n) must EXIT WITH n. This arm used to emit EmitExit(0)
            unconditionally, with a comment claiming "bare-metal: park in a
            self-loop" — true for ESP bare, and simply wrong for hosted riscv32
            Linux, which is the same arch. The argument was evaluated nowhere
            and discarded, so `Halt(7)` returned 0 while every other target and
            FPC returned 7: a program's failure signal vanished with no
            diagnostic. bug-a-halt-n-exits-zero-on-hosted-riscv32.

            Mirrors the aarch64 arm: evaluate the code into the first argument
            register, THEN load the syscall number, so computing it cannot
            clobber a0. That ordering now lives in EmitExitReg (emit.inc)
            together with every other target's, which is where this comment's
            last sentence used to say the gap was: "EmitExit's own encodings
            only cover a constant" was a note describing a missing abstraction
            from inside the fifth hand-rolled copy of it. Two of the six had
            drifted to a thread-only exit by then —
            bug-b-concurrent-halt-from-several-threads-exits-0. }
          EmitIdfTaskEndCall;                    { IDF: end the task, not a busy park }
          if (IRA[node] <> -1) and (not EspBareBoot) then
          begin
            IREmitNodeRISCV32(IRA[node]);        { a0 = the exit code }
            EmitExitReg;
          end
          else
            EmitExit(0);                         { no argument, or ESP bare: park }
        end
        else if CurProc >= 0 then
          EmitProcEpilog(Procs[CurProc].RetSymIdx) { early Exit via epilogue }
        else
        begin
          EmitIdfTaskEndCall;
          EmitExit(0);
        end;
      end;

    IR_DEFAULT_MEM:
      begin
        { Zero IRIVal bytes at dest. ESP has no managed records yet, so skip the
          PXXRecordRelease path the hosted targets take for managed fields. }
        IREmitNodeRISCV32(IRA[node]);            { a0 = dest }
        if EspBareBoot then Rv32InlineMem(Integer(IRIVal[node]), False)
        else
        begin
        EmitLoadImmRISCV32(reg_a1, Integer(IRIVal[node]));  { a1 = byte count }
        procIdx := FindHeapHelperOrRefuse('PXXMemZero', 'riscv32');
        EmitCallProc(procIdx);
        end;
      end;

    IR_COPY_REC:
      begin
        { Whole-record copy: PXXMemMove(dest, src, count). ESP has no managed
          record fields yet, so the plain byte move is correct (no per-field ARC). }
        IREmitNodeRISCV32(IRB[node]);            { a0 = src }
        rv32_addi(reg_sp, reg_sp, -4); rv32_sw(reg_a0, reg_sp, 0);
        IREmitNodeRISCV32(IRA[node]);            { a0 = dest }
        rv32_lw(reg_a1, reg_sp, 0); rv32_addi(reg_sp, reg_sp, 4);   { a1 = src }
        if EspBareBoot then Rv32InlineMem(Integer(IRIVal[node]), True)
        else
        begin
        EmitLoadImmRISCV32(reg_a2, Integer(IRIVal[node]));          { a2 = count }
        procIdx := FindProc('PXXMemMove');
        if procIdx < 0 then Error('compiler error: PXXMemMove not found');
        EmitCallProc(procIdx);
        end;
      end;

    IR_COSWITCH:
      begin
        { __pxxcoswitch(pfrom, pto): pfrom -> a0, pto -> a1, call CoSwitch.
          The stub is emitted by coroutine_emit.inc; this arm and that one land
          together on purpose -- its own comment says why. A lowering without a
          stub calls address ZERO, and the only thing that had been preventing
          that was this node being unsupported here. }
        argNode := IRA[node];                        { IR_ARG pfrom }
        IREmitNodeRISCV32(IRA[argNode]);             { a0 = pfrom }
        rv32_addi(reg_sp, reg_sp, -4); rv32_sw(reg_a0, reg_sp, 0);
        argNode := IRB[argNode];                     { IR_ARG pto }
        IREmitNodeRISCV32(IRA[argNode]);             { a0 = pto }
        rv32_addi(reg_a1, reg_a0, 0);                { a1 = pto }
        rv32_lw(reg_a0, reg_sp, 0); rv32_addi(reg_sp, reg_sp, 4);   { a0 = pfrom }
        EmitRiscv32CallToCode(reg_ra, CoSwitchAddr);
      end;

    IR_SET_SIGNAL:
      begin
        { SetSignalHandler(sig, handler): a0 = sig, a1 = handler -> sethook stub
          (stores the hook slot, falls through into the installer). }
        if NoSignals then
          Error('SetSignalHandler requires the signal runtime (built without it: --no-signals)');
        IREmitNodeRISCV32(IRB[node]);                { a0 = handler address }
        rv32_addi(reg_sp, reg_sp, -4); rv32_sw(reg_a0, reg_sp, 0);
        IREmitNodeRISCV32(IRA[node]);                { a0 = signal number }
        rv32_lw(reg_a1, reg_sp, 0); rv32_addi(reg_sp, reg_sp, 4);   { a1 = handler }
        EmitRiscv32CallToCode(reg_ra, SigSetHookAddr);  { bl sethook }
      end;

    IR_SETLEN_DYN:
      begin
        { Nested / record-or-class-field SetLength via the portable
          PXXDynSetLen(slotAddr, n, desc). IRA = slot-address node, IRB =
          length; descriptor from the node metadata. Mirrors arm32; was an
          "unsupported node" error on riscv32. }
        savedLVW := InLValueWrite;
        InLValueWrite := True;
        { A plain dyn-array SYMBOL target has to bypass IR_LEA. On this backend
          IR_LEA always dereferences a dynamic array's slot — an indexed WRITE
          arrives in the same InLValueWrite mode and needs the data pointer, so
          it cannot be gated the way arm32 gates its twin — and that handed
          PXXDynSetLen the CURRENT handle instead of the slot address. For a
          fresh array that is nil, so it took its `arrSlot = nil` early exit:
          `SetLength(a, 2)` on an `array of array of Integer` silently did
          nothing, and indexing the still-nil outer level then segfaulted.
          Compute the slot address directly, exactly as the flat SetLength path
          above does. bug-a-riscv32-nested-dynamic-array-element-write-segfaults }
        if (IRKind[IRA[node]] = IR_LEA) and Syms[IRA[IRA[node]]].IsArray and
           (Syms[IRA[IRA[node]]].ArrLen = -1) then
        begin
          si := IRA[IRA[node]];
          EmitSlotAddrRISCV32(reg_a0, si);
          { var-array param: the frame slot holds the CALLER's slot address }
          if (Syms[si].Kind = skParam) and Syms[si].IsRef then
            rv32_lw(reg_a0, reg_a0, 0);
        end
        else
          IREmitNodeRISCV32(IRA[node]);        { a0 = slot addr }
        InLValueWrite := savedLVW;
        rv32_addi(reg_sp, reg_sp, -4); rv32_sw(reg_a0, reg_sp, 0);
        IREmitNodeRISCV32(IRB[node]);          { a0 = n }
        rv32_addi(reg_a1, reg_a0, 0);          { a1 = n }
        rv32_lw(reg_a0, reg_sp, 0); rv32_addi(reg_sp, reg_sp, 4);   { a0 = slotAddr }
        EmitLoadDataRefRISCV32(reg_a2, GetOrAllocNodeDynDesc(node)); { a2 = desc }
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
          (bug-a-x86-64-dynarray-assignment-copies-instead-of-aliasing).
          Mirrors arm32; was an "unsupported node" error on riscv32. }
        IREmitNodeRISCV32(IRA[node]);          { a0 = slot addr }
        rv32_lw(reg_a0, reg_a0, 0);            { a0 = data pointer }
      end;

    IR_COPY_REC_MANAGED:
      begin
        { ARC record copy: retain src's managed fields, release dest's, then
          move the bytes. Mirrors arm32; was an "unsupported node" error, which
          blocked p256field (its operator-overload record copies) on hosted
          riscv32 (bug-riscv32-p256field-coredump). }
        IREmitNodeRISCV32(IRB[node]);            { a0 = src }
        rv32_addi(reg_sp, reg_sp, -8);
        rv32_sw(reg_a0, reg_sp, 4);              { [sp+4] = src }
        IREmitNodeRISCV32(IRA[node]);            { a0 = dest }
        rv32_sw(reg_a0, reg_sp, 0);              { [sp]   = dest }
        { COM interface members: their own pass, source retained before the
          destination is released so `a := a` nets zero (see the x86-64 arm).
          bug-a-a-record-copy-does-not-retain-an-interface-field }
        if RecordHasComIntfFields(IRC[node]) then
        begin
          procIdx := FindProc('PXXRecordRetainIntf');
          if procIdx >= 0 then
          begin
            rv32_lw(reg_a0, reg_sp, 4);          { a0 = src }
            EmitLoadDataRefRISCV32(reg_a1, -(RECORD_RTTI_DATAREF_BASE + (IRC[node] - REC_UCLASS_BASE)));
            EmitCallProc(procIdx);
          end;
          procIdx := FindProc('PXXRecordReleaseIntf');
          if procIdx >= 0 then
          begin
            rv32_lw(reg_a0, reg_sp, 0);          { a0 = dest }
            EmitLoadDataRefRISCV32(reg_a1, -(RECORD_RTTI_DATAREF_BASE + (IRC[node] - REC_UCLASS_BASE)));
            EmitCallProc(procIdx);
          end;
        end;
        procIdx := FindProc('PXXRecordRetain');
        if procIdx < 0 then Error('compiler error: PXXRecordRetain not found');
        rv32_lw(reg_a0, reg_sp, 4);              { a0 = src }
        EmitLoadDataRefRISCV32(reg_a1, -(RECORD_RTTI_DATAREF_BASE + (IRC[node] - REC_UCLASS_BASE)));
        EmitCallProc(procIdx);
        procIdx := FindProc('PXXRecordRelease');
        if procIdx < 0 then Error('compiler error: PXXRecordRelease not found');
        rv32_lw(reg_a0, reg_sp, 0);              { a0 = dest }
        EmitLoadDataRefRISCV32(reg_a1, -(RECORD_RTTI_DATAREF_BASE + (IRC[node] - REC_UCLASS_BASE)));
        EmitCallProc(procIdx);
        procIdx := FindProc('PXXMemMove');
        if procIdx < 0 then Error('compiler error: PXXMemMove not found');
        rv32_lw(reg_a0, reg_sp, 0);              { a0 = dest }
        rv32_lw(reg_a1, reg_sp, 4);              { a1 = src }
        EmitLoadImmRISCV32(reg_a2, Integer(IRIVal[node]));   { a2 = count }
        EmitCallProc(procIdx);
        rv32_addi(reg_sp, reg_sp, 8);
      end;

    IR_NEG:
      begin
        tk := IntToTypeKind(IRTk[node]);
        if IsDoubleLikeRISCV32(tk) then
        begin
          { Float negate = flip the IEEE sign bit (bit 63 = bit 31 of the hi
            word), NOT an integer negate. }
          EmitNode64RISCV32(IRA[node]);          { a0:a1 = double bits }
          EmitLoadImmRISCV32(reg_t0, Integer($80000000));
          rv32_xor(reg_a1, reg_a1, reg_t0);
        end
        else if tk = tySingle then
        begin
          IREmitNodeRISCV32(IRA[node]);          { a0 = single bits }
          EmitLoadImmRISCV32(reg_t0, Integer($80000000));
          rv32_xor(reg_a0, reg_a0, reg_t0);
        end
        else if Is64BitRISCV32(tk) then
        begin
          { Full 64-bit two's-complement negate: lo' = 0-lo, hi' = 0-hi-borrow
            (borrow = lo <> 0). Was low-word-only — unary minus on a runtime
            Int64 left the high word stale (surfaced as garbage decimals from
            PXXWriteDecW's u := -v). }
          EmitNode64RISCV32(IRA[node]);          { a0:a1 = value }
          rv32_sltu(reg_t1, reg_zero, reg_a0);   { borrow = lo <> 0 }
          rv32_sub(reg_a0, reg_zero, reg_a0);
          rv32_sub(reg_a1, reg_zero, reg_a1);
          rv32_sub(reg_a1, reg_a1, reg_t1);
        end
        else
        begin
          IREmitNodeRISCV32(IRA[node]);
          rv32_sub(reg_a0, reg_zero, reg_a0);
        end;
      end;

    IR_NOT:
      begin
        { Type-directed, mirroring i386/aarch64: bitwise complement for an
          integer/ordinal operand, boolean (low-bit) flip only for a Boolean.
          RISC-V has no `not`; `xori reg, -1` is the full-width complement (the
          12-bit immediate -1 sign-extends to all ones). }
        if Is64BitRISCV32(IntToTypeKind(IRTk[node])) then
        begin
          EmitNode64RISCV32(IRA[node]);              { a0:a1 = value }
          rv32_xori(reg_a0, reg_a0, -1);
          rv32_xori(reg_a1, reg_a1, -1);
        end
        else if TypeIsOrdinal(IntToTypeKind(IRTk[node])) and
                (IntToTypeKind(IRTk[node]) <> tyBoolean) then
        begin
          IREmitNodeRISCV32(IRA[node]);
          rv32_xori(reg_a0, reg_a0, -1);
        end
        else
        begin
          IREmitNodeRISCV32(IRA[node]);
          rv32_xori(reg_a0, reg_a0, 1);
        end;
      end;

    IR_CALL_IND:
      begin
        { AGGREGATE / FROZEN-STRING RESULT: the hidden caller-destination is
          pushed DEEPEST -- below the callee word -- and loaded into t1
          immediately before the jalr. Same slot discipline and the same
          register as the direct path above, deliberately: the callee prologue
          (EmitAggregateDestStash, symtab.inc) reads t1 and has no idea how it
          was reached, so an indirect call that used a different register would
          be a second convention for one thing.
          bug-a-riscv32-and-xtensa-still-refuse-aggregate-results-via-virtual-and-indirect-calls-under-a-done-ticket }
        if IRCallDest[node] >= 0 then
        begin
          IREmitNodeRISCV32(IRCallDest[node]);   { a0 = hidden destination }
          rv32_addi(reg_sp, reg_sp, -4); rv32_sw(reg_a0, reg_sp, 0);
        end;
        { Indirect call through a proc-typed value (e.g. the PXXDivZeroHook
          runtime hook). Push the callee first (deepest), push arg words, load
          a0.. from the slots, load the callee into t0, drop the block, jalr
          through t0.

          This path used to be "scalar word args only" — one word per argument
          unconditionally. That is the same omission IR_VIRTUAL_CALL had: an
          Int64, a Double or a by-value set through a proc-var was pushed as one
          word of whatever a0 held, and every following argument's slot shifted.
          It now shares EmitCallArgWordsRISCV32 with the direct and virtual
          paths, whose class decision is the target-independent Arg32Class. }
        ldRet := Rv32LdRetPending;
        Rv32LdRetPending := False;
        IREmitNodeRISCV32(IRA[node]);      { a0 = callee address }
        rv32_addi(reg_sp, reg_sp, -4); rv32_sw(reg_a0, reg_sp, 0);
        procIdx := Integer(IRIVal[node]);  { signature proc index (-1 if unknown) }
        argNode := IRB[node];
        nArgs := 0;                        { WORD count }
        if ldRet then
        begin
          { the long double result area sits just above the callee word }
          rv32_addi(reg_a0, reg_sp, 4);
          rv32_addi(reg_sp, reg_sp, -4); rv32_sw(reg_a0, reg_sp, 0);
          nArgs := 1;
        end;
        if (C32RecRet(procIdx) <> 0) and (IRCallDest[node] < 0) then
          Error('compiler error: a riscv32 call through a pointer returns a struct without a destination');
        if C32RecRet(procIdx) < 0 then
        begin
          { a C struct result: the destination is argument word 0 as well }
          rv32_lw(reg_a0, reg_sp, 4);
          rv32_addi(reg_sp, reg_sp, -4); rv32_sw(reg_a0, reg_sp, 0);
          nArgs := 1;
        end;
        j := -Integer(IRC[node]);          { PARAM index; -1 = a method pointer's Self }
        spAlign := (procIdx >= 0) and ProcVariadic[procIdx] and Rv32TailWantsAlignedSp(procIdx, j, argNode);
        while argNode <> -1 do
        begin
          EmitCallArgWordsRISCV32(procIdx, j, argNode, nArgs);
          Inc(j);
          argNode := IRB[argNode];
        end;
        if nArgs > 8 then
        begin
          { Words 8+ pass on the stack, exactly as the direct and virtual paths
            do: keep the pushed block live across the call (the callee reads word
            k >= 8 at [entry_sp + (k-8)*4]), load a0..a7, free after the
            return. The old code refused outright, which a by-value `set`
            parameter reaches routinely — one scalar plus a set is nine words.
            The callee word sits ABOVE the argument block, so it does not
            disturb the offsets the callee computes from its entry sp.

            The tail goes into psABI order first, exactly as the direct path
            does -- an indirect call is the shape a C function pointer takes,
            so it is the LAST place that should keep a private layout. }
          EmitStackTailToPsABIOrderRISCV32(nArgs);
          for i := 0 to 7 do
            rv32_lw(reg_a0 + i, reg_sp, (nArgs - 1 - i) * 4);
          rv32_lw(reg_t0, reg_sp, nArgs * 4);            { callee }
          if IRCallDest[node] >= 0 then
          begin
            rv32_lw(reg_t1, reg_sp, (nArgs + 1) * 4);    { hidden dest (deepest) }
            spArea := 0;
            if spAlign then spArea := Rv32AlignedSpEnter(nArgs - 8);
            rv32_jalr(reg_ra, reg_t0, 0);
            Rv32AlignedSpLeave(spArea);
            if C32RecRet(procIdx) <> 0 then
            begin
              rv32_lw(reg_t1, reg_sp, (nArgs + 1) * 4);
              Rv32CRetFinish(procIdx);
            end;
            rv32_addi(reg_sp, reg_sp, (nArgs + 2) * 4);  { args + callee + dest }
          end
          else
          begin
            spArea := 0;
            if spAlign then spArea := Rv32AlignedSpEnter(nArgs - 8);
            rv32_jalr(reg_ra, reg_t0, 0);
            Rv32AlignedSpLeave(spArea);
            rv32_addi(reg_sp, reg_sp, (nArgs + 1) * 4);  { drop args + callee }
          end;
          Exit;
        end;
        for i := 0 to nArgs - 1 do
          rv32_lw(reg_a0 + i, reg_sp, (nArgs - 1 - i) * 4);
        rv32_lw(reg_t0, reg_sp, nArgs * 4);              { callee }
        if (IRCallDest[node] >= 0) and (C32RecRet(procIdx) = 0) then
        begin
          rv32_lw(reg_t1, reg_sp, (nArgs + 1) * 4);      { hidden dest (deepest) }
          rv32_addi(reg_sp, reg_sp, (nArgs + 2) * 4);    { args + callee + dest }
        end
        else
          rv32_addi(reg_sp, reg_sp, (nArgs + 1) * 4);    { drop args + callee }
        spArea := 0;
        if spAlign then spArea := Rv32AlignedSpEnter(0);
        rv32_jalr(reg_ra, reg_t0, 0);
        Rv32AlignedSpLeave(spArea);
        if C32RecRet(procIdx) <> 0 then
        begin
          rv32_lw(reg_t1, reg_sp, 0);                    { the destination stayed on the stack }
          rv32_addi(reg_sp, reg_sp, 4);
          Rv32CRetFinish(procIdx);
        end;
      end;

    IR_SET_LIT:
      EmitLoadDataRefRISCV32(reg_a0, Integer(IRIVal[node]));  { a0 = set blob addr }

    IR_SET_COPY:
      begin
        { Copy the 32-byte set from src (IRB) to dest (IRA), 8 words. }
        IREmitNodeRISCV32(IRB[node]);            { a0 = source addr }
        rv32_addi(reg_sp, reg_sp, -4); rv32_sw(reg_a0, reg_sp, 0);
        IREmitNodeRISCV32(IRA[node]);            { a0 = dest addr }
        rv32_lw(reg_a1, reg_sp, 0); rv32_addi(reg_sp, reg_sp, 4);   { a1 = src }
        for i := 0 to 7 do
        begin
          rv32_lw(reg_t0, reg_a1, i * 4);
          rv32_sw(reg_t0, reg_a0, i * 4);
        end;
      end;

    IR_SET_BINOP:
      begin
        { Set +/-/* over 8 words into the BSS scratch (IRIVal). }
        IREmitNodeRISCV32(IRA[node]);            { a0 = lhs addr }
        rv32_addi(reg_sp, reg_sp, -4); rv32_sw(reg_a0, reg_sp, 0);
        IREmitNodeRISCV32(IRB[node]);            { a0 = rhs addr }
        rv32_addi(reg_a1, reg_a0, 0);            { a1 = rhs }
        rv32_lw(reg_a0, reg_sp, 0); rv32_addi(reg_sp, reg_sp, 4);   { a0 = lhs }
        EmitLoadGlobAddrRISCV32(reg_a2, Integer(IRIVal[node]));     { a2 = scratch }
        for i := 0 to 7 do
        begin
          rv32_lw(reg_t0, reg_a0, i * 4);
          rv32_lw(reg_t1, reg_a1, i * 4);
          if IntToTokenKind(IRC[node]) = tkPlus then
            rv32_or(reg_t0, reg_t0, reg_t1)
          else if IntToTokenKind(IRC[node]) = tkStar then
            rv32_and(reg_t0, reg_t0, reg_t1)
          else if IntToTokenKind(IRC[node]) = tkMinus then
          begin
            rv32_xori(reg_t1, reg_t1, -1);       { not rhs }
            rv32_and(reg_t0, reg_t0, reg_t1);
          end
          else if IntToTokenKind(IRC[node]) = tkSymDiff then
            rv32_xor(reg_t0, reg_t0, reg_t1);    { `><` }
          rv32_sw(reg_t0, reg_a2, i * 4);
        end;
        rv32_addi(reg_a0, reg_a2, 0);            { result addr }
      end;

    IR_SET_CMP:
      begin
        { Compare two 32-byte sets. t3 = accumulated differences, t4 =
          subset-direction violations (mirrors the aarch64 shape, 8 words). }
        IREmitNodeRISCV32(IRA[node]);            { a0 = lhs addr }
        rv32_addi(reg_sp, reg_sp, -4); rv32_sw(reg_a0, reg_sp, 0);
        IREmitNodeRISCV32(IRB[node]);            { a0 = rhs addr }
        rv32_addi(reg_a1, reg_a0, 0);            { a1 = rhs }
        rv32_lw(reg_a0, reg_sp, 0); rv32_addi(reg_sp, reg_sp, 4);   { a0 = lhs }
        rv32_addi(reg_t3, reg_zero, 0);          { differences }
        rv32_addi(reg_t4, reg_zero, 0);          { violations }
        for i := 0 to 7 do
        begin
          rv32_lw(reg_t0, reg_a0, i * 4);        { lhs word }
          rv32_lw(reg_t1, reg_a1, i * 4);        { rhs word }
          rv32_xor(reg_t2, reg_t0, reg_t1);
          rv32_or(reg_t3, reg_t3, reg_t2);
          if (IRC[node] = Ord(tkLe)) or (IRC[node] = Ord(tkLt)) then
          begin
            rv32_xori(reg_t2, reg_t1, -1);       { not rhs }
            rv32_and(reg_t2, reg_t0, reg_t2);    { lhs and not rhs }
            rv32_or(reg_t4, reg_t4, reg_t2);
          end
          else if (IRC[node] = Ord(tkGe)) or (IRC[node] = Ord(tkGt)) then
          begin
            rv32_xori(reg_t2, reg_t0, -1);       { not lhs }
            rv32_and(reg_t2, reg_t1, reg_t2);    { rhs and not lhs }
            rv32_or(reg_t4, reg_t4, reg_t2);
          end;
        end;
        if IRC[node] = Ord(tkEq) then
          rv32_sltiu(reg_a0, reg_t3, 1)          { diffs = 0 }
        else if IRC[node] = Ord(tkNeq) then
        begin
          rv32_sltu(reg_a0, reg_zero, reg_t3);   { diffs <> 0 }
        end
        else if (IRC[node] = Ord(tkLe)) or (IRC[node] = Ord(tkGe)) then
          rv32_sltiu(reg_a0, reg_t4, 1)          { no violations }
        else
        begin
          { tkLt / tkGt: proper = subset AND unequal }
          rv32_sltiu(reg_t0, reg_t4, 1);
          rv32_sltu(reg_t1, reg_zero, reg_t3);
          rv32_and(reg_a0, reg_t0, reg_t1);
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
          portable builtin helpers. A managed string wants its SLOT address —
          force lvalue-write mode (mirrors the other backends). }
        tk := IntToTypeKind(IRTk[node]);
        if tk = tyAnsiString then
        begin
          savedLVW := InLValueWrite;
          InLValueWrite := True;
          IREmitNodeRISCV32(IRA[node]);    { a0 = slot address }
          InLValueWrite := savedLVW;
          procIdx := FindProc('PXXReadVarStrM');
          if procIdx < 0 then Error('compiler error: PXXReadVarStrM not found');
          EmitCallProc(procIdx);
        end
        else if tk = tyChar then
        begin
          IREmitNodeRISCV32(IRA[node]);    { a0 = target address }
          procIdx := FindProc('PXXReadVarChar');
          if procIdx < 0 then Error('compiler error: PXXReadVarChar not found');
          EmitCallProc(procIdx);
        end
        else if TypeIsOrdinal(tk) then
        begin
          IREmitNodeRISCV32(IRA[node]);    { a0 = target address }
          EmitLoadImmRISCV32(reg_a1, TypeSlotSize(tk));
          procIdx := FindProc('PXXReadVarInt');
          if procIdx < 0 then Error('compiler error: PXXReadVarInt not found');
          EmitCallProc(procIdx);
        end
        else
          Error('target riscv32: read/readln target type not supported');
      end;

    IR_VIRTUAL_CALL:
      begin
        { AGGREGATE / FROZEN-STRING RESULT: hidden caller-destination pushed
          DEEPEST, below Self, and loaded into t1 immediately before the
          dispatch -- the direct path's convention, which the callee prologue
          reads without knowing how it was called.

          THE DISPATCH TARGET MOVED FROM t1 TO t0, in BOTH arms rather than only
          the aggregate one. t1 is the hidden-destination register on this
          target, so a virtual call with an aggregate result would otherwise
          have loaded the VMT entry over the destination pointer -- and the two
          loads are eleven lines apart. Keeping the old register for the
          no-destination case would leave the collision live in one arm and fix
          it in the other, which is the shape that stays broken; t0 is a
          caller-saved temp and is already what the indirect path uses for its
          callee.
          bug-a-riscv32-and-xtensa-still-refuse-aggregate-results-via-virtual-and-indirect-calls-under-a-done-ticket }
        if IRCallDest[node] >= 0 then
        begin
          IREmitNodeRISCV32(IRCallDest[node]);   { a0 = hidden destination }
          rv32_addi(reg_sp, reg_sp, -4); rv32_sw(reg_a0, reg_sp, 0);
        end;
        { VMT dispatch. IRA=first arg, IRB=last arg, IRC=proc idx, IRIVal=slot.
          Word-push args (Self = word 0, deepest), load a0.., load the VMT
          pointer from [Self], call through [VMT + slot*8] (8-byte data slots,
          address in the low word — mirrors arm32). }
        procIdx := IRC[node];
        argNode := IRA[node];
        nArgs := 0;                                     { WORD count }
        j := 0;                                         { PARAM index }
        while argNode <> -1 do
        begin
          { A by-value 64-bit param is TWO words, lo then hi — what the direct
            call path above already does. This loop pushed one word per arg
            unconditionally, so the high half of an Int64 argument was dropped
            and the callee read garbage for it. Invisible unless the RESULT was
            also 64-bit: an Integer result truncated the garbage away on the way
            back, which is why the bug needed both halves 64-bit before anything
            showed (bug-a-virtual-method-int64-in-and-out-32bit). It reached
            TStream.Position, whose Seek is virtual with exactly this signature.

            Params[0] is Self and j counts from there, matching the direct
            path's indexing. The class decision is now Arg32Class in symtab.inc,
            shared with the direct and indirect paths and with i386/arm32
            (feature-a-unify-32bit-call-argument-marshalling); only the emission
            below is riscv32-specific. }
          EmitCallArgWordsRISCV32(procIdx, j, argNode, nArgs);
          Inc(j);
          argNode := IRB[argNode];
        end;
        if nArgs > 8 then
        begin
          { Words 8+ pass on the stack, exactly as the direct call above does:
            keep the whole pushed block live across the call (the callee reads
            word k >= 8 at [entry_sp + (k-8)*4]), load a0..a7, free after
            the return. The old code refused outright, which a by-value `set`
            parameter now reaches routinely — Self plus a set is nine words. }
          EmitStackTailToPsABIOrderRISCV32(nArgs);
          for i := 0 to 7 do
            rv32_lw(reg_a0 + i, reg_sp, (nArgs - 1 - i) * 4);
          rv32_lw(reg_t0, reg_a0, 0);                   { VMT pointer }
          rv32_lw(reg_t0, reg_t0, Integer(IRIVal[node]) * 8);
          if IRCallDest[node] >= 0 then
          begin
            rv32_lw(reg_t1, reg_sp, nArgs * 4);         { hidden dest (deepest) }
            rv32_jalr(reg_ra, reg_t0, 0);
            rv32_addi(reg_sp, reg_sp, (nArgs + 1) * 4);
          end
          else
          begin
            rv32_jalr(reg_ra, reg_t0, 0);
            rv32_addi(reg_sp, reg_sp, nArgs * 4);
          end;
          Exit;
        end;
        for i := 0 to nArgs - 1 do
          rv32_lw(reg_a0 + i, reg_sp, (nArgs - 1 - i) * 4);
        { VMT read BEFORE the stack is freed, not after as it used to be. a0
          holds Self either way so the old order was correct, but the hidden
          destination below is addressed off sp and the two orders cannot both
          be right; doing the dispatch load first makes the free the last thing
          that happens before the jalr in both arms. }
        rv32_lw(reg_t0, reg_a0, 0);                     { VMT pointer }
        rv32_lw(reg_t0, reg_t0, Integer(IRIVal[node]) * 8);
        if IRCallDest[node] >= 0 then
        begin
          rv32_lw(reg_t1, reg_sp, nArgs * 4);           { hidden dest (deepest) }
          rv32_addi(reg_sp, reg_sp, (nArgs + 1) * 4);
        end
        else
          rv32_addi(reg_sp, reg_sp, nArgs * 4);
        rv32_jalr(reg_ra, reg_t0, 0);
      end;

    IR_SETLEN_STR:
      begin
        { SetLength(ansistring-lvalue, n) -> PXXStrSetLen(slotAddr, n). IRA =
          slot-address node, IRB = new length. Address-based, so a record/var-
          param field needs no symbol reconstruction. }
        IREmitNodeRISCV32(IRA[node]);      { a0 = slot address }
        rv32_addi(reg_sp, reg_sp, -4); rv32_sw(reg_a0, reg_sp, 0);  { push slot }
        IREmitNodeRISCV32(IRB[node]);      { a0 = n }
        rv32_addi(reg_a1, reg_a0, 0);      { a1 = n }
        rv32_lw(reg_a0, reg_sp, 0); rv32_addi(reg_sp, reg_sp, 4);   { pop slot -> a0 }
        procIdx := FindProc('PXXStrSetLen');
        if procIdx < 0 then Error('compiler error: PXXStrSetLen not found');
        EmitCallProc(procIdx);
      end;

    IR_ATOMIC:
      begin
        { Atomic read-modify-write on addr^, returning the OLD value.

          WHICH primitive is a per-CHIP question, not a per-ISA one, which is
          why this asks the capability table: the ESP32-C3/C2 core is RV32IMC —
          no `A` extension, so no AMO and no LR/SC — while the C6/H2/P4 are
          RV32IMAC/IMAFC and do have them. `compiler/rv32enc.inc` carries no AMO
          encoders precisely because the chip this target has always meant does
          not implement them; emitting one there would be an ILLEGAL
          INSTRUCTION, not an atomic.

          On a single-core part with no atomic ISA, masking interrupts around
          the read-modify-write IS the atomic — nothing else can observe the
          middle of it. That is what ESP-IDF does on the C3. It is NOT
          sufficient on a multi-core part, and the capability table says so:
          `SocCoreCount > 1` with no atomic ISA is refused here, and no ESP part
          is in that box.

          Args are pushed in order; a0 is the result register.
          bug-a-riscv32-and-xtensa-have-no-atomic-codegen }
        if (IRIVal[node] = ATOMIC_XCHG64) or (IRIVal[node] = ATOMIC_CAS64) or
           (IRIVal[node] = ATOMIC_ADD64) then
          Error('target riscv32: __pxxatomic_*64 not supported (32-bit target)');
        if SocHasAtomicISA(TargetSoc) then
          Error('target riscv32: atomics via the A extension are not emitted yet '
                + '(this chip has it; rv32enc has no AMO/LR-SC encoders) — '
                + 'bug-a-riscv32-and-xtensa-have-no-atomic-codegen');
        if SocCoreCount(TargetSoc) > 1 then
          Error('target riscv32: no atomic primitive on a multi-core part with no '
                + 'A extension (masking interrupts cannot stop the other core)');
        if TargetPlatform <> PLATFORM_ESP then
        begin
          { HOSTED riscv32 uses the A extension, which is the honest primitive
            here: the interrupt-masking arm below is a MACHINE-MODE trick and a
            user-mode program cannot do it, which is what this used to refuse.
            The refusal was right about the ESP parts and wrong to generalise
            from them -- qemu's rv32gc, and every hosted rv32 Linux core, has A.

            Encodings verified against clang --target=riscv32 -march=rv32ima
            rather than derived: amoswap.w.aqrl a0,a2,(a1) = 0EC5A52F,
            amoadd.w.aqrl = 06C5A52F, lr.w.aqrl a0,(a1) = 1605A52F,
            sc.w.aqrl t0,a3,(a1) = 1ED5A2AF. An encoder that is merely reasoned
            out assembles to something, and something is not the instruction.

            Args arrive pushed in order, deepest first, exactly as the ESP arm
            pops them; only the middle changes.
            feature-a-a-stackful-coroutine-is-four-targets-only-so-examples-net-httpdemo-cannot-cross }
          argNode := IRA[node]; nArgs := 0;
          while argNode <> -1 do
          begin
            IREmitNodeRISCV32(IRA[argNode]);
            rv32_addi(reg_sp, reg_sp, -4); rv32_sw(reg_a0, reg_sp, 0);
            Inc(nArgs);
            argNode := IRB[argNode];
          end;
          if IRIVal[node] = ATOMIC_CAS then
          begin
            rv32_lw(reg_a3, reg_sp, 0); rv32_addi(reg_sp, reg_sp, 4);   { newval }
            rv32_lw(reg_a2, reg_sp, 0); rv32_addi(reg_sp, reg_sp, 4);   { expected }
            rv32_lw(reg_a1, reg_sp, 0); rv32_addi(reg_sp, reg_sp, 4);   { addr }
            { CAS is the one that needs the reservation pair: AMO alone cannot
              express "store only if it still equals expected". }
            rv32_lr_w(reg_a0, reg_a1);              { retry: a0 = *addr }
            rv32_bne(reg_a0, reg_a2, 12);           { differs -> done, a0 = old }
            rv32_sc_w(reg_t0, reg_a3, reg_a1);      { t0 = 0 on success }
            rv32_bne(reg_t0, reg_zero, -8);         { reservation lost -> retry }
          end
          else if IRIVal[node] = ATOMIC_ADD then
          begin
            rv32_lw(reg_a2, reg_sp, 0); rv32_addi(reg_sp, reg_sp, 4);   { delta }
            rv32_lw(reg_a1, reg_sp, 0); rv32_addi(reg_sp, reg_sp, 4);   { addr }
            rv32_amoadd_w(reg_a0, reg_a2, reg_a1);  { a0 = old }
          end
          else
          begin
            rv32_lw(reg_a2, reg_sp, 0); rv32_addi(reg_sp, reg_sp, 4);   { val }
            rv32_lw(reg_a1, reg_sp, 0); rv32_addi(reg_sp, reg_sp, 4);   { addr }
            rv32_amoswap_w(reg_a0, reg_a2, reg_a1); { a0 = old }
          end;
          { typed Int64 (a0:a1) — sign-extend, as the ESP arm and IR_SYSCALL do }
          rv32_srai(reg_a1, reg_a0, 31);
          Exit;
        end;
        argNode := IRA[node]; nArgs := 0;
        while argNode <> -1 do
        begin
          IREmitNodeRISCV32(IRA[argNode]);
          rv32_addi(reg_sp, reg_sp, -4); rv32_sw(reg_a0, reg_sp, 0);
          Inc(nArgs);
          argNode := IRB[argNode];
        end;
        case IRIVal[node] of
          ATOMIC_CAS:
            begin
              rv32_lw(reg_a3, reg_sp, 0); rv32_addi(reg_sp, reg_sp, 4);   { newval }
              rv32_lw(reg_a2, reg_sp, 0); rv32_addi(reg_sp, reg_sp, 4);   { expected }
              rv32_lw(reg_a1, reg_sp, 0); rv32_addi(reg_sp, reg_sp, 4);   { addr }
              rv32_csrrci_mstatus_mie(reg_t0);
              rv32_lw(reg_a0, reg_a1, 0);                                 { old }
              rv32_bne(reg_a0, reg_a2, 8);                                { old<>expected -> skip }
              rv32_sw(reg_a3, reg_a1, 0);
              rv32_csrw_mstatus(reg_t0);
            end;
          ATOMIC_ADD:
            begin
              rv32_lw(reg_a2, reg_sp, 0); rv32_addi(reg_sp, reg_sp, 4);   { delta }
              rv32_lw(reg_a1, reg_sp, 0); rv32_addi(reg_sp, reg_sp, 4);   { addr }
              rv32_csrrci_mstatus_mie(reg_t0);
              rv32_lw(reg_a0, reg_a1, 0);                                 { old }
              rv32_add(reg_a3, reg_a0, reg_a2);
              rv32_sw(reg_a3, reg_a1, 0);
              rv32_csrw_mstatus(reg_t0);
            end;
          else { ATOMIC_XCHG }
            begin
              rv32_lw(reg_a2, reg_sp, 0); rv32_addi(reg_sp, reg_sp, 4);   { val }
              rv32_lw(reg_a1, reg_sp, 0); rv32_addi(reg_sp, reg_sp, 4);   { addr }
              rv32_csrrci_mstatus_mie(reg_t0);
              rv32_lw(reg_a0, reg_a1, 0);                                 { old }
              rv32_sw(reg_a2, reg_a1, 0);
              rv32_csrw_mstatus(reg_t0);
            end;
        end;
        { the intrinsic is typed Int64 (a0:a1) — sign-extend the 32-bit old
          value into the high word, as IR_SYSCALL does }
        rv32_srai(reg_a1, reg_a0, 31);
      end;

    IR_VAR_STORE:
      begin
        { IRA = dest addr, IRB = value/src addr, IRC = source TTypeKind ord. }
        tk := IntToTypeKind(IRC[node]);
        if tk = tyVariant then
        begin
          { ARC-correct 16-byte variant-to-variant copy: retain the source
            BEFORE clearing the destination, so `v := v` cannot free what it is
            about to read. }
          EmitLoadVariantAddrRISCV32(IRB[node]);        { a0 = src addr }
          EmitVarHelperCallRISCV32('PXXVarRetain');
          rv32_addi(reg_sp, reg_sp, -8); rv32_sw(reg_a0, reg_sp, 0);
          IREmitNodeRISCV32(IRA[node]);                 { a0 = dest addr }
          { ReleasePayload, not Clear: Clear zeroes the 16 slot bytes, and
            when src and dest alias that wipes what the copy below is about to
            read — `v := v` came back Empty.
            bug-a-a-variant-assigned-to-itself-becomes-empty }
          EmitVarHelperCallRISCV32('PXXVarReleasePayload');
          rv32_lw(reg_t1, reg_sp, 0); rv32_addi(reg_sp, reg_sp, 8);  { t1 = src }
          rv32_lw(reg_t2, reg_t1, 0);  rv32_sw(reg_t2, reg_a0, 0);
          rv32_lw(reg_t2, reg_t1, 4);  rv32_sw(reg_t2, reg_a0, 4);
          rv32_lw(reg_t2, reg_t1, 8);  rv32_sw(reg_t2, reg_a0, 8);
          rv32_lw(reg_t2, reg_t1, 12); rv32_sw(reg_t2, reg_a0, 12);
        end
        else
        begin
          j := VariantTagForTk(tk, 'Variant :=');
          { A CODE ADDRESS overrides the type-kind answer — defs.inc's
            VT_CALLABLE_TAG; the x86-64 arm carries the full note. }
          if IRSrcIsCallable(IRB[node]) then j := VT_CALLABLE_TAG;
          EmitVariantPayloadRISCV32(IRB[node], tk);
          IREmitNodeRISCV32(IRA[node]);                 { a0 = dest addr }
          EmitVariantFillRISCV32(j, tk);
        end;
      end;

    IR_VAR_BOX:
      begin
        { Box a scalar into a temp variant (IRA = temp addr); addr -> a0. }
        tk := IntToTypeKind(IRC[node]);
        j := VariantTagForTk(tk, 'Variant operand');
        if IRSrcIsCallable(IRB[node]) then j := VT_CALLABLE_TAG;
        EmitVariantPayloadRISCV32(IRB[node], tk);
        IREmitNodeRISCV32(IRA[node]);                   { a0 = temp addr }
        EmitVariantFillRISCV32(j, tk);                  { leaves addr in a0 }
      end;

    IR_VAR_BINOP:
      begin
        { PXXVarBinOp(dest, left, right, opTk, isCompare) — five words, so all
          five land in a0-a4 and none of them spills (riscv32 pushes call
          arguments and then loads a0..a7 from the block; five is under the
          eight-word line). }
        sgn := IntToTypeKind(IRTk[node]) = tyBoolean;
        IREmitNodeRISCV32(IRA[node]);                   { a0 = left addr }
        rv32_addi(reg_sp, reg_sp, -8); rv32_sw(reg_a0, reg_sp, 0);
        IREmitNodeRISCV32(IRB[node]);                   { a0 = right addr }
        rv32_addi(reg_a2, reg_a0, 0);                   { a2 = right }
        rv32_lw(reg_a1, reg_sp, 0); rv32_addi(reg_sp, reg_sp, 8);  { a1 = left }
        if sgn then
          rv32_addi(reg_a0, reg_zero, 0)                { compare: dest unused }
        else
          EmitLoadGlobAddrRISCV32(reg_a0, Integer(IRIVal[node]));  { dest temp }
        EmitLoadImmRISCV32(reg_a3, IRC[node]);          { a3 = opTk }
        if sgn then rv32_addi(reg_a4, reg_zero, 1)
        else rv32_addi(reg_a4, reg_zero, 0);            { a4 = isCompare }
        { PASCAL selects PXXVarBinOpPas — the raw dispatch with FPC's string
          rule in front of it. NilPy keeps the raw one: Python's rules for these
          pairs differ in every case ('5' * 3 is '555'). Choosing WHICH helper
          to call is how the language reaches a shared runtime that cannot see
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
      Error('target riscv32: unsupported node in IR codegen: ' + IROpName(IRKind[node]));
  end;
end;

{ --- reaching a LABEL inside one body ---------------------------------------
  JAL reaches +-1 MB. Direct calls to a proc row stopped using it long ago
  (EmitCallProc's riscv32 arm is an unconditional auipc+jalr pair, widened when
  cross lua at 1.75 MB placed callees out of reach), but the jumps a body makes
  to its OWN labels were still a bare 4-byte JAL, and one body is now big enough
  to break that: `pascal26 --target=riscv32 compiler/compiler.pas` refused with
  `jal displacement 2197196 is outside the encodable range`, from the label
  fixup below, inside ParseFactorCore -- a single procedure spanning code
  offsets 4199288..6396484, 2.20 MB. Two procedures in this compiler exceed
  1 MB on x86-64 (ParseFactorCore 1.15 MB, PyParseFactorCore 1.24 MB) and the
  next largest is 0.4 MB, so this is a narrow wall, but it is a real one and
  nothing about it is specific to the compiler.

  THE REACH TEST CHOOSES, never the program size. A BACKWARD jump knows its
  target and keeps the cheap 4-byte JAL whenever that reaches; only the far ones
  pay for auipc+jalr. A FORWARD jump does not know its target yet, so it has to
  reserve the WIDE slot -- the same trade EmitCallProc already makes for every
  riscv32 call, and the reason the forward-reference hole xtensa documents
  (bug-a-xtensa-cannot-widen-a-forward-call-so-a-big-image-still-refuses-to-build)
  does not exist here. The slot is patched to `jal` + `nop` when the distance
  turns out to fit, so the common case still executes one instruction; only the
  four bytes are spent.

  The size is therefore NOT a constant, and every site that emits a skip branch
  over the slot must ask for it BEFORE it encodes that branch. That coupling is
  why both halves live here rather than being open-coded five times.
  bug-a-riscv32-cannot-reach-a-far-call-so-the-compiler-will-not-link }
function Rv32JumpSlotBytes(lblId, slotPos: Integer): Integer;
begin
  if (LabelPositions[lblId] <> -1) and
     Riscv32JalReaches(slotPos, LabelPositions[lblId]) then
    Result := 4
  else if (LabelPositions[lblId] = -1) and Rv32ShortSlots then
    Result := 4
  else
    Result := 8;
end;

function Rv32PlainCmp32(node: Integer): Boolean;
{ An IR_BINOP that IREmitNodeRISCV32 would send down its GENERIC 32-bit arm as
  =, <>, <, <=, > or >=: the same exclusions that arm's predecessors test --
  string and frozen-string operands, float by value kind, any 64-bit side --
  plus variants. Its result is only a 0/1 the jump would test again. }
var op: Integer; lt, rt: TTypeKind;
begin
  Result := False;
  if IRKind[node] <> IR_BINOP then Exit;
  op := IRC[node];
  if not ((op = Ord(tkEq)) or (op = Ord(tkNeq)) or (op = Ord(tkLt)) or
          (op = Ord(tkLe)) or (op = Ord(tkGt)) or (op = Ord(tkGe))) then Exit;
  lt := IntToTypeKind(IRTk[IRA[node]]);
  rt := IntToTypeKind(IRTk[IRB[node]]);
  if (lt = tyAnsiString) or (rt = tyAnsiString) or
     TypeIsFrozenString(lt) or TypeIsFrozenString(rt) or
     (lt = tyVariant) or (rt = tyVariant) then Exit;
  if IsFloatRISCV32(IntToTypeKind(IRTk[node])) or
     IsFloatRISCV32(IRValueKind(IRA[node])) or
     IsFloatRISCV32(IRValueKind(IRB[node])) then Exit;
  if Is64BitRISCV32(IntToTypeKind(IRTk[node])) or Is64BitRISCV32(lt) or
     Is64BitRISCV32(rt) then Exit;
  Result := True;
end;

procedure EmitRv32JumpToLabel(lblId: Integer; var fixCount: Integer);
var rvHi, rvLo: Integer;
begin
  if LabelPositions[lblId] <> -1 then
  begin
    if Riscv32JalReaches(CodeLen, LabelPositions[lblId]) then
      EmitI32(EncodeRISCVJAL(reg_zero, LabelPositions[lblId] - CodeLen))
    else
    begin
      { reg_t0 is the scratch EmitCallProc's riscv32 arm already clobbers at
        every call site, so a jump costs nothing new. }
      RISCVPcrelSplit(LabelPositions[lblId] - CodeLen, rvHi, rvLo);
      rv32_auipc(reg_t0, rvHi);
      rv32_jalr(reg_zero, reg_t0, rvLo);
    end;
    Exit;
  end;
  { Forward: reserve the wide slot and record it. The first word keeps JAL's
    opcode ($6F) because the fixup loop reads it to tell a jump slot from a
    branch one; the second is a nop so a slot that is somehow never patched
    falls through rather than executing a stray register jump. }
  if fixCount >= MAX_IR then Error('label fixup overflow');
  LabelFixupPos[fixCount] := CodeLen;
  LabelFixupTarget[fixCount] := lblId;
  Inc(fixCount);
  EmitI32(EncodeRISCVJAL(reg_zero, 0));
  if not Rv32ShortSlots then
    EmitI32($00000013);                          { addi x0, x0, 0 }
end;

procedure Rv32ReleaseStringLocalsMasked(retSymIdx: Integer);
{ ONE CALL PER 32-SLOT WINDOW OF STRING LOCALS at scope exit, on ESP. The
  per-local release is `lw a0,off(s0); jal PXXStrDecRef`, eight bytes, and a
  proc with many string temps has dozens of them in a row (the thermostat has
  runs of 45 to 53). Here the plain frame-slot string locals are grouped from
  the highest offset down, each window of 32 words becomes
  `addi a0,s0,top; li a1,mask; jal PXXStrDecRefMask`, and the per-local arm in
  EmitManagedLocalCleanupForTarget skips every symbol marked in
  Rv32MaskReleased. A window is taken only when that is shorter than its
  per-local releases, so a lone local, or two far apart, stay as they were.

  Only what EmitLoadVarRISCV32 loads as `lw a0,off(s0)`: a local or by-value
  parameter within the 12-bit offset reach. A var parameter is a pointer to
  the slot, and a far slot needs an address first. Releases are independent,
  so doing these before the other kinds changes no result. }
var i, j, n, top, off, cost, a1, a2, a3, procIdx: Integer;
    mask: Int64;
    offs: array of Integer;
    slotSym: array of Integer;
    used: array of Boolean;
begin
  if Length(Rv32MaskReleased) < SymCount then SetLength(Rv32MaskReleased, SymCount + 64);
  for i := 0 to SymCount - 1 do Rv32MaskReleased[i] := False;
  if (TargetPlatform <> PLATFORM_ESP) or (CurProc < 0) then Exit;
  procIdx := FindProc('PXXStrDecRefMask');
  if procIdx < 0 then Exit;
  n := 0;
  SetLength(offs, SymCount - Procs[CurProc].ScopeBase + 1);
  SetLength(slotSym, SymCount - Procs[CurProc].ScopeBase + 1);
  for i := Procs[CurProc].ScopeBase to SymCount - 1 do
    if (not SymSkipScopeExitRelease(i)) and SymReleasedAtScopeExit(i) and (i <> retSymIdx)
       and (ScopeExitReleaseAction(i, a1, a2, a3) = SXR_STR)
       and (Syms[i].Kind <> skGlobal)
       and not ((Syms[i].Kind = skParam) and Syms[i].IsRef)
       and FitsImm12RISCV32(Syms[i].Offset) and ((Syms[i].Offset and 3) = 0) then
    begin
      offs[n] := Syms[i].Offset; slotSym[n] := i; Inc(n);
    end;
  if n < 2 then Exit;
  SetLength(used, n);
  for i := 0 to n - 1 do used[i] := False;
  while True do
  begin
    { the highest offset left is the window's top }
    top := 0; j := -1;
    for i := 0 to n - 1 do
      if (not used[i]) and ((j < 0) or (offs[i] > top)) then begin top := offs[i]; j := i; end;
    if j < 0 then Break;
    mask := 0; cost := 0;
    for i := 0 to n - 1 do
      if (not used[i]) and (top - offs[i] < 128) then
      begin
        mask := mask or (Int64(1) shl ((top - offs[i]) div 4));
        { what this local costs released on its own: c.lw reaches 0..124 }
        if (offs[i] >= 0) and (offs[i] <= 124) then cost := cost + 6 else cost := cost + 8;
      end;
    if mask >= $80000000 then mask := mask - $100000000;
    { the masked call: addi (4) + li (2, 4 or 8) + jal (4) }
    if (mask >= -32) and (mask <= 31) then off := 10
    else if (mask >= -2048) and (mask <= 2047) then off := 12
    else off := 16;
    if off < cost then
    begin
      rv32_addi(reg_a0, reg_s0, top);
      EmitLoadImmRISCV32(reg_a1, Int32(mask));
      EmitCallProc(procIdx);
      for i := 0 to n - 1 do
        if (not used[i]) and (top - offs[i] < 128) then
        begin
          used[i] := True; Rv32MaskReleased[slotSym[i]] := True;
        end;
    end
    else
      used[j] := True;      { the top stays a per-local release; try below it }
  end;
end;

procedure Rv32ClearVariantLocalsMasked(retSymIdx: Integer);
{ Rv32ReleaseStringLocalsMasked for VARIANT locals: one PXXVarClearMask call
  per window of 32 eight-byte steps (16 variants) instead of
  `addi a0,s0,off; call PXXVarClear`, twelve bytes, per local. A NilPy body
  holds one variant temp per boxed argument, and every exit path repeats the
  whole run: the rfid firmware's `handle` had three runs of 39 and three of 23.
  Same eligibility as the string windows (frame slots in addi reach, not a
  var parameter), 8-aligned; marks Rv32MaskReleased, which the per-local
  SXR_VAR arm then skips. Runs after the string pass, which resets the marks.
  feature-nilpy-esp-code-size-blocks-dual-slot-ota }
var i, j, n, top, off, cost, a1, a2, a3, procIdx, cnt: Integer;
    mask: Int64;
    offs: array of Integer;
    slotSym: array of Integer;
    used: array of Boolean;
begin
  if (TargetPlatform <> PLATFORM_ESP) or (CurProc < 0) then Exit;
  procIdx := FindProc('PXXVarClearMask');
  if procIdx < 0 then Exit;
  if Length(Rv32MaskReleased) < SymCount then Exit;
  n := 0;
  SetLength(offs, SymCount - Procs[CurProc].ScopeBase + 1);
  SetLength(slotSym, SymCount - Procs[CurProc].ScopeBase + 1);
  for i := Procs[CurProc].ScopeBase to SymCount - 1 do
    if (not SymSkipScopeExitRelease(i)) and SymReleasedAtScopeExit(i) and (i <> retSymIdx)
       and (ScopeExitReleaseAction(i, a1, a2, a3) = SXR_VAR)
       and (Syms[i].Kind <> skGlobal)
       and not ((Syms[i].Kind = skParam) and Syms[i].IsRef)
       and FitsImm12RISCV32(Syms[i].Offset) and ((Syms[i].Offset and 7) = 0) then
    begin
      offs[n] := Syms[i].Offset; slotSym[n] := i; Inc(n);
    end;
  if n < 2 then Exit;
  SetLength(used, n);
  for i := 0 to n - 1 do used[i] := False;
  while True do
  begin
    top := 0; j := -1;
    for i := 0 to n - 1 do
      if (not used[i]) and ((j < 0) or (offs[i] > top)) then begin top := offs[i]; j := i; end;
    if j < 0 then Break;
    mask := 0; cost := 0; cnt := 0;
    for i := 0 to n - 1 do
      if (not used[i]) and (top - offs[i] < 256) then
      begin
        mask := mask or (Int64(1) shl ((top - offs[i]) div 8));
        cost := cost + 12;
        Inc(cnt);
      end;
    if mask >= $80000000 then mask := mask - $100000000;
    if (mask >= -32) and (mask <= 31) then off := 14
    else if (mask >= -2048) and (mask <= 2047) then off := 16
    else off := 20;
    if (cnt >= 2) and (off < cost) then
    begin
      rv32_addi(reg_a0, reg_s0, top);
      EmitLoadImmRISCV32(reg_a1, Int32(mask));
      EmitCallProc(procIdx);
      for i := 0 to n - 1 do
        if (not used[i]) and (top - offs[i] < 256) then
        begin
          used[i] := True; Rv32MaskReleased[slotSym[i]] := True;
        end;
    end
    else
      used[j] := True;
  end;
end;

procedure EmitRv32LeaveStub;
{ THE SHARED EPILOGUE TAIL. Every riscv32 proc returns through the same five
  instructions, `mv sp,s0; lw s0,8(sp); lw ra,12(sp); addi sp,16; ret`, ten
  bytes with RVC. Emitted once here, ahead of every body, a proc's epilogue
  ends in one four-byte `jal x0` to it instead: measured on the thermostat,
  385 tails, about 2.3 KB of flash for one more executed jump per return.

  ESP SHORT SLOTS ONLY (Rv32ShortSlots), because the site is ONE jal: the
  two-word slot hosted riscv32 needs to stay re-aimable would save two bytes
  of the ten. The site is recorded as a CodeRef with CODEREF_ANCHOR_RV32_JAL,
  so DCE re-aims it when it moves the body, and the stub, which no proc owns,
  is a stub target that no pass removes.

  NOT under --function-sections: there each body is a section of its own and
  the linker may move or drop it, and a jal into another section needs a
  relocation this slot does not carry. Interrupt and iram procs keep their own
  tail (EmitProcEpilog): an ISR restores the trap frame and ends in mret, and
  an iram body must not jump into flash. }
begin
  if (TargetArch <> TARGET_RISCV32) or not Rv32ShortSlots or FunctionSections then Exit;
  if Rv32LeaveStubAt > 0 then Exit;
  Rv32LeaveStubAt := CodeLen + 1;
  rv32_addi(reg_sp, reg_s0, 0);
  rv32_lw(reg_s0, reg_sp, 8);
  rv32_lw(reg_ra, reg_sp, 12);
  rv32_addi(reg_sp, reg_sp, 16);
  rv32_jalr(reg_zero, reg_ra, 0);
end;

procedure PatchRv32LinkSlot(pos, targetOffset, linkReg: Integer);
{ The TWO-WORD branch slot, re-aimed, writing its return address into `linkReg`
  -- reg_zero for a jump, reg_ra for a call. Both forms are exactly two words so
  the slot can be re-aimed in place after DCE moves the call site: JAL reaches
  +-1 MiB and the auipc/jalr pair reaches the full 32 bits, and which one fits
  is a property of the DISTANCE, which DCE changes.

  Carrying the link register rather than assuming reg_zero is the whole reason
  this is not still PatchRv32JumpSlot: EmitRiscv32CallToCode's ten sites are
  calls, and re-patching one as a jump would send the callee's `ret` to
  whatever ra last held -- a wrong answer with no crash at the patch site. }
var rvHi, rvLo: Integer;
begin
  if Riscv32JalReaches(pos, targetOffset) then
  begin
    Patch32(pos, EncodeRISCVJAL(linkReg, targetOffset - pos));
    Patch32(pos + 4, $00000013);                 { addi x0, x0, 0 }
  end
  else
  begin
    RISCVPcrelSplit(targetOffset - pos, rvHi, rvLo);
    Patch32(pos, EncodeRISCVAuipc(reg_t0, rvHi));
    Patch32(pos + 4, EncodeRISCVJalr(linkReg, reg_t0, rvLo));
  end;
end;

procedure PatchRv32JumpSlot(pos, targetOffset: Integer);
{ The jump spelling -- the entry jump and the label slot in IREmitMachineCode. }
begin
  PatchRv32LinkSlot(pos, targetOffset, reg_zero);
end;

{ A conditional jump to a label is ONE B-type branch, not a skip branch over a
  jump slot. A B-type branch reaches only +-4 KiB, and a forward label's
  distance is unknown when the branch is written, so a forward one is recorded
  as pending and checked at every statement boundary (Rv32BranchIsland):
  once it has waited RV32_ISLAND_AGE bytes for its label it is re-aimed at a
  veneer `j label` in an island the code jumps over. A label is reached at a
  statement boundary too, so a pending branch only ever spans one statement
  past that age; a single statement over ~3 KiB still fails loudly in
  EncodeRISCVBranch's range check rather than truncating. }
const
  RV32_ISLAND_AGE = 1024;
  RV32_MAX_PENDING_BR = 1024;
var
  Rv32PendBr: array[0..RV32_MAX_PENDING_BR - 1] of Integer;   { LabelFixup index }
  Rv32PendBrCount: Integer;

function Rv32CodeInt(pos: Integer): Integer;
begin
  Result := Code[pos] or (Code[pos + 1] shl 8) or (Code[pos + 2] shl 16) or
            (Integer(Code[pos + 3]) shl 24);
end;

procedure Rv32BranchToLabel(funct3, rs1, rs2, lblId: Integer; var fixCount: Integer);
{ Jump to lblId when (rs1 funct3 rs2) holds: beq=0 bne=1 blt=4 bge=5 bltu=6
  bgeu=7; funct3 xor 1 is the opposite test. }
var off: Integer;
begin
  if LabelPositions[lblId] <> -1 then
  begin
    off := LabelPositions[lblId] - CodeLen;
    if off >= -4096 then
    begin
      RvNoteInsn(4);
      EmitI32(EncodeRISCVBranch(funct3, rs1, rs2, off));
      Exit;
    end;
  end
  else if (Rv32PendBrCount < RV32_MAX_PENDING_BR) and (fixCount < MAX_IR) then
  begin
    Rv32PendBr[Rv32PendBrCount] := fixCount;
    Inc(Rv32PendBrCount);
    LabelFixupPos[fixCount] := CodeLen;
    LabelFixupTarget[fixCount] := lblId;
    Inc(fixCount);
    RvNoteInsn(4);
    EmitI32(EncodeRISCVBranch(funct3, rs1, rs2, 0));
    Exit;
  end;
  { out of reach, or the pending list is full: skip over a jump slot }
  RvcHoldSkip(4 + Rv32JumpSlotBytes(lblId, CodeLen + 4));
  RvNoteInsn(4);
  EmitI32(EncodeRISCVBranch(funct3 xor 1, rs1, rs2, 4 + Rv32JumpSlotBytes(lblId, CodeLen + 4)));
  EmitRv32JumpToLabel(lblId, fixCount);
end;

function Rv32LongReturn(node: Integer): Boolean;
{ A return out of the middle carries the whole epilogue: the release of a
  hundred locals is over 4 KB in one statement, further than any branch pending
  across it reaches. }
var i, n: Integer;
begin
  Result := False;
  if (IRKind[node] <> IR_TERMINATE) or (CurProc < 0) then Exit;
  n := 0;
  for i := Procs[CurProc].ScopeBase to SymCount - 1 do
    if SymReleasedAtScopeExit(i) then Inc(n);
  Result := n > 50;
end;

procedure Rv32BranchIsland(var fixCount: Integer; now: Boolean);
{ At a statement boundary: drop pending branches whose label is placed, and if
  the oldest still waiting is RV32_ISLAND_AGE bytes back, give every one older
  than half that a veneer in an island the straight-line code jumps over. now:
  all of them, whatever their age (Rv32LongReturn). }
var k, n, f, oldest, over, w, veneer, base: Integer;
begin
  n := 0; oldest := CodeLen;
  for k := 0 to Rv32PendBrCount - 1 do
  begin
    f := Rv32PendBr[k];
    if LabelPositions[LabelFixupTarget[f]] = -1 then
    begin
      Rv32PendBr[n] := f; Inc(n);
      if LabelFixupPos[f] < oldest then oldest := LabelFixupPos[f];
    end;
  end;
  Rv32PendBrCount := n;
  if (n = 0) or (CodeLen - oldest < RV32_ISLAND_AGE) and not now then Exit;
  if (RvcHoldDepth > 0) or (CodeLen < RvcHoldUntil) then Exit;
  base := CodeLen;
  over := 4;
  for k := 0 to n - 1 do
    if now or (base - LabelFixupPos[Rv32PendBr[k]] >= RV32_ISLAND_AGE div 2) then
      over := over + Rv32JumpSlotBytes(LabelFixupTarget[Rv32PendBr[k]], CodeLen);
  EmitI32(EncodeRISCVJAL(reg_zero, over));
  n := 0;
  for k := 0 to Rv32PendBrCount - 1 do
  begin
    f := Rv32PendBr[k];
    if now or (base - LabelFixupPos[f] >= RV32_ISLAND_AGE div 2) then
    begin
      veneer := CodeLen;
      EmitRv32JumpToLabel(LabelFixupTarget[f], fixCount);
      w := Rv32CodeInt(LabelFixupPos[f]);
      Patch32(LabelFixupPos[f], EncodeRISCVBranch((w shr 12) and 7, (w shr 15) and 31,
        (w shr 20) and 31, veneer - LabelFixupPos[f]));
      LabelFixupTarget[f] := -1;                  { resolved: the veneer is }
    end
    else
    begin
      Rv32PendBr[n] := f; Inc(n);
    end;
  end;
  Rv32PendBrCount := n;
end;

procedure Rv32EmitCmpBranchOn(node, lblId: Integer; var fixCount: Integer; whenTrue: Boolean);
{ left -> a0, right -> a1 (or x0 for a literal 0), then ONE branch to the
  label, taken when the comparison is FALSE -- or TRUE, with whenTrue
  (Rv32BranchToLabel). Operands as the generic binop arm evaluates them.
  `c == 0` / `c != 0` of a plain comparison c -- how the C front end spells
  every condition -- is c's own branch, the opposite way for `== 0`; before,
  c was materialised (slt) and tested again.
  feature-xtensa-codegen-density-before-register-allocation (riscv32) }
var left, right, op, rs2, f3: Integer; sgn: Boolean;
begin
  left := IRA[node]; right := IRB[node]; op := IRC[node];
  if ((op = Ord(tkEq)) or (op = Ord(tkNeq))) and Rv32IsZeroConst(right) and
     Rv32PlainCmp32(left) then
  begin
    Rv32EmitCmpBranchOn(left, lblId, fixCount, whenTrue xor (op = Ord(tkEq)));
    Exit;
  end;
  IREmitNodeRISCV32(left);
  rs2 := reg_a1;
  if Rv32IsZeroConst(right) then
    rs2 := reg_zero
  else if (IRKind[right] = IR_CONST_INT) and
          (IntToTypeKind(IRTk[right]) <> tySingle) then
    EmitLoadImmRISCV32(reg_a1, Low32(IRIVal[right]))
  else if (IRKind[right] = IR_LOAD_SYM) and LeafLoadSymFoldsRISCV32(IRA[right]) then
    EmitLoadVarToRegRISCV32(reg_a1, IRA[right])
  else
  begin
    rv32_addi(reg_sp, reg_sp, -4);
    rv32_sw(reg_a0, reg_sp, 0);
    IREmitNodeRISCV32(right);
    rv32_addi(reg_a1, reg_a0, 0);
    rv32_lw(reg_a0, reg_sp, 0);
    rv32_addi(reg_sp, reg_sp, 4);
  end;
  sgn := not TypeCompareUnsigned(IntToTypeKind(IRTk[left]), IntToTypeKind(IRTk[right]));
  { the funct3 of the FAILING test: eq -> bne, lt -> bge, ...; gt and le
    swap the operands (a > b fails when b >= a, a <= b fails when b < a) }
  if op = Ord(tkEq) then f3 := 1
  else if op = Ord(tkNeq) then f3 := 0
  else if (op = Ord(tkLt)) or (op = Ord(tkLe)) then f3 := 5
  else f3 := 4;                        { tkGe, tkGt }
  if not sgn and (f3 >= 4) then f3 := f3 + 2;
  if whenTrue then f3 := f3 xor 1;     { beq/bne, blt/bge, bltu/bgeu }
  if (op = Ord(tkGt)) or (op = Ord(tkLe)) then
    Rv32BranchToLabel(f3 xor 1, rs2, reg_a0, lblId, fixCount)
  else
    Rv32BranchToLabel(f3, reg_a0, rs2, lblId, fixCount);
end;

procedure Rv32EmitCmpBranch(node, lblId: Integer; var fixCount: Integer);
begin
  Rv32EmitCmpBranchOn(node, lblId, fixCount, False);
end;


procedure IREmitMachineCodeRISCV32;
var i, lblId, pos, targetOffset, f, si, procIdx, sz, w: Integer;
    rvHi, rvLo: Integer;
    LabelFixupCount: Integer;
begin
  { Nil-init hidden owning locals synthesised for materialised managed-string
    arguments (e.g. the concat temp in `raise E.Create('x: ' + c)`). They are
    created during this body's IR lowering, AFTER the parser's prologue
    zero-init pass, so they would otherwise hold stale stack bytes; the
    epilogue's scope-exit DecRef would then release garbage and segfault
    whenever the temp's own path never ran (the chess SetFEN crash). Mirrors
    the x86-64/i386/arm32/aarch64 walkers. }
  if CurProc >= 0 then
    for i := Procs[CurProc].ScopeBase to SymCount - 1 do
      if SymIsHiddenArgTemp[i] and (Syms[i].Kind = skLocal) then
      begin
        if (Syms[i].TypeKind = tyRecord) and not Syms[i].IsArray and
           (RecSize(SymTR[i].RecId) > TARGET_PTR_SIZE) then
        begin
          EmitSlotAddrRISCV32(reg_a0, i);
          if EspBareBoot then Rv32InlineMem(RecSize(SymTR[i].RecId), False)
          else
          begin
          EmitLoadImmRISCV32(reg_a1, RecSize(SymTR[i].RecId));
          procIdx := FindHeapHelperOrRefuse('PXXMemZero', 'riscv32');
          EmitCallProc(procIdx);
          end;
        end
        else
        begin
          { EXACTLY the slot's width, in both directions.
            NARROWER than a word: a Boolean temp (`show(2 > 1)` into
            `def show(b: bool)` hoists one) is ONE byte with the incoming
            parameter right above it, and a word store zeroed the parameter
            before the body read it -- every bool argument printed False.
            WIDER than a word: a promo temp is 16 bytes {tag, payload}, and
            the negative wide literal `-2**70` is lowered as `0 - x` with a
            FRESH temp as the 0, which is zero only through this store. One
            word left the payload as stack garbage: on the C3 an imported
            module printed -1180591620716302970460. An array symbol, and
            anything wider than a promo/Variant slot, keeps the one word it
            always had. }
          if Syms[i].IsArray or
             (TypeStorageSize(Syms[i].TypeKind, SymTR[i].RecId) > 16) then
          begin
            EmitSlotAddrRISCV32(reg_t0, i);
            rv32_sw(reg_zero, reg_t0, 0);
          end
          else
            EmitZeroLocalSlotForTarget(i, TypeStorageSize(Syms[i].TypeKind, SymTR[i].RecId));
        end;
      end;
  { Clear only this body's labels ([0, IRLabelCount) — see IREmitMachineCode). }
  for i := 0 to IRLabelCount - 1 do
    LabelPositions[i] := -1;
  LabelFixupCount := 0;
  LabelAddrFixCount := 0;
  Rv32PendBrCount := 0;

  { Carve this body's alloca base slot and record where the expression stack
    starts. One word, only when the body actually contains an IR_ALLOCA, so a
    body without one is byte-identical to before. FrameSize is still mutable
    here and the prologue reads it afterwards -- the same hook the aarch64 arm
    uses. Locals are at NEGATIVE offsets from s0 on this target too
    (ast_syminfer sets Offset := -FrameSize for every backend). }
  RV32AllocaBaseOff := 0;
  for i := 0 to IRCount - 1 do
    if (IRKind[i] = IR_ALLOCA) and (RV32AllocaBaseOff = 0) then
    begin
      FrameSize := AlignTo(FrameSize + 4, 4);
      RV32AllocaBaseOff := -FrameSize;
      EmitFrameAddrRISCV32(reg_t0, RV32AllocaBaseOff);
      rv32_sw(reg_sp, reg_t0, 0);
    end;

  for i := 0 to IRCount - 1 do
  begin
    if Rv32PendBrCount > 0 then
      Rv32BranchIsland(LabelFixupCount, Rv32LongReturn(i));
    case IRKind[i] of
      IR_LABEL:
        begin
          lblId := Integer(IRIVal[i]);
          if (lblId >= 0) and (lblId < MAX_IR) then
            LabelPositions[lblId] := CodeLen;
        end;

      IR_JUMP_INDIRECT:
        begin
          IREmitNodeRISCV32(IRA[i]);     { a0 = target address }
          rv32_jalr(reg_zero, reg_a0, 0);{ jr a0 -- no link register written }
        end;

      IR_JUMP:
        EmitRv32JumpToLabel(IRA[i], LabelFixupCount);

      IR_JUMP_IF_FALSE:
        begin
          { bne-skip + jal, NOT a lone beq: B-type immediates reach only
            +-4KB, and a large routine (a flattened stackless generator, a big
            MakeMove) silently TRUNCATED the offset — branches landed inside
            unrelated code (chess perft counted 164). jal reaches +-1MB. }
          lblId := IRA[i];
          if Rv32PlainCmp32(IRB[i]) then
          begin
            { compare-and-branch: to the label when the condition fails }
            Rv32EmitCmpBranch(IRB[i], lblId, LabelFixupCount);
            continue;
          end;
          IREmitNodeRISCV32(IRB[i]);
          { A 64-bit condition is a1:a0, so branching on a0 alone ignores the HIGH
            half and a nonzero value whose low word is zero tested as FALSE
            (bug-32bit-truthiness-high-half). Fold both halves into a0 first — it
            is dead after the branch. }
          if Is64BitRISCV32(IntToTypeKind(IRTk[IRB[i]])) then
            rv32_or(reg_a0, reg_a0, reg_a1);
          Rv32BranchToLabel(0, reg_a0, reg_zero, lblId, LabelFixupCount);   { beq }
        end;

      IR_EXC_ENTER:
        begin
          { try: push a 32-byte frame ([0]=prev EXC_TOP, jmpbuf at +8), chain
            it, setjmp; a raise longjmps back here with a0=1 -> jump to the
            handler label (beq-skip + jal, so the handler can be far). }
          lblId := IRA[i];
          rv32_addi(reg_sp, reg_sp, -EXC_FRAME_SIZE_RV32);
          EmitLoadGlobAddrRISCV32(reg_t1, BSS_EXC_TOP);
          rv32_lw(reg_t2, reg_t1, 0);
          rv32_sw(reg_t2, reg_sp, 0);
          rv32_sw(reg_sp, reg_t1, 0);
          rv32_addi(reg_a0, reg_sp, EXC_JMP_OFFSET_RV32);
          EmitRiscv32CallToCode(reg_ra, ExcSetJmpAddr);
          { 0 = normal path: skip the jump slot }
          rv32_beq(reg_a0, reg_zero, 4 + Rv32JumpSlotBytes(lblId, CodeLen + 4));
          EmitRv32JumpToLabel(lblId, LabelFixupCount);
        end;

      IR_EXC_LEAVE:
        IREmitLeaveExceptionFramesRISCV32(IRA[i]);

      IR_RAISE:
        begin
          if IRA[i] <> -1 then
          begin
            IREmitNodeRISCV32(IRA[i]);              { a0 = exception object }
            EmitLoadGlobAddrRISCV32(reg_t1, BSS_EXC_OBJ);
            rv32_sw(reg_a0, reg_t1, 0);
            EmitLoadImmRISCV32(reg_a0, Integer(IRIVal[i]));   { class idx }
            EmitLoadGlobAddrRISCV32(reg_t1, BSS_EXC_CLS);
            rv32_sw(reg_a0, reg_t1, 0);
          end;
          EmitRiscv32CallToCode(reg_ra, ExcRaiseAddr);
        end;

      IR_EXC_STORE:
        begin
          { `on E: EFoo do`: store the raised object into E's slot. }
          si := IRA[i];
          EmitLoadGlobAddrRISCV32(reg_t1, IRExcStoreSlot(i));
          rv32_lw(reg_t2, reg_t1, 0);
          EmitSlotAddrRISCV32(reg_t0, si);
          rv32_sw(reg_t2, reg_t0, 0);
        end;

      IR_EXC_MATCH:
        begin
          { jump to the label when the raised class <> this clause's class }
          lblId := IRA[i];
          EmitLoadGlobAddrRISCV32(reg_t1, BSS_EXC_CLS);
          rv32_lw(reg_t2, reg_t1, 0);
          EmitLoadImmRISCV32(reg_t0, Integer(IRIVal[i]));
          rv32_xor(reg_t2, reg_t2, reg_t0);
          rv32_sltiu(reg_a0, reg_t2, 1);            { a0 = equal }
          sz := Rv32JumpSlotBytes(lblId, CodeLen + 8);
          rv32_beq(reg_a0, reg_zero, 8);            { equal=0 -> take the jump }
          rv32_jal(reg_zero, 4 + sz);               { equal: skip the jump }
          EmitRv32JumpToLabel(lblId, LabelFixupCount);
        end;

      IR_EXC_MATCH_HIT:
        begin
          { jump to the label when the raised class = this clause's class }
          lblId := IRA[i];
          EmitLoadGlobAddrRISCV32(reg_t1, BSS_EXC_CLS);
          rv32_lw(reg_t2, reg_t1, 0);
          EmitLoadImmRISCV32(reg_t0, Integer(IRIVal[i]));
          rv32_xor(reg_t2, reg_t2, reg_t0);
          rv32_sltiu(reg_a0, reg_t2, 1);            { a0 = equal }
          { not equal: skip the jump slot }
          rv32_beq(reg_a0, reg_zero, 4 + Rv32JumpSlotBytes(lblId, CodeLen + 4));
          EmitRv32JumpToLabel(lblId, LabelFixupCount);
        end;

      IR_EXC_PARK:
        begin
          IREmitNodeRISCV32(IRA[i]);
          EmitLoadGlobAddrRISCV32(reg_t1, IRExcStoreSlot(i));
          rv32_sw(reg_a0, reg_t1, 0);
        end;

      IR_EXC_CLEAR:
        begin
          EmitLoadGlobAddrRISCV32(reg_t1, BSS_EXC_OBJ);
          rv32_sw(reg_zero, reg_t1, 0);
          EmitLoadGlobAddrRISCV32(reg_t1, BSS_EXC_CLS);
          rv32_sw(reg_zero, reg_t1, 0);
          EmitLoadGlobAddrRISCV32(reg_t1, BSS_EXC_ADDR);
          rv32_sw(reg_zero, reg_t1, 0);
        end;

      IR_CALL:
        begin
          if IRIVal[i] = 1 then
            IREmitNodeRISCV32(i);
        end;

      IR_CALL_IND:
        begin
          if IRStmtRoot[i] then
            IREmitNodeRISCV32(i);
        end;

      IR_VIRTUAL_CALL:
        begin
          if IRStmtRoot[i] then
            IREmitNodeRISCV32(i);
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
              EmitSlotAddrRISCV32(reg_t0, si);
              rv32_sw(reg_zero, reg_t0, 0);
            end
            else if sz > 0 then
            begin
              EmitSlotAddrRISCV32(reg_a0, si);
              if EspBareBoot then Rv32InlineMem(sz, False)
              else
              begin
              EmitLoadImmRISCV32(reg_a1, sz);
              procIdx := FindHeapHelperOrRefuse('PXXMemZero', 'riscv32');
              EmitCallProc(procIdx);
              end;
            end;
          end;
        end;

      IR_STORE_SYM, IR_WRITE, IR_WRITELN:
        IREmitNodeRISCV32(i);

      else
        { A value node does nothing at statement level -- the parent that
          consumes it emits it, and emitting it here too runs its whole subtree
          TWICE. The list of value kinds used to be enumerated per backend, in
          five copies that drifted apart (8 of 24 kinds disagreed); it is now
          IRKindIsStatement in ir.inc, which is the x86-64 allowlist hoisted.
          x86-64 has no catch-all here and so never had this class of bug. }
        if IRKindIsStatement(IRKind[i]) then
          IREmitNodeRISCV32(i);
    end;
  end;

  for f := 0 to LabelFixupCount - 1 do
  begin
    lblId := LabelFixupTarget[f];
    if lblId = -1 then continue;           { a branch an island re-aimed }
    pos := LabelFixupPos[f];
    targetOffset := LabelPositions[lblId];
    if targetOffset = -1 then Error('Unresolved forward jump in RISC-V IR codegen');

    { Read the instruction word to check opcode }
    { RISC-V jal has opcode 0x6F, beq has opcode 0x63 }
    if (Code[pos] = $6F) and Rv32ShortSlots then
    begin
      Rv32ShortReachOrDie(pos, targetOffset, 'forward jump');
      Patch32(pos, EncodeRISCVJAL(reg_zero, targetOffset - pos));
    end
    else if (Code[pos] = $6F) then
      PatchRv32JumpSlot(pos, targetOffset)
    else if (Code[pos] and $7F) = $63 then
    begin
      { Rv32BranchToLabel's forward branch: same test and registers, aimed }
      w := Rv32CodeInt(pos);
      Patch32(pos, EncodeRISCVBranch((w shr 12) and 7, (w shr 15) and 31,
        (w shr 20) and 31, targetOffset - pos));
    end
    else
      Error('target riscv32: invalid instruction at label fixup');
  end;

  { The &&label auipc/addi pairs. Their own loop: both words are rewritten and
    neither carries an opcode the loop above could recognise as a displacement.
    The +$800 is auipc/addi's standard pairing -- addi sign-extends its 12-bit
    immediate, so a low half of $800..$FFF borrows one from the high half, and
    without the round-up every target whose low 12 bits have bit 11 set lands
    4096 bytes early. }
  for f := 0 to LabelAddrFixCount - 1 do
  begin
    lblId := LabelAddrFixTarget[f];
    pos := LabelAddrFixPos[f];
    targetOffset := LabelPositions[lblId];
    if targetOffset = -1 then Error('Unresolved &&label in RISC-V IR codegen');
    { RISCVPcrelSplit is the one place this split is written, and the
      auipc/jalr pair four hundred lines above already goes through it. Doing
      the arithmetic again here would be a second statement of the same rule --
      and the rule has a trap in it (addi sign-extends, so a low half with bit
      11 set borrows from the high half), which is exactly the kind of thing a
      second copy gets wrong. `hi' comes back as a BYTE value, which is what
      EmitUType's $FFFFF000 mask wants. }
    RISCVPcrelSplit(targetOffset - pos, rvHi, rvLo);
    Patch32(pos,     (rvHi and $FFFFF000) or (reg_a0 shl 7) or $17);
    Patch32(pos + 4, ((rvLo and $FFF) shl 20) or (reg_a0 shl 15) or (reg_a0 shl 7) or $13);
  end;
end;
